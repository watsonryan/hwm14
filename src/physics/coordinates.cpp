/**
 * @file coordinates.cpp
 * @brief Convert geographic positions and magnetic disturbance winds using the HWM14 quasi-dipole fit.
 * @author Watson
 * @details The fitted field represents epoch 1994 at 250 km. The query altitude affects
 *          the wind taper separately from the coordinate conversion.
 */
#include "model_data.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace hwm14::detail {
namespace {
constexpr double kDtor = kPi / 180.0;  ///< Radians per degree for geographic and quasi-dipole angles.
constexpr double kSineps = 0.39781868; ///< Fixed sine of obliquity in the reference anti-solar approximation.

/// @brief Quasi-dipole position and horizontal base vectors expressed in geographic components.
struct Gd2qdTransform {
  double qlat{}; ///< Quasi-dipole latitude in degrees.
  double qlon{}; ///< Quasi-dipole longitude in degrees, positive east.
  double f1e{};  ///< Geographic east component of the magnetic east base vector.
  double f1n{};  ///< Geographic north component of the magnetic east base vector.
  double f2e{};  ///< Geographic east component of the magnetic north base vector.
  double f2n{};  ///< Geographic north component of the magnetic north base vector.
};

/// @brief Contract one harmonic expansion with a Cartesian column of the fitted transform.
/// @param[in] impl Validated GD2QD coefficients with three consecutive 61-term columns in Fortran order.
/// @param[in] terms Scalar harmonic values or one component of their angular gradients.
/// @param[in] axis Column index, 0 for x, 1 for y or 2 for z.
/// @return Fitted Cartesian component or its angular gradient, according to the supplied terms.
double Project(const Parameters& impl, const QdTerms& terms, int axis) {
  const auto offset = axis * impl.gd2qd.nterm;
  return std::inner_product(terms.begin(), terms.end(), impl.gd2qd.coeff_flat.begin() + offset, 0.0);
}

/**
 * @brief Evaluate the reference GD2QD spherical harmonic expansion and its horizontal gradients.
 * @param[in] impl Prepared harmonic normalization and coordinate coefficients.
 * @param[in] glat_in Geodetic latitude in degrees, positive north.
 * @param[in] glon Geodetic longitude in degrees, positive east.
 * @return Quasi-dipole angles and dimensionless factors for projecting the magnetic wind.
 * @details Each expansion begins with the zonal terms. Positive orders contribute cosine
 *          and sine pairs. Differentiating the expansion gives the two local base vectors.
 */
Gd2qdTransform GeographicToQuasiDipole(const Parameters& impl, double glat_in, double glon) {
  GeoHarmonics gpbar{}, gvbar{}, gwbar{};
  QdTerms sh{}, shgradtheta{}, shgradphi{};

  const double theta = (90.0 - glat_in) * kDtor;
  impl.alf.Basis(impl.gd2qd.nmax, impl.gd2qd.mmax, theta, gpbar, gvbar, gwbar);

  const double phi = glon * kDtor;

  int i = 0;
  for (int n = 0; n <= impl.gd2qd.nmax; ++n) {
    sh[i] = gpbar[Idx2(n, 0, impl.gd2qd.mmax)];
    shgradtheta[i] = gvbar[Idx2(n, 0, impl.gd2qd.mmax)] * impl.normadj[n];
    shgradphi[i] = 0.0;
    ++i;
  }
  for (int m = 1; m <= impl.gd2qd.mmax; ++m) {
    const double mphi = static_cast<double>(m) * phi;
    const double cosmphi = std::cos(mphi);
    const double sinmphi = std::sin(mphi);
    for (int n = m; n <= impl.gd2qd.nmax; ++n) {
      sh[i] = gpbar[Idx2(n, m, impl.gd2qd.mmax)] * cosmphi;
      sh[i + 1] = gpbar[Idx2(n, m, impl.gd2qd.mmax)] * sinmphi;
      shgradtheta[i] = gvbar[Idx2(n, m, impl.gd2qd.mmax)] * impl.normadj[n] * cosmphi;
      shgradtheta[i + 1] = gvbar[Idx2(n, m, impl.gd2qd.mmax)] * impl.normadj[n] * sinmphi;
      shgradphi[i] = -gwbar[Idx2(n, m, impl.gd2qd.mmax)] * impl.normadj[n] * sinmphi;
      shgradphi[i + 1] = gwbar[Idx2(n, m, impl.gd2qd.mmax)] * impl.normadj[n] * cosmphi;
      i += 2;
    }
  }

  const double x = Project(impl, sh, 0);
  const double y = Project(impl, sh, 1);
  const double z = Project(impl, sh, 2);

  const double qlonrad = std::atan2(y, x);
  const double cosqlon = std::cos(qlonrad);
  const double sinqlon = std::sin(qlonrad);
  const double cosqlat = x * cosqlon + y * sinqlon;

  const double qlat = std::atan2(z, cosqlat) / kDtor;
  const double qlon = qlonrad / kDtor;

  const double xgradtheta = Project(impl, shgradtheta, 0);
  const double ygradtheta = Project(impl, shgradtheta, 1);
  const double zgradtheta = Project(impl, shgradtheta, 2);

  const double xgradphi = Project(impl, shgradphi, 0);
  const double ygradphi = Project(impl, shgradphi, 1);
  const double zgradphi = Project(impl, shgradphi, 2);

  Gd2qdTransform out{};
  out.qlat = qlat;
  out.qlon = qlon;
  out.f1e = -zgradtheta * cosqlat + (xgradtheta * cosqlon + ygradtheta * sinqlon) * z;
  out.f1n = -zgradphi * cosqlat + (xgradphi * cosqlon + ygradphi * sinqlon) * z;
  out.f2e = ygradtheta * cosqlon - xgradtheta * sinqlon;
  out.f2n = ygradphi * cosqlon - xgradphi * sinqlon;
  return out;
}

/**
 * @brief Estimate magnetic local time relative to the quasi-dipole longitude of the anti-solar point.
 * @param[in] impl Prepared harmonic factors and geographic conversion coefficients.
 * @param[in] qlon Quasi-dipole longitude in degrees, positive east.
 * @param[in] day Day-of-year field of the reference date, including legacy day zero.
 * @param[in] ut Signed UT offset in hours from the start of that day.
 * @return Signed separation in hours, with zero at magnetic midnight.
 * @note Preserve offsets outside a single day. The anti-solar latitude depends on
 *       `day + ut / 24`, even though the final magnetic harmonics are periodic.
 */
double MagneticLocalTime(const Parameters& impl, double qlon, double day, double ut) {

  const double asunglat = -std::asin(std::sin((day + ut / 24.0 - 80.0) * kDtor) * kSineps) / kDtor;
  const double asunglon = -ut * 15.0;

  GeoHarmonics spbar{}, svbar{}, swbar{};
  QdTerms sh{};

  const double theta = (90.0 - asunglat) * kDtor;
  impl.alf.Basis(impl.gd2qd.nmax, impl.gd2qd.mmax, theta, spbar, svbar, swbar);

  const double phi = asunglon * kDtor;
  int i = 0;
  for (int n = 0; n <= impl.gd2qd.nmax; ++n) {
    sh[i] = spbar[Idx2(n, 0, impl.gd2qd.mmax)];
    ++i;
  }
  for (int m = 1; m <= impl.gd2qd.mmax; ++m) {
    const double mphi = static_cast<double>(m) * phi;
    const double cosmphi = std::cos(mphi);
    const double sinmphi = std::sin(mphi);
    for (int n = m; n <= impl.gd2qd.nmax; ++n) {
      sh[i] = spbar[Idx2(n, m, impl.gd2qd.mmax)] * cosmphi;
      sh[i + 1] = spbar[Idx2(n, m, impl.gd2qd.mmax)] * sinmphi;
      i += 2;
    }
  }

  const double x = Project(impl, sh, 0);
  const double y = Project(impl, sh, 1);
  const double asunqlon = std::atan2(y, x) / kDtor;

  return (qlon - asunqlon) / 15.0;
}

} // namespace

Winds UnscaledDisturbance(const Parameters& impl, const Inputs& in) {
  if (in.ap3 < 0)
    return {};
  const auto tr = GeographicToQuasiDipole(impl, in.geodetic_lat_deg, in.geodetic_lon_deg);
  // Preserve extended UT in the fractional day used for magnetic local time.
  const double ut = in.ut_seconds / 3600.0;
  const double mlt = MagneticLocalTime(impl, tr.qlon, in.yyddd % 1000, ut);
  const auto mag = MagneticWinds(impl, mlt, tr.qlat, Ap2Kp(in.ap3));
  return {tr.f2n * mag.meridional_mps + tr.f1n * mag.zonal_mps, tr.f2e * mag.meridional_mps + tr.f1e * mag.zonal_mps};
}

Winds ScaleDisturbance(const Parameters& impl, Winds dw, double altitude_km) {
  const double scale = 1.0 + std::exp(-(altitude_km - 125.0) / impl.dwm.twidth);
  return {dw.meridional_mps / scale, dw.zonal_mps / scale};
}

} // namespace hwm14::detail
