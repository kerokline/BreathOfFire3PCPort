// Moved here by tools/move_funcs.py from battle_items.cpp, magic_fx_reached.cpp, magic_lib.cpp (docs/source-layout-round.md).
#include "game/magic/magic_fx_4.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "bof3/symbols.gen.h"
#include "game/battle_items_callees.h"
#include "game/cheats.h"
#include "game/magic_fx_reached_callees.h"
#include "game/magic_harness.h"
#include "game/move_script_bytes.h"
#include "game/platform/x87_ops.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/records_gpu.h"
#include "game/sound.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace {

namespace at = magic_harness::at;

}  // namespace

using namespace battle_items;

using namespace magic_fx_reached;

namespace battle_items {

using move_script::At;

using move_script::Long;

using move_script::SetWord;

using move_script::Word;

}  // namespace battle_items

namespace {

unsigned char* Actor() { return battle_items::At(BattleE2_Owner); }

short S16BattleItems(const unsigned char* at) { return static_cast<short>(battle_items::Word(at)); }

// `fld dword` then the CRT's _ftol 0x5B9550, the low word kept, in x87_ops.h's
// calls (the x87 round): x87::Ftol truncates toward zero to 64 bits, whose NaN
// and out-of-range answer is the integer indefinite 0x8000000000000000 - so 0
// in the low word. `bits` is the float as memory holds it.
std::uint16_t FldFtol16(std::uint32_t bits) {
    return static_cast<std::uint16_t>(bof3::x87::Ftol(bof3::x87::Fld(&bits)));
}

// `mov al, [eax + 8]; add al, dl; push eax`: the actor's animation byte plus
// the offset, in the low byte of the actor's own pointer. In inline assembly
// because clang 22.1.8 folds the C++ spelling of a pointer's high bytes
// merged with a byte read through it (docs/event-ops.md section 8).
std::uint32_t AnimationInPointer(const unsigned char* actor, unsigned offset) {
    std::uint32_t v = Low32(actor);
#if defined(__i386__) || defined(__x86_64__)
    __asm__ volatile("movb 8(%1), %b0\n\taddb %b2, %b0" : "+q"(v) : "r"(actor), "q"(offset) : "memory", "cc");
#elif defined(__aarch64__)
    std::uint32_t byte;   // no byte register: the sum's low 8 bits (addb's) inserted as bits 0..7 of v
    __asm__ volatile("ldrb %w1, [%2, #8]\n\tadd %w1, %w1, %w3\n\tbfi %w0, %w1, #0, #8"
                     : "+r"(v), "=&r"(byte) : "r"(actor), "r"(offset) : "memory");
#else
#error "AnimationInPointer: no byte merge for this architecture"
#endif
    return v;
}

}  // namespace

namespace magic_fx_reached {

using move_script::At;

using move_script::Long;

}  // namespace magic_fx_reached

namespace {

// A .data dispatch table's entry, read as the original reads it.
Handler Entry(std::uint32_t table, unsigned index) {
    return CodeFn(Handler, static_cast<std::uint32_t>(magic_fx_reached::Long(magic_fx_reached::At(table + 4 * index))));
}

void Bump(unsigned char& b, int by) { b = static_cast<unsigned char>(b + by); }

}  // namespace

#define MFX_EXPORT extern "C" __attribute__((disable_tail_calls))

namespace {

using magic_harness::Mem;

using magic_harness::Pointer;

using move_script::Long;

using move_script::SetLong;

using move_script::SetWord;

using move_script::Word;

// The ability path's target and result record (docs/battle_odds.md), which
// MagicFx_ApplyBuff points at the actor for one call and puts back.
constexpr ::bof3::image::Va kResultTarget{0x904B54};   // u8

// kResultRecord: now BattleDamage_Result (symbols.toml). unsigned char *
constexpr ::bof3::image::Va kStatsCopy{0x939F80};      // 32 bytes: the actor's +0xA0 (party) / +0xB0 (enemy)

// The byte FxSize's and FxSizeB's second tables and the dragon form rows are
// indexed by (battle_items.cpp's kFxSizeSelect).
// DragonForm_Current (symbols.toml): the form the member was changed into.
// The buff roll: 0x44FC10(stat), 1 in al when it was resisted - unnamed, the
// engine's (in no group: docs/magic_lib.md section 4).
constexpr ::bof3::image::CodeVa kBuffRoll{bof3::addr::Effect_RollStatStep};   // R3D's (round fourteen, docs/rest_3d.md)

using BuffRollFn = unsigned char (__cdecl*)(unsigned);

// The packet pools' end (Gfx_PacketPools + 0x10000 - 0x54, symbols.toml), per
// buffer, and the frame's depth nodes (Gfx_FrameNodes + 4): 0x38 of 0x30 bytes.
constexpr std::uint32_t kPoolEnd = 0x7F1BAC;

// kDepthCells: now DrawLayers[9] (symbols.toml).
constexpr int kDepths = 0x38;

// The strip's row 2 (Gfx_ClutStrip + 0x400) the CLUT helpers borrow, and the
// same row of the strip as loaded.
// kFxRow: now Gfx_ClutStrip[0x200] (symbols.toml).
// kFxRowSource: now Gfx_ClutStripSource[0x200] (symbols.toml).
constexpr ::bof3::image::Va kEnemyFxSizeB{0x8C5653};   // + 0x8C * the enemy's type: FxSize's byte + 1

short S16MagicLib(const unsigned char* p) { return static_cast<short>(move_script::Word(p)); }

std::int32_t I32(std::uint32_t v) { return static_cast<std::int32_t>(v); }

std::uint32_t U32(const unsigned char* p) { return static_cast<std::uint32_t>(move_script::Long(p)); }

void PutFloat(unsigned char* p, int v) {
    const float f = static_cast<float>(v);
    std::memcpy(p, &f, sizeof f);
}

void BumpMagicLib(unsigned char& b) { b = static_cast<unsigned char>(b + 1); }

std::uint32_t Addr(const void* p) { return Low32(p); }

unsigned char* PartyRecord(unsigned i) { return Mem(::bof3::Img(Party_Members_addr) + i * at::kPartyStride); }

unsigned char* EnemyRecord(unsigned i) { return Mem(::bof3::Img(Battle_Enemies_addr) + (i - 3u) * at::kEnemyStride); }

// An actor's record by the battle index, as the originals index it (0..2 the
// party, 3.. an enemy; unchecked above).
unsigned char* ActorRecord(unsigned i) { return i < 3 ? PartyRecord(i) : EnemyRecord(i); }

// Both popup tasks' tail: while the slot is live and past its first phase,
// the popup drawn with the icon at +4.
void PopupDrawIfShown() {
    const unsigned char* const t = Sprite_Current;
    if (t[0] != 0 && t[1] != 0) MH_CALL(BuffPopup_Draw)(t[4]);
}

// Both starts' end, the actor's position taken: its screen point, lifted 0x18
// and by +0xA; +0x10 (the rise's speed) -14; +9 0; +0xA 1; the phase on.
void PopupSettle() {
    MH_CALL(BattleActor_UpdateScreenXY)();
    rv::Store<unsigned>(rv::Current<records::BattleTask>()->screen_x, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_x) - 0x18u);
    rv::Store<unsigned>(rv::Current<records::BattleTask>()->screen_y, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_y) - Sprite_Current[0xA]);
    rv::Current<records::BattleTask>()->step_z = -14;
    Sprite_Current[9] = 0;
    Sprite_Current[0xA] = 1;
    BumpMagicLib(Sprite_Current[1]);
}

