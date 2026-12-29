// The SPU model. docs/spu-model.md is the companion: each block below names
// the psx-spx section it follows ("spec: <section>"), and the readings taken
// where the description leaves a choice are listed there as R1, R2, ...
#include "audio/spu.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/simd.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#elif BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__,
              "psx::Spu assumes little-endian layout for SPU RAM byte copies");
#endif

namespace psx {
namespace {

void DefaultAbort(const char* message) { std::fprintf(stderr, "psx::Spu: %s\n", message); }
SpuAbortHook g_abort_hook = DefaultAbort;

[[noreturn]] void Fatal(const char* format, ...) {
    char message[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof message, format, args);
    va_end(args);
    g_abort_hook(message);
    std::abort();
}

inline std::int32_t Clamp16(std::int32_t x) { return x < -0x8000 ? -0x8000 : (x > 0x7FFF ? 0x7FFF : x); }
inline std::int32_t Mul15(std::int32_t a, std::int32_t b) { return Clamp16((a * b) >> 15); }

// spec: SPU ADPCM Pitch, "4-Point Gaussian Interpolation" - the 512 entries
// as listed (hardware data).
constexpr std::int16_t kGauss[512] = {
    -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001, -0x001,
    -0x001, -0x001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0001, 0x0001, 0x0001, 0x0001, 0x0002,
    0x0002, 0x0002, 0x0003, 0x0003, 0x0003, 0x0004, 0x0004, 0x0005, 0x0005, 0x0006, 0x0007, 0x0007, 0x0008, 0x0009,
    0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F, 0x0010, 0x0011, 0x0012, 0x0013, 0x0015, 0x0016, 0x0018,
    0x0019, 0x001B, 0x001C, 0x001E, 0x0020, 0x0021, 0x0023, 0x0025, 0x0027, 0x0029, 0x002C, 0x002E, 0x0030, 0x0033,
    0x0035, 0x0038, 0x003A, 0x003D, 0x0040, 0x0043, 0x0046, 0x0049, 0x004D, 0x0050, 0x0054, 0x0057, 0x005B, 0x005F,
    0x0063, 0x0067, 0x006B, 0x006F, 0x0074, 0x0078, 0x007D, 0x0082, 0x0087, 0x008C, 0x0091, 0x0096, 0x009C, 0x00A1,
    0x00A7, 0x00AD, 0x00B3, 0x00BA, 0x00C0, 0x00C7, 0x00CD, 0x00D4, 0x00DB, 0x00E3, 0x00EA, 0x00F2, 0x00FA, 0x0101,
    0x010A, 0x0112, 0x011B, 0x0123, 0x012C, 0x0135, 0x013F, 0x0148, 0x0152, 0x015C, 0x0166, 0x0171, 0x017B, 0x0186,
    0x0191, 0x019C, 0x01A8, 0x01B4, 0x01C0, 0x01CC, 0x01D9, 0x01E5, 0x01F2, 0x0200, 0x020D, 0x021B, 0x0229, 0x0237,
    0x0246, 0x0255, 0x0264, 0x0273, 0x0283, 0x0293, 0x02A3, 0x02B4, 0x02C4, 0x02D6, 0x02E7, 0x02F9, 0x030B, 0x031D,
    0x0330, 0x0343, 0x0356, 0x036A, 0x037E, 0x0392, 0x03A7, 0x03BC, 0x03D1, 0x03E7, 0x03FC, 0x0413, 0x042A, 0x0441,
    0x0458, 0x0470, 0x0488, 0x04A0, 0x04B9, 0x04D2, 0x04EC, 0x0506, 0x0520, 0x053B, 0x0556, 0x0572, 0x058E, 0x05AA,
    0x05C7, 0x05E4, 0x0601, 0x061F, 0x063E, 0x065C, 0x067C, 0x069B, 0x06BB, 0x06DC, 0x06FD, 0x071E, 0x0740, 0x0762,
    0x0784, 0x07A7, 0x07CB, 0x07EF, 0x0813, 0x0838, 0x085D, 0x0883, 0x08A9, 0x08D0, 0x08F7, 0x091E, 0x0946, 0x096F,
    0x0998, 0x09C1, 0x09EB, 0x0A16, 0x0A40, 0x0A6C, 0x0A98, 0x0AC4, 0x0AF1, 0x0B1E, 0x0B4C, 0x0B7A, 0x0BA9, 0x0BD8,
    0x0C07, 0x0C38, 0x0C68, 0x0C99, 0x0CCB, 0x0CFD, 0x0D30, 0x0D63, 0x0D97, 0x0DCB, 0x0E00, 0x0E35, 0x0E6B, 0x0EA1,
    0x0ED7, 0x0F0F, 0x0F46, 0x0F7F, 0x0FB7, 0x0FF1, 0x102A, 0x1065, 0x109F, 0x10DB, 0x1116, 0x1153, 0x118F, 0x11CD,
    0x120B, 0x1249, 0x1288, 0x12C7, 0x1307, 0x1347, 0x1388, 0x13C9, 0x140B, 0x144D, 0x1490, 0x14D4, 0x1517, 0x155C,
    0x15A0, 0x15E6, 0x162C, 0x1672, 0x16B9, 0x1700, 0x1747, 0x1790, 0x17D8, 0x1821, 0x186B, 0x18B5, 0x1900, 0x194B,
    0x1996, 0x19E2, 0x1A2E, 0x1A7B, 0x1AC8, 0x1B16, 0x1B64, 0x1BB3, 0x1C02, 0x1C51, 0x1CA1, 0x1CF1, 0x1D42, 0x1D93,
    0x1DE5, 0x1E37, 0x1E89, 0x1EDC, 0x1F2F, 0x1F82, 0x1FD6, 0x202A, 0x207F, 0x20D4, 0x2129, 0x217F, 0x21D5, 0x222C,
    0x2282, 0x22DA, 0x2331, 0x2389, 0x23E1, 0x2439, 0x2492, 0x24EB, 0x2545, 0x259E, 0x25F8, 0x2653, 0x26AD, 0x2708,
    0x2763, 0x27BE, 0x281A, 0x2876, 0x28D2, 0x292E, 0x298B, 0x29E7, 0x2A44, 0x2AA1, 0x2AFF, 0x2B5C, 0x2BBA, 0x2C18,
    0x2C76, 0x2CD4, 0x2D33, 0x2D91, 0x2DF0, 0x2E4F, 0x2EAE, 0x2F0D, 0x2F6C, 0x2FCC, 0x302B, 0x308B, 0x30EA, 0x314A,
    0x31AA, 0x3209, 0x3269, 0x32C9, 0x3329, 0x3389, 0x33E9, 0x3449, 0x34A9, 0x3509, 0x3569, 0x35C9, 0x3629, 0x3689,
    0x36E8, 0x3748, 0x37A8, 0x3807, 0x3867, 0x38C6, 0x3926, 0x3985, 0x39E4, 0x3A43, 0x3AA2, 0x3B00, 0x3B5F, 0x3BBD,
    0x3C1B, 0x3C79, 0x3CD7, 0x3D35, 0x3D92, 0x3DEF, 0x3E4C, 0x3EA9, 0x3F05, 0x3F62, 0x3FBD, 0x4019, 0x4074, 0x40D0,
    0x412A, 0x4185, 0x41DF, 0x4239, 0x4292, 0x42EB, 0x4344, 0x439C, 0x43F4, 0x444C, 0x44A3, 0x44FA, 0x4550, 0x45A6,
    0x45FC, 0x4651, 0x46A6, 0x46FA, 0x474E, 0x47A1, 0x47F4, 0x4846, 0x4898, 0x48E9, 0x493A, 0x498A, 0x49D9, 0x4A29,
    0x4A77, 0x4AC5, 0x4B13, 0x4B5F, 0x4BAC, 0x4BF7, 0x4C42, 0x4C8D, 0x4CD7, 0x4D20, 0x4D68, 0x4DB0, 0x4DF7, 0x4E3E,
    0x4E84, 0x4EC9, 0x4F0E, 0x4F52, 0x4F95, 0x4FD7, 0x5019, 0x505A, 0x509A, 0x50DA, 0x5118, 0x5156, 0x5194, 0x51D0,
    0x520C, 0x5247, 0x5281, 0x52BA, 0x52F3, 0x532A, 0x5361, 0x5397, 0x53CC, 0x5401, 0x5434, 0x5467, 0x5499, 0x54CA,
    0x54FA, 0x5529, 0x5558, 0x5585, 0x55B2, 0x55DE, 0x5609, 0x5632, 0x565B, 0x5684, 0x56AB, 0x56D1, 0x56F6, 0x571B,
    0x573E, 0x5761, 0x5782, 0x57A3, 0x57C3, 0x57E2, 0x57FF, 0x581C, 0x5838, 0x5853, 0x586D, 0x5886, 0x589E, 0x58B5,
    0x58CB, 0x58E0, 0x58F4, 0x5907, 0x5919, 0x592A, 0x593A, 0x5949, 0x5958, 0x5965, 0x5971, 0x597C, 0x5986, 0x598F,
    0x5997, 0x599E, 0x59A4, 0x59A9, 0x59AD, 0x59B0, 0x59B2, 0x59B3,
};

// Pre-packed 4-tap Gaussian table: kGauss4.v[i] = {kGauss[0x0FF-i],
// kGauss[0x1FF-i], kGauss[0x100+i], kGauss[i]} for contiguous 8-byte loads.
struct Gauss4Table {
  alignas(64) std::int16_t v[256][4];
};

constexpr Gauss4Table MakeGauss4() noexcept {
  Gauss4Table t{};
  for (int i = 0; i < 256; ++i) {
    t.v[i][0] = kGauss[0x0FF - i];
    t.v[i][1] = kGauss[0x1FF - i];
    t.v[i][2] = kGauss[0x100 + i];
    t.v[i][3] = kGauss[0x000 + i];
  }
  return t;
}

constexpr Gauss4Table kGauss4 = MakeGauss4();

// Note: each product is shifted right by 15 separately (truncating floor
// shift, NOT rounded _mm_mulhrs_epi16) to match PSX hardware exactly.
inline std::int32_t InterpolateFast(const std::int16_t* s, int i) noexcept {
  const std::int16_t* g = kGauss4.v[i];
  std::int32_t out = (static_cast<std::int32_t>(g[0]) * s[0]) >> 15;
  out += (static_cast<std::int32_t>(g[1]) * s[1]) >> 15;
  out += (static_cast<std::int32_t>(g[2]) * s[2]) >> 15;
  out += (static_cast<std::int32_t>(g[3]) * s[3]) >> 15;
  return out;
}

// spec: SPU Reverb Formula, "Reverb Buffer Resampling" - the 20 non-zero even
// taps of the symmetric 39-tap half-band FIR (all odd taps are 0 except tap 19
// which is 0x4000 = 1 << 14).
// Sum of |kEvenFir[i]| = 31,142 -> max |Dot20| = 1.02e9, plus |x * 0x4000| <=
// 5.37e8 -> total <= 1.56e9 < INT32_MAX: exact 32-bit accumulation never overflows.
alignas(32) constexpr std::int16_t kEvenFir[20] = {
    -0x0001, 0x0002,  -0x000A, 0x0023,  -0x0067, 0x010A,  -0x0268, 0x0534,  -0x0B90, 0x2806,
    0x2806,  -0x0B90, 0x0534,  -0x0268, 0x010A,  -0x0067, 0x0023,  -0x000A, 0x0002,  -0x0001,
};

enum IsaKind : int {
  kIsaScalar = 0,
  kIsaSse2 = 1,
  kIsaAvx2 = 2,
  kIsaNeon = 3,
};

inline int ResolveIsaKind() noexcept {
  const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_ARM64
  return isa == bof3::simd::Isa::Neon ? kIsaNeon : kIsaScalar;
#elif BOF3_SIMD_X86
  if (isa == bof3::simd::Isa::Avx2) return kIsaAvx2;
  if (isa >= bof3::simd::Isa::Sse2 && isa != bof3::simd::Isa::Neon) return kIsaSse2;
  return kIsaScalar;
#else
  (void)isa;
  return kIsaScalar;
#endif
}

inline std::int32_t Dot20Scalar(const std::int16_t* x) noexcept {
  std::int32_t acc = 0;
  for (int i = 0; i < 20; ++i) acc += static_cast<std::int32_t>(kEvenFir[i]) * x[i];
  return acc;
}

#if BOF3_SIMD_X86
BOF3_SIMD_TARGET("sse2")
inline std::int32_t Dot20Sse2(const std::int16_t* x) noexcept {
  const __m128i c0 = _mm_load_si128(reinterpret_cast<const __m128i*>(kEvenFir));
  const __m128i c1 = _mm_load_si128(reinterpret_cast<const __m128i*>(kEvenFir + 8));
  const __m128i c2 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(kEvenFir + 16));
  const __m128i x0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x));
  const __m128i x1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x + 8));
  const __m128i x2 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(x + 16));
  __m128i sum = _mm_add_epi32(_mm_madd_epi16(c0, x0), _mm_madd_epi16(c1, x1));
  sum = _mm_add_epi32(sum, _mm_madd_epi16(c2, x2));
  const __m128i hi = _mm_unpackhi_epi64(sum, sum);
  sum = _mm_add_epi32(sum, hi);
  sum = _mm_add_epi32(sum, _mm_shuffle_epi32(sum, _MM_SHUFFLE(1, 1, 1, 1)));
  return _mm_cvtsi128_si32(sum);
}

