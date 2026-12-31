#!/usr/bin/env bash
# tests/verify_m5_parity.sh — M5 Cross-Arch Exit Gate Verification
# Verifies gengar check, explore, explain, replay (buggy fails / fixed passes),
# persist/resume equivalence, and multi-worker equivalence across aapcs64 & x86_64.
set -euo pipefail

ARM_BIN="${1:-build/gengar_arm64}"
X64_BIN="${2:-build/gengar_x64}"
TMP_DIR="$(mktemp -d /tmp/gengar_m5_gate.XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "=== M5 Exit Gate: check (valid + invalid) ==="
CHK_ARM="$("$ARM_BIN" check examples/gengar_v2_demo.toml --json)"
CHK_X64="$(qemu-x86_64 "$X64_BIN" check examples/gengar_v2_demo.toml --json)"
echo "ARM check: $CHK_ARM"
[ "$CHK_ARM" = "$CHK_X64" ] || { echo "FAIL: check cross-arch mismatch"; exit 1; }

echo "invalid = [[[" > "$TMP_DIR/bad.toml"
if "$ARM_BIN" check "$TMP_DIR/bad.toml" --json >/dev/null 2>&1; then
    echo "FAIL: invalid TOML should fail check"; exit 1
fi

echo "=== M5 Exit Gate: explore buggy -> emit .ggr/.toml -> explain -> replay ==="
set +e
EXP_ARM="$("$ARM_BIN" explore --model buggy --strategy enum --seed 42 --budget 64 --out-ggr "$TMP_DIR/fail_arm.ggr" --out-toml "$TMP_DIR/fail_arm.toml" --json)"
RC_ARM=$?
EXP_X64="$(qemu-x86_64 "$X64_BIN" explore --model buggy --strategy enum --seed 42 --budget 64 --out-ggr "$TMP_DIR/fail_x64.ggr" --out-toml "$TMP_DIR/fail_x64.toml" --json)"
RC_X64=$?
set -e
echo "ARM explore buggy (rc=$RC_ARM): $EXP_ARM"
[ "$RC_ARM" -eq 1 ] && [ "$RC_X64" -eq 1 ] || { echo "FAIL: expected exit 1 on buggy model"; exit 1; }
[ "$EXP_ARM" = "$EXP_X64" ] || { echo "FAIL: explore cross-arch JSON mismatch"; exit 1; }
cmp -s "$TMP_DIR/fail_arm.ggr" "$TMP_DIR/fail_x64.ggr" || { echo "FAIL: .ggr artifact not byte-identical across arches"; exit 1; }
cmp -s "$TMP_DIR/fail_arm.toml" "$TMP_DIR/fail_x64.toml" || { echo "FAIL: .toml reproducer not byte-identical across arches"; exit 1; }

EXPL_ARM="$("$ARM_BIN" explain "$TMP_DIR/fail_arm.ggr" --json)"
EXPL_X64="$(qemu-x86_64 "$X64_BIN" explain "$TMP_DIR/fail_arm.ggr" --json)"
[ "$EXPL_ARM" = "$EXPL_X64" ] || { echo "FAIL: explain cross-arch mismatch"; exit 1; }

set +e
REP_BUG_ARM="$("$ARM_BIN" replay "$TMP_DIR/fail_arm.ggr" --model buggy --json)"
RC_BUG=$?
set -e
[ "$RC_BUG" -eq 1 ] || { echo "FAIL: replay buggy should fail (rc=$RC_BUG)"; exit 1; }

REP_FIX_ARM="$("$ARM_BIN" replay "$TMP_DIR/fail_arm.ggr" --model fixed --json)"
REP_FIX_X64="$(qemu-x86_64 "$X64_BIN" replay "$TMP_DIR/fail_arm.ggr" --model fixed --json)"
echo "Fixed replay: $REP_FIX_ARM"
[ "$REP_FIX_ARM" = "$REP_FIX_X64" ] || { echo "FAIL: fixed replay cross-arch mismatch"; exit 1; }

EXP_FIX_ARM="$("$ARM_BIN" explore --model fixed --strategy enum --seed 42 --budget 64 --json)"
EXP_FIX_X64="$(qemu-x86_64 "$X64_BIN" explore --model fixed --strategy enum --seed 42 --budget 64 --json)"
echo "Fixed explore: $EXP_FIX_ARM"
[ "$EXP_FIX_ARM" = "$EXP_FIX_X64" ] || { echo "FAIL: fixed explore cross-arch mismatch"; exit 1; }

echo "=== M5 Exit Gate: Persist & Resume Exact Equivalence ==="
set +e
"$ARM_BIN" explore --model buggy --strategy enum --seed 42 --budget 20 --state "$TMP_DIR/run.gexp" --json >/dev/null
EXP_RES="$("$ARM_BIN" explore --model buggy --strategy enum --seed 42 --budget 64 --state "$TMP_DIR/run.gexp" --json)"
set -e
echo "Resumed explore: $EXP_RES"
[ "$EXP_RES" = "$EXP_ARM" ] || { echo "FAIL: resumed explore != uninterrupted explore"; exit 1; }

echo "=== M5 Exit Gate: Multi-Worker (1 vs 4) Equivalence ==="
set +e
SW1="$("$ARM_BIN" explore --model buggy --strategy sweep --seed 100 --budget 32 --workers 1 --json)"
SW4="$("$ARM_BIN" explore --model buggy --strategy sweep --seed 100 --budget 32 --workers 4 --json)"
set -e
echo "Sweep 1w: $SW1"
echo "Sweep 4w: $SW4"
# Normalize workers field for exact comparison of executions/failures/corpus/cov_digest
SW1_N="$(echo "$SW1" | sed 's/"workers":1/"workers":N/')"
SW4_N="$(echo "$SW4" | sed 's/"workers":4/"workers":N/')"
[ "$SW1_N" = "$SW4_N" ] || { echo "FAIL: 1-worker vs 4-worker sweep mismatch"; exit 1; }

echo "=== M5 CROSS-ARCH EXIT GATE PASS ==="
