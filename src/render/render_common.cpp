// render_common.h: the parts of the GPU half that do not name a GPU API.
#include "render/render_common.h"

#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <string>
#include <vector>

#include "common/sha256.h"
#include "common/simd.h"
#include "hook/log.h"
#include "os/clock.h"
#include "os/env.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#elif BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace render {
namespace {

unsigned char* g_scratch;   // a texture's pixels converted to B8G8R8A8
U g_scratch_bytes;
unsigned char* g_scratch_stp;   // DIV-0160: the same texture's bit-15 plane, one byte a texel
U g_scratch_stp_bytes;

// FpuGuard: whether each register's change has been logged (kX87, kMxcsr,
// kFpcr).
std::atomic<bool> g_fpu_logged[3];

const char* FpuRegisterName(FpuGuard::Register reg) {
    switch (reg) {
    case FpuGuard::kX87: return "the x87 control word";
    case FpuGuard::kMxcsr: return "MXCSR";
    case FpuGuard::kFpcr: return "FPCR";
    }
    return "an unknown register";
}

}  // namespace

void FpuGuard::Changed(Register reg, std::uint64_t found, std::uint64_t restored) const {
    if (g_fpu_logged[reg].exchange(true)) return;
    bof3::Log("render: FpuGuard at %s found %s changed on the way out: 0x%04" PRIX64 ", put back to 0x%04" PRIX64 " (this register's first "
              "change, logged once; every exit puts the state back; docs/x87-control-word.md 4.4)",
              site_, FpuRegisterName(reg), found, restored);
}

void FpuGuard_SelfTest() {
    bool was[3];
    for (int i = 0; i < 3; ++i) was[i] = g_fpu_logged[i].exchange(false);
    {
        FpuGuard quiet;   // nothing changed inside: nothing logged
    }
    for (int i = 0; i < 3; ++i)
        if (g_fpu_logged[i].load()) bof3::Fatal("render: FpuGuard self-test: a guard with no change inside logged register %d", i);
#if defined(__i386__) || defined(__x86_64__)
    std::uint16_t cw0 = 0, cw = 0;
    std::uint32_t mxcsr0 = 0, mxcsr = 0;
    bof3::os::fp::StoreX87(&cw0);
    bof3::os::fp::StoreMxcsr(&mxcsr0);
    {
        FpuGuard guard;
        const std::uint16_t chop_cw = cw0 | 0x0C00;                    // the x87 rounding control, toward zero
        const std::uint32_t chop_mxcsr = mxcsr0 | (std::uint32_t{3} << 13);   // MXCSR's, toward zero
        bof3::os::fp::LoadX87(&chop_cw);
        bof3::os::fp::LoadMxcsr(&chop_mxcsr);
    }
    bof3::os::fp::StoreX87(&cw);
    bof3::os::fp::StoreMxcsr(&mxcsr);
    const bool back = cw == cw0 && ((mxcsr ^ mxcsr0) & bof3::os::fp::kMxcsrControl) == 0;
    const bool logged = g_fpu_logged[FpuGuard::kX87].load() && g_fpu_logged[FpuGuard::kMxcsr].load();
    if (!back || !logged)
        bof3::Fatal("render: FpuGuard self-test: x87 word 0x%04X -> 0x%04X, MXCSR 0x%08X -> 0x%08X after the guard, "
                    "logged x87 %d MXCSR %d (both must be back and both logged)",
                    cw0, cw, mxcsr0, mxcsr, (int)g_fpu_logged[FpuGuard::kX87].load(), (int)g_fpu_logged[FpuGuard::kMxcsr].load());
    bof3::Log("render: FpuGuard self-test: a guard with no change logged nothing; the x87 word 0x%04X and MXCSR 0x%08X "
              "set to round toward zero inside a guard were each put back and each logged",
              cw0, mxcsr0);
#else
    const std::uint64_t fpcr0 = bof3::os::fp::Fpcr();
    {
        FpuGuard guard;
        bof3::os::fp::SetFpcr(fpcr0 | (std::uint64_t{3} << 22));   // RMode, toward zero
    }
    const std::uint64_t fpcr = bof3::os::fp::Fpcr();
    if (fpcr != fpcr0 || !g_fpu_logged[FpuGuard::kFpcr].load())
        bof3::Fatal("render: FpuGuard self-test: FPCR 0x%" PRIX64 " -> 0x%" PRIX64 " after the guard, logged %d (it must be back and "
                    "logged)",
                    fpcr0, fpcr,
                    (int)g_fpu_logged[FpuGuard::kFpcr].load());
    bof3::Log("render: FpuGuard self-test: a guard with no change logged nothing; FPCR 0x%" PRIX64 " set to round toward zero "
              "inside a guard was put back and logged",
              fpcr0);
#endif
    for (int i = 0; i < 3; ++i) g_fpu_logged[i].store(was[i]);
}

Look LookWanted() {
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_PRESENT", text, sizeof text);
    if (n == 0) return Look::kClean;
    if (n < sizeof text && std::strcmp(text, "clean") == 0) return Look::kClean;
    if (n < sizeof text && std::strcmp(text, "satpixie") == 0) return Look::kSatpixie;
    bof3::Fatal("BOF3X_PRESENT=%s: clean or satpixie", n < sizeof text ? text : "...");
}

PresentCost& Cost() {
    static PresentCost cost;
    return cost;
}

bool CostOn() {
    static const bool on = [] {
        char v[8] = "";
        return bof3::os::GetEnv("BOF3X_FPS_LOG", v, sizeof v) > 0 && v[0] == '2';
    }();
    return on;
}

CostTimer::CostTimer(double& sum) : sum_(sum), t0_(CostOn() ? bof3::os::Counter() : 0) {}
CostTimer::~CostTimer() {
    if (t0_) sum_ += static_cast<double>(bof3::os::Counter() - t0_) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
}

void MaskBits(U mask, U* shift, U* bits) {
    *shift = 0;
    *bits = 0;
    if (mask == 0) return;
    while (!((mask >> *shift) & 1)) ++*shift;
    while (*shift + *bits < 32 && ((mask >> (*shift + *bits)) & 1)) ++*bits;
}

void VerifyShaderSource(const char* name, const char* src, const char* expected_sha256, const char* tool) {
    std::string hex;
    if (!bof3x::Sha256HexBytes(src, std::strlen(src), hex)) bof3::Fatal("render: sha256 of the %s shader failed", name);
    if (hex != expected_sha256)
        bof3::Fatal("render: the %s shader's source (sha256 %s) is not the one its bytecode was made from (%s): "
                    "run %s and build again",
                    name, hex.c_str(), expected_sha256, tool);
}

