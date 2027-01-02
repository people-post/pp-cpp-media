#include "media/PictureReadBack.h"

#include "media/VideoYuv.h"

#include <cstring>
#include "media/types/Names.h"

namespace pp::media {
namespace {

bool Holds(const MappedPicture& picture, const MappedPicture::Plane& plane, const int row_bytes, const int rows) {
  const uint64_t row = static_cast<uint64_t>(row_bytes);
  const uint64_t end = plane.offset + static_cast<uint64_t>(rows - 1) * plane.pitch + row;
  return row <= plane.pitch && end <= picture.size;
}

const uint8_t* RowOf(const MappedPicture& picture, const MappedPicture::Plane& plane, const int row) {
  return picture.bytes + plane.offset + static_cast<size_t>(row) * plane.pitch;
}

} // namespace

bool MappedPictureToRgba(const MappedPicture& picture, const int width, const int height, VideoFrameRgba& out) {
  if (!picture.bytes || width <= 0 || height <= 0 || width > picture.width || height > picture.height) {
    return false;
  }
  const int chroma_width = (width - 1) / 2 + 1;
  const int chroma_height = (height - 1) / 2 + 1;
  if (!Holds(picture, picture.y, width, height) ||
      !Holds(picture, picture.u, picture.interleaved ? chroma_width * 2 : chroma_width, chroma_height) ||
      (!picture.interleaved && !Holds(picture, picture.v, chroma_width, chroma_height))) {
    return false;
  }
  VideoFrameI420 frame;
  frame.width = width;
  frame.height = height;
  frame.y.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
  frame.u.resize(static_cast<size_t>(chroma_width) * static_cast<size_t>(chroma_height));
  frame.v.resize(frame.u.size());
  for (int row = 0; row < height; ++row) {
    std::memcpy(frame.y.data() + static_cast<size_t>(row) * static_cast<size_t>(width), RowOf(picture, picture.y, row),
                static_cast<size_t>(width));
  }
  for (int row = 0; row < chroma_height; ++row) {
    uint8_t* u = frame.u.data() + static_cast<size_t>(row) * static_cast<size_t>(chroma_width);
    uint8_t* v = frame.v.data() + static_cast<size_t>(row) * static_cast<size_t>(chroma_width);
    const uint8_t* u_row = RowOf(picture, picture.u, row);
    if (picture.interleaved) {
      for (int col = 0; col < chroma_width; ++col) {
        u[col] = u_row[col * 2];
        v[col] = u_row[col * 2 + 1];
      }
    } else {
      std::memcpy(u, u_row, static_cast<size_t>(chroma_width));
      std::memcpy(v, RowOf(picture, picture.v, row), static_cast<size_t>(chroma_width));
    }
  }
  return I420ToRgba(frame, out);
}

} // namespace pp::media
