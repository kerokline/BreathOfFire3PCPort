// BOF3X_SHADOW=effect_x2e: the edge seeds of the x87 round's wave X2, unit
// X2-e (analysis/x87_round_x2f_brief.md): six functions whose x87 a deliberately
// wrong version could change at an edge no group seeded. Their groups fill the
// floats a projection writes with small whole numbers or finite fractions:
//
//   EffectKind3F_DrawBeam 0x475390 - dx and dy `fld; fsub; fstp dword` into
//     Math_Ratan2: two NaN ends, the larger significand kept (an SSE subtract
//     keeps the first operand's);
//   EffectKind6B_Scatter 0x475F20 - y (53 bits) stored, the height its _ftol
//     of the stored float: a y one rounding from a whole number;
//   EffectKind44_RingDraw 0x476A00 - the edge's middle (pi + pj) * 0.5 at 53
//     bits against the centre: sums that overflow a float, or are inexact in
//     one, against a centre equal to the float middle;
//   EffectKind18Sub08_Crash 0x4FE920 - c - n and n + c (n the byte +9): c equal
//     to n (the zero's sign), and NaNs;
//   EffectKind18Sub56_DrawRays 0x5020C0 - the centre quad's x - h + f at 53
//     bits: x at or above 2^24 (a float intermediate rounds);
//   EffectKind18Sub24_DrawTrail 0x5073D0 - (a + 1.0) - j at 53 bits: the same.
//
// Through the scenario harness in effect mode, as effect_2c, effect_5a,
// effect_5c and effect_5e run them (their clone rows and seeds are copied
// here), with the projections re-listed so the floats they write are edges:
// NaNs quiet and signalling of both signs with any payload, zeros, denormals,
// infinities, the largest floats, floats of 2^24..2^31 with any low bits, tiny
// floats, whole numbers and their neighbours, fractions and random bits; and
// the ring's points crafted about its centre. Nothing below stores an answer of
// Capcom's: every answer comes from the running copy. Capcom's code runs under
// 0x027F (the hosted thread's word, docs/x87-control-word.md 2.2) and nothing
// here changes it. BOF3X_X2E_ONLY=<part of a name> runs the clones whose name
// holds it; BOF3X_X2E_ROUNDS the rounds a clone (8,000).
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "common/strto32.h"
#include "game/effect_2c_callees.h"
#include "game/effect_5a_callees.h"
#include "game/effect_gte.h"
#include "game/move_script_bytes.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace effect_x2e {
namespace {

namespace sh = scenario_harness;
using move_script::SetWord;
using U = std::uint32_t;

// effect_2c_fuzz.cpp's rows (tools/band_rows.py --group E2C, 2026-09-29)
constexpr sh::CallSite kCalls475390[] = {{0x14, 0x5A79A0}, {0x2C, 0x5A77C0}, {0x35, 0x461E50}, {0x3A, 0x494060},
                                         {0x49, 0x494110}, {0x58, 0x494110}, {0x77, 0x5A7A70}, {0x97, 0x4941E0},
                                         {0xBA, 0x4754A0}, {0xCA, 0x4941E0}, {0xEA, 0x4754A0}, {0xFD, 0x4755B0}};
constexpr sh::CallSite kCalls475F20[] = {{0x14, 0x494060}, {0x40, 0x494110}, {0x116, 0x5B9550}, {0x123, 0x5B93D2}, {0x13B, 0x5B93D2}};
constexpr sh::CallSite kCalls476A00[] = {{0x14, 0x5A79A0},  {0x2C, 0x5A77C0},  {0x35, 0x461E50},  {0x7B, 0x5B9550},
                                         {0x9C, 0x5B9550},  {0xAC, 0x5A75B0},  {0xB4, 0x5A7780},  {0x138, 0x461E50},
                                         {0x154, 0x5A7740}, {0x15C, 0x5A7780}, {0x191, 0x461E50}, {0x19D, 0x5A7740},
                                         {0x1A5, 0x5A7780}, {0x1E2, 0x461E50}};
// effect_5a_fuzz.cpp's row
constexpr sh::CallSite kCalls4FE920[] = {{0x2D, 0x4FEC20}, {0x37, 0x4FEAF0}, {0x47, 0x5A75D0}, {0x4F, 0x5A77A0},
                                         {0xCE, 0x5A8250}, {0xD4, 0x5A92E0}, {0x16C, 0x572A00}, {0x194, 0x572FA0}};
// effect_5c_fuzz.cpp's row
constexpr sh::CallSite kCalls5020C0[] = {{0x74, 0x5A75D0},  {0x7C, 0x5A77A0},  {0x84, 0x5A7780},  {0x8E, 0x5A7A00},  {0x16C, 0x5A85F0},
                                         {0x175, 0x5A9290}, {0x1E3, 0x461E50}, {0x253, 0x5A8250}, {0x28A, 0x5A75D0}, {0x292, 0x5A77A0},
                                         {0x30B, 0x5A92E0}, {0x313, 0x5A7780}, {0x381, 0x572FA0}};
// effect_5e_fuzz.cpp's row
constexpr sh::CallSite kCalls5073D0[] = {{0x4, 0x5A7B90},   {0x17, 0x5A77C0},  {0x20, 0x461E50},  {0x34, 0x5A8200},  {0x43, 0x5A8060},
                                         {0x52, 0x5A7FF0},  {0x66, 0x5A7D70},  {0x73, 0x5A8DE0},  {0x7D, 0x5A8E00},  {0x11D, 0x5A7610},
                                         {0x125, 0x5A7780}, {0x150, 0x5A84A0}, {0x162, 0x5A9130}, {0x1E1, 0x461E50}, {0x229, 0x5A77C0},
                                         {0x232, 0x461E50}, {0x23A, 0x5A7BC0}};

#define X2E_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X2E_CALLS(a) a, X2E_N(a)
#define X2E_FN(name) reinterpret_cast<const void*>(&::name)
constexpr sh::Shape kEf = sh::Shape::kEffect;
constexpr sh::Shape kCa = sh::Shape::kCall;
constexpr U kScr01 = sh::ArgAt(0, sh::Arg::kScratch) | sh::ArgAt(1, sh::Arg::kScratch);
// {name, base, size, calls, imms, tables, ours, ret_mask, calm, shape, pointers, state_span, sub_span, kind}
const sh::Clone kAll[] = {
    {"EffectKind3F_DrawBeam", 0x475390, 0x10D, X2E_CALLS(kCalls475390), nullptr, 0, nullptr, 0, X2E_FN(EffectKind3F_DrawBeam), 0, false, kCa, kScr01, 0, 0, 0x3F},
    {"EffectKind6B_Scatter", 0x475F20, 0x1B6, X2E_CALLS(kCalls475F20), nullptr, 0, nullptr, 0, X2E_FN(EffectKind6B_Scatter), 0, false, kEf, 0, 0, 0, 0x6B},
    {"EffectKind44_RingDraw", 0x476A00, 0x1F2, X2E_CALLS(kCalls476A00), nullptr, 0, nullptr, 0, X2E_FN(EffectKind44_RingDraw), 0, false, kCa, 0, 0, 0, 0x44},
    {"EffectKind18Sub08_Crash", 0x4FE920, 0x1C9, X2E_CALLS(kCalls4FE920), nullptr, 0, nullptr, 0, X2E_FN(EffectKind18Sub08_Crash), 0, false, kEf, 0, 0, 7, 0x18},
    {"EffectKind18Sub56_DrawRays", 0x5020C0, 0x3A9, X2E_CALLS(kCalls5020C0), nullptr, 0, nullptr, 0, X2E_FN(EffectKind18Sub56_DrawRays), 0, false, kCa, 0, 0, 0, 0x18},
    {"EffectKind18Sub24_DrawTrail", 0x5073D0, 0x244, X2E_CALLS(kCalls5073D0), nullptr, 0, nullptr, 0, X2E_FN(EffectKind18Sub24_DrawTrail), 0, false, kCa, 0, 0, 0, 0x18},
};
#undef X2E_FN
#undef X2E_CALLS
#undef X2E_N
enum : unsigned { kBeam, kScatter, kRing, kCrash, kRays, kTrail, kCount };
static_assert(kCount == sizeof kAll / sizeof kAll[0], "one enum entry a clone, in order");

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }
U Bits(float f) { U u; std::memcpy(&u, &f, 4); return u; }
void PutBits(U at, U b) { std::memcpy(P(at), &b, 4); }
template <typename... T> U PickOf(T... v) {
    const U values[] = {static_cast<U>(v)...};
    return sh::Pick(values, sizeof...(v));
}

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
    0x4F000000u, 0x4EFFFFFFu, 0x4F000001u, 0x4F800000u,                             // 2^31, 2^32
    0x3F000000u, 0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800000u, 0x3F800001u,   // 0.5, 1 and neighbours
};
enum Kind { kNan, kOddOne, kBig, kTiny, kSmallWhole, kNearWhole, kFraction, kBits, kKinds };
unsigned g_drawn[kKinds];

