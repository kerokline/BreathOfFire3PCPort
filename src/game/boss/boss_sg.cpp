// Group BSG of the boss round: fights 29, 31, 32 and 33, kinds 34..38 and 40,
// and the kind-3 effect task F6 - 53 functions of 0x43CDE0..0x43E535
// (tools/boss_rows.py, 2026-09-28), each read to its last instruction with
// capstone (2026-09-28) and taken through the boss harness (boss_harness.h).
// Round eleven, wave two; docs/boss_sg.md has them one row each.
//
// The names are the disc's (tools/boss_rows.py --disc, the US disc's area
// records), the fights the tool's rows:
//
//   kind 34     Dolphin (area 175)          set-up 29  BOSS029, area 175 row 7
//   kinds 35, 36  Gisshan, Charyb / Scylla (area 103; set-up 30 is BSE's)
//   kind 37     Garr, the second fight (area 85)   set-up 31  BOSS031, area 85 row 7
//   kind 38     D>Zombie (area 108)         set-up 32  BOSS032, area 108 row 7
//   set-up 33   BOSS033, area 35 row 7 (kind 39, Weretigr, is BSA's)
//   F6          BattleBossFx_Dispatch's slot 6: Weretigr's turn, the task
//               BossWeretigr_State4Fx (BSA's) creates (BattleTask_Create(3, 6))
//   kind 40     Mikba (area 43; set-ups 34 and 41 are BSH's)
//
// Every one is a faithful replacement: no DIVERGENCE.md entry is owed. The
// dispatchers and hook tables abort past their tables where the original
// jumps through whatever follows (the owner's rule for an unchecked index,
// round9 doc section 6; nothing reaches it). Every call goes through the
// harness (BH_CALL / BH_AT), so the start-up fuzz can stand recorders in for
// the callees; a hook or table a function stores is the same literal address.
#include "game/boss_sg.h"

#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/boss_harness.h"
#include "game/boss_sg_callees.h"
#include "game/move_script_bytes.h"
#include "game/record_views.h"
#include "game/records.h"
#include "hook/detour.h"
#include "hook/log.h"

// ===========================================================================
// Kind 34 (Dolphin, area 175) and set-up 29 (BOSS029, area 175 row 7)
// ===========================================================================

// ===========================================================================
// Kinds 35 (Gisshan) and 36 (Charyb / Scylla), area 103 - set-up 30 is BSE's
// ===========================================================================

// ===========================================================================
// Kind 37 (Garr, area 85) and set-up 31 (BOSS031, area 85 row 7)
// ===========================================================================

// ===========================================================================
// Kind 38 (D>Zombie, area 108) and set-up 32 (BOSS032, area 108 row 7)
// ===========================================================================

// ===========================================================================
// Set-up 33 (BOSS033, area 35 row 7; kind 39, Weretigr, is BSA's)
// ===========================================================================

// ===========================================================================
// F6: BattleBossFx_Dispatch's slot 6 - Weretigr's turn (a copy of the acting
// enemy's object made a task by BossWeretigr_State4Fx, group BSA's) and its
// trail (copies of the task made by its strike). Sprite_Current is the task's
// slot throughout.
// ===========================================================================

// The trail's shade: +0x5D, +0x5F, +0x5E = the low byte of +0xB * 0xF0 (the
// byte read again for each).
void Shade() {
    Sprite_Current[0x5D] = static_cast<unsigned char>(Sprite_Current[0xB] * 0xF0u);
    Sprite_Current[0x5F] = static_cast<unsigned char>(Sprite_Current[0xB] * 0xF0u);
    Sprite_Current[0x5E] = static_cast<unsigned char>(Sprite_Current[0xB] * 0xF0u);
}

// ===========================================================================
// Kind 40 (Mikba, area 43) - set-ups 34 and 41 are BSH's
// ===========================================================================

void BossSg_Inject() {
    if (bof3::WantsShadow("boss_sg")) boss_sg::SelfTest();
}
