#pragma once

#include <stdbool.h>
#include <sys/types.h>

#define MAX_CAPS 64
#define MAX_ENV 64
#define MAX_BINDS 64
#define CONTAINER_ID_LEN 65
#define HOSTNAME_LEN 256
#define PATH_LEN 4096

struct bind_mount {
	char source[PATH_LEN];
	char target[PATH_LEN];
	bool readonly;
};

struct whale_config {
	char rootfs[PATH_LEN];
	char command[PATH_LEN];
	char *argv[128];
	int argc;
	uid_t uid;
	gid_t gid;
	char hostname[HOSTNAME_LEN];
	char workdir[PATH_LEN];
	char *env[MAX_ENV];
	int env_count;
	int retain_caps[MAX_CAPS];
	int cap_count;
	int drop_caps[MAX_CAPS];
	int drop_count;
	bool enable_network;
	char ip_address[64];
	char bridge[64];
	char gateway[64];
	char subnet[64];
	size_t memory_limit;
	int cpu_shares;
	int pids_limit;
	int blkio_weight;
	struct bind_mount binds[MAX_BINDS];
	int bind_count;
	char container_id[CONTAINER_ID_LEN];
	bool detach;
	char container_name[256];
	int sync_fd;
};

int parse_args(int argc, char **argv, struct whale_config *cfg, const char *prog);
void config_defaults(struct whale_config *cfg);
void print_usage(const char *prog);
