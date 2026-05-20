#pragma once

struct whale_config;

int setup_cgroups(struct whale_config *cfg);
int teardown_cgroups(struct whale_config *cfg);
