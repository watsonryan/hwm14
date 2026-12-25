/**
 * @file sample.cpp
 * @brief Load HWM14 and evaluate one geographic wind query with the C++23 interface.
 * @author Watson
 */
#include <hwm14/hwm14.hpp>
#include <iostream>

/// @brief Print northward and eastward winds at 250 km on day 150 at 12 UT.
/// @param[in] argc Two arguments including the program name.
/// @param[in] argv Program name and directory containing all three coefficient files.
/// @return Zero on success, 1 for usage, 2 for a load failure or 3 for an invalid evaluation.
int main(int argc, char** argv) {
  if (argc != 2)
    return 1;
  const auto model = hwm14::Model::load(argv[1]);
  if (!model) {
    std::cerr << model.error().path << ' ' << model.error().message << '\n';
    return 2;
  }
  const hwm14::Query query{.day_of_year = 150,
                           .ut_seconds = 43200,
                           .altitude_km = 250,
                           .latitude_deg = -45,
                           .longitude_deg = -85,
                           .activity = hwm14::ThreeHourAp{80}};
  const auto wind = model->evaluate(query);
  if (!wind) {
    std::cerr << hwm14::status_to_string(wind.error()) << '\n';
    return 3;
  }
  std::cout << wind->north_mps() << " m/s north, " << wind->east_mps() << " m/s east\n";
}
