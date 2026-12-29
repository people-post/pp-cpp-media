#include "media/H264Headers.h"

#include <algorithm>

namespace pp::media {
namespace {

size_t FindStartCode(const uint8_t* data, size_t size, size_t from, size_t* start_code_len) {
  for (size_t i = from; i + 3 <= size; ++i) {
    if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) {
      *start_code_len = 3;
      return i;
    }
    if (i + 4 <= size && data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 0 && data[i + 3] == 1) {
      *start_code_len = 4;
      return i;
    }
  }
  *start_code_len = 0;
  return size;
}

class BitReader {
public:
  BitReader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

  bool Ok() const { return ok_; }
  size_t BitsRead() const { return bits_read_; }

  uint32_t ReadBits(int n) {
    uint32_t v = 0;
    for (int i = 0; i < n; ++i) {
      v = (v << 1) | ReadBit();
    }
    return v;
  }
  uint32_t ReadUe() {
    int zeros = 0;
    while (Ok() && ReadBit() == 0) {
      ++zeros;
      if (zeros > 31) {
        ok_ = false;
        return 0;
      }
    }
    if (!Ok()) {
      return 0;
    }
    uint32_t v = 1;
    if (zeros) {
      v = (1u << zeros) | ReadBits(zeros);
    }
    return v - 1;
  }
  int32_t ReadSe() {
    const uint32_t v = ReadUe();
    if ((v & 1) == 0) {
      return -static_cast<int32_t>(v / 2);
    }
    return static_cast<int32_t>((v + 1) / 2);
  }
  /** A ue(v) of at most `max`, its range in the standard: a larger one is as input that ended (Ok()). */
  int ReadUeUpTo(uint32_t max) {
    const uint32_t v = ReadUe();
    if (v > max) {
      ok_ = false;
      return 0;
    }
    return static_cast<int>(v);
  }
  /** An se(v) of `min` to `max`, likewise. */
  int ReadSeIn(int min, int max) {
    const int32_t v = ReadSe();
    if (v < min || v > max) {
      ok_ = false;
      return 0;
    }
    return v;
  }
  void SkipBits(int n) { (void)ReadBits(n); }

private:
  uint32_t ReadBit() {
    if (byte_pos_ >= size_) {
      ok_ = false;
      return 0;
    }
    const uint32_t bit = (data_[byte_pos_] >> (7 - bit_pos_)) & 1u;
    ++bits_read_;
    if (++bit_pos_ == 8) {
      bit_pos_ = 0;
      ++byte_pos_;
    }
    return bit;
  }

  const uint8_t* data_ = nullptr;
  size_t size_ = 0;
  size_t byte_pos_ = 0;
  int bit_pos_ = 0;
  size_t bits_read_ = 0;
  bool ok_ = true;
};

/** The largest width or height read: a generous real-world ceiling. */
constexpr int kMaxReasonableDimension = 16384;
/** The most reference indices of a list (§ 7.4.2.2: num_ref_idx_active_minus1 up to 31, for fields). */
constexpr int kMaxRefIdxMinus1 = 31;
/** More reference marking operations than one picture has use for: each of 32 fields unmarked and made long-term. */
constexpr int kMaxMarkingOperations = 66;

/** ref_pic_list_modification() of a list of `entries` (§ 7.3.3.1): at most one change for each, then the end mark. */
bool SkipRefPicListModification(BitReader& br, const int entries) {
  for (int i = 0; i <= entries; ++i) {
    const uint32_t idc = br.ReadUe();
    if (!br.Ok() || idc > 3) {
      return false;
    }
    if (idc == 3) {
      return true;
    }
    (void)br.ReadUe();
  }
  return false;
}

} // namespace

std::vector<AnnexBNal> ParseAnnexB(const uint8_t* data, size_t size) {
  std::vector<AnnexBNal> nals;
  size_t start_code_len = 0;
  size_t pos = FindStartCode(data, size, 0, &start_code_len);
  while (pos < size) {
    const size_t nal_start = pos + start_code_len;
    size_t next_start_code_len = 0;
    const size_t next_pos = FindStartCode(data, size, nal_start, &next_start_code_len);
    if (next_pos > nal_start) {
      AnnexBNal nal;
      nal.data = data + nal_start;
      nal.size = next_pos - nal_start;
      nal.type = nal.data[0] & 0x1F;
      nals.push_back(nal);
    }
    pos = next_pos;
    start_code_len = next_start_code_len;
  }
  return nals;
}

void AppendStartCodeAndNal(std::vector<uint8_t>& out, const uint8_t* data, size_t size) {
  static const uint8_t kStartCode[4] = {0, 0, 0, 1};
  out.insert(out.end(), kStartCode, kStartCode + 4);
  out.insert(out.end(), data, data + size);
}

