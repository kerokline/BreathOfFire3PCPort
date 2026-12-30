// The raw addresses rest_4a.cpp and its fuzz read that symbols.toml does not
// name - each a load-bearing constant (CLAUDE.md rule 3). docs/rest_4a.md.
//
// Callees by address (owned by a group of this round's wave four; ours, named
// by symbol below, the value unchanged: round fourteen's rebinding,
// docs/round-14-cleanup.md):
//   0x45E6B0  R4D's: () -> al, the count of the 60 community records whose
//             byte +0 is not 0 (read 2026-10-05 for its answer only: al from
//             0, one per record; the rest of eax is the caller's).
// Everything else the group calls is ours, by name, or Capcom's C runtime
// (Rand, Crt_sprintf). The constants below are cells and the image's
// read-only tables, read in place (never copied).
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

namespace rest_4a::at {

using U = std::uint32_t;

// --- callees ours, by address (through the harness) ----------------------------
constexpr ::bof3::image::CodeVa kCommuCount{bof3::addr::CommuName_CountSlots};      // R4D's: unsigned char(void), the records in use

// --- the battle (Battle_* of this group) ----------------------------------------
constexpr ::bof3::image::Va kBattleFlags{0x904AA8};       // dword: bit 14 the auto-target check's switch
constexpr ::bof3::image::Va kAutoMode{0x904B35};          // u8: the auto-target mode (4: by the enemy's ability)
constexpr ::bof3::image::Va kTarget{0x904B44};            // u8: the target the checks store
// kForcedActor: now Battle_ForcedTarget (symbols.toml). u8: the actor the auto-target check compares
// kPartyPick: now Battle_PartyStanding (symbols.toml). u8: 1 keeps a member's pick off the party
// kMemberAction: now Party_Members_addr + 0x126 (symbols.toml). Party_Members + 0x126 (u16): a member's action
// kMemberMode: now Party_Members_addr + 0x125 (symbols.toml). Party_Members + 0x125 (u8): a member's auto mode
// kMemberOdds: now Party_Members[0].count_4000 (symbols.toml). Party_Members + 0x142 (s8): the odds of a party pick, by 20
constexpr U kMemberStride = 0x14C;
constexpr ::bof3::image::Va kEnemyIntel{0x93BA1A};        // enemy record + 0xBA (u16), records from 0x93B960, 0x128 apart:
                                           // BattleEnemy::intel (named kEnemyHp until 2026-10-20; IDEAS I49)
constexpr ::bof3::image::Va kEnemyStatus{0x93B9F2};       // enemy record + 0x92 (u8): bit 5
constexpr ::bof3::image::Va kEnemyFlags{0x93BA74};        // enemy record + 0x114 (dword): bit 14
constexpr ::bof3::image::Va kEnemyAbility{0x93BA66};      // enemy record + 0x106 (u16): the ability
constexpr U kEnemyStride = 0x128;
constexpr ::bof3::image::Va kAbilityFlags{0x65C4D8};      // NameTable_Abilities: 24-byte records, byte +0 the flags (image .data)
constexpr U kAbilityStride = 24;

// --- the field slots (Field_RunSlot) ---------------------------------------------
constexpr ::bof3::image::Va kSlotDivisors{0x6528E4};      // u8 by object +0x28: the frames a CLUT row holds (image .data)
constexpr ::bof3::image::Va kSlotSteps{0x6528EC};         // u8 by object +0x28: the columns a frame steps (image .data)

// --- the community's simulation (CommuSim_*) -------------------------------------
// kClock: now Game_BattleCount (symbols.toml). dword: the clock the simulation compares (GameMode_Field counts it on Field_Request 3)
// kClockA: now Commu_ClearBuildBattles (symbols.toml). dword: cleared at the first entry, not read here
// kStampGrow: now Rest4a_StampGrow (symbols.toml). dword: the clock at the last growth
// kStampShrink: now Rest4a_StampShrink (symbols.toml). dword: the clock at the last shrink
// kStampMood: now Rest4a_StampMood (symbols.toml). dword: the clock at the last mood update
// kStampLevelLit: now Rest4a_StampLevelLit (symbols.toml). dword: the clock at the last kind-4 level (lit buildings)
// kStampLevelDark: now Rest4a_StampLevelDark (symbols.toml). dword: the clock at the last kind-4 level (dark buildings)
constexpr ::bof3::image::Va kAreaSeen{0x9046C8};          // u16: the highest area the queue has seen
constexpr ::bof3::image::Va kMood{0x9046CA};              // s8: 0..99
constexpr ::bof3::image::Va kLevelDark{0x9046CB};         // u8: below 10
constexpr ::bof3::image::Va kLevelLit{0x9046CC};          // u8: below 7
// kSumA: now FieldE2_BiasA (symbols.toml). u8: kind 0xA's sum
// kSumB: now FieldE2_BiasB (symbols.toml). u8: kind 0xB's sum
// kRecords: now Community_Records (symbols.toml). 60 records of 8: +0 in use, +1 building (1-based) or a kind, +2, +3, +4 a clock stamp
constexpr ::bof3::image::Va kRecordsEnd{0x9048B0};
constexpr unsigned kRecordCount = 60;
constexpr ::bof3::image::Va kBuildings{0x9048B0};         // 8 records of 8: +0 the kind, +1, +2, +3 a level, +4 a clock stamp
constexpr unsigned kBuildingCount = 8;
constexpr ::bof3::image::Va kRecordCopies{0x9048F0};      // 60 x 5 bytes copied from kRecordTraits at a spawn
constexpr ::bof3::image::Va kSpawnCount{0x904A90};        // u8: kSpawned's count
constexpr ::bof3::image::Va kSpawned{0x904F00};           // u8 list: the records spawned
// kRemovedCount: now Commu_LostCount (symbols.toml). u8: kRemoved's count
constexpr ::bof3::image::Va kRemoved{0x9039C0};           // u8 list: the records removed (bit 7: removed at a kind-9 roll)
constexpr ::bof3::image::Va kEventCount{0x937F80};        // u8: kEvents' count
constexpr ::bof3::image::Va kEvents{0x904CA0};            // 2-byte events (kind, record)
// kPrevArea: now Area_Previous (symbols.toml). u16: the area the field came from
constexpr ::bof3::image::Va kAreaKinds{0x652850};         // u8 by area number (0x652900 - 0xB0): kinds 4 and 5 queue an event (image .data)
constexpr ::bof3::image::Va kLevelLitCosts{0x65290C};     // u16 by kLevelLit (image .data)
constexpr ::bof3::image::Va kLevelDarkNeeds{0x65291B};    // u8 by kLevelDark: the kLevelLit it needs (image .data)
constexpr ::bof3::image::Va kPriceTiers{0x652928};        // 8 records of 6: u16 price bound, u16 clock span, u16 odds (image .data)
constexpr ::bof3::image::Va kPriceTiersEnd{0x652958};
constexpr ::bof3::image::Va kKindBCaps{0x652958};         // u8 by kLevelLit: kind 0xB's cap (image .data)
constexpr ::bof3::image::Va kObjectPlaces{0x652960};      // 3 bytes by object: x, z, a flag (image .data)
constexpr ::bof3::image::Va kResidentPlaces{0x65299C};    // 3 bytes by (count + building * 3): x, z, facing (image .data)
constexpr ::bof3::image::Va kBanks{0x6528F4};             // u16 by (record % 6): the animation bank (image .data)
constexpr ::bof3::image::Va kRecordTraits{0x653200};      // 60 records of 0x14 (image .data); +0x10..+0x13 read by the ticks
constexpr unsigned kTraitStride = 0x14;
constexpr ::bof3::image::Va kConsumables{0x656B38};       // NameTable_Consumables + 0x10: 22-byte records (byte +0, u16 +4)
constexpr ::bof3::image::Va kWeapons{0x657461};           // NameTable_Weapons + 0x11: 28-byte records (byte +0, u16 +9)
constexpr ::bof3::image::Va kArmour{0x657D79};            // NameTable_Armour + 0x11: 26-byte records (byte +0, u16 +7)
constexpr ::bof3::image::Va kAccessories{0x658461};       // NameTable_Accessories + 0x11: 24-byte records (byte +0, u16 +5)
constexpr ::bof3::image::Va kResidentCounts{0x675F58};    // u8 by building: the residents placed so far (.data, written)
constexpr ::bof3::image::Va kOfferWords{0x675F60};        // 3 x 3 u16 (.data, written)
constexpr ::bof3::image::Va kOfferWordsEnd{0x675F72};
// kSpriteBase: now Sprite_Objects (symbols.toml). Sprite_Objects
constexpr U kSpriteStride = 0xA4;
// kSpritePose: now Sprite_Objects[0].trigger_word (symbols.toml). Sprite_Objects + 0x88 (u16)
// kSpriteKind: now Sprite_Objects[0].type (symbols.toml). Sprite_Objects + 6
constexpr ::bof3::image::Va kSpriteHold{0x7DEF04};        // Sprite_Objects + 0x84
// kStoryFlags: now Cond_Flags[0xa0] (symbols.toml). the story flag row Flags_* are handed

// --- the object triggers (Field_ObjectTriggers 1..11 and 61) ---------------------
// kTailKind: now FieldTail_Kind (symbols.toml). u8: the tail kind the event engine runs next
// kTailSub: now FieldTail_Arg (symbols.toml). u8: its sub-kind
// kTriggerObject: now Rest4d_Pointer (symbols.toml). dword: the object the trigger ran for
constexpr ::bof3::image::Va kShopRecords{0x658930};       // Shop_Records: 23-byte records (.data, written)
constexpr U kShopStride = 23;
constexpr ::bof3::image::Va kBuildingLevels{0x9048AB};    // kBuildings - 8 + 3: +3 of building (b - 1)
constexpr ::bof3::image::Va kNumberFormat{0x5E10C0};      // Area08_MessageFormat (image .data)
constexpr ::bof3::image::Va kTextRow0{0x904CE0};          // Text_Records rows 0..3
constexpr ::bof3::image::Va kTextRow1{0x904D00};
constexpr ::bof3::image::Va kTextRow2{0x904D20};
constexpr ::bof3::image::Va kTextRow3{0x904D40};
constexpr ::bof3::image::Va kCountA{0x9040C8};            // u8
// kCountB: now MapFieldObjects_ClockMinutes (symbols.toml). u8
// kCountC: now Tally_ZennyGained (symbols.toml). dword
// kCountD: now Tally_PassagesTaken (symbols.toml). dword
// kCountE: now Tally_ContentsTaken (symbols.toml). dword
// kCountF: now Tally_FishingSessions (symbols.toml). dword

}  // namespace rest_4a::at
