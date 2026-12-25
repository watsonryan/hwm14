/**
 * @file hwm14_perf_benchmark.cpp
 * @brief Measure throughput for varying observations and repeated heights at one location.
 * @author Watson
 */
#include "hwm14/hwm14.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace hwm14;

/// @brief Read a positive benchmark count from the environment.
/// @param[in] name Name of the environment variable.
/// @param[in] fallback Count to use when the variable is absent.
/// @return The configured count or the fallback.
/// @throws std::invalid_argument If the supplied text is not an integer from 1 through 1000000.
int Setting(const char* name, int fallback) {
  const char* raw = std::getenv(name);
  if (!raw)
    return fallback;
  const std::string_view text(raw);
  int value{};
  const auto [end, error] = std::from_chars(raw, raw + text.size(), value);
  if (error != std::errc{} || end != raw + text.size() || value < 1 || value > 1000000)
    throw std::invalid_argument(name);
  return value;
}

/// @brief Combine both wind components for the benchmark checksum.
/// @param[in] w Wind sample in m/s.
/// @return Signed sum of the north and east components.
double Sum(Winds w) {
  return w.north_mps() + w.east_mps();
}

/// @brief Warm up one workload and report median, minimum and maximum nanoseconds per evaluation.
/// @tparam Work Nullary callable returning the checksum for one pass.
/// @param[in] name Workload label in the timing report.
/// @param[in] iterations Number of passes per timed trial.
/// @param[in] size Number of wind evaluations per pass.
/// @param[in] work Workload to repeat for each of five trials.
/// @return Sum of the five trial checksums, excluding warm-up.
/// @throws std::runtime_error If the warm-up or a trial produces a nonfinite result.
template <class Work> double Measure(std::string_view name, int iterations, std::size_t size, Work work) {
  std::array<double, 5> timings{};
  const double warmup = work();
  double checksum = 0;
  for (auto& elapsed : timings) {
    double result = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int j = 0; j < iterations; ++j)
      result += work();
    const auto end = std::chrono::steady_clock::now();
    elapsed = std::chrono::duration<double, std::nano>(end - start).count() / (double(iterations) * size);
    if (!std::isfinite(result) || !std::isfinite(warmup))
      throw std::runtime_error("nonfinite result");
    checksum += result;
  }
  std::ranges::sort(timings);
  std::cout << name << " ns_per_eval=" << timings[2] << " min=" << timings.front() << " max=" << timings.back()
            << " checksum=" << std::setprecision(14) << checksum << std::setprecision(7) << '\n';
  return checksum;
}
} // namespace

/// @brief Time scalar, batch, quiet and vertical evaluations and compare equivalent workload checksums.
/// @return Zero on agreement, 1 for a load failure or 2 for an invalid setting or failed benchmark.
int main() try {
  using namespace hwm14;
  const int samples = Setting("HWM14_PERF_SAMPLES", 64);
  const int iterations = Setting("HWM14_PERF_ITERATIONS", 250);
  const auto model = Model::load(std::filesystem::path(HWM14_SOURCE_DIR) / "testdata");
  if (!model) {
    std::cerr << model.error().message << '\n';
    return 1;
  }
  std::cout << "samples=" << samples << " iterations=" << iterations << " trials=5\n";
  std::vector<Query> orbit;
  for (int i = 0; i < samples; ++i) {
    orbit.push_back({1 + (i * 13) % 365, double((i * 1234) % 86400), 100. + (i * 17) % 400, -80. + (i * 9) % 160,
                     -180. + (i * 23) % 360, ThreeHourAp{double((i * 7) % 200)}});
  }
  const auto scalar = [&](const auto& queries) {
    double total = 0;
    for (const auto& q : queries)
      total += Sum(model->evaluate(q).value());
    return total;
  };
  const double single = Measure("scalar", iterations, orbit.size(), [&] { return scalar(orbit); });
  std::vector<Winds> out(orbit.size());
  const double batch = Measure("batch", iterations, orbit.size(), [&] {
    model->evaluate_batch(orbit, out).value();
    double total = 0;
    for (auto w : out)
      total += Sum(w);
    return total;
  });

  std::vector<Query> vertical(orbit.size(), Query{150, 43200, 0, -45, -85, ThreeHourAp{80}});
  for (std::size_t i = 0; i < vertical.size(); ++i)
    vertical[i].altitude_km = 500. * i / vertical.size();
  const double repeated = Measure("vertical_scalar", iterations, vertical.size(), [&] { return scalar(vertical); });
  const auto profile = model->prepare_profile(vertical.front()).value();
  const auto sweep = [&](const Profile& p) {
    double total = 0;
    for (const auto& q : vertical)
      total += Sum(p.evaluate(q.altitude_km).value());
    return total;
  };
  const double prepared = Measure("profile", iterations, vertical.size(), [&] { return sweep(profile); });
  const double with_setup = Measure("profile_with_setup", iterations, vertical.size(),
                                    [&] { return sweep(model->prepare_profile(vertical.front()).value()); });
  for (auto& q : orbit)
    q.activity = QuietOnly{};
  Measure("quiet", iterations, orbit.size(), [&] { return scalar(orbit); });
  if (single != batch || repeated != prepared || repeated != with_setup)
    throw std::runtime_error("scalar and optimized checksums differ");
} catch (const std::exception& e) {
  std::cerr << "Benchmark failed " << e.what() << '\n';
  return 2;
}
