#!/usr/bin/env bash
# tests/verify_parity.sh — Automated native vs emulated cross-arch parity check
# Runs host_test, CLI self-test, examples/*.toml, and shrink across aarch64 and x86_64.
# Darwin (darwin_a64) is contract-checked statically; runtime coverage is Linux x86_64 + aarch64.

set -euo pipefail

BUILD_DIR="${1:-build}"
HOST_ARCH="$(uname -m)"

if [ "$HOST_ARCH" = "aarch64" ] || [ "$HOST_ARCH" = "arm64" ]; then
    RUN_ARM64=""
    RUN_X64="${QEMU_X64:-qemu-x86_64}"
elif [ "$HOST_ARCH" = "x86_64" ]; then
    RUN_ARM64="${QEMU_A64:-qemu-aarch64}"
    RUN_X64=""
else
    echo "FAIL: unsupported host architecture: $HOST_ARCH" >&2
    exit 1
fi

run_bin() {
    local runner="$1"
    shift
    if [ -n "$runner" ]; then
        "$runner" "$@"
    else
        "$@"
    fi
}

echo "[INFO] Host arch: $HOST_ARCH (x86_64 runner='${RUN_X64:-native}', aarch64 runner='${RUN_ARM64:-native}', darwin_a64='static contract check only')"

# 1. host_test parity
if [ -x "$BUILD_DIR/vapor_test_x64" ] && [ -x "$BUILD_DIR/vapor_test_arm64" ]; then
    X64_OUT="$(run_bin "$RUN_X64" "$BUILD_DIR/vapor_test_x64")"
    A64_OUT="$(run_bin "$RUN_ARM64" "$BUILD_DIR/vapor_test_arm64")"
    if [ "$X64_OUT" != "$A64_OUT" ]; then
        echo "FAIL: host_test output mismatch between x86_64 and aarch64" >&2
        diff -u <(printf '%s\n' "$X64_OUT") <(printf '%s\n' "$A64_OUT") || true
        exit 1
    fi
    HASH="$(printf '%s\n' "$A64_OUT" | grep '^TRACE_HASH=' || true)"
    echo "[PASS] host_test cross-arch parity ($HASH)"
fi

# 2. CLI self-test + examples + shrink parity
CLI_X64="$BUILD_DIR/vapor"
CLI_A64="$BUILD_DIR/vapor_arm64"
if [ -x "$BUILD_DIR/vapor_x64" ]; then
    CLI_X64="$BUILD_DIR/vapor_x64"
fi

if [ -x "$CLI_X64" ] && [ -x "$CLI_A64" ]; then
    S1="$(run_bin "$RUN_X64" "$CLI_X64" self-test)"
    S2="$(run_bin "$RUN_ARM64" "$CLI_A64" self-test)"
    test "$S1" = "$S2" || { echo "FAIL: CLI self-test mismatch: '$S1' vs '$S2'" >&2; exit 1; }
    echo "[PASS] CLI self-test parity: $S2"

    for f in examples/sandstorm_recovery.toml examples/crash_recovery.toml examples/toxic_escalation.toml; do
        O1="$(run_bin "$RUN_X64" "$CLI_X64" run "$f")"
        O2="$(run_bin "$RUN_ARM64" "$CLI_A64" run "$f")"
        test "$O1" = "$O2" || { echo "FAIL: CLI run mismatch on $f" >&2; exit 1; }
        echo "[PASS] CLI run parity ($f): $O2"
    done

    K1="$(run_bin "$RUN_X64" "$CLI_X64" shrink examples/sandstorm_recovery.toml --target split-brain --out -)"
    K2="$(run_bin "$RUN_ARM64" "$CLI_A64" shrink examples/sandstorm_recovery.toml --target split-brain --out -)"
    test "$K1" = "$K2" || { echo "FAIL: CLI shrink mismatch" >&2; exit 1; }
    echo "[PASS] CLI shrink parity (examples/sandstorm_recovery.toml)"
fi