namespace {

enum class FastFmt { kNone, kA1R5G5B5, kX1R5G5B5, kR5G6B5, kX8R8G8B8 };

struct ConvertArgs {
    const Surface* surface;
    const unsigned char* pixels;
    unsigned char* bgra;
    unsigned char* stp;   // null when !has_stp
    U key;
    bool keyed;
};

struct RowArgs {
    const unsigned char* row;
    unsigned char* out;
    unsigned char* stp;
    U w;
    U key;
};

inline U Expand5(U v) noexcept { return (v << 3) | (v >> 2); }
inline U Expand6(U v) noexcept { return (v << 2) | (v >> 4); }

FastFmt ClassifyFormat(const Surface* s) noexcept {
    if (s->bpp == 16 && s->pf_bmask == 0x001Fu) {
        if (s->pf_rmask == 0x7C00u && s->pf_gmask == 0x03E0u) {
            if (s->pf_amask == 0x8000u) return FastFmt::kA1R5G5B5;
            if (s->pf_amask == 0u) return FastFmt::kX1R5G5B5;
        } else if (s->pf_rmask == 0xF800u && s->pf_gmask == 0x07E0u && s->pf_amask == 0u) {
            return FastFmt::kR5G6B5;
        }
    } else if (s->bpp == 32 && s->pf_rmask == 0x00FF0000u && s->pf_gmask == 0x0000FF00u &&
               s->pf_bmask == 0x000000FFu && s->pf_amask == 0u) {
        return FastFmt::kX8R8G8B8;
    }
    return FastFmt::kNone;
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
inline U Pixel16Alpha(U raw, U key, unsigned char* stp_slot) noexcept {
    U a = 0xFFu;
    if constexpr (Fmt == FastFmt::kA1R5G5B5) {
        const U rgb = raw & 0x7FFFu;
        const bool has_a = (raw & 0x8000u) != 0;
        if constexpr (HasStp) *stp_slot = (!has_a && rgb != 0) ? 0xFFu : 0x00u;
        if (!has_a && (!HasStp || rgb == 0)) a = 0;
    }
    if constexpr (Keyed) {
        constexpr U kMask = (Fmt == FastFmt::kA1R5G5B5) ? 0x7FFFu : 0xFFFFu;
        if ((raw & kMask) == (key & kMask)) a = 0;
    }
    return a;
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
inline void ConvertRow16Tail(const RowArgs& r, U start) noexcept {
    for (U x = start; x < r.w; ++x) {
        std::uint16_t raw;
        std::memcpy(&raw, r.row + static_cast<std::size_t>(x) * 2, 2);
        const U a = Pixel16Alpha<Fmt, HasStp, Keyed>(raw, r.key, HasStp ? (r.stp + x) : nullptr);
        const U r8 = Expand5((raw >> (Fmt == FastFmt::kR5G6B5 ? 11 : 10)) & 0x1Fu);
        const U g8 = (Fmt == FastFmt::kR5G6B5) ? Expand6((raw >> 5) & 0x3Fu) : Expand5((raw >> 5) & 0x1Fu);
        const U px = (a << 24) | (r8 << 16) | (g8 << 8) | Expand5(raw & 0x1Fu);
        std::memcpy(r.out + static_cast<std::size_t>(x) * 4, &px, 4);
    }
}

template <bool Keyed>
inline void ConvertRow32Tail(const RowArgs& r, U start) noexcept {
    for (U x = start; x < r.w; ++x) {
        U raw;
        std::memcpy(&raw, r.row + static_cast<std::size_t>(x) * 4, 4);
        const U px = (Keyed && raw == r.key) ? (raw & 0x00FFFFFFu) : (raw | 0xFF000000u);
        std::memcpy(r.out + static_cast<std::size_t>(x) * 4, &px, 4);
    }
}

#if BOF3_SIMD_X86

template <FastFmt Fmt, bool HasStp, bool Keyed>
BOF3_SIMD_TARGET("sse2")
inline __m128i AlphaHiSse2(__m128i v, [[maybe_unused]] __m128i key_v,
                           [[maybe_unused]] unsigned char* stp_out) noexcept {
    const __m128i c_ff00 = _mm_set1_epi16(static_cast<short>(0xFF00u));
    if constexpr (Fmt != FastFmt::kA1R5G5B5) {
        return Keyed ? _mm_andnot_si128(_mm_cmpeq_epi16(v, key_v), c_ff00) : c_ff00;
    } else {
        __m128i a_hi;
        if constexpr (HasStp) {
            const __m128i zero = _mm_setzero_si128();
            const __m128i stp16 = _mm_cmpgt_epi16(v, zero);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(stp_out), _mm_packs_epi16(stp16, stp16));
            a_hi = _mm_andnot_si128(_mm_cmpeq_epi16(v, zero), c_ff00);
        } else {
            a_hi = _mm_and_si128(_mm_srai_epi16(v, 15), c_ff00);
        }
        if constexpr (Keyed) {
            const __m128i is_key = _mm_cmpeq_epi16(_mm_and_si128(v, _mm_set1_epi16(0x7FFF)), key_v);
            a_hi = _mm_andnot_si128(is_key, a_hi);
        }
        return a_hi;
    }
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
BOF3_SIMD_TARGET("sse2")
void ConvertRow16Sse2(const RowArgs& r) noexcept {
    const unsigned char* row = r.row;
    unsigned char* out = r.out;
    [[maybe_unused]] unsigned char* stp = r.stp;
    const __m128i c_bmask = _mm_set1_epi16(0x001F);
    const __m128i c_gmask = _mm_set1_epi16(Fmt == FastFmt::kR5G6B5 ? 0x07E0 : 0x03E0);
    const __m128i c_glo = _mm_set1_epi16(Fmt == FastFmt::kR5G6B5 ? 0x0600 : 0x0380);
    [[maybe_unused]] const __m128i c_rmask = _mm_set1_epi16(0x7C00);
    const __m128i key_v = _mm_set1_epi16(static_cast<short>(
        Fmt == FastFmt::kA1R5G5B5 ? (r.key & 0x7FFFu) : (r.key & 0xFFFFu)));

    const U simd_end = r.w & ~7u;
    for (U x = 0; x < simd_end; x += 8) {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row + static_cast<std::size_t>(x) * 2));
        const __m128i b_hi = _mm_slli_epi16(_mm_and_si128(v, c_bmask), 3);
        const __m128i b8 = _mm_or_si128(b_hi, _mm_srli_epi16(b_hi, 5));

        __m128i g_hi, g_lo, r8;
        if constexpr (Fmt == FastFmt::kR5G6B5) {
            g_hi = _mm_slli_epi16(_mm_and_si128(v, c_gmask), 5);
            g_lo = _mm_srli_epi16(_mm_and_si128(v, c_glo), 1);
            const __m128i r5 = _mm_srli_epi16(v, 11);
            r8 = _mm_or_si128(_mm_slli_epi16(r5, 3), _mm_srli_epi16(r5, 2));
        } else {
            g_hi = _mm_slli_epi16(_mm_and_si128(v, c_gmask), 6);
            g_lo = _mm_slli_epi16(_mm_and_si128(v, c_glo), 1);
            const __m128i r_hi = _mm_srli_epi16(_mm_and_si128(v, c_rmask), 7);
            r8 = _mm_or_si128(r_hi, _mm_srli_epi16(r_hi, 5));
        }
        const __m128i bg16 = _mm_or_si128(b8, _mm_or_si128(g_hi, g_lo));
        const __m128i ra16 = _mm_or_si128(r8, AlphaHiSse2<Fmt, HasStp, Keyed>(v, key_v, HasStp ? (stp + x) : nullptr));
        const std::size_t off = static_cast<std::size_t>(x) * 4;
        _mm_storeu_si128(reinterpret_cast<__m128i*>(out + off), _mm_unpacklo_epi16(bg16, ra16));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(out + off + 16), _mm_unpackhi_epi16(bg16, ra16));
    }
    ConvertRow16Tail<Fmt, HasStp, Keyed>(r, simd_end);
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
BOF3_SIMD_TARGET("avx2")
inline __m256i AlphaHiAvx2(__m256i v, [[maybe_unused]] __m256i key_v,
                           [[maybe_unused]] unsigned char* stp_out) noexcept {
    const __m256i c_ff00 = _mm256_set1_epi16(static_cast<short>(0xFF00u));
    if constexpr (Fmt != FastFmt::kA1R5G5B5) {
        return Keyed ? _mm256_andnot_si256(_mm256_cmpeq_epi16(v, key_v), c_ff00) : c_ff00;
    } else {
        __m256i a_hi;
        if constexpr (HasStp) {
            const __m256i zero = _mm256_setzero_si256();
            const __m256i stp16 = _mm256_cmpgt_epi16(v, zero);
            const __m128i stp8 = _mm_packs_epi16(_mm256_castsi256_si128(stp16),
                                                 _mm256_extracti128_si256(stp16, 1));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(stp_out), stp8);
            a_hi = _mm256_andnot_si256(_mm256_cmpeq_epi16(v, zero), c_ff00);
        } else {
            a_hi = _mm256_and_si256(_mm256_srai_epi16(v, 15), c_ff00);
        }
        if constexpr (Keyed) {
            const __m256i is_key = _mm256_cmpeq_epi16(_mm256_and_si256(v, _mm256_set1_epi16(0x7FFF)), key_v);
            a_hi = _mm256_andnot_si256(is_key, a_hi);
        }
        return a_hi;
    }
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
BOF3_SIMD_TARGET("avx2")
void ConvertRow16Avx2(const RowArgs& r) noexcept {
    const unsigned char* row = r.row;
    unsigned char* out = r.out;
    [[maybe_unused]] unsigned char* stp = r.stp;
    const __m256i c_bmask = _mm256_set1_epi16(0x001F);
    const __m256i c_gmask = _mm256_set1_epi16(Fmt == FastFmt::kR5G6B5 ? 0x07E0 : 0x03E0);
    const __m256i c_glo = _mm256_set1_epi16(Fmt == FastFmt::kR5G6B5 ? 0x0600 : 0x0380);
    [[maybe_unused]] const __m256i c_rmask = _mm256_set1_epi16(0x7C00);
    const __m256i key_v = _mm256_set1_epi16(static_cast<short>(
        Fmt == FastFmt::kA1R5G5B5 ? (r.key & 0x7FFFu) : (r.key & 0xFFFFu)));

    const U simd_end = r.w & ~15u;
    for (U x = 0; x < simd_end; x += 16) {
        const __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + static_cast<std::size_t>(x) * 2));
        const __m256i b_hi = _mm256_slli_epi16(_mm256_and_si256(v, c_bmask), 3);
        const __m256i b8 = _mm256_or_si256(b_hi, _mm256_srli_epi16(b_hi, 5));

