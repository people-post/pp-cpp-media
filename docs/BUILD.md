# Building pp-cpp-media

## On its own

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build -j8 -LE 'matrix-full|ar4-random' --output-on-failure
```

The libraries below it come in at the pins in [`cmake/PpPins.cmake`](../cmake/PpPins.cmake). Warnings are errors.

| Option | Default | What it does |
|--------|---------|--------------|
| `PP_MEDIA_BUILD_TESTS` | on at the top level | the tests |
| `PP_MEDIA_TESTING` | as `PP_MEDIA_BUILD_TESTS` | the test kit, `pp_media_testing`, for a consumer whose own tests run on it |
| `PP_MEDIA_TYPES_ONLY` | as `PP_HEADLESS`, else off | only `pp::media_types`: no devices, codecs, SDL or Opus |
| `PP_MEDIA_WARNINGS_AS_ERRORS` | as `PP_WARNINGS_AS_ERRORS`, else on at the top level | for this repository's own targets |
| `PP_CALL_DENOISE` | on | the noise suppressor on the capture side |
| `PP_SANITIZE` | empty | a sanitizer build ([below](#sanitizer-builds)); at the top level only |

**Linux:** SDL's development packages; PulseAudio and ALSA for a real microphone and speaker, libva for hardware video
(the configure warns when they are missing, and builds without):

```bash
sudo apt install libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev libxfixes-dev libxss-dev libgl-dev \
  libdbus-1-dev libpulse-dev libasound2-dev libva-dev
```

**iOS and Android** build the library, without tests: CI's `ios` and `android` jobs have the command lines.

## Inside another project

Add the repository's root at a release tag (pp-specs
[cpp-source-layout § 8](https://github.com/people-post/pp-specs/blob/main/programs/cpp-source-layout/README.md)):

```cmake
include(FetchContent)
FetchContent_Declare(pp_cpp_media
  GIT_REPOSITORY https://github.com/people-post/pp-cpp-media.git
  GIT_TAG v1.0.2)
FetchContent_MakeAvailable(pp_cpp_media)   # or add_subdirectory(<checkout>), or pp_pin + pp_pin_make_available
target_link_libraries(your_target PRIVATE pp::media)
```

What it needs and what it reads:

- **CMake** 3.24 or newer.
- **Languages:** C and C++ (`project()` must enable both). **C++20**. On Apple the `.mm` files build as the consumer's
  own do: as `OBJCXX` where its root enables that, else as C++. No language is enabled here for it.
- **The libraries below it:** pp-cpp-common, pp-cpp-mesh-types, and unless `PP_MEDIA_TYPES_ONLY` pp-cpp-sdl and
  pp-cpp-third-party (its Opus, from v1.3.0). A build that already has one keeps its own; a build that pinned one first
  (`pp_pin`) keeps its tag; otherwise the pins here are fetched.
- **Shared libraries:** a googletest (`GTest::gtest`) or Opus (`Opus::opus`) the build already has is used as it is.
  SDL3 must be pp-cpp-sdl's (its patches); any other SDL3 stops the configure. No SDL option is set here: media needs
  camera and audio, which are on by pp-cpp-sdl's defaults.
- **One copy:** a build that already has a target `pp_media` or `pp_media_types` stops at configure.
- **Windows:** its targets carry `NOMINMAX` and build with `/utf-8`. It does not choose the MSVC runtime library or
  `_WIN32_WINNT`: the consumer's settings apply.
- It sets no cache value of anyone else's and adds no directory-wide definitions there.

CI's `consumer` job builds and runs [`cmake/consumers/basic`](../cmake/consumers/basic/CMakeLists.txt), a project that
defines its own googletest first and then adds this repository this way; it configures it again with the tests on, and
builds it with the types alone. The `ios` job builds it for a phone.

## Pins

`-D<PREFIX>_GIT_TAG=…` overrides one tag, `-D<PREFIX>_SOURCE_DIR=…` builds one library from a checkout, and
`-DPP_SIBLINGS_DIR=..` builds every one from checkouts beside this one.
[`cmake/PpFetchPin.cmake`](../cmake/PpFetchPin.cmake) is a byte-for-byte copy of pp-cpp-common's, the canonical one, at
the pinned tag (`scripts/check_common_cmake_copies.sh`); a change to it goes to pp-cpp-common first.

## CI

`.github/workflows/build.yml`'s `changes` job plans the run:

| Change | Plan | Builds | Last check |
|--------|------|--------|------------|
| Docs only (`*.md`, `docs/`, `projects/`, `LICENSE`) | none | nothing (lint runs) | `draft` on a draft PR, else `required` |
| A draft PR | draft | Linux | `draft` |
| A PR marked ready, a draft labelled `ci-full`, a push to main, a tag, a manual run | full | Linux, macOS, Windows, iOS, Android, the sanitizers, the fuzz target, the consumer | `required` |

Branch protection reads `required`, which a draft plan never reports: marking a draft ready runs again. The last job
checks the run against its plan: a planned job that was skipped fails it.

## Fuzz targets

What a peer sent is read by the platform's decoder; the H.264 headers this repository reads itself first (`H264Headers.h`)
have a fuzz target beside their tests (pp-specs cpp-source-layout CS027), made by `pp_media_add_fuzz_target()`
(`cmake/PpMediaTargets.cmake`): `pp_media_fuzz_<kind>`, its source `tests/fuzz/<kind>_fuzz.cpp`, its seeds
`tests/fuzz/<kind>/`. In CI's `fuzz` job it runs its seeds and then a fixed number of inputs from a fixed seed; in every
other build it replays its seeds as a test. An input that found a fault stays as a seed, named for what it found.

```sh
cmake -S . -B build-fuzz -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_C_FLAGS=-fsanitize=fuzzer-no-link -DCMAKE_CXX_FLAGS=-fsanitize=fuzzer-no-link \
  -DPP_FUZZ=ON -DPP_SANITIZE=address,undefined
cmake --build build-fuzz --target pp_fuzz_targets
ctest --test-dir build-fuzz -L fuzz --output-on-failure
```

`PP_FUZZ_SEARCH_SECONDS=<n>` for that `ctest` searches n seconds from a new seed instead.

| Target | Decodes | Who can send it |
|--------|---------|-----------------|
| `pp_media_fuzz_h264_access_unit` | an access unit's NAL units, parameter sets and slice headers | anyone whose video this device shows |

## Sanitizer builds

`-DPP_SANITIZE=address,undefined` (any `-fsanitize=` list; GCC or Clang) instruments this repository's own build and
every library it fetches (`cmake/Sanitizers.cmake`). UB stops the test that hit it. As CI's `sanitizers` job:

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=clang \
  -DCMAKE_CXX_COMPILER=clang++ -DPP_SANITIZE=address,undefined
cmake --build build-san
ASAN_OPTIONS=detect_leaks=1 LSAN_OPTIONS=suppressions=$PWD/cmake/lsan-suppressions.txt \
  ctest --test-dir build-san -j --timeout 900 -LE 'matrix-full|ar4-random'
```

`cmake/sanitizer-ignorelist.txt` (Clang) and `cmake/lsan-suppressions.txt` list code outside this repository whose
reports are its owner's. A report in this repository's own code is fixed, not listed.
