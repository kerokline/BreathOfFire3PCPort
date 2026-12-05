// BOF3X_SHADOW=d3d_x87: the x87 edge seeds of the Direct3D draw handlers (the
// x87 round, wave X1, unit X1-d; docs/x87-yield-round.md sections 2 and 8).
//
// d3d.cpp's x87 blocks are C++ (its x87op core): `double` arithmetic in
// Capcom's order, one rounding at each float store, and the x87's NaN choice
// made from the bits. The groups that fuzz the handlers (d3d_draw, d3d_rest,
// sprt_draw, battle_draw, field_misc) draw their floats from a table whose
// NaNs cannot tell the x87's choice from SSE2's: of two NaN operands the x87
// returns the larger significand (the positive one of two equal ones), or the
// stack's quiet NaN against a signalling one in memory, where SSE2 returns
// the first operand. Their scales are NaN about once in 1,300 rounds. This
// group runs the six handlers of d3d_draw (every shape of the core: fmul,
// fdiv, the copy, fadd, fsubr, fsub, fidiv, and the fild forms) against
// byte-copies of Capcom's under the game's word 0x027F, with operands drawn
// from: NaNs of both kinds, both signs and small, large and equal payloads;
// both infinities, both zeros, denormals and the extremes; floats near one
// another, whose sum or product rounds differently in float and in double;
// and random bits. The scales are drawn from the same set.
//
// Per round: the state seeded; Capcom's copy, then ours from the same state;
// the log of calls, the vertices each DrawPrimitive was handed, the vertex
// block, the primitive and the return value compared. The stand-ins record
// and hand back the colour pair; the order of reads and calls is d3d_draw's
// to fuzz, not this group's.
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/d3d_draw_callees.h"
#include "game/d3d_fuzz.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace d3d_draw {
namespace {

using d3d_fuzz::Next;
using d3d_fuzz::Record;

unsigned char* At(U address) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(address)); }
void PutWord(unsigned char* p, U v) {
    const std::uint16_t w = static_cast<std::uint16_t>(v);
    std::memcpy(p, &w, sizeof w);
}
void PutLong(unsigned char* p, U v) { std::memcpy(p, &v, sizeof v); }
U GetLong(const unsigned char* p) {
    U v;
    std::memcpy(&v, p, sizeof v);
    return v;
}

// Capcom's code runs under 0x027F and nothing in it changes the word
// (docs/x87-control-word.md 2.1): its copies run under that word here.
unsigned short GetControlWord() {
    unsigned short cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    return cw;
}
void SetControlWord(unsigned short cw) { __asm__ volatile("fldcw %0" : : "m"(cw)); }
constexpr unsigned short kGameWord = 0x027F;

// --- the state -------------------------------------------------------------

constexpr U kCellRegionBytes = (kCellEntries + 1) * kCellEntry;
struct Region {
    U address, bytes;
};
const Region kRegions[] = {
    {D3d_Vertices_addr, 0x80},     {D3d_ScaleY_addr, 8},        {D3d_TexCoords_addr, 0x400},
    {Gfx_DrawTpage_addr, 4},       {D3d_ShadeModeCache_addr, 4}, {Gfx_RenderFlags_addr, 1},
    {D3d_CellTexCache_addr, kCellRegionBytes},
};
constexpr U kStateBytes = 0x80 + 8 + 0x400 + 4 + 4 + 1 + kCellRegionBytes;
struct State {
    unsigned char bytes[kStateBytes];
};
State g_saved, g_start, g_theirs_state, g_ours_state;

void Capture(State& s) {
    U at = 0;
    for (const Region& r : kRegions) {
        std::memcpy(s.bytes + at, At(r.address), r.bytes);
        at += r.bytes;
    }
}
void Restore(const State& s) {
    U at = 0;
    for (const Region& r : kRegions) {
        std::memcpy(At(r.address), s.bytes + at, r.bytes);
        at += r.bytes;
    }
}
bool FirstDifference(const State& a, const State& b, U* where) {
    U at = 0;
    for (const Region& r : kRegions) {
        for (U i = 0; i < r.bytes; ++i)
            if (a.bytes[at + i] != b.bytes[at + i]) {
                *where = r.address + i;
                return true;
            }
        at += r.bytes;
    }
    return false;
}

