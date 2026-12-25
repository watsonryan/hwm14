/**
 * @file time_utils.hpp
 * @brief Decode legacy HWM dates and reduce UT offsets for periodic calculations.
 * @author Watson
 */
#pragma once

#include <cstdint>

#include "hwm14/error.hpp"
#include "hwm14/result.hpp"

namespace hwm14::detail {

/// @brief Components of a nonnegative legacy YYDDD date.
struct DecodedYyddd {
  std::int32_t yy{};          ///< Year prefix retained for compatibility. The wind model ignores it.
  std::int32_t day_of_year{}; ///< Final three digits, including day zero used by the reference profiles.
};

/// @brief Separate the year prefix from the day without applying calendar leap-year rules.
/// @param[in] yyddd Legacy date encoded as 1000 times the year prefix plus the day.
/// @return Decoded fields or an invalid-input error for a negative code or a day above 366.
[[nodiscard]] Result<DecodedYyddd, Error> DecodeYyddd(std::int32_t yyddd);

/// @brief Reduce a UT offset modulo a nominal 86,400-second day.
/// @details Use only for periodic quantities. The anti-solar position in the
/// disturbance model needs the original offset to preserve the fractional day.
/// @param[in] ut_seconds Signed UT offset from the start of the reference day in seconds.
/// @return Wrapped seconds of day for finite inputs, or the original nonfinite input.
[[nodiscard]] double NormalizeUtSeconds(double ut_seconds);

}  // namespace hwm14::detail
