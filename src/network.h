#pragma once

#include <sys/types.h>

struct whale_config;

int setup_network(struct whale_config *cfg, pid_t child_pid);
int teardown_network(struct whale_config *cfg);
