// simd.h — Zero-cost cross-platform SIMD ISA detection and dispatch helpers.
//
// Header-only, C++17-compatible, and free of OS headers so both the main
// C++20 build and standalone host test builds (tools/bgm/host,
// tools/media_host) can include it directly.
//
// Detection uses compiler-provided CPUID intrinsics on x86/x86_64 GCC/Clang
// (including static llvm-mingw i686/x86_64, Linux, macOS, and Android x86_64)
// and resolves to Neon at compile time on ARM64. An optional runtime override
// hook is provided strictly for host tests that verify cross-ISA bit-exact
// parity on a single machine; production call sites cache off HostIsa().
#pragma once

#include <atomic>
#include <cstdint>

#if (defined(__x86_64__) || defined(__i386__)) && (defined(__clang__) || defined(__GNUC__))
#define BOF3_SIMD_X86 1
#else
#define BOF3_SIMD_X86 0
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#define BOF3_SIMD_ARM64 1
#else
#define BOF3_SIMD_ARM64 0
#endif

#if BOF3_SIMD_X86
#define BOF3_SIMD_TARGET(feat) __attribute__((target(feat)))
#include <cpuid.h>
#include <immintrin.h>
#else
#define BOF3_SIMD_TARGET(feat)
#endif

namespace bof3::simd {

enum class Isa : unsigned {
    Scalar = 0,
    Sse2 = 1,
    Ssse3 = 2,
    Sse41 = 3,
    Avx2 = 4,
    Neon = 5,
};

inline const char* IsaName(Isa isa) noexcept {
    switch (isa) {
        case Isa::Scalar: return "scalar";
        case Isa::Sse2:   return "sse2";
        case Isa::Ssse3:  return "ssse3";
        case Isa::Sse41:  return "sse4.1";
        case Isa::Avx2:   return "avx2";
        case Isa::Neon:   return "neon";
    }
    return "unknown";
}

namespace detail {

constexpr unsigned kNoOverride = 0xFFu;

inline std::atomic<unsigned>& OverrideSlot() noexcept {
    static std::atomic<unsigned> s_override{kNoOverride};
    return s_override;
}

inline std::atomic<std::uint64_t>& OverrideGenSlot() noexcept {
    static std::atomic<std::uint64_t> s_gen{0};
    return s_gen;
}

#if BOF3_SIMD_X86
BOF3_SIMD_TARGET("xsave")
inline std::uint64_t ReadXcr0() noexcept {
    return static_cast<std::uint64_t>(_xgetbv(0));
}
#endif

}   // namespace detail

#if BOF3_SIMD_ARM64

inline constexpr Isa DetectIsa() noexcept { return Isa::Neon; }
inline constexpr Isa HostIsa() noexcept { return Isa::Neon; }

#elif BOF3_SIMD_X86

inline Isa DetectIsa() noexcept {
    const unsigned max_leaf = __get_cpuid_max(0, nullptr);
    if (max_leaf < 1) return Isa::Scalar;

    unsigned eax = 0, ebx = 0, ecx = 0, edx = 0;
    if (__get_cpuid(1, &eax, &ebx, &ecx, &edx) == 0) return Isa::Scalar;

    if ((edx & (1u << 26)) == 0) return Isa::Scalar;
    Isa best = Isa::Sse2;

    if ((ecx & (1u << 9)) == 0) return best;
    best = Isa::Ssse3;

    if ((ecx & (1u << 19)) == 0) return best;
    best = Isa::Sse41;

    const bool osxsave = (ecx & (1u << 27)) != 0;
    const bool avx = (ecx & (1u << 28)) != 0;
    if (osxsave && avx && (detail::ReadXcr0() & 0x6u) == 0x6u && max_leaf >= 7) {
        unsigned eax7 = 0, ebx7 = 0, ecx7 = 0, edx7 = 0;
        if (__get_cpuid_count(7, 0, &eax7, &ebx7, &ecx7, &edx7) != 0 && (ebx7 & (1u << 5)) != 0) {
            best = Isa::Avx2;
        }
    }
    return best;
}

inline Isa HostIsa() noexcept {
    static const Isa s_isa = DetectIsa();
    return s_isa;
}

#else

inline Isa DetectIsa() noexcept { return Isa::Scalar; }

inline Isa HostIsa() noexcept {
    static const Isa s_isa = DetectIsa();
    return s_isa;
}

#endif

inline bool Supports(Isa isa) noexcept {
    if (isa == Isa::Scalar) return true;
    const Isa host = HostIsa();
    if (isa == Isa::Neon) return host == Isa::Neon;
    if (host == Isa::Neon) return false;
    return static_cast<unsigned>(isa) <= static_cast<unsigned>(host);
}

// Host-test override hooks for verifying cross-ISA bit-exact parity on one
// machine. Production dispatch paths should cache against HostIsa().
inline void SetOverrideIsa(Isa isa) noexcept {
    detail::OverrideSlot().store(static_cast<unsigned>(isa), std::memory_order_relaxed);
    detail::OverrideGenSlot().fetch_add(1, std::memory_order_release);
}

inline void ClearOverrideIsa() noexcept {
    detail::OverrideSlot().store(detail::kNoOverride, std::memory_order_relaxed);
    detail::OverrideGenSlot().fetch_add(1, std::memory_order_release);
}

inline bool HasOverrideIsa() noexcept {
    return detail::OverrideSlot().load(std::memory_order_relaxed) != detail::kNoOverride;
}

inline std::uint64_t OverrideGeneration() noexcept {
    return detail::OverrideGenSlot().load(std::memory_order_acquire);
}

inline Isa ActiveIsa() noexcept {
    const unsigned ov = detail::OverrideSlot().load(std::memory_order_relaxed);
    if (ov != detail::kNoOverride) return static_cast<Isa>(ov);
    return HostIsa();
}

}   // namespace bof3::simd
