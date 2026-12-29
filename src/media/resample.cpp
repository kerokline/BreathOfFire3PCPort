#include "media/resample.h"

#include "common/simd.h"
#include "media/resample_table.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#endif
#if BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace media {

namespace {

constexpr int kTaps = 2 * kResampleHalf;  // 48
constexpr std::int32_t kTapBias = 32768;

struct BiasedTapTable {
  std::int16_t v[kResampleUp][kTaps];
};

// Bias tap[23] and tap[24] by -32768 so all 48 taps fit in int16_t.
// The caller adds (int64_t(s[23]) + int64_t(s[24])) * 32768 after widening.
constexpr BiasedTapTable MakeBiasedTaps() {
  BiasedTapTable t{};
  for (int p = 0; p < kResampleUp; ++p) {
    for (int k = 0; k < kTaps; ++k) {
      const std::int32_t raw = kResampleTaps[p][k] - ((k == 23 || k == 24) ? kTapBias : 0);
      t.v[p][k] = static_cast<std::int16_t>(raw);
    }
  }
  return t;
}

constexpr std::int64_t Abs64(std::int64_t x) {
  return x < 0 ? -x : x;
}

constexpr bool CheckBiasedTaps(const BiasedTapTable& t) {
  constexpr std::int64_t kMaxLane = 2147483647LL;
  for (int p = 0; p < kResampleUp; ++p) {
    for (int k = 0; k < kTaps; ++k) {
      const std::int32_t expected = kResampleTaps[p][k] - ((k == 23 || k == 24) ? kTapBias : 0);
      if (expected < -32768 || expected > 32767) return false;
      if (static_cast<std::int32_t>(t.v[p][k]) != expected) return false;
    }
    // Verify no int32_t lane can overflow for SSE2 (4 pmaddwd lanes) or
    // NEON (4 int16 lanes) even when every input sample is -32768.
    for (int lane = 0; lane < 4; ++lane) {
      std::int64_t sse_sum = 0;
      for (int pair = lane; pair < kTaps / 2; pair += 4) {
        sse_sum += Abs64(t.v[p][2 * pair]) + Abs64(t.v[p][2 * pair + 1]);
      }
      if (sse_sum * 32768LL > kMaxLane) return false;
      std::int64_t neon_sum = 0;
      for (int k = lane; k < kTaps; k += 4) {
        neon_sum += Abs64(t.v[p][k]);
      }
      if (neon_sum * 32768LL > kMaxLane) return false;
    }
  }
  return true;
}

alignas(32) constexpr BiasedTapTable kBiasedTaps = MakeBiasedTaps();
static_assert(CheckBiasedTaps(kBiasedTaps), "biased resampler taps out of int16/int32 bounds");

inline std::int16_t RoundAndClamp(std::int64_t acc) {
  std::int64_t v = (acc + (kResampleOne / 2)) >> 16;
  v = v < -32768 ? -32768 : (v > 32767 ? 32767 : v);
  return static_cast<std::int16_t>(v);
}

inline std::int64_t BiasTerm(const std::int16_t* s) {
  return (static_cast<std::int64_t>(s[23]) + static_cast<std::int64_t>(s[24])) * kTapBias;
}

std::size_t PushBlockScalar(const std::int16_t* in, std::size_t n, std::int16_t* out, std::int16_t* hist,
                            std::uint64_t& in_pos, std::uint64_t& i0, unsigned& phase, unsigned down) {
  std::size_t made = 0;
  for (std::size_t j = 0; j < n; ++j) {
    const std::uint64_t i = in_pos++;
    const std::size_t slot = static_cast<std::size_t>(i & 63);
    hist[slot] = in[j];
    hist[slot + 64] = in[j];
    while (i0 + kResampleHalf <= i) {
      const std::int32_t* taps = kResampleTaps[phase];
      const std::int16_t* s = hist + (static_cast<std::size_t>(i0 + 1 - kResampleHalf) & 63);
      std::int64_t acc = 0;
      for (int t = 0; t < kTaps; ++t) {
        acc += static_cast<std::int64_t>(taps[t]) * s[t];
      }
      out[made++] = RoundAndClamp(acc);
      phase += down;
      if (phase >= kResampleUp) {
        phase -= kResampleUp;
        ++i0;
      }
    }
  }
  return made;
}

#if BOF3_SIMD_X86

BOF3_SIMD_TARGET("sse2")
inline std::int64_t Dot48Sse2(const std::int16_t* s, const std::int16_t* taps) {
  const __m128i m0 = _mm_madd_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 0)),
                                    _mm_load_si128(reinterpret_cast<const __m128i*>(taps + 0)));
  const __m128i m1 = _mm_madd_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 8)),
                                    _mm_load_si128(reinterpret_cast<const __m128i*>(taps + 8)));
  const __m128i m2 = _mm_madd_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 16)),
                                    _mm_load_si128(reinterpret_cast<const __m128i*>(taps + 16)));
  const __m128i m3 = _mm_madd_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 24)),
                                    _mm_load_si128(reinterpret_cast<const __m128i*>(taps + 24)));
  const __m128i m4 = _mm_madd_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 32)),
                                    _mm_load_si128(reinterpret_cast<const __m128i*>(taps + 32)));
  const __m128i m5 = _mm_madd_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 40)),
                                    _mm_load_si128(reinterpret_cast<const __m128i*>(taps + 40)));
  const __m128i acc = _mm_add_epi32(_mm_add_epi32(_mm_add_epi32(m0, m1), _mm_add_epi32(m2, m3)), _mm_add_epi32(m4, m5));
  const __m128i sign = _mm_srai_epi32(acc, 31);
  const __m128i lo = _mm_unpacklo_epi32(acc, sign);
  const __m128i hi = _mm_unpackhi_epi32(acc, sign);
  __m128i sum64 = _mm_add_epi64(lo, hi);
  sum64 = _mm_add_epi64(sum64, _mm_srli_si128(sum64, 8));