void CopyPosition(const unsigned char* from) {
    rv::Store(rv::Current<records::BattleTask>()->x, rv::As<records::SpriteHead>(from)->x);
    rv::Store(rv::Current<records::BattleTask>()->z, rv::As<records::SpriteHead>(from)->z);
    rv::Store(rv::Current<records::BattleTask>()->height, rv::As<records::SpriteHead>(from)->height);
}

// One of the popup's two quads: a POLY_FT4 at Gfx_PacketNext, 0x30 x +0xA at
// (+0x2E, +0x30) + d, texture page (0x380, 0x100), CLUT (0x10, 0x1FA), the
// icon's cell, shade `shade`; committed to slot 2.
void PopupQuad(const unsigned char* uv, int d, int w, unsigned char shade) {
    unsigned char* const p = Gfx_PacketNext;
    MH_CALL(Gpu_SetPolyFT4)(p);
    PutFloat(p + 0x08, S16MagicLib(Sprite_Current + 0x2E) + d);
    PutFloat(p + 0x0C, S16MagicLib(Sprite_Current + 0x30) + d);
    PutFloat(p + 0x18, S16MagicLib(Sprite_Current + 0x2E) + w);
    PutFloat(p + 0x1C, S16MagicLib(Sprite_Current + 0x30) + d);
    PutFloat(p + 0x28, S16MagicLib(Sprite_Current + 0x2E) + d);
    PutFloat(p + 0x2C, S16MagicLib(Sprite_Current + 0x30) + Sprite_Current[0xA] + d);
    PutFloat(p + 0x38, S16MagicLib(Sprite_Current + 0x2E) + w);
    PutFloat(p + 0x3C, S16MagicLib(Sprite_Current + 0x30) + Sprite_Current[0xA] + d);
    rv::Store<unsigned>(rv::As<records::GpuPolyFT4>(p)->tpage, MH_CALL(Gpu_GetTPage)(0, 0, 0x380, 0x100));
    rv::Store<unsigned>(rv::As<records::GpuPolyFT4>(p)->clut, MH_CALL(Gpu_GetClut)(0x10, 0x1FA));
    p[0x14] = uv[0];
    p[0x15] = uv[2];
    p[0x24] = static_cast<unsigned char>(uv[0] + 0x30);
    p[0x25] = uv[2];
    p[0x34] = uv[0];
    p[0x35] = static_cast<unsigned char>(Sprite_Current[0xA] + uv[2]);
    p[0x44] = static_cast<unsigned char>(uv[0] + 0x30);
    p[0x45] = static_cast<unsigned char>(Sprite_Current[0xA] + uv[2]);
    p[4] = p[5] = p[6] = shade;
    MH_CALL(Gfx_CommitPrim)(2, 0x48);
}

// The record's CLUT cell in Gfx_ClutStrip: +0x28 the kind (unchecked: 5..7
// divide by zero, 8.. read past the tables), +0x27 the index, split by the
// kind's divisor into a row and a column times the kind's multiplier (a byte
// each), the row 0x10 on when +0x24 has bit 2.
unsigned ClutCell(const unsigned char* s, const char* who) {
    const unsigned kind = s[0x28];
    const unsigned index = s[0x27];
    const unsigned divisor = SpriteClut_Divisors[kind];
    if (divisor == 0) bof3::Fatal("%s: sprite kind %u has divisor 0 - the original divides by zero", who, kind);
    auto row = static_cast<unsigned char>(index / divisor);
    const auto col = static_cast<unsigned char>((index % divisor) * SpriteClut_Mults[kind]);
    if (s[0x24] & 4) row = static_cast<unsigned char>(row + 0x10);
    return row * 0x100u + col;
}

unsigned char* StripWord(unsigned i) { return reinterpret_cast<unsigned char*>(Gfx_ClutStrip + i); }

// Sprite_Current moved by `speed` along in[] normalised: x and z by
// (n * speed) >> 3, the height word +0x3E by (n * speed) >> 11. Sprite_Current
// is read again after the normalisation (and for each field).
void StepAlong(const std::int32_t* in, int speed) {
    short out[4] = {};
    MH_CALL(Gte_VectorNormalS)(in, out);
    const auto s = static_cast<std::uint32_t>(static_cast<short>(speed));
    rv::Store(rv::Current<records::BattleTask>()->x, I32(U32(Sprite_Current + 0x34) + static_cast<std::uint32_t>(
                                                                          I32(static_cast<std::uint32_t>(out[0]) * s) >> 3)));
    rv::Store(rv::Current<records::BattleTask>()->z, I32(U32(Sprite_Current + 0x38) + static_cast<std::uint32_t>(
                                                                          I32(static_cast<std::uint32_t>(out[1]) * s) >> 3)));
    rv::Store<unsigned>(rv::Current<records::BattleTask>()->height_whole, rv::Current<records::BattleTask>()->height_whole + static_cast<unsigned>(I32(static_cast<std::uint32_t>(out[2]) * s) >> 11));
}

