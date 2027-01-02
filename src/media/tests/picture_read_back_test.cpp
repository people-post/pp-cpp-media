// What is read of a decoder's mapped picture (PictureReadBack.h): the part asked for, in each layout a driver maps, and
// nothing when it does not lie inside the picture and its bytes.
#include "media/PictureReadBack.h"
#include "media/VideoYuv.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace pp::media {
namespace {

constexpr uint32_t kMost = std::numeric_limits<uint32_t>::max();
constexpr int kMostSide = std::numeric_limits<int>::max();

enum class Layout { Nv12, UThenV, VThenU };

/** A picture as a driver maps it, in bytes that end with its last row: red left of `split`, blue from there. */
struct Mapped {
  std::vector<uint8_t> bytes;
  MappedPicture picture;

  Mapped(const int width, const int height, const Layout layout, const int padding, const int split) {
    const bool interleaved = layout == Layout::Nv12;
    const int chroma_width = (width + 1) / 2;
    const int chroma_height = (height + 1) / 2;
    picture.width = width;
    picture.height = height;
    picture.interleaved = interleaved;
    const auto add = [&](const int row_bytes, const int rows, const std::function<uint8_t(int)>& at) {
      const MappedPicture::Plane plane{static_cast<uint32_t>(bytes.size()), static_cast<uint32_t>(row_bytes + padding)};
      for (int row = 0; row < rows; ++row) {
        for (int x = 0; x < row_bytes; ++x) {
          bytes.push_back(at(x));
        }
        if (row + 1 < rows) {
          bytes.insert(bytes.end(), static_cast<size_t>(padding), 0);
        }
      }
      return plane;
    };
    const auto u = [&](const int x) { return static_cast<uint8_t>(x * 2 < split ? 90 : 240); };
    const auto v = [&](const int x) { return static_cast<uint8_t>(x * 2 < split ? 240 : 110); };
    picture.y = add(width, height, [&](const int x) { return static_cast<uint8_t>(x < split ? 81 : 41); });
    if (interleaved) {
      picture.u = add(chroma_width * 2, chroma_height, [&](const int x) { return x % 2 == 0 ? u(x / 2) : v(x / 2); });
    } else if (layout == Layout::UThenV) {
      picture.u = add(chroma_width, chroma_height, u);
      picture.v = add(chroma_width, chroma_height, v);
    } else {
      picture.v = add(chroma_width, chroma_height, v);
      picture.u = add(chroma_width, chroma_height, u);
    }
    bytes.shrink_to_fit();
    picture.bytes = bytes.data();
    picture.size = bytes.size();
  }
};

/** R for red, B for blue, ? for another, of a pixel. */
char ColourAt(const VideoFrameRgba& frame, const int x, const int y) {
  const size_t at = (static_cast<size_t>(y) * static_cast<size_t>(frame.width) + static_cast<size_t>(x)) * 4;
  const int red = frame.rgba[at];
  const int blue = frame.rgba[at + 2];
  return red > 200 && blue < 60 ? 'R' : blue > 200 && red < 60 ? 'B' : '?';
}

TEST(PictureReadBackTest, EachLayoutIsReadAsItLies) {
  for (const Layout layout : {Layout::Nv12, Layout::UThenV, Layout::VThenU}) {
    for (const int padding : {0, 1, 32}) {
      for (const auto& [width, height] : {std::pair{16, 8}, std::pair{15, 8}, std::pair{16, 7}, std::pair{15, 7}}) {
        SCOPED_TRACE(std::to_string(static_cast<int>(layout)) + ", " + std::to_string(width) + "x" +
                     std::to_string(height) + ", " + std::to_string(padding) + " between rows");
        const Mapped mapped(width, height, layout, padding, 8);
        VideoFrameRgba out;
        ASSERT_TRUE(MappedPictureToRgba(mapped.picture, width, height, out));
        ASSERT_EQ(out.width, width);
        ASSERT_EQ(out.height, height);
        ASSERT_EQ(out.rgba.size(), static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
        std::string wrong;
        for (int y = 0; y < height; ++y) {
          for (int x = 0; x < width; ++x) {
            if (ColourAt(out, x, y) != (x < 8 ? 'R' : 'B')) {
              wrong += " " + std::to_string(x) + "," + std::to_string(y);
            }
          }
        }
        EXPECT_EQ(wrong, "");
      }
    }
  }
}

TEST(PictureReadBackTest, ThePartAskedForIsInsideThePicture) {
  const Mapped mapped(16, 8, Layout::Nv12, 0, 8);
  VideoFrameRgba out;
  EXPECT_TRUE(MappedPictureToRgba(mapped.picture, 1, 1, out));
  EXPECT_TRUE(MappedPictureToRgba(mapped.picture, 16, 6, out));
  for (const int side : {-kMostSide - 1, -1, 0, 17, kMostSide}) {
    EXPECT_FALSE(MappedPictureToRgba(mapped.picture, side, 8, out)) << side;
  }
  for (const int side : {-kMostSide - 1, -1, 0, 9, kMostSide}) {
    EXPECT_FALSE(MappedPictureToRgba(mapped.picture, 16, side, out)) << side;
  }
  // Its bytes may hold more than the picture: what lies past its sides is not of it.
  MappedPicture narrower = mapped.picture;
  narrower.width = 14;
  EXPECT_TRUE(MappedPictureToRgba(narrower, 14, 8, out));
  EXPECT_FALSE(MappedPictureToRgba(narrower, 15, 8, out));
  MappedPicture lower = mapped.picture;
  lower.height = 6;
  EXPECT_TRUE(MappedPictureToRgba(lower, 16, 6, out));
  EXPECT_FALSE(MappedPictureToRgba(lower, 16, 7, out));
}

// What a driver says of its bytes is held against them: a row longer than its pitch, or a plane that ends past the end.
TEST(PictureReadBackTest, EachRowIsInsideThePitchAndTheBytes) {
  VideoFrameRgba out;
  const auto reads = [&](const Mapped& mapped, const std::function<void(MappedPicture&)>& change) {
    MappedPicture changed = mapped.picture;
    change(changed);
    return MappedPictureToRgba(changed, changed.width, changed.height, out);
  };
  for (const Layout layout : {Layout::Nv12, Layout::UThenV, Layout::VThenU}) {
    const Mapped mapped(16, 8, layout, 4, 8);
    ASSERT_TRUE(reads(mapped, [](MappedPicture&) {}));
    EXPECT_FALSE(reads(mapped, [](MappedPicture& p) { p.bytes = nullptr; }));
    EXPECT_FALSE(reads(mapped, [](MappedPicture& p) { p.size = 0; }));
    EXPECT_FALSE(reads(mapped, [](MappedPicture& p) { --p.size; }));
    EXPECT_TRUE(reads(mapped, [](MappedPicture& p) { p.size = std::numeric_limits<size_t>::max(); }));
    std::vector<MappedPicture::Plane MappedPicture::*> planes{&MappedPicture::y, &MappedPicture::u};
    if (layout != Layout::Nv12) {
      planes.push_back(&MappedPicture::v);
    }
    for (const auto plane : planes) {
      const uint32_t row = plane == &MappedPicture::y || layout == Layout::Nv12 ? 16 : 8;
      EXPECT_TRUE(reads(mapped, [&](MappedPicture& p) { (p.*plane).pitch = row; }));
      for (const uint32_t pitch : {0U, row - 1, kMost}) {
        EXPECT_FALSE(reads(mapped, [&](MappedPicture& p) { (p.*plane).pitch = pitch; })) << pitch;
      }
      EXPECT_TRUE(reads(mapped, [&](MappedPicture& p) { (p.*plane).offset = 0; }));
      const auto past = static_cast<uint32_t>(mapped.bytes.size());
      for (const uint32_t offset : {past - 1, past, kMost}) {
        EXPECT_FALSE(reads(mapped, [&](MappedPicture& p) { (p.*plane).offset = offset; })) << offset;
      }
    }
  }
}

TEST(PictureReadBackTest, AFrameWithLessThanItsSizeNeedsIsNotConverted) {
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
