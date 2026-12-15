# The install made on the device (Android): the round outline

**Status:** DRAFT (2026-12-14; staged at the owner's word, "lets go ahead and
stage the round"). Nothing is built and nothing ran on Android for this
document. A CHD is in the round's scope since 2026-12-14 (the owner's word,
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
- No setup has run on an ARM64 Linux machine. The Pi and the WSL can, today.
- The setup's peak memory and its free-space need are not measured.
- RecompLauncher's offer in the picker has not been seen with our app: the
  app has never asked for a single file.
- A setup from a file reached through a content URI, not a path.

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
| 13 | **More than one source, languages, mods** | The Sources page is the launcher's, and the launcher does not run on Android (call 4 of the Android round) | Section 4: not this round's, but the home must stay one a later round can add to |

## 2. What "done" means

1. **The same install.** On the device, from each PlayStation disc the round
   takes, as a `.bin` and as a `.chd`, `setup` ends with exit code 0 and every file of `game/` and
   `cache/` has the sha256 the desktop's setup gives from the same disc and
   the same commit. Named exceptions, if any, are listed with their reason.
   `importer.py verify --cache` passes on the device's cache.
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

1. **The road.** Carry a CPython in the APK and run the importer as it is
   (this outline), or wait for the importer in C++ (I40). *Proposed: carry
   the interpreter. 1.2 shows a PlayStation disc's setup needs the standard
   library alone, so nothing has to be compiled for Android but the
   interpreter. I0-p answers what it costs before anything is built.*
2. **Which discs the first build takes.** *Proposed: the five PlayStation
   discs; all five set up clean on the desktop (1.2).*
3. **The folder import stays beside the new road.** *Proposed: yes; it is
   the road for a PSP or PC source and for a second language.*
4. **The disc after the setup** (seam 11): kept in the home, about 700 MB
   more, so a new release can rebuild with no question; or deleted, and the
   app asks for it again when a release needs it. *Proposed: deleted, asked
   for again.*
5. **A CHD. Answered 2026-12-14: in the round.** RecompLauncher's table
   names CHD first for the PlayStation (1.3), the importer reads one since
   pull request 372, and one file answers seam 3's `.cue` problem. *Left
   open: a CHD packed with Zstandard on the device. Proposed: only if the
   interpreter of call 1 is 3.14 or newer; no wheel built for it.*
6. **The release.** Which version carries it: after 0.4.1 and before the
   macOS build, or with 1.0. *No proposal.*
7. **The APK's size.** The interpreter and its library make the APK larger
   by an amount I0-p measures. One APK, or a second one with the importer.
   *Proposed: one APK; decided again if the number is large.*
8. **The file's `inputs` row** (seam 12), if I0-r shows that one row cannot
   serve the computers and Android. *Asked only then.*

## 7. Not verified

- **Everything about Android in this document.** No interpreter ran there.
- **From memory, not read for this document:** that CPython supports Android
  officially since 3.13 (PEP 738) and that python.org publishes Android
  packages; that an app may execute a program only from its native-library
  folder; that a descriptor from Android's picker can be read through a
  `/proc/self/fd` path. PEP 738's text, as a search returned it on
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
