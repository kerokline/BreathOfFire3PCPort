// bof3::os::fp, the running thread's floating-point control state, read and
// written per architecture (docs/x87-control-word.md sections 4 and 5, the
// owner's calls 3 to 7 of section 7, 2026-12-06): the x87 control word and
// MXCSR on x86 (i686 and x86-64), FPCR on ARM64. Each reader and writer is
// one instruction; this header is the one place they are written, behind the
// architecture test, for render_common.h's FpuGuard, the own stacks
// (os/own_stack.h), the exe hosts' ExeHost_SetX87 and the stack watches.
//
// Part of the operating-system seam's rule (os/os.h): nothing here logs or
// stops. The callers own the message.
#pragma once

#include <cstdint>

#if defined(__aarch64__)
#include <cfenv>
#endif

namespace bof3::os::fp {

#if defined(__i386__) || defined(__x86_64__)

// The x87 control word (fnstcw / fldcw) and MXCSR (stmxcsr / ldmxcsr), each
// through a pointer: a caller that keeps the value in a structure gets the one
// store or load the instruction makes, as the asm it replaced did.
inline void StoreX87(std::uint16_t* to) { __asm__ volatile("fnstcw %0" : "=m"(*to)); }
inline void LoadX87(const std::uint16_t* from) { __asm__ volatile("fldcw %0" : : "m"(*from)); }
inline void StoreMxcsr(std::uint32_t* to) { __asm__ volatile("stmxcsr %0" : "=m"(*to)); }
inline void LoadMxcsr(const std::uint32_t* from) { __asm__ volatile("ldmxcsr %0" : : "m"(*from)); }

// The game's x87 word: 53-bit precision, round to nearest, every exception
// masked (docs/x87-control-word.md 2.1).
inline constexpr std::uint16_t kGameX87 = 0x027F;

// MXCSR (Intel SDM vol. 1, 10.2.3): bits 0 to 5 are the sticky exception
// flags (IE DE ZE OE UE PE), bit 6 DAZ, bits 7 to 12 the six masks (IM DM ZM
// OM UM PM), bits 13 and 14 the rounding control, bit 15 FZ, bits 16 to 31
// reserved. kMxcsrControl is bits 6 to 15: every control bit, no flag. Its
// default, kMxcsrDefault, is every mask set, round to nearest, DAZ and FZ off:
// what the processor starts with and what every thread of ours was measured
// to run under (docs/x87-control-word.md 5).
inline constexpr std::uint32_t kMxcsrControl = 0xFFC0;
inline constexpr std::uint32_t kMxcsrDefault = 0x1F80;

// What an own stack carries from its caller (OwnStackSpec::callers_fp_mode):
// the whole x87 control word, precision control with it, which <cfenv> has
// no form for.
struct CarriedMode {
    std::uint16_t x87;
};
inline void SaveCarried(CarriedMode* to) { StoreX87(&to->x87); }
inline bool LoadCarried(const CarriedMode* from) {
    LoadX87(&from->x87);
    return true;
}

#elif defined(__aarch64__)

// FPCR (Arm ARM, FPCR): the rounding mode and the flush, NaN and trap
// controls of the scalar and NEON arithmetic. Read and written whole with
// mrs / msr; FPSR, the status flags, is a register of its own and untouched.
inline std::uint64_t Fpcr() {
    std::uint64_t v;
    __asm__ volatile("mrs %0, fpcr" : "=r"(v));
    return v;
}
inline void SetFpcr(std::uint64_t v) { __asm__ volatile("msr fpcr, %0" : : "r"(v)); }

// The FPCR bits that change what our arithmetic computes: FIZ (bit 0), AH (1),
// NEP (2), the trap enables IOE DZE OFE UFE IXE (8 to 12) and IDE (15), FZ16
// (19), RMode (22 and 23), FZ (24), DN (25). The default of each is 0: round
// to nearest, no flush, NaNs propagated, no trap. The other bits are AArch32's
// or half-precision formats' alone (Len, Stride, AHP) or reserved.
inline constexpr std::uint64_t kFpcrControl = (std::uint64_t{1} << 0) | (std::uint64_t{1} << 1) | (std::uint64_t{1} << 2) |
                                              (std::uint64_t{0x1F} << 8) | (std::uint64_t{1} << 15) |
                                              (std::uint64_t{1} << 19) | (std::uint64_t{3} << 22) |
                                              (std::uint64_t{1} << 24) | (std::uint64_t{1} << 25);
inline constexpr std::uint64_t kFpcrDefault = 0;

// What an own stack carries from its caller (OwnStackSpec::callers_fp_mode):
// the rounding mode, the one part of FPCR our code could depend on
// (docs/x87-control-word.md 4.3, call 4). LoadCarried is false when
// fesetround refuses the mode, which fegetround gave: the caller stops.
struct CarriedMode {
    int rounding;
};
inline void SaveCarried(CarriedMode* to) { to->rounding = std::fegetround(); }
inline bool LoadCarried(const CarriedMode* from) { return std::fesetround(from->rounding) == 0; }

#else
#error "os/fp_control.h: the floating-point control state is written for x86 and ARM64; this architecture needs its own answer"
#endif

}  // namespace bof3::os::fp
