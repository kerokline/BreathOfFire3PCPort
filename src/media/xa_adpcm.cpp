#include "media/xa_adpcm.h"

#include "common/simd.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#endif
#if BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace media {

namespace {

// The SPU's first four filter pairs.
constexpr int kFilter[4][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}};

inline int SignedNibble(int nib) {
  return (nib ^ 8) - 8;
}

inline std::int32_t Clamp16(std::int32_t v) {
  return v < -32768 ? -32768 : (v > 32767 ? 32767 : v);
}

inline void DecodeFilter0UnitScalar(const std::uint8_t* words, int bit_off, int shift, std::int16_t* dst) {
  const int byte_off = bit_off >> 3;
  const bool high = (bit_off & 4) != 0;
  const std::uint8_t* at = words + byte_off;
  for (int j = 0; j < 28; ++j) {
    const int b = at[4 * j];
    const int n = SignedNibble(high ? (b >> 4) : (b & 0x0F));
    dst[j] = static_cast<std::int16_t>((n * 4096) >> shift);
  }
}

inline void DecodeIirUnitScalar(const std::uint8_t* words, int col, bool high, int shift, int k0, int k1,
                                std::int32_t& s1, std::int32_t& s2, std::int16_t* dst) {
  const std::uint8_t* at = words + col;
  for (int j = 0; j < 28; ++j) {
    const int b = at[4 * j];
    const int n = SignedNibble(high ? (b >> 4) : (b & 0x0F));
    const std::int32_t v = Clamp16(((n * 4096) >> shift) + ((s1 * k0 + s2 * k1) >> 6));
    dst[j] = static_cast<std::int16_t>(v);
    s2 = s1;
    s1 = v;
  }
}

inline void DecodeStereoPairedIir(const std::uint8_t* words, int col, int shift_l, int k0_l, int k1_l, int shift_r,
                                  int k0_r, int k1_r, std::int32_t& s1_l, std::int32_t& s2_l, std::int32_t& s1_r,
                                  std::int32_t& s2_r, std::int16_t* dst_l, std::int16_t* dst_r) {
  const std::uint8_t* at = words + col;
  for (int j = 0; j < 28; ++j) {
    const int b = at[4 * j];
    const int nl = SignedNibble(b & 0x0F);
    const int nr = SignedNibble(b >> 4);
    const std::int32_t vl = Clamp16(((nl * 4096) >> shift_l) + ((s1_l * k0_l + s2_l * k1_l) >> 6));
    const std::int32_t vr = Clamp16(((nr * 4096) >> shift_r) + ((s1_r * k0_r + s2_r * k1_r) >> 6));
    dst_l[j] = static_cast<std::int16_t>(vl);
    dst_r[j] = static_cast<std::int16_t>(vr);
    s2_l = s1_l;
    s1_l = vl;
    s2_r = s1_r;
    s1_r = vr;
  }
}

#if BOF3_SIMD_X86

BOF3_SIMD_TARGET("sse2")
inline __m128i ExtractFilter0Sse2(__m128i w, __m128i vbit, __m128i vshift) {
  const __m128i shifted = _mm_srl_epi32(w, vbit);
  const __m128i sign = _mm_srai_epi32(_mm_slli_epi32(shifted, 28), 16);
  return _mm_sra_epi32(sign, vshift);
}

BOF3_SIMD_TARGET("sse2")
void DecodeFilter0UnitSse2(const std::uint8_t* words, int bit_off, int shift, std::int16_t* dst) {
  const __m128i vbit = _mm_cvtsi32_si128(bit_off);
  const __m128i vshift = _mm_cvtsi32_si128(shift);
  const __m128i v0 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 0)), vbit, vshift);
  const __m128i v1 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 16)), vbit, vshift);
  const __m128i v2 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 32)), vbit, vshift);
  const __m128i v3 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 48)), vbit, vshift);
  const __m128i v4 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 64)), vbit, vshift);
  const __m128i v5 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 80)), vbit, vshift);
  const __m128i v6 = ExtractFilter0Sse2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 96)), vbit, vshift);
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 0), _mm_packs_epi32(v0, v1));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 8), _mm_packs_epi32(v2, v3));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 16), _mm_packs_epi32(v4, v5));
  _mm_storel_epi64(reinterpret_cast<__m128i*>(dst + 24), _mm_packs_epi32(v6, v6));
}

