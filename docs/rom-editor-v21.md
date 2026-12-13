# A third-party disc editor read against our tree (ROM Editor v2.1)

**Status:** MEASURED / READ (2026-12-06). The editor was disassembled, never
run. Its patch targets were located on the US disc (the EU and JP discs for
section 4) and matched against `BOF3.exe` and our source. Nothing in the game
changed; this note names eleven tables (`symbols.toml`), corrects three of our
own notes, and records one difference between the Western discs and the PC
(section 4) that is the owner's to decide. Version 2.2a was read on
2026-12-13: section 7.

"Breath of Fire 3 (PS1) ROM Editor" version 2.1 (Tony H, 2026-11-16) is the
tool several players use to mod the PlayStation release. It is a peer tool: we
read what it changes, and take no code from it.

## 1. What it is

A .NET Windows Forms program. It is a **disc patcher, not a save editor**: it
searches the raw image for sixteen short byte patterns and writes at fixed
offsets from each match. It has no notion of an EMI section.

- Offsets are raw image offsets. Where a table crosses a 2352-byte sector the
  editor adds the 0x130 gap by hand, once for the US layout and once for the EU
  one. It works on a clean US or EU image and not on a hack that moved a file.
- It writes no EDC / ECC (none found in the code).
- It refuses the PSP releases.

Method: the assembly loaded reflection-only, its IL folded to pseudo-code, the
fishing page's 892 writes compared with its 810 reads and with the three disc
copies, then each area read by one agent and the readers of every table found
again by a scan of `.text` for absolute addresses.

## 2. Every area, and what we hold

| Editor area | Disc files (US) | Ours | Verdict |
|---|---|---|---|
| Desert of Death directions | `AREA191`, `AREA192` message 108 | DIV-0203 (`DesertDirections`) | The same two words; ours also covers EU English, French and German |
| Shop stock | `GAME.EMI` | `Shop_Records` | Named. Bytes equal the PC's |
| Fishing rank thresholds | `AREA030` / `089` / `129` | `FieldPanel_DrawTotal` | Named. Immediates on the PC, no table |
| Rods, lures, fish kinds, spot counts | the same three | `Fish_Kinds`, [`rest_1g.md`](rest_1g.md) 12 | Named |
| Fish merchant trades | the same three | `ItemTrade_*` readers | **Named here**: `ItemTrade_Records`, `ItemTrade_Rows` |
| Master stat bonuses | `SISYOU.EMI` | `MasterJoin_Step5Apply` | **Named here**: `Master_GrowthBias` |
| Master bonus text | `FIRST.EMI`, `AFLDKWA.EMI` | system messages `0x100`..`0x110`, `MasterWin_DrawCaption` | Read by named code. A second copy of the numbers (section 5) |
| Dragon gene costs, form and recipe tables | 42 battle overlays | `DragonForm_*`, [`battle_e6.md`](battle_e6.md) | **Named here**: six tables |
| Healing amounts in battle | 42 battle overlays | `Effect_Heal20` and its kin | Named. Immediates |
| Skill lock-out timers | `MAGIC062`, battle overlays, `GAME.EMI` | DIV-0221, `Game_ClockTick` | Named. The PC has one frame reload for both countdowns |
| Battles counted | `GAME.EMI` | `Game_BattleCount`; DIV-0243 | Named. An `inc` on the PC; DIV-0243 scales the village's time and leaves the count |
| Random battle steps | `GAME.EMI` | `Field_LeaderStepLands`, `Field_StepCount` | Named. Two `inc` on the PC |
| Character starting records | `START.EMI`, `STATUS.EMI` | `Char_DefaultRecords` | Named. **Named here**: `Char_WillpowerDivisors` beside it |
| Faerie traits | `COMMU00`, areas 175..185 | `CommuSim_*` readers | **Named here**: `Commu_FaerieTraits` |
| Casino number game | `COMMU02`, `COMMU02B` | `CommuHitBlow_Start` | Named. Immediates |
| Casino Hi/Lo payouts | `COMMU02`, `COMMU02B` | `CommuHiLo_Payout` | The editor edits a **second row the PC does not have** (section 4) |
| Enemy stats, items, weapons, armour, abilities | found by name search | - | Not read in this pass |

## 3. Faults in the editor

For its author. Each is from the editor's code read against the disc and our
decoded readers; none was reproduced in play.

