# The player's sources: identify, list, set up - the launcher's contract

**Status:** STABLE (2026-10-15, branch `install/importer-side`, merged with the Sources page as PR #65 the same day: the
importer half built and run on every kind of source held; the launcher's
Sources page is being written against it on another branch; **nothing here
played** - the installs it makes are the disc-only / PSP-only / PC installs
the earlier rounds measured)

The streamlined install the owner asked for on 2026-10-15: the launcher gets
a **Sources** page; the player picks a path, it is checked against the known
releases, the first source creates the install and later ones are added to
the list, and the install is rebuilt from the list. A release zip carries a
bundled Python so the player installs nothing
([`releases/README.md`](releases/README.md)). This document is the importer's
half: the commands the launcher runs, the folder they write, how a source is
identified, and what was measured.

The owner's decisions (2026-10-15): bundle python.org's embeddable Python now
and port the importer to C++ later (IDEAS I40); one home folder beside the
launcher; ffmpeg is the player's (on `PATH`, or a located `ffmpeg.exe`), with
a link to <https://ffmpeg.org/download.html#build-windows>.

## 1. Where it lives

| File | What |
|---|---|
| `tools/player_sources.py` | `identify` for the launcher, `sources.toml`, `setup` |
| `tools/importer.py` | the commands' argument parsing (`identify --json`, `sources`, `setup`); `build` and `install` do the work, unchanged |
| `tools/bof3x_home.py` | the one home resolver for the tools (section 2) |
| `tools/make_release.py` | the release zip (section 5) |

## 2. The home folder

```
<home>\bof3x-launcher.exe  bof3x.dll  bof3x.exe  music-names.tsv  bof3x.ini
<home>\runtime\python\python.exe       the bundled interpreter
<home>\runtime\tools\importer.py       and the 24 other scripts it reaches
<home>\runtime\fixtures.toml, fixtures\, recipes\, symbols.toml, tables.toml, exe_maps\
<home>\sources.toml                     the player's sources, in the build's order
<home>\cache\                           the data cache (importer.py build)
<home>\game\                            the game folder the launcher starts
<home>\setup.log                        the last setup's own lines
```