BOF3_SIMD_TARGET("avx2")
inline std::int32_t Dot20Avx2(const std::int16_t* x) noexcept {
  const __m256i c0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(kEvenFir));
  const __m256i x0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(x));
  const __m256i prod = _mm256_madd_epi16(c0, x0);
  const __m128i c1 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(kEvenFir + 16));
  const __m128i x1 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(x + 16));
  __m128i sum = _mm_add_epi32(_mm256_castsi256_si128(prod), _mm256_extracti128_si256(prod, 1));
  sum = _mm_add_epi32(sum, _mm_madd_epi16(c1, x1));
  const __m128i hi = _mm_unpackhi_epi64(sum, sum);
  sum = _mm_add_epi32(sum, hi);
  sum = _mm_add_epi32(sum, _mm_shuffle_epi32(sum, _MM_SHUFFLE(1, 1, 1, 1)));
  return _mm_cvtsi128_si32(sum);
}
#endif

#if BOF3_SIMD_ARM64
inline std::int32_t Dot20Neon(const std::int16_t* x) noexcept {
  const int16x8_t c0 = vld1q_s16(kEvenFir);
  const int16x8_t c1 = vld1q_s16(kEvenFir + 8);
  const int16x4_t c2 = vld1_s16(kEvenFir + 16);
  const int16x8_t x0 = vld1q_s16(x);
  const int16x8_t x1 = vld1q_s16(x + 8);
  const int16x4_t x2 = vld1_s16(x + 16);
  int32x4_t acc = vmull_s16(vget_low_s16(c0), vget_low_s16(x0));
  acc = vmlal_high_s16(acc, c0, x0);
  acc = vmlal_s16(acc, vget_low_s16(c1), vget_low_s16(x1));
  acc = vmlal_high_s16(acc, c1, x1);
  acc = vmlal_s16(acc, c2, x2);
  return vaddvq_s32(acc);
}
#endif

inline std::int32_t Dot20Dispatch(int isa_kind, const std::int16_t* x) noexcept {
  switch (isa_kind) {
#if BOF3_SIMD_X86
    case kIsaAvx2:
      return Dot20Avx2(x);
    case kIsaSse2:
      return Dot20Sse2(x);
#elif BOF3_SIMD_ARM64
    case kIsaNeon:
      return Dot20Neon(x);
#endif
    default:
      return Dot20Scalar(x);
  }
}

void MixStereoFixedScalar(std::int16_t* stereo, int n, const std::int32_t* dry_l, const std::int32_t* dry_r,
                          const std::int16_t* rev_l, const std::int16_t* rev_r, std::int32_t mvol_l,
                          std::int32_t mvol_r) noexcept {
  for (int f = 0; f < n; ++f) {
    const std::int32_t ml = Mul15(Clamp16(Clamp16(dry_l[f]) + rev_l[f]), mvol_l);
    const std::int32_t mr = Mul15(Clamp16(Clamp16(dry_r[f]) + rev_r[f]), mvol_r);
    stereo[2 * f] = static_cast<std::int16_t>(ml);
    stereo[2 * f + 1] = static_cast<std::int16_t>(mr);
  }
}

#if BOF3_SIMD_X86
BOF3_SIMD_TARGET("sse2")
void MixStereoFixedSse2(std::int16_t* stereo, int n, const std::int32_t* dry_l, const std::int32_t* dry_r,
                        const std::int16_t* rev_l, const std::int16_t* rev_r, std::int32_t mvol_l,
                        std::int32_t mvol_r) noexcept {
  const __m128i vl = _mm_set1_epi16(static_cast<std::int16_t>(mvol_l));
  const __m128i vr = _mm_set1_epi16(static_cast<std::int16_t>(mvol_r));
  int f = 0;
  for (; f + 8 <= n; f += 8) {
    const __m128i dl = _mm_packs_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(dry_l + f)),
                                       _mm_loadu_si128(reinterpret_cast<const __m128i*>(dry_l + f + 4)));
    const __m128i sl = _mm_adds_epi16(dl, _mm_loadu_si128(reinterpret_cast<const __m128i*>(rev_l + f)));
    const __m128i l_lo = _mm_mullo_epi16(sl, vl);
    const __m128i l_hi = _mm_mulhi_epi16(sl, vl);
    const __m128i pl0 = _mm_srai_epi32(_mm_unpacklo_epi16(l_lo, l_hi), 15);
    const __m128i pl1 = _mm_srai_epi32(_mm_unpackhi_epi16(l_lo, l_hi), 15);
    const __m128i out_l = _mm_packs_epi32(pl0, pl1);

    const __m128i dr = _mm_packs_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(dry_r + f)),
                                       _mm_loadu_si128(reinterpret_cast<const __m128i*>(dry_r + f + 4)));
    const __m128i sr = _mm_adds_epi16(dr, _mm_loadu_si128(reinterpret_cast<const __m128i*>(rev_r + f)));
    const __m128i r_lo = _mm_mullo_epi16(sr, vr);
    const __m128i r_hi = _mm_mulhi_epi16(sr, vr);
    const __m128i pr0 = _mm_srai_epi32(_mm_unpacklo_epi16(r_lo, r_hi), 15);
    const __m128i pr1 = _mm_srai_epi32(_mm_unpackhi_epi16(r_lo, r_hi), 15);
    const __m128i out_r = _mm_packs_epi32(pr0, pr1);

    _mm_storeu_si128(reinterpret_cast<__m128i*>(stereo + 2 * f), _mm_unpacklo_epi16(out_l, out_r));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(stereo + 2 * f + 8), _mm_unpackhi_epi16(out_l, out_r));
  }
  if (f < n) MixStereoFixedScalar(stereo + 2 * f, n - f, dry_l + f, dry_r + f, rev_l + f, rev_r + f, mvol_l, mvol_r);
}

BOF3_SIMD_TARGET("avx2")
void MixStereoFixedAvx2(std::int16_t* stereo, int n, const std::int32_t* dry_l, const std::int32_t* dry_r,
                        const std::int16_t* rev_l, const std::int16_t* rev_r, std::int32_t mvol_l,
                        std::int32_t mvol_r) noexcept {
  const __m256i vl32 = _mm256_set1_epi32(mvol_l);
  const __m256i vr32 = _mm256_set1_epi32(mvol_r);
  int f = 0;
  for (; f + 8 <= n; f += 8) {
    const __m256i dl32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(dry_l + f));
    const __m128i dl = _mm_packs_epi32(_mm256_castsi256_si128(dl32), _mm256_extracti128_si256(dl32, 1));
    const __m128i sl = _mm_adds_epi16(dl, _mm_loadu_si128(reinterpret_cast<const __m128i*>(rev_l + f)));
    const __m256i pl32 = _mm256_srai_epi32(_mm256_mullo_epi32(_mm256_cvtepi16_epi32(sl), vl32), 15);
    const __m128i out_l = _mm_packs_epi32(_mm256_castsi256_si128(pl32), _mm256_extracti128_si256(pl32, 1));

    const __m256i dr32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(dry_r + f));
    const __m128i dr = _mm_packs_epi32(_mm256_castsi256_si128(dr32), _mm256_extracti128_si256(dr32, 1));
    const __m128i sr = _mm_adds_epi16(dr, _mm_loadu_si128(reinterpret_cast<const __m128i*>(rev_r + f)));
    const __m256i pr32 = _mm256_srai_epi32(_mm256_mullo_epi32(_mm256_cvtepi16_epi32(sr), vr32), 15);
    const __m128i out_r = _mm_packs_epi32(_mm256_castsi256_si128(pr32), _mm256_extracti128_si256(pr32, 1));

    _mm_storeu_si128(reinterpret_cast<__m128i*>(stereo + 2 * f), _mm_unpacklo_epi16(out_l, out_r));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(stereo + 2 * f + 8), _mm_unpackhi_epi16(out_l, out_r));
  }
  if (f < n) MixStereoFixedScalar(stereo + 2 * f, n - f, dry_l + f, dry_r + f, rev_l + f, rev_r + f, mvol_l, mvol_r);
}
#endif

#if BOF3_SIMD_ARM64
void MixStereoFixedNeon(std::int16_t* stereo, int n, const std::int32_t* dry_l, const std::int32_t* dry_r,
                        const std::int16_t* rev_l, const std::int16_t* rev_r, std::int32_t mvol_l,
                        std::int32_t mvol_r) noexcept {
  const int16x4_t vl_lo = vdup_n_s16(static_cast<std::int16_t>(mvol_l));
  const int16x8_t vl_q = vdupq_n_s16(static_cast<std::int16_t>(mvol_l));
  const int16x4_t vr_lo = vdup_n_s16(static_cast<std::int16_t>(mvol_r));
  const int16x8_t vr_q = vdupq_n_s16(static_cast<std::int16_t>(mvol_r));
  int f = 0;
  for (; f + 8 <= n; f += 8) {
    const int16x8_t dl = vcombine_s16(vqmovn_s32(vld1q_s32(dry_l + f)), vqmovn_s32(vld1q_s32(dry_l + f + 4)));
    const int16x8_t sl = vqaddq_s16(dl, vld1q_s16(rev_l + f));
    const int32x4_t pl0 = vshrq_n_s32(vmull_s16(vget_low_s16(sl), vl_lo), 15);
    const int32x4_t pl1 = vshrq_n_s32(vmull_high_s16(sl, vl_q), 15);
    const int16x8_t out_l = vcombine_s16(vqmovn_s32(pl0), vqmovn_s32(pl1));

    const int16x8_t dr = vcombine_s16(vqmovn_s32(vld1q_s32(dry_r + f)), vqmovn_s32(vld1q_s32(dry_r + f + 4)));
    const int16x8_t sr = vqaddq_s16(dr, vld1q_s16(rev_r + f));
    const int32x4_t pr0 = vshrq_n_s32(vmull_s16(vget_low_s16(sr), vr_lo), 15);
    const int32x4_t pr1 = vshrq_n_s32(vmull_high_s16(sr, vr_q), 15);
    const int16x8_t out_r = vcombine_s16(vqmovn_s32(pr0), vqmovn_s32(pr1));

    const int16x8x2_t lr = {{out_l, out_r}};
    vst2q_s16(stereo + 2 * f, lr);
  }
  if (f < n) MixStereoFixedScalar(stereo + 2 * f, n - f, dry_l + f, dry_r + f, rev_l + f, rev_r + f, mvol_l, mvol_r);
}
#endif

// Run a block-interior sub-span of a voice with constant ADSR level and fixed
// stereo volume (no FinishBlock wraps: caller ensures counter + 4*step < 28<<12
// inside the 4-wide loop). Computes exact truncating >> 15 per Gaussian tap
// (NEVER rounded _mm_mulhrs_epi16), writes OUTX into cap_out[f..], and
// accumulates stereo outputs into acc_l/acc_r.
inline int VoiceRunConstScalar(const std::int16_t* buf, std::uint32_t& counter, std::uint32_t step, int f,
                               int block_frames, std::int32_t adsr_level, std::int32_t vol_l, std::int32_t vol_r,
                               std::int32_t* acc_l, std::int32_t* acc_r, std::int16_t* out_buf) noexcept {
  while (f < block_frames && counter < (28u << 12)) {
    const std::int32_t sample = InterpolateFast(buf + (counter >> 12), static_cast<int>((counter >> 4) & 0xFF));
    const std::int32_t out = (sample * adsr_level) >> 15;
    out_buf[f] = static_cast<std::int16_t>(out);
    acc_l[f] += (out * vol_l) >> 15;
    acc_r[f] += (out * vol_r) >> 15;
    counter += step;
    ++f;
  }
  return f;
}

#if BOF3_SIMD_X86
BOF3_SIMD_TARGET("sse2")
int VoiceRunConstSse2(const std::int16_t* buf, std::uint32_t& counter, std::uint32_t step, int f, int block_frames,
                      std::int32_t adsr_level, std::int32_t vol_l, std::int32_t vol_r, std::int32_t* acc_l,
                      std::int32_t* acc_r, std::int16_t* out_buf) noexcept {
  const std::uint32_t limit2 = (28u << 12) - 2u * step;
  while (f + 2 <= block_frames && counter < limit2) {
    const std::uint32_t c0 = counter;
    const std::uint32_t c1 = counter + step;
    counter += 2u * step;
    const __m128i s01 = _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(buf + (c0 >> 12))),
                                           _mm_loadl_epi64(reinterpret_cast<const __m128i*>(buf + (c1 >> 12))));
    const __m128i g01 =
        _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGauss4.v[(c0 >> 4) & 0xFF])),
                           _mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGauss4.v[(c1 >> 4) & 0xFF])));
    const __m128i plo = _mm_mullo_epi16(s01, g01);
    const __m128i phi = _mm_mulhi_epi16(s01, g01);
    const __m128i q0 = _mm_srai_epi32(_mm_unpacklo_epi16(plo, phi), 15);
    const __m128i q1 = _mm_srai_epi32(_mm_unpackhi_epi16(plo, phi), 15);
    const __m128i p0 = _mm_add_epi32(_mm_unpacklo_epi64(q0, q1), _mm_unpackhi_epi64(q0, q1));
    const __m128i p1 = _mm_add_epi32(p0, _mm_shuffle_epi32(p0, _MM_SHUFFLE(2, 3, 0, 1)));
    const std::int32_t samp0 = _mm_cvtsi128_si32(p1);
    const std::int32_t samp1 = _mm_cvtsi128_si32(_mm_unpackhi_epi64(p1, p1));
    const std::int32_t out0 = (samp0 * adsr_level) >> 15;
    const std::int32_t out1 = (samp1 * adsr_level) >> 15;
    out_buf[f] = static_cast<std::int16_t>(out0);
    out_buf[f + 1] = static_cast<std::int16_t>(out1);
    acc_l[f] += (out0 * vol_l) >> 15;
    acc_r[f] += (out0 * vol_r) >> 15;
    acc_l[f + 1] += (out1 * vol_l) >> 15;
    acc_r[f + 1] += (out1 * vol_r) >> 15;
    f += 2;
  }
  while (f < block_frames && counter < (28u << 12)) {
    const std::int32_t sample = InterpolateFast(buf + (counter >> 12), static_cast<int>((counter >> 4) & 0xFF));
    const std::int32_t out = (sample * adsr_level) >> 15;
    out_buf[f] = static_cast<std::int16_t>(out);
    acc_l[f] += (out * vol_l) >> 15;
    acc_r[f] += (out * vol_r) >> 15;
    counter += step;
    ++f;
  }
  return f;
}

