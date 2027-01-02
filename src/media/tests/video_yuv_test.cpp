// I420 to RGBA (VideoYuv.h): a colour sample for every two pixels each way, the last of an odd side for one.
#include "media/VideoYuv.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "media/types/Names.h"

namespace pp::media {
namespace {

// Each colour sample differs from the ones beside, above and below it, so a pixel that took another's shows.
TEST(I420ToRgbaTest, EachPixelTakesItsOwnColourSample) {
  for (const auto& [width, height] : {std::pair{6, 4}, std::pair{5, 4}, std::pair{6, 3}, std::pair{5, 3},
                                      std::pair{1, 1}, std::pair{1, 4}, std::pair{6, 1}}) {
    SCOPED_TRACE(std::to_string(width) + "x" + std::to_string(height));
    const int chroma_width = (width + 1) / 2;
    const int chroma_height = (height + 1) / 2;
    const auto blue_at = [](const int x, const int y) { return (x + y) % 2 == 0; };
    VideoFrameI420 frame;
    frame.width = width;
    frame.height = height;
    frame.y.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 81);
    for (int y = 0; y < chroma_height; ++y) {
      for (int x = 0; x < chroma_width; ++x) {
        frame.u.push_back(blue_at(x, y) ? 240 : 90);
        frame.v.push_back(blue_at(x, y) ? 110 : 240);
      }
    }
    VideoFrameRgba out;
    ASSERT_TRUE(I420ToRgba(frame, out));
    ASSERT_EQ(out.width, width);
    ASSERT_EQ(out.height, height);
    ASSERT_EQ(out.rgba.size(), static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    std::string wrong;
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        const size_t at = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
        if ((out.rgba[at + 2] > out.rgba[at]) != blue_at(x / 2, y / 2)) {
          wrong += " " + std::to_string(x) + "," + std::to_string(y);
        }
      }
    }
    EXPECT_EQ(wrong, "");
  }
}

TEST(I420ToRgbaTest, AFrameWithLessThanItsSizeNeedsIsNotConverted) {
  VideoFrameRgba out;
  for (const auto& [width, height] : {std::pair{4, 4}, std::pair{3, 4}, std::pair{4, 3}, std::pair{3, 3}}) {
    VideoFrameI420 frame;
    frame.width = width;
    frame.height = height;
    frame.y.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 128);
    frame.u.assign(4, 128);
    frame.v.assign(4, 128);
    EXPECT_TRUE(I420ToRgba(frame, out)) << width << "x" << height;
    for (std::vector<uint8_t> VideoFrameI420::* plane : {&VideoFrameI420::y, &VideoFrameI420::u, &VideoFrameI420::v}) {
      VideoFrameI420 less = frame;
      (less.*plane).pop_back();
      EXPECT_FALSE(I420ToRgba(less, out)) << width << "x" << height;
      (less.*plane).clear();
      EXPECT_FALSE(I420ToRgba(less, out)) << width << "x" << height;
    }
  }
}

} // namespace
} // namespace pp::media
