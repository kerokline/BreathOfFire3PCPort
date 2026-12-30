# What is left with RecompLauncher: the round outline

**Status:** IN PROGRESS (2026-12-14: **waves L0, L1 and L2 ran, and a gate on
the merged tip**, on the branch `recomplauncher/round`, merged as PR #368 and released in `v0.5.0-beta.5`; wave L3, the owner's
proofs and the 0.4.1 release, is left. Each lane's record is a section "as
run" below, from "L0-n as run" to "The silent refusal, as fixed"; where one
differs from sections 1 to 5, the record is right and the outline is the plan
as it stood on 2026-12-13. The owner answered calls 1 to 5, 12 and 14 (each
lane's record says how it was built); the calls still open are in
[`HANDOFF.md`](HANDOFF.md) item 0. The home's move, L2-h, left this round for
the macOS round.) **The outline, as staged on 2026-12-13:** every line that names our source was read at `main`
`44a41a08` (the PR #366 merge) on the Pi. What RecompLauncher asks was read
the same day in three places: the SDK's one-file reference
(`recomplauncher-agent.md`, `elripalda/RecompLauncher-SDK` at `d434aa01`,
2026-12-11), RecompLauncher's own guide (`docs/DEVELOPERS.md` and
`docs/ANDROID.md`, `elripalda/RecompLauncher`, branch `main`), and the
achievements library (`elripalda/RecompAchievements` at `3b95f14d`). **No
RecompLauncher ran for this document**, and the Pi has none. A line that
rests on what the owner saw is marked with its date. The sizes of the waves
are a plan.

**What the round is for:** every part of RecompLauncher that a player can
meet works with the port, from our own `recomplauncher.json` and our own
code: the right download, a setup from the player's copy on RecompLauncher's
screen, the settings, the saves on a PC and on Android, and the last calls of
Recomp Achievements. It joins what four notes leave open and does not repeat
their findings:

| Note | Holds |
|---|---|
| [`recomplauncher.md`](recomplauncher.md) | The file as it is: the start, the saves, seven settings rows, the exit codes; section 3's open list |
| [`achievements-round.md`](achievements-round.md), [`achievements-recomp.md`](achievements-recomp.md) | Recomp Achievements: what is built, what has run, what is not seen |
| [`IDEAS.md`](IDEAS.md) I78 | Android cloud saves: our own save door |
| [`IDEAS.md`](IDEAS.md) I79, I41 | The bindings on RecompLauncher's page (parked); CHD and CSO sources |

**What is already decided** (not asked again in section 6):

- Our own launcher stays, and stays the program Play starts. It does what
  it does today when RecompLauncher did not start it ([`recomplauncher.md`](recomplauncher.md) 2).
- RecompLauncher's page gets the settings a player chooses before the game
  starts; the rest stay in our window or go to the panel in the game (the
  owner, 2026-12-12; [`recomplauncher.md`](recomplauncher.md) 4).
- Android cloud saves go through a save door of our own, written from a
  description and **never from RecompLauncher's GPL-3.0
  `RecompSaveDoor.java`** (the owner, 2026-12-09; I78; [`LICENSING.md`](LICENSING.md) 4).
- Our launcher makes no `rl_ach_*` call (the library's licence, section 3;
  [`THIRD_PARTY.md`](THIRD_PARTY.md) 9).
- The release holds no game data, and neither does a manifest: no value
  in `dumps` or `ids` is made up (hard rule 1; the SDK's own rule).

## 1. Where the tree stands

### 1.1 What already holds

| Piece | State | Source |
|---|---|---|
| The file in every release | `recomplauncher.json` at the repository's root; `tools/make_release.py` copies it to the top of both zips and both tarballs | [`recomplauncher.md`](recomplauncher.md) 1 |
| The start | Play starts `bof3x-launcher.exe` or `bof3x-launcher`. Under `RECOMPLAUNCHER` the launcher waits for the game and ends with its code (`src/launcher/start.cpp:106`) | [`recomplauncher.md`](recomplauncher.md) 3; PR #344 |
| The session | RecompLauncher follows the game after our launcher's hand-over; play time and the save backup last until the game closes (the owner's install, 2026-12-08) | [`recomplauncher.md`](recomplauncher.md) 3 |
| Saves, folders, actions | `saves` is `{install}/game/BISLPS*.DAT`; two folders, two buttons | the file |
| Settings | Seven rows in two groups, written to `bof3x.ini` as `bof3x/<key>` | [`recomplauncher.md`](recomplauncher.md) 4; PR #360 |
| Exit codes | `"1": "ok"`, `"3"`: the `Fatal` sentence | the file |
| Where the game writes | Only in the program's folder, which is `{install}` (`src/common/home.h`: `BOF3X_HOME`, else the program's folder). No self-update | [`recomplauncher.md`](recomplauncher.md) 2 |
| Recomp Achievements | The library pinned at `89f4c47b`; 160 event names; `tools/achievements/list.json`, 92 rows, held to the events in CI; Ranked runs (DIV-0255); four leaderboards; the earlier reports at a load; Casual marks. A ranked New Game sent four events and an unlock showed (the owner, 2026-12-09) | [`STATUS.md`](STATUS.md) "Achievements"; [`achievements-recomp.md`](achievements-recomp.md) 3f |
| Android | The release holds a signed APK; the app reads `RL_SESSION` from the intent (`src/hook/android_start.cpp:278`); the owner installed and played through RecompLauncher on the Switch (2026-12-09) | PR #350; [`HANDOFF.md`](HANDOFF.md) item 5 |
| The pieces of a setup with no window | `tools/importer.py` has `identify`, `sources add --json`, `setup --json-progress` and `stale`; the Sources page runs them (`src/launcher/ui/page_sources.cpp:114`..`174`, `:514`) | the files |

### 1.2 What no machine has done

- **The file has never been checked in RecompLauncher's Developer tab.** Not
  the seven rows, not the exit codes ([`recomplauncher.md`](recomplauncher.md)
  3 and 4, "Not done").
- **The launcher's wait and code 3 are not seen under RecompLauncher itself**,
  only with `BOF3X_WAIT=1` ([`recomplauncher.md`](recomplauncher.md) 3).
- **A Windows player gets the developer's build.** RecompLauncher
  0.95.0-beta.1 installed `-win-x64.zip` and offers no choice (measured
  2026-12-08, [`recomplauncher.md`](recomplauncher.md) 3). Nothing was
  changed since: `v0.4.0-beta.4` has the same two names (`gh release view`,
  2026-12-13).
- **Nothing of Easy Setup exists.** The file has no `inputs` and no
  `prepare`; the launcher has no `--prepare` (its arguments:
  `src/launcher/ui/main.cpp:766`..`812`), and its `--game` names an
  install's game folder, not the player's copy.
- **No source reads `RECOMPLAUNCHER_DATA`, `RECOMPLAUNCHER_MODE` or
  `RECOMPLAUNCHER_PAD`** (grep of `src` and `android`, 2026-12-13: only
  `RECOMPLAUNCHER` and `RL_SESSION` are read).
- **No save door.** `android/app/src/main/AndroidManifest.xml` has no
  provider and no `<queries>`; the file has no `android_saves_shared`.
  RecompLauncher on Android cannot back up our saves (a known issue of
  `v0.3.0-beta.3`).
- **The "now playing" line is not sent**: no call of `rl_ach_presence` is
  in `src` ([`achievements-recomp.md`](achievements-recomp.md) 3e).
- **Not seen under a real session:** the earlier batch at a load, a Casual
  session (a quickload, a cheat), a leaderboard value in the hub, the
  list's review ([`achievements-recomp.md`](achievements-recomp.md) 3d, 3f, 6).
  On the Switch, the session through RecompLauncher on the device itself.
- **The README has no badge** (grep of `README.md`: no "RecompLauncher").
- **Every release is a pre-release.** Whether RecompLauncher's team has
  opened ours as a beta is not written down anywhere (call 12).

### 1.3 The seams

Each row is a thing RecompLauncher offers or asks that the port does not
meet yet. "Asks" is from the two guides of the header.

| # | Seam | What RecompLauncher asks | Where we stand |
|---|---|---|---|
| 1 | **The download's name** | The system and the processor in each file's name; a file with `debug`, `symbols`, `pdb` or `source` in its name is never taken; ARM builds say `arm64`; an APK says `android` and the processor | `-win.zip` (32-bit, the players' build) and `-win-x64.zip` (the developer's): the second is taken. `-linux-aarch64.tar.gz` and `-android.apk` do not say `arm64`. `furigana-<v>.zip`, a mod, is in the release with no system in its name. Which words the picker reads is not read (L0-n) |
| 2 | **The `system` block** | The oldest Windows, the oldest glibc, the graphics API and version for each build; the page shows them and warns an older PC | No block. The values are to be measured, not guessed: the Windows floor of both builds, the glibc of each tarball's build machine, the API by renderer |
| 3 | **Easy Setup: the copy** | `inputs` with a check; "Verified Copies" needs `check.ids` (a PlayStation disc's serial) or `dumps` (a size and a CRC32 from Redump) | None. Our game takes one or several of: the PC folder, its CD's `.iso`, a `.zip`; a PlayStation `.cue`/`.bin` of five releases; a PSP `.iso` of two ([`install-sources.md`](install-sources.md) 4). One input, several inputs or "editions" is call 3 |
| 4 | **Easy Setup: the build** | A `prepare` step: the one shipped program with a flag, no window, no question, `progress 0.4 Text` lines, exit 0, a `done` list, a check that prints "Already built" for a build that is current; run again at every new release | The importer's commands do the work and `stale` is the check (1.1); the wrapper in `bof3x-launcher` is not written. Linux has no bundled Python and a PSP source needs the player's `ffmpeg`: the step must stop with a code and a sentence in `setup.log` |
| 5 | **The copy passed in** | `--game <path>` for the player's copy (Recomp Standards) | Our `--game` means another thing (1.2). The new flag needs another name or a rule |
| 6 | **The file formats** | PS1: CHD, BIN/CUE, ISO. PSP: CHD, ISO, CSO | BIN/CUE and the PSP ISO are read; CHD and CSO are refused with a sentence (IDEAS I41). A 2,048-byte PlayStation `.iso` is refused, by measurement ([`install-sources.md`](install-sources.md) 4) |
| 7 | **One data path** | `{data}` (`{install}/recompdata`, given as `RECOMPLAUNCHER_DATA`) for all that the game makes; caches under `{data}/cache`. Writing in `{install}` is allowed. On a Mac only `{data}` reaches the game | Everything is beside the program. `BOF3X_HOME` is the one switch, so the seam is one place (`home.h`); the cost is that an install made before the move is not found after it (call 4) |
| 8 | **Big Picture and the pad** | `RECOMPLAUNCHER_MODE=bigpicture`: start full screen, be playable to the end on a pad, skip a window of our own. `RECOMPLAUNCHER_PAD`: `xbox` or `playstation`, for the prompts | Neither is read. Whether our settings window can be worked with a pad alone is not read. The game's own prompts are the PlayStation's |
| 9 | **Looks (ReShade, Windows)** | A game that draws with more than one API names the settings key in `looks.graphics_key`; a game with its own filters may say `"allowed": false` and a reason | No `looks`. Our `api=` row is that key, and we have filters of our own (`filter=`, `screen=`). Whether ReShade draws over either renderer is not tried (call 10) |
| 10 | **Android cloud saves** | A provider `${applicationId}.recompsaves` with a `recomplauncher.saves` list of folders, a `<queries>` entry, each caller checked by package and certificate; `android_saves_shared: true` in the PC file when both builds save the same files | I78: nothing built. **The guide still gives no request protocol** (read 2026-12-13: it describes the manifest and says to copy their file). The door names folders, and our saves share `game/` with the install |
| 11 | **The APK** | `android` and `arm64` in the name; for TV boxes a `LEANBACK_LAUNCHER` category and a banner | The name lacks `arm64`. The touchscreen is already not required (`AndroidManifest.xml:15`); no leanback category, no banner. A banner is a picture: no game art is in the repository |
| 12 | **"Now playing"** | `rl_ach_presence(text)`, sent when the line changes | Not called. What the line says is call 6 |
| 13 | **The RetroAchievements note** | `"retroachievements": true` in the file when the release signs in to RetroAchievements itself | Ours does (PR #348); the key is not in the file. The SDK's schema at `d434aa01` does not list it and refuses unknown keys, so the key is checked against the live schema first (L0-m) |
| 14 | **The library's pin** | - | Two commits after our pin, both docs: icons for each achievement in the list format, the leaderboards step by step. The licence file and `sdk/include` did not change (`git diff 89f4c47b..3b95f14d`). Whether `list.json` should carry icons is the hub's to answer |
| 15 | **The Linux AppImage** | "A tarball and an AppImage of the same folder" | A tarball alone. RecompLauncher unpacks an AppImage and plays from the folder, so the tarball already plays (call 8) |
| 16 | **The badge and the page** | The "Get it on RecompLauncher" badge near the README's top; a "How to play" at its top | No badge (call 11) |
| 17 | **The bindings row** | One line per action | Ours is one line per key. IDEAS I79, parked; its first step is a try in the Developer tab, which L0-d can carry |

Not a seam, by reading: the saves' backup on a PC, the log in a crash
report, the update over the folder (`sources.toml`, `cache/`, `game/` and
`bof3x.ini` are not in the release, so an update keeps them), `mods`
(RecompLauncher's Mods tab is for Thunderstore and GameBanana; our mods are
our launcher's), and `games` with several entries (one release, one game;
"editions" are call 3's).

## 2. What "done" means

1. **The right build.** From a clean RecompLauncher install on Windows the
   game folder holds the build the owner names in call 2, read from
   `bof3x.exe`'s header. The same reading on x86-64 Linux, on ARM64 Linux
   if RecompLauncher has such a build, and on Android.
2. **The file passes.** RecompLauncher's Developer tab shows no red line for
   the file of the round's tip, on Windows and on Linux. A step in
   `checks.yml` holds the file to the schema, so a later row cannot break it
   unseen.
3. **Easy Setup, start to end.** On a clean install the player gives the
   copy on RecompLauncher's screen, the step shows its progress, and Play
   starts the game with no question from our window. Once for a PC copy,
   once for a PlayStation disc, on Windows and on Linux. A second Play
   builds nothing. A new release builds only what `stale` names.
4. **Nothing moves without RecompLauncher.** With no new argument and no
   `RECOMPLAUNCHER` variable the launcher and the game do what they did:
   `config_tests` and the launcher's suites pass; `codegen_same.py` on the
   game's objects but for the files a unit names; the ten state-hash routes
   are untouched, since no unit changes what the game computes.
5. **The saves go round.** On the Switch: RecompLauncher backs a save up,
   the save is deleted, RecompLauncher puts it back. A caller that is not
   RecompLauncher gets nothing from the door. If call 7 says shared: a save
   made on a PC loads on the Switch, and the reverse.
6. **The achievements' open lines are seen**, each under a real session:
   the earlier batch, a Casual session, a board's value in the hub, the
   "now playing" line on a profile.
7. **The page.** The owner reads the game's page: the Launcher Support box
   and which parts it marks as ours.

A unit that adds a setup step, a door or a flag is **fully written or it
stops with a sentence and a code** (hard rule 4). Each change to what a
player meets gets its [`DIVERGENCE.md`](DIVERGENCE.md) entry or a line that
says why it needs none (hard rule 2). Text a player reads outside the game
is in Simplified Technical English.

**Game data never goes to a runner** (hard rule 1), and RecompLauncher runs
on the owner's machines alone. So proofs 1, 3, 5, 6 and 7 are the owner's,
or a session's on a machine that has both.

## 3. The waves

### Wave L0, the preparation (no code a player meets changes)

| Unit | What | Proof |
|---|---|---|
| **L0-d** the Developer tab | "Add a build" on an unzipped `v0.4.0-beta.4` folder: the file's check, the seven rows (change one, read that only its keys changed in `bof3x.ini`), the wait, a `Fatal` made on purpose for code 3. I79's first step rides here: one key on two actions, the names written for the numpad, the two Shift keys and the pad. A look with ReShade on each API (seam 9) | the tab's lines and the ini, written into [`recomplauncher.md`](recomplauncher.md) |
| **L0-n** the names | Which words pick a file for each system and processor, and what is done with a file that has none (`furigana-*.zip`). From RecompLauncher's docs, a question to its author, or a reading of its picker for the fact alone (as [`recomplauncher.md`](recomplauncher.md) 3 read `lib.rs`) | a table of our seven files and what each system takes |
| **L0-i** the inputs | A test file in the Developer tab, no release: one `game` input that takes a file or a folder; then two editions; then extra inputs of role `other`. What the setup screen asks in each, and what `{input:game}` holds for a `.cue`, a `.zip` and a folder | the screens, described; call 3 answered on evidence |
| **L0-p** the door's protocol | The request protocol as a description: the provider's paths, the calls, how a file list and a file's bytes go. Asked of RecompLauncher's author ([`HANDOFF.md`](HANDOFF.md) "Waiting on someone else"), with the digest of the certificate that signs RecompLauncher's APK | the description in I78 |
| **L0-w** the census of writes | Every file the launcher, the importer and the game make, by folder, on Windows, Linux and Android: what a move to `{data}` would carry and what it would strand | a table; call 4 answered on evidence |
| **L0-m** the measures | The `system` block's values, each measured. The live schema read for `retroachievements`, `android_saves_shared` and `looks`. The ids and sizes a check may use, from [`fixtures.toml`](../fixtures.toml) and Redump, each with its source | the values with their commands |

### Wave L1, the file and the release (no game code)

| Unit | Seams | Notes |
|---|---|---|
| **L1-n** the names | 1, 11 | By call 2 and L0-n. `release.yml`, `make_release.py`, the `latest` release's fixed links (`release.yml:17`), the README and the release notes' template all name the files: one change, every place |
| **L1-f** the file | 2, 9, 13 | `system`, `looks`, `retroachievements`; a `checks.yml` step that holds the file to the schema |
| **L1-b** the badge | 16 | By call 11 |

### Wave L2, the code (files mostly disjoint)

| Unit | Seams | Notes |
|---|---|---|
| **L2-p** the setup step | 3, 4, 5 | A mode of `bof3x-launcher` with no window: it adds the copy to `sources.toml`, runs the importer's `setup`, turns its JSON progress into `progress` lines, writes `setup.log`, and ends with a code that the file's `exit_codes` explains. `stale` first, so a current install prints "Already built". Then `inputs`, `prepare` and `done` in the file. The Sources page keeps working on the same `sources.toml` |
| **L2-h** the home | 7 | By call 4. If the home moves: `HomeDir` takes `RECOMPLAUNCHER_DATA` after `BOF3X_HOME`, and `saves`, `config` and `folders` change in place, entry for entry, as the guide's "Moving to `{data}`" says |
| **L2-m** the mode | 8 | By call 5: what `bigpicture` changes, and whether the pad's kind changes anything a player sees |
| **L2-a** "now playing" | 12 | One call where the line's parts change; in `achievements.cpp`, the one file that includes the library |
| **L2-s** the save door | 10 | Our own provider from L0-p's description; `<queries>`; the caller's package and certificate checked; `android_saves_shared` by call 7. Blocked until L0-p has an answer |

Proof for each: its own row of section 2, and proof 4.

### Wave L3, the proofs and the release

| Unit | What |
|---|---|
| **L3-p** the proofs | 1, 3, 5 and 6 on the owner's machines, from a release or from a local build under "Add a build" |
| **L3-r** the release | The release that carries the round, its notes, and a word to RecompLauncher's team if the beta is theirs to open |
| **L3-d** the docs | [`recomplauncher.md`](recomplauncher.md) rewritten as what is true; the player's page for a setup through RecompLauncher |
| **L3-o** the owner's page | Proof 7, and its rows in [`owner-review.md`](owner-review.md) |

## 4. Not this round's

- **CHD and CSO sources** (seam 6, IDEAS I41), unless call 9 says so. A
  reader of two formats in the importer, with a licence reading of its own.
- **The bindings row** (seam 17, IDEAS I79): parked by the owner; only its
  first step rides in L0-d.
- **An AppImage** (seam 15), unless call 8 says so.
- **A Mac build's lines in the file** (`system.macos`, an `.app` in
  `start.program`): [`macos-round.md`](macos-round.md) M3-k.
- **RetroAchievements' client.** It talks to retroachievements.org, not to
  RecompLauncher; only the file's one key is here.
- **The list's rows, names and points**, and the pop-ups in the game
  (stage D): [`achievements-round.md`](achievements-round.md).
- **A full release.** RecompLauncher gives players the newest full release;
  ours is 1.0's ([`HANDOFF.md`](HANDOFF.md)).

## 5. Machines

- **The owner's Windows desktop**: RecompLauncher 0.95.0-beta.1 on
  2026-12-08, with an install of the game ([`recomplauncher.md`](recomplauncher.md)
  3). Its version today is not read. The Developer tab's units run here.
- **The owner's Linux laptop**: the owner played through RecompLauncher
  there on 2026-12-09 ([`STATUS.md`](STATUS.md) header).
- **The owner's Switch** (LineageOS): RecompLauncher's Android build and
  our APK; the door's proof.
- **The Pi**: no RecompLauncher. It writes the file and the code, runs
  `config_tests`, the library's Test Mode and the schema check. Whether
  RecompLauncher has an ARM64 Linux build is not read.
- **GitHub's runners**: the schema step and the builds. No game data.

## 6. The owner's calls

**Answered 2026-12-13** (the owner, the day the round was staged): calls 2,
3, 12 and 14, each in its place below. The others are open. A recommendation
follows each.

1. **The scope.** Seams 1 to 5 and 7 to 14 in the round; 6, 15 and 17 out.
   *Recommended:* as written. The owner may cut Easy Setup (L2-p, the
   largest unit) into a round of its own.
2. **Which Windows build a player gets, and its name.** Today the 64-bit
   developer build is taken. The roads: (a) keep the 32-bit build as the
   players' and name it so that it is taken (`-windows-x86.zip`), with a
   word in the 64-bit zip's name that keeps it out; (b) make the 64-bit
   based build the players' build on RecompLauncher, as it is on every
   other system. *Recommended:* decide after L0-n says which words count.
   If both roads are open, (b): players on RecompLauncher have had that
   build since 2026-12-08, and it is the image every other build shares.
   Either road renames files that links and notes name.
   **Answered 2026-12-13: road (b).** "moving over to the 64 bit build as
   our 'default' build and leaving the 32 bit build for compatibility
   purposes and dev purposes is probably fine - the 64 bit build is more in
   line with the linux / android / future mac builds anyway". So the 64-bit
   build is the players' build everywhere, not on RecompLauncher alone:
   L1-n also changes the release's README (the paragraph `make_release.py`
   appends to the 64-bit zip's alone, which names the 32-bit zip as the
   default), the top-level README and the release
   notes, which call the 32-bit zip the default. The names wait for L0-n:
   the 32-bit zip must not be the one a picker takes.
3. **The shape of Easy Setup.** One `game` input that takes any of our
   sources, with more sources added later in our own window; or one input
   for each kind; or "editions" (PC, PlayStation, PSP), which play one at a
   time and so do not fit an install made of several sources.
   *Recommended:* the first, checked in L0-i before it is built.
   **Answered 2026-12-13: the first.** "Easy setup should hopefully take any
   one of our sources". L0-i still tries it before L2-p is built.
4. **A move to `{data}`.** *Recommended:* no move on Windows and Linux in
   this round. The folder rule is met where we are, and a move strands
   every install made so far. Read `RECOMPLAUNCHER_DATA` on a Mac, where it
   is the only folder that reaches the game ([`macos-round.md`](macos-round.md)
   call 3). L0-w's table may change this.
5. **Big Picture.** *Recommended:* under `bigpicture` the game starts full
   screen and our window does not open when an install is ready, whatever
   `show_launcher` says; `desktop` changes nothing. The pad's kind changes
   nothing: the game's prompts are its own text.
6. **The "now playing" line.** What it says. *Recommended:* the chapter and
   Ryu's level, with the mark in a ranked run: all three are read today
   with no new work ([`achievements-recomp.md`](achievements-recomp.md) 3e).
7. **The door's folder, and one save for phone and PC.** The door names
   folders; `game/` holds the install too. The roads: the door answers for
   `BISLPS*.DAT` alone, or the saves move to a folder of their own on every
   system. And `android_saves_shared`: `BISLPS??.DAT` holds the saves and
   the quicksaves, and a quicksave of one build is not always another's.
   *Recommended:* the door answers for the save files alone, with no move;
   shared saves on, once L0-p and a test say what a quicksave from the
   other system does at a load.
8. **An AppImage.** *Recommended:* no. The tarball plays, and a second
   Linux package is a second thing to build and test for each processor.
9. **CHD and CSO.** *Recommended:* a turn of its own after this round;
   say in the input's label which files are read.
10. **Looks.** *Recommended:* try ReShade in L0-d. If it draws on each
    API, name `bof3x/api` as the key; if it does not, `"allowed": false`
    with a sentence that names our own Look row.
11. **The badge.** *Recommended:* yes, under the README's title.
12. **The beta.** Whether RecompLauncher's team has opened our pre-releases
    as a beta, and for whom. A fact only the owner has.
    **Answered 2026-12-13:** the releases are flagged as betas there, and
    RecompLauncher has since begun to offer the `latest` build (our
    per-push release, tag `latest`) to players as well. So a change in
    `main` can reach a RecompLauncher player with no tag of ours: L1 and L2
    must leave `main` playable at each merge, and L0-n's table has a row
    for the `latest` release's file names (`bof3x-latest-*`).
13. **Android TV.** A leanback category needs a banner picture.
    *Recommended:* not in this round.
14. **When.** The macOS round (staged today) and I78 (scheduled for the
    next release) are waiting, and the owner's rule is one round at a time.
    *Recommended:* this round takes I78 in as L2-s; L0 runs beside the
    macOS round's M0, since neither changes game code; L1 and L2 take
    their own turn.
    **Answered 2026-12-13:** "these could go in a hypothetical 0.4.1
    release, and then macOS waits for 1.0". This round is next and its
    release is 0.4.1; the macOS build is 1.0's, not a later beta's
    ([`macos-round.md`](macos-round.md) "What is already decided").
    And, the same day: "we could run M0 and L0 in tandem". So L0 may run
    beside the macOS round's M0; the macOS waves after M0 wait for 1.0's
    turn. This is the order, not the launch (call 15).
15. **Launch.** L0 on one word; L1 and L2 on a second, when L0's answers
    say how large L2-p and L2-s are.

## L0-n as run

Lane `rl-l0-read`, 2026-12-14. A reading only: no RecompLauncher ran, and
no game. Read at `elripalda/RecompLauncher` `87a64313` (2026-12-13),
`elripalda/RecompLauncher-SDK` `d434aa01` and
`elripalda/RecompAchievements` `3b95f14d`, cloned under
`D:\bof3x-runs\rl0\ext\`. The picker was read for the facts alone, as
[`recomplauncher.md`](recomplauncher.md) 3 read `lib.rs`. Nothing of it is
copied here. Below, "RL" is that repository at `87a64313`.

### Two rules, in order

**First, the store's pattern.** The website's game list
(`https://recomplauncher.com/pc-catalog.json`, read 2026-12-14 11:39 UTC)
names one file pattern for each system of each game. Ours, entry
`breathoffire3pcport`, field `assets`:

| System | Pattern in the list |
|---|---|
| Windows | `bof3x-*-win-x64.zip` |
| Linux | `bof3x-*-linux-x86_64.tar.gz` |
| Android | `bof3x-*-android.apk` |

The developer sets these on the listing's Systems card in the developer
hub, and the team approves (RL `docs/ANDROID.md:124`..`126`). `*` matches
any run of letters, case is ignored (RL `src-tauri/src/assets.rs:45`). When
the pattern matches a file for this processor, that file is the build
(`assets.rs:474`..`486`). **This is why the 64-bit zip was taken on
2026-12-08**, not the words in the names. When the pattern matches files
for another processor only, the word rule below decides
(`assets.rs:269`..`280`, `:487`..`496`). **When the pattern matches nothing
in a release, that release has no build for the system** (`assets.rs:491`).
The install then takes the newest older release that has one
(RL `src-tauri/src/lib.rs:509`, `:526`..`531`). For Windows "the list is
the source of truth" (`lib.rs:502`). So a rename that the pattern does not
match keeps Windows players on the last release that it matches, with no
error. The list also holds the release the store checked (`tag`, today
`v0.4.0-beta.4`); an install takes that one unless the player picks another
(`lib.rs:511`..`525`).

**Second, the words (the fallback).** Used when the list names no pattern
for the system, or names a file for another processor only. A file's name
is cut into words at every character that is not a letter or a digit,
after `x86_64` and `x86-64` are made one word, `x64` (`assets.rs:72`..`82`).
Then:

- **Never a build:** a name that ends `.sha256`, `.sig`, `.asc` or `.pdb`,
  or has a word `symbols`, `pdb`, `debug`, `dbg`, `source`, `sources` or
  `src` (`assets.rs:123`..`130`); a compiler or SDK by its own name
  (`:159`..`173`); a name that ends `.apk`, `.ipa`, `.nsp`, `.xci`, `.nro`,
  `.vpk` or `.pkg`, or with a console or phone word after its version, such
  as `android`, `apk`, `switch`, `psp` (`:175`..`192`); a 32-bit ARM word
  (`armhf`, `armv7` and the like) on any processor (`:194`..`200`).
- **Another system:** a name with another system's word and none of this
  system's is refused (`:207`..`211`). Windows words: `windows`, `win`,
  `win64`, `win32`, `win10`, `msvc`, `pc`. Linux: `linux`, `appimage`,
  `ubuntu`, `debian`, `steamdeck`, `deck`. macOS: `macos`, `mac`, `osx`,
  `darwin`, `apple`, `dmg`, `universal` (`:84`..`88`).
- **Another processor:** on an x64 launcher, a name with an ARM word
  (`arm64`, `aarch64`, `arm`) and no x64 word is refused; on an ARM64
  launcher, the reverse. x64 words: `x64` (so `x86_64`), `amd64`, `win64`,
  `64bit` (`:89`..`91`, `:201`..`204`). **`x86` alone is no word of
  either**: a 32-bit name is not refused for its processor.
- **A tool:** a name with a tool word (`server`, `shader`, `patch`,
  `config` and 25 more, RL `src-tauri/src/install.rs:1357`) that the
  release's other builds lack is never guessed as the game
  (`assets.rs:132`..`145`).
- **The score** of what is left (`assets.rs:213`..`267`): 50 for this
  system's word, 20 for this processor's word, then by kind: on Windows a
  `.zip` 12; on Linux an AppImage 14, a tarball 12, a `.zip` 8. Less for
  `server`, `editor`, `tools`, `sdk` and the like (60), `setup` or
  `installer` (15), `playtest` (5). Every file that can run is lifted by
  1,000, so **a file with no system word is still a build**, below any file
  that names the system. The highest score wins; of equals, the last
  (`:499`..`505`).
- **The list to change build** (Change Build) has only what the pattern
  matches, when it matches, and drops files that do not name the system
  when others do (`:337`..`370`). A name with `x86`, `i386`, `i686`,
  `win32` or `32bit` and no x64 word is shown as "32-Bit" (`:379`..`394`).

**Android** (the launcher on a phone) takes the APK that the list's
Android pattern matches and nothing else (RL
`src-tauri/src/catalog.rs:279`..`285`). It then checks the package name and
the signing certificate's SHA-256 against the list (`catalog.rs:286`..`300`;
ours in the list: `io.github.kerokline.bof3x`, `android_sig`
`4ee8d17a…fdff01`). Which APK the website picks when a release has
several ("arm64 or universal", RL `docs/ANDROID.md:35`..`37`, `:64`..`65`)
is the website's code, which is not public.

