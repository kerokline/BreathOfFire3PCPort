// Internal to boss_sh.cpp and boss_sh_fuzz.cpp: the cells the 46 functions of
// group BSH touch that symbols.toml has no name for, and the callees nobody
// owns, by raw address. docs/boss_sh.md.
//
// Raw-address callees (the round's rebinding pass names them):
//   0x446700  (unsigned char actor): 0x904AE2 -= 1, then the turn order
//             0x904ACC[0x904AE2] = the actor - the actor put at the front of
//             what is left of the round's order (engine code nobody owns; read
//             2026-09-28, 0x446700..0x44671A). Set-up 34's event hook, code 5.
//   0x437450  (unsigned sound): Sound_PlayEffect(sound) unless its low word is
//             0xFFFF - an enemy state's sound (read 2026-09-28,
//             0x437450..0x437461; boss_se_callees.h has the same).
//   0x4376A0  (): Sprite_Current +1 = 2, +2 = 0, Battle_ClearActorBit(+5),
//             0x939AD8's +0x110 &= ~0x200, +0x105 = 0 unless 0x904AA8 bit 6 -
//             the end of an enemy's action (read 2026-09-28, 0x4376A0..0x4376EF).
//   0x4376F0  (): with 0x939AD8's +0x90 bit 3 and Rand's bit 0, 0x904AA8 |=
//             0x80 and BattleTask_Create(0, 2) (read 2026-09-28,
//             0x4376F0..0x43771A).
//   0x446DE0 / 0x446E00  (): the end phase's steps 1 (the win) and 2 (the
//             harness's standard set).
// Stored, never called (a hook a set-up installs):
//   0x43E790  set-up 35's exit hook, shared with set-up 26 - group BSE's
//             BossHook_ExitTransition4 (ours; stored as the literal).
//   0x43EB60  BH's BossHook_EndPickWay (set-ups 41, 43, 47's end hook).
//   0x437CC0  BH's BareRet, 0x43C9F0 BH's BareRetZero.
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

// Rebound 2026-09-29 (round twelve group BE4, docs/battle_e4.md section 9): the constants here naming BE4's functions read
// bof3::addr::<Name>; the values are unchanged (the fuzz keys on them).
// Rebound 2026-09-28 (round eleven's cleanup, docs/round-11-cleanup.md item 2):
// every constant here whose target has a name in symbols.toml reads
// bof3::addr::<Name>. The values are unchanged - the fuzz keys on them.

