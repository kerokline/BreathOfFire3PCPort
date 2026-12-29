#include "media/str_movie.h"

#include <cstdlib>
#include <cstring>
#include <utility>

#include "common/simd.h"
#include "media/why.h"
#include "media/xa_adpcm.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#endif
#if BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace media {

namespace {

constexpr std::size_t kSector = 2352;
constexpr std::size_t kData = 24;            // user data starts here in a raw sector
constexpr std::size_t kVideoHeader = 32;
constexpr std::size_t kChunkBytes = 2048 - kVideoHeader;
constexpr std::uint32_t kMagic = 0x80010160u;
constexpr std::uint32_t kMaxChunks = 64;
constexpr std::uint32_t kMaxSide = 2048;

const std::uint8_t kSync[12] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};

std::uint32_t U32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
           static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
}
std::uint32_t U16(const std::uint8_t* p) { return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8; }

// ---- the bitstream's codes -------------------------------------------------

// MPEG-1 table B.14, the AC codes without their sign bit (a sign follows each).
// The end of block (10) and the escape (000001) are handled apart.
struct VlcRow {
    const char* code;
    int run;
    int level;
};
const VlcRow kVlc[] = {
    {"11", 0, 1}, {"011", 1, 1}, {"0100", 0, 2},
    {"0101", 2, 1}, {"00101", 0, 3}, {"00111", 3, 1},
    {"00110", 4, 1}, {"000110", 1, 2}, {"000111", 5, 1},
    {"000101", 6, 1}, {"000100", 7, 1}, {"0000110", 0, 4},
    {"0000100", 2, 2}, {"0000111", 8, 1}, {"0000101", 9, 1},
    {"00100110", 0, 5}, {"00100001", 0, 6}, {"00100101", 1, 3},
    {"00100100", 3, 2}, {"00100111", 10, 1}, {"00100011", 11, 1},
    {"00100010", 12, 1}, {"00100000", 13, 1}, {"0000001010", 0, 7},
    {"0000001100", 1, 4}, {"0000001011", 2, 3}, {"0000001111", 4, 2},
    {"0000001001", 5, 2}, {"0000001110", 14, 1}, {"0000001101", 15, 1},
    {"0000001000", 16, 1}, {"000000011101", 0, 8}, {"000000011000", 0, 9},
    {"000000010011", 0, 10}, {"000000010000", 0, 11}, {"000000011011", 1, 5},
    {"000000010100", 2, 4}, {"000000011100", 3, 3}, {"000000010010", 4, 3},
    {"000000011110", 6, 2}, {"000000010101", 7, 2}, {"000000010001", 8, 2},
    {"000000011111", 17, 1}, {"000000011010", 18, 1}, {"000000011001", 19, 1},
    {"000000010111", 20, 1}, {"000000010110", 21, 1}, {"0000000011010", 0, 12},
    {"0000000011001", 0, 13}, {"0000000011000", 0, 14}, {"0000000010111", 0, 15},
    {"0000000010110", 1, 6}, {"0000000010101", 1, 7}, {"0000000010100", 2, 5},
    {"0000000010011", 3, 4}, {"0000000010010", 5, 3}, {"0000000010001", 9, 2},
    {"0000000010000", 10, 2}, {"0000000011111", 22, 1}, {"0000000011110", 23, 1},
    {"0000000011101", 24, 1}, {"0000000011100", 25, 1}, {"0000000011011", 26, 1},
    {"00000000011111", 0, 16}, {"00000000011110", 0, 17}, {"00000000011101", 0, 18},
    {"00000000011100", 0, 19}, {"00000000011011", 0, 20}, {"00000000011010", 0, 21},
    {"00000000011001", 0, 22}, {"00000000011000", 0, 23}, {"00000000010111", 0, 24},
    {"00000000010110", 0, 25}, {"00000000010101", 0, 26}, {"00000000010100", 0, 27},
    {"00000000010011", 0, 28}, {"00000000010010", 0, 29}, {"00000000010001", 0, 30},
    {"00000000010000", 0, 31}, {"000000000011000", 0, 32}, {"000000000010111", 0, 33},
    {"000000000010110", 0, 34}, {"000000000010101", 0, 35}, {"000000000010100", 0, 36},
    {"000000000010011", 0, 37}, {"000000000010010", 0, 38}, {"000000000010001", 0, 39},
    {"000000000010000", 0, 40}, {"000000000011111", 1, 8}, {"000000000011110", 1, 9},
    {"000000000011101", 1, 10}, {"000000000011100", 1, 11}, {"000000000011011", 1, 12},
    {"000000000011010", 1, 13}, {"000000000011001", 1, 14}, {"0000000000010011", 1, 15},
    {"0000000000010010", 1, 16}, {"0000000000010001", 1, 17}, {"0000000000010000", 1, 18},
    {"0000000000010100", 6, 3}, {"0000000000011010", 11, 2}, {"0000000000011001", 12, 2},
    {"0000000000011000", 13, 2}, {"0000000000010111", 14, 2}, {"0000000000010110", 15, 2},
    {"0000000000010101", 16, 2}, {"0000000000011111", 27, 1}, {"0000000000011110", 28, 1},
    {"0000000000011101", 29, 1}, {"0000000000011100", 30, 1}, {"0000000000011011", 31, 1},
};

struct alignas(4) VlcEntry {
  std::uint8_t len;   // 0: no such code; 1..16: code length; 0xFF: redirect to L2
  std::uint8_t run;   // run (or L2 shift = 8 - sub_bits when len == 0xFF)
  std::uint16_t val;  // level (or L2 base index when len == 0xFF)
};

// Compact 2-level L1-resident table (536 entries * 4 B = 2,144 B, zero heap
// allocation). L1 covers the top 8 bits; the only prefixes with codes longer
// than 8 bits are 00000000 (8-bit sub), 00000001 (4-bit), 00000010 (2-bit),
// and 00000011 (2-bit).
constexpr std::size_t kVlcTableEntries = 256 + 256 + 16 + 4 + 4;
struct alignas(64) VlcTableData {
  VlcEntry e[kVlcTableEntries];
};

void FillVlcRange(VlcTableData& t, unsigned first, unsigned count, VlcEntry entry) {
  for (unsigned i = 0; i < count; ++i) {
    if (t.e[first + i].len != 0) std::abort();
    t.e[first + i] = entry;
  }
}

VlcTableData BuildVlcTable() {
  VlcTableData t{};
  t.e[0] = {0xFF, 0, 256};  // 00000000: 8-bit L2 (256..511)
  t.e[1] = {0xFF, 4, 512};  // 00000001: 4-bit L2 (512..527)
  t.e[2] = {0xFF, 6, 528};  // 00000010: 2-bit L2 (528..531)
  t.e[3] = {0xFF, 6, 532};  // 00000011: 2-bit L2 (532..535)
  for (const VlcRow& row : kVlc) {
    const unsigned len = static_cast<unsigned>(std::strlen(row.code));
    unsigned code = 0;
    for (unsigned i = 0; i < len; ++i) code = (code << 1) | static_cast<unsigned>(row.code[i] - '0');
    const VlcEntry entry = {static_cast<std::uint8_t>(len), static_cast<std::uint8_t>(row.run),
                            static_cast<std::uint16_t>(row.level)};
    if (len <= 8) {
      const unsigned shift = 8 - len;
      FillVlcRange(t, code << shift, 1u << shift, entry);
    } else {
      const unsigned rem_len = len - 8;
      const unsigned hi = code >> rem_len;
      if (hi >= 4 || t.e[hi].len != 0xFF) std::abort();
      const VlcEntry redir = t.e[hi];
      const unsigned sub_bits = 8u - redir.run;
      if (rem_len > sub_bits) std::abort();
      const unsigned shift = sub_bits - rem_len;
      FillVlcRange(t, redir.val + ((code & ((1u << rem_len) - 1u)) << shift), 1u << shift, entry);
    }
  }
  return t;
}

const VlcEntry* VlcTable() {
  static const VlcTableData table = BuildVlcTable();
  return table.e;
}

