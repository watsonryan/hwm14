/**
 * @file data_paths.hpp
 * @brief Resolve all three HWM14 coefficient files in one directory.
 * @author Watson
 */
#pragma once

#include <filesystem>

#include "hwm14/error.hpp"
#include "hwm14/result.hpp"
#include "hwm14/types.hpp"

namespace hwm14 {

/// @brief Absolute paths to a single HWM14 coefficient set.
struct DataPaths {
  std::filesystem::path hwm_bin;   ///< Quiet wind coefficients in hwm123114.bin.
  std::filesystem::path dwm_dat;   ///< DWM07B disturbance coefficients in dwm07b104i.dat.
  std::filesystem::path gd2qd_dat; ///< Geographic to quasi-dipole transformation in gd2qd.dat.
};

/**
 * @brief Check for a complete set of regular files in one directory.
 * @param[in] data_dir Nonempty directory, relative to the working directory or absolute.
 * @return Absolute paths or an Error for a missing or inaccessible path.
 * @note File contents are validated later by the model loader.
 */
[[nodiscard]] Result<DataPaths, Error> ResolveDataPathsFromDirectory(const std::filesystem::path& data_dir);

/**
 * @brief Select a single directory according to the legacy search order.
 * @param[in] options Directory override and permission to read HWMPATH.
 * @return The first complete set of paths or a resolution Error.
 * @details An explicit override is authoritative. Otherwise try the working
 *          directory, its sibling Meta directory, HWMPATH when allowed and
 *          finally the source fixtures when built with HWM14_USE_SOURCE_DATA.
 *          Missing files allow the search to continue. Access errors stop it.
 */
[[nodiscard]] Result<DataPaths, Error> ResolveDataPathsWithSearchPaths(const Options& options);

/**
 * @brief Apply the same search policy as ResolveDataPathsWithSearchPaths().
 * @param[in] options Directory override and environment policy.
 * @return Absolute coefficient paths or a resolution Error.
 */
[[nodiscard]] Result<DataPaths, Error> ResolveDataPaths(const Options& options);

} // namespace hwm14
