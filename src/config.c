#include "config.h"
#include "util.h"

#include <ctype.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <grp.h>
#include <pwd.h>

static const struct option long_opts[] = {
	{ "rootfs",     required_argument, NULL, 'r' },
	{ "uid",        required_argument, NULL, 'u' },
	{ "gid",        required_argument, NULL, 'g' },
	{ "hostname",   required_argument, NULL, 'h' },
	{ "workdir",    required_argument, NULL, 'w' },
	{ "env",        required_argument, NULL, 'e' },
	{ "memory",     required_argument, NULL, 'm' },
	{ "cpus",       required_argument, NULL, 'C' },
	{ "pids",       required_argument, NULL, 'P' },
	{ "blkio",      required_argument, NULL, 'B' },
	{ "bind",       required_argument, NULL, 'b' },
	{ "network",    no_argument,       NULL, 'n' },
	{ "ip",         required_argument, NULL, 'i' },
	{ "bridge",     required_argument, NULL, 'I' },
	{ "gateway",    required_argument, NULL, 'G' },
	{ "subnet",     required_argument, NULL, 'S' },
	{ "detach",     no_argument,       NULL, 'd' },
	{ "name",       required_argument, NULL, 'N' },
	{ "cap-drop",   required_argument, NULL, 1 },
	{ "cap-retain", required_argument, NULL, 2 },
	{ "help",       no_argument,       NULL, '?' },
	{ 0, 0, 0, 0 }
};

static void parse_cap_list(const char *arg, int *caps, int *count)
{
	char *copy = strdup(arg);
	if (!copy) return;
	char *tok = strtok(copy, ",");
	while (tok && *count < MAX_CAPS) {
		if (strncmp(tok, "CAP_", 4) == 0) tok += 4;
		/* Map common capability names to their integer values */
		struct { const char *name; int val; } cap_map[] = {
			{ "CHOWN",            0  },
			{ "DAC_OVERRIDE",     1  },
			{ "DAC_READ_SEARCH",  2  },
			{ "FOWNER",           3  },
			{ "FSETID",           4  },
			{ "KILL",             5  },
			{ "SETGID",           6  },
			{ "SETUID",           7  },
			{ "SETPCAP",          8  },
			{ "LINUX_IMMUTABLE",  9  },
			{ "NET_BIND_SERVICE", 10 },
			{ "NET_BROADCAST",   11 },
			{ "NET_ADMIN",       12 },
			{ "NET_RAW",         13 },
			{ "IPC_LOCK",        14 },
			{ "IPC_OWNER",       15 },
			{ "SYS_MODULE",      16 },
			{ "SYS_RAWIO",       17 },
			{ "SYS_CHROOT",      18 },
			{ "SYS_PTRACE",      19 },
			{ "SYS_PACCT",       20 },
			{ "SYS_ADMIN",       21 },
			{ "SYS_BOOT",        22 },
			{ "SYS_NICE",        23 },
			{ "SYS_RESOURCE",    24 },
			{ "SYS_TIME",        25 },
			{ "SYS_TTY_CONFIG",  26 },
			{ "MKNOD",           27 },
			{ "LEASE",           28 },
			{ "AUDIT_WRITE",     29 },
			{ "AUDIT_CONTROL",   30 },
			{ "SETFCAP",         31 },
			{ "MAC_OVERRIDE",    32 },
			{ "MAC_ADMIN",       33 },
			{ "SYSLOG",          34 },
			{ "WAKE_ALARM",      35 },
			{ "BLOCK_SUSPEND",   36 },
			{ "AUDIT_READ",      37 },
			{ 0, -1 }
		};
		bool found = false;
		for (int i = 0; cap_map[i].name; i++) {
			if (strcasecmp(tok, cap_map[i].name) == 0) {
				caps[(*count)++] = cap_map[i].val;
				found = true;
				break;
			}
		}
		if (!found) {
			WHALE_WARN("unknown capability: %s", tok);
		}
		tok = strtok(NULL, ",");
	}
	free(copy);
}

