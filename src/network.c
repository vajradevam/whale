#include "network.h"

#include <stdarg.h>
#include "config.h"
#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define CMD_LEN 4096

static int run_cmd(const char *fmt, ...)
{
	char cmd[CMD_LEN];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(cmd, sizeof(cmd), fmt, ap);
	va_end(ap);

	int rc = system(cmd);
	if (rc == -1) {
		WHALE_ERR("system() failed");
		return -1;
	}
	if (WIFEXITED(rc) && WEXITSTATUS(rc) != 0) {
		WHALE_WARN("command failed (exit %d): %s", WEXITSTATUS(rc), cmd);
		return -1;
	}
	return 0;
}

int setup_network(struct whale_config *cfg, pid_t child_pid)
{
	/* Ensure bridge exists */
	run_cmd("ip link add %s type bridge 2>/dev/null || true", cfg->bridge);
	run_cmd("ip link set %s up", cfg->bridge);
	run_cmd("ip addr add %s dev %s", cfg->gateway, cfg->bridge);

	/* Create veth pair */
	char veth_host[64], veth_cont[64];
	snprintf(veth_host, sizeof(veth_host), "veth%.10s", cfg->container_id);
	snprintf(veth_cont, sizeof(veth_cont), "eth0");

	run_cmd("ip link add %s type veth peer name %s", veth_host, veth_cont);
	run_cmd("ip link set %s master %s", veth_host, cfg->bridge);
	run_cmd("ip link set %s up", veth_host);

	/* Move container end into child's network namespace */
	run_cmd("ip link set %s netns %d", veth_cont, child_pid);

	/* Configure inside container (we need to use nsenter) */
	run_cmd("nsenter -t %d -n ip link set lo up", child_pid);
	run_cmd("nsenter -t %d -n ip link set %s up", child_pid, veth_cont);
	run_cmd("nsenter -t %d -n ip addr add %s dev %s", child_pid, cfg->ip_address, veth_cont);
	run_cmd("nsenter -t %d -n ip route add default via %s", child_pid, cfg->gateway);

	/* Set up NAT */
	run_cmd("iptables -t nat -C POSTROUTING -s %s -j MASQUERADE 2>/dev/null || "
		"iptables -t nat -A POSTROUTING -s %s -j MASQUERADE",
		cfg->subnet, cfg->subnet);
	run_cmd("iptables -C FORWARD -i %s -j ACCEPT 2>/dev/null || "
		"iptables -A FORWARD -i %s -j ACCEPT", cfg->bridge, cfg->bridge);
	run_cmd("iptables -C FORWARD -o %s -j ACCEPT 2>/dev/null || "
		"iptables -A FORWARD -o %s -j ACCEPT", cfg->bridge, cfg->bridge);

	/* Save container ID for cleanup */
	char state_dir[4096];
	snprintf(state_dir, sizeof(state_dir), "/tmp/whale/net/%s", cfg->container_id);
	mkdir(state_dir, 0755);

	WHALE_INFO("network configured: %s @ %s via %s", cfg->container_id, cfg->ip_address, cfg->bridge);
	return 0;
}

int teardown_network(struct whale_config *cfg)
{
	char veth_host[64];
	snprintf(veth_host, sizeof(veth_host), "veth%.10s", cfg->container_id);

	/* Remove veth pair (removing one end removes both) */
	run_cmd("ip link delete %s 2>/dev/null || true", veth_host);

	/* We don't remove the bridge or iptables rules as other containers may use them */

	char state_dir[4096];
	snprintf(state_dir, sizeof(state_dir), "/tmp/whale/net/%s", cfg->container_id);
	rmdir(state_dir);

	WHALE_INFO("network cleaned up");
	return 0;
}
