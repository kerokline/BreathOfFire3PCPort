# DIV-0071's rule against what a sprite shows: the opaque cells, and the feet drawn again

**Status:** STABLE (2026-11-29, built and measured on branch `fix/layering-opaque-box`, merged as PR #303, 2026-11-30; the full self-tests and the state-hash routes run, section 7; the PlayStation looked at and DIV-0246 withdrawn, section 8; the owner's eye in play is owed)

The owner's question, 2026-11-29: Rei's tail "clips oddly" in several scenes; is it the fault Garr had,
a box smaller than the sprite? It is. This is the narrower measure that
[`scene-touchups-1125.md`](scene-touchups-1125.md) section 4 left as the open question.

All runs: `en-US`, 16:9, the PC install's data, an ini-less launcher copy, the harness root
`D:\bof3x-runs\lay1129` (`reg.py`, `reg2.py`, `cmp.py`, `sheet.py`, `filt.py`; run folders
`reg\<route>_<side>`), `tools/input_run.py --no-front --speed 4` with `BOF3X_SHOT_EVERY=8`. Captures are
not committed.

## 1. The fault

DIV-0071 draws a sprite up to three layers later while only floor is in the way. It tests the map's two
lists against two boxes round the sprite's screen point: the feet (28 x 14) and the body (28 x 50). A
part of the sprite outside the body box is not tested: Rei's tail, Garr's wing and arm, a faerie's hand.
The sprite is then moved past a table or a block that the disc's order draws over that part, and the part
is drawn over the furniture.

The amendments of 2026-10-29 and 2026-11-25 tested "what the sprite drew last pass" (one box of every
cell) against cell records, other sprites and models. Against the map's lists that box was built and
withdrawn on 2026-11-25: it holds the shadow and the cells' empty margins, so it reaches tops that
nothing visible touches, and the sprite is left where the floor cuts its feet.

On the PlayStation the order is Capcom's painter's order with no rule of ours, so the whole sprite is one
unit of its row: a tail is behind the table when the body is. The cost there is the feet (known-defects
D199). The rule below keeps both.

## 2. What is built

Three parts, all in `src/game/field/layering.cpp` unless named.

**The opaque cells.** After a sprite is drawn, `KeepDrawn` keeps one screen box for each of its cells,
shrunk to the texels of that cell that are not clear (`OpaqueTexels`: the cell's record in
`SpriteCell_Table`, its texels in `Gfx_VramShadow`, 4-bit and 8-bit, mirrored cells turned). At most 32
boxes a sprite. Next pass, `LayerFor` takes the boxes above the feet line and hands them to the map-list
tests (`Stops`, `ListClear`): a primitive that is not floor and reaches one of them stops the move, as it
does for the body box. The sprite stays in the layer the disc gave it, where the furniture covers the
tail.

**The feet drawn again.** A sprite stopped by a cell outside its body box would have moved further on its
body and feet alone. `LayerFor` runs the tests a second time without the cells, and if that reaches a
later layer it asks for a second draw there (`FeetDraw`). The second draw is a copy of the sprite's own
0x20-byte primitive (`BuildFeet`, from `AfterSprite`), committed at the sprite's key position in the
later layer (`FeetUpTo`, called from `Sprite_DrawPass` in `sprite_2.cpp` before the layer's first item
and after each draw-table item). `D3d_DrawCellSprite` (`src/game/platform/d3d.cpp`) asks `FeetClip`
whether the primitive is such a copy and, if so, cuts the quad to the feet box, each texture coordinate
moved with its corner. The copy uses the same texture and the same extent as the first draw, so it lands
on the same pixels.

The feet box for this draw is the 28 x 14 box grown to the sprite's texels in the feet band, at most 24
px each side of the point and 12 px below it (`kFeetWide`, `kFeetWideBelow`): Rei's stance is wider than
28 px.

**Nearer sprites stay over the feet.** In `Defer`, a request is lowered to the layer of any sprite the
disc draws after this one that reaches the feet box, and is dropped when nothing is left to gain. Ryu's
boot stays over Rei's shadow.

**The upload queue.** Rei's and Garr's frames are uploaded on demand, and the queue was drained at the
frame's end, so texels read during the pass were last frame's. `Defer` now drains the queue
(`Gfx_FlushUploadQueue`) before the sprites are judged, as `sprite_draw.cpp`'s capture for DIV-0142 does.
The same texels reach the same draws; they reach video memory earlier in the frame.

**Not covered.** The software renderer (`Gfx_RenderFlags` bit 0) gets the opaque cells and no second
draw: the cut is in the Direct3D path only. A quick-save carries no cells, so the first pass after a
quick-load tests the body box alone. A blended sprite (`+0x00` bit `0x20`; drawn twice, its feet would be twice as
dense) and the table faerie (D300's rule) get no second draw. `ReiAtTable` (the 2026-11-25 special case) is kept; whether the opaque
cells alone would now hold him was not tested.

Switches: `BOF3X_LAYERING_OPAQUE=0` is the body box alone (the rule before); `BOF3X_LAYERING_FEET=0`
keeps the opaque cells and drops the second draw. `BOF3X_LAYERING_LOG=1` adds "reached by a cell outside
the body box" to a verdict.

## 3. The A/B

One build, `BOF3X_LAYERING_OPAQUE=0` against the default, a capture every 8 frames (`reg.py`, sides `a`
and `b8`; `cmp.py a b8`):

| Route | Frames | Differ | What changed, by eye |
|---|--:|--:|---|
| `yraallRoad` | 624 | 0 | |
| `bunyanHouseChoppingMiniGame` | 1,715 | 30 | Rei's tail behind the bed and the table's corner; feet and shadow whole |
| `fairyVillage` | 589 | 51 | a faerie's hand behind the pillar; Ryu's shadow whole at the door (3,760) |
| `garrBlocks` | 165 | 30 | Garr's wing and arm behind the block; feet whole |
| `vaccinationAndFireScene` | 413 | 5 | Garr's wing behind a block's corner |

The same routes on 2026-11-25's withdrawn form differed in 136, 50, 25 and 7 frames with feet cut; here
no differing frame looked at shows a foot or a shadow cut that the rule before left whole.

**Garr beside the blocks is the owner's call.** The owner accepted his wing and arm over the block on
2026-10-29 ([`block-layering.md`](block-layering.md)). With the opaque cells they are behind it, which is
the disc's order at that spot.

The opaque cells alone (no second draw, the first build of this branch) cut feet and shadows again in
Bunyan's house (880..1,080) and at the faerie village's door (3,760). The owner chose the second draw.

**Run noise.** On some runs the last frames of `vaccinationAndFireScene` (3,240 on) differ whole: a
world-map load that arrives a few frames apart. It came and went between runs of one build; not traced.

## 4. The second draw under each filter

`reg2.py`: `garrBlocks` and `fairyVillage`, the second draw on and off (`BOF3X_LAYERING_FEET`), under the
port's bilinear filter and `BOF3X_FILTER=point`.

| | `fairyVillage` (589) | `garrBlocks` (165) |
|---|--:|--:|
| bilinear, frames that differ | 51 | 13 |
| point, frames that differ | 2 | 0 |

Under point the two frames are real: Ryu's shadow corner at 3,760 (36 pixels) and one pixel pair at
4,368. Under bilinear the rest is an outline one capture pixel wide round the feet and shadow, where the
soft edge of the texture is blended twice: 132 to 186 pixels a frame in five frames measured, the largest
step 13 to 19 of 255 (`filt.py`). The owner looked at the crops at 6x on 2026-11-29: the same to the eye;
the difference shows only amplified.

## 5. Tried and dropped

- **The feet as cell records of their own** (a sub-range of the sprite's cells): the cell texture is
  stretched over the cells' extent, so a different extent lands up to half a texel off (a one-pixel
  ring), and anchors at the texture's cut edges gave dark fringes under bilinear.
- **Emitting the second draw at the layer's start:** it went under a draw-table item of the same layer
  that the disc draws before the sprite. It is now emitted at the sprite's key.

## 6. Checked, and not

Checked: `BOF3X_SELFTEST_ONLY=1` with
`BOF3X_SHADOW='draw_pass,d3d_draw,sprite_draw,sprite_2,draw_emit,map_cells,gfx_flush'` on the hosted
`BOF3.exe`: 15 self-test lines, 0 mismatches. The self-tests pin Capcom's order, so they prove the
takeovers are unbroken, not the rule.

Not run: 4:3 and 21:9 in pictures (section 7's hash runs are 4:3); another language or a disc-built install; the 64-bit and Linux builds; the software renderer; the
owner's play. The scenes where the owner first saw Rei's tail were not named, so none of them is a route
here beyond Bunyan's house.

## 7. The full self-tests and the state hash (2026-11-29, commit `b2da83b3`'s build)

**Self-tests.** `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'`, the hosted `BOF3.exe`, an ini-less launcher
folder: exit 0, 922 `MISMATCHES` lines, all 0, 0 FATAL (the count of
[`hardening-1123.md`](hardening-1123.md)'s run).

**State hash.** `sh.py` in the root (rec7's recorder: a quiet machine before each run, no compiler seen
in any), the ten routes, Chinese, 4:3, three sides a route; all 30 runs ended rc 0.

1. **The rule off** (`BOF3X_LAYERING=0`, the install `<repo>of3`, as the `c7` side): against `c7`
   (ours, 2026-11-26) identical on every tick of seven routes; on `worldMapAndAreaTransition`, `caughFish`
   and `masterAndManillo` one page differs, `0x6C3000` (`D3d_BackMaterialHandle`), the run-noise page on
   record. Against Capcom's pair (`orig7` / `orig7b`) the check reports 3 to 33 pages from tick 0, as `c7`
   itself does: the sides' standing signature, not read again here. So with the switch off nothing of this
   branch reaches the game's state.
2. **The rule on, `main` `421c0d1e` against the branch** (this root's game folder): 17 to 104 pages a
   route, all of five kinds and none of them game logic:

   | Pages | What | Routes |
   |---|---|---|
   | `Gfx_VramShadow` (12 to 92 pages) and `Gfx_UnpackScratch` (2 to 10) | sprite uploads applied in the pass, not at the frame's end; 2 to 146 ticks a page | all ten |
   | `0x903000`, `0x929000` | `Gfx_UploadQueueCount` is at `0x9035A0`; `0x929000` holds `Gfx_OtPointers`; 3 to 202 ticks | all ten |
   | `0x7E0000` (`Sprite_DrawRecords`, `Gfx_PacketNext`) | 1 to 1,576 ticks | `cutsceneAndNue`, `shop`, `whelpBoss`, `worldMapAndAreaTransition` |
   | `0x6C3000` | the run-noise page | three |

3. **Which part gives which page** (`shop`, each switch off on the branch's build): `main` against
   `BOF3X_LAYERING_OPAQUE=0` differs in the VRAM shadow, the scratch and the two queue pages only: that is
   the earlier drain. `BOF3X_LAYERING_OPAQUE=0` against `BOF3X_LAYERING_FEET=0` is identical on all 3,137
   ticks: the opaque cells change the order of draws and no hashed byte. `BOF3X_LAYERING_FEET=0` against
   the default differs in `0x7E0000` (75 ticks), `0x903000` and `0x929000` (32 and 30): the second draw's
   primitive in the packet pool and the ordering table. The bytes inside those pages were not dumped.

No page of party, script, map, battle or Rand state differs on any route.

## 8. The PlayStation, and the swipe rule withdrawn (2026-11-30)

The Japanese disc in Mednafen (the sibling repo's `tools/mednafen_ctl.py`; a PC recipe save put on a card
with `tools/save_convert.py pc2psx`; the harness's `psx\drive.py` for frame steps). Mednafen takes timed
key presses, not a route, so positions are matched by eye. The sibling's cards were backed up and put back.

**The sea bridge (area 60), the owner's question about fences.** `bridgeWalk`'s save with the party set to
Rei, Garr, Ryu (`party.py`: the lists at `+0x682` / `+0x685`, the party set at `+0x74C`, the checksum; the
game has no set of Rei, Garr and Momo without Ryu - `PartySet_Find`'s 19 rows). On the PC the route gives
the same 262 captures with `BOF3X_LAYERING=0`, with `BOF3X_LAYERING_OPAQUE=0`, on this branch and on
`main`'s build: the rule moves nothing there. Pressed against the near rail, Rei's body is behind the
netting and his shoes and shadow are over the base rope, on the PC and on the PlayStation alike. A
draw-order walk of recipe frame 688 (`BOF3X_DRAWORDER`): Rei is in layer 38; the rail piece of layer 38
(view column 24) is drawn before him and the pieces of layers 39 and 40 after him, so the part of a wide
sprite that reaches past that column's edge is drawn over the rail (Rei's box reaches 3.8 px past it,
Nina's stops 3.2 px short). Why the shoes cover the base rope where the rail piece is drawn after him was
not measured; that the rope is painted in the floor tile is a guess. **Capcom's order on both; left as it
is (the owner, 2026-11-30).**

**Bunyan's house (area 8), every frame.** `bunyanHouseChoppingMiniGame` cut at recipe frame 2,495, a
capture every frame. The rule before against section 2's: 228 frames differ, in five stretches (880..1,091
the tail and a hand behind the bed; 1,177..1,180 the tail behind the table top; 1,767..1,776 the tail's tip
behind the table's corner; 1,821; 2,191..2,192 the tail behind the cellar's ladder). `main`'s build equals
the rule-before side on all 2,495.

**The swing at the plate.** With DIV-0246 the PC drew Rei's whole sprite over the table's tops from frame
1,474 to 1,555: the tail, and with it his near leg, his shoe and a wedge of his shadow on the table's
corner. On the PlayStation (a state at his last line, two frames a step) the table covers his legs and
tail for the whole scene; the plate slides off with nothing over the table. The owner chose the
PlayStation's picture: `TailSwipe` is deleted and DIV-0246 withdrawn. This build against the one before on
the same 2,495 frames: frames 1,474..1,555 differ and no other.
