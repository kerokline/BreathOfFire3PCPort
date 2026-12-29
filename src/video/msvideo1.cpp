// See msvideo1.h.
#include "video/msvideo1.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/simd.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#endif
#if BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace video {
namespace {

inline std::uint32_t Widen(std::uint32_t rgb555) {
  const std::uint32_t r = (rgb555 >> 10) & 31u;
  const std::uint32_t g = (rgb555 >> 5) & 31u;
  const std::uint32_t b = rgb555 & 31u;
  return (((r << 3) | (r >> 2)) << 16) | (((g << 3) | (g >> 2)) << 8) | ((b << 3) | (b >> 2));
}

inline void Widen8Scalar(const std::uint32_t in[8], std::uint32_t out[8]) {
  for (unsigned k = 0; k < 8; ++k) out[k] = Widen(in[k]);
}

#if BOF3_SIMD_X86

BOF3_SIMD_TARGET("sse2")
void Widen8Sse2(const std::uint32_t in[8], std::uint32_t out[8]) {
  const __m128i mask = _mm_set1_epi32(31);
  for (int i = 0; i < 8; i += 4) {
    const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(in + i));
    const __m128i r = _mm_and_si128(_mm_srli_epi32(v, 10), mask);
    const __m128i g = _mm_and_si128(_mm_srli_epi32(v, 5), mask);
    const __m128i b = _mm_and_si128(v, mask);
    const __m128i r8 = _mm_or_si128(_mm_slli_epi32(r, 3), _mm_srli_epi32(r, 2));
    const __m128i g8 = _mm_or_si128(_mm_slli_epi32(g, 3), _mm_srli_epi32(g, 2));
    const __m128i b8 = _mm_or_si128(_mm_slli_epi32(b, 3), _mm_srli_epi32(b, 2));
    const __m128i px = _mm_or_si128(_mm_or_si128(_mm_slli_epi32(r8, 16), _mm_slli_epi32(g8, 8)), b8);
    _mm_storeu_si128(reinterpret_cast<__m128i*>(out + i), px);
  }
}

BOF3_SIMD_TARGET("avx2")
void Widen8Avx2(const std::uint32_t in[8], std::uint32_t out[8]) {
  const __m256i mask = _mm256_set1_epi32(31);
  const __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(in));
  const __m256i r = _mm256_and_si256(_mm256_srli_epi32(v, 10), mask);
  const __m256i g = _mm256_and_si256(_mm256_srli_epi32(v, 5), mask);
  const __m256i b = _mm256_and_si256(v, mask);
  const __m256i r8 = _mm256_or_si256(_mm256_slli_epi32(r, 3), _mm256_srli_epi32(r, 2));
  const __m256i g8 = _mm256_or_si256(_mm256_slli_epi32(g, 3), _mm256_srli_epi32(g, 2));
  const __m256i b8 = _mm256_or_si256(_mm256_slli_epi32(b, 3), _mm256_srli_epi32(b, 2));
  const __m256i px = _mm256_or_si256(_mm256_or_si256(_mm256_slli_epi32(r8, 16), _mm256_slli_epi32(g8, 8)), b8);
  _mm256_storeu_si256(reinterpret_cast<__m256i*>(out), px);
}

#endif  // BOF3_SIMD_X86

#if BOF3_SIMD_ARM64

void Widen8Neon(const std::uint32_t in[8], std::uint32_t out[8]) {
  const uint32x4_t mask = vdupq_n_u32(31);
  for (int i = 0; i < 8; i += 4) {
    const uint32x4_t v = vld1q_u32(in + i);
    const uint32x4_t r = vandq_u32(vshrq_n_u32(v, 10), mask);
    const uint32x4_t g = vandq_u32(vshrq_n_u32(v, 5), mask);
    const uint32x4_t b = vandq_u32(v, mask);
    const uint32x4_t r8 = vorrq_u32(vshlq_n_u32(r, 3), vshrq_n_u32(r, 2));
    const uint32x4_t g8 = vorrq_u32(vshlq_n_u32(g, 3), vshrq_n_u32(g, 2));
    const uint32x4_t b8 = vorrq_u32(vshlq_n_u32(b, 3), vshrq_n_u32(b, 2));
    vst1q_u32(out + i, vorrq_u32(vorrq_u32(vshlq_n_u32(r8, 16), vshlq_n_u32(g8, 8)), b8));
  }
}

#endif  // BOF3_SIMD_ARM64

using Widen8Fn = void (*)(const std::uint32_t*, std::uint32_t*);

}  // namespace

MsVideo1::MsVideo1() = default;

MsVideo1::~MsVideo1() {
    std::free(frame_);
    std::free(raw_);
}