// --- the stand-ins -----------------------------------------------------------

U g_round;

U Mix(U salt) {
    U h = (g_round * 0x9E3779B1u) ^ (salt * 0x85EBCA6Bu) ^ (d3d_fuzz::g_log->n * 0xC2B2AE35u);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    return h;
}

void __cdecl StubPrimColor(unsigned r, unsigned gg, unsigned b, unsigned code, unsigned mode,
                           std::uint32_t* diffuse, std::uint32_t* specular) {
    Record(1, r, gg, b, code, mode, diffuse != nullptr, specular != nullptr);
    *diffuse = Mix(2);
    if (specular) *specular = Mix(3);
}
std::int32_t __cdecl StubBind(unsigned tpage, unsigned clut) {
    Record(2, tpage, clut);
    return static_cast<std::int32_t>(Mix(5));
}
void __cdecl StubRet(unsigned a) { Record(3, a); }
void __cdecl StubBlend(unsigned code, unsigned mode) { Record(4, code, mode); }
void __cdecl StubShade(unsigned mode) { Record(5, mode); }
int __cdecl StubCellTexture(unsigned first, unsigned count, unsigned clut, unsigned flags) {
    Record(6, first, count, clut, flags);
    return static_cast<int>(Mix(10) % kCellEntries);
}
int __cdecl StubFind(int, int, int) { bof3::Fatal("d3d_x87: Gfx_TexCacheFind called"); }
std::uint32_t __cdecl StubBuild(int, int, int) { bof3::Fatal("d3d_x87: D3d_BuildPageTexture called"); }
void __cdecl StubRefresh(int, int) { bof3::Fatal("d3d_x87: D3d_RefreshPageTexture called"); }
void __cdecl StubCellBuild(int, unsigned, unsigned, unsigned, unsigned) { bof3::Fatal("d3d_x87: D3d_BuildCellTexture called"); }
void __cdecl StubCellRefresh(int, unsigned, unsigned, unsigned) { bof3::Fatal("d3d_x87: D3d_RefreshCellTexture called"); }

const Callees kStandIns = {StubPrimColor, StubBind,    StubRet,       StubBlend,      StubShade,      StubCellTexture,
                           StubFind,      StubBuild,   StubRefresh,   StubCellBuild,  StubCellRefresh};

// --- the copies (the call sites as d3d_draw_fuzz.cpp's table gives them) ------

template <typename F> const void* P(F* f) { return reinterpret_cast<const void*>(f); }
using DrawFn = std::int32_t(__cdecl*)(const unsigned char*);

struct Handler {
    const char* name;
    U original, size;
    DrawFn ours;
    U prim_bytes;
    bof3::CloneCall calls[10];
    int n_calls;
    unsigned char floats[16];
    unsigned char n_floats;
    unsigned char texels[8];
    unsigned char n_texels;
};

#define CALL(off, stub, addr) {off, P(stub), addr}
const U kPrim = 0x59FBA0, kBindAt = 0x59FFE0, kBlend = 0x59FCA0, kShade = 0x59FD80, kCellAt = 0x5A3160;

