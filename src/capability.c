#include "capability.h"
#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/capability.h>
#include <sys/prctl.h>
#include <linux/capability.h>

/* All capabilities in the kernel */
static const int all_caps[] = {
	CAP_CHOWN,
	CAP_DAC_OVERRIDE,
	CAP_DAC_READ_SEARCH,
	CAP_FOWNER,
	CAP_FSETID,
	CAP_KILL,
	CAP_SETGID,
	CAP_SETUID,
	CAP_SETPCAP,
	CAP_LINUX_IMMUTABLE,
	CAP_NET_BIND_SERVICE,
	CAP_NET_BROADCAST,
	CAP_NET_ADMIN,
	CAP_NET_RAW,
	CAP_IPC_LOCK,
	CAP_IPC_OWNER,
	CAP_SYS_MODULE,
	CAP_SYS_RAWIO,
	CAP_SYS_CHROOT,
	CAP_SYS_PTRACE,
	CAP_SYS_PACCT,
	CAP_SYS_ADMIN,
	CAP_SYS_BOOT,
	CAP_SYS_NICE,
	CAP_SYS_RESOURCE,
	CAP_SYS_TIME,
	CAP_SYS_TTY_CONFIG,
	CAP_MKNOD,
	CAP_LEASE,
	CAP_AUDIT_WRITE,
	CAP_AUDIT_CONTROL,
	CAP_SETFCAP,
	CAP_MAC_OVERRIDE,
	CAP_MAC_ADMIN,
	CAP_SYSLOG,
	CAP_WAKE_ALARM,
	CAP_BLOCK_SUSPEND,
	CAP_AUDIT_READ,
	CAP_PERFMON,
	CAP_BPF,
	CAP_CHECKPOINT_RESTORE,
};

static bool cap_in_list(int cap, int *list, int count)
{
	for (int i = 0; i < count; i++) {
		if (list[i] == cap) return true;
	}
	return false;
}

int drop_capabilities(int *retain_caps, int cap_count)
{
	int drop_list[64];
	int drop_count = 0;

	for (size_t i = 0; i < ARRAY_SIZE(all_caps); i++) {
		if (!cap_in_list(all_caps[i], retain_caps, cap_count)) {
			if (drop_count < 64) {
				drop_list[drop_count++] = all_caps[i];
			}
		}
	}

	if (drop_count == 0) {
		WHALE_INFO("no capabilities to drop");
		return 0;
	}

	/* Drop from bounding set (permanent for child and its descendants) */
	for (int i = 0; i < drop_count; i++) {
		if (prctl(PR_CAPBSET_DROP, drop_list[i], 0, 0, 0)) {
			if (errno != EINVAL) {
				WHALE_ERR("prctl PR_CAPBSET_DROP %d failed: %m", drop_list[i]);
				return -1;
			}
		}
	}

	/* Clear from inheritable set */
	cap_t caps = cap_get_proc();
	if (!caps) {
		WHALE_ERR("cap_get_proc failed: %m");
		return -1;
	}
	if (cap_set_flag(caps, CAP_INHERITABLE, drop_count, drop_list, CAP_CLEAR)) {
		WHALE_ERR("cap_set_flag failed: %m");
		cap_free(caps);
		return -1;
	}
	/* Also clear effective and permitted for dropped caps */
	if (cap_set_flag(caps, CAP_EFFECTIVE, drop_count, drop_list, CAP_CLEAR)) {
		WHALE_ERR("cap_set_flag effective failed: %m");
		cap_free(caps);
		return -1;
	}
	if (cap_set_flag(caps, CAP_PERMITTED, drop_count, drop_list, CAP_CLEAR)) {
		WHALE_ERR("cap_set_flag permitted failed: %m");
		cap_free(caps);
		return -1;
	}
	if (cap_set_proc(caps)) {
		WHALE_ERR("cap_set_proc failed: %m");
		cap_free(caps);
		return -1;
	}
	cap_free(caps);
	return 0;
}