// One edge float (from the harness's Noise only: a stand-in may not draw from
// sh::Next / sh::Half, whose sequence the two passes do not share).
U Edge() {
    const U n = sh::Noise();
    const U m = sh::Noise();
    const U sign = m & 0x80000000u;
    static const Kind kOf[] = {kNan, kNan, kOddOne, kBig, kBig, kTiny, kSmallWhole, kSmallWhole, kNearWhole, kFraction, kBits};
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
    case kTiny: return sign | ((0x50u + (n >> 8) % 0x20u) << 23) | (m & 0x007FFFFFu);   // 2^-47 .. 2^-16
    case kSmallWhole: {   // -16..31, exact most of the time, a neighbour else
        const float f = static_cast<float>(static_cast<std::int32_t>((n >> 8) % 48u) - 16);
        const U b = Bits(f);
        if ((n >> 16) % 4 != 0) return b == 0 ? sign : b;
        return b == 0 ? (sign | 1u) : b + ((n >> 18) & 1 ? 1u : 0xFFFFFFFFu);
    }
    case kNearWhole: {   // a whole number or half of the screen's range and its neighbours
        const float f = static_cast<float>(static_cast<std::int32_t>((n >> 8) % 1200u) - 400) + ((n >> 20) & 1 ? 0.5f : 0.0f);
        const U b = Bits(f);
        const U step = static_cast<U>(static_cast<std::int32_t>((n >> 21) % 5) - 2);
        return b == 0 ? sign : b + step;
    }
    case kFraction: return (m & 0x807FFFFFu) | ((0x6Eu + (n >> 8) % 0x24u) << 23);   // 2^-17 .. 2^18
    default: return m ^ (n << 7);
    }
}
void FillEdges(U at, unsigned n) {
    if (!Writable(at, 4 * n)) return;
    for (unsigned i = 0; i < n; ++i) PutBits(at + 4 * i, Edge());
}
// An `out` pointer that is not a local of the caller's is compared by its
// value; a local's address differs between the copy and ours, so it is not.
void NoteOut(U out) {
    if (!OnStack(P(out), 4)) sh::Note(out);
}

