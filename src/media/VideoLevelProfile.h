#pragma once

#include "mesh/types/MediaChannel.h"

#include <cstdint>
#include "media/types/Names.h"

namespace pp::media {

/**
 * What this client sends at a video level (levels are ordered, their meaning is the client's). Level 1 is the calls'
 * single level.
 */
struct VideoLevelProfile {
  int width = 640;
  int height = 360;
  int64_t target_bps = 250'000;
};

constexpr VideoLevelProfile ProfileForVideoLevel(const uint8_t level) {
  if (level <= mesh::kDefaultVideoLevel) {
    return {640, 360, 250'000}; // a call's: fits a ~600 kbit/s phone uplink with audio (lab video_*_narrow)
  }
  if (level == 2) {
    return {1280, 720, 1'200'000};
  }
  return {1920, 1080, 2'500'000};
}

/**
 * The longest and the shortest side of the largest picture any level sends. A receiver decodes nothing larger
 * (H264Headers.h), so a level that raises either is sent only to a receiver whose word (its caps) says it takes it:
 * this version and later refuse a larger picture.
 */
struct LargestVideoSides {
  int long_side = 0;
  int short_side = 0;
};
constexpr LargestVideoSides LargestVideoSent() {
  LargestVideoSides largest;
  for (int level = 0; level <= UINT8_MAX; ++level) {
    const VideoLevelProfile sent = ProfileForVideoLevel(static_cast<uint8_t>(level));
    const bool wide = sent.width > sent.height;
    const int long_side = wide ? sent.width : sent.height;
    const int short_side = wide ? sent.height : sent.width;
    largest.long_side = long_side > largest.long_side ? long_side : largest.long_side;
    largest.short_side = short_side > largest.short_side ? short_side : largest.short_side;
  }
  return largest;
}

} // namespace pp::media
