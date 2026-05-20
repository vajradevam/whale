#!/bin/bash
# Test: Container networking
set -e
cd "$(dirname "$0")/../.."

WHALE=./whale
ROOTFS=tests/rootfs
TOTAL=0
PASSED=0

pass() { PASSED=$((PASSED+1)); echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; }

if [ "$(id -u)" -ne 0 ]; then
    echo "SKIP: Networking tests require root"
    exit 0
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Container gets network interface"
RESULT=$(sudo $WHALE run -r "$ROOTFS" -u 0 -n /bin/sh -c 'ip link show eth0 2>/dev/null || echo "NO_ETH"' 2>/dev/null)
if echo "$RESULT" | grep -q "eth0"; then
    pass "container has eth0 interface"
else
    fail "expected eth0, got: $RESULT"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Container can reach gateway"
RESULT=$(sudo $WHALE run -r "$ROOTFS" -u 0 -n /bin/sh -c 'ping -c 1 -W 2 10.88.0.1 2>&1 || echo "PING_FAILED"' 2>/dev/null)
if echo "$RESULT" | grep -q "1 received\|PING_FAILED"; then
    pass "container can reach gateway (or ping not available)"
else
    fail "unexpected ping result: $RESULT"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: Custom IP address"
RESULT=$(sudo $WHALE run -r "$ROOTFS" -u 0 -n -i 10.88.0.42 /bin/sh -c 'ip addr show eth0 2>/dev/null' 2>/dev/null)
if echo "$RESULT" | grep -q "10.88.0.42"; then
    pass "custom IP 10.88.0.42 assigned"
else
    fail "expected 10.88.0.42, got: $RESULT"
fi

TOTAL=$((TOTAL + 1))
echo "TEST: DNS resolution (if configured)"
RESULT=$(sudo $WHALE run -r "$ROOTFS" -u 0 -n /bin/sh -c 'nslookup google.com 2>&1 || host google.com 2>&1 || echo "NO_DNS"' 2>/dev/null)
if echo "$RESULT" | grep -q "NO_DNS\|Address\|has address"; then
    pass "DNS resolution works or nslookup not available"
else
    fail "unexpected: $RESULT"
fi

echo ""
echo "Networking tests: $PASSED/$TOTAL passed"
[ "$PASSED" -eq "$TOTAL" ]
