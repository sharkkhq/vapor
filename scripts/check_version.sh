#!/usr/bin/env bash
# scripts/check_version.sh — Verify VERSION matches include/gengar.h and compiled CLI.
# Usage: bash scripts/check_version.sh [--cli build/gengar]
set -euo pipefail

CLI_BIN=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    --cli)
      [[ $# -ge 2 ]] || { echo "FAIL: --cli requires a path" >&2; exit 2; }
      CLI_BIN="$2"; shift 2 ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
done

VER="$(tr -d '[:space:]' < VERSION)"
if [[ ! "$VER" =~ ^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(-[0-9A-Za-z.-]+)?(\+[0-9A-Za-z.-]+)?$ ]]; then
  echo "FAIL: VERSION '$VER' is not valid SemVer" >&2
  exit 1
fi

CORE="${VER%%[-+]*}"
IFS='.' read -r MAJ MIN PAT <<< "$CORE"

grep -Eq "^#define[[:space:]]+GENGAR_VERSION_MAJOR[[:space:]]+${MAJ}u$" include/gengar.h || {
  echo "FAIL: GENGAR_VERSION_MAJOR in include/gengar.h does not match ${MAJ}" >&2; exit 1;
}
grep -Eq "^#define[[:space:]]+GENGAR_VERSION_MINOR[[:space:]]+${MIN}u$" include/gengar.h || {
  echo "FAIL: GENGAR_VERSION_MINOR in include/gengar.h does not match ${MIN}" >&2; exit 1;
}
grep -Eq "^#define[[:space:]]+GENGAR_VERSION_PATCH[[:space:]]+${PAT}u$" include/gengar.h || {
  echo "FAIL: GENGAR_VERSION_PATCH in include/gengar.h does not match ${PAT}" >&2; exit 1;
}
grep -Eq "^#define[[:space:]]+GENGAR_VERSION_STRING[[:space:]]+\"${VER}\"$" include/gengar.h || {
  echo "FAIL: GENGAR_VERSION_STRING in include/gengar.h does not match \"${VER}\"" >&2; exit 1;
}

if [[ -n "$CLI_BIN" ]]; then
  TXT="$("$CLI_BIN" version)"
  JSON="$("$CLI_BIN" version --json)"
  printf '%s\n' "$TXT" | grep -Fq "gengar ${VER} " || {
    echo "FAIL: CLI text version '$TXT' does not match ${VER}" >&2; exit 1;
  }
  printf '%s\n' "$JSON" | grep -Fq "\"version\":\"${VER}\"" || {
    echo "FAIL: CLI JSON version '$JSON' does not match ${VER}" >&2; exit 1;
  }
fi

echo "[PASS] VERSION=${VER} verified across include/gengar.h${CLI_BIN:+ and $CLI_BIN}"