const Handler kHandlers[] = {
    {"D3d_DrawPolyFT4", 0x5A0C40, 0x23D, D3d_DrawPolyFT4, 0x48,
     {CALL(0x2F, StubPrimColor, kPrim), CALL(0x1DE, StubBind, kBindAt), CALL(0x1EE, StubRet, kRetOnly.v),
      CALL(0x1FE, StubRet, kRetOnly.v), CALL(0x210, StubBlend, kBlend), CALL(0x217, StubShade, kShade)},
     6, {0x08, 0x0C, 0x10, 0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x38, 0x3C, 0x40}, 12,
     {0x14, 0x15, 0x24, 0x25, 0x34, 0x35, 0x44, 0x45}, 8},
    {"D3d_DrawPolyGT4", 0x5A14C0, 0x2D4, D3d_DrawPolyGT4, 0x54,
     {CALL(0x31, StubPrimColor, kPrim), CALL(0x5F, StubPrimColor, kPrim), CALL(0x8D, StubPrimColor, kPrim),
      CALL(0xBE, StubPrimColor, kPrim), CALL(0x285, StubBind, kBindAt), CALL(0x28C, StubRet, kRetOnly.v),
      CALL(0x293, StubRet, kRetOnly.v), CALL(0x2A5, StubBlend, kBlend), CALL(0x2AC, StubShade, kShade)},
     9, {0x08, 0x0C, 0x10, 0x1C, 0x20, 0x24, 0x30, 0x34, 0x38, 0x44, 0x48, 0x4C}, 12,
     {0x14, 0x15, 0x28, 0x29, 0x3C, 0x3D, 0x50, 0x51}, 8},
    {"D3d_DrawLineF2", 0x5A17A0, 0x10F, D3d_DrawLineF2, 0x20,
     {CALL(0x31, StubPrimColor, kPrim), CALL(0xC6, StubRet, kRetOnly.v), CALL(0xCD, StubRet, kRetOnly.v),
      CALL(0xE3, StubBlend, kBlend), CALL(0xEA, StubShade, kShade)},
     5, {0x08, 0x0C, 0x10, 0x14, 0x18, 0x1C}, 6, {}, 0},
    {"D3d_DrawLineF4", 0x5A1D10, 0x185, D3d_DrawLineF4, 0x38,
     {CALL(0x31, StubPrimColor, kPrim), CALL(0x13C, StubRet, kRetOnly.v), CALL(0x143, StubRet, kRetOnly.v),
      CALL(0x159, StubBlend, kBlend), CALL(0x160, StubShade, kShade)},
     5, {0x08, 0x0C, 0x10, 0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34}, 12, {}, 0},
    {"D3d_DrawTile", 0x5A20D0, 0x14A, D3d_DrawTile, 0x1C,
     {CALL(0x31, StubPrimColor, kPrim), CALL(0x101, StubRet, kRetOnly.v), CALL(0x108, StubRet, kRetOnly.v),
      CALL(0x11E, StubBlend, kBlend), CALL(0x125, StubShade, kShade)},
     5, {0x08, 0x0C, 0x10, 0x14, 0x18}, 5, {}, 0},
    {"D3d_DrawCellSprite", 0x5A2EB0, 0x2AA, D3d_DrawCellSprite, 0x20,
     {CALL(0x31, StubPrimColor, kPrim), CALL(0x52, StubCellTexture, kCellAt), CALL(0x269, StubRet, kRetOnly.v),
      CALL(0x27B, StubBlend, kBlend), CALL(0x282, StubShade, kShade)},
     5, {0x08, 0x0C, 0x10, 0x14}, 4, {}, 0},
};
#undef CALL
constexpr unsigned kHandlerCount = sizeof kHandlers / sizeof kHandlers[0];

// --- the seeds -----------------------------------------------------------------

// NaNs: quiet and signalling, both signs, the smallest and largest payloads,
// and pairs of one payload under both signs.
const U kNans[] = {0x7FC00000, 0xFFC00000, 0x7FC00001, 0xFFC00001, 0x7FFFFFFF, 0xFFFFFFFF, 0x7FE00000, 0xFFE00000,
                   0x7F800001, 0xFF800001, 0x7FBFFFFF, 0xFFBFFFFF, 0x7FA00000, 0xFFA00000, 0x7F800100, 0xFFC00100};
// Infinities, zeros, denormals and extremes.
const U kEdges[] = {0x7F800000, 0xFF800000, 0x00000000, 0x80000000, 0x00000001, 0x80000001, 0x007FFFFF, 0x807FFFFF,
                    0x00800000, 0x80800000, 0x7F7FFFFF, 0xFF7FFFFF, 0x0DA24260, 0x7F000000, 0x3F800000, 0xBF800000};
// Values near which a sum or product of floats rounds differently in float and
// in double: these with their low bits and exponent varied.
const U kNear[] = {0x3F800000, 0x40400000, 0x43200000, 0x3F000000, 0x4B7FFFFF, 0x3EAAAAAB, 0x40000000, 0x3C23D70A};

