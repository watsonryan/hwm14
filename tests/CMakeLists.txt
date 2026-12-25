## @file CMakeLists.txt
# @brief Register numerical, API, concurrency and application tests.
# @author Watson
function(hwm14_test name source)
  hwm14_program(hwm14_${name} "${source}")
  target_compile_definitions(hwm14_${name} PRIVATE HWM14_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME hwm14_${name} COMMAND hwm14_${name})
endfunction()

foreach(name IN ITEMS data_paths_smoke path_search_precedence api_smoke model_load_validation
                      golden_csv_smoke golden_profiles_parity golden_dwm_parity modern profile vertical_transition)
  hwm14_test(${name} test_${name}.cpp)
endforeach()

foreach(name IN ITEMS hwm_bin_loader gd2qd_loader dwm_loader time_utils)
  hwm14_test(${name}_smoke test_${name}.cpp)
endforeach()

include(package_consumer/register.cmake)

find_package(Threads REQUIRED)
hwm14_test(concurrency test_concurrency.cpp)
target_link_libraries(hwm14_concurrency PRIVATE Threads::Threads)
hwm14_test(invariants test_invariants.cpp)
# The allocation test supplies its own operator new, which would conflict with some sanitizer runtimes.
if(NOT HWM14_SANITIZER AND NOT BUILD_SHARED_LIBS)
  hwm14_test(allocations test_allocations.cpp)
endif()

if(HWM14_BUILD_EXAMPLES)
  foreach(example IN ITEMS hwm14_batch_cli hwm14_profile_cli hwm14_sample)
    add_test(NAME ${example} COMMAND ${example} "${PROJECT_SOURCE_DIR}/testdata")
  endforeach()
  set_tests_properties(hwm14_profile_cli PROPERTIES PASS_REGULAR_EXPRESSION "250,40[.]407")
  add_test(NAME hwm14_cli_total COMMAND hwm14_cli "${PROJECT_SOURCE_DIR}/testdata" 95150 43200 250 -45 -85 80)
  set_tests_properties(hwm14_cli_total PROPERTIES PASS_REGULAR_EXPRESSION "meridional_mps=40[.]407")
  add_test(NAME hwm14_cli_quiet COMMAND hwm14_cli "${PROJECT_SOURCE_DIR}/testdata" 95150 43200 250 -45 -85)
  set_tests_properties(hwm14_cli_quiet PROPERTIES PASS_REGULAR_EXPRESSION "meridional_mps=-4[.]15")
  add_test(NAME hwm14_cli_malformed COMMAND hwm14_cli "${PROJECT_SOURCE_DIR}/testdata" 95150 43200 250junk -45 -85)
  set_tests_properties(hwm14_cli_malformed PROPERTIES WILL_FAIL TRUE)
endif()

if(HWM14_BUILD_BENCHMARKS)
  add_test(NAME hwm14_benchmark_smoke COMMAND hwm14_perf_benchmark)
  set_tests_properties(hwm14_benchmark_smoke PROPERTIES ENVIRONMENT "HWM14_PERF_SAMPLES=16;HWM14_PERF_ITERATIONS=2")
endif()