BOF3_SIMD_TARGET("avx2")
int VoiceRunConstAvx2(const std::int16_t* buf, std::uint32_t& counter, std::uint32_t step, int f, int block_frames,
                      std::int32_t adsr_level, std::int32_t vol_l, std::int32_t vol_r, std::int32_t* acc_l,
                      std::int32_t* acc_r, std::int16_t* out_buf) noexcept {
  const std::uint32_t limit4 = (28u << 12) - 4u * step;
  const __m128i v_adsr = _mm_set1_epi32(adsr_level);
  const __m128i v_voll = _mm_set1_epi32(vol_l);
  const __m128i v_volr = _mm_set1_epi32(vol_r);
  while (f + 4 <= block_frames && counter < limit4) {
    const std::uint32_t c0 = counter;
    const std::uint32_t c1 = c0 + step;
    const std::uint32_t c2 = c1 + step;
    const std::uint32_t c3 = c2 + step;
    counter = c3 + step;

    const __m128i s01 = _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(buf + (c0 >> 12))),
                                           _mm_loadl_epi64(reinterpret_cast<const __m128i*>(buf + (c1 >> 12))));
    const __m128i s23 = _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(buf + (c2 >> 12))),
                                           _mm_loadl_epi64(reinterpret_cast<const __m128i*>(buf + (c3 >> 12))));
    const __m256i s = _mm256_inserti128_si256(_mm256_castsi128_si256(s01), s23, 1);

    const __m128i g01 =
        _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGauss4.v[(c0 >> 4) & 0xFF])),
                           _mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGauss4.v[(c1 >> 4) & 0xFF])));
    const __m128i g23 =
        _mm_unpacklo_epi64(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGauss4.v[(c2 >> 4) & 0xFF])),
                           _mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGauss4.v[(c3 >> 4) & 0xFF])));
    const __m256i g = _mm256_inserti128_si256(_mm256_castsi128_si256(g01), g23, 1);

    const __m256i plo = _mm256_mullo_epi16(s, g);
    const __m256i phi = _mm256_mulhi_epi16(s, g);
    const __m256i q02 = _mm256_srai_epi32(_mm256_unpacklo_epi16(plo, phi), 15);
    const __m256i q13 = _mm256_srai_epi32(_mm256_unpackhi_epi16(plo, phi), 15);
    const __m256i h1 = _mm256_hadd_epi32(q02, q13);
    const __m256i h2 = _mm256_hadd_epi32(h1, h1);
    const __m128i samp = _mm_unpacklo_epi64(_mm256_castsi256_si128(h2), _mm256_extracti128_si256(h2, 1));
    const __m128i out4 = _mm_srai_epi32(_mm_mullo_epi32(samp, v_adsr), 15);
    _mm_storel_epi64(reinterpret_cast<__m128i*>(out_buf + f), _mm_packs_epi32(out4, out4));
    const __m128i left4 = _mm_srai_epi32(_mm_mullo_epi32(out4, v_voll), 15);
    const __m128i right4 = _mm_srai_epi32(_mm_mullo_epi32(out4, v_volr), 15);
    _mm_storeu_si128(reinterpret_cast<__m128i*>(acc_l + f),
                     _mm_add_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(acc_l + f)), left4));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(acc_r + f),
                     _mm_add_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(acc_r + f)), right4));
    f += 4;
  }
  while (f < block_frames && counter < (28u << 12)) {
    const std::int32_t sample = InterpolateFast(buf + (counter >> 12), static_cast<int>((counter >> 4) & 0xFF));
    const std::int32_t out = (sample * adsr_level) >> 15;
    out_buf[f] = static_cast<std::int16_t>(out);
    acc_l[f] += (out * vol_l) >> 15;
    acc_r[f] += (out * vol_r) >> 15;
    counter += step;
    ++f;
  }
  return f;
}
#endif

#if BOF3_SIMD_ARM64
int VoiceRunConstNeon(const std::int16_t* buf, std::uint32_t& counter, std::uint32_t step, int f, int block_frames,
                      std::int32_t adsr_level, std::int32_t vol_l, std::int32_t vol_r, std::int32_t* acc_l,
                      std::int32_t* acc_r, std::int16_t* out_buf) noexcept {
  const std::uint32_t limit4 = (28u << 12) - 4u * step;
  const int32x4_t v_adsr = vdupq_n_s32(adsr_level);
  const int32x4_t v_voll = vdupq_n_s32(vol_l);
  const int32x4_t v_volr = vdupq_n_s32(vol_r);
  while (f + 4 <= block_frames && counter < limit4) {
    const std::uint32_t c0 = counter;
    const std::uint32_t c1 = c0 + step;
    const std::uint32_t c2 = c1 + step;
    const std::uint32_t c3 = c2 + step;
    counter = c3 + step;

    const int32x4_t q0 = vshrq_n_s32(vmull_s16(vld1_s16(buf + (c0 >> 12)), vld1_s16(kGauss4.v[(c0 >> 4) & 0xFF])), 15);
    const int32x4_t q1 = vshrq_n_s32(vmull_s16(vld1_s16(buf + (c1 >> 12)), vld1_s16(kGauss4.v[(c1 >> 4) & 0xFF])), 15);
    const int32x4_t q2 = vshrq_n_s32(vmull_s16(vld1_s16(buf + (c2 >> 12)), vld1_s16(kGauss4.v[(c2 >> 4) & 0xFF])), 15);
    const int32x4_t q3 = vshrq_n_s32(vmull_s16(vld1_s16(buf + (c3 >> 12)), vld1_s16(kGauss4.v[(c3 >> 4) & 0xFF])), 15);
    const int32x4_t samp = vpaddq_s32(vpaddq_s32(q0, q1), vpaddq_s32(q2, q3));
    const int32x4_t out4 = vshrq_n_s32(vmulq_s32(samp, v_adsr), 15);
    vst1_s16(out_buf + f, vqmovn_s32(out4));
    const int32x4_t left4 = vshrq_n_s32(vmulq_s32(out4, v_voll), 15);
    const int32x4_t right4 = vshrq_n_s32(vmulq_s32(out4, v_volr), 15);
    vst1q_s32(acc_l + f, vaddq_s32(vld1q_s32(acc_l + f), left4));
    vst1q_s32(acc_r + f, vaddq_s32(vld1q_s32(acc_r + f), right4));
    f += 4;
  }
  while (f < block_frames && counter < (28u << 12)) {
    const std::int32_t sample = InterpolateFast(buf + (counter >> 12), static_cast<int>((counter >> 4) & 0xFF));
    const std::int32_t out = (sample * adsr_level) >> 15;
    out_buf[f] = static_cast<std::int16_t>(out);
    acc_l[f] += (out * vol_l) >> 15;
    acc_r[f] += (out * vol_r) >> 15;
    counter += step;
    ++f;
  }
  return f;
}
#endif

inline void CopyCaptureRange(std::uint16_t* ram, std::uint32_t base_half, std::uint32_t cap_idx,
                             const std::int16_t* src, int count) noexcept {
  const int first = (cap_idx + static_cast<std::uint32_t>(count) <= 512u) ? count : static_cast<int>(512u - cap_idx);
  std::memcpy(ram + base_half + cap_idx, src, static_cast<std::size_t>(first) * sizeof(std::uint16_t));
  if (first < count) {
    std::memcpy(ram + base_half, src + first, static_cast<std::size_t>(count - first) * sizeof(std::uint16_t));
  }
}

constexpr int kBlock = 64;

// spec: CDROM Format, "Pos/neg Tables" (SPU-ADPCM has five filters, 0..4).
const std::int32_t kFilterPos[5] = {0, 60, 115, 98, 122};
const std::int32_t kFilterNeg[5] = {0, 0, -52, -55, -60};

// The envelope operation shared by ADSR and the volume sweeps. spec: SPU
// Volume and ADSR Generator, "Envelope Operation depending on
// Shift/Step/Mode/Direction". `all_ones` is that section's ALL_BITS test,
// decided by the caller for the field the phase reads (R6).
struct EnvRate {
    bool exponential;
    bool decreasing;
    bool negative;   // sweep phase bit; ADSR is always positive
    int shift;       // 0..31
    int step;        // 0..3, the 2-bit field ("+7,+6,+5,+4")
    bool all_ones;
};

// Returns true when a step was applied this tick.
bool EnvTick(std::int32_t& level, std::uint32_t& counter, const EnvRate& r) {
    std::int32_t step = 7 - r.step;
    if (r.decreasing != r.negative) step = ~step;
    if (r.shift < 11) step *= 1 << (11 - r.shift);
    std::int32_t increment = r.shift > 11 ? (0x8000 >> (r.shift - 11)) : 0x8000;
    if (r.exponential && !r.decreasing && level > 0x6000) {
        if (r.shift < 10) {
            step >>= 2;
        } else if (r.shift >= 11) {
            increment >>= 2;
        } else {
            step >>= 1;
            increment >>= 1;
        }
    } else if (r.exponential && r.decreasing) {
        step = (step * level) >> 15; // R5: an arithmetic shift, floor
    }
    if (!r.all_ones && increment < 1) increment = 1;
    counter += static_cast<std::uint32_t>(increment);
    if ((counter & 0x8000) == 0) return false;
    counter &= 0x7FFF; // R7
    level += step;
    if (!r.decreasing) {
        level = Clamp16(level);
    } else if (r.negative) {
        level = level < -0x8000 ? -0x8000 : (level > 0 ? 0 : level);
    } else if (level < 0) {
        level = 0;
    }
    return true;
}

enum Phase { kAttack = 0, kDecay = 1, kSustain = 2, kRelease = 3, kOff = 4 };

struct AdsrParams {
  std::int32_t step_lo;
  std::int32_t step_hi;
  std::uint32_t inc_lo;
  std::uint32_t inc_hi;
  std::int32_t sustain_target;
  bool exp_inc;
  bool exp_dec;
  bool decreasing;
};

inline AdsrParams ComputeAdsrParams(int phase, std::uint16_t a1, std::uint16_t a2) noexcept {
  AdsrParams p{};
  p.sustain_target = ((a1 & 0x0F) + 1) * 0x800;
  bool exponential = false;
  bool decreasing = false;
  int shift = 0;
  int step_bits = 0;
  bool all_ones = false;
  switch (phase) {
    case kAttack:
      exponential = (a1 & 0x8000) != 0;
      shift = (a1 >> 10) & 0x1F;
      step_bits = (a1 >> 8) & 3;
      all_ones = (shift == 0x1F && step_bits == 3);
      break;
    case kDecay:
      exponential = true;
      decreasing = true;
      shift = (a1 >> 4) & 0x0F;
      break;
    case kSustain:
      exponential = (a2 & 0x8000) != 0;
      decreasing = (a2 & 0x4000) != 0;
      shift = (a2 >> 8) & 0x1F;
      step_bits = (a2 >> 6) & 3;
      all_ones = (shift == 0x1F && step_bits == 3);
      break;
    case kRelease:
      exponential = (a2 & 0x20) != 0;
      decreasing = true;
      shift = a2 & 0x1F;
      all_ones = (shift == 0x1F);
      break;
    default:
      return p;
  }
  std::int32_t step = 7 - step_bits;
  if (decreasing) step = ~step;
  if (shift < 11) step *= 1 << (11 - shift);
  std::int32_t inc = shift > 11 ? (0x8000 >> (shift - 11)) : 0x8000;
  std::int32_t step_hi = step;
  std::int32_t inc_hi = inc;
  if (exponential && !decreasing) {
    if (shift < 10) {
      step_hi >>= 2;
    } else if (shift >= 11) {
      inc_hi >>= 2;
    } else {
      step_hi >>= 1;
      inc_hi >>= 1;
    }
  }
  if (!all_ones) {
    if (inc < 1) inc = 1;
    if (inc_hi < 1) inc_hi = 1;
  }
  p.step_lo = step;
  p.step_hi = step_hi;
  p.inc_lo = static_cast<std::uint32_t>(inc);
  p.inc_hi = static_cast<std::uint32_t>(inc_hi);
  p.exp_inc = exponential && !decreasing;
  p.exp_dec = exponential && decreasing;
  p.decreasing = decreasing;
  return p;
}

inline void StepAdsrFast(int& phase, std::int32_t& level, std::uint32_t& counter, AdsrParams& ap, std::uint16_t a1,
                         std::uint16_t a2) noexcept {
  if (phase == kOff) return;
  const bool high = ap.exp_inc && level > 0x6000;
  counter += high ? ap.inc_hi : ap.inc_lo;
  if ((counter & 0x8000) == 0) return;
  counter &= 0x7FFF;
  std::int32_t step = high ? ap.step_hi : ap.step_lo;
  if (ap.exp_dec) step = (step * level) >> 15;
  level += step;
  if (!ap.decreasing) {
    level = Clamp16(level);
  } else if (level < 0) {
    level = 0;
  }
  switch (phase) {
    case kAttack:
      if (level >= 0x7FFF) {
        phase = kDecay;
        counter = 0;
        ap = ComputeAdsrParams(phase, a1, a2);
      }
      break;
    case kDecay:
      if (level <= ap.sustain_target) {
        phase = kSustain;
        counter = 0;
        ap = ComputeAdsrParams(phase, a1, a2);
      }
      break;
    case kRelease:
      if (level <= 0) {
        phase = kOff;
        ap = ComputeAdsrParams(phase, a1, a2);
      }
      break;
    default:
      break;
  }
}

