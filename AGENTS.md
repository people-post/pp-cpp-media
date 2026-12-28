# Agent guide for pp-cpp-media

Read the [common agent guide](https://github.com/people-post/pp-specs/blob/main/agents/COMMON.md) first. This file adds
what is specific to this repository.

## What this repository is

Audio and video capture, codecs and playback (`namespace pp::media`, sources in `src/media/`, included as `"media/…"`).
It owns the devices and the engine that runs on them. It knows no peers, no network, no keys and no product: packets go
out through a function it is given and come in through a call. In pp's dependency graph it stands alone on the ground
(pp-specs `programs/dependency-graph`, DG013).

## What it builds on

All pinned in `cmake/PpPins.cmake`:

- pp-cpp-common: `Error` / `Roe`, logging, metrics, the runtime;
- pp-cpp-sdl: SDL3 for the devices, with pp's patches;
- pp-cpp-third-party: Opus; googletest, for tests;
- pp-cpp-mesh-types: one header, `mesh/types/MediaChannel.h`, the channel of a media frame.

Nothing else. A new dependency is a design decision, not a build change; `scripts/check_includes.py` holds the includes
to this list. No third-party code is vendored here (pp-specs cpp-source-layout CS023: `UPSTREAM.json`,
`THIRD_PARTY_NOTICES.md`).

## Docs

- [README.md](README.md): what is in it, the targets, the platforms, "Versions".
- [src/media/docs/README.md](src/media/docs/README.md): the layers, the host's part, SDL, remote video capacity.
- [projects/audio-resilience](projects/audio-resilience/): the audio invariants (recovery, honesty, clean slate, no
  hostage devices, control never blocks), the emulated phones' rules with their evidence, the audio owner. Read its
  DESIGN before any change to devices, sessions or their recovery.
- [docs/BUILD.md](docs/BUILD.md): building alone and inside another project, options, sanitizers, CI, checks.
- [docs/RELEASE.md](docs/RELEASE.md): what counts as a major, tags and pins.

## Build, test and checks

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
ctest --test-dir build -j8 -LE 'matrix-full|ar4-random' --output-on-failure
python3 scripts/check_includes.py           # what media may include; SDL in the backend and platform files alone
./scripts/check_platform_ifdefs.sh          # OS #ifdefs only in *_Win32.*, *_Darwin.*, … files
./scripts/check_format.sh                   # clang-format 23.1.5; --fix to format
./scripts/check_common_cmake_copies.sh      # cmake/PpFetchPin.cmake is pp-cpp-common's, at the pin
python3 scripts/check_third_party_notices.py
python3 scripts/check_log_text.py           # ids and addresses in log lines go through their helpers
```

`ctest -L matrix-full` and `-L ar4-random` are the full audio matrix and the long random sequences, which CI leaves out:
run them when you change device or session handling. CI builds and tests on Linux, macOS and Windows, builds iOS and
Android, runs the tests under ASan, UBSan and LSan, and builds `cmake/consumers/basic`; a draft PR builds Linux alone.

## Rules here

- **No control thread waits on a device.** Opening, closing and reading hardware has a budget, and what does not come
  back in time is left behind and reported.
- **SDL stays inside.** Only the device backend and the platform files include it (CS022), and `pp_media` links it
  privately; a consumer reaches the platform through `PlatformLog`, `WavFile` and `AndroidPlatform`.
- **OS code is chosen by file, not by `#ifdef`:** `X_Darwin.mm`, `X_Android.cpp`, `X_Default.cpp` beside `X.h`, picked
  in `src/media/CMakeLists.txt`. A new backend needs its line for every platform.
- **The public surface** is `types/`, `testing/` and `interface.txt`. A change there that breaks a consumer's build is a
  major. Deprecate in the doc comment, not with `[[deprecated]]`: consumers build with warnings as errors.
- **What reaches the wire or a file is not this repository's to change alone:** a frame's channel byte is
  pp-cpp-mesh-types', and an Opus packet's length and bitrate are read by devices on older releases.
- **Tests run on no hardware:** SDL's dummy drivers, the fault backend and the emulated phones. No test bounds a wait by
  wall time; `StandstillWatch` says when the machine itself stood still.
- **A phone's behaviour enters the emulator as a rule with its evidence**, never as a guess written as fact.
- **Text here names nothing above media:** not the libraries or products that use it. Messages from before v1.0.0 stay
  as they were written.

## Common tasks

| Task | Where to look |
|------|---------------|
| The engine: capture, playout, jitter, decode | `src/media/MediaEngine.*`, `AudioPlayout.h`, `DecodeStallPolicy.h` |
| Devices, leases, who holds the microphone | `MediaDeviceArbiter.*`, `SdlMediaDeviceBackend.cpp` |
| The OS audio session and its recovery | `AudioOwner.*`, `AudioSession*`, `IosAudioSession.*`, `AndroidAudioSession.*`, the project's DESIGN |
| A video codec | `VideoCodec_*.cpp`, `GuardedVideoCodec.*` |
| A device fault or an OS event in a test | `testing/FaultDeviceBackend.h`, `testing/EmulatedIosPhone.h`, `testing/EmulatedAndroidPhone.h` |
| Change what a consumer sees | `src/media/interface.txt`, `CMakeLists.txt`, [docs/BUILD.md](docs/BUILD.md), `cmake/consumers/basic` |
| Release | [docs/RELEASE.md](docs/RELEASE.md): version bump last, tag the green merge commit |
