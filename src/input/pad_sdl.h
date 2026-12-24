// The pads through SDL3, shared by the DLL (src/game/pad_read.cpp, DIV-0050)
// and the launcher (its Controls dialog's capture and its pad navigation):
// every connected pad, opened and closed on hot-plug, read together as one:
// an input is down when it is down on any pad, and a binding names the input,
// never the pad. A docked Steam Deck is why: its built-in controls stay
// connected beside the pad in the player's hands. The inputs are the
// positional ones of input/bindings.h with the face-button layout applied, so
// that what the launcher captures is what the game reads.
#pragma once

#include <vector>

#include "input/bindings.h"

namespace bof3x::input {

// Lines for the caller's log; nullptr for none.
using PadLog = void (*)(const char* line);

// SDL_Init(GAMEPAD) with the background-events hint, then opens every
// connected pad; false if SDL refused. A second call while started does
// nothing and keeps the first call's layout and log.
bool PadSdl_Start(Layout layout, PadLog log);
// Stop closes the pads and quits SDL, harmless if not started; Started is
// whether Start succeeded and Stop has not run since.
void PadSdl_Stop();
bool PadSdl_Started();

// Hot-plug and state refresh: call once per read, before the reads below.
void PadSdl_Poll();
bool PadSdl_Open();   // at least one pad is open

// For a caller whose own loop takes SDL's events out of the queue (the drawn
// launcher's window, launcher/ui/ui_imgui.cpp), so that the pad's added and
// removed events never reach PadSdl_Poll: closes each pad that is no longer
// connected, and opens each connected pad that is not open. It takes no
// event out of SDL's queue. Harmless if not started.
void PadSdl_Find();

// Whether a map-space input is down on any open pad: the face buttons are
// read by position, swapped in pairs under the Nintendo layout (or the pad's own labels under
// auto, decided for each pad when it opens).
bool PadSdl_InputDown(PadInput input);

// The PlayStation word for a map: the OR of the bits of every input
// that is down on any pad, 0 with no pad open.
unsigned PadSdl_Word(const std::vector<PadBinding>& map);

// The first map-space input that is down, or -1: for a binding capture.
int PadSdl_FirstInputDown();

}  // namespace bof3x::input