#if defined(__x86_64__)
  const std::int64_t sum = _mm_cvtsi128_si64(sum64);
#else
  const std::uint32_t slo = static_cast<std::uint32_t>(_mm_cvtsi128_si32(sum64));
  const std::uint32_t shi = static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_srli_si128(sum64, 4)));
  const std::int64_t sum = static_cast<std::int64_t>((static_cast<std::uint64_t>(shi) << 32) | slo);
#endif
  return sum + BiasTerm(s);
}

BOF3_SIMD_TARGET("sse2")
std::size_t PushBlockSse2(const std::int16_t* in, std::size_t n, std::int16_t* out, std::int16_t* hist,
                          std::uint64_t& in_pos, std::uint64_t& i0, unsigned& phase, unsigned down) {
  std::size_t made = 0;
  for (std::size_t j = 0; j < n; ++j) {
    const std::uint64_t i = in_pos++;
    const std::size_t slot = static_cast<std::size_t>(i & 63);
    hist[slot] = in[j];
    hist[slot + 64] = in[j];
    while (i0 + kResampleHalf <= i) {
      const std::int16_t* s = hist + (static_cast<std::size_t>(i0 + 1 - kResampleHalf) & 63);
      out[made++] = RoundAndClamp(Dot48Sse2(s, kBiasedTaps.v[phase]));
      phase += down;
      if (phase >= kResampleUp) {
        phase -= kResampleUp;
        ++i0;
      }
    }
  }
  return made;
}

BOF3_SIMD_TARGET("avx2")
inline std::int64_t Dot48Avx2(const std::int16_t* s, const std::int16_t* taps) {
  const __m256i m0 = _mm256_madd_epi16(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(s + 0)),
                                       _mm256_load_si256(reinterpret_cast<const __m256i*>(taps + 0)));
  const __m256i m1 = _mm256_madd_epi16(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(s + 16)),
                                       _mm256_load_si256(reinterpret_cast<const __m256i*>(taps + 16)));
  const __m256i m2 = _mm256_madd_epi16(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(s + 32)),
                                       _mm256_load_si256(reinterpret_cast<const __m256i*>(taps + 32)));
  const __m256i acc = _mm256_add_epi32(_mm256_add_epi32(m0, m1), m2);
  const __m256i sign = _mm256_srai_epi32(acc, 31);
  const __m256i lo = _mm256_unpacklo_epi32(acc, sign);
  const __m256i hi = _mm256_unpackhi_epi32(acc, sign);
  const __m256i sum64_256 = _mm256_add_epi64(lo, hi);
  __m128i sum64 = _mm_add_epi64(_mm256_castsi256_si128(sum64_256), _mm256_extracti128_si256(sum64_256, 1));
  sum64 = _mm_add_epi64(sum64, _mm_srli_si128(sum64, 8));
#if defined(__x86_64__)
  const std::int64_t sum = _mm_cvtsi128_si64(sum64);
#else
  const std::uint32_t slo = static_cast<std::uint32_t>(_mm_cvtsi128_si32(sum64));
  const std::uint32_t shi = static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_srli_si128(sum64, 4)));
  const std::int64_t sum = static_cast<std::int64_t>((static_cast<std::uint64_t>(shi) << 32) | slo);
