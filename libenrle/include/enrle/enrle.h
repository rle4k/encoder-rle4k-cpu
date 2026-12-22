// libenrle: EnRLE (DLPC900 Enhanced RLE) / BaRLE (Basic RLE) bitmap codec.
// Spec: TI DLPU018J (DLPC900 Programmer's Guide) sec. 2.4.3; see docs/method.md in this repo.
#ifndef ENRLE_ENRLE_H_
#define ENRLE_ENRLE_H_

#include <cstddef>
#include <cstdint>
#include <vector>

namespace enrle {

// Compression field of the DLPC900 48-byte image header (sec. 2.4.2, Table 2-112).
enum class CompressionMode : std::uint8_t {
  Uncompressed = 0,
  BasicRle = 1,     // sec. 2.4.3.1, Table 2-113
  EnhancedRle = 2,  // sec. 2.4.3.2, Table 2-115
};

enum class StatusCode : std::int32_t {
  Ok = 0,
  InvalidArgument = 1,     // bad dimensions / pixel size
  TruncatedStream = 2,     // stream ended mid-command
  MalformedControl = 3,    // illegal control byte combination
  LineOverflow = 4,        // command exceeds remaining line width
  CopyOnFirstLine = 5,     // copy-from-previous-line before any line exists
  TrailingData = 6,        // bytes remain after End-of-Image
  BufferTooSmall = 7,      // raw-output API: destination capacity below what the stream needs
};

// Max repeatable/copyable run: 2-byte count field (0x7F | (0x7F << 7)).
constexpr int kMaxRunLength = 0x3FFF;  // 16383

// 48-byte pattern image header (sec. 2.4.2, Table 2-112), little-endian on wire.
struct ImageHeader {
  std::uint16_t width = 0;
  std::uint16_t height = 0;
  std::uint32_t dataBytes = 0;      // encoded payload byte count
  CompressionMode mode = CompressionMode::Uncompressed;
  std::uint32_t backgroundColor = 0;  // packed as BB GG RR 00 (wire order BB,GG,RR,00)

  static constexpr std::size_t kWireSize = 48;
  static constexpr std::uint32_t kSignature = 0x646C7053;  // "Spld" LE
};

// Serialize/parse the 48-byte header. Return kWireSize on success.
int PackHeader(const ImageHeader& hdr, std::uint8_t* out /*48 bytes*/);
int UnpackHeader(const std::uint8_t* in /*48 bytes*/, ImageHeader& out);

// Encode a packed row-major bitmap (width*height*pixelBytes bytes).
// mode: BasicRle / EnhancedRle. Commands are terminated with End-of-Image;
// End-of-Line commands are emitted per line (optional in Enhanced per sec. 2.4.3.2.1 note 1,
// but encoder emits them for byte-exact golden comparison).
// pixelBytes: 1..4 (24-bit DLP images use 3, stored BGR/BMP-order agnostic -- opaque to codec).
StatusCode Encode(const std::uint8_t* pixels, int width, int height, int pixelBytes,
                  CompressionMode mode, std::vector<std::uint8_t>& out);

// Raw-buffer variants (round-2): single-pass, no intermediate vector/copies — the
// hot path for harness plugins (zstd-style direct-write into the caller's buffer).
// EncodeToBuffer: returns BufferTooSmall (writing nothing usable) if cap is below the
// stream length; cap >= width*height*2 + height*4 + 64 is always sufficient.
StatusCode EncodeToBuffer(const std::uint8_t* pixels, int width, int height, int pixelBytes,
                          CompressionMode mode, std::uint8_t* dst, std::size_t cap,
                          std::size_t& outSize);

// Decode a command stream into a width*height*pixelBytes bitmap.
// background: RGB triple (pixelBytes wide, LSB-first) used to fill lines after End-of-Line
// (sec. 2.4.3.1.1 End-of-Line Padding; zero-padded if shorter).
// mode Uncompressed: stream must contain exactly width*height*pixelBytes bytes.
StatusCode Decode(const std::uint8_t* stream, std::size_t streamSize, int width, int height,
                  int pixelBytes, CompressionMode mode, const std::uint8_t* background,
                  std::vector<std::uint8_t>& out);

// DecodeToBuffer: fills exactly width*height*pixelBytes bytes at dst. Output is
// byte-identical to the vector Decode: painted bytes, EOL background padding and the
// zero fill of everything not painted (incl. after End-of-Image or a truncated
// stream) are all materialized before any status is returned.
StatusCode DecodeToBuffer(const std::uint8_t* stream, std::size_t streamSize, int width, int height,
                          int pixelBytes, CompressionMode mode, const std::uint8_t* background,
                          std::uint8_t* dst);

// Convenience: human-readable status.
const char* StatusText(StatusCode code);

}  // namespace enrle

#endif  // ENRLE_ENRLE_H_
