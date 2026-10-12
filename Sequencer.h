#ifndef EMGROOVEBOX_SEQUENCER_H
#define EMGROOVEBOX_SEQUENCER_H

static const unsigned int kSequenceLength = 16;

struct PatternStep {
	unsigned int index;
	bool kick;
	bool snare;
	bool hat;
	int bassNote;
	bool accent;
	bool slide;
};

static const bool kKickPattern[kSequenceLength] = {
	true, false, false, false, true, false, false, true,
	false, false, true, false, true, false, false, false
};

static const bool kSnarePattern[kSequenceLength] = {
	false, false, false, false, true, false, false, false,
	false, false, false, false, true, false, false, false
};

static const bool kClosedHatPattern[kSequenceLength] = {
	true, false, true, false, true, false, true, false,
	true, false, true, false, true, false, true, false
};

static const int kBassNotes[kSequenceLength] = {
	36, 0, 36, 43, 0, 36, 39, 0,
	36, 0, 41, 39, 36, 0, 43, 39
};

static const bool kBassAccents[kSequenceLength] = {
	true, false, false, true, false, true, false, false,
	true, false, true, false, true, false, false, true
};

static const bool kBassSlides[kSequenceLength] = {
	false, false, true, false, false, true, false, false,
	false, false, true, true, false, false, true, false
};

class Sequencer {
public:
	Sequencer() : nextStep_(0) {}

	PatternStep next()
	{
		PatternStep step;
		step.index = nextStep_;
		step.kick = kKickPattern[nextStep_];
		step.snare = kSnarePattern[nextStep_];
		step.hat = kClosedHatPattern[nextStep_];
		step.bassNote = kBassNotes[nextStep_];
		step.accent = kBassAccents[nextStep_];
		step.slide = kBassSlides[nextStep_];
		nextStep_ = (nextStep_ + 1) % kSequenceLength;
		return step;
	}

private:
	unsigned int nextStep_;
};

#endif
