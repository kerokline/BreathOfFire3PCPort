# RecompLauncher: the release's `recomplauncher.json`

**Status:** DRAFT (2026-12-02; the file is checked against the SDK's JSON
schema; no release carries it yet, and it has not been loaded in
RecompLauncher. 2026-12-12: seven settings rows, section 4, checked against
the schema and not loaded in RecompLauncher. 2026-12-14: loaded in the
Developer tab of RecompLauncher 0.95.0-beta.2 on Linux, section 5; the
Windows checks are still open. 2026-12-14, wave L1 of
[`recomplauncher-round.md`](recomplauncher-round.md): `system`,
`retroachievements` and `looks` added, `saves` narrowed to the saves, the
32-bit zip renamed; the file is held to RecompLauncher's own schema in CI;
not loaded in RecompLauncher since. 2026-12-30:
`start.opens` added, and the Settings window row has a key of its own,
DIV-0277; not loaded in RecompLauncher since.)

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
| `start.opens` | `game` | Play goes to the game with no second press ("Straight to Game" on the game's page, one of the four rows of Full Support; RecompLauncher 0.95 Beta 3 reads it, and tests nothing). True because our settings window stays closed under RecompLauncher by default (DIV-0277) |
| `inputs` | one, `game`: a `.cue`, `.iso`, `.chd` (since 2026-12-14, [`install-sources.md`](install-sources.md) 4.3) or `.zip` file, or a folder; `check.ids` the seven disc releases' serials | RecompLauncher's setup screen asks for the copy (Easy Setup). Any one of our sources (the owner's call 3, 2026-12-13); more are added later on our Sources page. The label names `.cue` and `.zip`, or RecompLauncher passes a disc's `.bin` and refuses a `.zip` ([`recomplauncher-round.md`](recomplauncher-round.md) "L0-i as run" and "L2-p as run"). No `dumps`: RecompLauncher would read the `.cue` sheet whole, not the disc |
| `prepare` | `bof3x-launcher --prepare --copy={input:game}`; `done`: `{install}/cache/manifest.toml` | The setup step with no window ([`launcher-settings.md`](launcher-settings.md) 4): it adds the copy to `sources.toml`, says "Already built" for a current install, else builds it with the importer. No `keeps_copy`: a new build reads the copies again |
| `system` | Windows `10`, graphics `d3d11` `10_0`; Linux glibc `2.38`, graphics `vulkan` `1.3` | What a PC needs. RecompLauncher checks the Windows version and the glibc, warns an older PC and still starts the game; it only shows the graphics line. Each value is measured or read ([`recomplauncher-round.md`](recomplauncher-round.md) "L1 as run") |
| `retroachievements` | `true` | The game signs in to RetroAchievements itself, in casual mode (PR #348). The game's page shows a note |
| `saves` | `{install}/game/BISLPS0*.DAT` | The saves only, `BISLPS00.DAT` to `BISLPS0F.DAT` (`install-sources.md` section 2); the quicksaves `BISLPS1*.DAT` are not backed up (the owner, 2026-12-14). RecompLauncher matches `*` alone, so `BISLPS0?.DAT` would match nothing. The launcher backs them up after each session and syncs them for players who sign in |
| `config` | `{install}/bof3x.ini`, format `ini` | The launcher's settings file; RecompLauncher edits its lines (section 4) |
| `settings` | seven rows | The settings a player chooses before the game starts (section 4) |
| `folders` | `saves`: `{install}/game`; `logs`: `{install}` | The launcher attaches the newest `.log` (`bof3x.log`; after a refusal of our launcher under RecompLauncher, `bof3x-launcher.log`, DIV-0263) to a crash report |
| `actions` | open the save folder; open the log folder | Two buttons on the game's page |
| `looks` | `allowed: false`, with a reason that names the Look row | RecompLauncher's Looks (ReShade on Windows, vkBasalt on Linux) are off for the game: it has its own filters, and no one has tried a shader filter with it. The reason shows to the player |
| `exit_codes` | `"1"`: ok; `"3"`: a sentence that names `bof3x.log`; `"20"` to `"25"`: the setup step's ends; `"30"`: a refusal of the launcher, a sentence that names `bof3x-launcher.log`; `"31"`: the language chosen is not in this install | The game's `Fatal` ends with 3; the launcher passes it on (section 3, the wait). The setup step's codes are said there too, but RecompLauncher shows a failed setup step as "Its setup step stopped with code N." and the step's last lines, which carry the same sentence. 30 and 31 are the launcher's own (DIV-0263): under RecompLauncher a refusal of its start writes `bof3x-launcher.log` in `{install}` and ends with 31 for a `language=` the install does not hold, else 30; before, it ended with 1, which is "ok", and the player saw nothing ([`recomplauncher-round.md`](recomplauncher-round.md) "The silent refusal, as fixed") |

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
- **Two Windows zips.** Until `v0.4.0-beta.4`: `bof3x-<tag>-win.zip`
  (32-bit, then the default) and `bof3x-<tag>-win-x64.zip` (64-bit). The
  owner's install through RecompLauncher 0.95.0-beta.1 held the 64-bit
  files (measured 2026-12-08: `bof3x.exe` is PE32+). The cause is the store's
  pattern for our Windows build, `bof3x-*-win-x64.zip`, not the words in
  the names ([`recomplauncher-round.md`](recomplauncher-round.md) "L0-n as
  run"). **Since 2026-12-14 (wave L1, the owner's call 2):** the 64-bit zip
  is the players' default everywhere and keeps its name, so the pattern
  still matches it; the 32-bit zip is `bof3x-<tag>-win-x86.zip`, for
  compatibility and for developers.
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
  itself: seen on Linux on 2026-12-14 (section 5); on Windows, open.
- **`exit_codes`: `"3"`** (2026-12-09), the game's `Fatal`: the player sees
  our sentence, which names `bof3x.log`. It shows at the top of
  RecompLauncher's "Closed Unexpectedly" window, not in place of it
  (seen on Linux, section 5.5).
  **`"1": "ok"`**: the game's own `WinMain` returns 1 on a normal close
  (`Engine_Main: Game_WinMain returned 1, the exit code` in the log), and
  with the wait RecompLauncher showed "closed unexpectedly" for the window's
  close box (the owner, 2026-12-09). The game's code is left as it is; the
  manifest says what it means. The launcher's own refusal also ends with 1;
  it has shown its own message by then. A crash keeps RecompLauncher's own
  crash window, whose report carries the log's end. A `Fatal` made on
  purpose under RecompLauncher on Linux showed our sentence (section 5).
- **What a report carries.** The newest `.log` of `{install}`: `bof3x.log`
  after a play, `setup.log` after a build. Both show paths short
  ([`log-paths.md`](log-paths.md)).
- **The badge.** The SDK asks for a "Get it on RecompLauncher" badge near the
  top of the README. Added under the README's title on 2026-12-14 (wave L1,
  call 11, in a commit of its own so that it can be dropped).
- **Checking it in the launcher.** Settings > Developers > Developer tools,
  then "Add a build" on an unzipped release folder, shows the file's check.
  Done on Linux on 2026-12-14 (section 5).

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
| Game | Settings window | Open before the game, Do not open (the default) | `recomplauncher_window` |

- **Graphics API** needs no check on RecompLauncher's side: when the computer
  cannot start the API in the file, our launcher sends the default API
  (`ConfigApiPlayed`).
- **Settings window** lets a player who uses these rows start the game with
  no window of ours, the default since 2026-12-30 (DIV-0277). Until then the
  row's key was `show_launcher`, open by default; that line is now read only
  at a start outside RecompLauncher. The Sources page's first run and the
  stale-install question still come first (`src/launcher/ui/main.cpp`, the
  comment at its top).
- **Language cannot be gray.** The owner's rule is that a choice the install
  cannot play is shown gray with its reason. A RecompLauncher row is gray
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

Seen in RecompLauncher on Linux on 2026-12-14: each row changes only its
own keys in `bof3x.ini`, and RecompLauncher writes the whole file again with
LF line ends (section 5). On Windows: not seen.

## 5. The Developer tab, as run (L0-d, 2026-12-14)

Unit L0-d of [`recomplauncher-round.md`](recomplauncher-round.md), lane
`rl-l0-tab`. Everything here was measured on Linux. Nothing was run on
Windows.

**The machine.** The Bazzite userspace in the WSL (`~/bazzite-sbx`,
`CLAUDE.local.md` "WSL Ubuntu") with RecompLauncher 0.95.0-beta.2, which is
its newest release (`gh release list --repo elripalda/RecompLauncher`,
2026-12-14). Test control was on. Every step was a `tc.py` call or a
`snap.sh` read; nothing was clicked by hand. The picture is llvmpipe (no
GPU). The scratch folder is `~/bazzite-sbx/work/l0tab`. The install that
was in the sandbox was not changed.

**The build.** `bof3x-v0.4.0-beta.4-linux-x86_64.tar.gz` from the release
(`sha256 15c907e6...`, the same digest RecompLauncher's `library.json`
holds for its own install), unpacked to `work/l0tab/dtab`. Its
`recomplauncher.json` is `main`'s file but for the line ends
(`diff --strip-trailing-cr`: no difference).

### 5.1 Reaching the tab

- **Settings shows no Developers section at first.** The window's
  `app.js` has the rule: "Developer tools are for verified developers (and
  anyone who already has a local build here)". A verified developer is a
  signed-in account. An agent does not sign in.
- **The way in that was used:** test control's `launcher_command` with
  `dev_add` and the folder's path. That is the command the window's "Add a
  build" button calls (`devAdd` in `app.js`). It answered with the local
  build `local-breath-of-fire-iii-pc-port`. After a reload, Settings showed
  "Developers" with a "Developer tools" switch, which was then turned on.
- **For the owner:** sign in with the verified developer account first.
  RecompLauncher's guide ("Checking your file") does not say this.
- **The folder picker on Linux is RecompLauncher's own** (`pickFile` in
  `app.js`: the system's picker is used on Windows and in a Flatpak). It
  has a "Filter, or paste a path" box, so test control can drive it.

### 5.2 The file's check

`dev_check` on the unzipped folder, and the Developer tab's text:

| Line | Level |
|---|---|
| "Works, with 2 things worth a look." | summary |
| Setup: "Plays as It Is. It doesn't ask the player for anything." | - |
| What it can do: "Launcher Settings", "Says Where It Saves" | - |
| `Format 1`; `Play starts bof3x-launcher`; `No "game": your recomp finds the game itself` | ok |
| `Saves: .../game/BISLPS*.DAT isn't there yet` | warn |
| `Settings file "main" isn't there yet: .../bof3x.ini` | warn |
| One line per row, with the choice the row shows: `Graphics API: Direct3D 11` ... `Settings window: Open before the game` | ok |

- **No red line.** The two warnings are a fresh folder's: with the
  install's `game/` and `bof3x.ini` in place, both lines were ok, though no
  save file existed yet.
- "Runs On" says Linux: the tarball has no `.exe`.
- The Overview's "Launcher Support" box says "2 of 5": Game Settings and
  Cloud Saves are lit; Easy Setup, Verified Copies and Handheld Rating are
  not.
- The line `No "game": your recomp finds the game itself` also shows for a
  file that has an input named `game` (seen in L0-i's test files). It
  speaks of the old top-level `game` field only.

### 5.3 The seven rows

RecompLauncher shows our labels in title case: "Full Screen", "Chinese (PC
Version)", "Settings Window", "Open Before the Game", "Do Not Open". The
file's own text is in sentence case and was not changed.

**With no `bof3x.ini`.** One press of Display's "Window" made a file of 25
bytes, two lines: `[bof3x]` and `display=windowed`. That is section 4's "A
file RecompLauncher makes".

**With the install's `bof3x.ini`** (180 lines, written by our launcher with
CRLF line ends). Each press, then `diff` with the file before the press:

| Press | The lines that changed |
|---|---|
| Look: CRT | `filter=linear` to `point`, `screen=clean` to `satpixie` |
| Graphics API: Vulkan | `api=d3d11` to `vulkan` |
| Display: Window | `display=fullscreen` to `windowed` |
| Picture shape: 16:10 | `wide=0` to `3` |
| Smooth motion: On | `interp=0` to `1` |
| Settings window: Open Before the Game | `show_launcher=0` to `1` |
| Look: Sharp (from CRT) | `screen=satpixie` to `clean` (`filter` was `point` already) |
| Look: Smooth (from Sharp) | `filter=point` to `linear` |
| Language: Japanese (the row is a list) | `language=en-US` to `ja-JP` |

Each row was then put back. At the end, `diff --strip-trailing-cr` with the
file from before the first press showed no difference. So **each row
changes only its own keys.**

- **Every line ending changes at the first press.** Before it, `file` said
  "ASCII text, with CRLF line terminators"; after it, "ASCII text". A plain
  byte diff then shows all 180 lines; strip the CR to compare. Our launcher
  read the LF file without a problem (the session below started with
  `language en-US` from it). Whether RecompLauncher keeps CRLF on Windows is
  not seen.
- **The page can show old values.** After the file was replaced under it,
  the Game Settings page kept its old choices until a check ran (`Check
  Again`, or `dev_check`).

### 5.4 The wait, under a real session

The folder was made a built install: the sandbox install's `cache/`,
`game/`, `sources.toml` (a US PlayStation disc) and `bof3x.ini`
(`show_launcher=0`) were copied in. Play, then `ps`:

```
1565 ... /work/l0tab/dtab/bof3x-launcher
1598 ... /work/l0tab/dtab/bof3x          (parent 1565)
```

- **The launcher waited.** It was alive while the game ran (19 s and 81 s
  after Play). The game's environment had `RECOMPLAUNCHER=1`,
  `RECOMPLAUNCHER_VERSION`, `RECOMPLAUNCHER_MODE=desktop`,
  `RECOMPLAUNCHER_PAD=xbox` and `RECOMPLAUNCHER_DATA={install}/recompdata`,
  and not the test-control token.
- **A normal close.** The game window got `WM_DELETE_WINDOW`, which is what
  a window's close box sends (a small `ctypes` script in the sandbox; the
  window is X11). The log said `Engine_Main: Game_WinMain returned 1, the
  exit code`, and both processes ended. RecompLauncher's event:
  `"state":"stopped","code":0,"said":null`, 92 s of play, no window.
