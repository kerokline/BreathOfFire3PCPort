# Recomp Achievements: the game's side

**Status:** BUILT (released in `v0.4.0-beta.4`; sections 3a to 3f say what was seen. As written on 2026-12-08, IDEAS I76. Built: the library in the build,
the launcher's hand-over, the start, the frame, the loads and the first
event. The config tests passed (5,504 checks); the game with the library
was not built or run when this was written: see section 6.)

RecompLauncher's achievements (the "Recomp Achievements" road of
[`retroachievements-feasibility.md`](retroachievements-feasibility.md)
section 5) through its library, `rl_achievements`
([`THIRD_PARTY.md`](THIRD_PARTY.md) section 9, pinned at `89f4c47b`). The
port fires **named events** where a thing happens; the list RecompLauncher
hosts maps each name to an achievement, its title, its points. So the list,
written by the owner in RecompLauncher's developer hub, can change without a
release, and the port's names only have to stay stable.

## 1. How it is switched on

| Step | Where | What |
|---|---|---|
| The player's choice | Game Options, Achievements; `achievements=recomp` ([`launcher-settings.md`](launcher-settings.md)) | Grey unless RecompLauncher started the launcher (`RL_SESSION` in its environment) |
| The hand-over | `ConfigApplyEnvironment` (`src/launcher/config.cpp`) | `BOF3X_ACHIEVEMENTS=recomp` when the choice can be used; else a stderr line. An environment's own value wins. The launcher makes no `rl_ach_*` call (feasibility doc 5a, risk 1) |
| The start | `Achievements_Start`, top of our `Game_WinMain` (`src/game/platform/magic_080.cpp`) | Reads `BOF3X_ACHIEVEMENTS`: unset or `none`, off; `recomp`, `rl_ach_set_info("breathoffire3pcport", <version>)` and `rl_ach_init("", NULL, NULL)` (events only, no memory reader); `retroachievements` starts the other service ([`achievements-round.md`](achievements-round.md) C1a, C2); anything else is a Fatal |

