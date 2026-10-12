#ifndef EMGROOVEBOX_RESONANT_FILTER_H
#define EMGROOVEBOX_RESONANT_FILTER_H

#include <cmath>

class ResonantFilter {
public:
	ResonantFilter() : sampleRate_(44100.0f), integrator1_(0.0f), integrator2_(0.0f) {}

	void setup(float sampleRate)
	{
		sampleRate_ = sampleRate > 0.0f ? sampleRate : 44100.0f;
		reset();
	}

	void reset()
	{
		integrator1_ = 0.0f;
		integrator2_ = 0.0f;
	}

	float process(float input, float cutoff, float resonance)
	{
		const float minimumCutoff = 20.0f;
		const float maximumCutoff = sampleRate_ * 0.45f;
		if(cutoff < minimumCutoff)
			cutoff = minimumCutoff;
		else if(cutoff > maximumCutoff)
			cutoff = maximumCutoff;
		if(resonance < 0.0f)
			resonance = 0.0f;
		else if(resonance > 0.95f)
			resonance = 0.95f;

		const float g = tanf(static_cast<float>(M_PI) * cutoff / sampleRate_);
		const float damping = 2.0f - 2.0f * resonance;
		const float a1 = 1.0f / (1.0f + g * (g + damping));
		const float v1 = a1 * (integrator1_ + g * (input - integrator2_));
		const float v2 = integrator2_ + g * v1;
		integrator1_ = 2.0f * v1 - integrator1_;
		integrator2_ = 2.0f * v2 - integrator2_;
		return v2;
	}

private:
	float sampleRate_;
	float integrator1_;
	float integrator2_;
};

#endif
