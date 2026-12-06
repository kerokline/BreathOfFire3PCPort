// The yield word: the seam between the snapshot core (src/hook/snapshot.cpp,
// the state-by-name round's group A1) and the task bodies that say where they
// stand (group A2: src/game/core/task.cpp, transition.cpp, title.cpp,
// sound.cpp). docs/state-by-name-round.md 3.2 and 3.3;
// docs/state-by-name-format.md section 4.
//
// ---------------------------------------------------------------------------
// WHAT A2 MUST PROVIDE. Nothing below is a stub: with no site listed, the
// snapshot core's real test (snapshot.cpp TaskPlace) finds every task that is
// neither free nor created and not yet run at no named place, and the take is
// written "not portable" - which is right until a site exists. A2's work
// turns that test true; it changes nothing in snapshot.cpp.
//
//   1. Task_YieldAt(site, frames, locals, bytes) (task.cpp), in place of
//      Task_Sleep(frames) where a resume entry stands for the yield: for the
//      running task k (Task_CurrentOffset >> 5) g_entries[k] = {site, bytes,
//      the bytes of locals} (bytes <= kLocalsMax), then Task_Sleep(frames),
//      then g_entries[k] cleared on the way back.
//   2. The task's entry cleared wherever a task is dropped where it stood:
//      Task_Create(slot, ...) and Task_Restart clear g_entries[slot], and
//      Task_Exit clears the current task's. Else a task created again over
//      one that slept at a site would keep that site in its entry, and a take
//      would read it there.
//      (As built, docs/state-by-name-sites.md 2: Task_Create clears; Task_Restart
//      and Task_Exit, in the untouched task_switch_*.h, need no clear - they act
//      on the running task, whose entry is always clear.)
//   3. One row in kSites per site, after the row of id 0: a permanent id
//      (like the ledger's, never reused when a site goes; ids are 1, 2, ...),
//      its name, its resume entry and its locals' size in bytes.
//   4. Each resume entry: a task body as a created task's entry is (no
//      arguments; entered by the scheduler's `ret`). It reads its locals from
//      g_entries[k], k = Task_CurrentOffset >> 5, clears g_entries[k] - as
//      Task_YieldAt clears it on the way back - and goes on from the yield:
//      for a loop that sleeps at its end the loop; for one that sleeps at its
//      top the rest of that pass, then the loop (round doc 3.2). One text of
//      each loop, entered two ways.
//
// What the snapshot core does with them (snapshot.cpp):
//   - at a take, for each task record (TaskPlace): free (state 0); created
//     and not yet run (its saved stack pointer is its slice's first frame:
//     its place is its entry word, a code place, written as the VA it names);
//     at a site (g_entries[k].site != 0, the site and the locals written);
//     otherwise nowhere named, and the take is not portable;
//   - at an exact load, g_entries as the file has them (each task's stack
//     comes back with it, so its Task_YieldAt frame clears the entry);
//   - at a portable load, for each task not free: a fresh first frame on its
//     slice by Task_Create itself, with the code place of the VA, or the
//     site's resume entry; the record's state and sleep word put back as the
//     file has them (a task that slept n frames wakes in n); g_entries[k] the
//     file's, which the resume entry reads. A site this build does not list,
//     or locals of another size, is a refusal before a byte is written.
// ---------------------------------------------------------------------------
//
// The entries are a static of ours, not in the span: Capcom's layout is not
// touched and no state hash moves (round doc 3.2). They are the TASKS record
// of a take (docs/state-by-name-format.md 2).
#pragma once

#include <cstdint>

