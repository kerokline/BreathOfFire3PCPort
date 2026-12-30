// Moved here by tools/move_funcs.py from area_cell_hook.cpp, event_ops.cpp, field_e2.cpp, field_modes.cpp, rest_2b.cpp, scena_sx.cpp, title_states.cpp (docs/source-layout-round.md).
#include "game/field/field_7.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "bof3/symbols.gen.h"
#include "common/asm_name.h"
#include "game/area_cell_hook_callees.h"
#include "game/area_harness.h"
#include "game/cheats.h"
#include "game/dat_load.h"   // DIV-0223: DatLoad_TextBlock*
#include "game/event_ops_callees.h"
#include "game/event_script.h"   // DIV-0191: g_mountain_passes
#include "game/field/field_7_callees.h"
#include "game/field/field_idle.h"
#include "game/field_e2.h"
#include "game/field_e2_callees.h"
#include "game/field_modes_callees.h"
#include "game/lang_layout.h"
#include "game/map_rim.h"
#include "game/move_script_bytes.h"
#include "game/psp_code.h"
#include "game/rdata_consts.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/rest_2b_callees.h"
#include "game/scena_sx_callees.h"
#include "game/scenario_harness.h"
#include "game/text_advance.h"
#include "game/title_states.h"
#include "hook/behaviour.h"
#include "hook/detour.h"
#include "hook/host.h"
#include "hook/log.h"
#include "hook/snapshot.h"
#include "hook/task_yield.h"   // unit Y2b: Field_ModeDispatch's frame
#include "os/env.h"

namespace {

namespace at = field_7::at;

}  // namespace

using namespace event_ops;

namespace {

using namespace field_modes;

}  // namespace

namespace event_ops {

using move_script::At;

using move_script::Long;

using move_script::Word;

}  // namespace event_ops

namespace {

// The whole part of a 16.16 position, as the original pushes it: the high
// half of the dword, which the callee reads as a short.
short Whole(std::uint32_t v) { return static_cast<short>(v >> 16); }

}  // namespace

// original 0x56E050: the area's step hook - Area_ReturnGate first (1 if it
// fires), then the handler of 38 areas (docs/event-ops.md section 6), its al
// sign-extended; 0 for any other area.
// As the original has it: area 0x4C's handler 0x40EB90 is called with no
// arguments pushed (it reads none).
// DIV-0191 (switch MountainPasses, docs/mountain-passes.md section 2): on
// the two maps with a new road, a step whose target is a door cell, a Mt.
// Levett band cell or the Zublo stored exit arms that place's own link
// (Area_LinkAt of its link cell), so the plate, confirm and the stored
// exit act on the right place whichever cell the party came from. The
// original arms only on arrival at the link cell itself.
// Levett's cells only once the crossing is recorded (MountainPasses_Bits bit
// 0): until then the hidden object at (0x38, 0x39) cuts the band, so the link
// the party came over is the right one, and (0x37, 0x39), a north-east cell
// here, is reached from the south-west - arming it put a first visit in at
// the far door.
static void MountainPasses_StepArm(unsigned short area, int cx, int cz) {
    struct Arm { unsigned char x, z, lx, lz; };
    static constexpr Arm kZublo[] = {{0x37, 0x1D, 0x37, 0x1E}, {0x36, 0x1B, 0x35, 0x1B}, {0x33, 0x1A, 0x33, 0x1B}};
    static constexpr Arm kLevett[] = {{0x38, 0x38, 0x39, 0x38}, {0x37, 0x39, 0x39, 0x38}, {0x38, 0x39, 0x39, 0x38},
                                      {0x37, 0x3A, 0x36, 0x3B}, {0x36, 0x3A, 0x36, 0x3B}};
    const Arm* arms = nullptr;
    unsigned n = 0;
    if (area == 87) { arms = kZublo; n = sizeof kZublo / sizeof kZublo[0]; }
    else if (area == 16 && (MountainPasses_Bits & 1)) { arms = kLevett; n = sizeof kLevett / sizeof kLevett[0]; }
    for (unsigned i = 0; i < n; ++i)
        if (arms[i].x == cx && arms[i].z == cz) { event_ops::g.link_at(arms[i].lx, arms[i].lz); return; }
}

namespace {

// move_script::SetWord: named in full below (source-layout B0, a clash on SetWord)
// move_script::Word: named in full below (source-layout B0, a clash on Word)
using U = std::uint32_t;

unsigned char& BFieldE2(U a) { return *move_script::At(a); }

U LFieldE2(U a) { return static_cast<U>(move_script::Long(move_script::At(a))); }

std::uint16_t WFieldE2(U a) { return move_script::Word(move_script::At(a)); }

void SetW(U a, unsigned v) { move_script::SetWord(move_script::At(a), v); }

using Handler = void (__cdecl*)();

// A .data table's entry read in place (swapped for recorders while the fuzz
// runs); an entry that is not code - an index past the table - aborts, where
// the original jumps there (scena_sc0.cpp's CodeAt).
U CodeAtFieldE2(U table, U index, const char* who) {
    const U cell = table + 4u * index;
    const U entry = LFieldE2(cell);
    // A code word: hosted a VA in BOF3.exe's .text, in bof3x.exe a function of ours
    // the bind table names (common/image_base.h IsCodeWord); not the trap, not data.
    if (!scenario_harness::g_active && !::bof3::IsCodeWord(entry))
        bof3::Fatal("%s: index %u reads 0x%X at 0x%X (VA 0x%X), not code - past its table (the original jumps there)", who,
                    (unsigned)index, (unsigned)entry, (unsigned)cell, (unsigned)::bof3::VaOf(cell));
    return entry;
}

signed char TailState() { return AreaW0c_TailState; }

void TailDone() {
    AreaW0a_TailKind = 0;
    AreaW0c_TailState = 0;
    AreaW0c_TailSub = 0;
}

void TailStep(unsigned char state) { AreaW0c_TailState = state; }

}  // namespace

namespace field_modes {

using move_script::At;

using move_script::Long;

}  // namespace field_modes

namespace {

using VoidFn = void (__cdecl*)();

// A table of code pointers in the exe's data, read as the original reads it:
// afresh, and indexed without a bound.
VoidFn Entry(std::uint32_t table, int index) {
    return CodeFn(VoidFn, static_cast<std::uint32_t>(field_modes::Long(field_modes::At(table + 4u * static_cast<std::uint32_t>(index)))));
}

using move_script::At;

// kRank: now AreaW3c_ItemPick (symbols.toml). u8: the score's rank 0..5
constexpr ::bof3::image::Va kTriggerCounter{0x903848};   // u8: the chapters' counter the handlers wait on

unsigned char& BRest2b(U address) { return move_script::At(address)[0]; }

using move_script::Long;

using move_script::SetLong;

using move_script::SetWord;

// kPartyCombo: now AreaW0b_PartySet (symbols.toml). 0xFF when the demo ends (PSX 0x80145020)
// kMusicTrack: now Music_Track (symbols.toml). the track Music_Play last started, 0xFF none
constexpr ::bof3::image::Va kScenarioBytes{0x8034E0};  // Cond_ByteFA and the nine bytes after it (PSX 0x8014686C)

const std::uint32_t kCondFlags = Low32(Cond_Flags);

}  // namespace

// original 0x56D5E0: start scenario chapter `chapter` (PSX 0x801A870C). The
// chapter byte is Cond_ByteFA (PSX 0x8014686C, the index into the scenario
// vtable table the dispatcher Field_ModeDispatch reads); the scenario's
// state bytes after it are cleared, and the chapter's own Cond_Flags dword
// zeroed and remembered at 0x929ED0. Then its DAT (0x306 + chapter), a wait
// for it - a field frame without the event script each frame, unless no
// area is loaded (Game_AreaNumber 0xFFFF) or an area change is pending
// (Field_Request 5) - and the scenario's first frame (a tail jump).
//
// As the original has it: the argument's low byte only, sign-extended for
// the Cond_Flags index, so chapters 0x80..0xFF reach below Cond_Flags; no
// bounds check. The bytes 0x8034E1..0x8034E9 are zeroed whatever the chapter
// (MoveScript_Var7 is 0x8034E4, Field_StepCountPrev 0x8034E8). File_LoadDone
// is asked before any frame; on the PC it is always done, so the loop body
// never runs.
extern "C" void __cdecl Scenario_Start(int chapter) {
    const auto c = static_cast<signed char>(chapter);
    unsigned char* const s = move_script::At(::bof3::Img(kScenarioBytes.v));
    s[0] = static_cast<unsigned char>(c);
    s[2] = 0;
    s[3] = 0;
    s[4] = 0;
    move_script::SetWord(s + 6, 0);
    s[5] = 0;
    s[1] = 0;
    move_script::SetWord(s + 8, 0);
    const std::uint32_t flags = kCondFlags + static_cast<std::uint32_t>(8 * static_cast<int>(c));
    move_script::SetLong(move_script::At(flags), 0);
    Chapter_FlagRow = static_cast<std::int32_t>(flags);
    title_states::gTitleStates.scenario_load();
    while (title_states::gTitleStates.load_done() == 0) {
        if (Game_AreaNumber != 0xFFFF && Field_Request != 5) title_states::gTitleStates.loading_frame();
        title_states::gTitleStates.sleep(1);
    }
    title_states::gTitleStates.mode_dispatch();
}

// original 0x56D670: the current chapter's DAT (PSX 0x801A880C, which loads
// 0x295 + chapter, SCENA<chapter>.EMI). As the original has it: the chapter
// byte sign-extended.
extern "C" void __cdecl Scenario_Load(void) {
    title_states::gTitleStates.load_dat(static_cast<int>(Cond_ByteFA) + 0x306);
}

// original 0x56D690 (PSX 0x801A8834): slot 0 of the current chapter's vtable, then the tail
// dispatcher (PSX thunk 0x801A8834, which calls slot 0 and 0x801A8BF8).
// As the original has it: the chapter Cond_ByteFA is signed and unchecked;
// the table is read afresh; the tail is a jump, here a call.
//
// The frame list (unit Y2b; hook/task_yield.h, docs/yield-site-record.md 9):
// the slot-0 call is frame 23, since a scene step below it may yield and the
// tail is work after it. Its rest is ModeDispatchAfterSlot0, called here and by
// site 27's resume. Nothing of this frame is alive across the call: the tail
// reads nothing of it.
void bof3::task_yield::ModeDispatchAfterSlot0(const unsigned char*) {
    field_modes::g.mode_tail();
}

