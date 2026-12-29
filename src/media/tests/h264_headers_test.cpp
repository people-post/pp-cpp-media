// The H.264 headers a decoder reads itself (H264Headers.h): what real encoders write, each number at the ends of its
// range in the standard and past them, and input that ends anywhere.
#include "media/H264Headers.h"
#include "media/VideoLevelProfile.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace pp::media {
namespace {

using Bytes = std::vector<uint8_t>;

/** The largest a ue(v) can say, and the se(v) it is read as. */
constexpr uint32_t kUeMost = 0xFFFFFFFE;
constexpr int kSeMost = 2147483647;

class Bits {
public:
  Bits& U(const uint32_t value, const int count) {
    for (int i = count - 1; i >= 0; --i) {
      if (used_ % 8 == 0) {
        bytes_.push_back(0);
      }
      bytes_.back() = static_cast<uint8_t>(bytes_.back() | (((value >> i) & 1U) << (7 - used_ % 8)));
      ++used_;
    }
    return *this;
  }
  Bits& Ue(const uint32_t value) {
    const uint64_t code = static_cast<uint64_t>(value) + 1;
    int length = 0;
    while (code >> length != 0) {
      ++length;
    }
    U(0, length - 1);
    return U(static_cast<uint32_t>(code), length);
  }
  Bits& Se(const int value) {
    return Ue(value > 0 ? 2 * static_cast<uint32_t>(value) - 1 : 2 * (0U - static_cast<uint32_t>(value)));
  }
  size_t Used() const { return used_; }
  /** With the stop bit after them. */
  Bytes Done() const {
    Bits out = *this;
    return out.U(1, 1).bytes_;
  }

private:
  Bytes bytes_;
  size_t used_ = 0;
};

/** The numbers of an SPS as written; profile 100 writes the chroma format and the depths too. */
struct Sps {
  uint32_t profile = 66;
  uint32_t id = 0;
  uint32_t chroma = 1;
  uint32_t depth_luma = 0;
  uint32_t depth_chroma = 0;
  uint32_t frame_num_bits_minus4 = 0;
  uint32_t poc_type = 0;
  uint32_t poc_bits_minus4 = 0;
  uint32_t poc_cycle = 0;
  uint32_t ref_frames = 1;
  uint32_t width_mbs_minus1 = 39;
  uint32_t height_mbs_minus1 = 22;
  /** Pictures of whole frames; fields otherwise, whose height is written halved. */
  bool frames = true;
  uint32_t crop_left = 0;
  uint32_t crop_right = 0;
  uint32_t crop_top = 0;
  uint32_t crop_bottom = 4;

  Bytes Write() const {
    Bits bits;
    bits.U(0x67, 8).U(profile, 8).U(0, 8).U(31, 8).Ue(id);
    if (profile == 100) {
      bits.Ue(chroma);
      if (chroma == 3) {
        bits.U(0, 1);
      }
      bits.Ue(depth_luma).Ue(depth_chroma).U(0, 2);
    }
    bits.Ue(frame_num_bits_minus4).Ue(poc_type);
    if (poc_type == 0) {
      bits.Ue(poc_bits_minus4);
    } else if (poc_type == 1) {
      bits.U(1, 1).Se(-kSeMost).Se(kSeMost).Ue(poc_cycle);
      for (uint32_t i = 0; i < poc_cycle && i < 300; ++i) {
        bits.Se(1);
      }
    }
    bits.Ue(ref_frames).U(0, 1).Ue(width_mbs_minus1).Ue(height_mbs_minus1).U(frames ? 1 : 0, 1);
    if (!frames) {
      bits.U(0, 1);
    }
    bits.U(1, 1).U(1, 1);
    return bits.Ue(crop_left).Ue(crop_right).Ue(crop_top).Ue(crop_bottom).U(0, 1).Done();
  }
};

struct Pps {
  uint32_t id = 0;
  uint32_t sps_id = 0;
  uint32_t cabac = 0;
  uint32_t slice_groups_minus1 = 0;
  uint32_t refs_l0_minus1 = 0;
  uint32_t refs_l1_minus1 = 0;
  int init_qp = 0;
  int init_qs = 0;
  int chroma_qp = 0;
  uint32_t redundant = 0;

