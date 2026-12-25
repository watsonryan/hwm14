/**
 * @file test_modern.cpp
 * @brief Exercise typed C++23 queries, checked errors and the batch output contract.
 * @author Watson
 */
#include "hwm14/hwm14.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <utility>

/// @brief Report the failed expression and its source location, then stop the test.
/// @param[in] condition Expression evaluated once and required to hold.
#define CHECK(condition)                                                                                               \
  do {                                                                                                                 \
    if (!(condition)) {                                                                                                \
      std::cerr << __FILE__ << ':' << __LINE__ << " failed " #condition "\n";                                          \
      return 1;                                                                                                        \
    }                                                                                                                  \
  } while (false)

/// @brief Verify path diagnostics, activity selection, invalid input rejection, partial writes and model moves.
/// @return Zero when all checks pass or 1 at the first failed condition.
int main() {
  using namespace hwm14;
  const auto dir = std::filesystem::path(HWM14_SOURCE_DIR) / "testdata";
  const auto bad = Model::load(dir / "missing");
  CHECK(!bad && bad.error().status == Status::DataNotFound && !bad.error().path.empty());
  const auto missing = dir / u8"absent-\u03a9";
  const auto unicode = Model::load(missing);
  CHECK(!unicode && unicode.error().path == missing / "hwm123114.bin");
  const auto saved = Model::load(std::filesystem::proximate(dir)).value().data_paths();
  CHECK(saved && saved->hwm_bin.is_absolute() && std::filesystem::equivalent(saved->hwm_bin, dir / "hwm123114.bin"));
  auto model = Model::load(dir);
  CHECK(model);
  const Query q{.day_of_year = 150,
                .ut_seconds = 43200,
                .altitude_km = 250,
                .latitude_deg = -45,
                .longitude_deg = -85,
                .activity = ThreeHourAp{80}};
  const auto sample = model->evaluate(q);
  CHECK(sample && std::abs(sample->north_mps() - 40.408) < .001 && std::abs(sample->east_mps() + 87.560) < .001);
  auto quiet = q;
  quiet.activity = QuietOnly{};
  const auto baseline = model->evaluate(quiet);
  CHECK(baseline && std::abs(baseline->north_mps() + 4.15) < .001 && std::abs(baseline->east_mps() + 68.595) < .001);
  auto zero = q;
  zero.activity = ThreeHourAp{0};
  CHECK(model->evaluate(zero) && model->evaluate(zero) != baseline);
  CHECK(!model->evaluate({}));
  const auto nan = std::numeric_limits<double>::quiet_NaN();
  for (double value : {nan, std::numeric_limits<double>::infinity(), -1., 401.}) {
    auto invalid = q;
    invalid.activity = ThreeHourAp{value};
    const auto error = model->evaluate(invalid);
    CHECK(!error && error.error() == Status::InvalidInput);
  }
  for (int day : {0, 367, 95150}) {
    auto invalid = q;
    invalid.day_of_year = day;
    CHECK(!model->evaluate(invalid));
  }
  for (auto member : {&Query::ut_seconds, &Query::latitude_deg, &Query::longitude_deg, &Query::altitude_km}) {
    auto invalid = q;
    invalid.*member = nan;
    CHECK(!model->evaluate(invalid));
  }
  auto invalid = q;
  invalid.activity = {};
  CHECK(!model->evaluate(invalid));
  invalid = q;
  invalid.ut_seconds = 86400;
  CHECK(!model->evaluate(invalid));
  invalid = q;
  invalid.latitude_deg = -90.01;
  CHECK(!model->evaluate(invalid));
  invalid = q;
  invalid.longitude_deg = 360.01;
  CHECK(!model->evaluate(invalid));
  invalid = q;
  invalid.altitude_km = -0.01;
  CHECK(!model->evaluate(invalid));

  std::array input{q, quiet, zero};
  std::array<Winds, 3> output{};
  CHECK(model->evaluate_batch(input, output));
  CHECK(output[0] == *sample && output[1] == *baseline && output[2] == model->evaluate(zero).value());
  CHECK(model->evaluate_batch({}, {}));
  output.fill({});
  const auto short_buffer = model->evaluate_batch(input, std::span(output).first(1));
  CHECK(!short_buffer && !short_buffer.error().index && output[0] == Winds{});
  input[1] = invalid;
  const auto failed = model->evaluate_batch(input, output);
  CHECK(!failed && failed.error().status == Status::InvalidInput && failed.error().index == 1);
  CHECK(output[0] == *sample && output[1] == Winds{} && output[2] == Winds{});

  const auto magnetic = model->magnetic_disturbance({.local_time_hours = 3, .latitude_deg = -90, .kp = 6});
  CHECK(magnetic && std::abs(magnetic->north_mps() - 157.613) < .001);
  CHECK(!model->magnetic_disturbance({0, 91, 2}));
  CHECK(!model->magnetic_disturbance({0, 50, 9.01}));
  CHECK(!model->magnetic_disturbance({0, 50, -1}));
  CHECK(!model->magnetic_disturbance({nan, 50, 0}));
  CHECK(model->magnetic_disturbance({-21, -90, 6}) == magnetic);

  auto live = std::move(*model);
  CHECK(live.evaluate(q) == sample);
  CHECK(!model->data_paths() && live.data_paths());
  const auto moved = model->evaluate(q);
  CHECK(!moved && moved.error() == Status::NotInitialized);
  CHECK(!model->evaluate_batch({}, {}));
  CHECK(!model->prepare_profile(q));
  CHECK(!model->magnetic_disturbance({3, -90, 6}));
}
