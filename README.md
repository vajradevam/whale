# Whale — A Minimal Container Runtime

Whale is a lightweight container runtime written in C. It implements core container primitives
(namespaces, cgroups, seccomp, capabilities, networking) to run isolated processes — like a minimal Docker.

## Building

```
make
```

For a debug build with address sanitizer:
```
make debug
```

Dependencies: `gcc`, `libcap-dev`, `libseccomp-dev`.

## Setup

Create a busybox-based root filesystem for testing:

```
bash tests/setup_rootfs.sh tests/rootfs
```

## Usage

```
sudo ./whale run -r <rootfs> -u 0 <command> [args...]
```

### Options

| Flag | Description |
|------|-------------|
| `-r, --rootfs <path>` | Root filesystem path (required) |
| `-u, --uid <uid>` | User ID inside container (default: 0) |
| `-g, --gid <gid>` | Group ID inside container |
| `-h, --hostname <name>` | Container hostname |
| `-w, --workdir <dir>` | Working directory inside container |
| `-e, --env <key=val>` | Set environment variable (repeatable) |
| `-b, --bind <src:dst>` | Bind mount a path (repeatable) |
| `-n, --network` | Enable container networking |
| `-i, --ip <address>` | Container IP address (default: 10.88.0.2) |
| `-I, --bridge <name>` | Bridge device name (default: whale0) |
| `-G, --gateway <address>` | Gateway address (default: 10.88.0.1) |
| `-S, --subnet <cidr>` | Subnet CIDR (default: 10.88.0.0/16) |
| `-d, --detach` | Run container in background |
| `-N, --name <name>` | Assign a name to the container |
| `-m, --memory <bytes>` | Memory limit (suffix: k, m, g; default: 1g) |
| `-C, --cpus <shares>` | CPU shares (default: 256) |
| `-P, --pids <count>` | Max PIDs (default: 64) |
| `-B, --blkio <weight>` | Block I/O weight (default: 10) |
| `--cap-drop <list>` | Drop capabilities (comma-separated names) |
| `--cap-retain <list>` | Retain capabilities (comma-separated names) |

### Examples

```sh
# Run a command
sudo ./whale run -r tests/rootfs -u 0 /bin/sh -c "echo hello"

# Interactive shell
sudo ./whale run -r tests/rootfs -u 0 /bin/sh

# With custom hostname, workdir, and env
sudo ./whale run -r tests/rootfs -u 0 -h mybox -w /tmp -e FOO=bar /bin/sh

# Bind mount host directories
sudo ./whale run -r tests/rootfs -u 0 -b /etc/passwd:/etc/passwd /bin/sh

# Detached container
sudo ./whale run -r tests/rootfs -u 0 -d -N myserver /bin/sh -c "sleep 60"

# With networking
sudo ./whale run -r tests/rootfs -u 0 -n /bin/sh

# Resource limits
sudo ./whale run -r tests/rootfs -u 0 -m 64m -C 128 -P 16 /bin/sh

# Capability dropping
sudo ./whale run -r tests/rootfs -u 0 --cap-retain NET_ADMIN,NET_RAW /bin/sh
```

### Other commands

```
sudo ./whale ps               List running containers
sudo ./whale kill <id|name>   Kill a running container
sudo ./whale rm <id|name>     Remove a stopped container
```

## How it works

Whale uses Linux primitives to create and isolate containers:

- **Namespaces** — UTS, PID, mount, IPC, network, cgroup, and user namespaces via `clone()`
- **pivot_root** — Switches the container's root filesystem
- **cgroups v1** — Memory, CPU shares, PIDs max, and block I/O weight limits
- **Capabilities** — Drops all capabilities except those explicitly retained (bounding + inheritable + effective + permitted sets via `libcap`)
- **Seccomp** — Blocks dangerous syscalls: ptrace, bpf, userfaultfd, keyring operations, TIOCSTI, setuid bit creation, nested user namespaces, NUMA syscalls, perf_event_open
- **Networking** — veth pair + bridge + iptables NAT for container connectivity

## Tests

```
make -C tests check                 # unit tests (no root required)
sudo ./tests/run.sh --integration   # integration tests (requires root + rootfs)
sudo ./tests/run.sh --all           # full suite
```

## Project structure

```
src/
  main.c          CLI entry point
  container.c/h   Container lifecycle
  config.c/h      Configuration parsing
  namespace.c/h   Namespace creation
  mount.c/h       Filesystem mounting
  cgroup.c/h      Resource limits
  capability.c/h  Capability dropping
  seccomp.c/h     Syscall filtering
  network.c/h     Container networking
  util.c/h        Utilities
tests/
  test_runner.c   Unit test framework
  test_config.c   Config parsing tests
  test_util.c     Utility function tests
  integration/    Integration test scripts
  demo/           Demo scripts
  setup_rootfs.sh Rootfs creation script
```
