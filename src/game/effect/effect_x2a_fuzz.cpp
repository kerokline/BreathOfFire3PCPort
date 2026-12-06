// BOF3X_SHADOW=effect_x2a: the edge seeds of the x87 round's wave X2 for unit
// X2-a's three functions that the map marks `edges:` (docs/x87-yield-round.md
// 8.7; analysis/x87_blocks.tsv): EffectKind01_Draw 0x462BF0, EffectKind10_Run
// 0x464350 (its body from 0x464360) and EffectKind18Sub0D_DrawGlow 0x4FF610.
// Their groups (effect_1a, effect_5b) fill the screen point a projection
// writes with small whole numbers, or with fractions about the glow's cull,
// and seed no deliberate edge of the x87 arithmetic that follows: x +- 8.0f,
// y + (Frame_Counter >> 2 & 0x15) through _ftol, the two rows' y apart through
// _ftol, the glow's centre and its sums with whole numbers through _ftol, the
// depth copied through the FPU. Here the same clones run through the scenario
// harness in effect mode (scenario_harness.h, docs/scenario_harness.md section
// 8), each against ours, with stand-ins of this file's own for the projection
// and the depth that write:
//  - signed zeros, denormals, the float range's ends, infinities, NaNs quiet
//    and signalling of both signs;
//  - whole numbers, halves and their float neighbours (the values next to the
//    integer _ftol truncates toward), in the glow's cull box and about it;
//  - values at and next to +-2^24 (where x +- 8 rounds), +-2^31, +-2^32 and
//    +-2^63 (the edges of _ftol's 64-bit fistp and its low dword);
//  - random bits.
// Nothing below stores an answer of Capcom's: the inputs are made here, and
// every answer comes from the running copy. The clone rows (calls, sizes) are
// effect_1a_fuzz.cpp's and effect_5b_fuzz.cpp's, read again with
// tools/pe_disasm.py. Run under the game's control word 0x027F only (the
// harness sets none; Capcom's code never writes the word,
// docs/x87-control-word.md 2).
#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace effect_x2a {
namespace {

namespace sh = scenario_harness;
using U = std::uint32_t;

// effect_1a_fuzz.cpp's rows (tools/band_rows.py --group E1A, 2026-09-29)
constexpr sh::CallSite kCalls462BF0[] = {{0x70, 0x5A7840}, {0x86, 0x572FA0}, {0x92, 0x5A75D0}, {0xA0, 0x578EB0}, {0xFF, 0x5A8250}, {0x108, 0x5A92E0}, {0x14A, 0x5A79E0}, {0x163, 0x5A79A0}, {0x1AD, 0x5B9550}, {0x1D4, 0x5B9550}, {0x1EA, 0x5A77A0}, {0x200, 0x572FA0}, {0x22C, 0x5A7840}, {0x242, 0x572FA0}};
// from 0x464360 (0x464350 less 0x10: the entry is a jmp over eleven nops)
constexpr sh::CallSite kCalls464360[] = {{0x70, 0x5A7840}, {0x86, 0x572FA0}, {0x92, 0x5A75D0}, {0xA0, 0x578EB0}, {0x101, 0x5A8250}, {0x10D, 0x5A9110}, {0x153, 0x578EB0}, {0x1B7, 0x5A8250}, {0x1C3, 0x5A9110}, {0x1FB, 0x5A79E0}, {0x213, 0x5A79A0}, {0x24A, 0x5B9550}, {0x288, 0x5A77A0}, {0x29E, 0x572FA0}, {0x2D1, 0x5A7840}, {0x2E7, 0x572FA0}};
// effect_5b_fuzz.cpp's row
constexpr sh::CallSite kCalls4FF610[] = {{0x86, 0x5A8250}, {0x106, 0x5A77C0}, {0x111, 0x572FA0}, {0x11C, 0x5B9550},
                                         {0x154, 0x5B9550}, {0x167, 0x5B9550}, {0x17A, 0x5B9550}, {0x19D, 0x5A7A00},
                                         {0x1CC, 0x5B9550}, {0x1E9, 0x5A7A00}, {0x21B, 0x5B9550}, {0x244, 0x5A75F0},
                                         {0x24C, 0x5A7780}, {0x255, 0x5A9110}, {0x30A, 0x572FA0}, {0x333, 0x5A77C0},
                                         {0x346, 0x572FA0}};

#define X2A_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X2A_CALLS(a) a, X2A_N(a)
#define X2A_FN(name) reinterpret_cast<const void*>(&::name)
constexpr sh::Shape kEf = sh::Shape::kEffect;
constexpr sh::Shape kCa = sh::Shape::kCall;
// {name, base, size, calls, imms, tables, ours, ret_mask, calm, shape, pointers, state_span, sub_span, kind}
const sh::Clone kAll[] = {
    {"EffectKind01_Draw", 0x462BF0, 0x252, X2A_CALLS(kCalls462BF0), nullptr, 0, nullptr, 0, X2A_FN(EffectKind01_Draw), 0, false, kEf, 0, 2, 0, 1},
    {"EffectKind10_Run", 0x464360, 0x2F7, X2A_CALLS(kCalls464360), nullptr, 0, nullptr, 0, X2A_FN(EffectKind10_Run), 0, false, kEf, 0, 0, 0, 0x10},
    {"EffectKind18Sub0D_DrawGlow", 0x4FF610, 0x356, X2A_CALLS(kCalls4FF610), nullptr, 0, nullptr, 0, X2A_FN(EffectKind18Sub0D_DrawGlow), 0, false, kCa, 0, 0, 0, 0x18},
};
#undef X2A_FN
#undef X2A_CALLS
#undef X2A_N
enum : unsigned { k01Draw, k10Run, kGlow, kCount };
static_assert(kCount == sizeof kAll / sizeof kAll[0], "one enum entry a clone, in order");

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }
U Bits(float f) { U u; std::memcpy(&u, &f, 4); return u; }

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