// 16-bit little-endian words, read from the top bit via a 64-bit buffer.
// Caller guarantees at least 4 zero sentinel bytes follow `p + words * 2`.
class BitReader {
public:
 BitReader(const std::uint8_t* p, std::size_t even_bytes) : p_(p), end_(p + even_bytes), total_bits_(even_bytes * 8) {
   Refill();
   Refill();
 }
 void Refill() {
   if (avail_ <= 32 && p_ < end_) {
     const std::uint32_t w0 = static_cast<std::uint32_t>(p_[0]) | (static_cast<std::uint32_t>(p_[1]) << 8);
     const std::uint32_t w1 = static_cast<std::uint32_t>(p_[2]) | (static_cast<std::uint32_t>(p_[3]) << 8);
     const std::uint64_t bits32 = (static_cast<std::uint64_t>(w0) << 16) | w1;
     buf_ |= bits32 << (32 - avail_);
     p_ += 4;
     avail_ += 32;
   }
 }
    // The next 16 bits without taking them (zeros past the end).
 std::uint32_t Peek16() const { return static_cast<std::uint32_t>(buf_ >> 48); }
 std::uint32_t Take(unsigned n) {  // 1 <= n <= 16
   const std::uint32_t v = static_cast<std::uint32_t>(buf_ >> (64 - n));
   Skip(n);
   return v;
 }
 void Skip(unsigned n) {
   buf_ <<= n;
   avail_ = avail_ > n ? (avail_ - n) : 0;
   consumed_ += n;
 }
 bool Overrun() const { return consumed_ > total_bits_; }

private:
    const std::uint8_t* p_;
    const std::uint8_t* end_;
    std::uint64_t buf_ = 0;
    unsigned avail_ = 0;
    std::size_t consumed_ = 0;
    std::size_t total_bits_;
};

// ---- the MDEC ---------------------------------------------------------------

// Raster position of each zigzag index.
constexpr int kZagZig[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                             41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                             30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

struct Table64U8 {
  std::uint8_t v[64];
};

// The quantisation table STR playback loads (psx-spx: the MPEG-1 intra
// matrix with the DC term 2), in raster order.
constexpr std::uint8_t kQuantRaster[64] = {2,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37,
                                           19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40,
                                           22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58,
                                           26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};

constexpr Table64U8 MakeQuantZz() {
  Table64U8 t{};
  for (int k = 0; k < 64; ++k) t.v[k] = kQuantRaster[kZagZig[k]];
  return t;
}

constexpr Table64U8 MakeZagZigT() {
  Table64U8 t{};
  for (int k = 0; k < 64; ++k) {
    const int r = kZagZig[k];
    t.v[k] = static_cast<std::uint8_t>((r & 7) * 8 + (r >> 3));
  }
  return t;
}

constexpr Table64U8 kQuantZz = MakeQuantZz();
constexpr Table64U8 kZagZigT = MakeZagZigT();

// The MDEC's scale table (psx-spx "MDEC Decompression"): the cosine basis,
// row z the frequency, column x the position, row 0 at 1/sqrt 2, in 1.15
// fixed point, each value floored.
constexpr std::int16_t kScale[64] = {
    23170,  23170,  23170,  23170, 23170, 23170,  23170,  23170,  32138,  27245,  18204,  6392,   -6393,
    -18205, -27246, -32139, 30273, 12539, -12540, -30274, -30274, -12540, 12539,  30273,  27245,  -6393,
    -32139, -18205, 18204,  32138, 6392,  -27246, 23170,  -23171, -23171, 23170,  23170,  -23171, -23171,
    23170,  18204,  -32139, 6392,  27245, -27246, -6393,  32138,  -18205, 12539,  -30274, 30273,  -12540,
    -12540, 30273,  -30274, 12539, 6392,  -18205, 27245,  -32139, 32138,  -27246, 18204,  -6393};

struct ScaleTableT {
  std::int16_t v[8][8];
};

// Pre-transposed kScale[x + z * 8] >> 3 so each dot product is contiguous.
// Pass 1 satisfies |t1| <= 2705 and pass 2 satisfies |t2| <= 7147.
constexpr ScaleTableT MakeScaleShiftedT() {
  ScaleTableT t{};
  for (int x = 0; x < 8; ++x) {
    for (int z = 0; z < 8; ++z) {
      t.v[x][z] = static_cast<std::int16_t>(kScale[x + z * 8] >> 3);
    }
  }
  return t;
}

alignas(32) constexpr ScaleTableT kScaleShiftedT = MakeScaleShiftedT();

// Exact truncating magic-multiply constants:
//   n / 1000  = ((int64_t(n) * 0x10624DD3) >> 38) - (n >> 31)
//   n / 10000 = ((int64_t(n) * 0x68DB8BAD) >> 44) - (n >> 31)
constexpr std::int32_t kMagic1000 = 0x10624DD3;
constexpr std::int32_t kMagic10000 = 0x68DB8BAD;

inline std::int32_t Div1000(std::int32_t n) {
  return static_cast<std::int32_t>((static_cast<std::int64_t>(n) * kMagic1000) >> 38) - (n >> 31);
}

inline std::int32_t Div10000(std::int32_t n) {
  return static_cast<std::int32_t>((static_cast<std::int64_t>(n) * kMagic10000) >> 44) - (n >> 31);
}

inline std::int32_t Signed10(std::uint32_t v) {
  return static_cast<std::int32_t>(v & 0x3FFu) - static_cast<std::int32_t>((v & 0x200u) << 1);
}

// Luma plus a chroma term, to the unsigned byte the MDEC gives.
inline std::uint32_t Channel(std::int32_t luma, std::int32_t term) {
  std::int32_t v = luma + term;
  v = v < -128 ? -128 : (v > 127 ? 127 : v);
  return static_cast<std::uint32_t>(v + 128);
}

// ---- Scalar kernels ---------------------------------------------------------

// coefT[y * 8 + z] = coef[y + z * 8].
void IdctScalar(const std::int16_t* coefT, std::int16_t* out) {
  std::int16_t t1[64];
  for (int y = 0; y < 8; ++y) {
    const std::int16_t* src = coefT + y * 8;
    for (int x = 0; x < 8; ++x) {
      std::int32_t sum = 0;
      const std::int16_t* s = kScaleShiftedT.v[x];
      for (int z = 0; z < 8; ++z) sum += static_cast<std::int32_t>(src[z]) * s[z];
      t1[x * 8 + y] = static_cast<std::int16_t>((sum + 0xFFF) >> 13);
    }
  }
  for (int y = 0; y < 8; ++y) {
    const std::int16_t* src = t1 + y * 8;
    for (int x = 0; x < 8; ++x) {
      std::int32_t sum = 0;
      const std::int16_t* s = kScaleShiftedT.v[x];
      for (int z = 0; z < 8; ++z) sum += static_cast<std::int32_t>(src[z]) * s[z];
      out[y * 8 + x] = static_cast<std::int16_t>((sum + 0xFFF) >> 13);
    }
  }
}

void ColourScalar(std::uint32_t* pixels, std::uint32_t stride, const std::int16_t* y, const std::int16_t* cr,
                  const std::int16_t* cb, int x0, int y0) {
  const int cx0 = x0 >> 1;
  const int cy0 = y0 >> 1;
  for (int cy = 0; cy < 4; ++cy) {
    const std::int16_t* cr_row = cr + (cy0 + cy) * 8 + cx0;
    const std::int16_t* cb_row = cb + (cy0 + cy) * 8 + cx0;
    const std::int16_t* l0 = y + (cy * 2) * 8;
    const std::int16_t* l1 = l0 + 8;
    std::uint32_t* p0 = pixels + static_cast<std::size_t>(y0 + cy * 2) * stride + static_cast<std::size_t>(x0);
    std::uint32_t* p1 = p0 + stride;
    for (int cx = 0; cx < 4; ++cx) {
      const std::int32_t r = cr_row[cx];
      const std::int32_t b = cb_row[cx];
      const std::int32_t rt = Div1000(1402 * r);
      const std::int32_t gt = Div10000(-(3437 * b + 7143 * r));
      const std::int32_t bt = Div1000(1772 * b);
      const int lx = cx * 2;
      p0[lx] = Channel(l0[lx], rt) << 16 | Channel(l0[lx], gt) << 8 | Channel(l0[lx], bt);
      p0[lx + 1] = Channel(l0[lx + 1], rt) << 16 | Channel(l0[lx + 1], gt) << 8 | Channel(l0[lx + 1], bt);
      p1[lx] = Channel(l1[lx], rt) << 16 | Channel(l1[lx], gt) << 8 | Channel(l1[lx], bt);
      p1[lx + 1] = Channel(l1[lx + 1], rt) << 16 | Channel(l1[lx + 1], gt) << 8 | Channel(l1[lx + 1], bt);
    }
  }
}

void DoubleFrameScalar(const std::uint32_t* raw, std::uint32_t* doubled, std::size_t w, std::size_t h) {
  const std::size_t dw = w * 2;
  for (std::size_t row = 0; row < h; ++row) {
    const std::uint32_t* src = raw + row * w;
    std::uint32_t* d0 = doubled + row * 2 * dw;
    std::uint32_t* d1 = d0 + dw;
    for (std::size_t x = 0; x < w; ++x) {
      const std::uint32_t px = src[x];
      d0[2 * x] = d0[2 * x + 1] = px;
      d1[2 * x] = d1[2 * x + 1] = px;
    }
  }
}

// ---- x86 SIMD kernels -------------------------------------------------------

#if BOF3_SIMD_X86

BOF3_SIMD_TARGET("sse2")
inline __m128i Dot4Sse2(__m128i row, __m128i s0, __m128i s1, __m128i s2, __m128i s3) {
  const __m128i p0 = _mm_madd_epi16(row, s0);
  const __m128i p1 = _mm_madd_epi16(row, s1);
  const __m128i p2 = _mm_madd_epi16(row, s2);
  const __m128i p3 = _mm_madd_epi16(row, s3);
  const __m128i t0 = _mm_unpacklo_epi32(p0, p1);
  const __m128i t1 = _mm_unpackhi_epi32(p0, p1);
  const __m128i t2 = _mm_unpacklo_epi32(p2, p3);
  const __m128i t3 = _mm_unpackhi_epi32(p2, p3);
  const __m128i a = _mm_add_epi32(_mm_unpacklo_epi64(t0, t2), _mm_unpackhi_epi64(t0, t2));
  const __m128i b = _mm_add_epi32(_mm_unpacklo_epi64(t1, t3), _mm_unpackhi_epi64(t1, t3));
  return _mm_add_epi32(a, b);
}

BOF3_SIMD_TARGET("sse2")
inline void Transpose8x8Sse2(__m128i r[8]) {
  const __m128i t0 = _mm_unpacklo_epi16(r[0], r[1]);
  const __m128i t1 = _mm_unpackhi_epi16(r[0], r[1]);
  const __m128i t2 = _mm_unpacklo_epi16(r[2], r[3]);
  const __m128i t3 = _mm_unpackhi_epi16(r[2], r[3]);
  const __m128i t4 = _mm_unpacklo_epi16(r[4], r[5]);
  const __m128i t5 = _mm_unpackhi_epi16(r[4], r[5]);
  const __m128i t6 = _mm_unpacklo_epi16(r[6], r[7]);
  const __m128i t7 = _mm_unpackhi_epi16(r[6], r[7]);
  const __m128i u0 = _mm_unpacklo_epi32(t0, t2);
  const __m128i u1 = _mm_unpackhi_epi32(t0, t2);
  const __m128i u2 = _mm_unpacklo_epi32(t1, t3);
  const __m128i u3 = _mm_unpackhi_epi32(t1, t3);
  const __m128i u4 = _mm_unpacklo_epi32(t4, t6);
  const __m128i u5 = _mm_unpackhi_epi32(t4, t6);
  const __m128i u6 = _mm_unpacklo_epi32(t5, t7);
  const __m128i u7 = _mm_unpackhi_epi32(t5, t7);
  r[0] = _mm_unpacklo_epi64(u0, u4);
  r[1] = _mm_unpackhi_epi64(u0, u4);
  r[2] = _mm_unpacklo_epi64(u1, u5);
  r[3] = _mm_unpackhi_epi64(u1, u5);
  r[4] = _mm_unpacklo_epi64(u2, u6);
  r[5] = _mm_unpackhi_epi64(u2, u6);
  r[6] = _mm_unpacklo_epi64(u3, u7);
  r[7] = _mm_unpackhi_epi64(u3, u7);
}

BOF3_SIMD_TARGET("sse2")
void IdctSse2(const std::int16_t* coefT, std::int16_t* out) {
  const __m128i s0 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[0]));
  const __m128i s1 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[1]));
  const __m128i s2 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[2]));
  const __m128i s3 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[3]));
  const __m128i s4 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[4]));
  const __m128i s5 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[5]));
  const __m128i s6 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[6]));
  const __m128i s7 = _mm_load_si128(reinterpret_cast<const __m128i*>(kScaleShiftedT.v[7]));
  const __m128i bias = _mm_set1_epi32(0xFFF);

  __m128i mid[8];
  for (int y = 0; y < 8; ++y) {
    const __m128i row = _mm_load_si128(reinterpret_cast<const __m128i*>(coefT + y * 8));
    const __m128i lo = _mm_srai_epi32(_mm_add_epi32(Dot4Sse2(row, s0, s1, s2, s3), bias), 13);
    const __m128i hi = _mm_srai_epi32(_mm_add_epi32(Dot4Sse2(row, s4, s5, s6, s7), bias), 13);
    mid[y] = _mm_packs_epi32(lo, hi);
  }
  Transpose8x8Sse2(mid);
  for (int y = 0; y < 8; ++y) {
    const __m128i lo = _mm_srai_epi32(_mm_add_epi32(Dot4Sse2(mid[y], s0, s1, s2, s3), bias), 13);
    const __m128i hi = _mm_srai_epi32(_mm_add_epi32(Dot4Sse2(mid[y], s4, s5, s6, s7), bias), 13);
    _mm_store_si128(reinterpret_cast<__m128i*>(out + y * 8), _mm_packs_epi32(lo, hi));
  }
}