namespace bof3::task_yield {

constexpr unsigned kTasks = 4;        // Task_Records' four (task_sched_callees.h kTasks)
constexpr unsigned kLocalsMax = 16;   // a site's locals, at most

struct Entry {
    std::uint32_t site = 0;    // 0: the task stands at no site
    std::uint32_t bytes = 0;   // of locals, 0 .. kLocalsMax
    unsigned char locals[kLocalsMax] = {};
};

// One entry a task, by its record's number.
inline Entry g_entries[kTasks];

// A task body as Task_Create's entry is: no arguments, entered by a `ret`,
// __cdecl as every task body of ours (ms_abi on Linux: cmake/linux_target.cmake).
using ResumeFn = void (__cdecl*)();

struct Site {
    std::uint32_t id;       // permanent; 0 is "no site" and has no resume entry
    const char* name;       // the function that yields there, for the log
    ResumeFn resume;        // the resume entry (null only for id 0)
    std::uint32_t bytes;    // the locals the yield writes and the resume entry reads
    // Optional (unit Y2a): whether these locals are ones this build can resume
    // from, beyond their size. The snapshot core's Parse calls it beside
    // FindSite, so that locals it does not know are a refusal before a byte is
    // written, not a Fatal in the resume entry. `why` gets a constant string.
    bool (*check)(const unsigned char* locals, std::uint32_t bytes, const char** why) = nullptr;
};

// --- the sites (group A2; docs/state-by-name-sites.md) ------------------------
//
// The ids are permanent, as the ledger's: a site that goes keeps its number
// unused. The locals are fixed-width little-endian words, the same bytes in
// the 32-bit and the 64-bit build. Each resume entry is defined beside the
// body it stands for and is the same loop text entered a second way.
enum SiteId : std::uint32_t {
    kSiteFieldTask = 1,      // Field_Task (transition.cpp, 0x495800): the loop's end; no locals
    kSiteTitleTaskRun = 2,   // TitleTask_Run (sound.cpp, 0x588E70): the loop's top; no locals
    kSiteTitleTask = 3,      // Title_Task (title.cpp, 0x4621C0): the loop's top; no locals
    kSiteFadeSub = 4,        // Transition_FadeSub (transition.cpp, 0x495620): FadeLocals
    kSiteFadeAdd = 5,        // Transition_FadeAdd (transition.cpp, 0x4956A0): FadeLocals
    kSiteSwingOut = 6,       // SwingOut, kinds 10 and 17 (0x495270, 0x495450): SwingOutLocals
    kSiteSwingInOpen = 7,    // SwingIn's five frames of fade-in, kinds 11 and 18 (0x4952D0, 0x4954B0): SwingInOpenLocals
    kSiteSwingInTurn = 8,    // SwingIn's turn back: SwingInTurnLocals
    // Group B2 (docs/state-by-name-sites.md 8): task 0's nested waits, a site for
    // each (wait, caller) pair. The caller names the site before its call
    // (transition.cpp WaitAt); the resume entry is the rest of the wait, the
    // rest of the caller's step, then Field_Task's pass end and its loop.
    kSiteWaitEnter = 9,      // Field_WaitTransition (0x4967F0) in GameMode_Enter (0x495900), mode 1: WaitLocals
    kSiteWaitToMenu = 10,    // Field_WaitTransition in GameMode_Field (0x4959F0), Field_Request 1: WaitLocals
    kSiteWaitArea = 11,      // Field_WaitTransition in GameMode_Field, Field_Request 5 (the area change): WaitLocals
    kSiteWaitMenuBack = 12,  // Field_WaitTransition in GameMode3_Leave (0x495C50): WaitLocals
    kSiteMenuWaitOpen = 13,  // Menu_WaitTransition (0x496830) in GameMode3_Enter (0x495BC0): WaitLocals
    kSiteMenuWaitClose = 14, // Menu_WaitTransition in GameMode3_Leave: WaitLocals
    kSiteMenuLeaveSleep = 15,// GameMode3_Leave's own sleep after its menu wait: no locals
    // Unit Y1 (docs/state-by-name-sites.md Part Y1, 13..18): the mode steps' framed
    // wait and sleeps in transition.cpp, a site for each (statement, chain). The
    // caller passes the site to the shared helper (WaitWord, MenuModeEnter); the
    // resume entry is the rest of the helper, the rest of the step, then
    // Field_Task's pass end and its loop. Kind 20 is task 2's body, as the fades.
    kSiteWaitWordMode9Enter = 16,   // WaitWord in MenuModeEnter under GameMode9_Enter (0x4965D0): no locals
    kSiteWaitWordMode10Enter = 17,  // WaitWord in MenuModeEnter under GameMode10_Enter (0x4966F0): no locals
    kSiteWaitWordMode8Leave = 18,   // WaitWord in GameMode8_Leave (0x4964E0): no locals
    kSiteWaitWordMode9Leave = 19,   // WaitWord in GameMode9_Leave (0x496660, modes 9 and 10 step 2): no locals
    kSiteMenuModeSleep1Mode9 = 20,  // MenuModeEnter's first sleep under GameMode9_Enter: no locals
    kSiteMenuModeSleep2Mode9 = 21,  // MenuModeEnter's second sleep under GameMode9_Enter: no locals
    kSiteMenuModeSleep1Mode10 = 22, // MenuModeEnter's first sleep under GameMode10_Enter: no locals
    kSiteMenuModeSleep2Mode10 = 23, // MenuModeEnter's second sleep under GameMode10_Enter: no locals
    kSiteMode9LeaveSleep1 = 24,     // GameMode9_Leave's first sleep: no locals
    kSiteMode9LeaveSleep2 = 25,     // GameMode9_Leave's second sleep: no locals
    kSiteKind20 = 26,               // Transition_Kind20 (0x4955A0), task 2: Kind20Locals
    // Unit Y2a (docs/yield-site-record.md): the frame list, one site for every
    // yield that stands some calls below Field_Task's loop under callers with
    // work after their call. Its locals are the list (FRAMES below), always
    // kLocalsMax bytes.
    kSiteFrames = 27,               // a frame list under Field_Task's loop (transition.cpp ResumeFrames)
    kSiteScena17EndTask = 28,       // Scena17_EndTask (scena_17.cpp, 0x56D3B0): the loop's top; no locals
};

// A fade's frame: the level (only its low 16 bits are ever written, by
// Transition_DrawTile; the high 16 are the 0 the start gave), and the three
// arguments the loop passes on, as the body was called with them. Whether
// the fade goes out is the step's sign and is not kept.
struct FadeLocals {
    std::int32_t level;
    std::int32_t step;
    std::uint32_t semi;
    std::uint32_t slot;
};
struct SwingOutLocals {
    std::int32_t level;
    std::int32_t step;
};
struct SwingInOpenLocals {
    std::int32_t level;
    std::int32_t frame;   // the opening frame that has just slept, 0..4
};
struct SwingInTurnLocals {
    std::int32_t level;
    std::uint32_t done;   // the tile's last answer, 0 or 1 (a byte in the body)
};
// A wait's frame (Field_WaitTransition, Menu_WaitTransition; sites 9..14): its
// `run` byte (the argument, read once; kept as a word) and which of its two
// sleeps the task stands in - kWaitTop the loop's first, kWaitLast the one more
// sleep before the return with the wait word 0 and `run` 0.
struct WaitLocals {
    std::uint32_t run;
    std::uint32_t phase;
};
constexpr std::uint32_t kWaitTop = 0, kWaitLast = 1;
static_assert(sizeof(WaitLocals) == 8, "a wait's locals are two words");
// Kind 20's frame (site 26): the level, as a fade's (only its low 16 bits are
// written, by Transition_DrawTile; the high 16 are the 0 the start gave). Its
// step, semi, slot and abr are constants of the kind; the angle word it turns
// is Cond_AngleFB, in the span.
struct Kind20Locals {
    std::int32_t level;
};
static_assert(sizeof(Kind20Locals) == 4, "kind 20's locals are one word");
static_assert(sizeof(FadeLocals) == 16 && sizeof(FadeLocals) <= kLocalsMax, "a fade's locals fill the entry");
static_assert(sizeof(SwingOutLocals) == 8 && sizeof(SwingInOpenLocals) == 8 && sizeof(SwingInTurnLocals) == 8,
              "the swings' locals are two words");

// The resume entries, each beside its body.
void __cdecl ResumeFieldTask();       // transition.cpp
void __cdecl ResumeTitleTaskRun();    // sound.cpp
void __cdecl ResumeTitleTask();       // title.cpp
void __cdecl ResumeFadeSub();         // transition.cpp
void __cdecl ResumeFadeAdd();         // transition.cpp
void __cdecl ResumeSwingOut();        // transition.cpp
void __cdecl ResumeSwingInOpen();     // transition.cpp
void __cdecl ResumeSwingInTurn();     // transition.cpp
void __cdecl ResumeWaitEnter();       // transition.cpp, sites 9..15
void __cdecl ResumeWaitToMenu();
void __cdecl ResumeWaitArea();
void __cdecl ResumeWaitMenuBack();
void __cdecl ResumeMenuWaitOpen();
void __cdecl ResumeMenuWaitClose();
void __cdecl ResumeMenuLeaveSleep();
void __cdecl ResumeWaitWordMode9Enter();   // transition.cpp, sites 16..26 (Y1)
void __cdecl ResumeWaitWordMode10Enter();
void __cdecl ResumeWaitWordMode8Leave();
void __cdecl ResumeWaitWordMode9Leave();
void __cdecl ResumeMenuModeSleep1Mode9();
void __cdecl ResumeMenuModeSleep2Mode9();
void __cdecl ResumeMenuModeSleep1Mode10();
void __cdecl ResumeMenuModeSleep2Mode10();
void __cdecl ResumeMode9LeaveSleep1();
void __cdecl ResumeMode9LeaveSleep2();
void __cdecl ResumeKind20();
void __cdecl ResumeFrames();               // transition.cpp, site 27 (Y2a)
void __cdecl ResumeScena17EndTask();       // scena_17.cpp, site 28 (Y2a)

// --- FRAMES: a record per frame (unit Y2a; docs/yield-site-record.md 3) --------
//
// A yield of task 0 that stands several calls below Field_Task's loop, under
// callers that branch at every level, is not named by a site per chain. Each
// caller with work after its call - a frame - marks the call instead, and the
// yield records the marks that stand at that moment: the frame list. A resume
// runs each frame's rest, innermost first, then Field_Task's pass end and its
// loop.
//
//   - kFrames: one row a frame. A permanent id (1..254, an id space of its
//     own, never reused), the rest after the call, the bytes of locals the
//     rest reads, whether the frame is a leaf (the yield itself: its "call"
//     is the sleep), and the ids that may stand directly outside it
//     (kFrameBody: Field_Task's loop).
//   - A caller wraps its call: { const FrameAt f(id, &locals, bytes); call(); }
//     then calls its rest - the same function the row names. A caller that
//     calls last has no rest and no mark.
//   - Field_Task's loop marks its handler call with FrameBody. Only a list
//     whose outermost mark is that one is recorded: a yield reached under
//     another task body sleeps at no site.
//   - A leaf yields through Task_YieldFrames(leaf, locals, frames, sleep). If
//     the marks are a path by the table and fit, it sleeps at kSiteFrames with
//     the packed list; otherwise at no site, as before this unit (a caller
//     with no mark, a fuzz, a list too long: the take is "not portable").
//   - The packed list, kLocalsMax bytes: the count n (1..), then n frames
//     innermost first, each its id byte and its locals; the rest 0.
//   - The resume entry (transition.cpp ResumeFrames -> Task_ResumeFrames): the
//     list checked, put back as the marks, then each frame popped and its rest
//     called, innermost first. The frames still pending are marked while an
//     inner rest runs, so a yield inside a rest records the right list.
//
// The marks are statics of ours, outside the span, one stack a task record.
// What keeps them true where a task leaves its frames without returning:
//   - Task_Restart (task_switch_*.h) zeroes the running task's depth: one
//     store of ours in the switch, as Task_SetStackBase's stack-watch test is.
//     It is the one way a running task drops its frames (Task_Exit frees the
//     record, and Task_Create clears the slot it makes).
//   - an exact quicksave load puts the task stacks back and not the marks, so
//     it calls Task_FramesUnknown: no list is recorded until Field_Task's loop
//     marks its next pass (FrameBody).
constexpr std::uint8_t kFrameBody = 0;         // Field_Task's loop: the outside of every list
constexpr unsigned kFrameLocalsMax = 8;        // a frame's locals, at most
constexpr unsigned kMarksMax = 16;             // marks kept a task; a deeper stack is recorded nowhere
constexpr unsigned kFrameOuterMax = 12;        // the ids a row lists as its outside, at most

// The rest of a frame after its call, with the frame's locals as the take had them.
using RestFn = void (*)(const unsigned char* locals);

struct Frame {
    std::uint8_t id;        // permanent; never kFrameBody, never 0xFF
    const char* name;       // the function whose rest it is, and after which call: for the log and the census
    RestFn rest;
    std::uint8_t bytes;     // the locals, 0 .. kFrameLocalsMax
    bool leaf;              // the yield's own frame: innermost in a list, and nowhere else
    std::uint8_t outers;    // how many of `outer` are used
    std::uint8_t outer[kFrameOuterMax];   // the ids that may stand directly outside (kFrameBody among them or not)
};

struct FrameTable {
    const Frame* rows;
    std::uint32_t count;
    const Frame* Find(std::uint8_t id) const {
        for (std::uint32_t i = 0; i < count; ++i)
            if (rows[i].id == id) return &rows[i];
        return nullptr;
    }
};

// --- the frames (Y2b to Y2d; docs/yield-site-record.md 1.4, 5, 9) ------------
//
// The ids are permanent, as the sites' are. A frame row takes the number
// yield-site-record.md 1.4 gives its frame; a leaf takes 100 + its L number
// there (L3 is 103). The ids no unit has built stay free for the unit that
// builds them.
enum FrameId : std::uint8_t {
    // Unit Y2b, the scenes (yield-site-record.md 9).
    kFrameFrameScriptedDispatch = 9,   // Field_FrameScripted (field_3.cpp, 0x517240) after mode_dispatch(): no locals
    kFrameModeDispatch = 23,           // Field_ModeDispatch (field_7.cpp, 0x56D690) after the chapter's slot 0: no locals
    kFrameFieldDispatch = 24,          // GameMode_Field (transition.cpp, 0x4959F0) after event_dispatch(): no locals
    kLeafScena10Run4 = 103,            // L3: Scena10_Run4's step 0x15 (scena_10_3.cpp): no locals
    kLeafScena13Run1 = 104,            // L4: Scena13_Run1's step 2 (scena_13_2.cpp, 0x562290): no locals
    kLeafScena13Run4 = 105,            // L5: Scena13_Run4's step 0x1C (scena_13_2.cpp): no locals
    kLeafScena14Run3 = 106,            // L6: Scena14_Run3's step 9 (scena_14_2.cpp): no locals
    kLeafScena14Run7 = 107,            // L7: Scena14_Run7's step 0x15 (scena_14_2.cpp): no locals
    kLeafScena17Outro00 = 108,         // L8: Scena17_Outro00 (scena_17.cpp, 0x56C760): no locals

