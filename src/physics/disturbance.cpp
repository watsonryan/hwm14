/**
 * @file disturbance.cpp
 * @brief Compute DWM07B wind perturbations in quasi-dipole coordinates.
 * @author Watson
 * @details The model combines 128 vector harmonics with three activity weights and
 *          one high-latitude mask. Each of the 300 fitted terms selects a subset
 *          of these factors. A selector of 999 omits the corresponding factor.
 */
#include "model_data.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace hwm14::detail {
namespace {
constexpr double kDtor = kPi / 180.0; ///< Radians per degree for magnetic latitude and local-time phase.
} // namespace

double Ap2Kp(double ap0) {
  // Preserve the reference single-precision knots. Each adjacent pair spans one third of a Kp unit.
  static constexpr std::array<float, 28> apgrid = {0.F,   2.F,   3.F,   4.F,   5.F,   6.F,   7.F,   9.F,  12.F, 15.F,
                                                   18.F,  22.F,  27.F,  32.F,  39.F,  48.F,  56.F,  67.F, 80.F, 94.F,
                                                   111.F, 132.F, 154.F, 179.F, 207.F, 236.F, 300.F, 400.F};
  static constexpr std::array<float, 28> kpgrid = {
      0.F / 3.F,  1.F / 3.F,  2.F / 3.F,  3.F / 3.F,  4.F / 3.F,  5.F / 3.F,  6.F / 3.F,
      7.F / 3.F,  8.F / 3.F,  9.F / 3.F,  10.F / 3.F, 11.F / 3.F, 12.F / 3.F, 13.F / 3.F,
      14.F / 3.F, 15.F / 3.F, 16.F / 3.F, 17.F / 3.F, 18.F / 3.F, 19.F / 3.F, 20.F / 3.F,
      21.F / 3.F, 22.F / 3.F, 23.F / 3.F, 24.F / 3.F, 25.F / 3.F, 26.F / 3.F, 27.F / 3.F};

  double ap = std::clamp(ap0, 0.0, 400.0);
  int i = 1;
  while (i < 28 && ap > static_cast<double>(apgrid[i])) {
    ++i;
  }
  if (i >= 28) {
    return static_cast<double>(kpgrid.back());
  }
  if (ap == static_cast<double>(apgrid[i])) {
    return static_cast<double>(kpgrid[i]);
  }
  const double a0 = static_cast<double>(apgrid[i - 1]);
  const double a1 = static_cast<double>(apgrid[i]);
  const double k0 = static_cast<double>(kpgrid[i - 1]);
  return k0 + (ap - a0) / (3.0 * (a1 - a0));
}

namespace {
/**
 * @brief Form the three activity weights used by the DWM07B coefficient selectors.
 * @param[in] kp Finite three-hour Kp, clipped to [0, 8] before evaluating the spline.
 * @param[out] out Dimensionless weights in the low, intermediate and high activity order.
 * @details The reference KPSPL3 recurrence combines the two outer basis functions
 *          at each end, leaving one central function. Kp values above 8 share the upper endpoint.
 */
void KpSpl3(double kp, std::array<double, 3>& out) {
  static constexpr std::array<double, 8> node = {-10.0, -8.0, 0.0, 2.0, 5.0, 8.0, 18.0, 20.0};
  double x = std::clamp(kp, 0.0, 8.0);
  std::array<double, 7> kpspl{};

  for (int i = 0; i <= 6; ++i) {
    if (x >= node[i] && x < node[i + 1]) {
      kpspl[i] = 1.0;
    }
  }
  for (int j = 2; j <= 3; ++j) {
    for (int i = 0; i <= 8 - j - 1; ++i) {
      kpspl[i] = kpspl[i] * (x - node[i]) / (node[i + j - 1] - node[i]) +
                 kpspl[i + 1] * (node[i + j] - x) / (node[i + j] - node[i + 1]);
    }
  }

  out[0] = kpspl[0] + kpspl[1];
  out[1] = kpspl[2];
  out[2] = kpspl[3] + kpspl[4];
}

/**
 * @brief Evaluate the smooth latitude mask for terms confined to high magnetic latitudes.
 * @param[in] mlat Quasi-dipole latitude in degrees, positive north.
 * @param[in] mlt Magnetic local time in hours.
 * @param[in] kp0 Three-hour Kp, clipped to [0, 8] for the boundary fit.
 * @param[in] twidth Positive transition width in degrees of magnetic latitude.
 * @return Dimensionless weight approaching one poleward of the fitted boundary
 *         and equal to one half on the boundary in either hemisphere.
 */
double LatWgt2(double mlat, double mlt, double kp0, double twidth) {
  static constexpr std::array<double, 6> coeff = {65.7633, -4.60256, -3.53915, -1.99971, -0.752193, 0.972388};

  const double mltrad = mlt * 15.0 * kDtor;
  const double sinmlt = std::sin(mltrad);
  const double cosmlt = std::cos(mltrad);
  const double kp = std::clamp(kp0, 0.0, 8.0);
  const double tlat =
      coeff[0] + coeff[1] * cosmlt + coeff[2] * sinmlt + kp * (coeff[3] + coeff[4] * cosmlt + coeff[5] * sinmlt);
  return 1.0 / (1.0 + std::exp(-(std::abs(mlat) - tlat) / twidth));
}
} // namespace

