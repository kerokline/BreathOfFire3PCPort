// BOF3X_SHADOW=magic_x3f: the edge seeds of the x87 round's wave X3, unit
// X3-f (the hand-written _ftol copies), for three functions that take a screen
// float a projection wrote through `fld dword; call _ftol` (0x5B9550) and keep
// its low word:
//
//   KaiserMote_UpdateScreenXY 0x4E68B0 (magic_s30's) - Gte_RotTransPers into a
//     TILE_1 at Gfx_PacketNext, x and y to the mote's +0x20 / +0x22;
//   BattleActor_UpdateScreenXY 0x4FBD10 (battle_items') - the same, to
//     Sprite_Current's +0x2E / +0x30;
//   Sprite_ProjectA 0x57B860 (field_frame's) - Gte_StoreScreenXY into a local,
//     to the sprite's +0x2E / +0x30, then the cull and the draw list.
//
// Their groups write screen floats of a few sizes and the values _ftol answers
// 0 for (NaN, past 2^63), but none of 2^31..2^39: there _ftol keeps the low
// bits of a 64-bit truncation and an int32 conversion answers 0x80000000, so
// no group could tell the two apart. The projections here write X2-e's edge
// classes (effect_x2e_fuzz.cpp) and that one: NaNs quiet and signalling of
// both signs with any payload, zeros, denormals, infinities, the largest
// floats, 2^24..2^31 and 2^31..2^40 with any low bits, tiny floats, whole
// numbers, halves and their neighbours, fractions, random bits.
//
// Through the spell round's shared harness (magic_harness.h). Ours reaches its
// callees by MH_CALL (KaiserMote_UpdateScreenXY) or through a seam of
// pointers (battle_items::g, field_frame::g): while the group runs, those
// seams point at functions here that call through MH_CALL, so the copy and
// ours meet the same recorders; they are put back after. Sprite_ProjectA's
// band (DIV-0041, field_frame::g_band_fill) is held at 0 columns, the
// original's screen. Nothing below stores an answer of Capcom's. Capcom's code
// runs under 0x027F (docs/x87-control-word.md 2.2) and nothing here changes it.
#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/battle_items_callees.h"
#include "game/field_frame.h"
#include "game/field_frame_callees.h"
#include "game/magic_harness.h"
#include "hook/log.h"

