# The install made on the device (Android): the round outline

**Status:** IN PROGRESS (waves I0 to I2 run and merged as PR #375, 2026-12-15; sections 9 and 10; wave I3 is left.
Staged 2026-12-14 at the owner's word, "lets go ahead and stage the round"). **Wave I0 ran on 2026-12-14 (the desktop and the three
emulator devices): section 8 holds what it found, and it corrects sections 1
to 7 where a line in italics says "I0".** Sections
1 to 7 were written before any run on Android. A CHD is in the round's scope since 2026-12-14 (the owner's word,
"update the round doc to include CHD in scope"; call 5). IDEAS I81. Section 1.2 is measured on the Windows desktop on
2026-12-14 at `main` `017817a6`; every line that names the source was read at
that commit. RecompLauncher's guide was read at `elripalda/RecompLauncher`
`87a64313` (`docs/ANDROID.md`, `docs/DEVELOPERS.md`), their words and not a
test. A line that says "from memory" is the writer's memory and is not a
measurement; section 7 lists them. The sizes of the waves are a plan.

**What the round is for:** a player with an Android device and a PlayStation
disc image, and no computer, gets a playable install. The app takes the disc
file from Android's file picker, where RecompLauncher's Android app offers the
player's copy, and builds `game/` and `cache/` on the device with the importer
the computers run.

**What is already decided** (not asked again in section 6):

- Handhelds with physical controls first; no touch layer before 1.0
  ([`android-round.md`](android-round.md) 6).
- No "All files access" permission ([`android-round.md`](android-round.md) 6,
  call 3 as changed on 2026-12-08).
- The app's home is its own external files folder
  (`Bof3xActivity.java:109`, `getExternalFilesDir(null)`).
- An install made on a computer and copied in by the import screen
  ([`android-round.md`](android-round.md) 14.1) stays a road.
- Nothing of RecompLauncher's source goes into this repository: it is
  GPL-3.0 ([`LICENSING.md`](LICENSING.md) 4; IDEAS I78, "Not their file"). The
  round reads their guide and writes its own code.

## 1. Where the tree stands

### 1.1 What holds today

| What | State | Where |
|---|---|---|
| The install | Made on a computer by `tools/importer.py setup`: Python, and the player's `ffmpeg` for some sources | [`install-sources.md`](install-sources.md) |
| Getting it to the device | The player copies the home folder (about 860 MB, 4,070 files for a US-disc install, section 1.2) | [`android-round.md`](android-round.md) 6, call 3 |
| The app's import | A first-start screen: Android's folder picker (`ACTION_OPEN_DOCUMENT_TREE`, `Bof3xImport.java:320`), the check `game/DAT` and `cache/manifest.toml`, a copy into the home, then the game | [`android-round.md`](android-round.md) 14.1 |
| The app | `minSdk` 26, `targetSdk` 35, ABIs `arm64-v8a` and `x86_64` (`android/gradle.properties:9`..`14`); the game as a library in one Java process | [`android-round.md`](android-round.md) 10, 11 |
| The setup's contract | `setup --home HOME --json-progress`: stdout carries only `progress`, `done` and `error` lines | `importer.py setup --help`; [`install-sources.md`](install-sources.md) 4 |
| The idea on file | IDEAS I40, the importer in C++. Open since 2026-10-15, not staged | [`IDEAS.md`](IDEAS.md) I40 |

### 1.2 Measured on 2026-12-14: what a PlayStation disc's setup needs

**The method.** `python tools/importer.py sources --home H add <disc>.cue`,
then `python tools/importer.py setup --home H`, each disc alone in a new home
under `D:\bof3x-runs\andep`. The folder that holds `ffmpeg` was taken off the
`PATH` and `BOF3X_FFMPEG` was not set (`which ffmpeg`: nothing). A
`sitecustomize.py` on `PYTHONPATH` logged, in the setup's process and in every
child Python: each import of `PIL`, `capstone`, `numpy`, `ahocorasick` and
`sudachipy` (a finder first on `sys.meta_path`), and each `subprocess.Popen`
with its first arguments. CPython 3.13.9 (Anaconda), Windows 11.

| Disc | Exit code | Time | Third-party imports | `ffmpeg` | Programs started |
|---|---|---|---|---|---|
| USA (`psx-us`) | 0 | 101.9 s | 0 | not used (`setup.log`: `ffmpeg: None`) | Python alone, 10 times: `build_reuse.py globals` 9, `loc_build.py all` 1 |
| Japan (`psx-jp`) | 0 | 108 s | 0 | not used (`ffmpeg: None`) | the same ten |
| Europe (`psx-eu-en`) | 0 | 105 s | 0 | not used (`ffmpeg: None`) | the same ten |
| France (`psx-fr`) | 0 | 104 s | 0 | not used (`ffmpeg: None`) | the same ten |
| Germany (`psx-de`) | 0 | 107 s | 0 | not used (`ffmpeg: None`) | the same ten |

The US time is `time`'s; the others are whole seconds around the command.
Each install holds its own disc's language alone (`en-US`, `ja-JP`, `en-150`,
`fr-FR`, `de-DE`) and each logo movie is the disc's `CAPCOM30.STR`. The other
four are 417 or 418 MB of `game/` and 441 or 442 MB of `cache/`, 4,068 files
(Japan) or 4,070. The logs are in `D:\bof3x-runs\andep\trace`; the installs
were deleted after the count.

The US install is 418 MB of `game/` and 442 MB of `cache/`, 4,070 files. Its
logo movie is the disc's `CAPCOM30.STR`, copied; the engine decodes it
(`setup.log`: `base/fmv  from psx-us: CAPCOM30.STR`). The time by step, from
`setup.log`: the base and layer chunks 10.0 s, `base/snd` 24.9 s, `base/bgm`
1.5 s, `base/exe` 5.6 s, `loc/en-US` 56.4 s, the lay-out of `game/` 1.1 s.

**Read from the source, not run:**

