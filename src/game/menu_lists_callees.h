// Internal to menu_lists.cpp and menu_lists_fuzz.cpp: every call the field
// menu and the list draws make, through pointers, so that the start-up fuzz
// can stand recording functions in for them - for the originals' copies and
// for ours alike. docs/menu_lists.md.
//
// Eight of the twenty dispatch through a code-pointer table in .data, read
// afresh and unchecked, as the originals do (`jmp` / `call [index * 4 +
// table]`): FieldMenu_Run through 0x6672B4 by the menu state, FieldMenu_TopBar
// through 0x6672D8 by the step, MenuList_Run through 0x66AF94 by the window
// record's kind, and the five kinds through their state tables by the
// record's state. Those tables are not in Callees: the fuzz swaps their
// entries in .data for recorders, which both sides then reach.
//
// Addresses of other groups' functions (the round's cross-group rule,
// docs/takeover-queue-round8.md) are raw here and never bound by name.
#pragma once

#include <cstdint>

#include "common/image_base.h"

#include "bof3/symbols.gen.h"   // bof3::addr:: for the constants rebound to their names

namespace menu_lists {

namespace at {

// The field menu's state block (docs/menu-screens.md section 1).
// kMenu: now BattleE1_Mode (symbols.toml). u8 state (the dword's low byte picks FieldMenu_Run's entry)
// kStep: now FieldS_State (symbols.toml). u8 step inside a state
constexpr ::bof3::image::Va kCountdown{0x929F04};     // u8 the open / close countdown
// kCursor: now MenuLists_Cursor (symbols.toml). u8 the top bar's cursor, 0..6
// kOpenedAt: now FieldMenu_DirectTactics (symbols.toml). u8: 1 opens the menu straight on state 5, step 5
// kPartyChanged: now MenuLists_PartyChanged (symbols.toml). u8: set when a member of the party left it
// kMemberCount: now Field_MemberCount (symbols.toml). Field_MemberCount (u8)
// The party (area_entry_callees.h, battle_draw_callees.h): three bytes of
// characters, then three of the reserve; 0xFF is none.
// kParty: now Cond_Flags[0xd2] (symbols.toml).
// kReserve: now Cond_Flags[0xd5] (symbols.toml).
constexpr ::bof3::image::Va kReserveData{0x9045FC};   // 3 bytes a reserve slot, kept with its member
// kMoney: now Party_Zenny (symbols.toml). dword, Menu_DrawMoneyBox's value
constexpr ::bof3::image::Va kCampFlag{0x904152};      // u8 (hypothesis: "camping allowed anywhere")
constexpr ::bof3::image::Va kMemberRecord{0x66972C};  // u8 by character: its record (Character_IndexById)
// kCharRecords: now CharacterRecords (symbols.toml). 0xA4 bytes each
constexpr std::uint32_t kCharRecordSize = 0xA4;
// kColour: now Config_WindowColour (symbols.toml). Config's window colour byte
// kBackground: now Config_Background (symbols.toml). Config's "Background" byte
// The party as the menu opened on it (FieldMenu_Open), for
// FieldMenu_ReconcileParty to compare the party it closes on against.
constexpr ::bof3::image::Va kSavedParty{0x6BDF98};
constexpr ::bof3::image::Va kSavedReserve{0x6BDF9B};
// The window records (WindowRecords, docs/window-task.md section 3).
// kRecords: now WindowRecords (symbols.toml).
constexpr std::uint32_t kRecordSize = 0x24;
constexpr ::bof3::image::Va kRecordsEnd{0x803478};
// kCurrent: now BattleWinStates_Current (symbols.toml). dword: the record the window layer is running
// kMemberPanels: now WindowRecords[4] (symbols.toml). record 4: the first member panel
constexpr ::bof3::image::Va kMoneyWindow{0x80325C};   // record 7
constexpr ::bof3::image::Va kTimeWindow{0x803280};    // record 8
constexpr ::bof3::image::Va kIconWindow{0x8032A4};    // record 9, the top bar's icons
constexpr ::bof3::image::Va kTitleWindow{0x8032C8};   // record 10, the screen title
// kObjTrio: now Party_Members (symbols.toml). the party's working records; Sprite_Current for the gateway test
// Field_InputFlags, Game_AreaNumber, Game_Step, Input_Pressed and the
// confirm / cancel words are bound in symbols.gen.h; read here by address
// through the same helpers as the rest.
// kInputFlags: now Field_InputFlags (symbols.toml).
// kArea: now Game_AreaNumber (symbols.toml).
// kGameStep: now Game_Step (symbols.toml).
// kPressed: now Input_Pressed (symbols.toml).
// kConfirm: now Field_ConfirmButtons (symbols.toml).
// kCancel: now Field_CancelButtons (symbols.toml).
// kCampChosen: now MenuLists_CampChosen (symbols.toml). u8 = 1 when Camp is taken
// The .data tables (symbols.toml [[data]]).
// kStates: now FieldMenu_States (symbols.toml). FieldMenu_States, 9
// kTopBarSteps: now FieldMenu_TopBarSteps (symbols.toml). FieldMenu_TopBarSteps, 3
// kTitleIds: now FieldMenu_TitleIds (symbols.toml). FieldMenu_TitleIds, 7 bytes
// kIconIds: now FieldMenu_IconIds (symbols.toml). FieldMenu_IconIds, 7 bytes
// kKinds: now MenuList_Kinds (symbols.toml). MenuList_Kinds, 21
// kPanelStates: now MenuList_PanelStates (symbols.toml). MenuList_PanelStates, 11
// kMoneyStates: now MenuList_MoneyStates (symbols.toml). MenuList_MoneyStates, 3
// kTimeStates: now MenuList_TimeStates (symbols.toml). MenuList_TimeStates, 3
// kIconStates: now MenuList_IconStates (symbols.toml). MenuList_IconStates, 3
// kTitleStates: now MenuList_TitleStates (symbols.toml). MenuList_TitleStates, 3
// The two slide bounds of DIV-0041's faster slide (widescreen.cpp g_slides):
// ours reads each as widescreen.cpp holds it (Capcom's at every width).
constexpr std::uint32_t kLeftOffBound = 0x59A586;  // imm32 of `mov ecx, -200` in 0x59A580
constexpr std::uint32_t kRightOffBound = 0x59A5E6; // imm32 of `mov ecx, 0x140` in 0x59A5E0

}  // namespace at

// Callees with no name in symbols.gen.h: other groups' functions this round,
// or no group's, called by address.
constexpr ::bof3::image::CodeVa kExitGateway{bof3::addr::Field_GatewayExit};   // u8(): an exit from the gateway tables (event_ops_callees.h); no group
constexpr ::bof3::image::CodeVa kCampCell{bof3::addr::FieldMenu_CampAllowedCell};   // 0x589FB0, R2D's (rest_2d.cpp): u8(): 1 unless Party_Members's cell is 0xA0 / 0xA1 / 0xAF / 0x91 (AreaMap_ByteAt & 0xF0)
constexpr ::bof3::image::CodeVa kMemberBody{bof3::addr::Menu_DrawMemberStatus};    // group DD's: a member's panel (x, y, record, flag, 0)
constexpr ::bof3::image::CodeVa kMemberFace{bof3::addr::Menu_DrawCell8};    // group DD's: an 8 x 8 cell SPRT (x, y, u / 8, v / 8, clut, shade)
constexpr ::bof3::image::CodeVa kTimeBox{bof3::addr::Menu_DrawPlayTime};       // group DD's: the play-time box (x, y)

struct Callees {
    // ours, in this file
    void (__cdecl* place_windows)();                        // FieldMenu_PlaceWindows 0x589E60
    void (__cdecl* reconcile)();                            // FieldMenu_ReconcileParty 0x589FE0
    void (__cdecl* draw_member)(unsigned char*);            // MenuList_DrawMemberPanel 0x599B90
    // other modules' and Capcom's
    void (__cdecl* backdrop)(unsigned);                     // Menu_DrawBackdrop
    void (__cdecl* recalc_stats)(unsigned char*);           // Char_RecalcStats
    int (__cdecl* party_count)(unsigned);                   // Party_Count
    unsigned char (__cdecl* exit_gateway)();                // 0x531820
    unsigned char (__cdecl* camp_cell)();                   // 0x589FB0
    unsigned (__cdecl* auto_repeat)(unsigned);              // Input_AutoRepeat
    void (__cdecl* sound)(unsigned short);                  // Sound_PlayEffect
    void (__cdecl* window_reset)();                         // Window_ResetAll
    void (__cdecl* member_body)(int, int, unsigned, unsigned, int);                        // 0x573560
    void (__cdecl* draw_mode)(unsigned char*, int, int, unsigned, std::uint32_t);        // Gpu_SetDrawMode
    void (__cdecl* commit)(unsigned, unsigned);                                           // Gfx_CommitPrim
    unsigned (__cdecl* get_clut)(int, int);                                               // Gpu_GetClut
    void (__cdecl* member_face)(int, int, unsigned, unsigned, unsigned, unsigned);        // 0x5744B0
    void (__cdecl* money_box)(int, int, int, unsigned);                                   // Menu_DrawMoneyBox
    void (__cdecl* time_box)(int, int);                                                   // 0x5746C0
    void (__cdecl* icon)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);     // Menu_DrawIcon
    void (__cdecl* title_box)(int, int, int, int, int);                                   // Menu_DrawTitleBox
    const unsigned char* (__cdecl* msg)(unsigned);                                        // Msg_SystemPtr
    unsigned char (__cdecl* char_count)(const unsigned char*);                            // Text_CharCount
    const unsigned char* (__cdecl* text)(int, int, int, int, const unsigned char*);       // Text_DrawAt
};

extern const Callees kOriginals;
extern Callees g;

// The start-up fuzz (menu_lists_fuzz.cpp): clones all twenty with every call
// out re-aimed at a recording stand-in and every .data dispatch table's
// entries swapped for recorders, runs ours against the clones from the same
// random state, and ends the process through bof3::Fatal on any difference.
void SelfTest();

}  // namespace menu_lists
