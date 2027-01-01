# Scripted input: walking the game to a screen unattended

**Status:** WORKING (verified 2026-09-21; extended 2026-09-23 with recorded
routes, §5a, 2026-09-24 with captures the game writes itself, §3, and
2026-09-26 with recipe saves swapped into slot 0, §1a)

The owner asked for a way for an agent to reach menus and screens while nobody
is at the keyboard, and to capture them. This is it: a **recipe** of pad
presses played *inside* the game by `bof3x.dll`, counted in the game's own
frames, and a driver that launches the game with one and saves the window at
each `shot`. Built 2026-09-21. It reached the title menu, every row of the
Config screen, a save's load, the field and every slot of the field menu's top
bar on its first day, and it produced the DIV-0010 A/B the handoff had been
waiting on for the owner (§5).

## 1. How to run one

```
python tools/input_run.py tools/recipes/config_screen.txt --out analysis/shots/config --lang en-US
python tools/input_run.py tools/recipes/field_menu.txt --out analysis/shots/menu --lang en-US --original "D3d_DrawSprt"
```

`--lang` sets `BOF3X_LANG` (an overlay tag, `en-US`; the 29 recipes recorded under the bare `BOF3X_LANG=en`, the US text before the tags of 2026-10-08, play under `en-US` and their header comment says so since 2026-10-10). The bare `en`, `fr`, `de`, `ja` are retired (DIV-0005): `--lang en`, `--env BOF3X_LANG=en` or a launcher `bof3x.ini` saying `language=en` stops the runner before it launches, naming the tag. `--original` sets `BOF3X_ORIGINAL`, `--env K=V`
sets anything else. Output: `OUT/NAME.png` for every `shot NAME`; `mark`,
`peek` and `until` lines echoed; exit 0 when the recipe says `done`. Since
2026-09-24 **the game writes each shot itself** (`BOF3X_SHOT_DIR`, set to
`--out`; `render::SaveFrame`): the render target as drawn, at the target's
size - the window's client under DIV-0042 - before the present's scaling and
any look, whatever covers the window (§3). The runner converts it to PNG and
falls back to grabbing the window's client area from the screen only when
the file is missing. **`--no-front`** leaves the window's z-order alone:
DIV-0033 keeps the game running unfocused, so a recipe can play while the
machine is in use. Without it the runner still pulls the game to the front
every half second, as `attract_run.py` does, and the keyboard and mouse are
best left alone.

(As first written, 2026-09-21: the game had to be windowed, the shot was a
screen grab of the 640 x 480 client, and the machine had to be left alone
for the run.) Shots land in `analysis/`, which is gitignored: they are
pictures of Capcom's game and are never committed.

Routes can also be **recorded by playing** (`BOF3X_RECORD`, §5a) and played
back as recipes; the owner's `shop.txt` was the first.

