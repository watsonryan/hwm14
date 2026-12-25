/**
 * @file test_hwm_bin_loader.cpp
 * @brief Check quiet-wind binary metadata and coefficient ordering in hwm123114.bin.
 * @author Watson
 */
#include <cstdlib>
#include <filesystem>

#include "hwm14/detail/hwm_bin_loader.hpp"

/// @brief Verify basis dimensions, spline knots, parameter array sizes and upper transition coefficients.
/// @return EXIT_SUCCESS for the reference layout or EXIT_FAILURE for a parse error or discrepancy.
int main() {
  const auto p = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata" / "hwm123114.bin";
  const auto r = hwm14::detail::LoadHwmBinHeader(p);
  if (!r) {
    return EXIT_FAILURE;
  }
  const auto& h = r.value();
  if (h.nbf != 800 || h.maxs != 2 || h.maxm != 4 || h.maxl != 3 || h.maxn != 8 || h.ncomp != 9 || h.nlev != 33 ||
      h.p != 3 || h.nnode != 36) {
    return EXIT_FAILURE;
  }
  if (h.vnode.size() != 37) {
    return EXIT_FAILURE;
  }
  if (h.vnode[4] != 5.0 || h.vnode[5] != 10.0 || h.vnode[6] != 15.0 || h.vnode[7] != 20.0) {
    return EXIT_FAILURE;
  }
  if (h.nb.size() != 37 || h.order.size() != static_cast<std::size_t>(h.ncomp) * 37U ||
      h.mparm.size() != static_cast<std::size_t>(h.nbf) * 34U) {
    return EXIT_FAILURE;
  }
  if (h.mparm.front() != 0.5863076028349119 || h.e1[3] != 0.67605634 || h.e2[3] != -0.67605634) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