BOF3_SIMD_TARGET("sse2")
void DecodeFilter0StereoSse2(const std::uint8_t* words, int col, int shift_l, int shift_r, std::int16_t* dst_l,
                             std::int16_t* dst_r) {
  const __m128i vbit_l = _mm_cvtsi32_si128(8 * col);
  const __m128i vbit_r = _mm_cvtsi32_si128(8 * col + 4);
  const __m128i vsh_l = _mm_cvtsi32_si128(shift_l);
  const __m128i vsh_r = _mm_cvtsi32_si128(shift_r);
  const __m128i w0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 0));
  const __m128i w1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 16));
  const __m128i w2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 32));
  const __m128i w3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 48));
  const __m128i w4 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 64));
  const __m128i w5 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 80));
  const __m128i w6 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 96));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_l + 0),
                   _mm_packs_epi32(ExtractFilter0Sse2(w0, vbit_l, vsh_l), ExtractFilter0Sse2(w1, vbit_l, vsh_l)));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_l + 8),
                   _mm_packs_epi32(ExtractFilter0Sse2(w2, vbit_l, vsh_l), ExtractFilter0Sse2(w3, vbit_l, vsh_l)));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_l + 16),
                   _mm_packs_epi32(ExtractFilter0Sse2(w4, vbit_l, vsh_l), ExtractFilter0Sse2(w5, vbit_l, vsh_l)));
  _mm_storel_epi64(reinterpret_cast<__m128i*>(dst_l + 24),
                   _mm_packs_epi32(ExtractFilter0Sse2(w6, vbit_l, vsh_l), _mm_setzero_si128()));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_r + 0),
                   _mm_packs_epi32(ExtractFilter0Sse2(w0, vbit_r, vsh_r), ExtractFilter0Sse2(w1, vbit_r, vsh_r)));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_r + 8),
                   _mm_packs_epi32(ExtractFilter0Sse2(w2, vbit_r, vsh_r), ExtractFilter0Sse2(w3, vbit_r, vsh_r)));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_r + 16),
                   _mm_packs_epi32(ExtractFilter0Sse2(w4, vbit_r, vsh_r), ExtractFilter0Sse2(w5, vbit_r, vsh_r)));
  _mm_storel_epi64(reinterpret_cast<__m128i*>(dst_r + 24),
                   _mm_packs_epi32(ExtractFilter0Sse2(w6, vbit_r, vsh_r), _mm_setzero_si128()));
}

BOF3_SIMD_TARGET("avx2")
inline __m256i ExtractFilter0Avx2(__m256i w, __m128i vbit, __m128i vshift) {
  const __m256i shifted = _mm256_srl_epi32(w, vbit);
  const __m256i sign = _mm256_srai_epi32(_mm256_slli_epi32(shifted, 28), 16);
  return _mm256_sra_epi32(sign, vshift);
}

BOF3_SIMD_TARGET("avx2")
inline __m128i ExtractFilter0TailAvx2(__m128i w, __m128i vbit, __m128i vshift) {
  const __m128i shifted = _mm_srl_epi32(w, vbit);
  const __m128i sign = _mm_srai_epi32(_mm_slli_epi32(shifted, 28), 16);
  return _mm_sra_epi32(sign, vshift);
}

BOF3_SIMD_TARGET("avx2")
void DecodeFilter0UnitAvx2(const std::uint8_t* words, int bit_off, int shift, std::int16_t* dst) {
  const __m128i vbit = _mm_cvtsi32_si128(bit_off);
  const __m128i vshift = _mm_cvtsi32_si128(shift);
  const __m256i v0 = ExtractFilter0Avx2(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(words + 0)), vbit, vshift);
  const __m256i v1 = ExtractFilter0Avx2(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(words + 32)), vbit, vshift);
  const __m256i v2 = ExtractFilter0Avx2(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(words + 64)), vbit, vshift);
  const __m128i v3 =
      ExtractFilter0TailAvx2(_mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 96)), vbit, vshift);
  _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst + 0), _mm256_permute4x64_epi64(_mm256_packs_epi32(v0, v1), 0xD8));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + 16),
                   _mm_packs_epi32(_mm256_castsi256_si128(v2), _mm256_extracti128_si256(v2, 1)));
  _mm_storel_epi64(reinterpret_cast<__m128i*>(dst + 24), _mm_packs_epi32(v3, v3));
}

