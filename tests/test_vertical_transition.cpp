/**
 * @file test_vertical_transition.cpp
 * @brief Resolve the HWM14.123114 quiet-wind branch change at 200 km in both geographic components.
 * @author Watson
 */
#include "hwm14/hwm14.hpp"

#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>

namespace {
/// @brief One-sided continuation to a target altitude, in m/s and (m/s)/km.
struct Limit {
  double value; ///< Wind component at the end of the branch.
  double slope; ///< Derivative with respect to increasing altitude.
};

/// @brief Extrapolate a cubic through four samples strictly on one side of the target.
/// @param[in] wind Wind component as a function of geodetic altitude in km.
/// @param[in] z Target altitude in km.
/// @param[in] h Signed spacing in km, positive for the upper branch.
/// @return Value and slope without evaluating the potentially ambiguous point itself.
Limit extrapolate(const auto& wind, double z, double h) {
  const double a = wind(z + h), b = wind(z + 2 * h), c = wind(z + 3 * h), d = wind(z + 4 * h);
  return {4 * a - 6 * b + 4 * c - d, (-26 * a + 57 * b - 42 * c + 11 * d) / (6 * h)};
}
} // namespace

/// @brief Check the knot convention, signed jump, slopes and smooth controls for quiet and disturbed winds.
/// @return Zero on success, nonzero if data loading or a transition check fails.
int main() {
  using namespace hwm14;
  const auto model = Model::load(std::filesystem::path(HWM14_SOURCE_DIR) / "testdata");
  if (!model)
    return 1;

  // 11 May 2024, 12:34:56.5 UT, 8.4 degrees north on the prime meridian.
  const Query site{132, 45296.5, 200., 8.4, 0., QuietOnly{}};
  const auto quiet = model->prepare_profile(site);
  if (!quiet)
    return 2;

  for (auto component : {&Winds::meridional_mps, &Winds::zonal_mps}) {
    // Recover the difference between the last two control levels far from the knot.
    // The two upper weights are w and 1-w, with w = 0.67605634 exp(-(z-200)/60).
    const double contrast = (quiet->evaluate(230.).value().*component - quiet->evaluate(260.).value().*component) /
                            (0.67605634 * (std::exp(-0.5) - std::exp(-1.)));
    // Independent endpoint weights from the distributed coefficients, derived in docs/numerical_fidelity.md.
    const double jump = contrast * (9. / 3800000000.);
    // Guard against a degenerate projection masking a missing transition.
    const double expected_jump = component == &Winds::meridional_mps ? -2.8469044e-8 : -1.8211562e-8;
    if (std::abs(jump - expected_jump) > 2e-12) {
      std::cerr << "Projected jump " << jump << " m/s, expected " << expected_jump << " m/s\n";
      return 3;
    }
    const double lower_slope = contrast * (-85633803. / 7600000000.);
    const double upper_slope = contrast * (-0.67605634 / 60.);

    for (bool disturbed : {false, true}) {
      const auto wind = [&](double z) {
        auto q = site;
        if (disturbed)
          q.activity = ThreeHourAp{300};
        q.altitude_km = z;
        return model->evaluate(q).value().*component;
      };
      // The 125 km logistic taper is smooth across the quiet-wind transition.
      const double disturbance = wind(200.) - quiet->evaluate(200.).value().*component;
      const double taper_slope = disturbance / (4. * (1. + std::exp(75. / 4.)));
      for (double z : {197., 200., 203.}) {
        const double expected = z == 200. ? jump : 0.;
        for (double h : {0.01, 0.02}) {
          const auto lo = extrapolate(wind, z, -h), hi = extrapolate(wind, z, h);
          const bool values = std::abs(lo.value - wind(z)) < 2e-12 &&
                              std::abs(hi.value - wind(std::nextafter(z, z + h))) < 2e-12 &&
                              std::abs(hi.value - lo.value - expected) < 2e-12;
          const bool slopes = z == 200. ? std::abs(lo.slope - lower_slope - taper_slope) < 2e-10 &&
                                              std::abs(hi.slope - upper_slope - taper_slope) < 2e-10
                                        : std::abs(hi.slope - lo.slope) < 2e-10;
          if (!values || !slopes) {
            std::cerr << std::setprecision(14) << (component == &Winds::meridional_mps ? "north" : "east")
                      << " disturbed=" << disturbed << " height_km=" << z << " step_km=" << h
                      << " jump_mps=" << hi.value - lo.value << " expected_mps=" << expected
                      << " center_minus_lower_mps=" << wind(z) - lo.value << " slopes_mps_per_km=" << lo.slope << ','
                      << hi.slope << '\n';
            return 4;
          }
        }
      }
    }
  }
}
