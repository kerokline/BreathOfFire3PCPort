# The state hash

**Status:** WORKING (2026-10-05; every reference pair recorded under the 168-range skip list at `main` `2df90d9`, section 6; the shop route's difference was the runner's, section 5; `BOF3SH3`, our pointers in Capcom's slots hashed by what they name, 2026-10-10, section 7 - the cross-build pair under an overlay measured live 2026-10-11, and the 17 run-time slots of the battle's messages added the same morning, flags bit 1; `BOF3SH4`, the image's own pointers hashed as at `0x400000` wherever the image lies, 2026-10-28, section 8 - built and self-tested, the live re-hash of the references owed; code words bound to our functions hashed as their VAs, flags bit 2, 2026-10-29, section 8; `BOF3SH5`, the folded range widened to `.pool`'s end, `0x587000`, and the extent in the header, 2026-10-29, section 8 - merged as PR #170; the lifted-mask pair identical and the ten routes at both bases the proof's signature, 2026-10-29 evening, [`statehash-pool-fold.md`](statehash-pool-fold.md) 7; the based build against the narrow one, the words that hash differently listed from the code before any based run and the comparison rule designed, not built, 2026-12-03, section 9)

A regression check that compares two runs by **what the game's memory held,
frame for frame**, whoever's code wrote it. Built before round fourteen
because the call trace's frame hash ([`call-trace.md`](call-trace.md)) arms
only entries that are not ours: 635 of 9,265 after round thirteen
([`takeover-queue-round13.md`](takeover-queue-round13.md) section 18 item 6),
and none of the game's own once round fourteen has taken the remainder. The
call hash also only works while our functions keep Capcom's boundaries; this
one does not care where a function begins.

Instrumentation, not a replacement: it reads memory and writes a file. No
`DIVERGENCE.md` entry.

## 1. What it does

`src/hook/statehash.cpp`. With `BOF3X_STATEHASH=<file>` set, at the first
input latch of every logic frame (the first latch after `Frame_Counter`
`0x937F94` moved) each 4 KiB page of `BOF3.exe`'s `.data` -
`0x5DA000..0x93E000`, 868 pages, the section header's extent rounded to the
page - is hashed, and the pages whose hash changed since the frame before are
written. The latch is the same point of the loop on both sides: Capcom's
WinMain calls `Input_Latch` at `0x4FCDDE` (the site the input recipe already
retargets), ours calls `InputScript_Latch`. The tick runs before the latch,
so a recipe's pad words are the previous frame's on both sides.

| Variable | |
|---|---|
| `BOF3X_STATEHASH` | the output file; the switch |
| `BOF3X_OPT` | **leave unset** on a reference run: an `opt/` layer (DIV-0086) changes the arena and VRAM |
| `BOF3X_STATEHASH_SKIP` | a list of `ADDRESS LENGTH # why` ranges hashed as zero - [`tools/statehash_skip.txt`](../tools/statehash_skip.txt) |
| `BOF3X_STATEHASH_DUMP` | ticks, comma-separated, at which all of `.data` is also written raw to `<file>.<tick>.bin` (3.5 MB each; game-derived, `analysis/` only) |
| `BOF3X_STATEHASH_RAW` | `1`: hash our pointers in Capcom's slots raw, as before 2026-10-10 (section 7), and a bound code word raw too (section 8); unset or `0`, the default, hashes them by what they name and a bound code word as its VA |
| `BOF3X_STATEHASH_FOLD` | an address: every word whose value lies in the game's image placed there (to `.pool`'s end, `0x587000` bytes) is hashed as at `0x400000` (section 8); for the run at `0x400000` compared with a run whose image lies there. Unset, the default, nothing is folded |

A **tick** is one logic frame seen by the latch, counted from the first; the
record also carries `Frame_Counter` and the recipe frame. The file is flushed
every 64 ticks, since the runners end the game with `taskkill`, and on the
way out of `Fatal` and of the crash reporter (2026-10-05, the round-fourteen
review's item 15), so the frames before an abort or a fault - the ones a
crash wants - are in the file; not every tick, which would cost the live
check. A six-minute
attract run writes about 1 MB.

What it costs: 3.5 MB hashed a frame. Its time was not measured; the hashed
attract runs kept the game's pace (10,305 to 10,317 logic frames in 360 s).

## 2. The tool

`python tools/statehash.py`:

- `info RUN` - records, tick and `Frame_Counter` range, pages that changed.
- `diff A B` - per page, the first and last tick it differed and how many,
  with the symbols the page holds (`symbols.toml`).
- `check REF REFB NEW` - the regression question. A page is noise at a tick
  when the two references disagree there; what is reported, and what sets the
  exit code, is NEW against REF where the references agree. `--noise` lists
  the noise too.
  **Timing pages (2026-11-14, IDEAS I68).** The 17 pages wholly inside
  `Music_Staging` (`0x7CD000`..`0x7DD000`) are counted on a line of their own
  and never reported, by `check` and `diff` both; `--timing` compares them as
  any other page. `Music_Pump` `0x5A7230` refills the buffer when
  DirectSound's position notification has fired, on every spin of WinMain's
  wait and whatever the tick, so of three runs the one under test can stand
  alone at a tick where the two references agree, and the per-tick noise rule
  reported it. Measured on the frame-interpolation prototype's four routes
  (two runs off, one on, no skip list): with `--timing` combat, shop and
  bossAndFlash fail on those 17 pages alone (first at ticks 1304, 346, 498)
  and bridgeWalk passes; without it all four are identical on every compared
  tick, the timing pages differing at 47, 27, 64 and 13 ticks. The buffer is
  decode scratch, copied to DirectSound at once, and those pages hold nothing
  else. The buffer's two end pages (`0x7CC000`, `0x7DE000`) hold other data
  and are compared as before. A run hashed under the skip list hashes the
  buffer as zero, so the rule changes nothing there.
- `bytes A.bin B.bin` - two raw dumps byte for byte, each range with its
  symbol; `--skip-out` writes the ranges in skip-list form **to be read, not
  fed back**.

`--align recipe` aligns scripted runs by recipe frame instead of tick;
`--from` / `--to` bound the comparison.

**The loop when a check reports a page:** `diff` or `check` names the page and
its first tick; run both sides again with `BOF3X_STATEHASH_DUMP=<that tick>`
(runs are deterministic, the tick recurs); `bytes` names the bytes and the
symbol. Then read the code that writes them.

## 3. The skip list

Without one, two runs of Capcom's code differ on 40 pages (7 at every tick)
and ours differs from Capcom's on 64 more. Measured down to bytes with raw
dumps, that is small and nameable, and
[`tools/statehash_skip.txt`](../tools/statehash_skip.txt) holds it as two
kinds:

- **noise** - differs between two runs of the same code: the window handle
  and the frame deadline, DirectSound / DirectDraw / DirectInput object
  pointers, stack addresses, the music stream's staging buffer (its thread's
  timing), the texture caches (surface pointers, and which record a cell took
  depends on what was uploaded when).
