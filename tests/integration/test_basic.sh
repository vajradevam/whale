#!/bin/bash
# Test: Basic container run
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TOTAL=0
PASSED=0

pass() {
    PASSED=$((PASSED + 1))
    echo "  PASS: $1"
}

fail() {
    echo "  FAIL: $1"
}

TOTAL=$((TOTAL + 1))
echo "TEST: Basic container execution"
ID=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'echo hello from container' 2>/dev/null)
if echo "$ID" | grep -q "hello from container"; then
    pass "container executes command and produces output"
else
    fail "expected 'hello from container', got: $ID"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Container exit code propagation"
EXIT_CODE=0
$WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'exit 42' 2>/dev/null || EXIT_CODE=$?
if [ "$EXIT_CODE" -eq 42 ]; then
    pass "exit code 42 propagated correctly"
else
    fail "expected exit code 42, got $EXIT_CODE"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Container hostname isolation"
HOSTNAME=$($WHALE run -r "$ROOTFS" -u 0 -h testcontainer /bin/sh -c 'hostname' 2>/dev/null)
if [ "$HOSTNAME" = "testcontainer" ]; then
    pass "hostname set correctly inside container"
else
    fail "expected 'testcontainer', got '$HOSTNAME'"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Container UID mapping"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'id -u' 2>/dev/null)
if [ "$RESULT" = "0" ]; then
    pass "UID 0 inside container"
else
    fail "expected UID 0, got '$RESULT'"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Working directory"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 -w /tmp /bin/sh -c 'pwd' 2>/dev/null)
if [ "$RESULT" = "/tmp" ]; then
    pass "working directory set correctly"
else
    fail "expected /tmp, got '$RESULT'"
fi

echo ""
echo "Basic tests: $PASSED/$TOTAL passed"
[ "$PASSED" -eq "$TOTAL" ]
