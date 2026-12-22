// ENRLE encoder — spec DLPU018J §2.4.3.1/§2.4.3.2.
// Greedy per-row scan; command costs (bytes, P=pixelBytes):
//   copy(run) = count(run)                 [Enhanced only, needs prev line]
//   repeat(run) = count(run) + P           [run>=2 in table; run==1 emitted as single-pixel form per Table 2-116 example "01 010203"]
//   literal(run) = count(run) + run*P      [run>=2]
// count(n): n<128 → 1 byte; Enhanced n>=128 → 2 bytes ((n&0x7F)|0x80, n>>7), max 16383.
//
// Speed path (byte-identical by construction): the greedy decision order and emitted
// bytes below are unchanged from the per-pixel reference path. On pb==1 rows rep/cp are
// enumerated on demand via word-parallel run detection (SSE2 16-byte blocks on
// x64, portable scalar SWAR 8-byte words elsewhere): XOR then nonzero-byte detection m=(x|(x+0x7F7F..))&0x8080.. with
// ctz>>3 locates the first boundary inside a register. Run scans are CAPPED at the
// length the greedy decision can consume (rep: emit bound + 1; cp: 256, or rep when
// rep>255), so long runs stop early instead of being re-scanned per emitted command.
// Singleton literal gathering runs on one vector stop predicate per 16 bytes
// (eqR | eqA&eqB, FindLiteralStop) instead of a full run scan per byte.
// Output goes to a growable sink (capacity doubling), never per-byte push_back
// reallocation. The pb>1 generic path keeps the original per-pixel scans verbatim.
#include "enrle/enrle.h"

#include <cstring>
#include <memory>

#if defined(_MSC_VER)
#include <intrin.h>              // _BitScanForward / _BitScanForward64
#endif
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>           // SSE2 baseline on x64; portable path = scalar SWAR below
#define ENRLE_SSE2 1
#endif
namespace enrle {
namespace {

constexpr int kBasicMaxRepeat = 255;  // Basic RLE: 1-byte control, no 2-byte escape documented

// Growable output buffer: write pointer + capacity doubling; out only materialized once.
class ByteSink {
 public:
  explicit ByteSink(std::size_t initial)
      : cap_(initial < 256 ? 256 : initial), buf_(new std::uint8_t[cap_]) {}
  // External fixed buffer (EncodeToBuffer): never grows; writes past cap set Overflow().
  ByteSink(std::uint8_t* ext, std::size_t cap) : cap_(cap), ext_(ext) {}
  bool Overflow() const { return overflow_; }
  std::uint8_t* Pos() { return Base() + used_; }
  void Used(std::size_t n) { used_ += n; }
  void Put1(std::uint8_t b) { Ensure(1); if (overflow_) return; Base()[used_++] = b; }
  void Put2(std::uint8_t a, std::uint8_t b) {
    Ensure(2);
    if (overflow_) return;
    Base()[used_] = a;
    Base()[used_ + 1] = b;
    used_ += 2;
  }
  void PutBytes(const std::uint8_t* src, std::size_t n) {
    Ensure(n);
    if (overflow_) return;
    std::memcpy(Base() + used_, src, n);
    used_ += n;
  }
  void AppendTo(std::vector<std::uint8_t>& out) const {
    out.assign(buf_.get(), buf_.get() + used_);
  }

 private:
  std::uint8_t* Base() { return ext_ ? ext_ : buf_.get(); }
  void Ensure(std::size_t n) {
    if (used_ + n <= cap_) return;
    if (ext_) { overflow_ = true; return; }  // fixed destination: caller reports size error
    Grow(used_ + n);
  }
  void Grow(std::size_t need) {
    std::size_t c = cap_ < 4096 ? 4096 : cap_;
    while (c < need) c *= 2;
    std::unique_ptr<std::uint8_t[]> nb(new std::uint8_t[c]);
    std::memcpy(nb.get(), buf_.get(), used_);
    buf_ = std::move(nb);
    cap_ = c;
  }

