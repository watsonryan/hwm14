/**
 * @file model_data.hpp
 * @brief Define the validated HWM14.123114 coefficient layout and internal wind calculations.
 * @author Watson
 */
#pragma once

#include "harmonics.hpp"
#include "hwm14/detail/dwm_loader.hpp"
#include "hwm14/detail/gd2qd_loader.hpp"
#include "hwm14/detail/hwm_bin_loader.hpp"
#include "hwm14/model.hpp"

#include <array>

namespace hwm14::detail {

/// @brief Angular terms in the order of a single quiet-wind coefficient column.
using QuietBasis = std::array<double, 800>;

/// @brief North and east amplitudes in m/s at the 30 spline control levels.
using QuietLevels = std::array<Winds, 30>;

/// @brief Rectangular table for geographic degrees 0 through 8 and orders 0 through 4.
using GeoHarmonics = std::array<double, 45>;

/// @brief Scalar harmonic values or gradients for one quasi-dipole projection.
using QdTerms = std::array<double, 61>;

/**
 * @brief Coefficients and derived tables shared by model instances and prepared profiles.
 * @details The loaders check dimensions before any fixed-size array is used. Construction
 *          finishes with PrepareCoefficients, after which evaluators read this state through
 *          const references and keep the position-dependent basis in local storage.
 */
struct Parameters {
  DataPaths paths{};  ///< Paths of the three coefficient files selected during loading.
  HwmBinHeader hwm{}; ///< Quiet-wind knots, spectral orders and packed coefficients, later split in place.
  Gd2qdData gd2qd{};  ///< Geographic to quasi-dipole fit at epoch 1994 and altitude 250 km.
  DwmData dwm{};      ///< DWM07B coupling indices, amplitudes and transition width.

  int maxo{}; ///< Largest seasonal, stationary-wave or tidal order in the quiet model header.

  AlfState alf{}; ///< Recurrence tables for geographic and magnetic harmonics.

  std::array<double, 9> normadj{}; ///< Degree factors sqrt(n(n+1)) used to recover angular gradients.
  std::vector<double> tparm{};     ///< Northward columns in the same level-major layout as eastward hwm.mparm.
};

/// @brief Altitude-independent data for repeated evaluation along one geodetic vertical.
struct ProfileData {
  std::shared_ptr<const Parameters> parameters; ///< Retains the knots and taper after the parent model is destroyed.
  QuietLevels levels;                           ///< Quiet-wind control amplitudes in m/s for this position and time.
  Winds disturbance;                            ///< Geographic disturbance in m/s before applying the altitude taper.
};

/// @brief Initialize the recurrence tables and split each quiet coefficient column by component.
/// @param[in,out] impl Validated model data. The packed hwm.mparm becomes the eastward coefficients,
///                     and tparm receives the corresponding northward coefficients.
/// @pre Call exactly once after loading all three files and before sharing the parameters.
void PrepareCoefficients(Parameters& impl);

/// @brief Evaluate quiet winds, projecting only levels with nonzero vertical weights.
/// @param[in] impl Prepared HWM14.123114 parameters.
/// @param[in] in Validated day, UT offset, geodetic position and altitude. Activity is ignored.
/// @return Geographic north and east quiet-wind components in m/s.
Winds QuietWinds(const Parameters& impl, const Inputs& in);

/// @brief Project the same angular basis onto all quiet-wind control levels.
/// @param[in] impl Prepared HWM14.123114 parameters.
/// @param[in] in Day, UT offset and geodetic angles. Altitude and activity are unused.
/// @return Control amplitudes in m/s for later interpolation at arbitrary supported altitudes.
QuietLevels PrepareQuietLevels(const Parameters& impl, const Inputs& in);

/// @brief Apply the vertical spline and upper-atmosphere continuation to a prepared profile.
/// @param[in] impl Parameters that produced the control amplitudes.
/// @param[in] levels Control amplitudes from PrepareQuietLevels.
/// @param[in] altitude_km Geodetic altitude in [0, 5000] km.
/// @return Geographic north and east quiet-wind components in m/s.
Winds InterpolateQuiet(const Parameters& impl, const QuietLevels& levels, double altitude_km);

/// @brief Interpolate the reference three-hour ap to Kp conversion table.
/// @param[in] ap Finite three-hour index, clamped to [0, 400] for the conversion.
/// @return Kp in [0, 9], before the DWM07B response saturates at Kp 8.
double Ap2Kp(double ap);

/**
 * @brief Evaluate the DWM07B disturbance in quasi-dipole coordinates.
 * @param[in] impl Prepared magnetic harmonics and coupling coefficients.
 * @param[in] mlt_h Magnetic local time in hours, periodic over 24 hours.
 * @param[in] mlat_deg Quasi-dipole latitude in degrees from -90 to 90.
 * @param[in] kp Three-hour Kp. The spline and latitude mask clamp it to [0, 8].
 * @return Magnetic north and east wind perturbations in m/s before geographic projection or altitude scaling.
 */
Winds MagneticWinds(const Parameters& impl, double mlt_h, double mlat_deg, double kp);

/// @brief Project the magnetic disturbance onto geographic north and east at the requested epoch.
/// @param[in] impl Prepared coordinate fit and DWM07B parameters.
/// @param[in] in Date, UT offset, geodetic angles and current three-hour ap. Altitude is unused.
/// @return Geographic perturbation in m/s before the height taper, or zero for negative ap.
Winds UnscaledDisturbance(const Parameters& impl, const Inputs& in);

/// @brief Apply the DWM07 altitude taper centered at 125 km.
/// @param[in] impl Prepared parameters supplying the transition width.
/// @param[in] disturbance Geographic perturbation in m/s from UnscaledDisturbance.
/// @param[in] altitude_km Geodetic altitude in [0, 5000] km.
/// @return Geographic disturbance in m/s, half the unscaled value at 125 km.
Winds ScaleDisturbance(const Parameters& impl, Winds disturbance, double altitude_km);

} // namespace hwm14::detail
