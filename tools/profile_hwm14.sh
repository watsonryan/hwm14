#!/usr/bin/env bash
## @file profile_hwm14.sh
# @brief Build and run the wind benchmark with the host profiling preset.
# @author Watson
set -euo pipefail

cd "$(dirname "$0")/.."
case "$(uname -s)" in
  Darwin) preset=macos-profile ;;
  Linux) preset=linux-profile ;;
  MINGW*|MSYS*|CYGWIN*) preset=windows-profile ;;
  *) echo "Select a profile preset manually for this platform." >&2; exit 1 ;;
esac

cmake --preset "$preset" -DHWM14_BUILD_BENCHMARKS=ON
cmake --build --preset "$preset" --target hwm14_perf_benchmark --parallel
"./build/$preset/hwm14_perf_benchmark"
