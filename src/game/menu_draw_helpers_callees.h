// Internal to menu_draw_helpers.cpp and menu_draw_helpers_fuzz.cpp: the
// addresses the group's functions read that have no name of their own, and
// every call they make - through pointers, so that the start-up fuzz can stand
// recording functions in for them, for the originals' copies and for ours
// alike. Every callee is already ours (other modules'); none belongs to another
// group of the round.
//
// The dispatches are not calls to a named function: two `jmp [table + kind *
// 4]` stubs (record byte +2) and eleven `call [table + step * 4]` (record byte
// +3), all through .data tables named in symbols.toml ([[data]]). Ours reads
// the same .data dword at the moment the original does, unbounded as the
// original is; the fuzz swaps the tables' entries for recorders.
// docs/menu_draw_helpers.md.
#pragma once

#include <cstdint>

#include "common/image_base.h"

#include "bof3/symbols.gen.h"

namespace menu_draw_helpers {

using U = std::uint32_t;

namespace at {

// kRecords: now WindowRecords (symbols.toml). 22 window records of 0x24 bytes (Window_Alloc 0x59E2D0)
constexpr ::bof3::image::Va kRecordsEnd{0x803478};
// kCurrent: now BattleWinStates_Current (symbols.toml). dword: the record Field_RunTaskRecords is running
// kColour: now Config_WindowColour (symbols.toml). s8: the window colour (Config), a CLUT row
// kZenny: now Party_Zenny (symbols.toml). dword: the party's zenny
// kPartyList: now Cond_Flags[0xd2] (symbols.toml). u8 x 3: the party's members, in order
// u8 per member id: its character record (the byte item_use.cpp and
// battle_draw read; symbols.toml calls it Character_IndexById, a
// hypothesis this group does not own - docs/menu_draw_helpers.md section 6).
// kMemberRecord: now Character_IndexById (symbols.toml).
// The imm32 of MenuWin_SlideOutLeft's `mov ecx, 0xFFFFFF6A` (-150) at
// 0x59B445: the bound Widescreen_Inject (DIV-0041) widens in place. Ours reads
// it back, so the divergence survives the takeover.
constexpr U kSlideLeftMov = 0x59B445;
constexpr U kSlideLeftBound = 0x59B446;

}  // namespace at

// The dispatch tables (symbols.toml [[data]], by the name in each comment).
namespace table {
// kHandler7Kinds: now Window_Handler7KindTable (symbols.toml). Window_Handler7KindTable, 19, by +2
// kHandler8Kinds: now Window_Handler8KindTable (symbols.toml). Window_Handler8KindTable, 6, by +2
// kTitleSteps: now ShopWin_TitleSteps (symbols.toml). ShopWin_TitleSteps, 3, by +3
// kButtonsSteps: now ShopWin_ButtonsSteps (symbols.toml). ShopWin_ButtonsSteps, 3
// kMoneySteps: now ShopWin_MoneySteps (symbols.toml). ShopWin_MoneySteps, 3
// kCursorWidths: now ShopWin_CursorBoxWidths (symbols.toml). ShopWin_CursorBoxWidths, u16 x 2, by +0xA
// kMemberSteps: now ShopWin_MemberStatsSteps (symbols.toml). ShopWin_MemberStatsSteps, 5
// kEquipSteps: now ShopWin_EquipSteps (symbols.toml). ShopWin_EquipSteps, 3
// kBuyListSteps: now ShopWin_BuyListSteps (symbols.toml). ShopWin_BuyListSteps, 4
// kItemListSteps: now ShopWin_ItemListSteps (symbols.toml). ShopWin_ItemListSteps, 3
// kBattleItemSteps: now BattleMenuWin_ItemListSteps (symbols.toml). BattleMenuWin_ItemListSteps, 5
// kBattleSkillSteps: now BattleMenuWin_AbilityListSteps (symbols.toml). BattleMenuWin_AbilityListSteps, 3
}  // namespace table

struct Callees {
    void (__cdecl* title_box)(int, int, int, int, int);                      // Menu_DrawTitleBox 0x574AB0
    const unsigned char* (__cdecl* msg_system)(unsigned);                     // Msg_SystemPtr 0x497740
    const unsigned char* (__cdecl* text_draw_at)(int, int, int, int, const unsigned char*);  // Text_DrawAt 0x516B30
    void (__cdecl* button_row)(int, int, int, int, int);                     // Menu_DrawButtonRow 0x574890
    void (__cdecl* money_box)(int, int, int, unsigned);                      // Menu_DrawMoneyBox 0x574610
    void (__cdecl* cursor_box)(int, int, int, int, int, int);                // Menu_DrawCursorBox 0x573CE0
    void (__cdecl* member_stats)(int, int, unsigned, unsigned, unsigned);    // Shop_DrawMemberStats 0x575430
    void (__cdecl* equip_panel)(int, int, unsigned);                         // Menu_DrawEquipPanel 0x573A80
    void (__cdecl* buy_list)(unsigned char*);                                // Shop_DrawBuyList 0x59B580
    void (__cdecl* buy_detail)(unsigned char*);                              // Shop_DrawBuyDetail 0x59B820
    void (__cdecl* item_list)(unsigned char*);                               // Menu_DrawItemList 0x5759C0
    void (__cdecl* sell_detail)(unsigned char*);                             // Shop_DrawSellDetail 0x59BBC0
    void (__cdecl* hand)(int, int, int);                                     // Menu_DrawHand 0x5905D0
    void (__cdecl* battle_items)(unsigned char*);                            // BattleMenu_DrawItemList 0x59CD00
    void (__cdecl* battle_skills)(unsigned char*);                           // BattleMenu_DrawAbilityList 0x59D200
    U slide_left_bound;   // where MenuWin_SlideOutLeft reads its bound: at::kSlideLeftBound
};
extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=menu_draw_helpers: the start-up fuzz, menu_draw_helpers_fuzz.cpp.
// Clones every original before MenuDrawHelpers_Inject patches it.
void SelfTest();

}  // namespace menu_draw_helpers
