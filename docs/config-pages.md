# The Config screen's QoL and Cheat pages (DIV-0258)

**Status:** BUILT, SEEN IN CAPTURES, FIRST PLAY BY THE OWNER (2026-12-12). Section 5 says what was checked
and what was not. IDEAS I65; the owner's calls of 2026-12-12 (section 1).

Two options pages of ours on the game's Config screen, so that a player turns
a quality-of-life setting or a cheat on or off without leaving the game. The
launcher keeps every setting it has; the pages change twelve of them during play
and write the change to `bof3x.ini`.

## 1. The owner's calls (2026-12-12)

- The settings stay in the launcher. The game gets a way to change some of
  them during play.
- **QoL page:** smooth motion, the filter look, instant text, learnable skill
  names. The filter's three choices are named **PC / PSX / CRT**. SatPixie's
  own options stay in the launcher; only the look itself is chosen here.
  "Instant text" is today's Faster text switch (DIV-0158).
- **Cheat page:** EXP, zenny and faerie speed with the four choices
  **0 / 1 / 5 / 10** (the game has less room than the launcher's sliders),
  Perfect Steal, Perfect Learn, Enemy Info. Six rows fill the page, so the
  minigames' cheat (DIV-0188) has no row.
- A value that is none of the four choices (the launcher's 3) lights no
  choice, and stays until the row is moved.
- **Scroll rows** (the owner, 2026-12-24): Screen, EXP, Zenny and Faerie Spd
  show the value in effect alone, an arrow at each side, and left and right
  scroll through the values. The three multipliers so have every number 0 to
  10, as the launcher's sliders do; the four choices above are what they had
  before, and a value that lights no choice does not come up any more.
- A row that cannot change shows **"Disabled: xxx"** in place of its choices,
  xxx a short reason.
- The pages' words are English for now. Under the original Chinese there are
  no pages.
- **Buttons.** In play the Config screen has four: Quit, Init and one for
  each page that is not shown. The title menu's third row opens on QoL and
  has three: Quit, Init and the other page.
- These stay launcher-only: language, the suites, mods, the preset, `off=`,
  the graphics API, the cache folder, the solo character. *The wide picture
  was on this list until 2026-12-24 (the owner, on issue 409): it is the QoL
  page's Screen row now, [`live-picture-shape.md`](live-picture-shape.md).*

## 2. What the screen does

The Config screen is `ConfigScreen_Run` `0x460CB0` and its states, ours since
round fourteen ([`rest_4f.md`](rest_4f.md); the code is in
`src/game/core/title.cpp`). Its text is [`config-screen.md`](config-screen.md).

| Where the screen opens | Pages | Buttons | Opens on |
|---|---|---|---|
| The field menu's Config (`Game_Step` not 4) | Game (the game's own), QoL, Cheat | 4 | Game |
| The title menu's third row (`Game_Step` 4, `SaveMenu_Cursor` 2) | QoL, Cheat | 3 | QoL |
| New Game's options (DIV-0232; `Game_Step` 4, the cursor 0) | Config | Capcom's 2 | Config |

- **The button row** stays centred where the game's two buttons are: each
  added button moves the row 24 units left (the owner's call, 2026-12-12).
  The buttons' words are Game (the game's own page), QoL and Cht (the Cheat
  page; the owner's word, five letters crowd a button).
- **Top bar.** Left and right step through every button and wrap (the
  original flips between its two). A page's button shows that page; the hand
  stays, on the button that now opens the page left. Up enters the page's
  last row, down its first.
- **Init** on a page of ours sets that page's rows to the launcher's
  defaults (section 3). On the Config page it is the game's own.
- **Rows.** Left and right change the row under the hand, with the screen's
  own sound when the setting changed. The row under the hand is drawn large,
  as the game's rows are (DIV-0017).
- **The banner** has one line for each row and each page button. On a
  disabled row it says why.

The page shown is a value of ours (`config_pages.cpp`), in no quicksave. A
quickload into the open screen keeps the game's cursor byte, so the screen
brings the cursor inside the page shown.

## 3. The rows

| Page | Row | Choices | Setting | `bof3x.ini` | Takes effect |
|---|---|---|---|---|---|
| QoL | 60 FPS | Off / On | smooth motion, DIV-0230 | `interp=` | the next frame boundary |
| QoL | Filter | PC / PSX / CRT | DIV-0012 and DIV-0043 | `filter=` and `screen=` | the next frame boundary |
| QoL | Screen | 4:3 / 16:10 / 16:9 / 21:9, a scroll row | DIV-0041, [`live-picture-shape.md`](live-picture-shape.md) | `wide=` | the next frame boundary |
| QoL | Fast Text | Off / On | DIV-0158 | `text_speed=` | the next message |
| QoL | Auto Text | Off / Slow / Med / Fast | DIV-0265 | `auto_text=`, `auto_text_speed=` | the prompt on screen, its wait starting over |
| QoL | Blue Skill | Off / On | DIV-0179 | `unlearned_blue=` | the next skill name drawn |
| Cheat | EXP | 0 to 10, a scroll row | DIV-0045 | `cheat.exp=` | the next enemy that falls |
| Cheat | Zenny | 0 to 10, a scroll row | DIV-0045 | `cheat.zenny=` | the next enemy that falls |
| Cheat | Faerie Spd | 0 to 10, a scroll row | DIV-0243 | `cheat.faerie=` | the village's next read; a wait in progress is rescaled ([`cheats.md`](cheats.md) 9) |
| Cheat | Perf.Steal | Off / On | DIV-0046 | `cheat.steal=` | the next steal roll |
| Cheat | Perf.Learn | Off / On | DIV-0226 | `cheat.learn=` | the next learn roll |
| Cheat | Enemy Info | Off / On | DIV-0187 | `cheat.enemy_info=` | the next battle (the byte is written when an enemy is placed) |

Filter: PC is `filter=linear` with `screen=clean`, PSX `filter=point` with
`screen=clean`, CRT `filter=point` with `screen=satpixie` - the launcher's
Smooth, Sharp and SatPixie.

A scroll row's arrows are drawn by `PagesArrow` (`title.cpp`): four bars each,
one unit wide, so that their steps are the letters' own.

The labels are ten characters at most: the label column holds eleven of the
8-unit cells. "Perf." stands for the owner's "Perfect".

**Defaults (Init):** smooth motion off, PC, 4:3, Fast Text off, Auto Text off, Blue Skill off;
every multiplier 1, every cheat off. With DIV-0245's mod on, the faerie
speed's default is the mod's 5, written as `cheat.faerie=1` (the launcher's
slider at 1 leaves the speed to the mod).

### Disabled rows

| Row shows | When | The banner |
|---|---|---|
| `Disabled: Ranked` | the launcher's Protect ranked play box is on (DIV-0276): every Cheat row and Blue Skill | "Ranked play is protected." |
| `Disabled: Mod` | Perf.Learn while a mod's behaviour `ExamineAlwaysLearns` holds it on (DIV-0244) | "A mod sets this option." |
| `Disabled` | a row whose function is not ours in this start (a developer's `BOF3X_ORIGINAL`); the steal rolls in the hosted build, where the cheat is a patch of Capcom's code made at the start; `off=Cheat_StealAlways` | "Not available in this start." |
| `Disabled` | 60 FPS, Filter or Screen when the renderer refuses (`render::live`, `Widescreen_SetRefused`) | "Disabled: " and the renderer's reason |

The options column holds 16 of the 8-unit cells, so "Disabled: " leaves room
for six letters; a longer reason is in the banner alone.

With DIV-0245's mod on, the faerie speed has no choice 1: the launcher's 1
means the mod's speed, so 1 cannot be kept.

## 4. How it is built

- **`src/game/menu/config_pages.cpp`** (`src/game/config_pages.h`): the
  model - the page shown, each row's label, choices, state and banner line,
  the step a left or right makes, Init, and the write to `bof3x.ini`. It
  draws nothing and reads no input.
- **`src/game/core/title.cpp`**, the block "DIV-0258": the draw and the
  input, with the screen's own boxes, hand, sounds and fonts. Six functions
  of the screen ask the model first: `ConfigScreen_OpenRun` (the page the
  screen opens on), `ConfigScreen_TopBar`, `ConfigScreen_Rows`,
  `ConfigScreen_SlideOut` (the write), `ConfigScreen_DrawButtons`,
  `Config_DrawPanel`. With the pages off each is the original's.
- **The text.** A row's label and choices are in the 8 x 8 UI set a Latin
  layer appends at glyph `0xA00`, two bytes a character, as the screen's own
  rows are (`config-screen.md` 4); `title.cpp` encodes plain text into it by
  `tools/loc_build.py`'s rule (`small_char`). The banner and the page
  buttons are plain text through `Text_DrawAt`: a Latin layer's single-byte
  cells are the dialogue font's letters. So the pages need a Latin layer:
  `Lang_Latin()`. Under the original Chinese and `ja-JP` the screen is the
  original's.
- **The buttons.** `Menu_DrawButtonRowWith` (`menu.cpp`) draws button set
  6's verbs and then the pages' buttons with the same box, pieces and
  centring.
- **The setters.** `Cheats_Set` (`cheats.cpp`) for the six cheats;
  `render::live::SetLook` and `SetInterp` (`src/render/live_look.cpp`) for
  the look and smooth motion; the two switches `msgbox::g_text_faster` and
  `battle_actions::g_unlearned_blue` directly. Each start-up guard that
  stopped the game when a cheat's function was not ours now also forbids the
  row (`Cheats_Forbid`).
- **Achievements.** `Achievements_RankedLocked()` disables the rows;
  `Achievements_CheatChanged()` marks the session Casual when a cheat goes
  on, once, as a start with a cheat on does.
- **`bof3x.ini`.** At the screen's closing, for each key changed: the first
  line `key=...` is replaced, or a line is added at the end; every other
  byte is kept. Written to `bof3x.ini.new` and moved over the file. Not
  under `BOF3X_INPUT` or `BOF3X_RECORD`; not when the file is absent (a
  start without the launcher), but on Android the file is made. The file is the one beside the game program.
- **The switch.** The code name `ConfigPages` (`BOF3X_OFF`, the ini's
  `off=`), armed after every module's self-test (`config_pages::Arm`), so
  `rest_4f`'s fuzz compares Capcom's Config screen with the pages off. The
  entry's tier is Extension, so the presets "As shipped" and "Repaired"
  turn the pages off.

## 5. Checked, and not

2026-12-12, Windows, the 32-bit build (`cmake --preset i686 -B build-look`),
a clean copy of the four launcher files in `C:\Users\kerok\bof3x-runs\cfgpages\L`,
`--game` the main checkout's `bof3`:

- The build: `bof3x.dll`, `bof3x.exe` and both launchers link.
- `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW=rest_4f,config_pages,rest_2f`, hosted:
  exit 0. `rest_4f`: 212,000 rounds over 53 functions, 0 mismatches - with
  the pages not armed, the Config screen's functions are the original's.
  `config_pages self-test`: the ini's line edit and the multipliers' steps.
  The log's line `DIV-0258 ... not under this language` (the run has no
  language layer).
- `tools/ledger_check.py` (258 entries, 0 errors), `ledger_switches.py
  --check` (0 errors), `ledger_registry.py` (the header written again), and
  the presets' reference rows written again (`tools/launcher_host/presets_*.tsv`:
  "As shipped" and "Repaired" turn `ConfigPages` off).

**Not done:**

- **Seen in captures, the same day** (the exe host, `en-US`, 4:3, the root
  `C:\Users\kerok\bof3x-runs\cfgpages`, recipes `pages_title` and
  `pages_play` there): the title's third row opens on QoL with three
  buttons; the field menu's Config has four; each page's rows, the large
  row under the hand, the banner lines, the page swap by button, and the
  steps 60 FPS Off to On and EXP 1 to 5 drawn. Two faults found and fixed:
  the large draw of the digit 0 ended the game (its UI code holds a 0 byte;
  `PagesBig` now builds the large text from the characters), and the button
  "Config" ran past its box (the button is now "Game").
- **The owner's play, the same day** (the build of `6c4052f4` in `game\`,
  the play ini: SatPixie at the start, `unlearned_blue=1`, RetroAchievements
  on, `ranked=0`). Confirmed, in the owner's words "I can confirm all those
  4": CRT left and chosen again in play keeps the SatPixie options; a row
  changed in play is the launcher's value at the next start; Blue Skill
  shows On at the start; a cheat turned on gives the Casual notice.