  std::size_t cap_;
  std::size_t used_ = 0;
  std::unique_ptr<std::uint8_t[]> buf_;
  std::uint8_t* ext_ = nullptr;
  bool overflow_ = false;
};

void PutCount(ByteSink& s, int n, bool extended) {
  if (extended && n >= 128) {  // 2-byte form: (n&0x7F)|0x80, n>>7
    s.Put2(static_cast<std::uint8_t>((n & 0x7F) | 0x80), static_cast<std::uint8_t>((n >> 7) & 0xFF));
  } else {
    s.Put1(static_cast<std::uint8_t>(n & 0xFF));
  }
}

void PutPixels(ByteSink& s, const std::uint8_t* px, int count, int pb) {
  s.PutBytes(px, static_cast<std::size_t>(count) * pb);
}

void EmitLiteral(ByteSink& s, const std::uint8_t* px, int n, int pb, bool extended) {
  s.Put1(0x00);
  PutCount(s, n, extended);
  PutPixels(s, px, n, pb);
}

void EmitRepeat(ByteSink& s, const std::uint8_t* px, int n, int pb, bool extended) {
  PutCount(s, n, extended);  // Basic: single byte (n<=255); Enhanced: 1/2-byte form
  PutPixels(s, px, 1, pb);
}

void EmitCopy(ByteSink& s, int n) {
  s.Put2(0x00, 0x01);
  s.Put1(static_cast<std::uint8_t>(n & 0xFF));  // copy count is CB3, single byte ≤255
}

// ---------- pb==1 fast row: table-free run enumeration with word-internal boundary ----------
//
// rep/cp are computed on demand: each 16-byte SSE2 block (x64) or 8-byte SWAR word
// locates the first run boundary via XOR + zero-byte detection
// x|(x+0x7F7F..)&0x8080.. / ctz(z)>>3 (RLE4K 64-bit zero-detection family).
// Scalar SWAR stays the portable path when no SIMD baseline exists.

std::uint64_t LoadU64(const std::uint8_t* p) {  // rle4k idiom: memcpy load, no aliasing/alignment UB
  std::uint64_t v;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

constexpr std::uint64_t kByteOnes = 0x0101010101010101ull;
constexpr std::uint64_t kByteSevens = 0x7F7F7F7F7F7F7F7Full;
constexpr std::uint64_t kByteHigh = 0x8080808080808080ull;

// Byte i of x is NONZERO <=> bit 7*i of NonZeroByteMask(x) is set for the LOWEST such
// byte (bytes after a carry source may over-mark, but the first set bit is always the
// genuinely first nonzero byte, which is all the run-boundary scan consumes).
std::uint64_t NonZeroByteMask(std::uint64_t x) {
  return (x | (x + kByteSevens)) & kByteHigh;
}

int LowByteIndex64(std::uint64_t z) {  // z != 0; returns 0..7
#if defined(_MSC_VER)
  unsigned long idx = 0;
  _BitScanForward64(&idx, z);
  return static_cast<int>(idx >> 3);
#else
  return __builtin_ctzll(z) >> 3;
#endif
}

int LowBitIndex32(std::uint32_t m) {  // m != 0
#if defined(_MSC_VER)
  unsigned long idx = 0;
  _BitScanForward(&idx, m);
  return static_cast<int>(idx);
#else
  return __builtin_ctz(m);
#endif
}

// Length of the maximal equal-byte run starting at i, capped: returns min(run, cap, width-i).
// Callers only ever consume min(run, cap) (cap = emit bound + 1), so long runs stop scanning
// early instead of being re-scanned once per emitted command. Hot loop is a 64-byte
// superblock (AND-folded cmpeq, ONE movemask per 64B; the bad 16B block is located only
// when the superblock says so) - movemask->branch latency stays amortised over 64 bytes.
int RunSame(const std::uint8_t* px, int width, int i, int cap) {
  if (i + 1 >= width || px[i + 1] != px[i]) return 1;  // scalar pre-test: singletons cost 1 load
  const std::uint8_t v0 = px[i];
  int j = i + 2;
  const int end = i + cap < width ? i + cap : width;  // scan stops once cap is proven
#ifdef ENRLE_SSE2
  const __m128i b16 = _mm_set1_epi8(static_cast<char>(v0));
  for (; j + 64 <= end; j += 64) {
    const __m128i c0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j));
    const __m128i c1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16));
    const __m128i c2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 32));
    const __m128i c3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 48));
    const __m128i acc =
        _mm_and_si128(_mm_and_si128(_mm_cmpeq_epi8(c0, b16), _mm_cmpeq_epi8(c1, b16)),
                      _mm_and_si128(_mm_cmpeq_epi8(c2, b16), _mm_cmpeq_epi8(c3, b16)));
    if (static_cast<std::uint32_t>(_mm_movemask_epi8(acc)) != 0xFFFFu) {
      for (int k = 0; k < 4; ++k) {  // locate the byte inside the bad superblock
        const __m128i ck = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k));
        const std::uint32_t mk = static_cast<std::uint32_t>(
            ~_mm_movemask_epi8(_mm_cmpeq_epi8(ck, b16))) & 0xFFFFu;
        if (mk != 0) {
          const int pos = (j + 16 * k + LowBitIndex32(mk)) - i;
          return pos < cap ? pos : cap;
        }
      }
    }
  }
  for (; j + 16 <= end; j += 16) {
    const __m128i blk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j));
    const std::uint32_t neq =
        static_cast<std::uint32_t>(~_mm_movemask_epi8(_mm_cmpeq_epi8(blk, b16))) & 0xFFFFu;
    if (neq != 0) {
      const int pos = (j + LowBitIndex32(neq)) - i;
      return pos < cap ? pos : cap;
    }
  }
