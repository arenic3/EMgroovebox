#include <Bela.h>
#include <libraries/sndfile/sndfile.h>
#include <libraries/Trill/Trill.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <unistd.h>

#include "StepSequencer.h"
#include "Effects.h"
#include "DisplayUart.h"

namespace {

const unsigned int kStepPot = 1;
const unsigned int kVelocityPot = 2; // Y input; name retained for existing wiring.
const unsigned int kEncoderA = 1;
const unsigned int kEncoderB = 2;
const unsigned int kEncoderButton = 3;
const int kEncoderDirection = 1;
const unsigned int kEffectEncoderA = 10;
const unsigned int kEffectEncoderB = 11;
const unsigned int kEffectEncoderButton = 12;
const int kEffectEncoderDirection = 1;
// Expected analogRead() values at each potentiometer's endpoints.
const float kStepPotMin = 0.0f, kStepPotMax = 3.3f / 4.096f;
const float kVelocityPotMin = 0.0f, kVelocityPotMax = 3.3f / 4.096f;
const float kPotSmoothingSeconds = 0.03f;
const float kPotHysteresis = 0.002f;
const int kInitialBpm = 120;
const int kFloatScale = 1000000;
const char* kDisplayUart = "/dev/ttyS4";

// Replace these names with WAV files added to the Bela IDE project.
groove::Sample gSamples[] = {
	{"Sample 1", "sample1.wav"},
	{"Sample 2", "sample2.wav"},
	{"Sample 3", "sample3.wav"}
};
const unsigned int kSampleCount = sizeof(gSamples) / sizeof(gSamples[0]);
static_assert(kSampleCount <= display::kMaxSamples, "Display supports at most 16 samples");

Trill gTrill;
groove::Encoder gEncoder;
groove::Button gButton;
groove::Encoder gEffectEncoder;
groove::Button gEffectButton;
typedef groove::EffectControls<kSampleCount> Controls;
Controls gEffects;
groove::SampleChannel gChannels[kSampleCount];
groove::Transport gTransport;
groove::PotSmoother gXSmoother, gYSmoother;
groove::PotQuantizer gXQuantizer(groove::kSteps, kPotHysteresis);
groove::PotQuantizer gYQuantizer(4, kPotHysteresis);
unsigned int gSelected = 0;
bool gPenDown = false;
int gEncoderCount = 0;
unsigned int gPlayStep = 0;
unsigned int gPreviousPins = 0;
bool gPinsInitialized = false;
uint32_t gAChanges = 0, gBChanges = 0, gInvalidChanges = 0;

// Only integer atomics cross between the audio and auxiliary tasks.
std::atomic<uint32_t> gTouch(0);
std::atomic<uint32_t> gDisplayEffect(0);
std::atomic<uint32_t> gDisplayVersion(0);
std::atomic<int> gDebugEncoder(0), gDebugSample(0), gDebugPen(0);
std::atomic<int> gDebugStepPot(0), gDebugYPot(0);
std::atomic<int> gDebugStep(0), gDebugDivision(0);
std::atomic<int> gDebugEncoderPins(0);
std::atomic<int> gDebugEffectPins(0);
std::atomic<uint32_t> gDebugAChanges(0), gDebugBChanges(0), gDebugInvalidChanges(0);
std::atomic<uint32_t> gDisplayState(kInitialBpm << 19);
struct PatternSnapshot {
	std::atomic<uint32_t> version{0}, low{0}, high{0};
};
PatternSnapshot gDisplayMasks[kSampleCount];
uint32_t gMaskLow[kSampleCount] = {}, gMaskHigh[kSampleCount] = {};

void controlsAndDebug(void*)
{
	float lastPosition = -1.0f;
	unsigned int cycles = 0;
	bool readError = false;
	DisplayUart uart(kDisplayUart);
	while(!Bela_stopRequested()) {
		const int result = gTrill.readI2C();
		if(result != 0 && !readError)
			fprintf(stderr, "Trill read failed (%d); retaining last tempo\n", result);
		else if(result == 0 && readError)
			fprintf(stderr, "Trill read recovered\n");
		readError = result != 0;
		const bool active = !readError && gTrill.getNumTouches() > 0;
		const float position = active ? gTrill.touchLocation(0) : -1.0f;
		if(active && position >= 0.0f) {
			lastPosition = 1.0f - groove::clamp01(position);
			gTouch.store(static_cast<uint32_t>(lastPosition * 65535.0f + 0.5f) + 1,
				std::memory_order_relaxed);
		} else
			gTouch.store(0, std::memory_order_relaxed);
		const uint32_t displayVersion = gDisplayVersion.load(std::memory_order_seq_cst);
		display::State state = display::unpack(gDisplayState.load(std::memory_order_seq_cst));
		const uint32_t effectState = gDisplayEffect.load(std::memory_order_seq_cst);
		const bool displayConsistent = !(displayVersion & 1u) &&
			displayVersion == gDisplayVersion.load(std::memory_order_seq_cst);
		state.effect = effectState & 7u;
		state.preset = (effectState >> 3) & 15u;
		state.wet = (effectState >> 7) & 127u;
		state.count = kSampleCount;
		display::copyName(state.name, gSamples[state.sample].name);
		state.maskSample = cycles % 2 == 0 ? state.sample : (cycles / 2) % kSampleCount;
		PatternSnapshot& snapshot = gDisplayMasks[state.maskSample];
		const uint32_t version = snapshot.version.load(std::memory_order_seq_cst);
		if(displayConsistent && !(version & 1u)) {
			state.maskLow = snapshot.low.load(std::memory_order_seq_cst);
			state.maskHigh = snapshot.high.load(std::memory_order_seq_cst);
			if(version == snapshot.version.load(std::memory_order_seq_cst))
				uart.send(state);
		}
		if(cycles++ % 25 == 0) {
			const int sample = gDebugSample.load(std::memory_order_relaxed);
			const int pins = gDebugEncoderPins.load(std::memory_order_relaxed);
			printf("encoder=%d A=%d B=%d A_edges=%u B_edges=%u invalid=%u sample=%d (%s) pen=%s | "
			       "X=%.3f position=%d Y=%.3f division=1/%d | "
			       "trill active=%d raw=%.3f mapped=%.3f bpm=%u effect=%s preset=%u wet=%u%% effect_A=%d effect_B=%d\n",
			       gDebugEncoder.load(std::memory_order_relaxed), (pins >> 1) & 1,
			       pins & 1, gDebugAChanges.load(std::memory_order_relaxed),
			       gDebugBChanges.load(std::memory_order_relaxed),
			       gDebugInvalidChanges.load(std::memory_order_relaxed), sample + 1,
			       gSamples[sample].name,
			       gDebugPen.load(std::memory_order_relaxed) ? "down" : "up",
			       gDebugStepPot.load(std::memory_order_relaxed) / float(kFloatScale),
			       gDebugStep.load(std::memory_order_relaxed) + 1,
			       gDebugYPot.load(std::memory_order_relaxed) / float(kFloatScale),
			       gDebugDivision.load(std::memory_order_relaxed),
			       active, position, lastPosition, state.bpm,
			       state.effect == 0 ? "bpm" : state.effect == 1 ? "reverb" :
			       state.effect == 2 ? "volume" : state.effect == 3 ? "pan" : "jog",
			       state.preset, state.wet,
			       (gDebugEffectPins.load(std::memory_order_relaxed) >> 1) & 1,
			       gDebugEffectPins.load(std::memory_order_relaxed) & 1);
		}
		usleep(10000);
	}
}

bool loadSample(groove::Sample& sample, float outputRate)
{
	SF_INFO info = {};
	SNDFILE* file = sf_open(sample.filename, SFM_READ, &info);
	if(!file) {
		fprintf(stderr, "Cannot open sample '%s': %s\n", sample.filename, sf_strerror(nullptr));
		return false;
	}
	if(info.frames <= 0 || info.channels <= 0 || info.samplerate <= 0 ||
	   static_cast<unsigned long long>(info.frames) > sample.audio.max_size()) {
		fprintf(stderr, "Invalid or empty sample '%s'\n", sample.filename);
		sf_close(file);
		return false;
	}
	sample.audio.resize(static_cast<size_t>(info.frames));
	const size_t chunkFrames = 1024;
	std::vector<float> buffer(chunkFrames * static_cast<size_t>(info.channels));
	size_t offset = 0;
	while(offset < sample.audio.size()) {
		const size_t remaining = sample.audio.size() - offset;
		const size_t count = remaining < chunkFrames ? remaining : chunkFrames;
		const sf_count_t read = sf_readf_float(file, buffer.data(), count);
		if(read != static_cast<sf_count_t>(count)) {
			fprintf(stderr, "Could not load all frames from '%s': %s\n",
				sample.filename, sf_strerror(file));
			sf_close(file);
			return false;
		}
		for(size_t i = 0; i < count; ++i)
			sample.audio[offset + i] = buffer[i * info.channels];
		offset += count;
	}
	if(sf_close(file) != 0) {
		fprintf(stderr, "Could not close sample '%s'\n", sample.filename);
		return false;
	}
	sample.rateRatio = info.samplerate / outputRate;
	return true;
}

} // namespace

