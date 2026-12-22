// ENRLE decoder — spec DLPU018J §2.4.3.1/§2.4.3.2.
// Line bookkeeping: width is external (from image header). End-of-Line fills the rest of the
// current line with the background color ("End-of-Line Padding", §2.4.3.1.1); a full line
// implicitly advances (EOL is optional in Enhanced, §2.4.3.2.1 note 1).
//
// Speed path (byte-identical by construction): command checks, error codes and every pixel
// byte written are unchanged; per-pixel loops became bulk ops. A command never spans a line
// (n > LineRemain → LineOverflow before writing), so its n*pb pixels are contiguous in the
// output: PutPixels = one memcpy from the stream, PutCopy = one memcpy from the previous row
// at the same column, PutRepeat / End-of-Line padding = pattern fill (memset for pb==1).
// The truncation error path of PutPixels keeps the legacy observable effect: min(need,
// bytes-left) bytes are written from the pixel start before TruncatedStream is returned.
#include "enrle/enrle.h"

#include <cstring>

namespace enrle {
namespace {

class Reader {
 public:
  Reader(const std::uint8_t* p, std::size_t n) : p_(p), n_(n) {}
  bool Eof() const { return i_ >= n_; }
  bool Get(std::uint8_t& b) {
    if (i_ >= n_) return false;
    b = p_[i_++];
    return true;
  }
  const std::uint8_t* Pos() const { return p_ + i_; }
  std::size_t Remaining() const { return n_ - i_; }
  void Skip(std::size_t n) { i_ += n; }

 private:
  const std::uint8_t* p_;
  std::size_t n_;
  std::size_t i_ = 0;
};

std::uint64_t Load64(const std::uint8_t* p) { std::uint64_t v; std::memcpy(&v, p, 8); return v; }
void Store64(std::uint8_t* p, std::uint64_t v) { std::memcpy(p, &v, 8); }

// Exact-size small ops (round-2): the fragmented-literal path (DIF01) pays mostly
// <=64-byte commands; a CRT memcpy/memset CALL costs more than the copy itself.
// Ladder never writes outside [0, n).
inline void CopyInline(std::uint8_t* d, const std::uint8_t* s, std::size_t n) {
  std::size_t i = 0;
  for (; i + 8 <= n; i += 8) Store64(d + i, Load64(s + i));
  if (i + 4 <= n) { std::uint32_t v; std::memcpy(&v, s + i, 4); std::memcpy(d + i, &v, 4); i += 4; }
  if (i < n) { d[i] = s[i]; if (++i < n) { d[i] = s[i]; if (++i < n) d[i] = s[i]; } }
}

inline void SplatInline(std::uint8_t* d, std::uint8_t v, std::size_t n) {
  const std::uint64_t b = static_cast<std::uint64_t>(v) * 0x0101010101010101ull;
  std::size_t i = 0;
  for (; i + 8 <= n; i += 8) Store64(d + i, b);
  if (i < n) {
    const std::uint32_t w = static_cast<std::uint32_t>(v) * 0x01010101u;
    if (i + 4 <= n) { std::memcpy(d + i, &w, 4); i += 4; }
    if (i < n) { d[i] = v; if (++i < n) { d[i] = v; if (++i < n) d[i] = v; } }
  }
}

// Paint n pixels of pattern pat[0..pb) over contiguous dst (dst holds n*pb bytes).
inline void FillPixels(std::uint8_t* dst, const std::uint8_t* pat, int pb, int n) {
  std::size_t bytes = static_cast<std::size_t>(n) * pb;
  if (pb == 1) {
    if (bytes <= 64) { SplatInline(dst, pat[0], bytes); return; }
    std::memset(dst, pat[0], bytes);
    return;
  }
  std::uint8_t blk[24];  // LCM(pb,24)=24 covers pb 2..4 exactly
  for (int i = 0; i < 24; ++i) blk[i] = pat[i % pb];
  std::size_t i = 0;
  for (; i + 24 <= bytes; i += 24) std::memcpy(dst + i, blk, 24);
  for (; i < bytes; ++i) dst[i] = pat[i % pb];
}

class Writer {
 public:
  Writer(std::uint8_t* px, int width, int height, int pb)
      : px_(px), width_(width), height_(height), pb_(pb) {}

  int Row() const { return row_; }
  int Col() const { return col_; }
  int Width() const { return width_; }
  int Height() const { return height_; }
  int Pb() const { return pb_; }
  std::uint8_t* Base() { return px_; }
  int LineRemain() const { return width_ - col_; }
  std::uint8_t* Cur(int ahead = 0) {
    return px_ + (static_cast<std::size_t>(row_) * width_ + col_ + ahead) * pb_;
  }
  std::uint8_t* PrevRow(int col, int ahead = 0) {
    return px_ + (static_cast<std::size_t>(row_ - 1) * width_ + col + ahead) * pb_;
  }

