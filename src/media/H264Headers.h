#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * A peer's H.264 bytes as a decoder that parses them itself needs them (VA-API's): the NAL units of an access unit and
 * the headers in them (ITU-T H.264 § 7.3).
 */
namespace pp::media {

/** One NAL unit, pointing into the bytes it was found in; `type` is its nal_unit_type. */
struct AnnexBNal {
  const uint8_t* data = nullptr;
  size_t size = 0;
  int type = 0;
};

/** The NAL units of `size` bytes in the byte stream format (Annex B); an empty one is left out. */
std::vector<AnnexBNal> ParseAnnexB(const uint8_t* data, size_t size);
void AppendStartCodeAndNal(std::vector<uint8_t>& out, const uint8_t* data, size_t size);
/** A NAL unit without its emulation prevention bytes, its header byte still first: what the readers below take. */
std::vector<uint8_t> NalToRbsp(const uint8_t* data, size_t size);

struct ParsedSps {
  int profile_idc = 66;
  int level_idc = 31;
  int chroma_format_idc = 1;
  int bit_depth_luma_minus8 = 0;
  int bit_depth_chroma_minus8 = 0;
  int log2_max_frame_num_minus4 = 0;
  int pic_order_cnt_type = 0;
  int log2_max_pic_order_cnt_lsb_minus4 = 0;
  int delta_pic_order_always_zero_flag = 0;
  int max_num_ref_frames = 1;
  int pic_width_in_mbs_minus1 = 0;
  int pic_height_in_map_units_minus1 = 0;
  int frame_mbs_only_flag = 1;
  int direct_8x8_inference_flag = 1;
  int frame_cropping_flag = 0;
  int crop_left = 0;
  int crop_right = 0;
  int crop_top = 0;
  int crop_bottom = 0;
  int coded_width = 0;
  int coded_height = 0;
  int width = 0;
  int height = 0;
};

struct ParsedPps {
  int pic_parameter_set_id = 0;
  int seq_parameter_set_id = 0;
  int entropy_coding_mode_flag = 0;
  int bottom_field_pic_order_in_frame_present_flag = 0;
  int num_ref_idx_l0_default_active_minus1 = 0;
  int num_ref_idx_l1_default_active_minus1 = 0;
  int weighted_pred_flag = 0;
  int weighted_bipred_idc = 0;
  int pic_init_qp_minus26 = 0;
  int chroma_qp_index_offset = 0;
  int deblocking_filter_control_present_flag = 1;
  int constrained_intra_pred_flag = 0;
  int redundant_pic_cnt_present_flag = 0;
  int transform_8x8_mode_flag = 0;
  int second_chroma_qp_index_offset = 0;
};

struct ParsedSliceHeader {
  int first_mb_in_slice = 0;
  int slice_type = 0;
  int pic_parameter_set_id = 0;
  int frame_num = 0;
  int idr_pic_id = 0;
  int pic_order_cnt_lsb = 0;
  int num_ref_idx_active_override_flag = 0;
  int num_ref_idx_l0_active_minus1 = 0;
  int num_ref_idx_l1_active_minus1 = 0;
  int cabac_init_idc = 0;
  int slice_qp_delta = 0;
  int disable_deblocking_filter_idc = 0;
  int slice_alpha_c0_offset_div2 = 0;
  int slice_beta_offset_div2 = 0;
  size_t header_bit_size = 0; // bits from start of RBSP (incl. NAL header)
  bool idr = false;
};

/**
 * Each: false when `rbsp` does not hold the header (it ends inside it, or a number is outside its range in the standard),
 * or holds one this decoder does not handle.
 */
bool ParseSpsRbsp(const uint8_t* rbsp, size_t size, ParsedSps& out);
bool ParsePpsRbsp(const uint8_t* rbsp, size_t size, ParsedPps& out);
bool ParseSliceHeader(const uint8_t* rbsp, size_t size, const ParsedSps& sps, const ParsedPps& pps, bool idr,
                      ParsedSliceHeader& out);

} // namespace pp::media
