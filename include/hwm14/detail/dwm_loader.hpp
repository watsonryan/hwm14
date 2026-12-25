/**
 * @file dwm_loader.hpp
 * @brief DWM07B spectral terms and transition width for magnetic disturbance winds.
 * @author Watson
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "hwm14/error.hpp"
#include "hwm14/result.hpp"

namespace hwm14::detail {

/// @brief Coefficients and selectors for the disturbance wind expansion.
/// @details Term `i` uses the three consecutive selectors starting at offset `3*i`.
/// They select a vector spherical harmonic, a Kp spline weight and a latitude
/// weight. An index of 999 omits the corresponding factor.
struct DwmData {
  std::int32_t nterm{};                     ///< Number of fitted disturbance terms.
  std::int32_t mmax{};                      ///< Maximum harmonic order in magnetic local time.
  std::int32_t nmax{};                      ///< Maximum harmonic degree in magnetic latitude.
  std::vector<std::int32_t> termarr_flat{}; ///< Zero-based selectors in Fortran column order.
  std::vector<float> coeff{};               ///< One wind coefficient in m/s per term.
  float twidth{};                           ///< Width in degrees for latitude weighting and in km for height taper.
};

/// @brief Read the four sequential records of the DWM07B coefficient file.
/// @param[in] path Path to the little-endian `dwm07b104i.dat` file.
/// @return Validated terms and weights, or a file error identifying the failed input.
[[nodiscard]] Result<DwmData, Error> LoadDwmData(const std::filesystem::path& path);

}  // namespace hwm14::detail
