// BOF3X_SHADOW=effect_x87c: the x87 edge seeds of the x87 round's wave X2, unit
// X2-c (docs/x87-yield-round.md sections 2 and 8.7): effect kinds 0x80..0xB9's
// float arithmetic against byte copies of Capcom's functions, through the
// scenario harness in effect mode (scenario_harness.h, docs/scenario_harness.md
// section 8), once at start-up. BOF3X_X87C_ONLY=<name> runs the clones whose
// name contains it; BOF3X_X87C_ROUNDS sets the rounds (default 6,000).
//
// The groups that fuzz these functions (effect_3d, effect_4b, effect_4c,
// effect_4e, effect_4f, rest_3f, rest_3g) take their screen floats from the
// harness's EffectGte_ProjectPoint and Gte_RotTransPers, which write
// fractions of 2^-17..2^18 or small whole numbers: never a NaN, an infinity, a
// zero, a value near a conversion's edge or a whole number beside one below
// its last bit. So no group could show _ftol's edges (+-2^31, +-2^63, halves
// and near-integers), D445 (EffectKind80_TrailStep's subtraction under chop,
// docs/known-defects.md), the one compare of the round (EffectKind80_DrawTrail's
// fcomp: equal or unordered), the x87's choice of NaN where two can meet, or a
// copy through the FPU quieting a signalling NaN. This group re-lists the two
// projections with floats drawn from those edges, and seeds the trail's pool
// with them; the clones, their call sites, arguments and seeds are their own
// groups' (copied from those files: one row each, read again against the
// listing).
//
// Every clone runs under the process's control word, 0x027F, as Capcom's code
// does (docs/x87-control-word.md 2): this group sets no word.
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "common/strto32.h"
#include "game/effect_2e.h"
#include "game/effect_2f.h"
#include "game/effect_3d_callees.h"
#include "game/effect_4c_callees.h"
#include "game/move_script_bytes.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace effect_x87c {
namespace {

namespace sh = scenario_harness;
using move_script::Long;
using move_script::SetLong;
using move_script::Word;
using U = std::uint32_t;

// --- the clones (each row and its call sites copied from its group's file) ------------

// effect_3d_fuzz.cpp
constexpr sh::CallSite kCalls4873E0[] = {{0x4B, 0x494060}, {0x5C, 0x494110}, {0x7D, 0x4941E0}, {0xAA, 0x5B9550},
                                         {0xBD, 0x5B9550}, {0xF6, 0x5A7A70}, {0x197, 0x479970}};
constexpr sh::CallSite kCalls4875C0[] = {{0x14, 0x5A79A0}, {0x2C, 0x5A77C0}, {0x35, 0x461E50}, {0x5C, 0x47D4F0}, {0x94, 0x5A7610},
                                         {0x9C, 0x5A7780}, {0xB9, 0x5A7A50}, {0xE5, 0x5A7A00}, {0x126, 0x5A7A50}, {0x151, 0x5A7A00},
                                         {0x1AB, 0x461E50}, {0x1CF, 0x5A7A50}, {0x1FB, 0x5A7A00}, {0x227, 0x5A7A50}, {0x253, 0x5A7A00},
                                         {0x276, 0x461E50}, {0x2C0, 0x47D4F0}};
// effect_4b_fuzz.cpp
constexpr sh::CallSite kCalls48A730[] = {{0x14, 0x5A79A0},  {0x2C, 0x5A77C0},  {0x42, 0x572FA0},  {0x47, 0x494060},
                                         {0x53, 0x5A7650},  {0x5B, 0x5A7780},  {0x69, 0x494110},  {0x77, 0x494110},
                                         {0xCF, 0x572FA0},  {0xD8, 0x5B9550},  {0xF1, 0x5B9550},  {0x102, 0x5A7A70},
                                         {0x126, 0x4941E0}, {0x14C, 0x4941E0}, {0x16B, 0x5B9550}, {0x173, 0x5B9550},
                                         {0x188, 0x5B9550}, {0x190, 0x5B9550}, {0x196, 0x48A8E0}};
constexpr sh::CallSite kCalls489AF0[] = {{0xD, 0x494110}, {0x1C, 0x494110}, {0x3B, 0x5A7A70}};
constexpr sh::CallSite kCalls48A2A0[] = {{0x7F, 0x5A8250}};
// effect_4e_fuzz.cpp
constexpr sh::CallSite kCalls48E8E0[] = {{0x13, 0x5A79A0}, {0x2A, 0x5A77C0}, {0x33, 0x461E50}, {0x38, 0x494060}, {0x44, 0x5A7650},
                                         {0x4B, 0x5A7780}, {0x59, 0x494110}, {0x67, 0x494110}, {0x7A, 0x461E50}, {0x87, 0x5B9550},
                                         {0x9E, 0x5B9550}, {0xAF, 0x5A7A70}, {0xD4, 0x4941E0}, {0xFA, 0x5B9550}, {0x102, 0x5B9550},
                                         {0x108, 0x48EA80}, {0x11C, 0x4941E0}, {0x13E, 0x5B9550}, {0x147, 0x5B9550}, {0x14D, 0x48EA80},
                                         {0x15E, 0x5B9550}, {0x167, 0x5B9550}, {0x17A, 0x5B9550}, {0x182, 0x5B9550}, {0x188, 0x48EBB0}};
constexpr sh::CallSite kCalls4901D0[] = {{0x17, 0x5A79A0}, {0x2F, 0x5A77C0}, {0x38, 0x461E50}, {0x3D, 0x494060}, {0x4C, 0x494110},
                                         {0x6B, 0x4941E0}, {0xD9, 0x5A75F0}, {0xE1, 0x5A7780}, {0x10B, 0x5A7A50}, {0x12C, 0x5A7A00},
                                         {0x198, 0x461E50}};
constexpr sh::CallSite kCalls490390[] = {{0xE, 0x5A7610}, {0x16, 0x5A7780}, {0x25, 0x494110}, {0x6A, 0x494110}, {0xD9, 0x461E50},
                                         {0xE5, 0x5A7610}, {0xED, 0x5A7780}, {0xF8, 0x494110}, {0x139, 0x494110}, {0x1A7, 0x461E50},
                                         {0x207, 0x494110}, {0x213, 0x5A7750}, {0x21B, 0x5A7780}, {0x243, 0x461E50}};
// rest_3f_fuzz.cpp
constexpr sh::CallSite kCalls48ED80[] = {{0x17, 0x5A79A0}, {0x2E, 0x5A77C0}, {0x37, 0x461E50}, {0x43, 0x5A7610}, {0x4B, 0x5A7780},
                                         {0x5A, 0x494110}, {0x9F, 0x494110}, {0x109, 0x461E50}, {0x118, 0x5A7610}, {0x120, 0x5A7780},
                                         {0x12B, 0x494110}, {0x16C, 0x494110}, {0x1D3, 0x461E50}, {0x259, 0x494110}, {0x265, 0x5A7750},
                                         {0x26D, 0x5A7780}, {0x29E, 0x461E50}};
constexpr sh::CallSite kCalls491E30[] = {{0x17, 0x5A79A0}, {0x2F, 0x5A77C0}, {0x38, 0x461E50}, {0x3D, 0x494060}, {0x4C, 0x494110}, {0x6B, 0x4941E0},
                                         {0xD9, 0x5A75F0}, {0xE1, 0x5A7780}, {0x10B, 0x5A7A50}, {0x12C, 0x5A7A00}, {0x198, 0x461E50}};
// effect_4f_fuzz.cpp
constexpr sh::CallSite kCalls4938E0[] = {{0xE, 0x5A7610}, {0x16, 0x5A7780}, {0x25, 0x494110}, {0x6A, 0x494110}, {0xD9, 0x461E50},
                                         {0xE5, 0x5A7610}, {0xED, 0x5A7780}, {0xF8, 0x494110}, {0x139, 0x494110}, {0x1A7, 0x461E50},
                                         {0x1EB, 0x494110}, {0x1F7, 0x5A7750}, {0x1FF, 0x5A7780}, {0x227, 0x461E50}};
// rest_3g_fuzz.cpp
constexpr sh::CallSite kCalls492780[] = {{0x29, 0x5720C0}, {0x77, 0x494060}, {0xA0, 0x494110},
                                         {0xBD, 0x494110}, {0xDC, 0x5A7A70}, {0xF5, 0x587740}};
// effect_4c_fuzz.cpp
constexpr sh::CallSite kCalls48B530[] = {{0x11, 0x5A79A0}, {0x29, 0x5A77C0}, {0x41, 0x572FA0}, {0x4D, 0x5A7570},
                                         {0x55, 0x5A7780}, {0x5F, 0x494110}, {0xF4, 0x572FA0}};

#define X87C_N(a) static_cast<int>(sizeof a / sizeof a[0])
#define X87C_CALLS(a) a, X87C_N(a)
#define X87C_FN(name) reinterpret_cast<const void*>(&::name)
constexpr sh::Shape kEf = sh::Shape::kEffect;
constexpr sh::Shape kCa = sh::Shape::kCall;
constexpr U kEax = 0xFFFFFFFFu;
constexpr U kScratch0 = sh::ArgAt(0, sh::Arg::kScratch);
// {name, base, size, calls, imms, tables, ours, ret_mask, calm, shape, pointers, state_span, sub_span, kind}
const sh::Clone kAll[] = {
    {"EffectKind80_TrailStep", 0x4873E0, 0x1D1, X87C_CALLS(kCalls4873E0), nullptr, 0, nullptr, 0, X87C_FN(EffectKind80_TrailStep), 0, false, kCa, 0, 0, 0, 0x80},
    {"EffectKind80_DrawTrail", 0x4875C0, 0x2D0, X87C_CALLS(kCalls4875C0), nullptr, 0, nullptr, 0, X87C_FN(EffectKind80_DrawTrail), 0, false, kCa, 0, 0, 0, 0x80},
    {"EffectKind8A_DrawSegment", 0x48A730, 0x1A6, X87C_CALLS(kCalls48A730), nullptr, 0, nullptr, 0, X87C_FN(EffectKind8A_DrawSegment), 0, false, kCa, 0, 0, 0, 0x8A},
    {"EffectKind88_ScreenAngle", 0x489AF0, 0x44, X87C_CALLS(kCalls489AF0), nullptr, 0, nullptr, 0, X87C_FN(EffectKind88_ScreenAngle), kEax, false, kCa, 0, 0, 0, 0x88},
    {"EffectKind9D_Project", 0x48A2A0, 0xAB, X87C_CALLS(kCalls48A2A0), nullptr, 0, nullptr, 0, X87C_FN(EffectKind9D_Project), 0, false, kCa, kScratch0, 0, 0, 0x9D},
    {"EffectKind9C_DrawBeam", 0x48E8E0, 0x198, X87C_CALLS(kCalls48E8E0), nullptr, 0, nullptr, 0, X87C_FN(EffectKind9C_DrawBeam), 0, false, kCa, 0, 0, 0, 0x9C},
    {"EffectKindA0_DrawGlow", 0x4901D0, 0x1B7, X87C_CALLS(kCalls4901D0), nullptr, 0, nullptr, 0, X87C_FN(EffectKindA0_DrawGlow), 0, false, kCa, 0, 0, 0, 0xA0},
    {"EffectKindA0_DrawTrail", 0x490390, 0x293, X87C_CALLS(kCalls490390), nullptr, 0, nullptr, 0, X87C_FN(EffectKindA0_DrawTrail), 0, false, kCa, 0, 0, 0, 0xA0},
    {"EffectKind9C_DrawTrail", 0x48ED80, 0x2E5, X87C_CALLS(kCalls48ED80), nullptr, 0, nullptr, 0, X87C_FN(EffectKind9C_DrawTrail), 0, false, kCa, 0, 0, 0, 0x9C},
    {"EffectKindA7_DrawGlow", 0x491E30, 0x1B7, X87C_CALLS(kCalls491E30), nullptr, 0, nullptr, 0, X87C_FN(EffectKindA7_DrawGlow), 0, false, kCa, 0, 0, 0, 0xA7},
    {"EffectKindB9_DrawTrail", 0x4938E0, 0x261, X87C_CALLS(kCalls4938E0), nullptr, 0, nullptr, 0, X87C_FN(EffectKindB9_DrawTrail), 0, false, kCa, 0, 0, 0, 0xB9},
    {"EffectKindAE_Start", 0x492780, 0xFE, X87C_CALLS(kCalls492780), nullptr, 0, nullptr, 0, X87C_FN(EffectKindAE_Start), 0, false, kEf, 0, 5, 0, 0xAE},
    {"EffectKind8E_DrawChip", 0x48B530, 0x101, X87C_CALLS(kCalls48B530), nullptr, 0, nullptr, 0, X87C_FN(EffectKind8E_DrawChip), 0, false, kCa, 0, 0, 0, 0x8E},
};
#undef X87C_FN
#undef X87C_CALLS
#undef X87C_N

enum : unsigned {
    k80Step, k80Draw, k8ASegment, k88Angle, k9DProject, k9CBeam, kA0Glow, kA0Trail, k9CTrail, kA7Glow, kB9Trail, kAEStart, k8EChip,
    kCount
};
static_assert(kCount == sizeof kAll / sizeof kAll[0], "one enum entry a clone, in order");

U Key(const void* p) { return static_cast<U>(reinterpret_cast<std::uintptr_t>(p)); }
template <typename F> U KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
unsigned char* P(U a) { return reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(a)); }
unsigned char* Mem(U a) { return sh::Mem(a); }
template <typename... T> U PickOf(T... v) {
    const U values[] = {static_cast<U>(v)...};
    return sh::Pick(values, sizeof...(v));
}
U Bits(const unsigned char* p) {
    U v;
    std::memcpy(&v, p, 4);
    return v;
}
void PutBits(unsigned char* p, U v) { std::memcpy(p, &v, 4); }

