## @file CMakeLists.txt
# @brief Build a separate consumer using the installed or embedded library.
# @author Watson
cmake_minimum_required(VERSION 3.25)
project(hwm14_package_consumer LANGUAGES CXX)

# The library must upgrade a caller's older default.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)

if(HWM14_SOURCE)
  add_subdirectory("${HWM14_SOURCE}" library)
  if(TARGET hwm14_cli OR TARGET hwm14_api_smoke OR HWM14_INSTALL OR HWM14_BUILD_TESTS)
    message(FATAL_ERROR "Embedded builds must opt in to development and install targets")
  endif()
elseif(HWM14_PACKAGE_DIR)
  find_package(hwm14 0.1 CONFIG REQUIRED PATHS "${HWM14_PACKAGE_DIR}" NO_DEFAULT_PATH)
  # Each installed header must compile as the first header in a translation unit.
  file(GLOB_RECURSE headers RELATIVE "${HWM14_INCLUDE_DIR}" "${HWM14_INCLUDE_DIR}/hwm14/*.hpp")
  if(NOT headers OR EXISTS "${HWM14_INCLUDE_DIR}/hwm14/detail")
    message(FATAL_ERROR "Missing public headers or installed detail headers")
  endif()
  foreach(header IN LISTS headers)
    string(MAKE_C_IDENTIFIER "${header}" unit)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${unit}.cpp" "#include <${header}>\n")
    list(APPEND units "${CMAKE_CURRENT_BINARY_DIR}/${unit}.cpp")
  endforeach()
  add_library(public_headers OBJECT ${units})
  target_link_libraries(public_headers PRIVATE hwm14::hwm14)
else()
  find_package(hwm14 CONFIG REQUIRED)
endif()

add_executable(hwm14_package_consumer main.cpp)
target_link_libraries(hwm14_package_consumer PRIVATE hwm14::hwm14)
if(HWM14_DATA_DIR)
  enable_testing()
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/empty")
  add_test(NAME reference COMMAND hwm14_package_consumer "${HWM14_DATA_DIR}")
  set_tests_properties(reference PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/empty")
endif()
