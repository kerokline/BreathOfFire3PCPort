// See cinepak.h.
#include "video/cinepak.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/endian.h"
#include "common/simd.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#endif
#if BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace video {
namespace {

std::uint32_t Be16(const std::uint8_t* p) { return bof3::endian::LoadBe16(p); }
std::uint32_t Be24(const std::uint8_t* p) { return (std::uint32_t{p[0]} << 16) | (std::uint32_t{p[1]} << 8) | p[2]; }
std::uint32_t Be32(const std::uint8_t* p) { return bof3::endian::LoadBe32(p); }

std::uint32_t Clip(int v) { return v < 0 ? 0u : v > 255 ? 255u : static_cast<std::uint32_t>(v); }

void Fail(char* why, std::size_t why_n, const char* what) {
    if (why != nullptr && why_n > 0) std::snprintf(why, why_n, "%s", what);
}

// Exact truncating division by 2 for signed integers: (u + ((u >> 31) & 1)) >> 1.
inline int TruncDiv2(int u) {
  return (u + ((u >> 31) & 1)) >> 1;
}

inline void StoreCodebookEntryScalar(std::uint32_t out[4], const std::uint8_t* p, int r_off, int g_off, int b_off) {
  for (unsigned k = 0; k < 4; ++k) {
    const int y = p[k];
    out[k] = (Clip(y + r_off) << 16) | (Clip(y + g_off) << 8) | Clip(y + b_off);
  }
}

inline void StoreV4InteriorScalar(std::uint32_t* dst, std::uint32_t stride, const std::uint32_t* e0,
                                  const std::uint32_t* e1, const std::uint32_t* e2, const std::uint32_t* e3) {
  dst[0] = e0[0];
  dst[1] = e0[1];
  dst[2] = e1[0];
  dst[3] = e1[1];
  dst += stride;
  dst[0] = e0[2];
  dst[1] = e0[3];
  dst[2] = e1[2];
  dst[3] = e1[3];
  dst += stride;
  dst[0] = e2[0];
  dst[1] = e2[1];
  dst[2] = e3[0];
  dst[3] = e3[1];
  dst += stride;
  dst[0] = e2[2];
  dst[1] = e2[3];
  dst[2] = e3[2];
  dst[3] = e3[3];
}

inline void StoreV1InteriorScalar(std::uint32_t* dst, std::uint32_t stride, const std::uint32_t* e) {
  dst[0] = dst[1] = e[0];
  dst[2] = dst[3] = e[1];
  dst += stride;
  dst[0] = dst[1] = e[0];
  dst[2] = dst[3] = e[1];
  dst += stride;
  dst[0] = dst[1] = e[2];
  dst[2] = dst[3] = e[3];
  dst += stride;
  dst[0] = dst[1] = e[2];
  dst[2] = dst[3] = e[3];
}

#if BOF3_SIMD_X86

BOF3_SIMD_TARGET("sse2")
void ReadCodebookColourSse2(unsigned id, std::uint32_t (*book)[4], const std::uint8_t* data, std::size_t size) {
  const bool partial = (id & 1u) != 0;
  const std::uint8_t* p = data;
  const std::uint8_t* end = data + size;
  const __m128i zero = _mm_setzero_si128();
  std::uint32_t mask = 0;
  for (unsigned i = 0; i < 256; ++i) {
    if (partial && (i & 31u) == 0) {
      if (end - p < 4) return;
      mask = Be32(p);
      p += 4;
    }
    if (partial && !(mask & (0x80000000u >> (i & 31u)))) continue;
    if (static_cast<std::size_t>(end - p) < 6) return;
    const int u = static_cast<std::int8_t>(p[4]);
    const int v = static_cast<std::int8_t>(p[5]);
    const auto r_off = static_cast<std::int16_t>(2 * v);
    const auto g_off = static_cast<std::int16_t>(-TruncDiv2(u) - v);
    const auto b_off = static_cast<std::int16_t>(2 * u);
    std::uint32_t y4 = 0;
    std::memcpy(&y4, p, 4);
    const __m128i y16 = _mm_unpacklo_epi8(_mm_cvtsi32_si128(static_cast<int>(y4)), zero);
    const __m128i r8 = _mm_packus_epi16(_mm_add_epi16(y16, _mm_set1_epi16(r_off)), zero);
    const __m128i g8 = _mm_packus_epi16(_mm_add_epi16(y16, _mm_set1_epi16(g_off)), zero);
    const __m128i b8 = _mm_packus_epi16(_mm_add_epi16(y16, _mm_set1_epi16(b_off)), zero);
    const __m128i bg = _mm_unpacklo_epi8(b8, g8);
    const __m128i r0 = _mm_unpacklo_epi8(r8, zero);
    _mm_storeu_si128(reinterpret_cast<__m128i*>(book[i]), _mm_unpacklo_epi16(bg, r0));
    p += 6;
  }
}

BOF3_SIMD_TARGET("sse2")
inline void StoreV4InteriorSse2(std::uint32_t* dst, std::uint32_t stride, const std::uint32_t* e0,
                                const std::uint32_t* e1, const std::uint32_t* e2, const std::uint32_t* e3) {
  const __m128i q0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(e0));
  const __m128i q1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(e1));
  const __m128i q2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(e2));
  const __m128i q3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(e3));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpacklo_epi64(q0, q1));
  dst += stride;
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpackhi_epi64(q0, q1));
  dst += stride;
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpacklo_epi64(q2, q3));
  dst += stride;
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), _mm_unpackhi_epi64(q2, q3));
}

