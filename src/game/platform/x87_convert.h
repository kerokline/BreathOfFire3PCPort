// The x87's float-to-integer conversions, in portable C++ (the x87 round, unit
// X0-c; docs/x87-yield-round.md section 3, docs/x87-arm64-probes.md 3 and 6.3).
//
// A rewritten block converts through these and never through a bare cast: a
// C++ cast of an out-of-range value is undefined, and the machines answer it
// differently (ARM64 saturates `(int)3e9` to 0x7FFFFFFF; the x87 stores the
// integer indefinite). Each helper here gives the x87's answer on every target.
//
// No asm, no `long double`, and no floating-point arithmetic: every helper
// reads the double's bits and works in integers, so it gives the same bits
// whether the compiler evaluates `double` in the x87 (the i686 build, under the
// game's control word 0x027F), in SSE2 or in NEON. The self-test
// (x87_convert.cpp, x87_convert_fuzz.cpp) checks them against the x87
// instructions on i686 and against fixed answers everywhere.
//
// What the x87 does, and so what these do:
//
// - FISTP m16 / m32 / m64 (and FIST m16 / m32, the same conversion without the
//   pop) round st(0) to an integer under the control word's rounding field
//   (bits 10..11), then store it if it fits the width. Precision control (bits
//   8..9) plays no part. NaN, either infinity and a rounded value outside the
//   width store the integer indefinite: 0x8000, 0x80000000 or
//   0x8000000000000000 - with the invalid-operation exception masked, as every
//   control word the game sets has it (0x027F and its copies). The test of
//   range is on the rounded value: 32767.5 rounded to nearest is 32768, past
//   16 bits, so the indefinite; -32768.5 rounded to nearest is -32768, which
//   fits. Both zeros store 0. Rounding to nearest takes the even integer at a
//   half.
// - FRNDINT rounds st(0) to an integral value under the same field. A NaN
//   comes back quiet with its payload; an infinity, a zero, and any value of
//   2^52 or more in size come back unchanged; a value that rounds to zero
//   keeps its sign (-0.3 to nearest is -0.0).
// - The CRT's _ftol (0x5B9550 in BOF3.exe, MSVC 6; tools/pe_disasm.py
//   0x5B9550:15, read 2026-12-05): fnstcw to a local, `or ah, 0x0C` into a
//   copy (rounding toward zero; precision and masks kept), fldcw the copy,
//   fistp qword, fldcw the saved word back, the 64-bit result in edx:eax. So
//   the control word comes back as it was, and the answer is FISTP m64 toward
//   zero whatever the caller's rounding. Callers read eax (the low dword) -
//   the indefinite's low dword is 0.
//
// What a `double` argument loses against the x87's 80-bit register:
//
// - A value past a double's exponent range cannot be given. For the integer
//   conversions this changes nothing: a value that large is the indefinite
//   either way, and one that small converts to 0 toward zero and to nearest.
//   It does change Round::kDown and Round::kUp for a value below a double's
//   smallest denormal (2^-1074): the x87 gives -1 or 1, and the double that
//   such a value rounds to may be 0, which gives 0. No conversion in the
//   game's code uses those two modes (the survey of X0-c: every one is
//   _ftol's toward zero).
// - A caller that holds a wider intermediate - a 64-bit significand, as after
//   `fild qword`, `fpatan` (which precision control does not touch), or any
//   result the precision control leaves at 64 bits - and rounds it to a
//   double before the call rounds twice. The x87 converts the wide value
//   once. They differ where the wide value lies within half a double's ulp of
//   the rounding's edge: 0.99999999999999999 (64-bit) truncates to 0 on the
//   x87 and rounds to the double 1.0 first, which truncates to 1; 2^53 + 1
//   from `fild qword` converts to 2^53 + 1 on the x87 and to 2^53 through a
//   double. Under 0x027F every fadd / fsub / fmul / fdiv / fsqrt result is
//   already rounded to 53 bits, so this concerns the loads and fpatan, and the
//   exponent: an intermediate past a double's range that a later operation
//   brings back (docs/x87-arm64-probes.md 3). The hosted fuzz decides those
//   block by block.
// - A signalling NaN passed through the i686 x87 calling convention may arrive
//   quiet. Every helper answers a signalling NaN as the quiet one, as the x87
//   does (fld quiets it), so the answer does not depend on it.
//
// The status word's sticky flags (invalid, precision) are not modelled: no
// block the census lists reads them.
#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

