// The spell round's shared harness (magic_harness.h; docs/magic_harness.md).
//
// Generalises what battle_fx_tasks_fuzz.cpp and magic_fx_reached_fuzz.cpp
// do for one fixed set of functions:
//
//   - one pool of recording stand-ins, assigned at start-up to every callee a
//     group's clones call (the standard set below, plus the group's own) and
//     to every handler they dispatch to (stack-table immediates, .data table
//     entries) - ours reaches the same recorders through MH_CALL / MH_AT /
//     Phase while g_active is set;
//   - one frame of state: the task slots, the current slot and owner, the
//     battle bytes, the message-window byte, the party and enemy records,
//     Sprite_Current / Gfx_ClutStripDirty / Frame_Counter, two sprite records
//     of the harness's own, and the group's regions - random bytes, the
//     pointers put back inside, then the group's seed;
//   - theirs (the copy) then ours from the same state, the regions and the
//     recorders' log compared.
//
// The recorders are louder than the real callees: after recording, any call
// may move Sprite_Current, the current slot, the owner, the source, the
// target and actor bytes, the message-window byte, the effect flags,
// Frame_Counter, or a field of the task, the owner or the target enemy (and
// a group's own cells, through its disturb) - so a value ours keeps where
// the original reads memory again, or the other way round, shows.
//
// Round nine's eleven spell groups each grew this file on their own branch;
// group HX folded their additions into one (docs/magic_harness.md section 7
// has what each group's calls became).
#include "game/magic_harness.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>

#include "bof3/symbols.gen.h"
#include "game/move_script_bytes.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace magic_harness {

bool g_active = false;