BOF3_SIMD_TARGET("sse2")
inline void StoreV1InteriorSse2(std::uint32_t* dst, std::uint32_t stride, const std::uint32_t* e) {
  const __m128i q = _mm_loadu_si128(reinterpret_cast<const __m128i*>(e));
  const __m128i lo = _mm_unpacklo_epi32(q, q);
  const __m128i hi = _mm_unpackhi_epi32(q, q);
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), lo);
  dst += stride;
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), lo);
  dst += stride;
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), hi);
  dst += stride;
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst), hi);
}

#endif  // BOF3_SIMD_X86

#if BOF3_SIMD_ARM64

void ReadCodebookColourNeon(unsigned id, std::uint32_t (*book)[4], const std::uint8_t* data, std::size_t size) {
  const bool partial = (id & 1u) != 0;
  const std::uint8_t* p = data;
  const std::uint8_t* end = data + size;
  std::uint32_t mask = 0;
  for (unsigned i = 0; i < 256; ++i) {
    if (partial && (i & 31u) == 0) {
      if (end - p < 4) return;
      mask = Be32(p);
      p += 4;
    }
    if (partial && !(mask & (0x80000000u >> (i & 31u)))) continue;
    if (static_cast<std::size_t>(end - p) < 6) return;
    const int u = static_cast<std::int8_t>(p[4]);
    const int v = static_cast<std::int8_t>(p[5]);
    const auto r_off = static_cast<std::int16_t>(2 * v);
    const auto g_off = static_cast<std::int16_t>(-TruncDiv2(u) - v);
    const auto b_off = static_cast<std::int16_t>(2 * u);
    std::uint8_t ybuf[8] = {p[0], p[1], p[2], p[3], 0, 0, 0, 0};
    const int16x8_t y16 = vreinterpretq_s16_u16(vmovl_u8(vld1_u8(ybuf)));
    const uint8x8_t r8 = vqmovun_s16(vaddq_s16(y16, vdupq_n_s16(r_off)));
    const uint8x8_t g8 = vqmovun_s16(vaddq_s16(y16, vdupq_n_s16(g_off)));
    const uint8x8_t b8 = vqmovun_s16(vaddq_s16(y16, vdupq_n_s16(b_off)));
    const uint32x4_t r32 = vmovl_u16(vget_low_u16(vmovl_u8(r8)));
    const uint32x4_t g32 = vmovl_u16(vget_low_u16(vmovl_u8(g8)));
    const uint32x4_t b32 = vmovl_u16(vget_low_u16(vmovl_u8(b8)));
    vst1q_u32(book[i], vorrq_u32(vorrq_u32(vshlq_n_u32(r32, 16), vshlq_n_u32(g32, 8)), b32));
    p += 6;
  }
}