#endif
  const std::uint64_t bcast = static_cast<std::uint64_t>(v0) * kByteOnes;
  for (; j + 8 <= end; j += 8) {
    const std::uint64_t z = NonZeroByteMask(LoadU64(px + j) ^ bcast);
    if (z != 0) {
      const int pos = (j + LowByteIndex64(z)) - i;
      return pos < cap ? pos : cap;
    }
  }
  while (j < end && px[j] == v0) ++j;  // <8-byte tail plus cap remainder
  return (j - i) < cap ? (j - i) : cap;
}

// Length of the maximal run from i where cur matches prev, capped: returns min(run, cap)
// (0 when cur[i] != prev[i]). 64B superblock structure as in RunSame.
int RunEq(const std::uint8_t* cur, const std::uint8_t* prev, int width, int i, int cap) {
  if (cur[i] != prev[i]) return 0;  // scalar pre-test: mismatching column costs 2 loads
  int j = i + 1;
  const int end = i + cap < width ? i + cap : width;
#ifdef ENRLE_SSE2
  for (; j + 64 <= end; j += 64) {
    const __m128i c0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(cur + j));
    const __m128i q0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j));
    const __m128i c1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(cur + j + 16));
    const __m128i q1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16));
    const __m128i c2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(cur + j + 32));
    const __m128i q2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 32));
    const __m128i c3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(cur + j + 48));
    const __m128i q3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 48));
    const __m128i acc =
        _mm_and_si128(_mm_and_si128(_mm_cmpeq_epi8(c0, q0), _mm_cmpeq_epi8(c1, q1)),
                      _mm_and_si128(_mm_cmpeq_epi8(c2, q2), _mm_cmpeq_epi8(c3, q3)));
    if (static_cast<std::uint32_t>(_mm_movemask_epi8(acc)) != 0xFFFFu) {
      for (int k = 0; k < 4; ++k) {
        const __m128i ck = _mm_loadu_si128(reinterpret_cast<const __m128i*>(cur + j + 16 * k));
        const __m128i qk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16 * k));
        const std::uint32_t mk = static_cast<std::uint32_t>(
            ~_mm_movemask_epi8(_mm_cmpeq_epi8(ck, qk))) & 0xFFFFu;
        if (mk != 0) {
          const int pos = (j + 16 * k + LowBitIndex32(mk)) - i;
          return pos < cap ? pos : cap;
        }
      }
    }
  }
  for (; j + 16 <= end; j += 16) {
    const __m128i d = _mm_xor_si128(
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(cur + j)),
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j)));
    const std::uint32_t neq =
        static_cast<std::uint32_t>(~_mm_movemask_epi8(_mm_cmpeq_epi8(d, _mm_setzero_si128()))) &
        0xFFFFu;
    if (neq != 0) {
      const int pos = (j + LowBitIndex32(neq)) - i;
      return pos < cap ? pos : cap;
    }
  }
#endif
  for (; j + 8 <= end; j += 8) {
    const std::uint64_t z = NonZeroByteMask(LoadU64(cur + j) ^ LoadU64(prev + j));
    if (z != 0) {
      const int pos = (j + LowByteIndex64(z)) - i;
      return pos < cap ? pos : cap;
    }
  }
  while (j < end && cur[j] == prev[j]) ++j;  // <8-byte tail plus cap remainder
  return (j - i) < cap ? (j - i) : cap;
}