namespace {

std::uint32_t Key(const void* p) { return Low32(p); }
// A function's key: its address in the 32-bit and narrow builds; in the based
// build, where a function of ours lies outside the window, HarnessKeyOf's
// (common/code_word.h): the tables below are made at start-up in every build.
#if defined(BOF3X_BASED)
template <typename F> std::uint32_t KeyOf(F f) { return ::bof3::HarnessKeyOf(reinterpret_cast<const void*>(f)); }
#else
template <typename F> std::uint32_t KeyOf(F f) { return Key(reinterpret_cast<const void*>(f)); }
#endif

// --- the random source and the recorders' log ---------------------------------

std::uint32_t g_rng = 0x2545F491u;

// 32,768 entries a round: a draw that walks a mesh makes thousands of calls
// (group S20's 0x4C4C00, 4,262). Only the prefix a pass wrote is copied and
// compared, so the size costs memory, not time.
constexpr unsigned kLog = 32768;
struct Entry { std::uint32_t what, a, b, c, d; };
Entry g_log[kLog];
unsigned g_log_n;
std::uint32_t g_seed;        // the recorders' own stream: the same on both passes
std::uint32_t g_salt;        // Noise's count within the pass
std::uint32_t g_rand_hint;
int g_rand_first = -1;
int g_rand_pending = -1;

// What an entry is (`what`): a call or a phase counts in the coverage line.
constexpr std::uint32_t kPhaseTag = 1000;   // + slot: a handler's or a kPhase callee's
constexpr std::uint32_t kMoreTag = 2000;    // + slot: a call's arguments past the fourth
constexpr std::uint32_t kNoteTag = 3000;    // Note / NoteBytes
constexpr std::uint32_t kReturnTag = 4000;  // a clone's answer (Clone::ret_mask)

std::uint32_t Hash() {
    std::uint32_t h = (g_seed + g_log_n * 0x2545F491u) * 0x9E3779B1u;
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    return h;
}
void Log5(std::uint32_t what, std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    if (g_log_n < kLog) g_log[g_log_n] = {what, a, b, c, d};
    ++g_log_n;
}

// Set while a clone marked calm runs (Clone::calm): nothing is disturbed.
bool g_calm = false;

// --- the harness's own memory -------------------------------------------------

constexpr unsigned kRecordBytes = 0x140;
alignas(16) unsigned char g_records[2][kRecordBytes];

unsigned char* OwnerFor(unsigned v) { return v & 4 ? g_records[v & 1] : TaskAt(v); }
unsigned char* TargetEnemy() { return EnemyOf(Mem(at::kTarget)[0]); }

const Group* g_group = nullptr;

// Every cell below is one some effect reads again after a call.
void Disturb() {
    const std::uint32_t h = Hash();
    if (g_calm || h % 3 == 0) return;
    const unsigned v = (h >> 12) & 0xFF;
    const auto b = static_cast<unsigned char>(h >> 20);
    switch ((h >> 4) % 16) {
    case 0: Sprite_Current = TaskAt(v); break;
    case 1: SetPointer(BattleE2_Owner_addr, OwnerFor(v)); break;
    case 2: SetPointer(BattleOdds_ActorObject_addr, g_records[v & 1]); break;
    case 3: SetPointer(BattleFlow_TaskCurrent_addr, TaskAt(v >> 2)); break;
    case 4: Mem(at::kTarget)[0] = static_cast<unsigned char>(v % 11); break;
    case 5: Mem(at::kActor)[0] = static_cast<unsigned char>(v % 5); break;
    case 6: Mem(BattleE1_MessageUp_addr)[0] = b; break;
    case 7: Mem(at::kFlags)[0] = b; break;
    case 8: Frame_Counter = h >> 6; break;
    case 9: case 10: {
        static const unsigned kFields[] = {0, 1, 2, 4, 8, 9, 0xA, 0xB, 0xC, 0x2C, 0x2D, 0x30, 0x34, 0x38, 0x3C};
        const unsigned f = kFields[v % 15];
        // a group's phase_span keeps the phase bytes inside its tables
        const unsigned span = g_group ? g_group->phase_span : 0;
        Sprite_Current[f] = (f == 1 || f == 2) && span ? static_cast<unsigned char>(b % span) : b;
        break;
    }
    case 11: {
        static const unsigned kFields[] = {0, 8, 9, 0xA, 0xB, 0x34, 0x38, 0x3C};
        Pointer(BattleE2_Owner_addr)[kFields[v % 8]] = b;
        break;
    }
    case 12: case 13:
        // Only a target the enemy records hold (3..10). A party target's
        // "enemy" lies below them, over the current slot and the owner
        // (0x93B8C4, 0x93B940: a torn owner is written through by the next
        // case 11), and a side bit (0x40, 0x80) a group's seed sets points
        // past the image - found by five groups of round nine.
        if (Mem(at::kTarget)[0] - 3u < 8u) TargetEnemy()[(h >> 20) % at::kEnemyStride] = static_cast<unsigned char>(v);
        break;
    case 14:
        if (g_group && g_group->disturb) g_group->disturb(h);
        break;
    default: break;
    }
    if (g_group && g_group->settle) g_group->settle();
}

// --- the stand-ins ------------------------------------------------------------

struct Slot {
    const char* name;
    std::uint32_t address;   // what a clone's call site or table holds
    std::uint32_t key;       // what ours passes to Call
    unsigned nargs;
    std::uint32_t masks[kArgs];
    Answer answer;
    std::uint8_t lo, hi;
    std::uint8_t deref[kArgs];
    Effect effect;
    const void* custom;      // the group's own stand-in, or null for the pool's
    bool handler;            // a phase: logs the slot's phase bytes, answers nothing
    unsigned calls;          // the original's side, for the coverage line
};
constexpr unsigned kSlots = 256;
Slot g_slots[kSlots];
unsigned g_slot_n;

std::uint32_t Cur() { return Key(Sprite_Current); }

// kFlag's and kBool's draw: Hash() remixed. Disturb read the same Hash() at
// the same log length, and its "h % 3 == 0: nothing moves" would otherwise be
// exactly their "answer 0" - a 0 never seen after a disturbance (found by E).
// The other kinds keep Hash() itself, so a clone that calls neither sees the
// stream it always had (and its controls stand).
std::uint32_t Remixed(std::uint32_t h) {
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

std::uint32_t Answering(const Slot& s) {
    const std::uint32_t h = s.answer == Answer::kFlag || s.answer == Answer::kBool ? Remixed(Hash()) : Hash();
    switch (s.answer) {
    case Answer::kByte: {
        const unsigned span = ((static_cast<unsigned>(s.hi) - s.lo) & 0xFFu) + 1;
        return (h & 0xFFFFFF00u) | ((s.lo + (h >> 8) % span) & 0xFFu);
    }
    // A 0 is half the time a whole eax of 0: a caller testing all 32 bits
    // (MagicFx_NearSprite's; S03, S04, S08) sees it too.
    case Answer::kFlag: return h % 3 == 0 ? (h & 0x100 ? 0u : h & 0xFFFFFF00u) : h | 0x10;
    case Answer::kBool: return h % 3 == 0 ? 0u : 1u;
    case Answer::kRand:
        // some values the CRT's never answers (negative); a third of the time
        // near the value the seeding asked for; the round's first exactly.
        if (g_rand_pending >= 0) {
            const int v = g_rand_pending;
            g_rand_pending = -1;
            return ((h >> 8) & 0x7F00u) | static_cast<std::uint32_t>(v);
        }
        if (h % 3 == 0) return ((h >> 8) & 0x7F00u) | ((g_rand_hint + (h >> 4) % 3 - 1) & 0xFF);
        return h % 4 == 0 ? h : (h >> 1) & 0x7FFF;
    case Answer::kGarbage:
    default: return h;
    }
}

// kArgs argument slots (cdecl: a callee taking fewer never looks at the rest,
// which are the caller's own frame); as many as the callee takes are logged,
// four to an entry.
template <unsigned I>
std::uint32_t __cdecl Stub(std::uint32_t a0, std::uint32_t a1, std::uint32_t a2, std::uint32_t a3, std::uint32_t a4,
                           std::uint32_t a5, std::uint32_t a6, std::uint32_t a7, std::uint32_t a8, std::uint32_t a9) {
    const Slot& s = g_slots[I];
    if (s.handler) {
        Log5(kPhaseTag + I, Cur(), Sprite_Current[1], Sprite_Current[2], 0);
        Disturb();
        return Hash();
    }
    if (s.answer == Answer::kPhase) {
        Log5(I, Cur(), static_cast<std::uint32_t>(move_script::Long(Mem(BattleE2_Owner_addr))),
             Sprite_Current[1] | static_cast<std::uint32_t>(Sprite_Current[2]) << 8,
             s.masks[0] ? static_cast<std::uint32_t>(move_script::Long(Mem(s.masks[0]))) : 0);
        Disturb();
        return Hash();
    }
    const std::uint32_t a[kArgs] = {a0, a1, a2, a3, a4, a5, a6, a7, a8, a9};
    std::uint32_t r[kArgs] = {};
    for (unsigned i = 0; i < s.nargs && i < kArgs; ++i)
        r[i] = s.deref[i] ? HashBytes(Wide(const void*, a[i]), s.deref[i])
                          : a[i] & s.masks[i];
    const unsigned entry = g_log_n;
    Log5(I, r[0], r[1], r[2], r[3]);
    if (s.nargs > 4) Log5(kMoreTag + I, r[4], r[5], r[6], r[7]);
    if (s.nargs > 8) Log5(kMoreTag + I, r[8], r[9], 0, 0);
    Disturb();
    std::uint32_t answer = Answering(s);
    if (s.effect) answer = s.effect(a, answer);
    if (s.answer != Answer::kGarbage && entry < kLog) g_log[entry].d ^= answer & 0xFF;   // the answer in the log
    return answer;
}

using StubFn = std::uint32_t (__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
                                        std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
template <std::size_t... I> constexpr auto MakeStubs(std::index_sequence<I...>) {
    struct T { StubFn f[sizeof...(I)]; };
    return T{{&Stub<I>...}};
}
constexpr auto kStubs = MakeStubs(std::make_index_sequence<kSlots>{});

// --- the standard callees -------------------------------------------------------
//
// Every callee the effects read so far call (magic_fx_reached_callees.h,
// battle_fx_tasks_callees.h, battle_items_callees.h). MH_OURS for a callee that
// is ours (its name is our function; `address` is the one it displaced),
// MH_THEIRS for one that is Capcom's (its name is the address). A callee that
// changes hands is caught at start-up (Register) and moves line.
#define MH_OURS(name) #name, ::bof3::addr::name, KeyOf(&::name)
#define MH_THEIRS(name) #name, KeyOf(name), KeyOf(name)
constexpr std::uint32_t kAll = 0xFFFFFFFFu, kU8 = 0xFFu, kU16 = 0xFFFFu;

const Callee kStandard[] = {
    {MH_OURS(BattleTask_Create), 2, {kU8, kU8}, Answer::kByte, 0, at::kTaskCount - 1},
    {MH_OURS(BattleTask_FreeCurrent), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(Battle_SetTargetFlags), 2, {kU8, kU16}, Answer::kGarbage, 0, 0},
    {MH_OURS(Battle_SetTargetFlag40), 1, {kU8}, Answer::kGarbage, 0, 0},
    {MH_OURS(Sound_PlayById), 1, {kU16}, Answer::kGarbage, 0, 0},
    {MH_OURS(Sound_PlayEffect), 1, {kU16}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleActor_SetAnimation), 2, {kU8, kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleActor_UpdateScreenXY), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleActor_PlaySound), 2, {kU8, kU8}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleActor_Flash), 1, {kU8}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleActor_FxSize), 0, {}, Answer::kFlag, 0, 0},
    {MH_OURS(Sprite_ScriptTickOnce), 0, {}, Answer::kFlag, 0, 0},
    {MH_OURS(Sprite_UpdateScreen), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(Sprite_ReleaseTint), 1, {kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_PushActorMatrix), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_DrawDisc), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_DrawFan), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_DrawRing), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(Gte_PopMatrix), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(AreaMap_TintClut), 1, {kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(Inventory_Add), 3, {kAll, kAll, kAll}, Answer::kFlag, 0, 0},
    {MH_OURS(Msg_SystemPtr), 1, {kU16}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleQueue_Push), 3, {kU8, kU8, kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(Rand), 0, {}, Answer::kRand, 0, 0},
    // an item's name into Text_Records by (index, category) - unnamed, in no
    // group (docs/magic_fx_reached.md section 10)
    {"0x4B58F0", 0x4B58F0, 0x4B58F0, 2, {kU8, kU8}, Answer::kGarbage, 0, 0},
    // The effect library (group L, magic_lib.cpp; docs/magic_lib.md section
    // 2): the seventeen functions an overlay calls. A group written while
    // these were Capcom's calls them by address (MH_AT); StandIn finds them
    // by it.
    {MH_OURS(MagicFx_ApplyBuff), 2, {kU8, kU8}, Answer::kFlag, 0, 0},
    {MH_OURS(MagicFx_BuffPopup), 2, {kU8, kU8}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_LinkByDepth), 7, {kAll, kAll, kAll, kAll, kU8, kU8, kU8}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_StepToward), 2, {kAll, kU16}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_StepTowardPoint), 5, {kAll, kAll, kAll, 0, kU16}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_StepAround), 3, {kAll, kAll, kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_NearSprite3D), 2, {kAll, kAll}, Answer::kFlag, 0, 0},
    {MH_OURS(MagicFx_NearSprite), 2, {kAll, kAll}, Answer::kFlag, 0, 0},
    {MH_OURS(MagicFx_NearPoint3D), 4, {kAll, kAll, 0xFFFF0000u, kAll}, Answer::kFlag, 0, 0},
    {MH_OURS(MagicFx_NearPoint), 3, {kAll, kAll, kAll}, Answer::kFlag, 0, 0},
    {MH_OURS(SpriteClut_SetStp), 1, {kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(SpriteClut_ClearEntry31), 1, {kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(SpriteClut_CopyToFxRow), 1, {kAll}, Answer::kGarbage, 0, 0},
    {MH_OURS(SpriteClut_RestoreFxRow), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_CenterOnSide), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(BattleActor_FxSizeB), 0, {}, Answer::kGarbage, 0, 0},
    {MH_OURS(MagicFx_DragonFormOffset), 0, {}, Answer::kGarbage, 0, 0},
};
#undef MH_OURS
#undef MH_THEIRS