// Gte_RotTransPers(vertex, sxy, p): the screen point two edge floats (Crash's
// and DrawRays' MapView_ScreenXY), the depth cue a dword of noise.
U FxRotTransPers(const U* a, U answer) {
    FillEdges(a[1], 2);
    if (Writable(a[2], 4)) PutBits(a[2], sh::Noise());
    return answer;
}
// Gte_RotTransPers3(v0, v1, v2, sxy0, sxy1, sxy2, p): three screen points, each
// two edge floats (DrawTrail's first two are the quad's near edge).
U FxRotTransPers3(const U* a, U answer) {
    for (unsigned i = 3; i < 6; ++i) FillEdges(a[i], 2);
    if (Writable(a[6], 4)) PutBits(a[6], sh::Noise());
    return answer;
}
// EffectGte_ProjectPoint(in, out): out's screen x, y and depth.
U FxProjectPoint(const U* a, U answer) {
    NoteOut(a[1]);
    FillEdges(a[1], 3);
    return answer;
}
// EffectGte_ProjectSize: out[0], out[1] (s16); small positive half the time,
// as a radius is (effect_2c_fuzz.cpp's).
U FxProjectSize(const U* a, U answer) {
    NoteOut(a[2]);
    if (Writable(a[2], 4)) {
        const U n = sh::Noise();
        PutBits(a[2], (n & 1) ? (n >> 1) : ((n >> 1) & 0x003F003Fu));
    }
    return answer;
}
// MapView_LinkPrimAt(x, z, dy, size): the packet cursor moves by size & 0xFF
// two times in three (effect_x2a_fuzz.cpp's).
U FxLink(const U* a, U answer) {
    if (sh::Noise() % 3 != 0) {
        unsigned char* const next = Gfx_PacketNext;
        const unsigned n = a[3] & 0xFF;
        if (sh::InRegions(next, n + 0x40)) Gfx_PacketNext = next + n;
    }
    return answer;
}

