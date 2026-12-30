// Moved here by tools/move_funcs.py from magic_s14.cpp, magic_s15.cpp (docs/source-layout-round.md).
#include "game/magic/chill_ray.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "bof3/symbols.gen.h"
#include "game/draw_pool.h"
#include "game/magic_harness.h"
#include "game/map_rim.h"
#include "game/move_script_bytes.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/records_gpu.h"
#include "game/widescreen.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace {

namespace at = magic_harness::at;

}  // namespace

namespace {

using move_script::Word;

unsigned char* Sc() { return Sprite_Current; }

short S16(const unsigned char* at) { return static_cast<short>(move_script::Word(at)); }

#define S14_AS(type, name) ::magic_harness::Call(reinterpret_cast<type>(reinterpret_cast<void*>(&::name)))

}  // namespace

#define S14_EXPORT extern "C" __attribute__((disable_tail_calls))

namespace {

// The ring's matrix block as the original lays it out on its stack: MATRIX at
// +0x14 of the frame, RotTrans writing its translation at the MATRIX's +0x14.
struct Matrix {
    short m[10];
    std::int32_t t[3];
};

using magic_harness::Mem;

using magic_harness::Pointer;

using move_script::Long;

using move_script::SetLong;

using move_script::SetWord;

// The scratch the overlays keep their working values in: SharedScratch's
// sixteen bytes (0x903850..0x90385F, Scratch_Swap at +0xC; words or dwords by
// function) and the four SVECTORs of Prim_VertexScratch (0x9037A0..0x9037BF).
// Both are read again after every call, as the originals read them.
constexpr ::bof3::image::Va kS{SharedScratch_addr};

unsigned char* Owner() { return Pointer(::bof3::Img(BattleE2_Owner_addr)); }

unsigned char TargetByte() { return Mem(::bof3::Img(at::kTarget))[0]; }

unsigned ActorIndex() { return static_cast<unsigned>(move_script::Long(Mem(::bof3::Img(at::kActor)))) & 0xFF; }

std::uint16_t SW(unsigned k) { return move_script::Word(Mem(::bof3::Img(kS.v) + k)); }

short SS(unsigned k) { return static_cast<short>(SW(k)); }

unsigned char SB(unsigned k) { return Mem(::bof3::Img(kS.v) + k)[0]; }

void SetSW(unsigned k, unsigned v) { move_script::SetWord(Mem(::bof3::Img(kS.v) + k), v & 0xFFFF); }

std::int32_t SD(unsigned k) { return Long(Mem(::bof3::Img(kS.v) + k)); }

std::uint16_t VW(unsigned k) { return Word(Mem(::bof3::Img(Prim_VertexScratch_addr) + k)); }

void SetVW(unsigned k, unsigned v) { SetWord(Mem(::bof3::Img(Prim_VertexScratch_addr) + k), v & 0xFFFF); }

const short* VP(unsigned k) { return reinterpret_cast<const short*>(Mem(::bof3::Img(Prim_VertexScratch_addr) + k)); }

void Inc(unsigned char& b) { b = static_cast<unsigned char>(b + 1); }

void Dec(unsigned char& b) { b = static_cast<unsigned char>(b - 1); }

void AddB(unsigned char& b, unsigned v) { b = static_cast<unsigned char>(b + v); }

std::uint32_t Key(const void* p) { return Low32(p); }

// `imul` then `sar 0xC`: the 32-bit product wraps, the shift is arithmetic.
int Mul12(int a, int b) { return static_cast<int>(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b)) >> 12; }

// `cdq / and edx, 2^n - 1 / add / sar n`: a signed divide by 2^n toward zero.
int DivPow2(int v, unsigned n) {
    const std::uint32_t bias = static_cast<std::uint32_t>(v >> 31) & ((1u << n) - 1);
    return static_cast<int>(static_cast<std::uint32_t>(v) + bias) >> n;
}

// `shl n` on a dword.
int Shl(int v, unsigned n) { return static_cast<int>(static_cast<std::uint32_t>(v) << n); }

unsigned char* TaskSlot(unsigned slot) { return Mem(::bof3::Img(BattleTask_Slots_addr) + slot * at::kTaskStride); }

