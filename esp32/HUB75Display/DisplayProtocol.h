#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace display {

const unsigned int kMaxSamples = 16;
const unsigned int kNameLength = 8;
const unsigned int kCanvasHeight = 55;
const size_t kMessageSize = 160;

struct State {
	unsigned int x, y, pen, step, bpm, sample, count;
	char name[kNameLength + 1];
	uint16_t masks[kMaxSamples];
};

inline uint32_t pack(const State& state)
{
	return state.x | (state.y << 6) | (state.pen << 12) |
		(state.step << 13) | (state.bpm << 17) | (state.sample << 25);
}

inline State unpack(uint32_t value)
{
	State state = {};
	state.x = value & 63u;
	state.y = (value >> 6) & 63u;
	state.pen = (value >> 12) & 1u;
	state.step = (value >> 13) & 15u;
	state.bpm = (value >> 17) & 255u;
	state.sample = (value >> 25) & 15u;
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
	int length = snprintf(buffer, size, "\nS,2,%u,%u,%u,%u,%u,%u,%u,%s",
		state.x, state.y, state.pen, state.step, state.bpm, state.sample,
		state.count, state.name);
	if(length < 0 || static_cast<size_t>(length) >= size || state.count > kMaxSamples)
		return -1;
	for(unsigned int i = 0; i < state.count; ++i) {
		const int written = snprintf(buffer + length, size - length, ",%u", state.masks[i]);
		if(written < 0 || static_cast<size_t>(written) >= size - length)
			return -1;
		length += written;
	}
	if(static_cast<size_t>(length) + 1 >= size)
		return -1;
	buffer[length++] = '\n';
	buffer[length] = '\0';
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
	if(strncmp(line, "S,2,", 4) != 0)
		return false;
	const char* input = line + 4;
	if(!readNumber(input, 63, candidate.x) || *input++ != ',' ||
	   !readNumber(input, kCanvasHeight - 1, candidate.y) || *input++ != ',' ||
	   !readNumber(input, 1, candidate.pen) || *input++ != ',' ||
	   !readNumber(input, 15, candidate.step) || *input++ != ',' ||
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
	for(unsigned int i = 0; i < candidate.count; ++i) {
		unsigned int mask;
		if(!readNumber(input, 65535, mask))
			return false;
		candidate.masks[i] = static_cast<uint16_t>(mask);
		if(i + 1 < candidate.count && *input++ != ',')
			return false;
	}
	if(*input != '\0')
		return false;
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
