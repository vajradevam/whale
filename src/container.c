#include "container.h"
#include "config.h"
#include "util.h"
#include "namespace.h"
#include "mount.h"
#include "cgroup.h"
#include "capability.h"
#include "seccomp.h"
#include "network.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/mount.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>

extern char **environ;

#define STATE_DIR "/tmp/whale/containers"
#define STACK_SIZE (1024 * 1024)

static volatile sig_atomic_t child_exited = 0;
static pid_t g_child_pid = 0;

static void sigchild_handler(int sig)
{
	(void)sig;
	child_exited = 1;
}

static void forward_signal(int sig)
{
	if (g_child_pid > 0) {
		kill(g_child_pid, sig);
	}
}

static void sigterm_handler(int sig)
{
	forward_signal(sig);
}

static int child_func(void *arg)
{
	struct whale_config *cfg = (struct whale_config *)arg;

	if (sethostname(cfg->hostname, strlen(cfg->hostname))) {
		WHALE_ERR("sethostname failed: %m");
		return -1;
	}

	if (setup_mounts(cfg)) {
		return -1;
	}

	/* Try user namespace */
	if (setup_userns(cfg->sync_fd)) {
		return -1;
	}

	/* Switch to target uid/gid */
	if (cfg->uid != 0 || cfg->gid != 0) {
		gid_t gid = cfg->gid;
		if (setgroups(1, &gid)) {
			WHALE_WARN("setgroups failed: %m (user namespace may be unavailable)");
		}
		if (setresgid(cfg->gid, cfg->gid, cfg->gid)) {
			WHALE_WARN("setresgid failed: %m");
		}
		if (setresuid(cfg->uid, cfg->uid, cfg->uid)) {
			WHALE_WARN("setresuid failed: %m");
		}
	}

	if (cfg->workdir[0]) {
		if (chdir(cfg->workdir)) {
			WHALE_WARN("chdir to %s failed: %m", cfg->workdir);
		}
	}

	if (drop_capabilities(cfg->retain_caps, cfg->cap_count, cfg->drop_caps, cfg->drop_count)) {
		return -1;
	}

	if (apply_seccomp()) {
		return -1;
	}

	if (cfg->env_count > 0) {
		for (int i = 0; i < cfg->env_count; i++) {
			if (cfg->env[i]) {
				putenv(cfg->env[i]);
			}
		}
	}

	if (execve(cfg->argv[0], cfg->argv, environ)) {
		WHALE_ERR("execve %s failed: %m", cfg->argv[0]);
		return -1;
	}
	return 0;
}

static int save_state(struct whale_config *cfg, pid_t pid)
{
	char dir[4096];
	snprintf(dir, sizeof(dir), "%s/%s", STATE_DIR, cfg->container_id);
	mkdir(dir, 0755);

	char path[4096];
	snprintf(path, sizeof(path), "%s/pid", dir);
	char pid_str[32];
	snprintf(pid_str, sizeof(pid_str), "%d", pid);
	write_file(path, pid_str);

	snprintf(path, sizeof(path), "%s/cmd", dir);
	write_file(path, cfg->command);

	if (cfg->container_name[0]) {
		snprintf(path, sizeof(path), "%s/name", dir);
		write_file(path, cfg->container_name);
	}
	return 0;
}

static int load_state_pid(const char *id, pid_t *pid)
{
	char path[4096];
	snprintf(path, sizeof(path), "%s/%s/pid", STATE_DIR, id);
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return -1;
	char buf[64];
	int n = (int)read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (n <= 0) return -1;
	buf[n] = '\0';
	*pid = (pid_t)atoi(buf);
	return 0;
}

