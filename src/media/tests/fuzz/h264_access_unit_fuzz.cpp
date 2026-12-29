// A peer's access unit, read as the decoders read it (H264Headers.h): its NAL units, then each parameter set and slice
// header by its type, a slice under the last sets read. What a decoder is told of it holds: the picture is one that is
// decoded, its cropping inside it, the slice inside the picture and its header inside the slice.

#include "media/H264Headers.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

using namespace pp::media;

namespace {

void Check(const bool holds) {
  if (!holds) {
    std::abort();
  }
}

void CheckSps(const ParsedSps& sps) {
  Check(DecodesPictureOf(sps.coded_width, sps.coded_height));
  Check(sps.width > 0 && sps.width <= sps.coded_width && sps.height > 0 && sps.height <= sps.coded_height);
}

void CheckSlice(const ParsedSliceHeader& slice, const ParsedSps& sps, const size_t rbsp_size) {
  Check(slice.first_mb_in_slice >= 0 && slice.first_mb_in_slice < sps.coded_width / 16 * (sps.coded_height / 16));
  Check(slice.header_bit_size > 8 && slice.header_bit_size <= rbsp_size * 8);
  Check(slice.num_ref_idx_l0_active_minus1 <= 31 && slice.num_ref_idx_l1_active_minus1 <= 31);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::optional<ParsedSps> sps;
  std::optional<ParsedPps> pps;
  std::vector<uint8_t> written;
  const std::vector<AnnexBNal> nals = ParseAnnexB(data, size);
  for (const AnnexBNal& nal : nals) {
    Check(nal.size > 0 && nal.data > data && nal.data + nal.size <= data + size);
    AppendStartCodeAndNal(written, nal.data, nal.size);
    const std::vector<uint8_t> rbsp = NalToRbsp(nal.data, nal.size);
    Check(rbsp.size() <= nal.size);
    if (nal.type == 7) {
      if (ParsedSps read; ParseSpsRbsp(rbsp.data(), rbsp.size(), read)) {
        CheckSps(read);
        sps = read;
      }
    } else if (nal.type == 8) {
      if (ParsedPps read; ParsePpsRbsp(rbsp.data(), rbsp.size(), read)) {
        pps = read;
      }
    } else if ((nal.type == 1 || nal.type == 5) && sps && pps) {
      if (ParsedSliceHeader read; ParseSliceHeader(rbsp.data(), rbsp.size(), *sps, *pps, nal.type == 5, read)) {
        CheckSlice(read, *sps, rbsp.size());
      }
    }
  }
  // As Android's decoder is given them: the same units, each after a start code.
  Check(ParseAnnexB(written.data(), written.size()).size() == nals.size());
  return 0;
}
