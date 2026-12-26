# Astroforces wind integration check

This project checks the Astroforces 0.3 weather provider and HWM14 adapter.
The adapter uses Astrotrajectory 0.5 for WGS84 conversion. The test and adapter
run without NRLMSIS. HWM14 itself builds without any of these dependencies.

## Run locally

Start at the HWM14 root after [installing HWM14](../../README.md) in
`build/prefix`. Use the matching Astroforces and Astrotrajectory checkouts
shown below. Omit `ASTROFORCES_SOURCE_DIR` to use an installed Astroforces
package that includes `space_weather` and `hwm14`.

```sh
cmake -S ../astrotrajectory -B build/trajectory -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DASTROTRAJECTORY_EARTH=OFF
cmake --build build/trajectory
cmake --install build/trajectory --prefix "$PWD/build/prefix"

cmake -S tests/astroforces -B build/adapter -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/build/prefix" \
  -DASTROFORCES_SOURCE_DIR="$PWD/../astroforces" -DHWM14_DATA_DIR="$PWD/testdata"
cmake --build build/adapter
ctest --test-dir build/adapter -V --no-tests=error
```

## Expected result

The fixture holds daily Ap at 20 and changes current three-hour ap from
100 to 7 at 03:00 UTC on 2024-01-01. It checks midnight, 02:59:59 and
03:00:00 UTC. The Earth-fixed position comes from ERFA `gd2gc` on WGS84
at 65° N, 0° E and 400 km. Direct HWM14
receives those geodetic coordinates. The adapter receives the Cartesian
position and weather from the CSV provider.

Each Earth-fixed vector must agree with direct evaluation using the current
ap to within 1e-8 m/s. The daily Ap residual is printed as a diagnostic.
The check measures geometry, weather mapping and component rotation using
the same wind model.
