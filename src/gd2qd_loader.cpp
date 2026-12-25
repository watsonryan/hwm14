/**
 * @file gd2qd_loader.cpp
 * @brief Read the fixed-epoch quasi-dipole transform and validate all three coefficient columns.
 * @author Watson
 */

#include "hwm14/detail/gd2qd_loader.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <span>
#include <utility>

#include "hwm14/detail/fortran_unformatted.hpp"
#include "path_text.hpp"

namespace hwm14::detail {

Result<Gd2qdData, Error> LoadGd2qdData(const std::filesystem::path& path) {
  using Load = Result<Gd2qdData, Error>;
  std::ifstream in(path, std::ios::binary);
  if (!in.is_open()) {
    return Load::Err(
        MakeError(ErrorCode::kDataFileOpenFailed, "failed to open gd2qd.dat", PathText(path), "LoadGd2qdData"));
  }
  const auto invalid = [&](const char* reason) {
    return Load::Err(MakeError(ErrorCode::kDataFileParseFailed, reason, PathText(path), "LoadGd2qdData"));
  };

  Gd2qdData out;
  if (!ReadRecord(in, out.nmax, out.mmax, out.nterm, out.epoch, out.alt)) {
    return invalid("invalid GD2QD header record");
  }
  // The fitted geographic transform is fixed at epoch 1994 and altitude 250 km.
  if (out.nmax != 8 || out.mmax != 4 || out.nterm != 61 || out.epoch != 1994.0F || out.alt != 250.0F) {
    return invalid("unsupported GD2QD basis, epoch or altitude");
  }

  out.coeff_flat.resize(3 * static_cast<std::size_t>(out.nterm));
  if (!ReadRecord(in, std::span(out.coeff_flat)))
    return invalid("invalid GD2QD coefficient record");
  if (!std::ranges::all_of(out.coeff_flat, [](double c) { return std::isfinite(c); })) {
    return invalid("nonfinite GD2QD coefficients");
  }
  if (!AtEndOfFile(in))
    return invalid("unexpected data after GD2QD coefficients");
  return Load::Ok(std::move(out));
}

} // namespace hwm14::detail
