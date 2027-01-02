#include "media/types/IVideoCodec.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "media/types/Names.h"

namespace pp::media {
namespace {

VideoFrameI420 GreyFrame(int width, int height) {
  VideoFrameI420 frame;
  frame.width = width;
  frame.height = height;
  frame.y.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0x80);
  frame.u.assign(static_cast<size_t>(width / 2) * static_cast<size_t>(height / 2), 0x80);
  frame.v.assign(frame.u.size(), 0x80);
  return frame;
}

constexpr uint8_t kDark = 0x40;
constexpr uint8_t kLight = 0xC0;

/** Dark in its upper left quarter, light elsewhere: what is upright and what is not differ. */
VideoFrameI420 QuarterFrame(const int width, const int height) {
  VideoFrameI420 frame = GreyFrame(width, height);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      frame.y[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] =
          y < height / 2 && x < width / 2 ? kDark : kLight;
    }
  }
  return frame;
}

/** The green of the pixel at a quarter (1) or three quarters (3) of each side. */
int GreenAt(const VideoFrameRgba& frame, const int x_quarters, const int y_quarters) {
  const int x = frame.width * x_quarters / 4;
  const int y = frame.height * y_quarters / 4;
  return frame.rgba[(static_cast<size_t>(y) * static_cast<size_t>(frame.width) + static_cast<size_t>(x)) * 4 + 1];
}

/** `frames` pictures of this size, encoded; empty when this host's encoder does not make them. */
std::vector<EncodedAccessUnit> EncodedPictures(const int width, const int height, const int frames) {
  std::vector<EncodedAccessUnit> units;
  const std::unique_ptr<IVideoCodec> encoder = CreatePlatformVideoCodec();
  if (!encoder || !encoder->EncoderSupported() || !encoder->ConfigureEncoder(width, height, 20)) {
    return units;
  }
  const VideoFrameI420 frame = QuarterFrame(width, height);
  for (int i = 0; i < frames; ++i) {
    auto unit = encoder->Encode(frame, i == 0);
    if (unit && !unit->annex_b.empty()) {
      units.push_back(std::move(*unit));
    }
  }
  return units;
}

/** What a decoder made of some units. */
struct Decoded {
  /** The last picture shown; none when none was. */
  std::optional<VideoFrameRgba> last;
  /** What each unit came to, a line each, for a failure to name. */
  std::string each;
};

Decoded DecodeAll(IVideoCodec& decoder, const std::vector<EncodedAccessUnit>& units) {
  Decoded decoded;
  for (size_t i = 0; i < units.size(); ++i) {
    const EncodedAccessUnit& unit = units[i];
    auto shown = decoder.Decode(unit.annex_b.data(), unit.annex_b.size());
    decoded.each += "\n  " + std::to_string(i) + (unit.keyframe ? " key, " : ", ") +
                    std::to_string(unit.annex_b.size()) + " bytes: ";
    if (!shown) {
      decoded.each += shown.error().message;
    } else if (!shown->has_value()) {
      decoded.each += "nothing to show yet";
    } else {
      decoded.last = std::move(**shown);
      decoded.each += "shown, " + std::to_string(decoded.last->width) + "x" + std::to_string(decoded.last->height);
    }
  }
  return decoded;
}

void ExpectTheQuarterFrame(const Decoded& decoded, const int width, const int height) {
  const std::optional<VideoFrameRgba>& shown = decoded.last;
  ASSERT_TRUE(shown) << width << "x" << height << ": no picture shown" << decoded.each;
  EXPECT_EQ(shown->width, width);
  EXPECT_EQ(shown->height, height);
  ASSERT_EQ(shown->rgba.size(), static_cast<size_t>(shown->width) * static_cast<size_t>(shown->height) * 4);
  const int dark = GreenAt(*shown, 1, 1);
  EXPECT_GT(GreenAt(*shown, 3, 1), dark + 80);
  EXPECT_GT(GreenAt(*shown, 1, 3), dark + 80);
  EXPECT_GT(GreenAt(*shown, 3, 3), dark + 80);
}

