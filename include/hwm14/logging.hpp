/**
 * @file logging.hpp
 * @brief Optional application logging callbacks for HWM14 diagnostics.
 * @author Watson
 */
#pragma once

#include <functional>
#include <iostream>
#include <string>
#include <string_view>

#include "hwm14/error.hpp"

namespace hwm14 {

/** @brief Log severity levels. */
enum class LogLevel {
  kDebug, ///< Diagnostic details for troubleshooting.
  kInfo,  ///< Normal progress or status information.
  kWarn,  ///< A condition the application can recover from.
  kError, ///< Failure of the requested operation.
};

/**
 * @brief Format a severity level.
 * @param[in] level Severity attached to a log message.
 * @return A lowercase level name or @c unknown for an unrecognized value.
 */
[[nodiscard]] inline std::string_view ToString(LogLevel level) {
  switch (level) {
  case LogLevel::kDebug:
    return "debug";
  case LogLevel::kInfo:
    return "info";
  case LogLevel::kWarn:
    return "warn";
  case LogLevel::kError:
    return "error";
  }
  return "unknown";
}

/**
 * @brief Application callback accepting a severity and a borrowed message.
 * @note Copy the message during the call if the sink needs it later.
 */
using LogSink = std::function<void(LogLevel, std::string_view)>;

/**
 * @brief Create a sink suitable for command-line examples.
 * @return A callback that writes the level and message to standard error.
 */
[[nodiscard]] inline LogSink MakeStderrLogSink() {
  return
      [](LogLevel level, std::string_view message) { std::cerr << "[" << ToString(level) << "] " << message << "\n"; };
}

/**
 * @brief Send one message to a configured sink.
 * @param[in] sink Destination callback. An empty callback discards the message.
 * @param[in] level Severity of this event.
 * @param[in] message Text borrowed for the duration of the callback.
 */
inline void Log(LogSink sink, LogLevel level, std::string_view message) {
  if (sink) {
    sink(level, message);
  }
}

/**
 * @brief Send a compatibility diagnostic at LogLevel::kError.
 * @param[in] sink Destination callback. An empty callback skips formatting.
 * @param[in] context Text identifying the operation that failed.
 * @param[in] error Diagnostic to format with FormatError().
 */
inline void LogError(LogSink sink, std::string_view context, const Error& error) {
  if (!sink) {
    return;
  }
  std::string line;
  line.reserve(context.size() + 2 + error.message.size() + error.detail.size() + error.location.size() + 64);
  line.append(context.data(), context.size());
  line.append(": ");
  line.append(FormatError(error));
  sink(LogLevel::kError, line);
}

} // namespace hwm14
