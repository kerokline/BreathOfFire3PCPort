# The source-layout round: staging (IDEAS I44's last step, I5 folded in)

**Status:** STABLE (stages C and D and the cleanup round merged as PR #217, 2026-11-10. Stage A merged with PR #207 on 2026-11-07; stages B0
and B, the moves, merged as PR #214 on 2026-11-09, section 4; **stage C run
2026-11-09** on `source-layout/stage-c` off `main` `1a817eba`, section 5
"Stage C as run": 177 pure shells retired, the fuzz files and 158 files of
ours moved whole into the folders, both gates 0 differ, the three self-tests
pass, [`source-layout.md`](source-layout.md) the tree's reader. **The cleanup
round, IDEAS I60, run the same evening on that branch** at the owner's word,
section 5 "The cleanup round, I60, as run": `-fno-auto-import`, 41 more
seams, each switch and its arming beside its reader, 39 more shells retired,
and a regression of stage B's found and repaired - checks that ran before
the bind they test. **Stage D, the ten-route proof, run 2026-11-09 night**
for stage C and I60 together, section 6 "Stage D as run": 50 runs, no
difference that follows the branch. Merged as PR #217, 2026-11-10.)

The typed-data round named every data access, the relocatable-image round
removed every fixed address, and the 64-bit round builds the same source at
two widths. What is still not Capcom's shape is **where the code lives**: our
301 game files are the takeover's waves (`area_w1c.cpp`, `rest_3d.cpp`,
`effect_engine_b.cpp`), cut by address range and by the order the rounds
reached them, not by the source files Capcom compiled. The owner folded I5
into I44 on 2026-10-21 as "a source-layout pass after stage 3 - which of our
files should be split or joined to match", and ordered it after the 64-bit
round ([`x64-build-round.md`](x64-build-round.md) 9).

This round recovers Capcom's translation-unit boundaries from the binary and
moves our functions so that each of our files holds whole translation units.
**It changes no function's body.** The proof is that every function compiles
to the same machine code it did before, wherever it now lives, and the state
hash on the ten routes.

## 0. What the binary and our tree say today, measured 2026-11-07

Scripts in `C:\Users\kerok\bof3x-runs\sl1107\m` (scratch; `gaps.py`,
`psxruns.py`, `xref.py`, `order.py`, `cluster.py`), over `bof3/BOF3.exe` and
`symbols.toml` at `main` `39d88ef9`. Stage A's SL1 replaces them with a
committed tool; these numbers size the round and nothing more.

| Measurement | Result | What it means |
|---|---|---|
| Functions in `.text` (`symbols.toml` `[[func]]`) | 10,100; 10,088 with `impl` | the whole game, the runtime's called entries |
| Start alignment | 10,070 of 10,100 on 16 bytes | MSVC6's per-function alignment |
| Filler before a start | `0x90` before 9,467 of 10,099; code before 486; `0x00` 143 (the high byte of a `ret n`) ; `0xCC` 3 | **no linker seam byte**: an object's edge looks like a function's edge. The boundaries must come from order, not from padding |
| PC runs whose PSX twins are in the same order (same overlay, next PSX address within `0x2000`) | 1,956 runs over the 5,613 paired functions; 1,107 of two or more, 299 of five or more, the longest 34 | both compilers emit a file's functions in source order; a run is inside one file, and a break in PSX order where PC order continues is a boundary candidate |
| Of those runs (three or more), how many of **our** files each spans | one file 580, two 85, three 25, four to seven 11 | 121 runs of Capcom's order are cut across our files today |
| `.data` (initialised) statics read by functions at most 12 apart, in address order: is the next one's reader later in `.text`? | 2,690 of 2,950 neighbours yes; longest increasing run 2,427 of 2,951 | **the linker laid `.data` in the same object order as `.text`**: a static's place in `.data` says which object it came from |
| The same for `.rdata` | 218 of 239; LIS 175 of 240 | the same, fewer anchors |
| The same for `.bss` | 904 of 1,290; LIS 308 of 1,291 | weak: uninitialised globals are partly COMMON symbols, which the linker places by its own rule; `.bss` file statics still follow object order. SL1 separates the two |
| Our files that are one contiguous `.text` run | 116 of 301; 1,201 contiguous pieces in all | most of our files interleave with others in Capcom's order |
| Candidate units from PSX order and shared `.data`/`.rdata` statics alone (functions joined when they share a run or a local static) | 1,127 joined segments of two or more holding 5,243 functions; 4,857 functions with no join yet | the joins are the sure part; the rest is placing each boundary inside the gaps, which `.data` order (above) and the call graph (a `static` function is called only inside its file) decide |
| Rich header (`tools/pe_rich.py`) | 1,009 object contributions, 110 import thunks, 16 unmarked; the largest record 712 from one tool build | [`SHARED_SOURCE.md`](SHARED_SOURCE.md) 2's ~883 objects, the runtime's and the libraries' among them. Which record is the game's is **not** established |
| Our side of a move | 343 game `.cpp` (254 `*_fuzz.cpp`), 313 files with an `_Inject()`; 600 `src/game/` lines in `CMakeLists.txt`; 1,178 `src/game/...` citations in `docs/`, 85 with a line number; 424 `static` / `inline` definitions in `src/game` | what a function's move drags with it |

The game's own code is `0x401000..0x5AB7E0`; the MP3 decoder
(`0x5AB7E0..0x5B8DA0`) and the C runtime (`0x5B9380..0x5C3660`) are out of
scope: the first is replaced (DIV-0091), the second is Microsoft's and was
replaced at its boundary ([`platform-layers-plan.md`](platform-layers-plan.md)
2.3, 2.4).

## 1. What "matching Capcom's files" means here

A **unit** is one object file of the 2001 link, recovered as a contiguous
`.text` range plus the `.data`, `.rdata` and `.bss` ranges its statics came
from. The round's target, under the owner's call 1 (section 7):

- every function of ours lives in the file of its unit, and no unit is split
  across two of our files;
- a file holds one unit (or, if the owner chooses, adjacent units of one
  subsystem - never parts of two);
- functions inside a file are in Capcom's order, so a reader walking a file
  walks the binary;
- a file's statics are the unit's statics - the typed `GameData` member stays
  the place (the image is not moved; this round changes only which source
  file names it);
- the fuzz files, the `_callees.h` headers and the `_Inject()` registrations
  follow their functions; nothing is left in a file named for a wave.

What the round does **not** do: rename functions, change a body, change a
signature, touch the image's layout, change the hosted build's clone fuzz
beyond where its files live, widen anything (I53). The typed-data round's
comments are retired after the moves, as stage E (section 5a), never inside
a move.

Units that hold only the porting house's code (the Direct3D replay, the
DirectInput and DirectSound layer, `WinMain`) were replaced by ours long ago;
where our replacement already lives under `src/render`, `src/input` or
`src/hook`, it stays there. The round lays out `src/game`.

## 2. The method: a unit table, then pure moves, then the gate

1. **The unit table** (stage A): `analysis/tu_layout.tsv`, one row per
   function - `pc`, name, unit id, the unit's `.text` range, a confidence
   (`joined` by a PSX run or a shared static; `placed` by `.data` order or
   the call graph; `guessed` by neighbourhood alone), the evidence column, and
   the proposed file. Committed with its tool and a CI check that the table
   covers every `[[func]]` with an `impl`. It holds addresses and our names,
   like `analysis/data_census.tsv`; no byte of the game.
2. **The owner reads the proposed layout** (between stages A and B): the
   unit count, the file names, the directory shape, the `guessed` rows.
3. **The moves** (stage B): `tools/move_funcs.py` moves a function's
   definition, its file-statics and helpers, its `_Inject()` lines, its fuzz
   cases and its callees-header constants, and rewrites `symbols.toml`'s
   `impl` and the build's source list. No hand edits of bodies. Each group
   moves one `.text` range.
4. **The gate after every merge:** `codegen_same.py --by-function` (SL3) on
   the i686 build: every function's disassembly identical to `main`'s,
   matched by symbol, whatever object now holds it; the initialised data the
   same by symbol. Then the hosted `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'`
   suite and the exe host's self-tests. The x86_64 preset builds.
5. **The proof** (stage D): the ten routes on the exe host against the
   current references, the state hash identical but for the run noise its
   repeats show.

Why per function and not per object: today's `codegen_same.py` compares
object by object, and every move changes two objects. The one real risk of a
move is **inlining**: a `static` helper the compiler inlined into a caller in
one file is no longer visible to a caller moved to another, and that caller's
code changes. The move tool keeps a `static` helper with all its callers
(Capcom's own `static`s are inside one unit by definition, so a correct table
never separates them); where our wave files made a helper shared that Capcom's
units do not share, it goes to a header as `inline` and the gate decides. A
differing function is a stop, not a waiver: it is moved back or explained in
the round's exception list with the reason and a fuzz or route that runs it.

## 3. Stage A: the table and the tools (three groups, in parallel, no `src/game` change)

Each group an Opus agent in its own worktree under
`C:\Users\kerok\bof3x-runs\sl<mmdd>`, reset onto the round branch's tip.
Agents run no game.

### SL1: the unit table from the PC binary
`tools/tu_census.py` and `analysis/tu_layout.tsv`, from `bof3/BOF3.exe` and
`symbols.toml`:

- the joins of section 0 (PSX order runs; a `.data` / `.rdata` static read
  only inside a short `.text` window), with each join's evidence;
- `.data` and `.rdata` order as a monotone alignment against `.text` order:
  find where the alignment steps, and place the boundary between the two
  readers that step. Separate `.bss` file statics from COMMON symbols (a
  COMMON symbol is read from several units and sorted by the linker's rule -
  measure the rule before relying on it);
- the call graph: a function called only from inside one candidate unit is a
  `static` candidate there; a function called from many units is `extern`;
  string literals and float constants in `.rdata` read by one window;
- the switch tables in `.text` (`analysis/pc_jumptables.json`) as part of
  their function, so a table never reads as a boundary;
- the Rich count as a bound: report how many units the table finds in the
  game's range, and how that compares with the Rich records;
- every boundary that two signals disagree on, listed.

Output: the TSV, the counts in this doc's section 3 "as run", a sheet of
the 50 least certain boundaries for the coordinator's read, and **the owner's
layout sheet** (section 7, calls 1..3): one row per unit with its range,
function count, a one-line description of what it does, its PSX overlay,
the proposed subsystem folder and file name, and a proposal - stand alone, or
join the named neighbour units in one file - with the reason. The owner's
examples set the tone: enemy groups apart from area data, bosses and fonts
together. Written as `analysis/tu_layout_sheet.md` (addresses, our names and
counts only; no game bytes).
Also a `--check` mode for CI: the table covers every `impl` function, and
(after stage B) every function's `impl` is its row's file.

### SL1 as run (2026-11-07, branch `source-layout/sl1`, report `sl1107\reports\sl1.md`)

Built `tools/tu_census.py` (writes the table and the sheet; `--report`
prints every measurement below, `--uncertain N` the N least certain
boundaries, `--check` is the CI check and reads only `symbols.toml` and the
table), `analysis/tu_layout.tsv` (10,088 rows: the 10,069 `impl` functions
in `0x401000..0x5AB7E0` and the 19 runtime functions as `outside`; an empty
`psx_unit_agreement` column for SL2) and `analysis/tu_layout_sheet.md` (one
row per unit). The binary's facts are cached in `analysis/` (ignored).

- **The contiguity test passes, with one qualification.** PSX-adjacent
  twins of one image (5,222 pairs, step under `0x2000`): 4,891 are close
  forward on the PC (3,838 the very next function), 83 close backward
  (1.7%: 31 by one function, 34 by two to eight, 18 by nine to forty), 248
  far (other units, placed in another order by the other linker). Of the 83,
  57 fall inside one unit of the final table: **small reorderings inside a
  unit** (a draw callback before its task on one side and after it on the
  other, `Gpu_Set*` from the PSX library's one-function objects, copied
  helpers paired to a copy). None interleaves two units, so contiguity holds
  and the table rests on it; "functions in Capcom's order" can only mean the
  PC's order for those 57.
- **`.bss` and COMMON.** By named variable, first reader in `.text`: `.bss`
  below `0x6CA000` follows object order (378 variables, LIS 301; the last
  object-ordered static `0x6C9F50`, the next read address `0x6D0000`);
  from `0x6CA000` it does not (1,326 variables, LIS 128): the COMMON symbols
  and the port's large blocks. Their rule is **not** found: neighbours share
  subsystems (`D3d_*`, `Snd_*`/`Music_*`, `Gte_*` runs from `0x7C9F44`) but
  neither text order nor size orders them. Only the lower part is used.
  `.data`: 2,808 variables, LIS 2,273; `.rdata`: 70, LIS 47.
- **Switch tables**: 424 dispatches through a `.text` table, none outside
  its function's extent.
- **Joins**: 4,910 PSX order spans, 359 `.data` and 190 `.bss` local
  statics; 2,703 segments (588 of two or more holding 7,956 functions).
  559 hard cuts (PSX image changes and steps back). Statics against PSX on
  36 boundaries (17 kept joined, 19 cut).
- **Calibration** (fires inside a PSX-joined run / across a PSX image cut,
  397 and 318 samples): `.data` order 23 / 3, `.bss` order 4 / 0, local
  code-pointer table 53 / 4, only callers 69 / 2, any call 112 / 15, same
  name prefix 303 / 25; code-pointer cells in order 99 / 156, so unused.
- **Units: 676**, at least 560 (559 disjoint hard cuts). Through the passes:
  2,703 after the joins, 2,238 after placing, 841 after name prefixes and
  calls, 676 after one- and two-function stragglers. The Rich header's C
  records are 712 (build 8799), 117 (8797) and 1 (8168): the count sits
  under the 712, but it moves with the guessed passes, and which record is
  the game's is still not established. Sizes: 68 of one function, 128 of
  two to four, 249 of five to 14, 200 of 15 to 49, 31 of 50 or more.
- **Rows**: 7,202 `joined`, 62 `placed`, 2,805 `guessed` (a row is as sure
  as the weakest step that put it in its unit). Of the local statics, all
  190 `.bss` ones and 386 of 436 `.data` ones are read inside one unit.
- **Least certain boundaries** (`--uncertain`): 36 statics against PSX, 29
  placing signals refused by a PSX cut, 28 guesses refused, 202 PSX cuts
  whose place in a twinless run is a guess, 39 boundaries with no evidence
  either way, 1,952 guessed joins. The 50 first are in the report.
- **The sheet** proposes 556 files in 14 folders (`area/` 174 units,
  `magic/` 142, `effect/` 134, `boss/` 60, `scenario/` 51 and nine more):
  509 units stand alone; the bosses join in runs (the owner's example), and
  units that share a name stem or are one function beside a neighbour of
  the same folder are proposed together. Areas never join another area.
- **Seen, not followed up**: the 15 game functions whose start is not on 16
  bytes are all in `0x5A9907..0x5AA79C` (`Task_*`, `Tex_Convert*`,
  `Font_UnpackGlyph`, `Cell_Unpack*`, `Gfx_MoveCells`, `Gfx_PackRgb`), which
  fits hand-written assembly (the Rich header has 26 objects of record 14);
  the reading of the record numbers is not verified.
- **Not verified**: that the guessed boundaries are Capcom's (2,805 rows);
  the COMMON rule; which Rich record is the game's; that a PSX twin's overlay
  is right where a helper was copied into several overlays (36 twins left
  out; the disagreements list more).

### SL2: the PlayStation side
The PSX binary is the second observation of the same tree
([`SHARED_SOURCE.md`](SHARED_SOURCE.md) 1, 2). From the sibling
(`../BreathOfFire3Recomp`, read only): the main executable's and each
overlay's function order and their `.data` / `.sdata` / `.sbss` layout (the
gp-relative blocks are per file on Psy-Q), giving PSX units the same way SL1
gives PC ones. Then the agreement: each PC unit against the PSX unit of its
twins - same set of functions, a superset (the port added code), split or
joined. An overlay (`AREA030.EMI`, `BATTLE.EMI`) is a separately linked
image, so its boundaries are independent of the main executable's: list
which PC units are one overlay's code.

Output: `analysis/tu_psx.tsv` and an agreement column SL1's table reads
(merged by the coordinator after both). Where the PSX says a unit has a name
(an overlay's file name, a debug string naming a `.c` file in either binary -
search both for `.c` and `.C` strings), record it: those are the only real
file names this round can find.

### SL2 as run (2026-11-07, branch `source-layout/sl2`, report `sl1107\reports\sl2.md`)

`tools/tu_psx.py` (reads the sibling by `--sibling`, default
`../BreathOfFire3Recomp`) writes `analysis/tu_psx.tsv` and
`analysis/tu_psx_ranges.tsv`; `--units` writes every PSX unit, `--strings`
runs the file-name search. Measured on the round branch's `symbols.toml` and
the sibling's JP images (`SLPS_009.90`, `overlay_captures_all.json`,
`emi_sections.json` with the disc). No game run, no `src/` change.

