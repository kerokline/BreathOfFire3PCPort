# Launcher settings — the dialog, `bof3x.ini`, and what `START.EXE` actually is

**Status:** STABLE (built and verified 2026-09-20; extended through 2026-09-24 -
the Look box's CRT entries, snap, widescreen, cheats, controls and the pad;
2026-10-10 the Music and Cache folder boxes and the PSP extras, verified by
`tools/launcher_host/`, §3.1. §6 is the record of 2026-09-20's verification,
not re-run since. **2026-10-12: the PSP extras boxes are replaced by three
suites** - graphics, audio, data, each the PlayStation's or the PSP's -
[`launcher-suites.md`](launcher-suites.md), DIV-0107; §3.1's PSP extras item
is the record of what they replaced. **2026-10-15: the dialog is a window
with a title page and Configure's tabs** - section 2a, from the owner's
mock-ups)

> **2026-11-20: the window described here is the drawn launcher's now.**
> Since stage P6 of [`launcher-portable.md`](launcher-portable.md) (its
> section 14; the owner: "no need to keep both") `bof3x-launcher` is the
> drawn launcher on Windows and Linux - Dear ImGui on SDL3, the code in
> `src/launcher/ui/` (`main.cpp` the start and the command line,
> `frame.cpp` the title page and the tabs, `page_*.cpp` the pages) - and the
> Win32 dialogs (`config_dialog.cpp`, `sources_dialog.cpp`,
> `save_dialog.cpp`, `music_player.cpp`, the templates of `launcher.rc`) are
> gone. The pages, their texts and what they write to `bof3x.ini` are the
> same (proven page by page, sections 10 to 13 there). History in this
> document: section 2 (why a Win32 dialog resource) and section 2a's
> layout in dialog units, its control ids and its Win32 calls; section 6.
> Still true: sections 1, 3 and 5, the file format, and section 4's command
> line, which the drawn launcher takes as it was (`--config`, `--no-config`,
> `--game`, `--host`, `--`), with `--set` and `--list` added.

`bof3x-launcher` now opens a settings dialog before it starts the game. This
document says what the shipped `START.EXE` / `SETUP.EXE` are (neither is a
settings program), why the dialog is a bare Win32 resource, where each setting
goes, and which settings could not be offered yet.

## 1. What ships on the disc, and why none of it is reusable

Measured 2026-09-20: own PE section/import/string parse of `START.EXE`, string
sweep of `BOF3.exe`, file timestamps.

**`START.EXE` (360 KB, 2001-04-18) is the CD autorun shell, not a configurator.**
Its imports are `KERNEL32` / `USER32` / `GDI32` / `ADVAPI32` only — no
DirectDraw, no DirectSound, nothing of the game's stack. It paints a `MENUBMP`
bitmap resource and `DrawTextA`s five items in 宋体, resolving the install
through the registry:

| Menu item | What it runs |
|---|---|
| 进行龙战士Ⅲ (Play) | `RegQueryValueExA` on `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\BOF3.EXE`, value `Path` → `SetCurrentDirectoryA` → `WinExec "<path>\BOF3.EXE"` |
| 安装龙战士Ⅲ (Install) | `WinExec "SETUP.EXE"` |
| 移除龙战士Ⅲ (Uninstall) | `UNINST -f"%s\UNINST.ISU"` |
| 安装DirectX7 | `Directx7\dxsetup.exe` |
| 结束 (Exit) | quit |

The two entries the owner sees greyed out are Install and Uninstall: both need
things a copied-off-disc install does not have. **It never reads or writes
`BOF3.CFG`**, and nothing in the game refers to it.

**`SETUP.EXE` and friends are InstallShield 5.** `SETUP.EXE` (1997-10-22),
`Setup.Ins`, `_INST32I.EX_`, `_ISDEL.EXE`, `_SETUP.DLL`, `lang.dat`, `os.dat`,
`setup.lid`, `DATA.TAG`, `layout.bin`, `*.cab` are that kit's standard files.
`SETUP.INI` is InstallShield's own (`AppName`, `FreeDiskSpace=470`,
`EnableLangDlg=Y`); `setup.lid` is its language picker (`0804`, zh-CN). None of
it is read by the game.

**`BOF3.exe` names exactly one configuration file in its entire string table:
`BOF3.CFG`** — the two-line file `Cfg_Load` `0x4FD030` reads
([`windowed-mode.md`](windowed-mode.md)). So there is no existing settings path
to extend, and the installer's files are not one.

Consequence for the project: our launcher replaces `START.EXE`'s role entirely.
The player's copy is left alone (`CLAUDE.md` rule 1); it is simply not used.

## 2. Why a Win32 dialog resource and not a toolkit

> **2026-11-20: history.** This section is the reasoning of 2026-09-20 and
> what was built on it. The Win32 dialog resource is gone since stage P6 of
> [`launcher-portable.md`](launcher-portable.md); its section 4 (way E) says
> why a drawn window replaced it, and section 14 what replaced what. The
> two launchers stay: `bof3x-launcher.exe` (the drawn one) holds no code
> that writes into another process, and `bof3x-launcher-dev.exe`
> (`src/launcher/launcher.cpp`, Win32 and 32-bit, with no window now)
> starts the hosted build and a moved image, to which the player's
> launcher hands such a run.

The dialog is a `DIALOGEX` in [`src/launcher/launcher.rc`](../src/launcher/launcher.rc),
shown with `DialogBoxParamW`, plus a manifest asking for Common Controls 6 and
DPI awareness. Nothing is vendored; until 2026-09-24 nothing was linked but
`comctl32`, and since then SDL3 is built static into it as into the DLL
([`THIRD_PARTY.md`](THIRD_PARTY.md) §2) - the Controls dialog's capture reads
the pad through the same code the game does (`src/input/pad_sdl.cpp`), and
the dialogs take the pad as navigation. Still one 32-bit executable with no
DLL beside it; 9 MB where it was 1.

**Since 2026-11-19 this choice is being replaced** (the owner's call: one launcher for Windows and Linux,
drawn by Dear ImGui on SDL3; [`launcher-portable.md`](launcher-portable.md), whose section 4 says what changed
since the paragraph below, and whose section 9 is the first stage as built). The Win32 dialogs stay the
player's launcher until that document's stage P6.

Considered and rejected: **Dear ImGui** (MIT, so vendorable — but it needs its
own window and render backend, and looks non-native); **Qt / wxWidgets** (LGPL
and a large redistributable — friction on the commercial path,
[`LICENSING.md`](LICENSING.md) §4, for no gain on a twelve-control panel -
twelve when this was written; since 2026-09-23/24 the main dialog opens four
more, SatPixie's Options, Cheats, Controls and its Bind capture, all
`DIALOGEX` resources in the same `launcher.rc`, and the reasoning holds);
**WPF / WinUI** (a .NET runtime dependency); **WebView2** (an Edge runtime
dependency). A dialog resource is what a 2001-era game launcher would have
used, and here it is also the choice that vendors nothing (`CLAUDE.md` rule 5).

**Two launchers (2026-10-15).** Windows Defender quarantined the launcher as
`Behavior:Win32/DefenseEvasion.A!ml` when started from Explorer, the day it
became a windowed program. A windowed program that can write into another
process (the hosted build's DLL injection: `VirtualAllocEx`,
`WriteProcessMemory`, `CreateRemoteThread`) is what such models flag. So the
build makes two from the same sources (`CMakeLists.txt` `bof3x_add_launcher`):
**`bof3x-launcher.exe`**, the player's, without that code - its imports hold
none of those functions - and **`bof3x-launcher-dev.exe`** (`BOF3X_HOSTED=1`),
with it. Given `--host bof3` or a hosted-only switch (`BOF3X_ORIGINAL`,
`BOF3X_SHADOW`, `BOF3X_CALLTRACE`, `BOF3X_MP3=original`), the player's launcher
starts the developer's beside it with the same arguments, environment and
redirected output, and ends with its exit code (`ForwardToDevLauncher`), so
every documented harness command keeps its meaning; without one beside it -
a release ships only the player's - it stops with that sentence. Checked: a
hosted self-test (`BOF3X_SHADOW=EffectKind5B_Fade`) through the player's
launcher, output to a file and to a pipe - the developer launcher's lines,
exit 0; with no developer launcher, the refusal and exit 1;
`dialog_test.py` on the player's, its 27 checks.

## 2a. The window: a title page and Configure (2026-10-15)

> **2026-11-20:** the faces, tabs, pages and words below are the drawn
> launcher's now (`src/launcher/ui/frame.cpp` and `page_*.cpp`, stage P6 of
> [`launcher-portable.md`](launcher-portable.md)). The dialog units,
> `IDD_`/`IDC_` names, `launcher.rc` and the Win32 calls named here are
> history: those files are gone. The drawn banner's font is TeX Gyre
> Pagella, not Palatino Linotype ([`THIRD_PARTY.md`](THIRD_PARTY.md) 7).

From the owner's two mock-ups. One `DIALOGEX` (`IDD_CONFIG`) with two faces:

- **The title page**: the party on the dune
  ([`images/launcherBackground.png`](images/launcherBackground.png), built
  into the exe as `IDR_BACKGROUND`, a screenshot on the terms of
  [`LICENSING.md`](LICENSING.md) section 3) with the banner in its top black
  band and **Play / Configure / Jukebox / Exit** in its bottom one. The banner
  is our own lettering after the North American logo's arrangement - BREATH,
  a small OF, FIRE, a taller III - in Palatino Linotype, which every Windows
  install has (the owner's choice over Georgia and the other stock serifs; a
  bundled font was offered and not taken). Not the logo's art.
