#pragma once
#include <cstdint>
struct HUB75_I2S_CFG {
	struct i2s_pins { int r1, g1, b1, r2, g2, b2, a, b, c, d, e, lat, oe, clk; };
	HUB75_I2S_CFG(int, int, int, i2s_pins) {}
};
class MatrixPanel_I2S_DMA {
public:
	explicit MatrixPanel_I2S_DMA(HUB75_I2S_CFG&) {}
	bool begin() { return true; }
	void setBrightness8(int) {}
	void setTextSize(int) {}
	void setTextWrap(bool) {}
	void setCursor(int, int) {}
	void setTextColor(uint16_t) {}
	void print(const char*) {}
	void clearScreen() {}
	uint16_t color565(int r, int g, int b) { return ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3); }
	void drawPixel(int x, int y, uint16_t color) { pixels[y][x] = color; }
	void fillRect(int x, int y, int w, int h, uint16_t color) {
		for(int j = y; j < y + h; ++j)
			for(int i = x; i < x + w; ++i)
				pixels[j][i] = color;
	}
	uint16_t pixels[64][64] = {};
};
