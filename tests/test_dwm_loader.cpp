/**
 * @file test_dwm_loader.cpp
 * @brief Check the disturbance coefficient layout in dwm07b104i.dat.
 * @author Watson
 */
#include <filesystem>

#include "hwm14/detail/dwm_loader.hpp"

/// @brief Verify degree, order, term counts, transition width and selected decoded values.
/// @return Zero for the expected dataset or a nonzero code identifying the failed parse or layout check.
int main() {
  const auto path = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata" / "dwm07b104i.dat";
  const auto d = hwm14::detail::LoadDwmData(path);
  if (!d) {
    return 1;
  }

  if (d.value().nterm != 300 || d.value().mmax != 3 || d.value().nmax != 10) {
    return 2;
  }
  if (d.value().termarr_flat.size() != static_cast<std::size_t>(d.value().nterm) * 3U) {
    return 3;
  }
  if (d.value().coeff.size() != static_cast<std::size_t>(d.value().nterm)) {
    return 4;
  }
  if (d.value().twidth != 4.0F || d.value().termarr_flat[2] != 999 ||
      d.value().coeff.front() != 0.046224743127822876F) {
    return 5;
  }

  return 0;
}
