#pragma once

#include <sys/types.h>

struct whale_config;

int setup_cgroups(struct whale_config *cfg);
int teardown_cgroups(struct whale_config *cfg);
int add_pid_to_cgroups(struct whale_config *cfg, pid_t pid);
