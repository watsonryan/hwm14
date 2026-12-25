/**
 * @file hwm_bin_loader.hpp
 * @brief Vertical spline and spectral coefficient layout of the HWM14 quiet wind model.
 * @author Watson
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <array>
#include <vector>

#include "hwm14/error.hpp"
#include "hwm14/result.hpp"

namespace hwm14::detail {

/// @brief Quiet wind model dimensions, altitude knots and packed spectral coefficients.
/// @details The stream supplies nlev - p coefficient columns. The arrays retain
/// the Fortran indexing extents, with zeroes in unused trailing columns.
/// Model initialization splits the packed wind coefficients into east and north components.
struct HwmBinHeader {
  std::int32_t nbf{};                ///< Number of basis functions allocated per level.
  std::int32_t maxs{};               ///< Maximum seasonal harmonic order.
  std::int32_t maxm{};               ///< Stationary wave order limit in the file header.
  std::int32_t maxl{};               ///< Maximum migrating tide order.
  std::int32_t maxn{};               ///< Maximum latitudinal harmonic degree.
  std::int32_t ncomp{};              ///< Number of spectral order entries per level.
  std::int32_t nlev{};               ///< Vertical dimension used to derive the knot and column counts.
  std::int32_t p{};                  ///< Polynomial degree of the vertical spline, three for HWM14.
  std::int32_t nnode{};              ///< Last zero-based knot index, equal to nlev + p.
  std::vector<double> vnode{};       ///< Altitude knots in km, including repeated endpoints.
  std::vector<std::int32_t> nb{};    ///< Active basis count at each level.
  std::vector<std::int32_t> order{}; ///< Spectral orders with ncomp contiguous entries per level.
  std::vector<double> mparm{};       ///< Packed wind coefficients with nbf contiguous entries per level.
  std::array<double, 5> e1{};        ///< Projection onto the third weight at the upper transition.
  std::array<double, 5> e2{};        ///< Projection onto the fourth weight at the upper transition.
};

/// @brief Read the quiet wind stream and check its basis, spline and fitted coefficients.
/// @param[in] path Path to the little-endian `hwm123114.bin` file.
/// @return The complete HWM14.123114 layout or a file error identifying the failed input.
[[nodiscard]] Result<HwmBinHeader, Error> LoadHwmBinHeader(const std::filesystem::path& path);

}  // namespace hwm14::detail
