#include "../Effects.h"
#include <cassert>
#include <cmath>

int main()
{
	typedef groove::EffectControls<2> Controls;
	Controls control;
	assert(control.effect() == Controls::Bpm && control.bpm() == 120);
	assert(control.reverbPreset() == 0 && control.volumePreset() == 2);
	control.press(false);
	assert(control.bpm() == 120);
	control.touch(true, 1.0f);
	assert(control.bpm() == 240);
	control.turn(1, true);
	control.touch(true, 1.0f);
	assert(control.effect() == Controls::Reverb && std::fabs(control.wet() - 0.3f) < 0.001f);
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
	assert(control.reverbPreset() == 3);
	control.press(false);
	assert(control.reverbPreset() == 0);
	control.turn(1, false);
	assert(control.effect() == Controls::Volume);
	control.press(false);
	assert(control.volumePreset() == 0 && control.volume() == 0);
	control.press(false);
	assert(control.volumePreset() == 1 && control.volume() == 0.5f);
	control.press(false);
	assert(control.volumePreset() == 2 && control.volume() == 1);
	control.touch(true, 0.25f);
	assert(control.volume() == 0.25f);
	control.turn(1, true);
	control.touch(true, 0.0f);
	assert(control.effect() == Controls::Pan && control.pan() == 0.5f);
	control.touch(false, 0);
	control.touch(true, 0.0f);
	assert(control.pan() == 0.0f);
	control.turn(1, true);
	control.touch(true, 0.75f);
	assert(!control.jogging());
	control.touch(false, 0);
	control.touch(true, 0.75f);
	assert(control.jogging() && control.jog() == 0.75f);
	control.touch(false, 0);
	assert(!control.jogging());
	control.turn(1, false);
	assert(control.effect() == Controls::Bpm);
	control.turn(1, false);
	control.turn(-1, false);
	assert(control.bpm() == 240 && std::fabs(control.wet() - 0.75f) < 0.001f);
	control.touch(true, 0.0f);
	assert(control.bpm() == 60);

	Controls perSample;
	perSample.turn(1, false);
	perSample.press(false);
	perSample.touch(true, 0.8f);
	perSample.selectSample(1, true);
	assert(perSample.reverbPreset() == 0 && perSample.wet() == 0.3f);
	perSample.touch(true, 0.1f);
	assert(perSample.wet() == 0.3f);
	perSample.touch(false, 0);
	perSample.press(false);
	perSample.press(false);
	perSample.touch(true, 0.2f);
	perSample.touch(false, 0);
	perSample.turn(1, false);
	perSample.press(false);
	perSample.touch(true, 0.4f);
	perSample.touch(false, 0);
	perSample.turn(1, false);
	perSample.touch(true, 1.0f);
	perSample.selectSample(0, true);
	assert(perSample.reverbPreset() == 1 && perSample.wet() == 0.8f);
	assert(perSample.volume() == 1.0f && perSample.pan() == 0.5f);
	perSample.touch(true, 0.0f);
	assert(perSample.pan() == 0.5f);
	perSample.touch(false, 0);
	perSample.touch(true, 0.0f);
	assert(perSample.pan() == 0.0f);
	perSample.selectSample(1, true);
	assert(perSample.reverbPreset() == 2 && perSample.wet() == 0.2f);
	assert(perSample.volumePreset() == 0 && perSample.volume() == 0.4f && perSample.pan() == 1.0f);
	perSample.turn(1, true);
	perSample.touch(false, 0);
	perSample.touch(true, 0.7f);
	assert(perSample.jogging() && perSample.jog() == 0.7f);
	perSample.selectSample(0, true);
	assert(perSample.jogging() && perSample.jog() == 0.7f);

	groove::SampleChannel channels[2];
	groove::SampleEffects settings[2];
	settings[0].pan = 0.0f;
	settings[1].pan = 1.0f;
	settings[1].volume = 0.0f;
	for(int i = 0; i < 2; ++i) channels[i].setup(48000);
	for(int i = 0; i < 15000; ++i) {
		float left = 0, right = 0;
		channels[0].process(0, settings[0], left, right);
		channels[1].process(0, settings[1], left, right);
	}
	float left = 0, right = 0;
	channels[0].process(1, settings[0], left, right);
	channels[1].process(1, settings[1], left, right);
	assert(left > 0.99f && right < 0.001f);
	settings[0].reverbPreset = 3;
	settings[0].wet = 1.0f;
	settings[1].volume = 1.0f;
	channels[0].setup(48000);
	channels[1].setup(48000);
	double reverbEnergy = 0, bypassEnergy = 0;
	for(int i = 0; i < 48000; ++i) {
		left = right = 0;
		channels[0].process(i == 0 ? 1.0f : 0.0f, settings[0], left, right);
		if(i > 12000) reverbEnergy += left * left + right * right;
		left = right = 0;
		channels[1].process(i == 0 ? 1.0f : 0.0f, settings[1], left, right);
		if(i > 12000) bypassEnergy += left * left + right * right;
	}
	assert(reverbEnergy > 0 && bypassEnergy == 0);
	left = right = 0;
	channels[1].process(0, settings[1], left, right);
	assert(left == 0 && right == 0);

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
	double middleEnergy = 0;
	for(int i = 0; i < 96000; ++i) {
		const float out = reverb.process(i == 0 ? 1.0f : 0.0f, 2, 1.0f);
		assert(std::isfinite(out));
		if(i > 12000) middleEnergy += out * out;
	}
	reverb.setup(48000);
	double cathedralEnergy = 0;
	for(int i = 0; i < 96000; ++i) {
		const float out = reverb.process(i == 0 ? 1.0f : 0.0f, 3, 1.0f);
		assert(std::isfinite(out));
		if(i > 12000) cathedralEnergy += out * out;
	}
	assert(roomEnergy > 0 && middleEnergy > roomEnergy && cathedralEnergy > middleEnergy);
	for(int i = 0; i < 480000; ++i)
		assert(std::isfinite(reverb.process(0.8f, 3, 1.0f)));
}
