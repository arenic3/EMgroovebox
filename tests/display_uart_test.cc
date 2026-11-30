#include "../DisplayUart.h"
#include <cassert>
#include <cstring>
#include <pty.h>

int main()
{
	int master, slave;
	char name[128];
	assert(openpty(&master, &slave, name, nullptr, nullptr) == 0);
	DisplayUart uart(name);
	display::State sent = {};
	sent.x = 42; sent.y = 17; sent.pen = 1; sent.step = 13; sent.bpm = 135;
	sent.sample = 1; sent.count = 2; sent.maskSample = 1;
	sent.effect = 1; sent.preset = 2; sent.wet = 50;
	sent.maskLow = 23; sent.maskHigh = 42;
	display::copyName(sent.name, "snare");
	uart.send(sent);
	char input[128];
	const ssize_t count = read(master, input, sizeof(input));
	assert(count > 0);
	display::LineReader reader;
	display::State received = {};
	bool valid = false;
	for(ssize_t i = 0; i < count; ++i)
		valid |= reader.push(input[i], received);
	assert(valid && received.x == sent.x && received.y == sent.y);
	assert(received.pen == sent.pen && received.step == sent.step && received.bpm == sent.bpm);
	assert(received.sample == 1 && received.count == 2 && received.maskSample == 1);
	assert(received.maskLow == 23 && received.maskHigh == 42);
	assert(received.effect == 1 && received.preset == 2 && received.wet == 50);
	assert(strcmp(received.name, "snare") == 0);
	close(slave);
	close(master);
}
