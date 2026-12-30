# The port's own achievement list: first draft

**Status:** DRAFT (2026-12-02; for the owner to cut, add to and rename. Built
since: `tools/achievements/list.json` is the list, [`achievements-round.md`](achievements-round.md). Trigger sources cited from `main` `c06ca0a5`.)

The first list for Recomp Achievements (IDEAS I76;
[`retroachievements-feasibility.md`](retroachievements-feasibility.md) 5 and
6). Its scope is the **shared core**: what both RetroAchievements sets (PS1 and
PSP) reward, so the subjects are ones two sets of authors chose apart. Every
name and description here is written for this project; neither set's text is
used. The PSP-only tiers (each area's pick-ups, steals, harder boss variants,
the bonus runs) are a second list, left for later.

## How the port reports them

Recomp Achievements takes `events` calls: the game calls
`rl_ach_event("<key>")` where the thing happens, and the list hosted by the
launcher turns a key into an achievement. So each row names a **key** and a
**trigger** in our code. Four trigger kinds cover almost the whole list:

| Kind | What fires it | Where it is in our code |
|---|---|---|
| **F n** | Fight `n` ends in a win | Each fight's id and its scena call site: [`boss-fights.md`](boss-fights.md). One hook at the battle's end reads `EventBattle_Id` (PC `0x904AAA`) and the won bit (`0x904AE8` bit 1, `src/game/battle_flow_callees.h:58`) |
| **Bit** | A bit in the save block goes from 0 to 1 | `Gene_Bits` `+0xC70` (18), masters open `+0xC77` (17), formations `+0x681`, enemy kinds beaten `+0x688` (256): [`save-editor-spec.md`](save-editor-spec.md) |
| **Count** | A count in the save block reaches a value | chest flags `+0x6EC`, abilities learnt `+0x6A8`, largest catch per fish `+0x70C`, the faerie village `+0xCD0..` |
| **Story** | A scenario step runs | the chapter's `scena_sc*.cpp` |

The Bit and Count kinds can be one check at each save-block write or once a
second; the F kind one call in the battle's end. **To find** in a row means
the trigger's place is not yet read.

Points use 5 / 10 / 25, as both sets do; the launcher's own scale may differ.
Descriptions follow the STE rule for player-facing text outside the game
(`CLAUDE.md`): the names are labels, the descriptions short active sentences.

## 1. Story (31)

