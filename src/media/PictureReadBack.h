#pragma once

#include "media/types/IVideoCodec.h"

#include <cstddef>
#include <cstdint>
#include "media/types/Names.h"

namespace pp::media {

/** A 4:2:0 picture as a decoder's driver maps it: `size` bytes, and where each plane's rows lie in them. */
struct MappedPicture {
  struct Plane {
    uint32_t offset = 0;
    /** From one row to the next. */
    uint32_t pitch = 0;
  };
  const uint8_t* bytes = nullptr;
  size_t size = 0;
  int width = 0;
  int height = 0;
  /** NV12: U and V in turn, in one plane (`u`). */
  bool interleaved = false;
  Plane y;
  Plane u;
  Plane v;
};

/**
 * The upper left `width` x `height` of `picture`, as RGBA. False, and nothing read, unless that lies inside the
 * picture, each row read inside its plane's pitch and every one of them inside its bytes.
 */
bool MappedPictureToRgba(const MappedPicture& picture, int width, int height, VideoFrameRgba& out);

} // namespace pp::media