extern "C" void __cdecl Field_ModeDispatch(void) {
    const auto vtable = static_cast<std::uint32_t>(field_modes::Long(field_modes::At(::bof3::Img(Scenario_Hooks_addr) + 4u * static_cast<std::uint32_t>(static_cast<int>(Cond_ByteFA)))));
    {
        const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameModeDispatch);
        Entry(vtable, 0)();
    }
    bof3::task_yield::ModeDispatchAfterSlot0(nullptr);
}

// original 0x56D6B0 (PSX 0x801A8880): with the object's +0x89 bit 6, Field_ObjectTriggerByKind
// (object); else the chapter's vtable slot 1 (Scenario_Hooks[Cond_ByteFA]
// +4) with the object. Then +0x86 = 0xFF. Called by Field_ObjectIdle when
// +0x86 is not 0xFF, and by FE1's 0x52F8F0. PSX twin 0x801A8880 (call, a
// hypothesis).
//
// The frame list (unit Y2c; hook/task_yield.h, docs/yield-site-record.md 10):
// the slot-1 call is frame 13, since a chapter's object handler under it may
// yield (L2, the Flier's gift, through Scena03_ObjectHook's last call). Its
// locals are the object as a byte (ObjectTag); an object with no tag - the
// passage record of Field_PassageTrigger, frame 14 - marks nothing. The rest
// is ObjectTriggerAfterHook, called here and by site 27's resume.
void bof3::task_yield::ObjectTriggerAfterHook(const unsigned char* locals) {
    ObjectOfTag(locals[0], "Field_ObjectTrigger")[0x86] = 0xFF;
}

extern "C" void __cdecl Field_ObjectTrigger(unsigned char* object) {
    if (object[0x89] & 0x40) {
        SH_CALL(Field_ObjectTriggerByKind)(object);
    } else {
        const U hooks = LFieldE2(::bof3::Img(field_e2::at::kScenarioHooks) + 4u * static_cast<U>(static_cast<std::int32_t>(Cond_ByteFA)));
        const U entry = CodeAtFieldE2(hooks, 1, "Field_ObjectTrigger");
        unsigned char tag = 0;
        if (bof3::task_yield::ObjectTag(object, &tag)) {
            const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameObjectTrigger, &tag, 1);
            CodeFn(void (__cdecl*)(unsigned char*), entry)(object);
        } else {
            CodeFn(void (__cdecl*)(unsigned char*), entry)(object);
        }
    }
    object[0x86] = 0xFF;
}

// original 0x56D6F0: Field_StatusBits |= 0x80. No PSX twin paired.
extern "C" void __cdecl Field_SetStatus80(void) { Field_StatusBits = static_cast<unsigned char>(Field_StatusBits | 0x80); }

// original 0x56D700: the step's hook (no PSX twin found) - the chapter
// record's +8 (by Cond_ByteFA, signed), and if that declines, Area_StepHook.
// Sprite_Current is put back after. The answer is the hook's al,
// sign-extended, or Area_StepHook's.
extern "C" int __cdecl Scenario_StepHook(std::int32_t x, std::int32_t z) {
    const ChapterHooks* const record = event_ops::g.chapter_hooks[Cond_ByteFA];
    unsigned char* const saved = Sprite_Current;
    int r = static_cast<signed char>(CodeFn(Hook, record->step)(x, z));
    if (r == 0) r = event_ops::g.area_step(x, z);
    Sprite_Current = saved;
    return r;
}

// original 0x56D750: the same with the record's +0xC and Area_ArriveHook -
// called when a walk lands (0x52E580's path; nothing in this file).
extern "C" int __cdecl Scenario_ArriveHook(std::int32_t x, std::int32_t z) {
    const ChapterHooks* const record = event_ops::g.chapter_hooks[Cond_ByteFA];
    unsigned char* const saved = Sprite_Current;
    int r = static_cast<signed char>(CodeFn(Hook, record->arrive)(x, z));
    if (r == 0) r = event_ops::g.area_arrive(x, z);
    Sprite_Current = saved;
    return r;
}

// original 0x56D7A0 (PSX 0x801A8A3C): the cell a leader faces, (x, z): the chapter's vtable
// slot 4 (Scenario_Hooks[Cond_ByteFA] +0x10), when it is not 0, with (x, z);
// its al not negative (movsx) answers 1. Else Area_CellHook(x, z), whose eax
// it answers. Sprite_Current, read on entry, is put back on both paths.
// Called by Field_LeaderTalkTest. PSX twin 0x801A8A3C (call-anchored, a
// hypothesis).
extern "C" int __cdecl Scenario_CellHook(unsigned x, unsigned z) {
    unsigned char* const kept = Sprite_Current;
    const U hooks = LFieldE2(::bof3::Img(field_e2::at::kScenarioHooks) + 4u * static_cast<U>(static_cast<std::int32_t>(Cond_ByteFA)));
    const U hook = LFieldE2(hooks + 0x10);
    if (hook != 0) {
        const U entry = CodeAtFieldE2(hooks, 4, "Scenario_CellHook");
        const unsigned char answer = CodeFn(unsigned char (__cdecl*)(unsigned, unsigned), entry)(x, z);
        if (static_cast<signed char>(answer) >= 0) {
            Sprite_Current = kept;
            return 1;
        }
    }
    const int answer = SH_CALL(Area_CellHook)(x, z);
    Sprite_Current = kept;
    return answer;
}

// original 0x56D800: which of `count` (a byte) 5-byte cell records at `table`
// the cell (x, z) (bytes) stands in, facing right: +0 the area (a byte, to
// Game_AreaNumber), +1 x, +2 z, +3 bit 7 a run along z (else along x) and the
// facing in its low nibble (8: any; else Party_Members's first record +8 must
// match), +4 the run's length (0: none). The first record matching answers
// its index; one whose cell matches but whose facing does not is passed over
// (the next record, not the next cell); none, 0xFF. The run's cells are
// tested from its far end; the sums are not wrapped at a byte. The chapters'
// cell hooks call it with their Scena<NN>_CellRecords. No PSX twin paired.
extern "C" std::uint32_t __cdecl Field_CellTriggerAt(unsigned char* table, unsigned count_arg, unsigned x_arg,
                                                      unsigned z_arg) {
    const unsigned count = count_arg & 0xFF;
    const unsigned x = x_arg & 0xFF, z = z_arg & 0xFF;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned char* const r = table + 5 * i;
        bool hit = false;
        for (int k = static_cast<int>(r[4]) - 1; k >= 0; --k) {
            if (r[0] != Game_AreaNumber) break;
            if (r[3] & 0x80) {
                if (x == r[1] && z == static_cast<unsigned>(r[2] + k)) hit = true;
            } else {
                if (x == static_cast<unsigned>(r[1] + k) && z == r[2]) hit = true;
            }
            if (hit) break;
        }
        if (!hit) continue;
        const unsigned facing = r[3] & 0xF;
        if (facing == 8 || facing == Party_Members[0].direction) return i;
    }
    return 0xFF;
}

// original 0x56D8B0: a tail jump through the two-entry table 0x662CD0 on the
// s8 at 0x9039F2 (PSX 0x801A8BF8 on 0x801448E6): 0 is the set-up 0x56D8C0,
// which sets it to 1; 1 is Field_ModeTailRun. Unchecked.
extern "C" void __cdecl Field_ModeTail(void) { Entry(::bof3::Img(kTailTable), Field_TailPhase)(); }

// original 0x56D8C0: state 0 of the dispatcher 0x56D8B0 (PSX 0x801A8C34):
// its state byte to 1 so the next frame runs entry 1 (0x56D920), the six
// bytes and two words around it zeroed, and 16 bytes of the story flags
// (Cond_Flags + 0xA0) seeded from the table at 0x662CD8.
//
// As the original has it: four dword copies (the PSX copies bytewise); the
// table and the flags do not overlap, so the order is unobservable.
extern "C" void __cdecl Scenario_SubInit(void) {
    unsigned char* const s = move_script::At(::bof3::Img(ScenaSc7_DrawPool_addr));
    s[2] = 1;
    s[0] = 0;
    s[3] = 0;
    s[4] = 0;
    move_script::SetWord(s + 6, 0);
    s[5] = 0;
    s[1] = 0;
    move_script::SetWord(s + 8, 0);
    for (unsigned i = 0; i < 16; i += 4) move_script::SetLong(move_script::At(::bof3::Img(Cond_Flags_addr) + 0xa0 + i), move_script::Long(move_script::At(::bof3::Img(Scenario_SubInitTable_addr) + i)));
}

// original 0x56D920: a tail jump through 0x662CE8 on the s8 at 0x9039F3 (PSX
// 0x801A8CB4 on 0x801448E7); entry 0 is a bare ret. Unchecked.
//
// Ours: with no tail armed (kind 0), FieldIdle_Tick first - the place the
// Definitive Edition romhack hooked by pointing the US table's slot 0 (GAME.EMI
// 0x801C84BC, the PC's 0x662CE8 slot 0) at its own chain. Off, it does nothing.
// The kind is read once, as the original's single jump reads it: a tail the
// idle frame arms (DIV-0223) runs from the next frame, as the hack's does,
// whose chain is slot 0's entry itself.
extern "C" void __cdecl Field_ModeTailRun(void) {
    const signed char kind = AreaW0a_TailKind;
    if (kind == 0) FieldIdle_Tick();
    Entry(::bof3::Img(Field_ModeTailKinds_addr), kind)();
}

// --- the field's idle frame: the mod behaviours (docs/mods.md 11) ------------

namespace field_idle {

std::uint8_t g_ally_close_menu = 0;
std::uint8_t g_ally_pending = 0;
std::uint16_t g_smoke_steps = 0;
std::uint8_t g_master_pending = 0;
std::uint8_t g_master_active = 0;
std::uint8_t g_master_swapped = 0;
std::uint8_t g_master_home = 0;
std::uint8_t g_warp_asked = 0;
std::uint8_t g_warp_open = 0;
std::uint8_t g_warp_page = 0;
std::uint8_t g_warp_rebuild = 0;
std::uint8_t g_warp_chosen = 0;
std::uint8_t g_warp_choice = 0;

}  // namespace field_idle