// The originals index the records by the battle index, unchecked: the enemy's
// by index - 3 (a party index lands below the enemy records).
unsigned char* PartyRecord(unsigned i) { return Mem(::bof3::Img(Party_Members_addr) + i * at::kPartyStride); }

unsigned char* EnemyRecord(unsigned battle_index) {
    return Mem(::bof3::Img(Battle_Enemies_addr) + static_cast<std::uint32_t>(static_cast<int>(battle_index) - 3) * at::kEnemyStride);
}

unsigned NewTask(unsigned parameter) { return MH_CALL(BattleTask_Create)(1, parameter) & 0xFFu; }

bool IsOut(unsigned actor) { return (MH_CALL(Battle_ActorIsOut)(actor & 0xFF) & 0xFFu) != 0; }

// This group's functions called by address, as the originals call them: in
// the game the jmp Inject put there (or Capcom's code under
// BOF3X_ORIGINAL), in the fuzz that address's recorder.
using Fn0 = void (__cdecl*)();

void Call0(std::uint32_t address) { MH_WORD(Fn0, address)(); }

// Capcom's, unnamed, in no group: turns the dx / dz pair +0xC / +0x10 of the
// task it is given by its direction byte +8 (docs/magic_s22.md).
constexpr ::bof3::image::CodeVa kTurnOffset{bof3::addr::Battle_TurnVectorC};

using TaskFn = void (__cdecl*)(unsigned char*);

void Turn(unsigned char* task) { MH_AT(TaskFn, kTurnOffset.v)(task); }

// The phase handlers of other units a table holds (docs/magic_s15.md
// section 3): the engine's below by address; S11's MagicFx_UncountAndFree and
// S12's MagicFx_CountDownRelease, ours now, named in the tables.
constexpr ::bof3::image::CodeVa kScriptUntilDone{bof3::addr::BattleFx_ScriptUntilDone};  // engine: the script ticked, the sprite queued, +2 on at the done flag

[[noreturn]] void PastTable(const char* who, unsigned phase, unsigned entries) {
    bof3::Fatal("%s: phase %u, past the %u-entry table", who, phase, entries);
}

// The callees with the arguments the originals push. Gte_RotTransPers4 gets
// the depth and flag pointers the originals pass; ours reads the first.
using Rtp4Fn = std::int32_t (__cdecl*)(const short*, const short*, const short*, const short*, unsigned char*, unsigned char*,
                               unsigned char*, unsigned char*, std::int32_t*, std::int32_t*);

#define S15_AS(type, name) ::magic_harness::Call(reinterpret_cast<type>(reinterpret_cast<void*>(&::name)))

// The four projected points at +8, +8 + step, +8 + 2 step, +8 + 3 step.
void Rtp4(unsigned char* prim, unsigned step) {
    std::int32_t p, flag;
    S15_AS(Rtp4Fn, Gte_RotTransPers4)(VP(0), VP(8), VP(0x10), VP(0x18), prim + 8, prim + 8 + step, prim + 8 + 2 * step,
                                     prim + 8 + 3 * step, &p, &flag);
}

// A draw-mode packet (tpage `tpage`, dithered) committed to layer `layer`.
void DrawModeCommit(unsigned tpage, unsigned layer) {
    MH_CALL(Gpu_SetDrawMode)(Gfx_PacketNext, 0, 1, tpage, 0);
    MH_CALL(Gfx_CommitPrim)(layer, 0xC);
}

void PushTurnedMatrix(const unsigned char* s, short turn) {
    const short rot[4] = {0, 0, turn, 0};
    short v[4];
    v[0] = static_cast<short>((rv::As<records::SpriteHead>(s)->x >> 9) - 0x4000);
    v[1] = static_cast<short>((rv::As<records::SpriteHead>(s)->z >> 9) - 0x4000);
    v[2] = static_cast<short>(-(S16(s + 0x3E) / 2));
    v[3] = 0;
    Matrix m;
    std::int32_t flag;
    // The original pushes a third argument (the flag) to Gte_RotTrans, which
    // takes two (cdecl: the caller pops it).
    using RotTransFn = void (__cdecl*)(const short*, std::int32_t*, std::int32_t*);
    S15_AS(RotTransFn, Gte_RotTrans)(v, m.t, &flag);
    MH_CALL(Gte_RotMatrix)(rot, m.m);
    MH_CALL(Gte_MulMatrix0)(Camera_Matrix, m.m, m.m);
    MH_CALL(Gte_SetRotMatrix)(reinterpret_cast<const std::uint32_t*>(&m));
    MH_CALL(Gte_SetTransMatrix)(reinterpret_cast<const std::uint32_t*>(&m));
}

