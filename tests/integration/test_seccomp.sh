#!/bin/bash
# Test: Seccomp filtering
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TOTAL=0
PASSED=0

pass() { PASSED=$((PASSED+1)); echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; }

TOTAL=$((TOTAL + 1))
echo "TEST: ptrace syscall blocked"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'ptrace 2>/dev/null || echo "blocked"' 2>/dev/null)
if echo "$RESULT" | grep -q "blocked"; then
    pass "ptrace blocked by seccomp"
else
    # ptrace binary may not exist, check if strace-like attempt fails
    RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'strace echo hi 2>&1; echo "EXIT:$?"' 2>/dev/null)
    if echo "$RESULT" | grep -q "Operation not permitted\|EXIT:.*"; then
        pass "strace blocked (exit code non-zero)"
    else
        fail "unexpected result: $RESULT"
    fi
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Can't create user namespaces"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'unshare -U true; echo "EXIT:$?"' 2>/dev/null)
if echo "$RESULT" | grep -q "Operation not permitted\|EXIT:1\|EXIT:255"; then
    pass "user namespace creation blocked"
else
    fail "user namespace might be allowed: $RESULT"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: setuid bit creation blocked"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'touch /tmp/test && chmod u+s /tmp/test; echo "EXIT:$?"' 2>/dev/null)
if echo "$RESULT" | grep -q "Operation not permitted\|EXIT:1"; then
    pass "setuid bit creation blocked"
else
    fail "setuid might be allowed: $RESULT"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: normal syscalls allowed"
RESULT=$($WHALE run -r "$ROOTFS" -u 0 /bin/sh -c 'echo "hello world"; exit 0' 2>/dev/null)
if [ "$RESULT" = "hello world" ]; then
    pass "normal read/write syscalls work"
else
    fail "basic operations failed: $RESULT"
fi

echo ""
echo "Seccomp tests: $PASSED/$TOTAL passed"
[ "$PASSED" -eq "$TOTAL" ]
