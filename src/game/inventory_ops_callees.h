// Internal to inventory_ops.cpp and inventory_ops_fuzz.cpp: the addresses the
// encounter placement and the battle intro's party steps touch that have no
// name in symbols.toml, and every call the 25 functions make - through
// pointers, so that the start-up fuzz can stand recording functions in for
// them, for the originals' copies and for ours alike. Most callees are ours
// in this module; through the pointers each function is still tested alone.
// docs/inventory_ops.md.
#pragma once

#include <cstdint>

#include "common/image_base.h"

#include "bof3/symbols.gen.h"

namespace inventory_ops {

namespace at {

// --- The placement's state (PSX 0x801CE04C..0x801CE0E0) -------------------
constexpr ::bof3::image::Va kFacing{0x6BE070};       // u8: the formation's facing 0..3 (0x591F30 sets it)
// kPlaced: now FieldHidden_Placed (symbols.toml). u8: enemies placed / reachable, counted in memory
constexpr ::bof3::image::Va kOrder{0x6BE074};        // u8 x 3: the members in placing order
constexpr ::bof3::image::Va kMembers{0x6BE078};      // 4 bytes per member: +0 placed, +1 wide (its record is 2 or 6)
// kEnemyCount: now FieldHidden_EnemyCount (symbols.toml). u8: the enemies 0x5925A0 chose
constexpr ::bof3::image::Va kScratchSprite{0x6BDFF0};   // the sprite 0x591F30 makes Sprite_Current (+0x3C written)
// kCentreX: now BossSi_CentreX (symbols.toml). i32 16.16: the fight's centre (PSX 0x80143F24)
// kCentreZ: now BossSi_CentreZ (symbols.toml).
constexpr ::bof3::image::Va kMemberPos{0x7E06E0};    // i32 x, z per member (PSX 0x80143F2C)
// kHeightAvg: now ModeRest_ElevationBase (symbols.toml). i32: the mean ground height, low 5 bits cleared
constexpr ::bof3::image::Va kEnemies{0x939F00};      // 12 bytes x 8 (PSX 0x801463D8): +0 active, +1 kind, +4 x, +8 z
constexpr unsigned kEnemyStride = 12;
constexpr ::bof3::image::Va kKinds{0x8C55C8};        // 0x8C bytes per enemy kind: +0x86 its size, +0x87 its margin
constexpr unsigned kKindStride = 0x8C;
constexpr ::bof3::image::Va kCellMap{0x8C3D80};      // a nibble per cell, AreaMap_Header's bytes 0 / 1 the extent

// --- Read-only tables of the placement (.data) ------------------------------
constexpr ::bof3::image::Va kPartyOffsets{0x6698B0};   // i32 x, z; by ((last^2 + formation) * 3 + member)
constexpr ::bof3::image::Va kEnemyOffsets{0x669B60};   // i32 x, z; by the enemy count's triangle + placed
constexpr ::bof3::image::Va kJitter{0x669AF8};         // s8 x, z pairs, 49 of them, in half cells
constexpr ::bof3::image::Va kRecentre{0x669C80};       // i32 x, z, 6 of them: the centre's retries
constexpr ::bof3::image::Va kCameraOffsets{0x669CB8};  // s16 x, z per facing

// --- The party and the battle intro -----------------------------------------
constexpr ::bof3::image::Va kFormation{0x904060};    // u8: the party's formation (Encounter_PlaceParty's first argument)
// kPartyList: now Cond_Flags[0xd2] (symbols.toml). u8 x 3: the party (event_ops' list)
// kPartyList2: now Cond_Flags[0xd5] (symbols.toml). u8 x 3: the second list the placement reads
// kMemberRecord: now Character_IndexById (symbols.toml). u8 per member id: its actor record (symbols.toml's Character_IndexById)
// kRecords: now CharacterRecords (symbols.toml). the actor records, 0xA4 each (Field_ActorStates is +0x10)
constexpr unsigned kRecordSize = 0xA4;
constexpr ::bof3::image::Va kBattleFacing{0x904AAC}; // u8: kFacing, copied by 0x591F30
// kInitiative: now BattlePhases_Initiative (symbols.toml). u8: Encounter_RollInitiative's 0 / 1 / 2
// kBattleFlags: now EventBattle_Flags (symbols.toml). u8: bit 2 skips the shade steps, bit 4 the script step
constexpr ::bof3::image::Va kFaceTable{0x660B3C};    // u8 per facing: the direction the party turns to
constexpr ::bof3::image::Va kSideSteps{0x660B1C};    // s8 x, z per facing, in cells
constexpr ::bof3::image::Va kAlertOffsets{0x660B24}; // u8 x, y per member id: the alert effect's offset
// kShadeSource: now Gfx_ClutStripSource[0xf00] (symbols.toml). Gfx_ClutStripSource row 15: 64 bytes per sprite +5
// kShadeSaved: now Gfx_ClutStripSource[0xf60] (symbols.toml). the copy three CLUTs on, restored after the fade
// kShadeClut: now Gfx_ClutStrip[0xf00] (symbols.toml). Gfx_ClutStrip row 15 (event_objs' kShadeClut)
constexpr ::bof3::image::Va kAnimBuffer{0x8C5D80};   // the buffer 0x5891C0 is given, 0xA00 bytes
constexpr unsigned kObjStride = 0x14C;            // Party_Members's stride

}  // namespace at

// Group BI's calls into the next round's functions go through this address,
// never a name (the round's rule): 0x5891C0 (anim, 0, buffer, size) - calls
// 0x589160 (which copies from the sprite's +0x50 into the buffer), sets the
// sprite's byte +0x4B to the animation and calls 0x589350.
constexpr ::bof3::image::CodeVa kSetAnimFrom{bof3::addr::Sprite_AnimFromSet};

struct Callees {
    int (__cdecl* party_count)(unsigned);                                         // Party_Count (field_event.cpp)
    std::int32_t (__cdecl* elevation)(std::int32_t, std::int32_t);                                        // AreaMap_Elevation (map_cells.cpp)
    unsigned char (__cdecl* object_at)(std::int32_t, std::int32_t, unsigned);                     // Sprite_ObjectAt (field_blocked.cpp)
    std::int32_t (__cdecl* rot_trans_pers)(const short*, std::uint32_t*, std::int32_t*);          // Gte_RotTransPers
    short* (__cdecl* rot_matrix)(const short*, short*);                           // Gte_RotMatrix
    void (__cdecl* apply_matrix)(const short*, const short*, std::int32_t*);              // Gte_ApplyMatrix
    void (__cdecl* set_rot_matrix)(const std::uint32_t*);                         // Gte_SetRotMatrix
    void (__cdecl* set_trans_matrix)(const std::uint32_t*);                       // Gte_SetTransMatrix
    int (__cdecl* rand)();                                                        // Rand (the CRT's)
    std::int32_t (__cdecl* ground_at)(std::int32_t, std::int32_t);                                        // MapView_GroundAt
    unsigned char (__cdecl* effect_free)();                                       // Effect_FindFree
    void (__cdecl* set_anim_from)(unsigned, unsigned, unsigned char*, unsigned);  // 0x5891C0 (next round)
    unsigned char (__cdecl* script_tick)();                                       // Sprite_ScriptTick
    void (__cdecl* shade_begin)();                                                // Sprite_ShadeFadeBegin
    unsigned char (__cdecl* shade_raise)(unsigned);                               // Sprite_ShadeRaise
    unsigned char (__cdecl* script_once)();                                       // Sprite_ScriptTickOnce
    void (__cdecl* set_animation)(unsigned char);                                 // Sprite_SetAnimation
    // ours, in this file
    unsigned char (__cdecl* place_member)(unsigned, unsigned, unsigned, unsigned);   // Encounter_PlaceMember
    unsigned char (__cdecl* member_clear)(unsigned);                                 // Encounter_MemberClear
    unsigned char (__cdecl* member_stands)(unsigned);                                // Encounter_MemberStands
    unsigned char (__cdecl* enemy_clear)(unsigned, std::int32_t, std::int32_t, unsigned);            // Encounter_EnemyClear
    unsigned char (__cdecl* cell_nibble)(unsigned, unsigned);                        // AreaMap_CellNibble
    std::int32_t (__cdecl* project)(std::int32_t, std::int32_t, std::int32_t, std::uint32_t*);                       // Encounter_Project
    unsigned char (__cdecl* apart)(std::int32_t, std::int32_t, std::int32_t, std::int32_t, unsigned, unsigned);      // Encounter_Apart
    unsigned char (__cdecl* cell_fits)(std::int32_t, std::int32_t, unsigned);                        // Encounter_CellFits
    unsigned char (__cdecl* path_clear)(unsigned, unsigned, unsigned, unsigned);     // Encounter_PathClear
    unsigned (__cdecl* short_abs)(unsigned);                                         // Short_Abs
    short (__cdecl* short_sign)(unsigned);                                           // Short_Sign
    unsigned char (__cdecl* step_open)(unsigned, unsigned, unsigned, unsigned);      // Encounter_StepOpen
    unsigned char (__cdecl* turn_sense)(unsigned);                                   // Sprite_TurnSense
    unsigned char (__cdecl* shade_lower)(unsigned);                                  // Sprite_ShadeLower
};

extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=inventory_ops: the start-up fuzz, inventory_ops_fuzz.cpp.
// Clones every original before InventoryOps_Inject patches it.
void SelfTest();

}  // namespace inventory_ops