// --- the edges -----------------------------------------------------------------------

// Whole numbers: zeros, small ones, the conversions' edges (+-2^31, +-2^63 and
// the floats beside them), and past them.
const U kWhole[] = {0x00000000, 0x80000000, 0x3F800000, 0xBF800000, 0x40000000, 0x431F0000, 0x43200000, 0xC3200000,
                    0x437F0000, 0x43800000, 0x4B000000, 0x4B800000, 0x4EFFFFFF, 0x4F000000, 0xCF000000, 0xCF000001,
                    0xCEFFFFFF, 0x4F800000, 0x5EFFFFFF, 0x5F000000, 0xDF000000, 0x5F000001, 0xDF000001, 0x5F800000,
                    0x4F32D05E, 0xCF32D05E, 0x5F0AC723, 0xC6FFFE00, 0x46FFFE00, 0xC7000000, 0x47000000, 0x47800000};
// Below another's last bit: 1e-20, denormals, the smallest normals, 2^-24, 2^-45.
const U kTiny[] = {0x1E3CE508, 0x9E3CE508, 0x00000001, 0x80000001, 0x007FFFFF, 0x807FFFFF, 0x00800000, 0x80800000,
                   0x33800000, 0xB3800000, 0x29000000, 0xA9000000, 0x00000002, 0x80000002, 0x0DA24260, 0x8DA24260};
