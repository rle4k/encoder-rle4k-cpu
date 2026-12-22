// Round-trip and negative tests: encode→decode identity across modes/pixel sizes/patterns.
#include "test_helpers.hpp"

using namespace enrle;

namespace {

using enrle_test::DecodeExpectOk;
using enrle_test::ExpectBuffersEqual;
using enrle_test::MakeBitmap;
using enrle_test::XorShift;

void RoundTrip(int width, int height, int pb, int kind, CompressionMode mode) {
  XorShift rng;
  auto img = MakeBitmap(width, height, pb, kind, rng);
  std::vector<std::uint8_t> stream;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), width, height, pb, mode, stream));
  const std::uint8_t bg[4] = {0x10, 0x20, 0x30, 0x00};
  ExpectBuffersEqual(enrle_test::DecodeExpectOk(stream, width, height, pb, mode, bg), img,
                     "w=" + std::to_string(width) + " h=" + std::to_string(height) +
                         " pb=" + std::to_string(pb) + " kind=" + std::to_string(kind) +
                         " mode=" + std::to_string(static_cast<int>(mode)));
}

TEST(RoundTrip, SmallSizesBothModes) {
  for (int pb : {1, 3}) {
    for (auto mode : {CompressionMode::BasicRle, CompressionMode::EnhancedRle}) {
      for (int w : {1, 2, 3, 7, 16, 33, 127, 128, 129}) {
        for (int h : {1, 2, 5}) {
          for (int kind = 0; kind < 4; ++kind) RoundTrip(w, h, pb, kind, mode);
        }
      }
    }
  }
}

TEST(RoundTrip, LargeRunsSplitAtCountCaps) {
  // 20000 > kMaxRunLength: Enhanced splits at 16383; Basic at 255.
  for (auto mode : {CompressionMode::BasicRle, CompressionMode::EnhancedRle}) {
    RoundTrip(20000, 1, 3, 0, mode);
    RoundTrip(20000, 2, 1, 0, mode);  // second line = pure copy of first (Enhanced)
  }
}

TEST(RoundTrip, UncompressedPassthrough) {
  XorShift rng;
  auto img = MakeBitmap(17, 3, 3, 1, rng);
  std::vector<std::uint8_t> stream;
  ASSERT_EQ(StatusCode::Ok,
            Encode(img.data(), 17, 3, 3, CompressionMode::Uncompressed, stream));
  EXPECT_EQ(img, stream);
  std::vector<std::uint8_t> out;
  ASSERT_EQ(StatusCode::Ok,
            Decode(stream.data(), stream.size(), 17, 3, 3, CompressionMode::Uncompressed,
                   nullptr, out));
  EXPECT_EQ(img, out);
}

TEST(Negative, InvalidArguments) {
  std::vector<std::uint8_t> s;
  std::uint8_t px[8] = {0};
  EXPECT_EQ(StatusCode::InvalidArgument, Encode(nullptr, 4, 1, 3, CompressionMode::BasicRle, s));
  EXPECT_EQ(StatusCode::InvalidArgument, Encode(px, 0, 1, 3, CompressionMode::BasicRle, s));
  EXPECT_EQ(StatusCode::InvalidArgument, Encode(px, 4, 1, 0, CompressionMode::BasicRle, s));
  EXPECT_EQ(StatusCode::InvalidArgument, Encode(px, 4, 1, 5, CompressionMode::BasicRle, s));
  std::vector<std::uint8_t> out;
  EXPECT_EQ(StatusCode::InvalidArgument,
            Decode(s.data(), 0, 0, 1, 3, CompressionMode::BasicRle, nullptr, out));
}

TEST(Negative, TruncatedStream) {
  // "05 777777" truncated mid-pixel.
  std::uint8_t s[] = {0x05, 0x77, 0x77};
  std::vector<std::uint8_t> out;
  EXPECT_EQ(StatusCode::TruncatedStream,
            Decode(s, sizeof s, 5, 1, 3, CompressionMode::EnhancedRle, nullptr, out));
}

TEST(Negative, CopyOnFirstLine) {
  std::uint8_t s[] = {0x00, 0x01, 0x04};  // copy 4 px, but height-1 image: no previous line
  std::vector<std::uint8_t> out;
  EXPECT_EQ(StatusCode::CopyOnFirstLine,
            Decode(s, sizeof s, 4, 1, 3, CompressionMode::EnhancedRle, nullptr, out));
}

TEST(Negative, LineOverflow) {
  std::uint8_t s[] = {0x03, 0xAA, 0xBB, 0xCC};  // 3 px into a width-2 image
  std::vector<std::uint8_t> out;
  EXPECT_EQ(StatusCode::LineOverflow,
            Decode(s, sizeof s, 2, 1, 3, CompressionMode::EnhancedRle, nullptr, out));
}

TEST(Negative, TrailingDataAfterEoi) {
  std::uint8_t s[] = {0x01, 0xAA, 0xBB, 0xCC, 0x00, 0x01, 0x00, 0xFF};  // stray 0xFF
  std::vector<std::uint8_t> out;
  EXPECT_EQ(StatusCode::TrailingData,
            Decode(s, sizeof s, 1, 1, 3, CompressionMode::EnhancedRle, nullptr, out));
}

TEST(Negative, MissingEoi) {
  std::uint8_t s[] = {0x01, 0xAA, 0xBB, 0xCC, 0x00, 0x00};  // pixel + EOL; no EOI, image taller
  std::vector<std::uint8_t> out;
  EXPECT_EQ(StatusCode::TruncatedStream,
            Decode(s, sizeof s, 1, 3, 3, CompressionMode::EnhancedRle, nullptr, out));
}

TEST(Compression, EnhancesBeatsBasicOnVerticalRuns) {
  XorShift rng;
  auto img = MakeBitmap(64, 64, 3, 3, rng);  // line-correlated blocks
  std::vector<std::uint8_t> basic, enhanced, raw;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 64, 64, 3, CompressionMode::BasicRle, basic));
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 64, 64, 3, CompressionMode::EnhancedRle, enhanced));
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 64, 64, 3, CompressionMode::Uncompressed, raw));
  EXPECT_LT(enhanced.size(), basic.size()) << "basic=" << basic.size()
                                           << " enhanced=" << enhanced.size();
  EXPECT_LT(basic.size(), raw.size());
}

}  // namespace