constexpr std::uint32_t kImageLo = 0x401000, kImageHi = 0x5C3000;   // .text

void Register(const Callee& c) {
    if (c.key == c.address) {
        if (c.key < kImageLo || c.key >= kImageHi)
            bof3::Fatal("magic_harness: callee %s at 0x%X is not Capcom's code", c.name, (unsigned)c.key);
    } else if (c.key >= kImageLo && c.key < kImageHi) {
        bof3::Fatal("magic_harness: callee %s is Capcom's now (0x%X): list it as such", c.name, (unsigned)c.key);
    }
    if (c.nargs > kArgs) bof3::Fatal("magic_harness: callee %s takes %u arguments, the stand-ins %u", c.name, c.nargs, kArgs);
    for (unsigned i = 0; i < g_slot_n; ++i)
        if (g_slots[i].address == c.address) return;   // listed twice: the first (the group's) stands
    if (g_slot_n == kSlots) bof3::Fatal("magic_harness: more than %u stand-ins", kSlots);
    Slot& s = g_slots[g_slot_n++];
    s = {};
    s.name = c.name;
    s.address = c.address;
    s.key = c.key;
    s.nargs = c.nargs;
    std::memcpy(s.masks, c.masks, sizeof s.masks);
    s.answer = c.answer;
    s.lo = c.lo;
    s.hi = c.hi;
    std::memcpy(s.deref, c.deref, sizeof s.deref);
    s.effect = c.effect;
    s.custom = c.custom;
}
void RegisterHandler(std::uint32_t address) {
    for (unsigned i = 0; i < g_slot_n; ++i)
        if (g_slots[i].address == address) return;
    if (g_slot_n == kSlots) bof3::Fatal("magic_harness: more than %u stand-ins", kSlots);
    Slot& s = g_slots[g_slot_n++];
    s = {};
    s.name = "handler";
    s.address = s.key = address;
    s.handler = true;
}
// What stands in for slot i: the group's own stand-in, the pool's recorder,
// or for kThrough the callee itself.
const void* StubOf(unsigned i) {
    const Slot& s = g_slots[i];
    if (s.custom) return s.custom;
    if (s.answer == Answer::kThrough) return Wide(const void*, s.address);
    return reinterpret_cast<const void*>(kStubs.f[i]);
}
unsigned SlotFor(std::uint32_t address, const char* who) {
    for (unsigned i = 0; i < g_slot_n; ++i)
        if (g_slots[i].address == address) return i;
    bof3::Fatal("magic_harness: %s calls 0x%X, which no stand-in covers: list it in the group's callees", who,
                (unsigned)address);
}
const void* StubFor(std::uint32_t address, const char* who) { return StubOf(SlotFor(address, who)); }

