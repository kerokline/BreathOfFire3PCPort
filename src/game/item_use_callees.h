// Internal to item_use.cpp and item_use_fuzz.cpp: the addresses the field
// menu's item effects touch that have no name in symbols.toml, and every call
// they make - through pointers, so that the start-up fuzz can stand recording
// functions in for them, for the originals' copies and for ours alike. Most
// callees are ours in this module (the character-stat helpers under the
// handlers); through the pointers each function is still tested alone.
// docs/item-use.md.
//
// Three dispatches are not calls to a named function:
//   - ItemUse_Dispatch calls through ItemUse_Handlers 0x658DB0, a table in
//     .data; ours reads it as the original does, and the fuzz swaps its 34
//     entries for recorders.
//   - MsgBox_ChoiceCommit / MsgBox_MenuCommit call through the area
//     descriptor's +0x34 (a table of handlers per choice id); the fuzz points
//     Area_Descriptors at descriptors of its own.
//   - MsgBox_SystemChoice 0x498A30 (Capcom's) reaches the sixteen
//     MsgBox_SysChoice8x through a table on its own stack; they take no
//     arguments and call nothing, so each is tested alone.
#pragma once

#include <cstdint>

#include "common/image_base.h"

#include "bof3/symbols.gen.h"

namespace item_use {

namespace at {

// kCharRecords: now CharacterRecords (symbols.toml). CharacterRecords (a block), stride 0xA4
constexpr std::uint32_t kCharStride = 0xA4;
constexpr ::bof3::image::Va kWorkRecords{0x802DC0};   // member i's working copy of its character record,
constexpr std::uint32_t kWorkStride = 0x14C;       // 0x14C apart (PartyWorkingRecords' stride)
// A record's fields (the PSX record's offsets + 4, docs/item-use.md section 2).
constexpr unsigned kStatus = 0x10;      // u16 status bits
constexpr unsigned kHp = 0x18;          // u16
constexpr unsigned kAp = 0x1A;          // u16
constexpr unsigned kHpScale = 0x1E;     // u8, Char_RecalcStats' max-HP scale
constexpr unsigned kMaxHp = 0x20;       // u16, effective
constexpr unsigned kMaxAp = 0x22;       // u16, effective
constexpr unsigned kRecordBytes = 0xA4;

// kPartyLists: now Cond_Flags[0xd2] (symbols.toml). Party_Count's 3-byte lists (move_cmds_callees.h)
// kMemberRecord: now Character_IndexById (symbols.toml). u8 per party entry: its record index (Character_IndexById)
constexpr ::bof3::image::Va kItemFlags{0x656B38};     // NameTable_Consumables + 0x10: each record's flags byte
constexpr std::uint32_t kItemStride = 22;
// kStoryFlags: now Cond_Flags[0xa0] (symbols.toml). Cond_Flags + 0xA0 (title-states.md section 3)
// ItemUse_FaerieTiara's cells.
// kMenuState: now FieldS_State (symbols.toml). u8, set to 0xA
constexpr ::bof3::image::Va kTiaraCount{0x905B61};    // u8, 0xB9 less the clear flags counted
// kLeaderXZ: now Party_Members[0].x (symbols.toml). two dwords (Party_Members +0x34 / +0x38)
// kReturnPoint: now ReturnPoint_X (symbols.toml). two dwords, then the area word at 0x904150
constexpr ::bof3::image::Va kWaterJug{0x90405F};      // u8, set to 0xF0
// The message box (msgbox_callees.h names the same cells).
// kSubState: now ItemUse_SubState (symbols.toml). u8
constexpr ::bof3::image::Va kMessage{0x7DEE48};       // u16
// kColorHigh: now ItemUse_ColorHigh (symbols.toml). u8
// kChoiceId: now ItemUse_ChoiceId (symbols.toml). u8
constexpr ::bof3::image::Va kCursor{0x7DEE67};        // s8 as the system choices read it
constexpr ::bof3::image::Va kWindow0State{0x803163};  // u8
// kWindow1State: now Window1_State (symbols.toml). u8
constexpr ::bof3::image::Va kSysMessages{0x658F08};   // u16 pairs, 4 bytes per system choice id
// kSysFlag: now FieldS_Answer (symbols.toml). u8, choice 0x80's answer
constexpr ::bof3::image::Va kSysCounter{0x903848};    // u8, MoveScript variable 3 (move_cmds' kCounters)
// Input_AutoRepeat's two words.
// kRepeatTimer: now ItemUse_RepeatTimer (symbols.toml). u16
constexpr ::bof3::image::Va kRepeatLatch{0x7E01B8};   // u16

}  // namespace at

constexpr ::bof3::image::CodeVa kSystemChoice{bof3::addr::MsgBox_SystemChoice};  // MsgBox_SystemChoice (docs/item-use.md)
constexpr ::bof3::image::CodeVa kInventoryAdd{bof3::addr::Inventory_Add};  // Inventory_Add; called with a fourth dword it does not read

using Handler = unsigned char (__cdecl*)(unsigned, unsigned);
using Choice = void (__cdecl*)();

struct Callees {
    unsigned char (__cdecl* heal_hp)(unsigned, unsigned, unsigned);                  // Char_HealHp (ours)
    unsigned char (__cdecl* heal_ap)(unsigned, unsigned, unsigned);                  // Char_HealAp (ours)
    unsigned char (__cdecl* clear_status)(unsigned, unsigned, unsigned);             // Char_ClearStatus (ours)
    unsigned char (__cdecl* add_cap999)(unsigned short*, unsigned);                  // Stat_AddCap999 (ours)
    unsigned char (__cdecl* add_cap99)(unsigned char*, unsigned);                    // Stat_AddCap99 (ours)
    short (__cdecl* add_clamped)(unsigned short*, unsigned);                         // Stat_AddClamped (ours)
    int (__cdecl* party_count)(unsigned);                                            // Party_Count (field_event.cpp)
    int (__cdecl* rand)();                                                           // Rand, the CRT's
    void (__cdecl* recalc)(unsigned char*);                                          // Char_RecalcStats, Capcom's
    unsigned char (__cdecl* inventory_add)(unsigned, unsigned, unsigned, unsigned);  // Inventory_Add, four pushed
    unsigned char (__cdecl* flags_test)(const unsigned char*, unsigned);             // Flags_Test (event_script.cpp)
    void (__cdecl* system_choice)();                                                 // MsgBox_SystemChoice, Capcom's
};

extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=item_use: the start-up fuzz, item_use_fuzz.cpp. Clones every
// original before ItemUse_Inject patches it.
void SelfTest();

}  // namespace item_use