inline void StoreV4InteriorNeon(std::uint32_t* dst, std::uint32_t stride, const std::uint32_t* e0,
                                const std::uint32_t* e1, const std::uint32_t* e2, const std::uint32_t* e3) {
  const uint32x4_t q0 = vld1q_u32(e0);
  const uint32x4_t q1 = vld1q_u32(e1);
  const uint32x4_t q2 = vld1q_u32(e2);
  const uint32x4_t q3 = vld1q_u32(e3);
  vst1q_u32(dst, vcombine_u32(vget_low_u32(q0), vget_low_u32(q1)));
  dst += stride;
  vst1q_u32(dst, vcombine_u32(vget_high_u32(q0), vget_high_u32(q1)));
  dst += stride;
  vst1q_u32(dst, vcombine_u32(vget_low_u32(q2), vget_low_u32(q3)));
  dst += stride;
  vst1q_u32(dst, vcombine_u32(vget_high_u32(q2), vget_high_u32(q3)));
}

inline void StoreV1InteriorNeon(std::uint32_t* dst, std::uint32_t stride, const std::uint32_t* e) {
  const uint32x4_t q = vld1q_u32(e);
  const uint32x4_t lo = vzip1q_u32(q, q);
  const uint32x4_t hi = vzip2q_u32(q, q);
  vst1q_u32(dst, lo);
  dst += stride;
  vst1q_u32(dst, lo);
  dst += stride;
  vst1q_u32(dst, hi);
  dst += stride;
  vst1q_u32(dst, hi);
}

#endif  // BOF3_SIMD_ARM64

using StoreV4Fn = void (*)(std::uint32_t*, std::uint32_t, const std::uint32_t*, const std::uint32_t*,
                           const std::uint32_t*, const std::uint32_t*);
using StoreV1Fn = void (*)(std::uint32_t*, std::uint32_t, const std::uint32_t*);

}  // namespace

Cinepak::Cinepak() = default;

Cinepak::~Cinepak() {
    std::free(frame_);
    std::free(strips_);
}

bool Cinepak::Init(std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0 || width > 4096 || height > 4096) return false;
    std::free(frame_);
    std::free(strips_);
    frame_ = static_cast<std::uint32_t*>(std::calloc(static_cast<std::size_t>(width) * height, sizeof(std::uint32_t)));
    strips_ = static_cast<Strip*>(std::calloc(kMaxStrips, sizeof(Strip)));
    if (!frame_ || !strips_) {
        std::free(frame_);
        std::free(strips_);
        frame_ = nullptr;
        strips_ = nullptr;
        return false;
    }
    width_ = width;
    height_ = height;
    return true;
}

bool Cinepak::Decode(const std::uint8_t* data, std::size_t size, char* why, std::size_t why_n) {
    if (!frame_) {
        Fail(why, why_n, "Decode before Init");
        return false;
    }
    if (size < 10) {
        Fail(why, why_n, "a frame shorter than its 10-byte header");
        return false;
    }
    const unsigned flags = data[0];
    const std::uint32_t length = Be24(data + 1);
    const std::uint32_t strips = Be16(data + 8);
    const std::uint8_t* end = data + (length < size && length >= 10 ? length : size);
    const std::uint8_t* p = data + 10;
    if (strips > kMaxStrips) {
        Fail(why, why_n, "more than 32 strips in a frame");
        return false;
    }
    std::uint32_t bottom = 0;
    for (unsigned i = 0; i < strips; ++i) {
        if (end - p < 12) {
            Fail(why, why_n, "a strip header past the frame's end");
            return false;
        }
        const unsigned id = p[0];
        std::uint32_t strip_size = Be24(p + 1);
        const std::uint32_t raw_top = Be16(p + 4);
        const std::uint32_t y1 = Be16(p + 8);
        const std::uint32_t top = raw_top == 0 ? bottom : raw_top;   // 0: "under the previous strip"; y1 is then the height
        std::uint32_t strip_bottom = raw_top == 0 ? top + y1 : y1;
        if (strip_bottom < top) strip_bottom = top;
        if (strip_bottom > height_) strip_bottom = height_;
        if (id != 0x10 && id != 0x11) {
            if (why != nullptr && why_n > 0)
                std::snprintf(why, why_n, "strip %u has id 0x%02X, not 0x10 or 0x11", i, id);
            return false;
        }
        if (strip_size < 12) {
            Fail(why, why_n, "a strip whose size is under its 12-byte header");
            return false;
        }
        if (static_cast<std::size_t>(end - p) < strip_size) strip_size = static_cast<std::uint32_t>(end - p);
        if (i > 0 && !(flags & 1)) std::memcpy(&strips_[i], &strips_[i - 1], sizeof(Strip));
        if (!DecodeStrip(i, p + 12, strip_size - 12, top, strip_bottom, why, why_n)) return false;
        p += strip_size;
        bottom = strip_bottom;
    }
    return true;
}