Not under `BOF3X_ORIGINAL=Game_WinMain` (Capcom's loop runs, ours does not)
and not under `BOF3X_SELFTEST_ONLY` (the process ends before WinMain). The
game finds `RL_SESSION` itself, in the environment the launcher passes on.

**On Android** RecompLauncher puts `RL_SESSION` in the intent that opens the
app, as a string extra (the SDK's `docs/SPEC.md`, "On Android"), and there is
no environment from it. The start (`src/hook/android_start.cpp`, step 3b,
`IntentSession`) reads the extra through JNI and sets it as `RL_SESSION`
before the launcher's steps, so `ConfigApplyEnvironment` sees the session as
on a computer and gives `BOF3X_ACHIEVEMENTS=recomp`; the library then finds
it with `getenv`. Without that step the setting was never given to the game
on Android (`0bb1f8af` and before). The value is a key for one start and is
never logged: the start says only whether there was one. A run file's
`RL_SESSION` wins. The game's manifest (`android/app/src/game`) asks for
`android.permission.INTERNET`, which the SDK's channel needs: a TCP
connection to `127.0.0.1` on the device itself. The probes do not ask for it.

A limit: the activity is `singleInstance`, so a start from RecompLauncher
while the game already runs goes to the running game (`onNewIntent`) and its
new session is not read; the game keeps the session it started with.

## 2. The calls and where they are

| Call | Where | Why there |
|---|---|---|
| `rl_ach_frame()` | the WinMain loop, after `QuickMenu_AfterPoint` | once a pass, paused or not: the library's channel to the launcher (the SDK's guide asks for it every frame) |
| `rl_ach_casual("cheats")` | `Achievements_Start` | any cheat on, by its getter (`game/cheats.h`): EXP or zenny not 1, steal always, enemy information, no-fail minigames, always learn, the faerie village's speed not 1 - the last two count a mod's behaviour as well (DIV-0244, DIV-0245) |
| `rl_ach_save_loaded()` | `LoadMenu_Read`'s good checksum (`src/game/core/sound.cpp`), beside `SaveTail_Loaded` | every slot load, the title's Continue and the quick menu's "save half" alike |
| `rl_ach_casual("save_state")`, `rl_ach_save_loaded()` | `DoLoad`'s success (`src/hook/snapshot.cpp`) | a quickload (F7 or the quick menu) is a save state: the session is Casual from there, as [`achievements-draft.md`](achievements-draft.md) 9c's answer 2 says |
| `rl_ach_event("fight_won_<id>")` | `GameMode5_Leave` (`src/game/core/transition.cpp`), before `EventBattle_Id` is cleared | below |

No ledger entry: nothing here changes what the game does or shows; the
calls only report to RecompLauncher, which draws its own toasts. The Ranked
option, which greys cheats out, will be a divergence and get one.

Not made Casual: fast-forward (DIV-0048) and the frame between frames
(DIV-0230), which change the pace, not what play gives; the solo mode, the
behaviours of `on=` and the desert faerie (DIV-0204). The owner's Ranked
design (draft 9c) is a later step and decides these.

## 3. The first event: an event fight won

`fight_won_<id>`, `<id>` the fight's number 1 to 55 in decimal
([`boss-fights.md`](boss-fights.md)), when an event fight ends won.

- **Where.** `GameMode5_Leave`, the mode-5 step that returns to the field,
  in its branch that runs once the field's file is loaded. Every battle that
  returns to the field passes here: random battles, event fights, escapes,
  and the event fights the story goes on from after a loss. A loss that ends
  the game (`BattleLoss_Restart`) does not.
- **Which fight.** `EventBattle_Id` (`0x904AAA`): 0 for a random battle,
  the fight's id for an event fight, set only by `Field_StartEventBattle`
  (`0x4410B0`) and still held here (the line above it logs it for DIV-0092).
- **Won.** `Battle_EndFlags` (`0x904AE8`) bit 1, set when the last enemy
  falls (`enemy_op.cpp`) or by a fight's own hook; `BattleEnd_Finish` does
  not clear it. Not the result screen: some event fights skip it even when
  won (Myria, fight 55, among them: `Boss55_End` leaves through
  `0x446E20`), and a hook in `BattleResult_*` would miss them.
- **Not yet checked in play** (section 6): that each fight's win reaches
  this branch with bit 1 set, Myria's above all, whose ending follows; and
  that a fight the story goes on from after a loss (1, 4, 6, 7, 13, 22) has
  bit 1 clear then.

## 3a. The scan of the save block (2026-12-09)

`src/game/achievements/events.inc` lists every event name the game can
fire, one macro line each; `achievements.cpp` builds its tests from it.
Each line but the fights' is a test of the live save block (`0x9039E0`)
that is true or false now: a bit set (`gene_<n>`, `master_open_<n>`,
`formation_<n>`), every bit of a range set (`genes_all`,
`master_open_wyndia_four`, `masters_open_all`), a count of bits or of
bytes that are not 0 at a value (`chests_50`, `chests_100`, `searches_60`,
`skills_15`, `skills_45`, `skills_75`, `fish_kinds_1`, `fish_kinds_23`,
`faerie_population_20`), a byte at a value (`fish_rank_12`,
`faerie_culture_7`). 52 tests.

- **In play:** `Achievements_Frame` scans every 60th pass of the loop and
  fires the name of each test that turned true (`rl_ach_event`).
- **After a load** (a slot or a quickload): every test true in the loaded
  block goes out as `rl_ach_event_earlier`, kept by RecompLauncher and
  never Ranked, and nothing fires live for it.
- **In the attract demo** (`Scenario_Chapter` 16) the answers are taken with no
  report, so the demo's block unlocks nothing.
- A count that falls (the faerie population) fires again only after it
  rises again; RecompLauncher already has the unlock by then.

**Run 2026-12-09** (Windows, the 64-bit build, Test Mode, `dragonGene`
under `en-US`): the load reported 6 of 52 as earlier (`gene_0`, `gene_6`,
`master_open_0`, `master_open_1`, `skills_15`, `fish_kinds_1`); the
pick-up then fired `gene_11` live. Not checked: that the first 23 bytes of
`+0x70C` are the 23 kinds; the demo's rule in play; a count passing its
value live.

Why generic names: a list row such as the draft's "D... D... Dragon?!" can
point at whichever event fits, and the port's code holds no list. The
draft's other trigger kinds (a save-block bit going from 0 to 1, a count
reaching a value, a scenario step) get names of the same shape when built.

## 3b. Ranked runs (2026-12-09; DIV-0255)

The owner's design ([`achievements-draft.md`](achievements-draft.md) 9c,
9d), built for `beta.3`.

**Since 2026-12-25 a new game is ranked by default** (the owner's call,
discussion 399; DIV-0255 as amended, DIV-0276). Two things are kept apart:

| | An unlock (points, level) | The four leaderboards |
|---|---|---|
| Belongs to | the session | the run, by its mark in the save |
| Ended by | a cheat, an extra that changes play, a mod of more than text, a quickload | the same, or a tag that does not match |
| Comes back | at the next start of the game | with a save from before, or a New Game |

RecompLauncher counts only Ranked unlocks toward points and levels (its
profile page says so, read 2026-12-25), and calls an unlock Casual for
cheats, save states and copied saves. The launcher's box, now **Protect
ranked play**, only locks what would end ranked play. The table below is as
it is now; what was run on 2026-12-09 is under it.

| Piece | Where |
|---|---|
| The lock | the launcher's `ranked=1`, the Protect ranked play box under Recomp Achievements; handed over as `BOF3X_RANKED=1`, and no cheat is handed over with it; the game then refuses a cheat row, a triggered cheat and a quickload (`Achievements_RankedLocked`) ([`launcher-settings.md`](launcher-settings.md)) |
| A session that keeps ranked runs | `RankedStart`: the release's key in the build, no cheat on, nothing of `RankedHold`; with the achievements off too. `Achievements_CheatChanged` ends it |
| The mark, `+0x1042` | `Achievements_NewGame` (`TitleFlow_NewGameRecords`, beside the solo stamp): 1 in such a session, else 0 |
| The frame count, `+0x1043` (u32) | `Achievements_Frame`: one a logic frame while the block in play carries the mark |
| The tag, `+0x1047` (8 bytes) | `Achievements_SaveBuilt`, after `Save_BuildBlock` in `FieldSave_Write` and `Save_QuickWrite`: HMAC-SHA256 of the block (checksum and tag bytes as 0) cut to 8; the checksum made again |
| The check at a load | `Achievements_SaveLoaded`: the mark is cleared when the session keeps none or the tag does not match |
| A quickload | `Achievements_Quickloaded`: the mark is cleared. A quicksave's save half never carries it (`Achievements_SaveHalfBuilt`) |
| Casual | `rl_ach_casual` once a session: `cheats`, `extras`, `mods` or `save_state`. The reason `unranked`, for every report outside a marked run, is gone |
| Told to the player | `RankedEndedNotice`: a line on the window when ranked play ends (DIV-0256), with Recomp Achievements on |

**The key** is not in the repository. A build reads
`src/game/achievements/ranked_key.inc` (ignored by git) when it is there:
a list of at least 16 byte values, `0x12, 0x34, ...`. The release workflow
writes it before each of its three builds (Windows, Linux, Android) with
`tools/achievements/write_ranked_key.py`, from the secret
`BOF3X_RANKED_KEY`: 32 to 128 hex digits, the same for every artefact, so a
ranked save moves between them. The secret is the owner's to make, once: a
new key makes every ranked save Casual. The workflow has not run with it.
A build without the file logs "no ranked key" and makes no ranked run: its
unlocks can be Ranked, its runs are on no leaderboard.

**Limits.** `rl_ach_casual` holds for the rest of the session, a ranked save
loaded later in it as well. A save made with a cheat earns Ranked unlocks in
a later session with none, as RecompLauncher's rule looks at the session; it
has lost its mark, so it is on no leaderboard. The launcher's save editor clears the 13 bytes on every write
(`save::ClearRanked` in `WritePcFile`, and on a write to a PlayStation
card; `save_tests` 123 checks, 0 failures); the web editor fork in
`../bof3-save-editor` does not yet.