bool MsVideo1::Init(std::uint32_t width, std::uint32_t height, std::uint32_t bits, const std::uint32_t* palette,
                    std::uint32_t palette_n) {
    if (width == 0 || height == 0 || width > 4096 || height > 4096) return false;
    if (bits != 8 && bits != 16) return false;
    std::free(frame_);
    std::free(raw_);
    frame_ = nullptr;
    raw_ = nullptr;
    const std::size_t n = static_cast<std::size_t>(width) * height;
    frame_ = static_cast<std::uint32_t*>(std::calloc(n, sizeof(std::uint32_t)));
    if (!frame_) return false;
    if (keep_raw_) {
      raw_ = static_cast<std::uint16_t*>(std::calloc(n, sizeof(std::uint16_t)));
      if (!raw_) {
        std::free(frame_);
        frame_ = nullptr;
        return false;
      }
    }
    width_ = width;
    height_ = height;
    bits_ = bits;
    std::memset(palette_, 0, sizeof palette_);
    if (palette && palette_n) std::memcpy(palette_, palette, (palette_n > 256 ? 256 : palette_n) * sizeof(std::uint32_t));
    return true;
}

bool MsVideo1::EnableRaw() {
  keep_raw_ = true;
  if (!frame_) return true;
  if (!raw_) {
    raw_ = static_cast<std::uint16_t*>(std::calloc(static_cast<std::size_t>(width_) * height_, sizeof(std::uint16_t)));
  }
  return raw_ != nullptr;
}

Widen8Fn SelectWiden8() {
  const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_ARM64
  if (isa == bof3::simd::Isa::Neon) return Widen8Neon;
#elif BOF3_SIMD_X86
  if (isa >= bof3::simd::Isa::Avx2) return Widen8Avx2;
  if (isa >= bof3::simd::Isa::Sse2) return Widen8Sse2;
#else
  (void)isa;
#endif
  return Widen8Scalar;
}

bool ReadLe16(const std::uint8_t*& p, const std::uint8_t* end, std::uint32_t* out) {
  if (end - p < 2) return false;
  *out = p[0] | (std::uint32_t{p[1]} << 8);
  p += 2;
  return true;
}

struct BlockDecodeCtx {
  std::uint32_t bits;
  const std::uint32_t* palette;
  Widen8Fn widen8;
};

bool ReadBlockColours(const BlockDecodeCtx& ctx, const std::uint8_t*& p, const std::uint8_t* end, std::uint32_t b,
                      std::uint32_t* colours, std::uint32_t* rgb, unsigned* n_colours) {
  if (b < 0x80) {
    if (ctx.bits == 8) {
      if (end - p < 2) return false;
      colours[0] = p[0];
      colours[1] = p[1];
      rgb[0] = ctx.palette[colours[0]];
      rgb[1] = ctx.palette[colours[1]];
      p += 2;
      *n_colours = 2;
      return true;
    }
    if (!ReadLe16(p, end, &colours[0]) || !ReadLe16(p, end, &colours[1])) return false;
    if (colours[0] & 0x8000u) {
      for (unsigned k = 2; k < 8; ++k) {
        if (!ReadLe16(p, end, &colours[k])) return false;
      }
      ctx.widen8(colours, rgb);
      *n_colours = 8;
      return true;
    }
    rgb[0] = Widen(colours[0]);
    rgb[1] = Widen(colours[1]);
    *n_colours = 2;
    return true;
  }
  if (ctx.bits == 8 && b >= 0x90) {
    if (end - p < 8) return false;
    for (unsigned k = 0; k < 8; ++k) {
      colours[k] = p[k];
      rgb[k] = ctx.palette[colours[k]];
    }
    p += 8;
    *n_colours = 8;
    return true;
  }
  *n_colours = 1;
  return true;
}

void FillSolidInterior(std::uint32_t* dst, std::uint16_t* rdst, std::uint32_t width, std::uint32_t raw_val,
                       std::uint32_t px) {
  if (!rdst) {
    for (int dy = 0; dy < 4; ++dy) {
      dst[0] = dst[1] = dst[2] = dst[3] = px;
      dst -= width;
    }
    return;
  }
  const auto rv = static_cast<std::uint16_t>(raw_val);
  for (int dy = 0; dy < 4; ++dy) {
    dst[0] = dst[1] = dst[2] = dst[3] = px;
    rdst[0] = rdst[1] = rdst[2] = rdst[3] = rv;
    dst -= width;
    rdst -= width;
  }
}

