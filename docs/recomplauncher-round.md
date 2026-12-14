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
