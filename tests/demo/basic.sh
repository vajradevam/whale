#!/bin/bash
# Demo: Basic container usage
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs

echo "================================================"
echo "  Whale Container Runtime - Basic Demo"
echo "================================================"
echo ""

echo "1. Run a simple command in a container:"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 /bin/sh -c "echo Hello from container; uname -a"'
sudo $WHALE run -r "$ROOTFS" -u 0 /bin/sh -c "echo Hello from container; uname -a" 2>/dev/null
echo ""

echo "2. Check the hostname is isolated:"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 -h mycontainer /bin/sh -c "hostname"'
sudo $WHALE run -r "$ROOTFS" -u 0 -h mycontainer /bin/sh -c "hostname" 2>/dev/null
echo "  Host hostname: $(hostname)"
echo ""

echo "3. Set environment variables:"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 -e FOO=bar -e HELLO=world /bin/sh -c "echo \$FOO \$HELLO"'
sudo $WHALE run -r "$ROOTFS" -u 0 -e FOO=bar -e HELLO=world /bin/sh -c 'echo $FOO $HELLO' 2>/dev/null
echo ""

echo "4. Run as non-root user:"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 1000 /bin/sh -c "id"'
sudo $WHALE run -r "$ROOTFS" -u 1000 /bin/sh -c "id" 2>/dev/null
echo ""

echo "5. Use a working directory:"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 -w /tmp /bin/sh -c "pwd"'
sudo $WHALE run -r "$ROOTFS" -u 0 -w /tmp /bin/sh -c "pwd" 2>/dev/null
echo ""

echo "6. Check process isolation (PID 1 inside):"
echo "----------------------------------------"
echo '$ sudo ./whale run -r '"$ROOTFS"' -u 0 /bin/sh -c "echo My PID is \$\$"'
sudo $WHALE run -r "$ROOTFS" -u 0 /bin/sh -c "echo My PID is \$\$" 2>/dev/null
echo ""

echo "================================================"
echo "  Demo complete!"
echo "================================================"
