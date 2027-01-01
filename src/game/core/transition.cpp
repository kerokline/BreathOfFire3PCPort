// Moved here by tools/move_funcs.py from mode_flow.cpp, mode_rest.cpp, mode_states.cpp, mode_tasks.cpp, rest_3g.cpp (docs/source-layout-round.md).
#include "game/core/transition.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

#include "bof3/symbols.gen.h"
#include "game/achievements/achievements.h"
#include "game/area_data_reload.h"
#include "game/cheats.h"
#include "game/core/transition_callees.h"
#include "game/draw_pool.h"
#include "game/field/angel_tower_skip.h"
#include "game/field/field_idle.h"
#include "game/labels.h"
#include "game/map_rim.h"
#include "game/mode_flow.h"
#include "game/mode_flow_callees.h"
#include "game/mode_rest.h"
#include "game/mode_rest_callees.h"
#include "game/mode_states_callees.h"
#include "game/mode_tasks.h"
#include "game/move_script_bytes.h"
#include "game/music_resume.h"
#include "game/psp_code.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/rest_3g.h"
#include "game/rest_3g_callees.h"
#include "game/scenario_harness.h"
#include "game/solo/solo_battle.h"
#include "game/sound_rest.h"
#include "game/widescreen.h"
#include "game/window_task.h"
#include "hook/behaviour.h"
#include "hook/code_bytes.h"
#include "hook/detour.h"
#include "hook/log.h"
#include "hook/task_yield.h"
#include "input/sigma.h"

namespace {

namespace at = transition::at;

}  // namespace

using namespace mode_flow;

using namespace mode_states;

namespace mode_flow {

using move_script::At;

using move_script::Long;

using move_script::SetLong;

using move_script::SetWord;

using move_script::Word;

}  // namespace mode_flow

namespace {

// The fades' six bytes (mode_flow_callees.h): all to one value. The original
// stores them 0x90393F, 3E, 3D, 0x9038AF, AE, AD with nothing in between.
void SetFadeHold(unsigned char v) {
    for (unsigned i = 0; i < 3; ++i) {
        mode_flow::At(::bof3::Img(ModeFlow_FadeHoldA_addr))[i] = v;
        mode_flow::At(::bof3::Img(ModeFlow_FadeHoldB_addr))[i] = v;
    }
}

// The 16-bit words the camera transitions add to in memory: `add word`, so
// wrapping at 0x10000 and never carrying into the next word.
void AddWord(std::uint32_t address, int delta) { mode_flow::SetWord(mode_flow::At(address), static_cast<unsigned>(mode_flow::Word(mode_flow::At(address)) + delta)); }

constexpr std::uint32_t kCameraPitch = 0x929EC8;     // Camera_Angles[0]

constexpr std::uint32_t kCameraYaw = 0x929ECC;   // Camera_Yaw's low word

// An argument the original reads as a byte from its stack slot. Capcom's
// callers push whole registers (Transition_Start has 170 call sites, some
// `push eax` / `push ecx` with a byte loaded into the low 8 bits), and clang
// is entitled to assume an `unsigned char` argument arrives extended - so the
// byte is read from the slot itself, as the original's `movzx` does.
unsigned char SlotByte(const unsigned char& argument) { return *reinterpret_cast<const volatile unsigned char*>(&argument); }

// Kinds 10 and 17: the camera swings away while the screen fades to black
// (subtractive, slot 0). Each frame the tile is not yet done, the pitch and the
// yaw word turn by 11 and the distance shrinks by 50, the map view asked to
// redraw; the frame the fade finishes, nothing moves.
//
// The yield word (docs/state-by-name-sites.md): the loop is entered from its
// test, fresh with the level 0 and from site 6 with the take's level and step.
using bof3::task_yield::SwingOutLocals;
void SwingOutLoop(SwingOutLocals l) {
    while (mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), l.step, 1, 0, 2) == 0) {
        AddWord(::bof3::Img(kCameraPitch), 0xB);
        AddWord(::bof3::Img(kCameraYaw), 0xB);
        Camera_Distance = static_cast<short>(Camera_Distance - 0x32);
        MapView_Redraw = 2;
        Task_YieldAt(bof3::task_yield::kSiteSwingOut, 1, &l, sizeof l, mode_flow::g.sleep);
    }
    mode_flow::g.task_exit();
}
void SwingOut(int step) { SwingOutLoop({0, step}); }

// Kinds 11 and 18: the mirror. The camera is put at pitch 0xFEAB, yaw 0x355;
// five frames of fade-in from black whatever the tile says; then every frame
// the camera turns back by 11 and the distance grows by 50 until it reaches
// 0x5DC exactly, the tile drawn until it reports done and not after. Then
// pitch 0xFD56, yaw 0x200.
//
// As the original has it: the distance is compared for equality after the
// add, as 16 bits - a distance that does not come to 0x5DC in steps of 50
// turns the camera for ever; the stop is tested before the frame's sleep, so
// the last frame's turn is not slept on.
//
// The yield word (docs/state-by-name-sites.md): two loops, two sites. The
// opening is entered from its test with the frame to draw next (site 7 stands
// after frame `frame` slept, so its resume entry goes on with frame + 1); the
// turn is entered from its top, and its yield is mid-pass, so site 8's resume
// entry runs the rest of that pass (SwingInTurnRest) and then the loop.
using bof3::task_yield::SwingInOpenLocals;
using bof3::task_yield::SwingInTurnLocals;
void SwingInTurnRest(SwingInTurnLocals& l) {
    if (l.done == 0) l.done = mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), -0x400, 1, 0, 2);
}
void SwingInTurnLoop(SwingInTurnLocals l) {
    for (;;) {
        const auto distance = static_cast<std::uint16_t>(Camera_Distance + 0x32);
        AddWord(::bof3::Img(kCameraPitch), -0xB);
        AddWord(::bof3::Img(kCameraYaw), -0xB);
        Camera_Distance = static_cast<short>(distance);
        MapView_Redraw = 2;
        if (distance == 0x5DC) break;
        Task_YieldAt(bof3::task_yield::kSiteSwingInTurn, 1, &l, sizeof l, mode_flow::g.sleep);
        SwingInTurnRest(l);
    }
    Camera_Angles[0] = 0xFD56;
    mode_flow::SetWord(mode_flow::At(::bof3::Img(Camera_Yaw_addr)), 0x200);
    MapView_Redraw = 2;
    mode_flow::g.task_exit();
}
void SwingInOpenLoop(SwingInOpenLocals l) {
    for (; l.frame < 5; ++l.frame) {
        mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), -0x400, 1, 0, 2);
        Task_YieldAt(bof3::task_yield::kSiteSwingInOpen, 1, &l, sizeof l, mode_flow::g.sleep);
    }
    const unsigned char done = mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), -0x400, 1, 0, 2);
    SwingInTurnLoop({l.level, done});
}
void SwingIn() {
    Camera_Angles[0] = 0xFEAB;
    mode_flow::SetWord(mode_flow::At(::bof3::Img(Camera_Yaw_addr)), 0x355);
    MapView_Redraw = 2;
    SwingInOpenLoop({0x7FFF, 0});
}

// A countdown: frames 29..0, then seconds and minutes 59..0, then hours.
//
// As the original has it: all four bytes zero means stopped; each byte is
// decremented and tested as s8 (so 0x80 and above count as below zero). In
// range a countdown reaches 0:00:00:00 and stops (corrected 2026-11-10; the
// note here said never). The hour-0 branch below needs all zero before the
// decrement, which the first test returns on: only a byte of 0x80 or more
// reaches it (the PSX's 0x80199D9C is the same).
//
// DIV-0221 ShortSkillLockout (off by default): the frames byte reloads with 3,
// not 0x1D, so a countdown second is 4 frames, not 30 - the Definitive Edition
// romhack's change, made to both countdowns; evidence: its patched US disc,
// GAME section 0 at PSX 0x80198DD4 and 0x80198E90 (the reload's immediate).
void CountDown(std::uint32_t address) {
    unsigned char* const t = mode_flow::At(address);
    const unsigned char hours = t[0];
    if (hours == 0 && t[1] == 0 && t[2] == 0 && t[3] == 0) return;
    t[3] = static_cast<unsigned char>(t[3] - 1);
    if (static_cast<signed char>(t[3]) >= 0) return;
    t[3] = bof3::BehaviourOn(bof3::behaviours::Id::ShortSkillLockout) ? 3 : 0x1D;
    t[2] = static_cast<unsigned char>(t[2] - 1);
    if (static_cast<signed char>(t[2]) >= 0) return;
    t[2] = 0x3B;
    t[1] = static_cast<unsigned char>(t[1] - 1);
    if (static_cast<signed char>(t[1]) >= 0) return;
    if (hours == 0) {
        t[1] = 0;
        t[2] = 0;
    } else {
        t[1] = 0x3B;
        t[0] = static_cast<unsigned char>(hours - 1);
    }
}

using U = std::uint32_t;

using move_script::At;

using move_script::Long;

using move_script::SetWord;

using move_script::Word;

using HandlerModeRest = scenario_harness::Handler;

U UL(U a) { return static_cast<U>(move_script::Long(move_script::At(a))); }

std::int32_t I(U v) { return static_cast<std::int32_t>(v); }

U AddressOf(const void* p) { return Low32(p); }

void StepUp() { Game_Step = static_cast<unsigned short>(Game_Step + 1); }

// xor eax, eax; mov ax, [Game_Step]; jmp [table + eax * 4]: the table's
// `entries` steps read in place (the fuzz swaps the cells for recorders); a
// Fatal past them, where the original jumps through the dword after - for mode
// 3 the facing jitter's four bytes, for mode 5 the approach table's.
void StepDispatch(const char* who, U table, unsigned entries) {
    const unsigned step = Game_Step;
    if (step >= entries)
        bof3::Fatal("%s: Game_Step is %u, past the %u entries of 0x%X - the original jumps through the dword after "
                    "(docs/mode-rest.md section 6)",
                    who, step, entries, (unsigned)table);
    CodeFn(HandlerModeRest, UL(table + 4 * step))();
}

// call File_LoadDone; test eax, eax; jne done; loop: Task_Sleep(1);
// File_LoadDone; test; je loop.
void WaitLoad() {
    if (SH_CALL(File_LoadDone)() != 0) return;
    do SH_CALL(Task_Sleep)(1);
    while (SH_CALL(File_LoadDone)() == 0);
}

// cmp word [0x7E0678], 0x6E; jne; call 0x587C20; test eax, eax; jne: the word
// first, the whole of eax.
bool MusicWordAndSilent() { return ModeRest_MusicWord == 0x6E && SH_CALL(Sound_MusicPlaying)() == 0; }

// The battle steps' tail: the field objects' frame and a loading frame.
//
// The frame list (unit Y2c; task_yield.h, docs/yield-site-record.md 10): the
// objects' frame is frame 15, its rest the loading frame; each mode-5 step's
// call of BattleFrames is a frame of its own (16-22), whose rest is the step
// after it, with the byte the step keeps across it.
void BattleFrames() {
    {
        const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameBattleObjects);
        SH_CALL(Field_ObjectsFrame)();
    }
    bof3::task_yield::BattleFramesAfterObjects(nullptr);
}

// A mode-5 step's call of BattleFrames, marked as its frame with the byte it
// keeps across the call (none: `keep` unused).
void BattleFramesAt(std::uint8_t id, const unsigned char* keep = nullptr) {
    const bof3::task_yield::FrameAt frame(id, keep, keep ? 1u : 0u);
    BattleFrames();
}

// A frame's byte that the step holds as a flag: anything but 0 or 1 is no
// value the step wrote.
unsigned char FlagLocal(const unsigned char* locals, std::uint8_t id) {
    if (locals[0] > 1) bof3::Fatal("frame %u's rest: byte %u - not the step's", id, locals[0]);
    return locals[0];
}

}  // namespace

void bof3::task_yield::BattleFramesAfterObjects(const unsigned char*) { SH_CALL(Field_LoadingFrame)(); }

// The swings' resume entries (task_yield.h sites 6, 7, 8): the locals back,
// the entry cleared, then the loop from where the yield left it.
void __cdecl bof3::task_yield::ResumeSwingOut() {
    SwingOutLocals l;
    Task_YieldResume(kSiteSwingOut, &l, sizeof l);
    SwingOutLoop(l);
}

void __cdecl bof3::task_yield::ResumeSwingInOpen() {
    SwingInOpenLocals l;
    Task_YieldResume(kSiteSwingInOpen, &l, sizeof l);
    ++l.frame;   // the loop's step, which the sleep's return would have reached next
    SwingInOpenLoop(l);
}

void __cdecl bof3::task_yield::ResumeSwingInTurn() {
    SwingInTurnLocals l;
    Task_YieldResume(kSiteSwingInTurn, &l, sizeof l);
    SwingInTurnRest(l);   // the rest of the pass the yield stood in
    SwingInTurnLoop(l);
}

namespace mode_states {

using move_script::At;

using move_script::Long;

using move_script::SetWord;

using move_script::Word;

}  // namespace mode_states