// The three near tests' shared first two: |a - b + size / 2| within size,
// unsigned, on x and z.
bool NearXZ(const unsigned char* sc, std::uint32_t x, std::uint32_t z, std::uint32_t size) {
    const std::uint32_t half = size >> 1;
    if (U32(sc + 0x34) - x + half > size) return false;
    return U32(sc + 0x38) - z + half <= size;
}

}  // namespace

#define MLIB_EXPORT extern "C" __attribute__((disable_tail_calls))

// original 0x4FAFF0: the dim task (kind 1, parameter 0x43): a jmp through
// FxDim_Phases 0x65C3A0 by +1, read in place, unchecked (entry 0 is
// 0x4332E0, group CE's; the fifth word is 0).
MFX_EXPORT void __cdecl FxDim_Dispatch(void) { Entry(::bof3::Img(FxDim_Phases_addr), Sprite_Current[1])(); }

// original 0x4FB010: +9 down; at -6 the phase on; the map's CLUTs tinted by
// +9 (signed).
MFX_EXPORT void __cdecl FxDim_Down(void) {
    Bump(Sprite_Current[9], -1);
    unsigned char* const sc = Sprite_Current;
    if (sc[9] == 0xFA) Bump(sc[1], 1);
    magic_fx_reached::g.tint_clut(static_cast<signed char>(Sprite_Current[9]));
}

// original 0x4FB050: held until 0x904AA8 bit 2 (the effect is done), then
// the phase on.
MFX_EXPORT void __cdecl FxDim_Hold(void) {
    if (magic_fx_reached::At(::bof3::Img(magic_fx_reached::at::kFlags))[0] & 4) Bump(Sprite_Current[1], 1);
}

// original 0x4FB070: +9 up; at 0 the task freed; the CLUTs tinted by +9
// (signed), read after the free.
MFX_EXPORT void __cdecl FxDim_Up(void) {
    Bump(Sprite_Current[9], 1);
    if (Sprite_Current[9] == 0) magic_fx_reached::g.free_current();
    magic_fx_reached::g.tint_clut(static_cast<signed char>(Sprite_Current[9]));
}

// original 0x4FB0A0: the buff popup's task (kind 1, parameter 0x48 - made by
// MagicFx_BuffPopup). Its phase +1 through a four-entry table the original
// builds on its stack - BuffPopup_Start, _Rise, _Fall, _End - then, with the
// slot still live (+0) and past phase 0 (+1, read after the phase), the draw
// of the icon at +4. The index is not checked by the original: 4..255 would
// call through its own stack; ours aborts.
MLIB_EXPORT void __cdecl BuffPopup_Task(void) {
    static constexpr std::uint32_t kPhases[4] = {bof3::addr::BuffPopup_Start, bof3::addr::BuffPopup_Rise,
                                                 bof3::addr::BuffPopup_Fall, bof3::addr::BuffPopup_End};
    const unsigned phase = Sprite_Current[1];
    if (phase >= 4) bof3::Fatal("BuffPopup_Task: phase %u, past the four-entry table", phase);
    magic_harness::Phase(kPhases[phase])();
    PopupDrawIfShown();
}

// original 0x4FB100: +9 down (the delay the maker set to 1); at 0 the owner's
// (0x93B940, read again for each) position +0x34 / +0x38 / +0x3C to the task,
// then its screen point lifted (PopupSettle).
MLIB_EXPORT void __cdecl BuffPopup_Start(void) {
    Sprite_Current[9] = static_cast<unsigned char>(Sprite_Current[9] - 1);
    if (Sprite_Current[9] != 0) return;
    rv::Store(rv::Current<records::BattleTask>()->x, rv::As<records::SpriteHead>(Pointer(::bof3::Img(BattleE2_Owner_addr)))->x);
    rv::Store(rv::Current<records::BattleTask>()->z, rv::As<records::SpriteHead>(Pointer(::bof3::Img(BattleE2_Owner_addr)))->z);
    rv::Store(rv::Current<records::BattleTask>()->height, rv::As<records::SpriteHead>(Pointer(::bof3::Img(BattleE2_Owner_addr)))->height);
    PopupSettle();
}

// original 0x4FB190: the rise. +0xA (the quad's height) up to 8; the speed
// +0x10 += 2 and the screen y +0x30 += its low word; +9 up, at 12 the speed
// -6 and the phase on.
MLIB_EXPORT void __cdecl BuffPopup_Rise(void) {
    unsigned char* const t = Sprite_Current;
    records::BattleTask* const tt = rv::As<records::BattleTask>(t);
    if (t[0xA] < 8) BumpMagicLib(t[0xA]);
    tt->step_z = tt->step_z + 2;
    rv::Store<unsigned>(tt->screen_y, static_cast<std::uint16_t>(tt->screen_y) + static_cast<std::uint16_t>(tt->step_z));
    BumpMagicLib(t[9]);
    if (t[9] == 0xC) {
        tt->step_z = -6;
        BumpMagicLib(t[1]);
    }
}

// original 0x4FB1F0: the bounce. The speed +0x10 += 2, the screen y += its
// low word; +9 up, at 16 the phase on.
MLIB_EXPORT void __cdecl BuffPopup_Fall(void) {
    unsigned char* const t = Sprite_Current;
    records::BattleTask* const tt = rv::As<records::BattleTask>(t);
    tt->step_z = tt->step_z + 2;
    rv::Store<unsigned>(tt->screen_y, static_cast<std::uint16_t>(tt->screen_y) + static_cast<std::uint16_t>(tt->step_z));
    BumpMagicLib(t[9]);
    if (t[9] == 0x10) BumpMagicLib(t[1]);
}

