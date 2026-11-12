#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "DisplayProtocol.h"

namespace {

const int kUartRx = 34;
const int kWidth = 64;
const int kHeight = 64;
const int kCanvasHeight = 62;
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
bool canvas[kCanvasHeight][kWidth] = {};
bool havePosition = false;
int oldX = 0, oldY = 0, oldPen = 0, oldStep = -1;
unsigned long lastMessage = 0;
bool linkUp = false;

uint16_t ink() { return matrix.color565(0, 160, 255); }

void setCanvasPixel(int x, int y, bool down)
{
	canvas[y][x] = down;
	matrix.drawPixel(x, y + 2, down ? ink() : 0);
}

void line(int x0, int y0, int x1, int y1, bool down)
{
	const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
	const int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
	int error = dx + dy;
	for(;;) {
		setCanvasPixel(x0, y0, down);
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
		matrix.drawPixel(oldX, oldY + 2, canvas[oldY][oldX] ? ink() : 0);
	if(havePosition && oldPen == static_cast<int>(state.pen))
		line(oldX, oldY, x, y, state.pen);
	else
		setCanvasPixel(x, y, state.pen);
	matrix.drawPixel(x, y + 2, matrix.color565(255, 255, 255));
	if(oldStep != static_cast<int>(state.step)) {
		matrix.fillRect(0, 0, kWidth, 2, 0);
		matrix.fillRect(state.step * 4, 0, 4, 2, matrix.color565(255, 80, 0));
		oldStep = state.step;
	}
	oldX = x;
	oldY = y;
	oldPen = state.pen;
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