namespace {

// --- DIV-0225 TownWarp: the mod's data and the menu (docs/town-warp.md) ------

// The visited word: save block +0x10AC (PSX 0x80145984), the hack's offset.
// TownWarp_Visited (symbols.toml); bits 0..30 the towns, bit 31 "the warp is
// learned" (the hack's version 1.4; in 1.0 it was "forgotten once").
constexpr std::uint32_t kWarpLearned = 0x80000000u;
// Version 1.4's teaching (boot 0x80156228): record 4 holding ability 0x40 in
// any of its four lists is the moment; record 1's type-1 list takes 0x6F.
constexpr unsigned kWarpSignRecord = 4, kWarpPupilRecord = 1;
constexpr unsigned char kWarpSignAbility = 0x40, kWarpAbility = 0x6F;
constexpr unsigned kWarpMaxTowns = 31;
constexpr unsigned kWarpPage = 4;            // names a page (the hack's sltiu 4; "more" adds 4)
constexpr unsigned kWarpEntries = kWarpPage + 2;   // the names, "more", "cancel"
constexpr unsigned char kWarpMore = 0xFE, kWarpCancel = 0xFF;   // the hack's entry ids
constexpr unsigned kAreaCount = 200;         // Area_Descriptors' pointers (camp-masters.md 2)
constexpr unsigned char kChoiceCode = 0x14;  // the message's choice control (msg_box.cpp MsgBox_StatePrint)
constexpr std::uint32_t kWarpTextRoom = 0x800;     // the text chunk kept whole
constexpr std::uint32_t kWarpMessageRoom = 0x400;  // a page built
// The box's message word (PSX 0x801490A8): 0 as a script message opens it,
// 0xFFFF "no message follows" from a choice handler (item_use_callees.h kMessage).
constexpr ::bof3::image::Va kWarpMessageWord{0x7DEE48};

struct WarpRow {
    std::uint16_t town, area, flags;
    std::int32_t x, z;
};

WarpRow g_warp_rows[kWarpMaxTowns];
unsigned g_warp_towns = 0;                   // the table's n; 0 until tag 0 is taken
unsigned char g_warp_text[kWarpTextRoom];    // tag 1's payload, whole
std::uint32_t g_warp_text_bytes = 0;         // 0 until tag 1 is taken
unsigned g_warp_text_towns = 0;
const unsigned char* g_warp_header = nullptr;   // the question, ending in its choice control
std::uint32_t g_warp_header_bytes = 0;
const unsigned char* g_warp_label[2] = {};      // "more", "cancel", with their NUL
std::uint32_t g_warp_label_bytes[2] = {};
const unsigned char* g_warp_name[kWarpMaxTowns] = {};
std::uint32_t g_warp_name_bytes[kWarpMaxTowns] = {};

// The page as built (the hack's buffer 0x80017000 and its entry ids
// 0x80016F10): the box reads the bytes from Msgbox_Base, so they are saved
// with the quicksave.
// Msgbox_Base and MenuWindows_ListText name it by a word: the room of ours
// when based (docs/quicksave-portable-audit.md 3.5; based-image-design.md 5.1).
BOF3_IN_WINDOW(unsigned char[kWarpMessageRoom], g_warp_message);
std::uint32_t g_warp_message_bytes = 0;
unsigned char g_warp_ids[kWarpEntries];
std::uint8_t g_warp_count = 0;

std::uint16_t U16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }

std::int32_t S32(const std::uint8_t* p) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
                                     (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24));
}

void WarpTakeTable(const std::uint8_t* p, std::uint32_t size) {
    if (size < 2 || p[0] != 1)
        bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 0 is not version 1 (%u bytes)", static_cast<unsigned>(size));
    const unsigned n = p[1];
    if (n < 1 || n > kWarpMaxTowns || size != 2 + 16u * n)
        bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 0 holds %u towns in %u bytes (1..%u towns, 16 bytes each)", n,
                    static_cast<unsigned>(size), kWarpMaxTowns);
    for (unsigned i = 0; i < n; ++i) {
        const std::uint8_t* r = p + 2 + 16 * i;
        WarpRow row{U16(r), U16(r + 2), U16(r + 4), S32(r + 8), S32(r + 12)};
        if (U16(r + 6) != 0 || row.area >= kAreaCount || row.town >= kAreaCount)
            bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 0 row %u is not a town and an area below %u", i, kAreaCount);
        g_warp_rows[i] = row;
    }
    g_warp_towns = n;
}

void WarpTakeText(const std::uint8_t* p, std::uint32_t size) {
    if (size < 2 || size > kWarpTextRoom || p[0] != 1)
        bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 1 is not version 1 within 0x%X bytes (0x%X bytes)",
                    static_cast<unsigned>(kWarpTextRoom), static_cast<unsigned>(size));
    const unsigned n = p[1];
    if (n < 1 || n > kWarpMaxTowns) bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 1 names %u towns", n);
    std::memcpy(g_warp_text, p, size);
    std::uint32_t at = 2;
    for (unsigned s = 0; s < n + 3; ++s) {
        if (at + 2 > size) bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 1 ends inside string %u", s);
        const std::uint32_t len = U16(g_warp_text + at);
        const unsigned char* str = g_warp_text + at + 2;
        if (at + 2 + len > size) bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 1 string %u runs past the chunk", s);
        if (s == 0) {
            // The question: text, then its 4-byte choice control with no
            // entry yet; no NUL (the hack copies it as a C string).
            if (len < 5 || str[len - 4] != kChoiceCode || (str[len - 1] & 0x0F) != 0 || std::memchr(str, 0, len))
                bof3::Fatal("DIV-0225 TownWarp: the question (kind 21 tag 1) does not end in an empty choice control");
            g_warp_header = str;
            g_warp_header_bytes = len;
        } else {
            if (len < 2 || str[len - 1] != 0 || std::memchr(str, 0, len - 1))
                bof3::Fatal("DIV-0225 TownWarp: string %u of kind 21 tag 1 is not one string with its NUL", s);
            if (s <= 2) {
                g_warp_label[s - 1] = str;
                g_warp_label_bytes[s - 1] = len;
            } else {
                g_warp_name[s - 3] = str;
                g_warp_name_bytes[s - 3] = len;
            }
        }
        at += 2 + len;
    }
    if (at != size) bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag 1 has 0x%X bytes past its strings", static_cast<unsigned>(size - at));
    g_warp_text_towns = n;
    g_warp_text_bytes = size;
}

void SetMessageWord(unsigned v) { move_script::SetWord(move_script::At(::bof3::Img(kWarpMessageWord.v)), v); }

// The hidden file's page build (0x80016074): the question, then the visited
// towns after the `page` first, 4 at most; a fifth adds "more" and stops;
// "cancel" always; the control's last byte the entry count | 0x10 (the list
// form). The box is opened on it as a script message is: both pointers, the
// message word 0, MsgBox_Reset, Field_Request 2. The hack also points the
// standing descriptor's +0x34 at its answer (skipped for a null descriptor);
// ours marks the box the menu's (TownWarpChoice).
void WarpBuildPage() {
    unsigned char* const out = g_warp_message;
    std::memcpy(out, g_warp_header, g_warp_header_bytes);
    std::uint32_t used = g_warp_header_bytes;
    const auto put = [&](const unsigned char* s, std::uint32_t n) {
        if (used + n > kWarpMessageRoom)
            bof3::Fatal("DIV-0225 TownWarp: a page of 0x%X bytes; the room is 0x%X", static_cast<unsigned>(used + n),
                        static_cast<unsigned>(kWarpMessageRoom));
        std::memcpy(out + used, s, n);
        used += n;
    };
    const std::uint32_t visited = TownWarp_Visited;
    unsigned skip = field_idle::g_warp_page, k = 0;
    for (unsigned i = 0; i < g_warp_towns; ++i) {
        if (((visited >> i) & 1u) == 0) continue;
        if (skip != 0) {
            --skip;
            continue;
        }
        if (k >= kWarpPage) {
            g_warp_ids[k++] = kWarpMore;
            put(g_warp_label[0], g_warp_label_bytes[0]);
            break;
        }
        g_warp_ids[k++] = static_cast<unsigned char>(i);
        put(g_warp_name[i], g_warp_name_bytes[i]);
    }
    g_warp_ids[k++] = kWarpCancel;
    put(g_warp_label[1], g_warp_label_bytes[1]);
    out[g_warp_header_bytes - 1] = static_cast<unsigned char>(k | 0x10);
    g_warp_count = static_cast<std::uint8_t>(k);
    g_warp_message_bytes = used;
    field_idle::g_warp_choice = 1;
    Msgbox_Base = Low32(out);
    MenuWindows_ListText = Low32(out);
    SetMessageWord(0);
    SH_CALL(MsgBox_Reset)();
    Field_Request = 2;
}

// The hidden file's +0 (0x8001602C): page, rebuild and chosen 0,
// ScriptFlags_Set40, the first page, the menu open.
void WarpOpen() {
    field_idle::g_warp_page = 0;
    field_idle::g_warp_rebuild = 0;
    field_idle::g_warp_chosen = 0;
    field_idle::g_warp_choice = 0;
    SH_CALL(ScriptFlags_Set40)();
    WarpBuildPage();
    field_idle::g_warp_open = 1;
    bof3::Log("DIV-0225    TownWarp: the menu opens in area %u (visited 0x%08X)", static_cast<unsigned>(Game_AreaNumber),
              static_cast<unsigned>(TownWarp_Visited));
}

