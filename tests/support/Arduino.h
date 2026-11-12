#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#define SERIAL_8N1 0
extern unsigned long testMillis;
inline unsigned long millis() { return testMillis; }
inline void delay(unsigned long ms) { testMillis += ms; }
class HardwareSerial {
public:
	explicit HardwareSerial(int = 0) {}
	void begin(int, int = 0, int = 0, int = 0) {}
	void println(const char*) {}
	int available() { return data.size(); }
	int read() { int c = data[0]; data.erase(0, 1); return c; }
	std::string data;
};
extern HardwareSerial Serial;
