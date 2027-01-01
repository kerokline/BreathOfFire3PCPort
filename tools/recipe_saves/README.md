# tools/recipe_saves/

The saves the recipes load, one `NAME.DAT` each - copies of a game slot, made
with `python tools/recipe_saves.py import SLOT NAME`. **Game data: nothing in
this directory but this file is tracked** (`.gitignore`; CLAUDE.md rule 1).

A recipe names its save with a `# save NAME` header line. `tools/input_run.py`
puts that file into the game's slot 0, with the owner's slot 0 backed up under
`bof3/.recipe_slot0/`, and puts the owner's back as soon as the game logs the
load (or when it has exited) - so every recipe opens slot 0 and the game's
slots stay free to play in. Runs queue on that lock for the minute a load
takes; a game that is not a scripted run refuses the swap. `python
tools/recipe_saves.py list` shows the saves, the recipes that use them and
any lock; `restore` puts slot 0 back after a run that died holding it.
[`docs/input-script.md`](../../docs/input-script.md) §1a.

The saves on this machine (2026-09-26), for the record - not their contents:

| Save | Was | Recipes |
|---|---|---|
| `adult_ryu.DAT` | slot 5: adult Ryu, Lv 38, a US conversion (menu square, confirm cross, cancel triangle) | `field_menu`, `menu_screens`, `field_view`, `camera_rotate` |
| `town.DAT` | slot 3: the town of the owner's shop and world-map routes | `shop`, `shop_ab`, `backdrop_kinds`, `worldMapAndAreaTransition`, `_ab`, `worldmap_sliver` |
| `combat.DAT` | slot 0 as of 2026-09-26 07:41: the F12 field save the combat route was recorded from (2026-09-23) - if slot 0 had been re-saved since, this is that later save and the route wants re-importing | `combat`, `combat_ab` |
| `garrBlocks.DAT` | the owner's save of 2026-10-29: Garr leading, Angel Tower's block room (`AREA083`), the party beside the pushed stone block of issue #141 | `garrBlocks` |
| `ropeMiniGame.DAT` | the owner's save of 2026-10-29 (slot 0 as of 16:27): the party before the rope pull of area 75, the beach; a boss fight follows the pull | `ropeMiniGame` |
| `lighthousePowerMiniGame.DAT` | the owner's slot 0 as of 2026-10-30 10:09, copied from the play folder's slot 0 (`game/game/BISLPS00.DAT`) the minute before the recording: before the lighthouse's power-up minigame | `lighthousePowerMiniGame` |
| `bunyanHouseChoppingMiniGame.DAT` | the owner's slot 0 as of 2026-10-30 12:03, copied from the play folder's slot 0: chapter 1, before the scene in Bunyan's house and the woodcutting after it | `bunyanHouseChoppingMiniGame` |
| `vinegarMinigame.DAT` | the owner's save of 2026-11-03 17:29: before the Wellkeeper's minigame at the well of area 68 (effect kind `0x8C`) | `vinegarMinigame` |
| `shisuMinigame.DAT` | the owner's save of 2026-11-03 17:44: before the shisu is made, the prize given near the route's end | `shisuMinigame` |
| `ammoniteBoss.DAT` | the owner's save of 2026-11-03 23:25: area 134 before the Ammonite's chase (chapter 12 run 9, effect kinds `0x82`..`0x84`) and its fight ([`docs/ammonite-chase.md`](../../docs/ammonite-chase.md)) | `ammoniteBoss` |
| `desertToManmo.DAT` | the owner's save of 2026-11-05 10:12: chapter 14 in the desert camp (area 191), before the walk across the Desert of Death (area 189) to Manmo's sand hill and its fight (area 196; D226, DIVERGENCE DIV-0182's 2026-11-05 amendment) | `desertToManmo` |
| `shipPartsMenu.DAT` | the owner's slot 0 as of 2026-10-30 18:12, copied from the play folder's slot 0: the dock (area 128), before Momo's "Did you find everything?" and the parts menu | `shipPartsMenu` |
| `eldritchGene.DAT` | slot 0 as of 2026-10-08 22:02, imported by the owner as `eldrichGene` and renamed with the recipe on 2026-10-10: the save before the gene stone's scene | `eldritchGene`, `eldritchGene_ab` |
| `ending17.DAT` | a crafted save, 2026-10-14: `dolphinBoss.DAT` with its scenario bytes set to chapter 17 at state 0 and the area 0xC7, the checksum at +0x70 recomputed ([`docs/ending-backdrop.md`](../../docs/ending-backdrop.md) 1) - the ending's desert scene without a route to it | `ending17` |
| `myriaFightAndEnding.DAT` | the owner's save of 2026-11-07 14:53: before the walk to Myria (areas 174, 196, 45, 152) | `myriaLeadup` (and the retired `myriaFightAndEnding`) |
| `preMyriaFight.DAT` | the owner's save of 2026-12-05 14:23: area 174, before Myria's question, where the two endings part | `badEnding`, `goodEnding` |
| `pathCouple.DAT` | the owner's slot 0 as of 2026-11-15 20:09, copied from the play folder's slot 0: the party on a path beside a fence, a man and a woman standing by it, the man waving ([`docs/frame-interpolation.md`](../../docs/frame-interpolation.md) section 6, item 17) | `pathCouple` |
| `ultrawideMerchantCull.DAT` | the owner's slot 0 as of 2026-11-21, the same file as `shisuMinigame.DAT`: area 130, beside the shop's counter, an innkeeper to the right in the 21:9 band ([`docs/wide-staging.md`](../../docs/wide-staging.md) 12; [`docs/frame-interpolation.md`](../../docs/frame-interpolation.md) section 6, item 21) | `ultrawideMerchantCull` |
| `angelTowerSkip_west.DAT`, `angelTowerSkip_slot.DAT` | crafted saves, 2026-10-25: `maekyssGorge.DAT` (chapter 6; Ryu leading, Garr second, Nina; Attack formation) with its scenario bytes set to state 2, run 0, step 0 and the area 83 (Angel Tower's pit room) at cell (49.5, 51.5) - the floor against the west end of the pit's walkway - and at (56.5, 54.5) - the bottom of the slot below the pit; entry flags 1; the checksum at +0x70 recomputed ([`docs/angel-tower-ledge.md`](../../docs/angel-tower-ledge.md) 5). For the owner's try of the battle-onto-the-walkway skip; installed as the play folder's slots E and F. Not yet loaded in play | - |
| `angelTowerNatural.DAT` | the owner's save of 2026-12-31: area 83, Angel Tower, in the room before the pit room, by natural play; Ryu, Nina, Garr, Defense ([`docs/angel-tower-ledge.md`](../../docs/angel-tower-ledge.md) 10a) | `angelTowerSkip` |