// The hidden file's +8 (0x800161E0), each idle world-map frame while the
// menu is open: nothing while the box is up; then the box no longer the
// menu's; "more" builds the next page; else the menu closes,
// ScriptFlags_Clear40, and a chosen town is entered as the world map's walk
// enters one (field_4.cpp Field_LeaderStepLands on a 0xAF cell): the link's
// high bits 0 (SharedScratch +1, Area_LinkAt's; PSX scratchpad 0x1F800001),
// Field_ChangeArea with the town's row, then ModeFlow_AreaTransition 0 (PSX
// 0x80143F1E). The hack's version 1.0 also stored Area_EnterTransition 0xC
// (PSX 0x80143F1D), the walk's other store; 1.4 took that store out (the
// hidden file, 0x800162B0 of 1.0), so ours does not make it.
void WarpStep() {
    if (Field_Request == 2) return;
    field_idle::g_warp_choice = 0;
    if (field_idle::g_warp_rebuild != 0) {
        field_idle::g_warp_rebuild = 0;
        WarpBuildPage();
        return;
    }
    field_idle::g_warp_open = 0;
    SH_CALL(ScriptFlags_Clear40)();
    if (field_idle::g_warp_chosen == 0) return;
    const unsigned town = field_idle::g_warp_chosen - 1u;
    field_idle::g_warp_chosen = 0;
    if (town >= g_warp_towns) bof3::Fatal("DIV-0225 TownWarp: town %u chosen of %u", town, g_warp_towns);
    const WarpRow& row = g_warp_rows[town];
    SharedScratch.b_01 = 0;
    SH_CALL(Field_ChangeArea)(row.area, row.x, row.z, row.flags);
    ModeFlow_AreaTransition = 0;
    bof3::Log("DIV-0225    TownWarp: town %u, area %u at (%#x, %#x), flags %u", town, static_cast<unsigned>(row.area),
              static_cast<unsigned>(row.x), static_cast<unsigned>(row.z), static_cast<unsigned>(row.flags));
}

void WarpNeedsData() {
    if (g_warp_towns == 0 || g_warp_text_bytes == 0)
        bof3::Fatal("DIV-0225 TownWarp is on, and the mod's town-warp data was not taken (FIRST.DAT kind 21; "
                    "docs/town-warp.md 4)");
}

}  // namespace

namespace field_idle {

void TownWarpTake(std::uint32_t tag, const std::uint8_t* payload, std::uint32_t size) {
    if (!bof3::BehaviourOn(bof3::behaviours::Id::TownWarp)) return;   // passed over, as any kind we do not use
    if (tag == 0) WarpTakeTable(payload, size);
    else if (tag == 1) WarpTakeText(payload, size);
    else bof3::Fatal("DIV-0225 TownWarp: FIRST.DAT kind 21 tag %u; this build knows tags 0 and 1", static_cast<unsigned>(tag));
}

void TownWarpFirstLoaded() {
    if (!bof3::BehaviourOn(bof3::behaviours::Id::TownWarp)) return;
    if (g_warp_towns == 0)
        bof3::Fatal("DIV-0225 TownWarp is on, and FIRST.DAT has no town-warp table (kind 21 tag 0, the mod's layer "
                    "mod-<id>): build the mod again with this release, with TownWarp in its needs (docs/town-warp.md 4)");
    if (g_warp_text_bytes == 0)
        bof3::Fatal("DIV-0225 TownWarp is on, and FIRST.DAT has no town-warp text (kind 21 tag 1, the mod's language "
                    "layer mod-<id>-<tag>): build the mod again with this release, and play it in its disc's language "
                    "(docs/town-warp.md 4)");
    if (g_warp_text_towns != g_warp_towns)
        bof3::Fatal("DIV-0225 TownWarp: the mod's table names %u towns and its text %u", g_warp_towns, g_warp_text_towns);
    // The longest page: the question, the four longest names, both labels.
    std::uint32_t longest[kWarpPage] = {};
    for (unsigned i = 0; i < g_warp_towns; ++i) {
        std::uint32_t b = g_warp_name_bytes[i];
        for (unsigned j = 0; j < kWarpPage; ++j)
            if (b > longest[j]) std::swap(b, longest[j]);
    }
    std::uint32_t page = g_warp_header_bytes + g_warp_label_bytes[0] + g_warp_label_bytes[1];
    for (const std::uint32_t b : longest) page += b;
    if (page > kWarpMessageRoom)
        bof3::Fatal("DIV-0225 TownWarp: the mod's longest page is 0x%X bytes; the room is 0x%X", static_cast<unsigned>(page),
                    static_cast<unsigned>(kWarpMessageRoom));
    bof3::Log("DIV-0225    TownWarp: the mod's table and text taken, %u towns", g_warp_towns);
}

unsigned char TownWarpUse() {
    if ((Field_InputFlags & 0x21) != 1) return 3;
    g_warp_asked = 1;
    return 1;
}

bool TownWarpChoice() { return g_warp_choice != 0 && bof3::BehaviourOn(bof3::behaviours::Id::TownWarp); }

void TownWarpAnswer() {
    const auto k = static_cast<signed char>(AreaW0c_ChoiceAnswer);
    if (k >= 0) {
        if (static_cast<unsigned>(k) >= g_warp_count)
            bof3::Fatal("DIV-0225 TownWarp: answer %d of a menu of %u entries", k, static_cast<unsigned>(g_warp_count));
        const unsigned char e = g_warp_ids[k];
        if (e == kWarpMore) {
            g_warp_page = static_cast<std::uint8_t>(g_warp_page + kWarpPage);
            g_warp_rebuild = 1;
        } else if (e != kWarpCancel) {
            g_warp_chosen = static_cast<std::uint8_t>(e + 1);
        }
    }
    SetMessageWord(0xFFFF);
}

}  // namespace field_idle

namespace {

// DIV-0223 CampMasters (docs/camp-masters.md): each master's home area by
// list entry (= the master, AreaW0c_TailSub), as the hack's GAME.EMI table
// 0x801AE31C picks its hidden files and as the release's own talks arm tail
// 4 in those areas (area 3's trigger 22 with 0, areas 61 and 55 with 1 and 2,
// ... area 91 with 0x10; camp-masters.md 1).
constexpr unsigned char kMasterHome[17] = {3, 61, 55, 68, 50, 59, 113, 74, 116, 98, 41, 37, 37, 37, 37, 143, 91};

// The text room at MessagePools: the most a text block covers
// (tools/loc_build.py TEXT_ROOM; text_draw.cpp kPoolRoom).
constexpr std::uint32_t kTextRoom = 0x8000;

// The arena's bytes the home area's text block covers, as they were before
// it landed, and how many.
unsigned char g_master_saved[kTextRoom];
std::uint32_t g_master_saved_bytes = 0;

unsigned char* TextArena() { return Wide(unsigned char*, ::bof3::Img(bof3::addr::MessagePools)); }

}  // namespace

namespace field_idle {

void ClearAtStart() {
    g_ally_close_menu = 0;
    g_ally_pending = 0;
    g_smoke_steps = 0;
    // DIV-0223: a game starts with its area's own text (Area_Enter loads it);
    // a side chunk still set aside is put back for its hash test to drop.
    if (g_master_swapped) DatLoad_TextBlockPutSideBack();
    g_master_pending = 0;
    g_master_active = 0;
    g_master_swapped = 0;
    g_master_home = 0;
    g_master_saved_bytes = 0;
    // DIV-0225: the menu's state; the mod's data stays (it is the title's).
    g_warp_asked = 0;
    g_warp_open = 0;
    g_warp_page = 0;
    g_warp_rebuild = 0;
    g_warp_chosen = 0;
    g_warp_choice = 0;
    g_warp_count = 0;
    g_warp_message_bytes = 0;
}

unsigned short TextArea(unsigned short standing) {
    if (g_master_swapped != 0 && bof3::BehaviourOn(bof3::behaviours::Id::CampMasters)) return g_master_home;
    return standing;
}

bool CampTalk() { return g_master_active != 0 && bof3::BehaviourOn(bof3::behaviours::Id::CampMasters); }

// State 1, after the CLUT row and before MasterTalk_Reset - where the hack's
// 0x801AE984 and 0x801CA650 run (the state's call of the SISYOU overlay's
// init made a call of them, which ends in it). A camp talk: the bytes the home
// area's text block covers saved, the block landed (DatLoad_TextBlockLand);
// from here CommitChoice and InButtonArea read the home area (TextArea). Once
// per talk: the state runs once, and a second landing would save the home's
// own text as the standing area's.
void CampMastersSwapIn() {
    if (g_master_active == 0 || g_master_swapped != 0) return;
    const unsigned entry = g_master_active - 1u;
    if (entry >= sizeof kMasterHome)
        bof3::Fatal("DIV-0223 CampMasters: master %u has no home area (list entries 0..16)", entry);
    const unsigned home = kMasterHome[entry];
    if (!Area_Descriptors[home]) bof3::Fatal("DIV-0223 CampMasters: area %u (master %u's) has no descriptor", home, entry);
    const int file = static_cast<int>(home + 3);   // Area_Enter's file of an area
    const std::uint32_t bytes = DatLoad_TextBlockBytes(file);
    if (bytes == 0)
        bof3::Fatal("DIV-0223 CampMasters: DAT file 0x%X (area %u, master %u's) has no text block (kind 0, tag 0)",
                    static_cast<unsigned>(file), home, entry);
    if (bytes > kTextRoom)
        bof3::Fatal("DIV-0223 CampMasters: area %u's text block is 0x%X bytes; the text room is 0x%X", home,
                    static_cast<unsigned>(bytes), static_cast<unsigned>(kTextRoom));
    std::memcpy(g_master_saved, TextArena(), bytes);
    g_master_saved_bytes = bytes;
    DatLoad_TextBlockLand(file);
    g_master_home = static_cast<std::uint8_t>(home);
    g_master_swapped = 1;
    bof3::Log("DIV-0223    CampMasters: master %u talks in area %u with area %u's text (0x%X bytes)", entry,
              static_cast<unsigned>(Game_AreaNumber), home, static_cast<unsigned>(bytes));
}

// State 3, after the party set's store and before Snd_LoadBankFile - where the
// hack's 0x801AE39C and 0x801CA6C8 run. A camp talk ends: the saved bytes put
// back, the standing area's reading-row side chunk with them, the flags 0.
void CampMastersSwapOut() {
    if (g_master_active == 0) return;
    g_master_active = 0;
    if (g_master_swapped == 0) return;
    std::memcpy(TextArena(), g_master_saved, g_master_saved_bytes);
    DatLoad_TextBlockPutSideBack();
    g_master_swapped = 0;
    g_master_home = 0;
    g_master_saved_bytes = 0;
}

}  // namespace field_idle

