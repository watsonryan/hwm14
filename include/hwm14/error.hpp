/**
 * @file error.hpp
 * @brief Structured compatibility errors for coefficient loading and wind evaluation.
 * @author Watson
 */
#pragma once

#include <string>
#include <string_view>

namespace hwm14 {

/// @brief Error categories for the compatibility API. Typed calls use Status.
enum class ErrorCode {
  kNone,                ///< Default category for an empty Error.
  kInvalidInput,        ///< An input is invalid or a legacy call used a moved-from model.
  kDataPathNotFound,    ///< No complete set of files was found in the permitted directories.
  kDataFileOpenFailed,  ///< A filesystem query or file open failed.
  kDataFileParseFailed, ///< Coefficient file contents do not match the supported layout.
  kNotImplemented,      ///< Reserved for an unavailable operation.
  kNumericalError,      ///< Computed winds include a nonfinite value.
};

/// @brief Diagnostic returned in the failure alternative of a compatibility Result.
struct Error {
  ErrorCode code{ErrorCode::kNone}; ///< Machine-readable category.
  std::string message{};            ///< Human-readable summary.
  std::string detail{};             ///< Additional context such as a filename, when available.
  std::string location{};           ///< Name of the reporting operation, when available.
};

/**
 * @brief Convert a compatibility error code to a diagnostic token.
 * @param[in] code Machine-readable failure category.
 * @return A lowercase token such as @c invalid_input or @c unknown for unrecognized codes.
 */
[[nodiscard]] std::string_view ToString(ErrorCode code);

/**
 * @brief Format a compatibility error for display.
 * @param[in] error Diagnostic returned by a library operation.
 * @return Code and message, followed by any nonempty detail and location fields.
 */
[[nodiscard]] std::string FormatError(const Error& error);

/**
 * @brief Build an owned diagnostic for a failed operation.
 * @param[in] code Failure category.
 * @param[in] message Human-readable summary.
 * @param[in] detail Optional context, such as an offending file path.
 * @param[in] location Optional name of the operation reporting the failure.
 * @return An Error containing the supplied fields.
 */
[[nodiscard]] Error MakeError(ErrorCode code, std::string message, std::string detail = {}, std::string location = {});

} // namespace hwm14
