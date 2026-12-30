// Internal to battle_result.cpp and battle_result_fuzz.cpp: every call the
// battle result makes, through pointers, so that the start-up fuzz can stand
// recording functions in for them - for the originals' copies and for ours
// alike. docs/battle_result.md.
//
// Three dispatches are not calls to a named function:
//   - BattleResult_LevelUpStep 0x431B60 and BattleResult_RewardStep 0x431D50
//     are `jmp [eax * 4 + table]` stubs on the byte 0x904AA4, through the
//     .data tables 0x64AFC0 (two entries) and 0x64AFC8 (four). Ours calls
//     through the same .data dword, re-read each time; the fuzz swaps the
//     entries for recorders.
//   - BattleResultWin_ExpState 0x598570 and BattleResultWin_ZennyState
//     0x5986C0 build a two-entry table on their own stack (`mov [esp + k],
//     imm32`) and call `[esp + eax * 4]` by the window record's byte +3; the
//     tables are `exp_window` and `zenny_window` below, and the fuzz re-aims
//     the copies' immediates.
// Addresses of functions no group owns, or other groups own (the round's
// cross-group rule, docs/takeover-queue-round8.md), are raw here and never
// bound by name - except the three round twelve's group BE1 took
// (kCountMembers, kZennyBonus, kLevelUpPending, docs/battle_e1.md), whose
// constants name them with the value unchanged.
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