namespace {

// The quicksave participant "BEHAVIOURS" (docs/quicksave.md 5): the statics
// above, a byte copy each. A behaviour that adds a static adds it here and
// raises the version.
constexpr std::uint32_t kBehavioursVersion = 4;   // 2: DIV-0218's counter; 3: DIV-0223's talk and its saved bytes; 4: DIV-0225's menu and its page

void BehavioursSave(bof3::SnapshotWriter& w) {
    w.Put(kBehavioursVersion);
    w.Put(field_idle::g_ally_close_menu);
    w.Put(field_idle::g_ally_pending);
    w.Put(field_idle::g_smoke_steps);
    w.Put(field_idle::g_master_pending);
    w.Put(field_idle::g_master_active);
    w.Put(field_idle::g_master_swapped);
    w.Put(field_idle::g_master_home);
    w.Put(g_master_saved_bytes);
    w.Put(g_master_saved, g_master_saved_bytes);
    w.Put(field_idle::g_warp_asked);
    w.Put(field_idle::g_warp_open);
    w.Put(field_idle::g_warp_page);
    w.Put(field_idle::g_warp_rebuild);
    w.Put(field_idle::g_warp_chosen);
    w.Put(field_idle::g_warp_choice);
    w.Put(g_warp_count);
    w.Put(g_warp_ids, sizeof g_warp_ids);
    w.Put(g_warp_message_bytes);
    w.Put(g_warp_message, g_warp_message_bytes);
}

void BehavioursRestore(bof3::SnapshotReader& r) {
    if (r.Get<std::uint32_t>() != kBehavioursVersion) bof3::Fatal("snapshot: BEHAVIOURS' record is another version, past its check");
    field_idle::g_ally_close_menu = r.Get<std::uint8_t>();
    field_idle::g_ally_pending = r.Get<std::uint8_t>();
    field_idle::g_smoke_steps = r.Get<std::uint16_t>();
    const auto pending = r.Get<std::uint8_t>();
    const auto active = r.Get<std::uint8_t>();
    const auto swapped = r.Get<std::uint8_t>();
    const auto home = r.Get<std::uint8_t>();
    const auto bytes = r.Get<std::uint32_t>();
    if (bytes > kTextRoom) bof3::Fatal("snapshot: BEHAVIOURS' record holds 0x%X text bytes; the room is 0x%X", static_cast<unsigned>(bytes), static_cast<unsigned>(kTextRoom));
    if ((pending | active | swapped) != 0 && !bof3::BehaviourOn(bof3::behaviours::Id::CampMasters))
        bof3::Fatal("snapshot: taken during a master's talk from the master list (DIV-0223), and CampMasters is off");
    // A talk that held the home's text now and none in the record: the side
    // chunk set aside goes back (its hash test decides whether it is drawn).
    if (field_idle::g_master_swapped != 0 && swapped == 0) DatLoad_TextBlockPutSideBack();
    field_idle::g_master_pending = pending;
    field_idle::g_master_active = active;
    field_idle::g_master_swapped = swapped;
    field_idle::g_master_home = home;
    g_master_saved_bytes = bytes;
    r.Get(g_master_saved, bytes);
    // DIV-0225: the menu's state and the page the box reads (Msgbox_Base
    // points into it while the menu is up).
    const auto asked = r.Get<std::uint8_t>();
    const auto open = r.Get<std::uint8_t>();
    const auto page = r.Get<std::uint8_t>();
    const auto rebuild = r.Get<std::uint8_t>();
    const auto chosen = r.Get<std::uint8_t>();
    const auto choice = r.Get<std::uint8_t>();
    const auto count = r.Get<std::uint8_t>();
    unsigned char ids[kWarpEntries];
    r.Get(ids, sizeof ids);
    const auto message = r.Get<std::uint32_t>();
    if (message > kWarpMessageRoom || count > kWarpEntries)
        bof3::Fatal("snapshot: BEHAVIOURS' record holds a town-warp page of 0x%X bytes and %u entries", static_cast<unsigned>(message),
                    static_cast<unsigned>(count));
    if ((asked | open | rebuild | chosen | choice) != 0 && !bof3::BehaviourOn(bof3::behaviours::Id::TownWarp))
        bof3::Fatal("snapshot: taken while the town warp was asked for or open (DIV-0225), and TownWarp is off");
    field_idle::g_warp_asked = asked;
    field_idle::g_warp_open = open;
    field_idle::g_warp_page = page;
    field_idle::g_warp_rebuild = rebuild;
    field_idle::g_warp_chosen = chosen;
    field_idle::g_warp_choice = choice;
    g_warp_count = count;
    std::memcpy(g_warp_ids, ids, sizeof ids);
    g_warp_message_bytes = message;
    r.Get(g_warp_message, message);
}

// The record checked before a byte of the span is written (Snapshot_Register's
// check): every condition BehavioursRestore fails on - another version, a
// record of another size, text or a page past its room, a talk or a menu
// taken under a behaviour this start has off - is a refusal here, so a record
// that passes reaches none of its Fatals (docs/state-by-name-participants.md 3).
// The layout is fixed-width bytes and words: the same at both widths and on
// both systems, so the version stays 4.
bool BehavioursCheck(bof3::SnapshotReader& r, std::string& why, std::string& detail) {
    char text[200];
    const auto damaged = [&](const char* what) {
        why = "damaged";
        detail = std::string("BEHAVIOURS' record: ") + what;
        return false;
    };
    const auto setting = [&](const char* name, const char* what) {
        why = std::string("other settings (") + name + ")";
        std::snprintf(text, sizeof text, "BEHAVIOURS' record: %s, and %s is off in this start", what, name);
        detail = text;
        return false;
    };
    if (r.Left() < 4) return damaged("no version word");
    const std::uint32_t version = r.Get<std::uint32_t>();
    if (version != kBehavioursVersion) {
        why = "another behaviours record";
        std::snprintf(text, sizeof text, "BEHAVIOURS' record is version %u; this build reads %u only", static_cast<unsigned>(version),
                      static_cast<unsigned>(kBehavioursVersion));
        detail = text;
        return false;
    }
    if (r.Left() < 1 + 1 + 2 + 4 + 4) return damaged("the talk's bytes run past the record");
    r.Skip(1 + 1 + 2);
    const auto pending = r.Get<std::uint8_t>(), active = r.Get<std::uint8_t>(), swapped = r.Get<std::uint8_t>();
    r.Skip(1);
    const auto bytes = r.Get<std::uint32_t>();
    if (bytes > kTextRoom) return damaged("the talk's saved text is past its room");
    if (r.Left() < std::size_t{bytes} + 7 + kWarpEntries + 4) return damaged("the saved text or the town warp's bytes run past the record");
    if ((pending | active | swapped) != 0 && !bof3::BehaviourOn(bof3::behaviours::Id::CampMasters))
        return setting("CampMasters", "taken during a master's talk from the master list (DIV-0223)");
    r.Skip(bytes);
    const auto asked = r.Get<std::uint8_t>(), open = r.Get<std::uint8_t>();
    r.Skip(1);
    const auto rebuild = r.Get<std::uint8_t>(), chosen = r.Get<std::uint8_t>(), choice = r.Get<std::uint8_t>();
    const auto count = r.Get<std::uint8_t>();
    r.Skip(kWarpEntries);
    const auto message = r.Get<std::uint32_t>();
    if (message > kWarpMessageRoom || count > kWarpEntries) return damaged("the town warp's page is past its room");
    if (r.Left() != message) return damaged("the town warp's page is not the rest of the record");
    if ((asked | open | rebuild | chosen | choice) != 0 && !bof3::BehaviourOn(bof3::behaviours::Id::TownWarp))
        return setting("TownWarp", "taken while the town warp was asked for or open (DIV-0225)");
    return true;
}

// BOF3X_SELFTEST_ONLY (exe host) or BOF3X_SHADOW=behaviours (hosted): a
// record of set statics read back the same, and the check's refusals on
// doctored copies. The statics as they were after.
void BehavioursSelfTest() {
    int fails = 0, cases = 0;
    const auto check = [&](bool ok, const char* what) {
        ++cases;
        if (ok) return;
        ++fails;
        bof3::Log("shadow      behaviours: FAIL %s", what);
    };
    const auto answer = [](const std::vector<unsigned char>& rec, std::string& why) {
        std::string detail;
        bof3::SnapshotReader rr("BEHAVIOURS", rec.data(), rec.size());
        const bool ok = BehavioursCheck(rr, why, detail);
        if (!ok) bof3::Log("shadow      behaviours: refused as the self-test means: %s - %s", why.c_str(), detail.c_str());
        return ok;
    };
    const auto refused = [&answer](const std::vector<unsigned char>& rec, const std::string& want) {
        std::string why;
        return !answer(rec, why) && why == want;
    };
    std::vector<unsigned char> was;
    {
        bof3::SnapshotWriter w(was);
        BehavioursSave(w);
    }
    // A record of statics no behaviour gates: the smoke's count, a page of three entries and its bytes.
    field_idle::g_smoke_steps = 0x1234;
    field_idle::g_ally_pending = 1;
    g_warp_count = 3;
    for (unsigned i = 0; i < kWarpEntries; ++i) g_warp_ids[i] = static_cast<unsigned char>(0x40 + i);
    g_warp_message_bytes = 5;
    std::memcpy(g_warp_message, "ABCDE", 5);
    std::vector<unsigned char> rec;
    {
        bof3::SnapshotWriter w(rec);
        BehavioursSave(w);
    }
    std::string why;
    check(answer(rec, why), "the check passes a record BehavioursSave wrote");
    check(rec.size() == 4 + 1 + 1 + 2 + 4 + 4 + 7 + kWarpEntries + 4 + 5, "the record is its fields, the same at both widths");
    field_idle::g_smoke_steps = 0;
    field_idle::g_ally_pending = 0;
    g_warp_count = 0;
    g_warp_message_bytes = 0;
    {
        bof3::SnapshotReader rr("BEHAVIOURS", rec.data(), rec.size());
        BehavioursRestore(rr);
        check(rr.Left() == 0, "the record read to its end");
    }
    check(field_idle::g_smoke_steps == 0x1234 && field_idle::g_ally_pending == 1 && g_warp_count == 3 && g_warp_ids[2] == 0x42 &&
              g_warp_message_bytes == 5 && std::memcmp(g_warp_message, "ABCDE", 5) == 0,
          "the statics back as at the save");
    const auto put = [](std::vector<unsigned char>& r, std::size_t at, std::uint32_t v) { std::memcpy(r.data() + at, &v, 4); };
    std::vector<unsigned char> d = rec;
    put(d, 0, kBehavioursVersion - 1);
    check(refused(d, "another behaviours record"), "version 3 is refused");
    put(d, 0, kBehavioursVersion + 1);
    check(refused(d, "another behaviours record"), "version 5 is refused");
    d = rec;
    d.pop_back();
    check(refused(d, "damaged"), "a record a byte short is refused");
    d = rec;
    d.push_back(0);
    check(refused(d, "damaged"), "a byte past the record's end is refused");
    d = rec;
    put(d, 4 + 1 + 1 + 2 + 4, kTextRoom + 1);   // the saved text's count
    check(refused(d, "damaged"), "saved text past its room is refused");
    d = rec;
    d[4 + 1 + 1 + 2] = 1;   // the master pending
    check(bof3::BehaviourOn(bof3::behaviours::Id::CampMasters) ? answer(d, why) : refused(d, "other settings (CampMasters)"),
          "a talk from the master list loads only with CampMasters on");
    d = rec;
    d[4 + 1 + 1 + 2 + 4 + 4 + 1] = 1;   // the town warp open
    check(bof3::BehaviourOn(bof3::behaviours::Id::TownWarp) ? answer(d, why) : refused(d, "other settings (TownWarp)"),
          "an open town warp loads only with TownWarp on");
    {
        bof3::SnapshotReader rr("BEHAVIOURS", was.data(), was.size());
        BehavioursRestore(rr);
    }
    if (fails) bof3::Fatal("behaviours self-test: %d check(s) failed (the log has each)", fails);
    bof3::Log("shadow      behaviours: self-test passed - %d cases: a %u-byte record read back the same, another version, "
              "a short or long record, text past its room and the CampMasters and TownWarp gates refused by the check",
              cases, static_cast<unsigned>(rec.size()));
}

}  // namespace