**Linux with Proton on**, at a first install of a game whose list names
both Linux and Windows: the player is asked once, the Linux build first
(`lib.rs:540`..`558`).

**RecompLauncher's own builds** (release `v0.95.0-beta.2`, 2026-12-12,
`gh release view`): Windows x64 (`_x64-setup.exe`), Linux x64 (`_amd64`
AppImage and deb, an x86_64 Arch package), macOS ARM64 (`_aarch64.dmg`),
Android ARM64 (`_arm64.apk`). **No Windows ARM64 and no Linux ARM64
build.** Its processor is fixed when it is built (`assets.rs:37`..`43`), so
on a Windows ARM PC it runs as x64 and takes what x64 takes. Our
`linux-aarch64` tarball reaches only a RecompLauncher built from source on
an ARM64 Linux machine.

### Our ten files, and what each launcher takes today

`v0.4.0-beta.4` (2026-12-13) and `latest` (main, the same ten names with
`latest` for the version) both hold ten files (`gh release view`
2026-12-14; section 3's "seven" counted no symbols zips). Scores are the
word rule's; "pattern" means the list's pattern decides.

| File (`<v>` = `v0.4.0-beta.4` or `latest`) | Windows x64 | Linux x64 | Linux ARM64 (built from source) | Android |
|---|---|---|---|---|
| `bof3x-<v>-win.zip` (32-bit) | not matched by the pattern; words 1,062 | refused, Windows word | refused, Windows word | not an APK |
| `bof3x-<v>-win-x64.zip` | **taken** (pattern); words 1,082 | refused | refused | not an APK |
| `bof3x-<v>-win-symbols.zip`, `-win-x64-symbols.zip` | never (`symbols`) | never | never | not an APK |
| `bof3x-<v>-linux-x86_64.tar.gz` | refused (a tarball on Windows needs a Windows word) | **taken** (pattern); words 1,082 | refused, x64 word | not an APK |
| `bof3x-<v>-linux-aarch64.tar.gz` | refused | refused, ARM word | **taken** by words, 1,082 (the pattern names only an x64 file) | not an APK |
| `bof3x-<v>-linux-*-symbols.zip` (two) | never | never | never | not an APK |
| `bof3x-<v>-android.apk` | never (`.apk`) | never | never | **taken** (pattern) |
| `furigana-0.1.1.zip` | not matched; words 1,012 | not matched; words 1,008 | words 1,008 | not an APK |

So today, with the list's patterns: Windows takes the 64-bit zip, Linux
x64 the x86-64 tarball, a phone the APK, from either release, since `*`
matches `latest` as it matches a version. **`furigana-*.zip` is never
taken**: no pattern matches it, and in the word rule every build that
names the system outscores it. It would be taken only from a release with
no build at all for that system; no release of ours is like that. It needs
no change. No word of the rule marks a file as a mod; `modkit` (less 60)
would say something false.

### The names under call 2, road (b)

Road (b) wants the 64-bit zip taken and the 32-bit zip never taken. The
pattern does that today, and the word rule does it too while the 64-bit
zip is in the release (1,082 against 1,062). No word keeps a 32-bit zip out
in every case: if a release had no 64-bit zip, the 32-bit zip would be
taken. That needs no word; it needs the 64-bit zip in every release, which
`release.yml` already checks (`:482`..`487`).

**Recommended (A), no change on the website:**

| Now | Proposed |
|---|---|
| `bof3x-<v>-win.zip` | `bof3x-<v>-win-x86.zip` |
| `bof3x-<v>-win-symbols.zip` | `bof3x-<v>-win-x86-symbols.zip` |
| every other file | unchanged |

The 64-bit zip keeps the name the pattern matches. `x86` tells a person
which zip is 32-bit, and Change Build would label it "32-Bit Portable".
The picker's result does not change.

**(B), the guide's spelling, only with the website changed on the same
day:** `bof3x-<v>-windows-x64.zip`, `-windows-x86.zip`,
`-windows-x64-symbols.zip`, `-windows-x86-symbols.zip`,
`-android-arm64.apk` (the guide's form, RL `docs/ANDROID.md:16`; the APK
also holds x86-64 code, list field `android_abis`); the Linux names as
now. The owner changes the Windows pattern to `bof3x-*-windows-x64.zip`
and the Android one to `bof3x-*-android-arm64.apk` on the Systems card, and
the team approves, before the first release with the new names. If not,
Windows players stay on `v0.4.0-beta.4` with no message, and phones do not
see the new APK. (B) gives players nothing (A) does not.

### Every place in our tree that names the files (for L1-n)

Read at `726dc3fa` with `git grep`. Release notes of past releases stay as
they were.

- `.github/workflows/release.yml`: the header (`:5`..`9`, `:17`, the
  `latest` fixed link), the symbols step (`:179`..`187`), the two zips
  (`:252`..`259`), the check of the files (`:482`..`487`), the draft
  (`:518`..`519`), the `latest` notes (`:543`..`547`, which call the 32-bit
  zip the default), the `latest` upload and create (`:555`..`556`,
  `:564`..`565`); the APK lines (`:675`..`704`) only under (B).
- `tools/make_release.py`: the module text (`:10`..`11`), `WIDTH_NOTE_64`
  (`:340`..`345`, which names the 32-bit zip as the default and must turn
  round: the note goes to the 32-bit zip and says the 64-bit zip is the
  default), the `--out` help (`:845`) and the default name (`:871`).
- `tools/strip_symbols.py:4` (usage text).
- `README.md:83`..`91` ("four downloads"; "Use this one on Windows" is on
  the 32-bit zip).
- `docs/releases/README.md`: `:41`..`42`, `:126`..`127`, `:158`,
  `:169`..`173` (the `latest` link), `:193`..`200`; and the next release's
  notes, `docs/releases/v0.4.1-*.md`.
- `docs/recomplauncher.md` 3 ("Two Windows zips").
- Docs that name the 32-bit zip as the default in passing (one or two
  lines each): `STATUS.md`, `HANDOFF.md`, `PLAN.md`, `SCAFFOLDING.md`,
  `android-round.md`, `owner-review.md`, `state-hash-clean-install.md`,
  `wide-image-stage-d.md`, `x64-build-round.md` (`git grep -c` on
  `win\.zip|win-x64\.zip|win-symbols|android\.apk`).
- **Not in the tree:** the `latest` release itself. `gh release upload
  --clobber` replaces files of the same name and never removes old names,
  so after the rename `latest` would still hold the old
  `bof3x-latest-win.zip` and `-win-symbols.zip` of the last build before
  it. L1-n deletes those two once (`gh release delete-asset latest ...`),
  and a link to `releases/download/latest/bof3x-latest-win.zip` then ends.
  Under (B), the website's patterns too.

No source file names a release file (`git grep` of `src`, `android`,
`tools` but the two above: none).

## L0-m (schema) as run

Lane `rl-l0-read`, 2026-12-14. The commits are those of "L0-n as run".

### Which schema is live

Three copies exist, and they differ:

| Copy | Top-level keys | Licence |
|---|---|---|
| `https://recomplauncher.com/schema/recomplauncher.json` (our file's `$schema`), fetched 2026-12-14 11:38 UTC | 22 | not stated |
| RL `docs/recomplauncher.schema.json` at `87a64313` (last changed in `afdc0a04`, 2026-12-12) | the same 22 | the repository's, GPL-3.0 |
| SDK `schema/recomplauncher.json` at `d434aa01` | 19: no `retroachievements`, `android_saves`, `android_saves_shared` | MIT (SDK `README.md:31`) |

**The live schema is RL's file, byte for byte**: the URL and
`raw.githubusercontent.com/elripalda/RecompLauncher/87a64313…/docs/recomplauncher.schema.json`
have the same SHA-256, `475d28c99bf72580c8cd6d4904d338587fea9cce3f8d2ef1670e4e02ce47916f`
(`curl`, `sha256sum`, `cmp`). The SDK's copy is behind it; RL's
`patch-notes/0.95-beta-2.md` ("For the website (SDK guide)") asks for the
three keys to be added there. All three are JSON Schema draft 7, refuse
unknown top-level keys (`additionalProperties: false`) and require only
`format`.

### The keys, in the live schema

| Key | Accepted | Shape |
|---|---|---|
| `retroachievements` | yes (SDK: no) | boolean, default false |
| `android_saves` | yes (SDK: no) | array of strings, each starting `{storage}/` |
| `android_saves_shared` | yes (SDK: no) | boolean, default false. Its description says "Needs android_saves", but no rule in the schema enforces that, and RL's code counts it for a save door with no `android_saves` (`src-tauri/src/cloud.rs:771`..`781`; IDEAS I78) |
| `looks` | yes | object, no other keys: `allowed` (boolean, default true), `reason` (string), `graphics` (one of `d3d12`, `d3d11`, `d3d9`, `opengl`, `vulkan`), `graphics_key` (string, a settings key), `in` (string, default `main`, a `config` id), `lines` (integer, 0 or more) |
| `system` | yes | object of `windows` (`version`, `graphics`), `linux` (`glibc`, `graphics`), `macos` (`version`, `graphics`); no other keys. `version` and `glibc` match digits with dots (`10`, `10.0.19041`, `2.35`). `graphics` is an object whose keys are `vulkan`, `opengl`, `d3d12`, `d3d11`, `d3d9`, `metal` and whose values are digits with dots or underscores (`1.3`, `11_0`) |
| `inputs` | yes | array of at most 32 objects. `id` and `label` required; `formats` (at least one `{type: file or folder, extensions, requires}`) required unless the input has `shared`. `role` one of `game` (default), `disc`, `dlc`, `update`, `key`, `runtime`, `other`. Also `help`, `optional`, `shared`, `destination`, `check` (`file`, `xdvdfs`, `iso9660`, `nup_build_id`, `n64_id`, `ids`), `dumps` (`name`, `crc32`, `size`), `contains`, `into`, `name`, `extract`, `sha256`. Role `other` may not have `check`, `dumps`, `extract`, `sha256` or `contains` |
| `prepare` | yes | object, `program` required (array of at least one string); `args`, `label`, `done`, `env`, `keeps_copy` (boolean), `options` (ticks with `id`, `label`, `args`); no other keys |
| `done` | inside `prepare` only | array of strings ("files the step leaves, under `{install}` or `{data}`") |
| `exit_codes` | yes | object, any key, string values; `"ok"` marks a normal close |
| `{data}` | not a key | a path token. The schema checks no path's contents: `saves`, `done` and `folders` paths are free strings. The rule that paths stay under `{install}` or `{data}` is the Developer tab's (RL `docs/DEVELOPERS.md:114`..`116`), not the schema's |

### Our file against it

Validated with Python's `jsonschema` 4.25.0, `Draft7Validator` (each
schema passes `check_schema` first), the file at `726dc3fa`, by a script
in the session's scratchpad:

| Case | Live | SDK |
|---|---|---|
| `recomplauncher.json` as it is | valid | valid |
| + `"retroachievements": true` | valid | refused: unknown key |
| + `"android_saves_shared": true` alone | valid | refused: unknown key |
| + `looks` `{graphics_key: "bof3x/api", in: "main"}` | valid | valid |
| + `looks` `{allowed: false, reason}` | valid | valid |
| + `system` (Windows `10`, `d3d11` `11_0`; Linux `2.35`, `vulkan` `1.1`; trial values, not measured) | valid | valid |
| + an `inputs` row with no `formats`, + `prepare` | refused: `'formats' is a required property` | the same |
| + all of the above at once, the input with `formats` | valid | not run |

So **seam 13 is open on the live schema**: L1-f may write
`retroachievements`. A check against the SDK's copy would refuse it.
Whether `graphics_key` takes our `Section/Key` form (`bof3x/api`) is not
said: the guide's example is a bare key (`graphics_api`,
`docs/DEVELOPERS.md:1139`). The schema takes any string, so L0-d's
Developer tab answers it.

