// BOF3X_SHADOW=x87_x3a: the edge seeds of the x87 round's wave X3, unit X3-a
// (analysis/x87_round_x3_brief.md): four of the six functions whose x87
// blocks the unit rewrites, run again with the floats their x87 reads made
// edges, where their own groups fill them with small whole numbers or with
// random bits that seldom land on an edge:
//
//   Mode11_ObjectDraw 0x536F10 (field_e2: Gte_RotTransPers' screen point is
//     a small whole number there) - _ftol of the screen x and y, whose low
//     word feeds `fild; fst; fadd` and a `fild qword` of a zero-extended
//     dword: floats of 2^31..2^40 and near 2^63 (an int32 truncation keeps
//     another low word), NaNs, halves and near-integers;
//   EyeBeamSpark_DrawDisc 0x4EAD40 (magic_s32: the centre is random bits) -
//     `fild; fadd dword [centre]` and `fld; fst; fst; fstp` of the depth: a
//     signalling NaN at the centre in many rounds, not one in five hundred;
//   Area148_DrawBeam 0x422B50 (area_w3g: the projected vertices random bits
//     half the time) - `fld; fsub; call _ftol` of the two ends' differences
//     and _ftol of each end: an end a whole number against a tiny other end
//     (the subtraction rounds to nearest under the game's word before _ftol
//     truncates, D445's case), ends of 2^24..2^40 against fractions (a
//     float subtraction rounds elsewhere), NaNs;
//   Area40_DrawGrid 0x405ED0 (area_w1a: DrawItems random bits) - eight
//     `fld; fstp` copies a cell: a signalling NaN among them in most rounds.
//
// Through each function's own harness (the scenario harness in field mode,
// magic_harness, area_harness), with its clone row, callees and seeds copied
// from its group (field_e2_fuzz.cpp, magic_s32_fuzz.cpp, area_w3g_fuzz.cpp,
// area_w1a_fuzz.cpp) and the stand-ins that write the floats re-listed.
// Nothing below stores an answer of Capcom's: every answer comes from the
// running copy. Capcom's code runs under 0x027F (the hosted thread's word,
// docs/x87-control-word.md 2.2) and nothing here changes it.
//
// The other two functions of the unit are seeded by their own groups:
// Area189_LeaderProject's copy reads MapView_ScreenXY + 4, which area_w4e's
// projection sets to a signalling NaN in a quarter of its rounds
// (area_w4e_fuzz.cpp's ProjectEffect); WorldMap_DrawNeedle's corners are
// world_map's seed floats or random bits (world_map_fuzz.cpp's MixFloat).
// BOF3X_X3A_ROUNDS sets the rounds a clone (6,000).
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "common/strto32.h"
#include "game/area_harness.h"
#include "game/area_w1a_callees.h"
#include "game/area_w3g_callees.h"
#include "game/magic_harness.h"
#include "game/move_script_bytes.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace x87_x3a {
namespace {

using U = std::uint32_t;
using move_script::SetLong;
using move_script::SetWord;

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }
U Bits(float f) {
    U u;
    std::memcpy(&u, &f, 4);
    return u;
}
void PutBits(unsigned char* at, U b) { std::memcpy(at, &b, 4); }
constexpr U kAll = 0xFFFFFFFFu, kU8 = 0xFFu, kU16 = 0xFFFFu;
#define X3A_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X3A_COUNT(a) static_cast<unsigned>(sizeof a / sizeof a[0])

unsigned Rounds() {
    const char* const r = std::getenv("BOF3X_X3A_ROUNDS");
    return r && *r ? static_cast<unsigned>(bof3::StrToUL32(r, nullptr, 0)) : 6000u;
}

// --- the edge floats ------------------------------------------------------------------