1. **Casting power meter.** The control writes three bytes of the rod records
   ([`rest_1g.md`](rest_1g.md) 12: ten bytes a rod, items `0x2E`..`0x33`). Two
   of them are rod `0x32`'s snap values (`+8`, `+9`); the third is rod
   `0x33`'s cast speed (`+0`). All three ship equal, and the editor reads only
   the first, so the default looks right. A low value cuts rod `0x32`'s snap
   timers and changes the cast speed of one rod of six. The cast speed of rod
   `k` (0..5) is at the editor's fishing pattern `- 0x2A + 10 k`; none of the
   six crosses a sector on either disc.
2. **"Fight"** is the word at fish kind `+0x12`, which the game passes to
   `Sprite_SetAnimationBank` when a fish nibbles (`fishing_panel.cpp`). It
   reads as a graphics number, not a strength. Not tested with other values.
3. **"Length required"** (kind `+0x1F`, the kind's top size) accepts 1, on
   which `Fish_Spawn` never ends ([`rest_1g.md`](rest_1g.md) 7).
4. **Fishing rank "Novice"** is not a threshold: it is two flag bytes of the
   top rank's record. The other twelve boxes are right.
5. **Fish merchant, "Empty shops"** lists spot 16 and never writes its row;
   only 11 of the 55 trade records can be edited; stock numbers above 54 are
   accepted and index past the records.
6. **Faerie shop item counts** have no effect: `FieldTrigger09` writes the
   building's level over the count.
7. **Starting Willpower** is recomputed at New Game for records 0..6
   (`Char_WillpowerDivisors`); only the eighth record keeps the edit.
8. **Master bonuses** are copied to a member when the member is apprenticed, so
   an existing save's apprentices keep the old six bytes.
9. **Gene costs** up to 99 each are accepted; the game sums three in a byte.
10. **Healing amounts** change the battle handlers only; the field menu's keep
    theirs.

## 4. The Western discs' second Hi/Lo row

Measured on the JP, US and EU discs and `BOF3.exe`.

- **JP and the PC are the same.** One row of eight payout factors
  (`CommuHiLo_Payout`, the PC's `0x652CF4`) and one set of 24 number-game
  prizes (`0x652D94`). The JP payout code indexes the row by the turn alone.
- **US and EU carry a second row and a second prize set**, each straight after
  the first (16 and 48 bytes), and index both by a selector byte: the save
  block's `+0x1A` (US `0x801448F2`). The payout reads
  `row + 16 * selector + 2 * (turn - 1)`; the prize readers read
  `set + 48 * selector`. The second row's factors are larger at the long
  streaks; 30 of the 48 prize bytes differ. Neither second table is in
  `BOF3.exe`.
- **What sets it.** The village's field trigger 7. On the PC and JP it arms
  tail kind `0x17` with sub-kind 2 (`FieldTrigger07`: the game table's third
  entry). On US and EU the same trigger arms tail kind `0x17`, leaves the
  sub-kind, and stores 1 to the selector. That store is the only writer on the
  US disc (scan of every EMI for the address); nothing clears it but a new
  game, and it is inside the saved block.
- **On our PC build** `+0x1A` has no reader and no writer but the boot clear
  ([`save-block/range-a-head.md`](save-block/range-a-head.md)).

Not established: which object in the village carries trigger 7, so what the
player does to switch the tables; what the third game-table entry is to a
player; whether a US save's `+0x1A` survives conversion (it is copied with the
block). **For the owner:** a US or EU player gets the second tables after that
trigger; a player of ours on a US-disc install does not. Whether to carry the
Western behaviour (a ledger entry, and the two tables from the disc) is not
decided. Kept as [`IDEAS.md`](IDEAS.md) I77 (the owner, 2026-12-06): a toggle
for its function and its rewards, for later.

## 5. For mods of ours

- The master descriptions' numbers are text (system messages
  `0x100`..`0x110`), not drawn from `Master_GrowthBias`. A table mod that
  changes the bonuses leaves the text wrong in every language layer unless it
  changes those messages too.
- `tables.toml` gives a shop pair's item no range; an item past its category
  table reads other data as an item, as in the original.
- The editor's names for three things we leave unnamed are leads, unverified:
  the three armour slots as shield, helm and armour; the four ability lists as
  heal, assist, attack and skill; the three status classes.

## 6. Corrected in our notes

- `Shop_Records`' evidence said its count was read by no one. Three readers
  bound their loops by it and `FieldTrigger09` writes it.
