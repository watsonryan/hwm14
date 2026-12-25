# Use HWM14 and NRLMSIS 2.1 in one C++23 program

This optional project consumes two installed CMake packages. It shares one
geodetic point and epoch between the models. NRLMSIS runs in daily mode and
uses the day's Ap. HWM14 uses the three-hour ap bin containing the observation.
The check uses synthetic weather and exercises the public APIs directly.
Weather lookup and conversion to spacecraft coordinates are outside its scope.

## Run the check

Start in the HWM14 repository root with the C++23 `nrlmsis-2_1` checkout
alongside it. Review that project's `data/nrlmsis2.1_license.txt` and
`THIRD_PARTY_NOTICES.md` before use. Both sets of original coefficients stay
in their respective checkouts. The commands build and install both libraries
under the HWM14 build directory. Normal HWM14 builds have no MSIS dependency.

```sh
msis="$PWD/../nrlmsis-2_1"
root="$PWD/build/combined-dev"
prefix="$root/prefix"

cmake -S . -B "$root/hwm" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DHWM14_BUILD_TESTS=OFF -DHWM14_BUILD_EXAMPLES=OFF
cmake --build "$root/hwm"
cmake --install "$root/hwm" --prefix "$prefix"

cmake -S "$msis" -B "$root/msis" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$root/msis"
cmake --install "$root/msis" --prefix "$prefix"

cmake -S tests/combined -B "$root/check" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$prefix" -DHWM14_DATA_DIR="$PWD/testdata" \
  -DMSIS21_PARM="$msis/data/msis21.parm"
cmake --build "$root/check"
ctest --test-dir "$root/check" --no-tests=error --verbose
```

For existing installations, use only the last three commands. Supply a
semicolon-separated `CMAKE_PREFIX_PATH` if the prefixes differ. The executable
also accepts the HWM14 data directory and `msis21.parm` path as its two
positional arguments.

## What the test checks

All points use 400 km geodetic altitude, longitude 0° and mean F10.7 of 150.
The last two observations bracket the 18 UT bin boundary by one second.

| Day | UT seconds | Latitude | Previous F10.7 | Daily Ap | Current ap |
|---:|---:|---:|---:|---:|---:|
| 1 | 0 | 65° | 150 | 24 | 56 |
| 178 | 64,799 | 0° | 142 | 72 | 75 |
| 178 | 64,800 | 0° | 142 | 72 | 77 |

The test checks density in kg/m³ and temperature in K to relative tolerance
`1e-8`. The first reference is a regression value from the C++23 MSIS package.
Day 178 uses the independent daily `MSISCALC` values documented in the MSIS
checkout's `tests/astroforces/weather_check.cpp` and `docs/ASTROFORCES.md`.
Wind references for every row come from the Fortran driver in `validation/reference.f90`
with the HWM14.123114 files and GNU Fortran 16.2. Each north and east component
must agree within 0.001 m/s.

For example, the first observation produces about 3.08226 × 10⁻¹² kg/m³,
1058.68 K, −39.232 m/s north and −75.014 m/s east. Substituting the daily
Ap for the three-hour ap changes the north component to −28.601 m/s.