- **Configure**: the same banner over six push-like tabs - Settings,
  Controls, Music, Game Options, Mods, Data - and Back. Each tab is one or
  two child dialogs (`IDD_PAGE_*`, `kSubPages` in `config_dialog.cpp`); a tab
  with two shows a sub-tab button for each. Settings holds what the old
  dialog's Settings group did, plus "Show this window every time"; Controls
  is the old Controls dialog's grid, inline, as "Directions and buttons" and
  "Shoulders, Start and Select", and since 2026-11-18 a third sub-page,
  "Function keys" ([`controls.md`](controls.md) §7); Music the song source; Game Options the
  three suites ([`launcher-suites.md`](launcher-suites.md)) as "Graphics and
  audio" and "Data", and the old Cheats dialog as "Cheats" (since
  2026-11-12 a fourth sub-tab, "Solo character", `IDD_PAGE_SOLO`: section 3's
  row; since 2026-12-12, the owner's call, the SDL launcher shows the two
  suite pages as one, "Release Differences", and names the solo character's
  sub-tab "Game Modes", where later modes go; on the one page a reason that
  each grey group has is said once under the note, and a group with a grey
  side shows no line for its items; under each group one line says what
  the PSP version changes (`list` in `recipes/suites.toml`, the owner's
  words), in place of a line for each item; since 2026-12-31 a
  second group there, "PlayStation tricks", has Angel Tower Skip, Enabled or
  Disabled: the code name `AngelTowerSkip` in `off=`, on by default, DIV-0278; the Achievements page's
  Account... button is "Configure...", and its screen has the account and
  the notices' list); Data the cache
  folder and Sources.... **Mods** lists the player's mods - each a `.zip`
  of data files, added with Add zip..., checked, unpacked and built by
  `tools/mods.py` as the Sources page runs the importer, greyed with the
  reason when the install cannot play it - and Remove; the first kind is the
  reading row, chosen on Settings in **Row above the text** under Language
  (`ruby=`, one more layer in `BOF3X_OPT`). [`mods.md`](mods.md), the
  reading-row round, 2026-10-22. The tab was kept for side-loaded files
  from 2026-10-15 (the owner; [`IDEAS.md`](IDEAS.md) I33, "mods as cache
  layers"), and its sentence still says those come later. (The suites sat
  under Mods for an hour first; the owner moved them, since they choose
  between releases rather than load a player's files.) Since 2026-10-22
  the Mods tab has a **sub-row of two buttons, Data and Extras** (the
  owner: "a sub-row of buttons under the mods head button ... just to
  reserve that slot on the top row"), made as the other tabs' sub-tabs are
  (`kSubPages`, `IDC_SUB0` + place); the tab opens on Data and comes back
  on the one it was left on. **Data** is the Mods page above; **Extras**
  (`IDD_PAGE_EXTRA`) is the home for the launcher's extras, today four
  toggles: "Show Row above the text on Settings (the second script: furigana
  or another language)" (`IDC_EXTRA_RUBY`, `ruby_ui=`), with a sentence
  saying what the row is and that adding a reading-row mod turns it on; and
  "Faster text" (`IDC_EXTRA_TEXTSPEED`, `text_speed=` -> `BOF3X_TEXT_SPEED`,
  DIV-0158, 2026-10-22): Msg Speed's Med. at Fast's pace and Fast a page at
  once, off by default (the page grew from 64 to 100 units for it); and
  "Show the name of a skill that you can learn in blue"
  (`IDC_EXTRA_LEARNBLUE`, `unlearned_blue=` -> `BOF3X_UNLEARNED_BLUE`,
  DIV-0179, 2026-10-24), off by default (the page grew to 132 units); and
  "Add a faerie village entrance on the desert map, near Caer Xhan"
  (`IDC_EXTRA_FAERIE`, `desert_faerie=` -> `BOF3X_DESERT_FAERIE`,
  DIV-0204, 2026-11-05), off by default (on Page 2 since 2026-12-16, in a
  group of its own under New Game's, the owner's call; in Game Options, Cheats,
  Faerie village since 2026-12-22, the owner's call, the ini line as it was); and
  "Auto text is on when the game starts" with a list, its speed - Slow,
  Medium, Fast (`auto_text=off|slow|medium|fast` -> `BOF3X_AUTO_TEXT`, and
  `auto_text_speed=slow|medium|fast` -> `BOF3X_AUTO_TEXT_SPEED`, the speed F2
  turns it on at while `auto_text=off`; DIV-0265, 2026-12-16), off by default,
  Medium. The
  Row toggle shows or hides Settings' **Row above the text** box and its label
  at once; off by default, so a player without a reading-row mod never sees
  the box. It is display only: hidden, `ruby=` is kept as it is (an
  existing value is not cleared) and given to the game as before. An add of
  a reading-row mod on Data that succeeds (`mods.py add` said ok, built or
  not) turns it on and shows the box straight away (`kMsgModsReadingRowAdded`);
  a remove leaves it as it is. At start an ini without a `ruby_ui=` line
  (older than the toggle) comes up on when `<home>\mods.toml` lists a
  reading-row mod (`ConfigRubyUiDefault`); a `ruby_ui=` the ini names is
  left as it is. The Data page was made 12 dialog units shorter (176, as
  Controls' second page) to fit under the sub-row in 640 x 480. Hidden, the
  box gives its row back: every Settings control below it moves up by the
  row (16 dialog units) and the page's group box shortens by as much; shown,
  they move back down (the owner, 2026-10-22: "gives slightly more space";
  `RubyUiShow`, checked in `dialog_test.py` by the Look box's top). The SatPixie options, the capture,
  the Jukebox and the Sources page are still their own dialogs. **Since
  2026-11-10 the Mods tab's sub-row has a third button, Save Editor...**
  (`IDC_SAVEEDITOR`, a push button placed after the sub-tabs by `ShowPage`,
  shown on the Mods tab only): it opens the save editor, a dialog of its own
  (`IDD_SAVEEDIT`, DIV-0211, [`save-editor.md`](save-editor.md)). Since
  2026-10-28 (the ledger-fields round's stage D) **Settings has two
  sub-pages, Settings and Preset**: the Preset page holds the preset's box
  and the list of what it changes (section 3.3), which does not fit beside
  the settings; the Settings page was made 14 dialog units shorter (176) to
  fit under the sub-row, and gained one line at its foot that says why a
  setting is grey. Control ids
  are unique across the pages, so the code finds any of them through the
  window (`Item`, `config_dialog.cpp`), and the pages forward what their
  controls say to it.

**Size.** The picture's 640 x 480 times the display's scale (the owner,
2026-10-15): 640 x 480 at 100 %, 1280 x 960 at 200 %. Drawn without
smoothing at a whole scale and smoothed at a fractional one (125 %, 150 %),
where unsmoothed pixels would come out uneven. The pages are dialog units,
which Windows scales by the same factor, so they are laid out to fit 640 x
480 at any scale - the reason Controls and Game Options have sub-pages; a
page that did not fit would make the window larger (the picture centred)
and say so on stderr. The first build sized the window to the largest whole
multiple the monitor holds (1280 x 960 on a 1080p monitor at 100 %); the
owner asked for it to start at 640 x 480 instead.

**What is saved.** Play applies every page and saves, as before. **Back**
(or Escape, or the pad's circle) applies the pages and returns to the title
page; an Exit from there saves what they said and starts nothing
(`kDialogSave`). Exit or the close box without a Back saves nothing. The
Controls and Game Options pages are read back only once touched, so an
untouched window still writes the bindings and cheats as they were read (an
ini holding a multiplier over the cap of 10 is shown as 10 and kept as
written). Start, and Enter, still mean Play from either face. One
exception since 2026-10-22: a reading-row mod added on Mods turns Extras'
toggle on in what is saved too, so after an add the close box saves the
settings as last applied plus `ruby_ui=1` (`kDialogSave`) - the mod is on
disk already, and the box it is chosen in should not vanish with an
unsaved window.

Checked 2026-10-15, no game run, at 100 % only (this machine's scale; 200 %
is the arithmetic, not yet seen): every tab and sub-tab captured by a scratch
script (PrintWindow, as `tools/launcher_host/capture_page.py` does), each
page inside the 640 x 480 window, the Data suite's reason no longer cut off.
`dialog_test.py` finds controls through the pages now, and reads a member
line as shown from its own `WS_VISIBLE` (its page may be hidden); 27 checks
pass, the same 27 as the launcher from before this change, and both stop at
its PSX-only cache step on the disc-only refusal (DIV-0102) before the
window opens - not the window's doing. Back then Exit wrote `wide=2`; the
close box after the same change left the ini byte for byte.

## 3. Three destinations, because there are three mechanisms

| Setting | Where it goes | Mechanism |
|---|---|---|
| Language: "Chinese (PC script)", then every overlay language whose `DAT\<tag>.*` files exist - `en-US`, `en-150`, `fr-FR`, `de-DE`, `ja-JP` in that order (BCP 47 tags since 2026-10-08, `fixtures.toml`'s per build; the bare `en`, `fr`, `de`, `ja` from 2026-09-27 before, English only before that) | `BOF3X_LANG=<tag>` in the child's environment; `language=<tag>` in the ini | ours — DIV-0005, DIV-0054, DIV-0056, [`dialogue-localisation.md`](dialogue-localisation.md) |
| Look (was "Texture filter"): Smooth, Sharp, SatPixie - three entries (`config_dialog.cpp`; four until 2026-09-27, when our own CRT look, DIV-0037, was withdrawn) | `BOF3X_FILTER=point` for Sharp and SatPixie; `screen=` in the ini (`screen=crt` from an older ini reads as `satpixie`) | ours — DIV-0012 |
| Display (fullscreen/windowed) | line 1 of `<game>\BOF3.CFG` | **the original's own input**, `Cfg_Load` `0x4FD030` |
| Renderer (no box since 2026-10-24, issue 124; `renderer=` in the ini is kept and written as read) | line 2 of `BOF3.CFG` | the original's, same reader |
| Look: SatPixie, and its Options... dialog (2026-09-23) | `BOF3X_PRESENT=satpixie`, `BOF3X_SATPIXIE=name=value,...` | ours — DIV-0043; `crt-look.md` §5 |
| Snap (2026-09-23) | `BOF3X_SNAP=0` when off | ours — DIV-0042 (on by default; off by default in the Android app, 2026-12-25): whole multiples, or the picture fitted to the window's height; the window is resized instead of sized here |
| Widescreen (2026-09-23) | `BOF3X_WIDE=1` when on | ours — DIV-0041 |
| Smooth motion: 60 frames each second (experimental) (2026-11-14; `interp=` in the ini, off by default) | `BOF3X_INTERP=1` when on | ours — DIV-0230: a frame between each two of the game's frames; [`frame-interpolation.md`](frame-interpolation.md). The Settings page's three check boxes moved up to an 11-unit pitch for it |
| Graphics API (2026-11-30; `api=` in the ini: `d3d11`, the default, `d3d12`, `vulkan`; the Settings tab's third page) | nothing for `d3d11`; `BOF3X_RENDER_API=sdlgpu` with `BOF3X_SDLGPU_DRIVER=direct3d12` or `vulkan` for the two others, when the environment has neither variable and SDL says that the computer can start the driver (`src/launcher/gpu_probe.cpp`). An API the computer cannot start is replaced by the default API, the first of Direct3D 11, Direct3D 12 and Vulkan that can start (`ConfigApiDefault`); off Windows the launcher asks DXVK itself whether Direct3D 11 can start (arm64 round, A3-p), so on a Raspberry Pi 4 an ini with `d3d11` or no `api=` sends Vulkan. When no API can start, nothing is sent and the game stops on Direct3D 11 with its own message | ours — DIV-0251: the SDL GPU render backend as a player's choice; [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 2. An entry the computer cannot start is grey with its reason |
| Fast transparency (2027-01-01; `fast_transparency=` in the ini, off by default, on by default in the Android app; the Graphics API page, grey when the game draws with Direct3D 11) | `BOF3X_SDLGPU_TEXEL=single` when on | ours — DIV-0279; [`sdl-gpu-round.md`](sdl-gpu-round.md) 4.1 |
| Optional layers (2026-10-08): `opt=` in the ini - empty (the default), `none`, or a comma-separated list of `opt/` layer names; since 2026-10-10 the dialog's PSP extras group (§3.1), since 2026-10-12 the dialog's three suites ([`launcher-suites.md`](launcher-suites.md); up to 16 layers) | `BOF3X_OPT=<list>`, only the layers whose `DAT\<layer>.*` are installed and whose language (a `-<tag>` suffix) is the one played. **Empty** names the default layers that are installed - since 2026-10-10 `area4-walls` (DIV-0080) when `DAT\area4-walls.*.DAT` is there; **`none`** names none; a list is exactly that list (so one without `area4-walls` turns the walls off). A value it cannot honour (a character other than a letter, digit, `-` or `,`, an empty name, `none` in a list, a name twice, more than 8, one over 23 characters) **stops the launcher** with a message rather than falling back to the default | ours — DIV-0086, DIV-0080, [`opt-layers.md`](opt-layers.md) section 5 |
| Cheats... (2026-09-24): EXP and zenny sliders, steal switch; since 2026-10-29 the enemy-information switch; since 2026-10-30 on two pages of the Cheats sub-tab (a third row of buttons, Page 1 / Page 2), the second holding the enemy information and the no-fail minigames switch | `BOF3X_EXP` / `BOF3X_ZENNY` when not 1, `BOF3X_STEAL=1` when on, `BOF3X_ENEMY_INFO=1` when on, `BOF3X_NO_FAIL=1` when on, `BOF3X_LEARN=1` when on (the learn switch, Page 2, since 2026-11-12), `BOF3X_FAERIE` when not 1 (the faerie village's speed, a slider on a Page 3, since 2026-11-21). Since 2026-12-22 four groups, each opened by a Configure... button, in place of the three pages; a box for each minigame (`BOF3X_NO_FAIL=` a list, 1 for all) and `BOF3X_ZIG=1`, `BOF3X_TIDE=1`, `BOF3X_ENGINE=1` when on; five boxes more (`BOF3X_KEEP_HP`, `BOF3X_KEEP_AP`, `BOF3X_KEEP_ITEMS`, `BOF3X_NO_BATTLES`, `BOF3X_MASTERS`, each `=1` when on) and a fifth group, Triggered cheats, whose cells are the last two actions of `BOF3X_FKEYS` | ours — DIV-0045, DIV-0046, DIV-0187, DIV-0188, DIV-0226, DIV-0243, DIV-0267, DIV-0268, DIV-0269, DIV-0270 to DIV-0275; [`cheats.md`](cheats.md) |
| (Window size, removed 2026-09-23 evening) | `BOF3X_SCALE`, from `scale=` in the ini whenever it names 2..8, 2 included; an empty `scale=` sends nothing and the game follows the display's scale (DIV-0036). Written back as read, empty when not named. Until 2026-10-28 it was sent only when not 2 and written back as `scale=2` for every player, so the ini could not fix k = 2 (D395) | the first window's size only, until the game saves `bof3x.window` (DIV-0042) |
| Keep running unfocused (2026-09-23) | `BOF3X_BACKGROUND=0` when off | ours — DIV-0033 |
| The player's switch (2026-10-28; the ini only, no control of its own; since 2026-11-14 New Game's two boxes, below, edit it for their names): the changes to turn off, by their code names | `off=` in the ini, **empty by default** (none off), kept as written and written back as read; handed over as `BOF3X_OFF` to either host unless the environment sets it | ours - the ledger-fields round's stage D; section 3.2 below |
| Preset (2026-10-28, Settings, Preset): Recommended, As shipped, Repaired, PlayStation, PSP (2026-11-23) | `preset=recommended` (the default), `shipped`, `repaired`, `playstation` or `psp` in the ini, always written; another value is the default, said on stderr. Applied at launch on top of the ini, which it does not rewrite: its code names into `BOF3X_OFF` with `off=`, its ini values in place of the ini's, its env values where the environment has none; PSP also sets the 16:9 picture, the three suites and the music; `BOF3X_PRESET` to the game, which logs it | ours - the ledger-fields round's stage D; section 3.3 below |
| Controls... (2026-09-24): fourteen rows, two key cells and two pad cells each - click a cell and press the key or pad input, Escape cancels, Clear empties - the face-button layout | `key.NAME=action` and `pad.NAME=action` lines in the ini; `BOF3X_KEYS` / `BOF3X_PAD` when they differ from the default | ours — DIV-0050; [`controls.md`](controls.md) §4.2. Unset, the DLL leaves the game's own key table (`BOF3.CFG` lines 3+ or its default) and uses the default pad map |
| Function keys (2026-11-18, Controls, the third sub-page; the owner's call): ten rows, an action of the game each - labels "Double speed: on or off", "Auto text: on or off" (2026-12-16, F2), "Row above the text: show or hide", "Quicksave list: open or close", "Make a quicksave", "Load the newest quicksave", "Full screen or window", "Pause (twice: go to the title)" (note "Title: exit"), "Save the picture to a file" (note "For tests"), "Save in the first save slot" (note "Capcom's key") - a Keyboard cell and a Pad cell each, the capture of the other two pages (F10 and Alt refused: they never reach the game), Defaults for this page. A key or pad input that does two or more things, on any of the three pages, has red text in every cell that holds it | `fkey.ACTION=KEY` and `fpad.ACTION=INPUT` lines (actions `speed`, `reading_rows`, `quick_menu`, `quicksave`, `quickload`, `window`, `pause`, `picture`, `save_write`; a key name or `none`, a pad input's name or `none`), written only once the ini had one or the page was changed; a line not understood said on stderr and left out. `BOF3X_FKEYS` (the same items, comma-separated) when the table differs from the defaults with `ruby_key=`'s key, unless the environment sets it; not read by the game under `BOF3X_INPUT` or `BOF3X_RECORD`. The page keeps `ruby_key=` in step when it puts the row above the text on an F key or none | ours - the function keys' entry (numbered at its merge); [`controls.md`](controls.md) §7 |

| Music and Cache folder (2026-10-10, §3.1): the source played first - the PlayStation's, the PSP's or the PC's MP3s (DIV-0150, 2026-10-21); the importer's cache, typed or Browse... | `BOF3X_MUSIC` always, `BOF3X_CACHE` when not empty; `music=` / `cache=` in the ini | ours - DIV-0087, DIV-0150, [`music-seq-engine.md`](music-seq-engine.md) 2 |
| Row above the text (2026-10-22, Settings, under Language): None, each built reading-row mod whose base is the language played (Japanese (Furigana)), each other held language - every entry listed, greyed by source where it cannot be played | `ruby=<mod id or tag>` in the ini; at start the layer `ruby-<ruby>-<language played>` appended to `BOF3X_OPT` when it is built (said on stderr and left off otherwise; not added when `BOF3X_OPT` is set in the environment) | ours - DIV-0155, DIV-0156, DIV-0157; [`mods.md`](mods.md) 5 |
| The mods to keep off (2026-11-11, Mods: the check box at the left of a `table-edit` or `disc-patch` mod's row; the owner's call) | `mods_off=` in the ini: the mods' ids, comma-separated, **empty by default** (every built mod of those kinds is on), kept as written; an id no installed mod has does nothing. Not handed to the game: the launcher leaves the mod's layers out of `BOF3X_OPT` | ours - the disc-patch round's group C ([`disc-patch-round.md`](disc-patch-round.md) 4, 5d); DIV-0157 as amended |
| Show Row above the text on Settings (2026-10-22, Mods, Extras; the owner's call): whether Settings shows the Row above the text box and its label - display only | `ruby_ui=0` or `1` in the ini, **`0` by default**, always written; any other value dropped to the default (as `snap=`). Turned on by an add of a reading-row mod on Mods; an ini without the line comes up on at start when a reading-row mod is installed. Not handed to the game: `ruby=` goes over whichever it is | ours - the owner's call 2026-10-22 ([`owner-review.md`](owner-review.md)); [`mods.md`](mods.md) 5 |
| Build second-language rows (takes more time) (2026-12-14, Data, Sources...: a check box on the Sources page, left of the ffmpeg buttons; the owner's call): whether a build of the install also makes the second-language reading-row layers `ruby-<second>-<main>`, every ordered pair of the text languages held - the build takes longer with many languages (twenty pairs for five) | `second_rows=0` or `1` in the ini, **off by default**; any other value is dropped and the line read as absent. Written only once chosen (the box used, or the line in the ini): with none, the ini has a comment in its place, and the start turns it on when the home's cache already holds such a layer (`ConfigSecondRowsDefault`, the precedent `ConfigRubyUiDefault`), so an install built before 2026-12-14 keeps its rows at its next build. Grey, with the reason on the pointer, when the sources hold fewer than two text languages (each PlayStation and PSP disc's tag once, `ConfigSourcesTextLanguages`; the PC's Chinese is not one). Ticked, it also turns `ruby_ui=` on, so Settings shows the Row above the text box, as the add of a reading-row mod does. The page gives `tools/importer.py setup --second-rows` when on (`ImporterSetupArgs`); `--prepare` gives it by the same rule (the ini's line, else the cache's rows). Not handed to the game. Settings' **Row above the text** lists every other held language as before; one not built is grey, "not built: select the second-language rows on Data, Sources, then build" | ours - DIV-0156 as amended 2026-12-14; [`reading-row-second.md`](reading-row-second.md) 5 |
| Solo character (2026-11-12, Game Options, Game Modes; the solo-character round, [`solo-character-round.md`](solo-character-round.md) 4 and 6a): a box for the mode, the champion's box (None, Ryu, Nina, Garr, Rei, Momo, Peco - the launcher's own labels), a box for the option "only when the champion is in the party" | The two boxes are **behaviours in `on=`**: the mode's box stands for `SoloCharacter`, the option's for `SoloChampionIfPresent` (`ConfigBehaviourEdit`: a box that says what `on=` says leaves the line byte for byte; ticked, the name is added at the end; unticked, it is taken out, or `-name` is added when a `*` still turns it on). The champion is **`solo.champion=`**: `ryu`, `nina`, `garr`, `rei`, `momo`, `peco` or empty (none, the default), always written; kept as written, as `on=` is, so a value that is no champion reaches the game, which stops and names it; the box then shows that value as its eighth entry and writes it back unless moved. Handed over as `BOF3X_SOLO` only while `SoloCharacter` is on as the game reads it - in the `BOF3X_ON` and not turned off by the `BOF3X_OFF` it is given (`ConfigBehaviourOn`, `behaviour.cpp`'s rule) - else a stderr line and no variable; an environment's `BOF3X_SOLO` wins. The champion and the option are grey while the mode's box is not ticked; every control is grey when the release lacks either behaviour (`ConfigBehavioursKnown`) or `off=` turns `SoloCharacter` off; the option alone when `off=` turns it off; a line under them says why (`ConfigSoloState`) | ours - the solo-character round's entries (numbered at its merge); the game stamps the champion into a save once (round doc 6a item 6) |
| Achievements (2026-12-08; boxes since 2026-12-22, radio buttons before; Game Options, Achievements; IDEAS I76, [`retroachievements-feasibility.md`](retroachievements-feasibility.md) 7): a box for each service, one or both, and above them No achievements, which greys the two - RetroAchievements (the PlayStation set, casual mode, the player's RetroAchievements account), Recomp Achievements (RecompLauncher, this project's list) | `achievements=none`, `retroachievements`, `recomp` or `both` in the ini (`both` goes to the game as `BOF3X_ACHIEVEMENTS=both`, or as the one of the two that can be used, with a stderr line for the other; [`achievements-round.md`](achievements-round.md) 7); any other value reads as `none` and is said on stderr. **The default** (the owner's call 1 of 2026-12-09): with no `achievements=` key the player has not chosen (`Config::achievements_chosen`), and the setting in use is `recomp` when RecompLauncher started the launcher, else `none` (`ConfigAchievementsEffective`); the ini then writes a comment in place of the key, so a start outside RecompLauncher does not fix the default to `none`. The page opens on the setting in use, and Back writes a choice only when the player moved it; a key in the ini, `achievements=none` too, is a choice and stays. `recomp` goes to the game as **`BOF3X_ACHIEVEMENTS=recomp`** when RecompLauncher started the launcher (`RL_SESSION` in the environment; else the choice is grey and a stderr line says why) - [`achievements-recomp.md`](achievements-recomp.md); an environment's value wins. RetroAchievements' client is in since 2026-12-09 (branch `achievements/ra-client`; `kAchievementsClients` in `config.h`): the page has one line of the account and an Account... button; its window (in place of the tabs, as SatPixie's Options...) has a user name box, a password box and "Make an account token", or "Signed in as" and "Delete the account token", which run the game program's account mode and keep only a token and the user name in the home's `retroachievements.json` ([`achievements-round.md`](achievements-round.md) C2), and a start hands over `BOF3X_ACHIEVEMENTS=retroachievements` with `BOF3X_RA_HASH` and `BOF3X_RA_DIR` when the cache's manifest holds the hash of the US PlayStation disc, which setup works out from that disc alone (`tools/ra_hash.py`). Its choice is grey unless the cache's manifest lists the US PlayStation disc's build (`psx-us`) among its sources (`ConfigAchievementsState`; the owner's call of 2026-12-08, [`retroachievements-feasibility.md`](retroachievements-feasibility.md) 7 call 3: before it, any `psx-*` build). A grey value in the ini stays chosen and is written back as read. Game Options' sub-tab row now narrows its five buttons to fit the picture. **Protect ranked play** (2026-12-09, the owner's calls 2 and 3, as Ranked run; since 2026-12-25 a lock only, as a new game is ranked without it, DIV-0255 and DIV-0276): a box under Recomp Achievements, `ranked=0|1` in the ini, `0` by default, grey ("Ranked play needs Recomp Achievements.") unless Recomp Achievements is ticked on the page and can be used. While it is on and usable (`ConfigRankedUsable`: the setting in use is `recomp` or `both`, `RL_SESSION` is set, and the environment names no other `BOF3X_ACHIEVEMENTS`) the launcher hands over **`BOF3X_RANKED=1`** (an environment's value wins) and **no cheat**: `BOF3X_EXP`, `BOF3X_ZENNY`, `BOF3X_STEAL`, `BOF3X_ENEMY_INFO`, `BOF3X_NO_FAIL`, `BOF3X_LEARN` and `BOF3X_FAERIE` are not set from the ini (one stderr line says so; an environment's own are kept), and the `cheat.*` lines stay as they are, so `ranked=0` brings them back. **Also held back (the owner's call of 2026-12-09):** `BOF3X_UNLEARNED_BLUE` and `BOF3X_DESERT_FAERIE` (the two Extras are grey: "Ranked is on. This option is off."), and every mod that changes more than text (`ConfigModTextOnly`: its row on the Mods page is grey, "built: off (Ranked is on)", and its box does nothing); `unlearned_blue=`, `desert_faerie=` and `mods_off=` stay as they are. Furigana, a second language and a disc-patch mod of text alone stay on. The three Cheats pages are then grey ("Ranked is on. Cheats are off."), following the box as the Achievements page shows it, before Back. `ranked=1` that cannot be used sends nothing, and a stderr line says why | ours - IDEAS I76; the setting alone changes nothing the game does; Ranked is DIV-0255 |
| Show notices (2026-12-12, Game Options, Achievements, Configure...; [`achievements-round.md`](achievements-round.md) step D-4, DIV-0256, DIV-0257): a list - Bottom left, Bottom right, Top left, Top right, Off. Grey unless RetroAchievements or Recomp Achievements is ticked on the page (RetroAchievements' unlocks and messages; since 2026-12-25 also the word that ranked play ended) | `notices=bottom-left`, `bottom-right`, `top-left`, `top-right` or `off` in the ini (`kNoticePlaceWords`, `src/common/notice_place.h`); any other word is said on stderr and read as `bottom-left`. The word names the corner of the game's messages during play (an unlock's card, a line); the marks are on the other side of the same edge and the set's larger card is top-middle. `off`: no notice and no sound; unlocks are still made. It goes to the game as **`BOF3X_NOTICES`** when it is not `bottom-left`; an environment's value wins. The game stops with a message on any other word |
| New Game's screens (2026-11-14, Mods, Extras, Page 2; the New Game round, [`new-game-round.md`](new-game-round.md) 4c-LT): a box for the name entry ("Show the name entry screen at New Game and in the faerie village") and a box for the options step ("Show the options screen at New Game, before the game starts"); Extras is on two pages since, as the Cheats sub-tab | The boxes are **code names in `off=`**, both on by default: the name entry's box stands for `NewGameNameEntry` and `CommuNameGrid` (one box: one routine, one grid chunk, one rule for when it plays, one screen to the player), the options box for `NewGameOptions`. Ticked unless `off=` turns a name off (`ConfigListTurnsOff`); written back only once clicked (`ConfigNewGameOffEdit`, `ConfigBehaviourEdit`'s rule: cleared, the names are added at the end; ticked, they are taken out, or `-name` is added when a `*` still turns them off), so an untouched page writes `off=` as read. Handed over as `BOF3X_OFF` as section 3.2 says. Grey, with the reason in a line under them (`ConfigNewGameState`): either box when the preset chosen turns its names off (by the ledger's switch fields through `ledger_registry.h`: "As shipped" turns off all three names, and no other preset turns any of them off - all three are Intent, `NewGameNameEntry` and `NewGameOptions` since the owner's call of 2026-11-15, before which "Repaired" turned those two off as Sensible; the options box under every language, the name entry's under a language its entries list); the name entry's box also when the language played has no grid - the original Chinese, or a language layer whose `FIRST.DAT` has no kind-22 chunk of tag 0 (`ConfigLayerHasNameGrid`, the chunk headers only, the file the game walks: the cache's `loc\<tag>\dat\` when it has the layer, else `DAT\<tag>.FIRST.DAT`; a layer built before the round). The test for a release that lacks the names (`ConfigCodeNamesKnown`, `src/hook/code_names.h`, compiled in - the game stops on a name it lacks) stays, and never greys a box in this release, whose header has all three. **Not seen by the launcher:** an image without the PC's legend frame lists, where the box is enabled and the game skips the screen and logs why | ours - DIV-0231 (`NewGameNameEntry`), DIV-0232 (`NewGameOptions`), DIV-0233 (`CommuNameGrid`) |
| The study key (2026-10-22; the ini only until 2026-11-18, now also the Function keys page's "Row above the text" row): the key that hides and shows the row above the text in play | `ruby_key=` in the ini - `f1`..`f12` (any case, written lower case, as `src/hook/input_script.cpp` names them) or `none` (no key); **`f4` by default**, a value the DLL would refuse dropped to it; always handed over as `BOF3X_RUBY_KEY` unless the environment sets it. `BOF3X_FKEYS`, when sent, wins over it in the game ([`controls.md`](controls.md) §7.3) | ours - DIV-0155; [`reading-row.md`](reading-row.md) 3.5 |

The game process inherits the launcher's environment, so the first two needed
no new channel and **no change to the DLL at all**.

**Where `.data` comes from** (the exe-retire round, 2026-11-19, DIV-0242;
the disc-only round of 2026-10-12 began it for a disc-built install): a
player's start - not the hosted build, not `BOF3X_EXEFILE=1` - opens, hashes
and tests for no `BOF3.exe`, on any install. `BOF3X_EXEIMAGE` is set to the
data cache (`cache=` / `BOF3X_CACHE`, else the home's) unless the
environment set it, the default keys are the engine's rule
([`controls.md`](controls.md) section 1), and stderr names the source and
the install's kind from the cache's record: `.data from <cache> (a PC
install: the image built from the PC game, its table files laid in); BOF3.exe
is not read (BOF3X_EXEFILE=1 reads it)`, or `a disc-built install: the image
built from a disc`. The engine hashes the image as it maps it against the
manifest's `[exe] sha256`. A game folder with no image (no cache, or a cache
with no `base\exe`) is set up first at a start with the window (DIV-0241);
under `--no-config`, a self-test, the windowless launcher, a cache the player
chose and `BOF3X_EXEIMAGE` set, the start stops: `This install has no game
data, so the game cannot start (...). Set up the install: open the launcher,
go to the Sources page and add the game.` The game folder, when neither
`--game` nor `BOF3_GAME_DIR` names one: the working folder when it holds
`DAT\FIRST.DAT`, then the home's `game\`, then the PC folder the home plays
in place (`sources.toml`), else `.\bof3`. The hosted build (`--host bof3`, or
a hosted-only switch) still needs the file and says why; under
`BOF3X_EXEFILE=1` (the developer's switch, which no preset sets) the file is
read and everything is checked against it as before
([`exe-import-engine.md`](exe-import-engine.md) 2.2).

### 3.1 The Music, Cache folder and PSP extras boxes (2026-10-10)

The ini's `music=`, `cache=` and `opt=` lines existed before the boxes did
(DIV-0087, DIV-0086); the boxes write them exactly as a hand edit would, and
**an untouched dialog writes each line back as it was read**:

- **Music** (since 2026-10-21, DIV-0150): "PlayStation Encoded", "PSP
  Encoded" or "PC MP3s" - the source the songs and the 11 recorded streams
  come from first, the others after it (PlayStation, PSP, PC; PSP,
  PlayStation, PC; PC, PlayStation, PSP). A source this install lacks is
  listed with what plays instead. The box shows what `music=` means
  (`ConfigMusicSource`: `psx`, `psp`, `pc`; `mp3` is the PC's; an empty
  `music=` or `seq` the PSP's when `opt=` names `psp-music`, else the
  PlayStation's) and writes `music=` only when moved off that. The launcher
  always hands the game a `BOF3X_MUSIC`. A value that is none of these
  (`music=MP3`) is dropped to the default by `ConfigLoad`. Before
  2026-10-21 the box was "The disc's songs where the cache has them" or "The
  PC's MP3s always".
- **Cache folder**: the `cache=` path, typed or picked with Browse...
  (`SHBrowseForFolderW`; the launcher links `shell32` and `ole32` for it).
  Trimmed as `ConfigLoad` trims a line; the ini's bytes in the ANSI code page,
  as the launcher hands them to the game (`SetEnvironmentVariableA`) and the
  DLL reads them - a path the code page cannot hold keeps the dialog open
  with a message. A note under the box says what the game will make of it,
  by the DLL's own tests (`music_seq.cpp` `Arm`): no cache; not a folder (the
  game stops at start-up); over 226 characters (stops); no `base\bgm` (the
  MP3s play); or "Holds base\bgm: the disc's songs play where it has them".
  The dialog refuses nothing the hand edit would not: a bad path still
  reaches the DLL, which stops as before.
- **PSP extras** (the owner's call 3, [`opt-layers.md`](opt-layers.md)): a
  box for each of `psp-art`, `psp-tiles`, `psp-maps`, `psp-names-en-150`,
  `psp-names-ja-JP` (`kPspLayers`, `config.h`) whose `DAT\<layer>.*.DAT` is
  installed, packed from the group's top; a names layer's box only while the
  Language box holds its language (`LayerLanguage` / `SamePrimaryLanguage`,
  the DLL's test), and a hidden box keeps its tick. With none installed, a
  note says how to make them. A box is ticked when `opt=` plays its layer.
  On Play, `ConfigOptEdit`: no box changed - `opt=` byte for byte; else the
  layers the line played (an empty `opt=` contributing the default layers
  installed, so `area4-walls` stays on) with each change made, written in
  `kPspLayers`' order, then `kOptDefault`'s, then any other name the line had;
  `none` when nothing is left. A layer the boxes do not offer (not installed,
  another language's) stays in the line. `area4-walls` has no box: a repair
  on by default (DIV-0080), turned off by `opt=none` as before.

Verified 2026-10-10, no game run:

- `tools/launcher_host/config_tests.cpp` (`cmake -S tools/launcher_host -B
  <scratch> -G Ninja -DCMAKE_CXX_COMPILER=clang++`, then `config_tests.exe`):
  **38 checks, 0 failures** - twelve `ConfigOptEdit` cases, each result
  passing `ConfigOptValid`, and a hand-edited ini (`cache=` with spaces
  round it and a trailing `\`, `music=seq`, an `opt=` list) through
  `ConfigLoad` / `ConfigSave` twice, the second save byte-identical.
- `python tools/launcher_host/dialog_test.py build/bof3x-launcher.exe
  <install>\BOF3.exe` drives the real dialog: a temporary game directory with
  a copy of `BOF3.exe` and empty `DAT\` files naming `psp-art`, `psp-maps`,
  `psp-names-en-150`, `area4-walls` and `en-US`, a dummy `bof3x.dll` so that
  after Play the suspended game process cannot load it and the launcher ends
  it before any game code runs. **All 19 checks ok**: an untouched dialog
  leaves the ini byte-identical (with `music=seq` and a cache path, and with
  all three lines empty); the installed boxes shown and the `en-150` names
  hidden under the Chinese; `psp-art` ticked over an empty `opt=` writes
  `psp-art,area4-walls`, unticked again `area4-walls`; the Music box to the
  MP3s writes `music=mp3`, back `music=`; a cache typed with spaces is
  trimmed and noted "Not a folder"; under `en-US` the names box appears and
  `opt=none` with maps and names ticked writes `psp-maps,psp-names-en-150`;
  `psp-tiles`, listed but not installed, survives an edit; with no PSP layer
  installed the note shows and `opt=` is untouched. The owner's cache
  (`analysis\cache\pc-plus-us\`) is noted "Holds base\bgm" and written back
  with its trailing `\`.

**Writing `BOF3.CFG` is not a divergence** and has no
[`DIVERGENCE.md`](DIVERGENCE.md) entry. It is the file the 2001 program already
reads, holding values it already accepts; the launcher is doing by hand what
the owner was doing by hand. No code is patched and no behaviour is changed
that the original would not have produced from the same file.

Rules the writer follows:

- **Lines 3+ are preserved.** They are the integer pairs `0x5A9860` consumes and
  are unread by us ([`windowed-mode.md`](windowed-mode.md), Open) - *read
  since: the keyboard table, [`controls.md`](controls.md) §1*. No third line
  is ever added — the line *count* selects between `0x5A9860` and `0x5A9880`.
- **Nothing is written when there is nothing to say.** If the file is absent and
  the settings are `1`/`1`, the absent file already means that, so it stays
  absent. If the rewritten content would equal the existing content, no write
  happens.
- **The first run adopts, it does not impose.** With no `bof3x.ini` yet, display
  and renderer are seeded *from* the existing `BOF3.CFG`. This was found the
  hard way: the first build silently turned the owner's hand-written windowed
  `0` back to `1` on its first launch.
- **An environment variable already set wins** over the settings file, so the
  developer invocations in [`HANDOFF.md`](HANDOFF.md) (`BOF3X_LANG=en-US
  build/bof3x-launcher.exe`) keep overriding it.
- A setting at its default sets **no** variable, so a default run is identical
  to one launched with no settings file at all. The one default that sets a
  variable is `opt=`'s: empty, it names the default layers installed in the
  game's `DAT\` (DIV-0080's `area4-walls`), as it does with no settings file.
  `opt=` is written back as it was read (there is no dialog box for it), so a
  save never turns an empty one into a list that pins the default off. A
  harness that must not get the layer sets `BOF3X_OPT=none`.

### 3.2 The player's switch: `off=` and `BOF3X_OFF` (2026-10-28)

**What it is.** One switch, read by both hosts (`bof3x.exe` and the hosted
build), that turns off a change of this project whose original behaviour is
in our code already: a ledger entry whose `Switch:` is a *code name* - the
first argument of a `PatchBytes` or a `RetargetCall` in `src/`
([`DIVERGENCE.md`](DIVERGENCE.md) "Entry format", "The switch fields"). Such
an entry is `Player: yes - BOF3X_OFF=<name> (ini off=)`; on 2026-10-28 there
are 67 of them, and 83 code names in `src/`. The owner named it (the
ledger-fields round, [`ledger-fields-round.md`](ledger-fields-round.md)
section 6, call 3). It is not a hosted-only switch: the player's launcher
starts `bof3x.exe` with it and does not hand over to the developer's.

For example (one line at a time; the ini takes no comment after a value):
`off=SunderLoop,Game_Clock` turns those two changes off and leaves the
others as they are; `off=*` turns every code name off; `off=*,-SaveLists`
every code name but `SaveLists`.

**The list syntax** is `BOF3X_ORIGINAL`'s (`src/hook/detour.cpp`
`NameListed`): names separated by commas or spaces; `*` is every code name;
`-name` takes that name back out of `*`, wherever it stands. The ini's
`off=` goes to the game as `BOF3X_OFF` (`ConfigApplyEnvironment`), only when
the environment has no `BOF3X_OFF` of its own - the environment wins, as for
every key. An empty `off=` sends nothing.

**Which names.** The ledger's `Switch:` lines name them;
`python tools/ledger_switches.py` lists every name `src/` reads with its
class, and the ones `BOF3X_OFF` takes are class `code` (in
`analysis/ledger_switches.tsv`, `switch` rows whose class is `code`). A
`Switch:` that is a detour (class `detour`, `Player: costly`) is not
reachable this way: its original behaviour is Capcom's function, which
`bof3x.exe` does not have.

**A name that is not a code name stops the game with a message** (CLAUDE.md
rule 4: refuse loudly, never silently), in a message box and the log's
`FATAL:` line, exit code 3:

- a **detour's** name, bare or as `-name`, stops the game at once and says
  that the original function is the hosted build's `BOF3X_ORIGINAL=<name>`
  (`bof3x-launcher --host bof3`). `*` does not reach detours.
- a name that is **not one of the code names** at all - a misspelt name, an
  instrument hook's (`InputScript`, `StateHash`: no name turns those off) -
  stops the game at the end of injection (`InjectReport`) and names it. The
  code names are `src/hook/code_names.h`, which `tools/ledger_switches.py`
  generates from `src/` (every class `code` name, sorted); its `--check`, in
  CI, fails when the checked-in header is not what `src/` gives, and the game
  stops if a `PatchBytes` or `RetargetCall` asks for a name the header lacks.

**A code name whose change is not active in this start is logged, and the
game runs.** Some code names are asked for only under a setting: 23 of the
83 are not asked for in a plain start (no language, no wide mode, the linear
filter, no cheat) - the language layouts (`YesNoLayout`, `ConfigText`, ...),
`Widescreen`, `Gfx_FilterPoint`, `Cheat_StealAlways`. With one of them in
`off=` and its change off anyway, the log says `BOF3X_OFF: YesNoLayout is not
active in this start (...), so it has nothing to turn off`, once, at the end of
injection. So an `off=` written under one language still starts under
another.

**What the log says.** Each name turned off logs its `OFF` line with the
variable that turned it off - `patch   OFF  SunderLoop ... left alone
(BOF3X_OFF)` - and after injection `code names: N asked for, N off by
BOF3X_ORIGINAL, N off by BOF3X_OFF` and the list as given. In the hosted
build a code name in both `BOF3X_ORIGINAL` and `BOF3X_OFF` is logged as
`BOF3X_ORIGINAL`'s; the hosted A/B meaning of `BOF3X_ORIGINAL` is unchanged.

### 3.3 The presets: `preset=` (2026-10-28)

**What it is.** One choice that turns off a set of this project's changes,
read from the ledger's switch fields ([`DIVERGENCE.md`](DIVERGENCE.md)
"The switch fields") through the generated table
`src/launcher/ledger_registry.h`: the owner's call 2 of 2026-10-27, four
presets ([`ledger-fields-round.md`](ledger-fields-round.md) section 5), and a
fifth, PSP, of the owner's calls of 2026-11-23. A preset turns changes
**off**, by their `Switch:` names; it never turns an entry on. PSP alone also
**sets** settings (below, "What the PSP preset sets").

| Preset | `preset=` | Turns off |
|---|---|---|
| Recommended (the default) | `recommended` | nothing: the game gets the ini as it is |
| As shipped | `shipped` | every change a player can turn off (`Player: yes`, `Default: on`, `State: active`) |
| Repaired | `repaired` | those of them whose tier is Sensible or Extension; the repairs (Intent) and Forced stay |
| PlayStation | `playstation` | those of them whose `Toward:` names a release and not `psx` (today DIV-0123 alone); `Toward: none` stays (the owner, 2026-10-28) |
| PSP (2026-11-23) | `psp` | those of them whose `Toward:` names a release and not `psp` (10 under `original` on the ledger of 2026-11-23: DIV-0080, 0087, 0150, 0152, 0163, 0164, 0167, 0174, 0175, 0182); `Toward: none` stays, as under PlayStation. It also sets the settings below |

Under every preset: an entry whose `Languages:` omits the language played is
not used with it and is left; a `Switch: lang` entry follows the language
box, which no preset changes; a `Player: costly` entry is listed as "this
build cannot turn it off" (the owner's call 4); a `Player: never` entry
(Forced, or one-way) stays on; a `Default: off` entry that the preset would
keep on (Repaired: Intent and Forced; PlayStation: `psx`; PSP: `psp`) is
listed as "also available", for the player to turn on. `python tools/ledger_registry.py
presets [--language <tag>|original]` prints the same lists, and the launcher
host tests compare the two for `original` and `en-US`
(`tools/launcher_host/presets_<language>.tsv`, made by its `--tsv`;
regenerate them when the ledger's fields change).

**How it is applied** (`ConfigPresetPlan`, `ConfigPresetApply`,
`ConfigPresetEnvironment` in `src/launcher/config.cpp`), at launch, after the
dialog, for the language the game is given:

- a **code name** goes into `BOF3X_OFF`: the preset's names first, then the
  player's own `off=` list, so a player's `-name` keeps that change on. An
  environment's `BOF3X_OFF` wins unchanged, as every variable does.
- an **`ini:` value** is what the launcher sends to the game for that key in
  place of the ini's - `display=windowed` and `scale=2` (DIV-0036; the display
  line of `BOF3.CFG` too), `background=0` (DIV-0033), `music=pc` (DIV-0087),
  `opt=none` (DIV-0080) - read as the ini's own line would be. The ini is
  not rewritten. On the Settings and Music pages a control whose key the
  preset sets is grey, and a line under Settings says why.
- an **`env:` value** is set when the environment has none (`BOF3X_LAYERING=0`,
  `BOF3X_FRAME_MS=33.334`, ...), before the launcher's own variables, which
  then keep it.

**What a preset leaves**, each listed on the Preset page and on stderr:

- *not on this install*: `music=pc` without a `BGM\` folder of the PC's MP3s
  (the Music box's own test); `music=psx` / `psp` without those songs in the
  cache; `BOF3X_CACHE_DATA=0` and `BOF3X_EXEIMAGE_STRICT=1` on an install the
  cache records as disc-built (`[build] install_kind`; a disc-built install has
  no PC `DAT\` to read in place of the cache, and its `.data` has gaps that the
  strict switch refuses). `BOF3X_EXEFILE=1` is not among them since
  2026-11-19: DIV-0212 is `Player: never`, so no preset asks for it.
- *kept*: `opt=none` when the ini's `opt=` names its own list (the ledger's
  `ini:opt=none` is written for the default list, `area4-walls` alone; over a
  list it would take off the player's suites too); an env value the
  environment already sets; and an env value of a variable that an ini
  value of the same preset decides - `music=pc` sends `BOF3X_MUSIC=pc`, so
  DIV-0150's `BOF3X_MUSIC=seq` is not set (where `music=pc` is not on this
  install, `seq` is).

**What the PSP preset sets** (the owner's calls of 2026-11-23;
`PresetPspSets` in `src/launcher/config.cpp`, the plan's `sets`). No other
preset sets a setting. At launch, on top of the ini, after the entries'
`ini:` values and before their `env:` values:

- **`wide=1`**, the 16:9 picture, 426 x 240 (DIV-0041; not 21:9, `wide=2`,
  nor 16:10, `wide=3`).
- **each of the three suites at the PSP's side**, written as the Graphics and
  audio and the Data pages write that choice: `opt=` through `SuitesOptEdit`
  and `psp=` through `SuitesPspEdit`, with every suite chosen PSP. `opt=` is
  edited from the `opt=` the entries left - DIV-0080's `opt=none` over an
  empty `opt=`, so `area4-walls` stays off - or else from the ini's. A suite
  on a PSP base is the base already and writes nothing ("already").
- **`music=psp`**, the Music page's PSP source (DIV-0150). It takes the place
  of DIV-0087's `music=pc`, whose switch is then listed as kept, and it
  decides `BOF3X_MUSIC`, so DIV-0150's `BOF3X_MUSIC=seq` is kept too.

A suite whose PSP side this install cannot play (no PSP disc among the cache's
sources, or its layers not built), and the music where the cache has no PSP
songs, are left as they are and listed as *not on this install*, with the
suites' own reason; a member of a set suite that the PSP side cannot play here
is listed under it. A setting whose variable the environment has
(`BOF3X_WIDE`, `BOF3X_OPT`, `BOF3X_PSP`, `BOF3X_MUSIC`) is *kept*. Nothing
here stops the start. The set ones are ini values of the plan, so their
controls are grey: the Widescreen box, each set suite's two radio buttons,
and the Music box. The Preset page lists them under "Set when the game
starts", and stderr has one line for each.

The Preset box greys the PSP entry, with the reason after its label, when the
install has no PSP source at all: no suite's PSP side and no PSP music
(`ConfigPresetWhyNot`). An ini that names `preset=psp` there still reads it;
the sentence under the box then says what is missing, and the launch applies
what the install can take (the entries and the 16:9 picture).

The preset follows this project's measurements of the PSP version: the
entries whose `Toward:` names `psp` (the audit of 2026-11-23 in
[`DIVERGENCE.md`](DIVERGENCE.md)) and the suites the importer builds. Its
sentence says so.

**`BOF3X_PRESET`** goes to the game with the preset's name; the game logs it
once, beside the language (`src/game/dat_load.cpp`: `preset      shipped
(BOF3X_PRESET), language en-US`), in both hosts, and reads it for nothing
else. Set in the launcher's environment it chooses the preset in place of
`preset=` (the environment wins); a value that is not a preset stops the
launcher with a message. The launcher's stderr gives the plan: the preset,
the language, the counts, the code names for `BOF3X_OFF`, the ini values,
the env values, and each switch not on this install or kept.

### The pad in the launcher (2026-09-24)

With the settings dialog open the launcher holds the pad through SDL, and
stops it before the game starts. Two uses:

- **The Controls capture.** A cell is a button showing its binding; clicking
  it opens "Press a key or a pad input for Up". A keyboard hook on the
  launcher's thread takes the next key whatever has the focus - the
  scancode from the message, with the extended flag in bit 7, is
  DirectInput's code - and a timer takes the next pad input that was not
  already held when the dialog opened, in the map's positional terms with
  the face-button layout applied, so what is captured is what the game
  reads. The device decides the kind of cell: a pad press on a key cell
  goes to that row's pad cell. A key or input already in another cell moves.
  Escape cancels, Clear empties the cell. The guide button cannot be
  captured; Windows keeps it.
- **Navigation from the couch** (the owner's ask): in every dialog but the
  capture, the pad's up / down move the focus, left / right change a combo
  box or slider (else move the focus), cross clicks the focused button,
  toggles its box or cycles a combo, circle is Cancel and start is OK,
  through the launcher's own bindings. Edges only: nothing repeats while
  held. The keyboard navigates the dialogs as Windows always has.

Both confirmed by the owner with an Xbox Series X pad, 2026-09-24.

## 4. Using it

```
build/bof3x-launcher.exe --game bof3              # dialog, unless hidden
build/bof3x-launcher.exe --game bof3 --config     # dialog, always
build/bof3x-launcher.exe --game bof3 --no-config  # never; for scripted runs
```

**The setup with no window: `--prepare`** (2026-12-14, DIV-0260;
[`recomplauncher-round.md`](recomplauncher-round.md) "L2-p as run").

```
bof3x-launcher --prepare --copy=<file or folder>   # RecompLauncher's setup step
bof3x-launcher --prepare                           # build again from the copies listed already
```

It opens no window, asks nothing and starts no game. `--copy` is the
player's copy: the PC game folder, its CD's `.iso`, a PlayStation disc's
`.cue`, a PSP disc's `.iso`, or a `.zip` of one of them. Write it as one
argument (`--copy=<path>`); `--copy <path>` is read too. It is not `--game`,
which names an install's game folder; `--copy` without `--prepare`, and
`--prepare` with any argument but `--copy`, stop with exit code 1. The step
adds the copy to the home's `sources.toml` (the same list the Sources page
shows), prints `progress 1 Already built` and ends with 0 when `stale` finds
the install current, else builds it with the importer's `setup`. Its lines
on stdout are RecompLauncher's: `progress <0..1> <text>`, and
`wrong-input game <reason>` for a copy that is not one of ours. During the
build the place is the importer's part of the whole setup done (`setup
--permille`, [`install-sources.md`](install-sources.md) 4), and a line comes
when the build starts a new part of a step, not at each percent. Each other
end prints its reason last. Exit codes: 0 ready; 20 not a copy of ours; 21
the importer cannot run (no Python, older than 3.11, or without the
packages of `requirements.txt`); 22 a 32-bit Windows (the release's Python
is 64-bit); 23 a PSP disc alone and no ffmpeg; 24 the build stopped; 25 no
copy given and none listed. The run's lines are added to `setup.log` in
the home. It reads `ffmpeg=` from `bof3x.ini` (then `BOF3X_FFMPEG`, the
launcher's folder and `PATH`) and gives the importer the one it found. It
gives the importer `--second-rows` when `second_rows=1`, or when the ini
names no `second_rows=` and the home's cache already holds the
second-language rows (DIV-0156 as amended 2026-12-14): a first install from
RecompLauncher has none.

**Double-clicking `bof3x.exe`** (2026-10-15, the owner) starts the game as
the launcher would: the game is not where the install's folders and settings
are resolved, so `bof3x.exe` started by anything but the launcher (which sets
`BOF3X_LAUNCHER`) starts the `bof3x-launcher.exe` beside it with
`--no-config` and ends (`exe_host.cpp` `HandOffToLauncher`). The game folder,
the cache, the language and the layers are then the launcher's, from that
folder's `bof3x.ini` and its `game\` and `cache\`; no settings window. That
launcher's environment carries `BOF3X_HANDOFF`, so the game never hands over
twice; with no launcher beside `bof3x.exe`, it starts as before and says what
it lacks. Checked: `bof3x.exe` started directly in a disc-built install's
home with `BOF3X_SELFTEST_ONLY=1` - handed over, the launcher's game found
`game\` and the cache (`.data from BOF3X_EXEIMAGE's cache`), self-test done.

`bof3x.ini` sits **next to the launcher**, not in the game directory — the
game directory stays the player's, `BOF3.CFG` aside. It is plain text with
comments and can be hand-edited:

As `ConfigSave` (`src/launcher/config.cpp`) writes it at the defaults,
2026-09-24 - each key has a `#` comment line above it in the real file,
left out here, and the key and pad lists are cut short:

```ini
[bof3x]
language=original          # original | en-US | en-150 | fr-FR | de-DE | ja-JP (whichever loc_build.py has built)
filter=linear              # linear | point
screen=clean               # clean | satpixie (DIV-0043); crt (DIV-0037, withdrawn) reads as satpixie
satpixie.acc_modulate=0.65 # ... fourteen satpixie.* lines, the preset's names
display=fullscreen         # fullscreen (a borderless window) | windowed -> BOF3.CFG line 1
snap=1                     # DIV-0042
interp=0                   # DIV-0230: 1 shows a frame between each two of the game's (experimental)
fast_transparency=0        # DIV-0279: 1 draws transparent effects in fewer passes (the default on Android)
api=d3d11                  # DIV-0251: d3d11 | d3d12 (Windows) | vulkan
scale=                     # 2..8, the first window only, until bof3x.window exists; empty follows the display (D395)
wide=0                     # DIV-0041
background=1               # DIV-0033
renderer=1                 # 1 | 0                  -> BOF3.CFG line 2
cheat.exp=1                # DIV-0045
cheat.zenny=1
cheat.steal=0              # DIV-0046
cheat.enemy_info=0         # DIV-0187
cheat.no_fail=0            # DIV-0188: 0, 1 (all) or a list of rope,valve,chop,well,shisu
cheat.zig=0                # DIV-0267
cheat.tide=0               # DIV-0268
cheat.engine=0             # DIV-0269
cheat.no_battles=0         # DIV-0270
cheat.keep_items=0         # DIV-0271
cheat.masters=0            # DIV-0272
cheat.keep_hp=0            # DIV-0273
cheat.keep_ap=0            # DIV-0274
cheat.learn=0              # DIV-0226
cheat.faerie=1             # DIV-0243: 0..10, the faerie village's speed
# achievements= not chosen yet: the default (recomp when RecompLauncher starts the launcher, else none)
                           # achievements=none | retroachievements | recomp | both once chosen (IDEAS I76; recomp -> BOF3X_ACHIEVEMENTS under RecompLauncher)
notices=bottom-left        # bottom-right | top-left | top-right | off: the game's notices during play, their corner, or none and no sound (DIV-0256, DIV-0257; BOF3X_NOTICES)
ranked=0                   # 1 (Protect ranked play): BOF3X_RANKED=1 and no cheat, extra that changes play, mod of more than text or quickload, while recomp is in use and can be used (2026-12-09; a lock only since 2026-12-25, DIV-0276)
# second_rows= not chosen yet: the default (1 when the install holds the rows, else 0)
                           # second_rows=0 | 1 once chosen: Data, Sources' box, the second-language rows (DIV-0156, 2026-12-14)
key.Up=up                  # ... the 24 lines of the game's default table
key.Z=triangle
pad.layout=positional      # positional | nintendo | auto
pad.south=cross            # ... eighteen pad.* lines
show_launcher=1            # 0 starts the game straight away
recomplauncher_window=0    # the same when RecompLauncher starts the launcher: 1 shows the window first (DIV-0277)
```

Since 2026-10-28 the file also has `off=` (section 3.2) and
`preset=recommended` (section 3.3) after `psp=`; since 2026-11-12 `on=`
(the behaviours, [`mods.md`](mods.md) 11) and `solo.champion=` (the solo
character's champion, section 3) after `off=`.

(The five-key example this replaced was the 2026-09-20 file.)

The dialog's **"Show this window at start"** box (until 2026-10-24 "Show this window every time") clears `show_launcher`;
`--config` is the way back, and the dialog says so on its face. Closing the
window, or pressing Exit, starts nothing and saves nothing - unless Back has
applied Configure's pages first (section 2a).

**Under RecompLauncher's Big Picture** (2026-12-14, DIV-0261;
[`recomplauncher-round.md`](recomplauncher-round.md) seam 8, call 5 not
answered, its recommendation built). When RecompLauncher started the
launcher (`RECOMPLAUNCHER` set) and `RECOMPLAUNCHER_MODE=bigpicture`, an
install that is ready starts the game with no window, whatever
`show_launcher` says, and the game is full screen for that run (BOF3.CFG's
line 1 is `1`), whatever `display=` or the preset says. `bof3x.ini` keeps
both lines as the player set them. `--config` still opens the window. No
install, or an install an older release built, opens the Sources page or
the rebuild question first, as before; the game then starts with no window.
`desktop`, no mode and a mode that is not known: `recomplauncher_window=`
decides the window in `show_launcher`'s place (2026-12-30, DIV-0277), `0` by
default, and nothing else changes. The "Show this window at start" box sets
the line that decides the start it was opened by.
`RECOMPLAUNCHER_PAD` is read and said on stderr in the line
`RecompLauncher started this launcher: mode ..., pad ...`; it changes
nothing, since the game's prompts are its own text. **What a pad cannot
do** there: a pad reaches the Sources page's File... and Folder... and
presses them (measured with `--check --start --keys`), but they open the
system's own file dialog, which a pad cannot work; the source box needs
typing; and the rebuild question is the system's message box (SDL's), which
a pad cannot answer. A first setup from Big Picture
needs a keyboard and a mouse, or RecompLauncher's own setup (L2-p).

**A refusal under RecompLauncher** (2026-12-14, DIV-0263;
[`recomplauncher-round.md`](recomplauncher-round.md) "The silent refusal,
as fixed"). When RecompLauncher started the launcher to play
(`RECOMPLAUNCHER` set; not `--check`, `--prepare`, `--set` or `--list`), a
refusal of the start (`StartDie`) does not end with exit code 1, which
`recomplauncher.json` maps to `"ok"` (the game's normal close). It writes its
sentence to `bof3x-launcher.log` beside the launcher (a new file each time,
the date and the code first, folders written short as in `bof3x.log`) and
ends with **31** when `bof3x.ini`'s `language=` (or the window's choice)
names a language that the install does not hold, else **30**. RecompLauncher
shows each code's sentence from `exit_codes`: 30 names
`bof3x-launcher.log` and "Open the log folder"; 31 says to choose a
different language in the game's settings. The sentence is also on stderr,
as before. Outside RecompLauncher a refusal is as before: exit code 1, the
message box where the box rule allows it, no file. A normal close of the
game still ends with the game's own code.

**Scripted runs inherit the settings file.** The launcher fills in
`BOF3X_LANG` and `BOF3X_FILTER` from `bof3x.ini` only when the variable is
unset or empty; a value already in the environment wins. (That was the whole
list on 2026-09-21. Since then `ConfigApplyEnvironment` fills thirteen the
same way, each only when unset and only when the setting is not at its
default: also `BOF3X_BACKGROUND`, `BOF3X_PRESENT`, `BOF3X_SATPIXIE`,
`BOF3X_SNAP`, `BOF3X_WIDE`, `BOF3X_SCALE`, `BOF3X_EXP`, `BOF3X_ZENNY`,
`BOF3X_STEAL`, `BOF3X_KEYS` and `BOF3X_PAD` - `src/launcher/config.cpp`;
`BOF3X_INTERP` since 2026-11-14, DIV-0230; `BOF3X_FKEYS` since 2026-11-18, the function keys;
`BOF3X_SCALE` since 2026-10-28 whenever `scale=` names a value, 2 included, D395.) So a harness that
must run a particular configuration sets both variables explicitly. The DLL
reads `BOF3X_LANG=original` as no overlay, and `BOF3X_FILTER=linear` is the
port's own filter. `tools/attract_run.py` pins both by default (`--lang`,
`--filter` to change them) and writes them into the recording's header.
Found 2026-09-21: with the owner's `language=en`, every all-ours oracle run
played the attract sequence in English, and the longer messages made the
message index lag the Chinese reference by up to 52 frames. The bisection
blamed `LoadDatFile`, because that is where the overlay walk lives.

An entry is offered only when its `DAT\<tag>.*` exists; otherwise the dialog
says to build the overlays with `tools/loc_build.py` rather than offering an
option that cannot work. An ini carried over from before 2026-10-08 says
`language=en`. Until 2026-10-10 no entry had that tag and it read, silently,
as the original until the dialog was used again; for part of 2026-10-10 the
launcher mapped the four bare codes to their tags. Since the owner's call
the same day there is **no mapping again, and the codes are retired with an
error**: an ini saying `language=en` (`fr`, `de`, `ja`), or an environment
saying `BOF3X_LANG=en`, stops the launcher before the dialog with a message
box, the same line on stderr and exit 1 - `bof3x.ini's language=en is
retired; use en-US (en-150 for the European English) (DIV-0005)` - and a
`BOF3X_LANG=en` that reaches the DLL any other way is a Fatal at injection.
Edit the line to the tag (`en-US`, `en-150`, `fr-FR`, `de-DE`, `ja-JP`) and
delete any `DAT\en.*.DAT` (`fr.`, `de.`, `ja.`) overlays: nothing reads them.
Silently dropping the player's choice was the worse surprise, and guessing
it (which English?) the next; saying so once, loudly, is neither.

**An install without the Chinese text (DIV-0102, 2026-10-12).** The
port's Chinese is in the PC's `DAT\` alone, so `original` plays only from a
PC install (by the cache's record, `[build] install_kind`; before 2026-11-19,
`BOF3.exe` in the game directory) or with a cache holding `loc\zh-CN` (built
from the PC's `DAT\`); a PC folder beside a disc-built cache has neither
(DIV-0102 as amended); a disc-only install
([`disc-only-install.md`](disc-only-install.md)) has neither. There the
Language box does not offer "Chinese (PC script)" - it lists the languages
held (`DAT\<tag>.*` or the cache's `loc\<tag>\`) and its note says Chinese
is the PC install's only - and the launcher, before the dialog as for a
retired code, stops on `BOF3X_LANG=original`, on `language=original` in the
ini, and on a tag (from either) that is not held, with a message box naming
the languages held. With neither naming a language the default is the first
held, in the box's order (`en-US` first; from a US disc it is the only one),
said on stderr; the dialog's choice is checked again after it closes, under
the cache folder it may have changed. A PC install is unchanged.
`ConfigOriginalAvailable` / `ConfigResolveLanguage`
(`src/launcher/config.cpp`); the DLL's Fatal is the same rule.

## 5. What is not offered, and why

- **Resolution** was a disabled box showing `640 x 480` until the Direct3D 11
  backend. **Since 2026-09-23 it is "Window size"**: 640 x 480 (2x) to
  2560 x 1920 (8x), `scale=` in `bof3x.ini`, `BOF3X_SCALE` for the game - the
  render target of a *window*. A borderless window ignores it and takes the
  largest multiple that fits the monitor (DIV-0036, the owner's rule).
  **Removed the same evening (DIV-0042):** the window resizes freely and the
  picture follows it; `scale=` only seeds the first window, and after that
  `bof3x.window` beside the dll keeps the last placement.
- **Renderer.** `0x5A5160` holds the only reference to the `Software Render`
  string; until 2026-09-23 which value was which was not established, and the
  entries read "Default" and "Alternate". **Now traced**
  ([`window-modes.md`](window-modes.md) §4a): `0` is the synthetic software
  record - Capcom's set-up takes `0x5A60E0`'s software branch through
  `0x5AA671` and the MMX probe `0x5A9A30` - and `1` the Direct3D HAL. The
  entries read "Direct3D (default)" and "Software". Only Capcom's set-up
  reads the line (`BOF3X_ORIGINAL=Display_Setup`); ours always draws with
  Direct3D 11 (DIV-0031). The owner's `bof3x.ini` said `renderer=0` on
  2026-09-23, so any all-original run since it was set has drawn with
  Capcom's software renderer. **2026-10-24 (issue 124): the box is gone** -
  both values draw with Direct3D 11 in play, so it offered no choice. The ini
  keeps `renderer=` (read, written back, and line 2 of `BOF3.CFG`), so an
  all-original reference run still pins it in a scratch ini.
- **Audio, input, key bindings.** No mechanism yet. Lines 3+ of `BOF3.CFG` are
  the obvious candidate for bindings and are still unread. *Since 2026-09-24
  input and key bindings are offered - the Controls dialog, §3 (DIV-0050);
  lines 3+ turned out to be the keyboard table
  ([`controls.md`](controls.md) §1). Audio is still not offered.*

## 6. Verified 2026-09-20 (the record of that day)

On this machine, llvm-mingw 32-bit build, against the owner's install:

- Dialog renders themed and DPI-correct; all labels fit (one was clipped on the
  first build and the string was shortened).
- No `bof3x.ini`, `BOF3.CFG` = `0`,`1` → dialog opens with Display = **Windowed**:
  the seed path. Before that fix the same run rewrote the file to `1`,`1`.
- Play → `bof3x.ini` written, `BOF3.CFG` unchanged (`0`,`1`), game starts.
- `display=fullscreen` over a four-line `BOF3.CFG` → line 1 becomes `1`, lines 3
  and 4 (`12 34`, `56 78`) pass through untouched.
- `show_launcher=0`, no flags → no dialog, game starts.
- `show_launcher=0` with `--config` → dialog opens, checkbox correctly
  unchecked; language combo holds 2 entries (overlays present); Exit closes it
  without starting the game and without writing.
