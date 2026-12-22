// Compatibility / golden-stream fixtures. Encoder output bytes are locked so
// greedy-strategy changes surface as explicit golden diffs instead of silent
// bitstream drift. All vectors are derivable by hand from the DLPU018J
// control-byte + count rules (see docs/method.md).
#include "test_helpers.hpp"

#include <string>

namespace {

using namespace enrle_test;  // brings P/Repeat/Bytes/MakeBitmap/Encode/Decode/StatusCode...

void ExpectStream(const std::vector<std::uint8_t>& img, int w, int h, int pb,
                  CompressionMode mode, const std::vector<std::uint8_t>& want) {
  std::vector<std::uint8_t> s;
  ASSERT_EQ(StatusCode::Ok, Encode(img.data(), w, h, pb, mode, s));
  ExpectBuffersEqual(s, want, "mode=" + std::to_string(static_cast<int>(mode)));
  // Self-consistency: locked stream must decode back to the source image.
  ExpectBuffersEqual(DecodeExpectOk(s, w, h, pb, mode), img, "round-trip");
}

TEST(CompatGolden, SolidSingleLineBasic) {
  // repeat(4) + basic EOF:  04 112233 | 00 01
  ExpectStream(Repeat(P(0x112233), 4), 4, 1, 3, CompressionMode::BasicRle,
               Bytes({0x04, 0x11, 0x22, 0x33, 0x00, 0x01}));
}

TEST(CompatGolden, SolidSingleLineEnhanced) {
  // Same line, enhanced EOI carries CB3=0: ... | 00 01 00
  ExpectStream(Repeat(P(0x112233), 4), 4, 1, 3, CompressionMode::EnhancedRle,
               Bytes({0x04, 0x11, 0x22, 0x33, 0x00, 0x01, 0x00}));
}

TEST(CompatGolden, TwoIdenticalLinesBasicUsesRepeats) {
  // Basic has no copy command: line | EOL | line | EOF, single px via 01-form.
  ExpectStream(Repeat(P(0x112233), 2), 1, 2, 3, CompressionMode::BasicRle,
               Bytes({0x01, 0x11, 0x22, 0x33, 0x00, 0x00, 0x01, 0x11, 0x22, 0x33, 0x00, 0x01}));
}

TEST(CompatGolden, TwoIdenticalLinesEnhancedUsesCopy) {
  // Enhanced: line2 collapses to Copy(1): 01 px | EOL | 00 01 01 | EOI.
  ExpectStream(Repeat(P(0x112233), 2), 1, 2, 3, CompressionMode::EnhancedRle,
               Bytes({0x01, 0x11, 0x22, 0x33, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x01, 0x00}));
}

TEST(CompatGolden, IncompressibleTripleLiteralEnhanced) {
  // Three distinct pixels -> one literal run (00 03 + 9 bytes), never 01-forms.
  const std::vector<std::uint8_t> img = Append(Append(P(0x010203), P(0x040506)), P(0x070809));
  ExpectStream(img, 3, 1, 3, CompressionMode::EnhancedRle,
               Bytes({0x00, 0x03, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
                      0x00, 0x01, 0x00}));
}

TEST(CompatGolden, CountBoundary127IsSingleByte) {
  ExpectStream(Repeat(P(0xA1B2C3), 127), 127, 1, 3, CompressionMode::EnhancedRle,
               Append(Bytes({0x7F}), Append(P(0xA1B2C3), Bytes({0x00, 0x01, 0x00}))));
}

TEST(CompatGolden, CountBoundary128IsTwoBytes) {
  // n=128 -> (128&0x7F)|0x80 = 0x80, 128>>7 = 0x01
  ExpectStream(Repeat(P(0xA1B2C3), 128), 128, 1, 3, CompressionMode::EnhancedRle,
               Append(Bytes({0x80, 0x01}), Append(P(0xA1B2C3), Bytes({0x00, 0x01, 0x00}))));
}

TEST(CompatGolden, CountMax16383) {
  // n=16383 -> FF 7F (two-byte upper limit)
  ExpectStream(Repeat(P(0xA1B2C3), 16383), 16383, 1, 3, CompressionMode::EnhancedRle,
               Append(Bytes({0xFF, 0x7F}), Append(P(0xA1B2C3), Bytes({0x00, 0x01, 0x00}))));
}

TEST(CompatGolden, CopyRunSplitsAt255) {
  // width 300 identical lines: count 300 -> AC 02; copy 300 -> FF then 2D.
  ExpectStream(Repeat(P(0x112233), 600), 300, 2, 3, CompressionMode::EnhancedRle,
               Bytes({0xAC, 0x02, 0x11, 0x22, 0x33, 0x00, 0x00, 0x00, 0x01, 0xFF,
                      0x00, 0x01, 0x2D, 0x00, 0x01, 0x00}));
}

TEST(CompatGolden, BasicCapsRepeatAt255) {
  // Basic mode: 300-run splits into repeat(255) + repeat(45), no 2-byte counts.
  ExpectStream(Repeat(P(0x112233), 300), 300, 1, 3, CompressionMode::BasicRle,
               Bytes({0xFF, 0x11, 0x22, 0x33, 0x2D, 0x11, 0x22, 0x33, 0x00, 0x01}));
}

TEST(CompatDeterminism, EncoderIsByteStableAcrossRuns) {
  XorShift rng;
  for (int kind = 0; kind < 4; ++kind) {
    for (auto mode : {CompressionMode::BasicRle, CompressionMode::EnhancedRle}) {
      const auto img = MakeBitmap(48, 12, 3, kind, rng);
      std::vector<std::uint8_t> a, b;
      ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 48, 12, 3, mode, a));
      ASSERT_EQ(StatusCode::Ok, Encode(img.data(), 48, 12, 3, mode, b));
      ExpectBuffersEqual(a, b, "kind=" + std::to_string(kind));
    }
  }
}

}  // namespace
