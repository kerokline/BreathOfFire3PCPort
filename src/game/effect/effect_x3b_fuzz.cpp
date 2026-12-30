// BOF3X_SHADOW=effect_x3b: the edge seeds of the x87 round's wave X3, unit X3-b
// (analysis/x87_round_x3_brief.md): nine functions whose `long double` or
// hand-written _ftol wave X3 rewrites, at the edges their groups do not seed.
// Their groups fill the floats a projection writes with fractions of
// 2^-17..2^18 (effect_5d, effect_6c), screen whole numbers (effect_2f) or small
// floats (rest_3g), so a wrong rewrite that differs only past 2^24, at a NaN's
// sign or payload, at an _ftol edge or where float and 53-bit arithmetic part
// would pass them:
//
//   Screen_TriangleWinding 0x4941B0 - (c.y - b.y)(b.x - a.x) - (b.y - a.y)(c.x
//     - b.x) at 53 bits into _ftol: products that cancel, results at and about
//     +-2^31, +-2^32, +-2^63 and halves;
//   EffectKind18Sub18_DrawRing 0x5047A0 - dx + SX and dy + SY + 8.0f stored;
//   EffectKind18Sub1C_Draw 0x5052D0, EffectKind18Sub1D_Draw 0x5057D0 - SX - h,
//     h + SX (h any int: the rise is any word);
//   EffectKind18Sub14_DrawTiles 0x505BF0 - (SX - h) + 2h at 53 bits;
//   EffectKind53_Beam 0x47D650 - x -+ 8.0f, y against 240.0f, _ftol of
//     (+9 & 0x15) + y (its low byte kept);
//   EffectKind18Sub5B_DrawPart 0x5140C0 - (c + offset x) + SX and n + offset x
//     * 512.0f at 53 bits into _ftol;
//   EffectKind18Sub44_Follow 0x510C90 - _ftol of the screen y;
//   EffectKind5E_DrawPanel 0x47FBE0 - fild / fstp of the panel box's corners,
//     the box (0x654888, four words) any words: rest_3e leaves it as the game
//     has it, so its sums never pass 16 bits there.
//
// Through the scenario harness in effect mode, as effect_5d, effect_2f,
// effect_6c and rest_3g run them (their clone rows and the seeds those
// functions need are copied here), with the projection re-listed so the floats
// it writes are edges: NaNs quiet and signalling of both signs with any
// payload, zeros, denormals, infinities, the largest floats, floats of
// 2^24..2^33 with any low bits, tiny floats, whole numbers, halves and their
// neighbours, fractions and random bits. Nothing below stores an answer of
// Capcom's: every answer comes from the running copy. Capcom's code runs under
// 0x027F (the hosted thread's word, docs/x87-control-word.md 2.2) and nothing
// here changes it. BOF3X_X3B_ONLY=<part of a name> runs the clones whose name
// holds it; BOF3X_X3B_ROUNDS the rounds a clone (8,000).
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "common/strto32.h"
#include "game/effect_2f_callees.h"
#include "game/effect_5d_callees.h"
#include "game/effect_6c_callees.h"
#include "game/move_script_bytes.h"
#include "game/rest_3e.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace effect_x3b {
namespace {

namespace sh = scenario_harness;
using move_script::Long;
using move_script::SetLong;
using move_script::SetWord;
using U = std::uint32_t;

// rest_3g_fuzz.cpp's row
constexpr sh::CallSite kCalls4941B0[] = {{0x26, 0x5B9550}};
// effect_5d_fuzz.cpp's rows
constexpr sh::CallSite kCalls5047A0[] = {{0x2E, 0x5720C0}, {0x65, 0x5A8250}, {0x7C, 0x5A77C0}, {0x92, 0x572FA0}, {0xB8, 0x5A7750},
                                         {0xC0, 0x5A7780}, {0xC9, 0x5A9110}, {0xD4, 0x5A7A00}, {0xF1, 0x5A7A50}, {0x145, 0x572FA0}};
constexpr sh::CallSite kCalls5052D0[] = {{0x86, 0x5A75D0}, {0x8E, 0x5A77A0}, {0xD5, 0x5A8250}, {0xDB, 0x5A92E0}, {0x166, 0x572A00}, {0x17C, 0x572FA0}};
constexpr sh::CallSite kCalls5057D0[] = {{0x86, 0x5A75D0}, {0x8E, 0x5A77A0}, {0xEE, 0x5A8250}, {0xF4, 0x5A92E0}, {0x17F, 0x572A00}, {0x199, 0x572FA0}};
constexpr sh::CallSite kCalls505BF0[] = {{0xAD, 0x5A8250}, {0xE2, 0x5A75D0}, {0xEA, 0x5A77A0}, {0x163, 0x5A92E0}, {0x16B, 0x5A7780}, {0x1CD, 0x572FA0}};
// effect_2f_fuzz.cpp's row
constexpr sh::CallSite kCalls47D650[] = {{0x68, 0x47D8B0},  {0x74, 0x5A75D0},  {0x82, 0x578EB0},  {0xE3, 0x5A8250},  {0xEC, 0x5A92E0},
                                         {0x145, 0x5A79E0}, {0x15B, 0x5A79A0}, {0x1A6, 0x5B9550}, {0x1CF, 0x5B9550}, {0x1D9, 0x5A77A0},
                                         {0x219, 0x5A7780}, {0x22E, 0x572FA0}, {0x242, 0x47D8B0}};
// effect_6c_fuzz.cpp's rows
constexpr sh::CallSite kCalls5140C0[] = {{0x45, 0x5A75D0},  {0x4D, 0x5A77A0},  {0xB0, 0x5B9550},  {0xCF, 0x5B9550},
                                         {0xF4, 0x5B9550},  {0x139, 0x5A85F0}, {0x13F, 0x5A9290}, {0x14B, 0x572A00},
                                         {0x16D, 0x5B9550}, {0x180, 0x572FA0}};
constexpr sh::CallSite kCalls510C90[] = {{0x14, 0x589330}, {0x33, 0x5893A0},  {0xF3, 0x5A8250},  {0x131, 0x5B9550},
                                         {0x146, 0x5B9550}, {0x173, 0x5B9550}, {0x1B4, 0x5A77C0}, {0x1BD, 0x461E50},
                                         {0x1C9, 0x5A7740}, {0x1D1, 0x5A7780}, {0x1F8, 0x5A9110}, {0x201, 0x461E50}};
// rest_3e_fuzz.cpp's row
constexpr sh::CallSite kCalls47FBE0[] = {{0x29, 0x57CF60}, {0x35, 0x5A75D0}, {0x48, 0x5A79A0}, {0x58, 0x5A79E0}, {0x188, 0x461E50}};

#define X3B_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X3B_CALLS(a) a, X3B_N(a)
#define X3B_FN(name) reinterpret_cast<const void*>(&::name)
constexpr sh::Shape kEf = sh::Shape::kEffect;
constexpr sh::Shape kCa = sh::Shape::kCall;
constexpr U kWhole = 0xFFFFFFFFu;
constexpr U kScr012 = sh::ArgAt(0, sh::Arg::kScratch) | sh::ArgAt(1, sh::Arg::kScratch) | sh::ArgAt(2, sh::Arg::kScratch);
// {name, base, size, calls, imms, tables, ours, ret_mask, calm, shape, pointers, state_span, sub_span, kind}
const sh::Clone kAll[] = {
    {"Screen_TriangleWinding", 0x4941B0, 0x2B, X3B_CALLS(kCalls4941B0), nullptr, 0, nullptr, 0, X3B_FN(Screen_TriangleWinding), kWhole, false, kCa, kScr012, 0, 0, 0x18},
    {"EffectKind18Sub18_DrawRing", 0x5047A0, 0x15F, X3B_CALLS(kCalls5047A0), nullptr, 0, nullptr, 0, X3B_FN(EffectKind18Sub18_DrawRing), 0, false, kCa, 0, 0, 0, 0x18},
    {"EffectKind18Sub1C_Draw", 0x5052D0, 0x1A7, X3B_CALLS(kCalls5052D0), nullptr, 0, nullptr, 0, X3B_FN(EffectKind18Sub1C_Draw), 0, false, kCa, 0, 0, 0, 0x18},
    {"EffectKind18Sub1D_Draw", 0x5057D0, 0x1C4, X3B_CALLS(kCalls5057D0), nullptr, 0, nullptr, 0, X3B_FN(EffectKind18Sub1D_Draw), 0, false, kCa, 0, 0, 0, 0x18},
    {"EffectKind18Sub14_DrawTiles", 0x505BF0, 0x22A, X3B_CALLS(kCalls505BF0), nullptr, 0, nullptr, 0, X3B_FN(EffectKind18Sub14_DrawTiles), 0, false, kCa, 0, 0, 0, 0x18},
    {"EffectKind53_Beam", 0x47D650, 0x251, X3B_CALLS(kCalls47D650), nullptr, 0, nullptr, 0, X3B_FN(EffectKind53_Beam), 0, false, kEf, 0, 0, 0, 0x53},
    {"EffectKind18Sub5B_DrawPart", 0x5140C0, 0x1AC, X3B_CALLS(kCalls5140C0), nullptr, 0, nullptr, 0, X3B_FN(EffectKind18Sub5B_DrawPart), 0, false, kCa, 0, 0, 0, 0x18},
    {"EffectKind18Sub44_Follow", 0x510C90, 0x215, X3B_CALLS(kCalls510C90), nullptr, 0, nullptr, 0, X3B_FN(EffectKind18Sub44_Follow), 0, false, kEf, 0, 0, 0, 0x18},
    {"EffectKind5E_DrawPanel", 0x47FBE0, 0x193, X3B_CALLS(kCalls47FBE0), nullptr, 0, nullptr, 0, X3B_FN(EffectKind5E_DrawPanel), 0, false, kEf, 0, 0, 0, 0x5E},
};
#undef X3B_FN
#undef X3B_CALLS
#undef X3B_N
enum : unsigned { kWinding, kRing, k1CDraw, k1DDraw, kTiles, kBeam, kPart, kFollow, kPanel, kCount };
static_assert(kCount == sizeof kAll / sizeof kAll[0], "one enum entry a clone, in order");

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }
U Bits(float f) { U u; std::memcpy(&u, &f, 4); return u; }
float FloatOf(U b) { float f; std::memcpy(&f, &b, 4); return f; }
void PutBits(unsigned char* p, U b) { std::memcpy(p, &b, 4); }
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
    0x4B800000u, 0x4B7FFFFFu, 0x4B800001u, 0x4C000000u, 0x4C000001u,                // 2^24 and neighbours, 2^25
    0x4F000000u, 0x4EFFFFFFu, 0x4F000001u, 0x4F800000u, 0x4F7FFFFFu, 0x4F800001u,   // 2^31, 2^32 and neighbours
    0x5F000000u, 0x5EFFFFFFu, 0x5F000001u,                                          // 2^63 and neighbours
    0x3F000000u, 0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800000u, 0x3F800001u,   // 0.5, 1 and neighbours
    0x43700000u, 0x436FFFFFu, 0x43700001u,                                          // 240.0f and neighbours (the beam's bound)
};
enum Kind { kNan, kOddOne, kBig, kTiny, kSmallWhole, kNearWhole, kFraction, kBits, kKinds };
unsigned g_drawn[kKinds];

