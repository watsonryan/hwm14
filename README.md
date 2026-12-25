# HWM14 for C++23

Evaluate horizontal neutral winds with the [Horizontal Wind Model 2014](https://ccmc.gsfc.nasa.gov/models/HWM14~2014/).
The library returns northward and eastward components in m/s. It supports
quiet winds, total geographic winds, magnetic disturbance winds, batches
and vertical profiles. The runtime depends only on the C++ standard library.

## Build and run

Use CMake 3.25 or later and a C++23 compiler and standard library with
`std::expected`. These examples use Ninja. A normal build works offline.

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --no-tests=error --output-on-failure
./build/release/hwm14_sample testdata
```

The [sample](examples/sample.cpp) prints approximately
`40.4076 m/s north, -87.5603 m/s east`. It loads all model data once.
Reuse that model for subsequent calls.

```cpp
#include <hwm14/hwm14.hpp>
#include <iostream>

int main(int argc, char** argv) {
  if (argc != 2)
    return 1;
  const auto model = hwm14::Model::load(argv[1]);
  if (!model) {
    std::cerr << model.error().path << ' ' << model.error().message << '\n';
    return 2;
  }
  const hwm14::Query query{.day_of_year = 150,
                           .ut_seconds = 43200,
                           .altitude_km = 250,
                           .latitude_deg = -45,
                           .longitude_deg = -85,
                           .activity = hwm14::ThreeHourAp{80}};
  const auto wind = model->evaluate(query);
  if (!wind) {
    std::cerr << hwm14::status_to_string(wind.error()) << '\n';
    return 3;
  }
  std::cout << wind->north_mps() << " m/s north, " << wind->east_mps() << " m/s east\n";
}
```

**Use the three-hour ap bin that contains the observation.** Daily Ap can
differ substantially. At 03:00 UT the second bin is active. Zero still
requests the disturbance term. To omit it, set `.activity = hwm14::QuietOnly{}`.
Supply geodetic coordinates in degrees, east-positive longitude, altitude
in km and UT seconds since midnight.

- [API, input limits and migration](docs/api_usage.md)
- [Batch example](examples/hwm14_batch_cli.cpp) and [vertical profile example](examples/profile.cpp)
- [Concurrency and allocations](docs/thread_safety_and_performance.md) and [benchmark](docs/perf_baseline.md)

## Install and consume

```sh
cmake --install build/release --prefix "$PWD/build/prefix"
```

Set your application's `CMAKE_PREFIX_PATH` to the absolute install prefix.
After declaring your executable, link the exported target.

```cmake
find_package(hwm14 0.1 CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE hwm14::hwm14)
```

The target propagates C++23. A checkout included with `add_subdirectory`
provides the same target and defaults to building only the library.
Use a static build on Windows. Rebuild existing clients when upgrading.
The package version is 0.1.0 and ABI stability is not promised.

**Supply runtime data separately.** Pass a directory containing
`hwm123114.bin`, `dwm07b104i.dat` and `gd2qd.dat` from HWM14.123114.
The install excludes all fixtures. The explicit loader uses only that
directory. [File hashes and provenance](THIRD_PARTY_NOTICES.md) identify
the set used for validation.

## Verify the implementation

The default tests include 160 rounded reference cases, malformed
coefficients, API contracts and an installed and embedded consumer.
[Full numerical validation](validation/README.md) uses a local Fortran
checkout and checks 19,229 inputs with a 0.001 m/s absolute component
tolerance. [Results and limits](docs/numerical_fidelity.md) describe what
the comparison measures.

| Task | Entry point |
|---|---|
| Offline integrity and driver checks | Enable `HWM14_BUILD_VALIDATION` and build `hwm14_validate` with Python 3.9+ |
| Developer presets and CI | [CMake presets](CMakePresets.json) and [workflow](.github/workflows/ci.yml) |
| Understand the kernels | [Design notes](docs/design_notes.md) |
| Check both atmosphere models | [Installed HWM14 and NRLMSIS 2.1 example](tests/combined/README.md) |
| Check downstream weather mapping | [Optional Astroforces test](tests/astroforces/README.md) |

## Build the reference

With Doxygen installed, generate the same reference that CI checks.

```sh
cmake -S . -B build/reference -DHWM14_BUILD_DOCS=ON
cmake --build build/reference --target hwm14_docs
```

Open `build/reference/docs/html/index.html`. The reference covers the public API,
private kernels, tests, examples, benchmarks and Python and Fortran validation
tools. The installed CMake package exposes only the public headers.

Start each source file with a Doxygen block containing `@file` and the
basename, a specific `@brief` and an `@author` line. See
`include/hwm14/model.hpp` for the Watson convention. Document
parameter directions, units, return values, failure behavior and any
ownership or lifetime requirements at the declaration. The documentation
target fails on missing file metadata or Doxygen warnings.

## Release status

See [changes](CHANGELOG.md), the project's [GPL-3.0-only notice](./LICENSE)
and [full license text](./COPYING). Upstream model and fixture redistribution
terms still need confirmation. See the [release checklist](docs/licensing.md).
