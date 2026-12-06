// Capcom's x87 arithmetic in portable C++: one shared home for the rules every
// rewritten x87 block follows (the x87 round, wave X1; docs/x87-yield-round.md
// sections 2 and 8, docs/x87-control-word.md 2). d3d.cpp's draw handlers and
// sound.cpp's fades use it, and wave X2's effect files.
//
// The precision rule. Capcom's code runs under the control word 0x027F and no
// other: its only fldcw are _ftol's two and _controlfp's one, and no fninit,
// fldenv, frstor or fxrstor lies on an instruction boundary of its code
// section (the coordinator's scan of every byte offset, 2026-12-05). Under
// 0x027F each fadd, fsub, fmul and fdiv rounds its result to a 53-bit
// significand, to nearest, keeping the x87's wide exponent. A chain that
// starts from float or 32-bit integer operands and stays far inside a double's
// exponent range (no result above 2^300 in size, none nonzero below 2^-300) is
// therefore the same `double` operations, each rounded once, on every target:
// SSE2 on i686 and x86-64, NEON on ARM64, with -ffp-contract=off (no fused
// multiply-add). An `fstp dword` is one rounding of that double to a float. A
// chain is written as its instructions, in Capcom's order: Fld (or Fild), then
// one call per instruction, then Fstp or Ftol. A caller whose chain could leave
// that exponent range must not use these.
//
// The NaN rules. A `double` operation does not give the x87's NaN alike on
// every target, so the NaN cases are made from the bits, as the x87 makes them:
// - fld of a float quiets a signalling NaN: the quiet bit set, the payload and
//   the sign kept.
// - With one NaN operand the result is that NaN, quieted.
// - With two NaN operands: a signalling NaN read from memory against the quiet
//   NaN on the stack gives the stack's. Otherwise the larger significand wins,
//   and of two equal significands the positive one.
// - An invalid operation of two numbers (0 * inf, inf - inf, 0 / 0, inf / inf)
//   gives the indefinite, the negative quiet NaN 0xFFF8000000000000
//   (0xFFC00000 stored as a float).
// - fchs flips the sign bit of a NaN too.
// - fstp dword of a NaN keeps its sign and the top 23 bits of its payload.
// SSE2 gives the indefinite too, but of two NaNs it takes the first operand by
// position (and the compiler may commute an operation's operands); NEON makes a
// positive default NaN for an invalid operation.
//
// The measurements behind the NaN rules, both on the desktop's x87 (Ryzen 5
// 7600X) under 0x027F against these rules: x1d-scratch/nan_probe.cpp, 1.79 M
// NaN operand pairs through the draw handlers' instructions, 0 differ; and
// x1s-scratch/nanrule.cpp, 2 M NaN pairs through fld m32 then fadd and fsub
// m32, 0 differ. _ftol (0x5B9550) is x87_convert.h's Ftol: toward zero to 64
// bits, the low dword. Wave X2's additions (fiadd, the register forms, the
// memory operands, the compares) were each probed by the unit that wrote them
// and again together, as they stand here, by x2h-scratch/x87_ops_probe.cpp
// (i686 and x86-64 builds against the x87 under 0x027F).
#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/platform/x87_convert.h"