**What else Ranked turns off (2026-12-09, the owner's call).** As the
cheats: the launcher does not give the game the blue skill name
(`BOF3X_UNLEARNED_BLUE`, DIV-0179), the desert entrance
(`BOF3X_DESERT_FAERIE`, DIV-0204), or a mod that changes more than text,
and shows them grey; `bof3x.ini` keeps their lines. A mod is text only
(`ConfigModTextOnly`) when it is a reading row, or a disc-patch mod that
needs no behaviour and whose build made no layer `mod-<id>` (what no
language owns, its table cells too; [`mods.md`](mods.md) 10), so that only
its text layers `mod-<id>-<tag>` exist. A table-edit mod never is. The
game's own test, for an environment set by hand (`RankedHold`): either
variable at 1, or a `mod-` layer in `BOF3X_OPT` whose name does not end in
a language tag, and Ranked is not usable for the session. Checked:
`config_tests`. Not run: the game's half, and the pages on screen.

Fast-forward and the frame between frames stay allowed in a ranked run
(the owner, 2026-12-09; [`achievements-round.md`](achievements-round.md)
B2 item 2). Not built: an answer for the solo mode and the ini's own `on=`
behaviours (neither makes a run Casual today).

**Runs 2026-12-09** (Windows, the 64-bit build with a local key, Test
Mode, `balioAndSunder_2` from saves crafted outside the game with the
same key: mark 1, count 1000):

| Save | `BOF3X_RANKED` | At the load | Fight 16's unlock | The save the recipe writes (slot 6) |
|---|---|---|---|---|
| right tag | 1 | "the tag matches" | not Casual | mark 1, count 22,366, a tag an outside HMAC agrees with, checksum right |
| tag off by one bit | 1 | mark cleared, "does not match" | Casual (`unranked`) | mark 0, count still 1000 |
| right tag | unset | mark cleared, "Ranked off" | Casual (`unranked`) | mark 0, count still 1000 |

Not run: a ranked New Game itself, a quickload in a ranked run, a build
with no key, the self-tests with these calls in.

**Runs 2026-12-25** (ranked by default; Windows, the 64-bit build with a
local key, Test Mode; crafted saves with mark 1, count 1000):

| Start | `BOF3X_RANKED` | What was done | Result |
|---|---|---|---|
| New Game | unset | F6, F7 in the first battle | a ranked run starts; the quickload clears the mark, Casual (`save_state`), notices |
| New Game | 1 | the same | F7 refused, "Quickload refused: ranked play"; still ranked |
| right tag | unset | Enemy Info on in the options pages | mark cleared, Casual (`cheats`), notices |
| right tag | 1 | the same | the row does not change; still ranked |
| right tag | unset | Blue Skill on | mark cleared, Casual (`extras`), notices |
| right tag | unset | fight 16 won, saved | not Casual; mark 1, count 22,366, the outside HMAC agrees |
| tag off by one bit | unset | the same | mark cleared, a notice; the unlock not Casual; saved with mark 0 |
| right tag | unset, `BOF3X_EXP=2` | the same | mark cleared, Casual (`cheats`); saved with mark 0 |

Not run: under RecompLauncher itself, a mod's layer, the quick menu's load
with the lock on.

## 3c. The other events and the list (2026-12-09)

`events.inc` holds 160 names. Beside the fights and section 3a's tests:

| Names | Fired by |
|---|---|
| `chapter_1`..`chapter_15`, `chapter_17` | `Achievements_ChapterStarts` at `Area_Enter`'s chapter advance (`item_trade.cpp`); a loaded save reports every chapter up to its own (block `+0`) as earlier. 16 is the attract demo's and has no name |
| `story_ch3_flag_21`, `story_ch4_flag_12`, `story_ch10_flag_18` | the scan: scenario flags in the save (`+0x5CA` bit 5, `+0x5D1` bit 4, `+0x602` bit 2). The names say the flag; which scene each is is the draft's reading |
| `key_item_1`, `item_3_51`, `item_1_25` | the scan: the key-item list (`+0xB74`), and an inventory list holding the id with a count (`+0x774 + 0x80 * category`, counts `0x200` after). An item worn or in the rod slot is not in a list |
| `faerie_shops_full_0`..`_2`, `faerie_songs_40` | the scan: two kind-5 buildings of one row at level 11; the kind-`0xB` building at level 39. Which row is which shop, and that 39 can be reached, are not measured |
| `logs_20` | `EffectKind55_Finish`: the count's low 7 bits at 20 or more |
| `highlow_won`, `numbers_won` | `CommuHiLo_Payout` (the fourth card, not lost), `CommuHitBlow_Score` (three hits) |
| `ending_power` | `Scena15_Run5` step `0xE` |

**Masters done** (the owner, 2026-12-09: the masters window marks a
master whose teaching is complete). `master_done_0`..`master_done_16` and
`masters_done_all` ask the game's own test, `MasterWin_Available`
(`0x59C780`, `shop_win_2.cpp`), which `MasterWin_DrawList` uses to choose
between the text mark `0x66A2D8` and icon 6: every skill of the master's
list is known (a character holds it, or the shared list does); for masters
11, 13 and 14 the formation bits 3, 4 and 5 of `+0x681`; for master 12
story flag `0x6C`. No list of skills is in our code. The list has two
rows: "Master Apprentice" (`masters_open_all`, all 17 opened) and "Master
Masters" (`masters_done_all`). Run 2026-12-09: the `preMyriaFight` save
holds all 17 and `masters_done_all`; the `dragonGene` save holds
`master_done_0` and `master_done_1` only. Not checked: that the text mark
is the star the owner sees and icon 6 the dot; and a skill known once and
then lost would clear the test (the unlock is kept by then).

The four last rows go through `Achievements_Event(name)`, which refuses a
name that is not an `ACH_EVENT` line.

**Enemy kinds beaten** (2026-12-09). `samples_beaten_all` is bits 151 to
162 of `+0x688` all set: the twelve Samples' kinds, each set when a Sample
falls (`Battle_EnemyDefeated`). The owner's rule: the row is for every
Sample beaten, not for one fight. Chapter 15's flags for the ten fights
(32, 34, 37, 39 to 42, 44, 46, 47; `Scena15_Run2` step 5) say the same on
the saves read, and were not used: the kinds are one range and are the
row's own words. `enemy_kind_124` and `enemy_kind_180` are the ArchMage's
and the Berserker's bits. Both are ordinary enemies, met only after the
game is cleared, in the area beside Caer Xhan (the owner, 2026-12-09). The
kinds were read with `tools/bank_names.py` from two installs (the owner's
and the disc-built `i130`): the same numbers on both. Run 2026-12-09
(Windows, 64-bit, Test Mode): the `preMyriaFight` save's load reported 89
of 99 as earlier, "Memory Lane" among them, and neither rare enemy (the
save has neither bit). Not seen: any of the three fired live.

**The three challenges** (draft 2; 2026-12-09).

- **My Hero** is `fight_won_16`, no new event. The owner: a win of the
  second Balio and Sunder fight gives the result screen, a loss does not.
  `Boss16_End` agrees: with the won bit it stores the EXP and goes to the
  win's end (`0x446DE0`); without it, to the end with no result
  (`0x446E20`).
- **Surprisingly Tough** is `fight_22_round_10`, from
  `Achievements_RoundCounted` at the round step's count
  (`battle_action.cpp`, where `0x904B90` goes up): event fight 22, the
  counter at 10. The owner changed 15 turns to 10 for the fight's own
  trigger. Measured: `EnemyAI_ChooseActions` has a condition `0x14`, "the
  turn counter is 10", and the one enemy record of area 80 (the fight's
  area, kind 84) has a row with it (the owner's install, read
  2026-12-09). `Boss22_End` ends the fight the same way whatever its end,
  so the won bit says nothing here.