    // Unit Y2c, the objects (yield-site-record.md 10). Frames 3-5 and 6-8 are
    // Field_Frame's and Field_FrameScripted's three edges, in their call order:
    // extra_frame(), members(), objects().
    kFrameFieldExtra = 3,              // Field_Frame (field_3.cpp, 0x517200) after extra_frame(): no locals
    kFrameFieldMembers = 4,            // Field_Frame after members(): no locals
    kFrameFieldObjects = 5,            // Field_Frame after objects(): no locals
    kFrameScriptedExtra = 6,           // Field_FrameScripted (field_3.cpp, 0x517240) after extra_frame(): no locals
    kFrameScriptedMembers = 7,         // Field_FrameScripted after members(): no locals
    kFrameScriptedObjects = 8,         // Field_FrameScripted after objects(): no locals
    kFrameObjectsIdle = 10,            // Field_ObjectsFrame (field_3.cpp, 0x517490) after idle(object): the counter n, 1 byte
    kFrameExtraIdle = 11,              // Party_ExtraFrame (event_cond.cpp, 0x57B7B0) after idle(object): the counter n, 1 byte
    kFrameObjectIdle = 12,             // Field_ObjectIdle (field_3.cpp, 0x517F30) after trigger(object): the object, 1 byte
    kFrameObjectTrigger = 13,          // Field_ObjectTrigger (field_7.cpp, 0x56D6B0) after the chapter's slot 1: the object, 1 byte
    kFrameBattleObjects = 15,          // BattleFrames (transition.cpp) after Field_ObjectsFrame: no locals
    kFrameMode5TurnSense = 16,         // GameMode5_TurnSense (transition.cpp, 0x495EA0) after BattleFrames: no locals
    kFrameMode5Turn = 17,              // GameMode5_Turn (0x495EC0) after BattleFrames: `turned`, 1 byte
    kFrameMode5ToPlaces = 18,          // GameMode5_ToPlaces (0x495F90) after BattleFrames: `placed`, 1 byte
    kFrameMode5Load = 19,              // GameMode5_Load (0x495FD0) after BattleFrames: no locals
    kFrameMode5Script = 20,            // GameMode5_Script (0x4960D0) after BattleFrames: `done`, 1 byte
    kFrameMode5Place = 21,             // GameMode5_Place (0x496130) after BattleFrames: no locals
    kFrameMode5Leave = 22,             // GameMode5_Leave (0x496150) after BattleFrames: `back`, 1 byte
    kFrameFieldFrame = 25,             // GameMode_Field (transition.cpp, 0x4959F0) after field_frame(): no locals
    kFrameFieldWait = 29,              // Field_WaitTransition (transition.cpp, 0x4967F0) after field_frame(): the site and `run`, 2 bytes
    kFrameShopOpen = 30,               // Shop_Open (transition.cpp, 0x4962A0) after its second field_frame(): no locals
    kLeafScena03GiveFlier = 102,       // L2: Scena03_GiveFlier (scena_03.cpp, 0x544AF0) after its sleep: no locals