namespace bof3::x87 {

// A value in an x87 register under 0x027F.
struct St {
    double v;
};

inline bool IsNanF(std::uint32_t b) { return (b & 0x7FFFFFFFu) > 0x7F800000u; }
inline bool IsNan(double d) { return (std::bit_cast<std::uint64_t>(d) & 0x7FFFFFFFFFFFFFFFull) > 0x7FF0000000000000ull; }

// A float as an x87 register holds it: exact, a NaN quiet with its payload.
inline double Widen(std::uint32_t b) {
    if (!IsNanF(b)) return static_cast<double>(std::bit_cast<float>(b));
    return std::bit_cast<double>(std::uint64_t{b >> 31} << 63 | 0x7FF8000000000000ull | std::uint64_t{b & ((std::uint32_t{1} << 23) - 1)} << 29);
}

// Of two quiet NaNs: the larger significand; at equal ones the positive.
inline double Larger(double a, double b) {
    const std::uint64_t x = std::bit_cast<std::uint64_t>(a), y = std::bit_cast<std::uint64_t>(b);
    const std::uint64_t fx = x & 0xFFFFFFFFFFFFFull, fy = y & 0xFFFFFFFFFFFFFull;
    if (fx != fy) return fx > fy ? a : b;
    return (x >> 63) == 0 ? a : b;
}

// The x87's indefinite, the negative quiet NaN an invalid operation gives.
// SSE2 gives the same; ARM64 a positive one.
inline double Indefinite() { return std::bit_cast<double>(0xFFF8000000000000ull); }

// r, the double result of an x87 operation on the numbers or NaNs a and b:
// a NaN made of two numbers (0 / 0, inf - inf, 0 * inf) is the indefinite.
inline double X87Nan(double r, double a, double b) { return IsNan(r) && !IsNan(a) && !IsNan(b) ? Indefinite() : r; }

enum class Op { kAdd, kSub, kSubr, kMul, kDiv, kDivr };

// st(0) op b: b the other operand as a register holds it, `b_signalling` when
// it is a float signalling NaN read from memory.
inline St Apply(St a, double b, bool b_signalling, Op op) {
    const bool an = IsNan(a.v), bn = IsNan(b);
    if (an || bn) {
        if (!bn) return a;
        if (!an) return {b};
        if (b_signalling) return a;
        return {Larger(a.v, b)};
    }
    double r = 0;
    switch (op) {
    case Op::kAdd: r = a.v + b; break;
    case Op::kSub: r = a.v - b; break;
    case Op::kSubr: r = b - a.v; break;
    case Op::kMul: r = a.v * b; break;
    case Op::kDiv: r = a.v / b; break;
    case Op::kDivr: r = b / a.v; break;
    }
    return {X87Nan(r, a.v, b)};
}

inline St Mem(St a, float m, Op op) {
    const std::uint32_t b = std::bit_cast<std::uint32_t>(m);
    return Apply(a, Widen(b), IsNanF(b) && (b & std::uint32_t{1} << 22) == 0   /* the float quiet bit */, op);
}

// fld dword m
inline St Fld(float m) { return {Widen(std::bit_cast<std::uint32_t>(m))}; }
// fild dword m: exact
inline St Fild(std::int32_t m) { return {static_cast<double>(m)}; }
// fild qword m, for a value below 2^32 (Capcom's zero-extended dword): exact
inline St FildQ(std::uint32_t m) { return {static_cast<double>(m)}; }
// fadd / fsub / fsubr / fmul / fdiv / fdivr dword m
inline St Fadd(St a, float m) { return Mem(a, m, Op::kAdd); }
inline St Fsub(St a, float m) { return Mem(a, m, Op::kSub); }
inline St Fsubr(St a, float m) { return Mem(a, m, Op::kSubr); }
inline St Fmul(St a, float m) { return Mem(a, m, Op::kMul); }
inline St Fdiv(St a, float m) { return Mem(a, m, Op::kDiv); }
inline St Fdivr(St a, float m) { return Mem(a, m, Op::kDivr); }
// fimul / fidiv dword m: the integer exact, never a NaN
inline St Fimul(St a, std::int32_t m) { return Apply(a, static_cast<double>(m), false, Op::kMul); }
inline St Fidiv(St a, std::int32_t m) { return Apply(a, static_cast<double>(m), false, Op::kDiv); }
// Two registers, both quiet if NaNs: fmulp st(1) is st(1) * st(0)
inline St Fmul(St a, St b) { return Apply(a, b.v, false, Op::kMul); }
// fchs: the sign bit flipped, a NaN's too
inline St Fchs(St a) { return {std::bit_cast<double>(std::bit_cast<std::uint64_t>(a.v) ^ (std::uint64_t{1} << 63))}; }
// fiadd dword m: the integer exact, never a NaN
inline St Fiadd(St a, std::int32_t m) { return Apply(a, static_cast<double>(m), false, Op::kAdd); }
// Two registers, both quiet if NaNs, `a` the destination: fadd st(0), st(i) is
// Fadd(st(0), st(i)); faddp st(1), st(0) is Fadd(st(1), st(0)); fsub st(0), st(i)
// is Fsub(st(0), st(i)); fsubp st(1), st(0) (st(1) - st(0)) is Fsub(st(1), st(0)).
// The x87 adds two NaNs alike in either order, so faddp's operand order does
// not matter; fsub's does.
inline St Fadd(St a, St b) { return Apply(a, b.v, false, Op::kAdd); }
inline St Fsub(St a, St b) { return Apply(a, b.v, false, Op::kSub); }

// fstp dword: one rounding to nearest; a NaN keeps its sign and top payload.
inline float Fstp(St a) {
    if (!IsNan(a.v)) return static_cast<float>(a.v);
    const std::uint64_t x = std::bit_cast<std::uint64_t>(a.v);
    return std::bit_cast<float>(static_cast<std::uint32_t>(x >> 63) << 31 | 0x7F800000u | static_cast<std::uint32_t>((x & 0xFFFFFFFFFFFFFull) >> 29));
}

// call _ftol (0x5B9550): toward zero to 64 bits, the low dword
inline std::uint32_t Ftol(St a) { return Ftol(a.v); }

// Memory operands. A dword of the game's memory read as its bits (memcpy, so
// no x87 load: on i686 a float a function returns passes through st(0), whose
// load would quiet a signalling NaN before the instruction does), the float
// cast at the call; a float stored with memcpy.
inline std::uint32_t Dword(const void* p) {
    std::uint32_t v;
    std::memcpy(&v, p, sizeof v);
    return v;
}
// fld / fadd / fsub / fsubr / fmul / fdiv / fdivr dword [p]
inline St Fld(const void* p) { return Fld(std::bit_cast<float>(Dword(p))); }
inline St Fadd(St a, const void* p) { return Fadd(a, std::bit_cast<float>(Dword(p))); }
inline St Fsub(St a, const void* p) { return Fsub(a, std::bit_cast<float>(Dword(p))); }
inline St Fsubr(St a, const void* p) { return Fsubr(a, std::bit_cast<float>(Dword(p))); }
inline St Fmul(St a, const void* p) { return Fmul(a, std::bit_cast<float>(Dword(p))); }
inline St Fdiv(St a, const void* p) { return Fdiv(a, std::bit_cast<float>(Dword(p))); }
inline St Fdivr(St a, const void* p) { return Fdivr(a, std::bit_cast<float>(Dword(p))); }
// fstp dword [p]
inline void Fstp(void* p, St a) {
    const float f = Fstp(a);
    std::memcpy(p, &f, sizeof f);
}

// The compares: fcom / fcomp dword m, fcompp or fcom st(i), then fnstsw. The
// condition bits they set in the status word: C0 when st(0) is below the other
// operand, C3 when equal, all three (C0, C2, C3) when unordered (a NaN either
// side, quiet or signalling: fcom raises invalid, masked under 0x027F). +0 and
// -0 are equal; a denormal compares by its value (the x87 does not flush it).
// The NaN's payload and sign never matter, only whether one is there.
inline constexpr std::uint16_t kC0 = 1u << 8;
inline constexpr std::uint16_t kC2 = 1u << 10;
inline constexpr std::uint16_t kC3 = 1u << 14;
// The status bits (C3, C2, C0 in the x87's positions) of a compare of st(0)
// with `b`, b as a register holds it (a float widened exactly, an integer
// exact).
inline std::uint16_t FcomStatus(St a, double b) {
    if (IsNan(a.v) || IsNan(b)) return kC3 | kC2 | kC0;
    return a.v == b ? kC3 : a.v < b ? kC0 : 0u;
}
// fcom / fcomp dword m; dword [p]
inline std::uint16_t FcomStatus(St a, float m) { return FcomStatus(a, Widen(std::bit_cast<std::uint32_t>(m))); }
inline std::uint16_t FcomStatus(St a, const void* p) { return FcomStatus(a, std::bit_cast<float>(Dword(p))); }
// The two tests the game's code makes of them, as plain compares (each is the
// same answer as FcomStatus's bits; the probe tests both):
// `test ah, 1` (C0): below or unordered.
inline bool FcomC0(St a, double b) { return !(a.v >= b); }
// `test ah, 0x41` (C0 | C3): below, equal or unordered.
inline bool FcomC0C3(St a, double b) { return !(a.v > b); }
// The same against fcom dword [p]: the float compared as its value (widened
// exactly; a NaN's quieting changes no answer).
inline bool FcomC0(St a, const void* p) { return FcomC0(a, static_cast<double>(std::bit_cast<float>(Dword(p)))); }
inline bool FcomC0C3(St a, const void* p) { return FcomC0C3(a, static_cast<double>(std::bit_cast<float>(Dword(p)))); }

}  // namespace bof3::x87
