/**
 * @file check.cpp
 * @brief Check the Astroforces wind adapter across a change in the active three-hour ap bin.
 * @author Watson
 */
#include <cmath>
#include <iomanip>
#include <iostream>

#include "astroforces/adapters/hwm14_adapter.hpp"
#include "astroforces/core/transforms.hpp"
#include "astroforces/weather/celestrak_csv_provider.hpp"
#include "hwm14/hwm14.hpp"

/// @brief Compare Earth-fixed adapter winds with direct HWM14 using the same spherical position conversion.
/// @param[in] argc Three arguments including the program name.
/// @param[in] argv Program name, HWM14 coefficient directory and synthetic CelesTrak CSV path.
/// @return Zero if every current-bin residual is below 1e-8 m/s or a nonzero code identifying the failed check.
int main(int argc, char** argv) {
  if (argc != 3)
    return 1;
  namespace core = astroforces::core;
  const auto provider = astroforces::weather::CelesTrakCsvSpaceWeatherProvider::Create({.csv_file = argv[2]});
  const auto adapter = astroforces::adapters::Hwm14WindAdapter::Create({.data_dir = argv[1]});
  const auto model = hwm14::Model::load(argv[1]);
  if (!provider || !adapter || !model)
    return 2;

  // Hold the adapter's spherical transformation fixed to isolate the Ap mapping.
  constexpr double lat = 65.0 * core::constants::kPi / 180.0;
  constexpr double radius = core::constants::kEarthRadiusWgs84M + 400000.0;
  core::StateVector state{};
  state.frame = core::Frame::ECEF;
  state.position_m = {radius * std::cos(lat), 0.0, radius * std::sin(lat)};
  const auto geo = core::spherical_geodetic_from_ecef(state.position_m);
  bool matched = true;
  std::cout << std::setprecision(12);
  for (const int seconds : {0, 10799, 10800}) {
    state.epoch.utc_seconds = 1704067200.0 + seconds;
    const auto wx = provider->at(state.epoch);
    if (wx.status != core::Status::Ok || wx.extrapolated || wx.ap != 20.0 ||
        wx.ap_3h_current != (seconds < 10800 ? 100.0 : 7.0))
      return 3;
    const auto via_adapter = adapter->evaluate(state, wx);
    if (via_adapter.status != core::Status::Ok || via_adapter.frame != core::Frame::ECEF)
      return 4;
    for (double ap : {wx.ap, wx.ap_3h_current}) {
      const auto winds = model->evaluate({.day_of_year = 1,
                                          .ut_seconds = static_cast<double>(seconds),
                                          .altitude_km = geo.alt_m * 1e-3,
                                          .latitude_deg = geo.lat_deg,
                                          .longitude_deg = geo.lon_deg,
                                          .activity = hwm14::ThreeHourAp{ap}});
      if (!winds)
        return 5;
      const auto [north, east] = winds.value();
      const core::Vec3 ecef{-std::sin(lat) * north, east, std::cos(lat) * north};
      const auto residual = core::norm(ecef - via_adapter.velocity_mps);
      std::cout << "UT_s=" << seconds << " Ap=" << ap << " north_mps=" << north << " east_mps=" << east
                << " ECEF_residual_mps=" << residual << '\n';
      if (ap == wx.ap_3h_current && !(residual < 1e-8))
        matched = false;
    }
  }
  return matched ? 0 : 6;
}
