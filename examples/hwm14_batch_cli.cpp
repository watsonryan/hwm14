/**
 * @file hwm14_batch_cli.cpp
 * @brief Demonstrate batched geographic queries with caller-owned input and output arrays.
 * @author Watson
 */
#include <array>
#include <hwm14/hwm14.hpp>
#include <iostream>

/// @brief Print each row index and its north and east winds in m/s for eight synthetic observations.
/// @param[in] argc Two arguments including the program name.
/// @param[in] argv Program name and directory containing all three coefficient files.
/// @return Zero on success, 1 for usage, 2 for a load failure or 3 for a failed batch.
int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: hwm14_batch_cli <data_dir>\n";
    return 1;
  }
  const auto model = hwm14::Model::load(argv[1]);
  if (!model) {
    std::cerr << model.error().path << ' ' << model.error().message << '\n';
    return 2;
  }
  std::array<hwm14::Query, 8> queries{};
  std::array<hwm14::Winds, 8> winds{};
  for (std::size_t i = 0; i < queries.size(); ++i) {
    queries[i] = {.day_of_year = 1 + static_cast<int>(i) * 10,
                  .ut_seconds = i * 3000.0,
                  .altitude_km = 150.0 + 20.0 * i,
                  .latitude_deg = -60.0 + 15.0 * i,
                  .longitude_deg = -170.0 + 40.0 * i,
                  .activity = hwm14::ThreeHourAp{30}};
  }
  const auto result = model->evaluate_batch(queries, winds);
  if (!result) {
    std::cerr << hwm14::status_to_string(result.error().status);
    if (result.error().index)
      std::cerr << " at row " << *result.error().index;
    std::cerr << '\n';
    return 3;
  }
  for (std::size_t i = 0; i < winds.size(); ++i)
    std::cout << i << ',' << winds[i].north_mps() << ',' << winds[i].east_mps() << '\n';
}
