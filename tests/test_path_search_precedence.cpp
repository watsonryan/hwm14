/**
 * @file test_path_search_precedence.cpp
 * @brief Check data directory selection when explicit paths, local files and HWMPATH compete.
 * @author Watson
 */
#include <cstdlib>
#include <filesystem>
#include <string>

#include "hwm14/data_paths.hpp"
#include "hwm14/hwm14.hpp"
#include "loader_fixture.hpp"

namespace {
namespace fs = std::filesystem;

/// @brief Confirm that one directory supplies the entire resolved dataset.
/// @param[in] opt Explicit directory and environment search options.
/// @param[in] dir Directory expected to supply all three files.
/// @return True if resolution succeeds and every parent directory matches.
bool Selects(const hwm14::Options& opt, const fs::path& dir) {
  const auto paths = hwm14::ResolveDataPathsWithSearchPaths(opt);
  return paths && fs::equivalent(paths.value().hwm_bin.parent_path(), dir) &&
         fs::equivalent(paths.value().gd2qd_dat.parent_path(), dir) &&
         fs::equivalent(paths.value().dwm_dat.parent_path(), dir);
}

/// @brief Remove individual files and check how search precedence changes.
/// @param[in] work Current working directory containing the first complete dataset.
/// @param[in] meta Sibling Meta directory used after the working dataset becomes incomplete.
/// @param[in] env Directory named by HWMPATH and used for the explicit override check.
/// @return Zero on the expected selections or the number of the first failed check.
int CheckPaths(const fs::path& work, const fs::path& meta, const fs::path& env) {
  hwm14::Options opt{};
  if (!Selects(opt, work))
    return 1;

  // A partial dataset in the working directory must not override ../Meta.
  fs::remove(work / "gd2qd.dat");
  if (!Selects(opt, meta))
    return 2;

  opt.data_dir = work / "missing";
  const auto missing = hwm14::Model::LoadWithSearchPaths(opt);
  if (missing || missing.error().code != hwm14::ErrorCode::kDataPathNotFound)
    return 3;
  opt.data_dir = env;
  if (!Selects(opt, env))
    return 4;
  opt.data_dir.clear();

  fs::remove(meta / "hwm123114.bin");
  if (!Selects(opt, env))
    return 5;
  opt.allow_env_hwmpath = false;
  // A build may also have a source-data fallback enabled.
  if (Selects(opt, env))
    return 6;

  const auto strict = hwm14::Model::LoadFromDirectory(fs::path{});
  return !strict && strict.error().code == hwm14::ErrorCode::kDataPathNotFound ? 0 : 7;
}
} // namespace

/// @brief Build independent datasets and exercise search order with a Unicode environment path.
/// @return Zero for the expected selection or a nonzero code identifying a setup or precedence failure.
int main() {
  const hwm14::test::TemporaryDirectory tmp;
  const auto work = tmp.path() / "work";
  const auto meta = tmp.path() / "Meta";
  const auto env = tmp.path() / u8"env-\u98ce";
  for (const auto& directory : {work, meta, env})
    hwm14::test::CopyDataset(directory);

  // This test runs as its own process, so HWMPATH cannot affect other tests.
#if defined(_WIN32)
  if (_wputenv_s(L"HWMPATH", env.c_str()) != 0)
    return 8;
#else
  if (setenv("HWMPATH", env.string().c_str(), 1) != 0)
    return 8;
#endif
  const auto old_cwd = fs::current_path();
  fs::current_path(work);
  const int result = CheckPaths(work, meta, env);
  fs::current_path(old_cwd);
  return result;
}