// A marker child at an actor's position: kind 1 `parameter`, +0x80 this task,
// +1 2, +3 the actor's number on its side, +4 5, and the record's +0x34 /
// +0x38 / +0x3C, each read after the create; this task's +0xB up.
void MarkAt(const unsigned char* record, unsigned index, unsigned parameter) {
    const unsigned slot = NewTask(parameter);
    unsigned char* const child = TaskSlot(slot);
    records::BattleTask* const tchild = rv::As<records::BattleTask>(child);
    const std::int32_t x = rv::As<records::SpriteHead>(record)->x;
    unsigned char* const s = Sc();
    tchild->owner = static_cast<std::int32_t>(Key(s));
    child[1] = 2;
    child[3] = static_cast<unsigned char>(index);
    child[4] = 5;
    tchild->x = x;
    tchild->z = rv::As<records::SpriteHead>(record)->z;
    rv::Store(tchild->height, rv::As<records::SpriteHead>(record)->height);
    Inc(s[0xB]);
}

}  // namespace

#define S15_EXPORT extern "C" __attribute__((disable_tail_calls))

namespace {

// One point pair of the ray's fan: (sin, cos) of `angle` at the radius SS(4),
// and the height sin(SS(8)) x SS(6), into the vertex at k (0 or 8, x / y / z).
void RayPoint(unsigned k, int angle) {
    int v = MH_CALL(Math_Sin)(angle);
    SetVW(k, static_cast<unsigned>(Mul12(v, SS(4))));
    v = MH_CALL(Math_Cos)(angle);
    SetVW(k + 2, static_cast<unsigned>(Mul12(v, SS(4))));
    v = MH_CALL(Math_Sin)(SS(8));
    SetVW(k + 4, static_cast<unsigned>(Mul12(v, SS(6))));
}

}  // namespace

// original 0x4B6620: the ring's matrix pushed: Camera_Matrix x the rotation
// (0xC00, 0, 0) - a quarter turn back about x, the ring lying flat - with the
// translation RotTrans of (x >> 9 - 0x4000, z >> 9 - 0x4000, -(height / 2))
// from the task's +0x34 / +0x38 / +0x3E, read after the push.
S14_EXPORT void __cdecl TsunamiRing_PushMatrix(void) {
    MH_CALL(Gte_PushMatrix)();
    const short rot[4] = {0xC00, 0, 0, 0};
    short v[4];
    {
        const unsigned char* const s = Sc();
        const records::BattleTask* const ts = rv::AsConst<records::BattleTask>(s);
        v[0] = static_cast<short>((ts->x >> 9) - 0x4000);
        v[1] = static_cast<short>((ts->z >> 9) - 0x4000);
        v[2] = static_cast<short>(-(S16(s + 0x3E) / 2));
        v[3] = 0;
    }
    Matrix m;
    std::int32_t flag;
    // The original pushes a third argument (the flag) to Gte_RotTrans, which
    // takes two (cdecl: the caller pops it).
    using RotTransFn = void (__cdecl*)(const short*, std::int32_t*, std::int32_t*);
    S14_AS(RotTransFn, Gte_RotTrans)(v, m.t, &flag);
    MH_CALL(Gte_RotMatrix)(rot, m.m);
    MH_CALL(Gte_MulMatrix0)(Camera_Matrix, m.m, m.m);
    MH_CALL(Gte_SetRotMatrix)(reinterpret_cast<const std::uint32_t*>(&m));
    MH_CALL(Gte_SetTransMatrix)(reinterpret_cast<const std::uint32_t*>(&m));
}

