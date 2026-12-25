/**
 * @file driver.cpp
 * @brief Stream HWM14 winds at full precision for comparison with the Fortran reference driver.
 * @author Watson
 */
#include <hwm14/hwm14.hpp>

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>

namespace {

/// @brief Wind pair or structured error from the YYDDD interface.
using LegacyResult = hwm14::Result<hwm14::Winds, hwm14::Error>;

/// @brief Write north and east winds in m/s or describe the model error on standard error.
/// @param[in] result Legacy wind evaluation in m/s.
/// @return True if the model produced a value. The caller checks the output stream separately.
bool emit(const LegacyResult& result) {
  if (!result) {
    std::cerr << hwm14::FormatError(result.error()) << '\n';
    return false;
  }
  std::cout << result.value().meridional_mps << ' ' << result.value().zonal_mps;
  return true;
}

/// @brief Check exact agreement for observations shared by the modern and legacy interfaces.
/// @param[in] model Loaded model that produced the legacy result.
/// @param[in] in Six reference fields. A date of -1 selects magnetic local time, latitude and Kp.
/// @param[in] result Successful legacy evaluation for the same observation.
/// @return True on agreement or when a legacy-only date, time or activity value skips comparison.
bool check_typed(const hwm14::Model& model, const hwm14::Inputs& in, const LegacyResult& result) {
  if (in.yyddd == -1) {
    auto magnetic = model.magnetic_disturbance({in.ut_seconds, in.geodetic_lat_deg, in.ap3});
    return magnetic && *magnetic == result.value();
  }
  const int day = in.yyddd % 1000;
  if (day == 0 || in.ut_seconds < 0 || in.ut_seconds >= 86400 || in.ap3 > 400) {
    return true;
  }
  hwm14::Query query{day, in.ut_seconds, in.altitude_km, in.geodetic_lat_deg, in.geodetic_lon_deg,
                     hwm14::ThreeHourAp{in.ap3}};
  if (in.ap3 < 0) {
    query.activity = hwm14::QuietOnly{};
  }
  auto winds = model.evaluate(query);
  return winds && *winds == result.value();
}

}  // namespace

/// @brief Read six fields per line and emit quiet, disturbance and total winds or one magnetic pair.
/// @param[in] argc Argument count including the program name.
/// @param[in] argv Program name and optional --version flag to print the build configuration.
/// @return EXIT_SUCCESS for complete output or EXIT_FAILURE on an input, model, comparison or output error.
int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--version") {
    std::cout << HWM14_PARITY_BUILD << '\n';
    return EXIT_SUCCESS;
  }

  auto loaded = hwm14::Model::LoadFromDirectory(".");
  if (!loaded) {
    std::cerr << hwm14::FormatError(loaded.error()) << '\n';
    return EXIT_FAILURE;
  }

  const auto& model = loaded.value();
  std::cout << std::setprecision(std::numeric_limits<double>::max_digits10);
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream row(line);
    hwm14::Inputs in{};
    if (!(row >> in.yyddd >> in.ut_seconds >> in.altitude_km >> in.geodetic_lat_deg >>
          in.geodetic_lon_deg >> in.ap3) || !(row >> std::ws).eof()) {
      std::cerr << "Invalid parity input " << line << '\n';
      return EXIT_FAILURE;
    }
    if (in.yyddd != -1) {
      if (!emit(model.QuietWinds(in))) {
        return EXIT_FAILURE;
      }
      std::cout << ' ';
      if (!emit(model.DisturbanceWindsGeo(in))) {
        return EXIT_FAILURE;
      }
      std::cout << ' ';
    }
    const auto result = in.yyddd == -1
                            ? model.DisturbanceWindsMag(in.ut_seconds, in.geodetic_lat_deg, in.ap3)
                            : model.Evaluate(in);
    if (!emit(result) || !check_typed(model, in, result)) {
      std::cerr << "Evaluation failed or APIs disagree at " << line << '\n';
      return EXIT_FAILURE;
    }
    std::cout << '\n';
  }
  return std::cin.eof() && std::cout ? EXIT_SUCCESS : EXIT_FAILURE;
}
