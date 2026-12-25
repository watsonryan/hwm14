/**
 * @file input.hpp
 * @brief Geographic and quasi-dipole queries with explicit geomagnetic activity.
 * @author Watson
 */
#pragma once

#include <limits>
#include <variant>

namespace hwm14 {

/// @brief Select the quiet wind model and omit the disturbance calculation.
struct QuietOnly {};

/**
 * @brief Current three-hour ap from the UT interval containing the observation.
 *
 * For a record ordered from midnight, select the zero-based bin given by
 * the integer part of UT seconds divided by 10,800. Daily Ap is a different
 * quantity. A zero bin is valid and still requests a disturbance.
 */
struct ThreeHourAp {
  double value{std::numeric_limits<double>::quiet_NaN()}; ///< Current ap in [0, 400]. An unset value is invalid.
};

/// @brief Explicit choice of total or quiet winds. Default construction leaves ap unset.
using GeomagneticActivity = std::variant<ThreeHourAp, QuietOnly>;

/**
 * @brief A geographic wind observation at one geodetic position and UT epoch.
 *
 * Model::evaluate() requires all fields. Missing coordinates cannot silently
 * select zero. The caller handles calendar rollover and leap years. The accepted
 * altitude interval is a numerical limit and implies no observational accuracy.
 * @see Model::prepare_profile() for queries that omit the altitude.
 */
struct Query {
  int day_of_year{};                                              ///< One-based day of year in [1, 366].
  double ut_seconds{std::numeric_limits<double>::quiet_NaN()};    ///< UT seconds since midnight in [0, 86400).
  double altitude_km{std::numeric_limits<double>::quiet_NaN()};   ///< Geodetic altitude in [0, 5000] km.
  double latitude_deg{std::numeric_limits<double>::quiet_NaN()};  ///< Geodetic latitude in degrees north, [−90, 90].
  double longitude_deg{std::numeric_limits<double>::quiet_NaN()}; ///< Longitude in degrees east, [−180, 360].
  GeomagneticActivity activity{};                                 ///< Current ThreeHourAp or explicit QuietOnly.
};

/**
 * @brief Direct DWM07B input for a magnetic disturbance without a geographic height taper.
 * @see Model::magnetic_disturbance()
 */
struct MagneticQuery {
  double local_time_hours{std::numeric_limits<double>::quiet_NaN()}; ///< Finite magnetic local time, modulo 24 hours.
  double latitude_deg{std::numeric_limits<double>::quiet_NaN()};     ///< Quasi-dipole latitude in degrees, [−90, 90].
  double kp{std::numeric_limits<double>::quiet_NaN()};               ///< Current three-hour Kp in [0, 9].
};

} // namespace hwm14