static size_t parse_size(const char *str)
{
	char *end = NULL;
	unsigned long long val = strtoull(str, &end, 10);
	unsigned long long mult = 1;
	const char *p = end;
	if (!*p) return (size_t)val;
	if (*p == 'b' || *p == 'B') p++;
	if (*p) {
		switch (*p) {
		case 'g': case 'G': mult = 1073741824ULL; break;
		case 'm': case 'M': mult = 1048576ULL;    break;
		case 'k': case 'K': mult = 1024ULL;       break;
		default: mult = 1;
		}
	}
	return (size_t)(val * mult);
}

void config_defaults(struct whale_config *cfg)
{
	memset(cfg, 0, sizeof(*cfg));
	cfg->uid = 0;
	cfg->gid = 0;
	cfg->cpu_shares = 256;
	cfg->pids_limit = 64;
	cfg->blkio_weight = 10;
	cfg->memory_limit = 1073741824; /* 1GB */
	cfg->cap_count = 0;
	cfg->drop_count = 0;
	cfg->enable_network = false;
	snprintf(cfg->bridge, sizeof(cfg->bridge), "whale0");
	snprintf(cfg->subnet, sizeof(cfg->subnet), "10.88.0.0/16");
	snprintf(cfg->gateway, sizeof(cfg->gateway), "10.88.0.1");
	snprintf(cfg->ip_address, sizeof(cfg->ip_address), "10.88.0.2");
}

int parse_args(int argc, char **argv, struct whale_config *cfg, const char *prog)
{
	(void)prog;
	config_defaults(cfg);

	int opt;
	while ((opt = getopt_long(argc, argv, "+r:u:g:h:w:e:m:C:P:B:b:ni:I:G:S:dN:?", long_opts, NULL)) != -1) {
		switch (opt) {
		case 'r':
			snprintf(cfg->rootfs, sizeof(cfg->rootfs), "%s", optarg);
			break;
		case 'u':
			cfg->uid = (uid_t)atoi(optarg);
			break;
		case 'g':
			cfg->gid = (gid_t)atoi(optarg);
			break;
		case 'h':
			snprintf(cfg->hostname, sizeof(cfg->hostname), "%s", optarg);
			break;
		case 'w':
			snprintf(cfg->workdir, sizeof(cfg->workdir), "%s", optarg);
			break;
		case 'e':
			if (cfg->env_count < MAX_ENV) {
				cfg->env[cfg->env_count++] = strdup(optarg);
			}
			break;
		case 'm':
			cfg->memory_limit = parse_size(optarg);
			break;
		case 'C':
			cfg->cpu_shares = atoi(optarg);
			break;
		case 'P':
			cfg->pids_limit = atoi(optarg);
			break;
		case 'B':
			cfg->blkio_weight = atoi(optarg);
			break;
		case 'b': {
			if (cfg->bind_count >= MAX_BINDS) break;
			char *sep = strchr(optarg, ':');
			if (!sep) {
				WHALE_ERR("bind mount must be src:dst, got %s", optarg);
				break;
			}
			size_t srclen = (size_t)(sep - optarg);
			if (srclen >= sizeof(cfg->binds[cfg->bind_count].source)) srclen = sizeof(cfg->binds[cfg->bind_count].source) - 1;
			memcpy(cfg->binds[cfg->bind_count].source, optarg, srclen);
			cfg->binds[cfg->bind_count].source[srclen] = '\0';
			snprintf(cfg->binds[cfg->bind_count].target, sizeof(cfg->binds[cfg->bind_count].target), "%s", sep + 1);
			cfg->binds[cfg->bind_count].readonly = false;
			cfg->bind_count++;
			break;
		}
		case 'n':
			cfg->enable_network = true;
			break;
		case 'i':
			cfg->enable_network = true;
			snprintf(cfg->ip_address, sizeof(cfg->ip_address), "%s", optarg);
			break;
		case 'I':
			snprintf(cfg->bridge, sizeof(cfg->bridge), "%s", optarg);
			break;
		case 'G':
			snprintf(cfg->gateway, sizeof(cfg->gateway), "%s", optarg);
			break;
		case 'S':
			snprintf(cfg->subnet, sizeof(cfg->subnet), "%s", optarg);
			break;
		case 'd':
			cfg->detach = true;
			break;
		case 'N':
			snprintf(cfg->container_name, sizeof(cfg->container_name), "%s", optarg);
			break;
		case 1:
			parse_cap_list(optarg, cfg->drop_caps, &cfg->drop_count);
			break;
		case 2:
			parse_cap_list(optarg, cfg->retain_caps, &cfg->cap_count);
			break;
		case '?':
		default:
			print_usage(prog);
			return -1;
		}
	}

	if (optind >= argc) {
		WHALE_ERR("no command specified");
		print_usage(prog);
		return -1;
	}

	cfg->argc = argc - optind;
	snprintf(cfg->command, sizeof(cfg->command), "%s", argv[optind]);
	for (int i = 0; i < cfg->argc && i < 128; i++) {
		cfg->argv[i] = argv[optind + i];
	}
	cfg->argv[cfg->argc] = NULL;

	if (cfg->rootfs[0] == '\0') {
		WHALE_ERR("--rootfs is required");
		print_usage(prog);
		return -1;
	}

	if (cfg->hostname[0] == '\0') {
		generate_hostname(cfg->hostname, sizeof(cfg->hostname));
	}

	generate_id(cfg->container_id, sizeof(cfg->container_id));

	/* If uid but no gid, set gid = uid */
	if (cfg->gid == 0 && cfg->uid != 0) {
		cfg->gid = cfg->uid;
	}

	return 0;
}