inline void ZeroCaptureRange(std::uint16_t* ram, std::uint32_t base_half, std::uint32_t cap_idx, int count) noexcept {
  const int first = (cap_idx + static_cast<std::uint32_t>(count) <= 512u) ? count : static_cast<int>(512u - cap_idx);
  std::memset(ram + base_half + cap_idx, 0, static_cast<std::size_t>(first) * sizeof(std::uint16_t));
  if (first < count) {
    std::memset(ram + base_half, 0, static_cast<std::size_t>(count - first) * sizeof(std::uint16_t));
  }
}

} // namespace

void SetSpuAbortHook(SpuAbortHook hook) { g_abort_hook = hook ? hook : DefaultAbort; }

// spec: SPU Reverb Examples. The register order is 0x1F801DC0..0x1F801DFE.
const SpuReverbPreset kSpuReverbPresets[] = {
    {"Room", 0x26C0,
     {0x007D, 0x005B, 0x6D80, 0x54B8, 0xBED0, 0x0000, 0x0000, 0xBA80,
      0x5800, 0x5300, 0x04D6, 0x0333, 0x03F0, 0x0227, 0x0374, 0x01EF,
      0x0334, 0x01B5, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
      0x0000, 0x0000, 0x01B4, 0x0136, 0x00B8, 0x005C, 0x8000, 0x8000}},
    {"Studio Small", 0x1F40,
     {0x0033, 0x0025, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00,
      0x5280, 0x4EC0, 0x03E4, 0x031B, 0x03A4, 0x02AF, 0x0372, 0x0266,
      0x031C, 0x025D, 0x025C, 0x018E, 0x022F, 0x0135, 0x01D2, 0x00B7,
      0x018F, 0x00B5, 0x00B4, 0x0080, 0x004C, 0x0026, 0x8000, 0x8000}},
    {"Studio Medium", 0x4840,
     {0x00B1, 0x007F, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xB4C0,
      0x5280, 0x4EC0, 0x0904, 0x076B, 0x0824, 0x065F, 0x07A2, 0x0616,
      0x076C, 0x05ED, 0x05EC, 0x042E, 0x050F, 0x0305, 0x0462, 0x02B7,
      0x042F, 0x0265, 0x0264, 0x01B2, 0x0100, 0x0080, 0x8000, 0x8000}},
    {"Studio Large", 0x6FE0,
     {0x00E3, 0x00A9, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680,
      0x5680, 0x52C0, 0x0DFB, 0x0B58, 0x0D09, 0x0A3C, 0x0BD9, 0x0973,
      0x0B59, 0x08DA, 0x08D9, 0x05E9, 0x07EC, 0x04B0, 0x06EF, 0x03D2,
      0x05EA, 0x031D, 0x031C, 0x0238, 0x0154, 0x00AA, 0x8000, 0x8000}},
    {"Hall", 0xADE0,
     {0x01A5, 0x0139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000,
      0x6000, 0x5C00, 0x15BA, 0x11BB, 0x14C2, 0x10BD, 0x11BC, 0x0DC1,
      0x11C0, 0x0DC3, 0x0DC0, 0x09C1, 0x0BC4, 0x07C1, 0x0A00, 0x06CD,
      0x09C2, 0x05C1, 0x05C0, 0x041A, 0x0274, 0x013A, 0x8000, 0x8000}},
    {"Half Echo", 0x3C00,
     {0x0017, 0x0013, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0x8500,
      0x5F80, 0x54C0, 0x0371, 0x02AF, 0x02E5, 0x01DF, 0x02B0, 0x01D7,
      0x0358, 0x026A, 0x01D6, 0x011E, 0x012D, 0x00B1, 0x011F, 0x0059,
      0x01A0, 0x00E3, 0x0058, 0x0040, 0x0028, 0x0014, 0x8000, 0x8000}},
    {"Space Echo", 0xF6C0,
     {0x033D, 0x0231, 0x7E00, 0x5000, 0xB400, 0xB000, 0x4C00, 0xB000,
      0x6000, 0x5400, 0x1ED6, 0x1A31, 0x1D14, 0x183B, 0x1BC2, 0x16B2,
      0x1A32, 0x15EF, 0x15EE, 0x1055, 0x1334, 0x0F2D, 0x11F6, 0x0C5D,
      0x1056, 0x0AE1, 0x0AE0, 0x07A2, 0x0464, 0x0232, 0x8000, 0x8000}},
    {"Chaos Echo", 0x18040,
     {0x0001, 0x0001, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x8100,
      0x0000, 0x0000, 0x1FFF, 0x0FFF, 0x1005, 0x0005, 0x0000, 0x0000,
      0x1005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
      0x0000, 0x0000, 0x1004, 0x1002, 0x0004, 0x0002, 0x8000, 0x8000}},
    {"Delay", 0x18040,
     {0x0001, 0x0001, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x0000,
      0x0000, 0x0000, 0x1FFF, 0x0FFF, 0x1005, 0x0005, 0x0000, 0x0000,
      0x1005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
      0x0000, 0x0000, 0x1004, 0x1002, 0x0004, 0x0002, 0x8000, 0x8000}},
    {"Off", 0x10,
     {0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
      0x0000, 0x0000, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
      0x0000, 0x0000, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
      0x0000, 0x0000, 0x0001, 0x0001, 0x0001, 0x0001, 0x0000, 0x0000}},
};
const int kSpuReverbPresetCount = static_cast<int>(sizeof kSpuReverbPresets / sizeof kSpuReverbPresets[0]);

// Reverb register indices (0x1F801DC0 + 2 * index). spec: SPU Reverb Registers.
namespace {
enum ReverbReg {
    dAPF1, dAPF2, vIIR, vCOMB1, vCOMB2, vCOMB3, vCOMB4, vWALL,
    vAPF1, vAPF2, mLSAME, mRSAME, mLCOMB1, mRCOMB1, mLCOMB2, mRCOMB2,
    dLSAME, dRSAME, mLDIFF, mRDIFF, mLCOMB3, mRCOMB3, mLCOMB4, mRCOMB4,
    dLDIFF, dRDIFF, mLAPF1, mRAPF1, mLAPF2, mRAPF2, vLIN, vRIN,
};
} // namespace

Spu::Spu() { Reset(); }

void Spu::Reset() {
    std::memset(ram_, 0, sizeof ram_);
    for (Voice& voice : voices_) voice = Voice();
    pending_key_on_ = pending_key_off_ = 0;
    key_on_wait_mask_ = 0;
    std::memset(key_on_wait_, 0, sizeof key_on_wait_);
    pmon_ = non_ = eon_ = endx_ = 0;
    mix_mask_ = 0xFFFFFF;
    main_vol_[0] = main_vol_[1] = Volume();
    evol_[0] = evol_[1] = 0;
    esa_ = 0;
    std::memset(reverb_, 0, sizeof reverb_);
    attr_ = 0;
    reverb_address_ = 0;
    noise_level_ = 0;
    noise_timer_ = 0;
    tick_ = 0;
    capture_index_ = 0;
    std::memset(rev_in_half_, 0, sizeof rev_in_half_);
    std::memset(rev_out_half_, 0, sizeof rev_out_half_);
}

void Spu::CheckVoice(int v) const {
    if (v < 0 || v >= kVoices) Fatal("voice %d out of range 0..23", v);
}

namespace {
void TransferRam(std::uint8_t* ram_write, const std::uint8_t* ram_read, std::uint32_t address, void* ext_dst,
                 const void* ext_src, std::uint32_t size) {
  if (address >= Spu::kRamBytes || size > Spu::kRamBytes - address)
    Fatal("%s 0x%X+0x%X past the 512 KiB of SPU RAM", ram_write ? "WriteRam" : "ReadRam", address, size);
  if (size == 0) return;
  if (ram_write) std::memcpy(ram_write + address, ext_src, size);
  else std::memcpy(ext_dst, ram_read + address, size);
}
}  // namespace

void Spu::WriteRam(std::uint32_t address, const void* data, std::uint32_t size) {
  TransferRam(reinterpret_cast<std::uint8_t*>(ram_), nullptr, address, nullptr, data, size);
}

void Spu::ReadRam(std::uint32_t address, void* data, std::uint32_t size) const {
  TransferRam(nullptr, reinterpret_cast<const std::uint8_t*>(ram_), address, data, nullptr, size);
}

// --- registers -------------------------------------------------------------

// spec: SPU Volume and ADSR Generator, VOLL/VOLR/MVOLL/MVOLR. Bit 15 clear:
// fixed volume, bits 0..14 are volume/2. Bit 15 set: sweep from the current
// level (R10).
void Spu::WriteVolume(Volume& vol, std::uint16_t value) {
    vol.reg = value;
    vol.env.counter = 0;
    if ((value & 0x8000) == 0) vol.env.level = static_cast<std::int16_t>(value << 1);
}

void Spu::SetVoiceVolumeLeft(int v, std::uint16_t value) { CheckVoice(v); WriteVolume(voices_[v].vol[0], value); }
void Spu::SetVoiceVolumeRight(int v, std::uint16_t value) { CheckVoice(v); WriteVolume(voices_[v].vol[1], value); }
void Spu::SetVoicePitch(int v, std::uint16_t value) { CheckVoice(v); voices_[v].pitch = value; }
void Spu::SetVoiceStartAddress(int v, std::uint16_t value) { CheckVoice(v); voices_[v].ssa = value; }
void Spu::SetVoiceAdsr1(int v, std::uint16_t value) { CheckVoice(v); voices_[v].adsr1 = value; }
void Spu::SetVoiceAdsr2(int v, std::uint16_t value) { CheckVoice(v); voices_[v].adsr2 = value; }
void Spu::SetVoiceLoopAddress(int v, std::uint16_t value) { CheckVoice(v); voices_[v].lsa = value; }

std::uint16_t Spu::VoiceEnvelope(int v) const { CheckVoice(v); return static_cast<std::uint16_t>(voices_[v].adsr.level); }
std::uint16_t Spu::VoiceLoopAddress(int v) const { CheckVoice(v); return voices_[v].lsa; }
std::uint16_t Spu::VoiceCurrentVolumeLeft(int v) const { CheckVoice(v); return static_cast<std::uint16_t>(voices_[v].vol[0].env.level); }
std::uint16_t Spu::VoiceCurrentVolumeRight(int v) const { CheckVoice(v); return static_cast<std::uint16_t>(voices_[v].vol[1].env.level); }
int Spu::VoiceAdsrPhase(int v) const { CheckVoice(v); return voices_[v].phase; }

void Spu::KeyOn(std::uint32_t mask) { pending_key_on_ |= mask & 0xFFFFFF; }
void Spu::KeyOff(std::uint32_t mask) { pending_key_off_ |= mask & 0xFFFFFF; }
void Spu::SetPitchModulation(std::uint32_t mask) { pmon_ = mask & 0xFFFFFE; }
void Spu::SetNoiseMode(std::uint32_t mask) { non_ = mask & 0xFFFFFF; }
void Spu::SetReverbMode(std::uint32_t mask) { eon_ = mask & 0xFFFFFF; }
std::uint32_t Spu::Endx() const { return endx_; }

void Spu::SetMainVolumeLeft(std::uint16_t value) { WriteVolume(main_vol_[0], value); }
void Spu::SetMainVolumeRight(std::uint16_t value) { WriteVolume(main_vol_[1], value); }
std::uint16_t Spu::MainCurrentVolumeLeft() const { return static_cast<std::uint16_t>(main_vol_[0].env.level); }
std::uint16_t Spu::MainCurrentVolumeRight() const { return static_cast<std::uint16_t>(main_vol_[1].env.level); }

void Spu::SetReverbOutputVolume(std::uint16_t left, std::uint16_t right) {
    evol_[0] = static_cast<std::int16_t>(left);
    evol_[1] = static_cast<std::int16_t>(right);
}

// spec: SPU Reverb Registers - "Writing a value to ESA does additionally set
// the current buffer address to that value."
void Spu::SetReverbBase(std::uint16_t esa) {
    esa_ = esa;
    reverb_address_ = static_cast<std::uint32_t>(esa) * 8;
}

void Spu::SetReverbRegister(int index, std::uint16_t value) {
    if (index < 0 || index >= 32) Fatal("reverb register %d out of range 0..31", index);
    reverb_[index] = value;
}

std::uint16_t Spu::ReverbRegister(int index) const {
    if (index < 0 || index >= 32) Fatal("reverb register %d out of range 0..31", index);
    return reverb_[index];
}

// spec: SPU Control and Status Register, ATTR.
void Spu::SetControl(std::uint16_t value) {
    if (value & 0x000F)
        Fatal("ATTR 0x%04X: the CD (I2SA) and external (I2SB) inputs and their reverb (bits 0..3) are not modelled", value);
    if (value & 0x0040)
        Fatal("ATTR 0x%04X: the SPU interrupt (IRQ9, bit 6) is not modelled", value);
    attr_ = value; // bits 4..5 (transfer mode) have no audible effect: WriteRam is the transfer
}

std::uint16_t Spu::Control() const { return attr_; }

void Spu::ApplyReverbPreset(const SpuReverbPreset& preset) {
    for (int i = 0; i < 32; ++i) reverb_[i] = preset.regs[i];
    SetReverbBase(static_cast<std::uint16_t>((kRamBytes - preset.size) / 8));
}