namespace {

// A table of code pointers in the exe's data, read as the original reads it:
// afresh, and indexed without a bound.
mode_states::Handler Entry(std::uint32_t table, int index) {
    return CodeFn(mode_states::Handler,
        static_cast<std::uint32_t>(mode_states::Long(mode_states::At(table + 4u * static_cast<std::uint32_t>(index)))));
}

// The camera words: pitch Camera_Angles[0] and the yaw word Camera_Angles[2]
// (Camera_Yaw's low half), and their copies Light_AnglesCopy[0] / [2].
constexpr std::uint32_t kPitch = 0x929EC8, kYaw = 0x929ECC, kPitchCopy = 0x7E0680, kYawCopy = 0x7E0684;

short Signed16(std::uint32_t address) { return static_cast<short>(mode_states::Word(mode_states::At(address))); }

void AddWordModeStates(std::uint32_t address, int delta) { mode_states::SetWord(mode_states::At(address), mode_states::Word(mode_states::At(address)) + static_cast<unsigned>(delta)); }

// The same with a loading frame before each sleep (the mode handlers').
void WaitLoadFramed() {
    while (mode_states::g.load_done() == 0) {
        mode_states::g.loading_frame();
        mode_states::g.sleep(1);
    }
}

// GameMode_Field's bytes, unnamed (docs/mode-tasks.md section 3 has the PSX
// twin of each).
// kBattleCount: now Game_BattleCount (symbols.toml). dword, +1 entering mode 5 (PSX 0x80145028)
constexpr std::uint32_t kBattleBytes = 0x904AA0;     // three bytes zeroed entering mode 5 (PSX 0x801462DC)

// kFieldFlags: now Field_ScriptFlags2 (symbols.toml). byte |= 0x40 on the area change (PSX 0x80146256)
// kMusicTrack: now Music_Track (symbols.toml). the track Music_Play last started, 0xFF none
// kAreaTrack: now Area_MusicTrack (symbols.toml). the track the next area wants (PSX 0x80143F1F)
// kAreaTransition: now ModeFlow_AreaTransition (symbols.toml). Transition_Start's kind for the area change, 0xFF none
// kMenuBlock: now BattleE1_Mode (symbols.toml). the menu's state block (docs/menu-screens.md)
constexpr std::uint32_t kMode11Bytes = 0x905DA0;     // five bytes set entering mode 11 (PSX 0x80146268)

using HandlerRest3g = scenario_harness::Handler;

U ULRest3g(const unsigned char* p) { return static_cast<U>(move_script::Long(p)); }

U ULRest3g(U a) { return ULRest3g(move_script::At(a)); }

// xor eax, eax; mov ax, [Game_Step]; jmp [table + eax * 4]: the table's
// `entries` steps read in place (the fuzz swaps the cells for recorders); a
// Fatal past them, where the original jumps through the dword after - the next
// mode's table or data.
void StepDispatchRest3g(const char* who, U table, unsigned entries) {
    const unsigned step = Game_Step;
    if (step >= entries)
        bof3::Fatal("%s: Game_Step is %u, past the %u entries of 0x%X - the original jumps through the dword after "
                    "(docs/rest_3g.md section 7)",
                    who, step, entries, (unsigned)table);
    CodeFn(HandlerRest3g, ULRest3g(table + 4 * step))();
}

// The two framed waits of the mode steps: while the wait word is not 0, a frame
// and a sleep; while File_LoadDone answers 0, `frame` (if any) and a sleep.
//
// The yield word (docs/state-by-name-sites.md Part Y1): WaitWord's sleep is a
// site for each of its four callers (16..19), which name it: the helper is ours
// alone, called by name, so the site is an argument (B2's waits, called through
// callee tables, take theirs from WaitAt instead). The sleep ends the loop's
// pass, so the resume entry is the loop from its test; the frame callback is a
// constant of each caller, so nothing is kept. WaitLoadRest3g stays at no site
// (never reached: File_LoadDone answers at once here; the audit's "dead").
void WaitWord(std::uint32_t site, void (*frame)()) {
    while (Transition_Busy != 0) {
        frame();
        Task_YieldAt(site, 1, nullptr, 0, SH_CALL(Task_Sleep));
    }
}

void LoadingFrame() { SH_CALL(Field_LoadingFrame)(); }

void Mode8Frame() { SH_CALL(GameMode8_WaitFrame)(); }

// call File_LoadDone; test eax, eax; jne done; loop: [frame;] Task_Sleep(1);
// File_LoadDone; test; je loop.
void WaitLoadRest3g(void (*frame)()) {
    if (SH_CALL(File_LoadDone)() != 0) return;
    do {
        if (frame) frame();
        SH_CALL(Task_Sleep)(1);
    } while (SH_CALL(File_LoadDone)() == 0);
}

// Music_Track not 0xFF and not the byte 0x904CD0: the fade.
bool MusicChanges() {
    const unsigned char track = Music_Track;
    return track != 0xFF && Area_MusicTrack != track;
}

// 0x90412C |= 0x80 and the sound bank of its low seven bits + 0x2C2 loaded.
void LoadBank() {
    const unsigned char b = static_cast<unsigned char>(PartySet_Current | 0x80);
    PartySet_Current = b;
    SH_CALL(Snd_LoadBankFile)((b & 0x7Fu) + 0x2C2u);
}

// Modes 9 and 10's step 0 (0x4965D0, 0x4966F0, byte for byte but the file):
// Transition_Start(2) and its framed wait (Field_LoadingFrame); two sleeps; the
// file loaded and waited for (a sleep a try); the CLUT strip's rows 1 and 2
// copied; Game_Step up; Gfx_ClutStripDirty 1.
//
// The yield word (docs/state-by-name-sites.md Part Y1): its three yields are
// sites per caller - the wait (16, 17), the first sleep (20, 22), the second
// (21, 23) - because `file`, read after all three, is a constant of each caller
// (0xCB, 0x31A): a site per caller keeps no locals. The caller hands its file
// and its three sites; the step is cut after each yield into functions of the
// span and the two constants, each calling the next, called here and by the
// sites' resume entries.
struct MenuModeSites {
    std::uint32_t wait, sleep1, sleep2;
};
constexpr int kMode9File = 0xCB, kMode10File = 0x31A;
constexpr MenuModeSites kMode9Sites{bof3::task_yield::kSiteWaitWordMode9Enter, bof3::task_yield::kSiteMenuModeSleep1Mode9,
                                    bof3::task_yield::kSiteMenuModeSleep2Mode9};
constexpr MenuModeSites kMode10Sites{bof3::task_yield::kSiteWaitWordMode10Enter, bof3::task_yield::kSiteMenuModeSleep1Mode10,
                                     bof3::task_yield::kSiteMenuModeSleep2Mode10};
void MenuModeAfterSleeps(int file) {
    SH_CALL(LoadDatFile)(file);
    WaitLoadRest3g(nullptr);
    SH_CALL(Gfx_ClutStripCopyRow)(1);
    SH_CALL(Gfx_ClutStripCopyRow)(2);
    Game_Step = static_cast<unsigned short>(Game_Step + 1);
    Gfx_ClutStripDirty = 1;
}
void MenuModeAfterSleep1(int file, const MenuModeSites& sites) {
    Task_YieldAt(sites.sleep2, 1, nullptr, 0, SH_CALL(Task_Sleep));
    MenuModeAfterSleeps(file);
}
void MenuModeAfterWait(int file, const MenuModeSites& sites) {
    Task_YieldAt(sites.sleep1, 1, nullptr, 0, SH_CALL(Task_Sleep));
    MenuModeAfterSleep1(file, sites);
}
void MenuModeEnter(int file, const MenuModeSites& sites) {
    SH_CALL(Transition_Start)(2);
    WaitWord(sites.wait, &LoadingFrame);
    MenuModeAfterWait(file, sites);
}

}  // namespace

// mode_states's callee seam, moved here from mode_states.cpp by tools/retire_shells.py
// (docs/source-layout-round.md 5): the group's lowest function lives in this file.
namespace mode_states {
namespace {

template <typename T> T Fn(std::uint32_t address) { return CodeFn(T, address); }

}  // namespace

const Callees kOriginals = {
    {MsgBox_SysChoice80, MsgBox_SysChoice81, MsgBox_SysChoice82, MsgBox_SysChoice83, MsgBox_SysChoice84,
     MsgBox_SysChoice85, MsgBox_SysChoice86, MsgBox_SysChoice87, MsgBox_SysChoice88, MsgBox_SysChoice89,
     MsgBox_SysChoice8A, MsgBox_SysChoice8B, MsgBox_SysChoice8C, MsgBox_SysChoice8D, MsgBox_SysChoice8E,
     MsgBox_SysChoice8F},
    {0x4981F1, 0x4983F1},
    Look_Return, Field_LoadingFrame, Menu_Frame,
    Field_Frame, LoadDatFile, File_LoadDone, Task_Sleep, Gfx_ClutStripCopyRow, Sprite_FaceDirection,
    Snd_LoadBankFile, Fn<void (__cdecl*)()>(::bof3::Code(kAfterShop.v)), Text_EmitGlyph,
    AreaMap_Frame, Party_ExtraScreens, Party_UpdateScreens, Field_ObjectsScreen, Effect_RunObjects,
    MoveScript_TintFrame, Field_DrawFrame, Field_ModeDispatch, Fn<void (__cdecl*)()>(::bof3::Code(kMenuStates.v)),
    Field_RunTaskRecords, Fn<void (__cdecl*)()>(::bof3::Code(kShopStates.v)),
    Sprite_ShadeFadeBegin, Sprite_ShadeFadeStep,
    Flags_Test, Flags_Set, ScriptFlags_Set40, Music_LoadFile, Music_FadeOutStop, Sound_PlayEffect,
    Effect_FindFree, Scenario_CallA, AreaMap_SetupEntries, MoveCmd_TestFB, Field_ChangeArea,
    Menu_DrawHand,
};
Callees g = kOriginals;

}  // namespace mode_states

// original 0x495040 (PSX 0x8014EB68): unless Transition_Busy is set (a
// transition already running), the kind to the word 0x66C828 and task 2
// started at 0x495070.
//
// As the original has it: the kind is the argument's low byte, zero-extended
// to the word; the wait word is tested as 16 bits; a running transition makes
// the call a no-op (the kind is not stored).
extern "C" void __cdecl Transition_Start(unsigned char kind) {
    if (Transition_Busy != 0) return;
    ModeFlow_TransitionKind = SlotByte(kind);
    mode_flow::g.task_create(2, CodeTarget(::bof3::Code(kTransitionEntry.v)));
}

// original 0x495070: task 2's body (PSX 0x8014EC28). Builds a 21-entry table
// on its own stack and calls entry [0x66C828] - the kinds below, every one of
// which ends the task through Task_Exit.
//
// As the original has it: the word is read as 16 bits and not checked. Index
// 21 and above would call through the words above the table on its stack -
// its own return address first; ours aborts instead (CLAUDE.md rule 4). The
// callers pass constants 0..0x13 and GameMode_Field's area kinds (0xA, 0x14,
// 0 and the pending kind byte).
extern "C" void __cdecl Transition_Task(void) {
    const unsigned kind = ModeFlow_TransitionKind;
    if (kind >= 21) bof3::Fatal("Transition_Task: kind %u, past the 21-entry table", kind);
    mode_flow::g.transitions[kind]();
}

// The 21 entries of Transition_Task's table (originals 0x495130..0x4955A0).
// Unless the line says otherwise, each is one call: FadeSub (subtractive, to
// or from black) or FadeAdd (additive, to or from white) with a step - 0x800
// is 16 frames, 0x400 32, 0x200 64, 0x100 128, 0x2000 4 - semi 1 and slot 0.
// None of them is reached by the attract sequence except kinds 0 and 1.
extern "C" void __cdecl Transition_Kind00(void) { mode_flow::g.fade_sub(0x800, 1, 0); }     // 0x495130: to black

extern "C" void __cdecl Transition_Kind01(void) { mode_flow::g.fade_sub(-0x800, 1, 0); }    // 0x495150: from black

extern "C" void __cdecl Transition_Kind02(void) { mode_flow::g.fade_sub(0x2000, 1, 0); }    // 0x495170

extern "C" void __cdecl Transition_Kind03(void) { mode_flow::g.fade_sub(-0x2000, 1, 0); }   // 0x495190

extern "C" void __cdecl Transition_Kind04(void) { mode_flow::g.fade_sub(0x400, 1, 0); }     // 0x4951B0

extern "C" void __cdecl Transition_Kind05(void) { mode_flow::g.fade_sub(-0x400, 1, 0); }    // 0x4951D0

extern "C" void __cdecl Transition_Kind06(void) { mode_flow::g.fade_sub(0x800, 1, 2); }     // 0x4951F0: into OT slot 2

extern "C" void __cdecl Transition_Kind07(void) { mode_flow::g.fade_sub(-0x800, 1, 2); }    // 0x495210

extern "C" void __cdecl Transition_Kind08(void) { mode_flow::g.fade_add(0x800, 1, 0); }     // 0x495230: to white

extern "C" void __cdecl Transition_Kind09(void) { mode_flow::g.fade_add(-0x800, 1, 0); }    // 0x495250: from white

extern "C" void __cdecl Transition_Kind10(void) { SwingOut(0x400); }             // 0x495270

extern "C" void __cdecl Transition_Kind11(void) { SwingIn(); }                   // 0x4952D0

// 0x4953A0: the camera distance put at 0x5DC and the view asked to redraw
// (before the call), then a 16-frame fade in from black.
extern "C" void __cdecl Transition_Kind12(void) {
    Camera_Distance = 0x5DC;
    MapView_Redraw = 2;
    mode_flow::g.fade_sub(-0x800, 1, 0);
}

extern "C" void __cdecl Transition_Kind13(void) { mode_flow::g.fade_sub(0x200, 1, 0); }     // 0x4953D0

extern "C" void __cdecl Transition_Kind14(void) { mode_flow::g.fade_sub(-0x200, 1, 0); }    // 0x4953F0

extern "C" void __cdecl Transition_Kind15(void) { mode_flow::g.fade_add(0x200, 1, 0); }     // 0x495410

extern "C" void __cdecl Transition_Kind16(void) { mode_flow::g.fade_add(-0x200, 1, 0); }    // 0x495430

extern "C" void __cdecl Transition_Kind17(void) { SwingOut(0x200); }             // 0x495450

extern "C" void __cdecl Transition_Kind18(void) { SwingIn(); }                   // 0x4954B0, byte for byte kind 11's

extern "C" void __cdecl Transition_Kind19(void) { mode_flow::g.fade_sub(0x100, 1, 0); }     // 0x495580

// 0x4955A0: a 16-frame fade to black (subtractive) while the angle word spins
// by 0x20 a frame, kept inside 0..0xFFF; then the hold bytes zeroed.
//
// As the original has it: the angle is read as a dword, masked, and stored as
// a word - its upper word is left alone.
//
// The yield word (docs/state-by-name-sites.md Part Y1): the sleep is site 26,
// the fades' shape - the loop entered from its test, fresh with the level 0
// and from the site with the take's level (Kind20Locals); the rest of its
// arguments are constants of the kind.
namespace {
using bof3::task_yield::Kind20Locals;
void Kind20Loop(Kind20Locals l) {
    while (mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), 0x800, 1, 0, 2) == 0) {
        mode_flow::SetWord(mode_flow::At(::bof3::Img(Camera_Yaw_addr)), (Camera_Yaw + 0x20u) & 0xFFFu);
        Task_YieldAt(bof3::task_yield::kSiteKind20, 1, &l, sizeof l, mode_flow::g.sleep);
    }
    SetFadeHold(0);
    mode_flow::g.task_exit();
}
}  // namespace

extern "C" void __cdecl Transition_Kind20(void) { Kind20Loop({0}); }

void __cdecl bof3::task_yield::ResumeKind20() {
    Kind20Locals l;
    Task_YieldResume(kSiteKind20, &l, sizeof l);
    Kind20Loop(l);
}

