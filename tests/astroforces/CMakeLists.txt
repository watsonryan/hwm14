## @file CMakeLists.txt
# @brief Check the Astroforces CSV weather provider and wind adapter against HWM14.
# @author Watson
cmake_minimum_required(VERSION 3.25)
project(hwm14_adapter_check LANGUAGES CXX)

set(ASTROFORCES_SOURCE_DIR "" CACHE PATH "Optional local Astroforces 0.3 source tree")
find_package(msis21 0.2 CONFIG REQUIRED COMPONENTS core frames)
find_package(hwm14 0.1 CONFIG REQUIRED)
set(HWM14_DATA_DIR "" CACHE PATH "HWM14 coefficient directory")
if(NOT IS_DIRECTORY "${HWM14_DATA_DIR}")
  message(FATAL_ERROR "Set HWM14_DATA_DIR to the HWM14 coefficient directory")
endif()
if(ASTROFORCES_SOURCE_DIR)
  set(ASTROFORCES_BUILD_HWM14 ON)
  add_subdirectory("${ASTROFORCES_SOURCE_DIR}" astroforces EXCLUDE_FROM_ALL)
else()
  find_package(astroforces 0.3 CONFIG REQUIRED COMPONENTS space_weather hwm14)
endif()
add_executable(adapter_check check.cpp)
target_compile_features(adapter_check PRIVATE cxx_std_23)
target_link_libraries(adapter_check PRIVATE astroforces::space_weather astroforces::hwm14 hwm14::hwm14 msis21::frames)
enable_testing()
add_test(NAME current_ap COMMAND adapter_check "${HWM14_DATA_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/synthetic.csv")