// One edge float from the harness's Noise only (a stand-in may not draw from
// sh::Next / sh::Half, whose sequence the two passes do not share).
U Edge() {
    const U n = sh::Noise();
    const U m = sh::Noise();
    const U sign = m & 0x80000000u;
    static const Kind kOf[] = {kNan, kNan, kOddOne, kOddOne, kBig, kBig, kTiny, kSmallWhole, kNearWhole, kNearWhole, kFraction, kBits};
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
    case kBig: return sign | ((0x97u + (n >> 8) % 10u) << 23) | (m & 0x007FFFFFu);   // 2^24 .. 2^33, any low bits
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
    for (unsigned i = 0; i < n; ++i) PutBits(P(at + 4 * i), Edge());
}

// Gte_RotTransPers(vertex, sxy, p): the screen point two edge floats, the
// depth-cue word noise; the answer (EffectKind53_Beam's depth, its shade and
// link) at and about 0x1E0 and 0x220 half the time (effect_2f_fuzz.cpp's).
U FxRotTransPers(const U* a, U answer) {
    FillEdges(a[1], 2);
    if (Writable(a[2], 4)) PutBits(P(a[2]), sh::Noise());
    const U n = sh::Noise();
    const U near[] = {0x1DF, 0x1E0, 0x1E1, 0x1FF, 0x21F, 0x220, 0x221, 0x7FFFFFFF, 0x80000000u, 0};
    if (n % 2 == 0) return near[(n >> 1) % 10];
    return answer;
}
// Gte_RotTransPers4: four screen points of two edge floats, the depth-cue word.
U FxRotTransPers4(const U* a, U answer) {
    for (unsigned i = 4; i < 8; ++i) FillEdges(a[i], 2);
    if (Writable(a[8], 4)) PutBits(P(a[8]), sh::Noise());
    return answer;
}
// The harness's packet buffer (scenario_harness.cpp g_packets, 0x800 bytes).
constexpr unsigned kPacketsSize = 0x800;
// MapView_LinkPrimAt: the cursor += size & 0xFF two times in three, inside the
// packet buffer; dy's low byte only (effect_5d_fuzz.cpp's, effect_6c_fuzz.cpp's).
U FxLink(const U* a, U answer) {
    if (sh::Noise() % 3 != 0) {
        unsigned char* const next = Gfx_PacketNext;
        const unsigned n = a[3] & 0xFF;
        if (next >= sh::Packets() && next + n + 0x40 <= sh::Packets() + kPacketsSize) Gfx_PacketNext = next + n;
    }
    return answer;
}
// AreaMap_Elevation: half the time one of four heights (effect_5d_fuzz.cpp's).
U FxElevation(const U*, U answer) {
    static const U kHeights[] = {0, 1, 0xFFFF, 0x100};
    if (answer % 2 == 0) return (answer & 0xFFFF0000u) | kHeights[(answer >> 8) % 4];
    return answer;
}

