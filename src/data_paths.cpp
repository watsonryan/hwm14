/**
 * @file data_paths.cpp
 * @brief Resolve an explicit coefficient directory or select one complete legacy dataset.
 * @author Watson
 */

#include "hwm14/data_paths.hpp"
#include "path_text.hpp"

#include <cstdlib>
#include <vector>

namespace hwm14 {

namespace {

/// @brief Require all three coefficient files in a single directory.
/// @details Resolve the directory before constructing file names so a later change
/// of working directory cannot change the meaning of the paths stored by a model.
/// @param[in] base Candidate directory, absolute or relative to the working directory.
/// @return Absolute paths to three regular files, a missing-path error for an incomplete
/// dataset, or an open error if the filesystem cannot inspect a candidate file.
Result<DataPaths, Error> BuildPathsFromBase(const std::filesystem::path& base) {
  std::error_code ec;
  const auto dir = std::filesystem::absolute(base, ec);
  if (ec) {
    return Result<DataPaths, Error>::Err(MakeError(ErrorCode::kDataPathNotFound, "cannot resolve data directory",
                                                   detail::PathText(base), "BuildPathsFromBase"));
  }
  DataPaths paths{dir / "hwm123114.bin", dir / "dwm07b104i.dat", dir / "gd2qd.dat"};
  for (const auto* file : {&paths.hwm_bin, &paths.dwm_dat, &paths.gd2qd_dat}) {
    if (!std::filesystem::is_regular_file(*file, ec)) {
      if (ec && ec != std::errc::no_such_file_or_directory && ec != std::errc::not_a_directory) {
        return Result<DataPaths, Error>::Err(
            MakeError(ErrorCode::kDataFileOpenFailed, ec.message(), detail::PathText(*file), "BuildPathsFromBase"));
      }
      return Result<DataPaths, Error>::Err(MakeError(ErrorCode::kDataPathNotFound, "required model file unavailable",
                                                     detail::PathText(*file), "BuildPathsFromBase"));
    }
  }
  return Result<DataPaths, Error>::Ok(std::move(paths));
}

} // namespace

Result<DataPaths, Error> ResolveDataPathsFromDirectory(const std::filesystem::path& data_dir) {
  if (data_dir.empty()) {
    return Result<DataPaths, Error>::Err(
        MakeError(ErrorCode::kDataPathNotFound, "No data directory provided", {}, "ResolveDataPathsFromDirectory"));
  }
  return BuildPathsFromBase(data_dir);
}

Result<DataPaths, Error> ResolveDataPathsWithSearchPaths(const Options& options) {
  if (!options.data_dir.empty()) {
    return ResolveDataPathsFromDirectory(options.data_dir);
  }
  std::vector<std::filesystem::path> candidates;
  candidates.reserve(4);
  std::error_code ec;
  const auto cwd = std::filesystem::current_path(ec);
  if (!ec) {
    candidates.push_back(cwd);
    candidates.push_back(cwd / ".." / "Meta");
  }

  if (options.allow_env_hwmpath) {
#ifdef _WIN32
    const auto* env = _wgetenv(L"HWMPATH");
#else
    const auto* env = std::getenv("HWMPATH");
#endif
    if (env != nullptr && *env != 0) {
      candidates.emplace_back(env);
    }
  }

#ifdef HWM14_DEFAULT_DATA_DIR
  candidates.emplace_back(HWM14_DEFAULT_DATA_DIR);
#endif

  for (const auto& base : candidates) {
    const auto p = BuildPathsFromBase(base);
    if (p || p.error().code != ErrorCode::kDataPathNotFound) {
      return p;
    }
  }

  return Result<DataPaths, Error>::Err(MakeError(ErrorCode::kDataPathNotFound,
                                                 "No valid HWM14 data directory found in search paths", {},
                                                 "ResolveDataPathsWithSearchPaths"));
}

Result<DataPaths, Error> ResolveDataPaths(const Options& options) {
  return ResolveDataPathsWithSearchPaths(options);
}

} // namespace hwm14
