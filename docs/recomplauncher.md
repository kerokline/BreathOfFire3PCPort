# RecompLauncher: the release's `recomplauncher.json`

**Status:** DRAFT (2026-12-02; the file is checked against the SDK's JSON
schema; no release carries it yet, and it has not been loaded in
RecompLauncher. 2026-12-12: seven settings rows, section 4, checked against
the schema and not loaded in RecompLauncher.)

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
| `config` | `{install}/bof3x.ini`, format `ini` | The launcher's settings file; RecompLauncher edits its lines (section 4) |
| `settings` | seven rows | The settings a player chooses before the game starts (section 4) |
| `folders` | `saves`: `{install}/game`; `logs`: `{install}` | The launcher attaches the newest `.log` (`bof3x.log`) to a crash report |
| `actions` | open the save folder; open the log folder | Two buttons on the game's page |
| `exit_codes` | `"3"`: a sentence that names `bof3x.log` | The game's `Fatal` ends with 3; the launcher passes it on (section 3, the wait) |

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

## 4. The settings rows

Added 2026-12-12. The SDK reference was read again that day (sections
"`config`: your settings files" and "`settings`: what the player can
change").

RecompLauncher edits an INI file line by line: it changes the keys a row
names and keeps the comments, the order and every other key. A key in a
section is written `Section/Key`, so `bof3x/api` is `api=` under `[bof3x]`.
Our launcher reads `bof3x.ini` at each start (`ConfigLoad`,
`src/launcher/config.cpp`), so a row needs no code of ours.

**The owner's split (2026-12-12).** RecompLauncher's page gets the settings a
player chooses before the game starts, where each choice is one of a fixed
few values. What a player changes while the game is on the screen (the
SatPixie parameters, the text speed, the cheats, the controls) is for the
settings panel in the game ([`IDEAS.md`](IDEAS.md) I33, "Settings in the
game"). What depends on the install or is a list (the sources, the mods, the
suites, `off=` and `on=`) stays in our launcher's window.

| Group | Row | Choices | Keys |
|---|---|---|---|
| Picture | Graphics API | Direct3D 11, Direct3D 12, Vulkan | `api` |
| Picture | Display | Full screen, Window | `display` |
| Picture | Picture shape | 4:3, 16:9, 16:10, 21:9 | `wide` (0, 1, 3, 2) |
| Picture | Look | Smooth, Sharp, CRT | `filter` and `screen` |
| Picture | Smooth motion | Off, On | `interp` |
| Game | Language | the five disc languages, then Chinese (PC version) | `language` |
| Game | Settings window | Open before the game, Do not open | `show_launcher` |

- **Graphics API** needs no check on RecompLauncher's side: when the computer
  cannot start the API in the file, our launcher sends the default API
  (`ConfigApiPlayed`).
- **Settings window** lets a player who uses these rows start the game with
  no window of ours. With `show_launcher=0` the Sources page's first run and
  the stale-install question still come first (`src/launcher/ui/main.cpp`,
  the comment at its top).
- **Language cannot be grey.** The owner's rule is that a choice the install
  cannot play is shown grey with its reason. A RecompLauncher row is grey
  only by another key's value (`when`), not by what the install holds, so
  all six show on every install. A language the install does not hold: on a
  PC install the game plays the Chinese text; on an install without it our
  launcher stops and names the languages held (`ConfigResolveLanguage`).
- **The Language row shows what is played.** An install without the Chinese
  text starts in the first language it holds, and the launcher writes that
  as a `language=` line: at Play's save, or at a start with no window
  (DIV-0102 as amended 2026-12-12). A PC install writes no line and plays
  the Chinese text, which is the row's `defaults`. A source added later does
  not change the line.
- **Left out for that reason:** the preset (PSP needs a PSP source) and the
  music source.
- **Left out, a different shape:** the key and pad bindings. Their row is one
  line per action; ours is one line per key. [`IDEAS.md`](IDEAS.md) I79 is a
  way to take them, parked.
- **A file RecompLauncher makes.** If a player changes a row before our
  launcher has written `bof3x.ini`, the file holds only those keys. Every
  other key then has its default. `ConfigSeedFromGameCfg` does not run for a
  file that exists, which changes nothing on an install with no `BOF3.CFG`
  yet.

Not done: the rows have not been seen in RecompLauncher. The check is
section 3's "Checking it in the launcher", then: change a row, and read that
only its keys changed in `bof3x.ini`.
