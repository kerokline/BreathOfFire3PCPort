// BOF3X_SHADOW=effect_x3f: the edge seeds of the x87 round's wave X3, unit
// X3-f (the hand-written _ftol copies). Four functions whose `_ftol` (0x5B9550)
// a deliberately wrong conversion, or an argument computed other than as
// Capcom's code computes it, could change at an edge their own groups do not
// seed (effect_2a and effect_1d fill the floats with values of 2^-17..2^18 in
// size and a few that _ftol answers 0 for):
//
//   EffectKind28_DrawBeam 0x470470 and EffectKind2A_DrawBeam 0x4713C0 - dx and
//     dy `fld b; fsub a; call _ftol` (53 bits, then truncated), and the two
//     ends' x and y `fld; call _ftol`: a whole number less a tiny float (a
//     float subtraction rounds back to the whole number), floats of 2^24 and
//     more, and of 2^31..2^40, whose low dword _ftol keeps and an int32
//     conversion does not;
//   EffectDrops_Launch 0x473100 - y `fild; fadd; fstp dword`, then `fld dword;
//     call _ftol`: the record's y one float step from a whole number, so that
//     the stored float and the 53-bit sum truncate apart;
//   EffectKind25_Start 0x46F920 - the two floats Gte_RotTransPers writes, each
//     `fld dword; call _ftol`.
//
// Through the scenario harness in effect mode, as effect_2a and effect_1d run
// them (their clone rows are copied here), with the projections re-listed so
// that the floats they write are edges: NaNs quiet and signalling of both
// signs with any payload, zeros, denormals, infinities, the largest floats,
// floats of 2^24..2^31 and of 2^31..2^40 with any low bits, tiny floats, whole
// numbers, halves and their neighbours, fractions and random bits (X2-e's
// effect_x2e_fuzz.cpp's classes, and the one above 2^31). Nothing below stores
// an answer of Capcom's: every answer comes from the running copy. Capcom's
// code runs under 0x027F (the hosted thread's word, docs/x87-control-word.md
// 2.2) and nothing here changes it. BOF3X_X3F_ONLY=<part of a name> runs the
// clones whose name holds it; BOF3X_X3F_ROUNDS the rounds a clone (8,000).
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "common/strto32.h"
#include "game/effect_1d.h"
#include "game/effect_2a.h"
#include "game/effect_2a_callees.h"
#include "game/effect_gte.h"
#include "game/move_script_bytes.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace effect_x3f {
namespace {

namespace sh = scenario_harness;
namespace at = effect_2a::at;
using move_script::SetWord;
using U = std::uint32_t;

// effect_2a_fuzz.cpp's rows (tools/band_rows.py --group E2A, 2026-09-29)
constexpr sh::CallSite kCalls470470[] = {{0x14, 0x5A79A0}, {0x2C, 0x5A77C0}, {0x35, 0x461E50}, {0x3A, 0x494060},
    {0x46, 0x5A7650}, {0x4E, 0x5A7780}, {0x5C, 0x494110}, {0x6A, 0x494110}, {0xB2, 0x461E50}, {0xBE, 0x5B9550},
    {0xD5, 0x5B9550}, {0xE6, 0x5A7A70}, {0x10A, 0x4941E0}, {0x130, 0x5B9550}, {0x138, 0x5B9550}, {0x13E, 0x470640},
    {0x152, 0x4941E0}, {0x174, 0x5B9550}, {0x17C, 0x5B9550}, {0x182, 0x470640}, {0x193, 0x5B9550}, {0x19B, 0x5B9550},
    {0x1AE, 0x5B9550}, {0x1B6, 0x5B9550}, {0x1BC, 0x4707A0}};
constexpr sh::CallSite kCalls4713C0[] = {{0x14, 0x5A79A0}, {0x2C, 0x5A77C0}, {0x35, 0x461E50}, {0x3A, 0x494060},
    {0x46, 0x5A7650}, {0x4E, 0x5A7780}, {0x5C, 0x494110}, {0x6A, 0x494110}, {0xB2, 0x461E50}, {0xBE, 0x5B9550},
    {0xD5, 0x5B9550}, {0xE6, 0x5A7A70}, {0x10A, 0x4941E0}, {0x130, 0x5B9550}, {0x138, 0x5B9550}, {0x13E, 0x471590},
    {0x152, 0x4941E0}, {0x174, 0x5B9550}, {0x17C, 0x5B9550}, {0x182, 0x471590}, {0x193, 0x5B9550}, {0x19B, 0x5B9550},
    {0x1AE, 0x5B9550}, {0x1B6, 0x5B9550}, {0x1BC, 0x4716F0}};
constexpr sh::CallSite kCalls473100[] = {{0xD, 0x5B93D2}, {0x1A, 0x5B93D2}, {0x2E, 0x5A7A50}, {0x4A, 0x5A7A00},
    {0x6F, 0x5B9550}};
// effect_1d_fuzz.cpp's row
constexpr sh::CallSite kCalls46F920[] = {{0x54, 0x5A8250}, {0x68, 0x5B9550}, {0x7D, 0x5B9550}};

#define X3F_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X3F_CALLS(a) a, X3F_N(a)
#define X3F_FN(name) reinterpret_cast<const void*>(&::name)
constexpr sh::Shape kEf = sh::Shape::kEffect;
constexpr sh::Shape kCa = sh::Shape::kCall;
// {name, base, size, calls, imms, tables, ours, ret_mask, calm, shape, pointers, state_span, sub_span, kind}
const sh::Clone kAll[] = {
    {"EffectKind28_DrawBeam", 0x470470, 0x1CC, X3F_CALLS(kCalls470470), nullptr, 0, nullptr, 0, X3F_FN(EffectKind28_DrawBeam), 0, false, kCa, 0, 0, 0, 0x28},
    {"EffectKind2A_DrawBeam", 0x4713C0, 0x1CC, X3F_CALLS(kCalls4713C0), nullptr, 0, nullptr, 0, X3F_FN(EffectKind2A_DrawBeam), 0, false, kCa, 0, 0, 0, 0x2A},
    {"EffectDrops_Launch", 0x473100, 0x92, X3F_CALLS(kCalls473100), nullptr, 0, nullptr, 0, X3F_FN(EffectDrops_Launch), 0, false, kCa, 0, 0, 0, 0x2D},
    {"EffectKind25_Start", 0x46F920, 0xA2, X3F_CALLS(kCalls46F920), nullptr, 0, nullptr, 0, X3F_FN(EffectKind25_Start), 0, false, kEf, 0, 0, 0, 0x25},
};
#undef X3F_FN
#undef X3F_CALLS
#undef X3F_N
enum : unsigned { k28Beam, k2ABeam, kLaunch, k25Start, kCount };
static_assert(kCount == sizeof kAll / sizeof kAll[0], "one enum entry a clone, in order");

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }
U Bits(float f) { U u; std::memcpy(&u, &f, 4); return u; }
void PutBits(U at, U b) { std::memcpy(P(at), &b, 4); }
unsigned char* Pool(U stride, unsigned i) { return P(EffectKind30_Shards_addr + stride * (i % at::kPoolCount)); }

