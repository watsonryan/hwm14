# Performance baseline

The largest measured benefit was for repeated heights. On a 64-height
sweep at one time and ground location, preparing a profile once per sweep
took about 1.00 µs per height including setup. Repeating the full scalar
calculation took 8.34 µs per height. Moving to another latitude, longitude,
day, time or activity requires a new profile.

## Reproduce

```sh
cmake -S . -B build/bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DHWM14_STRICT_FP=ON -DHWM14_BUILD_BENCHMARKS=ON
cmake --build build/bench --target hwm14_perf_benchmark
HWM14_PERF_SAMPLES=64 HWM14_PERF_ITERATIONS=1000 ./build/bench/hwm14_perf_benchmark
```

The executable in `benchmarks/hwm14_perf_benchmark.cpp` loads the source
fixtures once, warms up each workload and times five trials. Each trial
here covers 64,000 evaluations on one thread. The orbit workload varies
location, day, time and activity. The height sweep uses day 150, 43,200 s,
45° S, 85° W and ap 80 at heights from 0 to just below 500 km. Timings include
summing both components. The program checks that the scalar and batch
checksums match, and separately checks all three vertical checksums.

## Measurements

Local macOS 15.7.3 arm64, AppleClang 17, Release static library, strict
floating point, 25 December 2026. Times are nanoseconds per wind pair.
The ranges are the fastest and slowest of five trials on a shared machine.

| Workload | Median | Range |
|---|---:|---:|
| Scalar, varied points | 6491 | 6403–6954 |
| Batch, same points | 6368 | 6067–6655 |
| Scalar, vertical sweep | 8342 | 8041–10500 |
| Prepared profile, setup outside timing | 106 | 64–1007 |
| Prepared profile, setup once per sweep | 1001 | 903–1158 |
| Quiet only, varied points | 6296 | 5278–8618 |

For a like-for-like migration check, the original benchmark at revision
`6c40dce` was compiled with C++23 and linked separately against each installed
Release archive. Five alternating runs with the same 64 points and 1,000
iterations gave medians of 6439 ns for the previous library and 5852 ns for
the new library through the compatibility `Evaluate` method. The ranges
overlapped (6229–7461 and 5533–6570 ns). Treat these as local observations.
The smoke test checks finite results and checksums with a small workload
and has no timing threshold.
