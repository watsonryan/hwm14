/**
 * @file model.cpp
 * @brief Validate geographic and magnetic queries and combine quiet and disturbance winds.
 * @author Watson
 */
#include "hwm14/model.hpp"
#include "hwm14/detail/time_utils.hpp"
#include "path_text.hpp"
#include "physics/model_data.hpp"

#include <algorithm>
#include <cmath>

namespace hwm14 {
namespace {

/// @brief Test a model input against inclusive limits.
/// @param[in] x Value under test.
/// @param[in] low Minimum permitted value.
/// @param[in] high Maximum permitted value.
/// @return True if both comparisons hold. A NaN input fails this test.
bool Between(double x, double low, double high) noexcept {
  return low <= x && x <= high;
}

/// @brief Reduce magnetic local time to one rotation before converting hours to angles.
/// @param[in] hours Finite magnetic local time in hours, including signed offsets.
/// @return Equivalent time in hours modulo 24.
double MagneticHour(double hours) noexcept {
  const double reduced = std::fmod(hours, 24.0);
  return reduced < 0 ? reduced + 24.0 : reduced;
}

/// @brief Check both horizontal components before reporting a successful evaluation.
/// @param[in] wind North and east components in m/s in the requested frame.
/// @return True if neither component is infinite or NaN.
bool Finite(Winds wind) noexcept {
  return std::isfinite(wind.north_mps()) && std::isfinite(wind.east_mps());
}

/// @brief Convert a numerical result to the typed evaluation contract.
/// @param[in] wind Computed horizontal wind components in m/s.
/// @return The supplied wind or a numerical error for a nonfinite component.
std::expected<Winds, Status> Checked(Winds wind) noexcept {
  if (!Finite(wind))
    return std::unexpected(Status::NumericalError);
  return wind;
}

/// @brief Validate shared profile drivers and translate the activity choice into the legacy ap convention.
/// @details The day number alone suffices for the seasonal model. Quiet-only
/// queries use a negative ap. The scalar and profile evaluators check altitude
/// separately so a profile can be prepared before choosing its sample heights.
/// @param[in] q Geodetic query with an explicit activity choice and UT seconds of day.
/// @return Kernel inputs or an invalid-input status for an absent or out-of-range driver.
std::expected<Inputs, Status> Translate(const Query& q) noexcept {
  if (q.day_of_year < 1 || q.day_of_year > 366 || !(q.ut_seconds >= 0 && q.ut_seconds < 86400) ||
      !Between(q.latitude_deg, -90, 90) || !Between(q.longitude_deg, -180, 360))
    return std::unexpected(Status::InvalidInput);
  double ap = -1;
  if (const auto* active = std::get_if<ThreeHourAp>(&q.activity)) {
    if (!Between(active->value, 0, 400))
      return std::unexpected(Status::InvalidInput);
    ap = active->value;
  }
  return Inputs{q.day_of_year, q.ut_seconds, q.altitude_km, q.latitude_deg, q.longitude_deg, ap};
}

/// @brief Add wind contributions expressed in the same geographic frame.
/// @param[in] q Quiet wind in m/s.
/// @param[in] d Height-scaled disturbance wind in m/s.
/// @return Total north and east wind in m/s.
Winds Sum(Winds q, Winds d) noexcept {
  return {q.north_mps() + d.north_mps(), q.east_mps() + d.east_mps()};
}

/// @brief Transform magnetic disturbance winds to geographic components and apply the altitude taper.
/// @param[in] data Loaded model coefficients and harmonic factors.
/// @param[in] in Validated location, UT and current three-hour ap.
/// @return Geographic disturbance in m/s, or zero components for quiet-only mode.
Winds GeographicDisturbance(const detail::Parameters& data, const Inputs& in) {
  return detail::ScaleDisturbance(data, detail::UnscaledDisturbance(data, in), in.altitude_km);
}

/// @brief Evaluate the quiet model and include the disturbance for nonnegative ap.
/// @param[in] data Loaded model coefficients and harmonic factors.
/// @param[in] in Validated geographic inputs at one altitude.
/// @return North and east components of the requested wind in m/s.
Winds Total(const detail::Parameters& data, const Inputs& in) {
  const auto quiet = detail::QuietWinds(data, in);
  if (in.ap3 < 0)
    return quiet;
  return Sum(quiet, GeographicDisturbance(data, in));
}

/// @brief Attach the calling evaluator to an input error in the compatibility interface.
/// @param[in] message Description of the rejected input or model state.
/// @param[in] where Name of the public evaluator reporting the error.
/// @return A failed legacy result in the invalid-input category.
Result<Winds, Error> Invalid(std::string_view message, std::string_view where) {
  return Result<Winds, Error>::Err(MakeError(ErrorCode::kInvalidInput, std::string(message), {}, std::string(where)));
}

/// @brief Convert a numerical result to the legacy evaluation contract.
/// @param[in] winds Computed components in m/s.
/// @param[in] where Name of the public evaluator to include on failure.
/// @return The supplied winds or a legacy numerical error for nonfinite output.
Result<Winds, Error> LegacyResult(Winds winds, std::string_view where) {
  if (!Finite(winds))
    return Result<Winds, Error>::Err(MakeError(ErrorCode::kNumericalError, "nonfinite winds", {}, std::string(where)));
  return Result<Winds, Error>::Ok(winds);
}

/// @brief Validate a legacy geographic request and evaluate the selected wind contribution.
/// @details Extended UT offsets remain intact for the magnetic local time calculation.
/// @tparam Evaluate Callable accepting model parameters and geographic inputs and returning winds.
/// @param[in] data Loaded coefficients, or a null pointer after moving the model.
/// @param[in] in Legacy YYDDD, UT offset, geodetic position and current three-hour ap.
/// @param[in] where Public entry point to report on failure.
/// @param[in] evaluate Quiet, disturbance or total wind calculation.
/// @return Geographic winds in m/s or an error describing invalid input, model state or output.
template <class Evaluate>
Result<Winds, Error> Legacy(const detail::Parameters* data, const Inputs& in, std::string_view where,
                            Evaluate evaluate) {
  if (!data)
    return Invalid("model has been moved from", where);
  const auto date = detail::DecodeYyddd(in.yyddd);
  if (!date)
    return Invalid(date.error().message, where);
  if (!std::isfinite(in.ut_seconds) || !std::isfinite(in.geodetic_lon_deg) || !std::isfinite(in.ap3))
    return Invalid("inputs must be finite", where);
  if (!Between(in.geodetic_lat_deg, -90, 90))
    return Invalid("geodetic_lat_deg must be in [-90, 90]", where);
  if (!Between(in.altitude_km, 0, 5000))
    return Invalid("altitude_km must be in [0, 5000]", where);
  return LegacyResult(evaluate(*data, in), where);
}

} // namespace

std::expected<Model, LoadError> Model::load(const std::filesystem::path& dir) {
  auto result = LoadFromDirectory(dir);
  if (result)
    return std::move(result.value());
  const auto& e = result.error();
  auto status = Status::InvalidData;
  if (e.code == ErrorCode::kDataPathNotFound)
    status = Status::DataNotFound;
  if (e.code == ErrorCode::kDataFileOpenFailed)
    status = Status::DataReadError;
  return std::unexpected(LoadError{status, e.detail.empty() ? dir : detail::FromPathText(e.detail), e.message});
}

std::optional<DataPaths> Model::data_paths() const {
  if (!impl_)
    return std::nullopt;
  return impl_->paths;
}

std::expected<Winds, Status> Model::evaluate(const Query& query) const noexcept {
  if (!impl_)
    return std::unexpected(Status::NotInitialized);
  if (!Between(query.altitude_km, 0, 5000))
    return std::unexpected(Status::InvalidInput);
  const auto in = Translate(query);
  if (!in)
    return std::unexpected(in.error());
  return Checked(Total(*impl_, *in));
}

std::expected<void, BatchError> Model::evaluate_batch(std::span<const Query> input,
                                                      std::span<Winds> output) const noexcept {
  if (!impl_)
    return std::unexpected(BatchError{Status::NotInitialized, std::nullopt});
  if (input.size() != output.size())
    return std::unexpected(BatchError{Status::InvalidInput, std::nullopt});
  for (std::size_t i = 0; i < input.size(); ++i) {
    auto result = evaluate(input[i]);
    if (!result)
      return std::unexpected(BatchError{result.error(), i});
    output[i] = *result;
  }
  return {};
}

std::expected<Winds, Status> Model::magnetic_disturbance(const MagneticQuery& q) const noexcept {
  if (!impl_)
    return std::unexpected(Status::NotInitialized);
  if (!std::isfinite(q.local_time_hours) || !Between(q.latitude_deg, -90, 90) || !Between(q.kp, 0, 9))
    return std::unexpected(Status::InvalidInput);
  return Checked(detail::MagneticWinds(*impl_, MagneticHour(q.local_time_hours), q.latitude_deg, q.kp));
}

std::expected<Profile, Status> Model::prepare_profile(const Query& query) const {
  if (!impl_)
    return std::unexpected(Status::NotInitialized);
  const auto in = Translate(query);
  if (!in)
    return std::unexpected(in.error());
  auto data = std::make_shared<detail::ProfileData>();
  data->parameters = impl_;
  data->levels = detail::PrepareQuietLevels(*impl_, *in);
  data->disturbance = detail::UnscaledDisturbance(*impl_, *in);
  if (!Finite(data->disturbance) || !std::ranges::all_of(data->levels, Finite))
    return std::unexpected(Status::NumericalError);
  return Profile(std::move(data));
}

std::expected<Winds, Status> Profile::evaluate(double altitude_km) const noexcept {
  if (!data_)
    return std::unexpected(Status::NotInitialized);
  if (!Between(altitude_km, 0, 5000))
    return std::unexpected(Status::InvalidInput);
  const auto& impl = *data_->parameters;
  return Checked(Sum(detail::InterpolateQuiet(impl, data_->levels, altitude_km),
                     detail::ScaleDisturbance(impl, data_->disturbance, altitude_km)));
}

Result<Model, Error> Model::LoadFromResolvedPaths(DataPaths paths) {
  auto hwm = detail::LoadHwmBinHeader(paths.hwm_bin);
  if (!hwm) {
    return Result<Model, Error>::Err(hwm.error());
  }

  auto gd2qd = detail::LoadGd2qdData(paths.gd2qd_dat);
  if (!gd2qd) {
    return Result<Model, Error>::Err(gd2qd.error());
  }

  auto dwm = detail::LoadDwmData(paths.dwm_dat);
  if (!dwm) {
    return Result<Model, Error>::Err(dwm.error());
  }

  auto impl = std::make_shared<Model::Impl>();
  impl->paths = std::move(paths);
  impl->hwm = std::move(hwm.value());
  impl->gd2qd = std::move(gd2qd.value());
  impl->dwm = std::move(dwm.value());

  detail::PrepareCoefficients(*impl);
  return Result<Model, Error>::Ok(Model(std::move(impl)));
}

Result<Model, Error> Model::LoadFromDirectory(std::filesystem::path data_dir, Options options) {
  options.data_dir = std::move(data_dir);
  auto paths = ResolveDataPathsFromDirectory(options.data_dir);
  if (!paths) {
    return Result<Model, Error>::Err(paths.error());
  }
  return LoadFromResolvedPaths(std::move(paths.value()));
}

Result<Model, Error> Model::LoadWithSearchPaths(Options options) {
  auto paths = ResolveDataPathsWithSearchPaths(options);
  if (!paths) {
    return Result<Model, Error>::Err(paths.error());
  }
  return LoadFromResolvedPaths(std::move(paths.value()));
}

Result<Winds, Error> Model::TotalWinds(const Inputs& in) const {
  return Legacy(impl_.get(), in, "Model::TotalWinds", Total);
}
Result<Winds, Error> Model::QuietWinds(const Inputs& in) const {
  return Legacy(impl_.get(), in, "Model::QuietWinds", detail::QuietWinds);
}
Result<Winds, Error> Model::DisturbanceWindsGeo(const Inputs& in) const {
  return Legacy(impl_.get(), in, "Model::DisturbanceWindsGeo", GeographicDisturbance);
}

Result<Winds, Error> Model::DisturbanceWindsMag(double mlt_h, double mlat_deg, double kp) const {
  if (!impl_) {
    return Result<Winds, Error>::Err(
        MakeError(ErrorCode::kInvalidInput, "model has been moved from", {}, "Model::DisturbanceWindsMag"));
  }
  if (!std::isfinite(mlt_h) || !std::isfinite(mlat_deg) || !std::isfinite(kp)) {
    return Result<Winds, Error>::Err(
        MakeError(ErrorCode::kInvalidInput, "inputs must be finite", {}, "Model::DisturbanceWindsMag"));
  }
  if (mlat_deg < -90.0 || mlat_deg > 90.0) {
    return Result<Winds, Error>::Err(
        MakeError(ErrorCode::kInvalidInput, "mlat_deg must be in [-90, 90]", {}, "Model::DisturbanceWindsMag"));
  }
  return LegacyResult(detail::MagneticWinds(*impl_, MagneticHour(mlt_h), mlat_deg, kp), "Model::DisturbanceWindsMag");
}

Result<Winds, Error> Model::Evaluate(const Inputs& in) const {
  return TotalWinds(in);
}

} // namespace hwm14
