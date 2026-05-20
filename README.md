# Whale

A minimal container runtime written in C. Whale uses Linux primitives (namespaces, cgroups,
seccomp, capabilities, pivot_root, veth pairs) to run isolated processes -- like a minimal Docker.

## Quick start

```sh
# Install dependencies (Debian/Ubuntu)
sudo apt install gcc libcap-dev libseccomp-dev

# Build
make

# Create a busybox root filesystem
bash tests/setup_rootfs.sh tests/rootfs

# Run a command in a container
sudo ./whale run -r tests/rootfs -u 0 /bin/sh -c "echo hello from whale"
```

## Building

| Command | Description |
|---------|-------------|
| `make` | Release build with `-O2 -flto` |
| `make debug` | Debug build with `-O0 -g -fsanitize=address` |
| `make clean` | Remove build artifacts |

## Usage

```
sudo ./whale run [options] <command> [args...]
sudo ./whale ps
sudo ./whale kill <container_id|name>
sudo ./whale rm <container_id|name>
```

### Options

| Short | Long | Description | Default |
|-------|------|-------------|---------|
| `-r` | `--rootfs <path>` | Root filesystem path (required) | |
| `-u` | `--uid <uid>` | User ID inside container | `0` |
| `-g` | `--gid <gid>` | Group ID inside container | same as uid |
| `-h` | `--hostname <name>` | Container hostname | random (tarot-themed) |
| `-w` | `--workdir <dir>` | Working directory inside container | `/` |
| `-e` | `--env <key=val>` | Environment variable (repeatable) | |
| `-b` | `--bind <src:dst>` | Bind mount host path (repeatable) | |
| `-n` | `--network` | Enable container networking | disabled |
| `-i` | `--ip <address>` | Container IP address | `10.88.0.2` |
| `-I` | `--bridge <name>` | Bridge device name | `whale0` |
| `-G` | `--gateway <address>` | Gateway address | `10.88.0.1` |
| `-S` | `--subnet <cidr>` | Subnet CIDR | `10.88.0.0/16` |
| `-d` | `--detach` | Run container in background | |
| `-N` | `--name <name>` | Assign a name to the container | |
| `-m` | `--memory <bytes>` | Memory limit (suffix: k, m, g) | `1g` |
| `-C` | `--cpus <shares>` | CPU shares (relative weight) | `256` |
| `-P` | `--pids <count>` | Max number of processes | `64` |
| `-B` | `--blkio <weight>` | Block I/O weight (10-1000) | `10` |
| | `--cap-drop <list>` | Drop capabilities by name | |
| | `--cap-retain <list>` | Only retain these capabilities | |

### Examples

```sh
# Interactive shell
sudo ./whale run -r tests/rootfs -u 0 /bin/sh

# Custom hostname and working directory
sudo ./whale run -r tests/rootfs -u 0 -h mybox -w /tmp /bin/sh

# Environment variables
sudo ./whale run -r tests/rootfs -u 0 -e DB_HOST=localhost -e DB_PORT=5432 /bin/sh

# Bind mount a host directory
sudo ./whale run -r tests/rootfs -u 0 -b /host/data:/mnt/data /bin/sh

# Multiple bind mounts
sudo ./whale run -r tests/rootfs -u 0 \
  -b /etc/passwd:/etc/passwd \
  -b /etc/hosts:/etc/hosts \
  /bin/sh

# Run as non-root user
sudo ./whale run -r tests/rootfs -u 1000 /bin/sh -c id

# Detached container with name
sudo ./whale run -r tests/rootfs -u 0 -d -N myserver /bin/sh -c "sleep 60"

# Container with networking
sudo ./whale run -r tests/rootfs -u 0 -n /bin/sh

# Custom IP address
sudo ./whale run -r tests/rootfs -u 0 -n -i 10.88.0.42 /bin/sh

# Memory limit
sudo ./whale run -r tests/rootfs -u 0 -m 64m /bin/sh

# CPU shares and PIDs limit
sudo ./whale run -r tests/rootfs -u 0 -C 512 -P 128 /bin/sh

# Retain only specific capabilities
sudo ./whale run -r tests/rootfs -u 0 --cap-retain NET_ADMIN,NET_RAW /bin/sh

# Drop specific capabilities (keep all others)
sudo ./whale run -r tests/rootfs -u 0 --cap-drop SYS_ADMIN,SYS_BOOT /bin/sh

# Lifecycle
sudo ./whale run -r tests/rootfs -u 0 -d -N demo /bin/sh -c "sleep 30"
sudo ./whale ps
sudo ./whale kill demo
sudo ./whale rm demo
```