// The caller's stack from just below this frame to its base (the TIB's
// StackBase): where the originals' and ours' locals are.
bool OnStack(const void* p, unsigned n) {
    std::uint32_t base;
    __asm__("movl %%fs:4, %0" : "=r"(base));
    const auto here = static_cast<U>(reinterpret_cast<std::uintptr_t>(&base));
    const auto at = static_cast<U>(reinterpret_cast<std::uintptr_t>(p));
    return at > here && at + n > at && at + n <= base;
}
bool Writable(U at, unsigned n) { return sh::InRegions(P(at), n) || OnStack(P(at), n); }

// --- the edge floats ------------------------------------------------------------------

// Each class's bits, a sign bit OR'ed on where the draw says so.
const U kOdd[] = {
    0x00000000u, 0x00000001u, 0x007FFFFFu, 0x00800000u, 0x7F7FFFFFu, 0x7F7FFFFEu,   // zero, denormals, FLT_MIN, FLT_MAX
    0x7F800000u,                                                                    // infinity
    0x4B800000u, 0x4B7FFFFFu, 0x4B800001u, 0x4C000000u, 0x4C000001u, 0x4C000002u,   // 2^24 and neighbours, 2^25
    0x4F000000u, 0x4EFFFFFFu, 0x4F000001u, 0x4F800000u, 0x4F800001u,                // 2^31, 2^32 and neighbours
    0x5F000000u, 0x5EFFFFFFu, 0x5F000001u,                                          // 2^63 and neighbours
    0x3F000000u, 0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800000u, 0x3F800001u,   // 0.5, 1 and neighbours
};
enum Kind { kNan, kOddOne, kBig, kHuge, kTiny, kSmallWhole, kNearWhole, kFraction, kBits, kKinds };
unsigned g_drawn[kKinds];