- **ours** - differs between Capcom's code and ours by construction: the task
  stacks and saved stack pointers (return addresses into different code), the
  Direct3D state the D3D11 renderer replaces, the key table the launcher
  writes, the draw-item pool (`DrawPool_Grow`, DIV-0062: ours draws from a
  larger pool of its own, so Capcom's arrays lie unused) and everything that
  names a draw item by address - the layer and frame nodes, one ordering-table
  pointer, and **the packet pools**.
  Two ledgered divergences are in this kind, by number: DIV-0028 (a music
  fade steps once a logic frame, so its count and step differ while one runs)
  and DIV-0023 (ours writes 0 to the top halves of `Gte_Vertices[1]`, `[3]`,
  `[5]`, where Capcom's loaders leave stale stack).

A range is added only with the dump that showed it and the reason it is not a
defect: a platform object, or a `DIVERGENCE.md` entry by number.

**What the list costs.** About 426 KiB of 3.39 MiB (3,472 KiB) is not seen. Most of that is
draw output: the packet pools (128 KiB) and the draw items (144 KiB) are what
the frame draws, and the picture A/B (`input_run.py`'s shots, the attract
captures) is what checks them. The sound banks and the stream are not seen at
all. Everything the game's logic keeps - the arena at `0x803580`, the sprite
and effect objects, the party and battle records, the scenario flags, the
VRAM shadow, the task records but their stack pointers - is hashed.

**The ear beside the hash.** Because the music ring is skipped, a stream
that stops being fed is invisible to the hash: the 64-bit round's
`Music_Pump` handed two 32-bit slots to a native handle array and the music
ended after its first quarter second with every check green
([`x64-build-round.md`](x64-build-round.md) section 5). Under
`BOF3X_MUSIC_LOG=1` the DLL now writes, once in every 60 logic frames while a
track's stream is live, `music_log   fN ring track T heard H written W
playing|halted` (`sound.cpp` `RingLog`, from `Sound_Tick`), and
[`tools/music_heard.py`](../tools/music_heard.py) reads a run's log and
fails when a track is `playing` across 120 frames of those lines with no
advance in `H`. A route run with `--env BOF3X_MUSIC_LOG=1` on
`tools/input_run.py`, then the tool on the launcher copy's `bof3x.log`, is
the music's check; a hash pass alone is not.

**What the hash does not see at all:** anything outside `.data` - the stack
in use, the heap (`LoadDatFile`'s buffers live in the arena, which is
`.data`), our own DLL's statics (but the text one of Capcom's pointer slots
names there, from `BOF3SH3` on: section 7), and the state of the devices. **`Rand`'s
seed is among them**: `0x5B93D2` is the CRT's `rand()` and its seed is in
the per-thread data (ptd + 0x14), on the CRT's heap, so two runs whose
sequences have parted hash alike until a draw changes something in `.data`.
The instrument for that is the `randlog` line a frame (`input_script.cpp`),
which counts on reference sides too since 2026-10-05 (it read 0 under
`--original "*"` before: round thirteen's review item 2, round fourteen's
item 2). And a difference inside a frame that is gone by the frame's end.

## 4. Measured

2026-10-04, the build `dafd4a3` (8,648 ours), a launcher copy with `wide=0`,
`filter=linear`, `scale=2`, `BOF3X_LAYERING=0`; the reference sides
`--original "*,-Game_Clock"`, foreground held; ours `--no-front`.

| Route | Ticks | Original against original | Ours against the pair |
|---|--:|---|---|
| The attract sequence, 6 minutes (`attract_r14_*`) | 10,305 | identical on every page and tick | **identical on every page and tick** |
| `combat.txt`, the machine quiet (the run before the last range was added) | 2,561 | identical | **identical** |
| `combat.txt`, the machine loaded (`combat_*`: a merge's wide self-test running beside it) | 2,561 | 12 pages at isolated ticks | 1 page, 2 ticks (`0x7DE000`, ticks 75 and 201) |
| The control: `combat.txt` with one `poke` of a byte of the first character record at recipe frame 59 (`combatpoke_ours`) | 2,561 | - | **reported**: page `0x903000` from tick 60 to 301, 242 ticks, until the game wrote the byte again |

The files are in `analysis/statehash/` (game-derived, not committed), the
skip list at 165 ranges. The references are `attract_r14_orig.sh` /
`_origb.sh` and `combat_orig.sh` / `_origb.sh`; the batch scripts
(`sh_attract.sh`, `sh_route.sh`, `ref_final.sh`) are in the session-`7bf3959f`
scratchpad.

**The loaded run is the method's limit, stated.** With the machine busy the
two originals themselves differed: the VRAM shadow on ticks 2 to 8 and once at
411 (an upload landing a frame later - the upload queue drains by the clock),
and the sound page `0x7DE000` at 28 ticks. `check` takes those out tick by
tick, and what was left for ours was the same sound page at two other ticks -
the same kind of noise falling where the pair happened to agree, not yet
measured down to its bytes (section 5). So: **record references and run
checks with the machine quiet**, as the frame hash's always were, and read a
reported page that is also in the `--noise` list as noise until a dump says
otherwise. The next day (2026-10-05) a check run while a wave's agents were
building showed the references disagreeing on 117 pages and ours
"differing" on 15; the same check on a quiet machine was identical. Never run
a live check beside builds.

**A skip list that only adds ranges (2026-10-11).** A page's hash depends on
the skip list only where a range lies on it, so a run hashed under a list
that adds ranges to the references' list hashes every other page exactly as
they do. `check` and `diff` therefore compare such runs rather than refuse
them. The run under test (`check`'s NEW, `diff`'s B) may add ranges; the
reference side must share one list, and every range of that list must be in
the new one. The tool finds both lists by their header hash, among the
committed versions of `tools/statehash_skip.txt` (`git log`) and any
`--skip-list FILE`. It prints a note naming each page an added range touches,
with the ranges, and leaves those pages out of the comparison. A range
removed or changed, a list it cannot find, or a `BOF3SH1` file is refused as
before, and `--strict` refuses any difference. Measured on the away batch of
state 3 ([`state3-build.md`](state3-build.md) 5): the list went from **168**
ranges to **173** (`87ec7d9a`: the runtime's start-up words and
`Sound_Channels`). The five added ranges touch three pages: `0x6BC000`,
`0x93C000` and `0x93D000`. `check attract_r14_orig.sh attract_r14_origb.sh
attract_exe.sh` (the exe host, 173 ranges) exits 0, identical on all 10,305
ticks of the other 865 pages; with `--strict` it exits 1. A left-out page is
not checked, so a change on one of those three pages needs another reference:
a pair recorded under the new list, or, across the cutover, the hosted build
of the same tree under it (state3-build.md 5.1). On 2026-11-24 the list went
to **176** (hash `929F2913`): the host desktop's size, three ranges on
`0x6C9000`, `0x7C9000` and `0x939000` (section 6, `orig6`). A run under 176
against a pair under 173 leaves those three pages out the same way. On
2026-11-26 it went to **179** (hash `AFD29A9A`): `Overlay_Text` and the
four text words, pointers of ours the hash read raw
([`state-by-name-proof.md`](state-by-name-proof.md) 2; the owner's call). They
lie on `0x6BC000`, `0x7DE000` and `0x93B000`; a run under 179 against a pair
under 176 leaves those three pages out. The pairs recorded under 179 are
`orig7` / `orig7b` (Capcom's side) and `o7w32` / `o7w64` (ours, the exe host
at both widths): [`state-by-name-proof.md`](state-by-name-proof.md) 10.5.

## 5. What the first runs found, and what is open

Nothing new, which is the result wanted of a reference at a verified tip. Once
the platform and the pool were masked, the bytes that still differed between
Capcom's code and ours were all in the ledger already, and the hash found each
from its effect on memory alone, with its first tick:

- `Music_FadeCount` `0x6BDE54` and `Music_FadeStep` `0x6BDE60` (DIV-0028),
  from tick 4;
- the top halves of `Gte_Vertices[1]`, `[3]`, `[5]` at `0x7DE46E`,
  `0x7DE476`, `0x7DE47E` (DIV-0023), from tick 981;
- `Pause_LinesGame` / `Pause_LinesTitle`'s pointers `0x66A418`, `0x66A448`
  (DIV-0038, under a language overlay), from tick 1 of the combat route.

`Music_Finished` `0x7DE3E0` looked like a fourth - set at tick 981 in ours and
993 in the original, twice - until a third pair of originals disagreed on it
by a tick: it is set from the stream's own timing, and is in the list as
noise.

**The shop route's difference was the test rig's, not the game's**
(2026-10-05). Twelve bytes at `0x905BC6` from tick 2975 and one more
primitive a frame, since before round fourteen's wave two: slot 0's save
summary, re-read when the inn's save prompt opens (`Save_ReadSummaries`
opens `BISLPS00..09`). `input_run.py` hands the owner's slot 0 back as soon
as ours logs `save loaded slot 0`; Capcom's side never logs it and keeps the
recipe save to the end, so the two sides read different files there - the
bytes ours showed are the owner's `BISLPS00.DAT`'s, byte for byte
([`input-script.md`](input-script.md) section 1a). With `--slot0-hold` on
the ours side the route is identical but three platform pages at one tick
(2981: the Direct3D caches and the sound page, the start-up class of
section 4's third row). The Chinese pairs are recorded with the hold on
neither side, which is right for them (they never see the line); every
ours run of a route that lists the saves wants it.

**Open:**

1. **The "sound page's" noise under load** (`0x7DE000`, section 4's third
   row): answered 2026-11-15, D420 (`known-defects.md`), and it was never
   the sound. Section 5a.
2. **The cost per frame** is not measured (3.5 MB hashed).
3. **Routes other than these two** have no reference yet: the whelp, the
   Nue cutscene, the dragon, the shop and the world map are round thirteen's
   set and each wants a pair (`sh_route.sh`, about four minutes a side).
4. **The wide picture** (`BOF3X_WIDE=1`) patches operands and draws more:
   not run. Its references are a separate pair.

## 5a. The noise of a machine in use, named and removed (2026-11-15, D420)

Two runs of one build differed on page `0x7DE000`, and sometimes on a
VRAM-shadow page for one tick, whenever the machine was in use. Read from
the solo-character proof's kept runs (the method below), it is two things:

- **The real keyboard.** `Key_State` `0x7DE828`, 256 bytes on that page:
  DirectInput's background keyboard, read at every latch, so every key
  typed anywhere on the machine during a run. A recipe replaced the pad
  words and left the bytes. Now cleared at each latch while a recipe plays,
  and after its end while the hash is written (`ScriptedLatch`).
- **A late frame.** WinMain skips the draw of a frame whose deadline has
  passed, and the draw is what puts the two environments (`Gpu_DispEnv`,
  `Gpu_DrawEnv`, on that page), flushes the dirty strip and drains the
  upload queue (the VRAM shadow). A hashed run now draws every frame
  (`StateHash_On`), and runs slower than its speed on a busy machine
  instead.

So section 4's "record references and run checks with the machine quiet"
is no longer needed for these two; it still holds for a hosted side under
`--original "*"` (Capcom's WinMain keeps its skip) and for whatever a busy
machine does that is not yet named. The pages two runs of one build split
on a quiet machine too (`0x6C3000`'s texture cache, section 6) are not
this. A page's name in a diff lists the page's first symbols, not the bytes
that moved: the older sections' "sound page" `0x7DE000` is these two
classes, not sound.

**The method, for a difference that will not recur.** A hash file holds a
hash a page, not bytes, and a dump needs the difference to happen again at
a known tick. But the *reference* recurs: replay the same build with
`BOF3X_STATEHASH_DUMP` at the tick and its neighbours, hash the dump's page
as the game does, check it equals the reference's recorded hash, and search
for the change that gives the other run's recorded hash.
[`tools/statehash_explain.py`](../tools/statehash_explain.py) does it: one
byte at any value, one or two key bytes, or the bytes of a neighbouring
tick put in place. On the solo proof's runs it named ten of ten sampled
ticks: eight as keys (Shift, I, D, R, A, U and Space, O and N), two as
`Gpu_DispEnv+2` / `Gpu_DrawEnv+2` a tick behind, and the VRAM-shadow page
of the same tick as three runs of bytes a tick behind.

## 6. Use in a round

- **The references at `main` `2df90d9` (2026-10-05, 168 ranges, the machine
  quiet):** `attract_r14_orig` / `_origb` (10,305 ticks) and
  `cn_<route>_orig` / `_origb` for all ten routes. Ours at the same tip is
  identical to every pair on every compared tick (`attract_m14_ours`,
  `cn_<route>_ours`), the shop with `--slot0-hold` as above, the world map
  on its second run (the first reported the sound page `0x7DE000` at one
  tick, 1651, and the repeat did not). The pairs hashed under 165 are kept
  in `analysis/statehash/pre168/`.
- **The route pairs re-recorded 2026-10-10 afternoon** as `cn_<route>_orig2` /
  `_orig2b` (`BOF3X_OPT=none`, `BOF3X_LAYERING=0`, the ini-less launcher,
  Capcom's side `--original "*,-Game_Clock"` as section 4 says - a first cut
  with `'*'` alone differed from ours on `Font_TexCache`'s glyph ids and
  `Music_Events`' counters from the field menu on: Capcom's clock is the wall
  clock, the play-time digits drift with the run's pace), because the 2026-10-05 pairs went stale
  without any change of ours: every route differed from them on two pages from
  its first save-list read (`0x92A000`, `Save_Staging` and `MapView_CornerPtr`;
  `0x905000`), and so did a fresh run of Capcom's own code, while ours and
  Capcom's the same afternoon were identical on all 2,561 ticks of `combat`
  with no byte of those pages differing in the raw dumps at ticks 179 and
  226. The owner's save slots had changed since 2026-10-05 (`BISLPS06`, `09`
  and the new `0A..0C`), and the pairs stage the save list. **So the pairs
  depend on the owner's saves as well as the skip list, the recipe and the
  launcher's settings**, and the first move on a differing page is a run of
  Capcom's side against the pair. Against the new pairs, ours at `main`'s tip of 2026-10-10
  (`cn_<route>_cu1010n`, `BOF3X_OPT=none`) is identical on every tick of nine
  routes and on all but one tick of whelpBoss (the sound page, tick 3,227;
  a second run identical throughout).
- **`cn_cutsceneAndNue_orig2` / `_orig2b` re-recorded 2026-10-13** (the same
  settings, under the current 173-range list, `BOF3SH3`; the 2026-10-10 pair
  kept as `cn_cutsceneAndNue_orig2_pre1013` / `_orig2b_pre1013`): the old
  pair had gone stale on `0x905000` - the thirteen save-slot records at
  `0x905BC0`, 0x1C bytes each - from tick 136, when `BISLPS06.DAT` was
  rewritten at 07:10 that morning; Capcom's own side differed from it the same
  way ([`nue-regression-1013.md`](nue-regression-1013.md) 3). The other nine
  `orig2` pairs are stale the same way from their routes' first save-list
  read (measured on `combat`: tick 226) and not yet re-recorded.
- **The reference** is a pair of original runs and is recorded per route once
  per skip list: `analysis/statehash/<route>_orig.sh`, `_origb.sh`. A change of
  the skip list, the recipe, the save or the launcher's settings wants a new
  pair. **The tool enforces the skip list's part** (2026-10-05, round
  fourteen's review item 3): `diff` and `check` refuse runs whose headers
  differ - the base, the page count and size, the number of skip ranges and,
  from the `BOF3SH2` header on, a hash of the ranges themselves (a `BOF3SH1`
  file, every reference recorded before that day, has none and is compared by
  the count alone, with a note). `check` also names the pages its two
  references never agree on, where the run under test is never compared. Without a language overlay the original side needs nothing of ours, so the
  reference outlives the rounds - unlike the call hash's, whose armed set
  changed every round.
- **Under a language overlay the pair is recorded with the build under
  test.** The English, French, German and Japanese text is in our DLL and the
  game's tables point at it (`Menu_Verbs`, the label and placement tables, six
  pages in all on the combat route); the DLL's address moves with the build,
  so a pair from another build differs on those pages from tick 1 (round
  fourteen's wave one met it). The attract sequence runs without an overlay
  and its pair does outlive builds: `attract_r14_*`, recorded at `dafd4a3`,
  was identical to ours at `4962b89`. **From `BOF3SH3` on (2026-10-10) the
  hash names those pointers by their text** (section 7), so an overlay pair
  is meant to outlive builds too; that is measured offline and owed live.
- **Chinese against Chinese is the primary A/B** (the owner's decision,
  2026-10-04 evening): no language overlay, so no keep list and no DLL
  pointers in the tables, and the pairs outlive builds. English stays a
  smoke test on our side only (the route runs to `done`, `randlog` equals the
  recording). The routes were recorded under English and text timing
  differs, so each was tried under `--lang original` on the original side;
  one that drifts there is the owner's choice between an English pair and a
  re-recording under Chinese. The original side's crash at `0x5A9E45` on the
  fishing and Manillo routes was this collision - English text loaded under
  Capcom's banner draw - not a game defect
  ([`takeover-queue-round14.md`](takeover-queue-round14.md)).
- **The route pairs re-recorded 2026-10-20** as `cn_<route>_orig3` / `_orig3b`
  (the conditions of the `orig2` pairs; launcher copies of `main` `84e43c32`'s
  build; 173 ranges), the `orig2` pairs being stale on the save-slot pages
  again. **Use these from now on.** Ours at that tip (`cn_<route>_a1020`, the
  exe host): combat and shop identical on every tick. The others differ only
  by ledgered changes, each shown by a hosted run of ours with the change
  off, checked against the same pair: **DIV-0092** (field_menu,
  dragonTransform identical with `AreaTrackFallback`; cutsceneAndNue and
  menu_screens the same four music pages from their save's load), **the
  button round's glyphs into VRAM** (caughFish identical with
  `ShoulderGlyphs` alone - a bisect over 19 switches; worldMapAndAreaTransition
  with `WorldMapLegend` alone; masterAndManillo with the six glyph switches
  together, not with `ShoulderGlyphs` or `ButtonText` alone), and on whelpBoss
  DIV-0092 with **DIV-0143** (`AreaKeepStoppingNone`), which leaves one page,
  `0x6BC000` from tick 9,541: raw dumps at tick 10,000 show `Sound_Banks`'
  buffer pointers, heap addresses of our sound code against Capcom's after the
  battle's bank load - the `Sound_Channels` class below, for the skip list
  with it. VRAM and sound pages at tick 3 came in one run of five (noise).
  Scripts, checks and runs: `C:\Users\kerok\bof3x-runs\away1020`. A side
  window opened during a Capcom-side recording pauses it (HANDOFF Traps).
- **2026-10-22: the `orig3` pairs are stale at the tip** (the reading-row
  round, [`known-defects.md`](known-defects.md) D330). Nine of the ten routes
  fail against them, with no reading-row layer, at
  `localization/second-script` - and the base tip `1fb979cf`, without the
  round's renderer, fails the same nine with the same page counts on eight,
  and shop besides: the differences arrived before the round, with changes
  already ledgered and PR #105's regenerated recipes. Ours against the base
  (`statehash.py diff`) differs only on pages that also differ between two
  runs of one build (`0x7DE000`, `0x6C3000`, the VRAM shadow and `0x937000`
  at ticks 2..4). **Re-record the pairs at the tip before using them as a
  gate again**; until then compare against the base tip's runs, as the round
  did (`C:\Users\kerok\bof3x-runs\rr_rr\statehash\`).
- **The route pairs re-recorded 2026-10-23** as `cn_<route>_orig4` /
  `_orig4b` at `main` `b13eb30a` (the `orig3` conditions, the skip list with
  `Sound_Channels`), answering D330. **Use these from now on.** The pairs agree
  with each other on every page but scattered sound and VRAM ticks (combat and
  cutsceneAndNue 7 pages, the rest none). Ours at that tip (`cn_<route>_m1023`,
  the exe host): shop identical; the rest only ledgered changes, the
  2026-10-20 signatures plus **DIV-0154** on combat (member 2's working
  `+0x124` bit 0x8000 over ticks 1,663..2,315, from raw dumps at 1,700 and
  2,000). Combat with `ExtraRoundClear` off and cutsceneAndNue with
  `AreaTrackFallback` off are identical on every tick (hosted). The exe host's
  cutsceneAndNue run also had `Snd_Device` / `Snd_Primary` / `Music_Events` /
  `Music_Notify` 0x300 off Capcom's from tick 1 (DirectSound heap pointers;
  gone in a hosted run and in the wave's run): a skip-list candidate of
  `Sound_Channels`' class. Fix wave 1023 (`cn_<route>_w1023`, DIV-0161..0168):
  every route the same pages as `m1023`, three of them after a repeat
  (whelpBoss, the world map and masterAndManillo had sound-page spans on a
  slow first run). Scripts and checks: `C:\Users\kerok\bof3x-runs\sh1023`.
- **The away day of 2026-10-27** (`cn_<route>_a1027`, the exe host, the
  `away1027/integration` build; scripts and checks
  `C:\Users\kerok\bof3x-runs\away1027\sh`): against the `orig4` pairs every
  route shows the `w1023` pages plus one more, `0x5FD000` (`Area51_Choices`,
  from tick 0 to the end), and on several routes `0x803000` and sound or
  VRAM ticks. The new page is **DIV-0176** (`SunderLoop`, PR #126, 2026-10-24,
  on by default): it patches `0x5FD001`, and a hosted combat run with
  `--original SunderLoop` shows the `w1023` signature alone. The rest is the
  merges between `b13eb30a` and `e84aaf6d`: ours at `e84aaf6d` (`cn_<route>_b1027`,
  a build of that tip) shows the same pages as today's on seven routes; the
  three that differed (caughFish and dragonTransform on VRAM-shadow and sound
  ticks, whelpBoss on one-tick VRAM pages) matched the base on a repeat. So the
  signature from now on is `b1027`'s, and a day whose `src/` change is inert
  (the census's file writes) is expected to match it page for page.
- **The route pairs re-recorded 2026-11-16 and 2026-11-18** as
  `cn_<route>_orig5` / `_orig5b` (the `orig4` conditions and skip list; the
  launcher copy `D:\bof3x-runs\orig1116\L`, a build of `main` `df083903`; the
  owner's saves as they stood), the `orig4` pairs being stale since
  2026-11-11. **Use these from now on.** Every pair agrees with itself on
  every page and tick (0 pages on all ten routes). Three runs were set aside
  and are kept beside the pairs under their own names: combat's first run of
  2026-11-16 (`cn_combat_orig5.cold0`, the chain's first launch: 91 pages
  at scattered ticks off three later runs, which are identical to each other
  - the pair is the second and third, a fourth is `cn_combat_orig5d`), and
  whelpBoss's two runs made while another session compiled
  (`.failed0`, the recipe failed at frame 9,692 as the compile sweep began;
  `.noisy0`). caughFish's first run of 2026-11-16 timed out and recorded
  cleanly on 2026-11-18; the cause was not read. The runs of 2026-11-18 were
  made by `D:\bof3x-runs\orig1116\chain3.py`, which starts a run only after
  90 quiet seconds (no compiler process, total CPU under 20%) and sets aside
  a run during which a compiler was seen.
  Ours at that build (`cn_<route>_m1116`, the exe host) differs from every
  pair only by ledgered changes, **each shown by a hosted run of ours with
  the changes off, identical to the pair on every compared tick**
  (`check_<route>_c1117.txt`, `_c1118.txt`, shop's `_c1118e.txt` in
  `D:\bof3x-runs\orig1116`). The signature of `m1116`, and the switches whose
  absence removes it:

  | route | ticks | pages of `m1116` against the pair | off in the identical control |
  |---|---|---|---|
  | combat | 2,561 | `0x5FD000` every tick; `0x803000` 1,663..2,315 | `SunderLoop` (DIV-0176), `ExtraRoundClear` (DIV-0154) |
  | caughFish | 3,841 | `0x5FD000`; 30 VRAM-shadow, draw and display pages from 395 | `SunderLoop`, the six glyph switches |
  | cutsceneAndNue | 7,361 | `0x5FD000`; `0x904000` / `0x665000` / `0x6BD000` / `0x7DE000` from 204; `0x803000` 4,241..7,053 | `SunderLoop`, `AreaTrackFallback` (DIV-0092), `WindowResetFull` (DIV-0175) |
  | dragonTransform | 4,289 | `0x5FD000`; the four music pages from 332; `0x803000` 4,192..4,288 | the same three |
  | field_menu | 1,409 | `0x5FD000`; the four music pages from 752 | `SunderLoop`, `AreaTrackFallback` |
  | masterAndManillo | 5,505 | `0x5FD000`; 30 VRAM-shadow, draw and display pages from 324 | `SunderLoop`, the six glyph switches |
  | menu_screens | 1,729 | `0x5FD000`; the four music pages from 752 | `SunderLoop`, `AreaTrackFallback` |
  | shop | 3,137 | `0x5FD000`; `0x803000` from 1,206 and four draw pages at 1,574..1,575; `0x66C000`, `0x7E0000`, `0x7E1000`, `0x903000`, `0x929000`, `0x7C9000`, `0x7CA000` at 2,714..2,757; `0x7DE000` from 2,715 | `SunderLoop`, `WindowResetFull`, `SoundSdl` (DIV-0201), `InnNightPause` (DIV-0169), `JingleResume` (DIV-0177) |
  | whelpBoss | 13,185 | `0x5FD000`; `0x803000` from 619; `0x6BD000` / `0x904000` 10,347..12,071 | `SunderLoop`, `WindowResetFull`, `AreaTrackFallback`, `AreaKeepStoppingNone` (DIV-0143) |
  | worldMapAndAreaTransition | 2,113 | `0x5FD000`; `0x803000` from 684; 30 VRAM-shadow, draw and display pages from 1,098 | `SunderLoop`, `WindowResetFull`, the six glyph switches |

  The six glyph switches are `ShoulderGlyphs`, `ButtonText`, `WorldMapLegend`,
  `DockLegend`, `EffectKind5E_DrawPanel`, `FishingLabelSigma` (the button
  round's, as on 2026-10-20). The controls switched the whole set off at once
  on every route (`c1117`: the 2026-10-20 and 2026-10-23 set; `c1118`: that
  set and `WindowResetFull`), so the last column names the switches the
  route's pages are known for, not a bisect of this night's.
  **Shop, read on its own** (each step one hosted run against the pair): the
  `c1118` set leaves nine pages at 2,714..2,757 and `0x7DE000` from 2,715;
  `InnNightPause` off as well changes nothing; `SoundSdl` off instead leaves
  `0x7DE000` alone, from 2,731 (DIV-0169's morning); both off leave
  `0x7DE000` from 2,716, and raw dumps at 2,720 and 3,000 show one byte
  outside the skip list, `Music_Loops` `0x7DE3DC` (1 in ours, 0 in Capcom's);
  `JingleResume` off as well is identical on all 3,137 ticks. **So the pages
  at 2,714..2,757 that the source-layout round met and left for a bisect are
  DIV-0201's**: with `SoundSdl` on, the mode transition after the inn's
  jingle comes a frame apart from Capcom's. The dumps: `cn_shop_dOrig5`,
  `cn_shop_dC1117`, `cn_shop_dC1118d`, `cn_dragonTransform_dOrig5` /
  `_dC1117` (tick 4,250: the window records, every differing byte ours zero).
  A build after `df083903` is checked against these pairs and, the stronger
  test, by `statehash.py diff` against the `m1116` run of its route.
- **`orig6`: a reference any machine can rebuild (2026-11-24, `main`
  `65b7810f`; the branch `harness/only-slot0`).** The `orig5` pairs ran on
  the desktop's PC folder (`BOF3.exe` and `DAT\`, no cache) with the owner's
  slots and a launcher-written `BOF3.CFG`. A Linux run on the laptop
  (`kero-IdeaPad-3-14ADA05`) of ours at the same tip differed from our
  desktop run of 2026-11-23 (`cn_combat_h1123`) on 12 pages, several from
  the save's load to the end (`Save_Staging`, `Field_MemberCount`,
  `Field_StepCount`), with the same recipe save (sha256 `0c6696d5...` on
  both). Three of the run's inputs are not the recipe's and differ by
  machine: **the other slots** (the load menu reads every slot's header into
  `.data`), **`BOF3.CFG`** (with no file `Cfg_Load` sets `Cfg_Fullscreen`
  and `Cfg_RenderMode` to 1 and the default keys, `Shell_CfgLoadFrame`;
  fullscreen takes the scale k from the desktop's size, DIV-0042) and **the
  data**. So `orig6` fixes all three:

  | input | `orig6` |
  |---|---|
  | install | a fresh `importer.py setup` from the PC folder, the US PlayStation disc and the PSP Europe disc: no `BOF3.exe`, no slots (manifest `target = "pc-zh"`, `base_policy = "psx"`) |
  | slots | slot 0 alone, the recipe save (`input_run.py --only-slot0` on Linux; on Windows a clean install has no others) |
  | `BOF3.CFG` | exactly `0\r\n1\r\n`: windowed, renderer 1, the game's own keys (`linux_run.RUN_CFG`, written by `--only-slot0`; put in the install by hand on Windows) |
  | scale | `BOF3X_SCALE=2`: windowed, the render target 640 x 480 on every desktop |
  | the rest | the `orig5` conditions: `BOF3X_OPT=none`, `BOF3X_LAYERING=0`, no language (`bridgeWalk` alone under `en-US`, the language it was recorded in), the skip list's 176 ranges (hash `929F2913`) |

  **The measurements that set it,** `bridgeWalk` (2,074 ticks on Linux,
  2,049 on Windows: the Linux harness keeps hashing for 25 ticks after
  `recipe done` while it stops the game; the ticks line up from 0, so the
  shorter run is compared whole):
  1. Fullscreen on both (no `BOF3.CFG`), the desktop's 32-bit exe host
     against the laptop's Linux ELF: six pages from tick 0 to the end with
     the laptop's launcher-written file (line 1 `0`), one of them
     `0x65D000` (`Cfg_Fullscreen`); five with no file on either side.
  2. Raw dumps at tick 1000 of that pair (`statehash.py bytes`): 119
     differing ranges, every one the machine's - the desktop's size
     (3440 x 1440 there, SDL's offscreen 1024 x 768 here), the scale k it
     gives (6 against 3: `D3d_ScaleX/Y`, `Gfx_ScreenRect[2..3]` 1920 x 1440
     against 960 x 720, `Display_BackPitch`), OS handles and heap pointers
     already on the list or folded by the hash.
  3. Windowed at `BOF3X_SCALE=2` on both: the dumps differ outside the list
     and the folds in the desktop's size alone, and the hash on its three
     pages alone, every tick - `0x6C9000` (`Display_Setup`'s copy of
     `VERTRES` at `0x6C9F40`; `symbols.toml` calls the word
     `PsxRest_TexCacheEnd`, the place the texture cache ends), `0x7C9000`
     (`Display_DesktopWidth`, its `HORZRES`) and `0x939000`
     (`Desktop_Height`, `Desktop_Width`). Section 3's list takes the three
     ranges (`ours`, a property of the machine's screen, as
     [`linux-round.md`](linux-round.md) B2c measured on `shop` and did not
     skip). `Gfx_WindowRect` (the window centred on the desktop) was on the
     list already, and the `Music_*` handles too (`0x7DE3B4 40`).
  4. Under the 176 ranges on both sides: **identical on every page and all
     2,049 ticks**, the desktop's 32-bit and 64-bit exe hosts (byte-identical
     files) and the laptop's ELF.

  The 640 x 480 rule beside the desktop's size is Capcom's: WinMain forces
  `Cfg_Fullscreen = 1` on a 640 x 480 desktop (`symbols.toml`'s WinMain
  entry; `magic_080.cpp`), so `Cfg_Fullscreen` stays hashed.

  **The laptop's pair:** `cn_<route>_lx6` / `_lx6b`, the ten routes on the
  Linux ELF of `main` `65b7810f` under `orig6` (in `~/bof3x-runs/lx1123/o6`
  on that machine; not tracked). Every run ends `done`. The pair agrees with
  itself on every page and tick of nine routes; `shop` differs in its jingle
  window alone (9 pages, ticks 2,712..2,755, the DIV-0201 transition a frame
  apart, `m1116`'s table above), which `check` counts as noise there. `lx6`
  is also identical, outside the three new ranges, to that night's runs of
  the same build under the 173-range list, which were windowed at the
  headless default k = 2 already (their `BOF3.CFG` the install's
  launcher-written `0` / `1`): nine routes on every tick, and `shop` but for
  the same window, where `lx6b` is identical.

  **Under 179 ranges (2026-11-26):** the pair recorded again on the
  state-by-name round's Linux build at `250097a6`, `cn_<route>_lx7` /
  `_lx7b` (`~/bof3x-runs/sbn1125/lap1126/pairs` on that machine; not
  tracked). Against `lx6` / `lx6b` it is identical on every compared tick
  of nine routes outside the three pages the added ranges touch; `shop`
  differs in the same jingle window
  ([`state-by-name-proof.md`](state-by-name-proof.md) 11).

  **Windows against Linux, the ten routes** (2026-11-24): the desktop's
  runs of ours under `orig6`, the `latest` release zips at `65b7810f`
  ([`state-hash-clean-install.md`](state-hash-clean-install.md) 6,
  `cn_<route>_o6w32` / `_o6w64`), each checked against the laptop's pair
  (`check cn_R_lx6.sh cn_R_lx6b.sh <desktop run>`): **nine routes exit 0 at
  both widths, identical on every compared tick** (combat, caughFish,
  cutsceneAndNue, dragonTransform, field_menu, masterAndManillo,
  menu_screens, whelpBoss, worldMapAndAreaTransition). `shop` reports 9
  pages at 2,713..2,756, the jingle window (on a slower machine it opens
  earlier: from 2,672 on the Raspberry Pi 4, 2026-12-06, ending in the same
  place - [`arm64-linux-round.md`](arm64-linux-round.md) 3, "Proof 1 as run"); by `diff` the desktop's run at
  both widths is identical to both `lx6` and `lx6b` on every tick before
  2,712 and from 2,757. Inside the window each run places the transition
  differently (`lx6` from 2,712, `lx6b` and the desktop's from 2,713 on
  different ticks), so at a few ticks the pair agrees and the third does
  not - the DIV-0201 timing, which `lx6` against `lx6b` shows on one
  machine. **So the 32-bit and 64-bit Windows exe hosts and the 64-bit
  Linux ELF compute the same game on all ten routes, outside that window.**
  A check of `shop` across machines reads the window as known. Not yet
  recorded: Capcom's pair on the `orig6` install, which wants the
  conditions of state-hash-clean-install.md 5.6 first.

  **The release against `main` on Linux** (the same night, the laptop): the
  ELF of the "latest" release tarball (built from `e16f999e`) and a build of
  `main` `65b7810f` (PR #284's fixes on top), the ten routes under the
  `orig5` conditions on the laptop's install: identical on every compared
  tick of all ten. PR #284's three fixes (D434, D435, DIV-0042's amendment)
  change nothing the hash sees on them; the picture and the sound device are
  outside it.
- **After a merge wave:** one run of ours per route, `check` against the pair.
  Exit 0 is the bar; a reported page goes through section 2's loop.
- **Known and not skipped:** `Sound_Channels` `0x6BC8C8` (23 DirectSound
  buffer pointers, heap addresses that differ by run - section 7's item 4,
  measured 2026-10-11): both sides of a pair differ there over the same
  ticks on routes with a looping voice, so `check` reads it as noise; to be
  added to the skip list with the next change of the list, not alone.
- **Known and not skipped:** DIV-0073 - after the masters' model has drawn,
  `Gte_Matrix2`'s bytes `0x7DE4E6..0x7DE4FF` are zeros in ours and stale stack
  in the original. No route recorded so far opens that screen.
- **Known and not skipped:** DIV-0092 (the area's music after a battle and
  after a load of a save without a track). On `cutsceneAndNue` ours differs
  from Capcom's pair on `0x904000` (`Music_Track` `0x904131`, the area's
  track byte `0x904CD0`), `0x665000` (`Music_LoadedTrack`), `0x6BD000`
  (`Music_File*`, `Music_FadeStops`) over ticks 204..1,032 (the load: the
  recipe save holds track `0xFF`, ours plays the zone's 27 at frame 204) and
  7,395 to the end (the Nue event battle over: ours plays 27 at frame 7,394,
  Capcom's field stays silent), and on the sound page `0x7DE000`
  (`Snd_BufferDesc`, `Snd_WaveFormat`, `Music_Loops`) over 205..2,736 and
  7,395 to the end ([`nue-regression-1013.md`](nue-regression-1013.md) 4, the
  bytes from dumps at 204, 205, 1,100, 2,000 and 7,400). Game state, so not a
  skip range: **check that route with the divergence off** (`--original
  AreaTrackFallback`, the hosted build; identical to the pair on all 7,361
  ticks on 2026-10-13), and read a run with it on as the signature above. The
  exe host refuses `BOF3X_ORIGINAL`; there, compare with the hosted build of
  the same tree. Any route that ends a battle back on the field or loads a
  save without a track meets it too (`bossAndFlash`'s event battle 8, no pair
  yet).
- **A new `DIVERGENCE.md` entry that changes state** shows as a page from its
  first tick. Compare with the divergence switched off (`BOF3X_ORIGINAL=<its
  name>`), as the route A/Bs already do with `DIVS`.
- It runs beside the oracle (`attract_diff.py`), the `randlog` and the picture
  A/Bs, and does not replace them: the pictures are what see the draw output
  the skip list hides.

## 7. Our pointers in Capcom's slots: `BOF3SH3` (2026-10-10)

**The problem.** A Latin language overlay re-aims Capcom's pointer tables at
text in our DLL - the label groups of DIV-0064 (`0x663970`, `0x66B12C`, ...),
the fishing lines and tabs (`0x653B98`, `0x66A088`), the battle banners
(`0x669DE0`), the pause lines (DIV-0038, `0x66A418` / `0x66A448`) - so five
pages hold our addresses (`0x653000`, `0x663000`, `0x669000`, `0x66A000`,
`0x66B000`; section 6's "six pages on the combat route" counted a sixth,
`0x93C000`, which differs from tick 514 for another reason: the enemy records,
not a pointer). Our addresses move with every build, and **not only by the
base**: `bof3x.dll` is ASLR'd (`DllCharacteristics` `0x0140`, dynamic base),
and between the builds of `combat_n_*` and `shop_d_*` its lowest function
moved by `0x110000` while the 72 pointers moved by `0xD6818` - the layout
moved too. So the first design considered, a pointer hashed as its offset
from our base, would not have matched across builds either; the build of this change
loaded at `0x50900000` once and at `0x0FBF0000` after the next link.

**Why not every word that falls in our image.** The game's data is full of
such values. Our image is 94 MB (`SizeOfImage` `0x5E04000`; 41 MB of it the
discardable DWARF sections and `.reloc`), and the census (below) counts
**2,313** aligned words of `.data` inside it before any of ours has written
there, at a load address of `0x50900000` - **3,238** at `0x0FBF0000`, 2,396 of
them in the sections a pointer can name - the static tables' bytes. In game
it is worse: the raw dumps of `combat_n_ours` hold 3,635 such words at tick
100 and 5,060 at tick 1000, `shop_d_ours` 6,187 at tick 1000 (VRAM shadow,
arena, the game's tables; 16-bit colour pairs like `0x5DCD32A2` are common).
Renaming each would make the hash depend on where ASLR put the DLL - the very
difference this is for - on dozens of pages a frame.

**The design.** A word is normalised only where Capcom kept a pointer:
1. **The slots.** In `DllMain`, before `InjectAll`, every aligned word of
   `.data` whose value lies in `BOF3.exe`'s image (`0x400000..0x93F000`) is
   recorded: **26,189** of them, the game's own pointer slots as the loader
   mapped them, the same on both sides of a pair (our DLL is loaded under
   `--original "*"` too).
2. **The test.** At each tick, after the skip list, a slot whose value lies
   in one of our **non-discardable** sections (`.text` .. `.tls`, read from
   our PE headers at run time) is ours. Discardable sections are left out
   because nothing points into them, and because overlay text written in
   place can fall there: the one slot of that kind in the dumps is
   `0x65D1D0`, whose Chinese bytes `84 67 64 00` read as `0x00646784` and
   whose overlay text "Para" reads as `0x61726150` - past `.tls` in both
   measured builds (their bases estimated from their logs, about
   `0x5DBC0000` and `0x5DAB0000`, with this build's section map), so hashed
   raw. The class is not closed: such a text word whose value falls inside
   our kept sections, wherever ASLR puts them, is normalised wrongly and
   shows as a difference between builds on its page - seen, not hidden.
3. **The value.** A pointer into a readable, non-executable section is hashed
   as `0x80000000 | FNV-1a` of the bytes it names up to the NUL (at most 256,
   within the section): the text. A pointer into code is hashed as the tag
   `0x80000000` alone (a function has no build-independent name without
   symbols; the same-build comparison against Capcom's side still sees the
   entry, his address against ours).
4. **The marker.** Both images lie below `0x80000000` (the start-up log says
   so for each run: `identities 0x80000000.. lie above both`), so an identity
   is never a pointer into either. Game data can hold any value, so the
   marker alone cannot be disjoint from it: the page hash also mixes in each
   normalised word's index after hashing, so a substituted word never hashes
   like the same value stored raw. **A page with no normalised word hashes
   bit for bit as it did under `BOF3SH2`.**
5. **Unaligned words are not normalised.** Capcom's compiler lays pointer
   tables and pointer members at 4-byte alignment, which is what the slots
   are; an unaligned scan would multiply the slots with byte data and buy
   nothing. A pointer of ours that is unaligned, or in a word that held no
   pointer of Capcom's (a table that was zeros), is hashed raw - it shows as a
   difference between builds, it is not hidden.

The raw dumps (`BOF3X_STATEHASH_DUMP`) keep the raw bytes, so section 2's
loop still sees what differed.

**Measured.** The census logs at start-up (`statehash   census ...`): before
the injects, **0** of the words in our sections sit in a slot (as it must: a
slot holds Capcom's address then); after the injects, without an overlay,
**0** in a plain headless self-test (`BOF3X_SELFTEST_ONLY=1
BOF3X_STATEHASH=1`, the ini-less launcher: 3,172 words in our image before
and after, 2,347 in our sections, the injects wrote none of them), and
**12** with `BOF3X_SHADOW='*'` - `Scena13_Objects` `0x661810` (4) and
`Scena14_Objects` `0x661884` (8), the code entries chapter 13 and 14's fuzz
seeds with recorder pointers of ours (`scena_sc13_fuzz.cpp`, `Seed`), hashed
as the code tag; a self-test ends the process there, and no hashed run sets
`BOF3X_SHADOW`. Both runs: exit 0, `inject: 10086 ours`, the shadow run's
copies 0 mismatches. **The load address moves even within one build**: the
same `bof3x.dll` loaded at `0x0FBF0000` from one launcher copy and at
`0x0FF90000` from another (a copy in another directory is another image to
the loader's ASLR), so before
this change a pair under an overlay wanted the same build *and* the same
launcher directory. Offline, against the raw dumps of two
builds under `en`: 73 slots hold a pointer of ours in `combat_n_ours` and
`shop_d_ours` at ticks 100, 1000 and 3050 (69 on Capcom's side: the four
pause-line pointers are DIV-0038's, ours only) - `0x653000` 13, `0x663000`
14, `0x669000` 12, `0x66A000` 18, `0x66B000` 15 - and 72 of them moved
between the two builds, the 73rd being `0x65D1D0` above. With those words set
aside the five pages are **byte-identical** between the two builds at tick
1000 (`crossbuild.py` in the session-`af75c190` scratchpad). Whether the
texts named are the same, which is what makes the identities equal, a dump
cannot say: owed live, below. The run log says how many words were
normalised, a line each time the number changes (`statehash   tick N: K of
Capcom's pointer slots hold a pointer of ours`).

**The header.** `BOF3SH3\0` adds a `u32` of flags after the skip list hash,
bit 0 set when the normalisation is on, bit 1 (2026-10-11) when the run-time
slots of measured point 3 below are normalised with the census's (every run
from that day on; the writer sets both or neither). `tools/statehash.py` reads all three
versions; `info` says which way a run hashed our pointers. A normalised run
beside an unnormalised one (a `BOF3SH2` file, or `BOF3X_STATEHASH_RAW=1`) is
**compared, with a printed note**, not refused: without an overlay the two
hash identically (the census after the injects), so every reference of
before today - `attract_r14_*`, the `cn_<route>_orig2*` pairs - still serves.
Shown offline: `attract_cu1010n_ours.sh` rewritten as the `BOF3SH3` file it
would be (flags 1, records unchanged) checks against `attract_r14_orig` /
`_origb` identical on all 10,305 ticks, with the note. Under an overlay the
note says to record the pair again: the overlay pairs of before today
(`combat_n_*`, `en4_*`, `shop_d_*`) hash those five pages raw and differ from
a normalised run there from tick 1.

**The switch.** On by default. `BOF3X_STATEHASH_RAW=1` turns it off and
writes flags 0, so a run can still be matched against a raw reference under
an overlay recorded with the same build; any value but `0` or `1` aborts.

**Measured the same night (2026-10-11, 01:00; `analysis/statehash/en_combat_sh3_*.sh`,
the reports in `analysis/calltrace/platform_1011/statehash_ours*.txt`):**
1. **Two builds of ours agree.** The combat route under `BOF3X_LANG=en-US`,
   `BOF3X_OPT=none`, `BOF3X_LAYERING=0`, the skip list on, from the build of
   `31e52cb5` (`oursA`) and from the build of `91c45f7b` (`oursB`, the battle
   resume merged - a different DLL layout; both logs say `tick 1: 101 of
   Capcom's pointer slots hold a pointer of ours`): **identical on every page
   and tick but two** - `0x93C000` (`EnemyWorkingRecords+0x620`) from tick 514
   and `0x93B000` from 2,502. The five overlay pages are identical from tick 1,
   which is what `BOF3SH3` was for. The enemy-records page is the one the
   offline measurement above already saw between builds; **not a pointer -
   a difference of ours between two builds of the same code, unexplained:**
   a dump at tick 514 on both sides is the next step (a stale read, or a
   value that depends on the DLL's layout).
2. **An all-original pair under `en-US` is not a reference for ours.** The
   pair (`--original "*,-Game_Clock"`) agrees with itself on every page, but
   ours differs from it on 77 pages from tick 1 - the overlay's text-pointer
   pages and everything downstream of English text (the VRAM shadow's glyph
   uploads from tick 178, the draw records from 227) - so under an overlay the
   reference is **a previous build of ours**, as point 1 shows it can be.
   A first cut of the three runs went out without `BOF3X_STATEHASH_SKIP` and
   differed on 145 pages from tick 0: the skip list is part of the command,
   not the build.
3. **The enemy-records pages, explained (2026-10-11 morning; the dumps
   `analysis/statehash/en_combat_d514_ours{A,B}.sh.{513,514,600}.bin` and
   `en_combat_d2502_ours{A,B}.sh.{2501,2502,2560}.bin` from the same two
   launcher copies, the pair re-run twice and differing on the same two pages
   from the same ticks).** Neither page is the enemy records: `0x93C000` is
   the battle message ring `0x93C2C4` (16 entries of 8 bytes, +0 the text
   pointer; `battle_actor_copies.cpp` queues the item under the cursor's
   description at tick 514) and `0x93B000` is `0x93B8E4`, the battle result's
   current message (`battle_result.cpp`, `Msg_SystemPtr(5)` at tick 2502).
   Each word holds what `Msg_SystemPtr` returned: under an overlay a pointer
   into `MsgPool_Relocate`'s static pool in our DLL (DIV-0007), at the **same
   offset in both builds** (`pool+0x10d6` at 514, `+0x2c27` at 600,
   `+0x19c` at 2502; the five ring entries filled by 2501 likewise) - the same
   text, at a build-dependent address. The words are zero when the census
   runs, so they were not Capcom's slots and were hashed raw: the class point 5
   above names ("shows as a difference between builds, not hidden"), seen.
   Capcom's own run stores an arena pointer there (`MessagePools`, inside
   `BOF3.exe`), which is why the Chinese pairs never saw it.
   **Fixed the same morning (flags bit 1):** the 17 words join the slots as
   *run-time slots* - `0x93C2C4 + 8 i` (16) and `0x93B8E4`, a named list in
   `statehash.cpp`, inserted into the census's ascending list after the scan
   (one the scan already listed is not doubled; the start-up line counts
   them: `26189 ... Capcom's pointer slots, and 17 run-time slots the
   battle's messages fill (26206 in all)`). The nine call sites in `src/game`
   that take `Msg_SystemPtr`'s pointer are `battle_actor_copies.cpp` 349 and
   `battle_result.cpp` 123 and 284 (these two words) and `magic_fx_reached.cpp`,
   `menu_draw_helpers.cpp`, `menu_windows.cpp`, which draw from the pointer
   without storing it in `.data` - the place to look when a route reports
   another page of this class. The reader says which way a run hashed them
   (`info`: "the battle message words with them" / "raw (before 2026-10-11)")
   and prints a note when a comparison mixes the two: such runs are identical
   without an overlay (the words hold an exe pointer then, hashed raw either
   way), so every pair of before stays valid; under an overlay the older run
   differs on those two pages from the first battle message. Measured: the
   headless self-test (`'*'`, `BOF3X_STATEHASH=1`) exit 0, `inject: 10087
   ours`, the census after the injects 12 as before; the combat route under
   `en-US` from two launcher copies of the build identical on all 2,561 ticks
   (`en_combat_rt_sh1` / `_sh2`; both copies loaded at `0x5CA80000`, so that
   pair shows determinism only - every copy of one build loaded there that
   morning, and a copy with its preferred base changed and dynamic base
   cleared never got as far as `DllMain`, not pursued). **The proof is a
   throwaway build with a 0x6000-byte kept array ahead of the pool** in
   `msg_pool.cpp` (reverted after the build; the image grew from
   `..0x628F4000` to `..0x628FA000`, the pool moved by 0x6000): its run
   `en_combat_rt_sh6` is **identical to `sh1` on all 2,561 ticks**, while the
   raw dumps at tick 600 differ in the ring word's second byte (`0x93C2C5`
   `3c` against `9c`) - the same text at another address, hashed alike. A
   run of the unpadded rebuild (`sh3`) and one of a build whose pad the
   compiler dropped (`sh5`, the image unchanged) were identical too, with the
   raw word equal, which proves nothing more than `sh2`.