void Spu::WriteRegister(std::uint32_t offset, std::uint16_t value) {
    if (offset & 1) Fatal("WriteRegister: odd offset 0x%X", offset);
    if (offset < 0x180) {
        int v = static_cast<int>(offset >> 4);
        switch (offset & 0xF) {
        case 0x0: SetVoiceVolumeLeft(v, value); return;
        case 0x2: SetVoiceVolumeRight(v, value); return;
        case 0x4: SetVoicePitch(v, value); return;
        case 0x6: SetVoiceStartAddress(v, value); return;
        case 0x8: SetVoiceAdsr1(v, value); return;
        case 0xA: SetVoiceAdsr2(v, value); return;
        case 0xC: Fatal("WriteRegister: a write to ENVX (voice %d) is not modelled", v);
        case 0xE: SetVoiceLoopAddress(v, value); return;
        }
    }
    if (offset >= 0x1C0 && offset < 0x200) {
        SetReverbRegister(static_cast<int>((offset - 0x1C0) >> 1), value);
        return;
    }
    auto lo = [&](std::uint32_t& mask) { mask = (mask & 0xFF0000) | value; };
    auto hi = [&](std::uint32_t& mask) { mask = (mask & 0x00FFFF) | ((value & 0xFFu) << 16); };
    switch (offset) {
    case 0x180: SetMainVolumeLeft(value); return;
    case 0x182: SetMainVolumeRight(value); return;
    case 0x184: evol_[0] = static_cast<std::int16_t>(value); return;
    case 0x186: evol_[1] = static_cast<std::int16_t>(value); return;
    case 0x188: KeyOn(value); return;
    case 0x18A: KeyOn((value & 0xFFu) << 16); return;
    case 0x18C: KeyOff(value); return;
    case 0x18E: KeyOff((value & 0xFFu) << 16); return;
    case 0x190: lo(pmon_); pmon_ &= 0xFFFFFE; return;
    case 0x192: hi(pmon_); return;
    case 0x194: lo(non_); return;
    case 0x196: hi(non_); return;
    case 0x198: lo(eon_); return;
    case 0x19A: hi(eon_); return;
    case 0x1A2: SetReverbBase(value); return;
    case 0x1AA: SetControl(value); return;
    case 0x1AC:
        if (value != 0x0004) Fatal("WriteRegister: RAM_CTRL 0x%04X, only 0x0004 (one 512 KiB bank) is modelled", value);
        return;
    }
    Fatal("WriteRegister: offset 0x%03X (0x1F801%03X) is not modelled", offset, 0xC00 + offset);
}

// --- voices ----------------------------------------------------------------

// spec: SPU ADPCM Samples, "Sample Data", and CDROM Format,
// "decode_28_nibbles": shift = 12 - (header & 0x0F) with 13..15 acting as 9
// (R2), the filter in bits 4..6 and bit 7 ignored (R21), s = (t << shift) + ((old * f0 + older * f1)
// >> 6), clamped to 16 bits (R1: no +32 - the renders settled it, docs/music-open-ends.md 2).
void Spu::DecodeBlock(const std::uint8_t block[16], std::int16_t out[28], std::int32_t hist[2]) {
    int range = block[0] & 0x0F;
    if (range > 12) range = 9;
    const int filter = (block[0] >> 4) & 0x07;
    if (filter > 4) Fatal("ADPCM block header 0x%02X: filter %d (only 0..4 are described)", block[0], filter);
    std::int32_t old = hist[0], older = hist[1];
    if (filter == 0) {
      for (int b = 0; b < 14; ++b) {
        const std::uint8_t byte = block[2 + b];
        const std::int32_t s0 = static_cast<std::int16_t>((byte & 0x0Fu) << 12) >> range;
        const std::int32_t s1 = static_cast<std::int16_t>((byte & 0xF0u) << 8) >> range;
        out[2 * b] = static_cast<std::int16_t>(s0);
        out[2 * b + 1] = static_cast<std::int16_t>(s1);
        older = s0;
        old = s1;
      }
    } else {
      const std::int32_t f0 = kFilterPos[filter], f1 = kFilterNeg[filter];
      for (int b = 0; b < 14; ++b) {
        const std::uint8_t byte = block[2 + b];
        const std::int32_t t0 = static_cast<std::int16_t>((byte & 0x0Fu) << 12) >> range;
        const std::int32_t s0 = Clamp16(t0 + ((old * f0 + older * f1) >> 6));
        out[2 * b] = static_cast<std::int16_t>(s0);
        older = old;
        old = s0;
        const std::int32_t t1 = static_cast<std::int16_t>((byte & 0xF0u) << 8) >> range;
        const std::int32_t s1 = Clamp16(t1 + ((old * f0 + older * f1) >> 6));
        out[2 * b + 1] = static_cast<std::int16_t>(s1);
        older = old;
        old = s1;
      }
    }
    hist[0] = old;
    hist[1] = older;
}

std::int16_t Spu::GaussTable(int index) { return kGauss[index & 0x1FF]; }

// spec: SPU ADPCM Pitch, "4-Point Gaussian Interpolation" - each product
// shifted separately, as written.
std::int32_t Spu::Interpolate(const std::int16_t s[4], int i) {
  return InterpolateFast(s, i);
}

// Reads and decodes the block at the voice's current address. A loop-start
// flag (bit 2) copies the address to LSAX as the block is read (spec: SPU
// ADPCM Samples, LSAX).
void Spu::LoadBlock(Voice& voice) {
    std::uint8_t block[16];
    const std::uint32_t base = (voice.address * 8) & (kRamBytes - 1);
    const std::uint8_t* const ram_bytes = reinterpret_cast<const std::uint8_t*>(ram_);
    if (base <= kRamBytes - 16) {
      std::memcpy(block, ram_bytes + base, 16);
    } else {
      const std::uint32_t first = kRamBytes - base;
      std::memcpy(block, ram_bytes + base, first);
      std::memcpy(block + first, ram_bytes, 16 - first);
    }
    voice.flags = block[1];
    if (voice.flags & 0x04) voice.lsa = static_cast<std::uint16_t>(voice.address);
    // The filter as DecodeBlock reads it, bits 4..6; bit 7 is not part of it
    // (R21).
    if (((block[0] >> 4) & 0x07) > 4) {
        // R20: a voice that is silent for good (released or never keyed on,
        // envelope at zero) goes on reading SPU RAM wherever its address has
        // walked - the capture buffers, the reverb area - and meets headers
        // that are not ADPCM.
        // Unheard (its OUTX is zero, and key on resets the decoder, R3): the
        // block decodes to silence. Heard, it is the abort below.
        if (voice.phase >= kRelease && voice.adsr.level == 0) {
          std::memset(voice.buf + 3, 0, sizeof(std::int16_t) * 28);
          voice.hist[0] = voice.hist[1] = 0;
          return;
        }
        Fatal("voice %d: ADPCM block at 0x%05X, header 0x%02X: filter %d (only 0..4 are described); start 0x%05X, loop 0x%05X",
              static_cast<int>(&voice - voices_), base, block[0], (block[0] >> 4) & 0x07, voice.ssa * 8u, voice.lsa * 8u);
    }
    DecodeBlock(block, voice.buf + 3, voice.hist);
}

// Shared block-end transition: spec: SPU ADPCM Samples, "Flag Bits":
// bit 0 sets ENDX and jumps to LSAX; with bit 1 clear as well the voice is
// forced to release with the envelope at zero (R4). Otherwise the next block.
void Spu::AdvanceBlockAddress(Voice& voice, int v) {
  if (voice.flags & 0x01) {
    endx_ |= 1u << v;
    voice.address = voice.lsa;
    if ((voice.flags & 0x02) == 0) {
      voice.phase = kRelease;
      voice.adsr.level = 0;
      voice.adsr.counter = 0;
    }
  } else {
    voice.address = (voice.address + 2) & 0xFFFF;
  }
}

void Spu::FinishBlock(Voice& voice, int v) {
  AdvanceBlockAddress(voice, v);
  voice.buf[0] = voice.buf[28];
  voice.buf[1] = voice.buf[29];
  voice.buf[2] = voice.buf[30];
  LoadBlock(voice);
}

// Block advance for a permanently silent voice (phase >= kRelease &&
// adsr.level == 0): updates ENDX, address, flags, LSAX, and forced-release
// phase without decoding ADPCM samples (KeyOnVoice resets buf/hist).
void Spu::FinishBlockSilent(Voice& voice, int v) {
  AdvanceBlockAddress(voice, v);
  const std::uint32_t base = (voice.address * 8) & (kRamBytes - 1);
  voice.flags = static_cast<std::uint8_t>(ram_[base >> 1] >> 8);
  if (voice.flags & 0x04) voice.lsa = static_cast<std::uint16_t>(voice.address);
}

// spec: SPU Voice Flags, KON - "Starts the ADSR Envelope, and automatically
// initializes ADSR Volume to zero"; SSA "is copied to the current address
// upon Key On". The decoder and interpolation histories and the pitch counter
// start from zero (R3).
void Spu::KeyOnVoice(Voice& voice) {
    voice.address = voice.ssa;
    // R18: the voice starts with the pitch counter at sample 3 of the block,
    // so that the interpolation's newest sample is three source samples
    // ahead of where R11 alone puts it (measured against the renders,
    // docs/spu-model.md R18).
    voice.counter = 3u << 12;
    voice.phase = kAttack;
    voice.adsr.level = 0;
    voice.adsr.counter = 0;
    voice.hist[0] = voice.hist[1] = 0;
    voice.buf[0] = voice.buf[1] = voice.buf[2] = 0;
    LoadBlock(voice);
}

// spec: SPU Volume and ADSR Generator, ADSR1/ADSR2 and the envelope
// operation. Phase changes are taken after the step that reaches the target
// (R8); each phase change restarts the rate counter (R7).
void Spu::StepAdsr(Voice& voice) {
    const std::uint16_t a1 = voice.adsr1, a2 = voice.adsr2;
    EnvRate r;
    switch (voice.phase) {
    case kAttack: {
        int shift = (a1 >> 10) & 0x1F, step = (a1 >> 8) & 3;
        r = {(a1 & 0x8000) != 0, false, false, shift, step, shift == 0x1F && step == 3};
        break;
    }
    case kDecay: {
        int shift = (a1 >> 4) & 0x0F;
        r = {true, true, false, shift, 0, false};
        break;
    }
    case kSustain: {
        int shift = (a2 >> 8) & 0x1F, step = (a2 >> 6) & 3;
        r = {(a2 & 0x8000) != 0, (a2 & 0x4000) != 0, false, shift, step, shift == 0x1F && step == 3};
        break;
    }
    case kRelease: {
        int shift = a2 & 0x1F;
        r = {(a2 & 0x20) != 0, true, false, shift, 0, shift == 0x1F};
        break;
    }
    default:
        return;
    }
    if (!EnvTick(voice.adsr.level, voice.adsr.counter, r)) return;
    switch (voice.phase) {
    case kAttack:
        if (voice.adsr.level >= 0x7FFF) {
            voice.phase = kDecay;
            voice.adsr.counter = 0;
        }
        break;
    case kDecay:
        if (voice.adsr.level <= ((a1 & 0x0F) + 1) * 0x800) {
            voice.phase = kSustain;
            voice.adsr.counter = 0;
        }
        break;
    case kRelease:
        if (voice.adsr.level <= 0) voice.phase = kOff;
        break;
    }
}

// spec: SPU Volume and ADSR Generator, "Sweep Volume Mode" through the same
// envelope operation: bit 14 exponential, 13 decrease, 12 negative phase,
// 6..2 shift, 1..0 step.
void Spu::StepVolume(Volume& vol) {
    const std::uint16_t reg = vol.reg;
    if ((reg & 0x8000) == 0) return;
    int shift = (reg >> 2) & 0x1F, step = reg & 3;
    EnvRate r = {(reg & 0x4000) != 0, (reg & 0x2000) != 0, (reg & 0x1000) != 0, shift, step,
                 shift == 0x1F && step == 3};
    EnvTick(vol.env.level, vol.env.counter, r);
}

// spec: SPU Noise Generator.
void Spu::StepNoise() {
    const int shift = (attr_ >> 10) & 0x0F;
    const int step = ((attr_ >> 8) & 3) + 4;
    const std::uint32_t lvl = noise_level_;
    const std::uint32_t parity = ((lvl >> 15) ^ (lvl >> 12) ^ (lvl >> 11) ^ (lvl >> 10) ^ 1) & 1;
    noise_timer_ -= step;
    if (noise_timer_ < 0) {
        noise_level_ = ((lvl << 1) | parity) & 0xFFFF;
        noise_timer_ += 0x20000 >> shift;
        if (noise_timer_ < 0) noise_timer_ += 0x20000 >> shift;
    }
}

// --- reverb ----------------------------------------------------------------