        __m256i g_hi, g_lo, r8;
        if constexpr (Fmt == FastFmt::kR5G6B5) {
            g_hi = _mm256_slli_epi16(_mm256_and_si256(v, c_gmask), 5);
            g_lo = _mm256_srli_epi16(_mm256_and_si256(v, c_glo), 1);
            const __m256i r5 = _mm256_srli_epi16(v, 11);
            r8 = _mm256_or_si256(_mm256_slli_epi16(r5, 3), _mm256_srli_epi16(r5, 2));
        } else {
            g_hi = _mm256_slli_epi16(_mm256_and_si256(v, c_gmask), 6);
            g_lo = _mm256_slli_epi16(_mm256_and_si256(v, c_glo), 1);
            const __m256i r_hi = _mm256_srli_epi16(_mm256_and_si256(v, c_rmask), 7);
            r8 = _mm256_or_si256(r_hi, _mm256_srli_epi16(r_hi, 5));
        }
        const __m256i bg16 = _mm256_or_si256(b8, _mm256_or_si256(g_hi, g_lo));
        const __m256i ra16 = _mm256_or_si256(r8, AlphaHiAvx2<Fmt, HasStp, Keyed>(v, key_v, HasStp ? (stp + x) : nullptr));
        const __m256i u_lo = _mm256_unpacklo_epi16(bg16, ra16);
        const __m256i u_hi = _mm256_unpackhi_epi16(bg16, ra16);
        const std::size_t off = static_cast<std::size_t>(x) * 4;
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(out + off),
                            _mm256_permute2x128_si256(u_lo, u_hi, 0x20));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(out + off + 32),
                            _mm256_permute2x128_si256(u_lo, u_hi, 0x31));
    }
    ConvertRow16Tail<Fmt, HasStp, Keyed>(r, simd_end);
}

template <bool Keyed>
BOF3_SIMD_TARGET("sse2")
void ConvertRow32Sse2(const RowArgs& r) noexcept {
    const unsigned char* row = r.row;
    unsigned char* out = r.out;
    const __m128i alpha = _mm_set1_epi32(static_cast<int>(0xFF000000u));
    [[maybe_unused]] const __m128i rgb_mask = _mm_set1_epi32(0x00FFFFFF);
    [[maybe_unused]] const __m128i key_v = _mm_set1_epi32(static_cast<int>(r.key));
    const U simd_end = r.w & ~3u;
    for (U x = 0; x < simd_end; x += 4) {
        const std::size_t off = static_cast<std::size_t>(x) * 4;
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row + off));
        const __m128i px = Keyed ? _mm_or_si128(_mm_and_si128(v, rgb_mask),
                                                _mm_andnot_si128(_mm_cmpeq_epi32(v, key_v), alpha))
                                 : _mm_or_si128(v, alpha);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(out + off), px);
    }
    ConvertRow32Tail<Keyed>(r, simd_end);
}

template <bool Keyed>
BOF3_SIMD_TARGET("avx2")
void ConvertRow32Avx2(const RowArgs& r) noexcept {
    const unsigned char* row = r.row;
    unsigned char* out = r.out;
    const __m256i alpha = _mm256_set1_epi32(static_cast<int>(0xFF000000u));
    [[maybe_unused]] const __m256i rgb_mask = _mm256_set1_epi32(0x00FFFFFF);
    [[maybe_unused]] const __m256i key_v = _mm256_set1_epi32(static_cast<int>(r.key));
    const U simd_end = r.w & ~7u;
    for (U x = 0; x < simd_end; x += 8) {
        const std::size_t off = static_cast<std::size_t>(x) * 4;
        const __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + off));
        const __m256i px = Keyed ? _mm256_or_si256(_mm256_and_si256(v, rgb_mask),
                                                   _mm256_andnot_si256(_mm256_cmpeq_epi32(v, key_v), alpha))
                                 : _mm256_or_si256(v, alpha);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(out + off), px);
    }
    ConvertRow32Tail<Keyed>(r, simd_end);
}

#elif BOF3_SIMD_ARM64

