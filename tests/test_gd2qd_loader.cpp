/**
 * @file test_gd2qd_loader.cpp
 * @brief Check the geographic to quasi-dipole transform data in gd2qd.dat.
 * @author Watson
 */
#include <filesystem>

#include "hwm14/detail/gd2qd_loader.hpp"

/// @brief Verify the harmonic dimensions, 1994 epoch, 250 km reference altitude and first coefficient.
/// @return Zero for the expected transform or a nonzero code identifying an incorrect field or failed load.
int main() {
  const auto path = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata" / "gd2qd.dat";
  const auto d = hwm14::detail::LoadGd2qdData(path);
  if (!d) {
    return 1;
  }

  if (d.value().nmax != 8 || d.value().mmax != 4 || d.value().nterm != 61) {
    return 2;
  }

  if (d.value().coeff_flat.size() != static_cast<std::size_t>(d.value().nterm) * 3U) {
    return 3;
  }
  if (d.value().epoch != 1994.0F || d.value().alt != 250.0F || d.value().coeff_flat.front() != 0.032460630123098966) {
    return 4;
  }

  return 0;
}