BOF3_SIMD_TARGET("avx2")
void DecodeFilter0StereoAvx2(const std::uint8_t* words, int col, int shift_l, int shift_r, std::int16_t* dst_l,
                             std::int16_t* dst_r) {
  const __m128i vbit_l = _mm_cvtsi32_si128(8 * col);
  const __m128i vbit_r = _mm_cvtsi32_si128(8 * col + 4);
  const __m128i vsh_l = _mm_cvtsi32_si128(shift_l);
  const __m128i vsh_r = _mm_cvtsi32_si128(shift_r);
  const __m256i w0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(words + 0));
  const __m256i w1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(words + 32));
  const __m256i w2 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(words + 64));
  const __m128i w3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(words + 96));

  const __m256i l0 = ExtractFilter0Avx2(w0, vbit_l, vsh_l);
  const __m256i l1 = ExtractFilter0Avx2(w1, vbit_l, vsh_l);
  const __m256i l2 = ExtractFilter0Avx2(w2, vbit_l, vsh_l);
  const __m128i l3 = ExtractFilter0TailAvx2(w3, vbit_l, vsh_l);
  _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst_l + 0),
                      _mm256_permute4x64_epi64(_mm256_packs_epi32(l0, l1), 0xD8));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_l + 16),
                   _mm_packs_epi32(_mm256_castsi256_si128(l2), _mm256_extracti128_si256(l2, 1)));
  _mm_storel_epi64(reinterpret_cast<__m128i*>(dst_l + 24), _mm_packs_epi32(l3, l3));

  const __m256i r0 = ExtractFilter0Avx2(w0, vbit_r, vsh_r);
  const __m256i r1 = ExtractFilter0Avx2(w1, vbit_r, vsh_r);
  const __m256i r2 = ExtractFilter0Avx2(w2, vbit_r, vsh_r);
  const __m128i r3 = ExtractFilter0TailAvx2(w3, vbit_r, vsh_r);
  _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst_r + 0),
                      _mm256_permute4x64_epi64(_mm256_packs_epi32(r0, r1), 0xD8));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(dst_r + 16),
                   _mm_packs_epi32(_mm256_castsi256_si128(r2), _mm256_extracti128_si256(r2, 1)));
  _mm_storel_epi64(reinterpret_cast<__m128i*>(dst_r + 24), _mm_packs_epi32(r3, r3));
}

#endif  // BOF3_SIMD_X86

#if BOF3_SIMD_ARM64

inline int16x4_t ExtractFilter0Neon(uint32x4_t w, int32x4_t vbit, int32x4_t vshift) {
  const uint32x4_t shifted = vshlq_u32(w, vbit);
  const int32x4_t sign = vshrq_n_s32(vshlq_n_s32(vreinterpretq_s32_u32(shifted), 28), 16);
  return vmovn_s32(vshlq_s32(sign, vshift));
}

void DecodeFilter0UnitNeon(const std::uint8_t* words, int bit_off, int shift, std::int16_t* dst) {
  const int32x4_t vbit = vdupq_n_s32(-bit_off);
  const int32x4_t vshift = vdupq_n_s32(-shift);
  vst1q_s16(
      dst + 0,
      vcombine_s16(ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 0)), vbit, vshift),
                   ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 16)), vbit, vshift)));
  vst1q_s16(
      dst + 8,
      vcombine_s16(ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 32)), vbit, vshift),
                   ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 48)), vbit, vshift)));
  vst1q_s16(
      dst + 16,
      vcombine_s16(ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 64)), vbit, vshift),
                   ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 80)), vbit, vshift)));
  vst1_s16(dst + 24, ExtractFilter0Neon(vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 96)), vbit, vshift));
}

