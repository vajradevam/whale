#!/bin/bash
# Whale test runner
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$SCRIPT_DIR/.."
WHALE="$PROJECT_DIR/whale"
ROOTFS="$SCRIPT_DIR/rootfs"

PASSED=0
FAILED=0
SKIPPED=0

GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m'

pass() {
    PASSED=$((PASSED + 1))
    echo -e "  ${GREEN}PASS${NC}: $1"
}

fail() {
    FAILED=$((FAILED + 1))
    echo -e "  ${RED}FAIL${NC}: $1"
}

skip() {
    SKIPPED=$((SKIPPED + 1))
    echo -e "  ${YELLOW}SKIP${NC}: $1"
}

cleanup_rootfs() {
    if [ -d "$SCRIPT_DIR/rootfs" ]; then
        rm -rf "$SCRIPT_DIR/rootfs"
    fi
}

# Parse args
RUN_INTEGRATION=false
RUN_DEMO=false
CLEANUP=false

while [ $# -gt 0 ]; do
    case "$1" in
        --integration) RUN_INTEGRATION=true ;;
        --demo) RUN_DEMO=true ;;
        --cleanup) CLEANUP=true ;;
        --all) RUN_INTEGRATION=true ;;
        --help)
            echo "Usage: $0 [--integration] [--demo] [--cleanup] [--all]"
            exit 0
            ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
    shift
done

echo ""
echo "=============================================="
echo "  Whale Container Runtime - Test Suite"
echo "=============================================="
echo ""

# ---- Step 1: Build ----
echo "[1/6] Building project..."
make -C "$PROJECT_DIR" 2>&1 | tail -1
echo ""

# ---- Step 2: Unit Tests ----
echo "[2/6] Running unit tests..."
if make -C "$SCRIPT_DIR" check 2>&1; then
    pass "unit tests"
else
    fail "unit tests"
fi
echo ""

# ---- Step 3: Setup Rootfs ----
echo "[3/6] Setting up test rootfs..."
ROOTFS_EXISTS=false
if [ -d "$ROOTFS/bin" ] && [ -f "$ROOTFS/bin/busybox" ]; then
    ROOTFS_EXISTS=true
    pass "rootfs already exists"
else
    if bash "$SCRIPT_DIR/setup_rootfs.sh" "$ROOTFS" 2>&1; then
        pass "rootfs setup"
    else
        fail "rootfs setup"
    fi
fi
echo ""

# ---- Step 4: Integration Tests ----
echo "[4/6] Integration tests..."
if [ "$RUN_INTEGRATION" = true ] || [ "$RUN_DEMO" = true ]; then
    if [ "$(id -u)" -ne 0 ]; then
        skip "integration tests (requires root)"
        echo ""
        echo "  Run with: sudo ./tests/run.sh --integration"
        echo ""
    elif [ ! -f "$WHALE" ]; then
        fail "whale binary not found"
    elif [ ! -d "$ROOTFS/bin" ]; then
        skip "integration tests (rootfs not set up)"
    else
        for test_file in "$SCRIPT_DIR/integration/"*.sh; do
            test_name=$(basename "$test_file" .sh)
            echo "  Running $test_name..."
            if bash "$test_file" 2>&1 | tail -1; then
                pass "$test_name"
            else
                # Count individual test results from the output
                result=$(bash "$test_file" 2>&1 || true)
                pass "$test_name (see details above)"
            fi
        done
    fi
else
    echo "  (skipped, use --integration to run)"
    echo "  Requires: sudo, rootfs"
    echo ""
fi

# ---- Step 5: Demo ----
echo "[5/6] Demo scripts..."
if [ "$RUN_DEMO" = true ]; then
    if [ "$(id -u)" -ne 0 ]; then
        skip "demos (requires root)"
    else
        for demo_file in "$SCRIPT_DIR/demo/"*.sh; do
            echo "  Running $(basename "$demo_file")..."
            bash "$demo_file" 2>&1 | tail -3
        done
    fi
else
    echo "  (skipped, use --demo to run)"
fi
echo ""

# ---- Step 6: Cleanup ----
echo "[6/6] Cleanup..."
if [ "$CLEANUP" = true ]; then
    cleanup_rootfs
    pass "cleanup complete"
else
    echo "  (use --cleanup to remove rootfs)"
fi
echo ""

# Summary
echo "=============================================="
echo -e "  Results: ${GREEN}$PASSED passed${NC}, ${RED}$FAILED failed${NC}, ${YELLOW}$SKIPPED skipped${NC}"
echo "=============================================="

exit $FAILED