namespace boss_sh {
namespace at {

using U = std::uint32_t;

// --- the battle's cells (0x904AA0..0x904BA0) ---------------------------------
constexpr ::bof3::image::Va kFlags{0x904AA8};            // u16: the round flags (bit 1 cleared by Gaist's hook, bit 2 the action's done flag, bit 15 read)
// kScript: now BossSe_Script (symbols.toml). u8: the fights' script bits (set-up 34: bit 0 the member put first, bit 1 the ability given)
constexpr ::bof3::image::Va kRoundSlot{0x904AE2};        // u8: the turn order's cursor (0x446700 decrements it)
// kBattleEnd: now Battle_EndFlags (symbols.toml). u8: bit 1 the win; bit 3 set by set-up 34's end hook
constexpr ::bof3::image::Va kActor{0x904B34};            // u8: the acting actor (0..2 a member, 3..10 an enemy)
constexpr ::bof3::image::Va kActKind{0x904B35};          // u8: the acting kind (battle_actions.md)
constexpr ::bof3::image::Va kAction{0x904B40};           // unsigned char *: the action record set-up 34's hook writes +1 and +2 of
constexpr ::bof3::image::Va kTarget{0x904B44};           // u8: the target
constexpr ::bof3::image::Va kWord80{0x904B80};           // u16: set to 0x40 beside the action record's +2 (its reader not read)

// --- the hooks -------------------------------------------------------------------
// kHookEnd: now BattleHook_End (symbols.toml). BattleHook_End
// kHookExit: now BattleHook_Exit (symbols.toml). BattleHook_Exit
// kHookEvent: now BattleHook_Event (symbols.toml). BattleHook_Event
constexpr ::bof3::image::CodeVa kExitTransition4{bof3::addr::BossHook_ExitTransition4};  // BossHook_ExitTransition4 (BSE's): set-up 35's exit hook

// --- set-up 34's member pick ------------------------------------------------------
// kPickId: now Character_IndexById[4] (symbols.toml). u8: the byte a member's +0x148 is compared with (written by scenario code)
// kPicked: now BossSh_Picked (symbols.toml). u8 (read once as a dword): the member whose +0x148 matched; only set-up 34 writes it
// kPartyTag: now Party_Members (symbols.toml). member 0's +0x148, Party_Members[0].char_index (stride 0x14C; Field_Members until stage C4)
// kParty: now Party_Members (symbols.toml). Party_Members
constexpr U kPartyStride = 0x14C;
// kPartyFlags91: now Party_Members_addr + 0x91 (symbols.toml). member 0's +0x91 (bit 0x20 read by set-up 34's event hook)

// --- the enemies (0x93B960 + n * 0x128) ---------------------------------------------
// kCurrentEnemy: now BattleE3_CurrentEnemy (symbols.toml). the enemy BattleEnemy_RunAll is running
// kEnemies: now Battle_Enemies (symbols.toml).
constexpr U kEnemyStride = 0x128;
// kEnemy0X: now BossSb_Enemy0Pose (symbols.toml). enemy 0's word +0x58 (set-up 34's exit copies it)
// kEnemy0Y: now Battle_Enemies[0].frame_word (symbols.toml). enemy 0's word +0x5A
constexpr ::bof3::image::Va kEnemyDataCount9{0x8C5652};  // the area's enemy data records' byte +0x8A (stride 0x8C): the count step 4 starts with

// --- the effect task slots (BattleTask_Create's) -----------------------------------
// kTasks: now BattleTask_Slots (symbols.toml).
constexpr U kTaskStride = 0x84;
constexpr unsigned kTaskCount = 48;

// --- the chapter -------------------------------------------------------------------
// kChapterStep: now MoveScript_PartyRecords[0x65] (symbols.toml). u8: the chapter run's step
constexpr ::bof3::image::Va kPoseSet{0x8C5D80};          // the frame set set-up 34's end hook poses the party from

// --- the kinds' byte tables stored as literals (+0xFC / +0xF8) -----------------------
// kMikbaAnims: now BossMikba_Anims (symbols.toml). kind 40's +0xFC bytes (group BSG's kind), kind 48 stores it too
// kMikbaSounds: now BossMikba_Sounds (symbols.toml). kind 40's +0xF8 words, kind 48 stores it too
constexpr ::bof3::image::Va kTorchAnims{0x675F0C};       // kind 42's +0xFC: 12 bytes of .data nothing in the exe writes (zeros)
// kTorchSounds: now BossTorch_Sounds (symbols.toml). kind 42's +0xF8: 0xFFFF words (no sound)

// --- the callees nobody owns ----------------------------------------------------------
constexpr ::bof3::image::CodeVa kOrderFront{bof3::addr::Battle_OrderPushFront};       // (actor)
constexpr ::bof3::image::CodeVa kEnemySound{bof3::addr::Sound_PlayEffectUnlessNone};       // (sound) (BE3's since round twelve: the same value)
constexpr ::bof3::image::CodeVa kEnemyActEnd{bof3::addr::EnemyOp_EndAction};      // () (BE3's since round twelve: the same value)
constexpr ::bof3::image::CodeVa kEnemyActChance{bof3::addr::EnemyOp_RollBit80Task};   // () (BE3's since round twelve: the same value)
constexpr ::bof3::image::CodeVa kEndWin{bof3::addr::BattleEnd_EnterStep1};           // () the end phase, step 1
constexpr ::bof3::image::CodeVa kEndOther{bof3::addr::BattleEnd_EnterStep2};         // () step 2

}  // namespace at
}  // namespace boss_sh