- `field_e2_callees.h` gave a trade record's first two bytes as category then
  item. It is item then category, as `effect_1g_callees.h` has it.
- `save-block/range-a-head.md` `+0x1A`: the Western discs' use (section 4).

## 7. Version 2.2a (read 2026-12-13)

Version 2.2a (Tony H, 2026-12-13) was read the same way: disassembled, never
run, its open and patch routines compared line by line with 2.1's. Its fishing
page credits the owner, Naro and Navarchos. Most of what is new in it came
from section 3 and from [`rest_1g.md`](rest_1g.md) 12, so little of it is new
to us.

**What changed**

- **Patch writes the open page only** (a test of the selected tab before each
  area). The areas' offsets are the same but for two patterns that moved: the
  fishing pattern is now eight bytes, 0x74 before the old one, and the master
  pattern's bonuses are at `+0x10E` (were `+0xC`).
- **A rod page** in place of the casting power control (fault 1, fixed): six
  rods, the ten bytes of each, at the old fishing pattern `- 0x2A + 10 k` as
  section 3 gave it, written to every match (the three area copies). Bytes
  `+4..+7` are read and written as signed. Its default table is the US disc's
  (the 60 bytes are found three times in track 1).
- **"Fight" is no longer written** (fault 2): the 23 writes are gone; the
  boxes are still read.
- **"Length required" has a least value of 5** (fault 3; it was 1). That is
  enough: `Fish_Spawn` faults on 0 and never ends on 1
  ([`rest_1g.md`](rest_1g.md) 7).
- **Masters 3**, a new page: the six (level, ability) pairs of a master, 12
  bytes each, 17 masters, and "starred" lists of at most five ability numbers.
  The first is our `Master_AbilityGrants`. The second is by its shape the
  0xFF-ended lists `MasterWin_Requirements` points at (17 masters, none for
  masters 0xB..0xE, which is the range `MasterWin_Available` leaves out); the
  bytes were not matched on the disc.
- Faults 4 to 10 are as they were (no change in the code that writes them).
  The editor's own notes page lists the fish merchant's records 11..54 and its
  empty shops as still to do, and a lure page (sink and float) as planned.

**Its rod labels against ours.** The labels are Navarchos' readings. Ours are
from the code (`Fish_Hooked`, `FishingPanel_S4Run`, `EffectKind03_*`).

| Byte | The editor | Ours | |
|---|---|---|---|
| `+0` | Casting power speed | the meter's step a frame | The same |
| `+1` | Sweep: 0 linear both ways, 1 linear one way, 2 quadratic both ways | 0, 1, 2 the same three motions | The same |
| `+2` | Maximum distance; half of it is metres | the lure's rise, `[+2] * meter / 255 + 8` | The metres are the editor's: we found no readout of them, not checked |
| `+3` | Reeling cursor size; "best not above 9" | the box's half-width less 3 | The same. At 9 the box's travel is `0 .. 0` (`4 * [+3] - 0x24 .. (9 - [+3]) * 4`); above 9 the low bound is over the high one |
| `+4` | Cursor return speed, to the left on the reel button | reel held, no direction | The same |
| `+5`, `+6` | Cursor left speed, right speed | left or down pressed; up or right held | The same |
| `+7` | Cursor "held" speed | reel with left or down, in the 8 frames after the press | **Differs.** The label is our first reading, corrected 2026-12-09 |
| `+8`, `+9` | Snapping left / right **tension**: the tension at which the rod snaps | **frames** the arrow is past the box's edge before `Fish_Chance` is asked | **Differs.** The sides agree (`+8` the arrow right of the box, `+9` left of it). The value is a count: `Fish_Hooked` compares it with the fish's `+0xB`, which goes up one a frame outside the window and back to 0 inside. The tension edges are the box's own (`+3`). The two end differently: `+8` leads to the leader's stage 6, `+9` to stage 7 |

**Closed by the default table:** on all six shipped rods `+4`, `+5` and `+7`
are negative and `+6` is positive, and the box is drawn at a larger x for a
larger `+0x30`. So the reel and left move the box left, right moves it right,
as the editor's labels say ([`rest_1g.md`](rest_1g.md) 12 had the direction as
not measured).

**For mods of ours:** a mod that changes `Master_AbilityGrants` leaves a
master's star wrong unless it changes that master's requirement list too (the
editor's own warning, and the two tables are separate on the PC).