void FillIndexedInterior(std::uint32_t* dst, std::uint16_t* rdst, std::uint32_t width, std::uint32_t flags,
                         const std::uint32_t* colours, const std::uint32_t* rgb, unsigned n_colours) {
  for (int dy = 0; dy < 4; ++dy, flags >>= 4) {
    const unsigned rp = n_colours == 8 ? ((static_cast<unsigned>(dy) & 2u) << 1) : 0u;
    const unsigned q1 = n_colours == 8 ? 2u : 0u;
    const unsigned i0 = rp + ((flags & 1u) ^ 1u);
    const unsigned i1 = rp + (((flags >> 1) & 1u) ^ 1u);
    const unsigned i2 = rp + q1 + (((flags >> 2) & 1u) ^ 1u);
    const unsigned i3 = rp + q1 + (((flags >> 3) & 1u) ^ 1u);
    dst[0] = rgb[i0];
    dst[1] = rgb[i1];
    dst[2] = rgb[i2];
    dst[3] = rgb[i3];
    dst -= width;
    if (rdst) {
      rdst[0] = static_cast<std::uint16_t>(colours[i0]);
      rdst[1] = static_cast<std::uint16_t>(colours[i1]);
      rdst[2] = static_cast<std::uint16_t>(colours[i2]);
      rdst[3] = static_cast<std::uint16_t>(colours[i3]);
      rdst -= width;
    }
  }
}

// One pixel at DIB coordinates (x from the left, dib_y from the bottom).
void MsVideo1::Put(std::uint32_t x, std::uint32_t dib_y, std::uint32_t value) {
  if (x >= width_ || dib_y >= height_) return;
  const std::size_t at = static_cast<std::size_t>(height_ - 1 - dib_y) * width_ + x;
  if (raw_) raw_[at] = static_cast<std::uint16_t>(value);
  frame_[at] = bits_ == 8 ? palette_[value & 0xFFu] : Widen(value);
}

bool MsVideo1::Decode(const std::uint8_t* data, std::size_t size, char* why, std::size_t why_n) {
  if (!frame_) {
    if (why != nullptr && why_n > 0) std::snprintf(why, why_n, "Decode before Init");
    return false;
  }
  const BlockDecodeCtx ctx = {bits_, palette_, SelectWiden8()};
  const std::uint8_t* p = data;
  const std::uint8_t* end = data + size;
  const std::uint32_t blocks_wide = (width_ + 3) / 4, blocks_high = (height_ + 3) / 4;
  std::uint32_t skip = 0;

  for (std::uint32_t by = 0; by < blocks_high; ++by) {
    const std::uint32_t y0 = by * 4;
    const bool full_h = y0 + 4 <= height_;
    std::uint32_t* row_frame = frame_ + static_cast<std::size_t>(height_ - 1 - y0) * width_;
    std::uint16_t* row_raw = raw_ ? (raw_ + static_cast<std::size_t>(height_ - 1 - y0) * width_) : nullptr;
    for (std::uint32_t bx = 0; bx < blocks_wide; ++bx) {
      if (skip) {
        --skip;
        continue;
      }
      if (end - p < 2) return true;  // the frame ends early: the rest keeps the previous frame
      const std::uint32_t a = p[0], b = p[1];
      p += 2;
      if ((b & 0xFC) == 0x84) {
        skip = ((b - 0x84) << 8) + a;  // this block and skip - 1 more
        if (skip) --skip;
        continue;
      }
      const std::uint32_t x0 = bx * 4;
      const bool interior = full_h && (x0 + 4 <= width_);
      std::uint32_t flags = (b << 8) | a;
      std::uint32_t colours[8];
      std::uint32_t rgb[8];
      unsigned n_colours = 0;
      if (!ReadBlockColours(ctx, p, end, b, colours, rgb, &n_colours)) {
        if (why != nullptr && why_n > 0) std::snprintf(why, why_n, "the frame ends inside a block's colours");
        return false;
      }
      if (n_colours == 1) {
        const std::uint32_t c = bits_ == 8 ? a : flags;
        if (interior) {
          const std::uint32_t px = bits_ == 8 ? palette_[c & 0xFFu] : Widen(c);
          FillSolidInterior(row_frame + x0, row_raw ? (row_raw + x0) : nullptr, width_, c, px);
        } else {
          for (std::uint32_t dy = 0; dy < 4; ++dy) {
            for (std::uint32_t dx = 0; dx < 4; ++dx) Put(x0 + dx, y0 + dy, c);
          }
        }
        continue;
      }
      if (interior) {
        FillIndexedInterior(row_frame + x0, row_raw ? (row_raw + x0) : nullptr, width_, flags, colours, rgb, n_colours);
      } else {
        for (std::uint32_t dy = 0; dy < 4; ++dy) {
          for (std::uint32_t dx = 0; dx < 4; ++dx, flags >>= 1) {
            const unsigned pair = n_colours == 8 ? ((dy & 2u) << 1) + (dx & 2u) : 0u;
            Put(x0 + dx, y0 + dy, colours[pair + ((flags & 1u) ^ 1u)]);
          }
        }
      }
    }
  }
  return true;
}

}  // namespace video