BOF3_SIMD_TARGET("sse2")
inline __m128i DivMagicSse2(__m128i n, std::int32_t magic, int shift) {
  const __m128i m = _mm_set1_epi32(magic);
  const __m128i sign = _mm_srai_epi32(n, 31);
  const __m128i pe = _mm_mul_epu32(n, m);
  const __m128i po = _mm_mul_epu32(_mm_srli_epi64(n, 32), m);
  const __m128i hi_e = _mm_srli_epi64(pe, 32);
  const __m128i hi_o = _mm_and_si128(po, _mm_set_epi32(-1, 0, -1, 0));
  const __m128i hi_s = _mm_sub_epi32(_mm_or_si128(hi_e, hi_o), _mm_and_si128(sign, m));
  return _mm_sub_epi32(_mm_srai_epi32(hi_s, shift), sign);
}

BOF3_SIMD_TARGET("sse2")
inline void Store8RgbSse2(std::uint32_t* dst, __m128i lv, __m128i rt8, __m128i gt8, __m128i bt8, __m128i v128,
                          __m128i zero) {
  const __m128i r8 = _mm_packus_epi16(_mm_add_epi16(_mm_add_epi16(lv, rt8), v128), zero);
  const __m128i g8 = _mm_packus_epi16(_mm_add_epi16(_mm_add_epi16(lv, gt8), v128), zero);
  const __m128i b8 = _mm_packus_epi16(_mm_add_epi16(_mm_add_epi16(lv, bt8), v128), zero);
  const __m128i bg = _mm_unpacklo_epi8(b8, g8);
  const __m128i r0 = _mm_unpacklo_epi8(r8, zero);
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpacklo_epi16(bg, r0));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 4), _mm_unpackhi_epi16(bg, r0));
}

