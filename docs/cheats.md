# Cheats — EXP and zenny multipliers, a steal that always lands, every enemy's information shown, and a skill always learned

**Status:** BUILT + CONFIRMED IN GAME (2026-09-24, the recorded combat route,
watched by the owner). 2026-10-03: the cap 10 and the two boss hooks (§2a,
§2b) built and checked headless; the live run in §5 is owed. 2026-10-29: the
enemy-information switch (§6) built and checked headless; not yet played.
2026-11-12: the learn switch (§8) built and checked headless; not yet played.
2026-11-21: the faerie village's speed (§9) built and checked headless; not yet played.

The archival sibling ships three cheats as mods: EXP and zenny multiplier
sliders (its `docs/EXP_BOOST.md`) and a "steal always succeeds" patch (its
`docs/STEAL.md`). This is the same three as launcher settings here - the
Cheats sub-page under Game Options, with two sliders and one switch - and
since 2026-10-29 a fourth of our own, every enemy's HP gauge and stats shown
(§6). Ledger entries DIV-0045, DIV-0046 and DIV-0187.

**The launcher's page (2026-12-22, the owner; issue 404).** The Cheats
sub-tab has one row for each group of cheats, with what is on in it and a
Configure... button that shows the group in place of the tabs, as SatPixie's
options and the RetroAchievements account are shown
(`src/launcher/ui/page_cheats.cpp`, `kGroups`; `Pages::cheats_open`). It took
the place of Page 1, Page 2 and Page 3, which the dated notes below name.

