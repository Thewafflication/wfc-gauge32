cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(wfc-gauge32 LANGUAGES CXX)
  if(NOT WIN32)
    message(FATAL_ERROR "The gauge32.ocx build requires a Windows toolchain")
  endif()
  include(CTest)
endif()

if(NOT WIN32)
  return()
endif()

enable_language(RC)
if(NOT COMMAND wsp_apply_build_baseline)
  include("${CMAKE_CURRENT_SOURCE_DIR}/wsp/tools/cmake/WspBuild.cmake")
endif()

file(
  STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION"
  WFC_LIB_VERSION
  LIMIT_COUNT 1
)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/TARGET" WFC_LIB_TARGET LIMIT_COUNT 1)
string(REPLACE "." ";" version_parts "${WFC_LIB_VERSION}")
list(GET version_parts 0 WFC_LIB_VERSION_MAJOR)
list(GET version_parts 1 WFC_LIB_VERSION_MINOR)
list(GET version_parts 2 WFC_LIB_VERSION_PATCH)
set(WFC_LIB_NAME wfcgauge32)
set(WFC_LIB_FILE gauge32.ocx)
set(WFC_LIB_DESCRIPTION "WFC GAUGE32.OCX compatibility library")
set(GAUGE32_TLB "${CMAKE_CURRENT_BINARY_DIR}/gauge32.tlb")
set_source_files_properties(
  src/gauge32.idl
  PROPERTIES VS_SETTINGS "TypeLibraryName=${GAUGE32_TLB}"
)
configure_file(version.rc.in version.rc @ONLY)

add_library(
  wfc_gauge32
  MODULE
  src/dllmain.cpp
  src/gauge.cpp
  src/persistence.cpp
  src/property-page.cpp
  src/view.cpp
  src/gauge32.def
  src/gauge32.idl
  "${CMAKE_CURRENT_BINARY_DIR}/version.rc"
)
set_target_properties(
  wfc_gauge32
  PROPERTIES OUTPUT_NAME gauge32 PREFIX "" SUFFIX ".ocx"
)
target_compile_features(wfc_gauge32 PRIVATE cxx_std_20)
target_compile_definitions(wfc_gauge32 PRIVATE NOMINMAX UNICODE _UNICODE)
target_link_libraries(wfc_gauge32 PRIVATE ole32 oleaut32 uuid)
wsp_apply_build_baseline(wfc_gauge32)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(GAUGE_FACES "${CMAKE_CURRENT_SOURCE_DIR}/faces")
  configure_file(src/demo.rc.in demo.rc @ONLY)
  add_executable(
    wfc_gauge32_demo
    WIN32
    src/demo.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/demo.rc"
  )
  set_target_properties(wfc_gauge32_demo PROPERTIES OUTPUT_NAME Gauge32Demo)
  target_compile_features(wfc_gauge32_demo PRIVATE cxx_std_20)
  target_compile_definitions(wfc_gauge32_demo PRIVATE NOMINMAX UNICODE _UNICODE)
  target_link_libraries(wfc_gauge32_demo PRIVATE ole32 oleaut32 uuid)
  wsp_apply_build_baseline(wfc_gauge32_demo)
  add_dependencies(wfc_gauge32_demo wfc_gauge32)
  if(BUILD_TESTING)
    add_test(NAME TC-0006-gauge-demo COMMAND wfc_gauge32_demo --self-test)
    set_tests_properties(
      TC-0006-gauge-demo
      PROPERTIES LABELS "gauge32;demo" TIMEOUT 30
    )
  endif()
endif()

if(BUILD_TESTING)
  add_executable(wfc_gauge32_smoke_test tests/dll_smoke_test.cpp)
  target_compile_features(wfc_gauge32_smoke_test PRIVATE cxx_std_20)
  wsp_apply_build_baseline(wfc_gauge32_smoke_test)
  target_link_libraries(wfc_gauge32_smoke_test PRIVATE version)
  add_dependencies(wfc_gauge32_smoke_test wfc_gauge32)
  if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(wfc_gauge32_test_prefix "")
  else()
    set(wfc_gauge32_test_prefix "wfc-gauge32-")
  endif()
  add_test(
    NAME "${wfc_gauge32_test_prefix}TC-0001-ocx-smoke"
    COMMAND
      wfc_gauge32_smoke_test "$<TARGET_FILE:wfc_gauge32>" gauge32.ocx
      "${WFC_LIB_VERSION}" "${WFC_LIB_TARGET}"
  )
  set_tests_properties(
    "${wfc_gauge32_test_prefix}TC-0001-ocx-smoke"
    PROPERTIES LABELS "gauge32;smoke" TIMEOUT 30
  )

  add_executable(wfc_gauge32_test tests/gauge_test.cpp)
  target_compile_features(wfc_gauge32_test PRIVATE cxx_std_20)
  target_compile_definitions(wfc_gauge32_test PRIVATE NOMINMAX UNICODE _UNICODE)
  target_link_libraries(wfc_gauge32_test PRIVATE ole32 oleaut32 uuid)
  wsp_apply_build_baseline(wfc_gauge32_test)
  add_dependencies(wfc_gauge32_test wfc_gauge32)
  add_test(
    NAME "${wfc_gauge32_test_prefix}TC-0002-gauge-automation"
    COMMAND wfc_gauge32_test "$<TARGET_FILE:wfc_gauge32>"
  )
  set_tests_properties(
    "${wfc_gauge32_test_prefix}TC-0002-gauge-automation"
    PROPERTIES LABELS "gauge32;automation" TIMEOUT 30
  )
  add_test(
    NAME "${wfc_gauge32_test_prefix}TC-0003-gauge-persistence"
    COMMAND wfc_gauge32_test "$<TARGET_FILE:wfc_gauge32>" persistence
  )
  set_tests_properties(
    "${wfc_gauge32_test_prefix}TC-0003-gauge-persistence"
    PROPERTIES LABELS "gauge32;persistence" TIMEOUT 30
  )
  add_test(
    NAME "${wfc_gauge32_test_prefix}TC-0004-gauge-host"
    COMMAND wfc_gauge32_test "$<TARGET_FILE:wfc_gauge32>" host
  )
  set_tests_properties(
    "${wfc_gauge32_test_prefix}TC-0004-gauge-host"
    PROPERTIES LABELS "gauge32;host" TIMEOUT 30
  )
  add_test(
    NAME "${wfc_gauge32_test_prefix}TC-0005-gauge-design"
    COMMAND wfc_gauge32_test "$<TARGET_FILE:wfc_gauge32>" design
  )
  set_tests_properties(
    "${wfc_gauge32_test_prefix}TC-0005-gauge-design"
    PROPERTIES LABELS "gauge32;design" TIMEOUT 30
  )
endif()
