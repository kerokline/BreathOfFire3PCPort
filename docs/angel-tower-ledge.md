# Angel Tower's "battle onto the ledge" skip: what the discs and the code say

**Status:** EXPLAINED AND REPRODUCED on the US PlayStation disc (Mednafen,
2026-12-31): **section 11 is the answer** and overrules the "Short answer"
below, sections 5, 6 and 8 and the hypotheses of section 10. Since the same
day the port has it: `AngelTowerSkip`, on by default (DIV-0278,
section 12). Sections 1-10 are the record of how it was found. The owner's
question: on the PlayStation a random battle near a ledge in Angel Tower
could put the party on top of the ledge and skip the puzzle; did the PC port
already fix it, and could it be a launcher toggle?

**Short answer (superseded by section 11).** The skip is **one wrong register in Capcom's party
placement**, `Encounter_PlaceParty`'s recentre: when a wide member (Garr or
Peco, actor records 2 and 6) is sorted to the front, the fight's centre is
moved one cell to a spot that must be "reachable from the centre" - but the
reachability test is started from cell **(z, z)** instead of (x, z)
([`inventory_ops.md`](inventory_ops.md) 5 found this on 2026-10-04 and
kept it as Capcom's). In Angel Tower's pit room (area 83) the raised walkway
around the pit spans the cells where x equals z, so the bogus start lands on
the walkway itself and the test passes; the centre hops up 16 units and the
whole party is placed on top. **The PC has the bug** (the port's code,
inventory_ops.md 5). **The PSP has the bug** (its `BOOT.BIN` loads both
argument registers from the centre's z word, section 3). **The data is
byte-identical on JP, US and PSP** (section 2). So nothing fixed it; the
exploit's real conditions are the party order and the cell, not the
version. A toggle is a one-argument change behind a ledger entry (section 6).

## 1. The mechanism, from the code

`Field_EncounterDue` (`0x530030`, `src/game/event_ops.cpp`) asks
`Encounter_Place` (`0x591F30`, `field_hidden.cpp`) to lay the fight out on
the field map around the leader's position, rounded to the half cell. The
party half is `Encounter_PlaceParty` / `Encounter_PlaceMember` /
`Encounter_MemberClear` / `Encounter_MemberStands` (`inventory_ops.cpp`;
[`inventory_ops.md`](inventory_ops.md) 3):

- `Encounter_PlaceParty` first sorts the wide members (actor record 2 or 6)
  to the front. **If that moved anyone**, it tries six recentre offsets
  (none, +x, -x, +z, -z, none) until one both fits a size-1 footprint
  (`Encounter_CellFits`) and is reached from the centre by
  `Encounter_PathClear` - **called with the centre's z cell as both start
  coordinates** (Capcom's `FUN_801C73A8` passes `_DAT_80143f2a` twice; the
  port `0x592215` the same). The centre moves to the first offset that
  passes, or to the sixth (none) when nothing does;
- each member then starts at the formation's offset from the (new) centre
  (the table `0x6698B0`, by formation, party size and slot, turned to the
  fight's facing), and walks up to eight half-cell steps along one axis (a
  `Rand` bit picks which) and eight along the other, until a spot is both
  *clear* (apart from the members already placed, and reached from the
  centre's cell by `Encounter_PathClear`) and *stands* (`Encounter_CellFits`
  on the placement nibble, no object there);
- `Encounter_PathClear` walks cells x then z, each step open or not by the
  area's **battle placement map** alone (a nibble per cell, PC tag `0xC0800`;
  `Encounter_StepOpen` reads it as a passage class per axis). **No function
  in the path reads a height.** `Encounter_MemberStands` reads
  `AreaMap_Elevation` only to *set* the member's height to the ground under
  the cell it has chosen;
- after the fight `Party_PlaceAtSlots` (`0x532C10`, `field_e1.cpp`) copies
  every member's placed spot into their field record and moves the field
  position to the leader's. Nothing restores the pre-battle position.

The designers' placement maps keep the levels apart: in all four Angel Tower
areas the nibbles along every height step are classes `Encounter_StepOpen`
refuses across it (section 4). The recentre's (z, z) start is the one way
round them, and it only runs when the sort moved a wide member - that is,
when Garr (or Peco) is **not first** in the party order. With Garr leading
there is no recentre and no skip.

## 2. The data: the four areas on three discs

Angel Tower is areas 82 (the entrance, "THIS IS ANGEL TOWER" in its
messages), 84 and 83 (the interior, no messages) and 85 (the top), found by
walking the door sweep's link map ([`door-sweep.md`](door-sweep.md)) from
the Urkan world map, area 88. The pit room is area 83: its link 5 (two
cells, in the pit) leads to area 85. Each area's `.EMI` read from the JP and
US PlayStation discs and the European PSP disc with `tools/psx_disc.py`,
every section hashed:

| section (by load address) | what | JP = US = PSP? |
|---|---|---|
| `0x80104000` | the area map: header, corner heights, cell (collision) bytes, tiles | **identical in all four areas** |
| `0x8002A000` | the battle placement map (5,000 bytes) | **identical in all four areas** |
| `0x800E4000` | the enemy table | JP differs from US / PSP (names: region-diff's text class) |
| `0x801F2C00` | the area's code | US relocated; PSP byte-for-byte JP's |
| audio, textures, palettes, messages | | the PSP's conversions and the language layer, as [`region-diff.md`](region-diff.md) 5 |

This agrees with region-diff's whole-disc census: the only collision or
placement change on any later disc is `AREA004`'s (Dauna Mine's minecart
area, the `area4-walls` layer). The wiki's "one passage is narrower" is not
in Angel Tower's data on any held disc.

## 3. The code: the PSP's executable against the PlayStation's

`tools/psp_pair.py diff` over both PSP ISOs (re-run today; the method and
its limits are [`psp-code-diff.md`](psp-code-diff.md)) pairs every function
of the placement path and gives:

| PSX (GAME.EMI#0) | ours | PSP-EU | verdict |
|---|---|---|---|
| `0x801C73A8` | `Encounter_PlaceParty` | `0x1422F8` | same |
| `0x801C7650` | `Encounter_PlaceMember` | `0x142584` | same |
| `0x801C7880` | `Encounter_MemberClear` | `0x142780` | same |
| `0x801C79C0` | `Encounter_MemberStands` | `0x1428C4` | same |
| `0x801C7FCC` | `AreaMap_CellNibble` | `0x142F10` | same |
| `0x801C8510` | `Encounter_CellFits` | `0x143464` | same |
| `0x801C8600` | `Encounter_StepOpen` | `0x1435D0` | same |
| `0x801C881C` | `Encounter_PathClear` | `0x1437D0` | same |
| `0x801C70D8` | `Encounter_Place` | `0x143A44` | differs: encoding only (field-1 row 230, `E-fold`) |

Three read in full from the PSP-EU `BOOT.BIN` (`tools/psp_elf.py dis`):
`Encounter_MemberStands` and `Encounter_PlaceMember` are the PlayStation's
logic to the step; and **`Encounter_PlaceParty`'s recentre call at
`0x1424A4`** sets `a0` from the centre's z word (`lw` at `0x142494` from the
word the function's own earlier code uses as z, `sra` 16) and then **`move
a1, a0`** - the same z for both start coordinates, `a2` / `a3` the offset
cell's x and z. The PSP kept Capcom's bug. The PC's port of these functions
is byte-level faithful to the PlayStation's except `Encounter_OnScreen`'s
lost lower bounds (D56, restored as DIV-0116), which can only refuse a fight,
never move a member.

## 4. The replay: every floor position of the four areas

`tools/ledge_replay.py` re-runs the party placement exactly as section 1
describes it - the formation and recentre tables read from the player's
`BOF3.exe`, the map and placement map from the area file - from every
walkable cell at its four half-cell positions, for every facing, formation
(six), party size (two and three), wide-member slot and `Rand` bit. It
flags a start when a member lands on a cell whose mean corner height is
`--lift` (4) or more units above the start's, or that walking cannot reach
within `--far` (8) cells - the walk by the collision bytes and the slope
rule (`AreaMap_TooSteep`: a step is refused when the shared edge's corner
sums differ by more than 4, so two flat cells may differ by 2 units; `--step`).
Objects are not modelled. `--fixed-recentre` runs the same with the recentre's
path test started from the centre's own cell.

| area | starts flagged | with the recentre fixed | what they are |
|---|---|---|---|
| 83 (the pit room) | 15 | 9 | **six starts on the floor beside the raised complex put the party on top (lifts of 16 and 20): two west of the walkway, two west of its southern stem, two at the bottom of the slot below the pit** - every one only with the wide member in slot 1 or 2, every one gone with the recentre fixed. The nine left are a wall-notch cell on the walkway's east edge that a member can be placed in from the walkway (a placement nibble on a blocked cell: no skip) |
| 84 (the walkway with the gaps) | 10 | 10 | small ramp cells inside the raised walkway; the walkway's 24-unit step is never crossed |
| 82 (entrance) | 269 | 270 | one staircase: each landing is the row one or two steps up the ramp |
| 85 (top) | 0 | 0 | |

The pit room, read from the data: a walkway ring (height 40) around a
two-cell pit that is the link to area 85; a stem of the same
height running south from the ring's middle; floor at 24 all round, 16
below, with no ramp - the block puzzle is how the player is meant to get up.
The six flagged starts are the floor cells touching the complex where the
recentre's bogus (z, z) start cell happens to lie on the complex and its
offset cell has a placement nibble of 5 or more. **Section 7 shows none of
them is reachable as a fight centre**: each needs the leader on the half of
the cell against the raised face, and the walk's slope test holds the
leader a full cell off such a face. Formation matters only in
which members then find room: from the west cells Attack, Chain, Magic and
Refuge place all three on the ring and Defense does not; from the slot's
bottom Defense works too. "Defense only" is not what the model finds; "Garr
not leading" is the condition it finds in every case.

## 5. Why the owner could not reproduce it on the PC

Because the PC never does it (section 7). The model's six cells looked
reachable on paper; in the game the leader stops a whole cell short of a
raised face, so the fight's centre - the leader's position rounded to the
half cell - never takes the half that makes the recentre hop. The corridor
behind the walkway (rows 48-49) has placement nibble 0 end to end, so no
fight can even be placed from it; the sampler watched 900 attempts there
fail at the first member.

## 6. The toggle (if the mechanism were the recentre)

The whole exploit is one argument: `Encounter_PlaceParty`'s recentre test
from `(Cell(CentreZ()), Cell(CentreZ()))` instead of `(Cell(CentreX()),
Cell(CentreZ()))` (`inventory_ops.cpp`). Fixing it is Capcom's evident
intent and a ledger entry; keeping it is the PlayStation's behaviour and
what speed-runners use. Either way it is a `BOF3X_ORIGINAL`-style switch
with a launcher line, half a day with the live check. The owner's call:
default fixed with the skip as an option, or default as shipped.

## 7. The trials on this engine (2026-10-26)

Live, read-only sampling of the owner's game (the placement scratch at
`0x6BE078`, `0x903780`, `0x7E06E0`, the leader's record) and three
deterministic harness runs (`tools/recipes/angelTowerSkip_se1..se3.txt`,
`angelTowerSkip_corner.txt`; crafted saves `angelTowerSkip_*.DAT` from
`maekyssGorge` with Defense and Ryu, Nina, Garr), the sampler attached:

| where the leader stood | what happened |
|---|---|
| the corridor behind the walkway, rows 48-49, x 50-63 | every step an attempt, every attempt refused at the first member (placed bytes 0); 900+ steps, no fight. Nibble 0 along the whole row |
| the nook west of the walkway's west end | the leader's x never left 49.00 (the slope test), so the centre's half was always the wrong one; refused every step |
| the slot below the pit (save F) | a sloped hollow: the ground reads the high corners, the sprite stands in the brick, no walking |
| the south-east floor, three starts, Defense, Garr third | a fight at step 149 from (61.5, 55.0), the party placed in a line on the floor, heights 24; the other two starts had no successful placement in 600 steps. The model reproduces the recorded placements where the sample is clean (the first attempt of the first trace matched spot for spot; 12 of 13 accepted spots pass the cell-fit rule under this map indexing, no other indexing fits) |

Also read on the PlayStation side and found the port's, instruction for
instruction: `AreaMap_CellNibble` (`0x801C7FCC`: width from the map
header's first byte, index width x z + x, even index high nibble),
`Encounter_StepOpen` (`0x801C8600`), `Encounter_CellFits` (`0x801C8510`),
`Encounter_PathClear` (`0x801C881C`); and the placement tables - the party
offsets verbatim in `SLPS_009.90` at `0x800FEE20`, the jitters, enemy
offsets and recentres verbatim in GAME.EMI#0. The fight's centre is the
leader's position: movement op `85` copies `ObjTrio[0]`'s x and z into
`Field_Kind2X` / `Z` every frame it runs, so there is no camera lag to carry
the centre onto the walkway. The escape path moves only the kind-2 point
(`FieldStep`, 4 cells along the facing) and `Party_PlaceAtSlots` puts it back
on the leader.

## 8. What is left

The video (GeneFreakPlays, "Breath of Fire III (PS1) - Angel Tower skip")
shows the party fighting above the pit and ending on the walkway after an
escape, having started on the floor. Nothing measured here produces that:
not on the PC in the game, not on the PlayStation by its code and data as
read. Readings not excluded:

1. the video's disc is the one release not held (PAL English,
   `psx-eu-en`), or a modified image, or an emulator state;
2. a path outside the functions read here - the candidates left are the
   walk itself (could the PlayStation's leader reach the half-cell the PC's
   cannot? `AreaMap_TooSteep`'s twin `FUN_801A31F4` and the leader's step
   probe were not compared) and whatever runs between a battle's end and
   `GameMode5_Place`.

The decisive test is the archival sibling: run the same crafted save on the
PlayStation build there and try the video's route. That is a session of its
own.

## 9. PlayStation trials in Mednafen (2026-10-26)

The sibling's Mednafen oracle (`../BreathOfFire3Recomp/tools/mednafen_ctl.py`),
driven with the PSX RAM read from the emulator's process (the leader's
record `0x80145E8C`, the followers at `+0x140` strides, the camera focus
`Field_Kind2X/Z` `0x80149304`, the placement scratch `0x80143F24`; the US
build keeps the save-block globals 4 bytes later). Saves crafted from
`maekyssGorge` with `tools/save_convert.py pc2psx` onto a copy of the
sibling's JP card (entries renamed `BASLUS-00422BOF3nn` for the US disc).

- **A crafted save with the scenario bytes zeroed (the way the PC recipe
  saves are made) loads with the walk's height test off**: the leader
  climbed the 16-unit ring step and the 24-unit west step freely until an
  in-area link reloaded the room. Keeping the parent's scenario block
  (only area, facing, x, z changed) loads into the real rules at once. The
  first "walked onto the walkway" result was that artefact, not the game.
- **Under the real rules the PlayStation walk is the PC's**: from the
  corridor (rows 48-49) the leader stops at z 49.0, a half cell short of
  the ring's north face; the stair side-entry is refused; the 24-unit drop
  at the west landing is refused.
- **The placement is the PC's too.** On the JP disc (Normal formation,
  Garr first, then Ryu first) and the US disc (Ryu, Nina, Garr; Normal):
  five to ten minutes of pacing the corridor at x 54-61, the corridor's
  east end, the nook beside the ring's east face (x 64-65, rows 50-53),
  and the "come north along the east face, turn left at the corner" loop
  the owner described - every attempt refused (the scratch at
  `0x80143F24` shows an attempt per step once the counter is due, the
  centre at the leader's half cell, the probes cycling, no spot kept).
  Fights that did fire were all on open floor and placed the party flat.
- **US and JP placement code are identical**: the nine functions of
  section 3 compared between the two discs' `GAME.EMI` section 0 with
  relocation masked (uniform shift `-0xFF8`): zero differing words.
- Formation byte 0 is the game's **Normal** (`BATE.EMI`'s ten 20-byte
  records: 1-member Normal; 2-member Normal, Attack, Defense; 3-member
  Normal, Attack, Defense, Chain, Magic, Refuge - index
  `(n-1)^2 + formation`).
- `Field_EncounterDue`'s on-foot test (the step's destination cell must
  have cell byte 0) explains the commenter's "no encounters along that
  passage": the cells beside the ring's east face carry byte `0x20`.
- `L1` rotates the party order on the field (the field leader is slot 0).

**Correction after the third video (a 54 s short, "Platform Glitch at Angel
Tower") and a closer read of the second.** The "camera pan" is not a pan.
In the second video the party walks down the west stair onto a light-blue
glass tile, stands on it for two seconds, the screen fades with the party
drawn translucent, and the view comes back over the pit with the party
in the corridor north of the ring; in the third, Garr walks down to the
same tile, the fade comes at 1.4 s, and at 2.2 s the party stands on the
ring's north-west corner before any fight. The battle's own camera move
(measured here: the focus glides four cells along the walking direction
when a fight fires) is what the first video shows after the arrival. So
the mechanism is a **teleporting platform object** in area 83, not the
encounter placement, and the blocks are untouched in all three videos.
The room's objects (the glass tile, the blocks) are not in the replay
model and were never used in these trials; the previous reading below is
kept for the record.

**The camera look (owner, 2026-10-26).** The blue tile is one of Garr's
blocks, not a lift, and the fade in the second video is the player's
camera look. On the PlayStation **R1 held with a direction pans the view**
(snapshot mid-hold; the leader does not walk while R1 is held), the view
glides back over about a second after release; the kind-2 object does not
move for it (the pan lives in view words around `0x80143FF4`,
`0x801440DC`, `0x80144068`, `0x801468B4`, `0x801469E4`). R2 with a
direction only walks. **The cell plane and the corner heights at
`0x80104000` do not change during or after a pan** (diffed at rest, mid
hold and two seconds after, both directions, zero bytes), and the live map
equals the disc file. Five rounds of "pan west, release, step west at
once" from the east nook produced no placement attempt and then an
ordinary floor fight. So the look does not expose cells to encounters and
did not change a fight's layout here; what the three videos share remains
unexplained by anything measured on this disc. Candidates left: the state
the videos' saves carry (story flags the room's script reads), and an
object state the model does not hold.

**The blocks write the cell plane.** Right after a load the live map section
at `0x80104000` differs from the disc file in three 2x2 footprints set to
`0x11` - cells (48-49, 52-53), the west nook against the ring's west face,
and (45-46, 61-62) and (55-56, 61-62) on the south-west floor - and in four
more 2x2 footprints of `0x10` in the per-cell table that follows the plane.
Those are Garr's pushable blocks: the room's objects carry their collision
into the plane, which is the one run-time change to this map measured. The
replay model reads the disc's plane and so never sees a block; a block
pushed against the ring changes what the walk and `Field_EncounterDue`
see there, and is the obvious next thing to try with the attempt logger
(push one against the ring's north face from the corridor side, then
pace beside it).

**What the videos show that none of this reproduces**: in the first video
the party stands still at the corridor's east corner (x 64-65, rows
49-50) and, before any battle screen, **the camera pans west on its own
to the pit** over about 1.5 s; the fight is then laid out around that
point, on the ring. On the PlayStation here the focus never left the
leader: not when pushing into the face or the corner, not under Select,
L1/L2/R1/R2, Square or Circle with a direction. So the open question is
what moves the kind-2 object away from a standing leader in that room -
the area's own script (`0x801F2C00`), a state of the leader's movement
script when the followers are wedged at the corner (the owner's reading),
or the field objects, which the model does not carry. The second video's
fight fires two seconds after a fade at the same corner, consistent with
the same mechanism.

The harness pieces (RAM reader, waypoint walker, escape, pacing loops,
attempt logger) are in this session's scratch
(`...ee597d-30be-4bee-afc7-4c65e6262b37\scratchpad\mdfn_*.py`), worth
moving into `tools/` if the oracle is used again.

## 10. A runner's recipe, and the leftover-map hypothesis (2026-12-31)

**Status of this section:** HYPOTHESIS. The recipe is a runner's report, the
code reading and the replay are ours, and **nothing here has been run in the
game**.

**The source.** The owner found Zheal's any% route notes
([Google Docs](https://docs.google.com/document/d/1K1L5Oatcj5X_QZxT3v5L8-vQtLa0PprPT1NN2QsOky0/edit)).
The notes do not name a disc or a platform. In our words, the set-up is:

1. on the world map: Garr first, Defense formation;
2. in Angel Tower, get a random fight in the room before the skip;
3. in the next room, stand behind the ledge;
4. change the formation to Normal;
5. make Nina the leader and get a fight there.

**What sections 7 and 9 did not try:** a fight in the room before (step 2),
and Garr first in the battle order with Nina leading the field (steps 1 and
5). Most of those trials started from saves made inside area 83.

**The party has two orders, and placement reads the battle's.** The field's
is `0x904062` (leader first), the battle's `0x904065`.
`Encounter_PlaceParty` takes its wide members from `0x904065`. The L swap
(`Field_SwapExchange`, `0x52EE70`) writes only `0x904062`; the menu's
formation screen (`0x58F370`) swaps bytes of `0x904065`. So if step 1's
"first" is that screen's order (likely, not confirmed), Garr is still first
for placement after step 5, the sort moves nobody, and **the (z, z)
recentre of sections 1 and 6 never runs**. It would then not be the cause.
"Not leading" in sections 1 and 4 means not first in `0x904065`.

**The hypothesis: area 82's placement map is still loaded in area 83.** With
its own map, the corridor (rows 48-49) refuses every fight along the
walkway. `tools/ledge_stale_map.py` replays the corridor, x 48-66, with Garr
first and another area's placement map in its place. A setup is one start
half cell, facing and `Rand` bit:

| placement map | Normal | Attack | Defense | Chain | Magic | Refuge |
|---|---|---|---|---|---|---|
| 83 (its own) | 0 | 0 | 0 | 0 | 0 | 0 |
| **82 (the entrance)** | **14** (10) | 4 (2) | 0 | 4 (0) | 0 | 0 |
| 84 (inside) | 0 | 0 | 0 | 0 | 0 | 0 |
| 85 (below the pit) | 184 (0) | 173 (0) | 28 (0) | 193 (0) | 134 (0) | 125 (0) |

Setups that put anyone on the walkway; in brackets, the whole party. With
82's map the ten whole-party setups in Normal start at x 55-56, z 48-48.5,
in the corridor behind the pit. That agrees with the recipe's place and with
its change from Defense to Normal.

**What speaks against it, or is not known:**

- **No mechanism was found.** Nothing read so far leaves the old map in
  memory (PC `0x8C3D80`; PlayStation `0x8002A000` JP, `0x80032000`
  Western). The area loader was not read for this.
- Which room is "the room before" is not confirmed. 84's map lifts nobody,
  so if the room is 84 this hypothesis is wrong.
- Four maps were tried, and a wrong map can lift someone by chance: 85's
  does, in every formation.
- The replay leaves out the enemies' placement, `Encounter_EnemiesReachable`,
  the on-screen test and the room's objects. Any of them can refuse a fight.
- Step 2 may only reset the step counter, so that the next fight comes at a
  known distance.

**The test (planned for 2027-01-01).** On the PlayStation first (Mednafen, section 9's
method), because the videos show the skip there:

1. Start in the room before, from a save that keeps its parent's scenario
   block (section 9's first item). Battle order Garr first, Defense.
2. Enter area 83 **without** a fight. Compare the 5,000 bytes of the
   placement map in memory with each area's section on the disc. This is the
   control.
3. Do it again **with** a fight in the room before, won once and escaped
   once. Compare again.
4. If the map is not area 83's, the hypothesis stands: set Normal, make Nina
   the leader, and walk the corridor at x 55-56. Record the member spots.
5. If it is area 83's both times, the hypothesis is dead. Run the recipe
   anyway, and record what differs from section 9's runs: the battle order
   `0x904065`, the kind-2 point, the step counter and the centre.
6. Then steps 2 and 3 on the PC, at `0x8C3D80`.

### 10a. The owner's save, and what it does to the hypothesis (2026-12-31)

The owner made a save by natural play in the room before the skip room:
Ryu, Nina and Garr, Defense, both orders `0, 1, 2` (Ryu, Nina, Garr). Kept
here as `tools/recipe_saves/angelTowerNatural.DAT` (not tracked). It stands in
**area 83** at (12.0, 16.5), in the 516-cell room at x 2-47, z 4-25.

**The room before is area 83 too.** The link lists, read from `BOF3.exe`
(descriptor `+0x20`): 83's link 0, at cells (12-13, 18), leads to area 83 at
(23.5, 67), the pit room's side. 82 has no link to 83 and 83 none to 82; the
ways into 83 from another area are 84's link 10 and 85's link 0. **So the
leftover map cannot be 82's**: on foot the area before 83 is 84, and 84's
map lifts nobody. Section 10's hypothesis is dropped.

**What takes its place (HYPOTHESIS, not run).** `Area_Enter` (`0x594E60`)
loads an area's file only when the area number changes. Link 0 stays in 83,
so nothing is read from the disc at that door: the placement map and the
cell plane in the pit room are whatever the room before left in memory. If a
fight there changes them and nothing loads them again after it, the change
comes through the door. That would explain why the recipe wants a fight in
the room before. Not read yet: what a fight writes over, and whether the way
out of a fight loads the area's file again. Read on the PC's code; the
PlayStation's `0x801A0AA8` was not read for this.

**The test's changes.** Start from this save, in place of the crafted ones.
Put Garr first in the battle order (the menu), which the save does not have.
Steps 2 and 3 compare the placement map **and** the cell plane, before the
fight, after it, and after the door. The save differs from the crafted ones
in its scenario bytes too, so run the recipe without the fight as the control.
`tools/save_convert.py` refuses the save for the port's own tail at `0x10B0`
(`BOF3XTL`); with the tail zeroed in a copy it reads it.

## 11. The answer (Mednafen, US disc, 2026-12-31)

**A fight writes over 64 bytes of scratch that, on the Western discs, lie
inside the battle placement map, on the rows of the corridor behind the
ledge. The door to the pit room stays in area 83, so the map is not loaded
again, and the corridor that refuses every fight now takes one.**

**The write.** A decompressor keeps its state in a block at a fixed address:
`0x80164028` and `0x80164064` (US executable) build `0x800327A0` with `lui` /
`ori` and store the source pointer, the scratchpad pointers and `s0..s7` at
`+0x00..+0x3F`. The caller is `0x80163238`. Section 9 of the area file, the
placement map, is loaded at `0x80032000`, 5,000 bytes.

| disc | placement map | the block | |
|---|---|---|---|
| JP | `0x8002A000..0x8002B387` | `0x8002B7A0` (`0x80164A18`) | outside: no skip by this cause |
| US | `0x80032000..0x80033387` | `0x800327A0` (`0x80164028`) | **inside** |
| EU | `0x80032000..0x80033387` | `0x800327A0` (`0x801642DC`) | **inside** |

(Read from the three discs; the map's bytes are the same on all three. The
French and German discs were not read for this. Only the US disc was run.)
Byte `+0x7A0` of the map is row 48, column 64: the block covers the map's
rows 48 to 50, and row 49 is the corridor.

**The runs**, from the owner's save (section 10a):

| run | the placement map | the corridor (z 49.0) |
|---|---|---|
| loaded; then through the door, no fight | the disc's, 0 bytes differ | |
| in a fight in the room before; after the escape; after the door | 26 bytes differ, rows 48-50, still there at each step | |
| after that fight, Defense, battle order Ryu, Nina, Garr | damaged | no fight in 25 s |
| after that fight, Normal, battle order Garr, Ryu, Nina, Ryu leading | damaged | **a fight in 1 s; Ryu on the ledge (53.5, 50), height 40. After the escape he walked into the pit and the party was in area 85** |
| the same, Nina leading | damaged | a fight; Ryu on the ledge, but Nina on the floor: no skip |
| control: no fight before, Normal, Garr first | the disc's | no fight in 24 passes |
| the control's game with only the 26 bytes written in | damaged | **a fight in 1.3 s; Garr and Ryu on the ledge** |

The formation and the battle order were written to RAM at `0x80144F58` and
`0x80144F5D`, not set in the menu; the leader was changed with L1.

**What the recipe's steps do.** After a fight the party gathers on the field
leader, so the leader must be one who lands on the ledge. With Garr first,
the replay on the damaged map gives Defense no placement from any spot the
leader can reach, and Normal many: hence "change to Normal". Which slot lands
up there depends on the spot, the facing and the `Rand` bit; the recipe's
choice of Nina suits an order in which she takes the slot Ryu had here.

**Every formation, replayed on the damaged map** (`place_party` of
`tools/ledge_replay.py`, Garr first in the battle order; starts x 48 to 62,
z 48 to 49 by half cells, four facings, both `Rand` bits). Enemies and the
on-screen test are not modelled, so these are counts of setups, not odds, and
only Normal was seen to work in the game.

| formation | setups that fit | 1st on the ledge | 2nd | 3rd | all three |
|---|---|---|---|---|---|
| Normal | 41 | 24 | 34 | 12 | 5 |
| Attack | 16 | 14 | 14 | 12 | 9 |
| Defense | 0 | 0 | 0 | 0 | 0 |
| Chain | 56 | 43 | 0 | 32 | 0 |
| Magic | 14 | 12 | 2 | 0 | 0 |
| Refuge | 18 | 16 | 0 | 9 | 0 |

With the disc's own map every count is 0. With no large member Defense has 16
setups, all of them on the floor.

**Why the earlier trials failed.** They had no fight in the room before, and
the JP disc cannot do it by this cause.

**The PC port.** The map is its own array (`0x8C3D80`), section 7 found the
corridor refusing 900 attempts, and there is nothing to write over it:
`BOF3.exe` keeps no twin of the decompressor, since it ships the arenas
decompressed ([`type1-compression.md`](type1-compression.md) 1). The recipe
run on the port has no fight in the corridor (section 12).

**The PSP (read, not run).** It keeps the map at the Western offset: its
`AREA083.EMI` loads the same 5,000 bytes at `0x32000` of the PSP's copy of
the PlayStation's RAM, and `BOOT.BIN` reads it there (`0x142FE0`). What is
gone is the other half: a scan of `BOOT.BIN` for an address pair making
`0x327A0` (or JP's `0x2B7A0`) finds none, and the PSP ships the type-1 arenas
already decompressed ([`psp-stand-ins.md`](psp-stand-ins.md) 4.1). So the
players' "the PSP fixed it" is likely right, as a side effect: nothing found
there writes over the map. A write through a computed address is not excluded.

## 12. The port's switch (DIV-0278, 2026-12-31)

`AngelTowerSkip` (`src/game/field/angel_tower_skip.cpp`; the launcher's Game
Options, Release Differences, "Angel Tower Skip"; on by default since the
same day, the owner's call: the skip is well known and speedrunners use it;
the presets Recommended and PlayStation keep it on, and PSP, As shipped and
Repaired turn it off). When a
battle in area 83 gives the field back (`GameMode5_Leave`), it writes the 64
bytes that the US disc's decompressor leaves over the map. They stay until
the area's file is loaded again, as on the disc. No flag of our own is kept.

**Why the bytes and not "allow battles here".** The nibbles are size and
passage classes: they decide who can stand where, so a made-up value would
give other landings. Of the sixteen words, the corridor's first (`+0x20`) was
the same in every dump and savestate kept; its second (`+0x24`) is a count
seen from 1 to 4, and `+0x00` follows the last data unpacked. The switch has
them as one fight left them after an escape.

**Two differences from the disc.** The disc writes the block during the
fight, ours after it: only a fight's own placement comes before either. And
only area 83 is written, where the disc writes over every area's map.

**The runs** (`tools/recipes/angelTowerSkip.txt`, the owner's save, the
64-bit build; the formation, the battle order and the step counter poked, the
door through the harness's `door` step, the rest walked):

| | the switch on | off |
|---|---|---|
| the corridor's first word after the first fight, and after the door | `0x80146488` | 0 |
| pacing the corridor, the step counter full | **a fight; all three members at height 40, on the ledge** | no fight in 12 passes |
| after the escape | the leader at (56.0, 50.0), height 40; he walks into the pit | |
| the end | area 85, Garr's scene there begins | |

The recipe ends `done` with the switch on, and fails at its
`until ... == 5` after the pacing with it off: that is the control's answer.

**Nina leading, as the runner's recipe has it** (the same day, the same
build; `tools/recipes/angelTowerSkip_nina.txt`). Defense for the fight in the
room before; then, in the corridor, Normal (poked) and Nina put in front with
L1.

| battle order | on: Nina lands at | after the escape | off: 8 rounds of the corridor |
|---|---|---|---|
| Garr, Nina, Ryu | (56.0, 50.0), height 40 | into the pit, area 85, Garr's scene | no fight |
| Garr, Ryu, Nina | (57.0, 49.5), height 40, the ledge's rim | the same, when she steps toward the pit; a step along the wall first drops her back into the corridor | no fight |

On the US disc Nina, last in the battle order, landed on the floor in the
fights seen (section 11). Those started elsewhere in the corridor; the two
were not run from one spot. With the switch off, pacing that overshoots the
corridor to x 64 has an ordinary fight there, on the floor.

## Tools used

`tools/psx_disc.py get` (the area files, `BATE.EMI` for the formation
names, `BOOT.BIN`), `tools/psp_pair.py diff` (the pairing verdicts),
`tools/psp_elf.py dis` (the three PSP functions), `tools/ledge_replay.py`
(new; section 4), `tools/ledge_stale_map.py` (section 10). Extracted files and the replay's printouts stayed in
scratch (CLAUDE.md rule 1); this doc gives counts, addresses and the six
cells' places in words only.