BOF3_SIMD_TARGET("sse2")
void ColourSse2(std::uint32_t* pixels, std::uint32_t stride, const std::int16_t* y, const std::int16_t* cr,
                const std::int16_t* cb, int x0, int y0) {
  const __m128i zero = _mm_setzero_si128();
  const __m128i v128 = _mm_set1_epi16(128);
  const __m128i c1402 = _mm_set1_epi32(1402);
  const __m128i c1772 = _mm_set1_epi32(1772);
  const __m128i c3437_7143 = _mm_set1_epi32(3437 | (7143 << 16));
  const int cx0 = x0 >> 1;
  const int cy0 = y0 >> 1;
  for (int cy = 0; cy < 4; ++cy) {
    const __m128i rv = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cr + (cy0 + cy) * 8 + cx0));
    const __m128i bv = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cb + (cy0 + cy) * 8 + cx0));
    const __m128i rt32 = DivMagicSse2(_mm_madd_epi16(_mm_unpacklo_epi16(rv, zero), c1402), kMagic1000, 6);
    const __m128i bt32 = DivMagicSse2(_mm_madd_epi16(_mm_unpacklo_epi16(bv, zero), c1772), kMagic1000, 6);
    const __m128i gt_num = _mm_sub_epi32(zero, _mm_madd_epi16(_mm_unpacklo_epi16(bv, rv), c3437_7143));
    const __m128i gt32 = DivMagicSse2(gt_num, kMagic10000, 12);
    const __m128i rt16 = _mm_packs_epi32(rt32, rt32);
    const __m128i gt16 = _mm_packs_epi32(gt32, gt32);
    const __m128i bt16 = _mm_packs_epi32(bt32, bt32);
    const __m128i rt8 = _mm_unpacklo_epi16(rt16, rt16);
    const __m128i gt8 = _mm_unpacklo_epi16(gt16, gt16);
    const __m128i bt8 = _mm_unpacklo_epi16(bt16, bt16);
    const std::int16_t* l0 = y + (cy * 2) * 8;
    std::uint32_t* p0 = pixels + static_cast<std::size_t>(y0 + cy * 2) * stride + static_cast<std::size_t>(x0);
    Store8RgbSse2(p0, _mm_load_si128(reinterpret_cast<const __m128i*>(l0)), rt8, gt8, bt8, v128, zero);
    Store8RgbSse2(p0 + stride, _mm_load_si128(reinterpret_cast<const __m128i*>(l0 + 8)), rt8, gt8, bt8, v128, zero);
  }
}

BOF3_SIMD_TARGET("sse4.1")
inline __m128i DivMagicSse41(__m128i n, std::int32_t magic, int shift) {
  const __m128i m = _mm_set1_epi32(magic);
  const __m128i pe = _mm_mul_epi32(n, m);
  const __m128i po = _mm_mul_epi32(_mm_srli_epi64(n, 32), m);
  const __m128i hi = _mm_blend_epi16(_mm_srli_epi64(pe, 32), po, 0xCC);
  return _mm_sub_epi32(_mm_srai_epi32(hi, shift), _mm_srai_epi32(n, 31));
}

BOF3_SIMD_TARGET("sse4.1")
inline void Store8RgbSse41(std::uint32_t* dst, __m128i lv, __m128i rt8, __m128i gt8, __m128i bt8, __m128i v128,
                           __m128i zero) {
  const __m128i r8 = _mm_packus_epi16(_mm_add_epi16(_mm_add_epi16(lv, rt8), v128), zero);
  const __m128i g8 = _mm_packus_epi16(_mm_add_epi16(_mm_add_epi16(lv, gt8), v128), zero);
  const __m128i b8 = _mm_packus_epi16(_mm_add_epi16(_mm_add_epi16(lv, bt8), v128), zero);
  const __m128i bg = _mm_unpacklo_epi8(b8, g8);
  const __m128i r0 = _mm_unpacklo_epi8(r8, zero);
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpacklo_epi16(bg, r0));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 4), _mm_unpackhi_epi16(bg, r0));
}

BOF3_SIMD_TARGET("sse4.1")
void ColourSse41(std::uint32_t* pixels, std::uint32_t stride, const std::int16_t* y, const std::int16_t* cr,
                 const std::int16_t* cb, int x0, int y0) {
  const __m128i zero = _mm_setzero_si128();
  const __m128i v128 = _mm_set1_epi16(128);
  const __m128i c1402 = _mm_set1_epi32(1402);
  const __m128i c1772 = _mm_set1_epi32(1772);
  const __m128i c3437_7143 = _mm_set1_epi32(3437 | (7143 << 16));
  const int cx0 = x0 >> 1;
  const int cy0 = y0 >> 1;
  for (int cy = 0; cy < 4; ++cy) {
    const __m128i rv = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cr + (cy0 + cy) * 8 + cx0));
    const __m128i bv = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cb + (cy0 + cy) * 8 + cx0));
    const __m128i rt32 = DivMagicSse41(_mm_madd_epi16(_mm_unpacklo_epi16(rv, zero), c1402), kMagic1000, 6);
    const __m128i bt32 = DivMagicSse41(_mm_madd_epi16(_mm_unpacklo_epi16(bv, zero), c1772), kMagic1000, 6);
    const __m128i gt_num = _mm_sub_epi32(zero, _mm_madd_epi16(_mm_unpacklo_epi16(bv, rv), c3437_7143));
    const __m128i gt32 = DivMagicSse41(gt_num, kMagic10000, 12);
    const __m128i rt16 = _mm_packs_epi32(rt32, rt32);
    const __m128i gt16 = _mm_packs_epi32(gt32, gt32);
    const __m128i bt16 = _mm_packs_epi32(bt32, bt32);
    const __m128i rt8 = _mm_unpacklo_epi16(rt16, rt16);
    const __m128i gt8 = _mm_unpacklo_epi16(gt16, gt16);
    const __m128i bt8 = _mm_unpacklo_epi16(bt16, bt16);
    const std::int16_t* l0 = y + (cy * 2) * 8;
    std::uint32_t* p0 = pixels + static_cast<std::size_t>(y0 + cy * 2) * stride + static_cast<std::size_t>(x0);
    Store8RgbSse41(p0, _mm_load_si128(reinterpret_cast<const __m128i*>(l0)), rt8, gt8, bt8, v128, zero);
    Store8RgbSse41(p0 + stride, _mm_load_si128(reinterpret_cast<const __m128i*>(l0 + 8)), rt8, gt8, bt8, v128, zero);
  }
}

BOF3_SIMD_TARGET("sse2")
void DoubleFrameSse2(const std::uint32_t* raw, std::uint32_t* doubled, std::size_t w, std::size_t h) {
  const std::size_t dw = w * 2;
  for (std::size_t row = 0; row < h; ++row) {
    const std::uint32_t* src = raw + row * w;
    std::uint32_t* d0 = doubled + row * 2 * dw;
    std::uint32_t* d1 = d0 + dw;
    std::size_t x = 0;
    for (; x + 4 <= w; x += 4) {
      const __m128i p = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + x));
      const __m128i lo = _mm_unpacklo_epi32(p, p);
      const __m128i hi = _mm_unpackhi_epi32(p, p);
      _mm_storeu_si128(reinterpret_cast<__m128i*>(d0 + 2 * x), lo);
      _mm_storeu_si128(reinterpret_cast<__m128i*>(d0 + 2 * x + 4), hi);
      _mm_storeu_si128(reinterpret_cast<__m128i*>(d1 + 2 * x), lo);
      _mm_storeu_si128(reinterpret_cast<__m128i*>(d1 + 2 * x + 4), hi);
    }
    for (; x < w; ++x) {
      const std::uint32_t px = src[x];
      d0[2 * x] = d0[2 * x + 1] = px;
      d1[2 * x] = d1[2 * x + 1] = px;
    }
  }
}

BOF3_SIMD_TARGET("avx2")
inline __m128i Dot8Avx2(__m128i row, __m256i s01, __m256i s23, __m256i s45, __m256i s67, __m256i bias) {
  const __m256i ry = _mm256_broadcastsi128_si256(row);
  const __m256i p01 = _mm256_madd_epi16(ry, s01);
  const __m256i p23 = _mm256_madd_epi16(ry, s23);
  const __m256i p45 = _mm256_madd_epi16(ry, s45);
  const __m256i p67 = _mm256_madd_epi16(ry, s67);
  const __m256i h0 = _mm256_hadd_epi32(p01, p23);
  const __m256i h1 = _mm256_hadd_epi32(p45, p67);
  const __m256i s = _mm256_srai_epi32(_mm256_add_epi32(_mm256_hadd_epi32(h0, h1), bias), 13);
  const __m128i ev = _mm256_castsi256_si128(s);       // [x0, x2, x4, x6]
  const __m128i od = _mm256_extracti128_si256(s, 1);  // [x1, x3, x5, x7]
  return _mm_packs_epi32(_mm_unpacklo_epi32(ev, od), _mm_unpackhi_epi32(ev, od));
}