// original 0x4FB230: the hold. +9 up; at 28 the owner's +0xB (its count of
// live children) down and the slot freed (a tail jmp).
MLIB_EXPORT void __cdecl BuffPopup_End(void) {
    BumpMagicLib(Sprite_Current[9]);
    if (Sprite_Current[9] != 0x1C) return;
    unsigned char* const owner = Pointer(::bof3::Img(BattleE2_Owner_addr));
    owner[0xB] = static_cast<unsigned char>(owner[0xB] - 1);
    MH_CALL(BattleTask_FreeCurrent)();
}

// original 0x4FB260: the other popup task (kind 1, parameter 2), placed by
// an actor index rather than the owner: its table is BuffPopupAt_Start and
// the popup's own rise, fall and end. As BuffPopup_Task otherwise.
MLIB_EXPORT void __cdecl BuffPopupAt_Task(void) {
    static constexpr std::uint32_t kPhases[4] = {bof3::addr::BuffPopupAt_Start, bof3::addr::BuffPopup_Rise,
                                                 bof3::addr::BuffPopup_Fall, bof3::addr::BuffPopup_End};
    const unsigned phase = Sprite_Current[1];
    if (phase >= 4) bof3::Fatal("BuffPopupAt_Task: phase %u, past the four-entry table", phase);
    magic_harness::Phase(kPhases[phase])();
    PopupDrawIfShown();
}

// original 0x4FB2C0: +9 down; at 0 the position of the actor whose battle
// index is +0xB (0..2 a party record, else an enemy's, unchecked), then as
// BuffPopup_Start.
MLIB_EXPORT void __cdecl BuffPopupAt_Start(void) {
    Sprite_Current[9] = static_cast<unsigned char>(Sprite_Current[9] - 1);
    if (Sprite_Current[9] != 0) return;
    CopyPosition(ActorRecord(Sprite_Current[0xB]));
    PopupSettle();
}

// original 0x4FB3E0: the popup's draw. A draw mode (page 0x15, dither on) to
// slot 2, then two quads of the icon's cell (BuffPopup_IconUV[icon], u at +0
// and v at +2, the index unchecked): the shadow one pixel down and right and
// one wider, shade 1, then the icon, shade 0x80. Each quad's pointer is read
// once from Gfx_PacketNext after the commit before it.
MLIB_EXPORT void __cdecl BuffPopup_Draw(unsigned icon) {
    MH_CALL(Gpu_SetDrawMode)(Gfx_PacketNext, 0, 1, 0x15, 0);
    MH_CALL(Gfx_CommitPrim)(2, 0xC);
    const unsigned char* const uv = BuffPopup_IconUV + (icon & 0xFF) * 4;
    PopupQuad(uv, 1, 0x31, 1);
    PopupQuad(uv, 0, 0x30, 0x80);
}

// original 0x4FB6F0: the buff roll on one actor. The ability path's target
// byte (0x904B54) and result record (0x904B60) are set to the actor's - the
// party record's +0x124, an enemy's +0x104 - and its 32 bytes from +0xA0 /
// +0xB0 copied to 0x939F80; 0x44FC10(stat); both put back. 1 in al when the
// roll answered 0 (not resisted), else 0. The actor unchecked above 2.
MLIB_EXPORT unsigned char __cdecl MagicFx_ApplyBuff(unsigned stat, unsigned actor) {
    const unsigned char kept_target = Mem(::bof3::Img(kResultTarget.v))[0];
    const std::int32_t kept_record = move_script::Long(Mem(::bof3::Img(BattleDamage_Result_addr)));
    const unsigned a = actor & 0xFF;
    Mem(::bof3::Img(kResultTarget.v))[0] = static_cast<unsigned char>(a);
    const unsigned char* stats;
    if (a < 3) {
        move_script::SetLong(Mem(::bof3::Img(BattleDamage_Result_addr)), I32(Addr(PartyRecord(a) + 0x124)));
        stats = PartyRecord(a) + 0xA0;
    } else {
        move_script::SetLong(Mem(::bof3::Img(BattleDamage_Result_addr)), I32(Addr(EnemyRecord(a) + 0x104)));
        stats = EnemyRecord(a) + 0xB0;
    }
    for (unsigned i = 0; i < 32; i += 4) move_script::SetLong(Mem(::bof3::Img(kStatsCopy.v) + i), move_script::Long(stats + i));
    const unsigned char resisted = MH_AT(BuffRollFn, kBuffRoll.v)(stat);
    Mem(::bof3::Img(kResultTarget.v))[0] = kept_target;
    move_script::SetLong(Mem(::bof3::Img(BattleDamage_Result_addr)), kept_record);
    return resisted == 0 ? 1 : 0;
}

// original 0x4FB790: the buff and its popup. The stat MagicFx_BuffStats[kind
// & 3] rolled (MagicFx_ApplyBuff) on `who` - an enemy (who + 3) when the
// target byte 0x904B44 has bit 6, else the party's `who`; then a popup task
// (kind 1, parameter 0x48, BuffPopup_Task) whose owner is Sprite_Current (read
// after the create), +4 the icon - `kind`, or 8 when resisted -, +9 1, +0xA 0.
// The slot is not tested (0xFF writes past the slots).
MLIB_EXPORT void __cdecl MagicFx_BuffPopup(unsigned kind, unsigned who) {
    const unsigned char target = Mem(::bof3::Img(magic_harness::at::kTarget))[0];
    const unsigned stat = MagicFx_BuffStats[kind & 3];
    const unsigned char applied =
        MH_CALL(MagicFx_ApplyBuff)(stat, (target & 0x40) ? static_cast<unsigned char>(who + 3) : who);
    const unsigned char icon = applied != 0 ? static_cast<unsigned char>(kind) : 8;
    const unsigned slot = MH_CALL(BattleTask_Create)(1, 0x48);
    unsigned char* const t = Mem(::bof3::Img(BattleTask_Slots_addr) + (slot & 0xFF) * magic_harness::at::kTaskStride);
    move_script::SetLong(t + 0x80, I32(Addr(Sprite_Current)));
    t[4] = icon;
    t[9] = 1;
    t[0xA] = 0;
}

