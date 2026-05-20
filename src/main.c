#include "config.h"
#include "container.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	if (argc < 2) {
		print_usage(argv[0]);
		return 1;
	}

	container_init();

	const char *cmd = argv[1];

	if (strcmp(cmd, "run") == 0) {
		struct whale_config cfg;
		if (parse_args(argc - 1, argv + 1, &cfg, argv[0])) {
			return 1;
		}
		return container_run(&cfg);
	} else if (strcmp(cmd, "ps") == 0 || strcmp(cmd, "list") == 0) {
		return list_containers();
	} else if (strcmp(cmd, "kill") == 0) {
		if (argc < 3) {
			WHALE_ERR("usage: %s kill <container_id|name>", argv[0]);
			return 1;
		}
		return kill_container(argv[2]);
	} else if (strcmp(cmd, "rm") == 0 || strcmp(cmd, "remove") == 0) {
		if (argc < 3) {
			WHALE_ERR("usage: %s rm <container_id|name>", argv[0]);
			return 1;
		}
		return remove_container(argv[2]);
	} else if (strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) {
		print_usage(argv[0]);
		return 0;
	} else {
		WHALE_ERR("unknown command: %s", cmd);
		print_usage(argv[0]);
		return 1;
	}
}
