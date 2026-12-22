// Golden tests against TI DLPU018J §2.4.3 examples (Table 2-114 / Table 2-116).
// Pixel values are written in the doc's display order (e.g. 04 05 06) as opaque byte triples.
#include "test_helpers.hpp"

using namespace enrle;

namespace {

using enrle_test::Bytes;
using enrle_test::DecodeExpectOk;
using enrle_test::P;
using enrle_test::Repeat;

const std::uint8_t kZeroBg[3] = {0x00, 0x00, 0x00};

std::vector<std::uint8_t> Decode1(const std::vector<std::uint8_t>& stream, int width, int height,
                                  CompressionMode mode) {
  return DecodeExpectOk(stream, width, height, 3, mode, kZeroBg);
}

// §2.4.3.1.1 Table 2-114, basic RLE, 22×2 px, line 2 implicit remainder zero after EOI.
TEST(SpecTable2114, BasicRleFullImage) {
  std::vector<std::uint8_t> s = Bytes({
      0x03, 0x04, 0x05, 0x06,                    // 040506 x3
      0x05, 0x77, 0x77, 0x77,                    // 777777 x5
      0x00, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C,  // literal x3
      0x02, 0x78, 0x9A, 0xBC,                    // 789ABC x2
      0x00, 0x00,                                // End-of-Line → pad 9×000000 (13+9=22)
      0x07, 0x1D, 0x1E, 0x1F,                    // 1D1E1F x7
      0x06, 0x21, 0x22, 0x23,                    // 212223 x6
      0x00, 0x01,                                // End-of-File (basic, 2 bytes)
  });
  auto img = Decode1(s, 22, 2, CompressionMode::BasicRle);
  std::vector<std::uint8_t> r1 = Repeat(P(0x040506), 3);
  auto t = Repeat(P(0x777777), 5); r1.insert(r1.end(), t.begin(), t.end());
  t = {0x04,0x05,0x06, 0x07,0x08,0x09, 0x0A,0x0B,0x0C}; r1.insert(r1.end(), t.begin(), t.end());
  t = Repeat(P(0x789ABC), 2); r1.insert(r1.end(), t.begin(), t.end());
  t = Repeat(P(0x000000), 9); r1.insert(r1.end(), t.begin(), t.end());  // EOL pad → 22 px
  EXPECT_EQ(r1.size(), 22 * 3);
  EXPECT_EQ(0, memcmp(img.data(), r1.data(), r1.size()));
  auto l2 = Repeat(P(0x1D1E1F), 7);
  t = Repeat(P(0x212223), 6); l2.insert(l2.end(), t.begin(), t.end());
  EXPECT_EQ(0, memcmp(img.data() + 22 * 3, l2.data(), 13 * 3));
  t = Repeat(P(0x000000), 9);  // 27-byte zero buffer (kZeroBg is only 3 bytes wide)
  EXPECT_EQ(0, memcmp(img.data() + (22 + 13) * 3, t.data(), 9 * 3));  // zero tail after EOI
}

// §2.4.3.2.1 Table 2-116 rows, enhanced RLE, each row as a standalone line image.
TEST(SpecTable2116, RepeatSmallCounts) {
  auto img = Decode1(Bytes({0x03, 0x04, 0x05, 0x06}), 3, 1, CompressionMode::EnhancedRle);
  EXPECT_EQ(Repeat(P(0x040506), 3), img);
  img = Decode1(Bytes({0x05, 0x77, 0x77, 0x77}), 5, 1, CompressionMode::EnhancedRle);
  EXPECT_EQ(Repeat(P(0x777777), 5), img);
}

TEST(SpecTable2116, LiteralRun) {
  auto img = Decode1(Bytes({0x00, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C}),
                     3, 1, CompressionMode::EnhancedRle);
  std::vector<std::uint8_t> want = {0x04,0x05,0x06, 0x07,0x08,0x09, 0x0A,0x0B,0x0C};
  EXPECT_EQ(want, img);
}

TEST(SpecTable2116, TwoByteRepeatCount) {
  // "82 01" = (0x82&0x7F)|(0x01<<7) = 130 per the normative count rule
  // (byte0 = (n&0x7F)|0x80, byte1 = n>>7; doc example 0x1234 -> 0xB4 0x24).
  // The "(513 times)" annotation in Table 2-116 contradicts the encoding formula;
  // the formula is authoritative (see docs/spec note).
  auto img = Decode1(Bytes({0x82, 0x01, 0x78, 0x9A, 0xBC}), 130, 1, CompressionMode::EnhancedRle);
  EXPECT_EQ(Repeat(P(0x789ABC), 130), img);
}

TEST(SpecTable2116, SinglePixelRepeatForm) {
  auto img = Decode1(Bytes({0x01, 0x01, 0x02, 0x03}), 1, 1, CompressionMode::EnhancedRle);
  EXPECT_EQ(Repeat(P(0x010203), 1), img);
}

TEST(SpecTable2116, CopyFromPreviousLine) {
  // height-2 image: line1 = 9 literal px; line2 = "00 01 09" copies 9 px from previous line.
  std::vector<std::uint8_t> s;
  s.push_back(0x00); s.push_back(0x09);
  for (int i = 0; i < 9; ++i) { s.push_back(0xA0 + i); s.push_back(0xB0 + i); s.push_back(0xC0 + i); }
  s.push_back(0x00); s.push_back(0x01); s.push_back(0x09);  // copy 9
  s.push_back(0x00); s.push_back(0x01); s.push_back(0x00);  // EOI
  auto img = Decode1(s, 9, 2, CompressionMode::EnhancedRle);
  EXPECT_EQ(0, memcmp(img.data(), img.data() + 9 * 3, 9 * 3));
  EXPECT_EQ(0xA0, img[9 * 3]);
}

TEST(SpecTable2116, EndOfImageTerminates) {
  auto img = Decode1(Bytes({0x02, 0x11, 0x22, 0x33, 0x00, 0x01, 0x00}), 2, 1,
                     CompressionMode::EnhancedRle);
  EXPECT_EQ(Repeat(P(0x112233), 2), img);
}

// Encoder-side goldens.
TEST(EncodeGolden, Table2116RepeatRow) {
  auto img = Repeat(P(0x789ABC), 130);
  std::vector<std::uint8_t> s;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 130, 1, 3, CompressionMode::EnhancedRle, s));
  auto want = Bytes({0x82, 0x01, 0x78, 0x9A, 0xBC, 0x00, 0x01, 0x00});
  EXPECT_EQ(want, s);
}

