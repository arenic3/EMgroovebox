#include "../Effects.h"
#include <cassert>
#include <cmath>

int main()
{
	groove::EffectControls control;
	assert(control.effect() == groove::EffectControls::Bpm && control.bpm() == 120);
	assert(control.bpmPreset() == 4 && control.reverbPreset() == 0);
	control.press(false);
	assert(control.bpm() == 140 && control.bpmPreset() == 5);
	for(int i = 0; i < 6; ++i) control.press(false);
	assert(control.bpm() == 60 && control.bpmPreset() == 1);
	control.touch(true, 1.0f);
	assert(control.bpm() == 240);
	control.turn(1, true);
	control.touch(true, 1.0f);
	assert(control.effect() == groove::EffectControls::Reverb && std::fabs(control.wet() - 0.3f) < 0.001f);
	control.touch(false, 0);
	control.touch(true, 0.75f);
	assert(std::fabs(control.wet() - 0.75f) < 0.001f);
	control.press(true);
	assert(control.reverbPreset() == 1);
	control.touch(true, 0.1f);
	assert(std::fabs(control.wet() - 0.75f) < 0.001f);
	control.touch(false, 0);
	control.press(false);
	assert(control.reverbPreset() == 2);
	control.press(false);
	assert(control.reverbPreset() == 0);
	control.turn(-1, false);
	assert(control.bpm() == 240 && std::fabs(control.wet() - 0.75f) < 0.001f);
	control.touch(true, 0.0f);
	assert(control.bpm() == 60);

	groove::Reverb reverb;
	reverb.setup(48000);
	for(int i = 0; i < 48000; ++i)
		assert(reverb.process(i == 0 ? 1.0f : 0.0f, 0, 1.0f) == (i == 0 ? 1.0f : 0.0f));
	reverb.setup(48000);
	double roomEnergy = 0;
	for(int i = 0; i < 96000; ++i) {
		const float out = reverb.process(i == 0 ? 1.0f : 0.0f, 1, 1.0f);
		assert(std::isfinite(out));
		if(i > 12000) roomEnergy += out * out;
	}
	reverb.setup(48000);
	double cathedralEnergy = 0;
	for(int i = 0; i < 96000; ++i) {
		const float out = reverb.process(i == 0 ? 1.0f : 0.0f, 2, 1.0f);
		assert(std::isfinite(out));
		if(i > 12000) cathedralEnergy += out * out;
	}
	assert(roomEnergy > 0 && cathedralEnergy > roomEnergy);
	for(int i = 0; i < 480000; ++i)
		assert(std::isfinite(reverb.process(0.8f, 2, 1.0f)));
}