// original 0x4FB830 (PSX 0x800ABEC0): with Sprite_Current the effect's actor
// (0x93B940) for the call and put back after, a party member (0x904B34 below
// 3) gets Sprite_SetAnimation(its +8 + offset), an enemy 0x435A20(the index,
// arg). As the original has it: the animation byte goes in the low byte of
// the actor's own pointer, pushed whole; the enemy's index in the low byte of
// the caller's ecx (0x435A20 reads only that byte).
extern "C" void __cdecl BattleActor_SetAnimation(unsigned offset, unsigned arg) {
    const unsigned char index = battle_items::At(::bof3::Img(battle_items::at::kActorIndex.v))[0];
    unsigned char* const actor = Actor();
    unsigned char* const saved = Sprite_Current;
    Sprite_Current = actor;
    if (index < 3) battle_items::g.set_animation(AnimationInPointer(actor, offset));
    else battle_items::g.enemy_animation(index, arg);
    Sprite_Current = saved;
}

// original 0x4FB880: `count` primitives of `size` bytes from `prims` linked
// into one depth of the frame's nodes, the one of the largest key first. The
// depth: hi(z) - (lo(z) == 0) - (lo(x) == 0) + hi(x) - MapView_Origin's two
// words + bias + 2 (hi a dword's upper word signed, lo its lower). Past
// 0..0x37, or with the next primitive of `size` not fitting before the pool's
// end, the `count` primitives are given back (Gfx_PacketNext -= count *
// size). Else `count` times: the largest key (signed, the first of equals)
// is taken; a zero key links nothing; else it is zeroed and its primitive
// linked (Gpu_LinkPrim(the node's head, primitive)) and made the head, the
// node's address computed again after the link (Gfx_BufferIndex re-read).
MLIB_EXPORT void __cdecl MagicFx_LinkByDepth(unsigned x, unsigned z, int* keys, unsigned prims, unsigned count,
                                             unsigned size, unsigned bias) {
    const auto hi = [](std::uint32_t v) { return static_cast<int>(static_cast<short>(v >> 16)); };
    const auto lo_zero = [](std::uint32_t v) { return (v & 0xFFFF) == 0 ? 1 : 0; };
    const int depth = hi(z) - lo_zero(z) - lo_zero(x) - MapView_Origin[1] -
                      MapView_Origin[0] + hi(x) + static_cast<int>(bias & 0xFF) + 2;
    const unsigned n = count & 0xFF;
    const unsigned sz = size & 0xFF;
    unsigned char* const next_cell = reinterpret_cast<unsigned char*>(&Gfx_PacketNext);
    if (depth < 0 || depth >= kDepths ||
        ::bof3::Img(kPoolEnd) + (static_cast<std::uint32_t>(Gfx_BufferIndex) << 16) <= U32(next_cell) + sz) {
        move_script::SetLong(next_cell, I32(U32(next_cell) - n * sz));
        return;
    }
    const std::uint32_t row = static_cast<std::uint32_t>(depth) * 6;
    for (unsigned left = n; left != 0; --left) {
        unsigned best = 0;
        for (unsigned i = 0; i < n; ++i)
            if (keys[best] < keys[i]) best = i;
        if (keys[best] == 0) continue;
        const std::uint32_t prim = prims + sz * best;
        keys[best] = 0;
        unsigned char* const head = Mem(::bof3::Img(DrawLayers_addr) + 0x24 + (Gfx_BufferIndex + row) * 8);
        MH_CALL(Gpu_LinkPrim)(Wide(std::uint32_t*, U32(head)), prim);
        move_script::SetLong(Mem(::bof3::Img(DrawLayers_addr) + 0x24 + (Gfx_BufferIndex + row) * 8), I32(prim));
    }
}

// original 0x4FB9F0: Sprite_Current one step of `speed` (a short) toward the
// sprite `to`: the difference to its x / z (sar 9 of the difference) and
// height (sar 1 of the difference of the words +0x3E), normalised
// (Gte_VectorNormalS), then StepAlong.
MLIB_EXPORT void __cdecl MagicFx_StepToward(const unsigned char* to, int speed) {
    const unsigned char* const sc = Sprite_Current;
    const std::int32_t in[3] = {I32(U32(to + 0x34) - U32(sc + 0x34)) >> 9, I32(U32(to + 0x38) - U32(sc + 0x38)) >> 9,
                        (static_cast<int>(S16MagicLib(to + 0x3E)) - S16MagicLib(sc + 0x3E)) >> 1};
    StepAlong(in, speed);
}

// original 0x4FBA90: the same toward a point in the effects' space (x, z, y:
// a VECTOR by value; its fourth word is not read), the sprite's side
// (+0x34 sar 9) - 0x4000, (+0x38 sar 9) - 0x4000 and (s16 +0x3E) sar 1.
MLIB_EXPORT void __cdecl MagicFx_StepTowardPoint(unsigned x, unsigned z, unsigned y, unsigned pad, int speed) {
    (void)pad;
    const unsigned char* const sc = Sprite_Current;
    const records::BattleTask* const tsc = rv::AsConst<records::BattleTask>(sc);
    const std::int32_t in[3] = {I32(x - static_cast<std::uint32_t>((tsc->x >> 9) - 0x4000)),
                        I32(z - static_cast<std::uint32_t>((tsc->z >> 9) - 0x4000)),
                        I32(y - static_cast<std::uint32_t>(S16MagicLib(sc + 0x3E) >> 1))};
    StepAlong(in, speed);
}