**New Game's screens are off in every run** (2026-11-14, the New Game round,
[`new-game-round.md`](new-game-round.md) 4c-RT). The round puts a name
screen and the options screen between the title's New Game and the game
(DIV-0231, DIV-0232), so a route that presses New Game would meet two
screens it was not recorded with. `input_run.py` adds `NewGameNameEntry`
and `NewGameOptions` to `BOF3X_OFF` after the `--env` loop: it keeps a
caller's `BOF3X_OFF`, or else the launcher folder's `bof3x.ini` `off=` (an
environment `BOF3X_OFF` replaces the ini's whole), and leaves a name the
caller lists already, as off or as `-Name`, as written. It adds only the
names the launcher folder's build knows (read as NUL-ended strings in its
`bof3x.dll` or `bof3x.exe`), so the old side of an A/B against a build from
before the round gets nothing added. A recipe about the screens carries the
header line `# screens new-game` (the game's parser reads it as a comment),
or the run passes `--new-game-screens`; the runner then prints that the
screens are as the build has them. `CommuNameGrid` (DIV-0233) is not in the
list: no recorded route enters the faerie village's renamer. An environment
`BOF3X_OFF` also replaces a preset's names; the harness launches ini-less
(`--no-config`), so no preset is in play there. `abc_run`'s run meta records
the environment before `input_run.py` adds the names; `input_run`'s own
run-times line has them.

The routes about the screens (`tools/recipes/`, each with the header): `newGameName.txt` (the name
screen, three letters, Start, the options, the opening's battle; `en-US`
and `ja-JP`), `newGameOriginal.txt` (the original Chinese: no name screen,
the options, the battle), `newGameBlankName.txt` (Start with no letter: the
default name kept), `newGameQuit.txt` (the quit label on the US page, the
title, the name screen again; for the US grid only). They wait on
`Game_Step` `0x66C7EA` == 2 and `SaveMenu_FlowState` `0x6BDF86` (3 is the
input step) and reach the battle on `Game_Mode` `0x66C7E8` == 5 by `seek`.

Recipes in `tools/recipes/`:

| Recipe | What it reaches | Frames |
|---|---|--:|
| `title_timeline.txt` | no input; a shot every 60 frames from launch | 601 |
| `config_screen.txt` | title menu, then Config with the cursor on each of its seven rows | 838 |
| `field_menu.txt` | the `adult_ryu` save loaded, the field, the menu, each top-bar slot | ~1,400 |
| `battle_commands.txt` | NEW GAME, the opening scene's dialogue, its scripted battle; each command of the cross held, the skill list opened, the skill used | ~3,200 |
| `menu_screens.txt` | `adult_ryu`, into Items, Ability, Equipment, Tactics and Status and out again, each checked on the menu state | ~1,700 |
| `field_view.txt` | `adult_ryu` loaded to its field; four shots of the view, 45 frames apart | 1,400 |
| `camera_rotate.txt` | `adult_ryu` loaded to its field; R1 held with left, then right (60 frames each, the view turns about 31 degrees and springs back on release), R1 alone, left alone, L1 with left - the camera branch of `AreaMap_Frame` (docs/map-layers.md) | 1,850 |
| `attract_cycle.txt` | no input; the attract sequence, a shot every 200 frames from 1,530 to 12,330 (each shot holds 30 frames) | 14,150 |
| `shop.txt` / `shop_ab.txt` | recorded (§5a): the `town` save, the item and weapon shops, the inn, the save menu; `_ab` has a shot every 90 frames | 3,157 |
| `worldMapAndAreaTransition.txt` / `_ab.txt` | recorded by the owner 2026-09-23: `town`, out of the town to the world map (Yraall Region, two place plates), into an area, the map again, two adjacent areas ([`world-map.md`](world-map.md)); `_ab` has a shot every 60 frames | 2,143 |
| `combat.txt` / `combat_ab.txt` | recorded by the owner 2026-09-23: the `combat` save (an F12 save in the field), a few steps, a random encounter, the fight - the command cross, a spell, a heal, a steal attempt, the item list - to "You won the battle!"; `_ab` has a shot every 60 frames. **Deterministic**: two playbacks under our build, 43 of 43 captures identical, the encounter at the same frame and the same damage every turn (`analysis/shots/combat_a`, `combat_b`) - the exe imports no `srand` or `time`, so the CRT's `rand` starts from its fixed seed, and the encounter test counts steps ([`event-ops.md`](event-ops.md), `Field_EncounterDue`). The battle start the handoff was waiting for. | 2,620 |
| `worldmap_sliver.txt` | the route above (`town`) cut at frame 1260 with one shot on the map - a one-minute check of the compass needle (DIV-0044) | 1,260 |
| `f9ExitMode.txt` | recorded by the owner 2026-10-11 morning: the `eldritchGene` save, the title to the load screen and slot 0, then F9 four times - during the load (the pause, then `Game_RestartFlag` back to the title) and on the title (the pause, then `Game_QuitFlag`: the program ends) - as `hold f9 4` / `wait 42` where the recording had `wait 168`, and `quit`. The one recipe that ends in a normal exit: run it with `--env BOF3X_STACKWATCH=1` for the stack's exit line ([`crt-startup.md`](crt-startup.md) 11.4). Replayed the same morning: `done` at 404, three times | 404 |
| `eldritchGene.txt` / `_ab.txt` | recorded by the owner 2026-10-10 evening: the `eldritchGene` save (slot 0 as of 2026-10-08 22:02), the scene's dialogue to a gene stone's pedestal - a glowing sphere over a stone altar - and the words that send the party to town; recorded for two defects, D242 (the gene clipped by the floor) and D243 (no light rays before the flash); `_ab` a shot every 300 frames (11). Replayed the same evening: slot 0 loaded, done at 3,547 | 3,547 |
| `angelTowerSkip.txt` | the `angelTowerNatural` save: a fight, an escape, the door, the corridor behind the ledge, the fall to area 85 ([`angel-tower-ledge.md`](angel-tower-ledge.md) 12). `done` by default; under `BOF3X_OFF=AngelTowerSkip` the corridor has no fight and the recipe FAILS there, which is the control's answer. Pokes the formation, the battle order and the step counter | 5,796 |

## 1a. Recipe saves: slot 0 is swapped for the load (2026-09-26)

The owner asked for the game's slots back: the menu recipes had loaded slot
5 and the routes slot 3, and those slots could not be played in without
breaking the recipes. Now **a recipe's save lives in `tools/recipe_saves/`**,
named by a header line the game's parser reads as a comment:

```
# save adult_ryu        -> tools/recipe_saves/adult_ryu.DAT
```

`input_run.py` (`tools/recipe_saves.py`, `Slot0`) renames the owner's
`BISLPS00.DAT` into `bof3/.recipe_slot0/`, copies the recipe save in as slot
0, launches - and **hands slot 0 back the moment the game has loaded it**:
`LoadMenu_Read` (ours, `src/game/save_menu.cpp`) logs `save loaded slot 0`
when the checksum passes, the runner sees the line, removes the copy and
puts the owner's file back while the game runs on. A loaded game reads the
file no more (the owner's point): the block is in memory, and the file is
only opened again by a save menu's listing - **and a route that opens one
reads the owner's slot 0 there, not the recipe save** (found 2026-10-05 by
the state hash on `shop.txt`: the inn's save prompt at recipe frame 2957
re-reads the summaries, so ours showed the owner's `BISLPS00.DAT` where
Capcom's side, which never logs the load and so keeps the recipe save to the
end, showed the recipe's - the one route of ten that "differed" for a week,
[`state-hash.md`](state-hash.md) section 5). `--slot0-hold` keeps the recipe
save in place until the run ends; an A/B of any route that lists the saves
wants it on both sides. If the line never comes - a
failed load, a crash - the hand-back happens when the game has exited,
whatever the run's end (`with`). Either way **the recipe save itself is
never changed by a run**, and anything the recipe saved over slot 0 before
the hand-back goes with the copy.

So every recipe that loads a save **opens slot 0**: the hand-written ones
replaced `press down x5` with `wait 60`, the recorded ones their three downs
with a `wait` of the same frames, so no frame moved (the `_ab` files were
regenerated with `recipe_shots.py`: 3,157 / 2,143 / 2,620 frames and 35 / 35
/ 43 shots as before, the only lines changed the downs). A recipe with no
`# save` header - the title recipes, NEW GAME - leaves slot 0 alone;
`--save NAME` overrides the header, `--no-save` skips the swap.

Details that matter:

- **The backup leaves the saves' directory.** `Save_ListFiles` matches
  `BISLPS??.DAT` with `_findfirst`, which also sees 8.3 aliases, and its
  table is unbounded ([`save-files.md`](save-files.md) §2); a
  `BISLPS00.DAT.bak` beside the saves is not safely invisible to it. A
  subdirectory of the game directory is, and it keeps the lock with the
  game rather than the checkout, so worktrees running against the main
  checkout's `bof3/` share one lock. A worktree also finds the saves
  beside that game directory (`../tools/recipe_saves/` of it), or under
  `BOF3X_RECIPE_SAVES`.
- **Runs queue on the lock, not on each other.** `.recipe_slot0/lock.json`
  names the run holding slot 0 (pid, recipe, whether slot 0 existed). A
  second run waits for the hand-back - about a minute from launch, the logo
  videos and the title - then swaps its own save in; `--slot0-wait` bounds
  the wait (300 s). A lock whose pid is gone is a run that died: the backup
  goes back first. `python tools/recipe_saves.py restore` does that by hand;
  `list` shows the saves, which recipes use each, any lock, and every
  `BOF3.exe` up with whether it is scripted.
- **The player's game is never swapped under.** An unattended game marks
  itself: `dllmain.cpp` creates the event `Local\bof3x_unattended_<pid>`
  when `BOF3X_INPUT` or `BOF3X_SELFTEST_ONLY` is set, and the runner opens
  it per `BOF3.exe` it finds. One without the marker - the owner's game,
  a `BOF3X_RECORD` session - refuses the swap, since that game read its slot
  list at start-up and may open a save menu on the file. Scripted games and
  headless self-tests are never waited on. `--slot0-shared` overrides the
  refusal.
- **Two things a recipe must not do after its load**, now that the owner's
  file is back under it: save into slot 0 from the save menu, or press F12
  (`Save_QuickWrite`, always slot 0) - both would write over the owner's
  save. None of today's recipes save at all (`shop.txt` opens the save menu
  and leaves), and playback sends pad words, never F12. A recipe that
  captures a save menu shows the owner's slot 0 in it, not the recipe's.
