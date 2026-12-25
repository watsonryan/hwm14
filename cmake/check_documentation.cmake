## @file check_documentation.cmake
# @brief Check file-level Doxygen metadata that missing-member warnings do not cover.
# @author Watson

cmake_minimum_required(VERSION 3.25)
set(root "${CMAKE_CURRENT_LIST_DIR}/..")
foreach(tree IN ITEMS include src examples benchmarks tests tools validation)
  file(GLOB_RECURSE sources
    "${root}/${tree}/*.hpp" "${root}/${tree}/*.cpp"
    "${root}/${tree}/*.py" "${root}/${tree}/*.f90")
  foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME)
    # Limit the check to the opening comment so a later function brief cannot satisfy it.
    file(READ "${source}" prefix LIMIT 1024)
    string(REGEX MATCH "^[^\n]+(\n[ \t]*[*!#][^\n]*)*" header "${prefix}")
    string(REGEX MATCH "@file[ \t]+([^ \t\r\n]+)" tag "${header}")
    if(NOT CMAKE_MATCH_1 STREQUAL name OR
       NOT header MATCHES "@brief[ \t]+[^ \t\r\n]" OR
       NOT header MATCHES "@author[ \t]+[^ \t\r\n]")
      message(SEND_ERROR "${source} requires a file block with @file ${name}, @brief and @author")
    endif()
  endforeach()
endforeach()
