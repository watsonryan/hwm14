# Numerical fidelity

The acceptance limit is an **absolute difference of 0.001 m/s per component**.
A near-zero wind makes relative error hard to interpret. We check north and
east separately and report the larger absolute error for each sample.
These results describe agreement between implementations of HWM14.
Observational accuracy and uncertainty in the weather inputs are separate
questions.

## Full-precision comparison

A strict Release build with AppleClang 17 on macOS arm64 was compared with
`FORT_HWM14` revision `54b6243` compiled separately by GNU Fortran 16.2
using `-O2 -ffp-contract=off`. Both programs used the same
[coefficient files](../THIRD_PARTY_NOTICES.md) and inputs rounded once to
the reference interface's binary32 precision. Seed 141231 generated the
randomized cases. The geographic rows below refer to the same 16,674 points.
The magnetic driver adds 2,555 distinct cases for a total of 19,229.

| Quantity | Median (m/s) | 99th percentile (m/s) | Maximum (m/s) | Worst ID | Above limit |
|---|---:|---:|---:|---:|---:|
| Quiet geographic | 0.000001409 | 0.000007110 | 0.000015103 | 13057 | 0 |
| Geographic disturbance | 0.000014711 | 0.000226419 | 0.000471172 | 10828 | 0 |
| Total geographic | 0.000014909 | 0.000227697 | 0.000462153 | 10828 | 0 |
| Magnetic disturbance | 0.000008695 | 0.000178660 | 0.000383485 | 17140 | 0 |

The original 105 geographic and 55 magnetic profiles also have independent
checks against the rounded tables. The maxima against those three-decimal
values were 0.000529 and 0.000526 m/s respectively. Rounded comparisons
include the rounding in the stored answers.

## Extended UT regression

In the reference local-time sweep, UT can exceed 24 hours. The seasonal
quiet terms use the supplied day. The anti-solar calculation uses the
fractional day including the full UT offset. The previous implementation
wrapped UT before computing that fractional day and its reference test also
wrapped the input. The fixture now preserves the original offset.

| Total geographic population | Cases | Maximum at `6c40dce` (m/s) | Maximum after correction (m/s) |
|---|---:|---:|---:|
| Ordinary UT | 10,000 | 0.000404305 | 0.000404305 |
| 24 to 36 hours | 2,500 | 0.970282 | 0.000462153 |
| −12 to 0 hours | 2,500 | 0.670345 | 0.000374076 |
| Original geographic driver inputs | 105 | 0.109301 | 0.000177882 |

For example, input 51 uses YYDDD 95075, 97,800 s, 125 km, 45° N, 70° W
and ap 30. The reference eastward wind is −36.615978 m/s. Before the fix
the port gave −36.725280 m/s. It now gives −36.615965 m/s. Reproduce
extended offsets through the compatibility API. The typed interface takes
a normalized UT day and seconds of day.

## Vertical wind derivatives at 200 km

The HWM14.123114 quiet-wind model uses a cubic spline **through 200 km**
geodetic altitude. Above that height it switches to an exponential with a
60 km scale height. The coefficient file leaves a small offset between the
two limiting winds. The disturbance taper is smooth here, so the same
offset appears with or without disturbance.

For each wind component, let Δ be the difference between the final two
quiet control levels (level 28 minus level 29, counting from zero). At the
join, the weights of the earlier levels and their first derivatives vanish.
The remaining weights are `w` and `1 − w`. Applying the cubic spline recurrence
to the file's knots at 200 km gives basis values `(25/76, 185/304, 1/16)`
and derivatives `(−3/152, 41/3040, 1/160)` per km. Dotting each vector with
`(1, 0.55399061, 0.15962441)` gives the lower limit and its slope. Above the
join, `w = 0.67605634 exp(−(z − 200)/60)` for height z in km.

| Coefficient | Below or at 200 km | Limit from above | Upper minus lower |
|---|---:|---:|---:|
| w | 2569014083/3800000000 | 0.67605634 | 2.36842105 × 10⁻⁹ |
| dw/dz (km⁻¹) | −85633803/7600000000 | −0.67605634/60 | −8.77192982 × 10⁻¹² |

Multiplying the last column by Δ gives the signed differences in component
value and slope. On day 132 at 12:34:56.5 UT, 8.4° N, 0° longitude, the
upper limit minus the value at 200 km is **−2.84690 × 10⁻⁸ m/s north** and
**−1.82116 × 10⁻⁸ m/s east**, a magnitude of **3.37957 × 10⁻⁸ m/s**.
This is a property of the tabulated model at this site. A centered
difference across the join includes the offset divided by twice the
displacement. For a local derivative at the join, specify a side and
estimate its slope using samples on that side only.

The [vertical transition test](../tests/test_vertical_transition.cpp)
recovers Δ from quiet winds at 230 and 260 km. It independently extrapolates
each side from four samples at 10 m and 20 m spacing, checks which branch
owns exactly 200 km and its next representable neighbor, and checks
the slopes including the disturbance taper. It repeats the measurement
at 197 and 203 km as smooth controls, in quiet conditions and with three-hour
ap 300. Run it with `ctest -R hwm14_vertical_transition --output-on-failure`
from the configured build directory.

## Reproduce and interpret the tests

Use the [validation instructions](../validation/README.md) to generate
`summary.json` and `comparison.csv`. Archive both with the code revision.
The report identifies the toolchains, source and coefficient hashes and
worst cases. Strict floating point is on by default. Compiler changes and
math libraries can affect the last digits. Recheck the limit after changing
the floating-point configuration.

The default CTest suite exercises the rounded tables, consistency across
the antimeridian, poles, spline and taper transitions, activity selection
and profile equivalence. With validation enabled, offline CI regenerates
the rounded tables, verifies the data and runs the full C++ corpus.
Comparing every case with a separately built reference requires supplying
the local Fortran checkout explicitly.