#define X2E_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr sh::Answer kG = sh::Answer::kGarbage, kPh = sh::Answer::kPhase;
constexpr U kW = 0xFFFFFFFFu, k16 = 0xFFFFu, k8 = 0xFFu;
const sh::Callee kCallees[] = {
    // the clones' own callees, by name, as their groups list them
    {X2E_OURS(EffectKind3F_DrawCap), 3, {0, k16, k16}, kG, 0, 0, {12}, nullptr, nullptr, true},
    {X2E_OURS(EffectKind3F_DrawBand), 6, {0, k16, k16, 0, k16, k16}, kG, 0, 0, {12, 0, 0, 12}, nullptr, nullptr, true},
    {X2E_OURS(EffectKind18Sub08_DrawTilted), 1, {kW}, kG, 0, 0},
    {X2E_OURS(EffectKind18Sub08_DrawFallen), 0, {}, kPh, 0, 0},
    // standard rows re-listed with the edge seeds: the vertex hashed (6 bytes),
    // a caller's local out hashed only
    {X2E_OURS(Gte_RotTransPers), 3, {kW, kW, 0}, kG, 0, 0, {6, 0, 0}, &FxRotTransPers, nullptr, true},
    {X2E_OURS(Gte_RotTransPers3), 7, {kW, kW, kW, kW, kW, kW, 0}, kG, 0, 0, {6, 6, 6, 0, 0, 0, 0}, &FxRotTransPers3, nullptr, true},
    {X2E_OURS(EffectGte_ProjectPoint), 2, {0, 0}, kG, 0, 0, {12, 0}, &FxProjectPoint, nullptr, true},
    {X2E_OURS(EffectGte_ProjectSize), 3, {0, 0, 0}, kG, 0, 0, {12, 4, 0}, &FxProjectSize, nullptr, true},
    // dy a signed byte to the real one, the size its low byte (effect_5a, 5c)
    {X2E_OURS(MapView_LinkPrimAt), 4, {kW, kW, k8, k8}, kG, 0, 0, {}, &FxLink, nullptr, true},
};
#undef X2E_OURS

// Beyond the standard effect regions (effect_2c_fuzz.cpp's): kind 0x6B's
// first 80 particles, the cells 0x67610C..0x6761C3 (the heights among them),
// kind 0x6B's rectangle words.
const sh::Region kRegions[] = {
    {effect_2c::at::kPixels.v, 80 * effect_2c::at::kPixelStride},
    {EffectKind40_ShardCursor_addr, 0xB8},
    {EffectKind6B_Frame_addr, 8},
};
constexpr unsigned kPixelsSeeded = 80;

// --- the seed ------------------------------------------------------------------------

float FloatOf(U b) { float f; std::memcpy(&f, &b, 4); return f; }

