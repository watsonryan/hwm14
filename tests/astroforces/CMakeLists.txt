## @file CMakeLists.txt
# @brief Check the Astroforces CSV weather provider and wind adapter against HWM14.
# @author Watson
cmake_minimum_required(VERSION 3.25)
project(hwm14_adapter_check LANGUAGES CXX)
find_package(msis21 0.1 CONFIG REQUIRED COMPONENTS core frames)
find_package(hwm14 0.1 CONFIG REQUIRED)
set(ASTROFORCES_SOURCE_DIR "" CACHE PATH "Local astroforces checkout")
set(HWM14_DATA_DIR "" CACHE PATH "HWM14 coefficient directory")
if(NOT EXISTS "${ASTROFORCES_SOURCE_DIR}/libs/adapters/src/hwm14_adapter.cpp" OR NOT IS_DIRECTORY "${HWM14_DATA_DIR}")
  message(FATAL_ERROR "Supply ASTROFORCES_SOURCE_DIR and HWM14_DATA_DIR for this integration check")
endif()
add_executable(adapter_check check.cpp
    "${ASTROFORCES_SOURCE_DIR}/libs/adapters/src/hwm14_adapter.cpp"
    "${ASTROFORCES_SOURCE_DIR}/libs/space-weather/src/celestrak_csv_provider.cpp")
target_include_directories(adapter_check PRIVATE
    "${ASTROFORCES_SOURCE_DIR}/libs/core/include"
    "${ASTROFORCES_SOURCE_DIR}/libs/adapters/include"
    "${ASTROFORCES_SOURCE_DIR}/libs/space-weather/include")
target_compile_features(adapter_check PRIVATE cxx_std_23)
target_link_libraries(adapter_check PRIVATE hwm14::hwm14 msis21::frames)
enable_testing()
add_test(NAME current_ap COMMAND adapter_check "${HWM14_DATA_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/synthetic.csv")