// Halves and near-integers before a truncation.
const U kHalves[] = {0x3F000000, 0xBF000000, 0x3FC00000, 0xBFC00000, 0x40200000, 0xC0200000, 0x431F8000, 0xC31F8000,
                     0x43208000, 0xC3208000, 0x3EFFFFFF, 0xBEFFFFFF, 0x3F7FFFFF, 0xBF7FFFFF, 0x431FFFFF, 0xC31FFFFF,
                     0x43200001, 0xC3200001, 0x3F800001, 0xBF800001, 0x4EFFFFFE, 0xCEFFFFFE, 0x4B7FFFFF, 0xCB7FFFFF};
// NaNs: quiet and signalling, both signs, the smallest and largest payloads,
// and one payload under both signs.
const U kNans[] = {0x7FC00000, 0xFFC00000, 0x7FC00001, 0xFFC00001, 0x7FFFFFFF, 0xFFFFFFFF, 0x7FE00000, 0xFFE00000,
                   0x7F800001, 0xFF800001, 0x7FBFFFFF, 0xFFBFFFFF, 0x7FA00000, 0xFFA00000, 0x7F800100, 0xFFC00100};
// Infinities and the largest finite floats.
const U kHuge[] = {0x7F800000, 0xFF800000, 0x7F7FFFFF, 0xFF7FFFFF, 0x7149F2CA, 0xF149F2CA, 0x7F000000, 0xFF000000};

