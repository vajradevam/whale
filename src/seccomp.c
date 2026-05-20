#include "seccomp.h"
#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <seccomp.h>
#include <linux/capability.h>
#include <sched.h>
#include <linux/ioctl.h>
#include <asm/ioctls.h>
#include <sys/stat.h>

#define SCMP_FAIL SCMP_ACT_ERRNO(EPERM)
#define SCMP_KILL SCMP_ACT_KILL

int apply_seccomp(void)
{
	scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_ALLOW);
	if (!ctx) {
		WHALE_ERR("seccomp_init failed");
		return -1;
	}

	int rc = 0;

	/* Block setuid/setgid bit creation via chmod/fchmod/fchmodat */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(chmod), 1,
			       SCMP_A1(SCMP_CMP_MASKED_EQ, S_ISUID, S_ISUID));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(chmod), 1,
			       SCMP_A1(SCMP_CMP_MASKED_EQ, S_ISGID, S_ISGID));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(fchmod), 1,
			       SCMP_A1(SCMP_CMP_MASKED_EQ, S_ISUID, S_ISUID));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(fchmod), 1,
			       SCMP_A1(SCMP_CMP_MASKED_EQ, S_ISGID, S_ISGID));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(fchmodat), 1,
			       SCMP_A2(SCMP_CMP_MASKED_EQ, S_ISUID, S_ISUID));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(fchmodat), 1,
			       SCMP_A2(SCMP_CMP_MASKED_EQ, S_ISGID, S_ISGID));

	/* Block creating new user namespaces (privilege escalation risk) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(unshare), 1,
			       SCMP_A0(SCMP_CMP_MASKED_EQ, CLONE_NEWUSER, CLONE_NEWUSER));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(clone), 1,
			       SCMP_A0(SCMP_CMP_MASKED_EQ, CLONE_NEWUSER, CLONE_NEWUSER));
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(clone3), 1,
			       SCMP_A0(SCMP_CMP_MASKED_EQ, CLONE_NEWUSER, CLONE_NEWUSER));

	/* Block TIOCSTI ioctl (terminal injection) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(ioctl), 1,
			       SCMP_A1(SCMP_CMP_MASKED_EQ, TIOCSTI, TIOCSTI));

	/* Block kernel keyring operations (not namespaced) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(keyctl), 0);
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(add_key), 0);
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(request_key), 0);

	/* Block ptrace (can bypass seccomp on some kernels) */
	rc |= seccomp_rule_add(ctx, SCMP_KILL, SCMP_SYS(ptrace), 0);

	/* Block NUMA syscalls (potential DoS) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(mbind), 0);
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(migrate_pages), 0);
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(move_pages), 0);
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(set_mempolicy), 0);

	/* Block userfaultfd (used in many kernel exploits) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(userfaultfd), 0);

	/* Block perf_event_open (information leak) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(perf_event_open), 0);

	/* Block bpf (kernel code execution risk) */
	rc |= seccomp_rule_add(ctx, SCMP_FAIL, SCMP_SYS(bpf), 0);

	/* Set no-new-privs to prevent setuid/setcap execution */
	rc |= seccomp_attr_set(ctx, SCMP_FLTATR_CTL_NNP, 1);

	if (rc) {
		WHALE_ERR("seccomp_rule_add failed");
		seccomp_release(ctx);
		return -1;
	}

	if (seccomp_load(ctx)) {
		WHALE_ERR("seccomp_load failed: %m");
		seccomp_release(ctx);
		return -1;
	}

	seccomp_release(ctx);
	return 0;
}
