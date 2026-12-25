/**
 * @file test_data_paths_smoke.cpp
 * @brief Check explicit resolution of the source coefficient directory.
 * @author Watson
 */
#include <cstdlib>
#include <filesystem>

#include "hwm14/data_paths.hpp"

/// @brief Resolve all three runtime files through the data directory in the options.
/// @return EXIT_SUCCESS when the complete dataset resolves or EXIT_FAILURE otherwise.
int main() {
  hwm14::Options options{};
  options.data_dir = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata";
  const auto paths = hwm14::ResolveDataPaths(options);
  if (!paths) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