// original 0x495620: a fade through a subtractive full-screen tile (the
// tpage's blend mode 2). The level starts at 0 for a positive step (fading to
// black) and at 0x7FFF for a negative one (fading in from black), and the
// tile is drawn a frame at a time until the level passes below zero. After a
// fade to black the six hold bytes are zeroed. Then the task ends.
//
// As the original has it: the step's sign is its low 16 bits' (the callers
// push dwords); the level lives in the argument slot of the step and only its
// low word is read or written by Transition_DrawTile; the task ends with a
// call to Task_Exit (which never returns in game).
//
// The yield word (docs/state-by-name-sites.md): the loop is entered from its
// test, fresh with the start's level and from site 4 with the take's level
// and arguments (FadeLocals); whether the fade goes out is the step's sign.
namespace {
using bof3::task_yield::FadeLocals;
void FadeSubLoop(FadeLocals l) {
    while (mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), l.step, l.semi, l.slot, 2) == 0)
        Task_YieldAt(bof3::task_yield::kSiteFadeSub, 1, &l, sizeof l, mode_flow::g.sleep);
    if (static_cast<short>(l.step) > 0) SetFadeHold(0);
    mode_flow::g.task_exit();
}
void FadeAddLoop(FadeLocals l) {
    while (mode_flow::g.draw_tile(reinterpret_cast<short*>(&l.level), l.step, l.semi, l.slot, 1) == 0)
        Task_YieldAt(bof3::task_yield::kSiteFadeAdd, 1, &l, sizeof l, mode_flow::g.sleep);
    if (static_cast<short>(l.step) > 0) SetFadeHold(0xFF);
    mode_flow::g.task_exit();
}
}  // namespace

extern "C" void __cdecl Transition_FadeSub(int step, unsigned semi, unsigned slot) {
    const bool out = static_cast<short>(step) > 0;
    FadeSubLoop({out ? 0 : 0x7FFF, step, semi, slot});
}

void __cdecl bof3::task_yield::ResumeFadeSub() {
    FadeLocals l;
    Task_YieldResume(kSiteFadeSub, &l, sizeof l);
    FadeSubLoop(l);
}

// original 0x4956A0: the same through an additive tile (blend mode 1), so
// through white. A fade in (step <= 0) zeroes the hold bytes before the
// first frame; a fade out sets them to 0xFF after the last. A tail jump to
// Task_Exit.
// The yield word: as FadeSub's, site 5.
extern "C" void __cdecl Transition_FadeAdd(int step, unsigned semi, unsigned slot) {
    const bool out = static_cast<short>(step) > 0;
    if (!out) SetFadeHold(0);
    FadeAddLoop({out ? 0 : 0x7FFF, step, semi, slot});
}

void __cdecl bof3::task_yield::ResumeFadeAdd() {
    FadeLocals l;
    Task_YieldResume(kSiteFadeAdd, &l, sizeof l);
    FadeAddLoop(l);
}

// original 0x495750: one frame of a fade - a draw mode under tpage
// (1, abr, 0x140, 0) committed to `slot`, then a 320 x 240 TILE at (0, 0) in
// the grey level >> 7, semi-transparent by `semi`, committed to `slot` too;
// then the step added to the level. Returns 1 once the level has gone
// negative (s16), else 0.
//
// As the original has it: the draw mode's texture window is 0 (a push left
// under the tpage call); the packet cursor is read after the tpage call for
// the draw mode and after the first commit for the tile; Gpu_SetTile runs
// before the colour and the corners are stored; the colour is the s16 level
// shifted right 7, its low byte, in all three channels; x, y 0.0 and w, h
// 320.0 and 240.0 (the PC tile's floats); the level is read before the
// primitive is built and added to after the second commit, as a 16-bit word.
extern "C" unsigned char __cdecl Transition_DrawTile(short* level, int step, unsigned semi, unsigned slot, unsigned abr) {
    const unsigned tpage = mode_flow::g.get_tpage(1, abr & 0xFF, 0x140, 0);
    mode_flow::g.draw_mode(Gfx_PacketNext, 0, 0, tpage & 0xFFFF, 0);
    mode_flow::g.commit(slot, 0xC);
    unsigned char* const tile = Gfx_PacketNext;
    mode_flow::g.set_tile(tile);
    const auto grey = static_cast<unsigned char>(static_cast<short>(*level) >> 7);
    tile[6] = grey;
    tile[5] = grey;
    tile[4] = grey;
    // DIV-0041: under a wide picture the fade covers it whole, (-53, 0) 426 x 240.
    const float wide = static_cast<float>(Widescreen_Live());
    mode_flow::SetLong(tile + 8, std::bit_cast<std::uint32_t>(0.0f - wide));   // x; 0.0f - wide, not -wide, which is -0.0f when wide is 0
    mode_flow::SetLong(tile + 0xC, 0);
    mode_flow::SetLong(tile + 0x14, std::bit_cast<std::uint32_t>(320.0f + 2 * wide));   // 0x43A00000, 320.0f
    mode_flow::SetLong(tile + 0x18, 0x43700000);   // 240.0f
    mode_flow::g.set_semi(tile, semi & 0xFF);
    mode_flow::g.commit(slot, 0x1C);
    *level = static_cast<short>(static_cast<std::uint16_t>(*level) + static_cast<std::uint16_t>(step));
    return static_cast<short>(*level) < 0 ? 1 : 0;
}

// original 0x495800 (PSX 0x80198068): task 0's body for a game - the demo (Title_StateStartDemo)
// and every started or loaded game (PSX GAME.EMI section 0 0x80198068). Mode
// and step 0, the task's private words and every window record cleared; then
// for ever: the handler of GameMode_Handlers[Game_Mode], the play clock, a
// frame's sleep.
//
// As the original has it: Game_Mode indexes the table unchecked, read afresh
// every frame (the handlers change it); the table is read from memory each
// time.
//
// The yield word (docs/state-by-name-sites.md): the sleep ends the loop's
// pass, so the loop's top is where site 1 stands, and its resume entry is the
// loop. Nothing is alive across the sleep: the mode is Game_Mode, in the span.
//
// The pass after the handler (the clock, the sleep) is a function of its own,
// FieldTaskPassEnd: the nested sites' resume entries (sites 9..15, below the
// waits) end the handler's step they stand in, then make the same pass end
// and enter the loop (docs/state-by-name-sites.md 8).
namespace {
void FieldTaskPassEnd() {
    mode_flow::g.clock_tick();
    Task_YieldAt(bof3::task_yield::kSiteFieldTask, 1, nullptr, 0, mode_flow::g.sleep);
}
// The handler call is marked as the outside of every frame list
// (task_yield.h FRAMES, unit Y2a): a yield below it that records its frames
// is resumed by ResumeFrames, which ends as this loop's pass does. The mark
// is a static of ours; the handler is called as before.
[[noreturn]] void FieldTaskLoop() {
    for (;;) {
        {
            const bof3::task_yield::FrameBody body;
            reinterpret_cast<mode_flow::Handler>(GameMode_Handlers[Game_Mode].Native())();
        }
        FieldTaskPassEnd();
    }
}

// The nested waits' sites (task_yield.h sites 9..14; docs/state-by-name-sites.md
// 8). Field_WaitTransition and Menu_WaitTransition are called through their
// callers' callee tables with one byte, so the caller names the site of the
// wait it is about to call here, and the wait takes the word at its entry
// (std::exchange: a wait that is not ours leaves it, and the WaitAt's end
// clears it). A wait entered with no site named - Capcom's code calling ours,
// a fuzz - sleeps at no site, as before. A static of ours: not in the span.
std::uint32_t g_waitSite = 0;
struct WaitAt {
    explicit WaitAt(std::uint32_t site) { g_waitSite = site; }
    ~WaitAt() { g_waitSite = 0; }
    WaitAt(const WaitAt&) = delete;
    WaitAt& operator=(const WaitAt&) = delete;
};
}  // namespace

extern "C" void __cdecl Field_Task(void) {
    Game_Mode = 0;
    Game_Step = 0;
    mode_flow::g.clear_private();
    mode_flow::g.window_reset();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeFieldTask() {
    Task_YieldResume(kSiteFieldTask, nullptr, 0);
    FieldTaskLoop();
}

// Site 27's resume entry (task_yield.h FRAMES; docs/yield-site-record.md 3):
// task 0's body entered at a yield some frames below the loop's handler call.
// Task_ResumeFrames runs the rest of each recorded frame, innermost first -
// the rest of the handler's pass - then the pass ends and the loop goes on, as
// the nested sites' entries do.
void __cdecl bof3::task_yield::ResumeFrames() {
    Task_ResumeFrames();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

namespace mode_flow {

std::uint32_t g_area_track_fallback = 0;  // DIV-0092; 1 through PatchBytes("AreaTrackFallback") in ModeRest_Inject

}  // namespace mode_flow

// original 0x495840: Game_Mode 0, the start of a game (PSX 0x801980EC). The
// party loaded from slot 0; the area change requested to the saved position
// (area, flags, x, z at 0x903A04..0x903A0F); with the play clock not at zero
// - a loaded game - the track that was playing is the one the area wants;
// then mode 1.
//
// As the original has it: Draw_PassFlags and Draw_OtSlot are set before the
// party load; the saved position is read after it; bit 0x4040 of
// Field_ScriptFlags2 is set; eight bytes around the field zeroed and the
// current area made 0xFFFF (none) before Field_ChangeArea, so that the area
// is always "changed"; the clock read as four bytes after the change.
extern "C" void __cdecl GameMode_Start(void) {
    // The mod behaviours' statics of ours (field_idle.h): none outlives the
    // game it was set in. Zero already unless a behaviour is on.
    field_idle::ClearAtStart();
    // DIV-0228: a battle of one that never came back to the field (a loss
    // restarts the boot task, so this game is a new one) leaves nothing saved.
    solo::SoloBattle_Drop();
    Draw_PassFlags = 0x1F;
    Draw_OtSlot = 6;
    mode_flow::g.party_load(0);
    const unsigned char flags = mode_flow::At(::bof3::Img(FieldModes_Pending_addr))[3];
    const std::int32_t z = mode_flow::Long(mode_flow::At(::bof3::Img(FieldModes_Pending_addr) + 8));
    const std::int32_t x = mode_flow::Long(mode_flow::At(::bof3::Img(FieldModes_Pending_addr) + 4));
    Field_ScriptFlags2 = static_cast<std::uint16_t>(Field_ScriptFlags2 | 0x4040);
    const std::uint16_t area = FieldModes_Pending;
    mode_flow::At(::bof3::Img(0x905B82))[0] = 0;   // Field_StepCount + 2
    Sprite_Kind2.state = 0;                                 // Sprite_Kind2 + 1..3
    Sprite_Kind2.step = 0;
    Sprite_Kind2.state3 = 0;
    EventBattle_Flags = 0;
    EventBattle_Id = 0;
    Area189_StepsSinceEvent = 0;   // the byte after Field_MemberCount
    Area189_EventsInRow = 0;
    Game_AreaNumber = 0xFFFF;
    mode_flow::g.change_area(area, x, z, flags);
    const unsigned char* const clock = mode_flow::At(::bof3::Img(mode_flow::at::kClock));
    if (clock[3] != 0 || clock[2] != 0 || clock[1] != 0 || clock[0] != 0) {
        // DIV-0092: a loaded game plays the track the save holds; a save with no
        // track (0xFF - the port's F12 save, written while the music was off)
        // keeps the one Field_ChangeArea just chose from the area's zone instead
        // of silence. Capcom's rule copies the 0xFF.
        const unsigned char saved = Music_Track;
        if (!(mode_flow::g_area_track_fallback && saved == 0xFF)) Area_MusicTrack = saved;
    }
    Music_Track = 0xFF;
    Game_Mode = 1;
}

// original 0x495900: Game_Mode 1, entering the pending area (PSX 0x801981E8).
// Area_Enter with Field_ChangeArea's cells; then, unless the area's input
// flags have bit 8 (mode 8 at once): the pending kind's transition - none for
// 0xFF, only Draw_PassFlags off for 0xFE, else Transition_Start(kind) and
// Field_WaitTransition(1), then with input bit 1 the area's entry list
// (0x5951D0) at the leader's position. Then the kind GameMode_Field will hand
// Transition_Start on the next area change - 0xA with input bit 1, 0x14 for
// area 0xBD, else 0 - the zone counter rolled except in area 0xBD, bit 0x40
// of Field_ScriptFlags2 off, Field_Request 0 and mode 2, the field.
//
// As the original has it: bit 3 of Field_ScriptFlags2 is cleared after the
// four cells are read and before the call; the flags go to Area_Enter as a
// byte (the original's eax holds Field_Task's mode index above it, 1); the
// input flags are read afresh after every call; the area number is read once
// for both 0xBD tests, after the last call before them.
//
// The yield word (docs/state-by-name-sites.md 8): the wait is site 9. Nothing
// of this frame is alive across it (the cells, the flags and the kind are read
// before and not after), so the rest of the step is two functions of the span
// alone, called here and by the site's resume entry: the rest of the kind's
// branch (EnterAfterWait), then the step's end (EnterEnd).
namespace {
void EnterAfterWait() {
    if (Field_InputFlags & 1) mode_flow::g.entry_point(mode_flow::Word(mode_flow::At(::bof3::Img(mode_flow::at::kKind2XHigh))), mode_flow::Word(mode_flow::At(::bof3::Img(mode_flow::at::kKind2ZHigh))));
}
void EnterEnd() {
    const bool bit0 = (Field_InputFlags & 1) != 0;
    const std::uint16_t area = Game_AreaNumber;
    if (bit0) ModeFlow_AreaTransition = 0xA;
    else if (area == 0xBD) ModeFlow_AreaTransition = 0x14;
    else ModeFlow_AreaTransition = 0;
    if (area != 0xBD) mode_flow::g.zone_roll(1);
    Field_ScriptFlags2 = static_cast<std::uint16_t>(Field_ScriptFlags2 & 0xFFBF);
    Field_Request = 0;
    Game_Mode = 2;
}
}  // namespace

extern "C" void __cdecl GameMode_Enter(void) {
    const unsigned char flags = AreaEntry_PendingFlags;
    const std::int32_t z = static_cast<std::int32_t>(AreaEntry_PendingZ);
    const std::int32_t x = mode_flow::at::kPendingX;
    Field_ScriptFlags2 = static_cast<std::uint16_t>(Field_ScriptFlags2 & 0xFFF7);
    mode_flow::g.area_enter(AreaEntry_PendingArea, x, z, flags);
    if (Field_InputFlags & 8) {
        Game_Mode = 8;
        return;
    }
    const unsigned char kind = Area_EnterTransition;
    if (kind == 0xFE) {
        Draw_PassFlags = 0;
    } else if (kind != 0xFF) {
        mode_flow::g.transition(kind);
        {
            const WaitAt at(bof3::task_yield::kSiteWaitEnter);
            mode_flow::g.wait_transition(1);
        }
        EnterAfterWait();
    }
    EnterEnd();
}

// original 0x4959F0 (PSX 0x80198378): Game_Mode 2, the field (PSX GAME.EMI section 0,
// FUN_80198378): the event script and the field's frame, then whatever
// Field_Request asks for becomes the next mode.
//
// As the original has it: Field_Request is read (as a byte) only after the
// two calls, which may set it; 0 and anything above 9 change nothing. On the
// area change (5) the music track byte is read again after each call that
// may have changed it, and Transition_Start gets the area's kind as a byte
// (the original passes ecx with whatever its upper bytes held; the callee
// reads the byte). The PSX's case 5 also started the next area's music; the
// port fades instead (docs/mode-tasks.md section 3).
//
// The yield word (docs/state-by-name-sites.md 8): the two waits are sites 10
// (the menu) and 11 (the area change). Nothing of this frame is alive across
// either: the request was read before, and the area change reads the track
// again after its wait. The rest of each case is a function, called here and
// by the site's resume entry: ToMenuEnd, and AreaChangeEnd with the track.
//
// The frame list (unit Y2b; task_yield.h, docs/yield-site-record.md 9): the
// event dispatch is frame 24, since a scene step below it may yield. The rest
// after it - the field's frame and the request switch - is FieldAfterDispatch,
// called here and by site 27's resume; nothing of this frame is alive across
// the call.
namespace {
void ToMenuEnd() {
    Game_Step = 0;
    Game_Mode = 3;
}
void AreaChangeEnd(unsigned char track) {
    if (track != 0xFF && Area_MusicTrack != track) mode_tasks::g.music_stop(0xA);
    Game_Mode = 1;
}
}  // namespace

extern "C" void __cdecl GameMode_Field(void) {
    {
        const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameFieldDispatch);
        mode_tasks::g.event_dispatch();
    }
    bof3::task_yield::FieldAfterDispatch(nullptr);
}

// Unit Y2c (docs/yield-site-record.md 10): the field's frame is frame 25, since
// an object's trigger under it may yield; the request switch is its rest,
// FieldAfterFrame.
void bof3::task_yield::FieldAfterDispatch(const unsigned char*) {
    {
        const FrameAt frame(kFrameFieldFrame);
        mode_tasks::g.field_frame();
    }
    FieldAfterFrame(nullptr);
}

void bof3::task_yield::FieldAfterFrame(const unsigned char*) {
    switch (Field_Request) {
    case 1:   // the menu
        mode_tasks::g.transition(2);
        {
            const WaitAt at(bof3::task_yield::kSiteWaitToMenu);
            mode_tasks::g.wait_transition(0);
        }
        ToMenuEnd();
        return;
    case 2:
        Game_Mode = 4;
        return;
    case 3: {   // battle
        const std::int32_t count = static_cast<std::int32_t>(Game_BattleCount);
        Game_Mode = 5;
        move_script::At(::bof3::Img(kBattleBytes))[0] = 0;
        move_script::At(::bof3::Img(kBattleBytes))[1] = 0;
        move_script::At(::bof3::Img(kBattleBytes))[2] = 0;
        rv::Bytes(Party_Members)[0xb] = 0;
        rv::Bytes(&Party_Members[1])[0xb] = 0;
        rv::Bytes(&Party_Members[2])[0xb] = 0;
        Game_Step = 0;
        Game_BattleCount = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 1u);
        return;
    }
    case 4:
        Game_Mode = 6;
        return;
    case 5: {   // the area change
        unsigned char track = Music_Track;
        move_script::At(::bof3::Img(Field_ScriptFlags2_addr))[0] |= 0x40;
        if (track != 0xFF && Area_MusicTrack != track) {
            mode_tasks::g.music_fade(0x10);
            track = Music_Track;
        }
        const unsigned char kind = ModeFlow_AreaTransition;
        if (kind != 0xFF) {
            mode_tasks::g.transition(kind);
            {
                const WaitAt at(bof3::task_yield::kSiteWaitArea);
                mode_tasks::g.wait_transition(0);
            }
            track = Music_Track;
        }
        AreaChangeEnd(track);
        return;
    }
    case 6:
        BattleE1_Mode = 6;
        move_script::At(::bof3::Img(BattleE1_Mode_addr))[1] = 0;
        move_script::At(::bof3::Img(BattleE1_Mode_addr))[2] = 0;
        Game_Step = 0;
        move_script::At(::bof3::Img(BattleE1_Mode_addr))[0xC] = 0xFF;
        Game_Mode = 7;
        return;
    case 7:
    case 8:
        Game_Mode = Field_Request == 7 ? 9 : 0xA;
        Game_Step = 0;
        BattleE1_Mode = 0;
        move_script::At(::bof3::Img(BattleE1_Mode_addr))[1] = 0;
        move_script::At(::bof3::Img(BattleE1_Mode_addr))[2] = 0;
        return;
    case 9:
        FieldEvent_Object905DA0 = 1;
        move_script::At(::bof3::Img(kMode11Bytes))[1] = 0;
        move_script::At(::bof3::Img(kMode11Bytes))[2] = 0;
        move_script::At(::bof3::Img(kMode11Bytes))[3] = 0;
        move_script::At(::bof3::Img(kMode11Bytes))[4] = 0;
        Game_Mode = 0xB;
        return;
    default:
        return;
    }
}