// original 0x4B66D0: the kind-2 task. A five-entry stack table by +1:
// Chill_Start, MAGIC137's Corona_Wait, Chill_WaitChildren, Chill_SpawnMarks,
// MAGIC131's MagicFx_EndWhenChildrenDone.
S15_EXPORT void __cdecl Chill_Task(void) {
    static constexpr std::uint32_t kPhases[5] = {bof3::addr::Chill_Start, bof3::addr::Corona_Wait,
                                                 bof3::addr::Chill_WaitChildren, bof3::addr::Chill_SpawnMarks,
                                                 bof3::addr::MagicFx_EndWhenChildrenDone};
    const unsigned phase = Sc()[1];
    if (phase >= 5) PastTable("Chill_Task", phase, 5);
    magic_harness::Phase(kPhases[phase])();
}

// original 0x4B6710: +0xB 0, +9 0x18, +1 on; the ray (kind 1, 0x13, +1 0, the
// owner's direction) and the flash (the same, +1 1), each with +0x80 this task
// and counted in +0xB; CLUT row 2 back from its source with the STP bit, and
// the first 32 words of row 26 without it. In an event battle (0x904AAA)
// whose acting enemy's +0x100 is 0x29 (the actor byte 0x904B34 - 3,
// unchecked): a third child whose first 0x80 bytes are that enemy's record,
// +1 3, +2 0, +6 1, +5 0x13, +9 0. BattleTask_Create's 0xFF is not tested.
S15_EXPORT void __cdecl Chill_Start(void) {
    Sc()[0xB] = 0;
    Sc()[9] = 0x18;
    Inc(Sc()[1]);
    {
        const unsigned slot = NewTask(0x13);
        const unsigned char* const owner = Owner();
        unsigned char* const s = Sc();
        unsigned char* const child = TaskSlot(slot);
        records::BattleTask* const tchild = rv::As<records::BattleTask>(child);
        tchild->owner = static_cast<std::int32_t>(Key(s));
        child[1] = 0;
        child[8] = owner[8];
        Inc(s[0xB]);
    }
    {
        const unsigned slot = NewTask(0x13);
        unsigned char* const s = Sc();
        unsigned char* const child = TaskSlot(slot);
        records::BattleTask* const tchild = rv::As<records::BattleTask>(child);
        tchild->owner = static_cast<std::int32_t>(Key(s));
        child[1] = 1;
        Inc(s[0xB]);
    }
    for (unsigned k = 0x200; k < 0x300; ++k) Gfx_ClutStrip[k] = static_cast<unsigned short>(Gfx_ClutStripSource[k] | 0x8000);
    for (unsigned k = 0; k < 0x10; ++k) {
        Gfx_ClutStrip[0x1A00 + k] = Gfx_ClutStripSource[0x1A00 + k];
        Gfx_ClutStrip[0x1A10 + k] = Gfx_ClutStripSource[0x1A10 + k];
    }
    Gfx_ClutStripDirty = 1;
    if (Mem(::bof3::Img(EventBattle_Id_addr))[0] == 0) return;
    if (EnemyRecord(ActorIndex())[0x100] != 0x29) return;
    const unsigned slot = NewTask(0x13);
    unsigned char* const child = TaskSlot(slot);
    const unsigned char* const record = EnemyRecord(ActorIndex());
    // rep movsd: 0x20 dwords, forward, one at a time (the two can overlap: a
    // party actor's "record" lies among the task slots)
    for (unsigned k = 0; k < 0x80; k += 4) SetLong(child + k, Long(record + k));
    child[1] = 3;
    child[2] = 0;
    child[6] = 1;
    child[5] = 0x13;
    child[9] = 0;
}

// original 0x4B6890: once both children have ended (+0xB 0): the target
// flagged 0x40, +9 0x1E, +1 on.
S15_EXPORT void __cdecl Chill_WaitChildren(void) {
    if (Sc()[0xB] != 0) return;
    MH_CALL(Battle_SetTargetFlag40)(TargetByte());
    Sc()[9] = 0x1E;
    Inc(Sc()[1]);
}

