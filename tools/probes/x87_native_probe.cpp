// The x87 round's arithmetic headers run native, hashed (docs/x87-yield-round.md
// 8.3, the Pi's lane 3; docs/arm64-linux-round.md section 2, proof 2).
//
// src/game/platform/x87_ops.h, x87_convert.h and atan2_dd.h are the C++ that
// stands in for Capcom's x87 arithmetic under the control word 0x027F. On i686
// each function that uses them is fuzzed against Capcom's code in the hosted
// shadow suite. No such comparison can run on a target that cannot run
// Capcom's code, so this probe gives the next thing: the same fixed inputs
// through every entry of the three headers, the results hashed, one line a
// group. Two machines that print the same lines computed the same bits for
// every input here. The x86-64 lines, from a build the routes hold to the
// 64-bit references, are the reference; an ARM64 run that prints the same
// lines agrees with it.
//
// It needs no game data and nothing of the game but the three headers.
//
// Build, on each machine, with the game's own flags (CMakeLists.txt:326; a
// fused multiply-add or an unsigned char would be a difference of the build,
// not of the headers):
//
//   clang++ -std=c++20 -O2 -ffp-contract=off -fsigned-char -I src \
//       tools/probes/x87_native_probe.cpp -o x87_native_probe
//
// (g++ the same; -O0 must print the same lines as -O2.) Run with no argument
// for 2,000,000 random inputs a group, or with a count:
//
//   ./x87_native_probe [random_inputs]
//
// What the lines do not show: that the headers equal the x87 (the shadow
// suite's part, on i686), and anything of the game's functions that call
// them. Math_Ratan2's last step is copied here from src/game/platform/gte.cpp
// (kScale, kInversePiBits, the two multiplies and Ftol): if that function
// changes, this copy is stale.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "game/platform/atan2_dd.h"
#include "game/platform/x87_convert.h"
#include "game/platform/x87_ops.h"

namespace {

using namespace bof3::x87;

// FNV-1a over 64-bit words, a byte at a time, low byte first. The bytes come
// from the value by shifts, not from memory, so the host's byte order does not
// enter.
struct Hash {
    std::uint64_t h = 0xCBF29CE484222325ull;
    std::uint64_t n = 0;
    void Add(std::uint64_t w) {
        for (int i = 0; i < 8; ++i) {
            h ^= (w >> (8 * i)) & 0xFFu;
            h *= 0x100000001B3ull;
        }
        ++n;
    }
};

std::uint64_t g_all = 0xCBF29CE484222325ull;
int g_groups = 0;

void Report(const char* name, const Hash& x) {
    std::printf("%-22s %12llu results  %016llX\n", name, static_cast<unsigned long long>(x.n),
                static_cast<unsigned long long>(x.h));
    for (int i = 0; i < 8; ++i) {
        g_all ^= (x.h >> (8 * i)) & 0xFFu;
        g_all *= 0x100000001B3ull;
    }
    ++g_groups;
}

// xorshift64*: every machine draws the same stream.
struct Rng {
    std::uint64_t s;
    std::uint64_t Next() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 0x2545F4914F6CDD1Dull;
    }
};

std::uint64_t D(double v) { return std::bit_cast<std::uint64_t>(v); }
std::uint64_t F(float v) { return std::bit_cast<std::uint32_t>(v); }
float Bf(std::uint32_t b) { return std::bit_cast<float>(b); }
double Bd(std::uint64_t b) { return std::bit_cast<double>(b); }

