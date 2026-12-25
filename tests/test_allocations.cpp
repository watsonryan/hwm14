/**
 * @file test_allocations.cpp
 * @brief Count ordinary C++ allocations during evaluation after model and profile construction.
 * @author Watson
 */
#include "hwm14/model.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <new>

namespace {
/// @brief Ordinary allocation requests observed on the calling thread.
thread_local std::size_t allocations{};
}

/// @brief Count one allocation, reserving at least one byte even for an empty request.
/// @param[in] size Requested size in bytes.
/// @return Storage supplied by the C allocator.
/// @throws std::bad_alloc If storage cannot be obtained.
void* operator new(std::size_t size) {
  ++allocations;
  if (void* p = std::malloc(size ? size : 1))
    return p;
  throw std::bad_alloc{};
}
/// @brief Release storage acquired by the counting allocator.
/// @param[in] p Storage to release or a null pointer.
void operator delete(void* p) noexcept {
  std::free(p);
}
/// @brief Release storage when the compiler also supplies the unused byte count.
/// @param[in] p Storage to release or a null pointer.
void operator delete(void* p, std::size_t) noexcept {
  std::free(p);
}
/// @brief Include array allocations in the same counter as scalar allocations.
/// @param[in] size Array storage request in bytes.
/// @return Storage from the counting allocator.
/// @throws std::bad_alloc If storage cannot be obtained.
void* operator new[](std::size_t size) {
  return ::operator new(size);
}
/// @brief Release counted array storage through the scalar deallocator.
/// @param[in] p Array storage to release or a null pointer.
void operator delete[](void* p) noexcept {
  ::operator delete(p);
}
/// @brief Release counted array storage while ignoring the compiler-supplied byte count.
/// @param[in] p Array storage to release or a null pointer.
void operator delete[](void* p, std::size_t) noexcept {
  ::operator delete(p);
}

/// @brief Check scalar, batch, magnetic and prepared calls while excluding the cost of preparing a profile.
/// @return Zero for matching outputs and zero counted allocations or a nonzero code for the failure.
int main() {
  using namespace hwm14;
  const auto model = Model::load(std::filesystem::path(HWM14_SOURCE_DIR) / "testdata");
  if (!model)
    return 1;
  const std::size_t start = allocations;
  std::array<Query, 8> queries{};
  std::array<Winds, 8> out{};
  constexpr std::array heights{0., 100., 125., 167., 200., 250., 400., 1000.};
  for (std::size_t i = 0; i < queries.size(); ++i) {
    queries[i] = {150, 43200, heights[i], -45, -85, ThreeHourAp{80}};
    if (!model->evaluate(queries[i]))
      return 2;
  }
  if (!model->evaluate_batch(queries, out) || !model->magnetic_disturbance({3, 45, 6}))
    return 3;
  const auto scalar = allocations - start;
  const auto profile = model->prepare_profile(queries.front());
  if (!profile)
    return 4;
  const auto prepared = allocations;
  for (std::size_t i = 0; i < queries.size(); ++i)
    if (profile->evaluate(heights[i]) != out[i])
      return 5;
  const auto sweep = allocations - prepared;
  std::cout << "scalar, batch and magnetic allocations " << scalar << " profile sweep allocations " << sweep << '\n';
  return scalar == 0 && sweep == 0 ? 0 : 6;
}
