# The exe-resident tables by build: the catalogue and the per-build address maps

**Status:** STABLE (2026-10-08, cloud session; unified-data step 5,
[`unified-data-plan.md`](unified-data-plan.md) sections 5 and 8, steps 1-2
done. Measured against `BOF3.exe` and all seven held disc builds: the JP, US,
FR, DE and Europe-English PSX discs and both PSP discs. The JP disc arrived
mid-session; section 6 records what it settled and the one correction it
forced, the song table's start.)

The evidence rule ([`README.md`](README.md)) holds throughout: every count
below is followed by the command that produced it, and every address in
[`tables.toml`](../tables.toml) and [`exe_maps/`](../exe_maps) carries the
way it was found. No table value appears here, in `tables.toml`, in the maps,
or in a commit message (rule 1). The outputs of `exe_twins.py survey` and
`tables.py dump` go to `analysis/` or the terminal.

## 0. What came out

1. **A per-build address map of the PC's whole `.data`**:
   [`exe_maps/<build>.tsv`](../exe_maps), one per held disc build. Each line
   says a range of `BOF3.exe`'s initialised data is the bytes of a file in that
   build (the boot EXE, an EMI section, or the PSP ELF), from an address on.
   The PSX maps place **518,246 to 519,286 bytes of the PC's 638,976 bytes of
   initialised `.data`** (81 %; JP the most), the PSP maps 521,204 and 521,217
   (section 3). Any PC address, a symbol or one of the 1,067 raw constants `src/` uses,
   is looked up there by address; nothing has to be named first. This is what
   step 8 (the importer writing `base/exe/`) reads.
2. **The catalogue**: [`tables.toml`](../tables.toml) has 29 tables (was 6):
   the six item and ability tables and 23 engine-wide content tables (shops,
   the level table, event battles, encounters, the battle rates, the field
   scripts' op lengths, directions and speeds, the sine table, the PC-only key
   defaults, and the PSX song table, which has no PC twin), with 121 fields,
   every one with a tier and a citation. **204 `[[table.psx]]` rows** across
   seven builds, 192 of them `evidence`. The other 570-odd of the survey's 603 candidates - area-,
   spell- and scene-local tables `src/` also reads by address - are located
   through the maps, not catalogued one by one (section 2.3 says why).
3. **Tools**: [`tools/exe_twins.py`](../tools/exe_twins.py) (new: the survey
   and the maps), [`tools/tables.py`](../tools/tables.py) (PSP discs,
   `locate`, the maps' check, `pc_twin`, `repeat`, `count_status`).
   `tables.py check` is clean and checks the maps too; CI runs it.
4. **Findings on the way** (section 4): a PSP-only rebalance of one
   character's level table, four PSP-JP key-item renames and an ability
   rename nobody had listed, the event-battle table's real length, the song
   table in every build, and two corrections to `psp-stallion.md`'s units.

## 1. Sources

| Build | Held as | Verified |
|---|---|---|
| `pc-zh` | `BOF3.exe`, `DAT/` | `verify_fixtures.py --exe`: OK; `--tree DAT`: all 742 files match |
| `psx-us` | `.bin` + `.cue` | `--tree`: all 887 files match |
| `psx-fr` | two-track `.bin` + `.cue` | `--tree`: all 889 files match |
| `psx-de` | two-track `.bin` + `.cue` | `--tree`: all 889 files match |
| `psp-jp`, `psp-eu` | `.iso` | `--tree`: all 1,846 / 1,837 files match |
| `psx-eu-en` | two-track `.bin` + `.cue` | **no manifest yet** (fixtures.toml has it as `known`, not held): `--tree` names `psx-de` the closest, 607 of 889 files equal. Track 1's sha256 `1072fb1f…cf3469`, track 2's `ce5509fa…c77` (byte-identical to the FR and DE audio tracks). Identified by its boot line, `SLES_013.04`. |
| `psx-jp` | `.bin` + `.cue` (uploaded mid-session) | `--tree`: all 887 files match |

The `psx-eu-en` row of `fixtures.toml` can now become `verified`:
`region_diff.py files <cue> --out fixtures/psx-eu-en.files.tsv` and the hashes
above (not done here: `fixtures.toml` is outside this step's files). **Done on
the importer's branch the same day**, with the same track hashes, and merged:
`psx-eu-en` is verified, `fixtures/psx-eu-en.files.tsv` its manifest.

## 2. Method

### 2.1 The survey: `tools/exe_twins.py survey`

```
python tools/exe_twins.py survey --game <dir with BOF3.exe> --disc <cue or iso> [--disc ...] --out analysis/exe_twins
```

- **Candidates.** Every `symbols.toml` `[[data]]` entry in `BOF3.exe`'s
  initialised data (`0x5C4000..0x676000`) that `src/` names, whose bytes over
  its size (its `count` x its `ctype`, else up to the next symbol) are not all
  zero and not all pointers into the image. Those two kinds are runtime state
  and dispatch tables, which become our code, not a disc's data.
- **Sources** per build: the boot EXE (PSX, by `SYSTEM.CNF`) or the ELF's
  first program header (PSP, `PSP_GAME/SYSDIR/BOOT.BIN`, link-time offsets),
  and every EMI section of type 0 bound for main RAM (on the PSP with bit 31
  restored, as `region_diff.nd` does). About 41 MB a PSX disc, 43 MB a PSP
  disc. Art (type 1, 3), audio and video are not searched.
- **Runs.** A 16-byte key every 16 bytes of the PC's `.data` (no pointer word
  in it, at least four distinct bytes) is searched with Aho-Corasick
  (`pip install pyahocorasick`); a key is a seed when its hits fall at no more
  than eight distinct addresses (an overlay copied into many files - the
  battle engine is in `BATTLE.EMI` and every `BOSS` file at one address -
  counts once, extended in its first file: boot, `GAME.EMI`, `BATTLE.EMI`,
  then by name). Each seed is extended both ways while the bytes agree; a PC
  word that points into the PC image is a wildcard (the other build's pointer
  is its own). `.rdata` is not surveyed: it is the compiler's constants and
  the import table, and an arithmetic sequence there matched a spell file by
  chance in the first pass.
- **Trimmed ends** (2026-11-06, section 2.4). A run's ends are cut back
  where only wildcards and chance hold them: from each end, a weak outer
  island (the plain bytes up to the next wildcard, shorter than a word or
  all zero) goes with the wildcard stretch beyond it when the other build's
  words under that stretch read as code from the outside in (a word scores
  +1 when it is neither a number below 2^24 nor an address where the build's
  sources load, -1 when it is such an address, 0 when a number; the stretch
  goes when a prefix scores above 0). Before, only wildcards at the very
  ends were cut, so one byte that agreed by chance before a PC pointer table
  laid over the other build's code kept the whole table in the run.
- **Pass 2**, for tables no run reaches: the table's wildcard-free head
  searched alone; where several places hold it equally, the place the nearest
  located neighbour in the PC's `.data` predicts (same file, same
  displacement), else the file both nearest neighbours are in, else the file
  the symbol's name names (`Area72_` to `AREA072.EMI`; the weakest, marked
  `name`). A neighbour-predicted place with no search hit counts only when the
  whole table agrees there.

