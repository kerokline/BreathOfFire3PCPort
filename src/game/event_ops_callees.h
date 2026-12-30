// Internal to event_ops.cpp and event_ops_fuzz.cpp: the addresses the leader's
// walk, its button tests and the event script's three placements touch that
// symbols.toml does not name, and every call they make - through pointers, so
// that the start-up fuzz can stand recording functions in for them, for the
// originals' copies and for ours alike. Calls into other groups' functions of
// the sixth round (V2, M, Z) and into functions nobody owns go through raw
// addresses here (docs/takeover-queue-round6.md, "The rule for calls across
// groups"). docs/event-ops.md.
//
// Two dispatches are not calls to a named function:
//   - Scenario_StepHook / Scenario_ArriveHook call through the chapter's
//     record, at::kChapterHooks indexed by Scenario_Chapter sign-extended; ours
//     reads the table through g.chapter_hooks, the fuzz points it (and the
//     copies' operand) at records of its own.
//   - Area_StepHook / Area_ArriveHook pick one of 38 / 8 per-area handlers by
//     Game_AreaNumber (the original through a byte index table and a jump
//     table in its own body; ours a switch); the handlers are g.area_step[] /
//     g.area_arrive[].
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"   // round twelve group FE2's name below: the same value

namespace event_ops {

namespace at {

// The leader and the field.
// kLeader: now Party_Members (symbols.toml). Party_Members: member 0, which Field_State points at
constexpr std::uint32_t kMemberStride = 0x14C;
// kZoneCounter: now Party_Members_addr + 0x134 (symbols.toml). u16, Party_Members +0x134 (field-event.md section 4)
// kLeaderPace: now Party_Members_addr + 0x128 (symbols.toml). u8, Party_Members +0x128 - Field_State +0x128 read by address
// kLeaderFlags: now Party_Members_addr + 0x138 (symbols.toml). u8, Party_Members +0x138
// kLeaderZone: now Party_Members[0].x_whole (symbols.toml). u16 pair: Party_Members +0x36 / +0x3A (whole x, z)
// kActorRecords: now CharacterRecords (symbols.toml). stride 0xA4 (item_use_callees.h)
constexpr std::uint32_t kActorStride = 0xA4;
// kPartyLists: now Cond_Flags[0xd2] (symbols.toml). two 3-byte lists of member ids (field-event.md section 2)
// kMemberRecord: now Character_IndexById (symbols.toml). u8 per member id: its actor record (Character_IndexById)
// kMemberSlot: now Character_IndexById[0xc] (symbols.toml). u8 per member id (field-event.md section 2)
constexpr std::uint32_t kMemberPositions = 0x7E06E0; // x, z dwords per member, 8 bytes apart
// kRunOption: now FieldE2_RunDefault (symbols.toml). u8 compared with "the run button is held"
// kBlockByte: now EventOps_BlockByte (symbols.toml). u8, Field_LeaderFrame counts it down (field-event.md)
// kExitKind: now AreaEntry_PendingFlags (symbols.toml). u8, the fourth argument of Field_ChangeArea
// kExitArea: now AreaEntry_PendingArea (symbols.toml). u16, the first
inline auto& kExitX = SharedScratch.d_10;           // dword, the second
constexpr std::uint32_t kExitX_addr = SharedScratch_addr + 0x10; // kExitX's address, for the raw accessors that take one
// kExitZ: now AreaEntry_PendingZ (symbols.toml). dword, the third
// kTalkMode: now FieldTail_Kind (symbols.toml). u8, set to 0x37 / 0x1B by Field_LeaderCellEvent
// kCellCycle: now WorldMap_HudMode (symbols.toml). u8, 0..2
constexpr std::uint32_t kReturnPoint = 0x904148;     // x, z dwords, the area word at +8, a counter byte at +0xA
// kStoryFlags: now Cond_Flags[0xa0] (symbols.toml). Cond_Flags + 0xA0 (item_use_callees.h)
constexpr std::uint32_t kPlacedFlags = 0x9040CC;     // the bits EventOp_9x tests by sprite +5 (PSX 0x80144FC0)
// kScreenCounter: now EventOps_ScreenCounter (symbols.toml). s32 tested against 0xF0 by Field_EncounterDue
// kButtonConfirm: now Gfx_UnpackScratch[0x1f000] (symbols.toml). u16 each: the field's buttons (input-script.md section 4)
// kButtonRun: now Gfx_UnpackScratch[0x1f002] (symbols.toml).
// kButtonHeld: now Gfx_UnpackScratch[0x1f006] (symbols.toml).
// kButtonSwap: now Gfx_UnpackScratch[0x1f008] (symbols.toml).
// kButtonCheck: now Gfx_UnpackScratch[0x1f00c] (symbols.toml).
// kWalkDelta: now MoveCmd_F9Steps (symbols.toml). s32 x, z per direction, 8 bytes apart (the step's unit)
constexpr std::uint32_t kCellDelta = 0x66971C;       // s8 x, z per direction, 2 bytes apart
constexpr std::uint32_t kStepSounds = 0x660960;      // u16 per byte 0x903851
constexpr std::uint32_t kSwapKinds = 0x660A34;       // three bytes Party_CanSwap looks a member's +2 up in
constexpr std::uint32_t kFacingPose = 0x660A38;      // u8 per Field_State +0x89
constexpr std::uint32_t kChapterHooks = 0x662C80;    // a record pointer per chapter (Scenario_Chapter): +8 step, +0xC arrive
// The scratch words (SharedScratch 0x903850 and after, PSX 0x1F800000).
inline auto& kScratch = SharedScratch;  // u16 / u8: the count, a found cell's x, the slope flag
constexpr std::uint32_t kScratch_addr = SharedScratch_addr; // kScratch's address, for the raw accessors that take one
inline auto& kScratch2 = SharedScratch.w_02;        // u16: a found cell's z, the animation bank
constexpr std::uint32_t kScratch2_addr = SharedScratch_addr + 0x2; // kScratch2's address, for the raw accessors that take one
inline auto& kCellX = SharedScratch.w_04;           // u16 each: the step's target cell
constexpr std::uint32_t kCellX_addr = SharedScratch_addr + 0x4; // kCellX's address, for the raw accessors that take one
inline auto& kCellZ = SharedScratch.w_06;
constexpr std::uint32_t kCellZ_addr = SharedScratch_addr + 0x6; // kCellZ's address, for the raw accessors that take one
inline auto& kTargetX = SharedScratch.d_08;         // s32 each: the step's target position
constexpr std::uint32_t kTargetX_addr = SharedScratch_addr + 0x8; // kTargetX's address, for the raw accessors that take one
// kTargetZ: now Scratch_Swap (symbols.toml). Scratch_Swap

}  // namespace at

// Functions nobody owned, and other groups' of this round - by address (ours
// since, named by symbol, the values unchanged: docs/round-14-cleanup.md section 7).
namespace fn {
constexpr ::bof3::image::CodeVa kEncounterArea{bof3::addr::Field_EncounterArea};   // void(): 0x937F82 from the area table 0x660A90
constexpr ::bof3::image::CodeVa kExitGateway{bof3::addr::Field_GatewayExit};     // u8(): an exit from 0x660AB8 / 0x660B08
constexpr ::bof3::image::CodeVa kExitFromCell{bof3::addr::Field_ExitFromCell};    // void(): an exit from the cell's list
constexpr ::bof3::image::CodeVa kCellAroundLarge{bof3::addr::Field_CellAroundLarge}; // u8(u8): Field_CellAround for a sprite with +0x70
constexpr ::bof3::image::CodeVa kCellHook{bof3::addr::Scenario_CellHook};        // int(x, z): the chapter's +0x10, then 0x56E670
constexpr ::bof3::image::CodeVa kSetCell{bof3::addr::AreaMap_SetByte};         // void(short x, short z, u8): AreaMap byte store
constexpr ::bof3::image::CodeVa kPartyVisible{bof3::addr::Encounter_Place};    // u8(u8, u8): moves Sprite_Current
constexpr ::bof3::image::CodeVa kMemberFits{bof3::addr::AreaMap_CellsNone};      // u8(x, z, slot, 0x10, 1) (group V2)
constexpr ::bof3::image::CodeVa kLeaderMove{bof3::addr::Sprite_ApplyVelocity};      // void(): +0x34 / +0x38 / +0x3E by the step (group V2)
constexpr ::bof3::image::CodeVa kLeaderFollow{bof3::addr::Field_JumpStart};    // void() (group V2)
constexpr ::bof3::image::CodeVa kLeaderGround{bof3::addr::Field_JumpCheckHeight};    // void() (group V2)
constexpr ::bof3::image::CodeVa kStepCode{bof3::addr::Field_CellAhead};        // u8(): what lies ahead (group Z)
constexpr ::bof3::image::CodeVa kSlopeAt{bof3::addr::MapView_SlopeAt};         // long(x, z, direction dword): AreaMap_Slope (group M)
constexpr ::bof3::image::CodeVa kTestFB{bof3::addr::MoveCmd_TestFB};          // MoveCmd_TestFB, u8(short, short) (group M)
constexpr ::bof3::image::CodeVa kFaceObject{bof3::addr::EventObj_Face};      // EventObj_Face
}  // namespace fn

// The per-area handlers, by case (docs/event-ops.md section 6).
constexpr unsigned kStepCases = 38, kArriveCases = 8;
extern const std::uint32_t kStepHandlers[kStepCases];
extern const std::uint32_t kArriveHandlers[kArriveCases];
constexpr unsigned kNoArgsCase = 6;   // Area_StepHook's case 6 calls 0x40EB90 without arguments

using Test = unsigned char (__cdecl*)();
using Hook = unsigned char (__cdecl*)(std::int32_t, std::int32_t);
struct ChapterHooks {   // the record at::kChapterHooks points at, as these two read it: 32-bit words
    std::uint32_t unused[2];
    std::uint32_t step;     // +8, a code word (a Hook)
    std::uint32_t arrive;   // +0xC, the same
};
static_assert(sizeof(ChapterHooks) == 0x10, "the image's record is four words on every width");

struct Callees {
    // this file's functions, each through here so each is tested alone
    Test talk_test, swap_test, menu_test, check_test, request4_test, request9_test;  // the six in Field_LeaderWalk's order
    unsigned char (__cdecl* direction)();
    unsigned char (__cdecl* step_target)();
    unsigned char (__cdecl* push_objects)();
    unsigned char (__cdecl* push_count)();
    void (__cdecl* set_pace)();
    unsigned char (__cdecl* encounter_due)();
    unsigned char (__cdecl* step_tick)();
    unsigned char (__cdecl* effect_test)(unsigned);
    void (__cdecl* step_cell)();
    unsigned char (__cdecl* can_swap)();
    unsigned char (__cdecl* effect_ahead)();
    const unsigned char* (__cdecl* passage_ahead)();
    unsigned char (__cdecl* facing_object)();
    unsigned char (__cdecl* object_ahead)(std::int32_t, std::int32_t, unsigned);
    unsigned char (__cdecl* cell_around)(unsigned);
    unsigned char (__cdecl* cell_around_near)(unsigned);
    void (__cdecl* talk_to)(unsigned);
    int (__cdecl* step_hook)(std::int32_t, std::int32_t);
    int (__cdecl* arrive_hook)(std::int32_t, std::int32_t);
    int (__cdecl* area_step)(std::int32_t, std::int32_t);
    int (__cdecl* area_arrive)(std::int32_t, std::int32_t);
    unsigned char (__cdecl* return_gate)(std::int32_t, std::int32_t);
    const ::bof3::Slot32<const ChapterHooks>* chapter_hooks;   // a table of 32-bit record places; entry 0 here; indexed -128..127
    // other files' functions
    unsigned char (__cdecl* leader_animation)(unsigned);           // Field_LeaderAnimation
    void (__cdecl* clear_steps)();                                 // Sprite_ClearSteps
    unsigned char (__cdecl* ensure_animation)(unsigned char);      // Sprite_EnsureAnimation
    unsigned char (__cdecl* byte_at)(short, short);                // AreaMap_ByteAt
    void (__cdecl* zone_roll)(unsigned);                           // Field_EncounterThresholdRoll
    int (__cdecl* party_count)(unsigned);                          // Party_Count
    const unsigned char* (__cdecl* zone_at)(unsigned, unsigned);   // Area_ZoneAt
    int (__cdecl* rand)();                                         // Rand, the CRT's
    void (__cdecl* play_effect)(unsigned short);                   // Sound_PlayEffect
    unsigned char (__cdecl* link_at)(unsigned, unsigned);          // Area_LinkAt
    std::int32_t (__cdecl* ground_at)(std::int32_t, std::int32_t);                         // MapView_GroundAt
    unsigned char (__cdecl* script_tick)();                        // Sprite_ScriptTick
    unsigned char (__cdecl* object_at)(std::int32_t, std::int32_t, unsigned);      // Sprite_ObjectAt
    unsigned char (__cdecl* point_in_reach)(int, int, short, int, const unsigned char*);  // Sprite_PointInReach
    void (__cdecl* change_area)(unsigned, int, int, unsigned);     // Field_ChangeArea
    unsigned char (__cdecl* flags_test)(const unsigned char*, unsigned);  // Flags_Test
    void (__cdecl* flags_clear)(unsigned char*, unsigned);         // Flags_Clear
    void (__cdecl* reset)();                                       // EventObj_Reset
    unsigned char (__cdecl* set_bank)(unsigned short);             // Sprite_SetAnimationBank
    std::int32_t (__cdecl* elevation)(std::int32_t, std::int32_t);                         // AreaMap_Elevation
    void (__cdecl* set_flags)(const unsigned char*);               // EventObj_SetFlags
    void (__cdecl* set_animation)(unsigned char);                  // Sprite_SetAnimation
    void (__cdecl* face)();                                        // EventObj_Face (Capcom's)
    // raw addresses (namespace fn)
    void (__cdecl* encounter_area)();
    unsigned char (__cdecl* exit_gateway)();
    void (__cdecl* exit_from_cell)();
    unsigned char (__cdecl* cell_around_large)(unsigned);
    int (__cdecl* cell_hook)(unsigned, unsigned);
    void (__cdecl* set_cell)(unsigned, unsigned, unsigned);
    unsigned char (__cdecl* party_visible)(unsigned, unsigned);
    unsigned char (__cdecl* member_fits)(std::int32_t, std::int32_t, unsigned, unsigned, unsigned);
    void (__cdecl* leader_move)();
    void (__cdecl* leader_follow)();
    void (__cdecl* leader_ground)();
    unsigned char (__cdecl* step_code)();
    std::int32_t (__cdecl* slope_at)(std::int32_t, std::int32_t, std::uint32_t);
    unsigned char (__cdecl* test_fb)(short, short);   // MoveCmd_TestFB (two words, as ours takes them)
    // the per-area handlers; step[kNoArgsCase] is called without arguments
    Hook area_step_handlers[kStepCases];
    Hook area_arrive_handlers[kArriveCases];
};

extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=event_ops: the start-up fuzz, event_ops_fuzz.cpp. Clones every
// original before EventOps_Inject patches it.
void SelfTest();

}  // namespace event_ops
