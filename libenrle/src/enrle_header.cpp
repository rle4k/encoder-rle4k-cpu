// 48-byte pattern image header — DLPU018J §2.4.2 Table 2-112.
#include "enrle/enrle.h"

#include <cstring>

namespace enrle {
namespace {

void PutLe16(std::uint8_t* p, std::uint16_t v) {
  p[0] = static_cast<std::uint8_t>(v & 0xFF);
  p[1] = static_cast<std::uint8_t>(v >> 8);
}

void PutLe32(std::uint8_t* p, std::uint32_t v) {
  p[0] = static_cast<std::uint8_t>(v & 0xFF);
  p[1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
  p[2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
  p[3] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
}

std::uint16_t GetLe16(const std::uint8_t* p) {
  return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t GetLe32(const std::uint8_t* p) {
  return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

}  // namespace

int PackHeader(const ImageHeader& hdr, std::uint8_t* out) {
  if (out == nullptr) return 0;
  std::memset(out, 0, ImageHeader::kWireSize);
  PutLe32(out + 0, ImageHeader::kSignature);       // "Spld"
  PutLe16(out + 4, hdr.width);
  PutLe16(out + 6, hdr.height);
  PutLe32(out + 8, hdr.dataBytes);
  std::memset(out + 12, 0xFF, 8);                   // Reserved 8×0xFF
  PutLe32(out + 20, hdr.backgroundColor);           // Background color (BB GG RR 00)
  out[24] = 0x00;                                   // Reserved
  out[25] = static_cast<std::uint8_t>(hdr.mode);    // Compression (1 byte, table row spans)
  out[26] = 0x01;                                   // Reserved 0x01
  PutLe32(out + 27, 0);                             // part of 21-byte reserved region
  std::memset(out + 31, 0x00, 17);                  // Reserved to 48 total
  return ImageHeader::kWireSize;
}

int UnpackHeader(const std::uint8_t* in, ImageHeader& out) {
  if (in == nullptr) return 0;
  if (GetLe32(in + 0) != ImageHeader::kSignature) return 0;
  out.width = GetLe16(in + 4);
  out.height = GetLe16(in + 6);
  out.dataBytes = GetLe32(in + 8);
  out.backgroundColor = GetLe32(in + 20);
  const std::uint8_t mode = in[25];
  if (mode > 2) return 0;
  out.mode = static_cast<CompressionMode>(mode);
  return ImageHeader::kWireSize;
}

}  // namespace enrle