template <FastFmt Fmt, bool HasStp, bool Keyed>
inline uint8x8_t Alpha8Neon(uint16x8_t v, [[maybe_unused]] uint16x8_t key_v,
                            [[maybe_unused]] unsigned char* stp_out) noexcept {
    if constexpr (Fmt != FastFmt::kA1R5G5B5) {
        return vmovn_u16(Keyed ? vmvnq_u16(vceqq_u16(v, key_v)) : vdupq_n_u16(0xFFFFu));
    } else {
        uint16x8_t a16;
        if constexpr (HasStp) {
            const uint16x8_t stp16 = vcgtq_s16(vreinterpretq_s16_u16(v), vdupq_n_s16(0));
            vst1_u8(stp_out, vmovn_u16(stp16));
            a16 = vmvnq_u16(vceqq_u16(v, vdupq_n_u16(0)));
        } else {
            a16 = vreinterpretq_u16_s16(vshrq_n_s16(vreinterpretq_s16_u16(v), 15));
        }
        if constexpr (Keyed) {
            const uint16x8_t is_key = vceqq_u16(vandq_u16(v, vdupq_n_u16(0x7FFFu)), key_v);
            a16 = vbicq_u16(a16, is_key);
        }
        return vmovn_u16(a16);
    }
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
void ConvertRow16Neon(const RowArgs& r) noexcept {
    const unsigned char* row = r.row;
    unsigned char* out = r.out;
    [[maybe_unused]] unsigned char* stp = r.stp;
    const uint16x8_t c_1f = vdupq_n_u16(0x001Fu);
    [[maybe_unused]] const uint16x8_t c_3f = vdupq_n_u16(0x003Fu);
    const uint16x8_t key_v = vdupq_n_u16(static_cast<std::uint16_t>(
        Fmt == FastFmt::kA1R5G5B5 ? (r.key & 0x7FFFu) : (r.key & 0xFFFFu)));

    const U simd_end = r.w & ~7u;
    for (U x = 0; x < simd_end; x += 8) {
        const uint16x8_t v = vreinterpretq_u16_u8(vld1q_u8(row + static_cast<std::size_t>(x) * 2));
        const uint16x8_t b5 = vandq_u16(v, c_1f);
        const uint8x8_t b8 = vmovn_u16(vorrq_u16(vshlq_n_u16(b5, 3), vshrq_n_u16(b5, 2)));

        uint8x8_t g8, r8;
        if constexpr (Fmt == FastFmt::kR5G6B5) {
            const uint16x8_t g6 = vandq_u16(vshrq_n_u16(v, 5), c_3f);
            g8 = vmovn_u16(vorrq_u16(vshlq_n_u16(g6, 2), vshrq_n_u16(g6, 4)));
            const uint16x8_t r5 = vshrq_n_u16(v, 11);
            r8 = vmovn_u16(vorrq_u16(vshlq_n_u16(r5, 3), vshrq_n_u16(r5, 2)));
        } else {
            const uint16x8_t g5 = vandq_u16(vshrq_n_u16(v, 5), c_1f);
            g8 = vmovn_u16(vorrq_u16(vshlq_n_u16(g5, 3), vshrq_n_u16(g5, 2)));
            const uint16x8_t r5 = vandq_u16(vshrq_n_u16(v, 10), c_1f);
            r8 = vmovn_u16(vorrq_u16(vshlq_n_u16(r5, 3), vshrq_n_u16(r5, 2)));
        }
        const uint8x8_t a8 = Alpha8Neon<Fmt, HasStp, Keyed>(v, key_v, HasStp ? (stp + x) : nullptr);
        const uint8x8x4_t bgra = {{b8, g8, r8, a8}};
        vst4_u8(out + static_cast<std::size_t>(x) * 4, bgra);
    }
    ConvertRow16Tail<Fmt, HasStp, Keyed>(r, simd_end);
}

template <bool Keyed>
void ConvertRow32Neon(const RowArgs& r) noexcept {
    const unsigned char* row = r.row;
    unsigned char* out = r.out;
    const uint32x4_t alpha = vdupq_n_u32(0xFF000000u);
    [[maybe_unused]] const uint32x4_t rgb_mask = vdupq_n_u32(0x00FFFFFFu);
    [[maybe_unused]] const uint32x4_t key_v = vdupq_n_u32(r.key);
    const U simd_end = r.w & ~3u;
    for (U x = 0; x < simd_end; x += 4) {
        const std::size_t off = static_cast<std::size_t>(x) * 4;
        const uint32x4_t v = vreinterpretq_u32_u8(vld1q_u8(row + off));
        const uint32x4_t px = Keyed ? vorrq_u32(vandq_u32(v, rgb_mask), vbicq_u32(alpha, vceqq_u32(v, key_v)))
                                    : vorrq_u32(v, alpha);
        vst1q_u8(out + off, vreinterpretq_u8_u32(px));
    }
    ConvertRow32Tail<Keyed>(r, simd_end);
}

#endif

struct ScalarLayout {
    U rmask, rs, rb;
    U gmask, gs, gb;
    U bmask, bs, bb;
    U amask, colour_mask, raw_mask;
    bool bpp32;
};

void ConvertScalarRow(const RowArgs& r, const ScalarLayout& m, bool keyed) noexcept {
    const bool has_stp = r.stp != nullptr;
    for (U x = 0; x < r.w; ++x) {
        U raw;
        if (m.bpp32) {
            std::memcpy(&raw, r.row + static_cast<std::size_t>(x) * 4, 4);
        } else {
            std::uint16_t p;
            std::memcpy(&p, r.row + static_cast<std::size_t>(x) * 2, 2);
            raw = p;
        }
        U alpha = 0xFF;
        unsigned char stp = 0;
        if (m.amask && !(raw & m.amask)) {
            if (has_stp && (raw & m.colour_mask) != 0) stp = 0xFF;   // DIV-0160: bit 15 set
            else alpha = 0;
        }
        if (has_stp) r.stp[x] = stp;
        if (keyed && ((raw ^ r.key) & m.raw_mask) == 0) alpha = 0;
        const U v = (alpha << 24) | (Channel(raw, m.rmask, m.rs, m.rb) << 16) |
                    (Channel(raw, m.gmask, m.gs, m.gb) << 8) | Channel(raw, m.bmask, m.bs, m.bb);
        std::memcpy(r.out + static_cast<std::size_t>(x) * 4, &v, 4);
    }
}

void ConvertScalarGeneral(const ConvertArgs& a) noexcept {
    const Surface* s = a.surface;
    ScalarLayout m = {};
    m.rmask = s->pf_rmask;
    m.gmask = s->pf_gmask;
    m.bmask = s->pf_bmask;
    m.amask = s->pf_amask;
    m.colour_mask = s->pf_rmask | s->pf_gmask | s->pf_bmask;
    m.bpp32 = s->bpp == 32;
    m.raw_mask = (m.bpp32 ? 0xFFFFFFFFu : 0xFFFFu) & ~s->pf_amask;
    MaskBits(s->pf_rmask, &m.rs, &m.rb);
    MaskBits(s->pf_gmask, &m.gs, &m.gb);
    MaskBits(s->pf_bmask, &m.bs, &m.bb);
    for (U y = 0; y < s->height; ++y) {
        const RowArgs r{a.pixels + static_cast<std::size_t>(y) * s->pitch,
                        a.bgra + static_cast<std::size_t>(y) * s->width * 4,
                        a.stp ? (a.stp + static_cast<std::size_t>(y) * s->width) : nullptr, s->width, a.key};
        ConvertScalarRow(r, m, a.keyed);
    }
}

template <class RowFn>
void ForEachRow(const ConvertArgs& a, RowFn&& fn) noexcept {
    const Surface* s = a.surface;
    const U w = s->width;
    const U h = s->height;
    const U pitch = s->pitch;
    for (U y = 0; y < h; ++y) {
        const RowArgs r{a.pixels + static_cast<std::size_t>(y) * pitch,
                        a.bgra + static_cast<std::size_t>(y) * w * 4,
                        a.stp ? (a.stp + static_cast<std::size_t>(y) * w) : nullptr, w, a.key};
        fn(r);
    }
}

template <class Avx2Fn, class Sse2Fn, class NeonFn>
void DispatchFastRows(const ConvertArgs& a, bof3::simd::Isa isa,
                      [[maybe_unused]] Avx2Fn avx2, [[maybe_unused]] Sse2Fn sse2,
                      [[maybe_unused]] NeonFn neon) noexcept {
#if BOF3_SIMD_X86
    if (isa == bof3::simd::Isa::Avx2) {
        ForEachRow(a, avx2);
        return;
    }
    if (isa == bof3::simd::Isa::Sse2 || isa == bof3::simd::Isa::Ssse3 || isa == bof3::simd::Isa::Sse41) {
        ForEachRow(a, sse2);
        return;
    }
#elif BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) {
        ForEachRow(a, neon);
        return;
    }
#else
    (void)isa;
#endif
    ConvertScalarGeneral(a);
}