  Bytes Write() const {
    Bits bits;
    bits.U(0x68, 8).Ue(id).Ue(sps_id).U(cabac, 1).U(0, 1).Ue(slice_groups_minus1).Ue(refs_l0_minus1);
    bits.Ue(refs_l1_minus1).U(0, 1).U(0, 2).Se(init_qp).Se(init_qs).Se(chroma_qp).U(1, 1).U(0, 1).U(redundant, 1);
    return bits.Done();
  }
};

/** A P or B slice (type 0, 1), or an IDR one (type 7), of a picture of `Sps{}`. */
struct Slice {
  uint32_t first_mb = 0;
  uint32_t type = 0;
  /** The number written for `type`, when it is another. */
  std::optional<uint32_t> type_as{};
  uint32_t pps_id = 0;
  uint32_t idr_pic_id = 0;
  uint32_t redundant = 0;
  bool with_redundant = false;
  uint32_t refs_l0_minus1 = 0;
  uint32_t refs_l1_minus1 = 0;
  /** Changes of each reference list, and what the last says (3: the end). */
  int list_changes = 0;
  uint32_t list_end = 3;
  int markings = 0;
  uint32_t marking = 1;
  uint32_t cabac_init = 0;
  bool with_cabac = false;
  int qp_delta = 0;
  uint32_t deblock = 0;
  int alpha = 0;
  int beta = 0;