`bof3x_home.home()` is `BOF3X_HOME` when set, else the release layout (the
script in `<home>\runtime\tools\`, so home is two folders up), else `None` -
a repository checkout, where every tool keeps the default it had (`build\`,
`bof3\`, `CDImage\`, `~\abc`); a flag or an older variable still wins.
`importer.py`'s `ROOT` (the folder above `tools\`) is `runtime\` in a release,
which is why the release copies the data the tools read there: no code path
changes between a checkout and a release. `input_run.py`, `attract_run.py`
(`--game`, `--launcher`) and `abc_run.py` (`--build`) take their repo-path
defaults through it; in a checkout they resolve to exactly the old paths.

## 3. `sources.toml` and the order

```toml
[[source]]
path = "C:\\Games\\BOF3"
build = "pc-zh"
kind = "pc-folder"
label = "PC, the 2001 Chinese release"
added = "2026-10-15T10:00:27"
```

Written only by `sources add` / `remove`. **The importer orders it by role**:
the PC game first (its chunks are the recipe's target, and a language layer
is built against its `DAT\` and `BOF3.exe`), PlayStation discs next, PSP discs
last (a PSP disc fills only what the others leave, as `resolve_preset` already
rules); within a role, the order added - so the first PlayStation disc added
is a disc-only install's base (its `base/exe/`, its stand-ins). One source per
build: a second copy of the same release is refused.

## 4. The contract (what the launcher runs)

The launcher runs `<home>\runtime\python\python.exe <home>\runtime\tools\importer.py ...`
with `PYTHONUTF8=1`, `PYTHONIOENCODING=utf-8`, and `BOF3X_FFMPEG` when the
player located `ffmpeg.exe`; it reads stdout and stderr merged. In these modes
stdout is UTF-8 and carries only the lines below; anything else (a Python
warning on stderr) is shown in a log box.

| Command | Output | Exit |
|---|---|---|
| `identify --json PATH...` | one JSON object a line per path | 0 all usable, 1 otherwise |
| `sources --home H list --json` | one identify-shaped object a line, in list order; `ok` false and a `problem` when the path is gone | 0 |
| `sources --home H add PATH --json` | one identify-shaped object (the stored, absolute path when added); for a folder that is not the PC game's, a line `Found N possible sources in PATH...`, an object for each, and `Added A of the N found.` | 0 added (any, for a folder), 1 refused |
| `sources --home H remove PATH` | `removed: PATH` or `not in the list: PATH` | 0 / 1 |
| `setup --home H --json-progress [--permille] [--ffmpeg EXE] [--second-rows]` (`--second-rows` since 2026-12-14: also the second-language reading-row layers, [`reading-row-second.md`](reading-row-second.md) 5; the Sources page's box, `second_rows=`) | `progress <done> <total> <text>` lines (with `--permille`, `progress <done> <total> <permille> <text>`), then `done game=<path> cache=<path>`, or `error <sentence>` | 0 / 1 |

The object: `{"path", "ok", "build", "kind", "label", "problem"}` - `build` a
`fixtures.toml` id or null, `kind` one of `pc-exe`, `pc-folder`, `psx`, `psp`
or null, `label` short text ("PlayStation, USA"), `problem` null or one
sentence for the player. Without `--json`, `identify` prints what it always
printed. `identify --home H` (optional) unpacks a `.zip` under
`H\cache\tmp`, else under `BOF3X_HOME`'s, else the system's temp.

`add` of a `BOF3.exe` adds the folder that holds it when that folder is a
complete PC game (a file dialog's natural pick), and refuses otherwise.

**`add` of a folder of disc images** (the owner, 2026-10-15; the Sources
page's Folder... button takes either). A folder with neither `BOF3.exe` nor
`DAT\` in it, and not itself a `DAT` folder, is searched - it and the four
folders below it - for `.cue`, `.iso` and `.zip` files, a `.bin` with no
`.cue` beside it (a `.cue` names its own tracks), and PC game folders (added
whole, not searched inside); the install's own `game\`, `cache\` and
`runtime\` are left out. Each is identified as above, then added in a fixed
order - the PC game, then the PlayStation discs USA, Japan, Europe
(English), France, Germany, then the PSP's Europe, Japan
(`SCAN_ORDER`, `player_sources.py`) - so that with no PlayStation source yet
the USA disc becomes a disc-only install's base (section 3); a base already
listed stays. A second copy of a release (a `.zip` beside its `.cue`) is
refused as a duplicate, as for a single `add`, and everything refused says
why on its own line. Nothing in the folder is changed.

`setup` reruns several `progress` lines with the same `<done>` while the
cache builds (each language layer, the movie's conversion) and warnings as
`progress` lines that do not advance (a long path; no ffmpeg, naming the
link). Every line is flushed.

**Progress inside a step (2026-12-14, the Android install round, unit
I1-m).** Before, the first step of a disc's setup held one line for 98 % of
the time: 67 to 114 s with no line. Now each long part of a step says how
far it is, in lines of the same form:

    progress <done> <total> <step's short text>: <part>, <N> %
    progress 1 3 Building the data cache: the sound, 45 %
    progress 1 3 Building the data cache: language layer en-US, 12 %
    progress 2 3 Laying out the game folder: 80 %

- `<done>` and `<total>` are the step's, as in the step's own line before
  it; the short text is the step's line without its detail ("Building the
  data cache", "Laying out the game folder", "Unpacking the .zip",
  "Building the mods", "Building the second-language rows"). `<part>` is
  one of: checking the sources, the game files, the sound, the music, the
  executable's tables, language layer `<tag>`, a mod's name; with none
  (`<text>: <N> %`) for the lay-out, the unpacking and the second-language
  rows. `N` is that part's percent and never goes down.
- `N` comes from work done against a total known before the part starts:
  bytes hashed (checking the sources) or unpacked, containers written (the
  game files, the lay-out), sectors read and clips made (the sound), songs
  and banks (the music), modules read and stages ended (the executable's
  tables), containers read and the place in START.EMI searched (a language
  layer), files of each pair (the second-language rows), mods started and
  ended. The tools say it through `build_reuse.progress(part, done,
  total)` ([`install-staleness.md`](install-staleness.md) section 6);
  setup (`player_sources._Lines`) makes the lines. A part's report after a
  later part has reported is not said (a mod's build runs the language
  builder again).
- **When:** a line when a part starts; one when its percent changes, but
  not within 1 s of the last line; the same line again after 1.5 s while
  the part works; never two within 0.1 s. Only with `--json-progress`: the
  console has the build's own lines.
- **For a reader that does not know them nothing is new:** the lines are
  `progress` lines with the step's numbers. A launcher before unit I1-l
  showed each as it shows a step's line ("Step 1 of 3: Building the data
  cache: the sound, 45 %") and added each to the Sources page's log: about
  one line a second (section 6.3 counts them). What the launcher does with
  them now is below.

**`--permille`** (new; a reader that does not give it gets the lines above
unchanged): every `progress` line, a step's own too, carries a third
number after `<total>`: the part of the whole setup done, in thousandths,
0 to 1000, never lower than on the line before.

    progress 1 3 412 Building the data cache: language layer en-US, 12 %

It is the parts' percents weighted by their share of a first setup's time
on the desktop (`player_sources.PARTS`, from the times of section 6.3) in
the order the setup runs them. A part this setup runs without a weight (a
PC source's copy, a PSP disc's sound) does not move it, and a part taken
from the previous cache moves it at once; the `done` line means 1000. A
reader that gives `--permille` reads three numbers, then the text.

**What the launcher does with them (2026-12-15, the Android install
round, unit I1-l).** `src/launcher/ui/importer_progress.cpp` (declared in
`ui/tool_run.h`; the standard library only, so `tools/launcher_host`'s
`config_tests` link it):

- `ImporterSetupArgs` gives `setup --home H --json-progress --permille`.
  The importer is the release's own, beside the launcher (`FindRuntime`),
  so it takes the flag; an importer before I1-m refuses it (argparse) and
  the build stops - only a launcher run against an older source checkout
  meets that.
- `ImporterProgressLine(line, permille, &p)` reads the numbers by hand,
  digits each and a space after: with `permille` true a third number,
  0 to 1000, goes to `ImporterProgress::permille` and `what` is the text
  after it; a line with no third number (an older importer's) is read as
  two numbers and a text, `permille` -1. A third number over 1000, a
  sign, a word in place of a number, `total` 0 or one number alone is no
  progress line. With `permille` false the text is everything after the
  second number, a number at its start too ("12 files copied").
- `ImporterProgressStem` takes the ", N %" (after a part's words) or
  ": N %" (after the step's short text alone) off a text; any other text
  is itself. `ImporterLogPick::Take` gives a text's stem when it differs
  from the last stem it gave, else nothing.
- **The Sources page** (`page_sources.cpp`, the `kSetup` branch) draws its
  bar from `permille / 1000` (from `done / total` on a line without one),
  keeps its status "Step <done> of <total>: <what>", the part and its
  percent included ("Step 1 of 3: Building the data cache: the sound,
  24 %"), and adds to its log the stem `ImporterLogPick` gives: the step's
  lines as before and one line for each part, with no percent.
- **`--prepare`** (`prepare.cpp`) places the build's lines at `kChecked +
  (kBuilt - kChecked) * permille / 1000` (`... * done / total` without
  one) and says a line (and `setup.log` keeps it) only for the stem
  `ImporterLogPick` gives, its text the stem. A line not said still moves
  the place and the text of the next line said; the keep-alive after 60 s
  says the place then and the importer's last text, its percent included.
  The lines stay `progress <0..1> <text>`, never lower than the one before.

**Measured (2026-12-15, the desktop, the i686 build, the US PlayStation
`.cue` into new homes under `D:\bof3x-runs\i1\l\homes`).** The importer
alone (`setup --json-progress --permille`): 53 `progress` lines in the
build. The Sources page (`--check --script "open data; press Sources...;
...; set ##path=<cue>; press Add; rest 8; shot ...; report sources; ..."`):
its log took 12 of them - the step's five lines and the seven parts
(checking the sources, the game files, the sound, the music, the
executable's tables, language layer en-US, the lay-out) - and its reports
mid-build read "Step 1 of 3: Building the data cache: the game files,
37 %" at 95 of 1000, "... the sound, 24 %" at 343, "... the sound, 65 %"
at 548, "... language layer en-US, 0 %" at 870. `--prepare --copy=<cue>`:
18 lines in 56 s, exit 0, the build's at 0.050, 0.050, 0.067 (the game
files), 0.254 (the sound), 0.714 (the music), 0.748 and 0.850 (the
executable's tables), 0.850 and 0.935 (language layer en-US), 0.935 twice
(the lay-out), 0.970; again on the same home, `progress 1 Already built`
in 1.4 s. **Not seen:** the keep-alive's new text (no 60 s gap in these
builds), RecompLauncher's screen with the new places, the Android build's
page (the brief's: no device).

### 4.1 What is a source, and the answers

| Given | Identified by | Usable when |
|---|---|---|
| A folder with `BOF3.exe` and `DAT\` (`pc-folder`) | `BOF3.exe`'s sha256 and the `DAT\` tree's per-file manifest (`[A-Z0-9_]+\.DAT`, so our overlays beside it do not count) against `pc-zh` | both match; otherwise the sentence says which part does not (and how many of the 742 DAT files) |
| The PC CD as an `.iso` (`pc-disc`) | its `BOF3.EXE` by sha256 and its `DAT/` tree as a `pc-folder`'s, read from the image (section 4.2) | both match, the CD pressing's five files counting as matches |
| `BOF3.exe` (`pc-exe`) | whole-file sha256 | identify: matches; add: its folder is a complete `pc-folder` |
| A `.cue` / `.bin` (`psx`) | the ISO 9660 tree file by file against the five PSX manifests | the tree matches and the image is raw (2,352-byte sectors) |
| A PSP `.iso` (`psp`) | the tree against the two PSP manifests | the tree matches |
| A `.zip` of any of these | first, without unpacking: a member whose size and sha256 are a catalogued data track or PSP image; else the `.cue` and the data track it names (or the lone `.iso`/`.bin`, or the whole folder holding `BOF3.exe`) unpacked to the temp folder, identified, deleted | as above |
| A `.chd` (by extension or magic) of a PlayStation disc or a PSP disc | the image the CHD was made from, read by `tools/chd.py`, then as the `.bin` or the `.iso` is (section 4.3) | as that image; a CHD the reader does not take says why in one sentence |
| `.cso` / `.zso` (by extension or magic) | - | never yet: "not supported yet", convert back (IDEAS I41) |
| `.7z`, `.rar`, ... ; `.ecm`, `.pbp`, `.mdf`, `.nrg` ... | - | never: "only .zip archives are read" / "this image format is not read" |

### 4.3 A CHD (2026-12-14)

`tools/chd.py` reads a version 5 CHD as the image it was made from, and
`psx_disc.Disc` opens one as it opens a `.bin` or an `.iso`: a CD's first
track as raw 2,352-byte sectors (`chdman createcd`), or the `.iso`'s bytes
(`createdvd`, `createraw`). It is written from the format with the standard
library: the hunk map's Huffman code, the codecs `cdlz`, `cdzl`, `lzma`,
`zlib` and stored and repeated hunks, and the sync and P / Q parity that
`chdman` takes out of a data sector. A sector's parity is computed only when
a read reaches it, since an import reads a sector's 2,048 data bytes.

**Zstandard** (`zstd`, `cdzs`) is read by Python 3.14's own module or by the
`zstandard` package. The Windows release bundles that package for its Python
3.13 (the owner's call, 2026-12-14: `make_release.py` `WHEELS`, zstandard
0.24.0, BSD-3-Clause), and `requirements.txt` installs it on a Python before
3.14. With neither, a CHD packed with Zstandard is refused with a sentence.
**Measured in a staged release** (`make_release.py --stage`, the 32-bit
build, 2026-12-14): its own `runtime\python\python.exe` (3.13.16) imports
`zstandard` 0.24.0, passes `chd.py selftest`, gives the PSP Europe CHD the
`.iso`'s sha256, and identifies a PSP and a PlayStation CHD. **Refused, each with a
sentence:** versions before 5, a CHD that needs a parent, and a hunk packed
with FLAC (`cdfl`, which `chdman` uses for CD audio; no data track held has
one), `huff` or `avhu`.

**Measured on the desktop, 2026-12-14**, on the owner's CHDs of the seven held
disc releases (CPython 3.13.9 with `zstandard` 0.24.0):

| CHD | Hunks, by codec | The image's sha256 | Install from the CHD against the plain image |
|---|---|---|---|
| PlayStation, USA | track 1: `cdlz` 21,789, `cdzl` 1,752 | equal to the first 188,324 sectors of the held `.bin` (which holds the audio track after them) | 4,070 files, 4,060 the same |
| PlayStation, Japan | track 1: `cdlz` 21,733, `cdzl` 1,780 | equal to the first 188,102 sectors of the held `.bin` | 4,068 files, 4,060 the same |
| PlayStation, Europe | track 1: `cdlz` 21,789, `cdzl` 1,745 | equal to the held `(Track 1).bin` | 4,070 files, 4,061 the same |
| PlayStation, France | track 1: `cdlz` 21,742, `cdzl` 1,787 | equal to the held `(Track 1).bin` | 4,070 files, 4,061 the same |
| PlayStation, Germany | track 1: `cdlz` 21,807, `cdzl` 1,730 | equal to the held `(Track 1).bin` | 4,070 files, 4,061 the same |
| PSP, Europe | `zstd` 59,853, repeated 115,471, stored 21,636 (hunks of 2,048) | equal to the held `.iso` | 4,085 files, 4,076 the same |
| PSP, Japan | `zstd` 60,105, repeated 116,827, stored 20,316 | equal to the held `.iso` | 4,085 files, 4,076 the same |

Each install is `importer.py setup` on a new home with that one source, exit
code 0 in all fourteen runs. The files that differ are the same eight to ten
in every pair, and none is game data: `cache/manifest.toml` (the source's file
name and the time built), `cache/base/exe/data.toml` (the source's file
name), and `cache/build-keys/*.json` (the tools' functions each step ran,
which name `chd.py`). A setup from a PlayStation CHD took 134 to 142 s
against 103 to 105 s from the `.cue`; from a PSP CHD 265 and 331 s against
233 and 301 s. `identify` on the five CHDs took 26 s together.

**Not verified:** a CHD packed with `cdzs`
(made only by the self-test); a mod built from a CHD source
(`disc_patch_build.py` writes the CHD's data track to a scratch file first;
not run); the launcher's file picker with `*.chd` (built, not opened);
RecompLauncher's check of a `.chd`.

An unmatched disc says what it is when it can: its serial from `SYSTEM.CNF`
(PSX) or `UMD_DATA.BIN` (PSP); a serial of a catalogued release with files
that differ is "looks like the USA PlayStation disc (SLUS-00422), but 1 of its
887 files differ ... (a patched or damaged image?)"; an uncatalogued serial
(the Japanese demo, `SLPM-80115`) is "not a catalogued release ... (a demo or
another game?)".

**The 2,048-byte PlayStation `.iso`, measured.** Made from the US `.bin` by
keeping each 2,352-byte sector's 2,048 bytes at offset 24 (what a ripper's
"ISO" mode writes): its tree **matches** `psx-us` file by file, because
`fixtures/*.files.tsv` hashes every file, `.STR` and `.XA` included, as
`psx_disc.py` reads them - 2,048 bytes a sector (`fixtures.toml`'s note). The
lost bytes are the XA audio sectors' last 276 (form 2 carries 2,324) and every
sector's subheader, which `xa.sectors` needs (`XA needs a raw (2,352-byte
sector) image`) and the movie needs too (`fmv_build` skips a cooked image). So
`identify` says it honestly - the files match, the format has lost the audio
and movie sectors, use the `.bin`/`.cue` - and returns `ok: false`, and `add`
refuses it.

### 4.2 The PC CD (`pc-disc`, 2026-11-03)

The 2001 Simplified Chinese CD as a 2,048-byte `.iso` (`fixtures.toml` pc-zh
`iso`, the owner's `CDImage\Breath of Fire III (Windows) (ZH-S).zip`) is a
source of its own kind, `pc-disc`. A PC CD carries no `SYSTEM.CNF` and no
`PSP_GAME`, so `identify_disc` hands an image with a `BOF3.EXE` at its root to
`identify_pc_disc`. In a `.zip` it is found first by the image's own size and
sha256, without unpacking. It is the PC source as a folder is: one of the two
counts as `pc-zh`, and the second is refused as its duplicate.

**Its pressing.** Its `BOF3.exe`, `BGM\` (166 files), `SND\` (893),
`capcom.avi` (Indeo, as shipped) and `logos.avi` are the catalogued ones, and
737 of its 742 `DAT\` containers are `dat_tree`'s. `AREA093`, `AREA140`,
`BOSS020`, `BOSS051` and `DEMO` each differ by one bit, in one 16-bit sample of
the file's first sound bank (`FFFF`, -1, where `dat_tree` has `FFF7` or
`FFFB`). `importer.py`'s wave-from-vag decode of the same banks from the
Japanese and the USA PlayStation discs gives `dat_tree`'s bytes in all five, so
`dat_tree` is the release and the bits are this pressing's. A file rip of the
same CD (2001-04-17 file dates, the owner's Downloads) has the same five. The
two boss files share the bank and the flip at the same offset, which a random
read error would not.

**What identify and setup do with it.** `pc_dat_check` counts a differing
file as a repair, not a fault, when it is a `cd_pressing` row's file with that
row's sha256. A folder copied from the CD is therefore usable too (`pc-folder`
with `"repairs": 5`). Setup lays the PC source out as a folder in `H\cache\tmp`
(`lay_out_pc`) when it is a `pc-disc`, or a folder that holds any of the five
files as the CD has them. It copies the files `copy_pc` reads and puts each bit
back (`repair_pressing`): of the eight flips of the byte at the row's offset,
the one whose file hashes as `dat_tree`'s, else setup stops with the file's
name. No byte value of the game's is recorded, only the offsets and the CD's
hashes. The build then sees the catalogued tree, so the cache and the game
folder are the ones a `bof3\` folder gives, and nothing here is a divergence.

**Measured (2026-11-03, this machine).** `identify --json`: the ZH-S `.zip`
(by the image's sha256, no unpacking), the bare `.iso` and its 7-Zip extract
all ok as `pc-zh` with `"repairs": 5`; the owner's `bof3\` as before, with no
`repairs`; the ZH-TW `.iso` refused (5.1 s for the six, the USA `.zip`
included). `setup` on three fresh homes, each with the one source: the ZH-S
`.zip` (79 s; unpack 1.6 s, lay out 1.2 s, then the build's own hash checks
pass on all five banks), the extracted CD folder (lay out 0.6 s; the folder
itself left unchanged), and `bof3\`. The three `game\` folders are equal
file by file (1,803 files, compared ignoring case: the CD's names are upper
case), and the caches differ only in `manifest.toml`'s `built` time and
`build-keys/base.json`'s inputs key.

The Traditional Chinese CD is identified as a PC CD and refused: its
`BOF3.exe` is another build (IDEAS I57).

## 5. `setup`

From `sources.toml`, into `H\cache.new` and `H\game.new`, swapped into place
only when everything succeeded:

1. Unpack each `.zip` source into `H\cache\tmp` (the `.cue` and its data
   track; nothing else). A PC CD, or a folder holding its pressing's files,
   is then laid out there as a PC folder with its five bits put back (4.2).
2. `importer.py build` with every source in the list's order (a PC folder
   gives two: its `DAT\` and its `BOF3.exe`), the language layers below, and
   the default `opt` layers (`area4-walls` whenever a Western PSX disc is
   there, DIV-0080), and **every PSP layer the sources can build**
   (`--psp-available`, the owner, 2026-10-15: `psp-art`, `psp-tiles`,
   `psp-maps`, the PSP disc's names layer, `psp-music`, `psp-snd`,
   `psp-tables`, `psp-ryu-forms`; none on a PSP base, whose base is the PSP's
   already) - so the launcher's suites
   ([`launcher-suites.md`](launcher-suites.md)) offer the PSP's side rather
   than greying it "not in the cache". Built is not played: each stays off
   until chosen there (`install` installs only the default layers). Until
   2026-10-15 setup built none of them. Its own lines go to `H\setup.log`.
3. With a PC folder: copy the 742 shipped `DAT\` containers,
   `BGM\`, `SND\` and `capcom.avi` into the new game folder (not `logos.avi`,
   the porting house's logos, since 2026-11-02: DIV-0202; not `BOF3.exe`,
   since the exe-retire round, [`exe-retire-round.md`](exe-retire-round.md):
   step 2 reads it once, as a source, into the cache's `base\exe\`, and a
   setup's temporary layout of a PC CD holds it only until setup ends). An
   install's older copy of `BOF3.exe` goes with the rest of the previous game
   folder at the swap (step 5); the source list keeps the PC folder's path,
   which a later language or mod build reads again. The
   player's folder is only read (saves `BISLPS*.DAT` and `BOF3.CFG` are not
   copied). **The install's own saves are carried** (2026-10-22, D331):
   before the swap, `BISLPS??.DAT` (the saves and the quicksaves) are
   copied from the previous `H\game\` into the new one, and any left in
   `H\` itself - the layout before 2026-10-15 played from the home folder -
   are moved down; a file the new folder already has is left where it is,
   and `setup.log` says what moved (`player_sources.carry_saves`). A `capcom.avi` that is the shipped Indeo 5 file (`fixtures.toml`
   `capcom_avi`) is re-encoded by DIV-0001's own command when ffmpeg is there,
   else copied as it is (the game's start test needs the file; without the
   repair it shows Windows' "video not available" field) and the progress says
   so.
4. `importer.py install`: over the copied PC folder, the language and default
   layers; with no PC folder, `install --base` (the disc-only / PSP-only
   install, [`disc-only-install.md`](disc-only-install.md),
   [`psp-install.md`](psp-install.md)) and the layers.
5. Swap: each current folder to `<name>.old`, the new one into place, the old
   ones deleted. If a rename fails (the game still running, a file open) the
   moved folders are put back and `error` says so; a failure at any earlier
   step deletes the new folders. Either way the previous install is left
   working.

**A PC folder played in place (the exe-retire round, 2026-11-19, DIV-0241).**
`setup --game-in-place DIR`, where `DIR` is the PC folder of the source list,
marks that row `play_in_place = true` in `sources.toml` and builds `H\cache`
alone: steps 3 and 4 lay out no `H\game`, nothing is written into `DIR`, and
every later setup does the same; removing the source drops the mark. The
launcher runs it from the Sources page when a player starts a game folder
that has no image of `.data` (no cache, or a cache with no `base\exe`) and
that is not the home's own `game\`: the folder stays the game folder, with its
saves and `BOF3.CFG`. A later start that names no folder and is not run from
it finds it through that row (`src/common/home.h` `HomeInPlaceFolder`, asked
by `StartFindGame` after the working folder and the home's `game\`). The
stale check and its re-setup, which swap `H\game` whole, are only for the
home's own `game\` and never reach that folder.

**The checks against `BOF3.exe` (the exe-retire round).** The engine compared
the cache's image with the `BOF3.exe` beside the game at every start
(DIV-0212). `importer.py verify --cache H\cache` makes that comparison once
instead, against the source list's PC source (or `--pc PATH`): the file whole
against `fixtures.toml`'s hash, then the image with its table files laid in
against the file's `.data`, byte for byte; a difference names the address,
`data.bin` or the table file, and both bytes. The engine's own C++ tables
(the `.rdata` constants, the default key rule, its own `.data` bytes) are not
held in Python: a source that hashes as the release is what they are
compared against in the developer's runs (`BOF3X_EXEFILE=1`, the hosted
build). With no PC source listed, or one moved away, `verify` says so in one
line and checks the image against the manifest's hash alone.

**Timings and reuse (2026-10-15, IDEAS I42).** `setup.log` gives each step
its wall time - a `time` line after the build's own lines for each step, and
`setup times:` with the total at the end. Measured from the three `.zip`s
`psx-us`, `psx-eu-en`, `psp-eu`: **285 s**, of it the movie's conversion
115 s and the two language layers 60 s each (83 % together), the PSX sound
effects 25 s, the base's chunks 11 s, unpacking, music, the exe's tables and
the install the rest.

A setup builds from every source again, but takes from the install's
current cache whatever it would make the same way (`--reuse`, which setup
passes when the home has a cache): the movie when the previous `[fmv]` names
the same stream, ffmpeg and arguments (`args`, bit-exact, so the same file);
`base/snd/`, each `loc/<tag>/` and each PSP layer when its **measured record**
holds - the functions of `tools/` that ran, the module values they name, the
recipes and fixtures opened, the sources drawn on and, for a language layer,
this cache's `base/dat/` and `base/exe/` and the layers built before it in the
run (the French and German title menus borrow the English one's row). Since
2026-10-17 a new release rebuilds only the pieces whose own code or data
changed ([`install-staleness.md`](install-staleness.md), which also has the
launcher's check). Records are kept in `<cache>\build-keys\`, which nothing
installs or walks. Anything that does not hold is built as before.

| Setup (the `.zip`s) | Time | Reused |
|---|---|---|
| `psx-us` + `psx-eu-en` + `psp-eu`, a new home (no cache to reuse) | 285 s | nothing |
| `psx-us` + `psx-eu-en`, a new home | 277 s | nothing |
| then `psp-eu` added | **180 s** | the movie, `base/snd`; not the language layers, rightly: the PSP disc fills one more base chunk (`AREA004.DAT` slot 7, the US disc's own section until then), so `base/dat` - which a disc-only layer is built against - changed |
| then `psx-fr` added | **89 s** | the movie, `base/snd`, `loc/en-US`, `loc/en-150`; only `loc/fr-FR` built (57 s) |
| the same four, a new home | 372 s | nothing |

The second row's install was compared file by file with the first's, built
fresh from the same three sources: **the 2,132 `game\` files identical**;
the caches differ by the key files, the build time and the movie's new
`args` field only. The fourth row's against the fifth's: **the 2,386
`game\` files identical**, the caches by the build time only.

**The languages chosen.** Every PlayStation disc's language (its
`fixtures.toml` tag: `en-US`, `en-150`, `fr-FR`, `de-DE`, `ja-JP`) and every
PSP disc's, with a PC folder or without one. Until 2026-11-23 a PSP disc's
text was built only without a PC folder, so a PC + US + PSP-EU install had
Chinese and `en-US` and no `en-150`; `loc_build.py` reads a PSP disc beside
the PC's `DAT\` too now ([`loc-build-psp.md`](loc-build-psp.md) 12, the
owner's request). Each tag once, in the list's order. Where a PlayStation
disc and a PSP disc carry the same tag (the European disc and PSP-EU, the
Japan disc and PSP-JP), the layer is the PlayStation disc's
(`importer.resolve_languages`). The PC's own Chinese is the PC's `DAT\`.

**ffmpeg.** `--ffmpeg`, else `BOF3X_FFMPEG`, else the `PATH`'s (`at3.find_ffmpeg`,
as `build` resolves it). A given path that is not there is an `error`. With
none, `build` already skips only what needs it - the disc's logo movie
(`fmv_build`), the PSP's ATRAC3plus sounds (`at3.importer_snd`) - and setup
names them in one `progress` line with the link.

**The path.** MCI fails to open a movie at about 160 characters
([`disc-only-install.md`](disc-only-install.md) section 1): when
`H\game\CAPCOM.AVI` is longer than 150 characters, a `progress` warning says
so before anything is built.

## 6. Measured (2026-10-15, this machine)

Every run below on the owner's images in the main checkout's `CDImage\`
and `bof3\`, read in place; the homes, caches and installs in the session's
scratch folder (game data, deleted afterwards - rule 1); ffmpeg 9.0.1 on the
`PATH` unless stated. Times are wall clock on this machine, one run each
unless two are given.

**`identify --json`** (the JSON lines exactly as section 4 shows them):

| Source | Answer | Time |
|---|---|---|
| US `.cue`, JP `.cue`, EU `.cue`, DE Track 1 `.bin` | `psx-us`, `psx-jp`, `psx-eu-en`, `psx-de`, ok | 16-21 s the first read of an image, 1-3 s with it in the file cache |
| US `.zip`, FR `.zip`, PSP-EU `.zip` | ok, by the member's sha256 without unpacking | 1.6, 1.6, 3.1 s |
| PSP-JP `.iso` | `psp-jp`, ok | 2.4 s |
| `bof3\` (the PC folder), `bof3\BOF3.exe` | `pc-folder` / `pc-exe`, ok | 2.2 / 1.2 s |
| `bof3\DAT` | refused: "This is the game's DAT folder; choose the folder above it" | 1.7 s |
| `bof3\logos.avi`, `capcom.avi` | refused: a part of a release, not a source | 1 s |
| The US `.bin` with one byte flipped inside `BIN/BATTLE/BATL_SE.EMI` | refused: "looks like the USA PlayStation disc (SLUS-00422), but 1 of its 887 files differ" | 3.2 s |
| The Japanese demo, `.cue` and `.zip` | refused: `SLPM-80115` "is not a catalogued release" | 2.8 s |
| A 2,048-byte `.iso` of the US disc (section 4.1) | refused: its files match `psx-us`, the audio and movie sectors are lost | 2.9 s |
| `Breath of Fire III (EMU).zophar.zip` (PSF music rips) | refused: no disc image and no game folder in it | under 1 s |
| EU Track 2 `.bin` (CD audio) | refused: no readable file system | 1.5 s |
| `CDImage\` (a folder of images) | refused: no BOF3.exe and DAT; choose the image file itself | under 1 s |
| `CDImage\` again, 2026-10-15, with the folder scan | 17 found; added `psx-us`, `psx-jp`, `psx-eu-en`, `psx-fr`, `psx-de`, `psp-eu`, `psp-jp` in that order; each `.zip` refused as its `.cue`'s or `.iso`'s duplicate, the demo and the PSF rip with their sentences; the same folder again: 0 added | 16 s with the images in the file cache |

**`sources`**: adding the PSP-JP `.iso`, the US `.cue` and `bof3\BOF3.exe`
in that order listed them PC, PSX, PSP (the exe stored as its folder); the US
`.zip` after the US `.cue` was refused as a duplicate of `psx-us`; the
2,048-byte `.iso` refused with its sentence; `remove` of a listed path exit 0,
of an unlisted one exit 1.

**`setup --json-progress`**:

| Home's sources | Time | Result |
|---|---|---|
| US `.cue` | 243 s; 227 s again over the first install | `game\` 400 MB: 742 + 254 `en-US.*` + `area4-walls.AREA004.DAT`, `SND\` 880, `BGM\` empty, `CAPCOM.AVI` (the disc's, by ffmpeg); `cache\` 423 MB |
| US `.zip` | 239 s | the same `game\` file for file, the same cache but the manifest's `built` time; `cache\tmp` gone |
| `bof3\` + US `.cue` | 177 s; 171 s again | `game\` 539 MB: `BOF3.exe`, the 742 shipped containers byte-identical to the player's, 247 `en-US.*` overlays **byte-identical to the owner's own install's 247**, `area4-walls`, `BGM\` 166, `SND\` 893, both movies as the folder has them; `cache\` 428 MB |
| PSP-JP `.iso` | 249 s; 238 s again | `game\` 410 MB: 742 + 254 `ja-JP.*`, no `area4-walls` (a Western PSX disc's), `SND\` 891 (ATRAC3plus by ffmpeg), the PSP's `CAPCOM.AVI`; `cache\` 435 MB |
| PSP-JP `.iso`, **no ffmpeg on the PATH** | 22 s | the same `DAT\` names; `SND\` empty and no movie, and before the build: "No ffmpeg found: skipping the PSP's sound effects and voices, the disc's logo movie. Get ffmpeg from <link> and run setup again to add them." |
| US `.cue`, its path in `sources.toml` edited by hand to the 2,048-byte `.iso` | 12 s, exit 1 | `error XA needs a raw (2,352-byte sector) image (details in ...setup.log)`; `game\` and `cache\` unchanged (a listing of every file, size and mtime hashed before and after: equal); no `.new` folder left |
| US `.cue` with `game\DAT\FIRST.DAT` held open by another process | 224 s, exit 1 | `error The previous install could not be replaced ... Access is denied`; the cache's swap undone, both folders as before (the same listing hash) |

Every home's path here was 165-173 characters to `CAPCOM.AVI`, so each setup
showed the long-path warning first.

The re-encode of an Indeo `capcom.avi` (section 5 step 3), run through
`copy_pc` on its own from the shipped file (`fixtures.toml` `capcom_avi`,
sha256 `65ca9b15...`): 80.7 s, and the output's sha256 is `460d25ce...`,
**`capcom_avi_cinepak`'s - the DIV-0001 file byte for byte** with the same
ffmpeg 9.0.1.

**The bundled interpreter** (the release zip unzipped, run with `PATH` holding
only `C:\Windows` and `System32` - no Python and no ffmpeg on it;
`BOF3X_FFMPEG` set the way the launcher sets it where stated): `identify
--json` on the US `.cue` and the PSP-EU `.zip`, both ok, 3 s; `setup` from the
US `.cue` with no ffmpeg 98 s, `game\` the repo interpreter's but for
`CAPCOM.AVI` (skipped, and said so); `bof3\` + the US `.zip` 184 s and the
PSP-EU `.zip` 247 s with `BOF3X_FFMPEG`, the former's `game\` and cache
identical to the repo interpreter's. The first bundled setup stopped at
`psp_exe: src/hook/exe_own.cpp has no single Dat_FileNames name pool` - the
one file the data list lacked, found by the trace below and now shipped.

**What the tools read under `ROOT`** (an audit hook on `open` in every Python
process of three setups - US, `bof3\` + US, PSP-JP - through a
`sitecustomize` on `PYTHONPATH`): `fixtures.toml`, seven `fixtures/*.tsv`,
sixteen `recipes/` files, `symbols.toml`, `tables.toml`,
`exe_maps/<build>.tsv` and `src/hook/exe_own.cpp`; 22 of the 25 scripts the
import walk finds were loaded (`cache_walk` and `suites` are `check`'s, and
`player_sources` the commands' own).

### 6.1 The release zip

`python tools/make_release.py --version v0.1.0-alpha.1` with the main
checkout's `build\` (2026-10-15): **58.7 MB zip (58,704,310 bytes), 1,190
files, 171 MB unzipped** (`bof3x.dll` 63 MB of it), in 19-21 s with the
downloads cached.

- **Python:** python.org's `python-3.13.16-embed-amd64.zip`, sha256
  `97dae527...`, equal to the checksum in python.org's own `.spdx.json`; its
  `python313._pth` gains `../tools` and `Lib/site-packages`, so the importer
  and the wheels are found with no environment variable. `import site` stays
  off; in `._pth` mode `PYTHONPATH` and the user's site-packages are ignored.
- **Wheels:** numpy 2.2.6, Pillow 12.0.0, capstone 5.0.9 and (since 2026-12-14, for a CHD
  packed with Zstandard, section 4.3) zstandard 0.24.0 for `win_amd64` /
  cp313, each sha256 equal to PyPI's digest, installed with `pip install
  --target --platform win_amd64 --python-version 3.13 --only-binary=:all:`.
  numpy is used by `at3.py` (the PSP's sounds), Pillow by the language
  build's fonts, capstone by `exe_tables.py`. The walk also finds
  `ahocorasick` (`exe_twins.py`, the recipe generators only) and `inventory`
  (`seq.py verify`, the sibling's) - not bundled, listed in the script.
- **numpy's licences:** its wheel bundles OpenBLAS (BSD), the GCC runtime
  library (GPL-3.0 with the GCC Runtime Library Exception) and Microsoft's
  `msvcp140`; `THIRD_PARTY_RUNTIME.txt` says so. Redistributing the runtime
  is what the exception permits. **The owner's call (2026-10-15): keep numpy
  for now** - it ships beside the importer, is never linked into our code, and
  goes with the bundled Python when the importer is ported to C++ (IDEAS I40);
  numpy's only use is `at3.py`'s ([`LICENSING.md`](LICENSING.md) section 4).
- **The tools:** 25 `.py` files, found by walking every `import` from
  `importer.py` and `player_sources.py` at any depth, plus string literals
  naming a `tools/*.py` (how `importer.py` runs `loc_build.py`); the data under
  `ROOT` as measured above. An import the release neither bundles nor lists
  stops the script.
- **No game data:** the script refuses a zip holding a file of a game-data
  kind (`.dat`, `.bin`, `.iso`, `.cue`, `.avi`, `.mp3`, `.str`, `.emi`, ...;
  `BOF3.exe`) or any file whose sha256 `fixtures.toml` catalogues. Clean.
- **The launcher's paths:** `<launcher dir>\runtime\python\python.exe` and
  `<launcher dir>\runtime\tools\importer.py`.

### 6.2 Memory (2026-12-14)

A setup and `sources add` peaked at about 280 MB, because every file of a
disc was read whole to be hashed (the identification of `add`, and
`importer.identify` at a setup's start): `psx_disc.Disc.extent` held up to
three copies of the largest file (`S_XA00.STR`, 82.8 MB). And the sound step
held every raw sector of the three XA streams (140 MB) to write the clips of
two of them and 11 jingles of the third. Now (the Android install round,
[`android-install-round.md`](android-install-round.md), unit I1-m):

- `Disc.pieces(lba, size)` reads a file as pieces of at most `RUN` (256)
  sectors, sector by sector as before; `Disc.sha256(name)` hashes a file
  from its pieces; `region_diff.tree_hashes` (the per-file manifest) and
  `player_sources.identify_disc` hash that way, and `lay_out_pc` copies the
  PC CD's files that way. `extent` joins the pieces (two copies of a file,
  no longer three).
- `xa.disc_clips(path, names, lazy)` reads only the streams asked for;
  `xa.build` asks for the two its clips come from, `xa.jingles` for
  `S_XA00.STR` alone and lazily: a channel is a list of sector numbers, a
  sector read as its clip takes it (11 clips; a CHD's hunks of them are
  decoded again, and the US CHD's sound step took 31.9 s against 38.2 s
  before, on a loaded machine: not slower).

The same bytes out: every data file of `game\` and `cache\` equal by sha256
on the gate's jobs; `cache\build-keys` records differ by the changed
functions alone.

Measured on the desktop (CPython 3.13.9, Windows' peak working set of the
one process; another unit's setups and an emulator ran at the same time):

| | Before | After |
|---|---|---|
| `sources add`, US `.cue` | 280 MB | 48 MB |
| `sources add`, US `.chd` | 282 MB | 49 MB |
| `setup`, US `.cue` | 283 MB | 157 MB |
| `setup`, US `.chd` | 287 MB | 166 MB |
| `setup`, US + Japan `.cue` | 283 MB | 160 MB |

By step (US `.cue`, the largest resident size sampled each 10 ms in the
setup's process): the base step 121 to 107 MB, the sound 161 to 108 MB,
`loc_build` 114 and 113 MB. **What is left:** the executable's tables, 159
and 152 MB, now the peak - `exe_tables.disc_image` holds every overlay
section of the disc (`exe_twins.sources`) and a list of 638,976 owners, one
for each byte of the image; and about 100 MB that the process holds between
steps (the modules, the interpreter's freed and kept memory). A
disc-patch mod's build (the Definitive Edition, `disc_patch_build`) peaks
at 956 MB: it is not a first setup, and it is not changed here.

### 6.3 Progress lines and the labels' search (2026-12-14)

Section 4 states the lines. Measured on the desktop as section 6.2 (the
machine loaded by another unit; `--json-progress`, the gate's jobs):

| Setup | Before: lines, longest gap, time | After: lines, longest gap, time |
|---|---|---|
| US `.cue` | 6, 113.9 s, 169 s | 55, 2.6 s, 55 s |
| US `.chd` | 6, 111.1 s, 223 s | 83, 4.2 s, 93 s |
| US + Japan `.cue` | 9, 62.4 s, 191 s | 93, 2.5 s, 96 s |
| Japan `.cue` + the furigana mod | 9, -, 106 s | 72, 10.4 s, 80 s |
| US `.cue` + the Definitive Edition | 24, -, 189 s | 86, 17.9 s, 104 s |

The gaps over 2 s that are left: the end of a measured step (its record:
the tools' modules loaded again and its files hashed, 2 to 4 s from a
CHD), `exe_tables.write_exe` (2.5 s), and the stages of a disc-patch mod's
build (the patch applied, the discs compared, the text built: 7 to 18 s),
which say their own lines between them.

**The labels' search.** Half of a disc's setup went to one loop:
`loc_build.convert_labels` looks for the PC's ten formation records in
START.EMI at each place the first record's pairs are found, and at each
place it built the anchors' bytes again (`anchor`, which builds its table
of pieces and walks a disc image's ranges each call). The loop now takes
the two anchors' bytes (or, where an image does not carry them, their
hashes, as `find_anchor` and `same_anchor` did) once: a language layer from
a disc takes about 4 s in place of about 60 s, with the same bytes out.

### 6.4 No temporary file outside the home (2026-12-15)

A setup's measured steps named their tool runs' records in a file of
`tempfile.mkstemp` (one a step, in the system's temporary folder); since
the runs are in the setup's own process (install-staleness section 6) the
records are held in memory (`build_reuse._Runs`). A `.zip` source is
unpacked under `<home>\cache\tmp` (`bof3x_home.tmp_dir`, as before; only
`identify` without `--home` and outside an install uses the system's
folder). Measured with an audit hook on every write, folder and rename in
the process (`sources add`, then `setup --json-progress`), with `TEMP`,
`TMP` and `TMPDIR` naming a folder that does not exist:

| Source | Before (3753ae32) | After |
|---|---|---|
| US `.cue` | 9 record files made, written and removed in the user's `AppData\Local\Temp` (where `tempfile` falls back when the three name no folder), after 3 tries in the missing folder and a probe file | none |
| US `.chd` | - | none |
| US `.zip` (the `.cue` and `.bin` in it) | - | none |

Each setup ended with code 0 and the same files. So a setup needs no
`TMPDIR`: the Android host's `<home>/.bof3x-tmp` is not used by it.

## 7. Not done

- The C++ importer (IDEAS I40) and a CSO reader (I41; the CHD reader is section 4.3).
- A `.zip` of a PC game folder: written (`unpack_zip` unpacks the folder
  holding `BOF3.exe` whole) but not run - no such zip is held.
- The Indeo re-encode was measured through `copy_pc` alone, not inside a
  whole setup: the PC folder held here already carries DIV-0001's file.
- Nothing set up here was launched or played; the installs are the ones the
  disc-only, PSP-only and PC rounds measured, and the PC + US overlays equal
  the owner's own.
- No release tag pushed; `release.yml` has not run on GitHub.


## 8. Ledger

None of this changes game behaviour: it chooses which existing layers an
install gets (each already ledgered - DIV-0080's default walls, the language
layers DIV-0005 / DIV-0090, the disc-only install DIV-0096..0102) and copies
the player's files. The one data repair it applies, the logo movie, is
DIV-0001's own command. Precedent: the launcher's settings dialog and the
Jukebox got no entry of their own; the suites did (DIV-0107) because they
change what the game plays. So no new entry.

## 9. The importer under a system Python (Linux)

The Linux release has no bundled interpreter: the importer runs under the
system's Python 3.11 or later (`tomllib`) with the packages of
[`tools/requirements.txt`](../tools/requirements.txt), kept in `tools/` so the
release script ships it beside the importer.

```
python3 -m venv .venv && .venv/bin/pip install -r tools/requirements.txt
.venv/bin/python tools/importer.py setup --home HOME
```

**What it needs** (measured 2026-11-19 by an `ast` walk of every `import`,
at any depth, from `importer.py`, `player_sources.py`, `mods.py` and the
scripts they run by path: `loc_build.py`, `ruby_build.py`,
`disc_patch_build.py`, `table_edit_build.py`; 35 of our modules):

| Import | Package, pinned | Where | File |
|---|---|---|---|
| `PIL` | pillow 12.0.0 | `loc_build.py`, `font_pc.py` | `requirements.txt` |
| `capstone` | capstone 5.0.9 | `exe_tables.py`, `exe_imm.py` | `requirements.txt` |
| `zstandard` | zstandard 0.24.0, on a Python before 3.14 | `chd.py`, a CHD packed with Zstandard (section 4.3; added 2026-12-14) | `requirements.txt` |
| `numpy` | numpy 2.2.6 | `at3.py recipe` only | `requirements-extra.txt` |
| `sudachipy` | sudachipy 0.6.11, sudachidict-core 20260723 | `ruby_build.py` (a reading-row mod) | `requirements-extra.txt` |
| `ahocorasick` | pyahocorasick 2.3.1 | `exe_twins.py` (recipe generators) | `requirements-extra.txt` |
| `inventory` | none: the sibling checkout's `tools/bgm/` | `seq.py verify` | - |

The pins are the versions on the owner's machine, which are also the Windows
release's wheels (`make_release.py` `WHEELS`). numpy is in the Windows bundle
but not in `requirements.txt`: no command of `importer.py` or
`player_sources.py` reaches it, only `python tools/at3.py recipe`. numpy 2.2.6
has wheels for CPython 3.10 to 3.13 only. Under 3.14, pip builds it from
source, and that needs the Python headers.

**Measured in the WSL** (Ubuntu, CPython 3.14.4, `uv` 0.13.7, no root):
`uv venv` and `uv pip install -r tools/requirements.txt` installed pillow
12.0.0 and capstone 5.0.9 from wheels. With `requirements-extra.txt` the
install stopped at numpy 2.2.6 (meson: "Python dependency not found", no
headers); without its numpy line the other three installed from wheels.
Then `importer.py --help` gave
the same text as on Windows. `identify --json` on eight paths that hold no
game data (nothing there, an empty folder, a text file, a `.cue` whose `.bin`
is missing, a `.zip` with no disc, a folder with a stand-in `BOF3.EXE`, that
file alone, a folder with a name outside ASCII) gave the same rows as on
Windows, with only the paths different. `importer.py check` and `mods.py
selftest` gave 0 errors. No `setup` was run: that needs game data.

**What is Windows's, and what it does on Linux:**

- `_winapi.CreateJunction` (`disc_patch_build._link_dir`): on Linux the
  import fails and a symbolic link is made. `_unlink_dir` now removes that
  link. Before this change, `rmdir` and `rmtree` both refused it, so it stayed.
- A PC game folder copied on Linux can spell its names in lower case
  (`dat/area000.dat`). `identify` reads any case already
  (`region_diff.tree_files`), and `copy_pc` / `lay_out_pc` write upper case.
  `importer.PcSource` and `build_languages`, and the mods' text build against
  the PC (`disc_patch_build.run_loc`), now find each file in any case
  (`importer.in_any_case`). On Windows these find the same paths as before.
- The MCI path-length warning comes only on Windows. The "no ffmpeg" message
  links to ffmpeg's builds for this system.
- External programs: ffmpeg (`--ffmpeg`, then `BOF3X_FFMPEG`, then the
  `PATH` by `shutil.which`); the player's font upscaler command
  (`loc_build.py`, split by `shlex` in POSIX mode off Windows). No other
  program is started: our own scripts, which a setup once started as child
  Pythons, run in the setup's own process since 2026-12-14
  (`build_reuse.run_tool`, [`install-staleness.md`](install-staleness.md)
  6; an Android app has no Python program to start). `.7z` is read
  by `sevenzip.py` in Python, and no 7-Zip program is started.
