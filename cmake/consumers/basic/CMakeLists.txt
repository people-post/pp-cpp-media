# A minimal project that adds pp-cpp-media the documented way (docs/BUILD.md), after its own googletest, as a project
# outside pp would (pp-specs cpp-source-layout CS019). CI configures, builds and runs it; with -DPP_MEDIA_BUILD_TESTS=ON
# it also checks that pp-cpp-media's tests take this googletest instead of adding a second one, and with
# -DPP_MEDIA_TYPES_ONLY=ON that the types come without SDL and Opus.
#
#   cmake -S cmake/consumers/basic -B build-consumer [-DPP_CPP_MEDIA_DIR=<checkout>]

cmake_minimum_required(VERSION 3.24)
if(CMAKE_HOST_APPLE)
  project(pp_media_consumer LANGUAGES C CXX OBJCXX) # media's Apple devices are Objective-C++
else()
  project(pp_media_consumer LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The consumer's own googletest, made available before pp-cpp-media.
include(FetchContent)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_Declare(googletest GIT_REPOSITORY https://github.com/google/googletest.git GIT_TAG v1.14.0)
FetchContent_MakeAvailable(googletest)

get_filename_component(_default_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(PP_CPP_MEDIA_DIR "${_default_dir}" CACHE PATH "The pp-cpp-media checkout to add")
add_subdirectory("${PP_CPP_MEDIA_DIR}" pp-cpp-media)

if((TARGET pp_media_test OR TARGET pp_media_testing) AND NOT PP_MEDIA_BUILD_TESTS)
  message(FATAL_ERROR "pp-cpp-media added its tests or its test kit inside another project's build")
endif()
if(PP_MEDIA_BUILD_TESTS AND NOT TARGET pp_media_test)
  message(FATAL_ERROR "PP_MEDIA_BUILD_TESTS=ON built no tests")
endif()
foreach(_dep_test pp_common_test pp_mesh_types_test pp_third_party_test)
  if(TARGET ${_dep_test})
    message(FATAL_ERROR "a dependency of pp-cpp-media added its tests (${_dep_test}) inside another project's build")
  endif()
endforeach()
get_target_property(_gtest_src gtest SOURCE_DIR)
if(NOT _gtest_src MATCHES "/_deps/googletest-src")
  message(FATAL_ERROR "gtest is not this project's own (${_gtest_src}): pp-cpp-media replaced it")
endif()

add_executable(pp_media_consumer main.cpp)
if(PP_MEDIA_TYPES_ONLY)
  foreach(_left_out pp_media Opus::opus SDL3::SDL3)
    if(TARGET ${_left_out})
      message(FATAL_ERROR "PP_MEDIA_TYPES_ONLY=ON brought ${_left_out}")
    endif()
  endforeach()
  target_link_libraries(pp_media_consumer PRIVATE pp::media_types)
  target_compile_definitions(pp_media_consumer PRIVATE TYPES_ONLY)
else()
  target_link_libraries(pp_media_consumer PRIVATE pp::media)
endif()
