## @file warnings.cmake
# @brief Enable the compiler warning policy for a single HWM14 target.
# @author Watson
function(hwm14_apply_common_warnings target_name)
  set_target_properties(${target_name} PROPERTIES COMPILE_WARNING_AS_ERROR "${HWM14_WARNINGS_AS_ERRORS}")
  if(MSVC)
    target_compile_options(${target_name} PRIVATE /W4 /permissive-)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()
