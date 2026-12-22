// Fast-path boundary locks (pb==1 table-driven encoder + bulk decoder).
// The pb==1 encode path answers rep/cp from per-row boundary tables; these cases pin
// the count-field boundaries (127/128, 254/255/256, kMaxRunLength) and the gather-cut
// rule (c>=2 in Basic, c==1 absorbed) at byte level so any table off-by-one is loud.
#include "test_helpers.hpp"

#include <string>

namespace {

using namespace enrle_test;

std::vector<std::uint8_t> Solid1(int n, std::uint8_t v) {
  return std::vector<std::uint8_t>(static_cast<std::size_t>(n), v);
}

void ExpectStream1(const std::vector<std::uint8_t>& img, int w, int h, CompressionMode mode,
                   const std::vector<std::uint8_t>& want) {
  std::vector<std::uint8_t> s;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), w, h, 1, mode, s));
  ExpectBuffersEqual(s, want, "mode=" + std::to_string(static_cast<int>(mode)));
  ExpectBuffersEqual(DecodeExpectOk(s, w, h, 1, mode), img, "round-trip");
}

TEST(FastPathBoundary, SinglePixelBothModes) {
  ExpectStream1(Solid1(1, 0xAB), 1, 1, CompressionMode::BasicRle,
                Bytes({0x01, 0xAB, 0x00, 0x01}));
  ExpectStream1(Solid1(1, 0xAB), 1, 1, CompressionMode::EnhancedRle,
                Bytes({0x01, 0xAB, 0x00, 0x01, 0x00}));
}

TEST(FastPathBoundary, MaxRunEnhanced16383) {
  // count(16383) = FF 7F (2-byte form), + pixel, + Enhanced EOI.
  ExpectStream1(Solid1(16383, 0xF0), 16383, 1, CompressionMode::EnhancedRle,
                Bytes({0xFF, 0x7F, 0xF0, 0x00, 0x01, 0x00}));
}

TEST(FastPathBoundary, RunPastMaxEnhancedSplits) {
  // 16384 = repeat(16383) + tail singleton repeat(1).
  ExpectStream1(Solid1(16384, 0x0A), 16384, 1, CompressionMode::EnhancedRle,
                Bytes({0xFF, 0x7F, 0x0A, 0x01, 0x0A, 0x00, 0x01, 0x00}));
}

TEST(FastPathBoundary, BasicSolidCapsAt255) {
  ExpectStream1(Solid1(255, 0x5A), 255, 1, CompressionMode::BasicRle,
                Bytes({0xFF, 0x5A, 0x00, 0x01}));
  ExpectStream1(Solid1(256, 0x5A), 256, 1, CompressionMode::BasicRle,
                Bytes({0xFF, 0x5A, 0x01, 0x5A, 0x00, 0x01}));
}

TEST(FastPathBoundary, LongCopyRowSplitsAt255) {
  // row0 = 0x77 x4096; row1 identical except the last pixel (0x78).
  std::vector<std::uint8_t> img = Solid1(4096, 0x77);
  std::vector<std::uint8_t> row1 = Solid1(4096, 0x77);
  row1[4095] = 0x78;
  img.insert(img.end(), row1.begin(), row1.end());

  std::vector<std::uint8_t> want = Bytes({0x80, 0x20, 0x77, 0x00, 0x00});  // repeat(4096)+EOL
  for (int i = 0; i < 16; ++i) want.insert(want.end(), {0x00, 0x01, 0xFF});  // 16 x copy(255)
  want.insert(want.end(), {0x00, 0x01, 0x0F});  // copy(15)
  want.insert(want.end(), {0x01, 0x78});        // tail singleton
  want.insert(want.end(), {0x00, 0x01, 0x00});  // Enhanced EOI
  ExpectStream1(img, 4096, 2, CompressionMode::EnhancedRle, want);
}

TEST(FastPathBoundary, BasicGatherIgnoresVerticalMatches) {
  // Round-2 ruling (byte-identity gate retired): Basic RLE has no copy command, so a
  // vertical match run (c>=2) is NOT a literal stop — cutting there fragmented rows
  // into 1-px `01 xx` commands on DIF01-like content (20% of all commands). The one
  // literal now spans the whole alternating row; decode round-trip is the contract.
  // row0 alternates 1,2; row1 alternates 3,4 except columns 5..6 deliberately match row0.
  std::vector<std::uint8_t> r0(16), r1(16);
  for (int i = 0; i < 16; ++i) {
    r0[i] = (i & 1) ? 0x02 : 0x01;
    r1[i] = (i & 1) ? 0x04 : 0x03;
  }
  r1[5] = r0[5];  // 0x02
  r1[6] = r0[6];  // 0x01
  std::vector<std::uint8_t> img = r0;
  img.insert(img.end(), r1.begin(), r1.end());

  std::vector<std::uint8_t> want;  // row0: one literal of 16 (no runs, no prev)
  want.push_back(0x00);
  want.push_back(0x10);
  for (int i = 0; i < 16; ++i) want.push_back(r0[i]);
  want.insert(want.end(), {0x00, 0x00});  // EOL
  want.push_back(0x00);                   // row1: ONE literal of 16 (c-matches absorbed)
  want.push_back(0x10);
  for (int i = 0; i < 16; ++i) want.push_back(r1[i]);
  want.insert(want.end(), {0x00, 0x01});  // Basic EOF
  ExpectStream1(img, 16, 2, CompressionMode::BasicRle, want);
}

TEST(FastPathDecoder, EolPaddingBackgroundAndZeroTail) {
  // Stream: repeat(2,0x44) | EOL | repeat(1,0x55) | EOF; bg=EE pads row0 tail only.
  auto stream = Bytes({0x02, 0x44, 0x00, 0x00, 0x01, 0x55, 0x00, 0x01});
  const std::uint8_t bg[1] = {0xEE};
  auto out = DecodeExpectOk(stream, 4, 2, 1, CompressionMode::BasicRle, bg);
  ExpectBuffersEqual(out, Bytes({0x44, 0x44, 0xEE, 0xEE, 0x55, 0x00, 0x00, 0x00}), "padded");
}

TEST(FastPathDecoder, CopyRowMatchesSourceRow) {
  // Enhanced: row1 = copy(4) from row0; byte-identical rows.
  auto stream = Bytes({0x00, 0x04, 0xA1, 0xA2, 0xA3, 0xA4, 0x00, 0x00, 0x00, 0x01, 0x04,
                       0x00, 0x01, 0x00});
  auto out = DecodeExpectOk(stream, 4, 2, 1, CompressionMode::EnhancedRle);
  ExpectBuffersEqual(out, Bytes({0xA1, 0xA2, 0xA3, 0xA4, 0xA1, 0xA2, 0xA3, 0xA4}), "copyrow");
}

}  // namespace