- A save's contents do not encode its slot - the converted saves of
  [`save-interchange.md`](save-interchange.md) loaded from whichever slot
  they were written to - so `import SLOT NAME` is a plain copy, and the
  three saves in use (`adult_ryu` from slot 5, `town` from slot 3, `combat`
  from slot 0) were copied on 2026-09-26 without re-saving. The first run of
  each recipe under the swap is still owed
  ([`tools/recipe_saves/README.md`](../tools/recipe_saves/README.md)).
- Save files are game data: `tools/recipe_saves/*.DAT` is gitignored, and
  a checkout without them fails before launch with the `import` line to run.
  The log line and the marker event are instrumentation, like the tracer's:
  no ledger entry, nothing of the game's changes.

## 2. How it works

`src/hook/input_script.cpp`. With `BOF3X_INPUT` set to a recipe file, one call
is re-aimed: WinMain's call of `Input_Latch` at `0x4FCDDE`. Ours calls
Capcom's latch - the devices are polled and re-acquired exactly as they would
be - and then, while the recipe plays, overwrites pad 1's three words:
`Input_Held` `0x7E1BE8`, `Input_Previous` `0x7E1BEA`, and `Input_Pressed`
`0x7E1BEC` as `(previous ^ held) & held`. **The real keyboard is ignored
until the recipe ends**, then handed back. Since 2026-11-15 that holds for
the key bytes too: `Key_State` (`0x7DE828`), which Capcom's latch fills from
DirectInput's background keyboard, is cleared after each latch while the
recipe plays - and after its end as well in a state-hashed run - so what is
typed on the machine during a run leaves nothing in the game's memory
(known-defects D420).

Two facts from the disassembly decided the shape (both in `symbols.toml`,
2026-09-21):

- **The latch is not once a frame.** WinMain calls it on every pass of its
  message loop, and while the window is inactive the loop spins there without
  running a frame (`0x4FCE16` jumps back). So the recipe does not count latch
  calls: it advances when `Frame_Counter` `0x937F94` changes - incremented at
  `0x4FCFE5` once per frame run - and writes the three words from its own
  previous and current word, so a latch repeated inside one frame rewrites the
  same values instead of losing the edge in `Input_Pressed`.