// The float edges, as bit patterns: zeros, denormals, the conversions' bounds
// (2^23, 2^24, 2^31, 2^32, 2^63, 2^64 and their neighbours), near-whole and
// half values, the largest, the infinities, and NaNs of both kinds and signs
// with low, high and full payloads.
const std::uint32_t kFloatEdges[] = {
    0x00000000u, 0x80000000u, 0x00000001u, 0x80000001u, 0x007FFFFFu, 0x807FFFFFu, 0x00800000u, 0x80800000u,
    0x3F800000u, 0xBF800000u, 0x3F000000u, 0xBF000000u, 0x3FC00000u, 0xBFC00000u, 0x40200000u, 0xC0200000u,
    0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800001u, 0xBF7FFFFFu, 0xBF800001u, 0x40490FDBu, 0xC0490FDBu,
    0x4AFFFFFFu, 0x4B000000u, 0x4B000001u, 0xCB000000u, 0x4B7FFFFFu, 0x4B800000u, 0x4B800001u, 0xCB800000u,
    0x4EFFFFFFu, 0x4F000000u, 0x4F000001u, 0xCEFFFFFFu, 0xCF000000u, 0xCF000001u, 0x4F7FFFFFu, 0x4F800000u,
    0x4F800001u, 0xCF800000u, 0x5EFFFFFFu, 0x5F000000u, 0x5F000001u, 0xDEFFFFFFu, 0xDF000000u, 0xDF000001u,
    0x5F7FFFFFu, 0x5F800000u, 0x5F800001u, 0xDF800000u, 0x7F7FFFFFu, 0xFF7FFFFFu, 0x7F800000u, 0xFF800000u,
    0x7FC00000u, 0xFFC00000u, 0x7FC00001u, 0xFFC00001u, 0x7FE00000u, 0xFFE00000u, 0x7FFFFFFFu, 0xFFFFFFFFu,
    0x7F800001u, 0xFF800001u, 0x7FA00000u, 0xFFA00000u, 0x7FBFFFFFu, 0xFFBFFFFFu, 0x7F900000u, 0xFF900000u,
    0x42C80000u, 0xC2C80000u, 0x447A0000u, 0x461C4000u, 0x3DCCCCCDu, 0xBDCCCCCDu, 0x3A83126Fu, 0x358637BDu,
};
constexpr int kFloatEdgeCount = static_cast<int>(sizeof kFloatEdges / sizeof kFloatEdges[0]);

// The double edges: the same bounds as doubles, with the values a float cannot
// hold between them (2^31 - 0.5, 2^63 - 1024, a half below and above a whole),
// and NaNs of both kinds.
const std::uint64_t kDoubleEdges[] = {
    0x0000000000000000ull, 0x8000000000000000ull, 0x0000000000000001ull, 0x8000000000000001ull,
    0x000FFFFFFFFFFFFFull, 0x0010000000000000ull, 0x3FF0000000000000ull, 0xBFF0000000000000ull,
    0x3FE0000000000000ull, 0xBFE0000000000000ull, 0x3FDFFFFFFFFFFFFFull, 0x3FE0000000000001ull,
    0x3FEFFFFFFFFFFFFFull, 0x3FF0000000000001ull, 0x3FF8000000000000ull, 0xBFF8000000000000ull,
    0x4004000000000000ull, 0xC004000000000000ull, 0x400C000000000000ull, 0xC00C000000000000ull,
    0x40DFFFC000000000ull, 0x40DFFFE000000000ull, 0x40E0000000000000ull, 0xC0E0000000000000ull,
    0xC0E0001000000000ull, 0x40EFFFE000000000ull, 0x40EFFFF000000000ull, 0x40F0000000000000ull,
    0x41DFFFFFFFC00000ull, 0x41DFFFFFFFE00000ull, 0x41E0000000000000ull, 0xC1E0000000000000ull,
    0xC1E0000000100000ull, 0xC1E0000000200000ull, 0x41EFFFFFFFE00000ull, 0x41EFFFFFFFF00000ull,
    0x41F0000000000000ull, 0xC1F0000000000000ull, 0x432FFFFFFFFFFFFFull, 0x4330000000000000ull,
    0x4330000000000001ull, 0x433FFFFFFFFFFFFFull, 0x4340000000000000ull, 0xC340000000000000ull,
    0x43DFFFFFFFFFFFFFull, 0x43E0000000000000ull, 0x43E0000000000001ull, 0xC3DFFFFFFFFFFFFFull,
    0xC3E0000000000000ull, 0xC3E0000000000001ull, 0x43EFFFFFFFFFFFFFull, 0x43F0000000000000ull,
    0xC3F0000000000000ull, 0x7FEFFFFFFFFFFFFFull, 0xFFEFFFFFFFFFFFFFull, 0x7FF0000000000000ull,
    0xFFF0000000000000ull, 0x7FF8000000000000ull, 0xFFF8000000000000ull, 0x7FF8000000000001ull,
    0xFFF8000020000000ull, 0x7FFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0x7FF0000000000001ull,
    0xFFF0000000000001ull, 0x7FF4000000000000ull, 0xFFF4000000000000ull, 0x7FF7FFFFFFFFFFFFull,
};
constexpr int kDoubleEdgeCount = static_cast<int>(sizeof kDoubleEdges / sizeof kDoubleEdges[0]);

