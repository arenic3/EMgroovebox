#include "../StepSequencer.h"
#include <cassert>
#include <cmath>

int main()
{
	using namespace groove;
	assert(stepFromPot(-1.0f) == 0);
	assert(stepFromPot(0.5f) == 8);
	assert(stepFromPot(1.0f) == 15);
	assert(velocityFromPot(0.0f) == 0);
	assert(velocityFromPot(0.5f) == 64);
	assert(velocityFromPot(1.0f) == 127);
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
	assert(sample.velocity[0] == 0);
	sample.audio = {1.0f, 0.0f};
	sample.rateRatio = 0.5f;
	sample.trigger(127);
	assert(sample.process() == 1.0f);
	assert(sample.process() == 0.5f);
	assert(sample.process() == 0.0f);
	assert(sample.process() == 0.0f);
	assert(sample.process() == 0.0f);
	sample.trigger(64);
	assert(std::fabs(sample.process() - 64.0f / 127.0f) < 0.00001f);
	sample.velocity[3] = 127;
	sample.playingStep = 3;
	sample.erase(4);
	assert(sample.gain != 0.0f && sample.velocity[3] == 127);
	sample.erase(3);
	assert(sample.gain == 0.0f && sample.velocity[3] == 0);

	Clock clock;
	assert(clock.tick(120, 48000) == 0);
	for(int i = 1; i < 6000; ++i)
		assert(clock.tick(120, 48000) == -1);
	assert(clock.tick(120, 48000) == 1);
	// A tempo change preserves progress through the current step.
	for(int i = 1; i < 3000; ++i)
		assert(clock.tick(120, 48000) == -1);
	for(int i = 0; i < 1500; ++i)
		assert(clock.tick(240, 48000) == -1);
	assert(clock.tick(240, 48000) == 2);
}