bool setup(BelaContext* context, void*)
{
	if(context->audioSampleRate <= 0 || context->audioOutChannels < 2 ||
	   context->analogInChannels <= kStepPot || context->analogInChannels <= kVelocityPot ||
	   context->analogFrames == 0 || context->digitalChannels <= kEncoderA ||
	   context->digitalChannels <= kEncoderB || context->digitalChannels <= kEncoderButton ||
	   context->digitalChannels <= kEffectEncoderA || context->digitalChannels <= kEffectEncoderB ||
	   context->digitalChannels <= kEffectEncoderButton ||
	   context->digitalFrames == 0 ||
	   kStepPotMax <= kStepPotMin || kVelocityPotMax <= kVelocityPotMin) {
		fprintf(stderr, "Two audio outputs and valid pot and digital channels 1, 2, 3, 10, 11, 12 are required\n");
		return false;
	}
	for(unsigned int i = 0; i < kSampleCount; ++i)
		if(!loadSample(gSamples[i], context->audioSampleRate))
			return false;
	gXSmoother.setup(context->audioSampleRate, kPotSmoothingSeconds);
	gYSmoother.setup(context->audioSampleRate, kPotSmoothingSeconds);
	for(unsigned int i = 0; i < kSampleCount; ++i)
		gChannels[i].setup(context->audioSampleRate);
	if(gTrill.setup(1, Trill::BAR) != 0) {
		fprintf(stderr, "Unable to initialize Trill Bar on I2C bus 1\n");
		return false;
	}
	pinMode(context, 0, kEncoderA, INPUT);
	pinMode(context, 0, kEncoderB, INPUT);
	pinMode(context, 0, kEncoderButton, INPUT);
	pinMode(context, 0, kEffectEncoderA, INPUT);
	pinMode(context, 0, kEffectEncoderB, INPUT);
	pinMode(context, 0, kEffectEncoderButton, INPUT);
	if(!Bela_runAuxiliaryTask(controlsAndDebug)) {
		fprintf(stderr, "Unable to start Trill and diagnostics task\n");
		return false;
	}
	return true;
}