- **Excellent Trainer** is `fight_27_no_help`, from `Achievements_Fight27`
  (called by `boss_25.cpp`): at `Boss27_End` enemy 1 is down, the game's
  caught bit is clear, and our own mark of help is clear. The game's bits,
  read again in `Boss27_Event`: enemy 0 falling sets script bit 0
  (`0x904AAD`), enemy 1 falling sets bit 1, and a member's turn whose
  `+0x130` has neither bit 0 nor bit 1 sets bit 2 and ends the fight at
  once. Enemy 0 is Beyd and enemy 1 Zig
  ([`solo-character-combat.md`](solo-character-combat.md) 10). That bits 0
  and 1 of `+0x130` are the Defend states is a reading (`battle_obj.cpp`:
  bit 1 picks a pose, bit 0 raises the evade), not measured in play.
  **The game's bit 2 is "caught", not "helped"**: the member's turn is
  tested only while script bit 3 is clear, and `BossZig_Step5Fire` sets
  bit 3 (through bit 4) on one roll in four after an action of Zig's, who
  then skips his actions (`BossZig_HookPick`) until he is hit
  (`BossZig_HookHit`). A member's turn in that window leaves no mark of the
  game's. **So the mark is ours** (the owner, 2026-12-09: a true "no help"
  test): `Boss27_Event` makes the game's own test a second time without
  the bit-3 guard and tells `Achievements_Fight27`, which keeps one flag
  outside the game's memory, cleared at `Boss27_Setup`. The fight does not
  read it, so nothing in play changes and there is no ledger entry. The
  flag is not in a quicksave, so a quickload sets it: a fight loaded into
  cannot earn the row.