### A schema step in `checks.yml` (for L1-f)

- **Not the SDK's copy.** It is MIT and could be carried with a notice in
  `THIRD_PARTY.md`, but it refuses keys the launcher reads.
- **Not a copy of RL's file in our tree.** It sits in a GPL-3.0
  repository with no licence of its own, so it cannot be carried
  ([`LICENSING.md`](LICENSING.md) 4).
- **Proposed:** a small tool of ours (`tools/recomplauncher_check.py`)
  downloads RL's file at one pinned commit from
  `raw.githubusercontent.com`, refuses it unless its SHA-256 is the one
  written in the tool, and validates `recomplauncher.json` with
  `jsonschema` (pinned, `pip install jsonschema==4.25.0`) as draft 7. A
  pinned commit's file never changes, so the step goes red only for our own
  change, or when GitHub cannot be reached. Nothing of RL's file enters the
  tree: the tool holds a URL, a commit and a hash. The pin today: commit
  `87a643135dd8b728278515a7f212109e6c9d1b91` (or `afdc0a04`, the same
  file), SHA-256 `475d28c9…2e47916f`. Moving the pin is one change of two
  values. A second check, not a gate (a weekly job, or `--live` by hand),
  compares the pinned file with the URL and says when the live schema has
  moved.
- The `checks.yml` `ledgers` job already has Python 3.13 and runs
  `check_list.py` (`:115`..`116`); the step fits beside it.

### Seam 14: icons in `list.json`

RecompAchievements `3b95f14d`, `docs/SPEC.md:39`: each achievement may have
an optional `icon`: a built-in name (`trophy`, `star`, `crown` and 49
more), with a colour after a colon if wanted (`trophy:blue`), or a picture
uploaded in the website's List Builder, which writes a
`/media/ach/<game>/<file>` path. With no `icon` the achievement shows the
plain star. `docs/SPEC.md:52`: SVG is best; a square PNG or WebP of 256
pixels or more works.

For us: `tools/achievements/check_list.py:25` lists the keys a row may
have, and `icon` is not one, so `check_list.py` in CI would refuse a row
with it today. A built-in name carries no picture, so it raises no
data question. An uploaded picture is a file on the website, not in our
tree; one made from game art would still be the hard rule 1 question,
and is the owner's. Whether to carry icons at all is still the hub's (who
keeps the list there) and the owner's; if yes, L1 adds `icon` to
`ROW_KEYS` and a check that the name is one of the built-in ones.

### The guides against this outline (read 2026-12-13)