// Pre-normalized reverb tap pointers for one Render() call: all 14 offsets per
// channel are reduced modulo the work-area span once up front, eliminating 14
// integer divisions per sample. Exact R12 saturation order is preserved at
// every intermediate step in StepChannel().
struct Spu::ReverbCtx {
  std::uint16_t* taps[2][14];
  std::uint16_t* ram_base;
  std::uint16_t* ram_end;
  std::uint32_t base_bytes;
  std::uint32_t size_bytes;
  std::int32_t v_in[2];
  std::int32_t wall;
  std::int32_t iir;
  std::int32_t v_comb1, v_comb2, v_comb3, v_comb4;
  std::int32_t v_apf1, v_apf2;
  bool write_en;

// Single source of truth for the exact R12 saturation-order reverb step.
#define BOF3_STEP_REVERB_CH(OutVar, ChExpr, InExpr, JExpr)                                         \
  std::int16_t OutVar;                                                                             \
  do {                                                                                             \
    std::uint16_t* const* const tp_ = taps[(ChExpr)];                                              \
    const int j_ = (JExpr);                                                                        \
    const std::int32_t in_ = Mul15(v_in[(ChExpr)], (InExpr));                                      \
    const std::int32_t d_same_ = static_cast<std::int16_t>(tp_[0][j_]);                            \
    const std::int32_t same_prev_ = static_cast<std::int16_t>(tp_[1][j_]);                         \
    const std::int32_t d_diff_ = static_cast<std::int16_t>(tp_[3][j_]);                            \
    {                                                                                              \
      const std::int32_t x_ = Clamp16(Clamp16(in_ + Mul15(d_same_, wall)) - same_prev_);           \
      if (write_en) tp_[2][j_] = static_cast<std::uint16_t>(Clamp16(Mul15(x_, iir) + same_prev_)); \
    }                                                                                              \
    const std::int32_t diff_prev_ = static_cast<std::int16_t>(tp_[4][j_]);                         \
    const std::int32_t c1_ = static_cast<std::int16_t>(tp_[6][j_]);                                \
    {                                                                                              \
      const std::int32_t x_ = Clamp16(Clamp16(in_ + Mul15(d_diff_, wall)) - diff_prev_);           \
      if (write_en) tp_[5][j_] = static_cast<std::uint16_t>(Clamp16(Mul15(x_, iir) + diff_prev_)); \
    }                                                                                              \
    const std::int32_t c2_ = static_cast<std::int16_t>(tp_[7][j_]);                                \
    const std::int32_t c3_ = static_cast<std::int16_t>(tp_[8][j_]);                                \
    const std::int32_t c4_ = static_cast<std::int16_t>(tp_[9][j_]);                                \
    const std::int32_t a1_ = static_cast<std::int16_t>(tp_[10][j_]);                               \
    const std::int32_t a2_ = static_cast<std::int16_t>(tp_[12][j_]);                               \
    std::int32_t out_ = Mul15(v_comb1, c1_);                                                       \
    out_ = Clamp16(out_ + Mul15(v_comb2, c2_));                                                    \
    out_ = Clamp16(out_ + Mul15(v_comb3, c3_));                                                    \
    out_ = Clamp16(out_ + Mul15(v_comb4, c4_));                                                    \
    out_ = Clamp16(out_ - Mul15(v_apf1, a1_));                                                     \
    if (write_en) tp_[11][j_] = static_cast<std::uint16_t>(out_);                                  \
    out_ = Clamp16(Mul15(out_, v_apf1) + a1_);                                                     \
    out_ = Clamp16(out_ - Mul15(v_apf2, a2_));                                                     \
    if (write_en) tp_[13][j_] = static_cast<std::uint16_t>(out_);                                  \
    out_ = Clamp16(Mul15(out_, v_apf2) + a2_);                                                     \
    OutVar = static_cast<std::int16_t>(out_);                                                      \
  } while (0)

  // One channel's 22,050 Hz step, in the order of spec: SPU Internal State
  // Machine, "Reverb Computation Order"; every product and sum saturated to
  // 16 bits (R12).
  inline std::int16_t StepChannel(int ch, std::int32_t input, int j) const noexcept {
    BOF3_STEP_REVERB_CH(res, ch, input, j);
    return res;
  }

  inline void AdvanceBy(int pairs, std::uint32_t& reverb_address) noexcept {
    for (int c = 0; c < 2; ++c) {
      for (int k = 0; k < 14; ++k) {
        taps[c][k] += pairs;
        if (taps[c][k] == ram_end) taps[c][k] = ram_base;
      }
    }
    reverb_address += static_cast<std::uint32_t>(pairs) * 2u;
    if (reverb_address >= kRamBytes) reverb_address -= size_bytes;
  }

// Each ISA variant compiles the entire reverb block loop under its own target
// attribute so Dot20 and the R12 reverb step inline together with zero
// per-sample calls or vzeroupper transitions.
#define BOF3_DEFINE_REVERB_BLOCK(FnName, TargetAttr, DotFn)                                                           \
  TargetAttr void FnName(int block_frames, const std::int32_t* wet_l, const std::int32_t* wet_r, std::int16_t* rev_l, \
                         std::int16_t* rev_r, std::int16_t rev_in_half[2][2][64], std::int16_t rev_out_half[2][64],   \
                         const std::int16_t evol[2], std::uint32_t& tick, std::uint32_t& reverb_address) noexcept {   \
    int f = 0;                                                                                                        \
    unsigned t = tick;                                                                                                \
    const std::int32_t evol_l = evol[0];                                                                              \
    const std::int32_t evol_r = evol[1];                                                                              \
    if ((t & 1u) != 0 && f < block_frames) {                                                                          \
      const unsigned h = (t >> 1) & 31u;                                                                              \
      const std::int16_t wl = static_cast<std::int16_t>(Clamp16(wet_l[f]));                                           \
      const std::int16_t wr = static_cast<std::int16_t>(Clamp16(wet_r[f]));                                           \
      rev_in_half[0][1][h] = rev_in_half[0][1][h + 32] = wl;                                                          \
      rev_in_half[1][1][h] = rev_in_half[1][1][h + 32] = wr;                                                          \
      const unsigned h19 = (h - 19u) & 31u;                                                                           \
      const unsigned h9 = (h - 9u) & 31u;                                                                             \
      const std::int32_t acc_in =                                                                                     \
          DotFn(&rev_in_half[1][1][h19]) + static_cast<std::int32_t>(rev_in_half[1][0][h9]) * 0x4000;                 \
      BOF3_STEP_REVERB_CH(out_r, 1, Clamp16(acc_in >> 15), 0);                                                        \
      rev_out_half[1][h] = rev_out_half[1][h + 32] = out_r;                                                           \
      for (int c = 0; c < 2; ++c) {                                                                                   \
        for (int k = 0; k < 14; ++k) {                                                                                \
          if (++taps[c][k] == ram_end) taps[c][k] = ram_base;                                                         \
        }                                                                                                             \
      }                                                                                                               \
      reverb_address += 2u;                                                                                           \
      if (reverb_address >= kRamBytes) reverb_address -= size_bytes;                                                  \
      rev_l[f] = static_cast<std::int16_t>(Mul15(rev_out_half[0][h9], evol_l));                                       \
      rev_r[f] = static_cast<std::int16_t>(Mul15(Clamp16(DotFn(&rev_out_half[1][h19]) >> 14), evol_r));               \
      ++f;                                                                                                            \
      ++t;                                                                                                            \
    }                                                                                                                 \
    int rem_pairs = (block_frames - f) >> 1;                                                                          \
    unsigned h = (t >> 1) & 31u;                                                                                      \
    while (rem_pairs > 0) {                                                                                           \
      int safe = rem_pairs;                                                                                           \
      for (int c = 0; c < 2; ++c) {                                                                                   \
        for (int k = 0; k < 14; ++k) {                                                                                \
          const int dist = static_cast<int>(ram_end - taps[c][k]);                                                    \
          if (dist < safe) safe = dist;                                                                               \
        }                                                                                                             \
      }                                                                                                               \
      for (int j = 0; j < safe; ++j) {                                                                                \
        const unsigned h19 = (h - 19u) & 31u;                                                                         \
        const unsigned h10 = (h - 10u) & 31u;                                                                         \
        const unsigned h9 = (h - 9u) & 31u;                                                                           \
        {                                                                                                             \
          const std::int16_t wl = static_cast<std::int16_t>(Clamp16(wet_l[f]));                                       \
          const std::int16_t wr = static_cast<std::int16_t>(Clamp16(wet_r[f]));                                       \
          rev_in_half[0][0][h] = rev_in_half[0][0][h + 32] = wl;                                                      \
          rev_in_half[1][0][h] = rev_in_half[1][0][h + 32] = wr;                                                      \
          const std::int32_t acc_in =                                                                                 \
              DotFn(&rev_in_half[0][0][h19]) + static_cast<std::int32_t>(rev_in_half[0][1][h10]) * 0x4000;            \
          BOF3_STEP_REVERB_CH(out_l, 0, Clamp16(acc_in >> 15), j);                                                    \
          rev_out_half[0][h] = rev_out_half[0][h + 32] = out_l;                                                       \
          rev_l[f] = static_cast<std::int16_t>(Mul15(Clamp16(DotFn(&rev_out_half[0][h19]) >> 14), evol_l));           \
          rev_r[f] = static_cast<std::int16_t>(Mul15(rev_out_half[1][h10], evol_r));                                  \
        }                                                                                                             \
        {                                                                                                             \
          const std::int16_t wl = static_cast<std::int16_t>(Clamp16(wet_l[f + 1]));                                   \
          const std::int16_t wr = static_cast<std::int16_t>(Clamp16(wet_r[f + 1]));                                   \
          rev_in_half[0][1][h] = rev_in_half[0][1][h + 32] = wl;                                                      \
          rev_in_half[1][1][h] = rev_in_half[1][1][h + 32] = wr;                                                      \
          const std::int32_t acc_in =                                                                                 \
              DotFn(&rev_in_half[1][1][h19]) + static_cast<std::int32_t>(rev_in_half[1][0][h9]) * 0x4000;             \
          BOF3_STEP_REVERB_CH(out_r, 1, Clamp16(acc_in >> 15), j);                                                    \
          rev_out_half[1][h] = rev_out_half[1][h + 32] = out_r;                                                       \
          rev_l[f + 1] = static_cast<std::int16_t>(Mul15(rev_out_half[0][h9], evol_l));                               \
          rev_r[f + 1] = static_cast<std::int16_t>(Mul15(Clamp16(DotFn(&rev_out_half[1][h19]) >> 14), evol_r));       \
        }                                                                                                             \
        f += 2;                                                                                                       \
        h = (h + 1u) & 31u;                                                                                           \
      }                                                                                                               \
      for (int c = 0; c < 2; ++c) {                                                                                   \
        for (int k = 0; k < 14; ++k) {                                                                                \
          taps[c][k] += safe;                                                                                         \
          if (taps[c][k] == ram_end) taps[c][k] = ram_base;                                                           \
        }                                                                                                             \
      }                                                                                                               \
      reverb_address += static_cast<std::uint32_t>(safe) * 2u;                                                        \
      if (reverb_address >= kRamBytes) reverb_address -= size_bytes;                                                  \
      t += static_cast<unsigned>(safe) * 2u;                                                                          \
      rem_pairs -= safe;                                                                                              \
    }                                                                                                                 \
    if (f < block_frames) {                                                                                           \
      const unsigned h19 = (h - 19u) & 31u;                                                                           \
      const unsigned h10 = (h - 10u) & 31u;                                                                           \
      const std::int16_t wl = static_cast<std::int16_t>(Clamp16(wet_l[f]));                                           \
      const std::int16_t wr = static_cast<std::int16_t>(Clamp16(wet_r[f]));                                           \
      rev_in_half[0][0][h] = rev_in_half[0][0][h + 32] = wl;                                                          \
      rev_in_half[1][0][h] = rev_in_half[1][0][h + 32] = wr;                                                          \
      const std::int32_t acc_in =                                                                                     \
          DotFn(&rev_in_half[0][0][h19]) + static_cast<std::int32_t>(rev_in_half[0][1][h10]) * 0x4000;                \
      BOF3_STEP_REVERB_CH(out_l, 0, Clamp16(acc_in >> 15), 0);                                                        \
      rev_out_half[0][h] = rev_out_half[0][h + 32] = out_l;                                                           \
      rev_l[f] = static_cast<std::int16_t>(Mul15(Clamp16(DotFn(&rev_out_half[0][h19]) >> 14), evol_l));               \
      rev_r[f] = static_cast<std::int16_t>(Mul15(rev_out_half[1][h10], evol_r));                                      \
      ++t;                                                                                                            \
    }                                                                                                                 \
    tick = t;                                                                                                         \
  }

  BOF3_DEFINE_REVERB_BLOCK(RenderBlockScalar, , Dot20Scalar)
#if BOF3_SIMD_X86
  BOF3_DEFINE_REVERB_BLOCK(RenderBlockSse2, BOF3_SIMD_TARGET("sse2"), Dot20Sse2)
  BOF3_DEFINE_REVERB_BLOCK(RenderBlockAvx2, BOF3_SIMD_TARGET("avx2"), Dot20Avx2)
#elif BOF3_SIMD_ARM64
  BOF3_DEFINE_REVERB_BLOCK(RenderBlockNeon, , Dot20Neon)
#endif
#undef BOF3_DEFINE_REVERB_BLOCK
#undef BOF3_STEP_REVERB_CH
};