struct Cover {
    unsigned nan_pairs, signalling_pairs, invalid;   // both operands of a scaled corner NaN; one of them signalling; 0 * inf
};
Cover g_cover;

U EdgeFloat() {
    switch (Next() % 8) {
    case 0:
    case 1: return kNans[Next() % 16];
    case 2: return kEdges[Next() % 16];
    case 3: return Next();
    default: {
        // a near value: its low bits perturbed, its exponent moved by up to 31 either way
        U v = kNear[Next() % 8] ^ (Next() & 0x3Fu);
        if (Next() % 2) {
            const int e = static_cast<int>((v >> 23) & 0xFF) + static_cast<int>(Next() % 63) - 31;
            if (e > 0 && e < 0xFF) v = (v & 0x807FFFFFu) | (static_cast<U>(e) << 23);
        }
        if (Next() % 4 == 0) v ^= 0x80000000u;
        return v;
    }
    }
}

bool IsNan(U b) { return (b & 0x7FFFFFFFu) > 0x7F800000u; }
bool IsSignalling(U b) { return IsNan(b) && (b & 0x400000u) == 0; }
bool IsZero(U b) { return (b & 0x7FFFFFFFu) == 0; }
bool IsInf(U b) { return (b & 0x7FFFFFFFu) == 0x7F800000u; }

void Count(U scale, U v) {
    if (IsNan(scale) && IsNan(v)) {
        ++g_cover.nan_pairs;
        if (IsSignalling(scale) || IsSignalling(v)) ++g_cover.signalling_pairs;
    }
    if ((IsZero(scale) && IsInf(v)) || (IsInf(scale) && IsZero(v))) ++g_cover.invalid;
}

void RandomState(const Handler& h, unsigned char* prim) {
    for (U a : {D3d_ScaleX_addr, D3d_ScaleY_addr}) PutLong(At(a), EdgeFloat());
    for (U i = 0; i < 0x80; ++i) At(D3d_Vertices_addr)[i] = static_cast<unsigned char>(Next());
    for (U i = 0; i < 256; ++i) PutLong(At(D3d_TexCoords_addr + i * 4), EdgeFloat());
    PutLong(At(Gfx_DrawTpage_addr), Next());
    PutLong(At(D3d_ShadeModeCache_addr), Next() % 4);
    At(Gfx_RenderFlags_addr)[0] = static_cast<unsigned char>(Next());
    for (U i = 0; i < h.prim_bytes; ++i) prim[i] = static_cast<unsigned char>(Next());
    for (U i = 0; i < h.n_floats; ++i) PutLong(prim + h.floats[i], EdgeFloat());
    for (U i = 0; i < h.n_texels; ++i) prim[h.texels[i]] = static_cast<unsigned char>(Next());
    // what each corner's x and y meet: the scale (the polygons, the lines, the
    // tile's near corner) and, for the tile, its width and height first
    const U sx = GetLong(At(D3d_ScaleX_addr)), sy = GetLong(At(D3d_ScaleY_addr));
    for (U i = 0; i + 1 < h.n_floats; i += 3) Count(sx, GetLong(prim + h.floats[i])), Count(sy, GetLong(prim + h.floats[i + 1]));
    if (h.original == 0x5A2EB0) {
        // the cell sprite: every entry's sizes and extents seeded (0 a division by zero)
        const U sizes[] = {0, 1, 2, 3, 8, 16, 24, 32, 64, 256, 0x7FFF, 0x8000, 0xFFFF};
        const U extents[] = {0, 1, 0xFFFF, 0x7FFF, 0x8000, 8, 0xFFF8, 16, 3, 0xFFFD};
        for (U k = 0; k <= kCellEntries; ++k) {
            unsigned char* e = At(D3d_CellTexCache_addr + k * kCellEntry);
            for (U f = 0; f < kCellEntry; ++f) e[f] = static_cast<unsigned char>(Next());
            for (U f = 0; f < 8; f += 2) PutWord(e + f, sizes[Next() % 13]);
            for (U f = 8; f < 0x10; f += 2) PutWord(e + f, extents[Next() % 10]);
        }
        // the per-sprite scales against the corner, and the sum's operands
        Count(GetLong(prim + 0x10), GetLong(prim + 0x08));
        Count(GetLong(prim + 0x14), GetLong(prim + 0x0C));
    }
}