namespace magic_x3f {
namespace {

namespace mh = magic_harness;
using U = std::uint32_t;

// capstone, 2026-12-05: the three functions' calls out (offsets of the E8);
// every jump inside. The first two as magic_s30 and battle_items list them,
// the third as field_frame does.
constexpr mh::CallSite kCallsTile[] = {{0x43, 0x5A7750}, {0x5B, 0x5A8250}, {0x64, 0x5A9110}, {0x6E, 0x5B9550}, {0x80, 0x5B9550}};
constexpr mh::CallSite kCalls57B860[] = {{0xB5, 0x589770}, {0xF7, 0x5A8E30}, {0xFC, 0x5A8E90}, {0x106, 0x5A90B0},
                                         {0x115, 0x5A94B0}, {0x12D, 0x5B9550}, {0x14D, 0x5B9550}};
#define MH_N(a) static_cast<int>(sizeof a / sizeof a[0])
const mh::Clone kClones[] = {
    {"KaiserMote_UpdateScreenXY", 0x4E68B0, 0x95, kCallsTile, MH_N(kCallsTile), nullptr, 0, nullptr, 0, reinterpret_cast<const void*>(&::KaiserMote_UpdateScreenXY)},
    {"BattleActor_UpdateScreenXY", 0x4FBD10, 0x95, kCallsTile, MH_N(kCallsTile), nullptr, 0, nullptr, 0, reinterpret_cast<const void*>(&::BattleActor_UpdateScreenXY)},
    {"Sprite_ProjectA", 0x57B860, 0x1FA, kCalls57B860, MH_N(kCalls57B860), nullptr, 0, nullptr, 0, reinterpret_cast<const void*>(&::Sprite_ProjectA)},
};
#undef MH_N
enum : unsigned { kKaiser, kActor, kProjectA, kCount };
static_assert(kCount == sizeof kClones / sizeof kClones[0], "one enum entry a clone, in order");

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
U Bits(float f) { U u; std::memcpy(&u, &f, 4); return u; }

// --- the edge floats (X2-e's classes, from the recorders' stream only) ---------------

const U kOdd[] = {
    0x00000000u, 0x00000001u, 0x007FFFFFu, 0x00800000u, 0x7F7FFFFFu, 0x7F7FFFFEu,   // zero, denormals, FLT_MIN, FLT_MAX
    0x7F800000u,                                                                    // infinity
    0x4B800000u, 0x4B7FFFFFu, 0x4B800001u, 0x47000000u, 0x46FFFFFEu, 0x477FFF00u,   // 2^24, 32768, 65535 and neighbours
    0x4F000000u, 0x4EFFFFFFu, 0x4F000001u, 0x4F800000u, 0x4F800001u,                // 2^31, 2^32 and neighbours
    0x5F000000u, 0x5EFFFFFFu, 0x5F000001u,                                          // 2^63 and neighbours
    0x3F000000u, 0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800000u, 0x3F800001u,   // 0.5, 1 and neighbours
};
enum Kind { kNan, kOddOne, kBig, kHuge, kTiny, kNearWhole, kFraction, kBits, kKinds };
unsigned g_drawn[kKinds];

U Edge() {
    const U n = mh::Noise();
    const U m = mh::Noise();
    const U sign = m & 0x80000000u;
    static const Kind kOf[] = {kNan, kOddOne, kBig, kHuge, kHuge, kTiny, kNearWhole, kNearWhole, kFraction, kBits};
    const Kind k = kOf[n % (sizeof kOf / sizeof kOf[0])];
    ++g_drawn[k];
    switch (k) {
    case kNan: {
        U payload = m & 0x003FFFFFu;
        if ((n >> 8) & 1) payload |= 0x00400000u;
        if (payload == 0) payload = 1;
        return sign | 0x7F800000u | payload;
    }
    case kOddOne: return sign | kOdd[(n >> 8) % (sizeof kOdd / sizeof kOdd[0])];
    case kBig: return sign | ((0x97u + (n >> 8) % 8u) << 23) | (m & 0x007FFFFFu);   // 2^24 .. 2^31
    case kHuge: return sign | ((0x9Eu + (n >> 8) % 9u) << 23) | (m & 0x007FFFFFu);  // 2^31 .. 2^40
    case kTiny: return sign | ((0x50u + (n >> 8) % 0x20u) << 23) | (m & 0x007FFFFFu);   // 2^-47 .. 2^-16
    case kNearWhole: {   // a whole number or half on the screen or about the cull, or of 2^16..2^30, and its neighbours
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
void PutEdges(U at, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        const U b = Edge();
        std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(at + 4 * i)), &b, 4);
    }
}

// The projections: the screen point two edge floats where the real one writes
// it (the packet's +8 for Gte_RotTransPers, the caller's local for
// Gte_StoreScreenXY); the depth outputs a dword of noise.
U RtpEffect(const U* a, U answer) {
    PutEdges(a[1], 2);
    return answer;
}
U StoreXYEffect(const U* a, U answer) {
    PutEdges(a[0], 2);
    return answer;
}
U DepthEffect(const U* a, U answer) {
    mh::FillBytes(reinterpret_cast<void*>(static_cast<std::uintptr_t>(a[0])), 4);
    return answer;
}

#define X3F_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr U kAll = 0xFFFFFFFFu;
constexpr mh::Answer kG = mh::Answer::kGarbage;
const mh::Callee kCallees[] = {
    {X3F_OURS(Gpu_SetTile1), 1, {kAll}, kG, 0, 0},
    // the vertex a local of the caller's: its three words hashed (ours writes
    // a fourth, DIV-0023); the depth and flag outputs locals, masked off
    {X3F_OURS(Gte_RotTransPers), 4, {0, kAll, 0, 0}, kG, 0, 0, {6}, &RtpEffect},
    {X3F_OURS(Gte_StoreDepthF), 1, {kAll}, kG, 0, 0, {}, &DepthEffect},
    {X3F_OURS(Sprite_InheritDrawKey), 0, {}, kG, 0, 0},
    {X3F_OURS(Gte_LoadVertex), 1, {0}, kG, 0, 0, {6}},
    {X3F_OURS(Gte_Rtps), 0, {}, kG, 0, 0},
    {X3F_OURS(Gte_StoreScreenXY), 1, {0}, kG, 0, 0, {}, &StoreXYEffect},
    {X3F_OURS(Gte_StoreDepthQuarter), 1, {kAll}, kG, 0, 0, {}, &DepthEffect},
    // the CRT's _ftol: the copy keeps it; ours converts in C++
    {"_ftol", 0x5B9550, 0x5B9550, 0, {}, mh::Answer::kThrough, 0, 0},
};
#undef X3F_OURS

// --- the seams, through the harness while the group runs ---------------------------

void __cdecl Tile1(unsigned char* p) { MH_CALL(::Gpu_SetTile1)(p); }
std::int32_t __cdecl Rtp(const short* v, float* sxy, std::int32_t* depth, std::int32_t* flag) {
    using Fn = std::int32_t (__cdecl*)(const short*, float*, std::int32_t*, std::int32_t*);
    return MH_CALL(reinterpret_cast<Fn>(reinterpret_cast<void*>(&::Gte_RotTransPers)))(v, sxy, depth, flag);
}
void __cdecl DepthF(float* out) { MH_CALL(::Gte_StoreDepthF)(out); }
void __cdecl InheritKey() { MH_CALL(::Sprite_InheritDrawKey)(); }
void __cdecl LoadVertex(const std::uint32_t* v) { MH_CALL(::Gte_LoadVertex)(v); }
void __cdecl Rtps() { MH_CALL(::Gte_Rtps)(); }
void __cdecl StoreXY(std::uint32_t* out) { MH_CALL(::Gte_StoreScreenXY)(out); }
void __cdecl StoreDepth(std::int32_t* out) { MH_CALL(::Gte_StoreDepthQuarter)(out); }

// --- the state ----------------------------------------------------------------------

constexpr U kMoteStride = 0x2C;   // magic_s30_fuzz.cpp's
constexpr unsigned kMotes = 48;
alignas(16) unsigned char g_packets[0x100];
unsigned char* PacketAt(unsigned k) { return g_packets + (k & 3) * 0x40; }
unsigned char* Mote(unsigned i) { return mh::Mem(KaiserMote_Pool_addr + (i % kMotes) * kMoteStride); }

const mh::Region kRegions[] = {
    {Gfx_PacketNext_addr, 4},
    {Key(g_packets), sizeof g_packets},
    {KaiserMote_Pool_addr, kMotes * kMoteStride + 4},   // KaiserMote_Pool and KaiserMote_Current
    {Sprite_DrawList_addr, 0x28 * 4},
    {Sprite_DrawListCount_addr, 1},
    {Draw_OtSlot_addr, 1},
    {Draw_SortOnX_addr, 1},
    {MapView_Origin_addr, 4},
};

void Seed(unsigned k) {
    mh::SetPointer(Gfx_PacketNext_addr, PacketAt(mh::Next()));
    switch (k) {
    case kKaiser: mh::SetPointer(KaiserMote_Current_addr, Mote(mh::Next())); break;
    case kProjectA:
        // every task slot the disturbance may make current points at a
        // record of the harness's from +0x54 (bytes 1 and 3 read: the key's
        // adjust, the margins' row, the inherit test)
        for (unsigned s = 0; s < 4; ++s) mh::SetPointer(Key(mh::TaskAt(s) + 0x54), mh::SpriteRecord(mh::Next()));
        if (mh::Often()) mh::Mem(Draw_OtSlot_addr)[0] = 4;
        mh::Mem(Sprite_DrawListCount_addr)[0] = static_cast<unsigned char>(mh::Next() % 4 ? mh::Next() % 0x28 : 0x26 + mh::Next() % 4);
        break;
    default: break;
    }
}

}  // namespace

// Called from InjectAll before battle_items' self-test and before
// MagicFx4_Inject, KaiserRing_Inject and EventCond_Inject bind the three.
void SelfTest() {
    const battle_items::Callees items = battle_items::g;
    const field_frame::CalleesFieldFrame frame = field_frame::g;
    const int band = field_frame::g_band_fill;
    battle_items::g.set_tile1 = &Tile1;
    battle_items::g.rtp = &Rtp;
    battle_items::g.store_depth = &DepthF;
    field_frame::g.inherit_key = &InheritKey;
    field_frame::g.load_vertex = &LoadVertex;
    field_frame::g.rtps = &Rtps;
    field_frame::g.store_xy = &StoreXY;
    field_frame::g.store_depth = &StoreDepth;
    field_frame::g_band_fill = 0;
    const mh::Group group = {
        "magic_x3f", kClones, sizeof kClones / sizeof kClones[0], kCallees, sizeof kCallees / sizeof kCallees[0],
        nullptr, 0, kRegions, sizeof kRegions / sizeof kRegions[0], &Seed, nullptr, 8000,
    };
    mh::Run(group);
    battle_items::g = items;
    field_frame::g = frame;
    field_frame::g_band_fill = band;
    bof3::Log("shadow      magic_x3f seeds drawn: NaN %u, odd %u, 2^24..2^31 %u, 2^31..2^40 %u, tiny %u, near whole %u, "
              "fraction %u, random bits %u",
              g_drawn[kNan], g_drawn[kOddOne], g_drawn[kBig], g_drawn[kHuge], g_drawn[kTiny], g_drawn[kNearWhole],
              g_drawn[kFraction], g_drawn[kBits]);
}

}  // namespace magic_x3f