void Spu::InitReverbCtx(ReverbCtx& ctx) {
  if (reverb_[vIIR] == 0x8000)
    Fatal("reverb vIIR = -8000h: the negation the spec describes under \"Bug\" is not modelled");

  auto reg = [this](int i) { return static_cast<std::int32_t>(reverb_[i]); };
  auto vol = [this](int i) { return static_cast<std::int32_t>(static_cast<std::int16_t>(reverb_[i])); };

  const std::int32_t base_h = static_cast<std::int32_t>(esa_) * 4;
  const std::int32_t end_h = static_cast<std::int32_t>(kRamBytes >> 1);
  const std::int32_t span_h = end_h - base_h;
  const std::int32_t cur_h = static_cast<std::int32_t>(reverb_address_ >> 1);

  ctx.ram_base = ram_ + base_h;
  ctx.ram_end = ram_ + end_h;
  ctx.base_bytes = static_cast<std::uint32_t>(base_h) * 2u;
  ctx.size_bytes = static_cast<std::uint32_t>(span_h) * 2u;
  ctx.v_in[0] = vol(vLIN);
  ctx.v_in[1] = vol(vRIN);
  ctx.wall = vol(vWALL);
  ctx.iir = vol(vIIR);
  ctx.v_comb1 = vol(vCOMB1);
  ctx.v_comb2 = vol(vCOMB2);
  ctx.v_comb3 = vol(vCOMB3);
  ctx.v_comb4 = vol(vCOMB4);
  ctx.v_apf1 = vol(vAPF1);
  ctx.v_apf2 = vol(vAPF2);
  ctx.write_en = (attr_ & 0x0080) != 0;

  auto tap_ptr = [&](std::int32_t off_h) -> std::uint16_t* {
    std::int32_t rel = (cur_h - base_h + off_h) % span_h;
    if (rel < 0) rel += span_h;
    return ram_ + base_h + rel;
  };

  for (int ch = 0; ch < 2; ++ch) {
    const int mSAME = ch ? mRSAME : mLSAME;
    const int dSAME = ch ? dRSAME : dLSAME;
    const int mDIFF = ch ? mRDIFF : mLDIFF;
    const int dDIFF = ch ? dLDIFF : dRDIFF;
    const int mCOMB1 = ch ? mRCOMB1 : mLCOMB1;
    const int mCOMB2 = ch ? mRCOMB2 : mLCOMB2;
    const int mCOMB3 = ch ? mRCOMB3 : mLCOMB3;
    const int mCOMB4 = ch ? mRCOMB4 : mLCOMB4;
    const int mAPF1 = ch ? mRAPF1 : mLAPF1;
    const int mAPF2 = ch ? mRAPF2 : mLAPF2;

    ctx.taps[ch][0] = tap_ptr(reg(dSAME) * 4);
    ctx.taps[ch][1] = tap_ptr(reg(mSAME) * 4 - 1);
    ctx.taps[ch][2] = tap_ptr(reg(mSAME) * 4);
    ctx.taps[ch][3] = tap_ptr(reg(dDIFF) * 4);
    ctx.taps[ch][4] = tap_ptr(reg(mDIFF) * 4 - 1);
    ctx.taps[ch][5] = tap_ptr(reg(mDIFF) * 4);
    ctx.taps[ch][6] = tap_ptr(reg(mCOMB1) * 4);
    ctx.taps[ch][7] = tap_ptr(reg(mCOMB2) * 4);
    ctx.taps[ch][8] = tap_ptr(reg(mCOMB3) * 4);
    ctx.taps[ch][9] = tap_ptr(reg(mCOMB4) * 4);
    ctx.taps[ch][10] = tap_ptr((reg(mAPF1) - reg(dAPF1)) * 4);
    ctx.taps[ch][11] = tap_ptr(reg(mAPF1) * 4);
    ctx.taps[ch][12] = tap_ptr((reg(mAPF2) - reg(dAPF2)) * 4);
    ctx.taps[ch][13] = tap_ptr(reg(mAPF2) * 4);
  }
}

// --- the sample loop -------------------------------------------------------

// Key off, then key on (R9), latched from the writes since the last sample;
// a key on acts kKeyOnLatency samples after its write (R19). Once a sample,
// first, in Render and in Skip alike.
void Spu::LatchKeys() {
    if (pending_key_on_) {
      std::uint32_t m = pending_key_on_;
      key_on_wait_mask_ |= m;
      while (m) {
        const int v = __builtin_ctz(m);
        m &= m - 1;
        key_on_wait_[v] = kKeyOnLatency + 1;
      }
        pending_key_on_ = 0;
    }
    if (pending_key_off_) {
      std::uint32_t m = pending_key_off_;
      while (m) {
        const int v = __builtin_ctz(m);
        m &= m - 1;
        Voice& voice = voices_[v];
        if (voice.phase < kRelease) {
          voice.phase = kRelease;
          voice.adsr.counter = 0;
        }
      }
        pending_key_off_ = 0;
    }
    if (key_on_wait_mask_) {
      std::uint32_t m = key_on_wait_mask_;
      while (m) {
        const int v = __builtin_ctz(m);
        m &= m - 1;
        if (--key_on_wait_[v] != 0) continue;
        key_on_wait_mask_ &= ~(1u << v);
        KeyOnVoice(voices_[v]);
        endx_ &= ~(1u << v);
      }
    }
}

bool Spu::CanUseBlockPath(int block_frames) const {
  if ((pending_key_on_ | pending_key_off_ | key_on_wait_mask_ | pmon_) != 0) return false;
  const bool rev_write = (attr_ & 0x0080) != 0;
  const std::uint32_t rev_base = static_cast<std::uint32_t>(esa_) * 8u;
  if (rev_write && rev_base < 0x1000u) return false;
  const std::uint32_t hi_limit = rev_write ? rev_base : kRamBytes;
  const std::uint32_t bf = static_cast<std::uint32_t>(block_frames);
  for (int v = 0; v < kVoices; ++v) {
    const Voice& voice = voices_[v];
    const std::uint32_t step = voice.pitch > 0x3FFF ? 0x4000u : static_cast<std::uint32_t>(voice.pitch);
    if (step == 0) continue;
    const std::uint32_t max_counter = voice.counter + step * bf;
    if (max_counter < (28u << 12)) continue;
    const std::uint32_t span = ((max_counter / (28u << 12)) + 1u) * 16u;
    const std::uint32_t addr_bytes = (voice.address * 8u) & (kRamBytes - 1u);
    const std::uint32_t lsa_bytes = (static_cast<std::uint32_t>(voice.lsa) * 8u) & (kRamBytes - 1u);
    if (addr_bytes < 0x1000u || lsa_bytes < 0x1000u) return false;
    if (span > hi_limit || addr_bytes > hi_limit - span || lsa_bytes > hi_limit - span) return false;
  }
  return true;
}

void Spu::RenderSilentVoiceBlock(Voice& voice, int v, int block_frames, std::uint32_t cap_start) {
  voice.out = 0;
  if (v == 1 || v == 3) {
    ZeroCaptureRange(ram_, (v == 1) ? (0x800 >> 1) : (0xC00 >> 1), cap_start, block_frames);
  }
  if (voice.vol[0].reg & 0x8000u) {
    for (int f = 0; f < block_frames; ++f) StepVolume(voice.vol[0]);
  }
  if (voice.vol[1].reg & 0x8000u) {
    for (int f = 0; f < block_frames; ++f) StepVolume(voice.vol[1]);
  }
  const std::uint32_t step = voice.pitch > 0x3FFF ? 0x4000u : static_cast<std::uint32_t>(voice.pitch);
  if (step == 0) return;
  const std::uint32_t adv = step * static_cast<std::uint32_t>(block_frames);
  if (voice.counter + adv < (28u << 12)) {
    voice.counter += adv;
    return;
  }
  std::uint32_t counter = voice.counter;
  for (int f = 0; f < block_frames; ++f) {
    if (voice.phase != kOff) StepAdsr(voice);
    counter += step;
    if (counter >= (28u << 12)) {
      counter -= (28u << 12);
      FinishBlockSilent(voice, v);
    }
  }
  voice.counter = counter;
}

int Spu::RenderConstVoiceBlock(Voice& voice, int v, int block_frames, std::uint32_t cap_start, std::int32_t* acc_l,
                               std::int32_t* acc_r, int isa_kind, std::int32_t& last_out) {
  const AdsrParams ap = ComputeAdsrParams(voice.phase, voice.adsr1, voice.adsr2);
  const std::uint32_t inc = (ap.exp_inc && voice.adsr.level > 0x6000) ? ap.inc_hi : ap.inc_lo;
  if (voice.adsr.counter + static_cast<std::uint32_t>(block_frames) * inc >= 0x8000u) return 0;

  std::int16_t voice_out[kBlock];
  const std::uint32_t step = voice.pitch > 0x3FFF ? 0x4000u : static_cast<std::uint32_t>(voice.pitch);
  const std::int32_t adsr_level = voice.adsr.level;
  const std::int32_t vol_l = voice.vol[0].env.level;
  const std::int32_t vol_r = voice.vol[1].env.level;
  const int phase = voice.phase;
  const std::uint32_t adsr_counter = voice.adsr.counter;
  std::uint32_t counter = voice.counter;
  int f = 0;
  bool broke = false;

  while (f < block_frames) {
    switch (isa_kind) {
#if BOF3_SIMD_X86
      case kIsaAvx2:
        f = VoiceRunConstAvx2(voice.buf, counter, step, f, block_frames, adsr_level, vol_l, vol_r, acc_l, acc_r,
                              voice_out);
        break;
      case kIsaSse2:
        f = VoiceRunConstSse2(voice.buf, counter, step, f, block_frames, adsr_level, vol_l, vol_r, acc_l, acc_r,
                              voice_out);
        break;
#elif BOF3_SIMD_ARM64
      case kIsaNeon:
        f = VoiceRunConstNeon(voice.buf, counter, step, f, block_frames, adsr_level, vol_l, vol_r, acc_l, acc_r,
                              voice_out);
        break;
#endif
      default:
        f = VoiceRunConstScalar(voice.buf, counter, step, f, block_frames, adsr_level, vol_l, vol_r, acc_l, acc_r,
                                voice_out);
        break;
    }
    if (counter >= (28u << 12)) {
      counter -= (28u << 12);
      voice.adsr.counter = adsr_counter + static_cast<std::uint32_t>(f) * inc;
      FinishBlock(voice, v);
      if (voice.phase != phase || voice.adsr.level != adsr_level) {
        broke = true;
        break;
      }
    }
  }

  if (f > 0) {
    last_out = voice_out[f - 1];
    if (v == 1 || v == 3) {
      CopyCaptureRange(ram_, (v == 1) ? (0x800 >> 1) : (0xC00 >> 1), cap_start, voice_out, f);
    }
  }
  voice.counter = counter;
  if (!broke) {
    voice.adsr.counter = adsr_counter + static_cast<std::uint32_t>(block_frames) * inc;
    voice.out = last_out;
    return block_frames;
  }
  return f;
}

void Spu::RenderActiveVoiceBlock(Voice& voice, int v, int block_frames, std::uint32_t cap_start,
                                 const std::int16_t* noise_buf, std::int32_t* acc_l, std::int32_t* acc_r,
                                 int isa_kind) {
  const bool is_noise = ((non_ >> v) & 1u) != 0;
  const bool in_mix = ((mix_mask_ >> v) & 1u) != 0;
  const bool vol_sweep = ((voice.vol[0].reg | voice.vol[1].reg) & 0x8000u) != 0;
  const bool capture_v = (v == 1 || v == 3);
  const std::uint32_t cap_base = (v == 1) ? (0x800 >> 1) : (0xC00 >> 1);
  const std::uint32_t step = voice.pitch > 0x3FFF ? 0x4000u : static_cast<std::uint32_t>(voice.pitch);

  std::int32_t last_out = 0;
  int f = 0;
  if (!is_noise && !vol_sweep && in_mix && voice.adsr.level != 0) {
    f = RenderConstVoiceBlock(voice, v, block_frames, cap_start, acc_l, acc_r, isa_kind, last_out);
    if (f == block_frames) return;
  }

  int phase = voice.phase;
  std::int32_t adsr_level = voice.adsr.level;
  std::uint32_t adsr_counter = voice.adsr.counter;
  std::uint32_t counter = voice.counter;
  const std::uint16_t a1 = voice.adsr1;
  const std::uint16_t a2 = voice.adsr2;
  AdsrParams ap = ComputeAdsrParams(phase, a1, a2);

  for (; f < block_frames; ++f) {
    std::int32_t out = 0;
    if (adsr_level != 0) {
      const std::int32_t sample =
          is_noise ? static_cast<std::int32_t>(noise_buf[f])
                   : InterpolateFast(voice.buf + (counter >> 12), static_cast<int>((counter >> 4) & 0xFF));
      out = (sample * adsr_level) >> 15;
    }
    last_out = out;
    if (capture_v) {
      ram_[cap_base + ((cap_start + static_cast<std::uint32_t>(f)) & 0x1FFu)] =
          static_cast<std::uint16_t>(Clamp16(out));
    }
    StepAdsrFast(phase, adsr_level, adsr_counter, ap, a1, a2);
    const std::int32_t left = (out * voice.vol[0].env.level) >> 15;
    const std::int32_t right = (out * voice.vol[1].env.level) >> 15;
    if (vol_sweep) {
      StepVolume(voice.vol[0]);
      StepVolume(voice.vol[1]);
    }
    if (in_mix) {
      acc_l[f] += left;
      acc_r[f] += right;
    }
    counter += step;
    if (counter >= (28u << 12)) {
      counter -= (28u << 12);
      voice.phase = phase;
      voice.adsr.level = adsr_level;
      voice.adsr.counter = adsr_counter;
      FinishBlock(voice, v);
      if (voice.phase != phase || voice.adsr.level != adsr_level) {
        phase = voice.phase;
        adsr_level = voice.adsr.level;
        adsr_counter = voice.adsr.counter;
        ap = ComputeAdsrParams(phase, a1, a2);
      }
    }
  }
  voice.phase = phase;
  voice.adsr.level = adsr_level;
  voice.adsr.counter = adsr_counter;
  voice.counter = counter;
  voice.out = last_out;
}