const std::int32_t kIntEdges[] = {0,      1,       -1,       2,          -2,         3,          7,          255,
                                  256,    4096,    -4096,    32767,      -32768,     65535,      65536,      16777215,
                                  16777216, 16777217, -16777217, 2147483647, -2147483647 - 1, 1000000007, -1000000007};
constexpr int kIntEdgeCount = static_cast<int>(sizeof kIntEdges / sizeof kIntEdges[0]);

// A random float of one of four shapes: any bit pattern (NaNs and infinities
// among them), an ordinary size (the exponent near 1), a near-whole value
// around a power of two, and a small integer as a float.
float RandomFloat(Rng& r) {
    const std::uint64_t x = r.Next();
    switch (x >> 62) {
    case 0: return Bf(static_cast<std::uint32_t>(x));
    case 1: return Bf((static_cast<std::uint32_t>(x) & 0x807FFFFFu) | ((110u + static_cast<std::uint32_t>((x >> 32) % 40u)) << 23));
    case 2: {
        const std::uint32_t e = 127u + static_cast<std::uint32_t>((x >> 32) % 66u);
        const std::uint32_t low = static_cast<std::uint32_t>(x) & 7u;
        const std::uint32_t frac = ((x >> 40) & 1u) ? 0x7FFFF8u | low : low;
        return Bf((static_cast<std::uint32_t>(x >> 8) & 0x80000000u) | (e << 23) | frac);
    }
    default: return static_cast<float>(static_cast<std::int32_t>(x) >> static_cast<int>((x >> 40) % 24u));
    }
}

double RandomDouble(Rng& r) {
    const std::uint64_t x = r.Next();
    switch (x >> 62) {
    case 0: return Bd(r.Next());
    case 1: return Bd((r.Next() & 0x800FFFFFFFFFFFFFull) | ((1000ull + (x % 90ull)) << 52));
    case 2: {
        const std::uint64_t e = 1023ull + (x % 66ull);
        const std::uint64_t low = (x >> 8) & 7ull;
        const std::uint64_t frac = ((x >> 12) & 1ull) ? 0xFFFFFFFFFFFF8ull | low : low;
        return Bd(((x >> 13) & 1ull) << 63 | (e << 52) | frac);
    }
    default: return static_cast<double>(static_cast<std::int64_t>(r.Next()) >> static_cast<int>(x % 56ull)) * 0.5;
    }
}

// One register and one float operand: every memory-operand arithmetic of the
// header, its store to a float, its _ftol, and the compares.
void BinaryOps(Hash h[], St a, float m) {
    const St r[6] = {Fadd(a, m), Fsub(a, m), Fsubr(a, m), Fmul(a, m), Fdiv(a, m), Fdivr(a, m)};
    for (int i = 0; i < 6; ++i) {
        h[i].Add(D(r[i].v));
        h[6].Add(F(Fstp(r[i])));
        h[7].Add(Ftol(r[i]));
    }
    const St b = Fld(m);
    const St rr[3] = {Fadd(a, b), Fsub(a, b), Fmul(a, b)};
    for (const St& x : rr) h[8].Add(D(x.v));
    h[9].Add(FcomStatus(a, m));
    h[9].Add(FcomStatus(a, b.v));
    h[9].Add((FcomC0(a, b.v) ? 1u : 0u) | (FcomC0C3(a, b.v) ? 2u : 0u));
    float cell = m;
    h[9].Add(FcomStatus(a, static_cast<const void*>(&cell)));
    h[9].Add((FcomC0(a, static_cast<const void*>(&cell)) ? 1u : 0u) | (FcomC0C3(a, static_cast<const void*>(&cell)) ? 2u : 0u));
}
const char* const kBinaryNames[10] = {"fadd m32",   "fsub m32",   "fsubr m32",  "fmul m32",          "fdiv m32",
                                      "fdivr m32",  "fstp of each", "ftol of each", "fadd/fsub/fmul st", "fcom"};

