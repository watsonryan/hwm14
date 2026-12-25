/**
 * @file main.cpp
 * @brief Check installed HWM14 and NRLMSIS 2.1 packages at shared geodetic points and epochs.
 * @author Watson
 */
#include <hwm14/hwm14.hpp>
#include <msis21/msis21.hpp>

#include <cmath>
#include <iomanip>
#include <iostream>

namespace {

/// @brief Inputs and reference values for both models at 400 km altitude and zero longitude.
struct Observation {
  int day;              ///< One-based day of year shared by both models.
  double seconds;       ///< UT seconds since midnight.
  double latitude_deg;  ///< Geodetic latitude in degrees, positive north.
  double previous_f107; ///< Previous day's F10.7 flux in solar flux units.
  double daily_ap;      ///< Daily Ap used by NRLMSIS.
  double current_ap;    ///< Current three-hour ap used by HWM14.
  double density_kg_m3; ///< Reference mass density in kg/m^3.
  double temperature_k; ///< Reference neutral temperature in kelvin.
  double north_mps;     ///< Reference northward wind in m/s.
  double east_mps;      ///< Reference eastward wind in m/s.
};

/// @brief One high-latitude case and two equatorial cases spanning a three-hour ap boundary.
constexpr Observation observations[] = {
    {1, 0, 65, 150, 24, 56, 3.08226405725e-12, 1058.67781019, -39.23189545, -75.01396179},
    {178, 64799, 0, 142, 72, 75, 4.2528466723260442e-12, 1177.8330631863396, -10.13728714, 25.27107048},
    {178, 64800, 0, 142, 72, 77, 4.2526963466836372e-12, 1177.8225898937906, -9.76810646, 25.04923058},
};

/// @brief Test a finite model output against an absolute error limit.
/// @param[in] actual Computed quantity.
/// @param[in] expected Reference quantity in the same units.
/// @param[in] tolerance Largest acceptable absolute difference.
/// @return True if the output is finite and its error is within the limit.
bool close(double actual, double expected, double tolerance) {
  return std::isfinite(actual) && std::abs(actual - expected) <= tolerance;
}

/// @brief Evaluate both models with a common position and time and their respective activity indices.
/// @param[in] hwm HWM14 model loaded from the supplied coefficient directory.
/// @param[in] msis NRLMSIS 2.1 model loaded from the supplied parameter file.
/// @param[in] obs Synthetic observation and expected SI quantities.
/// @return True for density and temperature within 1e-8 relative error and winds within 0.001 m/s.
bool check(const hwm14::Model& hwm, const msis21::Model& msis, const Observation& obs) {
  const msis21::Query point{.day_of_year = obs.day,
                            .ut_seconds = obs.seconds,
                            .altitude_km = 400,
                            .latitude_deg = obs.latitude_deg,
                            .longitude_deg = 0,
                            .f107_average = 150,
                            .f107_previous_day = obs.previous_f107,
                            .geomagnetic = msis21::DailyAp{obs.daily_ap}};
  const hwm14::Query location{.day_of_year = point.day_of_year,
                              .ut_seconds = point.ut_seconds,
                              .altitude_km = point.altitude_km,
                              .latitude_deg = point.latitude_deg,
                              .longitude_deg = point.longitude_deg,
                              .activity = hwm14::ThreeHourAp{obs.current_ap}};

  const auto air = msis.evaluate(point);
  const auto wind = hwm.evaluate(location);
  if (!air || !wind) {
    if (!air)
      std::cerr << "NRLMSIS evaluation failed with " << msis21::status_to_string(air.error()) << '\n';
    if (!wind)
      std::cerr << "HWM14 evaluation failed with " << hwm14::status_to_string(wind.error()) << '\n';
    return false;
  }

  const double density = air->mass_density_kg_m3();
  const double temperature = air->temperature_k();
  const double north = wind->north_mps();
  const double east = wind->east_mps();
  std::cout << std::setprecision(12) << "Day " << obs.day << ", UT " << obs.seconds << " s, daily Ap "
            << obs.daily_ap << ", current ap " << obs.current_ap << ", " << density << " kg/m^3, " << temperature
            << " K, " << north << " m/s north, " << east << " m/s east\n";
  if (!close(density, obs.density_kg_m3, 1e-8 * obs.density_kg_m3) ||
      !close(temperature, obs.temperature_k, 1e-8 * obs.temperature_k) ||
      !close(north, obs.north_mps, 0.001) || !close(east, obs.east_mps, 0.001)) {
    std::cerr << std::setprecision(12) << "Expected " << obs.density_kg_m3 << " kg/m^3, " << obs.temperature_k
              << " K, " << obs.north_mps << " m/s north, " << obs.east_mps << " m/s east\n";
    return false;
  }
  return true;
}

} // namespace

/// @brief Compare winds, mass density and temperature at 400 km with separate three-hour and daily activity inputs.
/// @param[in] argc Three arguments including the program name.
/// @param[in] argv Program name, HWM14 coefficient directory and NRLMSIS parameter file.
/// @return Zero on agreement, 1 for usage, 2 for a load failure or 3 for a failed observation.
int main(int argc, char** argv) {
  if (argc != 3) {
    std::cerr << "Usage is atmosphere HWM14_DATA_DIR MSIS21_PARM\n";
    return 1;
  }
  const auto hwm = hwm14::Model::load(argv[1]);
  if (!hwm) {
    std::cerr << hwm.error().path << " " << hwm14::status_to_string(hwm.error().status) << '\n';
    return 2;
  }
  const auto msis = msis21::Model::load(argv[2]);
  if (!msis) {
    std::cerr << msis.error().path << " " << msis21::status_to_string(msis.error().status) << '\n';
    return 2;
  }
  for (const auto& obs : observations) {
    if (!check(*hwm, *msis, obs))
      return 3;
  }
}
