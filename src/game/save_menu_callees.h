// Internal to save_menu.cpp and save_menu_fuzz.cpp: the addresses the save and
// load menus, the inn, the shop's price helpers and the sound stream touch,
// and every call they make - through pointers, so that the start-up fuzz can
// stand recording functions in for them, for Capcom's copies and for ours
// alike. docs/save-menu.md.
//
// Calls into other groups' functions go through raw addresses here (the rule
// for calls across groups, docs/takeover-queue-round6.md): the window pieces
// of group Y (0x57CF60, 0x5762D0, 0x575690, 0x574AB0, 0x576960, 0x573CE0,
// 0x5749F0, Menu_YesNo 0x5747D0) and the stats helpers of group W
// (Menu_DrawHand 0x5905D0, Char_RecalcStats 0x590660, 0x5918E0, 0x591B60,
// Inventory_Add 0x590BB0).
#pragma once

#include <cstdint>

#include "common/image_base.h"
#include "bof3/symbols.gen.h"   // bof3::addr:: for the constants rebound to ours (round twelve)

namespace save_menu {

using U = std::uint32_t;

// --- Data, all Capcom's addresses (docs/save-menu.md section 2) -------------
namespace at {
// The title and load flow, task 0's mode 1 (0x588E88 calls it through 0x667294).
constexpr ::bof3::image::Va kGameStep{0x66C7EA};       // Game_Step, u16: the step 0x587DB0 dispatches on
constexpr ::bof3::image::Va kStepTable{0x6671F4};      // six code pointers, indexed by Game_Step unchecked
constexpr ::bof3::image::Va kMenuTable{0x66720C};      // fifteen, indexed by kFlowState unchecked (title menu)
constexpr ::bof3::image::Va kLoadTable{0x667228};      // = kMenuTable + 7 entries: the load menu's eight
constexpr ::bof3::image::Va kFlowState{0x6BDF86};      // u8: both menus' state
// kCursor: now SaveMenu_Cursor (symbols.toml). s8: the title menu's row
// kAnySave: now SaveMenu_AnySave (symbols.toml). u8: Save_ListFiles found something (three rows, not two)
constexpr ::bof3::image::Va kRowBright{0x6BDF90};      // u8[3]: each row's brightness
// kErrorText: now SaveMenu_ErrorText (symbols.toml). u8: the load error's message, 0x11 or 0x12 (+0xA6)
// kApplyDelay: now SaveMenu_ApplyDelay (symbols.toml). u8: frames before the loaded game is applied
// kDefaultPad: now SaveMenu_DefaultPad (symbols.toml). u8: Start held during the load - the default buttons
// kErrorKind: now SaveMenu_ErrorKind (symbols.toml). u32: 1 no save found, 2 a read or checksum failure
constexpr ::bof3::image::Va kCounter{0x929F04};        // u8: the menus' frame counter
constexpr ::bof3::image::Va kMenuFlags{0x7DEE44};      // u8: bit 1 set once the title frame is up
// kWaitWord: now Transition_Busy (symbols.toml). Transition_Busy, u16: a transition is running
constexpr ::bof3::image::Va kPressed{0x7E1BEC};        // Input_Pressed (read as a dword by 0x587FA0)
constexpr ::bof3::image::Va kHeld{0x7E1BE8};           // Input_Held (read as a dword)
constexpr ::bof3::image::Va kButtons{0x903580};        // the pad map, 0x12 bytes: menu +4, confirm +0xE, cancel +0x10
constexpr ::bof3::image::Va kConfirm{0x90358E};        // Field_ConfirmButtons, u16
// kCancel: now Field_CancelButtons (symbols.toml). Field_CancelButtons, u16
constexpr ::bof3::image::Va kSavedButtons{0x90469C};   // the pad map in the game block (block +0xCBC)
constexpr ::bof3::image::Va kSlot{0x9036D4};           // u32: the load / save cursor, 0..15
constexpr ::bof3::image::Va kSlotTop{0x8034D0};        // u32: the first of the three slots shown
// kAnswer: now FieldS_Answer (symbols.toml). u8: Menu_YesNo's answer
// kWindowStyle: now Config_Background (symbols.toml). u8, 0x575690's argument (block +0x7B)
// kWindowColor: now Config_WindowColour (symbols.toml). u8, the window frames' last argument (block +0x7A)
constexpr ::bof3::image::Va kPath{0x904BA0};           // char[]: the save file name built with 0x664068
constexpr ::bof3::image::Va kSaveName{0x664068};       // "BISLPS%02X.DAT"
constexpr ::bof3::image::Va kGameBlock{0x9039E0};      // the live game block, 0x10B0 bytes (save-interchange.md)
constexpr U kBlockBytes = 0x10B0;
constexpr ::bof3::image::Va kStaging{0x92A0E0};        // Save_Staging
constexpr ::bof3::image::Va kChecksum{0x92A150};       // Save_Staging + 0x70, u16
constexpr U kFileBytes = 0x12B0;
constexpr U kClearBytes = 0x1C00;       // what 0x5883C0 zeroes from Save_Staging
// kScriptFlags: now Field_ScriptFlags (symbols.toml). Field_ScriptFlags, u16
// kScriptFlagsSaved: now SaveMenu_ScriptFlagsSaved (symbols.toml). u8, block +0x74D
// 0x587DC0's field set-up.
// kScriptFlags2: now Field_ScriptFlags2 (symbols.toml). Field_ScriptFlags2
// kPartySet: now PartySet_Current (symbols.toml). u8, PartySet_Select's current set
constexpr ::bof3::image::Va kFieldState{0x905D98};     // Field_State
constexpr ::bof3::image::Va kSpriteCurrent{0x937F88};  // Sprite_Current
// kObjTrio: now Party_Members (symbols.toml). Party_Members
// kFlow9039D6: now SaveMenu_Flow9039D6 (symbols.toml). u8, cleared
// 0x5880E0, the new game.
// kNewGameByte: now Field_TailPhase (symbols.toml). u8, cleared
// kAreaNumber: now Game_AreaNumber (symbols.toml). Game_AreaNumber, u16
// kCondFlags: now Cond_Flags (symbols.toml). Cond_Flags: its first dword of every 8 bytes cleared
constexpr ::bof3::image::Va kCondFlagsEnd{0x904030};
// 0x5885D0, the loaded game applied.
// kMemberCount: now Field_MemberCount (symbols.toml). Field_MemberCount, u8
// kCondPointer: now Chapter_FlagRow (symbols.toml). u32
constexpr ::bof3::image::Va kCounters{0x903848};       // four MoveScript counters, u8
constexpr ::bof3::image::Va kPosition{0x8034E0};       // four dwords from the block's first 16 bytes
// 0x588800 and the growth rolls.
// kCharRecords: now CharacterRecords (symbols.toml). stride 0xA4
constexpr U kCharStride = 0xA4;
constexpr ::bof3::image::Va kGrowthTable{0x667248};    // 8 x {lo, hi, n}
constexpr ::bof3::image::Va kGrowthValues{0x667260};   // u8 per roll sum
constexpr ::bof3::image::Va kGrowth{0x903640};         // 8 x 5 bytes, written then cleared
constexpr ::bof3::image::CodeVa kGameTask{bof3::addr::Field_Task};       // task 0's body for a game
constexpr ::bof3::image::Va kMenuStates{0x929F02};     // 0x929F02, 0x929F03, 0x929F05 cleared
// The title menu's pieces.
// kPacketNext: now Gfx_PacketNext (symbols.toml). Gfx_PacketNext
constexpr ::bof3::image::Va kPieces{0x66726C};         // 10-byte records: u16 u, v, w, h, clut
constexpr U kRowWidths[3] = {0x5888E8, 0x5888ED, 0x5888F2};   // the imm8 of 0x5888D0's three movs (DIV-0014)
// The save menu's slots.
constexpr ::bof3::image::Va kSummaries{0x905BC0};      // 16 x 0x1C: the slot summaries; +0x15 the directory index or 0xFF
constexpr U kSummaryBytes = 0x1C;
// kDirectory: now Save_Directory (symbols.toml). Save_Directory, 16 x 0x18: name, size at +0x14
constexpr U kDirectoryBytes = 0x18;
constexpr ::bof3::image::Va kListPattern{0x65289C};    // "BISLPS??.DAT"
constexpr U kSummaryAt = 0xCA0;         // the summary's offset in a save file
// The sound banks and the stream.
constexpr ::bof3::image::Va kDatNames{0x64F368};       // Dat_FileNames
constexpr ::bof3::image::Va kDatFormat{0x652894};      // "DAT\%s"
constexpr ::bof3::image::Va kStreamKind{0x6BDE40};     // u32: id >> 12 of the last stream
// kStreamData: now SaveMenu_StreamData (symbols.toml). void *: the last stream's file
constexpr ::bof3::image::Va kStreamTables{0x6653B0};   // name tables per kind
constexpr ::bof3::image::Va kStreamFormat{0x666F9C};   // "SND\%s.DAT"
// kFadeCount: now Music_FadeCount (symbols.toml). Music_FadeCount
// kMusicTrack: now Music_Track (symbols.toml). Music_Track, u8
// kMusicBuffer: now Music_Buffer (symbols.toml). Music_Buffer, an IDirectSoundBuffer *
constexpr float kStreamVolume = 127.0f; // 0x42FE0000, pushed by 0x5879E0
// The CLUT strip.
// kClutStrip: now Gfx_ClutStrip (symbols.toml). Gfx_ClutStrip
// kClutSource: now Gfx_ClutStripSource (symbols.toml). Gfx_ClutStrip - 0x4000
// kClutDirty: now Gfx_ClutStripDirty (symbols.toml). Gfx_ClutStripDirty
// The inn.
constexpr ::bof3::image::Va kFlagsA{0x904654};   // Flags_Test bit arrays
constexpr ::bof3::image::Va kFlagsB{0x904657};
// kInnByte: now Master4_BattleCount (symbols.toml). u8, cleared below 0x1E
// The shop.
// kShopWindowByte: now ShopStates_ShopNumber (symbols.toml). u8 (the high byte of the word 0x929EC2)
constexpr ::bof3::image::Va kMembers{0x802E88};        // Field_Members: +0xC8 of each 0x14C working record
constexpr U kMemberStride = 0x14C;
constexpr U kDiscountItem = 0x1B;
// kChoiceCursor: now ShopStates_Choice (symbols.toml). u8: the save menu's three-way cursor
}  // namespace at

// --- Other groups' functions and Capcom's own, by address ---------------------
constexpr ::bof3::image::CodeVa kWindowFrame{bof3::addr::Menu_DrawBox};    // group Y: (x, y, w, h, 0, colour)
constexpr ::bof3::image::CodeVa kWindowBox{bof3::addr::Menu_DrawBorder};      // group Y: (x, y, w, h)
constexpr ::bof3::image::CodeVa kWindowBack{bof3::addr::Menu_DrawBackdrop};     // group Y: (style byte)
constexpr ::bof3::image::CodeVa kWindowFrame5{bof3::addr::Menu_DrawTitleBox};   // group Y: (x, y, w, h, colour byte)
constexpr ::bof3::image::CodeVa kSlotDraw{bof3::addr::Menu_DrawSaveSlot};   // 0x576960, FO: (slot, x, y, summary or 0)
constexpr ::bof3::image::CodeVa kSlotCursor{bof3::addr::Menu_DrawCursorBox};     // group Y: (x, y, w, h, flag, n)
constexpr ::bof3::image::CodeVa kItemPrice{bof3::addr::Item_BasePrice};      // group Y: (kind, item) -> price in ax
constexpr ::bof3::image::CodeVa kMenuYesNo{bof3::addr::Menu_YesNo};      // Menu_YesNo, group Y
constexpr ::bof3::image::CodeVa kDrawHand{bof3::addr::Menu_DrawHand};       // Menu_DrawHand, group W
constexpr ::bof3::image::CodeVa kRecalcStats{bof3::addr::Char_RecalcStats};    // Char_RecalcStats, group W
constexpr ::bof3::image::CodeVa kShopFlag{bof3::addr::KeyItem_Has};       // group W: (1) -> al
constexpr ::bof3::image::CodeVa kInventoryRemove{bof3::addr::Inventory_Remove};   // (kind, item, count, 0)
constexpr ::bof3::image::CodeVa kInventoryAdd{bof3::addr::Inventory_Add};   // Inventory_Add, group W; a fourth dword it does not read
constexpr ::bof3::image::CodeVa kFindFirst{0x5B979A};      // the CRT's _findfirst
constexpr ::bof3::image::CodeVa kFindNext{0x5B9867};       // the CRT's _findnext
constexpr ::bof3::image::CodeVa kTaskRestart{bof3::addr::Task_Restart};    // restarts the current task at an entry; never returns
constexpr ::bof3::image::CodeVa kVoicePlay{bof3::addr::SndStream_Play};      // a stream of kind 1 or more: plays the WAV file image
constexpr ::bof3::image::CodeVa kVoiceIsPlaying{bof3::addr::SndStream_IsPlaying};

struct Callees {
    // Files and the C runtime
    int (__cdecl* file_open)(const char*, int, int);          // File_Open (ours)
    int (__cdecl* file_size)(int);                             // File_Size (ours)
    int (__cdecl* file_seek)(int, int);                        // File_Seek (ours)
    unsigned (__cdecl* file_read)(int, void*, unsigned);       // File_Read (ours)
    void (__cdecl* file_close)(int);                           // File_Close (ours)
    void* (__cdecl* malloc)(unsigned);                         // Crt_malloc
    void (__cdecl* free)(void*);                               // Crt_free
    int (*sprintf)(char*, const char*, ...);           // Crt_sprintf
    std::int32_t (__cdecl* find_first)(const char*, void*);            // _findfirst
    int (__cdecl* find_next)(std::int32_t, void*);                     // _findnext
    int (__cdecl* rand)();                                     // Rand
    // Sound
    void (__cdecl* load_bank)(unsigned, const void*, unsigned);   // Snd_LoadBank (ours)
    void (__cdecl* play_effect)(unsigned short);                   // Sound_PlayEffect (ours)
    void (__cdecl* music_stop)();                              // Music_Stop (ours)
    void (__cdecl* music_start)(const void*, unsigned, int);   // Music_Start (ours)
    void (__cdecl* music_volume)(float);                       // Music_SetVolume (ours)
    int (__cdecl* music_playing)();                            // Music_IsPlaying (this module)
    void (__cdecl* voice_play)(const void*);                   // 0x5A7140
    int (__cdecl* voice_playing)();                            // 0x5A7200
    // Characters and the shop
    unsigned char (__cdecl* clear_status)(unsigned, unsigned, unsigned);   // Char_ClearStatus (ours)
    void (__cdecl* recalc)(unsigned char*);                    // Char_RecalcStats (W)
    unsigned char (__cdecl* flags_test)(const unsigned char*, unsigned);   // Flags_Test (ours)
    int (__cdecl* party_count)(unsigned);                      // Party_Count (ours)
    unsigned (__cdecl* item_price)(unsigned, unsigned);        // 0x5749F0 (Y)
    unsigned char (__cdecl* shop_flag)(unsigned);              // 0x5918E0 (W)
    unsigned char (__cdecl* inventory_remove)(unsigned, unsigned, unsigned, unsigned);   // 0x591B60
    unsigned char (__cdecl* inventory_add)(unsigned, unsigned, unsigned, unsigned);      // Inventory_Add (W)
    // Windows and text
    void (__cdecl* window_frame)(int, int, int, int, int, unsigned);   // 0x57CF60 (Y)
    void (__cdecl* window_box)(int, int, int, int);            // 0x5762D0 (Y)
    void (__cdecl* window_back)(unsigned);                     // 0x575690 (Y)
    void (__cdecl* window_frame5)(int, int, int, int, unsigned);   // 0x574AB0 (Y)
    void (__cdecl* slot_draw)(unsigned, int, int, const unsigned char*);   // 0x576960
    void (__cdecl* slot_cursor)(int, int, int, int, unsigned, int);        // 0x573CE0 (Y)
    unsigned char (__cdecl* yes_no)();                         // Menu_YesNo (Y)
    const unsigned char* (__cdecl* msg_ptr)(unsigned);         // Msg_SystemPtr (ours)
    const unsigned char* (__cdecl* text_draw)(int, int, int, int, const unsigned char*);   // Text_DrawAt (ours)
    void (__cdecl* draw_hand)(int, int, int);                  // Menu_DrawHand (W)
    unsigned (__cdecl* auto_repeat)(unsigned);                 // Input_AutoRepeat (ours)
    // Primitives
    void (__cdecl* set_tile)(unsigned char*);                  // Gpu_SetTile (ours)
    void (__cdecl* set_sprt)(unsigned char*);                  // Gpu_SetSprt (ours)
    void (__cdecl* set_semi)(unsigned char*, unsigned);        // Gpu_SetSemiTrans (ours)
    void (__cdecl* set_draw_mode)(unsigned char*, int, int, unsigned, std::uint32_t);   // Gpu_SetDrawMode (ours)
    unsigned (__cdecl* get_tpage)(unsigned, unsigned, int, int);   // Gpu_GetTPage (ours)
    unsigned (__cdecl* get_clut)(int, int);                    // Gpu_GetClut (ours)
    void (__cdecl* commit)(unsigned, unsigned);                // Gfx_CommitPrim (ours)
    // The flow
    void (__cdecl* transition)(unsigned char);                    // Transition_Start (ours)
    void (__cdecl* member_sprite)(unsigned, unsigned);         // Field_MemberSprite (ours)
    void (__cdecl* set_animation)(unsigned char);                 // Sprite_SetAnimation (ours)
    void (__cdecl* init_characters)();                         // NewGame_InitCharacters
    void (__cdecl* scenario_start)(int);                       // Scenario_Start (ours)
    void (__cdecl* scenario_load)();                           // Scenario_Load (ours)
    void (__cdecl* party_load)(unsigned);                      // Field_PartyLoad (ours)
    void (__cdecl* party_select)(unsigned, unsigned);          // PartySet_Select (ours)
    int (__cdecl* load_done)();                                // File_LoadDone (ours)
    void (__cdecl* task_sleep)(int);                           // Task_Sleep
    void (__cdecl* task_restart)(void*);                       // 0x5A9976 Task_Restart(entry): the entry a code place
    // This module's own, called by each other
    int (__cdecl* list_files)();                               // Save_ListFiles
    int (__cdecl* read_file)(const char*, unsigned, int);      // Save_ReadFile
    void (__cdecl* read_summaries)();                          // Save_ReadSummaries
    void (__cdecl* draw_frame)();                              // TitleMenu_DrawFrame
    void (__cdecl* draw_rows)(unsigned);                       // TitleMenu_DrawRows
    void (__cdecl* draw_row)(int, unsigned, unsigned);         // TitleMenu_DrawRow
    void (__cdecl* draw_piece)(int, int, unsigned, unsigned);  // TitleMenu_DrawPiece
    void (__cdecl* draw_slots)(int, int, unsigned);            // SaveMenu_DrawSlots
    void (__cdecl* roll_growth)(unsigned);                     // NewGame_RollGrowth
    unsigned char (__cdecl* roll_sum)(unsigned, unsigned, unsigned);   // NewGame_RollSum
};
extern const Callees kOriginals;
extern Callees g;

// The bodies behind the two naked entries, which pass the ecx their caller
// left - the original's uninitialised local (docs/save-menu.md section 3).
extern "C" void __cdecl SaveMenu_LoadErrorBody(U ecx);
extern "C" int __cdecl SaveMenu_MusicPlayingBody(U ecx);

// BOF3X_SHADOW=save_menu: the start-up fuzz, save_menu_fuzz.cpp. Clones every
// original before SaveMenu_Inject patches it.
void SelfTest();

// DIV-0129's flag (a failed stream open, which ends Sound_StreamDone's wait)
// cleared: the fuzz compares Sound_StreamDone with the original, which has no
// such flag, so each of those rounds starts as after an open that succeeded.
void StreamMissingClear();

}  // namespace save_menu
