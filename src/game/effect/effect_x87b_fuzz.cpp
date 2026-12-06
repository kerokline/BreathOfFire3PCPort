// BOF3X_SHADOW=effect_x87b: the _ftol edge seeds of the x87 round's wave X2,
// unit X2-b (docs/x87-yield-round.md sections 2 and 8.7), for the two
// functions of effect kinds 0x48..0x6F whose only fuzz fills the floats it
// truncates with random fractions (analysis/x87_blocks.tsv, `edges:`):
//
//   EffectKind69_UpdateScreenXY 0x483B00 - Gte_RotTransPers' screen x and y,
//     each `fld dword; call _ftol` (0x483B69, 0x483B7D);
//   EffectKind6F_DrawSegment 0x484B10 - two ends projected by
//     EffectGte_ProjectPoint; `fld; fsub; call _ftol` for dx and dy
//     (0x484BE4, 0x484BFB), then each through `fild; fstp dword` into
//     Math_Ratan2, and the four screen words `fld; call _ftol` into
//     EffectKind6F_DrawRibbon.
//
// Through the scenario harness in effect mode, as effect_3b and effect_3c run
// them (their clone rows are copied here), with the two projections re-listed
// so the floats they answer are the edges: NaNs quiet and signalling of both
// signs, both infinities, both zeros, denormals, the largest floats, values at
// and next to +-2^31, +-2^32 and +-2^63, halves and floats next to integers,
// tiny values (so that an integer minus a tiny one rounds differently in float
// and in double), random fractions and random bits. The ribbon's eight words
// are compared whole here (effect_3c compares the low s16 it reads): what
// _ftol answers, to the bit. Capcom's code runs under 0x027F (the hosted
// thread's word, docs/x87-control-word.md 2.2) and nothing here changes it.
#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/effect_3b_callees.h"
#include "game/effect_3c_callees.h"
#include "game/effect_gte.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace effect_x87b {
namespace {

namespace sh = scenario_harness;
using U = std::uint32_t;

// effect_3b_fuzz.cpp's and effect_3c_fuzz.cpp's rows (tools/band_rows.py, 2026-10-03).
constexpr sh::CallSite kCalls483B00[] = {{0x43, 0x5A7750}, {0x5B, 0x5A8250}, {0x64, 0x5A9110}, {0x6E, 0x5B9550}, {0x80, 0x5B9550}};
constexpr sh::CallSite kCalls484B10[] = {{0x14, 0x5A79A0},  {0x2C, 0x5A77C0},  {0x42, 0x572FA0},  {0x47, 0x494060},
                                         {0x53, 0x5A7650},  {0x5B, 0x5A7780},  {0x69, 0x494110},  {0x77, 0x494110},
                                         {0xCF, 0x572FA0},  {0xD8, 0x5B9550},  {0xF1, 0x5B9550},  {0x102, 0x5A7A70},
                                         {0x126, 0x4941E0}, {0x14C, 0x4941E0}, {0x16B, 0x5B9550}, {0x173, 0x5B9550},
                                         {0x188, 0x5B9550}, {0x190, 0x5B9550}, {0x196, 0x484D00}, {0x1AB, 0x5A79A0},
                                         {0x1C4, 0x5A77C0}, {0x1DA, 0x572FA0}};

#define X87B_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X87B_CALLS(a) a, X87B_N(a)
#define X87B_FN(name) reinterpret_cast<const void*>(&::name)
// {name, base, size, calls, imms, tables, ours, ret_mask, calm, shape, pointers, state_span, sub_span, kind}
const sh::Clone kAll[] = {
    {"EffectKind69_UpdateScreenXY", 0x483B00, 0x95, X87B_CALLS(kCalls483B00), nullptr, 0, nullptr, 0, X87B_FN(EffectKind69_UpdateScreenXY), 0,
     false, sh::Shape::kEffect, 0, 0, 0, 0x69},
    {"EffectKind6F_DrawSegment", 0x484B10, 0x1EA, X87B_CALLS(kCalls484B10), nullptr, 0, nullptr, 0, X87B_FN(EffectKind6F_DrawSegment), 0,
     false, sh::Shape::kCall, 0, 0, 0, 0x6F},
};
#undef X87B_FN
#undef X87B_CALLS
#undef X87B_N
constexpr unsigned kSegment = 1;

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }

// The caller's stack from just below this frame to its base (the TIB's
// StackBase): where the originals' and ours' locals are (effect_3b's test).
bool OnStack(const void* p, unsigned n) {
    std::uint32_t base;
    __asm__("movl %%fs:4, %0" : "=r"(base));
    const auto here = static_cast<U>(reinterpret_cast<std::uintptr_t>(&base));
    const auto at = static_cast<U>(reinterpret_cast<std::uintptr_t>(p));
    return at > here && at + n > at && at + n <= base;
}
bool Writable(U at, unsigned n) { return sh::InRegions(P(at), n) || OnStack(P(at), n); }

// --- the seeds -----------------------------------------------------------------------

// NaNs: quiet and signalling, both signs, the smallest and largest payloads.
const U kNans[] = {0x7FC00000u, 0xFFC00000u, 0x7FC00001u, 0xFFC00001u, 0x7FFFFFFFu, 0xFFFFFFFFu,
                   0x7F800001u, 0xFF800001u, 0x7FBFFFFFu, 0xFFBFFFFFu, 0x7FA00000u, 0xFFA00000u};
