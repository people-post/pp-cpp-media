# pp-cpp-media

People Post's media library: audio and video capture, codecs and playback, with the device layer for each platform.
It opens the microphone, the speaker and the camera, encodes and decodes (Opus, and H264 by the platform's hardware),
buffers, conceals and mixes what arrives, and hands packets to whoever carries them. It knows no peers, no network and
no product: a call, a broadcast or a voice message is built above it.

It builds on [pp-cpp-common](https://github.com/people-post/pp-cpp-common),
[pp-cpp-sdl](https://github.com/people-post/pp-cpp-sdl) (the devices),
[pp-cpp-third-party](https://github.com/people-post/pp-cpp-third-party) (Opus), and one header of
[pp-cpp-mesh-types](https://github.com/people-post/pp-cpp-mesh-types) (the channel of a media frame).

## What is in it

| Target | What |
|---|---|
| `pp::media` | `MediaEngine` (capture, encode, send and receive, decode, play), the device arbiter and its leases, the OS audio session and its owner, the hardware video codecs, permissions, cameras |
| `pp::media_types` | the types alone (headers under `src/media/types/`): what the engine reports and is told, its packet and session port, the view and codec ports. No SDL, no Opus |
| `pp_media_testing` | for tests: devices that fail, hang or fall silent on request, emulated phones, call rigs (`PP_MEDIA_TESTING`) |

Headers are included as `"media/…"`, in `namespace pp::media`. What a consumer may include is `types/`, `testing/` and
what [`src/media/interface.txt`](src/media/interface.txt) names; anything else may change without notice. `testing/` and
the file's `[testing]` section are for tests alone.

| Platform | Audio and camera | Video codec (H264) |
|---|---|---|
| macOS, iOS | SDL3; echo cancelling by the OS's voice processing | VideoToolbox |
| Android | SDL3 | MediaCodec |
| Windows | SDL3 | Media Foundation |
| Linux | SDL3 | VA-API when libva is there, else none |

How it works: [src/media/docs/README.md](src/media/docs/README.md). How its audio stays right when the OS or the
hardware takes, breaks or holds it: [projects/audio-resilience](projects/audio-resilience/).

## Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build -j8 -LE 'matrix-full|ar4-random' --output-on-failure
```

Linux needs SDL's development packages, and for real devices PulseAudio, ALSA and libva: [docs/BUILD.md](docs/BUILD.md),
with the options, the sanitizer builds and the checks. The tests need no microphone, speaker, camera or screen.

## Consume

Pin a release tag (do not track `main`) and link `pp::media` or `pp::media_types`:
[docs/BUILD.md § Inside another project](docs/BUILD.md#inside-another-project).

## Versions

- **v1.2.0**: on every platform, the decoder is given nothing of a picture that is not decoded, nor what follows it until
  one that is; each of those is an error, as `CreatePlatformVideoCodec` states. A codec given through
  `SetPlatformVideoCodecOverride` is handed every unit. A picture with an odd side is read back right, inside what the
  driver mapped.
- **v1.1.0**: one reader of H.264 headers for Linux, Android and Apple, with a fuzz target. A picture larger than the
  largest one sent (1920x1080, either way round) is not decoded, so a later version that sends a larger one needs the
  receiver's word first (its caps): this version and later refuse it. High profile video decodes right on Linux.
- **v1.0.2**: the Linux video decoder holds each number of an H.264 header to its range in the standard, and refuses a
  header with one outside it.
- **v1.0.1**: inside another project, Objective-C++ is as that project has it: the Apple files build as its own `.mm`
  files do. No source changes.
- **v1.0.0**: media as it was in the repository it came from (pp-specs `programs/dependency-graph` DG013), with its
  history: the same include paths, names, targets and behaviour. A build cannot hold both copies.

Releases are tags on `main`: [docs/RELEASE.md](docs/RELEASE.md). Changes land by pull request, with the `required` check
and one approving review; [AGENTS.md](AGENTS.md) has the rules for changes, and `.github/CODEOWNERS` the reviewers.

## Licence

[MIT](LICENSE). This repository carries no third-party code; whose notices cover what it builds on:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