// The hack's slot-0 chain, case by case in its order (evidence: the patched US
// disc, GAME.EMI section 0): 0x801AE340 (CampMasters' pending master), then
// 0x801BB81C (TownWarp's town list), then 0x801B5860 (AllyAnywhere), then
// 0x8019C244 (TownWarp's world-map step). A later behaviour adds its case at
// its place in that order, behind its own BehaviourOn. A case that raises a
// request ends the chain for the frame, as the hack's does.
void FieldIdle_Tick() {
    // DIV-0223 CampMasters (PSX 0x801AE340): the master the list chose. The
    // request cleared, the talk marked a camp talk (the same value),
    // ScriptFlags_Set40, tail kind 4 at state 0 with the master as its
    // argument - the stores of the release's own arming (area 37's triggers)
    // and the state, as the hack's. The chain goes on: the hack's jumps on.
    if (bof3::BehaviourOn(bof3::behaviours::Id::CampMasters) && field_idle::g_master_pending != 0) {
        const std::uint8_t chosen = field_idle::g_master_pending;
        field_idle::g_master_pending = 0;
        field_idle::g_master_active = chosen;
        SH_CALL(ScriptFlags_Set40)();
        AreaW0a_TailKind = 4;
        AreaW0c_TailState = 0;
        AreaW0c_TailSub = static_cast<unsigned char>(chosen - 1);
    }
    // DIV-0225 TownWarp (PSX 0x801BB81C, in the hack's version 1.4 a jump to
    // new code in the boot program, 0x80156228): the warp learned, once.
    // While the word's bit 31 is clear: the forty bytes of record 4's four
    // ability lists (PSX 0x80144C54) searched for ability 0x40; found, the
    // word becomes bit 31 alone - every town before that moment forgotten -
    // and record 1's type-1 list (PSX 0x80144A72, ten bytes) takes 0x6F in
    // its first empty slot, unless a slot holds 0x6F already or none is
    // empty. The chain goes on. (Version 1.0 had another rule here: the party
    // set at 7 or more and not 12 cleared the word, and a level row taught
    // the ability.)
    const bool warp = bof3::BehaviourOn(bof3::behaviours::Id::TownWarp);
    if (warp) {
        WarpNeedsData();
        if ((TownWarp_Visited & kWarpLearned) == 0) {
            bool sign = false;
            for (const auto& list : CharacterRecords[kWarpSignRecord].abilities)
                for (const std::uint8_t id : list)
                    if (id == kWarpSignAbility) sign = true;
            if (sign) {
                TownWarp_Visited = kWarpLearned;
                std::uint8_t* const list = CharacterRecords[kWarpPupilRecord].abilities[1];
                std::uint8_t* free_slot = nullptr;
                bool held = false;
                for (unsigned i = 0; i < 10 && !held; ++i) {
                    if (list[i] == kWarpAbility) held = true;
                    else if (list[i] == 0 && free_slot == nullptr) free_slot = list + i;
                }
                if (!held && free_slot != nullptr) *free_slot = kWarpAbility;
                bof3::Log("DIV-0225    TownWarp: the warp learned (record %u holds ability 0x%02X); record %u %s", kWarpSignRecord,
                          static_cast<unsigned>(kWarpSignAbility), kWarpPupilRecord,
                          held ? "had it" : free_slot != nullptr ? "takes it" : "has no empty slot");
            }
        }
    }
    // DIV-0217 AllyAnywhere (PSX 0x801B5860): the member change the camp menu
    // let through off the world map. With the flag set and no request
    // pending, the flag is cleared and Field_Request 6 raised - the request
    // Party_Join raises for a fourth member, the party swap (GameMode_Field
    // case 6, ShopMode 6 PartyForm_Dispatch). The PSX writes its request byte
    // 0x80143BB0 the same 6 Party_Join's twin writes there. A request pending:
    // the flag waits for a later frame.
    if (bof3::BehaviourOn(bof3::behaviours::Id::AllyAnywhere) && field_idle::g_ally_pending != 0 && Field_Request == 0) {
        field_idle::g_ally_pending = 0;
        Field_Request = 6;
        return;
    }
    if (!warp) return;
    // DIV-0225 TownWarp (PSX 0x8019C244, 0x8019C2A8). Off the world map
    // (Field_InputFlags bit 0 clear): the first town whose area is the
    // standing one gets its visited bit - in version 1.4 only once the warp
    // is learned (bit 31 set; 0x8019C294). On the world map: the open menu's
    // frame; else a use of the ability waiting - dropped when bit 5 is set
    // (or bit 0 clear), kept while a request is pending, else the menu opens.
    const unsigned char flags = Field_InputFlags;
    if ((flags & 1) == 0) {
        for (unsigned i = 0; i < g_warp_towns; ++i) {
            if (Game_AreaNumber == g_warp_rows[i].town) {
                if ((TownWarp_Visited & kWarpLearned) != 0) TownWarp_Visited = TownWarp_Visited | (1u << i);
                break;
            }
        }
        return;
    }
    if (field_idle::g_warp_open != 0) {
        WarpStep();
        return;
    }
    if (field_idle::g_warp_asked == 0) return;
    if ((flags & 0x21) != 1) {
        field_idle::g_warp_asked = 0;
        return;
    }
    if (Field_Request != 0) return;
    field_idle::g_warp_asked = 0;
    WarpOpen();
}

// original 0x56D930 (slot 4): 0 - Field_ScriptFlags2 |= 7, LoadDatFile(0x31C),
// the state up; 1 - once File_LoadDone, Gfx_ClutStripCopyRow(2), 0x585A00,
// the state up; 2 - a tail jump to 0x586670 (a dispatch on 0x9398CF); 3 -
// the party set 0x90412C |= 0x80 and Snd_LoadBankFile(0x2C2 + its low seven
// bits), the state up; 4 - once File_LoadDone, Field_ScriptFlags2 &= ~7,
// ScriptFlags_Clear40, the tail cleared; 5 - with Cond_ByteFE at 2, state 0.
extern "C" void __cdecl FieldTail_LoadBank(void) {
    switch (TailState()) {
    case 0:
        BFieldE2(::bof3::Img(field_e2::at::kScriptFlags2)) = static_cast<unsigned char>(BFieldE2(::bof3::Img(field_e2::at::kScriptFlags2)) | 7);
        SH_CALL(LoadDatFile)(0x31C);
        AreaW0c_TailState = static_cast<unsigned char>(static_cast<unsigned char>(AreaW0c_TailState) + 1);
        return;
    case 1:
        if (SH_CALL(File_LoadDone)() == 0) return;
        SH_CALL(Gfx_ClutStripCopyRow)(2);
        // DIV-0223 CampMasters: a talk from the master list - the home area's
        // text block in place before the talk starts (field_idle.h).
        if (bof3::BehaviourOn(bof3::behaviours::Id::CampMasters)) field_idle::CampMastersSwapIn();
        SH_AT(void (__cdecl*)(), field_e2::at::kLoadWait.v)();
        AreaW0c_TailState = static_cast<unsigned char>(static_cast<unsigned char>(AreaW0c_TailState) + 1);
        return;
    case 2:
        SH_AT(void (__cdecl*)(), field_e2::at::kLoadStep.v)();
        return;
    case 3: {
        const auto set = static_cast<unsigned char>(AreaW0b_PartySet | 0x80);
        AreaW0b_PartySet = set;
        // DIV-0223 CampMasters: the talk is over - the standing area's text
        // block put back before the bank reload (field_idle.h).
        if (bof3::BehaviourOn(bof3::behaviours::Id::CampMasters)) field_idle::CampMastersSwapOut();
        SH_CALL(Snd_LoadBankFile)((set & 0x7Fu) + 0x2C2u);
        AreaW0c_TailState = static_cast<unsigned char>(static_cast<unsigned char>(AreaW0c_TailState) + 1);
        return;
    }
    case 4:
        if (SH_CALL(File_LoadDone)() == 0) return;
        Field_ScriptFlags2 = Field_ScriptFlags2 & 0xFFF8u;
        SH_CALL(ScriptFlags_Clear40)();
        TailDone();
        return;
    case 5:
        if (Cond_ByteFE == 2) AreaW0c_TailState = 0;
        return;
    default: return;
    }
}

