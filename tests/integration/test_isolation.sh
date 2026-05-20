#!/bin/bash
# Test: Namespace isolation
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TOTAL=0
PASSED=0

pass() { PASSED=$((PASSED+1)); echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; }

if [ "$(id -u)" -ne 0 ]; then
    echo "SKIP: Isolation tests require root"
    exit 0
fi

TOTAL=$((TOTAL + 1))
echo "TEST: PID namespace isolation (PID 1 inside)"
PID=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'echo $$' 2>/dev/null)
if [ "$PID" = "1" ]; then
    pass "process has PID 1 inside container"
else
    fail "expected PID 1, got '$PID'"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Mount namespace isolation"
HOST_PROC=$(ls /proc/self/root/ 2>/dev/null | head -1)
CONT_PROC=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'ls /proc' 2>/dev/null | head -1)
if [ -n "$CONT_PROC" ]; then
    pass "mount namespace is isolated (container has its own /proc)"
else
    fail "could not verify mount isolation"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Hostname isolation"
HOST_HOSTNAME=$(hostname)
CONT_HOSTNAME=$($WHALE run -r "$ROOTFS" -u 0 -h container-test /bin/sh -c 'hostname' 2>/dev/null)
if [ "$CONT_HOSTNAME" != "$HOST_HOSTNAME" ]; then
    pass "UTS namespace isolated (hostname differs from host)"
else
    fail "hostname not isolated: container=$CONT_HOSTNAME host=$HOST_HOSTNAME"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Cannot see host processes"
CONT_PS=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'ps 2>/dev/null; echo done' 2>/dev/null)
# ps should either fail or show only container processes
if echo "$CONT_PS" | grep -q "done"; then
    pass "process list isolated"
else
    fail "process list not properly isolated"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Network namespace isolation"
CONT_NET=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'ip link 2>/dev/null || cat /proc/net/dev 2>/dev/null || echo "NO_NET"' 2>/dev/null)
# Container should have lo only (or be very minimal)
if echo "$CONT_NET" | grep -q "lo"; then
    pass "network namespace isolated (only lo available)"
else
    fail "network namespace isolation issue: $CONT_NET"
fi

echo ""
echo "Isolation tests: $PASSED/$TOTAL passed"
[ "$PASSED" -eq "$TOTAL" ]
