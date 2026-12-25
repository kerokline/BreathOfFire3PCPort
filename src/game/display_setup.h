// The display set-up 0x5A5160, replaced by the Direct3D 11 backend
// (docs/render-backend.md section 4).
#pragma once

#include <cstdint>

void DisplaySetup_Inject();

// DIV-0036: the scale k of a windowed render target, 320k x 240k - the
// launcher's window size, BOF3X_SCALE, 2 when unset. A borderless window
// instead takes the largest k that fits it, at set-up.
unsigned DisplaySetup_WindowedScale();

// The render target's scale once our set-up has run, else 0.
unsigned DisplaySetup_TargetScale();

// The width of the picture in the game's pixels: 320, 426 under BOF3X_WIDE=1, 560 under =2 or 384 under =3
// (DIV-0041, src/game/widescreen.h). The height is always 240.
unsigned DisplaySetup_ViewWidth();

// DIV-0042: the scale for a client of cw x ch - with snap, the largest k whose
// picture fits (1 at least); without, the smallest k whose picture is not
// smaller than the client's height (the present shrinks it to fit), 8 at most.
unsigned DisplaySetup_ScaleForClient(unsigned cw, unsigned ch);
// The same for a picture `view_w` wide: the shape about to be taken (Widescreen_SetMode).
unsigned DisplaySetup_ScaleForView(unsigned view_w, unsigned cw, unsigned ch);

// DIV-0042: BOF3X_SNAP - 0 fits the picture to the client, anything else (the
// default) snaps it to whole multiples. Read once. On Android the start sends
// 0 unless bof3x.ini has snap=1 (launcher/config.h).
bool DisplaySetup_Snap();

namespace display_setup {
extern bool g_backend_up;   // defined in display_setup.cpp (source-layout B0: promoted for a moved reader)
extern std::uint32_t g_scale;   // defined in display_setup.cpp (source-layout B0: promoted for a moved reader)
}  // namespace display_setup
