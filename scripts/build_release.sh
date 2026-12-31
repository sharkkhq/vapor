#!/usr/bin/env bash
# scripts/build_release.sh — Package Gengar/VAPOR release archives with SHA256SUMS.
# Usage: bash scripts/build_release.sh [--version v2.0.0] [--out dist]
set -euo pipefail

VERSION_FILE_VAL="$(tr -d '[:space:]' < VERSION)"
VERSION="v${VERSION_FILE_VAL}"
OUT_DIR="dist"
SAPPHIRE_BIN="${SAPPHIRE:-$(command -v sapphire 2>/dev/null || echo "$(cd .. && pwd)/sapphire/sapphire")}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --version)
      [[ $# -ge 2 ]] || { echo "FAIL: --version requires a value" >&2; exit 2; }
      VERSION="$2"; shift 2 ;;
    --out)
      [[ $# -ge 2 ]] || { echo "FAIL: --out requires a value" >&2; exit 2; }
      OUT_DIR="$2"; shift 2 ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
done

CLEAN_VER="${VERSION#v}"
VERSION="v${CLEAN_VER}"
if [[ "$CLEAN_VER" != "$VERSION_FILE_VAL" ]]; then
  echo "FAIL: requested version '$VERSION' does not match VERSION file ('$VERSION_FILE_VAL')" >&2
  exit 1
fi

STAGE_OUT="$(mktemp -d "/tmp/gengar_release_stage.XXXXXX")"
trap 'rm -rf "$STAGE_OUT"' EXIT

# Build all cross-arch objects, CLI binaries, and EXE1 smoke targets
make SAPPHIRE="$SAPPHIRE_BIN" lib cli exe

package_arch() {
  local arch_label="$1"
  local obj_suffix="$2"
  local bin_suffix="$3"
  local pkg_name="gengar-${VERSION}-linux-${arch_label}"
  local pkg_dir="${STAGE_OUT}/${pkg_name}"

  mkdir -p "${pkg_dir}/bin" "${pkg_dir}/lib" "${pkg_dir}/include" "${pkg_dir}/docs"

  cp "build/vapor_${bin_suffix}" "${pkg_dir}/bin/gengar"
  cp "build/vapor_${bin_suffix}" "${pkg_dir}/bin/vapor"
  chmod +x "${pkg_dir}/bin/gengar" "${pkg_dir}/bin/vapor"

  cp "build/gengar_c_${obj_suffix}.o" "${pkg_dir}/lib/gengar.o"
  cp "build/vapor_c_${obj_suffix}.o"  "${pkg_dir}/lib/vapor.o"
  ar rcsD "${pkg_dir}/lib/libgengar.a" "${pkg_dir}/lib/gengar.o"
  ar rcsD "${pkg_dir}/lib/libvapor.a"  "${pkg_dir}/lib/vapor.o"

  # Include native .so when packaging host arch on Linux
  local host_m
  host_m="$(uname -m)"
  if [[ ( "$arch_label" == "x86_64" && "$host_m" == "x86_64" ) || ( "$arch_label" == "aarch64" && ( "$host_m" == "aarch64" || "$host_m" == "arm64" ) ) ]]; then
    if [[ -f build/libgengar.so ]]; then cp build/libgengar.so "${pkg_dir}/lib/"; fi
    if [[ -f build/libvapor.so ]];  then cp build/libvapor.so  "${pkg_dir}/lib/"; fi
  fi

  cp include/gengar.h include/vapor.h "${pkg_dir}/include/"
  cp VERSION CHANGELOG.md README.md "${pkg_dir}/"
  cp docs/m5-exploration-and-release.md docs/bindings-rust-go.md "${pkg_dir}/docs/"

  tar --sort=name --mtime='UTC 2026-01-01' --owner=0 --group=0 --numeric-owner \
    -czf "${STAGE_OUT}/${pkg_name}.tar.gz" -C "${STAGE_OUT}" "${pkg_name}"
  rm -rf "${pkg_dir}"
}

package_arch "x86_64"  "x64"   "x64"
package_arch "aarch64" "arm64" "arm64"

# Also pack clean source tarball via git archive
git archive --format=tar.gz --prefix="gengar-${VERSION}-src/" HEAD -o "${STAGE_OUT}/gengar-${VERSION}-src.tar.gz"

(
  cd "$STAGE_OUT"
  sha256sum gengar-"${VERSION}"-*.tar.gz > SHA256SUMS
  sha256sum --check SHA256SUMS
)

mkdir -p "$OUT_DIR"
cp "${STAGE_OUT}"/gengar-"${VERSION}"-*.tar.gz "${STAGE_OUT}/SHA256SUMS" "$OUT_DIR/"

echo "=== RELEASE ARTIFACTS BUILT IN ${OUT_DIR}/ ==="
ls -la "${OUT_DIR}"