// Encode sizes are rarely 16-aligned (640×360 → 640×368 surface). Linux VA-API staged such frames
// in a frame-sized image while radeonsi read the whole surface: heap overflow in vaPutImage (ASan).
TEST(VideoCodecEncodeTest, NonAlignedFramesEncodeWithinBounds) {
  auto codec = CreatePlatformVideoCodec();
  if (!codec || !codec->EncoderSupported()) {
    GTEST_SKIP() << "no hardware H264 encoder on this host";
  }
  for (const auto& [w, h] : std::vector<std::pair<int, int>>{{640, 360}, {360, 640}}) {
    auto configured = codec->ConfigureEncoder(w, h, 20);
    if (!configured) {
      GTEST_SKIP() << "encoder configure failed: " << configured.error().message;
    }
    const VideoFrameI420 frame = GreyFrame(w, h);
    // Every encode stays in bounds and succeeds; output may lag input while the encoder buffers
    // (Windows MF soft H264), so require bytes within a short run, not from every call.
    bool produced = false;
    for (int i = 0; i < 30; ++i) {
      auto encoded = codec->Encode(frame, i == 0);
      ASSERT_TRUE(encoded) << w << "x" << h << ": " << encoded.error().message;
      produced |= !encoded->annex_b.empty();
    }
    EXPECT_TRUE(produced) << w << "x" << h << ": no access unit after 30 frames";
    codec->ResetEncoder();
  }
}

class VideoCodecDecodeSizeTest : public ::testing::TestWithParam<std::pair<int, int>> {};

// What this host's encoder makes, this host's decoder shows: at its size, upright and on its side.
TEST_P(VideoCodecDecodeSizeTest, AnEncodedPictureIsShownAsItWas) {
  const auto [width, height] = GetParam();
  const std::vector<EncodedAccessUnit> units = EncodedPictures(width, height, 30);
  if (units.empty()) {
    ASSERT_FALSE(PP_EXPECTS_VIDEO_ENCODER) << "no H264 encoded";
    GTEST_SKIP() << "this host encodes no H264 of this size";
  }
  const std::unique_ptr<IVideoCodec> decoder = CreatePlatformVideoCodec();
  ASSERT_TRUE(decoder->ConfigureDecoder());
  ExpectTheQuarterFrame(DecodeAll(*decoder, units), width, height);
}

INSTANTIATE_TEST_SUITE_P(Sizes, VideoCodecDecodeSizeTest,
                         ::testing::Values(std::pair{640, 360}, std::pair{360, 640}, std::pair{1920, 1080},
                                           std::pair{1080, 1920}),
                         [](const auto& size) {
                           return std::to_string(size.param.first) + "x" + std::to_string(size.param.second);
                         });

// A picture larger than the largest one sent is not shown, and its sender's next one of a size that is sent, is.
TEST(VideoCodecDecodeTest, APictureLargerThanTheLargestSentIsNotShown) {
  const std::vector<EncodedAccessUnit> larger = EncodedPictures(1920, 1200, 30);
  const std::vector<EncodedAccessUnit> sent = EncodedPictures(640, 360, 30);
  if (larger.empty() || sent.empty()) {
    ASSERT_FALSE(PP_EXPECTS_VIDEO_ENCODER) << larger.size() << " and " << sent.size() << " pictures encoded";
    GTEST_SKIP() << "this host encodes no 1920x1200 H264";
  }
  const std::unique_ptr<IVideoCodec> decoder = CreatePlatformVideoCodec();
  ASSERT_TRUE(decoder->ConfigureDecoder());
  const Decoded refused = DecodeAll(*decoder, larger);
  EXPECT_FALSE(refused.last) << refused.each;
  ExpectTheQuarterFrame(DecodeAll(*decoder, sent), 640, 360);
}

} // namespace
} // namespace pp::media
