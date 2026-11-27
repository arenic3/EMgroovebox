#include "../esp32/HUB75Display/HUB75Display.ino"
#include <cassert>

unsigned long testMillis = 0;
HardwareSerial Serial;

void send(const display::State& state)
{
	char buffer[display::kMessageSize];
	assert(display::format(buffer, sizeof(buffer), state) > 0);
	belaSerial.data += buffer;
	loop();
}

int main()
{
	assert(pins.r1 == 25 && pins.g1 == 26 && pins.b1 == 27);
	assert(pins.r2 == 14 && pins.g2 == 12 && pins.b2 == 13);
	assert(pins.a == 23 && pins.b == 19 && pins.c == 5 && pins.d == 32 && pins.e == 18);
	assert(pins.lat == 4 && pins.oe == 15 && pins.clk == 33 && kUartRx == 34);
	setup();
	display::State state = {};
	state.bpm = 120; state.count = 2; state.pen = 1; state.y = 1;
	display::copyName(state.name, "Kick");
	state.x = 1; state.maskLow = (1u << 1) | (1u << 5);
	send(state);
	state.x = 5; state.step = 3;
	send(state);
	assert(canvas[53][1] == 1 && canvas[53][5] == 1);
	assert(matrix.pixels[63][3] != 0 && matrix.pixels[63][0] == 0);
	state.sample = 1; state.x = 1; state.maskSample = 1; state.maskLow = (1u << 1);
	display::copyName(state.name, "Snare");
	send(state);
	assert(canvas[53][1] == 3);
	state.pen = 0; state.maskLow = 0;
	send(state);
	assert(canvas[53][1] == 1 && canvas[53][5] == 1);
	state.sample = 0; state.maskSample = 0; state.maskLow = (1u << 5);
	display::copyName(state.name, "Kick");
	send(state);
	assert(canvas[53][1] == 0 && canvas[53][5] == 1);
	testMillis += 501;
	loop();
	assert(!linkUp && !havePosition);
	state.pen = 1; state.x = 10; state.maskLow = (1u << 5) | (1u << 10);
	send(state);
	assert(canvas[53][10] == 1 && canvas[53][8] == 0);
	state.x = 63; state.step = 63; state.maskHigh = 1u << 31;
	send(state);
	assert(canvas[53][63] == 1 && matrix.pixels[63][63] != 0);
	state.pen = 0; state.maskHigh = 0;
	send(state);
	assert(canvas[53][63] == 0 && canvas[53][10] == 1);
}