- Not seen: a disabled row; the wide pictures; French and German; the
  controller row's place (it is on the Game page only); Init on a page.
- No setting was changed during play: not a cheat, not the text speed, not
  the look, not smooth motion (`render::live` was built and linked, never
  run). No `bof3x.ini` was written by the game.
- The full hosted suite (`BOF3X_SHADOW='*'`) and the exe host's self-test
  were not run; `tools/launcher_host`'s `config_tests` was not built.
- Linux, Android and the 64-bit build were not built.

## 6. Open

- **No play yet.** Every layout number is the original screen's; the owner
  tunes by eye off a capture.
- **Recorded routes.** A route that presses left or right on the Config
  screen's top bar plays differently with the pages on (four buttons, not a
  flip between two). Such a route runs with `BOF3X_OFF=ConfigPages`, or is
  recorded again.
- **The launcher's presets.** A preset that sets a key at launch (for
  example `filter=`) wins at the next start over what the page wrote.
- **A variable set by hand.** The game cannot tell a variable the launcher
  set from one a developer set, so no row is disabled for it; the page
  shows the value in effect and writes the ini.
- **RetroAchievements.** The client's side of a cheat turned on in play was
  not read (the set is played in casual mode).
- **The per-entry amendments.** DIV-0012, 0043, 0045, 0046, 0158, 0179,
  0187, 0226, 0230 and 0243 still say that their setting is read at the
  start; DIV-0258 names them.
- **Other languages.** French and German show the English words. Japanese
  and Chinese have no pages.
- **The minigames' cheat** has no row.
- **CRT's parameters.** The launcher sends `BOF3X_SATPIXIE` (the player's
  SatPixie options) only when the start's look is SatPixie
  (`src/launcher/config.cpp`). CRT chosen in play after a start with another
  look uses SatPixie's default parameters until the next start.
- **F7** (a second display set-up) keeps the filter chosen in play; not seen.
- **The presets.** The entry is an Extension, so "As shipped" and
  "Repaired" turn the pages off. The owner's call, 2026-12-12: "Keep them
  off in repaired".