// Kind 0x6B's rectangle and heights (effect_2c_fuzz.cpp's SeedFrame and
// SeedHeights): w * h at most the 80 particles the regions hold.
void SeedFrame() {
    SetWord(P(EffectKind6B_Frame_addr), PickOf(0x30, 0, 0xFFF0, sh::Next() & 0x7F));
    SetWord(P(EffectKind6B_Frame_addr + 0x2), PickOf(0x36, 0, 0xFFFF, 0xFFF0, sh::Next() & 0x7F));
    U w = PickOf(0, 1, 2, 3, 5, 8, 10, 0x50, 1 + sh::Next() % 16);
    U h;
    if (w == 0x50)
        h = 1;
    else if (w > 0)
        h = PickOf(0, 1 + sh::Next() % (kPixelsSeeded / w));
    else
        h = PickOf(0, 1, 3);
    SetWord(P(EffectKind6B_Frame_addr + 0x4), w);
    SetWord(P(EffectKind6B_Frame_addr + 0x6), h);
}
void SeedHeights() {
    for (unsigned i = 0; i < effect_2c::at::kHeightCount; ++i)
        SetWord(P(EffectKind6B_Heights_addr + 2 * i), PickOf(0, 0, 0xF, 0x10, 0x11, 0x80, 0xFFFF, 0x8000, sh::Next() & 0x3FF, sh::Next()));
}

// Kind 0x44's ring: one of the eight cells on the shard records (effect_2c's
// RingAt), its shade, its 16 points' y and depth anything finite; then, three
// rounds in four, its points' x alternating A and B (every edge's pi + pj is
// A + B) and its centre +0x30 the float of (A + B) / 2 taken at 53 bits, or a
// neighbour of it - where a sum rounded to a float first would land on the
// other side of the centre:
//  - A = B = the largest float (the sum overflows a float, not 53 bits);
//  - A a moderate float, B tiny (the sum is inexact in a float);
//  - A and B any floats of exponents far apart, either sign.
U g_ring = 0;
void SeedRing() {
    g_ring = EffectKind30_Shards_addr + 0x40 * (sh::Next() % 8);
    unsigned char* const r = P(g_ring);
    r[0x23] = static_cast<unsigned char>(sh::Next());
    for (unsigned i = 0; i < 18; ++i) {
        unsigned char* const v = r + 0x24 + 12 * i;
        for (unsigned c = 0; c < 3; ++c) {
            const float f = static_cast<float>(static_cast<std::int32_t>(sh::Next() % 0x400u) - 0x100) / 2.0f;
            std::memcpy(v + 4 * c, &f, 4);
        }
    }
    if (sh::Next() % 4 == 0) return;
    U a, b;
    const U sign = (sh::Next() & 1) << 31;
    switch (sh::Next() % 3) {
    case 0: a = b = 0x7F7FFFFFu | sign; break;
    case 1:
        a = sign | ((0x7Fu + sh::Next() % 8u) << 23) | (sh::Next() % 4 == 0 ? 0u : sh::Next() & 0x007FFFFFu);
        b = (sh::Half() ? sign : sign ^ 0x80000000u) | ((0x7Fu - 25u - sh::Next() % 20u) << 23) | (sh::Next() & 0x007FFFFFu);
        break;
    default: {
        const U ea = 0x40u + sh::Next() % 0x80u;
        a = (sh::Next() & 0x80000000u) | (ea << 23) | (sh::Next() & 0x007FFFFFu);
        b = (sh::Next() & 0x80000000u) | ((ea - 24u - sh::Next() % 12u) << 23) | (sh::Next() & 0x007FFFFFu);
        break;
    }
    }
    if (sh::Half()) {
        const U t = a;
        a = b;
        b = t;
    }
    for (unsigned i = 0; i < 16; ++i) std::memcpy(r + 0x3C + 12 * i, (i & 1) ? &b : &a, 4);
    const float centre = static_cast<float>((static_cast<double>(FloatOf(a)) + static_cast<double>(FloatOf(b))) * 0.5);
    U c = Bits(centre);
    if (sh::Next() % 4 == 0 && (c & 0x7FFFFFFFu) != 0 && (c & 0x7F800000u) != 0x7F800000u) c += sh::Half() ? 1u : 0xFFFFFFFFu;
    std::memcpy(r + 0x30, &c, 4);
}