#define X3B_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr sh::Answer kG = sh::Answer::kGarbage;
constexpr U kW = 0xFFFFFFFFu, k16 = 0xFFFFu, k8 = 0xFFu;
const sh::Callee kCallees[] = {
    // the beam's own callee, by name (effect_2f_fuzz.cpp's row)
    {X3B_OURS(EffectKind53_TexWindow), 4, {k16, k16, k16, k16}, kG, 0, 0},
    // standard rows re-listed with the edge seeds: the vertex hashed (6 bytes),
    // the outs' addresses not compared (a caller's local in some, the packet
    // in others)
    {X3B_OURS(Gte_RotTransPers), 3, {0, 0, 0}, kG, 0, 0, {6, 0, 0}, &FxRotTransPers, nullptr, true},
    {X3B_OURS(Gte_RotTransPers4), 9, {0, 0, 0, 0, 0, 0, 0, 0, 0}, kG, 0, 0, {6, 6, 6, 6, 0, 0, 0, 0, 0}, &FxRotTransPers4, nullptr, true},
    {X3B_OURS(MapView_LinkPrimAt), 4, {kW, kW, k8, k8}, kG, 0, 0, {}, &FxLink, nullptr, true},
    {X3B_OURS(AreaMap_Elevation), 2, {kW, kW}, kG, 0, 0, {}, &FxElevation},
};
#undef X3B_OURS