void print_usage(const char *prog)
{
	fprintf(stderr,
		"Usage: %s run [options] <command> [args...]\n"
		"\n"
		"Container options:\n"
		"  -r, --rootfs <path>       Root filesystem path (required)\n"
		"  -u, --uid <uid>           User ID inside container (default: 0)\n"
		"  -g, --gid <gid>           Group ID inside container (default: same as uid)\n"
		"  -h, --hostname <name>     Container hostname\n"
		"  -w, --workdir <dir>       Working directory inside container\n"
		"  -e, --env <key=val>       Set environment variable (can repeat)\n"
		"  -b, --bind <src:dst>      Bind mount a path (can repeat)\n"
		"  -n, --network             Enable container networking\n"
		"  -i, --ip <address>        Container IP address (default: 10.88.0.2)\n"
		"  -I, --bridge <name>       Bridge device name (default: whale0)\n"
		"  -G, --gateway <address>   Gateway address (default: 10.88.0.1)\n"
		"  -S, --subnet <cidr>       Subnet CIDR (default: 10.88.0.0/16)\n"
		"  -d, --detach              Run container in background\n"
		"  -N, --name <name>         Assign a name to the container\n"
		"\n"
		"Resource limits:\n"
		"  -m, --memory <bytes>      Memory limit (suffix: k, m, g; default: 1g)\n"
		"  -C, --cpus <shares>       CPU shares (default: 256)\n"
		"  -P, --pids <count>        Max PIDs (default: 64)\n"
		"  -B, --blkio <weight>      Block I/O weight (default: 10)\n"
		"\n"
		"Security:\n"
		"      --cap-drop <list>     Drop capabilities (comma-separated names)\n"
		"      --cap-retain <list>   Retain capabilities (comma-separated names)\n"
		"\n"
		"Other commands:\n"
		"  ps                        List running containers\n"
		"  kill <id|name>            Kill a running container\n"
		"  rm <id|name>              Remove a container\n"
		"\n",
		prog);
}
