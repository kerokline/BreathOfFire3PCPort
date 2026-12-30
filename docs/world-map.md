# The world map: the owner's route, its A/B, the compass needle, and the next wave's queue

**Status:** STABLE (2026-09-23; merged as PR #13, 2026-09-24)

**Source layout (2026-11-09):** the 7 functions this group took live in the files of their translation units now: `src/game/area/world_map_33.cpp`, `src/game/field/area_map.cpp`, `src/game/area/area_45.cpp` ([`source-layout.md`](source-layout.md)). What `src/game/world_map.cpp` still held of ours is `src/game/area/world_map_ours.cpp` now. A `src/game/world_map.cpp` path or line below is as it was written; `python tools/cite_lookup.py src/game/world_map.cpp:LINE` answers it.

The owner recorded a route through the world map on 2026-09-23
(`tools/recipes/worldMapAndAreaTransition.txt`, save 3, 2,143 frames,
[`input-script.md`](input-script.md) §5a): the title, slot 3, out of the town
(the inn's area) to the world map - the Yraall Region, two place plates
passed - into an area on the coast, back to the map, and into two adjacent
areas. This is what it showed, what it reaches, and how that orders the next
takeover wave.

## 1. Captures

`tools/recipes/worldMapAndAreaTransition_ab.txt` puts a one-frame shot every
60 frames (35 shots; `tools/recipe_shots.py --every 60`). Runs, all local
under `analysis/shots/`: `worldmap_orig` (all Capcom's but the language
machinery, DIV-0022 and DIV-0004, under Capcom's DirectDraw device),
`worldmap_ours` (everything ours, every pixel-changing divergence off),
`worldmap_ours2` (the same after DIV-0044). The map is on screen in
`f01140`..`f01380` and `f01620`..`f01740`.

What the map frames show, at 640 x 480: the dial in the top-left corner with
the port's keyboard legend beside it (`SPACE`, `X`, `ENTER` - the PSX's
`○ / × / START`); the region's name in a box at the bottom, **already
English** (`Yraall Region`: text through the area script's slot 4, so the
stage 2 overlays carry it); and the **place plates** over the spots, in
Chinese - painted, not text (§5).

## 2. The A/B

`analysis/validate_worldmap.sh` (local; the settings are in its header)
plays the `_ab` recipe on both sides from a scratch copy of the launcher whose
`bof3x.ini` is windowed, `renderer=1`, `wide=0`, `scale=2`, with no
`bof3x.window` beside it, so both clients are 640 x 480 (the owner's build
directory is wide at 6x and remembers its placement; `tools/input_run.py`
took `--launcher` for this, as `attract_run.py` had). Then it plays the
route once more all original under the all-calls tracer for §4. About six
minutes.

Result (`analysis/attract/worldmap_batch.log`): 35 shots a side, none black,
**7 of 35 identical**. Two classes of difference:

- every field frame, 1 to 114 pixels scattered on tile edges - the
  DirectDraw-against-Direct3D-11 class `rb1` measured on the attract A/B
  (28 of 55 identical, the rest 1..12 pixels; [`HANDOFF.md`](HANDOFF.md)
  000000 item 1 has the pixel-offset experiment). 114 is more than 12 and
  the frame is an area entry under a fade; not chased.
- **every world-map frame, 2,365 pixels**: a purple sliver from the dial to
  the party's position on our side and nothing on Capcom's. §3. After
  DIV-0044 the map frames differ by the needle alone, ~650 pixels
  (`analysis/attract/worldmap_ours2_compare.log`).

## 3. The compass needle (D41, DIV-0044)

The owner asked what the purple triangle was, then found PSX screenshots:
the dial holds a red-to-blue diamond that turns with the map. The PC port
draws no needle at all.

The reading: `0x408530`, once a frame from the map's frame function
`0x404390`, pushes the matrix, loads the map's rotation `0x929EC8`, zeroes
the translation, builds a `POLY_G4` over four corners at `0x9037A0` -
(-10, 0, 0), (0, -4, 0), (0, 4, 0), (10, 0, 0) - projects them with
`Gte_RotTransPers4`, takes their depths from `Gte_PrimDepths4_10B`, moves them
into the dial by `(0x9E - a, 0x76 - b)`, colours them red, purple, purple,
blue, and commits. The bisect: the sliver stayed with all 18 `D3d_*` handlers
Capcom's and went with `Display_Setup` Capcom's - the backend, not the
primitive. `BOF3X_DRAWLOG_RGB=800080` (new, `render_shim.cpp`) then logged
the quad our backend received: depths 1/4096, 0, 0, 0, so `rhw = 0.1 / z` is
infinite on three corners. Capcom's Direct3D 6 device dropped the primitive
(D41: the needle never drew on PC); ours divided by the infinity and
collapsed those corners to the screen centre. DIV-0044 clamps a corner's
`rhw` to 409.6 - depth 1/4096, the nearest the game hands the handlers - and
the needle draws (`analysis/shots/sliver_fix/wm.png`, from
`tools/recipes/worldmap_sliver.txt`, the route cut at frame 1260). Owed: the
owner's eye in game, turning the map.

Seen beside it and not read: the PSX's dial is translucent over the map, the
PC's opaque (D41's note). That is for the HUD's takeover (§4).

## 4. What the route reaches: the next wave's queue

The route traced once all original (`analysis/calltrace/recipe_worldmap/`,
the entry list `entries_plus_hidden.txt`), less the attract sequence's reach
and the shop route's:

    python tools/attract_catalog.py analysis/calltrace/recipe_worldmap/bof3x.callcounts.tsv \
      --minus analysis/calltrace/hidden_b/bof3x.callcounts.tsv,analysis/calltrace/all_a/bof3x.callcounts.tsv,analysis/calltrace/all_b/bof3x.callcounts.tsv,analysis/calltrace/recipe_shop/bof3x.callcounts.tsv \
      --out analysis/worldmap_catalog.md

**40 reached and not ours, 39 in scope** (`Task_RunAll` out). The tracer arms
only functions not already ours (642 "left unarmed as owned"), so the
catalogue is the queue and nothing else. The world map's own code is small,
at low addresses (the PSX's overlay `0x801F2C00` family, compiled into the
exe), all unnamed until now - names below are working names from the call
lists, not bound in `symbols.toml`:

| Entry | Bytes | Calls | Reading so far | Priority |
|---|--:|--:|---|---|
| `0x404160` | 32 | 564 | the map task's frame entry; calls `0x404390` | with the frame |
| `0x404390` | 453 | 562 | **the map's frame**: `Gpu_SetDrawMode`, `Gfx_CommitPrim`, `0x404560` from six sites, `AreaMap_ByteAt`, `0x531920`, `0x408530` | 1 |
| `0x404560` | 188 | 3,614 | **a sprite draw** - `Gpu_SetSprt`, `Gfx_CommitPrim`, one path through `Gpu_SetSemiTrans`; ~6.4 a frame: the dial, the legend and, most likely, the plates over the spots | 1 |
| `0x404620` | 96 | 477 | **the HUD**: two `0x404560` and `Text_DrawAt` (the region label) | 1 |
| `0x408530` | 406 | 562 | **the compass needle** (§3) | 1 |
| `0x4112A0` | 32 | 259 | no calls; "the sky" of [`widescreen.md`](widescreen.md) §3d - read: `WorldMap_PinSprite`, a sprite pinned to (160, 80), **ours** ([`area-backdrop.md`](area-backdrop.md)) | done |
| `0x572F70` / `0x572FA0` | 47 / 175 | 115,056 / 9,714 | map-view helpers over `MapView_ItemAt` and `Gpu_LinkPrim`, from `0x404620` | with the frame |
| `0x462A90`, `0x496250`, `0x496830`, `0x496A00`, `0x496AD0` | | | top-level mode helpers around the area change | 3 |
| `0x517290` `Field_LoadingFrame`, `0x5172F0`, `0x573560`, `0x5744B0`, `0x5746C0`, `0x516E70` | | | the area entry's loading frames and field-object set-up (`0x599B90`'s callees) | 3 |
| the event-script rows (`0x52EBA0`, `0x5356xx`, `0x579F00`, `0x57A3A0` `EventOp_8x`, `0x5898D0` `EventOp_Ex`, `0x579CF0`, `0x57C7A0`) and `0x591F30`.., `0x5898xx`, `0x51EBD0` | | | the areas' scripts on the way | 3 |