## Architecture

### Process model

`container_run()` clones a child process with all namespaces via a single `clone()` syscall.
The child calls `pivot_root` into the container's rootfs, mounts `/proc`, `/sys`, `/dev`,
applies seccomp filters, drops capabilities, switches to the target uid/gid, and `execve`s
the user's command. The parent sets up cgroups, user namespace UID/GID mappings, networking,
and waits for the child to exit (or detaches).

```
Parent                        Child (container)
──────                        ──────────────────
clone(flags | SIGCHLD) ───►   sethostname()
  │                            setup_mounts()
  ├── setup_userns() ◄────►   setup_userns()
  ├── add_pid_to_cgroups()     setresuid/setresgid
  ├── setup_network()          chdir(workdir)
  ├── save_state()             drop_capabilities()
  ├── waitpid() ═══════►       apply_seccomp()
  │                            execve(command)
  └── teardown_cgroups()
      teardown_network()
```

### Namespaces

Created via `clone_flags()` and `unshare(CLONE_NEWUSER)`:

| Namespace | Flag | Purpose |
|-----------|------|---------|
| Mount | `CLONE_NEWNS` | Isolated filesystem hierarchy |
| PID | `CLONE_NEWPID` | Process has PID 1 inside |
| UTS | `CLONE_NEWUTS` | Isolated hostname/domainname |
| IPC | `CLONE_NEWIPC` | Isolated IPC resources |
| Network | `CLONE_NEWNET` | Isolated network stack (lo only) |
| Cgroup | `CLONE_NEWCGROUP` | Isolated cgroup view |
| User | `CLONE_NEWUSER` (via unshare) | UID/GID mapping, unprivileged operation |

### Mounts

`setup_mounts()` performs:

1. **MS_PRIVATE** on `/` to prevent mount propagation to host
2. **Bind mount** rootfs to a temp directory
3. **pivot_root** -- atomically swaps `/` with the rootfs
4. **Unmounts** the old root (detached)
5. Mounts standard filesystems inside the new root:
   - `proc` at `/proc`
   - `sysfs` at `/sys`
   - `devtmpfs` (or fallback tmpfs with device nodes) at `/dev`
   - `devpts` at `/dev/pts`
   - `tmpfs` at `/tmp`
6. Applies user-specified bind mounts

### Cgroups

Whale uses cgroup v1 controllers placed at `/sys/fs/cgroup/<controller>/<container_id>/`:

| Controller | Files | Purpose |
|------------|-------|---------|
| `memory` | `memory.limit_in_bytes`, `memory.kmem.limit_in_bytes` | Memory limit |
| `cpu` | `cpu.shares` | CPU time proportion |
| `pids` | `pids.max` | Maximum number of processes |
| `blkio` | `blkio.weight` | Block I/O priority |

The child PID is written to each controller's `tasks` file after `clone()` to place it
in the correct cgroup. On teardown, the cgroup directories are removed.

### Capabilities

By default, all capabilities are retained. `--cap-retain A,B` restricts to only the
specified capabilities. `--cap-drop A,B` removes specific capabilities from the default
set. Both flags can be combined: `--cap-retain A,B --cap-drop B` keeps only A.

Dropping works on three capability sets:
- **Bounding set** (`PR_CAPBSET_DROP`) -- permanent for the process and descendants
- **Inheritable** -- capabilities preserved across execve
- **Effective & Permitted** -- currently available capabilities

