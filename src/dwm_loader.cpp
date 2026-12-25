/**
 * @file dwm_loader.cpp
 * @brief Validate DWM07B record sizes, harmonic selectors, weights and transition width.
 * @author Watson
 */

#include "hwm14/detail/dwm_loader.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <span>
#include <utility>

#include "hwm14/detail/fortran_unformatted.hpp"
#include "path_text.hpp"

namespace hwm14::detail {

Result<DwmData, Error> LoadDwmData(const std::filesystem::path& path) {
  using Load = Result<DwmData, Error>;
  std::ifstream in(path, std::ios::binary);
  if (!in.is_open()) {
    return Load::Err(
        MakeError(ErrorCode::kDataFileOpenFailed, "failed to open dwm07b104i.dat", PathText(path), "LoadDwmData"));
  }
  const auto invalid = [&](const char* reason) {
    return Load::Err(MakeError(ErrorCode::kDataFileParseFailed, reason, PathText(path), "LoadDwmData"));
  };

  DwmData out;
  if (!ReadRecord(in, out.nterm, out.mmax, out.nmax))
    return invalid("invalid DWM header record");
  if (out.nterm != 300 || out.mmax != 3 || out.nmax != 10)
    return invalid("unsupported DWM basis");

  out.termarr_flat.resize(3 * static_cast<std::size_t>(out.nterm));
  if (!ReadRecord(in, std::span(out.termarr_flat)))
    return invalid("invalid DWM term record");

  // DWM07B has 128 vector harmonics, three Kp weights and one latitude weight.
  // A selector of 999 omits the corresponding factor.
  const auto valid_selector = [](int index, int count) { return index == 999 || (index >= 0 && index < count); };
  for (std::size_t i = 0; i < out.termarr_flat.size(); i += 3) {
    if (!valid_selector(out.termarr_flat[i], 128) || !valid_selector(out.termarr_flat[i + 1], 3) ||
        !valid_selector(out.termarr_flat[i + 2], 1)) {
      return invalid("invalid DWM term selector");
    }
  }

  out.coeff.resize(static_cast<std::size_t>(out.nterm));
  if (!ReadRecord(in, std::span(out.coeff)))
    return invalid("invalid DWM coefficient record");
  if (!std::ranges::all_of(out.coeff, [](float c) { return std::isfinite(c); })) {
    return invalid("nonfinite DWM coefficients");
  }
  if (!ReadRecord(in, out.twidth) || out.twidth != 4.0F)
    return invalid("invalid DWM transition width");
  if (!AtEndOfFile(in))
    return invalid("unexpected data after DWM transition width");
  return Load::Ok(std::move(out));
}

} // namespace hwm14::detail