    // Unit Y2d, the leader (yield-site-record.md 12). Frames 31 and 32 are
    // the members' callers in mode 8 (section 1.3), numbered after 1.4's 30.
    kFrameMembersLeader = 1,           // Field_MembersFrame (field_3.cpp, 0x517350) after leader(): no locals
    kFrameMode8Members = 31,           // GameMode8_Frame (fishing_panel.cpp, 0x52CF00) after Field_MembersFrame: no locals
    kFrameMode8EnterFrame = 32,        // GameMode8_Enter (transition.cpp, 0x496440) after GameMode8_Frame: no locals
    kLeafFishingS8Leave = 101,         // L1: FishingPanel_S8Leave (fishing_panel.cpp, 0x52A370) after its sleep: no locals
};

// A field object as a frame's byte of locals (frames 12, 13): its index among
// the 30 Sprite_Objects, or kObjectTagExtra + its index among the four
// Sprite_ObjectsExtra. Any other record - Field_PassageTrigger's record on its
// stack (frame 14, unit Y2d) - has no tag, and its caller marks nothing, so a
// yield below it is no path and sleeps at no site.
constexpr unsigned char kObjectTagExtra = 0x80;
// The tag of `object`; false for a record that is neither. (field_3.cpp)
bool ObjectTag(const unsigned char* object, unsigned char* tag);
// The object a tag names; a Fatal for a tag ObjectTag never gives. (field_3.cpp)
unsigned char* ObjectOfTag(unsigned char tag, const char* frame);

// The rests, each beside the function whose rest it is: the same function
// that function calls after its marked call, so one text is entered two ways.
void FrameScriptedAfterDispatch(const unsigned char* locals);   // field_3.cpp
void ModeDispatchAfterSlot0(const unsigned char* locals);       // field_7.cpp
void FieldAfterDispatch(const unsigned char* locals);           // transition.cpp
void Scena10Run4AfterSleep(const unsigned char* locals);        // scena_10_3.cpp
void Scena13Run1AfterSleep(const unsigned char* locals);        // scena_13_2.cpp
void Scena13Run4AfterSleep(const unsigned char* locals);        // scena_13_2.cpp
void Scena14Run3AfterSleep(const unsigned char* locals);        // scena_14_2.cpp
void Scena14Run7AfterSleep(const unsigned char* locals);        // scena_14_2.cpp
void Scena17Outro00AfterSleep(const unsigned char* locals);     // scena_17.cpp
void FieldFrameAfterExtra(const unsigned char* locals);         // field_3.cpp (Y2c)
void FieldFrameAfterMembers(const unsigned char* locals);       // field_3.cpp
void FieldFrameAfterObjects(const unsigned char* locals);       // field_3.cpp
void ScriptedAfterExtra(const unsigned char* locals);           // field_3.cpp
void ScriptedAfterMembers(const unsigned char* locals);         // field_3.cpp
void ScriptedAfterObjects(const unsigned char* locals);         // field_3.cpp
void ObjectsFrameAfterIdle(const unsigned char* locals);        // field_3.cpp
void ExtraFrameAfterIdle(const unsigned char* locals);          // event_cond.cpp
void ObjectIdleAfterTrigger(const unsigned char* locals);       // field_3.cpp
void ObjectTriggerAfterHook(const unsigned char* locals);       // field_7.cpp
void BattleFramesAfterObjects(const unsigned char* locals);     // transition.cpp
void Mode5TurnSenseAfterFrames(const unsigned char* locals);    // transition.cpp
void Mode5TurnAfterFrames(const unsigned char* locals);         // transition.cpp
void Mode5ToPlacesAfterFrames(const unsigned char* locals);     // transition.cpp
void Mode5LoadAfterFrames(const unsigned char* locals);         // transition.cpp
void Mode5ScriptAfterFrames(const unsigned char* locals);       // transition.cpp
void Mode5PlaceAfterFrames(const unsigned char* locals);        // transition.cpp
void Mode5LeaveAfterFrames(const unsigned char* locals);        // transition.cpp
void FieldAfterFrame(const unsigned char* locals);              // transition.cpp
void FieldWaitAfterFrame(const unsigned char* locals);          // transition.cpp
void ShopOpenAfterFrame(const unsigned char* locals);           // transition.cpp
void Scena03GiveFlierAfterSleep(const unsigned char* locals);   // scena_03.cpp
void MembersFrameAfterLeader(const unsigned char* locals);      // field_3.cpp (Y2d)
void Mode8FrameAfterMembers(const unsigned char* locals);       // fishing_panel.cpp
void Mode8EnterAfterFrame(const unsigned char* locals);         // transition.cpp
void FishingS8LeaveAfterSleep(const unsigned char* locals);     // fishing_panel.cpp

// The scene steps' outside (yield-site-record.md 9.1): a step is reached from
// Field_ModeDispatch through the chapter's slot 0 and its state and run
// dispatches, every one a tail call (no rest, no mark). Field_ModeDispatch is
// marked under GameMode_Field (mode 2) and under Field_FrameScripted (mode 4,
// whose GameMode4_Run calls it last). Its other callers - Menu_Frame (mode 3's
// step 1, and under GameMode3_Leave and the menu's waits), Scenario_Start -
// are not marked, so a list through them is no path and sleeps at no site:
// the owner's answer 3 (yield-site-record.md 6) leaves the menu's frames for
// a route that shows a run there.
inline constexpr Frame kFrameRows[] = {
    {kFrameFrameScriptedDispatch, "Field_FrameScripted after mode_dispatch()", &FrameScriptedAfterDispatch, 0, false, 1,
     {kFrameBody}},
    {kFrameModeDispatch, "Field_ModeDispatch after the chapter's slot 0", &ModeDispatchAfterSlot0, 0, false, 2,
     {kFrameFieldDispatch, kFrameFrameScriptedDispatch}},
    {kFrameFieldDispatch, "GameMode_Field after event_dispatch()", &FieldAfterDispatch, 0, false, 1, {kFrameBody}},
    {kLeafScena10Run4, "Scena10_Run4 step 0x15 after its sleep", &Scena10Run4AfterSleep, 0, true, 1, {kFrameModeDispatch}},
    {kLeafScena13Run1, "Scena13_Run1 step 2 after its sleep", &Scena13Run1AfterSleep, 0, true, 1, {kFrameModeDispatch}},
    {kLeafScena13Run4, "Scena13_Run4 step 0x1C after its sleep", &Scena13Run4AfterSleep, 0, true, 1, {kFrameModeDispatch}},
    {kLeafScena14Run3, "Scena14_Run3 step 9 after its sleep", &Scena14Run3AfterSleep, 0, true, 1, {kFrameModeDispatch}},
    {kLeafScena14Run7, "Scena14_Run7 step 0x15 after its sleep", &Scena14Run7AfterSleep, 0, true, 1, {kFrameModeDispatch}},
    {kLeafScena17Outro00, "Scena17_Outro00 after its sleep", &Scena17Outro00AfterSleep, 0, true, 1, {kFrameModeDispatch}},

    // Unit Y2c, the objects (yield-site-record.md 10). The leaf L2 is reached
    // from Field_ObjectTrigger through the chapter's slot 1 and the chapter's
    // object table (Scena03_ObjectHook), both calls last; Field_ObjectTrigger
    // from Field_ObjectIdle, which the two object loops call; the loops from
    // Field_Frame, Field_FrameScripted and BattleFrames. Field_Frame's callers
    // with work after it are GameMode_Field (25), a field wait (29) and
    // Shop_Open's second call (30); the rest call it last (Shop_Open's first
    // call, Shop_Close, Mode9LeaveAfterWait), so its frames stand under the body
    // too. Field_FrameScripted, BattleFrames' mode-5 steps, the field waits and
    // Shop_Open are reached from the body by calls that are last. Frames 4 and
    // 7 (the members' edges) hold unit Y2d's frame 1.
    {kFrameFieldExtra, "Field_Frame after extra_frame()", &FieldFrameAfterExtra, 0, false, 4,
     {kFrameBody, kFrameFieldFrame, kFrameFieldWait, kFrameShopOpen}},
    {kFrameFieldMembers, "Field_Frame after members()", &FieldFrameAfterMembers, 0, false, 4,
     {kFrameBody, kFrameFieldFrame, kFrameFieldWait, kFrameShopOpen}},
    {kFrameFieldObjects, "Field_Frame after objects()", &FieldFrameAfterObjects, 0, false, 4,
     {kFrameBody, kFrameFieldFrame, kFrameFieldWait, kFrameShopOpen}},
    {kFrameScriptedExtra, "Field_FrameScripted after extra_frame()", &ScriptedAfterExtra, 0, false, 1, {kFrameBody}},
    {kFrameScriptedMembers, "Field_FrameScripted after members()", &ScriptedAfterMembers, 0, false, 1, {kFrameBody}},
    {kFrameScriptedObjects, "Field_FrameScripted after objects()", &ScriptedAfterObjects, 0, false, 1, {kFrameBody}},
    {kFrameObjectsIdle, "Field_ObjectsFrame after idle(object)", &ObjectsFrameAfterIdle, 1, false, 3,
     {kFrameFieldObjects, kFrameScriptedObjects, kFrameBattleObjects}},
    {kFrameExtraIdle, "Party_ExtraFrame after idle(object)", &ExtraFrameAfterIdle, 1, false, 2,
     {kFrameFieldExtra, kFrameScriptedExtra}},
    {kFrameObjectIdle, "Field_ObjectIdle after trigger(object)", &ObjectIdleAfterTrigger, 1, false, 2,
     {kFrameObjectsIdle, kFrameExtraIdle}},
    {kFrameObjectTrigger, "Field_ObjectTrigger after the chapter's slot 1", &ObjectTriggerAfterHook, 1, false, 1,
     {kFrameObjectIdle}},
    {kFrameBattleObjects, "BattleFrames after Field_ObjectsFrame", &BattleFramesAfterObjects, 0, false, 7,
     {kFrameMode5TurnSense, kFrameMode5Turn, kFrameMode5ToPlaces, kFrameMode5Load, kFrameMode5Script, kFrameMode5Place,
      kFrameMode5Leave}},
    {kFrameMode5TurnSense, "GameMode5_TurnSense after BattleFrames", &Mode5TurnSenseAfterFrames, 0, false, 1, {kFrameBody}},
    {kFrameMode5Turn, "GameMode5_Turn after BattleFrames", &Mode5TurnAfterFrames, 1, false, 1, {kFrameBody}},
    {kFrameMode5ToPlaces, "GameMode5_ToPlaces after BattleFrames", &Mode5ToPlacesAfterFrames, 1, false, 1, {kFrameBody}},
    {kFrameMode5Load, "GameMode5_Load after BattleFrames", &Mode5LoadAfterFrames, 0, false, 1, {kFrameBody}},
    {kFrameMode5Script, "GameMode5_Script after BattleFrames", &Mode5ScriptAfterFrames, 1, false, 1, {kFrameBody}},
    {kFrameMode5Place, "GameMode5_Place after BattleFrames", &Mode5PlaceAfterFrames, 0, false, 1, {kFrameBody}},
    {kFrameMode5Leave, "GameMode5_Leave after BattleFrames", &Mode5LeaveAfterFrames, 1, false, 1, {kFrameBody}},
    {kFrameFieldFrame, "GameMode_Field after field_frame()", &FieldAfterFrame, 0, false, 1, {kFrameBody}},
    {kFrameFieldWait, "Field_WaitTransition after field_frame()", &FieldWaitAfterFrame, 2, false, 1, {kFrameBody}},
    {kFrameShopOpen, "Shop_Open after its second field_frame()", &ShopOpenAfterFrame, 0, false, 1, {kFrameBody}},
    {kLeafScena03GiveFlier, "Scena03_GiveFlier after its sleep", &Scena03GiveFlierAfterSleep, 0, true, 1, {kFrameObjectTrigger}},

    // Unit Y2d, the leader (yield-site-record.md 12). The leaf L1 is the
    // fishing panel's stage 8, reached from Field_LeaderFrame through the
    // leader's state 9 (FishingPanel_Run), the panel's stage and its step,
    // every one a call that is last; Field_LeaderFrame is Field_MembersFrame's
    // leader(). Field_MembersFrame is marked under Field_Frame (4),
    // Field_FrameScripted (7) and GameMode8_Frame (31); its other callers -
    // Mode11_FieldFrame, Party_PlacesByList, Area_Enter - are not, so a list
    // through them has frame 1 under no frame its row lists and is no path.
    // GameMode8_Frame is mode 8's step 1, reached from the body by a call that
    // is last, and step 0's (GameMode8_Enter) call to it, which has work after
    // it: frame 32. Field_PartyFirstFrame (frame 2) and Field_PassageTrigger
    // (frame 14) are not built: a yield below either has no frame 1 or 13
    // directly outside its leaf, and is no path.
    {kFrameMembersLeader, "Field_MembersFrame after leader()", &MembersFrameAfterLeader, 0, false, 3,
     {kFrameFieldMembers, kFrameScriptedMembers, kFrameMode8Members}},
    {kFrameMode8Members, "GameMode8_Frame after Field_MembersFrame", &Mode8FrameAfterMembers, 0, false, 2,
     {kFrameBody, kFrameMode8EnterFrame}},
    {kFrameMode8EnterFrame, "GameMode8_Enter after GameMode8_Frame", &Mode8EnterAfterFrame, 0, false, 1, {kFrameBody}},
    {kLeafFishingS8Leave, "FishingPanel_S8Leave after its sleep", &FishingS8LeaveAfterSleep, 0, true, 1, {kFrameMembersLeader}},
};

// The frames this build lists (Y2a built the record and its walker; each unit
// adds its rows with the calls they mark, docs/yield-site-record.md 5). A list
// with a frame not here is no path: the yield sleeps at no site, and a file
// at site 27 that names one is refused.
inline constexpr FrameTable kFrames{kFrameRows, sizeof kFrameRows / sizeof kFrameRows[0]};

struct FrameMark {
    std::uint8_t id = 0;
    std::uint8_t bytes = 0;
    unsigned char locals[kFrameLocalsMax] = {};
};

// One task's marks, outermost first. Its depth is Task_FrameDepth (below).
struct FrameStack {
    FrameMark marks[kMarksMax];
    bool unknown = false;   // after an exact load: the marks are not the restored stack's
};
inline FrameStack g_frames[kTasks];

// A list of `depth` marks (outermost first; marks[0] must be kFrameBody)
// packed into kLocalsMax bytes. False - nothing written - when the marks are
// not a path by `table` or do not fit. A mark whose locals are not its row's
// size is a Fatal: a caller's error, not a place.
bool FramesPack(const FrameTable& table, const FrameMark* marks, unsigned depth, unsigned char* packed);
// Whether a packed list is one `table` can resume: the size, the count, every
// id a row, a leaf innermost and nowhere else, each frame's outside allowed,
// the outermost under kFrameBody, the bytes after the list 0.
bool FramesCheck(const FrameTable& table, const unsigned char* packed, std::uint32_t bytes, const char** why);
// kSiteFrames' check (Site::check): FramesCheck against kFrames.
bool FramesSiteCheck(const unsigned char* locals, std::uint32_t bytes, const char** why);
// A checked list into `stack` under kFrameBody, then each frame popped and
// its rest called, innermost first; `depth` is the stack's depth byte. Ends
// with the stack empty. A Fatal if the list does not check, or a rest returns
// with other marks than it was entered with.
void FramesWalk(const FrameTable& table, const unsigned char* packed, FrameStack* stack, unsigned char* depth);
// After an exact load (snapshot.cpp): every task's marks unknown.
void FramesUnknown();
// The self-test of the four above on a table of its own (snapshot.cpp's
// BOF3X_SELFTEST calls it). Null, or what failed.
const char* FramesSelfTest();

// A frame's mark, around the call: the running task's stack one deeper while
// it lives. A Task_CurrentOffset that is no record's (a fuzz) marks nothing.
class FrameAt {
public:
    explicit FrameAt(std::uint8_t id, const void* locals = nullptr, std::uint32_t bytes = 0);
    ~FrameAt();
    FrameAt(const FrameAt&) = delete;
    FrameAt& operator=(const FrameAt&) = delete;

private:
    unsigned char* depth_ = nullptr;   // the running task's depth byte, or null
    unsigned char at_ = 0;             // this mark's place: the depth it found
};
// Field_Task's loop around its handler call: the stack is this mark alone,
// whatever it held, and known again.
class FrameBody {
public:
    FrameBody();
    ~FrameBody();
    FrameBody(const FrameBody&) = delete;
    FrameBody& operator=(const FrameBody&) = delete;

private:
    unsigned char* depth_ = nullptr;
};

// The site list (item 3 above).
inline constexpr Site kSites[] = {
    {0, "no site", nullptr, 0},
    {kSiteFieldTask, "Field_Task", &ResumeFieldTask, 0},
    {kSiteTitleTaskRun, "TitleTask_Run", &ResumeTitleTaskRun, 0},
    {kSiteTitleTask, "Title_Task", &ResumeTitleTask, 0},
    {kSiteFadeSub, "Transition_FadeSub", &ResumeFadeSub, sizeof(FadeLocals)},
    {kSiteFadeAdd, "Transition_FadeAdd", &ResumeFadeAdd, sizeof(FadeLocals)},
    {kSiteSwingOut, "SwingOut", &ResumeSwingOut, sizeof(SwingOutLocals)},
    {kSiteSwingInOpen, "SwingIn (opening)", &ResumeSwingInOpen, sizeof(SwingInOpenLocals)},
    {kSiteSwingInTurn, "SwingIn (turn)", &ResumeSwingInTurn, sizeof(SwingInTurnLocals)},
    {kSiteWaitEnter, "Field_WaitTransition (GameMode_Enter)", &ResumeWaitEnter, sizeof(WaitLocals)},
    {kSiteWaitToMenu, "Field_WaitTransition (GameMode_Field, to the menu)", &ResumeWaitToMenu, sizeof(WaitLocals)},
    {kSiteWaitArea, "Field_WaitTransition (GameMode_Field, the area change)", &ResumeWaitArea, sizeof(WaitLocals)},
    {kSiteWaitMenuBack, "Field_WaitTransition (GameMode3_Leave)", &ResumeWaitMenuBack, sizeof(WaitLocals)},
    {kSiteMenuWaitOpen, "Menu_WaitTransition (GameMode3_Enter)", &ResumeMenuWaitOpen, sizeof(WaitLocals)},
    {kSiteMenuWaitClose, "Menu_WaitTransition (GameMode3_Leave)", &ResumeMenuWaitClose, sizeof(WaitLocals)},
    {kSiteMenuLeaveSleep, "GameMode3_Leave (its sleep)", &ResumeMenuLeaveSleep, 0},
    {kSiteWaitWordMode9Enter, "WaitWord (MenuModeEnter, GameMode9_Enter)", &ResumeWaitWordMode9Enter, 0},
    {kSiteWaitWordMode10Enter, "WaitWord (MenuModeEnter, GameMode10_Enter)", &ResumeWaitWordMode10Enter, 0},
    {kSiteWaitWordMode8Leave, "WaitWord (GameMode8_Leave)", &ResumeWaitWordMode8Leave, 0},
    {kSiteWaitWordMode9Leave, "WaitWord (GameMode9_Leave)", &ResumeWaitWordMode9Leave, 0},
    {kSiteMenuModeSleep1Mode9, "MenuModeEnter (GameMode9_Enter, the first sleep)", &ResumeMenuModeSleep1Mode9, 0},
    {kSiteMenuModeSleep2Mode9, "MenuModeEnter (GameMode9_Enter, the second sleep)", &ResumeMenuModeSleep2Mode9, 0},
    {kSiteMenuModeSleep1Mode10, "MenuModeEnter (GameMode10_Enter, the first sleep)", &ResumeMenuModeSleep1Mode10, 0},
    {kSiteMenuModeSleep2Mode10, "MenuModeEnter (GameMode10_Enter, the second sleep)", &ResumeMenuModeSleep2Mode10, 0},
    {kSiteMode9LeaveSleep1, "GameMode9_Leave (the first sleep)", &ResumeMode9LeaveSleep1, 0},
    {kSiteMode9LeaveSleep2, "GameMode9_Leave (the second sleep)", &ResumeMode9LeaveSleep2, 0},
    {kSiteKind20, "Transition_Kind20", &ResumeKind20, sizeof(Kind20Locals)},
    {kSiteFrames, "a frame list (Field_Task)", &ResumeFrames, kLocalsMax, &FramesSiteCheck},
    {kSiteScena17EndTask, "Scena17_EndTask", &ResumeScena17EndTask, 0},
};

// The sleep a body yields through: its own callee table's (the fuzz hands a
// body a recorder there), Task_Sleep in the game.
using SleepFn = void (__cdecl*)(int);

// The site of `id`, or null: id 0 and an id this build does not list.
inline const Site* FindSite(std::uint32_t id) {
    if (id == 0) return nullptr;
    for (const Site& s : kSites)
        if (s.id == id && s.resume) return &s;
    return nullptr;
}

}  // namespace bof3::task_yield

