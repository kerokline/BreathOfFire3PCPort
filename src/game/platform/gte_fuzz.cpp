// BOF3X_SHADOW=gte_ratan2: Math_Ratan2 (gte.cpp) against a byte-copy of
// Capcom's 0x5A7A70, once at start-up, the copy keeping its tail jump to the
// CRT's _ftol 0x5B9550 (plain x87, safe before the CRT is up). The x87
// round's gate for the function's rewrite (docs/x87-yield-round.md, unit X0-r):
// the original computes fpatan at 64 bits, two fmul rounded by the control
// word's precision and _ftol's truncation, so a different integer comes only
// where the scaled angle 2048 * atan2(y, x) / 3.14 lies near a whole number.
// The inputs go there on purpose. Nothing below stores an answer of Capcom's:
// every input is made here, from the arithmetic of the angle alone, and every
// answer comes from the running copy.
//
// The inputs, every one under the game's control word 0x027F (the gate):
//  1. every pair of a set of special floats: signed zeros, infinities, NaNs
//     quiet and signalling, the denormal and normal extremes, small integers;
//  2. the axes and the diagonals over the float range, and one float off the
//     diagonal either way;
//  3. every integer pair in [-48, 48]^2;
//  4. the thresholds: for each n in 1..2049 the angle where the integer turns
//     from n - 1 to n (searched over doubles with the formula's two multiplies),
//     then float pairs whose slope is a continued-fraction approximation of
//     its tangent (the convergents and the last semiconvergents with both
//     terms below 2^24), and pairs from random 24-bit x with y the nearest
//     float to x * slope, each in four sign variants and at a random power-of-
//     two scale (denormal and huge included). A best approximation with 24-bit
//     terms lies about 2^-48 from the slope, a few ulps of the angle;
//  5. the closest pairs to a threshold of all float pairs: an exhaustive scratch
//     search (every 24-bit x mantissa against every threshold's slope, 2^23 x
//     4098 candidates, distances checked at 160 bits) found 21 classes, up to
//     a common power-of-two scale, within 0.01 ulp of the angle's double of
//     a turn of the integer; they are listed, as inputs, in kClosestPairs;
//  6. seeded random floats of the kinds the 70 callers pass: any bits, shorts,
//     dword differences, 16.16 differences, screen differences with fractions.
// The same inputs run again under 0x037F and 0x007F; those counts are logged and
// are not the gate (the game's thread runs at 0x027F, docs/crt-startup.md
// section 4). Since the x87 round's wave X1 ours is atan2_dd.h's double-double
// arithmetic, which does not read the word, and Capcom's code never writes it
// (docs/x87-control-word.md 2): those two runs no longer test anything the
// game does, and a count above 0 there says only how the x87 rounds under
// them. The gate also checks that atan2_dd.h's compile-time table of
// 1 / (2k + 1) is what the same division gives at run time.
#include <cmath>
#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/platform/atan2_dd.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace gte_ratan2 {
namespace {

using RatanFn = int(__cdecl*)(float, float);

std::uint32_t Bits(float f) {
    std::uint32_t v;
    std::memcpy(&v, &f, sizeof v);
    return v;
}
float Float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}
double Double(std::uint64_t bits) {
    double d;
    std::memcpy(&d, &bits, sizeof d);
    return d;
}
std::uint64_t Bits64(double d) {
    std::uint64_t v;
    std::memcpy(&v, &d, sizeof v);
    return v;
}
unsigned short ControlWord() {
    unsigned short cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    return cw;
}
void SetControlWord(unsigned short cw) { __asm__ volatile("fldcw %0" : : "m"(cw)); }

