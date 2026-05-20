#!/bin/bash
# Demo: Advanced features
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TMPDIR=$(mktemp -d /tmp/whale-demo-XXXXXX)

cleanup() { rm -rf "$TMPDIR"; }
trap cleanup EXIT

echo "================================================"
echo "  Whale Container Runtime - Features Demo"
echo "================================================"
echo ""

echo "1. BIND MOUNTS"
echo "----------------------------------------"
echo "Creating test file on host..."
echo "Hello from the host filesystem!" > "$TMPDIR/host-file.txt"
echo ""
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 -b '"$TMPDIR:/mnt/host" /bin/sh -c "cat /mnt/host/host-file.txt"'
sudo $WHALE run -r "$ROOTFS" -u 0 -b "$TMPDIR:/mnt/host" /bin/sh -c "cat /mnt/host/host-file.txt" 2>/dev/null
echo ""

echo "2. MULTIPLE BIND MOUNTS"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 \'
echo '    -b /etc/passwd:/etc/passwd -b /etc/hosts:/etc/hosts \'
echo '    /bin/sh -c "wc -l /etc/passwd; wc -l /etc/hosts"'
sudo $WHALE run -r "$ROOTFS" -u 0 \
    -b /etc/passwd:/etc/passwd -b /etc/hosts:/etc/hosts \
    /bin/sh -c "wc -l /etc/passwd; wc -l /etc/hosts" 2>/dev/null
echo ""

echo "3. RESOURCE LIMITS"
echo "----------------------------------------"
echo "Memory limit (-m 64m), CPU shares (-C 128), PIDs limit (-P 16):"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 -m 64m -C 128 -P 16 \'
echo '    /bin/sh -c "echo Memory limited to 64m; echo PIDs limited to 16"'
sudo $WHALE run -r "$ROOTFS" -u 0 -m 64m -C 128 -P 16 \
    /bin/sh -c "echo Memory limited to 64m; echo PIDs limited to 16" 2>/dev/null
echo ""

echo "4. CAPABILITY DROPPING"
echo "----------------------------------------"
echo "Drop all capabilities except NET_ADMIN and NET_RAW:"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 \'
echo '    --cap-retain NET_ADMIN,NET_RAW \'
echo '    /bin/sh -c "cat /proc/self/status | grep Cap"'
sudo $WHALE run -r "$ROOTFS" -u 0 \
    --cap-retain NET_ADMIN,NET_RAW \
    /bin/sh -c "cat /proc/self/status | grep Cap" 2>/dev/null
echo ""

echo "5. ENVIRONMENT VARIABLES"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 \'
echo '    -e DATABASE_URL=postgres://localhost:5432/mydb \'
echo '    -e REDIS_URL=redis://localhost:6379 \'
echo '    /bin/sh -c "env | grep _URL"'
sudo $WHALE run -r "$ROOTFS" -u 0 \
    -e DATABASE_URL=postgres://localhost:5432/mydb \
    -e REDIS_URL=redis://localhost:6379 \
    /bin/sh -c "env | grep _URL" 2>/dev/null
echo ""

echo "6. CUSTOM HOSTNAME"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 -h demo-container \'
echo '    /bin/sh -c "hostname && cat /etc/hostname 2>/dev/null"'
sudo $WHALE run -r "$ROOTFS" -u 0 -h demo-container \
    /bin/sh -c "hostname" 2>/dev/null
echo ""

echo "7. CONTAINER LIFECYCLE (detach, ps, kill, rm)"
echo "----------------------------------------"
echo "Starting detached container..."
CID=$(sudo $WHALE run -r "$ROOTFS" -u 0 -d -N demo-lifecycle /bin/sh -c 'sleep 60' 2>&1 | \
    grep -oP 'container \K[0-9a-f]+(?= running)' || echo "unknown")
echo "Container ID: $CID"
echo ""
echo "Listing containers..."
sudo $WHALE ps 2>&1 | head -5
echo ""
echo "Killing container..."
sudo $WHALE kill demo-lifecycle 2>/dev/null && echo "Killed successfully"
sleep 1
echo "Removing container..."
sudo $WHALE rm demo-lifecycle 2>/dev/null && echo "Removed successfully"
echo ""

echo "================================================"
echo "  Features demo complete!"
echo "================================================"
