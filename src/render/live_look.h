// The display settings that the game reads at start from the environment,
// made changeable during play (the in-game options page): the texture filter
// (DIV-0012, BOF3X_FILTER), the present's look (DIV-0043, BOF3X_PRESENT) and
// smooth motion (DIV-0230, BOF3X_INTERP).
//
// At start nothing changes: each setting is read where it always was, with the
// same log lines and the same Fatal on a bad value, and this file only takes
// note of what the backend set up. A setter changes the choice at once (the
// ...Now functions answer with it) and the choice takes effect at the next
// frame boundary: after the present of the frame that waits, before the game
// records the next (render_shim.cpp Present). So every frame and its
// in-between is drawn wholly in one look, and the in-between never pairs a
// frame with one kept before smooth motion was turned on.
//
// Every call is on the game's main thread. The renderer runs there too, on a
// render stack of its own (render_backend.h), so the hand-over is plain
// variables read at the boundary and at the start of each present; a call
// from another thread ends the process.
//
// SatPixie's parameters (BOF3X_SATPIXIE) stay start-only: the look switched
// on during play reads them at its first use, as it does at start.
#pragma once

namespace render::live {

// PC: the linear filter, clean present (the original's). PSX: the point
// filter, clean present. CRT: the point filter and the SatPixie present.
enum class Look { kPc = 0, kPsx = 1, kCrt = 2 };

// The look chosen: the last one set, or the start's. A start with
// BOF3X_PRESENT=satpixie is CRT whatever BOF3X_FILTER says (the launcher
// writes the point filter with it).
Look LookNow();

// Null when `look` can be switched to now; else a short reason in plain
// English, at most 20 characters, for the menu to draw after "Disabled: ".
// The one reason is "set in the launcher": none of our renderers is up -
// Capcom's own Direct3D renderer (BOF3X_ORIGINAL=Display_Setup, where the
// filter is the byte patch of DIV-0012) or before the display set-up.
const char* LookRefused(Look look);

// Chooses `look`, logs one line, and has it drawn from the next frame
// boundary. Fatal when LookRefused(look) is not null. The same look again
// changes nothing and logs nothing.
void SetLook(Look look);

// Smooth motion (DIV-0230) chosen: the last value set, or BOF3X_INTERP's.
bool InterpNow();

// Null when smooth motion can be switched now; else a short reason, as
// LookRefused's (the same one, for the same cause).
const char* InterpRefused();

// Turns smooth motion on or off, logs one line, from the next frame
// boundary. Turned on, the first in-between is the one after the next
// present, which keeps the frame it shows (nothing kept before is used);
// turned off, no in-between is shown after the boundary. Fatal when
// InterpRefused() is not null. The same value again changes nothing.
void SetInterp(bool on);

// --- for the renderer (not the menu) -----------------------------------------------

// A backend's Init, on its render stack, after its set-up: the filter and
// the look it set up from the environment. From here on the setters work.
void Started(bool point_filter, bool satpixie);

// render_shim.cpp's Present, after the backend presented the frame and
// before the next is recorded: the choices made since take effect - the
// draws' filter in the shim's state, the present's filter and look for the
// backend's next present, and the in-between on or off.
void FrameBoundary();

// What a backend's present draws with, read at the start of each present
// on the render stack: the present pass's filter, and SatPixie or clean.
bool PresentPointFilter();
bool PresentSatpixie();

// The display set-up's filter (d3d.cpp ReadOptions): `from_env` before a
// backend started, the filter in effect after - so a second set-up (F7)
// keeps the filter chosen during play.
bool SetupPointFilter(bool from_env);

}  // namespace render::live