void Seed(unsigned k) {
    switch (k) {
    case kScatter:
        SeedFrame();
        SeedHeights();
        break;
    case kRing: SeedRing(); break;
    case kCrash:
        // +9 inside the tilt table for every record the disturbance may move
        // Sprite_Current to (effect_5a_fuzz.cpp's NineSpan for 0x4FE920)
        for (unsigned r = 0; r < sh::at::kEffectCount; ++r) sh::EffectRecord(r)[9] = static_cast<unsigned char>(sh::Next() % effect_5a::at::kCrash8Count);
        break;
    default: break;
    }
}

// DrawRays' level (effect_5c_fuzz.cpp's); DrawTrail's trail inside the
// polyline's 34 pairs, its angle and scale (effect_5e_fuzz.cpp's); the ring.
void Args(unsigned k, U* a) {
    switch (k) {
    case kRing: a[0] = g_ring; break;
    case kRays: a[0] = PickOf(0, 0x80, 0x7C, 1, 0xFFFFFFFCu, 0x40, 0xFFFFFF80u, sh::Next()); break;
    case kTrail:
        a[0] = PickOf(0, 4, 8, 0x1C, 0x1E, 0x1F, 0x20, sh::Next() % 33, sh::Next() % 33);
        a[1] = PickOf(0x1F, 0x1E, 0x21, 0x20, a[0] + 1, sh::Next() % 34, sh::Next() % 34);
        a[2] = PickOf(0xE00, 0x1A00, 0, 0xC00, sh::Next());
        a[3] = PickOf(0x18, 0x10, sh::Next());
        break;
    default: break;
    }
}

}  // namespace

// Called from InjectAll before effect_2c's self-test, so before any of the six
// functions is injected (effect_2c, effect_5a, effect_5e and effect_5c inject
// theirs after their own self-tests).
void SelfTest() {
    static sh::Clone chosen[kCount];
    static unsigned index[kCount];
    const char* const only = std::getenv("BOF3X_X2E_ONLY");
    unsigned n = 0;
    for (unsigned k = 0; k < kCount; ++k)
        if (!only || !*only || std::strstr(kAll[k].name, only)) {
            index[n] = k;
            chosen[n++] = kAll[k];
        }
    if (n == 0) bof3::Fatal("effect_x2e: BOF3X_X2E_ONLY=%s names no clone", only);
    static unsigned* s_index = index;
    const char* const rounds = std::getenv("BOF3X_X2E_ROUNDS");
    static const std::uint8_t kKinds[] = {0x18, 0x3F, 0x44, 0x6B};
    sh::Group g = {"effect_x2e", chosen, n, kCallees, sizeof kCallees / sizeof kCallees[0], nullptr, 0,
                   kRegions, sizeof kRegions / sizeof kRegions[0], [](unsigned k) { Seed(s_index[k]); }, nullptr,
                   rounds && *rounds ? static_cast<unsigned>(bof3::StrToUL32(rounds, nullptr, 0)) : 8000u};
    g.args = [](unsigned k, U* a) { Args(s_index[k], a); };
    g.effect = true;
    g.kinds = kKinds;
    g.n_kinds = sizeof kKinds;
    sh::Run(g);
    bof3::Log("shadow      effect_x2e seeds drawn: NaN %u, odd %u, 2^24..2^31 %u, tiny %u, small whole %u, near whole %u, "
              "fraction %u, random bits %u",
              g_drawn[kNan], g_drawn[kOddOne], g_drawn[kBig], g_drawn[kTiny], g_drawn[kSmallWhole], g_drawn[kNearWhole],
              g_drawn[kFraction], g_drawn[kBits]);
}

}  // namespace effect_x2e