std::vector<uint8_t> NalToRbsp(const uint8_t* data, size_t size) {
  std::vector<uint8_t> rbsp;
  rbsp.reserve(size);
  for (size_t i = 0; i < size; ++i) {
    if (i + 2 < size && data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 3) {
      rbsp.push_back(0);
      rbsp.push_back(0);
      i += 2;
      continue;
    }
    rbsp.push_back(data[i]);
  }
  return rbsp;
}

bool ParseSpsRbsp(const uint8_t* rbsp, size_t size, ParsedSps& out) {
  if (size < 4) {
    return false;
  }
  BitReader br(rbsp + 1, size - 1); // skip NAL header
  out.profile_idc = static_cast<int>(br.ReadBits(8));
  br.SkipBits(8); // constraint flags + reserved
  out.level_idc = static_cast<int>(br.ReadBits(8));
  (void)br.ReadUeUpTo(31); // sps id
  out.chroma_format_idc = 1;
  if (out.profile_idc == 100 || out.profile_idc == 110 || out.profile_idc == 122 || out.profile_idc == 244 ||
      out.profile_idc == 44 || out.profile_idc == 83 || out.profile_idc == 86 || out.profile_idc == 118 ||
      out.profile_idc == 128 || out.profile_idc == 138 || out.profile_idc == 139 || out.profile_idc == 134) {
    out.chroma_format_idc = br.ReadUeUpTo(3);
    if (out.chroma_format_idc == 3) {
      br.SkipBits(1);
    }
    out.bit_depth_luma_minus8 = br.ReadUeUpTo(6);
    out.bit_depth_chroma_minus8 = br.ReadUeUpTo(6);
    br.SkipBits(1); // qpprime_y_zero_transform_bypass_flag
    if (br.ReadBits(1)) {
      return false; // scaling matrix not handled
    }
  }
  out.log2_max_frame_num_minus4 = br.ReadUeUpTo(12);
  out.pic_order_cnt_type = br.ReadUeUpTo(2);
  out.delta_pic_order_always_zero_flag = 0;
  if (out.pic_order_cnt_type == 0) {
    out.log2_max_pic_order_cnt_lsb_minus4 = br.ReadUeUpTo(12);
  } else if (out.pic_order_cnt_type == 1) {
    out.delta_pic_order_always_zero_flag = static_cast<int>(br.ReadBits(1));
    (void)br.ReadSe();
    (void)br.ReadSe();
    const uint32_t n = br.ReadUe();
    // num_ref_frames_in_pic_order_cnt_cycle is peer-controlled ue(v) (up to ~4 billion); the spec caps
    // it at 255. Bound it so a hostile SPS cannot force a multi-billion-iteration loop.
    if (n > 255) {
      return false;
    }
    for (uint32_t i = 0; i < n; ++i) {
      (void)br.ReadSe();
    }
  }
  out.max_num_ref_frames = br.ReadUeUpTo(16);
  br.SkipBits(1); // gaps
  out.pic_width_in_mbs_minus1 = br.ReadUeUpTo(kMaxReasonableDimension / 16 - 1);
  out.pic_height_in_map_units_minus1 = br.ReadUeUpTo(kMaxReasonableDimension / 16 - 1);
  out.frame_mbs_only_flag = static_cast<int>(br.ReadBits(1));
  if (!out.frame_mbs_only_flag) {
    br.SkipBits(1);
  }
  out.direct_8x8_inference_flag = static_cast<int>(br.ReadBits(1));
  out.frame_cropping_flag = static_cast<int>(br.ReadBits(1));
  if (out.frame_cropping_flag) {
    out.crop_left = br.ReadUeUpTo(kMaxReasonableDimension);
    out.crop_right = br.ReadUeUpTo(kMaxReasonableDimension);
    out.crop_top = br.ReadUeUpTo(kMaxReasonableDimension);
    out.crop_bottom = br.ReadUeUpTo(kMaxReasonableDimension);
  }
  if (!br.Ok()) {
    return false;
  }
  // pic_width_in_mbs_minus1 / pic_height_in_map_units_minus1 / crop_* are peer-controlled ue(v) values
  // (up to ~4 billion each): compute in int64_t and bound the result to a generous real-world ceiling,
  // so a hostile SPS cannot overflow the int math into a bogus width/height.
  const int64_t width_mbs = static_cast<int64_t>(out.pic_width_in_mbs_minus1) + 1;
  const int64_t height_mbs =
      (static_cast<int64_t>(out.pic_height_in_map_units_minus1) + 1) * (2 - out.frame_mbs_only_flag);
  const int64_t coded_width = width_mbs * 16;
  const int64_t coded_height = height_mbs * 16;
  if (coded_width <= 0 || coded_height <= 0 || coded_width > kMaxReasonableDimension ||
      coded_height > kMaxReasonableDimension) {
    return false;
  }
  int64_t width = coded_width;
  int64_t height = coded_height;
  if (out.frame_cropping_flag) {
    const int64_t crop_unit_x = (out.chroma_format_idc == 1 || out.chroma_format_idc == 2) ? 2 : 1;
    const int64_t crop_unit_y =
        (out.chroma_format_idc == 1) ? (2 * (2 - out.frame_mbs_only_flag)) : (2 - out.frame_mbs_only_flag);
    width -= (static_cast<int64_t>(out.crop_left) + out.crop_right) * crop_unit_x;
    height -= (static_cast<int64_t>(out.crop_top) + out.crop_bottom) * crop_unit_y;
  }
  if (width <= 0 || height <= 0) {
    return false;
  }
  out.coded_width = static_cast<int>(coded_width);
  out.coded_height = static_cast<int>(coded_height);
  out.width = static_cast<int>(width);
  out.height = static_cast<int>(height);
  return true;
}