4. **The overlay pairs recorded 2026-10-11 morning** as `en_<route>_sh3a` /
   `_sh3b`: two runs of ours per route under `en-US` from one build (`main`
   `105a0c77` plus the F9 recipe's instrumentation, 10,088 ours; `BOF3X_OPT=none`,
   `BOF3X_LAYERING=0`, the ini-less launcher, the display settings of the
   `cn_*_orig2` pairs, the shop with `--slot0-hold`). The pair is identical on
   every tick of menu_screens, field_menu, worldMapAndAreaTransition and
   dragonTransform; combat, shop and whelpBoss differ only on the sound page
   `0x7DE000` at one tick (whelpBoss eight), section 6's noise; and caughFish
   (641 ticks from 1044), masterAndManillo (327 from 944), cutsceneAndNue (180
   from 475) and whelpBoss (625 from 2574) differ on page `0x6BC000`. **That page
   is `Sound_Channels`** (`0x6BC8C8`, 23 words: a looping voice's DirectSound
   buffer pointer, kept to stop it by): raw dumps of two more caughFish runs at
   ticks 1044 and 1500 name one word, `0x6BC918` (`Sound_Channels[20]`), holding
   a heap address that differs by run, and nothing else on the page outside the
   skip list. The Chinese pair `cn_caughFish_orig2` / `_orig2b` disagrees on the
   same page over the same ticks, so `check` already treats it as noise and
   every check of 2026-10-10 passed through that rule; it is the same class as
   `Sound_Banks`' buffer pointers, which the skip list holds. Not added to the
   skip list, because a changed list invalidates every pair (section 6); the
   next time the list changes for another reason, `0x6BC8C8 92` goes in with it.
   The Chinese pairs stay as they are.

