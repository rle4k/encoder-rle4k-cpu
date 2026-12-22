#pragma once
// Shared fixtures for the libenrle unit tests.
// All generators are deterministic; buffer asserts print hex previews on failure.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "enrle/enrle.h"

namespace enrle_test {

using enrle::CompressionMode;
using enrle::Decode;
using enrle::Encode;
using enrle::StatusCode;
using enrle::StatusText;

// 3-byte opaque pixel in the spec's display order: P(0x040506) -> {04,05,06}.
inline std::vector<std::uint8_t> P(std::uint32_t rgb) {
  return {static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8),
          static_cast<std::uint8_t>(rgb)};
}

inline std::vector<std::uint8_t> Repeat(const std::vector<std::uint8_t>& px, int n) {
  std::vector<std::uint8_t> v;
  for (int i = 0; i < n; ++i) v.insert(v.end(), px.begin(), px.end());
  return v;
}

inline std::vector<std::uint8_t> Append(std::vector<std::uint8_t> base,
                                        const std::vector<std::uint8_t>& more) {
  base.insert(base.end(), more.begin(), more.end());
  return base;
}

inline std::vector<std::uint8_t> Bytes(std::initializer_list<int> hex) {
  return std::vector<std::uint8_t>(hex.begin(), hex.end());
}

// Deterministic pseudo-random generator (xorshift32) — no <random> seeding drift.
struct XorShift {
  std::uint32_t s = 0x9E3779B9;
  std::uint32_t Next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
};

// Synthetic bitmap patterns: 0=solid, 1=noise, 2=low-entropy stripes,
// 3=blocky line-correlated (column value constant within 4-row bands -> copy runs).
inline std::vector<std::uint8_t> MakeBitmap(int width, int height, int pb, int kind,
                                            XorShift& rng) {
  std::vector<std::uint8_t> img(static_cast<std::size_t>(width) * height * pb, 0);
  for (std::size_t i = 0; i < img.size(); ++i) {
    switch (kind) {
      case 0:
        img[i] = 0;
        break;
      case 1:
        img[i] = static_cast<std::uint8_t>(rng.Next());
        break;
      case 2:
        img[i] = static_cast<std::uint8_t>(i / pb % 7);
        break;
      default: {
        const int pxIdx = static_cast<int>(i / pb);
        const int col = pxIdx % width;
        const int row = pxIdx / width;
        img[i] = static_cast<std::uint8_t>(col / 5 + row / 4);
        break;
      }
    }
  }
  return img;
}

inline std::string HexPreview(const std::uint8_t* data, std::size_t length,
                              std::size_t maxBytes = 64) {
  std::string out;
  const std::size_t n = length < maxBytes ? length : maxBytes;
  char buf[8];
  for (std::size_t i = 0; i < n; ++i) {
    std::snprintf(buf, sizeof buf, i ? " %02X" : "%02X", data[i]);
    out += buf;
  }
  if (length > maxBytes) out += " ...";
  return out;
}
inline std::string HexPreview(const std::vector<std::uint8_t>& v, std::size_t maxBytes = 64) {
  return HexPreview(v.data(), v.size(), maxBytes);
}

inline void ExpectBuffersEqual(const std::vector<std::uint8_t>& actual,
                               const std::vector<std::uint8_t>& expected,
                               const std::string& context = "") {
  ASSERT_EQ(expected.size(), actual.size())
      << context << " actual=" << HexPreview(actual) << " expected=" << HexPreview(expected);
  if (expected.empty()) return;
  EXPECT_EQ(0, std::memcmp(actual.data(), expected.data(), expected.size()))
      << context << " actual=" << HexPreview(actual) << " expected=" << HexPreview(expected);
}

// Decode asserting Ok; EXPECT (not ASSERT) keeps this usable from non-void helpers.
inline std::vector<std::uint8_t> DecodeExpectOk(const std::vector<std::uint8_t>& stream, int width,
                                                int height, int pb, CompressionMode mode,
                                                const std::uint8_t* bg = nullptr) {
  std::vector<std::uint8_t> out;
  const StatusCode st = Decode(stream.data(), stream.size(), width, height, pb, mode, bg, out);
  EXPECT_EQ(st, StatusCode::Ok) << StatusText(st);
  return out;
}

}  // namespace enrle_test