bool Cinepak::DecodeStrip(unsigned index, const std::uint8_t* data, std::size_t size, std::uint32_t top, std::uint32_t bottom,
                          char* why, std::size_t why_n) {
    Strip& s = strips_[index];
    const std::uint8_t* end = data + size;
    for (const std::uint8_t* p = data; end - p >= 4;) {
        const unsigned id = p[0];
        std::uint32_t chunk_size = Be24(p + 1);
        if (chunk_size < 4) {
            Fail(why, why_n, "a chunk whose size is under its 4-byte header");
            return false;
        }
        if (static_cast<std::size_t>(end - p) < chunk_size) chunk_size = static_cast<std::uint32_t>(end - p);
        const std::uint8_t* body = p + 4;
        const std::size_t body_size = chunk_size - 4;
        switch (id) {
        case 0x20: case 0x21: case 0x24: case 0x25:
            ReadCodebook(id, s.v4, body, body_size);
            break;
        case 0x22: case 0x23: case 0x26: case 0x27:
            ReadCodebook(id, s.v1, body, body_size);
            break;
        case 0x30: case 0x31: case 0x32:
            return DecodeVectors(id, s, body, body_size, top, bottom, why, why_n);
        default:
            if (why != nullptr && why_n > 0) std::snprintf(why, why_n, "strip %u has a chunk of id 0x%02X", index, id);
            return false;
        }
        p += chunk_size;
    }
    return true;   // a strip of codebooks alone changes no pixel
}

void WriteEdgeV4(std::uint32_t* frame, std::uint32_t width, std::uint32_t height, std::uint32_t x, std::uint32_t y,
                 const std::uint32_t (*v4)[4], const std::uint8_t* idx) {
  const std::uint32_t w = width - x < 4 ? width - x : 4;
  const std::uint32_t h = height - y < 4 ? height - y : 4;
  for (unsigned q = 0; q < 4; ++q) {
    const std::uint32_t* e = v4[idx[q]];
    const std::uint32_t qx = x + (q & 1u) * 2, qy = y + (q >> 1) * 2;
    for (unsigned k = 0; k < 4; ++k) {
      const std::uint32_t px = qx + (k & 1u), py = qy + (k >> 1);
      if (px < x + w && py < y + h) frame[static_cast<std::size_t>(py) * width + px] = e[k];
    }
  }
}

void WriteEdgeV1(std::uint32_t* frame, std::uint32_t width, std::uint32_t height, std::uint32_t x, std::uint32_t y,
                 const std::uint32_t* e) {
  const std::uint32_t w = width - x < 4 ? width - x : 4;
  const std::uint32_t h = height - y < 4 ? height - y : 4;
  for (std::uint32_t dy = 0; dy < h; ++dy) {
    for (std::uint32_t dx = 0; dx < w; ++dx) {
      frame[static_cast<std::size_t>(y + dy) * width + x + dx] = e[(dy >> 1) * 2 + (dx >> 1)];
    }
  }
}

// Codebook chunk ids: bit 0 partial, bit 2 greyscale. The chunk may end
// before 256 entries; the entries it has are taken.
void ReadCodebookScalar(unsigned id, std::uint32_t (*book)[4], const std::uint8_t* data, std::size_t size) {
  const bool partial = (id & 1u) != 0;
  const bool grey = (id & 4u) != 0;
  const std::size_t entry = grey ? 4 : 6;
  const std::uint8_t* p = data;
  const std::uint8_t* end = data + size;
  std::uint32_t mask = 0;
  for (unsigned i = 0; i < 256; ++i) {
    if (partial && (i & 31u) == 0) {
      if (end - p < 4) return;
      mask = Be32(p);
      p += 4;
    }
    if (partial && !(mask & (0x80000000u >> (i & 31u)))) continue;
    if (static_cast<std::size_t>(end - p) < entry) return;
    if (grey) {
      for (unsigned k = 0; k < 4; ++k) book[i][k] = p[k] * 0x010101u;
    } else {
      const int u = static_cast<std::int8_t>(p[4]);
      const int v = static_cast<std::int8_t>(p[5]);
      StoreCodebookEntryScalar(book[i], p, 2 * v, -TruncDiv2(u) - v, 2 * u);
    }
    p += entry;
  }
}