| Key | Name | Description | Pts | Trigger |
|---|---|---|--:|---|
| `story_whelp_escape` | "D... D... Dragon?!" | Escape the Dauna Mines as a whelp. | 5 | Chapter 0 → 1: the chapter advance in `Area_Enter` (`src/game/menu/item_trade.cpp:1007`), armed by `Scena00_Run11` step 9 (`scena_00.cpp:1107-1113`). One hook there serves every chapter row |
| `boss_nue` | Nue Hunter | Defeat the Nue on Mt. Glaus. | 5 | F 3 (fight 2 ends in the Nue's escape) |
| `boss_rocky` | Coop Cleared | Defeat Rocky. | 5 | F 14 |
| `boss_amalgam` | Exorcist | Defeat Amalgam at McNeil Manor. | 5 | F 12 |
| `boss_mutant` | "You cannot tell them about me..." | Defeat the Mutant at the Dump. | 5 | F 17 |
| `boss_stallion` | They Had It Coming | Defeat Stallion at Maekyss Gorge. | 5 | F 24 |
| `boss_gazer` | One Ugly Eyeball | Defeat Gazer at the lighthouse. | 5 | F 28 |
| `boss_dolphin` | "Oi!" | Defeat the threat to the faerie village. | 5 | F 29 |
| `boss_gisshan` | Old Man of the Mountain | Defeat Gisshan and his two companions on Mt. Zublo. | 10 | F 30 |
| `boss_tower_guardian` | A Crisis of Faith | Defeat the guardian of Angel Tower. | 5 | F 31 |
| `boss_dragon_zombie` | "That... is no dragon" | Defeat the Dragon Zombie in the Dauna Mines. | 5 | F 32 |
| `boss_mikba` | "Don't this just beat all" | Defeat Mikba at the checkpoint. | 10 | F 34 |
| `boss_hugeslug` | Slugger | Defeat the HugeSlug at the plant. | 5 | F 53 |
| `boss_shroom` | Repsol's Regret | Defeat Shroom at the plant. | 5 | F 54 |
| `boss_gaist` | "... to make allies out of enemies..." | Defeat Gaist at the cliff. | 10 | F 35 |
| `boss_angler` | A Real Big Fish | Defeat Angler at Steel Beach. | 5 | F 36 |
| `boss_ammonite` | Clear the Deck! | Defeat the Ammonites on the Black Ship. | 5 | F 38 |
| `boss_elder` | "the true power of the Brood..." | Defeat the Elder at Dragnier. | 10 | F 37 |
| `boss_manmo` | That's No Hill! | Defeat Manmo in the Desert of Death. | 5 | F 49 |
| `boss_chimera` | Should Have Let It Sleep | Defeat the Chimera at Myria Station. | 10 | F 50 |
| `boss_arwan` | Dreamy | Defeat Arwan. | 10 | F 51 |
| `boss_dragon_lord` | Old Friend | Defeat the Dragon Lord. | 10 | F 52 |
| `boss_samples` | Memory Lane | Defeat all twelve Samples at Myria Station. | 10 | Bit: the twelve Samples' kinds, 151 to 162 of `+0x688`, all set (built 2026-12-09 as `samples_beaten_all`). Every Sample beaten, not one fight (the owner, 2026-12-09) |
| `boss_myria` | Against the Goddess | Defeat Myria. | 25 | F 55 (win condition) |

| `side_logs` | Chop Chop | Cut 20 or more logs for Bunyan. | 5 | The count is the low 7 bits of `0x90384B`, read in `EffectKind55_Finish` when the clock ends (`src/game/effect/effect_kind_54.cpp:442`); not saved. The game's own pass mark is 16, so **20 is this list's bar**, not the game's (kept at 20, the owner's call 2026-12-04) (a recorded run reached 21, `docs/cheats.md`). Judge by the count: the no-fail cheat passes any count |
| `side_kids` | Hide and Seek | Find the four children in Wyndia. | 5 | Chapter 3 flags 16..19, one per hidden object, and flag 21 when all four are found (`scena_03.cpp:1327-1356`, `:618`; save `+0x5CA` bit 5). **Inferred**: the scene's shape fits hide-and-seek, but nothing in the repo names it; owner to confirm in play. The scene is mandatory, so this row unlocks in every run |
| `side_flier` | Read All About It | Get the Flier in Genmel. | 5 | Key item 1 added (`KeyItem_Add(1)` in `Scena03_Object5`, `scena_03.cpp:1361-1373`; the key items at `+0xB74`). Named Flier in the sibling's `names/items.toml` |
| `side_momo_escape` | Mostly a Success | Escape from Momo's tower. | 5 | Chapter 4 flag 12, set with the move to area 54 on the rocket (`scena_04_2.cpp:351-362`; save `+0x5D1` bit 4), or chapter 4 → 5. **Inferred**: nothing in the repo ties the rocket to Momo's tower by name; owner to confirm |
| `story_ship` | Seaworthy | Repair the ship and sail. | 5 | Chapter 10 flag 18, set when the ship sails to the Middle Sea, area 121 (`scena_10_3.cpp:757`; save `+0x602` bit 2). Flag 17 (`:1370`) is the repair alone |
| `ending_true` | Freedom | See the true ending. | 10 | Chapter 15 → 17 (the advance skips 16, `item_trade.cpp:1010`), after fight 55. Not event flag 146: that is the cleared-save prompt's answer after the credits |
| `ending_power` | Submission | Give up your power and see that ending. | 10 | Chapter 15 flag 18 (`Scena15_Run5` step 0xE, `scena_15_2.cpp:1029-1033`): the grey garden, then a restart. Never saved, so the hook is in that step. Which answer to the final prompt leads here is in the game data; telling the two endings apart by their content is inferred |

## 2. Challenges in the story (3, missable)

The ones both sets share in some form. Each needs one extra fact during the
fight, read by the same battle-end hook.

