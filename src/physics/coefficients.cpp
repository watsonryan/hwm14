/**
 * @file coefficients.cpp
 * @brief Prepare the harmonic factors and component coefficients shared by HWM14 evaluations.
 * @author Watson
 */
#include "model_data.hpp"

#include <algorithm>
#include <cmath>

namespace hwm14::detail {
namespace {

/**
 * @brief Apply the reference parity permutation to one quiet-wind control level.
 * @param[in] order Validated spectral orders. The first two entries specify seasonal order and zonal degree.
 * @param[in,out] east Packed 800-term column on entry, eastward coefficients on exit.
 * @param[in,out] north Zero-filled 800-term column on entry, northward coefficients on exit.
 * @pre The two columns are disjoint. All levels share the HWM14.123114 packing verified by the loader.
 * @details Zonal-mean terms move between components with a sign change. Wave and tide quartets
 *          retain their eastward coefficients and supply a signed permutation for the northward wind.
 */
void ParityColumn(std::span<const std::int32_t> order, std::span<double> east, std::span<double> north) {
  const int seasons = order[0];
  const int degrees = order[1];
  std::size_t i = 0;
  // Zonal mean pairs followed by seasonal cosine/sine quartets.
  for (int n = 0; n < degrees; ++n, i += 2) {
    north[i + 1] = -std::exchange(east[i + 1], 0.0);
  }
  for (int n = 0; n < seasons * degrees; ++n, i += 4) {
    north[i + 2] = -std::exchange(east[i + 2], 0.0);
    north[i + 3] = -std::exchange(east[i + 3], 0.0);
  }
  // Both stationary waves and migrating tides have the same four-term rotation.
  for (; i < east.size(); i += 4) {
    north[i] = east[i + 2];
    north[i + 1] = east[i + 3];
    north[i + 2] = -east[i];
    north[i + 3] = -east[i + 1];
  }
}

} // namespace

void PrepareCoefficients(Parameters& impl) {
  impl.maxo = std::max({impl.hwm.maxs, impl.hwm.maxm, impl.hwm.maxl});
  impl.alf.Init(std::max({impl.hwm.maxn, impl.gd2qd.nmax, impl.dwm.nmax}),
                std::max({impl.maxo, impl.gd2qd.mmax, impl.dwm.mmax}));

  for (int n = 0; n <= impl.gd2qd.nmax; ++n) {
    impl.normadj[n] = std::sqrt(static_cast<double>(n * (n + 1)));
  }

  impl.tparm.assign(impl.hwm.mparm.size(), 0.0);
  const auto count = static_cast<std::size_t>(impl.hwm.nbf);
  for (std::size_t i = 0; i < std::tuple_size_v<QuietLevels>; ++i) {
    ParityColumn(impl.hwm.order, std::span(impl.hwm.mparm).subspan(i * count, count),
                 std::span(impl.tparm).subspan(i * count, count));
  }
}

} // namespace hwm14::detail