template <FastFmt Fmt, bool HasStp, bool Keyed>
void ConvertFast16(const ConvertArgs& a, bof3::simd::Isa isa) noexcept {
#if BOF3_SIMD_X86
    DispatchFastRows(a, isa, ConvertRow16Avx2<Fmt, HasStp, Keyed>, ConvertRow16Sse2<Fmt, HasStp, Keyed>,
                     [](const RowArgs&) {});
#elif BOF3_SIMD_ARM64
    DispatchFastRows(a, isa, [](const RowArgs&) {}, [](const RowArgs&) {}, ConvertRow16Neon<Fmt, HasStp, Keyed>);
#else
    (void)isa;
    ConvertScalarGeneral(a);
#endif
}

template <FastFmt Fmt, bool HasStp>
void DispatchFast16Keyed(const ConvertArgs& a, bof3::simd::Isa isa) noexcept {
    if (a.keyed) ConvertFast16<Fmt, HasStp, true>(a, isa);
    else ConvertFast16<Fmt, HasStp, false>(a, isa);
}

template <bool Keyed>
void ConvertFast32(const ConvertArgs& a, bof3::simd::Isa isa) noexcept {
#if BOF3_SIMD_X86
    DispatchFastRows(a, isa, ConvertRow32Avx2<Keyed>, ConvertRow32Sse2<Keyed>, [](const RowArgs&) {});
#elif BOF3_SIMD_ARM64
    DispatchFastRows(a, isa, [](const RowArgs&) {}, [](const RowArgs&) {}, ConvertRow32Neon<Keyed>);
#else
    (void)isa;
    ConvertScalarGeneral(a);
#endif
}

void ConvertPixels(const ConvertArgs& a) noexcept {
    const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
    const FastFmt fmt = (isa == bof3::simd::Isa::Scalar) ? FastFmt::kNone : ClassifyFormat(a.surface);
    switch (fmt) {
    case FastFmt::kA1R5G5B5:
        if (a.stp) DispatchFast16Keyed<FastFmt::kA1R5G5B5, true>(a, isa);
        else DispatchFast16Keyed<FastFmt::kA1R5G5B5, false>(a, isa);
        return;
    case FastFmt::kX1R5G5B5:
        DispatchFast16Keyed<FastFmt::kX1R5G5B5, false>(a, isa);
        return;
    case FastFmt::kR5G6B5:
        DispatchFast16Keyed<FastFmt::kR5G6B5, false>(a, isa);
        return;
    case FastFmt::kX8R8G8B8:
        if (a.keyed) ConvertFast32<true>(a, isa);
        else ConvertFast32<false>(a, isa);
        return;
    case FastFmt::kNone:
        break;
    }
    ConvertScalarGeneral(a);
}

void SwapRB32Scalar(unsigned char* dst, const unsigned char* src, U start, U count) noexcept {
    for (U i = start; i < count; ++i) {
        const std::size_t off = static_cast<std::size_t>(i) * 4;
        const unsigned char b0 = src[off];
        const unsigned char b1 = src[off + 1];
        const unsigned char b2 = src[off + 2];
        const unsigned char b3 = src[off + 3];
        dst[off] = b2;
        dst[off + 1] = b1;
        dst[off + 2] = b0;
        dst[off + 3] = b3;
    }
}

void PackBgraToBgrScalar(unsigned char* dst, const unsigned char* src, U start, U count) noexcept {
    for (U i = start; i < count; ++i) {
        const std::size_t si = static_cast<std::size_t>(i) * 4;
        const std::size_t di = static_cast<std::size_t>(i) * 3;
        const unsigned char b = src[si];
        const unsigned char g = src[si + 1];
        const unsigned char r = src[si + 2];
        dst[di] = b;
        dst[di + 1] = g;
        dst[di + 2] = r;
    }
}

#if BOF3_SIMD_X86

BOF3_SIMD_TARGET("sse2")
void SwapRB32Sse2(unsigned char* dst, const unsigned char* src, U count) noexcept {
    const __m128i mask_ga = _mm_set1_epi32(static_cast<int>(0xFF00FF00u));
    const __m128i mask_rb = _mm_set1_epi32(0x00FF00FF);
    const U simd_end = count & ~3u;
    for (U i = 0; i < simd_end; i += 4) {
        const std::size_t off = static_cast<std::size_t>(i) * 4;
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + off));
        const __m128i ga = _mm_and_si128(v, mask_ga);
        const __m128i rb = _mm_and_si128(v, mask_rb);
        const __m128i swapped = _mm_or_si128(ga, _mm_or_si128(_mm_srli_epi32(rb, 16), _mm_slli_epi32(rb, 16)));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + off), swapped);
    }
    SwapRB32Scalar(dst, src, simd_end, count);
}

BOF3_SIMD_TARGET("ssse3")
void SwapRB32Ssse3(unsigned char* dst, const unsigned char* src, U count) noexcept {
    const __m128i shuf = _mm_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
    const U simd_end = count & ~3u;
    for (U i = 0; i < simd_end; i += 4) {
        const std::size_t off = static_cast<std::size_t>(i) * 4;
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + off));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + off), _mm_shuffle_epi8(v, shuf));
    }
    SwapRB32Scalar(dst, src, simd_end, count);
}

BOF3_SIMD_TARGET("avx2")
void SwapRB32Avx2(unsigned char* dst, const unsigned char* src, U count) noexcept {
    const __m256i shuf = _mm256_setr_epi8(
        2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15,
        2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
    const U simd_end = count & ~7u;
    for (U i = 0; i < simd_end; i += 8) {
        const std::size_t off = static_cast<std::size_t>(i) * 4;
        const __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src + off));
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst + off), _mm256_shuffle_epi8(v, shuf));
    }
    U i = simd_end;
    if (count - i >= 4) {
        const std::size_t off = static_cast<std::size_t>(i) * 4;
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + off));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + off),
                         _mm_shuffle_epi8(v, _mm256_castsi256_si128(shuf)));
        i += 4;
    }
    SwapRB32Scalar(dst, src, i, count);
}

BOF3_SIMD_TARGET("ssse3")
void PackBgraToBgrSsse3(unsigned char* dst, const unsigned char* src, U count) noexcept {
    const __m128i shuf = _mm_setr_epi8(0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, -1, -1, -1, -1);
    const U simd_end = count & ~3u;
    for (U i = 0; i < simd_end; i += 4) {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + static_cast<std::size_t>(i) * 4));
        const __m128i p = _mm_shuffle_epi8(v, shuf);
        unsigned char* out = dst + static_cast<std::size_t>(i) * 3;
        _mm_storel_epi64(reinterpret_cast<__m128i*>(out), p);
        const std::uint32_t hi4 = static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_srli_si128(p, 8)));
        std::memcpy(out + 8, &hi4, 4);
    }
    PackBgraToBgrScalar(dst, src, simd_end, count);
}

