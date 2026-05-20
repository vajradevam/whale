#!/bin/bash
# Test: Bind mounts inside container
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TOTAL=0
PASSED=0
TEST_DIR=$(mktemp -d /tmp/whale-test-XXXXXX)

pass() { PASSED=$((PASSED+1)); echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; }

cleanup() { rm -rf "$TEST_DIR"; }
trap cleanup EXIT

TOTAL=$((TOTAL + 1))
echo "TEST: Bind mount a host directory"
echo "test-data" > "$TEST_DIR/testfile.txt"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 \
    -b "$TEST_DIR:/mnt/data" \
    /bin/sh -c 'cat /mnt/data/testfile.txt' 2>/dev/null)
if [ "$RESULT" = "test-data" ]; then
    pass "bind mount accessible inside container"
else
    fail "expected 'test-data', got '$RESULT'"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Bind mount /etc/passwd"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 \
    -b "/etc/passwd:/etc/passwd" \
    /bin/sh -c 'head -1 /etc/passwd' 2>/dev/null)
if echo "$RESULT" | grep -q "root:"; then
    pass "host /etc/passwd visible inside container"
else
    fail "expected root entry, got '$RESULT'"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: /proc is mounted inside container"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'cat /proc/self/status | head -1' 2>/dev/null)
if echo "$RESULT" | grep -q "Name:"; then
    pass "/proc mounted correctly"
else
    fail "/proc not mounted: '$RESULT'"
fi

echo ""
echo "Mount tests: $PASSED/$TOTAL passed"
[ "$PASSED" -eq "$TOTAL" ]