BOF3_SIMD_TARGET("avx2")
inline void Transpose8x8Avx2(__m128i r[8]) {
  const __m128i t0 = _mm_unpacklo_epi16(r[0], r[1]);
  const __m128i t1 = _mm_unpackhi_epi16(r[0], r[1]);
  const __m128i t2 = _mm_unpacklo_epi16(r[2], r[3]);
  const __m128i t3 = _mm_unpackhi_epi16(r[2], r[3]);
  const __m128i t4 = _mm_unpacklo_epi16(r[4], r[5]);
  const __m128i t5 = _mm_unpackhi_epi16(r[4], r[5]);
  const __m128i t6 = _mm_unpacklo_epi16(r[6], r[7]);
  const __m128i t7 = _mm_unpackhi_epi16(r[6], r[7]);
  const __m128i u0 = _mm_unpacklo_epi32(t0, t2);
  const __m128i u1 = _mm_unpackhi_epi32(t0, t2);
  const __m128i u2 = _mm_unpacklo_epi32(t1, t3);
  const __m128i u3 = _mm_unpackhi_epi32(t1, t3);
  const __m128i u4 = _mm_unpacklo_epi32(t4, t6);
  const __m128i u5 = _mm_unpackhi_epi32(t4, t6);
  const __m128i u6 = _mm_unpacklo_epi32(t5, t7);
  const __m128i u7 = _mm_unpackhi_epi32(t5, t7);
  r[0] = _mm_unpacklo_epi64(u0, u4);
  r[1] = _mm_unpackhi_epi64(u0, u4);
  r[2] = _mm_unpacklo_epi64(u1, u5);
  r[3] = _mm_unpackhi_epi64(u1, u5);
  r[4] = _mm_unpacklo_epi64(u2, u6);
  r[5] = _mm_unpackhi_epi64(u2, u6);
  r[6] = _mm_unpacklo_epi64(u3, u7);
  r[7] = _mm_unpackhi_epi64(u3, u7);
}

BOF3_SIMD_TARGET("avx2")
void IdctAvx2(const std::int16_t* coefT, std::int16_t* out) {
  const __m256i s01 = _mm256_load_si256(reinterpret_cast<const __m256i*>(kScaleShiftedT.v[0]));
  const __m256i s23 = _mm256_load_si256(reinterpret_cast<const __m256i*>(kScaleShiftedT.v[2]));
  const __m256i s45 = _mm256_load_si256(reinterpret_cast<const __m256i*>(kScaleShiftedT.v[4]));
  const __m256i s67 = _mm256_load_si256(reinterpret_cast<const __m256i*>(kScaleShiftedT.v[6]));
  const __m256i bias = _mm256_set1_epi32(0xFFF);

  __m128i mid[8];
  for (int y = 0; y < 8; ++y) {
    const __m128i row = _mm_load_si128(reinterpret_cast<const __m128i*>(coefT + y * 8));
    mid[y] = Dot8Avx2(row, s01, s23, s45, s67, bias);
  }
  Transpose8x8Avx2(mid);
  for (int y = 0; y < 8; ++y) {
    _mm_store_si128(reinterpret_cast<__m128i*>(out + y * 8), Dot8Avx2(mid[y], s01, s23, s45, s67, bias));
  }
}

BOF3_SIMD_TARGET("avx2")
inline __m256i DivMagicAvx2(__m256i n, std::int32_t magic, int shift) {
  const __m256i m = _mm256_set1_epi32(magic);
  const __m256i pe = _mm256_mul_epi32(n, m);
  const __m256i po = _mm256_mul_epi32(_mm256_srli_epi64(n, 32), m);
  const __m256i hi = _mm256_blend_epi32(_mm256_srli_epi64(pe, 32), po, 0xAA);
  return _mm256_sub_epi32(_mm256_srai_epi32(hi, shift), _mm256_srai_epi32(n, 31));
}

BOF3_SIMD_TARGET("avx2")
inline void StoreTwo8RgbAvx2(std::uint32_t* p_lo, std::uint32_t* p_hi, __m256i lv, __m256i rt16, __m256i gt16,
                             __m256i bt16, __m256i v128, __m256i zero) {
  const __m256i r8 = _mm256_packus_epi16(_mm256_add_epi16(_mm256_add_epi16(lv, rt16), v128), zero);
  const __m256i g8 = _mm256_packus_epi16(_mm256_add_epi16(_mm256_add_epi16(lv, gt16), v128), zero);
  const __m256i b8 = _mm256_packus_epi16(_mm256_add_epi16(_mm256_add_epi16(lv, bt16), v128), zero);
  const __m256i bg = _mm256_unpacklo_epi8(b8, g8);
  const __m256i r0 = _mm256_unpacklo_epi8(r8, zero);
  const __m256i px0 = _mm256_unpacklo_epi16(bg, r0);
  const __m256i px1 = _mm256_unpackhi_epi16(bg, r0);
  _mm_storeu_si128(reinterpret_cast<__m128i*>(p_lo), _mm256_castsi256_si128(px0));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(p_lo + 4), _mm256_castsi256_si128(px1));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(p_hi), _mm256_extracti128_si256(px0, 1));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(p_hi + 4), _mm256_extracti128_si256(px1, 1));
}

BOF3_SIMD_TARGET("avx2")
void ColourAvx2(std::uint32_t* pixels, std::uint32_t stride, const std::int16_t* y, const std::int16_t* cr,
                const std::int16_t* cb, int x0, int y0) {
  const __m256i zero = _mm256_setzero_si256();
  const __m256i v128 = _mm256_set1_epi16(128);
  const __m256i c1402 = _mm256_set1_epi32(1402);
  const __m256i c1772 = _mm256_set1_epi32(1772);
  const __m256i c3437_7143 = _mm256_set1_epi32(3437 | (7143 << 16));
  const int cx0 = x0 >> 1;
  const int cy0 = y0 >> 1;
  for (int cy = 0; cy < 4; cy += 2) {
    const __m128i r_lo = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cr + (cy0 + cy) * 8 + cx0));
    const __m128i r_hi = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cr + (cy0 + cy + 1) * 8 + cx0));
    const __m128i b_lo = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cb + (cy0 + cy) * 8 + cx0));
    const __m128i b_hi = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(cb + (cy0 + cy + 1) * 8 + cx0));
    const __m256i rv = _mm256_inserti128_si256(_mm256_castsi128_si256(r_lo), r_hi, 1);
    const __m256i bv = _mm256_inserti128_si256(_mm256_castsi128_si256(b_lo), b_hi, 1);
    const __m256i rt32 = DivMagicAvx2(_mm256_madd_epi16(_mm256_unpacklo_epi16(rv, zero), c1402), kMagic1000, 6);
    const __m256i bt32 = DivMagicAvx2(_mm256_madd_epi16(_mm256_unpacklo_epi16(bv, zero), c1772), kMagic1000, 6);
    const __m256i gt_num = _mm256_sub_epi32(zero, _mm256_madd_epi16(_mm256_unpacklo_epi16(bv, rv), c3437_7143));
    const __m256i gt32 = DivMagicAvx2(gt_num, kMagic10000, 12);
    const __m256i rt16 = _mm256_packs_epi32(rt32, rt32);
    const __m256i gt16 = _mm256_packs_epi32(gt32, gt32);
    const __m256i bt16 = _mm256_packs_epi32(bt32, bt32);
    const __m256i rt_dup = _mm256_unpacklo_epi16(rt16, rt16);
    const __m256i gt_dup = _mm256_unpacklo_epi16(gt16, gt16);
    const __m256i bt_dup = _mm256_unpacklo_epi16(bt16, bt16);

    const std::int16_t* l0 = y + (cy * 2) * 8;
    const std::int16_t* l2 = l0 + 16;
    std::uint32_t* p0 = pixels + static_cast<std::size_t>(y0 + cy * 2) * stride + static_cast<std::size_t>(x0);
    std::uint32_t* p2 = p0 + static_cast<std::size_t>(stride) * 2;
    const __m256i lv_a =
        _mm256_inserti128_si256(_mm256_castsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(l0))),
                                _mm_load_si128(reinterpret_cast<const __m128i*>(l2)), 1);
    const __m256i lv_b =
        _mm256_inserti128_si256(_mm256_castsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(l0 + 8))),
                                _mm_load_si128(reinterpret_cast<const __m128i*>(l2 + 8)), 1);
    StoreTwo8RgbAvx2(p0, p2, lv_a, rt_dup, gt_dup, bt_dup, v128, zero);
    StoreTwo8RgbAvx2(p0 + stride, p2 + stride, lv_b, rt_dup, gt_dup, bt_dup, v128, zero);
  }
}