## 8. The image's own pointers: `BOF3SH4` (2026-10-28), `BOF3SH5` (2026-10-29)

**The problem.** The relocatable-image round ([`relocatable-image-round.md`](relocatable-image-round.md),
IDEAS I44 stage 3) places the game's image at another base than `0x400000`.
Then every pointer into the image holds `base + offset`, and a run at the
new base differs from one at `0x400000` on every page that holds one. Stage
C's proof is the hash equal between the two bases, route for route, so the
hash must read such a word as its offset from the base.

**Measured (2026-10-28, offline; `BOF3.exe`'s `.data`, `recipes/exe-pointers.tsv`
and the 219 raw dumps in `analysis/statehash`, the 173-range skip list
applied; the scripts in `C:\Users\kerok\bof3x-runs\ri1027\ra2\scratch`):**

1. **The load-time slots hold the table.** All 18,831 words of
   `exe-pointers.tsv` are among the 26,189 slots of section 7's census; the
   other 7,358 slots are the words `exe_tables.py` reads as numbers, not
   pointers.
2. **The game stores image pointers outside those slots.** In the raw dumps,
   895 to 3,144 aligned words that are not load-time slots hold a value in
   `0x400000..0x93F000` (`t4_orig` at ticks 1,300 and 9,000; 2,405 to 2,426
   in `cn_combat_cu1010d_orig` at 179 and 226): the arena, the records, the
   lists the game builds as it runs. A rule on the slots alone would leave
   them raw, and the moved run would differ on their pages.
