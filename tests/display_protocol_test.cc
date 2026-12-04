#include "../esp32/HUB75Display/DisplayProtocol.h"
#include <cassert>
#include <cstring>

int main()
{
	display::State state = {};
	state.x = 63; state.y = 57; state.pen = 1; state.step = 63; state.bpm = 240;
	state.sample = 15; state.count = 16; state.maskSample = 15;
	state.effect = 1; state.preset = 2; state.wet = 100;
	state.maskLow = UINT32_MAX; state.maskHigh = 0x80000001u;
	display::copyName(state.name, "Drum,LongName");
	const display::State decoded = display::unpack(display::pack(state));
	assert(decoded.x == 63 && decoded.y == 57 && decoded.step == 63);
	assert(decoded.pen == 1 && decoded.sample == 15 && decoded.bpm == 240);
	char buffer[display::kMessageSize], tiny[8];
	assert(display::format(buffer, sizeof(buffer), state) > 0);
	assert(display::format(tiny, sizeof(tiny), state) == -1);
	display::LineReader reader;
	display::State result = {};
	int messages = 0;
	for(const char* p = buffer; *p; ++p) messages += reader.push(*p, result);
	assert(messages == 1 && result.step == 63 && result.count == 16);
	assert(result.maskLow == UINT32_MAX && result.maskHigh == 0x80000001u);
	assert(result.maskSample == 15 && strcmp(result.name, "Drum_Lon") == 0);
	assert(result.effect == 1 && result.preset == 2 && result.wet == 100);
	assert(!display::parse("", result));
	assert(!display::parse("S,2,1,1,1,1,120", result));
	assert(!display::parse("S,4,0,0,1,0,120,0,1,kick,0,1,2,1,2,30", result));
	assert(!display::parse("S,5,64,0,1,0,120,0,1,kick,0,1,2,0,0,30", result));
	assert(!display::parse("S,5,0,58,1,0,120,0,1,kick,0,1,2,0,0,30", result));
	assert(!display::parse("S,5,0,0,1,64,120,0,1,kick,0,1,2,0,0,30", result));
	assert(!display::parse("S,5,0,0,1,0,120,0,1,kick,1,1,2,0,0,30", result));
	assert(!display::parse("S,5,0,0,1,0,120,0,1,kick,0,4294967296,2,0,0,30", result));
	assert(!display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,1,4,30", result));
	assert(!display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,2,3,30", result));
	assert(!display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,4,1,30", result));
	assert(!display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,0,0,101", result));
	assert(display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,1,3,30", result));
	assert(display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,2,2,30", result));
	assert(display::parse("S,5,0,0,1,0,120,0,1,kick,0,1,2,4,0,30", result));
	for(unsigned int i = 0; i < display::kMessageSize + 10; ++i)
		assert(!reader.push('x', result));
	assert(!reader.push('\n', result));
	messages = 0;
	for(const char* p = buffer; *p; ++p) messages += reader.push(*p, result);
	assert(messages == 1);
}