// Beyond the standard effect regions: the sprite draw list
// EffectKind18Sub44_Follow appends to (effect_6c_fuzz.cpp's), and the panel box
// EffectKind5E_DrawPanel reads (x, y, w, h: four words).
const sh::Region kRegions[] = {
    {Sprite_DrawList_addr, 4 * effect_6c::at::kDrawListRoom},
    {Rest3e_PanelBox_addr, 8},
};

// --- the seed ------------------------------------------------------------------------

// An edge float from the seed's own stream (sh::Next: the seed runs once a
// round, before both passes, so it may).
U SeedEdge() {
    const U n = sh::Next();
    const U sign = (n >> 31) << 31;
    switch (n % 6) {
    case 0: return sign | kOdd[(n >> 8) % (sizeof kOdd / sizeof kOdd[0])];
    case 1: return sign | 0x7F800000u | ((n >> 3) & 0x007FFFFFu) | 1u;                    // a NaN, either kind
    case 2: return sign | ((0x97u + (n >> 3) % 10u) << 23) | (sh::Next() & 0x007FFFFFu);   // 2^24 .. 2^33
    case 3: return Bits(static_cast<float>(static_cast<std::int32_t>((n >> 3) % 2000u) - 1000) / 2.0f);   // halves
    case 4: return (sh::Next() & 0x807FFFFFu) | ((0x6Eu + (n >> 3) % 0x24u) << 23);          // fractions
    default: return sh::Next();
    }
}

