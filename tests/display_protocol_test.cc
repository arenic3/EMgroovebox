#include "../esp32/HUB75Display/DisplayProtocol.h"
#include <cassert>
#include <cstring>

int main()
{
	display::State state = {63, 61, 1, 15, 180};
	const display::State decoded = display::unpack(display::pack(state));
	assert(decoded.x == 63 && decoded.y == 61 && decoded.pen == 1);
	assert(decoded.step == 15 && decoded.bpm == 180);
	char buffer[64];
	assert(display::format(buffer, sizeof(buffer), state) > 0);
	display::LineReader reader;
	display::State result = {};
	int messages = 0;
	for(const char* p = buffer; *p; ++p)
		messages += reader.push(*p, result);
	assert(messages == 1 && result.x == 63 && result.y == 61 && result.bpm == 180);
	assert(!display::parse("S,1,64,0,1,0,120", result));
	assert(!display::parse("S,1,0,62,1,0,120", result));
	assert(!display::parse("S,1,0,0,2,0,120", result));
	assert(!display::parse("S,1,0,0,1,16,120", result));
	assert(!display::parse("S,1,0,0,1,0,120junk", result));
	assert(!display::parse("S,2,0,0,1,0,120", result));
	assert(!display::parse("S,1,-1,0,1,0,120", result));
	assert(!display::parse("S,1,9999999999999999999999999999999,0,1,0,120", result));
	assert(!display::parse("S,1,0,0,1,0,0", result));
	assert(!display::parse("S,1,0,0,1,0", result));
	for(int i = 0; i < 80; ++i)
		assert(!reader.push('x', result));
	assert(!reader.push('\n', result));
	messages = 0;
	for(const char* p = buffer; *p; ++p)
		messages += reader.push(*p, result);
	assert(messages == 1);
}