// --- the state both passes start from ------------------------------------------

constexpr unsigned kMaxRegions = 32;
Region g_regions[kMaxRegions];
unsigned g_region_n;
constexpr unsigned kMaxBytes = 0x10000;

// 1 where a state byte is compared, 0 where its region's skip leaves it out; g_skipped
// counts the 0s (none: the plain memcmp).
unsigned char g_compared[kMaxBytes];
unsigned g_skipped;
const Skip* g_skip;
unsigned g_skip_n;

struct State {
    unsigned char memory[kMaxBytes];
    Entry log[kLog];
    unsigned log_n;
};
unsigned g_bytes;

unsigned Used(unsigned log_n) { return log_n < kLog ? log_n : kLog; }

void Capture(State& s) {
    unsigned n = 0;
    for (unsigned i = 0; i < g_region_n; ++i) {
        std::memcpy(s.memory + n, Mem(g_regions[i].at), g_regions[i].size);
        n += g_regions[i].size;
    }
    s.log_n = g_log_n;
    std::memcpy(s.log, g_log, Used(g_log_n) * sizeof(Entry));
}
void Apply(const State& s) {
    unsigned n = 0;
    for (unsigned i = 0; i < g_region_n; ++i) {
        std::memcpy(Mem(g_regions[i].at), s.memory + n, g_regions[i].size);
        n += g_regions[i].size;
    }
    g_log_n = 0;   // the entries past the count are never read or compared
    g_salt = 0;
    g_rand_pending = g_rand_first;
}
unsigned FirstDifference(const State& a, const State& b) {
    for (unsigned i = 0; i < g_bytes; ++i)
        if (a.memory[i] != b.memory[i] && g_compared[i]) return i;
    return g_bytes;
}
bool Same(const State& a, const State& b) {
    const bool memory = g_skipped ? FirstDifference(a, b) == g_bytes : std::memcmp(a.memory, b.memory, g_bytes) == 0;
    return a.log_n == b.log_n && memory && std::memcmp(a.log, b.log, Used(a.log_n) * sizeof(Entry)) == 0;
}
unsigned FirstLogDifference(const State& a, const State& b) {
    const unsigned n = Used(a.log_n < b.log_n ? a.log_n : b.log_n);
    for (unsigned i = 0; i < n; ++i)
        if (std::memcmp(&a.log[i], &b.log[i], sizeof(Entry)) != 0) return i;
    return n;
}
// The region and offset a state byte belongs to, for the log.
void Where(unsigned byte, std::uint32_t& region, std::uint32_t& offset) {
    unsigned n = 0;
    for (unsigned i = 0; i < g_region_n; ++i) {
        if (byte < n + g_regions[i].size) {
            region = g_regions[i].at;
            offset = byte - n;
            return;
        }
        n += g_regions[i].size;
    }
    region = offset = 0;
}