// First singleton-literal STOP position in [from, hi): a byte i where rep>=2 (px[i]==px[i+1])
// or cp>=2 (px[i]==prev[i] && px[i+1]==prev[i+1]) starts a cheaper command, so the literal
// must end there. Same stop set as the per-position full scans, but decided on a vector
// predicate mask (64B superblock, ONE movemask; the stop 16B block located only on hit).
// hi is exclusive and never exceeds width-1 (last column can never stop: RunSame==1, RunEq<=1).
int FindLiteralStop(const std::uint8_t* px, const std::uint8_t* prev, int from, int hi) {
  int j = from;
#ifdef ENRLE_SSE2
  for (; j + 64 <= hi; j += 64) {  // loads px[j+64]/prev[j+64] stay <= px[width-1]
    __m128i s0, s1, s2, s3;
    for (int k = 0; k < 4; ++k) {  // chunk stop mask: eqR | (eqA & eqB)
      const __m128i c = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k));
      const __m128i n = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k + 1));
      __m128i s = _mm_cmpeq_epi8(c, n);
      if (prev) {
        const __m128i p0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16 * k));
        const __m128i p1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16 * k + 1));
        s = _mm_or_si128(s, _mm_and_si128(_mm_cmpeq_epi8(c, p0), _mm_cmpeq_epi8(n, p1)));
      }
      if (k == 0) s0 = s; else if (k == 1) s1 = s; else if (k == 2) s2 = s; else s3 = s;
    }
    const __m128i any = _mm_or_si128(_mm_or_si128(s0, s1), _mm_or_si128(s2, s3));
    if (static_cast<std::uint32_t>(_mm_movemask_epi8(any)) != 0) {
      for (int k = 0; k < 4; ++k) {  // locate the stop byte inside the superblock
        const __m128i c = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k));
        const __m128i n = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k + 1));
        __m128i s = _mm_cmpeq_epi8(c, n);
        if (prev) {
          const __m128i p0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16 * k));
          const __m128i p1 =
              _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16 * k + 1));
          s = _mm_or_si128(s, _mm_and_si128(_mm_cmpeq_epi8(c, p0), _mm_cmpeq_epi8(n, p1)));
        }
        const std::uint32_t mk = static_cast<std::uint32_t>(_mm_movemask_epi8(s));
        if (mk != 0) return j + 16 * k + LowBitIndex32(mk);
      }
    }
  }
  for (; j + 16 <= hi; j += 16) {
    const __m128i c = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j));
    const __m128i n = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 1));
    __m128i stop = _mm_cmpeq_epi8(c, n);  // eqR: rep>=2 starts here
    if (prev) {
      const __m128i p0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j));
      const __m128i p1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 1));
      stop = _mm_or_si128(stop, _mm_and_si128(_mm_cmpeq_epi8(c, p0), _mm_cmpeq_epi8(n, p1)));
    }
    const std::uint32_t m = static_cast<std::uint32_t>(_mm_movemask_epi8(stop)) & 0xFFFFu;
    if (m != 0) return j + LowBitIndex32(m);
  }
#endif
  for (; j < hi; ++j) {
    if (px[j] == px[j + 1]) return j;
    if (prev && px[j] == prev[j] && px[j + 1] == prev[j + 1]) return j;
  }
  return hi;
}

// Exact capped run length for greedy decisions. rep is capped at the row remainder: a
// saturating sentinel (kMaxRunLength+1) could exceed the row end and, at extreme widths,
// both rep and cp saturating would lose the ordering the cp>=rep compare needs. The
// long-run scan cost is amortised 1:1 by the single repeat/copy command it feeds anyway.
inline int RunsCap(int avail) { return avail; }

// Enhanced greedy decision: (rep, cp, cpSat) from one FUSED forward pass - px loads feed
// both the eq-byte run (rep) and the match-prev run (cp), so copy-dominated rows scan
// each byte once instead of once per run type. Exactness only where a decision consumes
// it:
//  - cp drives (cp>=2 && cp>=rep), (cp>=1) and n=min(cp,255). While rep is unresolved the
//    cp scan cannot clamp at 256 (rep may still exceed it and the cp>=rep compare needs
//    cp up to rep); once repEnd is known the cp scan clamps at max(i+256, repEnd).
//    cpSat=true means the returned cp is a saturating clamp (true cp >= cp); all
//    decisions below are monotone in cp, so the clamp yields identical branch/n.
//  - rep drives (rep>=2) and n=min(rep,kMaxRunLength); capped at the row remainder only
//    (width <= kMaxRunLength in practice, so rep is always exact here).
// The 64B superblock AND-folds 4x cmpeq per run type and pays ONE movemask each; the bad
// 16B block is located only when a superblock says so.
struct RunTriple { int rep; int cp; bool cpSat; };