// original 0x495BB0 (GameMode_Handlers[3]; PSX 0x801985E4): jmp
// [GameMode3_Steps + Game_Step * 4], unchecked.
extern "C" void __cdecl GameMode3_Run(void) {
    StepDispatch("GameMode3_Run", AddressOf(GameMode3_Steps), GameMode3_Steps_count);
}

// original 0x495BC0 (GameMode3_Steps[0]; PSX 0x80198620, which loads 0x269):
// the menu's DAT 0x31E and its wait (a sleep a try); CLUT strip rows 1 and 2;
// Gfx_ClutStripDirty 1, the menu block's mode byte 0 and byte +4 3 - stored
// before Transition_Start(3) (pushed first); Menu_WaitTransition(1); with the
// word 0x7E0678 0x6E and the music not playing, Music_FadeOut(0x10); Game_Step
// up.
//
// The yield word (docs/state-by-name-sites.md 8): the menu's wait is site 13.
// Nothing of this frame is alive across it; the rest of the step is
// MenuOpenEnd, called here and by the site's resume entry.
namespace {
void MenuOpenEnd() {
    if (MusicWordAndSilent()) SH_CALL(Music_FadeOut)(0x10);
    StepUp();
}
}  // namespace

extern "C" void __cdecl GameMode3_Enter(void) {
    SH_CALL(LoadDatFile)(static_cast<int>(mode_rest::at::kMenuFile));
    WaitLoad();
    SH_CALL(Gfx_ClutStripCopyRow)(1);
    SH_CALL(Gfx_ClutStripCopyRow)(2);
    Gfx_ClutStripDirty = 1;
    BattleE1_Mode = 0;
    move_script::At(::bof3::Img(mode_rest::at::kMenuTimer))[0] = 3;
    SH_CALL(Transition_Start)(3);
    {
        const WaitAt at(bof3::task_yield::kSiteMenuWaitOpen);
        SH_CALL(Menu_WaitTransition)(1);
    }
    MenuOpenEnd();
}

// original 0x495C50 (GameMode3_Steps[2]; PSX 0x801986EC): the menu's last
// frame and its fade out, then the field back:
//   - Menu_Frame; Transition_Start(2); Menu_WaitTransition(0); a sleep;
//   - 0x929F11 set: PartySet_Load(the list 0x904062..64, 0) and its wait,
//     0x929F11 0;
//   - the party set 0x90412C |= 0x80, Snd_LoadBankFile(its low seven bits +
//     0x2C2), not waited for;
//   - Field_InputFlags bit 4: DAT 0x12A and its wait, CommuSim_RollOffers;
//   - Transition_Start(3); Field_WaitTransition(1); the word 0x7E0678 0x6E and
//     the music not playing: Music_FadeIn(0x10);
//   - 0x905B60 set (cleared): with 0x904152 0 and (Field_InputFlags bit 0 or
//     area 0xBD), out - the leader's x, z and the area saved to 0x904148 /
//     0x90414C / 0x904150, 0x904152 1, the facing (0x656A80[Rand & 3] + the
//     leader's) & 0xF to 0x904153, Field_ChangeArea(0x937F82, 0x903860,
//     0x90384C, 0x905B88); otherwise home - 0x904152 0, story flag 0x77
//     cleared, Field_ChangeArea(the saved area, x, z, 4);
//   - else 0x905B61 set: Field_ChangeArea(it, 0x430000, 0x160000, 4), cleared;
//   - else Field_Request 0;
//   - Window_ResetAll; Game_Mode 2, Game_Step 0.
// As the original has it: the arguments with stale upper bytes (the list, the
// areas, the flags) are read by their callees as bytes and words (masked in
// the fuzz, scenario_harness.cpp's rows); the leader's facing, the pending
// area's cells and the jitter are read after Rand, the saved trip after
// Flags_Clear.
// The yield word (docs/state-by-name-sites.md 8): three yields of this step
// are sites - the menu's wait (14), the sleep after it (15) and the field's
// wait (12). Nothing of this frame is alive across any of them (every word is
// read after the yield it follows), so the step is cut there into functions of
// the span alone, each calling the next, called here and by the sites' resume
// entries: MenuCloseAfterWait (the sleep, then the rest), MenuCloseAfterSleep
// (the party set, the loads and their waits, the field's wait, then the rest)
// and MenuCloseAfterFieldWait (the music, the camp or the area asked, the end).
// The loads' waits (WaitLoad) stay at no site.
namespace {
void MenuCloseAfterFieldWait() {
    if (MusicWordAndSilent()) SH_CALL(Music_FadeIn)(0x10);
    if (MenuLists_CampChosen != 0) {
        const unsigned char out = ReturnPoint_Away;
        MenuLists_CampChosen = 0;
        if (out == 0 && ((Field_InputFlags & 1) != 0 || Game_AreaNumber == mode_rest::at::kTripAnyArea)) {
            const U x = static_cast<U>(Party_Members[0].x), z = static_cast<U>(Party_Members[0].z);
            const unsigned area = Game_AreaNumber;
            ReturnPoint_Away = 1;
            ReturnPoint_X = x;
            ReturnPoint_Z = z;
            ReturnPoint_Area = area;
            const U r = static_cast<U>(SH_CALL(Rand)());
            ReturnPoint_Facing =
                static_cast<unsigned char>((move_script::At(::bof3::Img(mode_rest::at::kFacingJitter))[r & 3] + Party_Members[0].direction) & 0xF);
            const unsigned place = AreaEntry_PendingArea;
            const U px = static_cast<std::uint32_t>(mode_rest::at::kPendingX), pz = AreaEntry_PendingZ;
            SH_CALL(Field_ChangeArea)(place, I(px), I(pz), AreaEntry_PendingFlags);
        } else {
            ReturnPoint_Away = 0;
            SH_CALL(Flags_Clear)(move_script::At(::bof3::Img(Cond_Flags_addr) + 0xa0), mode_rest::at::kTripFlag);
            const unsigned area = ReturnPoint_Area;
            const U x = ReturnPoint_X, z = ReturnPoint_Z;
            SH_CALL(Field_ChangeArea)(area, I(x), I(z), 4);
        }
    } else if (ModeRest_AreaAsked != 0) {
        SH_CALL(Field_ChangeArea)(ModeRest_AreaAsked, I(mode_rest::at::kAreaAskedX), I(mode_rest::at::kAreaAskedZ), 4);
        ModeRest_AreaAsked = 0;
    } else {
        Field_Request = 0;
    }
    SH_CALL(Window_ResetAll)();
    Game_Mode = 2;
    Game_Step = 0;
}
void MenuCloseAfterSleep() {
    if (MenuLists_PartyChanged != 0) {
        const unsigned c = Cond_Flags[0xd4], b = Cond_Flags[0xd3], a = Cond_Flags[0xd2];
        SH_CALL(PartySet_Load)(a, b, c, 0);
        WaitLoad();
        MenuLists_PartyChanged = 0;
    }
    {
        const unsigned char set = static_cast<unsigned char>(PartySet_Current | 0x80);
        PartySet_Current = set;
        SH_CALL(Snd_LoadBankFile)((set & 0x7Fu) + mode_rest::at::kPartySetFiles);
    }
    if (Field_InputFlags & 0x10) {
        SH_CALL(LoadDatFile)(static_cast<int>(mode_rest::at::kCommuFile));
        WaitLoad();
        SH_CALL(CommuSim_RollOffers)();
    }
    SH_CALL(Transition_Start)(3);
    {
        const WaitAt at(bof3::task_yield::kSiteWaitMenuBack);
        SH_CALL(Field_WaitTransition)(1);
    }
    MenuCloseAfterFieldWait();
}
void MenuCloseAfterWait() {
    Task_YieldAt(bof3::task_yield::kSiteMenuLeaveSleep, 1, nullptr, 0, SH_CALL(Task_Sleep));
    MenuCloseAfterSleep();
}
}  // namespace

extern "C" void __cdecl GameMode3_Leave(void) {
    SH_CALL(Menu_Frame)();
    SH_CALL(Transition_Start)(2);
    {
        const WaitAt at(bof3::task_yield::kSiteMenuWaitClose);
        SH_CALL(Menu_WaitTransition)(0);
    }
    MenuCloseAfterWait();
}

// original 0x495E60 (GameMode_Handlers[4]; PSX 0x801989D4): with the message
// cells' 0x7DEE44 bit 1, 0x905B82 = 0x10, Field_Request 0, Game_Mode 2; a tail
// jump to Field_FrameScripted either way.
extern "C" void __cdecl GameMode4_Run(void) {
    if (move_script::At(::bof3::Img(mode_rest::at::kMessageBits))[0] & 2) {
        EventOps_BlockByte = 0x10;
        Field_Request = 0;
        Game_Mode = 2;
    }
    SH_CALL(Field_FrameScripted)();
}

