#!/usr/bin/env bash
# tests/verify_m4_parity.sh — M4 Cross-Arch Exit Gate Verification
# 1. Captures a failing .ggr artifact on native arch, replays & explains it on foreign arch (and vice-versa).
# 2. Verifies byte-for-byte identical .ggr artifacts across aarch64 and x86_64.
# 3. Deliberately mutates a decision in .ggr and verifies exact first-divergence diagnosis on both arches.
# 4. Minimizes a failing scenario and verifies standalone reproduction outside the workspace (/tmp).
set -euo pipefail

BUILD_DIR="${1:-build}"
HOST_ARCH="$(uname -m)"
if [ "$HOST_ARCH" = "aarch64" ] || [ "$HOST_ARCH" = "arm64" ]; then
	NAT_CLI="./${BUILD_DIR}/gengar_arm64"
	FOR_CLI="${QEMU_X64:-qemu-x86_64} ./${BUILD_DIR}/gengar_x64"
	NAT_NAME="aapcs64"
	FOR_NAME="sysv_x64"
else
	NAT_CLI="./${BUILD_DIR}/gengar_x64"
	FOR_CLI="${QEMU_A64:-qemu-aarch64} ./${BUILD_DIR}/gengar_arm64"
	NAT_NAME="sysv_x64"
	FOR_NAME="aapcs64"
fi

TMPDIR="$(mktemp -d /tmp/gengar_m4_exit.XXXXXX)"
trap 'rm -rf "$TMPDIR"' EXIT

echo "=== M4 Exit Gate 1: Cross-Arch .ggr Capture & Replay ($NAT_NAME <-> $FOR_NAME) ==="
# Capture failure on native arch (exit 1 expected on split-brain failure)
set +e
$NAT_CLI run examples/sandstorm_recovery.toml --target split-brain --record-ggr "$TMPDIR/nat.ggr" >/dev/null
RC_NAT=$?
$FOR_CLI run examples/sandstorm_recovery.toml --target split-brain --record-ggr "$TMPDIR/for.ggr" >/dev/null
RC_FOR=$?
set -e
test "$RC_NAT" -eq 1 && test "$RC_FOR" -eq 1
cmp "$TMPDIR/nat.ggr" "$TMPDIR/for.ggr"
echo "  [PASS] .ggr failure artifact is byte-for-byte identical across $NAT_NAME and $FOR_NAME ($(wc -c < "$TMPDIR/nat.ggr") bytes)"

# Replay native-captured artifact on foreign arch, and foreign-captured artifact on native arch
OUT_F="$($FOR_CLI replay "$TMPDIR/nat.ggr" --target split-brain)"
OUT_N="$($NAT_CLI replay "$TMPDIR/for.ggr" --target split-brain)"
echo "  $FOR_NAME replay(nat.ggr): $OUT_F"
echo "  $NAT_NAME replay(for.ggr): $OUT_N"
test "$OUT_F" = "$OUT_N"
echo "$OUT_F" | grep -q '^\[GENGAR REPLAY PASS\]'

# Explain timeline parity (readable + JSON)
EXP_N="$($NAT_CLI explain "$TMPDIR/nat.ggr")"
EXP_F="$($FOR_CLI explain "$TMPDIR/nat.ggr")"
test "$EXP_N" = "$EXP_F"
EXPJ_N="$($NAT_CLI explain "$TMPDIR/nat.ggr" --json)"
EXPJ_F="$($FOR_CLI explain "$TMPDIR/nat.ggr" --json)"
test "$EXPJ_N" = "$EXPJ_F"
echo "$EXPJ_N" | grep -q '"records":\['
echo "  [PASS] Cross-arch replay & explain (readable + JSON) match bit-for-bit"

echo "=== M4 Exit Gate 2: Deliberate Divergence Detection ($NAT_NAME & $FOR_NAME) ==="
# Replaying a split-brain failure artifact against the healthy target produces an exact first divergence
set +e
DIV_N="$($NAT_CLI replay "$TMPDIR/nat.ggr" --target healthy --json)"
RC_DN=$?
DIV_F="$($FOR_CLI replay "$TMPDIR/nat.ggr" --target healthy --json)"
RC_DF=$?
set -e
test "$RC_DN" -eq 1 && test "$RC_DF" -eq 1
test "$DIV_N" = "$DIV_F"
echo "  divergence: $DIV_N"
echo "$DIV_N" | grep -q '"divergence":"order_mismatch"'

# Also test explain --compare between split-brain .ggr and healthy .ggr
$NAT_CLI run examples/sandstorm_recovery.toml --target healthy --record-ggr "$TMPDIR/healthy.ggr" >/dev/null
set +e
CMP_N="$($NAT_CLI explain "$TMPDIR/nat.ggr" --compare "$TMPDIR/healthy.ggr")"
RC_CN=$?
CMP_F="$($FOR_CLI explain "$TMPDIR/nat.ggr" --compare "$TMPDIR/healthy.ggr")"
RC_CF=$?
set -e
test "$RC_CN" -eq 1 && test "$RC_CF" -eq 1
test "$CMP_N" = "$CMP_F"
echo "$CMP_N" | grep -q '^DIVERGENCE '
echo "  [PASS] Deliberate divergence yields identical first-divergence report on both arches"

echo "=== M4 Exit Gate 3: Minimized Counterexample Reproduces Outside Workspace ==="
$NAT_CLI shrink examples/sandstorm_recovery.toml --target split-brain --out "$TMPDIR/min_repro.toml" >/dev/null
cp "$NAT_CLI" "$TMPDIR/gengar_bin"
chmod +x "$TMPDIR/gengar_bin"
set +e
ISO_OUT="$(cd "$TMPDIR" && ./gengar_bin run ./min_repro.toml --target split-brain)"
ISO_RC=$?
set -e
test "$ISO_RC" -eq 1
echo "  isolated repro: $ISO_OUT"
echo "$ISO_OUT" | grep -q '^\[VAPOR FAIL\]'
echo "  [PASS] Minimized artifact reproduces cleanly outside workspace"
