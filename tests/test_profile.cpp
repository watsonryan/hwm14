/**
 * @file test_profile.cpp
 * @brief Check prepared vertical profiles against independent point evaluations over seeded geographic cases.
 * @author Watson
 */
#include "hwm14/hwm14.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <random>

/// @brief Evaluate moved profiles after the original model expires, including altitude boundaries and spline knots.
/// @return Zero for exact agreement or a nonzero code for a lifetime, validation or numerical failure.
int main() {
  using namespace hwm14;
  const auto path = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata";
  const auto model = Model::load(path);
  if (!model || model->prepare_profile({}))
    return 1;
  std::mt19937 rng(12345);
  for (int i = 0; i < 60; ++i) {
    Query q{.day_of_year = 1 + i * 6,
            .ut_seconds = double(rng() % 86400),
            .latitude_deg = double(rng() % 181) - 90,
            .longitude_deg = double(rng() % 361) - 180,
            .activity = ThreeHourAp{double(rng() % 401)}};
    if (i % 3 == 0)
      q.activity = QuietOnly{};
    // Profile must own its data, including after its originating model dies.
    auto profile = Model::load(path).value().prepare_profile(q);
    if (!profile || profile->evaluate(-.001) || profile->evaluate(5000.1) ||
        profile->evaluate(std::numeric_limits<double>::quiet_NaN()))
      return 2;
    auto copy = std::move(*profile);
    if (profile->evaluate(100))
      return 3;
    for (double z : {0.,   .001,    5.,      45.,   99.99,
                     100., 105.,    110.,    117.5, 125.,
                     130., 140.,    155.,    170.,  199.999,
                     200., 200.001, 249.999, 250.,  250.001,
                     350., 400.,    1000.,   5000., double(rng() % 500000) / 1000.}) {
      q.altitude_km = z;
      const auto one = model->evaluate(q);
      const auto prepared = copy.evaluate(z);
      if (!one || one != prepared) {
        std::cerr << "profile mismatch at case " << i << " altitude " << z << '\n';
        return 4;
      }
    }
  }
}