// Screen_TriangleWinding's three points (two floats each, in the scratch the
// clone's arguments point at): a quarter of the time edge floats; a quarter
// three points that are nearly collinear (b - a and c - b nearly parallel, so
// the two products cancel and their rounding shows); a quarter a product aimed
// at an _ftol edge (b - a along x, c - b along y: the answer is one product,
// x * y, aimed at +-2^31, +-2^32, +-2^63, a half or a whole number, the y a
// float neighbour of target / x); a quarter small floats (rest_3g's).
void SeedWinding() {
    float* const a = reinterpret_cast<float*>(sh::Scratch(0));
    float* const b = reinterpret_cast<float*>(sh::Scratch(1));
    float* const c = reinterpret_cast<float*>(sh::Scratch(2));
    switch (sh::Next() % 4) {
    case 0: {
        float* const p[] = {a, b, c};
        for (float* q : p) {
            PutBits(reinterpret_cast<unsigned char*>(q), SeedEdge());
            PutBits(reinterpret_cast<unsigned char*>(q + 1), SeedEdge());
        }
        break;
    }
    case 1: {
        const float ax = FloatOf(SeedEdge()), ay = FloatOf(SeedEdge());
        const float dx = FloatOf((sh::Next() & 0x807FFFFFu) | ((0x70u + sh::Next() % 0x30u) << 23));
        const float dy = FloatOf((sh::Next() & 0x807FFFFFu) | ((0x70u + sh::Next() % 0x30u) << 23));
        const float k = static_cast<float>(1 + sh::Next() % 4);
        a[0] = ax;
        a[1] = ay;
        b[0] = ax + dx;
        b[1] = ay + dy;
        c[0] = b[0] + k * dx;
        c[1] = b[1] + k * dy;
        // one coordinate a float step or two off the line
        U* const w = reinterpret_cast<U*>(sh::Half() ? &c[0] : &c[1]);
        *w += static_cast<U>(static_cast<std::int32_t>(sh::Next() % 5) - 2);
        break;
    }
    case 2: {
        static const double kTargets[] = {2147483648.0, -2147483648.0, 2147483647.0, 2147483647.5, -2147483648.5,
                                          4294967296.0, -4294967296.0, 9223372036854775808.0, -9223372036854775808.0,
                                          0.5, -0.5, 1.0, -1.0, 1.5, 65535.5, -65536.5, 0.0};
        const double t = kTargets[sh::Next() % (sizeof kTargets / sizeof kTargets[0])];
        const float x = FloatOf(((0x7Fu + sh::Next() % 0x20u) << 23) | (sh::Next() & 0x807FFFFFu));
        float y = static_cast<float>(t / static_cast<double>(x));
        U yb = Bits(y);
        if ((yb & 0x7FFFFFFFu) != 0) yb += static_cast<U>(static_cast<std::int32_t>(sh::Next() % 5) - 2);
        y = FloatOf(yb);
        const float ax = static_cast<float>(static_cast<std::int32_t>(sh::Next() % 64) - 32);
        const float ay = static_cast<float>(static_cast<std::int32_t>(sh::Next() % 64) - 32);
        a[0] = ax;
        a[1] = ay;
        b[0] = ax + x;   // b - a = (x, 0) when the sum is exact
        b[1] = ay;
        c[0] = b[0];     // c - b = (0, y)
        c[1] = ay + y;
        if (sh::Half()) {   // the other orientation: b - a = (0, -y), c - b = (x, 0)
            b[0] = ax;
            b[1] = ay - y;
            c[0] = ax + x;
            c[1] = b[1];
        }
        break;
    }
    default: {
        float* const p[] = {a, b, c};
        for (float* q : p)
            for (unsigned i = 0; i < 2; ++i) {
                const U n = sh::Next();
                q[i] = static_cast<float>(static_cast<int>(n % 0x800) - 0x400) / static_cast<float>(1u << ((n >> 11) % 4));
            }
        if (sh::Next() % 4 == 0) std::memcpy(c, b, 8);
        break;
    }
    }
}