RunTriple ScanPairF(const std::uint8_t* px, const std::uint8_t* prev, int width, int i) {
  const bool r1 = (i + 1 < width) && (px[i + 1] == px[i]);
  const bool c1 = px[i] == prev[i];
  const bool c2 = (i + 1 < width) && (px[i + 1] == prev[i + 1]);
  if (!r1 && !(c1 && c2)) return RunTriple{1, c1 ? 1 : 0, false};  // exact: rep=1, cp<=1
#ifdef ENRLE_SSE2
  const __m128i vb = _mm_set1_epi8(static_cast<char>(px[i]));
  const int cpCap0 = i < width - 256 ? i + 256 : width;  // clamp once rep is known <= 255
  int repEnd = -1, cpEnd = -1;
  bool cpSat = false;
  int j = i;
#define ENRLE_CP_CAP() (repEnd < 0 ? width : (cpCap0 > repEnd ? cpCap0 : repEnd))
  for (; j + 64 <= width && (repEnd < 0 || cpEnd < 0); j += 64) {
    const __m128i c0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j));
    const __m128i c1v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16));
    const __m128i c2v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 32));
    const __m128i c3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 48));
    if (repEnd < 0) {
      const __m128i accR =
          _mm_and_si128(_mm_and_si128(_mm_cmpeq_epi8(c0, vb), _mm_cmpeq_epi8(c1v, vb)),
                        _mm_and_si128(_mm_cmpeq_epi8(c2v, vb), _mm_cmpeq_epi8(c3, vb)));
      if (static_cast<std::uint32_t>(_mm_movemask_epi8(accR)) != 0xFFFFu) {
        for (int k = 0; k < 4; ++k) {
          const __m128i ck = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k));
          const std::uint32_t mk = static_cast<std::uint32_t>(
              ~_mm_movemask_epi8(_mm_cmpeq_epi8(ck, vb))) & 0xFFFFu;
          if (mk != 0) { repEnd = j + 16 * k + LowBitIndex32(mk); break; }
        }
      }
    }
    const int cpCap = ENRLE_CP_CAP();
    if (cpEnd < 0 && j < cpCap) {
      const __m128i q0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j));
      const __m128i q1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16));
      const __m128i q2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 32));
      const __m128i q3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 48));
      const __m128i accC =
          _mm_and_si128(_mm_and_si128(_mm_cmpeq_epi8(c0, q0), _mm_cmpeq_epi8(c1v, q1)),
                        _mm_and_si128(_mm_cmpeq_epi8(c2v, q2), _mm_cmpeq_epi8(c3, q3)));
      if (static_cast<std::uint32_t>(_mm_movemask_epi8(accC)) != 0xFFFFu || j + 64 >= cpCap) {
        for (int k = 0; k < 4; ++k) {
          const __m128i ck = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j + 16 * k));
          const __m128i qk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j + 16 * k));
          const std::uint32_t mk = static_cast<std::uint32_t>(
              ~_mm_movemask_epi8(_mm_cmpeq_epi8(ck, qk))) & 0xFFFFu;
          if (mk != 0) {
            const int pos = j + 16 * k + LowBitIndex32(mk);
            cpEnd = pos < cpCap ? pos : cpCap;
            cpSat = pos >= cpCap;
            break;
          }
        }
        if (cpEnd < 0) { cpEnd = cpCap; cpSat = true; }  // matched through the clamp
      }
    }
  }
  for (; j + 16 <= width && (repEnd < 0 || cpEnd < 0); j += 16) {
    const __m128i cur = _mm_loadu_si128(reinterpret_cast<const __m128i*>(px + j));
    if (repEnd < 0) {
      const std::uint32_t sm =
          static_cast<std::uint32_t>(~_mm_movemask_epi8(_mm_cmpeq_epi8(cur, vb))) & 0xFFFFu;
      if (sm != 0) repEnd = j + LowBitIndex32(sm);
    }
    const int cpCap = ENRLE_CP_CAP();
    if (cpEnd < 0 && j < cpCap) {
      const __m128i pv = _mm_loadu_si128(reinterpret_cast<const __m128i*>(prev + j));
      const std::uint32_t em =
          static_cast<std::uint32_t>(~_mm_movemask_epi8(_mm_cmpeq_epi8(cur, pv))) & 0xFFFFu;
      if (em != 0) {
        const int pos = j + LowBitIndex32(em);
        cpEnd = pos < cpCap ? pos : cpCap;
        cpSat = pos >= cpCap;
      } else if (j + 16 >= cpCap) {
        cpEnd = cpCap;
        cpSat = true;
      }
    }
  }
  for (; j < width && (repEnd < 0 || cpEnd < 0); ++j) {  // <16B tail (exact only)
    if (repEnd < 0 && px[j] != px[i]) repEnd = j;
    const int cpCap = ENRLE_CP_CAP();
    if (cpEnd < 0 && j < cpCap && px[j] != prev[j]) cpEnd = j;
  }
  if (repEnd < 0) repEnd = width;
  if (cpEnd < 0) { cpEnd = ENRLE_CP_CAP(); cpSat = true; }
