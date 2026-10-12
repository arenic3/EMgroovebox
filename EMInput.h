#ifndef EMGROOVEBOX_EM_INPUT_H
#define EMGROOVEBOX_EM_INPUT_H

#include <cmath>

class EMInput {
public:
	EMInput()
		: sampleRate_(44100.0f), level_(0.0f), attackCoefficient_(0.0f),
		  releaseCoefficient_(0.0f)
	{
	}

	void setup(float sampleRate)
	{
		sampleRate_ = sampleRate > 0.0f ? sampleRate : 44100.0f;
		attackCoefficient_ = coefficient(0.010f);
		releaseCoefficient_ = coefficient(0.250f);
	}

	float process(float analogValue)
	{
		if(analogValue < 0.0f)
			analogValue = 0.0f;
		else if(analogValue > 1.0f)
			analogValue = 1.0f;

		const float absoluteSignal = fabsf((analogValue - 0.5f) * 2.0f);
		const float smoothing = absoluteSignal > level_ ? attackCoefficient_ : releaseCoefficient_;
		level_ += smoothing * (absoluteSignal - level_);
		return level_;
	}

	float resonance() const
	{
		const float inputFloor = 0.004f;
		const float inputCeiling = 0.120f;
		const float minimumResonance = 0.08f;
		const float maximumResonance = 0.92f;
		float normalized = (level_ - inputFloor) / (inputCeiling - inputFloor);
		if(normalized < 0.0f)
			normalized = 0.0f;
		else if(normalized > 1.0f)
			normalized = 1.0f;
		return minimumResonance + normalized * (maximumResonance - minimumResonance);
	}

	float level() const { return level_; }

private:
	float coefficient(float seconds) const
	{
		return 1.0f - expf(-1.0f / (seconds * sampleRate_));
	}

	float sampleRate_;
	float level_;
	float attackCoefficient_;
	float releaseCoefficient_;
};

#endif