bool ParsePpsRbsp(const uint8_t* rbsp, size_t size, ParsedPps& out) {
  if (size < 2) {
    return false;
  }
  BitReader br(rbsp + 1, size - 1);
  out.pic_parameter_set_id = br.ReadUeUpTo(255);
  out.seq_parameter_set_id = br.ReadUeUpTo(31);
  out.entropy_coding_mode_flag = static_cast<int>(br.ReadBits(1));
  out.bottom_field_pic_order_in_frame_present_flag = static_cast<int>(br.ReadBits(1));
  if (br.ReadUe() != 0) {
    return false; // FMO unsupported
  }
  out.num_ref_idx_l0_default_active_minus1 = br.ReadUeUpTo(kMaxRefIdxMinus1);
  out.num_ref_idx_l1_default_active_minus1 = br.ReadUeUpTo(kMaxRefIdxMinus1);
  out.weighted_pred_flag = static_cast<int>(br.ReadBits(1));
  out.weighted_bipred_idc = static_cast<int>(br.ReadBits(2));
  out.pic_init_qp_minus26 = br.ReadSeIn(-62, 25);
  (void)br.ReadSeIn(-26, 25); // qs
  out.chroma_qp_index_offset = br.ReadSeIn(-12, 12);
  out.deblocking_filter_control_present_flag = static_cast<int>(br.ReadBits(1));
  out.constrained_intra_pred_flag = static_cast<int>(br.ReadBits(1));
  out.redundant_pic_cnt_present_flag = static_cast<int>(br.ReadBits(1));
  if (!br.Ok()) {
    return false;
  }
  // Optional High-profile more_rbsp_data() tail. VideoToolbox Baseline PPS is often
  // 3 payload bytes ending in rbsp_trailing_bits (0x80). Comparing against the full NAL
  // size (including the header byte) falsely treated that trailing byte as
  // transform_8x8_mode_flag=1 → VA High profile + black frames with a tiny corner scrap.
  out.transform_8x8_mode_flag = 0;
  out.second_chroma_qp_index_offset = out.chroma_qp_index_offset;
  const size_t payload_size = size - 1;
  const size_t consumed_bytes = (br.BitsRead() + 7) / 8;
  if (consumed_bytes + 1 < payload_size) {
    out.transform_8x8_mode_flag = static_cast<int>(br.ReadBits(1));
    if (br.Ok() && br.ReadBits(1) == 0) {
      const int second = br.ReadSeIn(-12, 12);
      if (br.Ok()) {
        out.second_chroma_qp_index_offset = second;
      }
    }
  }
  return true;
}