| Key | Name | Description | Pts | Trigger |
|---|---|---|--:|---|
| `ch_balio_sunder` | My Hero | In the Wyndian Dungeon, fight Balio and Sunder and do not let Ryu fall. | 10 | F 16 won: `fight_won_16` (the owner, 2026-12-09: the win gives the result screen, a loss does not). `Boss16_End`'s won branch is the one that goes to the win's end (`0x446DE0`) with the EXP; the other goes on with no result (`boss_nina.cpp`) |
| `ch_garr_turns` | Surprisingly Tough | Last 10 turns against Garr in the arena. | 10 | Fight 22's round counter (`0x904B90`) reaches 10: `fight_22_round_10`. 10, not 15, is the owner's call (2026-12-09), after the fight's own AI row for the tenth round |
| `ch_beyd` | Excellent Trainer | Let Beyd defeat Zig with no help from your party. | 10 | Fight 27 (`0x1B`, not 25 or 26: those are Beyd's earlier bout; `docs/boss-fights.md:91`, `docs/solo-character-combat.md`). The game itself tracks help: `Boss27_Event` (`src/game/boss/boss_25.cpp`) sets `BossSe_Script` (`0x904AAD`) bit 1 when Zig falls and bit 2 when a party member takes a turn that is not flagged as Defend or Attack (`+0x130 & 3 == 0`). Trigger: at fight 27's end, bit 1 set and bit 2 clear: the game's own help test (the owner's call, 2026-12-04). Read again 2026-12-09: the game's bit 2 is "caught" (its test sleeps while Zig is in a state of his own), so the owner's call that day is a mark of our own for any member's turn that is not a Defend. Built as `fight_27_no_help` ([`achievements-recomp.md`](achievements-recomp.md) 3c) |

## 3. Dragon genes (18)

One hook: `Gene_Bits` (`+0xC70`) gains a bit. **Bit = gene number**, found
2026-12-04 in `data/save-names.tsv` rows 31..48 (measured: the gene window
draws message `0x4172 + n`, `src/game/menu/menu_list.cpp`):

| Bit | Gene | Bit | Gene | Bit | Gene |
|--:|---|--:|---|--:|---|
| 0 | Flame | 6 | Defender | 12 | Mutant |
| 1 | Frost | 7 | Eldritch | 13 | ??? |
| 2 | Thunder | 8 | Miracle | 14 | Trance |
| 3 | Shadow | 9 | Gross | 15 | Failure |
| 4 | Radiance | 10 | Thorn | 16 | Fusion |
| 5 | Force | 11 | Reverse | 17 | Infinity |

`gene_all` is the dword equal to `0x3FFFF`, the same test the game makes at
master 15's home (`src/game/area/area_143.cpp:188`). Where bits are set: the
field pick-up in `src/game/field/field_7.cpp:1333` for most genes, story
scenes for bits 0, 6, 3 and 16 (`docs/story-flags.md`). One hook in the
setter covers all of them.

| Key | Name | Description | Pts |
|---|---|---|--:|
| `gene_flame` | Gene: Flame | Get the Flame gene. | 5 |
| `gene_defender` | Gene: Defender | Get the Defender gene. | 5 |
| `gene_shadow_fusion` | Gene: Shadow & Fusion | Get the Shadow and Fusion genes. | 5 |
| `gene_infinity` | Gene: Infinity | Get the Infinity gene. | 5 |
| `gene_frost` | Gene: Frost | Get the Frost gene. | 5 |
| `gene_thunder` | Gene: Thunder | Get the Thunder gene. | 5 |
| `gene_reverse` | Gene: Reverse | Get the Reverse gene. | 5 |
| `gene_eldritch` | Gene: Eldritch | Get the Eldritch gene. | 5 |
| `gene_miracle` | Gene: Miracle | Get the Miracle gene. | 5 |
| `gene_force` | Gene: Force | Get the Force gene. | 5 |
| `gene_gross` | Gene: Gross | Get the Gross gene. | 5 |
| `gene_thorn` | Gene: Thorn | Get the Thorn gene. | 5 |
| `gene_unknown` | Gene: ??? | Get the ??? gene. | 5 |
| `gene_mutant` | Gene: Mutant | Get the Mutant gene. | 5 |
| `gene_trance` | Gene: Trance | Get the Trance gene. | 5 |
| `gene_failure` | Gene: Failure | Get the Failure gene. | 5 |
| `gene_radiance` | Gene: Radiance | Get the Radiance gene. | 5 |
| `gene_all` | Full Brood | Get all 18 genes. | 25 |