**What the PSX images offer, measured.** The brief's per-file `.sdata` /
`.sbss` blocks do not exist here: the whole boot executable has one
gp-relative access (the `gp` set-up at `0x8014AA90`, `gp` = `0x8018BC2C`) and
the 406 overlay images one between them, so Capcom built with `-G0` and every
static is reached by `lui` + offset. `.text` gives no seam either: inside the
boot executable's code functions abut with no padding (956 of 1,006
neighbour gaps in the sibling's `functions.tsv` sizes are 0; 42 of the other
50 are in Sony's libraries at `0x80178000` and up). What is
left is the order of the absolute data the functions read, and on the
overlays even that is thin: **Capcom kept most overlay variables in the boot
image's data** (`0x80143000..0x8014A000`): `GAME.EMI#0`'s functions read 424
boot-data addresses 1,994 times and 229 of their own 263 times; over the 333
overlay images, 7,117 boot-data addresses against 4,645 of their own. So an
overlay's own data orders few of its functions.

**Joins** (the tool's doc has the rules): `window` (an item of the image's own
data read only within 12 functions), `inversion` (two such items in the
opposite order to their readers - two units never invert; a drop of more than
12 functions is read as a section restart), `shared` (overlays: a boot-data
item read by at most 6 neighbouring functions), and `call` (a helper called
only by near neighbours) as a **hint column only**: on the boot image's Sony
libraries, whose duplicated statics (`memclr`, `memclr_2`, `memclr_3`;
`csqrt`; the `InitCARD`/`StartCARD`/`StopCARD` pairs; 11 groups by the
sibling's names) each mark two files, call joins put two copies in one unit 5
times in 11. The unit level (`psx_unit`: window + inversion + shared) and the
data level (`psx_unit_data`: window + inversion) put two copies in one unit 0
times in 11.

| Measurement | Result |
|---|---|
| PC functions with a PSX twin (`psx`) | 5,613: image from `psx_overlay` 4,985, from it through a capture with the same bytes 20 (`MAGIC018.EMI#3` is captured as `MAGIC008.EMI#0`, `BOSS034.EMI#15` as `BATTLE.EMI#15`, and three more), boot code 221, the one overlay whose known starts hold it 337, the overlay of its PC neighbours' twins 48; **2 unplaced**: `0x4621C0` `Title_Task` (`0x801D0C04`, in no captured or surveyed code section) and `0x510630` `AreaMap_FrameAreaBD` (`0x801F2C04` starts 41 AREA images) |
| PSX images with twins, and their functions | 334 (boot + 333 overlay images); 11,684 functions (known starts, `jal` targets and the twins) |
| Data items read, ordering domains | 5,184 items of the images' own data in 526 domains; joins found: window 775, inversion 1,138, shared 1,398, call 1,278 (hint) |
| Units (`psx_unit`) | 8,176; 755 of two or more functions holding 4,263; largest 30. Weakest link: shared 513, window 152, inversion 90; 7,421 of one function |
| Data units (`psx_unit_data`) | 9,795; 308 of two or more holding 2,197; largest 30 |
| PC rows in a unit of two or more | 2,104 of 5,613 (data level 996); 1,651 rows carry the `call_joined` hint |
| Agreement, units of two or more with twins | 551: `same` 163, `superset` 8, `subset` 169, `subset+superset` 160 - **500 (91%) contiguous on the PC** - and `interleaved` 51 |
| PC order as a check of the joins | twins of PSX neighbours are PC neighbours across 94.0% of window joins (418 pairs), 94.9% inversion (157), 92.6% shared (623), 86.0% call (506) - and **91.0% of open boundaries** (2,183). The PC keeps the PSX order across file edges as much as inside files, so PC adjacency cannot confirm a join; it only shows `call` is the weakest |
| Source-file names (deliverable 2) | see below: three, all Sony's; **no Capcom file name in either binary** |

**A unit is a lower bound.** An open boundary is one no join crosses; a real
file may hold several neighbouring units, and 7,421 functions have no join at
all (most overlay functions read no data of their own overlay). SL1 should
read `psx_unit` as "these functions are one file", never as "this is where a
file ends". The `interleaved` units (51) are where the PC puts a function
twinned into another unit between a unit's twins: either a wrong join or the
port's reorder; not separated here.

**File names in the binaries.** Searched: `BOF3.exe`, the 407 PSX images, and
all 886 files on the JP disc, for `name.c` / `.h` / `.cpp` / `.obj` / `.lib` /
`.asm` shapes, RCS `$Id:` lines, and `assert` / `__FILE__` / `.pdb` / `RSDS` /
`NB10` text. The PC exe has none: no hit, no debug directory, no PDB path.
The PSX has exactly three real names, each an RCS line of **Sony's**
libraries, in `SLPS_009.90` (and again in `LOGO/LOGO.EXE`): `intr.c` at
`0x8014A0EC`, `bios.c` at `0x8014A39C`, `sys.c` at `0x8014A6F4` (the boot
image's `.rdata`, below `.text` at `0x8014AA04`). The string is a file's first
`.rdata` item, so the first item read after it names its unit: `intr.c` is
`main:u402` (`0x8017525C..0x80175940`, `ResetCallback`..`restartIntr`, libetc),
`bios.c` is `main:u432` (`0x801765D8..0x80177CC0`, `getintr`, the `CD_*` layer,
libcd), `sys.c` holds `ResetGraph` `0x8017B884` (libgpu; its unit is one
function at the data level because the 12-function inversion cap cuts it).
None has a PC twin, so `file_name` is empty on every row. The other 66
name-shaped hits are chance byte runs in data files (`AREA*.EMI` data
sections, one `.STR`), none in a code image.

**PC address ranges that are one PSX image's code** (deliverable 4):
`analysis/tu_psx_ranges.tsv` has all 574 runs over 336 images (a run: PC
functions in `pc` order whose twins are all in one image; PC functions with no
twin between two twins stay inside). 208 images are one PC run. The images
with 30 or more twins, their runs of three or more twins (`pc` hex, twins):

| PSX image | Twins | PC ranges |
|---|---:|---|
| `GAME.EMI#0` | 439 | `454AD0..455450` (12), `462AE0..462BA0` (6), `469BB0..46A450` (17), `46B7A0..46D850` (10), `495800..496A00` (18), `517200..519890` (49), `51AC50..526DD0` (45), `52D8F0..5366A0` (149), `537540..537D50` (3), `56D5E0..56E6C0` (20), `573080..573560` (9), `576B50..57B780` (54), `57CF60..57DF00` (11), `589810..589970` (5), `591F30..592F00` (20), `594E00..5954B0` (8) + 3 runs of 1-2 |
| `BATTLE.EMI#15` | 264 | `437780..437A10` (4), `447140..44A5C0` (74), `44AAD0..454590` (157), `494280..494E70` (9), `4FAFF0..4FC260` (20) |
| `BATTLE.EMI#3` | 235 | `42E4A0..42E930` (4), `42E9A0..4376A0` (106), `441180..447110` (110), `44A5C0..44AAD0` (14) + 1 run of 1-2 |
| `main` | 221 | `4549B0..454AB0` (5), `4976D0..498D20` (30), `516B30..5171E0` (5), `5366A0..537540` (18), `56E6C0..573080` (45), `57B780..57CEF0` (36), `588F00..589660` (8), `5903F0..591F30` (36), `595C50..596330` (7), `59E230..5B9450` (25) + 4 runs of 1-2 |
| `AREA030.EMI#4` | 182 | `464660..469BB0` (93), `528880..52D8F0` (89) |
| `SHOP.EMI#0` | 82 | `573560..5763F0` (21), `57F5D0..585940` (46), `59B470..59C2C0` (14) + 1 run of 1-2 |
| `START.EMI#8` | 77 | `496CC0..4976D0` (34), `588800..588C00` (3), `589970..58FD60` (33), `59A3A0..59A9C0` (7) |
| `SCENA08.EMI#0` | 69 | `4790F0..47A950` (6), `47BC10..47D220` (20), `47FD80..480590` (13), `519EA0..519FD0` (7), `551020..553B30` (23) |
| `SCENA03.EMI#0` | 65 | `46A5E0..46ABB0` (7), `46F2B0..46FE60` (23), `519A00..519A60` (3), `5428C0..545010` (31) + 1 run of 1-2 |
| `SCENA09.EMI#0` | 62 | `519FD0..51A370` (20), `553B30..558140` (40) + 1 run of 1-2 |
| `COMMU02.EMI#8` | 58 | `45C8E0..45E6A0` (45), `45E6D0..45F1A0` (12) + 1 run of 1-2 |
| `AREA134.EMI#13` | 55 | `41D790..41DAD0` (14), `487C10..4889E0` (41) |
| `AREA135.EMI#14` | 54 | `41DBE0..41EFE0` (31), `47D910..47E2D0` (22) + 1 run of 1-2 |
| `SCENA15.EMI#0` | 52 | `46DD50..46E120` (6), `489D70..48A5F0` (9), `48F070..48FC20` (12), `51AB50..51AC20` (3), `567DC0..56B2A0` (22) |
| `AREA077.EMI#14` | 51 | `40EC90..40F140` (19), `4771B0..477B20` (9), `47AA50..47B2B0` (6), `4FD7E0..4FDF20` (17) |
| `SCENA10.EMI#0` | 51 | `47F2B0..47FD80` (13), `51A370..51A420` (3), `51A430..51A510` (3), `558140..55BAC0` (30) + 1 run of 1-2 |
| `SCENA17.EMI#0` | 50 | `56C130..56C3B0` (9), `56C3E0..56D510` (40) + 1 run of 1-2 |
| `AREA098.EMI#13` | 46 | `413A00..413C80` (7), `480590..4823D0` (36) + 2 runs of 1-2 |
| `SCENA13.EMI#0` | 46 | `485BA0..485CB0` (4), `4889E0..488F60` (12), `51A5A0..51A780` (8), `561DB0..5646A0` (21) + 1 run of 1-2 |
| `AREA172.EMI#13` | 44 | `427BB0..428450` (19), `48CB30..48CDD0` (6), `48D070..48DDE0` (19) |
| `SCENA00.EMI#0` | 43 | `462BF0..464660` (25), `537F20..539AD0` (17) + 1 run of 1-2 |
| `AREA082.EMI#13` | 39 | `40F610..40F6E0` (4), `46EF70..46F2B0` (8), `471930..471D10` (7), `506BD0..507D90` (19) + 1 run of 1-2 |
| `AREA174.EMI#13` | 37 | `428870..4291F0` (23), `4896A0..489BE0` (8), `514A70..515000` (6) |
| `SCENA01.EMI#0` | 37 | `46D890..46DD00` (6), `5198F0..5199B0` (4), `539AD0..53DDA0` (23) + 3 runs of 1-2 |
| `AREA173.EMI#14` | 35 | `428450..428870` (9), `513860..514880` (26) |
| `MAGIC008.EMI#0` | 35 | `4A1980..4A1EC0` (8), `4A1F00..4A29C0` (19), `4A2AF0..4A3020` (8) |
| `AREA067.EMI#14` | 34 | `40CA30..40CEF0` (21), `472420..4731A0` (13) |
| `SCENA11.EMI#0` | 34 | `493430..493550` (3), `55C040..55E4E0` (28) + 2 runs of 1-2 |
| `AREA008.EMI#13` | 33 | `4014E0..401670` (10), `47E2D0..47ECA0` (23) |
| `AREA048.EMI#13` | 33 | `408FF0..4093F0` (10), `4710A0..471930` (8), `4FEF50..4FF970` (15) |
| `SCENA06.EMI#0` | 33 | `519BF0..519CB0` (4), `519CE0..519DE0` (8), `54A910..54EFC0` (21) |
| `AREA068.EMI#13` | 32 | `40CEF0..40D360` (12), `48AB30..48B200` (20) |
| `AREA103.EMI#13` | 32 | `4144E0..4146C0` (8), `4741E0..474940` (6), `503660..504900` (18) |
| `AREA108.EMI#14` | 32 | `4168E0..416D60` (7), `416DE0..417580` (10), `4737A0..473DD0` (6), `4823D0..4828B0` (8) + 1 run of 1-2 |
| `AREA119.EMI#13` | 32 | `41A730..41A9D0` (10), `48DDE0..48DF90` (9), `501BA0..502810` (12) + 1 run of 1-2 |
| `SCENA14.EMI#0` | 32 | `51A780..51AB50` (13), `5646A0..567DC0` (19) |
| `AREA188.EMI#13` | 31 | `42A320..42A4B0` (5), `42A4C0..42A7D0` (8), `485CB0..486180` (9), `493550..493B50` (9) |
| `SCENA05.EMI#0` | 31 | `46FEE0..470300` (4), `519AE0..519BF0` (10), `546390..54A910` (14) + 2 runs of 1-2 |
| `SCE15EF1.EMI#0` | 31 | `48FC20..490180` (9), `490390..491AA0` (22) |
| `AREA104.EMI#14` | 30 | `4146C0..4160E0` (27), `41C0A0..41C790` (3) |
| `MAGIC015.EMI#0` | 30 | `49FA70..4A11E0` (28) + 2 runs of 1-2 |

Every AREA and SCENA image lands in two to five PC runs: the port linked an
overlay's files apart from each other, so **no PC range is a whole overlay**;
the run, not the overlay, is the PC-side unit candidate. `main`'s last run
(`0x59E230..0x5B9450`, 25 twins) holds four `Window_*` functions, then the
port's twins of Sony library code - libgpu's primitive set-up (`Gpu_SetPoly*`,
`Gpu_SetSprt*`...), `Math_Ratan2` (`ratan2`) - and the C runtime's `rand`
(`Rand`, the BIOS thunk's twin), so it spans the MP3 decoder's range, which
has no twin.

**Not verified.** That `-G0` holds for every overlay (two gp-relative
accesses in all images says it does, but an overlay could reach the boot
image's small data some other way); that the boot image's data range
`0x80141000..0x80196800` is all its own (the zero runs below `.text` are read
as data by its code; part could be overlay buffers); that an `inversion` is
never a section restart under 12 functions (small images, where a whole image
is a few files, are where it could join two); that `shared` items are
statics rather than externs of the boot image; that the sibling's overlay
starts are complete (a missed start merges two functions, which can only add
a join's span, never cross-check one); and the `same bytes` aliases, which
take the image name of the first capture with identical bytes.

### The coordinator's join of SL1 and SL2 (2026-11-07, `source-layout/round`)

`tu_census.py` now reads `analysis/tu_psx.tsv` (`--psx`, default on; `''`
skips it): the table's `psx_unit_agreement` column holds SL2's
`<image>:<unit>:<agreement>` for 5,612 rows (every row with a placed twin),
and the sheet gained a **PSX check** column. Every other column of the table
is byte for byte what SL1 wrote.

The cross-check, measured on the joined table: of the 488 PSX units with two
or more PC twins, **59 are put in more than one SL1 unit** (57 across two,
2 across three; 268 twins), so 92 of the 676 units carry a note on the
sheet. Of the 59, SL2 itself marks 42 `interleaved` (the twins are not
contiguous on the PC: code the port placed twice or apart, such as
`AREA033.EMI#13`'s scenes that sit in both `tu_401b80` (Area16) and
`tu_403ce0` (WorldMap33)), and 14 `single` (a PSX data-only unit). So the
two sides disagree in a handful of places, not as a pattern; the notes are
the first rows to read before the moves. Not done: SL2's `psx_unit_data`
column is not joined (it is stricter and smaller than `psx_unit`).

### SL3: the move tooling and the per-function gate
- `codegen_same.py --by-function`: disassemble every object of both builds,
  key each function by its symbol, compare across objects; the same for
  initialised data by symbol. A symbol present on one side only is a
  difference. Kept beside the object mode, which the other rounds use.
- `tools/move_funcs.py`: given `tu_layout.tsv`'s file column, move each
  function's definition (with its leading comment block), its file-statics
  and `static` helpers, its `_Inject()` registration lines, its fuzz cases,
  and the callees-header constants it uses; write the new files' includes;
  rewrite `symbols.toml` `impl`; regenerate the build's `src/game` source
  list. Decide how the source list is kept so that two groups' moves merge
  **without a hand-resolved conflict** (a generated `cmake/game_sources.cmake`
  from the table is one way). Idempotent: run twice, no change.
- `analysis/tu_moves.tsv` and `tools/cite_lookup.py` (the owner's call 4:
  the docs keep their old paths, and the map traces them): the map has one row
  per moved function - old path, old first and last line at `main` before the
  moves, new path, function name, `pc`, unit id. `cite_lookup.py
  src/game/old.cpp:123` answers with the function that held that line and
  where it lives now; `--scan docs/` lists every citation it cannot resolve
  (a line outside any function: an include, a file comment). The map is also
  the bridge to other decompilations and wikis, so it keys on `pc` as well as
  on our names. SL3 writes the tool and the map's format; stage B fills it.
- A dry run on one small range (two wave files that a unit crosses) in the
  agent's worktree, the gate passing, then reverted: the tools' proof. The
  dry run's diff stays in the report, not on the branch.

### SL3 as run (2026-11-07, branch `source-layout/sl3`, report `sl1107\reports\sl3.md`)

**Built** (tools only; no `src/` file, no `CMakeLists.txt` line changed on the branch):

- `tools/codegen_same.py --by-function`: every object of both builds read as
  COFF (i386, AMD64, bigobj), each symbol disassembled with capstone and
  normalised - a relocation names its target (a file-local one also by the
  hash of its own body, a section-relative one by the bytes it points at),
  a branch resolved inside one object names the symbol it lands in, trailing
  padding dropped - then compared by symbol across objects; initialised
  data by symbol, `.bss` by size; a name in several objects (COMDATs, the
  wave files' own `B`, `U`, `S`) as the set of its bodies. `--inject-ok`
  lists a changed `*_Inject()` / `bof3::InjectAll` as `INJECT` and does not
  count it; `--anonymous-locals` knows a file-local by its body alone (for
  a commit that renames helpers, below); `--show NAME`. The object mode is
  unchanged. Whole build: about 40 s a pair on this machine; a self-compare
  reads 24,331 function definitions at i686 and 16,477 at x86_64, 0 differ.
- `tools/cpp_items.py`: a file cut into top-level items (functions,
  declarations, namespace and `extern "C"` blocks, directives) with leading
  comments, context (namespaces, `#pragma clang attribute` stack, `#if`
  stack), the names each defines and uses. Finds 10,036 of the 10,088
  `impl` functions; the 52 others are generated by macros (`magic_s16.cpp`
  40, `task_sched.cpp` 6, `sound.cpp` 5, `sound_rest.cpp` 1), and the mover
  refuses them by name.
- `tools/move_funcs.py`: the table's columns are `name`, `file` (or
  `proposed_file`, or `--file-column`), optional `pc` and `unit`; other
  columns ignored, so `tu_layout.tsv` feeds it as written. It moves the
  definition with its leading comment in `pc` order under its pragma, the
  file-locals it reaches (transitively, each in its namespaces), the
  `BOF3_INJECT` lines into a new `<Stem>_Inject()` called from
  `inject_all.cpp` right after the last source's call (after each source's
  self-test), and `impl` in `symbols.toml`. Its decisions, against the
  brief where they differ:
  - a file-local reached from two files is **copied** (default), not put in
    a header as `inline`: `inline` adds clang's inline hint and can change
    a caller; the header mode (`--shared header`, the item verbatim in
    `<S>_local.h`) exists, but the dry run's two sources each have their own `U`,
    `Long`, `S`, `UL`, so two headers met in one target at once. Shared state (a non-const
    variable, a function with a `static` local) is refused;
  - the callees constants are **not** moved: each target gets its own
    `namespace at`, and where its functions come from two groups,
    `<stem>_callees.h` makes `<stem>::at` a union (`using namespace` of
    each group's), so `at::kX` in a moved body is untouched; the old
    constants are stage E's remnants;
  - the fuzz rows are **not** moved: a row is an entry of its group's own
    table type, counted by `static_assert`s and run by that group's harness;
    the rows keep working (symbols.gen.h declares every function) and the
    tool lists their lines for stage C (section 5);
  - refused before anything is written, all reasons listed: an existing
    target file (a unit's functions move in one run), a source with
    uncommitted changes (the map's lines must be at a commit), two different
    items of one name meeting in a target, an undeclared global.
  Idempotent: a second run says "nothing to move".
- `analysis/tu_moves.tsv` (format) and `tools/cite_lookup.py`: columns
  `pc name kind unit old_path old_first old_def old_last new_path base`;
  `kind` is `func`, `local`, `copied` (one row per copy) or `shared`.
  **`move_funcs.py --map-only`** writes every row of a table without moving,
  so the coordinator writes the map once on `main` before stage B and the
  groups' moves find their rows already there - no group edits a map line.
  The coordinator adds `!/analysis/tu_moves.tsv` to `.gitignore` with that
  commit (left out here to keep this branch clear of SL1's lines there).
  `cite_lookup.py path:line` answers from the map, else from the file at
  `base` (`git show`) cut into items, and names the item and its place now;
  `--scan` lists what it cannot resolve. Before any move: 1,138 citations in
  `docs/`, `CLAUDE.md`, `CONTRIBUTING.md`, 9 unresolved, all paths that no
  longer exist (`area4_walls.cpp` 3, `field_fc3.cpp`, `field_fc3_fuzz.cpp`,
  `ruby_probe.cpp`, `gfx_sprite_uv.cpp`, `title_tasks.cpp`, and this doc's
  `old.cpp` example).
- **The source list:** no list of game files is committed. Stage B's first
  step is `python tools/game_sources.py adopt`: it cuts `_dll_sources`' run
  from its first `src/game/` entry to its last (611 entries with the 13
  `src/input`, `src/audio`, `src/render` ones inside it) into
  `cmake/game_sources_order.txt`, and `CMakeLists.txt` includes
  `cmake/game_sources.cmake`, which globs `src/game/**/*.cpp`
  (CONFIGURE_DEPENDS) and orders it: the adopted order, a new file right
  after the file its lowest-`pc` function came from (the map's `old_path`),
  `x_fuzz.cpp` after `x.cpp`. A file's place depends only on the tree, so
  any merge order gives the same list, and the link order - which orders the
  static initialisers (the `draw_pool` trap, HANDOFF) - keeps every old
  file's place. Not done on this branch, because the 64-bit round's stage D
  still edits that list. Adopted in the dry run: `codegen_same.py` object
  mode `652 objects compared, 0 differ`, and every loaded section of
  `bof3x.dll` byte-identical (only `.buildid` differs).

**The dry run** (moved, built, gated, reverted): kind 0xA7's six functions,
a PSX-ordered run cut across two wave files today - `EffectKindA7_Run`
(0x491AA0, `effect_4e.cpp`), `_Start`, `_Grow`, `_Hold`, `_Shrink`
(0x491AE0..0x491B70) and `_DrawGlow` (0x491E30, all `rest_3f.cpp`) - into a
new `src/game/effect/effect_kind_a7.cpp`. Diff: `effect_4e.cpp` -12,
`rest_3f.cpp` -100, `inject_all.cpp` +2, `symbols.toml` 6 `impl` lines, new
`effect_kind_a7.cpp` 226 lines, `.h` 5, `_callees.h` 12 (the `at` union of
`effect_4e::at` and `rest_3f::at`); 20 file-locals copied (24 reached, 4 the
same in both sources), 8 fuzz lines listed. Both presets built before and
after.

- i686, `--by-function --inject-ok`: **0 differ** (22,803 code, 11,778
  data, 3,565 bss symbols); 4 `INJECT` (the two sources' `_Inject()`, the
  new `EffectKindA7_Inject`, `InjectAll`); 8 names with more copies of the
  same body (`rest_3f::at`'s three dynamically initialised constants and
  their guards, `__cxx_global_var_init*`, one `.refptr`). The object mode on
  the same pair: 4 objects differ and one is new. A planted change
  (`0x10` -> `0x11` in `_Start`) read as `DIFFER _EffectKindA7_Start`.
- x86_64: **3 differ**, each explained. `AddressOf` (a copied helper) and
  so `EffectKindA7_Run`, its caller: the 64-bit `Low32` reports
  `__FILE__` and `__LINE__` when it fails, so the copy carries the new
  file's name and line. `EffectKindA7_DrawGlow`: the helper `SetMode`, called
  from three places in `rest_3f.cpp`, has one caller in the new file and
  clang inlined it there (frame 0xA8 -> 0xB8) - the inlining risk of section 2,
  measured at the first try, at the width section 2.4 does not gate.

**The file-local measurement** (the brief's "424 `static`/`inline`"): with
anonymous namespaces counted, `src/game`'s non-fuzz files hold 9,269
file-local code and data definitions (7,267 functions, 1,315 constants, 559
variables, 128 functions with a `static` local; 85 of them spelled `static`)
and the headers 173 functions. By which `impl` functions reach them: none
2,295 (the `_Inject()`s, self-tests, unused); one 1,595; two or more in one
proxy unit 497; two or more across proxy units 4,882 - of these 27 variables
and 7 functions with a `static` local, which a move cannot copy. The proxy
unit is a PSX-ordered run (singletons alone; 6,431 units): an upper bound,
since SL1's units are coarser. `move_funcs.py --check` over that proxy
layout (the 161 runs that span two or more of our files, 930 functions):
79 move as they are; 82 are refused - 126 name clashes (one helper name, two
codes: `At` 22, `UL` 14, `L` 11, `Word` 6, `Long` 6, ...), 22 shared state,
1 undeclared global (`g_trade_confirm_layout`).

**For stage B, from this:** (1) the name clashes are the main cost: a unit
whose sources spell `At` or `UL` differently needs a rename commit before
its move - which edits callers' bodies, so it needs the owner's word under
section 1 - gated by `--by-function --anonymous-locals`; (2) shared state
needs a hand decision per case (27 variables, 7 functions); (3) the x86_64
gate will show inlining and `Low32` line differences that i686 does not:
section 2.4 gates i686 and section 6 both widths, so the exception list
needs a class for them, or the 64-bit gate is advisory.

**Not verified:** the hosted `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'`
suite and the exe host's self-tests on the dry run (no game run, by the
brief), so the moved `_Inject()` order is untested in a process; the
`--shared header` mode beyond planning; adding to an existing target file
(refused); `--map-only` on a whole table (run on the dry run's six rows,
twice, the same 30 rows); the `adopt` step against the list as stage D of
the 64-bit round leaves it.

### Stage A's end: the mover against SL1's whole table (the coordinator, 2026-11-07)

Two fixes to `move_funcs.py` on the round branch: it reads SL1's header, which
`tu_census.py` writes as a comment line (`#pc<TAB>name...`), and it keeps
**overloads** (`L(uint32_t)` beside `L(const unsigned char*)` in one source)
together instead of refusing them as a clash - 135 of the first run's 607
clash refusals were overloads.

`python tools/move_funcs.py analysis/tu_layout.tsv --check` then refuses the
whole layout, nothing written, with 648 problems touching **164 of the 556
proposed files** (the rest would move as they are):

| Refusal | Count | What it needs |
|---|---:|---|
| a file-local helper name from two sources with different bodies (`At`, `L`, `Long`, `UL`, `Message`, ...) | 468 | a rename before the move (SL3's point: a body edit, so the owner's word; machine code identical, gated by `--anonymous-locals`) |
| file-static state or a function with a `static` local reached from more than one proposed file | 107 | a hand decision each: the unit table is wrong there, or the state becomes one shared definition |
| a function `cpp_items.py` cannot cut (made by a macro) | 52 | expand the macro in place first, or move the macro with its users |
| a global named from a file that would not hold it | 18 | the global moves with its unit, or an `extern` declaration |
| other (a file-local function in the table, no `BOF3_INJECT` line for a function the host binds elsewhere) | 3 | table rows to correct |

The full list: `C:\Users\kerok\bof3x-runs\sl1107\m\check_full2.txt`.

**What stage B needs first:** the renames and the 64-bit gate are answered
(section 7a: renames allowed with each reason recorded, as step B0; the
x86-64 gate takes a named exception class); still owed, the owner's read of
the layout sheet and stage D of the 64-bit round merged.

## 4. Stage B: the moves (after stage D of the 64-bit round merges, and section 7)

Groups by `.text` range so that no two touch one unit; the boundaries are
SL1's, rounded to unit edges. A first cut, to be redrawn from the table:

| Group | Range (cut to SL1's nearest unit edge) | What lives there |
|---|---|---|
| B1 | `0x401000..0x42E400` | read from the table |
| B2 | `0x42E400..0x4551A0` | the battle engine ([`takeover-queue-round7.md`](takeover-queue-round7.md)) |
| B3 | `0x4551A0..0x4A0000` | read from the table |
| B4 | `0x4A0000..0x540000` | read from the table |
| B5 | `0x540000..0x5AB7E0` | read from the table |

Only B2's range is a documented subsystem; the other cuts are by size
(about 0x2D000..0x6B000 bytes each) and are redrawn when the table exists.

Moves are mechanical, so the groups may run in parallel; they merge one at a
time with the gate after each (section 2.4), because a merge is where a
shared helper shows. If SL3's source list cannot merge cleanly, run them one
after another instead.

Each group's report: the files made, emptied and deleted; the functions whose
`static` helper became a header `inline`, and the gate's verdict on each; the
`guessed` rows it placed and how.

### Stage B0 as run (2026-11-08, branch `source-layout/stage-b` off `main` `67c3259b`)

Run while the owner was away, by their word for "the next staged round"
with the beta cut (PR #211, `game\`) left alone: nothing of this merges to
`main` or opens a PR until the beta is wrapped, and the moves (B1..B5) wait
on the owner's read of the sheet, as call 1 says. What ran is the part of
stage B that the sheet does not decide. Root `C:\Users\kerok\bof3x-runs\slb1108`:
`base` is `main` `67c3259b` built at both widths (the gate's baseline), `wt`
the round branch, one worktree per group, briefs in `briefs\`, reports in
`reports\<group>.md`.

**The coordinator's steps first:** the two tables of 7a with their headers,
whitelisted in `.gitignore` (`74fca916`); `game_sources.py adopt` (`229b2838`;
the object-mode gate at i686 `661 objects compared, 0 differ`).

**The helper renames (groups r1..r4, then a cascade pass).** The 468 clash
rows of stage A's end, split by *source* file into four groups of 117 so no
two agents touched one file; every new name is the old name plus the
source's stem in CamelCase (`At` in `rest_2h.cpp` -> `AtRest2h`) - each group
chose that over a descriptive name on its own, because two groups naming
the same job separately could clash again in the target, and the stem
cannot. One commit per source file, the rows in `analysis/tu_renames.tsv`
in the same commit (r1's rows landed in its last commit instead). Two forms
the rows did not foresee: a `using move_script::At;` line cannot be renamed,
so the uses are written in full (`move_script::At(...)`) and the `using`
line kept as a comment (r2, r3, r4) or replaced by a same-line
`constexpr auto& AtRest2h = move_script::At;` (r1) - no line added or
removed anywhere, because the 64-bit `Low32()` message carries `__LINE__`.
**Cascades:** a helper whose text matched the other source's exactly stops
matching once a helper it calls is renamed, so new clash lines appear after
a wave (r1 found 7 inside its own files, r2 3, r4 reported 6 in others');
after the four merges the check listed 6, and a cascade pass in one worktree
cleared them in two layers (9 renames: `sprite_find`'s `kObjects, kExtra`
pair, `rest_1d`, `field_misc` twice). Merged one branch at a time
(r2 `3149e5d9`, r4, r1, r3 `c960e11b`, the pass `f95ab5e8`), the i686 gate
after each merge the same line: `codegen_same --by-function --anonymous-locals:
22977 code, 11341 data, 821 bss symbols compared (24391 / 24391 function
definitions read), 0 differ`. `move_funcs.py --check` on the tip: **0
"differs from the one from" lines** (467 on `main`: one of the 468 rows was
a `kObjects, kExtra` pair on one line, and one, `fmv_play.cpp`'s `Str`, had
nothing to rename); 448 rename rows in the table (438 helpers, 8 constants,
2 variables).

**The shared state and undeclared globals (group s, decisions only).** Its
files overlap the rename groups', so it edited no `src/` file: 135 rows of
kind `state` (115) and `global` (20) with the decision each, and a report
with the order to apply them (`reports\s.md` 4). **No case is (a)**: every
refused item is the port's own state (DIV switch bytes, `BOF3X_SHADOW`
clones, self-test stand-ins, callees seams, log switches, the data cache), so
shared state gives no evidence that the table cut a unit and no sheet row
needs to join. 102 promotions (83 variables to `extern` in the file's
header, 11 `Callees g` seams through the `_callees.h` pattern, 8 functions),
3 `static const` tables simply copied, the 16 undeclared globals already
external and only wanting an `extern` line, the 3 others named. Found on the
way, for the mover: `cpp_items.is_const` reads `const void* g_datlog_caller`
as a constant (it would copy and split state unrefused); the mover copies
each source's `using namespace <stem>;` into the target, and 54 proposed
targets then hold two `g` seams ("reference to 'g' is ambiguous"); a
promotion reads as DIFFER in every function that names it until the gate
maps the reference too. PR #209 had added four state items after the stage
A count (111 lines, not 107).

**The 64-bit gate across worktrees** read thousands of differences from
`__FILE__`'s absolute path in the `Low32()` message (measured on a tree with
no source change: 8870 differ); `codegen_same.py` now replaces each build's
source root (its `CMakeCache.txt`) by a placeholder (`7a66069f`, merged
`6fc7da2d`), after which `main` against the adopted tree reads 0 differ at
x86_64. On the renamed tree it reads **51 differ**, all one cause: the
64-bit `Low32()` takes `__builtin_FUNCTION()`, so its message names the
caller, and a renamed helper that calls it (`Addr` -> `AddrSaveMenu`,
`AddressOf` -> `AddressOfRest3e`, `PtrValue` -> `PtrValueMagicS16`, ...)
changes the string and every function that names the helper. Call 8's
`low32-site` class is this mechanism (the message's file, line or function),
so these rows go in `analysis/tu_gate_exceptions.tsv`.

**Group t** (the tooling, merged `47d3d81c`; `reports\t.md`): `codegen_same.py
--exceptions` (a listed code symbol of a known class prints `EXCEPT`, an unknown
class exits 2, an unused row is reported); the source-root placeholder above;
`PROMOTED` (a file-local that gained external linkage with its body unchanged,
its references mapped too - the `g_effect_key_off` scratch case reads 0
differ); `tools/tu_renames.py --check` / `--fill` and the CI step; a data
symbol's body ends at its next anchor; `cpp_items.py` knows a function a
macro invocation defines, and the mover moves a macro family only whole
(`task_sched`'s 6 move and gate 0 differ; `MS16_SPARKLES`' 40 are split across
4 files by the table and, sent to one file, 4 `SparkleDispatch` functions
differ - a tail `jmp` became a `call`, cause not found; `sound.cpp`'s 5 want two
globals declared; `sound_rest.cpp`'s 1 would be ambiguous beside `sound.cpp`'s
helpers); group s's mover findings as refusals (a pointer-to-const is state,
`static const` / `constexpr` locals are constants, `extern "C"` in an anonymous
namespace is not local, a bind in another file stays; a name two sources'
`using namespace` lines would both bring into a target is refused: 293 lines
in 50 targets, which want a qualification pass - a body edit, so the owner's
word). On the merged tree `tu_renames.py --check`: 583 rows, 0 problems;
`--fill` wrote 482 commits (the 101 unfilled are group s's unapplied
decisions). The 39 `low32-site` rows are in (`175028c8`); the x86_64 gate
with them: `15409 code, 850 data, 424 bss symbols compared, 0 differ; 39
excepted`.

**The self-tests on the renamed tree** (`175028c8`'s build, a clean launcher
copy `slb1108\L32`, the harness game copy `x641107\game`): the hosted suite
under `BOF3X_SHADOW='*'` exit 0, 32,265 log lines, "self-test only: done";
the exe host (`--host exe`, no `BOF3X_SHADOW` - it refuses the shadow fuzz with
a Fatal, which is its rule, not a defect) exit 0, "self-test only: done".

**The sheet in two tables** (`47f0eab2`, the owner's ask of 2026-11-08 to
review the contentions remotely): `tu_census.py` writes the 232 rows that
want a call first (167 joins - 2 files of bosses, 17 "one area", 15 "the
same names", 13 "a one-function unit, nothing separates it from its
neighbour" - and 92 rows with a PSX check, 27 both), then the 444 stand-alone
rows no neighbour or PlayStation unit contests. The table regenerates
identical. The 92 PSX checks form 41 clusters; about a third pair an area
unit with an effect unit through a recurring `u000`, which reads as an
overlay's common helper rather than a cut (a guess, being checked against the
PlayStation decompilation's duplicate-function list).

**Group a** (group s's decisions applied, merged after `1365570a`; `reports\a.md`):
what keeps every function's code identical went in - the 16 `extern`
declarations plus 7 undeclared globals the check found after group t
(`psx_gte`, `rest_2h` x2, `sound` x3, `world_map`), the `gfx_frame` inject
split, 39 of the 83 variable promotions, 1 of the 11 `Callees g` seams
(`frame_callees`, its struct in a new `frame_callees_callees.h`), and group
t's three late items (`g_icons`, `g_ja_icons`, `rest_3e::dock::g_on`). Gates at
its tip: i686 `0 differ; 43 promoted to external linkage, the same body`;
x86_64 with `--exceptions` `0 differ; 39 excepted; 43 promoted`;
`tu_renames --check: 593 rows, 0 problems`; both self-test suites pass on its
build (hosted 32,265 lines, exe host 10,356, no FATAL, every MISMATCHES 0).
**62 rows are blocked** - the source left alone, each row's reason starting
`BLOCKED (group a, B0, ...)` with the first difference - in three measured
classes, each a real code change a promotion makes:
1. i686: the optimiser folds or shrinks an internal global and cannot once it
   is external (first case `win_main`'s `g_background`: `_Game_WinMain` stores
   `1` -> `0`, `WinMain_InputAllowed` `movzx` -> `mov al, 1`; also `msg_pool`'s
   `g_pool`, `map_layers`' `g_side_dup`);
2. the section's data layout changes, so neighbouring file-locals change
   extent (first case `msgbox`'s `ruby::g_hidden`; `dat_load`'s 11 and
   `sound`'s 4 are here);
3. x86_64 only, i686 identical: an internal function pointer folded to a
   direct call goes through the pointer once external (first case
   `Text_DrawImmediate`: `call Text_DrawAt` -> `call qword ptr [rip] g_draw_at`).
44 variables fall in these; 10 seams (5 class 3; `title_states`, whose
pooled `_GLOBAL__sub_I_*` initialiser an exception row cannot name for one
file; 4 whose structs use the `.cpp`'s own aliases and do not compile as
written); and all 8 function promotions (i686 gets an out-of-line copy and
the callers change - `Sprite_Draw` no longer inlines `Draw` - and the i686
gate has no `inline` class by call 8). Ten `=` rows that relied on those
functions keep their refusal. **The same differences come back in B1..B5
the moment a reader moves out of the file**, whatever B0 does: so the owner's
call is whether classes 2 and 3 become x86_64 gate classes, and whether class
1 and the function promotions are acceptable on i686 (the gate would then
need a class there too, against call 8's "i686 stays exact"). The apply
scripts (`a_scratch\promote.py`, `promote_fn.py`, `seam.py`, `movetype.py`)
re-apply any blocked row once its class is accepted. Tool fixes on the way:
`codegen_same`'s promotion pairing picks the file-local of the same object
(two one-byte `g_faerie_name_end`s pooled under one body); `tu_renames
--check` reads `<stem>_callees.h` too; `move_funcs` follows nested project
includes for a declaration. `move_funcs.py --check` on the tip: file-static
state 107 -> 64, static local 5 -> 5, undeclared global 26 -> 0, the sparkle
family 1, the ambiguous `using` names 289 lines in 50 targets (untouched).

**The PlayStation side of the sheet's flags** (the owner's ask of 2026-11-08;
the read is private scratch, `reports\frost_psx.md`, the method ours:
`tu_psx.py`'s loader and `mask_words` over all 407 JP images): the US
decompilation's dedupe is a hashing tool plus a shared-header convention that
saves no list and sees 24 images, so the measurement was redone here. Of the
92 flags then: 45 rows are common code duplicated across overlays (not a
cut; what recurs is the overlay entry dispatcher, `u000` being merely each
image's first unit), 4 common by near-copies only, **37 one overlay's own
code** (the real cut questions: window and inversion joins in `GAME.EMI`,
`main` and `BATTLE.EMI`, and area overlays that link their effect-kind code
beside the area script, which the PC moved into `effect/` units), 4 two PC
functions twinned to one PSX function, 2 a bug of ours (the check joined
`Title_Task` and `AreaMap_FrameAreaBD` on an empty unit key; fixed
`f47eacfc`, with the unit size counted in PlayStation functions, not PC
copies). **28 twin claims re-pointed** (`1365570a`, `symbols.toml`): 18 twins
that pointed at another overlay's copy while their own overlay holds one
(Area16's and Area151's frame and box helpers, `Area75_DrawWindow`,
`Area121_SteamRise`, `Magic117_Brighten`, `Area188_ShiftCameraDown2`) plus 10
companions at the same constant shift, each confirmed by masked words (5
raw-exact, the rest 1..5 words apart); areas 75, 121, 188 and Magic117 each
became one unit again, 11 flagged rows cleared, no proposed file changed,
669 units. `Area130_ChoiceTailState2` stays on `AREA033`: `AREA130` holds no
copy, the body is the world-map areas' shared choice helper, so row 29 keeps
its flag until the census treats such shared code as common. On the 47
joins the decompilation's unit table agrees with five and objects to one:
row 585, `tu_52d8f0` in `field_4`, whose boundary it puts inside ours at
`Field_ActionState` (a one-function unit there) - the owner's. The sheet now
reads **212 rows that want a call, 457 with one recommended layout**.

**Left in B0, for the owner** (section 7b collects the questions): the 62
blocked promotion rows (the gate classes above); the qualification pass for
the 50 ambiguous targets (a body edit); row 585's extent; the sheet's 212
rows; the `SparkleDispatch` difference and `Gfx_DrawOTag` (differs on i686
when moved to `platform/d3d.cpp`: a copied helper inlined, so it cannot leave
`d3d_list.cpp` as the table has it - a sheet row).

### Stage B as run (2026-11-09, branch `source-layout/stage-b`, the moves B1..B6)

**The owner's word of 2026-11-09 morning: "split group 4, then begin."** Six
Opus agents, one worktree each under `C:\Users\kerok\bof3x-runs\slb1109\b1..b6`
(branches `source-layout/b1..b6` off the B0 tip `efbbcc8c`), the common brief
`slb1109\briefs\common.md` with the coordinator's seven notes appended as the
day went, the reports `slb1109\reports\b<n>.md` (the harness refused the
agents the folder, so the coordinator saved their hand-back text there). The
cuts, snapped to target-file edges so that no file takes functions from two
groups (B4 of the first table split at `0x4F62C0`):

| Group | Range | Functions | Target files | Mostly | Tip / commits |
|---|---|---|---|---|---|
| B1 | `0x401000..0x42E990` | 1,526 | 150 | area | `a315e2c9`, 13 |
| B2 | `0x42E990..0x455450` | 1,326 | 80 | boss, battle | `9171d6e5`, 22 |
| B3 | `0x455450..0x4A11E0` | 2,055 | 104 | effect | `1d799617`, 60 |
| B4 | `0x4A11E0..0x4F62C0` | 1,745 | 118 | magic | `71e79553`, 21 |
| B5 | `0x4F62C0..0x5428C0` | 1,722 | 88 | effect, scenario, field | `fad1e997`, 31 |
| B6 | `0x5428C0..0x5AB7E0` | 1,695 | 69 | scenario, field, menu, platform | `0a27c241`, 33 |

**Every group ended at 0 differ on both gates with its three headless
self-tests passing**, and the merges went in one at a time with the gate
after each (B1 `f9bdb3a1`, B2 `e3c26701`, B4 `97f9b257`, B3 `b07af2e9`, B5
`f45f241f`, B6 `62b61aff`). On the tip every one of the 10,088 functions
sits in its proposed file (`tu_census.py --check`: 0 not yet in their
proposed file; `move_funcs.py --check`: nothing to move), in 609 files under
14 folders (area 150, magic 132, effect 123, boss 60, scenario 43, field 31,
battle 23, menu 13, platform 11, shop 8, community 6, core 5, text 3,
minigame 1); the 597 flat `src/game/*.cpp` files hold no function with an
`impl` any more - each keeps its `_Inject()` (now registering nothing of its
own, or its clone-and-compare self-test), its fuzz rows and the file-local
helpers that were copied rather than moved - and are stage C's to empty
(section 5). `analysis/tu_moves.tsv` has 26,541 rows. The gates on the tip
(`2ee99f2a`, `--inject-ok` on both; i686 `--exception-classes
data-layout,i686-fold,i686-inline,i686-convention,inline,refptr,harness`):

- i686: `codegen_same --by-function: 22548 code, 10035 data, 819 bss symbols compared (24391 / 25394 function definitions read), 0 differ; 337 with another number of identical copies; 984 inject registrations changed (--inject-ok); 1631 excepted (--exceptions); 88 promoted to external linkage, the same body`
- x86_64: `codegen_same --by-function: 14925 code, 847 data, 421 bss symbols compared (16538 / 17594 function definitions read), 0 differ; 313 with another number of identical copies; 977 inject registrations changed (--inject-ok); 2325 excepted (--exceptions); 57 promoted to external linkage, the same body`

`analysis/tu_gate_exceptions.tsv` carries 3,994 rows (refptr 1,942, inline
1,486, data-layout 198, low32-site 189, x64-indirect 91, i686-fold 57,
i686-convention 15, i686-inline 10, harness 6), each quoting its gate line
and naming its commit; 26 rows the merges made unused were pruned on the tip.
Self-tests on the tip's build (`slb1109\f_L`, the four files and
`bof3x-A00000.exe`, no ini): hosted `BOF3X_SHADOW='*'` - `self-test only, game process exit code 0`, 31,861 log lines, 0 FATAL, every MISMATCHES line 0, `self-test only: done, ending the process`; the exe host - exit code 0, 10,360 lines, 0 FATAL; moved (`BOF3X_IMAGEBASE=0xA00000`) - exit code 0, 10,360 lines, 0 FATAL, `the image at 0xA00000, moved from 0x400000` (logs `slb1109\f_hosted.log`, `f_exe.log`, `f_moved.log`).

**What the day decided (7a has the entries, each with its first case):**
the owner's two calls on B1's report - the class `refptr` (a moved reader of
its old file's global loads it through llvm-mingw's auto-import stub, both
widths) and `inline` at i686 for a move - and the coordinator's readings:
an exception table or a function-local static follows its function in the
gate (B2's four tables belonged to `_Inject()` functions), a pooled constant
is read as wide as the instruction that loads it (B5, B6), `data-layout`
covers a move's placement (B6's `g_trade_confirm_layout`, B5's
`EnemyAI_TurnCheck`), and the class `harness` for hosted test code changed
on purpose (B6's region skip). The `--inject-ok` flag belongs on both gate
lines from stage B on, and a move's self-test copy needs `bof3x-A00000.exe`.

**What the mover learned, by group** (its dry run had planned every range
clean, and then 20..30 objects a group failed to compile): two sources' `at`
meeting in one target through `using namespace X;` (qualify, 1,631 `X::at::`
in B2 alone, 231 in B3, 431 in B5, 1,672 in B6, 154 in B1, 131 in B4, each
with its `qualify` rows); an external-linkage helper of ours a moved body
calls - B1 and B2 declared it in the source's header, B3 and B4 measured
that base2 had it inlined and moved it with its callers instead, which keeps
i686 identical (B3's mover is the one the merges kept); a union callees
header names a constant two groups define alike once (B1) and includes the
header that really opens each `at` (B2, B3); a dead file-local that stays
keeps its helpers (B2, B4); two copies of a helper are two items when their
bare `at::k` resolves differently (B3: rest_3e's and effect_2d's `Spark`,
strides 0x1C and 0x18 - a silent wrong copy otherwise); a target beside a
flat file of its stem, or whose stem is a keyword (`char`), gets a folder
name (`<Dir><Stem>_Inject`, `char_::at`); `<windows.h>`'s `near`, `far` and
`DrawText` macros reach a moved body in a new file (B2 renamed a block-scope
`near`; B5 `#undef`s; B3 `#undef DrawText` in core/title.cpp); **a target
fed by several sources keeps each source's binds right after that source's
`_Inject()`** (B3's `<T>From<Source>_Inject()`: with one `Battle4_Inject()`
the hosted suite failed `Battle_PlaceBossActor ... in 4004 rounds`, because
rest_3g's DIV-0108 clone met Capcom's `0x4946C0` before BattleSprites had
patched it); and eight more file-local renames for clashes the mover reports
(B3's `SparkEffect2d`, B4's `MoteAngleMagicS29` and `UMagicS33`, B5's
`UMagicS37`, `StrWinMain`, `TableEventLeader`), each with its row.

**What the merges showed** (a merge is where a shared helper shows): B3's
merge took magic_c1's last callers of the copied `PastTable`, so i686 stopped
inlining it into `Magic080_Task` (rows, later unused again when B5 took the
rest); battle_sprites' static initialiser changed with each group's moves
and settled back to the base's after B6; two targets of one stem in two
folders (B5's `field/char.cpp`, B6's `menu/char.cpp`) both defined
`Char_Inject()` and the link refused them - `FieldChar_Inject`,
`MenuChar_Inject` (`a25bc81a`); the merge resolution of sources both groups
moved out of (a hunk keeps only what both sides kept, since each side removed
what it moved) left five body fragments at file scope in three files and
doubled two inject calls, each found by the build or by a scan for indented
statements at brace depth 0 and removed (`0602a3fd`, `f6772178`, `d74930b8`,
`67bb1aaf`). The mover's whole-table `--check` on the tip is B3's mover;
B2's, B4's and B5's own mover changes were superseded at the merges where
the texts conflicted (B5's `#undef far/near` and template naming, B2's
refusals) - stage C re-reads the mover against what it still needs.

**The harness change** (B6, DIV-free, hosted test code only): `magic_harness`
regions may carry a separate skip table (`SetSkips`, `{at, len, stride,
count}`, armed per `Run`), and magic_s23 leaves out the PSX MATRIX's two
padding bytes of `Gte_Matrix` and of the 20-slot `Gte_MatrixStack`: the
original's PushMatrix copies them from uninitialised stack, the gte.cpp
frames changed under `inline`, and the garbage no longer matched (476
rounds). Every other magic group's tables are byte for byte the base.

**Measured but not taken: `-fno-auto-import`.** B3 built main and its tree
with the flag: the i686 gate between them read 47 differ instead of 167, all
inlining or pairing, and `ItemUse_AgiUp` compiled that way is byte for byte
base2's - every `refptr` row would go. The cost is a new baseline and a check
of the DLL's data imports: for the owner, IDEAS.

**The ledger job's two census checks** (found by the PR's CI, 2026-11-09 evening, `5e99c69b`):
`data_census.py` had to learn the union `at` namespaces the mover writes (a constant reached
through one fell to a tier that rejects typed aliases: a TypeError), and its baseline
`analysis/data_census.tsv` is regenerated at 27,910 sites against 27,437 - no new raw access,
the rise is the mover's copies of file-local helpers (2,090 rows of known sites counted once per
copy) and B0's renamed accessors; `typed_left.py` carries a reason across the layout (the move
map's file change, the rename table, the dropped `X::` qualifiers, the census's 60-character cut)
and names a copy of a helper whose original's rows disagree a `layout-copy`; 20 rows carried by
hand. Both `--check` and `--strict` pass on the tip.

**Left for stage C and D:** the 597 flat shells (their `_Inject()`,
self-tests, fuzz rows and copied helpers), the fuzz files per new file, the
mover's reconciliation, `docs/source-layout.md`, the ten-route proof and the
state hash (section 6; the ten routes have not run on the stage B tip -
only the self-tests have).

## 5. Stage C: what follows the moves (one agent, after B)

- `tu_moves.tsv` complete; `cite_lookup.py --scan` over `docs/`,
  `CLAUDE.md`, `CONTRIBUTING.md` and the `recipes/` comments, with the
  unresolved list read by hand. The docs' paths are **not** rewritten (call
  4); [`docs/README.md`](README.md) says once that a `src/game/` path in a
  doc written before this round resolves through the map.
- The fuzz files: one per new file, named after it; the hosted build's fuzz
  table regenerated.
- `tu_census.py --check` in `checks.yml`: a function's `impl` is its unit's
  file. A function of ours that is not Capcom's (a helper we added) is listed
  in the table as `ours` and may live where its author puts it.
- `docs/source-layout.md`: the table's reader - units by subsystem, each with
  its range, its file, its PSX twin unit and its confidence. The group docs
  of the takeover rounds keep their history; a line at the top of each says
  where its functions now live.
- [`SCAFFOLDING.md`](SCAFFOLDING.md) and [`docs/README.md`](README.md): the
  new tree's shape, where a new function of ours goes.

### Stage C staging (the coordinator, 2026-11-09 evening, for the PR; unlaunched)

**What the tree holds after stage B, measured on `0b7878b6`.** 597 flat
`src/game/*.cpp` files: 254 `*_fuzz.cpp` (the groups' fuzz tables and 251
`SelfTest()` definitions, about 8,900 table rows), 7 harness files
(`area_harness`, `magic_harness`, `scenario_harness` and their kin, which stay),
and **336 shells** - the old group files, 63,618 lines in all, none holding a
function with an `impl`. A shell keeps: its `_Inject()` (266 of them only
`if (bof3::WantsShadow("x")) x::SelfTest();`, four still binding something -
`config_text`, `crt_rest`, `d3d_draw`, `sprt_draw` - and the rest empty); in
73 of them the group's `Callees g = kOriginals;` seam with its table, which
the moved functions now read across files (84 of the 341 `.refptr` globals
in the exception table are such seams); in 326 an anonymous namespace of
file-local helpers the mover **copied** rather than moved, because the
shell's own `_Inject()` or self-test reached them - dead once those go; and
its include list. 572 flat headers: 214 `*_callees.h` (the constants and the
`Callees` structs, stage E's to retire, round doc 5a), the groups' own
`<stem>.h` (declaring `<Stem>_Inject()` and the group's externs), and the
shared infrastructure headers every new file includes (`records.h`,
`record_views.h`, `move_script_bytes.h`, the harness headers, `widescreen.h`
- 550 distinct flat headers are included from the new files, the top six by
hundreds of files each). `cmake/game_sources_order.txt` still orders by the
old stems, with `x_fuzz.cpp` placed after `x.cpp` by stem
(`tools/game_sources.py`).

**What stage C delivers** (section 5's contract, made concrete):

1. **No shell left.** Every flat group file is deleted, its header with it,
   and `src/game/` holds the 14 folders, the shared headers, the harness
   files and the fuzz files. `tu_census.py --check` stays at every function
   in its file; a new check in `checks.yml` fails on a `src/game/*.cpp` that
   is neither a fuzz nor a harness file (the list of the seven harness files
   is in the check).
2. **The seams have one home each.** A group's `Callees g` and its
   `kOriginals` table move, verbatim, into the new file that holds the
   group's lowest-pc function (the file `game_sources.py` already orders
   first for that group); its `<stem>_callees.h` keeps declaring it until
   stage E. The readers in that file go from `.refptr` back to direct (the
   `refptr` class, the mechanism reversed), the readers elsewhere stay as
   they are; the table's static initialiser moves with it (`data-layout`).
   *The owner's call C1 (section 7c):* this, or a `src/game/seams/` folder
   holding every seam in a file of its own - the latter keeps the seams out
   of Capcom's units but adds 73 files that are not units.
3. **The self-tests are called from one place.** Each shell's
   `if (WantsShadow) SelfTest()` line moves into `src/hook/inject_all.cpp`
   under a generated block (the order kept: a group's self-test runs where
   its `_Inject()` ran, right before its targets' `<T>From<Source>_Inject()`
   calls, which is what B3's inject-order lesson requires); the four shells
   that still bind something hand those binds to the new files of the
   functions bound (`config_text.cpp:572`'s `Config_DrawControllerCell`,
   `d3d_draw.cpp:647`'s `Gfx_DrawOTag`, and the two others, each a
   `bof3::Inject` line the mover listed as "bound elsewhere").
4. **The fuzz files move beside their code.** Each `<stem>_fuzz.cpp` goes to
   the folder of the new file that holds most of its rows' functions, as
   `<folder>/<stem>_fuzz.cpp`, unchanged inside (the rows name functions by
   their `symbols.gen.h` declarations, so they keep working); its `SelfTest()`
   stays the group's. *The owner's call C2:* section 5's "one fuzz file per
   new file" would split a group's table across files, but a group's harness
   (`Group`, its regions, callees and recorders) is one object per old
   group, so a per-file split means a registry that assembles each group's
   table from pieces - a harness redesign this round should not carry. The
   staging recommends the move, with `analysis/tu_moves.tsv` rows of kind
   `fuzz` saying which new file each row's function is in, and the split as
   an IDEAS item.
5. **The copied helpers go with the shells.** They were copies; the targets
   hold the originals' text. Nothing to move.
6. **The map and the order file.** `tu_moves.tsv` gains a row per seam, per
   fuzz file and per deleted shell (kinds `seam`, `fuzz`, `shell`); every
   `cite_lookup.py` reader resolves through them. `game_sources.py` orders a
   fuzz file after the file its stem's seam went to, from the map, and
   `game_sources_order.txt` is regenerated once.
7. **The docs.** `docs/source-layout.md`, the table's reader (units by
   folder, each with its range, file, PlayStation twin unit and confidence,
   and where its group's seam and fuzz file are); `cite_lookup.py --scan`
   over `docs/`, `CLAUDE.md`, `CONTRIBUTING.md` and the `recipes/` comments
   with the unresolved list read by hand (the docs' paths are not rewritten,
   call 4; `docs/README.md` says once that a pre-round `src/game/` path
   resolves through the map); `SCAFFOLDING.md` and `docs/README.md` on the
   tree's shape and where a new function of ours goes; a line at the top of
   each takeover-round group doc saying where its functions live now.

**How it runs.** The same shape as stage B: a tool first, then groups by
folder in worktrees, merged one at a time with the gate after each.

- **C0, the coordinator (or one Opus agent), the tool:** `tools/retire_shells.py
  SHELL...` does one shell: moves its seam (item 2) and its self-test call
  (item 3), hands over the four binds, moves its fuzz file (item 4), deletes
  the shell and its header, edits `inject_all.cpp` and writes the map rows;
  refuses a shell whose header a new file still includes for anything but
  the `_Inject()` declaration (the include is then rewritten by the tool,
  since the new files' own headers declare what they define), and a shell
  that still defines a function with an `impl`. Idempotent; a dry run lists
  what it would do. Its first case, by hand before the tool: one small
  shell (`gfx_flush.cpp`, 15 lines after stage B) to the end, gated.
- **C1..C4, in parallel, by folder** (no two touch one shell; a shell's
  folder is that of its seam's new home, from the map's `--dry-run`):
  C1 `area/`, `community/`; C2 `magic/`, `boss/`, `battle/`; C3 `effect/`;
  C4 `field/`, `scenario/`, `core/`, `menu/`, `platform/`, `shop/`, `text/`,
  `minigame/`. Each: the tool over its shells, `cmake --preset` at both
  widths (the source list is generated, so the configure re-runs), the gate
  against `slb1108\base2` with the stage B exception list as it is (the table
  is cumulative against `main`; a stage C row says "stage C" and its group),
  the three checks, **the hosted shadow suite above all** (every self-test
  call and every fuzz file moved: a group that fails to run, or runs in the
  wrong order, shows there and nowhere else), the exe host and the moved
  image. A row's lawful classes here: `refptr` (a seam's readers in its new
  file read it directly again), `data-layout` (the seam's static initialiser
  and the table's placement), `inline` (a copied helper's last caller
  leaving a shell changes nothing - the shell is gone - but a seam's new file
  may inline differently), `harness` (none expected: the fuzz files move
  unchanged). Anything else is a finding.
- **Then the coordinator:** the merges, `game_sources_order.txt` regenerated,
  the `checks.yml` gate, the docs of item 7, the "as run" section, and
  stage D (section 6: the ten routes at both image bases with the state hash
  against the `orig4` pairs and against base2's own build, which **has not
  run since B0** - stage B passed only the self-tests; the 64-bit build's
  routes; STATUS; the ledger note that nothing a player sees changed).

**Traps carried from stage B** (HANDOFF 14b has the list): no `git stash` in
a shared repo; no `--amend`; one build round per group is normal (the dry
run cannot see what the compiler sees); a merge of two groups that edited
one file is resolved by "what both sides kept" and then parsed and scanned
for statements at brace depth 0; two targets of one stem in two folders
need folder-named inject functions; an exception table or a static follows
its function. New to stage C: a seam's home must be built and self-tested
before its fuzz file moves (the fuzz file includes the seam's header and
swaps `g` - a wrong order reads as a FATAL in the first module); the four
binds elsewhere are easy to drop silently - the exe host's self-test and
`move_funcs.py --check`'s "bound elsewhere" list are the two readers that
would notice.

**For the owner before launch (7c):** C1 the seams' home, C2 the fuzz files
whole or split, and whether the shared infrastructure headers (`records.h`,
`record_views.h`, `move_script_bytes.h`, the harness headers) get a folder
of their own in this round (the staging says no: they are not units and
nothing forces it) - plus the two carried from stage B, `-fno-auto-import`
and the register-allocation-only `inline` rows.

### Stage C as run (2026-11-09, branch `source-layout/stage-c` off `main` `1a817eba`)

Root `C:\Users\kerok\bof3x-runs\slc1109` (worktree `wt`, logs and scripts
`scratch`, the launcher copy `c_L`). One worktree and no agent groups: with
the owner's fifth call (7c) every step is one tool run, so C1..C4 had
nothing to divide. The gate's baseline is still `slb1108\base2`.

**The census before the tool** (`scratch\census.py`, by
`tools/cpp_items.py`'s items) corrected the staging. Of the 336 flat group
files, **177 are pure shells**: an `_Inject()` that is empty (7) or is only
`if (bof3::WantsShadow("g")) g::SelfTest();` (170), 28 with the callee seam,
nothing else reached. **159 are not shells**: 109 hold a self-test written
in the file (`gfx_flush.cpp`, which the staging called 15 lines, is 200),
89 hold variables of ours with external linkage (175 of them, most a
divergence's switch armed in the file's `_Inject()` after its self-test),
36 a seam, and 37 never held a function of Capcom's (`widescreen`,
`layering`, `dat_cache`, `map_rim`, the sound and text modules).
`crt_rest.cpp` is still the `impl` of the runtime's 19 functions, whose
range is outside the round (section 9). The owner's call on the 159: move
whole, dissolve later (7c item 5; IDEAS I60).

**What was done**, each step a commit, the gate after each:

1. **`tools/retire_shells.py`** (`--check`, `--moves`, `--shells`,
   `--check --strict` for CI), `tools/game_sources.py` (a file that moved
   whole keeps its place in the link order through the map's `file` rows)
   and `tools/cite_lookup.py` (an old path answers through them; a `seam`
   row; a retired shell and its header).
2. **411 files moved whole**, unchanged inside: the 253 fuzz files and 158
   files of ours, each to the folder most of its group's functions went to
   (the 37 modules and the two group-less fuzz files `d3d_fuzz.cpp` and
   `ddraw_fuzz.cpp` by the tool's `OURS` list). Six that meet a unit file's
   name are `<group>_ours.cpp` (`battle_result`, `effect_gte`,
   `event_script`, `move_script`, `sound`, `world_map`). Their headers stay
   flat. The link order before and after is the same list with the paths
   substituted (1,224 entries compared).
3. **The gate learned the move**: `codegen_same.py --moved-map
   analysis/tu_moves.tsv` reads a file that moved whole under the path it
   had - its object's name, which the promotion pairing and the
   `NAME@OBJECT` rows key on, and the path its code carries (`__FILE__` in
   the 64-bit `Low32()` message). Without it the moves read 13 differences
   on i686 (the promotions of `g_scale`, `dock::g_on`, `g_faerie_name_end`
   unpaired, `sound_ours.cpp`'s locals) and 77 on x86_64 (the path strings);
   with it **0 differ at both widths, no row added**. A build directory that
   has seen the files in their old place keeps their objects: delete the
   objects whose source is gone before gating (the first gate read both).
4. **177 shells retired.** The 28 seams went verbatim into the file of their
   group's lowest function, inside `namespace <group>`, with the file-locals
   the table's initialiser reaches (`Fn`, `As`, `Import...`) in an inner
   anonymous namespace unless the home already held the same text; five
   homes took two or three seams (`battle_3`, `field_6`, `member`,
   `ebonfire_ring`, `d3d`). 170 self-test lines stand in
   `src/hook/inject_all.cpp` where the `_Inject()` calls stood, their
   declarations in one block the tool keeps. 165 headers that declared only
   the `_Inject()` and the `SelfTest()` are deleted with every include of
   them; 12 keep the function declarations they also hold (the effect and
   party-action groups: `symbols.gen.h` declares the same; stage E's). Both
   widths built at the first attempt.
5. **The gate on the retired shells:** on i686 nothing but static
   initialisers (4 NEW, 8 GONE: where two or three seams meet in one home
   their initialisers are one function; the 23 single seams' initialisers
   hash as before), the same twelve on x86_64 - 24 `data-layout` rows. On
   x86_64 `scenario_harness.cpp` differed in 4 functions and 810 local
   pairs: two deleted includes had moved its line numbers, which the
   `Low32()` messages carry; two comment lines in their place keep the
   numbers until stage E. The gate then reported **311 rows unused** (117
   `refptr` and 42 `inline` on i686, 112 and 40 on x86_64): stage B's rows
   for readers that sit in their seam's file again and read it directly.
   Pruned. The table has 3,681 rows. **Both gates: 0 differ**
   (`scratch\fin_gate32.txt`, `fin_gate64.txt`).
6. **The self-tests on that build** (`scratch\st_status.txt`, logs
   `st_hosted.log`, `st_exe.log`, `st_moved.log`): the hosted
   `BOF3X_SHADOW='*'` suite exit 0, 0 FATAL, 916 `MISMATCHES` lines all 0;
   the exe host exit 0; the moved image (`0xA00000`) exit 0. The suite's
   963 self-test lines, numbers masked, are **the same lines in the same
   order** as stage B's tip's (`slb1109\f_hosted.log`): every group's
   self-test still runs, where it ran.
7. **The checks.** The census files key their sites by path: each moved
   file's path was substituted first (a commit of its own), then the files
   regenerated, so the regeneration shows the shells alone - the typed-data
   census 27,910 -> 27,208 raw sites (the retired shells' copied helpers;
   706 keys gone, none new, every reason carried), `abs_call` 1,444 ->
   1,414, the seams' sites listed under their homes (`width_census` 90
   keys, `reloc_bare` 2). `tu_renames.py` looks in a moved source's own
   `_callees.h`. `cmake/game_sources_order.txt` is written anew, every file
   under today's path (1,047 entries; the same list with and without the
   map). Two CI steps: `tu_census.py --check --strict` (every function's
   `impl` is its unit's file) and `retire_shells.py --check --strict` (no
   flat `src/game/*.cpp` but the seven harness files and the runtime's two).
   `cite_lookup.py --scan` over `docs/`, `CLAUDE.md`, `CONTRIBUTING.md` and
   `recipes/`: 2,898 citations, 20 unresolved, the same 20 as before the
   stage (12 name files that never existed under that name or left before
   the round - `area4_walls.cpp`, `ruby_probe.cpp`, `field_fc3.cpp`, the
   round doc's own examples - and 8 point at a file's head comment).
8. **The docs:** [`source-layout.md`](source-layout.md), generated by
   `tools/source_layout_doc.py`; a line under the status of 255 takeover
   group docs; [`SCAFFOLDING.md`](SCAFFOLDING.md)'s steps; `docs/README.md`.

**What `src/game/` holds now:** 14 folders with 609 unit files (10,069
functions), 253 fuzz files and 158 files of ours; flat, 9 sources (the 7
harness files, `crt_rest.cpp`, `crt_rest_fuzz.cpp`) and 407 headers.

**Not done, and where it went:** the mover's reconciliation (HANDOFF's
"before stage C") - stage C never runs `move_funcs.py`, and none of B5's or
B2's six commits applies to the tip's tool as a patch; IDEAS I60 carries it.
The fuzz table per unit file is I61. **Stage D has not run**: the ten routes
at both image bases with the state hash, and the 64-bit build's routes.
No DIV and no D number: nothing a player sees changed.

**Traps paid:** a here-document passed to `python -` loses one level of
backslashes on this machine's tool path - a regex or an escape written that
way arrives broken (three times); write the script to a file. The gate reads
every object under `CMakeFiles`, the stale ones too. A whole-file move
changes `__FILE__`, and a deleted include line changes `__LINE__`: both are
code on x86_64.

### The cleanup round, I60, as run (2026-11-09 evening, on `source-layout/stage-c`, before stage D)

The owner asked for I60 before stage D, so one proof covers stage C and this.
Three calls first: the tool, then agents; `-fno-auto-import` adopted before
the moves; the 34 register-allocation `inline` rows accepted as they are.
Nothing a player sees changes by intent, so no DIV and no D number - with one
exception, a regression this round found and repaired (step 5).

1. **`-fno-auto-import`** (and `-Wl,--disable-auto-import`) in
   `CMakeLists.txt`: a reader of a variable of ours in another file loads it
   directly, not through a `.refptr` slot. The gate's baseline became
   `slc1109\base3`: `main` `7f215457` with the flag, built at both widths.
   Removing the `refptr` rows blind left 31 and 67 differences (the rows had
   hidden a second difference in the same function), so the rows went back,
   the unused ones were pruned, the `refptr` ones dropped and 98 re-classed
   with B3's `classify.py` (69 `inline`, 29 `low32-site`): 3,681 rows to
   1,778, no `refptr` class left. The three self-tests on the flag's build
   passed before anything else moved.
2. **The seams** (`tools/retire_shells.py --seams`): the callee seam still in
   a file of ours goes to the file of the group's lowest function, with the
   file-locals it reaches copied. The tool plans every seam before it writes
   one, and refuses a name clash in the group's namespace, a file-scope
   declaration the home does not hold, a home that does not see the seam's
   declaration, and a seam that shares its line. 32 by the tool first, 8 more
   by the groups after a line split or an include, 1 at the end
   (`battle_sprites`): 41, with stage C's 28 the map's 69 `seam` rows.
   `world_map_ours.cpp` keeps its seam (its `As` helper is state the file's
   other code reaches).
3. **Each switch and its arming beside its reader**, four agents in worktrees
   off `0b19226a` (K1 field, 20 files; K2 platform and core, 12; K3 battle,
   menu, shop, text, 16; K4 effect, area, community, scenario, boss, magic,
   minigame, 22; the contract is `slc1109\briefs\common.md`, the reports
   `slc1109\reports\k1.md`..`k4.md`). The variable goes before the first
   function of Capcom's that reads it; its arming goes, verbatim, into the
   unit file's `_Inject()`, or into a new `<Home>From<Group>_Inject()` called
   on the line after the group's `_Inject()`, so every arming still runs
   after its group's self-test. Where a file of ours lost lines in front of
   a `Low32()`, a comment of the same length names the new home (x86_64
   carries the line number in the failure path). Merged one at a time, both
   gates after each: K1 squashed (four of its 24 commits did not build), K3,
   K2, K4 as merges. Two rows crossed between groups at the merges
   (`g_equip_labels_row`; `g_psp_title` and `rest_4e::g_west_cause_column`,
   both now in `core/title.cpp`, where the base's file-local pairs with one
   of them per object).
4. **The shells that left:** 39 files of ours were pure shells after the
   moves (a self-test call and nothing else); `retire_shells.py` now finds a
   shell in its folder as well as a flat one, and retired them (nine headers
   with them). `cite_lookup.py` answers a citation of such a file.
5. **A regression found, on `main` since PR #214.** `bof3::IsEnabled` answers
   "not ours" for a function no `Inject` has named yet. Stage B put the binds
   into the unit files' inject functions, which run after the group's
   `_Inject()`; a check left in the group's `_Inject()` then ran before the
   bind it tests. Read from the code by K3 and K4, then measured: the reading
   row was never armed (`ruby::g_armed`, silently), and `BOF3X_TEXT_SPEED=1`,
   `BOF3X_UNLEARNED_BLUE=1`, `BOF3X_ENEMY_INFO=1` and `BOF3X_NO_FAIL=1` each
   stopped the game at start. Every such check now runs after its bind
   (`MsgBox_ArmAfterBinds` is new), and the hook layer guards the class:
   `IsEnabled` records an address asked about before any `Inject` names it,
   and `InjectReport` stops the game for each one an `Inject` named
   afterwards. Measured with the exe-host self-test, the four switches and
   `BOF3X_DESERT_FAERIE` set, at `BOF3X_WIDE` 0, 1 and 2: exit 0, no early
   check. The guard's three functions are `harness` rows (code of ours
   changed on purpose, no game function). No ledger entry: the entries'
   behaviour is what the ledger already says; `main` is wrong until this
   branch merges.

**The gate on the tip**, against base3: `0 differ` at both widths; the
exception table holds 1,881 rows (1,159 `inline`, 325 `data-layout`, 217
`low32-site`, 89 `x64-indirect`, 56 `i686-fold`, 14 `i686-convention`, 12
`harness`, 9 `i686-inline`). **The self-tests on the tip:** the hosted shadow suite, the exe host and the moved image exit 0; the suite's 963 self-test lines are the same, in the same order, as stage B's, 0 FATAL, 0 mismatches (logs `slc1109\scratch\i60_st`).
**The censuses** regenerated, every count the same or lower (one row more in
`reloc_bare.tsv`: `kPaceTable`, a constant copied with a seam).

**What `src/game/` holds now:** 14 folders with 609 unit files, 253 fuzz
files and 119 files of ours; flat, 9 sources and 398 headers.

**Left, and why:** 119 files of ours stay. 73 hold functions of ours (the
modules). The rest hold a self-test written in the file - making each the
group's fuzz file is I61's neighbour and was not done - or an arming that
must run before the self-test (`area_w4a`, `rest_3g`, `rest_4f`,
`magic_s02`, `magic_s20`: `Operand` / `OperandExpect`), or a part of
`MenuWindows_Inject` that runs before its self-test. The six
`<group>_ours.cpp` keep their names. The mover's reconciliation and I48's
comments (stage E) are as they were.

**Traps paid:** an agent that stages one file's hunks with a zero-context
`git apply --cached` lands them lines off; gate per commit or squash. A
`data-layout` row one group adds can stop differing when another group's
variable lands in the same object: prune by the gate's `unused` line after
each merge. A loop that deletes "objects whose source is gone" must strip
the object directory of the target it means, or it deletes every other
target's objects too.

## 5a. Stage E: the comment clean-up (I48), at the end (the owner's call 5)

After stage D's proof, on the new layout, so it runs once: the typed-data
round's retire notes (`// kX: now Name[i].field (symbols.toml).`), comments
that name a wave file or a group that no longer exists, and stale
`_callees.h` remnants. Its own commits, gated by `codegen_same.py` (comments
only, so every object identical), never mixed into a move commit. The brief
is [`IDEAS.md`](IDEAS.md) I48.

## 6. Stage D: the proof and docs (the coordinator)

The gate on the tip at both widths; the hosted self-tests with
`BOF3X_SHADOW='*'` (the relocatable-image round's lesson: a move changes
static-initialisation order across files, which only the shadow suite saw
last time); the ten routes on the exe host at the image's default base and
at `BOF3X_IMAGEBASE=0xA00000`, the state hash against the current references;
the 64-bit build's routes beside them. STATUS, HANDOFF, IDEAS I44's outcome,
this doc's "as run". **The ledger:** nothing a player sees changes, so no DIV
is expected; the doc says so.

### Stage D as run (2026-11-09 22:50 .. 2026-11-10 01:13, the machine hands-off at the owner's word)

One proof for stage C and the cleanup round, on the tip `56c2ce44`'s builds
(`slc1109\d\proof_d.sh`, its output `d\proof_d.out`, the hashes and logs
`d\sh`). Ten routes, five runs each, one game at a time, on the exe host,
`BOF3X_OPT=none BOF3X_LAYERING=0`, the skip list and `main`'s recipe saves:
`c` the branch's i686 build; `b` `main` `7f215457`'s own build (`slb1108\base2`,
without `-fno-auto-import`, so the flag is in the comparison too); `cf` the
branch's build with the hash folded to `0xA00000`; `cm` the image moved to
`0xA00000`; `x64` the branch's x86_64 build. All 50 runs ended `rc 0`.

| Route (ticks) | `b` / `c` | `cf` / `cm` | `c` / `x64` |
|---|---|---|---|
| combat (2,625) | `0x7DE000`, 11 ticks | identical | `0x7DE000`, the same 11 ticks |
| caughFish (3,841) | `0x6C3000` from tick 395 | the same | the same |
| cutsceneAndNue (7,425) | identical | identical | identical |
| dragonTransform (4,289) | identical | 28 pages at 18 ticks; identical on the second pair | identical |
| field_menu (1,409) | identical | identical | identical |
| masterAndManillo (5,505) | `0x6C3000` from tick 324 | the same | the same |
| menu_screens (1,729) | identical | identical | identical |
| shop (3,137) | identical | identical | `0x7DE000`, 1 tick |
| whelpBoss (13,185) | 9 pages, ticks 10,561..12,293 | identical | identical |
| worldMapAndAreaTransition (2,113) | `0x6C3000` from tick 1,098 | the same | the same |

**Read as:** every difference is on a page that differs between two runs of
one build ([`state-hash.md`](state-hash.md) 6, [`x64-build-round.md`](x64-build-round.md)'s
table). `0x6C3000` from 395 / 324 / 1,098 is the `Gfx_ClutRows` heap pointers,
at the ticks the 64-bit round measured, and it differs in pairs that do not
hold the branch against anything (`cf` / `cm`). `0x7DE000` is the sound page:
combat's 11 ticks are the `c` run's alone (`b`'s check against the references
lacks the line, and `c` / `x64` shows the same 11). whelpBoss's nine pages
(the VRAM shadow, `0x937000`, `0x7DE000`) are the `b` run's: `c` reads 11
lines against the references where `b` reads 20, and `c` is identical to
`x64`. dragonTransform's 28 pages (the sound page, then the VRAM shadow) were
the first `cm` run's alone: run again (`d\rerun_dt.sh`), `cf2` / `cm2`,
`cf` / `cf2` and `cf` / `cm2` are identical on all 4,289 ticks, `cm` / `cm2`
differs on the 28. **No route shows a difference that follows the branch.**

**Against the `orig4` pairs** every route fails, `c` and `b` alike, with the
same text on eight routes (combat and whelpBoss differ by the run noise
above): the pairs of 2026-10-23 are stale against `main`, which is why `b` is
the baseline here. They want recording again before they gate anything.

**Not seen by this proof:** the reading row. The ten routes play the Chinese
script, so the `IsEnabled` repair (the cleanup round's step 5), which arms the
row on `c` and not on `b`, moves no page here; it is proven by the start-up
measurement only, and by nobody's eye yet. **The ledger:** nothing a player
sees changed by the moves; no DIV, no D number.

## 7. For the owner

**Answered by the owner on 2026-11-07**, when stage A was launched:

1. **Granularity: decided file by file.** Some units are better apart (the
   owner's example: enemy groups apart from area data), others better
   together (bosses, fonts). So SL1 proposes, unit by unit, whether it stands
   alone or joins its neighbours in one file, with a reason, and **the owner
   decides each row** on that sheet before stage B. A unit is never split
   across files, whatever the call.
2. **Subsystem folders**, `src/game/<subsystem>/`, not one large folder. SL1
   proposes the subsystem set with the file names.
3. **File names as proposed:** SL1 names each file from its contents and its
   PSX overlay; the owner reads the list with call 1's sheet.
4. **The docs keep their old paths, with a map** (`analysis/tu_moves.tsv`,
   `tools/cite_lookup.py`), so a citation still traces to other
   decompilations and wikis by the names and addresses it was written with.
   No doc is rewritten for a move.
5. **The comment clean-up (I48) at the end of this round**, as stage E
   (section 5a), after the proof, so it runs once on the final layout.
6. **Stage A launched 2026-11-07** beside the 64-bit round's stage D (it
   changes `tools/` and `analysis/` only). Stage B after stage D's merge and
   the owner's reading of the sheet; on 2026-11-07 no open PR and no unmerged
   local branch touched `src/game`.

### 7a. Answered by the owner after stage A (2026-11-07)

7. **Renames of file-local helpers: allowed, each with its reason
   written down.** The owner: as long as the reasons are documented, so that a
   rename is easy to revisit if it turns out wrong. So stage B opens with a
   rename step (B0) before any move:
   - one commit per source file (or per clash family), message naming each
     rename `old -> new` and why (the clash it removes: the two sources, the
     target file they meet in);
   - every rename also a row in `analysis/tu_renames.tsv`: source file, old
     name, new name, kind (helper, constant, variable), reason, the target file,
     the commit - kept beside `tu_moves.tsv` and never pruned, the record to
     revisit from;
   - the gate is `codegen_same.py --by-function --anonymous-locals` on i686
     (the code identical, helpers matched by body), and the 64-bit gate under
     call 8;
   - a rename only removes a clash `move_funcs.py --check` reports; no
     rename for taste. The 107 shared-state cases and the 52 macro-made
     functions are not renames and are decided one by one, each with its
     reason in the same table (`kind` = `state` / `macro`).
8. **The 64-bit gate: an exception class, not advisory.** The i686 gate stays
   exact. On x86-64 a function may differ only in a named class, listed in
   `analysis/tu_gate_exceptions.tsv` (symbol, class, reason, the commit that
   moved it), and anything outside a class is a stop as on i686. The classes
   SL3's dry run showed:
   - `inline`: the compiler inlined (or stopped inlining) a moved or copied
     helper because its callers in the file changed;
   - `low32-site`: `Low32()`'s failure message names the new file and line.
   A new class needs the coordinator's entry in this doc with its first case.
   `codegen_same.py` gains `--exceptions FILE` to apply the list (stage B's
   first tooling change, with B0).

   **Two more classes, by the owner's call 10 (2026-11-08 night, 7b item
   10: "Create an exception class for the two that are changing").** Both
   come from a promotion of shared state (group a's classes 2 and 3,
   section 4) and are `codegen_same.py --exceptions` classes, entered here
   with their first cases:
   - `data-layout` (both widths): a promoted variable is placed elsewhere in
     its `.data` / `.bss`, so a neighbouring file-local changes extent or
     hash and its readers differ only in the reference to that local. A row
     names the data or bss symbol, or a reader function whose only
     difference is that reference; it is the one class that may except a
     DATA or BSS line. First case: `msgbox.cpp`'s `g_text_faster`, i686
     `BSS msgbox::ruby::g_hidden ... 'zero[1]' -> 'zero[4]'`.
   - `x64-indirect` (x86_64 only, never used on an i386 build): an internal
     function pointer that x86_64 folded to a direct call goes through the
     pointer once the variable is external, its branch offsets a byte
     longer. A row names the caller, or the pointer itself: folded, it had
     no data symbol on x86_64, so the promoted one reads NEW (data). First
     case: `text_immediate.cpp`'s `g_draw_at`, `Text_DrawImmediate` `call
     @r4:Text_DrawAt` -> `call qword ptr [rip] @r4:_ZN14text_immediate9g_draw_atE`,
     and `NEW _ZN14text_immediate9g_draw_atE (data)`.
   **Two more, by the owner's call 16 (2026-11-09, 7b item 16: promote the
   25 items whose readers split between a moving function and the source's
   own `_Inject()` / self-test).** Both reach the i686 build, which the gate
   had kept exact until them, and are named for that; both widths read
   their rows, and a row may name the data or bss symbol:
   - `i686-fold`: a promoted variable whose value or layout the optimiser
     had folded into its readers - a constant it knew, a struct split into
     scalars, a branch dropped on a known value - which now load it. First
     case: `win_main.cpp`'s `g_background`, i686 `DIFFER
     __Z18WinMain_Backgroundv first at instruction 0: 'movzx eax, byte ptr
     [0] @r6:local#...' -> 'movzx eax, byte ptr [0]
     @r6:__ZN8win_main12g_backgroundE'` (the internal bool had been stored
     as its negation, the `xor al, 1` gone).
   - `i686-inline`: a promoted file-local function the compiler had inlined
     into its callers: external, it has a body of its own (NEW) and its
     callers call it. First case: `d3d_draw.cpp`'s `PoseLogOn`, i686 `NEW
     __ZN8d3d_draw9PoseLogOnEv` with its callers unchanged (it had been
     inlined everywhere and had no body).
   - `i686-convention` (the owner's call of 2026-11-09, a class of its own):
     a promoted file-local function that had a body but was called by
     LLVM's internal convention, arguments in registers; external, its
     callers call it as the ABI says. Group h had recorded these under
     `i686-inline` and flagged them; 15 rows re-classed (sound `ResumeSkip`,
     dat_load `WalkOverlay`, `DatLog`, their callers, static local and
     exception table). First case: sound's `ResumeSkip`, `_Music_Start 'call
     @r14:local#...' -> 'call @r14:__ZN5sound10ResumeSkipEjiij'`, two
     register arguments become four on the stack.
   **Two calls on the moves themselves, the owner's of 2026-11-09 morning
   on group B1's report (`slb1109
eports1.md` 5), both recommended by
   the coordinator and taken:**
   - `refptr` (both widths, a class of its own; a row may name the data
     symbol): a moved function reads a global its old file defines. Inside
     that file clang addressed it directly; from another file llvm-mingw's
     auto-import loads it through the pointer stub `.refptr.X` first - one
     load more, the same symbol, the same value (`-fno-auto-import` would
     make every such read direct, but changes the whole build and its
     baseline, so it is not this round's). A row names the reader, or the
     `.refptr.` symbol, which reads NEW. First case: `Battle_PhaseDispatch`,
     moved from `battle_flow.cpp` to `battle/battle_intro.cpp`, i686 `jae
     .+3F; call dword ptr [eax*4] @r6:__ZN11battle_flow1gE` -> `jae .+41;
     mov ecx, dword ptr [0] @r6:.refptr.__ZN11battle_flow1gE; call dword
     ptr [ecx + eax*4]`, and `NEW .refptr.__ZN11battle_flow1gE` (data). B1
     alone has 24 such readers at i686 and 28 at x86_64, over seven
     variables (`battle_phases::g`, `battle_flow::g`, `worldmap_area::g`,
     `world_map::g`, `battle_phases::g_init_pick_clear`,
     `world_map_dial::g_dial_semi`, `area_w3d::g_place_marker`).
   - `inline` reaches i686 for a move (call 8 had kept the i686 gate exact):
     a helper our wave file shared, which Capcom's units did not, has fewer
     callers in each new file, so i686 inlines it or stops - the same
     mechanism the class already names on x86_64. First case:
     `Area117_MembersFrame`, i686 `mov ecx, 0; jmp @local#3ba97da06e19` (a
     thunk) -> the helper's 204 instructions in place; B1 has 27 such
     functions and 12 helper bodies GONE or NEW.
   **Three readings of the gate, the coordinator's on B2's, B5's and B6's
   reports (2026-11-09 afternoon), tool changes rather than classes:**
   - an exception table (`GCC_except_table*`, paired with its function through
     the `.eh_frame` FDE that names it as its LSDA) or a function-local static
     (`_ZZ...E...`) **follows its function**: not counted when the function is
     a changed `_Inject()` under `--inject-ok` (B2's four tables belonged to
     `SaveMenu_Inject` and `DatLoad_Inject`, whose `BOF3_INJECT` lines moved
     out), excepted by the row that excepts the function (B6's tables and
     `PsxGteFloat_Inject`'s `entries`); the gate prints `belongs to F`;
   - a plain load or store at an absolute address reads a pooled constant
     **as wide as its operand** (`movsd` 8, `movaps` 16), not to the pool's
     next anchor, which a move changes (B6's `Display_ReleaseBackdrop`,
     `MoveCmd_Op87Start`; B5's `EffectKind18Sub45_DrawRing`); an indexed
     access, a `lea` and a push still read the whole item;
   - `data-layout` **covers a move's placement too**, not only a promotion's:
     a file-local or a bss symbol whose neighbours moved changes extent or
     hash, and its readers differ only in that reference (B6's
     `g_trade_confirm_layout` `zero[15]` -> `zero[1]`, `map_layers`'
     `g_file_sides` no longer paired with its file-local once a reader moved
     out, `D3dDraw_CellsShadowWritten`'s byte; B5's `EnemyAI_TurnCheck`, whose
     37-entry jump table is read to the next anchor, one word into the next
     table). The class's rows stay what they were: the symbol, or a reader.
   - `harness` (both widths, the coordinator's class, 2026-11-09): hosted
     test code changed on purpose during the round - a `*_fuzz.cpp` or
     `*_harness.cpp` function, its tables or its `_GLOBAL__sub_I_*` - never a
     game function. First case: `magic_harness::Run`, which gained the region
     skip that leaves the PSX MATRIX's two padding bytes out of magic_s23's
     compare (the original's PushMatrix copies them from uninitialised stack
     into Gte_Matrix and the 20-slot Gte_MatrixStack; the gte.cpp frames
     changed under `inline`, so the garbage no longer matched; group B6). The
     skips live in a table beside the regions, so `Region` and every other
     group's tables stay byte for byte.
   The i686 gate runs with `--exceptions analysis/tu_gate_exceptions.tsv
   --exception-classes data-layout,i686-fold,i686-inline,i686-convention,inline,refptr,harness`
   (the other classes' rows are read but never used there), the x86_64 gate
   with the file and no restriction; both with `--inject-ok` from stage B
   on, since every move registers its functions from a new `_Inject()`.
   **Class 1** (the i686 optimiser folds or shrinks an internal global:
   `win_main`'s `g_background`, `msg_pool`'s `g_pool`, `map_layers`'
   `g_side_dup`) **and class 4** (the 8 function promotions, which change
   inlining on i686) **are not gate classes and stay refused**: those
   variables and functions stay file-local, their rows in
   `analysis/tu_renames.tsv` keep `BLOCKED`, and their readers move with
   them in B1..B5.

### 7b. Open after stage B0 (2026-11-08), the owner's

9. **The sheet's 212 rows that want a call** (`analysis/tu_layout_sheet.md`,
   first table; the second table's 457 rows have one recommended layout).
   The join classes as first written: 2 boss files (one file per boss
   instead?), 17 "one area", 15 "the same names", 13 "a one-function unit,
   nothing separates it from its neighbour". The PSX flags: 37 rows are one overlay's own code and
   worth the look; the common-code ones are not a cut. Row 585 (`tu_52d8f0`,
   `field_4`): the PlayStation decompilation's unit boundary falls inside
   ours at `Field_ActionState`. A per-class answer is enough ("joins stand as
   proposed", "bosses one file each") and is recorded here.
   **Answered in part on 2026-11-08:** the "a one-function unit" joins stand
   as proposed (28 rows); the "one area" joins stand as proposed (32 rows:
   one area's field scripts in one file); **the boss units stand alone, one
   file per unit** (59 units, `boss/boss_nue.cpp`, `boss/boss_myria.cpp`,
   ...). The boss join had been rule-only: `tu_census.py` joined any two
   neighbouring `boss/` units on the owner's remark and measured no likeness.
   The evidence ran the other way - the units are named one or two bosses
   each, and where a unit has PlayStation twins they sit in that boss's own
   overlay (`BOSS012`, `BOSS018`, `BOSS029`, `BOSS034`, `BOSS035`), no unit
   in two overlays and no two neighbours sharing one - so the rule was
   dropped and the sheet regenerated: 613 proposed files, 153 rows that want
   a call, 516 settled. **The 516 settled rows are confirmed** (the owner,
   later the same evening): every stand-alone unit keeps its own file.
   **The 36 "the same names" rows were audited and decided the same evening**
   (`slb1108\same_names_audit.txt`; the measure per seam: calls across,
   unit-local statics read on both sides, PSX images, the hard cut between
   them). Every one of the 14 groups was split by a PlayStation cut, of two
   kinds. *Class A, 10 groups, 28 rows:* the twin of a one- or two-function
   unit inside the run points at another overlay. A masked scan of the host
   overlay (group p's method) found a copy for seven of them -
   `EffectKind81_FindFreeDrop`, `EffectKindB9_SpawnSpark`, `Leech_WaitOrbs`,
   `EffectKind18Sub54_Pulse`, `Scena10_Object11`, `Scena10_Object12`,
   `Scena18_EnterArea` (this one at the very same address) - and those twins
   were re-pointed in `symbols.toml`, which merged their units (661 units
   now, the whole Leech spell one unit of 23). The other four
   (`BattleIntro_Finish`, `Magic018Row53_Wait`, `Scena16_EnterArea`,
   `Scena17_Intro04`) are a function that on PlayStation lived in one overlay
   and was reached from others, which the PC build holds one copy of among
   the host unit's functions: the join is right, and those 16 rows stand as
   proposed. *Class B, 3 groups, 8 rows:* one image, but the PlayStation link
   order runs backwards at the seam (`battle_4`, `field_4` with its four
   units, `gpu`): two objects there, so they **stand alone**; `tu_census.py`
   now refuses a same-names join across a `psx back` cut, areas excepted
   (the "one area" call). With every join class decided, the sheet's first
   table holds the PSX checks only: 71 rows want a call, 590 are settled,
   617 proposed files (71 flagged rows then; 67 after the Celerity re-point
   below). The PSX flags and row 585 are read next.
   **The PSX flags, read again after the merge of `main` (2026-11-08 night;
   `slb1108\reports\psx_flags_units_1108.txt`, `psx_flags_rows_1108.txt`, the
   classifier of the PlayStation read run over the regenerated tables).** 67
   rows carry a flag. *32 are common code* (28 masked-identical copies in
   other overlays, 4 near-copies): a shared helper whose twin was paired to
   one overlay's copy; no cut. *2 are a double claim* (AREA091: two PC copies,
   `Area91_EffectRings` and `EffectKind18Sub21_DrawSpiral`, both twinned to
   one 1,028-byte function; no cut). *33 rows, 16 units, are one overlay's
   own code*, in four classes. (a) An area overlay that compiled its effect
   kind beside its area script (AREA068, 082, 085, 091, 098, 168; 12 rows):
   the PC links every effect kind in the effect range, far from the area
   code, so on the PC they are separate objects and the proposal (apart)
   stands. (b) Cleared by an approved join (SCENA16, SCENA17; 4 rows): the
   flag is per unit, the file is one. (c) A helper far from the unit that
   claims it (MAGIC004's `Magic008_DrawFlash`, MAGIC065's
   `MagicFx_EndWhenIdle`, SCENA13's `ClutStrip_Restore`, AREA049's
   `Area34_SpawnEffect51`, BATTLE u371's `Battle_Start*Magic` against
   `BossActor_Clear`, main u005's `Sprite_UpdateScreen*` against
   `Field_DrawFrame`; 13 rows): not neighbours on the PC; apart. (d)
   **Neighbouring PC units that the PlayStation holds in one unit** (6
   rows): `magic/bone_dance` | `battle/bone_dance_follow` (rows 392-393; the
   census's cut there is a back-order read against a twin of unknown image,
   `BattleFx_FreeTask` at `0x800C2120`, so it is weak); `field/field_6` |
   `field/field_7` (574-575) and `field/area_map` | `field/kind_2` (604-605),
   both a back-order within one image against a strong PSX window join -
   the two readings contradict. **The owner joined all three** (later that
   night): recorded in `analysis/tu_joins.tsv`, which `tu_census.py` now
   reads (`--joins`) and applies over its own rules, so the sheet shows the
   join with the owner's reason; 612 proposed files, no unit changed. `BattleFx_TintActor` was re-pointed to MAGIC062's exact copy and
   the Celerity spell became one unit of 18, as PSX MAGIC062 u001 has it.
   **Row 572** (`tu_52d8f0`, `field/field_4`, 70 functions, the old row 585):
   the US decompilation's unit boundary falls inside it at
   `Field_ActionState`; a unit is never split by the sheet's rule, so this
   stays as one file unless the owner says otherwise. **Answered 2026-11-09:
   "Field_4 can stay as one file."**
10. **The gate for shared state** (group a's three classes, section 4): a
   promotion that changes the object is refused today. Do classes 2 (data
   layout) and 3 (an x86_64 indirect call through a now-external pointer)
   become x86_64 exception classes, and are class 1 (i686 folding of an
   internal global) and the 8 function promotions (an out-of-line copy on
   i686) acceptable - which means a named class on i686 too, against call
   8's "i686 stays exact"? The same differences return in B1..B5 as soon as
   a reader of the state moves out of its file.
   **Answered 2026-11-08 night:** classes 2 and 3 become named gate classes
   (`data-layout`, `x64-indirect`; group g builds them and re-applies the
   rows, worktree `slb1108\g`, brief `briefs\g.md`); class 1 and the 8
   function promotions stay refused, their readers move with them.
   **As run (group g, merged 2026-11-08 night, `slb1108\reports\g.md`):** of
   the 62 blocked rows, 42 applied and 20 stay blocked. Three rows sorted as
   class 2 or 3 measured as class 1 and were reverted with the gate line in
   their reason: gfx_clut `g_stp_test` (a bool, x86_64 re-allocates
   registers in `Gfx_ConvertRow`), sound `g_restore_skip` (the optimiser had
   split the struct into scalars at both widths), field_frame `g_band_fill`
   (x86_64 folds its -1). 191 exception rows (116 `data-layout`, 75
   `x64-indirect`), no new `low32-site` row. The i686 gate now runs with
   `--exception-classes data-layout`; the tip reads 0 differ at both widths
   with 52 (i686) / 198 (x86_64) excepted, both self-test suites clean. The
   mover's file-static-state lines went from 64 to 20: the 7 class-1 rows,
   7 class-4 `=` rows, the 5 seams blocked for their aliases (none keeps the
   .cpp's line count), and win_main `g_capcom_movie_only` (item 14). Two
   gate additions beyond the brief, each from a measured case: an
   `x64-indirect` row may name the pointer itself (it reads NEW on x86_64,
   where the folded pointer had no symbol), and a row `NAME@OBJECT` names a
   pooled symbol (`_GLOBAL__sub_I_*`) of one file.
11. **The qualification pass:** 289 names in 50 proposed targets that two
   sources' `using namespace <stem>;` lines would make ambiguous (`g` seams
   mostly) want writing as `<stem>::g` in the moved bodies - a body edit by
   section 1's rule, so the owner's word.
   **Answered 2026-11-08 night: run it.** Group q qualifies the names in two
   passes (100 files first, `briefs\q.md`; the 13 files group g also edits
   after g merges), each name a `qualify` row in `tu_renames.tsv`.
   **As run, pass 1 (group q, merged 2026-11-08 night, `slb1108\reports\q.md`):**
   57 sources, 5,100 qualifiers written in place (0 lines added or removed,
   checked against the pristine tree), 495 `qualify` rows (`tu_renames.py`
   learnt the kind), gates 0 differ at both widths, self-test clean. The
   check itself over-counted: `cpp_items` read `X::name` as a use of `name`
   (needed for reachability), so the mover's ambiguity test could never fall.
   Items now carry a second set, `uses_unq`, of the bare names, and the test
   reads it (7fd3efbf): 291 lines became 186 on the merged tree with the
   check's other 78 lines identical. Of the 178 source/name pairs q listed as
   "needs g", 120 are `using move_script::At;` style using-declarations in
   the source's own anonymous namespace: the body means a named namespace's
   function, so pass 1b writes those as `move_script::At`. The other 58 are
   real file-locals: item 13.
   **Passes 1b, 2 and 3 (the same night):** 1b wrote 117 of those 120 pairs
   (806 qualifiers, 149 rows; the other 3 sit in helper copies two sources
   hold identically, below); pass 2 took the 13 files group g had edited
   (465 qualifiers in 10 files, 61 rows; kind2_object, map_layers and
   win_main hold only file-locals) and the identical helper copies whose
   every holder means `move_script` (L, Ptr, SetW, W: 16 copies qualified
   alike in one commit, 49 rows, so the mover still keeps one); pass 3 the
   four sources outside both lists (9 qualifiers, 7 rows). The check also
   learnt that a type alias every namespace spells the same is one entity
   (4b5bb959, [namespace.udir]/6: 19 `U`/`Handler`/`Com*` lines). Totals:
   761 `qualify` rows, 6,380 qualifiers, every changed line the old one plus
   `X::`, no line count changed, gates 0 differ at both widths after every
   batch, the hosted self-test clean each time. **62 ambiguity lines are
   left** (`slb1108\reports\q_remainder.tsv`, one row each): 28 on the
   owner's 58 file-locals (item 13), 22 on helper copies whose holders mean
   different namespaces (item 13 too), 9 on file-locals in group g's files
   that g did not promote, 7 the check over-counts (a local variable or
   parameter named `g`), 1 gfx_texcache's own `Rect` struct.
12. **The commit trailer:** the groups' commits carry `Co-Authored-By: Claude
   Opus 5.5` (the model that did the work), the coordinator's `Claude Fable
   5.1`; both are signed off. Left as they are unless the owner wants one.
13. **The 58 real file-locals the qualification pass cannot reach** (q's
   `needs_g_kind.txt`, 2026-11-08 night): 28 helpers a source defines in its
   own global anonymous namespace (battle_draw's `At`, `Long`, `Word`,
   `Device`, `Method`, `Vertex`...; field_misc's `Float`, `Method`,
   `PutFloat`; event_objs, display_setup, save_menu, battle_items), 29 type
   aliases (`U`, `Handler`, `Com3`, `Com6` in some 20 files) and one
   constant (display_setup `kRenderFlags`). In a target that also holds
   another source's `using namespace battle_flow;`, a body naming `At` sees
   both and C++ calls it ambiguous; no qualifier can say "the anonymous
   one" (`::At` searches the using-directives too). Two ways out, both body
   edits by section 1's rule: rename the local (kind `rename`, as B0's group
   s did; the gate reads a file-local by its body, so the name is free), or
   wrap the block in `namespace <stem> {` and qualify. Aliases of the same
   type are not ambiguous in C++ ([namespace.udir]: the same entity), so the
   check learnt that the same night (19 lines fell; the `Handler` aliases
   left are two different function-pointer types). Two more classes of the
   same shape, decided together: (b) file-locals in group g's files that g
   did not promote (field_blocked `As`/`Callees`/`g`, kind2_object
   `Callees`/`g`, object_kinds `g`, title_states `g`, win_main `U`), and
   (c) a helper several sources hold as identical text that the mover keeps
   once, where the holders mean different namespaces (`B` in 27 files, 26 of
   them `move_script` and battle_actor_copies its own; `PtrAt`/`SetPtrAt`
   between battle_actions, battle_phases and battle_flow; `Format`/`PrintBuf`
   between battle_window_draw and menu_windows; `S16`, `Byte`, `StepX`,
   `StepZ`, `S`): qualifying one copy breaks the identity, so the odd holder
   wants its own spelling (a rename) or the copies qualified alike where the
   odd one's namespace is in fact the same function. The recommendation is
   the rename for all three classes: it is B0's existing kind, the gate
   reads a file-local by its body so the name is free, and it needs no
   qualifier in the bodies.
   **Answered 2026-11-08 night: "fine for a rename."** Group n renames the
   three classes (worktree `slb1108\n`, brief `briefs\n.md`): B0's naming
   rule, one commit per source, the odd holder only for class (c).
   **As run (group n, merged 2026-11-09 night, `slb1108\reports\n.md`):** 51
   renames in 20 sources (33 of class (a), 7 of (b), 11 of (c)), every name
   the old one plus the source's stem (`AtBattleDraw`, `gFieldBlocked`,
   `BBattleActorCopies`, `SetPtrAtBattleFlow`), line counts kept, one
   `low32-site` row (`BattleInput_NextMember` inlines a renamed helper whose
   `Low32()` message names it). One step the brief had not spelt out: after
   the renames the 21 class-(c) lines stayed, because the kept identical
   copies still name `At` bare and the mover refuses a bare name of a moved
   local; each copy was then qualified as its holder means it (60 items in
   52 files, 55 `qualify` rows, 6 commits by helper family). Gates 0 differ
   at both widths, both self-test suites clean. The mover's ambiguity lines:
   62 -> 8, all of them the check's own over-count of a local variable or
   parameter named `g` (7) and gfx_texcache's own `Rect` struct (1). Those 8
   are not ambiguities in C++ and the moves will show it: the build decides.
14. **win_main `g_capcom_movie_only`** (DIV-0202, main's PR #212, landed after
   group s decided its rows): a file-static state variable with no decision
   row. Promote it (a `data-layout` row if the gate asks) or keep it local
   with its readers?
   **Answered 2026-11-08 night.** The owner's intent: it exists to skip the
   porting house's non-PlayStation LOGOS.AVI, so leaving it local with the
   exe's other functions would be fine. Measured, its readers split:
   `Game_WinMain` moves with unit `tu_4fc330` (the porting house's platform
   layer, proposed `platform/magic_080.cpp`) and the `PatchBytes` toggle in
   `WinMain_Inject` stays in win_main.cpp, so a local would be two copies.
   Group n promotes it into `namespace win_main` as g did `g_pad_reset`, a
   `data-layout` row if the gate asks; any other difference reverts and
   comes back here.
   **As run (group n):** promoted into `namespace win_main`, a `state` row;
   the gate read PROMOTED with no neighbour changed, so no exception row.
   The promotion also made group g's two `data-layout` rows for
   `g_pad_reset`'s reader `WinMain_Inject` unused: the gate asked for them
   to be pruned and they were (b3bfba11). Why the reader's difference went
   away with the second promotion was not measured; the gate's 0 differ
   with the rows gone is the fact. The mover's file-static-state lines:
   20 -> 19.
15. **How wide is class 3?** Group a's first case was the narrow form: the
   call goes through the pointer, branch offsets grow a byte (text_immediate,
   draw_pass). Five rows are the same mechanism on a pointer x86_64 had
   proved null (gfx_texcache, map_cells, psx_gte_float, sprite_find,
   sprite_draw): the branch that calls it and the live-check code behind it
   had been dropped and now come back (NEW `Live`, `DrawQuads`,
   `LiveCapture`, `Perspective`, `Draw`, `FakeRelease`; callers change
   shape). The five seams lose an inlined callee. i686 is identical for all
   of them, and nothing writes those pointers on x86_64 today, so the code
   that returns is unreachable. Group g excepted every one as `x64-indirect`,
   one commit each, so the owner can revert any single one.
   **Answered 2026-11-08 night: "fine to be excepted."** The class covers
   the wide form too; the 7a paragraph stands as written.
16. **The 25 file-static items the mover still refuses, and who reads them**
   (the dry run after groups g, q and n, 2026-11-09 night;
   `slb1108\reports\state_readers.md` lists every reader). The owner's call 10
   kept class 1, the function promotions and the alias seams file-local
   "with their readers moving with them". Measured, that cannot happen: in
   every one of the 25 cases the moved readers all go to **one** target, but
   code that never moves reads the item too - the source's own `_Inject()`
   (its `BOF3X_OFF` toggles and live-check arming: 14 cases), its self-test
   or fuzz (sound's `SelfTest`, d3d_draw's `D3dDraw_CellsShadowWritten`), or
   its own helpers with external linkage (msg_pool's `MsgPool_Moved` /
   `_Relocate` / `_TakeChunk`, map_layers' `ArmSideDup` / `SnapshotSides`,
   dat_load's `DatLoad_OptLayerChunks`, win_main's `WinMain_Background` /
   `WinMain_InputAllowed`). The mover keeps `_Inject()` and the self-tests in
   the source by design, so a file-local would be two copies. The cases:
   dat_load `g_io`, `g_install_has`, `WalkOverlay`, `DatLog` (reader
   `LoadDatFile` -> battle/dragon_cmd.cpp); sprite_draw's six (reader
   `Sprite_Draw` -> field/sprite_2.cpp); sound `g_restore_skip`, `ResumeSkip`
   (`Music_Start` -> platform/music.cpp); msg_pool `g_pool` (`Msg_SystemPtr`
   -> text/msg_box.cpp); map_layers `g_side_dup` (`MapView_CellTextures` ->
   field/area_map.cpp); gfx_clut `g_stp_test` (`Gfx_ConvertRow` ->
   platform/d3d.cpp); d3d_draw `PoseLogOn` (`D3d_CellTexture` -> d3d.cpp);
   field_frame `g_band_fill` (`Sprite_ProjectA` -> field/event_cond.cpp);
   win_main `g_background`, `g_foreground` (-> platform/magic_080.cpp); the
   five alias seams' `g` (field_blocked -> field_3 and field_6, kind2_object
   -> area_map, object_kinds -> field_3, title_states -> title and field_7,
   move_script -> field/move_script.cpp); and rest_2d `g_field_heal_party`
   (DIV-0208, PR #213, new: `FieldAbility_HealAll40/120` ->
   field/field_ability.cpp). Two ways out, the owner's: **(a) promote them**
   into their stems' namespaces as items 10 and 14 did, each measured by
   the gate - the class-2 and class-3 ones land under the existing classes,
   the 7 class-1 ones and the 5 static-local functions change i686 code (an
   internal global the optimiser folded; a function it inlined), which call
   8 refused, so they would need a named class of their own (`i686-fold`,
   `i686-inline`), behaviour-neutral by construction and checked by the
   self-tests and the state hash; the seams need a line-count-neutral form
   first (group g found none; the `Callees` struct could go to the header
   with its aliases, which loses lines, so a `low32-site` row where the gate
   asks). Or **(b) keep the reader with its state**: the reader functions
   named above stay in their present source, which splits their units
   (`Sprite_Draw` away from tu_592f00, `LoadDatFile` from tu_44f770, nine
   `Field_*`/`AreaMap_*` from tu_517200, six `Kind2_*` from tu_5722d0, three
   `MoveScript_*` from tu_576b50, and so on: about 45 functions out of 14
   units), against the sheet's rule, and leaves the exe's own files holding
   game functions for good. The recommendation is (a): it is what item 14
   already did, the i686 change is measured and named, and the layout stays
   Capcom's.
   **Answered 2026-11-09: "I agree with the recommendation."** Group h promotes
   the 25 (brief `slb1108\briefs\h.md`): the class-2/3 ones under the
   existing classes, the folds and the inlined functions under two new
   classes `i686-fold` and `i686-inline` (both widths, named for the width
   whose gate was exact until them; 7a gets their paragraph from h's first
   cases), the five seams with their `Callees` struct and aliases moved to the
   header and a `low32-site` row where the x86_64 gate asks. Anything that
   differs outside those classes is reverted and comes back here.
   **As run (group h, 2026-11-09, 18 commits, `slb1108\reports\h.md`): all
   25 promoted, nothing left blocked.** Measured classes against g's sorting:
   win_main's two, msg_pool, map_layers, sound `g_restore_skip` fold at both
   widths; gfx_clut, field_frame, sprite_draw's columns/tails/live fold on
   x86_64 only (the self-test that alone stores them is not built there);
   rest_2d and `g_canvas` no difference at all; kind2_object, object_kinds
   and title_states seams read as references only (class 2; their pointers
   were already called through on x86_64), field_blocked's struct had been
   split into 12 globals on i686, move_script's seam changes x86_64 only.
   The five functions: PoseLogOn and Capture had been inlined; ResumeSkip,
   WalkOverlay and DatLog had bodies and were called by the internal
   register convention (7a: `i686-convention`, a class of its own by the
   owner's call of 2026-11-09). The seams moved their
   `Callees` struct and aliases to `<stem>_callees.h` headers: field_blocked
   677 -> 656 lines, kind2_object 610 -> 593, object_kinds 1014 -> 986,
   move_script 890 -> 860, title_states 934 -> 903; one `low32-site` row
   (title_states `StubTaskCreate`, line 541 -> 510). 189 exception rows (88
   `data-layout`, 57 `i686-fold`, 25 `i686-inline`, 18 `x64-indirect`, 1
   `low32-site`), file-local names keyed `NAME@<file>.obj`; 12 rows the gate
   read as unused pruned, older rows re-classed where a fold or an inline
   now covers them (`Was:` keeps the old reason). With `move_script::g`
   external the mover read move_cmds' own `g` as ambiguous: move_cmds'
   13 uses qualified, and the coordinator renamed the promoted one
   `gMoveScript` (4cc947cd; 19 sources say `using namespace move_script`,
   five hold their own `g`). Both self-test suites clean; the state-hash A/B
   was not run (its runs need the foreground and the main checkout's
   reference pairs). **The proof, run later that morning with the owner
   away** (`slb1108\ab\REPORT.md`): the tip build on the exe host, the
   ten routes against the `orig4` pairs. Seven routes read the accepted
   proof's page set (2026-10-29) or that set plus the documented between-runs
   noise (VRAM shadow, the sound page, `0x937000`, the display pair at one
   tick); field_menu's first run had the display pair from tick 1110 and its
   re-run the accepted eight exactly; shop shows three pages no past proof
   had (`0x66C000`, `0x7E1000`, `0x7C9000`, ticks 2714..2757: a mode
   transition one frame apart and `ItemUse_RepeatTimer` 7 against 0, read
   from raw dumps), deterministic over three runs - and **main 7f215457's own
   build shows the same three at the same ticks**: ours against that
   baseline differs only in sound / VRAM noise on shop and is identical on
   all 1409 ticks of field_menu. The shift is main's, between b7bd1d29 and
   7f215457 (PRs 170..213), for a bisect on the shop route; not this round's.
   The first i686 code change of the round has its played routes. Not
   promoted, for the mover never reports them: the `=` rows WalkDatFile,
   g_desert_directions, g_reading_row(_any), Draw, LiveDraw.
17. **The sparkle macro family** (magic_s16.cpp): `MS16_SPARKLES` is invoked
   four times and defines 40 functions, ten per spell, which the mover can
   move only together with the macro to one file; the table sends them to
   `magic/magic_072.cpp`, `magic_073.cpp`, `magic_074.cpp` and
   `magic/sparkle.cpp` (Magic071's), as the PlayStation had four overlays each
   with its own copy. Either the four units join into one file (three rows in
   `analysis/tu_joins.tsv`; `magic/sparkle.cpp` is the name the census already
   gave the first) or the macro is written out as four copies (a body edit of
   some 400 lines, a `low32-site` row for every `Low32()` call in them). The
   recommendation is the join: the PC port's source has one copy, and the
   file says so.
   **Answered 2026-11-09: "I agree with the recommendation." As run** (1d069611):
   three rows in `analysis/tu_joins.tsv` (`0x4B8A90`+`0x4BA460`, `+0x4BAF90`,
   `+0x4BBD60`), the census regenerated: 659 units, 609 proposed files, 88
   join rows; the mover's check no longer refuses the family. The larger file
   exposed nine ordinary lines - five helper clashes (magic_s16's `Cur`,
   `Scr`, `PutFloat`, `Sway`, `RayShade` differ from battle_items') and four
   ambiguities (`Long`, `SetLong`, `SetWord`, `Word` between battle_items and
   magic_fx_reached, named by the macro body) - group k's, by the item 13
   rename rule and the item 11 qualification (`slb1108\briefs\k.md`).
   **Group k as run** (3 commits, `slb1108\reports\k.md`): battle_items'
   `Cur` -> `CurBattleItems` (36 uses against magic_s16's 39); magic_s16's
   `Scr`, `PutFloat`, `Sway`, `RayShade` -> `...MagicS16` (the fewer uses,
   or tied and calling `Scr`); the four names were not in the macro body
   but in 13 file-local functions (52 uses), written `move_script::X` -
   what the file's `using move_script::X;` lines already meant. Line counts
   kept, both gates exactly the unchanged tree's, no line names
   `magic/sparkle.cpp` any more.

### 7c. Open after stage B (2026-11-09), the owner's, before stage C launches

1. **C1, the seams' home.** A group's `Callees g = kOriginals;` (73 of them)
   moves into the new file holding the group's lowest-pc function (the
   staging's recommendation, section 5), or into a `src/game/seams/` folder
   of 73 files that are not units. Either way `<stem>_callees.h` keeps
   declaring it until stage E.
2. **C2, the fuzz files.** Moved whole beside their code
   (`<folder>/<stem>_fuzz.cpp`, the recommendation) or split per new file,
   which needs a registry that assembles each group's table from pieces (an
   IDEAS item if deferred).
3. **The shared infrastructure headers** (`records.h`, `record_views.h`,
   `move_script_bytes.h`, the harness headers): stay flat this round (the
   recommendation) or get a folder.
4. **Carried from stage B:** `-fno-auto-import` (B3's measurement: every
   `refptr` row would go; a new baseline and a check of the DLL's data
   imports); the 32 x86_64 and 2 i686 `inline` rows B3 flagged as register
   allocation only.

**Answered by the owner on 2026-11-09**, before stage C began:

1. **C1: the lowest-pc file.** A retired shell's seam goes into the new file
   that holds its group's lowest function.
2. **C2: whole.** A fuzz file moves whole beside its code; the split per new
   file is an IDEAS item.
3. **The shared headers stay flat** this round.
4. **Both carried calls wait** for the cleanup round, after stage D
   ("Lets handle them in the cleanup round / Round D"): `-fno-auto-import`
   and the register-allocation `inline` rows.
5. **The remainders move whole and are dissolved later.** The census taken
   before the tool was written (section 5, "Stage C as run") found that only
   177 of the 336 flat group files are pure shells; the other 159 still hold
   code of ours (a divergence switch and its arming, a self-test written in
   the file, a whole module). The owner's call: stage C retires the 177 and
   moves each of the 159 unchanged into the folder most of its functions
   went to; homing each switch beside the function that reads it is the
   cleanup round's.

## 8. Ownership, merge order, numbering

| File or area | Owner |
|---|---|
| `tools/tu_census.py`, `analysis/tu_layout.tsv` | SL1 |
| `analysis/tu_psx.tsv`, the agreement column's input | SL2 |
| `tools/codegen_same.py` (the new mode), `tools/move_funcs.py`, `tools/cite_lookup.py`, the `tu_moves.tsv` format, the build's source-list shape | SL3 |
| each `.text` range's files | its stage B group |
| `docs/`, the fuzz table, `checks.yml` | stage C |
| `STATUS.md`, `HANDOFF.md`, the proof | the coordinator |

Merge order: SL1, SL2, SL3 (any order, no shared files), the coordinator's
join of SL2's column into the table, the owner's read (section 7), B1..B5 one
at a time with the gate after each, C, D, E. Every commit `git commit -s`. The
round branch `source-layout/round` off `main` at launch; one harness root
for the round under `C:\Users\kerok\bof3x-runs`. **Numbering:** no DIV or D
number is expected; if one is needed, check `main` at the time (on
`39d88ef9` the ledger ended at DIV-0204 and the defects at D405; stage D of
the 64-bit round took D406 and D407 on 2026-11-07).

## 9. Not in this round

Renaming functions or globals; changing any body; the image layout; the wide
image (I53); `src/render`, `src/input`, `src/hook`, `src/launcher`
beyond what a moved `_Inject()` line needs; the runtime's and the decoder's
ranges.

## 10. Not verified

- That MSVC6 emitted a unit's functions in source order with nothing between
  them (the usual behaviour without `/Gy`; with `/Gy` and `/OPT:REF` the
  linker may drop or reorder COMDATs). SL1 checks it against the PSX runs:
  if PC order breaks inside a PSX run in a way that is not a boundary, the
  assumption fails and the table's `placed` rows lose their basis.
- The COMMON-symbol rule for `.bss`.
- Which Rich record is the game's, and so the expected unit count.
- That moves leave every function's code the same: the 424 `static` /
  `inline` definitions are where it can fail, and SL3's dry run is the first
  measurement.
