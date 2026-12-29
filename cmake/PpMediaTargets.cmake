# The helpers src/media/ builds its targets with.
include_guard(GLOBAL)
include(GoogleTest)

function(pp_media_apply_warnings target)
  if(MSVC)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(${target} PRIVATE /W4 /wd4100 /wd4458)
    if(PP_MEDIA_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU|AppleClang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-parameter)
    if(PP_MEDIA_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# A static library of this repository: its include root is src/ ("media/…"), and it links pp-cpp-common and what it names.
function(pp_media_add_library target)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;PUBLIC_LIBS;PRIVATE_LIBS")
  add_library(${target} STATIC ${ARG_SOURCES})
  target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}/src")
  target_link_libraries(${target} PUBLIC pp_common ${ARG_PUBLIC_LIBS} PRIVATE ${ARG_PRIVATE_LIBS})
  # What its sources need on Windows, on the target rather than the directory (pp-specs cpp-source-layout CS018): no
  # windows.h min/max macros (its headers use std::min), and UTF-8 sources (without /utf-8, MSVC on a non-English
  # Windows reads them in the local code page: C4819).
  if(WIN32)
    target_compile_definitions(${target} PUBLIC NOMINMAX)
  endif()
  if(MSVC)
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>")
  endif()
  pp_media_apply_warnings(${target})
endfunction()

# The current folder's *_test.cpp in one executable over pp_media and its test kit, registered with CTest one test per
# process, each with a TMPDIR of its own. The tests matching each LABELLED_FILTER (a gtest filter, "A/*:B/*") carry the
# LABEL at the same place in its list, so a run can leave them out (`ctest -LE <label>`) or run them alone (`-L`).
function(pp_media_add_tests target)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "LABELLED_FILTER;LABEL;EXTRA_SOURCES;DEFINITIONS;LIBS")
  file(GLOB _sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp")
  add_executable(${target} ${_sources} ${ARG_EXTRA_SOURCES})
  target_link_libraries(${target} PRIVATE GTest::gtest GTest::gtest_main pp_media pp_media_testing ${ARG_LIBS})
  target_compile_definitions(${target} PRIVATE ${ARG_DEFINITIONS})
  pp_media_apply_warnings(${target})
  if(NOT WIN32 AND NOT CMAKE_CROSSCOMPILING)
    set_property(TARGET ${target} PROPERTY CROSSCOMPILING_EMULATOR "${PROJECT_SOURCE_DIR}/scripts/test/private_tmp.sh")
  endif()
  # PRE_TEST: the test list is read when ctest runs, not after each build.
  string(JOIN ":" _labelled ${ARG_LABELLED_FILTER})
  gtest_discover_tests(${target} DISCOVERY_MODE PRE_TEST TEST_FILTER "-${_labelled}")
  foreach(_filter _label IN ZIP_LISTS ARG_LABELLED_FILTER ARG_LABEL)
    gtest_discover_tests(${target} DISCOVERY_MODE PRE_TEST TEST_FILTER "${_filter}" PROPERTIES LABELS "${_label}")
  endforeach()
endfunction()

# A fuzz target of a decoder of outside bytes (pp-specs cpp-source-layout CS027; docs/BUILD.md § Fuzz targets), from a
# tests/CMakeLists.txt: target pp_media_fuzz_<kind>, source fuzz/<kind>_fuzz.cpp, seeds fuzz/<kind>/. Built by
# pp-cpp-common's pp_fuzz_target(): libFuzzer in the fuzz build (-DPP_FUZZ=ON), a replay of the seeds in every other.
function(pp_media_add_fuzz_target kind)
  set(_name pp_media_fuzz_${kind})
  pp_fuzz_target(${_name} SOURCES fuzz/${kind}_fuzz.cpp LINK pp_media SEEDS fuzz/${kind})
  pp_media_apply_warnings(${_name})
endfunction()
