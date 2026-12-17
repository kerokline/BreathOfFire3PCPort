# Paths in the logs

**Status:** DONE in code (2026-12-09) - `os_tests` and `tools/log_paths.py --self-test` pass, `setup.log` and `bof3x.log` read after a real setup from the US disc and a self-test start

The owner's call (2026-12-09): a log holds no account information and no full
address of the player's machine. Code: `src/common/log_paths.h`,
`src/hook/log.cpp`, `tools/log_paths.py`, `tools/player_sources.py`.

## 1. Why

A log leaves the machine. A player attaches it to an issue. RecompLauncher
(read at its `main`, `3f52f31`, 2026-12-08) takes the newest `.log` of the
manifest's `folders.logs` and sends its end two ways: the last 40 lines into
a public issue on our repository that it fills in for the player, and up to
2 MB with a "How did it run?" report that the developer hub shows us.

Before this change both logs held full paths, so the Windows account name
with them (measured on the owner's install, 2026-12-08): `setup.log` in the
`sources:`, `ffmpeg:`, `sources, in order:` and `manifest:` lines;
`bof3x.log` in every `open` line (thousands in a session), in the
`BOF3X_EXEIMAGE`, `DIV-0089 the cache` and `data:` lines and in the input
recorder's.

## 2. The rule

| The folder | The log shows |
|---|---|
| The install's home (the log's own folder) | `{install}` |
| The user's own folder (`USERPROFILE`; `HOME` on Linux and macOS) | `~` |
| The folder a source is in (`setup.log` only) | `{sources}` |

On a Mac (wave M1 of the macOS round, [`macos-round.md`](macos-round.md) "Wave M1 as run") the home is not the
program's folder, and `bof3x-launcher.log`, written in the home there, shows that folder as `{data}`, RecompLauncher's
word for its data folder; `bof3x.log` in the same folder shows it as `{install}`.

The longest folder goes first, so a home inside the user's folder is
`{install}`, not `~\Games\bof3x`. What follows the folder stays as written:
`{install}\cache\base\dat\FIRST.DAT`. A name of a disc image stays
(`{sources}\Breath of Fire III (USA).cue`): which disc is what a log is read
for. `{install}` is RecompLauncher's own word for the same folder.

A match is a whole folder name: either separator, ASCII letters in either
case, and `C:\Games\bof3x-old` is not `C:\Games\bof3x`. A folder at a drive's
root, or one shorter than what would stand for it, is left as it is.

A path that is under none of the three (a save folder on another drive named
by `--game`) is written in full. It holds no account name unless the player
put one there.

## 3. Where it is done

At the two places a line is written, not at each line's caller, so a new
line cannot forget it:

- **`bof3x.log`**: `Log` and `Fatal` in `src/hook/log.cpp` pass each
  formatted line through `ShortenPaths` (`src/common/log_paths.h`), in place
  and with no heap - the crash report's lines go the same way. `Fatal`'s
  message box still shows the full path: that is the player's own screen.
- **`setup.log`**: `cmd_setup` in `tools/player_sources.py` writes through
  `log_paths.ShortLog`, a whole line at a time; `run_setup` adds each
  source's folder as `{sources}`.

The log's first line says what the short form hides and a report may need:

    paths       shown short: {install} is this log's folder (57 bytes, ASCII, in the user's folder), ~ is the user's folder

with `not all ASCII`, `in OneDrive` and `in Program Files` when they are
true.

`BOF3X_LOG_PATHS=full` leaves every path as it is, in both logs: a
developer's run.

## 4. What is not covered

- `sources.toml` holds the sources' full paths. It is a settings file, not a
  log, and nothing sends it.
- A minidump (`bof3x.dmp`) holds module paths and memory. Nothing sends it;
  a player who attaches one sends what it holds.
- The launcher's stderr lines (`StartSay`, `StartDie`) name full paths.
  Outside RecompLauncher they are the player's own terminal. **Corrected
  2026-12-14:** RecompLauncher does capture them: it sends a game's stdout
  and stderr to its own `game-output` file (its `lib.rs` 3914-3920, read for
  the fact), which its crash window can show and a report can send. Not
  changed here. Under RecompLauncher a refusal also writes
  `bof3x-launcher.log` in `{install}` (DIV-0263) with the folders written
  short by the rule of section 2, `{install}` and `~`.
- Text the game itself reads from a file and logs is not a path of ours and
  is not looked at.

## 5. Checks

- `tools/os_host`'s `os_tests` (`TestLogPaths`): both separators, case, a
  longer name, `\\?\`, two paths on a line, POSIX, a folder named outside
  ASCII, rules that do not fit.
- `python tools/log_paths.py --self-test`: the same for the Python side, and
  a line written in parts.
- A setup from the US disc into a scratch home (2026-12-09): `setup.log`
  shows `{sources}\Breath of Fire III (USA).cue`, `~\AppData\...\ffmpeg.EXE`
  and no account name.
- That install started once with the build of this change
  (`BOF3X_SELFTEST_ONLY=1`, `--no-config`; the self-tests passed, exit 0):
  of `bof3x.log`'s 10,549 lines none holds the account name, the home's
  path or a drive letter's path; the image, cache and manifest lines show
  `{install}\cache...`. Not read: the `open` lines of a played session (the
  self-test start opens no game file through `File_Open`); they go through
  the same `Log`.
