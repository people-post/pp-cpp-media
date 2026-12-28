# media: how it is built

The devices, hardware codecs and media engine (`MediaEngine`) that calls, broadcasts, voice messages and a camera's
scanner run on. No control thread waits on them.

**The types** ([`types/`](../types/), headers alone: `pp::media_types`) hold what the engine reports
(`MediaEngineHealth`), what it is told to send at (`MediaTargets`), the packet it sends and receives (`MediaPacket`,
`MediaPacketSendFn`), the engine as a live session drives it (`IMediaSessionEngine`: which session runs, the packets in
and out, the session's own capture, its reports), and the view and codec ports (`IMediaView`, `IVideoCodec`). A
session's code builds on these without SDL or a codec; `MediaEngineAdapter` fits the engine to the session port.

**Its host:** media reaches the OS itself. What only the app's platform side can do (Android: the activity's audio mode,
the speakerphone route, the earpiece check, the call's audio focus, the device's vitals) it asks through
[`MediaHost`](../MediaHost.h), and the app reports back through `AudioSession::NotifyHostCallAudioFocus` and
`NotifyHostResumed`.

**SDL** (pp-specs cpp-source-layout CS022): the devices run on SDL3 from pp-cpp-sdl, pinned here
(`cmake/PpMediaSdl.cmake`; a build that added pp-cpp-sdl already keeps it). Only the device backend and the platform
files include SDL (`scripts/check_includes.py` has the list), and `pp_media` links it privately, so a consumer reaches
the platform through media: `PlatformLog` (the platform's own log: the console, logcat), `LoadWavAsMonoS16` (a sound
file's samples) and `AndroidJniEnv` / `AndroidActivity` (Java glue). A camera is named by the backend's id as a
`uint32_t` (`ResolveCameraCaptureTransform`). SDL's camera and audio patches in pp-cpp-sdl are media's concern: they are
reviewed by this repository's owner.

## Remote video capacity

`RemoteVideoCeiling()` is how many remote video decoders the device runs at once: a capability of the platform, not a
choice. Native macOS, Windows and Linux: 8 (a Mac kept 8 VideoToolbox decoders alive together, each decoding 640x360
H264); iOS and Android, an iOS app on a Mac included: 4. Which streams are decoded is the caller's:
`SetWantedRemoteVideo` names them (the first `RemoteVideoCeiling()` count), any other stream's video is dropped before
decode, and one no longer named loses its decoder at once. With none named, the first streams to send are decoded, up to
`kDefaultRemoteVideoDecoders` (4); when a participant leaves, `ReleaseRemoteStream` frees its slot and the next packet
from a waiting stream claims it. Each decoder keeps its own codec timeout guards; the ceiling does not promise a frame
rate.

## The ids in comments

- `AR…` and `ar…`: [projects/audio-resilience](../../../projects/audio-resilience/).
- `L…` (media-client-layers), `V…` (the calls' decisions) and `S…` (live-sessions): decisions made where media came
  from, kept as they were written; the comment beside each says the rule.