int container_run(struct whale_config *cfg)
{
	int sockets[2] = {0};
	struct sigaction sa = {0};

	if (socketpair(AF_LOCAL, SOCK_SEQPACKET, 0, sockets)) {
		WHALE_ERR("socketpair failed: %m");
		return -1;
	}
	if (fcntl(sockets[0], F_SETFD, FD_CLOEXEC)) {
		WHALE_ERR("fcntl failed: %m");
		close(sockets[0]);
		close(sockets[1]);
		return -1;
	}

	if (setup_cgroups(cfg)) {
		close(sockets[0]);
		close(sockets[1]);
		return -1;
	}

	char *stack = malloc(STACK_SIZE);
	if (!stack) {
		WHALE_ERR("malloc failed: %m");
		teardown_cgroups(cfg);
		close(sockets[0]);
		close(sockets[1]);
		return -1;
	}

	cfg->sync_fd = sockets[1];

	int flags = clone_flags() | SIGCHLD;
	g_child_pid = clone(child_func, stack + STACK_SIZE, flags, cfg);
	if (g_child_pid == -1) {
		WHALE_ERR("clone failed: %m");
		free(stack);
		teardown_cgroups(cfg);
		close(sockets[0]);
		close(sockets[1]);
		return -1;
	}

	WHALE_INFO("container %s started (pid: %d)", cfg->container_id, g_child_pid);
	close(sockets[1]);

	if (handle_userns_map(g_child_pid, sockets[0])) {
		WHALE_WARN("user namespace setup failed, continuing");
	}

	if (add_pid_to_cgroups(cfg, g_child_pid)) {
		WHALE_WARN("cgroup pid placement failed, continuing");
	}

	if (cfg->enable_network) {
		if (setup_network(cfg, g_child_pid)) {
			WHALE_WARN("network setup failed, continuing");
		}
	}

	if (save_state(cfg, g_child_pid)) {
		WHALE_WARN("state save failed, continuing");
	}

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = sigchild_handler;
	sa.sa_flags = SA_NOCLDSTOP;
	sigaction(SIGCHLD, &sa, NULL);

	sa.sa_handler = sigterm_handler;
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGHUP, &sa, NULL);

	if (cfg->detach) {
		WHALE_INFO("container %s running in background (pid: %d)",
			   cfg->container_id, g_child_pid);
		signal(SIGCHLD, SIG_IGN);
		close(sockets[0]);
		free(stack);
		return 0;
	}

	int status = 0;
	pid_t waited = waitpid(g_child_pid, &status, 0);
	if (waited == -1) {
		WHALE_ERR("waitpid failed: %m");
	}

	if (cfg->enable_network) {
		teardown_network(cfg);
	}
	teardown_cgroups(cfg);

	char path[4096];
	char state_path[4096];
	snprintf(state_path, sizeof(state_path), "%s/%s", STATE_DIR, cfg->container_id);
	snprintf(path, sizeof(path), "%s/pid", state_path);
	unlink(path);
	snprintf(path, sizeof(path), "%s/cmd", state_path);
	unlink(path);
	snprintf(path, sizeof(path), "%s/name", state_path);
	unlink(path);
	rmdir(state_path);

	close(sockets[0]);
	free(stack);
	g_child_pid = 0;

	if (WIFEXITED(status)) {
		WHALE_INFO("container exited with status %d", WEXITSTATUS(status));
		return WEXITSTATUS(status);
	} else if (WIFSIGNALED(status)) {
		WHALE_INFO("container killed by signal %d", WTERMSIG(status));
		return 128 + WTERMSIG(status);
	}
	return 0;
}

int list_containers(void)
{
	DIR *dir = opendir(STATE_DIR);
	if (!dir) {
		if (errno == ENOENT) {
			printf("%-20s %-10s %-30s %s\n", "CONTAINER ID", "PID", "COMMAND", "NAME");
			printf("(no containers)\n");
			return 0;
		}
		WHALE_ERR("opendir %s failed: %m", STATE_DIR);
		return -1;
	}

	printf("%-20s %-10s %-30s %s\n", "CONTAINER ID", "PID", "COMMAND", "NAME");
	struct dirent *entry;
	while ((entry = readdir(dir))) {
		if (entry->d_name[0] == '.') continue;

		char path[4096];
		snprintf(path, sizeof(path), "%s/%s/pid", STATE_DIR, entry->d_name);
		int fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd < 0) continue;
		char buf[256];
		int n = (int)read(fd, buf, sizeof(buf) - 1);
		close(fd);
		if (n <= 0) continue;
		buf[n] = '\0';

		pid_t pid = (pid_t)atoi(buf);
		if (kill(pid, 0) && errno == ESRCH) continue;

		snprintf(path, sizeof(path), "%s/%s/cmd", STATE_DIR, entry->d_name);
		fd = open(path, O_RDONLY | O_CLOEXEC);
		char cmd[256] = "";
		if (fd >= 0) {
			n = (int)read(fd, cmd, sizeof(cmd) - 1);
			close(fd);
			if (n > 0) cmd[n] = '\0';
		}

		char name[256] = "";
		snprintf(path, sizeof(path), "%s/%s/name", STATE_DIR, entry->d_name);
		fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd >= 0) {
			n = (int)read(fd, name, sizeof(name) - 1);
			close(fd);
			if (n > 0) name[n] = '\0';
		}

		char id_short[21];
		snprintf(id_short, sizeof(id_short), "%.20s", entry->d_name);
		printf("%-20s %-10d %-30s %s\n", id_short, pid, cmd, name);
	}
	closedir(dir);
	return 0;
}

