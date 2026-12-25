## @file register.cmake
# @brief Select builds suitable for the external package test.
# @author Watson
# Use a separate consumer with no inherited build options. Instrumented static
# archives require matching sanitizer runtimes, so exercise normal packages here.
if(PROJECT_IS_TOP_LEVEL AND HWM14_INSTALL AND NOT HWM14_SANITIZER AND NOT HWM14_USE_SOURCE_DATA)
  add_test(NAME hwm14.consumer COMMAND "${CMAKE_COMMAND}"
    "-DSOURCE=${PROJECT_SOURCE_DIR}" "-DBINARY=${PROJECT_BINARY_DIR}"
    "-DCXX=${CMAKE_CXX_COMPILER}" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCONFIG=$<CONFIG>" "-DPACKAGE_DIR=${HWM14_INSTALL_CMAKEDIR}"
    "-DINCLUDE_DIR=${CMAKE_INSTALL_INCLUDEDIR}" "-DDATA_DIR=${CMAKE_INSTALL_DATADIR}"
    -P "${CMAKE_CURRENT_LIST_DIR}/check.cmake")
  set_tests_properties(hwm14.consumer PROPERTIES LABELS package)
endif()
