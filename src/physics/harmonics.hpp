/**
 * @file harmonics.hpp
 * @brief Shared associated Legendre functions and vector spherical harmonics for HWM14.
 * @author Watson
 */
#pragma once

#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace hwm14::detail {
constexpr double kPi = std::numbers::pi;    ///< Half a revolution in radians.
constexpr double kTwoPi = 2.0 * kPi;        ///< One full cycle of a seasonal or tidal harmonic in radians.
constexpr double kDeg2Rad = kTwoPi / 360.0; ///< Radians per degree of geographic angle.

/// @brief Locate a degree and order in a rectangular harmonic table.
/// @param[in] n Zero-based degree in the table.
/// @param[in] m Zero-based order in the interval [0, mmax].
/// @param[in] mmax Highest order allocated in this table.
/// @return Element offset with the order varying fastest.
inline std::size_t Idx2(int n, int m, int mmax) {
  return static_cast<std::size_t>(n) * static_cast<std::size_t>(mmax + 1) + static_cast<std::size_t>(m);
}
/**
 * @brief Latitude-independent recurrence factors shared by all three harmonic expansions.
 * @details The model prepares these tables once at the largest degree and order required by
 *          the quiet winds, magnetic disturbance and quasi-dipole transformation. Each
 *          evaluation uses its own smaller output arrays and leaves these factors unchanged.
 */
struct AlfState {
  int nmax0{0};             ///< Maximum degree supported by the factors.
  int mmax0{0};             ///< Maximum order, giving a row stride of mmax0 + 1.
  std::vector<double> anm;  ///< Factors multiplying the preceding degree and cosine of colatitude.
  std::vector<double> bnm;  ///< Factors multiplying the degree two steps below the current degree.
  std::vector<double> dnm;  ///< Factors for the colatitude derivative recurrence.
  std::vector<double> cm;   ///< Diagonal initialization factor indexed by order.
  std::vector<double> en;   ///< Vector normalization factor sqrt(n(n+1)) indexed by degree.
  std::vector<double> marr; ///< Order as a double for the longitudinal derivative.
  std::vector<double> narr; ///< Degree as a double for the colatitude derivative.

  /// @brief Look up the leading factor in the degree recurrence.
  /// @param[in] n Degree in [1, nmax0].
  /// @param[in] m Order in [0, mmax0] below the degree.
  /// @return Coefficient applied to the preceding degree times the cosine of colatitude.
  [[nodiscard]] double Anm(int n, int m) const {
    return anm[Idx2(n, m, mmax0)];
  }

  /// @brief Look up the second factor in the degree recurrence.
  /// @param[in] n Degree in [2, nmax0].
  /// @param[in] m Order in [0, mmax0] below the degree.
  /// @return Coefficient of the subtracted term of degree n minus two.
  [[nodiscard]] double Bnm(int n, int m) const {
    return bnm[Idx2(n, m, mmax0)];
  }

  /// @brief Look up the factor coupling adjacent degrees in the derivative.
  /// @param[in] n Degree in [2, nmax0].
  /// @param[in] m Positive order no greater than mmax0 and below the degree.
  /// @return Coefficient applied to the preceding degree when forming the V component.
  [[nodiscard]] double Dnm(int n, int m) const {
    return dnm[Idx2(n, m, mmax0)];
  }

  /// @brief Allocate and populate all recurrence tables for the validated model layout.
  /// @param[in] nmax Largest required harmonic degree, inclusive.
  /// @param[in] mmax Largest required harmonic order, inclusive.
  /// @pre The order is positive and does not exceed the degree.
  void Init(int nmax, int mmax);

  /**
   * @brief Evaluate scalar and vector harmonics at a single colatitude.
   * @param[in] nmax Highest degree to compute, at most nmax0.
   * @param[in] mmax Highest order to compute, at most both mmax0 and nmax.
   * @param[in] theta Colatitude in radians, measured from the north pole of the chosen frame.
   * @param[out] P Normalized associated Legendre functions.
   * @param[out] V Normalized colatitude derivatives.
   * @param[out] W Normalized longitudinal factors including the order multiplier.
   * @pre Init has completed. Supply three disjoint, zero-filled arrays of at least
   *      `(nmax + 1) * (mmax + 1)` elements each. The recurrence reads zeros outside
   *      the triangle of orders up to each degree.
   * @details Outputs use Idx2 with the requested mmax. Computing W by recurrence avoids
   *          division by the sine of colatitude at either pole.
   */
  void Basis(int nmax, int mmax, double theta, std::span<double> P, std::span<double> V, std::span<double> W) const;
};

} // namespace hwm14::detail