// task.cpp (item 1). `sleep` is the body's own Task_Sleep callee, so that a
// fuzz that records the body's calls sees the same sleep. The entry is the
// running task's (Task_CurrentOffset), written before the sleep and cleared
// when it returns. A Task_CurrentOffset that is not one of the four records'
// offsets (only a fuzz has one: the game's walk writes 0, 0x20, 0x40, 0x60)
// writes no entry, so such a yield is at no site.
void Task_YieldAt(std::uint32_t site, int frames, const void* locals, std::uint32_t bytes, bof3::task_yield::SleepFn sleep);
// A resume entry's first step (item 4): the running task's entry must hold
// `site` with exactly `bytes` of locals; they are copied to `locals` and the
// entry cleared. Anything else is a Fatal: a resume entry entered at another
// site's place.
void Task_YieldResume(std::uint32_t site, void* locals, std::uint32_t bytes);

// --- the frame list (unit Y2a) -----------------------------------------------
// The depth of each task's marks, by its record's offset (0, 0x20, 0x40,
// 0x60): a byte the switch can clear with one store (Task_Restart).
extern "C" unsigned char Task_FrameDepth[bof3::task_yield::kTasks * 0x20];
// A leaf's yield: its own frame marked, then - if the running task's marks are
// a path by kFrames and fit - Task_YieldAt(kSiteFrames) with the packed list;
// otherwise `sleep(frames)` at no site. `leaf` must be a leaf row of kFrames
// with `bytes` of locals (a Fatal otherwise) once kFrames lists it; a leaf no
// row lists sleeps at no site.
void Task_YieldFrames(std::uint8_t leaf, const void* locals, std::uint32_t bytes, int frames, bof3::task_yield::SleepFn sleep);
// kSiteFrames' resume entry up to the task body: Task_YieldResume, then
// FramesWalk on the running task's stack with kFrames. The caller (task 0's
// ResumeFrames) goes on with Field_Task's pass end and its loop.
void Task_ResumeFrames();