  // Append n pixels read from r; fails on truncation or line overflow.
  // Commands never wrap mid-run (overflow checked first) → single memcpy.
  StatusCode PutPixels(Reader& r, int n) {
    if (Done()) return StatusCode::TrailingData;
    if (n > LineRemain()) return StatusCode::LineOverflow;
    const std::size_t need = static_cast<std::size_t>(n) * pb_;
    if (r.Remaining() < need) {  // legacy partial-write semantics on truncation
      const std::size_t rem = r.Remaining();
      std::memcpy(Cur(), r.Pos(), rem);
      r.Skip(rem);
      partialExtra_ = rem - (rem / static_cast<std::size_t>(pb_)) * static_cast<std::size_t>(pb_);
      col_ += static_cast<int>(rem / static_cast<std::size_t>(pb_));
      return StatusCode::TruncatedStream;
    }
    if (pb_ == 1 && need <= 64) CopyInline(Cur(), r.Pos(), need);
    else std::memcpy(Cur(), r.Pos(), need);
    r.Skip(need);
    col_ += n;
    MaybeWrap();
    return StatusCode::Ok;
  }

  // Append n copies of the next pixel read from r.
  StatusCode PutRepeat(Reader& r, int n) {
    if (Done()) return StatusCode::TrailingData;
    if (n > LineRemain()) return StatusCode::LineOverflow;
    std::uint8_t px[4] = {0, 0, 0, 0};
    for (int k = 0; k < pb_; ++k) {
      if (!r.Get(px[k])) return StatusCode::TruncatedStream;  // nothing painted yet (as before)
    }
    FillPixels(Cur(), px, pb_, n);
    col_ += n;
    MaybeWrap();
    return StatusCode::Ok;
  }

  // Append n pixels copied from previous line, same column (contiguous, disjoint rows).
  StatusCode PutCopy(int n) {
    if (Done()) return StatusCode::TrailingData;
    if (row_ == 0) return StatusCode::CopyOnFirstLine;
    if (n > LineRemain()) return StatusCode::LineOverflow;
    const std::size_t bytes = static_cast<std::size_t>(n) * pb_;
    if (pb_ == 1 && bytes <= 64) CopyInline(Cur(), PrevRow(col_), bytes);
    else std::memcpy(Cur(), PrevRow(col_), bytes);
    col_ += n;
    MaybeWrap();
    return StatusCode::Ok;
  }

  // End-of-Line: fill the rest of the CURRENT line with background, then advance once.
  StatusCode EndOfLine(const std::uint8_t* bg) {
    if (Done()) return StatusCode::Ok;
    if (col_ == 0) return StatusCode::Ok;  // line already closed exactly; EOL is a no-op
    std::uint8_t pat[4] = {0, 0, 0, 0};
    for (int k = 0; k < pb_; ++k) pat[k] = k < bgWidth_ ? bg_[k] : 0;
    FillPixels(Cur(), pat, pb_, width_ - col_);
    col_ = 0;
    row_++;
    return StatusCode::Ok;
  }

  bool Done() const { return row_ >= height_; }
  // End of the contiguous painted prefix (commands fill strictly left-to-right,
  // top-to-bottom; a truncated PutPixels may have written < pb extra pattern bytes).
  std::size_t HighWater() const {
    return (static_cast<std::size_t>(row_) * width_ + col_) * pb_ + partialExtra_;
  }

  void SetBackground(const std::uint8_t* bg) {
    bg_ = bg;
    bgWidth_ = bg != nullptr ? pb_ : 0;
  }

 private:
  void MaybeWrap() {
    if (col_ >= width_) {
      col_ = 0;
      row_++;
    }
  }