// original 0x4B68C0: +9 down; at 0 a marker (kind 1, 0x13, +1 2) at every
// actor of the target's side (0x904B44 bit 0x40: the eight enemies, else the
// three members) that is not out, then +1 on.
S15_EXPORT void __cdecl Chill_SpawnMarks(void) {
    Dec(Sc()[9]);
    if (Sc()[9] != 0) return;
    if (TargetByte() & 0x40) {
        for (unsigned i = 0; i < 8; ++i) {
            if (IsOut(i + 3)) continue;
            MarkAt(EnemyRecord(i + 3), i, 0x13);
        }
    } else {
        for (unsigned i = 0; i < 3; ++i) {
            if (IsOut(i)) continue;
            MarkAt(PartyRecord(i), i, 0x13);
        }
    }
    Inc(Sc()[1]);
}

// original 0x4B6A40: the children's kind-1 task, a jmp through
// ChillChild_Kinds (four entries: the ray, the flash, the marker, the enemy
// copy) by +1, unchecked.
S15_EXPORT void __cdecl ChillChild_Task(void) {
    static constexpr std::uint32_t kKinds[4] = {bof3::addr::ChillRay_Run, bof3::addr::ChillFlash_Run,
                                                bof3::addr::ChillMark_Run, bof3::addr::ChillEnemy_Task};
    const unsigned phase = Sc()[1];
    if (phase >= 4) PastTable("ChillChild_Task", phase, 4);
    magic_harness::Phase(kKinds[phase])();
}

// original 0x4B6A60: a call through ChillRay_Steps (four entries: _Start,
// _Grow, _Shrink, MAGIC137's CoronaRay_Advance) by +2; then while +0 is set
// the ray's matrix, the ray, the matrix popped (a tail jmp).
S15_EXPORT void __cdecl ChillRay_Run(void) {
    static constexpr std::uint32_t kSteps[4] = {bof3::addr::ChillRay_Start, bof3::addr::ChillRay_Grow,
                                                bof3::addr::ChillRay_Shrink, bof3::addr::CoronaRay_Advance};
    const unsigned phase = Sc()[2];
    if (phase >= 4) PastTable("ChillRay_Run", phase, 4);
    magic_harness::Phase(kSteps[phase])();
    if (Sc()[0] == 0) return;
    Call0(bof3::addr::ChillRay_PushMatrix);
    Call0(bof3::addr::ChillRay_Draw);
    MH_CALL(Gte_PopMatrix)();
}

// original 0x4B6A90: the task to the side's centre; the offset (-0x40000, 0)
// turned by the direction, from the field's kind-2 point; sound effect 0x100;
// +0x14 0x2FFF, +0xB 0x34, +9 0, +0xA 0x10, +2 on.
S15_EXPORT void __cdecl ChillRay_Start(void) {
    MH_CALL(MagicFx_CenterOnSide)();
    rv::Store(rv::Current<records::BattleTask>()->step_x, static_cast<std::int32_t>(0xFFFC0000u));
    rv::Current<records::BattleTask>()->step_z = 0;
    Turn(Sc());
    {
        unsigned char* const t = Sc();
        records::BattleTask* const tt = rv::As<records::BattleTask>(t);
        tt->x = static_cast<std::int32_t>(static_cast<std::uint32_t>(tt->step_x) +
                                                    static_cast<std::uint32_t>(Field_Kind2X));
    }
    {
        unsigned char* const t = Sc();
        records::BattleTask* const tt = rv::As<records::BattleTask>(t);
        tt->z = static_cast<std::int32_t>(static_cast<std::uint32_t>(tt->step_z) +
                                                    static_cast<std::uint32_t>(Field_Kind2Z));
    }
    MH_CALL(Sound_PlayEffect)(0x100);
    rv::Store(rv::Current<records::BattleTask>()->step_y, 0x2FFF);
    Sc()[0xB] = 0x34;
    Sc()[9] = 0;
    Sc()[0xA] = 0x10;
    Inc(Sc()[2]);
}

// original 0x4B6B20: the angle +0xB on by (+9 >> 6) + 1; on odd frames the
// height +0xA up; +9 up by 2; at 0xC0 +2 on.
S15_EXPORT void __cdecl ChillRay_Grow(void) {
    {
        unsigned char* const s = Sc();
        AddB(s[0xB], static_cast<unsigned>(s[9] >> 6) + 1);
    }
    if (static_cast<unsigned char>(Frame_Counter) & 1) Inc(Sc()[0xA]);
    AddB(Sc()[9], 2);
    if (Sc()[9] == 0xC0) Inc(Sc()[2]);
}

