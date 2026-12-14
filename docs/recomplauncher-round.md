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
6. **For L1-f (the file):** no change to `saves` or `config` on Windows
   and Linux. One note for call 7: `saves` is `BISLPS*.DAT`, which takes the
   quicksaves (`BISLPS10`..`1F`) with the saves today, and `BISLPS10.TMP`
   does not match it. If the backup should hold the saves alone, the
   pattern is `BISLPS0?.DAT`.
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