// original 0x4FBB40: Sprite_Current moved by `radius` at the angle toward
// the sprite `to` (Math_Ratan2(dz, dx), as floats) plus `offset`, the angle
// masked to 12 bits: x += (cos * radius) >> 12, z += (sin * radius) >> 12. The
// angle is answered. Each field's slot pointer is read before the cosine /
// sine, the field after.
MLIB_EXPORT int __cdecl MagicFx_StepAround(const unsigned char* to, int radius, int offset) {
    const unsigned char* const sc = Sprite_Current;
    const int dx = I32(U32(to + 0x34) - U32(sc + 0x34));
    const int dz = I32(U32(to + 0x38) - U32(sc + 0x38));
    const int angle = static_cast<int>(static_cast<std::uint32_t>(MH_CALL(Math_Ratan2)(static_cast<float>(dz),
                                                                                       static_cast<float>(dx)) +
                                                                  static_cast<std::uint32_t>(offset)) &
                                       0xFFF);
    unsigned char* const px = Sprite_Current + 0x34;
    const std::uint32_t c = static_cast<std::uint32_t>(MH_CALL(Math_Cos)(angle));
    move_script::SetLong(px, I32(U32(px) + static_cast<std::uint32_t>(I32(c * static_cast<std::uint32_t>(radius)) >> 12)));
    unsigned char* const pz = Sprite_Current + 0x38;
    const std::uint32_t s = static_cast<std::uint32_t>(MH_CALL(Math_Sin)(angle));
    move_script::SetLong(pz, I32(U32(pz) + static_cast<std::uint32_t>(I32(s * static_cast<std::uint32_t>(radius)) >> 12)));
    return angle;
}

// original 0x4FBBD0: 1 when Sprite_Current is within the box of `size`
// around the sprite `other`: x and z (NearXZ), and ((size >> 9) - other's
// word +0x3E + ours) & 0xFFFF at most size >> 8; else 0. Only Sprite_Current's
// head is read (+0x34, +0x38, +0x3E), so it reads as SpriteHead, not
// BattleTask (C2 audit bm doubt 5); MagicFx_NearPoint3D below the same.
MLIB_EXPORT int __cdecl MagicFx_NearSprite3D(const unsigned char* other, unsigned size) {
    const unsigned char* const sc = Sprite_Current;
    if (!NearXZ(sc, U32(other + 0x34), U32(other + 0x38), size)) return 0;
    const std::uint32_t h = ((size >> 9) - move_script::Word(other + 0x3E) + rv::As<records::SpriteHead>(sc)->height_whole) & 0xFFFF;
    return h <= (size >> 8) ? 1 : 0;
}

// original 0x4FBC30: the same on x and z only.
MLIB_EXPORT int __cdecl MagicFx_NearSprite(const unsigned char* other, unsigned size) {
    return NearXZ(Sprite_Current, U32(other + 0x34), U32(other + 0x38), size) ? 1 : 0;
}

// original 0x4FBC70: MagicFx_NearSprite3D against a point: x, z, and the
// height the upper word of `yw` (a sprite's dword +0x3C passed whole).
MLIB_EXPORT int __cdecl MagicFx_NearPoint3D(unsigned x, unsigned z, unsigned yw, unsigned size) {
    const unsigned char* const sc = Sprite_Current;
    if (!NearXZ(sc, x, z, size)) return 0;
    const std::uint32_t h = ((size >> 9) + rv::As<records::SpriteHead>(sc)->height_whole - (yw >> 16)) & 0xFFFF;
    return h <= (size >> 8) ? 1 : 0;
}

// original 0x4FBCD0: MagicFx_NearSprite against a point.
MLIB_EXPORT int __cdecl MagicFx_NearPoint(unsigned x, unsigned z, unsigned size) {
    return NearXZ(Sprite_Current, x, z, size) ? 1 : 0;
}

// original 0x4FBD10 (PSX 0x800AC68C): Sprite_Current's screen point. The
// actor's (x >> 9 - 0x4000, z >> 9 - 0x4000, -(height / 2)) projected into a
// TILE_1 at Gfx_PacketNext - never committed, used for its vertex - and the
// float x / y truncated (the CRT's _ftol) to +0x2E / +0x30. The PSX reads the
// integer screen point back the same way.
extern "C" void __cdecl BattleActor_UpdateScreenXY(void) {
    const unsigned char* const sc = Sprite_Current;
    unsigned char* const p = Gfx_PacketNext;
    short v[4];
    v[0] = static_cast<short>((battle_items::Long(sc + 0x34) >> 9) - 0x4000);
    v[1] = static_cast<short>((battle_items::Long(sc + 0x38) >> 9) - 0x4000);
    v[2] = static_cast<short>(-(S16BattleItems(sc + 0x3E) / 2));
    v[3] = 0;
    battle_items::g.set_tile1(p);
    std::int32_t depth, flag;
    battle_items::g.rtp(v, reinterpret_cast<float*>(p + 8), &depth, &flag);
    battle_items::g.store_depth(reinterpret_cast<float*>(p + 0x10));
    battle_items::SetWord(Sprite_Current + 0x2E, FldFtol16(static_cast<std::uint32_t>(battle_items::Long(p + 8))));
    battle_items::SetWord(Sprite_Current + 0x30, FldFtol16(static_cast<std::uint32_t>(battle_items::Long(p + 0xC))));
}

// original 0x4FBDB0 (PSX 0x800AC73C): unless actor `index` is out
// (0x4456C0), a party member with +0x90 bit 7 or an enemy with +0x92 bit 7
// is tinted (-6, -10, 0, 0): pushed as dwords, of which Sprite_SetTint reads
// the low bytes 0xFA and 0xF6 - all that is passed here (docs/macos-round.md,
// "Narrow parameters through wide pointers").
extern "C" void __cdecl BattleActor_Flash(unsigned index) {
    if (battle_items::g.is_out(index) != 0) return;
    const unsigned i = index & 0xFF;
    if (i < 3) {
        unsigned char* const r = battle_items::At(::bof3::Img(Party_Members_addr) + i * battle_items::at::kPartyStride);
        if (r[0x90] & 0x80) battle_items::g.set_tint(r, 0xFA, 0xF6, 0, 0);
        return;
    }
    unsigned char* const r = battle_items::At(::bof3::Img(Battle_Enemies_addr) + (i - 3) * battle_items::at::kEnemyStride);
    if (r[0x92] & 0x80) battle_items::g.set_tint(r, 0xFA, 0xF6, 0, 0);
}

