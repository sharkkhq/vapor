#!/usr/bin/env bash
# *_buggy.ggr must reproduce a failure on --model buggy AND pass on --model fixed;
# *_fixed.ggr must pass on --model fixed. Other names use replay's model detection.
set -euo pipefail

BUILD_DIR="${1:-build}"
CORPUS_DIR="${2:-tests/dogfood/corpus}"
case "$(uname -m)" in
    aarch64|arm64) native=("$BUILD_DIR/vapor_arm64"); other=("${QEMU_X64:-qemu-x86_64}" "$BUILD_DIR/vapor_x64") ;;
    x86_64|amd64)  native=("$BUILD_DIR/vapor_x64"); other=("${QEMU_A64:-qemu-aarch64}" "$BUILD_DIR/vapor_arm64") ;;
    *) echo "Unsupported architecture: $(uname -m)" >&2; exit 1 ;;
esac

TMP_DIR="$(mktemp -d)"
trap 'rm -f "$TMP_DIR/native" "$TMP_DIR/other"; rmdir "$TMP_DIR"' EXIT

compare() {
    local expected=$1 a=0 b=0
    shift
    "${native[@]}" "$@" --json >"$TMP_DIR/native" || a=$?
    "${other[@]}" "$@" --json >"$TMP_DIR/other" || b=$?
    if [[ $a != "$b" || $a -gt 1 || ($expected != either && $a != "$expected") ]] ||
       [[ ! -s $TMP_DIR/native ]] || ! cmp "$TMP_DIR/native" "$TMP_DIR/other"; then
        echo "FAIL: $* (native=$a emulated=$b expected=$expected)" >&2
        exit 1
    fi
    echo "PASS: $* (rc=$a)"
}

shopt -s nullglob dotglob
tomls=("$CORPUS_DIR"/*.toml)
replays=("$CORPUS_DIR"/*.ggr)
if (( ${#tomls[@]} == 0 || ${#replays[@]} == 0 )); then
    echo "Expected both *.toml and *.ggr artifacts in $CORPUS_DIR (found ${#tomls[@]} toml, ${#replays[@]} ggr)" >&2
    exit 1
fi
for file in "${tomls[@]}"; do
    compare 0 check "$file"
done
for file in "${replays[@]}"; do
    case "$file" in
        *_buggy.ggr)
            compare 1 replay "$file" --model buggy
            compare 0 replay "$file" --model fixed
            ;;
        *_fixed.ggr)
            compare 0 replay "$file" --model fixed
            ;;
        *)
            compare either replay "$file"
            ;;
    esac
    compare 0 explain "$file"
done
