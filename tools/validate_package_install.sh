#!/usr/bin/env bash
## @file validate_package_install.sh
# @brief Exercise both CMake consumer modes and install the validated package.
# @author Watson
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
INSTALL_DIR="${HWM14_INSTALL_PREFIX:-/tmp/hwm14-install}"

if [[ -n "${HWM14_RELEASE_PRESET:-}" ]]; then
  RELEASE_PRESET="$HWM14_RELEASE_PRESET"
else
  case "$(uname -s)" in
    Darwin) RELEASE_PRESET="macos-release" ;;
    Linux) RELEASE_PRESET="linux-release" ;;
    MINGW*|MSYS*|CYGWIN*) RELEASE_PRESET="windows-release" ;;
    *)
      echo "error: unsupported platform for default release preset; set HWM14_RELEASE_PRESET" >&2
      exit 1
      ;;
  esac
fi

cd "$ROOT"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/hwm14-consumer.XXXXXXXX")"
trap 'cmake -E rm -rf "$WORK"' EXIT

# Exercise the same relocated and embedded consumer check as CTest on all platforms.
cmake --preset "$RELEASE_PRESET" -B "$WORK/library" \
  -DHWM14_BUILD_TESTS=ON -DHWM14_INSTALL=ON -DHWM14_USE_SOURCE_DATA=OFF \
  -DHWM14_BUILD_EXAMPLES=OFF -DHWM14_BUILD_VALIDATION=OFF -DHWM14_BUILD_BENCHMARKS=OFF
cmake --build "$WORK/library" --target hwm14
ctest --test-dir "$WORK/library" -R '^hwm14[.]consumer$' --no-tests=error --output-on-failure
cmake --install "$WORK/library" --prefix "$INSTALL_DIR"
echo "relocated and embedded consumer validation passed"
