#pragma once

#include "media/types/IVideoCodec.h"

#include <memory>
#include "media/types/Names.h"

namespace pp::media {

/** What is answered for a unit the decoder is not given. */
inline constexpr char kPictureNotDecoded[] = "H264 picture larger than what is decoded, or its SPS not read";

/**
 * `codec`, whose decoder is given nothing of a picture this build does not decode (an SPS that ParseSpsRbsp does not
 * read): not the access unit with its SPS, nor what follows until a unit whose every SPS is of one that is decoded.
 * Each of those is an error, so the sender is asked for a key picture. The log says when a run of them starts: the
 * first, second, fourth, eighth … of this codec, so a sender that goes between sizes does not fill it.
 */
std::unique_ptr<IVideoCodec> MakeDecodedPicturesCodec(std::unique_ptr<IVideoCodec> codec);

} // namespace pp::media