void IntegerOps(Hash h[], St a, std::int32_t n) {
    const St r[3] = {Fiadd(a, n), Fimul(a, n), Fidiv(a, n)};
    for (int i = 0; i < 3; ++i) {
        h[i].Add(D(r[i].v));
        h[3].Add(F(Fstp(r[i])));
        h[3].Add(Ftol(r[i]));
    }
}
const char* const kIntegerNames[4] = {"fiadd m32", "fimul m32", "fidiv m32", "fstp, ftol of each"};

void UnaryOps(Hash& h, float m) {
    const St a = Fld(m);
    h.Add(D(a.v));
    h.Add(F(Fstp(a)));
    h.Add(D(Fchs(a).v));
    h.Add(Ftol(a));
    float cell = m;
    const St b = Fld(static_cast<const void*>(&cell));
    h.Add(D(b.v));
    float out = 0;
    Fstp(static_cast<void*>(&out), Fadd(b, static_cast<const void*>(&cell)));
    h.Add(F(out));
    h.Add(Dword(&cell));
    h.Add(D(Widen(std::bit_cast<std::uint32_t>(m))));
}

void ConvertOps(Hash h[], double v) {
    const Round rounds[4] = {Round::kNearest, Round::kDown, Round::kUp, Round::kZero};
    for (Round r : rounds) {
        h[0].Add(static_cast<std::uint16_t>(Fistp16(v, r)));
        h[1].Add(static_cast<std::uint32_t>(Fistp32(v, r)));
        h[2].Add(static_cast<std::uint64_t>(Fistp64(v, r)));
        h[3].Add(D(Frndint(v, r)));
    }
    h[4].Add(static_cast<std::uint64_t>(Ftol64(v)));
    h[4].Add(Ftol(v));
}
const char* const kConvertNames[5] = {"fistp m16, 4 modes", "fistp m32, 4 modes", "fistp m64, 4 modes", "frndint, 4 modes",
                                      "_ftol"};

// src/game/platform/gte.cpp:41-46 and Math_Ratan2's body, copied.
constexpr double kScale = 2048.0;
constexpr std::uint64_t kInversePiBits = 0x3FD461D59AE78A99ull;

void RatanOps(Hash h[], float y, float x) {
    const dd::DD t = dd::Atan2(y, x);
    h[0].Add(D(t.hi));
    h[0].Add(D(t.lo));
    h[1].Add(Ftol((t.hi * kScale) * Bd(kInversePiBits)));
}
const char* const kRatanNames[2] = {"dd::Atan2 hi, lo", "Math_Ratan2's integer"};

}  // namespace