TEST(EncodeGolden, TwoByteCountFromSpecExample) {
  // n = 0x1234 must encode as 0xB4 0x24 (count rule example in §2.4.3.2).
  auto img = Repeat(P(0x0A0B0C), 0x1234);
  std::vector<std::uint8_t> s;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 0x1234, 1, 3, CompressionMode::EnhancedRle, s));
  ASSERT_GE(s.size(), 2u);
  EXPECT_EQ(0xB4, s[0]);
  EXPECT_EQ(0x24, s[1]);
}

TEST(EncodeGolden, CopyFromPreviousLineTwoLines) {
  auto row = Repeat(P(0x040506), 10);
  std::vector<std::uint8_t> img = row;  // line2 == line1
  img.insert(img.end(), row.begin(), row.end());
  std::vector<std::uint8_t> s;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 10, 2, 3, CompressionMode::EnhancedRle, s));
  // 0A pixel | EOL | 00 01 0A copy | EOI
  auto want = Bytes({0x0A, 0x04, 0x05, 0x06, 0x00, 0x00, 0x00, 0x01, 0x0A, 0x00, 0x01, 0x00});
  EXPECT_EQ(want, s);
}

TEST(EncodeGolden, BasicRoundtripFullWidth) {
  // Basic: repeat(3) + 3 singletons (01-forms / literal), full width — round-trip exact.
  std::vector<std::uint8_t> img = Repeat(P(0x112233), 3);
  img.insert(img.end(), {0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C});
  std::vector<std::uint8_t> s;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 6, 1, 3, CompressionMode::BasicRle, s));
  auto out = Decode1(s, 6, 1, CompressionMode::BasicRle);
  EXPECT_EQ(img, out);
}

TEST(Header, PackUnpackRoundtrip) {
  ImageHeader h;
  h.width = 912; h.height = 114; h.dataBytes = 12345; h.mode = CompressionMode::EnhancedRle;
  h.backgroundColor = 0x00112233;
  std::uint8_t wire[ImageHeader::kWireSize];
  ASSERT_EQ(static_cast<int>(ImageHeader::kWireSize), PackHeader(h, wire));
  EXPECT_EQ(0x53, wire[0]); EXPECT_EQ(0x70, wire[1]); EXPECT_EQ(0x6C, wire[2]); EXPECT_EQ(0x64, wire[3]);
  ImageHeader h2;
  ASSERT_EQ(static_cast<int>(ImageHeader::kWireSize), UnpackHeader(wire, h2));
  EXPECT_EQ(h.width, h2.width); EXPECT_EQ(h.height, h2.height);
  EXPECT_EQ(h.dataBytes, h2.dataBytes); EXPECT_EQ(h.mode, h2.mode);
  EXPECT_EQ(h.backgroundColor, h2.backgroundColor);
}

}  // namespace
