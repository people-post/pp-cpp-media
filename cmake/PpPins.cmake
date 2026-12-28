# pp-cpp-media's pin list: every people-post library this repository builds against, at one release tag each: the set
# its CI tests together. In another project's build the first pin of a library wins (pp-specs cpp-source-layout CS016),
# so a consumer's own pins, read first, keep their tags. -D<PREFIX>_GIT_TAG=… overrides one tag for a build,
# -D<PREFIX>_SOURCE_DIR=… one library's source, -DPP_SIBLINGS_DIR=.. all of them (docs/BUILD.md).

include_guard(GLOBAL)
include(PpFetchPin)

#      repo                tag             used by
pp_pin(pp-cpp-common      TAG v1.17.0)    # Error / Roe, logging, metrics, the runtime
pp_pin(pp-cpp-mesh-types  TAG v3.0.0)     # one header: a media frame's channel (mesh/types/MediaChannel.h)
pp_pin(pp-cpp-sdl         TAG v1.1.3)     # SDL3 for the devices (cmake/PpMediaSdl.cmake)
pp_pin(pp-cpp-third-party TAG v1.3.0)     # Opus (cmake/PpMediaOpus.cmake); tests: googletest