std::uint32_t g_rng = 0x6A09E667u;
std::uint32_t Next() {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

// The categories of the header, for the log.
enum Kind : unsigned { kSpecial, kAxes, kGrid, kThreshold, kClosest, kRandom, kKinds };
const char* const kKindNames[kKinds] = {"special", "axes", "grid", "threshold", "closest", "random"};

struct Run {
    RatanFn theirs;
    unsigned short cw;
    unsigned n[kKinds], bad[kKinds];
    unsigned shown;
};

void One(Run& r, Kind k, float y, float x) {
    const unsigned short saved = ControlWord();
    SetControlWord(r.cw);
    const int a = r.theirs(y, x);
    const unsigned short after_a = ControlWord();
    SetControlWord(r.cw);
    const int b = Math_Ratan2(y, x);
    const unsigned short after_b = ControlWord();
    SetControlWord(saved);
    ++r.n[k];
    if (a != b || after_a != after_b) {
        ++r.bad[k];
        if (++r.shown <= 8)
            bof3::Log("shadow      gte_ratan2 MISMATCH: Math_Ratan2(%08X, %08X) cw %04X (%s): %d / %d, cw after %04X / %04X",
                      Bits(y), Bits(x), r.cw, kKindNames[k], a, b, after_a, after_b);
    }
}

// A pair in its four sign variants.
void Signs(Run& r, Kind k, float y, float x) {
    One(r, k, y, x);
    One(r, k, -y, x);
    One(r, k, y, -x);
    One(r, k, -y, -x);
}

// A pair scaled by 2^e when both stay exact floats (no bit lost to the
// denormal range, no overflow).
void Scaled(Run& r, Kind k, float y, float x, int e) {
    const float ys = std::ldexp(y, e), xs = std::ldexp(x, e);
    if (std::isinf(ys) || std::isinf(xs) || std::ldexp(ys, -e) != y || std::ldexp(xs, -e) != x) return;
    Signs(r, k, ys, xs);
}

// 1. The special floats.
const std::uint32_t kSpecials[] = {
    0x00000000u, 0x80000000u, 0x7F800000u, 0xFF800000u, 0x7FC00000u, 0xFFC00000u, 0x7FA00000u, 0x7F800001u,
    0x00000001u, 0x80000001u, 0x007FFFFFu, 0x807FFFFFu, 0x00800000u, 0x80800000u, 0x7F7FFFFFu, 0xFF7FFFFFu,
    0x3F800000u, 0xBF800000u, 0x3F000000u, 0x40000000u, 0x43000000u, 0xC3000000u, 0x4B800000u, 0x4B800001u,
    0x4F000000u, 0xCF000000u, 0x47000000u, 0xC7000000u, 0x46FFFE00u, 0xC7000100u, 0x34000000u, 0x3F7FFFFFu,
};

// 2. The axes and diagonals: (v, 0), (0, v), (v, v), (v, -v) and v's neighbour.
void Axes(Run& r) {
    for (int e = -149; e <= 127; e += 3) {
        const float v = std::ldexp(1.0f + static_cast<float>(Next() % 0x800000) / 8388608.0f, e);
        if (std::isinf(v) || v == 0.0f) continue;
        Signs(r, kAxes, v, 0.0f);
        Signs(r, kAxes, 0.0f, v);
        Signs(r, kAxes, v, v);
        Signs(r, kAxes, std::nextafter(v, 0.0f), v);
        Signs(r, kAxes, v, std::nextafter(v, 0.0f));
    }
}

// The integer the formula gives for an angle a (radians, a double): what the
// two multiplies and the truncation do with it, in doubles. Only to find the
// thresholds the inputs aim at; the answers compared come from the copy.
int Formula(double a) {
    static const double kInversePi = Double(0x3FD461D59AE78A99ull);  // gte.cpp's, the image's
    return static_cast<int>((a * 2048.0) * kInversePi);
}
// The smallest double a >= 0 with Formula(a) >= n.
double Threshold(int n) {
    std::uint64_t lo = 0, hi = Bits64(4.0);
    while (hi - lo > 1) {
        const std::uint64_t mid = lo + (hi - lo) / 2;
        if (Formula(Double(mid)) >= n) hi = mid;
        else lo = mid;
    }
    return Double(hi);
}

// Approximations p/q of s in (0, 1] with p, q < 2^24: the convergents of its
// continued fraction (in doubles; the last terms may be a little off, which
// only makes the pairs a little less close) and the semiconvergents just
// below each.
template <class F>
void Approximations(double s, F emit) {
    constexpr std::uint64_t kLimit = 1u << 24;
    std::uint64_t p0 = 0, q0 = 1, p1 = 1, q1 = 0;
    double x = s;
    for (int i = 0; i < 40; ++i) {
        const double a = std::floor(x);
        if (!(a < 4294967296.0)) break;
        const std::uint64_t ai = static_cast<std::uint64_t>(a);
        const std::uint64_t p2 = ai * p1 + p0, q2 = ai * q1 + q0;
        // the semiconvergents (p0 + j p1) / (q0 + j q1) closest to this term, those below the limit
        for (std::uint64_t j = ai > 3 ? ai - 3 : 1; j < ai; ++j) {
            const std::uint64_t ps = p0 + j * p1, qs = q0 + j * q1;
            if (ps < kLimit && qs < kLimit && qs != 0) emit(static_cast<std::uint32_t>(ps), static_cast<std::uint32_t>(qs));
        }
        if (q2 >= kLimit || p2 >= kLimit) {
            if (q1 != 0) {  // the largest semiconvergent that still fits
                std::uint64_t j = (kLimit - 1 - q0) / q1;
                if (p1 != 0 && (kLimit - 1 - p0) / p1 < j) j = (kLimit - 1 - p0) / p1;
                if (j > 0 && j < ai) emit(static_cast<std::uint32_t>(p0 + j * p1), static_cast<std::uint32_t>(q0 + j * q1));
            }
            break;
        }
        if (q2 != 0) emit(static_cast<std::uint32_t>(p2), static_cast<std::uint32_t>(q2));
        p0 = p1, q0 = q1, p1 = p2, q1 = q2;
        const double f = x - a;
        if (!(f > 0.0)) break;
        x = 1.0 / f;
    }
}

// 4. The thresholds.
void Thresholds(Run& r) {
    const double half_pi = 1.5707963267948966;
    for (int n = 1; n <= 2049; ++n) {
        const double at = Threshold(n);
        // the slope |y / x| at the turn; for the second quadrant x is negative
        const bool second = at > half_pi;
        const double t = std::fabs(std::tan(second ? 3.141592653589793 - at : at));
        const bool steep = t > 1.0;
        const double s = steep ? 1.0 / t : t;
        auto pair = [&](std::uint32_t p, std::uint32_t q) {
            // p / q ~ s: y / x = s, or x / y = s when the slope is steep
            float y = static_cast<float>(steep ? q : p), x = static_cast<float>(steep ? p : q);
            if (second) x = -x;
            const int e = static_cast<int>(Next() % 241) - 140;
            One(r, kThreshold, y, x);
            One(r, kThreshold, -y, x);
            Scaled(r, kThreshold, y, x, e);
        };
        Approximations(s, pair);
        for (int i = 0; i < 6; ++i) {
            const std::uint32_t q = (1u << 23) | (Next() & 0x7FFFFF);
            const double pd = std::nearbyint(static_cast<double>(q) * s);
            if (!(pd >= 1.0 && pd < 16777216.0)) continue;
            const std::uint32_t p = static_cast<std::uint32_t>(pd);
            pair(p, q);
            if (p > 1) pair(p - 1, q);
            if (p < 16777215u) pair(p + 1, q);
        }
    }
}

// 5. The 21 closest classes (y, x float bits; each also at random scales).
const std::uint32_t kClosestPairs[][2] = {
    {0x4D8885BFu, 0xCB530674u}, {0x4403DE5Eu, 0xCB076238u}, {0x4445CD8Du, 0xCB4B1354u}, {0x444EC497u, 0xCB54478Bu},
    {0x46729487u, 0xCB14BDF5u}, {0x46A1B85Au, 0xCB46529Cu}, {0x440CD568u, 0xCB10966Fu}, {0x4457BBA1u, 0xCB5D7BC2u},
    {0x443CD683u, 0xCB41DF1Du}, {0x4475CEA8u, 0xCB7C5C02u}, {0x4415CC72u, 0xCB19CAA6u}, {0x4460B2ABu, 0xCB66AFF9u},
    {0x4433DF79u, 0xCB38AAE6u}, {0x446CD79Eu, 0xCB7327CBu}, {0x4469A9B5u, 0xCB6FE430u}, {0x4ECA154Bu, 0xCB0A09CEu},
    {0x4EC0AD2Au, 0x4B05143Au}, {0x441EC37Cu, 0xCB22FEDDu}, {0x4472A0BFu, 0xCB791867u}, {0x442AE86Fu, 0xCB2F76AFu},
    {0x4463E094u, 0xCB69F394u},
};

// 6. Random floats of the callers' kinds.
float RandomFloat() {
    const std::uint32_t r = Next(), s = Next();
    switch (r % 7) {
    case 0: return Float(s);                                                                          // any bits
    case 1: return static_cast<float>(static_cast<short>(s));                                         // a short
    case 2: return static_cast<float>(static_cast<std::int32_t>(s));                                  // a dword difference
    case 3: return static_cast<float>(static_cast<std::int32_t>(s) >> (r >> 8 & 15));                 // 16.16, scaled down
    case 4: return static_cast<float>(static_cast<std::int32_t>(s % 8193) - 4096) +
                   static_cast<float>(r >> 16) / 65536.0f;                                            // a screen difference
    case 5: return static_cast<float>(static_cast<std::int32_t>(s % 257) - 128);                     // small
    default: return Float(s & 0x807FFFFFu);                                                           // denormal
    }
}

void Inputs(Run& r) {
    for (std::uint32_t y : kSpecials)
        for (std::uint32_t x : kSpecials) One(r, kSpecial, Float(y), Float(x));
    Axes(r);
    for (int y = -48; y <= 48; ++y)
        for (int x = -48; x <= 48; ++x) One(r, kGrid, static_cast<float>(y), static_cast<float>(x));
    Thresholds(r);
    for (const auto& c : kClosestPairs) {
        Signs(r, kClosest, Float(c[0]), Float(c[1]));
        for (int i = 0; i < 8; ++i) Scaled(r, kClosest, Float(c[0]), Float(c[1]), static_cast<int>(Next() % 241) - 140);
    }
    for (unsigned i = 0; i < 100000; ++i) {
        const float y = RandomFloat(), x = RandomFloat();
        One(r, kRandom, y, x);
    }
}

}  // namespace