// original 0x56DA10 (slot 5): 0 - unless a message is up (Field_Request 2),
// ScriptFlags_Set40 and state 1; 1 - Party_DropIn(0x662DE8[argument]), state
// 2; 2 - once the counter byte 0x90384B is 0x20, the timer 0x9039F6 = 0x10
// and state 3; 3 - once the timer counts down to 0, Field_ChangeArea by the
// argument (0 and 4: area 0x6C at (0x11, 0x59) facing 0x85; 1 and 2: 0x22 at
// (0x34, 0x43), 0x81; 3 and 5: 4 at (0x3E, 5), 0x81; above 5 none) and state
// 4; 4 - once the counter byte is 0x31, it 0, ScriptFlags_Clear40, story
// flags 0x1E and 0x1F cleared, the tail cleared.
extern "C" void __cdecl FieldTail_DropInMove(void) {
    switch (TailState()) {
    case 0:
        if (Field_Request == 2) return;
        SH_CALL(ScriptFlags_Set40)();
        TailStep(1);
        return;
    case 1:
        SH_CALL(Party_DropIn)(BFieldE2(::bof3::Img(field_e2::at::kDropInTable) + AreaW0c_TailSub));
        TailStep(2);
        return;
    case 2:
        if (BFieldE2(::bof3::Img(field_e2::at::kCounterB)) != 0x20) return;
        SetW(::bof3::Img(field_e2::at::kTailTimer), 0x10);
        TailStep(3);
        return;
    case 3: {
        const auto left = static_cast<std::uint16_t>(WFieldE2(::bof3::Img(field_e2::at::kTailTimer)) - 1u);
        SetW(::bof3::Img(field_e2::at::kTailTimer), left);
        if (left != 0) return;
        switch (AreaW0c_TailSub) {
        case 0:
        case 4: SH_CALL(Field_ChangeArea)(0x6C, 0x110000, 0x590000, 0x85); break;
        case 1:
        case 2: SH_CALL(Field_ChangeArea)(0x22, 0x340000, 0x430000, 0x81); break;
        case 3:
        case 5: SH_CALL(Field_ChangeArea)(4, 0x3E0000, 0x50000, 0x81); break;
        default: break;
        }
        TailStep(4);
        return;
    }
    case 4:
        if (BFieldE2(::bof3::Img(field_e2::at::kCounterB)) != 0x31) return;
        BFieldE2(::bof3::Img(field_e2::at::kCounterB)) = 0;
        SH_CALL(ScriptFlags_Clear40)();
        SH_CALL(Flags_Clear)(move_script::At(::bof3::Img(Cond_Flags_addr) + 0xa0), 0x1E);
        SH_CALL(Flags_Clear)(move_script::At(::bof3::Img(Cond_Flags_addr) + 0xa0), 0x1F);
        TailDone();
        return;
    default: return;
    }
}

// original 0x56DB80 (slot 10): two runs through a byte table, states 0..3 and
// 20..23 the same four steps - ScriptFlags_Set40 and Transition_Start(0);
// once Transition_Busy is 0, Draw_PassFlags 0, Party_HealJoined,
// Sound_StopMusic, Sound_LoadStream(0); once Sound_StreamDone,
// Sound_ResumeAll, Transition_Start(1), Draw_PassFlags 0x1F; once the wait
// word is 0 - then state 10 for the first, and for the second the menu set
// up (0x929F00 = 0, 0x929F0C = 0xFE, 0x929EC2 = 1, 0x929EC3 = 0, Game_Mode 7)
// and state 6. State 5: unless a message is up, ScriptFlags_Set40 and state
// 6; 6: the same menu set-up and state 7; 7: once Game_Mode is 2, state 10;
// 10: the argument not 0xFF, Msg_OpenScript(it) and Field_Request 2 - state
// 11; 11: once no message is up, ScriptFlags_Clear40, the tail cleared.
// States 4, 8, 9, 12..19 do nothing.
extern "C" void __cdecl FieldTail_HealAndMenu(void) {
    static const unsigned char kCase[24] = {0, 1, 2, 3, 13, 4, 5, 6, 13, 13, 7, 8, 13, 13, 13, 13, 13, 13, 13, 13, 9, 10, 11, 12};
    const signed char state = TailState();
    if (static_cast<U>(static_cast<std::int32_t>(state)) > 0x17) return;
    auto rest = [](unsigned char next) {
        if (Transition_Busy != 0) return;
        Draw_PassFlags = 0;
        SH_CALL(Party_HealJoined)();
        SH_CALL(Sound_StopMusic)();
        SH_CALL(Sound_LoadStream)(0);
        TailStep(next);
    };
    auto resume = [](unsigned char next) {
        if (SH_CALL(Sound_StreamDone)() == 0) return;
        SH_CALL(Sound_ResumeAll)();
        SH_CALL(Transition_Start)(1);
        Draw_PassFlags = 0x1F;
        TailStep(next);
    };
    switch (kCase[state]) {
    case 0:
    case 9:
        SH_CALL(ScriptFlags_Set40)();
        SH_CALL(Transition_Start)(0);
        TailStep(kCase[state] == 0 ? 1 : 0x15);
        return;
    case 1: rest(2); return;
    case 10: rest(0x16); return;
    case 2: resume(3); return;
    case 11: resume(0x17); return;
    case 3:
        if (Transition_Busy != 0) return;
        TailStep(0xA);
        return;
    case 4:
        if (Field_Request == 2) return;
        SH_CALL(ScriptFlags_Set40)();
        TailStep(6);
        return;
    case 5:
        BattleE1_Mode = 0;
        ShopStates_ShopNumber = 0;
        ModeStates_ShopObject = 0xFE;
        BFieldE2(::bof3::Img(field_e2::at::kFieldEC2)) = 1;
        Game_Mode = 7;
        TailStep(7);
        return;
    case 6:
        if (Game_Mode != 2) return;
        TailStep(0xA);
        return;
    case 7: {
        const unsigned char message = AreaW0c_TailSub;
        if (message != 0xFF) {
            SH_CALL(Msg_OpenScript)(message);
            Field_Request = 2;
        }
        TailStep(0xB);
        return;
    }
    case 8:
        if (Field_Request == 2) return;
        SH_CALL(ScriptFlags_Clear40)();
        TailDone();
        return;
    case 12:
        if (Transition_Busy != 0) return;
        BattleE1_Mode = 0;
        ModeStates_ShopObject = 0xFE;
        BFieldE2(::bof3::Img(field_e2::at::kFieldEC2)) = 1;
        ShopStates_ShopNumber = 0;
        Game_Mode = 7;
        TailStep(6);
        return;
    default: return;
    }
}

// original 0x56DDD0 (slot 6): 0 - ScriptFlags_Set40, Msg_OpenScript(0xD8),
// Field_Request 2 and the state up; 1 - once no message is up,
// ScriptFlags_Clear40 and the tail cleared.
extern "C" void __cdecl FieldTail_Message(void) {
    switch (TailState()) {
    case 0: {
        SH_CALL(ScriptFlags_Set40)();
        SH_CALL(Msg_OpenScript)(0xD8);
        const auto next = static_cast<unsigned char>(static_cast<unsigned char>(AreaW0c_TailState) + 1);
        Field_Request = 2;
        AreaW0c_TailState = next;
        return;
    }
    case 1:
        if (Field_Request == 2) return;
        SH_CALL(ScriptFlags_Clear40)();
        TailDone();
        return;
    default: return;
    }
}

// original 0x56DE30 (slot 27): a tail jump through WorldMap_FieldHooks by
// WorldMap_RecordIndex's low byte (0..11; past the twelve ours aborts where
// the original jumps into Field_ObjectTriggers).
extern "C" void __cdecl FieldTail_WorldMapHook(void) {
    const U index = SH_CALL(WorldMap_RecordIndex)() & 0xFF;
    CodeFn(Handler, CodeAtFieldE2(::bof3::Img(WorldMap_FieldHooks_addr), index, "FieldTail_WorldMapHook"))();
}

// original 0x56DE50 (slot 44): 0 - unless a message is up: bit (argument) of
// 0x904650 set, the system message 0x4172 + argument copied (8 bytes, the
// CRT's copy) into Text_Records, Msg_OpenSystem(0xFA), Field_Request 2,
// Sound_StopMusic, Sound_LoadStream(9), state 1; 1 - once Sound_StreamDone
// and no message is up, Sound_ResumeAll, the byte 0x903804 points at 0,
// ScriptFlags_Clear40, the tail cleared. Bit (argument) of 0x904650 is the
// dragon gene's (Gene_Bits) and message 0xFA names it.
//
// DIVERGENCE DIV-0166 (known-defects D351): the copy (`push 8` ... `call
// 0x5B9450` at 0x56DED1..0x56DEE2) is strncpy, so a name of 8 bytes or more
// leaves Text_Records' first record unterminated and the message prints on
// into whatever an earlier copy left at +8. The US disc (GAME.EMI#0
// 0x801A83DC; a `sb $zero` to the buffer + 8 after the copy) terminates it;
// the JP (0x801A93E4) does not. With g_name_nul (1 through
// PatchBytes("GeneNameNul") in FieldE2_Inject, after the self-test) the byte
// at +8 is 0 after the copy, as on the US disc.
namespace field_e2 { std::uint8_t g_name_nul = 0; }

extern "C" void __cdecl FieldTail_FlagMessage(void) {
    switch (TailState()) {
    case 0: {
        if (Field_Request == 2) return;
        SH_CALL(Flags_Set)(move_script::At(::bof3::Img(Gene_Bits_addr)), AreaW0c_TailSub);
        const unsigned char* const text = SH_CALL(Msg_SystemPtr)(AreaW0c_TailSub + 0x4172u);
        char* const name = reinterpret_cast<char*>(move_script::At(::bof3::Img(field_e2::at::kTextRecords)));
        SH_CALL(Crt_strncpy)(name, reinterpret_cast<const char*>(text), 8);
        if (field_e2::g_name_nul) name[8] = 0;
        SH_CALL(Msg_OpenSystem)(0xFA);
        Field_Request = 2;
        SH_CALL(Sound_StopMusic)();
        SH_CALL(Sound_LoadStream)(9);
        TailStep(1);
        return;
    }
    case 1:
        if (SH_CALL(Sound_StreamDone)() == 0) return;
        if (Field_Request == 2) return;
        SH_CALL(Sound_ResumeAll)();
        *move_script::At(AreaW1a_FocusObject) = 0;
        SH_CALL(ScriptFlags_Clear40)();
        TailDone();
        return;
    default: return;
    }
}