void Spu::RenderVoicesBlock(int block_frames, std::int32_t* dry_l, std::int32_t* dry_r, std::int32_t* wet_l,
                            std::int32_t* wet_r, int isa_kind) {
  std::int16_t noise_buf[kBlock];
  if (non_ != 0) {
    for (int f = 0; f < block_frames; ++f) {
      StepNoise();
      noise_buf[f] = static_cast<std::int16_t>(noise_level_);
    }
  } else {
    for (int f = 0; f < block_frames; ++f) StepNoise();
  }

  std::memset(dry_l, 0, static_cast<std::size_t>(block_frames) * sizeof(std::int32_t));
  std::memset(dry_r, 0, static_cast<std::size_t>(block_frames) * sizeof(std::int32_t));
  std::memset(wet_l, 0, static_cast<std::size_t>(block_frames) * sizeof(std::int32_t));
  std::memset(wet_r, 0, static_cast<std::size_t>(block_frames) * sizeof(std::int32_t));

  const std::uint32_t cap_start = capture_index_;
  ZeroCaptureRange(ram_, 0x000 >> 1, cap_start, block_frames);
  ZeroCaptureRange(ram_, 0x400 >> 1, cap_start, block_frames);

  for (int v = 0; v < kVoices; ++v) {
    Voice& voice = voices_[v];
    if (voice.phase == kOff && voice.adsr.level == 0) {
      RenderSilentVoiceBlock(voice, v, block_frames, cap_start);
      continue;
    }
    const bool in_rev = (((mix_mask_ & eon_) >> v) & 1u) != 0;
    RenderActiveVoiceBlock(voice, v, block_frames, cap_start, noise_buf, in_rev ? wet_l : dry_l, in_rev ? wet_r : dry_r,
                           isa_kind);
  }

  if ((mix_mask_ & eon_) != 0) {
    for (int f = 0; f < block_frames; ++f) {
      dry_l[f] += wet_l[f];
      dry_r[f] += wet_r[f];
    }
  }
  capture_index_ = (cap_start + static_cast<std::uint32_t>(block_frames)) & 0x1FFu;
}

void Spu::RenderBlock(std::int16_t* stereo, int block_frames, ReverbCtx& rev_ctx, int isa_kind) {
  // Stack arrays total 1,280 bytes (< 2 KB game-task stack budget).
  alignas(32) std::int32_t dry_l[kBlock];
  alignas(32) std::int32_t dry_r[kBlock];
  alignas(32) std::int32_t wet_l[kBlock];
  alignas(32) std::int32_t wet_r[kBlock];
  alignas(32) std::int16_t rev_l[kBlock];
  alignas(32) std::int16_t rev_r[kBlock];

  RenderVoicesBlock(block_frames, dry_l, dry_r, wet_l, wet_r, isa_kind);

  switch (isa_kind) {
#if BOF3_SIMD_X86
    case kIsaAvx2:
      rev_ctx.RenderBlockAvx2(block_frames, wet_l, wet_r, rev_l, rev_r, rev_in_half_, rev_out_half_, evol_, tick_,
                              reverb_address_);
      break;
    case kIsaSse2:
      rev_ctx.RenderBlockSse2(block_frames, wet_l, wet_r, rev_l, rev_r, rev_in_half_, rev_out_half_, evol_, tick_,
                              reverb_address_);
      break;
#elif BOF3_SIMD_ARM64
    case kIsaNeon:
      rev_ctx.RenderBlockNeon(block_frames, wet_l, wet_r, rev_l, rev_r, rev_in_half_, rev_out_half_, evol_, tick_,
                              reverb_address_);
      break;
#endif
    default:
      rev_ctx.RenderBlockScalar(block_frames, wet_l, wet_r, rev_l, rev_r, rev_in_half_, rev_out_half_, evol_, tick_,
                                reverb_address_);
      break;
  }

  const bool muted = (attr_ & 0x4000u) == 0;
  const bool main_sweep = ((main_vol_[0].reg | main_vol_[1].reg) & 0x8000u) != 0;
  if (!main_sweep) {
    if (muted) {
      std::memset(stereo, 0, static_cast<std::size_t>(block_frames) * 2u * sizeof(std::int16_t));
      return;
    }
    const std::int32_t mvol_l = main_vol_[0].env.level;
    const std::int32_t mvol_r = main_vol_[1].env.level;
    switch (isa_kind) {
#if BOF3_SIMD_X86
      case kIsaAvx2:
        MixStereoFixedAvx2(stereo, block_frames, dry_l, dry_r, rev_l, rev_r, mvol_l, mvol_r);
        break;
      case kIsaSse2:
        MixStereoFixedSse2(stereo, block_frames, dry_l, dry_r, rev_l, rev_r, mvol_l, mvol_r);
        break;
#elif BOF3_SIMD_ARM64
      case kIsaNeon:
        MixStereoFixedNeon(stereo, block_frames, dry_l, dry_r, rev_l, rev_r, mvol_l, mvol_r);
        break;
#endif
      default:
        MixStereoFixedScalar(stereo, block_frames, dry_l, dry_r, rev_l, rev_r, mvol_l, mvol_r);
        break;
    }
    return;
  }

  for (int f = 0; f < block_frames; ++f) {
    std::int32_t ml = Mul15(Clamp16(Clamp16(dry_l[f]) + rev_l[f]), main_vol_[0].env.level);
    std::int32_t mr = Mul15(Clamp16(Clamp16(dry_r[f]) + rev_r[f]), main_vol_[1].env.level);
    if (muted) ml = mr = 0;
    stereo[2 * f] = static_cast<std::int16_t>(ml);
    stereo[2 * f + 1] = static_cast<std::int16_t>(mr);
    StepVolume(main_vol_[0]);
    StepVolume(main_vol_[1]);
  }
}

void Spu::RenderSample(std::int16_t* stereo_pair, ReverbCtx& rev_ctx, int isa_kind) {
  LatchKeys();

  StepNoise();  // R13: once per sample, before the voices read it

  std::int32_t dry[2] = {0, 0};
  std::int32_t wet[2] = {0, 0};
  std::int32_t prev_out = 0;
  for (int v = 0; v < kVoices; ++v) {
    Voice& voice = voices_[v];

    // The sample: noise, or the Gaussian over the four most recent
    // ADPCM samples at the pitch counter (R11). OUTX = sample x ENVX.
    std::int32_t out = 0;
    if (voice.adsr.level != 0) {
      std::int32_t sample;
      if ((non_ >> v) & 1) {
        sample = static_cast<std::int16_t>(noise_level_);
      } else {
        const int index = static_cast<int>(voice.counter >> 12);
        sample = InterpolateFast(voice.buf + index, static_cast<int>((voice.counter >> 4) & 0xFF));
      }
      out = (sample * voice.adsr.level) >> 15;
    }
    voice.out = out;
    StepAdsr(voice);  // R14: the level used above is the one before this tick's step

    const std::int32_t left = (out * voice.vol[0].env.level) >> 15;
    const std::int32_t right = (out * voice.vol[1].env.level) >> 15;
    StepVolume(voice.vol[0]);
    StepVolume(voice.vol[1]);
    if ((mix_mask_ >> v) & 1) {
      dry[0] += left;
      dry[1] += right;
      if ((eon_ >> v) & 1) {
        wet[0] += left;
        wet[1] += right;
      }
    }

    // spec: SPU ADPCM Pitch, "Pitch Counter".
    std::int32_t step = voice.pitch;
    if ((pmon_ >> v) & 1) {
      const std::int32_t factor = prev_out + 0x8000;
      step = static_cast<std::int16_t>(voice.pitch);
      step = (step * factor) >> 15;
      step &= 0xFFFF;
    }
    if (step > 0x3FFF) step = 0x4000;
    voice.counter += static_cast<std::uint32_t>(step);
    if (voice.counter >= (28u << 12)) {
      voice.counter -= 28u << 12;
      FinishBlock(voice, v);
    }
    prev_out = out;
  }

  // spec: SPU Memory layout - the capture buffers: CD left/right (no CD
  // input is modelled: silence) and voices 1 and 3 after the envelope.
  ram_[(0x000 >> 1) + capture_index_] = 0;
  ram_[(0x400 >> 1) + capture_index_] = 0;
  ram_[(0x800 >> 1) + capture_index_] = static_cast<std::uint16_t>(Clamp16(voices_[1].out));
  ram_[(0xC00 >> 1) + capture_index_] = static_cast<std::uint16_t>(Clamp16(voices_[3].out));
  capture_index_ = (capture_index_ + 1) & 0x1FF;

  // Reverb: parity-mirrored 20-tap FIR downsample + direct-pointer reverb
  // step + parity-collapsed upsample.
  const unsigned t = tick_;
  const unsigned p = t & 1u;
  const unsigned h = (t >> 1) & 31u;
  rev_in_half_[0][p][h] = rev_in_half_[0][p][h + 32] = static_cast<std::int16_t>(Clamp16(wet[0]));
  rev_in_half_[1][p][h] = rev_in_half_[1][p][h + 32] = static_cast<std::int16_t>(Clamp16(wet[1]));
  const int ch = static_cast<int>(p);
  const unsigned h19 = (h - 19u) & 31u;
  const unsigned h_odd = ((t - 19u) >> 1) & 31u;
  {
    const std::int32_t acc = Dot20Dispatch(isa_kind, &rev_in_half_[ch][p][h19]) +
                             static_cast<std::int32_t>(rev_in_half_[ch][p ^ 1u][h_odd]) * 0x4000;
    const std::int16_t rev_out = rev_ctx.StepChannel(ch, Clamp16(acc >> 15), 0);
    rev_out_half_[ch][h] = rev_out_half_[ch][h + 32] = rev_out;
  }
  if (ch == 1) rev_ctx.AdvanceBy(1, reverb_address_);

  std::int32_t rev[2];
  for (int c = 0; c < 2; ++c) {
    if (static_cast<unsigned>(c) == p) {
      rev[c] = Mul15(Clamp16(Dot20Dispatch(isa_kind, &rev_out_half_[c][h19]) >> 14), evol_[c]);
    } else {
      rev[c] = Mul15(rev_out_half_[c][h_odd], evol_[c]);
    }
  }

  // The mix (R16): voices + reverb return, clamped, times the main
  // volume, clamped. Mute (ATTR bit 14 clear) silences the output.
  for (int c = 0; c < 2; ++c) {
    std::int32_t mixed = Clamp16(Clamp16(dry[c]) + rev[c]);
    mixed = Mul15(mixed, main_vol_[c].env.level);
    if ((attr_ & 0x4000) == 0) mixed = 0;
    stereo_pair[c] = static_cast<std::int16_t>(mixed);
    StepVolume(main_vol_[c]);
  }
  ++tick_;
}

void Spu::Render(std::int16_t* stereo, int frames) {
  if ((attr_ & 0x8000) == 0) Fatal("Render with the SPU disabled (ATTR bit 15 clear) is not modelled");
  if (frames <= 0) return;

  ReverbCtx rev_ctx;
  InitReverbCtx(rev_ctx);
  const int isa_kind = ResolveIsaKind();

  int done = 0;
  while (done < frames) {
    const int rem = frames - done;
    const int chunk = rem < kBlock ? rem : kBlock;
    if (chunk >= 2 && CanUseBlockPath(chunk)) {
      RenderBlock(stereo + 2 * done, chunk, rev_ctx, isa_kind);
      done += chunk;
    } else {
      RenderSample(stereo + 2 * done, rev_ctx, isa_kind);
      ++done;
    }
  }
}

// Not hardware: Render's voice state without its sound (the music's resume,
// docs/music-seq-engine.md section 8). Per sample, as Render: the keys
// latched, the noise stepped, and for every voice the envelope, its two
// volume sweeps and the pitch counter stepped and its blocks walked and
// decoded (so the loop flags, the forced release at a block end and ENDX are
// Render's), and the main volume stepped; what is not done is the
// interpolation, the mix, the capture buffers and the reverb - the reverb
// unit is instead cleared by ClearReverb when the caller wants it. Pitch
// modulation needs the previous voice's output, which is not computed here,
// so a voice with PMON set aborts (the music never sets it: MusicSynth::Reset
// clears PMON and nothing writes it again).
void Spu::Skip(int frames) {
    if ((attr_ & 0x8000) == 0) Fatal("Skip with the SPU disabled (ATTR bit 15 clear) is not modelled");
    if (pmon_) Fatal("Skip with pitch modulation on (PMON 0x%06X): the step needs the outputs Skip does not compute", pmon_);
    for (int f = 0; f < frames; ++f) {
        LatchKeys();
        StepNoise();
        for (int v = 0; v < kVoices; ++v) {
            Voice& voice = voices_[v];
            voice.out = 0;
            StepAdsr(voice);
            StepVolume(voice.vol[0]);
            StepVolume(voice.vol[1]);
            std::int32_t step = voice.pitch;
            if (step > 0x3FFF) step = 0x4000;
            voice.counter += static_cast<std::uint32_t>(step);
            if (voice.counter >= (28u << 12)) {
                voice.counter -= 28u << 12;
                FinishBlock(voice, v);
            }
        }
        capture_index_ = (capture_index_ + 1) & 0x1FF;
        if (tick_ & 1) {
            std::uint32_t next = (reverb_address_ + 2) & 0x7FFFE;
            const std::uint32_t base = static_cast<std::uint32_t>(esa_) * 8;
            reverb_address_ = next < base ? base : next;
        }
        for (int c = 0; c < 2; ++c) StepVolume(main_vol_[c]);
        ++tick_;
    }
}

// Not hardware: the reverb work area (ESA to the end of RAM) and the
// resampler histories zeroed - the reverb unit as if it had had no input.
void Spu::ClearReverb() {
  const std::uint32_t base = (static_cast<std::uint32_t>(esa_) * 8) & 0x7FFFE;
  std::memset(ram_ + (base >> 1), 0, kRamBytes - base);
  std::memset(rev_in_half_, 0, sizeof rev_in_half_);
  std::memset(rev_out_half_, 0, sizeof rev_out_half_);
}

} // namespace psx