template <typename T, unsigned N> constexpr unsigned CountOf(const T (&)[N]) { return N; }

// One float's bits from the edges, two words of `next` drawn.
U Edge(U (*next)()) {
    const U n = next(), m = next();
    switch (n % 16) {
    case 0:
    case 1:
    case 2: return kWhole[m % CountOf(kWhole)];
    case 3:
    case 4:
    case 5: return kTiny[m % CountOf(kTiny)];
    case 6:
    case 7: return kHalves[m % CountOf(kHalves)];
    case 8:
    case 9: return kNans[m % CountOf(kNans)];
    case 10: return kHuge[m % CountOf(kHuge)];
    case 11:
    case 12:
    case 13: return (m & 0x807FFFFFu) | ((0x6Eu + (n >> 8) % 0x24u) << 23);   // a fraction, as the harness draws
    case 14: return m;                                                         // any bits
    default: {
        // a whole number of 2^0..2^31 moved by one unit of its last place
        const U w = (0x7Fu + (m >> 8) % 32) << 23;
        return (w + ((m & 1) ? 1u : 0xFFFFFFFFu)) ^ (m & 0x80000000u);
    }
    }
}

bool IsNanBits(U b) { return (b & 0x7FFFFFFFu) > 0x7F800000u; }
bool IsWholeBits(U b) {
    const U e = (b >> 23) & 0xFF;
    if ((b & 0x7FFFFFFFu) == 0) return true;
    if (e < 0x7F || e == 0xFF) return false;
    return e >= 0x96 || (b & ((1u << (0x96 - e)) - 1)) == 0;
}
bool IsTinyBits(U b) { return ((b >> 23) & 0xFF) < 0x67 && (b & 0x7FFFFFFFu) != 0; }   // below 2^-24, not zero

