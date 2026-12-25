## @file check.cmake
# @brief Verify a relocated installation and an isolated embedded build.
# @author Watson
cmake_minimum_required(VERSION 3.25)

function(run)
  execute_process(COMMAND ${ARGV} COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# Avoid stale find_package results and leftover headers from a previous install.
string(RANDOM LENGTH 10 suffix)
set(work "${BINARY}/consumer-${suffix}")
file(COPY "${SOURCE}/tests/package_consumer/CMakeLists.txt" "${SOURCE}/tests/package_consumer/main.cpp"
     DESTINATION "${work}/project")
foreach(name IN ITEMS hwm123114.bin dwm07b104i.dat gd2qd.dat)
  file(COPY "${SOURCE}/testdata/${name}" DESTINATION "${work}/data")
endforeach()

if(CONFIG)
  set(config_args --config "${CONFIG}")
  set(test_args -C "${CONFIG}")
endif()
run("${CMAKE_COMMAND}" --install "${BINARY}" --prefix "${work}/original" ${config_args})
file(RENAME "${work}/original" "${work}/relocated")
file(GLOB_RECURSE bundled_data "${work}/relocated/hwm123114.bin" "${work}/relocated/dwm07b104i.dat"
     "${work}/relocated/gd2qd.dat")
if(bundled_data)
  message(FATAL_ERROR "The installed package unexpectedly includes model coefficients: ${bundled_data}")
endif()
foreach(notice IN ITEMS LICENSE COPYING THIRD_PARTY_NOTICES.md licensing.md)
  if(NOT EXISTS "${work}/relocated/${DATA_DIR}/licenses/hwm14/${notice}")
    message(FATAL_ERROR "Missing installed notice ${notice}")
  endif()
endforeach()

set(generator_args -G "${GENERATOR}" "-DCMAKE_CXX_COMPILER=${CXX}")
if(PLATFORM)
  list(APPEND generator_args -A "${PLATFORM}")
endif()
if(TOOLSET)
  list(APPEND generator_args -T "${TOOLSET}")
endif()
foreach(mode IN ITEMS installed embedded)
  if(mode STREQUAL "installed")
    set(args "-DHWM14_PACKAGE_DIR=${work}/relocated/${PACKAGE_DIR}"
             "-DHWM14_INCLUDE_DIR=${work}/relocated/${INCLUDE_DIR}")
  else()
    set(args "-DHWM14_SOURCE=${SOURCE}")
  endif()
  run("${CMAKE_COMMAND}" -S "${work}/project" -B "${work}/${mode}" ${generator_args}
      "-DCMAKE_BUILD_TYPE=${CONFIG}" "-DHWM14_DATA_DIR=${work}/data" ${args})
  run("${CMAKE_COMMAND}" --build "${work}/${mode}" ${config_args} --parallel 3)
  run("${CMAKE_CTEST_COMMAND}" --test-dir "${work}/${mode}" ${test_args}
      --no-tests=error --output-on-failure)
endforeach()
file(REMOVE_RECURSE "${work}")
