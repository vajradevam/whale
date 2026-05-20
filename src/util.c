#include "util.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>

int generate_hostname(char *buf, size_t len)
{
	static const char *suits[] = {
		"swords", "wands", "pentacles", "cups"
	};
	static const char *minor[] = {
		"ace", "two", "three", "four", "five", "six", "seven",
		"eight", "nine", "ten", "page", "knight", "queen", "king"
	};
	static const char *major[] = {
		"fool", "magician", "high-priestess", "empress", "emperor",
		"hierophant", "lovers", "chariot", "strength", "hermit",
		"wheel", "justice", "hanged-man", "death", "temperance",
		"devil", "tower", "star", "moon", "sun", "judgment", "world"
	};
	struct timespec now = {0};
	if (clock_gettime(CLOCK_MONOTONIC, &now)) {
		WHALE_ERR("clock_gettime failed: %m");
		return -1;
	}
	size_t ix = (size_t)now.tv_nsec % 78;
	if (ix < ARRAY_SIZE(major)) {
		snprintf(buf, len, "%05lx-%s", now.tv_sec, major[ix]);
	} else {
		ix -= ARRAY_SIZE(major);
		snprintf(buf, len, "%05lx-%s-of-%s",
			 now.tv_sec,
			 minor[ix % ARRAY_SIZE(minor)],
			 suits[ix / ARRAY_SIZE(minor)]);
	}
	return 0;
}

int generate_id(char *buf, size_t len)
{
	struct timespec now = {0};
	if (clock_gettime(CLOCK_MONOTONIC, &now)) {
		WHALE_ERR("clock_gettime failed: %m");
		return -1;
	}
	unsigned long long seed = (unsigned long long)now.tv_sec ^ (unsigned long long)now.tv_nsec;
	seed ^= (unsigned long long)getpid();
	snprintf(buf, len, "%016llx%016llx", seed, seed ^ 0xdeadbeefcafeULL);
	buf[len - 1] = '\0';
	return 0;
}

int safe_write(int fd, const void *buf, size_t count)
{
	size_t written = 0;
	while (written < count) {
		ssize_t n = write(fd, (const char *)buf + written, count - written);
		if (n < 0) {
			if (errno == EINTR) continue;
			return -1;
		}
		written += (size_t)n;
	}
	return 0;
}

int safe_read(int fd, void *buf, size_t count)
{
	size_t nread = 0;
	while (nread < count) {
		ssize_t n = read(fd, (char *)buf + nread, count - nread);
		if (n <= 0) {
			if (n == 0) break;
			if (errno == EINTR) continue;
			return -1;
		}
		nread += (size_t)n;
	}
	return (int)nread;
}

int write_file(const char *path, const char *value)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	if (fd < 0) {
		WHALE_ERR("open %s failed: %m", path);
		return -1;
	}
	size_t len = strlen(value);
	if (safe_write(fd, value, len) < 0) {
		WHALE_ERR("write to %s failed: %m", path);
		close(fd);
		return -1;
	}
	close(fd);
	return 0;
}

int read_fd(int fd, char *buf, size_t len)
{
	memset(buf, 0, len);
	size_t total = 0;
	while (total < len - 1) {
		ssize_t n = read(fd, buf + total, len - 1 - total);
		if (n <= 0) {
			if (n == 0) break;
			if (errno == EINTR) continue;
			return -1;
		}
		total += (size_t)n;
	}
	buf[total] = '\0';
	return (int)total;
}