// What reached the arithmetic (counted on the originals' pass only).
struct Cover {
    unsigned nans, signalling, zeros, whole_beside_tiny, trail_same, trail_zero_pairs, trail_nan_pairs;
};
Cover g_cover;

void Note(U b) {
    if (sh::g_active) return;
    if (IsNanBits(b)) {
        ++g_cover.nans;
        if ((b & (1u << 22)) == 0) ++g_cover.signalling;
    }
    if ((b & 0x7FFFFFFFu) == 0) ++g_cover.zeros;
}

// --- the stand-ins ---------------------------------------------------------------------

// The caller's frame lies just above the recorder's: a local out pointer.
bool OnStack(U at, unsigned n) {
    const U here = Key(__builtin_frame_address(0));
    return at > here && at + n > at && at + n <= here + 0x10000;
}
bool Writable(U at, unsigned n) { return sh::InRegions(P(at), n) || OnStack(at, n); }

// EffectGte_ProjectPoint(in, out): out the screen x, y, depth, each drawn from
// the edges; where out is a trail point's (+0x10 of points 1..31 at
// 0x92BF80), a quarter of the time the point before's (the trail's "no
// direction"), and the pair's x and y counted where one is whole and the other
// below its last bit (D445's case).
U FxProjectPoint(const U* a, U answer) {
    if (!Writable(a[1], 12)) return answer;
    unsigned char* const out = P(a[1]);
    for (unsigned i = 0; i < 3; ++i) {
        const U b = Edge(&sh::Noise);
        PutBits(out + 4 * i, b);
        Note(b);
    }
    const U trail = EffectKind30_Shards_addr + 0x10;
    if (a[1] >= trail + effect_3d::at::kTrailStride && a[1] < trail + effect_3d::at::kTrailStride * effect_3d::at::kTrailPoints &&
        (a[1] - trail) % effect_3d::at::kTrailStride == 0) {
        const unsigned char* const before = out - effect_3d::at::kTrailStride;
        if (sh::Noise() % 4 == 0) std::memcpy(out, before, 12);
        if (!sh::g_active)
            for (unsigned i = 0; i < 2; ++i) {
                const U x = Bits(before + 4 * i), y = Bits(out + 4 * i);
                if ((IsWholeBits(x) && IsTinyBits(y)) || (IsTinyBits(x) && IsWholeBits(y))) ++g_cover.whole_beside_tiny;
            }
    }
    return answer;
}
// Gte_RotTransPers(vertex, sxy, p): the screen point two floats from the
// edges, the depth word noise (EffectKind9D_Project's).
U FxRotTransPers(const U* a, U answer) {
    if (Writable(a[1], 8))
        for (unsigned i = 0; i < 2; ++i) {
            const U b = Edge(&sh::Noise);
            PutBits(P(a[1] + 4 * i), b);
            Note(b);
        }
    if (Writable(a[2], 4)) {
        const U n = sh::Noise();
        std::memcpy(P(a[2]), &n, 4);
    }
    return answer;
}