// original 0x4FBE30: bit 15 (the semi-transparency bit) set on the record's
// CLUT (ClutCell) entries 1 .. count - 1, count SpriteClut_Counts[kind] * 16
// (the kind re-read each entry); Gfx_ClutStripDirty 1.
MLIB_EXPORT void __cdecl SpriteClut_SetStp(const unsigned char* s) {
    const unsigned cell = ClutCell(s, "SpriteClut_SetStp");
    for (unsigned i = 1; i < SpriteClut_Counts[s[0x28]] * 16u; ++i) StripWord(cell + i)[1] |= 0x80;
    Gfx_ClutStripDirty = 1;
}

// original 0x4FBED0: the record's CLUT entry 31 zeroed; Gfx_ClutStripDirty 1.
MLIB_EXPORT void __cdecl SpriteClut_ClearEntry31(const unsigned char* s) {
    const unsigned cell = ClutCell(s, "SpriteClut_ClearEntry31");
    Gfx_ClutStripDirty = 1;
    move_script::SetWord(StripWord(cell + 31), 0);
}

// original 0x4FBF50: the record's CLUT, count entries (as SpriteClut_SetStp),
// copied word by word upward to the strip's row 2 (0x80F980), as the loop
// does (kinds 0..4's cells tile the strip, so a source never half-overlaps
// row 2); Gfx_ClutStripDirty 1; the kind's divisor * 2 answered.
MLIB_EXPORT unsigned __cdecl SpriteClut_CopyToFxRow(const unsigned char* s) {
    const unsigned cell = ClutCell(s, "SpriteClut_CopyToFxRow");
    for (unsigned i = 0; i < SpriteClut_Counts[s[0x28]] * 16u; ++i)
        move_script::SetWord(Mem(::bof3::Img(Gfx_ClutStrip_addr) + 0x400 + 2 * i), move_script::Word(StripWord(cell + i)));
    Gfx_ClutStripDirty = 1;
    return SpriteClut_Divisors[s[0x28]] * 2u;
}

// original 0x4FC000: the strip's row 2 (256 entries) put back from the strip
// as loaded (Gfx_ClutStripSource); Gfx_ClutStripDirty 1.
MLIB_EXPORT void __cdecl SpriteClut_RestoreFxRow(void) {
    for (unsigned i = 0; i < 0x200; i += 2) move_script::SetWord(Mem(::bof3::Img(Gfx_ClutStrip_addr) + 0x400 + i), move_script::Word(Mem(::bof3::Img(Gfx_ClutStripSource_addr) + 0x400 + i)));
    Gfx_ClutStripDirty = 1;
}

// original 0x4FC030 (PSX 0x800ACBC0): the acting actor's sound. A party
// member becomes Field_State, then its sound `first` + 1 (unless first is 0)
// and `second` (unless 0) through 0x446A50; an enemy plays its record's cue
// word (+0xF8's) through 0x437450 when 0x904AAA is set, else Sound_PlayById
// 0x600 + 2 * its type byte +0xF0. The arguments' low bytes are what is read.
extern "C" void __cdecl BattleActor_PlaySound(unsigned first, unsigned second) {
    const unsigned char index = battle_items::At(::bof3::Img(battle_items::at::kActorIndex.v))[0];
    if (index < 3) {
        Field_State = battle_items::At(::bof3::Img(Party_Members_addr) + index * battle_items::at::kPartyStride);
        const auto a = static_cast<unsigned char>(first);
        if (a != 0) battle_items::g.actor_sound(static_cast<unsigned char>(a + 1));
        if (static_cast<unsigned char>(second) != 0) battle_items::g.actor_sound(second);
        return;
    }
    auto* const enemy_rec = rv::AsConst<records::BattleEnemy>(battle_items::At(::bof3::Img(Battle_Enemies_addr) + (index - 3u) * battle_items::at::kEnemyStride));
    if (EventBattle_Id != 0) {
        const auto* const cue = Wide(const unsigned char*, static_cast<std::int32_t>(enemy_rec->cue_table));
        battle_items::g.enemy_sound(battle_items::Word(cue));
    } else {
        battle_items::g.play_by_id(enemy_rec->data_id * 2u + 0x600);
    }
}

// original 0x4FC0E0: Sprite_Current to the centre of the target's side: with
// both bits 6 and 7 of the target byte 0x904B44 (read once) nothing; bit 6 the
// eight enemies, else the three party members; of those not out
// (Battle_ActorIsOut, the record read after), the mean of x sar 9 (then shl
// 9), z the same, and the height word, each a signed division. With every
// one out the original divides by zero; ours aborts.
MLIB_EXPORT void __cdecl MagicFx_CenterOnSide(void) {
    const unsigned char target = Mem(::bof3::Img(magic_harness::at::kTarget))[0];
    if ((target & 0xC0) == 0xC0) return;
    std::uint32_t sx = 0, sz = 0, sy = 0;
    int n = 0;
    const bool enemies = (target & 0x40) != 0;
    for (unsigned i = 0; i < (enemies ? 8u : 3u); ++i) {
        const unsigned actor = enemies ? i + 3 : i;
        if (MH_CALL(Battle_ActorIsOut)(actor) != 0) continue;
        const unsigned char* const r = ActorRecord(actor);
        sx += static_cast<std::uint32_t>(rv::As<records::SpriteHead>(r)->x >> 9);
        sz += static_cast<std::uint32_t>(rv::As<records::SpriteHead>(r)->z >> 9);
        sy += static_cast<std::uint32_t>(static_cast<int>(S16MagicLib(r + 0x3E)));
        ++n;
    }
    if (n == 0) bof3::Fatal("MagicFx_CenterOnSide: every actor of the side is out - the original divides by zero");
    // SpriteHead, not BattleTask: Boss38_Setup runs this on enemy object 7 (B1 magic audit W1).
    rv::Store(rv::Current<records::SpriteHead>()->x, I32(static_cast<std::uint32_t>(I32(sx) / n) << 9));
    rv::Store(rv::Current<records::SpriteHead>()->z, I32(static_cast<std::uint32_t>(I32(sz) / n) << 9));
    rv::Store<unsigned>(rv::Current<records::SpriteHead>()->height_whole, static_cast<unsigned>(I32(sy) / n));
}

