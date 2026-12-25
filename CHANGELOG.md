# Changelog

## Unreleased

### Correctness

- Preserve extended UT when computing magnetic local time in geographic
  disturbance winds. Ordinary UTC inputs retain the same time convention.
- Reject invalid inputs, nonfinite results and moved-from models. Direct
  magnetic times wrap over 24 hours and latitude must lie within ±90°.
- Treat explicit data paths as authoritative. Validate the HWM14.123114
  layouts, record boundaries, spline geometry, term indices and finite
  coefficients before evaluation.
- Parse complete CLI numbers. The optional final ap3 argument selects total
  winds for nonnegative values. Omitting it preserves quiet-only behavior.

### C++ and integration

- Require CMake 3.25 and a C++23 toolchain with `std::expected`. Recompile
  existing applications. See [migration notes](docs/api_usage.md).
- Add typed geographic and magnetic queries, explicit quiet or three-hour
  activity, north/east accessors, checked batches and prepared profiles.
- Split the implementation into immutable parameters and independent physics
  kernels. Reuse the quiet angular basis within an evaluation.
- Install public headers, CMake exports and notices. Leave runtime coefficients
  external. Turn off the source-tree search fallback by default.
- Add offline checks, optional Fortran parity, consumer and concurrency tests,
  sanitizers, a benchmark and standalone NRLMSIS and Astroforces checks.
- Document the public API, numerical kernels, tests and validation tools.
  Check file headers and treat Doxygen warnings as errors in CI.
