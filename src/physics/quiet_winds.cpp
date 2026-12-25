/**
 * @file quiet_winds.cpp
 * @brief Evaluate HWM14 quiet winds from seasonal, stationary-wave and migrating-tide harmonics.
 * @author Watson
 * @details All 30 control levels share one angular basis. A point evaluation projects only
 *          the levels used by the vertical interpolation. Preparing a profile projects every
 *          level once so subsequent altitude queries need only the vertical calculation.
 */
#include "model_data.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

namespace hwm14::detail {
namespace {
constexpr double kQwmScaleHeightKm = 60.0; ///< E-folding distance in km for the upper quiet-wind continuation.

/// @brief Locate the knot span containing the geodetic altitude by binary search.
/// @param[in] n Last admissible span index.
/// @param[in] p Spline degree and first admissible span index.
/// @param[in] u Geodetic altitude in km, at least the value of knot p.
/// @param[in] V Validated nondecreasing altitude knots in km through index n + 1.
/// @return Index of the left-inclusive, right-exclusive span, capped at n above the last interval.
int FindSpan(int n, int p, double u, const std::vector<double>& V) {
  if (u >= V[static_cast<std::size_t>(n + 1)]) {
    return n;
  }
  int low = p;
  int high = n + 1;
  int mid = (low + high) / 2;
  while (u < V[static_cast<std::size_t>(mid)] || u >= V[static_cast<std::size_t>(mid + 1)]) {
    if (u < V[static_cast<std::size_t>(mid)]) {
      high = mid;
    } else {
      low = mid;
    }
    mid = (low + high) / 2;
  }
  return mid;
}

/**
 * @brief Evaluate one vertical B-spline basis function with the reference endpoint rules.
 * @param[in] p Spline degree, fixed at three by the HWM14 loader.
 * @param[in] m Index of the final knot, including repeated endpoint knots.
 * @param[in] V Validated altitude knot vector in km.
 * @param[in] i Zero-based basis index in [0, m - p - 1].
 * @param[in] u Geodetic altitude in km.
 * @return Dimensionless weight, zero outside the support of the requested basis function.
 */
double BSpline(int p, int m, const std::vector<double>& V, int i, double u) {
  if (i == 0 && u == V[0]) {
    return 1.0;
  }
  if (i == (m - p - 1) && u == V[static_cast<std::size_t>(m)]) {
    return 1.0;
  }
  if (u < V[static_cast<std::size_t>(i)] || u >= V[static_cast<std::size_t>(i + p + 1)]) {
    return 0.0;
  }

  // The HWM14 loader admits only cubic splines.
  std::array<double, 5> N{};
  for (int j = 0; j <= p; ++j) {
    if (u >= V[static_cast<std::size_t>(i + j)] && u < V[static_cast<std::size_t>(i + j + 1)]) {
      N[static_cast<std::size_t>(j)] = 1.0;
    }
  }

  for (int k = 1; k <= p; ++k) {
    double saved = 0.0;
    if (N[0] != 0.0) {
      saved = ((u - V[static_cast<std::size_t>(i)]) * N[0]) /
              (V[static_cast<std::size_t>(i + k)] - V[static_cast<std::size_t>(i)]);
    }
    for (int j = 0; j <= p - k; ++j) {
      const double vleft = V[static_cast<std::size_t>(i + j + 1)];
      const double vright = V[static_cast<std::size_t>(i + j + k + 1)];
      if (N[static_cast<std::size_t>(j + 1)] == 0.0) {
        N[static_cast<std::size_t>(j)] = saved;
        saved = 0.0;
      } else {
        const double temp = N[static_cast<std::size_t>(j + 1)] / (vright - vleft);
        N[static_cast<std::size_t>(j)] = saved + (vright - u) * temp;
        saved = (u - vleft) * temp;
      }
    }
  }

  return N[0];
}

/**
 * @brief Select four consecutive control levels and their vertical interpolation weights.
 * @param[in] alt Geodetic altitude in [0, 5000] km.
 * @param[in] hwm Validated HWM14.123114 knots and upper transition coefficients.
 * @param[out] wght Dimensionless weights in increasing control-level order.
 * @param[out] iz First zero-based control-level index, capped at 26.
 * @details For the final group of levels the last two weights combine the transition
 *          vectors with spline terms through knot nlev - 2 (200 km in this release).
 *          Above that altitude the same vectors combine an exponential and a constant.
 */
void VertWght(double alt, const detail::HwmBinHeader& hwm, std::array<double, 4>& wght, int& iz) {
  const int p = hwm.p;
  const int nnode = hwm.nnode;
  const int nlev = hwm.nlev;

  iz = FindSpan(nnode - p - 1, p, alt, hwm.vnode) - p;
  iz = std::min(iz, 26);

  wght[0] = BSpline(p, nnode, hwm.vnode, iz, alt);
  wght[1] = BSpline(p, nnode, hwm.vnode, iz + 1, alt);
  if (iz <= 25) {
    wght[2] = BSpline(p, nnode, hwm.vnode, iz + 2, alt);
    wght[3] = BSpline(p, nnode, hwm.vnode, iz + 3, alt);
    return;
  }

  std::array<double, 5> we{};
  const double alttns = hwm.vnode[static_cast<std::size_t>(nlev - 2)];
  if (alt > alttns) {
    we[3] = std::exp(-(alt - alttns) / kQwmScaleHeightKm);
    we[4] = 1.0;
  } else {
    we[0] = BSpline(p, nnode, hwm.vnode, iz + 2, alt);
    we[1] = BSpline(p, nnode, hwm.vnode, iz + 3, alt);
    we[2] = BSpline(p, nnode, hwm.vnode, iz + 4, alt);
  }

  wght[2] = std::inner_product(we.begin(), we.end(), hwm.e1.begin(), 0.0);
  wght[3] = std::inner_product(we.begin(), we.end(), hwm.e2.begin(), 0.0);
}

/**
 * @brief Build the common quiet-wind basis for one time and horizontal position.
 * @param[in] impl Prepared geographic harmonic factors and verified spectral orders.
 * @param[in] in Date, UT offset in seconds and geodetic angles in degrees.
 * @return The 800 dimensionless terms in the packing used by every coefficient column.
 * @details The seasonal angle uses a 365.25-day period. Stationary waves use east
 *          longitude, while migrating tides use solar local time derived from UT and
 *          longitude. Preserve the reference multiplication order when combining terms.
 */
QuietBasis AngularBasis(const Parameters& impl, const Inputs& in) {
  const auto& order = impl.hwm.order;
  GeoHarmonics gpbar{}, gvbar{}, gwbar{};
  const double theta = (90.0 - in.geodetic_lat_deg) * kDeg2Rad;
  impl.alf.Basis(impl.hwm.maxn, impl.maxo, theta, gpbar, gvbar, gwbar);

  const double year_angle = (in.yyddd % 1000) * kTwoPi / 365.25;
  std::array<double, 3> season_cos{}, season_sin{};
  for (int s = 1; s <= impl.hwm.maxs; ++s) {
    season_cos[s] = std::cos(s * year_angle);
    season_sin[s] = std::sin(s * year_angle);
  }

  QuietBasis basis{};
  std::size_t i = 0;
  std::array<double, 9> latitude{};
  for (int n = 1; n <= order[1]; ++n) {
    latitude[n] = std::sin(n * theta);
    basis[i++] = -latitude[n];
    basis[i++] = latitude[n];
  }
  for (int s = 1; s <= order[0]; ++s) {
    for (int n = 1; n <= order[1]; ++n) {
      const double c = latitude[n] * season_cos[s];
      const double t = latitude[n] * season_sin[s];
      basis[i++] = -c;
      basis[i++] = t;
      basis[i++] = c;
      basis[i++] = -t;
    }
  }

  const auto append_waves = [&](double angle, int modes, int seasons, int degrees) {
    for (int m = 1; m <= modes; ++m) {
      const double cm = std::cos(m * angle);
      const double sm = std::sin(m * angle);
      const auto append = [&](int n, double factor) {
        const auto index = Idx2(n, m, impl.maxo);
        const double v = gvbar[index];
        const double w = gwbar[index];
        basis[i++] = -v * cm * factor;
        basis[i++] = v * sm * factor;
        basis[i++] = -w * sm * factor;
        basis[i++] = -w * cm * factor;
      };
      for (int n = m; n <= degrees; ++n)
        append(n, 1.0);
      for (int s = 1; s <= seasons; ++s) {
        for (int n = m; n <= degrees; ++n) {
          append(n, season_cos[s]);
          append(n, season_sin[s]);
        }
      }
    }
  };
  append_waves(in.geodetic_lon_deg * kDeg2Rad, order[2], order[3], order[4]);
  const double stl = std::fmod(in.ut_seconds / 3600.0 + in.geodetic_lon_deg / 15.0 + 48.0, 24.0);
  append_waves(stl * kTwoPi / 24.0, order[5], order[6], order[7]);
  assert(i == basis.size());
  return basis;
}

/// @brief Contract one control level's northward and eastward columns with the angular basis.
/// @param[in] impl Prepared quiet-wind coefficients with the parity permutation applied.
/// @param[in] basis Angular terms for the requested time and horizontal position.
/// @param[in] level Zero-based control-level index in [0, 29].
/// @return Geographic north and east amplitudes in m/s for vertical interpolation.
Winds ProjectLevel(const Parameters& impl, const QuietBasis& basis, std::size_t level) {
  const auto offset = level * basis.size();
  return {std::inner_product(basis.begin(), basis.end(), impl.tparm.data() + offset, 0.0),
          std::inner_product(basis.begin(), basis.end(), impl.hwm.mparm.data() + offset, 0.0)};
}

/**
 * @brief Accumulate quiet winds from control levels with nonzero weights.
 * @tparam Level Callable returning the wind amplitudes for a zero-based control-level index.
 * @param[in] impl Prepared parameters supplying the vertical interpolation coefficients.
 * @param[in] altitude_km Geodetic altitude in [0, 5000] km.
 * @param[in] level Computes one level on demand or retrieves it from a prepared profile.
 * @return Geographic north and east quiet winds in m/s at the requested altitude.
 */
template <class Level> Winds Interpolate(const Parameters& impl, double altitude_km, Level level) {
  std::array<double, 4> weights{};
  int first = 0;
  VertWght(altitude_km, impl.hwm, weights, first);
  Winds out{};
  for (std::size_t i = 0; i < weights.size(); ++i) {
    if (weights[i] == 0.0)
      continue;
    const auto w = level(first + i);
    out.meridional_mps += weights[i] * w.meridional_mps;
    out.zonal_mps += weights[i] * w.zonal_mps;
  }
  return out;
}
} // namespace

Winds QuietWinds(const Parameters& impl, const Inputs& in) {
  const auto basis = AngularBasis(impl, in);
  return Interpolate(impl, in.altitude_km, [&](std::size_t level) { return ProjectLevel(impl, basis, level); });
}

QuietLevels PrepareQuietLevels(const Parameters& impl, const Inputs& in) {
  const auto basis = AngularBasis(impl, in);
  QuietLevels levels{};
  for (std::size_t i = 0; i < levels.size(); ++i)
    levels[i] = ProjectLevel(impl, basis, i);
  return levels;
}

Winds InterpolateQuiet(const Parameters& impl, const QuietLevels& levels, double altitude_km) {
  return Interpolate(impl, altitude_km, [&](std::size_t level) { return levels[level]; });
}

} // namespace hwm14::detail
