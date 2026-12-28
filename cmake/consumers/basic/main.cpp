#include "media/types/MediaTargets.h"
#ifndef TYPES_ONLY
#include "media/MediaEngine.h"
#include "media/VideoYuv.h"
#endif

#include <cstdio>

#ifdef __APPLE__
bool AppleFileBuilt(); // apple.mm
#endif

int main() {
#ifdef __APPLE__
  if (!AppleFileBuilt()) {
    return 1;
  }
#endif
  const pp::media::MediaTargets targets;
  if (targets.audio_bps != pp::media::MediaTargets::kDefaultAudioBps) {
    return 1;
  }
#ifndef TYPES_ONLY
  const pp::media::MediaEngine engine; // opens no device until it is started
  const std::vector<uint8_t> white(16 * 16 * 4, 255);
  pp::media::VideoFrameI420 yuv;
  pp::media::VideoFrameRgba back;
  if (!pp::media::RgbaToI420(white.data(), 16, 16, 16 * 4, true, yuv) || !pp::media::I420ToRgba(yuv, back)) {
    return 1;
  }
#endif
  std::printf("pp-cpp-media consumer: ok\n");
  return 0;
}