#endif
  return sum + BiasTerm(s);
}

BOF3_SIMD_TARGET("avx2")
std::size_t PushBlockAvx2(const std::int16_t* in, std::size_t n, std::int16_t* out, std::int16_t* hist,
                          std::uint64_t& in_pos, std::uint64_t& i0, unsigned& phase, unsigned down) {
  std::size_t made = 0;
  for (std::size_t j = 0; j < n; ++j) {
    const std::uint64_t i = in_pos++;
    const std::size_t slot = static_cast<std::size_t>(i & 63);
    hist[slot] = in[j];
    hist[slot + 64] = in[j];
    while (i0 + kResampleHalf <= i) {
      const std::int16_t* s = hist + (static_cast<std::size_t>(i0 + 1 - kResampleHalf) & 63);
      out[made++] = RoundAndClamp(Dot48Avx2(s, kBiasedTaps.v[phase]));
      phase += down;
      if (phase >= kResampleUp) {
        phase -= kResampleUp;
        ++i0;
      }
    }
  }
  return made;
}

#endif  // BOF3_SIMD_X86

#if BOF3_SIMD_ARM64

inline std::int64_t Dot48Neon(const std::int16_t* s, const std::int16_t* taps) {
  const int16x8_t s0 = vld1q_s16(s + 0);
  const int16x8_t t0 = vld1q_s16(taps + 0);
  int32x4_t acc0 = vmull_s16(vget_low_s16(s0), vget_low_s16(t0));
  int32x4_t acc1 = vmull_s16(vget_high_s16(s0), vget_high_s16(t0));
  for (int k = 8; k < kTaps; k += 8) {
    const int16x8_t sv = vld1q_s16(s + k);
    const int16x8_t tv = vld1q_s16(taps + k);
    acc0 = vmlal_s16(acc0, vget_low_s16(sv), vget_low_s16(tv));
    acc1 = vmlal_s16(acc1, vget_high_s16(sv), vget_high_s16(tv));
  }
  const int64x2_t sum2 = vaddq_s64(vpaddlq_s32(acc0), vpaddlq_s32(acc1));
  const std::int64_t sum = vgetq_lane_s64(sum2, 0) + vgetq_lane_s64(sum2, 1);
  return sum + BiasTerm(s);
}

std::size_t PushBlockNeon(const std::int16_t* in, std::size_t n, std::int16_t* out, std::int16_t* hist,
                          std::uint64_t& in_pos, std::uint64_t& i0, unsigned& phase, unsigned down) {
  std::size_t made = 0;
  for (std::size_t j = 0; j < n; ++j) {
    const std::uint64_t i = in_pos++;
    const std::size_t slot = static_cast<std::size_t>(i & 63);
    hist[slot] = in[j];
    hist[slot + 64] = in[j];
    while (i0 + kResampleHalf <= i) {
      const std::int16_t* s = hist + (static_cast<std::size_t>(i0 + 1 - kResampleHalf) & 63);
      out[made++] = RoundAndClamp(Dot48Neon(s, kBiasedTaps.v[phase]));
      phase += down;
      if (phase >= kResampleUp) {
        phase -= kResampleUp;
        ++i0;
      }
    }
  }
  return made;
}

#endif  // BOF3_SIMD_ARM64

}  // namespace

bool Resampler::Reset(unsigned down) {
    if (down != 6 && down != 3) return false;
    for (std::int16_t& h : hist_) h = 0;
    in_ = 0;
    i0_ = 0;
    phase_ = 0;
    down_ = down;
    return true;
}

std::size_t Resampler::Push(std::int16_t x, std::int16_t* out) {
  return PushBlock(&x, 1, out);
}

std::size_t Resampler::PushBlock(const std::int16_t* in, std::size_t n, std::int16_t* out) {
  if (n == 0) return 0;
  const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_ARM64
  if (isa == bof3::simd::Isa::Neon) return PushBlockNeon(in, n, out, hist_, in_, i0_, phase_, down_);
#elif BOF3_SIMD_X86
  if (isa >= bof3::simd::Isa::Avx2) return PushBlockAvx2(in, n, out, hist_, in_, i0_, phase_, down_);
  if (isa >= bof3::simd::Isa::Sse2) return PushBlockSse2(in, n, out, hist_, in_, i0_, phase_, down_);
#else
  (void)isa;
#endif
  return PushBlockScalar(in, n, out, hist_, in_, i0_, phase_, down_);
}

}  // namespace media