void DecodeFilter0StereoNeon(const std::uint8_t* words, int col, int shift_l, int shift_r, std::int16_t* dst_l,
                             std::int16_t* dst_r) {
  const int32x4_t vbit_l = vdupq_n_s32(-8 * col);
  const int32x4_t vbit_r = vdupq_n_s32(-(8 * col + 4));
  const int32x4_t vsh_l = vdupq_n_s32(-shift_l);
  const int32x4_t vsh_r = vdupq_n_s32(-shift_r);
  const uint32x4_t w0 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 0));
  const uint32x4_t w1 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 16));
  const uint32x4_t w2 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 32));
  const uint32x4_t w3 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 48));
  const uint32x4_t w4 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 64));
  const uint32x4_t w5 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 80));
  const uint32x4_t w6 = vld1q_u32(reinterpret_cast<const std::uint32_t*>(words + 96));
  vst1q_s16(dst_l + 0, vcombine_s16(ExtractFilter0Neon(w0, vbit_l, vsh_l), ExtractFilter0Neon(w1, vbit_l, vsh_l)));
  vst1q_s16(dst_l + 8, vcombine_s16(ExtractFilter0Neon(w2, vbit_l, vsh_l), ExtractFilter0Neon(w3, vbit_l, vsh_l)));
  vst1q_s16(dst_l + 16, vcombine_s16(ExtractFilter0Neon(w4, vbit_l, vsh_l), ExtractFilter0Neon(w5, vbit_l, vsh_l)));
  vst1_s16(dst_l + 24, ExtractFilter0Neon(w6, vbit_l, vsh_l));
  vst1q_s16(dst_r + 0, vcombine_s16(ExtractFilter0Neon(w0, vbit_r, vsh_r), ExtractFilter0Neon(w1, vbit_r, vsh_r)));
  vst1q_s16(dst_r + 8, vcombine_s16(ExtractFilter0Neon(w2, vbit_r, vsh_r), ExtractFilter0Neon(w3, vbit_r, vsh_r)));
  vst1q_s16(dst_r + 16, vcombine_s16(ExtractFilter0Neon(w4, vbit_r, vsh_r), ExtractFilter0Neon(w5, vbit_r, vsh_r)));
  vst1_s16(dst_r + 24, ExtractFilter0Neon(w6, vbit_r, vsh_r));
}

#endif  // BOF3_SIMD_ARM64

inline void DecodeFilter0Unit(const std::uint8_t* words, int bit_off, int shift, std::int16_t* dst,
                              bof3::simd::Isa isa) {
#if BOF3_SIMD_ARM64
  if (isa == bof3::simd::Isa::Neon) {
    DecodeFilter0UnitNeon(words, bit_off, shift, dst);
    return;
  }
#elif BOF3_SIMD_X86
  if (isa >= bof3::simd::Isa::Avx2) {
    DecodeFilter0UnitAvx2(words, bit_off, shift, dst);
    return;
  }
  if (isa >= bof3::simd::Isa::Sse2) {
    DecodeFilter0UnitSse2(words, bit_off, shift, dst);
    return;
  }
#else
  (void)isa;
#endif
  DecodeFilter0UnitScalar(words, bit_off, shift, dst);
}

inline void DecodeFilter0Stereo(const std::uint8_t* words, int col, int shift_l, int shift_r, std::int16_t* dst_l,
                                std::int16_t* dst_r, bof3::simd::Isa isa) {
#if BOF3_SIMD_ARM64
  if (isa == bof3::simd::Isa::Neon) {
    DecodeFilter0StereoNeon(words, col, shift_l, shift_r, dst_l, dst_r);
    return;
  }
#elif BOF3_SIMD_X86
  if (isa >= bof3::simd::Isa::Avx2) {
    DecodeFilter0StereoAvx2(words, col, shift_l, shift_r, dst_l, dst_r);
    return;
  }
  if (isa >= bof3::simd::Isa::Sse2) {
    DecodeFilter0StereoSse2(words, col, shift_l, shift_r, dst_l, dst_r);
    return;
  }
#else
  (void)isa;
#endif
  DecodeFilter0UnitScalar(words, 8 * col, shift_l, dst_l);
  DecodeFilter0UnitScalar(words, 8 * col + 4, shift_r, dst_r);
}

