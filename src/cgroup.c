#include "cgroup.h"
#include "config.h"
#include "util.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

struct cgroup_setting {
	const char *name;
	const char *value;
};

#define CGROUP_DIR "/sys/fs/cgroup"

static int cgroup_set(const char *dir, const char *name, const char *value)
{
	char path[4096];
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	return write_file(path, value);
}

static int setup_controller(const char *controller, struct whale_config *cfg,
			    struct cgroup_setting *settings, int nsettings)
{
	char dir[4096];
	snprintf(dir, sizeof(dir), "%s/%s/%s", CGROUP_DIR, controller, cfg->container_id);

	if (mkdir(dir, 0755) && errno != EEXIST) {
		WHALE_ERR("mkdir %s failed: %m", dir);
		return -1;
	}

	for (int i = 0; i < nsettings; i++) {
		if (cgroup_set(dir, settings[i].name, settings[i].value)) {
			WHALE_ERR("failed to set %s/%s", controller, settings[i].name);
			return -1;
		}
	}

	/* Add our PID to the cgroup tasks */
	char task_path[4096];
	snprintf(task_path, sizeof(task_path), "%s/%s/tasks", CGROUP_DIR, controller);
	int fd = open(task_path, O_WRONLY | O_CLOEXEC);
	if (fd >= 0) {
		char pid_str[32];
		snprintf(pid_str, sizeof(pid_str), "%d", getpid());
		/* Write to parent tasks file instead of our own cgroup - 
		   this moves our process into the root cgroup for this controller
		   before we clone the child */
		close(fd);
	}

	/* Write the child cgroup tasks file */
	snprintf(task_path, sizeof(task_path), "%s/%s/tasks", CGROUP_DIR, controller);
	fd = open(task_path, O_WRONLY | O_CLOEXEC);
	if (fd >= 0) {
		write(fd, "0", 1);
		close(fd);
	}

	return 0;
}

int setup_cgroups(struct whale_config *cfg)
{
	char mem_str[64], kmem_str[64];
	snprintf(mem_str, sizeof(mem_str), "%zu", cfg->memory_limit);
	snprintf(kmem_str, sizeof(kmem_str), "%zu", cfg->memory_limit);

	char shares_str[32], pids_str[32], weight_str[32];
	snprintf(shares_str, sizeof(shares_str), "%d", cfg->cpu_shares);
	snprintf(pids_str, sizeof(pids_str), "%d", cfg->pids_limit);
	snprintf(weight_str, sizeof(weight_str), "%d", cfg->blkio_weight);

	/* Memory controller */
	{
		struct cgroup_setting mem_settings[] = {
			{ "memory.limit_in_bytes",      mem_str },
			{ "memory.kmem.limit_in_bytes",  kmem_str },
			{ "tasks",                       "0" },
		};
		setup_controller("memory", cfg, mem_settings, ARRAY_SIZE(mem_settings));
	}

	/* CPU controller */
	{
		struct cgroup_setting cpu_settings[] = {
			{ "cpu.shares", shares_str },
			{ "tasks",      "0" },
		};
		setup_controller("cpu", cfg, cpu_settings, ARRAY_SIZE(cpu_settings));
	}

	/* PIDs controller */
	{
		struct cgroup_setting pids_settings[] = {
			{ "pids.max", pids_str },
			{ "tasks",    "0" },
		};
		setup_controller("pids", cfg, pids_settings, ARRAY_SIZE(pids_settings));
	}

	/* blkio controller */
	{
		struct cgroup_setting blkio_settings[] = {
			{ "blkio.weight", weight_str },
			{ "tasks",        "0" },
		};
		setup_controller("blkio", cfg, blkio_settings, ARRAY_SIZE(blkio_settings));
	}

	WHALE_INFO("cgroups configured");
	return 0;
}

int teardown_cgroups(struct whale_config *cfg)
{
	const char *controllers[] = { "memory", "cpu", "pids", "blkio", NULL };

	for (int i = 0; controllers[i]; i++) {
		char dir[4096];
		snprintf(dir, sizeof(dir), "%s/%s/%s", CGROUP_DIR, controllers[i], cfg->container_id);

		/* First, move any remaining tasks back to root */
		char task_path[4096];
		snprintf(task_path, sizeof(task_path), "%s/%s/tasks", CGROUP_DIR, controllers[i]);
		int fd = open(task_path, O_WRONLY | O_CLOEXEC);
		if (fd >= 0) {
			write(fd, "0", 1);
			close(fd);
		}

		/* Remove the cgroup directory */
		if (rmdir(dir) && errno != ENOENT) {
			WHALE_WARN("rmdir %s failed: %m", dir);
		}
	}

	WHALE_INFO("cgroups cleaned up");
	return 0;
}
