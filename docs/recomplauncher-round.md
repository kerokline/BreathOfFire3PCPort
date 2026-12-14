# What is left with RecompLauncher: the round outline

**Status:** DRAFT (2026-12-13; staged at the owner's word, **nothing built,
nothing launched**). Every line that names our source was read at `main`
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
