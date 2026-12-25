/**
 * @file test_model_load_validation.cpp
 * @brief Check model diagnostics for malformed binary data in a directory with a Unicode name.
 * @author Watson
 */
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "hwm14/hwm14.hpp"
#include "loader_fixture.hpp"

namespace {
namespace fs = std::filesystem;

/// @brief Attempt both model loaders on a corrupted dataset and restore the original file.
/// @param[in] file Modified file in the private test directory.
/// @return True if both loaders identify the file and report the expected parse failure.
bool Rejects(const fs::path& file) {
  const auto modern = hwm14::Model::load(file.parent_path());
  const auto result = hwm14::Model::LoadFromDirectory(file.parent_path());
  fs::copy_file(hwm14::test::kSource / file.filename(), file, fs::copy_options::overwrite_existing);
  if (modern || modern.error().status != hwm14::Status::InvalidData || modern.error().path != file ||
      modern.error().message.empty()) {
    std::cerr << "Expected InvalidData naming " << file << '\n';
    return false;
  }
  const auto utf8 = file.u8string();
  const std::string expected(utf8.begin(), utf8.end());
  if (result || result.error().code != hwm14::ErrorCode::kDataFileParseFailed ||
      result.error().detail != expected || result.error().location.empty()) {
    std::cerr << "Expected a parse error naming " << file << '\n';
    return false;
  }
  return true;
}

/// @brief Overwrite one binary field in little-endian order and test both public loaders.
/// @tparam T Numeric type matching the field width on disk.
/// @param[in] file Private copy of a coefficient file.
/// @param[in] offset Zero-based byte position of the field.
/// @param[in] value Invalid value to encode independently of the library reader.
/// @return True if writing succeeded and both loaders rejected the modified file.
template <class T> bool RejectsField(const fs::path& file, std::streamoff offset, T value) {
  auto bytes = std::bit_cast<std::array<char, sizeof(T)>>(value);
  if constexpr (std::endian::native == std::endian::big)
    std::ranges::reverse(bytes);
  std::fstream out(file, std::ios::binary | std::ios::in | std::ios::out);
  out.seekp(offset);
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  out.close();
  if (out && Rejects(file))
    return true;
  std::cerr << "Failed field check at byte " << offset << " in " << file << '\n';
  return false;
}
} // namespace

/// @brief Alter file lengths, record markers, dimensions, spline metadata and coefficients in isolated copies.
/// @return Zero if both APIs reject the corrupted files and the restored dataset loads successfully.
int main() {
  const hwm14::test::TemporaryDirectory tmp;
  const auto directory = tmp.path() / u8"data-\u98ce";
  hwm14::test::CopyDataset(directory);
  if (!hwm14::Model::LoadFromDirectory(directory))
    return 1;

  // Both the stream file and the two sequential files have fixed lengths.
  for (const auto* name : hwm14::test::kFiles) {
    const auto file = directory / name;
    const auto size = fs::file_size(file);
    fs::resize_file(file, size - 1);
    if (!Rejects(file))
      return 2;
    fs::resize_file(file, size + 1);
    if (!Rejects(file))
      return 3;
  }

  constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
  constexpr auto infinity = std::numeric_limits<float>::infinity();
  const auto quiet = directory / "hwm123114.bin";
  // Eight integers, 37 knots, then 30 levels of order, count and coefficients.
  constexpr std::streamoff first_level = 8 * 4 + 37 * 8;
  constexpr std::streamoff first_coefficient = first_level + 10 * 4;
  const auto transitions = static_cast<std::streamoff>(fs::file_size(quiet)) - 10 * 8;
  if (!RejectsField(quiet, 28, std::int32_t{2}) || !RejectsField(quiet, 32 + 3 * 8, nan) ||
      !RejectsField(quiet, 32 + 5 * 8, 4.0) || !RejectsField(quiet, 32 + 31 * 8, 201.0) ||
      !RejectsField(quiet, first_level, std::int32_t{1}) ||
      !RejectsField(quiet, first_level + 9 * 4, std::int32_t{799}) || !RejectsField(quiet, first_coefficient, nan) ||
      !RejectsField(quiet, transitions, nan))
    return 4;

  const auto qd = directory / "gd2qd.dat";
  // The 20-byte QD header includes the epoch and altitude of the fitted transform.
  if (!RejectsField(qd, 0, std::int32_t{16}) || !RejectsField(qd, 12, std::int32_t{60}) ||
      !RejectsField(qd, 16, 1995.0F) || !RejectsField(qd, 20, infinity) || !RejectsField(qd, 24, std::int32_t{16}) ||
      !RejectsField(qd, 32, nan))
    return 5;

  const auto dwm = directory / "dwm07b104i.dat";
  // Each DWM term selects a vector harmonic, Kp spline and latitude weight.
  constexpr std::streamoff first_term = 24;
  constexpr std::streamoff first_dwm_coefficient = first_term + 300 * 3 * 4 + 8;
  const auto width = static_cast<std::streamoff>(fs::file_size(dwm)) - 8;
  if (!RejectsField(dwm, 4, std::int32_t{299}) || !RejectsField(dwm, first_term, std::int32_t{128}) ||
      !RejectsField(dwm, first_term + 4, std::int32_t{3}) || !RejectsField(dwm, first_term + 8, std::int32_t{1}) ||
      !RejectsField(dwm, first_dwm_coefficient, infinity) || !RejectsField(dwm, width, 0.0F) ||
      !RejectsField(dwm, width, 5.0F))
    return 6;

  return hwm14::Model::LoadFromDirectory(directory) ? 0 : 7;
}
