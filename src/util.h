#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

#define WHALE_ERR(fmt, ...) \
	fprintf(stderr, "[ERROR] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)

#define WHALE_WARN(fmt, ...) \
	fprintf(stderr, "[WARN] " fmt "\n", ##__VA_ARGS__)

#define WHALE_INFO(fmt, ...) \
	fprintf(stderr, "[INFO] " fmt "\n", ##__VA_ARGS__)

#define WHALE_DBG(fmt, ...) \
	do { if (getenv("WHALE_DEBUG")) \
		fprintf(stderr, "[DEBUG] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
	} while (0)

int generate_hostname(char *buf, size_t len);

int generate_id(char *buf, size_t len);

int safe_write(int fd, const void *buf, size_t count);

int safe_read(int fd, void *buf, size_t count);

int write_file(const char *path, const char *value);

int read_fd(int fd, char *buf, size_t len);
