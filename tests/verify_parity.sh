#!/usr/bin/env bash
# tests/verify_parity.sh — Automated native vs emulated cross-arch parity & M0 golden check
# Usage: tests/verify_parity.sh <build_dir> [--host | --cli | --all]
# Darwin (darwin_a64) is contract-checked statically; runtime coverage is Linux x86_64 + aarch64.

set -euo pipefail

BUILD_DIR="${1:-build}"
MODE="${2:---all}"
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

CHECKS_RUN=0

if [ "$MODE" = "--host" ] || [ "$MODE" = "--all" ]; then
    if [ ! -x "$BUILD_DIR/vapor_test_x64" ] || [ ! -x "$BUILD_DIR/vapor_test_arm64" ]; then
        echo "FAIL: missing $BUILD_DIR/vapor_test_x64 or $BUILD_DIR/vapor_test_arm64" >&2
        exit 1
    fi
    X64_OUT="$(run_bin "$RUN_X64" "$BUILD_DIR/vapor_test_x64")"
    A64_OUT="$(run_bin "$RUN_ARM64" "$BUILD_DIR/vapor_test_arm64")"
    if [ "$X64_OUT" != "$A64_OUT" ]; then
        echo "FAIL: host_test output mismatch between x86_64 and aarch64" >&2
        diff -u <(printf '%s\n' "$X64_OUT") <(printf '%s\n' "$A64_OUT") || true
        exit 1
    fi
    HASH="$(printf '%s\n' "$A64_OUT" | grep '^TRACE_HASH=' || true)"
    if [ "$HASH" != "TRACE_HASH=0xAFBFCD2E300DC1F3" ]; then
        echo "FAIL: host_test TRACE_HASH regression: got '$HASH', expected 'TRACE_HASH=0xAFBFCD2E300DC1F3'" >&2
        exit 1
    fi
    echo "[PASS] host_test cross-arch & M0 golden parity ($HASH)"
    CHECKS_RUN=$((CHECKS_RUN + 1))
fi

if [ "$MODE" = "--cli" ] || [ "$MODE" = "--all" ]; then
    CLI_X64="$BUILD_DIR/vapor_x64"
    CLI_A64="$BUILD_DIR/vapor_arm64"
    if [ ! -x "$CLI_X64" ] || [ ! -x "$CLI_A64" ]; then
        echo "FAIL: missing $CLI_X64 or $CLI_A64" >&2
        exit 1
    fi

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

    M1="$(run_bin "$RUN_X64" "$CLI_X64" migrate examples/sandstorm_recovery.toml --descriptive)"
    M2="$(run_bin "$RUN_ARM64" "$CLI_A64" migrate examples/sandstorm_recovery.toml --descriptive)"
    test "$M1" = "$M2" || { echo "FAIL: CLI migration mismatch" >&2; exit 1; }
    echo "[PASS] CLI migration parity"

    # Verify against frozen M0 CLI golden JSON when present
    if [ -f "tests/baseline/m0_cli_golden.json" ] && command -v python3 >/dev/null 2>&1; then
        python3 - "$CLI_A64" "$RUN_ARM64" << 'PY'
import json, subprocess, sys
cli, runner = sys.argv[1], sys.argv[2]
def run(*args):
    cmd = ([runner] if runner else []) + [cli, *args]
    return subprocess.check_output(cmd, text=True).strip()
g = json.load(open("tests/baseline/m0_cli_golden.json"))
assert run("self-test") == g["cli_self_test"], "CLI self-test golden mismatch"
for path, expected in g["examples"].items():
    got = run("run", path)
    assert got == expected, f"CLI example golden mismatch on {path}: {got!r} != {expected!r}"
got_shrink = run("shrink", "examples/sandstorm_recovery.toml", "--target", "split-brain", "--out", "-")
assert got_shrink == g["cli_shrink_sandstorm"], "CLI shrink golden mismatch"
print("[PASS] CLI outputs match frozen M0 golden baseline")
PY
    fi
    CHECKS_RUN=$((CHECKS_RUN + 1))
fi

if [ "$CHECKS_RUN" -eq 0 ]; then
    echo "FAIL: no parity checks executed (mode=$MODE)" >&2
    exit 1
fi