d3d_fuzz::Log g_theirs, g_ours;

unsigned FuzzHandler(const Handler& h, DrawFn theirs, unsigned rounds) {
    unsigned bad = 0;
    unsigned char prim[0x60], prim_start[0x60], prim_theirs[0x60];
    const unsigned short saved_cw = GetControlWord();
    for (unsigned r = 0; r < rounds; ++r) {
        g_round = r + (h.original << 4);
        std::memset(prim_start, 0, sizeof prim_start);
        RandomState(h, prim_start);
        Capture(g_start);

        std::memcpy(prim, prim_start, sizeof prim);
        g_theirs.Clear();
        d3d_fuzz::g_log = &g_theirs;
        SetControlWord(kGameWord);
        const std::int32_t ret_theirs = theirs(prim);
        SetControlWord(saved_cw);
        Capture(g_theirs_state);
        std::memcpy(prim_theirs, prim, sizeof prim);

        Restore(g_start);
        std::memcpy(prim, prim_start, sizeof prim);
        g_ours.Clear();
        d3d_fuzz::g_log = &g_ours;
        SetControlWord(kGameWord);
        const std::int32_t ret_ours = h.ours(prim);
        SetControlWord(saved_cw);
        d3d_fuzz::g_log = nullptr;

        char why[200] = "";
        bool same = d3d_fuzz::SameLog(g_ours, g_theirs, why);
        if (same && ret_ours != ret_theirs) same = false, std::strcpy(why, "the return value");
        U where = 0;
        if (same) {
            Capture(g_ours_state);
            if (FirstDifference(g_ours_state, g_theirs_state, &where)) same = false, std::snprintf(why, 160, "memory at 0x%X", (unsigned)where);
        }
        if (same && std::memcmp(prim, prim_theirs, sizeof prim) != 0) same = false, std::strcpy(why, "the primitive");
        if (!same) {
            if (bad < 4)
                bof3::Log("shadow      d3d_x87 MISMATCH: %s round %u (scales %08X %08X): %s", h.name, r,
                          (unsigned)GetLong(At(D3d_ScaleX_addr)), (unsigned)GetLong(At(D3d_ScaleY_addr)), why);
            ++bad;
        }
    }
    return bad;
}

}  // namespace

// Called from D3d_Inject (d3d.cpp) before the handlers are injected.
void X87EdgeTest() {
    DrawFn draws[kHandlerCount];
    for (unsigned i = 0; i < kHandlerCount; ++i) {
        const Handler& h = kHandlers[i];
        void* code = bof3::CloneOriginal(h.name, h.original, h.size, h.calls, h.n_calls);
        if (!code) bof3::Fatal("d3d_x87: CloneOriginal(%s) returned null", h.name);
        draws[i] = reinterpret_cast<DrawFn>(code);
    }
    Capture(g_saved);
    const Callees saved_callees = g;
    g = kStandIns;
    d3d_fuzz::Seed(0x87878787u);
    constexpr unsigned kRounds = 40000;
    unsigned bad = 0;
    {
        d3d_fuzz::DeviceSwap swap;
        for (unsigned i = 0; i < kHandlerCount; ++i) bad += FuzzHandler(kHandlers[i], draws[i], kRounds);
    }
    g = saved_callees;
    Restore(g_saved);
    bof3::Log("shadow      d3d_x87 self-test: six handlers %u rounds each under 0x027F; scaled operands both NaN %u "
              "(one signalling %u), 0 times infinity %u; %u MISMATCHES",
              kRounds, g_cover.nan_pairs, g_cover.signalling_pairs, g_cover.invalid, bad);
    if (bad) bof3::Fatal("d3d_x87: the Direct3D draw's x87 arithmetic differs from the original in %u rounds", bad);
}

}  // namespace d3d_draw
