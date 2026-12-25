/**
 * @file loader_fixture.hpp
 * @brief Provide private copies of the three coefficient files for isolated loader tests.
 * @author Watson
 */
#pragma once

#include <array>
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>

/// @brief Test utilities for isolating changes to model coefficient files.
namespace hwm14::test {

/// @brief Required quiet-wind, disturbance and coordinate transform filenames.
inline constexpr std::array kFiles{"hwm123114.bin", "dwm07b104i.dat", "gd2qd.dat"};
/// @brief Read-only reference directory used to seed and restore test copies.
inline const auto kSource = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata";

/// @brief Own a unique directory so concurrent test processes can modify separate datasets.
class TemporaryDirectory {
public:
  /// @brief Claim a fresh subdirectory of the system temporary directory.
  /// @throws std::runtime_error If all 32 candidate names are already in use.
  TemporaryDirectory() {
    const auto root = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::random_device random;
    for (int attempt = 0; attempt < 32; ++attempt) {
      path_ = root / ("hwm14-test-" + std::to_string(random()));
      if (std::filesystem::create_directory(path_))
        return;
    }
    throw std::runtime_error("Could not create a unique HWM14 test directory");
  }
  /// @brief Prevent multiple owners from deleting the same directory.
  TemporaryDirectory(const TemporaryDirectory&) = delete;
  /// @brief Keep the directory bound to its original owner.
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
  /// @brief Remove the directory tree without propagating cleanup errors.
  ~TemporaryDirectory() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }
  /// @brief Locate this test's writable directory.
  /// @return Absolute path valid for the lifetime of the owner.
  const std::filesystem::path& path() const {
    return path_;
  }

private:
  /// @brief Directory claimed by this instance and removed on destruction.
  std::filesystem::path path_;
};

/// @brief Copy all three reference files into a fresh dataset.
/// @param[in] destination Directory to create or populate without overwriting existing files.
/// @throws std::filesystem::filesystem_error If directory creation or a copy fails.
inline void CopyDataset(const std::filesystem::path& destination) {
  std::filesystem::create_directories(destination);
  for (const auto* file : kFiles) {
    std::filesystem::copy_file(kSource / file, destination / file);
  }
}

} // namespace hwm14::test