// original 0x4B6B70: as _Grow with the height down and +9 down by 2; at 0x60
// +2 on.
S15_EXPORT void __cdecl ChillRay_Shrink(void) {
    {
        unsigned char* const s = Sc();
        AddB(s[0xB], static_cast<unsigned>(s[9] >> 6) + 1);
    }
    if (static_cast<unsigned char>(Frame_Counter) & 1) Dec(Sc()[0xA]);
    AddB(Sc()[9], 0xFE);
    if (Sc()[9] == 0x60) Inc(Sc()[2]);
}

// original 0x4B6BC0: the ray's matrix pushed, turned about z by its direction
// +8 through a four-entry jump table (0, 0x400, 0x800, 0xC00). Past 3 the
// original leaves the angle an uninitialised stack word; ours aborts.
S15_EXPORT void __cdecl ChillRay_PushMatrix(void) {
    MH_CALL(Gte_PushMatrix)();
    const unsigned char* const s = Sc();
    const unsigned facing = s[8];
    if (facing > 3) bof3::Fatal("ChillRay_PushMatrix: facing %u, past the 4-entry jump table", facing);
    PushTurnedMatrix(s, static_cast<short>(facing << 10));
}

// original 0x4B6CA0: the ray - +9 - 1 semi-transparent gouraud-textured quads
// (tpage 0x340 / 0x100, CLUT row 0x1E2) between the arcs at 0x580 and 0x280 of
// radius 0x200 + 0x20 i, each lifted by sin(((+0xB + i) & 0x3F) << 6) x +0xA;
// the shade 0x80 (at step 3 (+9 - 0x30) / 3 x 8) ramps up over the first 16
// and down over the last 8; the texture's u is (0x54 - ((not (Frame_Counter
// x 2) + i) & 0x3F)) x 3. Between two draw-mode packets.
S15_EXPORT void __cdecl ChillRay_Draw(void) {
    DrawModeCommit(0xB5, 2);
    {
        const unsigned char* const s = Sc();
        SetSW(2, 0x80);
        SetSW(0, s[9]);
        SetSW(4, 0x200);
        SetSW(6, s[0xA]);
        SetSW(8, (s[0xB] & 0x3Fu) << 6);
    }
    RayPoint(0, 0x580);
    RayPoint(8, 0x280);
    for (int i = 1; SS(0) > i; ++i) {
        unsigned char* const p = Gfx_PacketNext;
        MH_CALL(Gpu_SetPolyGT4)(p);
        MH_CALL(Gpu_SetSemiTrans)(p, 1);
        {
            const unsigned char b = Sc()[0xB];
            SetSW(4, static_cast<unsigned>(i + 0x10) << 5);
            const std::uint16_t v0 = VW(0), v2 = VW(2), v4 = VW(4), v8 = VW(8), va = VW(0xA), vc = VW(0xC);
            SetVW(0x10, v0);
            SetSW(8, ((b + static_cast<unsigned>(i)) & 0x3Fu) << 6);
            SetVW(0x12, v2);
            SetVW(0x14, v4);
            SetVW(0x18, v8);
            SetVW(0x1A, va);
            SetVW(0x1C, vc);
        }
        RayPoint(0, 0x580);
        RayPoint(8, 0x280);
        {
            const unsigned char* const s = Sc();
            if (s[2] == 3) {
                const int d = static_cast<int>(s[9]) - 0x30;
                SetSW(2, static_cast<unsigned>(Shl(d / 3, 3)));
            }
        }
        for (unsigned k : {4u, 5u, 6u, 0x18u, 0x19u, 0x1Au, 0x2Cu, 0x2Du, 0x2Eu, 0x40u, 0x41u, 0x42u}) p[k] = SB(2);
        if (i < 0x10) {
            const auto up = static_cast<unsigned char>(i + 1);
            const auto here = static_cast<unsigned char>(i);
            for (unsigned k : {4u, 5u, 6u}) p[k] = static_cast<unsigned char>(DivPow2(SS(2), 4) * up);
            p[0x18] = p[4];
            p[0x19] = p[5];
            p[0x1A] = p[6];
            for (unsigned k : {0x2Cu, 0x2Du, 0x2Eu}) p[k] = static_cast<unsigned char>(DivPow2(SS(2), 4) * here);
            p[0x40] = p[0x2C];
            p[0x41] = p[0x2D];
            p[0x42] = p[0x2E];
        }
        if (SS(0) - 8 < i) {
            SetSW(0xA, SW(2));
            const std::uint32_t near = static_cast<std::uint32_t>(DivPow2(SS(0xA), 3)) *
                                       (static_cast<std::uint32_t>(SD(0)) - static_cast<std::uint32_t>(i));
            SetSW(2, near);
            p[4] = static_cast<unsigned char>(near);
            for (unsigned k : {5u, 6u, 0x18u, 0x19u, 0x1Au}) p[k] = SB(2);
            const std::uint32_t far = (static_cast<std::uint32_t>(SD(0)) - static_cast<std::uint32_t>(i) + 1) *
                                      static_cast<std::uint32_t>(DivPow2(SS(0xA), 3));
            SetSW(2, far);
            p[0x2C] = static_cast<unsigned char>(far);
            for (unsigned k : {0x2Du, 0x2Eu, 0x40u, 0x41u, 0x42u}) p[k] = SB(2);
        }
        const unsigned tpage = MH_CALL(Gpu_GetTPage)(1, 1, 0x340, 0x100);
        rv::Store<unsigned>(rv::As<records::GpuPolyGT4>(p)->tpage, tpage);
        const unsigned clut = MH_CALL(Gpu_GetClut)(0, 0x1E2);
        rv::Store<unsigned>(rv::As<records::GpuPolyGT4>(p)->clut, clut);
        {
            const std::uint32_t scroll = ~(static_cast<std::uint32_t>(Frame_Counter) * 2u) + static_cast<std::uint32_t>(i);
            SetSW(0xE, (0x54u - (scroll & 0x3Fu)) * 3u);
        }
        p[0x14] = 0;
        p[0x28] = 0xFF;
        p[0x15] = SB(0xE);
        p[0x29] = SB(0xE);
        p[0x3C] = 0;
        p[0x50] = 0xFF;
        p[0x3D] = static_cast<unsigned char>(SB(0xE) + 3);
        p[0x51] = static_cast<unsigned char>(SB(0xE) + 3);
        Rtp4(p, 0x14);
        MH_CALL(Gte_PrimDepths4_14)(p);
        MH_CALL(Gfx_CommitPrim)(2, 0x54);
    }
    DrawModeCommit(0x15, 2);
}

