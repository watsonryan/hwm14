/**
 * @file status.hpp
 * @brief Failure categories and context for checked model loading and evaluation.
 * @author Watson
 */
#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace hwm14 {

/// @brief Failure reported in the error alternative of a typed result.
enum class Status {
  NotInitialized, ///< The model or profile has been moved from.
  InvalidInput,   ///< A required input is missing, outside its range or a batch size differs.
  DataNotFound,   ///< A directory was omitted or a required regular file was missing.
  DataReadError,  ///< Inspecting or opening a data file failed.
  InvalidData,    ///< The file contents failed format or coefficient checks.
  NumericalError  ///< A computed projection or wind component was nonfinite.
};

/**
 * @brief Get a diagnostic name without allocating a string.
 * @param[in] status Failure category returned by a typed API call.
 * @return The enumerator name or @c UnknownStatus for an unrecognized value.
 */
[[nodiscard]] constexpr std::string_view status_to_string(Status status) noexcept {
  switch (status) {
  case Status::NotInitialized:
    return "NotInitialized";
  case Status::InvalidInput:
    return "InvalidInput";
  case Status::DataNotFound:
    return "DataNotFound";
  case Status::DataReadError:
    return "DataReadError";
  case Status::InvalidData:
    return "InvalidData";
  case Status::NumericalError:
    return "NumericalError";
  }
  return "UnknownStatus";
}

/// @brief Failure while locating, opening or decoding a coefficient set.
struct LoadError {
  Status status;              ///< Machine-readable data failure.
  std::filesystem::path path; ///< Requested directory or the specific file that failed.
  std::string message;        ///< Diagnostic explaining which operation or check failed.
};

/// @brief First failure in Model::evaluate_batch(). Earlier rows remain valid.
struct BatchError {
  Status status;                    ///< Cause of the failure.
  std::optional<std::size_t> index; ///< Zero-based failed row, empty if no rows were processed due to a batch error.
};

} // namespace hwm14
