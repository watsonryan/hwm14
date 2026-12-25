# Evaluating winds

Start with `examples/sample.cpp` from the [quick start](../README.md). Include
`<hwm14/hwm14.hpp>` for the public API. `Model::load(path)` returns
`std::expected<Model, LoadError>`. On failure inspect `status`, `path` and
`message`. Loading requires one directory containing all three HWM14.123114
files, even for quiet winds. `model.data_paths()` returns a copy of the
absolute filenames or an empty optional after a move.

## Geographic inputs

`model.evaluate(query)` returns `std::expected<Winds, Status>`. Every field of
`Query` is required. Omitted floating-point values default to NaN so an
accidentally missing coordinate cannot silently select zero.

| Field | Accepted values |
|---|---|
| `day_of_year` | 1 through 366. The caller handles year boundaries and leap years. |
| `ut_seconds` | Finite seconds in [0, 86400). Advance the day at midnight. |
| `altitude_km` | Geodetic km in [0, 5000]. This is a numerical input bound. |
| `latitude_deg` | Geodetic degrees in [−90, 90] |
| `longitude_deg` | East-positive degrees in [−180, 360] |
| `activity` | `QuietOnly{}` or `ThreeHourAp{value}` with current ap in [0, 400] |

The caller is responsible for the model's empirical applicability, geodetic
conversion, UT and weather selection. For a daily record with eight three-hour
ap values in time order, use index `floor(ut_seconds / 10800)` after checking
the time range. At midnight load the new day's record. A missing bin is a
data issue. Substituting zero will select a real disturbance calculation.

The result contains horizontal velocity in the local geographic frame,
positive north and east. Read `north_mps()` and `east_mps()`. Negative
values indicate south and west. A total wind is the sum of the quiet and
height-scaled geographic disturbance components. A geographic disturbance
alone is available through the compatibility method `DisturbanceWindsGeo`.

## Direct magnetic disturbance

```cpp
const auto disturbance = model.magnetic_disturbance({
    .local_time_hours = 3, .latitude_deg = -90, .kp = 6});
```

Use magnetic local time in finite hours, quasi-dipole latitude in [−90, 90]
degrees and three-hour Kp in [0, 9]. Time wraps every 24 hours. This
returns magnetic north and east in m/s directly from DWM07B. A geographic
calculation also requires the basis transformation and height taper.

## Repeated evaluations

- For unrelated locations, pass two equally sized spans
  to `model.evaluate_batch(input, output)`. The caller owns both buffers.
  Empty spans succeed on a live model. The first invalid row stops processing.
  Only earlier rows have been written. `BatchError::index` holds that zero-based
  row or is empty for size or model-state errors, which leave output untouched.
- For a vertical sweep, call
  `model.prepare_profile(query)` once. It checks every field except
  `altitude_km`, which it ignores. Then call `profile.evaluate(altitude_km)`
  for each height. A profile retains the original coefficients and outlives the
  model. Prepare another profile when location, time or activity changes.

## Failure handling

| Status | Meaning |
|---|---|
| `DataNotFound` | Empty directory argument or missing required file |
| `DataReadError` | Filesystem inspection or open failure |
| `InvalidData` | Unsupported layout, malformed record or rejected coefficient data |
| `InvalidInput` | Missing or out-of-range query field or mismatched batch sizes |
| `NotInitialized` | Moved-from model or profile |
| `NumericalError` | Nonfinite computed result |

Use `status_to_string` to log a status. Check each result before reading its
value. Loading, path copying and profile creation may allocate and throw on
resource failure. Typed scalar, magnetic, batch and profile evaluations are
`noexcept`. The library does no application logging of its own.

## Migrating existing code

Recompile against C++23. Existing `Inputs`, `Winds` data members,
`Result<T, Error>`, `Evaluate`, `TotalWinds`, `QuietWinds`,
`DisturbanceWindsGeo`, `DisturbanceWindsMag` and factory names remain available.
The C++23 path replaces the following conventions.

| Compatibility call or field | New usage |
|---|---|
| `Model::LoadFromDirectory(dir)` | `Model::load(dir)` |
| `Inputs::yyddd` | Supply the actual day of year, dropping the year prefix |
| Negative `ap3` or `QuietWinds` | `QuietOnly{}` |
| Nonnegative `ap3` | `ThreeHourAp{ap3}` with a validated current bin |
| `Evaluate(in)` or `TotalWinds(in)` | `evaluate(query)` |
| `DisturbanceWindsMag(mlt, mlat, kp)` | `magnetic_disturbance({mlt, mlat, kp})` |
| `meridional_mps` and `zonal_mps` | `north_mps()` and `east_mps()` |

Legacy dates retain day zero and extended UT offsets for reference profiles.
Keep the legacy interface when reproducing these scenarios exactly. Changing
the day also changes the seasonal terms. For ordinary observations use a
consistent date and seconds of day.

`LoadWithSearchPaths` treats a nonempty `Options::data_dir` as authoritative.
Otherwise it tries the working directory, `../Meta`, then `HWMPATH` when
allowed. A source-tree fallback exists only with `HWM14_USE_SOURCE_DATA=ON`.
A complete selected set that fails parsing returns an error. Avoid changing
the working directory or environment during a search. The historical
`Options::strict_fp` and `Options::enable_cache` fields are ignored. Set
`HWM14_STRICT_FP` at build time and use an explicit profile for repeated heights.

The compatibility CLI accepts
`hwm14_cli <data_dir> <yyddd> <ut_seconds> <alt_km> <glat_deg> <glon_deg> [ap3]`.
Omitting ap3 requests quiet winds. Invalid tokens cause a nonzero exit.