int kill_container(const char *id_or_name)
{
	DIR *dir = opendir(STATE_DIR);
	if (!dir) {
		WHALE_ERR("no containers found");
		return -1;
	}

	struct dirent *entry;
	while ((entry = readdir(dir))) {
		if (entry->d_name[0] == '.') continue;

		if (strncmp(entry->d_name, id_or_name, strlen(id_or_name)) == 0) {
			pid_t pid = 0;
			if (load_state_pid(entry->d_name, &pid)) continue;
			if (kill(pid, SIGKILL)) {
				WHALE_ERR("kill %d failed: %m", pid);
				closedir(dir);
				return -1;
			}
			WHALE_INFO("killed container %s (pid %d)", entry->d_name, pid);
			closedir(dir);
			return 0;
		}

		char path[4096];
		snprintf(path, sizeof(path), "%s/%s/name", STATE_DIR, entry->d_name);
		int fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd >= 0) {
			char name[256] = "";
			int n = (int)read(fd, name, sizeof(name) - 1);
			close(fd);
			if (n > 0) name[n] = '\0';
			if (strcmp(name, id_or_name) == 0) {
				pid_t pid = 0;
				if (load_state_pid(entry->d_name, &pid)) continue;
				if (kill(pid, SIGKILL)) {
					WHALE_ERR("kill %d failed: %m", pid);
					closedir(dir);
					return -1;
				}
				WHALE_INFO("killed container %s (pid %d)", entry->d_name, pid);
				closedir(dir);
				return 0;
			}
		}
	}
	closedir(dir);
	WHALE_ERR("no container found matching '%s'", id_or_name);
	return -1;
}

int remove_container(const char *id_or_name)
{
	DIR *dir = opendir(STATE_DIR);
	if (!dir) {
		WHALE_ERR("no containers found");
		return -1;
	}

	struct dirent *entry;
	while ((entry = readdir(dir))) {
		if (entry->d_name[0] == '.') continue;

		if (strncmp(entry->d_name, id_or_name, strlen(id_or_name)) == 0) {
			pid_t pid = 0;
			if (load_state_pid(entry->d_name, &pid) == 0) {
				if (kill(pid, 0) == 0) {
					WHALE_ERR("container %s still running (pid %d)",
						  entry->d_name, pid);
					closedir(dir);
					return -1;
				}
			}
			char path[4096];
			snprintf(path, sizeof(path), "%s/%s/pid", STATE_DIR, entry->d_name);
			unlink(path);
			snprintf(path, sizeof(path), "%s/%s/cmd", STATE_DIR, entry->d_name);
			unlink(path);
			snprintf(path, sizeof(path), "%s/%s/name", STATE_DIR, entry->d_name);
			unlink(path);
			snprintf(path, sizeof(path), "%s/%s", STATE_DIR, entry->d_name);
			rmdir(path);
			WHALE_INFO("removed container %s", entry->d_name);
			closedir(dir);
			return 0;
		}

		char path[4096];
		snprintf(path, sizeof(path), "%s/%s/name", STATE_DIR, entry->d_name);
		int fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd >= 0) {
			char name[256] = "";
			int n = (int)read(fd, name, sizeof(name) - 1);
			close(fd);
			if (n > 0) name[n] = '\0';
			if (strcmp(name, id_or_name) == 0) {
				pid_t pid = 0;
				if (load_state_pid(entry->d_name, &pid) == 0) {
					if (kill(pid, 0) == 0) {
						WHALE_ERR("container %s still running", entry->d_name);
						closedir(dir);
						return -1;
					}
				}
				char p[4096];
				snprintf(p, sizeof(p), "%s/%s/pid", STATE_DIR, entry->d_name);
				unlink(p);
				snprintf(p, sizeof(p), "%s/%s/cmd", STATE_DIR, entry->d_name);
				unlink(p);
				snprintf(p, sizeof(p), "%s/%s/name", STATE_DIR, entry->d_name);
				unlink(p);
				snprintf(p, sizeof(p), "%s/%s", STATE_DIR, entry->d_name);
				rmdir(p);
				WHALE_INFO("removed container %s", entry->d_name);
				closedir(dir);
				return 0;
			}
		}
	}
	closedir(dir);
	WHALE_ERR("no container found matching '%s'", id_or_name);
	return -1;
}

void container_init(void)
{
	mkdir(STATE_DIR, 0755);
	mkdir("/tmp/whale/net", 0755);
}