// Random bytes put back inside what every effect dereferences.
void Fix() {
    Sprite_Current = TaskAt(Next());
    SetPointer(BattleFlow_TaskCurrent_addr, Half() ? Sprite_Current : TaskAt(Next()));
    SetPointer(BattleE2_Owner_addr, OwnerFor(Next()));
    SetPointer(BattleOdds_ActorObject_addr, g_records[Next() & 1]);
    Mem(at::kTarget)[0] = static_cast<unsigned char>(Next() % 11);
    Mem(at::kActor)[0] = static_cast<unsigned char>(Next() % 5);
    for (unsigned k = 0; k < 4; ++k) {
        unsigned char* const t = TaskAt(k);
        t[1] = static_cast<unsigned char>(Next() % 3);
        t[2] = static_cast<unsigned char>(Next() % 3);
        SetPointer(BattleTask_Slots_addr + k * at::kTaskStride + 0x80, OwnerFor(Next()));
    }
}

void PatchImms(void* copy, const Clone& c) {
    auto* code = static_cast<std::uint8_t*>(copy);
    for (int i = 0; i < c.n_imms; ++i) {
        std::uint32_t had;
        std::memcpy(&had, code + c.imms[i].offset, sizeof had);
        if (had != c.imms[i].value)
            bof3::Fatal("magic_harness: %s +0x%X holds 0x%X, not the handler 0x%X", c.name, (unsigned)c.imms[i].offset,
                        (unsigned)had, (unsigned)c.imms[i].value);
        const std::uint32_t to = Key(StubFor(had, c.name));
        std::memcpy(code + c.imms[i].offset, &to, sizeof to);
    }
    for (int i = 0; i < c.n_tables; ++i)
        move_script::Relocate(copy, c.base, c.size, {c.tables[i].jmp_disp, c.tables[i].table, c.tables[i].entries});
}