#undef ENRLE_CP_CAP
  return RunTriple{repEnd - i, cpEnd - i, cpSat};
#else
  const int rep = RunSame(px, width, i, RunsCap(width - i));
  const int cap = rep > 255 ? rep : 256;
  const int cp = RunEq(px, prev, width, i, cap);
  return RunTriple{rep, cp, rep > 255 && cp == rep};
#endif
}

void EncodeRowFast(ByteSink& out, const std::uint8_t* px, const std::uint8_t* prev, int width,
                   bool extended) {
  const int maxRun = extended ? kMaxRunLength : kBasicMaxRepeat;
  int col = 0;
  // Decision memoisation, output-identical by construction. Two levels:
  //  (1) literal-stop cache: the singleton scan computes (rep,cp,cpSat) at the position
  //      where it stops, exactly where greedy resumes; reuse instead of re-scanning.
  //  (2) run-state carry: emitted commands advance col along the SAME runs, so remaining
  //      rep/cp are exact suffixes of the previous decision's values (sat is monotone).
  //      A long copy run (CB3 caps one command at 255) then costs ONE fused scan, not one
  //      per 255B chunk - the dominant win on vertically-correlated strips (DIF49), where
  //      naive per-chunk re-scans cost ~18x the covered bytes.
  //      carryRep/carryCp: exact remaining run lengths at the next col (-1 = unknown).
  //      carryCpSat: cp only proven >= carryCp; usable while carryRep >= 256, where both
  //      true-cp>=rep and the reported clamp force the same branch and n=255 anyway.
  int cachedCol = -1, cachedRep = 0, cachedCp = 0;
  bool cachedCpSat = false;
  int carryRep = -1, carryCp = -1;
  bool carryCpSat = false;
  while (col < width) {
    int rep, cp;
    bool cpSat = false;
    if (col == cachedCol) {
      rep = cachedRep;
      cp = cachedCp;
      cpSat = cachedCpSat;
    } else if (extended && prev && carryRep >= 0 &&
               (carryCp >= 0 || (carryCpSat && carryRep >= 256))) {
      rep = carryRep;
      if (carryCp < 0) { cp = carryRep; cpSat = true; } else { cp = carryCp; }
    } else if (prev && extended) {
      const RunTriple pr = ScanPairF(px, prev, width, col);
      rep = pr.rep;
      cp = pr.cp;
      cpSat = pr.cpSat;
    } else {  // first row / Basic: no copy command is ever consumed at decision points
      rep = RunSame(px, width, col, extended ? RunsCap(width - col) : kBasicMaxRepeat + 1);
      cp = 0;
    }
    carryRep = carryCp = -1;
    carryCpSat = false;

    // Pick the cheapest command at this position (branch order = format semantics).
    if (extended && cp >= 2 && cp >= rep) {
      const int n = cp < 255 ? cp : 255;  // CB3 single-byte cap
      EmitCopy(out, n);
      if (cpSat) {
        if (n == 255) { carryCpSat = true; carryRep = rep - n; }  // chain of forced copies
      } else {
        carryRep = rep > n ? rep - n : -1;
        carryCp = cp > n ? cp - n : 0;  // cp<=255: col sits on the proven mismatch -> 0
      }
      col += n;
      continue;
    }
    if (rep >= 2) {
      const int n = rep < maxRun ? rep : maxRun;
      EmitRepeat(out, px + col, n, 1, extended);
      carryRep = rep > n ? rep - n : -1;
      if (cp > n) carryCp = cp - n;
      else if (cp == n) carryCp = 0;  // proven mismatch at the new col
      col += n;
      continue;
    }
    if (extended && cp >= 1) {
      EmitCopy(out, 1);
      carryCp = 0;  // cp==1: proven mismatch at the new col
      col += 1;
      continue;
    }
    if (rep == 1 && col + 1 < width) {
      // Singleton: literal run must be >=2, so gather up to the next repeat start / copy
      // start, or fall back to single-pixel repeat form (Table 2-116 "01 010203").
      const int cap = extended ? kMaxRunLength : 255;
      const int candHi = col + cap < width - 1 ? col + cap : width - 1;  // last col cannot stop
      // Basic RLE emits no copy command: its literal stops ONLY where a repeat starts
      // (px[i]==px[i+1]). Passing prev here would cut the literal at every vertical
      // match start and drop the run into 1-px `01 xx` commands (DIF01: that stop set
      // produced ~20% of all commands as single-pixel repeats).
      const int stop = FindLiteralStop(px, extended ? prev : nullptr, col + 1, candHi);
      int lit;
      if (stop < candHi) {  // stop position = greedy resume point; cache its decision inputs
        lit = stop - col;
        if (prev && extended) {
          const RunTriple pr = ScanPairF(px, prev, width, stop);
          cachedRep = pr.rep;
          cachedCp = pr.cp;
          cachedCpSat = pr.cpSat;
        } else {
          cachedRep = RunSame(px, width, stop,
                              extended ? RunsCap(width - stop) : kBasicMaxRepeat + 1);
          cachedCp = 0;
          cachedCpSat = false;
        }
        cachedCol = stop;
      } else {
        lit = cap < width - col ? cap : width - col;
      }
      if (lit == 1) {
        EmitRepeat(out, px + col, 1, 1, extended);
      } else {
        EmitLiteral(out, px + col, lit, 1, extended);
      }
      col += lit;
      continue;
    }
    // Tail singleton (rep==1, col+1==width, no copy): single-pixel repeat form.
    EmitRepeat(out, px + col, 1, 1, extended);
    col += 1;
  }
}