// original 0x56DF10 (slot 55): 0 - ScriptFlags_Set40, Msg_OpenScript(0x21)
// when Inventory_Count(0, 0x57, 0) is not 0, else (0x20); Field_Request 2,
// the state up; 1 - once no message is up, ScriptFlags_Clear40, the kind and
// state 0 (the argument kept); 2 - once no message is up: the highest set
// story flag n of 0xFF..0xF6 picks the area 0xB9 - (0xFF - n) (0xAF with
// none: the word of a dword 0xB9 + k * 0xFFFF); the leader's position and
// Game_AreaNumber kept at 0x904148..0x904150; Field_ChangeArea(area,
// 0x430000, 0x160000, 4), Field_ScriptFlags2 |= 0x40, ScriptFlags_Clear40,
// the kind and state 0.
extern "C" void __cdecl FieldTail_StoryWarp(void) {
    switch (TailState()) {
    case 0: {
        SH_CALL(ScriptFlags_Set40)();
        const bool has = static_cast<std::uint16_t>(SH_CALL(Inventory_Count)(0, 0x57, 0)) != 0;
        SH_CALL(Msg_OpenScript)(has ? 0x21 : 0x20);
        const auto next = static_cast<unsigned char>(static_cast<unsigned char>(AreaW0c_TailState) + 1);
        Field_Request = 2;
        AreaW0c_TailState = next;
        return;
    }
    case 1:
        if (Field_Request == 2) return;
        SH_CALL(ScriptFlags_Clear40)();
        AreaW0a_TailKind = 0;
        AreaW0c_TailState = 0;
        return;
    case 2: {
        if (Field_Request == 2) return;
        U flag = 0xFF, area = 0xB9;
        for (;;) {
            if (SH_CALL(Flags_Test)(move_script::At(::bof3::Img(Cond_Flags_addr) + 0xa0), flag) != 0) break;
            --flag;
            area += 0xFFFF;
            if (static_cast<std::int32_t>(flag) < 0xF6) break;
        }
        ReturnPoint_X = static_cast<U>(Party_Members[0].x);
        ReturnPoint_Z = static_cast<U>(Party_Members[0].z);
        ReturnPoint_Area = Game_AreaNumber;
        SH_CALL(Field_ChangeArea)(area, 0x430000, 0x160000, 4);
        BFieldE2(::bof3::Img(field_e2::at::kScriptFlags2)) = static_cast<unsigned char>(BFieldE2(::bof3::Img(field_e2::at::kScriptFlags2)) | 0x40);
        SH_CALL(ScriptFlags_Clear40)();
        AreaW0a_TailKind = 0;
        AreaW0c_TailState = 0;
        return;
    }
    default: return;
    }
}

// original 0x56E020 (PSX 0x801A96D4): Field_ObjectTriggers' entry for the object's +0x86 (the
// table read from 0x662E1C: entry n is Field_ObjectTriggers[n - 1], entry 0
// WorldMap_FieldHooks' last), called with (object, the story flags
// 0x904030). Past the table ours aborts where the original calls data.
// PSX twin 0x801A96D4 (call, a hypothesis).
extern "C" void __cdecl Field_ObjectTriggerByKind(unsigned char* object) {
    const U entry = CodeAtFieldE2(::bof3::Img(WorldMap_FieldHooks_addr) + 0x2c, object[0x86], "Field_ObjectTriggerByKind");
    CodeFn(void (__cdecl*)(unsigned char*, unsigned char*), entry)(object, move_script::At(::bof3::Img(Cond_Flags_addr) + 0xa0));
}

// original 0x56E040: Field_ObjectTriggers[1] (0x662E20) - the chapters'
// counter 0x903848 = 0xF0; al 0 (the rest of eax the caller's). Its two
// arguments (the object, 0x904030) are not read.
extern "C" unsigned char __cdecl Field_TriggerCounterF0(unsigned char* object, unsigned char* flags) {
    (void)object;
    (void)flags;
    BRest2b(::bof3::Img(kTriggerCounter.v)) = 0xF0;
    return 0;
}

extern "C" int __cdecl Area_StepHook(std::int32_t x, std::int32_t z) {
    if (event_ops::g.return_gate(x, z)) return 1;
    if (g_mountain_passes) MountainPasses_StepArm(Game_AreaNumber, Whole(static_cast<std::uint32_t>(x)), Whole(static_cast<std::uint32_t>(z)));
    static const unsigned short kAreas[kStepCases] = {
        0x24, 0x2A, 0x2E, 0x31, 0x3B, 0x4B, 0x4C, 0x61, 0x64, 0x69, 0x6A, 0x70, 0x74, 0x87, 0x8C, 0x8F, 0x91, 0x92, 0x96,
        0xAA, 0xAB, 0xAC, 0xAE, 0xAF, 0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBF, 0xC0, 0xC1, 0xC5,
    };
    const unsigned short area = Game_AreaNumber;
    for (unsigned c = 0; c < kStepCases; ++c) {
        if (kAreas[c] != area) continue;
        if (c == kNoArgsCase) return static_cast<signed char>(reinterpret_cast<unsigned char (__cdecl*)()>(reinterpret_cast<void*>(event_ops::g.area_step_handlers[c]))());
        return static_cast<signed char>(event_ops::g.area_step_handlers[c](x, z));
    }
    return 0;
}

// original 0x56E440: the return gate (PSX FUN_801A9A98, test for test) - outside area 0xBB,
// with Field_InputFlags exactly 0x40 and Cond_ByteFD 1, a step onto a 0xA1
// cell at z 0x10.8 or more while story flag 0x77 is set: the flag cleared,
// the return point's counter byte 0, Field_ChangeArea to the return point
// 0x904148 with 4.
extern "C" unsigned char __cdecl Area_ReturnGate(std::int32_t x, std::int32_t z) {
    if (Game_AreaNumber == 0xBB) return 0;
    if (Field_InputFlags != 0x40) return 0;
    if (Cond_ByteFD != 1) return 0;
    const auto row = static_cast<std::int32_t>(static_cast<std::uint32_t>(z) + 0x8000u) >> 16;
    if (event_ops::g.byte_at(Whole(static_cast<std::uint32_t>(x)), static_cast<short>(row)) != 0xA1) return 0;
    if (z < 0x108000) return 0;
    if (!event_ops::g.flags_test(event_ops::At(::bof3::Img(Cond_Flags_addr) + 0xa0), 0x77)) return 0;
    event_ops::At(::bof3::Img(ReturnPoint_X_addr))[0xA] = 0;
    event_ops::g.flags_clear(event_ops::At(::bof3::Img(Cond_Flags_addr) + 0xa0), 0x77);
    const unsigned char* const back = event_ops::At(::bof3::Img(ReturnPoint_X_addr));
    event_ops::g.change_area(event_ops::Word(back + 8), event_ops::Long(back), event_ops::Long(back + 4), 4);
    return 1;
}

// original 0x56E4E0: the area's arrive hook - the handler of 8 areas, its al
// sign-extended; 0 for any other area.
extern "C" int __cdecl Area_ArriveHook(std::int32_t x, std::int32_t z) {
    static const unsigned short kAreas[kArriveCases] = {0x28, 0x30, 0x6F, 0x94, 0xA7, 0xA9, 0xAB, 0xAD};
    const unsigned short area = Game_AreaNumber;
    for (unsigned c = 0; c < kArriveCases; ++c)
        if (kAreas[c] == area) return static_cast<signed char>(event_ops::g.area_arrive_handlers[c](x, z));
    return 0;
}

// original 0x56E670 (called only by 0x56D7A0, when the chapter's +0x10 is
// null or answers below 0): the first pair whose area byte - the low byte of
// its dword, zero-extended - equals the whole u16 Game_AreaNumber (so an area
// of 0x100 or more matches none); none, 0; else that pair's handler (x, z),
// its al sign-extended. The table is read in place, as the original's, so
// the fuzz's recorders stand in for its handlers.
extern "C" int __cdecl Area_CellHook(unsigned x, unsigned z) {
    namespace at = area_cell_hook::at;
    const unsigned area = Game_AreaNumber;
    unsigned i = 0;
    while (i < at::kPairCount && area_harness::Mem(::bof3::Img(Area_CellHooks_addr) + at::kPairStride * i)[0] != area) ++i;
    if (i == at::kPairCount) return 0;
    const auto handler = CodeFn(area_harness::Hook,
        static_cast<std::uint32_t>(move_script::Long(area_harness::Mem(::bof3::Img(Area_CellHooks_addr) + at::kPairStride * i + 4))));
    return static_cast<signed char>(handler(x, z));
}

void Field7_Inject() {
    BOF3_INJECT(Scenario_Start);
    BOF3_INJECT(Scenario_Load);
    BOF3_INJECT(Field_ModeDispatch);
    BOF3_INJECT(Field_ObjectTrigger);
    BOF3_INJECT(Field_SetStatus80);
    BOF3_INJECT(Scenario_StepHook);
    BOF3_INJECT(Scenario_ArriveHook);
    BOF3_INJECT(Scenario_CellHook);
    BOF3_INJECT(Field_CellTriggerAt);
    BOF3_INJECT(Field_ModeTail);
    BOF3_INJECT(Scenario_SubInit);
    BOF3_INJECT(Field_ModeTailRun);
    BOF3_INJECT(FieldTail_LoadBank);
    BOF3_INJECT(FieldTail_DropInMove);
    BOF3_INJECT(FieldTail_HealAndMenu);
    BOF3_INJECT(FieldTail_Message);
    BOF3_INJECT(FieldTail_WorldMapHook);
    BOF3_INJECT(FieldTail_FlagMessage);
    BOF3_INJECT(FieldTail_StoryWarp);
    BOF3_INJECT(Field_ObjectTriggerByKind);
    BOF3_INJECT(Field_TriggerCounterF0);
    BOF3_INJECT(Area_StepHook);
    BOF3_INJECT(Area_ReturnGate);
    BOF3_INJECT(Area_ArriveHook);
    BOF3_INJECT(Area_CellHook);
    if (bof3::IsExeHost() ? bof3::os::GetEnv("BOF3X_SELFTEST_ONLY", nullptr, 0) > 0 : bof3::WantsShadow("behaviours"))
        BehavioursSelfTest();
    bof3::Snapshot_Register("BEHAVIOURS", &BehavioursSave, &BehavioursRestore, nullptr, &BehavioursCheck);   // field_idle.h
}

void Field7FromFieldE2_Inject() {
    {
        // DIV-0166: after the self-test, which compared Capcom's unterminated copy.
        const std::uint8_t was = 0, is = 1;
        bof3::PatchBytes("GeneNameNul", &field_e2::g_name_nul, &was, &is, 1);
        bof3::Log("DIV-0166    message 0xFA's gene name is terminated after its 8-byte copy (on unless the line above says OFF)");
    }
}