using Fn3 = std::uint32_t (__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t);
using FnArgs = std::uint32_t (__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
                                        std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);

}  // namespace

// --- the public helpers -------------------------------------------------------

std::uint32_t Next() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
bool Often() { return Next() % 3 != 0; }
bool Half() { return (Next() & 1) != 0; }
std::uint32_t Pick(const std::uint32_t* v, unsigned n) { return v[Next() % n]; }
unsigned char* Mem(std::uint32_t address) { return move_script::At(address); }
unsigned char* TaskAt(unsigned k) { return Mem(BattleTask_Slots_addr + (k % 4) * at::kTaskStride); }
unsigned char* SpriteRecord(unsigned k) { return g_records[k & 1]; }
unsigned char* EnemyOf(unsigned char target) {
    return Mem(::bof3::Img(Battle_Enemies_addr) + static_cast<std::uint32_t>((static_cast<int>(target) - 3) * static_cast<int>(at::kEnemyStride)));
}
unsigned char* PartyOf(unsigned char actor) { return Mem(::bof3::Img(Party_Members_addr) + actor * at::kPartyStride); }
void SetPointer(std::uint32_t cell, const void* p) { move_script::SetLong(Mem(cell), static_cast<std::int32_t>(Key(p))); }
unsigned char* Pointer(std::uint32_t cell) {
    return Wide(unsigned char*, static_cast<std::uint32_t>(move_script::Long(Mem(cell))));
}
void SetRandHint(std::uint32_t hint) { g_rand_hint = hint; }
void SetRandFirst(int first) { g_rand_first = first; }

void Record(std::uint32_t address, std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    for (unsigned i = 0; i < g_slot_n; ++i)
        if (g_slots[i].address == address && !g_slots[i].handler) {
            Log5(i, a, b, c, d);
            return;
        }
    bof3::Fatal("magic_harness: a custom stand-in records 0x%X, which no callee lists", (unsigned)address);
}
void Stir() { Disturb(); }
std::uint32_t Noise() {
    // Hash is the same until the log grows: salted by a count, reset with the
    // log, so several values within one call differ
    std::uint32_t h = Hash() ^ (++g_salt * 0x9E3779B9u);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    return h;
}
void Note(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) { Log5(kNoteTag, a, b, c, d); }
void NoteBytes(const void* p, unsigned n) {
    std::uint32_t w[4] = {};
    if (n <= sizeof w) {
        std::memcpy(w, p, n);
    } else {
        w[0] = HashBytes(p, n);
        w[1] = n;
    }
    Log5(kNoteTag + 1, w[0], w[1], w[2], w[3]);
}
void FillBytes(void* p, unsigned n) {
    for (unsigned i = 0; i < n; ++i) static_cast<unsigned char*>(p)[i] = static_cast<unsigned char>(Noise() >> 7);
}
std::uint32_t HashBytes(const void* p, unsigned n) {
    std::uint32_t h = 0x811C9DC5u;
    for (unsigned i = 0; i < n; ++i) h = (h ^ static_cast<const unsigned char*>(p)[i]) * 0x01000193u;
    return h;
}

// What ours gets for slot i, calling `key`: a kThrough callee's own function.
const void* ForOurs(unsigned i, std::uint32_t key) {
    return g_slots[i].answer == Answer::kThrough ? Wide(const void*, key) : StubOf(i);
}

const void* StandIn(std::uint32_t key) {
    for (unsigned i = 0; i < g_slot_n; ++i)
        if (g_slots[i].key == key) return ForOurs(i, key);
    // A callee that is ours now, called by its original address (MH_AT: a
    // group written while it was Capcom's), or a standard callee a group
    // listed by its address and ours calls by name: the same slot.
    std::uint32_t address = key;
    for (const Callee& c : kStandard)
        if (c.key == key) address = c.address;
    for (unsigned i = 0; i < g_slot_n; ++i)
        if (g_slots[i].address == address) return ForOurs(i, key);
    bof3::Fatal("magic_harness: ours calls 0x%X, which no stand-in covers: list it in the group's callees", (unsigned)key);
}

void SetSkips(const Skip* skips, unsigned n) {
    g_skip = skips;
    g_skip_n = n;
}

