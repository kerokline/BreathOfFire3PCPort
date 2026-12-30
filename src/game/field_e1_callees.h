// The raw addresses field_e1.cpp calls or reads that symbols.toml does not
// name, or that another group of round twelve's wave two owns - each a
// load-bearing constant (CLAUDE.md rule 3). docs/field_e1.md sections 2 and 8.
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"   // the constants below name their functions since 2026-10-01 (round twelve's debt 2): the same values, so the fuzz keys stand

namespace field_e1::at {

// --- callees nobody owns (engine rows, no group of round twelve), by address ---
constexpr ::bof3::image::CodeVa kDrawMode{bof3::addr::UiSprite_SetMode};   // (index, slot): a draw-mode primitive from the 16-byte records
                                                  // 0x660394, committed
constexpr ::bof3::image::CodeVa kDrawSprite{bof3::addr::UiSprite_Draw};   // (sprite, slot, x, y) -> unsigned char *: a sprite primitive
                                                  // from the 16-byte records 0x660438 at (x, y) (words), committed;
                                                  // eax the primitive
constexpr ::bof3::image::CodeVa kKindPoints{bof3::addr::FishingPanel_KindPoints};   // (kind, count) -> u16: a kind's points for a count, from the
                                                  // 36-byte records 0x66A6AC (count at or above +3: the word +6)
constexpr ::bof3::image::CodeVa kKindTotal{bof3::addr::FishingPanel_KindTotal};   // () -> u16: kKindPoints summed over the 32 bytes 0x9040EC
constexpr ::bof3::image::CodeVa kDrawQuad{::bof3::addr::Panel_DrawEdgeQuad};   // 0x468950 (E1B's): (x, y, height, which): a textured quad, committed

// --- callees round twelve's FE2 owns (docs/scenario_harness.md 7.6), raw until it merges ---
constexpr ::bof3::image::CodeVa kObjectTrigger{bof3::addr::Field_ObjectTrigger};   // Field_ObjectTrigger(object): FE2's
constexpr ::bof3::image::CodeVa kJumpPose{bof3::addr::Leader_Pose3C};        // (): the jump's first pose (0x3C or 0x3D by +8)
constexpr ::bof3::image::CodeVa kJumpSetUp{bof3::addr::Leader_HopStart};       // (): Field_JumpSetUp, the frames, the pose, a step
constexpr ::bof3::image::CodeVa kJumpOut1{bof3::addr::Leader_HopFlight};        // () -> al: FE2's
constexpr ::bof3::image::CodeVa kJumpOut2{bof3::addr::Leader_HopPose};        // () -> al
constexpr ::bof3::image::CodeVa kJumpOut3{bof3::addr::Leader_Pose3E};        // () -> al
constexpr ::bof3::image::CodeVa kJumpOut4{bof3::addr::Leader_StepUp};        // () -> al
constexpr ::bof3::image::CodeVa kJumpAirA{bof3::addr::Leader_Rise};        // (): by Field_InputHeld bit 12
constexpr ::bof3::image::CodeVa kJumpAirB{bof3::addr::Leader_Sink};        // (): by bit 14
constexpr ::bof3::image::CodeVa kJumpAirC{bof3::addr::Leader_TurnBack};        // (): by the button map word 0x903580
constexpr ::bof3::image::CodeVa kJumpIn0{bof3::addr::Leader_Pose34};         // ()
constexpr ::bof3::image::CodeVa kJumpIn1{bof3::addr::Leader_StepDown};         // () -> al
constexpr ::bof3::image::CodeVa kJumpIn2{bof3::addr::Leader_HopStartAfterTick};         // () -> al
constexpr ::bof3::image::CodeVa kJumpIn3{bof3::addr::Leader_HopFall};         // () (a tail jump)

// --- data ---
// The .data dispatch tables this group's dispatchers read in place (entries to
// the next table's start; the index is a whole byte, unchecked).
// kJumpSteps: now Field_JumpSteps (symbols.toml). 4: by Sprite_Current +2 (Field_JumpState)
// kJumpOutSteps: now Field_JumpOutSteps (symbols.toml). 5: by +3 (Field_JumpOut)
// kJumpInSteps: now Field_JumpInSteps (symbols.toml). 4: by +3 (Field_JumpIn)
// kContentSteps: now Field_ContentSteps (symbols.toml). 2: by +2 (Field_ContentState)
// kIdleActions: now Field_IdleActions (symbols.toml). 19: by the party set 0x90412C & 0x7F (Field_IdleActionState)
constexpr unsigned kIdleActionCount = 19;             // Field_EncounterAreas 0x660A90 follows: data, not code
// Constant tables read in place.
constexpr std::uint32_t kKindNames = 0x656FF8;        // 22-byte records by kind: the 16-byte name first
// kKindName16: now AreaW0b_ItemNameKey (symbols.toml). the 16-byte name of kind 0x16
constexpr std::uint32_t kCountFormat = 0x64E324;      // the sprintf format of a count
constexpr std::uint32_t kTotalFormat = 0x64ADD8;      // the sprintf format of the total
constexpr std::uint32_t kZennyFormat = 0x5E10C0;      // Area08_MessageFormat: the zenny amount's format
constexpr std::uint32_t kDirPairs = 0x66971C;         // 2 signed bytes a direction: the cell step (1 reads as 2)
constexpr std::uint32_t kPlaceOffsets = 0x660B40;     // 4 x (x, z) dwords by direction >> 1
constexpr std::uint32_t kGatewayExits = 0x660AB8;     // 10 x 8 bytes: area, the exit's area, x, z (words)
constexpr std::uint32_t kGatewayExitsEnd = 0x660B08;
constexpr std::uint32_t kGateway189 = 0x660B08;       // 2 x 3 bytes: area, x, z - area 0xBD's, by Cond_ByteFF == 0
constexpr std::uint32_t kPendingStates = 0x660B70;    // 5 x 4 bytes: a member's state bytes +1..+4 by kind
constexpr std::uint32_t kFormationAnims = 0x660B3C;   // BattleFormation_Anims: a byte by the formation 0x904AAC
// Cells.
// kStyle: now Config_WindowColour (symbols.toml). u8: the window style Menu_DrawBox is given
constexpr std::uint32_t kKindCounts = 0x9040EC;       // 32 bytes: a count by kind (kKindTotal's)
// kRank: now Fishing_Rank (symbols.toml). u8: the total's rank (0..12), written by FishingPanel_DrawTotal
constexpr std::uint32_t kBlink = 0x939A28;            // u8: FishingPanel_DrawBlink draws while it is not 0
constexpr std::uint32_t kItemIds = 0x904154;          // Inventory_IdLists[0]: 128 ids
constexpr std::uint32_t kItemCounts = 0x904354;       // Inventory_CountLists[0]: 128 counts
constexpr std::uint32_t kObjectFlags = 0x9040CC;      // the flag bank of the field objects' +5 (event-ops.md)
// kContentCount: now Tally_ContentsTaken (symbols.toml). s32: one more per field object's content taken
// kPartySet: now PartySet_Current (symbols.toml). u8, & 0x7F the loaded party set
constexpr std::uint32_t kMessageWord = 0x7DEE48;      // u16: the open message's id (Msg_OpenSystem writes it)
constexpr std::uint32_t kButtonMap = 0x903580;        // u16: a button map word of the save (input-script.md section 4)
inline auto& kCellX = SharedScratch.w_00;            // u16: the cell searched (x), and the save of the members' x / z
constexpr std::uint32_t kCellX_addr = SharedScratch_addr; // kCellX's address, for the raw accessors that take one
inline auto& kCellZ = SharedScratch.w_02;            // u16: its z
// kExitArea: now AreaEntry_PendingArea (symbols.toml). u16: the area an exit leads to
// kExitKind: now AreaEntry_PendingFlags (symbols.toml). u8: the exit's kind (4 here)
inline auto& kExitX = SharedScratch.d_10;            // s32: the exit's x (16.16)
constexpr std::uint32_t kExitX_addr = SharedScratch_addr + 0x10; // kExitX's address, for the raw accessors that take one
// kExitZ: now AreaEntry_PendingZ (symbols.toml). s32: its z
constexpr std::uint32_t kSlotPositions = 0x7E06E0;    // 4 x (x, z) dwords: a party slot's placed position
// kLeaderList: now Cond_Flags[0xd2] (symbols.toml). u8: the leader's id (the party list's first)
constexpr std::uint32_t kSecondList = 0x904065;       // 3 bytes: the second party list
// kBattleBits: now EventBattle_Flags (symbols.toml). u8: bit 1 the camera left alone, bit 7 the drop-in
constexpr std::uint32_t kFormation = 0x904AAC;        // u8: the event battle's formation
// kDropEntry: now BossH_LeaderPick (symbols.toml). u8: Party_DropIn's entry
// kPendingFlag: now EventLeader_PendingFlag (symbols.toml). u8: a pending jump runs (Field_PendingJump)
// kPendingCount: now EventLeader_PendingCount (symbols.toml). u8: the member the pending jump is at
constexpr std::uint32_t kFlags2Lo = 0x905BA4;         // Field_ScriptFlags2's low byte, tested as a byte
constexpr std::uint32_t kFlagsLo = 0x9039A2;          // Field_ScriptFlags' low byte, tested as a byte
constexpr std::uint32_t kPools = 0x803580;            // MessagePools: the script pool, u16 offsets by id

// Party_Members (the party's records, stride 0x14C) and Sprite_Objects (0xA4).
constexpr std::uint32_t kObjStride = 0x14C;
constexpr std::uint32_t kSpriteStride = 0xA4;
// kLeaderX: now Party_Members[0].x / Party_Members[0].x_whole (symbols.toml). Party_Members +0x34: the leader's x (16.16); +2 the whole part
// kLeaderZ: now Party_Members[0].z / Party_Members[0].z_whole (symbols.toml). +0x38: z
// kLeaderHeight: now Party_Members[0].height_whole (symbols.toml). +0x3E: the height (s16)

}  // namespace field_e1::at
