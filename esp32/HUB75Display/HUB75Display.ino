#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "DisplayProtocol.h"

namespace {

const int kUartRx = 34;
const int kWidth = 64;
const int kHeight = 64;
const int kCanvasHeight = display::kCanvasHeight;
const int kCanvasTop = 8;
const unsigned long kLinkTimeoutMs = 500;

HUB75_I2S_CFG::i2s_pins pins = {
	25, 26, 27, 14, 33, 13, // R1 G1 B1 R2 G2 B2
	23, 19, 18, 17, 32,       // A B C D E
	22, 21, 16                // LAT OE CLK
};
HUB75_I2S_CFG config(kWidth, kHeight, 1, pins);
MatrixPanel_I2S_DMA matrix(config);
HardwareSerial belaSerial(1);
display::LineReader reader;
uint16_t canvas[kCanvasHeight][kWidth] = {};
uint32_t masksLow[display::kMaxSamples] = {}, masksHigh[display::kMaxSamples] = {};
bool havePosition = false;
int oldX = 0, oldY = 0, oldPen = 0, oldSample = -1, oldStep = -1;
char oldName[display::kNameLength + 1] = {};
unsigned long lastMessage = 0;
bool linkUp = false;

uint16_t sampleColor(unsigned int sample)
{
	static const uint8_t colors[display::kMaxSamples][3] = {
		{0, 160, 255}, {255, 75, 0}, {0, 220, 60}, {255, 0, 180},
		{255, 210, 0}, {140, 50, 255}, {0, 220, 180}, {255, 80, 90},
		{140, 200, 255}, {200, 120, 0}, {140, 255, 0}, {220, 120, 255},
		{255, 255, 100}, {30, 80, 255}, {0, 130, 110}, {255, 150, 100}
	};
	return matrix.color565(colors[sample][0], colors[sample][1], colors[sample][2]);
}

uint16_t pixelColor(uint16_t samples)
{
	for(int i = display::kMaxSamples - 1; i >= 0; --i)
		if(samples & (1u << i))
			return sampleColor(i);
	return 0;
}

void drawPixel(int x, int y)
{
	matrix.drawPixel(x, y + kCanvasTop, pixelColor(canvas[y][x]));
}

void line(int x0, int y0, int x1, int y1, const display::State& state)
{
	const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	const int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int error = dx + dy;
	for(;;) {
		const uint32_t mask = x0 < 32 ? masksLow[state.sample] : masksHigh[state.sample];
		if(mask & (1u << (x0 % 32))) {
			canvas[y0][x0] |= 1u << state.sample;
			drawPixel(x0, y0);
		}
		if(x0 == x1 && y0 == y1)
			break;
		const int doubled = 2 * error;
		if(doubled >= dy) { error += dy; x0 += sx; }
		if(doubled <= dx) { error += dx; y0 += sy; }
	}
}

void drawState(const display::State& state)
{
	const int x = state.x;
	const int y = kCanvasHeight - 1 - state.y;
	if(havePosition)
		drawPixel(oldX, oldY);
	masksLow[state.maskSample] = state.maskLow;
	masksHigh[state.maskSample] = state.maskHigh;
	uint16_t active[64] = {};
	for(unsigned int s = 0; s < state.count; ++s)
		for(unsigned int step = 0; step < 64; ++step) {
			const uint32_t mask = step < 32 ? masksLow[s] : masksHigh[s];
			if(mask & (1u << (step % 32)))
				active[step] |= 1u << s;
		}
	for(int row = 0; row < kCanvasHeight; ++row) {
		for(int col = 0; col < kWidth; ++col) {
			const uint16_t remaining = canvas[row][col] & active[col];
			if(remaining != canvas[row][col]) {
				canvas[row][col] = remaining;
				drawPixel(col, row);
			}
		}
	}
	if(state.pen) {
		if(havePosition && oldPen && oldSample == static_cast<int>(state.sample))
			line(oldX, oldY, x, y, state);
		else
			line(x, y, x, y, state);
	}
	matrix.drawPixel(x, y + kCanvasTop, matrix.color565(255, 255, 255));
	if(oldSample != static_cast<int>(state.sample) || oldPen != static_cast<int>(state.pen) ||
	   strcmp(oldName, state.name) != 0) {
		matrix.fillRect(0, 0, kWidth, kCanvasTop, 0);
		matrix.setCursor(0, 0);
		matrix.setTextColor(sampleColor(state.sample));
		matrix.print(state.name);
		matrix.fillRect(49, 1, 5, 5, sampleColor(state.sample));
		matrix.setCursor(57, 0);
		matrix.setTextColor(matrix.color565(255, 255, 255));
		matrix.print(state.pen ? "D" : "U");
		strcpy(oldName, state.name);
	}
	if(oldStep != static_cast<int>(state.step)) {
		matrix.fillRect(0, 63, kWidth, 1, 0);
		matrix.fillRect(state.step, 63, 1, 1, matrix.color565(255, 80, 0));
		oldStep = state.step;
	}
	oldX = x;
	oldY = y;
	oldPen = state.pen;
	oldSample = state.sample;
	havePosition = true;
}

} // namespace

void setup()
{
	Serial.begin(115200);
	belaSerial.begin(115200, SERIAL_8N1, kUartRx, -1);
	if(!matrix.begin()) {
		Serial.println("HUB75 initialization failed");
		while(true)
			delay(1000);
	}
	matrix.setBrightness8(40);
	matrix.clearScreen();
	matrix.setTextSize(1);
	matrix.setTextWrap(false);
	Serial.println("Waiting for Bela UART state on GPIO34");
}

void loop()
{
	while(belaSerial.available()) {
		display::State state;
		if(reader.push(static_cast<char>(belaSerial.read()), state)) {
			if(!linkUp)
				Serial.println("Bela UART state received");
			linkUp = true;
			lastMessage = millis();
			drawState(state);
		}
	}
	if(linkUp && millis() - lastMessage > kLinkTimeoutMs) {
		Serial.println("Bela UART timed out; retaining drawing");
		linkUp = false;
		havePosition = false;
	}
	delay(1);
}
