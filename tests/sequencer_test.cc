#include "../StepSequencer.h"
#include <cassert>
#include <cmath>

int main()
{
	using namespace groove;
	assert(stepFromPot(-1.0f) == 0);
	assert(stepFromPot(0.5f) == 32);
	assert(stepFromPot(1.0f) == 63);
	assert(divisionFromPot(0.0f) == 1 && divisionFromPot(0.249f) == 1);
	assert(divisionFromPot(0.25f) == 2 && divisionFromPot(0.5f) == 3);
	assert(divisionFromPot(0.75f) == 4 && divisionFromPot(1.0f) == 4);
	for(unsigned int division = 1; division <= 4; ++division) {
		for(unsigned int i = 0; i <= 100; ++i) {
			const float value = i / 100.0f;
			const unsigned int y = divisionCanvasY(value, division, 58);
			assert(y < 58 && y * 4 / 58 == division - 1);
		}
	}
	for(unsigned int division = 1; division <= 4; ++division) {
		unsigned int triggers = 0;
		for(unsigned int position = 0; position < 64; ++position)
			triggers += shouldTrigger(position, division);
		assert(triggers == noteDenominator(division));
	}
	assert(!shouldTrigger(0, 0) && !shouldTrigger(1, 4));
	PotSmoother smoother;
	smoother.setup(1000, 0.03f);
	assert(smoother.process(0.6f) == 0.6f);
	smoother.process(0.0f);
	float value = 0;
	for(int i = 1; i < 30; ++i) value = smoother.process(0.0f);
	assert(std::fabs(value - 0.6f * std::exp(-1.0f)) < 0.001f);
	PotQuantizer quantizer(64, 0.002f);
	assert(quantizer.process(0.5f) == 32);
	assert(quantizer.process(0.499f) == 32);
	assert(quantizer.process(0.497f) == 31);
	assert(quantizer.process(0.501f) == 31);
	assert(quantizer.process(0.503f) == 32);
	assert(quantizer.process(1.0f) == 63);
	assert(quantizer.process(0.0f) == 0);
	assert(bpmFromPosition(0.0f, 60, 180) == 60);
	assert(bpmFromPosition(0.5f, 60, 180) == 120);
	assert(bpmFromPosition(1.0f, 60, 180) == 180);

	Encoder encoder;
	assert(encoder.update(1, 1) == 0);
	assert(encoder.update(0, 1) == 0);
	assert(encoder.update(0, 0) == 0);
	assert(encoder.update(1, 0) == 0);
	assert(encoder.update(1, 1) == 1);
	assert(encoder.update(1, 0) == 0);
	assert(encoder.update(0, 0) == 0);
	assert(encoder.update(0, 1) == 0);
	assert(encoder.update(1, 1) == -1);
	assert(encoder.update(0, 0) == 0); // Invalid transition resets partial movement.

	Button button;
	assert(!button.update(false, 2));
	assert(!button.update(true, 2));
	assert(!button.update(true, 2));
	assert(button.update(true, 2));
	assert(!button.update(true, 2));
	assert(!button.update(false, 2));
	assert(!button.update(false, 2));
	assert(!button.update(false, 2));
	assert(!button.update(true, 2));
	assert(!button.update(true, 2));
	assert(button.update(true, 2));

	Sample sample("test", "test.wav");
	assert(sample.divisions[0] == 0);
	sample.audio = {1.0f, 0.0f};
	sample.rateRatio = 0.5f;
	sample.trigger();
	assert(sample.process() == 1.0f);
	assert(sample.process() == 0.5f);
	assert(sample.process() == 0.0f);
	assert(sample.process() == 0.0f);
	assert(sample.process() == 0.0f);
	sample.trigger();
	assert(sample.process() == 1.0f);
	sample.divisions[3] = 4;
	sample.playingStep = 3;
	sample.erase(4);
	assert(sample.gain != 0.0f && sample.divisions[3] == 4);
	sample.erase(3);
	assert(sample.gain == 0.0f && sample.divisions[3] == 0);

	sample.trigger(-1.0f);
	assert(sample.process() == 0.0f);
	assert(sample.process() == 0.5f);
	assert(sample.process() == 1.0f);
	assert(sample.process() == 0.0f);

	Sample rhythm("rhythm", "test.wav");
	rhythm.beatPhase = 0.01;
	rhythm.divisions[0] = 4;
	rhythm.divisions[2] = 4;
	rhythm.divisions[62] = 4;
	assert(crossedBeat(rhythm, 0.0, 0.01) == 0);
	assert(crossedBeat(rhythm, 0.01, 0.02) == -1);
	assert(crossedBeat(rhythm, 0.0, 0.05) == 2);
	assert(crossedBeat(rhythm, 0.05, 0.01) == 0);
	assert(crossedBeat(rhythm, 0.01, 0.0) == -1);
	assert(crossedBeat(rhythm, 0.95, 1.01) == 0);
	assert(crossedBeat(rhythm, 0.02, -0.03) == 62);
	rhythm.erase(0);
	assert(crossedBeat(rhythm, 0.0, 0.01) == -1);
	rhythm.beatPhase = 1.0;
	rhythm.divisions[0] = 4;
	assert(crossedBeat(rhythm, 0.99, 1.0) == 0);
	assert(crossedBeat(rhythm, 0.01, 0.0) == 0);
	Transport transport;
	transport.seek(0.99999);
	const double next = transport.next(120, 48000);
	assert(next > 1.0 && crossedBeat(rhythm, transport.position(), next) == 0);
	transport.advanceTo(next);
	assert(transport.position() >= 0.0 && transport.position() < 0.001);
	Sample scrub("scrub", "test.wav");
	for(unsigned int i = 0; i < kSteps; i += 2)
		scrub.divisions[i] = 4;
	unsigned int forwardHits = 0, reverseHits = 0;
	for(int i = 0; i < 480; ++i) {
		forwardHits += crossedBeat(scrub, i / 480.0, (i + 1) / 480.0) >= 0;
		reverseHits += crossedBeat(scrub, 1.0 - i / 480.0, 1.0 - (i + 1) / 480.0) >= 0;
	}
	assert(forwardHits == 32 && reverseHits == 32);

	Clock clock;
	assert(clock.tick(120, 48000) == 0);
	for(int i = 1; i < 1500; ++i)
		assert(clock.tick(120, 48000) == -1);
	assert(clock.tick(120, 48000) == 1);
	// A tempo change preserves progress through the current step.
	for(int i = 1; i < 750; ++i)
		assert(clock.tick(120, 48000) == -1);
	for(int i = 0; i < 375; ++i)
		assert(clock.tick(240, 48000) == -1);
	assert(clock.tick(240, 48000) == 2);

	for(unsigned int division = 1; division <= 4; ++division) {
		Clock bar;
		unsigned int triggered = 0, positions = 0;
		for(int n = 0; n < 96000; ++n) {
			const int position = bar.tick(120, 48000);
			if(position >= 0) {
				++positions;
				if(shouldTrigger(position, division))
					++triggered;
			}
		}
		assert(positions == 64 && triggered == noteDenominator(division));
	}
	// A gap prevents new triggers even when a division boundary is reached.
	unsigned char pattern[kSteps] = {};
	pattern[0] = 4;
	pattern[4] = 4;
	unsigned int triggers = 0;
	for(unsigned int position = 0; position < kSteps; ++position)
		triggers += shouldTrigger(position, pattern[position]);
	assert(triggers == 2);
}