// original 0x4B7210: a call through ChillFlash_Steps (four entries: MAGIC137's
// CoronaFlash_Start, MAGIC086's BarrierRing_Grow, MAGIC078's MagicFx_WaitA,
// MAGIC060's 0x4B1740) by +2; then while +0 is set, the flash (a tail jmp).
S15_EXPORT void __cdecl ChillFlash_Run(void) {
    static constexpr std::uint32_t kSteps[4] = {bof3::addr::CoronaFlash_Start, bof3::addr::BarrierRing_Grow,
                                                bof3::addr::MagicFx_WaitA, bof3::addr::MagicFx_CountDownRelease};
    const unsigned phase = Sc()[2];
    if (phase >= 4) PastTable("ChillFlash_Run", phase, 4);
    magic_harness::Phase(kSteps[phase])();
    if (Sc()[0] == 0) return;
    Call0(bof3::addr::ChillFlash_Draw);
}

// original 0x4B7240: the flash - one semi-transparent gouraud quad over the
// whole 320 x 240 screen, its bright edge on the side the owner's direction
// +8 faces (bit 0), (+9, +9, +9) there and (+9 x 8) in each channel at the
// other (words 0x903850 / 0x903852 keep the two); between two draw-mode
// packets.
S15_EXPORT void __cdecl ChillFlash_Draw(void) {
    DrawModeCommit(0x35, 2);
    unsigned char* const p = Gfx_PacketNext;
    MH_CALL(Gpu_SetPolyG4)(p);
    MH_CALL(Gpu_SetSemiTrans)(p, 1);
    constexpr std::int32_t kBottom = 0x436F0000;   // 239.0f
    // DIV-0041: x from Widescreen_FillX() to 319 + the columns (the PSP's
    // -32..351); 0..319 while the fills are unarmed, as the fuzz compares.
    const auto left = std::bit_cast<std::int32_t>(Widescreen_FillX());
    const auto right = std::bit_cast<std::int32_t>(Widescreen_FillRight(319.0f));
    if (Owner()[8] & 1) {
        SetLong(p + 8, left);
        SetLong(p + 0xC, 0);
        SetLong(p + 0x18, right);
        SetLong(p + 0x1C, 0);
        SetLong(p + 0x28, left);
        SetLong(p + 0x2C, kBottom);
        SetLong(p + 0x38, right);
    } else {
        SetLong(p + 8, right);
        SetLong(p + 0xC, 0);
        SetLong(p + 0x18, left);
        SetLong(p + 0x1C, 0);
        SetLong(p + 0x28, right);
        SetLong(p + 0x2C, kBottom);
        SetLong(p + 0x38, left);
    }
    SetLong(p + 0x3C, kBottom);
    {
        const unsigned char* const s = Sc();
        SetSW(0, s[9]);
        SetSW(2, static_cast<unsigned>(s[9]) << 3);
        p[0x34] = s[9];
    }
    for (unsigned k : {4u, 0x35u, 5u, 0x36u, 6u}) p[k] = SB(0);
    for (unsigned k : {0x24u, 0x14u, 0x25u, 0x15u, 0x26u, 0x16u}) p[k] = SB(2);
    MH_CALL(Gfx_CommitPrim)(2, 0x44);
    DrawModeCommit(0x15, 2);
}

