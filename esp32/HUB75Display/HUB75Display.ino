#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "DisplayProtocol.h"

namespace {

const int kUartRx = 34;
const int kWidth = 64;
const int kHeight = 64;
const int kCanvasHeight = display::kCanvasHeight;
const int kCanvasTop = 6;
const unsigned long kLinkTimeoutMs = 500;

HUB75_I2S_CFG::i2s_pins pins = {
	25, 26, 27, 14, 12, 13, // R1 G1 B1 R2 G2 B2
	23, 19, 5, 32, 18,       // A B C D E
	4, 15, 33                // LAT OE CLK
};
HUB75_I2S_CFG config(kWidth, kHeight, 1, pins);
MatrixPanel_I2S_DMA matrix(config);
HardwareSerial belaSerial(1);
display::LineReader reader;
uint16_t canvas[kCanvasHeight][kWidth] = {};
uint32_t masksLow[display::kMaxSamples] = {}, masksHigh[display::kMaxSamples] = {};
bool havePosition = false;
int oldX = 0, oldY = 0, oldPen = 0, oldSample = -1, oldStep = -1;
int oldEffect = -1, oldPreset = -1, oldBpm = -1;
char oldName[display::kNameLength + 1] = {};
unsigned long lastMessage = 0;
bool linkUp = false;

const uint8_t sampleColors[display::kMaxSamples][3] = {
	{32, 120, 192}, {192, 72, 32}, {40, 176, 72}, {184, 48, 132},
	{184, 144, 24}, {120, 56, 184}, {24, 152, 136}, {184, 72, 80},
	{88, 136, 192}, {168, 104, 32}, {112, 176, 32}, {160, 88, 176},
	{184, 160, 88}, {40, 80, 192}, {32, 128, 104}, {192, 128, 80}
};
uint16_t sampleColor(unsigned int sample)
{
	return matrix.color565(sampleColors[sample][0], sampleColors[sample][1],
		sampleColors[sample][2]);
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
	const int position = kCanvasHeight - 1 - y;
	const bool divider = position > 0 &&
		position * 4 / kCanvasHeight != (position - 1) * 4 / kCanvasHeight;
	const uint16_t color = canvas[y][x] ? pixelColor(canvas[y][x])
		: divider ? matrix.color565(56, 96, 104) : matrix.color565(0, 0, 0);
	matrix.drawPixel(x, y + kCanvasTop, color);
}

void drawText(int x, const char* text, uint16_t color)
{
	static const char* glyphs[] = {
		"111101101101111", "010110010010111", "111001111100111", "111001111001111",
		"101101111001001", "111100111001111", "111100111101111", "111001010010010",
		"111101111101111", "111101111001111",
		"010101111101101", "110101110101110", "011100100100011", "110101101101110",
		"111100110100111", "111100110100100", "011100101101011", "101101111101101",
		"111010010010111", "001001001101010", "101101110101101", "100100100100111",
		"101111111101101", "101111111111101", "010101101101010", "110101110100100",
		"010101101111011", "110101110101101", "011100010001110", "111010010010010",
		"101101101101111", "101101101101010", "101101111111101", "101101010101101",
		"101101010010010", "111001010100111"
	};
	while(*text && x + 2 < kWidth) {
		char c = *text++;
		if(c >= 'a' && c <= 'z') c -= 'a' - 'A';
		const int index = c >= '0' && c <= '9' ? c - '0' :
			(c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1);
		if(index >= 0)
			for(int y = 0; y < 5; ++y)
				for(int col = 0; col < 3; ++col)
					if(glyphs[index][y * 3 + col] == '1')
						matrix.drawPixel(x + col, y, color);
		x += 4;
	}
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
	if(oldStep >= 0)
		for(int row = 0; row < kCanvasHeight; ++row)
			drawPixel(oldStep, row);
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
	if(oldSample != static_cast<int>(state.sample) || oldPen != static_cast<int>(state.pen) ||
	   oldEffect != static_cast<int>(state.effect) || oldPreset != static_cast<int>(state.preset) ||
	   (state.effect == 0 && oldBpm != static_cast<int>(state.bpm)) ||
	   strcmp(oldName, state.name) != 0) {
		matrix.fillRect(0, 0, kWidth, kCanvasTop, matrix.color565(8, 8, 8));
		const uint16_t color = sampleColor(state.sample);
		drawText(0, state.name, color);
		drawText(33, state.pen ? "D" : "U", color);
		char effect[8];
		if(state.effect == 0)
			snprintf(effect, sizeof(effect), "B%u", state.bpm);
		else if(state.effect == 1)
			snprintf(effect, sizeof(effect), "REV%u", state.preset);
		else if(state.effect == 2)
			snprintf(effect, sizeof(effect), "VOL%u", state.preset);
		else
			snprintf(effect, sizeof(effect), "%s", state.effect == 3 ? "PAN" : "JOG");
		drawText(40, effect, color);
		strcpy(oldName, state.name);
		oldEffect = state.effect;
		oldPreset = state.preset;
		oldBpm = state.bpm;
	}
	for(int row = 0; row < kCanvasHeight; ++row)
		matrix.drawPixel(state.step, row + kCanvasTop,
			canvas[row][state.step] ? matrix.color565(192, 144, 64) : matrix.color565(96, 96, 96));
	matrix.drawPixel(x, y + kCanvasTop, matrix.color565(200, 96, 80));
	oldStep = state.step;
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
	for(int row = 0; row < kCanvasHeight; ++row)
		for(int col = 0; col < kWidth; ++col)
			drawPixel(col, row);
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