3. **No range is free of game data.** No 64 KiB-aligned window of
   `0x53F000` bytes between `0x01000000` and `0x80000000` is free of
   values across the 219 dumps (the longest empty stretch is `0xD0000` bytes
   at `0x47E40000`). At `0x70000000` one dump holds 169 to 295 such words, on
   89 to 145 pages (`0x60000000`: 159 to 278 words, 66 to 118 pages;
   `0x30000000`: 358 to 501). A moved run that renamed those values alone
   would differ on that many pages a frame.

**The design.**

1. **A fold.** A *folded range* is `[F, F + 0x587000)`: the image to the
   end of `bof3x.exe`'s `.pool` (`exe_layout.h` `kPoolVa + kPoolSize -
   kImageBase`, the extent `host.cpp`'s loader fence and `input_script.cpp`'s
   `AsVa` already use). From 2026-10-28 to 2026-10-29 (`BOF3SH4`) it was
   `[F, F + 0x53F000)`, `BOF3.exe`'s `SizeOfImage`; but `.pool` (DIV-0062's
   draw items, `0x93F000..0x987000`) lies past Capcom's range and moves with
   the image, so a pointer or an ordering-table link into a moved `.pool`
   was left raw and differed between the bases - hidden only because the
   skip list's `ours` rows mask every word known to hold one
   ([`statehash-pool-fold.md`](statehash-pool-fold.md)). In `BOF3.exe`
   nothing lies there, so a value in the widened tail is data, folded alike
   on both sides. Every aligned word
   of a page, slot or not, whose value lies in a folded range is hashed as
   `0x400000 + (value - F)`: the value it would hold with the image at
   `0x400000`. The skip list applies first, and section 7's rule for our
   pointers is unchanged (the two cannot meet: our image may not lie in a
   folded range, and an identity has bit 31 set where a folded range ends
   at or below `0x80000000`).
   **The ordering tables' links** (added in stage C1, 2026-10-28, after the
   first moved proof run differed on page `0x903000` from tick 0): a link is
   a 24-bit address with a length byte on top (`Gpu_ClearOTagR`; the display
   blocks at `0x903880`), so a link into a moved image never lies in a
   folded range as a whole word. A word that is not folded whole but whose
   low 24 bits lie in a folded range has those bits folded and its top byte
   kept (`Fold24` in `statehash.cpp`, the same in `statehash.py`'s
   `fold_dump`). Both sides fold the same ranges, so a colour or a packed
   number with such low bits is rewritten alike on both; a range at or above
   16 MB has no such link, and with no fold nothing changes.
2. **The ranges.** The image's own base when it is not `0x400000`, and the
   address `BOF3X_STATEHASH_FOLD` names. Point 3 above is why the second
   exists: **both sides of a comparison fold the same range.** The run at
   `0x400000` sets `BOF3X_STATEHASH_FOLD` to the other run's base; then a
   data value in that range is folded alike on both sides, and a pointer
   reads `0x400000 + offset` on both - one stored as that, one folded to it.
3. **No index is mixed in for a folded word** (section 7 point 4 mixes one
   for our pointers). A folded pointer must hash as the same pointer stored
   at `0x400000` on the other side.
4. **With no folded range the hash is `BOF3SH3`'s, bit for bit.** That is
   every host today with `BOF3X_STATEHASH_FOLD` unset: the image lies at
   `0x400000` and the fold is the identity there, so the code skips it. Every
   reference recorded so far is already what this hash makes of its run.
5. **The census** of section 7 lists a word as a slot when its value at
   start-up lies at `0x400000` or in a folded range, so a run at `0x400000`
   folding `F` and a run with the image at `F` list the same slots (76 more
   than the 26,189 with `0x70000000` folded, in a headless run).
6. **Where the image is.** `StateHash_SetImageBase(base)` (`statehash.h`):
   the loader of stage C calls it before `StateHash_BeforeInjects`; no host
   calls it today. `.data` is then read, hashed and dumped at its place in
   the moved image. Addresses stay as at `0x400000` everywhere else: the
   skip list, the file's base, the run-time slots of section 7, the tool's
   symbols.
7. **The bounds.** A base or a fold address is 64 KiB aligned, its image
   ends at or below `0x80000000`, and it does not overlap `0x400000..0x987000`
   (the extent, `.pool` with it; `0x93F000` until 2026-10-29) unless it is
   `0x400000`; a folded range that overlaps our DLL's image is
   refused (our DLL loaded at `0x10000000` in the headless runs of this
   day). Each is a `Fatal` at start-up, naming the address.

| Variable | |
|---|---|
| `BOF3X_STATEHASH_FOLD` | an address, as `0x70000000`: also hash every word whose value lies in the image placed there - its `0x587000` bytes to `.pool`'s end - as at `0x400000`. Set it on the run at `0x400000` that is compared with a run whose image lies at that address. Unset, nothing is folded at `0x400000` |

**The header.** `BOF3SH4\0` adds two `u32`s after the flags: the image's
base during the run and the fold address (0 without one). `BOF3SH5\0`
(2026-10-29) adds a third, the folded range's extent, `0x587000` (point 1),
written whether or not anything is folded:

| Version | After the flags | A folded range |
|---|---|---|
| `BOF3SH3` and older | nothing | none: the image at `0x400000`, nothing folded |
| `BOF3SH4` | `u32` image base, `u32` fold address | `[F, F + 0x53F000)`, read so by the tool (the header does not say) |
| `BOF3SH5` | `u32` image base, `u32` fold address, `u32` extent | `[F, F + extent)`: `0x587000`, the image to `.pool`'s end |

The tool reads all five versions; an older file is a run at `0x400000` that
folded nothing. **Runs whose folded ranges differ are refused**, `diff` and
`check` alike (point 3 of the measurements: such runs differ wherever game
data lies in a range one side folded), with a message naming both - and
since 2026-10-29 runs that folded the same bases over different extents (a
`BOF3SH4` file beside a `BOF3SH5`) too, since a word between the two ends is
folded on one side and raw on the other. With nothing folded the extent
changes nothing: a `BOF3SH5` run at `0x400000` without
`BOF3X_STATEHASH_FOLD` hashes as `BOF3SH3` and `BOF3SH4` did, bit for bit,
and compares with them as before, so no reference is re-recorded. Runs that
folded the same ranges compare whatever their bases. `info` names the base,
the ranges and the extent.

**The tool's other changes.** `bytes --fold ADDR` folds both raw dumps as
the hash does (a dump keeps the raw bytes), for section 2's loop across two
bases. The notes `diff` and `check` print for runs hashed by different rules
(section 7: a `BOF3SH2` file beside a `BOF3SH3`; the battle message words)
sat after `same_headers`' `return` from 2026-10-11 and were never printed;
they print again. On the ten routes, `check` of `cn_<route>_b1027` against
the `orig4` pairs gives the same output and exit code from the tool of this
change as from `main`'s.

**The tests.**

- **In the DLL** (`statehash.cpp` `SelfTest`, run by every
  `BOF3X_SELFTEST_ONLY` start in either host, with or without
  `BOF3X_STATEHASH`): a synthetic page as the image at `0x400000` leaves it,
  and the same page with the image at `0x70000000` - 260 image pointers moved
  by `0x6FC00000`, 129 of them listed as slots and the rest not; 129 data
  words in the moved range and 121 numbers that read as image addresses,
  unmoved; a skip range over a pointer. Folding `0x70000000` the two hash
  the same; without the fold they differ; a byte changed is seen through the
  fold; with no fold the page hashes as its masked bytes. The log line
  `statehash   self-test: ...` says so. Measured: exit 0 in both hosts; a
  planted fault (the fold off by 4) exits 3 with the `Fatal` naming both
  hashes.
- **In the tool:** `python tools/statehash.py selftest` - a synthetic `.data`
  with every image pointer moved by a constant compares equal under
  `bytes --fold` and differs raw and with a byte changed; `BOF3SH3` and
  `BOF3SH4` files read alike; a moved run against a run at `0x400000` folding
  its base is compared, against one that folded nothing or another range,
  refused.
- **`.pool`, from `BOF3SH5`** (2026-10-29,
  [`statehash-pool-fold.md`](statehash-pool-fold.md) 2.1). In the DLL the
  mixed page's draws span the whole extent and add 111 pointers into `.pool`
  moved with the image, and a page of its own holds 520 pointers into
  `.pool` with the image at `0x70000000` and 504 ordering-table links into
  it with the image at `0x00A00000`: folding both bases it hashes as at
  `0x400000`, differs without the fold and with a byte changed. Measured
  with the extent put back to `0x53F000` in a scratch build: exit 3, "the
  page with the image at 0x70000000 hashes 0x2340E720, at 0x400000
  0x17D605B3", and with that check made a log line, "a page of pointers and
  links into .pool ... the extent 0x53F000 does not reach .pool's end". The
  tool's self-test adds 21,142 `.pool` pointers to the synthetic `.data`
  and 88,883 `.pool` links to the links' dump: equal folded over `0x587000`,
  differing over `0x53F000` and with a byte changed; and a `BOF3SH4` run
  folding a base against a `BOF3SH5` run folding the same base is refused
  both ways, while unfolded files of every version compare as before.

**What it does not do.**

- **An unaligned pointer is not folded.** It shows as a difference between
  bases on its page - seen, not hidden. None was looked for.
- **One collision is hidden by design:** a word holding a pointer `F + k` on
  one side and the number `0x400000 + k` on the other hashes alike. A number
  of that shape at a moved base is a stale address of the old image, which
  stage C's proof wants to see, not to hide; it is not expected, and it
  cannot be told apart in a hash.
- **The fold cannot tell a heap pointer from an image pointer in its range**
  (measured on the stage C1 proof, 2026-10-28). A folded range is chosen
  clear of the moved image's own process's heap, but a process at `0x400000`
  has its heap where the moved image lies: on `cutsceneAndNue` the music
  stream's heap pointers (`Music_FileSize`, `SaveMenu_StreamData`,
  `Music_FileLoops` and their neighbours, on pages `0x904000`, `0x665000`,
  `0x6BD000`, `0x7DE000`) land in `0xA00000..0xF3F000` in one process and
  fold, and not in the other, intermittently to the end (859 of 7,220 ticks).
  Capcom's folded pair and ours at `0x400000` folded alike both differ from
  the moved run there; ours at `0x400000` against the moved run, `diff`,
  shows only the transient VRAM, sound and busy pages. So **the proof of a
  move is ours against ours**: (1) ours at `0x400000`, unfolded, against the
  `orig4` pair - the route's signature pages, and nothing else; (2) ours moved
  against ours at `0x400000` with the same fold, by `statehash.py diff` - the
  noise pages only. Capcom's folded pair is a cross-check, not the gate; its
  misses on pages of heap pointers are this limit, expected.
- **The raw dumps stay raw**, at the image's place: `bytes --fold`
  compares them.

**Code words bound to our functions: flags bit 2** (the relocatable-image
round's stage C2, 2026-10-29). In `bof3x.exe` the stub page is a no-access
trap, and every code word of the game's - the 8,673 load-time words of
`exe-pointers.tsv` whose target has a function of ours, a task's entry, a
hook the game calls, and every copy the game's logic makes of one - holds
the VA's **place**: a jump of ours to its function at `(top << 24) | VA`
(`src/hook/bind.cpp`; the top byte 0x7C, else 0x70, 0x7E, 0x7B, 0x7D), where
`BOF3.exe` holds Capcom's VA - the same word in all but its top byte. Section 7's rule would hash such a word raw or as the code tag,
and every page with one would differ from Capcom's references. So, under the
same normalisation switch (`BOF3X_STATEHASH_RAW` unset):

1. **Every aligned word** of a page, slot or not, whose value is exactly an
   entry of the table is hashed as that entry's VA, **with no index mixed
   in**: it hashes as Capcom's raw word would. The test is by value, because
   the game copies code words from table to record and so no list of
   locations holds them all; and it is safe by value because no value of the
   game's data is `(top << 24) | a bound VA` for the top bytes used - measured
   over the 219 raw dumps of `analysis/statehash` and the round's 8 (227 in
   all): of the top bytes 0x20..0x7F, 0x7C, 0x70, 0x7E, 0x7B and 0x7D have no
   such word. A word one byte into a place is not renamed.
   **Why the VA's low three bytes** (the stage C2 proof's whelpBoss,
   2026-10-29): Capcom's code reads past its own tables into the code-pointer
   tables after them, so a byte of a code word is game data too -
   `EffectKind0B_Rise` reads its s8 rise table `0x653AB0` at `+9 >> 2`, which
   reaches 16, the low byte of `EffectKind0B_States[0]`: `0x80` in Capcom's
   word, -128 added to the effect's screen y (`Effect_Objects` +0x7A, the high
   half of the float, -38.0 against 138.0 with a place at `0x47E9xxxx`). With
   the VA's low three bytes in the place, such a byte, a low halfword and a
   24-bit link packed from a code word are Capcom's; only the top byte
   differs.
2. **Nothing else is renamed.** The first rule (the C2 build of 2026-10-28)
   renamed a word holding **our function's own address** - and the game's
   data holds such values as data: on the combat route the VRAM shadow's
   `0x7606F8` is `0x10770000` (a texel pair, the start of our
   `BattleAction_Kind3Wait`), and six area tables hold `0x1000FE40` (the
   address of the DirectSoundCreate thunk then). Eight pages differed from
   the `orig4` pair from tick 0 or 1, in both hosts alike (a hosted run of
   that build hashed them the same wrong way); the CLUT strips and the unpack
   scratch later. A function of ours serving several VAs is no cause: the
   area tables' cells that hold `0x403050` (`Area22_ArmTailOnYes`) in three
   tables, or `BareRet` three times, hold the same VA in Capcom's file.
3. **Hosted** there is no table and nothing is renamed: a hosted run hashes
   as before flags bit 2, bit for bit.
4. **The census** counts a word holding a place at its time as a slot of
   Capcom's, as it counted the VA that word replaced.
5. **The header** sets bit 2 of the flags (with bits 0 and 1: 7 when
   normalising). `statehash.py info` says "bound code words as their VAs",
   and `diff` / `check` print a note, not a refusal, for runs that differ in
   the bit.
6. **The test** (`statehash.cpp` `SelfTest`, both hosts): a page of data
   holding our functions' addresses as data words hashes as its raw bytes; in
   `bof3x.exe`, a page of Capcom's code VAs and the same page holding their
   places - two cells of two VAs among them - hash alike with the
   normalisation and differ without it, and a word one byte into a place is
   not renamed. A planted fault (the by-function rule put back) exits 3 with
   "a page of data holding our functions' addresses does not hash as its raw
   bytes".
7. **The watch** (`statehash.cpp` `Watch`, `bof3x.exe` only, no hash changed): on
   every page whose hash changed, an aligned word holding our function's own
   address where a bound function starts, or a value inside the table that is
   not an entry, is logged once (`statehash   watch: tick T, the word at ...`,
   at most 64 lines a run) - a code word our code stored without
   `::bof3::Code()`, which hashes raw where Capcom's run holds the VA. A texel
   pair equal to such an address is logged too; where it lies says which.
8. **The check against Capcom's references is where the map matters.** A
   moved run against ours at `0x400000` would not show a missing map - both
   sides are ours; ours at `0x400000`, unfolded, against the `orig4` pair
   would differ from tick 0 on every page holding a place. The bind table's
   log line counts them: 8,673 aligned words on 121 of `.data`'s 868 pages in
   a headless start of `bof3x.exe` at either base (`bind: ... aligned words of
   .data hold a code place`).

**Re-hashing the references.** A hash file holds page hashes, not bytes, so
no file can be re-normalised offline - and none needs to be: with nothing
folded the new hash is the old one bit for bit (design point 4), so the
`cn_<route>_orig4` / `_orig4b` pairs are already the references of this
hash. The live proof is one run of Capcom's side per reference with the
build of this change, checked against the pair (the conditions of the
`orig4` pairs, section 6). For each route of the ten, as
`C:\Users\kerok\bof3x-runs\ri1027\ra2\rehash.sh` writes it, with `$L` a
clean launcher copy of the build (no ini; `bof3x-launcher.exe`,
`bof3x-launcher-dev.exe`, `bof3x.dll`, `bof3x.exe`) and `--slot0-hold` on
`shop` only:

    BOF3X_OPT=none BOF3X_LAYERING=0 BOF3X_STATEHASH_SKIP="$R/tools/statehash_skip.txt" \
      python tools/input_run.py tools/recipes/<route>.txt --out $OUT/out/<route>_orig4r \
      --no-front --game "$R/bof3" --launcher $L/bof3x-launcher.exe --slot0-wait 2400 \
      --minutes 40 --original "*,-Game_Clock" --env BOF3X_STATEHASH="$OUT/cn_<route>_orig4r.sh"
    python tools/statehash.py check cn_<route>_orig4.sh cn_<route>_orig4b.sh $OUT/cn_<route>_orig4r.sh

and again as `_orig4rb`. The tool of this change reads `BOF3SH4`; `main`'s
before the merge does not. **Pass:** every `check` exits 0 - each new run
identical to the pair on every page and tick where the pair agrees, pair
for pair. A reported page is read by section 2's loop; the save-slot pages
`0x905000` and `0x92A000` from a route's first save-list read are the
owner's saves (section 6), confirmed by a run of `main`'s build on the
same side showing the same.

**The references for stage C's proof** are recorded when its base is known:
the same command with `--env BOF3X_STATEHASH_FOLD=<the base>` added, on Capcom's
side (`cn_<route>_orig5f` / `_orig5fb`), and the runs of ours at `0x400000`
with the same fold; the run at the moved base needs no fold switch, its base
is folded. Such a pair cannot be checked against the `orig4` pairs (the tool
refuses it): its pass is the two agreeing as `orig4` and `orig4b` do (`diff`,
no page but the noise pages section 6 names).

## 9. The based build against the narrow one: the words that hash differently (2026-12-03, WC0-h)

**Status:** a reading and a design, before any based run
([`wide-image-stage-c.md`](wide-image-stage-c.md) 2.3, R8, R9; unit WC0-h).
Nothing here was built or run; the measurements cited are older runs' logs
and dumps, read again. **The owner's call 2 of stage C, answered
2026-12-03: "identical but for listed pairs"** - the hash stays as it is,
and a route passes when every word that differs is a pair this section
lists (9.5). The other answer, not taken, is in 9.6.

The two comparisons the rule serves, run in parallel (the coordinator,
2026-12-03): **the based ELF against the narrow ELF** on the laptop, and
**the based Windows exe against the narrow 64-bit exe host** on the
desktop. Where the two differ is said at each place.

### 9.1 What decides how a word is hashed

Read today in `src/hook/statehash.cpp` and `src/hook/span_words.h`:

- **The skip list first** (`HashNormalised`, `statehash.cpp:274-278`): a
  word in a range of `tools/statehash_skip.txt` (179 ranges) is zero on
  both sides. Kind **S** below.
- **Capcom's pointer slots** (`g_sites`, `statehash.cpp:673-691`): the
  aligned words of `.data` whose value lay in `BOF3.exe`'s image before the
  injects, plus the 17 run-time slots (`0x93C2C4 + 8 i`, `0x93B8E4`). This
  is the hash's own list, not `span_words.h`'s `g_slots` (the quicksave's;
  the same test without the folds and the bound code words). A slot whose
  value `g_ours.Named` names is hashed as `0x80000000 | FNV-1a` of the
  bytes it points at, up to the NUL, at most 256, within the section
  (`Identity`, `statehash.cpp:213-224`), and its index is mixed in after
  (`:297-310`, `:330`). Kind **N**: hashed by content on both sides.
- **`OurImage`** (`span_words.h:169-212`): narrow, our module's loaded
  sections read at start (`0x10000000..0x1269E9D8` in the narrow ELF of
  stage B's WSL routes, by their logs' `statehash   our image` line; the
  Windows narrow DLL at its fixed base `0x10000000`, `CMakeLists.txt:498`);
  based, the room of ours alone, `0x01000000..0x02000000`, one content
  section (`span_words.h:177-187`).
- **Everything else is hashed raw.** A word of ours outside the skip list
  and outside a slot holds `0x10xxxxxx`-`0x12xxxxxx` in the narrow build
  and `0x01xxxxxx` in the based one. Kind **R**: a difference between the
  builds wherever such a word is non-zero at a latch.

### 9.2 The room's 43 objects

Stage B's WB3a table lists 42; the code has 43 `BOF3_IN_WINDOW` objects
(`grep`): the 42 and `sound_in.cpp:228`'s self-test stand-in `file`
(WB3b's). "Holder" is the store that writes the word; "on a route" says
whether the ten routes reach the store, under the two conditions met so
far: **no language** (the `orig6` install, `D:\bof3x-runs\orig6\home`, the
Windows routes) and **`en-US`** (the WSL's `us` home of stage B's
`~/bof3x-runs/sb2-routes`: every one of its 21 logs says `preset
recommended (BOF3X_PRESET), language en-US`, though `route.sh` unsets
`BOF3X_LANG`; the launcher's settings set it). The laptop's Linux pair
runs under whichever home it is given; **which language the based routes
run under is the first thing to fix**, since most of the room is named by
game words only under an overlay.

| Object (file:line of the declaration) | Game words that hold its address (holder) | Kind | On a route |
|---|---|---|---|
| render `g_dd`, `g_device`, `g_viewport`, `g_material` (`render_shim.cpp:141-144`) | `Dd_DirectDraw` `0x7CC334`, the cell `0x7CC34C`, `D3d_Device` `0x7CC350`, `D3d_Viewport` `0x7CC354`, `D3d_BackMaterial` `0x7CC358` (`d3d.cpp:3680-3681, 3693, 3706-3707`) | S (`0x7CAE38 5440`) | yes, both |
| sound `g_device`, `g_pool` (`sound_sdl.cpp:223-224`) | `Snd_Device` `0x7DE3BC`, `Snd_Primary` `0x7DE3C0`, `Music_Buffer` `0x7DE3C4`, `SndStream_Buffer` `0x7DE3C8`, `Music_Notify` `0x7DE3CC` (a field inside a buffer, `sound_sdl.cpp:602`), the bank entries' `+4` in `Sound_Banks`, `Sound_Channels` (`PutObject`, `sound_sdl.cpp:505, 527, 585, 607`; `music.cpp:480, 797`; `sound.cpp:776`; `sound_ours.cpp:1153-1154, 1199`) | S (`0x7DE3B4 40`, `0x6BC928 5400`, `0x6BC8C8 92`) | yes, both (with `SoundSdl` on) |
| `fmt_mono`, `fmt_ring`, `fmt_8` (`sound_sdl.cpp:1025, 1122, 1163`) | a test descriptor's word | none: the self-test, under `BOF3X_SELFTEST_ONLY` (`sound_sdl.cpp:1247`), which ends before a tick | no |
| the moved system pool (`msg_pool.cpp:86`, function-local) | the battle message ring `0x93C2C4 + 8 i` (`BattleQueue_Push`, `battle_banner.cpp:251-258`, and the direct stores of `battle_item_cmd.cpp:1263, 1586, 1648, 1759, 1797, 1830` through `kQueue` `0x93C2C0`); `0x93B8E4` (`battle_result.cpp:150, 287, 356`) | N (run-time slots) | under an overlay only (`MsgPool_Relocate`, `dat_load.cpp:910`) |
| the same pool | `Msgbox_Base`, `MenuWindows_ListText`, `Msgbox_Resume` `0x7DEE4C..0x7DEE57`; `0x93B8FC` (section 7 and 4's 179th range) | S | overlay only |
| `g_messages` (`battle_text.cpp:46`) | the banner table `0x669DE0`, 12 words (`battle_text.cpp:74`); `BattleBanner_SetMessage` copies the bytes, not the word | N | overlay only |
| `g_ctrl` (`config_text.cpp:72`) | the controller table `0x66A368`, 6 words (`config_text.cpp:291`) | N | overlay only |
| `g_labels` (`config_text.cpp:77`) | code operands at `0x461832..0x46185A` and our `g_ops` (`config_text.cpp:302-305`): no word of `.data` | none | - |
| pause `g_text` (`pause_text.cpp:53`) | `0x66A418`, `0x66A41C`, `0x66A448`, `0x66A44C` (`pause_text.cpp:86`) | S (`0x66A418 8`, `0x66A448 8`); also slots | overlay only |
| `g_particles` (`effect_kind_43.cpp:151`) | `Particles()` into locals (`:287, 343, 360`): no word of `.data` | none | - |
| `g_pixels` (`effect_kind_a0.cpp:209`) | **`Rest3f_PartCursor` `0x6769B4`** (`effect_kind_a0.cpp:290`, the room's start; `:339`, advanced by `kPartStride`) | **R**, page `0x676000`, unless the word is a census slot (its value in `BOF3.exe`'s file decides; not read) | when kinds 0xA1 / 0xA3 run with `PixelRoom` on (on in the WSL logs); which of the ten routes reach them is not read |
| `g_far` (`sprt_draw.cpp:83`) | our `g_far_base` (`sprt_draw.cpp:84, 137`): no word of `.data` | none | - |
| `g_extra` (`map_rim.cpp:34`) | an empty list's tail `self` inside it (`map_rim.cpp:216-218`); `Gfx_OtPointers` takes a list's tail only when the list is not empty (`area_map.cpp:184-192, 1871-1879`), a packet's place | none found | only with the grown view ring (DIV-0041), "idle (the view is not wide)" in the WSL logs |
| `g_warp_message` (`field_7.cpp:441`) | `Msgbox_Base`, `MenuWindows_ListText` (`field_7.cpp:549-550`) | S | with TownWarp (DIV-0225) and its mod only |
| `kLabelCodes`, `g_disc_labels`, `g_heads` (`fishing_text.cpp:108, 145, 137`) | draw arguments (`effect_kind_0f.cpp:133, 136, 472`; `MessageLine`, `DrawText`, `:164-183`) | none found (the draws were read to Capcom's text draw, not into it) | - |
| **`g_lines`** (`fishing_text.cpp:135`) | the line records `0x653B98 + 8 i`, 13 (`fishing_text.cpp:254`) | N | overlay only |
| the same | **`Effect_Objects` records' `+0x50` and `+0x54`** (a kind-0xF record's typing and scrolling cursors: `effect_kind_0f.cpp:1622, 1651, 1654, 1782, 1786, 1789`; copied from record 0 by `EffectKind0A_Follow`, `:1266-1267`) | **R**, page `0x7E1000` | overlay only; **measured**: Y1's `masterAndManillo` under `en-US`, ticks 715 on ([`state-by-name-sites.md`](state-by-name-sites.md) "The state hash"), and the state-by-name proof's `mm1600`, `cf1500`, `cf3600` |
| `g_tabs` (`fishing_text.cpp:136`) | the tab table `0x66A088`, 3 words (`fishing_text.cpp:254`) | N | overlay only |
| the twelve labels buffers (`labels.cpp:249-260`) | the groups' pointer tables in `.data` (`labels.cpp:505`; the tables `labels.cpp:280-409`); the groups with no table are named by code operands and `Labels_Slot`, whose callers copy the bytes (`battle_extra.cpp:334-336`) or draw | N | overlay only |
| `g_slides` (`widescreen.cpp:146`) | our `menu_draw_helpers::g` (`menu_list.cpp:606`) and `rest_2h::g_master_bound` (`shop_win_2.cpp:486`): no word of `.data` | none | - |
| `g_fakes`, `g_fake_device` (`sound_ours.cpp:1384, 1387`) | `Sound_Channels` and the sound words, inside `sound_snapshot::SelfTest` | none (self-test) | no |
| `kTextA`, `kTextB`, `g_test_warp_page` (`snapshot.cpp:2252-2254`) | the text words, inside the snapshot's self-test | none (self-test) | no |
| `file` (`sound_in.cpp:228`) | `Music_File` `0x6BDE50`, inside the self-test | none (self-test; S besides) | no |

**So the objects give two kinds of R word**, both on pages the hash reads
raw: the kind-0xF effect records' cursors into `g_lines` (page
`0x7E1000`, measured) and `Rest3f_PartCursor` into `g_pixels` (page
`0x676000`, by reading). Every other object's word is in a slot (N), in
the skip list (S), or in no word of `.data`.

### 9.3 The `move` rows of `analysis/based_verdicts.tsv`

131 rows (`awk -F'\t' '$8=="move"'`). By the object each names:

| Rows | Object | Placed |
|---|---|---|
| 22 (`battle_action.cpp`, `battle_intro.cpp`, `battle_item_cmd.cpp`, `battle_result.cpp`, `foretell.cpp`, `sanctuary_mote.cpp`, `skill_steal.cpp`, `steal.cpp`, `snapshot.cpp:593`) | the moved system pool | N (the ring and `0x93B8E4`, 9.2); `snapshot.cpp:593` is the quicksave's naming, no store |
| `window.cpp:718`, `msgbox_callees.h:147`, `msg_box.cpp:303, 304` | the list text; the reading row's composed messages (the arena in the based build) | S (`0x7DEE4C 12`) |
| 21 (`sound_sdl.cpp:141, 989`, `music.cpp:453, 480`, `sound.cpp:776`, `sound_ours.cpp:1153..1452`) | sound `g_device`, `g_pool`, the mp3 `Decoder` | S (9.2; `Music_Decoder` `0x7DE3D0`) |
| `sound.cpp:763` | a bank payload (heap) | S (`Sound_Banks`) |
| `sound_sdl.cpp:1024..1173`, `sound_ours.cpp:1658..1811`, `sound_in.cpp:238`, `snapshot.cpp:2036..2657`, `gfx_snapshot.cpp:637..642` | self-tests' stand-ins | none: no tick |
| `battle_text.cpp:66`, `config_text.cpp:291, 303`, `labels.cpp:451, 481`, `fishing_text.cpp:243, 249`, `pause_text.cpp:81` | text rooms | N, and S for the pause lines (9.2) |
| `battle_extra.cpp:335`, `identify.cpp:452, 454` | labels buffers through `Labels_Slot` | none: the bytes are copied (`Memcpy`), and `identify.cpp:452`'s high half rides in a draw's count, which `Text_DrawString` takes as a byte (`text.cpp:185`) |
| `effect_kind_0f.cpp:133, 136` | `kLabelCodes`, `g_disc_labels` | none found (9.2) |
| `effect_kind_43.cpp:151` | `g_particles` | none |
| `effect_kind_a0.cpp:209` | `g_pixels` | **R** `0x6769B4` (9.2) |
| `field_7.cpp:548, 549` | `g_warp_message` | S |
| `menu_list.cpp:601` (now `:606`), `shop_win_2.cpp:486` | `g_slides` | none |
| `sprt_draw.cpp:137` | `g_far` | none |
| `gfx_snapshot.cpp:294, 492` | `g_extra` | none (the quicksave's rebase) |
| `d3d.cpp:791, 3680..3707`, `render_shim.cpp:561, 689, 757` | the render singletons, every `Surface` and its pixels (`LowAlloc`) | S (`0x7CAE38 5440`, `Gfx_TexCache` `0x6C3F40 24576`, the 128 `Font_TexCache` pairs, `D3d_BackMaterialHandle`'s range) |
| `mp3.cpp:119` | the decoder's frame word | inside the decoder (the heap), not `.data` |
| `rdata_consts.h:140` | `kCopies` | none found: `rdata::Const` is read through as an operand (`area_w1f_callees.h:171` and the rest); the based build answers `Img(pc)` |
| `scena_sc15.cpp:213` | `g_roll_text` (the arena in the based build) | our `g_roll_lines`; the staff roll (chapter 17) is on none of the ten routes |

### 9.4 Words of ours that are not the room's

The same three kinds apply to every value of ours a game word holds. Read
for this section:

- **Heap words.** The narrow ELF's arena lies at `0xF0000000` (the WSL
  logs: `heap  the arena (BOF3X_ARENA): 256 MB reserved at
  0xF0000000..0x100000000`; `LowArena::Open` takes the highest free run
  above 2 GB, `heap_arena.cpp:52-99`), the based one at `0x80000000`
  (`crt_rest.cpp`'s based `OpenArena`), so **every heap word differs by
  `0x70000000`** - and the based build also takes more blocks from the arena
  (the staff roll's text at the overlay's load, the decoder, the reading
  row's messages, the surfaces on Windows), so later blocks lie elsewhere
  too. On Windows the narrow exe host's heap is the toolchain's (the arena
  is off unless `BOF3X_ARENA=1`, `crt_rest.cpp`), the based one the arena.
  **Expected S**: the Windows exe hosts against the Linux ELF under `orig6`
  (two different heaps) were identical on nine routes at both widths
  (section 6, 2026-11-24), so no heap word outside the skip list is hashed
  at a latch on those routes. Not measured under `en-US`.
- **`File_Slots` `0x7DE3E4`, 16 words: R, page `0x7DE000`** (outside the
  skip list: `0x7DE3E0 4` ends where it starts). The holder is `file.cpp:107,
  131`. Narrow: a `FILE*` below 4 GB as it is (the brk heap on Linux, the
  toolchain heap on Windows; `file_token.h:1-25`); based: the table index
  + 1. **Expected 0 at every latch**: the 32-bit and 64-bit Windows exe
  hosts, whose `FILE*` differ, were identical on the ten routes
  ([`wide-image-stage-b.md`](wide-image-stage-b.md) "Wave 5 as run"), so no
  stream is open at a latch there. Not measured under `en-US`.
- **`Music_Events`** (index + 1 in the based build, an event of ours
  narrow), **`Game_Hwnd`, `Game_HInstance`**, the DirectInput words: S.
- **Code words.** A bound code word is hashed as its VA in both builds
  (flags bit 2, section 8); the based form is WC1-l's (`statehash.cpp:496`).
  An own-page token is hashed raw in both, so it agrees only if both builds
  give the function the same index - WC0-d1's rule. By reading the
  `OwnCode` sites, the ones that store into `.data` are self-tests
  (`wide_rand.cpp:392-393`, `kind2_object.cpp:294`) or our own statics.
- **A slot holding a number.** About 7,358 of the 26,189 census slots are
  numbers that look like image addresses (section 8, measured 1). At run time
  any slot may hold any value: one in `0x01000000..0x02000000` is hashed by
  content in the based build and raw in the narrow one; one in the narrow
  module's range, the reverse. Measured on the narrow side only: the 25 logs
  of the WSL's `language original` runs (`~/bof3x-runs/lcB/b2d/out`) print
  `tick 0: 0 of Capcom's pointer slots hold a pointer of ours` and no later
  count, so no slot held a value in the narrow module's range on those
  routes. For the room's range, a scan of the Linux dumps `cn_combat_t2`
  (ticks 1000, 2000) and `cn_shop_w3` / `_d3` (2740, 3000), taking as slots
  the tick-0 dump's words into the image (17,294; an approximation of the
  census, which is taken before the injects), found **0** such words
  holding a room value (`D:\bof3x-runs\sc\wc0h-scratch\slotroom.py`). Not a
  proof: R9's runs read it (9.5, the count line).

