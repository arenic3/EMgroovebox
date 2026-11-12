#pragma once

#include <stdint.h>
#include <stdio.h>

namespace display {

struct State {
	unsigned int x, y, pen, step, bpm;
};

inline uint32_t pack(const State& state)
{
	return state.x | (state.y << 6) | (state.pen << 12) |
		(state.step << 13) | (state.bpm << 17);
}

inline State unpack(uint32_t value)
{
	State state = {value & 63u, (value >> 6) & 63u, (value >> 12) & 1u,
		(value >> 13) & 15u, (value >> 17) & 255u};
	return state;
}

// A leading newline lets a receiver resynchronize after a partial write.
inline int format(char* buffer, size_t size, const State& state)
{
	return snprintf(buffer, size, "\nS,1,%u,%u,%u,%u,%u\n",
		state.x, state.y, state.pen, state.step, state.bpm);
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
	if(line[0] != 'S' || line[1] != ',' || line[2] != '1' || line[3] != ',')
		return false;
	const char* input = line + 4;
	if(!readNumber(input, 63, candidate.x) || *input++ != ',' ||
	   !readNumber(input, 61, candidate.y) || *input++ != ',' ||
	   !readNumber(input, 1, candidate.pen) || *input++ != ',' ||
	   !readNumber(input, 15, candidate.step) || *input++ != ',' ||
	   !readNumber(input, 255, candidate.bpm) || *input != '\0' || candidate.bpm == 0)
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
	char buffer_[64];
	size_t size_;
	bool overflow_;
};

} // namespace display
