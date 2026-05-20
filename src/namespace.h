#pragma once

#include <sched.h>
#include <sys/types.h>

int clone_flags(void);
int setup_userns(int sync_fd);
int handle_userns_map(pid_t child_pid, int sync_fd);
