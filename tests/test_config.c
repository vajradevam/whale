#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/config.h"

extern int assertions_passed;
extern int assertions_failed;
extern int optind;

#define ASSERT_EQ(actual, expected) do { \
	if ((actual) != (expected)) { \
		fprintf(stderr, "  FAIL at %s:%d: expected %ld, got %ld\n", \
			__FILE__, __LINE__, (long)(expected), (long)(actual)); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define ASSERT_STREQ(actual, expected) do { \
	if (strcmp((actual), (expected)) != 0) { \
		fprintf(stderr, "  FAIL at %s:%d: expected \"%s\", got \"%s\"\n", \
			__FILE__, __LINE__, (expected), (actual)); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define ASSERT_TRUE(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "  FAIL at %s:%d: expected true\n", \
			__FILE__, __LINE__); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define ASSERT_GT(a, b) do { \
	if ((a) <= (b)) { \
		fprintf(stderr, "  FAIL at %s:%d: %ld <= %ld\n", \
			__FILE__, __LINE__, (long)(a), (long)(b)); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

static char **make_argv(const char *args[], int *argc_out)
{
	int count = 0;
	while (args[count]) count++;
	char **argv = calloc((size_t)(count + 1), sizeof(char *));
	for (int i = 0; i < count; i++)
		argv[i] = strdup(args[i]);
	*argc_out = count;
	return argv;
}

static void free_argv(char **argv, int argc)
{
	for (int i = 0; i < argc; i++)
		free(argv[i]);
	free(argv);
}

void test_config_defaults(void)
{
	struct whale_config cfg;
	config_defaults(&cfg);

	ASSERT_EQ(cfg.uid, 0);
	ASSERT_EQ(cfg.gid, 0);
	ASSERT_EQ(cfg.cpu_shares, 256);
	ASSERT_EQ(cfg.pids_limit, 64);
	ASSERT_EQ(cfg.blkio_weight, 10);
	ASSERT_EQ(cfg.memory_limit, 1073741824UL);
	ASSERT_EQ(cfg.cap_count, 0);
	ASSERT_EQ(cfg.enable_network, false);
	ASSERT_EQ(cfg.env_count, 0);
	ASSERT_EQ(cfg.bind_count, 0);
	ASSERT_EQ(cfg.argc, 0);
	ASSERT_STREQ(cfg.bridge, "whale0");
	ASSERT_STREQ(cfg.subnet, "10.88.0.0/16");
	ASSERT_STREQ(cfg.gateway, "10.88.0.1");
	ASSERT_STREQ(cfg.ip_address, "10.88.0.2");
}

void test_parse_defaults(void)
{
	const char *args[] = {"whale", "-r", "/tmp/rootfs", "/bin/sh", NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, 0);
	ASSERT_STREQ(cfg.rootfs, "/tmp/rootfs");
	ASSERT_STREQ(cfg.command, "/bin/sh");
	ASSERT_EQ(cfg.argc, 1);
	ASSERT_STREQ(cfg.argv[0], "/bin/sh");
	ASSERT_TRUE(cfg.hostname[0] != '\0');
	ASSERT_EQ(cfg.uid, 0);
	ASSERT_EQ(cfg.gid, 0);
	ASSERT_EQ(cfg.memory_limit, 1073741824UL);

	free_argv(argv, argc);
}

void test_parse_args_basic(void)
{
	const char *args[] = {"whale", "-r", "/mnt/root", "-u", "1000", "-g", "2000",
			     "-h", "myhost", "-w", "/home", "/bin/bash", "-x", NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, 0);
	ASSERT_STREQ(cfg.rootfs, "/mnt/root");
	ASSERT_EQ(cfg.uid, 1000);
	ASSERT_EQ(cfg.gid, 2000);
	ASSERT_STREQ(cfg.hostname, "myhost");
	ASSERT_STREQ(cfg.workdir, "/home");
	ASSERT_STREQ(cfg.command, "/bin/bash");
	ASSERT_EQ(cfg.argc, 2);
	ASSERT_STREQ(cfg.argv[0], "/bin/bash");
	ASSERT_STREQ(cfg.argv[1], "-x");

	free_argv(argv, argc);
}

void test_parse_args_rootfs_required(void)
{
	const char *args[] = {"whale", "/bin/sh", NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, -1); /* should fail - no rootfs */

	free_argv(argv, argc);
}

void test_parse_args_all_options(void)
{
	const char *args[] = {"whale", "-r", "/rootfs", "-u", "500", "-g", "600",
			     "-h", "testbox", "-w", "/app", "-m", "256m",
			     "-C", "512", "-P", "128", "-B", "50",
			     "-n", "-i", "10.88.0.10", "-I", "br-test",
			     "-G", "10.88.0.1", "-S", "10.88.0.0/24",
			     "-d", "-N", "mycontainer",
			     "/app/server", "--port", "8080",
			     NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, 0);
	ASSERT_STREQ(cfg.rootfs, "/rootfs");
	ASSERT_EQ(cfg.uid, 500);
	ASSERT_EQ(cfg.gid, 600);
	ASSERT_STREQ(cfg.hostname, "testbox");
	ASSERT_STREQ(cfg.workdir, "/app");
	ASSERT_EQ(cfg.memory_limit, 268435456UL);
	ASSERT_EQ(cfg.cpu_shares, 512);
	ASSERT_EQ(cfg.pids_limit, 128);
	ASSERT_EQ(cfg.blkio_weight, 50);
	ASSERT_EQ(cfg.enable_network, true);
	ASSERT_STREQ(cfg.ip_address, "10.88.0.10");
	ASSERT_STREQ(cfg.bridge, "br-test");
	ASSERT_STREQ(cfg.gateway, "10.88.0.1");
	ASSERT_STREQ(cfg.subnet, "10.88.0.0/24");
	ASSERT_EQ(cfg.detach, true);
	ASSERT_STREQ(cfg.container_name, "mycontainer");
	ASSERT_EQ(cfg.argc, 3);
	ASSERT_STREQ(cfg.argv[0], "/app/server");
	ASSERT_STREQ(cfg.argv[1], "--port");
	ASSERT_STREQ(cfg.argv[2], "8080");

	free_argv(argv, argc);
}

void test_parse_args_bind_mounts(void)
{
	const char *args[] = {"whale", "-r", "/rootfs",
			     "-b", "/host/data:/container/data",
			     "-b", "/etc/passwd:/etc/passwd",
			     "/bin/sh", NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, 0);
	ASSERT_EQ(cfg.bind_count, 2);
	ASSERT_STREQ(cfg.binds[0].source, "/host/data");
	ASSERT_STREQ(cfg.binds[0].target, "/container/data");
	ASSERT_STREQ(cfg.binds[1].source, "/etc/passwd");
	ASSERT_STREQ(cfg.binds[1].target, "/etc/passwd");

	free_argv(argv, argc);
}

void test_parse_args_environment(void)
{
	const char *args[] = {"whale", "-r", "/rootfs",
			     "-e", "PATH=/usr/bin:/bin",
			     "-e", "HOME=/root",
			     "-e", "FOO=bar=baz",
			     "/bin/sh", NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, 0);
	ASSERT_EQ(cfg.env_count, 3);
	ASSERT_STREQ(cfg.env[0], "PATH=/usr/bin:/bin");
	ASSERT_STREQ(cfg.env[1], "HOME=/root");
	ASSERT_STREQ(cfg.env[2], "FOO=bar=baz");

	for (int i = 0; i < cfg.env_count; i++) free(cfg.env[i]);
	free_argv(argv, argc);
}

void test_parse_args_capabilities(void)
{
	const char *args[] = {"whale", "-r", "/rootfs",
			     "--cap-retain", "NET_ADMIN,NET_RAW,SYS_PTRACE",
			     "--cap-drop", "SYS_ADMIN,SYS_BOOT",
			     "/bin/sh", NULL};
	int argc;
	char **argv = make_argv(args, &argc);

	struct whale_config cfg;
	optind = 0;
	int rc = parse_args(argc, argv, &cfg, "whale");
	ASSERT_EQ(rc, 0);
	ASSERT_GT(cfg.cap_count, 0);

	free_argv(argv, argc);
}
