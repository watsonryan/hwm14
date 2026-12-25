/**
 * @file types.hpp
 * @brief Wind components and compatibility types for legacy geographic queries and loading.
 * @author Watson
 */
#pragma once

#include <filesystem>

namespace hwm14 {

/**
 * @brief Legacy geographic inputs using the Fortran date and activity conventions.
 * @details Day zero and UT offsets outside one day are retained for reference
 *          profiles. For ordinary observations prefer Query.
 */
struct Inputs {
  int yyddd{};               ///< Nonnegative YYDDD code. The last three digits give day 0 through 366.
  double ut_seconds{};       ///< Finite UT seconds relative to the start of the supplied day.
  double altitude_km{};      ///< Geodetic altitude in [0, 5000] km.
  double geodetic_lat_deg{}; ///< Geodetic latitude in degrees north, [−90, 90].
  double geodetic_lon_deg{}; ///< Finite longitude in degrees east.
  double ap3{};              ///< Current three-hour ap. Negative selects quiet winds. Zero includes disturbance.
};

/**
 * @brief Horizontal wind in m/s in the frame selected by the evaluation method.
 * @details Geographic calls return local geodetic components. Direct magnetic
 *          disturbance calls return quasi-dipole components.
 */
struct Winds {
  double meridional_mps{}; ///< Meridional velocity, positive northward.
  double zonal_mps{};      ///< Zonal velocity, positive eastward.

  /**
   * @brief Read the signed meridional wind.
   * @return Northward component in m/s. Negative values indicate southward flow.
   */
  [[nodiscard]] constexpr double north_mps() const noexcept {
    return meridional_mps;
  }

  /**
   * @brief Read the signed zonal wind.
   * @return Eastward component in m/s. Negative values indicate westward flow.
   */
  [[nodiscard]] constexpr double east_mps() const noexcept {
    return zonal_mps;
  }

  /**
   * @brief Compare the two stored components exactly, without applying a tolerance.
   * @param[in] other Wind pair expressed in the same frame.
   * @return True if both corresponding components compare equal.
   */
  constexpr bool operator==(const Winds& other) const = default;
};

/** @brief Compatibility settings for Model::LoadWithSearchPaths(). */
struct Options {
  bool strict_fp{true};             ///< Ignored. Configure HWM14_STRICT_FP at build time.
  bool enable_cache{false};         ///< Ignored. Use Model::prepare_profile() for vertical sweeps.
  bool allow_env_hwmpath{true};     ///< Allow the directory search to consult the HWMPATH environment variable.
  std::filesystem::path data_dir{}; ///< Nonempty override disables the remaining search locations.
};

} // namespace hwm14