BOF3_SIMD_TARGET("avx2")
void PackBgraToBgrAvx2(unsigned char* dst, const unsigned char* src, U count) noexcept {
    const __m256i shuf = _mm256_setr_epi8(
        0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, -1, -1, -1, -1,
        0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, -1, -1, -1, -1);
    const __m256i perm = _mm256_setr_epi32(0, 1, 2, 4, 5, 6, 3, 7);
    const U simd_end = count & ~7u;
    for (U i = 0; i < simd_end; i += 8) {
        const __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src + static_cast<std::size_t>(i) * 4));
        const __m256i p = _mm256_permutevar8x32_epi32(_mm256_shuffle_epi8(v, shuf), perm);
        unsigned char* out = dst + static_cast<std::size_t>(i) * 3;
        _mm_storeu_si128(reinterpret_cast<__m128i*>(out), _mm256_castsi256_si128(p));
        _mm_storel_epi64(reinterpret_cast<__m128i*>(out + 16), _mm256_extracti128_si256(p, 1));
    }
    U i = simd_end;
    if (count - i >= 4) {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + static_cast<std::size_t>(i) * 4));
        const __m128i p = _mm_shuffle_epi8(v, _mm256_castsi256_si128(shuf));
        unsigned char* out = dst + static_cast<std::size_t>(i) * 3;
        _mm_storel_epi64(reinterpret_cast<__m128i*>(out), p);
        const std::uint32_t hi4 = static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_srli_si128(p, 8)));
        std::memcpy(out + 8, &hi4, 4);
        i += 4;
    }
    PackBgraToBgrScalar(dst, src, i, count);
}

#elif BOF3_SIMD_ARM64

void SwapRB32Neon(unsigned char* dst, const unsigned char* src, U count) noexcept {
    static constexpr std::uint8_t kIdx[16] = {
        2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15};
    const uint8x16_t tbl = vld1q_u8(kIdx);
    const U simd_end = count & ~3u;
    for (U i = 0; i < simd_end; i += 4) {
        const std::size_t off = static_cast<std::size_t>(i) * 4;
        vst1q_u8(dst + off, vqtbl1q_u8(vld1q_u8(src + off), tbl));
    }
    SwapRB32Scalar(dst, src, simd_end, count);
}

void PackBgraToBgrNeon(unsigned char* dst, const unsigned char* src, U count) noexcept {
    static constexpr std::uint8_t kIdx[16] = {
        0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, 0, 0, 0, 0};
    const U simd16_end = count & ~15u;
    for (U i = 0; i < simd16_end; i += 16) {
        const uint8x16x4_t bgra = vld4q_u8(src + static_cast<std::size_t>(i) * 4);
        const uint8x16x3_t bgr = {{bgra.val[0], bgra.val[1], bgra.val[2]}};
        vst3q_u8(dst + static_cast<std::size_t>(i) * 3, bgr);
    }
    const uint8x16_t tbl = vld1q_u8(kIdx);
    const U simd4_end = count & ~3u;
    for (U i = simd16_end; i < simd4_end; i += 4) {
        const uint8x16_t p = vqtbl1q_u8(vld1q_u8(src + static_cast<std::size_t>(i) * 4), tbl);
        unsigned char* out = dst + static_cast<std::size_t>(i) * 3;
        vst1_u8(out, vget_low_u8(p));
        const std::uint32_t hi4 = vgetq_lane_u32(vreinterpretq_u32_u8(p), 2);
        std::memcpy(out + 8, &hi4, 4);
    }
    PackBgraToBgrScalar(dst, src, simd4_end, count);
}

#endif

}  // namespace

Converted Convert(const Surface* s, const unsigned char* pixels, bool keyed, U key) {
    CostTimer timer(Cost().convert);
    const U bytes = s->width * s->height * 4;
    if (bytes > g_scratch_bytes) {
        if (g_scratch) std::free(g_scratch);
        g_scratch = static_cast<unsigned char*>(std::malloc(bytes));
        if (!g_scratch) bof3::Fatal("render: out of memory converting a %u x %u texture", s->width, s->height);
        g_scratch_bytes = bytes;
    }
    const bool has_stp = s->pf_amask != 0 && StpTexels();
    if (has_stp && bytes / 4 > g_scratch_stp_bytes) {
        if (g_scratch_stp) std::free(g_scratch_stp);
        g_scratch_stp = static_cast<unsigned char*>(std::malloc(bytes / 4));
        if (!g_scratch_stp) bof3::Fatal("render: out of memory converting a %u x %u texture", s->width, s->height);
        g_scratch_stp_bytes = bytes / 4;
    }
    ConvertPixels({s, pixels, g_scratch, has_stp ? g_scratch_stp : nullptr, key, keyed});
    return {g_scratch, has_stp ? g_scratch_stp : nullptr};
}

void SwapRB32(unsigned char* dst, const unsigned char* src, U count) {
    const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_X86
    if (isa == bof3::simd::Isa::Avx2) {
        SwapRB32Avx2(dst, src, count);
        return;
    }
    if (isa == bof3::simd::Isa::Ssse3 || isa == bof3::simd::Isa::Sse41) {
        SwapRB32Ssse3(dst, src, count);
        return;
    }
    if (isa == bof3::simd::Isa::Sse2) {
        SwapRB32Sse2(dst, src, count);
        return;
    }
#elif BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) {
        SwapRB32Neon(dst, src, count);
        return;
    }
#else
    (void)isa;
#endif
    SwapRB32Scalar(dst, src, 0, count);
}

void PackBgraToBgr(unsigned char* dst, const unsigned char* src, U count) {
    const bof3::simd::Isa isa = bof3::simd::ActiveIsa();
#if BOF3_SIMD_X86
    if (isa == bof3::simd::Isa::Avx2) {
        PackBgraToBgrAvx2(dst, src, count);
        return;
    }
    if (isa == bof3::simd::Isa::Ssse3 || isa == bof3::simd::Isa::Sse41) {
        PackBgraToBgrSsse3(dst, src, count);
        return;
    }
#elif BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) {
        PackBgraToBgrNeon(dst, src, count);
        return;
    }
#else
    (void)isa;
#endif
    PackBgraToBgrScalar(dst, src, 0, count);
}

bool SameState(const PipeState& a, const PipeState& b) {
    return a.texture == b.texture && a.src_blend == b.src_blend && a.dst_blend == b.dst_blend &&
           a.blend_enable == b.blend_enable && a.alpha_test == b.alpha_test && a.alpha_ref == b.alpha_ref &&
           a.alpha_func == b.alpha_func && a.color_key == b.color_key && a.specular == b.specular &&
           a.alpha_modulate == b.alpha_modulate && a.point_filter == b.point_filter && a.topology == b.topology &&
           a.grab_slot == b.grab_slot &&
           (a.grab_slot == 0 || (a.grab_off[0] == b.grab_off[0] && a.grab_off[1] == b.grab_off[1] &&
                                 a.grab_tile[0] == b.grab_tile[0] && a.grab_tile[1] == b.grab_tile[1] &&
                                 a.grab_size[0] == b.grab_size[0] && a.grab_size[1] == b.grab_size[1])) &&
           a.grab_slot2 == b.grab_slot2 &&
           (a.grab_slot2 == 0 || (a.grab_off2[0] == b.grab_off2[0] && a.grab_off2[1] == b.grab_off2[1] &&
                                  a.grab_size2[0] == b.grab_size2[0] && a.grab_size2[1] == b.grab_size2[1]));
}