namespace battle_result {

namespace at {

// The battle's globals (PSX 0x801462E0..): the result's sub-phases.
// kPhase2: now BattleE4_Step3 (symbols.toml). u8: the result phase's step (0x64AFA0, 0x431910 dispatches it)
// kStep: now BattleE4_Step4 (symbols.toml). u8: the step within it (0x64AFAC / 0x64AFC0 / 0x64AFC8)
// kMember: now BossSb_Countdown (symbols.toml). u8: the party slot the level-up search is at
// kRoster: now BattleE1_Roster (symbols.toml). u8: that slot's roster index (0x4469D0's answer)
// kMode1: now BattleActions_Step (symbols.toml). u8: the battle's top-level mode bytes, 4 / 0 / 0 / 0 after the award
// kMode2: now BattleE4_Step2 (symbols.toml).
constexpr ::bof3::image::Va kPartyCount{0x904AB0};   // u8: party slots in the fight (PSX 0x801462EC)
constexpr ::bof3::image::Va kDropCount{0x904AE7};    // u8 (PSX 0x80146323)
constexpr ::bof3::image::Va kBattleEnd{0x904AE8};    // u8: |= 0x20 when a level-up was found
// kExpTotal: now Battle_ExpTotal (symbols.toml). dword (PSX 0x80146328)
// kZennyTotal: now BattleFlow_ZennyTotal (symbols.toml). dword (PSX 0x8014632C)
constexpr ::bof3::image::Va kDropItems{0x904AF4};    // u16 x 16: category << 8 | item (PSX 0x80146330)
constexpr ::bof3::image::Va kDropCounts{0x904B14};   // u8 x 16 (PSX 0x80146350)
constexpr ::bof3::image::Va kTickStep{0x904B70};     // u16: EXP / zenny counted per frame (PSX 0x801463AC)
// kBankIndex: now Game_AreaNumber (symbols.toml). u16: Snd_LoadBankFile(this + 3) after the setup
// kPartySet: now PartySet_Current (symbols.toml). u8: PartySet_Select's current set (bit 7 its mode-0 mark)
// kPartyZenny: now Party_Zenny (symbols.toml). dword: the party's zenny (Zenny_Add 0x591BE0 adds into it)
constexpr ::bof3::image::Va kMsgCurrent{0x93B8E4};   // const unsigned char*: the battle message Msg_SystemPtr gave
// The text records (Text_Records, 32 bytes each): record 0 the number the
// messages substitute, record 2 the windows' scratch.
constexpr ::bof3::image::Va kText0{0x904CE0};
constexpr ::bof3::image::Va kText2{0x904D20};
// Input (docs/input-script.md): the held and the newly pressed buttons.
// kHeld: now Input_Held (symbols.toml). u16 Input_Held
// kPressed: now Input_Pressed (symbols.toml). u16 Input_Pressed
// The party's working records (Party_Members + 0x80, 0x14C each): +0 the name,
// +9 the character id, +0xA the level.
constexpr ::bof3::image::Va kMembers{0x802DC0};
constexpr std::uint32_t kMemberSize = 0x14C;
// The window records (0x803160 + 36 n, Window_Alloc 0x59E2D0): +0 taken,
// +1 kind, +2 the kind handler's state, +3 its step; +4 / +6 x / y words,
// +9 the height. Slot 1 is the EXP / zenny window, slot 0x15 the drops'.
// kWindows: now WindowRecords (symbols.toml).
constexpr std::uint32_t kWindowSize = 36;
// kWindowCurrent: now BattleWinStates_Current (symbols.toml). the record the window task is running
// Constant data in .data / .rdata.
constexpr ::bof3::image::Va kFormatD{0x5E10C0};      // "%d"
// kFormat2d: now Boss26Fx_CountFormat (symbols.toml). "%2d"
constexpr ::bof3::image::Va kFormat6d{0x66AF34};     // "%6d"
constexpr ::bof3::image::Va kFormat7d{0x64ADDC};     // "%7d"
constexpr ::bof3::image::Va kZennyUnit{0x66A31C};    // the text after the zenny amount
// The dispatch tables (symbols.toml [[data]]).
constexpr ::bof3::image::Va kExpSteps{0x64AFAC};     // 5 entries, by 0x904AA4, under 0x431920 (group CC's stub)
// kLevelUpSteps: now BattleResult_LevelUpSteps (symbols.toml). 2 entries, by 0x904AA4, BattleResult_LevelUpStep's
// kRewardSteps: now BattleResult_RewardSteps (symbols.toml). 4 entries, by 0x904AA4, BattleResult_RewardStep's

}  // namespace at

// Callees with no name in symbols.gen.h, called by address.
constexpr ::bof3::image::CodeVa kCountMembers{bof3::addr::BattleResult_CountExpShares};   // 0x4319B0 (round twelve BE1's; the value unchanged, so the fuzz's keys stand), u8: party slots not out (Battle_ActorIsOut) whose dword Party_Members +0x134 lacks 0x400
constexpr ::bof3::image::CodeVa kZennyBonus{bof3::addr::BattleResult_ZennyBonus};       // 0x431FE0 (BE1's), u8: 1 when a slot not out holds 7 in byte +0x16 or +0x17 of its 0x802DC0 record
constexpr ::bof3::image::CodeVa kAddExp{bof3::addr::BattleResult_AddExp};         // 0x4468B0, group R3B's (round fourteen; the same value): PSX BattleResult_AddExp 0x801DD564 (the sibling's)
constexpr ::bof3::image::CodeVa kRosterIndex{bof3::addr::CharId_ToRosterIndex};    // 0x4469D0, R3B's (the same value): PSX CharId_ToRosterIndex 0x801DD774 (the sibling's): the byte at 0x66972C + id, 7 is 0
constexpr ::bof3::image::CodeVa kLevelUpPending{bof3::addr::Char_LevelUpGain};          // 0x432170 (BE1's; what 0), u16: non-zero when the roster index has a level to gain (PSX 0x801EF92C)
constexpr ::bof3::image::CodeVa kLevelUp{bof3::addr::Char_LevelUp};        // the PSX Char_LevelUp's place in BattleResult_Setup (the sibling's)
constexpr ::bof3::image::CodeVa kAddZenny{bof3::addr::Zenny_Add};       // Zenny_Add: 0x904058 += n (0x904138 too when the flag is 0), capped 9,999,999
constexpr ::bof3::image::CodeVa kDrawFrame{bof3::addr::BattleResultWin_DrawFrame};   // 0x5982D0, group BE7's (round twelve; the same value): the result windows' frame (x, y, w, h), each read as a word
constexpr ::bof3::image::CodeVa kExpToNext{bof3::addr::BattleResultWin_ExpToNext};   // 0x598810, group R2G's (round fourteen; the same value): by its reads, the EXP a party slot still needs for its next level, 0 at none (hypothesis)

using Handler = void (__cdecl*)();

struct Callees {
    // BattleResultWin_ExpState's stack table, as the original's immediates:
    // 0x5986F0 (BattleResultWin_NextStep), 0x5985A0 (BattleResultWin_DrawExp)
    Handler exp_window[2];
    // BattleResultWin_ZennyState's: 0x5986F0, 0x598700 (BattleResultWin_DrawZenny)
    Handler zenny_window[2];
    // Capcom's and other modules'
    unsigned char (__cdecl* count_members)();
    unsigned char (__cdecl* zenny_bonus)();
    void (__cdecl* add_exp)(unsigned);
    unsigned char (__cdecl* roster_index)(unsigned);
    unsigned (__cdecl* level_up_pending)(unsigned, unsigned);
    void (__cdecl* level_up)(unsigned);
    unsigned char (__cdecl* add_zenny)(unsigned, unsigned);
    void (__cdecl* draw_frame)(int, int, int, int);
    unsigned (__cdecl* exp_to_next)(unsigned);
    int (*crt_sprintf)(char*, const char*, ...);
    const unsigned char* (__cdecl* msg_system)(unsigned);
    void (__cdecl* party_set_select)(unsigned, unsigned);
    unsigned (__cdecl* window_alloc)(unsigned, unsigned);
    int (__cdecl* file_load_done)();
    void (__cdecl* snd_load_bank)(unsigned);
    // the original pushes a fourth argument, 0 (the PSX's four), which ours reads not
    unsigned char (__cdecl* inventory_add)(unsigned, unsigned, unsigned, unsigned);
    const unsigned char* (__cdecl* text_draw_at)(int, int, int, int, const unsigned char*);
    void (__cdecl* text_draw_font12)(int, int, int, const unsigned char*);
    void (__cdecl* draw_medium_box)(int, int);
};

extern const Callees kOriginals;
extern Callees g;

// The start-up fuzz (battle_result_fuzz.cpp): clones every function of this
// file with each call out re-aimed at a recording stand-in, the two stack
// tables' immediates re-aimed in the copies and the two .data tables' entries
// swapped, runs ours against the clones from the same random state, and ends
// the process through bof3::Fatal on any difference.
void SelfTest();

}  // namespace battle_result