- **The same close with `"1"` taken out of `exit_codes`** (in the test
  folder's copy of the file only): the event said `"code":1`, and
  RecompLauncher opened "Breath of Fire III PC Port Closed Unexpectedly".
  So **our launcher passes the game's 1 through, and `"1": "ok"` is what
  keeps a normal close from showing as a crash.**
- **RecompLauncher makes `{install}/recompdata`** at Play: an empty folder,
  made at the second of Play (`ls --time-style`). It was also made in every
  L0-i test folder. This is for L0-w's census.

### 5.5 Code 3, a `Fatal` made on purpose

`off=l0tab_not_a_code_name` in `bof3x.ini`, then Play.

- `bof3x.log` ended with `FATAL: BOF3X_OFF names "l0tab_not_a_code_name",
  which is not a code name. ...`, and the game opened its own message box.
  On this machine that was a `zenity` question. It was ended twice without
  an answer, and a second `zenity` came, then an X11 box named `bof3x`,
  which got `WM_DELETE_WINDOW`. A player presses OK; what one OK does on
  Linux was not seen.
- Then the event said `"code":3` with `said` our sentence, and
  RecompLauncher showed **"Breath of Fire III PC Port Closed
  Unexpectedly"**. Under the heading: "What This Code Means" and our
  sentence; "The game's last error" and the `FATAL:` line; "From
  .../bof3x.log" and the log's end; the buttons Copy Details, Open Its
  Folder, Troubleshoot and Report on GitHub.
- So our sentence shows **inside** RecompLauncher's crash window, at its
  top, with the `FATAL:` line under it. It does not replace the window.
- `off=` was put back after (`diff --strip-trailing-cr`: no difference).

### 5.6 The bindings row ([`IDEAS.md`](IDEAS.md) I79's first step)

A test folder `work/l0tab/bind`: a stand-in program, a small `bind.ini`,
and one `bindings` row of four actions (`bof3x/key.up`, `bof3x/key.right`,
and `bof3x/key.cross` and `bof3x/key.select` with `"pad": true`). The check
said `Keyboard: 4 actions (key bindings)`. Keys were pressed with
`ui_key` (it sends the key's `code`, as a keyboard does) and pad buttons
with `controller_press`.

| What was done | What `bind.ini` got |
|---|---|
| Numpad 9 on Up | `key.up=Up\|Numpad 9` |
| Numpad 9 on Right as well | `key.right=Right\|Numpad 9`; Up keeps it |
| Right Shift on Select | `key.select=Shift` |
| Left Shift on Up | `key.up=Up\|Shift` |
| Numpad Enter on Right | `key.right=Right\|Return` |
| Numpad + on Right | `key.right=Right\|NumpadAdd` |
| Escape on Up | nothing: Escape stops the wait for a key |
| The pad's A on Cross (an Xbox pad) | `key.cross=X\|A` |
| The pad's View on Select (`kind` PlayStation) | `key.select=Shift\|Share` |
| Enter on Up, with `key.cross=Enter` in the file | `key.up=Up\|Enter` (the file's name is kept) |
| Reset to Default | every action back to its `defaults` |

- **One key on two actions is allowed.** Both lines keep it, and the page
  says "Also used by Right" and "Also used by Up". Nothing is moved. The
  window's code says the same: "Which other actions a key is on too: said,
  not changed".
- **The numpad digits are written `Numpad 1` .. `Numpad 9`**, with a
  space. Numpad Enter is `Return`, as the main Enter. The other numpad keys
  are written as the browser's key code (`NumpadAdd`).
- **The two Shift keys are both `Shift`.** By the window's key table the
  two Ctrl keys and the two Alt keys are one name each too (read, not
  pressed).
- **Escape cannot be put on an action** from the page. Our default table
  has `key.Esc=cross`.
- **A name RecompLauncher does not know stays as written** (the chip showed
  `RShift`), and a name the file already uses for a key it knows is kept
  (`Enter`, not `Return`).
- **The pad's names depend on the pad.** An Xbox pad writes `A`, `B`, `X`,
  `Y`, `LB`, `RB`, `LT`, `RT`, `LS`, `RS`, `Back`, `Start`; a PlayStation
  pad writes `Cross`, `Circle`, `Square`, `Triangle`, `L1` .. `R3`,
  `Share`, `Options`; the D-pad is `D-Pad Up` and so on (the window's table
  `PAD_NAMES`). So one button has two names, by the pad the player holds.
  The pad's names go in the same line as the keys.

For I79 this means: our numpad diagonals fit (one key on two actions), if
the reconcile reads `Numpad 9` as our `Numpad9`. `LShift` against `RShift`
and `Esc` cannot be said on their page; the reconcile must keep those keys
as ours. A pad's name must be read as either set and mapped to our
positional names (`south` is `A` or `Cross`).

### 5.7 Not done here

- **On Windows, for the owner's desktop:** the check and the rows (does
  RecompLauncher keep CRLF there?), the wait and codes 1 and 3, which zip a
  fresh install takes, and the ReShade looks on each API (seam 9, call 10).
- **The looks on Linux:** the "Shaders" tab of 0.95.0-beta.2 on Linux says
  "On Linux, shaders run on vkBasalt, from your distro's packages". Seam 9
  is then not Windows-only. Not tried: the lane's brief kept looks out.
- The settings window path (`show_launcher=1`) under RecompLauncher, and
  RecompLauncher reading the file again after the game closes.
- What one OK in the game's `Fatal` box does on Linux (5.5).