// original 0x495E90 (GameMode_Handlers[5]; PSX 0x80198A24): jmp
// [GameMode5_Steps + Game_Step * 4], unchecked.
extern "C" void __cdecl GameMode5_Run(void) {
    StepDispatch("GameMode5_Run", AddressOf(GameMode5_Steps), GameMode5_Steps_count);
}

// original 0x495EA0 (GameMode5_Steps[0]; PSX 0x80198A60):
// Encounter_PartyTurnSense, the two frames, Game_Step up.
extern "C" void __cdecl GameMode5_TurnSense(void) {
    SH_CALL(Encounter_PartyTurnSense)();
    BattleFramesAt(bof3::task_yield::kFrameMode5TurnSense);
    bof3::task_yield::Mode5TurnSenseAfterFrames(nullptr);
}

void bof3::task_yield::Mode5TurnSenseAfterFrames(const unsigned char*) { StepUp(); }

// original 0x495EC0 (GameMode5_Steps[1]; PSX 0x80198AA4): Encounter_PartyTurn
// (al), the two frames; once it answers non-zero: Port_DroppedCall(1); then by
// the flags 0x904AE5 and the dword 0x904AAC (both read once, after it):
//   - bit 0 clear: MapView_FollowStep 0x40; the upper words of Field_Kind2Z
//     and _Kind2X stepped by the s8 pair 0x656AA4[formation byte * 2] (+1 to
//     z, +0 to x); MapView_FollowRise = (the dword 0x939860 - MapView_Elevation)
//     sar 4;
//   - bit 4 clear: PartySet_Select(the party set's low seven bits, formation
//     bit 1 ? 2 : 1) and the formation read again;
// Game_Step up, Draw_OtSlot 4, Draw_SortOnX = formation bit 0, MapView_Redraw 2.
// As the original has it: the formation byte indexes the pairs unbounded
// (docs/mode-rest.md section 6); the elevation is read before the stores.
namespace {
void Mode5TurnRest(unsigned char turned);
}  // namespace

extern "C" void __cdecl GameMode5_Turn(void) {
    const unsigned char turned = SH_CALL(Encounter_PartyTurn)();
    BattleFramesAt(bof3::task_yield::kFrameMode5Turn, &turned);
    Mode5TurnRest(turned);
}

// GameMode5_Turn's rest (frame 17): `turned` is Encounter_PartyTurn's al,
// any byte, so it is not checked.
void bof3::task_yield::Mode5TurnAfterFrames(const unsigned char* locals) { Mode5TurnRest(locals[0]); }

namespace {
void Mode5TurnRest(unsigned char turned) {
    if (turned == 0) return;
    SH_CALL(Port_DroppedCall)(1);
    const unsigned char flags = EventBattle_Flags;
    U formation = UL(::bof3::Img(mode_rest::at::kFormation));
    if (!(flags & 1)) {
        const U i = (formation & 0xFF) * 2;
        const U elevation = static_cast<U>(MapView_Elevation);
        MapView_FollowStep = 0x40;
        const unsigned dx = static_cast<std::uint16_t>(static_cast<signed char>(move_script::At(::bof3::Img(mode_rest::at::kApproach))[i]));
        const unsigned dz = static_cast<std::uint16_t>(static_cast<signed char>(move_script::At(::bof3::Img(mode_rest::at::kApproach))[i + 1]));
        move_script::SetWord(move_script::At(::bof3::Img(mode_rest::at::kKind2ZHigh)), move_script::Word(move_script::At(::bof3::Img(mode_rest::at::kKind2ZHigh))) + dz);
        const U base = ModeRest_ElevationBase;
        move_script::SetWord(move_script::At(::bof3::Img(mode_rest::at::kKind2XHigh)), move_script::Word(move_script::At(::bof3::Img(mode_rest::at::kKind2XHigh))) + dx);
        MapView_FollowRise = static_cast<unsigned short>(static_cast<U>(I(base - elevation) >> 4));
    }
    // DIV-0228 SoloCharacter: the champion fights alone - the second list, the
    // count, the formation and the party set saved, and the set changed to a
    // row holding the champion when it lacks one, before the select below
    // loads the battle's graphics (the party itself is written at step 3).
    // Nothing with the behaviour off.
    solo::SoloBattle_Arm(flags);
    if (!(flags & 0x10)) {
        const unsigned set = PartySet_Current & 0x7Fu;
        SH_CALL(PartySet_Select)(set, (formation & 2) ? 2u : 1u);
        formation = UL(::bof3::Img(mode_rest::at::kFormation));
    }
    StepUp();
    Draw_OtSlot = 4;
    Draw_SortOnX = static_cast<unsigned char>(formation & 1);
    MapView_Redraw = 2;
}
}  // namespace

// original 0x495F90 (GameMode5_Steps[2]; PSX 0x80198C1C):
// Encounter_PartyToPlaces (al), the two frames; Game_Step up when File_LoadDone
// (asked first), that answer and Field_Kind2Hold 0.
namespace {
void Mode5ToPlacesRest(unsigned char placed) {
    if (SH_CALL(File_LoadDone)() != 0 && placed != 0 && Field_Kind2Hold == 0) StepUp();
}
}  // namespace

extern "C" void __cdecl GameMode5_ToPlaces(void) {
    const unsigned char placed = SH_CALL(Encounter_PartyToPlaces)();
    BattleFramesAt(bof3::task_yield::kFrameMode5ToPlaces, &placed);
    Mode5ToPlacesRest(placed);
}

// `placed` is Encounter_PartyToPlaces' al, any byte: not checked.
void bof3::task_yield::Mode5ToPlacesAfterFrames(const unsigned char* locals) { Mode5ToPlacesRest(locals[0]); }

// DIVERGENCE DIV-0149: 1 through PatchBytes("EventBattleKeepsMusic") in
// ModeRest_Inject, after the self-test.
namespace mode_rest { std::uint8_t g_event_keeps_music = 0; }

// original 0x495FD0 (GameMode5_Steps[3]; PSX 0x80198C94): Field_PartyLoad(1),
// Encounter_PartyAtPlaces, the two frames; Music_FadeOutStop(0xA) unless
// 0x904AE5 bit 6 or Music_Track 0xFF; the battle's file and track - an event
// battle's from its record (EventBattle_Records +3 indexing the word pairs
// 0x64DECC, the record read again after the load), else DAT 0xD2 and track
// 0x97 below chapter 8 (Scenario_Chapter, s8), DAT 0xD3 and 0x99 from it;
// Music_Play(track, 0xA); Window_ResetAll; Game_Step up; 0x904AE9 0, the word
// 0x904AA8 0, the bytes 0x904AA0..A4 0.
extern "C" void __cdecl GameMode5_Load(void) {
    // DIV-0228 SoloCharacter: the champion alone in the second list, the count
    // 1 and the formation 0, for the members built below (armed at step 1).
    solo::SoloBattle_WriteParty();
    SH_CALL(Field_PartyLoad)(1);
    SH_CALL(Encounter_PartyAtPlaces)();
    BattleFramesAt(bof3::task_yield::kFrameMode5Load);
    bof3::task_yield::Mode5LoadAfterFrames(nullptr);
}

// GameMode5_Load's rest after BattleFrames (frame 19): nothing of the step is
// alive across the call.
void bof3::task_yield::Mode5LoadAfterFrames(const unsigned char*) {
    // DIV-0092: the field's song and where it is heard, before the battle's
    // music takes over - our DLL's state, nothing written to the game's;
    // nothing remembered with the switch off (Capcom's rule, and the fuzz).
    music_resume::Remember();
    // DIVERGENCE DIV-0149: an event battle whose file has no music of its own
    // (its track word 0xFF) leaves the scene's song playing, as the
    // PlayStation does. Capcom's PC faded it out here and then asked for song
    // 0xFF, which has no file, so D24's path started the old song again from
    // its top.
    bool keep = false;
    if (mode_rest::g_event_keeps_music && EventBattle_Id != 0) {
        const unsigned asset = move_script::At(::bof3::Img(mode_rest::at::kEventAsset))[EventBattle_Id * 4u];
        keep = move_script::Word(move_script::At(::bof3::Img(mode_rest::at::kEventTrack) + asset * 4u)) == 0xFF;
    }
    if (!keep && !(EventBattle_Flags & 0x40) && Music_Track != 0xFF) SH_CALL(Music_FadeOutStop)(0xA);
    unsigned track;
    const unsigned char event = EventBattle_Id;
    if (event != 0) {
        const unsigned asset = move_script::At(::bof3::Img(mode_rest::at::kEventAsset))[event * 4u];
        SH_CALL(LoadDatFile)(static_cast<int>(move_script::Word(move_script::At(::bof3::Img(mode_rest::at::kEventFile) + asset * 4u))));
        const unsigned again = move_script::At(::bof3::Img(mode_rest::at::kEventAsset))[EventBattle_Id * 4u];
        track = move_script::Word(move_script::At(::bof3::Img(mode_rest::at::kEventTrack) + again * 4u));
    } else if (Scenario_Chapter < static_cast<int>(mode_rest::at::kChapterSplit)) {
        SH_CALL(LoadDatFile)(static_cast<int>(mode_rest::at::kBattleFileA));
        track = mode_rest::at::kBattleTrackA;
    } else {
        SH_CALL(LoadDatFile)(static_cast<int>(mode_rest::at::kBattleFileB));
        track = mode_rest::at::kBattleTrackB;
    }
    if (keep)
        bof3::Log("DIV-0149    event battle %u has no music of its own: track %u plays on", event,
                  static_cast<unsigned>(Music_Track));
    else
        SH_CALL(Music_Play)(track, 0xA);
    SH_CALL(Window_ResetAll)();
    StepUp();
    BattleMisc_BannerKinds = 0;
    move_script::SetWord(move_script::At(::bof3::Img(mode_rest::at::kBattleWord)), 0);
    for (unsigned k = 0; k < 5; ++k) move_script::At(::bof3::Img(mode_rest::at::kBattleBytes))[k] = 0;
}

// original 0x4960D0 (GameMode5_Steps[4]; PSX 0x80198E54):
// Encounter_PartyScriptOnce (al), the two frames; when File_LoadDone (asked
// first) and that answer: MapView_FollowStep 0, 0x904AE9 0, 0x904AA0..A4 0,
// Party_Count(1), Game_Step up, its al to 0x904AB0.
namespace {
void Mode5ScriptRest(unsigned char done);
}  // namespace

extern "C" void __cdecl GameMode5_Script(void) {
    const unsigned char done = SH_CALL(Encounter_PartyScriptOnce)();
    BattleFramesAt(bof3::task_yield::kFrameMode5Script, &done);
    Mode5ScriptRest(done);
}

// `done` is Encounter_PartyScriptOnce's al, any byte: not checked.
void bof3::task_yield::Mode5ScriptAfterFrames(const unsigned char* locals) { Mode5ScriptRest(locals[0]); }

namespace {
void Mode5ScriptRest(unsigned char done) {
    if (SH_CALL(File_LoadDone)() == 0 || done == 0) return;
    MapView_FollowStep = 0;
    BattleMisc_BannerKinds = 0;
    for (unsigned k = 0; k < 5; ++k) move_script::At(::bof3::Img(mode_rest::at::kBattleBytes))[k] = 0;
    const int count = SH_CALL(Party_Count)(1);
    StepUp();
    move_script::At(::bof3::Img(mode_rest::at::kMemberCount))[0] = static_cast<unsigned char>(count);
}
}  // namespace

// original 0x496130 (GameMode5_Steps[6]; PSX 0x80198EFC): Party_PlaceAtSlots,
// Party_ScriptTicks, the two frames, Game_Step up.
extern "C" void __cdecl GameMode5_Place(void) {
    // DIV-0228 SoloCharacter: a battle of one puts the party back first, after
    // every way out's own restore (Boss25_Exit's at exit step 4.1). When the
    // walker leading the first list has no record among the restored count
    // (the champion took Party_Members's first), Party_PlaceAtSlots looks for the
    // champion's id instead for that one call: the champion stood at the first
    // battle spot, where a three-member battle's leader stands. Nothing with
    // the behaviour off (no battle was armed).
    if (solo::SoloBattle_Restore()) {
        const unsigned char leader = Cond_Flags[0xd2];
        Cond_Flags[0xd2] = solo::SoloBattle_PlaceLeaderId();
        SH_CALL(Party_PlaceAtSlots)();
        Cond_Flags[0xd2] = leader;
    } else {
        SH_CALL(Party_PlaceAtSlots)();
    }
    // DIV-0228: the walkers' records, placed above, are not ticked or drawn
    // until step 7 rebuilds them - the count held at 1 till then.
    solo::SoloBattle_AfterPlaceAtSlots();
    SH_CALL(Party_ScriptTicks)();
    BattleFramesAt(bof3::task_yield::kFrameMode5Place);
    bof3::task_yield::Mode5PlaceAfterFrames(nullptr);
}

void bof3::task_yield::Mode5PlaceAfterFrames(const unsigned char*) { StepUp(); }

