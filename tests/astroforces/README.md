# Astroforces wind integration check

This optional project links the Astroforces 0.3 weather and HWM14 targets.
Omit ASTROFORCES_SOURCE_DIR for an installed Astroforces package. It uses installed HWM14 and NRLMSIS 2.1 C++
packages. The adapter needs the `msis21::frames` target for WGS84 coordinates.
Normal HWM14 builds and tests remain independent of Astroforces and NRLMSIS.

## Run locally

Start at the HWM14 repository root with the sibling checkouts shown below.
After [installing HWM14](../../README.md) under `build/prefix`, install the
msis21 0.2 package with its optional frames component enabled. You can skip the
first three commands if that package is already installed. Use semicolons in
`CMAKE_PREFIX_PATH` to list separate installation prefixes when needed.

```sh
cmake -S ../nrlmsis-2_1 -B build/msis -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DMSIS21_BUILD_FRAMES=ON
cmake --build build/msis
cmake --install build/msis --prefix "$PWD/build/prefix"

cmake -S tests/astroforces -B build/adapter -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/build/prefix" \
  -DASTROFORCES_SOURCE_DIR="$PWD/../astroforces" -DHWM14_DATA_DIR="$PWD/testdata"
cmake --build build/adapter
ctest --test-dir build/adapter -V --no-tests=error
```

## Expected result

The fixture holds daily Ap at 20 and changes current three-hour ap from
100 to 7 at 03:00 UTC on 2024-01-01. It checks midnight, 02:59:59 and
03:00:00 UTC. The test constructs an Earth-fixed position independently
from a known WGS84 geodetic site at 65° N, 0° E and 400 km. Direct HWM14
receives those geodetic coordinates. The adapter receives the Cartesian
position and weather from the CSV provider.

Each Earth-fixed vector must agree with direct evaluation using the current
ap to within 1e-8 m/s. The daily Ap residual is printed as a diagnostic.
The check measures geometry, weather mapping and component rotation using
the same wind model. Older adapters such as Astroforces `7a202ac` use
spherical coordinates and daily Ap, so this regression test fails there.