// Each class's bits, a sign bit OR'ed on by the caller where it says so.
const U kOdd[] = {
    0x00000000u, 0x00000001u, 0x007FFFFFu, 0x00800000u, 0x7F7FFFFFu,                // zero, denormals, FLT_MIN, FLT_MAX
    0x7F800000u, 0x7FC00000u, 0x7FC00001u, 0x7FFFFFFFu, 0x7F800001u, 0x7FA00000u,   // inf, quiet and signalling NaNs
    0x4B800000u, 0x4B7FFFFFu, 0x4B800001u, 0x4C000000u, 0x4C000001u,                // 2^24 and neighbours, 2^25
    0x4F000000u, 0x4EFFFFFFu, 0x4F000001u, 0x4F800000u, 0x4F7FFFFFu, 0x4F800001u,   // 2^31, 2^32
    0x5F000000u, 0x5EFFFFFFu, 0x5F000001u, 0x5F800000u,                             // 2^63, 2^64
    0x3F000000u, 0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800000u, 0x3F800001u,   // 0.5, 1 and neighbours
};
// A whole number k (or k + 0.5) and its float neighbours; `minus` picks the
// zero's sign (a bit of the caller's Noise: a stand-in may not draw from
// sh::Next / sh::Half, whose sequence the two passes do not share).
U NearWhole(std::int32_t k, bool half, int step, bool minus) {
    const float f = static_cast<float>(k) + (half ? 0.5f : 0.0f);
    U b = Bits(f);
    if (f == 0.0f) return step < 0 ? 0x80000001u : step > 0 ? 0x00000001u : (minus ? 0x80000000u : 0u);
    return b + static_cast<U>(step);   // the magnitude's neighbour, either side
}
// One edge float for a screen coordinate: `lo`..`hi` the box the code draws
// in (the glow's cull, or the screen).
U Edge(std::int32_t lo, std::int32_t hi) {
    const U n = sh::Noise();
    switch (n % 8) {
    case 0:
    case 1: return kOdd[(n >> 3) % (sizeof kOdd / sizeof kOdd[0])] | ((n >> 12) & 1u) << 31;
    case 2:
    case 3:
    case 4: {   // whole and half, inside the box and at its ends
        const auto k = lo - 2 + static_cast<std::int32_t>((n >> 3) % static_cast<U>(hi - lo + 5));
        return NearWhole(k, (n >> 20) & 1u, static_cast<int>((n >> 21) % 5) - 2, (n >> 30) & 1u);
    }
    case 5: {   // small whole numbers and halves either sign, near the fild'ed integers' sums
        const auto k = static_cast<std::int32_t>((n >> 3) % 64) - 32;
        return NearWhole(k, (n >> 20) & 1u, static_cast<int>((n >> 21) % 3) - 1, (n >> 30) & 1u);
    }
    case 6: return n ^ (sh::Noise() << 7);   // any bits
    default: {   // a fraction anywhere in the box
        const float f = static_cast<float>(lo) + static_cast<float>((n >> 4) % 0x100000u) / 0x100000 * static_cast<float>(hi - lo);
        return Bits(f);
    }
    }
}

