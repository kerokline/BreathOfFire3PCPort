# RecompLauncher: the release's `recomplauncher.json`

**Status:** DRAFT (2026-12-02; the file is checked against the SDK's JSON
schema; no release carries it yet, and it has not been loaded in
RecompLauncher.)

[RecompLauncher](https://recomplauncher.com) installs games from their
developers' GitHub releases. The port is listed there
([its page](https://recomplauncher.com/game/breathoffire3pcport); the owner
claimed it on 2026-12-02). One file, `recomplauncher.json`, tells the launcher
how to start the game. This note says what ours holds and why. The rules
quoted are from the SDK's one-file reference, `recomplauncher-agent.md` in
[RecompLauncher-SDK](https://github.com/elripalda/RecompLauncher-SDK), read
2026-12-02.

## 1. Where it lives

The launcher reads the file from the top of the release zip, beside the
program. It never reads a GitHub repository. So the file is kept at the
repository's root, and `tools/make_release.py` copies it to the top of every
zip and of the Linux tarball (its `TOP` list). The tarball's one top folder is
allowed: the launcher unwraps a single top folder.

## 2. What it says

| Part | Value | Why |
|---|---|---|
| `start.program` | `bof3x-launcher.exe`, then `bof3x-launcher` | Play opens our own launcher, which does the install from the player's copy (the Sources page) and starts the game. The first name that exists runs: the Windows zip has the first, the Linux tarball the second |
| `inputs` | none | "Leave the inputs out if your recomp finds the game itself." Our launcher asks for the PC folder, the PlayStation disc or the PSP disc, checks it and builds the install ([`install-sources.md`](install-sources.md)) |
| `saves` | `{install}/game/BISLPS*.DAT` | The saves and the quicksaves (`install-sources.md` section 2). The launcher backs them up after each session and syncs them for players who sign in |
| `folders` | `saves`: `{install}/game`; `logs`: `{install}` | The launcher attaches the newest `.log` (`bof3x.log`) to a crash report |
| `actions` | open the save folder; open the log folder | Two buttons on the game's page |
| `exit_codes` | `"3"`: a sentence that names `bof3x.log` | The game's `Fatal` ends with 3; the launcher passes it on (section 4, the wait) |

Already true, so no change was needed:

- **It writes only in its own folder.** `sources.toml`, `cache\`, `game\`,
  `bof3x.ini` and the logs stay in the program's folder (the release
  README), which is `{install}`. An update unpacks over that folder and keeps
  what the game wrote, so the install and the saves survive an update.
- **It does not update itself.** No update check exists in `src/`.
- **No game data in the release.** `make_release.py` already refuses to
  write a zip with game data in it.

## 3. Not done, for the owner

- **All our releases are pre-releases.** The launcher installs the newest
  *full* release and treats pre-releases as betas, which RecompLauncher's
  team opens on request. Until a full release exists, players get nothing,
  unless the beta is opened.
- **Two Windows zips.** The launcher picks a download by the words in its
  name. `bof3x-<tag>-win.zip` (32-bit, the players' default) and
  `bof3x-<tag>-win-x64.zip` (64-bit, for developers) both say Windows, and
  only the second says `x64`, so it may be the one picked. **Measured
  2026-12-08: it is.** The owner's install through RecompLauncher
  0.95.0-beta.1 holds the 64-bit files (`bof3x.exe` is PE32+), and the
  launcher offers no choice of the two. Ways
  out: name the 32-bit zip `-win-x86`, or ask RecompLauncher which rule it
  uses.
- **Easy Setup** (the launcher asks for the player's copy and passes it to
  the game) needs a windowless `--prepare --game <path>` mode in our launcher,
  with `progress` lines, and inputs with checks per release. That is a code
  change of its own. The file works without it: Play opens our launcher.
- **When a session ends: measured 2026-12-08** (the owner's install,
  RecompLauncher 0.95.0-beta.1). Our launcher starts `bof3x.exe` and ends
  with code 0. RecompLauncher then follows the game: its trail says "its
  program closed, but the game runs on from its folder", and play time and
  the save backup last until the game closes (its `lib.rs`: a program that
  closes inside 180 s is a hand-off, and the session lasts while a program
  from the install's folder runs).
- **The launcher waits under RecompLauncher (2026-12-09).** The code
  RecompLauncher reads is the program's it started - our launcher's - not
  the game's. Our launcher ended with 0 as soon as the game ran, so the
  game's `Fatal` (code 3, `src/hook/log.cpp`) and a crash never opened
  RecompLauncher's crash window. Now, with `RECOMPLAUNCHER` set (it sets
  `RECOMPLAUNCHER=1` for every program it starts) or `BOF3X_WAIT` set, the
  launcher stays until the game ends and ends with the game's code
  (`StartWaitsForGame`, `src/launcher/start.cpp`). Its window is closed
  before the game starts, so nothing shows. Measured on the owner's install
  with `BOF3X_WAIT=1`: the launcher stayed while the game ran, and when the
  game was ended with code 1 the launcher ended with 1. Under RecompLauncher
  itself: the owner's check, open.
- **`exit_codes`: `"3"`** (2026-12-09), the game's `Fatal`: the player sees
  our sentence, which names `bof3x.log`, in place of the crash window.
  **`"1": "ok"`**: the game's own `WinMain` returns 1 on a normal close
  (`Engine_Main: Game_WinMain returned 1, the exit code` in the log), and
  with the wait RecompLauncher showed "closed unexpectedly" for the window's
  close box (the owner, 2026-12-09). The game's code is left as it is; the
  manifest says what it means. The launcher's own refusal also ends with 1;
  it has shown its own message by then. A crash keeps RecompLauncher's own
  crash window, whose report carries the log's end. Not seen in
  RecompLauncher yet: no `Fatal` was made there.
- **What a report carries.** The newest `.log` of `{install}`: `bof3x.log`
  after a play, `setup.log` after a build. Both show paths short
  ([`log-paths.md`](log-paths.md)).
- **The badge.** The SDK asks for a "Get it on RecompLauncher" badge near the
  top of the README. Not added; the owner's call.
- **Checking it in the launcher.** Settings > Developers > Developer tools,
  then "Add a build" on an unzipped release folder, shows the file's check.
  Not done here.
