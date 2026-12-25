/**
 * @file test_concurrency.cpp
 * @brief Check deterministic concurrent access to one immutable model and one prepared profile.
 * @author Watson
 */
#include "hwm14/model.hpp"

#include <array>
#include <atomic>
#include <iostream>
#include <thread>

/// @brief Run eight workers with independent batch outputs and compare their winds with serial results.
/// @return Zero if all workers agree or a nonzero code for setup failure or a mismatch.
int main() {
  using namespace hwm14;
  const auto model = Model::load(std::filesystem::path(HWM14_SOURCE_DIR) / "testdata");
  if (!model)
    return 1;
  std::array<Query, 256> queries{};
  std::array<Winds, 256> serial{};
  for (std::size_t i = 0; i < queries.size(); ++i) {
    queries[i] = {int(i + 1),
                  double((i * 4903) % 86400),
                  double(i * 2),
                  double((i * 17) % 181) - 90,
                  double((31 * i) % 361) - 180,
                  ThreeHourAp{double((13 * i) % 401)}};
    if (i % 2 == 1)
      queries[i].activity = QuietOnly{};
    auto sample = model->evaluate(queries[i]);
    if (!sample)
      return 2;
    serial[i] = *sample;
  }
  const auto profile = model->prepare_profile(queries[100]);
  if (!profile)
    return 3;
  std::array<Winds, 256> levels{};
  for (std::size_t i = 0; i < levels.size(); ++i) {
    auto sample = profile->evaluate(queries[i].altitude_km);
    if (!sample)
      return 4;
    levels[i] = *sample;
  }
  std::atomic<unsigned> errors{};
  std::array<std::thread, 8> threads;
  for (std::size_t k = 0; k < threads.size(); ++k) {
    threads[k] = std::thread([&, k] {
      std::array<Winds, 256> out{};
      if (!model->evaluate_batch(queries, out) || out != serial)
        ++errors;
      for (std::size_t j = 0; j < queries.size() * 8; ++j) {
        const auto i = (k * 13 + j * 27) % queries.size();
        if (model->evaluate(queries[i]) != serial[i] || profile->evaluate(queries[i].altitude_km) != levels[i])
          ++errors;
      }
    });
  }
  for (auto& thread : threads)
    thread.join();
  if (errors != 0)
    std::cerr << errors << " concurrent mismatches\n";
  return errors == 0 ? 0 : 5;
}