BOF3_SIMD_TARGET("avx2")
void DoubleFrameAvx2(const std::uint32_t* raw, std::uint32_t* doubled, std::size_t w, std::size_t h) {
  const std::size_t dw = w * 2;
  for (std::size_t row = 0; row < h; ++row) {
    const std::uint32_t* src = raw + row * w;
    std::uint32_t* d0 = doubled + row * 2 * dw;
    std::uint32_t* d1 = d0 + dw;
    std::size_t x = 0;
    for (; x + 8 <= w; x += 8) {
      const __m256i p = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src + x));
      const __m256i q = _mm256_permute4x64_epi64(p, 0xD8);
      const __m256i lo = _mm256_unpacklo_epi32(q, q);
      const __m256i hi = _mm256_unpackhi_epi32(q, q);
      _mm256_storeu_si256(reinterpret_cast<__m256i*>(d0 + 2 * x), lo);
      _mm256_storeu_si256(reinterpret_cast<__m256i*>(d0 + 2 * x + 8), hi);
      _mm256_storeu_si256(reinterpret_cast<__m256i*>(d1 + 2 * x), lo);
      _mm256_storeu_si256(reinterpret_cast<__m256i*>(d1 + 2 * x + 8), hi);
    }
    for (; x < w; ++x) {
      const std::uint32_t px = src[x];
      d0[2 * x] = d0[2 * x + 1] = px;
      d1[2 * x] = d1[2 * x + 1] = px;
    }
  }
}

#endif  // BOF3_SIMD_X86

// ---- ARM64 NEON kernels -----------------------------------------------------

#if BOF3_SIMD_ARM64

inline int16x4_t Dot4Neon(int16x4_t rlo, int16x4_t rhi, const int16x4_t slo[4], const int16x4_t shi[4],
                          int32x4_t bias) {
  const int32x4_t a0 = vmlal_s16(vmull_s16(rlo, slo[0]), rhi, shi[0]);
  const int32x4_t a1 = vmlal_s16(vmull_s16(rlo, slo[1]), rhi, shi[1]);
  const int32x4_t a2 = vmlal_s16(vmull_s16(rlo, slo[2]), rhi, shi[2]);
  const int32x4_t a3 = vmlal_s16(vmull_s16(rlo, slo[3]), rhi, shi[3]);
  const int32x4_t s = vpaddq_s32(vpaddq_s32(a0, a1), vpaddq_s32(a2, a3));
  return vmovn_s32(vshrq_n_s32(vaddq_s32(s, bias), 13));
}

inline void Transpose8x8Neon(int16x8_t r[8]) {
  const int16x8x2_t t01 = vtrnq_s16(r[0], r[1]);
  const int16x8x2_t t23 = vtrnq_s16(r[2], r[3]);
  const int16x8x2_t t45 = vtrnq_s16(r[4], r[5]);
  const int16x8x2_t t67 = vtrnq_s16(r[6], r[7]);
  const int32x4x2_t u02 = vtrnq_s32(vreinterpretq_s32_s16(t01.val[0]), vreinterpretq_s32_s16(t23.val[0]));
  const int32x4x2_t u13 = vtrnq_s32(vreinterpretq_s32_s16(t01.val[1]), vreinterpretq_s32_s16(t23.val[1]));
  const int32x4x2_t u46 = vtrnq_s32(vreinterpretq_s32_s16(t45.val[0]), vreinterpretq_s32_s16(t67.val[0]));
  const int32x4x2_t u57 = vtrnq_s32(vreinterpretq_s32_s16(t45.val[1]), vreinterpretq_s32_s16(t67.val[1]));
  r[0] = vreinterpretq_s16_s32(vcombine_s32(vget_low_s32(u02.val[0]), vget_low_s32(u46.val[0])));
  r[4] = vreinterpretq_s16_s32(vcombine_s32(vget_high_s32(u02.val[0]), vget_high_s32(u46.val[0])));
  r[1] = vreinterpretq_s16_s32(vcombine_s32(vget_low_s32(u13.val[0]), vget_low_s32(u57.val[0])));
  r[5] = vreinterpretq_s16_s32(vcombine_s32(vget_high_s32(u13.val[0]), vget_high_s32(u57.val[0])));
  r[2] = vreinterpretq_s16_s32(vcombine_s32(vget_low_s32(u02.val[1]), vget_low_s32(u46.val[1])));
  r[6] = vreinterpretq_s16_s32(vcombine_s32(vget_high_s32(u02.val[1]), vget_high_s32(u46.val[1])));
  r[3] = vreinterpretq_s16_s32(vcombine_s32(vget_low_s32(u13.val[1]), vget_low_s32(u57.val[1])));
  r[7] = vreinterpretq_s16_s32(vcombine_s32(vget_high_s32(u13.val[1]), vget_high_s32(u57.val[1])));
}

void IdctNeon(const std::int16_t* coefT, std::int16_t* out) {
  int16x4_t slo0[4], shi0[4], slo1[4], shi1[4];
  for (int i = 0; i < 4; ++i) {
    const int16x8_t a = vld1q_s16(kScaleShiftedT.v[i]);
    const int16x8_t b = vld1q_s16(kScaleShiftedT.v[i + 4]);
    slo0[i] = vget_low_s16(a);
    shi0[i] = vget_high_s16(a);
    slo1[i] = vget_low_s16(b);
    shi1[i] = vget_high_s16(b);
  }
  const int32x4_t bias = vdupq_n_s32(0xFFF);
  int16x8_t mid[8];
  for (int y = 0; y < 8; ++y) {
    const int16x8_t row = vld1q_s16(coefT + y * 8);
    const int16x4_t rlo = vget_low_s16(row);
    const int16x4_t rhi = vget_high_s16(row);
    mid[y] = vcombine_s16(Dot4Neon(rlo, rhi, slo0, shi0, bias), Dot4Neon(rlo, rhi, slo1, shi1, bias));
  }
  Transpose8x8Neon(mid);
  for (int y = 0; y < 8; ++y) {
    const int16x4_t rlo = vget_low_s16(mid[y]);
    const int16x4_t rhi = vget_high_s16(mid[y]);
    vst1q_s16(out + y * 8, vcombine_s16(Dot4Neon(rlo, rhi, slo0, shi0, bias), Dot4Neon(rlo, rhi, slo1, shi1, bias)));
  }
}

template <int Shift>
inline int32x4_t DivMagicNeon(int32x4_t n, std::int32_t magic) {
  const int32x2_t m = vdup_n_s32(magic);
  const int64x2_t lo = vmull_s32(vget_low_s32(n), m);
  const int64x2_t hi = vmull_s32(vget_high_s32(n), m);
  const int32x4_t q = vcombine_s32(vmovn_s64(vshrq_n_s64(lo, Shift)), vmovn_s64(vshrq_n_s64(hi, Shift)));
  return vsubq_s32(q, vshrq_n_s32(n, 31));
}

inline void Store8RgbNeon(std::uint32_t* dst, int16x8_t lv, int16x8_t rt8, int16x8_t gt8, int16x8_t bt8,
                          int16x8_t v128) {
  const uint8x8_t r8 = vqmovun_s16(vaddq_s16(vaddq_s16(lv, rt8), v128));
  const uint8x8_t g8 = vqmovun_s16(vaddq_s16(vaddq_s16(lv, gt8), v128));
  const uint8x8_t b8 = vqmovun_s16(vaddq_s16(vaddq_s16(lv, bt8), v128));
  uint8x8x4_t bgra;
  bgra.val[0] = b8;
  bgra.val[1] = g8;
  bgra.val[2] = r8;
  bgra.val[3] = vdup_n_u8(0);
  vst4_u8(reinterpret_cast<std::uint8_t*>(dst), bgra);
}

