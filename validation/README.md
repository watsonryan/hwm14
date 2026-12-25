# HWM14 numerical validation

These checks measure agreement with a second implementation of the same model.
They do not estimate observational uncertainty. The library build and installed
package have no Python or Fortran dependency.

## Run from a clean checkout

The offline target uses Python 3.9 or later and its standard library. It verifies
the SHA-256 digests of all three coefficient files, regenerates both golden CSVs
from `testdata/gfortran.txt` in a temporary directory, checks the input corpus,
and exercises all 19,229 inputs through the C++ driver. It compares the first
160 cases with the rounded reference tables. The remaining cases check that the
driver emits complete, finite results and the typed and legacy APIs agree on
their common domain.

```sh
cmake -S . -B build/check -DCMAKE_BUILD_TYPE=Release -DHWM14_BUILD_VALIDATION=ON
cmake --build build/check --target hwm14_validate
```

## Compare with independent Fortran results

Use GNU Fortran and a local copy of the split-module `FORT_HWM14` implementation.
The checkout's `src/` directory should contain `hwm.f90`, `alf.f90`, `qwm.f90`,
`dwm.f90`, `hwm14_utilities.f90`, `gd2qdc.f90` and `hwm14.f90` exposing
`hwm14_module`. Supply the checkout root or that directory. The harness builds
the reference executable in a temporary directory and runs both programs with
the same files from this repository's `testdata/`. It never downloads sources.

```sh
cmake -S . -B build/check -DHWM14_FORTRAN_SOURCE="$PWD/../FORT_HWM14" \
  -DHWM14_BUILD_VALIDATION=ON -DHWM14_STRICT_FP=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/check --target hwm14_validate
```

With testing enabled, CTest registers `hwm14_validation_offline` and adds
`hwm14_validation_fortran` when `HWM14_FORTRAN_SOURCE` is set. Set the cache
entry to an empty string to return to offline checks alone. To select a
different GNU Fortran executable or report destination, build the
`hwm14_parity` target and run the comparison directly. Multi-configuration
generators place the driver under the configuration subdirectory.

```sh
python3 -B validation/compare.py --driver build/check/validation/hwm14_parity \
  --fortran-source ../FORT_HWM14 --fc gfortran --output-dir build/check/report
```

## Inputs and acceptance criteria

The seeded generator (`141231`) preserves the ordering of the original
`checkhwm14.f90` scenarios. Each floating-point input is first converted to
binary32, matching the Fortran `REAL(4)` interface. The two drivers serialize
their results with sufficient digits for round trips. Neither uses the
three-decimal golden tables to compute winds.

| Population | Count | Purpose |
| --- | ---: | --- |
| Reference profiles | 160 | 105 geographic and 55 quasi-dipole cases |
| Ordinary UTC | 10,000 | Days 1–366, 0–1,000 km, global coordinates, ap 0–400 |
| Extended UT | 5,000 | Legacy offsets before and after midnight, 2,500 each |
| Quiet only | 1,000 | Negative legacy ap mapped to quiet mode |
| Altitude edges | 485 | Spline knots, taper, transition heights, poles and endpoints |
| ap grid | 84 | Each of 28 knots and adjacent values |
| Magnetic coordinates | 2,500 | Magnetic local time, latitude and Kp |

The comparison fails if any component differs by more than **0.001 m/s**.
This applies separately to quiet, geographic disturbance, total and magnetic
disturbance winds, and to the 160 rounded fixtures. The reference driver
represents disabled disturbance as zero for negative ap. It preserves extended
UT in hours for the anti-solar calculation. Missing, extra, malformed and
nonfinite rows fail validation.

## Read a report

The CMake target writes full comparison evidence under
`build/check/validation/report/`. The direct invocation uses `--output-dir`.

- `summary.json` records pass status, environment, compiler versions, build
  settings, source and data hashes, and per-population statistics. Errors are
  absolute m/s. Each row contributes its largest component error to the
  median, nearest-rank 99th percentile, maximum and count above tolerance.
  Geographic population summaries use total winds. Aggregate rows also
  cover quiet and disturbance components.
- `comparison.csv` stores zero-based IDs, all inputs and both implementations'
  outputs. Match `worst_id` to `id` to reproduce a particular input. For
  magnetic rows, `yyddd = -1` selects MLT in hours, magnetic latitude in
  degrees and Kp. For geographic rows the corresponding fields contain UT
  in seconds, geodetic latitude and three-hour ap. Empty output columns
  identify the unused coordinate frame.

Archive both files together with the exact code revision and build command.
