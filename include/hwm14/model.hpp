/**
 * @file model.hpp
 * @brief Load HWM14 coefficients and evaluate individual winds, batches and vertical profiles.
 * @author Watson
 */
#pragma once

#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <utility>

#include "hwm14/data_paths.hpp"
#include "hwm14/input.hpp"
#include "hwm14/status.hpp"

namespace hwm14 {
namespace detail {
struct Parameters;
struct ProfileData;
} // namespace detail

/**
 * @brief Immutable vertical profile for one location, time and activity.
 *
 * A profile retains the coefficients and precomputed projections it needs.
 * Copies may be evaluated concurrently and remain valid after the original
 * Model is destroyed.
 * @see Model::prepare_profile()
 */
class Profile {
public:
  /**
   * @brief Interpolate the quiet wind and apply the disturbance height taper.
   * @param[in] altitude_km Finite geodetic altitude in [0, 5000] km.
   * @return Geographic winds in m/s, or Status::InvalidInput for an invalid height,
   *         Status::NotInitialized after a move or Status::NumericalError for nonfinite winds.
   * @note Evaluation uses local storage and performs no heap allocation.
   */
  [[nodiscard]] std::expected<Winds, Status> evaluate(double altitude_km) const noexcept;

private:
  /// @brief Allow Model::prepare_profile() to construct a profile from validated projections.
  friend class Model;

  /**
   * @brief Retain the projections prepared by a model.
   * @param[in] data Shared immutable profile and its coefficient set.
   */
  explicit Profile(std::shared_ptr<const detail::ProfileData> data) : data_(std::move(data)) {}
  std::shared_ptr<const detail::ProfileData> data_; ///< Empty only after a move.
};

/**
 * @brief A loaded HWM14 coefficient set shared by all copies of the model.
 *
 * Load once and evaluate any number of queries. Concurrent const calls are
 * supported when callers keep inputs stable and supply separate output buffers.
 * Moving or destroying an object while it is in use requires synchronization.
 * Typed evaluations on a moved-from object return Status::NotInitialized.
 *
 * @see Query, MagneticQuery, Profile
 */
class Model {
public:
  /**
   * @brief Load and validate a complete HWM14.123114 dataset from a single directory.
   * @param[in] data_dir Directory containing hwm123114.bin, dwm07b104i.dat and gd2qd.dat.
   * @return A ready model or a LoadError identifying the failed directory or file.
   * @details Relative paths resolve against the working directory at load time.
   *          This call never searches alternative locations. All three files must
   *          be present even if the model will only be used for quiet winds.
   * @note Loading allocates storage. Subsequent evaluation needs no open files.
   */
  [[nodiscard]] static std::expected<Model, LoadError> load(const std::filesystem::path& data_dir);

  /**
   * @brief Evaluate horizontal wind in the local geographic frame.
   * @param[in] query Geodetic point, day and UT with QuietOnly or current ThreeHourAp.
   * @return North and east winds in m/s or a Status describing the failure.
   * @details A valid three-hour ap, including zero, adds the geographic disturbance.
   *          Omitting the activity or any coordinate gives Status::InvalidInput.
   *          Nonfinite computed winds give Status::NumericalError.
   * @note Evaluation performs no heap allocation.
   */
  [[nodiscard]] std::expected<Winds, Status> evaluate(const Query& query) const noexcept;

  /**
   * @brief Evaluate independent points in order using caller-provided storage.
   * @param[in] input Geographic queries in the desired output order.
   * @param[out] output One wind pair per input row, with the same length as input.
   * @return Success or a BatchError identifying the failure and, when applicable, its row.
   * @details Empty spans succeed on a live model. A size mismatch or moved-from
   *          model leaves the entire output unchanged. A failing query stops the
   *          loop and leaves its row and all later rows untouched.
   * @note The loop runs on the calling thread without heap allocation.
   */
  [[nodiscard]] std::expected<void, BatchError> evaluate_batch(std::span<const Query> input,
                                                               std::span<Winds> output) const noexcept;

  /**
   * @brief Precompute wind terms shared by a vertical sweep.
   * @param[in] query Fixed time, geodetic latitude, longitude and activity.
   *                  Query::altitude_km is ignored and may be omitted.
   * @return An independent profile or a Status for invalid drivers, missing
   *         model state or nonfinite projections.
   * @note Preparation allocates shared storage. Supply each height to Profile::evaluate().
   */
  [[nodiscard]] std::expected<Profile, Status> prepare_profile(const Query& query) const;

