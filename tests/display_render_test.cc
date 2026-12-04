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
	for(unsigned int i = 0; i < display::kMaxSamples; ++i) {
		unsigned int above200 = 0, above100 = 0;
		for(unsigned int channel = 0; channel < 3; ++channel) {
			above200 += sampleColors[i][channel] > 200;
			above100 += sampleColors[i][channel] > 100;
		}
		assert(above200 < 2 && above100 < 3);
	}
	setup();
	for(int y = 0; y < kCanvasHeight; ++y)
		for(int x = 0; x < kWidth; ++x) {
			const bool divider = y == 13 || y == 28 || y == 42;
			assert(matrix.pixels[y + kCanvasTop][x] == (divider
				? matrix.color565(56, 96, 104) : matrix.color565(0, 0, 0)));
		}
	{
		display::State guide = {};
		guide.bpm = 120; guide.count = 1; guide.pen = 1;
		guide.x = 20; guide.y = 15; guide.step = 4;
		guide.maskLow = 1u << 20;
		display::copyName(guide.name, "Kick");
		send(guide);
		assert(canvas[42][20] == 1);
		guide.x = 21; guide.step = 20; guide.maskLow |= 1u << 21;
		send(guide);
		assert(matrix.pixels[48][20] == matrix.color565(192, 144, 64));
		guide.step = 4;
		send(guide);
		assert(matrix.pixels[48][20] == sampleColor(0));
		guide.pen = 0; guide.maskLow = 0; guide.x = 22;
		send(guide);
		assert(canvas[42][20] == 0);
		assert(matrix.pixels[48][20] == matrix.color565(56, 96, 104));
	}
	display::State state = {};
	state.bpm = 120; state.count = 2; state.pen = 1; state.y = 1;
	display::copyName(state.name, "Kick");
	state.x = 1; state.maskLow = (1u << 1) | (1u << 5);
	send(state);
	assert(matrix.pixels[0][0] == sampleColor(0));
	assert(matrix.pixels[0][40] == sampleColor(0));
	assert(matrix.pixels[0][44] == matrix.color565(8, 8, 8));
	state.bpm = 200;
	send(state);
	assert(matrix.pixels[0][44] == sampleColor(0));
	state.x = 5; state.step = 3;
	send(state);
	assert(canvas[56][1] == 1 && canvas[56][5] == 1);
	assert(matrix.pixels[6][3] == matrix.color565(96, 96, 96));
	assert(matrix.pixels[6][0] == matrix.color565(0, 0, 0));
	state.sample = 1; state.x = 1; state.maskSample = 1; state.maskLow = (1u << 1);
	display::copyName(state.name, "Snare");
	send(state);
	assert(canvas[56][1] == 3);
	state.pen = 0; state.maskLow = 0;
	send(state);
	assert(canvas[56][1] == 1 && canvas[56][5] == 1);
	state.sample = 0; state.maskSample = 0; state.maskLow = (1u << 5);
	display::copyName(state.name, "Kick");
	send(state);
	assert(canvas[56][1] == 0 && canvas[56][5] == 1);
	state.step = 5;
	send(state);
	assert(matrix.pixels[62][5] == matrix.color565(192, 144, 64) && canvas[56][5] == 1);
	state.step = 7;
	send(state);
	assert(matrix.pixels[62][5] == sampleColor(0));
	assert(matrix.pixels[6][5] == matrix.color565(0, 0, 0));
	assert(matrix.pixels[6][7] == matrix.color565(96, 96, 96));
	state.effect = 1; state.preset = 2;
	send(state);
	assert(oldEffect == 1 && oldPreset == 2);
	testMillis += 501;
	loop();
	assert(!linkUp && !havePosition);
	state.pen = 1; state.x = 10; state.maskLow = (1u << 5) | (1u << 10);
	send(state);
	assert(canvas[56][10] == 1 && canvas[56][8] == 0);
	state.x = 63; state.step = 63; state.maskHigh = 1u << 31;
	send(state);
	assert(canvas[56][63] == 1 && matrix.pixels[6][63] != 0);
	state.pen = 0; state.maskHigh = 0;
	send(state);
	assert(canvas[56][63] == 0 && canvas[56][10] == 1);
}
