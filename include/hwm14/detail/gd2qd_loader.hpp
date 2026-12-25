/**
 * @file gd2qd_loader.hpp
 * @brief Spherical harmonic representation of the geographic to quasi-dipole transformation.
 * @author Watson
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "hwm14/error.hpp"
#include "hwm14/result.hpp"

namespace hwm14::detail {

/// @brief Fixed reference surface and spherical harmonics used to compute quasi-dipole coordinates.
struct Gd2qdData {
  std::int32_t nmax{};              ///< Maximum spherical harmonic degree.
  std::int32_t mmax{};              ///< Maximum spherical harmonic order.
  std::int32_t nterm{};             ///< Number of expansion coefficients per Cartesian axis.
  float epoch{};                    ///< Reference epoch of the fitted magnetic field in decimal years.
  float alt{};                      ///< Reference altitude of the transform in km.
  std::vector<double> coeff_flat{}; ///< Three consecutive columns of nterm coefficients for X, Y and Z.
};

/// @brief Read the transform fitted at epoch 1994.0 and altitude 250 km.
/// @param[in] path Path to the little-endian `gd2qd.dat` file.
/// @return The validated transform, or a file error for unreadable or incompatible data.
[[nodiscard]] Result<Gd2qdData, Error> LoadGd2qdData(const std::filesystem::path& path);

}  // namespace hwm14::detail