- **Where `ffmpeg` is used.** `tools/at3.py` (the PSP's ATRAC3plus effects,
  voice and jingles), `tools/psp_fmv.py` (the PSP's logo movie),
  `player_sources.py:1254` (the PC logo movie's repair, DIV-0001), and
  `xa.py:329` (an MP3 for the PSP's sound). `player_sources.py:1031`..`1038`
  names what a setup loses with no `ffmpeg`: the PSP's sound and logo movie
  for a PSP-only install, and the PC movie's repair. No PlayStation-disc step
  is in that list.
- **Where the third-party packages are imported.** All inside functions:
  `PIL` at `loc_build.py:582`, `:1794`, `:7276` and `font_pc.py:54` (sheet
  export and import commands); `capstone` at `exe_imm.py:494`, `:746` and
  `exe_tables.py:180` (their docstrings: "the owner's tools, not a player's
  setup", "Needs BOF3.exe's .text"); `ahocorasick`, `numpy` and `sudachipy`
  as [`install-sources.md`](install-sources.md) 9 lists them.
- **How much Python a player's import reaches.** 37 of our modules, 37,592
  lines (`make_release.reached_tools()`, the list the Windows release
  bundles, counted 2026-12-14). A wider walk from `importer.py` that also
  follows script names in strings gives 48 files and 56,098 lines; that is an
  upper bound.
- **The standard-library modules those import** (an `ast` walk of the 48):
  `argparse array ast atexit bisect bz2 collections concurrent contextlib
  copy csv datetime difflib fractions functools glob hashlib heapq importlib
  io json lzma mmap os random re shlex shutil stat struct subprocess sys
  tempfile time tomllib traceback uuid warnings zipfile zlib`, and `_winapi`
  in one place that already has a Linux branch
  ([`install-sources.md`](install-sources.md) 9). `tomllib` needs Python 3.11
  or later.
- **Where a child Python is started** (`sys.executable`):
  `build_reuse.py:249` (a new interpreter that reads a module's globals as
  the module defines them), `importer.py:1414` and `:1456` (`loc_build.py
  all`), `player_sources.py:850` (the second-language builder),
  `mods.py:1110` and `:1900`, `disc_patch_build.py:1126`. Threads are used
  once (`player_sources.py:866`, a `ThreadPoolExecutor`). No process pool.
- **What the importer takes as a disc.** A `.cue` (its first BINARY track), a
  raw `.bin`, an `.iso`, or a `.zip` of one (`psx_disc.py:4`,
  `player_sources.py:63`, `:640`). **Since `main` `1dc09703` (pull request
  372, the same day) a CHD too:** `tools/chd.py` reads one with the standard
  library ([`install-sources.md`](install-sources.md) 4.3), which makes the
  reached modules 38. The five PlayStation CHDs measured there use `lzma`
  and `zlib` only, and each gives the install its `.cue` gives; a setup from
  one took 134 to 142 s against 103 to 105 s on the desktop. A CHD packed
  with Zstandard needs Python 3.14 or the `zstandard` package, a native
  wheel; none of the five PlayStation CHDs is one (the two PSP CHDs are).

### 1.3 What RecompLauncher's Android app does (their guide)

- Each game is its own app. The launcher downloads the APK from the release,
  Android installs it, and Play opens it (`docs/ANDROID.md`, the top).
- "An APK has no `recomplauncher.json`." What the launcher knows comes from
  the file in the **PC release**. So there is no `prepare` step on Android:
  nothing of ours runs before the app.
- Easy Setup on Android: "the launcher finds the player's game files on the
  phone and offers them in Android's file picker, under RecompLauncher. So
  ask for the file with Android's picker (`ACTION_OPEN_DOCUMENT` or
  `ACTION_GET_CONTENT`)". The match uses our `inputs`: today one input,
  `game`, with the extensions `cue`, `iso`, `chd` (since pull request 372),
  `zip`, a folder, and
  `check.ids` of the seven disc serials (`recomplauncher.json`).
- For a CD kept as several files, on a computer `{input:game}` is the disc's
  first data track, the `.bin`, unless the input's `label` names the `.cue`
  (`docs/DEVELOPERS.md`, "CD games kept as several files"). What the Android
  picker offers for a `.cue` is not stated.
- Their table of formats lists "CHD, BIN/CUE, ISO" for the PlayStation
  (`docs/DEVELOPERS.md`, the formats table).

### 1.4 What no machine has done

- No Python has run inside our app, or on Android at all, for this project.
  *I0: one has, in a probe app in the emulator, and it made an install (8.2).*
- No setup has run on an ARM64 Linux machine. The Pi and the WSL can, today.
- The setup's peak memory and its free-space need are not measured.
  *I0: measured on the desktop (8.1).*
- RecompLauncher's offer in the picker has not been seen with our app: the
  app has never asked for a single file.
- A setup from a file reached through a content URI, not a path. *I0: the
  descriptor is measured (8.4); a setup from a picked file is still not run.*

### 1.5 The seams

| # | Seam | Today | What the round must settle |
|---|---|---|---|
| 1 | **The interpreter** | None in the APK. The Windows release carries python.org's embeddable CPython 3.13.16 (`make_release.py:92`), with its licence text (`make_release.py:354`..`358`) | A CPython for `arm64-v8a` and `x86_64` Android inside the APK, standard library alone. Which build (python.org's Android package, one built from source, or a Gradle plugin that brings one), its size in the APK, its least Android version against our 26, and its licence read against [`LICENSING.md`](LICENSING.md) 4 before anything is vendored |
| 2 | **The child Pythons** | Seven sites start `sys.executable` (1.2); a US setup starts ten | An app has no `python` program to start. Each site runs in the app's interpreter, or a program is packed where an app may execute it. `build_reuse.py:249` wants a module's globals unfilled, so "the same interpreter" needs a design, not an edit |
| 3 | **The pick** | A folder (`ACTION_OPEN_DOCUMENT_TREE`) | A single file (`ACTION_OPEN_DOCUMENT`), which is where RecompLauncher's offer shows (1.3). A `.cue` picked alone gives no access to its `.bin`: the app takes a `.chd` (one file for the whole disc, about 152 MB against 480 MB), the `.bin`, an `.iso` or a `.zip` |
| 4 | **The file behind the pick** | The importer opens a path and seeks in it | A content URI is not a path. Two roads: copy the disc into the home first (about 700 MB more for a time), or read it through the file descriptor Android gives. Which one the importer's readers accept is a measurement |
| 5 | **Free space** | The import screen checks the tree's size plus 64 MB (14.1) | The setup builds `game.new` and `cache.new` beside the old ones (`player_sources.py:1010`), so its peak is larger than the install. Measure it; check it before the start; one sentence when it is short |
| 6 | **Time, heat, memory** | 101.9 s on the desktop for the US disc | The pace on the Switch and on a slow device; the peak memory; the screen kept on; the progress lines shown (the `--json-progress` contract exists) |
| 7 | **The app's life** | The copy "goes on in the background", and a process that ends starts the copy again (14.1) | A setup of several minutes: what Android does to it with the app in the background, and what a cut leaves (`*.new`, `cache/tmp`) |
| 8 | **The tools in the APK** | `android/` packs no Python file | The 38 modules (37 at 1.2's measurement, and `chd.py`), `recipes/`, `fixtures/` and the other files the tools read from the root (`make_release.py:122`), as the app's own files where Python can open them by path |
| 9 | **Temporary files and paths** | `tempfile`, `cache/tmp`; `TMPDIR` on Android 8.0 was a defect once (14.6) | Every scratch path inside the home; no path outside the app's folders |
| 10 | **What is refused on the device** | A PSP source needs `ffmpeg` for its sound and logo movie (1.2); a PC source wants `capstone` and the movie's repair | The sentence a player reads when the picked file is a copy the device cannot build from, and what it tells the player to do (make the install on a computer; the folder import stays) |
| 11 | **A new release** | `importer.py stale` names the pieces a release would make differently; a computer still has the disc | On the device the disc is behind a pick that is gone. Keep the disc in the home (about 700 MB), or ask for it again |
| 12 | **RecompLauncher's file** | One `inputs` row for every system; its label names a folder and a CD | Whether one row serves the computers and Android, and whether its checks pass on the file the Android picker hands over |
| | *I0* | | *Seam 1: 8.2. Seam 2: 8.2 and 8.3 (a child Python can be started; one process is a choice). Seams 3, 4 and 11: 8.4 (copy the picked file in first). Seams 5, 6 and 9: 8.1. Seams 7, 10, 12 and 13 are not touched by I0* |
| 13 | **More than one source, languages, mods** | The Sources page is the launcher's, and the launcher does not run on Android (call 4 of the Android round) | Section 4: not this round's, but the home must stay one a later round can add to |

## 2. What "done" means

1. **The same install.** On the device, from each PlayStation disc the round
   takes, as a `.bin` and as a `.chd`, `setup` ends with exit code 0 and every file of `game/` and
   `cache/` has the sha256 the desktop's setup gives from the same disc and
   the same commit. Named exceptions, if any, are listed with their reason.
   `importer.py verify --cache` passes on the device's cache.
   *I0: both halves need named exceptions, and 8.5 lists them. Files under
   `cache/` that record the build time, the source's file name and the
   interpreter differ between any two setups; `verify --cache` ends with
   exit code 1 on every install today, on a computer too.*
2. **The game runs from it.** The ten routes on the Switch give the state
   hash they give today from a copied install
   ([`android-round.md`](android-round.md) 12).
3. **No computer.** From an APK and a disc file alone on the device: install,
   pick, wait, play. Run once in the emulator with nothing pushed by `adb`
   but the two files.
4. **Through RecompLauncher.** On the owner's Switch: Install in
   RecompLauncher, Play, the copy picked from RecompLauncher's place in the
   picker, the game. The owner's.
5. **A cut is safe.** The process ended in each step of the setup: the next
   start says what happened and a second setup ends as proof 1.
6. **The refusals.** A PSP `.iso` or `.chd`, a PC folder's `.zip`, a `.cue`
   alone, a CHD packed with Zstandard (if call 5 leaves that out) and a
   file that is no disc each get one sentence, and the home is unchanged.
7. **The size and the pace, written down.** The APK's size before and after;
   the setup's time and peak memory on the Switch.

## 3. The waves

### Wave I0, the measurements (no app change)

| Unit | What | Gives |
|---|---|---|
| **I0-t** the trace, finished | Section 1.2's runs again with the peak memory and the peak disk use measured, and one run from a `.bin` with no `.cue` and one from a `.chd` | seams 5 and 6 with numbers |
| **I0-a** the pace on ARM64 | The same setup on the Pi (Linux, CPython) from the US disc, as a `.cue` and as a `.chd` (the CHD's extra time is Python's work per hunk, so it grows on a slow device) | a floor for the Switch's time, before any Android work |
| **I0-p** the interpreter | The candidates of seam 1 read: where each comes from, its licence, its size, its least Android version, whether it has every module of 1.2's list (`lzma`, `bz2`, `mmap`, `zlib`, `hashlib`; `lzma` is now needed for every PlayStation CHD, not only for a mod), and whether it is 3.14 or newer, which reads a Zstandard CHD with no wheel. Then one of them started in the emulator from `adb shell` and from inside a probe app, running `importer.py check` | call 1 answered on evidence |
| **I0-c** the child Pythons | Each of the seven sites read: what it needs from a new process (clean globals, a working folder, captured output), and a design that gives it in one process | the design; no code |
| **I0-f** the file | A probe app: `ACTION_OPEN_DOCUMENT`, then a read with seeks through the descriptor, and through a path if Android gives one, on API 26, 29 and 35 | seam 4 answered |
| **I0-r** RecompLauncher on the device | The owner's Switch: what RecompLauncher's place in the picker shows for a `.chd`, a `.cue` with its `.bin`, a `.bin` alone, an `.iso`, a `.zip`, and what our app receives | seams 3 and 12 answered |

### Wave I1, the seams (files mostly disjoint)

| Unit | Seams | What |
|---|---|---|
| **I1-i** the interpreter in the APK | 1, 8 | The Gradle and CMake side: the interpreter, the standard library, our 38 modules and the recipe files in the package; started from Java or from the native side before the game |
| **I1-c** one process | 2 | The design of I0-c, built in `tools/` so the computers take the same path. The gate: every disc's setup on the desktop gives the same files as before, by sha256 |
| **I1-s** the source | 3, 4 | The single-file pick, the disc reached by the road I0-f chose, the `.chd`, the `.bin` with no `.cue` |
| **I1-u** the screen | 5, 6, 7, 10 | The import screen's second road: the free-space check, the progress, the sentences for a refusal and for a cut. Simplified Technical English, as the screen's text is today |

### Wave I2, the first install on a device

The emulator first (x86-64, API 35), then the Switch. Proofs 1 and 3. What
the first run shows that the outline did not expect is written here as run.

### Wave I3, the proofs and the release

Proofs 2, 4, 5, 6 and 7; seam 11 by call 4; the player's page for Android
(owed by the Android round, [`android-round.md`](android-round.md) 15), which
this round changes; the release by call 6.

## 4. Not this round's

- **The importer in C++ (IDEAS I40).** This round keeps the Python and
  carries an interpreter. If call 1 chooses I40, this outline is replaced.
- **A PSP source built on the device.** It needs an ATRAC3plus and H.264
  decoder (1.2). The device refuses it with a sentence (seam 10).
- **A PC source built on the device.**
- **A CHD packed with Zstandard, unless the interpreter is 3.14 or newer.**
  It would need the `zstandard` wheel built for Android. A PlayStation CHD
  with `chdman`'s own codecs is in the round (1.2, call 5).
- **A PSP CHD.** As a PSP `.iso`: refused on the device with a sentence.
- **A second source, a second language, the mods, the Sources page.** They
  are the launcher's, and the launcher's pages on the device are deferred
  ([`android-round.md`](android-round.md) 15.4).
- **Touch and phones.**

## 5. Machines

- **The desktop:** the importer's own gates, the Android build, the
  emulator devices `bof3x26`, `bof3x29` and `bof3x35`.
- **The Pi:** I0-a.
- **The owner's Switch** (LineageOS, Android 15): I0-r, wave I2's second
  half, proofs 2, 4 and 7.
- **GitHub's runners:** the APK's build, as today.

## 6. The owner's calls

1. **The road.** *I0's evidence is in 8.2: python.org's CPython 3.14 made
   the US install inside an app in the emulator, and the APK grows by about
   10 to 13 MB. **Answered 2026-12-14 (the owner): python.org's CPython 3.14 (8.5).*** Carry a CPython in the APK and run the importer as it is
   (this outline), or wait for the importer in C++ (I40). *Proposed: carry
   the interpreter. 1.2 shows a PlayStation disc's setup needs the standard
   library alone, so nothing has to be compiled for Android but the
   interpreter. I0-p answers what it costs before anything is built.*
2. **Which discs the first build takes. Answered 2026-12-14 (the owner,
   "Yes, as proposed"): the five PlayStation discs.** *Proposed: the five PlayStation
   discs; all five set up clean on the desktop (1.2).*
3. **The folder import stays beside the new road. Answered 2026-12-14
   (the owner, "Yes, as proposed"): yes.** *Proposed: yes; it is
   the road for a PSP or PC source and for a second language.*
4. **The disc after the setup** (seam 11). **Answered 2026-12-14 (the
   owner, "Yes, as proposed"): deleted, and asked for again.** *I0: the app
   must copy the picked file into the home to read it at all (8.4), so the
   copy is what is deleted.* The call as it was put: kept in the home, about 700 MB
   more, so a new release can rebuild with no question; or deleted, and the
   app asks for it again when a release needs it. *Proposed: deleted, asked
   for again.*
5. **A CHD. Answered 2026-12-14: in the round.** RecompLauncher's table
   names CHD first for the PlayStation (1.3), the importer reads one since
   pull request 372, and one file answers seam 3's `.cue` problem. *Left
   open: a CHD packed with Zstandard on the device. Proposed: only if the
   interpreter of call 1 is 3.14 or newer; no wheel built for it.*
   *I0: python.org's Android package is 3.14 and its `compression.zstd`
   works in the emulator (8.2), so the condition holds if call 1 takes that
   package. No Zstandard CHD was read on a device.*
6. **The release.** Which version carries it: after 0.4.1 and before the
   macOS build, or with 1.0. *No proposal.*
7. **The APK's size. Answered 2026-12-14 (the owner, "Yes, as
   proposed"): one APK, decided again if the number is large.** *I0: the
   number is about 10 MB, or 13 MB with OpenSSL (8.2).* The interpreter and its library make the APK larger
   by an amount I0-p measures. One APK, or a second one with the importer.
   *Proposed: one APK; decided again if the number is large.*
8. **The file's `inputs` row** (seam 12), if I0-r shows that one row cannot
   serve the computers and Android. *Asked only then.*

## 7. Not verified

- **Everything about Android in this document.** No interpreter ran there.
  *I0: sections 8.2 and 8.4 are measured in the emulator; section 8.6 lists
  what is still not verified.*
- **From memory, not read for this document:** that CPython supports Android
  officially since 3.13 (PEP 738) and that python.org publishes Android
  packages; that an app may execute a program only from its native-library
  folder; that a descriptor from Android's picker can be read through a
  `/proc/self/fd` path. *I0: the first is right for the PEP, but
  python.org's packages start at 3.14 (8.2); the second is right from
  Android 10 for an app's own folders, and the native-library folder does
  run a program (8.2); the third is wrong on API 26 and 35 (8.4).* PEP 738's text, as a search returned it on
  2026-12-14, says subprocesses are supported on Android but a `python3.x`
  executable is not officially supported.
- **Which third-party plugin or build exists for seam 1, and its licence.**
  Two web searches on 2026-12-14 did not settle it.
- **The trace is one run per disc on one machine**, with one disc as the
  only source. A second source, a second language and the mods' steps were
  not traced; `mods.py`, `player_sources.py:850` and `disc_patch_build.py`
  start children the trace did not see.
- **The wider walk's 48 files** follow any `.py` name in a string, so some
  are tools a setup never runs.
- **Whether a PAL disc's second track is read** by a setup. A `.bin` alone
  is taken by `identify` (`player_sources.py:640`); a setup from it is not
  run.
- **The Switch's pace.** No estimate is given.

## 8. Wave I0: what it found (2026-12-14, the desktop and the emulators)

Four units, each an agent in its own folder under `D:\bof3x-runs\i0`, at
`main` `bc76bb9d`. No unit changed the tree. Each unit's logs are in its
folder (`t`, `p`, `c`, `f`); a number below is the unit's, and the
coordinator read these again from the logs: the count and the names of the
files that differ between the device and the desktop (8.2), the two device
setups' exit codes and times (8.2), the comparison of the one-process setup
(8.3), the count of child Pythons (8.3), and the `EACCES` lines of API 35
(8.4). Every time was taken while other units ran setups and emulators on
the same machine. Units **I0-a** (the Pi) and **I0-r** (RecompLauncher on the
Switch) did not run: this machine has no road to the Pi, and I0-r is the
owner's and wants I0-f's probe first.

| Unit | Answer in one line | Section |
|---|---|---|
| **I0-t** the trace | A first setup needs the install's own size and no more; the peak memory is about 300 MB; one temporary-file site; six progress lines | 8.1 |
| **I0-p** the interpreter | python.org's CPython 3.14.11 for Android, embedded in a probe app, made the US install in the emulator: every data file as the desktop's | 8.2 |
| **I0-c** the child Pythons | One process gives the same install on the desktop, by sha256; a design for it | 8.3 |
| **I0-f** the file | The picked file's descriptor cannot be opened as a path on API 26 and 35; copy the file into the home first | 8.4 |

### 8.1 I0-t: the setup on the desktop, measured

The method of 1.2, with a sampler on the whole process tree (memory each
0.11 s, the home's size each 0.5 s), Windows' own peak counters for each
process, and an audit hook in every process for writes outside the home.
CPython 3.13.9; `ffmpeg` off the `PATH`. Each source alone in a new home.

| Run | Setup: exit code, time | Files that differ from the `.cue` run of the same disc |
|---|---|---|
| US `.cue` | 0, 124.4 s | (the reference; 4,070 files, 890,504,829 bytes) |
| US `.bin` alone | 0, 135.1 s | 4: `cache/manifest.toml`, `cache/base/exe/data.toml`, 2 of `cache/build-keys/` |
| US `.chd` | 0, 206.4 s | 10: the same two and 8 of `cache/build-keys/` |
| Europe `.cue` | 0, 136.9 s | (the reference; 888,707,753 bytes) |
| Europe `Track 1` `.bin` alone | 0, 144.7 s | 4, the same kinds |
| Europe `.chd` | 0, 192.2 s | 9 |
| US `.cue`, a second setup over the first | 0, 25.0 s | `cache/manifest.toml` |

- **No third-party import and no program but Python** in any run: nine
  `build_reuse.py globals` and one `loc_build.py all` for each first setup.
- **A `.bin` with no `.cue` sets up** (US, and a PAL disc's first track).
  The differing files were not opened; all are under `cache/`.
- **A CHD costs time in every step that reads the disc**, not in the
  language layer: the US chunks 25.8 s against 10.9 s, the sound 63.6 s
  against 26.7 s, `loc` 79.4 s against 73.4 s.
- **Free space (seam 5).** A first setup's peak is the final install
  (890.5 MB for the US disc): `game.new` and `cache.new` are made and then
  renamed. A setup over an install peaks at twice that (1,781.0 MB, 8,141
  files), at the end of the lay-out and before the swap. At most 13,910
  bytes went outside the home, in a file that was deleted. *1.1 and 1.2
  give 418 and 442 MB; by bytes `game/` is 433.2 MB and `cache/` 457.3 MB.*
- **Memory (seam 6).** The largest process is `importer.py setup`: its peak
  working set is 295 to 300 MB, early in the run. `sources add` peaks at 291
  to 294 MB. Never more than two Python processes ran at once, and the
  sampled sum of the tree did not pass 228 MB. A `tracemalloc` run of `add`
  gives the cause: each disc file is read whole to be hashed
  (`player_sources.py:380`, `psx_disc.py:62` and `:64`), about 3.5 times the
  largest file (82,771,968 bytes). The same cause for the setup's own peak
  is inferred from its size and time, not traced.
- **Progress (seam 6).** `--json-progress` gives six lines for a setup: five
  `progress` and one `done`, and no other line. Step 1 of 3 holds for about
  98 % of the time. The longest time with no line: 73 to 79 s from a `.cue`
  or `.bin`, 100 and 123 s from a CHD.
- **Temporary files (seam 9).** One site writes outside the home:
  `build_reuse.py:458`, a `tempfile.mkstemp` for each step (nine files). With
  `TEMP`, `TMP` and `TMPDIR` set, nothing went elsewhere. `cache/tmp` is not
  used by a disc's setup. Bytecode files are a second road that `TMPDIR`
  does not move: 29 of our modules write 2.2 MB of `.pyc` beside the tools
  unless the interpreter is told otherwise (measured apart; the runs
  themselves had `PYTHONDONTWRITEBYTECODE` set by the session).
- **`importer.py verify --cache` ends with exit code 1 on all seven
  installs**, each with the one line `opt/area4-walls` (HANDOFF item 7's;
  [`disc-gap-fills.md`](disc-gap-fills.md)).
- **The modules a setup loads**, from `sys.modules` at the end of each of 72
  processes: `mods-union.txt` in the unit's folder. Of 1.2's list, `mmap`,
  `concurrent`, `copy`, `fractions` and `traceback` were not loaded by a
  one-language disc setup.

### 8.2 I0-p: the interpreter

**The candidate that ran.** python.org's own Android package, CPython
3.14.11 (2026-12-08), for `x86_64` and `aarch64`: 23.2 and 23.0 MB as
downloaded, each sha256 equal to the release page's. The Sigstore bundles
were read and not verified by a tool. python.org lists no Android package
for 3.13.

| Property | Measured |
|---|---|
| Least Android version | API 24 (`.note.android.ident`), under our 26 |
| Page alignment | 16 KB on all 224 libraries |
| Modules of 1.2 | 51 of 52 import on API 35 and API 26; the one that does not is `_winapi`. `lzma`, `bz2`, `zlib`, `mmap`, `tomllib`, `zipfile`, `hashlib` and `compression.zstd` work |
| `zlib` | The device's own (1.2.8 on API 26, 1.3.0.1 on API 35) |
| Licence | PSF. The package's `LICENSE.txt` has no notice for OpenSSL, SQLite, xz, bzip2, libffi, mpdecimal or zstd, which it carries. None is copyleft from memory; their texts are to be read, and our third-party list must carry them ([`LICENSING.md`](LICENSING.md) 4) |
| No `python` program | The package has none |

**The cost** (computed from the files, not from a built APK): for each ABI,
`libpython`, the 28 extension modules the importer loads and a launcher are
2.84 to 2.95 MB compressed, and OpenSSL's `libcrypto` for `hashlib` is 1.68
to 1.76 MB more. Shared by both ABIs: the standard library cut to what a
setup loads, 1.03 MB, and our tools and their data, 2.90 MB. **The APK grows
by about 9.7 MB, or 13.1 MB with `libcrypto`.** On the device: about 35 to 40
MB with the unpacked library, the tools and their bytecode.

**The runs**, in a probe app (`org.bof3x.tmp.pyprobe`; the interpreter
started in the app's process through `Py_InitializeFromConfig`; the library
and the 38 tools unpacked into the app's files folder, 719 files in 1.0 to
2.4 s), x86-64 emulator:

| Run | API 35 | API 26 |
|---|---|---|
| `importer.py check` | exit code 0, 7.8 to 18.9 s | exit code 0, 7.6 s |
| `sources add` of the US `.bin` (pushed, read by path) | exit code 0, 3.4 to 6.5 s | not run |
| `setup`, `sys.executable` empty (the embedded default) | stops after 25.5 s at `build_reuse.py:249`: `PermissionError: [Errno 13] Permission denied: ''` | not run |
| `setup`, `sys.executable` set to a launcher in the native-library folder | **exit code 0 in 111.6 s and in 126.1 s**; ten child Pythons | not run |

The desktop made the same install in 143 s at the same time.

**The install against the desktop's**, by sha256: 4,070 files on each side,
none missing, **4,059 equal. Every file of `game/` and every data file of
`cache/` is equal.** The 11 that differ: `cache/manifest.toml` (the build
time and the source's path), `cache/base/exe/data.toml` (the source's
name), and the nine `cache/build-keys/*.json`, which record the
interpreter's version and a hash of each function's bytecode
(`build_reuse.py:380`).

**A child Python inside an app** (`targetSdk` 35):

| Started | API 35 | API 26 |
|---|---|---|
| `sys.executable` (empty) | `EACCES` | `EACCES` |
| A launcher packed as `lib*.so`, run from the native-library folder | runs | runs |
| The same launcher copied into the app's files folder | `EACCES` | runs |
| The launcher with native libraries not extracted at install | `ENOENT`: the folder is empty | not run |

So seam 2 is a choice and not a wall. The launcher's road needs the app's
native libraries extracted at install (`useLegacyPackaging`; `android/app`
sets nothing today, and the default for `minSdk` 23 or more is not
extracted), which also extracts the game's own library. PEP 738 says
subprocesses may stop on a later Android.

**How Android's CPython differs for the importer:**
`sys.platform` is `android`; `sys.executable` is empty; the working folder
is `/`; `sys.stdout` and `sys.stderr` go to logcat while `sys.executable` is
empty, so the app must give the setup a stream for its progress lines; no
`TMPDIR` before API 33; `~` is `/data`; `sys.getandroidapilevel()` is the
build's 24.

**Other candidates, read and not run.** A build from source
(`Android/android.py`; Linux or macOS alone, so the WSL here): not needed
while python.org's package exists. Chaquopy (a Gradle plugin, MIT by its
`LICENSE.txt`, least API 24 by its page): not needed for the standard
library alone. BeeWare's Briefcase and python-for-android: not read.

### 8.3 I0-c: the child Pythons

**The sites**, at `bc76bb9d` (1.2's list is right; three lines moved:
`player_sources.py:854` and `:870`, `disc_patch_build.py:1101`):

| Reached by | Site | Why it is a new process |
|---|---|---|
| Every PlayStation setup, nine times | `build_reuse.py:249`, `build_reuse.py globals` | It reads the tools' module values as the modules define them, before a build fills them |
| Every PlayStation setup, once for a language | `importer.py:1456`, `loc_build.py all` | `loc_build` keeps the disc's state in its module's globals (twelve `global` statements) |
| A PC source | `importer.py:1414` | as above |
| A second language | `player_sources.py:854`, in a thread pool (`:870`): the only children that run at the same time | `ruby_build.py second` |
| A mod | `mods.py:1110`, `disc_patch_build.py:1101` | |
| The self-test alone | `mods.py:1900` | not a player's step |

A child gets clean tools modules, its own `sys.argv`, captured output and an
exit code. It uses no working folder, no thread and no signal. *The unit's
report counts ten `globals` children; its own timing file and I0-t's hook
both show nine, with `loc_build` the tenth child.*

**The experiment** (`D:\bof3x-runs\i0\c\onepro.diff`, 221 lines, not in the
tree): a seam in `tools/build_reuse.py` that runs a tool in the setup's own
process with every tools module taken out of `sys.modules` and loaded
again, `sys.argv`, the environment, the three streams and the working
folder saved and put back, and `SystemExit` turned into an exit code. US
disc, CPython 3.13.9, Windows:

| Run | Exit code | Time | Peak memory, the whole tree |
|---|---|---|---|
| Children, as today (three runs) | 0 | 139.0, 145.6, 149.4 s | 194.9, 191.4, 184.8 MB |
| One process (two runs) | 0 | 144.3, 172.2 s | 162.1, 173.3 MB |

**One process against children: 1 of 4,070 files differs,
`cache/manifest.toml`, in its `built` line alone.** Two runs with children
differ in the same line. One fix was needed on the way: in one process the
step's record saw `loc_build`'s module body run, and a child's record does
not; without the fix `cache/build-keys/loc-en-US.json` differed. Whether one
process is slower is not settled (the machine was loaded).

**The design, proposed.**

| | (a) One process, one seam | (b) Sub-interpreters | (c) Children on computers, one process on Android | (d) Children on Android too |
|---|---|---|---|---|
| Same path on every system | yes | yes | **no: the desktop's gate does not run the device's path** | yes |
| Measured | the US disc, equal | no | no | the US disc in the emulator (8.2) |
| Needs | nothing native | Python 3.14 for the public module; the Windows release carries 3.13 | two roads kept alike | a launcher built for two ABIs; libraries extracted at install; Android keeps subprocesses |

Proposed: **(a)**, with (d) kept as the way back if a module turns up that
the seam cannot make clean. The seam, in `tools/build_reuse.py`:

```python
def run_tool(script: str, argv: list[str]) -> ToolRun  # .returncode, .stdout, .stderr
def _globals_fresh(wanted: dict[str, list[str]]) -> dict[str, dict[str, str]]
```

The files unit I1-c changes: `build_reuse.py`; `importer.py` (`:1414`,
`:1456`); `player_sources.py:854`, where the second languages then run one
after another (one recorder and one `sys.stdout` cannot serve threads; the
results' order is fixed already); `mods.py:1110`;
`disc_patch_build.py:1101`. The gate: each of the five discs, as `.cue` and
as `.chd`, set up by the commit before and the commit after, every file
equal by sha256 but `cache/manifest.toml`'s `built` line.

**What else in a setup assumes a computer** (read): `tempfile.mkstemp` in
the system's temporary folder (`build_reuse.py:458`; the app must set
`TMPDIR` to a folder that exists, and not `cache/tmp`, which a first setup
does not have); `sys.stdout.reconfigure(encoding="utf-8")`
(`importer.py:3194`; the app's stream must take that call); hard links and
symbolic links, each with a copy as its fallback. No file lock and no other
use of `sys.executable` in the 38 modules.

**The build keys and two interpreters.** `cache/build-keys/` lets a later
setup take a piece from the cache and lets `importer.py stale` name what a
release would make differently. A record made by another Python reads as
stale ("another Python", `build_reuse.py:396`). So a cache made by 3.13 on a
computer and one made by 3.14 on the device hold the same data and each
reads as stale to the other's interpreter: a setup with `--reuse` then
builds everything again. The game does not read these files.

### 8.4 I0-f: the picked file

Two probe apps of the unit's own (`org.bof3x.tmp.fileprobe`, and a second
app with two `DocumentsProvider`s: one that hands out a real file, one that
hands out a pipe, as a provider that streams does). A 738 MB file of a
counter pattern, no game data. API 26, 29 and 35 in the emulator; at least
one pick on each through the real picker, driven by `uiautomator`.

| Question | API 26 | API 29 | API 35 |
|---|---|---|---|
| The descriptor of a file in Downloads: seeks, 256 reads at far offsets right | yes | yes | yes |
| `/proc/self/fd/N` of that descriptor opened as a path (Java, and C with the calls CPython makes) | **`EACCES`** | opens | **`EACCES`** |
| The path `readlink` gives, opened | `EACCES` | `EACCES` | `EACCES` |
| Another app's provider, a real file: the descriptor seeks; as a path | yes; `EACCES` | yes; `EACCES` | yes; `EACCES` |
| Another app's provider, a pipe: seek | `ESPIPE` | `ESPIPE` | `ESPIPE` |
| A `.cue` picked alone: its `.bin` reached by any road tried | no | no | no |
| A `.cue` and its `.bin` picked together (`EXTRA_ALLOW_MULTIPLE`) | both open | both open | both open |
| The grant after the process is killed, not persisted | kept | kept | **gone** |
| The grant after a restart of the device, persisted (`ACTION_OPEN_DOCUMENT` alone can) | kept | kept | kept |
| A copy of the 738 MB file into the app's external files folder | 4.4 s | 1.4 s | 1.7 s |

- **Seam 4: copy the picked file into the home first, as the one road.**
  The importer opens a path. The path road fails on two of the three
  levels, and for another app's provider on all three; RecompLauncher's
  offer is another app's provider. A copy serves a file and a pipe alike
  and gives the importer a real name with its extension. Its cost is the
  disc's size in free space for the time of the setup (about 480 MB for a
  `.bin`, 152 MB for a CHD), and call 4 already deletes it. The copy's
  times are an emulator's on the host's disk, not a device's.
- **Seam 3: the intent.** `ACTION_OPEN_DOCUMENT`, `CATEGORY_OPENABLE`, type
  `*/*`, no `EXTRA_MIME_TYPES` (Android gives `.cue`, `.chd` and `.bin` the
  type `application/octet-stream`, and a filter for a made-up type greys
  them all), `EXTRA_ALLOW_MULTIPLE` so that a `.cue` can come with its
  `.bin`. Not `ACTION_GET_CONTENT`: its grant cannot be persisted. The
  file's kind is read from `OpenableColumns.DISPLAY_NAME` and from the
  file's first bytes; the URI has no extension from API 29.
- **Seam 11.** A grant that is not persisted is gone when the process ends
  on API 35. With call 4 the app keeps no grant and asks again.
- `TMPDIR` is not set in an app's process on API 26 and 29 (as
  [`android-round.md`](android-round.md) 14.6 found).

The unit's sketch of the pick and the copy is in its report
(`D:\bof3x-runs\i0\f`, the probe's Java); it is the unit's own code.

### 8.5 What I0 changes in the plan

1. **Proof 1's named exceptions** (section 2): `cache/manifest.toml` (the
   build time, the source's path), `cache/base/exe/data.toml` (the source's
   name) and `cache/build-keys/*.json` (the interpreter, the source). Every
   other file equal. `verify --cache`: the same lines as the desktop's
   install gives, which today is the one `opt/area4-walls` line.
2. **Seam 2 by one process** (8.3), if the owner takes it: unit I1-c as
   planned, and no launcher in the APK.
3. **Seam 4 by a copy** (8.4): unit I1-s copies the picked file or files
   into a scratch folder in the home and gives the importer that path. The
   free-space check (seam 5) is then the disc's size, and the install's size
   (about 0.9 GB), and the install's size again when an install is there.
4. **New work for wave I1, from 8.1:**
   - the whole-file reads made into reads in pieces
     (`player_sources.py:380`, `psx_disc.py:59`..`64`): about 300 MB of
     peak memory, most of it this, on a device with other apps;
   - progress lines inside step 1, or a moving sign on the screen: a
     device will show nothing for minutes otherwise;
   - `TMPDIR` set by the app to a folder in the home, and the bytecode
     either packed ready or sent to a folder in the home.
5. **The streams.** The app gives the setup a `sys.stdout` of its own for
   the progress lines (8.2, 8.3); nothing reads descriptor 1.
6. **`hashlib` with or without OpenSSL** (3.4 MB for the two ABIs): not
   measured. The interpreter falls back to its built-in hashes without it;
   the speed of a setup that way is a run for I1-i.

**For the owner, new with I0:**

- **Call 1**, with 8.2's evidence. **Answered 2026-12-14 (the owner, "Yes, both"):** *python.org's CPython 3.14
  package in the APK.*
- **Call 9, the child Pythons.** One process on every system (8.3, (a)), or
  a launcher in the APK and children as today (d). **Answered 2026-12-14 (the owner, "Yes, both"): one process.**
- **Call 10, two interpreters.** The Windows release carries CPython 3.13
  and the device would carry 3.14, so an install copied from a computer
  reads as stale on the device, and the other way (8.3). It matters when
  the device first runs `stale` or a second setup on a copied install.
  Move the computers' release to 3.14 too, or leave the interpreter's
  version out of what makes a piece stale. *No proposal: it wants a look at
  why the version is in the key.*
- **Call 5's open part** falls with call 1: a 3.14 interpreter reads a
  Zstandard CHD.

### 8.6 Not verified

- **Anything on ARM64, on the Switch or on any real device.** Every Android
  run is the x86-64 emulator. No pace for a device.
- **I0-a and I0-r**, not run.
- **A setup from a picked file**, end to end; a `.chd` or a Zstandard CHD
  on a device; a setup on API 26 or 29 (the checks ran there, the setup did
  not).
- **One process on Android**, and with CPython 3.14: the experiment is
  Windows and 3.13.9, the US disc alone. The second-language, mod and
  disc-patch sites are designed and not built. A failing tool and Ctrl-C in
  one process: not run.
- **The APK's size**: summed from compressed files, no APK built with the
  cut. **Memory on Android** (PSS): not measured; 8.1's numbers are
  Windows'.
- **The licences of what the Python package carries**: from memory.
- **What is inside the files that differ** between a `.bin`'s and a
  `.cue`'s install (8.1): not opened.
- **Japan, France and Germany** were not run again in I0.
- **RecompLauncher's provider**: whether it hands out a file or a pipe, and
  what type it gives a `.chd`. A microSD card's files, and files over 2 GB:
  not probed.
- **An incident:** I0-p started the device `bof3x35` with `-data`,
  `-wipe-data` and `-partition-size`; the emulator refused the size after
  it had deleted the device's own user data (two installed apps of the
  game, six probe apps). The device was set up again the same day.

## 9. Wave I1: what was built (2026-12-14 and 15, the desktop and the emulators)

Seven units, each a worker in its own worktree under `D:\bof3x-runs\i1`,
merged one at a time into `android-install/round`. The numbers are each
unit's own (`D:\bof3x-runs\i1\<unit>\`); "checked" names what the
coordinator ran or read again.

| Unit | What it built | Its gate, as run |
|---|---|---|
| I1-c | No child Python in a setup: every tool runs in the one process (`build_reuse.run_tool`). A damaged image ends with one sentence, where it looped until killed | 15 jobs (five discs as `.cue` and `.chd`, US plus Japan, a setup over an install, the furigana mod, the disc patch, a failing case): every data file of `game/` and `cache/` equal by sha256 before and after |
| I1-i | python.org's CPython 3.14.11 and the importer in the APK, fetched at build by pinned hash; `Bof3xSetup` runs a command in the `:setup` process | A US setup in the API 35 emulator equal to the desktop's but for the named files; the game started from it |
| I1-s | `Bof3xDisc`: the pick, the first refusals, the copy into the home | API 26 and 29: a picker run, a pipe provider, a cancel, a kill in the copy, too little space |
| I1-r | The second-language rows are built only with `--second-rows`; a box on Data, Sources (off by default; on when the install holds such rows); Settings says how to build a row that is not built. DIV-0156 amended | With the box on, the same 5,003 files as before; off, 424 files fewer (two `opt/ruby-*` layers and their records) and `stale` reads fresh. Checked: the counts, two captures |
| I1-u | The screen's second road (`Bof3xDiscRoad`, `Bof3xWork`): pick, copy, setup with a bar, refusals, cancel, and the home put back after a cut | Table below. Checked: its proof 1 table and one run's log |
| I1-m | Disc files read in pieces; progress lines in the long first step (`--permille`); no file outside the home; the language layer's label search done once | The 15 jobs equal again. Peak 155 to 178 MB (was about 285); US setup 53 s (was 111). Checked: a US plus Japan setup with rows at the merged tip, 69 s, 5,003 files, 14 bookkeeping files differ |
| I1-l | The computers' launcher reads the part done: the bar follows the whole setup, the log has one line per part | 5,877 config checks, 0 failures; the same tests under g++ in the WSL; `--prepare` ends 0 |

**I1-u's runs, a fresh APK and the disc alone in Downloads (x86-64
emulators):**