// Gte_RotTransPers(vertex, sxy, p): the screen point edge floats where the
// caller's primitive or MapView_ScreenXY is, the depth cue's dword noise; the
// answer (the depth: kind 1 and 0x10 keep it, the glow divides by it) 0, small
// either sign, or any.
U FxProject(const U* a, U answer) {
    if (Writable(a[1], 8)) {
        const bool glow = a[1] == MapView_ScreenXY_addr;
        const U x = glow ? Edge(-61, 381) : Edge(-400, 720);
        const U y = glow ? Edge(-151, 301) : Edge(-300, 540);
        std::memcpy(P(a[1]), &x, 4);
        std::memcpy(P(a[1] + 4), &y, 4);
    }
    if (Writable(a[2], 4)) {
        const U n = sh::Noise();
        std::memcpy(P(a[2]), &n, 4);
    }
    switch (answer % 6) {
    case 0: return 0;
    case 5: return (answer >> 8) & 1 ? 1u : 0xFFFFFFFFu;
    case 1: return 1 + (answer >> 8) % 0x400;
    case 2: return 0u - (1 + (answer >> 8) % 0x400);
    case 3: return 0x100 + (answer >> 8) % 0x2000;
    default: return answer;
    }
}
// Gte_StoreDepthF(out): an edge float (the glow copies it through the FPU,
// which quietens a signalling NaN; kind 0x10 copies it with mov).
U FxDepth(const U* a, U answer) {
    if (Writable(a[0], 4)) {
        const U v = Edge(-8, 0x400);
        std::memcpy(P(a[0]), &v, 4);
    }
    return answer;
}
// MapView_LinkPrimAt(x, z, dy, size): the packet cursor moves by size & 0xFF
// two times in three (effect_1a_fuzz.cpp's FxLink).
U FxLink(const U* a, U answer) {
    if (sh::Noise() % 3 != 0) {
        unsigned char* const next = Gfx_PacketNext;
        const unsigned n = a[3] & 0xFF;
        if (sh::InRegions(next, n + 0x40)) Gfx_PacketNext = next + n;
    }
    return answer;
}

#define X2A_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr sh::Answer kG = sh::Answer::kGarbage;
constexpr U kW = 0xFFFFFFFFu, k8 = 0xFFu;
const sh::Callee kCallees[] = {
    // the vertex and the depth cue are the callers' stack (their addresses not
    // compared); the vertex's x, y and z hashed, not its fourth word (DIV-0023:
    // the original's is stale stack, ours 0) - as effect_1a_fuzz.cpp lists it
    {X2A_OURS(Gte_RotTransPers), 3, {0, kW, 0}, kG, 0, 0, {6, 0, 0}, &FxProject, nullptr, true},
    {X2A_OURS(Gte_StoreDepthF), 1, {0}, kG, 0, 0, {}, &FxDepth, nullptr, true},
    {X2A_OURS(MapView_LinkPrimAt), 4, {kW, kW, k8, k8}, kG, 0, 0, {}, &FxLink, nullptr, true},
};
#undef X2A_OURS

// --- the seed ------------------------------------------------------------------------

// Every one of the 20 records the disturbance may move Sprite_Current to: the
// extra records +0xC / +0x18 name (kinds 1 and 0x10) below the four.
void Seed(unsigned) {
    for (unsigned r = 0; r < sh::at::kEffectCount; ++r) {
        records::EffectObject* const e = rv::As<records::EffectObject>(sh::EffectRecord(r));
        e->work_18 = static_cast<std::int32_t>(sh::Next() % 4);
        e->step_x = static_cast<std::int32_t>(sh::Next() % 4);
    }
    // the frame counter: v = (Frame_Counter >> 2) & 0x15 at both ends
    if (sh::Half()) Frame_Counter = sh::Half() ? 0u : 0x54u | (sh::Next() << 7);
}

// The glow's column below 4 (it reads four arrays by it, effect_5b_fuzz.cpp).
void Args(unsigned k, U* a) {
    if (k == kGlow) a[0] = sh::Next() % 4;
}

// What the functions read again after a call: Sprite_Current's extra indices.
void Disturb(U h) {
    unsigned char* const s = Sprite_Current;
    if (!sh::InRegions(s, 0x80)) return;
    switch (sh::DisturbCase(h, 2)) {
    case 0: rv::As<records::EffectObject>(s)->work_18 = static_cast<std::int32_t>((h >> 8) % 4); break;
    default: rv::As<records::EffectObject>(s)->step_x = static_cast<std::int32_t>((h >> 8) % 4); break;
    }
}

}  // namespace

void SelfTest() {
    static const std::uint8_t kKinds[] = {1, 0x10, 0x18};
    sh::Group g = {"effect_x2a", kAll, kCount, kCallees, sizeof kCallees / sizeof kCallees[0], nullptr, 0, nullptr, 0,
                   &Seed, &Disturb, 20000};
    g.args = &Args;
    g.effect = true;
    g.kinds = kKinds;
    g.n_kinds = sizeof kKinds;
    sh::Run(g);
}

}  // namespace effect_x2a