- **The bit layout is the PlayStation pad's**, read out of `Pad_Read`
  `0x5A9700` and the default key table `0x66C648`: `0x1` L2, `0x2` R2, `0x4`
  L1, `0x8` R1, `0x10` triangle, `0x20` circle, `0x40` cross, `0x80` square,
  `0x100` select, `0x800` start, `0x1000` up, `0x2000` right, `0x4000` down,
  `0x8000` left. That settles the question `Input_Held`'s note had left open,
  and makes `Field_CopyInput`'s exchanged bits the four directions by
  measurement rather than analogy.

Recipe frame 0 is `Frame_Counter` 0 - the first frame of the main loop, after
the logo videos - and the game is deterministic from launch
([`attract-mode.md`](attract-mode.md)), so a recipe lands on the same frames
every run: `field_menu.txt` met its two `until`s at frames 800 and 1,112 on
two runs out of two.

**Why it is not a divergence.** Nothing is patched unless `BOF3X_INPUT` is set,
and then nothing of Capcom's is replaced - the latch runs, and only its output
is overwritten. It is instrumentation, like the call tracer: no ledger entry,
and it cannot move the frame hash of a run that does not set it.

## 2a. A recipe's buttons are the PC's, on every install (2026-10-18)

The owner, 2026-10-18: the routes are recorded "in PC/JPN defaults", and the
harness converts them "to the loaded disc defaults". Since the button round
(DIV-0134, [`button-sigma.md`](button-sigma.md)), a Western PSX or PSP-EU
disc-only install boots with its own release's Config, so confirm is cross
there. Before this, every owner route sat on the title on those installs.
On 2026-10-18 `whelpBoss` ran all 13,181 frames at mode 1 area 0 on
`psx-eu` and `psp-eu`, and the harness reported each as `done`.

**The rule** (`sigma::RecipeToPad` / `PadToRecipe`, `src/input/sigma.cpp`):

- **The release's words stand.** A literal button in a `press`, `hold`,
  `seek` or `shot` is pressed as `M_R` of it (the release's button for the
  same Config line). This holds from the moment StartConfigBySource writes
  the release's starting words: `Boot_Task`'s defaults, or the Start-held
  reset of `LoadMenu_Apply`.
- **A save's words are loaded.** Every button is pressed as recorded. The
  same save carries the same words on every install, so after the load the
  PC and the disc install hold one Config.
- **A rebind** (the Config's Controller panel) keeps whichever state is in
  force. It swaps two lines' buttons, and both sides do so on the same
  lines.

The translation is computed when each step starts. Steps that change it
are logged: `input line N: buttons 0x0020 pressed as 0x0040 ...`, plus a
`sigma ...` line at each change of state. `@ADDR` buttons are not
translated, because they read the live Config already. The d-pad, start,
select, L2 and R2 are the same on every release and pass through. The
recorder (`BOF3X_RECORD`) applies the inverse, so a route recorded on a
disc install is written in the PC's terms too.

**Why not a test on the live words.** The recipe save `adult_ryu`'s nine
words are exactly the PlayStation West's defaults (Speak cross, Move
circle, Menu square, Action triangle), and its routes were recorded on the
PC under them. "The words equal the release's defaults" would therefore
translate those routes on a Western install and break them. The rule
follows the writers instead.

**Identity on a Japan install** (the PC, PSX-JP, PSP-JP, the owner's play
install): no PC run, no reference and no state hash can move. With
`BOF3X_ORIGINAL=StartConfigBySource` the boot words are Japan's and nothing
is translated either.

**Measured** (2026-10-18, the unmodified `whelpBoss.txt`, the eu set, root
`C:\Users\kerok\ab88`):

- **`psx-eu`:** the three circles before the load (lines 10, 12 and 14)
  were pressed as cross. The load logged "pressed as recorded from here",
  and the run reached area 10 (the bedroom) by frame 13,170, as the PC run
  does.
- **`psp-eu`:** the same three presses as cross under PSP-EU's (S) words,
  then as recorded from the load, and area 10 by frame 13,170.
- **`pc-en150`:** no translation line, and it reached the same place. Its
  music log is identical, line for line, to the run before the change.
- **The disc runs' music:** both disc runs' music logs from frame 9,127 on
  equal the PC's, call for call (issue #88's dream included).
- **The `sigma` self-test:** not re-run (the change touches no table it
  checks).

**Limit.** A route that saves under the release's starting words and later
loads that save in the same run gets the release's words back from the
load, yet presses as recorded. No route does this today.
`balioAndSunder_2` saves to slot 6, but every run loads its save from
`tools/recipe_saves`.

## 3. The recipe language

One step per line; `#` starts a comment; buttons join with `+`
(`cross+right`).

