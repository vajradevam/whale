#pragma once

#include <sys/types.h>

struct whale_config;

int setup_mounts(struct whale_config *cfg);
int pivot_root(const char *new_root, const char *put_old);