  std::uint8_t* px_;
  int width_, height_, pb_;
  int row_ = 0, col_ = 0;
  const std::uint8_t* bg_ = nullptr;
  int bgWidth_ = 0;
  std::size_t partialExtra_ = 0;
};

StatusCode ReadCount(Reader& r, std::uint8_t first, bool extended, int& n) {
  if (!extended || (first & 0x80) == 0) {
    n = first;
    return StatusCode::Ok;
  }
  std::uint8_t hi = 0;
  if (!r.Get(hi)) return StatusCode::TruncatedStream;
  n = (first & 0x7F) | (static_cast<int>(hi) << 7);
  return StatusCode::Ok;
}

}  // namespace

namespace {
StatusCode DecodeCore(const std::uint8_t* stream, std::size_t streamSize, Writer& w,
                      CompressionMode mode, const std::uint8_t* background) {
  const std::size_t total = static_cast<std::size_t>(w.Width()) * w.Height() * w.Pb();
  std::uint8_t zeroBg[4] = {0, 0, 0, 0};
  const std::uint8_t* bg = background != nullptr ? background : zeroBg;
  std::uint8_t* px = w.Base();

  if (mode == CompressionMode::Uncompressed) {
    if (streamSize != total) return StatusCode::InvalidArgument;
    std::memcpy(px, stream, total);
    return StatusCode::Ok;
  }

  Reader r(stream, streamSize);
  w.SetBackground(bg);
  const bool extended = mode == CompressionMode::EnhancedRle;

  // Loop to stream end (not to image end): after the last line fills exactly, the
  // End-of-Image command is still pending; stray EOL padding after the image is ignored.
  while (!r.Eof()) {
    std::uint8_t cb1 = 0;
    if (!r.Get(cb1)) return StatusCode::TruncatedStream;

    if (cb1 == 0x00) {
      std::uint8_t cb2 = 0;
      if (!r.Get(cb2)) return StatusCode::TruncatedStream;
      if (cb2 == 0x00) {  // End of Line
        if (w.Done()) continue;  // trailing padding after image: tolerate
        StatusCode st = w.EndOfLine(bg);
        if (st != StatusCode::Ok) return st;
        continue;
      }
      if (cb2 == 0x01) {
        if (!extended) {  // Basic RLE: "00 01" = End-of-File, no third byte (§2.4.3.1.1)
          if (!r.Eof()) return StatusCode::TrailingData;
          return StatusCode::Ok;
        }
        // Enhanced: End of Image (CB3=0) or Copy n from previous line (CB3=n)
        std::uint8_t cb3 = 0;
        if (!r.Get(cb3)) return StatusCode::TruncatedStream;
        if (cb3 == 0x00) {
          if (!r.Eof()) return StatusCode::TrailingData;
          // Remaining rows (if any) are not padded per spec; zero fill already applied.
          return StatusCode::Ok;
        }
        StatusCode st = w.PutCopy(cb3);
        if (st != StatusCode::Ok) return st;
        continue;
      }
      if (cb2 >= 0x02) {  // literal run; Extended: 2-byte count form applies
        int n = 0;
        if (extended && (cb2 & 0x80) != 0) {
          StatusCode st = ReadCount(r, cb2, true, n);
          if (st != StatusCode::Ok) return st;
        } else {
          n = cb2;
        }
        StatusCode st = w.PutPixels(r, n);
        if (st != StatusCode::Ok) return st;
        continue;
      }
      return StatusCode::MalformedControl;  // unreachable
    }

    // CB1 != 0: Repeat the following pixel n times.
    int n = 0;
    StatusCode st = ReadCount(r, cb1, extended, n);
    if (st != StatusCode::Ok) return st;
    if (n <= 0) return StatusCode::MalformedControl;
    st = w.PutRepeat(r, n);
    if (st != StatusCode::Ok) return st;
  }

  if (!r.Eof()) return StatusCode::TrailingData;
  if (!w.Done()) return StatusCode::TruncatedStream;
  return StatusCode::Ok;
}
}  // namespace

StatusCode Decode(const std::uint8_t* stream, std::size_t streamSize, int width, int height,
                  int pixelBytes, CompressionMode mode, const std::uint8_t* background,
                  std::vector<std::uint8_t>& out) {
  if (stream == nullptr || width <= 0 || height <= 0 || pixelBytes < 1 || pixelBytes > 4) {
    return StatusCode::InvalidArgument;
  }
  const std::size_t total = static_cast<std::size_t>(width) * height * pixelBytes;
  out.assign(total, 0);  // pre-zero = "everything not painted is 0" (spec/legacy semantics)
  Writer w(out.data(), width, height, pixelBytes);
  return DecodeCore(stream, streamSize, w, mode, background);
}

StatusCode DecodeToBuffer(const std::uint8_t* stream, std::size_t streamSize, int width, int height,
                          int pixelBytes, CompressionMode mode, const std::uint8_t* background,
                          std::uint8_t* dst) {
  if (stream == nullptr || dst == nullptr || width <= 0 || height <= 0 || pixelBytes < 1 ||
      pixelBytes > 4) {
    return StatusCode::InvalidArgument;
  }
  const std::size_t total = static_cast<std::size_t>(width) * height * pixelBytes;
  // No pre-zero pass: commands paint a contiguous prefix and background-pad line ends;
  // only the never-painted tail needs zeroing, done once after the command loop.
  Writer w(dst, width, height, pixelBytes);
  const StatusCode st = DecodeCore(stream, streamSize, w, mode, background);
  const std::size_t hw = w.HighWater();
  if (hw < total) std::memset(dst + hw, 0, total - hw);
  return st;
}

const char* StatusText(StatusCode code) {
  switch (code) {
    case StatusCode::Ok: return "ok";
    case StatusCode::InvalidArgument: return "invalid-argument";
    case StatusCode::TruncatedStream: return "truncated-stream";
    case StatusCode::MalformedControl: return "malformed-control";
    case StatusCode::LineOverflow: return "line-overflow";
    case StatusCode::CopyOnFirstLine: return "copy-on-first-line";
    case StatusCode::TrailingData: return "trailing-data";
    case StatusCode::BufferTooSmall: return "buffer-too-small";
  }
  return "unknown";
}

}  // namespace enrle
