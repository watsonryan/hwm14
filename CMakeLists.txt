## @file CMakeLists.txt
# @brief Build and install the HWM14 C++23 library and optional development targets.
# @author Watson
cmake_minimum_required(VERSION 3.25)

project(hwm14_cpp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

option(HWM14_BUILD_TESTS "Build tests" ${PROJECT_IS_TOP_LEVEL})
option(HWM14_BUILD_EXAMPLES "Build examples" ${PROJECT_IS_TOP_LEVEL})
option(HWM14_INSTALL "Generate install rules and package exports" ${PROJECT_IS_TOP_LEVEL})
option(HWM14_USE_SOURCE_DATA "Search the source testdata directory as a last resort" OFF)
option(HWM14_WARNINGS_AS_ERRORS "Treat HWM14 compiler warnings as errors" OFF)
option(HWM14_BUILD_VALIDATION "Build the optional comparison driver and numerical validation checks" OFF)
option(HWM14_BUILD_BENCHMARKS "Build the throughput benchmark" OFF)
option(HWM14_BUILD_DOCS "Enable the strict Doxygen reference target" OFF)
option(HWM14_STRICT_FP "Use strict floating-point flags" ON)
option(HWM14_ENABLE_PROFILE "Enable profiling-oriented flags" OFF)
set(HWM14_SANITIZER "" CACHE STRING "Sanitizer: , address, undefined, thread")

include(cmake/warnings.cmake)
include(cmake/sanitizers.cmake)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(hwm14
  src/model.cpp
  src/physics/coefficients.cpp
  src/physics/harmonics.cpp
  src/physics/coordinates.cpp
  src/physics/quiet_winds.cpp
  src/physics/disturbance.cpp
  src/error_utils.cpp
  src/data_paths.cpp
  src/hwm_bin_loader.cpp
  src/gd2qd_loader.cpp
  src/dwm_loader.cpp
  src/time_utils.cpp
)

add_library(hwm14::hwm14 ALIAS hwm14)

target_compile_features(hwm14 PUBLIC cxx_std_23)
target_sources(hwm14 PUBLIC FILE_SET HEADERS BASE_DIRS include FILES
  include/hwm14/data_paths.hpp
  include/hwm14/error.hpp
  include/hwm14/hwm14.hpp
  include/hwm14/input.hpp
  include/hwm14/model.hpp
  include/hwm14/status.hpp
  include/hwm14/logging.hpp
  include/hwm14/result.hpp
  include/hwm14/types.hpp
)

if(HWM14_USE_SOURCE_DATA)
  target_compile_definitions(hwm14 PRIVATE HWM14_DEFAULT_DATA_DIR="${PROJECT_SOURCE_DIR}/testdata")
endif()

if(HWM14_STRICT_FP)
  hwm14_apply_strict_fp_flags(hwm14)
endif()

hwm14_apply_common_warnings(hwm14)
hwm14_apply_runtime_flags(hwm14)

function(hwm14_program name source)
  add_executable(${name} "${source}")
  target_link_libraries(${name} PRIVATE hwm14::hwm14)
  hwm14_apply_common_warnings(${name})
  hwm14_apply_runtime_flags(${name})
endfunction()

if(HWM14_BUILD_EXAMPLES)
  hwm14_program(hwm14_cli examples/hwm14_cli.cpp)
  hwm14_program(hwm14_batch_cli examples/hwm14_batch_cli.cpp)
  hwm14_program(hwm14_profile_cli examples/profile.cpp)
  hwm14_program(hwm14_sample examples/sample.cpp)
endif()

if(HWM14_BUILD_BENCHMARKS)
  hwm14_program(hwm14_perf_benchmark benchmarks/hwm14_perf_benchmark.cpp)
  target_compile_definitions(hwm14_perf_benchmark PRIVATE HWM14_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()

if(HWM14_INSTALL)
  install(TARGETS hwm14
    EXPORT hwm14Targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    FILE_SET HEADERS DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  )

  install(FILES LICENSE COPYING THIRD_PARTY_NOTICES.md docs/licensing.md DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/hwm14")

  set(HWM14_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/hwm14")

  write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/hwm14ConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMinorVersion
  )

  configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/hwm14Config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/hwm14Config.cmake"
    INSTALL_DESTINATION "${HWM14_INSTALL_CMAKEDIR}"
  )

  install(EXPORT hwm14Targets
    FILE hwm14Targets.cmake
    NAMESPACE hwm14::
    DESTINATION "${HWM14_INSTALL_CMAKEDIR}"
  )

  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/hwm14Config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/hwm14ConfigVersion.cmake"
    DESTINATION "${HWM14_INSTALL_CMAKEDIR}"
  )
endif()

if(HWM14_BUILD_DOCS)
  find_package(Doxygen REQUIRED)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in"
    "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    @ONLY
  )
  set(html "${CMAKE_CURRENT_BINARY_DIR}/docs/html")
  add_custom_target(hwm14_docs
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_documentation.cmake"
    COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    # Keep relative links on the README landing page usable offline.
    COMMAND "${CMAKE_COMMAND}" -E copy_directory examples "${html}/examples"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different LICENSE COPYING CMakePresets.json "${html}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${html}/.github/workflows"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different .github/workflows/ci.yml "${html}/.github/workflows"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Checking and generating the HWM14 API, implementation and validation reference"
    VERBATIM
  )
endif()

if(HWM14_BUILD_TESTS)
  include(CTest)
  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()

if(HWM14_BUILD_VALIDATION)
  add_subdirectory(validation)
endif()