void Seed(unsigned k) {
    unsigned char* const s = Sprite_Current;
    switch (k) {
    case kWinding: SeedWinding(); break;
    case kTiles:
        // the place word +0x36 below sub-kind 0x14's two places on every record
        // the disturbance may move Sprite_Current to (effect_5d_fuzz.cpp's Records)
        for (unsigned r = 0; r < sh::at::kEffectCount; ++r)
            SetWord(sh::EffectRecord(r) + 0x36, sh::Next() % effect_5d::at::kSub14Count);
        break;
    case kBeam:
        // the extra sprite +0x18 names: its +9 zero or not, its +0x14's sign
        // (effect_2f_fuzz.cpp's)
        SetLong(s + 0x18, static_cast<std::int32_t>(sh::Next() % effect_2f::at::kExtras));
        if (sh::Half()) sh::Mem(Sprite_ObjectsExtra_addr + effect_2f::at::kSpriteStride * (Long(s + 0x18) & 3) + 9)[0] = 0;
        SetLong(sh::Mem(Sprite_ObjectsExtra_addr + effect_2f::at::kSpriteStride * (Long(s + 0x18) & 3) + 0x14),
                static_cast<std::int32_t>(PickOf(0, 1, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFF, sh::Next())));
        // the record's +9 (its & 0x15 added to y before _ftol): each bit, often
        s[9] = static_cast<unsigned char>(PickOf(0x15, 0x01, 0x10, 0x14, 0, sh::Next()));
        break;
    case kPart:
        // the two offsets the states set before the call: edge floats
        PutBits(sh::Mem(Effect6c_OffsetX_addr), SeedEdge());
        PutBits(sh::Mem(Effect6c_OffsetY_addr), SeedEdge());
        break;
    case kFollow:
        // the leader in state 3 (Sprite_ScriptTick), moving or not, the record
        // on its animation or not (effect_6c_fuzz.cpp's)
        if (sh::Half()) sh::Mem(Party_Members_addr + 0x2)[0] = 3;
        if (sh::Half()) SetLong(sh::Mem(Party_Members_addr + 0x14), 0);
        if (sh::Half()) s[0x4B] = sh::Mem(Party_Members_addr + 0x4b)[0];
        break;
    case kPanel: {
        // the box's four words: the edges of 16 bits, so x + w and y + h pass
        // them; w and h as the dock's legend reads them while it is on (its
        // Fatal else)
        unsigned char* const box = sh::Mem(Rest3e_PanelBox_addr);
        for (unsigned i = 0; i < 4; ++i) SetWord(box + 2 * i, PickOf(0, 1, 0x7FFF, 0x8000, 0xFFFF, 0x40, 0x28, sh::Next()));
        if (rest_3e::dock::g_on) {
            SetWord(box + 4, 0x40);
            SetWord(box + 6, 0x28);
        }
        break;
    }
    default: break;
    }
}