// One edge float (from the harness's Noise only: a stand-in may not draw from
// sh::Next / sh::Half, whose sequence the two passes do not share).
U Edge() {
    const U n = sh::Noise();
    const U m = sh::Noise();
    const U sign = m & 0x80000000u;
    static const Kind kOf[] = {kNan, kOddOne, kBig, kHuge, kHuge, kTiny, kSmallWhole, kSmallWhole, kNearWhole, kNearWhole, kFraction, kBits};
    const Kind k = kOf[n % (sizeof kOf / sizeof kOf[0])];
    ++g_drawn[k];
    switch (k) {
    case kNan: {   // any payload, quiet (bit 22) or signalling, either sign
        U payload = m & 0x003FFFFFu;
        if ((n >> 8) & 1) payload |= 0x00400000u;
        if (payload == 0) payload = 1;
        return sign | 0x7F800000u | payload;
    }
    case kOddOne: return sign | kOdd[(n >> 8) % (sizeof kOdd / sizeof kOdd[0])];
    case kBig: return sign | ((0x97u + (n >> 8) % 8u) << 23) | (m & 0x007FFFFFu);   // 2^24 .. 2^31, any low bits
    case kHuge: return sign | ((0x9Eu + (n >> 8) % 9u) << 23) | (m & 0x007FFFFFu);   // 2^31 .. 2^40, any low bits
    case kTiny: return sign | ((0x50u + (n >> 8) % 0x20u) << 23) | (m & 0x007FFFFFu);   // 2^-47 .. 2^-16
    case kSmallWhole: {   // -16..31, exact most of the time, a neighbour else
        const float f = static_cast<float>(static_cast<std::int32_t>((n >> 8) % 48u) - 16);
        const U b = Bits(f);
        if ((n >> 16) % 4 != 0) return b == 0 ? sign : b;
        return b == 0 ? (sign | 1u) : b + ((n >> 18) & 1 ? 1u : 0xFFFFFFFFu);
    }
    case kNearWhole: {   // a whole number or half of the screen's range, or of 2^16..2^30, and its neighbours
        const std::int32_t whole = (n >> 22) & 1 ? static_cast<std::int32_t>((n >> 8) % 1200u) - 400
                                                 : static_cast<std::int32_t>(((m >> 1) & 0x3FFFFFFFu) >> ((n >> 8) % 14u));
        const float f = static_cast<float>(whole) + ((n >> 20) & 1 ? 0.5f : 0.0f);
        const U b = Bits(f);
        const U step = static_cast<U>(static_cast<std::int32_t>((n >> 23) % 5) - 2);
        return b == 0 ? sign : (b + step) | ((n >> 21) & 1 ? 0x80000000u : 0u);
    }
    case kFraction: return (m & 0x807FFFFFu) | ((0x6Eu + (n >> 8) % 0x24u) << 23);   // 2^-17 .. 2^18
    default: return m ^ (n << 7);
    }
}
void FillEdges(U at, unsigned n) {
    if (!Writable(at, 4 * n)) return;
    for (unsigned i = 0; i < n; ++i) PutBits(at + 4 * i, Edge());
}

// EffectGte_ProjectPoint(in, out): out's screen x, y and depth (the beam's two
// ends in the packet; dx and dy are their differences).
U FxProjectPoint(const U* a, U answer) {
    FillEdges(a[1], 3);
    return answer;
}
// EffectGte_ProjectSize: out's two s16 (the beam reads both as one dword):
// effect_2a's.
U FxProjectSize(const U* a, U answer) {
    if (Writable(a[2], 4)) sh::FillBytes(P(a[2]), 4);
    return answer;
}
// Gte_RotTransPers(vertex, sxy, p): the screen point two edge floats
// (EffectKind25_Start's MapView_ScreenXY), the depth cue a dword of noise.
U FxRotTransPers(const U* a, U answer) {
    FillEdges(a[1], 2);
    if (Writable(a[2], 4)) PutBits(a[2], sh::Noise());
    return answer;
}

