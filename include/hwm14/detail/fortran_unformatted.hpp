/**
 * @file fortran_unformatted.hpp
 * @brief Little-endian readers for the HWM14 stream and sequential Fortran files.
 * @author Watson
 */
#pragma once

#include <bit>
#include <climits>
#include <concepts>
#include <cstdint>
#include <istream>
#include <limits>
#include <span>
#include <type_traits>

namespace hwm14::detail {

static_assert(CHAR_BIT == 8 && sizeof(float) == 4 && sizeof(double) == 8);
static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559);
static_assert(std::endian::native == std::endian::little || std::endian::native == std::endian::big);

/// @brief Scalar representations used by the three HWM14 coefficient files.
/// @tparam T Signed 32-bit integer or IEEE binary32 or binary64 floating-point type.
template <typename T>
concept FortranNumber = std::same_as<T, std::int32_t> || std::same_as<T, float> || std::same_as<T, double>;

/// @brief Read a contiguous array of little-endian scalars into caller-owned storage.
/// @details A big-endian host reverses each scalar's bytes after a complete read.
/// The caller determines the extent from the supported model layout.
/// @tparam T Scalar type of each element in the file.
/// @tparam N Fixed or dynamic span extent.
/// @param[in,out] in Binary stream positioned at the first element.
/// @param[out] values Storage for the decoded elements. Discard its contents on failure.
/// @return True if the stream supplied all requested bytes.
template <FortranNumber T, std::size_t N> bool ReadArray(std::istream& in, std::span<T, N> values) {
  if (!in.read(reinterpret_cast<char*>(values.data()), static_cast<std::streamsize>(values.size_bytes())))
    return false;
  if constexpr (std::endian::native == std::endian::big) {
    using Bits = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
    for (T& value : values) {
      value = std::bit_cast<T>(std::byteswap(std::bit_cast<Bits>(value)));
    }
  }
  return true;
}

/// @brief Decode consecutive fields without assuming padding between them.
/// @tparam T Scalar types in the order in which Fortran wrote the fields.
/// @param[in,out] in Binary stream positioned at the first field.
/// @param[out] fields Destinations for the decoded scalars. Discard the entire set on failure.
/// @return True if every field was read successfully.
template <FortranNumber... T> bool ReadFields(std::istream& in, T&... fields) {
  return (ReadArray(in, std::span(&fields, 1)) && ...);
}

/// @brief Check one signed 32-bit Fortran record marker against a known payload size.
/// @param[in,out] in Binary stream positioned at a leading or trailing byte count.
/// @param[in] expected Payload size in bytes, excluding both markers.
/// @return True for a complete, nonnegative count equal to the expected size.
inline bool ReadMarker(std::istream& in, std::size_t expected) {
  std::int32_t marker{};
  return ReadFields(in, marker) && marker >= 0 && static_cast<std::size_t>(marker) == expected;
}

/// @brief Decode a sequential record of packed scalars and check both byte counts.
/// @tparam T Scalar types in record order, which determine the expected byte count.
/// @param[in,out] in Binary stream positioned at the leading record marker.
/// @param[out] fields Destinations for the record fields. Discard all fields on failure.
/// @return True if the payload is complete and both markers match its size.
template <FortranNumber... T> bool ReadRecord(std::istream& in, T&... fields) {
  constexpr std::size_t bytes = (sizeof(T) + ...);
  return ReadMarker(in, bytes) && ReadFields(in, fields...) && ReadMarker(in, bytes);
}

/// @brief Decode a sequential array record whose size is fixed by the destination span.
/// @tparam T Scalar type of the array elements.
/// @tparam N Fixed or dynamic span extent.
/// @param[in,out] in Binary stream positioned at the leading record marker.
/// @param[out] values Array storage. Discard the contents if either marker or the payload is invalid.
/// @return True if both byte counts match the span and the entire array was read.
template <FortranNumber T, std::size_t N> bool ReadRecord(std::istream& in, std::span<T, N> values) {
  return ReadMarker(in, values.size_bytes()) && ReadArray(in, values) && ReadMarker(in, values.size_bytes());
}

/// @brief Check for trailing bytes after all expected fields have been read.
/// @param[in,out] in Binary stream whose end-of-file flag may be set by the check.
/// @return True at end of file with no bad stream state.
inline bool AtEndOfFile(std::istream& in) {
  return in.peek() == std::istream::traits_type::eof() && in.eof() && !in.bad();
}

} // namespace hwm14::detail
