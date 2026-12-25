## @file CMakeLists.txt
# @brief Register offline checks and optional comparisons against local Fortran sources.
# @author Watson
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

set(HWM14_FORTRAN_SOURCE "" CACHE PATH "Local FORT_HWM14 checkout for full numerical validation")

add_executable(hwm14_parity driver.cpp)
target_link_libraries(hwm14_parity PRIVATE hwm14::hwm14)
target_compile_definitions(hwm14_parity PRIVATE
  HWM14_PARITY_BUILD="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} $<CONFIG> HWM14_STRICT_FP=${HWM14_STRICT_FP}")
hwm14_apply_common_warnings(hwm14_parity)
hwm14_apply_runtime_flags(hwm14_parity)

set(offline "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_compare.py"
    "$<TARGET_FILE:hwm14_parity>")
if(HWM14_BUILD_TESTS AND BUILD_TESTING)
  add_test(NAME hwm14_validation_offline COMMAND ${offline})
endif()

if(HWM14_FORTRAN_SOURCE)
  set(parity "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/compare.py"
      --driver "$<TARGET_FILE:hwm14_parity>" --fortran-source "${HWM14_FORTRAN_SOURCE}"
      --output-dir "${CMAKE_CURRENT_BINARY_DIR}/report")
  if(HWM14_BUILD_TESTS AND BUILD_TESTING)
    add_test(NAME hwm14_validation_fortran COMMAND ${parity})
  endif()
  add_custom_target(hwm14_validate COMMAND ${offline} COMMAND ${parity}
    DEPENDS hwm14_parity USES_TERMINAL VERBATIM)
else()
  add_custom_target(hwm14_validate COMMAND ${offline}
    DEPENDS hwm14_parity USES_TERMINAL VERBATIM)
endif()