void render(BelaContext* context, void*)
{
	const unsigned int debounce = static_cast<unsigned int>(context->audioSampleRate * 0.01f);
	float x = 0.0f, y = 0.0f;
	unsigned int step = 0;
	unsigned int division = 1;
	float normalizedX = 0.0f, normalizedY = 0.0f;
	int encoderPins = 0;
	int effectPins = 0;
	static bool wasJogging = false, strokePending = false;
	static double lastJog = 0.0, jogIncrement = 0.0;
	const uint32_t touch = gTouch.load(std::memory_order_relaxed);
	const bool touchActive = touch != 0;
	const float touchPosition = touchActive ? (touch - 1) / 65535.0f : 0.0f;
	for(unsigned int n = 0; n < context->audioFrames; ++n) {
		const unsigned int digitalFrame = n * context->digitalFrames / context->audioFrames;
		const unsigned int analogFrame = n * context->analogFrames / context->audioFrames;
		const bool a = digitalRead(context, digitalFrame, kEncoderA);
		const bool b = digitalRead(context, digitalFrame, kEncoderB);
		encoderPins = (static_cast<int>(a) << 1) | b;
		if(gPinsInitialized) {
			const unsigned int changed = static_cast<unsigned int>(encoderPins) ^ gPreviousPins;
			if(changed & 2) ++gAChanges;
			if(changed & 1) ++gBChanges;
			if(changed == 3) ++gInvalidChanges;
		}
		gPreviousPins = static_cast<unsigned int>(encoderPins);
		gPinsInitialized = true;
		const int turn = kEncoderDirection * gEncoder.update(a, b);
		if(turn != 0) {
			gEncoderCount += turn;
			gSelected = (gSelected + kSampleCount + turn) % kSampleCount;
			gEffects.selectSample(gSelected, touchActive);
			if(gPenDown) strokePending = true;
		}
		if(gButton.update(!digitalRead(context, digitalFrame, kEncoderButton), debounce)) {
			gPenDown = !gPenDown;
			if(gPenDown) strokePending = true;
		}
		const bool effectA = digitalRead(context, digitalFrame, kEffectEncoderA);
		const bool effectB = digitalRead(context, digitalFrame, kEffectEncoderB);
		effectPins = (static_cast<int>(effectA) << 1) | effectB;
		const int effectTurn = kEffectEncoderDirection * gEffectEncoder.update(effectA, effectB);
		gEffects.turn(effectTurn, touchActive);
		if(gEffectButton.update(!digitalRead(context, digitalFrame, kEffectEncoderButton), debounce))
			gEffects.press(touchActive);
		gEffects.touch(touchActive, touchPosition);
		x = analogRead(context, analogFrame, kStepPot);
		y = analogRead(context, analogFrame, kVelocityPot);
		normalizedX = groove::clamp01((gXSmoother.process(x) - kStepPotMin) / (kStepPotMax - kStepPotMin));
		normalizedY = groove::clamp01((gYSmoother.process(y) - kVelocityPotMin) / (kVelocityPotMax - kVelocityPotMin));
		if(strokePending) {
			gSamples[gSelected].beatPhase = normalizedX;
			strokePending = false;
		}
		step = gXQuantizer.process(normalizedX);
		division = gYQuantizer.process(normalizedY) + 1;
		const bool wasActive = gSamples[gSelected].divisions[step] != 0;
		if(gPenDown)
			gSamples[gSelected].divisions[step] = division;
		else
			gSamples[gSelected].erase(step);
		if(wasActive != gPenDown) {
			uint32_t& word = step < 32 ? gMaskLow[gSelected] : gMaskHigh[gSelected];
			const uint32_t bit = 1u << (step % 32);
			if(gPenDown) word |= bit; else word &= ~bit;
			PatternSnapshot& snapshot = gDisplayMasks[gSelected];
			snapshot.version.fetch_add(1, std::memory_order_seq_cst);
			snapshot.low.store(gMaskLow[gSelected], std::memory_order_seq_cst);
			snapshot.high.store(gMaskHigh[gSelected], std::memory_order_seq_cst);
			snapshot.version.fetch_add(1, std::memory_order_seq_cst);
		}

		const bool jogging = gEffects.jogging();
		double from = gTransport.position(), to = from;
		float speed = 1.0f;
		if(jogging) {
			const double target = gEffects.jog() >= 1.0f ? 0.999999999 : gEffects.jog();
			if(!wasJogging) {
				gTransport.seek(target);
				from = to = target;
				lastJog = target;
				jogIncrement = 0.0;
			} else {
				if(target != lastJog) {
					jogIncrement = (target - from) / (0.01 * context->audioSampleRate);
					lastJog = target;
				}
				to = from + jogIncrement;
				if((jogIncrement > 0 && to >= target) || (jogIncrement < 0 && to <= target)) {
					to = target;
					jogIncrement = 0.0;
				}
				gTransport.seek(to);
			}
			const float velocity = static_cast<float>((to - from) * context->audioSampleRate *
				240.0 / gEffects.bpm());
			speed = velocity < -4.0f ? -4.0f : (velocity > 4.0f ? 4.0f : velocity);
		} else {
			to = gTransport.next(gEffects.bpm(), context->audioSampleRate);
		}
		for(unsigned int i = 0; i < kSampleCount; ++i) {
			const int hit = groove::crossedBeat(gSamples[i], from, to);
			if(hit >= 0) {
				gSamples[i].trigger(speed);
				gSamples[i].playingStep = hit;
			} else if(jogging || wasJogging) {
				gSamples[i].playbackSpeed = speed;
			}
		}
		if(!jogging) gTransport.advanceTo(to);
		wasJogging = jogging;
		gPlayStep = static_cast<unsigned int>(gTransport.position() * groove::kSteps);
		float left = 0.0f, right = 0.0f;
		for(unsigned int i = 0; i < kSampleCount; ++i) {
			const float input = (!jogging || speed != 0.0f) ? gSamples[i].process() : 0.0f;
			gChannels[i].process(input * 0.5f, gEffects.sample(i), left, right);
		}
		left = tanhf(left);
		right = tanhf(right);
		for(unsigned int channel = 0; channel < context->audioOutChannels; ++channel)
			audioWrite(context, n, channel, channel % 2 == 0 ? left : right);
	}
	gDebugEncoder.store(gEncoderCount, std::memory_order_relaxed);
	gDebugEncoderPins.store(encoderPins, std::memory_order_relaxed);
	gDebugEffectPins.store(effectPins, std::memory_order_relaxed);
	gDebugAChanges.store(gAChanges, std::memory_order_relaxed);
	gDebugBChanges.store(gBChanges, std::memory_order_relaxed);
	gDebugInvalidChanges.store(gInvalidChanges, std::memory_order_relaxed);
	gDebugSample.store(gSelected, std::memory_order_relaxed);
	gDebugPen.store(gPenDown, std::memory_order_relaxed);
	gDebugStepPot.store(static_cast<int>(x * kFloatScale), std::memory_order_relaxed);
	gDebugYPot.store(static_cast<int>(y * kFloatScale), std::memory_order_relaxed);
	gDebugStep.store(step, std::memory_order_relaxed);
	gDebugDivision.store(groove::noteDenominator(division), std::memory_order_relaxed);
	display::State state = {};
	state.x = step;
	state.y = groove::divisionCanvasY(normalizedY, division, display::kCanvasHeight);
	state.pen = gPenDown;
	state.step = gPlayStep;
	state.bpm = gEffects.bpm();
	state.sample = gSelected;
	const unsigned int preset = gEffects.effect() == Controls::Reverb
		? gEffects.reverbPreset() : gEffects.effect() == Controls::Volume
		? gEffects.volumePreset() : 0;
	gDisplayVersion.fetch_add(1, std::memory_order_seq_cst);
	gDisplayState.store(display::pack(state), std::memory_order_seq_cst);
	gDisplayEffect.store(static_cast<unsigned int>(gEffects.effect()) | (preset << 3) |
		(static_cast<unsigned int>(gEffects.wet() * 100.0f + 0.5f) << 7),
		std::memory_order_seq_cst);
	gDisplayVersion.fetch_add(1, std::memory_order_seq_cst);
}

void cleanup(BelaContext*, void*)
{
}