Winds MagneticWinds(const Parameters& impl, double mlt_h, double mlat_deg, double kp) {
  // Degree 0 through 10 and order 0 through 3 use a rectangular layout. Each vector term
  // below contributes a magnetic north component followed by a magnetic east component.
  std::array<double, 44> dpbar{}, dvbar{}, dwbar{};
  std::array<std::array<double, 2>, 4> mltterms{};
  std::array<std::array<double, 2>, 128> vshterms{};

  const double theta = (90.0 - mlat_deg) * kDtor;
  impl.alf.Basis(impl.dwm.nmax, impl.dwm.mmax, theta, dpbar, dvbar, dwbar);

  const double phi = mlt_h * kDtor * 15.0;
  for (int m = 0; m <= impl.dwm.mmax; ++m) {
    const double mphi = static_cast<double>(m) * phi;
    mltterms[m][0] = std::cos(mphi);
    mltterms[m][1] = std::sin(mphi);
  }

  int ivshterm = 0;
  for (int n = 1; n <= impl.dwm.nmax; ++n) {
    vshterms[ivshterm][0] = -dvbar[Idx2(n, 0, impl.dwm.mmax)] * mltterms[0][0];
    vshterms[ivshterm + 1][0] = dwbar[Idx2(n, 0, impl.dwm.mmax)] * mltterms[0][0];
    vshterms[ivshterm][1] = -vshterms[ivshterm + 1][0];
    vshterms[ivshterm + 1][1] = vshterms[ivshterm][0];
    ivshterm += 2;

    for (int m = 1; m <= impl.dwm.mmax; ++m) {
      if (m > n) {
        continue;
      }
      vshterms[ivshterm][0] = -dvbar[Idx2(n, m, impl.dwm.mmax)] * mltterms[m][0];
      vshterms[ivshterm + 1][0] = dvbar[Idx2(n, m, impl.dwm.mmax)] * mltterms[m][1];
      vshterms[ivshterm + 2][0] = dwbar[Idx2(n, m, impl.dwm.mmax)] * mltterms[m][1];
      vshterms[ivshterm + 3][0] = dwbar[Idx2(n, m, impl.dwm.mmax)] * mltterms[m][0];
      vshterms[ivshterm][1] = -vshterms[ivshterm + 2][0];
      vshterms[ivshterm + 1][1] = -vshterms[ivshterm + 3][0];
      vshterms[ivshterm + 2][1] = vshterms[ivshterm][0];
      vshterms[ivshterm + 3][1] = vshterms[ivshterm + 1][0];
      ivshterm += 4;
    }
  }

  std::array<double, 3> kpterms{};
  KpSpl3(kp, kpterms);
  const double latwgtterm = LatWgt2(mlat_deg, mlt_h, kp, impl.dwm.twidth);

  double mmpwind = 0.0;
  double mzpwind = 0.0;
  for (int iterm = 0; iterm < impl.dwm.nterm; ++iterm) {
    double term0 = 1.0;
    double term1 = 1.0;

    const int t0 = impl.dwm.termarr_flat[3 * iterm];
    const int t1 = impl.dwm.termarr_flat[3 * iterm + 1];
    const int t2 = impl.dwm.termarr_flat[3 * iterm + 2];

    if (t0 != 999) {
      term0 *= vshterms[t0][0];
      term1 *= vshterms[t0][1];
    }
    if (t1 != 999) {
      term0 *= kpterms[t1];
      term1 *= kpterms[t1];
    }
    if (t2 != 999) {
      term0 *= latwgtterm;
      term1 *= latwgtterm;
    }

    const double c = impl.dwm.coeff[iterm];
    mmpwind += c * term0;
    mzpwind += c * term1;
  }

  Winds out{};
  out.meridional_mps = mmpwind;
  out.zonal_mps = mzpwind;
  return out;
}

} // namespace hwm14::detail