// original 0x4B7380: the marker's kind-1 task, a jmp through ChillMark_Steps
// (two entries: MAGIC038's WarShoutBuff_Start, MAGIC105's
// MagicFx_EndWithChildren) by +2, unchecked.
S15_EXPORT void __cdecl ChillMark_Run(void) {
    static constexpr std::uint32_t kSteps[2] = {bof3::addr::WarShoutBuff_Start, bof3::addr::MagicFx_EndWithChildren};
    const unsigned phase = Sc()[2];
    if (phase >= 2) PastTable("ChillMark_Run", phase, 2);
    magic_harness::Phase(kSteps[phase])();
}

// original 0x4B73A0: the enemy copy's task. A three-entry stack table by +2:
// ChillEnemy_Start, the engine's 0x43EC10 (the script until the done flag),
// BattleFx_FreeTask.
S15_EXPORT void __cdecl ChillEnemy_Task(void) {
    static constexpr std::uint32_t kSteps[3] = {bof3::addr::ChillEnemy_Start, kScriptUntilDone.v,
                                                bof3::addr::BattleFx_FreeTask};
    const unsigned phase = Sc()[2];
    if (phase >= 3) PastTable("ChillEnemy_Task", phase, 3);
    magic_harness::Phase(kSteps[phase])();
}

// original 0x4B73D0: +0xB and +9 0, the copy's animation 3, +2 on.
S15_EXPORT void __cdecl ChillEnemy_Start(void) {
    Sc()[0xB] = 0;
    Sc()[9] = 0;
    MH_CALL(Sprite_SetAnimation)(3);
    Inc(Sc()[2]);
}

void ChillRay_Inject() {
    BOF3_INJECT(TsunamiRing_PushMatrix);
    BOF3_INJECT(Chill_Task);
    BOF3_INJECT(Chill_Start);
    BOF3_INJECT(Chill_WaitChildren);
    BOF3_INJECT(Chill_SpawnMarks);
    BOF3_INJECT(ChillChild_Task);
    BOF3_INJECT(ChillRay_Run);
    BOF3_INJECT(ChillRay_Start);
    BOF3_INJECT(ChillRay_Grow);
    BOF3_INJECT(ChillRay_Shrink);
    BOF3_INJECT(ChillRay_PushMatrix);
    BOF3_INJECT(ChillRay_Draw);
    BOF3_INJECT(ChillFlash_Run);
    BOF3_INJECT(ChillFlash_Draw);
    BOF3_INJECT(ChillMark_Run);
    BOF3_INJECT(ChillEnemy_Task);
    BOF3_INJECT(ChillEnemy_Start);
}