void ColourNeon(std::uint32_t* pixels, std::uint32_t stride, const std::int16_t* y, const std::int16_t* cr,
                const std::int16_t* cb, int x0, int y0) {
  const int16x8_t v128 = vdupq_n_s16(128);
  const int cx0 = x0 >> 1;
  const int cy0 = y0 >> 1;
  for (int cy = 0; cy < 4; ++cy) {
    const int16x4_t rv = vld1_s16(cr + (cy0 + cy) * 8 + cx0);
    const int16x4_t bv = vld1_s16(cb + (cy0 + cy) * 8 + cx0);
    const int16x4_t rt = vmovn_s32(DivMagicNeon<38>(vmull_n_s16(rv, 1402), kMagic1000));
    const int16x4_t bt = vmovn_s32(DivMagicNeon<38>(vmull_n_s16(bv, 1772), kMagic1000));
    const int32x4_t gt_pos = vmlal_n_s16(vmull_n_s16(bv, 3437), rv, 7143);
    const int16x4_t gt = vmovn_s32(DivMagicNeon<44>(vnegq_s32(gt_pos), kMagic10000));
    const int16x8_t rt8 = vzip1q_s16(vcombine_s16(rt, rt), vcombine_s16(rt, rt));
    const int16x8_t gt8 = vzip1q_s16(vcombine_s16(gt, gt), vcombine_s16(gt, gt));
    const int16x8_t bt8 = vzip1q_s16(vcombine_s16(bt, bt), vcombine_s16(bt, bt));
    const std::int16_t* l0 = y + (cy * 2) * 8;
    std::uint32_t* p0 = pixels + static_cast<std::size_t>(y0 + cy * 2) * stride + static_cast<std::size_t>(x0);
    Store8RgbNeon(p0, vld1q_s16(l0), rt8, gt8, bt8, v128);
    Store8RgbNeon(p0 + stride, vld1q_s16(l0 + 8), rt8, gt8, bt8, v128);
  }
}

void DoubleFrameNeon(const std::uint32_t* raw, std::uint32_t* doubled, std::size_t w, std::size_t h) {
  const std::size_t dw = w * 2;
  for (std::size_t row = 0; row < h; ++row) {
    const std::uint32_t* src = raw + row * w;
    std::uint32_t* d0 = doubled + row * 2 * dw;
    std::uint32_t* d1 = d0 + dw;
    std::size_t x = 0;
    for (; x + 4 <= w; x += 4) {
      const uint32x4_t p = vld1q_u32(src + x);
      const uint32x4_t lo = vzip1q_u32(p, p);
      const uint32x4_t hi = vzip2q_u32(p, p);
      vst1q_u32(d0 + 2 * x, lo);
      vst1q_u32(d0 + 2 * x + 4, hi);
      vst1q_u32(d1 + 2 * x, lo);
      vst1q_u32(d1 + 2 * x + 4, hi);
    }
    for (; x < w; ++x) {
      const std::uint32_t px = src[x];
      d0[2 * x] = d0[2 * x + 1] = px;
      d1[2 * x] = d1[2 * x + 1] = px;
    }
  }
}

#endif  // BOF3_SIMD_ARM64

using IdctFn = void (*)(const std::int16_t*, std::int16_t*);
using ColourFn = void (*)(std::uint32_t*, std::uint32_t, const std::int16_t*, const std::int16_t*, const std::int16_t*,
                          int, int);

struct BlockCtx {
  std::uint32_t qscale;
  const VlcEntry* vlc;
  IdctFn idct;
};

inline std::int16_t ClampCoef(std::int32_t v) {
  return static_cast<std::int16_t>(v < -0x400 ? -0x400 : (v > 0x3FF ? 0x3FF : v));
}

// Reads one AC symbol; returns 1 for symbol decoded, 0 for EOB, -1 on error.
inline int DecodeAcSymbol(BitReader& br, const VlcEntry* vlc, int& run, int& level, char* why, std::size_t why_n) {
  br.Refill();
  const std::uint32_t peek = br.Peek16();
  if ((peek >> 14) == 2) {  // 10: end of block
    br.Skip(2);
    return 0;
  }
  if ((peek >> 10) == 1) {  // 000001: the escape
    br.Skip(6);
    run = static_cast<int>(br.Take(6));
    level = Signed10(br.Take(10));
  } else {
    VlcEntry e = vlc[peek >> 8];
    if (e.len == 0xFF) e = vlc[e.val + ((peek & 0xFFu) >> e.run)];
    if (e.len == 0) {
      Fail(why, why_n, "bad AC code %04X", static_cast<unsigned>(peek));
      return -1;
    }
    br.Skip(e.len);
    run = e.run;
    level = br.Take(1) ? -static_cast<int>(e.val) : static_cast<int>(e.val);
  }
  if (br.Overrun()) {
    Fail(why, why_n, "the bitstream ends inside a block");
    return -1;
  }
  return 1;
}

// One block from the bitstream: the DC, the AC codes up to the end of block,
// dequantised into transposed raster order, then inverse-DCT'd (with a
// DC-only shortcut). False when the bitstream is bad (`why` says how).
bool Block(BitReader& br, const BlockCtx& ctx, std::int16_t* out, char* why, std::size_t why_n) {
  alignas(32) std::int16_t coef[64] = {};
  br.Refill();
  const std::int32_t dc = Signed10(br.Take(10));
  coef[0] = ClampCoef(ctx.qscale == 0 ? dc * 2 : dc * static_cast<std::int32_t>(kQuantZz.v[0]));
  bool has_ac = false;
  int k = 0;
  for (;;) {
    int run = 0, level = 0;
    const int rc = DecodeAcSymbol(br, ctx.vlc, run, level, why, why_n);
    if (rc < 0) return false;
    if (rc == 0) break;
    k += run + 1;
    if (k > 63) continue;  // past the block: read to the end code, keep nothing
    const std::int16_t val =
        ctx.qscale == 0
            ? ClampCoef(level * 2)
            : ClampCoef((level * static_cast<std::int32_t>(kQuantZz.v[k]) * static_cast<std::int32_t>(ctx.qscale) + 4) >>
                        3);
    const int dst = ctx.qscale == 0 ? ((k & 7) * 8 + (k >> 3)) : kZagZigT.v[k];
    coef[dst] = val;
    has_ac = has_ac || (val != 0);
  }
  if (br.Overrun()) return Fail(why, why_n, "the bitstream ends inside a block");
  if (!has_ac) {
    const std::int32_t s0 = kScaleShiftedT.v[0][0];  // kScale[0] >> 3
    const std::int32_t t = (static_cast<std::int32_t>(coef[0]) * s0 + 0xFFF) >> 13;
    const std::int16_t v = static_cast<std::int16_t>((t * s0 + 0xFFF) >> 13);
    for (int i = 0; i < 64; ++i) out[i] = v;
  } else {
    ctx.idct(coef, out);
  }
  return true;
}

}  // namespace

bool IsStr(const std::uint8_t* data, std::size_t size) {
    return data != nullptr && size >= kSector && size % kSector == 0 && std::memcmp(data, kSync, sizeof(kSync)) == 0;
}

