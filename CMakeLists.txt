# pp-cpp-media (people-post): audio and video capture, codecs and playback. Another project adds this root
# (add_subdirectory, FetchContent, pp_pin_make_available; docs/BUILD.md) and links pp::media, or pp::media_types for the
# types alone. As the top-level project it also builds the tests, for this repository's CI:
#
#   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build -j8
#
# Linux, macOS and Windows build and test; iOS and Android build (-DPP_MEDIA_BUILD_TESTS=OFF).
cmake_minimum_required(VERSION 3.24)
# This repository's own builds only (PROJECT_IS_TOP_LEVEL is not known before project()).
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND CMAKE_HOST_APPLE AND NOT CMAKE_SYSTEM_NAME MATCHES
   "iOS|Android" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS version for linked binaries")
endif()
# The Apple devices are Objective-C++: as OBJCXX in this repository's own builds, inside another project as its root
# builds its .mm files (OBJCXX where it enables that, else C++). Never enabled from here in another project's build:
# CMake would give every .mm of that build to OBJCXX, whose rules only this folder would have.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND
   (CMAKE_SYSTEM_NAME STREQUAL "iOS" OR (CMAKE_HOST_APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Android")))
  project(pp-cpp-media VERSION 1.0.1 LANGUAGES C CXX OBJCXX)
else()
  project(pp-cpp-media VERSION 1.0.1 LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Tests are this repository's own CI's: on as the top-level project, off inside another project's build (pp-specs
# cpp-source-layout CS014). The test kit (pp_media_testing: devices that fail on request, emulated phones, call rigs) is
# apart, for a consumer whose own tests run on it.
option(PP_MEDIA_BUILD_TESTS "Build pp-cpp-media's tests" ${PROJECT_IS_TOP_LEVEL})
option(PP_MEDIA_TESTING "Build pp-cpp-media's test kit (pp_media_testing)" ${PP_MEDIA_BUILD_TESTS})
if(PP_MEDIA_BUILD_TESTS AND NOT PP_MEDIA_TESTING)
  message(FATAL_ERROR "pp-cpp-media: PP_MEDIA_BUILD_TESTS needs PP_MEDIA_TESTING (the kit its tests run on)")
endif()
# The types alone (pp::media_types: headers), without devices, codecs, SDL or Opus. It follows PP_HEADLESS, the switch a
# build without a screen already sets.
if(DEFINED PP_HEADLESS)
  set(_pp_media_types_only_default ${PP_HEADLESS})
else()
  set(_pp_media_types_only_default OFF)
endif()
option(PP_MEDIA_TYPES_ONLY "Only pp::media_types: no devices, codecs, SDL or Opus" ${_pp_media_types_only_default})
# Warnings fail the build at the top level (CI), and inside another project only when its root asks for it with the
# shared PP_WARNINGS_AS_ERRORS (CS014, CS018).
if(DEFINED PP_WARNINGS_AS_ERRORS)
  set(_pp_media_werror_default ${PP_WARNINGS_AS_ERRORS})
else()
  set(_pp_media_werror_default ${PROJECT_IS_TOP_LEVEL})
endif()
option(PP_MEDIA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors for pp-cpp-media's targets"
       ${_pp_media_werror_default})

# A library that still builds its own copy of media (from before it moved here) defines these targets too: the two
# copies cannot share one build.
foreach(_pp_t pp_media_types pp_media)
  if(TARGET ${_pp_t})
    message(FATAL_ERROR "${_pp_t} is already defined (a library that still builds its own copy of media): take media "
                        "from one of them")
  endif()
endforeach()

if(PROJECT_IS_TOP_LEVEL)
  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  endif()
  if(MSVC)
    # As an app's root does, for this repository's own CI (docs/BUILD.md; CS018): inside another project these are the
    # consumer's.
    add_compile_definitions(NOMINMAX _WIN32_WINNT=0x0601)
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>")
  endif()
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Sanitizers.cmake") # before the pins, so the libraries are instrumented too
endif()

# The libraries below, at the pins in cmake/PpPins.cmake (read by path: a consumer's own PpPins on the module path is
# not this one). A build that already has one keeps its own; one that pinned it first keeps its tag (CS016).
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/PpPins.cmake")
if(NOT TARGET pp_common)
  pp_pin_make_available(pp-cpp-common)
endif()
if(NOT TARGET pp_mesh_types)
  pp_pin_make_available(pp-cpp-mesh-types)
endif()
if(NOT PP_MEDIA_TYPES_ONLY)
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/PpMediaOpus.cmake")
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/PpMediaSdl.cmake")
endif()
if(PP_MEDIA_BUILD_TESTS)
  enable_testing()
  if(NOT TARGET GTest::gtest)
    pp_pin_make_available(pp-cpp-third-party FILES_ONLY)
    pp_pin_source_dir(pp-cpp-third-party _pp_media_third_party)
    include("${_pp_media_third_party}/cmake/PpThirdPartyGoogletest.cmake")
    unset(_pp_media_third_party)
  endif()
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/PpMediaTargets.cmake")
add_subdirectory(src/media)
