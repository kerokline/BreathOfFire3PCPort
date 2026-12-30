// Internal to battle_win_states.cpp and battle_win_states_fuzz.cpp: every call
// the battle windows' states make, through pointers, so that the start-up fuzz
// can stand recording functions in for them - for the originals' copies and
// for ours alike. docs/battle_win_states.md.
//
// Every callee but two is ours already and is called through its name. The
// two window kinds 6 and 7 of BattleWin_Run's table (0x597C70, 0x597D50) are
// group CM's (docs/takeover-queue-round8.md, "The rule for calls across
// groups") and are called by raw address; so are the bare `ret` 0x437CC0 the
// state tables hold for their idle states.
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"
// Rebound 2026-09-28 (round eleven's cleanup, docs/round-11-cleanup.md item 2):
// every constant here whose target has a name in symbols.toml reads
// bof3::addr::<Name>. The values are unchanged - the fuzz keys on them.

namespace battle_win_states {

namespace at {

// kCurrent: now BattleWinStates_Current (symbols.toml). the window record Field_RunTaskRecords is running
// kLabelGate: now BattleWinStates_LabelGate (symbols.toml). u8: the command label is drawn only while 0
// kChoosing: now BattleE4_Picking (symbols.toml). u8: non-zero while a target is being chosen
constexpr ::bof3::image::Va kCrossSel{0x904AB4};      // u8: the command cross's selection
constexpr ::bof3::image::Va kCrossGrow{0x904ABC};     // u8 x 7: each arm's growth (five arms, two extras)
// kTarget: now BattleActorCopies_Command (symbols.toml). pointer to the target byte: a slot, 0x40 all enemies, 0x80 all members
constexpr ::bof3::image::Va kCrossArms{0x64E2AC};     // (x, y) bytes per arm, 7 of them
constexpr ::bof3::image::Va kSideDx{0x64E2BC};        // s8: the target banner's x offset for sides 0 and 3
// kOtherDx: now BattleWinStates_OtherDx (symbols.toml). s8: the same for every other side byte
// kMemberOffsets: now BattleWin_MemberTargetOffsets (symbols.toml). BattleWin_MemberTargetOffsets: (dx, dy) s8, 4 per character row
constexpr ::bof3::image::Va kBanners{0x93B8E0};       // the banner pool: 12 bytes a record, +2 wide, +4 text, +0xA colour
constexpr std::uint32_t kBannerStride = 0xC;
constexpr ::bof3::image::Va kEnemies{0x93B9E0};       // EnemyWorkingRecords, stride 0x128: slot t is enemy t - 3
constexpr std::uint32_t kEnemyStride = 0x128;
// kMembers: now Party_Members (symbols.toml). Party_Members: the battle's party objects, stride 0x14C
constexpr std::uint32_t kMemberStride = 0x14C;
constexpr ::bof3::image::CodeVa kBareRet{bof3::addr::BareRet};       // a bare `ret`: the idle states' handler

// The stack tables, as the originals build them (each `mov [esp + 4 i], imm32`).
constexpr std::uint32_t kKinds[8] = {bof3::addr::BattleWin_PartyRowStates,   bof3::addr::BattleWin_CrossStates,
                                     bof3::addr::BattleWin_LabelStates,      bof3::addr::BattleWin_BannerStates,
                                     bof3::addr::BattleWin_EnemyGaugeStates, bof3::addr::BattleWin_MemberGaugeStates,
                                     bof3::addr::BattleWin_BannerRun,        bof3::addr::BattleWin_MessageRun};
constexpr std::uint32_t kPartyStates[3] = {bof3::addr::BattleWin_PartyRowSlideIn, bof3::addr::BattleWin_PartyRowDraw, kBareRet.v};
constexpr std::uint32_t kCrossStates[3] = {bof3::addr::BattleWin_CrossGrow, bof3::addr::BattleWin_CrossFrame, kBareRet.v};
constexpr std::uint32_t kLabelStates[3] = {kBareRet.v, bof3::addr::BattleWin_LabelFrame, kBareRet.v};
constexpr std::uint32_t kBannerStates[3] = {kBareRet.v, bof3::addr::BattleWin_BannerFrame, kBareRet.v};
constexpr std::uint32_t kEnemyStates[4] = {bof3::addr::BattleWin_EnemyGaugeOpen, bof3::addr::BattleWin_EnemyGaugeFrame,
                                           bof3::addr::BattleWin_EnemyTargetFrame, kBareRet.v};
constexpr std::uint32_t kMemberStates[3] = {bof3::addr::BattleWin_MemberGaugeOpen, bof3::addr::BattleWin_MemberGaugeWait,
                                            bof3::addr::BattleWin_MemberTargetFrame};

}  // namespace at

struct Callees {
    // ours already, by name
    void (__cdecl* party_status)(int, int);                          // BattleWin_DrawPartyStatus 0x442FA0
    void (__cdecl* command_cross)(int, int);                         // BattleWin_DrawCommandCross 0x4432F0
    void (__cdecl* command_label)(unsigned);                         // BattleWin_DrawCommandLabel 0x4439A0
    void (__cdecl* small_box)(int, int);                             // BattleWin_DrawSmallBox 0x443740
    void (__cdecl* medium_box)(int, int);                            // BattleWin_DrawMediumBox 0x443870
    void (__cdecl* target_enemy)(int, int, unsigned);                // BattleWin_DrawTargetEnemy 0x443B10
    void (__cdecl* enemy_status)(int, int, unsigned);                // BattleWin_DrawEnemyStatus 0x443D90
    void (__cdecl* target_member)(int, int, unsigned);               // BattleWin_DrawTargetMember 0x443F60
    void (__cdecl* flag_advance)();                                  // Window_FlagAndAdvance 0x5979E0
    void (__cdecl* restore_back)();                                  // Window_RestoreAndBack 0x597A00
    unsigned (__cdecl* dispatch_kind)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned,
                                      unsigned);                     // Window_DispatchKind 0x597A30
    unsigned char (__cdecl* glyph_count)(const unsigned char*);      // Text_GlyphCount 0x597F40
    const unsigned char* (__cdecl* text_draw_at)(int, int, int, int, const unsigned char*);  // Text_DrawAt 0x516B30
    void (__cdecl* icon)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);  // Menu_DrawIcon 0x5903F0
    unsigned char (__cdecl* actor_is_out)(unsigned);                 // Battle_ActorIsOut 0x4456C0
    unsigned char (__cdecl* return_true)();                          // Battle_ReturnTrue 0x449E00
    // the stack tables' entries, as addresses
    std::uint32_t kinds[8];
    std::uint32_t party[3];
    std::uint32_t cross[3];
    std::uint32_t label[3];
    std::uint32_t banner[3];
    std::uint32_t enemy[4];
    std::uint32_t member[3];
};

extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=battle_win_states: the start-up fuzz, battle_win_states_fuzz.cpp.
// Clones every original before BattleWinStates_Inject patches it.
void SelfTest();

}  // namespace battle_win_states