// original 0x496150 (GameMode5_Steps[7]; PSX 0x80198F48): with Field_Kind2Hold
// 0 and File_LoadDone (in that order): Draw_OtSlot 6; Field_PartyLoad(0);
// Party_PlacesByList; Field_StepCount 0; unless 0x904AE5 bit 1,
// MapView_SetElevation(AreaMap_Elevation(Field_Kind2X, Field_Kind2Z)); the
// field's track again (Music_Play(Music_Track, 0xA)) unless 0x904AE5 bit 6,
// 0x904AE8 bit 3 or the track 0xFF; 0x904AE5 and the event battle 0;
// Field_EncounterThresholdRoll(0); Field_AfterBattleTally. Then, either way,
// Party_ScriptTicks and the two frames; and after the first branch Game_Mode 2,
// Game_Step 0, Field_Request 0.
// As the original has it: 0x904AE5 is read twice, before and after the
// elevation's calls.
extern "C" void __cdecl GameMode5_Leave(void) {
    bool back = false;
    if (Field_Kind2Hold == 0 && SH_CALL(File_LoadDone)() != 0) {
        Draw_OtSlot = 6;
        // DIV-0228 SoloCharacter: the member count held at 1 since step 6 and
        // a party set the battle of one changed go back here, the set's field
        // file loaded right before the walkers' sprites are rebuilt from it.
        // Nothing with the behaviour off.
        solo::SoloBattle_RestoreAtStep7();
        SH_CALL(Field_PartyLoad)(0);
        SH_CALL(Party_PlacesByList)();
        const unsigned char flags = EventBattle_Flags;
        Field_StepCount = 0;
        if (!(flags & 2)) {
            const std::int32_t z = Field_Kind2Z, x = Field_Kind2X;
            const std::int32_t height = SH_CALL(AreaMap_Elevation)(x, z);
            SH_CALL(MapView_SetElevation)(static_cast<int>(height));
        }
        if (!(EventBattle_Flags & 0x40) && !(Battle_EndFlags & 8)) {
            unsigned char track = Music_Track;
            // DIV-0092: by now the fanfare's stopping fade (BattleEnd_ExitHook)
            // has left the track 0xFF, so Capcom's Music_Play(Music_Track) never
            // ran and the field came back silent; the PSX restarts the area's
            // song from its table. Ours plays the area's own track.
            // When that is the song the battle took over, it resumes where it
            // was heard (GameMode5_Load's Remember), as the PlayStation's does,
            // over music_resume's own fade.
            bool resume = false;
            if (track == 0xFF && mode_flow::g_area_track_fallback) {
                track = Area_MusicTrack;
                // DIV-0092, second amendment (2026-10-11): after an event battle
                // (Field_StartEventBattle's byte, cleared below) the PlayStation
                // restarts the area's own song from its table - the owner heard
                // track 27 after the Nue fight on mednafen, where the current-track
                // byte held the script's 29. So: the zone's table track for the
                // leader's cell (what Area_PickMusic derives on an area change),
                // from its top, with Capcom's fade. Only a random encounter resumes.
                const unsigned char event = EventBattle_Id;
                if (event != 0) {
                    const unsigned char current = track;
                    track = Area_ZoneTrack(Area_ZoneAt(rv::Bytes(Party_Members)[0x36], rv::Bytes(Party_Members)[0x3a]));
                    Area_MusicTrack = track;
                    bof3::Log("DIV-0092    event battle %u over: the zone's track %u from its top (the current byte held %u), no resume",
                              event, track, current);
                } else {
                    resume = track != 0xFF && music_resume::Arm(track);
                }
            }
            if (track != 0xFF) SH_CALL(Music_Play)(track, resume ? music_resume::kResumeFadeFrames : 0xA);
        }
        music_resume::Forget();  // a remembered position is used here or not at all
        // IDEAS I76: the fight's id and the won bit, both still as the battle
        // left them (docs/achievements-recomp.md 3).
        bof3::Achievements_BattleOver(EventBattle_Id, Battle_EndFlags);
        AngelTowerSkip_BattleOver();   // DIV-0278
        EventBattle_Flags = 0;
        EventBattle_Id = 0;
        SH_CALL(Field_EncounterThresholdRoll)(0);
        SH_CALL(Field_AfterBattleTally)();
        back = true;
    }
    SH_CALL(Party_ScriptTicks)();
    const unsigned char flag = back ? 1 : 0;
    BattleFramesAt(bof3::task_yield::kFrameMode5Leave, &flag);
    bof3::task_yield::Mode5LeaveAfterFrames(&flag);
}

// GameMode5_Leave's rest (frame 22): `back`, the step's own flag, 0 or 1.
void bof3::task_yield::Mode5LeaveAfterFrames(const unsigned char* locals) {
    if (FlagLocal(locals, kFrameMode5Leave)) {
        Game_Mode = 2;
        Game_Step = 0;
        Field_Request = 0;
    }
}

// original 0x496230 (GameMode_Handlers[6]; PSX 0x80199170): Look_PadControl at
// Game_Step 0, GameMode_LookEnd at any other; a tail jump to
// Field_LoadingFrame.
extern "C" void __cdecl GameMode6_Run(void) {
    if (Game_Step == 0) SH_CALL(Look_PadControl)();
    else SH_CALL(GameMode_LookEnd)();
    SH_CALL(Field_LoadingFrame)();
}

// original 0x496250 (no PSX twin paired): mode 6's step 1 - Look_Return, and
// with the camera back at pitch 0xFD56 and yaw 0x200, mode 2 (the field)
// with Field_Request and Game_Step 0.
extern "C" void __cdecl GameMode_LookEnd(void) {
    mode_states::g.look_return();
    if (static_cast<std::uint16_t>(Camera_Angles[0]) == 0xFD56 && mode_states::Word(mode_states::At(::bof3::Img(Camera_Yaw_addr))) == 0x200) {
        Game_Mode = 2;
        Field_Request = 0;
        Game_Step = 0;
    }
}

// original 0x496290 (no PSX twin paired): Game_Mode 7 (GameMode_Handlers
// entry 7) - a tail jump through GameMode_ShopSteps 0x656AAC on Game_Step:
// 0 Shop_Open, 1 Shop_Frame, 2 Shop_Close. Unchecked: step 3 would run mode
// 8's first step, GameMode8_Enter 0x496440, the word after the table.
extern "C" void __cdecl GameMode_Shop(void) { Entry(::bof3::Img(GameMode_ShopSteps_addr), Game_Step)(); }

// original 0x4962A0 (no PSX twin paired; PSX 0x80199270): the shop's step 0. The object the
// shop was opened on is the s8 0x929F0C (Field_ObjectIdle sets it with
// Game_Mode 7). When it is an object and its dword +0x18 is 9, there is no
// shop: back to mode 2 at once - the object turned to face +0x85 unless its
// +7 bit 3 (and then its +0x80 bit 3 set), its +0x80 bit 5 cleared,
// Field_ScriptFlags bit 8 cleared, a field frame. Otherwise the shop's file
// DAT 0x31B is loaded with a loading frame and a sleep each frame of the
// wait, CLUT strip rows 1 and 2 kept, a field frame, and step 1.
//
// As the original has it: Sprite_Current is set to the object before the
// +0x18 test either way; the facing is read through Sprite_Current, the rest
// through the object; Game_Step goes up after the field frame, read afresh.
extern "C" void __cdecl Shop_Open(void) {
    const signed char index = static_cast<signed char>(ModeStates_ShopObject);
    if (index >= 0) {
        unsigned char* const o = rv::Bytes(Sprite_Objects) + static_cast<std::uint32_t>(static_cast<int>(index)) * 0xA4u;
        Sprite_Current = o;
        if (mode_states::Long(o + 0x18) == 9) {
            Game_Mode = 2;
            Game_Step = 0;
            Field_Request = 0;
            if ((o[7] & 8) == 0) {
                o[8] = o[0x85];
                mode_states::g.face_direction(Sprite_Current[8]);
                o[0x80] = static_cast<unsigned char>(o[0x80] | 8);
            }
            o[0x80] = static_cast<unsigned char>(o[0x80] & ~0x20u);
            Field_ScriptFlags = static_cast<unsigned short>(Field_ScriptFlags & 0xFEFF);
            mode_states::g.field_frame();
            return;
        }
    }
    mode_states::g.load_dat(0x31B);
    WaitLoadFramed();
    mode_states::g.clut_copy_row(1);
    mode_states::g.clut_copy_row(2);
    Gfx_ClutStripDirty = 1;
    {
        const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameShopOpen);
        mode_states::g.field_frame();
    }
    bof3::task_yield::ShopOpenAfterFrame(nullptr);
}

// Shop_Open's rest after its second field frame (frame 30, unit Y2c;
// docs/yield-site-record.md 10). The first field frame is the branch's last
// call and has no rest.
void bof3::task_yield::ShopOpenAfterFrame(const unsigned char*) { Game_Step = static_cast<unsigned short>(Game_Step + 1); }

// original 0x496390 (no PSX twin paired; PSX 0x801993D8): the shop's step 2. The party
// combination byte 0x90412C gets bit 7, and the sound bank 0x2C2 + its low
// seven bits is loaded (the area's own, which the shop's file replaced) with
// the framed wait; with Field_InputFlags bit 4, DAT 0x12A too, with its wait,
// and CommuSim_RollOffers 0x4560D0 (R4A's); then mode 2 with Game_Step and Field_Request 0
// and a tail jump to Field_Frame.
extern "C" __attribute__((disable_tail_calls)) void __cdecl Shop_Close(void) {
    const unsigned char combo = static_cast<unsigned char>(PartySet_Current | 0x80);
    PartySet_Current = combo;
    mode_states::g.bank_file((combo & 0x7Fu) + 0x2C2);
    WaitLoadFramed();
    if ((Field_InputFlags & 0x10) != 0) {
        mode_states::g.load_dat(0x12A);
        WaitLoadFramed();
        mode_states::g.after_shop();
    }
    Game_Mode = 2;
    Game_Step = 0;
    Field_Request = 0;
    mode_states::g.field_frame();
}

// original 0x496430 (GameMode_Handlers[8]): jmp [GameMode8_Steps + Game_Step *
// 4], unchecked.
extern "C" void __cdecl GameMode8_Run(void) {
    StepDispatchRest3g("GameMode8_Run", AddressOf(GameMode8_Steps), GameMode8_Steps_count);
}

// original 0x496440 (GameMode8_Steps[0]; PSX 0x801994E8): the dword 0x904144 up; Fish_Spawn;
// Transition_Start(1); AreaMap_Frame; Field_DrawFrame; a draw-area move of the
// rectangle (0, buffer * 0xF0 + 0x50, 0x40, 0x78) to (0x340, 0x100) committed
// at slot 5 (0x18); GameMode8_Frame; Field_ScriptFlags2 bit 6 clear, Game_Step
// up, Field_StepCount 0, Field_Request 0.
//
// The frame list (unit Y2d; task_yield.h, docs/yield-site-record.md 12): the
// call to GameMode8_Frame is frame 32, so that a yield under it is not taken
// for one under step 1's; the rest is Mode8EnterAfterFrame.
extern "C" void __cdecl GameMode8_Enter(void) {
    Tally_FishingSessions = Tally_FishingSessions + 1u;
    SH_CALL(Fish_Spawn)();
    SH_CALL(Transition_Start)(1);
    SH_CALL(AreaMap_Frame)();
    SH_CALL(Field_DrawFrame)();
    alignas(4) unsigned char rect[8];
    move_script::SetWord(rect, 0);
    move_script::SetWord(rect + 2, static_cast<U>(Gfx_BufferIndex) * 0xF0u + 0x50u);
    move_script::SetWord(rect + 4, 0x40);
    move_script::SetWord(rect + 6, 0x78);
    SH_CALL(Gpu_SetDrawMove)(Gfx_PacketNext, rect, 0x340, 0x100);
    SH_CALL(Gfx_CommitPrim)(5, 0x18);
    {
        const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameMode8EnterFrame);
        SH_CALL(GameMode8_Frame)();
    }
    bof3::task_yield::Mode8EnterAfterFrame(nullptr);
}

void bof3::task_yield::Mode8EnterAfterFrame(const unsigned char*) {
    Field_ScriptFlags2 = Field_ScriptFlags2 & 0xFFBFu;
    Game_Step = static_cast<unsigned short>(Game_Step + 1);
    Field_StepCount = 0;
    Field_Request = 0;
}

// original 0x4964E0 (GameMode8_Steps[2]; PSX 0x801995C8): Field_ScriptFlags2 bit 6 set; the
// sound bank (0x90412C) and its framed wait (GameMode8_WaitFrame, a sleep);
// Music_FadeOut(0x10) if the track changes; Transition_Start(0) and its framed
// wait on the wait word; Field_ChangeArea(the word 0x802290, the dwords
// 0x7E091C, 0x7E0920, 4); Music_FadeOutStop(0xA) if the track changes; Game_Mode
// 1, Game_Step 0.
//
// The yield word (docs/state-by-name-sites.md Part Y1): the word's wait is site
// 18. Nothing of this frame is alive across it (the bank byte and the music
// test are before, the return cells read after), so the rest of the step is
// Mode8LeaveAfterWait, called here and by the site's resume entry. The bank's
// wait (WaitLoadRest3g) stays at no site.
namespace {
void Mode8LeaveAfterWait() {
    {
        const U z = ULRest3g(::bof3::Img(rest_3g::at::kReturnZ.v));
        const U x = ULRest3g(::bof3::Img(rest_3g::at::kReturnX.v));
        const unsigned area = Area_Previous;
        SH_CALL(Field_ChangeArea)(area, I(x), I(z), 4);
    }
    if (MusicChanges()) SH_CALL(Music_FadeOutStop)(0xA);
    Game_Mode = 1;
    Game_Step = 0;
}
}  // namespace

extern "C" void __cdecl GameMode8_Leave(void) {
    {
        const unsigned char was = PartySet_Current;
        move_script::At(::bof3::Img(Field_ScriptFlags2_addr))[0] = static_cast<unsigned char>(move_script::At(::bof3::Img(Field_ScriptFlags2_addr))[0] | 0x40);
        const unsigned char b = static_cast<unsigned char>(was | 0x80);
        PartySet_Current = b;
        SH_CALL(Snd_LoadBankFile)((b & 0x7Fu) + 0x2C2u);
    }
    WaitLoadRest3g(&Mode8Frame);
    if (MusicChanges()) SH_CALL(Music_FadeOut)(0x10);
    SH_CALL(Transition_Start)(0);
    WaitWord(bof3::task_yield::kSiteWaitWordMode8Leave, &Mode8Frame);
    Mode8LeaveAfterWait();
}

// original 0x4965C0 (GameMode_Handlers[9]): jmp [GameMode9_Steps + Game_Step *
// 4], unchecked.
extern "C" void __cdecl GameMode9_Run(void) {
    StepDispatchRest3g("GameMode9_Run", AddressOf(GameMode9_Steps), GameMode9_Steps_count);
}

// original 0x4965D0 (GameMode9_Steps[0]; PSX 0x80199780): the file 0xCB.
extern "C" void __cdecl GameMode9_Enter(void) { MenuModeEnter(kMode9File, kMode9Sites); }

// original 0x496660 (GameMode9_Steps[2] and GameMode10_Steps[2]; PSX 0x8019983C): two sleeps;
// the sound bank (0x90412C) loaded, not waited for; Transition_Start(3) and its
// framed wait (Field_LoadingFrame); Game_Mode 2, Game_Step 0, Field_Request 0;
// a tail jump to Field_Frame.
//
// The yield word (docs/state-by-name-sites.md Part Y1): its three yields are
// sites - the two sleeps (24, 25) and the word's wait (19). One function under
// modes 9 and 10, whose dispatch has no rest after it, so one site each.
// Nothing of this frame is alive across any of them; the step is cut after
// each into functions of the span alone, each calling the next, called here
// and by the sites' resume entries.
namespace {
void Mode9LeaveAfterWait() {
    Game_Mode = 2;
    Game_Step = 0;
    Field_Request = 0;
    SH_CALL(Field_Frame)();
}
void Mode9LeaveAfterSleeps() {
    LoadBank();
    SH_CALL(Transition_Start)(3);
    WaitWord(bof3::task_yield::kSiteWaitWordMode9Leave, &LoadingFrame);
    Mode9LeaveAfterWait();
}
void Mode9LeaveAfterSleep1() {
    Task_YieldAt(bof3::task_yield::kSiteMode9LeaveSleep2, 1, nullptr, 0, SH_CALL(Task_Sleep));
    Mode9LeaveAfterSleeps();
}
}  // namespace