  /**
   * @brief Evaluate DWM07B directly in quasi-dipole coordinates.
   * @param[in] query Magnetic local time, magnetic latitude and current three-hour Kp.
   * @return Magnetic north and east disturbance winds in m/s or a failure Status.
   * @details Local time wraps every 24 hours. This path omits the geographic
   *          rotation, height taper and quiet wind. It performs no heap allocation.
   */
  [[nodiscard]] std::expected<Winds, Status> magnetic_disturbance(const MagneticQuery& query) const noexcept;

  /**
   * @brief Inspect which files supplied the model coefficients.
   * @return An owned copy of the absolute file paths, or an empty optional after a move.
   */
  [[nodiscard]] std::optional<DataPaths> data_paths() const;

  /// @brief Opaque implementation type retained for compatibility with existing callers.
  using Impl = detail::Parameters;

  /**
   * @brief Load from a single explicit directory through the compatibility API.
   * @param[in] data_dir Required coefficient directory, overriding Options::data_dir.
   * @param[in] options Compatibility settings. Directory search is disabled for this call.
   * @return A loaded model or a structured Error describing the failure.
   * @see load()
   */
  [[nodiscard]] static Result<Model, Error> LoadFromDirectory(std::filesystem::path data_dir, Options options = {});

  /**
   * @brief Resolve a coefficient directory using the legacy search policy and load it.
   * @param[in] options Explicit directory override and permission to consult HWMPATH.
   * @return A loaded model or an Error from path resolution or coefficient loading.
   * @see ResolveDataPathsWithSearchPaths()
   */
  [[nodiscard]] static Result<Model, Error> LoadWithSearchPaths(Options options = {});

  /**
   * @brief Evaluate the legacy geographic query, preserving extended UT offsets.
   * @param[in] in YYDDD date, UT, geodetic point and three-hour ap.
   * @return Quiet plus disturbance winds in m/s, quiet winds alone for negative ap,
   *         or an Error on failure.
   */
  [[nodiscard]] Result<Winds, Error> TotalWinds(const Inputs& in) const;

  /**
   * @brief Evaluate only the quiet component at a geographic point.
   * @param[in] in Legacy inputs. The ap value must be finite but does not affect the quiet wind.
   * @return Geographic north and east quiet winds in m/s or an Error on failure.
   */
  [[nodiscard]] Result<Winds, Error> QuietWinds(const Inputs& in) const;

  /**
   * @brief Rotate the disturbance into the geographic frame and apply the altitude taper.
   * @param[in] in Legacy geographic inputs with the current three-hour ap.
   * @return Geographic disturbance in m/s, a zero pair for negative ap or an Error on failure.
   */
  [[nodiscard]] Result<Winds, Error> DisturbanceWindsGeo(const Inputs& in) const;

  /**
   * @brief Evaluate the magnetic disturbance through the legacy interface.
   * @param[in] mlt_h Finite magnetic local time in hours, periodic over 24 hours.
   * @param[in] mlat_deg Quasi-dipole latitude in degrees from −90 to 90.
   * @param[in] kp Finite Kp. The disturbance basis saturates outside [0, 8].
   * @return Magnetic north and east disturbance in m/s or an Error on failure.
   * @see magnetic_disturbance()
   */
  [[nodiscard]] Result<Winds, Error> DisturbanceWindsMag(double mlt_h, double mlat_deg, double kp) const;

  /**
   * @brief Forward a compatibility query to TotalWinds().
   * @param[in] in Geographic inputs using YYDDD and signed three-hour ap.
   * @return Geographic winds in m/s or the Error from TotalWinds().
   */
  [[nodiscard]] Result<Winds, Error> Evaluate(const Inputs& in) const;

private:
  /**
   * @brief Validate all coefficient files and prepare the shared model state.
   * @param[in] paths Absolute paths selected by a single directory resolution.
   * @return A fully initialized model or the first file error encountered.
   */
  [[nodiscard]] static Result<Model, Error> LoadFromResolvedPaths(DataPaths paths);

  /**
   * @brief Take ownership of a validated parameter set.
   * @param[in] impl Immutable coefficients and recurrence tables.
   */
  explicit Model(std::shared_ptr<const Impl> impl) : impl_(std::move(impl)) {}
  std::shared_ptr<const Impl> impl_; ///< Shared parameters, empty after a move.
};

} // namespace hwm14
