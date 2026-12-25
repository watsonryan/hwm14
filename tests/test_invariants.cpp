/**
 * @file test_invariants.cpp
 * @brief Check wind continuity, periodic coordinates and disturbance limits at geographic boundaries.
 * @author Watson
 */
#include "hwm14/hwm14.hpp"

#include <cmath>
#include <iostream>

namespace {
/// @brief Compare two wind vectors component by component.
/// @param[in] a First wind vector in m/s.
/// @param[in] b Second wind vector in the same frame.
/// @param[in] tolerance Maximum absolute difference in m/s for each component.
/// @return True if both component differences satisfy the tolerance.
bool near(hwm14::Winds a, hwm14::Winds b, double tolerance = 1e-9) {
  return std::abs(a.north_mps() - b.north_mps()) <= tolerance && std::abs(a.east_mps() - b.east_mps()) <= tolerance;
}
} // namespace
/// @brief Exercise extended UT, equivalent longitudes, altitude knots, the 125 km transition and Kp saturation.
/// @return Zero when every invariant holds or a nonzero code identifying the failed property.
int main() {
  using namespace hwm14;
  const auto loaded = Model::load(std::filesystem::path(HWM14_SOURCE_DIR) / "testdata");
  if (!loaded)
    return 1;
  const auto& model = *loaded;
  Inputs in{95075, 97800, 125, 45, -70, 30};
  const auto local = model.Evaluate(in);
  if (!local || !near(local.value(), {-27.048179626464844, -36.6159782409668}, .001))
    return 2;
  auto wrapped = in;
  wrapped.ut_seconds -= 86400;
  if (!near(model.QuietWinds(wrapped).value(), model.QuietWinds(in).value()) ||
      near(local.value(), model.Evaluate(wrapped).value(), .05))
    return 3;

  for (double lat : {-90., -60., 0., 60., 90.}) {
    Query q{366, 86399, 400, lat, -180, ThreeHourAp{400}};
    auto west = model.evaluate(q);
    q.longitude_deg = 180;
    auto east = model.evaluate(q);
    if (!east || !west || !near(*east, *west))
      return 4;
    q.longitude_deg = 0;
    const auto prime = model.evaluate(q);
    q.longitude_deg = 360;
    const auto periodic = model.evaluate(q);
    if (!prime || !periodic || !near(*prime, *periodic))
      return 8;
    // The geographic disturbance is half its asymptotic value at the 125 km transition.
    Inputs point{366, 86399, 125, lat, 180, 400};
    const auto half = model.DisturbanceWindsGeo(point).value();
    point.altitude_km = 1000;
    if (!near(model.DisturbanceWindsGeo(point).value(), {2 * half.north_mps(), 2 * half.east_mps()}))
      return 5;
    if (model.magnetic_disturbance({12, lat, 8}) != model.magnetic_disturbance({12, lat, 9}))
      return 6;
    for (double knot : {5., 110., 117.5, 125., 130., 140., 155., 170., 200., 250., 350.}) {
      q.altitude_km = knot - 1e-7;
      const auto below = model.evaluate(q);
      q.altitude_km = knot + 1e-7;
      const auto above = model.evaluate(q);
      if (!below || !above || !near(*below, *above, .0001)) {
        std::cerr << "discontinuity at " << knot << " km, latitude " << lat << '\n';
        return 7;
      }
    }
  }
}
