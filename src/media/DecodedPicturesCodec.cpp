#include "media/DecodedPicturesCodec.h"

#include "common/Logger.h"
#include "media/H264Headers.h"

#include <bit>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "media/types/Names.h"

namespace pp::media {
namespace {

logging::Logger& CodecLog() {
  static logging::Logger log = logging::getLogger("VideoCodec");
  return log;
}

class DecodedPicturesCodec final : public IVideoCodec {
public:
  explicit DecodedPicturesCodec(std::unique_ptr<IVideoCodec> codec) : codec_(std::move(codec)) {}

  std::string BackendName() const override { return codec_->BackendName(); }
  bool HasEncoder() const override { return codec_->HasEncoder(); }
  bool HasDecoder() const override { return codec_->HasDecoder(); }
  bool EncoderSupported() const override { return codec_->EncoderSupported(); }
  Roe<void> ConfigureEncoder(const int width, const int height, const int fps) override {
    return codec_->ConfigureEncoder(width, height, fps);
  }
  Roe<void> ConfigureDecoder() override { return codec_->ConfigureDecoder(); }
  Roe<EncodedAccessUnit> Encode(const VideoFrameI420& frame, const bool force_keyframe) override {
    return codec_->Encode(frame, force_keyframe);
  }
  Roe<std::optional<VideoFrameRgba>> Decode(const uint8_t* annex_b, const size_t size) override {
    const bool was_refused = refused_;
    bool first = true;
    for (const AnnexBNal& nal : ParseAnnexB(annex_b, size)) {
      if (nal.type == 7) {
        const std::vector<uint8_t> rbsp = NalToRbsp(nal.data, nal.size);
        ParsedSps sps;
        const bool read = ParseSpsRbsp(rbsp.data(), rbsp.size(), sps);
        refused_ = !read || (!first && refused_);
        first = false;
      }
    }
    if (refused_) {
      if (!was_refused && std::has_single_bit(++refusals_)) {
        CodecLog().warning << "video not decoded: the picture is larger than what is decoded, or its SPS was not read"
                           << " starts=" << refusals_;
      }
      return Error(kPictureNotDecoded);
    }
    return codec_->Decode(annex_b, size);
  }
  void SetTargetBitrate(const int64_t bps) override { codec_->SetTargetBitrate(bps); }
  void ResetEncoder() override { codec_->ResetEncoder(); }
  void ResetDecoder() override { codec_->ResetDecoder(); }
  bool NotResponding() const override { return codec_->NotResponding(); }

private:
  std::unique_ptr<IVideoCodec> codec_;
  /** An SPS of the last unit that had any was of a picture that is not decoded. */
  bool refused_ = false;
  /** How often that began. */
  uint64_t refusals_ = 0;
};

} // namespace

std::unique_ptr<IVideoCodec> MakeDecodedPicturesCodec(std::unique_ptr<IVideoCodec> codec) {
  return std::make_unique<DecodedPicturesCodec>(std::move(codec));
}

} // namespace pp::media
