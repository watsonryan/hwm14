/**
 * @file hwm_bin_loader.cpp
 * @brief Verify the vertical spline and spectral layout of the HWM14.123114 quiet wind stream.
 * @author Watson
 */

#include "hwm14/detail/hwm_bin_loader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <span>
#include <utility>

#include "hwm14/detail/fortran_unformatted.hpp"
#include "path_text.hpp"

namespace hwm14::detail {
namespace {

/// @brief Cubic spline knots in km, with repeated endpoints and a transition at 200 km.
constexpr std::array<double, 37> kKnots{0,     0,   0,   0,   5,   10,  15,  20,  25,  30,  35,  40,  45,
                                        50,    55,  60,  65,  70,  75,  80,  85,  90,  95,  100, 105, 110,
                                        117.5, 130, 140, 155, 170, 200, 250, 350, 350, 350, 350};
/// @brief Spectral orders shared by all 30 levels of the 800-term quiet wind expansion.
/// @details The first two entries describe the zonal mean. The next two triples
/// specify mode, season and degree limits for stationary waves and migrating tides.
/// The last entry is reserved and must be zero.
constexpr std::array<std::int32_t, 9> kOrder{2, 8, 2, 2, 8, 3, 2, 8, 0};

} // namespace

Result<HwmBinHeader, Error> LoadHwmBinHeader(const std::filesystem::path& path) {
  using Load = Result<HwmBinHeader, Error>;
  std::ifstream in(path, std::ios::binary);
  if (!in.is_open()) {
    return Load::Err(
        MakeError(ErrorCode::kDataFileOpenFailed, "failed to open hwm123114.bin", PathText(path), "LoadHwmBinHeader"));
  }
  const auto invalid = [&](const char* reason) {
    return Load::Err(MakeError(ErrorCode::kDataFileParseFailed, reason, PathText(path), "LoadHwmBinHeader"));
  };

  HwmBinHeader h;
  if (!ReadFields(in, h.nbf, h.maxs, h.maxm, h.maxl, h.maxn, h.ncomp, h.nlev, h.p)) {
    return invalid("invalid HWM14 header");
  }
  if (h.nbf != 800 || h.maxs != 2 || h.maxm != 4 || h.maxl != 3 || h.maxn != 8 || h.ncomp != 9 || h.nlev != 33 ||
      h.p != 3) {
    return invalid("unsupported HWM14 layout");
  }
  h.nnode = h.nlev + h.p;
  h.vnode.resize(kKnots.size());
  if (!ReadArray(in, std::span(h.vnode)) || !std::ranges::equal(h.vnode, kKnots)) {
    return invalid("invalid HWM14 knots");
  }

  const auto nbf = static_cast<std::size_t>(h.nbf);
  const auto levels = static_cast<std::size_t>(h.nlev - h.p);
  h.nb.resize(h.vnode.size());
  h.order.resize(kOrder.size() * h.vnode.size());
  h.mparm.resize(nbf * static_cast<std::size_t>(h.nlev + 1));
  const auto finite = [](double c) { return std::isfinite(c); };
  for (std::size_t i = 0; i < levels; ++i) {
    auto order = std::span(h.order).subspan(i * kOrder.size(), kOrder.size());
    if (!ReadArray(in, order) || !ReadFields(in, h.nb[i]) || !std::ranges::equal(order, kOrder) || h.nb[i] != h.nbf) {
      return invalid("invalid HWM14 level basis");
    }
    auto column = std::span(h.mparm).subspan(i * nbf, nbf);
    if (!ReadArray(in, column) || !std::ranges::all_of(column, finite)) {
      return invalid("invalid HWM14 coefficient column");
    }
  }

  if (!ReadArray(in, std::span(h.e1)) || !ReadArray(in, std::span(h.e2)) || !std::ranges::all_of(h.e1, finite) ||
      !std::ranges::all_of(h.e2, finite)) {
    return invalid("invalid HWM14 transition vectors");
  }
  if (!AtEndOfFile(in))
    return invalid("unexpected data after HWM14 transition vectors");
  return Load::Ok(std::move(h));
}

} // namespace hwm14::detail
