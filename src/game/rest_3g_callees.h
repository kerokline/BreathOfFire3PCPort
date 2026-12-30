// The raw addresses rest_3g.cpp and its fuzz read that symbols.toml does not
// name - each a load-bearing constant (CLAUDE.md rule 3). docs/rest_3g.md.
//
// Callees by address (owned by a group of this round's wave three; ours, named
// by symbol below, the value unchanged: round fourteen's rebinding,
// docs/round-14-cleanup.md):
//   0x492400  R3F's EffectKindAA_DrawFill, ours: (shade byte) - two opaque
//             shaded quads over the whole frame, 320.0 x 240.0 narrow and the
//             frame's width under the wide picture (DIV-0041); kind 0xAC's
//             fade states call it.
// Everything else the group calls is ours, by name. The constants below are
// cells and the image's read-only tables, read in place (never copied).
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

namespace rest_3g::at {

using U = std::uint32_t;

// --- callees ours, by address (through the harness) -------------------------------
constexpr ::bof3::image::CodeVa kFadeDraw{bof3::addr::EffectKindAA_DrawFill};        // R3F's EffectKindAA_DrawFill: void(unsigned shade) - reads the argument's low byte

// --- kinds 0xAC, 0xAD, 0xBA ------------------------------------------------------
constexpr ::bof3::image::Va kMember2X{0x80300C};          // Party_Members record 2 +0x34: the third member's x, 16.16
constexpr ::bof3::image::Va kMember2Z{0x803010};          // Party_Members record 2 +0x38: its z
constexpr ::bof3::image::Va kCounter{0x903848};           // the chapters' counter byte kind 0xAD's rise waits on (0xB)
constexpr ::bof3::image::Va kExtra1X{0x8020D8};           // Sprite_ObjectsExtra record 1 +0x34 (kind 0xBA's line's anchor)
constexpr ::bof3::image::Va kExtra1Z{0x8020DC};           // ... +0x38
constexpr ::bof3::image::Va kExtra1Y{0x8020E0};           // ... +0x3C

// --- the battle bytes and records ------------------------------------------------
// kEventBattle: now EventBattle_Id (symbols.toml). u8: the event battle (EventBattle_Records' index)
constexpr ::bof3::image::Va kEventRows{0x64DDEE};         // EventBattle_Records + 2: each record's encounter row (image .data)
// kPlaced: now Battle_EnemyCount (symbols.toml). u8: the boss actors placed so far
// kPlacedTotal: now Battle_EnemiesLeft (symbols.toml). u8: ... copied at the end of the pass
constexpr ::bof3::image::Va kFormation{0x904AAC};         // u8: the formation (its bit 1 flips each enemy's facing +8)
// kEnemies: now Battle_Enemies (symbols.toml). the eight enemy records (EnemyWorkingRecords' first byte), 0x128 apart
constexpr U kEnemyStride = 0x128;
constexpr unsigned kEnemyCount = 8;
// kEncounterRowsAt: now Encounter_Rows (symbols.toml). Encounter_Rows (a data name is a macro: the address for a constexpr)
constexpr unsigned kEncounterRows = 8;     // Encounter_Rows: 8 rows of 9 bytes (symbols.toml count 0x48)

// --- Quake's lift table (MAGIC102's .bss; magic_s23_callees.h names each) --------------
// kQuakeFacing: now MagicS23_QuakeFacing (symbols.toml). u8: bit 0 swaps the axes
constexpr ::bof3::image::Va kQuakeLast{0x695A2C};         // u8 x 16 x 15: the lift one frame back
// kQuakeX: now MagicS23_QuakeX (symbols.toml). s16: the heaved block's first column
// kQuakeY: now MagicS23_QuakeY (symbols.toml). s16: its first row

// --- area 109's switch (Area_CellHooks' entry for area 0x6D) -------------------------
// kStoryFlags: now Cond_Flags[0xa0] (symbols.toml). the story flag row Flags_* are handed
constexpr ::bof3::image::Va kPatternFlags{0x65DE60};      // the three story flag numbers (image .data, E5A's kStoryBits)
// kLeaderFacing: now Party_Members[0].direction (symbols.toml). Party_Members +8: the leader's facing byte

// --- kind 0x18 sub-kind 0x41's two draws ------------------------------------------
constexpr ::bof3::image::Va kPanelVertices{0x65ED30};     // 8 vertices of three bytes (x, z, lift) - two quads (image .data)
constexpr ::bof3::image::Va kPanelVerticesEnd{0x65ED48};

// --- game modes 8..11 --------------------------------------------------------------
// kModeCounter: now Tally_FishingSessions (symbols.toml). dword: mode 8's entry counts it
// kBankByte: now PartySet_Current (symbols.toml). u8: bit 7 set on leaving; its low 7 bits + 0x2C2 the sound bank
// kMusicTrack: now Music_Track (symbols.toml). Music_Track (u8)
// kMusicPlaying: now Area_MusicTrack (symbols.toml). u8: the track compared with it
// kReturnArea: now Area_Previous (symbols.toml). u16: the area mode 8 goes back to
constexpr ::bof3::image::Va kReturnX{0x7E091C};           // dword: its x
constexpr ::bof3::image::Va kReturnZ{0x7E0920};           // dword: its z
// kFlags2: now Field_ScriptFlags2 (symbols.toml). Field_ScriptFlags2 (u16)
// kEdgeBits: now Field_StepCount (symbols.toml). Field_StepCount (u16)
// kYaw: now Camera_Angles (symbols.toml). Camera_Angles[0] (u16)
// kPitch: now Camera_Yaw (symbols.toml). Camera_Yaw (u16)

// --- area 0xBD's view (AreaMap_FrameAreaBD and its build) --------------------------------
// kAnglesDrawn: now Camera_AnglesDrawn (symbols.toml). Camera_AnglesDrawn: two dwords
inline auto& kOriginX = SharedScratch.w_00;  // s16: the build's first column (the effect slot's word too)
constexpr std::uint32_t kOriginX_addr = SharedScratch_addr; // kOriginX's address, for the raw accessors that take one
inline auto& kOriginZ = SharedScratch.w_02;           // s16: its first row
constexpr std::uint32_t kOriginZ_addr = SharedScratch_addr + 0x2; // kOriginZ's address, for the raw accessors that take one
inline auto& kRows = SharedScratch.d_04;              // dword: the rows the build walks (0x38 or 0x2C)
constexpr std::uint32_t kRows_addr = SharedScratch_addr + 0x4; // kRows's address, for the raw accessors that take one
inline auto& kColumns = SharedScratch.d_08;           // dword: the columns (0x1C or 0x28)
constexpr std::uint32_t kColumns_addr = SharedScratch_addr + 0x8; // kColumns's address, for the raw accessors that take one
constexpr ::bof3::image::Va kOctants{0x65ED48};           // 8 records of 6 s8 by the camera's octant (image .data)
constexpr ::bof3::image::Va kBlocks{0x65ED78};            // 256 bytes: the 16 x 16 block map, each byte a block's row / column nibbles
constexpr unsigned kMapWidth = 0x60;       // cells a row of AreaMap_Corners in area 0xBD
constexpr ::bof3::image::Va kLayerLast{0x802CF4};         // DrawLayers + 0xA54: layer 0x37's list 0, buffer 0, its last link
// The operands Widescreen_Inject (DIV-0041) and DrawPool_Grow (DIV-0062) patch
// inside 0x510780: read back, so ours follows whichever is in place.
constexpr ::bof3::image::CodeVa kTopBoundAt{0x51087F};        // u16 of `cmp word [DrawItemPool_Top], 0x400`
constexpr ::bof3::image::CodeVa kItemsAt{0x5109FC};           // u32 of `add esi, 0x905E80` (the draw-item array)
constexpr ::bof3::image::CodeVa kWideYAt{0x510968};           // the operand of `fcomp [0x5C4244]` (120.0), not patched
constexpr ::bof3::image::CodeVa kWideLoAt{0x51097E};          // `fcomp [0x5C4240]` (-200.0)
constexpr ::bof3::image::CodeVa kWideHiAt{0x510991};          // `fcomp [0x5C423C]` (520.0)
constexpr ::bof3::image::CodeVa kNarrowYAt{0x5109A4};         // `fcomp [0x5C4238]` (121.0), not patched
constexpr ::bof3::image::CodeVa kNarrowLoAt{0x5109BB};        // `fcomp [0x5C4234]` (-50.0)
constexpr ::bof3::image::CodeVa kNarrowHiAt{0x5109D2};        // `fcomp [0x5C4230]` (370.0)

}  // namespace rest_3g::at
