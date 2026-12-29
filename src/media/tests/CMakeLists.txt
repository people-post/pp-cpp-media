# Media's own tests: the engine, devices and codecs on SDL3's dummy drivers and the platform's codecs.
set(_pp_media_extra_tests "")
if(APPLE)
  list(APPEND _pp_media_extra_tests ${CMAKE_CURRENT_SOURCE_DIR}/autorelease_pool_darwin_test.mm)
endif()

if(ANDROID OR (APPLE AND CMAKE_SYSTEM_NAME STREQUAL "iOS"))
  set(_pp_expected_remote_video_limit 4)
else()
  set(_pp_expected_remote_video_limit 8)
endif()

# macOS and Windows encode H.264 on every machine, so a test that needs it fails there without it; elsewhere it is skipped.
if(APPLE OR WIN32)
  set(_pp_expects_video_encoder 1)
else()
  set(_pp_expects_video_encoder 0)
endif()

pp_media_add_tests(
  pp_media_test
  EXTRA_SOURCES ${_pp_media_extra_tests}
  DEFINITIONS
    PP_EXPECTED_REMOTE_VIDEO_LIMIT=${_pp_expected_remote_video_limit}
    PP_EXPECTS_VIDEO_ENCODER=${_pp_expects_video_encoder}
  # The audio matrix's full product (audio-resilience ar2): run by `ctest -L matrix-full`, left out of CI. The long
  # run of seeded sequences (ar4): `ctest -L ar4-random`, left out of CI too.
  LABELLED_FILTER "IosFull/*:AndroidFull/*:FaultsFull/*" "AudioSequenceRandom.*"
  LABEL matrix-full ar4-random
  LIBS "$<$<PLATFORM_ID:Darwin>:-framework Foundation>")

# The decoder of a peer's bytes that this repository has itself (docs/BUILD.md § Fuzz targets).
pp_media_add_fuzz_target(h264_access_unit)
