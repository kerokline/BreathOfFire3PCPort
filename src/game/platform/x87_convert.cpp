// The self-test of x87_convert.h (the x87 round, unit X0-c).
//
// Every target: the helpers against fixed answers for the edges - answers
// that follow from the x87's rules (Intel SDM vol. 1 4.8.4 and 8.3.4, vol. 2
// FIST/FISTP and FRNDINT), written here by hand, not computed by any code of
// Capcom's. On i686 also (x87_convert_fuzz.cpp): the same edges, their
// neighbours and a seeded random sweep against the x87 instructions
// themselves, and in the hosted build against Capcom's _ftol at 0x5B9550.
//
// Run under the exe host's BOF3X_SELFTEST_ONLY (both widths), or
// BOF3X_SHADOW=x87_convert in the hosted build. A mismatch is a Fatal.
#include "game/platform/x87_convert.h"

#include <bit>
#include <cinttypes>
#include <cstdint>

#include "hook/detour.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/env.h"

namespace bof3::x87 {

#if defined(__i386__)
// x87_convert_fuzz.cpp: the helpers against the x87 over `edges` (each with
// its bit neighbours, under precision control 24, 53 and 64 bits) and
// `rounds` seeded random inputs; Capcom's _ftol beside them when `capcom`.
// Returns the mismatches (logged, the first 20); `compared` counts the
// comparisons, `digest` folds every helper answer of the sweep.
unsigned SweepAgainstX87(const std::uint64_t* edges, unsigned count, bool capcom, std::uint64_t seed, unsigned rounds,
                         std::uint64_t* compared, std::uint64_t* digest);
#endif

namespace {

constexpr std::int64_t kOut = INT64_MIN;   // marks a row whose answer is the indefinite at every width

struct Row {
    const char* what;
    std::uint64_t bits;      // the input, by its bits
    std::int64_t n[4];       // the rounded integer by Round (nearest, down, up, zero), or kOut
};

constexpr std::uint64_t B(double v) { return std::bit_cast<std::uint64_t>(v); }

// The edges. n[] is the input rounded to an integer under each mode (to
// nearest a half goes to the even integer), or kOut where the x87 has no
// 64-bit integer to give: NaN, an infinity, or a size past 2^63 (but -2^63).
constexpr Row kRows[] = {
    {"+0", B(0.0), {0, 0, 0, 0}},
    {"-0", B(-0.0), {0, 0, 0, 0}},
    {"smallest denormal", B(0x1p-1074), {0, 0, 1, 0}},
    {"-smallest denormal", B(-0x1p-1074), {0, -1, 0, 0}},
    {"largest denormal", B(0x0.fffffffffffffp-1022), {0, 0, 1, 0}},
    {"-largest denormal", B(-0x0.fffffffffffffp-1022), {0, -1, 0, 0}},
    {"smallest normal", B(0x1p-1022), {0, 0, 1, 0}},
    {"0.5", B(0.5), {0, 0, 1, 0}},
    {"-0.5", B(-0.5), {0, -1, 0, 0}},
    {"1.5", B(1.5), {2, 1, 2, 1}},
    {"-1.5", B(-1.5), {-2, -2, -1, -1}},
    {"2.5", B(2.5), {2, 2, 3, 2}},
    {"-2.5", B(-2.5), {-2, -3, -2, -2}},
    {"below 0.5", B(0x1.fffffffffffffp-2), {0, 0, 1, 0}},
    {"above 0.5", B(0x1.0000000000001p-1), {1, 0, 1, 0}},
    {"below 1", B(0x1.fffffffffffffp-1), {1, 0, 1, 0}},
    {"above 1", B(0x1.0000000000001p+0), {1, 1, 2, 1}},
    {"above -1", B(-0x1.fffffffffffffp-1), {-1, -1, 0, 0}},
    {"below -1", B(-0x1.0000000000001p+0), {-1, -2, -1, -1}},
    {"-0.7", B(-0.7), {-1, -1, 0, 0}},
    {"12345.678", B(12345.678), {12346, 12345, 12346, 12345}},
    {"-12345.678", B(-12345.678), {-12346, -12346, -12345, -12345}},
    {"2^15 - 1.5", B(32766.5), {32766, 32766, 32767, 32766}},
    {"2^15 - 1", B(32767.0), {32767, 32767, 32767, 32767}},
    {"2^15 - 0.5", B(32767.5), {32768, 32767, 32768, 32767}},
    {"2^15", B(32768.0), {32768, 32768, 32768, 32768}},
    {"-2^15", B(-32768.0), {-32768, -32768, -32768, -32768}},
    {"-2^15 - 0.5", B(-32768.5), {-32768, -32769, -32768, -32768}},
    {"-2^15 - 1", B(-32769.0), {-32769, -32769, -32769, -32769}},
    {"2^16 - 0.5", B(65535.5), {65536, 65535, 65536, 65535}},
    {"2^31 - 1.5", B(2147483646.5), {2147483646, 2147483646, 2147483647, 2147483646}},
    {"2^31 - 1", B(2147483647.0), {2147483647, 2147483647, 2147483647, 2147483647}},
    {"2^31 - 0.5", B(2147483647.5), {2147483648, 2147483647, 2147483648, 2147483647}},
    {"2^31", B(2147483648.0), {2147483648, 2147483648, 2147483648, 2147483648}},
    {"-2^31", B(-2147483648.0), {-2147483648LL, -2147483648LL, -2147483648LL, -2147483648LL}},
    {"-2^31 - 0.5", B(-2147483648.5), {-2147483648LL, -2147483649LL, -2147483648LL, -2147483648LL}},
    {"-2^31 - 1", B(-2147483649.0), {-2147483649LL, -2147483649LL, -2147483649LL, -2147483649LL}},
    {"3e9", B(3e9), {3000000000LL, 3000000000LL, 3000000000LL, 3000000000LL}},
    {"-3e9", B(-3e9), {-3000000000LL, -3000000000LL, -3000000000LL, -3000000000LL}},
    {"2^32 - 0.5", B(4294967295.5), {4294967296LL, 4294967295LL, 4294967296LL, 4294967295LL}},
    {"2^52 - 0.5", B(0x1.fffffffffffffp51), {4503599627370496LL, 4503599627370495LL, 4503599627370496LL,
                                              4503599627370495LL}},
    {"2^52", B(0x1p52), {4503599627370496LL, 4503599627370496LL, 4503599627370496LL, 4503599627370496LL}},
    {"2^53 + 2", B(0x1.0000000000001p53), {9007199254740994LL, 9007199254740994LL, 9007199254740994LL,
                                           9007199254740994LL}},
    {"2^63 - 1024", B(0x1.fffffffffffffp62), {9223372036854774784LL, 9223372036854774784LL,
                                              9223372036854774784LL, 9223372036854774784LL}},
    {"-(2^63 - 1024)", B(-0x1.fffffffffffffp62), {-9223372036854774784LL, -9223372036854774784LL,
                                                 -9223372036854774784LL, -9223372036854774784LL}},
    {"2^63", B(0x1p63), {kOut, kOut, kOut, kOut}},
    {"-2^63", B(-0x1p63), {INT64_MIN, INT64_MIN, INT64_MIN, INT64_MIN}},   // fits: the one value equal to kOut's
    {"-(2^63 + 2048)", B(-0x1.0000000000001p63), {kOut, kOut, kOut, kOut}},
    {"2^64", B(0x1p64), {kOut, kOut, kOut, kOut}},
    {"-2^64", B(-0x1p64), {kOut, kOut, kOut, kOut}},
    {"largest double", B(0x1.fffffffffffffp1023), {kOut, kOut, kOut, kOut}},
    {"-largest double", B(-0x1.fffffffffffffp1023), {kOut, kOut, kOut, kOut}},
    {"+infinity", 0x7FF0000000000000ull, {kOut, kOut, kOut, kOut}},
    {"-infinity", 0xFFF0000000000000ull, {kOut, kOut, kOut, kOut}},
    {"quiet NaN", 0x7FF8000000000000ull, {kOut, kOut, kOut, kOut}},
    {"-quiet NaN", 0xFFF8000000000000ull, {kOut, kOut, kOut, kOut}},
    {"quiet NaN, payload", 0x7FF8000000001234ull, {kOut, kOut, kOut, kOut}},
    {"signalling NaN", 0x7FF0000000000001ull, {kOut, kOut, kOut, kOut}},
    {"-signalling NaN, payload", 0xFFF4000000005678ull, {kOut, kOut, kOut, kOut}},
};
constexpr unsigned kRowCount = sizeof kRows / sizeof kRows[0];

constexpr Round kRounds[4] = {Round::kNearest, Round::kDown, Round::kUp, Round::kZero};
constexpr const char* kRoundNames[4] = {"nearest", "down", "up", "zero"};

unsigned g_bad = 0;

void Bad(const char* helper, const char* what, unsigned mode, std::uint64_t got, std::uint64_t want) {
    if (g_bad++ < 20)
        Log("x87_convert MISMATCH: %s of %s (%s): 0x%016" PRIX64 ", want 0x%016" PRIX64, helper, what,
            mode < 4 ? kRoundNames[mode] : "-", got, want);
}

// FISTP's rule for the width: the rounded integer if it fits, else the
// indefinite, the width's most negative value.
std::int64_t Want(std::int64_t n, bool out, unsigned width) {
    // -(1 << 63) would negate INT64_MIN: signed overflow, which g++ -O2 used to
    // fold the width-64 comparisons wrongly (65 false mismatches on aarch64).
    const std::int64_t lo = width == 64 ? INT64_MIN : -(std::int64_t{1} << (width - 1));
    const std::int64_t hi = width == 64 ? INT64_MAX : (std::int64_t{1} << (width - 1)) - 1;
    return out || n < lo || n > hi ? lo : n;
}

// FRNDINT's rule: a NaN quiet, an infinity and a size of 2^52 or more
// unchanged, else the rounded integer with the input's sign on a zero.
std::uint64_t WantRound(std::uint64_t bits, std::int64_t n) {
    const unsigned biased = static_cast<unsigned>(bits >> 52) & 0x7FFu;
    if (biased == 0x7FFu) return (bits & 0x000FFFFFFFFFFFFFull) ? bits | 0x0008000000000000ull : bits;
    if (biased >= 1075u) return bits;
    if (n == 0) return bits & 0x8000000000000000ull;
    return std::bit_cast<std::uint64_t>(static_cast<double>(n));   // |n| <= 2^52: exact
}

void FixedAnswers() {
    for (const Row& row : kRows) {
        const double v = std::bit_cast<double>(row.bits);
        const bool out_row = row.n[0] == kOut && row.bits != B(-0x1p63);
        for (unsigned m = 0; m < 4; ++m) {
            const Round r = kRounds[m];
            const std::int64_t n = row.n[m];
            const std::int64_t w16 = Want(n, out_row, 16), w32 = Want(n, out_row, 32), w64 = Want(n, out_row, 64);
            if (Fistp16(v, r) != w16)
                Bad("Fistp16", row.what, m, static_cast<std::uint16_t>(Fistp16(v, r)), static_cast<std::uint16_t>(w16));
            if (Fistp32(v, r) != w32)
                Bad("Fistp32", row.what, m, static_cast<std::uint32_t>(Fistp32(v, r)), static_cast<std::uint32_t>(w32));
            if (Fistp64(v, r) != w64)
                Bad("Fistp64", row.what, m, static_cast<std::uint64_t>(Fistp64(v, r)), static_cast<std::uint64_t>(w64));
            const std::uint64_t got = std::bit_cast<std::uint64_t>(Frndint(v, r));
            const std::uint64_t want = WantRound(row.bits, out_row ? 0 : n);
            if (got != want) Bad("Frndint", row.what, m, got, want);
        }
        const std::int64_t wz = Want(row.n[3], out_row, 64);
        if (Ftol64(v) != wz) Bad("Ftol64", row.what, 4, static_cast<std::uint64_t>(Ftol64(v)), static_cast<std::uint64_t>(wz));
        if (Ftol(v) != static_cast<std::uint32_t>(static_cast<std::uint64_t>(wz)))
            Bad("Ftol", row.what, 4, Ftol(v), static_cast<std::uint32_t>(static_cast<std::uint64_t>(wz)));
    }
    // A few answers spelled out whole, beside the rule above.
    struct Spot { const char* what; std::uint64_t got, want; };
    const Spot spots[] = {
        {"Ftol(3e9)", Ftol(3e9), 0xB2D05E00u},   // x87-arm64-probes.md 3 item 3
        {"Fistp32(3e9, zero)", static_cast<std::uint32_t>(Fistp32(3e9, Round::kZero)), 0x80000000u},
        {"Ftol(-1.5)", Ftol(-1.5), 0xFFFFFFFFu},
        {"Ftol64(-1.5)", static_cast<std::uint64_t>(Ftol64(-1.5)), 0xFFFFFFFFFFFFFFFFull},
        {"Ftol(quiet NaN)", Ftol(std::bit_cast<double>(0x7FF8000000000000ull)), 0},
        {"Ftol64(quiet NaN)", static_cast<std::uint64_t>(Ftol64(std::bit_cast<double>(0x7FF8000000000000ull))),
         0x8000000000000000ull},
        {"Ftol(2^63)", Ftol(0x1p63), 0},
        {"Ftol(2^32 + 5.9)", Ftol(4294967301.9), 5},
        {"Fistp16(32767.5, nearest)", static_cast<std::uint16_t>(Fistp16(32767.5, Round::kNearest)), 0x8000u},
        {"Fistp16(-32768.5, nearest)", static_cast<std::uint16_t>(Fistp16(-32768.5, Round::kNearest)), 0x8000u},
        {"Fistp16(-32768.5, down)", static_cast<std::uint16_t>(Fistp16(-32768.5, Round::kDown)), 0x8000u},
        {"Fistp16(-32767.5, nearest)", static_cast<std::uint16_t>(Fistp16(-32767.5, Round::kNearest)), 0x8000u},
        {"Fistp16(-32766.5, nearest)", static_cast<std::uint16_t>(Fistp16(-32766.5, Round::kNearest)), 0x8002u},
        {"Frndint(-0.3, nearest)", std::bit_cast<std::uint64_t>(Frndint(-0.3, Round::kNearest)),
         0x8000000000000000ull},
        {"Frndint(0.3, up)", std::bit_cast<std::uint64_t>(Frndint(0.3, Round::kUp)), B(1.0)},
        {"Frndint(-2^52 + 0.5, down)", std::bit_cast<std::uint64_t>(Frndint(-0x1.fffffffffffffp51, Round::kDown)),
         B(-0x1p52)},
        {"RoundOf(0x027F)", static_cast<std::uint64_t>(RoundOf(0x027F)), 0},
        {"RoundOf(0x027F | 0x0C00)", static_cast<std::uint64_t>(RoundOf(0x027F | 0x0C00)), 3},
        {"RoundOf(0x067F)", static_cast<std::uint64_t>(RoundOf(0x067F)), 1},
        {"RoundOf(0x0A7F)", static_cast<std::uint64_t>(RoundOf(0x0A7F)), 2},
    };
    for (const Spot& s : spots)
        if (s.got != s.want) Bad(s.what, "spot", 4, s.got, s.want);
}

}  // namespace

unsigned RunSelfTest(bool capcom) {
    g_bad = 0;
    FixedAnswers();
    const unsigned fixed_bad = g_bad;
    Log("x87_convert: %u fixed edges x 4 roundings (Fistp16/32/64, Frndint, Ftol64, Ftol), %u mismatches", kRowCount,
        fixed_bad);
#if defined(__i386__)
    std::uint64_t edges[kRowCount];   // by bits: a signalling NaN kept as it is
    for (unsigned i = 0; i < kRowCount; ++i) edges[i] = kRows[i].bits;
    std::uint64_t compared = 0, digest = 0;
    constexpr unsigned kSweep = 1000000;
    const unsigned swept_bad = SweepAgainstX87(edges, kRowCount, capcom, 0x87C0FFEE5EEDull, kSweep, &compared, &digest);
    Log("x87_convert: against the x87 on i686 - %u edges with their neighbours under precision 24/53/64, %u seeded "
        "random inputs; %" PRIu64 " comparisons%s, %u mismatches, digest %016" PRIX64,
        kRowCount, kSweep, compared, capcom ? " (Capcom's _ftol 0x5B9550 among them)" : "", swept_bad, digest);
    g_bad += swept_bad;
#else
    (void)capcom;
    Log("x87_convert: not i686 - the fixed answers only (the x87 comparison is the i686 build's)");
#endif
    return g_bad;
}

void SelfTestIfAsked() {
    const bool asked = IsExeHost() ? os::GetEnv("BOF3X_SELFTEST_ONLY", nullptr, 0) > 0 : WantsShadow("x87_convert");
    if (!asked) return;
    const unsigned bad = RunSelfTest(!IsExeHost());
    if (bad != 0) Fatal("x87_convert self-test: %u mismatches (bof3x.log)", bad);
    Log("shadow      x87_convert: 0 MISMATCHES");
}

}  // namespace bof3::x87