#define X3F_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr sh::Answer kG = sh::Answer::kGarbage;
constexpr U kW = 0xFFFFFFFFu, k16 = 0xFFFFu;
const sh::Callee kCallees[] = {
    // the beams' own callees, by name, as effect_2a lists them: the ends' and
    // sides' low words (each end's x and y are its _ftol)
    {X3F_OURS(EffectKind28_DrawEnd), 4, {k16, k16, k16, k16}, kG, 0, 0},
    {X3F_OURS(EffectKind28_DrawSides), 8, {k16, k16, k16, k16, k16, k16, k16, k16}, kG, 0, 0},
    {X3F_OURS(EffectKind2A_DrawEnd), 4, {k16, k16, k16, k16}, kG, 0, 0},
    {X3F_OURS(EffectKind2A_DrawSides), 8, {k16, k16, k16, k16, k16, k16, k16, k16}, kG, 0, 0},
    // standard rows re-listed with the edge seeds: the point hashed (a stack
    // vector's address differs between the copy and ours), out not logged and
    // filled; EffectKind25_Start's vertex and screen point are fixed cells
    // (logged), p a local (filled)
    {X3F_OURS(EffectGte_ProjectPoint), 2, {0, 0}, kG, 0, 0, {12, 0}, &FxProjectPoint, nullptr, true},
    {X3F_OURS(EffectGte_ProjectSize), 3, {0, 0, 0}, kG, 0, 0, {12, 2, 0}, &FxProjectSize, nullptr, true},
    {X3F_OURS(Gte_RotTransPers), 3, {kW, kW, 0}, kG, 0, 0, {8, 0, 0}, &FxRotTransPers, nullptr, true},
};
#undef X3F_OURS

// Beyond effect mode's standard regions: the pool past the standard 0x644
// bytes of EffectKind30_Shards to the spark centre and points (effect_2a's),
// where the drops are.
const sh::Region kRegions[] = {
    {EffectKind30_Shards_addr + 0x644, at::kPoolEnd.v - (EffectKind30_Shards_addr + 0x644)},
};

// --- the seed ------------------------------------------------------------------------

// The record's screen point +0xC, +0x10, +0x14 (the drop's x, y and depth come
// from it): edge floats (the seed may draw from sh::Next; Edge's Noise is the
// recorders' and the seed's alike).
void SeedPoint(unsigned char* s) {
    for (unsigned i = 0; i < 3; ++i) PutBits(Key(s + 0xC + 4 * i), Edge());
}

void Seed(unsigned k) {
    if (k == kLaunch) SeedPoint(Sprite_Current);
}

// The beams' two points as their callers hand them (the record's +0xC and
// +0x18); the drop a record of the pool.
void Args(unsigned k, U* a) {
    const U s = Key(Sprite_Current);
    switch (k) {
    case k28Beam:
    case k2ABeam:
        a[0] = s + 0xC;
        a[1] = s + 0x18;
        break;
    case kLaunch: a[0] = Key(Pool(at::kDropStride, sh::Next())); break;
    default: break;
    }
}

}  // namespace

// Called from InjectAll before effect_1d's self-test, so before any of the four
// functions is injected (EffectKind21FromEffect1d_Inject and the effect_2a
// injects run after their own self-tests).
void SelfTest() {
    static sh::Clone chosen[kCount];
    static unsigned index[kCount];
    const char* const only = std::getenv("BOF3X_X3F_ONLY");
    unsigned n = 0;
    for (unsigned k = 0; k < kCount; ++k)
        if (!only || !*only || std::strstr(kAll[k].name, only)) {
            index[n] = k;
            chosen[n++] = kAll[k];
        }
    if (n == 0) bof3::Fatal("effect_x3f: BOF3X_X3F_ONLY=%s names no clone", only);
    static unsigned* s_index = index;
    const char* const rounds = std::getenv("BOF3X_X3F_ROUNDS");
    static const std::uint8_t kKinds[] = {0x25, 0x28, 0x2A, 0x2D};
    sh::Group g = {"effect_x3f", chosen, n, kCallees, sizeof kCallees / sizeof kCallees[0], nullptr, 0,
                   kRegions, sizeof kRegions / sizeof kRegions[0], [](unsigned k) { Seed(s_index[k]); }, nullptr,
                   rounds && *rounds ? static_cast<unsigned>(bof3::StrToUL32(rounds, nullptr, 0)) : 8000u};
    g.args = [](unsigned k, U* a) { Args(s_index[k], a); };
    g.effect = true;
    g.kinds = kKinds;
    g.n_kinds = sizeof kKinds;
    sh::Run(g);
    bof3::Log("shadow      effect_x3f seeds drawn: NaN %u, odd %u, 2^24..2^31 %u, 2^31..2^40 %u, tiny %u, small whole %u, "
              "near whole %u, fraction %u, random bits %u",
              g_drawn[kNan], g_drawn[kOddOne], g_drawn[kBig], g_drawn[kHuge], g_drawn[kTiny], g_drawn[kSmallWhole],
              g_drawn[kNearWhole], g_drawn[kFraction], g_drawn[kBits]);
}

}  // namespace effect_x3f