// The helpers' arguments: the ring's radius, the columns' rise any word but 8
// (their divisor 8 - rise; past it the original faults), the tiles' shade, the
// part below its three.
void Args(unsigned k, U* a) {
    switch (k) {
    case kRing: a[0] = PickOf(0, 1, 7, 0xF, 0x10, 0x7FFF, 0xFFFFFFFFu, sh::Next()); break;
    case k1CDraw:
    case k1DDraw: {
        U v = PickOf(0, 1, 2, 7, 9, 0x3F, 0x1001, 0x3FFFFFF, 0x7FFFFFFF, 0x80000001u, 0xFFFFFFFFu, sh::Next());
        if (v == 8) v = 9;
        a[0] = v;
        break;
    }
    case kTiles:
        a[0] = PickOf(0x80, 0, 1, 0x7F, 0xFFFFFF81u, sh::Next());
        a[1] = 0;
        break;
    case kPart: a[0] = sh::Next() % 3; break;
    default: break;
    }
}

}  // namespace

// Called from InjectAll beside effect_x2e's, so before any of the nine
// functions is injected (effect_2f, effect_5d, effect_6c, rest_3e and rest_3g
// inject theirs after their own self-tests).
void SelfTest() {
    static sh::Clone chosen[kCount];
    static unsigned index[kCount];
    const char* const only = std::getenv("BOF3X_X3B_ONLY");
    unsigned n = 0;
    for (unsigned k = 0; k < kCount; ++k)
        if (!only || !*only || std::strstr(kAll[k].name, only)) {
            index[n] = k;
            chosen[n++] = kAll[k];
        }
    if (n == 0) bof3::Fatal("effect_x3b: BOF3X_X3B_ONLY=%s names no clone", only);
    static unsigned* s_index = index;
    const char* const rounds = std::getenv("BOF3X_X3B_ROUNDS");
    static const std::uint8_t kKinds[] = {0x18, 0x53, 0x5E};
    sh::Group g = {"effect_x3b", chosen, n, kCallees, sizeof kCallees / sizeof kCallees[0], nullptr, 0,
                   kRegions, sizeof kRegions / sizeof kRegions[0], [](unsigned k) { Seed(s_index[k]); }, nullptr,
                   rounds && *rounds ? static_cast<unsigned>(bof3::StrToUL32(rounds, nullptr, 0)) : 8000u};
    g.args = [](unsigned k, U* a) { Args(s_index[k], a); };
    g.effect = true;
    g.kinds = kKinds;
    g.n_kinds = sizeof kKinds;
    sh::Run(g);
    bof3::Log("shadow      effect_x3b seeds drawn: NaN %u, odd %u, 2^24..2^33 %u, tiny %u, small whole %u, near whole %u, "
              "fraction %u, random bits %u",
              g_drawn[kNan], g_drawn[kOddOne], g_drawn[kBig], g_drawn[kTiny], g_drawn[kSmallWhole], g_drawn[kNearWhole],
              g_drawn[kFraction], g_drawn[kBits]);
}

}  // namespace effect_x3b