// ---------- generic path (pb>1): original per-pixel scans, unchanged semantics ----------

// Run of pixels identical to px[i] within [i, end).
int RepeatRun(const std::uint8_t* px, int i, int end, int pb) {
  int run = 1;
  const std::uint8_t* p0 = px + static_cast<std::size_t>(i) * pb;
  while (i + run < end && std::memcmp(p0, px + static_cast<std::size_t>(i + run) * pb, pb) == 0) {
    ++run;
  }
  return run;
}

// Pixels matching the previous line at the same column, from i to end.
int CopyRun(const std::uint8_t* cur, const std::uint8_t* prev, int i, int end, int pb) {
  int run = 0;
  while (i + run < end &&
         std::memcmp(cur + static_cast<std::size_t>(i + run) * pb,
                     prev + static_cast<std::size_t>(i + run) * pb, pb) == 0) {
    ++run;
  }
  return run;
}

bool EncodeRow(ByteSink& out, const std::uint8_t* px, const std::uint8_t* prev,
               int width, int pb, bool extended) {
  const int maxRun = extended ? kMaxRunLength : kBasicMaxRepeat;
  int col = 0;
  while (col < width) {
    const int rep = RepeatRun(px, col, width, pb);
    const int cp = prev ? CopyRun(px, prev, col, width, pb) : 0;

    // Pick the cheapest command at this position.
    if (extended && cp >= 2 && cp >= rep) {
      const int n = cp < 255 ? cp : 255;  // CB3 single-byte cap
      EmitCopy(out, n);
      col += n;
      continue;
    }
    if (rep >= 2) {
      const int n = rep < maxRun ? rep : maxRun;
      EmitRepeat(out, px + static_cast<std::size_t>(col) * pb, n, pb, extended);
      col += n;
      continue;
    }
    if (extended && cp >= 1) {
      EmitCopy(out, 1);
      col += 1;
      continue;
    }
    if (rep == 1 && col + 1 < width) {
      int lit = 1;
      // Cut the literal run only where a cheaper command clearly starts: a repeat run
      // (r>=2) or a copy run of profitable length (c>=2). A lone matching pixel (c==1)
      // costs the same inside the literal run, so keep absorbing it.
      while (col + lit < width && lit < (extended ? kMaxRunLength : 255)) {
        const int r = RepeatRun(px, col + lit, width, pb);
        // Basic mode has no copy command: only a repeat start may cut the literal.
        const int c = (prev && extended) ? CopyRun(px, prev, col + lit, width, pb) : 0;
        if (r >= 2 || c >= 2) break;
        ++lit;
      }
      if (lit == 1) {
        EmitRepeat(out, px + static_cast<std::size_t>(col) * pb, 1, pb, extended);
      } else {
        EmitLiteral(out, px + static_cast<std::size_t>(col) * pb, lit, pb, extended);
      }
      col += lit;
      continue;
    }
    // Tail singleton (rep==1, col+1==width, no copy): single-pixel repeat form.
    EmitRepeat(out, px + static_cast<std::size_t>(col) * pb, 1, pb, extended);
    col += 1;
  }
  return true;
}

}  // namespace