#define X87C_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
constexpr sh::Answer kG = sh::Answer::kGarbage;
constexpr U kW = 0xFFFFFFFFu, k16 = 0xFFFFu, k8 = 0xFFu;
const sh::Callee kCallees[] = {
    // the clones' own callees, as their groups list them (effect_3d, effect_4b, effect_4e)
    {X87C_OURS(EffectAngle_Mean), 2, {0xFFFu, 0xFFFu}, kG, 0, 0},
    {X87C_OURS(EffectTrail_DrawCap), 4, {kW, k16, k16, k8}, kG, 0, 0, {12, 0, 0, 0}, nullptr, nullptr, true},
    {X87C_OURS(EffectKind8A_DrawRibbon), 8, {k16, k16, k16, k16, k16, k16, k16, k16}, kG, 0, 0},
    {X87C_OURS(EffectKind9C_DrawBeamEnd), 4, {k16, k16, k16, k16}, kG, 0, 0},
    {X87C_OURS(EffectKind9C_DrawBeamSides), 8, {k16, k16, k16, k16, k16, k16, k16, k16}, kG, 0, 0},
    // re-listed: the two projections, their floats from the edges
    {X87C_OURS(EffectGte_ProjectPoint), 2, {0, 0}, kG, 0, 0, {12, 0}, &FxProjectPoint, nullptr, true},
    {X87C_OURS(Gte_RotTransPers), 3, {0, 0, 0}, kG, 0, 0, {6, 0, 0}, &FxRotTransPers, nullptr, true},
};
#undef X87C_OURS

const std::uint8_t kKinds[] = {0x80, 0x88, 0x8A, 0x8E, 0x9C, 0x9D, 0xA0, 0xA7, 0xAE, 0xB9};

// --- the seed --------------------------------------------------------------------------

unsigned char* Rec(unsigned r) {
    return sh::EffectRecord(r);
}
unsigned char* TrailPoint(unsigned i) {
    return Mem(EffectKind30_Shards_addr + effect_3d::at::kTrailStride * i);
}
// The chips inside the standard shard region (effect_4c's own region holds the rest).
constexpr unsigned kChipsInShards = (sh::at::kShardsSize - effect_4c::at::kChipStride) / effect_4c::at::kChipStride;