namespace bof3::x87 {

// The control word's rounding field, bits 10..11, by its value.
enum class Round : std::uint8_t {
    kNearest = 0,   // to nearest, a half to the even integer (0x027F's)
    kDown = 1,      // toward -infinity
    kUp = 2,        // toward +infinity
    kZero = 3,      // toward zero (_ftol's, `or ah, 0x0C`)
};

// The rounding a control word selects.
constexpr Round RoundOf(std::uint16_t control_word) { return static_cast<Round>((control_word >> 10) & 3u); }

namespace detail {

inline std::uint64_t Bits(double v) {
    std::uint64_t b;
    std::memcpy(&b, &v, sizeof b);
    return b;
}

inline double FromBits(std::uint64_t b) {
    double v;
    std::memcpy(&v, &b, sizeof v);
    return v;
}

constexpr std::uint64_t kSign = 0x8000000000000000ull;
constexpr std::uint64_t kFraction = 0x000FFFFFFFFFFFFFull;
constexpr std::uint64_t kQuiet = 0x0008000000000000ull;

// |v| rounded to an integer under `r`, for a finite v: the magnitude, and
// whether it is below 2^64 (`fits`). A NaN or an infinity gives fits false.
struct Magnitude {
    std::uint64_t value;
    bool fits;
};

inline Magnitude RoundedMagnitude(std::uint64_t bits, Round r) {
    const bool negative = (bits & kSign) != 0;
    const unsigned biased = static_cast<unsigned>(bits >> 52) & 0x7FFu;
    if (biased == 0x7FFu) return {0, false};
    std::uint64_t significand = bits & kFraction;
    if (biased != 0) significand |= kFraction + 1;   // the hidden bit
    if (significand == 0) return {0, true};          // +0, -0
    // v = significand * 2^scale; a denormal's scale is the smallest normal's.
    const int scale = (biased == 0 ? 1 : static_cast<int>(biased)) - 1075;
    if (scale >= 0) {
        // An integer of 2^52 or more: exact. Past 2^63 it is the indefinite
        // at every width (2^63 itself fits only negated, as -2^63).
        if (scale > 11) return {0, false};
        return {significand << scale, true};
    }
    const unsigned shift = static_cast<unsigned>(-scale);
    std::uint64_t whole, rest;   // whole part, and the fraction's bits
    bool above_half, at_half;
    if (shift >= 64) {
        // Below 2^-11 in size: no whole part, a fraction below a half.
        whole = 0;
        rest = significand;
        above_half = at_half = false;
    } else {
        whole = significand >> shift;
        rest = significand & ((std::uint64_t{1} << shift) - 1);
        const std::uint64_t half = std::uint64_t{1} << (shift - 1);
        above_half = rest > half;
        at_half = rest == half;
    }
    bool away = false;   // one more in size
    switch (r) {
    case Round::kNearest: away = above_half || (at_half && (whole & 1) != 0); break;
    case Round::kDown: away = negative && rest != 0; break;
    case Round::kUp: away = !negative && rest != 0; break;
    case Round::kZero: away = false; break;
    }
    return {whole + (away ? 1 : 0), true};
}

// FISTP to `width` bits (16, 32 or 64): the stored pattern, sign-extended to
// 64 bits; the indefinite is the width's most negative value.
inline std::int64_t Fistp(double v, Round r, unsigned width) {
    const std::uint64_t bits = Bits(v);
    const std::uint64_t indefinite = std::uint64_t{0} - (std::uint64_t{1} << (width - 1));   // sign-extended
    const Magnitude m = RoundedMagnitude(bits, r);
    if (!m.fits) return static_cast<std::int64_t>(indefinite);
    const std::uint64_t limit = std::uint64_t{1} << (width - 1);   // -limit fits, +limit does not
    if ((bits & kSign) != 0) {
        if (m.value > limit) return static_cast<std::int64_t>(indefinite);
        return static_cast<std::int64_t>(std::uint64_t{0} - m.value);
    }
    if (m.value >= limit) return static_cast<std::int64_t>(indefinite);
    return static_cast<std::int64_t>(m.value);
}

}  // namespace detail

// FISTP m16 (`fistps`; FIST m16 alike) under rounding `r`.
inline std::int16_t Fistp16(double v, Round r) { return static_cast<std::int16_t>(detail::Fistp(v, r, 16)); }

// FISTP m32 (`fistpl`; FIST m32 alike) under rounding `r`.
inline std::int32_t Fistp32(double v, Round r) { return static_cast<std::int32_t>(detail::Fistp(v, r, 32)); }

// FISTP m64 (`fistpll`) under rounding `r`.
inline std::int64_t Fistp64(double v, Round r) { return detail::Fistp(v, r, 64); }

// The CRT's _ftol 0x5B9550: FISTP m64 toward zero, whatever the caller's
// rounding; the whole edx:eax.
inline std::int64_t Ftol64(double v) { return Fistp64(v, Round::kZero); }

// _ftol's eax, the low dword - what every caller in the census reads. NaN and
// out of range give 0, the indefinite's low dword.
inline std::uint32_t Ftol(double v) { return static_cast<std::uint32_t>(static_cast<std::uint64_t>(Ftol64(v))); }

// FRNDINT under rounding `r`, its result stored to a double.
inline double Frndint(double v, Round r) {
    const std::uint64_t bits = detail::Bits(v);
    const unsigned biased = static_cast<unsigned>(bits >> 52) & 0x7FFu;
    if (biased == 0x7FFu) {
        if ((bits & detail::kFraction) != 0) return detail::FromBits(bits | detail::kQuiet);   // NaN, quiet
        return v;                                                                              // infinity
    }
    if (biased >= 1075u) return v;   // 2^52 or more in size: already integral
    const std::uint64_t sign = bits & detail::kSign;
    const std::uint64_t n = detail::RoundedMagnitude(bits, r).value;   // below 2^53 here
    if (n == 0) return detail::FromBits(sign);                          // a zero keeps the sign
    // n as a double, by its bits: n has bit_width(n) <= 53 significant bits.
    const unsigned top = static_cast<unsigned>(std::bit_width(n)) - 1;   // 0..52
    const std::uint64_t fraction = (n << (52 - top)) & detail::kFraction;
    return detail::FromBits(sign | (static_cast<std::uint64_t>(1023 + top) << 52) | fraction);
}

// The self-test (x87_convert.cpp): under the exe host's BOF3X_SELFTEST_ONLY,
// or BOF3X_SHADOW=x87_convert in the hosted build. Fixed answers on every
// target; on i686 also the x87 instructions themselves and Capcom's _ftol.
void SelfTestIfAsked();

// The test itself, Log lines and the mismatch count, no Fatal; `capcom` adds
// Capcom's _ftol at 0x5B9550, which only the hosted build holds.
unsigned RunSelfTest(bool capcom);

}  // namespace bof3::x87