**Found while reading, for the based build's first runs (not hash words):**

1. **`OurImage` lists the whole room, `0x01000000..0x02000000`, but only
   the blocks taken are committed** (`window_room.cpp`, 64 KB grains; the
   room's objects take 905,197 bytes at most, WB3a). A slot holding a value
   past the committed part - a number, as above - makes `Identity` read an
   uncommitted page of the window: a fault in the hash, not a difference.
   Listing `[kRoomLo, kRoomLo + RoomUsed())` (rounded to the grain) closes
   it and narrows the range a number can fall in from 16 MB to about 1 MB.
   The quicksave's naming reads the same table (design 5.6). A later unit's
   (`span_words.h`).
2. **`Overlay_Text` `0x6BC62C` is stored with statics of ours outside the
   room**: `quick_menu.cpp:509, 802` (`g_f7_line`), `snapshot.cpp:1748`
   (`g_overlay`), `magic_080.cpp:345, 590` (string literals). It is a
   `Slot32` (a pointer-typed row, `width_census.tsv`'s `ptr_member` row), so
   in the based build each store is `Low32` of an address outside the
   window: a `Fatal` (`image_base.h:201-215`). `based_census.tsv` classes the
   six sites `image` (rows 2928-2929, 3081-3083, 3832); five are not.
   `snapshot.cpp:1748` runs on every quicksave take and load message, so
   WC3-q meets it first. The hash skips the word (S); the based build stops
   before it is hashed.
3. **Two namespace-scope initialisers read `g_slides` before its own may
   have run**: `menu_list.cpp:606` (`kOriginals`) and `shop_win_2.cpp:486`
   (`g_master_bound`) call `Widescreen_SlideOperand`, which walks `g_slides`
   (`widescreen.cpp:337-341`). In the based build `g_slides` is a reference
   bound by `widescreen.cpp`'s own dynamic initialiser
   (`image_base.h:371-375`), and the order of initialisers across files is
   the link's: R10's case, by reading.

### 9.5 The rule: identical but for listed pairs (decided 2026-12-03)

**What is listed.** One file (proposed `tools/statehash_pairs.txt`, kept
beside the skip list, written by the unit that builds the rule), a line a
word:

    ADDRESS STRIDE COUNT  KIND  OBJECT  # holder, file:line

- `KIND` `raw` (R: the hash differs, the rule accepts) or `slot` (N: the
  hash already agrees; listed so that the byte comparison below passes the
  word, whose raw bytes differ between the builds).
- `OBJECT` the room object's name as both maps give it (below).
- The R rows today: `0x7E11E0+0x50` and `+0x54`, stride `0x80`, 20
  records, `g_lines` (effect_kind_0f.cpp); `0x6769B4`, `g_pixels`
  (effect_kind_a0.cpp). `File_Slots` is **not** listed: it holds no object
  of ours, so a non-zero slot at a latch is a defect to read, not a pair.
- The N rows: the slot tables of 9.2.

**The maps.** A word names "an object of ours at an offset" only against
the object's place in each build:

- narrow ELF: `nm -S -C` of the ELF (static; the objects of 9.2 are
  symbols there, measured on stage B's two ELFs). Narrow Windows: the DLL's
  map at its fixed base `0x10000000` (`CMakeLists.txt:498`); the 32-bit and
  64-bit DLLs place the objects differently.
- based (both systems): the room's blocks are taken at run time, so no file
  holds their places. **The based build must log one line a block** -
  `room  <name> 0x01xxxxxx <bytes>` from `BOF3_IN_WINDOW` (the macro has
  the name) - and the rule reads it from the run's log. Not written today;
  a `src/` change for WC1-l or WC2-s, a log line, no ledger entry. R9 says
  the order is one per link, so one log serves every run of a build.

**The comparison, in `statehash.py`'s terms.** The hash file holds page
hashes, not words, so the rule runs on raw dumps:

1. `check REF REFB NEW` (or `diff NARROW BASED`) as today, under the same
   skip list; the narrow pair is the reference (round doc stage D: no new
   references). Pages none of whose ticks differ pass. **The header**: both
   builds write `BOF3SH5` with flags 7 and nothing folded, so `same_headers`
   accepts them as they are; nothing in the header says "based".
2. For each reported page, both builds run again with
   `BOF3X_STATEHASH_DUMP` at the page's first and last differing tick and
   at every 500th tick between (the runs are deterministic: R9's noise
   floor is what says so for the based side).
3. A new subcommand, `statehash.py pairs NARROW.T.bin BASED.T.bin --pairs
   tools/statehash_pairs.txt --narrow-map MAP --based-log LOG --page P`:
   `bytes`' comparison (`compare_dumps`) restricted to the page, after the
   skip list's mask, with each differing aligned word tested against the
   listed rows. A word is **accepted** when its address is a listed row's
   and, for that row's object, `narrow = narrow_place + k` and `based =
   room_place + k` with the same `k`, `0 <= k < size`. A word whose two
   values are both zero is equal and never seen. Exit 0 when every
   differing byte of the page lies in an accepted word; each accepted word
   is printed with its object, offset and holder, each other byte as
   `bytes` prints it, and exit 1.
4. **The count line beside it**: each run's log prints `statehash   tick N:
   K of Capcom's pointer slots hold a pointer of ours` when K changes
   (`statehash.cpp`). The narrow and based runs must print the same K at the
   same ticks: a slot holding a number in one build's range of ours and not
   the other's (9.4) changes K on one side only. The tool reads both logs
   and refuses a mismatch.
5. **The pass for a route**: `check` exits 0, or every reported page passes
   3 at every dumped tick and the K lines agree. Anything else is a defect
   (stage C 2.3).

**What the rule cannot see**, said with it: a page that differs at a tick
not dumped is accepted by the dumped ticks around it; and a slot's content
is not in a dump (it is our bytes), so on a page that holds an N word and
also differs for another reason the content behind the slot is checked by
the hash alone. No page of 9.2 holds both an R word and an N word of ours
(`0x7E1000` and `0x676000` hold no slot of ours by reading; the census
logs list none there). And `statehash_explain.py` hashes a page as a run
with no language layer (its docstring), so under an overlay its self-check
fails on the N pages; the rule does not use it.

**Where the two pairs differ.**

| | Linux: based ELF / narrow ELF | Windows: based exe / narrow 64-bit exe host |
|---|---|---|
| our objects, narrow | the ELF's `.data` / `.bss`, `0x10000000..0x1269E9D8` (no PIE) | the DLL at `0x10000000`, fixed |
| our module, based | PIE, anywhere; only the room is named | the DLL above 4 GB (call 4's recommendation) |
| heap, narrow | the arena at `0xF0000000` | the toolchain's heap (`BOF3X_ARENA` unset) |
| `FILE*` in `File_Slots`, narrow | glibc's, in the brk heap below 4 GB | the toolchain's, below 4 GB |
| sound | `SoundSdl`'s objects | the same with `SoundSdl` on; DirectSound's own objects with it off (S either way) |
| language | the home's: `en-US` in the WSL's `us` home | `orig6`: none |

Under no language the R rows of 9.2 are never written (the fishing lines
and the pool are the overlay's), so the Windows pair is expected to be
identical outright, and the Linux pair, if run under `en-US`, to differ on
`0x7E1000` (on `masterAndManillo` and `caughFish`, where Y1 and the proof
saw it) and on `0x676000` where kinds 0xA1 / 0xA3 run.

### 9.6 The answer not taken: the hash names those words

The stricter answer was strict identity, with the hash taught to hash the
R words by content: a new header version (`BOF3SH6`) and a flag bit, the
two `Effect_Objects` fields of a kind-0xF record and `Rest3f_PartCursor`
added as run-time slots by rule (as `span_words.h`'s `LineCursorRecord`
already names them for the quicksave), and `OurImage`'s based range cut to
the room's used part. Every narrow reference would then be recorded again
on both systems, since a run under the new rule hashes those pages
differently from the references under the old one. It is the stronger
proof (no dump step, every tick compared) and the larger change; not taken.