bool ParseSliceHeader(const uint8_t* rbsp, size_t size, const ParsedSps& sps, const ParsedPps& pps, bool idr,
                      ParsedSliceHeader& out) {
  if (size < 2) {
    return false;
  }
  BitReader br(rbsp, size);
  br.SkipBits(8); // NAL header
  out.idr = idr;
  const int picture_mbs = (sps.coded_width / 16) * (sps.coded_height / 16);
  out.first_mb_in_slice = br.ReadUeUpTo(static_cast<uint32_t>(std::max(picture_mbs, 1) - 1));
  out.slice_type = br.ReadUeUpTo(9) % 5;
  out.pic_parameter_set_id = br.ReadUeUpTo(255);
  const int frame_num_bits = sps.log2_max_frame_num_minus4 + 4;
  out.frame_num = static_cast<int>(br.ReadBits(frame_num_bits));
  if (!sps.frame_mbs_only_flag) {
    if (br.ReadBits(1)) {
      br.SkipBits(1); // bottom_field_flag
    }
  }
  if (idr) {
    out.idr_pic_id = br.ReadUeUpTo(65535);
  }
  if (sps.pic_order_cnt_type == 0) {
    const int poc_bits = sps.log2_max_pic_order_cnt_lsb_minus4 + 4;
    out.pic_order_cnt_lsb = static_cast<int>(br.ReadBits(poc_bits));
    if (pps.bottom_field_pic_order_in_frame_present_flag) {
      (void)br.ReadSe();
    }
  } else if (sps.pic_order_cnt_type == 1 && sps.delta_pic_order_always_zero_flag == 0) {
    (void)br.ReadSe();
    if (pps.bottom_field_pic_order_in_frame_present_flag) {
      (void)br.ReadSe();
    }
  }
  if (pps.redundant_pic_cnt_present_flag) {
    (void)br.ReadUeUpTo(127);
  }
  if (out.slice_type == 1) { // B
    br.SkipBits(1);
  }
  out.num_ref_idx_l0_active_minus1 = pps.num_ref_idx_l0_default_active_minus1;
  out.num_ref_idx_l1_active_minus1 = pps.num_ref_idx_l1_default_active_minus1;
  if (out.slice_type == 0 || out.slice_type == 1) { // P or B
    out.num_ref_idx_active_override_flag = static_cast<int>(br.ReadBits(1));
    if (out.num_ref_idx_active_override_flag) {
      out.num_ref_idx_l0_active_minus1 = br.ReadUeUpTo(kMaxRefIdxMinus1);
      if (out.slice_type == 1) {
        out.num_ref_idx_l1_active_minus1 = br.ReadUeUpTo(kMaxRefIdxMinus1);
      }
    }
    // ref_pic_list_modification — only modification_flag
    if (br.ReadBits(1) && !SkipRefPicListModification(br, out.num_ref_idx_l0_active_minus1 + 1)) {
      return false;
    }
    if (out.slice_type == 1 && br.ReadBits(1) &&
        !SkipRefPicListModification(br, out.num_ref_idx_l1_active_minus1 + 1)) {
      return false;
    }
  }
  if ((pps.weighted_pred_flag && out.slice_type == 0) || (pps.weighted_bipred_idc == 1 && out.slice_type == 1)) {
    return false; // weighted pred not handled
  }
  if (idr) {
    br.SkipBits(1); // no_output_of_prior_pics_flag
    br.SkipBits(1); // long_term_reference_flag
  } else if (out.slice_type != 2) {
    // adaptive_ref_pic_marking_mode_flag for non-IDR ref NALs — present when nal_ref_idc != 0
    // Caller only feeds ref slices from typical WebRTC CBP; skip if flag set with MMCO.
    // We detect nal_ref via idr/non-idr type; non-IDR slices from encoder are refs.
    // For nal_ref_idc: read from original NAL header byte.
  }
  // Re-parse marking using nal_ref_idc from first byte.
  // Simpler path: for CBP I/P with no MMCO, adaptive flag is 0.
  // The bits above for idr already consumed dec_ref_pic_marking.
  // For non-IDR P with nal_ref_idc!=0 we still need adaptive_ref_pic_marking_mode_flag.
  if (!idr) {
    const int nal_ref_idc = (rbsp[0] >> 5) & 0x3;
    if (nal_ref_idc != 0) {
      if (br.ReadBits(1)) {
        for (int i = 0;; ++i) {
          const uint32_t op = br.ReadUe();
          if (op == 0) {
            break;
          }
          if (op > 6 || i == kMaxMarkingOperations) {
            return false;
          }
          if (op == 1 || op == 3) {
            (void)br.ReadUe();
          }
          if (op == 2) {
            (void)br.ReadUe();
          }
          if (op == 3 || op == 6) {
            (void)br.ReadUe();
          }
          if (op == 4) {
            (void)br.ReadUe();
          }
          if (op == 5) {
            (void)br.ReadUe();
          }
        }
      }
    }
  }
  if (pps.entropy_coding_mode_flag && out.slice_type != 2) {
    out.cabac_init_idc = br.ReadUeUpTo(2);
  }
  out.slice_qp_delta = br.ReadSeIn(-87, 87);
  if (pps.deblocking_filter_control_present_flag) {
    out.disable_deblocking_filter_idc = br.ReadUeUpTo(2);
    if (out.disable_deblocking_filter_idc != 1) {
      out.slice_alpha_c0_offset_div2 = br.ReadSeIn(-6, 6);
      out.slice_beta_offset_div2 = br.ReadSeIn(-6, 6);
    }
  }
  if (!br.Ok()) {
    return false;
  }
  out.header_bit_size = br.BitsRead();
  return true;
}

} // namespace pp::media