// original 0x4FC1F0: the acting actor's effect size (callers store it to
// Sprite_Current +9, which the effect draws scale by). A party member: the
// byte of 0x65C3F8 by 0x904B89 when its +0x134 has bit 1, else of 0x65C3EC by
// its +0x89; an enemy: the byte at 0x8C5652 + 0x8C * its type. Only al is
// defined in the original's answer; all ten callers store al.
extern "C" unsigned char __cdecl BattleActor_FxSize(void) {
    const unsigned char index = battle_items::At(::bof3::Img(battle_items::at::kActorIndex.v))[0];
    if (index < 3) {
        const unsigned char* const r = battle_items::At(::bof3::Img(Party_Members_addr) + index * battle_items::at::kPartyStride);
        if (r[0x134] & 2) return battle_items::At(::bof3::Img(battle_items::at::kFxSizeAltTable.v))[DragonForm_Current];
        return battle_items::At(::bof3::Img(battle_items::at::kFxSizeTable.v))[r[0x89]];
    }
    const unsigned char type = battle_items::At(::bof3::Img(Battle_Enemies_addr) + (index - 3u) * battle_items::at::kEnemyStride + 0xF0)[0];
    return battle_items::At(::bof3::Img(battle_items::at::kEnemyFxSize.v) + type * 0x8Cu)[0];
}

// original 0x4FC260: BattleActor_FxSize's twin, one byte on: the acting actor
// (0x904B34) a party member - with its +0x134 bit 1 FxSizeB_AltTable[byte
// 0x904B89], else FxSizeB_Table[its +0x89] -, or an enemy, the byte at
// 0x8C5653 + 0x8C * its type (+0xF0). Answered in al. Its one caller
// (MAGIC009) stores it to +9, as FxSize's do.
MLIB_EXPORT unsigned char __cdecl BattleActor_FxSizeB(void) {
    const unsigned char i = Mem(::bof3::Img(magic_harness::at::kActor))[0];
    if (i < 3) {
        const unsigned char* const r = PartyRecord(i);
        if (r[0x134] & 2) return FxSizeB_AltTable[Mem(::bof3::Img(DragonForm_Current_addr))[0]];
        return FxSizeB_Table[r[0x89]];
    }
    return Mem(::bof3::Img(kEnemyFxSizeB.v) + EnemyRecord(i)[0xF0] * 0x8Cu)[0];
}

// original 0x4FC2D0: Sprite_Current's +0xC and +0x10 (dwords) from the pair
// of shorts MagicFx_DragonFormOffsets[(MagicFx_DragonFormRows[byte 0x904B89] *
// 4 + (+8 & 3)) * 2 ..], both indices unchecked.
MLIB_EXPORT void __cdecl MagicFx_DragonFormOffset(void) {
    const unsigned row = MagicFx_DragonFormRows[Mem(::bof3::Img(DragonForm_Current_addr))[0]] * 4u;
    rv::Store(rv::Current<records::BattleTask>()->step_x, MagicFx_DragonFormOffsets[(row + (Sprite_Current[8] & 3u)) * 2]);
    rv::Store(rv::Current<records::BattleTask>()->step_z, MagicFx_DragonFormOffsets[(row + (Sprite_Current[8] & 3u)) * 2 + 1]);
}

void MagicFx4_Inject() {
    BOF3_INJECT(FxDim_Dispatch);
    BOF3_INJECT(FxDim_Down);
    BOF3_INJECT(FxDim_Hold);
    BOF3_INJECT(FxDim_Up);
    BOF3_INJECT(BuffPopup_Task);
    BOF3_INJECT(BuffPopup_Start);
    BOF3_INJECT(BuffPopup_Rise);
    BOF3_INJECT(BuffPopup_Fall);
    BOF3_INJECT(BuffPopup_End);
    BOF3_INJECT(BuffPopupAt_Task);
    BOF3_INJECT(BuffPopupAt_Start);
    BOF3_INJECT(BuffPopup_Draw);
    BOF3_INJECT(MagicFx_ApplyBuff);
    BOF3_INJECT(MagicFx_BuffPopup);
    BOF3_INJECT(BattleActor_SetAnimation);
    BOF3_INJECT(MagicFx_LinkByDepth);
    BOF3_INJECT(MagicFx_StepToward);
    BOF3_INJECT(MagicFx_StepTowardPoint);
    BOF3_INJECT(MagicFx_StepAround);
    BOF3_INJECT(MagicFx_NearSprite3D);
    BOF3_INJECT(MagicFx_NearSprite);
    BOF3_INJECT(MagicFx_NearPoint3D);
    BOF3_INJECT(MagicFx_NearPoint);
    BOF3_INJECT(BattleActor_UpdateScreenXY);
    BOF3_INJECT(BattleActor_Flash);
    BOF3_INJECT(SpriteClut_SetStp);
    BOF3_INJECT(SpriteClut_ClearEntry31);
    BOF3_INJECT(SpriteClut_CopyToFxRow);
    BOF3_INJECT(SpriteClut_RestoreFxRow);
    BOF3_INJECT(BattleActor_PlaySound);
    BOF3_INJECT(MagicFx_CenterOnSide);
    BOF3_INJECT(BattleActor_FxSize);
    BOF3_INJECT(BattleActor_FxSizeB);
    BOF3_INJECT(MagicFx_DragonFormOffset);
}