**Runs 2026-12-09** (Windows, 64-bit, Test Mode): `balioAndSunder_2` won
fight 16 and unlocked "My Hero". `preGarrFight` reaches fight 31, the other
Garr fight, and `preBeyd` the training (the owner): neither reaches its
row's fight, and `fight_22_round_10` and the fight 27 event stayed
quiet in both. **Neither has been seen firing**: no save or recipe reaches
fight 22 or fight 27. The self-tests (32-bit, a clean launcher folder,
`BOF3X_SHADOW=*`) ran to their end (exit 0). `boss_sf` and `battle_turn_steps`, the
two modules with the new calls, have 0 mismatches. The only lines that
count mismatches are `gte_ratan2`'s two logged x87 control words, which
its own lines call "not the gate".

**The list**, `tools/achievements/list.json`: 92 rows, 675 points, the
draft's names and points. `tools/achievements/check_list.py` (in
`checks.yml`) holds it to the hub's format and to `events.inc`: unique ids
and events, and no row whose event the game cannot fire. Every row of the
draft is on it. One text is this
note's, not the draft's: the three formation
rows are named Chain, Magic and Refuge from `save-names.tsv`. The types
are the owner's (2026-12-09): Myria's row is the one `win`; every other
`fight_won_<id>` row, the whelp's escape, Hide and Seek, Mostly a Success,
Seaworthy and Freedom are `progression`; Chop Chop and the three challenges
are `missable` (the owner, the same day); the rest
have no type, Submission, the Samples and the two rare enemies among them.
So Beaten is every `progression` row and Myria's. `versions` is `>=0.1.1-beta.3, latest`. Read from RecompLauncher's source
at `3f52f31` (`ach.rs` `version_ok`, `boot.rs` `ver_key`): commas are
either-or, spaces join; a version is its first three dotted numbers plus
the last number of the part after `-`, so a beta is written
`0.1.1-beta.3`, never `0.1.1.3` (a fourth dotted number is dropped and the
version then counts as the release, after every beta). The rolling build's
tag is `latest`, which reads as 0.0.0: no `>=` line matches it, and a bare
`latest` alternative does (a bare word compares the first three numbers).
The line matches `beta.3` whether its tag is `v0.1.1-beta.3` or
`v0.3.0-beta.3`, and not `beta.2`, which fires no events. Not seen in
RecompLauncher itself.

**Runs 2026-12-09** (Windows, 64-bit, Test Mode): `bunyanHouseChoppingMiniGame`
fired `logs_20`; `fairyVillage`'s load reported 34 of 78 as earlier. Against
`list.json`: `genmelFlier` unlocked "Read All About It" (`key_item_1`);
`badEnding` unlocked "Submission" (`ending_power`); `goodEnding` unlocked
"Against the Goddess" (`fight_won_55`, so Myria's win reaches
`GameMode5_Leave` with the won bit set) and then "Freedom" (`chapter_17`).
The `preMyriaFight` save's load reported 70 of 78 as earlier, the three
shop rows and the population among them. Not fired yet in any run: the
card games, the rod, the GooKingSword, the songs, the three story flags
live, a count passing its value live.

## 3d. The leaderboards (2026-12-09)

Reported once, by `rl_ach_lboard`, when fight 55 is won in a ranked run
(`Achievements_BattleOver`); outside a ranked run nothing is sent. The ids
are `list.json`'s `leaderboards` rows, and `check_list.py` holds the two
together.

