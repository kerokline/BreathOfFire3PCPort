// The menu and shop windows (the sixth round's group Y). docs/menu-windows.md.
//
// Thirty-seven functions the owner's shop route reaches: the menu box
// Menu_DrawBox and the pieces it is framed with, the two small fonts, the
// button row and the Yes / No chooser, the item list, the equipment, money
// and shop panels, the backdrop, and the few helpers under them. Each was
// read to its last instruction (2026-09-23); the PSX twins are STATUS.EMI's
// and the boot EXE's (docs/menu-windows.md, section 1).
//
// Every call goes through menu_windows::g (menu_windows_callees.h), so that
// the start-up fuzz can stand recorders in for them - for ours and for the
// originals' copies alike. Where the original reads memory after a call, ours
// reads it after the same call; a nested call is hoisted to where the
// original makes it.
//
// Upper halves. The originals push many values built with 8- and 16-bit
// operations, whose upper bits are whatever the register held; every callee
// here reads only the low 16 bits of a coordinate and the low byte of a
// colour, flag or id (each callee's read is in the fuzz's stand-ins), so ours
// passes the value with its upper bits as C++ computes them.
//
// Two divergences have their patch sites inside these bodies and survive in
// ours: DIV-0018 (Menu_DrawButtonRow's label draw, BOF3X_ORIGINAL=MenuVerbs)
// and DIV-0027 (Menu_YesNo's line and hand stops, BOF3X_ORIGINAL=YesNoLayout).
// Their modules patch Capcom's bytes as before; MenuWindows_Inject asks them
// what went in and ours does the same.
#include "game/menu_windows.h"
#include "game/widescreen.h"

#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/lang_layout.h"
#include "game/list_title.h"
#include "game/menu_verbs.h"
#include "game/msgbox.h"
#include "game/menu_windows_callees.h"
#include "game/move_script_bytes.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/shoulder_glyphs.h"
#include "game/text_pairs.h"
#include "game/yes_no_layout.h"
#include "hook/detour.h"
#include "hook/log.h"
#include "input/sigma.h"

namespace menu_windows {

using move_script::At;

namespace {
template <typename T> T Fn(std::uint32_t address) { return CodeFn(T, address); }
}  // namespace

}  // namespace menu_windows

using namespace menu_windows;

// ===========================================================================
// The message box's two small helpers

// ===========================================================================
// The two small fonts (known-defects.md D1 names both)

// ===========================================================================
// The menu box and its pieces

// original 0x57D860 (PSX 0x801B02A0): one piece of a panel - a SPRT at (x, y),
// 16-bit, of piece id's rectangle (Menu_PieceRect with flag bit 0), opaque,
// CLUT (0xB0, 0x1E1), or (0x80, 0x1E2) with flag bit 1, shade 0x80. Sets no
// draw mode (its callers do).
// ===========================================================================
// Icons, the button row, the chooser

// ===========================================================================
// The stat, item and price helpers

// ===========================================================================
// The panels

// ===========================================================================
// The shop's windows

// ===========================================================================

void MenuWindows_Inject() {
    // The two divergences whose patch sites are inside these bodies: what
    // their modules put in, ours does the same (see the top of this file).
    g = kOriginals;
    if (const auto label = MenuVerbs_ActiveLabel()) g.verb_label = label;
    if (const auto line = YesNoLayout_ActiveLine()) g.yes_no_line = line;
    g_yes_no_div = YesNoLayout_StopsMoved();
    bof3::Log("menu_windows: DIV-0018 label %s, DIV-0027 line %s, hand stops %s",
              g.verb_label == kOriginals.verb_label ? "original" : "MenuVerbs_DrawLabel",
              g.yes_no_line == kOriginals.yes_no_line ? "original" : "YesNo_Line", g_yes_no_div ? "moved" : "original");

    if (bof3::WantsShadow("menu_windows")) SelfTest();
}
