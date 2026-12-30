# Group R1G: the fishing spot - the rest of the leader's state 9, and game mode 8's fish

**Status:** MEASURED (2026-10-04) - round fourteen
([`takeover-queue-round14.md`](takeover-queue-round14.md)), wave one, on the
round branch's tip `ba2c3c3`. **45 functions ours** (`src/game/rest_1g.cpp`,
`rest_1g.h`, shadow name `rest_1g`): the cut's 43 rows for R1G
(`analysis/round14_cut.tsv`) and the two starts in their spans no list had
(`0x528BE0`, `0x52BF90`, band_rows' "code no list has"). Each read to its last
instruction with capstone and fuzzed through the scenario harness's **field**
mode (used unchanged): 270,000 rounds (6,000 a function - raised to 60,000
on 2026-10-05 morning for the review's controls and back to 6,000 that
evening once louder stand-ins held them, debt 18), **0 mismatches**; 115 of 115
controls refused (section 6).
Six `.data` tables named. Fuzz only here; two recorded routes reach the fish
(section 9).

**Source layout (2026-11-09):** the 45 functions this group took live in the file of their translation unit now: `src/game/field/fishing_panel.cpp` ([`source-layout.md`](source-layout.md)). `src/game/rest_1g.cpp` itself is retired. A `src/game/rest_1g.cpp` path or line below is as it was written; `python tools/cite_lookup.py src/game/rest_1g.cpp:LINE` answers it.

**What the band is.** Not the party sets' field actions: everything here is
the fishing spot's code ([`fishing-text.md`](fishing-text.md) places the
machine; the names below say what the code does, not what the player sees -
no gameplay fact is stated from memory). Two machines:

- **The leader's state 9** (`FishingPanel_*`, E1E's in round thirteen,
  [`effect_1e.md`](effect_1e.md)): its stage 1 dispatcher and steps 0..4 and
  7, stage 9's step 4, stages 10 and 11 with their steps, the two pages of
  the menu E1F's `ChoiceMenu_Run` jumps to, and the eight helpers E1E called
  by address. `Sprite_Current` is the leader's `Party_Members` record.
