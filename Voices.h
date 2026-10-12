#ifndef EMGROOVEBOX_VOICES_H
#define EMGROOVEBOX_VOICES_H

#include <cmath>
#include "ResonantFilter.h"

static const bool kAcidUsesSquareWave = false;

class KickVoice {
public:
	KickVoice()
		: sampleRate_(44100.0f), phase_(0.0f), amplitude_(0.0f), pitchEnvelope_(0.0f),
		  amplitudeDecay_(0.0f), pitchDecay_(0.0f)
	{
	}

	void setup(float sampleRate)
	{
		sampleRate_ = sampleRate;
		amplitudeDecay_ = expf(-1.0f / (0.12f * sampleRate_));
		pitchDecay_ = expf(-1.0f / (0.025f * sampleRate_));
	}

	void trigger()
	{
		amplitude_ = 1.0f;
		pitchEnvelope_ = 1.0f;
	}

	float process()
	{
		const float frequency = 46.0f + 150.0f * pitchEnvelope_;
		phase_ += 2.0f * static_cast<float>(M_PI) * frequency / sampleRate_;
		if(phase_ >= 2.0f * static_cast<float>(M_PI))
			phase_ -= 2.0f * static_cast<float>(M_PI);
		const float output = sinf(phase_) * amplitude_ * 0.85f;
		amplitude_ *= amplitudeDecay_;
		pitchEnvelope_ *= pitchDecay_;
		return output;
	}

private:
	float sampleRate_;
	float phase_;
	float amplitude_;
	float pitchEnvelope_;
	float amplitudeDecay_;
	float pitchDecay_;
};

class SnareVoice {
public:
	SnareVoice()
		: sampleRate_(44100.0f), noiseState_(0x6d2b79f5u), tonePhase_(0.0f),
		  noiseEnvelope_(0.0f), toneEnvelope_(0.0f), noiseDecay_(0.0f), toneDecay_(0.0f)
	{
	}

	void setup(float sampleRate)
	{
		sampleRate_ = sampleRate;
		noiseDecay_ = expf(-1.0f / (0.15f * sampleRate_));
		toneDecay_ = expf(-1.0f / (0.08f * sampleRate_));
	}

	void trigger()
	{
		noiseEnvelope_ = 1.0f;
		toneEnvelope_ = 1.0f;
	}

	float process()
	{
		noiseState_ ^= noiseState_ << 13;
		noiseState_ ^= noiseState_ >> 17;
		noiseState_ ^= noiseState_ << 5;
		const float noise = static_cast<float>(noiseState_ & 0xffffu) / 32767.5f - 1.0f;
		tonePhase_ += 2.0f * static_cast<float>(M_PI) * 185.0f / sampleRate_;
		if(tonePhase_ >= 2.0f * static_cast<float>(M_PI))
			tonePhase_ -= 2.0f * static_cast<float>(M_PI);
		const float output = (noise * noiseEnvelope_ * 0.65f
				+ sinf(tonePhase_) * toneEnvelope_ * 0.35f) * 0.55f;
		noiseEnvelope_ *= noiseDecay_;
		toneEnvelope_ *= toneDecay_;
		return output;
	}

private:
	float sampleRate_;
	unsigned int noiseState_;
	float tonePhase_;
	float noiseEnvelope_;
	float toneEnvelope_;
	float noiseDecay_;
	float toneDecay_;
};

class ClosedHatVoice {
public:
	ClosedHatVoice()
		: sampleRate_(44100.0f), noiseState_(0x1f123bb5u), lowpass_(0.0f), envelope_(0.0f),
		  lowpassCoefficient_(0.0f), envelopeDecay_(0.0f)
	{
	}

	void setup(float sampleRate)
	{
		sampleRate_ = sampleRate;
		lowpassCoefficient_ = 1.0f - expf(-2.0f * static_cast<float>(M_PI) * 5000.0f / sampleRate_);
		envelopeDecay_ = expf(-1.0f / (0.035f * sampleRate_));
	}
	void trigger() { envelope_ = 1.0f; }

	float process()
	{
		noiseState_ ^= noiseState_ << 13;
		noiseState_ ^= noiseState_ >> 17;
		noiseState_ ^= noiseState_ << 5;
		const float noise = static_cast<float>(noiseState_ & 0xffffu) / 32767.5f - 1.0f;
		lowpass_ += lowpassCoefficient_ * (noise - lowpass_);
		const float highpass = noise - lowpass_;
		const float output = highpass * envelope_ * 0.20f;
		envelope_ *= envelopeDecay_;
		return output;
	}

private:
	float sampleRate_;
	unsigned int noiseState_;
	float lowpass_;
	float envelope_;
	float lowpassCoefficient_;
	float envelopeDecay_;
};

class AcidVoice {
public:
	AcidVoice()
		: sampleRate_(44100.0f), phase_(0.0f), frequency_(65.406f), targetFrequency_(65.406f),
		  frequencyStep_(0.0f), glideSamples_(0.0f), envelope_(0.0f), accentGain_(1.0f),
		  envelopeDecay_(0.0f), filter_()
	{
	}

	void setup(float sampleRate)
	{
		sampleRate_ = sampleRate;
		envelopeDecay_ = expf(-1.0f / (0.10f * sampleRate_));
		filter_.setup(sampleRate);
	}

	void trigger(int midiNote, bool accent, bool slide, float slideSamples)
	{
		targetFrequency_ = 440.0f * powf(2.0f, (midiNote - 69) / 12.0f);
		if(slide && envelope_ > 0.001f) {
			glideSamples_ = slideSamples > 1.0f ? slideSamples : 1.0f;
			frequencyStep_ = (targetFrequency_ - frequency_) / glideSamples_;
		} else {
			frequency_ = targetFrequency_;
			frequencyStep_ = 0.0f;
			glideSamples_ = 0.0f;
			envelope_ = 1.0f;
		}
		accentGain_ = accent ? 1.0f : 0.72f;
	}

	float process(float resonance)
	{
		if(glideSamples_ > 0.0f) {
			frequency_ += frequencyStep_;
			glideSamples_ -= 1.0f;
			if(glideSamples_ <= 0.0f) {
				frequency_ = targetFrequency_;
				frequencyStep_ = 0.0f;
			}
		}
		phase_ += frequency_ / sampleRate_;
		if(phase_ >= 1.0f)
			phase_ -= 1.0f;
		const float oscillator = kAcidUsesSquareWave
				? (phase_ < 0.5f ? 1.0f : -1.0f) : (2.0f * phase_ - 1.0f);
		const float cutoff = 180.0f + 2100.0f * envelope_ * accentGain_;
		const float output = filter_.process(oscillator * envelope_ * accentGain_, cutoff, resonance);
		envelope_ *= envelopeDecay_;
		return output * 0.72f;
	}

private:
	float sampleRate_;
	float phase_;
	float frequency_;
	float targetFrequency_;
	float frequencyStep_;
	float glideSamples_;
	float envelope_;
	float accentGain_;
	float envelopeDecay_;
	ResonantFilter filter_;
};

#endif
