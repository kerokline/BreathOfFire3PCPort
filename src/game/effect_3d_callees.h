// The raw addresses effect_3d.cpp calls or reads that symbols.toml does not
// name - each a load-bearing constant (CLAUDE.md rule 3). docs/effect_3d.md.
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"
#include "game/rdata_consts.h"

namespace effect_3d::at {

// --- callees nobody names, called by address (SH_AT); the effect-standard set
// lists both (scenario_harness.cpp kEffectStd) ------------------------------
constexpr ::bof3::image::CodeVa kPolyF3{bof3::addr::Gpu_SetPolyF3};        // (unsigned char *prim): a flat triangle's tag and code (0x2C bytes)
constexpr ::bof3::image::CodeVa kBox{bof3::addr::Menu_DrawPanelBox};   // (x, y, w, h, style) five words: a menu box (effect_2g_callees.h kBox)

// --- the chapters' counters (scenario_harness at::kCounter) ----------------
constexpr ::bof3::image::Va kCounter{0x903848};       // u8: the count the event scripts raise; kinds 0x77, 0x79, 0x7C, 0x81 wait on it
constexpr ::bof3::image::Va kCounterB{0x903849};      // u8: kind 0x82's push count (3, 4, 5) or 0xFF the end
constexpr ::bof3::image::Va kCounterC{0x90384A};      // u8: 0x80 sends kind 0x82 to its state 0x17

// --- kinds 0x7B and 0x7C: the pulsing shade ----------------------------------
// kPulseShade: now Effect3d_PulseShade (symbols.toml). u8: the red the full-screen quad subtracts
// kPulseIndex: now Effect3d_PulseIndex (symbols.toml). u8: 0 or 1, which of the two shades is next
constexpr ::bof3::image::Va kPulseShades{0x654AF8};   // two bytes, the shades (then 0xFF, 0x00 and EffectKind7B_States)
constexpr unsigned kPulseShadeCount = 2;

// --- kind 0x77: a count in a box ---------------------------------------------
constexpr ::bof3::image::Va kTally{0x939A00};         // u16: the low byte the count (to 200), the high byte bit 7 the
                                                   // pace (0: 30 frames a count, 1: 40) and bits 0..6 the frames
// kFlagRow: now Chapter_FlagRow (symbols.toml). unsigned char *: the chapter's flag row (scenario_harness at::kFlagRow)
constexpr unsigned kTallySoundFlag = 0x14;         // the row's flag that makes each count sound (0x20A)
constexpr unsigned kTallyEndFlag = 0x2E;           // the row's flag that keeps the end from starting run 5
constexpr ::bof3::image::Va kScriptFlagsHigh{0x9039A3};  // u8: Field_ScriptFlags + 1 (bit 0 set at the end)
// kStep: now MoveScript_PartyRecords[0x65] (symbols.toml). u8: the chapter's step (scenario_harness at::kStep)
constexpr ::bof3::image::Va kTallyFormat{0x653074};   // the count's format (one number)
constexpr ::bof3::image::Va kText{0x904BA0};          // the text scratch Crt_sprintf prints into

// --- kind 0x78: a ring about Sprite_Objects record 2 -------------------------
constexpr ::bof3::image::Va kObject2{0x7DEFC8};       // Sprite_Objects + 2 * 0xA4
// kObject2Screen: now Sprite_Objects[2].screen_x (symbols.toml). its +0x2E, +0x30 (s16 screen x, y)
constexpr ::bof3::image::Va kObject2Turn{0x7DEFFA};   // its +0x32 (u16, the turn the ring spins it by): raw, not SpriteHead::draw_key (C2 audit ea doubt 1)
// kObject2Point: now Sprite_Objects[2].x (symbols.toml). its +0x34, +0x38 (x, z)

// --- kind 0x7D: area 170's three dials (Area170_Tail37's case 40 spawns it) --
constexpr ::bof3::image::Va kDials{0x675DC8};         // three bytes 0..8, the dials' turns
constexpr unsigned kDialCount = 3;
constexpr unsigned kDialTurns = 9;
constexpr ::bof3::image::Va kDialAnswer{0x9039F6};    // u16: 1 confirmed, 0xFF cancelled
constexpr ::bof3::image::Va kInputPressed{0x7E1BEC};  // Input_Pressed, read as a dword (its bits 15 and 13)
// kConfirmButtons: now Field_ConfirmButtons (symbols.toml). Field_ConfirmButtons (u16)
// kCancelButtons: now Field_CancelButtons (symbols.toml). Field_CancelButtons (u16)
constexpr ::bof3::image::Va kDialGrids{0x63CA48};     // three grids of 7 rows by 9 columns (0x3F bytes each): 1 a mark, 0xFF a bar
constexpr unsigned kGridSize = 0x3F;
constexpr unsigned kGridRows = 7;
constexpr unsigned kGridColumns = 9;
// kStoryFlags: now Cond_Flags[0xa0] (symbols.toml). Cond_Flags' story row (Flags_Test's bank)
constexpr unsigned kDialsSolvedFlag = 0x7E;        // set: the map's cells all off
constexpr ::bof3::image::Va kMapBits{0x654B4C};       // 2 x 7 x 9 bytes: a cell's low byte, off then on
constexpr ::bof3::image::Va kMapHeights{0x654BCC};    // 7 x 9 bytes: AreaMap_SetByte's value where a cell is on
constexpr unsigned kMapColumn0 = 0x16, kMapRow0 = 0x8E;  // the cells' first column and row on the map
constexpr ::bof3::image::Va kAreaHeader{0x8CB580};    // AreaMap_Header: u8 width, u8 depth, u16 base
constexpr ::bof3::image::Va kAreaWords{0x8CB5AC};     // the header's cell words
constexpr std::uint32_t kDrawItemStride = 0x90;    // the draw items (DrawItems 0x905E80, draw_pool.h)

// --- kind 0x80: a trail of 32 points in EffectKind30_Shards ------------------
constexpr ::bof3::image::Va kTrail{0x92BF80};         // EffectKind30_Shards: 32 points of 0x20, 31 angles, the size
constexpr unsigned kTrailPoints = 32;
constexpr unsigned kTrailStride = 0x20;
constexpr ::bof3::image::Va kTrailSize{0x92C3BE};     // u16: the trail's width (kTrail + 0x43E)

// --- kind 0x81: drops from 16 sources ----------------------------------------
// kDrops: now EffectKind30_Shards (symbols.toml). 256 records of 0x18 (over EffectKind30_Shards and on)
constexpr unsigned kDropCount = 256;
constexpr unsigned kDropStride = 0x18;
constexpr ::bof3::image::Va kSources{0x92D780};       // 16 records of 0x14, after the drops
constexpr unsigned kSourceCount = 16;
constexpr unsigned kSourceStride = 0x14;
constexpr ::bof3::image::Va kSourceCells{0x654C3C};   // 16 pairs of s8: a source's cell (x, z)
// kDropsMoving: now Effect3d_DropsMoving (symbols.toml). u16: how many drops moved this frame
constexpr rdata::Const kOne{0x5C41B8};           // float 1.0 (effect_2c_callees.h kOne)
// kLeaderPoint: now Party_Members[0].x (symbols.toml). Party_Members + 0x34: the leader's x, z, height

// --- kind 0x82: Sprite_Objects record 0 pushed --------------------------------
// kObject0X: now Sprite_Objects[0].x (symbols.toml). Sprite_Objects + 0x34
// kLeaderX: now Party_Members[0].x (symbols.toml). Party_Members + 0x34

}  // namespace effect_3d::at