  bool Idr() const { return type == 7; }
  Bits WriteBits() const {
    Bits bits;
    bits.U(Idr() ? 0x65 : 0x61, 8).Ue(first_mb).Ue(type_as.value_or(type)).Ue(pps_id).U(0, 4);
    if (Idr()) {
      bits.Ue(idr_pic_id);
    }
    bits.U(0, 4); // pic_order_cnt_lsb
    if (with_redundant) {
      bits.Ue(redundant);
    }
    if (type == 1) {
      bits.U(0, 1);
    }
    if (!Idr()) {
      bits.U(1, 1).Ue(refs_l0_minus1);
      if (type == 1) {
        bits.Ue(refs_l1_minus1);
      }
      for (uint32_t list = 0; list <= type; ++list) {
        bits.U(1, 1);
        for (int i = 0; i < list_changes; ++i) {
          bits.Ue(static_cast<uint32_t>(i % 3)).Ue(kUeMost);
        }
        bits.Ue(list_end);
      }
      bits.U(1, 1);
      for (int i = 0; i < markings; ++i) {
        bits.Ue(marking);
        for (int numbers = marking == 5 ? 0 : marking == 3 ? 2 : 1; numbers > 0; --numbers) {
          bits.Ue(7);
        }
      }
      bits.Ue(0);
    } else {
      bits.U(0, 2);
    }
    if (with_cabac && !Idr()) {
      bits.Ue(cabac_init);
    }
    return bits.Se(qp_delta).Ue(deblock).Se(alpha).Se(beta);
  }
};

bool Reads(const Sps& sps) {
  const Bytes bytes = sps.Write();
  ParsedSps read;
  return ParseSpsRbsp(bytes.data(), bytes.size(), read);
}

bool Reads(const Pps& pps) {
  const Bytes bytes = pps.Write();
  ParsedPps read;
  return ParsePpsRbsp(bytes.data(), bytes.size(), read);
}

ParsedSps SpsOf(const Sps& sps) {
  const Bytes bytes = sps.Write();
  ParsedSps read;
  EXPECT_TRUE(ParseSpsRbsp(bytes.data(), bytes.size(), read));
  return read;
}

ParsedPps PpsOf(const Pps& pps) {
  const Bytes bytes = pps.Write();
  ParsedPps read;
  EXPECT_TRUE(ParsePpsRbsp(bytes.data(), bytes.size(), read));
  return read;
}

bool Read(const Slice& slice, ParsedSliceHeader& read) {
  Pps pps;
  pps.cabac = slice.with_cabac ? 1 : 0;
  pps.redundant = slice.with_redundant ? 1 : 0;
  const Bytes bytes = slice.WriteBits().Done();
  return ParseSliceHeader(bytes.data(), bytes.size(), SpsOf(Sps{}), PpsOf(pps), slice.Idr(), read);
}

bool Reads(const Slice& slice) {
  ParsedSliceHeader read;
  return Read(slice, read);
}

/** `T` with one unsigned number set: read at 0 and at `most`, refused above it and at the most a peer can write. */
template <typename T>
void UpTo(const char* name, const uint32_t most, const T& base, uint32_t T::* field) {
  for (const uint32_t value : {0U, most, most + 1, 0x7FFFFFFFU, 0x80000000U, kUeMost}) {
    T with = base;
    with.*field = value;
    EXPECT_EQ(Reads(with), value <= most) << name << " " << value;
  }
}

template <typename T>
void Within(const char* name, const int least, const int most, const T& base, int T::* field) {
  for (const int value : {-kSeMost, least - 1, least, 0, most, most + 1, kSeMost}) {
    T with = base;
    with.*field = value;
    EXPECT_EQ(Reads(with), value >= least && value <= most) << name << " " << value;
  }
}

TEST(H264HeadersTest, WhatRealEncodersWriteIsRead) {
  struct Real {
    const char* name;
    Bytes nal;
    int profile, width, height, refs;
  };
  const std::vector<Real> sets{
      {"x264, High",
       {0x67, 0x64, 0x00, 0x1e, 0xac, 0xd9, 0x40, 0xa0, 0x2f, 0xf9, 0x70, 0x11, 0x00,
        0x00, 0x03, 0x00, 0x01, 0x00, 0x00, 0x03, 0x00, 0x32, 0x0f, 0x16, 0x2d, 0x96},
       100,
       640,
       360,
       4},
      {"High 4:2:2",
       {0x67, 0x7A, 0x00, 0x1F, 0xBC, 0xD9, 0x40, 0x50, 0x05, 0xBA, 0x10, 0x00,
        0x00, 0x03, 0x00, 0xC0, 0x00, 0x00, 0x2A, 0xE0, 0xF1, 0x83, 0x19, 0x60},
       122,
       1280,
       720,
       4},
  };
  for (const Real& real : sets) {
    const Bytes rbsp = NalToRbsp(real.nal.data(), real.nal.size());
    ParsedSps sps;
    ASSERT_TRUE(ParseSpsRbsp(rbsp.data(), rbsp.size(), sps)) << real.name;
    EXPECT_EQ(sps.profile_idc, real.profile) << real.name;
    EXPECT_EQ(sps.width, real.width) << real.name;
    EXPECT_EQ(sps.height, real.height) << real.name;
    EXPECT_EQ(sps.max_num_ref_frames, real.refs) << real.name;
  }
  const Bytes pps_nal{0x68, 0xeb, 0xe3, 0xcb, 0x22, 0xc0};
  ParsedPps pps;
  ASSERT_TRUE(ParsePpsRbsp(pps_nal.data(), pps_nal.size(), pps));
  EXPECT_EQ(pps.entropy_coding_mode_flag, 1);
  EXPECT_EQ(pps.transform_8x8_mode_flag, 1) << "x264's High uses it";
  EXPECT_EQ(pps.chroma_qp_index_offset, -2);
  EXPECT_EQ(pps.second_chroma_qp_index_offset, -2);
}

TEST(H264HeadersTest, AnSpsIsReadAsWritten) {
  const ParsedSps read = SpsOf(Sps{});
  EXPECT_EQ(read.coded_width, 640);
  EXPECT_EQ(read.coded_height, 368);
  EXPECT_EQ(read.width, 640);
  EXPECT_EQ(read.height, 360);
}

TEST(H264HeadersTest, EachNumberOfAnSpsKeepsToItsRange) {
  UpTo("id", 31, Sps{}, &Sps::id);
  const Sps high{.profile = 100};
  UpTo("chroma format", 3, high, &Sps::chroma);
  UpTo("luma depth", 6, high, &Sps::depth_luma);
  UpTo("chroma depth", 6, high, &Sps::depth_chroma);
  UpTo("frame number bits", 12, Sps{}, &Sps::frame_num_bits_minus4);
  UpTo("order count type", 2, Sps{}, &Sps::poc_type);
  UpTo("order count bits", 12, Sps{}, &Sps::poc_bits_minus4);
  UpTo("order count cycle", 255, Sps{.poc_type = 1}, &Sps::poc_cycle);
  UpTo("reference frames", 16, Sps{}, &Sps::ref_frames);
  UpTo("width", 119, Sps{}, &Sps::width_mbs_minus1);
  UpTo("height", 119, Sps{}, &Sps::height_mbs_minus1);
}

// What is decoded is the largest picture sent, either way round, and no larger.
TEST(H264HeadersTest, APictureLargerThanTheLargestSentIsRefused) {
  for (int level = 0; level <= 255; ++level) {
    const VideoLevelProfile sent = ProfileForVideoLevel(static_cast<uint8_t>(level));
    const int width = (sent.width + 15) / 16 * 16;
    const int height = (sent.height + 15) / 16 * 16;
    EXPECT_TRUE(DecodesPictureOf(width, height)) << level;
    EXPECT_TRUE(DecodesPictureOf(height, width)) << level;
  }
  const auto of = [](const uint32_t width_mbs, const uint32_t height_mbs) {
    return Reads(Sps{.width_mbs_minus1 = width_mbs - 1, .height_mbs_minus1 = height_mbs - 1});
  };
  EXPECT_TRUE(of(120, 68));
  EXPECT_TRUE(of(68, 120));
  EXPECT_FALSE(of(120, 69));
  EXPECT_FALSE(of(69, 120));
  EXPECT_FALSE(of(121, 1));
  EXPECT_FALSE(of(1, 121));

  const auto of_fields = [](const uint32_t height_mbs) {
    return Sps{.width_mbs_minus1 = 119, .height_mbs_minus1 = height_mbs - 1, .frames = false, .crop_bottom = 2};
  };
  const ParsedSps fields = SpsOf(of_fields(34));
  EXPECT_EQ(fields.coded_height, 1088);
  EXPECT_EQ(fields.height, 1080);
  EXPECT_FALSE(Reads(of_fields(35)));
  constexpr int kMost = 2147483647;
  for (const int none : {0, -1, -kMost, kMost}) {
    EXPECT_FALSE(DecodesPictureOf(none, 640)) << none;
    EXPECT_FALSE(DecodesPictureOf(640, none)) << none;
  }
}

// The picture is never larger than what is decoded, and never empty.
TEST(H264HeadersTest, CroppingStaysInsideThePicture) {
  UpTo("left", 319, Sps{}, &Sps::crop_left);
  UpTo("right", 319, Sps{}, &Sps::crop_right);
  UpTo("top", 183, Sps{.crop_bottom = 0}, &Sps::crop_top);
  UpTo("bottom", 183, Sps{}, &Sps::crop_bottom);
  EXPECT_TRUE(Reads(Sps{.crop_left = 160, .crop_right = 159}));
  EXPECT_FALSE(Reads(Sps{.crop_left = 160, .crop_right = 160}));
  const ParsedSps least = SpsOf(Sps{.crop_left = 160, .crop_right = 159, .crop_top = 183, .crop_bottom = 0});
  EXPECT_EQ(least.width, 2);
  EXPECT_EQ(least.height, 2);
}

TEST(H264HeadersTest, EachNumberOfAPpsKeepsToItsRange) {
  UpTo("id", 255, Pps{}, &Pps::id);
  UpTo("sps id", 31, Pps{}, &Pps::sps_id);
  UpTo("slice groups", 0, Pps{}, &Pps::slice_groups_minus1);
  UpTo("references", 31, Pps{}, &Pps::refs_l0_minus1);
  UpTo("references of the second list", 31, Pps{}, &Pps::refs_l1_minus1);
  Within("qp", -62, 25, Pps{}, &Pps::init_qp);
  Within("qs", -26, 25, Pps{}, &Pps::init_qs);
  Within("chroma qp", -12, 12, Pps{}, &Pps::chroma_qp);
}

TEST(H264HeadersTest, ASliceHeaderIsReadAsWritten) {
  const Slice slice{.first_mb = 7,
                    .type = 1,
                    .refs_l0_minus1 = 2,
                    .refs_l1_minus1 = 1,
                    .list_changes = 1,
                    .markings = 2,
                    .qp_delta = -5,
                    .deblock = 2,
                    .alpha = 3,
                    .beta = -3};
  ParsedSliceHeader read;
  ASSERT_TRUE(Read(slice, read));
  EXPECT_EQ(read.first_mb_in_slice, 7);
  EXPECT_EQ(read.slice_type, 1);
  EXPECT_EQ(read.num_ref_idx_l0_active_minus1, 2);
  EXPECT_EQ(read.num_ref_idx_l1_active_minus1, 1);
  EXPECT_EQ(read.slice_qp_delta, -5);
  EXPECT_EQ(read.disable_deblocking_filter_idc, 2);
  EXPECT_EQ(read.slice_alpha_c0_offset_div2, 3);
  EXPECT_EQ(read.slice_beta_offset_div2, -3);
  EXPECT_EQ(read.header_bit_size, slice.WriteBits().Used());
}

TEST(H264HeadersTest, EachNumberOfASliceHeaderKeepsToItsRange) {
  UpTo("first macroblock", 40 * 23 - 1, Slice{}, &Slice::first_mb);
  UpTo("pps id", 255, Slice{}, &Slice::pps_id);
  UpTo("idr picture", 65535, Slice{.type = 7}, &Slice::idr_pic_id);
  UpTo("redundant picture", 127, Slice{.with_redundant = true}, &Slice::redundant);
  UpTo("references", 31, Slice{}, &Slice::refs_l0_minus1);
  UpTo("references of the second list", 31, Slice{.type = 1}, &Slice::refs_l1_minus1);
  UpTo("cabac table", 2, Slice{.with_cabac = true}, &Slice::cabac_init);
  Within("qp change", -87, 87, Slice{}, &Slice::qp_delta);
  UpTo("deblocking", 2, Slice{.alpha = 1, .beta = 1}, &Slice::deblock);
  Within("alpha", -6, 6, Slice{}, &Slice::alpha);
  Within("beta", -6, 6, Slice{}, &Slice::beta);
  // Types 5 to 9 say 0 to 4 of a picture whose slices are all of that type.
  for (const uint32_t type : {5U, 10U, 15U, 4294967290U}) {
    EXPECT_EQ(Reads(Slice{.type_as = type}), type == 5) << type;
  }
  EXPECT_TRUE(Reads(Slice{.type = 7, .type_as = 9}));
}

TEST(H264HeadersTest, AListIsChangedAtMostOnceForEachReference) {
  for (const uint32_t type : {0U, 1U}) {
    for (const uint32_t minus1 : {0U, 31U}) {
      const int most = static_cast<int>(minus1) + 1;
      Slice slice{.type = type, .refs_l0_minus1 = minus1, .refs_l1_minus1 = minus1, .list_changes = most};
      EXPECT_TRUE(Reads(slice)) << type << " " << minus1;
      slice.list_changes = most + 1;
      EXPECT_FALSE(Reads(slice)) << type << " " << minus1;
    }
    for (const uint32_t end : {4U, 0x7FFFFFFFU, kUeMost}) {
      EXPECT_FALSE(Reads(Slice{.type = type, .list_end = end})) << type << " " << end;
    }
  }
}

// What comes after them is read where it is: each kind of marking has the numbers the standard gives it.
TEST(H264HeadersTest, WhatFollowsTheMarkingsIsReadInItsPlace) {
  for (uint32_t kind = 1; kind <= 6; ++kind) {
    const Slice slice{.markings = 3, .marking = kind, .qp_delta = -5, .deblock = 0, .alpha = 3, .beta = -3};
    ParsedSliceHeader read;
    ASSERT_TRUE(Read(slice, read)) << kind;
    EXPECT_EQ(read.slice_qp_delta, -5) << kind;
    EXPECT_EQ(read.slice_alpha_c0_offset_div2, 3) << kind;
    EXPECT_EQ(read.slice_beta_offset_div2, -3) << kind;
    EXPECT_EQ(read.header_bit_size, slice.WriteBits().Used()) << kind;
  }
}

TEST(H264HeadersTest, TheMarkingsOfAPictureAreBounded) {
  EXPECT_TRUE(Reads(Slice{.markings = 66}));
  EXPECT_FALSE(Reads(Slice{.markings = 67}));
  EXPECT_TRUE(Reads(Slice{.markings = 1, .marking = 6}));
  EXPECT_FALSE(Reads(Slice{.markings = 1, .marking = 7}));
  EXPECT_FALSE(Reads(Slice{.markings = 1, .marking = kUeMost}));
}

// Input that ends anywhere, each loop of a slice header among it, is refused and the reading ends.
TEST(H264HeadersTest, AHeaderCutAnywhereIsRefused) {
  const Bytes sps = Sps{.profile = 100, .poc_type = 1, .poc_cycle = 3}.Write();
  for (size_t size = 0; size + 1 < sps.size(); ++size) {
    ParsedSps read;
    EXPECT_FALSE(ParseSpsRbsp(sps.data(), size, read)) << size;
  }
  const Bytes pps = Pps{.init_qp = -62, .init_qs = -26, .chroma_qp = -12}.Write();
  for (size_t size = 0; size + 1 < pps.size(); ++size) {
    ParsedPps read;
    EXPECT_FALSE(ParsePpsRbsp(pps.data(), size, read)) << size;
  }
  const ParsedSps of_sps = SpsOf(Sps{});
  const ParsedPps of_pps = PpsOf(Pps{});
  for (const uint32_t type : {0U, 1U, 7U}) {
    const Bytes slice = Slice{.type = type,
                              .refs_l0_minus1 = 3,
                              .refs_l1_minus1 = 3,
                              .list_changes = 4,
                              .markings = 4,
                              .qp_delta = 80,
                              .alpha = 6,
                              .beta = 6}
                            .WriteBits()
                            .Done();
    for (size_t size = 0; size + 1 < slice.size(); ++size) {
      ParsedSliceHeader read;
      EXPECT_FALSE(ParseSliceHeader(slice.data(), size, of_sps, of_pps, type == 7, read)) << type << " " << size;
    }
  }
}

// The PPS's optional end (§ 7.3.2.2): there when bits are left before the last 1 bit, whatever zeros follow that one.
TEST(H264HeadersTest, ThePpsTailIsReadWhenItIsThere) {
  const auto with_tail = [](const std::function<void(Bits&)>& tail,
                            const size_t zeros = 0) -> std::optional<ParsedPps> {
    Bits bits;
    bits.U(0x68, 8).Ue(0).Ue(0).U(0, 2).Ue(0).Ue(0).Ue(0).U(0, 3).Se(0).Se(0).Se(-2).U(4, 3);
    tail(bits);
    Bytes bytes = bits.Done();
    bytes.resize(bytes.size() + zeros);
    ParsedPps read;
    return ParsePpsRbsp(bytes.data(), bytes.size(), read) ? std::optional(read) : std::nullopt;
  };
  for (const size_t zeros : {0U, 1U, 3U}) {
    const auto none = with_tail([](Bits&) {}, zeros);
    ASSERT_TRUE(none) << zeros;
    EXPECT_EQ(none->transform_8x8_mode_flag, 0) << zeros;
    EXPECT_EQ(none->second_chroma_qp_index_offset, -2) << zeros;
    for (const uint32_t flag : {0U, 1U}) {
      const auto read = with_tail([flag](Bits& bits) { bits.U(flag, 1).U(0, 1).Se(3); }, zeros);
      ASSERT_TRUE(read) << zeros;
      EXPECT_EQ(read->transform_8x8_mode_flag, static_cast<int>(flag)) << zeros;
      EXPECT_EQ(read->second_chroma_qp_index_offset, 3) << zeros;
    }
  }
  for (const int second : {-kSeMost, -13, -12, 0, 12, 13, kSeMost}) {
    const auto read = with_tail([second](Bits& bits) { bits.U(1, 1).U(0, 1).Se(second); });
    EXPECT_EQ(read.has_value(), second >= -12 && second <= 12) << second;
  }
  EXPECT_FALSE(with_tail([](Bits& bits) { bits.U(1, 1).U(1, 1).Se(0); })) << "scaling lists are not handled";
  EXPECT_FALSE(with_tail([](Bits& bits) { bits.U(1, 1); })) << "a tail that ends inside";
}

TEST(H264HeadersTest, NalUnitsAreFoundBetweenStartCodes) {
  const Bytes stream{9, 0, 0, 1, 0x67, 1, 2, 0, 0, 0, 1, 0x68, 3, 0, 0, 1, 0, 0, 1, 0x65};
  const auto nals = ParseAnnexB(stream.data(), stream.size());
  ASSERT_EQ(nals.size(), 3U) << "an empty one is left out";
  EXPECT_EQ(nals[0].type, 7);
  EXPECT_EQ(Bytes(nals[0].data, nals[0].data + nals[0].size), (Bytes{0x67, 1, 2}));
  EXPECT_EQ(nals[1].type, 8);
  EXPECT_EQ(nals[2].type, 5);
  EXPECT_TRUE(ParseAnnexB(nullptr, 0).empty());
  const Bytes escaped{0x67, 0, 0, 3, 1, 0, 0, 3};
  EXPECT_EQ(NalToRbsp(escaped.data(), escaped.size()), (Bytes{0x67, 0, 0, 1, 0, 0}));
}

} // namespace
} // namespace pp::media