| Step | Does |
|---|---|
| `set hold N` / `set gap N` | frames a press holds / is released after (defaults 4 and 8; apply to later presses) |
| `wait N` | N frames, nothing held |
| `press BUTTONS [xK]` | K times: hold, then release |
| `hold BUTTONS N` | N frames held, no release after |
| `seek BUTTONS ADDR TYPE OP VALUE [max K]` | press BUTTONS until the condition holds, checking before each press; K presses (default 16) without it FAILS the recipe. For cursors that remember where they were: `seek right 0x929F05 u8 == 0` |
| `until ADDR TYPE OP VALUE [timeout N]` | nothing held until true, checked once a frame. TYPE `u8`/`u16`/`u32`; OP `==` `!=` `&` (any bit) `!&` (no bit). A timeout (default 3,600) FAILS the recipe and hands the pad back |
| `shot NAME [N [BUTTONS]]` | hold BUTTONS (default nothing) for N frames (default 30) - the battle's command cross shows a command only while its direction is held - then **freeze** the game until the driver has the picture (below). The picture is the frame presented as the hold ends: one exact frame, the same on every run |
| `peek ADDR TYPE [LABEL]` | log a value |
| `music TRACK [FRAMES]` | the game's `Music_Play(TRACK, FRAMES)` (default 8, the faerie village's music menu's) called at this frame through the original's entry, logged `input music T (fade F frames)`: a chosen song heard through the engine's own path (2026-10-13, [`wav-dump.md`](wav-dump.md) 4b) |
| `mark TEXT` | log a line |
| `links` | log every area's link list as the running image holds it (`Area_Descriptors[0..199]` `+0x20` / `+0x30`, an indirect link's alternatives from `+0x24` / `+0x28`, [`area-entry.md`](area-entry.md) 1): `input link A.I cells X,Z zN -> area D x .. z .. flags ..`, every pointer checked before it is followed. Reads only (2026-10-25, [`door-sweep.md`](door-sweep.md)) |
| `door X Z` | a **harness** step: `Area_LinkAt(X, Z)` through the original's entry and, when it found a link, `Field_Request = 5` - the two calls `Field_LeaderStepLands` makes on a link cell - logging the pending area, cells, flags and the track `Area_PickMusic` chose (`input door X,Z in area A: to area ...`, or `no link`). No player reaches an area change this way; a recipe with one is not a route ([`door-sweep.md`](door-sweep.md)) |
| `goto AREA X Z FLAGS` | a **harness** step: `Field_ChangeArea(AREA, X, Z, FLAGS)` (X, Z 16.16) through the original's entry - the funnel a save's load and every scripted change use - to stand the party in an area ([`door-sweep.md`](door-sweep.md)) |
| `battle ID` | a **harness** step: `Field_StartEventBattle(ID)` (`0x4410B0`, ID a byte) through the original's entry, as the scenario code begins an event battle; logs `input battle id N in area A`. The fight's enemies are the field actors tagged with its encounter row's slots, so the scene's actors must already be placed ([`boss-sweep.md`](boss-sweep.md)). The tagged actors (`Sprite_Objects` type `+6` 7, the slot `+0x9E`) are logged with the step; with none in the field the step **refuses** - logged, the recipe FAILS - since the fight would be empty (an empty fight pressed into crashes ours, boss-sweep.md 5.1); `battle ID any` stages it anyway (2026-10-28) |
| `place X Z ID` | a **harness** step: `Party_PlaceForBattle(X, Z, ID)` (`0x532ED0`, X, Z 16.16) through the original's entry - the members stood at the event battle ID's formation round (X, Z), the fight's centre `0x903780` / `0x903784`, as a scene's code does before its battle call; logs `input place x .. z .. for battle N` ([`boss-sweep.md`](boss-sweep.md) 7) |
| `watch ADDR LEN NAME [shot]` / `watch off` | from this step on, LEN bytes (1..64) at ADDR compared at every new frame, each change logged `input watch NAME OLD -> NEW recipe frame F` (the bytes in memory order, hex); with `shot` the frame is also written to the shot directory as `wFFFFFF.bmp` (the picture presented before the latch that saw the change; every frame is drawn while such a watch is on). Up to 64; `watch off` ends them all. Reads only, costs no frame: a route with watches added plays its inputs unchanged (2026-10-28, [`boss-sweep.md`](boss-sweep.md) 7) |
| `view X Z` | a **harness** step: the camera's focus `Field_Kind2X` / `Field_Kind2Z` = X, Z (16.16) and `Field_ViewReset` (`0x56F670`) through the original's entry - the view rebuilt there at once, as a scene does before a battle it frames (`scena_sc13.cpp`, chapter 14's run at step 0x19). A poke of the two words alone leaves the view stepping toward them, and a battle begun then never set up its enemies (boss-sweep.md 7.2, trial 1) (2026-10-28) |
| `every N` | from this step on a frame every N recipe frames written to the shot directory as `tFFFFFF.bmp`, as `BOF3X_SHOT_EVERY` does from the start (and in its place); `every 0` stops. No frame of its own (2026-10-28) |
| `hold KEY N` / `key KEY [N]` | a **keyboard** key - `f1`..`f12`, `escape`, `enter`, `space`, or a virtual-key number - held N frames (`key` alone: one): `WM_KEYDOWN` posted to the game window as the step starts, `WM_KEYUP` as it ends, the press as `Game_WndProc` sees a player's (2026-10-11). `key KEY 0` (2026-10-24) posts the press and its release and costs no frame: the frame's pad word is the next step's. The recorder writes F1..F11, and any key that ends a pause, in that form (section 5a); routes recorded before then have their F-keys added by hand, in the owner's form `hold f9 4` / `wait 42`. While the game is paused (F9) WinMain skips the latch; the recipe still advances a step per frame (`InputScript_PausedLatch`, its pad words dropped), so `hold f9 4` / `wait 42` / `hold f9 4` is a pause of 46 frames. **Since 2026-11-18** (the Linux round's wave 2, group I1; `src/hook/input_script.cpp` `KeyDown` / `KeyUp`): on SDL's window (the default, DIV-0238) the press is put in the window's own queue (`game_window::QueueKey`, lParam 1), which the loop's message step right after the latch hands to `WinGame_Key` - where the posted `WM_KEYDOWN` reached it before - and the release has no call (it never reached anything the game reads); on the Win32 window (`BOF3X_OFF=WindowSdl`, `BOF3X_ORIGINAL=Game_WndProc`, Capcom's WinMain) `WM_KEYDOWN` and `WM_KEYUP` are posted as before (`os::PostWindowKey`). A key that cannot be queued or posted stops the run (`Fatal`), where a failed `PostMessageA` went unnoticed |
| `quit [timeout N]` | the game is expected to exit now (F9 twice on the title): the process ending with this step current - or with a key step current whose next step past waits, peeks and marks is `quit`, since F9's second press quits on its key-down - logs `done` from `DllMain`'s detach; N frames (default 600) without an exit FAIL the recipe. An exit with any other step current logs `FAILED` with the line. `input_run.py` reads the log once more after the process is gone, so the detach's line is seen |
| `end` | stop |

**Frozen shots** (2026-09-21). `input_run.py` sets `BOF3X_SHOT_WAIT`. At the
end of a shot's hold the latch - the top of WinMain's loop, where the last
frame built has just been presented and the next has not begun - logs `input
shot NAME recipe frame F frozen` and waits on the event
`Local\bof3x_shot_<pid>` until the driver has grabbed the window and set it (3 s
at most: Windows ghosts a window that pumps nothing for 5). The DIV-0022 clock
stops meanwhile (`GameClock_Pause`), so the frame deadline has no debt to
replay and the frames after a shot are presented as any others. Before this,
the driver grabbed 0.4 s after the log line while the game ran on: two runs
of `attract_cycle.txt` then differed in 34 of 55 shots, the mine-cart scene a
camera step apart and the title's prompt at another point of its blink.
Frozen, two runs of all ours agree in **55 of 55** (`analysis/shots/frozen_a`,
`frozen_b`). Without `BOF3X_SHOT_WAIT` - a recipe run by hand - a shot is
logged as its hold starts and nothing waits. With `BOF3X_ORIGINAL=Game_Clock`
the freeze still works, but the pause is replayed unrendered afterwards, and
the log says so.

**`BOF3X_POSELOG=1`** (2026-10-25, instrumentation, no ledger entry): every `Sprite_SetAnimationAt`
and `Sprite_SetFrameQueueUpload` on a party member's sprite (Party_Members) - the frame, the trio slot, the
animation, the frame entry's three bytes, the sprite's flags, type, facing, draw flags, texture slot
and row, flip, column, animation, bank data and script pointers - every VRAM upload the flush makes
(rect, kind, record), and every cell-texture build and free (entry, cells, VRAM footprint) as
`poselog` lines in `bof3x.log` (`src/game/sprite_pose.cpp`, `gfx_flush.cpp`, `d3d_draw.cpp`); it is
how D360 was traced to the cell-texture cache (DIV-0181).

**`BOF3X_EFFECTLOG=1`** (2026-10-25, instrumentation, no ledger entry): every `Effect_Spawn` /
`Effect_SpawnAt` and every effect object's first run - kind, parameter, slot and frame - as
`effect` lines in `bof3x.log` (`src/game/rest_2b.cpp`, `frame_callees.cpp`); it is how the
dragon-zombie scene's puddle was traced to kind 0x51 (DIV-0125's amendment). The first-call
tracer cannot see our own code, so this is the scene-effect census.

**The game writes its own captures** (2026-09-24; since 2026-10-12 also `BOF3X_SHOT_EVERY=N` with `BOF3X_SHOT_DIR`: a `t<FRAME>.bmp` every N recipe frames, logged `input frame tNNNNNN saved mode M area A`, no input or frame moved - [`abc-harness.md`](abc-harness.md) 3). `input_run.py` sets
`BOF3X_SHOT_DIR` to its `--out` directory, and at each shot the DLL writes
`NAME.bmp` there itself - the render target read back through a staging
copy (`render::SaveFrame`, `src/render/render_d3d11.cpp`): the frame as the
game drew it, at the target's size, before the present's scaling and any
look, whatever covers the window. The runner converts it to `NAME.png` and
falls back to a screen grab only when the file is missing. With `--no-front`
the runner never touches the window's z-order: DIV-0033 keeps the game
running unfocused, so a recipe can play while the machine is in use. Checked
on the Config recipe: 8 of 8 shots "from the game" with the window in the
background, `analysis/shots/capture_check`. **F11** writes the same frame by
hand, `bof3x-frame-<Frame_Counter>.bmp` beside the DLL, "Frame saved" on
screen. Captures made this way are the target's size (the window's client
under DIV-0042), so an A/B needs both sides made the same way.

**The game writes its own audio too** (2026-10-13): `BOF3X_WAV_DIR` (`input_run.py --wav DIR`) writes
the mix the game hands DirectSound - music and effects - to `DIR\<n>_<label>.wav`, clocked by the logic
frames, so two runs of a recipe line up second for second; `tools/wav_diff.py` says where two differ
([`wav-dump.md`](wav-dump.md)). Instrumentation like the shots: no ledger entry.

BUTTONS is a PSX button name (`up down left right cross circle square triangle
l1 l2 r1 r2 start select`) or **`@ADDR`**, the u16 at that address when the
step starts. That exists for the field's button assignments, which are part of
a save (§4): `press @0x903584` opens the menu whichever shape the loaded save
gave it. A parse error, or an address that is not mapped, stops the game at
start-up with the line number (`Fatal`).

Anything worth waiting on is better as `until` than as `wait`: a wait is only
as good as the load time it was measured against. The ones known so far:

| Address | Type | Meaning |
|---|---|---|
| `0x66C7E8` | u16 | field task mode: 2 field, 3 menu, 4 seen during a talk, **5 battle**, 11 after Start in save 5's area ([`menu-screens.md`](menu-screens.md) §1; mode 5 is what the mode-2 handler's request 3 sets, `0x495A4A`, and what the new game's battle showed) |
| `0x929F00` | u8 | menu state, 1 = top bar ([`menu-screens.md`](menu-screens.md) §1) |
| `0x929F05` | u8 | the menu's top-bar cursor, from 0: Items, Ability, Equipment, Tactics, Status, Config, Camp. **Remembered between openings** - seek it, do not count presses |
| `0x903584` / `0x90358E` / `0x903590` | u16 | the save's menu button / confirm buttons / cancel buttons - use as `@ADDR` |
| `0x937F94` | u32 | `Frame_Counter` |

## 4. What the game was measured to do with it

Measured with these recipes, 2026-09-21 - facts about this build with the
owner's saves, not claims about Breath of Fire III in general:

- The title logo is up by frame 420 and takes Start by 480.
- The title menu opens with its cursor on LOAD GAME (saves present); down
  from there is CONFIG, and down again wraps to NEW GAME. **Circle confirms**
  there: circle on NEW GAME faded out and started a new game.
- The load screen lists slots 0-5, three to a page; down x5 from slot 0 is
  slot 5; circle, circle loads it ("Load game? Yes" then "Loading complete"),
  and one more circle leaves for the field.
- **The field menu button is save data.** `0x41C0A0` / `0x42B400` test
  `Input_Pressed` against the word `Field_MenuButton` `0x903584`; with save 5
  loaded it held `0x80`, square, and square opened the menu. The owner:
  shape buttons are assigned per save, and save 5 came from a US save whose
  assignment differs from saves 0-3; saves 0 and 1 are from before the menu
  is available, and save 2 is at camp. Bit `0x40` of `0x9039A2` blocks the
  menu (clear in save 5).
- In save 5's area Start put the field in mode 11 through `0x536B60`, a
  handler of its own, and did not open the menu.
- **A new game reaches a battle deterministically** (owner's suggestion): up
  from LOAD GAME is NEW GAME; circle advances the opening scene's dialogue;
  the scripted battle begins at recipe frame 2,824 on every run so far
  (`seek circle 0x66C7E8 u16 == 5`). **The command cross is hold-to-choose**:
  a direction shows its command only while held - left Watch, right Defend,
  down Item, up Skill - and release snaps back to Attack, so a command is
  chosen with `hold up+circle`. Circle on Attack goes to target selection.
  L1 shows Charge and R1 Escape (owner: Escape is selectable but the intro
  fight cannot be fled); **L2 and R2 confirm**, like circle - holding L2
  chose Attack.
- **Confirm and cancel are save data too**: with save 5 loaded
  `Field_ConfirmButtons` `0x90358E` held `0x43` (cross, L2, R2) and
  `Field_CancelButtons` `0x903590` `0x10` (triangle) - a US layout, where the
  title and load screens, before any save is loaded, confirm with circle.
  Cross entered each menu screen and triangle left it; circle did not enter.

## 5. The first harvest

From `analysis/shots/`, all local:

- **The title menu in game** (DIV-0014, [`USER_CHECKS.md`](USER_CHECKS.md) 6):
  `config/title_menu.png`. NEW GAME, LOAD GAME, CONFIG in English, the
  selected row brighter. The glow question is still the owner's to judge.
- **Config, every row** (DIV-0015..0017): `config/config_row1..7.png`. The
  two buttons above the panel are still Chinese, as the handoff says.
- **DIV-0010, the A/B**: `field_menu/` against `field_menu_orig/` (run with
  `--original "D3d_DrawSprt,D3d_DrawSprt8,D3d_DrawSprt16"`), cropped in
  `div0010_ab_x3.png`. With Capcom's handlers the bottom row of every HP / AP
  numeral is cut off and the portrait frame has a seam under it; with ours
  the numerals are whole. This is the first time the fix has been seen in the
  menu, which is where it matters.
- The field menu's top bar, each slot: `field_menu/menu_top0..6.png`.
- A save-point diary's English prompt ("Do you want to make a record of your
  journey so far?"), met by accident in save 0.

## 5a. Recording a recipe by playing (2026-09-23)

`BOF3X_RECORD=<path>` before the launcher turns the same latch round: the
player plays, and each frame's pad word is written to `<path>` as `hold` /
`wait` lines. The word is sampled at the first latch of a new frame and held
for the rest of that frame, as playback holds a recipe's - so the game sees
the same inputs recording and playing back, edge for edge; a tap shorter than
a frame is lost to both. F12 (read from the game's own DirectInput key bytes
at `0x7DE828`, DIK `0x58` - `GetAsyncKeyState` saw nothing on the first
recording) writes a one-frame `shot` in place of its frame.
`tools/recipe_shots.py` adds shots every N frames to a recording after the
fact, again without moving a frame; since 2026-10-30 it keeps the zero-frame
`key KEY 0` and `quit` lines in place too (before that it refused a recording
holding them, the rope pull's the first). Record in the language you will play back
in: text timing differs.

**Function keys (2026-10-24).** F1..F11, and any key that ends a pause, are
recorded too, as `key KEY 0` (a key with no name as its virtual-key number,
`key 0x0D 0`): `Game_WndProc`'s `WM_KEYDOWN` (since 2026-11-18
`WinGame_Key`, which both window paths call, DIV-0238) hands each first press (not the
keyboard's auto-repeat) to `InputScript_RecordKey` before anything else reads
it. The press reached the window procedure in the message pass after the
frame's latch, and a replay's `key KEY 0` posts it in the latch that reads the
step and costs no frame, so the recorder writes the line ahead of that frame:
the frame comes off the open run and is counted again after the line, and a
direction held across the press keeps every frame. While the game is paused
(F9, the quick menu) the recorder counts each frame as a waited one, as a
replay steps through a pause, and the key that ends the pause closes it. A
pad key mapped to the keyboard (`key.Enter=start`) is in the pad word, so only
while paused is it a key line. Limits: the quick menu's own pad reads are not
recorded (its keys are); a key pressed on an F12 shot frame lands one frame
later on replay, the shot's line being written already. Before this, keyboard
keys were not recorded - **routes recorded before 2026-10-24 have their F-keys
added by hand**: F1 as `key f1` at the frame the log's `DIV-0048 speed x2 (F1)
at Frame_Counter N` names (recipe frame N + 1, a frame taken from a `wait`),
F9 as `hold f9 4` / `wait 42` (section 3; `f9ExitMode.txt` is the first).
`genmelAndLift.txt` (2026-10-24) was recorded at x2 from frame 317 and
replays at x1 without its F1: the Flier's jingle, which the scene waits out
in wall time, ends 120 frames early and the route parts from there.

The first recording is the owner's `shop.txt`, from save 3: the item shop
(buy, sell), a found Molotov, the weapon shop with equipping, walking and
running, the inn's Rest and the save menu (not saved - no file written), 3,157
frames. `analysis/validate_shop.sh` plays `shop_ab.txt` (35 shots) in English
twice: the original side `BOF3X_ORIGINAL=*` less the language machinery
(`LoadDatFile`, `MsgBox_DrawChar`, `Msg_SystemPtr`, `ConfigText`,
`MenuVerbs`, `TitleMenu_Widths`, `Text_DrawString`, `Text_DrawImmediate`),
the DIV-0022 clock and the DIV-0004 fix; our side with every pixel-changing
divergence off. **35 of 35 captures identical, none black**, with 583 ours
(rounds one to four and groups S and T of the fifth). Two things learned on
the way: `BOF3X_ORIGINAL` now takes `-NAME` to exclude one name from `*`,
and `*` no longer switches off the input hook itself - it did, and the
all-original side sat in the attract sequence with no input. And
`Text_DrawImmediate` belongs in the language set: without it the inn's Yes /
No is spaced at Capcom's 12 px, DIV-0006's rule, the one capture that
differed before it was added.

## 6. Limits and next steps

- **No branching.** A recipe cannot choose on a value; `until` and `@ADDR` are
  the only reads. Enough for walking menus.
- **No input during the logo videos**: they play before the main loop, which
  the recipe's frames start after.
- ~~The driver grabs the screen, so the window must be on screen and in front;
  it is, for the run. A grab from the Direct3D surface itself is
  [`IDEAS.md`](IDEAS.md) I14's question, not this tool's.~~ Since 2026-09-24
  the DLL writes the render target itself (§3, `BOF3X_SHOT_DIR`) and
  `--no-front` leaves the window where it is; the screen grab is only the
  fallback. Hashing frames for comparison (I14's levels) is still open.
- Pad 2 is never touched.
- Worth writing next: a recipe per screen the handoff owes a look at - the
  Items and Ability lists (clipping, [`dialogue-localisation.md`](dialogue-localisation.md)
  §6), Status, Equipment - each a `field_menu.txt` with a few more presses.
