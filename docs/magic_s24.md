# Spell group S24: MAGIC104, MAGIC105, MAGIC106

**Status:** STABLE (2026-09-26; merged as PR #27, 2026-09-27). All 47 functions are ours
(`src/game/magic_s24.cpp`, shadow name `magic_s24`). They are fuzzed
headless through the shared harness with 0 mismatches, and every planted
control is refused, except one equivalent mutant (section 4). No recorded route casts
these spells, so they stay fuzz-only until the owner looks at them.

**Source layout (2026-11-09):** the 47 functions this group took live in the files of their translation units now: `src/game/magic/sirocco.cpp`, `src/game/magic/kyrie.cpp`, `src/game/magic/spell_death.cpp` ([`source-layout.md`](source-layout.md)). `src/game/magic_s24.cpp` itself is retired. A `src/game/magic_s24.cpp` path or line below is as it was written; `python tools/cite_lookup.py src/game/magic_s24.cpp:LINE` answers it.

Group S24 of round nine ([`takeover-queue-round9-spells.md`](takeover-queue-round9-spells.md) §4),
taken with the spell harness ([`magic_harness.md`](magic_harness.md)).
Three `Magic_Rows` overlays, contiguous in the band:

| Unit | Row | Extent | Functions | Bytes | Ability, read one id down |
|---|--:|---|--:|--:|---|
| MAGIC104 | 14 | `0x4D04B0..0x4D16D3` | 19 | 4,512 | Sirocco |
| MAGIC105 | 64 | `0x4D16E0..0x4D2442` | 16 | 3,310 | Kyrie |
| MAGIC106 | 104 | `0x4D2450..0x4D2D7E` | 12 | 2,246 | Death |

The ability names are hypotheses. The shift is TCRF's rule, and it breaks
at least once ([`cut-content.md`](cut-content.md) §2). Nothing in the code
depends on the names, so the functions are named `Sirocco_`, `Kyrie_` and
`SpellDeath_` by unit, plus what each one does. The descriptions below are
readings of the code. Whether they match what the spell looks like on
screen is for the owner's eye; nothing here claims what these spells do in
the game.

`tools/magic_rows.py --unit MAGIC104 / 105 / 106` gives 47 functions not yet
ours, and the reading found none missing from the extents and none extra.
Two bodies are reached from more than their own file:

- `0x4D1AA0` is reached from 15 files. It is named
  `MagicFx_EndWithChildren` because it is a generic "wait for my children,
  tell the owner, free" step.
- `0x4D18E0..0x4D1B60`, `0x4D1AC0`, `0x4D1B60` and `0x4D21C0` are reached
  from MAGIC104 and MAGIC105. MAGIC104's only way to them is through
  `.data`, where the tables run on without a gap (section 2).

## 1. What each overlay does (by reading)

**MAGIC104.** `Sirocco_Task` is the kind-2 task: a four-entry stack table by
`+1`.

- **`Sirocco_Start`** takes the facing from the acting actor's record
  (`[0x904B3C] +8`). It flips the facing by 2 when the target side's 0x40
  bit and "the actor is a party member" agree. It centres on the targets
  through `0x4FC0E0`, then spawns eight kind-1 children, parameter `0xB`,
  at the pair offsets of `Sirocco_ChildOffsets`. Each child gets its offset
  turned by the facing (`0x446770`), and each spawn plays sound `0x102`.
- **`Sirocco_WaitFirstRing`** waits until the last whirl writes its index 7
  into the task's `+0xB`.
- **`Sirocco_SecondRing`** counts down `+9`, then spawns eight more children
  with `+1` 0.
- **`Sirocco_End`** runs once `+0xB` is 7 again. It sets the targets' 0x40
  flag, sets the effect-done bit and frees the task.

The child `Sirocco_Child` dispatches through `.data` by `+1`:

- **Whirl** (`+1` = 1): `Sirocco_WhirlDelay`, `_WhirlGrow`, `_WhirlSpin` and
  `_WhirlEnd`, by `+2`. While `+2` is not 0, each frame draws
  `Sirocco_PushMatrix`, then `_DrawRing` (32 POLY_G4), `_DrawDisc` (32
  POLY_G3) and `_DrawFunnel` (up to 8 rows of 16 POLY_G4). The funnel's
  colour follows `+2`: a gradient while it grows, a fade by `+0xA` after.
- **Burst** (`+1` = 0): `Sirocco_BurstDelay`, then `_BurstShrink`, which
  draws `Sirocco_DrawSphere` (8 x 8 POLY_G4) as it sinks. The burst's draws
  are framed by draw-mode primitives on ordering slot 4.

**MAGIC105.** `Kyrie_Task` runs `Kyrie_Start` or `BattleFx_Finish` by
`+1`. After that it runs and draws every live record of its own 64-record
pool, `Kyrie_MotePool` (`0x695C38`, records of `0x84`). For each one it
sets `Sprite_Current` to the record and the owner to the record's `+0x80`,
then puts both back.

- **`Kyrie_Start`** empties the pool and centres on the targets. It turns
  an offset of -8.0 by the owner's facing, and sets `+0xC` to
  `Math_Ratan2` back to the field's point. It then makes seven orbs (kind
  1, parameter `0x33`), sets CLUT strip row 26 semi-transparent (the same
  code as `FxDiscFan_Start`'s), and plays sound `0x100`.
- **An orb** (`Kyrie_Orb`, a four-entry stack table by `+2`) does the
  following in turn:
  - `_OrbStart` takes its two angles from `Kyrie_OrbAngles` plus the
    owner's `+0xC`.
  - `_OrbEmit` asks `Kyrie_MoteAlloc` for a mote every fourth frame and
    counts it in `+0xB`, while `+9` rises to 32.
  - `_OrbHold` waits 64 frames.
  - `MagicFx_EndWithChildren` ends the orb.

  Each frame until then it draws `+9` stacked POLY_G4 bands
  (`Kyrie_DrawOrb`), coloured from `Kyrie_OrbColours` and fading by
  `+0xA`.
- **A mote** runs `Kyrie_Mote`, then `Kyrie_MoteRun`. The run switches
  the sprite bank `0x9039D8` to `0x8E3580` while it runs:
  - `_MoteStart` places the mote round the orb and finds the ground under
    it. It sets the mote up as a sprite (texture `0x1D`, CLUT `0xA0`,
    semi-transparent) with animation 1 or 2, chosen by `Rand`.
  - `_MoteDrift` makes it wobble and sink. When its script ends, or it
    falls below the ground, it tells the orb and frees itself.
  - `Kyrie_MoteDraw` draws the mote's frame as a list of SPRTs.

**MAGIC106.** `SpellDeath_Task` runs `SpellDeath_Start` or `BattleFx_Finish` by
`+1`. It then runs every live spark of `SpellDeath_SparkPool` (`0x697D38`, 96
records of `0x20`). For each one, `SpellDeath_SparkCurrent` (`0x698938`) is set
to the spark and the owner to the spark's `+0x1C`.

- **`SpellDeath_Start`** takes the point from the source sprite, raised by
  `0x1000000`. It allocates 96 sparks, each with a delay (`Rand` and its
  number), and plays sounds `0x100` and `0x101`.
- **A spark** (`SpellDeath_SparkRun`, by `+2`) does the following in turn:
  - `_SparkDelay` places the spark on a circle round the owner and picks
    colours with `Rand`.
  - `_SparkConverge` closes the circle in. Spark 0 sets the target's 0x10
    flag as it arrives.
  - `_SparkSpin` spins it while the colours shift.
  - `_SparkRise` rises and dims it on odd frames, then frees it
    (`SpellDeath_SparkFree`).

  Each spark is drawn as four POLY_G3 shards (`SpellDeath_DrawSpark`).

## 2. Tables, dispatch, and what aborts

**Stack tables** (checked immediates):

- `Sirocco_Task`: 4 entries by `+1`;
- `Kyrie_Task` and `SpellDeath_Task`: 2 entries by `+1`;
- `Kyrie_Orb`: 4 entries by `+2`.

**`.data` tables**, read in place. `symbols.toml` names them all; they run
end to end with no gap between them:

- `0x65B868`: `Sirocco_ChildPhases` (2), `_WhirlPhases` (4), `_BurstPhases`
  (2), then `Kyrie_ChildPhases` (1);
- `0x65B8B4`: `Kyrie_MotePhases` (1), then `_MoteRunPhases` (2);
- `0x65B8E0`: `SpellDeath_SparkPhases` (1), then `_SparkRunPhases` (4).

The sizes are the entries each index's writers can reach. `magic_rows.py`
counts each run as one table (9, 3 and 5 entries), and the fuzz swaps each
run as one. Past its own table, each of the originals' dispatchers calls
the next table's entries or data. Ours aborts there, as every dispatcher
the project has taken does. That is not a divergence: the index is past
anything the game writes.

**Other `.data`** named: `Sirocco_ChildOffsets`, `Kyrie_OrbAngles`,
`Kyrie_OrbColours`, `Kyrie_MoteSizes` and `SpellDeath_ShardTables`. The two
pools and `SpellDeath_SparkCurrent` are named too.

No divergence and no ledger entry. Each function is a faithful
replacement, including every memory re-read after a call: `Sprite_Current`,
the owner, `SpellDeath_SparkCurrent`, the scratch words `0x903850..` and the
vertices `0x9037A0..`. DIVERGENCE.md and `cheats.cpp` patch nothing in
`0x4D04B0..0x4D2D7E` (grep, 2026-09-25).

## 3. Calls across groups

Both of these go through raw addresses in `magic_s24_callees.h`, re-aimed
at recorders in the fuzz, and neither is bound here:

- **`0x4FC0E0`** (group L's, the effect library). It centres the effect on
  the targeted side: the mean `+0x34` / `+0x38` / `+0x3E` of every actor of
  the side, by the 0x40 bit of `0x904B44`, that is not out. The result
  goes into `Sprite_Current`. It divides by the count unchecked, so a side
  with no one standing divides by 0. That is by reading, and the defect is
  L's to describe.
- **`0x446770`** (engine code outside the band, in no group). It turns a
  task's `+0xC` / `+0x10` by its facing `+8`, in quarter turns.

Everything else is already ours and is called by name: the GTE and GPU
helpers, `Math_Sin` / `_Cos` / `_Ratan2`, `MapView_LinkPrimAt`,
`Gfx_CommitPrim`, `AreaMap_Elevation`, `Sprite_SetAnimation`,
`BattleActor_UpdateScreenXY`, `BattleFx_Finish` and the standard set.

## 4. The fuzz, and the controls

`BOF3X_SHADOW=magic_s24` (`magic_s24_fuzz.cpp`) runs through
`magic_harness::Run`: 47 clones and 2,000 rounds a function.

**Callees.** The group lists 39 callees beyond the standard set:

- **The GTE and GPU helpers.** A GTE input the caller builds in its own
  frame is logged by its bytes (`deref`). These are the vector and angles
  of `Gte_RotTrans` and `Gte_RotMatrix`, and the vertices of
  `Gte_RotTransPers3` / `4`. Output matrices are masked.
- **The group's own functions called directly** (`Answer::kPhase`). These
  are logged as the task they run for; the spark phases also log
  `SpellDeath_SparkCurrent`.
- **The two allocators.** `Kyrie_MoteAlloc` answers `0xFF..0x3F`, so the
  "none left" path is reached. `SpellDeath_SparkAlloc` answers `0..0x5F`,
  because its caller does not test for 0xFF (section 6).

**Regions** beyond the standard ones:

- the vertex and scratch words;
- `Field_Kind2X` / `Z`;
- `Gfx_PacketNext` and a 256-byte primitive buffer;
- a frame buffer for `Kyrie_MoteDraw`;
- the sprite bank;
- the CLUT row and its source;
- both pools and `SpellDeath_SparkCurrent`;
- the named `.data` tables, which are randomised and then put back.

**Primitives.** Every `MapView_LinkPrimAt` and `Gfx_CommitPrim` also logs
the 0x40 bytes at `Gfx_PacketNext` through an `effect`. The draws write
each primitive into the same bytes, so without this the regions would
compare only the last one.

**`phase_span = 2`.** `Sirocco_Burst` dispatches by `+2` after two calls, so
the disturbance keeps the phase bytes at 0 or 1.

**The seed** puts every pointer the functions dereference back inside:

- `Gfx_PacketNext`, `0x904B3C` and `SpellDeath_SparkCurrent`;
- the pools' owners;
- each task's frame pointer `+0x54` / `+0x5A`.

It also puts each compare on its boundary or one either side: the
countdowns, `+9` at 8 / 16 / 24 / 32, the screen bounds of the mote draw,
the converge limit, the spin caps, the frame parity, the full and
one-free pools, and the target's 0x40 bit. The group's `disturb` moves the
packet pointer, the current spark, a scratch or vertex byte, or a byte of
the current spark.

**Result in this worktree** (2026-09-26, after the port onto the folded
harness `ea27991`):

    shadow      magic_s24 self-test: 94000 rounds over 47 functions (2000 each), 8118126 calls to the stand-ins,
                0 MISMATCHES; 23696 bytes of state (24 regions) and the stand-ins' log compared

`BOF3X_SHADOW='*'` gave exit 0. Call counts depend on the build directory
(the harness's records live in our DLL); see HANDOFF.

**Controls.** Each was planted alone by a script (not committed: apply,
build, run `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW=magic_s24`, restore).
80 controls were planted. 79 are refused by a count (exit 3), each only in the function or functions it touches. The one not refused, F3 (the funnel's gradient switching at 0x900 instead of 0x800), is an equivalent mutant, not a gap. The only angle between the two thresholds is 0x800, at column 8, where both branches write the same bytes: (8 + 5) << 4 and 0x50 - (8 << 4) are both 0xD0, and (8 + 6) << 4 and 0x60 - (8 << 4) are both 0xE0. F3b moves the threshold to 0x700 instead, and it is refused. The thinnest controls are J3 (6 rounds: a mirrored part needs part bit 7, +0x2A and the screen bounds together), L2 (7: a pool with only the 96th record free) and O4 (16: the allocator's 0xFF answer).

| | Planted | Refused in (rounds of 2,000) |
|---|---|---|
| T1 | Sirocco_Task: entries 0 and 1 swapped | Sirocco_Task 978 |
| S1 | Sirocco_Start: facing flip on disagreement | Sirocco_Start 1,791 |
| S2 | Sirocco_Start: sound 0x103 | Sirocco_Start 2,000 |
| S3 | Sirocco_Start: spin i not 2i | Sirocco_Start 2,000 |
| C1 | ring child: +0x3C from +0x38 | Sirocco_Start 2,000, Sirocco_SecondRing 345 |
| C2 | ring child: offset pair z from x | Sirocco_Start 2,000, Sirocco_SecondRing 345 |
| C3 | ring child: turned before the offset is stored | Sirocco_Start 383, Sirocco_SecondRing 71 |
| W1 | Sirocco_WaitFirstRing: waits for 6 | Sirocco_WaitFirstRing 681 |
| R1 | Sirocco_SecondRing: delay 16i | Sirocco_SecondRing 345 |
| E1 | Sirocco_End: done bit 8 | Sirocco_End 252 |
| D1 | Sirocco_WhirlDelay: odd/even sounds swapped | Sirocco_WhirlDelay 346 |
| G1 | Sirocco_WhirlGrow: at 9 | Sirocco_WhirlGrow 675 |
| P1 | Sirocco_WhirlSpin: at 0x11 | Sirocco_WhirlSpin 700 |
| N1 | Sirocco_WhirlEnd: owner +0xB not set | Sirocco_WhirlEnd 272 |
| H1 | Sirocco_Whirl: draws on +2 == 0 too | Sirocco_Whirl 264 |
| F1 | Funnel: radius 31 | Sirocco_DrawFunnel 781 |
| F2 | Funnel: rows rounded down (>> 1) | Sirocco_DrawFunnel 136 |
| F4 | Funnel: case 2 fade *11 | Sirocco_DrawFunnel 1,195 |
| F5 | Funnel: draw mode 0xB4 | Sirocco_DrawFunnel 1,649 |
| M1 | Sirocco_PushMatrix: angle mask 7 | Sirocco_PushMatrix 490 |
| M2 | PointOf: height not halved | Sirocco_PushMatrix 2,000, Kyrie_PushMatrix 2,000, SpellDeath_PushMatrix 2,000 |
| K1 | Disc: colour 0x3F | Sirocco_DrawDisc 2,000 |
| K2 | Disc: rim >> 8 | Sirocco_DrawDisc 1,995 |
| K3 | Disc: closing mode on slot 4 | Sirocco_DrawDisc 2,000 |
| G2 | Ring: outer colour above 9 | Sirocco_DrawRing 339 |
| G3 | Ring: inner radius *33 | Sirocco_DrawRing 1,989 |
| B1 | Sirocco_Burst: second mode on slot 5 | Sirocco_Burst 2,000 |
| B2 | BurstDelay: height +0x100 | Sirocco_BurstDelay 1,000 |
| B3 | BurstShrink: height -0x20 | Sirocco_BurstShrink 2,000 |
| Y1 | Sphere: colour +9 * 16 + 2 | Sirocco_DrawSphere 2,000 |
| Y2 | Sphere: latitude to 0xB00 | Sirocco_DrawSphere 2,000 |
| T2 | Kyrie_Task: mote owner not set | Kyrie_Task 2,000 |
| A1 | Kyrie_Start: offset -7.0 | Kyrie_Start 2,000 |
| A2 | Kyrie_Start: Ratan2 arguments swapped | Kyrie_Start 2,000 |
| A3 | Kyrie_Start: CLUT bit 14 | Kyrie_Start 2,000 |
| A4 | Kyrie_Start: six orbs | Kyrie_Start 2,000 |
| O1 | Kyrie_Orb: draws on +2 == 3 | Kyrie_Orb 232 |
| O2 | OrbStart: +0x10 from the first word | Kyrie_OrbStart 1,968 |
| O3 | OrbEmit: every other frame | Kyrie_OrbEmit 246 |
| O4 | OrbEmit: 0xFF not tested | Kyrie_OrbEmit 16 |
| O5 | OrbHold: at 0x3F | Kyrie_OrbHold 379 |
| X1 | EndWithChildren: owner not decremented | MagicFx_EndWithChildren 1,010 |
| V1 | DrawOrb: colour c >> 5 | Kyrie_DrawOrb 1,987 |
| V2 | DrawOrb: band radius << 5 | Kyrie_DrawOrb 1,975 |
| V3 | DrawOrb: no band for +9 1 | Kyrie_DrawOrb 509 |
| U1 | MoteRun: bank not put back | Kyrie_MoteRun 2,000 |
| Q1 | MoteStart: radius >> 4 | Kyrie_MoteStart 2,000 |
| Q2 | MoteStart: ground not sign-extended | Kyrie_MoteStart 989 |
| Q3 | MoteStart: animation (r & 1) | Kyrie_MoteStart 2,000 |
| Q4 | MoteStart: +0xA & 0x1F | Kyrie_MoteStart 1,006 |
| Z1 | MoteDrift: > not >= | Kyrie_MoteDrift 101 |
| Z2 | MoteDrift: no sign-extension | Kyrie_MoteDrift 1,741 |
| L1 | MoteAlloc: not marked | Kyrie_MoteAlloc 1,517 |
| J1 | MoteDraw: x bound 0x17F | Kyrie_MoteDraw 120 |
| J2 | MoteDraw: CLUT row 0x1E1 | Kyrie_MoteDraw 390 |
| J3 | MoteDraw: mirror ignores +0x2A | Kyrie_MoteDraw 6 |
| J4 | MoteDraw: semi bit 4 | Kyrie_MoteDraw 476 |
| J5 | MoteDraw: tint + 0x7F | Kyrie_MoteDraw 765 |
| I1 | SpellDeath_Task: owner put back before the call | SpellDeath_Task 2,000 |
| I2 | SpellDeath_Start: height +0x800000 | SpellDeath_Start 2,000 |
| I3 | SpellDeath_Start: delay groups of 64 | SpellDeath_Start 2,000 |
| I4 | SpellDeath_Start: +8 0x3F - delay | SpellDeath_Start 2,000 |
| I5 | SparkRun: draws on +2 == 0 | SpellDeath_SparkRun 242 |
| I6 | SparkDelay: radius +5 | SpellDeath_SparkDelay 328 |
| I7 | SparkDelay: colour & 3 | SpellDeath_SparkDelay 278 |
| I8 | Converge: limit +0x21 | SpellDeath_SparkConverge 319 |
| I9 | Converge: flag for every spark | SpellDeath_SparkConverge 856 |
| I10 | Converge: radius -1 | SpellDeath_SparkConverge 2,000 |
| I11 | Spin: +5 up to 0xD | SpellDeath_SparkSpin 341 |
| I12 | Spin: +3 up to 8 | SpellDeath_SparkSpin 331 |
| I13 | SparkTurn: & 0x7FF | SpellDeath_SparkSpin 1,021, SpellDeath_SparkRise 974 |
| I14 | Rise: even frames | SpellDeath_SparkRise 2,000 |
| I15 | SpellDeath_PushMatrix: +3 * 0x40 | SpellDeath_PushMatrix 1,970 |
| I16 | DrawSpark: colours in order | SpellDeath_DrawSpark 1,962 |
| I17 | DrawSpark: tilt & 7 | SpellDeath_DrawSpark 1,882 |
| I18 | DrawSpark: height << 4 | SpellDeath_DrawSpark 2,000 |
| L2 | SparkAlloc: pool of 95 | SpellDeath_SparkAlloc 7 |
| L3 | SparkFree: +4 kept | SpellDeath_SparkFree 1,992 |
| F3b | Funnel: gradient step at 0x700 | Sirocco_DrawFunnel 1,461 |

**Re-run 2026-09-26 on the kFlag-fixed harness ([`magic_harness.md`](magic_harness.md) §8): 2 controls in the affected functions, 2 refused** - Z1 and Z2, the controls in `Kyrie_MoteDrift` (the one section-8 function), rebuilt from the table (Z2 as the x step's 29-bit sign-extension dropped); each by exit 3 with a count only there: Z1 95 (was 101), Z2 1,741. Clean self-test after them 0 mismatches, exit 0. No fuzz change.

## 5. What nothing reached

Every function here is fuzz-only. The combat route casts none of these
spells (the queue's §5), and neither do the shop or world-map routes.
The owner's live check is to cast rows 14, 64 and 104, with DIV-0045's
cheat putting the abilities in a list. What to look for:

- **MAGIC104:** two rings of whirls round the targets, then the targets'
  reaction.
- **MAGIC105:** seven orbs shedding sprite motes.
- **MAGIC106:** a closing, spinning ring of sparks.

The fuzz does not reach two things:

- `Kyrie_MoteDraw`'s real frame data. Its seed is random bytes.
- The real GTE results, since recorders answer garbage. What the
  projections draw is the owner's eye, not the fuzz.

## 6. Latent defects (Capcom's, kept; described, not numbered)

Numbered D89, D93, D97 and D129 in [`known-defects.md`](known-defects.md).

- **Unchecked dispatch indices.** Every stack table and `.data` dispatch
  here is unchecked, and past its table the original calls the next
  table's entries or data (section 2). Ours aborts.
- **`SpellDeath_Start` can write past the spark pool.** It never tests
  `SpellDeath_SparkAlloc`'s 0xFF "none". A full pool would write the new spark
  `0x1FE0` bytes past the pool's start, beyond its `0xC00` bytes. It cannot
  happen as written, because the start empties the pool before it
  allocates exactly 96.
- **Unbounded orb index.** `Kyrie_OrbStart` and `Kyrie_DrawOrb` index
  `Kyrie_OrbAngles` / `_OrbColours` by the orb index `+4` without a bound.
  `Kyrie_Start` only writes 0..6.
- **`Kyrie_ChildPhases` has one entry.** A `+1` of 1 would jump to the
  words of `Kyrie_OrbAngles`, but nothing steps it.
- **`Kyrie_OrbEmit` can overcount.** It counts a mote in `+0xB` only when
  one was allocated, and each mote counts itself down in `_MoteDrift`. An
  orb whose motes outlive it waits in `MagicFx_EndWithChildren` until they
  are gone. That is by design; noted only because the count is a byte.
- **Whirl 0 can outlive its parent** (a defect candidate, by reading and
  not measured). `Sirocco_WhirlEnd` and `Sirocco_BurstShrink` signal by index,
  not by count: each writes its own index into the parent's `+0xB`, and
  the parent moves on at 7.
  - In the first ring, whirl i's delay `+0xA` starts at 2i. Whirl 0's
    starts at 0, and `Sirocco_WhirlDelay` decrements before it tests, so it
    wraps to 255 frames. Whirl 7 therefore ends first, at about 14 + 24
    frames, and the parent goes on to the second ring.
  - Burst 7 (delay 113 frames) then ends the parent at about 170 frames.
  - Whirl 0 is still drawing until about 280 frames. When it ends it writes
    its `+0xB` through its owner pointer, into a task slot that has been
    freed and may be reused by then.

  On screen this would be a lone late whirl, which is a guess. The live
  check is a cast of row 14 with a watch on the task slots.

## 7. For `analysis/calltrace/entries_logic.txt`

39 lines were appended to the main checkout's copy under a `group S24`
comment. The other eight were already listed right. Six earlier lines were
host extents and are now listed again with the smaller extent:
`004D0FF0`, `004D1370`, `004D1F30`, `004D2220`, `004D25C0` and `004D2D00`.
