// Internal to scena_sc12.cpp and scena_sc12_fuzz.cpp: the cells chapter 12's
// first block (0x55E4E0..0x561DB0, group SC12 of round ten) reads and writes,
// its tables, and the raw addresses of the callees it reaches that nobody owns
// yet. docs/scena_sc12.md.
//
// Calls into code this group does not own, by raw address (SH_AT)
// (Scenario_CallB 0x5341C0, named by SCH and not taken, is called by name):
//   0x533E50  a pass over the 8 records at 0x903A70 (stride 0xA4) and the
//             party (0x929EC0 members from 0x802DC0) - engine, nobody's
//   0x532ED0  (x, z, kind): x and z to 0x903780 / 0x903784, a byte of the
//             table 0x64DDEC by kind to 0x904AAC, then a walk of the party -
//             engine, nobody's
//   0x56D6F0  0x8034E1 |= 0x80 (two instructions) - engine, nobody's
//   0x56D800  (records, count, a, b): the index of the first of `count`
//             5-byte records matching Game_AreaNumber and the cell (a, b), or
//             0xFF - engine, nobody's (the cell-hook search)
//   0x4410B0  (kind): a battle start's bytes - group SE's this wave
// Chapter 12's closure beyond the band (group SC13's, a later wave) is reached
// only through the tables read in place: state 0 (0x5646B0).
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

// Rebound 2026-09-28 (round ten's cleanup, docs/round-10-cleanup.md item 1):
// every constant here whose target is ours reads bof3::addr::<Name>. The values
// are unchanged - the fuzz keys on them - and the comments' "nobody owns" is as
// of the wave that wrote them.
namespace scena_sc12 {

namespace at {

// The scenario bytes (docs/field-modes.md section 2).
// kState: now MoveScript_PartyRecords[0x62] (symbols.toml). s8: the chapter's state, 0..2
constexpr std::uint32_t kRun = 0x8034E4;        // s8: MoveScript_Var7, which scene
// kStep: now MoveScript_PartyRecords[0x65] (symbols.toml). u8: the scene's step
// kCondFD: now Cond_ByteFD (symbols.toml). Cond_ByteFD
constexpr std::uint32_t kCounters = 0x903848;   // four script counters (MoveScript_CounterOps)
inline auto& kEffectSlot = SharedScratch.b_00;  // u8: the effect slot just taken
constexpr std::uint32_t kEffectSlot_addr = SharedScratch_addr; // kEffectSlot's address, for the raw accessors that take one
// kFlagBits: now Chapter_FlagRow (symbols.toml). unsigned char *: the bits Flags_Test / Set / Clear take
// kStoryFlags: now Cond_Flags[0xa0] (symbols.toml). Cond_Flags + 0xA0, handed to Flags_Set once as a literal
constexpr std::uint32_t kSelector = 0x90412C;   // Cond_Flags + 0x19C: & 0x7F picks a flag of a set of ten
// kArea: now Game_AreaNumber (symbols.toml). u16 Game_AreaNumber
// kPassFlags: now Draw_PassFlags (symbols.toml). Draw_PassFlags
constexpr std::uint32_t kScriptFlags = 0x9039A2;   // u16 Field_ScriptFlags
// kRequest: now Field_Request (symbols.toml). Field_Request
// kWait: now Transition_Busy (symbols.toml). u16 Transition_Busy
// kRedraw: now MapView_Redraw (symbols.toml). MapView_Redraw
// kMusicCurrent: now Area_MusicTrack (symbols.toml). u8: Music_Play returns at once while its track equals it
// kCondFE: now Cond_ByteFE (symbols.toml). Cond_ByteFE
constexpr std::uint32_t kEffects = 0x7E11E0;    // Effect_Objects: records of 0x80
constexpr std::uint32_t kEffectStride = 0x80;
// kAngleX: now Camera_Angles (symbols.toml). s16 Camera_Angles +0
// kAngleY: now Camera_Angles[1] (symbols.toml). s16 Camera_Angles +2
// kClut: now Gfx_ClutStrip (symbols.toml). 0x2000 16-bit colours, greyed by run 4 step 0x17
constexpr unsigned kClutWords = 0x2000;
// kClutDirty: now Gfx_ClutStripDirty (symbols.toml). Gfx_ClutStripDirty
constexpr std::uint32_t kTile = 0x939A00;       // u16: its low byte tested 0x62..0x66 (run 5 step 0x14)
// kHold: now Field_Kind2Hold (symbols.toml). Field_Kind2Hold
// kLoadByte: now AreaW3c_Load0F (symbols.toml). u8: tested for 1 before the ten-flag sets
// kLeaderName: now Party_Members[0].char_id (symbols.toml). u8: Party_Members record 0 + 0x89
// kMember1: now Party_Members record 2 x (records::PartyMember; 0x80300C is record 2 + 0x34).
// kMemberState: now Party_Members_addr + 0x3cf (symbols.toml). u8: tested against 3 (run 9 step 0)
// kObjTrioZ: now Party_Members record 0 x (records::PartyMember; the name said z, the address is +0x34).
// kObjTrioY: now Party_Members record 0 height (records::PartyMember).
constexpr std::uint32_t kPartyBytes = 0x904062; // three bytes, each tested against 2, 8, 5, 4
// kInputHeld: now Input_Held (symbols.toml). u16 Input_Held

// Chapter 12's tables (symbols.toml [[data]]), each read in place by its
// dispatcher. They lie back to back; an index past one reads the next.
// kStates: now Scena12_States (symbols.toml). Scena12_States, 3
constexpr unsigned kStateCount = 3;
// kRuns: now Scena12_Runs (symbols.toml). Scena12_Runs, 10
constexpr unsigned kRunCount = 10;
// kObjects: now Scena12_Objects (symbols.toml). Scena12_Objects, 15
constexpr unsigned kObjectCount = 15;
// kCellRecords: now Scena12_CellRecords (symbols.toml). Scena12_CellRecords, 4 x 5 bytes
constexpr unsigned kCellRecordCount = 4;
// kCellHooks: now Scena12_CellHooks (symbols.toml). Scena12_CellHooks, 4
constexpr unsigned kCellHookCount = 4;

// Callees nobody owns (above).
constexpr ::bof3::image::CodeVa kPartyPass{bof3::addr::Party_HealJoined};
constexpr ::bof3::image::CodeVa kPartyPlace{bof3::addr::Party_PlaceForBattle};
constexpr ::bof3::image::CodeVa kSetBit80{bof3::addr::Field_SetStatus80};
constexpr ::bof3::image::CodeVa kCellFind{bof3::addr::Field_CellTriggerAt};
constexpr ::bof3::image::CodeVa kBattleBytes{bof3::addr::Field_StartEventBattle};   // group SE

}  // namespace at

using VoidFn = void (__cdecl*)();
using PlaceFn = void (__cdecl*)(int x, int z, unsigned kind);
using CellFindFn = unsigned char (__cdecl*)(const void* records, unsigned count, unsigned a, unsigned b);
using KindFn = void (__cdecl*)(unsigned kind);
// A table entry as the dispatchers call it (docs/scena_sc12.md section 2).
using ObjectEntry = void (__cdecl*)(unsigned char* object, std::uint32_t bits);
using CellEntry = unsigned char (__cdecl*)(unsigned a, unsigned b);

}  // namespace scena_sc12