void Run(const Group& group) {
    const unsigned per = group.rounds ? group.rounds : 2000;
    g_group = &group;
    g_slot_n = 0;
    // the group's first: its listing of a standard callee stands
    for (unsigned i = 0; i < group.n_callees; ++i) Register(group.callees[i]);
    for (const Callee& c : kStandard) Register(c);
    for (unsigned k = 0; k < group.n_clones; ++k)
        for (int i = 0; i < group.clones[k].n_imms; ++i) RegisterHandler(group.clones[k].imms[i].value);
    for (unsigned t = 0; t < group.n_data_tables; ++t)
        for (unsigned i = 0; i < group.data_tables[t].entries; ++i)
            RegisterHandler(static_cast<std::uint32_t>(move_script::Long(Mem(group.data_tables[t].at + 4 * i))));

    // the regions: the standard ones, then the group's
    g_region_n = 0;
    const Region standard[] = {
        {BattleTask_Slots_addr, at::kTaskCount * at::kTaskStride},
        {0x93B8C0, 0xA0},                                  // the current slot, the owner, and 0x93B8E0.. (an enemy index of 2)
        {0x937F88, 0x10},                                  // Sprite_Current, Gfx_ClutStripDirty, Frame_Counter
        {at::kBattle, at::kBattleSize},
        {BattleE1_MessageUp_addr, 4},
        {Party_Members_addr, 5 * at::kPartyStride},
        {Battle_Enemies_addr, 8 * at::kEnemyStride},
        {Key(g_records), sizeof g_records},
    };
    for (const Region& r : standard) g_regions[g_region_n++] = r;
    for (unsigned i = 0; i < group.n_regions; ++i) {
        if (g_region_n == kMaxRegions) bof3::Fatal("magic_harness: %s: more than %u regions", group.shadow, kMaxRegions);
        g_regions[g_region_n++] = group.regions[i];
    }
    g_bytes = 0;
    for (unsigned i = 0; i < g_region_n; ++i) g_bytes += g_regions[i].size;
    if (g_bytes > kMaxBytes) bof3::Fatal("magic_harness: %s: the regions are %u bytes, the state holds %u", group.shadow, g_bytes, kMaxBytes);
    std::memset(g_compared, 1, g_bytes);
    g_skipped = 0;
    for (unsigned s = 0; s < g_skip_n; ++s)
        for (std::uint32_t k = 0; k < g_skip[s].count; ++k) {
            const std::uint32_t a = g_skip[s].at + k * g_skip[s].stride;
            unsigned n = 0, i = 0;
            for (; i < g_region_n; n += g_regions[i].size, ++i)
                if (a >= g_regions[i].at && a + g_skip[s].len <= g_regions[i].at + g_regions[i].size) break;
            if (i == g_region_n) bof3::Fatal("magic_harness: %s: a skip at 0x%X lies in no region", group.shadow, (unsigned)a);
            std::memset(g_compared + n + (a - g_regions[i].at), 0, g_skip[s].len);
            g_skipped += g_skip[s].len;
        }
    g_skip_n = 0;   // armed for this Run only

    // the copies, every call out re-aimed at its recorder, the stack tables' immediates too
    static void* clones[256];
    if (group.n_clones > 256) bof3::Fatal("magic_harness: %s: more than 256 clones", group.shadow);
    for (unsigned k = 0; k < group.n_clones; ++k) {
        const Clone& c = group.clones[k];
        bof3::CloneCall calls[64];
        if (c.n_calls > 64) bof3::Fatal("magic_harness: %s has %d calls", c.name, c.n_calls);
        for (int i = 0; i < c.n_calls; ++i) {
            // a kThrough callee's site keeps its target (null: CloneOriginal relocates it)
            const unsigned slot = SlotFor(c.calls[i].target, c.name);
            calls[i] = {c.calls[i].offset, g_slots[slot].answer == Answer::kThrough ? nullptr : StubOf(slot), c.calls[i].target};
        }
        clones[k] = bof3::CloneOriginal(c.name, c.base, c.size, calls, c.n_calls);
        PatchImms(clones[k], c);
    }

    // the .data tables' entries swapped for their recorders, put back after
    static std::uint32_t kept[64][16];
    if (group.n_data_tables > 64) bof3::Fatal("magic_harness: %s: more than 64 .data tables", group.shadow);
    for (unsigned t = 0; t < group.n_data_tables; ++t) {
        if (group.data_tables[t].entries > 16) bof3::Fatal("magic_harness: %s: a .data table of more than 16", group.shadow);
        for (unsigned i = 0; i < group.data_tables[t].entries; ++i) {
            const std::uint32_t cell = group.data_tables[t].at + 4 * i;
            kept[t][i] = static_cast<std::uint32_t>(move_script::Long(Mem(cell)));
            move_script::SetLong(Mem(cell), static_cast<std::int32_t>(Key(StubFor(kept[t][i], group.shadow))));
        }
    }

    static State saved, input, theirs, ours;
    Capture(saved);
    for (unsigned i = 0; i < g_slot_n; ++i) g_slots[i].calls = 0;

    unsigned bad = 0, calls = 0;
    static unsigned bad_per[256];
    std::memset(bad_per, 0, sizeof bad_per);
    for (unsigned round = 0; round < per * group.n_clones; ++round) {
        const unsigned k = round % group.n_clones;
        for (unsigned i = 0; i < g_bytes; i += 4) {
            const std::uint32_t v = Next();
            std::memcpy(input.memory + i, &v, g_bytes - i < 4 ? g_bytes - i : 4);
        }
        input.log_n = 0;
        g_rand_first = -1;
        Apply(input);
        Fix();
        g_seed = Next();
        g_rand_hint = Next();
        if (group.seed) group.seed(k);
        Capture(input);

        // the task runner's three words (ignored by a phase), or the group's arguments
        std::uint32_t a[kArgs] = {Next(), Next(), Next()};
        if (group.args) {
            for (unsigned i = 3; i < kArgs; ++i) a[i] = Next();
            group.args(k, a);
        }
        const Clone& c = group.clones[k];
        g_calm = c.calm;
        for (int pass = 0; pass < 2; ++pass) {
            Apply(input);
            State& out = pass ? ours : theirs;
            const void* const fn = pass ? c.ours : clones[k];
            g_active = pass == 1;
            const std::uint32_t answer =
                group.args ? reinterpret_cast<FnArgs>(const_cast<void*>(fn))(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9])
                           : reinterpret_cast<Fn3>(const_cast<void*>(fn))(a[0], a[1], a[2]);
            g_active = false;
            if (c.ret_mask) Log5(kReturnTag, answer & c.ret_mask, 0, 0, 0);
            Capture(out);
        }
        g_calm = false;
        for (unsigned i = 0; i < Used(theirs.log_n); ++i) {
            const std::uint32_t w = theirs.log[i].what;
            const unsigned s = w >= kPhaseTag ? w - kPhaseTag : w;
            if (w < kMoreTag && s < g_slot_n) {
                ++g_slots[s].calls;
                ++calls;
            }
        }
        if (theirs.log_n > kLog)
            bof3::Fatal("magic_harness: %s made %u calls, the log holds %u", group.clones[k].name, theirs.log_n, kLog);
        if (!Same(theirs, ours)) {
            ++bad_per[k];
            if (++bad <= 12) {
                std::uint32_t region, offset;
                const unsigned first = FirstDifference(theirs, ours);
                Where(first, region, offset);
                bof3::Log("shadow      %s self-test MISMATCH: round %u, %s, log %u / %u (first differing entry %u), first "
                          "differing byte %u (0x%X + 0x%X)",
                          group.shadow, round, c.name, theirs.log_n, ours.log_n, FirstLogDifference(theirs, ours), first,
                          (unsigned)region, (unsigned)offset);
            }
        }
    }
    Apply(saved);
    for (unsigned t = 0; t < group.n_data_tables; ++t)
        for (unsigned i = 0; i < group.data_tables[t].entries; ++i)
            move_script::SetLong(Mem(group.data_tables[t].at + 4 * i), static_cast<std::int32_t>(kept[t][i]));

    bof3::Log("shadow      %s self-test: %u rounds over %u functions (%u each), %u calls to the stand-ins, %u MISMATCHES; "
              "%u bytes of state (%u regions) and the stand-ins' log compared",
              group.shadow, per * group.n_clones, group.n_clones, per, calls, bad, g_bytes, g_region_n);
    // in lines of at most 900 characters (bof3::Log holds 1,024)
    char line[900];
    unsigned n = 0;
    bool more = false;   // a line of it already logged
    for (unsigned i = 0; i < g_slot_n; ++i) {
        if (g_slots[i].calls == 0) continue;
        if (n + 64 >= sizeof line) {
            bof3::Log("shadow      %s coverage%s: %s,", group.shadow, more ? ", continued" : " (calls the originals made)", line);
            n = 0;
            more = true;
        }
        const int w = g_slots[i].handler
                          ? std::snprintf(line + n, sizeof line - n, "%sphase 0x%X %u", n ? ", " : "",
                                          (unsigned)g_slots[i].address, g_slots[i].calls)
                          : std::snprintf(line + n, sizeof line - n, "%s%s %u", n ? ", " : "", g_slots[i].name,
                                          g_slots[i].calls);
        if (w > 0) n += static_cast<unsigned>(w);
    }
    if (n || !more)
        bof3::Log("shadow      %s coverage%s: %s", group.shadow, more ? ", continued" : " (calls the originals made)", n ? line : "none");
    if (bad) {
        for (unsigned k = 0; k < group.n_clones; ++k)
            if (bad_per[k]) bof3::Log("shadow      %s: %s mismatched in %u rounds", group.shadow, group.clones[k].name, bad_per[k]);
        bof3::Fatal("%s differs from the original in %u self-test rounds", group.shadow, bad);
    }
    g_group = nullptr;
}

}  // namespace magic_harness