void SelfTest() {
    // atan2_dd.h's table, computed by the compiler, against the same Div at
    // run time (the operands through volatile, so nothing is folded).
    unsigned table_bad = 0;
    for (int k = 0; k < 26; ++k) {
        volatile double one = 1.0, odd = 2.0 * k + 1.0;
        const bof3::x87::dd::DD v = bof3::x87::dd::Div({one, 0.0}, {odd, 0.0});
        const bof3::x87::dd::DD t = bof3::x87::dd::kInverseOdd.v[k];
        if (Bits64(v.hi) != Bits64(t.hi) || Bits64(v.lo) != Bits64(t.lo)) ++table_bad;
    }
    bof3::Log("shadow      gte_ratan2 self-test: atan2_dd.h's 26 compile-time 1 / (2k + 1) against run time, %u MISMATCHES",
              table_bad);
    if (table_bad) bof3::Fatal("atan2_dd.h's compile-time table differs from run time in %u of 26 entries", table_bad);
    // Math_Ratan2: two fld, fpatan, two fmul, a tail jmp to _ftol at +0x16; 0x1B bytes.
    const bof3::CloneCall calls[] = {{0x16, nullptr, 0x5B9550}};
    void* const clone = bof3::CloneOriginal("Math_Ratan2", 0x5A7A70, 0x1B, calls, 1);
    const unsigned short words[] = {0x027F, 0x037F, 0x007F};
    unsigned gate_bad = 0, gate_n = 0;
    for (unsigned short cw : words) {
        Run r{};
        r.theirs = reinterpret_cast<RatanFn>(clone);
        r.cw = cw;
        g_rng = 0x6A09E667u;  // the same inputs under each word
        Inputs(r);
        unsigned n = 0, bad = 0;
        for (unsigned k = 0; k < kKinds; ++k) n += r.n[k], bad += r.bad[k];
        bof3::Log("shadow      gte_ratan2 self-test, cw %04X%s: %u inputs (special %u, axes %u, grid %u, threshold %u, "
                  "closest %u, random %u), %u MISMATCHES (%u %u %u %u %u %u)",
                  cw, cw == 0x027F ? " (the gate)" : " (logged, not the gate: a word the game never sets)", n, r.n[kSpecial], r.n[kAxes], r.n[kGrid],
                  r.n[kThreshold], r.n[kClosest], r.n[kRandom], bad, r.bad[kSpecial], r.bad[kAxes], r.bad[kGrid],
                  r.bad[kThreshold], r.bad[kClosest], r.bad[kRandom]);
        if (cw == 0x027F) gate_bad = bad, gate_n = n;
    }
    if (gate_bad) bof3::Fatal("Math_Ratan2 differs from the original in %u of %u self-test inputs under 0x027F", gate_bad, gate_n);
}

}  // namespace gte_ratan2