Every gene has a row (the owner's call, 2026-12-04). Flame, Defender and
Infinity are given at set points in the story, so their rows work like story
beats; the others are found. Shadow and Fusion are given together, after
the Dragon Zombie fight (`scena_08_2.cpp:650-651`, bits 3 and 16 in one
step), so they share one row that fires on bit 16. Flame is set at
`scena_03.cpp:341`, Defender at `scena_03.cpp:1245`. Infinity comes through
the same gene setter the field pick-ups use (`FieldTail_FlagMessage`,
`field_7.cpp:1326`, which sets the bit and shows the gene's name):
`Scena13_Object03` (`scena_13_2.cpp:1313-1320`), a chapter 13 object,
sets chapter 13 flag 0x1C (save `+0x61B` bit 4) and arms that setter with
gene 0x11 (17). So one story step gives it, as the owner remembers; that the
object is the one after the Elder fight is inferred from the chapter, not
traced. `boss_elder` keeps its own row for the fight.

The game has 18 genes, Thorn among them; Thorn was left out of the first
draft by mistake and added 2026-12-04. Because the genes have several
setters (story scenes, the field pick-up at `field_7.cpp:1333`, field
scripts), the simplest hook is one watcher that compares `Gene_Bits` with
its last value once a frame and sends the key of each new bit.

## 4. Masters and formations (18)

The two sets differ here: the PS1 set rewards each master's last skill taught,
the PSP set each master opened. This draft takes **opened** (`+0xC77`, one
hook), which is earlier in a run and needs no skill table; the other is the
owner's call. Master bits (the same order for met `+0xC74` and open
`+0xC77`), found 2026-12-04 in `data/save-names.tsv` rows 14..30 (measured:
the masters window draws message `0x110 + n + 1`,
`src/game/shop/shop_win_2.cpp`):

| Bit | Master | Bit | Master | Bit | Master |
|--:|---|--:|---|--:|---|
| 0 | Bunyan | 6 | Giotto | 12 | Lang |
| 1 | Mygas | 7 | Hondara | 13 | Lee |
| 2 | Yggdrasil | 8 | Emitai | 14 | Wynn |
| 3 | D'lonzo | 9 | Deis | 15 | Ladon |
| 4 | Fahl | 10 | Hachio | 16 | Meryleep |
| 5 | Durandal | 11 | Bais | | |

Bits 11..14 are the four Wyndia children, one home (area 37,
`docs/camp-masters.md`); "the four as one" is all four bits open.

| Key | Name | Description | Pts |
|---|---|---|--:|
| `master_<name>` x 14 | Master: *name* | Become an apprentice of *name*. | 5 each |
| `masters_all` | Master Masters | Learn every skill from every Master. | 25 |

The 14 named in both sets: Mygas, Bunyan, Durandal, Giotto, Fahl, Meryleep,
D'Lonzo, Hondara, Emitai, Hachio, Deis, Ladon, Yggdrasil, and the four Wyndia
children as one (they are taught as adults). Formations: bit n of `+0x681`
opens tactics cell n (`docs/save-block/range-c-party.md`); by
`data/save-names.tsv` rows 49..54 (measured), 0 Normal, 1 Attack, 2 Defense,
3 Chain, 4 Magic, 5 Refuge. `Scena16_PartyReset` sets bits 0..2
(`move_cmds.cpp:494-498`), which suggests those three are the basic set and
the three formation rows are bits 3, 4 and 5. When bits 0..2 open in a
normal run was not checked; one read of saves would settle it.

## 5. Fishing (4)

| Key | Name | Description | Pts | Trigger |
|---|---|---|--:|---|
| `fish_first` | Nibble Nibble | Catch a fish. | 5 | Count: any `+0x70C` byte above 0 |
| `fish_all` | Full Creel | Catch one fish of each kind. | 10 | Count: every `+0x70C` kind above 0 |
| `fish_rodmaster` | Rodmaster | Reach the Rodmaster rank. | 10 | The rank at `+0xC14` (`Fishing_Rank`, 0..12) reaches 12, a points total of 9500 or more (`src/game/field/leader_panel.cpp:3313`). "Rodmaster = 12" is inferred: 12 is the top rank and the names are sprites, not text. The rank is written only when the fishing panel draws the total, so the hook goes in that writer |
| `fish_masters_rod` | Simply the Best | Get the Master's Rod. | 10 | Accessory id `0x33` (51) added to the inventory. The game gives it as the rank-11 reward (`Inventory_Add(3, 0x33, 1)`, `src/game/area/area_115.cpp:343`, `:361`), so the hook is that call; `+0x750` is only the rod in use |

## 6. The faerie village (8)

| Key | Name | Description | Pts | Trigger |
|---|---|---|--:|---|
| `faerie_culture` | Cultured | Raise the village to culture rank 7. | 10 | `+0xCEC` (`Commu_Culture`, 0..7; the board shows it as "Culture") reaches 7, its cap (`src/game/community/commu_sim.cpp:263`) |
| `faerie_population` | Full House | Grow the village to its largest size. | 5 | Count of the 60 eight-byte records at `+0xCF0` with `+0 != 0` reaches **20**, the game's cap (`commu_sim.cpp:209,215`). The count can fall again, so the hook fires on reaching it |
| `faerie_songs` | Jukebox | Teach the faeries 40 songs. | 5 | No per-song bits: the music building (kind `0xB`) shows level + 1 songs (`commu_music.cpp`). 40 titles exist, so the trigger is level `0x27` (39). Inferred: the cap table at exe `0x652958` was not read, so that 39 is reachable is not yet measured |
| `faerie_items` | Item Shops | Fully stock both item shops. | 5 | Merchant buildings (kind 5) at `+0xED0`, 8 bytes each; `+1` the line (by the board's label order 0 Weapons, 1 Items, 2 Handyman: the order is inferred), `+2` Speed or Ability. Fully stocked = level `+3 == 11`, the cap at culture 7 (`commu_sim.cpp:330-336`). Both: kind 5, `+1 == 1`, `+2` 0 and 1, each at 11 |
| `faerie_weapons` | Weapon Shops | Fully stock both weapon shops. | 5 | as above, `+1 == 0` |
| `faerie_handyman` | Handyman Shops | Fully stock both handyman shops. | 5 | as above, `+1 == 2` |
| `faerie_highlow` | Card Shark | Win a game of High & Low. | 5 | Nothing is saved; a hook in code. `CommuHiLo_Payout` (`src/game/community/commu_board.cpp`, original `0x45AB90`) with `Rest4c_Lost == 0` is a won round; Trigger: one won round (the owner's call, 2026-12-04) |
| `faerie_numbers` | Pure Luck | Win a game of Numbers. | 5 | Nothing is saved; `CommuHitBlow_Score` (`commu_board.cpp`, original `0x45BD20`) at `hits == 3` |

The faerie-speed cheat scales every village timer (`Cheats_FaerieElapsed`,
`src/game/core/cheats.cpp`). Ranked greys the cheats out, so these unlocks
are Ranked only with it off; with Ranked off they are Casual anyway.

## 7. Collection (6)

Both sets count these; the thresholds are this draft's.

| Key | Name | Description | Pts | Trigger |
|---|---|---|--:|---|
| `chests_50` | Treasure Seeker | Open 50 chests or bags. | 5 | Count: `+0x6EC` bits set (placed objects, `Field_ContentTake`). The bits are global, not per area; 170 have a place on the owner's install (`docs/story-flags.md`) |
| `chests_100` | Treasure Hunter | Open 100 chests or bags. | 10 | as above |
| `drawers_60` | Whats In Here... | Search 60 drawers, shelves and other places. | 10 | Count: `+0x72C` bits set, a separate bank (passage finds, `Field_PassageTake`); 104 have a place on the PC install (`docs/save-editor.md`) |
| `skills_15` | Noted | Record 15 skills in the skill notes. | 5 | Count: `+0x6A8` bits set |
| `skills_45` | Potent Notables | Record 45 skills in the skill notes. | 10 | as above |
| `skills_75` | Omniscient | Recorded all learnable skills in the skill notes. | 25 | as above |

## 8. Rare enemies (3)

| Key | Name | Description | Pts | Trigger |
|---|---|---|--:|---|
| `rare_archmage` | Mage Breaker | Defeat an ArchMage. | 10 | Bit: the ArchMage's kind, 124, in `+0x688` (`enemy_kind_124`) |
| `rare_berserker` | Berserker Down | Defeat a Berserker. | 10 | Bit: the Berserker's kind, 180, in `+0x688` (`enemy_kind_180`) |
| `rare_gooking_sword` | 1 In 256 | Get the GooKingSword. | 25 | Weapon id 25 (`0x19`) added to the inventory (the list at `+0x7F4`). Id from the sibling's `names/items.toml` and the save editor fork; not checked on the PC's own tables. The drop table that gives it was not found, so the hook is `Inventory_Add` for weapon 25 |

Both are ordinary enemies whose fights come only after the game is cleared,
in the area beside Caer Xhan (the owner, 2026-12-09).

Both sets add a "without changing form" condition to the first two; this draft
leaves it out, so that they are not missable.

## 9. Ideas the owner added (2026-12-02, calls 2026-12-04): speedruns, solo runs, ranked runs

Proposals, not yet rows of the list. Each needs the owner's calls below.

### 9a. Speedrun leaderboards

Recomp Achievements has leaderboards: the game reports a number with
`rl_ach_lboard(id, value)` (its README's example passes frames).

**The owner's call (2026-12-04): frames.** A counter of our own, one per game
logic tick from New Game, is the value every board reports. It is the same on
every PC: a slow PC, a pause or the catch-up after the window loses focus (the
fast-forward of DIVERGENCE's I12 lines) changes the wall clock, not the count.
The state-hash tools already count these ticks. The counter lives in the save
block's free tail beside the ranked bit (9c), so a run's count survives a save
and a load. Still to settle: the tick rate, for showing a count as a time;
whether the count runs in menus, movies and loads (it should: a board times
the whole run, as players do).

The game's own play clock (`+0x6E8`, hours, minutes, seconds, frames, shown on
the save screen) was the other candidate; it stays what the save screen shows.

Proposed boards, after the PSP set's four (its authors' subjects, our
wording): **fastest clear** (New Game to Myria's defeat, F 55), **lowest
level** (Ryu's level at F 55), **fewest battles** (`+0x754` at F 55), and
**fewest turns against Myria**. Segment boards (per chapter) are possible
with the same hook.

A board value counts only from a ranked run (9c).

### 9b. Solo-character challenges

The port has its own solo mode (DIV-0228, [`solo-character-round.md`](solo-character-round.md)):
one champion fights every battle alone. Its save byte `+0x1041`
(`Solo_ChampionMark`, ours) holds the champion's record + 1 (1, 2, 3, 5, 6 or
7), stamped at New Game, so an achievement can tell which champion a run
belongs to.

| Key | Name | Description | Pts |
|---|---|---|--:|
| `solo_<champion>_clear` x 6 | SCC: *name* | Defeat Myria in a solo run with *name* as the champion. | 25 each |
| `solo_any_clear` | One Is Enough | Defeat Myria in any solo run. | 25 |

Trigger: F *n* won while `+0x1041` is not 0 and the solo switch is on.
Owner's calls: whether "champion if present" (DIV-0228's variant, the party
fights while the champion is away) counts, or only "champion always"; which
mid-game bosses get a row; whether the level-1 start
([`solo-character-level1.md`](solo-character-level1.md)) is a harder tier of
its own.

### 9c. Ranked and unranked runs

_Changed 2026-12-25 (the owner): a new game is ranked by default, an unlock needs no ranked run, and the option is a lock ([`achievements-recomp.md`](achievements-recomp.md) 3b). Below is the design as it was._

Recomp Achievements has no hardcore mode. It marks an unlock **Casual**
instead of **Ranked** when cheats, save states or a copied save were used,
and the list's `voids` names setting keys that force Casual. **The owner's
design (2026-12-04):**

- **A launcher option, Ranked.** A check box beside the solo mode's options.
  With it on, every cheat ([`cheats.md`](cheats.md): EXP and zenny times,
  steal always lands, enemy information, a skill always learned, the faerie
  village's speed, the no-fail minigames) is turned off and shown greyed, as
  the Config page already greys options a source does not allow. Quality of
  life probably stays (the owner's first reading): options that change the
  picture, the sound or the controls.
- **A ranked bit in the save, set at New Game.** As the solo mode stamps
  `+0x1041` at New Game, a run started with Ranked on gets one bit set in the
  save block's free tail (`+0x1042..+0x10AB` is 106 bytes no code reads or
  writes, [`save-editor-spec.md`](save-editor-spec.md)). A run started with it
  off never gets it; turning Ranked on later does not set it.
- **The save editor clears it.** Any save the editor writes loses the bit, as
  the editor already recomputes the checksum last on every write.
- **The check.** An unlock or a board value is Ranked only when the launcher's
  Ranked option is on now **and** the save in play carries the bit. Otherwise
  the port calls `rl_ach_casual(...)` before it reports, so the launcher's
  Ranked/Casual and ours agree.
- **What it gates:** the speedrun boards (9a), and the solo rows (9b) if the
  owner wants. The rest of the list stays open to everyone, as Casual unlocks.
- **A ledger entry** when built: a mode that locks options is a divergence of
  its own.

The owner's answers (2026-12-04):

1. **Saving with Ranked off clears the bit.** A ranked save loaded with Ranked
   off plays as Casual for that session, and any save it writes is Casual for
   good.
2. **A quickload makes the run Casual.** Quicksaves stay available in Ranked;
   loading one clears the bit in the running game, so the session reports
   Casual and its next save is Casual. (This matches Recomp's own rule that a
   save-state load is Casual.)
3. **Tamper-proofing: the keyed tag** (section 9d), on top of the honor
   system.
4. **The place:** the first free byte, `+0x1042`, right after the solo
   champion `+0x1041` (and the mountain-passes byte `+0x1040`). The frame
   counter's four bytes follow it, at `+0x1043..+0x1046`. Both go in
   [`save-editor-spec.md`](save-editor-spec.md)'s table when built.

### 9d. Can a ranked save be made hard to forge?

The port is open source and runs offline, so anything the game can compute, a
player with the source or a debugger can compute too. No scheme here is
proof; each only raises the bar. From least to most work:

| Scheme | How | Stops | Does not stop |
|---|---|---|---|
| **Honor system** (the base line) | the bit alone; our editor clears it | an honest player, our own editor | anyone who edits the bit |
| **A keyed tag** (chosen) | at each ranked save the game writes a short tag over the block (e.g. HMAC-SHA256 cut to 8 bytes, in the free tail after the frame counter, `+0x1047..+0x104E`) with a key that **is not in the repository**: the release workflow passes it in from a GitHub secret at build time. A load whose tag does not match plays Casual | hand edits, other save editors, saves made by a dev build or a fork (they lack the key) | a person who pulls the key out of the released program; it is in every copy |
| **Replay proof for the boards** | a ranked run also records its inputs (`BOF3X_RECORD` already records routes); a top board entry is accepted only when its inputs, replayed on the same release, reach the same end (the state hash: runs are deterministic, [`state-hash.md`](state-hash.md)) | every edited save and every faked time, because the proof is the run itself | nothing short of a real run; but it needs someone or something to replay entries, which Recomp's boards do not do |

**The owner's call (2026-12-04): the keyed tag**, built with Ranked. As
recommended: honor system now, the keyed tag when Ranked is built
(small: one hash function, one secret in CI, a few lines at save and load), and
replay proof only if a board ever matters enough to be cheated. Recomp's own
checks (a copied save, a burst of unlocks after a load) sit on top of all
three.

The keyed tag has two costs. Dev builds and forks cannot make ranked saves,
which is the point. And a key cannot be changed without making every ranked
save Casual, so it is chosen once.

## Totals and what is open

91 achievements (31 + 3 + 18 + 18 + 4 + 8 + 6 + 3; section 4 is 14 masters,
all masters, and 3 formations). By trigger:

- **Ready with known sources** (the read of 2026-12-04 filled every "to
  find" but one): the fight rows; genes and masters by bit; the fishing
  rank, the Master's Rod and the catches; the faerie village's culture,
  population and shops; the chest and search-spot banks; the story steps;
  the two card games; Beyd's duel; the GooKingSword by weapon id.
- **Inferred, to confirm in play or by one more read:**
  - **Hide and Seek** is chapter 3's four hidden objects. The shape fits, but no text names it.
  - **Momo's tower** is chapter 4's rocket exit. The repo does not tie the two by name.
  - **The two endings are told apart by their content.** The prompt answer that leads to each is in the game data.
  - **The rank names.** Rodmaster is taken as rank 12.
  - **The merchant line order** is taken as weapons 0, items 1, handyman 2.
  - **The song cap.** Level 39 depends on the exe table at `0x652958`, which was not read.
  - **The GooKingSword's id** is the PSX one, not checked on the PC's tables.

Decisions for the owner:
- the calls in section 9
- which rows to cut or add
- masters by opening or by last skill
- whether the challenges in section 2 belong in the first list
- the names and the points
