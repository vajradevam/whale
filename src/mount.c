#include "mount.h"
#include "config.h"
#include "util.h"

#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>

int pivot_root(const char *new_root, const char *put_old)
{
	return syscall(SYS_pivot_root, new_root, put_old);
}

static int mount_proc(void)
{
	if (mount("proc", "/proc", "proc", 0, NULL)) {
		WHALE_ERR("mount /proc failed: %m");
		return -1;
	}
	return 0;
}

static int mount_sysfs(void)
{
	if (mount("sysfs", "/sys", "sysfs", 0, NULL)) {
		WHALE_WARN("mount /sys failed: %m (non-fatal)");
	}
	return 0;
}

static int mount_devtmpfs(void)
{
	if (mount("devtmpfs", "/dev", "devtmpfs", 0, NULL)) {
		/* Fallback: minimal devtmpfs */
		if (mount("tmpfs", "/dev", "tmpfs", 0, "mode=0755,size=64M")) {
			WHALE_WARN("mount /dev failed: %m (non-fatal)");
			return 0;
		}
		/* Create essential device nodes */
		struct { const char *path; mode_t mode; int dev; } devs[] = {
			{ "/dev/null",    S_IFCHR | 0666, makedev(1, 3) },
			{ "/dev/zero",    S_IFCHR | 0666, makedev(1, 5) },
			{ "/dev/random",  S_IFCHR | 0666, makedev(1, 8) },
			{ "/dev/urandom", S_IFCHR | 0666, makedev(1, 9) },
			{ "/dev/tty",     S_IFCHR | 0666, makedev(5, 0) },
			{ "/dev/console", S_IFCHR | 0600, makedev(5, 1) },
			{ "/dev/ptmx",    S_IFCHR | 0666, makedev(5, 2) },
			{ "/dev/kmsg",    S_IFCHR | 0600, makedev(1, 11) },
		};
		for (size_t i = 0; i < ARRAY_SIZE(devs); i++) {
			/* Remove any existing file at the path */
			unlink(devs[i].path);
			if (mknod(devs[i].path, devs[i].mode, devs[i].dev)) {
				WHALE_WARN("mknod %s failed: %m", devs[i].path);
			}
		}
	}
	return 0;
}

static int mount_devpts(void)
{
	if (mkdir("/dev/pts", 0755) && errno != EEXIST) {
		WHALE_WARN("mkdir /dev/pts failed: %m");
		return 0;
	}
	if (mount("devpts", "/dev/pts", "devpts", 0, "newinstance,ptmxmode=0666,mode=0620,gid=5")) {
		WHALE_WARN("mount /dev/pts failed: %m (non-fatal)");
	}
	return 0;
}

static int mount_tmpfs(void)
{
	if (mount("tmpfs", "/tmp", "tmpfs", 0, "mode=1777,size=128M")) {
		WHALE_WARN("mount /tmp failed: %m (non-fatal)");
	}
	return 0;
}

static int setup_bind_mounts(struct whale_config *cfg)
{
	for (int i = 0; i < cfg->bind_count; i++) {
		/* Create target directory inside container rootfs */
		char target[4096];
		snprintf(target, sizeof(target), "%s/%s", cfg->rootfs,
			 cfg->binds[i].target[0] == '/' ? cfg->binds[i].target + 1 : cfg->binds[i].target);

		struct stat st;
		if (stat(cfg->binds[i].source, &st)) {
			WHALE_WARN("bind source %s does not exist, skipping", cfg->binds[i].source);
			continue;
		}
		if (S_ISDIR(st.st_mode)) {
			mkdir(target, 0755);
		} else {
			/* Create parent directories */
			char *dir = strdup(target);
			if (dir) {
				char *d = dirname(dir);
				mkdir(d, 0755);
				free(dir);
			}
			/* Create file if it doesn't exist */
			int fd = open(target, O_CREAT | O_WRONLY | O_CLOEXEC, 0644);
			if (fd >= 0) close(fd);
		}

		unsigned long flags = MS_BIND | MS_REC;
		if (cfg->binds[i].readonly) flags |= MS_RDONLY;
		if (mount(cfg->binds[i].source, target, NULL, flags, NULL)) {
			WHALE_ERR("bind mount %s -> %s failed: %m",
				  cfg->binds[i].source, target);
			return -1;
		}
		WHALE_INFO("bind mount %s -> %s", cfg->binds[i].source, target);
	}
	return 0;
}

int setup_mounts(struct whale_config *cfg)
{
	/* Remount everything as private so our mounts don't leak */
	if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL)) {
		WHALE_ERR("MS_PRIVATE remount failed: %m");
		return -1;
	}

	/* Create temp directory for bind mount + pivot */
	char mount_dir[] = "/tmp/whale-XXXXXX";
	if (!mkdtemp(mount_dir)) {
		WHALE_ERR("mkdtemp failed: %m");
		return -1;
	}

	/* Bind mount rootfs to temp location */
	if (mount(cfg->rootfs, mount_dir, NULL, MS_BIND | MS_REC | MS_PRIVATE, NULL)) {
		WHALE_ERR("bind mount rootfs failed: %m");
		rmdir(mount_dir);
		return -1;
	}

	/* Create old-root directory inside mount_dir */
	char old_root[4096];
	snprintf(old_root, sizeof(old_root), "%s/whale-old-XXXXXX", mount_dir);
	if (!mkdtemp(old_root)) {
		WHALE_ERR("mkdtemp old_root failed: %m");
		umount(mount_dir);
		rmdir(mount_dir);
		return -1;
	}

	/* Pivot root: swap / with our rootfs */
	if (pivot_root(mount_dir, old_root)) {
		WHALE_ERR("pivot_root failed: %m");
		umount(mount_dir);
		rmdir(mount_dir);
		return -1;
	}

	/* Now we're in the new root. Unmount old root. */
	if (chdir("/")) {
		WHALE_ERR("chdir / failed: %m");
		return -1;
	}

	char *old_root_name = basename(old_root);
	char old_root_path[4096];
	snprintf(old_root_path, sizeof(old_root_path), "/%s", old_root_name);

	if (umount2(old_root_path, MNT_DETACH)) {
		WHALE_WARN("umount old_root failed: %m");
	}
	if (rmdir(old_root_path)) {
		WHALE_WARN("rmdir old_root failed: %m");
	}

	/* Mount /proc, /sys, /dev, /dev/pts, /tmp */
	mount_proc();
	mount_sysfs();
	mount_devtmpfs();
	mount_devpts();
	mount_tmpfs();

	/* Apply bind mounts inside new root */
	setup_bind_mounts(cfg);

	WHALE_INFO("mounts configured");
	return 0;
}
