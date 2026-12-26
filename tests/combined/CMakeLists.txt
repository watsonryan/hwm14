## @file CMakeLists.txt
# @brief Exercise HWM14 and NRLMSIS 2.1 through their installed CMake packages.
# @author Watson
cmake_minimum_required(VERSION 3.25)
project(atmosphere_consumer LANGUAGES CXX)

find_package(hwm14 0.1 CONFIG REQUIRED)
find_package(msis21 0.3 CONFIG REQUIRED COMPONENTS core)

add_executable(atmosphere main.cpp)
set_target_properties(atmosphere PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(atmosphere PRIVATE hwm14::hwm14 msis21::msis21)

set(HWM14_DATA_DIR "" CACHE PATH "Directory containing the three HWM14 coefficient files")
set(MSIS21_PARM "" CACHE FILEPATH "Path to the NRLMSIS 2.1 coefficient file")
if(HWM14_DATA_DIR OR MSIS21_PARM)
  if(NOT IS_DIRECTORY "${HWM14_DATA_DIR}" OR NOT EXISTS "${MSIS21_PARM}")
    message(FATAL_ERROR "Provide both HWM14_DATA_DIR and MSIS21_PARM for the interoperability test")
  endif()
  enable_testing()
  add_test(NAME atmosphere_si COMMAND atmosphere "${HWM14_DATA_DIR}" "${MSIS21_PARM}")
endif()
