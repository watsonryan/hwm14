# Design notes

The package has one compiled target, `hwm14::hwm14`. Its public declarations
are under `include/hwm14`. The installation excludes `detail/` and kernel
headers. Each direction below corresponds to a source boundary a maintainer
can test independently.

## Loading and ownership

1. `src/data_paths.cpp` resolves all three files in a single directory.
   Explicit loads are deterministic. The legacy search is opt-in.
2. `src/*_loader.cpp` and `detail/fortran_unformatted.hpp` read the
   little-endian stream and sequential records into owned storage. The
   readers validate the HWM14.123114 dimensions, record markers where
   present, basis orders, knots, selector bounds and finite values. Support
   for a different layout needs separate validation. Structural checks alone
   cannot detect an arbitrary change to a finite coefficient.
3. `src/physics/coefficients.cpp` prepares the north and east coefficient
   columns and the recurrence tables used by `harmonics.cpp`. The model
   publishes a shared pointer to const parameters only after all steps succeed.
4. `src/model.cpp` validates inputs and provides the typed and compatibility
   interfaces. Both enter the same physics kernels. The library performs no
   file I/O during evaluation.

## Geographic evaluation

`quiet_winds.cpp` builds one 800-term angular basis per query. The basis
combines seasonal terms, stationary waves and migrating tides. The 30
coefficient columns have identical spectral orders. A single point projects
only the active levels and applies the vertical spline and upper transition.
The summation order within each projection is intentional.

For disturbed winds, `coordinates.cpp` uses the quasi-dipole expansion,
transforms the anti-solar position into magnetic local time, and rotates the
resulting disturbance back to geographic north and east. `disturbance.cpp`
interpolates ap to Kp and evaluates DWM07B. The Kp basis and latitude
weight saturate at 8. The geographic scale is a logistic taper with midpoint
125 km and width 4 km in the supported dataset. The direct magnetic call
bypasses that taper and the geographic transformations.

A prepared profile stores all 30 quiet projections, the unscaled geographic
disturbance and a shared reference to the immutable parameters. A height
query repeats only vertical interpolation, taper and addition. There is no
mutable last-query cache.

## Deliberate boundaries

The application supplies UT, geodetic coordinates and current weather. It
also selects the data directory, handles missing observations and transforms
winds into its own frames. These choices are exercised in separate
[integration tests](../tests/combined/README.md). The library has no runtime
dependency on a weather service, coordinate library, Fortran or Python.

For numerical changes, compare both components of each calculation against
[the reference](numerical_fidelity.md). For interface changes, run the
installed consumer, the embedded build and [the concurrency checks](thread_safety_and_performance.md).