void Seed(unsigned k) {
    unsigned char* const s = Sprite_Current;
    // every record the disturbance may move Sprite_Current to: +6 0 (kind
    // 0x8A's one colour row), +0xB below thirty (the field object kind 0x9D
    // names) - effect_4b's seed
    for (unsigned r = 0; r < sh::at::kEffectCount; ++r) {
        unsigned char* const e = Rec(r);
        e[6] = 0;
        e[0xB] = static_cast<unsigned char>(sh::Next() % 30);
    }
    switch (k) {
    case k80Step:
        // a quarter of the time every point at the record's point (effect_3d's seed)
        if (sh::Next() % 4 == 0)
            for (U i = 0; i < effect_3d::at::kTrailPoints; ++i) std::memcpy(TrailPoint(i), s + 0x34, 12);
        break;
    case k80Draw:
        // the screen points from the edges; a third of the time a pair on one
        // point (whole or one axis), the zeros' signs turned a sixth of the time
        for (U i = 0; i < effect_3d::at::kTrailPoints; ++i) {
            unsigned char* const p = TrailPoint(i) + 0x10;
            for (unsigned c = 0; c < 3; ++c) PutBits(p + 4 * c, Edge(&sh::Next));
            if (i == 0) continue;
            const unsigned char* const before = p - effect_3d::at::kTrailStride;
            if (sh::Next() % 3 == 0) std::memcpy(p, before, sh::Half() ? 8 : 4);
            for (unsigned c = 0; c < 2; ++c)
                if (sh::Next() % 6 == 0) {
                    const U z = sh::Half() ? 0u : 0x80000000u;
                    PutBits(p + 4 * c, z);
                    PutBits(const_cast<unsigned char*>(before) + 4 * c, z ^ 0x80000000u);
                }
            for (unsigned c = 0; c < 2; ++c) {
                const U x = Bits(before + 4 * c), y = Bits(p + 4 * c);
                if (x == y) ++g_cover.trail_same;
                if ((x & 0x7FFFFFFFu) == 0 && (y & 0x7FFFFFFFu) == 0 && x != y) ++g_cover.trail_zero_pairs;
                if (IsNanBits(x) || IsNanBits(y)) ++g_cover.trail_nan_pairs;
            }
        }
        break;
    case kA0Trail:
        // effect_4e's SeedTrails: the pull back along x (the dots end), to near from
        for (unsigned r = 0; r < sh::at::kEffectCount; ++r) {
            unsigned char* const e = Rec(r);
            // from's x held 0x10000 above the lowest long: nearer it the sums below wrap to the top, and the dots then
            // run on for 2^31 / (16 * pull) steps, where ours stops at kMostDots (D222, docs/effect_4e.md section 7)
            if (Long(e + 0x18) < -0x7FFF0000) SetLong(e + 0x18, -0x7FFF0000);
            SetLong(e + 0x64, -static_cast<std::int32_t>(0x100 + sh::Next() % 0x3F00));
            SetLong(e + 0x34, Long(e + 0x18) + static_cast<std::int32_t>(sh::Next() % 0x90000) - 0x10000);
            if (sh::Half()) SetLong(e + 0x34, Long(e + 0x18) + static_cast<std::int32_t>(PickOf(0, 1, 0xFFFFFFFFu, 0x10, 0x100)));
        }
        break;
    case k9CTrail:
        // rest_3f's: the far end below the near one (the dots run) half the time
        if (sh::Half())
            SetLong(s + 0x10, Long(s + 0x38) - static_cast<std::int32_t>(PickOf(0, 0x40, 0x3F, 0x200, 0x1000, 0x10000, sh::Next() % 0x100000)));
        break;
    case kB9Trail:
        // effect_4f's: from (+0x18) behind to (+0x34) on x by 0..9 steps of 0x10000, half the time
        if (sh::Half()) SetLong(s + 0x34, Long(s + 0x18) + static_cast<std::int32_t>(sh::Next() % 0xA0000));
        break;
    case k8EChip:
        // effect_4c's: each chip's shape row below eight
        for (unsigned i = 0; i < kChipsInShards; ++i)
            P(EffectKind30_Shards_addr + i * effect_4c::at::kChipStride)[4] = static_cast<unsigned char>(sh::Next() % effect_4c::at::kChipShapeCount);
        break;
    default: break;
    }
}

// The arguments, as the groups give them.
void Args(unsigned k, U* a) {
    const U s = Key(Sprite_Current);
    switch (k) {
    case k80Step:
    case k80Draw: a[0] = EffectKind30_Shards_addr; break;
    case k8ASegment:
        a[0] = s + 0xC;
        a[1] = s + 0x18;
        break;
    case k88Angle:
        a[0] = s + 0x34;
        a[1] = s + 0xC;
        break;
    case k9CBeam:
        a[0] = s + 0x34;
        a[1] = s + 0xC;
        a[2] = (sh::Next() & 0xFFFF0000u) | PickOf(0, 0x40, 0x3C, 0xFFFC, sh::Next() & 0xFFFF);
        break;
    case kA0Glow:
        a[0] = sh::Half() ? s + 0x64 : s + 0x34;
        a[1] = (sh::Next() & 0xFFFF0000u) | PickOf(0, 0x20, 0x100, 0x7FFF, 0x8000, 0xFFFA, sh::Next() & 0xFFFF);
        a[2] = (sh::Next() & 0xFFFFFF00u) | PickOf(6, 2, 0, 1, 3, 0xFF, sh::Next() & 0xFF);
        break;
    case kA0Trail:
        a[0] = s + 0x18;
        a[1] = s + 0x34;
        a[2] = (sh::Next() & 0xFFFFFF00u) | PickOf(0x40, 0x80, 0, 0xFF, sh::Next() & 0xFF);
        break;
    case k9CTrail:
        a[0] = s + 0x34;
        a[1] = s + 0xC;
        a[2] = (sh::Next() & 0xFFFFFF00u) | PickOf(0, 8, 0x80, 0xFF, sh::Next() & 0xFF);
        break;
    case kA7Glow:
        a[0] = s + 0x34;
        a[1] = (sh::Next() & 0xFFFF0000u) | PickOf(0, 0x10, 0x100, 0x7FFF, 0x8000, sh::Next() & 0xFFFF);
        a[2] = (sh::Next() & 0xFFFFFF00u) | PickOf(7, 0, 0xFF, 3, sh::Next() & 0xFF);
        break;
    case kB9Trail:
        a[0] = s + 0x18;
        a[1] = s + 0x34;
        break;
    case k8EChip: a[0] = EffectKind30_Shards_addr + effect_4c::at::kChipStride * (sh::Next() % kChipsInShards); break;
    default: break;
    }
}