| Group | Cheats |
|---|---|
| Battle | Steal always succeeds; every enemy's HP bar and stats; the party loses no HP, abilities cost no AP, items do not run out, no random battles (§12) |
| Rewards and skills | the EXP and zenny multipliers; Examine always learns; masters teach at once (§12) |
| Faerie village | the development speed (§9); the entrance on the desert map, near Caer Xhan (DIV-0204, `desert_faerie=`; on Mods, Extras until 2026-12-22, moved at the owner's word) |
| Minigames | a box for each of the five minigames that cannot be failed (§7a); one hit defeats Zig (§10); the race against the tides with no time limit and the ship's engine that never overheats (§11) |
| Triggered cheats | a key and a pad button for each cheat that does one thing when pressed: restore the party's HP and AP, catch the fish on the line (§13) |

Close and Escape keep the changes, and the settings change on Back or Play as
before. A group's Defaults is that group's cheats; "Set all cheats to
defaults" under the rows is every cheat. Enable all is in the groups made of
boxes alone, Battle and Minigames. Under Ranked the cheats are grey and
each row says so; Configure... still opens. The game's own Cheat page
([`config-pages.md`](config-pages.md)) is as it was (the owner's call).
Checked with `bof3x-launcher --check` on Windows: each group opened, changed,
closed and saved; a multiplier over the cap kept by an untouched page; a box
grey under Ranked. Not seen by the owner yet, nor with a pad or on Linux,
macOS or Android.

## 1. Where each one lives

| Setting | `bof3x.ini` | Environment | Default | Done by |
|---|---|---|---|---|
| EXP won, times | `cheat.exp=` 0..10 | `BOF3X_EXP=n` when not 1 | 1 | our `Battle_EnemyDefeated` `0x437470`, [`battle_flow.md`](battle_flow.md); and two boss hooks that write the EXP total themselves, `Boss16_End` `0x43A190` and `BossWeretigr_EndMove` `0x43D5A0` (§2a) |
| Zenny won, times | `cheat.zenny=` 0..10 | `BOF3X_ZENNY=n` when not 1 | 1 | our `Battle_EnemyDefeated` only (§2a: no other writer) |
| Steal always succeeds | `cheat.steal=` 0 / 1 | `BOF3X_STEAL=1` when on | off | two `PatchBytes` of one immediate each, `src/game/cheats.cpp` |
| Every enemy's HP bar and stats shown | `cheat.enemy_info=` 0 / 1 | `BOF3X_ENEMY_INFO=1` when on | off | our `Battle_SetupEnemy` `0x494320` and `Battle_PlaceBossActor` `0x494570` write the enemy's byte `+0x8F` (§6) |
| The minigames that cannot be failed | `cheat.no_fail=` 0, 1 (all) or a list of `rope,valve,chop,well,shisu` | `BOF3X_NO_FAIL=` the same when any is on | off | one guarded branch in each minigame's own judging step (§7, §7a) |
| One hit defeats Zig | `cheat.zig=` 0 / 1 | `BOF3X_ZIG=1` when on | off | our `BossZig_Enter` `0x43BCB0`, in fight 0x1B alone (§10) |
| The race against the tides has no time limit | `cheat.tide=` 0 / 1 | `BOF3X_TIDE=1` when on | off | our `Area104_TideCountdown` `0x415D50` (§11) |
| The ship's engine never overheats | `cheat.engine=` 0 / 1 | `BOF3X_ENGINE=1` when on | off | our `Area104_EngineStamina` `0x4156C0` (§11) |
| No random battles | `cheat.no_battles=` 0 / 1 | `BOF3X_NO_BATTLES=1` when on | off | our `Field_EncounterDue` `0x530030` (§12) |
| Items do not run out | `cheat.keep_items=` 0 / 1 | `BOF3X_KEEP_ITEMS=1` when on | off | our `BattleItemCmd_Commit`, `Battle_ReturnItem`, `FieldItems_UseOnMember` (§12) |
| Masters teach at once | `cheat.masters=` 0 / 1 | `BOF3X_MASTERS=1` when on | off | our `MasterGrant_Step1Member` (§12) |
| The party loses no HP | `cheat.keep_hp=` 0 / 1 | `BOF3X_KEEP_HP=1` when on | off | our `Battle_ApplyDamage`, `BattleObj_HpApply`, `Effect_ApplyResult`, `Effect_ActorHpToDamage`, but not in fights 0x0D and 0x16 (§12) |
| Abilities cost no AP | `cheat.keep_ap=` 0 / 1 | `BOF3X_KEEP_AP=1` when on | off | our `Ability_ApCost`, `DragonGenes_SumCost`, `Effect_ApplyResult` (§12) |
| The triggered cheats' keys | `fkey.cheat_refill=`, `fpad.cheat_refill=`, `fkey.cheat_fish=`, `fpad.cheat_fish=` | in `BOF3X_FKEYS` | none | `WinGame_Action` (§13) |
| An examining member always learns the enemy's skill | `cheat.learn=` 0 / 1 | `BOF3X_LEARN=1` when on | off | our `Battle_MemberRollByAction` `0x453910` answers 1 after its refusals (§8) |
| The faerie village's speed | `cheat.faerie=` 0..10 | `BOF3X_FAERIE=n` when not 1 | 1 | the village's reads of the battle count, times n (§9) |

Unset, nothing here changes a byte or a number: every harness and oracle
run leaves the variables unset, and the `battle_flow` fuzz compares ours
against the original with the multipliers at 1. A multiplier that is not a
whole number 0 or more is a `Fatal`, as a wrong `BOF3X_FILTER` is; one above
10 is clamped to 10 with a log line (§2b).

## 2. The multipliers

The sibling scales the fallen enemy's record before the original adds it to
the battle totals, because on the PlayStation the addition is overlay code
it cannot edit. Here the addition is ours: `Battle_EnemyDefeated` adds the
enemy's u16 EXP (`+0x96`) and zenny (`+0x94`) to the totals `0x904AEC` /
`0x904AF0` ([`battle_flow.md`](battle_flow.md) §2), so it multiplies the
yield on the way in and leaves the record alone. The results screen, the
per-member split and any level-ups read the totals, and follow; the
sibling's proof of the same source (its 84 EXP → 840, counter ticks the
same) is the reason to expect that, not a measurement made here.

0 grants nothing - the sibling verified a no-level-up run under it in play
(2026-09-13); not tried here yet. 10 is the ceiling since 2026-10-03 (§2b);
it was 50, the sibling's.

### 2a. The EXP that does not come through `Battle_EnemyDefeated` (2026-10-03)

The owner, 2026-10-02: Balio and Sunder's second fight ignores
`cheat.exp=0`. An immediate scan of `.text` for the totals' addresses
(`0x904AEC`, `0x904AF0` as 32-bit operands; group CH's scratch
`scan.py`, capstone) finds every instruction that names them. Leaving out
the readers and the zeroing (`0x42E5xx` battle set-up, ours since round
eleven as `battle_phases.cpp`; `0x4319xx` / `0x431Exx..0x4320xx`, the result
screen, ours as `battle_result.cpp`), three places **write** the EXP total:

| Address | Function (ours since) | What it writes |
|---|---|---|
| `0x437482..` | `Battle_EnemyDefeated` (round seven, `battle_flow.cpp`) | `+=` the fallen enemy's `+0x96` - scaled since DIV-0045 |
| `0x43A1B3` | `Boss16_End` (round eleven, `boss_sc.cpp`) | **`=`** enemy 1's `+0x96` + enemy 0's, on a win (`0x904AE8` bit 1) |
| `0x43D618` | `BossWeretigr_EndMove` (round eleven, `boss_sa.cpp`) | `+=` the acting enemy's `+0x96`, with `0x904AE8 \|= 2` |

and one writes the zenny total, `Battle_EnemyDefeated` (`+0x94`), besides
the result screen's own half-again bonus, which reads the scaled total.

`Boss16_End` is the end hook of `Boss_SetupTable[16]`, the second fight of
`BOSS013` (Balio, Sunder and Nina, kinds 13, 14, 17;
[`boss_sc.md`](boss_sc.md) §1.3). Balio's and Sunder's hit hooks put HP 0
back to 1 in any fight, so in fight 16 their EXP should never pass through
`Battle_EnemyDefeated` (read, not measured); the end hook writes the
battle's EXP outright from the two records, and because it stores rather
than adds, it replaces whatever `Battle_EnemyDefeated` had accumulated
either way. So under `cheat.exp=0` the second fight paid the full award:
the report, explained by the code. `BossWeretigr_EndMove`
(fight 33, Weretigr, [`boss_sa.md`](boss_sa.md)) is the same class: an
end-of-fight walk that adds the enemy's EXP itself.

Both now multiply by `Cheats_ExpMultiplier()` (DIV-0045, amended): the
second fight's sum times n, Weretigr's addend times n. Zenny needs nothing:
neither hook touches `0x904AF0`, so fight 16 pays only what
`Battle_EnemyDefeated` paid (scaled), as the original pays only that.

**The first fight** (`Boss_SetupTable[13]`, the owner's
`balioAndSunder_1.txt`): its end hook `Boss13_End` `0x43A000` writes no
total (`0x903848 = 0x32`, then `0x446DE0` or `0x446E20` by the win bit -
symbols.toml), and its set-up gives Balio and Sunder HP `0xFFFF` with the
same HP-0-to-1 hit hooks. So by the code the first fight has no EXP path
but `Battle_EnemyDefeated`, which honours the switch. Not measured: §5
names the run that would show it.

### 2b. The cap: 10 (2026-10-03)

The owner, 2026-10-02: 50 is humorously large for this game; stop at 10.
The launcher's sliders run 0..10 with a tick at each step. An ini saved
while the cap was 50 may hold more (the owner's own had `cheat.zenny=50`):
the launcher reads any whole number up to 1,000,000 and passes it on, the
DLL clamps it to 10 and logs `DIV-0045    BOF3X_ZENNY=50 is above the cap,
10 used`, and the Cheats dialog shows the slider at 10 and saves 10 when
OK'd. A value set by hand in the environment is treated the same. Not a
`Fatal`: the owner should not be locked out of the game by their own file.
Text that is not a number, or a negative one, is still a `Fatal`.

## 3. The steal roll on the PC

The sibling found the roll inside each steal ability's own BMAGIC overlay
(Pilfer `MAGIC065.EMI`, Steal `MAGIC216.EMI`), the same routine twice. The
port compiled those overlays into the exe, so the routine is there twice
too. Found 2026-09-24 by searching `BOF3.exe` for the rate table
`[0, 1, 3, 6, 12, 16, 32, 32]` (two hits, `0x65AC20` and `0x65C204`) and the
code that indexes each (an immediate scan of `.text`; `pe_xref.py` misses
an indexed operand):

| Ability | State step | Rate table | `Rand` | `and eax, 0xFF` | Compare |
|---|---|---|---|---|---|
| Pilfer | `0x4B54F0` | `0x65AC20` | `0x4B5688` | `0x4B5690` | `cmp eax, edi` |
| Steal | `0x4F5140` | `0x65C204` | `0x4F51E6` | `0x4F51EE` | `cmp eax, esi` |

Read off the disassembly (`tools/pe_disasm.py`), the same terms in the same
order as the PSX's `0x801EEE74..0x801EF000` in the sibling's `STEAL.md`:
the attacker's agility from the party record (`0x802DE8` table, actor byte
`0x904B34`) less the enemy's (`0x93BA18`, target byte `0x904B44` - 3, 0x118
a record), nine compares to a tier 12 .. 4 (≥ 49, 29, 19, 9, −10, −20,
−30, −50), the enemy's steal level `+0x1A` (`0x93BA0A`) into the table,
`Rand` (`0x5B93D2`, the CRT's), the low byte against level × tier; on a
pass the enemy's drop-1 item `+0x18` (`0x93BA08`) into the inventory
(`0x590BB0`), message 0x38, item and level cleared - and 0x39 or 0x3A
(inventory full, nothing to steal) otherwise.

The cheat is the sibling's patch: the mask's immediate `0xFF` becomes `0`
at both sites, so the random byte is 0 and `0 < level × tier` passes
whenever the enemy's chance was above zero. `PatchBytes` checks the
immediate with the compare after it (`FF 00 00 00 3B C7` / `.. 3B C6`)
before writing. What does not change: an enemy at level 0 stays
unstealable, an enemy with nothing still says so, and the routine clears
the item on success, so a second attempt finds nothing.

Why a byte patch and not a takeover: the roll sits inside two state steps
of ~0x270 bytes each that are not yet ours, and the divergence is one
operand - the same case as DIV-0012's filter immediates.
`BOF3X_ORIGINAL=Cheat_StealAlways` leaves both sites alone.

## 4. Verification

- 2026-09-24, headless (`BOF3X_SELFTEST_ONLY=1`) with `BOF3X_STEAL=1
  BOF3X_EXP=10 BOF3X_ZENNY=3`: the log has `DIV-0045 EXP x10, zenny x3`,
  `patch ON Cheat_StealAlways 6 bytes at 0x004B5691` and `... 0x004F51EF`,
  `DIV-0046 steal always succeeds`; every inject and start-up self-test as
  before. `BOF3X_EXP=99` ends the process with `FATAL: BOF3X_EXP must be
  0..50`.
- The same day, the recorded combat route (`tools/recipes/combat_ab.txt`,
  [`input-script.md`](input-script.md)) under `BOF3X_STEAL=1 BOF3X_EXP=10
  BOF3X_ZENNY=3` against a clean run at the same window size
  (`analysis/shots/combat_cheats` / `combat_clean2`; the older `combat_a`
  is 640 x 480 and the window now opens at the owner's saved size): 43
  captures, 6 differ. Capture 960: "You couldn't steal anything!" clean,
  "You grabbed Marbles!" with the cheat; 1740..1860: the item list with
  Marbles as a sixth entry, 6/128 against 5/128; 2520..2580: the results'
  message a phase apart (the EXP counter ticks longer for a larger total).
  The owner watched the run: the Marbles steal, and the kill's 3 EXP shown
  as 30. Owed: the zenny line read off the results screen.
- 2026-10-03 (fix wave, group CH), headless, `BOF3X_SELFTEST_ONLY=1`:
  `BOF3X_EXP=0 BOF3X_ZENNY=50` logs `DIV-0045    BOF3X_ZENNY=50 is above
  the cap, 10 used` and `EXP x0, zenny x10`, and starts; `BOF3X_EXP=abc` and
  `BOF3X_ZENNY=-1` are `FATAL: ... must be 0..10`. With the variables unset
  the `boss_sc`, `boss_sa` and `battle_flow` fuzz pass, 0 mismatches. With
  `BOF3X_EXP=0` the `boss_sc` fuzz mismatches in `Boss16_End` only (3,033
  of 24,000 rounds) and `boss_sa` in `BossWeretigr_EndMove` only (2,007 of
  6,000), the first differing byte `0x904AA0 + 0x4C` = `0x904AEC` each time:
  the multiplier now reaches both stores and changes nothing else those
  fuzz groups cover. `BOF3X_SHADOW='*'` with the variables unset: exit 0, 997 fuzz summaries all at 0
  mismatches, 7,687 ours (narrow; nothing here is widened by DIV-0041).

## 5. For the coordinator's live check (owed, 2026-10-03)

Headless only in the fix wave, so the in-game half is prepared here, not
run. Two questions: does the second fight now pay 0 EXP under
`cheat.exp=0`, and does the first fight (which, by §2a, has no other EXP
path) pay 0 too.

**The settings.** The brief says the owner recorded both recipes with
`cheat.exp=0`, `cheat.zenny=50`, `cheat.steal=1`; the main checkout's
`build/bof3x.ini` read `exp=1 zenny=1 steal=1` on 2026-10-03, and the
`recipes_1003` / `reach_*_1003` runs' logs have the DIV-0046 line and no
DIV-0045 line, so they ran with both multipliers at 1. Pass the recording's
values in the environment, which the launcher never overrides. On this
build `BOF3X_ZENNY=50` becomes 10 (§2b): a smaller purse could only change
the replay if the route spends money, which is not known (a guess - the
owner would know).

**The recipe copies.** The group's scratch script `recipe_peeks.py`
(`<session scratchpad>/fixwave/ch/`; copies already made there as
`balioAndSunder_1_peeks.txt` and `balioAndSunder_2_peeks.txt`) inserts,
every 30 frames, `peek` lines for the EXP total `0x904AEC` (u32), the zenny
total `0x904AF0` (u32), the battle-end bits `0x904AE8` (u8; bit 1 = won)
and the fight id `0x904AAA` (u8; `0x0D` the first fight, `0x10` the
second). A peek takes no frame (`input_script.cpp`, `Kind::Peek`) and a
split `wait`/`hold` plays the same frames, so the copy is the recording
frame for frame (6,327 and 21,834 frames, both checked). For pictures as
well, run `tools/recipe_shots.py` on the owner's recipe first and
`recipe_peeks.py` on its output (it passes `shot NAME 1` frames through).

**The runs**, from the main checkout, with this branch's build:

    python tools/input_run.py <scratch>/fixwave/ch/balioAndSunder_2_peeks.txt --out analysis/shots/fix1003_ch/bs2 --lang en --no-front --env BOF3X_FILTER=point --env BOF3X_EXP=0 --env BOF3X_ZENNY=50 --env BOF3X_STEAL=1
    python tools/input_run.py <scratch>/fixwave/ch/balioAndSunder_2_peeks.txt --out analysis/shots/fix1003_ch/bs2_orig --lang en --no-front --original Boss16_End --env BOF3X_FILTER=point --env BOF3X_EXP=0 --env BOF3X_ZENNY=50 --env BOF3X_STEAL=1
    python tools/input_run.py <scratch>/fixwave/ch/balioAndSunder_1_peeks.txt --out analysis/shots/fix1003_ch/bs1 --lang en --no-front --env BOF3X_FILTER=point --env BOF3X_EXP=0 --env BOF3X_ZENNY=50 --env BOF3X_STEAL=1

(the `# save` header comes through the copy). Read the `input       peek`
lines out of `build/bof3x.log` after each, and check it also has
`DIV-0045    BOF3X_ZENNY=50 is above the cap, 10 used`.

**What right and wrong look like.**

- Second fight, ours: once `fight` reads `0x10` and `battle_end` gains bit
  1 (`& 2`), `exp_total` stays 0 through the result screen. Wrong: a
  non-zero `exp_total` after the win.
- Second fight, `--original Boss16_End` (Capcom's store): `exp_total`
  jumps to the two enemies' sum at the win - the owner's report reproduced,
  the before half of the A/B.
- First fight: `fight` `0x0D`; `exp_total` 0 throughout. Whether that fight
  ends in a win at all (`battle_end & 2`) is worth reading off too - if bit
  1 never sets, the first fight pays no EXP in any setting, cheat or not.
- `zenny_total`: whatever the kills paid, times 10 now (it was times 50);
  in the second fight probably 0 throughout (the same hit hooks, so no
  `Battle_EnemyDefeated` for Balio or Sunder - read, not measured).

**Frames to shoot.** The result screen's frame is not known before the
first run. From the second fight's peeks take the frame F where
`battle_end` first has bit 1; a `recipe_shots.py --every 30` copy shot over
F..F+600 shows the EXP line (`BattleResult_SplitExp` first turns the total
into a member's share and the counter ticks it down, so a right picture
reads 0 and a wrong one the share). For the owner: one picture of the
second fight's result screen on ours under `cheat.exp=0`.

## 6. Every enemy's HP gauge and Identify stats (DIV-0187, 2026-10-29)

A player asked for every enemy's HP bar shown instead of hidden. The owner
named the lever: the enemy's "discovered" byte, which also opens Identify's
panel and the bosses' gauges.

**What the byte is.** Each enemy record's byte `+0x8F` (`records.h`
`BattleEnemy::kind_flag`). Three readers, all ours:

| Reader | Reads it as |
|---|---|
| `EnemyGauge` in `BattleWin_DrawTargetEnemy` `0x443B10` and `BattleWin_DrawEnemyStatus` `0x443D90` (`battle_windows.cpp`) | 1: the HP bar; else the ":" glyph of value 0xFFFF |
| `Identify_DrawEnemy` `0x4B11F0` (`magic_s12.cpp`) | not 0: the six element glyphs, EXP and zenny; else question marks |
| `Identify_Roll` (`magic_s12.cpp`) | not 0 and the roll hits: `Identify_MarkSeen`; else the cast fails |

Two writers, both ours: `Battle_SetupEnemy` `0x494320` copies
`Battle_EnemyKindFlag(kind)` `0x494EA0` - bit `kind` of the set at `0x904068`
(the save's flag block, `Cond_Flags + 0xD8`), which `Battle_EnemyDefeated`
`0x437470` sets through `Battle_SetEnemyKindFlag` `0x494ED0` (its only
caller) when one of that kind falls. So the byte reads "a kind the party has
beaten before", and a kind shows its gauge and stats from its second
meeting. `Battle_PlaceBossActor` `0x494570` writes 0 for an event battle's
actors: a boss never shows either, except Beyd's two fights, whose enter
hooks write 1 (`boss_se.md`).

**The switch.** `Cheats_Inject` reads `BOF3X_ENEMY_INFO` (0 or 1, unset is
off, anything else a `Fatal`) into `Cheats_EnemyInfoShown()`. With it on,
`Battle_SetupEnemy` writes 1 after reading the kind's bit (the read stays,
as the original's does), and `Battle_PlaceBossActor` writes 1 instead of 0.
Nothing writes the bit set: the save still records what the party beat, and
with the switch off the game is where it would have been. Each module's
inject checks that its writer is ours when the switch is on
(`BattleSprites_Inject`, `Rest3G_Inject`): a `BOF3X_ORIGINAL` or `BOF3X_OFF`
that leaves Capcom's writer in place is a `Fatal`, never a cheat half on.

Why per spawn and not the bit set: setting every kind's bit would rewrite
the player's save at the first battle, lose the kill record for nothing, and
still miss the bosses, whose writer ignores the set.

**Verification.** 2026-10-29, headless (`BOF3X_SELFTEST_ONLY=1`, a clean
copy of the four launcher files under `C:\Users\kerok\bof3x-runs\ei1029`):

- unset, `BOF3X_SHADOW='*'`: exit 0, every fuzz group at 0 mismatches;
- `BOF3X_ENEMY_INFO=1 BOF3X_SHADOW=battle_sprites`: the log line `DIV-0187
  every enemy shows its HP gauge and its Identify stats, bosses too`, and
  the fuzz differs in `Battle_SetupEnemy` alone, 2,237 of 3,000 rounds (the
  rounds whose kind bit was 0), call logs 5 / 5 (the bit is still read), 31
  other functions at 0;
- `BOF3X_ENEMY_INFO=1 BOF3X_SHADOW=rest_3g`: differs in
  `Battle_PlaceBossActor` alone, the first differing byte each time `0x93B960
  + 0x128 n + 0x8F` - the record's `+0x8F`, nothing else;
- `BOF3X_ENEMY_INFO=2`: `FATAL: BOF3X_ENEMY_INFO must be 0 or 1`;
- `BOF3X_ENEMY_INFO=1 BOF3X_ORIGINAL=Battle_SetupEnemy` and
  `=Battle_PlaceBossActor`: `FATAL: BOF3X_ENEMY_INFO=1 needs <writer> ours,
  and it is disabled`.

Owed: the owner's eye - an ordinary fight with a kind never beaten (the bar
under the name from turn one) and a boss (the bar, and Identify's numbers);
the Cheats sub-page's new group, 176 dialog units high now.

## 7. The minigames cannot be failed (DIV-0188, 2026-10-30)

The owner's call, with the groundwork laid for every minigame: one switch,
`BOF3X_NO_FAIL=1` (`cheat.no_fail=1`, the "You cannot fail a minigame" box
in the Cheats sub-tab's Minigames group), read by `Cheats_Inject` into
`Cheats_MinigameNoFail()` (0 or 1, unset is off, anything else a `Fatal`).

**Why per minigame.** The engine has no "minigame" state. Each minigame is a
state of its own subsystem, armed by its area's or chapter's own code, and
judges the player's attempt in a step of its own
([`button-tests.md`](button-tests.md) 2.2):

| Minigame | Where it lives | Judged in | Under the switch |
|---|---|---|---|
| the rope pull (area 75) | `Field_ModeTailKinds[30]`, armed by `Area75_ArmTail30` | `Area75_PhasePlay` `0x40E330`: more than three presses out of turn, more than 0x1E idle frames or the counters more than 0xC8 apart send the pull to `Area75_PhaseMissed` | **yes**: the judgement skipped, the pull runs until the player's counter reaches the mark |
| the lighthouse valve (area 77, chapter 6) | effect kind `0x45`, the oscilloscope gauge, spawned by `Scena06`'s run (`scena_sc6.cpp` 1626), which then steps on its row's flag 0x26: set, "The main valve is open!"; clear, "Whoops! The boiler stopped" | `EffectKind45_Aim` `0x477370` (`effect_2d.cpp`): a confirm press sets flag 0x26 only with the trace's offset at 8 and its phase within 0x1C..0x24; `EffectKind45_Tune` `0x477250`, the state before it: a confirm press ends the gauge with the flag as it was (clear) - too soon | **yes**: a confirm press sets the flag in either state; cancel stays a cancel |
| the chop (area 8, chapter 1) | effect kind `0x55`, the thirty-second clock and the count, spawned with kind `0x15` by `Scena01_Scene06` step 0x11; step 0x14 reads the cue byte `0x90384A`: bit 7 the win (step 0x19), clear the second attempt (step 0x15) | `EffectKind55_Finish` `0x47EB30` (`effect_2g.cpp`): at the clock's end bit 7 of the count `0x90384B` always, of the cue only at a count of 16 or more | **yes**: the cue's bit 7 at any count |
| the well (area 68, the Wellkeeper's) | effect kind `0x8C`, placed by `Scena11_Scene5` step 6: two timed windows of presses, the leader steered a step between them, the second count judged against the first | every loss goes to state 0x16, `EffectKind8C_Fail` `0x48B1F0` (`effect_4b.cpp`): no press in the first window, 0x1C frames without one in either, or the counts more than one apart; it writes the step byte 8 (the retry offer), the pass `EffectKind8C_Pass` writes 0xF | **yes**: state 0x16 ends as the pass |
| the shisu (game mode 10's step 1, `GameMode10_Steps` in [`rest_3g.md`](rest_3g.md); the SHISU overlay's twins) | `Shisu_*` (`rest_2b.cpp`): four counts given, the kneads, the scale index | `Shisu_Result` `0x57E160` ranks `Shisu_Score`'s score: 0x32 or less a failure, then six prizes at 0x5A, 0x78, 0x96, 0xAA and 0xB4; rank 5 is the best | **yes**, the owner's call: the score raised to 0xB4 before it is ranked - the best prize always |
| the antenna dial, the ram (area 121), the dock's parts menu (area 128) | the button round's sites | not read yet | no route yet |
| the crane (area 135); the legendary sailor's tides | - | not read | **no**, the owner's call (2026-11-03): skill games, not failable in the way the others are; the tides have a switch of their own since 2026-12-22 (§11) |

The lighthouse is not among the button round's seven sites: its gauge reads
the confirm and cancel button sets (`Field_ConfirmButtons`, `Field_CancelButtons`),
not a hard-coded bit, so the Config swap never touched it. Finding it was a
replay of the owner's recording with `watch` and `peek` lines (the area word
`0x904EFC` 0x4D, the live effect slots' kinds): no tail kind changes in the
area, and the only effect alive through the meter is kind `0x45`.

A minigame joins the switch when a recorded route reaches it (the owner
records the start with `BOF3X_RECORD`, [`button-routes.md`](button-routes.md)
5), its judgement is read, and a variant of the route that loses without the
switch is seen to go on with it. The module that owns a guarded function
checks at inject that the function is ours when the switch is on
(`AreaW1f_Inject`, `Effect2D_Inject`): a `BOF3X_ORIGINAL` or `BOF3X_OFF` that
leaves Capcom's judgement in place is a `Fatal`, never a cheat half on.

**The rope pull.** `Area75_PhasePlay` runs the move's presses, counts the
move's frames down, and - unless the press flags' bit 8 - judges: more than
three early presses (`0x93C347`), more than 0x1E idle frames (`0x93C348`) or
`CounterGap()` over 0xC8 set the phase byte `0x93C340` to 3, and
`Area75_PhaseMissed` ends the attempt (Cond row 10 flag 1, tail state 0x1E).
With the switch on the function returns before that judgement. The moves,
the rhythm table, the two counters, the sounds and the other side's pulling
are as they were; `Area75_PhaseDeal` still ends the pull at the mark
(the player's counter at 0x1F4 or less, phase 4).

**Verification.** 2026-10-30, headless (`BOF3X_SELFTEST_ONLY=1`, a clean
copy of the four launcher files under `C:\Users\kerok\bof3x-runs\rope1030\T`):

- `BOF3X_NO_FAIL=1 BOF3X_SHADOW=area_w1f`: the log line `DIV-0188 the
  minigames cannot be failed (BOF3X_NO_FAIL)`, and the fuzz differs in
  `Area75_PhasePlay` alone, 3,490 of 6,000 rounds, the first differing byte
  each time `0x93C340` (the phase byte), the group's 30 other functions at 0;
- `BOF3X_NO_FAIL=2`: `FATAL: BOF3X_NO_FAIL must be 0 or 1`;
- `BOF3X_NO_FAIL=1 BOF3X_ORIGINAL=Area75_PhasePlay`: `FATAL: BOF3X_NO_FAIL=1
  needs Area75_PhasePlay ours, and it is disabled`;
- `BOF3X_NO_FAIL=1 BOF3X_SHADOW=effect_2d`: differs in `EffectKind45_Tune`
  (3,179 of 6,000 rounds) and `EffectKind45_Aim` (4,794) alone, the group's
  52 other functions at 0; `BOF3X_ORIGINAL=EffectKind45_Aim` with the switch:
  `FATAL: BOF3X_NO_FAIL=1 needs EffectKind45_Tune and EffectKind45_Aim ours,
  and one is disabled`;
- unset, `BOF3X_SHADOW='*'`: the rope pull's build, 766 groups, 0 mismatches,
  exit 0 (about 25 minutes); the build with both minigames, again 766 groups, 0 mismatches, exit 0.

Live, the same day, from the owner's two recordings (`tools/recipes/ropeMiniGame.txt`,
`lighthousePowerMiniGame.txt`, their saves in `tools/recipe_saves/`), replayed on
a clean launcher copy at x8 / x4 with shots (`C:\Users\kerok\bof3x-runs\rope1030`,
the sheets `sheet_idle_*.png`, `sheet_l_*.png`):

- the rope pull, the player's first turn of presses (recipe frames
  1,634..1,762) made idle (`rope_idle.txt`): unset, "You failed..." at frame
  1,740 and the foreman's "if you feel like trying again"; with the switch the
  pull runs on - the other side pulls ahead, the counters turn red past 0x96
  apart, the player's later turns pull back - no loss through frame 3,300;
- the lighthouse, the valve press (frame 817) moved 40 frames early and 40
  frames late (`light_early.txt`, `light_late.txt`): unset, "Whoops! The boiler
  stopped" both ways; with the switch, "The main valve is open!" both ways;
- the recordings as made (a pull won, a valve opened) replay the same with the
  switch unset, under the owner's ini and under none.

**The chop** (2026-10-30, afternoon; the owner's recording
`tools/recipes/bunyanHouseChoppingMiniGame.txt`, its save in
`tools/recipe_saves/`). The recording replayed with the scenario counters
watched: area 8 from recipe frame 251, the chop's cue `0x90384A` first set at
11,495, a hit about every thirty frames, the count at 0x15 (21) by 12,370, the
clock's end at 12,396 - the cue's bit 7 and the count's together, so the
judgement is `EffectKind55_Finish`, not the scene (the docs' earlier guess of
`Scena01_Scene06` step 0x12 was the swing). Under the switch the function
sets the cue's bit 7 at any count. Verification (`C:\Users\kerok\bof3x-runs\rope1030`):

- `BOF3X_NO_FAIL=1 BOF3X_SHADOW=effect_2g`: differs in `EffectKind55_Finish`
  alone (746 of its 4,000 rounds), the group's other 57 functions at 0; unset,
  232,000 rounds over 58 functions, 0 mismatches, exit 0; `BOF3X_NO_FAIL=1 BOF3X_ORIGINAL=EffectKind55_Finish`: `FATAL:
  BOF3X_NO_FAIL=1 needs EffectKind55_Finish ours, and it is disabled`;
- live, every pad word of the chop's window (11,495..12,396) cleared
  (`chop_nopress.txt`, the sheets `sheet_chop_np_*.png`): unset, the count's bit 7 alone at 12,396, the cue's clear, Bunyan's "Humph! Only 0...?", "I'm afraid you haven't learned your lesson yet...", "Try again" and a second thirty seconds from 12,848;
  with the switch, both bits at 12,396, Bunyan's "Hmmm... 0", "Not bad...", Teepo's "There! We worked, didn't we" and the scene's end;
- the recording as made (21 hits, the chop won) replays the same with the
  switch unset. It ends on the title after F9 twice from the field (pause,
  then restart), so its tail is a `wait`, not a `quit`.

The full `BOF3X_SHADOW='*'` run outside the repo wants `--game` as an
absolute path to the tooling install (`<repo>\bof3`). The rope pull, the
valve and the chop merged as PR #172 once the owner had seen the pages, a
pull with the box on, the chop and its count box under `en-US`
(2026-10-31).

The count's one-glyph word after the number, which the owner saw during the
same recording, is a localisation defect, not a cheat's business: DIV-0064's
group 25 (the same afternoon) draws the chop's count box as the disc does -
the West's narrower box and the count alone, the Japanese build's glyph only
under its own layer. The owner's install picks it up when the launcher
rebuilds the stale `loc` step at its next setup prompt.

The launcher: the cheats on two pages since this change (the owner's call,
so the page does not crowd) - the Cheats sub-tab carries a third row of
buttons, Page 1 and Page 2 (the owner's word over a second Cheats sub-tab,
the same afternoon): Page 1 holds the battle rewards and stealing, Page 2
the enemy information (DIV-0187) and the minigames; either page's Defaults
resets every cheat. The sub-tab buttons are placed per tab, each as wide as
that tab's longest label, and the third row likewise under them; the row
shows only over a sub-tab with more than one page (`config_dialog.cpp`
`SubPage::sheet`, `IDC_SHEET0`). `tools/launcher_host/dialog_test.py` checks
the rows and both pages (`cheats_page1.png`, `cheats_page2.png`) and passes
as on `main` (its two mod-zip failures are `main`'s too, 2026-10-30).

Owed: the owner's eye on the two pages, on a pull, a valve or a chop played
with the box on, and on the chop's count box under `en-US` once the layer is
rebuilt (seen and approved 2026-10-31).

**The well** (2026-11-03; the owner's recording
`tools/recipes/vinegarMinigame.txt`, its save in `tools/recipe_saves/`). The
recording replayed with the area word, the scenario counters and the twenty
effect records watched: area 68 (`0x44`) from recipe frame 280, effect kinds
`0x8C` and `0x8B` spawned in records 0 and 1 at 810, kind `0x8C` released at
1,273 with the chapter's step byte (`0x8034E5`) 8 - the loss, "Didn't quite
get it, eh?". The replay loses (whether the owner's own attempt did is theirs
to say). Every losing path of kind `0x8C` goes through state 0x16,
`EffectKind8C_Fail`; under the switch that state does what the judged pass
does (the frame count 0, then `EffectKind8C_Pass`: the counter `0x903848` 0,
the step byte 0xF). Verification (`D:\bof3x-runs\vin1103`):

- `BOF3X_NO_FAIL=1 BOF3X_SHADOW=effect_4b`: differs in `EffectKind8C_Fail`
  alone (3,999 of its 4,000 rounds, the first differing byte `0x8034E5`), the
  group's other 65 functions at 0; unset, 264,000 rounds over 66 functions, 0
  mismatches; `BOF3X_NO_FAIL=1 BOF3X_ORIGINAL=EffectKind8C_Fail`: `FATAL:
  BOF3X_NO_FAIL=1 needs EffectKind8C_Fail ours, and it is disabled`;
- live, the recording as made: unset, the step byte 8 at 1,273, the
  Wellkeeper's "Didn't quite get it, eh?" and the offer to try again; with
  the switch, 0xF at the same frame, "You did it!" and "Thanks so much!".

**The shisu** (2026-11-03; the owner's recording
`tools/recipes/shisuMinigame.txt`, its save in `tools/recipe_saves/`). Not a
failure to remove but a score: the owner's call is that the switch gives the
best prize. `Shisu_Result` raises a score below 0xB4 to 0xB4 before it ranks
it, so the rank is 5 and `Area130_TailGiveItem` hands out its item. The
terms, the items taken and a screen left with no round run are unchanged.
Verification (`D:\bof3x-runs\vin1103`):

- `BOF3X_NO_FAIL=1 BOF3X_SHADOW=rest_2b`: differs in `Shisu_Result` alone
  (2,352 of its 4,000 rounds; the first differing byte the score `0x9399FC`
  or the counter `0x90384B`), the group's other 37 functions at 0; unset,
  152,000 rounds over 38 functions, 0 mismatches; `BOF3X_NO_FAIL=1
  BOF3X_ORIGINAL=Shisu_Result`: `FATAL: BOF3X_NO_FAIL=1 needs Shisu_Result
  ours, and it is disabled`;
- live, the recording as made (the counts 1, 15, 2, 5; the score 0x76 at
  recipe frame 1,845): unset, the rank 1 and "You got Wisdom Seed!"; with the
  switch, the score 0xB4, the rank 5 and "You got Shaman'sRing!".

`vinegarMinigame` is the owner's name for the well, not the docs'. The well
and the shisu joined the switch as PR #198. A public write-up of the shisu
(a GameFAQs thread, "Shisu Quest Reverse Engineered") gives the same score
formula and thresholds as `Shisu_Score` / `Shisu_Result` read here - an
outside cross-check, not the source of the reading. The owner played with
the no-fail cheats on 2026-11-07 and found them working
([`owner-review.md`](owner-review.md)).

**The shisu's ingredients in Parch** (2026-11-21, IDEAS I72; the owner's
call: "replace the first 4 items (vitamin, antidote, eye drops, panacea)").
With the switch on, the item seller of Parch (shop record 36, area 130)
offers the shisu's four ingredients - the items `Shisu_Result` takes, in its
order - in place of the first four entries of its list; the other seven
entries are as before. `ShopMode_Begin` writes the four pairs into the
record when record 36 opens in area 130 and writes Capcom's four back when
it next opens in another area, so the change is the one seller's - a
guard: no other area's script places record 36 (every placement script
walked, 2026-11-21; DIV-0188's amendment has the count). The
price is the owner's call of the day, 1 zenny for the three that have a base
price of 0 - and it is what the shop does with a 0 already: the list, the
detail and the purchase all scale the price through `Shop_ScalePrice`, which
answers 1 in place of 0, so no price is written (`Shop_SellPrice` buys them
back for 0, as it did). `ShopMode_Inject` is the
`Fatal` when `ShopMode_Begin` is left as Capcom's under the switch.

The box's note on Page 2 and the ini's comment no longer list the minigames
(the owner's word, 2026-11-03): "Every minigame ends in a win. A minigame
with a score gives its best prize." The table above is the list.

Next under the switch: the antenna dial, the ram (area 121) and the dock's
parts menu (area 128), as recordings reach them. **Left out on purpose**
(the owner's word, 2026-11-03): the crane game and the legendary sailor's
tides - "they're both skill games, but not really 'failable' in the same
way as some of the others". Neither is read or guarded.

### 7a. One switch for each minigame (2026-12-22)

The owner's word, once the groups had made room: each minigame has its own
box. `BOF3X_NO_FAIL` and `cheat.no_fail` hold a list with commas
(`src/common/minigames.h`, read by the launcher and the game):

| Word | Minigame | Guarded function |
|---|---|---|
| `rope` | the rope pull | `Area75_PhasePlay` |
| `valve` | the lighthouse valve | `EffectKind45_Tune`, `EffectKind45_Aim` |
| `chop` | the wood chopping | `EffectKind55_Finish` |
| `well` | the well | `EffectKind8C_Fail` |
| `shisu` | the shisu, and its ingredients in Parch's shop | `Shisu_Result`, `ShopMode_Begin` |

`1` is all five, so an older `bof3x.ini` keeps its meaning, and the launcher
writes `1` when all five are on; `0` or unset is none. In the game any other
word is a `Fatal`. A function left as Capcom's stops the game only when its own
minigame is asked for. A new minigame is a word more in that file, a box and
its guard.

**Verification.** 2026-12-22, headless, Windows, the 32-bit build, under
`C:\Users\kerok\bof3x-runs\cheats1222`; `BOF3X_SHADOW=area_w1f,effect_2d,effect_2g,effect_4b,rest_2b,shop_states,boss_se`.
Unset, 0 mismatches. Each word alone differs in its own functions and no
other: `rope` 3,490 rounds, `valve` 7,934, `chop` 746, `well` 4,000, `shisu`
2,289 - the counts of the single switch above. (A run stops after the first
file that differs, so each was run by itself.) `BOF3X_NO_FAIL=crane` and `=2`
are a `Fatal`; `chop` with `BOF3X_ORIGINAL=EffectKind55_Finish` is a `Fatal`
that names `chop`, and `rope` with the same starts. The launcher's
`config_tests` read and write each form. Not played since the split.

## 8. An examining member always learns the enemy's skill (DIV-0226, 2026-11-12)

The owner's request: the "100% learn chance" of the *Definitive Edition*
romhack as a switch of ours. `BOF3X_LEARN=1` (`cheat.learn=1`, the "Examine
always learns the skill that the enemy uses" box in the Cheats sub-tab's
Rewards and skills group), read by `Cheats_Inject` into `Cheats_LearnAlways()` (0 or 1, unset
is off, anything else a `Fatal`).

**The roll.** When an enemy acts, `Battle_PickFlag8Member` `0x4537A0` asks
each party member one of two tests, by bit `0x200` of the action record's
u16 `+4` (`0x65C4DC + 0x18 id`), the "can be learned" bit:

| Skill | Test | Refuses | Then passes on | The notice after (`BattleAction_AbilityNotice`) |
|---|---|---|---|---|
| can be learned | `Battle_MemberRollByAction` `0x453910` | member out; not watching (`+0x130` bit 0); watching another actor (`+0x124`); the party knows the skill (`Battle_ActionBitSet`, set `0x904088`); the member's list full (`Battle_MemberListFull`) | `Rand % odds == 0`, the odds a byte of `0x64F0FC` (`0x64F104` for character index 6) by the high nibble of the skill row's `0x65C4D9 + 0x18 id` | system message `0x24`, and `Battle_SettleFlag8` files the skill |
| cannot | `Battle_MemberCoinFlip` `0x453A10` | member out; not watching; watching another actor; list full | an even `Rand` | system message `0x23`, nothing learned |

With the switch on, `Battle_MemberRollByAction` (ours,
`src/game/battle/dragon_cmd.cpp`) answers 1 where it would have rolled.
`Rand` is still called and the odds are still read, so a run with the switch
on draws the same random numbers as one with it off up to the first skill
learned. Every refusal holds: the switch does not teach a skill twice or
overfill a list. The coin flip is left alone - it decides only whether the
"cannot be learned" notice shows (the owner's reading, 2026-11-12, which
the bit confirms).

**Verification.** 2026-11-12, headless (`BOF3X_SELFTEST_ONLY=1`, a clean copy of the four launcher files under `C:\Users\kerok\bof3x-runs\la1112`, the 32-bit build, `main` `2da78ec2` merged in). Unset, `BOF3X_SHADOW='*'` exits 0 with every fuzz group at 0 mismatches. With `BOF3X_LEARN=1 BOF3X_SHADOW=battle_e6` the log line `DIV-0226 a member that watches an enemy always learns its skill` and the fuzz differs in `Battle_MemberRollByAction` alone, 330 of 6,000 rounds (the rounds that reach the roll and lose it), the stand-ins' log 6 / 6 calls each time and no state byte different - the answer alone; the group's other functions at 0. With `BOF3X_LEARN=1 BOF3X_SHADOW=battle_sprites` every function is at 0 mismatches, `Battle_MemberCoinFlip` among them. `BOF3X_LEARN=2` is `FATAL: BOF3X_LEARN must be 0 or 1`; `BOF3X_LEARN=1 BOF3X_ORIGINAL=Battle_MemberRollByAction` is `FATAL: BOF3X_LEARN=1 needs Battle_MemberRollByAction ours, and it is disabled`. `ledger_check.py`, `ledger_registry.py --check` and `ledger_switches.py --check` pass; `dialog_test.py` all ok. **Not played:** nobody has learned a skill with the switch on.

**Played by the owner, 2026-11-12** (`main` `db9619da`): "The always-learn
cheat appears to be working as intended". Not said: the owner's eye on Page 2 of the Cheats
sub-tab, which has a third group now ("Enemy skills", with no sentence under
its box: the page has no room for one).

## 9. The faerie village's speed (DIV-0243, 2026-11-21)

The owner's request (IDEAS I71): a slider, 0 to 10, that multiplies the
battles the village counts. `BOF3X_FAERIE=n` (`cheat.faerie=n`, "Faerie
development speed" in the Cheats sub-tab's Faerie village group), read by `Cheats_Inject`
with the same rules as the EXP multiplier (unset is 1, above 10 is 10 with a
log line, anything else a `Fatal`).

**The clock.** `Game_BattleCount` (`0x904134`) goes up by one a battle (the
battle case of `GameMode_Field`, its one writer). The village keeps stamps
of it and asks for the battles since a stamp. The slider does not touch the
count: every village read goes through `Cheats_FaerieElapsed(count, stamp)`,
which is `(count - stamp) x n`. The stamps stay in real battles, so the save
holds nothing new.

**The catalog: every read of the count in the village.** What each field
means is [`rest_4a.md`](rest_4a.md) section 12 (food `0x9046CA`, culture
`0x9046CC`, jobs unlocked `0x9046CB`; rooms 4 scholar, 5 merchant, 9
explorer, 0xB music, 0xD copy shop). Thresholds that are numbers in our
source are given; the ones the game reads from its tables are not (rule 1).

| # | Step | Function | Stamp | Battles | After the step | Class |
|---|---|---|---|---|---|---|
| 1 | Food changes (the hunters' power sum less twice the faerie count, a step) | `CommuSim_Mood` | the food stamp `Rest4a_StampMood` | every 5 | stamp = count (the remainder is lost) | quotient |
| 2 | A faerie is born, while food is above 4 a faerie and below 20 faeries | `CommuSim_Population` | the grow stamp | every 10, at most (food - 4 x count) / 4 + 1 at once | stamp = count | quotient |
| 3 | A faerie is lost, at food 0 with more than one | `CommuSim_Population` | the shrink stamp | every 20 | stamp = count | quotient |
| 4 | The grow stamp kept near the count while no faerie can be born | `CommuSim_Population` | the grow stamp | more than 10 behind | stamp = count - 10 | clamp |
| 5 | The shrink stamp kept near the count while there is food | `CommuSim_Population` | the shrink stamp | more than 20 behind | stamp = count - 20 | clamp |
| 6 | Culture goes up a level (below 7), one a visit | `CommuSim_LevelLit` | `Rest4a_StampLevelLit` | a cost from the game's table by level, less the culture scholars' intellect sum, at least 1 | stamp + the cost | carry |
| 7 | Jobs unlocked goes up a level (below 10), one a visit, when culture allows | `CommuSim_LevelDark` | `Rest4a_StampLevelDark` | 20 less the job scholars' intellect sum, at least 1 | stamp + the cost | carry |
| 8 | A merchant's shop level goes up | `CommuSim_TickKind5` | the room's `+4` | every max(5, (the room's `+2` + 2) x 6 - the residents' culture sum) | stamp = count | quotient, added in a byte |
| 9 | A music room's level goes up | `CommuSim_TickKindB` | the room's `+4` | every 6 - the residents' count | stamp = count | quotient, added in a byte |
| 10 | An explorer comes back | `CommuSim_TickKind9` | the faerie's `+4` | (the room's level + 1) x 6 | the faerie's state; the stamp is set when the player takes the gift | threshold |
| 11 | A copy is ready (or fails) | `CommuSim_TickKindD` | the faerie's `+4`, set when the item is given (`CommuItem_Give`) | a span from the game's table by the item's price | the faerie's status | threshold |
| 12 | The pose word of a room-8 faerie: one of three by its wait | `CommuTalk_Kind8` | the faerie's `+4` | below 20, below 40, else | none | threshold |
| 13 | The gift a faerie hands over grows with its wait: twenty steps, from 1 battle to 500 | `CommuTail_TimedGift` | the faerie's `+4` | the last row the wait reaches | stamp = count when the item is taken | threshold |
| 14 | Clearing and building: the next of the ten story flags `0xF6..0xFF` | `Field_AfterBattleTally` | none: its own count `Commu_ClearBuildBattles` (`0x9046B0`), plus one a battle while a faerie clears (first, fourth and seventh flag) or builds | 20, 40 or 60 less the clear or build power, at least 5 | the count = 0 | **a counter, not a difference** |
| 15 | An empty room's wait held still: culture scholars, job scholars, each merchant and music room | `Records_CountUnpaired`, `Records_CountUnpairedOfKind` (from `Field_AfterBattleTally`) | the four stamps of rows 6 to 9 | plus one a battle while no faerie is in the room | - | **a stamp pushed, not read** |

Not village steps, and not touched: the writes that set a stamp to the count
(the first visit, a faerie born, a faerie moved or a room's job changed on
the board, an item given to copy, a gift taken); effect kind `0x65` (the
count modulo 5); `FieldTrigger` 1 (the count in a message); the solo mode's
battle stamp. The master's test in area 50 reads its own byte.

**The two that are handled apart** (rows 14 and 15):

- Row 14 is a counter of its own, so it cannot go through the helper: it
  adds the slider's number a battle (`Cheats_FaerieSpeed()`). At 0 it stands
  still.
- Row 15 needs **no** change, which is why it is listed. The push of one a
  battle matches the count's one a battle, so the difference the helper
  multiplies does not grow while the room is empty, at any speed. Pushing
  the stamp by the slider's number would run it ahead of the count.

**What the multiplier changes at the other sites.**

- *Quotient* rows: the quotient of the multiplied difference. The stamp is
  set to the count, as before.
- *Carry* rows 6 and 7: the test is on the multiplied difference; the stamp
  moves by `Cheats_FaerieSpan(cost)`, the cost in real battles rounded up
  (13 at speed 10 is 2). Rounded up so that the stamp never passes the count
  and a remainder is lost and not gained.
- *Clamp* rows 4 and 5: the test is on the multiplied difference and the
  stamp is kept `Cheats_FaerieSpan(10)` or `(20)` behind. Without this a stamp
  20 real battles behind would be 200 village battles at speed 10: ten
  faeries lost at once the moment food reached 0, where the original loses
  one.
- *Added in a byte*, rows 8 and 9: the level takes `level + q` in a byte, so
  256 steps at once add nothing and 251 can wrap a level to 0. In the
  original that needs about 750 battles away with three musicians; at speed
  10 it is about 76. Above 1, `Cheats_FaerieSteps` stops the steps at what
  the byte holds and the level's cap applies. At 0 and 1 nothing is changed.

**What a player should know.** A change of the slider rescales the wait in
progress (15 battles at 1 read as 150 at 10). Battles fought at 0 are
counted when the slider goes above 0 again; the original's limits on a long
absence apply then, as after any long absence.

**The Definitive Edition** (DIV-0244, DIV-0245; the owner's call,
2026-11-21). Its readme's "faerie village faster" and "Examine always
learning" are not in the 1.4 patch ([`romhack-mods.md`](romhack-mods.md) 9),
so the mod asks for our switches through two behaviours in its `needs`
(`data/mods/known.toml`):

| Behaviour | With the mod on | The player's control |
|---|---|---|
| `FasterFaerieVillage` | the village's speed is 5 while `BOF3X_FAERIE` is unset, which is the slider at 1 | the slider at any other number (0, 2 to 10) wins; `off=FasterFaerieVillage` gives the original's 1 |
| `ExamineAlwaysLearns` | as the learn box on (section 8) | `off=ExamineAlwaysLearns` leaves it to the box |

5 is the owner's number, not one measured from the hack. Page 3 says under
the slider that a mod can set the speed while the slider is at 1. A mod
added before this change holds the old list in its `mod.toml`: add the patch
again to get the two.

**Verification.** 2026-11-21, headless (`BOF3X_SELFTEST_ONLY=1`, a clean copy of the four launcher files under `C:\Users\kerok\bof3x-runs\fs1121`, the 32-bit build of the branch `cheats/faerie-speed` off `main` `03c1b330`). Unset, `BOF3X_SHADOW='*'` exits 0 with every fuzz group at 0 mismatches (`rest_4a` 188,000 rounds, `rest_4b` 360,000, `field_e2` 306,000 among them): at 1 every read is the original's. `BOF3X_FAERIE=10 BOF3X_SHADOW=rest_4a` logs `DIV-0243 the faerie village counts each battle 10 times` and differs in 14,507 rounds; `BOF3X_FAERIE=0` in 16,305; the log names the first twelve of a run, all village steps of the catalog (`CommuSim_Population`, `_Mood`, `_LevelLit`, `_TickKind9`, `_TickKindD`, `CommuTalk_Kind8`), and no count by function was taken. `rest_4b` at 10 differs in 4,081 rounds, the twelve named all `CommuTail_TimedGift`; `field_e2` at 10 in 329 and at 0 in 478, the twelve named all `Field_AfterBattleTally`. `BOF3X_FAERIE=11` logs the cap and runs as 10; `BOF3X_FAERIE=x` is `FATAL: BOF3X_FAERIE must be 0..10`; `BOF3X_FAERIE=3 BOF3X_ORIGINAL=CommuSim_Mood` is `FATAL: BOF3X_FAERIE needs CommuSim_Mood ours, and it is disabled`. The launcher's host suite: 4,419 checks, 0 failures (`cheat.faerie` set, saved and read back). Page 3 captured with no screen (`--capture`, `--page game --sub 2 --sheet 2`): the group, the slider at 1 and its sentence draw. `ledger_check.py`, `ledger_registry.py --check`, `ledger_switches.py --check`, `reloc_census.py --check` and `data_census.py --strict` pass. **Not played:** nobody has visited the village with the slider off 1; the fuzz shows that the reads differ, not that the village grows as meant.

## 10. One hit defeats Zig (DIV-0267, 2026-12-22)

Asked for in issue 404 ("1 hit death for Zig"); the way is the owner's: Zig's
HP, attack, defense and agility are 1, so any hit of Beyd's is enough, Beyd
acts first, and a hit of Zig's is light. `BOF3X_ZIG=1` (`cheat.zig=1`, "Beyd
against Zig: one hit defeats Zig" in the Minigames group). `BossZig_Enter`,
Zig's entry state, writes the words in event battle 0x1B only. The gauge
shows "?" for Zig as before.

The attack and the agility joined on the day's second pass: with HP and
defense alone, a Beyd from before the training (50 HP) fell to Zig's first
blow in two runs of two. With all four he won three of three, untrained, on
his first hit. A member's attack still stops the duel.

The duel in the harness: `python tools/chapter_jump.py make bf27 --out DIR
--donors tools/recipe_saves` writes a save that opens at the duel's first
line; in the command cross, Defend is right. The runs are in the ledger entry.

## 11. The tides and the ship's engine (DIV-0268, DIV-0269, 2026-12-22)

Both asked for in issue 404; both are one branch in a function of ours in
`src/game/area/area_104.cpp`.

- `BOF3X_TIDE=1` (`cheat.tide=1`): `Area104_TideCountdown` does not count, so
  the clock of the race stands at 25.00. The only thing the clock did was send
  the boat back to area 121. The area's own links still lead out: 104.0 and
  104.1 back to area 121, 104.2 to 104.4 on to area 101.
- `BOF3X_ENGINE=1` (`cheat.engine=1`): `Area104_EngineStamina` keeps the stamina
  used and the stall at 0. Area 121's controller ends in the same function, so
  the switch is for the open sea and the race both.

**Verification.** 2026-12-22, live, en-US, under
`C:\Users\kerok\bof3x-runs\cheats1222`, each off and on.

- The sea: the owner's `overheatAndDeepSea` route up to its first press of the
  engine button, then 128 frames of it. Off: the stamina reaches 64 and the
  boat stalls, over and over, at cell 29,46. On: both bytes 0, and the boat
  sails on to the shore at 26,43.
- The race: a save made by `tools/chapter_jump.py make tide` (the race's
  entrance, with key item 0xA). The engine button held for 160
  frames, then a wait of 800. Off: the boat stalls, the clock runs, and at 0
  the boat is in area 121. On: no stall, the clock at 25.00 throughout, still
  area 104 at the end.
- Headless, `BOF3X_SHADOW=area_w2e,area_w3b`: 0 mismatches unset. With
  `BOF3X_TIDE=1` only `Area104_TideCountdown` differs (1,439 rounds), with
  `BOF3X_ENGINE=1` only `Area104_EngineStamina` (5,260). Either switch with its
  function left as Capcom's is a `Fatal`.

Not checked: a race sailed to its end with the switches on; Linux, macOS and
Android.

## 12. HP, AP, items, random battles and masters (DIV-0270 to DIV-0274, 2026-12-22)

The rest of issue 404's boxes. Each is a branch in functions of ours, and
each is a `Fatal` when it is on and one of its functions is Capcom's.

- **The game has a "takes nothing" mark, for enemies only.** An enemy whose HP
  is `0xFFFF` loses none (`Battle_ApplyDamage`, `Effect_ApplyResult`, which has
  the same for AP). Fight 13 gives it to Balio and Sunder (`BalioSunderEnter`),
  and the harness's `spell_sweep.py` to its enemies. For a party member the
  same functions have no such test: `0xFFFF` there is 65,535 HP that goes down.
  The harness keeps its party standing with HP, AP and DEF of 999. So the two
  cheats give the party the test that the enemies have, at the same places.
- **The fights that must be lost** are 0x0D (the first Balio and Sunder) and
  0x16 (chapter 5's Garr), by the owner's word; `Cheats_HpKept` has the list,
  and `kFightRules` in `src/game/solo/solo_battle.cpp` names the same two. The
  Garr fight at Angel Tower is 0x1F: it has to be won and is not in the list.
- **HP is battle only.** `Char_LoseHp`, the field's loss, is as it was.

**Verification.** 2026-12-22, en-US, under
`C:\Users\kerok\bof3x-runs\cheats1223`. Live:

| Cheat | Route | Off | On |
|---|---|---|---|
| HP and AP | `combat` | Ryu 20 to 6 HP, 11 to 7 AP; Teepo 13 to 11 AP | no change to any member |
| AP, a dragon form | `dragonTransform` | 125 to 78 | 125 throughout |
| HP, a fight to lose | `balioAndSunder_1`, fight 13 | - | the party still falls and the story goes on |
| Random battles | `combat` | the battle starts | none |
| Random battles, story fights | `balioAndSunder_1`, `preGarrFight` | - | fights 13 and 31 start |
| Items | the `fairyVillage` save, a Vitamin used from the menu | 13 to 12 | 13, and it heals |

Headless: the groups `battle_damage`, `battle_e3` to `battle_e6`,
`battle_phases`, `battle_menu_states`, `battle_window_draw`, `field_o`,
`rest_2d`, `rest_2e`, `rest_3b` to `rest_3d`, `effect_1e` and `event_ops`, 0
mismatches unset; with a cheat on, only its own functions differ. A value
other than 0 or 1 is a `Fatal`. (`event_ops` had not started since PR #214
split its source file; its line is back in `inject_all.cpp`.)

Not checked in play: a talk with a master, an item used in battle, fight 22;
Linux, macOS and Android.

## 13. Triggered cheats (DIV-0275, 2026-12-22)

The owner's design: a group of the Cheats sub-tab with a row for each cheat
that does one thing when pressed, and a key cell and a pad cell in each row.
The two actions are the last of the function keys' table
([`controls.md`](controls.md) 7), so they are stored, read and shown in red
as the others are; the Function keys page does not list them and its Defaults
leaves them. The cells start empty. A new triggered cheat is an action more
in `src/input/function_keys.h`, a case in `WinGame_Action` and a name in
`TriggeredOn`.

- **Restore** (`Cheats_RefillParty`): in battle the working records, elsewhere
  the character records; a member who has fallen is left.
- **Catch**: the press is held for 60 logic frames, and `FishingPanel_S4Run`
  takes it at the place where a reeled-in fish lands, so the game's own catch
  follows. No fish on the line: the press lapses.

Under an input recipe or the recorder the triggered cheats' keys, and only
they, are read from `BOF3X_FKEYS`, so that a recipe can press them:
`--env BOF3X_FKEYS=fkey.cheat_refill=F3` and a `hold f3 3` line. F3 is free.

**Verification.** 2026-12-22, en-US, the same folder, live:

- Restore in battle (`combat`): AP 7 and 11 back to 11 and 13, and the windows
  show it. On the map and with the menu open (the `fairyVillage` save): 143,
  46 and 76 HP back to 201, 80 and 113.
- Catch (`caughFish`): a fish 12 from the shore is caught, measured and scored,
  and the view goes back to the shore. A press with no fish does nothing.
- The launcher, with `--check --script`: a key and a pad button bound and saved,
  and red on this page and on Function keys when one key does two things.

Not checked: a pad button, in play; Linux, macOS and Android.

**A trap for captures.** At `--speed 48` the bowl under the angler is noise,
with or without the cheats (the build of `991ec7a3` too); at `--speed 8` it is
right. It most likely shows a copy of the picture from a frame that so fast a
run does not draw; that was not traced. The player's double speed was not
tried. Judge the fishing screen's picture at `--speed 8` or below.