// Each class's bits, a sign bit OR'ed on where the draw says so.
const U kOdd[] = {
    0x00000000u, 0x00000001u, 0x007FFFFFu, 0x00800000u, 0x7F7FFFFFu, 0x7F7FFFFEu,   // zero, denormals, FLT_MIN, FLT_MAX
    0x7F800000u,                                                                    // infinity
    0x4B800000u, 0x4B7FFFFFu, 0x4B800001u, 0x4C000000u, 0x4C000001u,                // 2^24 and neighbours, 2^25
    0x4F000000u, 0x4EFFFFFFu, 0x4F000001u, 0x4F800000u, 0x4F800001u,                // 2^31, 2^32
    0x5EFFFFFFu, 0x5F000000u, 0x5F000001u, 0x5F800000u,                             // 2^63 and neighbours, 2^64
    0x3F000000u, 0x3EFFFFFFu, 0x3F000001u, 0x3F7FFFFFu, 0x3F800000u, 0x3F800001u,   // 0.5, 1 and neighbours
};
enum Kind { kNan, kOddOne, kBig, kHuge, kTiny, kSmallWhole, kNearWhole, kFraction, kBits, kKinds };
unsigned g_drawn[kKinds];

// One edge float from two stream words (a stand-in's from its harness's Noise
// only; a seed's from Next).
U Edge(U n, U m) {
    const U sign = m & 0x80000000u;
    static const Kind kOf[] = {kNan, kNan, kOddOne, kBig, kHuge, kHuge, kTiny, kSmallWhole, kSmallWhole, kNearWhole, kFraction, kBits};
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
    case kHuge: {   // 2^31 .. 2^40 (an int32 truncation keeps another low word), or 2^62 .. 2^64
        const U e = (n >> 8) % 4 == 0 ? 0xBDu + (n >> 10) % 2u : 0x9Eu + (n >> 10) % 10u;
        return sign | (e << 23) | (m & 0x007FFFFFu);
    }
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

// ======================================================================================
// Mode11_ObjectDraw 0x536F10, the scenario harness in field mode (field_e2's row)
// ======================================================================================
namespace sh = scenario_harness;

// field_e2_fuzz.cpp's row (tools/band_rows.py --group FE2 --clones, 2026-09-29)
constexpr sh::CallSite kCalls536F10[] = {{0x70, 0x5A8250},  {0x82, 0x5B9550},  {0x95, 0x5B9550},  {0xAB, 0x5A75D0},  {0xB1, 0x5A92E0},
                                         {0x19B, 0x572FA0}, {0x1A7, 0x461E50}, {0x1AF, 0x5A7B90}, {0x209, 0x5A8200}, {0x218, 0x5A8060},
                                         {0x22C, 0x5A7D70}, {0x236, 0x5A8DE0}, {0x240, 0x5A8E00}, {0x250, 0x5A77C0}, {0x271, 0x572FA0},
                                         {0x27D, 0x461E50}, {0x2C2, 0x5A7A50}, {0x2D4, 0x5A7A00}, {0x2F3, 0x5A7A50}, {0x305, 0x5A7A00},
                                         {0x324, 0x5A75F0}, {0x32C, 0x5A7780}, {0x356, 0x5A84A0}, {0x35C, 0x5A9310}, {0x399, 0x572FA0},
                                         {0x3A5, 0x461E50}, {0x3BB, 0x5A7BC0}};
const sh::Clone kMode11[] = {
    {"Mode11_ObjectDraw", 0x536F10, 0x3C8, kCalls536F10, X3A_N(kCalls536F10), nullptr, 0, nullptr, 0,
     reinterpret_cast<const void*>(&::Mode11_ObjectDraw), 0, false, sh::Shape::kState},
};

// What a stand-in may write: the regions or the calling thread's stack.
bool OnStack(const void* p, unsigned n) {
    std::uint32_t base;
    __asm__("movl %%fs:4, %0" : "=r"(base));
    const auto here = Key(&base), at = Key(p);
    return at > here && at + n > at && at + n <= base;
}
bool ShWritable(U at, unsigned n) { return sh::InRegions(P(at), n) || OnStack(P(at), n); }
void ShFill(U at, unsigned n) {
    if (ShWritable(at, n)) sh::FillBytes(P(at), n);
}
void ShEdges(U at, unsigned n) {
    if (!ShWritable(at, 4 * n)) return;
    for (unsigned i = 0; i < n; ++i) {
        const U a = sh::Noise();
        PutBits(P(at + 4 * i), Edge(a, sh::Noise()));
    }
}
// Gte_RotTransPers: the screen point two edge floats (the _ftol inputs), the
// depth a dword of noise.
U ShRtp(const U* a, U answer) {
    ShEdges(a[1], 2);
    ShFill(a[2], 4);
    return answer;
}
// field_e2's other GTE stand-ins (its FxRt, FxRotMatrix, FxMul, FxSetTrans,
// FxRtp3) and its FxCommit.
U ShRt(const U* a, U answer) {
    ShFill(a[1], 12);
    return answer;
}
U ShRotMatrix(const U* a, U) {
    ShFill(a[1], 18);
    return a[1];
}
U ShMul(const U* a, U) {
    ShFill(a[2], 18);
    return a[2];
}
U ShSetTrans(const U* a, U answer) {
    const U t = a[0] + 0x14;
    if (ShWritable(t, 12)) sh::NoteBytes(P(t), 12);
    return answer;
}
U ShRtp3(const U* a, U answer) {
    for (unsigned i = 3; i < 6; ++i) ShEdges(a[i], 2);
    ShFill(a[6], 4);
    return answer;
}
U ShCommit(const U* a, U answer) {
    unsigned char* const next = sh::Pointer(Gfx_PacketNext_addr);
    unsigned char* const base = sh::Packets();
    const unsigned size = a[1] & 0xFF;
    if (next >= base && next + size + 0x80 <= base + 0x800) sh::SetPointer(Gfx_PacketNext_addr, next + size);
    return answer;
}
#define X3A_SH(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr sh::Answer kShG = sh::Answer::kGarbage;
const sh::Callee kShCallees[] = {
    {X3A_SH(Gfx_CommitPrim), 2, {kU8, kU8}, kShG, 0, 0, {}, &ShCommit},
    {X3A_SH(Gte_RotTransPers), 3, {0, 0, 0}, kShG, 0, 0, {6, 0, 0}, &ShRtp, nullptr, true},
    {X3A_SH(Gte_RotTrans), 2, {0, 0}, kShG, 0, 0, {6, 0}, &ShRt, nullptr, true},
    {X3A_SH(Gte_RotMatrix), 2, {0, 0}, kShG, 0, 0, {6, 0}, &ShRotMatrix, nullptr, true},
    {X3A_SH(Gte_MulMatrix0), 3, {kAll, 0, 0}, kShG, 0, 0, {18, 18, 0}, &ShMul, nullptr, true},
    {X3A_SH(Gte_SetRotMatrix), 1, {0}, kShG, 0, 0, {18}, nullptr, nullptr, true},
    {X3A_SH(Gte_SetTransMatrix), 1, {0}, kShG, 0, 0, {}, &ShSetTrans, nullptr, true},
    {X3A_SH(Gte_RotTransPers3), 7, {kAll, kAll, kAll, kAll, kAll, kAll, 0}, kShG, 0, 0, {8, 8, 8, 0, 0, 0, 0}, &ShRtp3, nullptr, true},
};
#undef X3A_SH
// field_e2's: the mode-11 object and Prim_VertexScratch's three SVECTORs.
const sh::Region kShRegions[] = {
    {FieldEvent_Object905DA0_addr, 0xA4},
    {Prim_VertexScratch_addr, 0x18},
};
// The object's flags byte: bit 6 (no draw) clear seven rounds in eight.
void ShSeed(unsigned) {
    unsigned char* const o = sh::Mem(FieldEvent_Object905DA0_addr);
    if (sh::Next() % 8 != 0) o[0] = static_cast<unsigned char>(o[0] & ~0x40u);
}

void RunMode11() {
    sh::Group g = {"x87_x3a", kMode11, X3A_COUNT(kMode11), kShCallees, X3A_COUNT(kShCallees), nullptr, 0,
                   kShRegions, X3A_COUNT(kShRegions), &ShSeed, nullptr, Rounds()};
    g.field = true;
    g.chapter = 6;
    sh::Run(g);
}

// ======================================================================================
// EyeBeamSpark_DrawDisc 0x4EAD40, magic_harness (magic_s32's row)
// ======================================================================================
namespace mh = magic_harness;

// magic_s32_fuzz.cpp's row
constexpr mh::CallSite kCalls4EAD40[] = {{0x29, 0x5A75F0}, {0x31, 0x5A7780}, {0x42, 0x5A7A50}, {0x5B, 0x5A7A00},
                                         {0x7F, 0x5A7A50}, {0x98, 0x5A7A00}, {0xEA, 0x461E50}};
const mh::Clone kDisc[] = {
    {"EyeBeamSpark_DrawDisc", 0x4EAD40, 0x122, kCalls4EAD40, X3A_N(kCalls4EAD40), nullptr, 0, nullptr, 0,
     reinterpret_cast<const void*>(&::EyeBeamSpark_DrawDisc)},
};

// magic_s32's packet buffer and its Advance: the primitive at Gfx_PacketNext
// into the log, then Gfx_PacketNext on by its size, kept in the buffer's middle.
constexpr unsigned kPrimBytes = 0x2000;
constexpr unsigned kPrimMargin = 0x100;
alignas(16) unsigned char g_prims[kPrimBytes];
unsigned char* PrimAt(unsigned k) { return g_prims + kPrimMargin + 4 * (k % 64); }
// The projected centre handed to the disc: two floats and a depth.
alignas(4) unsigned char g_centre[12];

U MhCommit(const U* a, U answer) {
    mh::NoteBytes(Gfx_PacketNext, a[1] & 0xFF);
    unsigned char* p = Gfx_PacketNext + (a[1] & 0xFF);
    if (p < g_prims + kPrimMargin || p + kPrimMargin > g_prims + kPrimBytes) p = g_prims + kPrimMargin + (a[1] & 0x3C);
    Gfx_PacketNext = p;
    return answer;
}
#define X3A_MH(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr mh::Answer kMhG = mh::Answer::kGarbage;
const mh::Callee kMhCallees[] = {
    {X3A_MH(Math_Sin), 1, {kAll}, kMhG, 0, 0},
    {X3A_MH(Math_Cos), 1, {kAll}, kMhG, 0, 0},
    {X3A_MH(Gfx_CommitPrim), 2, {kAll, kAll}, kMhG, 0, 0, {}, &MhCommit},
    {X3A_MH(Gpu_SetSemiTrans), 2, {kAll, kAll}, kMhG, 0, 0},
    {X3A_MH(Gpu_SetPolyG3), 1, {kAll}, kMhG, 0, 0},
};
#undef X3A_MH
mh::Region g_mh_regions[] = {
    {Gfx_PacketNext_addr, 4},
    {0, kPrimBytes},           // g_prims (set at start-up)
    {0, sizeof g_centre},      // g_centre (set at start-up)
};

// The centre's x, y and depth edge floats; the radius small, a word's ends, or
// any word; the two shades any bytes.
void MhSeed(unsigned) {
    Gfx_PacketNext = PrimAt(mh::Next());
    for (unsigned i = 0; i < 3; ++i) {
        const U n = mh::Next();
        PutBits(g_centre + 4 * i, Edge(n, mh::Next()));
    }
}
void MhArgs(unsigned, U* a) {
    a[0] = Key(g_centre);
    a[1] = mh::Often() ? MH_PICK(0, 1, 0x10, 0x40, 0x7FFF, 0x8000, 0xFFFF, 0x12345) + (mh::Next() & 0xFFFF0000u) : mh::Next();
}

void RunDisc() {
    g_mh_regions[1].at = Key(g_prims);
    g_mh_regions[2].at = Key(g_centre);
    mh::Group g = {"x87_x3a", kDisc, X3A_COUNT(kDisc), kMhCallees, X3A_COUNT(kMhCallees), nullptr, 0,
                   g_mh_regions, X3A_COUNT(g_mh_regions), &MhSeed, nullptr, Rounds()};
    g.args = &MhArgs;
    mh::Run(g);
}

// ======================================================================================
// Area148_DrawBeam 0x422B50 and Area40_DrawGrid 0x405ED0, area_harness (area_w3g's
// and area_w1a's rows)
// ======================================================================================
namespace ah = area_harness;

// area_w3g_fuzz.cpp's row (tools/area_rows.py --unit AREA148 --clones)
constexpr ah::CallSite kCalls422B50[] = {{0x17, 0x57C140}, {0x38, 0x5A79A0}, {0x50, 0x5A77C0}, {0x66, 0x572FA0}, {0x6B, 0x494060},
                                         {0x77, 0x5A7650}, {0x7F, 0x5A7780}, {0x8D, 0x494110}, {0x9B, 0x494110}, {0xF3, 0x572FA0},
                                         {0xFC, 0x5B9550}, {0x115, 0x5B9550}, {0x126, 0x5A7A70}, {0x14A, 0x4941E0}, {0x170, 0x4941E0},
                                         {0x192, 0x5B9550}, {0x19A, 0x5B9550}, {0x1A0, 0x422FF0}, {0x1B4, 0x5B9550}, {0x1BC, 0x5B9550},
                                         {0x1D1, 0x5B9550}, {0x1D9, 0x5B9550}, {0x1DF, 0x422D90}, {0x1F4, 0x5A79A0}, {0x20C, 0x5A77C0},
                                         {0x222, 0x572FA0}};
// area_w1a_fuzz.cpp's row
constexpr ah::CallSite kCalls405ED0[] = {{0x4A, 0x536700}, {0x64, 0x572ED0}, {0x7D, 0x5A75B0}, {0x85, 0x5A7780}, {0x192, 0x572FA0}};
const ah::Clone kArea[] = {
    {"Area148_DrawBeam", 0x422B50, 0x232, kCalls422B50, X3A_N(kCalls422B50), nullptr, 0, nullptr, 0,
     reinterpret_cast<const void*>(&::Area148_DrawBeam), 0, false, ah::Shape::kCallee},
    {"Area40_DrawGrid", 0x405ED0, 0x1E4, kCalls405ED0, X3A_N(kCalls405ED0), nullptr, 0, nullptr, 0,
     reinterpret_cast<const void*>(&::Area40_DrawGrid), 0, false, ah::Shape::kCallee},
};
enum : unsigned { kDrawBeam, kDrawGrid };

// area_w3g's packet buffer: every primitive a draw builds is at
// Gfx_PacketNext, which the link stand-in moves on (kept with room for the
// band's second quad and the grid's quad).
constexpr unsigned kPacketBytes = 0x300, kPacketRoom = 0xA0;
alignas(16) unsigned char g_packets[kPacketBytes];
bool InPackets(U p, unsigned n) { return p >= Key(g_packets) && p + n <= Key(g_packets) + kPacketBytes; }
void Scribble(U at, unsigned n) {
    if (!InPackets(at, n)) return;
    for (unsigned i = 0; i < n; i += 4) SetLong(P(at + i), static_cast<std::int32_t>(ah::Noise()));
}
void SetPacketNext(U offset) { Gfx_PacketNext = g_packets + (offset % 0x40) * 4; }
U LinkEffect(const U* a, U answer) {
    const U size = a[3] & 0xFF;
    const U at = Key(Gfx_PacketNext);
    if (InPackets(at, size)) {
        ah::NoteBytes(Gfx_PacketNext, size);
        SetLong(Gfx_PacketNext, static_cast<std::int32_t>(ah::Noise()));
    }
    const U next = at + size;
    if (!InPackets(next, kPacketRoom)) SetPacketNext(ah::Noise());
    else Gfx_PacketNext = P(next);
    return answer;
}
U PolyEffect(const U* a, U answer) {
    Scribble(a[0], 0x44);
    return answer;
}
U DrawModeEffect(const U* a, U answer) {
    Scribble(a[0], 0xC);
    return answer;
}
U SemiEffect(const U* a, U answer) {
    if (InPackets(a[0], 8)) P(a[0])[7] = static_cast<unsigned char>(a[1] ? P(a[0])[7] | 2 : P(a[0])[7] & 0xFD);
    return answer;
}
// 0x494110 writes the projected vertex (two floats and a depth) at its second
// argument: three edge floats.
U ProjectEffect(const U* a, U answer) {
    if (!InPackets(a[1], 12)) return answer;
    for (unsigned c = 0; c < 3; ++c) {
        const U n = ah::Noise();
        PutBits(P(a[1] + 4 * c), Edge(n, ah::Noise()));
    }
    return answer;
}
// 0x4941E0 writes two shorts (the screen size) at its third argument (area_w3g's).
U SizeEffect(const U* a, U answer) {
    const U n = ah::Noise();
    unsigned char* const out = P(a[2]);
    const U lo = n & 1 ? (n >> 4) & 0xFFFF : (n >> 4) % 0x60;
    SetWord(out, lo);
    SetWord(out + 2, (n >> 20) & 0xFFFF);
    return answer;
}
// AreaMap_ByteAt: the grid's lit byte 0x50 three times in four; MapView_ItemAt:
// no item a third of the time, else item 1..3 (area_w1a's).
U ByteAtEffect(const U*, U answer) { return (answer & 0xFFFFFF00u) | (ah::Noise() % 4 ? 0x50u : (answer >> 8) & 0xFF); }
U ItemEffect(const U*, U answer) { return answer % 3 == 0 ? 0u : 1 + (answer >> 4) % 3; }

#define X3A_AH(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr ah::Answer kAhG = ah::Answer::kGarbage;
const ah::Callee kAhCallees[] = {
    // area_w3g's beam rows
    {X3A_AH(Area148_DrawBeamFan), 4, {kU16, kU16, kU16, kU16}, kAhG, 0, 0},
    {X3A_AH(Area148_DrawBeamBand), 8, {kU16, kU16, kU16, kU16, kU16, kU16, kU16, kU16}, kAhG, 0, 0},
    {X3A_AH(Math_Ratan2), 2, {kAll, kAll}, kAhG, 0, 0},
    {"Ftol_5B9550", 0x5B9550, 0x5B9550, 0, {}, ah::Answer::kThrough, 0, 0},
    {"SetMapCamera_494060", area_w3g::kSetMapCamera.v, area_w3g::kSetMapCamera.v, 0, {}, kAhG, 0, 0},
    {"ProjectPoint_494110", area_w3g::kProjectPoint.v, area_w3g::kProjectPoint.v, 2, {kAll, kAll}, kAhG, 0, 0, {12}, &ProjectEffect, nullptr},
    {"ScreenSize_4941E0", area_w3g::kScreenSize.v, area_w3g::kScreenSize.v, 3, {kAll, 0, 0}, kAhG, 0, 0, {12, 4}, &SizeEffect, nullptr},
    {X3A_AH(MapView_LinkPrimAt), 4, {kAll, kAll, kAll, kAll}, kAhG, 0, 0, {}, &LinkEffect, nullptr},
    {X3A_AH(Gpu_SetDrawMode), 5, {kAll, kAll, kAll, kAll, kAll}, kAhG, 0, 0, {}, &DrawModeEffect, nullptr},
    {X3A_AH(Gpu_SetLineF2), 1, {kAll}, kAhG, 0, 0, {}, &PolyEffect, nullptr},
    {X3A_AH(Gpu_SetPolyF4), 1, {kAll}, kAhG, 0, 0, {}, &PolyEffect, nullptr},
    {X3A_AH(Gpu_SetSemiTrans), 2, {kAll, kAll}, kAhG, 0, 0, {}, &SemiEffect, nullptr},
    // area_w1a's grid rows
    {X3A_AH(AreaMap_ByteAt), 2, {kU16, kU16}, kAhG, 0, 0, {}, &ByteAtEffect},
    {X3A_AH(MapView_ItemAt), 2, {kAll, kAll}, kAhG, 0, 0, {}, &ItemEffect},
};
#undef X3A_AH
ah::Region g_ah_regions[] = {
    {Draw_PassFlags_addr, 1},
    {Gfx_PacketNext_addr, 4},
    {0, kPacketBytes},                                   // g_packets (set at start-up)
    {DrawItems_addr, 8 * area_w1a::at::kDrawItemStride},   // DrawItems' first eight halves
};
constexpr unsigned kRegPackets = 2;

void AhSeed(unsigned k) {
    SetPacketNext(ah::Next());
    if (k == kDrawBeam) {
        // area_w3g's: the draw flags most often set, the frame's low bits
        Draw_PassFlags = static_cast<unsigned char>(ah::Often() ? AH_PICK(1, 0x1F, 4, 0x80) : ah::Next());
        if (ah::Half()) Frame_Counter = AH_PICK(0, 1, 2, 3, 0xFFFFFFFFu);
        return;
    }
    // the grid: every float of DrawItems' eight halves an edge
    unsigned char* const items = ah::Mem(DrawItems_addr);
    for (unsigned i = 0; i < 8 * area_w1a::at::kDrawItemStride; i += 4) {
        const U n = ah::Next();
        PutBits(items + i, Edge(n, ah::Next()));
    }
}
// The beam from the running object's +0x34 to its +0x18 (area_w3g's ArgsBeam).
void AhArgs(unsigned k, U* a) {
    if (k != kDrawBeam) return;
    a[0] = Key(Sprite_Current + 0x34);
    a[1] = Key(Sprite_Current + 0x18);
}
void AhSettle() {
    if (!InPackets(Key(Gfx_PacketNext), kPacketRoom)) SetPacketNext(0);
}

void RunArea() {
    g_ah_regions[kRegPackets].at = Key(g_packets);
    ah::Group g{"x87_x3a", kArea, X3A_COUNT(kArea), kAhCallees, X3A_COUNT(kAhCallees), nullptr, 0,
                g_ah_regions, X3A_COUNT(g_ah_regions), &AhSeed, nullptr, Rounds()};
    g.settle = &AhSettle;
    g.args = &AhArgs;
    g.area = 40;
    ah::Run(g);
}

#undef X3A_COUNT
#undef X3A_N

}  // namespace

// Called from InjectAll before field_e2's, magic_s32's, area_w1a's and
// area_w3g's self-tests, so before any of the four functions is injected
// (each group injects its functions after its own self-test).
void SelfTest() {
    RunMode11();
    RunDisc();
    RunArea();
    bof3::Log("shadow      x87_x3a seeds drawn: NaN %u, odd %u, 2^24..2^31 %u, 2^31..2^40 or 2^62..2^64 %u, tiny %u, "
              "small whole %u, near whole %u, fraction %u, random bits %u",
              g_drawn[kNan], g_drawn[kOddOne], g_drawn[kBig], g_drawn[kHuge], g_drawn[kTiny], g_drawn[kSmallWhole],
              g_drawn[kNearWhole], g_drawn[kFraction], g_drawn[kBits]);
}

}  // namespace x87_x3a
