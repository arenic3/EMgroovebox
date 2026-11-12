#include "../esp32/HUB75Display/DisplayProtocol.h"
#include <cassert>
#include <cstring>

int main()
{
	display::State state = {};
	state.x = 63; state.y = 54; state.pen = 1; state.step = 15; state.bpm = 180;
	state.sample = 15; state.count = 16;
	display::copyName(state.name, "Drum,LongName");
	assert(strcmp(state.name, "Drum_Lon") == 0);
	for(unsigned int i = 0; i < state.count; ++i)
		state.masks[i] = 65535 - i;
	const display::State decoded = display::unpack(display::pack(state));
	assert(decoded.x == 63 && decoded.y == 54 && decoded.pen == 1);
	assert(decoded.step == 15 && decoded.bpm == 180 && decoded.sample == 15);
	char buffer[display::kMessageSize];
	assert(display::format(buffer, sizeof(buffer), state) > 0);
	char tiny[8];
	assert(display::format(tiny, sizeof(tiny), state) == -1);
	display::LineReader reader;
	display::State result = {};
	int messages = 0;
	for(const char* p = buffer; *p; ++p)
		messages += reader.push(*p, result);
	assert(messages == 1 && result.x == 63 && result.y == 54 && result.bpm == 180);
	assert(result.sample == 15 && result.count == 16 && result.masks[15] == 65520);
	assert(strcmp(result.name, "Drum_Lon") == 0);
	assert(!display::parse("", result));
	assert(!display::parse("S,1,1,1,1,1,120", result));
	assert(!display::parse("S,2,64,0,1,0,120,0,1,kick,1", result));
	assert(!display::parse("S,2,0,55,1,0,120,0,1,kick,1", result));
	assert(!display::parse("S,2,0,0,2,0,120,0,1,kick,1", result));
	assert(!display::parse("S,2,0,0,1,16,120,0,1,kick,1", result));
	assert(!display::parse("S,2,0,0,1,0,120,1,1,kick,1", result));
	assert(!display::parse("S,2,0,0,1,0,120,0,1,kick,65536", result));
	assert(!display::parse("S,2,0,0,1,0,120,0,2,kick,1", result));
	assert(!display::parse("S,2,0,0,1,0,120,0,1,toolongname,1", result));
	assert(!display::parse("S,2,-1,0,1,0,120,0,1,kick,1", result));
	assert(!display::parse("S,2,9999999999999999999999,0,1,0,120,0,1,kick,1", result));
	for(unsigned int i = 0; i < display::kMessageSize + 10; ++i)
		assert(!reader.push('x', result));
	assert(!reader.push('\n', result));
	messages = 0;
	for(const char* p = buffer; *p; ++p)
		messages += reader.push(*p, result);
	assert(messages == 1);
}
