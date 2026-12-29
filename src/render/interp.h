// PROTOTYPE (BOF3X_INTERP=1, unledgered, off by default): one in-between
// frame. The game shows each recorded frame one period after it is recorded
// (Gpu_PutDispEnv presents, then Gfx_DrawOTag records the next), so between
// two presents the shim already holds the next frame whole. Half a period
// after frame N-1 is shown, the loop shows frame N's draws with their
// vertices halfway back to the matching draws of frame N-1; then frame N at
// its own time, as ever. Nothing the game computes changes, and no frame is
// shown later than it was.
//
// Matching is by what a draw is, not where it sits in the list: first the
// same surface, state and texture coordinates (untextured: colours), nearest
// first; then, for what is left, the same shape of draw nearby (a sprite
// whose cel changed). A draw with no match, or one that moved further than
// the cap, is shown where frame N has it.
#pragma once

#include "render/render_shim.h"

namespace render::interp {

struct Stats {
    U draws;       // kDraw commands in the frame
    U exact;       // matched on surface, state and texture coordinates
    U loose;       // matched on shape alone
    U moved;       // of the matched, those whose vertices differ
    U far_;        // a candidate existed but moved beyond the cap
    U unmatched;   // no candidate
    U followed;    // of the last two, those moved with a matched neighbour
    U snapped;     // shown where the frame has them: their surface's pairing did not hold together
    U order_dropped;   // 1 when the order table ran past its time and was not used
    // Which rule gave the pair (docs/frame-interpolation.md section 3); each
    // is counted in exact or loose too.
    U by_order;      // rule 2: the partner by the list's order
    U carried;       // rule 3: a cel that changed, by shape alone, with its kept draw's motion
    U by_gap;        // rule 3: a cel that changed box and texture, by its place in the list
    U lone;          // rule 4: a lone look-alike
    U by_ident;      // rule 0: the game's own object (interp_ident.h)
    U by_item;       // rule 0: the map draw item (interp_ident.h, NoteItem)
    U relabelled;    // rule 0: objects whose names moved and not their figures (a battle's end), left to the look rules
    U broken_runs;   // rule 7: runs shown unmoved
    U cut;           // rule 8: 1 when the whole frame was shown unmoved
};

// BOF3X_INTERP set and not 0, read at the first call; or the value SetOn
// last gave.
bool On();

// Smooth motion turned on or off during play (live_look.h), at a frame
// boundary: everything kept for the in-between is dropped - the kept frame,
// the motions Build gave it, the primitives' names and the frame's notes -
// so the first in-between after turning on pairs the frame with one kept
// after it, and nothing of the time before is used.
void SetOn(bool on);

struct Options {
    bool debug = false;
    bool figures = false;
    U figures_fc = 0;
};

// Keeps `frame` as the frame the next Build moves back towards.
void Keep(const Frame& frame);

// Writes frame.n_vertices vertices to `out`: frame's own, the matched ones
// with x, y, z and rhw halfway to the kept frame's. max_move is the cap in
// the vertices' own units (target pixels). False when no frame is kept.
bool Build(const Frame& frame, Vertex* out, float max_move, Stats* stats, const Options& options = {});

}  // namespace render::interp