bool StrMovie::Open(const std::uint8_t* data, std::size_t size, char* why, std::size_t why_n) {
    frames_.clear();
    width_ = height_ = 0;
    frame_seconds_ = 0;
    decoded_ = 0;
    bits_.clear();
    raw_.clear();
    doubled_.clear();
    audio_rate_ = 0;
    audio_channels_ = 0;
    audio_.clear();
    data_ = nullptr;
    if (data == nullptr || size < kSector || size % kSector != 0) {
        return Fail(why, why_n, "STR: %zu bytes is not a whole number of 2352-byte sectors", size);
    }
    const std::size_t sectors = size / kSector;
    std::vector<FrameRef> frames;
    std::uint32_t width = 0, height = 0;
    std::uint32_t audio_rate = 0;
    unsigned audio_channels = 0;
    std::vector<std::int16_t> audio;
    std::uint32_t last_frame = 0;
    bool have_frame = false;
    bool have_audio = false;
    std::uint8_t audio_file = 0, audio_channel = 0, audio_coding = 0;
    XaHistory hist;
    std::int16_t left[kXaMonoSamples], right[kXaMonoSamples];
    for (std::size_t s = 0; s < sectors; ++s) {
        const std::uint8_t* raw = data + s * kSector;
        if (std::memcmp(raw, kSync, sizeof(kSync)) != 0) return Fail(why, why_n, "STR: sector %zu has no sync", s);
        const std::uint8_t submode = raw[18];
        if (submode & 0x04) {   // submode bit 2: an audio sector
            if (!have_audio) {
                have_audio = true;
                audio_file = raw[16];
                audio_channel = raw[17];
                audio_coding = raw[19];
                if (audio_coding & 0x30) {
                    return Fail(why, why_n, "STR: the audio (sector %zu) is coded 0x%02X: only four-bit is read", s, audio_coding);
                }
                audio_rate = (audio_coding & 0x04) ? 18900 : 37800;
                audio_channels = (audio_coding & 1) ? 2 : 1;
                std::size_t audio_sectors = 0;
                for (std::size_t k = s; k < sectors; ++k) {
                    const std::uint8_t* r = data + k * kSector;
                    if ((r[18] & 0x04) && r[16] == audio_file && r[17] == audio_channel) ++audio_sectors;
                }
                audio.reserve(audio_sectors * 18 * kXaMonoSamples);
            } else if (raw[16] != audio_file || raw[17] != audio_channel) {
                continue;   // another channel (the trailing mono one): not played
            }
            if (raw[19] != audio_coding) {
                return Fail(why, why_n, "STR: the audio changes its coding (0x%02X, then 0x%02X at sector %zu)", audio_coding, raw[19], s);
            }
            const bool stereo = audio_channels == 2;
            for (int g = 0; g < 18; ++g) {
                const std::size_t n = XaDecodeGroup(raw + kData + static_cast<std::size_t>(g) * kXaGroupBytes, stereo, hist, left, right);
                for (std::size_t i = 0; i < n; ++i) {
                    audio.push_back(left[i]);
                    if (stereo) audio.push_back(right[i]);
                }
            }
            continue;
        }
        // Video sectors are Form 1 (submode bit 5 clear) and open with the magic.
        if ((submode & 0x20) != 0 || U32(raw + kData) != kMagic) continue;
        const std::uint8_t* h = raw + kData;
        const std::uint32_t chunk = U16(h + 4), count = U16(h + 6), frame = U32(h + 8), used = U32(h + 12);
        const std::uint32_t w = U16(h + 16), ht = U16(h + 18);
        const std::uint32_t id = U16(h + 22), qscale = U16(h + 24), version = U16(h + 26);
        if (id != 0x3800) return Fail(why, why_n, "STR: sector %zu has id 0x%04X, only 0x3800 is read", s, id);
        if (version != 2) return Fail(why, why_n, "STR: sector %zu is version %u, only version 2 is read", s, version);
        if (width == 0) {
            if (w == 0 || ht == 0 || w > kMaxSide || ht > kMaxSide || w % 16 != 0 || ht % 16 != 0) {
                return Fail(why, why_n, "STR: the picture is %u x %u: a multiple of 16, up to %u, is read", w, ht, kMaxSide);
            }
            width = w;
            height = ht;
        } else if (w != width || ht != height) {
            return Fail(why, why_n, "STR: sector %zu changes the picture size to %u x %u", s, w, ht);
        }
        if (count == 0 || count > kMaxChunks || chunk >= count) {
            return Fail(why, why_n, "STR: sector %zu is chunk %u of %u", s, chunk, count);
        }
        if (!have_frame || frame != last_frame) {
            FrameRef f = {};
            f.chunks = count;
            f.used = used;
            f.qscale = qscale;
            for (std::uint32_t& x : f.sector) x = 0xFFFFFFFFu;
            frames.push_back(f);
            last_frame = frame;
            have_frame = true;
        }
        FrameRef& f = frames.back();
        if (count != f.chunks || f.sector[chunk] != 0xFFFFFFFFu) {
            return Fail(why, why_n, "STR: frame %u: sector %zu is chunk %u of %u, a repeat or another count", frame, s, chunk, count);
        }
        f.sector[chunk] = static_cast<std::uint32_t>(s);
    }
    if (frames.empty()) return Fail(why, why_n, "STR: no video sector (0x80010160) found");
    for (std::size_t i = 0; i < frames.size(); ++i) {
        for (std::uint32_t c = 0; c < frames[i].chunks; ++c) {
            if (frames[i].sector[c] == 0xFFFFFFFFu) return Fail(why, why_n, "STR: frame %zu lacks chunk %u of %u", i, c, frames[i].chunks);
        }
    }
    if (audio_channels == 2 && audio.size() % 2 != 0) std::abort();
    if (!have_audio) {
        audio_rate = 0;
        audio_channels = 0;
    }
    frames_ = std::move(frames);
    width_ = width;
    height_ = height;
    audio_rate_ = audio_rate;
    audio_channels_ = audio_channels;
    audio_ = std::move(audio);
    frame_seconds_ = static_cast<double>(sectors) / (150.0 * static_cast<double>(frames_.size()));
    raw_.assign(static_cast<std::size_t>(width_) * height_, 0);
    doubled_.assign(static_cast<std::size_t>(width_) * height_ * 4, 0);
    data_ = data;
    return true;
}

bool StrMovie::DecodeFrame(const FrameRef& f, char* why, std::size_t why_n) {
    bits_.clear();
    for (std::uint32_t c = 0; c < f.chunks; ++c) {
        const std::uint8_t* raw = data_ + static_cast<std::size_t>(f.sector[c]) * kSector + kData + kVideoHeader;
        bits_.insert(bits_.end(), raw, raw + kChunkBytes);
    }
    if (f.used < bits_.size()) bits_.resize(f.used);
    if (bits_.size() < 8) return Fail(why, why_n, "STR: frame %u has %zu bytes", decoded_ + 1, bits_.size());
    const std::size_t even_bytes = ((bits_.size() - 8) / 2) * 2;
    bits_.resize(8 + even_bytes);
    bits_.insert(bits_.end(), 4, 0);  // 4 zero sentinel bytes for 32-bit BitReader refills

    const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
    IdctFn idct_fn = IdctScalar;
    ColourFn colour_fn = ColourScalar;
#if BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) {
      idct_fn = IdctNeon;
      colour_fn = ColourNeon;
    }
#elif BOF3_SIMD_X86
    if (isa >= bof3::simd::Isa::Avx2) {
      idct_fn = IdctAvx2;
      colour_fn = ColourAvx2;
    } else if (isa >= bof3::simd::Isa::Sse41) {
      idct_fn = IdctSse2;
      colour_fn = ColourSse41;
    } else if (isa >= bof3::simd::Isa::Sse2) {
      idct_fn = IdctSse2;
      colour_fn = ColourSse2;
    }
#else
    (void)isa;
#endif

    const BlockCtx ctx = {f.qscale, VlcTable(), idct_fn};
    BitReader br(bits_.data() + 8, even_bytes);  // past the BS header, which the chunk header repeats
    const std::uint32_t mbw = width_ / 16, mbh = height_ / 16;
    alignas(32) std::int16_t cr[64], cb[64], y[4][64];
    for (std::uint32_t mx = 0; mx < mbw; ++mx) {
      for (std::uint32_t my = 0; my < mbh; ++my) {
        if (!Block(br, ctx, cr, why, why_n) || !Block(br, ctx, cb, why, why_n) || !Block(br, ctx, y[0], why, why_n) ||
            !Block(br, ctx, y[1], why, why_n) || !Block(br, ctx, y[2], why, why_n) ||
            !Block(br, ctx, y[3], why, why_n)) {
          return false;
        }
            std::uint32_t* at = raw_.data() + static_cast<std::size_t>(my) * 16 * width_ + static_cast<std::size_t>(mx) * 16;
            colour_fn(at, width_, y[0], cr, cb, 0, 0);
            colour_fn(at, width_, y[1], cr, cb, 8, 0);
            colour_fn(at, width_, y[2], cr, cb, 0, 8);
            colour_fn(at, width_, y[3], cr, cb, 8, 8);
        }
    }
    return true;
}

bool StrMovie::NextFrame(char* why, std::size_t why_n) {
    if (why != nullptr && why_n > 0) why[0] = 0;
    if (data_ == nullptr || decoded_ >= frames_.size()) return false;
    if (!DecodeFrame(frames_[decoded_], why, why_n)) return false;
    ++decoded_;
    const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) {
      DoubleFrameNeon(raw_.data(), doubled_.data(), width_, height_);
      return true;
    }
#elif BOF3_SIMD_X86
    if (isa >= bof3::simd::Isa::Avx2) {
      DoubleFrameAvx2(raw_.data(), doubled_.data(), width_, height_);
      return true;
    }
    if (isa >= bof3::simd::Isa::Sse2) {
      DoubleFrameSse2(raw_.data(), doubled_.data(), width_, height_);
      return true;
    }
#else
    (void)isa;
#endif
    DoubleFrameScalar(raw_.data(), doubled_.data(), width_, height_);
    return true;
}

}  // namespace media