bool StpFactors(U src, U dst) {
    const bool src_ok = src == 1 || src == 2 || src == 5 || src == 6;
    const bool dst_ok = dst >= 1 && dst <= 6;
    return src_ok && dst_ok;
}

namespace {
OverlayFn g_overlay;
}

void SetOverlay(OverlayFn fn) { g_overlay = fn; }

U OverlayItems(U client_w, U client_h, const PictureRect& picture, OverlayItem* items) {
    if (!g_overlay) return 0;
    const U n = g_overlay(client_w, client_h, picture, items);
    if (n > kOverlaySlots) bof3::Fatal("render: the overlay gave %u items, the slots are %u", n, kOverlaySlots);
    return n;
}

PictureRect PresentRect(U cw, U ch, U target_w, U target_h, bool snap) {
    const U kx = cw / target_w, ky = ch / target_h;
    const U k = snap ? (kx < ky ? kx : ky) : 0;
    U w = target_w * k, h = target_h * k;
    if (k == 0) {
        if (static_cast<std::uint64_t>(cw) * target_h >= static_cast<std::uint64_t>(ch) * target_w) {
            h = ch;
            w = static_cast<U>(static_cast<std::uint64_t>(ch) * target_w / target_h);
        } else {
            w = cw;
            h = static_cast<U>(static_cast<std::uint64_t>(cw) * target_h / target_w);
        }
    }
    return {(cw > w ? cw - w : 0) / 2, (ch > h ? ch - h : 0) / 2, w, h};
}

bool WriteBmp(const std::filesystem::path& path, const unsigned char* bgra, U w, U h, U pitch) {
    // 54 = the 14-byte file header and the 40-byte BITMAPINFOHEADER; rows pad
    // to 4 bytes; 2835 pixels a metre is 72 DPI.
    const U row = (w * 3 + 3) & ~3u;
    const U data_size = row * h;
    const U size = 54 + data_size;
    unsigned char header[54] = {};
    unsigned char* p = header;
    auto put16 = [&](U v) { *p++ = static_cast<unsigned char>(v); *p++ = static_cast<unsigned char>(v >> 8); };
    auto put32 = [&](U v) { put16(v & 0xFFFF); put16(v >> 16); };
    *p++ = 'B'; *p++ = 'M';
    put32(size); put32(0); put32(54);
    put32(40);
    put32(w);
    put32(h);
    put16(1);
    put16(24);
    put32(0);
    put32(data_size);
    put32(2835);
    put32(2835);
    put32(0);
    put32(0);
    static thread_local std::vector<unsigned char> row_buf;
    try {
      if (row_buf.size() < row) row_buf.resize(row);
    } catch (const std::bad_alloc&) {
      return false;
    }
    // Zero only the 0..3 trailing pad bytes; BGR writes overwrite 0 .. w*3-1.
    for (U i = w * 3; i < row; ++i) row_buf[i] = 0;
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
      bof3::Log("render: SaveFrame: cannot write the file");
      return false;
    }
    f.write(reinterpret_cast<const char*>(header), 54);
    unsigned char* dst = row_buf.data();
    for (U y = 0; y < h; ++y) {
        const unsigned char* src = bgra + static_cast<std::size_t>(h - 1 - y) * pitch;
        PackBgraToBgr(dst, src, w);
        f.write(reinterpret_cast<const char*>(dst), static_cast<std::streamsize>(row));
    }
    f.close();   // the flush is part of the write: a close that fails is a frame not saved
    const bool ok = !f.fail();
    if (!ok) bof3::Log("render: SaveFrame: cannot write the file");
    return ok;
}

