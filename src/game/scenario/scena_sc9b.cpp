// Chapter 9's tail and chapter 10 of the scenario code, 0x557170..0x55C040
// (round ten group SC9b). docs/scena_sc9b.md.
//
// Chapter 9's tail (0x557170..0x558140), reached only through tables:
//   - eight Scena09_Objects entries (7..11, 13..15; group SC9a's table, read
//     there in place): a flag or a run started;
//   - vtable 0x6613E8 slot 2 Scena09_StepHook (x, z): by the area, the flags
//     and a rectangle of the position, a run started, al 1; else 0;
//   - slot 4 Scena09_CellHook (x, z): 0x56D800 over Scena09_Cells, then a
//     tail jump through Scena09_CellHooks to one of fourteen cell handlers,
//     each answering in al.
// Chapter 10 (0x558140..0x55C040), vtable 0x661510:
//   - slot 0 Scena10_Frame through Scena10_States (0 is 0x5646B0, group
//     SC13's; 1 Scena10_EnterArea; 2 Scena10_Run through Scena10_Runs);
//   - the runs, each a switch on the step byte 0x8034E5 whose cases wait on a
//     counter, the request byte, the wait word, a timer or an effect, do one
//     thing and set the next step;
//   - slot 1 Scena10_ObjectTrigger through Scena10_Objects (13; entries 11 and
//     12 are also Scena09_Objects 5 and 6); slots 2 and 3 the step and arrive
//     hooks;
//   - the helpers the runs call directly, and two handlers areas 75 and 86
//     name in their descriptors' tables (Scena10_PickupPose,
//     Scena10_PickupEffect).
//
// Every call goes through the harness (SH_CALL / SH_AT), so the start-up fuzz
// can stand recorders in for ours as for the originals' copies. The tables
// are read in place and their entries called directly, as Scena12_Frame
// does; the fuzz swaps them for recorders. No divergence: each function is a
// faithful replacement, except that a dispatcher whose index lies outside its
// table, or whose entry is 0, aborts where the original would jump through
// its neighbour or to address 0 - the project's rule for an index past a
// table (round nine, section 6).
#include "game/scena_sc9b.h"

#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/record_views.h"
#include "game/scena_sc9b_callees.h"
#include "game/scenario_harness.h"
#include "hook/detour.h"
#include "hook/log.h"

// Exported with C linkage (the symbols.gen.h prototypes); no tail calls, so a
// Fatal's stack shows the dispatcher.
#define SC9B_EXPORT extern "C" __attribute__((disable_tail_calls))

// ===========================================================================
// Chapter 9's tail: Scena09_Objects entries 7..11 and 13..15 (the entry's
// (object, bits) are not read)

// ===========================================================================
// Chapter 10: the vtable's slots, the state and run dispatchers

// ===========================================================================
// Chapter 10's runs (Scena10_Runs entries), each a switch on the step 0x8034E5

// ===========================================================================
// Chapter 10's helpers, called directly by its runs

// ===========================================================================
// Chapter 10's object handlers (Scena10_Objects entries)

// The object's pose set by objects 4, 6 and 7: +1 = 4, +0x84 = 2, +0x83 the
// pose, the word +0x8A 0.
void Pose(unsigned char* object, unsigned char pose) {
    object[1] = 4;
    object[0x84] = 2;
    object[0x83] = pose;
    *reinterpret_cast<std::uint16_t*>(object + 0x8A) = 0;
}

// ===========================================================================
// The handlers areas 75 and 86 name (their descriptors' +0x34 / +0x3C tables)

// ===========================================================================
// Chapter 10's hooks

void ScenaSc9b_Inject() {
    if (bof3::WantsShadow("scena_sc9b")) scena_sc9b::SelfTest();
}