| Android | Disc file | Pick to title |
|---|---|---|
| API 35 | US `.bin` | 152 s |
| API 35 | Japan `.cue` + `.bin` | 174 s |
| API 35 | US `.zip` | 154 s |
| API 35 | US `.chd` | 396 s (a notification question stood unanswered; the work took 188 s) |
| API 29 | US `.chd` | 244 s |
| API 26 | US `.chd` | the install in 187 s; no title (no Vulkan in that image) |

Each install equals the desktop's by sha256 but for ten named files:
`cache/manifest.toml` and nine `cache/build-keys/*.json`.

**What a player meets that is new:** the app asks for the notification
permission at the first setup (a refusal does not stop the setup); the
source row stays after the disc copy is deleted (seam 11, call 4), so a
later setup with the file gone stops before it changes anything.

**Costs and faults found, not fixed here:**

- The second-language step is serial on computers (one process). The
  docs' 124 s for 20 pairs is the figure from before it was parallel.
- The disc-patch mod peaks near 0.93 GB, as before this round.
- **The swap window.** A cut between `game` to `game.old` and `game.new`
  to `game` can let the next setup delete `game.old`, which may hold
  saves. The disc road restores around it; the folder import and a
  computer's setup do not.
- `importer.py verify --cache` ends 1 on an install with second-language
  rows or `opt/area4-walls`, on a computer too.