extern "C" void __cdecl GameMode9_Leave(void) {
    Task_YieldAt(bof3::task_yield::kSiteMode9LeaveSleep1, 1, nullptr, 0, SH_CALL(Task_Sleep));
    Mode9LeaveAfterSleep1();
}

// original 0x4966E0 (GameMode_Handlers[10]): jmp [GameMode10_Steps + Game_Step
// * 4], unchecked.
extern "C" void __cdecl GameMode10_Run(void) {
    StepDispatchRest3g("GameMode10_Run", AddressOf(GameMode10_Steps), GameMode10_Steps_count);
}

// original 0x4966F0 (GameMode10_Steps[0]; PSX 0x80199940): the file 0x31A.
extern "C" void __cdecl GameMode10_Enter(void) { MenuModeEnter(kMode10File, kMode10Sites); }

// original 0x496780 (GameMode_Handlers[11]): jmp [GameMode11_Steps + Game_Step
// * 4], unchecked.
extern "C" void __cdecl GameMode11_Run(void) {
    StepDispatchRest3g("GameMode11_Run", AddressOf(GameMode11_Steps), GameMode11_Steps_count);
}

// original 0x496790 (GameMode11_Steps[0]; PSX 0x80199B00): Mode11_ObjectFrame, Mode11_FieldFrame;
// with Field_Request 0, Game_Mode 2.
extern "C" void __cdecl GameMode11_Frame(void) {
    SH_CALL(Mode11_ObjectFrame)();
    SH_CALL(Mode11_FieldFrame)();
    if (Field_Request == 0) Game_Mode = 2;
}

// original 0x4967B0 (GameMode11_Steps[1]; PSX 0x80199B44): Look_PadControl; a tail jump to
// Mode11_FieldFrame.
extern "C" void __cdecl GameMode11_Look(void) {
    SH_CALL(Look_PadControl)();
    SH_CALL(Mode11_FieldFrame)();
}

// original 0x4967C0 (GameMode11_Steps[2]; PSX 0x80199B6C): Look_Return, Mode11_FieldFrame; with
// the pitch word back at 0xFD56 and the yaw word at 0x200, Game_Step 0.
extern "C" void __cdecl GameMode11_LookEnd(void) {
    SH_CALL(Look_Return)();
    SH_CALL(Mode11_FieldFrame)();
    if (static_cast<std::uint16_t>(Camera_Angles[0]) == 0xFD56 && move_script::Word(move_script::At(::bof3::Img(Camera_Yaw_addr))) == 0x200) Game_Step = 0;
}

// original 0x4967F0 (PSX 0x80199BC4, call-disputed): a frame's sleep, then
// while the transition task's wait word is set - or, with `run`, always - the
// field frame and another sleep; with neither, one more sleep and return.
//
// As the original has it: `run` is tested every time round, not only on the
// first pass; with `run` set the loop ends only on a frame the wait word is
// 0 after the field frame (never on the first test); the word is read afresh
// after each call.
//
// The yield word (docs/state-by-name-sites.md 8): with a site named by the
// caller (WaitAt, sites 9..12) each of the two sleeps is that site, its locals
// `run` and which sleep (task_yield.h WaitLocals); with none it sleeps at no
// site. One text of the loop, entered two ways: the pass after the loop's
// first sleep (FieldWaitPass, true when the wait is over) and the loop
// (FieldWaitLoop), called by the wait and by the sites' resume entries.
namespace {
void WaitSleep(std::uint32_t site, unsigned char run, std::uint32_t phase, bof3::task_yield::SleepFn sleep) {
    if (site == 0) {
        sleep(1);
        return;
    }
    const bof3::task_yield::WaitLocals locals{run, phase};
    Task_YieldAt(site, 1, &locals, sizeof locals, sleep);
}
// The frame list (unit Y2c; task_yield.h, docs/yield-site-record.md 10): with
// a site named, the field frame is frame 29, since an object's trigger under it
// may yield; its locals are the site and `run`. Its rest (FieldWaitAfterFrame)
// is the pass's test, the loop on, then the caller's step after the wait
// (FieldWaitEnd). With no site (or one that is no field wait's) the caller's
// rest is not known: no mark.
bool FieldWaitPass(std::uint32_t site, unsigned char run) {
    if (Transition_Busy == 0 && run == 0) {
        WaitSleep(site, run, bof3::task_yield::kWaitLast, mode_flow::g.sleep);
        return true;
    }
    if (site >= bof3::task_yield::kSiteWaitEnter && site <= bof3::task_yield::kSiteWaitMenuBack) {
        const unsigned char locals[2] = {static_cast<unsigned char>(site), run};
        const bof3::task_yield::FrameAt frame(bof3::task_yield::kFrameFieldWait, locals, sizeof locals);
        mode_flow::g.field_frame();
    } else {
        mode_flow::g.field_frame();
    }
    return Transition_Busy == 0;
}
void FieldWaitLoop(std::uint32_t site, unsigned char run) {
    for (;;) {
        WaitSleep(site, run, bof3::task_yield::kWaitTop, mode_flow::g.sleep);
        if (FieldWaitPass(site, run)) return;
    }
}
}  // namespace

extern "C" void __cdecl Field_WaitTransition(unsigned char run_argument) {
    const unsigned char run = SlotByte(run_argument);
    FieldWaitLoop(std::exchange(g_waitSite, 0u), run);
}

// original 0x496830 (no PSX twin paired; PSX 0x80199C38): Field_WaitTransition with the menu's
// frame - called by mode 3's steps 0 and 2 after Transition_Start(3) / (2).
// Loop: a frame's sleep; with Transition_Busy 0 and `run` 0, one more
// sleep and return; else Menu_Frame, and return once the word is 0.
//
// As the original has it: `run` is the argument's byte, read once, and
// tested every pass; the wait word is read afresh at both tests.
//
// The yield word: as Field_WaitTransition's, sites 13 and 14.
namespace {
bool MenuWaitPass(std::uint32_t site, unsigned char run) {
    if (Transition_Busy == 0 && run == 0) {
        WaitSleep(site, run, bof3::task_yield::kWaitLast, mode_states::g.sleep);
        return true;
    }
    mode_states::g.menu_frame();
    return Transition_Busy == 0;
}
void MenuWaitLoop(std::uint32_t site, unsigned char run) {
    for (;;) {
        WaitSleep(site, run, bof3::task_yield::kWaitTop, mode_states::g.sleep);
        if (MenuWaitPass(site, run)) return;
    }
}
}  // namespace

extern "C" __attribute__((disable_tail_calls)) void __cdecl Menu_WaitTransition(unsigned char run_argument) {
    const unsigned char run = SlotByte(run_argument);
    MenuWaitLoop(std::exchange(g_waitSite, 0u), run);
}

// The resume entries of sites 9..15 (task_yield.h; docs/state-by-name-sites.md
// 8). Each is task 0's body entered at a nested yield: the rest of the wait
// from the sleep the take stood in (nothing after the last sleep; the pass,
// then the loop, after the first), the rest of the caller's step (the same
// functions the step calls), then Field_Task's pass end and its loop. The
// handlers between Field_Task and the step return at once when the step
// returns (GameMode3_Run's StepDispatch calls the step last), so nothing of
// theirs is left. The site's locals are checked: a `run` that is not a byte or
// a phase that is neither sleep is no frame a wait writes.
namespace {
using WaitPassFn = bool (*)(std::uint32_t, unsigned char);
using WaitLoopFn = void (*)(std::uint32_t, unsigned char);
void WaitResume(std::uint32_t site, WaitPassFn pass, WaitLoopFn loop) {
    bof3::task_yield::WaitLocals l{};
    Task_YieldResume(site, &l, sizeof l);
    if (l.run > 0xFF || (l.phase != bof3::task_yield::kWaitTop && l.phase != bof3::task_yield::kWaitLast))
        bof3::Fatal("site %u's resume entry: run %u, phase %u - not a wait's frame", site, l.run, l.phase);
    if (l.phase == bof3::task_yield::kWaitLast) return;
    const auto run = static_cast<unsigned char>(l.run);
    if (!pass(site, run)) loop(site, run);
}
}  // namespace

// The caller's step after a field wait, by the wait's site (9..12): the same
// functions each caller calls after its Field_WaitTransition. Sites 9..12's
// resume entries and frame 29's rest call it.
namespace {
void FieldWaitEnd(std::uint32_t site) {
    switch (site) {
    case bof3::task_yield::kSiteWaitEnter:
        EnterAfterWait();
        EnterEnd();
        return;
    case bof3::task_yield::kSiteWaitToMenu:
        ToMenuEnd();
        return;
    case bof3::task_yield::kSiteWaitArea:
        AreaChangeEnd(Music_Track);   // the track read again after the wait, as the case does
        return;
    case bof3::task_yield::kSiteWaitMenuBack:
        MenuCloseAfterFieldWait();
        return;
    default:
        bof3::Fatal("FieldWaitEnd: site %u is no field wait's", site);
    }
}
}  // namespace

