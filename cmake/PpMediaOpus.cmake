# Opus, the audio codec: pp-cpp-third-party's, at its pin (pp-specs cpp-source-layout CS020), its module alone. Added
# once, under its standard name (CS015): a build that already has Opus (Opus::opus, or a plain opus target) keeps its
# own, and an OPUS_* option a consumer sets first is kept.
include_guard(GLOBAL)

if(NOT TARGET Opus::opus)
  pp_pin_make_available(pp-cpp-third-party FILES_ONLY)
  pp_pin_source_dir(pp-cpp-third-party _pp_media_third_party)
  if(NOT EXISTS "${_pp_media_third_party}/cmake/PpThirdPartyOpus.cmake")
    message(FATAL_ERROR "pp-cpp-media: the build's pp-cpp-third-party (${_pp_media_third_party}) has no Opus: pin "
                        "v1.3.0 or newer, or define Opus::opus first.")
  endif()
  include("${_pp_media_third_party}/cmake/PpThirdPartyOpus.cmake")
  unset(_pp_media_third_party)
endif()