// Infinities, zeros, denormals, the extremes; 2^31, 2^32 and 2^63 and the
// floats either side of each; 0.5, 1.5, 2.5 and the floats either side of 1
// and 2 (each also with its sign flipped, below).
const U kEdges[] = {0x7F800000u, 0x00000000u, 0x00000001u, 0x007FFFFFu, 0x00800000u, 0x7F7FFFFFu,
                    0x4EFFFFFFu, 0x4F000000u, 0x4F000001u, 0x4F7FFFFFu, 0x4F800000u, 0x4F800001u,
                    0x5EFFFFFFu, 0x5F000000u, 0x5F000001u, 0x3F000000u, 0x3FC00000u, 0x40200000u,
                    0x3F7FFFFFu, 0x3F800000u, 0x3F800001u, 0x3FFFFFFFu, 0x40000000u, 0x40000001u};

enum Kind { kNan, kEdge, kHalf, kNearInt, kInteger, kTiny, kFraction, kBits, kKinds };
unsigned g_drawn[kKinds];

// An integer-valued float below 2^24 in size (exact), either sign.
U IntegerFloat(U n) {
    const float f = static_cast<float>(static_cast<std::int32_t>(n % (1u << 24)) - (1 << 23));
    U b;
    std::memcpy(&b, &f, 4);
    return b;
}

U EdgeFloat() {
    const U n = sh::Noise();
    const Kind k = static_cast<Kind>((n >> 4) % kKinds);
    const U m = sh::Noise();
    const U sign = (n & 1u) << 31;
    ++g_drawn[k];
    switch (k) {
    case kNan: return kNans[m % (sizeof kNans / sizeof kNans[0])];
    case kEdge: return sign | kEdges[m % (sizeof kEdges / sizeof kEdges[0])];
    case kHalf: {
        // an integer and a half, the integer below 2^22 (exact)
        const float f = static_cast<float>(static_cast<std::int32_t>(m % (1u << 22))) + 0.5f;
        U b;
        std::memcpy(&b, &f, 4);
        return sign | b;
    }
    case kNearInt: {
        // a float one or two steps from an integer of 2^0..2^23
        const U b = IntegerFloat(m) & 0x7FFFFFFFu;
        if (b == 0) return sign | 1u;
        return sign | ((n >> 8) & 1u ? b + 1u + ((n >> 9) & 1u) : b - 1u - ((n >> 9) & 1u));
    }
    case kInteger: return IntegerFloat(m);
    case kTiny: return sign | ((m & 0x007FFFFFu) | ((0x50u + m % 0x20u) << 23));   // 2^-47 .. 2^-16
    case kFraction: return (m & 0x807FFFFFu) | ((0x6Eu + sh::Noise() % 0x24u) << 23);   // 2^-17 .. 2^18
    default: return m;
    }
}

void FillEdges(U at, unsigned n) {
    if (!Writable(at, 4 * n)) return;
    for (unsigned i = 0; i < n; ++i) {
        const U b = EdgeFloat();
        std::memcpy(P(at + 4 * i), &b, 4);
    }
}

// Gte_RotTransPers(vertex, sxy, p): the screen x and y the caller truncates,
// the depth word.
U FxRotTransPers(const U* a, U answer) {
    FillEdges(a[1], 2);
    if (Writable(a[2], 4)) sh::FillBytes(P(a[2]), 4);
    return answer;
}
// EffectGte_ProjectPoint(in, out): out's screen x, y and depth.
U FxProjectPoint(const U* a, U answer) {
    FillEdges(a[1], 3);
    return answer;
}

#define X87B_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr U kW = 0xFFFFFFFFu;
const sh::Callee kCallees[] = {
    // the eight words whole: what _ftol answered for the four screen words,
    // the two sizes and the two angles
    {X87B_OURS(EffectKind6F_DrawRibbon), 8, {kW, kW, kW, kW, kW, kW, kW, kW}, sh::Answer::kGarbage, 0, 0},
    // standard rows re-listed with the edge seeds
    {X87B_OURS(Gte_RotTransPers), 3, {0, kW, 0}, sh::Answer::kGarbage, 0, 0, {6, 0, 0}, &FxRotTransPers, nullptr, true},
    {X87B_OURS(EffectGte_ProjectPoint), 2, {0, 0}, sh::Answer::kGarbage, 0, 0, {12, 0}, &FxProjectPoint, nullptr, true},
};
#undef X87B_OURS

const std::uint8_t kKindsSeen[] = {0x69, 0x6F};

// Kind 0x6F's colour row is +6's (row 0 only); the segment's two points are
// the record's +0xC and +0x18, as kind 0x6F's states hand them.
void Seed(unsigned k) {
    if (k != kSegment) return;
    for (unsigned r = 0; r < 20; ++r) sh::EffectRecord(r)[6] = 0;
}
void Args(unsigned k, U* a) {
    if (k != kSegment) return;
    a[0] = Key(Sprite_Current + 0xC);
    a[1] = Key(Sprite_Current + 0x18);
}

}  // namespace

// Called from EffectKind69FromEffect3b_Inject (effect_kind_69.cpp), before any
// of the two functions is injected.
void SelfTest() {
    sh::Group g = {"effect_x87b", kAll, sizeof kAll / sizeof kAll[0], kCallees, sizeof kCallees / sizeof kCallees[0], nullptr, 0,
                   nullptr, 0, &Seed, nullptr, 40000};
    g.args = &Args;
    g.effect = true;
    g.kinds = kKindsSeen;
    g.n_kinds = sizeof kKindsSeen;
    sh::Run(g);
    bof3::Log("shadow      effect_x87b seeds drawn: NaN %u, edge %u, half %u, near-integer %u, integer %u, tiny %u, fraction %u, "
              "random bits %u",
              g_drawn[kNan], g_drawn[kEdge], g_drawn[kHalf], g_drawn[kNearInt], g_drawn[kInteger], g_drawn[kTiny],
              g_drawn[kFraction], g_drawn[kBits]);
}

}  // namespace effect_x87b