void __cdecl bof3::task_yield::ResumeWaitEnter() {
    WaitResume(kSiteWaitEnter, &FieldWaitPass, &FieldWaitLoop);
    FieldWaitEnd(kSiteWaitEnter);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeWaitToMenu() {
    WaitResume(kSiteWaitToMenu, &FieldWaitPass, &FieldWaitLoop);
    FieldWaitEnd(kSiteWaitToMenu);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeWaitArea() {
    WaitResume(kSiteWaitArea, &FieldWaitPass, &FieldWaitLoop);
    FieldWaitEnd(kSiteWaitArea);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeWaitMenuBack() {
    WaitResume(kSiteWaitMenuBack, &FieldWaitPass, &FieldWaitLoop);
    FieldWaitEnd(kSiteWaitMenuBack);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

// Frame 29's rest (unit Y2c): the wait's pass from its test after the field
// frame, the loop on unless the wait is over, then the caller's step. The
// locals are checked as the sites' are: a site that is no field wait's is no
// frame the wait marks.
void bof3::task_yield::FieldWaitAfterFrame(const unsigned char* locals) {
    const std::uint32_t site = locals[0];
    const unsigned char run = locals[1];
    if (site < kSiteWaitEnter || site > kSiteWaitMenuBack)
        bof3::Fatal("frame %u's rest: site %u - not a field wait's", kFrameFieldWait, site);
    if (Transition_Busy != 0) FieldWaitLoop(site, run);
    FieldWaitEnd(site);
}

void __cdecl bof3::task_yield::ResumeMenuWaitOpen() {
    WaitResume(kSiteMenuWaitOpen, &MenuWaitPass, &MenuWaitLoop);
    MenuOpenEnd();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMenuWaitClose() {
    WaitResume(kSiteMenuWaitClose, &MenuWaitPass, &MenuWaitLoop);
    MenuCloseAfterWait();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMenuLeaveSleep() {
    Task_YieldResume(kSiteMenuLeaveSleep, nullptr, 0);
    MenuCloseAfterSleep();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

// The resume entries of sites 16..25 (task_yield.h; docs/state-by-name-sites.md
// Part Y1). Each is task 0's body entered at a yield of a mode step of modes 8,
// 9 or 10: the rest of the yield's loop (for the word's wait, WaitWord from its
// test with the caller's frame), the rest of the caller's step (the same
// functions the step calls, with the caller's constants), then Field_Task's
// pass end and its loop. The handlers between Field_Task and the step
// (GameModeN_Run's StepDispatchRest3g) call the step last and return at once,
// so nothing of theirs is left. No site here keeps locals.
void __cdecl bof3::task_yield::ResumeWaitWordMode9Enter() {
    Task_YieldResume(kSiteWaitWordMode9Enter, nullptr, 0);
    WaitWord(kSiteWaitWordMode9Enter, &LoadingFrame);
    MenuModeAfterWait(kMode9File, kMode9Sites);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeWaitWordMode10Enter() {
    Task_YieldResume(kSiteWaitWordMode10Enter, nullptr, 0);
    WaitWord(kSiteWaitWordMode10Enter, &LoadingFrame);
    MenuModeAfterWait(kMode10File, kMode10Sites);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeWaitWordMode8Leave() {
    Task_YieldResume(kSiteWaitWordMode8Leave, nullptr, 0);
    WaitWord(kSiteWaitWordMode8Leave, &Mode8Frame);
    Mode8LeaveAfterWait();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeWaitWordMode9Leave() {
    Task_YieldResume(kSiteWaitWordMode9Leave, nullptr, 0);
    WaitWord(kSiteWaitWordMode9Leave, &LoadingFrame);
    Mode9LeaveAfterWait();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMenuModeSleep1Mode9() {
    Task_YieldResume(kSiteMenuModeSleep1Mode9, nullptr, 0);
    MenuModeAfterSleep1(kMode9File, kMode9Sites);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMenuModeSleep2Mode9() {
    Task_YieldResume(kSiteMenuModeSleep2Mode9, nullptr, 0);
    MenuModeAfterSleeps(kMode9File);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMenuModeSleep1Mode10() {
    Task_YieldResume(kSiteMenuModeSleep1Mode10, nullptr, 0);
    MenuModeAfterSleep1(kMode10File, kMode10Sites);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMenuModeSleep2Mode10() {
    Task_YieldResume(kSiteMenuModeSleep2Mode10, nullptr, 0);
    MenuModeAfterSleeps(kMode10File);
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMode9LeaveSleep1() {
    Task_YieldResume(kSiteMode9LeaveSleep1, nullptr, 0);
    Mode9LeaveAfterSleep1();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

void __cdecl bof3::task_yield::ResumeMode9LeaveSleep2() {
    Task_YieldResume(kSiteMode9LeaveSleep2, nullptr, 0);
    Mode9LeaveAfterSleeps();
    FieldTaskPassEnd();
    FieldTaskLoop();
}

// original 0x496870 (PSX 0x80199CAC): the play clock and two countdowns, once a frame from
// Field_Task (PSX 0x80199CAC, gap pairing - the same code; US 0x80198CAC). Unless
// Field_Request is 9: the clock's frames count to 30, seconds and minutes to
// 60, hours to 99, and at 99:59:59 it stops; then each countdown ticks
// (CountDown, above).
//
// As the original has it: the stop is hours == 0x63 && minutes == 0x3B &&
// seconds == minutes, exactly (hours above 99 keep counting); the rollover
// tests are unsigned (>= 30, >= 60); at 99 hours a rollover of the minutes
// holds the clock at 99:59:59 rather than counting the hour.
extern "C" void __cdecl Game_ClockTick(void) {
    if (Field_Request == 9) return;
    unsigned char* const c = mode_flow::At(::bof3::Img(mode_flow::at::kClock));
    const unsigned char hours = c[0], minutes = c[1], seconds = c[2];
    if (!(hours == 0x63 && minutes == 0x3B && seconds == minutes)) {
        const auto frames = static_cast<unsigned char>(c[3] + 1);
        c[3] = frames;
        if (frames >= 0x1E) {
            const auto s = static_cast<unsigned char>(seconds + 1);
            c[3] = 0;
            c[2] = s;
            if (s >= 0x3C) {
                const auto m = static_cast<unsigned char>(minutes + 1);
                c[2] = 0;
                c[1] = m;
                if (m >= 0x3C) {
                    if (hours < 0x63) {
                        c[1] = 0;
                        c[0] = static_cast<unsigned char>(hours + 1);
                    } else {
                        c[1] = 0x3B;
                        c[2] = 0x3B;
                    }
                }
            }
        }
    }
    CountDown(::bof3::Img(ModeFlow_CountdownA_addr));
    CountDown(::bof3::Img(Rest3c_Byte660_addr));
}

// original 0x496A00 (no PSX twin paired; PSX 0x80199F1C): mode 6's step 0, and mode 11's
// step 1. While none of the buttons of the map word 0x903586 is held in
// Input_Held, the look ends: the yaw word above 0x200 leaves the turn byte
// 0x66C7D9 0, below it sets it 1 (equal leaves it), and the step moves on.
// Otherwise bits 8..15 of the held word turn the camera 22 a frame, each
// word and its Light_AnglesCopy word together: 0x40 pitch down to 0xFD56,
// 0x10 pitch up to 0xFE39, 0x20 yaw up to 0x355, 0x80 yaw down to 0xAA.
//
// As the original has it: every limit is a signed 16-bit compare of the word
// read afresh, and the step past a limit is not clamped (the word may end up
// to 21 past it); the held word is read once.
extern "C" void __cdecl Look_PadControl(void) {
    const unsigned held = Input_Held;
    if ((mode_states::Word(mode_states::At(::bof3::Img(Gfx_UnpackScratch_addr) + 0x1f006)) & held & 0xFFFF) == 0) {
        const short yaw = Signed16(::bof3::Img(kYaw));
        if (yaw > 0x200) {
            ModeStates_LookTurn = 0;
        } else if (yaw < 0x200) {
            ModeStates_LookTurn = 1;
        }
        Game_Step = static_cast<unsigned short>(Game_Step + 1);
        return;
    }
    const unsigned buttons = (held >> 8) & 0xFF;
    if ((buttons & 0x40) != 0 && Camera_Angles[0] > static_cast<short>(0xFD56)) {
        AddWordModeStates(::bof3::Img(kPitch), -0x16);
        AddWordModeStates(::bof3::Img(kPitchCopy), -0x16);
    }
    if ((buttons & 0x10) != 0 && Camera_Angles[0] < static_cast<short>(0xFE39)) {
        AddWordModeStates(::bof3::Img(kPitch), 0x16);
        AddWordModeStates(::bof3::Img(kPitchCopy), 0x16);
    }
    if ((buttons & 0x20) != 0 && Signed16(::bof3::Img(kYaw)) < 0x355) {
        AddWordModeStates(::bof3::Img(kYaw), 0x16);
        AddWordModeStates(::bof3::Img(kYawCopy), 0x16);
    }
    if ((buttons & 0x80) != 0 && Signed16(::bof3::Img(kYaw)) > 0xAA) {
        AddWordModeStates(::bof3::Img(kYaw), -0x16);
        AddWordModeStates(::bof3::Img(kYawCopy), -0x16);
    }
}

// original 0x496AD0 (no PSX twin paired; PSX 0x8019A0D0): one frame of the camera's way back
// from a look - pitch 22 down to 0xFD56 (below it, snapped there), and the
// yaw word 22 towards 0x200, down with the turn byte 0x66C7D9 at 0 and up
// otherwise, snapped to 0x200 once there or past it; each word with its
// Light_AnglesCopy word. Nothing moves once the yaw is 0x200.
//
// As the original has it: the pitch copy is stepped by 22 or set to 0xFD56 with
// the pitch, never compared; the yaw is read once and its copy stepped where
// it lies.
extern "C" void __cdecl Look_Return(void) {
    if (Camera_Angles[0] > static_cast<short>(0xFD56)) {
        AddWordModeStates(::bof3::Img(kPitch), -0x16);
        AddWordModeStates(::bof3::Img(kPitchCopy), -0x16);
    } else {
        Camera_Angles[0] = 0xFD56;
        Light_AnglesCopy[0] = 0xFD56;
    }
    const short yaw = Signed16(::bof3::Img(kYaw));
    if (yaw == 0x200) return;
    if (ModeStates_LookTurn == 0) {
        if (yaw <= 0x200) {
            mode_states::SetWord(mode_states::At(::bof3::Img(Camera_Yaw_addr)), 0x200);
            Light_AnglesCopy[2] = 0x200;
            return;
        }
        AddWordModeStates(::bof3::Img(kYawCopy), -0x16);
        mode_states::SetWord(mode_states::At(::bof3::Img(Camera_Yaw_addr)), static_cast<unsigned>(yaw - 0x16));
        return;
    }
    if (yaw >= 0x200) {
        mode_states::SetWord(mode_states::At(::bof3::Img(Camera_Yaw_addr)), 0x200);
        Light_AnglesCopy[2] = 0x200;
        return;
    }
    AddWordModeStates(::bof3::Img(kYawCopy), 0x16);
    mode_states::SetWord(mode_states::At(::bof3::Img(Camera_Yaw_addr)), static_cast<unsigned>(yaw + 0x16));
}

// original 0x496B60: task 0's first body, created by WinMain (PSX 0x8014E974 /
// 0x8014EBA8 by callers). The whole of VRAM's shadow cleared; DAT 0x225
// loaded and waited for; 0x10B0 bytes from 0x9039E0 zeroed (the game state -
// Cond_Flags, the clock, the party words); the button map from its
// defaults; the party combination 0xFF, both script flag words 0, the
// config bytes 1 then six zeros; the windows, the tint records and the slots
// reset; the draw pass flags, OT slot and two pool pointers set; the CLUT
// strip restored and counted dirty; then task 1 at 0x496C90 and this task
// ended.
//
// As the original has it: Port_DroppedCall(0) where the PSX called something
// (its argument left on the stack under LoadDatFile's); File_LoadDone asked
// before the first sleep; Gfx_ClutStripDirty counted up, not set.
//
// Task_Exit is a `call` in the original, not a tail jump, and this is a task's
// top frame: a tail jump would leave the task stack's 0 as Task_Exit's return
// address where the original leaves one inside this function. Nothing reads
// it in game, but the frame hash does - batch ab24's one differing frame,
// frame 1 - so the compiler's tail call is turned off here.
extern "C" __attribute__((disable_tail_calls)) void __cdecl Boot_Task(void) {
    mode_flow::g.clear_rect(0, 0, 0x400, 0x200);
    mode_flow::g.dropped(0);
    mode_flow::g.load_dat(0x225);
    while (mode_flow::g.load_done() == 0) mode_flow::g.sleep(1);
    std::memset(mode_flow::At(::bof3::Img(mode_flow::at::kBootClear)), 0, mode_flow::at::kBootClearBytes);
    std::memcpy(mode_flow::At(::bof3::Img(Gfx_UnpackScratch_addr) + 0x1f000), mode_flow::At(::bof3::Img(ModeFlow_ButtonDefaults_addr)), 0x12);
    // DIV-0133 and DIV-0134 (docs/button-sigma.md): the release's starting
    // words by source, then words 7 / 8 as Speak's and Action's and the
    // table - nothing until sigma::Arm, after every module's self-test.
    bof3x::input::sigma::BootDefaultsWritten();
    PartySet_Current = 0xFF;
    Field_ScriptFlags = 0;
    Field_ScriptFlags2 = 0;
    unsigned char* const config = mode_flow::At(::bof3::Img(Config_MessageSpeed_addr));
    config[0] = 1;
    for (unsigned i = 1; i < 7; ++i) config[i] = 0;
    mode_flow::g.window_reset();
    mode_flow::g.tint_reset();
    mode_flow::g.slots_release();
    Draw_PassFlags = 0x1F;
    Draw_OtSlot = 6;
    BattleE2_AnimSet = ::bof3::Img(0x8B3580);
    mode_flow::SetLong(mode_flow::At(::bof3::Img(MoveScript_TintRecords_addr) + 0x180), ::bof3::Img(0x8C3584));
    mode_flow::g.clut_restore();
    Gfx_ClutStripDirty = static_cast<unsigned char>(Gfx_ClutStripDirty + 1);
    mode_flow::g.task_create(1, CodeTarget(::bof3::Code(kTitleLoadEntry.v)));
    mode_flow::g.task_exit();
}

// original 0x496C90: task 1's first body - DAT 0x226 loaded and waited for,
// then a tail jump into Title_Task (which never returns).
extern "C" void __cdecl Title_LoadTask(void) {
    mode_flow::g.load_dat(0x226);
    while (mode_flow::g.load_done() == 0) mode_flow::g.sleep(1);
    mode_flow::g.title_task();
}

void TransitionFromModeFlow_Inject() {
    BOF3_INJECT(Transition_Start);
    BOF3_INJECT(Transition_Task);
    BOF3_INJECT(Transition_Kind00);
    BOF3_INJECT(Transition_Kind01);
    BOF3_INJECT(Transition_Kind02);
    BOF3_INJECT(Transition_Kind03);
    BOF3_INJECT(Transition_Kind04);
    BOF3_INJECT(Transition_Kind05);
    BOF3_INJECT(Transition_Kind06);
    BOF3_INJECT(Transition_Kind07);
    BOF3_INJECT(Transition_Kind08);
    BOF3_INJECT(Transition_Kind09);
    BOF3_INJECT(Transition_Kind10);
    BOF3_INJECT(Transition_Kind11);
    BOF3_INJECT(Transition_Kind12);
    BOF3_INJECT(Transition_Kind13);
    BOF3_INJECT(Transition_Kind14);
    BOF3_INJECT(Transition_Kind15);
    BOF3_INJECT(Transition_Kind16);
    BOF3_INJECT(Transition_Kind17);
    BOF3_INJECT(Transition_Kind18);
    BOF3_INJECT(Transition_Kind19);
    BOF3_INJECT(Transition_Kind20);
    BOF3_INJECT(Transition_FadeSub);
    BOF3_INJECT(Transition_FadeAdd);
    BOF3_INJECT(Transition_DrawTile);
    BOF3_INJECT(Field_Task);
    BOF3_INJECT(GameMode_Start);
    BOF3_INJECT(GameMode_Enter);
    BOF3_INJECT(Field_WaitTransition);
    BOF3_INJECT(Game_ClockTick);
    BOF3_INJECT(Boot_Task);
    BOF3_INJECT(Title_LoadTask);
}

void TransitionFromModeRest_Inject() {
    {
        // DIV-0092: armed here because ModeFlow_Inject (and its fuzz of
        // GameMode_Start) ran earlier in InjectAll; both fuzzes see Capcom's rule.
        const std::uint8_t was[] = {0, 0, 0, 0}, is[] = {1, 0, 0, 0};
        bof3::PatchBytes("AreaTrackFallback",
                         &mode_flow::g_area_track_fallback, was, is, 4);
        bof3::Log("DIV-0092    the field's music after a battle, and after a load of a save without a track, is the area's own (on unless the line above says OFF)");
    }
    {
        // DIV-0149: after the self-test, which compared Capcom's GameMode5_Load.
        const std::uint8_t was = 0, is = 1;
        bof3::PatchBytes("EventBattleKeepsMusic", &mode_rest::g_event_keeps_music,
                         &was, &is, 1);
        bof3::Log("DIV-0149    an event battle with no music of its own leaves the scene's song playing (on unless the line above says OFF)");
    }
    BOF3_INJECT(GameMode3_Run);
    BOF3_INJECT(GameMode3_Enter);
    BOF3_INJECT(GameMode3_Leave);
    BOF3_INJECT(GameMode4_Run);
    BOF3_INJECT(GameMode5_Run);
    BOF3_INJECT(GameMode5_TurnSense);
    BOF3_INJECT(GameMode5_Turn);
    BOF3_INJECT(GameMode5_ToPlaces);
    BOF3_INJECT(GameMode5_Load);
    BOF3_INJECT(GameMode5_Script);
    BOF3_INJECT(GameMode5_Place);
    BOF3_INJECT(GameMode5_Leave);
    BOF3_INJECT(GameMode6_Run);
    solo::SoloBattle_Inject();   // DIV-0228: the battle of one's quicksave participant and self-test
}

void TransitionFromModeStates_Inject() {
    BOF3_INJECT(GameMode_LookEnd);
    BOF3_INJECT(GameMode_Shop);
    BOF3_INJECT(Shop_Open);
    BOF3_INJECT(Shop_Close);
    BOF3_INJECT(Menu_WaitTransition);
    BOF3_INJECT(Look_PadControl);
    BOF3_INJECT(Look_Return);
}

void TransitionFromModeTasks_Inject() {
    BOF3_INJECT(GameMode_Field);
}

void TransitionFromRest3g_Inject() {
    BOF3_INJECT(GameMode8_Run);
    BOF3_INJECT(GameMode8_Enter);
    BOF3_INJECT(GameMode8_Leave);
    BOF3_INJECT(GameMode9_Run);
    BOF3_INJECT(GameMode9_Enter);
    BOF3_INJECT(GameMode9_Leave);
    BOF3_INJECT(GameMode10_Run);
    BOF3_INJECT(GameMode10_Enter);
    BOF3_INJECT(GameMode11_Run);
    BOF3_INJECT(GameMode11_Frame);
    BOF3_INJECT(GameMode11_Look);
    BOF3_INJECT(GameMode11_LookEnd);
}
