#pragma once

#include <cmath>
#include <vector>
#include "StepSequencer.h"

namespace groove {

struct SampleEffects {
	unsigned int reverbPreset = 0;
	unsigned int volumePreset = 2;
	float wet = 0.3f;
	float volume = 1.0f;
	float pan = 0.5f;
};

template <unsigned int SampleCount>
class EffectControls {
public:
	enum Effect { Bpm = 0, Reverb = 1, Volume = 2, Pan = 3, Jog = 4, Count = 5 };
	Effect effect() const { return effect_; }
	int bpm() const { return bpm_; }
	unsigned int reverbPreset() const { return samples_[selected_].reverbPreset; }
	float wet() const { return samples_[selected_].wet; }
	float volume() const { return samples_[selected_].volume; }
	float pan() const { return samples_[selected_].pan; }
	const SampleEffects& sample(unsigned int index) const { return samples_[index]; }
	float jog() const { return jog_; }
	bool jogging() const { return effect_ == Jog && touching_ && armed_; }
	unsigned int volumePreset() const { return samples_[selected_].volumePreset; }

	void selectSample(unsigned int index, bool touchActive)
	{
		if(index == selected_) return;
		selected_ = index;
		if(touchActive && (effect_ == Reverb || effect_ == Volume || effect_ == Pan))
			armed_ = false;
	}

	void turn(int direction, bool touchActive)
	{
		if(direction == 0) return;
		effect_ = static_cast<Effect>((static_cast<int>(effect_) + Count +
			(direction > 0 ? 1 : -1)) % Count);
		if(touchActive) armed_ = false;
	}

	void press(bool touchActive)
	{
		SampleEffects& sample = samples_[selected_];
		if(effect_ == Reverb)
			sample.reverbPreset = (sample.reverbPreset + 1) % 4;
		else if(effect_ == Volume) {
			sample.volumePreset = (sample.volumePreset + 1) % 3;
			sample.volume = sample.volumePreset * 0.5f;
		} else return;
		if(touchActive) armed_ = false;
	}

	void touch(bool active, float position)
	{
		touching_ = active;
		if(!active) {
			armed_ = true;
			return;
		}
		if(!armed_) return;
		if(effect_ == Bpm)
			bpm_ = bpmFromPosition(position, 60, 240);
		else if(effect_ == Reverb)
			samples_[selected_].wet = clamp01(position);
		else if(effect_ == Volume)
			samples_[selected_].volume = clamp01(position);
		else if(effect_ == Pan)
			samples_[selected_].pan = clamp01(position);
		else if(effect_ == Jog)
			jog_ = clamp01(position);
	}

private:
	Effect effect_ = Bpm;
	int bpm_ = 120;
	SampleEffects samples_[SampleCount];
	unsigned int selected_ = 0;
	float jog_ = 0.0f;
	bool armed_ = true;
	bool touching_ = false;
};

class Reverb {
	struct Comb {
		std::vector<float> buffer;
		size_t index = 0;
		float filtered = 0;
		float process(float input, float feedback, float damping)
		{
			const float output = buffer[index];
			filtered += damping * (output - filtered);
			buffer[index] = input + filtered * feedback;
			if(++index == buffer.size()) index = 0;
			return output;
		}
	};
	struct Allpass {
		std::vector<float> buffer;
		size_t index = 0;
		float process(float input)
		{
			const float delayed = buffer[index];
			const float output = delayed - input;
			buffer[index] = input + delayed * 0.5f;
			if(++index == buffer.size()) index = 0;
			return output;
		}
	};
public:
	void setup(float sampleRate)
	{
		const float combTimes[] = {0.0297f, 0.0371f, 0.0411f, 0.0437f};
		const float allpassTimes[] = {0.005f, 0.0017f};
		for(unsigned int i = 0; i < 4; ++i) {
			const size_t length = static_cast<size_t>(sampleRate * combTimes[i]);
			combs_[i].buffer.assign(length ? length : 1, 0.0f);
			combs_[i].index = 0;
			combs_[i].filtered = 0;
		}
		for(unsigned int i = 0; i < 2; ++i) {
			const size_t length = static_cast<size_t>(sampleRate * allpassTimes[i]);
			allpasses_[i].buffer.assign(length ? length : 1, 0.0f);
			allpasses_[i].index = 0;
		}
		coefficient_ = 1.0f - expf(-1.0f / (0.03f * sampleRate));
		mix_ = 0.0f;
		feedback_ = 0.55f;
	}

	float process(float dry, unsigned int preset, float wet)
	{
		const float targetMix = preset == 0 ? 0.0f : clamp01(wet);
		const float targetFeedback = preset == 3 ? 0.96f : (preset == 2 ? 0.78f : 0.55f);
		mix_ += coefficient_ * (targetMix - mix_);
		feedback_ += coefficient_ * (targetFeedback - feedback_);
		float reverberated = 0.0f;
		for(unsigned int i = 0; i < 4; ++i)
			reverberated += combs_[i].process(dry * 0.25f, feedback_, 0.55f);
		for(unsigned int i = 0; i < 2; ++i)
			reverberated = allpasses_[i].process(reverberated);
		return dry * (1.0f - mix_) + reverberated * mix_;
	}

private:
	Comb combs_[4];
	Allpass allpasses_[2];
	float coefficient_ = 0.0f, mix_ = 0.0f, feedback_ = 0.55f;
};

class SampleChannel {
public:
	void setup(float sampleRate)
	{
		reverb_.setup(sampleRate);
		coefficient_ = 1.0f - expf(-1.0f / (0.03f * sampleRate));
		volume_ = 1.0f;
		pan_ = 0.5f;
	}

	void process(float input, const SampleEffects& settings, float& left, float& right)
	{
		const float processed = reverb_.process(input, settings.reverbPreset, settings.wet);
		volume_ += coefficient_ * (settings.volume - volume_);
		pan_ += coefficient_ * (settings.pan - pan_);
		const float angle = pan_ * 1.57079632679f;
		left += processed * volume_ * cosf(angle);
		right += processed * volume_ * sinf(angle);
	}

private:
	Reverb reverb_;
	float coefficient_ = 0.0f, volume_ = 1.0f, pan_ = 0.5f;
};

} // namespace groove
