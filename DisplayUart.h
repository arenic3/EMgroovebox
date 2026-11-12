#pragma once

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include "esp32/HUB75Display/DisplayProtocol.h"

// Used only by the auxiliary task, never by the audio callback.
class DisplayUart {
public:
	explicit DisplayUart(const char* device)
		: device_(device), fd_(-1), length_(0), offset_(0) {}
	~DisplayUart() { closePort(); }

	void send(const display::State& state)
	{
		if(fd_ < 0 && !openPort())
			return;
		if(offset_ == length_) {
			const int length = display::format(buffer_, sizeof(buffer_), state);
			if(length < 0 || static_cast<size_t>(length) >= sizeof(buffer_)) {
				fprintf(stderr, "UART: state message formatting failed\n");
				return;
			}
			length_ = static_cast<size_t>(length);
			offset_ = 0;
		}
		const ssize_t count = write(fd_, buffer_ + offset_, length_ - offset_);
		if(count > 0) {
			offset_ += static_cast<size_t>(count);
		} else if(count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
			fprintf(stderr, "UART: write %s failed: %s\n", device_, strerror(errno));
			closePort();
		}
	}

private:
	bool openPort()
	{
		fd_ = open(device_, O_WRONLY | O_NOCTTY | O_NONBLOCK);
		if(fd_ < 0) {
			if(!reported_) {
				fprintf(stderr, "UART: cannot open %s: %s; retrying\n", device_, strerror(errno));
				reported_ = true;
			}
			return false;
		}
		termios tty = {};
		if(tcgetattr(fd_, &tty) != 0) {
			reportFailure("tcgetattr");
			return false;
		}
		cfmakeraw(&tty);
		tty.c_cflag |= CLOCAL | CREAD;
		tty.c_cflag &= ~(CRTSCTS | CSTOPB | PARENB | CSIZE);
		tty.c_cflag |= CS8;
		if(cfsetispeed(&tty, B115200) != 0 || cfsetospeed(&tty, B115200) != 0 ||
		   tcsetattr(fd_, TCSANOW, &tty) != 0) {
			reportFailure("configure");
			return false;
		}
		fprintf(stderr, "UART: sending display state on %s at 115200 baud\n", device_);
		reported_ = false;
		return true;
	}

	void reportFailure(const char* action)
	{
		if(!reported_)
			fprintf(stderr, "UART: %s %s failed: %s; retrying\n", action, device_, strerror(errno));
		reported_ = true;
		closePort();
	}

	void closePort()
	{
		if(fd_ >= 0)
			close(fd_);
		fd_ = -1;
		offset_ = length_ = 0;
	}

	const char* device_;
	int fd_;
	char buffer_[display::kMessageSize];
	size_t length_, offset_;
	bool reported_ = false;
};