| Id | Board | Value | Format |
|--:|---|---|---|
| 1 | Fastest Clear | the run's logic frames (`+0x1043`) times 2: 60ths of a second, since a logic frame is 1/30 s (DIV-0034's measure) and the `frames` format is read at 60 a second (rcheevos' `FRAMES`) | `frames` |
| 2 | Lowest Level | `CharacterRecords[0].level` | `value` |
| 3 | Fewest Battles | the save's battle count, `+0x754` | `value` |
| 4 | Fewest Rounds Against Myria | the battle's round counter `0x904B90`, 1 in the first round | `value` |

All four are lower-is-better. **Run 2026-12-09** (Test Mode, `goodEnding`
from a `preMyriaFight` save crafted with the mark, a count of 1000 and a
right tag): with `BOF3X_RANKED=1` the four went out as 35,480 (17,740
frames), 46, 1,316 and 6, before `fight_won_55`; with Ranked off the mark
was cleared at the load and no board was sent. Not seen: how RecompLauncher
shows a `frames` value (Test Mode prints the number; its `List:` line counts
only memory leaderboards, so it reads 0), and the boards in the hub.

## 3e. The "now playing" text (built 2026-12-14, DIV-0262)

The hub's page for a list has a **Now Playing Text** part that cannot be
edited there: for a port it says the port sets the line from its own code
(the owner saw it, 2026-12-09). The call is `rl_ach_presence(const char*
text)` (`rl_achievements.h`; `docs/adding-it.md` "Leaderboards and now
playing"): the line a player's profile shows while they play, sent only
when it changes. A memory list would carry an rcheevos `rich_presence`
script in its place; an events list such as ours has no such key.

What the line says is the owner's call (call 6 of
[`recomplauncher-round.md`](recomplauncher-round.md)), not answered when it
was built; the recommendation is built: what the game already reads, the
chapter (`Scenario_Chapter`), Ryu's level and, in a ranked run, the mark. The
play clock is not in the line (it would change at every look), and a place
name would need the save menu's place text, which is the game's.

**Built** (`Presence` in `achievements.cpp`, branch `rl/l2-ma`): with
`BOF3X_ACHIEVEMENTS=recomp`, once a New Game or a load has put a game in
play, every fifth scan of the save block (about every 5 seconds) makes
`Chapter <n> - Ryu level <l>`, with ` - Ranked run` in a ranked run;
chapter 0, a New Game's opening before `chapter_1`, says `Opening`. Nothing
in the attract demo or with Ryu's level 0 (after the ending). The library
sends a line only when it differs from the last one sent, and again after a
new connection; the game's log has `achieve     now playing: ...` at each
change. The words are ours, in English, whatever the game's language. The
runs in Test Mode are in recomplauncher-round.md, "L2-m and L2-a as run".
Not seen: the line on a RecompLauncher profile.

## 3f. The hub: the draft, its review and the testing mode

From the owner, 2026-12-09 (seen on the hub, not in its source): a list can
be claimed and uploaded before developer approval; an uploaded list is a
draft and has a review step before it is the official list (who reviews is
not known); and an account can turn on a **testing mode** that makes
RecompLauncher use the draft in place of the official list. The owner's
account has it on. The install under test must be a build that fires the
events: `beta.2` and a `latest` built before this work merged fire none.

**First run under RecompLauncher, 2026-12-09** (the owner; this branch's
64-bit build copied into the RecompLauncher install, a local ranked key,
the hub's draft list through the testing mode): the game connected
(`breathoffire3pcport 0.1.2`), `BOF3X_RANKED=1` came from the launcher's
Ranked run box, a New Game started a ranked run, and `fight_won_1`,
`fight_won_4`, `fight_won_6` and `chapter_1` went out (`bof3x.log`). The
owner saw an achievement unlock in RecompLauncher with its badge. This is
also the first ranked New Game seen. Not seen yet: the "earlier" batch at a
load, a Casual session, and a leaderboard value in the hub.

## 4. Testing without RecompLauncher

The library's Test Mode: with `RL_ACH_TEST` naming an events list and no
`RL_SESSION`, every event, save load and Casual mark is written to the
console and to `rl_achievements_test.log` (or `RL_ACH_TEST_LOG`), with the
row's title; a name not on the list is marked PROBLEM.
`tools/achievements/list.json` is the list for it: the same file the
developer hub takes (section 3c).

```
BOF3X_ACHIEVEMENTS=recomp RL_ACH_TEST=tools/achievements/list.json \
  python3 tools/input_run.py ... <a recipe with an event fight>
```

The game's own log also has an `achieve` line for each call.

## 5. Not built yet

- **The list.** The owner writes it in RecompLauncher's developer hub (or
  sends it to the launcher's team); the draft's names and points are the
  owner's calls (draft "Totals and what is open").
- **The other events.** Story steps, the gene and master bits, the counts
  (draft sections 1 to 8), and `rl_ach_event_earlier` for what a loaded save
  already holds.
- **Ranked** (draft 9c, 9d), the leaderboards (`rl_ach_lboard`, 9a) and the
  "now playing" line (`rl_ach_presence`).
- **RetroAchievements** through the same library (`RL_ACH_RETROACHIEVEMENTS`),
  feasibility doc section 8's work.

## 6. What has run

- `config_tests`: the setting, the state, and the hand-over with and
  without `RL_SESSION` (5,504 checks, 0 failures; 2026-12-08, the Pi).
- The game and the launcher built on the Pi with the library (aarch64,
  clang 19; the library fetched at `89f4c47b`; 18 `rl_ach_` symbols in
  `bof3x`). The only new warnings are the library's own (rcheevos'
  `-Wnull-pointer-subtraction`).
- Test Mode, 2026-12-08, the Pi, headless (`BOF3X_RENDER_API=sdlgpu`,
  llvmpipe), `--lang en-US`, with `BOF3X_ACHIEVEMENTS=recomp` and
  `RL_ACH_TEST=tools/achievements/test-events.json` (the 55-row placeholder list of that day, since replaced by `list.json`):
  - `ammoniteBoss`: the fight is won. The Test Mode log reads `Unlocked #38
    "Fight 38 won" from event "fight_won_38"`; the game's log has `achieve
    event fight_won_38` after DIV-0092's `event battle 38 over` line, so the
    id is the one the field code sees. The save's load was reported
    (`Save loaded: unlocks in the next few seconds count as Casual`); the
    unlock came minutes later and is not Casual.
  - `balioAndSunder_1`: fight 13 ends (DIV-0092's `event battle 13 over`)
    and nothing unlocks - the fight the party loses and the story goes on.
  - A recipe played in the wrong language falls out of step and never
    reaches its fight: recipes are recorded under `en-US`, so pass `--lang`.
- Android, 2026-12-09, the emulator `bof3x35` (API 35, x86-64), the game's
  debug build of branch `android/recomp-session`: started with `am start -S
  -n io.github.kerokline.bof3x.debug/org.bof3x.app.Bof3xActivity --es
  RL_SESSION tcp:<port>:<key>` and `nc -l -p <port>` on the device in
  RecompLauncher's place, in a home whose `bof3x.ini` has no
  `achievements=` line. The listener got the key line and then
  `{"t":"hello","sdk":1,"console":"","memory":false,"game":"breathoffire3pcport","version":"0.1.2"}`;
  the game's log has `start       RecompLauncher's session: the intent's
  RL_SESSION (its key not logged)` and `achieve     Recomp Achievements:
  connected to RecompLauncher`. The key is not in the log.
  On the Switch the same build read the session (the same start line), but
  a listener on the computer reached through `adb reverse` got no
  connection in 60 s, and the log's last line was `Engine_Main:
  Game_WinMain`; the process was stopped from outside both times. Not
  explained; RecompLauncher on the device itself is the test that counts.
- Android, 2026-12-17, the owner's Switch (LineageOS, Android 15, arm64),
  the release app `io.github.kerokline.bof3x` 0.5.1, started from
  RecompLauncher (`com.recomplauncher.app`) on the device, a ranked run.
  **The unlock is credited; nothing shows on screen during play.**
  - The game's half, from `bof3x.log` pulled with `adb`: the start line
    `RecompLauncher's session: the intent's RL_SESSION`, then `achieve
    Recomp Achievements: connected to RecompLauncher (BOF3X_ACHIEVEMENTS=recomp,
    breathoffire3pcport 0.5.1)`, then `achieve     event fight_won_3` (the
    Nue). The 2026-12-09 failure on the Switch (no connection) did not happen.
  - RecompLauncher's half: the owner saw Nue Hunter unlocked in
    RecompLauncher afterwards. No card, toast or notification showed while
    the game was in front. `adb logcat -b all`: RecompLauncher was one
    process (pid 1651) from 12:38 to the owner's return to it at 15:34, with
    no crash and no kill (`am_proc_died`, `am_kill`: none for it); Android
    stopped its activity when the game started. At 15:29:18 its WebView
    opened an audio stream while in the background, probably its unlock
    sound (not confirmed). On return its page drew again, which the owner
    first took for a crash.
  - An earlier run the same day: the game sent `event logs_20` (Chop Chop)
    and the unlock was not credited. The owner saw that RecompLauncher had
    closed during that run; the game's log ends with Android's
    `SDL_EVENT_LOW_MEMORY`. The library keeps an `event` line and sends it
    again on a reconnect (the SDK's `docs/SPEC.md`, "The channel"), but with
    RecompLauncher closed there is nothing to reconnect to, and the line is
    gone when the game ends. Not reproduced.
  - So on Android the toast is RecompLauncher's to show and it does not
    show one over another app. The game draws nothing for Recomp
    Achievements on any system (section 2). Ideas for a card of our own:
    IDEAS I83.
- **Not run:** a quickload (`Quickloaded`'s Casual mark), the cheats check.
