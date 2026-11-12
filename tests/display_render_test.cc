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
	setup();
	display::State state = {};
	state.bpm = 120; state.count = 2; state.pen = 1; state.y = 1;
	display::copyName(state.name, "Kick");
	state.x = 1; state.masks[0] = 3;
	send(state);
	state.x = 5; state.step = 3;
	send(state);
	assert(canvas[53][1] == 1 && canvas[53][5] == 1);
	assert(matrix.pixels[63][12] != 0 && matrix.pixels[63][0] == 0);
	state.sample = 1; state.x = 1; state.masks[1] = 1;
	display::copyName(state.name, "Snare");
	send(state);
	assert(canvas[53][1] == 3);
	state.pen = 0; state.masks[1] = 0;
	send(state);
	assert(canvas[53][1] == 1 && canvas[53][5] == 1);
	state.sample = 0; state.masks[0] = 2;
	display::copyName(state.name, "Kick");
	send(state);
	assert(canvas[53][1] == 0 && canvas[53][5] == 1);
	testMillis += 501;
	loop();
	assert(!linkUp && !havePosition);
	state.pen = 1; state.x = 10; state.masks[0] = 6;
	send(state);
	assert(canvas[53][10] == 1 && canvas[53][8] == 0);
}