int main(int argc, char** argv) {
    const long long random_inputs = argc > 1 ? std::atoll(argv[1]) : 2000000;
    if (random_inputs < 0) {
        std::fprintf(stderr, "usage: x87_native_probe [random_inputs]\n");
        return 2;
    }
    std::printf("x87_native_probe: %lld random inputs a group; edges: %d floats, %d doubles, %d integers\n", random_inputs,
                kFloatEdgeCount, kDoubleEdgeCount, kIntEdgeCount);
#if defined(__FAST_MATH__)
    std::printf("REFUSED: built with -ffast-math\n");
    return 2;
#endif
    // 0.1 * 10 + (-1) is 0 with two roundings and 2^-54 fused: a build that
    // contracts is not the game's build, and its lines are not comparable.
    {
        volatile double a = 0.1, b = 10.0, c = -1.0;
        const double fused_or_not = a * b + c;
        if (fused_or_not != 0.0) {
            std::printf("REFUSED: this build fuses a multiply and an add (-ffp-contract=off is missing)\n");
            return 2;
        }
    }

    {   // unary: every float edge, then random floats
        Hash h;
        for (std::uint32_t b : kFloatEdges) UnaryOps(h, Bf(b));
        Rng r{0x9E3779B97F4A7C15ull};
        for (long long i = 0; i < random_inputs; ++i) UnaryOps(h, RandomFloat(r));
        Report("fld, fstp, fchs", h);
    }
    {   // a register and a float: edges x edges, the register also from each double edge
        Hash h[10];
        for (std::uint32_t a : kFloatEdges)
            for (std::uint32_t m : kFloatEdges) BinaryOps(h, Fld(Bf(a)), Bf(m));
        for (std::uint64_t a : kDoubleEdges)
            for (std::uint32_t m : kFloatEdges) BinaryOps(h, St{Bd(a)}, Bf(m));
        Rng r{0xD1B54A32D192ED03ull};
        for (long long i = 0; i < random_inputs; ++i) {
            const St a = (i & 3) == 0 ? St{RandomDouble(r)} : Fld(RandomFloat(r));
            BinaryOps(h, a, RandomFloat(r));
        }
        for (int i = 0; i < 10; ++i) Report(kBinaryNames[i], h[i]);
    }
    {   // a register and an integer
        Hash h[4];
        for (std::uint32_t a : kFloatEdges)
            for (std::int32_t n : kIntEdges) IntegerOps(h, Fld(Bf(a)), n);
        for (std::int32_t a : kIntEdges)
            for (std::int32_t n : kIntEdges) {
                IntegerOps(h, Fild(a), n);
                IntegerOps(h, FildQ(static_cast<std::uint32_t>(a)), n);
            }
        Rng r{0x8CB92BA72F3D8DD7ull};
        for (long long i = 0; i < random_inputs; ++i) {
            const St a = Fld(RandomFloat(r));
            const std::uint64_t bits = r.Next();   // two statements: the order of two draws in one expression is the compiler's
            const unsigned shift = static_cast<unsigned>(r.Next() % 33u);
            IntegerOps(h, a, static_cast<std::int32_t>(static_cast<std::uint32_t>(bits) >> (shift & 31u)));
        }
        for (int i = 0; i < 4; ++i) Report(kIntegerNames[i], h[i]);
    }
    {   // the conversions: every double edge, every float edge widened, then random doubles
        Hash h[5];
        for (std::uint64_t b : kDoubleEdges) ConvertOps(h, Bd(b));
        for (std::uint32_t b : kFloatEdges) ConvertOps(h, Widen(b));
        Rng r{0xA0761D6478BD642Full};
        for (long long i = 0; i < random_inputs; ++i) ConvertOps(h, RandomDouble(r));
        for (int i = 0; i < 5; ++i) Report(kConvertNames[i], h[i]);
    }
    {   // the arctangent: edges x edges, a grid of small integers, then random pairs
        Hash h[2];
        for (std::uint32_t y : kFloatEdges)
            for (std::uint32_t x : kFloatEdges) RatanOps(h, Bf(y), Bf(x));
        for (int y = -96; y <= 96; ++y)
            for (int x = -96; x <= 96; ++x) RatanOps(h, static_cast<float>(y), static_cast<float>(x));
        Rng r{0xE7037ED1A0B428DBull};
        for (long long i = 0; i < random_inputs; ++i) {
            const float y = RandomFloat(r);
            RatanOps(h, y, RandomFloat(r));
        }
        for (int i = 0; i < 2; ++i) Report(kRatanNames[i], h[i]);
    }
    std::printf("all %d groups                              %016llX\n", g_groups, static_cast<unsigned long long>(g_all));
    return 0;
}
