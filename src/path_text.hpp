/**
 * @file path_text.hpp
 * @brief Preserve coefficient paths across the legacy and typed load-error interfaces.
 * @author Watson
 */
#pragma once

#include <filesystem>
#include <string>

namespace hwm14::detail {

/// @brief Encode a native path for the legacy error detail field.
/// @param[in] path Directory or coefficient file associated with a load failure.
/// @return UTF-8 bytes on Windows or the original native path bytes on POSIX.
inline std::string PathText(const std::filesystem::path& path) {
#ifdef _WIN32
  const auto bytes = path.u8string();
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
#else
  return path.native();
#endif
}

/// @brief Restore a native path for the structured model load error.
/// @param[in] text Path bytes produced by PathText().
/// @return The filesystem path represented by the legacy error detail.
inline std::filesystem::path FromPathText(const std::string& text) {
#ifdef _WIN32
  return std::filesystem::path(std::u8string(text.begin(), text.end()));
#else
  return std::filesystem::path(text);
#endif
}

} // namespace hwm14::detail
