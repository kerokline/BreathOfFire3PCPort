// Internal to battle_windows.cpp and battle_windows_fuzz.cpp: every call the
// battle windows make, through pointers, so that the start-up fuzz can stand
// recording functions in for them - for the originals' copies and for ours
// alike. docs/battle_windows.md.
//
// The callees of other groups of the seventh round are called by raw address
// (docs/takeover-queue-round7.md, "The rule for calls across groups"): group
// BD's draw helpers (0x444340, 0x4447B0, 0x444900, 0x4449E0, 0x444A90,
// 0x444C40, 0x444CE0, 0x444D50, 0x444E00, 0x444EB0), and two that no group
// owned then: the small 8 px UI font 0x516E70 and 0x589110. All ours since,
// named by symbol, the values unchanged (docs/round-14-cleanup.md section 7).
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

namespace battle_windows {

namespace at {

constexpr ::bof3::image::Va kColour{0x903A5A};        // s8: the window colour (Config), a CLUT row
// kClutShadow: now Gfx_ClutStripSource[0x114] (symbols.toml). 64 bytes a row: word 0 is the window's line colour
// kPartyObjects: now Party_Members (symbols.toml). Party_Members: the battle's party objects, stride 0x14C
constexpr std::uint32_t kObjectStride = 0x14C;
constexpr ::bof3::image::Va kPartyBars{0x80333F};     // 36 bytes a member: +0 +1 +2 +3 the bar bytes
constexpr ::bof3::image::Va kEnemies{0x93B9E0};       // EnemyWorkingRecords, stride 0x128: +0 the name, +0xF 1 = has bar
constexpr std::uint32_t kEnemyStride = 0x128;
constexpr ::bof3::image::Va kPartyCount{0x904AB0};    // u8: members in the party row
constexpr ::bof3::image::Va kCrossSel{0x904AB4};      // u8 (read as a dword): the command cross's selection
constexpr ::bof3::image::Va kCrossGrow{0x904ABC};     // u8 x 5: each arm's growth; +5, +6 the two extras
constexpr ::bof3::image::Va kCrossExtra5{0x904AC1};
constexpr ::bof3::image::Va kCrossExtra6{0x904AC2};
// kActor: now BattleE4_MenuActor (symbols.toml). the acting member's record pointer (+0x134 bit 1)
constexpr ::bof3::image::Va kCrossArms{0x64E2AC};     // (x, y) bytes per arm, 7 of them
// kCommandBoxes: now Battle_CommandBoxes (symbols.toml). Battle_CommandBoxes: s16 x, y per command, stride 8
// kCommandLabels: now Battle_CommandLabelPointers (symbols.toml). Battle_CommandLabelPointers: 7 pointers to 0x669D28 + 8 i
constexpr ::bof3::image::Va kSlash{0x64E31C};         // "/"
constexpr ::bof3::image::Va kPrintBuf{0x904BA0};      // the sprintf buffer
constexpr ::bof3::image::Va kCurrent{0x905B84};       // the window record Field_RunTaskRecords is running
// kMsgHead: now BattleWindows_MsgHead (symbols.toml). u8: the battle message ring's read index (0..15)
// kMsgTail: now BattleActorCopies_QueueWrite (symbols.toml). u8: its write index
constexpr ::bof3::image::Va kMsgRing{0x93C2C4};       // 8 bytes an entry: +0 the text pointer
// kStateTable: now BattleObj_StateTable (symbols.toml). 27 handlers of a party object's state byte +1
// kPoseFlags: now EventBattle_Flags (symbols.toml). u8, bit 0x20
constexpr ::bof3::image::Va kBattleKind{0x904AA0};    // u8, 5 = a kind with its own poses
// kKindFlags: now Battle_EndFlags (symbols.toml). u8, bit 1
constexpr ::bof3::image::Va kPoseMode{0x904AA8};      // u8, bit 0x10
// kTickGate: now BattleFlow_AnimGate (symbols.toml). u8: 0x441180 / 0x4411B0 tick unless set
constexpr ::bof3::image::Va kSkillFlags{0x65C4DD};    // 24 bytes a skill: bit 3 of this byte
constexpr ::bof3::image::Va kPoseSet{0x8C5D80};       // the pose set 0x589110 is handed (0x1800 bytes)
// The three handlers of window kind 0x597A30 dispatches on (+0 of its eighth
// argument). Pointer-reached neighbours, not in this group (ours, by symbol).
constexpr std::uint32_t kKindHandlers[3] = {bof3::addr::Window_HpGaugeTrack, bof3::addr::Window_HpGaugeDrain, bof3::addr::Window_HpGaugeFill};

}  // namespace at

// Other groups' functions, by address (the round's rule).
constexpr ::bof3::image::CodeVa kDrawValue{bof3::addr::BattleWin_DrawNumber};     // (x, y, colour, u16 value): "%4d", or ":" (its glyph 10) for 0xFFFF, BD
constexpr ::bof3::image::CodeVa kDrawEdge{bof3::addr::BattleWin_DrawQuadF4};      // (x, y, piece, semi): a flat POLY_F4 of the piece table 0x64E148, BD
constexpr ::bof3::image::CodeVa kDrawTile{bof3::addr::BattleWin_DrawTile};      // (x, y, size, semi): a TILE in the window colour, BD
constexpr ::bof3::image::CodeVa kDrawTileRgb{bof3::addr::BattleWin_DrawTileRgb};   // (x, y, size, colour15, semi): a TILE, BD
constexpr ::bof3::image::CodeVa kDrawBar{bof3::addr::BattleWin_DrawBar};       // (x, y, width, fill, flag): a gauge, BD
constexpr ::bof3::image::CodeVa kDrawDigit{bof3::addr::BattleWin_DrawCell16};     // (x, y, n): a 16 x 8 SPRT, u = n << 4, BD
constexpr ::bof3::image::CodeVa kLinePlain{bof3::addr::BattleWin_DrawLine};     // (x0, y0, x1, y1, r, g, b): a LINE_F2, BD
constexpr ::bof3::image::CodeVa kLineSemi0{bof3::addr::BattleWin_DrawLineHalf};     // the same under abr 0, BD
constexpr ::bof3::image::CodeVa kLineSemi1{bof3::addr::BattleWin_DrawLineAdd};     // the same under abr 1, BD
constexpr ::bof3::image::CodeVa kEnemyNameShown{bof3::addr::BattleWin_FirstOfKind};// (enemy) -> al: 0 when a later battle slot holds an enemy with its +0xC byte, BD
constexpr ::bof3::image::CodeVa kTinyFont{bof3::addr::Text_DrawSmall};      // (x, y, colour, count, text) -> text end: the 8 px UI font
constexpr ::bof3::image::CodeVa kPoseFrom{bof3::addr::Sprite_PoseFromSet};      // (pose, set, size): a pose from a set

struct Callees {
    // ours already, and Capcom's by name
    unsigned (__cdecl* get_tpage)(unsigned, unsigned, int, int);                        // Gpu_GetTPage
    void (__cdecl* draw_mode)(unsigned char*, int, int, unsigned, std::uint32_t);       // Gpu_SetDrawMode
    void (__cdecl* commit)(unsigned, unsigned);                                         // Gfx_CommitPrim
    void (__cdecl* set_poly_ft4)(unsigned char*);                                       // Gpu_SetPolyFT4
    const unsigned char* (__cdecl* text_draw_at)(int, int, int, int, const unsigned char*);  // Text_DrawAt
    void (__cdecl* font8)(int, int, int, const unsigned char*);                         // Text_DrawFont8
    int (*sprintf_)(char*, const char*, ...);                                   // Crt_sprintf
    void (__cdecl* icon)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);   // Menu_DrawIcon
    void (__cdecl* update_screen)();                                                    // Sprite_UpdateScreen
    unsigned (__cdecl* script_tick)();                                                  // Sprite_ScriptTick (al)
    unsigned (__cdecl* script_tick_once)();                                             // Sprite_ScriptTickOnce (al)
    unsigned (__cdecl* ensure_pose)(unsigned char);                                     // Sprite_EnsureAnimation (a byte, as ours takes it)
    // other groups', by address
    unsigned (__cdecl* pose_from)(unsigned, unsigned char*, unsigned);                  // 0x589110 Sprite_PoseFromSet(animation, set, size)
    void (__cdecl* draw_value)(int, int, unsigned, unsigned);                           // 0x444340
    void (__cdecl* draw_edge)(int, int, unsigned, unsigned);                            // 0x4447B0
    void (__cdecl* draw_tile)(int, int, unsigned, unsigned);                            // 0x444900
    void (__cdecl* draw_tile_rgb)(int, int, unsigned, unsigned, unsigned);              // 0x4449E0
    void (__cdecl* draw_bar)(int, int, unsigned, unsigned, unsigned);                   // 0x444A90
    void (__cdecl* draw_digit)(int, int, unsigned);                                     // 0x444C40
    void (__cdecl* line_plain)(int, int, int, int, unsigned, unsigned, unsigned);       // 0x444CE0
    void (__cdecl* line_semi0)(int, int, int, int, unsigned, unsigned, unsigned);       // 0x444D50
    void (__cdecl* line_semi1)(int, int, int, int, unsigned, unsigned, unsigned);       // 0x444E00
    unsigned (__cdecl* enemy_name_shown)(unsigned);                                     // 0x444EB0 (al)
    const unsigned char* (__cdecl* tiny_font)(int, int, unsigned, unsigned, const unsigned char*);  // 0x516E70
    // the state handlers (0x64DFE0) and window kinds (0x597A80 ...), as tables
    const std::uint32_t* state_table;
    std::uint32_t kind_handlers[3];
    // ours, in this module
    unsigned (__cdecl* run_state)();                                                    // BattleObj_RunState
    void (__cdecl* command_icon)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);  // BattleWin_DrawCommandIcon
    void (__cdecl* message_box)(int, int);                                              // BattleWin_DrawMessageBox
};

extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=battle_windows: the start-up fuzz, battle_windows_fuzz.cpp.
// Clones every original before BattleWindows_Inject patches it.
void SelfTest();

}  // namespace battle_windows
