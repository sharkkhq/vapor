#!/usr/bin/env bash
# scripts/verify_release_archive.sh — Clean Release Archive Build & Smoke Verification
# Packs HEAD via `git archive`, extracts into an isolated temp directory, builds lib + cli,
# links and runs the C example (static + shared), and runs `gengar check` + `gengar explore`.
set -euo pipefail

SAPPHIRE_BIN="${SAPPHIRE:-$(command -v sapphire 2>/dev/null || echo "$(cd .. && pwd)/sapphire/sapphire")}"
TMP_DIR="$(mktemp -d /tmp/gengar_release_check.XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "Packing clean release archive..."
git archive --format=tar --prefix=gengar-release/ HEAD | tar -x -C "$TMP_DIR"

echo "Building lib & cli from clean archive (SAPPHIRE=$SAPPHIRE_BIN)..."
make -C "$TMP_DIR/gengar-release" SAPPHIRE="$SAPPHIRE_BIN" lib cli

echo "Compiling & running C example (static + shared) from clean archive..."
cc -O2 -Wall -Wextra -Werror -I"$TMP_DIR/gengar-release/include" \
   "$TMP_DIR/gengar-release/examples/c_explore_example.c" \
   "$TMP_DIR/gengar-release/build/libgengar.a" \
   -o "$TMP_DIR/c_static"
"$TMP_DIR/c_static"

cc -O2 -Wall -Wextra -Werror -I"$TMP_DIR/gengar-release/include" \
   "$TMP_DIR/gengar-release/examples/c_explore_example.c" \
   -L"$TMP_DIR/gengar-release/build" -lgengar \
   -Wl,-rpath,"$TMP_DIR/gengar-release/build" \
   -o "$TMP_DIR/c_shared"
"$TMP_DIR/c_shared"

echo "Running gengar check & explore from clean archive..."
"$TMP_DIR/gengar-release/build/gengar" check "$TMP_DIR/gengar-release/examples/gengar_v2_demo.toml" --json
"$TMP_DIR/gengar-release/build/gengar" explore --model fixed --strategy enum --seed 42 --budget 64 --json

echo "=== CLEAN RELEASE ARCHIVE VERIFICATION PASS ==="