- A launcher of this round with an importer from before it fails on
  `--permille`.
- The Android screen has no box for the second-language rows: the device
  builds none.
- The Data, Sources page showed an empty "Your sources" in one capture
  taken in a first build. Not looked into.

## 10. Wave I2: the Switch (2026-12-15, 01:10 to 06:15)

Unit I2-s, on the owner's Switch (LineageOS, Tegra X1, arm64), at the
owner's word. The APK is the round's `b76abea4` built as its own app,
`io.github.kerokline.bof3x.i2s` (48,983,912 B, `check_apk.sh` 0). Notes
and raw files: `D:\bof3x-runs\i2\s\` (`as-run.md`, `p1-*.sha`,
`ref\`, `wsl\`). Checked by the coordinator: the hash lists counted
again, the twenty routes' result lines, and the Switch's packages and
Downloads read after the run.

### 10.1 Proof 3 on arm64: the install made on the device

Driven as a player: the pad on our screen, taps in Android's picker.

| Disc file | Copy | Identify | Setup | Pick to finished | Peak PSS, app / setup |
|---|---|---|---|---|---|
| US `.chd` | 3.0 s | 130.4 s | 1,347 s | 1,483 s | 116.7 / 176.7 MB |
| US `.cue` + two tracks | 8.4 s | 18.0 s | 764 s | 793 s | 118.5 / 165.1 MB |
| Europe `.chd` | 2.4 s | 128.9 s | 1,334 s | 1,468 s | 118.3 / 177.1 MB |
| Japan `.cue` + `.bin` | 5.3 s | 17.6 s | 752 s | 778 s | 118.7 / 164.9 MB |
| US `.zip` | 3.8 s | 25.9 s | 749 s | 782 s | 116.5 / 165.5 MB |

- Every run reached the title, drawn by Vulkan.
- One run with the APK from before I1-m (US `.chd`): 2,408 s. Its
  language step took 958 s; after I1-m, 147 s.
- The Switch's profile holds the CPU at 1.224 GHz of 2.091; the heat
  reading stayed under 37 C.
- **The bar** never goes down and ends at 1000. It stands at 0 through
  the identify (130 s for a `.chd`, which prints no line), and for 65 s
  at 870 (the language layer's first percent). The weights do not fit
  this device: the sound is 220 to 690, the language layer 870 to 962.

### 10.2 Proof 1 on the device

sha256 of every file of `game/` and `cache/` against a desktop setup from
the same disc at the same commit: 4,070 of 4,070 files (Japan 4,068),
and the same ten named files differ, on all seven installs. **Pass.**

### 10.3 The app's life, and the refusals

- **A forced stop** in the language step: the next start says the setup
  was cut, and the home is as before the pick. **Pass.**
- **Home, the screen off, another app in front:** the setup ended away,
  exit 0 after 807.8 s; on return the finished sentence stands. **Pass.**
- **Refusals,** the home's listing equal before and after each: a PSP
  `.iso` (22 s), a PSP `.chd` (102 s, the identify), a PSP `.zip`
  (12 s), a `.cue` alone (3 s, before any copy), a text file (3 s).
- A file pushed with `adb` is not in the picker until the media scanner
  has run. The picker opens at Recent.

### 10.4 RecompLauncher (I0-r, in part)

Its app 0.95.0-beta.2 is installed and declares a documents provider
(`com.recomplauncher.app.copies`), but **no root of it shows in the
picker**. Most likely it holds no copy to show. Picking from its place is
not verified.

### 10.5 The ten routes

- **(a) The references' install** (orig6's, pushed into the test app's
  home, 6,702 of 6,702 files equal): ten done, no FATAL, no CRASH.
  Against `win64-narrow` every route differs on the four pages
  `0x66B000`, `0x7C9000`, `0x7DE000`, `0x939000` and nothing else;
  against the x86-64 Linux build at k 3, on `0x939000` alone (shop also
  its known jingle window). `android-round.md` section 12's result, at
  this tip.
- **(b) The install made on the device** (US, `en-US`): ten done; against
  the Linux build on a desktop-made install from the same disc,
  `0x939000` alone. **Proof 1's accepted terms hold on the device-made
  install.**
- **A harness fault found on the way:** a disc-only install has no
  `BOF3.CFG`, so the first pass ran with `Cfg_Fullscreen` 1 and page
  `0x65D000` differed. The runner now writes the run's `BOF3.CFG` as the
  desktop harness does. Any route runner on a disc-only install needs
  the same.
- **(c) Frame times and music, the first Switch references**
  (`ref\frames_*`, `ref\music_*`; pacing on, k 3): the mean is 33.36 ms
  on every route; the engine's 1 % lows are 9.9 to 13.8 a second, the
  longest pass 78 to 130 ms.
- **A finding, not looked into:** about 7 % of passes hold a
  `Sound_Tick` of about 40 ms (to 59), every 12 to 13 frames, and those
  passes run about 70 ms. field_menu 109 of 1,589 passes, combat 202 of
  2,642, whelpBoss 784 of 13,281; the WSL runs have none. It sets the
  lows above.

### 10.6 Not verified

- `verify --cache` by the device's own interpreter; a reboot in a setup.
- RecompLauncher's place in the picker (10.4); I0-a, the Pi's pace.
- The PC-source, cooked `.iso` and changed-disc refusals.
- Japan's routes; the page comparisons were not counted again by the
  coordinator.
- A music level compared against a real output on a computer: the WSL's
  device is a dummy.
- An APK or a launcher built from the round's last tip by the
  coordinator; CI.

### 10.7 Left on the Switch

The test app with the install it made from the owner's US `.zip`. The
owner's two apps, their homes, and the owner's files in Downloads are as
they were (sha256 equal at the start and the end). No setting changed.
