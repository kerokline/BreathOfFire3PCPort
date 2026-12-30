# The disc-patch round: a romhack's kept-section changes as a mod

**Status:** IN PROGRESS (issue 216). Staged 2026-11-10; staged again
2026-11-11 against `main` `8d2d987d`, after the image-layer round merged (PR
224), and group M run the same day: its five measurements are in
[`romhack-mods.md`](romhack-mods.md) section 8 and they change sections 1 and 3
below. Groups A, B, E and C are built (5a, 5b, 5c, 5d): the mod builds on the
player's machine, with the overlays' table numbers as cells of the table files
(the image-layer round's group D), and the launcher hands its layers to the
game, with a check box at the left of the mod's row to turn it off. D (the
release) is held by the owner's call 1. Merged as PRs #227 (the round), #232 and #233
(the behaviours, 6a to 6c), #239 (version 1.4, 6d) and #244 (the `en-150` build, 11). The owner played
the 1.0 mod with its ten behaviours on 2026-11-12 ([`owner-review.md`](owner-review.md));
1.4's rules and the `en-150` build are not played. Step 4 of
romhack-mods.md section 6.
Read that note first: it holds the measurements this plan stands on. `main`
holds the three things the round starts from: `tools/vcdiff.py`,
`tools/disc_patch_census.py`, and `author` / `url` / `credit` in `mod.toml` and
on the Mods tab.

**This round is the gate for the image-layer round's group D** (a romhack's
edits to the rows of a table, [`image-layer-round.md`](image-layer-round.md) 5):
that group is written into this round's builder, so it is group E here and
starts when group B is done.

The owner (2026-11-09, issue 216): a process that turns a romhack into a mod
package, "exactly the kind of mod people would be used to"; the first one is
*Breath of Fire 3 Definitive Edition 1.0* by TheGreatBen, repackaged with his
permission on the condition that he is credited.

## 0. The shape in one paragraph

A new mod kind, `disc-patch`. The zip holds `mod.toml` and the author's
`.xdelta`, byte for byte as he released it. On the player's machine the build
step applies the patch to the player's own disc in a temporary file, runs the
**existing** builders on the original disc and on the patched one, and keeps
the chunks that come out different: that set is the mod's layer,
`cache\opt\<layer>\dat\`, listed in the manifest as the mod's. Nothing about a
section's format is learned again, and the importer's hash gates are not
touched, because the importer never sees the patched disc - the mod's step
does. The text builder does not see the patched disc whole either: it is given
the original disc with the patched sections put in only where the PC keeps the
section (group M, measurement 1). This round carries only what the PC holds as DAT chunks (662 of this
hack's 1,551 edit runs: scripts, text, enemy tables, images). Everything else
is counted and reported to the player, never dropped in silence.

## 1. What is settled, and what is not

Settled by the measurements (romhack-mods.md 1 to 3):

- The patch format is xdelta3's VCDIFF with DJW; `vcdiff.py` applies this one
  in 6 seconds and catches a wrong disc at the first window.
- The base is `psx-us`, track 1: the first 442,938,048 bytes of the
  single-file image, or the redump `(Track 1).bin`. The step must take either.
- `importer.py build` refuses the patched disc at the first changed chunk, and
  with the gate waived stops at `base/exe` (BATTLE section 15 is 8 bytes
  longer). So the round does not go through `importer.py build`.
- 52 base chunks differ: 51 enemy tables (`widen`) and area 63's image.

### 1a. Group M as run (2026-11-11; romhack-mods.md 8 has the numbers)

| | Asked | Answer | What it changes |
|---|---|---|---|
| 1 | Does `loc_build.py` take the patched disc? | **No, and yes.** The patched disc whole is refused twice: the builder finds its label tables in the overlays by Capcom's numbers around them, and the hack changed those numbers (the character records, the formation pairs). Given the original disc with the patched sections put in at `0x80010000`, `0x8001A000` and `0x0E001000` only, it builds with no refusal: 78 area script blocks, 44 pool chunks, 2 corrected copies (kind 19, DIV-0203) and 1 area page differ from the original's layer, and nothing else | step 4 below builds from a **hybrid disc**; the label and name edits in the overlays are group E's |
| 2 | An `opt/` chunk over a `loc/` chunk of the same tag | **The last one walked wins**: `LoadDatFile` walks the file, then the language layer, then each `BOF3X_OPT` layer in order, and a kind-0 chunk is copied to its tag whoever sent it (`dat_load.cpp`, read; not run). So the layer holds whole chunks. One consequence: a language's enemy names are 12-byte chunks laid over the base's table, so the mod's whole table, walked later, blanks them | step 3 writes the names again after each enemy table |
| 3 | What the patch's ADD data is | 567,385 literal bytes: 531,110 are sector addresses and error-correction bytes, 27,607 the author's edits, 6,687 the disc's directory, **1,981 Capcom's bytes** carried as they are. 4,129,805 more bytes are 3,111 runs of one repeated byte (fill) | owner call 2: not zero, so the file stays out of the repository |
| 4 | Area 154's kind-7 section; the two images | The kind-7 section is **the sample body of the area's sound bank**, which the PC keeps as a kind-2 chunk: the census's `dropped` is wrong for it. Seven whole sectors differ and the bank built from it is 161,448 bytes shorter. Area 63's image is a base chunk, copied; area 115's is a language page, built by `loc_build.py` | owner call 5 (new): is the bank change meant |
| 5 | A PC-based install | The same text set, one more area block (79), and one more text slot kept as the PC shipped it (497 against 496) | step 4 runs the way the install's language layer was built; the layer is built per install, not shipped |

The five as they were asked:

1. **Does `loc_build.py` take the patched disc?** `loc_build.py all --disc
   <patched> --cache <a copy of a psx-us cache> --lang en-US`, then its
   `loc\en-US\dat\` against the original's, chunk by chunk. Expected: about
   66 area script blocks and the shared text pool differ and nothing else. A
   refusal (a width check, a control code) is a finding, and decides whether
   the text half is in this round at all.
2. **What the engine does with an `opt/` chunk over a `loc/` chunk of the
   same tag** for a script block (`0x80010000`, kind 0) and for a name-table
   chunk. The reading-row layer is a kind-18 side chunk and area4-walls a cell
   plane, so neither proves it. If the last layer walked wins, the mod's layer
   holds whole chunks. If not, the round needs the answer before group B.
3. **What the patch's ADD data is.** The xdelta's data sections unpack to a
   few megabytes against about 40 KiB of real edits; the rest should be raw
   sector addresses and error-correction bytes, which change when files move.
   Count the ADD bytes by where they land (sector header and ECC, or user
   data; inside a changed section, or not). The number that matters for
   rule 1 is how many ADD bytes are Capcom's content that the encoder did not
   find a copy for. This feeds owner call 2 below.
4. **Area 154's kind-7 section and area 115's image**: the first is `dropped`
   in the census; say what it is. Both images: do they pass the PC's kind-1
   transform as the originals do?
5. **A PC-based install** (the PC's `DAT\` plus the US disc for English): the
   same layer over it, or a different chunk set? The enemy tables are
   language-neutral and `base/`'s are the same bytes whichever source built
   them (importer.py's `widen` note), so those should be. The text is built
   against the PC's containers there (`build_languages`), so run measurement 1
   that way too.

## 2. The format

```toml
[mod]
id = "definitive"                  # the folder; the layer is mod-<id>, so 19 characters at most
name = "Definitive Edition"
version = "1.0"
author = "TheGreatBen"             # required for this kind
url = "https://www.romhacking.net/hacks/10312/"
credit = "..."                     # the author's line, his words
kind = "disc-patch"
requires = ["en-US"]