**The owner's order for the wave (2026-09-23):** first the compass and the
HUD - `0x408530`, `0x404620`, `0x404560`, `0x404390` - with the dial's
translucency read on the way (the PSX draws it translucent); then the
background; the place plates are high for the localisation build (§5) but
are data, not code.

**The background: identified (the owner's screenshot, 2026-09-23 night).**
In the hill area just before the world map, under `BOF3X_WIDE=1`, the sky
gradient covers the middle 320 columns and the wide bands beside it are
black. That is [`widescreen.md`](widescreen.md) §5's open item: the area's
backdrop is one Gouraud quad from (0, 0) to (320, 240) drawn by the entry
handler `AreaMap_DrawBackdrop` `0x571BE0` (0x147 bytes, entry 1 of
`AreaMap_EntryHandlers`; the left x is in a register, so no byte patch), and
its takeover was deferred until a recorded route reached it. **This route
reaches it**: the sky is on screen in `f00720`..`f01080` (the hill area) and
`f01500`..`f01800` (the coast). The trace did not count it because it and
its siblings `0x571D30`, `0x571E20` are absent from `entries_plus_hidden.txt`
- added by hand on 2026-09-23 with `0x571B40` (local file; `pe_hidden.py plus` regenerates it without them - re-add after; since
2026-10-13 `plus --also 571BE0,571D30,571E20` keeps them,
[`hidden-start-scan.md`](hidden-start-scan.md) 8). **Taken over** (group 2,
[`area-backdrop.md`](area-backdrop.md)): `AreaMap_DrawBackdrop` with the
quad's x from -53 to 373 under `Widescreen_Live()` and the original's
0..320 otherwise, its siblings `AreaMap_TextureCycle` and
`AreaMap_SlotZones` faithfully (fuzz only, never traced), and `0x4112A0` -
which is not a sky but `WorldMap_PinSprite`, the marker sprite pinned to
(160, 80), centred, nothing to widen. Owed: this route's captures wide and
narrow.

## 5. The place plates, for the localisation build

The sibling repo established it for the PlayStation
(`../BreathOfFire3Recomp/docs/TEXT_TABLES.md` "World-map plates",
`names/plates.toml`): the spot names on the world map are **paint** in each
map's texture page - the area section with `dest = 0x0E001000`, 256 KB,
1024 x 256 8-bit texels; the plates a strip of 14-row bodies with a 2-row
pointer tail, 44 / 60 / 76 texels wide; the palettes in the section at
`dest = 0x8002BE00`. Ten world-map areas (`WORLD00/AREA016`, `033`;
`WORLD01/AREA045`, `065`; `WORLD02/AREA087`, `088`; `WORLD03/AREA115`, `121`,
`151`; `WORLD04/AREA152` - `tools/plates.py`'s list there), 85 plates, 42
names, and the JP and US discs differ in exactly those pages: Capcom
repainted them to localise.

The PC port is the same: the captures show Chinese plates, and
[`DAT_CONTAINER.md`](DAT_CONTAINER.md) §2 counts "one 14-tile block pasted
into 16 area pages" among the 47 image differences from the JP disc - 14 is
the plate height, so that block is very likely the Chinese plate strip.

**The build.** The overlay-DAT mechanism (`tools/loc_build.py`) already
carries image chunks tagged by the EMI `dest` (the title art, DIV-0014), so
an `en.AREA016.DAT` holding the US disc's `0x0E001000` section would put the
US plates on the page. Two things to settle first, both from data:

1. Whether the PC page differs from the JP page only in the plate strip
   (diff the PC `DAT` chunk against the JP section) - if so the US section
   goes in whole; if the port touched the page elsewhere, splice the strip.
2. Where the plates' rectangles live. The draw (`0x404560`, §4) takes each
   plate's texels from somewhere - the map's node table (the sibling's
   `0x80104000`, "still a TODO" there) or the sprite records - and the US
   plates are not the JP widths. If the rectangles are in a data section, the
   overlay carries that section too; its `dest` will come out of the takeover.
   **Answered from the data, 2026-09-24** ([`world-map-hud.md`](world-map-hud.md)
   §5.2): not `0x404560` (its table is the dial, the legend and the box); the
   map section `0x80104000` is byte-identical on the JP and US discs, and the
   section that changes size with the plates is `0x800D3800` (2,700 -> 2,708
   bytes: two sprite-frame records one cell longer) - the PC's kind-0 chunk
   `0xB0000`. The overlay wants the US page **and** that section, whole.

Then verify by capture: this route's `f01260` and `f01740` show one plate
each.

**Built 2026-09-24, DIV-0055**, for every donor language at once: the page,
`0xB0000`, `0xC0000` and the palette section (`0xA000`, whose first CLUT is
the plates'), whole. Those three data chunks are the JP disc's byte for byte
on the PC, so only the plates change. Seen by capture in English, French and
German on this route (`f01260`, `f01740`). `AREA065`, and German `AREA121`,
rearrange the page and are not yet seen.

## 6. Traps met

- The MSYS2 `PATH` for the build shadows Anaconda's `python`: an
  `input_run.py` launched in the same shell failed on `PIL` before the game
  started, and the run looked like a capture that never happened.
- **The runners killed every `BOF3.exe` by image name** - `attract_run.py`,
  `input_run.py` and the batch scripts' `taskkill //IM` - and the agents'
  headless self-tests run beside them: three all-shadow runs of group 2 were
  cut short by the coordinator's live runs (`area-backdrop.md` §4). Since
  2026-09-23 night the runners track the pid their own launcher started
  (`launch()`, `game_pid()`, `kill_game()`), `kill_stale()` ends only a
  leftover game whose `bof3x.dll` came from the same launcher directory, and
  `attract_watch.py` takes the pid in `BOF3X_RUN_PID`. No script kills by
  image name any more; agents never did.
- The tracer arms nothing that is ours whatever `BOF3X_ORIGINAL` says, so a
  route's catalogue never lists a function already taken over: compare draw
  handler counts across traces by address, and expect zeros for ours.

## 7. The frame, the HUD and the needle: taken (group 1, 2026-09-24)

The first group of §4's wave is ours - `0x404160`, `0x404390`, `0x404560`,
`0x404620`, `0x408530`, `0x572F70`, `0x572FA0`, read against the PSX map
overlay off the JP disc, fuzzed with 47 controls, faithful - in
[`world-map-hud.md`](world-map-hud.md). Its two readings: **the dial is
opaque because the port passes `index != 0` to `Gpu_SetSemiTrans` where the
PSX passes 1** - one operand, but the PlayStation's picture (a glass that
blends and a rim that does not) needs STP in the port's palettes, which its
texture path drops, so it is written down as D42 and kept, not made a
divergence (§5.1 there); and **the plates' rectangles are in the area's
`0x800D3800` section**, the one that changes size between the JP and US
discs, while the map section `0x80104000` does not (§5.2 there, and item 2
of §5 above). Found beside them: the map's code exists in eleven copies, one
per world-map area; the HUD's own state machine `0x404230` and the task
frame `0x404150` are pointer-reached and not in the queue (§6 there).

## 8. The party sprite's cut shadow: the map cells in front paint over it (fix wave WS, 2026-10-03)

**What the owner saw** (`HANDOFF.md` 0000, the crops
`analysis/shots/owner_catalogue/worldmap_shadow_1..3.png`, the pack-carrying
walk): the dark ellipse under the world-map party sprite ends at a straight
edge instead of closing below the feet. Their reference, a PlayStation
screenshot on the Lost Shore map, has the whole ellipse. In their words, the
original also clips it "on some renders, but not all", probably depending on
the map, and it is not in the sprite work.

**Correction.** The first draft of this section (commit `a88fa13`) said the
cut was in the sprite's art, because ours, Capcom's and the sibling's
PlayStation renders all showed a flat-bottomed shadow. The measurements were
right, but that conclusion was wrong. Every frame it compared happened to stand
where a cell in front cut the shadow. Across more frames and maps, the
ellipse is whole on open ground and cut where terrain stands in front of the
party, and the same thing happens on the PlayStation. The zooms and scripts
are in the session scratch `fixwave/ws/` (`walk.png`, `node.png`,
`psx_feet.png`, `masks.py`, `mask2.py`).

### 8.1 What the captures show

- **Ours against Capcom's: identical.** A 60 x 90 px box round the sprite
  (640 x 480, x 290..350, y 180..270) at the map frames of
  `worldMapAndAreaTransition_ab.txt` (`f01140`, `f01260`, `f01380`, `f01620`,
  `f01740`) is pixel-identical in four runs: `worldmap_r12w2_ours`,
  `worldmap_r12w2_orig`, `wave2_worldmap_orig` and `worldmap_orig` of
  2026-09-23. The last is Capcom's code under Capcom's own DirectDraw device.
  The old `worldmap_ours` differs by 34 px, which is the pre-DIV-0044 needle
  sliver (§2). The wide run `wave2_worldmap_wide/f01140` shows the same
  shadow. So the cut is not ours, and not the widening.
  `WorldMap_PinSprite` only writes the screen point (160, 80).
- **The cut moves with the ground, not with the sprite.** The sprite stays
  pinned at the view's centre while the map moves under it. On the PC route
  (all Yraall, `AREA033`):
  - `f01140`: standing, facing the camera, on open ground. The shadow closes
    in a 7 px bottom row, rounded and whole.
  - `f01200`: mid-walk. A hedge covers all but the shadow's right edge.
  - `f01260`..`f01380`: the Cedar Woods node, facing away. The hedge's
    diagonal edge runs across the lower left, over the shadow and the left
    foot.
  - `f01620` and `f01740`: the shadow's lower left follows a diagonal
    terrain edge.
  - `f01680`: nearly whole.

  The edge of each cut is the edge of a map feature, and it lies at a
  different place relative to the feet in each frame. A cut in the sprite's
  own texture would sit at the same place in every frame of the same pose.
- **The PlayStation does the same.** These are the sibling checkout's renders
  of the JP disc (`../BreathOfFire3Recomp/analysis/area_shots/`, `warp_shots/`),
  at game resolution:
  - **Whole** (rounded, closing 1..2 rows below the feet in a narrower row):
    `AREA033_f136786`, `f160235`, `f270037`, `f58330`, `f59332`;
    `AREA045_f458500`; `AREA087_f407177`; `AREA088_f422291`;
    `AREA151_f348569`; `AREA152_f311164`; and the warp shots of areas 016,
    033, 087, 088, 115, 151 and 152.
  - **Cut or covered by terrain in front:** `AREA016_f192463` (a flat bottom
    row 13 px wide, as in the owner's crop 1), `AREA033_f12249`, `f141611`,
    `f169626` and `f5568` (hedges), `f187589` (a fence), and `AREA065_f404480`.
  - **The same spot on both platforms:** `AREA033_f141611` is the Cedar Woods
    node on the PlayStation and `f01260` is the same node on the PC
    (`node.png`). Both have the shadow's lower left under the hedge.

  The sibling is the recompiled PlayStation code drawing its own ordering
  table on an emulated GPU. A GPU draws primitives in the order the table
  hands them over, so the order is the game code's. That fits the owner's word
  that the original clips "on some renders". This is not a fault of the
  sibling's renderer, so no note for that project is owed.

### 8.2 The mechanism (case a)

**Superseded in part by [`sprite-draw-order.md`](sprite-draw-order.md) §18
(2026-10-03, the owner's decision to fix it).** That section has the full
order for both the world map and the field:
- the terrain's own lists from `MapView_Build`, list 1 after the sprites;
- the slot order, 7 drawn first;
- `Draw_OtSlot` 6 on both;
- the hypotheses H1..H5;
- the instrument `BOF3X_DRAWORDER` that replaces the "temporary log" asked
  for below, and the live commands for this node and for the field's foot.

One correction to the text below: `WorldMap_PinSprite` belongs to the place
plate's states, not the party.

This is read from the code already taken over
([`sprite-draw-order.md`](sprite-draw-order.md) §2, §15 and §16). It has not
been measured.

`Sprite_DrawPass` walks 0x37 layers. Each layer starts with `DrawLayer_Open`,
which emits one row of the map's cells (row `MapView_Row + layer + 1`) through
the cell handlers (`MapCell_DrawQuads` and the rest). Then come that layer's
sprites, by their `+0x32` draw key. Ordering-table slots are appended at the
tail, so draw order within a slot is emission order. That gives a painter's
order:
- the cells of the rows nearer the camera are emitted after the party sprite;
- wherever those cells' quads reach up the screen over the spot under the
  feet (a hedge, a slope, a cliff, a fence, a raised tile), they paint over
  the shadow, which lies below the feet, and sometimes over a foot.

On flat open ground the next row's quads stay below the shadow, so it shows
whole. That is why the cut depends on the map and on where on it the party
stands.

`MapCell_DrawQuads` chooses the slot from the texture word: bit 14 sends a
quad to slot 4 (7 with bit 30), and the rest go to `Draw_OtSlot` (6 with bit
30). So whether a given cell interleaves with the sprite also depends on the
cell's own flags.

The same mechanism is very likely behind the owner's 2026-09-21 "floor over
Ryu's left foot" in the field ([`sprite-draw-order.md`](sprite-draw-order.md)
§11). That case was also identical all-original.

**Not settled headless:** which slots the party's code-0x84 primitive and the
covering quads land in, and in what order. The conclusion does not depend on
it, because the PC matches the PlayStation at the one spot both have. If the
owner wants the fix below, it needs that measurement first:
- At `worldmap_sliver.txt` frame 1260 (the Cedar Woods node), log the
  ordering-table slot and link position of each primitive committed while
  `Sprite_DrawPass` runs.
- Cover the party's code-0x84 primitive (from `Sprite_Draw`) and every
  `MapCell_DrawQuads` quad whose screen box overlaps 640 x 480 x 300..340,
  y 236..256.
- A temporary log in ours behind an environment switch is enough.

### 8.3 What ours does now, and the proposal

**Superseded 2026-10-03: built as DIV-0071**, neither of the two ways below
but a third ([`sprite-draw-order.md`](sprite-draw-order.md) §19), on world
and field maps alike, off unless `BOF3X_LAYERING=1`.

Ours is unchanged. Capcom's PC port clips where the PlayStation clips, for the
same reason, so this is the original's behaviour. **No ledger entry; the
DIV number reserved for this item is unused.** `known-defects.md` `D199` records it, so it is not
reported again as a port defect.

**Proposal for the owner** (an Intent change beyond the original; not built):
on the world-map areas only, draw the party's shadow after the cells in front
of it. Two ways:
1. Give the party sprite a draw key one layer later on the world map. This is
   simple, but the sprite's body would then draw over terrain that should
   hide its feet.
2. Draw the shadow as its own primitive after the map. This is cleaner, but
   it needs to find out whether the shadow is pixels of the sprite's cell
   texture (its colour is a flat `0x292929`, drawn opaque on the PC) or a
   separate piece of the frame. That means reading the party's frame
   (`Sprite_Draw`'s pieces at `+0x54` / `+0x5A`).

Either way it would get a switch and a DIV entry, tier Intent with the
PlayStation's open-ground picture as the intent.

### 8.4 For the coordinator's live check (optional)

None of this needs a live run to stand. To show the owner the mechanism
on our build:
- `python tools/input_run.py tools/recipes/worldmap_sliver.txt --out analysis/shots/ws_narrow --no-front --env BOF3X_WIDE=0`
  (the shot `wm` at frame 1260, the Cedar Woods node). Expect the hedge over
  the shadow's lower left, as in `f01260`.
- `python tools/input_run.py tools/recipes/worldMapAndAreaTransition_ab.txt --out analysis/shots/ws_route --no-front --env BOF3X_WIDE=0`.
  Expect `f01140` and `f01680` whole, and `f01200`, `f01260`, `f01620` and
  `f01740` cut along terrain edges.

What is wrong: a cut at the same place relative to the feet on every frame of
one pose, whatever the ground. Run the same with `--original "*"` and expect
identical crops.
