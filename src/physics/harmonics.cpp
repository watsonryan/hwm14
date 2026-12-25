/**
 * @file harmonics.cpp
 * @brief Evaluate the HWM14 associated Legendre recurrences for scalar and vector harmonics.
 * @author Watson
 * @details The normalization follows the reference INITALF and ALFBASIS routines. The
 *          recurrence advances by degree at fixed order. Only the scalar zonal harmonics
 *          use the order-zero coefficients directly.
 */
#include "harmonics.hpp"
#include <cmath>

namespace hwm14::detail {
void AlfState::Init(int nmax, int mmax) {
  nmax0 = nmax;
  mmax0 = mmax;
  anm.assign(static_cast<std::size_t>(nmax0 + 1) * static_cast<std::size_t>(mmax0 + 1), 0.0);
  bnm.assign(static_cast<std::size_t>(nmax0 + 1) * static_cast<std::size_t>(mmax0 + 1), 0.0);
  dnm.assign(static_cast<std::size_t>(nmax0 + 1) * static_cast<std::size_t>(mmax0 + 1), 0.0);
  cm.assign(static_cast<std::size_t>(mmax0 + 1), 0.0);
  en.assign(static_cast<std::size_t>(nmax0 + 1), 0.0);
  marr.assign(static_cast<std::size_t>(mmax0 + 1), 0.0);
  narr.assign(static_cast<std::size_t>(nmax0 + 1), 0.0);

  for (int n = 1; n <= nmax0; ++n) {
    narr[static_cast<std::size_t>(n)] = static_cast<double>(n);
    en[static_cast<std::size_t>(n)] = std::sqrt(static_cast<double>(n * (n + 1)));
    anm[Idx2(n, 0, mmax0)] =
        std::sqrt(static_cast<double>((2 * n - 1) * (2 * n + 1))) / narr[static_cast<std::size_t>(n)];
    bnm[Idx2(n, 0, mmax0)] =
        std::sqrt(static_cast<double>((2 * n + 1) * (n - 1) * (n - 1)) / static_cast<double>(2 * n - 3)) /
        narr[static_cast<std::size_t>(n)];
  }

  for (int m = 1; m <= mmax0; ++m) {
    marr[static_cast<std::size_t>(m)] = static_cast<double>(m);
    cm[static_cast<std::size_t>(m)] =
        std::sqrt(static_cast<double>(2 * m + 1) / static_cast<double>(2 * m * m * (m + 1)));
    for (int n = m + 1; n <= nmax0; ++n) {
      anm[Idx2(n, m, mmax0)] = std::sqrt(static_cast<double>((2 * n - 1) * (2 * n + 1) * (n - 1)) /
                                         static_cast<double>((n - m) * (n + m) * (n + 1)));
      bnm[Idx2(n, m, mmax0)] =
          std::sqrt(static_cast<double>((2 * n + 1) * (n + m - 1) * (n - m - 1) * (n - 2) * (n - 1)) /
                    static_cast<double>((n - m) * (n + m) * (2 * n - 3) * n * (n + 1)));
      dnm[Idx2(n, m, mmax0)] = std::sqrt(static_cast<double>((n - m) * (n + m) * (2 * n + 1) * (n - 1)) /
                                         static_cast<double>((2 * n - 1) * (n + 1)));
    }
  }
}

void AlfState::Basis(int nmax, int mmax, double theta, std::span<double> P, std::span<double> V,
                     std::span<double> W) const {

  // Keep the reference's binary64 approximation to 1/sqrt(2) for the degree-zero seed.
  constexpr double p00 = 0.70710678118654746;
  P[Idx2(0, 0, mmax)] = p00;
  const double x = std::cos(theta);
  const double y = std::sin(theta);

  for (int m = 1; m <= mmax; ++m) {
    W[Idx2(m, m, mmax)] = cm[static_cast<std::size_t>(m)] * P[Idx2(m - 1, m - 1, mmax)];
    P[Idx2(m, m, mmax)] = y * en[static_cast<std::size_t>(m)] * W[Idx2(m, m, mmax)];
    for (int n = m + 1; n <= nmax; ++n) {
      W[Idx2(n, m, mmax)] = Anm(n, m) * x * W[Idx2(n - 1, m, mmax)] - Bnm(n, m) * W[Idx2(n - 2, m, mmax)];
      P[Idx2(n, m, mmax)] = y * en[static_cast<std::size_t>(n)] * W[Idx2(n, m, mmax)];
      V[Idx2(n, m, mmax)] =
          narr[static_cast<std::size_t>(n)] * x * W[Idx2(n, m, mmax)] - Dnm(n, m) * W[Idx2(n - 1, m, mmax)];
      // Apply the order multiplier only after the last recurrence that needs the unscaled entry.
      W[Idx2(n - 2, m, mmax)] = marr[static_cast<std::size_t>(m)] * W[Idx2(n - 2, m, mmax)];
    }
    W[Idx2(nmax - 1, m, mmax)] = marr[static_cast<std::size_t>(m)] * W[Idx2(nmax - 1, m, mmax)];
    W[Idx2(nmax, m, mmax)] = marr[static_cast<std::size_t>(m)] * W[Idx2(nmax, m, mmax)];
    V[Idx2(m, m, mmax)] = x * W[Idx2(m, m, mmax)];
  }

  if (nmax >= 1) {
    P[Idx2(1, 0, mmax)] = Anm(1, 0) * x * P[Idx2(0, 0, mmax)];
    if (mmax >= 1) {
      V[Idx2(1, 0, mmax)] = -P[Idx2(1, 1, mmax)];
    }
  }
  for (int n = 2; n <= nmax; ++n) {
    P[Idx2(n, 0, mmax)] = Anm(n, 0) * x * P[Idx2(n - 1, 0, mmax)] - Bnm(n, 0) * P[Idx2(n - 2, 0, mmax)];
    if (mmax >= 1) {
      V[Idx2(n, 0, mmax)] = -P[Idx2(n, 1, mmax)];
    }
  }
}

} // namespace hwm14::detail
