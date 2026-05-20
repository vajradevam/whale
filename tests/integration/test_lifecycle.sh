#!/bin/bash
# Test: Container lifecycle (ps, kill, rm)
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TOTAL=0
PASSED=0
CONTAINER_ID=""

pass() { PASSED=$((PASSED+1)); echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; }

cleanup() {
    if [ -n "$CONTAINER_ID" ]; then
        $WHALE kill "$CONTAINER_ID" 2>/dev/null || true
        $WHALE rm "$CONTAINER_ID" 2>/dev/null || true
    fi
}
trap cleanup EXIT

TOTAL=$((TOTAL + 1))
echo "TEST: Run container in background"
OUTPUT=$($WHALE run -r "$ROOTFS" -u 0 -d \
    -N "test-lifecycle" \
    /bin/sh -c 'sleep 30' 2>&1)
# Extract container ID from output
CONTAINER_ID=$(echo "$OUTPUT" | grep -oP 'container \K[0-9a-f]+(?= running)' || true)
if [ -n "$CONTAINER_ID" ]; then
    pass "container started in background (ID: ${CONTAINER_ID:0:12})"
else
    CONTAINER_ID="test"
    fail "could not extract container ID from: $OUTPUT"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: List running containers"
OUTPUT=$($WHALE ps 2>&1)
if echo "$OUTPUT" | grep -q "$CONTAINER_ID"; then
    pass "container listed in ps output"
else
    fail "container not found in ps output"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Kill running container"
if $WHALE kill "${CONTAINER_ID:0:8}" 2>/dev/null; then
    pass "container killed successfully"
    sleep 1
else
    fail "kill command failed"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Remove killed container"
if $WHALE rm "${CONTAINER_ID:0:8}" 2>/dev/null; then
    pass "container removed successfully"
else
    fail "rm command failed"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Kill by name"
ID_BY_NAME=$($WHALE run -r "$ROOTFS" -u 0 -d -N "test-kill-name" /bin/sh -c 'sleep 30' 2>&1 | \
    grep -oP 'container \K[0-9a-f]+(?= running)' || true)
if [ -n "$ID_BY_NAME" ]; then
    if $WHALE kill "test-kill-name" 2>/dev/null; then
        pass "killed by name"
        sleep 1
        $WHALE rm "test-kill-name" 2>/dev/null || true
    else
        fail "kill by name failed"
    fi
else
    fail "could not start container for name test"
fi

echo ""
echo "Lifecycle tests: $PASSED/$TOTAL passed"
[ "$PASSED" -eq "$TOTAL" ]