### 2.2 The maps: `tools/exe_twins.py map`

```
python tools/exe_twins.py map analysis/exe_twins/*.json      # writes exe_maps/<build>.tsv
```

Every PC byte goes to the longest run holding it (on a PSP disc the ELF's
runs first: the copy the PSP's code reads), runs with one displacement merge
across gaps of at most 64 bytes, and pass 2's single-table places are added
where no segment holds them.

**Equal holders** (the tie-break, 2026-10-27,
[`install-gap-labels.md`](install-gap-labels.md) 9.2). Among runs of one
length the first by file rank wins (boot, `GAME.EMI`, `BATTLE.EMI`, then by
name). That choice is arbitrary when several area overlays hold a stretch
equally, and it used to cut a segment: area 178's run ends one byte before a
release difference, the 300 bytes after it are held at one address by six
area files, and the first by name (`AREA177.EMI`) took them, so the 64-byte
bridge, which works only inside one file and displacement, could not reach
the byte. The rule: when the byte's run would start a new segment, and the
segment just before it (inside the bridge's 64 bytes) is a place that holds
the same run equally, that segment continues in its own file and
displacement. "Holds equally" is one of two things the survey measured: a
file of the run's own copy group (the files holding its seed at the same
address; the survey compares each one's bytes over the run's whole span,
pointer words wild, and keeps the ones that agree as the run's `also`), or
another run with the same span, class and length (a copy at another
address). It never overrides the longest run or the PSP's ELF-first order;
it only replaces the name order between equals. Columns: `pc`, `pc_end`, `file`, `section`,
`addr`, `agree` (bytes compared equal), `copies`, `how` (`run`, `search`,
`neighbour`, `search+neighbour`, `neighbour-file`, `name`). `tables.py check`
validates each file: a known build, segments in order, inside the data, not
overlapping, `agree` no more than the span.

### 2.4 The run trim (2026-11-06)

**The fault.** `runs()` extends a seed both ways while the bytes agree, and a
PC pointer word agrees with anything. Where the PC holds a pointer table and
the other build holds code at that displacement, the extension walks across
the table and stops at the first plain byte that differs. The only trim cut
wildcards at the very ends, so one byte that agreed by chance before the
table (most often a zero) kept the table, and the code under it, in the run.
Measured against the public US decomposition's code/data split
(`config/**/splat.yaml`): `AREA030.EMI#4 @0x801E1987` kept 845 head bytes
over four PSX functions (844 wild, one chance byte); `BOSS055.EMI#16
@0x800C3497` 61 over `func_800C3284`'s tail; `MAGIC102.EMI#3 @0x801F0C7F` 21
over `BMagic_Effect`'s tail; a segment of `AREA170.EMI#13 @0x801F578D` was 80
wild bytes of 81.

**Rules measured and rejected** (US survey, scratch `D:\bof3x-runs\trim1106`):

- *Peel an outer island with fewer than N non-zero bytes* (N = 2, 4, 8). It
  fixes the four, but real tables start and end with such islands (a zero
  word, a short count, then a pointer): at N = 4, 36 table rows change place
  or length, `Char_ExpTable` among them, and the `AreaNN_Weights` rows lose
  64 of their 72 placed bytes - real non-zero values gone from the map.
- *N = 1 (all-zero islands) or shorter than a word*, on the PC's bytes
  alone. It still moves 30 of 92 runs that start on a function's delay-slot
  `nop` (`jr ra` before it) and are followed by a real pointer table, and
  cuts a real 800-byte pointer table at the boot EXE's `0x8017F971`. On the
  PC's side `MAGIC102`'s head (one zero byte, 20 wildcard bytes) and
  `AREA112.EMI`'s delay-slot edge (the same shape) are identical; only the
  other build's words under the wildcards tell code from a table.
- A typed wildcard everywhere (a PC pointer matches only a pointer or zero)
  was rejected before this: 6,614 of 16,113 wild words sit over non-pointer
  words inside real data. The trim reads the other build's words only at a
  run's two ends, and only where the island is weak.

**The rule** (`exe_twins.trim`, section 2.1). A strong island (a word or
longer with a non-zero byte) always stays, so the 16-byte seed, interior
pointer tables and every non-zero byte a whole word of agreement holds are
never cut. A run still never starts or ends on a wildcard.

**Effect on the US survey.** The four cases: `BOSS055` now starts at PSX
`0x800C34D4` (PC `0x64DCAC`), `MAGIC102` at `0x801F0C94` (PC `0x65B7B0`),
the `AREA170` segment is gone, and `AREA030`'s 2,721-byte segment is now 246
bytes from PC `0x660340` (its head and the pointer stretch after it are
wildcards only). `AREA000.EMI#13`'s two segments are unchanged, and none of
the 92 delay-slot runs moves. No table row of the survey changes verdict or
place on any build.

**Effect on the maps** (only the rule's effect applied to the committed
maps: today's survey mapped with the old and the new code, the difference
applied, as in `install-gap-labels.md` 9.2, because a full re-run also
brings the pass-2 drift HANDOFF names):

| Build | segments | removed | shortened or moved | bytes no longer placed (plain / non-zero plain) |
|---|---|---:|---:|---:|
| `psx-us` | 642 to 637 | 5 | 23 | 3,537 (5 / 2) |
| `psx-eu-en` | 641 to 635 | 6 | 24 | 3,566 (6 / 2) |
| `psx-fr` | 635 to 630 | 6 | 21 | 3,537 (5 / 2) |
| `psx-de` | 639 to 633 | 6 | 22 | 3,537 (5 / 2) |
| `psx-jp` | 613 to 608 | 6 | 23 | 3,557 (13 / 2) |
| `psp-eu` | 4,102 to 4,101 | 11 | 34 | 3,565 (17 / 0) |
| `psp-jp` | 4,096 to 4,095 | 10 | 32 | 3,556 (16 / 0) |

Almost every byte no longer placed is a PC pointer word, which the image
never takes from the map. Run segments with no non-zero plain byte: 18 to 14
(US); those left are 1- to 8-byte leftovers of the longest-run partition in
`segments`, zeros or pointer words over the disc's pointers.

**Effect on the disc-built image** (the recipe chain of
`install-gap-labels.md` 9.2 over the seven discs, against a control chain on
unchanged `main` that reproduced every committed image hash):

- The five PSX images are byte for byte unchanged.
- `psp-eu` and `psp-jp` change in 2 bytes each: the top byte of
  `0x5E08C4` (`Area07_Handlers`) and of `0x5EB748` (`Area25_Handlers`),
  number words the PC holds as zero there. Before, a junk tail of a
  `BOOT.BIN` segment placed a non-zero ELF byte (`placed_differ`); now the
  area's own EMI places the PC's value. Both words leave `exe-layout.tsv`'s
  `number` rows (372 to 370).
- No non-zero PC value is lost: `none_pc_nonzero` is unchanged on every
  build; `none_pc_zero` rises by 2 to 9 bytes a build (zeros now unplaced,
  zero in the image as before). `exe-places.tsv` refills most of what the
  map stopped placing (`placed_by_pointer` -280 a PSX build, +309 a PSP
  build), and the rebuild now reads 18 to 30 more pointer words exactly
  (`rebuild_refused` -1 a PSX build, -9 and -3 on the PSPs).
- `exe-imm.tsv`: the area 188 `immref` row at `0x654AF8` now reaches
  `0x654AFC`, the byte `AREA170`'s junk head held; `exe-gaps.tsv`: the
  `Music_LoadedTrack+0x1E30` `unread` row widens by 3 bytes on three builds.

Not a divergence: the PSP images move toward the PC's own bytes, by a tool
fix in what the map places, as 9.2's placement fix was recorded. A
PSP-built install built before this goes stale (`exe`) by its image hash.

### 2.3 The catalogue: `tools/tables.py locate`

```
python tools/tables.py locate --game <dir> --disc <cue or iso> [--disc ...]   # [[table.psx]] rows to review
```

A table with a name field is found by its numbers (the PC record's numeric
bytes with the name narrowed to the build's width, `[meta] name_len`), across
every source, allowing two records to differ and saying which; any other
table through the build's map, then read back from the disc and compared
byte for byte. The rows' `cite` is the comparison.

Why 29 tables and not 600: the brief asks for fields "as far as they are
read", which means reading each one's readers. That was done for the tables
every part of the game reads (the plan's "content tables"). The rest are
local to one area, one spell effect or one scene (`Area45_Cells`,
`BlizzardShard_Offsets`, `Scena10_Pickups`, ...), their element types are in
`symbols.toml`, their places are in the maps, and the importer needs the
places, not the fields. Each can be promoted to a `[[table]]` when someone
reads it.

## 3. Counts

**The candidate set** (`python - <<EOF` over `symbols.toml` and `src/`, the
same selection `exe_twins.candidates` makes):

| | Count |
|---|---:|
| `symbols.toml` `[[data]]` entries | 2,691 |
| in the PC's initialised `.rdata` / `.data` | 2,372 |
| named in `src/` (a word match over `*.cpp`, `*.h`) | 2,058 |
| survey candidates (not zero, not pointers only) | **603** |
| raw `.data` addresses in `src/` code that start no symbol | 1,067 (837 named by a `k...` constant) |

**The survey** (`exe_twins.py survey`, all six discs in one run, 2026-10-08;
`whole` = the table's size or extent equal at one place; `-multi` = equal at
several and not resolved; `inside` = a run starts inside it, its head
differs):

| Build | whole | part | whole-multi | part-multi | inside | none |
|---|---:|---:|---:|---:|---:|---:|
| `psx-jp` | 470 | 17 | 54 | 1 | 25 | 36 |
| `psx-us` | 469 | 18 | 53 | 1 | 25 | 37 |
| `psx-fr` | 470 | 18 | 53 | 1 | 25 | 36 |
| `psx-de` | 468 | 17 | 56 | 1 | 25 | 36 |
| `psx-eu-en` | 469 | 18 | 53 | 1 | 25 | 37 |
| `psp-jp` | 423 | 15 | 104 | 3 | 23 | 35 |
| `psp-eu` | 422 | 15 | 105 | 3 | 24 | 34 |

The PSP's extra `-multi` are the ELF's copy and the EMI's copy of the same
table at two addresses, both real; the map takes the ELF's.

**The maps** (`exe_twins.py map`; `agree` summed):

| Build | segments | `.data` bytes placed | segments by `run` | raw `src/` constants inside a segment |
|---|---:|---:|---:|---:|
| `psx-jp` | 613 | 519,286 | 529 | 586 |
| `psx-us` | 649 | 518,452 | 568 | 576 of 1,067 |
| `psx-fr` | 642 | 518,246 | 560 | 573 |
| `psx-de` | 646 | 518,299 | 563 | 572 |
| `psx-eu-en` | 648 | 518,532 | 567 | 580 |
| `psp-jp` | 4,096 | 521,204 | 4,049 | 599 |
| `psp-eu` | 4,102 | 521,217 | 4,055 | 596 |

Where the bytes are on a PSX disc (US, `agree` summed by the file's first
path component): the five `WORLD0n` directories' area overlays 462,357;
`ETC` (mostly `GAME.EMI` section 0: the shops, menus and tables) 22,093; the
boot EXE 12,915; `BATTLE` 10,227; `BMAGIC` 4,658; `SCENARIO` 4,509; `BOSS`
1,693. On the PSP the ELF holds 433,981 (EU) and 434,334 (JP) of them: its native compile carries every area's data
in `.data`, where the PSX loads it per area. The PSP map is in many more,
shorter segments because that compile lays its `.data` out in a different
order.

What is not placed (the other 19 %): the pointer tables (wildcards seed
nothing), the PC's Chinese text and formats, the port's own data (DirectX,
the CRT, the config, the file names, the pause lines, the keys), the tables
the port re-laid (section 5), and four- to eight-byte tables too common to
place.

## 4. Results

### 4.1 The catalogue's rows

The table below is `tables.py list` condensed; `(h)` marks a `hypothesis`
row, every other row is `evidence`. `GAME.EMI#0` is `ETC/GAME.EMI` section 0;
`BOOT.BIN` addresses are the ELF's link-time offsets.

| table | `psx-jp` | `psx-us` | `psx-fr` | `psx-de` / `psx-eu-en` | `psp-jp` | `psp-eu` |
|---|---|---|---|---|---|---|
| `consumables` .. `abilities` (6) | GAME.EMI#0 | GAME.EMI#0 | GAME.EMI#0 | GAME.EMI#0 | BOOT.BIN, and GAME.EMI#0 at the JP address | BOOT.BIN |
| `shop_records`, `exp_table`, `event_battles`, `encounter_slot_chance`, `encounter_areas` | GAME.EMI#0 | GAME.EMI#0 | GAME.EMI#0 | GAME.EMI#0 | BOOT.BIN | BOOT.BIN |
| `damage_variance`, `holy_affinity` | BATTLE.EMI#3 | BATTLE.EMI#3 | BATTLE.EMI#3 | BATTLE.EMI#3 | BOOT.BIN | BOOT.BIN |
| `status_resist`, `psi_affinity`, `status_resist_20`, `hp_damage_variance` | BATTLE.EMI#15 | BATTLE.EMI#15 | BATTLE.EMI#15 | BATTLE.EMI#15 | BOOT.BIN (`hp_damage_variance`: BATTLE.EMI#15) | the same |
| `steal_rates`, `skill_steal_rates` | MAGIC065 / MAGIC216 #0 (h) | the same (h) | (h) | (h) | the EMIs and two ELF copies (h) | (h) |
| `area_descriptors`, `move_speeds`, `sprite_key_adjust` | BOOT | BOOT | BOOT | BOOT | BOOT.BIN | BOOT.BIN |
| `direction_steps`, `sin_table` | BOOT | BOOT | BOOT | BOOT | BOOT.BIN / not found | BOOT.BIN / not found |
| `move_op_lengths`, `event_op_lengths`, `direction_angles` | GAME.EMI#0 | GAME.EMI#0 | GAME.EMI#0 | GAME.EMI#0 | BOOT.BIN | BOOT.BIN |
| `songs` (no PC twin) | BOOT | BOOT | BOOT | BOOT | BOOT.BIN | BOOT.BIN |
| `key_defaults` (PC only) | - | - | - | - | - | - |

Counts by build and tier (`tables.toml` loaded and counted): `psx-jp` 26
evidence and 2 hypothesis; `psx-us`, `-fr`, `-de`, `-eu-en` 26 and 2 each;
`psp-jp` 31 and 4; `psp-eu` 25 and 4. The hypotheses are the steal tables
(which of two equal spell-file copies is the PC's) and, on the PSP, their
two ELF copies.

- **`psx-de` and `psx-eu-en` share every address** in the catalogue; `psx-fr`
  is 4 bytes later in `GAME.EMI` and at the same places in the boot EXE and
  `BATTLE.EMI`. The PAL builds' layouts are one build's, the text aside.
- **The JP item tables' file is settled**: `GAME.EMI` section 0, not the boot
  EXE (`tables.py locate` on the JP disc: numbers equal in every record at
  the addresses `symbols.toml` records). The PSP-JP disc's `GAME.EMI` holds
  the same bytes there: the item band is equal byte for byte.
- **Every numeric byte of the six item and ability tables is equal** on US,
  FR, DE, Europe-English and the PSP-EU ELF (`numbers equal in all N records`,
  the rows' cites), but consumable 87 on both PSP ELFs (section 4.4).
- The PSX's tables of the field engine are in `GAME.EMI` and the boot EXE,
  the battle's in `BATTLE.EMI`'s sections 3 and 15 (and the copies in every
  `BOSS` file), the steal rates in the two spell files that steal.

### 4.2 The item and ability tables on the PSP, against `psp-stallion.md`

- `psp-stallion.md` 3.2 and 5.1 give the PSP-EU ELF's tables at **file
  offsets** (`psp_stallion.py tables` searches the whole `BOOT.BIN`); the
  catalogue uses **link-time offsets** (`psp_elf.py`'s convention), 0x80
  less: the ELF's first program header starts 0x80 into the file (`psp_elf.py
  sections`: `.text` at offset 0x80). The accessories' `0x2E6ED8` there is
  `0x2E6E58` here.
- Its ability table frames a record as the eight parameter bytes then the
  next name (`0x801CA718` on the US disc); the catalogue frames it as the
  readers do, name first (`Ability_Records`, `0x801CA70C` on the US disc, 12
  earlier). So its "id 115" is `Ability_Records` id 116, and its renamed ids
  45, 46, 115, 217 are 46, 47, 116, 218 here - measured: the PSP-EU ELF's
  names differ from the US disc's `GAME.EMI` at exactly 46, 47, 116 and 218.
  Which framing the AI rows' ability ids use was not re-read.
- **`psp-stallion.md` section 6's two open items, closed:** the PSP-JP ELF's
  accessory records equal the PC's numbers in all 52 (so the Holy Mantle's,
  21, is the PSX's on PSP-JP too); and **the PSP-JP ELF renames one ability**,
  `Ability_Records` id 116 - the same record the English PSP renames - and no
  other (its names against the JP disc's `GAME.EMI`).

### 4.3 The song table in every build

`bgm-comparison.md` 6.2 has the JP table at `0x80182830` in `SLPS_009.90`
(0xEF030 past its 0x800-byte header): 165 entries of `{u16 file id, u8 seq,
u8 sub}`, `seq` 0 throughout, `sub` 0..3. It has no PC twin to search by, so
it was found **by shape**: runs of words whose third byte is 0, fourth at most
3 and first half-word below 0x1000, in each boot EXE and ELF (a scratch
script over `exe_twins.sources`). Each build has two runs of 165 or more: one
of 215 words whose fourth byte is always 0 (another table), and one whose
fourth byte takes all of 0..3 - 167 words on the PSX discs, 166 on the PSP
ELFs.

**The JP disc set the start.** Its run begins at `0x8018282C`, one word
before the recorded table: the word before the table fits the shape by
chance, on every build. The first pass, made before the JP disc arrived, took
each run's first word as the table's and was one entry early everywhere;
shifted by one, the US table equals JP's in all 165 file ids and all 165
`sub` bytes. **The 660 bytes hash the same in all seven builds** (sha256,
truncated `214b1ad0ddb8`): JP `0x80182830`, US `0x80181EB8`, FR / DE /
Europe-English `0x80182384`, PSP-JP `0x2E580C`, PSP-EU `0x2E5024`. The
Western discs' file ids equal the JP disc's, so the BGM files keep their ids
across builds.

### 4.4 Content differences the survey turned up

None of these is in [`region-diff.md`](region-diff.md)'s rows, because that
diff compares EMI sections and the PSP's changes here are in its ELF.

- **(Step 8, 2026-10-08.)** The JP disc's `AREA026` section 13 differs from
  the PC, the US disc and PSP-JP in 21 bytes (PC `0x5EB38D..0x5EB3B4`), a
  shift; [`exe-import.md`](exe-import.md) section 3.

- **The PSP rebalanced one character's level table.** `exp_table` is equal
  in all 5,544 bytes on every PSX build held (and in PSP-JP's `GAME.EMI`
  copy); both PSP ELFs differ from it in 249 bytes, all in roster index 6's
  99 rows, in the EXP and the stat-gain bytes (`+0..+5`), not in the learnt
  abilities (`+6`, `+7`). The two PSP ELFs' copies are equal to each other in
  all 5,544 bytes. A lead for I32's list.
- **Consumable 87** differs on the PSP-JP ELF as on the PSP-EU ELF
  (`psp-stallion.md` 3.2 had it for EU only): a PSP change, not an English
  one. Against the JP disc it is the only numeric difference in the six
  item and ability tables.
- **PSP-JP renames key items 2, 5, 7 and 9** and ability 116 against the JP
  disc (section 4.2); weapons, armour, accessories and consumables keep their
  names.
- **`EventBattle_Records` is 56 records**, not the 97 to the next symbol:
  records 0..55 are equal on every PSX build, JP included, and none after
  them is. The
  catalogue's count is 56 (`count_status` hypothesis).
- **`EventScript_OpLengths` entry 15** (never used) differs on the JP disc
  only: entries 0..14 equal the PC's there, and US, both PSP ELFs and the PC
  agree with each other in entry 15 too.
- **`Battle_DamageVarianceTable` is not "u16 on the PSX"** (its
  `symbols.toml` note): the JP and US `BATTLE.EMI` hold the same 32 bytes as
  the PC's eight u32s.
- `Sprite_KeyAdjust` is 16 bytes to the next named data, not `0x300`; the
  `0x300` is the reach of an unbounded byte index times 3. All 16 equal on
  every build.

## 5. What was not found, and why

From the survey's `none` and `inside` rows on `psx-us` (62):

- **The port's own data** (no disc has it): `Imp_GetTickCount` and the import
  table, `DInput_*`, `Cfg_Fullscreen`, `Cfg_RenderMode`, `Cursor_Hidden`,
  `Gfx_ScreenRect`, `D3d_AlphaOpCache`, `Gpu_OtTerminator`, `Task_StackTop`,
  `Key_TableDefault`, `Music_LoadedTrack` (the MP3 player's).
- **Language**: the six name tables by bytes (found by numbers instead,
  section 4.1); `Menu_Verbs`; the Chinese message formats and choice lists
  (`Area08_MessageFormat`, `Area13_ChoiceMessages`, `Area21_Messages`,
  `Area130_ChoiceMessages`, ...); `Scena17_RollLines` (the credits).
- **Re-laid by the port**: the world maps' plate drift tables
  (`Area16_DriftUV`, `Area45_DriftUV`, ... nine) - the PC's plate pages are
  re-packed (DIV-0055's territory); `Area104_PlateAnims`;
  `Gte_IdentityRotation` (the PC's GTE shim).
- **Widened**: `Char_DefaultRecords`, the eight new-game character records,
  whose name is 9 bytes on the PC and 5 on the discs (`symbols.toml`: equal
  past the name, four bytes earlier). Needs a name-aware find like the item
  tables'; the importer's transform is the save converter's widening.
- **`WorldMap_Records`** (head differs), `Area0_Descriptor`,
  `Area26_EffectKinds`, `Area121_BandHeights`: pointer-led, a run begins
  inside them.
- **Too small to place**: twenty four- to eight-byte tables
  (`Area15_PosesA`, `SnapWave_FacingPhase`, `Scena04_Quake`, ...), equal in
  too many places, with no located neighbour to choose by.
- `sin_table` on the PSP: the PSP's native code does not use the PSX
  library's table (not found in its ELF or EMIs).

## 6. What the JP disc settled, and what is still owed

The JP disc (uploaded mid-session, `verify_fixtures.py --tree`: all 887
files match) was run as below; `exe_maps/psx-jp.tsv` is its map.

```
python tools/exe_twins.py survey --game <dir> --disc <JP cue> --out analysis/exe_twins
python tools/exe_twins.py map analysis/exe_twins/psx-jp.json
python tools/tables.py locate --game <dir> --disc <JP cue>
```

- **Every `psx-jp` address the first pass took from the PSP-JP disc's EMI
  copies was right**: the nine `hypothesis` rows (`shop_records`,
  `exp_table`, `event_battles`, the two encounter tables,
  `status_resist_20`, `hp_damage_variance`, the steal tables) are at exactly
  those addresses on the JP disc, the bytes equal. The seven became
  `evidence`; the steal tables stay `hypothesis` for their copy choice
  alone. `direction_steps` and `sin_table` have JP rows now.
- **One correction**: the song table's start on the Western and PSP builds
  (section 4.3), now `evidence` in all seven.
- The findings that used PSP-JP's `GAME.EMI` as a stand-in for the JP disc
  (section 4.4) were re-run against the JP disc and hold.

Still owed:

1. **Names for the raw constants.** 1,067 `.data` addresses in `src/` start
   no symbol; 576 of them are inside a US map segment already. They need
   `symbols.toml` names only where a reader wants one; the importer does not.
2. ~~**The pointer tables**~~ - answered by step 8 ([`exe-import.md`](exe-import.md)
   section 5): not copied, left unfilled, listed in `recipes/exe-pointers.tsv`
   (19,311 words in 3,134 runs; 6,071 pointer-shaped words every disc holds
   equal are numbers); the data pointers are 93 % rebuildable from a PSX disc
   by the map run backwards, the code pointers are the engine's.
3. `Char_DefaultRecords` by a five-byte name (seen again in step 8's
   differing bytes: copied at the disc's width, 51-56 bytes off per build); the twenty small tables by the
   owning function's PSX twin (the catalogue's labels) rather than by bytes;
   which of the two steal-spell copies each PC table came from.

## 7. For the other files (not changed here)

- `docs/unified-data-plan.md` section 5 steps 1-2 and section 8 step 5: done;
  section 1's "every exe-resident table's address on each SKU" open item:
  answered for all seven held builds.
- `docs/bgm-comparison.md` 6.2: the song table is in every build, identical
  (section 4.3); its "file offset 0xEF030" is past the 0x800-byte header
  (0xEF830 in the file).
- `docs/psp-stallion.md`: its ELF addresses are file offsets (+0x80 on this
  catalogue's), its ability ids are this catalogue's minus one, and its
  section 6's two items are closed (section 4.2).
- `docs/region-diff.md` / I32: the PSP ELF's level-table rebalance and the
  PSP-JP renames (section 4.4).
- ~~`fixtures.toml`: `psx-eu-en` can be verified (section 1).~~ Done at the merge.
- **`symbols.toml` quotes table values** in the evidence strings of about 25
  `[[data]]` entries (a regex for six or more numbers in a row, function
  address lists excluded): `Battle_DamageVarianceTable`,
  `Battle_HolyAffinityTable`, `Pilfer_RateTable`, `Encounter_SlotChance`,
  `Field_MoveSpeeds`, `EventScript_OpLengths`, `Sprite_DirectionAngles`,
  `Clut_Sixteens` / `_PerRow` / `_Stride`, `Gte_IdentityRotation`,
  `Sparkle_CountByKind` / `_DelayByKind`, `FieldMenu_TitleIds` / `_IconIds`,
  `WorldMap_Records`, `WorldMap33_PlateAnims` / `_PlaceMessages`,
  `Area29_Weights`, `EffectKind06_Anims`, `Field_EventCells`,
  `Field_BlockingCells`, `MapCell_UprightCounts` / `_UprightHeights`,
  `BattleObj_StateTable`; and `Field_EncounterAreas`' pairs, which the regex
  misses. Rule 1 says these go; the owner's call, since the strings are
  older than this step. **Reworded 2026-10-08** at the owner's word, the
  tree only (`owner-review.md`, "Decisions the measurements raised").
