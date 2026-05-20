#include "namespace.h"
#include "util.h"
#include "config.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/prctl.h>

#define USERNS_OFFSET 10000
#define USERNS_COUNT 2000

int clone_flags(void)
{
	return CLONE_NEWNS |
	       CLONE_NEWCGROUP |
	       CLONE_NEWPID |
	       CLONE_NEWIPC |
	       CLONE_NEWNET |
	       CLONE_NEWUTS;
}

int setup_userns(int sync_fd)
{
	/* Try to create a user namespace */
	int has_userns = !unshare(CLONE_NEWUSER);
	if (write(sync_fd, &has_userns, sizeof(has_userns)) != sizeof(has_userns)) {
		WHALE_ERR("write to parent failed: %m");
		return -1;
	}
	int parent_ok = 0;
	if (read(sync_fd, &parent_ok, sizeof(parent_ok)) != sizeof(parent_ok)) {
		WHALE_ERR("read from parent failed: %m");
		return -1;
	}
	if (parent_ok) return -1;
	if (has_userns) {
		WHALE_INFO("user namespace created");
	} else {
		WHALE_WARN("user namespaces not available, continuing without");
	}
	return 0;
}

int handle_userns_map(pid_t child_pid, int sync_fd)
{
	int has_userns = 0;
	if (read(sync_fd, &has_userns, sizeof(has_userns)) != sizeof(has_userns)) {
		WHALE_ERR("read from child failed: %m");
		int err = 1;
		write(sync_fd, &err, sizeof(err));
		return -1;
	}

	int result = 0;

	if (has_userns) {
		char path[4096];
		char *maps[] = { "uid_map", "gid_map", NULL };
		for (int i = 0; maps[i]; i++) {
			snprintf(path, sizeof(path), "/proc/%d/%s", child_pid, maps[i]);
			int fd = open(path, O_WRONLY | O_CLOEXEC);
			if (fd < 0) {
				WHALE_ERR("open %s failed: %m", path);
				result = -1;
				break;
			}
			char buf[128];
			snprintf(buf, sizeof(buf), "0 %d %d\n", USERNS_OFFSET, USERNS_COUNT);
			if (write(fd, buf, strlen(buf)) < 0) {
				WHALE_ERR("write %s failed: %m", path);
				close(fd);
				result = -1;
				break;
			}
			close(fd);
			WHALE_DBG("wrote mapping to %s", path);
		}
	}

	int ok = result ? 1 : 0;
	if (write(sync_fd, &ok, sizeof(ok)) != sizeof(ok)) {
		WHALE_ERR("write to child failed: %m");
		return -1;
	}
	return result;
}
