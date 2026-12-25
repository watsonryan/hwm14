# Astroforces wind integration check

This optional, standalone project exercises the real CelesTrak CSV provider
and wind adapter in a local Astroforces checkout. It links the installed
HWM14 library. It keeps the adapter's spherical position conversion fixed to
isolate the weather input and compares Earth-fixed wind vectors. No network
access or full Astroforces build is needed.

From the HWM14 repository after the README install steps, run

```sh
cmake -S tests/astroforces -B build/adapter -G Ninja \
  -DCMAKE_PREFIX_PATH="$PWD/build/prefix" \
  -DASTROFORCES_SOURCE_DIR="$PWD/../astroforces" -DHWM14_DATA_DIR="$PWD/testdata"
cmake --build build/adapter
ctest --test-dir build/adapter -V --no-tests=error
```

The fixture holds daily Ap at 20 and changes current three-hour ap from
100 to 7 at 03:00 UTC on 2024-01-01. It checks midnight and both sides of the
transition at 65° N, 0° E and 400 km. Each vector must agree with direct
evaluation using the current ap to within 1e-8 m/s. This tolerance measures
the adapter's input mapping and component rotation with the same library.

At Astroforces revision `76ff83e` this check **fails**. The adapter sends
`weather.ap` (daily Ap) into `Inputs::ap3`. For CelesTrak weather use
`weather.ap_3h_current`, including a valid zero. The largest difference in
this example is 50.65 m/s. With that correction in an isolated checkout the
largest difference was below 2e-14 m/s. This test remains separate from
HWM14's own suite because its outcome depends on the downstream revision.
