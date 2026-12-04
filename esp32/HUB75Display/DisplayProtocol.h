#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace display {

const unsigned int kMaxSamples = 16;
const unsigned int kNameLength = 8;
const unsigned int kCanvasHeight = 58;
const size_t kMessageSize = 128;

struct State {
	unsigned int x, y, pen, step, bpm, sample, count;
	unsigned int effect, preset, wet;
	char name[kNameLength + 1];
	unsigned int maskSample;
	uint32_t maskLow, maskHigh;
};

inline uint32_t pack(const State& state)
{
	return state.x | (state.y << 6) | (state.pen << 12) |
		(state.step << 13) | (state.bpm << 19) | (state.sample << 27);
}

inline State unpack(uint32_t value)
{
	State state = {};
	state.x = value & 63u;
	state.y = (value >> 6) & 63u;
	state.pen = (value >> 12) & 1u;
	state.step = (value >> 13) & 63u;
	state.bpm = (value >> 19) & 255u;
	state.sample = (value >> 27) & 15u;
	return state;
}

inline void copyName(char* dest, const char* source)
{
	unsigned int n = 0;
	while(source[n] && n < kNameLength) {
		const char c = source[n];
		dest[n++] = c >= 32 && c <= 126 && c != ',' ? c : '_';
	}
	if(n == 0)
		dest[n++] = '_';
	dest[n] = '\0';
}

// A leading newline lets a receiver resynchronize after a partial write.
inline int format(char* buffer, size_t size, const State& state)
{
	int length = snprintf(buffer, size, "\nS,5,%u,%u,%u,%u,%u,%u,%u,%s,%u,%lu,%lu,%u,%u,%u\n",
		state.x, state.y, state.pen, state.step, state.bpm, state.sample,
		state.count, state.name, state.maskSample,
		static_cast<unsigned long>(state.maskLow), static_cast<unsigned long>(state.maskHigh),
		state.effect, state.preset, state.wet);
	if(length < 0 || static_cast<size_t>(length) >= size || state.count > kMaxSamples)
		return -1;
	return length;
}

inline bool readNumber(const char*& input, unsigned int maximum, unsigned int& value)
{
	if(*input < '0' || *input > '9')
		return false;
	value = 0;
	while(*input >= '0' && *input <= '9') {
		const unsigned int digit = *input++ - '0';
		if(value > maximum / 10 || (value == maximum / 10 && digit > maximum % 10))
			return false;
		value = value * 10 + digit;
	}
	return true;
}

inline bool parse(const char* line, State& state)
{
	State candidate = {};
	if(strncmp(line, "S,5,", 4) != 0)
		return false;
	const char* input = line + 4;
	if(!readNumber(input, 63, candidate.x) || *input++ != ',' ||
	   !readNumber(input, kCanvasHeight - 1, candidate.y) || *input++ != ',' ||
	   !readNumber(input, 1, candidate.pen) || *input++ != ',' ||
	   !readNumber(input, 63, candidate.step) || *input++ != ',' ||
	   !readNumber(input, 255, candidate.bpm) || *input++ != ',' ||
	   !readNumber(input, kMaxSamples - 1, candidate.sample) || *input++ != ',' ||
	   !readNumber(input, kMaxSamples, candidate.count) || *input++ != ',' ||
	   candidate.count == 0 || candidate.sample >= candidate.count || candidate.bpm == 0)
		return false;
	unsigned int n = 0;
	while(*input && *input != ',' && n < kNameLength) {
		if(*input < 32 || *input > 126)
			return false;
		candidate.name[n++] = *input++;
	}
	if(n == 0 || *input++ != ',')
		return false;
	unsigned int low, high;
	if(!readNumber(input, kMaxSamples - 1, candidate.maskSample) || *input++ != ',' ||
	   candidate.maskSample >= candidate.count ||
	   !readNumber(input, UINT32_MAX, low) || *input++ != ',' ||
	   !readNumber(input, UINT32_MAX, high) || *input++ != ',' ||
	   !readNumber(input, 4, candidate.effect) || *input++ != ',' ||
	   !readNumber(input, 10, candidate.preset) || *input++ != ',' ||
	   !readNumber(input, 100, candidate.wet) || *input != '\0' ||
	   (candidate.effect == 1 && candidate.preset > 3) ||
	   (candidate.effect == 2 && candidate.preset > 2) ||
	   ((candidate.effect == 0 || candidate.effect >= 3) && candidate.preset != 0))
		return false;
	candidate.maskLow = low;
	candidate.maskHigh = high;
	state = candidate;
	return true;
}

class LineReader {
public:
	LineReader() : size_(0), overflow_(false) {}
	bool push(char ch, State& state)
	{
		if(ch == '\n') {
			buffer_[size_] = '\0';
			const bool valid = !overflow_ && parse(buffer_, state);
			size_ = 0;
			overflow_ = false;
			return valid;
		}
		if(ch == '\r')
			return false;
		if(size_ < sizeof(buffer_) - 1 && !overflow_)
			buffer_[size_++] = ch;
		else
			overflow_ = true;
		return false;
	}

private:
	char buffer_[kMessageSize];
	size_t size_;
	bool overflow_;
};

} // namespace display
