// The dialogue box: its two openers' script side (Msg_OpenScript 0x4976D0),
// the reset 0x497770, the frame task 0x4977F0, the control-code stepper
// MsgBox_Step 0x497840 with its 23-entry table, the eight state handlers
// under MsgBox_StateDispatch 0x497AD0 and everything below them, the box
// effect task 0x4984E0 and its five handlers, the window slot allocator
// Window_Alloc 0x59E2D0, and the two remaining text pens - Text_DrawAt
// 0x516B30 and Text_EmitGlyph 0x516D50. docs/msgbox.md.
#pragma once

void MsgBox_Inject();
void MsgBox_ArmAfterBinds();

// DIV-0140's self-test (text_draw.cpp, ButtonText_Arm): MsgBox_Step run over
// `msg` until `glyphs` characters are drawn, from a box at (0x10, 0x20), every
// draw recorded instead of committed - its pen, its colour byte and the glyph
// bytes it was handed. The stepper's state is put back after. Returns the
// draws made (at most `max` recorded).
struct MsgBoxDraw {
    int x, y, color;
    unsigned char glyph[2];
};
unsigned MsgBox_StepRecord(const unsigned char* msg, unsigned glyphs, MsgBoxDraw* out, unsigned max);

// The reading row (docs/reading-row.md 3), for Msg_OpenSystem
// (src/game/menu_windows.cpp): the composed copy of system message `id` -
// half (id >> 14), slot (id & 0x3FFF) of the pool's side chunk - when one is
// loaded and the walk can draw it, else `plain`.
const unsigned char* MsgBox_ReadingRowSystem(unsigned id, const unsigned char* plain);

// The reading row's study key (docs/reading-row.md 3.5), for WinGame_Key
// (src/game/platform/magic_080.cpp) when the key or pad input is the one the
// function keys' table gives the reading_rows action (BOF3X_RUBY_KEY's, F4 by
// default; game/function_keys_game.h): toggles - unless `repeat`, a held
// key's auto-repeat - whether the reading rows' glyphs are drawn. The layout,
// the reveal and the pages are the same either way.
void MsgBox_ReadingRowKey(bool repeat);

// Auto Text's key (DIV-0265), for WinGame_Key as above: the function keys'
// auto_text action, F2 by default. Turns it off, or on at the speed it last
// had (Medium when it had none) - unless `repeat`. Not written to bof3x.ini.
void MsgBox_AutoTextKey(bool repeat);

namespace msgbox {
extern bool g_text_faster;   // defined in msgbox.cpp (source-layout B0: promoted for a moved reader)

// DIVERGENCE DIV-0265, Auto Text: at the box's three waits for a press - the
// message's end, a page break and the arrow before a choice list - the box
// goes on by itself after kAutoTextFrames[setting] frames. A choice is never
// answered, and a press goes on at once as before. Off (the default): the
// original's. BOF3X_AUTO_TEXT, auto_text= in bof3x.ini.
enum class AutoText : unsigned char { kOff, kSlow, kMed, kFast, kCount };
extern AutoText g_auto_text;                // read it; change it with AutoText_Set
extern const unsigned kAutoTextFrames[];    // by AutoText; kOff's is not read
extern const char* const kAutoTextWords[];  // by AutoText: "off" "slow" "medium" "fast", the ini's and the variable's
// The setting from now on. A prompt on screen starts its wait over.
void AutoText_Set(AutoText value);
AutoText AutoText_KeySpeed();              // the speed the key turns it on at (BOF3X_AUTO_TEXT_SPEED, then the last one set)
// Whether the functions it lives in are all ours (BOF3X_ORIGINAL).
bool AutoText_Ours();
// The wait of the prompt on screen, in msg_box.cpp: starts over.
void AutoText_Restart();

// The reading row's entry points (docs/reading-row.md 3), defined in msgbox.cpp and named by
// the box's functions in text/msg_box.cpp (source-layout B3). base2's msgbox.cpp had Open and
// Annotated inlined into those callers.
namespace ruby {
const unsigned char* Open(unsigned tag, unsigned half, unsigned slot, const unsigned char* plain);
bool Annotated(const unsigned char* base);
void Step();
const unsigned char* SkipRow(const unsigned char* base, const unsigned char* at);
}  // namespace ruby
}  // namespace msgbox