namespace {
// One row loop, either sink flavour (owned vector-backed or fixed caller buffer).
void EncodeInto(ByteSink& sink, const std::uint8_t* pixels, int width, int height,
                int pixelBytes, bool extended) {
  const std::size_t rowBytes = static_cast<std::size_t>(width) * pixelBytes;
  if (pixelBytes == 1) {  // table-free fast path (identical decisions, word-parallel detection)
    for (int y = 0; y < height; ++y) {
      const std::uint8_t* row = pixels + static_cast<std::size_t>(y) * rowBytes;
      const std::uint8_t* prev = y > 0 ? row - rowBytes : nullptr;
      EncodeRowFast(sink, row, prev, width, extended);
      if (y + 1 < height) sink.Put2(0x00, 0x00);  // End-of-Line
    }
  } else {
    for (int y = 0; y < height; ++y) {
      const std::uint8_t* row = pixels + static_cast<std::size_t>(y) * rowBytes;
      const std::uint8_t* prev = y > 0 ? row - rowBytes : nullptr;
      EncodeRow(sink, row, prev, width, pixelBytes, extended);
      if (y + 1 < height) sink.Put2(0x00, 0x00);  // End-of-Line
    }
  }
  sink.Put2(0x00, 0x01);
  if (extended) sink.Put1(0x00);  // Enhanced EOI carries CB3=0; Basic EOI is 2 bytes
}
}  // namespace

StatusCode Encode(const std::uint8_t* pixels, int width, int height, int pixelBytes,
                  CompressionMode mode, std::vector<std::uint8_t>& out) {
  if (pixels == nullptr || width <= 0 || height <= 0 || pixelBytes < 1 || pixelBytes > 4) {
    return StatusCode::InvalidArgument;
  }
  out.clear();
  const std::size_t rowBytes = static_cast<std::size_t>(width) * pixelBytes;

  if (mode == CompressionMode::Uncompressed) {
    out.assign(pixels, pixels + rowBytes * height);
    return StatusCode::Ok;
  }
  const bool extended = mode == CompressionMode::EnhancedRle;
  ByteSink sink(rowBytes + static_cast<std::size_t>(height) * 16 + 64);  // round-1 capacity heuristic
  EncodeInto(sink, pixels, width, height, pixelBytes, extended);
  if (sink.Overflow()) return StatusCode::BufferTooSmall;  // owned sink never overflows
  sink.AppendTo(out);
  return StatusCode::Ok;
}

StatusCode EncodeToBuffer(const std::uint8_t* pixels, int width, int height, int pixelBytes,
                          CompressionMode mode, std::uint8_t* dst, std::size_t cap,
                          std::size_t& outSize) {
  outSize = 0;
  if (pixels == nullptr || dst == nullptr || width <= 0 || height <= 0 || pixelBytes < 1 ||
      pixelBytes > 4) {
    return StatusCode::InvalidArgument;
  }
  const std::size_t total = static_cast<std::size_t>(width) * height * pixelBytes;
  if (mode == CompressionMode::Uncompressed) {
    if (cap < total) return StatusCode::BufferTooSmall;
    std::memcpy(dst, pixels, total);
    outSize = total;
    return StatusCode::Ok;
  }
  const bool extended = mode == CompressionMode::EnhancedRle;
  ByteSink sink(dst, cap);
  EncodeInto(sink, pixels, width, height, pixelBytes, extended);
  if (sink.Overflow()) return StatusCode::BufferTooSmall;
  outSize = static_cast<std::size_t>(sink.Pos() - dst);
  return StatusCode::Ok;
}

}  // namespace enrle
