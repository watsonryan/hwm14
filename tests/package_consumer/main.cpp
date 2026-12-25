/**
 * @file main.cpp
 * @brief Exercise the C++23 library from independent installed and embedded consumer builds.
 * @author Watson
 */
#include <cmath>
#include <iostream>

#include "hwm14/hwm14.hpp"

#ifdef _MSVC_LANG
static_assert(_MSVC_LANG > 202002L);
#else
static_assert(__cplusplus > 202002L);
#endif

/// @brief Verify explicit coefficient loading and compare legacy, typed and prepared results at 250 km.
/// @param[in] argc Two arguments including the program name.
/// @param[in] argv Program name and directory containing all three coefficient files.
/// @return Zero for matching winds or a nonzero code identifying the failed contract.
int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "Expected a coefficient directory\n";
    return 1;
  }

  // The harness supplies an empty working directory and an explicit dataset.
  const auto missing = hwm14::Model::LoadWithSearchPaths({.allow_env_hwmpath = false});
  if (missing || missing.error().code != hwm14::ErrorCode::kDataPathNotFound) {
    std::cerr << "Unexpected default coefficient search result\n";
    return 2;
  }

  const auto model = hwm14::Model::LoadFromDirectory(argv[1]);
  if (!model) {
    std::cerr << hwm14::FormatError(model.error()) << '\n';
    return 3;
  }
  // Fortran height profile at 250 km in golden_profiles.csv.
  const auto wind = model.value().Evaluate({.yyddd = 95150,
                                            .ut_seconds = 43200.0,
                                            .altitude_km = 250.0,
                                            .geodetic_lat_deg = -45.0,
                                            .geodetic_lon_deg = -85.0,
                                            .ap3 = 80.0});
  if (!wind) {
    std::cerr << hwm14::FormatError(wind.error()) << '\n';
    return 4;
  }
  const auto [north, east] = wind.value();
  if (!(std::abs(north - 40.408) <= 0.001 && std::abs(east + 87.560) <= 0.001)) {
    std::cerr << "Unexpected north and east winds in m/s " << north << ", " << east << '\n';
    return 5;
  }

  const auto modern = hwm14::Model::load(argv[1]);
  if (!modern) {
    std::cerr << modern.error().message << '\n';
    return 6;
  }
  const hwm14::Query query{.day_of_year = 150,
                           .ut_seconds = 43200,
                           .altitude_km = 250,
                           .latitude_deg = -45,
                           .longitude_deg = -85,
                           .activity = hwm14::ThreeHourAp{80}};
  const auto result = modern->evaluate(query);
  if (!result || result->north_mps() != north || result->east_mps() != east) {
    std::cerr << "Modern and legacy evaluations disagree\n";
    return 7;
  }
  const auto profile = modern->prepare_profile(query);
  if (!profile || profile->evaluate(query.altitude_km) != result) {
    std::cerr << "Prepared profile disagrees with the scalar evaluation\n";
    return 8;
  }
  return 0;
}
