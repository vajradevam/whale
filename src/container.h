#pragma once

#include "config.h"

void container_init(void);
int container_run(struct whale_config *cfg);
int list_containers(void);
int kill_container(const char *id_or_name);
int remove_container(const char *id_or_name);