### Seccomp

The seccomp filter uses a default-allow policy with explicit denial of dangerous syscalls:

| Blocked syscall | Risk |
|-----------------|------|
| `ptrace` | Process inspection and injection |
| `bpf` | Kernel code execution |
| `userfaultfd` | Kernel exploit primitive |
| `keyctl`, `add_key`, `request_key` | Keyring operations (not namespaced) |
| `ioctl` with `TIOCSTI` | Terminal injection |
| `chmod`, `fchmod`, `fchmodat` with `S_ISUID`/`S_ISGID` | Setuid bit creation |
| `unshare`, `clone`, `clone3` with `CLONE_NEWUSER` | Nested user namespaces |
| `mbind`, `migrate_pages`, `move_pages`, `set_mempolicy` | NUMA manipulation |
| `perf_event_open` | Information leak |

Also sets `no_new_privs` to prevent privilege escalation via setuid binaries.

### Networking

When `-n` is passed:

1. Creates a bridge (`whale0` by default)
2. Creates a veth pair, attaching one end to the bridge
3. Moves the other end into the container's network namespace as `eth0`
4. Configures IP and default route inside the container via `nsenter`
5. Sets up iptables MASQUERADE for outbound traffic
6. Adds FORWARD rules for the bridge

On teardown, the veth pair is removed. The bridge and iptables rules persist for
other containers.

## Project structure

```
Makefile             Build
README.md
whale                Compiled binary

src/
  main.c             CLI: run, ps, kill, rm
  config.c/h         Argument parsing, config defaults
  container.c/h      Container lifecycle (clone, wait, state)
  namespace.c/h      Namespace flags, user namespace setup
  mount.c/h          pivot_root, bind mounts, filesystem setup
  cgroup.c/h         cgroup v1 resource limits
  capability.c/h     Capability bounding/dropping via libcap
  seccomp.c/h        Seccomp syscall filtering via libseccomp
  network.c/h        veth, bridge, iptables NAT
  util.c/h           Hostname/ID generation, safe I/O

tests/
  Makefile           Test build with auto-dependency tracking
  test_runner.c      Unit test framework
  test_config.c      Config parsing tests
  test_util.c        Utility function tests
  run.sh             Integration test runner
  setup_rootfs.sh    Busybox rootfs creation
  integration/       Integration test scripts:
    test_basic.sh      Basic execution, exit codes, hostname, UID
    test_isolation.sh  PID, mount, UTS, network namespace isolation
    test_lifecycle.sh  ps, kill (by ID and name), rm
    test_mounts.sh     Bind mounts, /proc visibility
    test_networking.sh veth, gateway, custom IP
    test_seccomp.sh    ptrace, user ns, setuid blocking
  demo/              Demo scripts:
    basic.sh           Interactive walkthrough
    features.sh        Bind mounts, resource limits, capabilities
```

## Tests

```sh
# Unit tests (no root required)
make -C tests check

# Full test suite (requires root + rootfs)
sudo bash tests/setup_rootfs.sh tests/rootfs    # first time only
sudo ./tests/run.sh --all

# Specific test suites
sudo ./tests/run.sh --integration
sudo ./tests/run.sh --demo
```

## Dependencies

- `gcc` (C11 / GNU11)
- `libcap-dev` -- capability manipulation
- `libseccomp-dev` -- seccomp filter generation
- `busybox-static` (optional, for test rootfs)
- Root privileges for container execution

## How it differs from Docker

Whale is a teaching/experimental runtime, not production-grade. Key differences:

- No image format -- uses raw rootfs directories
- No registry pull or layer management
- No daemon -- runs in the foreground
- No port mapping (`-p` flag)
- No `exec` or `attach` commands
- cgroup v1 only
- No `docker commit`, `docker build`, `docker compose`
- No TLS, auth, or API
- No init process / zombie reaping inside the container
- No `--restart` policies
- No `--read-only`, `--sysctl`, `--memory-swap`