[disc-patch]
build = "psx-us"                   # a fixtures.toml build id; a closed list in the tool
patch = "definitive-1.0.xdelta"    # a file at the zip's root
patch_sha256 = "d321b7af..."       # of the author's file
result_sha256 = "830f07f8..."      # of the patched data track
```

- `.xdelta` is a new allowed member extension, for this kind only. The
  existing bounds hold it (1.35 MiB against 4 MiB a member).
- `author` is required here; `mods.py` refuses a `disc-patch` mod without it.
- `result_sha256` makes the build step's output checkable before anything is
  built from it: a patch that applies but not to these bytes stops there.
- A second file, the author's readme, is worth carrying if he wants it shown;
  not in the first cut.

## 3. The build step

`tools/disc_patch_build.py`, run by `mods.py` as `ruby_build.py` is
(`KINDS[kind]["builder"]`; `build_layer` needs its reading-row words made
general first).

1. Find the player's disc of `build` (`<home>\sources.toml`). None held: the
   mod's state is `needs`, with the disc named, as a language is today. A
   source may be a `.zip` (the owner's install holds its discs that way): the
   importer's own unpacking under `<home>\cache\tmp` is used, and the patch
   reads the data track from there.
2. `vcdiff.apply_file` into a temporary folder under the home (443 MiB; say so
   before, remove after, also on failure). Check `result_sha256`.
3. **Base chunks.** For every recipe row the build is a source of, get the
   payload from the original and from the patched disc through the same
   transform (`importer.DiscSource.get`, `TRANSFORMS`); where they differ, the
   patched payload is a chunk of the layer. The experiment's wrapper
   (`build_as_us2.py`, romhack-mods.md 3) is this loop with a counter.
   - **An enemy table is followed by its names.** The layer is walked after
     the language layer, so a whole table from it blanks the names the
     language laid (1a, row 2). After each enemy table the layer holds the
     language's name chunks again, made by `loc_build.convert_enemy_names`
     from the patched table and the patched disc, so a name the hack changed
     is the hack's.
   - **A sound bank** does not go through `TRANSFORMS` (`vag.importer_source`,
     which returns nothing for a bank that is not the recipe's). The step
     builds each bank from both discs and compares. A changed bank is carried
     or reported by owner call 5; until that call it is reported.
4. **Language chunks.** Not the patched disc: `loc_build.py` refuses it (1a,
   row 1). The step gives the builder a **hybrid disc**: the original disc's
   files, with a section of the patched disc put in where the two differ and
   the section's load address is one the PC keeps as text or as a page
   (`0x80010000`, `0x8001A000`, `0x0E001000`; the list is in the tool, with the
   reason for each). `loc_build.py` gets one new input for it (a disc object
   in place of a path; no change to what it builds). It runs the way the
   install's language layer was built (disc-only, or against the PC's files),
   into a scratch folder; every chunk that differs from the install's
   `loc\<tag>\` chunk goes into the layer, a kind-19 corrected copy with the
   kind-0 block it follows. The original's side is already in the cache, so
   this is one run of about 85 seconds.
5. Write the two layers (3a), list every chunk in the manifest as
   `mod:<id>@<version>:<build>` (mods.md 4's rows).
6. **The report.** Run the census's comparison (`disc_patch_census.py` as a
   module) and write `<home>\mods\<id>\report.toml`: edit runs carried, by
   kind; edit runs not carried, by class (relinked addresses: none needed;
   overlay data: needs the image layer; code: needs engine behaviours). The
   Mods tab shows the two totals for the selected mod. This is the round's
   honesty rule: the player sees "carries the enemy and text changes; 429 of
   the hack's changes need parts this release does not have", not a mod that
   looks whole.

### 3a. Two layers (the owner's call 4)

| Layer | Holds | Played over |
|---|---|---|
| `opt\mod-<id>\dat\` | step 3's base chunks: enemy tables with their name fields blank, base images | any text |
| `opt\mod-<id>-<tag>\dat\` | step 4's chunks (script and text blocks, the text pools, a language's pages, corrected copies) and, for every enemy table of the first layer, that language's names again | `<tag>` text alone: the engine refuses a layer whose name ends in another language's tag (`LayerLanguage`) |

The text layer is walked after the first, so its names land on the tables.
`<tag>` is the language of the disc the patch was made against. With the two
names an id is 13 characters at most for a tag of five (`en-US`), since a layer
name holds 23.

**Over another language** (not built in this round; built for `en-150` on
2026-11-13, section 11): the first layer alone
would blank that language's enemy names, so it needs a names part for that
language - the install's own name chunks for those areas, copied from
`loc\<other>\`. Until that exists the launcher offers the mod over its own
language only.

### 3b. The overlays' data (group E, as built: 5c)

The PC holds the overlays' tables in `.data`, at addresses of its own, and the
image builder (`tools/exe_tables.py`) fills them from the disc by address. A
hack moves bytes inside an overlay, so its sections cannot be handed over as
they are. Each changed overlay section is first put back at the original's
addresses (`unmoved_section`):

| What the two sections show | What is done |
|---|---|
| a run of the same length that differs | taken, where it is now |
| a word that differs only by a distance bytes moved (a pointer, a jump, the low half of an address) | left the original's: it is the patch tool's relinking, and the PC's pointers are its own |
| bytes put in and taken out so that the shift comes back to what it was, inside one table the PC holds at an address of its own, or with nothing in the section relinked by a distance inside it | a rewrite in place (a record with a new name and numbers, a list reshuffled): taken address for address |
| the same, with a pointer relinked by such a distance; or a shift that does not come back | bytes moved: the same-length edits follow them to the original's address; the bytes put in or taken out have no address there and are not placed |

Then `exe_tables.disc_image` builds the image from the original disc and from
that one, the pointer words are masked in both, and the bytes that differ are
the mod's:

- a byte in a table that is a file: a cell of `opt\mod-<id>\exe\tables.toml`,
  in a copy of the install's own table file (image-layer-round.md 3.2);
- any other byte: a raw range of `opt\mod-<id>\exe\place.toml`, where the
  install's image is of a class a layer may write. A PC-built image
  (DIV-0212) is the PC's own outside the table files, so there those bytes
  are not carried, and counted (owner call 6);
- a pointer the hack aims elsewhere, and a length change on bytes the image
  takes: not carried, counted, each length change with its file, section,
  address and lengths.

**The text builder sees the same world.** `loc_build.py` is given the hybrid
disc with these un-moved overlay sections in it as well as the patched text
sections, and reads the image with the mod's bytes laid over it
(`loc_build.image_overlay`). The tables it finds by Capcom's numbers are then
found by the hack's numbers on both sides, and a name the hack changed in an
overlay table is built into the text layer as that language's name chunk.
This is what answers group M's first refusal for good: nothing is waived.

The rule in the third row is a judgement, not a proof: it reads "nothing was
relinked by that distance" as "nothing moved". A hack that moves a table and
relinks nothing would be taken wrong. The self-test has both shapes.

A patched section that passes no transform (a kind-1 image that does not
decode, a text block `loc_build.py` refuses) stops the build with the file,
the section and the builder's sentence. No partial layer (rule 4).

## 4. The launcher

**As built (group C, 5d), where it differs from the proposal below:** the ini
line is `mods_off=<id>,<id>` - the mods to keep off - and a mod is **on when
it is added**. A `table-edit` mod was on when built before this round
(DIV-0213), and one rule for both kinds is the owner's call 3; with the list
of the ones that are off, an ini from before the box still plays every mod it
played. The report's sentences are in the log box, not in the row.

- **On and off.** A built `disc-patch` mod needs a switch. The reading-row
  mod has the *Row above the text* box; this kind has nothing, and neither has
  `table-edit` (the image-layer round: a table mod is on when it is built,
  `ConfigModLayers`). One answer for both kinds. Proposed: a
  check box column on the Mods list for kinds that are simply on or off,
  written as `mods=<id>,<id>` in `bof3x.ini`, and the launcher adds
  `mod-<id>` to `BOF3X_OPT` after the `opt=` layers when the mod is built,
  its disc's language is the one played, and the box is ticked. Off by
  default after an add. (Owner call 3.)
- **Greyed reasons**, as every option has them (the owner's rule of
  2026-10-10): `needs the US PlayStation disc: add it on Data, Sources`;
  `only with en-US text`; `not built`; `built: N changes carried, M not (see
  the status line)`.
- The author line and the kind are there already.
- All text in ASD-STE100.

## 5. Groups

| Group | What | Files | Done when |
|---|---|---|---|
| **M** | Section 1's five measurements, written into romhack-mods.md | scratch only | each has a number or a named refusal |
| **A** | `mods.py`: kind `disc-patch`, its keys and checks, `.xdelta` allowed for it, `author` required, the layer name `mod-<id>`; `build_layer` and the state words made general | `tools/mods.py`, `docs/mods.md` | `mods.py selftest` with a synthetic patch from `vcdiff.make_patch`: accepted, and each new refusal has its sentence |
| **B** | `tools/disc_patch_build.py`: steps 1 to 5 | new tool; `tools/make_release.py` learns it and `vcdiff.py` | self-test on synthetic EMIs for the differ-and-collect half; on the owner's machine the layer holds exactly group M's chunk list |
| **C** | The report (step 6) and the launcher (section 4) | the builder, `sources_dialog.cpp`, `config.cpp`, `dialog_test.py`, `config_tests.cpp` | `dialog_test.py` passes with a fake built `mod-` layer: ticked, unticked, greyed |
| **D** | `make_mod.py definitive` and the release | `tools/make_mod.py`, `release.yml`, `THIRD_PARTY.md` | after owner calls 1 and 2 |

| **E** | The image-layer round's group D: a changed dropped section's data runs placed through `exe_maps` onto table cells (`opt\mod-<id>\exe\tables.toml`) and raw ranges, the map translated where the hack moved bytes (romhack-mods.md 4 item 2); what does not place is refused by file, section, range and reason, and counted in the report | `tools/disc_patch_build.py`; `tools/exe_tables.py` read only, if it can be | the 240 data runs of the census each land in a cell, a raw range, or a named refusal; the mapped `.data` with the layer differs from the plain one in exactly those bytes |

M is done. A before B; C beside B; E after B; D last.

**Group E's first questions**, from group M: (1) the two landmarks that stopped
`loc_build.py` (the character records and the formation pairs) are data runs E
carries, so the same numbers are read by two builders - say which owns each;
(2) a name the hack changed inside a dropped section (a new ability's name) is
text, a language's, and a table cell cannot hold it (the image-layer round's
call 4): it needs the hybrid disc to take that section with the landmark
translated, not waived; (3) `base\exe` is in the table-file form now, so the
scratch caches of 2026-11-10 are not this round's - `D:\bof3x-runs\dp1111`
has fresh ones.

## 5a. Group A as run (2026-11-11)

`tools/mods.py` alone; no engine or launcher file.

- **The kind** `disc-patch`: `[disc-patch]` with `build`, `patch`,
  `patch_sha256`, `result_sha256`; the layer `mod-<id>`. `build` is one of a
  closed list in the tool, each with its language and its name on the Sources
  page: `psx-us` alone, the one disc the builder's parts have been run on.
- **Refused when the zip is added**, each with its sentence: no `author`; a
  disc not in the list; `requires` without the disc's language; a patch that is
  not a `.xdelta`; a patch that is not the file `patch_sha256` names; a hash
  that is not 64 hex digits; a file `vcdiff.py` cannot read (not VCDIFF,
  another secondary compressor, a damaged header); a patch that writes more
  than 800 MiB. `.xdelta` is no new exception in the member rules: a zip holds
  only the files `mod.toml` names, and only this kind's `patch` key takes one.
- **A new state, `needs-disc`**: the language is held and the source list
  (`<home>\sources.toml`) has no disc of `build`. `needs` is the disc's name
  and `problem` the sentence, so the launcher as it is today shows the
  sentence; group C gives it its own row text. The build step skips such a mod
  with a line, as it skips a mod whose language is not held.
- **The build step** calls `disc_patch_build.build(home, cache, layer, the
  mod's folder, its row, the manifest's source word, say)`, which returns the
  manifest rows and raises `disc_patch_build.Bad`. That tool is group B's. Until
  it exists a `disc-patch` mod's build stops with "this release does not have
  it", and `make_release.py` refuses to pack (an import it cannot place): no
  release is cut between A and B.
- **Checked:** `mods.py selftest`, 0 failures, with 12 new zips (one accepted,
  eleven refusals, the patch made by `vcdiff.make_patch` over bytes of its
  own) and the cycle: added with no en-US text (`needs`), with the text and no
  disc (`needs-disc`, the step's skip line), with the disc listed
  (`not-built`), the row in `mods.toml`, the build refused by name where the
  builder is not there, removed. The author's real patch in a zip with the two
  real hashes: `mods.py check` accepts it (the zip is 1,016,112 bytes, in the
  scratch root, never in the repository).
- **Not done:** DIV-0157's amendment waits for the first group that changes
  what a player gets (B with C). `docs/mods.md` has the kind's section.

## 5b. Group B as run (2026-11-11)

**What was built.**

- `tools/disc_patch_build.py` (new): steps 1 to 5 of section 3 and the two
  layers of 3a. `build(home, cache, the mod's folder, its row, the language
  tag, the manifest's source word, say)` returns each layer's manifest rows.
  Its parts: `changed_sections` (the two discs, EMI by EMI), `collect_base`
  (a changed section through the recipe row's own transform, both sides),
  `HybridDisc` and `hybrid_emi`, `run_loc` (the text builder in a child
  process, against a view of the cache's `base\` or a scratch copy of the PC
  game, as the install's own layer was built - the manifest says which),
  `diff_layer`, `write_layer`.
- `tools/loc_build.py`: one line of behaviour, `disc_opener`, the thing
  `open_disc` calls (it was `psx_disc.Disc`, and still is by default).
- `tools/mods.py`: `layers_of` (a `disc-patch` mod's two layers), the id
  bound by the longer one (13 characters for `en-US`), `built` when either
  layer is in the cache, both removed with the mod, `text_layer` in the JSON
  for the launcher.
- CI: `disc_patch_build.py selftest` in `checks.yml` and `release.yml`.

**Where the build differs from section 3 as staged.**

- **The enemy names come from the text builder's child process**, after its
  run, by `loc_build.convert_enemy_names` on the patched table and the patched
  disc's section, while the language's font tables are still set up. A name
  the hack changed is then the hack's. (On this hack all 216 come out as the
  install's own.)
- **The scratch folder is `<home>\mods\.build-<id>`**, removed when the build
  ends, also on a refusal. It holds the patched track (422 MiB for this
  disc), an unpacked `.zip` disc, and the text builder's output.
- **A patch that changes nothing the PC keeps** is refused, by count.
- **The report file (step 6) is group C's.** The build says what it does not
  carry in two lines; nothing writes `report.toml` yet.
- **The sound bank** is compared by its sections, not built: a changed
  section of a bank's header, samples or cues is counted and not carried (the
  owner's call 5).

**Checked.**

| Check | Result |
|---|---|
| `disc_patch_build.py selftest` (synthetic EMIs, recipe rows and containers; no game data) | 25 checks, 0 failures: the hybrid EMI and its two refusals, the changed-section walk, the collect step with its controls (another build, a transform that takes the change away, a transform that refuses, a step the release lacks), the layer diff with its three refusals, the containers read back, the install's source row and layer mode, a listed disc that is gone, no scratch folder left |
| `mods.py selftest` | 0 failures, with the id of 14 characters refused and the text layer alone counted as built |
| The real patch on a US disc-only install (`D:\bof3x-runs\dp1111\home`, `mods.py add` then `build`) | exit 0 in 74 s. `mod-definitive`: **52 chunks in 52 files, the 51 enemy tables and area 63's image - group M's list.** `mod-definitive-en-US`: 341 chunks in 165 files - 78 script and text blocks, 44 pools, 2 corrected copies, area 115's page (group M's 125) and 216 enemy names |
| Built a second time | both layers the same bytes (the sha256 over every file of each) |
| `mods.py remove` | both layers gone, the manifest the bytes it was before the mod, the scratch folder gone |
| The real patch on a PC-based install with the disc as a `.zip` (`home_pc`: the PC game folder and the owner's zipped US disc) | exit 0 in 34 s, the zip unpacked and removed. The first layer is the same bytes as on the disc-only install. The text layer: 342 chunks in 166 files (79 blocks, as M5) |
| The engine's walk, modelled (`tools/cache_walk.py` `State`: base, `loc\en-US`, then the layers), every container | 166 of 742 containers end differently with both layers; **0 bytes change outside the layers' own chunks**; all 51 enemy tables are the patched table with the install's names; with the first layer alone the 216 names are blank, which is why the two go together |
| The exe host's self-test on the disc-only cache, `BOF3X_LANG=en-US` (`run_st.sh`; the image-layer round's build, the same engine as `main`) | no layer, both layers, the first alone: exit 0, no Fatal, each layer taken as `the cache's opt layer`; the mapped `.data` hash the same in all three (the mod has no image part) |

**Not done.**

- **Acceptance's live half.** No route was run: the state hash with the mod
  installed and off, and a save loaded with it on and an enemy table and a
  text change read back from memory. Both need a hands-off machine and, for
  "on", the launcher handing the layers over (group C) or `BOF3X_OPT` by hand.
- **The control "the text layer under another language is refused"** was not
  run: the scratch install holds en-US alone, and the launcher stops a
  disc-only install before the engine is asked. The rule is the engine's own
  (`ReadOptLayers`, DIV-0086).
- **The census's 662 against the build.** The build's own lines say 125 text
  and page sections went through the text builder, 52 base chunks were taken,
  1 sound section and 169 other sections were not carried. That the 169 are
  exactly the census's dropped sections was not cross-checked row by row.
- The launcher does not know the kind's layers, DIV-0157 is not amended, and
  nobody has played it.

## 5c. Group E as run (2026-11-11): the image-layer round's group D

**What was built.**

- `tools/disc_patch_build.py`: `unmoved_section`, `UnmovedDisc`,
  `image_changes`, `write_image_part` (section 3b); `HybridDisc` takes the
  un-moved overlays; the text builder's child lays the mod's bytes over the
  image it reads, from the moment the disc is opened (a PC install's
  `BOF3.exe` is checked before that, as it is). `edits`, `moved_by` and
  `relocation` moved here from `disc_patch_census.py`, which imports them.
- `tools/loc_build.py`: `image_overlay` and `overlaid`, used by both image
  readers (`PcInstall.exe`, `DiscCache.exe`); empty outside this build.
- `tools/mods.py`: a layer with only raw ranges counts as built.
- No engine file: the loader of the image-layer round takes both forms as
  they are.

**Measured on the real patch first** (`e_measure.py`), then built:

| | |
|---|---|
| Image bytes that differ, pointer words masked | **2,472**: 2,408 in seven tables that are files, 64 in 38 runs outside them |
| The seven tables | `exp_table` 2,132 bytes in 618 records; `shop_records` 149 in 10; `abilities` 105 in 73; `weapons` 12 in 6; `armour` 5 in 4; `accessories` 4 in 3; `event_op_lengths` 1 |
| The 64 loose bytes | under 29 symbols: `Char_DefaultRecords` 10, `Ability_EffectIndex` 9, the rest 1 to 3 bytes each in the areas' and effects' own tables |
| Pointer words the hack aims elsewhere | 0, once a relinked word inside a longer run is told from an edit (198 bytes before that) |
| Length changes on bytes the image takes | 0, once a rewrite inside a fixed table is taken in place (13 before, all in tables: the shop records, an ability's record, the character records) |
| Names the hack changed in the overlay tables | 12: 1 consumable, 6 armour, 1 accessory, 4 abilities. Carried in the text layer as four kind-5 name chunks of `FIRST.DAT` |

**Checked.**

| Check | Result |
|---|---|
| `disc_patch_build.py selftest` | 39 checks, 0 failures: the six shapes of section 3b's table, the un-moved disc and the hybrid over it, cells cut at a record's end, raw ranges in order, a must-equal byte kept and counted, a table file that is not the install's refused |
| `mods.py`, `loc_build.py`, `vcdiff.py` self-tests; `importer.py check` | pass |
| The real patch, US disc-only install | exit 0 in about 90 s. `mod-definitive`: 52 chunks, 7 table files with 1,209 cells (2,408 bytes), 38 raw ranges (64 bytes). `mod-definitive-en-US`: 345 chunks (5b's 341 and the four name chunks). Nothing refused. Built three times: the same bytes |
| The real patch, PC-based install (zipped disc) | exit 0 in 50 s. The same 2,408 bytes of cells; **the 64 loose bytes not carried**, said in the build's line; 346 text chunks |
| The exe host's self-test, disc-only, both layers (`run_st.sh`) | exit 0; `7 tables, 1209 cells, 2408 bytes ... 2408 of them differ`; `38 ranges, 64 bytes ... 64 of them differ`; the mapped `.data` hash is another than with no layer. The same counts from Python over `read_image` |
| The exe host's self-test on a PC game folder with the PC-built image (`run_st_pc.sh`) | exit 0; `base/exe (pc-zh) is BOF3.exe's .data, byte for byte`, then `7 tables, 1209 cells, 2408 bytes ... 2408 of them differ` |

**Not carried, and said by the build:** the overlays' code (169 changed
sections in 121 files were read for their tables only), one sound section,
the boot program (5 places: its file table follows the disc's layout, its
other edits are not read), and on a PC-built image the 64 loose bytes.

**Not done.**

- **What each number is.** The cells are bytes that differ, placed by
  address. No table was read back by field against the hack's readme (the
  readme does not give numbers), and no value was looked at in the game.
- **The live half**, as in 5b: no route, no save loaded, nobody has played it.
- **The census against the build**, row by row: the census counts 240 data
  runs by its own alignment; the build places bytes. The two were not
  reconciled run by run.
- The other install kinds (a European or Japanese base with the US disc for
  text) were not built.

## 5d. Group C as run (2026-11-11)

**What was built.**

- **The hand-over** (`src/launcher/config.cpp` `ConfigModLayers`): after the
  ini's layers and the row above the text, in the Mods tab's order, every
  `table-edit` mod's `mod-<id>` and every `disc-patch` mod's `mod-<id>` then
  `mod-<id>-<tag>`. A disc-patch mod goes over whole or not at all: left off
  with a line on stderr when the language played is not its text's (3a: the
  first layer alone would blank the enemy names), when it is not built, or
  when its layers would pass the game's 16. `opt=none` is still no layer at
  all. For the hosted build, which cannot take a layer with an exe part, the
  text layer is dropped with the first (`ConfigModHosted`).
- **`mods_off=`** in `bof3x.ini`: the ids of the mods to keep off, kept as
  written. Empty by default.
- **The check box** (`sources_dialog.cpp`): a column at the left of the Mods
  list; a box on each `table-edit` and `disc-patch` row, none on a
  reading-row mod (that one is chosen in Settings). A click on the box or
  Space on the row changes it; the row says `built: on` or `built: off`. The
  window keeps the new `mods_off=` and saves it on any way out, as it does
  for the *Row above the text* toggle. A greyed row keeps its box and a click
  does not change it. An add turns the mod on (its id leaves `mods_off=`).
- **The rows' words:** `needs the disc PlayStation, USA: add it on Data,
  Sources`; `built; only with en-US text`; `built: on`; `built: off`. After a
  build of an on/off mod the status line is `The mod is ready. It is on.`
- **The report** (section 3 step 6): the build writes
  `<home>\mods\<id>\report.toml`, counts only - `[carried]` (base chunks,
  enemy tables, text chunks and sections, table bytes) and `[not_carried]`
  (overlay sections read for their tables and not for their program, sound
  sections, places in the boot program, table bytes the install's image
  keeps, pointer bytes, length changes, other sections). `mods.py list
  --json` gives two sentences from it (`carries`, `lacks`) and the text's
  language (`language`); the Mods tab writes the two sentences to its log
  when the mod is selected. The census is not run again for it: the counts
  are the build's own.

**Checked.**

| Check | Result |
|---|---|
| `disc_patch_build.py selftest` | 43 checks, 0 failures (the report: none before a build, the two sentences, nothing left out, a file the tool did not write) |
| `mods.py selftest` | 0 failures (`language`, `carries` and `lacks` for a built disc-patch mod) |
| `config_tests.exe` | 3,654 checks; the 12 new ones pass (a mod `mods_off=` names, both layers in order, another language, two layers past 16, the hosted pair, `mods_off=` read and written); the same 2 failures as `main` (the presets' count) |
| `dialog_test.py`, with a made-up built disc-patch mod (no patch read, nothing built) | 89 checks, 0 failures: the box ticked and the row `built: on`; the log's two sentences; a click unticks it and `mods_off=hack` is written; read back unticked, Space ticks it, `mods_off=` written empty; under ja-JP the row greyed with `only with en-US text` and a click changes nothing; with no disc in the source list the row names the disc. Captured: `D:\bof3x-runs\dp1111\shots_c\` |
| The real mod rebuilt on the US disc-only install | exit 0 in 86 s, the layers as 5c; `report.toml`: 51 enemy tables, 1 picture, 125 text sections, 2,472 bytes of table numbers; not carried: the program changes in 169 sections, the boot program, 1 sound section |
| The exe host's self-test started by the new launcher, **no `BOF3X_OPT` in the environment** (`run_c.sh`; `language=en-US`) | exit 0, no Fatal. Box ticked: both layers taken (`optional layer 2, DAT\mod-definitive.*`, `layer 3, DAT\mod-definitive-en-US.*`), `7 tables, 1209 cells, 2408 bytes`, `38 ranges, 64 bytes`, the mapped `.data` hash the one of 5c's run with the layers named by hand. `mods_off=definitive`, and `opt=none`: no mod layer, the mapped `.data` hash the one with no layer |

**Not done.**

- **Nobody has played it**, and no route was run: the launcher now hands the
  layers over, so the live half of section 6 (the state hash with the mod
  off, a save loaded with it on and a table and a text change read back) can
  be run on a hands-off machine.
- The launcher was not started on the PC-based scratch install
  (`home_pc`), and no install with a second language was built, so "left off
  under another language" is checked by `config_tests` and the dialog test,
  not by a start.
- The row's box is drawn by the list (one owner-drawn row); a screen reader
  reads the row's words `built: on` and `built: off`, not a check box.

## 5e. Call 6 as run (2026-11-11): what the 64 loose bytes are

Each of the 38 ranges was read against the install's image map
(`base\exe\data.toml`) and the bytes on both sides (in memory; none here).

| What | Bytes | Evidence | Now |
|---|---|---|---|
| **Padding** after a table of an odd length, or before one at an odd address | 43 in 28 ranges | each run is the last one to three bytes of a mapped run that ends on a 4-byte boundary, or the first of one that starts off it; the original has zeros there (once, two bytes of its own leftovers) and the patched disc has other leftovers | not the hack's numbers. Still laid as raw ranges on a disc-built image, where no reader reads them; not carried on a PC-built one |
| `Ability_EffectIndex`: the effect handler of an ability | 9 in 2 ranges | `symbols.toml`: one byte an ability id, read by `Effect_ApplyResult` | **catalogued** as `ability_effect_index` (228 by 1; the count is the abilities table's, a hypothesis) |
| The masters' ability grants | 2 in 2 ranges: two abilities change places in one master's list | `MasterGrant_Step1Member` 0x5873C0 reads six (levels, ability) pairs at `0x6642A4 + 12 * master`; the data had no name | **named** `Master_AbilityGrants` and **catalogued** as `master_abilities` (17 by 12; 17 by the extent, a hypothesis) |
| `Char_DefaultRecords`: the records a new game starts each character with | 10 in 7 ranges | `NewGame_InitCharacters` 0x437820 | **catalogued** as `char_defaults` (8 by 164), **a table file with holes** (below) |

**The starting records: a table file with holes.** A table file was one run
of `count * stride` bytes with no other owner inside it. The first seven bytes
of the first record are the hero's default name, which the language layer
owns (`recipes/exe-gaps.tsv`: a `gap`, answered `layer`, on every build), and
on the European PSP disc three more records have name bytes no rule places. A
plain file over them is refused by the engine at start (`the accepted row
"layer" 0x64B390..0x64B397 is on no gap range of the image`) - tried first.
So, at the owner's word, a table may say `holes` in `tables.toml`
(DIV-0212 as amended):

- `tools/exe_tables.py` `carve_tables` cuts out only the table's runs of a
  disc's or the exe's bytes, one `file` range of `data.toml` each; a range of
  another class inside the table stays as it is, and the file holds zero
  there. The file is still the whole table.
- The engine (`src/hook/exe_image.cpp` `LayBaseTable`) lays each `file`
  range's own part of the file; a range must lie inside its table's row.
- No disc holds this table whole, so it has no `[[table.psx]]` row: its bytes
  reach the image through the map, as before, and are then cut into the file.
- On a PC-built image the table is one range with no hole. On the US disc it
  is one range from the eighth byte; on the European PSP disc six.

**The other two tables are found on all seven discs** (`tables.py locate`,
the rows in `tables.toml`), so every install kind gets them as files.

**Checked.**

| Check | Result |
|---|---|
| `tables.py check` | 34 tables, 125 fields, 0 errors |
| The image, built again from each of the seven discs and from `BOF3.exe` (`exe_tables.py build`, then `verify`) | 30 table files each (27 before); **every image as mapped is the same bytes as before** (the hash data.toml and the manifest record does not change); `verify`: 0 problems on each |
| The engine's table-files self-test | a table with a hole laid in two ranges, the hole left as the image has it; a range that starts before its table refused |
| `data_diff.py run` on the seven discs, then `check` | `recipes/data-diff.tsv` written again: both new tables compared on every build, 0 holes, 0 differences; 618 rows as before |
| `importer.py check`, `exe_own.py check`, `exe_scan.py --accepted`, `data_census.py`, `reloc_census.py`, `gen_symbols.py`, the ledger checks | pass |
| The mod rebuilt on the US disc-only install and on the PC-based one | **2,429 bytes of 10 tables as cells on both** (2,408 of 7 before): every table number the hack changes. The other 43 bytes, the padding, are raw ranges on the disc-only install and not carried on the PC-based one |
| The exe host's self-test, disc-only (started by the launcher, no `BOF3X_OPT`) and on the PC game folder | exit 0, no Fatal; `10 tables, 1227 cells, 2429 bytes ... 2429 of them differ` on both; the disc-only install's mapped `.data` hash with the mod is the one of 5c and 5d (the same bytes, more of them from table files) |

An install built before these commits has 27 table files and its mod layer
the 7-table form: both still load (nothing reads a table the cache does not
have); the three new tables come with the next build of the install. An
install built after them needs this engine: an older `bof3x.exe` refuses a
disc-built image whose `char_defaults` range is not its whole row.

**Seen in play (the owner, 2026-11-11, the disc-only play copy):** the hack's
text is there, and a save made with the original's numbers showed a character
whose EXP was past the mod's next two levels (the EXP bar drawn about three
times its width); the next battle gave the levels and the bar was right
again. That is the mod's `exp_table` cells read by the game. A save from
before a mod that changes the EXP table can show this once.

## 6a. The behaviours round's foundation, as run (2026-11-12)

On `romhack/behaviours` from `main` `c14b805c` (worktree
`D:\bof3x-runs\de1112\wt_f`, scratch `D:\bof3x-runs\de1112\f`). The
mechanism by which a mod turns on engine behaviours, and two fixes to the
builder. [`mods.md`](mods.md) 11 is the contract. **No game was started**: a
state-hash proof chain was running on the machine.

**What was built.**

- **The engine** (`src/hook/behaviour.h`, `behaviour.cpp`): `bof3::BehaviourOn(
  bof3::behaviours::Id::<Name>)`, `BOF3X_ON` read first in `InjectAll`, a
  `Fatal` on a name that is no behaviour and on an ask before the read, a
  log line a behaviour on, `BOF3X_OFF` winning; the parser's self-test on
  names of its own. `detour.cpp`: `BOF3X_OFF` takes a behaviour name.
- **The generated names**: `tools/ledger_switches.py` class `behaviour`, the
  `bof3::behaviours` block of `src/hook/code_names.h` (empty: no behaviour is
  built yet), a check that `BOF3X_ON` and `on=` are read; `tools/ledger_check.py`:
  every behaviour the `Switch:` of exactly one `Default: off` entry, `ini:on=`
  and `env:BOF3X_ON=` refused as `Switch:` names, and a self-test with a
  behaviour of its own in a copy of the inventory.
- **Mods** (`tools/mods.py`): `needs` in `[mod]` for `disc-patch` and
  `table-edit`, `skip` in `[disc-patch]`, both checked and kept in
  `mods.toml`; `behaviours` and `missing` in the JSON, the release's list
  read from the shipped `src/hook/code_names.h` (`build_reuse.SHIPPED_DATA`).
- **The launcher** (`config.cpp`, `sources_dialog.cpp`): `on=`; a mod that
  misses a behaviour left off and greyed with the names; `BOF3X_ON` from
  `on=` and the needs of the mods whose layers are handed over; `off=` wins,
  said on stderr; the Mods status line names the behaviours a mod turns on.
- **The zero-record rule** (`disc_patch_build.write_image_part`,
  `tables.py out_of_bounds`, `tables.toml` `range`): D415. The first bounds are
  `shop_records`' `level` 0..11 and `category` 0..4, cited to
  `shop_mode.cpp:112`, `shop_trade.cpp:127-129` and `:296-309`. `skip`:
  `parse_skip`.
- **Files outside the directory** (`disc_patch_build.owned_sectors`,
  `outside_files`, `outside_sections`; the census's `where = outside` rows; the
  report's `outside_files`, `outside_bytes`, `outside_sectors`). Not carried.
  The reading said the original holds zeros at those LBAs; measured, 3 of the
  67 sectors hold the original's bytes of another file there (the patched disc
  was rebuilt), so the test is "not the original's sector at that LBA", not
  "zero on the original".
- **Two defects of `main` found on the way and fixed:** `disc_patch_census.py`
  stopped with a `NameError` at its first changed EMI (85f9bda4 moved
  `emi_sections` to the builder and left no import); `tools/launcher_host`
  did not build since the OS seam (C++17, and no `bof3x_os` library).

**Checked.**

| What | Result |
|---|---|
| `disc_patch_build.py selftest` | 61 checks, 0 failures (43 before): carried, refused and skipped zero records, a stocked record carried whatever its value, a later copy of a repeated field, `skip`'s refusals, the report's new sentence, an outside EMI over other bytes of the original, a non-EMI sector, one past the original's end, a sector the original has the same not counted, one file's sections read back |
| `mods.py selftest` | 0 failures: 11 new zips (`needs` and `skip` accepted, and their refusals; `needs` on a table-edit mod accepted, on a reading-row mod refused), the header's behaviours block read, `missing` in order, `needs` and `skip` kept in `mods.toml` |
| `config_tests` (`tools/launcher_host`, clang++ 22) | 3,692 checks, 14 failures, all of `main`: the presets' reference rows lack DIV-0214 and DIV-0215 (`presets_*.tsv`). The new ones pass: needs read; a missing behaviour leaves the mod off; `BOF3X_ON` holds two mods' needs in order, once each; `on=` first; a mod off, under another language, or with a layer cut gives none; `off=` against a need, `*`, `-name`; `on=` read, written, sent to both hosts; an environment's `BOF3X_ON` wins |
| `ledger_check.py` (215 entries, 0 errors; the behaviours self-test's 5 cases), `ledger_switches.py --check`, `ledger_registry.py --check`, `tables.py check` (125 fields), `gen_symbols.py`, the self-tests of `type1.py`, `vcdiff.py`, `table_edit_build.py`, `loc_build.py`, `make_mod.py`; `importer.py check`, `exe_own.py check`, `exe_scan.py --accepted`, `data_diff.py check`, `data_census.py --check` and `--strict`, `reloc_census.py`, `reloc_bare.py`, `width_census.py`, `compile_shaders.py`, `gen_resample.py`, `tu_renames.py`, `tu_census.py --strict`, `retire_shells.py --strict`, `os_census.py --check` (after `analysis/os_census.tsv` was regenerated for the launcher's new sites) and `--boundary` | each exit 0 |
| The engine's parser self-test | **built, not run**: it needs a game start (`BOF3X_SELFTEST_ONLY`) |
| `cmake --build` for `i686` and `x86_64` | both build |
| The real patch, offline, on a copy of the US disc-only scratch install (`de1112\f\home`, 7 table files) | before: `shop_records` 33 cells, 149 bytes; after: 0, and the layer has no `shop_records.bin`. Every other table's cells and the `dat\` chunks the same files; `report.toml` `zero_record_bytes = 149`, `zero_records = 10`, `outside_files = 15`, `outside_bytes = 137216` (67 sectors), `outside_sectors = 0` |
| `disc_patch_census.py` on the real track | 15 outside EMIs, 67 sectors, LBAs `0x2DEE3`..`0x2DF25`: 14 at `0x80010000`, one at `0x80016000` |

**Not run with the game (owed when the machine is free):** the exe host's
self-test with `BOF3X_SELFTEST_ONLY=1` (the parser's cases run; `behaviours:
0 of 0 on`); a start with `BOF3X_ON=NoSuchName` (the `Fatal` sentence); a start
with `BOF3X_OFF` naming a behaviour (none exists yet, so this waits for the
first one); `dialog_test.py` with a mod that has `needs` (the greyed row and
the status line); the state-hash routes with the rebuilt mod layer off and on
(the layer lost only the `shop_records` cells, which no shop of the original
reads).

- Self-tests hold no game data: `vcdiff.py` makes the patch, the EMIs are
  synthetic.
- On the owner's machine, with the real patch: the build takes under five
  minutes; the layer's chunk list equals group M's; building twice gives the
  same bytes; removing the mod takes the layer and its rows out.
- With the mod installed and **off**: a recorded route's state hash is equal
  to the same route without the mod installed (`tools/statehash.py`).
- With it **on**: the game starts and loads a save on the US-built install;
  one enemy table and one text change the census names are read back from
  memory at their addresses (the readme does not say which enemy changed, so
  the census row is the reference, not model memory).
- The owner plays it. Which changes to look for is the owner's to say from
  the hack's readme.

## 6b. The behaviours, as built

**DoubleHitSwords (DIV-0216)**, on `romhack/b1-swords` (worktree
`D:\bof3x-runs\de1112\wt_b1`). The two hooks of BATTLE section 3 were read
from the patched listing itself, not only from the reading, and agree with
it: in `BattleAction_EnterKind` a member's kind-1 command with weapon 6, 9 or
0x18 becomes kind 4 with action id 0x77; in `BattleAction_AbilityCheck` the
cost of ability 0x77 for such a member is 0, stored where both cost paths
meet. The weapon byte the hack reads is the one Capcom's own battle code
reads (`PartyMember::weapon`). Ours: one test (`DoubleHitSword`) and two
guarded sites in `src/game/battle/battle_action.cpp`; off, both functions
are unchanged. The hack has no dragon-form or status test, so automatic,
confused, auto-battle and counter attacks by a member with one of the swords
convert too; mirrored, and written in the entry. `tools/ledger_check.py`'s
behaviours self-test now leaves the build's own behaviours out of its
inventory (with the first real one in, every fixture case read it as "no
ledger entry"). No game was started. Owed: the hosted `battle_actions`
shadow with the behaviour off (it must still pass); a fight under
`BOF3X_ON=DoubleHitSwords` with the mod's data and one of the three swords
(the attack runs as ability 0x77, costs no AP, and - unverified, the data's
or the animation's - hits twice); the same fight off, as before.
**`AllyAnywhere` (DIV-0217, branch `romhack/b2-field`).** Four sites, each
behind the behaviour, each the original's path when it is off:
`Tactics_Top` (`field_ability_2.cpp`, the refused member change sets two
flags, plays `0x104` and closes Tactics by the cancel's stores, now one
helper `TacticsClose`), `FieldMenu_TopBarInput` (`field_menu.cpp`, the
cancel test passes once on the first flag), `Menu_DrawButtonRow`
(`menu.cpp`, verb `0x12` not greyed while `Game_Mode` is 3, the field
menu's mode - the hack changed only START / STATUS's copy, and set 7 is the
only one of the nine sets with verb `0x12`, read from `Menu_ButtonSets`),
and the field's idle frame: `FieldIdle_Tick` (`field_7.cpp`, declared in
`field_idle.h`), which `Field_ModeTailRun` calls when no tail is armed - the
hook point of the hack's slot-0 chain, documented case by case in the hack's
order so that `CampMasters` and `TownWarp` add their cases there. The Ally
case raises `Field_Request` 6, the value our `Party_Join` raises for a full
party (the PSX request byte takes the same 6 from both). Verified against the
patched listings: the readings agree with each other and with the disc on
every point; the one thing they left open (the PC's request number) is 6 on
both. The flags are statics of ours: not saved, cleared in `GameMode_Start`,
in the quicksave as participant `BEHAVIOURS` (version 1), outside the state
hash. Found on the way: `ledger_check.py`'s behaviours self-test failed as
soon as one real behaviour existed (its inventory kept the release's
behaviours beside the test's); it now holds the test's alone.

**`SmokeSkill` (DIV-0218, branch `romhack/b2-field`).** Two sites behind
the behaviour: `FieldAbility_NoEffect` (`field_ability.cpp`, handler 7,
ability `0x50`'s alone: the counter to 128, answer 1) and the head of
`Field_EncounterDue` (`field_4.cpp`: counter not 0 - lower it, step count 0,
`0x10C` at 0, answer 0). Verified against the patched listings: the
readings agree, and the disc settles the details - the counter counts
calls, the call that takes it to 0 is still "no encounter", and the
original's bit-5 zone-counter clear is skipped while it runs. The binary has
two calls of the function (`0x52DD97` in `Field_LeaderWalk`, the world map,
whose yes is the "(!)" marker; `0x52E8E7` in `Field_LeaderStepLands`),
both once a step. So the hack's code holds the world map's "(!)" off too:
the readme's "(!)" exception has no code behind it, unless it means a fight
a script starts, which never asks the function - the owner's to settle in
play. The counter joins the `BEHAVIOURS` record (version 2), is cleared in
`GameMode_Start`, and is outside the state hash. Off, Smoke from the menu
still answers 4: `0x107`, no AP taken.

Each behaviour is a guarded change of ours, off by default (`mods.md` 11.6),
with its own ledger entry and commit. Each was read again from the patched
and the original listings before it was coded; where this differs from the
reading (`D:\bof3x-runs\de1112\reading`), it says so.

**`EasierMasters` (DIV-0219; branch `romhack/b3-small`).** Two sites:
`Area68_ChoiceAskCount` (`src/game/area/area_68.cpp`), the weapons count's
threshold 15 -> 10 (AREA068 `0x801F38E8`, the compare's immediate; the
count is a byte, `Inventory_CountUsed` returns `unsigned char`, as the
PSX's `andi 0xff`); and `Area91_State0CheckItem57`
(`src/game/area/area_91.cpp`), the item `0x57` count skipped and the "held"
path taken when the party list's first byte is 6 or 3 (AREA091
`0x801F2DFC`). The reading's "always passes" holds, and why was measured: the
call that replaces the count is US `0x8015C088`, `ScriptFlags_Set40`, which
returns a non-zero pointer in `v0` (`v0 = 1` is set in the call's delay slot
and overwritten), so the branch is always taken; the path's own call then
runs it again, two ORs of the same bits. The other first bytes' path is
unchanged on the disc and in ours. The masters' names are the readme's;
which area is whose is the reader's inference (DIV-0219, unconfirmed).

**`VillageCountPlural` (DIV-0220).** `ListHeading`
(`src/game/core/title.cpp`), the one heading both lists draw: under a
written group 14 the slot is 1 (the plural) for every count. The reading
holds: in COMMU05 section 7 both lists lost their count-of-one test, and
the one word each passes equals that list's original plural (strings
compared, not printed: `D:\bof3x-runs\de1112\b3\cmpstr.py`); the singulars
are gone from the section. The PC already draws one Chinese glyph whatever
the count, so the change is only visible under a Western layer, which
writes the five words (an `en-US` start logs `5 of 5 village words`). No
data change would do it instead: the mod's layer is built from the hybrid
disc, whose COMMU05 is the original's.

**`ShortSkillLockout` (DIV-0221).** `CountDown`, which `Game_ClockTick`
(`src/game/core/transition.cpp`) calls for both countdowns: the frames
byte's reload 0x1D -> 3 (GAME section 0, `0x80198DD4` and `0x80198E90`, one
in each countdown's inlined copy), so a countdown second is 4 frames, not
30. The reading holds. The counters are `ModeFlow_CountdownA` and
`Rest3c_Byte660`, set to 5 hours by `Celerity_End` and
`Effect_DoubleDamage` and read by `Ability_CanUse` for abilities `0x3E` and
`0x15`: the name fits and is kept. Not the readme's faster faerie village:
`src/game/community/` times the village by `Game_BattleCount` and names
neither countdown. `Game_ClockTick`'s `// original` marker, lost in the
source-layout move (6cddd782 deleted it with the shell it was left in), is
back above the function.

**`DemoSkipButtons` (DIV-0222).** `Title_StateDemo`
(`src/game/core/title.cpp`): the mask `0x800` becomes `0x8F0`, Start or any
face button (GAME section 1, `0x801D0F54`, `0x9FF` -> `0x8F0`). The US
release's `0x9FF` adds Select and the four shoulder buttons; the PC tests
Start alone. `Input_Pressed` carries the PlayStation's bits on the PC, and
these are buttons rather than Config lines, so the mask does not go through
`Sigma` (the Start test does not either).

**Owed with the game** (none was started: a proof chain was running): a
start with `BOF3X_ON=EasierMasters,VillageCountPlural,ShortSkillLockout,DemoSkipButtons`
(four `behaviour ON` lines, `behaviours: 4 of 4 on`); the fuzz rows of the
five functions' groups (`area_w1f_fuzz.cpp`, `area_w2c_fuzz.cpp`,
`rest_4e_fuzz.cpp`, `mode_flow_fuzz.cpp`, `title_states.cpp`) with the four
off (0 mismatches expected) and on (mismatches in
the guarded functions only); the state-hash routes off (equal to the
baseline); and in play, each on: area 68's choice with 10 to 14 weapons held,
area 91's state 0 without the tiara, a village list at a count of one under
`en-US`, a lockout of ability `0x15` or `0x3E` ending in about 40 minutes of
play clock, and the demo ended by a face button.

**`CampMasters` (DIV-0223; branch `romhack/b4-masters`).** The design and
its measurements are [`camp-masters.md`](camp-masters.md). The reading holds
on every point it makes, re-read from the patched listings (SHOP
`0x801E2394`, GAME `0x801AE340`, `0x801AE39C`, `0x801AE984`): the list's
confirm stores the entry + 1 and takes the cancel path; the idle hook arms
tail 4 with the entry and lets the chain go on; states 1 and 3 save and land,
then put back, the `0x80010000` block and the standing descriptor's `+0x34`.
Measured beyond it: the 14 hidden files' text sections equal the home areas'
blocks for all 17 entries, and their tables are **whole** copies of the home
tables entry for entry (not trimmed); master id = list entry, which our own
home-area triggers confirm (they arm tail 4 with the same numbers). The PC's
swap is the text block alone - the kind-0 chunk of tag 0 of the home area's
DAT through `LoadDatFile`'s precedence (language, optional layers, the
reading row's side chunk; `DatLoad_TextBlock*`, `dat_load.cpp`), the
covered bytes saved and put back - because every area's handlers are in the
image: `CommitChoice` and DIV-0140's `InButtonArea` read the home area while
its text is in place. The five handlers each master's messages raise touch
only the message word, the talk's bytes and global state (zenny, inventory,
story bytes): 14 masters work as they are; masters 3, 5 and 9 have a leave
pose that writes `Sprite_Objects[byte 0x90384B]`, a script variable that
names the master's sprite only in its own area - skipped during a camp talk
(the hack, which leaves SISYOU alone, writes another object there). Sites:
`MasterList_Choose` (`master_list.cpp`), `Field_ModeTailRun` (the kind read
once, the original's single jump), `FieldIdle_Tick`, `FieldTail_LoadBank`
states 1 and 3 and the swaps (`field_7.cpp`, `field_idle.h`),
`MasterScreen_State6Leave` (`master_quit.cpp`), `CommitChoice`
(`msg_box.cpp`), `InButtonArea` (`text_draw.cpp`). The statics and the saved
bytes join `BEHAVIOURS` (version 3), are cleared in `GameMode_Start`, and a
record taken in a camp talk is refused with the behaviour off. **Owed with
the game:** the fuzz rows of `field_e2_fuzz.cpp` (`FieldTail_LoadBank`),
`field_modes_fuzz.cpp` (`Field_ModeTailRun`), `rest_2c_fuzz.cpp`
(`MasterList_Choose`), `rest_2d_fuzz.cpp` (`MasterScreen_State6Leave`),
`item_use_fuzz.cpp` (the two commits) off (0 mismatches) and on (the
confirm of `MasterList_Choose` alone); the state-hash routes off; in play
under `BOF3X_ON=CampMasters` on an `en-US` install with a save that has met
several masters: each of a plain master (0, home area 3), area 37's (11..14),
master 3, 5 or 9 (the leave pose) and master 10 or 16 (an item taken) talked
to from the list in another area - the home's lines, the choices answered,
the skills or the apprentice changed, the field back with the standing
area's own dialogue and choices (talk to an NPC after); a furigana layer on
(the standing area's row back after); a quick-save and quick-load inside a
talk; and the same list off (the detail page, as before).

**`LevelSkillCatchUp` (DIV-0224; branch `romhack/b5-catchup`).** One site:
`FieldAbility_TopMenu` (`src/game/field/field_ability_2.cpp`), after the
cursor and before the confirm test, Select (`Input_Pressed` `0x100`) files
the level rows' skills (helpers `CatchUpLevelSkills`, `CatchUpSkill`) and
plays `0x10C` if any was filed, else `0x104`. Re-read from the patched
listings (START 8 `0x801D7314`, its jump at `0x801D7444`; the code at
`0x801E33E8`, `0x801E342C`, `0x801E34E4`), the reading holds on the button,
the records 0..6, the rows 0..level - 1, the two row bytes, the type-3 skip,
the duplicate test, the first free slot and the two sounds, and on the menu
going on to its confirm test in the same frame. One correction: the hack's
record base is 4 bytes past `CharacterRecords`, so its "+6" level and
"+0x5C" lists are the PC's `level` (`+0xA`) and lists (`+0x60`); measured
against the US `AbilityList_ForType` (boot EXE, the type byte read at
`0x80166BF0`), which uses the same base, type byte and lists - so ours calls
the PC's `AbilityList_ForType` for the list. Not in the reading: row 0, which
`Char_LevelUp` never applies, is walked too. Nothing is drawn by the
behaviour. **Owed with the game:** `rest_2e_fuzz.cpp`'s `FieldAbility_TopMenu`
row off (0 mismatches); the state-hash routes off; in play under
`BOF3X_ON=LevelSkillCatchUp` with the mod's data and a save past Garr's
Giant Growth level or Ryu's level 12 (Smoke): Select on the abilities top
(right Shift, or the pad's Back) plays `0x10C` once and the skill is in the
character's list after, a second press plays `0x104`; a full list left as
it was; the same press off does nothing.

**`TownWarp` (DIV-0225; branch `romhack/b6-warp`).** Not in the readme. The
design and its measurements are [`town-warp.md`](town-warp.md). The reading
holds, re-read from the patched listings (START `0x801E7D20` and its table
slot 0, GAME `0x8019C244..0x8019C334`, `0x801B57F8`, `0x801BB81C`, the
hidden file at `0x80016000` whole), with one correction: the message
pointers are `0x801490AC`/`B0` and the message word `0x801490A8`. Its open
items settled: the two bytes stored after the warp are the ones the
release's world-map walk stores on a town cell (`0x80143F1E` =
`ModeFlow_AreaTransition` 0, `0x80143F1D` = `Area_EnterTransition` `0xC`),
the scratchpad byte is `Area_LinkAt`'s (`SharedScratch.b_01`), and ability
`0x6F` is taught by one level step of the mod's carried `exp_table`. Sites:
`FieldAbility_Use` (`field_ability.cpp`, ability `0x6F` in handler 0's
place), `FieldIdle_Tick` (`field_7.cpp`: the forgetting after CampMasters,
the recording and the menu after AllyAnywhere), `CommitChoice`
(`msg_box.cpp`, the menu's answer), `TakeChunk` kind 21 (`dat_load.cpp`),
`LoadDatFile`'s `FIRST.DAT` tail (`dragon_cmd.cpp`). The visited word rides
in the save at `+0x10AC` (`TownWarp_Visited`; the save editor lists it, a
card conversion keeps it). The text and table come from the player's build
(kind 21 of `FIRST.DAT`, [`mods.md`](mods.md) 11.7); with the behaviour on
and either missing the game stops at the title. The menu's statics join
`BEHAVIOURS` (version 4). The real patch was read offline by the builder's
reader (11 towns; [`town-warp.md`](town-warp.md) 2). **Owed with the game:**
the exe host's self-test with `BOF3X_ON=TownWarp` and no mod (the `Fatal` at
`FIRST.DAT` naming tag 0) and with the rebuilt mod (`DIV-0225 TownWarp: the
mod's table and text taken, 11 towns`); `BOF3X_ON='*'` runs without the mod
now stop there too, so the proof's fuzz-on run takes `-TownWarp` or the
mod's layers; the fuzz rows of `rest_2d_fuzz.cpp` (`FieldAbility_Use`),
`field_modes_fuzz.cpp` (`Field_ModeTailRun`), `item_use_fuzz.cpp` (the two
commits) off (0 mismatches) and on with the mod's layers (`FieldAbility_Use`
alone, at ability `0x6F`); the state-hash routes off; in play under the mod
on an `en-US` install with a save past the level step that teaches `0x6F`:
the ability refused off the world map (the "not here" answer, no AP taken);
used on the world map, the menu after closing the field menu; the list
showing only towns entered since (a save made before the behaviour lists
none until a town is entered), "more" with five or more, "cancel" giving the
field back; a town chosen arriving at its entrance facing as the hack's
table says, the music and the arrival as a walk in; a story point where the
party set reaches 7 forgetting the list once; a quick-save and quick-load
with the menu up; the same save with the behaviour off (no menu; the
ability "not here").

## 6c. The behaviours' proof with the game, as run (2026-11-12)

At `romhack/behaviours` `63e9277a`, on a hands-off machine: one game at a
time, no build or other heavy job beside a run. Scratch root
`D:\bof3x-runs\de1112\proof` (scripts `build.sh`, `prep.sh`, `st.sh`,
`fuzz_on.sh`, `chain.sh`, `mod.sh`, `live.sh`, the last four run in that
order by `all.sh`; copies of `il1112`'s and `dp1111\run_c.sh`'s method).
Both widths were built before the first run; the baseline is `main`
`c14b805c`'s build at `D:\bof3x-runs\il1112\wt\build` (rebuilt: no work to
do). Ini-less launcher copies `Lmain`, `Lnew`, `Lnew64`; a PC game folder of
our own (`g`; `DAT`, `BGM`, `SND` junctioned, read only); the branch's
`exe_tables.py` writes the same `base\exe` as `main`'s (`caches\pc_new`
against `pc_main`: only the date line differs). 01:50 to 03:53.

| Check | Result | Output |
|---|---|---|
| 1. The exe host's self-test, behaviours off | exit 0 at both widths, no `Fatal`, no `MISMATCHES` above 0. 10,376 log lines against `main`'s 10,373: the three more are `behaviours: 0 of 8 on`, `behaviours self-test: 21 checks passed` and the `BEHAVIOURS` quicksave participant (every other line the same, numbers folded) | `st\exe32_main.log`, `st\exe32_new.log`, `st\exe64_new.log` |
| 1. The hosted shadow suite, `BOF3X_SHADOW='*'`, 32-bit in the folder's `BOF3.exe` | exit 0 in 927 s; **916 `MISMATCHES` lines, none above 0**. The reference is `STATUS.md`'s 916 (the Linux round at `main`'s tip); `main`'s suite was not run again | `st\hosted_new.log` |
| 2. `BOF3X_ON=NoSuchName` | exit 3, the `Fatal` naming `"NoSuchName"` and the release's 8 | `st\on_nosuch.log` |
| 2. `BOF3X_ON=` the eight (self-test only) | exit 0 at both widths: eight `behaviour ON` lines, `behaviours: 8 of 8 on` | `st\on_all8.log`, `st\on_all8_64.log` |
| 2. `BOF3X_ON=SmokeSkill BOF3X_OFF=SmokeSkill` | exit 0; `behaviour OFF SmokeSkill ... off wins`, `0 of 8 on` | `st\on_off_smoke.log` |
| 2. The parser's self-test | `behaviours self-test: 21 checks passed` in every start above | as above |
| 3. The state hash, behaviours off, ten routes (`bof3x.exe` 32-bit, `BOF3X_OPT=none BOF3X_LAYERING=0`; `main` twice, the branch once) | **identical on every compared tick of all ten** (combat 2,561, shop 3,137, caughFish 3,841, field_menu 1,409, menu_screens 1,729, dragonTransform 4,289, cutsceneAndNue 7,361, masterAndManillo 5,505, worldMapAndAreaTransition 2,113, whelpBoss 13,185); every run `recipe done`, no `Fatal`; the branch's logs say `0 of 8 on`. No recheck was needed | `chain.log`, `sh\check_<route>.txt` |
| 4. The hosted fuzz, the eight on | a suite stops at the first group that mismatches, so: the 19 groups that hold a guarded function, each alone, then `'*'` less those 19. **The rest: exit 0, 876 `MISMATCHES` lines, none above 0.** The 19: below | `fuzz_on\status.txt`, `fuzz_on\A_<group>.log`, `fuzz_on\B1.log` |
| 5. The mod rebuilt by the branch's builder, `needs` naming the eight (on a copy of `dp1111\home`) | `mods.py add` replaced it (`behaviours` the eight, none missing), `build` exit 0 in 91 s. `report.toml`: `zero_record_bytes = 149`, `zero_records = 10`, `outside_files = 15`, `outside_bytes = 137216`, `outside_sectors = 0`. Cells against the pre-fix layer: `shop_records` 33 cells, 149 bytes before, **0 after**, and no `shop_records.bin`; the other six tables' cells and bytes the same (1,176 cells, 2,259 bytes); the `dat\` files the same bytes | `mod\status.txt`, `mod\cells.txt`, `mod\build.log` |
| 5. The exe host's self-test started by the branch's launcher, no `BOF3X_OPT` or `BOF3X_ON` in the environment (`language=en-US`) | exit 0: both layers taken (optional layers 2 and 3), `6 tables, 1176 cells, 2259 bytes`, `38 ranges, 64 bytes`; the launcher's eight `the mod definitive (Definitive Edition) turns on the behaviour <Name>` lines, `BOF3X_ON` the eight, **`behaviours: 8 of 8 on`**. `mods_off=definitive`: no mod layer, `0 of 8 on`, the mapped `.data` hash 5d's with no layer | `mod\on.log`, `mod\on.out`, `mod\off.log` |
| 5. `dialog_test.py` | **not run**: it finds the launcher's windows by title (`FindWindowW(None, ...)`), not by the process it starts | - |
| 6. Live, the mod on through the launcher's hand-over, the US disc-only copy, `--no-front` | `combat`: `recipe done at recipe frame 2620`, 100 s; `menu_screens` (a start, a save loaded, each top-bar screen): `recipe done at recipe frame 1770`, 75 s. Both: layers 2 and 3 taken, `8 of 8 on`, no `Fatal`, no crash. A smoke test only: the routes were recorded without the mod. No attract run to the title alone was made | `live\status.txt`, `live\combat.log`, `live\menu_screens.log` |

**The fuzz with the behaviours on, group by group.** Mismatches, each in a
function a behaviour changes, so expected: `area_w1f`
`Area68_ChoiceAskCount` (122 rounds, EasierMasters), `area_w2c`
`Area91_State0CheckItem57` (1,618, EasierMasters), `title_states`
`Title_StateDemo` (214 of 34,000, DemoSkipButtons), `mode_flow`
`Game_ClockTick` (287, ShortSkillLockout), `rest_2d` `FieldAbility_NoEffect`
(6,000, SmokeSkill), `rest_2f` `Tactics_Top` (618, AllyAnywhere), `rest_2c`
`MasterList_Choose` (629, CampMasters). No other function of these groups
mismatched. 0 mismatches in `battle_actions`, `event_ops`, `event_leader`,
`field_e2`, `field_modes`, `menu_lists`, `menu_windows`, `menu_draw_helpers`,
`rest_2g`, `rest_4f`, `rest_4e`, `item_use`: for CampMasters'
`FieldTail_LoadBank`, `Field_ModeTailRun`, `MasterScreen_State6Leave` and
the two commits, and AllyAnywhere's `FieldMenu_TopBarInput`, the guarded
paths read statics of ours that a self-test leaves clear; for
VillageCountPlural's `ListHeading`, the plural path is under a written group
14, and the PC folder has no Western layer; for AllyAnywhere's
`Menu_DrawButtonRow` (verb `0x12` under `Game_Mode` 3), why no row reaches
it was not traced. No unexpected group mismatched (B1 exit 0). D396 does not
apply: no switch was off.

**Findings.**

- **The `battle_actions` fuzz does not reach DoubleHitSwords** (0
  mismatches with it on). `DoubleHitSword` reads the party record's
  `weapon` (`Party(actor)`); the fuzz varies the party and enemy objects
  (`Party_Members_addr`), the actor byte and the kind, not the records, so no row
  has weapon 6, 9 or `0x18`. The behaviour's only proof is still the fight in
  play. A gap of the harness, not a failure.
- **The `event_ops` fuzz never runs, on `main` too.** `event_ops::SelfTest`
  (`src/game/field/event_ops_fuzz.cpp`) has no caller at the branch's tip or
  at `c14b805c` (`git grep`), so `BOF3X_SHADOW=event_ops` runs nothing, and
  `Field_EncounterDue` (SmokeSkill's second site) has no fuzz. `main`'s gap;
  not fixed here.

Still owed: `dialog_test.py` with a mod that has `needs` (once it finds its
window by process). The checks in play: the owner played `main` `db9619da`
with the mod and its ten behaviours on, 2026-11-12 - "all mod fields and
behaviors appear to be working as intended" ([`owner-review.md`](owner-review.md);
which scene showed each is not recorded; D416 parked). `LevelSkillCatchUp`
and `TownWarp` still have no proof with the game of the kind this section
holds for the eight. **2026-11-23:** they have one now, at `main`
`0805b220` ([`hardening-1123.md`](hardening-1123.md)): the self-tests with
the 1.4 mod on and off at both widths, the suite and the ten routes with
every behaviour off, `TownWarp`'s stop with no mod, the fuzz with
`LevelSkillCatchUp` on (the `rest_2e` group stops in the harness for a
callee it does not list). The checks in play are still owed.

## 6d. The hack's version 1.4, as run (2026-11-12)

The author put out version 1.4 (archive of 990,508 bytes; the readme gains
one line, the Warp's). On `romhack/definitive-1.4` from `main` `e0b47b5d`
(worktree and scratch `D:\bof3x-runs\de14`). The owner: "Yes, move to 1.4" -
1.0's rules are no longer built (its package was never released).

**Measured.** The 1.4 patch applies to the same US track (53 windows, all
checksums pass). 2,734 bytes of the patched track differ from 1.0's; no file
moved or changed size. What they are (`tools\cmp_10_14.py`, then the code
read side by side, `tools\dis3.py`):

| Where | What | For us |
|---|---|---|
| GAME.EMI 0 `0x8019C28C`, `0x801BB81C`, `0x801BB858`; the boot program, 156 bytes of new code at `0x80156228`; the hidden file at LBA `0x2DF24` (8 bytes shorter) | the town warp: how it is learned, when a town is recorded, the forgetting, the arrival ([`town-warp.md`](town-warp.md) 7) | `TownWarp` changed, DIV-0225 amended |
| START.EMI 8 = STATUS.EMI 0 `0x801D99F8`, 91 bytes of new code at `0x801E3700` | Ally: five areas keep the release's refusal | `AllyAnywhere` changed, DIV-0217 amended |
| GAME.EMI 0: the town list 4 bytes on (`0x801CA6F0`); `exp_table` record 112's ability byte the release's again | data | the builder's reader follows the instruction; one cell fewer |
| START.EMI 8 `0x801EB5C0`: two bytes of character 1's starting record | data | carried (a raw range on an install built before the table was a file) |
| Ten areas' sections at `0x800E4000` (areas 22, 23, 27, 28, 56, 63, 76, 117, 118, 119) | enemy tables | carried: 58 enemy tables (51 in 1.0) |

The other eight behaviours' code is the same bytes in both versions.

**Changed.** `Tactics_Top` (`AllyRefusedArea`), `FieldIdle_Tick` and
`WarpStep` (`field_7.cpp`), `CharRecord::abilities` (`records.h`: the tail's
first forty bytes named), the save editor's line for the visited word, and
the builder's relinking test (D417). The package: `version = "1.4"`, the
patch's sha256 `2e59b581...e37702d4`, the patched track's
`cb9c08f5...e61ea3d`; the ten `needs` as before
(`D:\bof3x-runs\de14\zip\definitive-1.4.zip`, never in the repository).

**Checked.**

| Check | Result |
|---|---|
| `disc_patch_build.py selftest`, `mods.py selftest` | 0 failures (three new cases for D417) |
| The 25 other check commands of `checks.yml` | each exit 0 |
| `cmake --build` for `i686` and `x86_64` | both build |
| The 1.4 mod built on a copy of the US disc-only scratch install (`home14b`) | exit 0. `mod-definitive`: 59 chunks in 58 files, 2,264 bytes of 6 tables, 65 bytes of other tables, the town warp's 11 places; `mod-definitive-en-US`: 383 chunks in 169 files. `report.toml`: `length_changes = 0`, `zero_record_bytes = 149`, `boot_places = 6` |
| The 1.0 mod built by the same builder (`home10b`) | exit 0; 2,265 table bytes (D417's four cells more than before); the two versions' kind-21 chunks in `FIRST.DAT` are the same bytes |
| The exe host's self-test started by the branch's launcher, no `BOF3X_OPT` or `BOF3X_ON` in the environment (`st.sh`) | exit 0, no `Fatal`, no `MISMATCHES` above 0: both layers taken, `6 tables, 1180 cells, 2264 bytes`, `39 ranges, 65 bytes`, `behaviours: 10 of 10 on`. `mods_off=definitive`: no mod layer, `0 of 10 on` |
| Live, the 1.4 mod on through the launcher's hand-over, the same install, `--no-front` (`live3.sh`; a smoke test, the routes were recorded without the mod) | `combat`: `recipe done at recipe frame 2620`, 100 s; `menu_screens`: `recipe done at recipe frame 1770`, 75 s. Both: layers 2 and 3 taken, `10 of 10 on`, `DIV-0225 TownWarp: the mod's table and text taken, 11 towns`, no `Fatal`, no crash. In `menu_screens`' save the new rule ran: `the warp learned (record 4 holds ability 0x40); record 1 takes it` |

**Not done.** Nobody has played 1.4's rules: the warp used after it is learned,
a town recorded after and none before, a warp's arrival without the
`Area_EnterTransition` store, and Ally refused in one of the five areas. The
ten state-hash routes were not run (the
touched functions' paths with the behaviours off are unchanged, by reading).

## 7. Owner calls (answered 2026-11-11, after group M)

| Call | The owner | So |
|---|---|---|
| 1 | "I agree, no reason to ship a partial hack" | (a): the kind is built, the Definitive Edition zip is not released until the hack is whole. Group D waits |
| 2 | (by its own rule, M3) | the author's `.xdelta` is not committed |
| 3 | "on off switches would be nice, yeah. maybe just a checkbox on the left side of the mod row" | a check box at the left of each mod's row on the Mods list, for every kind that is simply on or off (`disc-patch`, `table-edit`). Group C |
| 4 | "if the language edits are localization targeted ... the single localization layer is edited and the rest of the changes remain applicable to all" | **two layers a mod**: `mod-<id>` holds what no language owns (enemy tables, base images; later the table cells), and `mod-<id>-<tag>` holds the edits to that language's text. The first can be played over any text, the second only over its own (section 3a) |
| 5 | "Hold off on the sound bank"; frost's idea of a more true-to-PSX sequencer goes down as an idea for later | a changed bank is not carried and is counted in the report. IDEAS I64 |

The calls as they were put:

1. **Ship a partial hack?** After this round the mod carries the enemy and
   text edits, and none of the EXP tables, shop stock, battle tables or code.
   Balance that is half applied (stronger enemies after the volcano without
   the faster levels) may play worse than either game. Choices: (a) build the
   kind, keep the Definitive Edition zip unreleased until the image layer
   (step 5) at least; (b) release it marked with the report. I recommend (a):
   the mechanism is proven on his hack, and his name goes on something whole.
2. **Where the repackaged zip lives.** The furigana zip is built from
   `data/` in the repository. The xdelta is the author's file, and group M's
   measurement 3 says how much of it is Capcom's bytes the encoder carried as
   ADD data. If that is not zero, the file stays out of the repository
   (rule 1) and the release step fetches or is handed it; if it is zero, it
   can sit under `data/mods/` with his permission recorded in
   `THIRD_PARTY.md`. Either way the permission (who, when, the condition) is
   written down before the first release that carries it.
   **Measured 2026-11-11: not zero** (1,981 bytes of the game carried as
   they are, 1a row 3). So by this rule the author's file is not committed.
3. **The switch**: a check box on the Mods list (section 4), or something
   else. It now decides for `table-edit` mods too.
4. **Other languages.** The enemy tables are the same in every language; the
   script and text edits are English. Offer the neutral half over other text
   later, or keep the hack English-only as its author made it.

5. **Area 154's sound bank** (new, 1a row 4). Seven whole sectors of the
   bank's sample body differ on the patched disc and the readme names no
   sound change. Three samples decode shorter and the bank loses 161,448
   bytes. It may be meant, or a mark the author's disc tool left. Choices:
   (a) do not carry a changed bank, report it, and ask the author; (b) carry
   it as the disc has it. I recommend (a).

6. **The loose bytes on a PC install** (new, from group E). 64 bytes of this
   hack's table numbers lie outside the tables that are files. A disc-built
   image takes them as raw ranges. A PC-built image (DIV-0212) is class `exe`
   there, which the engine holds equal to `BOF3.exe`, so on a PC install they
   are not carried. Choices: (a) leave it, and catalogue those tables when
   they come up (each catalogued table becomes a file, and then carries on
   every install); (b) let a layer's raw range lie over a PC-built image
   (an engine change, DIV-0111 and DIV-0212 amended). I recommend (a) with
   `Char_DefaultRecords` and `Ability_EffectIndex` catalogued first: it keeps
   one rule for every install and makes the bytes readable.

   **The owner, 2026-11-11: "lets catalog those tables so we can fill them
   in"; then, for the one that could not be a file, "Let's have a table to
   fill the hole". As run (5e):** three tables catalogued, the third as a
   table file with holes; 43 of the 64 bytes are not table numbers at all.

Calls 1, 2 and 4 gate group D alone; call 3 gates group C; call 5 gates one
chunk; call 6 is answered (5e). Groups A, B and E needed none of them.

## 8. Not in this round

- (The image layer and the translated map, step 5's 240 data runs, were out
  of this round as staged. The image layer exists since PR 224, so they are
  group E.)
- Any engine behaviour (step 6; 84 functions). No DIV entry is opened here.
- Other patch formats (PPF, IPS, BPS) and other secondary compressors.
- `make_mod.py emi-patch`, the tool that makes a patch from an edited EMI
  (I58 item 4).

## 9. Ledger

A mod's changes are the modder's and are not DIV entries. The mechanism is:
DIV-0157 (mods) is amended for the new kind, the check box and the
`mods_off=` line (2026-11-11, with group C), and DIV-0213 for the same box
over a `table-edit` mod.

## 10. Where things are

| | |
|---|---|
| Branch | `disc-patch/round`, from `main` `8d2d987d` (worktree `C:\Users\kerok\bof3x-runs\dp1111\wt`). `mods/romhack-216` is merged |
| This round's scratch root | `D:\bof3x-runs\dp1111`: `cache_orig\` a psx-us disc-only cache with en-US built by `main`'s tools (table files in `base\exe`); `cache_hack2\` the same with the hybrid's language layer; `pc_orig\`, `pc_hack\` the PC's files with each language layer; the scripts `m3_add.py` (measurement 3), `loc_hybrid.py` (the hybrid disc, as a wrapper), `loc_diff.py`; the logs |
| The 2026-11-10 scratch root | `D:\bof3x-runs\romhack216`: `dl\` the author's archive unpacked; `out\de_track1.bin` the patched track; `out\census.tsv`; `cache_orig\` a psx-us disc-only cache with en-US (built 2026-11-10); `cache_hack\` the stopped experiment |
| The original disc | `D:\bof3x-runs\discs\Breath of Fire III (USA).cue` |
| The US function map | `D:\bof3x-runs\frost\map` (`--twins`) |
| Experiment wrappers | `D:\bof3x-runs\romhack216\tools\build_as_us2.py` (importer build from the patched disc, the hash gate waived and counted: romhack-mods.md 3) |
omhack216	oolsuild_as_us2.py` (importer build from the patched disc, the hash gate waived and counted: romhack-mods.md 3) |

## 11. The patch's text over the European English text (2026-11-13)

The owner, 2026-11-13: make the Definitive Edition work on an install played
with the PSP's or the European disc's English (`en-150`); "the eu text should
mostly match regular eng text ... so the patch locations should be easy to
flag if they work as is or not". Branch `romhack/definitive-en-150` from
`main` `13801868` (worktree and scratch `D:\bof3x-runs\de150`).

**What it is.** A `disc-patch` mod of the US disc now builds a third layer,
`opt\mod-<id>-en-150\dat\`, when the install holds `en-150` text and the disc
that text was built from. The launcher hands `mod-<id>` and that layer to the
game when `en-150` is the language played. 3a's "over another language"
paragraph is answered for this one language.

**What it still needs: the US disc.** The patch is a difference against the
US disc's data track; nothing of it can be read without that track, and the
table numbers, the enemy tables and the patched text all come out of the two
US discs (3, 3b). So the install's source list holds the US disc and the
European one (PlayStation or PSP). An install with a PSP disc alone still
cannot build the mod, and the Mods tab says which disc it needs, as before.

### 11.1 Measured first: the patch's 125 text sections on the two European discs

`D:\bof3x-runs\de150\m\m1.py`, `m6.py`: every section the 1.4 patch changes
and the PC keeps as text (`KEPT`), against the section of the same file on
the other disc.

| | European PlayStation disc | European PSP disc |
|---|---|---|
| The other disc's section is the US disc's, byte for byte: the patched section is taken whole ("as is") | 62 | 50 |
| It differs: the patch's lines are put into it, line by line (11.2) | 63 | 74 |
| Not carried | 0 | 1 |
| Distinct lines the patch changes where the other disc words the line differently | 1 | 2 |

Where the sections differ, they differ in a few places each (the European
line breaks, a corrected word, on the PSP a pool with two more slots and
unused slots that point at the block's end). The 58 enemy tables and the two
area pages the patch changes are the same bytes on all three discs.

The one section not carried on the PSP disc is `WORLD00/AREA007.EMI` section
11: the patch writes a first slot offset that lies outside the block, which
the text builder reads as the block's first message - so it changes nothing
in the en-US layer either (that layer has no chunk for it).

The lines worded differently: `WORLD01/AREA049.EMI` section 11 slot 147 (both
discs: the European text breaks the line at other words, and so does the
patch), and on the PSP slot 133 of the pools' second block (an armour's
description: the PSP corrects one word of it, the patch writes a new
description). In both the patch's line is the one a player of the mod wants,
and it is the one taken.

### 11.2 The rule

A text block is a table of 16-bit offsets, one a slot, and the messages they
point at; a pool is two such blocks behind a header. `loc_build.convert_block`
reads a block slot by slot and nothing else of it, so a block made again from
each slot's message is the same block to the builder. For each slot
(`disc_patch_build.merge_text_block`):

| The slot's message | Taken |
|---|---|
| the patch left it alone | the other disc's |
| the patch changed it, the other disc has the US disc's bytes | the patch's |
| the patch changed it, the other disc words it differently | the patch's, counted, and its place written to the build's log |
| the patch changed it, the other disc has no message there (a slot it does not use) | the other disc's |
| a slot only the other disc has | the other disc's |

Not carried, each said in the log with its file and section: a side that is
not a table of offsets inside the block, a patch that changes the slot count,
another disc with fewer slots, a block where more lines are worded
differently than are not (more than three: another script, not this one), a
merged block longer than its offsets reach, a page the other disc paints
differently. Bytes are compared; no text is decoded here.

The section on the other disc is found by index where the two files' section
lists are as long, else by its place among the sections of that type and
address (the PSP's `FIRST.EMI` has one section more).

### 11.3 The build (`disc_patch_build.port_layer`)

After the mod's own two layers are made, for `en-150` (`ALSO_TEXT`):

1. The manifest says which disc the install's `en-150` text came from and how
   (`loc_source`); no such text, no layer, and nothing said.
2. `port_text`: the sections of 11.1, merged, as files for the text builder's
   child.
3. `loc_build.py` builds `en-150` from **that disc with the merged sections
   in it** (`PortedDisc`), the way the install's layer was built, with the
   image as the install has it. (Not the mod's numbers over the image: the
   European disc's tables hold Capcom's numbers, and the builder finds them
   by those.)
4. Every chunk that differs from the install's `loc\en-150\` chunk is the
   layer's.
5. **Names.** The names the patch changed in the overlays' tables reach the
   en-US layer through the un-moved overlays (3b), which the European disc
   does not have. They are carried at the chunk: a 16-byte record of a
   kind-5 chunk that the en-US layer changes is the patch's, every other
   record the `en-150` text's (`port_names`).
6. The enemy names after each enemy table, and the town warp's text, made by
   the same converters as for en-US while `en-150` is set up.

A refusal anywhere in this step leaves `en-150` without the mod, with a line;
the mod's own language is built all the same. The report has a table
`[also."en-150"]` with the counts, and the Mods tab's first sentence ends
"its text for en-150 also (N text sections, M not)".

### 11.4 The tools and the launcher

- `tools/mods.py`: `KINDS["disc-patch"]["also"]`, `layers_of` gives the third
  layer (left out when `mod-<id>-en-150` is longer than a layer's 23
  characters: an id of 13), `list --json` has `languages` - every language
  the mod's text is built for in this install. `requires` is still the
  disc's own language: with the US disc in the list the install holds en-US.
- `src/launcher/config.cpp` `ConfigModLayers`: the text layer handed over is
  `mod-<id>-<language played>`; under a language that is not the disc's own,
  the mod goes only when that layer is in the cache.
- `src/launcher/sources_dialog.cpp`: a built mod's row is greyed with
  `built; only with en-US or en-150 text` when the language chosen in
  Settings is neither; with `en-150` chosen and its layer built the row is
  `built: on` / `built: off`.
- No engine file: `mod-<id>-en-150` ends in the tag of the language played,
  which is the engine's own rule for a layer of one language (`LayerLanguage`).

### 11.5 Checked

| Check | Result |
|---|---|
| `disc_patch_build.py selftest` | 105 checks, 0 failures; 30 new (the message walk, the five rows of 11.2 and each refusal, a pool, the twin section, the ported disc, the names, the manifest read, the report's sentence) |
| `mods.py selftest` | 0 failures |
| `config_tests` | 3,898 checks; the 3 new ones pass (the layer of the language played handed over, the mod's own language as before, no layer: left off); the same 2 failures as `main` (the presets' count) |
| The real 1.4 patch, US + European PSP, disc-only (`home_psp`, by `importer.py setup` and again by `mods.py build`) | exit 0. `mod-definitive-en-150`: **383 chunks in 169 files, the same chunk list as `mod-definitive-en-US`**; 50 sections as is, 74 merged, 1 not carried (11.1), 2 lines worded differently, 12 renamed records |
| The same, US + European PlayStation (`home_eu`) | exit 0. 383 chunks in 169 files; 62 as is, 63 merged, 0 not carried, 1 line worded differently, 12 renamed records |
| The built layers against a model that does not use `port_text` (`m\check_layer.py`): for every slot of every text chunk of the PC's form, the en-150 layer's message is the en-US layer's where the mod changed the en-US slot and the install's own `en-150` message elsewhere | PSP: 73 chunks differ from the en-US layer's and the model holds in all 73, 3 name chunks hold by record, 307 chunks are the en-US layer's bytes, **0 problems**; 321 slots kept as the PSP's empty ones. PlayStation: 62 and 1, 320 the same bytes, **0 problems** |
| The exe host's self-test started by this branch's launcher on `home_psp`, no `BOF3X_OPT` or `BOF3X_ON` in the environment (`st.sh`) | `language=en-150`: exit 0, no Fatal; `optional layer 2, DAT\mod-definitive.*`, `layer 3, DAT\mod-definitive-en-150.*`, `9 tables, 1199 cells, 2286 bytes`, `behaviours: 10 of 10 on`; the mapped `.data` hash the one of the `language=en-US` run. `mods_off=definitive`: no mod layer, `0 of 10 on` |
| The same on a PC-based install: the PC game folder, the US disc, the European PlayStation disc (`home_pc`; the `en-150` text built against the PC's files) | exit 0. `mod-definitive-en-150`: 384 chunks in 170 files, the en-US layer's chunk list there; 62 as is, 63 merged, 1 line worded differently; the model holds in all 62 chunks that differ, **0 problems** |

**Not done.**

- **Nobody has played it.** No route was run and no save loaded under
  `en-150` with the mod: the starts above are self-tests.
- `dialog_test.py` was not run (it finds the launcher's windows by title,
  and the owner was at the machine): the row's new words
  `only with en-US or en-150 text` are checked by reading, not by a window.
- The French and German texts are other scripts; nothing is carried to them.
- A PSP-only install: see "What it still needs" above.

### 11.6 Measured: could the patch be read without the US disc? (2026-11-13)

The owner's question: the data layer is one for every install, so could a map
carry the patch to another disc. **Not built; measured only**
(`D:\bof3x-runs\de150\m\m7_trace.py` to `m10_anywhere.py`).

Where a change lands is already the same on every install (table cells, whole
chunks). What ties the mod to the US disc is reading the patch: an xdelta is
its author's literal bytes and instructions to copy ranges of the US track.
`m7_trace.py` follows those instructions for the 353 changed sections and
records, for each byte, whether it is the patch's own or a copy, and from
where on the US disc. Then, for the two European discs: does that disc hold
the copied bytes - in the twin of the section they come from, aligned
(`disc_patch_build.edits`), or anywhere on the disc.

| What the mod carries | The patch's own bytes | Copies the other disc's twin sections hold | Left over |
|---|---|---|---|
| 58 enemy tables (67,280 bytes) | 4.8% | all but 5 bytes of one table | 5 bytes, found elsewhere on both discs |
| 2 area pages (524,288 bytes) | 38% | all but 1,619 bytes of one page | 3 runs, found elsewhere on both discs |
| The 284 distinct lines the patch changes | | 258 lines whole on the European PlayStation disc, 246 on the PSP | 9 and 12 distinct runs (63 and 73 bytes); all found elsewhere on the disc but **one run of 28 bytes** on each |
| The 2,478 image bytes the patch changes (table numbers; 149 of them the zero records the build leaves out) | 2,167 (87%) | 71 on the PlayStation disc, 105 on the PSP (twin section or that disc's image map) | 113 and 79 copied bytes not looked for elsewhere; **127 bytes in runs that change a table's length**, which the builder places by comparing the whole original section with the patched one |

A copy comes from "another section" more often than from the section itself
(63% of the text sections' bytes): the encoder takes a match wherever it finds
one, and a pool is in 44 files. So a map of this kind is not our image map; it
is a list made for one patch and one disc - (US offset, length) to (the other
disc's offset) - built where both discs are, shipped as numbers, and proved by
the layers coming out the same bytes as the US-disc build's.

What the numbers say: on these two discs such a list would reach every enemy
table, both pages and all but the lines that hold one 28-byte run. The table
numbers are mostly the patch's own bytes; the open part is the 127 bytes in
length-changing runs and the alignment the builder does today with the whole
US section in hand (`unmoved_section`), which the patch's own copies would
have to give instead. No US 1.0 image is in the scratch discs, so that disc
was not measured. Written down as IDEAS I67.