// What the functions read again after a call, moved from the hash only: the
// record's +6 kept 0 and +0xB below thirty (as Seed leaves them), a trail
// point's angle word.
void Disturb(U h) {
    const U v = h >> 8;
    unsigned char* const s = Sprite_Current;
    switch (sh::DisturbCase(h, 3)) {
    case 0:
        if (sh::InRegions(s, 0x80)) s[0xB] = static_cast<unsigned char>((v >> 1) % 30);
        break;
    case 1:
        move_script::SetWord(Mem(EffectKind30_Shards_addr + 0x1C + effect_3d::at::kTrailStride * (v % effect_3d::at::kTrailPoints)), v >> 5);
        // a trail word can land on a chip's shape row (+0x7C is trail point 3's
        // +0x1C and chip 3's +4): kept below eight, as the seed has it, so kind
        // 0x8E's draw reads one of its eight rows (both passes alike)
        for (unsigned i = 0; i < kChipsInShards; ++i) {
            unsigned char* const c = P(EffectKind30_Shards_addr + i * effect_4c::at::kChipStride);
            c[4] = static_cast<unsigned char>(c[4] % effect_4c::at::kChipShapeCount);
        }
        break;
    default: break;
    }
}

}  // namespace

void SelfTest() {
    static sh::Clone chosen[kCount];
    static unsigned index[kCount];
    const char* const only = std::getenv("BOF3X_X87C_ONLY");
    unsigned n = 0;
    for (unsigned k = 0; k < kCount; ++k)
        if (!only || !*only || std::strstr(kAll[k].name, only)) {
            index[n] = k;
            chosen[n++] = kAll[k];
        }
    if (n == 0) bof3::Fatal("effect_x87c: BOF3X_X87C_ONLY=%s names no clone", only);
    const char* const rounds = std::getenv("BOF3X_X87C_ROUNDS");
    static unsigned* s_index = index;
    g_cover = {};
    sh::Group g = {"effect_x87c", chosen, n, kCallees, sizeof kCallees / sizeof kCallees[0], nullptr, 0, nullptr, 0,
                   [](unsigned k) { Seed(s_index[k]); }, &Disturb,
                   rounds && *rounds ? static_cast<unsigned>(bof3::StrToUL32(rounds, nullptr, 0)) : 6000u};
    g.args = [](unsigned k, U* a) { Args(s_index[k], a); };
    g.effect = true;
    g.kinds = kKinds;
    g.n_kinds = sizeof kKinds;
    // the coverage is logged before Run, which is a Fatal on a mismatch: logged
    // again after it when the run passes
    sh::Run(g);
    bof3::Log("shadow      effect_x87c edges reached (the originals' pass): projected NaNs %u (signalling %u), zeros %u; "
              "trail pairs of a whole number beside one below its last bit %u; the drawn trail's pairs equal %u, "
              "+0 against -0 %u, with a NaN %u",
              g_cover.nans, g_cover.signalling, g_cover.zeros, g_cover.whole_beside_tiny, g_cover.trail_same,
              g_cover.trail_zero_pairs, g_cover.trail_nan_pairs);
}

}  // namespace effect_x87c
