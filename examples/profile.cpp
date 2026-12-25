/**
 * @file profile.cpp
 * @brief Prepare a vertical wind profile once and sample it at 25 km intervals.
 * @author Watson
 */
#include <hwm14/hwm14.hpp>
#include <iostream>

/// @brief Write altitude and both wind components as CSV from 0 through 400 km.
/// @param[in] argc Two arguments including the program name.
/// @param[in] argv Program name and directory containing all three coefficient files.
/// @return Zero on success or a distinct code for usage, loading, profile creation or sampling errors.
int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: hwm14_profile_cli <data_dir>\n";
    return 1;
  }
  const auto model = hwm14::Model::load(argv[1]);
  if (!model) {
    std::cerr << model.error().path << ' ' << model.error().message << '\n';
    return 2;
  }
  const auto profile = model->prepare_profile({.day_of_year = 150,
                                               .ut_seconds = 43200,
                                               .latitude_deg = -45,
                                               .longitude_deg = -85,
                                               .activity = hwm14::ThreeHourAp{80}});
  if (!profile) {
    std::cerr << hwm14::status_to_string(profile.error()) << '\n';
    return 3;
  }
  std::cout << "altitude_km,north_mps,east_mps\n";
  for (int height = 0; height <= 400; height += 25) {
    const auto wind = profile->evaluate(height);
    if (!wind) {
      std::cerr << hwm14::status_to_string(wind.error()) << " at " << height << " km\n";
      return 4;
    }
    std::cout << height << ',' << wind->north_mps() << ',' << wind->east_mps() << '\n';
  }
}