std::size_t DecodeStereoGroup(const std::uint8_t* group, XaHistory& h, std::int16_t* left, std::int16_t* right,
                              bof3::simd::Isa isa) {
  const std::uint8_t* words = group + 16;
  std::int32_t s1_l = h.s1[0], s2_l = h.s2[0];
  std::int32_t s1_r = h.s1[1], s2_r = h.s2[1];
  for (int u = 0; u < 8; u += 2) {
    const int col = u >> 1;
    const std::size_t off = static_cast<std::size_t>(col) * 28;
    std::int16_t* dst_l = left + off;
    std::int16_t* dst_r = right + off;
    const int param_l = group[4 + u];
    const int param_r = group[4 + u + 1];
    const int shift_l = param_l & 0x0F;
    const int shift_r = param_r & 0x0F;
    const int filt_l = (param_l >> 4) & 3;
    const int filt_r = (param_r >> 4) & 3;
    if (filt_l == 0 && filt_r == 0) {
      DecodeFilter0Stereo(words, col, shift_l, shift_r, dst_l, dst_r, isa);
      s1_l = dst_l[27];
      s2_l = dst_l[26];
      s1_r = dst_r[27];
      s2_r = dst_r[26];
    } else if (filt_l == 0) {
      DecodeFilter0Unit(words, 8 * col, shift_l, dst_l, isa);
      s1_l = dst_l[27];
      s2_l = dst_l[26];
      DecodeIirUnitScalar(words, col, true, shift_r, kFilter[filt_r][0], kFilter[filt_r][1], s1_r, s2_r, dst_r);
    } else if (filt_r == 0) {
      DecodeIirUnitScalar(words, col, false, shift_l, kFilter[filt_l][0], kFilter[filt_l][1], s1_l, s2_l, dst_l);
      DecodeFilter0Unit(words, 8 * col + 4, shift_r, dst_r, isa);
      s1_r = dst_r[27];
      s2_r = dst_r[26];
    } else {
      DecodeStereoPairedIir(words, col, shift_l, kFilter[filt_l][0], kFilter[filt_l][1], shift_r, kFilter[filt_r][0],
                            kFilter[filt_r][1], s1_l, s2_l, s1_r, s2_r, dst_l, dst_r);
    }
  }
  h.s1[0] = s1_l;
  h.s2[0] = s2_l;
  h.s1[1] = s1_r;
  h.s2[1] = s2_r;
  return kXaStereoSamples;
}

std::size_t DecodeMonoGroup(const std::uint8_t* group, XaHistory& h, std::int16_t* left, bof3::simd::Isa isa) {
  const std::uint8_t* words = group + 16;
  std::int32_t s1 = h.s1[0];
  std::int32_t s2 = h.s2[0];
  for (int u = 0; u < 8; ++u) {
    std::int16_t* dst = left + static_cast<std::size_t>(u) * 28;
    const int param = group[4 + u];
    const int shift = param & 0x0F;
    const int filt = (param >> 4) & 3;
    const int col = u >> 1;
    const bool high = (u & 1) != 0;
    if (filt == 0) {
      DecodeFilter0Unit(words, 8 * col + (high ? 4 : 0), shift, dst, isa);
      s1 = dst[27];
      s2 = dst[26];
    } else {
      DecodeIirUnitScalar(words, col, high, shift, kFilter[filt][0], kFilter[filt][1], s1, s2, dst);
    }
  }
  h.s1[0] = s1;
  h.s2[0] = s2;
  return kXaMonoSamples;
}

}  // namespace

std::size_t XaDecodeGroup(const std::uint8_t* group, bool stereo, XaHistory& h, std::int16_t* left,
                          std::int16_t* right) {
  const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
  return stereo ? DecodeStereoGroup(group, h, left, right, isa) : DecodeMonoGroup(group, h, left, isa);
}

}  // namespace media
