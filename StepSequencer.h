#ifndef EMGROOVEBOX_STEP_SEQUENCER_H
#define EMGROOVEBOX_STEP_SEQUENCER_H

#include <cmath>
#include <cstddef>
#include <vector>

namespace groove {

const unsigned int kSteps = 64;

inline float clamp01(float value)
{
	return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

inline unsigned int stepFromPot(float value)
{
	const unsigned int step = static_cast<unsigned int>(clamp01(value) * kSteps);
	return step < kSteps ? step : kSteps - 1;
}

inline unsigned int divisionFromPot(float value)
{
	const unsigned int band = static_cast<unsigned int>(clamp01(value) * 4.0f);
	return band < 4 ? band + 1 : 4;
}

inline unsigned int noteDenominator(unsigned int division)
{
	return 1u << (division + 1);
}

inline bool shouldTrigger(unsigned int position, unsigned int division)
{
	return division >= 1 && division <= 4 &&
		position % (64 / noteDenominator(division)) == 0;
}

class PotSmoother {
public:
	PotSmoother() : coefficient_(1.0f), value_(0.0f), initialized_(false) {}
	void setup(float sampleRate, float seconds)
	{
		coefficient_ = seconds > 0.0f ? 1.0f - expf(-1.0f / (seconds * sampleRate)) : 1.0f;
		initialized_ = false;
	}
	float process(float input)
	{
		if(!initialized_) {
			value_ = input;
			initialized_ = true;
		} else {
			value_ += coefficient_ * (input - value_);
		}
		return value_;
	}
private:
	float coefficient_, value_;
	bool initialized_;
};

class PotQuantizer {
public:
	PotQuantizer(unsigned int bins, float hysteresis)
		: bins_(bins), hysteresis_(hysteresis), value_(0), initialized_(false) {}
	unsigned int process(float input)
	{
		input = clamp01(input);
		if(!initialized_) {
			value_ = static_cast<unsigned int>(input * bins_);
			if(value_ >= bins_) value_ = bins_ - 1;
			initialized_ = true;
		} else {
			while(value_ + 1 < bins_ && input >= (value_ + 1.0f) / bins_ + hysteresis_)
				++value_;
			while(value_ > 0 && input < value_ / static_cast<float>(bins_) - hysteresis_)
				--value_;
		}
		return value_;
	}
private:
	unsigned int bins_;
	float hysteresis_;
	unsigned int value_;
	bool initialized_;
};

inline int bpmFromPosition(float value, int minimum, int maximum)
{
	return minimum + static_cast<int>(clamp01(value) * (maximum - minimum) + 0.5f);
}

class Encoder {
public:
	Encoder() : previous_(0), initialized_(false), transitions_(0) {}

	// Returns one detent after four consecutive quadrature transitions.
	int update(bool a, bool b)
	{
		const unsigned int current = (static_cast<unsigned int>(a) << 1) | b;
		if(!initialized_) {
			previous_ = current;
			initialized_ = true;
			return 0;
		}
		static const int delta[16] = {
			0, -1, 1, 0, 1, 0, 0, -1,
			-1, 0, 0, 1, 0, 1, -1, 0
		};
		const int movement = delta[(previous_ << 2) | current];
		if(current != previous_ && movement == 0)
			transitions_ = 0;
		else
			transitions_ += movement;
		previous_ = current;
		if(transitions_ >= 4) {
			transitions_ = 0;
			return 1;
		}
		if(transitions_ <= -4) {
			transitions_ = 0;
			return -1;
		}
		return 0;
	}

private:
	unsigned int previous_;
	bool initialized_;
	int transitions_;
};

class Button {
public:
	Button() : initialized_(false), stable_(false), candidate_(false), count_(0) {}

	bool update(bool pressed, unsigned int debounceSamples)
	{
		if(!initialized_) {
			initialized_ = true;
			stable_ = candidate_ = pressed;
			return false;
		}
		if(pressed != candidate_) {
			candidate_ = pressed;
			count_ = 0;
		} else if(count_ < debounceSamples) {
			++count_;
		}
		if(count_ >= debounceSamples && stable_ != candidate_) {
			stable_ = candidate_;
			return stable_;
		}
		return false;
	}

private:
	bool initialized_, stable_, candidate_;
	unsigned int count_;
};

struct Sample {
	Sample(const char* sampleName, const char* sampleFilename)
		: name(sampleName), filename(sampleFilename) {}

	const char* name;
	const char* filename;
	std::vector<float> audio;
	float rateRatio = 1.0f;
	double position = 0.0;
	float gain = 0.0f;
	int playingStep = -1;
	unsigned char divisions[kSteps] = {};

	void trigger()
	{
		position = 0.0;
		gain = 1.0f;
	}

	void erase(unsigned int step)
	{
		divisions[step] = 0;
		if(playingStep == static_cast<int>(step))
			gain = 0.0f;
	}

	float process()
	{
		if(gain == 0.0f || position >= audio.size()) {
			gain = 0.0f;
			return 0.0f;
		}
		const size_t index = static_cast<size_t>(position);
		const size_t next = index + 1 < audio.size() ? index + 1 : index;
		const float fraction = static_cast<float>(position - index);
		const float output = (audio[index] + (audio[next] - audio[index]) * fraction) * gain;
		position += rateRatio;
		return output;
	}
};

class Clock {
public:
	Clock() : phase_(0.0), next_(0), first_(true) {}

	// 64 positions per four-beat loop; phase is retained when tempo changes.
	int tick(int bpm, float sampleRate)
	{
		int step = -1;
		const double threshold = 60.0 * sampleRate;
		if(first_ || phase_ >= threshold) {
			if(!first_)
				phase_ -= threshold;
			first_ = false;
			step = next_;
			next_ = (next_ + 1) % kSteps;
		}
		phase_ += bpm * 16.0;
		return step;
	}

private:
	double phase_;
	unsigned int next_;
	bool first_;
};

} // namespace groove

#endif
