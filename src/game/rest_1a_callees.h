// Group R1A's addresses (round fourteen, wave one): the .data state tables its
// dispatchers jump through and the cells its functions read by address. Every
// callee of the group is ours already (R0A's helpers among them, called by
// name through game/rest_0a.h) or Capcom's named Rand, so there is no raw
// callee here: these are data. docs/rest_1a.md.
//
// Each table is a run of code pointers read in place, the index unchecked
// (`jmp [table + index * 4]`); its count is the run up to the next table's
// start, read by hand (docs/rest_1a.md section 2). The tables lie back to back
// from 0x65F9A4 to 0x65FAC8, so an index past one reaches the next.
#pragma once

#include <cstdint>
#include "bof3/symbols.gen.h"

namespace rest_1a::at {

// Member_States 0x65F960's entry 8 (Member_JumpState) jumps through this by +2:
// Field_JumpBegin, Field_JumpOut, Member_JumpAir, Field_JumpIn.
// kMemberJumpSteps: now Member_JumpSteps (symbols.toml). 4
// Party set 0 (Field_IdleActions[0], Field_ActionBySet[0]).
// kIdleAction0Member0States: now PartyIdleAction0_Member0States (symbols.toml). 3, by +2
// kAction0Member0States: now PartyAction0_Member0States (symbols.toml). 3, by +2 (PartyAction0_Member0States)
// kIdleAction0Member1States: now PartyIdleAction0_Member1States (symbols.toml). 3, by +2
// kAction0Member1States: now PartyAction0_Member1States (symbols.toml). 2, by +2
// kIdleAction0Member2States: now PartyIdleAction0_Member2States (symbols.toml). 3, by +2
// kAction0Member2States: now PartyAction0_Member2States (symbols.toml). 2, by +2
// kIdleAction0Members: now PartyIdleAction0_Members (symbols.toml). 3, by u16 +0x2C
// kAction0Members: now PartyAction0_Members (symbols.toml). 3, by u16 +0x2C
// Party set 1.
// kIdleAction1Member0States: now PartyIdleAction1_Member0States (symbols.toml). 3
// kAction1Member0States: now PartyAction1_Member0States (symbols.toml). 3 (PartyAction1_Member0States)
// kIdleAction1Member1States: now PartyIdleAction1_Member1States (symbols.toml). 3
// kAction1Member1States: now PartyAction1_Member1States (symbols.toml). 2
// kIdleAction1Member2States: now PartyIdleAction1_Member2States (symbols.toml). 3
// kAction1Member2States: now PartyAction1_Member2States (symbols.toml). 3
// kIdleAction1Members: now PartyIdleAction1_Members (symbols.toml). 3, by u16 +0x2C
// kAction1Members: now PartyAction1_Members (symbols.toml). 3, by u16 +0x2C
// Party set 2 (its two by-member dispatchers, 0x51D710 and 0x51D730, are R1B's).
// kIdleAction2Member0States: now PartyIdleAction2_Member0States (symbols.toml). 3
// kAction2Member0States: now PartyAction2_Member0States (symbols.toml). 3 (PartyAction2_Member0States)
// kIdleAction2Member1States: now PartyIdleAction2_Member1States (symbols.toml). 3
// kAction2Member1States: now PartyAction2_Member1States (symbols.toml). 2
// kIdleAction2Member2States: now PartyIdleAction2_Member2States (symbols.toml). 3
// kAction2Member2States: now PartyAction2_Member2States (symbols.toml). 2
// kAction2Member2State0Steps: now PartyAction2_Member2State0Steps (symbols.toml). 5, by +3
// kAction2Member2State1Steps: now PartyAction2_Member2State1Steps (symbols.toml). 3, by +3
// Field_IdleActions: 19 entries by the party set 0x90412C & 0x7F (Member_IdleActionState's call).
// kIdleActions: now Field_IdleActions (symbols.toml).
constexpr unsigned kIdleActionCount = 19;

// Cells read by address.
// kPartySet: now AreaW0b_PartySet (symbols.toml). the loaded party set (& 0x7F)
// kLeaderKind: now Party_Members[0].char_id (symbols.toml). Party_Members +0x89 (the leader's)
// kLeaderState: now Party_Members[0].state (symbols.toml). Party_Members +1
// kLeaderStep: now Party_Members[0].step (symbols.toml). Party_Members +2
// kCondRow1: now Cond_Flags[8] (symbols.toml). Cond_Flags + 8: the flag row Flags_Test reads (bit 0x16)
constexpr ::bof3::image::Va kScriptFlags3{0x9039A3};    // Field_ScriptFlags + 1: the u16's high byte
inline auto& kScratchFlag = SharedScratch.b_00;  // SharedScratch's flag byte (MapView_SlopeAt's)
constexpr ::bof3::image::Va kSteps{0x6697B0};           // Field_DirectionSteps, 8 rows of two longs
// kSideStep3: now Field_DirectionSteps[6] (symbols.toml). its row 3, read by address
// kSideStep5: now Field_DirectionSteps[0xa] (symbols.toml). its row 5
constexpr ::bof3::image::Va kObjectFlags{0x7DEF00};     // Sprite_Objects + 0x80 (30 of 0xA4)
constexpr ::bof3::image::Va kExtraFlags{0x802080};      // Sprite_ObjectsExtra + 0x80 (4 of 0xA4)
constexpr std::uint32_t kObjectStride = 0xA4;
// kPalettes: now Gfx_ClutStripSource[0xf00] (symbols.toml). Sprite_LoadPalette's destination: + Sprite_Current +5 * 0x40
constexpr std::uint32_t kMemberStride = 0x14C;       // Party_Members's records

}  // namespace rest_1a::at