- **Seam 1 and section 1.2 ("A Windows player gets the developer's
  build"):** the cause is the list's pattern `bof3x-*-win-x64.zip`, set
  on the website, not the words. Road (a) would have been a change of
  that pattern alone.
- **Seam 1, "which words the picker reads is not read":** read, above.
  The guide still says only "the system and the processor" and `arm64`
  (RL `docs/DEVELOPERS.md:61`..`63`; the SDK reference
  `recomplauncher-agent.md:98`..`100`); the code refuses more words than
  the guide names (`dbg`, `sources`, `src`; `.pdb`).
- **Seam 10, "the guide still gives no request protocol":** still true of
  `DEVELOPERS.md` and `ANDROID.md`. RL's `docs/BUILDING.md:342`..`353`,
  a guide for building the launcher, describes the launcher's side of the
  door (when it asks, `{door}/0`, `{door}/1`, the copy in `.savedoor`, a
  file sent under a temporary name and moved). Its wire format is still
  not described (IDEAS I78).
- **Seam 11 ("the name lacks `arm64`"):** the phone takes the APK by the
  list's pattern `bof3x-*-android.apk`, which our name matches. The list
  already reads the APK's processors (`arm64-v8a`, `x86_64`).
- **Seam 13:** the SDK's schema still lacks the key; the live schema
  (RL's) has it. The two guides are the SDK's at `d434aa01` (unchanged
  since 2026-12-11) and RL's at `87a64313`.
- **Section 5 ("whether RecompLauncher has an ARM64 Linux build is not
  read"):** it has none (`v0.95.0-beta.2`). Done-criterion 1's ARM64
  Linux reading has no RecompLauncher to run on but one built from source.
- **`android_saves_shared` with a door:** `DEVELOPERS.md:837`..`839`
  says to write it for a door; the schema's own text says it "Needs
  android_saves". RL's code follows the guide (`cloud.rs:771`..`781`).
- RecompLauncher's newest release is `v0.95.0-beta.2` (2026-12-12); the
  outline names `0.95.0-beta.1`.

## L0-w as run

**Run 2026-12-14** by lane `rl-l0-census` (branch `rl/l0-census` from
`recomplauncher/round` at `726dc3fa`). Read from the tree at that commit:
`src/`, `tools/`, `android/`, and the Recomp Achievements library as the
desktop's build fetched it (`build/_deps/rl_achievements-src` at the pin
`89f4c47b`). **No game ran and no program was started.** Each row is a
reading of the source, with its line. A write that only a developer switch
makes (a path that a `BOF3X_*` variable names) is in one row at the end.

### W.1 The three roots

The tree has three roots, not one:

| Root | What it is | Source |
|---|---|---|
| **The program's folder** | The folder of the running launcher, or of `bof3x.dll` (Windows) / `bof3x` (Linux) for the game. Always `{install}` in a release | `src/launcher/start.cpp:124`..`131` (`StartOwnDirectory`); `os::ModulePath` in each row below |
| **The home** | `BOF3X_HOME`, else the program's folder (`src/common/home.cpp:38`..`57`, `HomeDir`). On Android: the app's external files folder (`home.cpp:62`..`81`, `AndroidHome`) | The launcher gives it to every importer run as `--home` (`page_sources.cpp:114`, `:123`, `:169`, `:174`, `:514`; `page_mods.cpp:206`..`316`) |
| **The game folder** | The working folder of the game. The launcher picks it: `--game`, else `BOF3_GAME_DIR`, else the working folder if it is a game folder, else `<home>/game`, else the PC folder that `sources.toml` marks `play_in_place` (`start.cpp:139`..`154`). The game starts with it as its working folder (`start.cpp:334`..`340`; Android `android_start.cpp:408`) | The game opens its saves by a relative name |

`home.h:4`..`7` says this itself: "the log, crash dumps, screenshots,
bof3x.ini and bof3x.window already live beside the launcher and the DLL,
which is the home by default". So **`BOF3X_HOME` moves only the second
root.** On Windows and Linux the first root never follows it; on Android it
does, because there each of those writes has an `#if defined(__ANDROID__)`
branch that takes `HomeDir()`.

### W.2 The census

"Carried" means: if `HomeDir` took `RECOMPLAUNCHER_DATA` (`{install}/recompdata`),
this file would be made in `{data}` from then on. "Stranded" means: an
install made before the move has it in `{install}`, and nothing reads it
there after the move.

**Windows and Linux** (one code path; a Linux difference is named):

| File or folder | Who writes it | Source | Root | A move of the home to `{data}` |
|---|---|---|---|---|
| `bof3x.ini` | The launcher (the window, `--set`) | `src/launcher/ui/main.cpp:829`..`832`; `config.cpp:388` (`WriteWhole`) | Program's folder | **Not carried.** Stays in `{install}`. The file's `config` entry `{install}/bof3x.ini` stays right |
| `bof3x.ini` (`.new`, then renamed) | The game (the options pages, DIV-0258) | `src/game/menu/config_pages.cpp:372`..`381`, `:555`..`567` | Program's folder (`bof3x.dll`'s) | Not carried |
| `bof3x.log` | The game | `src/hook/log.cpp:228`..`233` (the DLL's path, extension `.log`) | Program's folder | Not carried. A run with `BOF3X_RA_ACCOUNT` opens none (`log.cpp:211`) |
| `bof3x.crash-<pid>-<n>.dmp` | The game's crash reporter (Windows only) | `src/hook/crash_win32.cpp:283`..`285`, `:114`..`116` | Program's folder | Not carried. Linux writes no dump (`crash_posix.cpp:281`) |
| `bof3x.window` | The game (the window's place, DIV-0042) | `src/game/platform/game_window.cpp:89`..`99`, `:354`..`358` | Program's folder | Not carried |
| `bof3x-frame-<n>.bmp` (F11) | The game | `src/game/platform/magic_080.cpp:350`..`366` | Program's folder | Not carried |
| `bof3x_d3d11.log`, `bof3x_dxgi.log` | DXVK, on Linux under `api=d3d11` | `src/render/render_d3d11.cpp:980`..`991` sets `DXVK_LOG_PATH` to the program's folder | Program's folder | Not carried |
| `sources.toml` (via `.tmp`) | The importer (`sources add/remove`, `setup`) | `tools/player_sources.py:566`..`580` | Home | Carried. Stranded for an old install. Its paths are absolute, or relative to the home (`home.h:58`..`66`) |
| `setup.log` | The importer's `setup` | `tools/player_sources.py:918`..`921` | Home | Carried |
| `cache/` (the data cache), `cache.new/`, `cache.old/` | The importer's `setup` and `build` | `player_sources.py:1009`..`1011`, `:1190` | Home | Carried. **Stranded for an old install**: about 0.4 to 0.8 GB, rebuilt by a new setup |
| `cache/tmp/` (a `.zip` source unpacked; the PC CD laid out) | The importer's `setup` | `player_sources.py:1011`, `:1046`..`1062`; `tools/bof3x_home.py` `tmp_dir` | Home | Carried |
| `cache/opt/.<layer>.new/` | The importer (reading-row layers) | `player_sources.py:838` | Home | Carried |
| `cache/stale-checked.txt` | The launcher (the stale check's stamp) | `src/launcher/ui/page_sources.cpp:504`..`531` | Home | Carried |
| `game/` with `DAT/`, `BGM/`, `SND/`, the language layers `DAT/<tag>.*.DAT`; `game.new/`, `game.old/` | The importer's `setup` | `player_sources.py:1009`..`1010`, `:1113`, `:1137`, `:1190` | Home | Carried. **Stranded for an old install** |
| `mods/<id>/` | The importer (`mods add`, from the Mods tab) | `tools/mods.py:69`, `:754`, `:948` | Home | Carried. Stranded for an old install |
| `retroachievements.json` (the sign-in token) | Recomp Achievements' RetroAchievements client, in the game | `rl_ra.c:85`, `:247`..`250`, `:315` (library); the folder is `BOF3X_RA_DIR` (`achievements.cpp:433`..`466`), which the launcher sets to `HomeDir()` (`src/launcher/config.cpp:688`) | Home | Carried. **Stranded: the player signs in again** |
| `retroachievements/badges/*.png` | The game (`badges.cpp`) | `src/game/achievements/badges.cpp:70`..`79`, `:95`..`99` | Home (via `BOF3X_RA_DIR`) | Carried; a cache, refilled in play |
| `BISLPS00.DAT`..`BISLPS0F.DAT` (the saves) | The game (`Save_WriteFile`, through `File_OpenWrite`, a relative name) | `src/game/platform/file.cpp:116`..`129` | Game folder | Carried only where the game folder is `<home>/game`. **Stranded for an old install.** The file's `saves` entry must change with it |
| `BISLPS10.DAT`..`BISLPS1F.DAT` (quicksaves) and `BISLPS10.TMP` | The game (F6, the quick menu) | `src/hook/snapshot.cpp:1562`..`1564`, `:1667`..`1679`, `:1796` (the empty folder: the working folder) | Game folder | As the saves. `saves` (`BISLPS*.DAT`) already takes these too |
| `BOF3.CFG` | The launcher (display line, sound line, keys) | `src/launcher/config.cpp:1036`..`1055` | Game folder | As the saves. The game reads it (mode `rt`, `src/hook/exe_own.cpp:119`); no write by the game was found |
| A save's `.tmp`; `save-backups/<name>-<date>-<time>.DAT` | The launcher's save editor | `src/launcher/save/block.cpp:1263`..`1300`; `src/launcher/ui/page_saves.cpp:619` | Game folder | As the saves |
| `runtime/tools/__pycache__/` | Python, when the importer runs (the launcher sets no `PYTHONDONTWRITEBYTECODE`: `src/launcher/ui/tool_run.cpp:443`) | Python's default; not a line of ours | Program's folder (`runtime/` is found from the launcher's folder, `tool_run.cpp:125`..`131`) | Not carried. Inferred from Python's default, not seen on disk |
| `bof3_loc_*/` (a game folder: `BOF3.exe` and the PC's 742 `DAT` files, hard links or, across volumes, copies of about 334 MB) | The importer's `setup`, a language layer built against the PC game | `tools/importer.py:1396`..`1400`, `:1347`..`1365` (`_place`: `os.link`, else `shutil.copy2`); size: `fixtures.toml` `dat_tree` | **The system's temp folder** (`TEMP` / `TMPDIR`) | Neither: outside `{install}` today. Deleted at the step's end |
| `bof3x-step-*.jsonl` | The importer, each build step | `tools/build_reuse.py:458` (`mkstemp`), removed at `:502` | System's temp folder | Outside `{install}`; small, deleted at the step's end |
| `bof3x-font-*/` | `loc_build.py`, only with a player's upscaler named | `tools/loc_build.py:1808` | System's temp folder | Outside `{install}`; deleted. A player option, not a default |
| The in-place road: saves, quicksaves, `BOF3.CFG`, `save-backups/` in the player's PC game folder | The game and the launcher | `start.cpp:139`..`154` (`HomeInPlaceFolder`, or the working folder when it is a game folder); `page_sources.cpp:123`..`126` (`--game-in-place`) | Game folder = the player's folder | **Outside `{install}`** when the launcher was given a PC folder with no image (`--game`, `BOF3_GAME_DIR`, or started in it). Not the road a RecompLauncher install takes (its game folder is `<home>/game`) |
| A memory card file the player exports or edits | The save editor | `src/launcher/save/card.cpp:183` | Where the player picks | The player's choice |
| Developer files: `BOF3X_SHOT_DIR`, `BOF3X_RECORD`, `BOF3X_STALLWATCH`, `BOF3X_STATEHASH_DUMP`, `BOF3X_QSWORDS`, `BOF3X_BANDLOG`, `BOF3X_INTERP_DUMP`, the call trace, the gap watch, the WAV and MP3 dumps; `bof3x.icon-test.ico` (icon self-test); `bof3x_qm_*`, `bof3x-snapshot-*` (self-tests, temp folder) | The game, under a developer switch | `input_script.cpp:1386`, `:1222`; `stallwatch.cpp:235`; `statehash.cpp:604`, `:745`; `snapshot.cpp:962`, `:2920`; `band_census.cpp:670`; `magic_080.cpp:192`..`210`; `calltrace.cpp:378`..`410`; `gapwatch.cpp:929`; `wav_dump.cpp:343`; `mp3.cpp:565`, `:598`; `exe_icon.cpp:298`; `quick_menu.cpp:542` | Where the variable says | Not a player's file |

Not ours, and outside `{install}` on every system: the graphics driver's
shader caches (Direct3D's, Mesa's, NVIDIA's), and the system's own files
for a window. They are the driver's and the system's, not the game's.

The launcher's settings window writes no `imgui.ini` and no ImGui log
(`src/launcher/ui/ui_imgui.cpp:352`..`353`). No source calls
`SDL_GetPrefPath` or reads `APPDATA`, `LOCALAPPDATA` or `XDG_*`
(grep of `src`, 2026-12-14). The Recomp Achievements session writes no file:
it talks over a pipe or a socket (`rl_achievements.c:159`..`190`).

**Android** (`io.github.kerokline.bof3x`, aapt2, W.4):

| File or folder | Who writes it | Source | Where |
|---|---|---|---|
| The home | - | `Bof3xActivity.java:106` (`getExternalFilesDir(null)`); `home.cpp:62`..`81` | `/storage/emulated/0/Android/data/io.github.kerokline.bof3x/files` (the form of `home.h:27`..`30`) |
| `.bof3x-write-test` (made and removed) | The start | `home.cpp:69`..`79` | Home |
| `bof3x.log`, `bof3x.window`, `bof3x-frame-<n>.bmp`, `bof3x.ini` (the game's options pages) | The game | `log.cpp:220`..`225`; `game_window.cpp:90`..`93`; `magic_080.cpp:356`..`357`; `config_pages.cpp:373`..`374` | Home |
| `bof3x.ini` (via `bof3x.ini.new`) | The app's settings screen | `Bof3xSettings.java:147`..`152` | Home |
| `runs/` (made at every start), `runs/<name>.exit` | The start; the harness | `android_start.cpp:328`..`340` | Home |
| `.bof3x-import/`, then `game/`, `cache/` and the rest moved in; `before-import-<date>-<time>/` | The import screen | `Bof3xImport.java:17`..`41`, `:94`, `:714`..`716` | Home |
| `game/BISLPS00..0F.DAT`, `game/BISLPS10..1F.DAT`, `game/BOF3.CFG` | The game; the launcher's steps in the same process | as on a computer; the working folder is the game folder (`android_start.cpp:408`) | `<home>/game`, beside `game/DAT`, `BGM`, `SND` |
| `retroachievements.json` | As on a computer (`BOF3X_RA_DIR` = `HomeDir()`) | `config.cpp:688` | Home. No badges: requests are off on Android (`badges.cpp:84`..`86`) |
| Self-test temp files | The game's self-tests | `TMPDIR` = the app's cache folder, set by `Bof3xActivity.java:169`..`180` when the system sets none | `/data/data/<id>/cache`, inside the app |

### W.3 What a move costs, and call 4 on evidence

1. **The rule is met today on the RecompLauncher road, for every file that
   stays.** Every file that lasts is under `{install}`: the program's
   folder is `{install}`, the home is `{install}`, and the game folder is
   `{install}/game`. Three writes leave it: the importer's two temp writes
   (the language layer's game folder, up to about 334 MB when the PC game
   is on another volume than the temp folder, and the step records), and
   the in-place road, which RecompLauncher's install does not take. The
   temp writes are made only during a setup, and deleted after it.
   **`recomplauncher.md` 2's "only in the program's folder" is right for
   the game and wrong for a setup.** If RecompLauncher's `prepare` step
   gives its own temp folder (section 7), L2-p can pass it as `TMP`/`TMPDIR`
   to the importer, or the importer can take `<home>/cache/tmp`, which
   `bof3x_home.tmp_dir` already names for `.zip` sources.
2. **A move of the home is half a move.** `HomeDir` taking
   `RECOMPLAUNCHER_DATA` would move `sources.toml`, `cache/`, `game/`,
   `mods/`, `setup.log` and the RetroAchievements token. It would leave
   `bof3x.ini`, `bof3x.log`, the crash dumps, `bof3x.window` and the F11
   frames in `{install}`. That split is allowed (the guide allows writes in
   `{install}`), but it is not "one data path".
3. **What it strands on Windows and Linux**, for an install made before the
   move: the saves and quicksaves (`{install}/game/BISLPS*.DAT`), `BOF3.CFG`,
   the save editor's backups, the whole `game/` and `cache/` (the launcher
   finds no install and opens the Sources page's first run; a new setup
   takes about 6 minutes and 0.8 GB for a disc-only install,
   [`abc-harness.md`](abc-harness.md) 1a), the mods, and the sign-in (the player signs in to
   RetroAchievements again). To carry them, the move needs a step of its
   own that moves `game/`, `cache/`, `mods/`, `sources.toml` and
   `retroachievements*` from `{install}` to `{data}` once. That step is new
   code that a player meets, with a ledger entry. Nothing in the file is
   gained in return on these two systems.
4. **Call 4, on this evidence: no move on Windows and Linux.** The
   recommendation of section 6 stands.
5. **The smallest change for a Mac** (`macos-round.md` call 3). Reading
   `RECOMPLAUNCHER_DATA` in `HomeDir` alone is not enough there, because
   five writes do not follow the home on a computer. Android already has
   the pattern: each of those five has a branch that takes `HomeDir()`.
   The smallest change is:
   - `HomeDir` (`home.cpp:38`..`57`): on a Mac, after `BOF3X_HOME`, take
     `RECOMPLAUNCHER_DATA`, then the Mac's own default (call 3's
     `~/Library/Application Support/bof3x`). Windows and Linux keep their
     two steps: their objects do not change.
   - The five program-folder writes take `HomeDir()` on a Mac as they do on
     Android: `log.cpp:214`..`226`, `config_pages.cpp:372`..`381`,
     `game_window.cpp:89`..`99`, `magic_080.cpp:350`..`360`, and the
     launcher's `ini_path` (`main.cpp:829`..`832`). The launcher's other
     use of `StartOwnDirectory` finds `bof3x.dll` and the game program
     (`main.cpp:861`..`879`) and must stay the program's folder; so the ini
     line changes, not `StartOwnDirectory` (Android can return `HomeDir()`
     there because its game is in the same process). There are no crash
     dumps and no DXVK on a Mac.
   - The importer needs nothing: it always gets `--home`, and it finds
     `runtime/` from its own file (`bof3x_home.py` `ROOT`), not from the
     home.
   - The Mac's file names `{data}` in `saves` and `config`. That is M3-k's.
   *(Done 2026-12-17 in the macOS round's wave M1, unit M1-h: the `HomeDir` step, the five writes, and two more
   that the reading above did not name, `--prepare`'s `bof3x.ini` and `bof3x-launcher.log`; Python's bytecode
   cache goes to the home too, by M1-l's `PYTHONPYCACHEPREFIX`. [`macos-round.md`](macos-round.md) "Wave M1 as
   run". Not run with a bundle.)*
6. **For L1-f (the file):** no change to `saves` or `config` on Windows
   and Linux. One note for call 7: `saves` is `BISLPS*.DAT`, which takes the
   quicksaves (`BISLPS10`..`1F`) with the saves today, and `BISLPS10.TMP`
   does not match it. If the backup should hold the saves alone, the
   pattern is `BISLPS0?.DAT`. *(Corrected 2026-12-14, lane `rl-door-read`:
   RecompLauncher's only wildcard is `*`, so `BISLPS0?.DAT` names one file
   of that literal name and backs up nothing; the pattern is
   `BISLPS0*.DAT`. For shared saves with the door no pattern lines up at
   all: [`android-save-door.md`](android-save-door.md) 3.)*
7. **For L2-h:** by this table, L2-h is the Mac's, not this round's: the
   five branches and the `HomeDir` step above, in M1-h. If the owner
   moves the home anyway, L2-h also needs the five branches on Windows and
   Linux, and the move step of item 3.

### W.4 Android: the home and the save door (call 7)

- **The home** is `getExternalFilesDir(null)`: for the release,
  `/storage/emulated/0/Android/data/io.github.kerokline.bof3x/files`
  (the package name measured by `aapt2 dump badging` on the beta.4 APK; the
  debug build is `io.github.kerokline.bof3x.debug`, `android/app/build.gradle:220`).
- **The saves live in `<home>/game/`** beside the install: `game/DAT`,
  `game/BGM`, `game/SND` and the language layers. A door that names the
  folder `game` would offer the whole install, hundreds of MB, to the
  backup.
- **What the door would have to name:** the files `game/BISLPS00.DAT` to
  `game/BISLPS0F.DAT` (the saves), and, if call 7 says so,
  `game/BISLPS10.DAT` to `game/BISLPS1F.DAT` (the quicksaves; DIV-0145
  refuses a quicksave of another build). So either the protocol lets the
  door answer for a file pattern in a folder (not known, section 7: L0-p),
  or the door filters its own listing of `game/` to those names. No move of
  the saves is needed for either.
- `BOF3.CFG` is in `game/` too. It is the keys and the display line, written
  by the launcher's steps from `bof3x.ini` at each start
  (`config.cpp:1036`..`1055`), so a backup of it gains nothing.

## L0-m (measures) as run

**Run 2026-12-14** by lane `rl-l0-census`. The binaries are the
`v0.4.0-beta.4` release's own: `gh release download v0.4.0-beta.4` into
`D:\bof3x-runs\rl0\census\rel`, unpacked beside it (the zips with `unzip`,
the tarballs with `tar -xzf`, the APK with `unzip`). The tools:
`llvm-readobj`, `llvm-readelf` (llvm-mingw, `~/.local/share/retcomm/toolchains/cmake-clang-v1/latest/bin`),
`aapt2` (`C:/Android/Sdk/build-tools/35.0.0`). Each value says what it is:
**measured** (read from the release's binary), **source** (read from our
source or a pinned library's), or **neither** (from what is known of
Windows, Python or Android; not measured here).

### M.1 The oldest Windows

`llvm-readobj --file-headers <file>` for the fields;
`llvm-readobj --coff-imports <file>` for the imports.

| File | Zip | Machine | OS / subsystem version | What it is |
|---|---|---|---|---|
| `bof3x-launcher.exe`, `bof3x.dll` | `-win.zip` | I386 | 6.0 / 6.0 | measured |
| `bof3x.exe` | `-win.zip` | I386 | 4.0 / 4.0 | measured |
| `bof3x-launcher.exe`, `bof3x.dll` | `-win-x64.zip` | AMD64 | 6.0 / 6.0 | measured |
| `bof3x.exe` | `-win-x64.zip` | AMD64 | 5.2 / 5.2 | measured |
| `runtime/python/python.exe`, `python313.dll` | **both zips** (the same file, `cmp`) | **AMD64** | 6.0 / 6.0 | measured |

The header fields say Vista (6.0). The imports set a higher floor:

| What | Found | Floor it sets | What it is |
|---|---|---|---|
| The launcher's and the DLL's Win32 imports (KERNEL32, USER32, GDI32, SHELL32, OLE32, IMM32, SETUPAPI, WINHTTP, WINMM, VERSION, ADVAPI32), both zips | Every name read by eye; the newest are Windows 7's (`TryAcquireSRWLockExclusive`, `GetActiveProcessorCount`, `K32EnumProcessModules`). None of a list of later functions (`GetSystemTimePreciseAsFileTime`, `CreateFile2`, `CopyFile2`, `WaitOnAddress`, `SetThreadDescription`, `GetDpiForWindow`, `SetProcessDpiAwarenessContext`, `PathCch*` and others) | Windows 7 | measured (the names); the version of each function: neither |
| `api-ms-win-crt-*` (the Universal C Runtime), both builds | 13 sets | Part of Windows 10. Windows 7 SP1 and 8.1 have it only through the UCRT update | measured (the import); the floor: neither |
| `D3DCOMPILER_47.dll`, a load-time import of the DLL, not in the zip | `D3DCompile` | In Windows 8.1 and later. Windows 7 has it only through an update | measured (the import, and its absence from the zip); the floor: neither |
| `d3d11.dll` | `D3D11CreateDeviceAndSwapChain` | Windows 7 | measured; neither |
| **The bundled Python** (`python313.dll`), both zips | `CopyFile2`, `GetSystemTimePreciseAsFileTime`, `PathCchSkipRoot`, `PathCchCombineEx` (`api-ms-win-core-path-l1-1-0.dll`) | **Windows 8**. Python 3.13 says 8.1 | measured (the imports); the versions: neither |

So, for `system.windows`:

- **The game plays** from Windows 7 SP1 with the UCRT and the D3DCompiler 47
  updates, by its imports. **Not run on Windows 7 or 8.1 by anyone**: this is
  a floor by imports, not a test.
- **The setup does not.** The importer runs on the bundled Python, which
  needs Windows 8 by its imports (8.1 by Python's word) and **a 64-bit
  Windows, in the 32-bit zip as well**: the 32-bit zip's game runs on a
  32-bit Windows, but its setup cannot. With Easy Setup (seam 4) the setup
  is part of the install, so the value a player meets is the higher one.
- *Suggested value:* Windows 10, 64-bit, for both builds: the oldest that
  any machine of the project has run; and the imports say 8.1 64-bit would
  start. The choice of the value is L1-f's; the measures are above.

### M.2 The oldest glibc

`llvm-readelf -V <file>` (the highest `GLIBC_x.y` version need);
`llvm-readelf --dyn-syms <file>` (which symbols need it);
`llvm-readelf -d <file>` (`NEEDED`).

| Tarball | File | Highest `GLIBC_` | Symbols at that version | Other system needs |
|---|---|---|---|---|
| x86-64 | `bof3x`, `bof3x-launcher` | **2.38** | `__isoc23_sscanf`, `__isoc23_strtol`, `__isoc23_strtoul`, `__isoc23_strtoull`, `fmod` | `libstdc++.so.6` up to `GLIBCXX_3.4.31`, `CXXABI_1.3.5`; `libgcc_s.so.1` `GCC_3.0`; not in the tarball |
| x86-64 | `libSDL3.so.0` | 2.38 | `__isoc23_*`, `fmod`, `fmodf`, `strlcpy`, `strlcat`, `wcslcpy`, `wcslcat` | `libm`, `libc` |
| x86-64 | `libdxvk_d3d11.so.0`, `libdxvk_dxgi.so.0` | 2.38 | `__isoc23_strtoul`, `__isoc23_strtoull`; also `arc4random` (2.36), `_dl_find_object` (2.35) | no `libstdc++` need |
| aarch64 | the same five files | **2.38** | the same | the same: `GLIBCXX_3.4.31` |

All values measured. So `system.linux` for both tarballs: **glibc 2.38**,
and a system `libstdc++` with `GLIBCXX_3.4.31` (GCC 13's). Which systems
that is (for example Ubuntu 24.04, whose glibc is 2.39; Debian 12, whose
2.36 is too old) is neither: not measured here. The setup also needs the
system's Python 3 and the packages of `requirements.txt`, since the tarball
holds no Python (`tool_run.cpp:135`..`140`, source).

One shape seen in passing: each tarball unpacks into a folder of its own
(`bof3x-v0.4.0-beta.4-linux-x86_64/`), and each zip unpacks flat (measured: the
folders that `tar -xzf` and `unzip` made). The owner played the tarball through RecompLauncher
on 2026-12-09, so RecompLauncher takes it as it is.

### M.3 The graphics API by renderer

| `api=` | System | What is asked | Source | What it is |
|---|---|---|---|---|
| `d3d11` | Windows | Direct3D 11 with feature levels 11_0, 10_1, 10_0, in that order: **feature level 10_0 hardware** is the least | `src/render/render_d3d11.cpp:1010`; the launcher's probe asks the same (`src/launcher/gpu_probe.cpp:113`) | source; the import of `d3d11.dll` measured (M.1) |
| `d3d11` | Linux | DXVK-native **v3.1.1**, which asks **Vulkan 1.3** (`DxvkVulkanApiVersion = VK_API_VERSION_1_3`, `src/dxvk/dxvk_instance.h:12`, used at `dxvk_instance.cpp:249`) | The version string `DXVK v3.1.1` is in the release's `libdxvk_d3d11.so.0` (measured, `strings`); the pin is `b1a1c99a`, v3.1.1 (`cmake/dxvk_native.cmake:122`..`123`); the source read in the WSL's clone of that commit (`~/src/b1deps/dxvk-src`, `git describe`: v3.1.1) | measured (version) and source (Vulkan 1.3) |
| `d3d12` | Windows | SDL 3.4.16's GPU API on Direct3D 12, `d3d12.dll` loaded at run time, **feature level 11_0** | `SDL_gpu_d3d12.c:93`, `:116`..`117`, `:8650` (SDL at `release-3.4.16`, `CMakeLists.txt:218`; read in the desktop's `build/_deps/sdl3-src`, `SDL_version.h` 3.4.16). Direct3D 12 means Windows 10 or later: neither | source |
| `d3d12` | Linux | Not offered by the binaries: the tarball has no `libdxvk_d3d12.so`, which SDL would load (`SDL_gpu_d3d12.c:104`) | the tarball's listing | measured (the absence) |
| `vulkan` | Windows, Linux, Android | SDL 3.4.16's GPU API on Vulkan; the instance asks **Vulkan 1.0** unless the program gives SDL its own Vulkan options, and ours gives none | `SDL_gpu_vulkan.c:11978`..`11980`; no `SDL_PROP_GPU_DEVICE_CREATE_VULKAN_*` in `src` (grep) | source. The device extensions SDL needs on top were not read |
| (Android) | Android | The only renderer is SDL GPU on Vulkan (`render: SDL GPU driver vulkan`, `android-round.md` 14.7; with no Vulkan driver the game stops at the renderer, 14.6) | as cited | measured by the Android round, not here |

### M.4 Android

`aapt2 dump badging bof3x-v0.4.0-beta.4-android.apk`:

| Value | Measured | Source of it |
|---|---|---|
| Package | `io.github.kerokline.bof3x`, version code 6408, `v0.4.0-beta.4` | `android/app/build.gradle:165` |
| `minSdkVersion` | **26** (Android 8.0) | `android/gradle.properties:9` |
| `targetSdkVersion` | 35 | `android/gradle.properties:11` |
| Vulkan | `android.hardware.vulkan.version` 0x400000 (**Vulkan 1.0**), **not required** | `AndroidManifest.xml:20` |
| GL ES | `uses-gl-es` 0x20000 (2.0) | `AndroidManifest.xml:14` |
| ABIs | `arm64-v8a`, `x86_64` | `gradle.properties` `bof3x.abis` |

The supported floor is the owner's call 9 of 2026-12-08: **Android 10 (API
29)**, from which a 64-bit device must have Vulkan 1.1 (the owner's
reading of Android's rules, `android-round.md` section 6; neither, here). An
Android 8.0 device with no Vulkan installs the app and stops at the
renderer (`android-round.md` 14.6, measured there).

### M.5 The ids a `check` may use

Two sources: **Redump's pages**, fetched 2026-12-14 over plain `http`
(nothing but the search terms sent), and **the owner's held copies**: the
CRC32 and size of each file in the copies' `.zip` files under the main
checkout's `CDImage/` (gitignored), read from each zip's central directory
by Python's `zipfile` with no file unpacked. `fixtures.toml` holds the
serials and the sizes, not a CRC32. A serial, a size and a CRC32 identify a
disc; none is game data. No value below was made up, and the barcodes and
the PC CD's ISBN that Redump also lists are left out: they are not needed.

**PlayStation** (each disc: Track 1 data, Track 2 audio; the audio track is
the same on all five discs: 37,396,800 bytes, CRC32 `7976083e`, Redump and
held):

| Release (`fixtures.toml` id) | Serial (`fixtures.toml`, Redump) | Redump page | Track 1 size, CRC32 (Redump) | One-file `.bin` size, CRC32 (Redump "Total") | Held copy | Redump status |
|---|---|---|---|---|---|---|
| Japan (`psx-jp`) | SLPS-00990 | [disc/18010](http://redump.org/disc/18010/) | 442,415,904, `bac071e5` | 479,812,704, `6950f14c` | one `.bin`, 479,812,704, `6950f14c`: **matches** | verified |
| USA (`psx-us`) | SLUS-00422 | [disc/184](http://redump.org/disc/184/) | 442,938,048, `4d5b0d4b` | 480,334,848, `cfb1f3f0` | two `.bin`s: track 1 `4d5b0d4b`; and one `.bin` (a second zip), `cfb1f3f0`: **both match** | verified |
| Europe, English (`psx-eu-en`) | SLES-01304 | [disc/2325](http://redump.org/disc/2325/) | 442,806,336, `53a45e38` | 480,203,136, `17077504` | two `.bin`s, track 1 `53a45e38`: **matches** | verified |
| France (`psx-fr`) | SLES-01319 | [disc/29513](http://redump.org/disc/29513/) | 442,716,960, `48b51fc2` | 480,113,760, `084400da` | two `.bin`s, track 1 `48b51fc2`: **matches** | verified |
| Germany (`psx-de`) | SLES-01320 | [disc/25724](http://redump.org/disc/25724/) | 442,862,784, `6d3536ac` | 480,259,584, `79a0b4e3` | two `.bin`s, track 1 `6d3536ac`: **matches** | one dump only |

For the three European discs, `fixtures.toml`'s Track 1 MD5 and SHA-1 are
Redump's too. For Japan and the USA, `fixtures.toml` hashes a one-file
`.bin`, which Redump does not hash; the size agrees with Redump's total. **A
one-file rip's CRC32 is Redump's "Total" CRC32** (the Japan and USA held
copies show it). So a `dumps` row for each disc wants both forms: two track
files, or one file.

Redump lists two more Japanese discs that this table does not: **SLPM-86720**
("PlayStation the Best", Rev 1, internal serial SLPS-00990, the same size as
SLPS-00990 but other hashes, [disc/128585](http://redump.org/disc/128585/))
and the demo SLPM-80115. Whether the importer takes the Rev 1 disc is not
known: no one holds it. A check by serial would read SLPS-00990 inside it.

**PSP** (one `.iso` each):

| Release | Serial | Redump page | Size, CRC32 (Redump) | Held copy | Redump status |
|---|---|---|---|---|---|
| Japan (`psp-jp`) | ULJM-05029, version 1.02 | [disc/33074](http://redump.org/disc/33074/) | 403,963,904, `9646db19` | **matches** (and `fixtures.toml`'s size) | one dump only |
| Europe (`psp-eu`) | ULES-00193, version 1.00 | [disc/3673](http://redump.org/disc/3673/) | 403,374,080, `63a2b884` | **matches** (and `fixtures.toml`'s size) | verified |

**The PC game** (`pc-zh`):

| Source | Serial | Redump | Held copy | A `check` by Redump's values |
|---|---|---|---|---|
| The CD | **None listed.** Redump has the disc as "Longzhanshi III" (China, PC), [disc/78407](http://redump.org/disc/78407/), not under "Breath of Fire III" | One track, 648,267,648 bytes (2,352-byte sectors), CRC32 `7f6cbfb1`; verified | A 2,048-byte `.iso`, 563,775,488 bytes (`fixtures.toml`), CRC32 `142f3adf`: **not Redump's file**, and not its sector count (275,281 against 275,624) | **Cannot match** the `.iso` that the importer reads (`install-sources.md` 4.2). Redump's raw `.bin` is not a form the importer reads today |
| The folder | - | - | `BOF3.exe` 2,584,576 bytes (`fixtures.toml`) | Not a disc: Redump has nothing for it. A check would test a file in the folder; whether a `check` can do that is L0-i's |
| A `.zip` | - | - | - | Nothing to check by Redump |

**Coverage:** all five PlayStation releases and both PSP releases have a
serial, a size and a CRC32 from Redump, and each value is equal in the
owner's held copy. The PC game has no serial, and its Redump entry does not
match the form we read: its row stays empty for `ids` and `dumps`.

### M.6 Not measured in this lane

- No program of the release ran on Windows 7, 8 or 8.1, or on a system with
  glibc 2.38 exactly. The floors are by headers and imports.
- The full list of Windows 7's exports was not at hand: the launcher's and
  the DLL's imports were read by eye against what is known of each
  function, and checked against a list of later functions by name.
- What SDL's Vulkan backend asks of a device past the instance's version.
- Whether the game, rather than the launcher, ever writes `BOF3.CFG` (a
  grep of `src/game` found only the read).
- `runtime/tools/__pycache__` was not seen on disk.
- The live schema (`retroachievements`, `android_saves_shared`, `looks`):
  the third part of L0-m, not this lane's.

## L0-i as run (lane `rl-l0-tab`, 2026-12-14)

**The machine** is L0-d's: RecompLauncher 0.95.0-beta.2 on Linux, in the
WSL's Bazzite userspace, driven by test control
([`recomplauncher.md`](recomplauncher.md) 5). Nothing was released or
pushed. Each test is a folder under `~/bazzite-sbx/work/l0tab` with a
`recomplauncher.json`, added with "Add a build" (`dev_add`). Its setup step
is a stand-in, `prep.sh`: it writes its arguments and the `RECOMPLAUNCHER*`
variables to `prep.log`, prints `progress` lines and ends with 0. Its
program, `game.sh`, writes its arguments to `start.log`. The files were
picked in RecompLauncher's own picker (Linux has no system picker there).

**What was picked:** the US PlayStation disc's `.cue` and the PSP discs'
`.iso` from `D:\bof3x-runs\discs` (seen read-only in the sandbox at
`/discs`; nothing was copied, and the stand-in step reads nothing); a
`.zip` that holds one text file; folders of text files; a folder of empty
stand-in files named as a PC game folder is (`BOF3.EXE`, `DAT/FIRST.DAT`,
`BGM/BGM001.MP3`). **A real PC game folder was not picked:** the sandbox
has none.

### 1. One `game` input that takes a file or a folder

The file: one input `game`, formats `file` (`cue`, `iso`, `zip`) and
`folder`; `prepare.args` `["--prepare", "--copy={input:game}"]`;
`start.args` `["--copy={input:game}"]`.

**The screen** (`snap.sh` after Play): one page, "Insert Your Copy". It has
the drop area ("Drop your game file here"), the input's label, the three
extensions as chips, "Choose File" and "Choose Folder", then "Then" and
`prepare.label`, then "Set Up", which is grey until a file is picked. The
input's `help` line did not show on this page (it did show for a role
`other` row, section 3). After Set Up: "Your files are set up.", "Ready to
Play".

**What `{input:game}` held** (`prep.log`; `start.log` got the same path at
Play):

| Picked | `{input:game}` |
|---|---|
| The US disc's `.cue`, with a label that names `.cue` | the `.cue` |
| The same `.cue`, with a label that does not name `.cue` | `.../Breath of Fire III (USA).bin`: the first data track |
| The `.zip` | the `.zip`, not unpacked |
| The folder of empty stand-in files (`BOF3.EXE` and the rest) | that folder |
| A folder with one text file, or with `DAT/README.txt` only | **its parent folder** (`/work/l0tab/picks`) |
| A folder with one text file and an empty subfolder, in a folder of folders only | refused: "That folder only has pictures, videos or documents in it. Pick the folder with your copy of the game." |

- **The `.cue` rule is the label's text.** RecompLauncher's guide says it:
  "If your game reads that sheet, name it in `label`". Both files listed
  `cue` in `extensions`; only the label differed.
- **RecompLauncher looks into a folder before it passes it.** The parent
  was passed even when the folder's path was given straight to the
  backend (`launcher_command setup_inputs_run` with `copy`), so it is not
  the picker. A folder with a program in it was passed as it is. Whether a
  real PC folder passes as it is: not seen (no PC folder on that machine).
- **The step's surroundings:** its working folder is `{install}` (`cwd`
  in `prep.log`). It gets `RECOMPLAUNCHER=1`, `RECOMPLAUNCHER_VERSION`
  and `RECOMPLAUNCHER_DATA={install}/recompdata`; RecompLauncher makes that
  folder, empty. Its `progress` lines reach the screen: the events were
  `step extras`, `pct 0.2 "Reading your copy"`, `pct 0.6 "Building the data
  cache"`, `pct 1 "Done"`, then `step done`.
- **`wrong-input`:** a step that printed `wrong-input game <reason>` and
  ended with 2 sent the player back to the copy page. The reason showed
  under the file's name and as a message, and the pick was kept.
- **The picker names files by its own scanner.** In `/discs` it showed the
  US `.cue` as "BreathOfFire3" and the European PSP `.iso` as **"Valkyria
  Chronicles III Recompiled"**, a wrong game. A player sees that name. A
  `check` on our input (L0-m's ids) may change it; that is not tried.
  RecompLauncher's author may want to know.

### 2. Two editions (three were tried)

The file: inputs `pc` (a folder or an `.iso`), `psx` (a `.cue`), `psp` (an
`.iso`); `games` `pc` (`console` `pc`), `psx` (`ps1`, `edition_of` `pc`),
`psp` (`psp`, `edition_of` `pc`), each with its own `args` and `inputs`;
one shared `prepare` that names all three inputs.

- The check said "One game in 3 editions: players pick theirs in Easy
  Setup", with no warning about `console` or `edition_of`.
- **The screen:** first "Which Edition Do You Have?", three cards ("PC /
  Breath of Fire III (PC)", "PlayStation / ...", "PSP / ...") and "Have
  more than one? Pick one. You can change it later from the game's "…"
  menu." After "PlayStation": one copy page that asks for the `.cue` only.
- **What the step got:** `--prepare --psx=<the .cue>`. The arguments of
  the two other inputs were left out. Play gave `--edition=psx --copy=<the
  .cue>`.
- So one edition is set up at a time, and the guide says that a change of
  edition drops the old one's setup. **An install made of several sources
  cannot be said with editions.** This is what call 3 read.

### 3. Extra inputs of role `other`

The file: the one-input file of section 1, plus `more1` ("Another copy",
role `other`, optional, a file or a folder, with a `help` line) and
`more2` ("A PSP disc", role `other`, optional, an `.iso`).

- **The screen has two steps:** "1 Game" and "2 Add-ons". Game has the copy
  page and "Next". Add-ons says "Files you have for it. All optional, and
  you can add them later.", then a row for each input with its label, its
  `help` line, its chips and its buttons, then "Game files 1 of 1 ready",
  "Add-ons 0 of 2 added", "Back" and "Set Up".
- **What the step got**, with all three picked: `--copy=<US .cue>`,
  `--more=<European .cue>`, `--more=<Japanese PSP .iso>`. A role `other`
  input got the `.cue` though its label does not name `.cue`. An optional
  input left empty leaves its argument out (the guide; not measured here:
  both were picked).
- **It works, but RecompLauncher's rules say no.** SETUP-INPUTS.md: role
  `other` is "Never for the game itself, a disc, DLC, an update". A second
  copy of the game is the game. Whether RecompLauncher's team would refuse
  such a file is not known.

### 4. Call 3, on this evidence

**RecompLauncher can do the owner's choice, "one input that takes any of
our sources".** One input `game`, with a `file` format for the files we
read and a `folder` format, passes one path to the setup step. The step
must tell a PC folder, a `.zip`, an `.iso` and a `.cue` apart by itself (as
`importer.py identify` does today). Two conditions:

1. The label must name `.cue`, or a PlayStation copy reaches the step as
   its `.bin`.
2. A folder is passed as it is only when RecompLauncher sees a game in it.
   An odd folder reaches the step as its parent, or is refused. The step
   must check what it gets and say `wrong-input game <reason>`.

More sources are added later in our own window, as call 3 says. Editions
do not fit. Role `other` works but is against RecompLauncher's own rule.

### 5. What this changes for L1-f and L2-p

- **L2-p, the label:** it names `.cue` (and our other files). Whether
  `importer.py` takes a `.bin` alone was not read; if a label ever loses
  the word, it must.
- **L2-p, the check of the copy:** RecompLauncher checks only the shape (and
  a `check` if we give one). Our step checks the rest and answers with
  `wrong-input game <reason>` and a code other than 0. A folder may come as
  its parent.
- **L2-p, the flag's name:** the file chooses the flag (`--copy=` worked).
  The clash of seam 5 with our `--game` is ours to settle by name; nothing
  in RecompLauncher needs `--game`.
- **L2-p, the guide's rules for the step that are not in section 3 above:**
  `TMPDIR`, `TEMP` and `TMP` are `{install}/.recomplauncher-tmp`; the step
  starts only with 1 GB free; a step silent for an hour is stopped; a step
  may hand off to another program if `done` lists its files; `keeps_copy`
  lets a new release build again without the copy. None of these was
  measured here.
- **L2-p, Play after the setup:** `start.args` should not name
  `{input:game}`. The guide: with every `done` file there, the game plays
  without asking for the copy "unless `start` uses `{input:game}`". Our
  launcher reads the install, not the copy.
- **L2-p and L3-p, the Developer tab** needs the owner's verified account
  on his machines ([`recomplauncher.md`](recomplauncher.md) 5.1).
- **L1-f and L0-m, the schema:** RecompLauncher's own schema
  (`docs/recomplauncher.schema.json` in its repository at `87a64313`) has
  `retroachievements` and `android_saves_shared`; the SDK's one-file
  reference at `d434aa01` names neither (grep). Seam 13's question is then
  which schema the `$schema` address serves; that is L0-m's.
- **L1-f, seam 9:** the looks are not Windows-only any more
  ([`recomplauncher.md`](recomplauncher.md) 5.7: vkBasalt on Linux).

### 6. The guides, read again

Read 2026-12-14: RecompLauncher `main` at `87a64313` (2026-12-13), its
`docs/DEVELOPERS.md`, `docs/SETUP-INPUTS.md`, `docs/TEST-CONTROL.md`,
`docs/ANDROID.md` and `docs/recomplauncher.schema.json`; the SDK's
`recomplauncher-agent.md` at `d434aa01`, not changed since the header's
reading. Where they now differ from this document:

- **Editions are in RecompLauncher** since 2026-12-12 (its PR #1409):
  "Launchers older than 0.95 Beta 2 show each edition as a game of its
  own".
- **Role `other`** is written down with its scope (section 3 above). The
  L0-i row of section 3 lists it as a shape to try; the guide rules it out
  for a source.
- **A `.cue` is passed as the sheet only when the label names it** (section
  1 above).
- **The setup step has more rules** than seam 4 lists: `wrong-input`, the
  hand-off, `keeps_copy`, the temp folder, the 1 GB rule, a Windows step
  run through Proton on Linux with `Z:\` paths.
- **The looks:** DEVELOPERS.md says "on Windows" and ReShade. The app on
  Linux says vkBasalt. Seam 9 and call 10 assume Windows only.
- **The Developer tools need a verified developer**, or a local build
  already there (the window's code). The guide does not say so.
- **Verified Copies** counts `dumps`, `check.ids`, `check.nup_build_id` or
  `check.n64_id` on the game input; `check.iso9660` alone does not count.
  Seam 3 names `ids` and `dumps` only.
- Section 7's first line (no `{data}`, no `inputs`, no `system` in an older
  reference) still holds for the SDK's file; RecompLauncher's own guide is
  the newer of the two.

**Not verified in L0-i:** a real PC game folder, a PC CD `.iso`, a
2,048-byte PlayStation `.iso`, an empty optional `other` input, the guide's
step rules of section 5, and all of it on Windows.

## L1 as run

Lane `rl-l1`, branch `rl/l1` from `recomplauncher/round` at `1266f191`,
2026-12-14, on the owner's Windows desktop. Units L1-n, L1-f and L1-b. No
game code changed: nothing under `src/` or `android/`. No RecompLauncher
ran, nothing was pushed, and no release or store listing was touched. The
owner's answers of 2026-12-14 settled calls 2, 4 and 7's backup half; calls
10, 11 and 13 were not answered, and this lane took the outline's
recommendation for each (below, "The calls this lane decided").

### L1-n, the names

By call 2, road (b), and L0-n's option (A): the 64-bit build is the players'
default on every system, and only the 32-bit zip and its symbols zip are
renamed. Every other name stays, so the store's patterns
(`bof3x-*-win-x64.zip`, `bof3x-*-linux-x86_64.tar.gz`,
`bof3x-*-android.apk`) match as before.

| Was | Is |
|---|---|
| `bof3x-<v>-win.zip` (32-bit, the default) | `bof3x-<v>-win-x86.zip` (32-bit, for compatibility and for developers) |
| `bof3x-<v>-win-symbols.zip` | `bof3x-<v>-win-x86-symbols.zip` |
| `bof3x-<v>-win-x64.zip` (64-bit, for developers) | the same name, now the default |

Changed, one place each:

- `.github/workflows/release.yml`: the header, the symbols step, the zips
  step, the check of the files, the draft, the `latest` notes (now "Take
  `bof3x-latest-win-x64.zip`: it is a 64-bit build, and the default"), the
  `latest` upload and create. The x64 zip is named first in the draft,
  the `latest` upload and the notes.
- **The old names on `latest`:** the `Latest pre-release` step now deletes
  `bof3x-latest-win.zip` and `bof3x-latest-win-symbols.zip` from `latest`,
  those two exact names and that release only, after the new files are up,
  the tag moved and the notes written. A name that is not there is
  skipped, so the step does nothing after its first run; a failed delete
  is a warning, not a failure, since the build is published by then.
  Checked with a stand-in `gh` (a shell function) in three cases: the two
  old names present (two deletes), absent (none), `gh release view`
  failing (none, the step goes on). The two commands are also in
  `docs/releases/README.md` "The latest build" as a step by hand. **Not
  run against GitHub.**
- `tools/make_release.py`: the module text; `WIDTH_NOTE_64` is now
  `WIDTH_NOTE_32`, appended to the 32-bit zip's `README.txt` alone ("This
  zip is the 32-bit build (bof3x-*-win-x86.zip), for compatibility and for
  developers. The 64-bit zip (bof3x-*-win-x64.zip) is the default."); the
  default `--out` is `-win-x64.zip` or `-win-x86.zip` by the build's width.
- `tools/strip_symbols.py` (usage), `README.md` (the downloads list),
  `docs/releases/README.md` (the steps, the symbols list, the `latest` link,
  the local build; and step 1 now says what the next notes name, with a
  suggested paragraph for players), `.github/workflows/build.yml` (a
  comment), `docs/SCAFFOLDING.md`, `docs/recomplauncher.md` 3.

**Left as written, as history** (each a dated record of a round or a
measurement, true of its day): `docs/releases/v*.md`;
`docs/recomplauncher-round.md` L0-n and earlier sections;
`docs/STATUS.md` (the 64-bit round's entry, 2026-11-07, lines 513..531);
`docs/x64-build-round.md`, `docs/linux-round.md:60`,
`docs/owner-review.md` (2026-11-07), `docs/state-hash-clean-install.md`
(the builds of a run at `65b7810f`). `git grep -n -E 'win\.zip|win-symbols'`
outside these finds only the new names and the deliberate mentions of the
old ones (the `release.yml` delete step, `docs/releases/README.md`,
`README.md`'s "Releases before `v0.4.1` call it", `docs/recomplauncher.md`
3, `docs/SCAFFOLDING.md`).

### L1-f, the file

| Key | Value | Where the value comes from |
|---|---|---|
| `system.windows.version` | `"10"` | The owner, 2026-12-14: Windows 10 64-bit for both Windows builds. M.1: the imports say Windows 7 SP1 with updates could play and 8.1 64-bit could set up; nobody ran either. The schema has no word for "64-bit": the 32-bit zip's game runs on a 32-bit Windows but its setup does not (the bundled Python is amd64, M.1). RecompLauncher runs on x64 Windows only (L0-n), so on its road the point is moot |
| `system.windows.graphics` | `{"d3d11": "10_0"}` | The default renderer (`api=d3d11`, the file's `defaults`) asks feature levels 11_0, 10_1, 10_0 (M.3, source `render_d3d11.cpp:1010`). The other two rows are left out: the page shows the line as "what the game needs", and a player needs one API, not all three. For the record: `d3d12` asks feature level 11_0 (M.3, source), `vulkan` an instance of 1.0 (M.3, source; the device's extensions not read) |
| `system.linux.glibc` | `"2.38"` | M.2, measured on both `v0.4.0-beta.4` tarballs: every binary's highest `GLIBC_` need. It is the glibc of the build machine (`ubuntu-24.04`); a change of the runner changes it |
| `system.linux.graphics` | `{"vulkan": "1.3"}` | The default renderer on Linux is `d3d11` through DXVK-native v3.1.1, which asks Vulkan 1.3 (M.3: the version measured in the tarball's `libdxvk_d3d11.so.0`, the 1.3 read in DXVK's source at the pin). The README and the `latest` notes already say "a Vulkan 1.3 driver". The `vulkan` renderer asks 1.0 (M.3) |
| `retroachievements` | `true` | The release signs in to RetroAchievements itself, in casual mode (PR #348; seam 13). The live schema takes the key (L0-m) |
| `saves` | `["{install}/game/BISLPS0*.DAT"]` | The owner, 2026-12-14: the saves only, not the quicksaves. **`?` is not a wildcard there**: the schema says "files matching a * pattern", RecompLauncher's guide says "A `*` matches files in the last part of the path only" (`docs/DEVELOPERS.md:725`, and `:794`..`:795` for `android_saves`; the door lane found the same, [`android-save-door.md`](android-save-door.md) 3 on `recomplauncher/round`), and RecompLauncher's matcher (`wild` in `src-tauri/src/saves.rs:331`..`353` at `87a64313`, read for the fact) splits the pattern at `*` alone and compares the rest letter for letter; `look` (`:463`..`470`) uses it only when the last part has a `*`, else it takes the path as one file. So `BISLPS0?.DAT` would back up nothing. `BISLPS0*.DAT` takes `BISLPS00.DAT`..`BISLPS0F.DAT` and not `BISLPS10`..`1F` or `BISLPS10.TMP`. One entry, changed in place: the schema's own rule for a move ("keep the same number of entries in the same order and change each path in place") |
| `looks` | `{"allowed": false, "reason": "The game has its own looks. Use the Look setting: Smooth, Sharp or CRT. Shader filters are not tested with this game."}` | Call 10, decided here (below) |

The `libstdc++` need (`GLIBCXX_3.4.31`, GCC 13's; M.2) **cannot be said in
the file**: `system.linux` takes `glibc` and `graphics` only, with no other
key (`additionalProperties: false`). It stays where it is said today: the
tarball's `README.txt`, which `make_release.py --linux` writes from the
binaries (`docs/releases/README.md`, "The Linux tarball").

No `system.macos`: no Mac build ships ([`macos-round.md`](macos-round.md)
M3-k). No Android part: the schema has none.

**The schema step.** `tools/recomplauncher_check.py`, as L0-m (schema)
proposed: it downloads `docs/recomplauncher.schema.json` of
`elripalda/RecompLauncher` at `87a643135dd8b728278515a7f212109e6c9d1b91`
from `raw.githubusercontent.com`, refuses it unless its SHA-256 is
`475d28c99bf72580c8cd6d4904d338587fea9cce3f8d2ef1670e4e02ce47916f`, checks
the schema and validates the file as draft 7. It also plants an unknown
top-level key in a copy of the file and stops if the schema takes it (a
schema that refuses nothing proves nothing), and it checks what the schema
does not: a `saves` path with `?` or `[`, or with `*` before its last part.
`--schema PATH` reads a copy on disk instead (offline); it must have the
same hash, and a copy with CRLF line ends (a git checkout with
`core.autocrlf`, as on this desktop) is named as such. A network failure is
exit 2 with a sentence that names the address and `--schema`. **The schema
file is never in the tree**: the tool holds a URL, a commit and a hash.
`checks.yml`'s `ledgers` job runs it after `pip install jsonschema==4.25.0`.

Run on the desktop (Python 3.13.9, `jsonschema` 4.25.0):

| Case | Result |
|---|---|
| The file, schema downloaded | valid, exit 0 |
| The file, `--schema` the raw copy in `D:\bof3x-runs\rl0\ext\live\raw-schema-87a64313.json` | valid, exit 0 |
| A copy with a top-level `systems` key | `Additional properties are not allowed ('systems' was unexpected)`, exit 1 |
| A copy with `system.windows.graphics` `{"directx": "11"}` | `'directx' is not one of [...]`, exit 1 |
| A copy with `saves` `BISLPS0?.DAT` | the `?` line, exit 1 |
| `--schema` the CRLF checkout of the same file | refused, named as CRLF, exit 2 |
| `--schema` a missing file | a sentence, exit 2 |
| The address made unreachable (`nonexistent.invalid`) | "cannot download the schema from ... Check the network, or give a copy with --schema PATH.", exit 2 |

**Not loaded in RecompLauncher.** The Developer tab was not run on this
file (L3-p or the owner). What the page shows for `system`, `looks` and the
RetroAchievements note is from the schema's and the guide's text.

### L1-b, the badge

Under the README's title, the SDK's own snippet
(`recomplauncher-agent.md:18`..`20` at `d434aa01`: "Use this exactly")
with our page, `https://recomplauncher.com/game/breathoffire3pcport` (the
store's entry id, L0-n). The two pictures are on recomplauncher.com and are
not in the tree. Its own commit, so it can be dropped.

### The calls this lane decided (the owner may reverse each)

- **Call 10, the looks: `"allowed": false`.** Nobody has tried ReShade (or
  vkBasalt) with the game on any machine (L0-d 5.7), so `graphics_key`
  would let RecompLauncher offer a thing no one has seen work, and leaving
  `looks` out does the same by RecompLauncher's own guess. `allowed: false`
  is true today by the schema's own first reason, "your recomp has its own
  filters": the Look row (Smooth, Sharp, CRT) and the game's `screen=`
  filters. The reason says the filters are not tested, which is the fact.
  To reverse after a test: `"looks": {"graphics_key": "bof3x/api"}` (whether
  `graphics_key` takes the `Section/Key` form is still not known, L0-m).
- **Call 11, the badge: yes**, under the title, in its own commit.
- **Call 13, Android TV: no.** No leanback category and no banner; nothing
  in `android/` changed.

### The ledger

**No `DIVERGENCE.md` entry.** The game does the same on both widths (the
64-bit round: "the 64-bit build adds no behaviour", [`STATUS.md`](STATUS.md)),
and the ledger's "What counts" leaves out the build system and tooling. What
changes is which zip is called the default, the names, and what
RecompLauncher backs up and shows; none of it is the game's behaviour
against the original. If the coordinator reads the brief's "player-visible"
more widely, the entry would be one new entry, for the backup's scope.

### What a player on `latest` sees at the merge

RecompLauncher offers `latest` to players (call 12), so a push to `main`
reaches them with no tag of ours:

- **Windows, through RecompLauncher:** nothing changes in the download. The
  store's pattern `bof3x-*-win-x64.zip` matches `bof3x-latest-win-x64.zip`,
  as it did; the old and the new 32-bit names are matched by no pattern, and
  Change Build lists only what the pattern matches (L0-n). For the few
  seconds between the upload and the delete, `latest` holds the old 32-bit
  zip of the build before beside the new files; no pattern takes it.
- **The new file in that zip:** a PC older than Windows 10, or a Linux
  system with a glibc older than 2.38, is shown in red and told at Play,
  and the game still starts (the guide: "never stops the game"). The Looks
  are off for the game, with our reason; a player who had set Looks on it
  loses them (what RecompLauncher does with ReShade files already in the
  folder is not read). The page gains the RetroAchievements note. The next
  backups hold the saves alone; backups made before keep the quicksaves they
  hold. What a restore of such an older backup does was not read.
- **Linux and Android, through RecompLauncher:** no name changed. The same.
- **A player who downloads from GitHub:** the `latest` notes now say to take
  the 64-bit zip. A link or a bookmark to
  `releases/download/latest/bof3x-latest-win.zip` ends in "Not Found" after
  the first `main` build with the new names. A player who unzips the 64-bit
  zip over a 32-bit folder keeps the install and the saves (one layout, the
  same bundled amd64 Python); a quicksave of the 32-bit build is refused
  with its save offered, as one from an older build is.
- **Tagged releases** keep their names. The store's checked tag is
  `v0.4.0-beta.4`, so a fresh RecompLauncher install on Windows still takes
  that release's `-win-x64.zip` unless the player picks `latest`.

### Not verified in L1

- The release workflow was not run: the renamed files, the new `latest`
  notes and the delete step are read and checked by parse, `bash -n` and a
  stand-in `gh`, not by a run on GitHub.
- `make_release.py` was not run to a zip (that needs the pinned downloads
  and a stripped build). Run: `--help`; the refusal of a build folder with
  no files; and, from the module, `exe_width` on this desktop's `build\`
  (32) and `build-x86_64\` (64) with the name and the note each gets
  (`-win-x86.zip` with the note, `-win-x64.zip` without).
- The file in RecompLauncher's Developer tab: not run.
- The Windows floor and the glibc are floors by headers and imports
  (L0-m M.6); no program ran on Windows 7, 8 or 8.1 or on glibc 2.38
  exactly.
- `checks.yml`'s new step ran on this desktop, not on a runner.

## L2-s as run (lane `rl-l2-s`, 2026-12-14)

Unit L2-s, seam 10: **our own Android save door**, built on branch
`rl/l2-s` from [`android-save-door.md`](android-save-door.md) sections 1, 2
and 5 and Android's API alone (clean room: no RecompLauncher source, no copy
of their door, none of their prose docs was read by the builder). The full
account is that file's section 7; the ledger entry `DIV-0259`.

**What was built** (`android/` alone; no `src/`, no `recomplauncher.json`):

- `Bof3xSaveDoor`, a provider of authority `${applicationId}.recompsaves`,
  in the game's flavour: `call` `info`, `list`, `move`, `delete`;
  `openFile` `r` and `wt`; every other entry point refused. It serves
  `<home>/game/BISLPS00.DAT` .. `BISLPS0F.DAT` alone; a caller's path is
  compared whole with the sixteen served paths (and their `.rl-part`
  forms) and never made into a file name. A `move` is `rename(2)` in the
  same folder.
- **Layout A**, call 7 still open: `places` = 1, folder `0` lists the saves
  that exist. The layout is one function, `doorPath(slot)`; layout B
  (sixteen places for one copy shared with the PC) is that one line
  changed. No `android_saves_shared`.
- **The caller check:** the binder's calling uid, its packages, and the
  package's one current signing certificate (API 28+ `SigningInfo`, API
  26-27 `GET_SIGNATURES`) against `com.recomplauncher.app` and
  `d8da3307...cace3c5`. A debug build given
  `-Pbof3x.doorTestCaller=<pkg>:<sha-256>` accepts one more caller; the
  release build type has no such code (shown from the release APK's dex).
- **The game running:** writes, moves and deletes refused while the game's
  activity is started (SDL runs the game only between `onStart` and
  `onStop`; DIV-0254); reads answered.
- `<queries>` for `com.recomplauncher.app`; no `recomplauncher.saves`
  meta-data (no client reads it).
- A test caller, `android/doorcaller`, and `run_tests.sh`.

**Run:** emulators API 35, 29 and 26, made-up files under the save names:
`adb shell content` refused on every entry point; the test caller refused
when signed with another key and when built as `com.recomplauncher.app`
under our key; the accepted path of description 5.2 (98 checks: list,
sizes, ms times, reads equal to the files, write and move, truncation,
delete, a push as the launcher makes it, 59 attacks refused with the
folder unchanged, empty and absent `game/`, a call with no process starts
it and loads no game library); writes refused while the activity was
started; the release APK refused the test caller (API 29). Lint: no
finding in the lane's files. The i686 build is untouched (no file outside
`android/` and `docs/` changed).

**Open:** the questions of [`android-save-door.md`](android-save-door.md)
7.7 (key rotation, the stricter running-game rule, `delete` of a missing
save, the restored file's time). **Only RecompLauncher on a device can
show** its certificate check passing, its handshake at sync, a backup and
a restore from its screen, and what it shows on a refusal: done-criterion
5, on the owner's Switch.

## L2-p as run (lane `rl-l2-p`, 2026-12-14)

Unit L2-p of section 3, seams 3, 4 and 5: the setup step with no window,
and the file's `inputs`, `prepare` and its exit codes. Branch `rl/l2-p` from
`recomplauncher/round` at `1266f191`. Ledger: DIV-0260 (the number is
the merge's). The guides were read again for the step's rules at
RecompLauncher `87a64313` (`docs/DEVELOPERS.md` "prepare: your own setup
step", "dumps", "IDs for each console"; `docs/SETUP-INPUTS.md`), the
newest commit of its `main` on that day (`git fetch`: no change). Where
the guide did not say a thing, its code was read for the fact alone and
nothing was copied (it is GPL-3.0): `src-tauri/src/lib.rs` (how the step's
lines are read, how `dumps` are read), `profile.rs` and `roms.rs` (how
`check.ids` is read).

### 1. The design

- **One mode of our launcher**, `bof3x-launcher --prepare --copy=<path>`
  (`src/launcher/ui/prepare.cpp`; the argument in `main.cpp`). No window,
  no message box, no question, no game.
- **The importer decides, the step orders.** It runs the importer's own
  commands, the ones the Sources page runs, built in one place
  (`tool_run.h`, "The importer's commands"; the page now calls them too):
  `identify --json`, `sources list`, `sources remove` and `sources add`,
  `stale` (through the page's own `SourcesCheckStale`, with its stamp), and
  `setup --json-progress`. So the step and the Sources page work on one
  `sources.toml` and make one install.
- **The order:** Python is checked (`-c`: 3.11 or newer, Pillow and
  capstone); the copy is identified; a copy already listed is not added
  again, a listed copy of the same release at another path is replaced;
  with no new release in the list and an install that `stale` finds
  current, `progress 1 Already built` and 0; else `setup`.
- **The lines:** `progress <0..1> <text>`: 0 to 0.05 for the checks,
  then the importer's `progress <done> <total> <text>` mapped to 0.05 to
  0.97, then 1. After 60 s with no line the last line is said again with
  the minutes it has run, so the hour's stop never comes and the player
  sees the step work. `wrong-input game <reason>` for a copy that is not
  ours. Every other end prints its reason last, where RecompLauncher's
  short log shows it.
- **`setup.log`:** the run's lines are added at the end of the home's
  `setup.log`, under a line with the date, the folders written short as
  the importer writes them ([`log-paths.md`](log-paths.md): `{install}`,
  `{sources}`, `~`). The importer's `setup` makes the file anew when it
  runs, so a build's log is the importer's lines, then the step's.
- **The temp folder:** under RecompLauncher (`RECOMPLAUNCHER` set) the
  step's own `TMPDIR`/`TEMP`/`TMP`, which RecompLauncher makes in
  `{install}/.recomplauncher-tmp` and removes however the step ends (its
  guide). Else `<home>/setup-tmp`, made empty at the start and removed at
  the end. Either is given to every importer run as `TMPDIR`, `TEMP` and
  `TMP`, so the language layer's game folder (L0-w W.2) and the build's
  records stay inside the install.
- **ffmpeg:** found as the Sources page finds it (`ffmpeg=` of `bof3x.ini`,
  `BOF3X_FFMPEG`, the launcher's folder, the working folder, `PATH`) and
  given to the importer as `BOF3X_FFMPEG`, so the two agree. A PSP disc
  that would be the install's only source and no ffmpeg: code 23 before
  the list is changed. A PC copy with no ffmpeg builds, as on the Sources
  page, without the logo movie's repair (the importer says so in a line).
- **The flag's name:** `--copy`, one argument (`--copy={input:game}`), the
  form the guide asks for with `keeps_copy`. `--game` keeps its meaning.

### 2. The exit codes

| Code | When | The last line (and `exit_codes`' sentence) |
|---|---|---|
| 0 | Built, or already built | `progress 1 Ready to play` / `progress 1 Already built` |
| 20 | The copy is not a source of ours | `wrong-input game <reason>`: the importer's sentence (`identify`), or the step's for a path that is not there, a `.bin`, and a folder that holds the game folder one level down |
| 21 | The importer cannot run | The runtime's sentence (no importer, no Python), or "Python does not have the package Pillow ...", or "... needs Python 3.11 or newer ..." |
| 22 | The release's Python (64-bit in both Windows zips, L0-m M.1) on a 32-bit Windows | "The setup of the game needs a 64-bit Windows ..." (`PROCESSOR_ARCHITECTURE=x86` with no `PROCESSOR_ARCHITEW6432`, or the start's error 193) |
| 23 | A PSP disc would be the only source, and no ffmpeg | "A PSP disc needs the program ffmpeg for its sound and its movie ..." |
| 24 | The importer's `setup` (or a list command) stopped, or the install is not whole after it | "The setup of the game data stopped: <the importer's error line>" |
| 25 | No copy given and none listed; the home not found; the temp folder not made | "No copy of the game was given, and the list of copies is empty ..." |

Not 1 and not 3: our launcher passes the game's code through at Play, and
`"1": "ok"` and `"3"` (Fatal) mean the game's end. RecompLauncher reads
`exit_codes` for the game's end only (`lib.rs:4281`); a step that fails
shows as "Its setup step stopped with code N." with the step's last ten
lines (`lib.rs:5474`). So the sentence a player reads on a failed setup is
the step's last line, and `exit_codes` holds the same sentence for the
record.

### 3. What changed in `recomplauncher.json`

- **`inputs`:** one input `game`. Its label names `.cue` and `.zip`: without
  `.cue` RecompLauncher passes a disc's first `.bin` (L0-i 1), and without
  `.zip` it refuses a `.zip` as "a compressed file" (`profile.rs`
  `packed_by_name`: a `.zip` passes only when the label or `name` names
  it). Formats: a file (`cue`, `iso`, `zip`) or a folder. A `help` line.
- **`check.ids`:** the seven disc releases' serials from "L0-m (measures)
  as run" M.5 (`SLPS-00990`, `SLUS-00422`, `SLES-01304`, `SLES-01319`,
  `SLES-01320`, `ULJM-05029`, `ULES-00193`); the PC game's row stays empty.
  The guide says one input may list the IDs of several copies ("When one
  input takes copies from two consoles ... list both consoles' IDs"), and
  a copy whose ID RecompLauncher cannot read is not refused (`profile.rs`
  `wrong_copy_id`: "One whose ID can't be read isn't refused"). By its code
  it reads a PlayStation disc's serial from `SYSTEM.CNF` through a `.cue`'s
  data track (`roms.rs` `copy_id`); it reads none from a PSP `.iso`
  (`Iso::Psp`), from the PC CD's `.iso` (no `SYSTEM.CNF`), from a PC folder
  (no `param.sfo`) or from a `.zip`. So the check is true where it is read
  (another PlayStation game's disc is refused with its serial), passes
  every other copy to our step, which checks each by its hashes, and earns
  "Verified Copies". The PSP serials are listed for a later RecompLauncher
  that reads them.
- **No `dumps`:** RecompLauncher reads the picked file whole and compares
  its CRC32 (`lib.rs` `setup_work`, `read_whole`). The picked file of a
  PlayStation copy is the `.cue` sheet, whose CRC32 is no disc's, so every
  PlayStation copy would be told it "isn't a known clean dump"; a PC folder
  is not read; a `.zip` or the PC CD's `.iso` would be read whole for
  nothing. Only a PSP `.iso` would match. That is not true for the one
  input, so the check of the bytes stays our step's.
- **`prepare`:** `program` the same two launchers as `start`; `args`
  `["--prepare", "--copy={input:game}"]`; `label` "Makes the game data from
  your copy"; `done` `["{install}/cache/manifest.toml"]`, which every build
  writes anew (a played-in-place PC folder has no `{install}/game`, so the
  game folder is not in `done`). No `keeps_copy`: `setup` reads the copies
  again (the cache keeps the game's data, not the copy). No `env`.
  `start.args` still names no `{input:game}` (L0-i 5).
- **`exit_codes`:** `"20"` to `"25"`, each a sentence of the table above.

### 4. The proofs on Windows (the desktop)

Each with this branch's `build\bof3x-launcher.exe` (i686) and
`BOF3X_HOME` naming a home under `D:\bof3x-runs\rl0\l2p\`; the discs read
from `D:\bof3x-runs\discs` and the PC game from the main checkout's
`bof3\`, neither written. The runs that set up or started the game held
the machine's lock (`D:\bof3x-runs\rl0\game.lock`).

- **A US PlayStation `.cue` into an empty home, through the step alone**
  (`--prepare "--copy=...\Breath of Fire III (USA).cue"`): exit 0 in 107 s.
  Its lines, with the seconds since the start:

  ```
  0s   progress 0.000 Checking your copy of the game
  2s   progress 0.020 Found: PlayStation, USA
  3s   progress 0.040 Added your copy to the list of copies of the game
  3s   progress 0.050 Building the game data. This can take some minutes.
  4s   progress 0.357 Building the data cache from PlayStation, USA (several minutes)
  47s  progress 0.357 Building the data cache: the executable's tables done
  104s progress 0.357 Building the data cache: language layer en-US done
  105s progress 0.663 Laying out the game folder with en-US
  106s progress 0.970 Replacing the previous install
  106s progress 0.970 Checking the new game data
  107s progress 1 Ready to play
  ```

  The home then held `sources.toml` (one row, `psx-us`), `cache\`,
  `game\` and `setup.log`: the importer's log (102.5 s of setup) and, at
  its end, the step's block with `done game={install}\game
  cache={install}\cache`. No `setup-tmp\` was left. No line came more than
  57 s after the one before it, so no keep-alive line was needed in this
  run (the keep-alive was seen with a stand-in, below).
- **The game from that install:** `tools/attract_run.py --minutes 1.5
  --lang en-US --game <home>\game --launcher build\bof3x-launcher.exe`
  (the launcher with `--no-config`): 2,697 frames in 90 s; `bof3x.log`
  read the cache of that home (`DIV-0089 the cache ... checked`, language
  en-US from the cache's loc layer); the title was passed and the attract
  demos ran (the recording's `msg` went 0x07, 0x08, 0x0c, 0x0d, 0x0e,
  0x0f).
- **Again, the same copy:** `progress 0.000`, `0.020 Found`, `0.045
  Checking the game data`, `progress 1 Already built`, exit 0 in 1.6 s.
  With no `--copy`: the same in 0.6 s. The list still had one row.
- **The same release at another path** (a junction to the discs' folder):
  "Your copy replaces the copy at ...", the list's one row now the new
  path, then `progress 1 Already built`, exit 0 in 2.9 s.
- **The Sources page on the same home** (`--check --start --script "wait
  60; open data; press Sources...; wait 60; report sources; press Build
  the install; wait 900; report sources"`): the page listed `source 0:
  PlayStation, USA` with the step's path, built from it (`setup --home
  <home> --json-progress`, 22 s with the build's reuse), "The install is
  ready.", exit 0. The step run after it: `progress 1 Already built` in
  2.3 s. (`tools/launcher_host/ui_compare.py`, which the brief names, is
  not in the tree: it went with the Win32 window in stage P6,
  [`launcher-portable.md`](launcher-portable.md). The page's own `--check`
  driver stands in.)
- **Wrong inputs** (an empty home each time; exit 20, `wrong-input game`
  and the reason, nothing added to the list):

  | Given | The reason |
  |---|---|
  | A folder of text files | the importer's reason (`identify`) |
  | The folder above a game folder | `This folder holds the game folder "BOF3". Choose that folder.` |
  | The US disc's `.bin` alone | `This is a .bin file. Choose the .cue file of the disc. It is in the same folder.` |
  | A file `game.chd` | the importer's sentence for a CHD file |
  | A path that is not there | `The file or folder is not there. Choose your copy of the game again.` |
  | A `.cue` without its `.bin` | the importer's |

- **No importer:** `BOF3X_PYTHON` naming no program: 21 and the
  runtime's sentence. A venv with no packages: 21, "Python does not have
  the package Pillow. ...". `--prepare` with no `--copy` and an empty list:
  25. `--prepare --game X` and `--copy` alone: refused, exit 1.
- **A PSP disc with no ffmpeg** (the European PSP `.iso`, `PATH` without
  ffmpeg, an empty home): 23 in 9 s, the sentence last and in
  `setup.log`, no `sources.toml` written.
- **The keep-alive and code 24** (the Linux build in the WSL, with a
  stand-in for Python and the importer whose `setup` says one line, is
  silent 130 s and stops with `error`): `progress 0.357 Stand-in build`
  at 1 s, `... (1 min)` at 61 s, `... (2 min)` at 121 s, then the error
  line and "The setup of the game data stopped: ..." last, exit 24.
- **The PC game and a `.zip` identify** with the step's command
  (`importer.py identify --json`): the main checkout's `bof3\` is `pc-zh`
  (`pc-folder`); a `.zip` of the US disc is `psx-us`; a `.zip` of the PC
  CD is `pc-disc`. Neither was built through the step here.
- **The temp folder** (after commit `420a6cc0`, which writes it to
  `setup.log`): with `RECOMPLAUNCHER=1` and `TEMP` set, `temp folder:
  D:\...\rltmp`; without, `temp folder: {install}\setup-tmp`, gone after
  the run. On Linux under `bz` with `TMPDIR={install}/.recomplauncher-tmp`:
  `temp folder: {install}/.recomplauncher-tmp`.

### 5. Under RecompLauncher (Linux, the WSL's Bazzite userspace)

RecompLauncher 0.95.0-beta.2 with test control (`tc.py`, `snap.sh`), the
discs read-only at `/discs`. The launcher: this branch built with the
`linux-x86_64` preset (`-DSDL_X11_XTEST=OFF`) in `~/src/rl-l2p`, laid out
by `make_release.py --linux --keep-debug` into
`~/bazzite-sbx/work/l2p/b1` (beside `work/l0tab`; nothing of L0's was
changed). Its `recomplauncher.json` is this branch's with `name` changed
to "L2-p setup step test", so that "Add a build" (`dev_add`) did not take
the id of L0's local build. Bazzite's Python 3.15 has Pillow and not
capstone, so the folder has the venv a Linux player makes
(`runtime/python`, `--system-site-packages`, `pip install
capstone==5.0.9`). The lock was held for the RecompLauncher runs.

- **The file's check** (`dev_check`): no red line; "1 named setup inputs;
  multidisc hashing deferred"; "Setup step: bof3x-launcher"; the two
  fresh-folder warnings of [`recomplauncher.md`](recomplauncher.md) 5.2.
  The Developer tab says "Needs a One-Time Step". The Overview's Launcher
  Support box: **Full Support**, Easy Setup, Game Settings, Full Setup
  Step, Verified Copies and Cloud Saves on ("From the project"); Handheld
  Rating not yet.
- **The copy page:** Play opened "Insert Your Copy" with the input's label
  and "Makes the game data from your copy". The US `.cue` was picked in
  RecompLauncher's picker, then Set Up.
- **The progress on its screen:** "Setting up", "Reading your copy",
  "Checking your copy", "Getting the extras" and our text under it
  ("Building the data cache from PlayStation, USA (several minutes)").
  RecompLauncher's events carried each of our lines with its fraction:
  0, 0.02, 0.04, 0.05, 0.357 (three texts), 0.663, 0.97 (two), 1 "Ready to
  play", then "Your files are set up." and "Ready to Play", 79 s in all.
  The importer's own time: 73.5 s. The install then had `cache/`, `game/`,
  `sources.toml` (`/discs/Breath of Fire III (USA).cue`, `psx-us`) and
  `setup.log`; no `.recomplauncher-tmp`.
- **Play** started our launcher (its window, the default of `show_launcher`
  for a folder with no `bof3x.ini`); the setup step did not run at Play.
  The window was closed with SIGTERM: RecompLauncher's event "stopped",
  code 0.
- **The step again** (the Developer tab's Easy Setup, the same `.cue`,
  "Used last time", Set Up): `Checking your copy of the game`, `Found:
  PlayStation, USA`, `Checking the game data`, `progress 1 Already built`,
  "Your files are set up.", 2.2 s.
- **`wrong-input`, the round trip:** a `.zip` holding one text file: our
  step ended 20 and RecompLauncher went back to "Insert Your Copy" with the
  pick kept and our reason under the file's name and as a message ("This
  .zip holds no disc image (.cue/.bin or .iso) and no game folder with
  BOF3.exe."). Its event text: `WRONG_INPUT|game|<reason>` and "Its setup
  step stopped with code 20.". The list kept its one row.
- **A folder of text files** (`picks/plain`): RecompLauncher gave its
  parent (`/work/l0tab/picks`), as L0-i saw. That parent holds L0's
  stand-in game folder `pcstand`, so our reason was `This folder holds the
  game folder "pcstand". Choose that folder.`: true for the folder the step
  got, though not the one the player picked.
- **`verified` stayed empty** in every setup event: the badge "Matches the
  verified ... disc" comes from `dumps` only (the guide, "Only a file with
  `dumps` is read whole"). `check.ids` counts for Verified Copies in the
  support box. A disc of another game was not tried (none in the sandbox).
- **Not done in the sandbox:** the game itself from this install (L0
  started one in [`recomplauncher.md`](recomplauncher.md) 5.4; Play here
  stopped at our window), a PSP or PC copy, the 1 GB free-space rule.

### 6. The gates

- **Both Windows widths build** (`build`, i686; `build-x86_64`): no
  warning in a file this unit touched. The 64-bit launcher's step: the
  parent-folder case, exit 20 as the 32-bit one.
- **The launcher's host tests** (`tools/launcher_host`, a host build of
  this branch): `config_tests` 5,717 checks, 0 failures; `save_tests` 123
  checks, 0 failures.
- **`codegen_same`**, the i686 build of `1266f191` against this branch's
  (before `420a6cc0`): 1,162 objects compared (code and data); 4 differ,
  all the launcher's: `main.cpp`, `page_sources.cpp` and `tool_run.cpp`
  (changed), `prepare.cpp` (new). No object of the game moved.
- **The schema:** the file is valid against the live schema
  (`jsonschema` 4.25.0, Draft 7, 0 errors; the live schema's sha256 the
  same as L0-m's copy). The schema is not in the tree.
- **`ledger_check`:** with the placeholder id it reports "0 ID lines"
  for the new entry (the id must be `DIV-NNNN`); with the id written as
  `DIV-0259` for the test, only the Status line's count differs. The
  coordinator numbers it at the merge.

### 7. For the owner

- **The `.bin` is refused** with a sentence that asks for the `.cue`. The
  importer could read a single-track `.bin`, but a `.bin` from
  RecompLauncher means a label without `.cue`, and the `.cue` reads every
  track.
- **`check.ids` and no `dumps`** (section 3). A `dumps` list would read
  every PlayStation player's `.cue` sheet as a bad dump.
- **The language a disc-only install starts in.** The file's language row
  shows "Chinese (PC version)" (`original`) as the default (L1's keys).
  A disc-only install has no Chinese text, and our launcher takes the
  first language the install holds when the ini has none (DIV-0102). If
  RecompLauncher writes `language=original` into a new `bof3x.ini`, a
  disc-only player could be refused at Play. Not seen here (no row was
  pressed); for L1 and L3 to check.
- **The setup codes in `exit_codes`** are for the record: RecompLauncher
  reads `exit_codes` at the game's end only. A player sees the step's last
  line, which holds the same sentence.

### 8. Not verified

- **RecompLauncher on Windows** (the owner's): the copy page, the `.cue`,
  the step's console (our launcher is a GUI program there; the lines on
  stdout reached a pipe in every Windows run here, not RecompLauncher's
  reader).
- A PC game folder and a PC CD `.iso` or `.zip` built through the step
  (identified only); a PSP disc with ffmpeg through the step; two copies.
- A step run that the hour's limit would stop: the keep-alive was seen
  with a stand-in, not in a real build longer than a minute of silence.
- The 32-bit Windows end (22): no 32-bit Windows here; the test reads the
  environment only.
- RecompLauncher's 1 GB free-space rule, and a full disc during a build.

## L2-m and L2-a as run (lane `rl-l2-ma`, 2026-12-14)

**The machine:** the owner's Windows desktop, branch `rl/l2-ma` from
`recomplauncher/round` `1266f191`. The harness root is
`D:\bof3x-runs\rl0\l2ma`: `base\` holds the four files of the base commit's
32-bit build, `new\` this branch's, `home\` the install the runs start
(`bof3x.ini` with `cache=` naming `analysis\cache\pc-plus-us`,
`language=en-US`, `display=windowed`, `show_launcher=1`; `game\` a folder
of copied small files and junctions to the main checkout's `bof3\DAT`,
`BGM`, `SND`). Every run that started the game held
`D:\bof3x-runs\rl0\game.lock`. **No RecompLauncher ran:** the variables
were set by hand. Neither call was answered by the owner; each unit builds
the recommendation of section 6.

### L2-m, the mode (seam 8, call 5)

**What it does.** `StartRecompMode` (`src/launcher/start.cpp`) reads
`RECOMPLAUNCHER_MODE` only when `RECOMPLAUNCHER` is set, and never on
Android. The values are RecompLauncher's (its `docs/DEVELOPERS.md`, the
table "Every game the launcher starts also gets these", read 2026-12-14 in
the clone at `D:\bof3x-runs\rl0\ext\RecompLauncher`): `bigpicture` when Play
was pressed in Big Picture mode, else `desktop`; `RECOMPLAUNCHER_PAD` is
`xbox` or `playstation`. Under `bigpicture`:

| Case | What happens | Where |
|---|---|---|
| The install is ready | No window of ours, whatever `show_launcher` says; the game starts | `Session::Find` (`src/launcher/ui/main.cpp`) |
| Full screen | BOF3.CFG's line 1 is `1` for this run, after the preset, whatever `display=` says; `bof3x.ini` is not written | `StartApply` (`start.cpp`) |
| `--config` | The window opens, as before | `Find` |
| No install | The Sources page opens first, as before (the window is a normal window, not full screen); after a build the game starts with no window | `Find`, `StartSetUpFor` |
| An install an older release built | The rebuild question comes first, as before; Yes opens the Sources page with the rebuild, then the game starts with no window | `Find` |
| Android | Nothing: RecompLauncher gives the app no environment | `StartRecompMode` |

`desktop`, no mode and a mode that is not known change nothing; the line
`RecompLauncher started this launcher: mode ..., pad ...` says the mode, the
pad and what changes, once a start, on stderr. The pad's kind changes
nothing: the game's prompts are its own text. One exception to "the ini is
not written", older than this unit and kept: with no `language=` in the
ini, a start with no window writes the language it chose (DIV-0102 as
amended 2026-12-12), as under `show_launcher=0`.

**What a pad cannot reach** (`--check --start --keys`, an empty home under
`bigpicture`, the importer present): the Sources page opens; the pad moves
the focus over its buttons (captures `out\navB*.png` of the root: Close, then Get ffmpeg,
Folder..., File...), and `pad-cross` on File... opens the picker (the check's
`pick` answered it, `navC.png`). But the picker is the system's own file
dialog (SDL's `SDL_ShowFileDialogWithProperties`), which a pad cannot work;
the "Add a source" box needs typing; and the rebuild question is SDL's
message box, which a pad cannot answer. (These three are by reading what
the dialog and the box are; no real pad was tried on them.) So a first setup or a rebuild from
Big Picture needs a keyboard and a mouse today. RecompLauncher's own setup
(Easy Setup, L2-p) is the road a pad can take; a question drawn in our
window in place of the message box would close the second gap.

**Proofs.**

1. **Big Picture starts the game full screen with no window of ours.**
   `RECOMPLAUNCHER=1 RECOMPLAUNCHER_MODE=bigpicture RECOMPLAUNCHER_PAD=xbox`,
   no arguments, the real game: stderr has the mode line, "the settings
   window does not open (show_launcher=1 in bof3x.ini does not change)" and
   "display fullscreen for this run, not windowed"; no `scale ..., renderer`
   line (the window's first line) is printed; the game's log has
   `DIV-0032 window borderless: 0,0 3440 x 1440` (the whole display); a
   screen capture 25 s in shows the game on the whole screen
   (`out\real_big_screen.png`, a picture of the game: not in the
   repository). The launcher waited for the game and ended with its code
   (1, from the `taskkill` that ended it).
2. **The ini on disk is byte-identical after the run**: SHA-256 `cd7d6d56...`
   before and after. BOF3.CFG's line 1 went from `0` to `1`.
3. **Unset and `desktop` give what the base commit gave.** A stand-in for
   `bof3x.exe` (a 30-line program of the scratchpad, not in the tree) writes
   its command line, working folder and sorted environment. Base build and
   this build, the same home and ini, five cases: no variable through the
   window's Play (`--script "press Play"`), `desktop` with `pad
   playstation` through Play, no variable with `--no-config`, `desktop`
   with `--no-config`, and the unknown mode `tv` through Play. In all five
   the command line, the folder, the environment (116 to 120 lines, the
   stand-in's own file name aside), `bof3x.ini` after and BOF3.CFG after are
   equal; stderr differs by the one mode line under `RECOMPLAUNCHER`. The
   base build under `bigpicture` opens the window (its `scale 1, renderer
   direct3d11` line) and writes line 1 as `0`; this build with `--config`
   under `bigpicture` opens the window and writes `1`.
   (`tools/launcher_host/ui_compare.py` is gone since the cutover,
   [`launcher-portable.md`](launcher-portable.md) 14, so this stand-in is the
   comparison.)
4. **No install:** the same variables in an empty home: the Sources page
   opened on the screen (first run), and in `--check --start` (`check: the
   Sources page opened (first run)`). The launcher was ended by hand.

**Not run:** a stale install under `bigpicture` (the order in `Find` is
unchanged and was read, not run); the 64-bit build's launcher (built, not
started); Linux. **Not seen:** RecompLauncher's own Big Picture and what it
sets: the owner's.

### L2-a, "now playing" (seam 12, call 6)

**What it does.** `Presence` (`src/game/achievements/achievements.cpp`),
called every fifth scan of the save block (about every 5 seconds) while
Recomp Achievements is in use and a New Game or a load has put a game in
play, sends `rl_ach_presence` the line `Chapter <n> - Ryu level <l>`, with
` - Ranked run` at its end in a ranked run. Chapter 0, a New Game's opening
before `chapter_1`, says `Opening`. Nothing in the attract demo (chapter 16)
or with Ryu's level 0 (after the ending the records are cleared: the last
line stays). The words are ours; no text of the game's is read. The
launcher makes no `rl_ach_*` call.

**The SDK's limits** (`rl_achievements.h` and `sdk/src/rl_achievements.c`
at the pin `89f4c47b`; `docs/SPEC.md`): the line is kept in 256 bytes (255
characters, cut beyond); `rl_ach_presence` sends only a line that is not the
last one sent, and after a new connection the last one is forgotten so the
next call sends again; it is a live-only line (dropped when there is no
connection, never queued). SPEC.md: "Sent when it changes, at most about
every 5 seconds" - the library does not hold a port to it, so the 5 seconds
are ours. Our longest line, `Chapter 17 - Ryu level 99 - Ranked run`, is 38 characters.

**Proofs** (Test Mode: `BOF3X_ACHIEVEMENTS=recomp`,
`RL_ACH_TEST=tools/achievements/list.json`, `input_run.py --lang en-US`):

| Run | Recipe (save) | The lines sent (Test Mode's `Now playing:`) | What it shows |
|---|---|---|---|
| `combat_new` | `combat_exp` (`combat`), 3,764 frames | `Chapter 1 - Ryu level 1`, once | A loaded save; about 20 looks at the same state over the run, one line sent |
| `whelp2` | `whelpBoss` (`whelp_boss`), 13,181 frames | `Opening - Ryu level 1`, then `Chapter 1 - Ryu level 1` | A chapter change: the second line comes at `chapter_1` |
| `bad2` | `badEnding` (`preMyriaFight`), 3,703 frames | `Chapter 15 - Ryu level 46`, once | After the ending the records are cleared; no line follows |
| `bc_ranked2` | `battle_commands` (New Game), 3,530 frames, `BOF3X_RANKED=1`, a build with a local ranked key (not kept) | `Opening - Ryu level 1 - Ranked run` | A New Game and the ranked mark |

Each line is also in the game's log as `achieve     now playing: ...`, once
for each change. An earlier build (no `Opening`, no level-0 test) sent
nothing in the opening and sent `Chapter 15 - Ryu level 0` after
`badEnding`'s ending; both were changed, and the four runs above are of the
final build. **No level-up** was reached: no short recipe has one (Ryu
stayed at level 1 through `whelpBoss`'s fight).

**The line does not move game state.** `combat_exp` with the line on
(`BOF3X_ACHIEVEMENTS=recomp`, Test Mode, the skip list
`tools/statehash_skip.txt`), twice on the base commit's build and once on
this branch's: `statehash.py check` "identical on all 3713 compared ticks",
the two references disagreeing on 0 pages; `statehash.py diff` of one base
run against the new one, identical. The new run sent its line (`Chapter 1 -
Ryu level 1`).

### The gates

- Both Windows widths build: `cmake --preset i686` and `--preset x86_64`
  in the worktree's own `build` and `build-x86_64`; no warning in the three
  changed source files.
- `tools/launcher_host`, built with llvm-mingw's `x86_64-w64-mingw32-clang++`:
  `config_tests` 5,717 checks, 0 failures; `save_tests` 123 checks, 0
  failures.
- `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'`, an ini-less copy of this
  branch's 32-bit files in `D:\bof3x-runs\rl0\l2ma\L`, `--game` the main
  checkout's `bof3`: the game process ended 0 ("self-test only: done"); no
  shadow module reports a mismatch.
- `tools/achievements/check_list.py`: 92 rows, 160 events, exit 0.
- `tools/ledger_check.py` with the two entries numbered 0259 and 0260 for
  the check (then put back): 260 entries, 0 errors. `ledger_registry.py
  --check` wants the two new records: the registry is made again when the
  entries are numbered at the merge.

**Not run:** a level-up (no short recipe reached one); a quickload; a real
RecompLauncher session, where the line is meant to show on the profile.

### The calls defaulted, and how to reverse each

- **Call 5:** under `bigpicture` no window and full screen. To reverse:
  remove the `big_picture` test in `Session::Find` and the block after
  `ConfigPresetApply` in `StartApply`; the mode line can stay. For "full
  screen only" or "no window only", remove one of the two.
- **Call 6:** the chapter, Ryu's level and the mark. To change the words:
  the `snprintf` lines of `Presence`; to send none, remove the call of
  `Presence` in `Achievements_Frame`. Either way the ledger entry follows.

## The gate on the merged tip (lane `rl-gate`, 2026-12-14)

The merged tip `64ad7221` (branch `recomplauncher/round`), built and run as
one for the first time, in the worktree `.claude/worktrees/rl-gate` (branch
`rl/gate`). The base for the comparisons is `main` at `726dc3fa`, built in a
second worktree under the root. The harness root is
`D:\bof3x-runs\rl0\gate`; every raw log named below is under its `logs\`,
`sh\` or `ach\`, not in the repo. One defect of the merge was found and
fixed (`9abc12d3`, row 2b). One design defect was found and not fixed: the
language default (below the table).

| # | Check | Command (short) | Result |
|---|---|---|---|
| 1a | Windows, both widths | `cmake --preset i686`, `--preset x86_64`, full builds; the base the same | all four rc 0. No warning in a file of the round (`achievements.cpp`, `ledger_registry`, `launcher/start.*`, `ui/main.cpp`, `page_sources`, `prepare.*`, `tool_run.*`); 453 warnings in all at i686, 430 at x86_64, none new in those files |
| 1b | Linux ELF and launcher | `cmake --preset linux-x86_64 -DSDL_X11_XTEST=OFF` in the WSL's `~/src/rl-gate` | rc 0; 666 warnings in all, none in the round's files. Built at `64ad7221` (`9abc12d3` changes no binary) |
| 1c | Android debug and release APKs | `android/build.sh --sdl ... assembleDebug -Pbof3x.doorTestCaller=...`; `assembleGameRelease` with a throwaway key | both rc 0; the release APK is signed by the throwaway key (`apksigner verify`), and the key's folder was deleted after. No warning in the round's files |
| 2a | CI's python steps | the 34 steps of `checks.yml` that need no game data, `recomplauncher_check.py --schema .../raw-schema-87a64313.json` among them | all rc 0 |
| 2b | Launcher host tests | `tools/launcher_host`: `config_tests`, `save_tests` | **red at the merge**: `config_tests` 20 failures (DIV-0259..0262 have no row in the presets fixtures; "262 ours, 258 the tool's"). A merge slip: the merge made `ledger_registry.h` again and not the two fixtures. Fixed in `9abc12d3` (`ledger_registry.py presets` for `original` and `en-US`): 5,789 checks, 0 failures. `save_tests` 123 checks, 0 failures |
| 2c | The censuses | `width_census --check`, `reloc_census --check`, `os_census --headers` (and `--check`, `--boundary`), `ast_cast_census build-x86_64 --check` (a configure with `compile_commands.json`, as build.yml) | all ok; `ast_cast_census` 905 units |
| 2d | The Linux and Android lists | `linux_tree.py --check` and `fnptr_census --check` in the WSL; `linux_tree.py --check --target aarch64-linux-android26 --codegen` with the NDK | Linux: ok, 861 files, 0 waiting; `fnptr_census` 0 failing, 16 waiting. Android: ok, 862 files, 860 compile, the 2 that wait need `d3d11.h` |
| 3 | No game object moved | `codegen_same.py`, i686, the base `726dc3fa` against the tip | 1,162 objects, 9 differ, each expected: `achievements.cpp` (L2-a); `start.cpp` of the launcher and of the dev launcher (L2-m); `ui/main.cpp` (L2-p, L2-m); `ui/page_sources.cpp`, `ui/tool_run.cpp`, new `ui/prepare.cpp` (L2-p); `config.cpp` of the launcher and of the dev launcher (source unchanged: it includes `ledger_registry.h` through `config.h`, and the registry has four entries more). No other object |
| 4 | Self-tests | `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'` hosted (32-bit, the main checkout's `bof3`); the exe host at 32 bits, at the moved base `0xA00000`, at 64 bits | all four: process exit 0, "self-test only: done". Hosted: 1,368 s, 0 mismatches in every gate; the only mismatch lines are `gte_ratan2`'s logged control words `037F` and `007F`, which its log calls "not the gate: a word the game never sets" (not compared with `main`'s log) |
| 5 | The ten state-hash routes | `input_run.py` per route, base and tip, 64-bit exe host, the gate's own orig6-shaped install, then `statehash.py diff --skip-list` | all ten **identical** on every compared tick, with no noise to explain (`shop` 3,137 ticks included): field_menu 1,409, menu_screens 1,729, combat 2,561, shop 3,137, dragonTransform 4,289, cutsceneAndNue 7,361, whelpBoss 13,121, worldMapAndAreaTransition 2,113, caughFish 3,841, masterAndManillo 5,505. Each run rc 0 on its first try, the machine quiet before and after; `BOF3.CFG` still `0\r\n1\r\n` at the end. Achievements off |
| 5b | Music | `music_heard.py` on `combat` and `whelpBoss`, the tip | both pass: `combat` 4 tracks, 40 ring lines; `whelpBoss` 6 tracks, 164 ring lines; heard advanced on every playing stretch |
| 6a | `--prepare` from a release-shaped folder | the 64-bit zip of row 7 unpacked; `RECOMPLAUNCHER=1 bof3x-launcher --prepare --copy=<US .cue>`; again from the European PSP `.iso` | US: exit 0 in 296 s, "Ready to play"; the keep-alive lines ("(1 min)", "(2 min)") during the build. PSP: exit 0 in 352 s (language en-150), keep-alive lines to "(4 min)" during the logo conversion |
| 6b | Play, no `bof3x.ini` | the US and PSP installs above, `RECOMPLAUNCHER=1`, output to a file as RecompLauncher does; Play pressed in our window | both: "a disc-only install, no Chinese text: language en-US (en-150), the first it holds (DIV-0102)"; the game started and passed the title into the attract areas; `language=` written to the ini |
| 6c | Play, the manifest's defaults as `bof3x.ini` | `[bof3x]` with every `settings[].defaults` key (`language=original` among them); and an ini of the one key a player's pick of "Chinese (PC version)" writes | **red, both installs, both inis**: the launcher exits 1 in 1-2 s, no game, no message box. See below |
| 6d | Big Picture | `RECOMPLAUNCHER_MODE=bigpicture`, the US install, its ini at `display=windowed`, `show_launcher=1` | no window of ours (the "settings window does not open" line), "display fullscreen for this run, not windowed. bof3x.ini does not change."; the game log: borderless 3440 x 1440. The ini after is byte-equal to the one before. The game closed: launcher exit 1. A made Fatal (`off=gate_not_a_code_name`): the game's FATAL line, launcher exit 3 |
| 6e | "now playing" | `combat_exp` recipe on the US install, `BOF3X_ACHIEVEMENTS=recomp`, `RL_ACH_TEST=tools/achievements/list.json` | our log: `now playing: Chapter 1 - Ryu level 1`; the SDK's Test Mode log: `Now playing: Chapter 1 - Ryu level 1`, after `chapter_1` reported from the save as earlier |
| 6f | Under RecompLauncher 0.95.0-beta.2 (Bazzite sandbox) | the Linux release of the tip in `work/gate/b1`; test control: `dev_add`, `dev_check`, `setup_copy` (the US `.cue`), `set_game_setting`, `play` | Developer check: no red line, the same lines as L2-p's (two fresh-folder warnings). Easy Setup: "Ready to play", "Your files are set up." **Play from that install reached the title** (`window` row "Do not open", `display` row "Window"): our launcher chose en-US, Direct3D 11 through DXVK, the game passed the title into the attract area; ended with SIGTERM, RecompLauncher's event "stopped", code 0. The two row changes wrote `show_launcher=0` and `display=windowed`, nothing else. Launcher Support: Full Support, "From the project"; Easy Setup, Game Settings, Full Setup Step, Verified Copies, Cloud Saves on; Handheld Rating not |
| 6g | Android, emulator `bof3x35` (`-gpu host`, no window) | the debug APK installed with `-r` over `io.github.kerokline.bof3x.debug`; started; `android/doorcaller/run_tests.sh refuse-shell accept started` with the debug app's own `game/` set aside and put back | install "Success"; the app started and its activity was in front; its log reached the title's data (`DEMO.DAT`, track 141), `RecompLauncher's session: none`. Door: `refuse-shell` 10 ok, `accept` 98 ok, `started` 10 ok, 0 failures. `io.github.kerokline.bof3x` was not touched; the Switch was not used |
| 7 | Release shape | `make_release.py` for `build-x86_64` and for `build`; `release.yml` read with `yaml`, each `run:` through `bash -n` | `bof3x-vgate-win-x64.zip` (1,225 files) and `bof3x-vgate-win-x86.zip`; `recomplauncher.json` at the top of each; only the x86 README has the 32-bit note. The pinned downloads came from a cache copy whose files match the pins. `release.yml`: 40 `run:` blocks, 0 `bash -n` failures |

**Not run:** the state-hash routes at 32 bits (time); `refuse-caller` of the
door's tests (it wants a caller with another key or id, or a build that
does not accept it); a PSP or PC copy through
RecompLauncher's Easy Setup; Big Picture and "now playing" under a real
RecompLauncher session (both were run with the environment set by hand).

### The language default: a silent refusal under RecompLauncher

The manifest's `language` row has the default "Chinese (PC version)"
(`language=original`), and RecompLauncher shows all six choices on every
install. On a disc-only install (the US PlayStation disc, or the European
PSP disc alone) the PC's Chinese text does not exist.

- **What happens at Play.** With `language=original` in `bof3x.ini`,
  `ConfigResolveLanguage` (`src/launcher/config.cpp`) refuses: the launcher
  ends through `StartDie` with **exit code 1** after 1 to 2 s, and no game
  starts. The sentence, on stderr only:

  > bof3x.ini's language=original asks for the port's Chinese text.
  >
  > This is a disc-only install: its cache is not built from the PC game
  > and has no loc\zh-CN layer, so the port's Chinese text is not there and
  > the game would play without text (DIV-0102).
  >
  > The languages it holds: en-US.

  (`en-150` on the PSP install.) The same on the US and the PSP install,
  with the full-defaults ini and with the one-key ini.
- **What the player sees: nothing.** Under RecompLauncher the launcher's
  stdout and stderr go to a file (RecompLauncher `lib.rs` 3914-3920, read
  for facts), so `OutputRedirected()` is true and no message box opens
  (`g_no_box`, `src/launcher/ui/main.cpp` 860). Exit code 1 is `"ok"` in
  our `exit_codes`, which RecompLauncher maps to a normal close (`lib.rs`
  4216). Measured in the sandbox (row 6f): the language row set to
  "Chinese (PC version)", Play: RecompLauncher's event "stopped", code 0;
  its window shows "Ready to Play" again and no message. The sentence is
  only in RecompLauncher's game-output file.
- **How the ini gets the key.** RecompLauncher writes only the keys a
  player changes (row 6f: two rows, two keys). So with no pick the launcher
  chooses the first held language and plays (row 6b). The refusal comes
  when a player picks "Chinese (PC version)" on a disc-only install, or
  after anything that writes the defaults. The row's default also shows
  "Chinese (PC version)" on a disc-only install where the game plays in
  English: wrong, but harmless by itself.
- **The same holds for every refusal under RecompLauncher**, not only this
  one: each `StartDie` ends 1, which is "ok", with no box. This is the
  design of L2-p's exit codes and the no-box rule together, not a merge
  slip, so it is not fixed here.

**Fixes, smallest first, each a design choice for the owner:**

1. **The launcher, under `RECOMPLAUNCHER`, ends a refusal with a code that
   is not "ok"** (for example 3, or a new code with its own `exit_codes`
   sentence). RecompLauncher then shows "Closed Unexpectedly" with that
   sentence. Fixes every silent refusal at once. Costs: one code for many
   causes, so the sentence must be general ("The launcher stopped before
   the game. Its reason is in the game's output."); the codes are part of
   DIV-0260.
2. **`language=original` on a disc-only install falls back to the first
   held language** with a log line, as no `language=` does. The game plays.
   Costs: amends DIV-0102 (a named language is today a promise); a player
   who picks Chinese gets English with no sign of it under RecompLauncher.
3. **The manifest's default changes** (to "English (US PlayStation)").
   Fixes only what the row displays: the default is not written to the
   ini, so it changes no Play; and it is wrong for a PC install, whose
   game is the Chinese one.

1 and 2 together cover both the general silence and this case. None was
implemented here.

## The silent refusal, as fixed (lane `rl-refuse`, 2026-12-14)

Fix 1 of the three above, built on branch `rl/refuse` from
`recomplauncher/round` at `4f7d240d`; ledger DIV-0263. **Fixes 2 and 3 are
not built: they are the owner's call.** So `language=original` on a
disc-only install is still refused (DIV-0102 as it was), and the
manifest's `language` row still shows "Chinese (PC version)" as its
default; what changed is that the player now sees the refusal.

**What it does.** When RecompLauncher started the launcher to play
(`RECOMPLAUNCHER` set, read through `StartRecompMode`; not `--check`,
`--prepare`, `--set` or `--list`), `StartDie` (`src/launcher/ui/main.cpp`)
still prints its sentence on stderr (and opens the box where the box rule
allows), then:

- writes the sentence to **`bof3x-launcher.log`** beside the launcher, a
  new file each time: a line with the date and the code, the sentence,
  and a line that says what the short paths mean. The folders are written
  short by [`log-paths.md`](log-paths.md)'s rule (`{install}`, `~`;
  `BOF3X_LOG_PATHS=full` leaves them);
- ends with **31** when `bof3x.ini`'s `language=` (or the window's choice)
  names a language that the install does not hold and it holds another
  (`ConfigResolveLanguage`'s new `not_held`, `src/launcher/config.cpp`);
  else with **30**.

| Code | `exit_codes`' sentence |
|---|---|
| 30 | The game did not start. The reason is in bof3x-launcher.log. Use Open the log folder to find the file. |
| 31 | The game did not start. This install does not have the language that you chose. Choose a different language in the game's settings, then play again. |

**Why a file of ours.** RecompLauncher's file of what the game printed is
its own (`game-output/<id>.log` in its data folder, `lib.rs` 3914-3920 and
8554, read for the fact), not under the game's folder, and not one a
player is told about. Its crash window shows the newest log of the game's
own folders written since Play (`recent_log_path`, `own_log`, `lib.rs`
7659-7720), which `bof3x-launcher.log` in `{install}` (the manifest's
`folders.logs`) is. Measured below: the window shows it.

**The codes.** Free in the tree: 1 is the game's normal close and the
launcher's refusals outside RecompLauncher, 2 the game's account mode, 3
the game's `Fatal`, 20 to 25 the setup step's (`ui/prepare.h`), 127 a POSIX
child that did not start; the game's other ends are Windows' exception
codes. `--prepare` keeps its own codes; `Refuse` (a command line we do not
know) still ends with 1: RecompLauncher's `start` gives no argument.

**Every `StartDie` call was read** (`start.cpp` 21, two of them
Android's only; `ui/main.cpp` 11; the developer launcher's and Android's
mains define their own): each is a
refusal or a failure before the game starts (a file missing, a setting it
cannot use, no game data, a language not held, a process that did not
start, the window that did not open). None is a normal end. A normal close
of the game still returns the game's code from `StartGame`.

### The proofs

On Windows, the 32-bit build of `rl/refuse` and the gate's 32-bit build of
the tip (`D:\bof3x-runs\rl0\gate\T32`) as the base, swapped into one
disc-only install (a copy of the gate's US install,
`D:\bof3x-runs\rl0\refuse\us`), RecompLauncher's environment set by hand
as L2-m did (`RECOMPLAUNCHER=1`, `RECOMPLAUNCHER_MODE=desktop`,
`RECOMPLAUNCHER_PAD=xbox`, output to a file); "plain" is the same with no
`RECOMPLAUNCHER*` variable. The lock was held for each run.

| `bof3x.ini` | Under RecompLauncher: base / new | Plain: base / new | stderr base vs new |
|---|---|---|---|
| `language=original` | 1 / **31**, `bof3x-launcher.log` | 1 / 1, no file | equal, both cases |
| `language=ja-JP` (not built here) | 1 / **31** | 1 / 1 | equal |
| `language=en-US`, `psp=bogus` | 1 / **30**; the log shows `{install}\bof3x.ini says psp=bogus ...` | 1 / 1 | equal |
| `language=en-US`, `show_launcher=0`, the game played 25 s and closed (`taskkill`, no `/F`) | 1 / 1 | with `BOF3X_WAIT=1`: 1 / 1; without: 0 / 0 (the launcher does not wait) | - |

- **The box outside RecompLauncher** (`language=original`, started with no
  redirection): both builds open a `#32770` box with the title "Breath of
  Fire III - bof3x"; its text, read from the box's controls, is the same
  in both; closed, both end 1. No `bof3x-launcher.log` is written.
- **The 64-bit build:** `language=original`, 31 under RecompLauncher, 1
  plain.
- **Under RecompLauncher 0.95.0-beta.2** (the Bazzite sandbox): the branch's
  Linux `bof3x-launcher` (`linux-x86_64` preset, `-DSDL_X11_XTEST=OFF`, in
  `~/src/rl-refuse`) put into a copy of the gate's `work/gate/b1`
  (`work/refuse/b1`, its `recomplauncher.json` this branch's with `name`
  "Refusal fix test"), `dev_add`, Easy Setup from the US `.cue` ("Already
  built"), then Play. With `language=original`: "Refusal Fix Test Closed
  Unexpectedly", under "What This Code Means" and again as the message the
  sentence of 31, then "From /work/refuse/b1/bof3x-launcher.log" and the
  file's lines; the event `stopped`, code 31, `secs` 0. With
  `language=en-US` and `psp=bogus`: the same window with the sentence of
  30 and the psp sentence from the file, `{install}/bof3x.ini`; code 30.
  Before this fix the same Play gave code 0 and "Ready to Play" (the gate,
  row 6f).

**The gates.** Both Windows widths build (rc 0; 453 warnings at i686 and
430 at x86_64, the gate tip's counts; none in a changed file).
`tools/launcher_host`: `config_tests` 5,812 checks, 0 failures (five new
checks of `not_held`), `save_tests` 123 checks, 0 failures.
`codegen_same`, the gate's i686 tip build against this branch's: 1,163
objects, 6 differ, all the launchers': `config.cpp`, `start.cpp` and
`ui/main.cpp` of `bof3x-launcher`, `config.cpp`, `start.cpp` and
`launcher.cpp` of the developer launcher. No object of the game moved.
`recomplauncher_check.py` with the live schema: valid. `ledger_check`: 263
entries, 0 errors; `ledger_registry.py --check`: ok; the presets fixtures
made again.

**Not verified:** RecompLauncher on Windows (the owner's); Proton; Android
(not changed: its `StartDie` takes the kind and does not read it); a
refusal under Big Picture (the same code path).

## 7. Not verified

- **Everything RecompLauncher does is from its guides, not from a run.**
  The guides change often: the SDK's reference of 2026-12-02 had no
  `{data}`, no `inputs` list and no `system` block. L0 reads them again.
- **The two guides differ.** RecompLauncher's own `DEVELOPERS.md` has parts
  the SDK's reference lacks ("Not allowed", the Android keys, editions,
  `retroachievements`), and the SDK's schema refuses keys it does not list.
  Which one the launcher follows for each key is L0-m's.
- **"Not allowed" names "a separate setup program the player has to run".**
  Our launcher is the one program and does the setup in its own window.
  Whether that reading sends a release back is not known; seam 4 ends the
  question.
- **The picker's words** (seam 1): that `win` is read as Windows and
  `aarch64` as ARM is inferred from what was installed on two machines, not
  read.
- **Whether the session, the backup and the exit code behave the same on
  Linux and through Proton** as on the owner's Windows install.
- **Whether a `prepare` step's program may be a launcher that starts a
  second program** (ours starts the importer's Python), and what the
  step's own temp folder and the 1 GB rule mean for a disc-only install's
  423 MB cache ([`android-round.md`](android-round.md) 1.3, seam 10).
- **The save door:** the protocol; whether a door may answer for a file
  pattern; what RecompLauncher does with a file over 64 MB (no save is).
- **What a synced quicksave does** on a build that did not make it.
- **The library's two commits** were read by their titles and a diff of
  the licence and the header, not line by line.
- **`HANDOFF.md` and `STATUS.md` were read by search**, and both are a truth
  pass behind `main` (2026-12-11): stage D's last two steps merged since
  (PRs #361, #364). A RecompLauncher line elsewhere in either may add to
  this.
- The sizes of the waves.

## The schema's pin moved, 2026-12-30

`tools/recomplauncher_check.py` is pinned to the tag `v0.95.0-beta.3`
(`a94be901`, 2026-12-27; SHA-256 `86898398...`), from `87a64313` (2026-12-13).
The old schema refuses `start.opens` ("Additional properties are not
allowed"); the new one is the first released one that has it. A diff of the
two was read: what else changed (mod stores, `system`'s minimum and
recommended, `handles_discord_presence`, `check.mac_bundle_ids`) is optional
or not used by our file. The tag, and not `main`, because it is what players
run and `main`'s schema changes almost daily. The reason for the line is
DIV-0277.
