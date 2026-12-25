# Sharing a model and planning repeated work

Load a model once per coefficient set. Copies share immutable parameters.
Multiple threads may call const evaluation functions on the same model
or prepared profile. Keep the queried object and input buffers alive and
unchanged, and give each writer a distinct output range. Synchronize moving,
assigning or destroying an object while other threads use that object.

| Operation | Work and storage |
|---|---|
| `Model::load` | Reads three files, allocates coefficient storage and constructs lookup tables |
| `data_paths` | Returns an owned copy of the file paths and may allocate |
| `evaluate`, `magnetic_disturbance` | Fixed-size scratch arrays local to each call |
| `evaluate_batch` | Sequential loop over caller-owned spans, stopping at the first error |
| `prepare_profile` | Allocates a shared profile and computes all height-independent terms |
| `Profile::evaluate` | Interpolates the quiet levels and scales the disturbance, with local scratch |

The typed evaluation functions use no heap storage for their working arrays
or result values. Loading, preparation and the legacy string-based error
path have different allocation behavior. The default static test replaces
ordinary C++ `new` and `new[]` and checks successful evaluations starting
with the first call. It excludes setup, sanitizers and shared builds.
This check does not intercept all possible system or C library allocations.

The concurrency test compares eight workers against serial results for
scalar, batch and profile calls. Each worker evaluates the same set in a
different order. The macOS ThreadSanitizer preset exercises the same code.

```sh
cmake --preset macos-tsan
cmake --build --preset macos-tsan --parallel
ctest --preset macos-tsan
```

Use batches for convenient buffer management. Partition a large independent
batch yourself to control scheduling. Use a profile only if day, time,
position on the ground and activity are fixed. For a single height the
scalar API avoids calculating unused level projections. See the
[benchmark methodology](perf_baseline.md) for workload details.
