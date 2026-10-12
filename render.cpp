#include <Bela.h>
#include <libraries/Scope/Scope.h>
#include <cmath>

#include "EMInput.h"
#include "Sequencer.h"
#include "Voices.h"

namespace {

const float kBpm = 120.0f;
const float kSwing = 0.08f;

Sequencer gSequencer;
EMInput gEMInput;
KickVoice gKick;
SnareVoice gSnare;
ClosedHatVoice gHat;
AcidVoice gAcid;
Scope gScope;
float gSamplesUntilStep = 0.0f;

float stepDuration(unsigned int stepIndex, float sampleRate)
{
	const float swing = kSwing < 0.0f ? 0.0f : (kSwing > 0.45f ? 0.45f : kSwing);
	const float sixteenthSamples = sampleRate * 60.0f / kBpm / 4.0f;
	return sixteenthSamples * ((stepIndex % 2 == 0) ? (1.0f + swing) : (1.0f - swing));
}

float softClip(float input)
{
	return tanhf(input);
}

} // namespace

bool setup(BelaContext *context, void *)
{
	if(kBpm <= 0.0f)
		return false;

	gEMInput.setup(context->audioSampleRate);
	gKick.setup(context->audioSampleRate);
	gSnare.setup(context->audioSampleRate);
	gHat.setup(context->audioSampleRate);
	gAcid.setup(context->audioSampleRate);
	gScope.setup(2, context->audioSampleRate);
	gSamplesUntilStep = 0.0f;
	return true;
}

void render(BelaContext *context, void *)
{
	for(unsigned int n = 0; n < context->audioFrames; ++n) {
		float analogValue = 0.5f;
		if(context->analogInChannels > 0 && context->analogFrames > 0) {
			const unsigned int analogFrame = n * context->analogFrames / context->audioFrames;
			analogValue = analogRead(context, analogFrame, 0);
		}
		const float emLevel = gEMInput.process(analogValue);
		const float resonance = gEMInput.resonance();

		if(gSamplesUntilStep <= 0.0f) {
			const PatternStep step = gSequencer.next();
			if(step.kick)
				gKick.trigger();
			if(step.snare)
				gSnare.trigger();
			if(step.hat)
				gHat.trigger();
			if(step.bassNote > 0)
				gAcid.trigger(step.bassNote, step.accent, step.slide,
						stepDuration(step.index, context->audioSampleRate));
			gSamplesUntilStep += stepDuration(step.index, context->audioSampleRate);
		}

		const float mixed = gKick.process() + gSnare.process() + gHat.process()
				+ gAcid.process(resonance);
		const float output = softClip(mixed * 0.8f);
		for(unsigned int channel = 0; channel < context->audioOutChannels; ++channel)
			audioWrite(context, n, channel, output);
		gScope.log(output, emLevel);
		gSamplesUntilStep -= 1.0f;
	}
}

void cleanup(BelaContext *, void *)
{
}
