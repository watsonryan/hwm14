/**
 * @file hwm14_cli.cpp
 * @brief Evaluate a single legacy YYDDD observation with optional three-hour ap.
 * @author Watson
 */
#include <cstdlib>
#include <iostream>
#include <sstream>

#include "hwm14/hwm14.hpp"
#include "hwm14/logging.hpp"

namespace {
/// @brief Parse one numeric argument and reject trailing characters.
/// @tparam T Stream-extractable numeric type.
/// @param[in] text Null-terminated command-line argument.
/// @param[out] value Parsed number, usable only on success.
/// @return True if the conversion consumed the entire argument.
template <typename T> bool Parse(const char* text, T& value) {
  std::istringstream stream(text);
  return (stream >> value) && stream.eof();
}
} // namespace

/// @brief Print geographic winds in m/s, selecting quiet winds when the ap argument is absent.
/// @param[in] argc Seven arguments including the program name, or eight when ap is supplied.
/// @param[in] argv Program name, data directory, YYDDD, UT seconds, altitude in km,
///             latitude and longitude in degrees, and optional three-hour ap.
/// @return EXIT_SUCCESS on valid output or EXIT_FAILURE on a usage, loading or evaluation error.
int main(int argc, char** argv) {
  const auto log = hwm14::MakeStderrLogSink();

  if (argc != 7 && argc != 8) {
    hwm14::Log(log, hwm14::LogLevel::kError,
               "usage: hwm14_cli <data_dir> <yyddd> <ut_seconds> <alt_km> <glat_deg> <glon_deg> [ap3]");
    return EXIT_FAILURE;
  }

  auto model = hwm14::Model::LoadFromDirectory(argv[1]);
  if (!model) {
    hwm14::LogError(log, "model load failed", model.error());
    return EXIT_FAILURE;
  }

  hwm14::Inputs in{};
  in.ap3 = -1.0; // Preserve quiet-only behavior when ap3 is omitted.
  if (!Parse(argv[2], in.yyddd) || !Parse(argv[3], in.ut_seconds) || !Parse(argv[4], in.altitude_km) ||
      !Parse(argv[5], in.geodetic_lat_deg) || !Parse(argv[6], in.geodetic_lon_deg) ||
      (argc == 8 && !Parse(argv[7], in.ap3))) {
    hwm14::Log(log, hwm14::LogLevel::kError, "invalid numeric argument");
    return EXIT_FAILURE;
  }

  auto out = model.value().Evaluate(in);
  if (!out) {
    hwm14::LogError(log, "evaluate failed", out.error());
    return EXIT_FAILURE;
  }

  std::cout << "meridional_mps=" << out.value().meridional_mps << "\n";
  std::cout << "zonal_mps=" << out.value().zonal_mps << "\n";
  return EXIT_SUCCESS;
}
