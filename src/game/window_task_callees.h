// Internal to window_task.cpp and window_task_fuzz.cpp: every call the
// twenty-four functions make, through pointers, so that the start-up fuzz can
// stand recording functions in for them - for the originals' copies and for
// ours alike. Most of the callees are ours in this module; through the
// pointers each function is tested alone.
//
// The dispatch tables of this family are NOT in memory: four of the functions
// build them on their own stack out of `mov [esp + k], imm32` and then
// `call [esp + eax * 4]`. So there is no table to swap - the copies carry the
// absolute addresses in their immediates, and the fuzz re-aims those in the
// copy (window_task_fuzz.cpp, PatchImm). docs/window-task.md.
#pragma once

#include <cstdint>

#include "common/image_base.h"

#include "bof3/symbols.gen.h"

namespace window_task {

namespace at {

// The window records and the one the layer is running.
// kRecords: now WindowRecords (symbols.toml). 22 records of 0x24 bytes (symbols.toml block WindowRecords)
constexpr ::bof3::image::Va kRecordsEnd{0x803478};     // one past the last
// kCurrent: now BattleWinStates_Current (symbols.toml). dword: the record Field_RunTaskRecords set
// kPass: now BossSa_WindowPass (symbols.toml). u8: the pass Field_RunTaskRecords starts from

// MsgBoxState (PC 0x7DEE40 = PSX 0x8014909C, symbols.toml block MsgBoxState).
constexpr ::bof3::image::Va kListText{0x7DEE50};       // +0x10, a dword the list draws from
constexpr ::bof3::image::Va kListSet{0x7DEE65};        // +0x25, u8: the list's geometry set
constexpr ::bof3::image::Va kListCount{0x7DEE66};      // +0x26, s8: the last item's index
constexpr ::bof3::image::Va kListCursor{0x7DEE67};     // +0x27, s8: the item the cursor is on
constexpr ::bof3::image::Va kPlacement{0x7DEE6E};      // +0x2E, u8: the 0x0C control code's argument (PSX 0x801490CA)
constexpr ::bof3::image::Va kListRows{0x7DEE6F};       // +0x2F, a byte per list item

// The placement tables, all indexed by kPlacement.
constexpr ::bof3::image::Va kBoxXY{0x66ADD8};          // 8 x (u8 x, u8 y), the wide box
constexpr ::bof3::image::Va kBoxAltXY{0x66ADE8};       // 8 x (u8 x, u8 y), the narrow box (bit 0x40)
constexpr ::bof3::image::Va kSetXY{0x66ADFC};          // 8-byte stride, u16 x at +0, u16 y at +2, by kListSet
constexpr ::bof3::image::Va kPlaceXY{0x66AE10};        // MsgBox_PlacementTable, 4-byte stride, u16 x, u16 y

// Field_ChangeArea's cells. The PSX keeps all of these in one block at
// 0x80143F10..1F; the port scattered them (docs/window-task.md section 2).
// kPendingArea: now AreaEntry_PendingArea (symbols.toml). u16 (PSX 0x80143F10)
inline auto& kPendingX = SharedScratch.d_10;       // s32, 16.16 (PSX 0x80143F14)
constexpr ::bof3::image::Va kPendingX_addr{SharedScratch_addr + 0x10}; // kPendingX's address, for the raw accessors that take one
// kPendingZ: now AreaEntry_PendingZ (symbols.toml). s32, 16.16 (PSX 0x80143F18)
// kPendingFlags: now AreaEntry_PendingFlags (symbols.toml). u8 (PSX 0x80143F1C) - Gfx_BufferIndex is the byte after it
// kPendingKind: now Area_EnterTransition (symbols.toml). u8 (PSX 0x80143F1D, docs/field-modes.md section 4)
// kAreaTrack: now Area_MusicTrack (symbols.toml). u8: the track the next area wants (PSX 0x80143F1F)
// kMusicTrack: now Music_Track (symbols.toml). u8: the track Music_Play last started, 0xFF none

constexpr ::bof3::image::Va kAreaKinds{0x66ADC0};      // 11 u16 area numbers Area_ClassifyPending answers 0xB for
constexpr ::bof3::image::Va kAreaKindsEnd{0x66ADD6};
// kZoneLists: now Area_StateRecords (symbols.toml). an 8-byte zone record list per area (field_event_callees.h)
constexpr ::bof3::image::Va kMusicSets{0x669A48};      // 8-byte records: const u8 *list at +0, u8 count at +4
// kClutRow: now Config_WindowColour (symbols.toml). s8: the window colour Window_DrawFrame builds a CLUT id from

}  // namespace at

// The callees called by address, each ours now and named by symbol, the value
// unchanged (round fourteen's rebinding, docs/round-14-cleanup.md).
// MsgBox_FrameTask is group H's - its entry and body are theirs; we only call
// it, and only through this address (as title_states.cpp calls
// Field_ModeDispatch).
constexpr ::bof3::image::CodeVa kMsgBoxFrameTask{bof3::addr::MsgBox_FrameTask};   // PSX 0x80150508
constexpr ::bof3::image::CodeVa kListSetUp{bof3::addr::Window_Kind1Layout};         // kind 1's state 0 calls it; R2F's (round fourteen)
constexpr ::bof3::image::CodeVa kListDraw{bof3::addr::Window_Kind1List};          // kind 1's frame; R2F's
constexpr ::bof3::image::CodeVa kListCursorDraw{bof3::addr::Window_Kind1Cursor};    // kind 1's frame, a tail jump; R2F's
constexpr ::bof3::image::CodeVa kSetDraw{bof3::addr::Window_Kind2List};           // kind 2's frame (menu_windows.cpp)
constexpr ::bof3::image::CodeVa kSetCursorDraw{bof3::addr::Window_DrawCursor};     // kind 2's frame, a tail jump (mode_states.cpp)

// The nine handlers of Field_RunTaskRecords' local table, every one ours now:
// entry 0 is Window_Run, entries 1..8 are the other record kinds.
constexpr std::uint32_t kRecordHandlers[9] = {
    bof3::addr::Window_Run, bof3::addr::Window_Handler1Kinds, bof3::addr::Window_Handler2Kinds, bof3::addr::BattleWin_Run,
    bof3::addr::Window_Handler4Kinds, bof3::addr::Window_Handler5Kinds, bof3::addr::MenuList_Run,
    bof3::addr::Window_Handler7Kinds, bof3::addr::Window_Handler8Kinds,
};

using Handler = void (__cdecl*)();

struct Callees {
    // ours, in this file
    void (__cdecl* classify)();                                        // Area_ClassifyPending
    void (__cdecl* pick_music)(unsigned, unsigned, unsigned);          // Area_PickMusic
    const unsigned char* (__cdecl* zone_at)(unsigned, unsigned, unsigned);  // Area_ZoneAtIn
    void (__cdecl* draw_frame)(int, int, int, int);                    // Window_DrawFrame
    void (__cdecl* draw_outline)(int, int, int, int);                  // Window_DrawOutline
    void (__cdecl* draw_line)(int, int, int, int, unsigned);           // Window_DrawLine
    void (__cdecl* free_current)();                                    // Window_FreeCurrent
    // other modules' and Capcom's
    unsigned char (__cdecl* flags_test)(const unsigned char*, unsigned);  // Flags_Test (event_script.cpp)
    unsigned char (__cdecl* msgbox_frame)();                           // MsgBox_FrameTask, group H's
    void (__cdecl* draw_mode)(unsigned char*, int, int, unsigned, std::uint32_t);  // Gpu_SetDrawMode
    void (__cdecl* commit)(unsigned, unsigned);                        // Gfx_CommitPrim
    void (__cdecl* set_tile)(unsigned char*);                          // Gpu_SetTile
    void (__cdecl* set_poly_gt4)(unsigned char*);                      // Gpu_SetPolyGT4
    void (__cdecl* set_line_f4)(unsigned char*);                       // Gpu_SetLineF4
    void (__cdecl* set_line_f2)(unsigned char*);                       // Gpu_SetLineF2
    void (__cdecl* set_semi)(unsigned char*, unsigned);                // Gpu_SetSemiTrans
    unsigned (__cdecl* get_tpage)(unsigned, unsigned, int, int);       // Gpu_GetTPage
    unsigned (__cdecl* get_clut)(int, int);                            // Gpu_GetClut
    // unread, called only by the list and name kinds
    void (__cdecl* list_set_up)();
    void (__cdecl* list_draw)();
    void (__cdecl* list_cursor)();
    void (__cdecl* set_draw)();
    void (__cdecl* set_cursor)();
    // the four stack-built dispatch tables, as the originals' immediates
    Handler records[9];      // Field_RunTaskRecords, by record byte +1
    Handler kinds[3];        // Window_Run, by record byte +2
    Handler kind0[5];        // Window_Kind0States, by record byte +3
    Handler kind1[5];        // Window_Kind1States
    Handler kind2[5];        // Window_Kind2States
};

extern const Callees kOriginals;
extern Callees g;

// The start-up fuzz (window_task_fuzz.cpp): clones all twenty-four with every
// call out re-aimed at a recording stand-in and every stack-built table's
// immediates re-aimed in the copy, runs ours against the clones from the same
// random state, and ends the process through bof3::Fatal on any difference.
void SelfTest();

}  // namespace window_task
