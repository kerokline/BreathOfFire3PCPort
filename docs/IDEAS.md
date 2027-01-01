# Ideas — intake for unscheduled proposals

**Status:** IN PROGRESS (2026-10-22, I21 and I50 built; 55 entries, I1..I55 - see the index for each one's state; 2026-10-31, the index brought to I33's, I43's and I44's outcomes; 2026-11-01, I53 the wide image, I54 state as named data, I55 the readable form of the cache; 2026-11-03, I56 the solo-character challenge, I57 the Traditional Chinese PC CD; 2026-11-06..14, I58..I68, each with its own date in the index; 2026-11-15, I34's and I56's rows brought to their merges, PRs #247 and #240; 2026-11-23, I73 a native macOS build, and a staleness pass of the index: the rows of I33, I34, I37, I38, I43, I44, I56 and I69..I72 brought to their merges, the missing rows of I62..I64 added; the rows marked open were not each measured again; 2026-11-26, I74 bug reports with a state attached; 2026-11-27, I75 Android; 2026-12-02, I76 RetroAchievements; 2026-12-04, a truth pass of the index against the merged PRs: the rows of I9, I53, I54, I56, I62, I63, I73 and I75 brought to their merges and the owner's calls of that day; the other rows were not each measured again; 2026-12-07, the rows of I73 and I75 brought to the PR #331 merge and the owner's word of that day; 2026-12-08, I75's row brought to the Android round's tip, PR #335; 2026-12-12, I79 the bindings on RecompLauncher's page; 2026-12-14, I81 the install made on the Android device; 2026-12-17, I73's row and Outcome brought to wave M1 of the macOS round)

Nothing here is scheduled. This is the intake: an idea lands here with a
feasibility rating and a first step, and leaves when it is promoted, built, or
rejected.

- Promoted to work → moves to [`STATUS.md`](STATUS.md) order of work.
- A *behavioural* change that gets built → also gets a
  [`DIVERGENCE.md`](DIVERGENCE.md) entry. An idea here is not a ledger entry and
  does not authorise a divergence.
- Rejected → stays, with the reason. A recorded "no" stops the idea being
  re-proposed.

## Ratings

- **HIGH** — tooling or docs only; every input exists today.
- **MEDIUM** — one unknown that a short investigation settles.
- **LOW** — gated on a phase that has not landed ([`PLAN.md`](PLAN.md) §5), or
  on someone outside the project.

## Entry template

```
## I<n> — <title>

**Ask (<date>):** what was proposed, in a sentence or two.
**Kind:** tooling | engine | platform | game behaviour | docs | process
**Feasibility:** HIGH | MEDIUM | LOW   **Gated on:** <phase / decision / nobody>

### What already exists
### What is missing
### First concrete step
### Outcome
_(<date>) promoted to … | built in … | rejected because …_
```

Ids are permanent; never renumber. Claims about the binary follow the evidence
rule ([`README.md`](README.md)) here too.

---

## Index

| Id | Title | Kind | Feasibility | State |
|---|---|---|---|---|
| I1 | PSX ↔ PC save file interchange | tooling | MEDIUM | **PSX saves load and play on PC** (owner, 2026-09-19, [`save-interchange.md`](save-interchange.md) §4); only PC→PSX in a real PSX runtime is unchecked |
| I2 | Selectable localisations from original discs | game behaviour | LOW | **partly built**: English from the player's US disc (DIV-0005..0009, DIV-0013..0020), `BOF3X_LANG`, the launcher's Language box; since 2026-10-10 every held disc's language from the disc (`loc_build all --discs`, DIV-0090; fr-FR, de-DE, ja-JP, en-150); widened into [`ASSET_SOURCES.md`](ASSET_SOURCES.md) |
| I3 | Crude x86→C lifter as portability accelerator | engine | MEDIUM | **closed 2026-10-21** (the owner): no longer needed - every function is ours by takeover; the prototype stays in [`lifter-feasibility.md`](lifter-feasibility.md) |
| I4 | Stacktrace-driven "who called this" work-queue harvester | tooling | LOW | **first-call tracer built 2026-09-19** — [`call-trace.md`](call-trace.md) |
| I5 | Recover Capcom's `.c` file boundaries from global blocks | tooling | MEDIUM | **folded into I44** 2026-10-21 (the owner): a later step of the typed-source work, as a source-layout pass, not an idea of its own |
| I6 | Demo/attract playback as determinism oracle | tooling | MEDIUM | **built 2026-09-19** (external sampler) — [`attract-mode.md`](attract-mode.md) §6 |
| I7 | Replace MCI/VFW with a bundled video decoder | platform | LOW | **built 2026-11-07** as DIV-0205: our own AVI, Cinepak and Video 1 decoders, for the 64-bit build (D407); earlier overtaken 2026-09-23 by MCI into the window (DIV-0035) |
| I8 | Replace the DirectDraw / `IDirect3D3` presentation layer | platform | LOW | **built 2026-09-23** (DIV-0031) — [`render-backend.md`](render-backend.md) |
| I9 | Integer-scale the picture and extend the view into the remainder | game behaviour | LOW | **integer scaling built** (DIV-0036, DIV-0042); the wide view built as two fixed presets, 426 x 240 and 560 x 240 (DIV-0041, amended 2026-10-13: [`ultrawide-frame.md`](ultrawide-frame.md)), not the `W / k` rule; 2026-11-22: a third, 384 x 240 for 16:10 (`wide=3`, PR #275, DIV-0041 amended) |
| I10 | Uses for the call-trace data (seven, ranked) | tooling | MIXED | item 1 **passed 2026-09-19** — [`call-trace.md`](call-trace.md) §7; item 2 (the work queue) **built** — §9 there |
| I11 | In-process crash reporter | tooling | HIGH | **built 2026-09-19** — [`crash-reporter.md`](crash-reporter.md) |
| I12 | Let the game run while its window is not in front | tooling | HIGH | **built 2026-09-23** (DIV-0033) |
| I13 | Save states: snapshot the running game, restore it | tooling | MEDIUM | **built 2026-10-19** as the quicksave round ([`quicksave-round.md`](quicksave-round.md), PR #95, DIV-0145..0147); the all-original half not built |
| I14 | Compare what is drawn: display-list, texture, back-buffer hash | tooling | MIXED | **overtaken 2026-10-21** (the owner): the A/B/C harness ([`abc-harness.md`](abc-harness.md)) and the state hash cover what it was for |
| I15 | A look toggle: clean / sharp against soft / CRT-like | look | — | **sunset 2026-10-21** (the owner): the looks stay as built and chosen in the launcher; the live toggle key will not be built |
| I16 | Exact frame pacing: the deadline in a double | platform | MEDIUM | **done 2026-09-24** (DIV-0047) |
| I17 | Fast-forward: a shorter frame period while a key is held | game behaviour | MEDIUM | **done 2026-09-24** (DIV-0048, a toggle) |
| I18 | F12 before shipping: disable it, or make it a true quicksave | game behaviour | HIGH / MEDIUM | **closed** (the owner, 2026-10-17): F12 stays; the true quicksave is I13's round |
| I19 | Screen curvature for the SatPixie look | look | HIGH | open |
| I20 | A Config row that opens the physical binding screen in game | — | — | **deferred** by the owner, 2026-09-24 |
| I21 | Furigana over the Japanese script, drawn by our message box | game behaviour | MEDIUM | **built 2026-10-22** (DIV-0155; the mod zip DIV-0157) - the reading-row round ([`reading-row-round.md`](reading-row-round.md), [`reading-row.md`](reading-row.md), issue #97) with I50; the owner's play and the readings' proofreading owed |
| I22 | Cut content: the unused skills, music, text, the whelp's portrait, Sunder's animation made to loop | game behaviour | MIXED | open; mapped in [`cut-content.md`](cut-content.md) (owner, 2026-09-25); **the Sunder loop built as DIV-0176** (2026-10-24) |
| I23 | Music: the PC's MP3s against the disc's sequences | tooling | HIGH | **built** 2026-10-06..11 (DIV-0081 the loops, DIV-0087 the disc's music, DIV-0091 minimp3, heard); method in [`bgm-comparison.md`](bgm-comparison.md) (owner, 2026-09-26). **Asked for first, 2026-10-04**: the owner wants to hear the MP3s against the sequences before the MP3 decoder's fate is decided ([`platform-layers-plan.md`](platform-layers-plan.md) section 5) |
| I24 | The scenario round: the ~620 chapter-bank functions wave by wave, on the spell round's pattern | engine | HIGH | **built 2026-09-27..28** in round ten's first three waves - every chapter bank ours, fuzz-only ([`takeover-queue-round10.md`](takeover-queue-round10.md)); planned in [`takeover-queue-scenario.md`](takeover-queue-scenario.md) |
| I25 | The area round: the area overlays enumerated from their tables | engine | HIGH | **built 2026-09-27..28** in round ten's six waves - every area overlay of worlds 0..4 ours, fuzz-only ([`takeover-queue-round10.md`](takeover-queue-round10.md)); planned in [`takeover-queue-areas.md`](takeover-queue-areas.md) |
| I26 | The boss round: the BOSS overlays enumerated from the engine's three root sets | engine | HIGH | **done** 2026-09-28: round eleven, 531 functions, [`takeover-queue-round11.md`](takeover-queue-round11.md); the live check per fight and the debts remain |
| I27 | Round twelve: the field modes and the battle engine, by address band | engine | HIGH | done 2026-09-29: 654 functions in fourteen groups, 6,891 ours, live-checked, [`takeover-queue-round12.md`](takeover-queue-round12.md); planned and cut in [`takeover-queue-field-battle.md`](takeover-queue-field-battle.md) (owner, 2026-09-28): 631 functions, 14 groups, two harness groups |
| I28 | Round thirteen: the effect-object engine (1,697 functions: the 627 the catalog labels area overlays, which are effect-kind code, and the 1,070 the labelling pass found beside them) | engine | HIGH | **done** 2026-10-03/04 (round thirteen, PR #40); [`takeover-queue-round13.md`](takeover-queue-round13.md) section 9 - the owner's scope of 2026-09-29, to be cut with `tools/band_rows.py` at round twelve's tip |
| I29 | Button prompts drawn from the bindings in force, not from each release's defaults | game behaviour | LOW | **built 2026-10-17** (the button unification round, DIV-0133..0140) - [`button-unification-round.md`](button-unification-round.md); keyboard and other pads' glyphs a later round |
| I30 | Machine-readable docs: Open Knowledge Format frontmatter and a generated wiki | docs / tooling | HIGH | open; parked until the spec hardens or is validated outside Google (owner, 2026-10-04) |
| I31 | The platform layers: the C runtime, the MP3 decoder, the renderer's remainder, the small glue layers, and the cutover to our own executable | engine / platform | MIXED | **built through state 3** (2026-10-12, PRs #49..#53: the C runtime, minimp3, state 2 proved, `bof3x.exe`); the renderer's remainder open - [`platform-layers-plan.md`](platform-layers-plan.md); its first step (a read pass and a reach trace) needs no decision |
| I32 | The PSP release's game-logic changes, found by measurement and offered as a config toggle | game behaviour | UNKNOWN | **measured, built in part** (the PSP-only round: the code diff `psp-code-diff*.md`, DIV-0108's two switches, PR #56; the launcher's PSP preset built 2026-11-23, [`launcher-settings.md`](launcher-settings.md) 3.3); opened 2026-10-04 (the owner); sixteen leads from players' reports, catalogued in the entry and unmeasured but for the widescreen - the first step is the diff, beside [`ASSET_SOURCES.md`](ASSET_SOURCES.md) section 8's phase 4 item |
| I33 | Productisation: what stands between our own executable and a finished product - a portable platform layer, mods as cache layers, presets from the ledger, in-game settings, first-run import, saves, the release gate, the commercial audit | engine / product | MIXED | open 2026-10-04 (the owner); three early decisions of shape, the rest after the cutover (I31); early decision 1 **built** 2026-10-28 as the ledger-fields round (PRs #162, #164: the machine-read fields, `BOF3X_OFF`, the presets); the portable platform layer taken up by the Linux round (I62) and the one launcher (I69) |
| I34 | The name entry back: the community's renamer and naming at New Game, from the PlayStation routine ([`name-entry-restoration.md`](name-entry-restoration.md)) | gameplay / localisation | HIGH / MEDIUM | built by the New Game round (DIV-0231..0236), proven 2026-11-14 and merged as PR #247 (2026-11-15); seen right by the owner under English and Japanese (2026-11-16), the rest of the play list owed |
| I35 | The music host suite (`tools/bgm/host`) building and running on the owner's Windows machine, not only a POSIX cloud host | tooling | HIGH | built 2026-10-10 (`catchup/music-tooling`): `abort_check.h`, the suite in CI |
| I36 | Our own ATRAC3plus decoder for the PSP's sound effects, voice and jingles, in place of the player's ffmpeg | platform | MEDIUM | open 2026-10-10 (the owner): **low priority** |
| I37 | Grow the field's tile ring for wide mode as the PSP did (28 x 56 to 33 x 58 cells) instead of lowering the inset ([`psp-widescreen-placements.md`](psp-widescreen-placements.md) 5 and 6.1; 23 sites; about half a week) | display | MEDIUM | **built 2026-10-21** as RG in the wide-ring round (DIV-0041's 2026-10-21 ring amendment; [`wide-ring.md`](wide-ring.md)); merged as PR #104; the owner's play owed |
| I38 | Draw the two edge sweeps (`EffectKind0D`'s slide, area 172's growing shade) mapped onto the wide picture, so they start and end past its edge in the original's frames ([`wide-staging.md`](wide-staging.md) 8) | display | HIGH | **built 2026-10-21** as SW in the wide-ring round (DIV-0041's 2026-10-21 sweeps amendment; [`wide-sweeps.md`](wide-sweeps.md)); merged as PR #104; the owner's play owed |
| I39 | The Identify panel's element icons shaded by how weak the enemy is, not bright / dim | display | HIGH | open 2026-10-15, the owner: an argument for it, not now |
| I40 | Port the importer to C++ inside the launcher, so a release needs no bundled Python ([`install-sources.md`](install-sources.md) 7) | platform | MEDIUM | open 2026-10-15 (the owner: bundle Python now, port later) |
| I41 | Read CHD and CSO images as sources ([`install-sources.md`](install-sources.md) 4) | tooling | MEDIUM | **CHD built 2026-12-14** (the owner's ask; `tools/chd.py`, install-sources 4.3); CSO open |
| I42 | Make the install faster: setup rebuilds everything from every source on each add (about 3 to 4 minutes a setup, two of them the movie's conversion; [`install-sources.md`](install-sources.md) 5 and 6) - keep the base (movie, music, its `DAT` files) across setups and build only a new source's layers | tooling | MEDIUM | **partly built** 2026-10-15: every step timed; the movie, PSX sound and language layers reused when unchanged (adding a disc 89 s, not 372); the PSP's conversions left; 2026-10-25: every slow piece reused, the second-language rows in parallel, kept pieces hard-linked - an unchanged upgrade 248 s -> 31 s ([`install-staleness.md`](install-staleness.md) 5) |
| I43 | Settle every gap of a disc-built exe image: each of the ranges where the PC's `.data` has a value and the image leaves zero (`recipes/exe-gaps.tsv`; for the EU disc 188 ranges, 2,561 bytes on `main` the day it opened) placed from a disc, filled by an engine rule, or shown never read - first by placing a region from the pointers that point into it | tooling / engine | HIGH | **step 1 built** 2026-10-16 (the owner asked), from the forest sprite of a PSX-only install: the importer places a region from the pointers into it (gap ranges EU 185 to 177, the sprite fixed); step 2 measured 2026-10-18 ([`install-gap-reads.md`](install-gap-reads.md)); steps 3 and 4 **built** 2026-10-31 by the exe-gap round ([`exe-gap-round.md`](exe-gap-round.md): every `gap` row answered, STRICT on by default for disc-built images; merged as PR #176, 2026-10-31) |
| I44 | The data image as typed source: the next step toward reconstructed source (stages 1..3; I5's file boundaries folded in 2026-10-21) | engine / tooling | HIGH / MEDIUM | stages 1 and 2 **built** in the typed-data round ([`typed-data-round.md`](typed-data-round.md), PRs #94, #100); stage 3 (relocatable) **built** 2026-10-29 ([`relocatable-image-round.md`](relocatable-image-round.md), merged as PR #168); the source-layout pass **built** 2026-11-07..09 ([`source-layout-round.md`](source-layout-round.md): stages A and B as PRs #207 and #214; stage C, the cleanup round I60 and stage D's proof merged as PR #217, 2026-11-10) |
| I45 | Shrink the quicksave files (about 4 MB raw) | engine | HIGH | open 2026-10-17 (the owner): nothing measured |
| I46 | A quicksave is native memory: revisit what loading one trusts | engine | HIGH | open 2026-10-19 (the owner): a note to consider again |
| I47 | Quick-loading across translations: review the text that carries over | engine | HIGH | open 2026-10-20 (the owner): nothing measured |
| I48 | A comment-cleanup round after the typed-data round | tooling / source | HIGH | open 2026-10-20 (the owner): not now |
| I49 | What `Battle_AutoTargetCheck`'s `+0xBA` test means | engine | — | settled 2026-12-30: it is INT, and the test is the Influence rule |
| I50 | A second language in the row above the text: another held language layer re-flowed into the reading rows, page by page, by the same renderer as I21 | game behaviour / localisation | MEDIUM | **built 2026-10-22** (DIV-0156) - every held pair, the reading-row round ([`reading-row-second.md`](reading-row-second.md)); from issue #97 (the owner, 2026-10-20); the owner's play owed |
| I51 | The battle command labels: the ability window is `BattleAbilityCmd_*` and Examine is `BattleExamineCmd_*` (renamed); `BattleTarget_*`, the attack, is row M1 of the naming scan | source / naming | LOW | **CLOSED 2026-12-30**: settled by reading, renamed ([`naming-scan-2026-12.md`](naming-scan-2026-12.md)) |
| I52 | A state-driven injection harness for the PlayStation in Mednafen: pokes and presses gated on the emulator's RAM, so a sweep cast can be compared against a true PSX emulator | harness | LOW | open 2026-10-26 (the owner): only when a run needs comparing against real PlayStation behaviour; reads exist, writes and a driver do not |
| I53 | The wide image: widen the records' pointer slots to native 64-bit pointers, one struct at a time, after the narrow 64-bit build runs; each step gated by the state hash against the narrow build | engine / platform | LOW | open 2026-11-01 (the owner): deferred when the 64-bit build round chose the narrow image ([`x64-build-round.md`](x64-build-round.md) 1 and 7); **staged 2026-11-30** as [`wide-image-round.md`](wide-image-round.md) after the low-memory probes: the round is the based image (the same 32-bit words behind a base, about 2,000 sites), by the owner's call that day, for every 64-bit build; this entry's full widening is left for after it; not launched; 2026-12-04: the based image's stages A (PR #307), B (PRs #312, #315) and C, the first based run (PR #316: the ten routes and the quicksave across the two builds pass on Linux), merged; stage D, every 64-bit build based, run on PR #320 (in review): waves D0 to D2 built, every 64-bit build based and the narrow 64-bit spelling removed; the end proof open; **done: stage D merged as PR #320 (2026-12-05), its end proof passed on both systems** |
| I54 | State as named data: a quicksave written field by field under the symbol table's names instead of as a memory span, so it survives a change of our exe; in tiers, the last of which (the four tasks' stacks as resumable data) is phase 5's renovation of the mode loops, and the same step that frees the project from its memory layout and, after it, its language | engine / platform | MEDIUM (tiers 0..2) / LOW (tier 3) | open 2026-11-01 (the owner): the talk-through of what 64 bits does not change; tier 0 is a small change to the quicksave's refusal path, nothing measured for the others; **staged 2026-11-24 as a round** ([`state-by-name-round.md`](state-by-name-round.md)): the task census ran (16 routes, 79,020 frames: every live task at a flat yield on 97.2 %), so the round is tier 0, portable quicksaves by a yield word, and the region table; the field-by-field writer is left to I53; 2026-12-04: the round merged as PR #290 (2026-11-26); the yield track's Y1 (PR #309) and Y2a, the frame record (PR #310), merged 2026-12-01; Y2b to Y2d not built ([`yield-site-record.md`](yield-site-record.md)); **all four Y2 units are in `main` (Y2b with PR #320, Y2c PR #327, Y2d PR #330)** |
| I55 | A readable form of the cache: a `decompile` / `compile` pair beside the importer (one folder per container, one file per chunk, PNG for images, text for text blocks, TOML / TSV for tables), the decompiled tree a working copy and never an authority, the mod zip the exchange format, `compile` refusing rather than guessing; an editor program later, if ever, over the same compiler | tooling / mods | MEDIUM | open 2026-11-01 (the owner): the talk-through of how game repos keep sources and builds apart; nothing measured; first step kind-1 images, gated byte-identical |
| I56 | A solo-character challenge: the map team and the combat team split, the L swap reaching every joined character, the members screen holding five in reserve, a champion chosen at New Game who alone fights | game behaviour | MEDIUM | staged 2026-11-12 as a round ([`solo-character-round.md`](solo-character-round.md)): the owner's four answers, M1 run (a team of one finds a party-set row), groups M / SC / LA / CB / FS / MS / RT; built and merged as PR #240 (2026-11-13; DIV-0228, DIV-0229), reduced by the owner's calls to the champion mark, the level-1 start and the combat swap; D420 fixed (PR #249); the merchant, the masters and the camp's Skill Notes on the champion (PR #277, DIV-0228 amended); the owner is playing through it; 2026-11-28: a rest that heals the joined heals the champion (PR #299, DIV-0228 amended) |
| I57 | The Traditional Chinese (Taiwanese) PC CD as a source: its text as a `zh-TW` layer over our exe, or its exe (a 2001-05-09 rebuild, SafeDisc-wrapped) as a second PC build | platform / install | LOW | open 2026-11-03 (the owner): measured when the Simplified CD became a source; text layer first, exe only if it carries fixes |
| I58 | EMI patch mods: canonical EMIs from the player's held builds as the base, a mod zip that carries a patch against one (never the EMI), a build step that applies it and writes a DAT layer plus a new `.data` image layer, refusing code edits by name; the route PSX-shaped mods take in, and the one I55's `compile` feeds later | tooling / mods | MEDIUM | open 2026-11-06 (the owner): measured that no exe-resident table has a copy in `DAT/` (0 of 519,373 placed bytes); first step a kept-sections-only patch kind. 2026-11-10: a task under it, the save editor's entrance list read from the area EMIs for installs with no `BOF3.exe` (191 of 192 link lists found byte for byte in the JP disc's own `AREAnnn.EMI`). 2026-11-19: that task done another way - the exe-retire round's X4 reads the lists from the cache's image, which holds them on a disc-built install ([`exe-retire-round.md`](exe-retire-round.md)) |
| I59 | Two battle repairs from the review of Red Herring's notes: Escape's enemy agility (it reads the wrong objects, and on the PC leftovers from earlier fights) and the skills' turn priority (the learn difficulty removes it) | game behaviour / battle | HIGH | open 2026-11-08 (the owner): put off, nothing built |
| I60 | The source layout's cleanup round: dissolve the 158 files of ours stage C moved whole (each switch and its arming beside the function that reads it, each written-in self-test a fuzz file), `-fno-auto-import`, the register-allocation `inline` rows, the mover's superseded fixes, then I48's comments | tooling / source | HIGH | run 2026-11-09 on `source-layout/stage-c`, before stage D, at the owner's word, merged with it as PR #217 (2026-11-10); the written-in self-tests, the mover and I48 left |
| I61 | A fuzz table per unit file: a registry that assembles each takeover group's table from pieces, so a unit file's rows sit in a fuzz file of its own name | tooling / source | MEDIUM | open 2026-11-09 (the owner's call C2: moved whole now, the split deferred) |
| I62 | Linux: the release under Proton (tier 1), then a native build (tier 2) | platform | HIGH / MEDIUM | tier 1 run under Proton 2026-11-10..11 (D411, D412 fixed, PR #219); tier 2 **built through wave C** ([`linux-round.md`](linux-round.md); PRs #229, #259, #261, #262, #265, #270, #276): the game is an x86-64 Linux ELF started by the Linux launcher, with a CI job and a release tarball; headless runs only - a person's look on a GPU and a real desktop is owed (group D3); 2026-11-24: the owner's first run on a real desktop (GNOME on Wayland), its three faults fixed (PR #284, D434, D435); the rest of group D3 not recorded as done |
| I63 | A second renderer backend: Vulkan or OpenGL beside Direct3D 11 | platform / renderer | MEDIUM | open 2026-11-10 (the owner); the Linux build took DXVK-native instead (2026-11-18); a Vulkan / Direct3D 11 toggle on Windows staged, not launched ([`vulkan-toggle-round.md`](vulkan-toggle-round.md)); SDL3's GPU API kept for an away day; **begun 2026-11-28**: stages S1 and S2 built and measured on Linux behind `BOF3X_RENDER_API=sdlgpu`, the shots byte-equal to Direct3D 11's on the software driver, the look to one step ([`sdl-gpu-round.md`](sdl-gpu-round.md)); 2026-12-04: S3 run on Windows 2026-11-29 (Direct3D 12 and Vulkan), the backend merged as PR #302 (2026-11-30), S4 the launcher's Graphics API box as PR #306 (2026-12-01, DIV-0251); S5 (ARM64 Linux, Android, macOS) staged ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md)) |
| I64 | A sequencer truer to the PlayStation's (frost's idea) | audio / platform | not assessed | open 2026-11-11 (the owner); gated on frost's own description; nothing built |
| I65 | The title menu's third row as a custom menu of quality-of-life toggles, reachable from inside the game too | menu / uplift | not assessed | open 2026-11-12 (the owner, answering the New Game round's question on the row); nothing designed |
| I66 | Solo character: a champion whose record is at 0 HP when a battle starts (the owner thinks this is the Mikba fight, with Rei) | gameplay / mode | not assessed | open 2026-11-12 (the owner); today the game's own party fights and the champion starts dead as the original has it |
| I67 | Increased mapping to allow xdelta cross-disc conversions: a per-patch, per-disc list of offsets so a romhack's patch of the US disc builds from another disc | mods / tools | measured, not built | open 2026-11-13 (the owner, after disc-patch-round.md 11.6); gated on the rule-1 call and a US 1.0 image |
| I68 | The music staging buffer against the tick: its refill is by wall time, so its pages differ run to run in the state hash, and more often with an in-between present in the wait loop | audio / tools | built (the tool) | 2026-11-14: `statehash.py` sets the buffer's 17 whole pages aside as timing pages; the WAV A/B and the owner's ear still open |
| I69 | One launcher for Windows and Linux from one source: the settings model off Windows first (a launcher with no window for the native Linux build), then the windows drawn on SDL3 | platform / launcher | MEDIUM | staged 2026-11-19 ([`launcher-portable.md`](launcher-portable.md)); stage P0 built as group C7 of the Linux round; stages P1 (the frame), P2 (the settings pages), P3 (Controls and the bind capture) and P4 (Sources and Mods) of `bof3x-launcher-ui`, Dear ImGui on SDL3, built 2026-11-20 on `launcher/p1-frame` (its sections 9 to 12; 66 comparison cases against the Win32 dialog equal; D427 fixed with it; an install made through it by script on Windows and in the WSL), and P5 (the Jukebox, its samples equal to the Win32 player's, and the save editor, its files equal to the Win32 editor's; section 13), on `launcher/drawn` (pull request 267); P6, the cutover, built 2026-11-20 (section 14; the owner's call 3: "no need to keep both"): the drawn launcher is `bof3x-launcher` on Windows and Linux, the Win32 dialogs are gone, the release carries the notices; **all merged as PR #267** (2026-11-20); the owner's hand on the toggles and the Jukebox that day; owed: a pad and the bind capture, an install through the Sources page, the save editor on a save, the release on a clean machine, Windows Defender's verdict |
| I70 | `BOF3.exe` out of the player's run: after an install is made, the launcher, the engine and the save editor open it no more; it stays a source for the importer and the host of the developer's hosted build | platform / install | HIGH | **built 2026-11-19, merged as PR #266** (2026-11-20; [`exe-retire-round.md`](exe-retire-round.md) "As run"; DIV-0241, DIV-0242); the ten routes ran 2026-11-20 with and without a `BOF3.exe` beside the game (round doc 9a); not played |
| I71 | A Cheats slider for the faerie village's speed: 0 to 10 times the battles the village counts between its steps, the battle count itself left alone | game behaviour | HIGH | **built 2026-11-21, merged as PR #273** (DIV-0243; [`cheats.md`](cheats.md) 9); not played |
| I72 | The Parch sellers stock the Shisu minigame's ingredients when the no-fail minigames box is on | game behaviour | MEDIUM | **built 2026-11-21, merged as PR #272** (DIV-0188 amended): form (a), the item seller's first four entries, the three with no price at 1 zenny; seen by the owner |
| I73 | A native macOS build: a Mach-O of the 64-bit host beside the Windows and Linux ones | platform | LOW | open 2026-11-23 (the owner); **the low-memory probe run 2026-11-30** ([`platform-probes.md`](platform-probes.md)): ARM64 refuses a `__PAGEZERO` below 4 GB, so a native ARM64 build waits for I53; x86-64 not PIE passes on Intel and under Rosetta. The tree's compile for macOS is not run; 2026-11-30, the owner: no Rosetta build, the Mac build is ARM64 ([`wide-image-round.md`](wide-image-round.md) 6), on the based image (I53); 2026-12-04, the owner (PR #320, call 5): macOS betas ship ad-hoc signed, not notarised; the release path is no beta until the wide-image round, the x87 rewrite and the native macOS build are done; 2026-12-07: the wide-image round, the x87 rewrite and the ARM64 Linux round (PR #331, which holds the processor's part of a Mac build) are merged; the outline is [`macos-round.md`](macos-round.md) (2026-12-13), its wave M0 run 2026-12-14 (PR #369), its calls all answered 2026-12-16, wave M1 launched at the owner's word and run 2026-12-17 on the branch `macos/m1` (the game and the launcher link on the runner; nothing drawn, no game data run on a Mac), wave M2 (the owner's Mac) not launched; the owner, 2026-12-07: the Android round (I75) comes before it, and the next beta does not wait for the Mac build, which goes in a later beta or in 1.0 ([`android-round.md`](android-round.md) 6; the owner's word was "iOS", read as macOS); **waves M2 and M3 ran (PRs #395, #396, #400) and the app shipped in `v0.6.0-beta.6`; proofs 1, 3, 4 and 7 owed** |
| I74 | Bug reports with a state attached: a player on a release sends a quicksave and a developer's build loads it at the same frame | tooling / support | MEDIUM | open 2026-11-26 (the owner, from the state-by-name round, I54); nothing built; three things to settle first - a quicksave is game data (rule 1), a stranger's file is native memory (I46), and a build that binds one more function refuses the file |
| I75 | Android: an ARM64 build (the 111 live x87 blocks rewritten and fuzzed, the task switch, the bind table's x86 rows), then an app (a `.so` in a Java process, a second renderer backend, one process, touch, the install) | platform | LOW | open 2026-11-27 (the owner; issue #292): source counts measured, nothing built; first step two probes (the tree and low memory on a Raspberry Pi 4; low memory inside an app in the x86-64 emulator), the second of which decides whether it waits for the wide image (I53); **the Android low-memory probe run 2026-11-30** ([`platform-probes.md`](platform-probes.md)): the narrow image fits in an app's process in the emulator, so I53 is not a gate on that evidence; **the Pi's probes run 2026-12-03** ([`x87-arm64-probes.md`](x87-arm64-probes.md)): both probes pass, the tree compiles for ARM64 but 82 of 847 files, and step 1's scope grows by 27 `long double` files; 2026-12-04, the owner (PR #320, call 5; discussion #291): Android handhelds with physical controls are in 1.0, after macOS; phone apps come after 1.0; **2026-12-07: steps 1 and 2 are done** (the x87 round, PR #324; the ARM64 Linux round, PR #331: the game runs on the Pi, [`arm64-linux-round.md`](arm64-linux-round.md)), step 3's backend is in the tree (I63), and the owner's word of that day stages the app half as a round with the owner's Switch (LineageOS) as the test bed, before the macOS build and in the next beta ([`android-round.md`](android-round.md), DRAFT); **2026-12-08: steps 4 and 5 in progress** on branch `android/round` (PR #335, not merged): the game links for Android and runs on the owner's Switch and in the emulator, the ten routes and the takes across pass on the Switch ([`android-round.md`](android-round.md) 12, 13); owed: the owner's play (proof 5), the release job's first run, the rest in section 15; **the Android round merged as PR #335 (2026-12-08) and its release job has run; proof 5 not recorded; issue #292 closed 2026-12-18** |
| I76 | Achievements: RetroAchievements (the PlayStation set through a PS1-shaped memory view, or a PC-only set) or Recomp Achievements (RecompLauncher, `events` calls) | platform / player feature | MEDIUM | open 2026-12-02 (the owner): **measured** ([`retroachievements-feasibility.md`](retroachievements-feasibility.md)): 76 of 100 achievements read only addresses with a PC home today, 17 more need pairs named on both sides, 7 need new reading; RA's acceptance of a non-emulator client and hardcore validation are RA's to answer; Recomp Achievements compared the same day (its own licence, launcher-started, Casual not hardcore); **2026-12-07: RA allows recomps and decomps its existing sets in casual mode with no approval; the owner's calls: a three-way setting (none, RA with a login, Recomp Achievements) and the PlayStation set, not the PSP's**; **2026-12-08: the setting is in the launcher, both services grey (no client yet); the class-C addresses paired; RA's set is keyed to the US disc, our PSX names to the JP disc (feasibility doc 8); Recomp Achievements' first event, `fight_won_<id>`, built and seen to unlock under Test Mode ([`achievements-recomp.md`](achievements-recomp.md))**; **both services, Ranked, the boards and the notices are built and released (PRs #338 to #364, `v0.4.0-beta.4`); both at once since PR #402** |
| I77 | The Western discs' second Hi/Lo payout row and number-game prize set, as a toggle | game behaviour | MEDIUM | open 2026-12-06 (the owner): **measured** ([`rom-editor-v21.md`](rom-editor-v21.md) 4), nothing built; which village object carries trigger 7 is not read |
| I78 | Android cloud saves through RecompLauncher: our own save door (a provider that answers RecompLauncher alone) | platform / player feature | HIGH | built as DIV-0259 (PR #368, 2026-12-14); the proof with the real RecompLauncher is the owner's |
| I79 | The key and pad bindings on RecompLauncher's settings page, through a mirror file that the launcher reconciles at start | platform / player feature | MEDIUM | open 2026-12-12 (the owner: "worth an investigation later"); nothing built; first step a try in RecompLauncher's Developer tab |
| I80 | A map from stored bytes (a disc file, section and offset) to the functions that touch them, both ways, and six code audits beside it | tooling / audit | HIGH for the static join, MEDIUM for the rest | open 2026-12-13 (the owner's ask); proposed in [`data-map-audit.md`](data-map-audit.md), nothing built |
| I81 | The install made on the Android device from a PlayStation disc file, with the importer and a CPython in the APK | platform / player feature | MEDIUM | open 2026-12-14 (the owner); staged as [`android-install-round.md`](android-install-round.md), waves I0 to I2 run and merged as PR #375 (2026-12-15); wave I3 left |
| I82 | The Jukebox's misc. effects and spells from the PSP disc too, where a PlayStation disc or the PC game is also a source | player feature | HIGH | open 2026-12-15 (the owner, "for later"); nothing built; 885 of the 901 banks are known to be the same bytes |
| I83 | Recomp Achievements' unlocks as the game's own cards on Android, where RecompLauncher shows nothing over the game | player feature | MEDIUM (needs a RecompLauncher message) / HIGH (game-only, less exact) | open 2026-12-17 (the owner); nothing built |
| I84 | The depth the PC game already computes, used for what stands in front: a checker first, then effects round a target, then scene by scene | engine / game behaviour | HIGH for the checker, MEDIUM for one effect, LOW for the whole picture | open 2026-12-30 (the owner, after D452); nothing built |

---

## I1 — PSX ↔ PC save file interchange

**PC side read 2026-09-19 ([`save-files.md`](save-files.md)):** one file per
slot, `BISLPS0<X>.DAT` (`X` = hex 0-F — the PSX memory-card filename convention
kept as a filename), each exactly `0x12B0` = 4,784 bytes, staged through one
buffer at `0x92A0E0`; the slot summary is `0x1C` bytes at file offset `0xCA0`.

**Format solved and converter written 2026-09-19
([`save-interchange.md`](save-interchange.md), `tools/save_convert.py`):** the
PC file is the PSX `0x10B0`-byte game block from offset 0, same checksum rule,
same offsets, with the character-record name field widened 5→9 bytes. Both
directions round-trip byte-identically and the sibling's verifier accepts a PC
save. **Next step:** the owner loads the converted JP and US saves
([`USER_CHECKS.md`](USER_CHECKS.md)). *Done the same day: both load, play
and re-save ([`save-interchange.md`](save-interchange.md) §4).*

**Ask (2026-09-18, moved here from the order of work 2026-09-19):** convert a
save between the PlayStation release and the PC port, in at least one direction.
**Kind:** tooling. **Feasibility:** MEDIUM. **Gated on:** the game launching
and running stably here (a converted save has to be loaded to be verified).

Deliberately the *first* idea to pick up once that gate clears: it is a visible
win early ([`PLAN.md`](PLAN.md) §6 names the risk of phases 0–2 delivering
nothing a player can see), and it tests the shared-source finding on real data
where errors are cheap.

### What already exists
- The sibling's `SAVE_IMPORT.md`, `tools/save_tool.py`, `tools/save_import.py`
  — reference, not vendored.
- The persistent character record is 164 bytes in both binaries
  ([`PLAN.md`](PLAN.md) §3).

### What is missing
- The PC save format itself — unexamined.
- Field-by-field confirmation of record layouts. **Do not assume they match:**
  the port widened the enemy name field 8→12 bytes
  ([`DAT_CONTAINER.md`](DAT_CONTAINER.md) §2), so layout drift is measured, not
  hypothetical. Character *names* are the obvious place to look first.

### First concrete step
Make a PC save, locate the 164-byte records in it by value, diff against the
sibling's documented PSX layout.

### Outcome
_open — tool exists; in-game load done 2026-09-19 (both converted PSX saves
load, play and re-save on PC, [`save-interchange.md`](save-interchange.md)
§4). Left: PC→PSX in a real PSX runtime, and the US save's facility names
(§4's open check)._

## I2 — Selectable localisations from original discs

**Ask (2026-09-18):** JP/EN/DE/FR/ZH selectable at runtime, reading assets from
player-supplied discs. **Kind:** game behaviour. **Feasibility:** LOW.
**Gated on:** phase 5.

Written up in [`STATUS.md`](STATUS.md) "A stated goal worth recording now" —
not restated here. _Remaining sections to fill._

**Partly built since (noted 2026-09-24):** English, from overlays built on
the player's machine out of their own US disc - dialogue, system pools, item
and ability names, the font, the title menu, the Config screen, menu verbs,
battle labels, default names (DIV-0005..0009, DIV-0013..0020;
[`dialogue-localisation.md`](dialogue-localisation.md)) - selected by
`BOF3X_LANG=en` (`en-US` since the tags; the bare code is retired, DIV-0005) or the launcher's Language box. The other languages, and a
runtime switch, are open.

**Widened into a delivery plan (2026-09-26):** [`ASSET_SOURCES.md`](ASSET_SOURCES.md)
treats this idea as the special case of a general one: build the game from
whatever copies the player owns, down to a single PSX disc once the code is
ours. It covers identity by per-file hash, recipes per build, one import step
into a canonical cache, and what a disc can and cannot supply. It also
proposes the rule that taken-over code never transcribes the exe's game
tables, audited in [`exe-table-audit.md`](exe-table-audit.md). Music is
split out as I23.

## I3 — Crude x86→C lifter as portability accelerator

**Ask (2026-09-18):** [`PLAN.md`](PLAN.md) §2 recommendation and phase 4.
**Kind:** engine. **Feasibility:** MEDIUM (was LOW; 2026-09-25). **Gated on:**
phase 3 platform layer; the task system ours on host coroutines; the renderer
thread's x87 control word measured.

Studied in [`lifter-feasibility.md`](lifter-feasibility.md) with a prototype,
`tools/lift/`. On a synthetic corpus written to imitate the game's shapes, the
prototype lifts every function to 64-bit-clean C. That C matches the original
bytes run in an emulator on every comparable round, and six negative controls
are refused. Lifting instructions is the easy part. What blocks a cutover is
what the docs already measured: the task system's raw `esp` swap, which lifted
C cannot express; the x87 model being exact only under `0x027F`; discovery of
~10,200 starts; and the imports.

### First concrete step

Run `lift_x86.py` over `BOF3.exe`'s entries on the owner's machine, output to
`analysis/` (never committed). Its refusal report is the measure of how far
"crude" is from the real binary (§7 there).

### Outcome
_(2026-10-21) closed by the owner: not needed - the takeover reached every
function, so there is nothing left for a lifter to accelerate. The prototype
and its study stay as a record._

## I4 — Stacktrace-driven work-queue harvester

**Ask (2026-09-18):** generalise the caller-finding technique
([`PLAN.md`](PLAN.md) §4, phase 2). **Kind:** tooling. **Feasibility:** LOW.
**Gated on:** phase 0 (needs code in-process). _To fill._

## I5 — Recover source file boundaries from global blocks

**Ask (2026-09-18):** cluster PC globals into per-translation-unit blocks
([`SHARED_SOURCE.md`](SHARED_SOURCE.md); [`PLAN.md`](PLAN.md) §3).
**Kind:** tooling. **Feasibility:** MEDIUM — unknown is whether block edges are
detectable without PSX-side anchors. _To fill._

**Outcome** _(2026-10-21)_: folded into [I44](#i44--the-data-image-as-typed-source-the-next-step-toward-reconstructed-source)
by the owner. With every function ours its use is the source's layout - which
of our files match Capcom's translation units - so it belongs to the typed
source's later steps, not to an idea of its own.

## I6 — Demo playback as determinism oracle

**Ask (2026-09-18):** [`prior-art/tr1x.md`](prior-art/tr1x.md).
**Kind:** tooling. **Feasibility:** MEDIUM.

**It exists (owner, 2026-09-19):** idle on the start screen and the game plays
through several areas with story text. Not FMV — on the PSX it ran on the
overlays and the normal area code, so it exercises the real engine. Not a full
attract mode: no recorded gameplay input is known, so expect it to police area
load, script, text and rendering rather than battle.

**First recording, 2026-09-19 ([`attract-mode.md`](attract-mode.md) §5):** the
sequence is exactly periodic — 5,522 logic frames, eight cycles of eight
identical to the frame — and `Rand` turns out to be deterministic by
construction (seed 1, no `srand`, no clock reachable from game logic). A
launch-to-launch comparison then **passed** the same day — four fresh launches
identical to the frame and to the `Rand` call, including one with our two
replaced functions active — and `tools/attract_run.py` + `attract_diff.py` are
the working harness. **State: built, as an external sampler.** Left: an
in-process logger, a richer state hash, and receipts.

**The unknown was determinism**, not existence: what drives the sequence
(script, timer table, recorded pad data), whether two runs produce the same
state, and whether anything in it reaches `Rand` `0x5B93D2` (CRT `rand()`, so
the seed matters). **First step:** find the idle timer on the title screen and
the area list it walks — the sibling's overlay roles may name the PSX side —
then log `LoadDatFile` indices across two idle runs from the injected DLL and
diff them. A replay oracle must run in a known configuration, or every ledgered
change reads as a failure ([`prior-art/tr1x.md`](prior-art/tr1x.md) §3).

## I7 — Replace MCI/VFW with a bundled video decoder

**Ask (2026-09-19):** stop playing FMV through Windows' MCI/VFW stack and decode
it in-process instead. **Kind:** platform. **Feasibility:** LOW.
**Gated on:** the renderer phase ([`PLAN.md`](PLAN.md) §5).

Costed in full in [`replacing-mci.md`](replacing-mci.md) — read that, not this.

### What already exists
The whole surface is one function, `Fmv_Play` `0x59E360`, with two call sites,
and it is **modal and blocking**: no frame-loop integration to design, and FMV
never composites with the game's renderer.

### What is missing
A decoder, pacing and A/V sync, and a licensing decision on the codec
([`LICENSING.md`](LICENSING.md) §4 — copyleft is disqualifying, H.264 patents
are a real cost).

### Why it is LOW and not scheduled
The compatibility argument is already spent: DIV-0001 fixed the one broken video
for the cost of one ffmpeg command. There is no higher-resolution source to
unlock — the assets are 640x480 and always were. What remains is dropping the
last OS multimedia dependency, and that is best done *with* the presentation
layer, because `Fmv_EnterFullscreen` `0x59E4F0` does an exclusive-fullscreen
`SetDisplayMode(640, 480, 16)` that renderer work has to remove anyway. Doing it
sooner means integrating twice.

### First concrete step
Answer [`replacing-mci.md`](replacing-mci.md) §7: does anything call `Fmv_Play`
with `fullscreen = 0`? A windowed path already existing would change the shape
of the work.

### Outcome
_(open when written) - overtaken 2026-09-23: the owner chose MCI into the
window over a bundled decoder (DIV-0035, [`window-modes.md`](window-modes.md)
§3); `Fmv_Play` `0x59E360` is ours and the exclusive mode-set is gone. The
idea stays on the list._

_Back 2026-11-07: the 64-bit build (the x64 round, PR #207) plays
`capcom.avi` through MCI with no picture, because Windows ships `iccvid.dll`
only for 32-bit processes (D407 in [`known-defects.md`](known-defects.md)).
The two movies are Cinepak and Microsoft Video 1, both small codecs with
public format descriptions and no patent cost; a decoder of ours for both,
drawing through our renderer, is the fix - and the first step is
[`replacing-mci.md`](replacing-mci.md) 3's contract, which still holds._

**Built 2026-11-07 as DIV-0205.** The 64-bit build (the x64 round) showed no
Capcom movie: Windows has no 64-bit Cinepak decompressor (D407),
which the "no re-encode can fix it" case above did not foresee. Not the
licensing table's codecs: the two shipped files are read as they are, by an
AVI reader, a Cinepak decoder and a Microsoft Video 1 decoder written from
the public descriptions (`src/video`), bit-exact against ffmpeg on every
frame of all three movies; the PCM stream through an SDL3 audio stream; the
frames into DIV-0035's rectangle by GDI, paced on the wall clock. The modal
loop, the skips and the pause kept their shape. [`replacing-mci.md`](replacing-mci.md)
"As built". The §6 argument stood until the width changed; the §7 questions
are answered there.

## I8 — Replace the DirectDraw / `IDirect3D3` presentation layer

**Ask (2026-09-19):** retire the port's 1998-vintage display path — DirectDraw
surfaces with a Direct3D immediate-mode device attached — for something a
current Windows actually supports. **Kind:** platform. **Feasibility:** LOW.
**Gated on:** [`PLAN.md`](PLAN.md) phase 3, which names the platform layer
("windowing, input, file I/O, DirectDraw replay") as the *first* decompilation
target precisely because it is the least game-specific.

### What already exists
The inventory, in [`media-stack-survey.md`](media-stack-survey.md) §1 and §4:
`DirectDrawCreate` + `IDirect3D3` / `IDirect3DDevice3` / `IDirect3DViewport3`,
identified from the error-string set (`Direct3D3 QueryInterface Error!`,
`Create ZBuffer Error!`, `Setup Texture Format Error!`, …). On Windows 11 this
is served by the `d3dim700.dll` compatibility shim.

**There are two independent DirectDraw users**, and only one of them is read:

- **FMV** — `Fmv_EnterFullscreen` `0x59E4F0` creates its *own* DirectDraw object
  and does an exclusive-fullscreen `SetDisplayMode(640, 480, 16)`. Fully
  disassembled ([`replacing-mci.md`](replacing-mci.md) §2).
- **The game's renderer** — surfaces, flipping chain, z-buffer, texture format
  negotiation. **Not yet read at all.** This is the actual subject of this idea
  and its size is unknown.

### What is missing
A measurement of the second one. Nothing here should be costed until the
renderer's DirectDraw usage has been disassembled the way the FMV path now has
been — the FMV path was small and self-contained, and it would be a mistake to
assume the renderer is.

### Why it is LOW and not urgent
**The game launches, reaches the start screens, and plays the intro level on
this machine** (owner, 2026-09-19). So the legacy display path *works* today,
including the exclusive-fullscreen mode-set, and this is not a compatibility
emergency. It is a known-fragile foundation on a deprecated shim, with the
defects already named in [`STATUS.md`](STATUS.md) step 0 (fullscreen fallback,
resolution handling) sitting on top of it — a thing to replace deliberately,
during phase 3, not to rush.

It is also the gate on several things people actually want: resolution
independence and finished widescreen are [`PLAN.md`](PLAN.md) phase 5 items that
cannot land while presentation is a 640x480-shaped DirectDraw blit.

### First concrete step
Disassemble the renderer's DirectDraw/Direct3D usage from the error strings'
xrefs, as was done for FMV, and write it up: which interfaces, which surface
formats, where the mode-set lives, whether the fullscreen fallback is in this
code. Output: a `kebab-case.md` note and symbols. That is a read-only
investigation, it needs no phase, and it converts this entry from a guess into
an estimate.

### Outcome
_(open when written) - built 2026-09-23: Direct3D 11 behind DirectX 6's
objects, no exclusive display mode (DIV-0031,
[`render-backend.md`](render-backend.md), [`display-setup.md`](display-setup.md))._

## I9 — Integer-scale the picture and extend the view into the remainder

**Ask (owner, 2026-09-19):** instead of stretching the picture to the display,
scale it by the largest whole multiple that fits (320 → 640 → 960 → …) and use
the leftover screen area to **show more of the scene** rather than stretching
or letterboxing. **Kind:** game behaviour (the visible field changes), on top
of platform work. **Feasibility:** LOW. **Gated on:** I8 / [`PLAN.md`](PLAN.md)
phase 3 for the scaling half; the field-and-camera code being ours for the
extension half.

### The rule, stated precisely
For a display of W x H: `k = floor(min(W / 320, H / 240))`, and the logical
view becomes `(W / k) x (H / k)` — never smaller than 320x240, every logical
pixel exactly `k x k` physical pixels. Examples: 1920x1080 → k = 4, logical
480x270; 3440x1440 → k = 6, logical 573x240; 2560x1440 → k = 6, 426x240. The
view grows by at most one scale step in each axis, so the extension is modest on
16:9 and large only on ultrawide.

This assumes the game's logical picture is 320x240, as on the PlayStation.

**2026-10-13, the ultrawide round:** the owner chose fixed presets over the
`W / k` rule - 426 x 240 (16:9) and 560 x 240 (21:9, 120 columns a side; 573
would have fitted 3440 x 1440): [`ultrawide-frame.md`](ultrawide-frame.md),
DIV-0041 amended.

**Observed 2026-09-19 (owner's side-by-side screenshots, same room and same
save prompt, sibling recomp at 3x nearest vs the port's 640x480 window; not
committed — game imagery). Visual evidence, not yet a code read:**

- **Same framing.** Both show the same extent of the room, so the logical view
  is still 320x240; the port maps it 2x onto 640x480.
- **It is a real 640x480 render, not a doubled 320x240 image.** Polygon edges
  (floor boundary, the window's light shaft) are clean at 640 resolution with
  no 2x2 stair-stepping.
- **Textures are magnified with a smoothing filter.** The plank grain, the
  bedding and the character sprite are soft where the PSX picture is blocky —
  the look of bilinear texture filtering on the Direct3D device, applied to
  the unchanged low-resolution PSX art. This is the "something odd about the
  artwork": sharp geometry edges around blurred texels, and filtered sprite
  edges against their transparent key. Which filter, and whether it is set per
  primitive, needs the renderer read (I8's first step).
- **Text is native 640x480.** Hanzi strokes are one physical pixel wide, i.e.
  half a logical pixel, and the window frame is a thin redrawn border rather
  than the PSX's textured one. The port has a separate high-resolution text
  and window path. `TextOutA` is *not* it: its single call site is in
  `0x5A66B0`, fed by a once-a-second frame-count `sprintf` in WinMain's loop —
  a debug FPS counter.

Consequence for this idea, and it is good news: the renderer already
transforms logical coordinates by a scale factor into a hardware-rasterised
target. **Scaling by `k` can mean rasterising at `k` times, not blitting a
finished 640x480 image** — crisp edges at any multiple, with the texture
filter becoming a choice (nearest for the PSX look, bilinear for the port's).
The text path needs its own answer at `k` > 2: its glyphs are authored for
exactly 2x.

### What already exists
- **What "stretching" is today.** In fullscreen the port sets a 640x480 display
  mode and the monitor or GPU scales it — the stretch is not the game's code,
  and neither is its filtering. In a window it is fixed at 640x480 with no
  scaling at all. So the artefacts are uneven pixel duplication from a
  non-integer display scale (1440 / 480 = 3 is clean; 1080 / 480 = 2.25 is
  not), which is what integer scaling cures. If the complaint is true
  *tearing* — a horizontal split during motion — that is vsync on the flip
  (`0x5A66B0`, unread) and a separate, smaller fix.
- **Evidence the view can be widened.** `bof3ext` ships partial widescreen as
  patches to "hardcoded draw-range floats" (its `docs/architecture.md`, module
  `:widescreen`; cited, not copied — `CLAUDE.md` rule 5). So the limits are
  constants in the binary, and widening them mostly works. Its README also
  says the result is unfinished, which is the honest size of the second half.
- The port kept the PSX GPU packet model ([`PLAN.md`](PLAN.md) §3), so a wider
  view is a wider draw area and clip rectangle, not a new renderer.

### What is missing
Everything that assumes 320x240, none of it inventoried:

- **Culling and tile ranges** — what `bof3ext` patched. Field maps draw a fixed
  window of tiles; sprites are culled against the old screen edge.
- **Map edges.** Many areas are barely larger than one screen. Extending the
  view shows the void past the edge, so the extension must be capped to what
  the map has (there is no camera clamp to change,
  [`ultrawide-culls.md`](ultrawide-culls.md) 5; at 21:9 the census entered
  three areas narrower than the picture, 31, 90 and 53).
- **Staging that relies on the screen edge.** Actors waiting just off-screen
  for a cutscene entrance become visible; so do spawn and despawn pops.
- **Fixed-size full-screen art** — battle backgrounds, the title, fades and
  wipes, FMV. These cannot extend. They need a per-screen policy: centre with
  borders, or fall back to plain integer scale.
- **UI anchoring** — windows and the dialogue box are placed in absolute
  320x240 coordinates (`MsgBox_PlacementTable` `0x66AE10` is a table of them).
  Centre, or anchor to edges, case by case.
- **Battles** are a 3D scene with a fixed camera and may extend more cheaply
  than the 2D field — unknown.

### Why it splits in two
**Integer scaling alone is the cheap, safe half**: it is pure presentation,
changes nothing the game logic can observe, and falls out of I8 almost for free
(render to a 320x240 or 640x480 target, blit at `k`, centre, border). It still
gets a [`DIVERGENCE.md`](DIVERGENCE.md) entry — the picture a player sees
changes — but a one-line one, default-on, trivially reversible.

**View extension is the expensive half** and is real game-behaviour divergence:
it changes what the player can see, per area. It should be a separate toggle,
default off until the per-map problems above are handled, and it must be off
for any attract-mode oracle run (I6).

### First concrete step
Read-only, needs no phase: measure the logical resolution and find the limits.
(1) From `0x59EE50` (the per-frame draw call in WinMain's loop) and
`0x59EA70` (the image upload, [`asset-loading-path.md`](asset-loading-path.md)
§2), establish whether packets are drawn at 320x240 and doubled, or at 640x480.
(2) Locate the draw-range constants `bof3ext` patches, independently — search
`.rdata` for the floats and integers 320 / 240 / 160 / 120 and xref them — and
list which functions own them. Output: a note sizing the second half honestly.

### Outcome
_(open when written) - integer scaling built 2026-09-23 (DIV-0036, then
DIV-0042: `k` follows the resizable window); the extension built as a fixed
426 x 240 picture under `BOF3X_WIDE=1` (DIV-0041, a survey build,
[`widescreen.md`](widescreen.md)) rather than this entry's `W / k` rule._

## I10 — Uses for the call-trace data

**Ask (2026-09-19):** owner, after [`call-trace.md`](call-trace.md) produced
per-function counts, call edges and a per-frame call hash identical across
launches: what can be done with it? **Kind:** tooling. Ranked by value.

1. **Regression check for takeovers.** Run the frame hash original-vs-ours: a
   faithful reimplementation makes the same calls into still-original code, in
   the same order. Catches a wrong loop count or early-out that leaves `Rand`,
   message and area intact, at the frame it happens. Wrinkle: a return address
   inside our DLL differs from the original's, so callers inside an owned
   function must be mapped to that function's identity.
   **State:** passed 2026-09-19 for all ten owned functions —
   [`call-trace.md`](call-trace.md) §7. Negative control fails as it should.
2. **Takeover work queue (I4 proper).** The reached functions are the ones
   testable today. Order leaves-first by call edges, weight by call count. The
   never-reached remainder is the honest "cannot verify yet" set. **State:** built 2026-09-19,
   `calltrace.py queue` — call-trace §9.
3. **Logic/presentation seam for I8.** The speed-dependent functions plus
   everything called only from them are a measured first cut of the
   presentation layer; the edges from logic into that set are the interface a
   replacement renderer implements. One query over `callcounts.tsv`. **State:** measured
   2026-09-19, seven functions — call-trace §6.
4. **Subsystem map.** Cluster by first-call frame and caller (the area-load
   burst, the message-box group, per-task callees) and cross-check against the
   source-file boundaries of [`SHARED_SOURCE.md`](SHARED_SOURCE.md) — evidence
   for I5 from a second direction.
5. **Name-transfer features.** Call frequency and edge shape ("once per frame",
   "8 per frame beside `Rand`") as matcher features; if the sibling can trace
   its PSX attract run the same way, a third transfer technique. **Unknown:**
   what tracing the sibling has.
6. **Two reads the data points at.** (First one done 2026-09-19: frame
   skipping, call-trace §6.) What gates `0x461FC0`'s image upload
   (call-trace §6 — it sits in front of the `Gfx_LoadImage` takeover), and the
   four hottest unnamed functions `0x5A7BF0`, `0x5A8380`, `0x5B3760`,
   `0x5A8340` — what they are is unread; do not guess.
7. **Scripted input.** The in-process frame counter makes input on an exact
   logic frame possible: title menu, save load, a battle — coverage past the
   attract sequence's 18%. Biggest item. How the game takes input and what the
   first scripted path should be: ask the owner, do not assume.

**Suggested order:** 1, then the `0x461FC0` read, then 2.

## I11 — In-process crash reporter

**Ask (2026-09-19):** owner, after the first crash seen in play
([`known-defects.md`](known-defects.md) D4): "we should probably get a crash
detection / logging tool". **Kind:** tooling. **Feasibility:** HIGH — the
call tracer already installs a vectored exception handler in the game
(`src/hook/calltrace.cpp`); this is the same mechanism pointed at faults.

**What it would do:** on an unhandled access violation (or any fatal
exception) write to `bof3x.log`: exception code and address, the faulting
address resolved to a `symbols.toml` name or nearest function entry, all
registers, a stack scan for return addresses inside `BOF3.exe` and
`bof3x.dll`, the logic frame, the area word, which functions were ours in this
run, and the last few files opened; then write a minidump next to the log
(`MiniDumpWriteDump`). A companion `tools/crash_report.py` to read a dump
offline — D4 was diagnosed with exactly such a throwaway script.

**Constraints:** the handler runs on whatever stack faulted, possibly a 16 KB
task stack, possibly a corrupted one: static buffers, no allocation, and the
dump written from a separate pre-created thread. Dumps are game-derived and
never committed (CLAUDE.md rule 1).

**Found along the way:** WER already leaves full dumps in
`%LOCALAPPDATA%\CrashDumps` on this machine, and the Application event log
has the fault offset — enough to diagnose D4 without any tool of ours.

## I12 — Let the game run while its window is not in front

**Built 2026-09-23 as DIV-0033** with the WinMain / WndProc takeover
([`window-modes.md`](window-modes.md)): on by default, the pads read zero
while the window is not in front, `BOF3X_BACKGROUND=0` or the launcher's box
restores the freeze; the debt clamp beside it is DIV-0034. The harness's
`attract_run.py --no-front` uses it. What is below is the ask and the
reading it was built from.

**Ask (2026-09-19):** owner, after an evening of attract-oracle and memory-dump
runs that each took the PC away for two to five minutes: "It would be nice if
the game ran without requiring being in focus … just to be able to do these
comparisons without blocking me from the pc." **Kind:** tooling first, a
player-facing option second. **Feasibility:** looks HIGH for windowed mode —
the mechanism is already read — but untried.

**What is known** ([`windowed-mode.md`](windowed-mode.md), "Focus loss"):
WinMain's loop does nothing at all while the app-active byte `0x6BC63B` is 0;
`WM_ACTIVATEAPP` clears it and pauses sound (`0x587C30`), sets it and resumes
(`0x587B90`). On return the missed time is replayed unrendered, because
nothing clamps the frame deadline's debt. `tools/attract_run.py` works around
all of it by holding the foreground for the whole run, which is why a run
eats the keyboard ([`HANDOFF.md`](HANDOFF.md), traps).

**What it would take:** a switch (an environment variable for tooling, later
perhaps a setting) under which deactivation does not clear the byte. Open
questions, each a reason this is a session and not a one-liner: whether
DirectInput's cooperative level lets the game read anything, or needs to,
while in the background — for an attract run it must read *nothing*, which is
the point; whether DirectDraw presents to an unfocused or covered window in
windowed mode, and what exclusive fullscreen does (probably: out of scope);
whether sound should keep playing; and whether `attract_run.py`, `mem_dump.py`
and the call tracer then agree with a focused run — the logic should, being
deterministic from launch, and the existing oracle is the test. It changes
behaviour, so it is a [`DIVERGENCE.md`](DIVERGENCE.md) entry when built, and
it sits next to the unclamped-debt fix that file's "Focus loss" section
already calls obviously wanted.

## I13 — Save states: snapshot the running game, restore it, in ours and in the original

**Ask (2026-09-19):** owner: "state saving … would be a big help when we've
finished getting all we can out of the attract mode. If we could find a way to
inject states into the original for comparison sake, even better, but even
just in our exe it would be helpful." **Kind:** tooling - the oracle for
everything the attract sequence cannot reach (stage 2 and 3 of the order of
work in [`STATUS.md`](STATUS.md): menus, the system text pool, combat).
**Feasibility:** untried; the reasoning below says MEDIUM, and that the
"original too" half is not much harder than the "ours" half.

**Why this game is a good candidate.** Nothing here is measured for this
purpose yet; each point is an existing finding read with a save state in mind.

- **It is one flat image at a fixed base** (`/FIXED`, no `.reloc`), and game
  state lives in its `.data`/`.bss`: the DAT arena, the VRAM shadow, the queues.
- **The coroutine stacks are in that image too.** The four tasks run on
  0x4000-byte stacks carved from a static arena ([`SCAFFOLDING.md`](SCAFFOLDING.md)
  §3, [`attract-mode.md`](attract-mode.md) §2), so a snapshot taken *between*
  logic frames, in WinMain's loop, captures every task's suspended stack as
  plain data, and needs no thread context at all - the main thread is at a
  known place with nothing of interest on its stack.
- **The port is deterministic from launch** and logic cannot reach a clock, so
  a restored state should replay identically - which is also the test that a
  restore was complete: restore twice, compare frame hashes.
- **Most of what is NOT plain memory is rebuilt on demand.** Direct3D textures
  are built lazily from the VRAM shadow and the texture cache can be emptied
  (`Gfx_InvalidateTextures` over the whole shadow); the converted palette rows
  are regenerated from the shadow (`Gfx_ConvertRow`). Both are ours now.

**The hard parts, as far as can be seen from here.**

- **The CRT heap.** Glyph data, sound banks, palette-row buffers and whatever
  else is `malloc`ed hold state, and `.data` holds pointers into them. Within
  one process a restore can copy the heap blocks back in place. Across
  processes the addresses move. The way through is probably to **own
  `Crt_malloc` / `Crt_free`** with an arena at a fixed address - then the heap
  is one more region to snapshot, and its addresses are the same in every
  launch.
- **Sound.** DirectSound buffers and the streaming MP3 decoder's position are
  outside the image. For a logic oracle they may not need restoring at all;
  for a state a person plays from, they do, or the music restarts.
- **Open files and the file layer's 16 slots** - ours already, so inspectable.
- **Anything in DirectInput or the window** - probably nothing that matters
  between frames.

**The original, for comparison.** The injected DLL is present in an
all-original run too (`BOF3X_ORIGINAL=*`), and a state loader is tooling in
the DLL, not a game function - so the same restore can run with every game
function Capcom's. The one catch is the heap: if stable addresses need our
allocator, then "original" means original except `malloc`, and that has to be
said wherever such a comparison is reported.

**First experiment, when this is picked up:** in one process, at the
between-frames point, copy `.data`/`.bss` and the heap blocks aside, run 300
frames recording the frame hash, copy everything back, run 300 again. Equal
hashes says the state is complete for logic; the first difference says what
was missed.

_(2026-10-17) staged as [`quicksave-round.md`](quicksave-round.md): the owner's F5 / F6 / F7 design, full snapshots with a save block in front; the all-original half left out._

**Outcome** _(2026-10-21)_: built 2026-10-19 as the quicksave round, merged
as PR #95 (DIV-0145..0147, D322): F6 / F7 save states and the F5 load menu;
its routes and proof in [`quicksave-routes.md`](quicksave-routes.md). Not
yet played by the owner;
the all-original half is not built.

## I14 — Compare what is drawn: display-list hash, texture hash, back-buffer hash

**Ask (2026-09-19):** owner, when the image path's takeovers reached functions
whose product is a Direct3D surface: "Could we hash screenshots, or compare
them some other way? That would allow us to compare specific frames (post
certain calls, or just at random) for any delta." **Kind:** tooling - an
oracle for rendering, and the regression check the text swap wants.
**Feasibility:** level 1 HIGH, levels 2-3 untried.

Three levels, cheapest and most deterministic first:

1. **The display list.** Each logic frame, game logic builds a PSX-style
   ordering table and packet pool (`Gfx_OtHeads`, `Gfx_PacketPools`,
   `Gfx_BeginFrame`). It is plain memory built by deterministic logic: hash it
   in-process at the frame boundary, next to - or inside - the call tracer's
   frame hash ([`call-trace.md`](call-trace.md) §6). It catches any change in
   *what* is drawn - which glyph, where, from which texture page and CLUT -
   and is indifferent to whether that frame was rendered, so the wall-clock
   problem does not reach it. OpenRCT2's lesson
   ([`prior-art/openrct2.md`](prior-art/openrct2.md) §2.3): compare the paint
   calls, not the pixels - a structured difference says what broke. It says
   nothing about the renderer itself. Needs the packet formats read far enough
   to walk a list (the draw `0x59EE50` is the reader).
2. **Textures.** After a cache entry is built or refreshed (`0x5A0080`,
   `0x5A0510`), lock the surface and hash its pixels. This is the check that
   lets those builders be taken over. Deterministic given the VRAM shadow, the
   CLUT row and the key - for one display pixel format.
3. **The final frame.** Hash the back buffer in-process, after the draw
   returns and before the flip `0x5A66B0` - not a screenshot from outside,
   which adds capture timing and the window manager. Rendering happens only on
   frames the wall clock allows ([`call-trace.md`](call-trace.md) §6), so two
   runs render different sets of frames: **key each hash by logic frame and
   compare the frames both runs rendered.** Whether DirectDraw / Direct3D
   output is bit-exact from run to run on one machine is unknown - an
   original-vs-original pair is the noise floor, as for every other check
   here. On a mismatch, write both frames and a difference image; the point of
   an image check is that a person can look. Perceptual hashes are the wrong
   tool: they exist to ignore small differences, and a glyph one pixel off is
   the difference being looked for.

"After certain calls, or at random" works at all three, the hook being
in-process; random frames have to be chosen by logic frame from a fixed seed,
so that both runs choose the same ones.

**What this grows into:** a VRAM-shadow snapshot plus one frame's display list
is this game's equivalent of an emulator's GPU dump - replayable through the
draw path alone, original and ours on the same input, no game logic, no focus,
no minutes of attract sequence. That is the test harness [I8](#i8--replace-the-directdraw--idirect3d3-presentation-layer)
needs, and a near relation of I13.

How other projects do it, beyond OpenRCT2, is from general knowledge and not
surveyed for [`prior-art/`](prior-art/): emulator CI that replays recorded GPU
command streams and hashes the frames (Dolphin's FifoCI, PCSX2's GS dumps),
and exact-hash sets of accepted images triaged by people (Skia Gold).

**Outcome** _(2026-10-21)_: overtaken, the owner: the A/B/C harness
([`abc-harness.md`](abc-harness.md)) and the state hash
([`state-hash.md`](state-hash.md)) do the comparing this was for.

## I15 — A look toggle: clean / sharp against soft / CRT-like

**Asked for by the owner, 2026-09-20**, after seeing what the port's bilinear
filter does to text. Two looks, switchable in game:

- **Clean**: point sampling (DIV-0012 already does it at launch,
  `BOF3X_FILTER=point`), exact 2x sprites (DIV-0010).
- **Soft**: the port's bilinear look - or better, something that is actually
  CRT-like (scanlines, a slight bloom) rather than merely blurred. That half
  is a post-process and belongs with the presentation layer's replacement
  (I8); under DirectDraw / `IDirect3D3` there is nowhere to put it.
  *Since 2026-09-23 there is: the Direct3D 11 backend (DIV-0031) carries two
  CRT looks, DIV-0037 and SatPixie DIV-0043, chosen in the launcher's Look
  box.*

What a LIVE toggle needs: the two `SetTextureStageState` calls made again on
the device at `[0x7CC350]` (vtable `+0xA0`, stage 0, states `0x10` / `0x11`,
value 1 or 2) - safe from the render thread between frames; `Gfx_BeginFrame`
is ours and is the obvious place. And a key: **the game's input path is
unread**, which the owner expects to come with a controller-mapping pass. F8
(windowed) shows the port does read function keys somewhere; that reader is
the place to start. *Since 2026-09-24 the input path is read and ours
([`controls.md`](controls.md) §1, DIV-0050), and our WndProc already takes
F1 for DIV-0048: what I15 still needs is only the live toggle key and the
two state calls.*

**Outcome** _(2026-10-21)_: sunset by the owner. The looks stay as built,
chosen in the launcher; the live toggle key is not wanted.


## I16 — Exact frame pacing: the deadline in a double

**Done 2026-09-24 as DIV-0047:** the deadline is base + frames x period in a
double, the period 1001 / 30 ms (29.97, the owner's choice); measured 29.971
a second, the per-frame call hash identical to the latest reference on all 10,319 frames.

**Ask (2026-09-21):** the owner, choosing DIV-0022 (the game's clock starts
with the game) as the short-term fix for [`known-defects.md`](known-defects.md)
D5, asked for the complete fix to be kept as a long-term idea.
**Kind:** platform   **Feasibility:** MEDIUM   **Gated on:** nobody - it
means owning part of WinMain's loop, which nothing does yet.

**What DIV-0022 leaves.** The frame deadline at `0x6BC628` is still a 32-bit
float. Counting from the game's start keeps it small, but not exact: each
frame's +33.334 ms rounds to the float's spacing, so one long session drifts
through bands - within 0.1 ms under 35 minutes, then 30.1, 29.85, 30.3 and
29.4 logic frames a second up to 9.3 hours, 31.25 (4% fast) from there to
6.2 days, then half speed, and past 12.4 days of one unbroken session no
drawing at all. The 2^32 wrap path (the float at `0x5C4214`) is unreachable
under DIV-0022 and was broken before it: near 2^32 the float's spacing is
512 ms.

**The fix.** Keep the deadline where its precision does not depend on its
size: a double, or 64-bit integer milliseconds (or `QueryPerformanceCounter`
ticks), advanced by exactly 33.334 ms - or a count of frames times the
period, which cannot drift at all. The four places in WinMain that touch it
are known ([`HANDOFF.md`](HANDOFF.md), the D5 item): the first deadline at
`0x4FCDB0`..`0x4FCDC4`, the render-or-skip compare at `0x4FCE24`..`0x4FCE3D`,
the spin at `0x4FCEBC`..`0x4FCEDC`, and the advance and wrap at
`0x4FCF0F`..`0x4FCF3A`. Either take over WinMain's loop, or re-aim those
four stretches at helpers of ours, keeping the float's slot unused.

**Decisions it brings, the owner's:** the rate - 33.334 ms (29.9994 a
second, what the code says) or the PlayStation's NTSC 29.97; and whether to
clamp the deadline's debt at the same time. That debt is the fast-forward
after focus loss ([`windowed-mode.md`](windowed-mode.md), I12, DIV-0004's
"not fixed by this"), and would be its own ledger entry.

**29.97 needs this first (checked 2026-09-21).** The frame period is the
double 33.334 at `0x5C4218`, read once (`0x4FCF15`, the advance), and the
first deadline's 33.34 at `0x5C4220` once (`0x4FCDBE`); nothing else in the
exe reads either, and logic counts frames, so changing the period breaks no
logic. But through the float deadline it changes almost nothing: simulating
the x87 sequence (float + double, stored as float) over 3,000 frames,
33.334 and 1001/30 (29.97) give 29.994 against 29.966 in the first four
minutes, and **the same rate** from about 20 minutes on (29.963, 30.075,
30.303, 29.412, 31.25 at 20 minutes, 1, 3, 6 and 12 hours) - the 0.033 ms
between them is below the float's spacing. With the deadline in a double
(or frames times the period) the rate is one constant. What else runs on
wall-clock time and would notice the 0.1%: the music (DirectSound, fed from
the spin by `0x587C70`) and the AVIs (their own clock) - both already
independent of the frame count. Whether an in-game play-time counter
assumes 30 frames a second is unread.

**Why not now:** DIV-0022 fixes what players meet (Windows' uptime, which
Fast Startup carries across shutdowns) with four bytes and no game code
touched; the rest needs a session of six-plus hours to show.

## I17 — Fast-forward: a shorter frame period while a key is held

**Done 2026-09-24 as DIV-0048:** F1 toggles the period halved (2x), the
deadline rebased at the change; a toggle rather than a hold, the owner's
2026-09-24 wording.

**Ask (2026-09-21):** the owner asked whether a 2x / 4x fast-forward is best
done by cutting the frame period, or whether that is a bad mechanism.
**Kind:** game behaviour (opt-in)   **Feasibility:** MEDIUM   **Gated on:**
an input reader for the key (the game's keyboard path is unread, as for
I15); exact rates want I16. *(Both met by 2026-09-24: our WndProc takes the
key, I16 is DIV-0047.)*

**The mechanism: yes, cut the period** - 16.667 ms for 2x, 8.333 ms for 4x.
Why it suits this game (read 2026-09-21, WinMain's loop):

- **Logic never sees it.** Logic counts frames and reads no clock, so a
  shorter period only changes how many logic frames run per second of wall
  time. Saves, the RNG, scripted events: identical to 1x. The oracle and the
  frame hash would not change.
- **The frame skip already exists.** When the loop is late for its deadline
  it runs the next logic frame without drawing - the same path the game takes
  catching up after focus loss. At 4x, when drawing cannot keep up, draws are
  skipped on their own. DIV-0004 drains the upload queue after unrendered
  frames. Seen working 2026-09-21: the D5 run at base 2^30 went at 91.7
  logic frames a second (DIV-0022's `analysis/attract/clk_1073741824*`).
- **Music keeps being fed.** The spin to the deadline starts with a call to
  `0x587C70`, the stream pump. A late frame still passes through it once,
  so it is serviced at every speed.
- **It can be one runtime write.** The step is `fadd qword [0x5C4218]` every
  frame, read from memory (the double 33.334, one reader; I16). Code of ours
  that runs once a logic frame (`Gfx_BeginFrame`) can poll the key and
  rewrite that double - no takeover of WinMain. After I16 the step is ours
  anyway.

**Caveats:**

- **Rounding.** The float deadline rounds 16.667 and 8.333 as it rounds
  33.334. Under DIV-0022 that is small for the first hours, e.g. 17 or 16 ms.
  With I16 it is exact.
- **Sound.** Effects fire per logic frame, so at 4x they come four times
  as often. Music and the AVIs keep their own clocks and do not speed up.
  Muting effects while fast-forwarding is an option to decide.
- **Menus.** Cursor repeat and the like are per frame, so they run fast too.
  Held-to-fast-forward mostly avoids it.
- **Unrendered frames at high rates.** DIV-0004 covers the upload queue.
  Anything else that assumes a draw per frame is unknown, but the refocus
  catch-up has exercised the same path for years.

**The alternative:** own the loop and run N logic steps per drawn frame.
Steadier draw cadence, but it needs the WinMain takeover I16 starts.
Revisit only if the skipped-draw cadence looks poor.

**First concrete step:** find the keyboard reader (or poll
`GetAsyncKeyState` from `Gfx_BeginFrame`), write the double on a held key,
and measure pace with `attract_run.py` as for DIV-0022. It gets its own
ledger entry.

## I18 — F12 before shipping: disable it, or make it a true quicksave

**Ask (2026-09-23):** the owner, having tried F12: "I kind of like the
function. for now, lets leave it in, but probably disable it / replace it
with a true quicksave before shipping".
**Kind:** game behaviour   **Feasibility:** HIGH to disable, MEDIUM to
replace   **Gated on:** I13 for the true quicksave.

**What F12 is** (`Save_QuickWrite` `0x5809C0`, [`save-files.md`](save-files.md)):
the PC port's hidden key for an ordinary save, written anywhere, always to
slot 0 (`BISLPS00.DAT`), with no confirmation. Tested by the owner: pressed
in a battle, the save loads in the field where the party stood, out of
combat - the save block has no battle state, so it doubles as an escape.
Overwrites slot 0 silently (and the input recorder's F12 shot writes one).

**Before shipping, one of:**

- **Disable it** - a line in our WndProc (`src/game/win_main.cpp`), a
  ledger entry.
- **A true quicksave** - F12 takes a snapshot of the running game and a
  second key restores it, battles and events included. That is I13's save
  state offered to players: memory regions plus the display and sound
  state, restored between logic frames. Its own slot, never the player's
  save files.

In between, cheaper steps if the owner wants them: refuse it in battle
and events, give it a slot of its own, draw "Save OK" on screen (it only
reaches the log since DIV-0032).

**Outcome** _(2026-10-17)_: closed by the owner - F12 stays as it is; the true quicksave is the quicksave round ([`quicksave-round.md`](quicksave-round.md)).

## I19 — Screen curvature for the SatPixie look

**Ask (2026-09-23):** the owner, on finding the SatPixie look (DIV-0043)
has no curvature knob: "Maybe later".
**Kind:** look   **Feasibility:** HIGH   **Gated on:** nothing.

SatPixie (Conkwer's fork) deliberately removed the newpixie preset's screen
curvature - "straight screen" is its headline feature - so our port
(`src/render/satpixie.cpp`) has none. The original newpixie Slang preset
(hunterk's adaptation, same MIT / public-domain terms) keeps it: a UV warp
before the picture pass samples, and a border fade with it. Adding it back
is one more parameter in `BOF3X_SATPIXIE` and a slider in the launcher's
Options dialog, defaulting to 0 (straight, as SatPixie ships), and a line
in DIV-0043's entry saying it is our addition to the preset. Not "accumulate
modulation", which is the phosphor persistence between frames.

## I20 — A Config row that opens the physical binding screen in game

**Deferred 2026-09-24** by the owner, at the end of the controls work
([`controls.md`](controls.md)): "a button in-game which would launch the
mapper would be nice, but leave it as a future idea for now." What exists
is the dual approach - the launcher's Controls dialog maps keys and pad
inputs to PlayStation buttons (DIV-0050, `bof3x.ini`), and the game's own
Config screen swaps PlayStation buttons between actions as the disc did
(its panel back to the PlayStation's one icon column, DIV-0051).

**The shape, when wanted** ([`controls.md`](controls.md) §4.3): a seventh
Config row - the row tables `0x653808` / `0x653810` hold eight with two
unused, the panel draw `0x461710` loops six and opens a `0x21` x `0x0D`
frame, the caption is pool message `0xBC + row` - opening a screen we draw
with the game's frame, small font and cursor: fourteen lines, a PlayStation
input each, a keyboard cell and a pad cell, the device of a press deciding
the cell, cells drawn as our own overlay through the backend so the glyph
table is not spent. Bindings write to the physical layer and take effect
the next frame, as `Pad_Read` reads the live table.

## I21 — Furigana over the Japanese script, drawn by our message box

**Ask (2026-09-24):** the sibling repo shipped `jp_furigana`, every kanji
word's reading in a row above it. Do the same here, using the PC's larger
glyphs to show each reading at the kana font's native 12 px.
**Kind:** game behaviour
**Feasibility:** MEDIUM   **Gated on:** the plain Japanese overlay (I2);
the owner's call to take it into its own branch, because it wants a lot of
playtesting.

### What already exists
- **Glyph size.** `Text_EmitGlyph` `0x516D50` (ours) takes the quad's width
  and height and always samples the whole 24 x 24 glyph (`symbols.toml`).
  A Japanese kana is its 12 px sheet cell doubled to 24 x 24, so on a
  6-unit quad it shows the original cell texel for texel at the base 2x
  output. Two kana fit over each 12-unit kanji. The sibling repo had to
  shrink native 12 px glyphs (6 px strokes, then its 8 x 8 kana font); here
  the reduction is exact.
- **Placement.** `MsgBox_Step` and `Text_DrawString` are ours, so a reading
  can be placed by our own code. No hook, no `<0d>..<0e>` span, no single
  global `P`, and no need for the PC's shrink draw `0x4987E0` (unread).
- **The script side.** In the sibling repo:
  - readings from SudachiPy plus 47 chosen ones (`names/readings.toml`);
  - the encoder `tools/build_ruby_script.py`;
  - the reflow rule, owner's call 2026-09-09: re-author breaks, and spend a
    page break rather than a fourth row (`docs/FURIGANA.md`).

  Readings are not proofread there yet.
- **A mechanism for extra glyphs (DIV-0057, built the same night).** Pair
  codes already make `Text_DrawString` emit more than one quad for one code,
  with the advance from the kind-4 table, and they came with a census of
  every text path (docs/dialogue-localisation.md section 9). A reading
  could be carried the same way: a code standing for its reading's glyphs,
  drawn small and lifted above the word. The census also shows which draws
  are not ours (the 8-unit `0x516E70`, the effect draw `0x4987E0`). Only
  `MsgBox_Step` and `Text_DrawString` matter for dialogue.

### What is missing
- The PC box's inner height: an annotated row needs 18 units against the
  newline's 12. Two annotated rows should fit where three plain ones do.
  Measure it off a capture.
- A way for the script to mark which kana sit over which word, which our
  `MsgBox_Step` reads.
- Long readings over one kanji (志 こころざし): overhang or a gap. Count them
  from the sibling repo's reading data.
- The look under bilinear against point filtering (DIV-0012).

### First concrete step
A capture of one Japanese message with a hand-placed reading row, from a
field save, to settle height and legibility before any script work.

### Outcome
**BUILT 2026-10-22** in the reading-row round
([`reading-row-round.md`](reading-row-round.md)), ledgered as DIV-0155: the
optional layer `ruby-furigana-ja-JP`, built on the player's machine by
`tools/ruby_build.py furigana` ([`reading-row-builder.md`](reading-row-builder.md))
into kind-18 side chunks, drawn by `MsgBox_Step` as two row pairs a page
([`reading-row.md`](reading-row.md) 2 and 3), F4 to hide the readings; the
readings ship as the first mod zip (DIV-0157, [`mods.md`](mods.md)). Owed:
the owner's play, and the readings' proofreading (known-defects D328; the
readings follow-on in [`HANDOFF.md`](HANDOFF.md)).

---
## I22 — Cut content: what the disc holds that play never shows

**Ask (2026-09-25):** the owner brought TCRF's page on the game (saved as a
PDF) and picked out the unused spells and skills, the unused songs and
narration, the unused text, the whelp's menu portrait, and Sunder's
animation on Mt. Myrneg, which ends before the player can reach it and
should loop.
**Kind:** game behaviour
**Feasibility:** MIXED - the skills are located (their rows and PC entries,
[`cut-content.md`](cut-content.md) §2) and go with the spell round; the
loop wants the area's code ours first; the music, narration and text are
unread on the PC.
**First step:** the owner reaches the menu as the whelp with an F12 save,
to see whether the portrait exists on the PC; the spell round reads the
engine-side rows 123 and 128 first, which TCRF says crash and freeze.


---
## I23 — Music: the PC's MP3s against the disc's sequences

**Decided 2026-10-08 (the owner): the disc's music is the default wherever a
disc is a source** - [`unified-data-plan.md`](unified-data-plan.md) section 6
has the numbers behind it. This idea's measurement is done; its engine work
is the plan's step 9.

**Ask (2026-09-26):** how different are the PC port's MP3s from the
PlayStation's own music data played back properly - would disc music feel
like restoring the original sound, or be much the same?
**Kind:** tooling (a measurement; what it decides is engine work)
**Feasibility:** HIGH for the comparison - every input is the owner's own
files and an emulator. **Gated on:** nobody, but it needs the game files, so
it runs on the owner's machine.

### What already exists
- The disc's music is sequenced (VH/VB + SEQ in 81 `BGM*.EMI`); the PC's 166
  MP3s are recordings of it, renumbered ([`DAT_CONTAINER.md`](DAT_CONTAINER.md)
  §5).
- The PC loops by rewinding the decoder to the file's start
  ([`asset-loading-path.md`](asset-loading-path.md) §1a).

### What is missing
- The track map (exe table beside `BGM\%03d`), the MP3s' encoding parameters,
  where each SEQ's loop point lives.

### First concrete step
[`bgm-comparison.md`](bgm-comparison.md) §3, steps 1-3: inventory both sides,
then the loop test on three tracks. That settles the likeliest audible
difference (intros replayed or lost on loop) in an afternoon.

### Outcome
_(2026-09-26) open; method written._
_(2026-10-04) **asked for first**: the owner wants to hear the MP3s against
the sequences before the MP3 decoder's fate is decided
([`platform-layers-plan.md`](platform-layers-plan.md) section 5); the first
step there is a listening set, a few tracks rendered both ways, side by
side. Still unrun._
## I24 — The scenario round: the chapter banks wave by wave

**Ask (2026-09-26):** the owner, after the chapter tables were walked
([`scenario-roots.md`](scenario-roots.md)): take the scenario banks over
"in a wave-by-wave approach like we're doing with the magic calls", and for
now document the plan and list it here.
**Kind:** engine
**Feasibility:** HIGH   **Gated on:** nobody - the function list is a
script's output; the live check per chapter wants a recipe save the owner
records, which can follow the fuzz rather than precede it.

### What already exists
- The list: 638 functions from the three chapter-indexed tables (`0x662C80`
  vtables, `0x660B84` / `0x660BD4` call tables), 17 already ours, in one
  band `0x537F20..0x56C080` in chapter order; `tools/scenario_roots.py`
  reproduces it and names every engine function the banks call (232).
- The pattern: the spell round's whole-overlay groups, its shared harness
  (`magic_harness`, [`magic_harness.md`](magic_harness.md)), its per-group
  docs and controls; chapter 16 already taken over the same way
  ([`field-modes.md`](field-modes.md)) as the template for a chapter's
  state machine.
- The catalogue's reason for ranking the banks last - discovery needing
  saves - is gone (scenario-roots §6).

### What is missing
- A harness for the three call shapes (vtable slot, call-table entry, state
  handler) over one frame of scenario state, from `magic_harness`.
- Names for the 20 vtables and the call and state tables in `symbols.toml`.
- One small chapter read whole to fix the harness's state table.

### First concrete step
Read SC0 (chapter 0, 23 functions at `0x537F20..0x539A30`) to its last
instruction and list the state it reads and the engine functions it calls;
then the harness, proved on SC0. The plan, groups and waves:
[`takeover-queue-scenario.md`](takeover-queue-scenario.md).

### Outcome
_(2026-09-26) open; planned, not scheduled._
_(2026-09-28) built: round ten's waves one to three took every chapter bank, the shared helpers, the call tables' block and the engine callees through `scenario_harness` ([`takeover-queue-round10.md`](takeover-queue-round10.md) §4, §7, §10); the live check per chapter is the owner's._

## I25 — The area round: the area overlays enumerated from their tables

**Ask (2026-09-26):** the owner: take the area overlays over "in a
programmatic manner instead of by singleton discovery - similar to how
we're doing magic captures and plan to do scenario capture"; then, after
the measurement, write the plan up on that shape with the effect-kind and
field-core code on rounds of their own, and a clean tool as the first step.
**Kind:** engine
**Feasibility:** HIGH   **Gated on:** nobody - the roots are seven tables
and the areas' data blocks, all in the exe; the live check per world wants a
recorded walk the owner makes after the fuzz.

### What already exists
- The measurement: a scratch re-aim of `tools/scenario_roots.py` at the
  area descriptor table `0x667590` and six more tables reaches 1,133 of the
  1,457 starts in the band `0x401000..0x430000`, and the per-area blocks
  come out in area order (1 of 161 out of order), so the block rule of
  `magic_rows.py` applies ([`takeover-queue-areas.md`](takeover-queue-areas.md) §1).
- The pattern: the spell round's whole-overlay groups and shared harness,
  the scenario plan's call shapes; DA's world-map areas and `Area29_*` /
  `Area33_*` already taken the singleton way.
- Ground truth per root: the sibling's `names/area_records.toml`, 728
  pairs.

### What is missing
- `tools/area_rows.py`, the clean tool (the scratch copy is not in the
  repo and splits the data blocks approximately).
- Names for the two unnamed engine tables `0x662CE8` and `0x662F28` and the
  cell hook `0x56E670`.
- An `area_harness` for the six call shapes over one field frame.

### First concrete step
Write `tools/area_rows.py` and let its report replace the plan's numbers;
then the harness, proved on a world 0 area the attract cycle enters. The
plan, groups and waves: [`takeover-queue-areas.md`](takeover-queue-areas.md).
The effect-kind (`0x460000..0x48FFFF`, through `EffectKind18_States`) and
field-core (`0x500000..0x52FFFF`, through the tables at `0x65E000..`)
functions the catalogue labels "Area overlays" are **not** this round's;
each is a round of its own with the same walker.

### Outcome
_(2026-09-26) open; planned, not scheduled._
_(2026-09-28) built: round ten's six waves took every area overlay of worlds 0..4 through `area_harness` and `tools/area_rows.py` ([`takeover-queue-round10.md`](takeover-queue-round10.md) §4..§19); the live check per area is the owner's, the world-map body shared once is [`round-10-cleanup.md`](round-10-cleanup.md) item 1._

## I26 — The boss round: the BOSS overlays enumerated from the engine's three root sets

**Ask (2026-09-28):** the owner: after the scenario and area takeovers the
boss scripts are the next biggest target - stage them "like we did area",
for round eleven; check the sibling for what it knows about the bosses
(it has met three or four more than this project has) to validate the
shape and the entry points; one fight is within reach of a recipe save,
the whole sweep is not.
**Kind:** engine
**Feasibility:** HIGH   **Gated on:** the area round finishing (round ten's
remaining waves); the live check per fight wants a recipe save the owner
records after the fuzz.

### What already exists
- The tool, `tools/boss_rows.py` ([`boss-rows.md`](boss-rows.md)): the
  three root sets (`Boss_SetupTable` `0x656954` by the event-battle byte,
  `BossKind_Table` `0x64B088` by the enemy's kind, the effect dispatchers'
  stack slots) reach all 541 functions of the band `0x437A00..0x441000`;
  525 to take in 123 units (55 set-ups, 61 kinds, 7 effect tasks) plus 20
  shared helpers; the set-ups' address order is the sibling's file order.
- The engine side: every caller of the roots and of the three hooks
  `0x904B64..6C` is ours (BG, round 7, `EnemyRunAll`, `BattleTask_RunAll`).
- Ground truth on the sibling: `docs/loader_records/BOSS.md` (the same
  56-entry table, entered by one `jalr`; 55 of 55 entries inside their
  file's section), `names/boss_records.toml` (id to file), twelve BOSS
  images resident across its sessions; no function inside a BOSS overlay
  named.

### What is missing
- Names for the two tables, the kind-3 dispatcher `0x4357D0` and the hooks;
  the `EnemyOp_StepsB..F` tables re-attributed to kinds 1 and 2.
- A `boss_harness` for the eight call shapes over one battle frame.
- Recipe saves before each fight (the owner's, after the fuzz).

### First concrete step
Name the tables (BH's), write the harness from `magic_harness`, prove it on
BH and BSA; then wave one (BH, BSA..BSE, 278 functions) and wave two
(BSF..BSJ, 247). The plan, groups and waves:
[`takeover-queue-bosses.md`](takeover-queue-bosses.md).

### Outcome
_(2026-09-28) open; planned and cut, not scheduled - after the area round._

## I29 — Button prompts drawn from the bindings in force

**Ask (2026-10-03, the owner, on the fishing banner):** the US disc's banner
names cross / triangle / square where the port's names circle / cross /
triangle. The owner's reading: the US release has different default bindings
from the Japanese and Chinese ones, so neither set of icons is wrong - each
shows its own defaults. Long term, a prompt should show the button the
action is bound to now (`docs/controls.md`, the launcher's key and pad
tables), whatever the language.

### What it needs
- The prompts that name buttons, listed: the fishing banner (DIV-0069), the
  world map's HUD, the config screen, the battle's hints.
- For each, which action the icon stands for, and the icon set (DIV-0051).

### Outcome
_(2026-10-03) open. Until then DIV-0069 keeps the port's icons, by the owner's word._

_(2026-10-17) built for the PlayStation shapes by the button unification round
([`button-unification-round.md`](button-unification-round.md)): one table, `σ`,
from the save's Config (DIV-0133); the starting Config by source (DIV-0134);
the world map's legend (DIV-0135), the fishing banner (DIV-0136), the dock
(DIV-0137), the item lists' corner (DIV-0138), the hard-coded tests (DIV-0139)
and the dialogue (DIV-0140). Keyboard key names and other pads' letters are
left for a later round (that doc 6)._
## I30 — Machine-readable docs: Open Knowledge Format frontmatter and a generated wiki

**Ask (2026-10-04):** the owner: Google is validating a spec for curated
knowledge as Markdown with YAML frontmatter
([Open Knowledge Format](https://github.com/GoogleCloudPlatform/open-knowledge-format),
OKF, v0.2, Apache-2.0). Could `docs/` adopt it, so the documentation indexes
itself and is published automatically as a human-readable wiki?
**Kind:** docs / tooling
**Feasibility:** HIGH   **Gated on:** nobody for the format; the owner's
choice to revisit once the spec is hardened or tested outside Google.

### What already exists
- `docs/` is an OKF bundle in everything but syntax. Measured 2026-10-04
  (`grep`/`awk` over `docs/**/*.md`): 279 documents, 2,927 inter-document
  Markdown links, 278 of 279 opening with a `**Status:**` line that carries
  a verification date (the exception is `README.md`, the index itself). The
  spec's `status` and `verified.at` are that line, unparsed; its link graph
  and backlinks are those links, uncomputed.
- The evidence rule and the three evidence tiers ([`README.md`](README.md))
  are the spec's trust tiers, applied per claim instead of per document.
- The spec's `index.md` is the hand-maintained 300-line table at the top of
  [`README.md`](README.md), the part of `docs/` most prone to going stale.
- The spec's "Attested Computation" (a computation, an executor that returns
  a receipt, a deterministic attester) is the shape every takeover doc's
  headline already takes: the harness command, the round count, the
  mismatch count. Noted as a fit, not proposed - see "What is missing".
- `tools/ledger_check.py` already parses `docs/` structurally in CI
  (`.github/workflows/checks.yml`) and is the natural home for a conformance
  check.
- The spec itself is small: `type` is the only mandatory frontmatter key;
  `title`, `tags`, `sources`, `generated`, `verified`, `status`
  (`draft|stable|deprecated`), `stale_after`, reserved `index.md`/`log.md`
  per directory; consumers must tolerate unknown `type` values, unknown
  keys and broken links. Apache-2.0 is compatible with
  [`LICENSING.md`](LICENSING.md); nothing would be vendored in any case -
  only field names are adopted.

### What is missing
- Frontmatter on 279 files. Mechanical: `type` derives from the naming
  rule (SCREAMING_CASE = subsystem, `area_`/`battle_`/`boss_`/`bsim_` =
  takeover group, kebab-case = investigation, `prior-art/` = prior art);
  `status` and `verified.at` derive from the Status line. Our vocabulary
  (`IN PROGRESS`, `MEASURED`, `SUPERSEDED (by X)`) is wider than the spec's
  three values; the spec permits extra values, so keep ours and map
  `STABLE`→`stable`, `DRAFT`→`draft`, `SUPERSEDED`→`deprecated` only in the
  renderer.
- A rule that the human-readable Status line and the frontmatter agree,
  enforced by `ledger_check.py`. Agents read the Status line; it stays.
- The wiki. OKF ships no renderer - its reference consumer is a Cytoscape
  graph viewer - so the wiki is ours: a generator in `tools/` emitting
  `index.md` per directory and a backlinks section per page, published by
  a workflow (MkDocs reads frontmatter natively and needs no code; a
  static-HTML emitter of a few hundred lines avoids the dependency).
- A rule-1 gate: publishing `docs/` makes it public-facing. The generator
  refuses to publish if a scan finds extracted game data in any page.
- Not proposed: per-claim `sources` footnotes across 1.3 million words of
  existing prose, or Attested Computation entries for the harnesses. Both
  fit; neither pays for itself retroactively. New documents may adopt them.

### Risk
The spec is v0.2 and self-described as proof of concept (17 open issues,
2026-10-04), with one breaking rename already between v0.1 and v0.2
(`timestamp`→`generated`). Exposure is five field names; a rename is a
`sed`. Frontmatter itself is standard Markdown practice whatever happens
to OKF.

### First concrete step
One session: a script that adds frontmatter to every document from its
filename and Status line, and a `ledger_check.py` check that the two agree.
No behaviour, no divergence. The wiki is a second step and waits on the
first.

### Outcome
_(2026-10-04) open; parked by the owner until the spec is hardened or
validated outside Google. Revisit then._

## I31 — The platform layers and the cutover

**Ask (2026-10-04, the owner, during round fourteen):** is there a plan to
take over the executable, runtime, decoder and renderer layers once the
game's own code is ours? There was not; make one.
**Kind:** engine / platform
**Feasibility:** MIXED - the read pass, the small layers and the runtime
boundary HIGH; the decoder MEDIUM, its shape waiting on I23; our own
executable MEDIUM, and a goal: the first of the phase 4 / 5 work (the owner,
2026-10-04).
**Gated on:** round fourteen's end; the decoder on I23 - the owner wants to
hear the MP3s against the disc's sequences before any replacement is chosen
(2026-10-04). Our own executable is not gated on a decision: the owner made
it the first goal, as the route to builds from the player's disc or PC game
and 64-bit builds ([`platform-layers-plan.md`](platform-layers-plan.md)
section 5).

### What already exists
The presentation layer, WinMain, the input path and `Fmv_Play` are ours; the
catalog counts 533 starts left in those layers; the tracer can prove that no
code of Capcom's runs.

### What is missing
A read of the 86 starts that are neither runtime nor decoder (some are game
code filed by address range), the list of runtime entry points the game
calls, a decoder behind the music seam, a loader that maps the player's data
sections into a process of ours.

### First concrete step
[`platform-layers-plan.md`](platform-layers-plan.md) section 4, step 1.

### Outcome
_(2026-10-04) planned, not scheduled._

## I32 — The PSP release's game-logic changes, as a config toggle

**Ask (2026-10-04, the owner, while shaping the asset cache):** "I do think
there were some game logic changes in the PSP version of the game" -
investigate, and offer them as a toggleable config option.
**Kind:** game behaviour
**Feasibility:** UNKNOWN - the premise is the owner's recollection and is not
measured. Nothing in `docs/` records a PSP logic change yet.
**Gated on:** nobody for the measurement; the toggle on what it finds.

### What already exists
- Both PSP discs are held and catalogued: `psp-jp` and `psp-eu`
  ([`fixtures.toml`](../fixtures.toml)).
- The PSP's code is readable: `PSP_GAME/SYSDIR/BOOT.BIN` is a plain MIPS ELF,
  a native port and not a PS1 image under an emulator
  ([`display-overhaul.md`](display-overhaul.md)). It has been read once
  already, for the widened view ([`psp-widescreen.md`](psp-widescreen.md)).
- Its data is PSX-format EMIs, and one section is known byte-identical to
  `psx-jp`'s (`fixtures.toml`, `psp-jp`). So the section-by-section diff that
  [`ASSET_SOURCES.md`](ASSET_SOURCES.md) section 8 schedules for phase 4
  takes PSP pairs as well as PSX ones, with the same tool.
- The sibling's PSX name corpus, to pair PSP functions with their PSX
  originals.

### Leads: what players report (none of it measured here)

The owner, 2026-10-04: the PSP release is remembered as a graphical step down
from the PSX - compromises made for copyright reasons (the Balio and Sunder
fight) and the widescreen crop - with a few quality-of-life changes and bug
fixes that people liked. The owner wants to know how extensive the changes
were, catalogued as our own investigation meets them.

The list below is a fan wiki's, paraphrased, read 2026-10-04:
<https://bof.fandom.com/wiki/Breath_of_Fire_III#PS1/PSP_version_differences>.
The wiki cites no sources for it. Every row is a **lead**: a claim to confirm
or refute against the discs, not a fact about either release. "Where" is a
guess at where the difference would live, to be corrected by the measurement.

**Behaviour - the candidates for a toggle:**

| # | Claim | Where it would live | Status |
|---|---|---|---|
| P1 | Angel Tower's block-puzzle room: one passage is narrower, and random battles can no longer be used there to skip the puzzle | the area's map and encounter data | **explained, and a switch** (2026-12-31, [`angel-tower-ledge.md`](angel-tower-ledge.md) 11, 12; DIV-0278): the maps are the same on every release; on the US and European PlayStation discs a fight writes the decompressor's state over the corridor's row of the placement map. The PSP and the PC have no such write |
| P2 | The Desert: a random encounter no longer turns Ryu to a random heading | field code, or the area's script | unmeasured |
| P3 | The item duplication glitch no longer works | menu / inventory code | unmeasured; whether the PC port has the glitch is also unmeasured |
| P4 | The Holy Mantle suppresses encounters better while walking straight, and a turn after a long walk brings one on | the encounter-step code | **refuted** (2026-10-06, [`psp-stallion.md`](psp-stallion.md)): the Mantle's record and every code path that reads it identical on PSX and both PSPs; the PSP's one encounter-path change (the render-load guard removed) applies to every encounter and the PC never trips it |
| P5 | The Factory's electric room runs slow throughout, which makes its lever sequence easier | unknown: a performance effect or a deliberate change, the wiki does not know either | unmeasured |

**Content - data changes, the "copyright" set:**

| # | Claim | Where it would live | Status |
|---|---|---|---|
| P6 | Stallion (Balio and Sunder fused) is recoloured, brown and blue | the boss's palette, an image section | **confirmed, palettes only** (2026-10-06, [`psp-stallion.md`](psp-stallion.md)): two 16-entry rows in areas 67 and 166 (a pale ramp with red accents to a brown ramp with blue-grey), plus the three palette-swapped variants in 166; sprite pixels, the enemy table, the AI rows and the BOSS024 module identical. A toggle: a palette layer from the player's PSP disc, about a day; an option, not a default |
| P7 | Stallion's signature attack is renamed | the ability name table | **confirmed for the English PSP** (2026-10-06, [`psp-stallion.md`](psp-stallion.md)): ability 115's name in the EU executable's table, numbers unchanged; the PC's name lives in the table the English overlay already rewrites (DIV-0008) - hours on P6's layer |
| P8 | One frame of Ryu's ascension animation, which showed another publisher's character, is removed | an effect's image or frame table | candidate rows found, not rendered (2026-10-06, [`region-diff.md`](region-diff.md)) |
| P9 | One character's name is respelled (Hachio) | text | **confirmed** (2026-10-06, [`region-diff.md`](region-diff.md)) |
| P10 | Some music tracks differ slightly in instrumentation | the sequence or sound-bank data, or the PSP's player | half settled (2026-10-06, [`region-diff.md`](region-diff.md)): every sample body is the PSX's, re-encoded; instrument and sequence data not compared (A's music investigation reads them) |

**Presentation and platform - recorded for the count, not for a toggle:**

| # | Claim | Status |
|---|---|---|
| P11 | 16:9 display | **measured**: [`psp-widescreen.md`](psp-widescreen.md) |
| P12 | A light bilinear filter over the sprites | unmeasured; ours is already a choice (`BOF3X_FILTER`) |
| P13 | A new title logo | candidate rows found, not rendered (2026-10-06, [`region-diff.md`](region-diff.md)) |
| P14 | The fishing minigame offered from the title screen, and shareable to a second PSP | candidate rows found, not rendered (2026-10-06, [`region-diff.md`](region-diff.md)) |
| P15 | Memory-card wording changed to the PSP's storage | candidate rows found, not rendered (2026-10-06, [`region-diff.md`](region-diff.md)) |
| P16 | Longer loads before battles from UMD; slowdown before attacks early in a session | platform behaviour, not ours to reproduce |
| P17 | *(found by the code diff, not in the players' list or the fan wiki's)* Myria's item: the PSP sets her first item word (the one a drop rolls and Steal takes) to accessory 0x17, "Ivory Charm"; both PSX discs (US, JP) hold consumable 0x17, "Napalm" (item word 0x0017, class 1 on both). The index is kept and only the category changes, so a slip in the PSX data is a plausible reading (a guess) | **confirmed** (2026-10-12, [`psp-battle-changes.md`](psp-battle-changes.md), [`psp-code-diff-battle.md`](psp-code-diff-battle.md) C2): a toggle, `psp=myria-item` (DIV-0108), on by default only under a PSP base (the owner) |
| P18 | *(found by the code diff)* The Beyd-Zig duel (chapter 6, area 92, event battle 0x1B) does not end on a loss unless the party was caught helping | **confirmed in code** (2026-10-12, C1): a toggle, `psp=duel-loss` (DIV-0108), on by default only under a PSP base; whether it is a repair, and whether a lost duel can stall, is for the owner's play |
| P19 | *(found by the code diff)* A PSP-only mode, entered from a five-way title menu, with 22 hooks, 19 of them in the fishing area (AREA030) | **found in code, not identified** (2026-10-12, [`psp-code-diff-field-1.md`](psp-code-diff-field-1.md), [`psp-code-diff-field-2.md`](psp-code-diff-field-2.md)): likely P14 (the owner: "probably fishing"), left for the owner |

Rows are added here as the investigation finds changes nobody listed, and a
row's status changes only with the measurement cited. The count of rows that
end "confirmed" is the answer to "how extensive".

Some leads may have a head start, each to be checked before it is relied on.
P6 and P7 concern a fight this project has a recorded route into (the
`balioAndSunder_2` recipe), if that route reaches the fused form. P2, P3 and
P4 are in field, menu and encounter code, much of which is taken over on the
PC side; where the function is ours, the PSP's has a named counterpart to be
read against.

### What is missing
- The measurement itself, in two halves. **Data:** `psp-jp` against `psx-jp`
  and `psp-eu` against the Western PSX discs, every difference sorted into
  text, layout or logic (tables, scripts, enemy stats). **Code:** the PSP ELF
  against the PSX code, function by function; widescreen and platform changes
  set aside, what is left is the list.
- For each change found: what it does, and whether it reads as a fix, a
  rebalance or a platform accommodation. The owner decides which are offered.
- The toggle. A data change is a layer in the asset cache, chosen like a
  language layer (`ASSET_SOURCES.md` section 3). A code change is a branch in
  our code under one option, in the launcher and as a `BOF3X_` variable.

### The rules it touches
- Rule 6: the PSP release is a third answer to "what it was", beside the PSX
  disc and the PC port. The finding records it as such; it does not replace
  either.
- Rule 2: an option the player turns on is not a divergence, but the ledger
  records that the option exists. A PSP behaviour made the *default* is a
  [`DIVERGENCE.md`](DIVERGENCE.md) entry.
- Rule 1: a data change must come from the player's own PSP disc through the
  importer. A patch that carries the changed bytes is shipping data.

### First concrete step
Add the two PSP pairs to the phase 4 region diff. If the data shows nothing,
the code diff is the second step and the larger one.

### Outcome
_(2026-10-04) open; sixteen leads listed, one measured (P11), none of the
behaviour or content rows confirmed._
_(2026-10-06) the data half measured ([`region-diff.md`](region-diff.md)):
P9 confirmed, P6 consistent, P8 / P13 / P14 / P15 candidates found, P1 data
in 11 areas, P7 only in the PSP's executable, P10 half (samples identical).
The PSP's data carries JP's code byte for byte and PSP-EU is PSP-JP plus a
language layer; changes nobody listed: 653 texture tiles blanked and 301
redrawn, 53 palette changes, the shoulder-button labels, an empty battle
message filled, 11 map-data changes. The code half (P1..P5) is the next
step, and the renders that would settle P6 / P8 / P13._
_(2026-10-06, evening) P6 and P7 confirmed and P4 refuted by reading the
PSP executables ([`psp-stallion.md`](psp-stallion.md)); the boss module
and the encounter paths are identical compiles of the PSX's. Unlisted:
three other ability renames, four item renames, one consumable flag bit
(consumable 87) in the EU executable. The region diff's one collision fix
is DIV-0080._
_(2026-11-23) the toggle, as a launcher preset: "PSP - as the PSP version"
(`preset=psp`; [`launcher-settings.md`](launcher-settings.md) 3.3,
[`ledger-fields-round.md`](ledger-fields-round.md) section 5). It turns off
the entries whose `Toward:` names a release and not `psp` (after the
`Toward:` audit of the same day), sets the 16:9 picture, and sets the three
suites and the music to the PSP's side where the install has the PSP's
sources. It carries only what is measured: the behaviour leads P1, P2, P3
and P5 stay unmeasured, and the preset does not claim them._

## I33 — Productisation: from our own executable to a finished product

**Ask (2026-10-04, the owner):** is there anything else to consider once we
have our own exe, and what steps lead to a more finished product? The list
below is the answer given, recorded at the owner's word.
**Kind:** engine / product
**Feasibility:** MIXED - each piece is ordinary work; none is measured or
planned in detail yet. The three under "Early" are decisions, not builds.
**Gated on:** the cutover ([`platform-layers-plan.md`](platform-layers-plan.md),
I31) for most of it; the owner for the three early decisions.

This entry is an index of pieces, each of which becomes its own entry or
plan when it is taken up. It leaves out what already has an entry: the crash
reporter (I11), save states (I13), fast-forward (I17), frame pacing (I16),
button prompts (I29), the video decoder (I7) and the music question (I23).

### What our own executable makes possible
- **A portable platform layer.** Once no code of Capcom's runs, window, input,
  audio output and timing can sit on a portable library in place of Win32.
  SDL is the usual choice and is zlib-licensed, so [`LICENSING.md`](LICENSING.md)
  section 4 is not touched. It brings Linux, macOS and handhelds, and
  controller hotplug and rumble. The platform plan already names 64 bits;
  this is the same step taken further.
- **Mods as cache layers.** [`ASSET_SOURCES.md`](ASSET_SOURCES.md) section 3
  lays the cache out as a base and language layers. A mod is one more layer
  over the base, with a load order: art, retranslation, rebalance. Nothing is
  built for it; the cache format must only not rule it out. The launcher's
  Mods tab is kept for it (the owner, 2026-10-15: side-loaded DAT and EMI
  files - custom pixel art, scenario; [`launcher-settings.md`](launcher-settings.md) 2a).
- **Hardened loaders.** The original loaders trusted their own files. Ours
  read what a player or a mod supplies, so the asset and save parsers want
  bounds checks and a fuzzing pass.

### What makes it a product
- **Presets from the ledger.** Each [`DIVERGENCE.md`](DIVERGENCE.md) entry is
  a described behaviour change. Tagged by kind (fix, enhancement, option),
  the entries become presets a player picks in one choice: the PC port as it
  was, the PSX behaviour, the PSP's changes (I32), ours as recommended.
- **Settings in the game.** One config file and an in-game options screen;
  the launcher optional; the `BOF3X_` variables kept as developer overrides.
  I20 is one row of this.
- **First-run import.** The importer's face: point at a folder or an image,
  see which build was recognised and what is missing, and a plain refusal
  for an unknown build (`ASSET_SOURCES.md` section 1).
- **Saves.** In the user's profile, not beside the executable; a versioned
  format a later release can migrate; the original PC and PSX saves still
  imported (I1).
- **Accessibility.** Text speed, full remapping, hold or toggle. Each is a
  ledgered option.

### What makes it releasable
- **A release gate.** The state-hash references and the recorded routes
  become the test a build passes before release. They need game data, so
  they run on the owner's machine or a private runner, never in public CI
  (rule 1).
- **Release engineering.** Version numbers, signed Windows binaries, symbols
  kept for the crash reporter, a changelog generated from the ledger.
- **A commercial-readiness audit.** The tracer's proof that no code of
  Capcom's executes, [`exe-table-audit.md`](exe-table-audit.md) closed, an
  inventory of third-party licences, and the provenance record
  (`LICENSING.md` section 6) in a form that can be handed over.

### Early: three decisions of shape, cheap now
1. **Tag the ledger's entries by kind.** A column or a field, checked by
   `tools/ledger_check.py`. Retrofitting it after a hundred more entries is
   the expensive way.
2. **Note mod layers in the cache design**, before the cache format is fixed.
3. **Choose the portable platform library**, before more platform code is
   written against Win32 in the platform plan's steps.

### First concrete step
The owner's word on the three early decisions. The first needs only a
vocabulary for the kinds.

### Outcome
_(2026-10-04) open; recorded, nothing decided or scheduled._
_(2026-10-27) early decision 1 staged as a round at the owner's word:
[`ledger-fields-round.md`](ledger-fields-round.md) - the tier is already the
kind; the round adds the fields a preset needs and measures which switches a
player's build can reach._
_(2026-10-28) early decision 1 built and merged_ (PRs #162 and #164,
[`ledger-fields-round.md`](ledger-fields-round.md)): six machine-read fields on
every entry, the player's switch `BOF3X_OFF`, the registry and four presets.

## I34 — The name entry back: the community's renamer, and naming at New Game

**Ask (2026-10-05, the owner):** take the name screen from the PlayStation
game so it is at least available; the port removed it.
**Kind:** gameplay / localisation
**Feasibility:** HIGH for the community's renamer (the port kept every caller
and both commit paths; only the grid's draw, its legend and its input step are
gone), MEDIUM for New Game (the port left no call to re-arm).
**Gated on:** the localisation rework of phases 4 and 5 - the owner's word,
2026-10-05: it may change the structure of the font files, and the grid's
glyphs, the encoding per language and the font all follow from it.

[`name-entry-restoration.md`](name-entry-restoration.md) is the research: the
PlayStation routine's two copies (COMMU02 and START.EMI), each function's
arguments, state cells and control flow, what survives in `BOF3.exe`, and what
the sibling has. Two pieces, in the owner's order:

- **The community's renamer.** Until it is built the entry ends unanswered
  (DIV-0075, 2026-10-05), where the port's never left its step.
- **Naming at New Game, as an uplift** with the same work: the PlayStation asks
  for the hero's name before the game starts and the port goes straight in
  (DIV-0020's "Original behaviour").

### Outcome
_(2026-10-05) open; researched, deferred to the localisation rework._
_(2026-11-12) staged as a round at the owner's word:_ [`new-game-round.md`](new-game-round.md) -
both pieces, the options screen back in the New Game sequence with them, the grid from the chosen
language's disc (the Chinese skips the name screen), names of five, on by default with switches.
Nothing built.
_(2026-11-14) built on the branch `new-game/round`, merged as PR #247 on 2026-11-15:_ the name screen at New Game
(DIV-0231 `NewGameNameEntry`), the options screen there in every language, the original Chinese
included (DIV-0232 `NewGameOptions`), the renamer on the grid (DIV-0233 `CommuNameGrid`; DIV-0075
holds where it does not run), with D18's fix (DIV-0234), the tiled frame's (DIV-0235) and the
disc's art in two places (DIV-0236). Names of four kana under `ja-JP` (call 5). Owed: the state-hash
proof on a quiet machine and the owner's play ([`owner-review.md`](owner-review.md)).
_(2026-11-15) merged as PR #247,_ after the state-hash proof of 2026-11-14 ([`new-game-round.md`](new-game-round.md) 4g).
Owed: the owner's play.

## I35 — The music host suite on the owner's machine

**Ask (2026-10-09, the owner):** make `tools/bgm/host` (`spu_tests`,
`seq_tests`, `synth_render`) build and run locally, so the SPU model and the
sequencer can be checked here without a cloud session - after PR #46, not in it.
**Kind:** tooling
**Feasibility:** HIGH. The code is plain C++17 and CMake; what stops it on
Windows is that both test programs check the model's aborts by `fork`ing a
child and reading its exit, and the render check (`synth_check.py`) looks for
the Mednafen renders under `/workspace/scratch`. The step-9 session ran the
suite on a POSIX host only ([`music-seq-engine.md`](music-seq-engine.md)
section 6).
**First step:** replace the `fork` in the abort checks with a re-exec of the
test binary itself with an argument naming the one case to run (`CreateProcess`
on Windows, `posix_spawn` elsewhere, or CTest's `WILL_FAIL`), build with the
`cmake-clang-v1` toolchain's `clang++` under `~/.local/share/retcomm`, and give
`synth_check.py` a `--renders` argument for the owner's render directory.
**Gated on:** nothing.

### Outcome
_(2026-10-10) built on `catchup/music-tooling`:_ the aborts are checked in a
child by `tools/bgm/host/abort_check.h` - `fork` on POSIX, the test binary
re-run with `--abort-case N` on Windows (std::abort's exit status 3, the
runtime's message box and error report off in the child); `spu_tests` and
`seq_tests` pass under the `cmake-clang-v1` `clang++` (431,706 and 28 checks,
`tools/bgm/host/README.md`), and `synth_render` and `synth_check.py
--renders` run against the owner's renders in `analysis/bgm/renders`
([`music-open-ends.md`](music-open-ends.md)). CI builds and runs the two test
programs on Linux (`.github/workflows/checks.yml`).

## I36 — Our own ATRAC3plus decoder for the PSP's sounds

**Ask (2026-10-10):** the owner asked what a decoder for the PSP's sound files
would entail, then filed it as a low-priority idea for later. Today a PSP-only
import decodes them with the player's own ffmpeg ([`psp-only-build.md`](psp-only-build.md)
sections 2.1.1 and 8, `tools/at3.py`).
**Kind:** platform
**Feasibility:** MEDIUM. The format is unpublished; the practical source is
FFmpeg's LGPL decoder, which cannot be vendored ([`LICENSING.md`](LICENSING.md)
section 4, CLAUDE.md rule 5).   **Gated on:** the owner (priority, and the
tables question below).

### What already exists
- The 892 files' format measured: RIFF `WAVE_FORMAT_EXTENSIBLE`, ATRAC3plus,
  44.1 kHz, 744-byte frames (128 kbit/s), stereo except `WHISTLE`, the `fact`
  chunk's encoder delay 2048 (`psp-only-build.md` 2.1.1).
- `recipes/psp.snd.toml`: every clip's onset, so a decoder slots in where
  ffmpeg is called (`at3.decode`).
- An oracle for every sample: the player's ffmpeg on the same 892 files, and
  the PSX disc's XA as a second, independent one.

### What it would take (estimates, not measured)
- **The parts:** frame and channel-unit parsing; Huffman-coded spectra over
  many codebooks with noise filling and power compensation; tonal-component
  synthesis; gain control; per-band inverse MDCT; the 16-band synthesis
  filter bank. About 3-5 k lines of C++, much of it numeric tables.
- **Two stages, clean room:** one agent reads FFmpeg's decoder and writes a
  prose specification with no code (2-3 days); another implements from it
  alone (3-5 days); verification against ffmpeg within 1 LSB on all 892 files,
  unattended (1-2 days). Roughly 1.5-2 weeks.
- **Where:** C++ in `src/audio/` beside the sequencer, so the engine could
  decode at run time and drop the import step for effects. Pure Python would be
  slow and might need numpy on the player's machine.
- **The jingles stay an issue:** the PC plays them as MP3s, so without ffmpeg
  they would need an MP3 encoder (LAME is LGPL too) or an engine change so that
  kind 0 plays PCM.
- **For the owner:** whether the format's tables, numeric facts about Sony's
  format, may be taken from an LGPL source. The patents (ATRAC3plus about
  2002) are probably expired, which is unverified.

### First concrete step
A feature survey of the 892 files: which block types, tonal components and
codebooks they actually use. They are one bitrate and channel layout, so it
may drop whole parts of the decoder and firm up the estimate.

### Outcome
_(2026-10-10) open, low priority (the owner). The player's own ffmpeg stays the
route until this is picked up._

## I37 — Grow the field's tile ring for wide mode as the PSP did

**Ask (2026-10-12):** the owner, on WS's survey: "I'm interested in growing the
ring, let's place it as an idea for later". The PSP widened the field's tile
ring from 28 x 56 to 33 x 58 cells; our wide mode lowers the inset instead
(DIV-0041).
**Kind:** display
**Feasibility:** MEDIUM - 23 sites, about half a week
([`psp-widescreen-placements.md`](psp-widescreen-placements.md) sections 5 and 6.1).

**Measured for 21:9 (2026-10-13, [`ultrawide-culls.md`](ultrawide-culls.md)
section 3):** the field camera (distance 0) needs no ring growth at 120
columns - DIV-0041's inset rule reaches inset 0. Scenes at `Camera_Distance`
above about 2,200 (three areas, effect kind 0x8D) and off-axis yaws over low
ground do (known-defects D292). 32 columns cover every persistent distance our
source writes; the PSP's 33 x 58 covers all but kind 0x8D's first frames.
`Sprite_UpdateScreen`'s layer test `0..0x36` sets the off-screen flag the
logic reads: a grown ring keeps it, or ledgers it. The round's RG group (this
idea, built) waits on the owner, after the far-camera scenes are seen.

### Outcome
_(2026-10-12) open, for later (the owner)._
_(2026-10-15) scheduled: the owner, "build I37 now" - the RG group, without
waiting for a far-camera picture (D292)._
_(2026-10-21) found not built (no PR from #62 on touches it); staged as RG in
[`wide-ring-round.md`](wide-ring-round.md)._
_(2026-10-21) **built** (group RG, [`wide-ring.md`](wide-ring.md)): the PSP's
33 x 58 at 16:9 and 21:9 as Capcom's ring plus a draw-only rim, Capcom's
28 x 56 at 4:3; DIV-0041 amended 2026-10-21; D292 narrowed to kind 0x8D's
first frames. On `wide-ring/round`; the owner's play owed._

## I38 — Draw the two edge sweeps mapped onto the wide picture

**Ask (2026-10-14, from the ultrawide round, [`wide-staging.md`](wide-staging.md)
section 8):** two effects sweep across the picture and end their state at a
screen-x bound: `EffectKind0D` (`0x465F30` / `0x466050`; slides in from x 390
by 30 a frame to 160, holds, slides out to -70, where the record goes idle)
and `Area172_EffectA5Grow` (`0x428240`; a shade's edge grows to 400, then the
script goes on). In the wide picture they start or vanish inside the bands
([`ultrawide-culls.md`](ultrawide-culls.md) rows 14 and 15). Moving their bounds
would change when the record idles or the script goes on - logic.
**Kind:** display
**Feasibility:** HIGH - keep the logic's x and draw it mapped: `[160, 390]`
onto `[160, 390 + c]` and `[-70, 160]` onto `[-70 - c, 160]` (the same for the
shade), so each starts and ends past the edge in the original's frames. Needs
a draw hook in `Sprite_QueueOverlay`'s path. A built version is a DIV-0041
amendment.

### Outcome
_(2026-10-14) open: the owner's call (leave, or the mapping)._
_(2026-10-15) scheduled: the owner chose the mapping (logic's x kept, the draw
mapped; a DIV-0041 amendment when built)._
_(2026-10-21) found not built; staged as SW in
[`wide-ring-round.md`](wide-ring-round.md)._
_(2026-10-21) **built** (group SW, [`wide-sweeps.md`](wide-sweeps.md)): the
logic's x kept, the draw mapped; DIV-0041 amended 2026-10-21; the shade's
right-anchored map and the faster slide accepted off the sheets. On
`wide-ring/round`; the owner's play owed._

## I39 — Shade the element icons by how weak the enemy is

**Ask (2026-10-15, the owner, on the Identify panel's element icons, PR #63):** "There's maybe an argument to be
made for some kind of bright -> dark scaling based on how weak they are, but
for now going with the original brightness settings sounds correct."
`Identify_DrawElements` reads one resistance byte per element (`+0xBF..0xC4`)
and draws shade 0x80 at 1 or less (holy: 3 or less), else 0x30; a scale
would map the byte's range onto the shade instead.
**Kind:** display
**Feasibility:** HIGH - one function (`src/game/magic_s12.cpp`); what the
byte's values mean across enemies wants reading first.

### Outcome
_(2026-10-15) open: the original's two levels kept for now (the owner)._

## I40 — Port the importer to C++ inside the launcher

**Ask (2026-10-15):** the owner, deciding the alpha release: bundle the
official embeddable Python with the importer now, and port the importer to
C++ later, so a release is the launcher and the engine alone.
**Kind:** platform
**Feasibility:** MEDIUM   **Gated on:** the owner (priority); nothing technical

### What already exists
- The contract the launcher calls ([`install-sources.md`](install-sources.md)
  section 4: `identify --json`, `sources`, `setup --json-progress`); a C++
  importer behind the same calls changes nothing on the Sources page.
- Readers already in C++ that the import needs at run time: the DAT
  container walk and the cache manifest (`src/common/cache_manifest.cpp`),
  the sequencer's SEQ / VAB reading (`src/audio/`).
- Every importer output is hashed against a committed recipe or fixture
  (`recipes/*.toml`, `fixtures/*.tsv`), so a port is checked file by file
  against the Python one on the owner's discs, unattended.

### What is missing
- The Python side reached by `setup`: 25 files of `tools/` (measured by
  `tools/make_release.py`, 17,898 lines on 2026-10-15), of which the large parts are
  `loc_build.py` (the language layers), `exe_tables.py` / `exe_twins.py`
  (`base/exe/`), `seq.py` / `ppms.py`, `xa.py` / `at3.py`, `type1.py`, the
  transforms, and numpy's use in `at3.py`, Pillow's in the font work.
- capstone is imported by `exe_tables.py`; whether `build` needs it at all
  is unmeasured.

### First concrete step
Measure which functions of those 25 files a `setup` actually runs (a
coverage trace over the three setups in `install-sources.md` section 6), so
the port's size is counted, not estimated.

### Outcome
_(2026-10-15) open: the alpha bundles Python (`tools/make_release.py`)._

## I41 — Read CHD and CSO images as sources

**Ask (2026-10-15):** from the Sources page work: players commonly keep
PlayStation discs as `.chd` (MAME's compressed hunks) and PSP discs as
`.cso`; today `identify` refuses both with a sentence telling the player to
convert them back ([`install-sources.md`](install-sources.md) section 4).
**Kind:** tooling
**Feasibility:** MEDIUM   **Gated on:** the licensing check below

### What already exists
- `tools/psx_disc.py` reads any sector-addressed image through one
  `sector(lba)` method; a reader that yields raw 2,352-byte sectors (CHD) or
  2,048-byte blocks (CSO) slots in behind it.
- CSO is a block index plus zlib (or LZ4 for ZSO) blocks: a few dozen lines
  with the standard library.

### What is missing
- CHD v5 for CD-ROMs: hunks compressed with zlib, LZMA, FLAC (audio tracks)
  and Huffman, a CD-specific codec wrapper (`cdzl` / `cdlz` / `cdfl`) and the
  subcode / ECC rebuild. Python has zlib and lzma; FLAC would need our own
  decoder or a library - libchdr is BSD-3, readable; whether to vendor it is
  the owner's call ([`LICENSING.md`](LICENSING.md) section 4).
- Measured identity: a CHD's raw sectors must hash file by file to the
  catalogued tree, as a `.bin` does - to be proved on a CHD made from a held
  disc.

### First concrete step
Make a CHD of the US disc with `chdman createcd`, list the codecs its hunks
use, and decide whether the build's needs (the data track's sectors, XA
included) avoid FLAC entirely.

### Outcome
_(2026-10-15) open._

_(2026-12-14) The CHD half is built, at the owner's ask ("we should make sure they also work for the game's install path"): `tools/chd.py`, written from the format with the standard library, no library vendored. The first step's question is answered by measurement: no data track of the three PlayStation CHDs held uses FLAC, so FLAC is refused with a sentence and not decoded. Seven CHDs, one of each held disc release, give the plain image's sha256 and the plain image's install ([`install-sources.md`](install-sources.md) 4.3). Open: CSO. Zstandard for the Windows release, whose bundled Python 3.13 has none: the owner chose the pinned `zstandard` wheel the same day ("go ahead and add the wheel"), and it is in `make_release.py` `WHEELS`._

---

## I42 — Make the install faster

**Ask (2026-10-15):** the owner, testing the Sources page by building from
some sources and then adding more: worth looking for ways to speed the
install up, for later.
**Kind:** tooling
**Feasibility:** MEDIUM   **Gated on:** nothing; the first step is a measurement

### What is measured
- A setup takes **171 to 249 s** on this machine
  ([`install-sources.md`](install-sources.md) section 6): the US `.cue` alone
  243 s, the PC folder with the US `.cue` 177 s, the PSP-JP `.iso` 249 s; a
  second run over an existing install is barely faster (227, 171, 238 s).
- **ffmpeg looks like most of it:** the same PSP-JP `.iso` with no ffmpeg on
  the PATH took **22 s** against 249 s with it - the movie and the PSP's
  ATRAC3plus audio skipped. The first place to look.
- **Every add rebuilds the whole install from every listed source**
  (section 5): a new `cache.new` and `game.new`, swapped in at the end. Adding
  a third disc to a two-disc install redoes the first two. A `.zip` source is
  unpacked again each time.
- Identifying a source is not the slow part: 16-21 s for an image's first
  read, 1-3 s once it is in the file cache; a `.zip` by its member's hash in
  under 4 s.
- Not measured: how a setup's time splits between the base build, each
  language layer, the movie's conversion (ffmpeg), the PSP's audio
  (ATRAC3plus by ffmpeg), the copy into `game\` and the swap.

**The owner's read (2026-10-15):** rebuilding only what a new source adds is
the biggest win - an install needs one intro movie, one copy of the
PlayStation's music, one copy of most `DAT` files. The log agrees: one
setup already builds each of those once (a three-source setup,
`psx-us` + `psx-eu-en` + `psp-eu`: `base/exe from psx-us`, a language layer
for each disc, `base/fmv converting LOGO/CAPCOM30.STR from psx-us ... (about
two minutes)`), but **the next add builds all of it again**, though a disc
added after the base changes none of it. So the work is to keep the base -
movie, music, the base's `DAT` files - across setups, and build only the new
source's own layers.

### What could make it faster
- **Measure first.** Time each step of `setup` in `setup.log` (it already
  logs the steps), for a disc-only, a PC + disc and a PSP-only install.
- **Rebuild only what changed** (the owner's pick). The cache is a base and layers
  ([`ASSET_SOURCES.md`](ASSET_SOURCES.md) section 3). A new source that only
  adds a language, or the PSP's extras, needs only its own layer built and
  installed, not the base again - if the cache can say which layers came from
  which sources.
- **Convert once.** ffmpeg's output - the movie, the PSP's audio - kept
  per source (keyed by the source's hash) and reused by every later setup,
  and the conversions run side by side rather than one after another.
- **Keep what does not change.** The unpacked `.zip`, the PC folder's copy
  when the PC source is unchanged.
- **Run independent work at once.** Each language layer is built on its own
  (`tools/loc_build.py`), and ffmpeg's conversions are separate processes.
- Whatever changes, keep the swap: the old install stays working until the
  new one is complete.

### Outcome
_(2026-10-15) steps 1 and "rebuild only what changed" built_
(`install/folder-scan`, [`install-sources.md`](install-sources.md) section 5,
"Timings and reuse"): `setup.log` times every step; a setup reuses the
previous cache's movie, PSX sound effects and language layers whenever their
inputs and the code are unchanged. Adding a fourth disc (France) to a
three-disc install: 89 s where a fresh build of the four is 372 s, and the two installs are
identical file for file. Left: the PSP's
own conversions (its movie and ATRAC3plus audio, for a PSP-only install) are
not reused yet; adding a PSP disc after the PlayStation ones changes one base
chunk, so the language layers are rebuilt then (a finer key - only the base
chunks `loc_build` reads - would keep them); the zips are still unpacked each
time (about a second each).

## I43 — Settle every gap of a disc-built exe image

**Ask (2026-10-16):** the owner, after the forest sprite below: the exe image
a disc-only install builds should not leave Capcom's values out - an open item
to look at every one of them, not wait for play to trip over the next.
**Kind:** tooling / engine
**Feasibility:** HIGH   **Gated on:** nothing; the first step is a tooling change and a regeneration

### What already exists
- A disc-built image of `.data` (`tools/exe_tables.py`,
  [`exe-import-engine.md`](exe-import-engine.md)) classes every byte it cannot
  take from a disc (`recipes/exe-gaps.tsv`, generated by `exe_tables.py gaps`).
  Only the `gap` class is a real difference: the PC has a value there and the
  image leaves zero (`BOF3X_EXEIMAGE_STRICT=1` refuses such an image; the
  default logs each range and plays on). `language`, `widen`, `unread`, `own`
  and `keys` differ from the PC's file by design, and `own` / `keys` equal it
  after the engine's fills.
- For the EU disc on `main` (2026-10-16, before the batch `fix/psx-only-1016`), `gap` is 188 ranges, 2,561 bytes: `game-value` 148 / 1,581,
  `disc-unplaced` 26 / 830, `port-relaid` 9 / 99, `language-zero` 5 / 51. The
  other six disc builds are of the same order.
- Until now the only record was a trap in [`HANDOFF.md`](HANDOFF.md) ("a
  disc-only route that behaves oddly may be one of them"). Two gaps were fixed
  because the attract happened to reach them (the field button map, the
  story-flag seed; DIV-0101).

### The case that opened it (measured 2026-10-16)
The owner, on a PSX-only install: the child's field sprite in the forest after
the mine (area 9, the `whelpBoss` route, frames about 4,530..6,870) is drawn
in pieces and displaced up and to the right. Runs under
`C:\Users\kerok\abv\runs\` (gone with the root on 2026-10-21), each `whelpBoss`, frame 4710's sprite region
scored against the PC install's (pixels differing by more than 40):

| Run | What | Score |
|---|---|---|
| `wbpsx` | PSX-EU disc alone | 5,190 |
| `wbplpc` | the same, with the PC's eight `PL` arenas and `START` | 5,190 |
| `wbpcexe` | the PSX data with the PC cache's exe image | 0 |
| `wbh1` / `wbh4` / `wbh5` | the PSX image with the PC's bytes in `gap` + `unread` / `gap` / `unread` only | 0 / 0 / 5,190 |
| `bis0`..`bis8` | a bisection over the 282 differing `gap` sub-ranges (eight halvings, then the one range alone) | 0 |

Every `AREA009` chunk is byte-identical between the two caches. The range is
`0x669868..0x669883` (27 bytes, `game-value`, labelled
`Field_MoveSpeeds+0x78` but not part of that six-byte table), alone enough to
fix the frame (score 0). It is the record lists of party members 7 and 9 in
the member-animation table `0x669884` (11 pointers, `{bank, animation, +0x2A}`
records; [`sprite-pose.md`](sprite-pose.md) section 3): the pointer words at
`0x6698A0` and `0x6698A8` point at `0x669868` and `0x669874`. Zero records
give every pose bank 0 and animation 0. Which of the two members the forest's
sprite is was not split.

**The disc has the records.** In the US boot executable the same lists are at
`0x80181C58` (3 records) and `0x80181C68` (4 records), byte for byte the PC's.
The PlayStation gives each of the five members with no records (3, 5, 6, 8, 10)
its own one-word empty list between the others. The PC moved those to `.bss`
and packed the rest, so the two layouts disagree from `0x669868` on, and the
byte-run map (`exe_maps/`) stops there.

**Why `find_places` missed it:** it places an unmapped region only by data or
code pointer words *inside* the region, or by a 16-byte window of at least six
distinct byte values. These 27 bytes are records with no pointer in them, and
their windows hold five distinct values. The pointers that locate them point
*in*, from `0x669884`, which is placed; the disc's own words there
(`0x80181C58`, `0x80181C68`) name the place exactly. The method does not use
incoming pointers.

### What is missing
1. **Placing a region from the pointers into it.** In `find_places`: for each
   placed data-pointer word whose PC target lies in an unplaced region, take
   the build's word at the same place as the target's address in the build,
   and check the region there byte by byte as the other places are (a stretch
   that disagrees nowhere). Two incoming pointers that agree on one
   displacement, or one pointer and 16 equal bytes, as the existing rule.
   Upper bound of what it can reach, measured 2026-10-16 (a PC data pointer
   word aimed into a gap range, from `recipes/exe-pointers.tsv`): EU 23 of 188
   ranges, 789 bytes; US 22, 776; FR 22, 842; DE 23, 851; JP 13, 201; PSP-JP
   and PSP-EU 13, 202. Then `exe_tables.py recipe` and `gaps` again for every
   disc build, and the forest checked on a rebuilt PSX-only cache.
2. **Which of the rest are read.** Run the reference routes on a disc-only
   install with a read watch on the remaining gap ranges (the exe host can
   page-guard them, or a page-granular log as the state hash does). A range
   read in play is a live defect like this one; the rest can wait.
3. **Settle each read range** by one of three answers, never by copying the
   PC's bytes into code (the owner's stance, 2026-10-10: a rule or the
   player's disc): a place on the disc the tools have not found yet (an
   overlay section, another file); an engine rule that computes it
   (`src/hook/exe_own.*`'s pattern, DIV-0101's two); or a reading that the
   value is the port's own and the engine supplies it.
4. **Then `BOF3X_EXEIMAGE_STRICT=1` as the default for disc-only installs**,
   once no gap is left that play reads - so a new one fails loudly at start
   rather than drawing wrong.

### First concrete step
Step 1: the incoming-pointer placement in `find_places`, the seven builds'
recipes regenerated, `exe-gaps.tsv`'s shrink recorded per build, and the
`whelpBoss` forest on the rebuilt PSX-EU cache scored against the PC's
(score 0 expected). A disc-only regression run (the A/B/C attract and the
routes) after it, since every newly placed range changes the image.

### Outcome
_(2026-10-16) step 1 built_ (`tools/exe-gaps-incoming-pointers`, onto
`fix/psx-only-1016`; [`exe-import-engine.md`](exe-import-engine.md) 7.7,
DIV-0101 amended): `find_places` places a region from the placed pointers
into it. The seven builds regenerated: 18 to 54 more places each, no placed
byte other than the PC's; `gap` ranges EU 185 to 177 (2,453 to 2,308 bytes),
US 187 to 181 (2,502 to 2,277), JP 170 to 162, FR 189 to 181, DE 192 to 184,
PSP-JP 158 to 150, PSP-EU 159 to 151 (against the batch tip `da58415f`). The forest: `whelpBoss` frame 4710 on a
PSX-EU disc-only install rebuilt with these tools (root `abg`), the sprite's
region against the PC's, **5,190 differing pixels to 44** (the frames are
written at 3x now; scored at 1x by every third pixel), and the route keeps
step with the PC's to its end (frames 6,870 to 13,170: 192 to 1,034 pixels of
the whole frame, where the unfixed image falls out of step from about 6,500).
Regression: the attract on that install with this image and with a control
(the same image, the gaps this closes zeroed again): 366 frame pairs, 0
differing. An install built before this is refused at start with a message
to rebuild it (`FilledSince()`, the row `0x669868..0x669883`; the general
form is HANDOFF "Pick up here" 11). Steps 2 to 4 open.
_(2026-10-17) steps 2 to 4 staged_ in [`install-gap-round.md`](install-gap-round.md): RW the read watch (step 2), the fix groups by method (step 3), the strict default as the end batch's last item (step 4).
_(2026-10-20) step 2 measured, steps 3 and 4 framed_: the read watch found only the owner's two rows read while zero ([`install-gap-reads.md`](install-gap-reads.md) 9.7), but STRICT refuses every `gap` row, read or not (49..74 per build after stage 0's recount, `recipes/exe-gaps.tsv`), so the default waits on [`exe-gap-round.md`](exe-gap-round.md): every row accounted for, STRICT narrowed to rows not on a reviewed list, then on.
_(2026-10-31) steps 3 and 4 built_ by the exe-gap round ([`exe-gap-round.md`](exe-gap-round.md) 4a, 9a; merged as PR #176, 2026-10-31): every `gap` row answered in `recipes/exe-gaps-accepted.tsv` (40 / 41 / 44 / 44 / 18 / 18 / 16 rows for US, EU-en, FR, DE, JP, PSP-JP, PSP-EU; 9 pending the owner), the answers carried in the image, and an unanswered gap or an older image refused at start by default; the read watch over the attract and the ten routes on all seven installs read none of the 60 ranges watched.

## I44 — The data image as typed source: the next step toward reconstructed source

**Ask (2026-10-17, the owner):** if we want to move closer to a fully
reconstructed source, what is the next code step?
**Kind:** engine / tooling
**Status (2026-10-20):** stages 1 and 2 IN PROGRESS: stages A and B of
[`typed-data-round.md`](typed-data-round.md) merged as PR #94 (50,943 raw
data sites down to 27,394, machine code identical to `main`); stage C
([`typed-data-stage-c.md`](typed-data-stage-c.md)) built on `typed/c`, the
machine code identical again (the typed tables, `GameData`, the strict CI
rule; every raw site left has a reason), its PR after the owner's smoke run.
**Status (2026-10-21):** stages 1 and 2 DONE (PR #94 2026-10-19, stage C
PR #100 2026-10-20); stage 3, the relocatable image, open and not staged.
**Status (2026-10-29):** stage 3 BUILT on `relocatable-image/round` ([`relocatable-image-round.md`](relocatable-image-round.md); stages A..D), merged as PR #168 the same day; the source-layout pass (I5) open.
**Feasibility:** HIGH for stages 1 and 2 (mechanical, no behaviour change,
parallel by file group); MEDIUM for stage 3 (a loader change, proved by the
state hash). **Gated on:** nothing for stage 1; stage 3 on the state hash
made address-independent ([`platform-layers-plan.md`](platform-layers-plan.md) 3).

### Where the line is today
Since state 3 ([`state3-design.md`](state3-design.md), PR #53) no byte of
Capcom's code runs: `bof3x.exe` is ours and the 10,088 functions are ours.
What is still Capcom's is the **data image**: `.data` and `.rdata` from the
player's file, laid at their linked addresses by a fixed-base executable
(`/FIXED`, base `0x400000`) and read by our code through addresses. Measured
2026-10-17 in `src/game` (a `grep` over the sources, counts only):

| What | Count |
|---|---|
| raw accessor lines (`Word(`, `Byte(`, `Address(`, `Dword(`, `Float(`) | 7,600 (4,616 / 1,837 / 882 / 180 / 85) |
| `[[data]]` entries in `symbols.toml`, with a `ctype` | 2,696, 2,613 |
| code pointers in `.data` bound through the entry-stub page | 9,142 words, 6,346 targets ([`exe-import.md`](exe-import.md) 5) |
| run-time raw calls through an address | 61 ([`round-13-cleanup.md`](round-13-cleanup.md) 1.3) |

"Reconstructed source" here means: a program whose source builds the game,
reads the player's data through named, typed structures, and holds no fixed
address. The remaining distance is all on the data side. The engine / data
split ([`ASSET_SOURCES.md`](ASSET_SOURCES.md) 5, [`LICENSING.md`](LICENSING.md) 3)
holds throughout: no table is copied into source; the image stays the
player's file, only *how it is addressed* changes.

### Stage 1 - type the remainder (no behaviour change)
Every raw accessor site becomes a named, typed access generated from
`symbols.toml` (`tools/gen_symbols.py` already emits a typed lvalue, or a
typed pointer to element 0 with `count`, for every entry with a `ctype`).
Each site needs a `[[data]]` entry with evidence (the reader, the width the
instruction used) and a `ctype`. Target: 7,600 lines to 0, and a check in
`checks.yml` refusing a new raw accessor in `src/game`. Proof: the state
hash identical on the eleven routes and the attract, the headless
self-tests. The shape of a takeover round: file groups in worktrees,
`symbols.toml` merged by entry keyed on `pc`.

### Stage 2 - the layout as one generated struct (no behaviour change)
From the same entries, generate a `GameData` struct whose member offsets
are `static_assert`ed against the original addresses (offset = `pc` minus
the image base); the inline-asm sites that name a global by `"m"` keep
working because the bytes do not move. The engine still maps the image at
its base, so the struct is a view over the same bytes and the compile-time
check is the equivalence proof. The gaps between members become named
padding: the first complete census of what in `.data` is still unknown, by
address and size.

### Stage 3 - make the image relocatable
The recipe tools already classify every pointer word in `.data`
(`recipes/exe-pointers.tsv`: code pointers, data pointers, and the
`number` class for words that only look like pointers,
[`exe-import-engine.md`](exe-import-engine.md) 7.2). With that table the
loader can place the image anywhere: data-to-data pointers rebased, code
pointers bound straight to our functions. That retires the entry-stub page,
the 61 run-time raw calls (they become calls through named members) and
`/FIXED`. Proof: the game running with the image at another base, the state
hash address-independent (rebased pointer pages normalised, as
[`state-hash.md`](state-hash.md) 6 already does for the overlay's cells).
The hosted build's clone fuzz, which needs Capcom's layout, is replaced here
by a fuzz over the struct (state3-design 11's "later state").

### What follows, not this entry
After stage 3 the only pin to x86-32 is pointer width inside the records;
widening them at load is the same table applied once more (a native-pointer
`GameData` filled from the 32-bit image). That is the portable 64-bit build,
[`PLAN.md`](PLAN.md) phase 4 and I33's platform library. The language
overlay's cells and the cache's layers are unchanged by all three stages.

### First concrete step
Stage 1's measurement as a script (`tools/raw_access_census.py`: each raw
accessor site, the address it names, whether a `[[data]]` entry covers it,
with what `ctype`), committed with its counts in a doc. It needs no decision
and sizes the round.

### Outcome
_(2026-10-17) open; proposed, nothing built._ _Stages 1 and 2 staged the same day in [`typed-data-round.md`](typed-data-round.md); the measurement there splits stage 1 into globals (about 900 sites) and record fields by offset (about 6,700 sites), so the record types come first._
_(2026-10-21) stages 1 and 2 built: the typed-data round, PRs #94 and #100
(machine code identical to `main` throughout, `tools/codegen_same.py`);
stage 3 open._
_(2026-10-21) I5 folded in by the owner: recovering Capcom's translation-unit
boundaries (from the globals' blocks and the `.text` order) as a source-layout
pass after stage 3 - which of our files should be split or joined to match._
_(2026-10-27) stage 3 staged at the owner's word:
[`relocatable-image-round.md`](relocatable-image-round.md)._
_(2026-10-29) stage 3 built: the relocatable-image round, stages A..D ([`relocatable-image-round.md`](relocatable-image-round.md) 4, 5). The player's `bof3x.exe` is unchanged in what it does - the image still at `0x400000`, its state hash matching the references on all ten routes - but nothing of ours assumes that base any more: every address in the source is a VA placed by `Img` / `Code` at a base read at run time, `.data`'s pointer words are rebased at load, and the code words are bound by name to places of ours (`(top << 24) | VA`, a table of jumps); the entry-stub page is gone and `.stub` is a no-access trap. What stays: the moved image (`BOF3X_IMAGEBASE`, `0x990000..0xA70000`) is a developer's switch, because its fence - the linked span reserved while the game is suspended - is the developer launcher's; the hosted build stays at `0x400000` by construction; `tools/reloc_bare.py --check` refuses a new bare image address in `src/game`, `src/input`, `src/render`. After it the only pin to x86-32 is pointer width inside the records; the source-layout pass is next in this idea._
_(2026-11-07) the source-layout pass staged at the owner's word: [`source-layout-round.md`](source-layout-round.md); `.data` order follows `.text` object order, so the units can be recovered from the PC binary, with the PSX twin as the second observation._

## I45 — Shrink the quicksave files

**Ask (2026-10-17, the owner):** a quicksave ([`quicksave-round.md`](quicksave-round.md))
is about 4 MB raw, the image span plus the participants' records; "ok for
now, but probably worth considering if we can shrink that at some point".
**Kind:** engine   **Feasibility:** HIGH   **Gated on:** the quicksave round
built and its format measured; the owner's word to pick it up.

### What to measure first
- How much of the span is zero pages, and how much is unchanged from the
  image's load-time bytes (`base/exe/data.bin`): both are free to drop - a
  page list and a diff against the install's own image, no third-party code.
- How much of the rest repeats (the VRAM shadow and the DAT arena are the
  likely bulk): a plain run-length or LZ pass in our own code, measured
  against the time a restore may take (one frame's budget is the target).

### The shapes, cheapest first
1. **Zero-page and unchanged-page skip** against the install's image: a page
   bitmap in the header; probably the largest win for the least code.
2. **A diff against the previous quicksave in the same slot**: smaller files,
   but a chain a lost file breaks - only with the base kept whole.
3. **A compressor**: zlib-class code is BSD / zlib-licensed and would not
   touch [`LICENSING.md`](LICENSING.md) 4, but the project has vendored no
   third-party compression so far; our own LZ is a few hundred lines.

### First concrete step
The measurement, on the six routes' quicksaves once the round's stage C has
made them: zero pages, unchanged pages, and an LZ ratio, in a table.

### Outcome
_(2026-10-17) open; logged at the owner's word, nothing measured._

## I46 — A quicksave is native memory: revisit what loading one trusts

**Ask (2026-10-19, the owner):** leave a note to consider this again later.
**Kind:** engine   **Feasibility:** HIGH   **Gated on:** the quicksave round
built; the owner's word to pick it up.

An emulator's save state holds the emulated console's memory, so a doctored
state can at worst misbehave inside the emulator. A quicksave here
([`quicksave-round.md`](quicksave-round.md)) is the native process's own
memory: the image span and the task stacks, with return addresses into
`bof3x.dll`'s real code, written straight back on a quick-load. A doctored
quicksave can therefore run anything, and the DLL's load address (fixed
since 2026-10-19, the owner's call) does not change that. The game is
offline and single-player; the realistic case is a quicksave shared online
and loaded by someone else.

What the round already does: the file records the build and the DLL base
and refuses a mismatch (that catches the everyday case, a quicksave from
another build, not a doctored one). `docs/quicksave.md` says to treat a
quicksave like a program: load your own.

Options when picked up, none chosen:
- A per-install key (made on first run, kept beside the ini) and a MAC over
  the file: the F5 menu and F7 refuse a quicksave this install did not
  write. Cheap; stops shared files, not a local attacker (who has the key).
- Validating the return addresses on the task slices against the known
  resume points in our code before writing them back. Narrower, and does
  not cover function pointers elsewhere in the span.
- Nothing beyond the note, if quicksaves stay a local convenience.

## I47 — Quick-loading across translations: review the text that carries over

**Ask (2026-10-20, the owner):** keep the one-translation-into-another
quick-load working ("the slow replace"), and come back to check it behaves
as wanted.
**Kind:** engine   **Feasibility:** HIGH   **Gated on:** the owner's word to
pick it up.

A quicksave does not record the language, only whether a translation ran
([`quicksave.md`](quicksave.md) 4b). The original Chinese against any
translation is refused before anything is written. One translation's
quicksave loaded under another passes every check: the take's system message
pool (DIV-0007's buffer, in `ST`'s record) and the area text in the span come
back in the take's language, and stay so until the game reloads them from
the disc in the running one. Read from the code on 2026-10-20, not played.

### What to measure first
- A quicksave under en-US, loaded under fr-FR (or de-DE) in one place each:
  the field, a menu, a battle, mid-dialogue. Which text shows in which
  language, and what reloads it (an area change, a menu, a battle's end).
- Whether anything ours outside `ST` is language-shaped: the title menu's
  labels (DIV-0064), the font's widths, the name tables.

### Options when picked up, none chosen
- Leave it: a deliberate way to change language mid-game, with the reload
  rule written down.
- Reload the running language's system pool after a cross-language load
  (record the tag in `ST`, a version bump), so only the area text lags.
- Refuse it like the original-against-translation case.

### Outcome
_(2026-10-20) open; logged at the owner's word, nothing measured._

## I48 — A comment-cleanup round after the typed-data round

**Ask (2026-10-20, the owner):** the typed-data round left a lot of
retire notes and stale comments; worth a cleanup round at some point, not
now.
**Kind:** tooling / source   **Feasibility:** HIGH   **Gated on:** the
typed-data round's stage C merged; the owner's word to pick it up.

Every time stages B and C retired a module's constant for its
`symbols.toml` name, the converter left a note where the constant was, in
the form `// kX: now Name[i].field (symbols.toml).`, so a reader of the old
docs could still find the module's word. Measured on `typed/c` `2a208d56`
(a scan of `src/` for comment lines of that shape): **4,714 retire notes in
338 files**, 389 of them in fuzz files; 92 files carry twenty or more (the
most, `scena_sc7_callees.h`, 67). 14 name a symbol `symbols.toml` no longer
has (renamed since the note was written). Besides them, comments written
for the module's own constants and helpers that the stages removed: 40
comment lines still name an `at::kX` constant, 4 of them a constant
defined nowhere now; the per-module header comments that describe the
retired constants or the old per-file view helpers are not counted.

### What to measure first
- The notes by kind: a constant whose name says what the symbol does not
  (worth keeping as one line in the entry's `note`, or a typed alias as C4
  did for the scratch block), against one that only repeats the symbol.
- Which docs cite a module constant by name, so a note's removal does not
  orphan a doc's search (`grep` of `docs/` for each `kX`).

### Options when picked up, none chosen
- Drop the notes whose constant's name is the symbol's or adds nothing;
  move the rest's word into the entry's `note` in `symbols.toml`; one
  tool, gated by `tools/codegen_same.py` (comments only, so `0 differ` by
  construction) and the census's `--check`.
- Keep the notes, and only fix the stale ones (the 14, the `at::kX`
  comments, the header comments).
- Leave them: they cost reading time, not correctness.

### Outcome
_(2026-10-20) open; logged at the owner's word, nothing changed._

## I49 — What `Battle_AutoTargetCheck`'s `+0xBA` test means

**Status:** open (2026-10-20, logged at the owner's word: "maybe leave a note in ideas to check it again later"); settled 2026-12-30 by reading, see the outcome.

**What.** `Battle_AutoTargetCheck` (`src/game/battle/dragon_cmd.cpp`) keeps a forced target only while the enemy record's
u16 at `+0xBA` is above 1 (with `+0x92` bit 5 and `+0x114` bit 14 clear). The module called that word `kEnemyHp`;
`records.h` calls `+0xBA` `BattleEnemy::intel`, the stat copy's `+0xA`, which the damage code reads as INT
(`battle_damage` kAttackerInt / kTargetInt) and `BattleEnemy_PickAction` tests for `<= 1`; HP is `+0xA4`. The C4
audit (slice B) found the two names disagree; the owner had the constant renamed `kEnemyIntel` on 2026-10-20.
`magic_steal.md` R22's "speed" at `+0xBA` is a third reading (its code reads `+0xB8`).

**The check.** An INT gate on an auto-target is an odd rule, so confirm the field by measurement: the writers of
`+0xBA` (`Battle_CopyEnemyData`, `EnemyAI_ScaleStat`), the PSX twin's test (psx-twin-check.md), and a live read of
`+0xBA` against a known enemy's stats. If it is not INT, the struct's name and both readers' docs change together.

### Outcome
_(2026-10-20) open; the rename is done, the meaning unconfirmed._

_(2026-12-30, the naming scan) settled by reading, not by a live measurement: `+0xBA` is INT and the gate is the
Influence rule. `Influence_SpawnMarks` (`src/game/magic/sparkle.cpp`) marks exactly the actors that pass the same
test, INT at most 1 or either status bit, and for a member it reads `+0xAA`, INT by [`char-stats.md`](char-stats.md).
Those are the actors that follow Influence's target. The third reading was a misreading: `magic_steal.md` R22 is a
negative control, the code broken on purpose to read `+0xBA`._

---
## I50 — A second language in the row above the text

**Ask (2026-10-20, the owner, from GitHub issue #97 and a Reddit request):**
beside furigana (I21), let two languages run in step: the message the player
is reading in one language, and the same message from another held language
layer in the smaller row above each text row, re-flowed page by page so
the two scripts stay together.
**Kind:** game behaviour / localisation
**Feasibility:** MEDIUM. **Gated on:** I21's renderer (the reading row in
`MsgBox_Step`) and a measured pairing rule.

### What already exists
- **Messages pair by slot.** Every language overlay is converted onto the
  PC's slot table (`loc_build.py convert_block`; the US disc's blocks have
  the PC's slot counts in 288 of 288, `convert_block`'s docstring,
  2026-10-10), so "the same message in another
  language" is the same area block and slot. Pages and lines inside a
  message do not pair; that re-flow is the work.
- **The reading row** (I21): the ja-JP kana at 12 px are the sheet cell texel
  for texel on a 6-unit quad, so a reading row is exactly half a text row
  (the owner, 2026-10-20). A Latin second language has the same choice of
  1/2 (texel-exact at the donor's 8 x 12) or 2/3.
- **Optional text layers** (DIV-0086) already carry a language in their name
  and are refused under another; a second-language layer is one more:
  `ruby-en-US-ja-JP`.

### What is missing
- The census: for every held pair, how often the second script fits over the
  main page's rows as authored, with the rows re-broken, or only with a page
  split; whether two overlays' glyph tables can be resident together.
- The pairing rule, drafted from the census (the main script keeps its
  breaks; the second is packed in order; a split only when it overflows).
- Names and inserts drawn from the other layer's tables on the reading row.

### First concrete step
The census (the round's group SL), before any build.

### Outcome
**BUILT 2026-10-22** in the reading-row round, ledgered as DIV-0156: the
optional layers `ruby-<second>-<main>`, every ordered pair of held
languages built by `setup` (`tools/ruby_build.py second`,
[`reading-row-second.md`](reading-row-second.md)), the census's pairing rule
as built, a composed font chunk per layer, `0x13` drawing an inserted name at
reading size; chosen in the launcher's *Row above the text*. Owed: the
owner's play (English over Japanese is on the sheets; Japanese over English
is not captured).

## I51 — Revisit the battle command labels

**Ask (2026-10-26, the owner):** make a note to revisit the combat labels.
**Kind:** source / naming. **Feasibility:** LOW effort; a renaming pass, no behaviour.

**Closed 2026-12-30 by reading and renaming** ([`naming-scan-2026-12.md`](naming-scan-2026-12.md) H1, H2). The up
command (`Battle_MenuSteps[1]`, `0x447430`) writes action kind 4, an ability, and lists `Char_AbilityList`: its
functions were `BattleItem_*` and are `BattleAbilityCmd_*`. Command 3 (`0x447FD0`) shows the Examine banner and sets the
watching flag: it was `BattleAttackCmd_*` and is `BattleExamineCmd_*`. The down command (`0x448180`) is the item
command and keeps `BattleItemCmd_*`. Still open: the real attack command is `BattleTarget_*` (row M1 of the scan).

## I52 — A state-driven injection harness for the PlayStation in Mednafen

**Ask (2026-10-26, the owner):** log it as a low-priority idea for later, if we ever need to compare runs against a PSX-true emulator.
**Kind:** harness. **Feasibility:** LOW priority; medium effort.

What exists: the sibling's Mednafen oracle (`../BreathOfFire3Recomp/tools/mednafen_ctl.py`, keystrokes by `SendInput` to the foreground window, snapshots, savestates) and, from the Angel Tower trials ([`angel-tower-ledge.md`](angel-tower-ledge.md) 9), reads of the PSX RAM out of the emulator's process (the party records, the camera focus, the placement scratch). What does not: a write path (the same process-memory mechanism in principle, never exercised) and a driver that gates each press on a RAM condition the way the PC recipes' `until` / `seek` do. A recorded route cannot be replayed there - Mednafen's ticks are not the PC's, so a frame-counted queue diverges at once (the owner, 2026-10-26 night, when the first attempt was stopped). The spell sweep's casts (`--dead`, the list pokes, [`spell-sweep.md`](spell-sweep.md) 9) are the shape such a harness would replay: poke the PSX records (`BATTLE_RAM.md` in the sibling has the layout), read the phase byte, press, re-read. First step, when wanted: a `poke` verb in `mednafen_ctl.py` over `WriteProcessMemory`, checked by reading the word back, then one Raise Dead over a poked-fallen Ryu on the US disc for the 543 popup question.

## I53 — The wide image: native pointers in the records, after the narrow 64-bit build

**Ask (2026-11-01, the owner):** ledger the wide image as a future effort, having chosen the narrow image for the 64-bit build round.
**Kind:** engine / platform. **Feasibility:** LOW   **Gated on:** the 64-bit build round's stage C proof (the narrow build running the ten routes identical to the 32-bit references).

What the two roads are is [`x64-build-round.md`](x64-build-round.md) section 1. The narrow image keeps the game's words 32 bits wide inside a 64-bit process, so the saves, the quicksave, the cache, the PSX-layout data files and the state-hash references stay as they are and a 64-bit run is compared byte for byte against the 32-bit build. The wide image widens every pointer slot to 64 bits at load: real pointers in the records, no low-memory requirement (the narrow road needs memory mappable below 16 MB and below 4 GB, true on Windows, a probe on Linux and macOS), no 4 GB cap on what the game holds; at the price of every record struct and generated offset re-derived (9,059 record sites and 27,427 raw sites by `data_census.py`), every on-disk format versioned and translated, the quicksave's native span redesigned, and a new state-hash normalisation with new references - and with it the loss of the 32-bit-against-64-bit comparison at the moment the code is most likely to break.

**Why later, not never:** nothing the project wants from 64 bits today (a modern toolchain's default target, address space for our own caches, the platform-library step, I33) needs the game's words wider. What wide gives is readability of the reconstructed source (I44's "what follows") and a data model a from-scratch engine would have.

**First concrete step, when wanted:** with the narrow build proved, widen one small record (one of the 43 in `src/game/records*.h` with a documented address field) behind a width-conditional accessor, regenerate its offsets, and run the ten routes on both builds with the state hash's pointer normalisation extended to that struct. The method is the typed-data round's (`codegen_same.py` on the 32-bit build, the hash on the 64-bit one), one struct per batch. Not before I5's translation-unit layout if that round comes first (the owner's 2026-10-21 word on I44's order).

### Outcome
_(2026-11-30) Staged, not launched: [`wide-image-round.md`](wide-image-round.md). The probes of that day ([`platform-probes.md`](platform-probes.md)) found that an ARM64 Mac cannot hold the narrow image, which made this entry a gate for I73. Measured for the staging: the game turns a word into an address at 1,046 live sites and 111 generated slots and an address into a word at 749, all but the widenings through one helper. So this entry's two gains come apart: "no low-memory requirement" is the based image (a base added where a word is dereferenced; the words, the saves and the state-hash references unchanged), staged as the round; "native pointers in the records" is the full widening above, which stays as written and starts from the based image. Ordered by the owner before the x87 rewrite (I75 step 1). **The owner's calls, the same day:** the based image is the round; every 64-bit build becomes based once it is proved; the full widening here stays open and unscheduled._

_(2026-12-04) The based image is built: stages A to C merged (PRs #307, #312, #315, #316; stage C ran the ten routes equal to the narrow builds on both systems), and stage D, on PR #320, made it the one memory model of the 64-bit builds: the `x86_64` and `linux-x86_64` presets build based, and the narrow 64-bit spelling is removed from the source ([`wide-image-stage-d.md`](wide-image-stage-d.md) 3b, 3c, 9). So "no low-memory requirement" holds for every 64-bit build; stage D's end proof (wave D3) is open. "Native pointers in the records", the full widening, stays open and unscheduled, and starts from the based image._

## I54 — State as named data: save states that survive a change of our exe

**Ask (2026-11-01, the owner):** think through what it would take for a save state to persist across exe changes, and whether moving the game off direct memory handling (a language like C#, or a compiler choice) is the road to it.
**Kind:** engine / platform. **Feasibility:** MEDIUM for tiers 0..2 below, LOW for tier 3.   **Gated on:** nothing for tier 0; I44's remaining stages and the 64-bit build round for tiers 1..2; PLAN phase 5 for tier 3.

**What the game is today, and why 64 bits leaves it so.** The game's state is Capcom's data image: `GameData`, `0x37B000` bytes with 2,968 named members at Capcom's addresses, and 43 record types whose pointer fields are 32-bit virtual addresses into that image ([`x64-build-round.md`](x64-build-round.md) 0). Code words name functions by their original address through the bind table (10,088 rows). Over that run four tasks that are stackful coroutines: a suspended task's place in the game is a `0x4000`-byte slice of machine stack with return addresses into `bof3x.dll` ([`quicksave.md`](quicksave.md) 1). A quicksave copies the span, the pool, the four slices and a record per participant, and refuses any other build, because the slices name our code at this DLL's addresses and have the frame shapes this compiler gave those functions. The 64-bit build round's narrow image keeps all of that by design: the words stay 32 bits, the layout stays Capcom's, the tasks still switch stacks. It buys a modern toolchain, not a different program.

**The lever is not the language.** No language serialises a suspended native stack across versions: C# cannot save a half-run coroutine from one assembly and resume it under another any more than C++ can. An emulator gets build-independent states because the whole emulated machine is data. A compiler flag does not make it so either. What is needed is that every piece of state be data with a name, and the pieces differ in how far they are from that:

| Tier | What | Where it stands | Cost |
|---|---|---|---|
| 0 | **Fall back to the save half.** The quicksave's first `0x12B0` bytes are a plain Capcom save that any build loads ([`quicksave.md`](quicksave.md) 4, "a later load as a plain save needs no format change"). A refused snapshot loads as that save, with the overlay saying so. The player keeps the save, not the frame | the format allows it; the refusal path does not do it | small; a quicksave round follow-up |
| 1 | **The image by name.** Write the span field by field under `symbols.toml`'s names (the generated `GameData`), not as bytes at a base. Its layout is Capcom's, not the compiler's, so a build change does not move a field; the state survives every build until the wide image (I53), and the wide image reads it by translating each field. The code words in records travel as bind-table names, rebound on load | the names, the record types and the bind table exist (the typed-data and relocatable-image rounds); the writer does not | medium; the heap pointers the span holds (29 live allocation sites in `src/game`; `Font_GlyphData`, `Sound_Banks`) each want a handle or a re-creation rule, as the participants' records already do for the display and sound objects |
| 2 | **The transient frame without the stacks.** With tier 1, a take at the frame boundary where no task is mid-frame is complete but for the four slices. Which tasks exist and from where (41 `Task_Create` sites in live game code) says how far a slice's position is from a few named words | not measured | the measurement is a census; the saving is tier 3 |
| 3 | **The tasks as resumable data.** A task's place is deep in Capcom's call tree (a scene script waiting on a frame, a battle turn mid-animation). Persisting it means each mode loop becomes a state machine whose position is explicit data, not a stack. That is the renovation of the mode loops, PLAN phase 5, one subsystem at a time, each gated by the state hash | the shape of phase 5 | large; the same work that frees the project from its memory layout |

**What the tiers buy besides persistence.** A state written by name is not native memory, so a doctored file can at worst misbehave inside the game: I46's trust problem closes with tier 1, which is a second reason to want it. Tier 1's files are also the natural shape for I45 (the 4 MB raw file shrinks to what the names cover, compressible), and for I47 (a field named is a field a translation change can be checked against).

**The two ideas in this one, kept apart.** (a) Save states across builds is tiers 0..3 as above. (b) A program whose memory is not handled directly is I44's remaining stages, I53 and phase 5: typed fields whose layout the compiler picks, replacing a byte image at Capcom's addresses. The two share tier 1: once every field has a name and nothing depends on where it lies, the language is a free choice and also no longer a necessary one, because the C++ is by then ordinary C++. Choosing a language before that step rewrites the same addresses in another syntax. So the order is typed state, then serialise by name, then the stacks become state machines, and only then is "which language" a real question.

**First concrete step, when wanted:** tier 0 (a refused snapshot loads as its save half, a line in the overlay and the log, a DIV amendment of DIV-0145's refusal rule). Then tier 2's census: for each of the 41 task-creating sites, what the task is and how many named words would place it, which prices tier 3 before anyone commits to it.

**Run 2026-11-25 on the laptop** (branch `sbn/round`; [`state-by-name-round.md`](state-by-name-round.md) 4b): tier 0, the portable quicksave at fifteen yield sites and the region table are built and proved between two Linux builds; the Windows rows of the proof are owed on the desktop ([`state-by-name-proof.md`](state-by-name-proof.md) 8). Left on the list: the yields in `GameMode8_Leave`, `GameMode9_Leave`, `MenuModeEnter`, the mode-3 load waits and `Transition_Kind20`; the image field by field (I53).

**Staged 2026-11-24** (the owner chose it as the first larger change after `v0.1.0-beta.2`): [`state-by-name-round.md`](state-by-name-round.md). Its measurement changes two things above. Tier 2's census is run (`BOF3X_TASKCENSUS`, `tools/task_census.py`): on 16 routes every live task stands at the top of its own loop on 97.2 % of frames, battles and scenes included, so tier 2 is a deliverable (a named place and a way back in) and tier 3 is a short list of nested waits, not the renovation of the mode loops. And tier 1 as written is not what persistence needs: the span survives a build as bytes already, but for a short list of words (section 2.2 there); the field-by-field writer is the wide image's (I53).

## I55 — A readable form of the cache: decompile, edit, compile

**Ask (2026-11-01, the owner):** store the game's data in human-readable forms (PNG, text) that compile back into the containers the engine reads; decide whether that is a local working tree, a `bof3` source editor of its own, or a decompile / recompile sub-project for modders.
**Kind:** tooling / mods. **Feasibility:** MEDIUM.   **Gated on:** nothing; the owner's word. Each format's step waits on its reader (the record types for tables, [`typed-data-round.md`](typed-data-round.md)).

**The constraint that shapes it.** Capcom's data never enters the repository (CLAUDE.md rule 1, [`LICENSING.md`](LICENSING.md) 3), so the readable form lives where the cache lives, on the player's machine, and a picture of it is still an asset extract. The repository holds the compiler, as it holds the importer.

**How other projects keep sources and builds apart.** Engine re-implementations of a game someone else owns (OpenRCT2, DevilutionX, OpenMW, ScummVM, Ship of Harkinian) hold code, recipes and manifests; the player supplies the original; an extractor writes the engine's format at first launch; what the project authors itself (a font, replacement art, OpenTTD's OpenGFX) is readable source in the repository, compiled at build time; mods are readable files packed by the same pipeline. Commercial repositories hold the readable assets as the authority and cook them into runtime formats that are never committed. Under both: the readable form is authoritative, the binary is derived, the compiler is one way, and a test proves the round trip. This project has that shape already in the importer ([`unified-data-plan.md`](unified-data-plan.md) 3: 742 of 742 containers rebuilt byte-identical), with one twist that stays whatever is built: the authority is the player's disc plus our recipes, so the pipeline runs on the player's machine, not in CI.

**The four parts, in the order they are built.**

1. **The primitive is the compiler pair.** `decompile` turns a container into a folder: one file per chunk, a manifest with each chunk's kind, tag and order; kind-1 images as indexed PNGs with the CLUT and the semi-transparency bit in a side file; text blocks as text under the encoding tables `loc_build.py` already holds, control codes and pair codes spelled; tables as TSV or TOML under the record types. `compile` turns the folder back into a container, or into a layer (DIV-0005's kinds 4 and 5, DIV-0086's `opt/`), chunk for chunk, so every loader stays as it is and layers still override by chunk ([`ASSET_SOURCES.md`](ASSET_SOURCES.md) 3: one canonical format, the engine's). Both live in `tools/` beside the importer, and the release already ships an embedded Python with every tool the importer reaches (`tools/make_release.py`), so a player gets the pair without a developer checkout once the launcher or the importer calls it.
2. **The decompiled tree is a working copy, never an authority.** Here the commercial analogy breaks: the engine must regenerate the cache from the player's sources at any setup, so an edited tree is a mod in progress and nothing more. The engine never reads it, the importer never trusts it, and its edits reach the game only through `compile` into a layer, which keeps every chunk's provenance (the manifest's "which disc, which mod").
3. **The mod zip is the exchange format**, and it exists ([`mods.md`](mods.md): a zip of data files and `mod.toml`, never code; a build step that writes an optional layer on the player's machine, as the furigana mod is built). A modder's path: `decompile` their own install, edit with an image editor or a text editor, `compile` to a zip, add it on the Mods tab. A mod then carries readable sources, not DATs: reviewable, diffable, and it survives a change in our container details because the compiler is ours and ships with the build. "Something this repository recognises" is answered by the layer mechanism, not by a new format.
4. **An editor program last, if ever.** General editors handle PNG and text. What they handle badly is the game-specific part: a palette bound to a shared CLUT, control codes inside a text block, map cells and heights, a table whose columns mean something only under a record type. A `bof3` source editor is a UI over the same compiler for those cases. Built first, it would hold the compiler inside a GUI where nobody else can reuse it; Ship of Harkinian and OpenRCT2 shipped command-line extract and pack first and the community's editors followed.

**The rule that makes it safe to hand to strangers: `compile` refuses rather than guesses.** A PNG whose colours left its CLUT, a 15-bit colour a palette cannot hold, a text row wider than its box (the reading-row round's write-time width check is the model), a column the record type does not have, a chunk the manifest does not name: each is a refusal with a reason, the way the importer's gates and `exe-gaps-accepted.tsv`'s check work. The same rule covers the fidelity traps, which are the whole difficulty: CLUTs shared between images and several per image, the semi-transparency bit, pair codes, untyped tables. Each is a lossless side file or a refusal, and the round trip over every held build catches what the rule missed.

**What we author stays in the repository, readable.** `data/` already holds the readings, the music names and the icon in readable forms built at setup time; anything the project writes itself follows that, compiled on the way in. The compiler pair gives those files the same path a mod takes.

**First concrete step, when wanted:** kind-1 images alone, `decompile` to PNG plus a small TOML for the CLUT and the bit and `compile` back, gated byte-identical over the PC install's 742 containers and one disc-built cache ([`importer.md`](importer.md)'s verify is the harness). Text blocks next (`loc_build.py` reads and writes them already); tables as the record types cover them. Then the mod zip's build step learns to call `compile`, and the first readable mod is a replaced image.

## I56 — A solo-character challenge: the map team and the combat team split

**Ask (2026-11-03, the owner):** a "solo character" mode for solo challenges. The members screen holds all five other characters in reserve, and the L swap can bring any joined character out at any time, so a section that wants a given character still works (Momo at a computer, Rei at a locked door). Combat is fought by the one chosen character alone. A champion selection screen at the start, once the New Game screens are back to their original functions (I34's naming at New Game).
**Kind:** game behaviour. **Feasibility:** MEDIUM (the shape is measured below; five reads remain, then a prototype).   **Gated on:** nothing for the measurements and the prototype; the champion screen on I34's New Game work; the owner's word for a test branch ("when we have some free time").

**What the owner said, as game facts** (the owner's, 2026-11-03, not measured here): every field action uses the current leader; some dialogue checks whether someone is in the party; some parts of the game require certain characters in the party; no combat logic is known to rely on a given character being present; the game already has solo sections (Ryu's dream, the Mines) that a combat team of one would make simpler. EXP is held over until the combat half is settled, on the owner's expectation that splitting the teams answers it.

### The design: two teams

- **The map team** is the party as the field knows it: the first list `0x904062`, the Party_Members records at `0x802D40`, `Field_MemberCount`. The L swap reaches every joined character, so leader checks and "is X in the party" dialogue see whoever the player brings out.
- **The combat team** is a list of our own: the champion. At the start of each battle we save the map team, put the combat team where the battle reads its members, and give the map team back when the battle has fully ended.
- **The champion** is chosen at New Game, on a screen that belongs in the New Game sequence I34 rebuilds.

### What already exists (read 2026-11-03, `symbols.toml` evidence strings, `tools/pe_xref.py`)

- **Two 3-byte party lists, the same members in two orders.** `0x904062` is the field's order (the leader first); `0x904065` is the battle's order (`Party_PlaceForBattle` places each member at its index in it). Every writer keeps both holding the same members: `Party_Join`, `Party_AddToLists`, `Party_Remove`, and `TacticsMembers_Swap` (both lists and the reserve rewritten together, [`rest_2f.md`](rest_2f.md) 2). `Party_Count(slot)` (`0x531BB0`) counts the list at `0x904062 + 3 x slot`.
- **The battle's members are the field's records.** Battle actors 0..2 are the Party_Members records themselves, stride `0x14C` ([`battle_setup.md`](battle_setup.md)); the battle count `0x904AB0` is written by `GameMode5_Script` (`0x4960D0`) from `Party_Count(1)`, the second list. Its other two writers are the dragon takeover's, below.
- **The L swap needs two members.** `Field_LeaderSwapTest` (`0x5302C0`): two members or more, the button, `Party_CanSwap` (`0x530320`); then `Field_SwapState`'s five steps rotate the members already on the field. `Field_SwapExchange` (`0x52EE70`) already reloads a member's sprite (`Field_MemberSprite`), copies its actor record from `Character_IndexById` to `+0x80`, and writes `0x904062[i]` - most of what a "replace the one member" swap needs.
- **Field sprites and battle graphics come by party set, not by character.** 19 sorted 3-byte rows at `0x669750`; `PartySet_Find` (`0x5368F0`) calls `PartySet_ErrorLoop` (`0x536A60`, never returns) when no row holds the wanted characters. `PartySet_Select` (`0x536AC0`) loads `set + 0x2C2 / 0xFC / 0x10F / 0x2D5` by mode, and the dragon revert's slot-12 state 2 (`0x433C00`) loads `set + 0xFC` / `+ 0x10F` to bring the team back mid-battle, so those two read as the set's battle graphics (an inference from the caller, not a file read). `PartySet_Load` has 63 call sites in the script ops, so a party set loaded mid-field is an existing path.
- **The members screen has room for three in reserve, not five.** [`rest_2f.md`](rest_2f.md) 7 items 2 and 3: from the fifth reserve member the reserve flags (`0x6BDFCD + 2j`) land on the reserve list (`0x6BDFD4`..), and rows past 2 read their screen places from past `0x6674C8`'s six entries into the state tables. A party of one makes both reachable; the screen needs its tables moved and its rows laid out, not only a wider window.
- **Scripts build parties.** `0x531F90` (393 call sites) can require exactly N given members and rewrites the list; the 98 `Scenario_CallA` entries ([`scena_calls.md`](scena_calls.md)) join, drop, save and restore parties; `Party_Join` with three members raises `Field_Request 6`. `CharacterRecords +0xB` bit 1 makes `TacticsMembers_Swap` refuse to move a member - read as the game's "this member must stay" mark (`Party_AddToLists` sets it with bit 0).
- **The game already fights a battle with one member and gives the team back** - the dragon takeover ("mammoth forms", the owner's words):
  1. `DragonForm_Mix` (`0x4517A0`) or `DragonForm_ApplyRecipe` (`0x452080`) back the party records up to `0x939AE0` and rewrite the acting member's stats and abilities.
  2. `Accession_ApplyB` (`0x4EB350`) loads the form's file for the party set, copies the acting record over party record 0, clears records 1 and 2, keeps the count in `0x904B8F`, sets `0x904AB0` to 1, and sets round flag `0x904AA8` bit 15.
  3. At battle end `BattleEnd_StartMemberTask` (`0x431220`) starts a slot-12 task for each member with `+0x134 & 3`; it ends in `BattleFx_RestoreParty` (`0x433DA0`), which puts the count back, recreates the other members through slot-17 tasks (`0x434340`), and copies the owner's record back from `0x939AE0`.
- **EXP divides among the battle members still standing.** `BattleResult_SplitExp` (`0x431940`) divides by `0x4319B0`, which counts the slots below `0x904AB0` that `Battle_ActorIsOut` passes. A combat team of one takes the whole total, as a party does today when the other two are out. Where the EXP is credited is not read yet.

### Two shortcuts considered and set aside (2026-11-03)

- **The second list as the combat team.** Too much code keeps it holding the first list's members, and the battle walks the Party_Members records, so a member in the second list who is not walking has no record to fight with.
- **Cast the dragon takeover on the champion, or set its flags.** Casting it makes the champion a dragon (stats, abilities, sprite). The flags alone bring dragon behaviour with them: the same `+0x134` bits feed `BattleStep_ApUpkeep`'s AP charge. The revert copies the owner's record back from before the form, which for a champion would undo the fight's HP, AP and status, past the few fields it keeps. A champion Ryu who takes a real form would use the same backup, saved count and flag, a takeover inside a takeover. And `Accession_ApplyB` copies an acting member, so a champion not on the map team has nowhere to come from.

What the takeover does give is the pattern, and a checklist: what `BattleFx_RestoreParty` and slot 17 rebuild for a member (windows, palette, tint, the spot on the ground) is what our restore must rebuild.

### The combat half

- **Before the battle loads**, in `GameMode5_Script` before it reads `Party_Count(1)`: save the three Party_Members records and both lists to a buffer of ours (not `0x939AE0`, not `0x904B8F`, not bit 15); build the combat team into the records the way `Field_PartyLoad` (`0x533CE0`) does; select a party set that holds the combat team. The battle starts with one member: no takeover each fight, no mid-battle record copy or file load.
- **The battle runs untouched.** A champion's dragon forms, the takeover included, run on the game's own storage as today.
- **After the battle has fully ended**, after the game's own reverts: the combat team's results written back to `CharacterRecords`, the map team and its lists and party set restored.

### The field half

- **The L swap with one member** replaces the walker with the next joined character (or opens a picker): `Field_SwapExchange`'s reload, plus a `PartySet_Load` when the incoming character is in no row with the current set. The cost of that load mid-walk is to be measured.
- **After a script changes the party**, fold the map team back to the walker once control returns, so cutscenes and forced parties get every member they ask for.
- **The members screen** with five reserve rows, its two latent defects answered first.

### Questions for the owner

1. When a script forces the map team (a solo section, a required member), does the combat team follow it, or stay the champion?
2. Before the champion has joined, or while the story has them away: the game's own party, or something else?
3. Members marked "must stay" (`+0xB` bit 1): may the L swap send them to the reserve in this mode?
4. EXP (held over): whether reserve members get any in the original, and what the champion's share should be.

### First concrete step

Five read-only measurements, then a prototype behind a `BOF3X_` switch on a recorded battle route (battle is deterministic and has routes), with the state hash showing nothing changes when it is off:

1. Which of the 19 party-set rows hold each character, and whether a row holds one alone.
2. Where a battle's HP, AP and EXP reach `CharacterRecords`, and when.
3. Every way out of a battle - win, flee, game over, an event battle the script continues - so the restore runs on each.
4. Whether event battles (`0x904AAA`, `EventBattle_Records`) also enter through `GameMode5_Script`.
5. A quicksave (DIV-0145) taken while the combat team is in place: what it holds, and what loading it restores.

When built: a DIVERGENCE entry, a launcher toggle whose text follows ASD-STE100, and the boss-sweep pre-fight saves run with a team of one to find any fight that needs its members.

### Outcome
_(2026-11-03) open; designed in talk, the measurements above first, a test branch when the owner has time._
_(2026-11-12) staged as a round: [`solo-character-round.md`](solo-character-round.md). The owner answered questions 1 to 3 (champion if present, with an optional "champion always" switch; the game's own party while the champion is not present; must-stay members walk too) and chose a launcher setting for the champion until I34. Measurement 1 is run there (section 2): no row holds one character alone, and a one-member lookup still finds a row. Question 4 (EXP) stays open._
_(2026-11-13) built and merged as PR #240_ (DIV-0228 `SoloCharacter`, DIV-0229 `SoloChampionIfPresent`; issue #223 closed): the owner's calls of the round doc's 6 to 6k reduced the mode to the save's champion mark, the level-1 start at New Game and the combat swap. Passed by the owner on a condition (D420, [`solo-character-proof.md`](solo-character-proof.md) 6e); the owner's play owed.

## I57 — The Traditional Chinese PC CD as a second PC build

**Ask (2026-11-03, the owner):** the owner holds an `.iso` of the Taiwanese (Traditional Chinese) release of the PC port beside the Simplified Chinese CD. Allow it as a PC copy for our builds later.
**Kind:** platform / install. **Feasibility:** LOW now (a second exe to map; copy protection to take off first).   **Gated on:** the owner's word; nothing else in flight needs it.

**What the CD is (measured 2026-11-03, 7-Zip extract of `Breath of Fire III[CHT].iso`, 686,614,528 bytes, `CDImage\Breath of Fire III (Windows) (ZH-TW).zip`, gitignored):**

- `BOF3.exe` is 3,439,036 bytes, sha256 `46d2197e...`, linked **2001-05-09 17:05:16** (ours: 2001-04-18 03:37:42). Its `.text` is 0x1C2EC0 bytes against our 0x1C2668 (+0x858) and its `.rdata` 0x15D41 against 0x15D22; `.data` is the same size (0x3636EC). So it is a rebuild, not a patch: every address after the first changed function moves, and none of the symbol table, the reimplemented functions or the `exe_maps` applies to it as they are.
- It is **SafeDisc-wrapped**: two extra sections `stxt774` (0x1AC) and `stxt371` (0x38B2), the entry point at 0x94004A inside them, the `BoG_` marker in the file, and `secdrv.sys` / `drvmgt.dll` beside it on the CD. Windows 10 and later do not load `secdrv.sys`, so the exe as shipped does not start there; the unwrapped `.text` is needed before any reading.
- Of its 742 `DAT\` containers, 246 differ from `pc-zh`'s, most of them at the same size or a few bytes off - the shape of retranslated text. The other 496 are byte-identical. `BGM\`, `SND\`, the AVIs and the installer files are present as on the Simplified CD (`LOGOS.AVI` is 3,510,690 bytes, ours 3,899,442).
- `player_sources.py identify` names it (2026-11-03): "a PC CD of Breath of Fire III, but its BOF3.exe is not the 2001 Chinese release's".

**Two roads, in order of cost:**

1. **Its text as a language layer** over our exe (a `zh-TW` layer beside `zh-CN`): the 246 containers diffed chunk by chunk against `pc-zh`'s, and the changed text chunks built as a layer the way `loc_build.py` builds a disc's. Needs no exe work if the text uses the same glyph pages and encoding (Big5 against GB2312 would need its own font page). Nothing measured past the file counts.
2. **Its exe as a second PC build** (`pc-tw` in `fixtures.toml`): unwrap SafeDisc, then map it against ours the way the PSP's code was paired ([`psp-code-diff.md`](psp-code-diff.md)). Only worth it if the exe carries fixes of its own; the 0x858 bytes of `.text` growth are the place to look first.

### Outcome
_(2026-11-03) open; measured as above when the Simplified CD was added as a source (`fixtures.toml` pc-zh `iso`)._

## I58 — EMI patch mods: canonical EMIs as the base, patches as the mod

**Ask (2026-11-06, the owner):** move the tables the PC port holds in `BOF3.exe` back into the game's data files, so mods can take the shape of existing PlayStation mods. Refined in the same talk: keep the canonical EMIs as importer sources, and accept mod packages that carry altered EMIs the way the furigana package carries readings. That gives imported EMIs and DATs one route, and the route opens further once I55's `decompile` / `compile` exists.
**Kind:** tooling / mods. **Feasibility:** MEDIUM.   **Gated on:** the owner's word. The first step needs nothing else; the `.data` step needs the image layer below.

**What was measured (2026-11-06, read-only).** Every byte of `exe_maps/psx-jp.tsv` (the JP disc's map of the PC's `.data`, [`exe-tables-by-build.md`](exe-tables-by-build.md) 2.2) was classed by the EMI section that holds it, against `analysis/dat_census.json` (each EMI section paired to its DAT chunk or listed as dropped, [`DAT_CONTAINER.md`](DAT_CONTAINER.md) 2). The method is a short script: sum `pc_end - pc` per row; `file` = `BOOT` is the boot EXE; else look up the file's stem in the census and the row's `section` in its `dropped` or `pairs` list.

| Where the PSX disc holds it | Bytes of the PC's `.data` | Also in the PC's `DAT/`? |
|---|---|---|
| Overlay sections the port dropped (code and data together: each AREA's `0x801F2C00` section, `BATTLE.EMI` 3 and 15, the MAGIC modules) | 493,349 | no |
| EMIs with no PC container at all (`GAME.EMI` 10,419, some SCENA files) | 13,056 | no |
| The boot EXE | 12,968 | no |
| Sections the port kept as DAT chunks | **0** | - |
| No disc holds it (the port's own bytes) | about 119,600 of 638,976 | - |

So the exe's tables are not a duplicate of anything in `DAT/`. They sat inside the MIPS overlays beside the code; when the port recompiled that code to x86, the data came with it into `.data`, and the sections were left out of `DAT/`. Every catalogued content table in `tables.toml` (the item names, abilities, shops, the EXP table, event battles, encounters, the op lengths) is in `GAME.EMI` section 0 on the disc, and the PC has no `GAME.DAT`. "Moving them back" is building them again from a disc, and that already exists: the importer writes `base/exe/data.bin` from any held build through the maps and the pointer rebuild (90.4 % of the JP-built image equal to the PC's), and `BOF3X_EXEIMAGE` lays it over `.data` ([`exe-import-engine.md`](exe-import-engine.md) 0); disc-only installs run on it. What does not exist is a way for a mod to change it. Table-shaped data the PC kept in `DAT/` (the per-area enemy and formation tables at `0x800E4000`, scripts and text, arenas) is already reachable through a DAT layer.

**The design.**

1. **Canonical EMIs are the base.** The importer already knows every held build by its sha256 manifest and indexes every section. A patch names the build and the sha256 of the EMI it applies to; nothing else is ever a base.
2. **The mod carries a patch, never the EMI.** An altered EMI is almost all Capcom's bytes, so `mods.py`'s refusal of `.EMI` / `.DAT` members stays (rule 1, [`mods.md`](mods.md) 2). A new kind, `emi-patch`, lists rows of `{file, base_sha256, patch}`; the patch format is a small, bounded binary diff read in pure Python (xdelta's VCDIFF or a plain ranges file; to choose). PlayStation mods are thought to be shared as disc-image patches already (unverified; nobody has measured one here), which is the same shape one level up.
3. **The build step** applies the patch to the player's own copy, then sorts every changed byte by its section:
   - **a section the PC kept** becomes a chunk of `cache\opt\<layer>\dat\`, through the importer's own transforms (type 1 decoded, the enemy name field re-strided, text through `loc_build.py`'s tables), as the furigana layer is written;
   - **a dropped section, `GAME.EMI` or the boot EXE** is placed through `exe_maps` and the pointer rebuild into an image layer over `.data` (below);
   - **a byte the maps do not place, a MIPS code change, a table moved or resized** is a refusal that names the file, the section, the range and why. The PC never runs MIPS code, so code mods cannot come this way; their behaviour is ours to reimplement under a DIV, as any other.
4. **A local tool on top.** `make_mod.py emi-patch` diffs a modified EMI the player holds against the canonical one and writes the zip. The modified file never leaves their machine. This covers the owner's 2026-10-15 wish for side-loaded DAT and EMI files (I33, [`launcher-settings.md`](launcher-settings.md) 2a) without a second route.
5. **After I55.** `compile` writes an altered EMI or container from an edited tree; the same step diffs it against the canonical one and the patch is what is shared. The decompiled tree stays the authoring view, the patch the exchange format, the layer the thing the engine reads. Nothing in this design changes when that arrives.

**What is new work.**

- **An image layer.** `opt/` layers carry only `dat\` today, and `BOF3X_EXEIMAGE` lays one whole `data.bin`. A layer needs `opt\<layer>\exe\`: ranges over `.data`, applied in the mods' order after the base image, each range in the manifest with its source (`mod:<id>@<version>`), and refused at start-up when two layers write the same byte in different values, unless the mod order says which wins.
- **The sorting step and its sentences.** Mapping changed ranges onto the maps is cheap; refusals a modder can act on are where the time goes.
- **The bounds.** `mods.py` caps a member at 4 MiB and a zip at 8 MiB. Patches should be well under that, but an art mod's could exceed it; to measure on a real mod first.
- **One build per patch.** A patch made against the US disc builds only where the US `GAME.EMI` is held. The Mods tab greys a mod whose disc is not held, with the reason, as the Config page does for options ([`launcher-settings.md`](launcher-settings.md)).
- **The ledger.** A mod's changes are the modder's, not ours; the layer's manifest rows record them. A mod is not a DIV entry, but the image layer itself is, when built (it changes what the engine reads at start-up).

**First concrete step, when wanted:** `emi-patch` for kept sections alone. One patched AREA image section built as a DAT layer, the rest refused, `mods.py selftest` extended with a synthetic patch (no game data), and one end-to-end run on the owner's machine with a real patch against the held JP or US disc. The image layer is the second step, and the first `GAME.EMI` table edit (one field of a `tables.toml` table) the proof of it, checked with `tables.py dump` against the patched EMI.

**Staged (2026-11-11):** the image layer as its own round, [`image-layer-round.md`](image-layer-round.md), after the owner chose one file per table. The kept-section step is [`disc-patch-round.md`](disc-patch-round.md).

### A first reader of the EMI-held tables: the save editor's entrances (task, 2026-11-10, the owner)

The save editor's entrance list ([`save-editor.md`](save-editor.md) 4.2) is the area link lists, which it reads
from `BOF3.exe` (`ExeAreaLinks`). An install with no `BOF3.exe` has no list. The lists are on every disc, so
this task is one concrete piece of the effort above: read a table from the EMI it came from.

**Measured 2026-11-10, read-only** (the exe's link bytes searched for in `analysis/emi-jp`, the JP disc):

- Each area's link list is in **that area's own `AREAnnn.EMI`**, in the overlay section that loads at
  `0x801F2C00` (the "each AREA's `0x801F2C00` section" row of the table above). **191 of 192 lists are byte
  for byte the exe's.** The section's index varies (13 for 177 lists, 14 for 10, 9 and 3 for two each); the
  load address does not, so the address is how to find it.
- Area 5 for an example: `WORLD00/AREA005.EMI`, section 13, the links `0xDC` into the section.
- **Area 30** (the fishing spot): its 24-byte list was not found in its own EMI. Not chased.
- `exe_maps/psx-jp.tsv` already places 150 of the lists (149 identical through the map); the other 42 fall in
  the map's gaps.
- Not compared: the descriptors that point at the lists, the indirect links' alternatives (`+0x24`, `+0x28`),
  and any disc but the JP one.

**The task, two parts:**

1. **The knowledge map.** Record the lists' place for every held build: close the 42 gaps in `exe_maps/`
   (or say why a gap stays), settle area 30, and compare the US, EU and PSP builds' lists with the JP one's.
   The descriptor is the open part: `Area_Descriptors` is all pointer words and is filled from no disc
   ([`exe-import.md`](exe-import.md)), so say how a reader finds the list, its length (`+0x30`) and the
   alternatives inside the section without the exe's descriptor. [`area-entry.md`](area-entry.md) section 1
   takes the result.
2. **The entrance list on an install that is not from the PC.** The editor reads the lists from what a
   disc-built install holds: the cache's image `base\exe\data.bin` where the rebuild fills these ranges, or
   the area EMIs' sections where the cache keeps them. Find out which the cache has before choosing. Same
   rule as today: read at run time, nothing of the table in the repository. Done when the editor's Position
   list on a PSX-only and a PSP-only install equals the list a PC install gives for the same areas, with the
   differences between builds named.

**Not in this task:** the party table (`ExePartyTable`) has the same gap on a disc-built install and wants the
same treatment after it; the scripted arrivals stay out of the list.

### Outcome
_(2026-11-06) open; the measurement above, nothing built._
_(2026-11-10) the entrance task added above; measured, nothing built._

## I59 — Two battle repairs: Escape's enemy agility and the skills' turn priority

**Ask (2026-11-08, the owner):** after the review of Red Herring's notes, fix both, then put off: recorded here, nothing built.
**Kind:** game behaviour / battle. **Feasibility:** HIGH (each is a few lines behind a switch).   **Gated on:** the owner's word and the choice in the first item. Each needs a [`DIVERGENCE.md`](DIVERGENCE.md) entry when built.

**1. Escape's enemy agility (D182).** `Escape_Roll` `0x44A010` (`src/game/battle_e4.cpp`, PSX `0x80098278`) loops actors 3..10 and reads object `actor`, not `actor - 3`. So the fight's first enemies are skipped, and with three or fewer enemies only unused objects are read. On the PlayStation those reload as zero each battle, so the enemies' mean is 0 and the sum is wrong the same way on every console. On the PC they are static `.bss` and hold the agility of an earlier fight of four or more enemies (read in code, not measured). Red Herring's notes describe the PlayStation side as a truncated average. Two targets, and the choice changes the balance:

- **Match the PlayStation:** clear the unused objects at spawn, or read 0 for them. Ends the dependence on earlier fights and changes nothing else. Small fights stay as easy to leave as on the console.
- **What the code meant:** read `actor - 3`, the real mean. Escape gets harder in most small fights, on every release's terms. Objects 8..10 (past the eight enemies) stop being read as well.

The two divisors are D177's and do not change.

**2. Turn priority for skills.** `Battle_BuildTurnOrder` `0x4450E0` (`src/game/battle_damage.cpp`, PSX `0x801DAAB4`) gives a queued ability a bonus by comparing the whole byte at `NameTable_Abilities + 1` with 0, 1 and 3. The byte holds the class in its low nibble and the learn difficulty in its high nibble, so any difficulty above 0 loses the bonus. 97 of the 140 class 3 abilities lose it, and the counts are the same in `BOF3.exe`. The repair is to compare `kind & 0xF`. The PlayStation has the same test, so this departs from every release. Red Herring's `Mechanics/Battle/Turns.md` states the rule; that Capcom did not mean it is an inference.

### Outcome
_(2026-11-08) open; read, nothing built._

## I60 — The source layout's cleanup round: dissolve the files of ours

**Ask (2026-11-09, the owner):** at stage C of the source-layout round, "move whole, dissolve later"; and of the two calls carried from stage B, "handle them in the cleanup round".
**Kind:** tooling / source. **Feasibility:** HIGH (each step is gated by `codegen_same.py`).   **Gated on:** stage D's proof of the source-layout round ([`source-layout-round.md`](source-layout-round.md) 6).

Stage C found that 159 of the 336 group files stage B left were not shells: they hold code of ours. 158 moved whole into their folders ([`source-layout.md`](source-layout.md) 3; `crt_rest.cpp`, the runtime's, stays flat). What the cleanup round does with them, and what else waits for it:

- **A divergence's switch and its arming** (175 variables of ours in 89 files, most of them a switch: `battle_e5.cpp` is `g_store_ask_word` and the `PatchBytes` that arms DIV-0162, read by one function in `battle/dragon_cmd.cpp`): the variable goes beside the function that reads it, the arming into that file's `_Inject()`, after the group's self-test as it is now. The readers go from `.refptr` back to direct.
- **A self-test written in the file** (109 files, `gfx_flush.cpp` the first): the file becomes the group's fuzz file under that name.
- **The callee seams still in a file of ours** (36): to the file of the group's lowest function, as stage C did for the 28 in pure shells (`tools/retire_shells.py`).
- **A module of ours** (`widescreen`, `layering`, `dat_cache`, `msgbox`, the sound files, 37 that never held a function of Capcom's): stays a file; the six named `<group>_ours.cpp` get names of their own.
- **`-fno-auto-import`** (B3's measurement: every `refptr` exception row goes; a new baseline and a check of the DLL's data imports) and **the 34 register-allocation `inline` rows** (32 x86_64, 2 i686), both the owner's to accept there.
- **The mover's superseded fixes**: `tools/move_funcs.py` on `main` is group B3's; B5's (`df5c19ce`, `cff3a6a0`, `984b1478`) and B2's (`35518a3e`, `2e28ee7d`, `25f8d0eb`) are in the history but were lost at the merges, and none applies as a patch. Stage C did not run the mover; a round that does reconciles it first.
- **The two comment lines in `scenario_harness.cpp`** that keep its line numbers, the 12 group headers that still declare functions `symbols.gen.h` declares, the `<group>_callees.h` remnants, then **I48's comments** (stage E).

**First concrete step, when wanted:** a new gate baseline at the stage D tip; then one switch by hand (`battle_e5`'s) to fix the shape, and a tool for the rest.

### Outcome
_(2026-11-09) Run the same evening, before stage D, at the owner's word ([`source-layout-round.md`](source-layout-round.md) 5, "The cleanup round, I60, as run")._ `-fno-auto-import` is in and the `refptr` class is gone (the exception table 3,681 rows to 1,881 at the end, the baseline `slc1109\base3`); the 34 register-allocation `inline` rows are accepted (the owner); 41 more seams moved; four agents put each switch and its arming beside its reader (70 files); 39 files left as pure shells were retired, 119 files of ours stay. Both gates 0 differ, the three self-tests pass. **It found a regression of stage B's on `main`:** `IsEnabled` checks that ran before the bind they test - the reading row never armed, four opt-in switches stopping the game at start - repaired, with a guard in the hook layer that stops the game for the next one. **Left open:** a self-test written in a file of ours as the group's fuzz file (with I61); the five files whose arming runs before their self-test; the six `<group>_ours.cpp` names; the mover's reconciliation; the comment lines that hold line numbers and I48's comments (stage E).

## I61 — A fuzz table per unit file

**Ask (2026-11-09, the owner's call C2):** the fuzz files move whole beside their code; the split per new file is deferred.
**Kind:** tooling / source. **Feasibility:** MEDIUM.   **Gated on:** I60 (the written-in self-tests become fuzz files first).

A takeover group's fuzz file is one table driven by one harness object (`Group`: its regions, callees and recorders), and a group's functions now sit in several unit files. One fuzz file per unit file needs a registry that assembles each group's table from pieces at start-up, or a harness per unit file with the regions shared. The rows name functions by their `symbols.gen.h` declarations, so they work where they are; what the split buys is a reader finding a function's fuzz rows beside it.

**First concrete step, when wanted:** count the rows per (group, unit file) from `analysis/tu_moves.tsv`; pick the harness with the fewest shared regions (`area_harness`) and split one group.

### Outcome
_(2026-11-09) open; nothing built._

## I62 — Linux: the release under Proton, then a native build

**Ask (2026-11-10, the owner; issue #215):** a player asked for a Linux-compatible build; stage the two tiers so they are on hand.
**Kind:** platform. **Feasibility:** HIGH for tier 1 (a test pass, no code planned), MEDIUM for tier 2 (a round the size of the 64-bit build round).   **Gated on:** a Linux tester for tier 1; the owner's word, the renderer's remainder (I31) and the six calls for tier 2.

The staging is [`linux-round.md`](linux-round.md). Tier 1 runs the Windows release under Proton / Wine against a twelve-row checklist and documents the result; the one observation so far is issue #215's screenshot, where the launcher starts under UMU-Proton 10 and shows DIV-0102's message for an install not set up. Tier 2 is an x86-64 ELF of the 64-bit host: an operating-system seam, the window and input on SDL3, a second renderer backend beside Direct3D 11, the low-memory design probed on Linux, the stack switch under the System V calling convention, then the ten state-hash routes against the Windows 64-bit references. It is I33's portable platform layer taken up. A native launcher is a third tier, not staged.

**First concrete step:** send the checklist of `linux-round.md` section 2 to a Linux tester with the released zips, and read the `bof3x.log` that comes back.

### Outcome
_(2026-11-10) open; staged, nothing built or run on Linux._
_(2026-11-23, a staleness pass) tier 1 ran under Proton on 2026-11-10 and 2026-11-11 ([`linux-round.md`](linux-round.md) 2a to 2c; D411 and D412 fixed, PR #219). Tier 2 is built through wave C and on `main` (PRs #229, #259, #261, #262, #265, #270, #276): an x86-64 Linux ELF, the Linux launcher (I69), a CI job and a release tarball; the renderer is DXVK-native, not a second backend. Every run so far is headless; a person's look on a GPU and a real desktop is owed (group D3)._

## I63 — A second renderer backend: Vulkan or OpenGL beside Direct3D 11

**Ask (2026-11-10, the owner):** after the first Proton pass, consider a GL or Vulkan renderer; write the idea down.
**Kind:** platform / renderer. **Feasibility:** MEDIUM.   **Gated on:** the renderer's remainder ([`platform-layers-plan.md`](platform-layers-plan.md) 2.2), so the backend is written once against what that round leaves; the owner's call on the API ([`linux-round.md`](linux-round.md) section 6, call 1).

**What it is for.** A native Linux build (I62's tier 2) has no Direct3D, so it needs this. Proton does not: the first pass ([`linux-round.md`](linux-round.md) 2a, 2b) drew the game right through DXVK once the shaders stopped being compiled at start-up (D411), so Direct3D 11 was never the fault there. On Windows the gain is small - a path for a machine whose Direct3D 11 driver is poor - and the cost is a second backend to keep equal.

**What exists.** The game records a frame and `render_shim.cpp` (1,347 lines) hands it to `render_d3d11.cpp` (1,159 lines): pre-transformed vertices, no depth test, no culling, one scene shader with a dual-source-blend variant (DIV-0160), a present pass, the SatPixie filter's five shaders, texture page uploads, and the readbacks the harness's shots use (`fb_grab.cpp`, `gfx_snapshot.cpp`). The ten shaders are HLSL, now compiled at build time by `tools/compile_shaders.py`; a second backend needs them in its own form (SPIR-V or GLSL), by a translator at build time or by hand.

**The choices.** SDL3's GPU API (proposed: SDL3 is already built in; one backend reaches Vulkan on Linux and Direct3D 12 or Vulkan on Windows; whether it covers dual-source blending and the readbacks is the first thing to read); OpenGL 3.3 (simple, reaches old hardware, one more shader dialect); Vulkan by hand (the most code for nothing the other two lack here).

**First concrete step:** write down the interface `render_shim.cpp` asks of the backend ([`linux-round.md`](linux-round.md) stage LA4), read SDL3's GPU documentation against it - dual-source blend, the staging readback, dynamic vertex buffers - and build the present pass alone on the second backend on Windows, compared with Direct3D 11's frame for a recipe's shots. Direct3D 11 stays the Windows default until every route's shots match.

### Outcome
_(2026-11-10) open; nothing built._
_(2026-11-18) the Linux build took DXVK-native ([`linux-round.md`](linux-round.md) 6, call 1); the owner asked for a Vulkan / Direct3D 11 toggle on Windows, staged by the same road in [`vulkan-toggle-round.md`](vulkan-toggle-round.md). Nothing built._
_(2026-11-18, the owner) SDL3's GPU API is kept for an away day, when the machine is free to compare as many routes as possible for the same picture. Read in SDL 3.4.16's source that day: its backends are Direct3D 12, Vulkan and Metal, with no Direct3D 11 (`src/gpu`); its Direct3D 12 backend asks resource binding tier 2 (`SDL_gpu_d3d12.c:8664`), where today's renderer accepts feature level 10_0; `SDL_gpu.h`'s blend factors have no second-source factor, which DIV-0160's draw uses. So it is a second renderer beside Direct3D 11, not a replacement, and the dual-source draw must be made another way. First step that day: the present pass alone and the dual-source draw on SDL's GPU API, then every recipe's shots against Direct3D 11's._
_(2026-11-27) I75 (Android) needs this backend and cannot take DXVK-native's road as Linux did; with I73 (macOS) and a Raspberry Pi that makes three users. Nothing built._
_(2026-11-28, the owner's word to start) stage S1 of [`sdl-gpu-round.md`](sdl-gpu-round.md) is built on the Linux laptop, branch `feat/renderer-sdl-gpu`: `render_sdlgpu.cpp` behind `BOF3X_RENDER_API=sdlgpu`, Direct3D 11 still the default. The dual-source draw is made as two draws under fixed blends. Five recipes' shots are byte-equal to Direct3D 11's on llvmpipe (but one shot of `shop_ab`, whose text is timed by a sound); on the laptop's Radeon they differ by one step in the draw by texel, and two runs of one build can differ on a small block of pixels, which is open. The SatPixie look is drawn. Not built: Windows, a launcher setting. Not seen in a window yet. D442 (the quick menu's, a stop at the title's load on Linux) was found and fixed on the way._

_(2026-11-29) stage S2 is measured on the laptop: the block fault was traced and avoided the evening before; the SatPixie look is Direct3D 11's picture to one step on at most 210 pixels of a shot (the GLSL's remainder made what FXC compiles `fmod` to); the wide picture, scales 1 to 3, the movies and the in-between picture are byte-equal on llvmpipe; both backends pass the same window tests on a headless Mutter, the laptop's own session being locked, so the owner's eye on a real window is owed. Next: S3, Windows._

_(2026-11-30) S3 is run on Windows and the branch is merged (PR #302). Stages S4 (the launcher's setting) and S5 (the Pi, Android, macOS) are staged in [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md); nothing of them is built._

## I64 — A sequencer truer to the PlayStation's

**Ask (2026-11-11, the owner, in the disc-patch round's call 5):** frost had a good idea, a more true-to-PSX sequencer; write it down as an idea for later.
**Kind:** audio / platform. **Feasibility:** not assessed.   **Gated on:** frost's own description of the idea, which is not in this repository; nothing here says what "truer" covers until it is read.

**Why it came up.** A romhack's patched disc can change a sound bank ([`romhack-mods.md`](romhack-mods.md) 8, M4: area 154's sample body, seven sectors). The PC keeps a bank as WAV built from the disc's samples, so a changed bank is a rebuilt bank, and what plays it is the port's own path. The disc-patch round does not carry a changed bank; it counts it in the mod's report. A sequencer that reads the disc's bank and sequence as the PlayStation did would take such a change as data.

**First concrete step:** read frost's notes on it (his repositories are public: the workspace `raulcorreia7/bof3`), and write here what it changes against `src/audio/`'s sequencer.

### Outcome
_(2026-11-11) open; nothing built._

## I65 — The title menu's third row as a custom menu of quality-of-life toggles

**Ask (2026-11-12, the owner, answering the New Game round's question A2):** "My intention is to later change the start screen config menu into a custom menu with QoL toggles accessible from within the game. For now though, it can stay a copy of the regular config screen."
**Kind:** menu / uplift. **Feasibility:** not assessed.   **Gated on:** the New Game round ([`new-game-round.md`](new-game-round.md)), which puts the regular options screen back in the New Game sequence and so frees the title's third row (the port's own, DIV-0014) for another use.

Nothing is designed: which toggles, whether they are the launcher's switches or a set of their own, and where "inside the game" the menu opens are the owner's to say.

### Outcome
_(2026-12-12) built, not played: DIV-0258, [`config-pages.md`](config-pages.md). The owner's calls of the day chose the rows (QoL: smooth motion, the filter as PC / PSX / CRT, instant text, learnable skill names; Cheat: EXP, zenny and faerie speed as 0 / 1 / 5 / 10, Perfect Steal, Perfect Learn, Enemy Info), the page buttons (three on the title's third row, four in play), and "Disabled: xxx" on a row that cannot change._

## I66 — Solo character: a champion whose record is at 0 HP when a battle starts

**Ask (2026-11-12, the owner, on the combat half's hand-back):** "I think the Mikba fight is the 0hp Rei fight. For that one, yeah, let's let Rei start dead, and make an idea to maybe handle it differently."
**Kind:** gameplay / mode (DIV-0228 `SoloCharacter`). **Feasibility:** not assessed.   **Gated on:** the solo-character round's play ([`solo-character-round.md`](solo-character-round.md) 6d).

**What is built.** Chapter 8's `Scena08_Scene11` leaves record 4 at 0 HP with status `0x6000` (read by group CB, [`solo-character-combat.md`](solo-character-combat.md)). A champion alone at 0 HP would lose at the battle's first frame, so `SoloBattle_Arm` stands the mode down for that one battle: the game's own party fights, and the champion starts dead as the original has it. Which fight that is has not been measured; the owner thinks it is the Mikba fight.

**What the fight is, from the owner's play of it (2026-11-12, the route `mikbaFight`):** "it prompts to choose characters, then the fight starts with rei dead. I waste a little time with a dragon, then revive Rei just so you can see how rei immediately transforms (he is not under control during the fight unless he dies first). then I finish the fight. It prompts for party again after the fight is over." So a revived champion here would not be the player's to command; any other way of handling the fight has to answer that first.

**What could be different** (nothing chosen): the champion revived to fight alone, at 1 HP or at full; the champion revived by the party's first turn; the fight skipped or won for a solo run. Each changes what the story's scene meant by the 0 HP.

**First concrete step:** a save before that fight with record 4 as champion, to see what the stand-down plays like and confirm which fight it is.

### Outcome
_(2026-11-12) open; the stand-down is what is built._

## I67 — Increased mapping to allow xdelta cross-disc conversions

**Ask (2026-11-13, the owner):** after the measurement of whether a romhack's patch of the US disc could be read without that disc: "lets document it as idea for increased mapping to allow xdelta-cross-disc conversions".
**Kind:** mods / tools. **Feasibility:** measured, not built ([`disc-patch-round.md`](disc-patch-round.md) 11.6).   **Gated on:** the owner's call that a per-patch list of offsets is within rule 1; a US 1.0 image, to measure that disc.

**What it is for.** A `disc-patch` mod needs the exact disc its patch was made against (US 1.1 for the Definitive Edition): an xdelta is its author's literal bytes and instructions to copy ranges of that track. Where a change lands is already the same on every install; reading the patch is what ties the mod to one disc. A player with a PSP disc alone, a European disc, or the other US revision cannot build it.

**The idea.** A list made for one patch and one other disc - (US offset, length) to (that disc's offset) - built where both discs are, shipped as numbers beside the known patches (`data/mods/known.toml`), and used by the builder in place of the US track for the ranges the mod carries. It is not the image map (`exe_maps/`): the encoder copies from wherever it found a match (63% of the text sections' bytes come from another section than the one written), so the list follows the patch, not the game's layout. The proof is exact: the layers must be the same bytes as the US-disc build's.

**What the measurement says** (the Definitive Edition 1.4 against the European PlayStation and PSP discs): all 58 enemy tables and both pages are reachable; of the 284 distinct lines the patch changes, all but those holding one 28-byte run; 87% of the 2,478 changed table-number bytes are the patch's own. Open: 127 table bytes in runs that change a table's length, which the builder places today by comparing the whole US section with the patched one (`unmoved_section`) - the patch's own copies would have to give that alignment - and 113 / 79 copied table bytes not yet looked for elsewhere on the disc.

**First concrete step:** a sparse decoder in `tools/vcdiff.py` (a window's target ranges from a source that answers only for listed ranges), and `m7_trace.py`'s provenance made into the list's builder; then the enemy tables and pages alone from a European disc, compared byte for byte with the US-disc build.

### Outcome
_(2026-11-13) open; measured, nothing built._

## I68 — The music staging buffer against the tick

**Ask (2026-11-13, the owner):** after the state-hash A/B of the frame-interpolation prototype: "a note / idea to look at the music buffer next".
**Kind:** audio / tools. **Feasibility:** measured, not built ([`frame-interpolation.md`](frame-interpolation.md) section 5).   **Gated on:** nothing.

**What was measured.** `Music_Staging` (17 pages from `0x7CD000`) is refilled by wall time from `Sound_Tick` in WinMain's wait loop, not by the frame count. Two runs of one route with nothing changed disagree on those pages at a few ticks (the shop route: 6 of 3,137), so `statehash.py check` compares them only where the references happen to agree. With `BOF3X_INTERP=1` the same pages differ at more ticks (shop 21, bossAndFlash 10, combat 1, bridgeWalk 0): the in-between's present sits between `Sound_Tick` calls. Every other page was identical on all four routes.

**The questions.** (1) Is the moved refill audible - a late refill is an underrun, and nobody has listened. (2) Should the staging buffer be in the state hash at all: it is noise in every proof today, and a skip-list entry or a refill tied to the tick would make it a clean page. (3) Does anything the game computes read the buffer's fill state (it should not; not checked).

**First concrete step:** a WAV A/B of one music-heavy route with the switch off and on ([`wav-dump.md`](wav-dump.md)), and the owner's ear on the same route; then read `Sound_Tick`'s refill condition and decide between the skip list and a tick-tied refill.

### Outcome
_(2026-11-14) Question 2 answered in the tool; 1 and 3 open._ `tools/statehash.py check` and `diff` count the 17 pages wholly inside `Music_Staging` (`0x7CD000`..`0x7DD000`) on a line of their own and never report them; `--timing` compares them as before ([`state-hash.md`](state-hash.md) section 2). The committed skip list already named the buffer (`0x7CC378 73728`), but the proof runs take no skip list, and the per-tick noise rule cannot hold a page written on the sound card's clock: of three runs the one under test stands alone at some ticks where the references agree. On the prototype's four stored routes (two runs off, one on): with `--timing` combat, shop and bossAndFlash fail on those 17 pages alone and bridgeWalk passes; without it all four are identical on every compared tick. No hash format change, no reference re-recorded, no game code changed.

Question 1 (audible?) by arithmetic only, **not heard**: half the ring is `0x12000` bytes, 418 ms at 44,100 Hz 16-bit stereo, and an in-between's present holds one `Sound_Tick` back by milliseconds; the higher count with the switch on is a refill crossing a tick boundary more often, not a late one. The WAV A/B and the owner's ear are still owed. Question 3 (does the game read the fill state) not traced.

_(2026-11-13) open; measured, nothing built._

## I69 — One launcher for Windows and Linux

**Ask (2026-11-19, the owner):** estimate and write up a launcher that works on either Windows or Linux.
**Kind:** platform / launcher. **Feasibility:** HIGH for stage P0 (the model on the OS seam, a launcher with no window), MEDIUM for the windows.   **Gated on:** P0 on nothing, and the Linux round needs it ([`linux-round.md`](linux-round.md), "Stages LC and LD, staged as one round", group C7); the windows on the owner's four calls ([`launcher-portable.md`](launcher-portable.md) section 7), the first of which is the toolkit.

The estimate is [`launcher-portable.md`](launcher-portable.md). Measured: the launcher is 13,501 lines, of which 6,818 (the settings model, the save editor's format core, the exe image) hold no window call and carry over, and 6,683 with a 672-line dialog resource (21 dialogs, 349 controls) are Win32. Nothing on Linux reads `bof3x.ini` today: the launcher turns it into the environment the engine reads. Proposed: one set of windows drawn by Dear ImGui on SDL3's renderer, which the launcher already links; [`launcher-settings.md`](launcher-settings.md) section 2 turned that library down when the panel had twelve controls and SDL3 was not in the launcher. About 5,700 new lines in seven stages, two waves and three looks by the owner.

**First concrete step:** stage P0 with the Linux round's wave A; then P1, the frame and one page, for the owner's look before any other page is written.

### Outcome
_(2026-11-19) open; staged, nothing built._
_(2026-11-20) stages P0 to P6 built: the drawn launcher is `bof3x-launcher` on Windows and Linux, and the Win32
dialogs are gone ([`launcher-portable.md`](launcher-portable.md) sections 9 to 14). Owed: a hand on the window, the
release on a clean machine._
_(2026-11-23, a staleness pass) merged as PR #267 (2026-11-20). The owner's hand that day: every toggle in place, the Jukebox heard. Still owed: [`STATUS.md`](STATUS.md), the cutover's paragraph._

## I70 — `BOF3.exe` out of the player's run

**Ask (2026-11-19, the owner):** "remove the original exe from any post-install player usage."
**Kind:** platform / install. **Feasibility:** HIGH: a disc-built install already plays without the file, and the cache's image holds `.data` on every install kind (DIV-0212).   **Gated on:** the owner's five calls ([`exe-retire-round.md`](exe-retire-round.md) section 7); the Linux round's wave A on `main`, since it moved the code this changes.

The staging is [`exe-retire-round.md`](exe-retire-round.md): fifteen places read or test the file after install today (the launcher's hash and key table at every start, the engine's copy of `.data` and five checks, four tests of its presence that mean "a PC install", the save editor's tables, the importer's copy into the game folder), in seven groups. Kept: the importer reads it as a source, the hosted build runs inside it, and the engine's reader stays behind `BOF3X_EXEFILE=1` for the developer's runs. It also gives the save editor its entrance list and party table on a disc-built install (I58's next step).

**First concrete step:** done: the owner's five calls (2026-11-19, all as proposed) and groups X1 to X6 the same day.

### Outcome
_(2026-11-19) built on the local branch `exe-retire/round`, not merged to `main`, not pushed: X1 to X6 ([`exe-retire-round.md`](exe-retire-round.md) "As run"; DIV-0241, DIV-0242, DIV-0212, DIV-0100 and DIV-0102 amended, D432). A player's start reads no `BOF3.exe`; the save editor's entrance list and party table on a disc-built install came with it. Not run: the ten state-hash routes, X7 (the proof that nothing opens the file), the Sources page's window, the save editor's window. Not played._
_(2026-11-23, a staleness pass) merged as PR #266 (2026-11-20). The ten routes ran that day on an install with no `BOF3.exe` and with a wrong-bytes one beside the game, each as before the round but for known noise pages (round doc 9a); the owner checked the Sources page's window, the save editor's window and the Jukebox on a game folder with no `BOF3.exe`. Not played._

## I71 — Faerie development speed: a Cheats slider

**Ask (2026-11-21, the owner):** "a slider to add to the cheats area - 'Fairy Development Speed' 0-10, where the number is a multiplier against the combat count change (0 would be 'no development', 10 would be 10 times faster)"; written up "for later".
**Kind:** game behaviour (a cheat of ours, for any install). **Feasibility:** HIGH: every reader is in source of ours.   **Gated on:** nobody.

Where it came from: the Definitive Edition's readme says the village progresses much faster, and the 1.4 patch holds no such change ([`romhack-mods.md`](romhack-mods.md) 9). This is our own switch, as DIV-0226 is for that readme's Examine line; it needs no mod.

### What already exists
- The village's clock is `Game_BattleCount` (`0x904134`, plus one a battle, one writer: the battle case of `GameMode_Field`, `src/game/core/transition.cpp`). A village step asks for the battles since a saved stamp: `Game_BattleCount - stamp` against a threshold, or divided by one. About 25 such reads, all in `src/game/community/` (`commu_sim.cpp` 18, `commu_tail.cpp` 4, `commu_board.cpp` 3, counted by `grep` 2026-11-21).
- The Cheats page and its ini keys ([`cheats.md`](cheats.md)), `cheat.exp` among them as a number a player sets.
- The count's other readers, which this must not move: effect kind `0x65` (a multiple of 5), `FieldTrigger02` (the count shown in a message), and `title.cpp`'s item stamp. The master's test in area 50 reads its own byte (`0x9045FB`, to 30, cleared by a rest), not this count.

### What is missing
- One helper for "battles since a stamp" that every village read goes through, giving the difference times the slider. 1 is the release and the default; 0 gives 0 always, so nothing develops; 10 makes a step of 20 battles one of 2. Not a change to `Game_BattleCount`, and nothing new in the save: the stamps stay in real battles.
- Two places that are not a difference from a stamp. `Field_AfterBattleTally` (`src/game/field/field_6.cpp`) adds one a battle to `Commu_ClearBuildBattles` toward a story flag's threshold (20, 40 or 60 less a bias, at least 5): it would add the slider's number. And `Commu_StampCulture` is pushed up by one a battle while a building has no resident, to hold its clock still: under a multiplier that must stay a full hold.
- A choice to record in the ledger entry: a change of the slider in a game already under way rescales the wait in progress (15 battles held at 1 read as 150 at 10, so several steps can come at one visit).
- The control ("Faerie development speed", 0 to 10), its ini key and environment name, the line in `cheats.md`, a `DIVERGENCE.md` entry (Extension, off by default at 1), and the community fuzz groups run with the slider at 1 (no difference) and at another value.

### First concrete step
Read each of the 25 sites and sort them: a plain difference, a quotient that then moves its stamp (the remainder must not be lost or counted twice), or one of the two counters above. The helper's form follows from the quotient sites.

### Outcome
_(2026-11-21) open; written up at the owner's word, nothing built._
_(2026-11-21, later) built on the local branch `cheats/faerie-speed`: `cheat.faerie` / `BOF3X_FAERIE`, DIV-0243. The catalog is [`cheats.md`](cheats.md) section 9: fifteen rows, not 25 sites (the rest are writes of a stamp). The two set apart came out differently from the note above: the clearing and building counter adds the slider's number, and the hold of an empty room needs no change at all (one a battle holds the difference at any speed). Found on the way: the two shop levels are added in a byte, which a speed above 1 would wrap within one absence; above 1 the steps stop at the byte. The owner's call the same day: the Definitive Edition sets the speed 5 and the learn switch, as the behaviours `FasterFaerieVillage` (DIV-0245) and `ExamineAlwaysLearns` (DIV-0244) in its `needs`. Not played._
_(2026-11-23, a staleness pass) merged as PR #273 (2026-11-21). No play of it is recorded in [`owner-review.md`](owner-review.md)._

## I72 — The Shisu ingredients in Parch's shops, under the no-fail minigames box

**Ask (2026-11-21, the owner):** "I think we also had an idea to update the parch shop as part of the 'no fail minigames' checkbox, so lets add that idea too." No earlier note of it was found in this file (searched for the town's and the minigame's names, 2026-11-21); this is its first record.
**Kind:** game behaviour (a cheat of ours, for any install). **Feasibility:** MEDIUM: one unknown, which shop record each Parch seller reads.   **Gated on:** the owner's choice among the three forms below.

Where it came from: the Definitive Edition's readme says a town's store sells most of the minigame's ingredients, and the 1.4 patch holds no such change ([`romhack-mods.md`](romhack-mods.md) 9; the owner saw none in play). The no-fail box (`cheat.no_fail`, DIV-0188, [`cheats.md`](cheats.md) 7) already gives the Shisu minigame its best prize; ingredients on sale in the town take the fetching out of it too.

### What already exists
- `Shop_Records` (`0x658930`, [`tables.toml`](../tables.toml) `shop_records`): 23 bytes a shop, a count and at most 11 (category, item) pairs; the shop number is the touched object's `+0x1C` (`ShopMode_Begin`, `src/game/shop/shop_mode.cpp`). Measured on the US disc 2026-11-21: 40 records stocked, 14 of them full, 10 all zero, and no record lists any of the four ingredients.
- The four ingredients are consumables with ids of their own; three of them have a price of 0 in the item table (measured the same day). The values stay on the player's disc, not here (rule 1).
- The owner's play (2026-11-21, area 130): the town's item seller lists 11 items, so it is full; its weapon seller lists 9.
- `Cheats_MinigameNoFail()` and the box on the Cheats page.

### What is missing
- Which records the two sellers read (the object's `+0x1C` in area 130 and its neighbours; a `peek` at `0x929EC3` with a shop open settles it).
- A form, the owner's to pick: (a) with the box on, the item seller's list is the ingredients in place of four of its own items; (b) the two free slots of the weapon seller take two, which is not "most"; (c) a list of our own built at `ShopMode_Begin` for that shop number, the record left alone - the only form that can hold the seller's 11 and four more, and it needs the shop screen checked for a list past 11 rows (not read).
- A price for the three that cost 0, or the choice to sell them for nothing.
- Whether a list of four item ids in our source is within the owner's rule on game data in code (ids, not Capcom's table values; a choice of ours, as a shop's stock would be).
- A `DIVERGENCE.md` entry or DIV-0188 amended, and a line in `cheats.md`.

### First concrete step
The `peek` above with each Parch seller open, then the owner's pick of (a), (b) or (c).

### Outcome
_(2026-11-21) open; written up at the owner's word, nothing built._

_(2026-11-21, later) built, form (a), the owner's pick: "I think we should replace the first 4 items (vitamin, antidote, eye drops, panacea)". The seller's record is 36, found by its list and not by a `peek`: of the stocked records it is the only one of 11 entries that opens with those four (`tools/tables.py export shop_records`, the owner's install). `ShopMode_Begin` puts the four ingredients in the record's first four pairs when the box is on and the area is 130, and puts Capcom's four back when record 36 next opens anywhere else (DIV-0188's amendment of the day; [`cheats.md`](cheats.md) 7). The item ids are the four `Shisu_Result` already names. The price, the owner's word the same day: "set those 3 to 1z when the minigame cheat is enabled (just so they have a purchase price)" - three of the four have a base price of 0, and `Shop_ScalePrice` already sells a 0 for 1 zenny in the list, the detail and the purchase, so nothing is written; `Shop_SellPrice` buys them back for 0. Seen by the owner the same day: "looks right, and all the items are purchaseable". Record 36 is placed in area 130 alone (every area's placement script walked, DIV-0188's amendment); the records placed in more than one area are 0, 1 and 32._
_(2026-11-23, a staleness pass) merged as PR #272 (2026-11-21)._

## I73 — A native macOS build

**Ask (2026-11-23, the owner):** asked whether the Linux install can be done on a Mac (it cannot: the release is an x86-64 Linux ELF), then: "lets add macOS to the ideas list".
**Kind:** platform. **Feasibility:** LOW: nothing is measured on a Mac and the project has none on hand.   **Gated on:** a Mac to build and run on (the owner's, a tester's, or a GitHub `macos` runner for the build half); the Linux round's group D3, so the Linux build has been seen by a person first.

Both earlier rounds named macOS and left it out of scope ([`x64-build-round.md`](x64-build-round.md) section 1; [`linux-round.md`](linux-round.md) section 8). Until a build exists, a Mac player's roads are the Windows release under Wine or CrossOver, as Proton runs it on Linux ([`linux-round.md`](linux-round.md) sections 2 to 2c), or a Linux virtual machine; neither has been tried by anyone the project knows of.

### What already exists
- The Linux round's work, which is most of a second POSIX system: the OS seam with a POSIX backend (`src/os`), the window, keyboard, pad and sound on SDL3, the drawn launcher from one source (I69), every source file compiling for x86-64 Linux with `long` fixed-width, the stack switch under the System V calling convention, and paths and case handled for a case-sensitive file system.
- The importer is Python and `tools/make_release.py --linux` already packs a release with no Windows part.
- The narrow image's one demand on a system, written down when it was designed: a program may map memory below 16 MB and below 4 GB; "on macOS the default `__PAGEZERO` covers the low 4 GB and the linker can shrink it" ([`x64-build-round.md`](x64-build-round.md) section 1). Stated there, not probed.
- SDL3's GPU API has a Metal backend (read in SDL 3.4.16's source for I63, 2026-11-18).

### What is missing
- **A build target.** A Mach-O link of the 64-bit host: as written on 2026-11-23, the linker flags that place the image and shrink `__PAGEZERO`, the equivalents of the narrow ELF's `-Ttext-segment` and `MAP_FIXED_NOREPLACE` choices ([`linux-round.md`](linux-round.md), "Stage LA as run"); since the owner's call of 2026-11-30 (Outcome) it is the based image's link instead, position-independent as the based ELF is since the wide-image round's stage D, which removed the narrow ELF's `-Ttext-segment` link ([`wide-image-stage-d.md`](wide-image-stage-d.md) 3c, WD2-k); an app bundle or a plain folder, code signing and notarisation for a download that Gatekeeper lets start.
- **The picture.** macOS has neither Direct3D nor Vulkan. Three roads, none read: DXVK-native over MoltenVK (whether DXVK-native builds and runs there at all is the first question); SDL3's GPU API on Metal, which I63 keeps for an away day and which lacks a second-source blend factor for DIV-0160's draw; a Metal backend by hand. Whichever I63 takes decides most of this entry.
- **The processor.** Every Mac sold since 2020 is ARM64. Either the x86-64 build under Rosetta 2 (the least new code; whether a translated process may map the low 4 GB is not known), or an ARM64 build: the asm pairs the 64-bit round's policy allows ([`x64-build-round.md`](x64-build-round.md) section 3) and the stack switch each want an ARM64 form, and no ARM64 build of the tree has been tried on any system. Not known and to be read at the source, not assumed: whether macOS lets an ARM64 process shrink `__PAGEZERO` below 4 GB at all. If it does not, a native ARM64 build waits for the wide image (I53) and Rosetta is the only near road.
- **The conversions.** The PSP install's sounds and the PC movie's repair take the player's `ffmpeg` as on Linux (I36).
- **The proof.** The ten state-hash routes against the 64-bit references, `music_heard.py`, a quicksave and its load, as wave B ran them for Linux, and then a person's look.

### First concrete step
Two probes, neither needing game data: (1) `tools/linux_probe/linux_tree.py`'s method pointed at a macOS target on a GitHub `macos` runner or a Mac - how many of the source files compile, and the list of those that do not with a reason each; (2) the low-memory probe of [`linux-round.md`](linux-round.md) stage LA rebuilt for macOS with a shrunk `__PAGEZERO`, run as x86-64 under Rosetta and as ARM64, reporting whether pages at `0x60000` and at the image's base map, read and write. The second probe's answer for ARM64 sorts the roads above.

### Outcome
_(2026-11-23) open; written up at the owner's word, nothing measured or built._

_(2026-11-30) The second probe is run, on GitHub's `macos-15` and `macos-15-intel` runners ([`platform-probes.md`](platform-probes.md) 3). ARM64: every form with a `__PAGEZERO` below 4 GB is killed at start, and the kernel's source has the rule (`mach_loader.c`, `load_machfile()`), so a native ARM64 build waits for the wide image (I53). x86-64, linked with a 16 KB `__PAGEZERO` and not PIE: the image at both bases, low code by `rel32` and by thunk, the stacks and the arena all pass, on Intel and under Rosetta; under PIE the slide takes the low end. Not measured: macOS 26, a hardened build, the tree's compile. **The owner's call, the same day: no Rosetta build; the Mac build is native ARM64**, on the based image ([`wide-image-round.md`](wide-image-round.md)), after that round and the x87 rewrite._

_(2026-12-04) The based image is every 64-bit build's since the wide-image round's stage D (PR #320; its end proof open): the based ELF links PIE on Linux, and the narrow image this entry first assumed is removed from the source ([`wide-image-stage-d.md`](wide-image-stage-d.md) 3b, 3c). The order stands (stage D doc, call 4): the x87 rewrite (I75 step 1), then this build, then a beta. Nothing is built or run on a Mac._

_(2026-12-13) Staged as a round at the owner's word: [`macos-round.md`](macos-round.md), DRAFT. Its ten calls are not answered and nothing is launched. The first probe of "First concrete step" (the compile list for a Mac target) is still not run; it is that round's unit M0-l._

_(2026-12-16) Wave M0 ran on 2026-12-14 (PR #369): 844 of 859 files compile for the Mac, M0-l. The owner answered the round's last nine calls on 2026-12-16 ([`macos-round.md`](macos-round.md) 6); wave M1 is not launched._

_(2026-12-17) Wave M1 launched at the owner's word and ran the same day on the branch `macos/m1`, not merged to `main` ([`macos-round.md`](macos-round.md), "Wave M1 as run"). On GitHub's `macos-15` runner: 859 of 859 files compile for the Mac; the player's launcher links and runs with no window; the game links (814 objects, ad hoc signed by the linker) and starts, with no game data, as far as its stop by name for the missing install, the start order, slide 0, the window, the `__PAGEZERO` test and the 16 KB layout passing. Nothing has drawn a frame, played a sound or run with game data on a Mac. Wave M2, the first run on the owner's Mac, is not launched._

## I74 — Bug reports with a state attached

**Ask (2026-11-26, the owner):** asked what the state-by-name change (I54) opens up; of the answers, chose this one to write down so it is not forgotten: a player on a release build sends a quicksave with a report, and a developer's build loads it at the same frame.
**Kind:** tooling / support. **Feasibility:** MEDIUM: the load across builds is built; what a report may carry and what a developer's build accepts are not.   **Gated on:** the state-by-name round merged (PR #290); the owner's call on what a report may carry (below).

Before the round a quicksave loaded in the build that wrote it and in no other ([`quicksave.md`](quicksave.md) 4), so a player's file was of no use on a developer's machine: the release's build had to be fetched and the fault found there, with no debug build and no changed source. After it, a take at one of fifteen yield sites loads in another build - another width, another system - and plays on to the same state hashes ([`state-by-name-proof.md`](state-by-name-proof.md)).

### What already exists
- The portable quicksave (format 2) and its proof across builds, widths and systems (I54's round).
- `tools/quicksave_check.py qsinfo FILE`: a file's header, its build stamp, whether it is portable and why not, its `TASKS` record and its settings lines - what a developer reads first.
- The save half: any quicksave starts with a plain save that every build loads, and a refused file is offered as that save (tier 0). So a report's file is never useless: at worst it is the save, not the frame.
- The crash reporter (I11) and the log, which a report carries today.

### What is missing
- **Rule 1.** A quicksave is the game's memory: the image, the pool, the loaded area's data. It is game data and may not go into the repository, an issue, or any public place. Either a report's file travels privately, or a report form is made that carries state only - the region table says which bytes are state, and I45's smaller file is the same work. The owner's call; nothing here is decided.
- **Trust (I46).** A developer who loads a stranger's quicksave loads native memory. The portable road reads no stack, which is most of the danger gone, but the span is still taken as written. I46's review comes before this is offered to players.
- **The developer's build is rarely the release's twin.** A portable load wants the same set of bound functions ([`state-by-name-proof.md`](state-by-name-proof.md) 1): a build that takes over one more function refuses the file, "another build (other functions bound)". A developer's build of the release's commit loads it; a build of today's `main` may not. Either the fix is first found on the release's commit, or the fingerprint's rule is loosened by a converter (not designed).
- **The take must be at a site.** Fifteen sites cover 99.9 % of the census's frames, but a fault is often not at an ordinary frame: a take inside a scene script's sleep or a battle's wait is not portable (the round's section 8 list). Each site added there widens what a report can hold.
- **The player's install.** The file is refused across languages and music sources (I47), and the settings' fingerprint is in the header: a developer needs the same language layer, sources and settings, which `qsinfo` names but nothing sets up.
- **The player's side.** Nothing tells a player to press F6 before reporting, or where the file is.

### First concrete step
No code: take a quicksave on a released build at an ordinary frame, carry it by hand to a developer's build of the same commit with debug information, load it, and write down every step that had to be done by hand. That list is this idea's design. Then the owner's call on rule 1.

### Outcome
_(2026-11-26) open; written up at the owner's word, nothing measured or built._

## I75 — Android: an ARM64 build, then an app

**Ask (2026-11-27, the owner; issue #292, from discussion #291):** a player asked whether an Android port is planned. Investigate what it needs and write it down. The owner's two guesses: that it is much like the SDL3 graphics layer (I63), and that it may want the wide image (I53). The owner has a Raspberry Pi 4 (4 or 8 GB) and asks whether it serves as a test bed.
**Kind:** platform. **Feasibility:** LOW: it is two ports in one (a new processor and a new kind of system), neither has been built on any machine, and four of its answers are probes not yet run.   **Gated on:** the Linux round's group D3 (a person's look at the Linux build first); the two probes below; the owner's call on the renderer (I63), which this entry needs more than any other does.

**The short answers.** (1) Yes, the renderer is the same question as I63, and Android makes it harder to put off: Linux could take DXVK-native and did, and Android very likely cannot. (2) The wide image is not needed if two probes pass; if the low-memory probe fails inside an Android app, the wide image is the only road, and the port waits for I53. (3) The Pi 4 is a good test bed for the larger half (the processor) and no test bed for the other half (the app).

### The two halves

A phone differs from the Linux desktop build in two ways that do not depend on each other, and each can be built and proved alone:

- **The processor: ARM64.** Every build so far is x86. This half is the same work a native ARM64 Mac wants (I73) and it is what the Pi tests: an ARM64 Linux build of the tree as it is, same SDL3, same launcher, same importer.
- **The system: Android.** An app is not a program started from a folder. This half can be built for x86-64 Android and run in the emulator on a desktop, with no ARM64 code at all.

The join of the two is the phone build. Doing them apart keeps each fault on one side.

### What already exists
- The Linux round (I62): the OS seam with a POSIX backend (`src/os/posix`, 25 files), the window, keyboard, pad and sound on SDL 3.4.16, which has an Android port of its own; the drawn launcher on Dear ImGui (I69); a case-sensitive file system handled; `long` fixed-width.
- The game's own movie decoders (DIV-0205) and minimp3 (DIV-0091): no system codec is asked for.
- The narrow image's rule written as code: `Low32()` is a `Fatal` at or above 4 GB (`src/common/image_base.h:159`), so a placement the design missed stops with the caller's name. (2026-12-04: the narrow 64-bit image is retired; in the based image `Low32()` is a `Fatal` outside the 4 GB window, [`based-image-design.md`](based-image-design.md) 3.2.)
- The state hash, the ten routes and the 64-bit references: the proof an ARM64 build is held to.
- `tools/linux_probe/` (the low-memory probe, the tree compile): the method of both first steps.

### What is missing: the processor half (measured 2026-11-27 at `main` `8d4f7728`)

- **No ARM64 line exists.** `grep -rlE '__aarch64__|__arm' src cmake CMakeLists.txt` finds nothing.
- **The x87 blocks.** `python3 tools/width_census.py --counts`: 207 live `asm` blocks in 82 files, of them 111 x87 in 46 files, 32 control-word, 34 stack, 29 other, 1 `fs:`; 29 live naked functions. The 64-bit round kept every x87 block as asm on purpose - "the x87 semantics (the control word, 80-bit intermediates, `fistp` under chop) are what the original computes, and a C++ rewrite is a divergence until fuzzed; the round that leaves x86 altogether owns that question" ([`x64-build-round.md`](x64-build-round.md) XA3 and section 9). This is that round. Each of the 111 becomes C++ that gives the same bits, proved in the 32-bit hosted fuzz against Capcom's code, where the asm and the rewrite can run side by side. It can be done today on Windows, with no ARM machine, and it is the largest single piece of this entry. Compiler flags to settle with it: `-ffp-contract=off` (ARM64 fuses multiply-add by default, x86-64 does not) and `-fsigned-char` (`char` is unsigned on ARM).
- **The task switch and the forwarders.** `python3 tools/linux_probe/asm_by_abi.py`: 23 live x86-64 blocks, 10 of them written to the Win64 rule (the task switch in `src/game/task_switch_x86_64.h`, `mp3.cpp`'s decoder stack, `Cfg_Load`, the two scenario calls). The 64-bit round left a `task_switch_<arch>.h` contract for this; an ARM64 file is new. The `__cdecl` as `ms_abi` road (`cmake/linux_target.cmake:50`) is x86 only; on ARM64 there is one calling rule, which removes the reason for it, and `tools/fnptr_census.py`'s findings want reading again under that rule.
- **The bind table's rows are x86 code.** `src/hook/bind.cpp:168` writes a `jmp rel32` (`0xE9`) at each of Capcom's code places, so a 32-bit code word in the image's tables runs our function. An ARM64 processor cannot run that row, and an ARM64 instruction must lie at a multiple of 4, which a row at Capcom's own address need not. So a code word becomes a looked-up native pointer, not a place to jump to. Not measured: how many call shapes that touches. This is the one design item of the half.
- **The low link.** The Linux ELF is `-fno-pie`, linked at `0x10000000` (`cmake/linux_target.cmake:48-61`), with the image mapped at `0x400000` and the stacks and heap in an arena below 4 GB. On ARM64 Linux this should hold as it is; `mmap_min_addr` on the Pi's system is the probe. (2026-12-04: that ELF is retired; since the wide-image round's stage D the Linux ELF is the based image, linked PIE, [`wide-image-stage-d.md`](wide-image-stage-d.md) 9.5.)
- **The picture.** DXVK-native asks for Vulkan 1.3 and a desktop driver's features. Whether the Pi 4's driver (Mesa's V3DV) runs it is not read; `vulkaninfo` and DXVK's own start-up log on the Pi answer it in an hour. If it does not, the Pi runs the ten routes headless as the laptop's harness does, and the picture waits for the renderer below.
- **Smaller.** `src/os/posix/module.cpp:38` holds a page size of `0x1000` as a constant. 31 files name an x86 macro or intrinsic (13 in `src/hook`, 7 in `src/game/platform`); each wants a reading.

### What is missing: the system half

- **An app is a shared library, not a program.** Android loads the game as a position-independent `.so` inside a Java process that already holds the Java runtime; a non-PIE ELF at a fixed base is refused. So the low link above is not available, and two things follow. Our code lies above 4 GB, so every function address the game's memory holds needs a low thunk (the Linux probe named this "the 64-bit-thunk mode" and did not need it; [`linux-round.md`](linux-round.md) LA2). And the image at `0x400000`, the arena and the stacks must be mapped low *inside that process*, late, after the runtime has taken what it takes. Whether those ranges are free there is **the probe that decides the wide image**: stated from memory and not probed, the Java runtime keeps its own heap below 4 GB and Android's `mmap_min_addr` is 32 KB. Newer devices use 16 KB pages, so every fixed address and size must be a multiple of 16 KB.
- **The renderer.** DXVK has no Android target, phone drivers differ far more than desktop ones, and DIV-0160's draw uses dual-source blending (`render_d3d11.cpp:1057`), which many phone GPUs do not offer in Vulkan (stated, not read per GPU). So Android wants what I63 describes: a second backend behind `render_shim.cpp`, on SDL3's GPU API (Vulkan on Android) or OpenGL ES 3, with the dual-source draw made another way - which I63 already found SDL's GPU API needs (2026-11-18). A backend written for this serves macOS (Metal) and the Pi in the same stroke. The ten HLSL shaders need a second form.
- **One process.** The launcher starts the game by `fork` and `execve` with the settings as environment (`src/os/posix/process.cpp:114`). An app has one process and one window. The launcher's pages and the game must live in one, or as two screens of one app.
- **The install.** The importer is Python (178 scripts under `tools/`; the launcher runs it) and the PSP conversions and the PC movie's repair call the player's `ffmpeg`. A phone has neither. Roads: I40 (the importer in C++), which becomes a gate; or the install made on a computer and the cache copied to the phone, which needs nothing new and is the right first form. Reading a disc image the player picks goes through Android's file picker, not a path.
- **Touch.** The game reads keys and pads; touch events are thrown away (`game_window.cpp:493`). A pad works through SDL as it does today. A phone alone needs buttons drawn on the screen, and the launcher's pages need a finger-sized layout. New player-facing text falls under the STE rule.
- **The app's life.** The system stops and resumes an app and takes its drawing surface away at will. The game must hold still while it is away (the reverse of I12) and should write a quicksave before it may be killed.
- **The package.** A Gradle project around SDL's Java glue, an NDK toolchain in CMake, a signed APK, a CI job. Rule 1 holds as it does everywhere: the APK carries the engine and no game data.

### The order, if it is taken up

1. **The x87 rewrite**, on Windows, in the hosted fuzz. Needs no decision and no new machine; it also serves I73.
2. **The Pi: ARM64 Linux.** The tree compiled for `aarch64-linux-gnu`, the task switch, the code-word lookup, then the ten routes headless against the 64-bit references.
3. **The renderer** (I63's away day, now with three users). On Windows first, shot against Direct3D 11.
4. **x86-64 Android in the emulator:** the `.so`, the low mapping, the thunks, one process, a pad, a cache copied in.
5. **The join:** ARM64 Android on a phone; then touch, then the install on the device.

Steps 1 to 3 are each worth having with no Android at all. A guess, not an estimate: each of 1, 2, 3 and 4 is a round the size of the Linux round's waves.

### The Pi 4 as a test bed

Good for step 2 and for nothing in step 4. Its processor (four Cortex-A72 cores, from memory) is in the range of a low-end phone's, so a pace measured there is a fair floor; its 4 GB or 8 GB is more than the game uses. It is also a second machine that can build and run through the night. What it does not tell: anything about an app's process, Android's C library, its storage, touch, or a phone GPU's driver - its GPU and driver are neither Adreno nor Mali. Android can be installed on a Pi 4 by an unofficial build; that would test the app half on ARM64, on a GPU no phone has. Waydroid (the owner's suggestion, 2026-11-27) is the lighter road to the same test: it runs Android's own userland in a container on the Linux kernel already there, with no processor emulated, so on the Pi an app is a true ARM64 Android app (step 5's join) and on the x86-64 laptop a true x86-64 one (step 4, in place of the emulator). What it does not stand for: the kernel is the host's (its page size, its `mmap_min_addr`, not a phone's), the GPU driver is the host's Mesa, and touch is a mouse. Stated from Waydroid's description, not installed or run here; whether the Pi's kernel carries the binder driver it needs is the first thing to check. The Pi 4's own system uses 4 KB pages (the Pi 5's uses 16 KB), so it does not test the 16 KB rule.

**Two more test devices, noted 2026-11-27 and kept from the branch `docs/idea-android-switch` (2026-12-06; all from memory, nothing installed or run).** (a) *A modded Switch* (the owner has one): a Tegra X1, ARM64 cores and an Nvidia GPU. Under the community's Android build it is a real ARM64 Android device with a touch screen and a pad, so it tests the whole app half of step 5 where Waydroid tests a part; its Linux build is a second ARM64 Linux machine for step 2. Its driver is desktop-class and is likely to accept what an Adreno or Mali driver refuses (dual-source blending among it), so a right picture there proves nothing for phones. (b) *A tier 1 for Android*, as Proton was for Linux (I62): handhelds of the asker's class (discussion #291) run Windows games through Winlator and its kin (Wine, an x86 translator and DXVK inside an app). The Windows release as it is, no code of ours, a checklist and a `bof3x.log` back. Not tried by anyone the project knows of; whether the based 64-bit build's window holds under the translator, or the 32-bit build is the one to try first, is not known.

_(2026-12-06, the owner) Device (a) is in hand: the owner's first-model Switch runs LineageOS, the community's Android build. So step 5 has a real ARM64 Android device with a touch screen and a pad, and (b)'s Winlator road can be tried on it. Nothing of ours has been installed or run on it; the build installed is LineageOS's `nx_tab` device, variant 1 (<https://wiki.lineageos.org/devices/nx_tab/variant1/>), based on Android 15 by the owner's reading of that page (the owner's word the same day; the page was not read for this note, and the version on the device itself was not read out)._

### First concrete step
Two probes, neither needing game data, as I73's are:
1. **On the Pi:** `tools/linux_probe/linux_tree.py`'s method for `aarch64-linux-gnu` - how many source files compile, and a reason for each that does not; and `lowmem_probe.cpp` built for ARM64 - `mmap_min_addr`, the image's range, the arena. With them, `vulkaninfo` and a DXVK-native start.
2. **In the Android emulator (x86-64):** the same low-memory probe as a `.so` loaded by an empty SDL app, run after the window exists - whether `0x400000`..`0x98F000` (or the moved base `0xA00000`), the stacks' range and a 1 GB arena below 4 GB map, read and write. If they do, the narrow image goes to Android with thunks. If they do not, this entry waits for I53.

### Outcome
_(2026-11-27) open; written up at the owner's word. Measured: the source counts above. Not measured: anything on ARM64 or on Android; the statements about Android, DXVK, V3DV and phone GPUs are from memory and each is named as such._

_(2026-11-30) First step 2 is run, in the x86-64 emulator at API 35 with 4 KB and with 16 KB pages ([`platform-probes.md`](platform-probes.md) 4), as a plain app's library and not under SDL. Inside the app's process, before and after its window: the image maps at `0x400000` and at `0xA00000`, the stacks at `0x60000`, a 64-bit thunk in the image's range runs, and a 1 GB arena reserves at `0x80000000` - not at `0x40000000`, where the Java runtime's large-object space lies. So the narrow image goes to Android with thunks and this entry does not wait for I53, on the emulator's evidence; a phone has not been asked (the APK is the test). First step 1 (the Pi) is not run; the probe's source builds there (run 2026-12-03, below). **The owner's call, the same day: Android takes the based image** ([`wide-image-round.md`](wide-image-round.md) 6), so the thunks and the low mapping of "the system half" above are not built on._

_(2026-12-03) First step 1 is run, on the owner's Raspberry Pi 4 (8 GB, Debian 13, a 39-bit address space;
[`x87-arm64-probes.md`](x87-arm64-probes.md)). The low-memory and window probes pass, PIE and not; the window
lands at `0x7e00000000`, not its 32 TB hint. V3DV reports Vulkan 1.3 (DXVK not started). The tree for
`aarch64-linux-gnu` under clang 19: 765 of 847 files compile through the assembler, 65 fail on asm (every one of
the census's 46 x87 files among them), 17 on the seams the code already names (the task switch, the CPU context,
register entries, the placed stack's control word, the exe host) and on three it does not (`__builtin_setjmp` in
`mode_tasks.cpp`, SSE intrinsics in three GPU files); the x86-64 control on the same machine matches
`analysis/linux_tree.tsv`. For step 1, measured: the x87 rewrite's scope is the 111 blocks **and 27 files of C++
in `long double`**, 11 of which already compile on ARM64 with binary128 arithmetic; GCC fuses multiply-add on
ARM64 under `-std=c++20`, so `-ffp-contract=off` is required; a float-to-int cast saturates there where `_ftol`
keeps a low dword._

_(2026-12-04) The wide-image round's stage D (PR #320; its end proof open) made the based image every 64-bit build's and removed the narrow 64-bit image from the source ([`wide-image-stage-d.md`](wide-image-stage-d.md) 3b, 3c, 9): the thunks and the low mapping of "the system half" above are not only unbuilt for Android but gone. An ARM64 build starts from the based ELF. Next, after stage D: step 1, the x87 rewrite (stage D doc, call 4)._

_(2026-12-06) Step 2 is staged, not launched: [`arm64-linux-round.md`](arm64-linux-round.md). "The bind table's rows are x86 code" above is closed for the 64-bit builds by stage D's code-word lookup ([`based-image-design.md`](based-image-design.md) 4); what is left of the processor half is the task switch, the CPU context, the register entries, the placed stack and the exe host, then the first link and run on the Pi. Step 1's waves X0 to X3 are merged on `x87/round` (PR #324); wave X4 is running._

_(2026-12-08) Steps 4 and 5 are in progress as one round, [`android-round.md`](android-round.md), on branch `android/round` (PR #335, open, not merged; tip `f50ad5cb`). Steps 1 and 2 are merged (PRs #324 and #331) and step 3's backend (I63) is the one renderer on Android. What runs: the game links as `libmain.so` in SDL's Android project and runs on the owner's Switch (LineageOS, Android 15, arm64) and in the x86-64 emulator (API 35 and 29; API 26 stops at the renderer, as that image has no Vulkan driver); the ten routes on the Switch equal the x86-64 Linux build at the same scale but for one word of the display's depth, on terms the owner accepted (12); takes load across the Linux build and the Switch both ways (13); the app copies in an install made on a computer on its first start (14.1). Of "the system half" above: the based image took the place of the low mapping and the thunks; one process is built; the app's life is DIV-0254 (the game holds still, no quicksave on pause); the install is made on a computer, as this entry proposed; touch is not this round's (phones after 1.0). Owed: the owner's play on the Switch (the round's proof 5), the release job's first run with the owner's key, a player's page, and the rest in the round doc's section 15. Not closed._

## I76 — Achievements: RetroAchievements or Recomp Achievements

**Ask (2026-12-02, the owner):** can the port take part in RetroAchievements (RA) for Breath of Fire III, using RA's developer docs?
**Kind:** platform / player feature. **Feasibility:** MEDIUM: the memory side is measured and mostly mapped; the one large unknown was whether RA accepts a native port as a client for its PlayStation set; RA answered on 2026-12-07 (casual mode, the existing set, no approval).   **Gated on:** nothing for casual mode; hardcore waits for RA's policy.

RA's set for the game is written against PS1 RAM. The port would hash the player's disc as RA does, expose a PS1-shaped memory view whose reads land on the PC address of the same variable, and run `rcheevos` (MIT; [`LICENSING.md`](LICENSING.md) §4 is not touched). The save block maps whole: PSX `0x801448D4` and PC `0x9039E0` hold the same bytes, except the character records' 4-byte-longer name.

### What is measured
[`retroachievements-feasibility.md`](retroachievements-feasibility.md), with `tools/ra_coverage.py` over the set RALibretro cached on the owner's machine (RA's files, left in the ignored `game/` folder): 100 achievements, 681 addresses; 606 in the save block, 9 paired by name, 36 named on both sides but not paired per field, 30 with nothing in either repo. By achievement: 76 / 17 / 7.

### What is missing
- ~~RA's answer: a native port of the PC release as a client for a PlayStation set~~ (answered 2026-12-07, see Outcome). Still open: how a PC-CD-only or PSP-only install (no PS1 disc to hash) is identified; hardcore, which RA has not opened.
- The RA login: a prompt, the token's storage, the HTTP calls and the pop-ups. Not designed.
- The 25 named addresses and the enemy record's two fields paired (93 of 100 then).
- Hardcore's lock-outs (quicksave loads, `cheat.exp`, the no-fail minigames DIV-0188, input playback): a DIVERGENCE entry when built.
- Not checked: that the values agree as well as the places (item ids, flags); one live watch of a save-block-only achievement settles most of it.

### First concrete step
~~The owner asks RA (their Discord or RAdmin) whether a native port reading the PS1 set through a translated view is acceptable, softcore first.~~ Not needed since 2026-12-07. With no network: pair the class-C addresses, and watch one save-block achievement's conditions against the running port.

### Outcome
_(2026-12-02) open; measured, nothing built._

_(2026-12-02) The owner expects RA to allow a PC-only set rather than this port reading the PlayStation set, and names a second road: Recomp Achievements (RecompLauncher), which takes `events` calls from a source port, marks cheat and save-state unlocks Casual instead of forbidding them, and needs the game started from its launcher. Its licence is the author's own, not open source: a [`LICENSING.md`](LICENSING.md) reading before any of its code is vendored; its pipe protocol is documented, so a client of our own is the alternative. Compared in [`retroachievements-feasibility.md`](retroachievements-feasibility.md) section 5._

_(2026-12-02) The owner claimed the listing and its achievements. The PS1 and PSP sets were cross-referenced (feasibility doc section 6), and a first list of 87 drafted from what they share: [`achievements-draft.md`](achievements-draft.md)._

_(2026-12-04) The owner renamed the draft's achievements and made two calls: speedrun boards count logic frames, and a Ranked launcher option greys the cheats out and sets a bit in the save's free tail at New Game, which the save editor clears; an unlock is Ranked only with the option on and the bit set. Draft section 9._

_(2026-12-07) RA published its policy for recomps and decomps (a post in RA's Discord community-news section, pasted by the owner; no website post to cite yet; feasibility doc section 7): integration with the existing sets is allowed in casual mode with no approval, hardcore unlocks are not to be submitted, the original game's set is used as it is, and requests carry a `Name/version (OS)` User-Agent. The owner's calls the same day: achievements become one setting with three choices (none, RetroAchievements with the player's login, Recomp Achievements), and the RA set is the PlayStation one (game 11269), because the project rebuilds the PlayStation game and takes the PSP's uplifts only as toggles. Nothing built._

_(2026-12-08) Built on branch `achievements/ra-pairing`: the launcher's setting `achievements=` with its page (Game Options, Achievements), both services grey while the release has no client ([`launcher-settings.md`](launcher-settings.md)). Measured: the class-C pairs and some class-D PC homes ([`retroachievements-feasibility.md`](retroachievements-feasibility.md) 8), and a correction - RA's set reads the US disc (`SLUS-00422`), whose work area sits 4 bytes above the JP disc's from somewhere after `0x80143F06`; `tools/ra_coverage.py` is US-keyed since, its re-run waits for the cache._

_(2026-12-08) Recomp Achievements' game side built on the same branch: RecompLauncher's SDK linked (licence section 2: free for a game; no `rl_ach_*` call in our launcher, section 3), `fight_won_<id>` sent when an event fight is won, Casual marks for a quickload and the cheats. Under the SDK's Test Mode on the Pi, `ammoniteBoss` unlocked `fight_won_38` and fight 13's loss unlocked nothing ([`achievements-recomp.md`](achievements-recomp.md) 6). The real list - names, points, which fights - is the owner's; `tools/achievements/test-events.json` is a test list only._

## I77 — The Western discs' second Hi/Lo row and prize set, as a toggle

**Ask (2026-12-06, the owner):** keep the Western release's second set of faerie-village casino tables as a small idea for later; maybe make its function and its rewards something the player can turn on and off.
**Kind:** game behaviour. **Feasibility:** MEDIUM: the tables, the selector and its one writer are measured; the unknown is which village object carries field trigger 7, and so what the player does to switch.   **Gated on:** nobody.

The US and EU discs carry a second Hi/Lo payout row and a second number-game prize set, straight after the first of each, and index both by the save block's `+0x1A`. The village's field trigger 7 stores 1 there, in place of the sub-kind 2 it stores on the JP disc and the PC. The JP disc and the PC have one of each table and no selector ([`rom-editor-v21.md`](rom-editor-v21.md) 4).

### What already exists
- The measurement on the JP, US and EU discs and `BOF3.exe`: both tables' places, the three readers, the one writer, and that nothing clears the byte but a new game.
- The PC's first tables equal the US disc's first set, byte for byte (`CommuHiLo_Payout`'s row `0x652CF4`, the prizes `0x652D94`).
- The readers are ours: `CommuHiLo_Payout`, `CommuHitBlow_Prize`, `CommuHitBlow_Score` (`src/game/community/commu_board.cpp`), and the trigger `FieldTrigger07` (`src/game/field/field_trigger_01.cpp`).
- Save byte `+0x1A` is free on the PC (no reader, no writer but the boot clear) and is copied with the block, so a converted US save already carries it.
- The pattern for a disc-only table: `exe_maps` and the importer place disc data the PC image lacks.

### What is missing
- Which object carries trigger 7, what the player sees there on each release, and what the game table's third entry (the PC's and JP's sub-kind 2) is to a player. The Western trigger gives that entry up; a toggle has to say which of the two the trigger does.
- The second tables' source on an install: they are on the US and EU discs only, so a PC-only or JP install has none. The owner's stance on game data in code rules out a table in the source.
- The toggle's shape: one launcher switch for the Western behaviour (the trigger and both tables together), or the owner's two - the trigger's function, and the rewards.
- A ledger entry: any of it is a divergence from the PC port.

### First concrete step
Read the village's object data for the object whose trigger is 7 (areas 175..185 and the `COMMU` overlays), on the JP and US discs, and say in a sentence what it is and what changes for the player. One reading session; it settles whether this is a reward tier or a replaced game.

### Outcome
_(2026-12-06) open; measured, nothing built._

## I78 — Android cloud saves: our own save door for RecompLauncher

**Ask (2026-12-09, the owner):** "we can write our own door ... Lets log that as the path to cloud saves on android as part of a beta 0.3.1".
**Kind:** platform / player feature. **Feasibility:** HIGH: the protocol is documented and the app is ours.   **Gated on:** nobody. **Scheduled:** v0.3.1.

RecompLauncher on Android backs up a game's saves only where it can read them. The app keeps its install and its saves in its own storage, `Android/data/io.github.kerokline.bof3x/files` (`getExternalFilesDir(null)`, `Bof3xActivity.java:106`), with the saves at `game/BISLPS*.DAT` as on the PC. Since Android 11 no other app can read that folder, so RecompLauncher cannot back the saves up (a known issue in [`releases/v0.3.0-beta.3.md`](releases/v0.3.0-beta.3.md)). The path is not the problem: any path in the app's own storage is closed in the same way.

RecompLauncher's developer guide gives two ways out (`docs/DEVELOPERS.md` in `elripalda/RecompLauncher`, sections "`android_saves` and `android_saves_shared`" and "Save door", read 2026-12-09): saves in shared storage under All files access, named by `android_saves`; or a "save door", a content provider in the app that answers RecompLauncher alone. The owner chose the door: no permission, nothing for the player to set, and the saves stay private.

**Not their file.** Their `RecompSaveDoor.java` is in a GPL-3.0 repository and carries no licence of its own. GPLv3 section 7 forbids PolyForm Noncommercial's field-of-use restriction, so it cannot go in this repo ([`LICENSING.md`](LICENSING.md) 4; CLAUDE.md rule 5). We write our own from the guide's description, without reading their source. (The owner, 2026-12-09: this repo has no commercial future; a store version would be a separate branched repo. That changes the commercial reason, not the licence conflict.)

### What the guide asks of a door
- A provider with authority `${applicationId}.recompsaves`, exported, with a `recomplauncher.saves` meta-data that names the save folders (`{files}`, `{data}` or `{external}`, then plain folder names, `;` between them).
- A `<queries>` entry for package `com.recomplauncher.app`, so the app can check the caller.
- Every request checked against RecompLauncher's package name and signing certificate; anything else gets nothing.
- The launcher copies while the game is closed: before Play and after the player comes back.
- Phone and PC sharing one save: `android_saves_shared: true` in the PC release's `recomplauncher.json`, with the same number of places, in the same order, as `saves`.

### What is missing
- **The request protocol itself** (the provider's paths, the calls RecompLauncher makes, how a file list and a file's bytes go back). The guide names the parts, not the wire format. Find it from a description: RecompLauncher's docs, its Discord, or a question to its author. Do not read their GPL file to get it.
- **Only the saves.** The guide asks for the folder that holds the saves, not game data; ours, `game/`, also holds `DAT/` and the rest of the install. Our door can answer for `BISLPS*.DAT` alone, or the saves can move to a folder of their own (a change the PC side would have to share for `android_saves_shared`).
- **RecompLauncher's signing certificate** to check against: its digest from a released RecompLauncher APK.
- **The test:** a RecompLauncher on the Switch backs up a save, the save is deleted, RecompLauncher puts it back; and with `android_saves_shared`, a save made on the PC reaches the Switch.

### First concrete step
Get the door's protocol as a description (ask RecompLauncher's author, or find it in their docs) and write it into this entry.

### The door as RecompLauncher's docs describe it (L0-p, 2026-12-14)
Read at `elripalda/RecompLauncher` `87a64313` (2026-12-13): `docs/DEVELOPERS.md:778`..`844`, `docs/ANDROID.md:98`..`107`, and `docs/BUILDING.md:328`..`353` (the guide to building the launcher, which describes the launcher's half). For the sharing rule alone, `src-tauri/src/cloud.rs:744`..`781`. **`docs/android/RecompSaveDoor.java` was not opened.** The launcher's own door code (`src-tauri/src/door.rs`, `SaveDoors.kt`, the `ApkPlugin.kt` that `BUILDING.md` names) was not opened either (this entry's rule: "without reading their source").

What the docs give:
- **The provider.** Authority `<applicationId>.recompsaves` (ours would be `io.github.kerokline.bof3x.recompsaves`), exported, no permission. Meta-data `recomplauncher.saves`: folders separated by `;`, each `{files}` (`getFilesDir()`), `{data}` (the app's whole private folder) or `{external}` (`getExternalFilesDir(null)`), then plain folder names. Ours would be `{external}/game`. A `<queries>` entry for `com.recomplauncher.app`. (`DEVELOPERS.md:813`..`836`.)
- **Finding it.** Each time the launcher's Library follows the device (at start, and when the launcher comes back to the front), it asks each installed game whether it has a door, and how many save folders the door names (`BUILDING.md:344`..`346`, `:398`..`400`).
- **The places.** A door game's save places are `{door}/0`, `{door}/1`, and on, in the order the meta-data names its folders. `android_saves`, from the website's listing or from the PC file, wins over a door (`BUILDING.md:346`..`347`; `DEVELOPERS.md:840`).
- **Reading (pull).** Before anything reads the saves (a backup, a cloud upload), the launcher brings a copy up to date through the door, into `.savedoor` in the game's folder in the launcher's own storage. A door that does not answer is an error, never an empty save (`BUILDING.md:347`..`350`).
- **Writing (push).** A restore sends the copy back through the door before the restore counts as done. Files go up under a temporary name and are moved into place, so the game never finds half a save (`BUILDING.md:350`..`352`).
- **When.** Only while the game is closed: before Play, and when the player comes back to the launcher. Android does not tell the launcher that a game closed, so Play marks a session open and the copy is made when the launcher is in front again (`DEVELOPERS.md:842`..`843`; `BUILDING.md:331`..`333`).
- **The caller check.** The door answers only RecompLauncher, by its package name and its signing certificate. RecompLauncher's releases are signed with its own key, so a door never opens for a build that someone else signed (`DEVELOPERS.md:807`, `:843`..`844`).
- **`android_saves_shared`** (in the PC release's `recomplauncher.json`; the website's listing can also set it, and the listing wins, `DEVELOPERS.md:799`..`800`). Without it the phone's copies go to the cloud under `<id>.android`, apart from the PC's. With it the phone uses the PC's own copies under `<id>`, and a restore puts the copy's first save place into this device's first place, and so on; a copy from the other kind of device whose places do not line up is refused (`BUILDING.md:333`..`339`; `cloud.rs:759`..`769`). For a door game the developer's `android_saves_shared` counts with no `android_saves` (`cloud.rs:771`..`781`), as the guide says; the schema's own text ("Needs android_saves") says otherwise. What this asks of us: our PC `saves` is one place, the file pattern `{install}/game/BISLPS*.DAT`; the door names one folder, `{door}/0`. Whether a PC place that is a file pattern lines up with a door folder is not described. And the quicksave question of the round's call 7 stands.

What is missing - the request protocol itself:
1. The content URIs the launcher asks for (a folder's index, a file's name, a path below it).
2. Which provider calls it makes: `query` for a list, `call` for the count of folders, `openFile` (or `openAssetFile`, `openTypedAssetFile`) for bytes, and with which modes (`r`, `w`, `wt`).
3. A list's columns (name, size, time) and whether it goes into folders below the named one.
4. How "moved into place" is asked: a `call` method, a rename by URI, or the door's own choice.
5. Whether a restore deletes files that the copy does not have, and how.
6. The caller check: which identity (`Binder.getCallingUid()` and its packages), which certificate digest (SHA-256 of each signer, the signing lineage after a key rotation), and RecompLauncher's digest itself.
7. Whether a door may answer for some files of a folder only (for us, `BISLPS*.DAT` in `game/`, which also holds the install), or must answer for the whole folder.
8. A size limit, and what the launcher does when the game is running.
9. Whether the protocol has a version, so a door can tell an older launcher.

**RecompLauncher's certificate digest: not read.** Reading it needs RecompLauncher's APK downloaded (`RecompLauncher_0.95.0-beta.2_arm64.apk`, 29,664,493 bytes, release `v0.95.0-beta.2` of `elripalda/RecompLauncher`, 2026-12-12). The download was held for the owner's word, so no digest is written here. Then, without running it: `C:/Android/Sdk/build-tools/35.0.0/apksigner.bat verify --print-certs <apk>`, the line `Signer #1 certificate SHA-256 digest`. Its docs and workflows hold no digest (search of `*.md`, `*.yml`, `*.json` at `87a64313`). (`android_sig` in the website's list is our APK's digest, not RecompLauncher's.)

**Two ways to the rest.** (a) Ask the author (draft below). (b) Read the launcher's own client code (`door.rs`, `SaveDoors.kt`, `ApkPlugin.kt`) for the facts alone, as `lib.rs` and `assets.rs` were read for the picker. That code is not `RecompSaveDoor.java`, but this entry says "without reading their source", so (b) is the owner's call.

Draft to RecompLauncher's author (not sent):

> Hello. I am writing a save door for an Android port (Breath of Fire III PC Port, package `io.github.kerokline.bof3x`). It is our own code, from your guide's description, because our project's licence cannot take GPL-3.0 code. DEVELOPERS.md and BUILDING.md describe what the door does, but not the requests. Can you describe them, in words or as a short spec? (1) The URIs the launcher asks for. (2) Which provider calls it makes (`query`, `call`, `openFile` and so on) and with which modes. (3) The columns of a list, and whether a list includes sub-folders. (4) How a file sent under a temporary name is moved into place, and whether a restore deletes files. (5) How the door should check the caller, and the SHA-256 digest of the certificate that signs RecompLauncher's Android releases. (6) Whether a door may list only some files of a folder: our saves are `game/BISLPS*.DAT`, and `game/` also holds the game's data. (7) Whether there is a size limit, and whether the protocol has a version. Thank you.

### The door's protocol, from RecompLauncher's client (read 2026-12-14)
At the owner's word of 2026-12-14, the launcher's calling side (`SaveDoors.kt`, `door.rs`, the door lines of `ApkPlugin.kt`, `android.rs`, `saves.rs`, `cloud.rs`) was read for the facts at `87a64313`, and the release APK's certificate was read. **`RecompSaveDoor.java` was not opened.** The description, for a builder who reads none of their code, is [`android-save-door.md`](android-save-door.md). In short:
- **The protocol** (the nine things above): four `call` methods on `content://<pkg>.recompsaves` - `info` (int `places`, 1..16), `list` (string array `files` of `<folder>/<name>` paths, long arrays `sizes` and `times` in ms, or string `error`), `move` (arg the temporary `<path>.rl-part`, extra `to`; boolean `ok`) and `delete` (arg the path; `ok`) - and the bytes through `openInputStream` (mode `r`) and `openOutputStream(..., "wt")` on `content://<pkg>.recompsaves/<folder>/<name>`. No `query`, no version, no use of the `recomplauncher.saves` meta-data by the launcher. A restore writes every file of its copy under the temporary name, moves each, then deletes the listed files the copy lacks.
- **A door may answer for some files of a folder only.** The launcher reads, replaces and deletes only what the door lists; `DAT/`, `BGM/`, `SND/` and the quicksaves are never seen if not listed. No move of the saves is needed.
- **Shared saves:** a PC place with a `*` never lines up with a door (restore checks that paired places are both patterns or both not), and `?` is not a wildcard, so `BISLPS0?.DAT` backs up nothing. One shared copy needs the PC's `saves` as sixteen file places `{install}/game/BISLPS00.DAT`..`BISLPS0F.DAT` and the door answering `places` = 16, folder N holding `BISLPS0<N>.DAT` alone.
- **RecompLauncher's certificate** (0.95.0-beta.2, v2 signature only, one signer): SHA-256 `d8da33070e8d7a714ec7fc5af25bec00656410276c8b9b9d7d13e7996cace3c5`, package `com.recomplauncher.app`; the docs say the release key never changes.

### Outcome
_(2026-12-09) scheduled for v0.3.1; nothing built._

_(2026-12-13) Staged as unit L2-s of [`recomplauncher-round.md`](recomplauncher-round.md), DRAFT, not launched. RecompLauncher's guide was read again that day and still gives no request protocol, so the first step stands (the round's L0-p). The door's folder and shared saves are the round's call 7._

_(2026-12-14) L0-p read RecompLauncher's docs again (`87a64313`): the launcher's half is described (section above), the request protocol is not, and the certificate digest is not read (the APK's download waits for the owner's word). The header's "the protocol is documented" is not so. L2-s stays blocked on the draft question, or on the owner's call to read the launcher's client code for the facts._

_(2026-12-14) The owner allowed reading the client for the facts and downloading the APK for its certificate. Lane `rl-door-read` wrote the protocol into [`android-save-door.md`](android-save-door.md) (client at `87a64313`; `RecompSaveDoor.java` not opened) and read the digest. L2-s is unblocked; the draft question need not be sent. Call 7 now has a measured shape: the door answers for the save files alone (one place), or sixteen file places on the PC for one shared copy._

## I79 — The bindings on RecompLauncher's settings page, through a mirror file

**Ask (2026-12-12, the owner):** "Maybe what we need is a 'recomplauncheronly' area that we reconcile against our list on launch. That way, we could accept their mappings from the ui, but wouldnt need to change the non-recomplauncher paths/functionality". Parked the same day: "worth an investigation later".
**Kind:** platform / player feature. **Feasibility:** MEDIUM: one unknown, which a try in RecompLauncher settles.   **Gated on:** nobody.

RecompLauncher's settings page has a `bindings` row: one line per action, with the action's keys joined by a separator (`key.cross=Space|Return`), up to `max` keys per action (2 by default, 8 at most). The rules are from the SDK's one-file reference, `recomplauncher-agent.md` in `elripalda/RecompLauncher-SDK`, sections "`settings`: what the player can change" and the JSON schema, read 2026-12-12. Our `bof3x.ini` holds the same table the other way: one line per key (`key.S=cross`, `key.Numpad9=up+right`; `pad.south=cross`). So their page cannot write our lines ([`recomplauncher.md`](recomplauncher.md) 4).

### What already exists
- `bof3x.ini`'s `key.KEY=action` and `pad.INPUT=action` lines, their reader and writer (`src/launcher/config.cpp`, `src/input/bindings.h`), and the Controls tab.
- The function keys are already one line per action (`fkey.quicksave=F6`, `fpad.quicksave=none`; `src/input/function_keys.h`), the shape their row writes.
- `recomplauncher.json`'s `config` takes more than one file, and a setting names its file with `in`.

### What is missing
- **The mirror file**: a file of its own beside `bof3x.ini`, one line per action in RecompLauncher's key names, which the launcher writes from our table after each save of the bindings. `bof3x.ini` and `ConfigSave` do not change, and with no such file the launcher does what it does today.
- **The reconcile at start**: a mirror that differs from what our table would give was changed on RecompLauncher's page, and those actions go into our table. A hash of our binding lines, kept in the mirror, tells that case from a hand edit of `bof3x.ini` (the hash is then stale, and our lines win).
- **What their names cannot say**: their key list has no numpad keys and one Shift; ours has `Numpad1`..`Numpad9` and `LShift`. The reconcile changes only the keys their names can say and keeps the others.
- **The pad**: their pad buttons go in the keys' line, with their names (A, B, LB); ours is a table of its own with positional names (south, east) and `pad.layout`.
- **Not known: one key on two actions.** Our numpad diagonals are one key on two actions (`up+right`). The SDK names no rule for a key that a second action takes. Without it the diagonals stay ours alone.

### First concrete step
In RecompLauncher's Developer tab ("Add a build" on a folder with a test `recomplauncher.json` and a small INI): give one key to two actions and read what the page writes; read the names it writes for the numpad keys, the two Shift keys and the pad's buttons.

### Outcome
_(2026-12-12) parked by the owner; nothing built._

_(2026-12-13) Still parked. Its first step, the try in the Developer tab, is carried by unit L0-d of [`recomplauncher-round.md`](recomplauncher-round.md), which is not launched._

_(2026-12-14) First step done on Linux, RecompLauncher 0.95.0-beta.2 ([`recomplauncher.md`](recomplauncher.md) 5.6): one key on two actions is allowed and kept on both; the numpad digits are written `Numpad 9`; both Shift keys are `Shift`; Escape cannot be bound; a pad button is written by the pad's kind (`A` or `Cross`) in the same line as the keys. Still parked._

## I80 — A map from stored bytes to the functions that touch them

**Ask (2026-12-13, the owner):** "a map of various bytes through to functions that touch them. Like an emi table/list/etc to function map. So that we could go forward and backward from usage to stored form." With it, what we could do as code audits now and what a deeper audit would give, written up to run later.
**Kind:** tooling / audit. **Feasibility:** HIGH for the static join (every link is held, each in its own file), MEDIUM for pointers handed on, kept chunks and numbers in code.   **Gated on:** nobody.

The proposal is [`data-map-audit.md`](data-map-audit.md): six audits that need no new tool (set sizes, width and sign, unbounded indexes, numbers in code, copies, a number held twice), and a generated map `analysis/datamap.tsv` in six stages with a tool that answers stored-to-usage and usage-to-stored.

### What already exists
- The links, apart: `exe_maps/` and the place recipes (disc to `.data`), the importer's recipe rows (disc to DAT chunk), `symbols.toml` (address to name), the table files' fields, `analysis/pc_xref.json` (address to instruction, a local file), `analysis/data_census.tsv` (our source's accesses), the twin columns, `BOF3X_GAPWATCH`.
- `tools/disc_patch_census.py`: the forward question for one patched disc.

### What is missing
- The join, as one file with a check, and the tool that reads it both ways.
- Accesses no static file sees: a table through a pointer handed on, a kept chunk at an arena address made at run time, a number that is an immediate.

### First concrete step
Stage D1 of the note with audit A1: make `pc_xref.json` a generated file, join it with `exe_maps/psx-us.tsv`, `symbols.toml` and `data_census.tsv`, and count the named tables with no accessor found. That count sizes the reading stages.

### Outcome
_(2026-12-13) open; proposed, nothing built. The owner's four calls are in the note's section 4._

## I81 — The install made on the Android device

**Ask (2026-12-14, the owner):** "I'd like to brainstorm on what we can do to make the android installs easier", then, of RecompLauncher's Android app: "if we could get it to the place of installing locally, that would be a huge win", and "lets go ahead and stage the round".
**Kind:** platform / player feature. **Feasibility:** MEDIUM: the importer needs nothing but Python's standard library for a PlayStation disc (measured), and no Python has run on Android for this project (not measured).   **Gated on:** the owner's calls in the round doc's section 6.

Today an Android player makes the install on a computer and copies about 860 MB to the device ([`android-round.md`](android-round.md) 14.1). RecompLauncher's Android app offers the player's own disc file in Android's file picker, and runs nothing of ours before the app ([`android-install-round.md`](android-install-round.md) 1.3). So an install with no computer needs the importer on the device.

### What already exists
- The measurement of 2026-12-14 ([`android-install-round.md`](android-install-round.md) 1.2): each PlayStation disc alone sets up on the desktop with no `ffmpeg` and no third-party package.
- The setup's contract (`setup --home HOME --json-progress`) and the app's import screen, which already checks, copies and reports.
- I40, the importer in C++: the other road to the same place, larger, and not needed for this one.

### What is missing
- An interpreter in the APK, and the seven places where the importer starts a child Python made to run in one process.
- A single-file pick and a disc read through it.
- Everything on the device: the pace, the memory, the free space, the app's life during a setup of minutes.

### First concrete step
Wave I0 of the round doc: the trace finished with peak memory, the setup timed on the Pi, the interpreter candidates read with their licences, and three probes (the interpreter in the emulator, a single-file pick read with seeks, RecompLauncher's picker on the Switch).

### Outcome
_(2026-12-14) open; staged as a round, nothing built._

## I82 — The Jukebox's effects and spells from the PSP disc

**Ask (2026-12-15, the owner, on issue 381's lists):** "add a idea for later to map the effects/spells to the psp discs (since it can't be that different from psx I'd think)".
**Kind:** player feature. **Feasibility:** HIGH: the PSP's banks are read already and nearly all are the PlayStation's bytes.   **Gated on:** nobody.

In the Jukebox ([`music-player.md`](music-player.md) section 7) the PSP source plays songs and voice lines, but is grey for Misc. Effects and Spells when the cache has a PlayStation disc or the PC game among its sources: the cache keeps one `base\dat`, and it is not the PSP's.

### What already exists
- The measurement ([`psp-only-build.md`](psp-only-build.md) 2.1): **885 of the 901** effect banks from either PSP disc are byte-identical to the PC's, which are the PlayStation's. The other 16 are one bank, shared by 16 battle containers, whose chord the PSP plays with one tone in place of two.
- `tools/vag.py` `psp_vab` reads the PSP's banks, and a rule restores the dropped tone (901 of 901).
- The layer `psp-chord-one-tone` is those 16 containers as the PSP plays them.
- The Jukebox's `FindEffects` takes `base\dat` as the PSP's on an install from a PSP disc alone. That path is written and not run.

### What is missing
- The source beside another disc. The banks need no second copy: the PSP's list can be `base\dat` with the 16 containers from `psp-chord-one-tone` where the cache has that layer.
- A run of the lists on a PSP-only install.

### First concrete step
Run the Jukebox's `--check` on a PSP-only install. Then light the PSP source in `FindEffects` from `base\dat` and the layer, and compare one of the 16 containers' chords between the two sources.

### Outcome
_(2026-12-15) open; nothing built._

## I83 — Recomp Achievements' unlocks as the game's own cards on Android

**Ask (2026-12-17, the owner):** "Is there a chance we could reuse the retroarch display on android (but with placeholder \"stars\" or something else as a graphic?" ("retroarch" there means the RetroAchievements cards.)
**Kind:** player feature. **Feasibility:** MEDIUM with a message from RecompLauncher, HIGH game-only but less exact. **Gated on:** RecompLauncher's author for option A.

On Android an unlock through RecompLauncher is credited, but nothing shows while the game is in front ([`achievements-recomp.md`](achievements-recomp.md) section 6, the 2026-12-17 test). On a computer RecompLauncher draws its own toast over the game.

### What already exists
- The notice queue and its draw step (`src/game/notice/`, DIV-0256, DIV-0257): cards in a corner set by `notices=`, drawn after the scale step on both renderers, with the drum hit from `BGM013`. They are not tied to RetroAchievements: `Notice_Post` takes any Card.
- The star: a card shows a star until its badge file is there (`src/game/achievements/badges.h`). A card with no badge at all can keep the star.
- The library's `quiet` message (`rl_ach_quiet_toasts()`): RecompLauncher tells a runtime that it shows the toast and the runtime hides its own. Our game never reads it, as it draws no toast.

### What is missing
The game sends `event` lines and does not know what they unlock. It does not know if an unlock is new to the account, or its title: the titles are in `tools/achievements/list.json`, which RecompLauncher's hub reads, not the game.
- **A. A message from RecompLauncher (recommended).** When RecompLauncher unlocks something and cannot show a toast (on Android), it sends the game a line with the id, title, description and points; the game posts a Card with a star. Only new unlocks get a card, and the words are the hub's. This needs a change to RecompLauncher and its SDK; the protocol already has the inverse (`quiet`).
- **B. Game-only.** The titles built into the game from `list.json` (the project's own text, not game data), and a Card for each event sent live, not for those reported as earlier on a load. A card would show for an achievement the account already has (a fight won again in a new run, or one unlocked on the PC), and for one that a closed RecompLauncher never received.
- Either way: only where RecompLauncher shows nothing (Android, or no `quiet` from it), under `notices=`, and a ledger entry beside DIV-0256.

### First concrete step
Ask RecompLauncher's author whether the Android app can send such a line (option A), and what it sends on a computer, so a card is never drawn twice.

### Outcome
_(2026-12-17) open; nothing built._

## I84 — The depth the PC game already computes, used for what stands in front

**Ask (2026-12-30, the owner, after D452):** "so in theory, we could eventually validate the depth guess and begin using it in scenes?" Logged for later: "just log it in ideas for now".
**Kind:** engine, then game behaviour. **Feasibility:** HIGH for the checker, MEDIUM for one effect, LOW for the whole picture.   **Gated on:** nobody for the checker; the owner and a ledger entry (Intent) for anything that changes the picture.

What is in front is decided by map row alone, and a row leaves out height ([`known-defects.md`](known-defects.md) D452: Iceblast's missing wedge on a Dodai, Capcom's on both platforms).

### What already exists
- **The PC's primitives carry depth.** Ground, walls and many effects store it at each corner (`Gte_PrimDepths*`, `Gte_StoreDepthF*`: 129 source files of ours name them). The renderer uses it for texture perspective (`rhw = 0.1 / z`). A sprite has one depth, at its map position (`+0x60`), used for its size and for the order of sprites that share a key.
- **One check of the values:** at D452's two frames, the game's camera matrix put Dodai 1's and Claw's screen points within 0.2 pixels, and their depths agreed. One fight, not the game.
- **One trial, offline:** the same ice faces under a depth test fill the wedge (D452's table).
- `BOF3X_DRAWORDER` logs a frame's walk with each primitive's row and owner.

### What is missing
- A depth test in the renderer, on each of its backends ([`render-backend.md`](render-backend.md) lists it as not built).
- A depth for the parts of a sprite. It is one flat picture with one depth, so a tall or wide one (a Dodai and his platform) has none for its top or front edge, and nearer ground could cut into feet.
- An order for see-through faces among themselves, which a depth test does not give.
- A list of the layering that is meant: menus, shadows, placed scene pieces, and primitives with a fixed depth (0.99 on some draws).

### The stages
1. **A checker, no change to the picture:** beside the walk, compare each effect face and ground quad with the sprites it overlaps, and log where row and depth disagree. Run it on the recorded routes and the spell sweep. It validates the depths and finds the other effects with D452's fault.
2. **Effects round a target only,** Iceblast first, behind a switch that is off by default, with a ledger entry.
3. **Scene by scene,** only where the checker and the owner's eye agree. Not the whole picture at once: much of the layering relies on the row order (D199, DIV-0071).

### First concrete step
Stage 1 on the crafted save of D452, where the answer is known: the checker must report the row-22 faces at frame 1258 (15 of 17 nearer than Dodai's sprite).

### Outcome
_(2026-12-30) open; nothing built._