void Cinepak::ReadCodebook(unsigned id, std::uint32_t (*book)[4], const std::uint8_t* data, std::size_t size) {
  if ((id & 4u) == 0) {
    const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) return ReadCodebookColourNeon(id, book, data, size);
#elif BOF3_SIMD_X86
    if (isa >= bof3::simd::Isa::Sse2) return ReadCodebookColourSse2(id, book, data, size);
#else
    (void)isa;
#endif
  }
  ReadCodebookScalar(id, book, data, size);
}

void SelectVectorStores(StoreV4Fn& store_v4, StoreV1Fn& store_v1) {
  store_v4 = StoreV4InteriorScalar;
  store_v1 = StoreV1InteriorScalar;
  const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_ARM64
  if (isa == bof3::simd::Isa::Neon) {
    store_v4 = StoreV4InteriorNeon;
    store_v1 = StoreV1InteriorNeon;
  }
#elif BOF3_SIMD_X86
  if (isa >= bof3::simd::Isa::Sse2) {
    store_v4 = StoreV4InteriorSse2;
    store_v1 = StoreV1InteriorSse2;
  }
#else
  (void)isa;
#endif
}

bool Cinepak::DecodeVectors(unsigned id, const Strip& s, const std::uint8_t* data, std::size_t size, std::uint32_t top,
                            std::uint32_t bottom, char* why, std::size_t why_n) {
  StoreV4Fn store_v4 = nullptr;
  StoreV1Fn store_v1 = nullptr;
  SelectVectorStores(store_v4, store_v1);

  const bool inter = id == 0x31, all_v1 = id == 0x32;
  // The choice bits and the index bytes share one stream: a 32-bit
  // big-endian word of bits is read, from wherever the stream has reached,
  // whenever the previous word's bits are used up.
  const std::uint8_t* p = data;
  const std::uint8_t* end = data + size;
  std::uint32_t word = 0, mask = 0;
  bool short_bits = false;
  auto next_bit = [&]() -> bool {
    if (!mask) {
      if (end - p < 4) {
        short_bits = true;
        return false;
      }
      word = Be32(p);
      p += 4;
      mask = 0x80000000u;
    }
    const bool bit = (word & mask) != 0;
    mask >>= 1;
    return bit;
  };
  for (std::uint32_t y = top; y < bottom; y += 4) {
    const bool full_h = y + 4 <= height_;
    std::uint32_t* row_base = frame_ + static_cast<std::size_t>(y) * width_;
    for (std::uint32_t x = 0; x < width_; x += 4) {
      if (inter && !next_bit()) {
        if (short_bits) {
          Fail(why, why_n, "the vectors chunk ends inside its choice bits");
          return false;
        }
        continue;  // the previous frame's block stays
      }
      const bool v4 = all_v1 ? false : next_bit();
      if (short_bits) {
        Fail(why, why_n, "the vectors chunk ends inside its choice bits");
        return false;
      }
      const bool interior = full_h && (x + 4 <= width_);
      if (v4) {
        if (end - p < 4) {
          Fail(why, why_n, "the vectors chunk ends inside a V4 block's indices");
          return false;
        }
        if (interior) {
          store_v4(row_base + x, width_, s.v4[p[0]], s.v4[p[1]], s.v4[p[2]], s.v4[p[3]]);
        } else {
          WriteEdgeV4(frame_, width_, height_, x, y, s.v4, p);
        }
        p += 4;
      } else {
        if (end - p < 1) {
          Fail(why, why_n, "the vectors chunk ends inside a V1 block's index");
          return false;
        }
        const std::uint32_t* e = s.v1[p[0]];
        if (interior) {
          store_v1(row_base + x, width_, e);
        } else {
          WriteEdgeV1(frame_, width_, height_, x, y, e);
        }
        p += 1;
      }
    }
  }
  return true;
}

}  // namespace video
