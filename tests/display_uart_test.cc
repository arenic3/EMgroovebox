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
	display::State sent = {42, 17, 1, 13, 135};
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
	close(slave);
	close(master);
}