- **Game mode 8's fish** (`Fish_*`): `Fish_Spawn` (called once by game mode
  8's entry `0x496440`, R3G's) fills `Sprite_Objects` from the spot's counts;
  `Fish_RunAll` (called by `GameMode8_Frame`, E1F's) runs every record in use
  through `Fish_States` by its `+1`, with `Sprite_Current` **and**
  `Field_ActiveMember` the record.

| Function | Entry | Bytes | Reached by | What |
|---|---|--:|---|---|
| `FishingPanel_S1` | `0x5289A0` | 0x12 | `FishingPanel_Stages[1]` | jmp through `FishingPanel_Stage1Steps` by `+3` (11) |
| `FishingPanel_S1Begin` | `0x5289C0` | 0xA2 | Stage1Steps[0] | the record pointers, sprite index 0xFF, `+0xC..+0x23` and `+9` cleared, record 3's mode 0 / 6 by the two item bytes, the animation by `Field_State +0x89`, `+3` up |
| `FishingPanel_S1Wait` | `0x528A70` | 0x12 | [1] | record 3 at 6: `+3` up |
| `FishingPanel_S1Buttons` | `0x528A90` | 0x14D | [2] | a byte-indexed switch on `Input_Pressed & 0x74` exactly: 0x04 stage 10, 0x10 stage 9, 0x40 `+3` up, 0x20 stage 2 (or a first-time warning through `Inventory_Holds38To4DAt99`, or stage 9 when an item byte is 0) |
| `FishingPanel_S1Idle` | `0x528BE0` | 0x35 | [3] and [7] | records 3 idle and 1 at 1: `+9` = 4, sound 0x102, `+3` up; tail `FishingPanel_DrawShade` |
| `FishingPanel_S1Box3In` | `0x528C20` | 0xA8 | [4] | box 3 slid by `+9` (x from the pointer's upper half, as E1E's `PtrHi`), the shade, the prompt box and message |
| `ChoiceMenu_DataPage` | `0x52ADA0` | 0xE0 | `ChoiceMenu_Choices[1]` | the title; record 6 at 8: 0x2000 / 0x8000 turn the page word `+0x3C` from `+0x3E` +/- 1 over 23 pages; cancel back |
| `ChoiceMenu_RulePage` | `0x52AE80` | 0xAC | [2] | the title; record 6 at 0xE, `+8` clear: cancel back, 0x4000 / 0x1000 turn over 6 pages |
| `FishingPanel_S9Back` | `0x52AF30` | 0x29 | Stage9Steps[4] | record 6 idle: record 1 up, stage 1 step 0 |
| `FishingPanel_S10` | `0x52AF60` | 0x12 | Stages[10] | jmp through `FishingPanel_Stage10Steps` (2) |
| `FishingPanel_S10Look` | `0x52AF80` | 0x12A | Stage10Steps[0] | `Field_Kind2Z` moved 0x8000 a frame (divisor 0x20) until held 0x40 or at 0x150000 with record 3 idle (divisor 0x40, z 0x3C0000, `+3` = 1); five F2 lines on frames with bit 2 |
| `FishingPanel_S10End` | `0x52B0B0` | 0x29 | [1] | `Field_Kind2Hold` clear: record 1 up, stage 1 |
| `FishingPanel_S11` | `0x52B0E0` | 0x12 | Stages[11] | jmp through `FishingPanel_Stage11Steps` (4) |
| `FishingPanel_S11FadeOut` | `0x52B100` | 0x1C | Stage11Steps[0] | record 3 idle: `Transition_Start(0)` |
| `FishingPanel_S11Switch` | `0x52B120` | 0x36 | [1] | wait word clear: `0x93985C..F`, `Draw_PassFlags` cleared, `Game_Step` = 3 |
| `FishingPanel_S11FadeIn` | `0x52B160` | 0x1A | [2] | `Transition_Start(1)`, `Draw_PassFlags` 0x1F |
| `FishingPanel_S11End` | `0x52B180` | 0x2A | [3] | wait word clear: record 1 up, stage 1 |
| `FishingPanel_PoseSound` | `0x52B1B0` | 0x48 | E8 (S3Run, S4Run) | sound 0x203 / 0x202 / 0x205 for pose 0 / 1 / 2 when it differs from the pose before |
| `FishingPanel_UseItemEnd` | `0x52B200` | 0x42 | Stage7Steps[0], UseItem's tail | animation 9, sound 0x204, record 3 = 7, record 4 up and its `+6` = 3, `+3` up, tail `Sprite_ScriptTick` |
| `FishingPanel_SetRecords` | `0x52B250` | 0x43 | E8 (S1Begin) | `0x939A24` / `0x939A20` from the item bytes `0x90412E` / `0x904130` (20- and 10-byte records at `0x66A528` / `0x66A4E8`) |
| `FishingPanel_Effect3Mode` | `0x52B2A0` | 0x34 | E8 (6 sites) | record 3's `+6` = mode; at state 0, 4 or 6 also `+7` = 1 and state up |
| `FishingPanel_HoldTest` | `0x52B2E0` | 0x4A | E8 (S3Run) | `0x903850` and `+0xA` by bit 0x4000 pressed / held |
| `FishingPanel_LeaveOnPress` | `0x52B330` | 0x35 | E8 (Leave) | (pressed & buttons) & 0xFFFF: `Transition_Start(2)`, stage 8, al 1 |
| `FishingPanel_EffectsStep` | `0x52B370` | 0xE2 | E8 (S3Run) | `FishingPanel_PressLatch`, then four button sequences (`0x66A4C8`) stepped; a completed one sets record 0's `+7` / `+0xA` from the 20-byte record |
| `FishingPanel_PressLatch` | `0x52B460` | 0x1E | E8 (EffectsStep) | `0x6BC708` = `0x6BC717`; `0x6BC717` = pressed & 0xE020 != 0 |
| `Fish_Spawn` | `0x52B480` | 0x23D | E8 (`0x496440`, R3G) | the records from the spot's counts; size, strength, growth by `Rand` (PSX twin `0x801DE218`) |
| `Fish_RunAll` | `0x52B6C0` | 0x84 | E8 (`GameMode8_Frame`) | each record in use through `Fish_States` by `+1`; `+0x5D..+0x5F` by the depth |
| `Fish_Begin` | `0x52B750` | 0x192 | `Fish_States[0]` | bank, depth, x / z / height from `Rand`, kept off the ground; state 1 |
| `Fish_Swim` | `0x52B8F0` | 0x230 | [1] | the lure in reach: state 3; else a nibble (state 2) or a turn and a climb |
| `Fish_Settle` | `0x52BB20` | 0xAF | [2] | the nibble's animation done: back to state 1 |
| `Fish_Approach` | `0x52BBD0` | 0x3B4 | [3] | toward record 0 (the eight ways), a turn by the level (a four-entry jump table), the climb; close and a bite: hooked (state 4, the leader to stage 4) |
| `Fish_Hooked` | `0x52BF90` | 0x828 | [4] | the pull (section 1.1) |
| `Fish_S5` | `0x52C7C0` | 0x12 | [5] | jmp through `Fish_S5Steps` by `+2` (2) |
| `Fish_S5Center` | `0x52C7E0` | 0x44 | S5Steps[0] | steps toward the half cell, `+9` = 8 |
| `Fish_S5Move` | `0x52C830` | 0x72 | [1] | moved; at 0 snapped, state 1; tail `Sprite_ScriptTick` |
| `Fish_S6` | `0x52C8B0` | 0x12 | [6] | jmp through `Fish_S6Steps` by `+2` (3) |
| `Fish_S6Begin` | `0x52C8D0` | 0x65 | S6Steps[0] | `+0x3C` dword 0, sound 0x206, bank `+0x12`, animation 0 |
| `Fish_S6Wait` | `0x52C940` | 0x21 | [1] | frame word `+0x58` at the kind's (`0x660364`) |
| `Fish_S6Release` | `0x52C970` | 0x12 | [2] | the leader's step above 9: the record freed |
| `Fish_AdjustStrength` | `0x52C990` | 0x4F | E8 (Hooked, 2) | `Field_ActiveMember +0x9A` += a signed byte, kept in 0..`+0x98` |
| `Fish_Chance` | `0x52C9E0` | 0x9E | E8 (Hooked, 2) | odds 1 / 2 / 4 / 8 / 0xE by the tension's distance from an edge; al = odds > `Rand & 0xF` |
| `Fish_Step` | `0x52CA80` | 0x40 | E8 (4) | while `+9`: moved by `+0xC` / `+0x10` / `+0x14` |
| `Fish_Heading` | `0x52CAC0` | 0x176 | E8 (2) | the steps from `MoveCmd_F9Steps` by `+8`, turned at x and the kind's z band; `+8` re-derived |
| `Fish_LureInReach` | `0x52CC40` | 0x8C | E8 (2) | record 0 at 4, nothing picked, the leader at stage 3: kind 0x16 on nibble 4, or `Sprite_PointInReach` |
| `Fish_LureClose` | `0x52CCD0` | 0x77 | E8 (Approach) | within 0x8000 in x and z and 0x400 in height of record 0 |

### 1.1 `Fish_Hooked`

The window is record 5's `+0x30` byte -/+ 4 * (the 10-byte record's `+3` + 3)
(bytes). z at 0x8000 or less lands the fish (record 5 `+0x10` = -7, record 0
idle, the leader to stage 6). A jump (`+4` = 3) waits on
`Sprite_ScriptTick`, then past frame 0x14 moves the tension `+0xA` by `+0x10`.
Otherwise, with record 4 idle, the tension above (below) the window for the
10-byte record's `+8` (`+9`) frames gives `Fish_Chance` a go: with record 5's
`+0x10` negative and the fish moving, a snap (stage 6); below, a break (stage
7). With `+9` counted out a new move: the tier by the strength `+0x9A`
against `+0x98` (below a quarter 3, a half 2, three quarters 1, else 0), the
kind's four chance bytes at `Fish_Kinds + 4 * tier`, each against `Rand &
0xF`: a jump (above -0x40 and tension positive; strength -5), a run (`+0x10`
from `Rand` and the kind's `+0x1D`, `+0x81` by the tension's gap), a rest, or
a drift; `+9` = (`Rand & 3` + 1) * (8 - tier). Else `+9` down and the strength
worn by `+0x81` on every 16th frame or every other. Then the tension clamped
to -0x30..0x30, the divisor, and the fish pulled: tension above the level and
moving, toward z 0 by 0x1000 (x turned at 0x60000 / 0x140000, the camera's
`Field_Kind2Z` following above 0x150000); below it with record 5 negative,
away, x drawn toward 0xF0000 by `(0xF0000 - x) >> 4 / (0x3E - z's cell)`
clamped to 0x1000.

## 2. Divergence

None. `DIVERGENCE.md`, `cheats.cpp`, `widescreen.cpp` and `fishing_text.cpp`
name no address in `0x5289A0..0x52CD46` nor the tables `0x66022C..0x66033F`,
`0x660350..0x660363` (grep, 2026-10-04); DIV-0069's patches are in the kind
0xF draws and the text tables, not here. `FishingPanel_S10Look`'s lines are 3D
F2 lines, not a full-frame fill (nothing for DIV-0041).

## 3. Arguments and answers

- `FishingPanel_Effect3Mode` reads `[esp+4]`'s byte; `FishingPanel_LeaveOnPress`
  the dword, of which `and eax, edx; test ax, ax` keeps 16 bits; al 0 / 1
  (`ret_mask` 0xFF). `Fish_AdjustStrength` reads `movsx cx, byte [esp+4]`;
  `Fish_Chance` `[esp+4] & 0xFF` and `imul byte [esp+8]`, and **writes both
  argument slots** (the caller's stack, never read again); its eax is 0 / 1
  whole. `Fish_LureInReach` / `Fish_LureClose` answer al (callers `test al,
  al`). The rest are `void`; the tail-jmp `Sprite_ScriptTick` answers of
  `FishingPanel_UseItemEnd`, `Fish_S5Move` and `Fish_S6Wait` are no caller's.
- **Leftovers above what callees read**, handed on as the callee reads them:
  `Fish_Hooked` hands `Fish_Chance` a stack dword whose upper three bytes are
  uninitialised (low byte the edge); the banks are pushed as `cx` / `ax` over
  a callee's leftovers (`Sprite_SetAnimationBank` reads a word); the
  animations as `al` / `dl` over the `Sprite_Current` pointer or leftovers (a
  byte); `Fish_LureInReach` pushes the height as `dx` over its caller's `edx`
  (`Sprite_PointInReach` reads a short); `FishingPanel_S1Box3In`'s box and text
  y are `movzx` over a callee's leftovers (the draws read 16 bits). Its box x
  is the `Sprite_Current` pointer's upper half above `+9`, multiplied whole:
  ours computes the same 32 bits (E1E's `PtrHi`).
- `FishingPanel_S10Look` calls `Gte_RotTransPers` with four arguments; ours
  (three) has no flag argument, which the original never reads
  (`psx_gte_transform.cpp`).
- **Same-expression ordering** (round thirteen's E3B trap): every `Rand` is
  taken into a local before the cell read after it.

## 4. The fuzz (`rest_1g_fuzz.cpp`)

45 clones, 6,000 rounds each, field mode (`g.field`), **not effect mode**
(neither machine runs on an effect record). 41 `kSprite`, four `kCall`
(`Effect3Mode`, `LeaveOnPress`, `AdjustStrength`, `Chance`); `ret_mask` 0xFF
on `LeaveOnPress`, `Chance`, `LureInReach`, `LureClose`. `sprite_span` 7
(`Fish_States`' length: `Fish_RunAll` reads the next record's `+1` after a
call). The six tables are `DataTable`s (their cells swapped for recorders).
`BOF3X_R1G_ONLY=<name>` runs the clones whose name contains it.

**The callees** (all the group's own listing): the nine of the group called
by `E8` (`SetRecords`, `Effect3Mode`, `PressLatch`, `LureInReach`,
`LureClose`, `Step`, `Heading`, `AdjustStrength`, `Chance`) and eighteen of
ours with the width each reads (section 3); `Rand` is the standard `kRand`.
**Louder stand-ins:** `AreaMap_Elevation` answers at the record's height give
or take one two times in three; `Fish_Heading` logs the `+8` it is handed
and half the time writes a new one (0..8: its callers read it after); `FishingPanel_PressLatch` writes `0x6BC717` 0..2;
`Gfx_CommitPrim` moves the packet cursor on 0x20 (each line its own packet).
`Gte_RotTransPers` hashes its vertex (6 bytes on the stack) and logs the
packet's sxy pointer.

**Regions** beyond field mode's: `0x939A00` + 0x30 (the sprite index and the
record pointers), `0x6BC700` + 0x20 (the latch, the sequences, the nibble,
the poses), `Game_Mode` / `Game_Step`, `Field_ActiveMember`, `0x93985C` + 4.
23,688 bytes, 43 regions, 286 stand-ins.

**The seed** (every round): the leader's three `Party_Members` records and the four
sprite records' bytes at their compares (fish: `+0` with and without bits 5 and
7, kind 0..22 or 0x15 / 0x16, direction 0..7 or past, `+9` 0 often, tension
`+0xA` at -0x31..0x31's edges, the steps at +/- 0x400 / 0x800 / 0x1000 and the
32-bit limits, x at 0x60000 / 0x80000 / 0x140000 / 0xF0000 +/- 1, z at 0x8000,
0x110000, 0x150000, 0x1A0000, 0x320000, 0x3C0000, 0x3E0000 +/- 1, height at 0,
-0x20, -0x40 +/- 1, -0x200, the frame word near 0x14, the strength `+0x9A` at
its tier boundaries against `+0x98`, `+0x81` signed); records 4..29 in use or
not with `+1` below 7; `Sprite_Current` the leader two times in three for the
leader's functions, a sprite record for the fish, `Field_ActiveMember` the same
record three times in four; the dispatchers' index below its table; the
record pointers into the scratch buffers with `+3`, `+8`, `+9`, `+0xE`, `+0xF`
at their compares; effect record 0 at state 4 / 5 and within / at / past
0x8000 and 0x400 of the fish; records 1, 3, 4, 5, 6 at the states the steps
test; the item bytes 0 / at their bases; the pose bytes equal half the time;
the spot (`0x905B88`) one whose counts fit 30 records; the pad on each bit the
steps test; `Rand`'s hint on the bits the fish test.

**The disturbance** (the group's case, from its hash only): the fish's `+9`,
`+0xA`, `+8`, height, `+4`, `+0x10`, kind (0..22); the member's strength
words; record 0's state; the sprite index; the leader's stage; the nibble;
the press latch; record 5's frame and level; record 4's state;
`Field_Kind2Hold`; the 20-byte record's `+0xE` / `+0xF`.

**Result** (this worktree, `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW=rest_1g`, exit
0): 270,000 rounds, 608,028 calls to the stand-ins, **0 mismatches** (the first
run, 4,000 rounds before `SeedFor`, passed too). On 2026-10-05 the count went
to 60,000 a function for the review's controls (2,700,000 rounds, 6,070,612
calls, 0 mismatches) and back to 6,000 the same evening with louder stand-ins
(section 6; `BOF3X_R1G_ROUNDS` overrides it for a control run). Every table entry reached
(handler recorders 493..18,387 calls each); the thinnest callees
`Fish_AdjustStrength` 360, `Inventory_Holds38To4DAt99` 516, `Fish_Chance`
1,337 calls. **`SeedFor`** adds, two times in three, each function's joint
conditions: `Fish_Swim` at rest at height 0 with no nibble; the lure tests
with record 0 at 4, nothing picked, record 4 idle, the leader at stage 3 and
record 0's `+7` within -2..4 of the kind's level; `Fish_Hooked` with record 4
idle, `+4` 0..3, record 5's level at the tension's gap bounds and the height
at -0x40 +/- 1; `Fish_AdjustStrength`'s strength at the delta's negation and a
negative `+0x98`. `Frame_Counter`'s low nibble 0, 8, 1 or 4 half the time.

**Under `'*'`** (this worktree, `BOF3X_SHADOW='*'`, after the rebinding):
exit 0, `inject: 8700 ours, 0 left original`, 1,019 self-test lines of 0
mismatches and none other (among them `rest_1g`, 608,236 calls, and
`effect_1e` / `effect_1f`, whose constants were rebound); the same with
`BOF3X_WIDE=1`: exit 0, 1,019, 8,700 ours. Each passed on its first run.
`tools/ledger_check.py`: 72 entries, 0 errors.

## 5. What the cut and the tool said, settled

- **Two starts no list had**, both functions of their own reached by table
  cells: `0x528BE0` (Stage1Steps[3] and [7]; after `0x528A90`'s jump tables)
  and `0x52BF90` (`Fish_States[4]`; after `0x52BBD0`'s jump table). Taken.
- **Extents**: band_rows' read sizes are the code's; the cut's are the
  catalogue's with padding, except `0x52BBD0` (cut 3,056, read 0x3B4: the
  catalogue ran on over `0x52BF90`) and the catalogue's `0x52B1B0` 0x92 and
  `0x52B6C0` 0x12C2 (hosts swallowing `0x52B200` and the fish states).
- **No case, no shared tail, nothing dropped.** The hidden starts are entries
  by address (table cells, a tail jmp for `0x52B200`); `0x528A90` and
  `0x52BBD0` carry their own jump tables inside their extents (clone
  `JumpTable`s); the byte table `0x528BA0` is read in place.
- **The labels**: "FishingPanel_Stage1Steps", "ChoiceMenu_Choices" were right;
  "Boot: field, map and sprites" and the `0x66030C` / `0x660314` units are
  stages 10 and 11; the `hypothesis` row `0x52B480` is the fish spawn.

## 6. Controls

`r1g/controls.py` (scratch): each plant replaces a string that occurs once in
`rest_1g.cpp`, rebuilds, runs the self-test on the clones whose name contains
the filter, restores and rebuilds.
**103 planted, 103 refused** (every one exit 3, by a count of mismatching
rounds; a dispatcher's filter also runs its steps, hence "of" a larger total).
Every function has at least one. The first run (4,000 rounds, before the
per-function seeds of `SeedFor`) left two unrefused: C56 (the rise's bound,
needing a height at `-0x100 L - 0x20` with the level's bits) and C91 (the
strength kept from 1, which differs only for a strength of exactly 0 with a
negative `+0x98`); the seeds now plant both, and `Fish_Heading`'s stand-in logs
the direction it is handed (it had overwritten it, hiding `Fish_Approach`'s
eight ways: C59 went 7 -> 599). **The thinnest**: C56 (1 round), C76 and C77
(9), C15 (11), C71 and C74 (17) - each a single-value boundary behind several
conditions in `Fish_Hooked` / `Fish_Swim` or the rule page's wrap.

| # | Function | Plant | Refused (rounds of 6,000) |
|---|---|---|--:|
| C01 | `FishingPanel_S1` | the step index + 1 (mod 11) | 6,000 of 84,000 |
| C02 | `FishingPanel_S1Begin` | the sprite index 0xFE | 5,958 |
| C03 | `FishingPanel_S1Begin` | record 3's mode 5 for 6 | 2,114 |
| C04 | `FishingPanel_S1Wait` | record 3 at 7 | 2,010 |
| C05 | `FishingPanel_S1Buttons` | the mask 0x75 | 35 |
| C06 | `FishingPanel_S1Buttons` | the warning 2 | 127 |
| C07 | `FishingPanel_S1Buttons` | stage 11 for 10 | 773 |
| C08 | `FishingPanel_S1Idle` | record 1 at 2 | 821 |
| C09 | `FishingPanel_S1Idle` | +9 = 5 | 821 |
| C10 | `FishingPanel_S1Box3In` | the pointer's upper half dropped | 6,000 |
| C11 | `FishingPanel_S1Box3In` | the message one lower | 6,000 |
| C12 | `ChoiceMenu_DataPage` | 22 pages | 57 |
| C13 | `ChoiceMenu_DataPage` | the wrap down to 0x15 | 48 |
| C14 | `ChoiceMenu_DataPage` | +0x3E + 1 read from +0x3C | 263 |
| C15 | `ChoiceMenu_RulePage` | seven pages | 11 |
| C16 | `ChoiceMenu_RulePage` | +8 = 0xFE | 85 |
| C17 | `FishingPanel_S9Back` | record 6 at 1 | 839 |
| C18 | `FishingPanel_S10` | the step index ^ 1 | 6,000 of 18,000 |
| C19 | `FishingPanel_S10Look` | the camera 0x7000 nearer | 3,039 |
| C20 | `FishingPanel_S10Look` | frames with bit 3 | 2,287 |
| C21 | `FishingPanel_S10Look` | the far end 0xCE00 | 1,505 |
| C22 | `FishingPanel_S10Look` | a primitive of 0x1C | 1,505 |
| C23 | `FishingPanel_S10End` | Field_Kind2Hold 1 holds | 1,997 |
| C24 | `FishingPanel_S11` | the step index + 1 (mod 4) | 6,000 of 30,000 |
| C25 | `FishingPanel_S11FadeOut` | transition 3 | 2,024 |
| C26 | `FishingPanel_S11Switch` | Game_Step 4 | 4,026 |
| C27 | `FishingPanel_S11Switch` | 0x93985F left | 4,004 |
| C28 | `FishingPanel_S11FadeIn` | pass flags 0x1E | 6,000 |
| C29 | `FishingPanel_S11End` | the wait word 1 | 4,026 |
| C30 | `FishingPanel_PoseSound` | pose 2's sound 0x206 | 459 |
| C31 | `FishingPanel_PoseSound` | no test against the pose before | 2,170 |
| C32 | `FishingPanel_UseItemEnd` | record 4's +6 = 2 | 6,000 |
| C33 | `FishingPanel_UseItemEnd` | record 4 read before the calls | 38 |
| C34 | `FishingPanel_SetRecords` | the 20-byte base 0x1B | 4,859 |
| C35 | `FishingPanel_SetRecords` | the 10-byte stride 12 | 3,607 |
| C36 | `FishingPanel_Effect3Mode` | state 5 for 4 | 960 |
| C37 | `FishingPanel_HoldTest` | +0xA = 7 | 943 |
| C38 | `FishingPanel_HoldTest` | held bit 0x2000 | 2,022 |
| C39 | `FishingPanel_LeaveOnPress` | the low byte only | 256 |
| C40 | `FishingPanel_LeaveOnPress` | stage 9 | 1,901 |
| C41 | `FishingPanel_EffectsStep` | frames 0xB | 2,023 |
| C42 | `FishingPanel_EffectsStep` | 4 frames left still steps | 238 |
| C43 | `FishingPanel_EffectsStep` | +0xA from the record's +0x11 | 64 |
| C44 | `FishingPanel_EffectsStep` | the depth not carried | 46 |
| C45 | `FishingPanel_PressLatch` | the mask 0xE000 | 1,472 |
| C46 | `Fish_Spawn` | +0 = 0x20 | 6,000 |
| C47 | `Fish_Spawn` | kind 0x14 not grown | 65 |
| C48 | `Fish_Spawn` | the growth bound M / 8 | 68 |
| C49 | `Fish_Spawn` | the strength / 9 | 6,000 |
| C50 | `Fish_RunAll` | the shade from -0x1F8 | 881 |
| C51 | `Fish_RunAll` | Sprite_Current not re-read after the call | 3,426 |
| C52 | `Fish_Begin` | +0x29 = 6 | 6,000 |
| C53 | `Fish_Begin` | x from 0x15 cells | 6,000 |
| C54 | `Fish_Begin` | a zero height -0x1F | 236 |
| C55 | `Fish_Swim` | a nibble on bits 0..2 clear | 89 |
| C56 | `Fish_Swim` | the rise from 0x21 | 1 |
| C57 | `Fish_Swim` | stop on bit 7 | 503 |
| C58 | `Fish_Settle` | state 0 | 4,007 |
| C59 | `Fish_Approach` | dx < 0, dz > 0 as 5 | 599 |
| C60 | `Fish_Approach` | the level clamped at 2 | 717 |
| C61 | `Fish_Approach` | the leader to stage 5 | 975 |
| C62 | `Fish_Approach` | the double one time in two | 67 |
| C63 | `Fish_Approach` | level 0's turn on 0xC0 | 32 |
| C64 | `Fish_Hooked` | landed with -8 | 506 |
| C65 | `Fish_Hooked` | the jump's frame from 0x14 | 55 |
| C66 | `Fish_Hooked` | the high count from +9 | 122 |
| C67 | `Fish_Hooked` | the break to stage 8 | 865 |
| C68 | `Fish_Hooked` | tier 1 at three quarters | 215 |
| C69 | `Fish_Hooked` | a jump from -0x40 | 43 |
| C70 | `Fish_Hooked` | the jump wears 4 | 123 |
| C71 | `Fish_Hooked` | +0x81 0xFD from -0x2F | 17 |
| C72 | `Fish_Hooked` | the run clamped at 4 | 44 |
| C73 | `Fish_Hooked` | frames by 9 - tier | 1,751 |
| C74 | `Fish_Hooked` | wear every 8th frame | 17 |
| C75 | `Fish_Hooked` | reeled 0x800 | 373 |
| C76 | `Fish_Hooked` | the left bank 0x60001 | 9 |
| C77 | `Fish_Hooked` | direction 2 from 0x800 | 9 |
| C78 | `Fish_Hooked` | the far line 0x3F | 593 |
| C79 | `Fish_Hooked` | +4's direction 4 | 578 |
| C80 | `Fish_Hooked` | the divisor 1 | 1,259 |
| C81 | `Fish_Hooked` | the snap's chance at the low edge | 87 |
| C82 | `Fish_S5` | the step index ^ 1 | 6,000 of 18,000 |
| C83 | `Fish_S5Center` | an arithmetic shift | 3,858 |
| C84 | `Fish_S5Move` | x's low word & 0xC000 | 357 |
| C85 | `Fish_S5Move` | state 2 | 802 |
| C86 | `Fish_S6` | the step index + 1 (mod 3) | 6,000 of 24,000 |
| C87 | `Fish_S6Begin` | only +0x3C's word cleared | 5,242 |
| C88 | `Fish_S6Wait` | the next kind's frame | 796 |
| C89 | `Fish_S6Release` | freed above 8 | 1,242 |
| C90 | `Fish_AdjustStrength` | the delta unsigned | 1,575 |
| C91 | `Fish_AdjustStrength` | kept from 1 | 894 |
| C92 | `Fish_Chance` | odds 9 under | 123 |
| C93 | `Fish_Chance` | a tie wins | 487 |
| C94 | `Fish_Chance` | the band's first odds 2 | 258 |
| C95 | `Fish_Step` | the climb from +0x16 | 2,716 |
| C96 | `Fish_Heading` | direction 7 doubled | 1,001 |
| C97 | `Fish_Heading` | the left turn below 0x80000 | 199 |
| C98 | `Fish_Heading` | small from below 0x400 | 961 |
| C99 | `Fish_Heading` | the top band from 0x1B0000 | 37 |
| D01 | `Fish_LureInReach` | margin + 4 | 3,923 |
| D02 | `Fish_LureInReach` | nibble 5 | 312 |
| D03 | `Fish_LureClose` | x within 0x8000 inclusive | 152 |
| D04 | `Fish_LureClose` | the height within 0x401 | 132 |

**Under the repaired disturbance** (2026-10-05, round fourteen's review
item 1: the group's case drawn by `sh::DisturbCase(h, 18)`, so the cases 0,
3, 6, 9, 12 and 15 - the fish's `+9`, its height, the member's strength
words, the leader's stage, record 5's frame, the kind - run for the first
time). The 103 controls re-run on `451edeb`, same script, 6,000 rounds:
**103 refused**; 20 counts moved, by at most 11 rounds (C33 38 -> 27, C87
5,242 -> 5,209, C71 17 -> 15; C56 still 1). Twelve new controls, at least
one on each cell a formerly dead case moves that the group re-reads after a
call, each the re-read replaced by the value read before the call *only
while the pointer is unchanged* (so the harness's own move of
`Sprite_Current` or the member cannot refuse it: only the group's case
can). At 6,000 rounds eight were refused (D05 7, D06 14, D07 4, D08 11,
D12 3, D14 238, D15 5, D16 6) and **four were not: D09, D10, D11, D13**.
None is equivalent - each was refused at 60,000 rounds - and the
unmutated self-test passes, so none points at ours: the fuzz was blind by
rarity. The group's case runs after about one call in 432 (two in three
hashes, case 14 of 16, one of 18), and those four re-reads follow only one
or two `Rand`s in `Fish_Hooked`'s run (the strength words, record 5's
frame) or two calls in `Fish_Swim` (the leader's stage). Boundary values
in cases 6 and 9 (a strength word at the other's `>> 1/2/4` +/- 1, the
stage 4 often) were tried and barely moved the counts (D09..D11 0, 1, 0 at
6,000; 4, 7, 3 at 60,000), so they were not kept. **The fuzz's change:** 60,000 rounds a
function (`rest_1g_fuzz.cpp`, was 6,000), nothing else. With it: the shadow
(`BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW=rest_1g`, this worktree) exit 0,
2,700,000 rounds, 6,070,612 calls to the stand-ins, **0 mismatches** (96 s);
the 103 controls again, **103 refused**, the thinnest C56 10, C77 83, C15
86, C76 91 (of 60,000); and the twelve new ones, all refused:

| # | Function | Plant | Refused (rounds of 60,000) |
|---|---|---|--:|
| D05 | `FishingPanel_S1Box3In` | case 0: `+9` read before `FishingPanel_DrawBox3`, for the test at 0 | 50 |
| D06 | `FishingPanel_S1Box3In` | case 0: `+9` read before the shade, for the window's y | 115 |
| D07 | `Fish_Begin` | case 3: the height read before `AreaMap_Elevation` | 71 |
| D08 | `Fish_Approach` | case 3: the height read before `Fish_Heading` and `AreaMap_Elevation` | 82 |
| D09 | `Fish_Hooked` | case 6: the run's test from `+0x9A` read before the `Rand`s | 6 |
| D10 | `Fish_Hooked` | case 6: the run's test from `+0x98` read before the `Rand`s | 5 |
| D11 | `Fish_Swim` | case 9: the leader's stage read before `Fish_LureInReach` and `Rand` | 2 |
| D12 | `Fish_Hooked` | case 12: the let-out test from record 5's frame read at entry | 56 |
| D13 | `Fish_Hooked` | case 12: the run's gap test from record 5's frame read at entry | 15 |
| D14 | `Fish_Spawn` | case 15: the top size by the kind written before `Rand` | 2,402 |
| D15 | `Fish_Settle` | case 15: the kind read before `Sprite_ScriptTick` | 57 |
| D16 | `Fish_Approach` | case 15: the bite's kind read before `Fish_LureClose` | 23 |

D11 (2 rounds) is the thinnest control of the group; section 4's result
line and the table above it (to D04) are the 6,000-round measurements.

**2026-10-05, the round's end (debt 18): back to 6,000 rounds.** The fuzz
is 6,000 rounds a function again (`BOF3X_R1G_ROUNDS` overrides it for a
control's run), with louder stand-ins on the re-reads' paths, each moving
the cell a quarter of the time from the noise: **`Rand`** (the harness's
`kRand` row re-listed with an effect, as R4A's) one of the member's strength
words - half of those at the run's test, `+0x9A` one either side of
`+0x98 >> 4` or `+0x98` at `+0x9A`'s 16 times one either side - record 5's
frame (-7 or not negative), or the leader's stage (3 <-> 4, `Fish_Swim`'s
test); `Fish_LureInReach` the stage; `AreaMap_Elevation` the height before
it answers (case 3's values); `FishingPanel_DrawBox3` and
`FishingPanel_DrawShade` `+9` (0..2); `Sprite_ScriptTick` and `Fish_LureClose`
the kind `+6` (below 23). And one seed: `Fish_Swim`'s height at the rise's
and the dive's bounds for its own kind's level (the general seed's edges
are for a level drawn apart from the kind), with `Rand`'s hint on the bits
0x10 / 0x20 that choose them - C56 1 -> 39. Section 6's tries had seeded
values in the cases; the cells needed moving at the call before the re-read.
In this worktree: the shadow 270,000 rounds, 0 mismatches, about two seconds
(the 60,000-round run took 96); **103 of 103 and the twelve new refused**, at
6,000 rounds:

| # | Refused (of 6,000): before (6,000), at 60,000 -> now |
|---|--:|
| D05 / D06 | 7 / 14, 50 / 115 -> **552 / 1,204** |
| D07 / D08 | 4 / 11, 71 / 82 -> **900 / 385** |
| D09 / D10 | 0 / 0, 6 / 5 -> **24 / 14** |
| D11 | 0, 2 -> **50** |
| D12 / D13 | 3 / 0, 56 / 15 -> **180 / 50** |
| D14 | 238, 2,402 -> 238 |
| D15 / D16 | 5 / 6, 57 / 23 -> **752 / 174** |
| C55 / C56 / C57 | 89 / 1 / 503 -> 46 / **39** / 563 |

The other 100 are the table's 6,000-round counts or within a few rounds of
them (C09 622, was 821; C59 600; C60 725; C71 13, was 17); the thinnest now
C76 and C77 9, C15 11, C71 13, D10 14, C74 17 - single-value boundaries, as
the first paragraph of this section says.

## 7. Latent defects and ranges (Capcom's, described, not fixed)

- **The dispatchers are unbounded**: `FishingPanel_S1` / `_S10` / `_S11` by
  `+3`, `Fish_RunAll` by each record's `+1`, `Fish_S5` / `_S6` by `+2` - the
  original jumps through the dword after each table. Ours aborts with a
  message. Not seen in play.
- **`Fish_Spawn`'s record index is unbounded**: the spot's counts summed
  over the 23 kinds fill records from 0 up; past 30 the original writes
  `0x7E01B8..`. Ours aborts. The shipped rows read for spots 0..15 sum to 17..25.
  Which spot bytes play gives `0x905B88` is not measured.
- **`Fish_Spawn` divides by the kind's top size** (`Fish_Kinds +0x1F`) and
  halves by it in a loop: a kind with 0 faults, with 1 never ends. The 23
  shipped kinds are 20..240; the kind is re-read from `Sprite_Current` after
  `Rand`, so only a `Sprite_Current` moved mid-spawn could meet another. Ours
  aborts in the loop when M / 2 is 0 and the size is above M (a top size of 0
  or 1: the check is before the subtraction since 2026-10-05, round fourteen's
  review item 9 - it was after the loop, which never ended), and at the divide
  on a top size of 0 with a roll of 0.
- **The kind and the direction index image tables unmasked** (`Fish_Kinds`
  by `+6`, `0x660340` / `MoveCmd_F9Steps` by `+8`, `0x660364` by `+6`): read
  in place, as R0A's direction (no fault inside the image).
- **`ChoiceMenu_DataPage` turns from `+0x3E`, writes `+0x3C`**; the rule page
  turns `+0x3C` itself. Reproduced; which is the shown page is the record's
  (E1F's) business.
- **`Fish_S5Center`'s logical shift**: `((v & 0xFFFF8000) - v) >> 3` with
  `shr`, so any fraction gives a step near 0x1FFFF000; eight such steps wrap
  back to the half cell. Reproduced.
- **`Fish_Chance` writes its caller's argument slots** (harmless: never read).
- **`FishingPanel_SetRecords`** gives a pointer before its table for an item
  byte below 0x1C / 0x2E (nothing read there by it; the readers then read
  whatever lies before). Reproduced.

Nothing here needs a ledger entry: no original read of never-written memory
reaches a draw or a decision (the uninitialised upper bytes of `Fish_Chance`'s
edge and of `FishingPanel_S10Look`'s vertex pad are never read by the callees).

## 8. Calls across groups, inbound

**Outbound**: none to another group of the round (`band_rows.py --edges`);
every callee is ours or the group's own.

**Inbound from outside the group** (for the rebinding pass):

| Caller | Owner | Calls | How |
|---|---|---|---|
| `0x496440` (game mode 8's entry) | R3G (wave three) | `Fish_Spawn` | E8 |
| `GameMode8_Frame` | E1F (ours) | `Fish_RunAll` | `SH_AT(at::kMode8Panel)`, rebound |
| `FishingPanel_S3Run`, `_S4Run`, `_S4Music`, `_S5Wait`, `_S6Wait`, `_S7Wait`, `_Leave`, `_UseItem` | E1E (ours) | `PoseSound`, `Effect3Mode`, `HoldTest`, `EffectsStep`, `LeaveOnPress`, `UseItemEnd` | `SH_AT` of `effect_1e_callees.h`, rebound |
| `ChoiceMenu_Run` | E1F | the two pages | `ChoiceMenu_Choices` |
| `Field_LeaderStates[9]` `0x528880` | R1F | the three dispatchers | `FishingPanel_Stages` |

**Harness rows that list functions of this group by address**
(`scenario_harness.cpp`, the effect-standard rows of round thirteen):
`0x52B2A0` (`{kU8}`), `0x52B1B0`, `0x52B2E0`, `0x52B370`, `0x52B200` (no
arguments), `0x52B330` (`{kAll}`, `kGarbage`), `0x52B6C0`. They key on the
address, and every caller of ours calls by the address (the constants keep
their values), so none breaks. Each matches the reading but `0x52B330`: it
answers al 0 / 1 (the row answers garbage) and reads 16 bits of its argument
(the row compares all 32) - stricter, not wrong; for the coordinator's fold.
`effect_1e_fuzz.cpp`'s six `E_RAW` rows likewise key on the address and stay.

## 9. The live route

The catalogue's reach columns are empty for all 45. HANDOFF (the catch
route's reach, 2026-10-03) records that the owner's
`tools/recipes/campingFishing.txt` and `caughFish.txt` enter "the same 16
fishing functions" in `0x52B1B0..0x52CCD0` (the catalogue's listed starts
there; the fish states hidden in `0x52B6C0`'s extent run under it); no trace
file of either is under `analysis/calltrace`. The stages 1, 10, 11 and the
two pages: no trace names them. Here: fuzz only. **The coordinator's check**
is `caughFish.txt`'s `randlog` (the `Rand` count per frame must not move: ours
calls `Rand` exactly where the original does, in its order) and the frame
hash / state hash on both routes.

## 10. The rebinding

`band_rows.py --refs --group R1G` and `grep -rn -i` of the 45 over
`src/game`: 55 raw references to 12 functions.

| File | Change |
|---|---|
| `effect_1e_callees.h` | `kPoseSound`, `kUseItemEnd`, `kEffect3Mode`, `kHoldTest`, `kEffectsStep`, `kLeaveOnPress` = `bof3::addr::FishingPanel_...` (values unchanged) |
| `effect_1f_callees.h` | `kMode8Panel = bof3::addr::Fish_RunAll` (value unchanged; the header now includes `symbols.gen.h`) |

**Left raw, on purpose**: `effect_1e_fuzz.cpp`'s `CallSite` tables and its six
`E_RAW` callee rows, `effect_1f_fuzz.cpp`'s `kCalls52CF00` (the disassembly's
targets; the rows key on the address); `scenario_harness.cpp`'s seven
`FX_RAW` rows (a harness: not this group's to edit; section 8); comments in
`effect_1e.cpp`, `field_e1.cpp`, `effect_1e_callees.h` describing the
round-thirteen state. No file of another group of this round refers to the
45.

## 11. For `analysis/calltrace/entries_logic.txt`

32 lines appended to the main checkout's file (2026-10-04): the 30 starts it
lacked and the smaller extents `0052B1B0 48` and `0052B6C0 84` beside the
catalogue's host lines (`92`, `12C2`). The other 13 were already listed with
the extents read here.

## 12. The fishing records' fields (2026-11-08)

From the US fishing overlay and the group's code. Rod: `+0` the cast meter's
step, `+1` its motion, `+2` distance, `+3` the box's size, `+4..+7` the box's speeds, `+8` /
`+9` the snap and break waits. Lure: `+0`, `+4`, `+8` float rates.

**The box and the arrow** (corrected 2026-12-09; the first reading called `+3`
a cursor and `+7` a held-reel speed). While a fish is on the line
(`Fish_Hooked`, `FishingPanel_S4Run` and the mark `EffectKind0C_Aim`, which
effect record 5 runs), the panel draws an **arrow**, the fish's tension (its
`+0xA`, -0x30..0x30), and a **box**, the bar the player keeps around the arrow.
The box's word `+0x30` in record 5 is its centre: the mark is drawn from
`+0x30 - 4 * [+3] + 0xAD`, `([+3] + 3) * 8` wide, and the arrow at
`+0xA + 0xB9`, so the two meet when `+0x30` equals the tension. Each frame
`+0x30` moves by record 5's `+0x10`, held to `4 * [+3] - 0x24 .. (9 - [+3]) * 4`.
The fish is drawn in while the tension is above `+0x30`.

- `+0`, `+1`: the cast's power meter (`EffectKind03_Start` / `_Fade`), a
  level 0..0xFF drawn as a bar. `+0` (unsigned) is its step a frame; 0 stops
  it. `+1` is its motion: 0 up and down between 0 and 0xFF, 1 up to 0xFF and
  back to 0 at once, 2 speeding up by `+0` a frame and bouncing off 0xFF until
  it stops at 0. Any other value: the meter does not move.
- `+2` (unsigned): the cast's distance. The lure's rise is
  `[+2] * meter / 255 + 8` (`EffectKind05_Start`, record 2's `+0xC` the meter).
- `+3`: the box's half-width less 3 (in steps of 4 pixels a side). It also
  sets the window `Fish_Hooked` tests (`+0x30` -/+ 4 * ([+3] + 3)), the
  arrow's tug on a reel press (`0xFE - [+3]` into the fish's `+0x1C`), the
  blink of a held reel (`3 >> [+3]` of `Frame_Counter`), and the box's travel.
- `+4..+7` (signed bytes): the values `FishingPanel_S4Run` writes to record 5's `+0x10`, the
  box's speed, by the pad (`0x20` the reel button; `0xC000` left or down,
  `0x3000` up or right, `docs/controls.md`'s bits):

  | Byte | Written when |
  |---|---|
  | `+4` | the reel button held, no direction held |
  | `+5` | the frame left or down is pressed. It stays for 8 frames (the fish's `+9` counts them), then `+0x10` is 0 while the direction stays held |
  | `+6` | up or right held. The fish's `+0x1C` is set to 0, so the reel's tug stops |
  | `+7` | the reel button pressed or held while left or down is held and its 8 frames are not out (`FishingPanel_S4Pose`); after them, `+4` |

  With no input `+0x10` is 0, and the mark moves itself by -1 or 1 a frame
  toward the arrow after the arrow is outside its margin for 15 frames.
  Which way each byte moves the box is the sign of the rod's value. On the
  six shipped rods `+4`, `+5` and `+7` are negative (the box moves left) and
  `+6` is positive (right): the US disc's records, 2026-12-13
  ([`rom-editor-v21.md`](rom-editor-v21.md) 7).
- `+8` (unsigned): frames the tension stays above the window before `Fish_Chance` may
  snap the line (only while `+0x10` is negative and the fish moves).
- `+9` (unsigned): frames below the window before `Fish_Chance` may let the fish go.

Read from the code (`src/game/field/fishing_panel.cpp` `FishingPanel_S4Run`,
`FishingPanel_S4Pose`, `FishingPanel_S4Blink`, `Fish_Hooked`;
`src/game/effect/effect_kind_0f.cpp` `EffectKind03_Start`, `EffectKind03_Fade`,
`EffectKind05_Start`, `EffectKind0C_Aim`), not played.