namespace {

struct IsaGuard {
    bool had_override = bof3::simd::HasOverrideIsa();
    bof3::simd::Isa prev = bof3::simd::ActiveIsa();
    ~IsaGuard() {
        if (had_override) bof3::simd::SetOverrideIsa(prev);
        else bof3::simd::ClearOverrideIsa();
    }
};

struct ConvertTestCase {
    Surface s;
    U key;
    bool keyed;
    bool has_stp;
};

constexpr unsigned char kCanary = 0xA5u;
constexpr std::size_t kCanaryBytes = 32;

bool CheckCanary(const std::vector<unsigned char>& buf, std::size_t payload) noexcept {
    for (std::size_t i = payload; i < buf.size(); ++i)
        if (buf[i] != kCanary) return false;
    return true;
}

bool VerifyConvertCase(const ConvertTestCase& tc, const std::vector<unsigned char>& src,
                       const std::vector<bof3::simd::Isa>& isas) {
    const std::size_t pixels = static_cast<std::size_t>(tc.s.width) * tc.s.height;
    const std::size_t bgra_bytes = pixels * 4;
    const std::size_t stp_bytes = tc.has_stp ? pixels : 0;

    std::vector<unsigned char> ref_bgra(bgra_bytes + kCanaryBytes, kCanary);
    std::vector<unsigned char> ref_stp(stp_bytes + kCanaryBytes, kCanary);
    bof3::simd::SetOverrideIsa(bof3::simd::Isa::Scalar);
    ConvertPixels({&tc.s, src.data(), ref_bgra.data(), tc.has_stp ? ref_stp.data() : nullptr, tc.key, tc.keyed});
    if (!CheckCanary(ref_bgra, bgra_bytes) || (tc.has_stp && !CheckCanary(ref_stp, stp_bytes))) return false;

    std::vector<unsigned char> got_bgra(bgra_bytes + kCanaryBytes);
    std::vector<unsigned char> got_stp(stp_bytes + kCanaryBytes);
    for (const bof3::simd::Isa isa : isas) {
        std::fill(got_bgra.begin(), got_bgra.end(), kCanary);
        std::fill(got_stp.begin(), got_stp.end(), kCanary);
        bof3::simd::SetOverrideIsa(isa);
        ConvertPixels({&tc.s, src.data(), got_bgra.data(), tc.has_stp ? got_stp.data() : nullptr, tc.key, tc.keyed});
        if (!CheckCanary(got_bgra, bgra_bytes) || std::memcmp(got_bgra.data(), ref_bgra.data(), bgra_bytes) != 0)
            return false;
        if (tc.has_stp &&
            (!CheckCanary(got_stp, stp_bytes) || std::memcmp(got_stp.data(), ref_stp.data(), stp_bytes) != 0))
            return false;
    }
    return true;
}

struct FmtSpec {
    U rmask, gmask, bmask, amask;
};

Surface BuildTestSurface(U w, U h, U bpp, U pitch, const FmtSpec& fmt) noexcept {
    Surface s{};
    s.width = w;
    s.height = h;
    s.bpp = bpp;
    s.pitch = pitch;
    s.pf_rmask = fmt.rmask;
    s.pf_gmask = fmt.gmask;
    s.pf_bmask = fmt.bmask;
    s.pf_amask = fmt.amask;
    return s;
}

bool TestConvert16Surface(const Surface& base, const std::vector<unsigned char>& src,
                          const std::vector<bof3::simd::Isa>& isas) {
    const U keys[] = {0x0000u, 0x1234u, 0x7FFFu, 0x8000u, 0x9234u, 0xF81Fu, 0xFFFFu};
    const bool stp_modes[] = {false, true};
    for (const bool has_stp : stp_modes) {
        if (has_stp && base.pf_amask == 0) continue;
        if (!VerifyConvertCase({base, 0u, false, has_stp}, src, isas)) return false;
        for (const U key : keys)
            if (!VerifyConvertCase({base, key, true, has_stp}, src, isas)) return false;
    }
    return true;
}

bool TestConvert16TailWidth(U tw, const FmtSpec* fmts, std::size_t n_fmts,
                            const std::vector<bof3::simd::Isa>& isas) {
    const U pitch = ((tw * 2 + 15u) & ~15u) + 16u;
    std::vector<unsigned char> src(static_cast<std::size_t>(2) * pitch, kCanary);
    for (U y = 0; y < 2; ++y) {
        for (U x = 0; x < tw; ++x) {
            const std::uint16_t v = static_cast<std::uint16_t>((y * 0x8000u) | ((x * 0x1357u) & 0x7FFFu));
            std::memcpy(src.data() + static_cast<std::size_t>(y) * pitch + static_cast<std::size_t>(x) * 2, &v, 2);
        }
    }
    for (std::size_t i = 0; i < n_fmts; ++i)
        if (!TestConvert16Surface(BuildTestSurface(tw, 2, 16, pitch, fmts[i]), src, isas)) return false;
    return true;
}

bool TestConvert16Exhaustive(const std::vector<bof3::simd::Isa>& isas) {
    // 256 x 256 surface covering every 16-bit value 0x0000..0xFFFF with extra pitch padding.
    constexpr U kW = 256, kH = 256, kPitch = kW * 2 + 16;
    std::vector<unsigned char> full_src(static_cast<std::size_t>(kH) * kPitch, kCanary);
    for (U y = 0; y < kH; ++y) {
        for (U x = 0; x < kW; ++x) {
            const std::uint16_t v = static_cast<std::uint16_t>((y << 8) | x);
            std::memcpy(full_src.data() + static_cast<std::size_t>(y) * kPitch + static_cast<std::size_t>(x) * 2, &v, 2);
        }
    }
    constexpr FmtSpec kFmts[] = {
        {0x7C00u, 0x03E0u, 0x001Fu, 0x8000u},
        {0x7C00u, 0x03E0u, 0x001Fu, 0u},
        {0xF800u, 0x07E0u, 0x001Fu, 0u},
    };
    for (const FmtSpec& fmt : kFmts)
        if (!TestConvert16Surface(BuildTestSurface(kW, kH, 16, kPitch, fmt), full_src, isas)) return false;

    // Odd and boundary widths for SIMD/scalar tail coverage.
    const U tail_widths[] = {0, 1, 3, 7, 8, 9, 15, 16, 17, 23, 24, 31, 33};
    for (const U tw : tail_widths)
        if (!TestConvert16TailWidth(tw, kFmts, sizeof(kFmts) / sizeof(kFmts[0]), isas)) return false;
    return true;
}

bool TestConvert32Width(U w, const std::vector<bof3::simd::Isa>& isas) {
    const U keys[] = {0x00000000u, 0x12345678u, 0x00345678u, 0xFF123456u, 0xFFFFFFFFu};
    const U h = (w == 64) ? 64u : 2u;
    const U pitch = w * 4 + 16u;
    std::vector<unsigned char> src(static_cast<std::size_t>(h) * pitch, kCanary);
    U state = 0x12345678u ^ w;
    for (U y = 0; y < h; ++y) {
        for (U x = 0; x < w; ++x) {
            const U idx = y * w + x;
            U v = (idx < 5) ? keys[idx] : (state = state * 1664525u + 1013904223u);
            std::memcpy(src.data() + static_cast<std::size_t>(y) * pitch + static_cast<std::size_t>(x) * 4, &v, 4);
        }
    }
    const Surface s = BuildTestSurface(w, h, 32, pitch, {0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0u});
    if (!VerifyConvertCase({s, 0u, false, false}, src, isas)) return false;
    for (const U key : keys)
        if (!VerifyConvertCase({s, key, true, false}, src, isas)) return false;
    return true;
}

bool TestConvert32(const std::vector<bof3::simd::Isa>& isas) {
    const U widths[] = {0, 1, 3, 4, 5, 7, 8, 9, 15, 16, 17, 64};
    for (const U w : widths)
        if (!TestConvert32Width(w, isas)) return false;
    return true;
}

bool CheckSwapAndPackCount(U count, const std::vector<bof3::simd::Isa>& isas) {
    const std::size_t bytes4 = static_cast<std::size_t>(count) * 4;
    const std::size_t bytes3 = static_cast<std::size_t>(count) * 3;
    std::vector<unsigned char> src(bytes4);
    U state = 0x9E3779B9u ^ count;
    for (std::size_t i = 0; i < bytes4; ++i) {
        state = state * 1664525u + 1013904223u;
        src[i] = static_cast<unsigned char>(state >> 24);
    }

    std::vector<unsigned char> ref_swap(bytes4 + kCanaryBytes, kCanary);
    std::vector<unsigned char> ref_pack(bytes3 + kCanaryBytes, kCanary);
    bof3::simd::SetOverrideIsa(bof3::simd::Isa::Scalar);
    SwapRB32(ref_swap.data(), src.data(), count);
    PackBgraToBgr(ref_pack.data(), src.data(), count);
    if (!CheckCanary(ref_swap, bytes4) || !CheckCanary(ref_pack, bytes3)) return false;

    for (const bof3::simd::Isa isa : isas) {
        bof3::simd::SetOverrideIsa(isa);

        std::vector<unsigned char> got_swap(bytes4 + kCanaryBytes, kCanary);
        std::vector<unsigned char> got_pack(bytes3 + kCanaryBytes, kCanary);
        SwapRB32(got_swap.data(), src.data(), count);
        PackBgraToBgr(got_pack.data(), src.data(), count);
        if (!CheckCanary(got_swap, bytes4) || std::memcmp(got_swap.data(), ref_swap.data(), bytes4) != 0)
            return false;
        if (!CheckCanary(got_pack, bytes3) || std::memcmp(got_pack.data(), ref_pack.data(), bytes3) != 0)
            return false;

        std::vector<unsigned char> inplace(bytes4 + kCanaryBytes, kCanary);
        if (bytes4 > 0) std::memcpy(inplace.data(), src.data(), bytes4);
        SwapRB32(inplace.data(), inplace.data(), count);
        if (!CheckCanary(inplace, bytes4) || std::memcmp(inplace.data(), ref_swap.data(), bytes4) != 0)
            return false;

        if (bytes4 > 0) std::memcpy(inplace.data(), src.data(), bytes4);
        PackBgraToBgr(inplace.data(), inplace.data(), count);
        if (!CheckCanary(inplace, bytes4) || std::memcmp(inplace.data(), ref_pack.data(), bytes3) != 0)
            return false;
    }
    return true;
}

bool TestSwapAndPack(const std::vector<bof3::simd::Isa>& isas) {
    const U counts[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 31, 32, 33, 4096};
    for (const U count : counts)
        if (!CheckSwapAndPackCount(count, isas)) return false;
    return true;
}

}  // namespace

bool SelfTestPixelSimd() {
    IsaGuard guard;
    std::vector<bof3::simd::Isa> isas;
    const bof3::simd::Isa all[] = {bof3::simd::Isa::Sse2, bof3::simd::Isa::Ssse3, bof3::simd::Isa::Sse41,
                                   bof3::simd::Isa::Avx2, bof3::simd::Isa::Neon};
    for (const bof3::simd::Isa isa : all)
        if (bof3::simd::Supports(isa)) isas.push_back(isa);
    return TestConvert16Exhaustive(isas) && TestConvert32(isas) && TestSwapAndPack(isas);
}

}  // namespace render
