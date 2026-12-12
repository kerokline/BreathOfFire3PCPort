// The notices' pictures (docs/achievements-round.md stage D, step D-2): the
// notice queue drawn on the window, after the present's scale step, through
// the renderer's overlay (render/render_common.h). Not in a saved frame of
// the game's target, and not in the state hash.
#pragma once

namespace bof3 {

// Once, before the loop: gives the renderer the function that makes the
// pictures. With nothing in the queue a present asks it and draws nothing.
void NoticeDraw_Start();

}  // namespace bof3
