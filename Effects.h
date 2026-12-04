#pragma once

#include <cmath>
#include <vector>
#include "StepSequencer.h"

namespace groove {

class EffectControls {
public:
	enum Effect { Bpm = 0, Reverb = 1, Volume = 2, Pan = 3, Jog = 4, Count = 5 };
	Effect effect() const { return effect_; }
	int bpm() const { return bpm_; }
	unsigned int reverbPreset() const { return reverbPreset_; }
	float wet() const { return wet_; }
	float volume() const { return volume_; }
	float pan() const { return pan_; }
	float jog() const { return jog_; }
	bool jogging() const { return effect_ == Jog && touching_ && armed_; }
	unsigned int volumePreset() const { return volumePreset_; }

	void turn(int direction, bool touchActive)
	{
		if(direction == 0) return;
		effect_ = static_cast<Effect>((static_cast<int>(effect_) + Count +
			(direction > 0 ? 1 : -1)) % Count);
		if(touchActive) armed_ = false;
	}

	void press(bool touchActive)
	{
		if(effect_ == Reverb)
			reverbPreset_ = (reverbPreset_ + 1) % 4;
		else if(effect_ == Volume) {
			volumePreset_ = (volumePreset_ + 1) % 3;
			volume_ = volumePreset_ * 0.5f;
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
			wet_ = clamp01(position);
		else if(effect_ == Volume)
			volume_ = clamp01(position);
		else if(effect_ == Pan)
			pan_ = clamp01(position);
		else if(effect_ == Jog)
			jog_ = clamp01(position);
	}

private:
	Effect effect_ = Bpm;
	int bpm_ = 120;
	unsigned int reverbPreset_ = 0;
	unsigned int volumePreset_ = 2;
	float wet_ = 0.3f;
	float volume_ = 1.0f, pan_ = 0.5f, jog_ = 0.0f;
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

} // namespace groove
