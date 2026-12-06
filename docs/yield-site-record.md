# The yield track's unit Y2: a site per chain, or a record per frame

**Status:** DECIDED (the owner, 2026-12-01; section 6). **Unit Y2a is built
(2026-12-01, the desktop, branch `quicksave/y2a-frame-record` off `main`
`133acb6a`; section 8 says what was built, what differs from sections 3 to 5,
and what was run). Unit Y2b is built (2026-12-04, the laptop, branch
`yield/y2b` off `main` `e0c7c3ed`; section 9). Unit Y2c is built (2026-12-05,
the laptop, branch `yield/y2c` off `main` `d25140cc`; section 10). Y2b-r took L8 and site 28
(2026-12-05, the laptop; section 11); frame 9 is in no take. Unit Y2d is built (2026-12-05, the laptop, branch
`yield/y2d` off `main` `a0b8edbb`; section 12).** Sections 0 to 7 are the design
note as the owner answered it, read against `quicksave/y2-design` off
`quicksave/y1-transition` `d475773c` with nothing built or run: every count
there is a reading of the source, and section 7 says what was not checked.
The note answers the owner's stage B call 2
([`wide-image-stage-b.md`](wide-image-stage-b.md) 7): "decide for Y2 by a
short design note first".

## 0. The answer

**Y2 uses a record per frame for its eight nested statements, and two plain
sites for its two loops.** `FishingPanel_S8Leave`, `Scena03_GiveFlier` and the
six scene steps sleep three to eight calls below the task body, under
callers that branch at every level. Counted as B2 and Y1 counted (one site
per statement and chain), they are 62 places by the audit and 79 by a
re-read of the same graph (section 1.2), and more with the callers the audit
did not list (1.3). Counted per frame, they are 38 frame rows (1.4). The cut
functions are the same in both shapes. A site per chain adds a resume entry
and a site row per chain on top; a record per frame adds one walker. Both
need a mark at every caller that branches, because the edges go through
callee tables and the image's dispatch tables, so the per-chain shape saves
no runtime work either (section 2b). The record fits in today's 16 bytes of
locals under one site id, so **the quicksave format does not change** and no
state revision is raised (3c). It needs one new check in `snapshot.cpp`'s
`Parse` so that an unknown frame is a refusal, not a `Fatal`. The two loops,
`Scena17_EndTask` and `PartySet_ErrorLoop`, have one chain and no caller's
rest. They are A2's shape (site 1's) and stay plain sites.

## 1. What was counted

### 1.1 The audit's numbers, reproduced

The Y2 rows of `analysis/yield_audit.tsv` (wide-image branch `fd4dd77d`)
sum to 10 statements, **10 to 62 places**:

```
awk -F'\t' '$2 ~ /FishingPanel_S8Leave|PartySet_ErrorLoop|Scena03_GiveFlier|Scena1[0-7]_(Run|Outro|End)/ \
  && $7=="live" {mn+=$10; mx+=$11; n++} END {print n, mn, mx}' analysis/yield_audit.tsv
10 10 62
```

Per statement: `FishingPanel_S8Leave` 1..11, `PartySet_ErrorLoop` 1,
`Scena03_GiveFlier` 1..19, each scene step 1..5, `Scena17_EndTask` 1. All 16
unnamed live rows sum to 21..73, the audit's "up to 73". The statements are
at the lines the TSV gives on this branch too (`grep -n Task_Sleep` over the
eight files: `fishing_panel.cpp:1559`, `mode_11.cpp:382`, `scena_03.cpp:1369`,
`scena_10_3.cpp:1405`, `scena_13_2.cpp:406, 740`, `scena_14_2.cpp:889, 1506`,
`scena_17.cpp:563, 1062`).

### 1.2 The chains, re-read

The frames from each statement up to the task body, and what each leaves
after its call:

- **Tail dispatches leave nothing.** `FishingPanel_S8` (`fishing_panel.cpp:1550`,
  `Run` at `:70-77`), `Field_LeaderFrame` (`field_4.cpp:388-393`),
  `Scena03_ObjectHook` (`scena_03.cpp:1311-1315`), each chapter's `_Frame`
  and `_Run` (`scena_13_2.cpp:358-361, 383-386`; `scena_10_3.cpp:868-871,
  901-904`; `scena_17.cpp:240-241, 290-291, 551-552`) and `GameMode4_Run`
  (`transition.cpp:1096-1103`) call last. They need no cut and no record.
- **The frames with a rest** are listed in 1.4.

The audit's chain counts are a floor even on its own graph, for two reasons:

1. **It did not follow two callers it names.** `Party_ExtraFrame` is called
   by `Field_Frame` and `Field_FrameScripted` (`field_3.cpp:483, 502`), so it
   carries their chains, not one. `Field_PassageTrigger` is a leader state's
   step under `Field_LeaderFrame` (`field_4.cpp:1404-1405, 1519-1528`), so it
   carries the leader's chains.
2. **`Menu_Frame` is mode 3's step 1 itself** by its own comment
   (`field_3.cpp:544-547`: "mode 3's step 1, ... 0x656A74 entry 1"), so a
   scene step under it has a sixth chain: `GameMode3_Run`'s dispatch, beside
   `GameMode3_Leave` and the two menu waits.

Y1 merged chains whose rest is the same text into one site (`GameMode9_Leave`
under modes 9 and 10: `state-by-name-sites.md` 13). With that rule,
`Field_Frame`'s nine callers have seven rests: `GameMode_Field` (the request
switch, `transition.cpp:869-943`), `Shop_Open`'s second call (`Game_Step + 1`,
`:1418-1419`), none (`Shop_Open`'s first call `:1409-1410`, `Shop_Close`
`:1441`, `Mode9LeaveAfterWait` `:1541`), and the wait under each of sites 9
to 12 (`FieldWaitPass`, `:1622-1629`). So:

| Statement | Audit (TSV) | Re-read, same graph, Y1's merge | How |
|---|--:|--:|---|
| `FishingPanel_S8Leave` | 11 | 9 | `Field_MembersFrame` under `Field_Frame`'s 7 rests and `Field_FrameScripted`; `Field_PartyFirstFrame` 1 |
| `Scena03_GiveFlier` | 19 | 32 | `Field_ObjectsFrame` under 7 + 1 + the seven mode-5 steps (`BattleFrames`, `transition.cpp:245-248`; callers `:1115..1346`) = 15; `Party_ExtraFrame` under 7 + 1 = 8; `Field_PassageTrigger` under the leader's 9 |
| six scene steps | 5 each, 30 | 6 each, 36 | `Field_ModeDispatch` under `GameMode_Field` (`:867`), `Field_FrameScripted` (`field_3.cpp:499`), `Menu_Frame` (`:549`) under step 1, `GameMode3_Leave` (`transition.cpp:1084`) and the waits at sites 13 and 14 (`:1658`) |
| `PartySet_ErrorLoop` | 1 | 1 | never returns (`mode_11.cpp:375-384`) |
| `Scena17_EndTask` | 1 | 1 | task 0's body after a restart (`scena_17.cpp:1056-1064`) |
| **Y2** | **62** | **79** | |

The seven mode-5 steps' rests are not all one text: four keep a byte across
`BattleFrames` (`turned` `transition.cpp:1133`, `placed` `:1171`, `done`
`:1241`, `back` `:1346`), which the audit's "alive across" column does not
list. So up to 7, not fewer.

### 1.3 Callers the audit did not list

A grep of the frame functions' names and callee-table members over
`src/game` (`grep -rn -E 'Field_MembersFrame|...|members_frame|first_frame'`,
fuzz files left out) finds more callers on the leader's chain:

- `Field_MembersFrame` from `Mode11_FieldFrame` (`field_3.cpp:533`; called by
  `GameMode11_Frame`, `_Look`, `_LookEnd`, `transition.cpp:1579, 1587,
  1594`), `GameMode8_Frame` (`fishing_panel.cpp:3179`; called by
  `GameMode8_Enter`, `transition.cpp:1468`, and mode 8's step 1 by its
  comment), `Party_PlacesByList` (`field_6.cpp:1536`; called by
  `GameMode5_Leave`, `transition.cpp:1298`), and `Area_Enter`
  (`item_trade.cpp:1029`).
- `Field_PartyFirstFrame` from `Area_Enter` (`item_trade.cpp:1021`).
  `Area_Enter` keeps its arguments `x`, `z`, `flags` and `drop_in` across
  both calls (`:1026-1035`): 10 bytes, more than a frame record holds with
  the rest of a chain.
- `field_event::g.member_frame` for members 2 and 3 (`field_6.cpp:1791`): not
  followed. If a member's states reach `Field_PassageTrigger`, `Object5` gains
  chains again.

Each adds about one chain to `FishingPanel_S8Leave` and one to each of
`Object5`'s passage chains: **about 95 per chain, and still not a closure.**
Under the frame record each adds one or two frame rows.

### 1.4 The frames, and what is alive at each

A frame row is a call whose caller has work after it. Leaves first, then
the frames up the chains. "Locals" is what the rest reads that is not in
the span or a constant.

| # | Frame (the rest after the call) | Locals | Source |
|--:|---|---|---|
| L1 | `FishingPanel_S8Leave` after its sleep: the camera, `Transition_Start(3)`, the animation, `+3 = 1` | none | `fishing_panel.cpp:1558-1570` |
| L2 | `Scena03_GiveFlier` after its sleep: the loop's test, `Sound_ResumeAll` | none (the two arguments are not read after) | `scena_03.cpp:1361-1372` |
| L3-L8 | each scene step after its sleep: `SetRequest(6)`, the next step (`Scena10_Run4` also `CallA(0)`) | none | 1.1's lines |
| 1 | `Field_MembersFrame` after `leader()`: members 2 and 3 | none (flags and count read again) | `field_3.cpp:587-608` |
| 2 | `Field_PartyFirstFrame` after `leader_frame()`: the loop on | `i`, 1 byte | `field_6.cpp:1782-1797` |
| 3-5 | `Field_Frame` after `extra_frame()`, `members()`, `objects()`: the rest of the frame | none | `field_3.cpp:481-494` |
| 6-9 | `Field_FrameScripted` after `mode_dispatch()`, `extra_frame()`, `members()`, `objects()` | none | `field_3.cpp:498-513` |
| 10 | `Field_ObjectsFrame` after `idle(object)`: that object's ticks, the loop on | the counter `n`, 1 byte (`object` and `context` derive from it) | `field_3.cpp:658-701` |
| 11 | `Party_ExtraFrame` after `idle(object)`: the loop on | `n`, 1 byte (over `Sprite_ObjectsExtra`) | `event_cond.cpp:343-359` |
| 12 | `Field_ObjectIdle` after `trigger(object)`: the request test, the facing | the object, 1 byte (below) | `field_3.cpp:829-852` |
| 13 | `Field_ObjectTrigger` after the chapter's hook: `object[0x86] = 0xFF` | the object, 1 byte | `field_7.cpp:242-251` |
| 14 | `Field_PassageTrigger` after `Field_ObjectTrigger`: `step = 2` | none | `field_4.cpp:1519-1528` |
| 15 | `BattleFrames` after `Field_ObjectsFrame`: `Field_LoadingFrame` | none | `transition.cpp:245-248` |
| 16-22 | the seven mode-5 steps after `BattleFrames` | 0 or 1 byte each (1.2) | `transition.cpp:1113..1346` |
| 23 | `Field_ModeDispatch` after the chapter's slot 0: `mode_tail()` | none (the chapter read afresh) | `field_7.cpp:231-235` |
| 24, 25 | `GameMode_Field` after `event_dispatch()` (the frame, the switch) and after `field_frame()` (the switch) | none | `transition.cpp:866-943` |
| 26 | `Menu_Frame` after `mode_dispatch()`: `menu_states`, `task_records` | none | `field_3.cpp:548-552` |
| 27 | `GameMode3_Leave` after `Menu_Frame`: its transition, site 14's wait, the rest | none | `transition.cpp:1083-1091` |
| 28 | `MenuWaitPass` after `menu_frame()`: the wait's test, its loop, the step's rest | the wait's site (13, 14) and `run`: 2 bytes | `transition.cpp:1653-1666` |
| 29 | `FieldWaitPass` after `field_frame()`: the same for the field's wait | the site (9..12) and `run`: 2 bytes | `transition.cpp:1622-1635` |
| 30 | `Shop_Open` after its second `field_frame()`: `Game_Step + 1` | none | `transition.cpp:1418-1419` |

**The object, as a byte.** Under frame 10 it is `Sprite_Objects + n * 0xA4`;
under 11 `Sprite_ObjectsExtra + n * 0xA4`; under 14 it is a 0xA4-byte record
on `Field_PassageTrigger`'s stack (`field_4.cpp:1521-1525`), which dies with
that frame. A byte tag covers the three (an index, an extra index, "the
passage record"). On a resume the passage record is a scratch record of
ours: frame 13 writes `+0x86` into it and nothing reads it after.

So **8 leaves and 30 frames, 38 rows**, against 79 chains. The deepest
chain stored is `Object5` under `Field_ObjectsFrame` under `Field_Frame`
under a field wait: L2, 13, 12, 10, 4, 29 = 6 ids and 5 bytes of locals.

## 2. Shape A: a site per (statement, chain), as B2 and Y1

**(a) Counts.** 79 sites and 79 resume entries by the re-read (62 by the
audit's count; about 95 with 1.3). Ids 27 to 105 or more.

**(b) Code.** The same 38 cut functions as shape B: each frame with a rest is
split after its call into a function the original calls and the resume
calls (B2's "one text, entered two ways", `state-by-name-sites.md` 8). Then
per chain: a `kSites` row, a `SiteId`, and a resume entry that calls the
chain's rests in order, then `FieldTaskPassEnd` and `FieldTaskLoop`
(`transition.cpp:681-690`; B2's `ResumeWaitEnter` at `:1697-1703` is the
pattern, 5 lines). About 79 x 6 lines.

**The leaf cannot see its chain.** Every branching edge goes through a
callee table or the image's tables: `mode_tasks::g.event_dispatch` and
`.field_frame` (`transition.cpp:867-868`), `field_frame::g.members`,
`.objects`, `.extra_frame`, `.idle` (`field_3.cpp:483-485, 684`),
`object_kinds::gObjectKinds.trigger` (`:832`), `Scenario_Hooks` slots 0 and 1
(`field_7.cpp:232-233, 246-248`). B2 met this with one edge and a static the
caller sets (`WaitAt`, `state-by-name-sites.md` 8). Y2 needs a mark at every
branching node on the chain - `Field_Frame`'s, `Field_FrameScripted`'s,
`Field_MembersFrame`'s, `Field_LeaderFrame`'s, `Field_ObjectsFrame`'s,
`Party_ExtraFrame`'s, `Field_ObjectIdle`'s, `Field_ObjectTrigger`'s,
`BattleFrames`'s, `Field_ModeDispatch`'s and `Menu_Frame`'s callers - and a
table from the marks to the site id. Those marks are a frame stack.

**A resume must put the outer marks back.** A resume runs the rests in
sequence, not nested. If an inner rest reaches another Y2 leaf (the resume
of `FishingPanel_S8Leave` under `Field_Frame` runs `objects()`, which may
reach `Object5`), the marks for the frames still pending must be set, or the
second yield names the wrong chain or none. Each of 79 resume entries must
push them by hand.

**(c) Format.** No change: new site ids in the existing `TASKS` record
(`snapshot.cpp:155-160`, 28 bytes a task), as B2 and Y1 added 15 and 11.
Locals per site are at most 9 bytes (the objects' counter and a wait's
`WaitLocals`; audit 2.2), under the 16. No state revision: a new site gives no existing byte a new meaning
(`snapshot.cpp:116-118`, one row).

**(d) Gate.** As Y1 (`state-by-name-sites.md` 16): the state hash identical
tick for tick, the census with 0 disagreements, a forced portable load
(`BOF3X_QSPORTABLE=1`, `quicksave_check.py cross`) at each reached site.
Each of 79 resume entries is its own text; a take proves one.

**(e) Risk.** No route reaches any Y2 statement (audit 4: 0 frames on 16
routes). A site no take reaches is "built, never taken", as Y1's 16, 20, 21
and 26 (`state-by-name-sites.md` 17). Under shape A that would be most of 79
texts.

## 3. Shape B: a record per frame

**(a) Counts.** 38 frame rows (1.4) and one site, "a frame list". With 1.3's
callers whose locals fit, about 45.

**(b) Code.**

- `task_yield.h`: a per-task frame stack beside `g_entries` (a static of
  ours, outside the span); a frame table `kFrames` - a permanent frame id
  (its own id space, never reused), the rest function, the locals' size, the
  ids of the frames that may stand directly outside it (or "the task body");
  a guard `FrameAt(id, locals)` that pushes before the call and pops after.
- Each frame row's call is wrapped: `{ const FrameAt f(kFrameFieldMembers);
  field_frame::g.members(); } FieldFrameAfterMembers();`. Tail dispatches
  get nothing (1.2).
- A leaf pushes its own frame and yields through `Task_YieldFrames(sleep)`:
  it checks that the stack is a path (each frame's outside frame is one its
  row allows, the outermost may stand under the task body), packs it into
  the 16 bytes - a count, then per frame innermost first its id byte and its
  locals - and calls `Task_YieldAt(kSiteFrames, 1, packed, 16, sleep)`. A
  stack that is not a path (a fuzz recorder or Capcom's code in a table, a
  caller with no mark) or longer than 16 bytes sleeps at no site: the take is
  "not portable", as today.
- The resume entry, `ResumeFrames`: `Task_YieldResume(kSiteFrames, buf,
  16)`, decode, check again (a `Fatal`: `Parse` refused anything bad first),
  **put the list back as the frame stack**, then for each frame innermost
  first pop it and call its rest; then `FieldTaskPassEnd`, `FieldTaskLoop`.
  Because the pending frames are on the stack while an inner rest runs, a
  second yield inside a rest records the right list with no extra code: 2b's
  hazard does not exist.
- Frames 28 and 29 end in B2's wait. B2's resume entries are split into the
  rest after each wait (sites 9 to 14: `EnterAfterWait` + `EnterEnd`,
  `ToMenuEnd`, and so on, `transition.cpp:1697-1745`), which frames 28 and
  29 call by the site in their locals. Behaviour-neutral.

**(c) Format.** **No change to the file.** The list is the locals of one
site, `kSiteFrames` (id 27), 16 bytes; the `TASKS` record keeps its 4 x 28
bytes (`state-by-name-format.md` 2; `snapshot.cpp:155-160, 168`). Every
chain of 1.2 packs into 12 bytes or less. No state revision (as 2c).

What does change is the **check in `Parse`**. Today it checks a site's id
and its locals' size (`snapshot.cpp:1344-1352`). An older build that lists
site 27 but not a frame added later would accept the file and stop at the
walker's `Fatal` after the restore began. So `task_yield::Site` gains an
optional `check(locals, bytes, why)` that `Parse` calls beside `FindSite`:
an unknown frame id, a list that is not a path, or a wrong size is the
refusal "(a task at an unknown place)", before a byte is written, with the
save half offered (`state-by-name-format.md` 5). About 15 lines in
`snapshot.cpp` and two self-test cases. B2 and Y1 needed no change there.
(A way with no `snapshot.cpp` change: a new frame-list site id each time a
release adds frames, each id naming a fixed frame set. It works and is
clumsier.)

**Compatibility.** A B2 or Y1 file has no site 27 and loads as before. A file
at a frame list loads in a later build that keeps its frame ids, and is
refused, not crashed, by an earlier one. Shape A behaves the same way with
site ids. Across releases the portable load also requires the same bound
VAs (`snapshot.cpp:1330-1334`, "(other functions bound)"), so today a
release that binds another function set refuses older files whatever their
sites: that is B3's matter, not Y2's.

Widening the record instead (`kLocalsMax` above 16) would change
`tasks_bytes`, which `Parse` refuses as "another format"
(`snapshot.cpp:1265`): every B2 and Y1 file would be refused. Not
recommended.

**(d) Gate.** Shape A's, and two more: the census checks each recorded
frame against the chain's return addresses (`tools/task_census.py`
learns the frame list), and the self-test packs, checks and refuses
synthetic lists (`state-by-name-format.md` 6 builds TASKS conditions the same
way). Because the marks sit on every field frame's path (`Field_Frame`,
`Field_FrameScripted`, the objects' loop), the state hash must also cover
routes through modes 3, 4 and 5: `worldMapAndAreaTransition` and
`menu_screens` (the waits, the menu), `cutsceneAndNue` (mode 4),
`bossAndFlash` (mode 5's `BattleFrames`), beside the plan's four
(`masterAndManillo`, `shisuMinigame`, `bridgeWalk`, `combat`).

**(e) Risk.** A frame row is proven by any take whose list holds it: frame 4
(`Field_Frame` after `objects()`) is proven by one `Object5` take and serves
every later object handler's yield. What exists to reach the leaves:

- **The scene steps:** `tools/chapter_jump.py` crafts a save at a chosen
  chapter, state, run and step, area and position (its header, lines 1-6).
  Each step sleeps on its first frame once the transition word is clear
  (`WaitClear`) or the request is not 2. Not tried. That reaches the
  `GameMode_Field` chain (frames 23, 24). The menu chains (26-28) need a run
  in state 2 with the menu open; the audit doubts it can happen (audit 5).
- **`Scena17_Outro00` and `Scena17_EndTask`:** `tools/recipes/myriaFightAndEnding.txt`,
  the owner's whole ending with the roll (its header; retired 2026-12-05 for
  `goodEnding.txt`, the same ending re-recorded - 9 says why). Long ("--speed 8");
  its census was never run. `ending17.txt` starts chapter 17's intro, not
  part 3.
- **`Scena03_GiveFlier`:** chapter 3's key item and stream. No recipe; a
  chapter-jump save beside the object and a new recorded touch would.
- **`FishingPanel_S8Leave`:** leader state 9, stage 8. `caughFish` was in the
  staging census (`state-by-name-round.md` 2.1) and did not reach it.
  **`tools/recipes/fishFails.txt` does** (the owner's recording, 2026-12-03,
  from `masterAndManillo`: three failed casts, each confirmed out through
  stage 8). Census, two runs on the Linux x86-64 build of stage B's tip
  (`~/bof3x-runs/y2d` in the desktop's WSL, the US disc-only home, en-US),
  `BOF3X_TASKCENSUS` read by `tools/task_census.py`: task 0 stands in
  `FishingPanel_S8Leave+0x95` (its `Task_Sleep(1)`) for 3 frames, one per
  failure, under `Field_MembersFrame+0xa8` < `GameMode8_Frame+0x73`, depth
  `0x4c8`, mode 8, carrying site 7 and nested by its chain. The two census
  files are byte-identical. By the owner's play and the lure each used up or
  kept: the two coin failures stage 7, the worm's stage 6 (stages 5 and 6
  use up a lure, 7 does not). **`tools/recipes/fishFails2.txt`** (the same
  save, 2026-12-03) is the third way out: a Sinker left on the bottom until
  the line catches on the rocks, stage 5. Its census, two runs the same way:
  `FishingPanel_S8Leave+0x95` for 1 frame, the same chain and depth, the two
  files byte-identical. Stage 3 checks the snag every 16th frame against the
  lure record's `+0x11`, so a lure whose byte is 0 (the Worm and the Coin
  among them) never snags.
- **`PartySet_ErrorLoop`:** a data error (`mode_11.cpp:367-372`); a crafted
  party set could reach it. A take there loads into the same error screen.
- **A forced take** (a switch that yields at a chosen statement) does not
  exist. Not proposed: it would prove the walker, not the rests.

A row no take reaches is listed "built, never taken", as Y1 did.

## 4. What Y2 uses

| Statements | Shape | Ids | Why |
|---|---|---|---|
| `FishingPanel_S8Leave`, `Scena03_GiveFlier`, the six scene steps | the frame record | site 27 (`kSiteFrames`), frames from 1 | 38 rows against 79 chains; no hand-pushed marks on resume; a frame proven once serves every chain through it |
| `Scena17_EndTask` | a plain site, A2's | 28 | one chain; the loop at its end, as site 1 (`Field_Task`) |
| `PartySet_ErrorLoop` | a plain site, A2's | 29 | one chain; never returns |
| B2's and Y1's 26 sites | unchanged | 1..26 | B2's six wait sites gain a rest-after-the-wait function each, for frames 28, 29 |

The frame record is the answer for Y2, not a rewrite of B2 or Y1: their
chains are one or two frames deep and already proven.

## 5. The units (one agent each, in order: they share `task_yield.h`, `transition.cpp` and `field_3.cpp`)

| Unit | What | Files | Proof |
|---|---|---|---|
| **Y2a** the record | the frame stack, `FrameAt`, `kFrames`, `Task_YieldFrames`, `ResumeFrames`; `Parse`'s check and its self-test cases; the census's frame check; sites 28 and 29 | `task_yield.h`, `task.cpp`, `snapshot.cpp`, `tools/task_census.py`, `scena_17.cpp`, `mode_11.cpp` | self-test; state hash identical (no frame in use yet); `myriaFightAndEnding` census and a take at site 28 if it reaches the end |
| **Y2b** the scenes | leaves L3-L8; frames 9, 23, 24; 26-28 only if a run under the menu is found; B2's rests after the menu waits | the four scenario files, `field_7.cpp`, `field_3.cpp`, `transition.cpp` | chapter-jump saves at each step's sleep; `Scena17_Outro00` on `myriaFightAndEnding` |
| **Y2c** the objects | leaf L2; frames 3-8 (the objects' and extra frames' edges), 10-13, 15-22, 25, 29, 30; B2's rests after the field waits | `scena_03.cpp`, `field_3.cpp`, `field_7.cpp`, `event_cond.cpp`, `transition.cpp` | a chapter-3 save and a new recipe, or "built, never taken" |
| **Y2d** the leader | leaf L1; frames 1, 2, 14, and the members' callers of 1.3 whose locals fit | `fishing_panel.cpp`, `field_3.cpp`, `field_4.cpp`, `field_6.cpp`, `transition.cpp` | a play that reaches stage 8, or "built, never taken" |

Each unit's gate is 3d's; each updates `yield_audit.py`'s `site` column for
its rows when the two branches meet (`state-by-name-sites.md` 17).

## 6. For the owner

**Answered by the owner, 2026-12-01:** 1, the mixed answer, **yes**. 2, **`Parse`'s check**. 3, the scene steps
under the menu **left not portable** until a route shows a run there. 4, **new recipes first** for Y2c and Y2d:
a resume entry no take has proved is not built (Y1's four untaken sites share their functions with a taken
sibling; Y2c's and Y2d's would not). 5, `PartySet_ErrorLoop` **not named**: a data-error screen loads as its save.
Y2a starts after the desktop's checks of Y1.

1. The mixed answer of section 4: the frame record for the eight nested
   statements, plain sites for the two loops?
2. `Parse`'s check (`snapshot.cpp`, about 15 lines), or a new frame-list
   site id per release that adds frames (no `snapshot.cpp` change)?
3. The scene steps under the menu (frames 26-28): build them with no take,
   or leave those takes "not portable" until a route shows a run under the
   menu?
4. The bar for Y2c and Y2d, which no route reaches: "built, never taken" as
   Y1's four sites, or new recipes first (a chapter-3 object, the stage-8
   panel)?
5. `PartySet_ErrorLoop`: name it (a cheap site), or leave a data-error
   screen not portable?

## 7. Not verified

- Nothing was built or run. Every count is a reading of the source at
  `d475773c`; the frame count (38) and the chain count (79) are mine, and
  neither is a closure (1.3).
- `Menu_Frame` as mode 3's step 1 rests on its comment (`field_3.cpp:544-547`),
  not on the table in the image.
- The tail dispatches of 1.2 are read from the source, not from `objdump`.
  A compiled frame that keeps a register across them would not change the
  design (the rest is still empty), but was not looked at.
- That every Y2 chain packs into 16 bytes holds for 1.2's graph; `Area_Enter`'s
  chains (1.3) do not fit and would stay "not portable".
- Whether a member's frame (`field_event::g.member_frame`) reaches
  `Field_PassageTrigger`.
- That nothing reads `Field_PassageTrigger`'s stack record after
  `Field_ObjectTrigger` returns (the scratch record of 1.4 depends on it),
  and whether the state hash covers the task stacks.
- The fifth mode-5 step's locals (`GameMode5_Load`, `transition.cpp:1187-1200`)
  in full.
- The hosted build and the fuzz: by the source the marks add no call
  through a callee table, so the recorded calls stay the same; the i686
  `codegen_same.py` and the fuzz are the desktop's.
- The cost of the marks on the objects' loop (a push and a pop around each
  `idle` call): read as small, not measured.

## 8. Unit Y2a, as built (2026-12-01)

Branch `quicksave/y2a-frame-record` off `main` `133acb6a` (Y1 merged, PR
#309). The record, its walker, `Parse`'s check, the census's frame check and
site 28. **No frame row yet and no call marked but the body's:** Y2b to Y2d
add the rows with the calls they mark, so no take stands at site 27 in this
build and none can be loaded at it. No ledger entry: no behaviour changes
(8.4).

### 8.1 What was built

| Piece | Where | What |
|---|---|---|
| The table | `src/hook/task_yield.h` `Frame`, `FrameTable`, `kFrames` | a row a frame: a permanent id (1..254), its name, the rest after the call (`RestFn`, called with the frame's locals), the locals' size (at most 8), whether it is a leaf, and up to 12 ids that may stand directly outside it (`kFrameBody`, 0, is Field_Task's loop). `kFrames` has no row |
| The marks | `FrameAt`, `FrameBody`; `g_frames`, `Task_FrameDepth` | a stack a task record, 16 marks deep, statics of ours outside the span. `FrameAt(id, locals, bytes)` around a call pushes and pops; `FrameBody` around `FieldTaskLoop`'s handler call (`transition.cpp`) makes the stack that one mark |
| The yield | `Task_YieldFrames(leaf, locals, bytes, frames, sleep)` in `task.cpp` | marks the leaf, and if the marks are a path by the table under `kFrameBody` and pack into 16 bytes, sleeps through `Task_YieldAt(kSiteFrames, ...)` with the list; otherwise through `sleep(frames)` at no site, as before |
| The list | `FramesPack`, `FramesCheck` | 16 bytes: the count, then each frame innermost first as its id byte and its locals, then 0. The check: the size, a count of 1 or more, every id a row, a leaf innermost and nowhere else, each frame's outside one its row lists, the outermost under the body, 0 after the list |
| The resume | `ResumeFrames` (`transition.cpp`), `Task_ResumeFrames`, `FramesWalk` (`task.cpp`) | site 27's entry: the list read and checked, put back as the marks under `kFrameBody`, then each frame popped and its rest called, innermost first (a Fatal if a rest returns with other marks standing than it was entered with); then `FieldTaskPassEnd`, `FieldTaskLoop` |
| The refusal | `task_yield::Site::check`; `snapshot.cpp` `Parse` | a site may carry a check of its locals; `Parse` calls it beside `FindSite` and the size test. Site 27's is `FramesSiteCheck` (`FramesCheck` against `kFrames`): a list this build cannot resume from is "(a task at an unknown place)", before a byte is written, the save half offered |
| Site 28 | `scena_17.cpp` `Scena17EndTaskLoop`, `ResumeScena17EndTask` | `Scena17_EndTask`'s loop, site 1's shape: the sleep ends the pass, the resume entry is the loop, no locals |
| The census | `src/hook/task_census.cpp`, `tools/task_census.py` | a row at site 27 carries its list (a `list` column; a chain seen with two lists is two rows) and the file the build's frame rows (`#yieldframe`); `--sites` checks each frame of a list against the chain by `FRAME_FUNCTIONS` (empty until a unit adds rows) and the chain's end against the field bodies; site 28 is in `SITE_FUNCTIONS` |
| The audit | `analysis/yield_audit.tsv`, `tools/yield_audit.py` | `Scena17_EndTask`'s row is `Scena17EndTaskLoop`, site 28; `--check` compared the TSV's `/` paths with the platform's separator and reported every row on Windows (50 statements, 100 differences on `main`): the path is normalised, 0 differences |

Ids: site 27 `kSiteFrames`, site 28 `kSiteScena17EndTask`. **29 is not
used**: `PartySet_ErrorLoop` is not named (the owner's answer 5), and the id
stays free for it.

### 8.2 Two things sections 3 to 5 did not have

**(a) `Task_Restart` leaves frames without returning through them.**
`Scena17_Outro12` restarts the field task at `Scena17_EndTask` from inside a
scene step (`scena_17.cpp`, the `Task_Restart` calls; `battle_loss.cpp` and
`scena_15_2.cpp` restart at `Boot_Task` the same way): the task's stack is
dropped where it stood, so the `FrameAt` marks around the calls above it are
never taken off, and the next list recorded would begin with them. Section
7 did not list this; `task_yield.h`'s item 2 says a running task's *entry* is
always clear, which is true and does not hold for marks. Nothing of ours runs
between the restart and the new body, and the address of a mark cannot tell a
stale one from a live one when the new body marks a shallower call. So
`Task_Restart` itself zeroes the running task's depth: **one store of ours in
each switch header** (`task_switch_i686.h`: `movb $0, Task_FrameDepth(%edx)`;
`task_switch_x86_64.h`: a `leaq` and the store through `r9`), as
`Task_SetStackBase` already carries the stack watch's test. The depth is a
byte array of ours indexed by the record's offset (0, 0x20, 0x40, 0x60) so
that one instruction reaches it. A `mov`: no flag and no register the
original's instructions read changes. `Task_Create` clears the slot it makes;
`Task_Exit` needs nothing (the record is free until a `Task_Create`).

**(b) An exact load puts the stacks back and not the marks.** The marks are
in no file (the format does not change). After an exact load the restored
stack's `FrameAt` objects pop to depths that are right, over marks that are
this process's from before the load. So the exact load calls
`task_yield::FramesUnknown`: `Task_YieldFrames` records no list for a task
whose marks are unknown, and `FrameBody` - the loop's next pass, where no
frame stands - makes them known again. A take in the rest of the pass an
exact load landed in is "not portable" at a frame-list yield; one frame
later it is as before. A portable load has no such gap: `PlaceTasks` makes
each task again and `ResumeFrames` puts the list back.

Also decided while building, each smaller:

- **The body is a mark.** Section 3b's "the outermost may stand under the
  task body" is checked against a real mark: only `FieldTaskLoop`'s handler
  call pushes `kFrameBody`, and a list is recorded only under it. A marked
  function reached under another task body (`Scena17_EndTask`'s steps, a
  resume entry's rests before the loop) sleeps at no site and does not
  resume into the wrong body. `ResumeFrames` puts the body's mark back before
  the rests run, so 3b's "a second yield inside a rest records the right
  list" holds there. **B2's and Y1's resume entries do not**: a frame-list
  yield reached from the rest of one of sites 9 to 25 is "not portable" until
  the loop's next pass. Left so: one pass, and their rests are the ends of
  mode steps.
- **Locals are copied at the mark**, not pointed at: a loop's counter is the
  value at the call. At most 8 bytes a frame.
- **A caller's error is loud, a place is not.** A mark whose locals are not
  its row's size, or a leaf that is no leaf row, is a Fatal; marks that are no
  path (an unmarked caller between two, a fuzz, more than 16 marks or 16
  bytes) sleep at no site.
- **`FramesCheck` takes the table**, so the self-test runs on a table of its
  own and Y2b's rows change no test.

### 8.3 What a unit that adds frames does

1. A row in `kFrames` for each frame of 1.4 it builds (and the leaf's), with
   the rest function - the same function the caller calls after its call.
2. `{ const bof3::task_yield::FrameAt f(kFrameX, &locals, bytes); call(); }`
   then the rest, at each such call; `Task_YieldFrames(kLeafX, ...)` in place
   of the leaf's sleep, with the leaf's callee as the sleep.
3. Frames 28 and 29 (the waits): B2's rests after each wait, by the site in
   the frame's locals (3b).
4. `tools/task_census.py` `FRAME_FUNCTIONS`: the functions each id's marked
   call can lie in, inlining included.
5. `yield_audit.tsv`'s `site` column for its statements (27).

### 8.4 No behaviour changes

The game's functions call what they called, in the order they called it,
through the same callees: `Scena17_EndTask`'s sleep goes through
`SH_CALL(Task_Sleep)`, now as `Task_YieldAt`'s last argument, evaluated once
a sleep as before; `FieldTaskLoop` calls the same handler. The writes added
are to statics of ours outside the span (`g_frames`, `Task_FrameDepth`,
`g_entries`). The one instruction added to Capcom's `Task_Restart` writes a
byte of ours.

### 8.5 Measured (2026-12-01, the desktop)

The outputs are outside the tree, in `D:\bof3x-runs\y2a` (`gates\`, the
scripts `y2a.sh`, `prep_base.sh`, `hash.py`; launcher copies `L`, `L64`,
`Lbase`). The branch at `6af70e0f`, against `main` `133acb6a` built in the
same worktree.

- **The i686 build**: clean; its two warnings are `main`'s (`ui_imgui.cpp`,
  and `scena_17.cpp`'s unused `W`).
- **`codegen_same.py`** against `main`'s objects: 1,134 objects compared,
  code and data; **1,129 equal, 5 differ** - `task.cpp`, `transition.cpp`,
  `scena_17.cpp`, `snapshot.cpp`, `task_census.cpp`, the five changed. The
  other includers of `task_yield.h` (`title.cpp`, `sound.cpp`) are equal.
  (The base directory needs the build's `CMakeCache.txt` beside its
  `CMakeFiles`: without it the tool does not fold the source root in
  `__FILE__` strings and reports 1,131 objects differing in data.)
- **The exe host's self-test** (`BOF3X_EXEFILE=1 BOF3X_SELFTEST_ONLY=1`, an
  ini-less launcher copy), 32-bit and 64-bit: exit 0, no Fatal, `snapshot:
  self-test passed` - with the new cases: a task at a frame list is portable
  and its list is in the TASKS record; a list with a frame this build does
  not list, and a list of another size, are refused "another build (a task
  at an unknown place)" with the save offered; `FramesSelfTest` (a path
  packs to the bytes it should and checks; six kinds of marks that are no
  path do not pack and write nothing; a list of exactly 16 bytes packs, one
  past does not; ten spoiled lists are each refused; the walk runs each rest
  once, innermost first, with its locals and the frames outside it marked,
  and ends with no mark standing).
- **The hosted shadow suite** (`BOF3X_SHADOW=*`, 32-bit): 922 summary lines,
  **0 with a mismatch**, no Fatal. Among them `task_sched` (20,000 rounds,
  11,340 restarts through `Task_Restart` with the store in it: the records,
  the scheduler's words, the four stacks and every entry's registers equal to
  Capcom's), `scena_sc15` (chapter 17's functions) and `rest_3g`.
- **The 64-bit build** (`cmake --preset x86_64`): builds; no warning from a
  changed file but `scena_17.cpp`'s `W`.
- **The state hash against `main`** (`hash.py`: ours against ours, the exe
  host at 32 bits on the install `D:/bof3x-runs/orig6/home`, `--no-front`,
  `BOF3X_SCALE=2`, `BOF3X_OPT=none`, `BOF3X_LAYERING=0`, the skip list; each
  run started on a quiet machine with no compiler seen, the machine
  hands-off; the branch's code at `6af70e0f`, `main` `133acb6a`), 16:39 to
  17:34, `statehash.py diff`:

  | Route | Ticks | `main` against this branch |
  |---|--:|---|
  | `combat` | 2,561 | **identical** (and `main` against a second run of `main`: identical) |
  | `worldMapAndAreaTransition` | 2,113 | **identical** |
  | `menu_screens` | 1,729 | **identical** |
  | `cutsceneAndNue` | 7,425 | **identical** |
  | `masterAndManillo` | 5,505 | **identical** |
  | `shisuMinigame` | 4,583 | **identical** |
  | `bridgeWalk` | 2,049 | **identical** |
  | `bossAndFlash` | 5,505 | **identical** |

  The eight routes of 3d, through modes 3, 4 and 5 and Y1's sites: no page
  differs on any tick. (`masterAndManillo` showed a page of pointers to our
  `g_lines` on the laptop's Linux build in Y1's measure; on this build it
  does not.)
- **The censuses**: `data_census.py --check` and `--strict`,
  `reloc_census.py --check`, `reloc_bare.py --check`, `width_census.py
  --check`, `tu_census.py --check --strict`, `exe_scan.py --accepted`,
  `yield_audit.py --check`: all ok.

### 8.6 Not checked

- **Site 28 taken.** `myriaFightAndEnding` reaches `Scena17_EndTask` by its
  header; its census and a forced portable take there were not run (a long
  route, the same hands-off window). Until then site 28 is "built, never
  taken": its resume entry is site 1's text with chapter 17's table.
- **No take at site 27 exists**: no frame row. The walker is proved by its
  self-test on a table of its own, not by a load.
- **The Linux build** (the x86-64 switch header's `leaq` under ELF) and
  `linux-build.sh tree` / `census`: CI's and the laptop's.
- **The moved base** (`BOF3X_IMAGEBASE=0xA00000`): not run.
- `tools/quicksave_census.py --build build check` fails on `main` with
  statics that have no rule; this unit adds seven (`Task_FrameDepth`,
  `g_frames` and the self-test's five in `task.cpp`), all outside the span
  and in no file by design.
- `tools/task_census.py`'s frame check has run on no file with a list in it.


## 9. Unit Y2b, the scenes, as built (2026-12-04)

Branch `yield/y2b` off `main` `e0c7c3ed`, on the laptop (the Linux x86-64
ELF). The six scene steps of 1.1 yield through the frame list, and the three
frames above them are marked. **No ledger entry: no behaviour changes**
(9.3). The outputs are outside the tree, in `~/bof3x-runs/y2b/` on the
laptop (they hold game data): `elf_main/`, `elf_y2b/` the two ELFs,
`saves/` the crafts, `census/` the craft runs and the ending's, `qs/` the
takes and their recipes, `sh/` the state-hash runs, `bin/` the scripts.

### 9.1 What was built

| Piece | Where | What |
|---|---|---|
| The ids | `task_yield.h` `FrameId` | a frame row takes 1.4's number; a leaf 100 + its L number (L3 is 103). The ids no unit has built stay free |
| Frame 9 | `field_3.cpp` `Field_FrameScripted`, `FrameScriptedAfterDispatch` | the mode dispatch marked; the rest of the scripted field frame is its rest. Outside: the body (`GameMode4_Run` calls it last) |
| Frame 23 | `field_7.cpp` `Field_ModeDispatch`, `ModeDispatchAfterSlot0` | the chapter's slot 0 marked; `mode_tail()` is its rest. Outside: 24 or 9 |
| Frame 24 | `transition.cpp` `GameMode_Field`, `FieldAfterDispatch` | the event dispatch marked; the field's frame and the request switch (sites 10 and 11 in it, unchanged) are its rest. Outside: the body |
| Leaves L3-L8 | `scena_10_3.cpp`, `scena_13_2.cpp`, `scena_14_2.cpp`, `scena_17.cpp` | each step's `SH_CALL(Task_Sleep)(1)` is `Task_YieldFrames(leaf, nullptr, 0, 1, SH_CALL(Task_Sleep))`, and the step's work after it a function `...AfterSleep`, called by the step and by the walk. Outside: 23. Between a step and frame 23 every call is a tail dispatch (the chapter's `_Frame` and `_Run`, 1.2): no rest, no mark |
| The table's test | `task.cpp` `FramesTableSelfTest`, in `FramesSelfTest` | `kFrames` itself: ids unique, each outside a row or the body and no leaf, and every chain a leaf can stand in, followed up its rows to the body, packs from marks and checks (12 chains today: six leaves under 23 under 24 or 9) |
| The census | `tools/task_census.py` `FRAME_FUNCTIONS` | each id's function, and its rest's name |
| The audit | `tools/yield_audit.py`, `analysis/yield_audit.tsv` | the scanner counts `Task_YieldFrames`; the six rows carry site 27 |
| The crafts | `tools/chapter_jump.py` `y2b3`..`y2b7` | L3 to L7 at their steps (9.4) |

**The numbering of 1.4's row "6-9".** Section 5 gives Y2b frame 9 and Y2c
frames 3 to 8 ("the objects' and extra frames' edges"). That reads 9 as
`Field_FrameScripted` after `mode_dispatch()` and 6 to 8 as its three edges
after `extra_frame()`, `members()` and `objects()`, which is what Y2b built.
The ids are permanent from this unit on.

**Not built, as section 6 answered.** Frames 26 to 28 (`Menu_Frame` and
mode 3): `Menu_Frame`, `GameMode3_Leave` and the menu's waits do not mark
their calls, so a scene step reached under the menu records marks that are
no path (frame 23 with the body directly outside) and sleeps at no site,
"not portable" as before. B2's rests after the menu waits are not needed
until those frames are. `Scenario_Start`'s call of the chapter's frame is not
marked either: under a marked caller it gives 23 inside 23, which no row
allows.

### 9.2 What sections 3 to 8 did not have

- **`Task_YieldAt` is inlined into `Task_YieldFrames`** on the Linux build
  (they share `task.cpp`): a leaf's chain begins at `Task_YieldFrames+0x1b8`,
  the sleep's return, with no `Task_YieldAt` word. Y2a's census expected
  `Task_YieldAt` called by `Task_YieldFrames` and so named no site for the
  first real list ("site 27, the chain names no site"). `chain_site` now
  takes a chain that begins in `Task_YieldFrames` as site 27. Y2a's census
  had never read a file with a list in it (8.6).
- **A stale word between the leaf and its yield.** The chains read
  `Task_YieldFrames < Boot_Task+0x1f7 < Scena13_Run1` or `Task_YieldFrames <
  Scena10_Run4 < Boot_Task+0x1f7`: an old return address left in a frame, as
  Y1 met (`state-by-name-sites.md` 16). The frame check looks for each
  frame's function in order and steps over it.
- **The data census keys by function.** The request switch moved from
  `GameMode_Field` into `FieldAfterDispatch`, so 16 rows of
  `analysis/typed_left.tsv` were stale keys for `data_census.py --strict`.
  The rows are renamed by hand, each reason kept (regeneration would have
  guessed new reasons for two of them); `typed_left.py --check` agrees.

### 9.3 No behaviour changes

Each changed function calls what it called, in the order it called it,
through the same callees: the mark is a static of ours around the call, and
the rest is the same text moved into a function the original calls next.
Each leaf's sleep is the same `SH_CALL(Task_Sleep)`, called once with 1 by
`Task_YieldFrames` (directly, or through `Task_YieldAt`). The writes added
are to `g_frames`, `Task_FrameDepth` and `g_entries`, outside the span. A
take that stands at one of the six steps under mode 2 or 4 is portable now;
before this unit it was "not portable".

### 9.4 Measured (2026-12-04, the laptop)

The branch's ELF and `main`'s (`e0c7c3ed`), built in the same worktree.

- **The build** (`cmake --build build-linux-x86_64 -j 2`, incremental on
  `main`'s): clean; the warnings are the files' own (`field_3.cpp`'s unused
  `kExtra` and `kMemberBytes`, `scena_17.cpp`'s `W`, `title.cpp`'s
  `kDialogueGlyphs`).
- **The self-test** (`BOF3X_SELFTEST_ONLY=1`): exit 0, 10,428 log lines,
  `snapshot: self-test passed`, the table's test among it.
- **The crafts reach their leaves.** `tools/chapter_jump.py make
  y2b3..y2b7` (donors `identify` for chapter 10, `adult_ryu` for 13 and 14),
  each loaded from the title by the same inputs and left to run 1,427 recipe
  frames with `BOF3X_TASKCENSUS`; `task_census.py --sites`: **0
  disagreements** in each, every frame flat with every live task carrying its
  site. Task 0 stands at site 27 for one frame in mode 2, with the list the
  leaf under 23 under 24:

  | Craft | Leaf | `Frame_Counter` | List (16 bytes) | Chain |
  |---|---|--:|---|---|
  | `y2b3` | L3 `Scena10_Run4` step 0x15 | 292 | `03 67 17 18` | `Task_YieldFrames+0x1b8 < Scena10_Run4+0x1a2` |
  | `y2b4` | L4 `Scena13_Run1` step 2 | 276 | `03 68 17 18` | `... < Scena13_Run1+0x1b0` |
  | `y2b5` | L5 `Scena13_Run4` step 0x1C | 276 | `03 69 17 18` | `... < Scena13_Run4+0x278` |
  | `y2b6` | L6 `Scena14_Run3` step 9 | 276 | `03 6A 17 18` | `... < Scena14_Run3+0x6e9` |
  | `y2b7` | L7 `Scena14_Run7` step 0x15 | 276 | `03 6B 17 18` | `... < Scena14_Run7+0x770` |

- **Portable loads, forced** (Y1's form, `state-by-name-sites.md` 16:
  `quicksave_check.py make` at the recipe frame before the leaf's, a live run
  that takes F6 there, then a fresh process in that run's folder with
  `--run-game none` and `BOF3X_QSPORTABLE=1` that loads it at frame 0 and
  plays on; `quicksave_check.py cross`; `orig6`'s conditions, `--direct`,
  en-US). Each take's TASKS record holds task 0 at site 27 with its list and
  tasks 1 to 3 free; each load logged `restored PORTABLE ... tasks 0 site 27`:

  | Take | Cross |
  |---|---|
  | L3 at `Frame_Counter` 292 | **equal, 1,073 ticks** |
  | L4 at 276 | **equal, 1,089 ticks** |
  | L5 at 276 | **equal, 1,089 ticks** |
  | L6 at 276 | **equal, 1,144 ticks** |
  | L7 at 276 | **equal, 1,151 ticks** |

  Each loaded run enters `ResumeFrames`, runs the leaf's rest, frame 23's
  and frame 24's, ends the pass and goes on - the request 6, mode 7 and the
  area change after it - tick for tick with the live run.
- **The ending does not reach L8.** `tools/recipes/myriaFightAndEnding.txt`
  at `--speed 8` (52,364 recipe frames, 4 minutes) with `BOF3X_TASKCENSUS`,
  four times: on this branch under `orig6`'s settings, `--direct` with no
  settings, through a launcher copy with the owner's `bof3x.ini` (preset
  `psp`), and on `main`'s ELF under `orig6`'s. All four play the same songs
  (`DIV-0087` lines: ... 157, 166, then the title's 141): a battle and then the
  title, with no frame at site 27 or 28. The route loses a fight on today's
  builds and does not play the ending; it is not this unit's change (`main`
  does the same). **L8 and site 28 stay "built, never taken".** Chapter 17
  cannot be crafted at part 3 instead: `Scena17_EnterArea` sets the part to 1
  on every area entry, so a load always begins at the intro.
  **2026-12-05:** the fight parted from the recording in round three (Myria's
  action near recipe frame 26,590 took about 100 frames longer, and round
  four's presses fell in the wrong menus; the main checkout's build of
  2026-11-27, a frame every 12). The owner recorded the ending again as
  `tools/recipes/goodEnding.txt` (37,203 recipe frames) and the other answer
  as `badEnding.txt`; `myriaFightAndEnding.txt` is retired. `goodEnding`
  wants 1x: the staff roll waits on its music, so at `--speed 8` it ends
  "done" on "Presented by" with the presses at the *Fin* and the clear save
  missed (the owner, 2026-12-05; the 8x replay here showed just that). Two
  1x replays here (the builds of 2026-11-27 and 2026-11-30, no ini, MP3
  music) both crashed in the fight at recipe frame 15,137 - `Task_Sleep`
  returning into samples written across `Task_StackTop`; not traced - so
  the *Fin* and the save are the owner's recording's word, not replayed
  here. The takes at L8 and site 28 want `goodEnding` at 1x: taken on the laptop,
  section 11.
- **The census's own disagreements on that route** (`main` and this branch
  alike, 4,118 counts): after the lost fight the title runs, and task 0's
  chain holds a stale `TitleTask_Run+0x88` word above `FieldTaskLoop`
  (2,043 frames named site 2 against the carried 1; 16 frames at site 9).
  The census's naming, not a place: a finding for the census, left open.
- **The state hash against `main`** (Y1's form, `state-by-name-sites.md`
  16: headless, `--direct`, en-US, `orig6`'s conditions, the skip list, the
  census probe on; one run of each ELF a route, one game at a time,
  `statehash.py diff`), 3d's eight routes:

  | Route | Ticks | `main` against this branch |
  |---|--:|---|
  | `combat` | 2,602 | **identical** |
  | `worldMapAndAreaTransition` | 2,113 | **identical** |
  | `menu_screens` | 1,729 | **identical** |
  | `cutsceneAndNue` | 7,410 | **identical** |
  | `masterAndManillo` | 5,505 | one page, `0x7E1000`, from tick 715 on: Y1's class, **our `g_lines` moved one page** by the build (`nm`: `0x11526260` in `main`'s ELF, `0x11527260` in this one; the dump was not read again) |
  | `shisuMinigame` | 4,583 | two pages at tick 3,590 alone (`0x7DE000`, `0x803000`): **Y1's music-thread tick**, the same pages |
  | `bridgeWalk` | 2,074 | **identical** |
  | `bossAndFlash` | 5,505 | **identical** |

  No other page differs on any tick. (`shisuMinigame` ends in exit code 1 on
  both ELFs: the recipe's own `quit` step.)
- **The census on the eight routes** (this branch): **0 disagreements**,
  31,380 frames, every live task carrying its site. No route reaches a scene
  step: site 27 on no frame, as the audit said (audit 4).
- **The source censuses**: `data_census.py --check` and `--strict`,
  `typed_left.py --check`, `reloc_census.py --check`, `reloc_bare.py
  --check`, `tu_census.py --check --strict`, `os_census.py --check`,
  `width_census.py --check`, `retire_shells.py --check --strict`,
  `yield_audit.py --check`: all ok.

### 9.5 Not checked

- **The hosted shadow suite, the i686 build and `codegen_same.py`**: the
  desktop's (no i686 toolchain here). By the source the recorded calls are
  the same, in the same order, through the same callees (9.3); a reading,
  not a run. The Windows builds: CI's.
- **Frame 9 in a take**: no run here reached a leaf in mode 4 (`GameMode4_Run`
  under `Field_FrameScripted`); it is in the table's test's chains and in no
  take.
- **L8 (`Scena17_Outro00`) and site 28**: built, never taken (9.4). L8's
  rest is three lines of the step it is cut from, and every frame above it
  (23, 24, 9) is the same as L3 to L7's. A route that plays the ending today
  would take both.
- The menu's chains (frames 26 to 28) are not built (9.1): a scene step
  under `Menu_Frame` is not portable, by the owner's answer 3.
- The based ELF and the moved base (`BOF3X_IMAGEBASE`): not run with these
  takes. Loads across builds (B3's matrix): not run.
- `linux_tree.py --check`, `fnptr_census.py --check`: CI's.

## 10. Unit Y2c, the objects, as built (2026-12-05)

Branch `yield/y2c` off `main` `d25140cc` (stage D merged, PR #320), on the
laptop (the Linux x86-64 ELF, the based image). The Flier's gift, leaf L2,
yields through the frame list, and the frames above it are marked: the
object's trigger and idle step, the two object loops, the two field frames'
three edges, the battle steps' frame, the field mode's frame, the field
wait's and the shop's. **No ledger entry: no behaviour changes** (10.3). The
outputs are outside the tree, in `~/bof3x-runs/y2c/` on the laptop (they hold
game data): `elf_main/`, `elf_y2c/` the two ELFs, `census/` the census runs,
`qs/` the takes and their recipes, `sh/` the state-hash runs, `bin/` the
scripts.

### 10.1 What was built

| Piece | Where | What |
|---|---|---|
| Leaf L2 | `scena_03.cpp` `Scena03_GiveFlier`, `Scena03GiveFlierAfterSleep` | the stream's wait: its sleep is `Task_YieldFrames(kLeafScena03GiveFlier, nullptr, 0, 1, SH_CALL(Task_Sleep))`, and the loop from its test, then `Sound_ResumeAll`, is the rest - the same function the gift calls after the stream starts. Outside: 13 |
| Frame 13 | `field_7.cpp` `Field_ObjectTrigger`, `ObjectTriggerAfterHook` | the chapter's slot 1 marked with the object as a byte; the rest is `+0x86 = 0xFF`. Outside: 12 |
| Frame 12 | `field_3.cpp` `Field_ObjectIdle`, `ObjectIdleAfterTrigger` | the trigger marked with the object as a byte; the rest (the request read afresh, the shop, the facing) is `ObjectIdleRest`. Outside: 10, 11 |
| Frames 10, 11 | `field_3.cpp` `Field_ObjectsFrame`; `event_cond.cpp` `Party_ExtraFrame` | each loop is a function from a counter (`ObjectsFrom`, `ExtraFrom`); `idle(object)` marked with the counter `n`. Frame 10's rest is that object's turn after its handler (`ObjectAfterHandler`) and the loop on from the next object; frame 11's the loop on. Outside: 10 under 5, 8, 15; 11 under 3, 6 |
| Frames 3-5, 6-8 | `field_3.cpp` `Field_Frame`, `Field_FrameScripted` | `extra_frame()`, `members()`, `objects()` marked, in that order; each rest is the frame from the next call on (`FieldFrameAfterExtra` .. `FieldFrameAfterObjects`, `ScriptedAfterExtra` .. `ScriptedAfterObjects`). Outside: 3-5 under the body, 25, 29, 30; 6-8 under the body |
| Frame 15 | `transition.cpp` `BattleFrames`, `BattleFramesAfterObjects` | `Field_ObjectsFrame` marked; the loading frame is the rest. Outside: 16-22 |
| Frames 16-22 | `transition.cpp`, the seven `GameMode5_*` steps | each step's `BattleFrames` call marked (`BattleFramesAt`) with the byte it keeps across it - `turned`, `placed`, `done`, `back` - and the step after it is the rest (`Mode5...AfterFrames`). Outside: the body |
| Frame 25 | `transition.cpp` `FieldAfterDispatch`, `FieldAfterFrame` | Y2b's rest of frame 24 marks its `field_frame()`; the request switch is the rest. Outside: the body |
| Frame 29 | `transition.cpp` `FieldWaitPass`, `FieldWaitAfterFrame`, `FieldWaitEnd` | the wait's field frame marked with the site and `run` when the caller named a field wait's site (9..12); the rest is the pass's test, the loop on, then the caller's step after the wait by the site: B2's rests, now one function (`FieldWaitEnd`) that sites 9..12's resume entries call too. Outside: the body |
| Frame 30 | `transition.cpp` `Shop_Open`, `ShopOpenAfterFrame` | the second `field_frame()` marked; `Game_Step + 1` is the rest. Outside: the body |
| The object as a byte | `field_3.cpp` `ObjectTag`, `ObjectOfTag` | 0..29 for a `Sprite_Objects` record, `0x80` + 0..3 for a `Sprite_ObjectsExtra` one. A record that is neither (frame 14's passage record, unit Y2d) has no tag, and the caller marks nothing, so a yield under it is no path. A rest that reads a tag no object has is a Fatal |
| The census | `tools/task_census.py` `FRAME_FUNCTIONS`, `FRAMES_WALK` | each id's functions, inlining included; a frame the walk put back (a leaf whose rest yields again: L2's wait is several frames long) may stand at the walk's word |
| The audit | `analysis/yield_audit.tsv` | the gift's row is `Scena03GiveFlierAfterSleep`'s, site 27 |

**The numbering.** Section 1.4's row "3-5" is read as Y2b read "6-9":
`Field_Frame` after `extra_frame()` (3), `members()` (4), `objects()` (5), its
call order. Section 1.4's deepest chain ("L2, 13, 12, 10, 4, 29") and 3e
("frame 4 ... after `objects()`") name the objects' edge 4; in the ids as
built it is 5. The ids are permanent from this unit on.

**Frames 4 and 7** (the members' edges) are built, with no frame inside them
yet: unit Y2d's frame 1 (`Field_MembersFrame`) goes there. Until then no
chain uses them.

### 10.2 What sections 3 to 9 did not have

- **The loops are cut by a counter, not by a copy.** Section 1.4 gives frame
  10 and 11 one byte, the counter. The rest needs the object as well, which
  follows from the counter (`Sprite_Objects + (30 - n) * 0xA4`); the loop
  after the cut is the same function from `n - 1`, so the original's loop and
  the resume's are one text.
- **The object byte has no tag for frame 14's record** (1.4 proposed three
  tags). A record on `Field_PassageTrigger`'s stack dies with that frame, so
  a tag for it would need Y2d's frame 14 to make a scratch record on resume.
  Y2c leaves it out: under a passage trigger, frames 12 and 13 mark nothing.
- **B2's field-wait rests are one function.** Section 3b asks for B2's rest
  after each wait to be callable by the site in frame 29's locals. Sites
  9..12's resume entries call `FieldWaitEnd(site)` too, the same functions in
  the same order as before.
- **Frame 13 marks only the chapter's slot 1**, not
  `Field_ObjectTriggerByKind` (the object's `+0x89` bit 6): no Y2 leaf is
  under it.

### 10.3 No behaviour changes

Each changed function calls what it called, in the order it called it,
through the same callees: the mark is a static of ours around the call, and
the rest is the same text moved into a function the original calls next.
The two loops run the same objects in the same order; the counter and the
object pointer step together as before. The gift's sleep is the same
`SH_CALL(Task_Sleep)`, called once with 1 by `Task_YieldFrames`. The writes
added are to `g_frames`, `Task_FrameDepth` and `g_entries`, outside the span.
A take that stands in the gift's stream wait under a marked chain is portable
now; before this unit it was "not portable".

### 10.4 Measured (2026-12-05, the laptop)

The branch's ELF and `main`'s (`d25140cc`), built in the main checkout,
incremental. The scripts are in `~/bof3x-runs/y2c/bin/` (`census.sh`,
`qs.sh` the take and its portable load, `qsx.sh` the same take loaded exact,
`sh.sh` a state-hash run, `batch.sh` the final gates).

- **The build** (`cmake --build build-linux-x86_64 -j 2`): clean; its
  warnings are the files' own (`field_3.cpp`'s `kMemberBytes`,
  `event_cond.cpp`'s four, `scena_17.cpp`'s `W`, `title.cpp`'s
  `kDialogueGlyphs`). The new code adds none; `field_3.cpp`'s `kExtra` is used
  now.
- **The self-test** (`BOF3X_SELFTEST_ONLY=1`): exit 0, 10,479 log lines,
  `snapshot: self-test passed`, the table's test among it (29 chains now: Y2b's
  12 and L2's 17).
- **The census reaches the leaf.** `genmelFlier.txt` with
  `--env BOF3X_TEXT_SPEED=1` and `BOF3X_TASKCENSUS`, `task_census.py --sites`:
  **0 disagreements** over 11,040 frames, every live task carrying its site.
  Task 0 stands at site 27 for **224 frames** (Frame_Counter 10,359 to 10,582,
  the Flier's jingle) with one list:

  | List (16 bytes) | Frames, innermost first | Chain (our functions, innermost first) |
  |---|---|---|
  | `05 66 0D 0E 0C 0E 0A 10 08` | L2; 13, object 14; 12, object 14; 10, counter 16 (object 30 - 16 = 14); 8 | `Task_YieldFrames+0x1d9 < Scena03GiveFlierAfterSleep < Scena03_GiveFlier < Scena03_ObjectHook < Field_ObjectTrigger < Field_ObjectIdle < ObjectsFrom < Field_ObjectsFrame < ScriptedAfterExtra < Field_FrameScripted < FieldTaskLoop` |

  The chain is mode 4's (`GameMode4_Run` calls `Field_FrameScripted` last),
  though the census's mode column reads 2: `GameMode4_Run` sets `Game_Mode`
  to 2 before that call once the message is done. So this take proves frames
  8, 10, 12, 13 and L2; the mode-2 chain (frames 3-5, 25) and frames 6, 7,
  11, 15-22, 29, 30 are in the table's test and in no take.
- **The census reads the based ELF.** The census's reader named every
  address of a PIE build wrongly (`data_start+0x5555...`): it took `nm`'s
  addresses as the run's, which holds for the fixed-address narrow build that
  Y2b's census read and not for the based one. It now subtracts the file's
  `#module` base when the ELF is PIE. This is the first census read on a based
  ELF.
- **Takes, loaded portable and exact.** `quicksave_check.py make` on
  `genmelFlier.txt` at recipe frames 10,358 and 10,449 (F6 in place of the
  frame; the takes stand at Frame_Counter 10,359, the wait's first frame, and
  10,450). Each take's TASKS record holds task 0 at site 27 with the list
  above and tasks 1 to 3 free. Each was loaded in a fresh process at frame 0,
  once with `BOF3X_QSPORTABLE=1` (`restored PORTABLE ... tasks 0 site 27`) and
  once exact, and played on to the recipe's end. Run twice, on the ELF before
  and after the last edit (`ObjectTag`'s pointer compare, 10.5):

  | Take | Each load against the live run | Portable against exact |
  |---|---|---|
  | 10,359, first ELF | both equal for 121 ticks, then differ | **identical, 671 ticks** |
  | 10,450, first ELF | both equal for 71 ticks, then differ | **identical, 577 ticks** |
  | 10,359, final ELF | both equal for 121 ticks, then differ | **identical, 671 ticks** |
  | 10,450, final ELF | portable equal for 71 ticks, exact for 72 | equal for 71 ticks; from 72 on the exact load's wait ended a frame later |

  Each portable load enters `ResumeFrames`, runs L2's rest (the wait goes on),
  and when the stream ends walks out through frames 13, 12, 10 and 8; the
  exact load runs the same code from the restored stack. Where both loads'
  waits end on the same frame they are identical through the walk and the
  rest of the route.
- **Why no load matches the live run past the jingle: the wait's length is
  not reproducible.** Two plain runs of `genmelFlier.txt` on this ELF, no take
  and no load, differ from tick 10,584 on: the frame the wait ends. The
  jingle is a kind-0 stream on the music ring (DIV-0177); `Sound_StreamDone`
  answers from the stream's own playback, a frame apart between runs (the
  skip list's `Music_Finished` row names the same timing). The live run's own
  in-process exact restore differs from its first pass at the wait's end too
  (Frame_Counter 10,583 and 10,575). And a restore does not carry the jingle's
  position (`SOUND restored: ... voice stream none, music stream at sample 0`):
  after a load the wait is shorter than the take's remaining jingle, by
  where the loads part from the live run (121 frames from 10,359, 71 from
  10,450, against 224 and 133). Neither is this
  unit's: the stream code is unchanged, and the exact load shows both. A
  finding for the SOUND participant, left open (10.5).
- **The state hash against `main`** (Y2b's form, 9.4: headless, `--direct`,
  en-US, `orig6`'s conditions, the skip list, the census probe on; one run of
  each ELF a route, one game at a time on a quiet machine, `statehash.py
  diff`), 3d's eight routes:

  | Route | Ticks | `main` against this branch |
  |---|--:|---|
  | `combat` | 2,602 | **identical** |
  | `worldMapAndAreaTransition` | 2,113 | **identical** |
  | `menu_screens` | 1,729 | **identical** |
  | `cutsceneAndNue` | 7,410 | **identical** |
  | `masterAndManillo` | 5,505 | **identical** |
  | `shisuMinigame` | 4,583 | **identical** |
  | `bridgeWalk` | 2,074 | **identical** |
  | `bossAndFlash` | 5,505 | **identical** |

  No page differs on any tick; Y1's two classes (9.4: `g_lines` moved a page,
  the music-thread tick) did not show this time. (`shisuMinigame` ends in
  exit code 1 on both ELFs: the recipe's own `quit` step.)
- **The source censuses**: `data_census.py --check` and `--strict`,
  `reloc_census.py --check`, `reloc_bare.py --check`, `tu_census.py --check
  --strict`, `os_census.py --check`, `width_census.py --check`,
  `retire_shells.py --check --strict`, `yield_audit.py --check`: all ok.
  `typed_left.py --check` reports "0 new sites, 3 keys gone" here, and the same
  on a clean checkout of `main`: the three `exe_host_posix.cpp` rows of the
  desktop's (Windows) generation, which this machine does not count. The
  rows that moved with the code (39: `FieldAfterFrame`, the mode-5 rests,
  `ObjectsFrom`, `ObjectIdleRest`) were renamed with their reasons kept, as
  Y2b's were; nothing else in the file changed.

### 10.5 Not checked

- **The hosted shadow suite, the i686 build and `codegen_same.py`**: the
  desktop's. By the source the recorded calls are the same, in the same order,
  through the same callees (10.3); a reading, not a run. The Windows builds:
  CI's.
- **Frames in no take**: 3-7, 11, 15-22, 25, 29, 30. They are in the table's
  test's chains. A take under `GameMode_Field` (mode 2: frames 5, 25) needs a
  touch whose trigger yields while the field runs unscripted; the gift runs
  after its message, in mode 4.
- **A take proved tick for tick against the live run past the jingle**: not
  possible on this route (10.4). Making the jingle's position part of the
  SOUND record, and its end a function of frames rather than of playback,
  would make it so; that is a behaviour of the sound path, for its own unit
  and ledger entry if wanted.
- **`ObjectTag`** compared narrowed addresses in the first ELF and compares
  pointers in the final one (`width_census.py --check` flagged the narrowing);
  the second set of takes is on the final ELF.
- The moved base (`BOF3X_IMAGEBASE`); loads across builds (B3's matrix).
- `linux_tree.py --check`, `fnptr_census.py --check`: CI's.

## 11. Y2b-r, what Y2b owed, as taken (2026-12-05)

Takes only, on the laptop (the Linux based ELF of `main` `922cba72`'s code,
Y2c's): **L8 and site 28 are taken and load portable; frame 9 is in no take.**
No code changes; one census fix (11.3). The outputs are outside the tree, in
`~/bof3x-runs/y2br/` (the takes) and `~/bof3x-runs/ch_scan1205/` (the
chapter scan); they hold game data.

### 11.1 The route

`myriaFightAndEnding.txt` lost Myria's fight on every build since at least
2026-11-23's release (9.4): a rand difference gave Myria a longer move,
likely after the animation fixes (the owner). The owner re-recorded it as
`goodEnding.txt` and `badEnding.txt` from the save `preMyriaFight` (PR #328).
**`goodEnding.txt` must play at 1x**: the staff roll waits on its music, so
at `--speed 8` it lasts eight times the frames and the presses meant for the
Fin land during it. Played at 8x it reached chapter 17 and the roll and then
the title with no frame at site 27 or 28; at 1x (`--minutes 40`: 22 minutes),
census and music log on, 0 disagreements (with 11.3):

| Frame_Counter | |
|--:|---|
| 7,008 | the fight (track 157); won at 17,980 (the field's 095) |
| ~22,700 | chapter 17 (`SCENA17.DAT`); track 150 at 22,825; the roll's stream at 25,179 |
| 33,272 | **L8**: task 0 at site 27, one frame, list `03 6C 17 18` (L8 under 23 under 24, mode 2), as track 160 starts |
| 36,771..37,070 | **site 28**: `Scena17_EndTask`, 300 frames |
| 37,071 | `Boot_Task` restarted; the title at 37,072 |

**L8's frame moves between runs**: 33,272, an earlier frame, then 33,275 in
three 1x runs, since the roll's end is its stream's (10.4's class). Site 28
fell on 36,771..37,070 in each. `badEnding.txt` (3,704 frames) restarts task
0 at `Boot_Task` after the choice (the census sees it, 0 disagreements); no
frame list on that path.

### 11.2 The takes

- **Site 28.** `quicksave_check.py make` at recipe frame 36,800 (the take at
  Frame_Counter 36,801; task 0 at site 28, no locals); loaded in a fresh
  process portable (`tasks 0 site 28`) and exact: **each equal to the live
  run tick for tick, 340 ticks**, through `Scena17_EndTask`'s steps, the
  `Boot_Task` restart and the title; portable against exact identical, 385
  ticks.
- **L8.** One F6 at 33,271 missed (that run's L8 came earlier; the take
  stood at site 1, and loaded portable it was identical to an exact load for
  3,905 ticks through L8's frame, site 28 and the title). F6 on nine frames in
  a row (33,265..33,273, the rotation keeping each) missed again (L8 at
  33,275). So the last of those takes was loaded and F6 pressed on each of
  the 16 frames after the load, with the census on: L8 at 33,275, and that
  take (`BISLPS1E.DAT`) holds task 0 at site 27 with `03 6C 17 18`. Loaded
  in a fresh process portable (`restored PORTABLE ... tasks 0 site 27, 2
  site 4`) and exact, each played to the recipe's end: **portable against
  exact identical, 3,905 ticks**, and **each equal to the run it was taken in
  at every Frame_Counter from 33,275 on but one page**, `0x6BC000`
  (`Overlay_Text`: that run's "Quicksave OK" against "Quickload"). The
  portable run's census shows its first frame with tasks 0 and 2 at their
  resume entries (`ResumeFrames`, `ResumeFadeSub`), not yet run: two
  "disagreements" a portable load always has.

So L8's rest (three lines of the step), frame 23's and frame 24's are proved
by a load, as L3 to L7's were (9.4), and site 28's resume entry is.

### 11.3 The census and Y2c's inlining

Y2c's build inlines site 12's whole wait (`Field_WaitTransition`, its loop
and `WaitSleep`) into `MenuCloseAfterSleep`: its chain is `Task_YieldAt <
MenuCloseAfterSleep`, with no wait function, so the census named no site
there ("site 12, the chain names no site": 4 frames on Y2c's
`worldMapAndAreaTransition`, none on `main` `d25140cc`'s; the state hash was
identical, 10.4). `task_census.py` `WAIT_INLINED` names the site for a
caller that holds a whole wait and no other `Task_YieldAt`. With it Y2c's
`worldMapAndAreaTransition` has `main`'s 4 (the transition task's fades under
`Transition_Kind11`, below), `goodEnding` and `desertToManmo` 0.

### 11.4 Frame 9: searched, not found

Frame 9 needs a scene step's sleep (L3 to L8) reached in mode 4, under
`Field_FrameScripted`'s mode dispatch: a list ending `.. 17 09`. Every list
seen so far ends `.. 17 18` (mode 2): Y2b's crafts, L8 above. L2 is under
`Field_FrameScripted` in mode 4, but through its objects' edge (frame 8).

The recipes of the chapters with leaves (10: L3; 13: L4, L5; 14: L6, L7;
17: L8) were played at 1x with the census (`ch_scan1205/scan.sh`), 19
recipes: `garrBlocks`, `shipPartsMenu`, `ropeMiniGame`, `geist`,
`gaistFullRoute` (chapter 10); `adultFight`, `camera_rotate`, `cs_192`,
`desertSummary`, `desertToManmo`, `dragonTransform`, `dragonTransform_ab`,
`field_f9`, `field_menu`, `field_padreset`, `field_view`, `menu_screens`,
`menu_titles` (14); `ending17` (17). Chapter 13's one save (`dragnier13`)
has no recipe. **No run stands at site 27**: none reaches a scene step's
sleep in either mode. Frame 9 stays built and never taken.

The same scan checked the recipes for drift like the Myria fight's: each
ends `done`, or exits through the owner's F9 quit (`ropeMiniGame`,
`desertSummary`); each battle ends in the fanfare (track 165) and the field;
each title is the owner's F9 restart or `field_padreset`'s reset; no `FATAL`
or `CRASH`. The census's remaining disagreements are on `main` too: task 2's
fade (site 4) called by `Transition_Kind11` (15 frames in `ropeMiniGame` and
`masterAndManillo`, 4 in `worldMapAndAreaTransition`), a naming gap.

### 11.5 Not checked

- Frame 9 in a take (11.4).
- The desktop: nothing to run (no code change; the census is a reader).
- `input_run.py` reports a recipe that ends in `quit` as "game exited", rc
  1; `hardening-1123.md` recorded "recipe done", rc 0, for the same recipes.
  Not looked into.
- The 1x crash at recipe frame 15,137 (9.4's note: the desktop's replays,
  samples written across `Task_StackTop`; an audio overrun by the owner's
  reading, another session's work). The laptop's five 1x runs of
  `goodEnding` (the Linux based ELF, headless, SDL's dummy audio) passed that
  frame; the dummy device does not show it.
## 12. Unit Y2d, the leader, as built (2026-12-05)

Branch `yield/y2d` off `main` `a0b8edbb` (Y2c merged, PR #327; the ending
recipes, PR #328), on the laptop (the Linux x86-64 ELF, the based image).
Section 11 (Y2b-r's takes) is on the round's branch `x87/round` (PR #324),
not on `main` yet. The fishing panel's stage 8, leaf L1, yields through the
frame list, and the frames above it are marked: the members' frame's leader
call and mode 8's two calls of the field frame that hold it. **No ledger
entry: no behaviour changes** (12.3). The outputs are outside the tree, in
`~/bof3x-runs/y2d/` on the laptop (they hold game data): `elf_y2d/` this
branch's ELF, `elf_main` a link to Y2c's (the same `src/` as `main`
`a0b8edbb`), `census/` the census runs, `qs/` the takes and their recipes,
`sh/` the state-hash runs, `bin/` the scripts.

### 12.1 What was built

| Piece | Where | What |
|---|---|---|
| Leaf L1 | `fishing_panel.cpp` `FishingPanel_S8Leave`, `FishingS8LeaveAfterSleep` | the step's sleep is `Task_YieldFrames(kLeafFishingS8Leave, nullptr, 0, 1, SH_CALL(Task_Sleep))`; the camera, the view, the effects, `Transition_Start(3)`, the animation and `+3 = 1` are the rest. Outside: 1 |
| Frame 1 | `field_3.cpp` `Field_MembersFrame`, `MembersFrameAfterLeader` | the leader's call marked; the rest is members 2 and 3, their flags and the count read again as before. Outside: 4, 7, 31 |
| Frame 31 | `fishing_panel.cpp` `GameMode8_Frame`, `Mode8FrameAfterMembers` | the members' call marked; the rest is the frame from the panel on. Outside: the body (mode 8's step 1), 32 |
| Frame 32 | `transition.cpp` `GameMode8_Enter`, `Mode8EnterAfterFrame` | mode 8's step 0 calls `GameMode8_Frame` once with work after it (the flags, `Game_Step`); marked, so that a yield under it is not read as one under step 1. The rest is that work. Outside: the body |
| The census | `tools/task_census.py` `FRAME_FUNCTIONS` | the four ids' functions; `--callers` prints its offsets rebased on a PIE ELF (the names were right, the offsets were the run's addresses) |
| The audit | `analysis/yield_audit.tsv` | the stage-8 row is site 27, at the line of its `Task_YieldFrames` |

**The ids.** Section 1.4 numbers the frames 1 to 30; mode 8's two callers
are 1.3's and take 31 and 32. The leaf is 101 (100 + L1).

**Frames 2 and 14 are not built.** Section 5 gives Y2d frames 1, 2 and 14:

- **Frame 2** (`Field_PartyFirstFrame` after `leader_frame()`) has one
  caller, `Area_Enter`, which keeps 10 bytes across it (1.3): no list holds
  it, so the frame would have no outside to stand under.
- **Frame 14** (`Field_PassageTrigger` after `Field_ObjectTrigger`) has no
  leaf under it that a route reaches, and its object would need a tag for
  the passage record on its stack (10.2).
- **Neither is a wrong resume.** A yield under `Field_PartyFirstFrame` has no
  frame 1 directly outside its leaf, and one under `Field_PassageTrigger`
  has no frame 13 (a passage record has no tag, so frame 13 marks nothing).
  Each is no path and sleeps at no site, as before this unit.

**The members' other callers** (`Mode11_FieldFrame`, `Party_PlacesByList`,
`Area_Enter`; 1.3) are not marked. A yield under one has frame 1 under the
body or under a frame its row does not list, so it is no path. The
owner's answer 4 (section 6) keeps them so until a route reaches one.

### 12.2 What sections 3 to 11 did not have

- **Mode 8 needs two frames, not one.** Section 1.3 lists `GameMode8_Frame` as
  a caller of `Field_MembersFrame`. Its own callers are mode 8's step 1 (from
  the body, last) and step 0, `GameMode8_Enter`, which has work after its
  call. With step 0 unmarked, a yield under it would pack as one under step 1
  and its resume would skip step 0's rest. Frame 32 marks it.
- **The leader's state dispatch, the panel's stage and step dispatches are
  all last calls** (`Field_LeaderFrame` `field_4.cpp`,
  `FishingPanel_Run`, `FishingPanel_S8`, `Run`), as 1.2 read; the census's
  chain shows none of them (12.4).

### 12.3 No behaviour changes

Each changed function calls what it called, in the order it called it,
through the same callees: the mark is a static of ours around the call, and
the rest is the same text moved into a function the original calls next.
`Field_MembersFrame`'s flags are read through one helper where a lambda read
them before, at the same points. The stage's sleep is the same
`SH_CALL(Task_Sleep)`, called once with 1 by `Task_YieldFrames`. The writes
added are to `g_frames`, `Task_FrameDepth` and `g_entries`, outside the span.
A take that stands in stage 8's sleep under a marked chain is portable now;
before this unit it was "not portable".

### 12.4 Measured (2026-12-05, the laptop)

The branch's ELF built in the main checkout, incremental. The scripts are in
`~/bof3x-runs/y2d/bin/` (`census.sh`, `qs.sh` the take and its portable load,
`qsx.sh` the same take loaded exact, `sh.sh` a state-hash run, `batch.sh`
the state-hash gate). The recipes play at the default text speed (the
owner's recordings; Y2c's `genmelFlier` used `BOF3X_TEXT_SPEED=1`).

- **The build** (`cmake --build build-linux-x86_64 -j 2`): clean; its seven
  warnings are the files' own, as in 10.4.
- **The self-test** (`BOF3X_SELFTEST_ONLY=1`): exit 0, 10,479 log lines,
  `snapshot: self-test passed`, the table's test among it (36 chains now:
  L1's seven - under 4 by its four outsides, under 7, under 31 by its two).
- **The census reaches the leaf on both recipes.** `fishFails.txt` and
  `fishFails2.txt` with `BOF3X_TASKCENSUS`, `task_census.py --sites`: task 0
  stands at site 27 for one frame at each failed cast - Frame_Counter 1,444,
  3,390 and 4,723 on `fishFails` (two at stage 7, one at stage 6: 3e),
  3,132 on `fishFails2` (stage 5) - with one chain:

  `Task_YieldFrames+0x1e9 < FishingPanel_S8Leave+0x95 < Field_MembersFrame+0x139 < GameMode8_Frame+0x77 < CodeLookup+0x8 < GameMode8_Run+0xd0 < FieldTaskLoop+0x5f`

  (`--callers`; `CodeLookup+0x8` is the step dispatch's lookup, a stale word
  as in 9.4). Task 0 carries its site on every frame and the frame check
  agrees with each list. Each route's report has 3 disagreeing frames, all
  task 2's: a
  `Transition_FadeSub` row whose chain the census names under
  `Transition_Kind11`, the naming gap 11.5 lists; not this unit's.
- **Takes, loaded portable and exact.** `quicksave_check.py make` at recipe
  frames 3,389 and 4,722 of `fishFails` and 3,131 of `fishFails2` (F6 in place
  of the frame; recipe frame 1,443, the first cast's, holds the confirm
  press and cannot be replaced). Each take stands at the leaf's Frame_Counter,
  its TASKS record holds task 0 at site 27 with the list **`03 65 01 1F`**
  (L1; 1; 31: the leaf under the members' frame under mode 8's frame) and
  tasks 1 to 3 free. Each was loaded in a fresh process at frame 0 with
  `BOF3X_QSPORTABLE=1` (`restored PORTABLE ... tasks 0 site 27`) and played
  on to the recipe's end:

  | Take | Portable load against the live run | Exact load against the live run | Portable against exact |
  |---|---|---|---|
  | `fishFails` 3,390 | **equal, 1,693 ticks** | equal, 1,693 ticks | **identical, 1,694 ticks** |
  | `fishFails` 4,723 | **equal, 384 ticks** | | |
  | `fishFails2` 3,132 | **equal, 97 ticks** | | |

  Unlike L2's jingle (10.4), nothing here waits on a stream: the loads match
  the live run to the routes' ends. By the list, a portable load's
  `ResumeFrames` runs L1's rest, then frame 1's (members 2 and 3), then frame
  31's (the panel and the rest of mode 8's frame); the exact load runs the
  same code from the restored stack.
- **The state hash against `main`** (10.4's form: headless, `--direct`,
  en-US, `orig6`'s conditions, the skip list, the census probe on; one run
  of each ELF a route, one game at a time, `statehash.py diff`), 3d's eight
  routes:

  | Route | Ticks | `main` against this branch |
  |---|--:|---|
  | `combat` | 2,602 | **identical** |
  | `worldMapAndAreaTransition` | 2,113 | **identical** |
  | `menu_screens` | 1,729 | **identical** |
  | `cutsceneAndNue` | 7,410 | **identical** |
  | `masterAndManillo` | 5,505 | **identical** |
  | `shisuMinigame` | 4,583 | **identical** |
  | `bridgeWalk` | 2,074 | **identical** |
  | `bossAndFlash` | 5,505 | **identical** |

  (`shisuMinigame` ends in exit code 1 on both ELFs: its own `quit` step.)
- **The source censuses** (10.4's list): all ok; `typed_left.py --check`
  "0 new sites, 3 keys gone", as on `main`. No `typed_left` row moved: the
  three in `GameMode8_Enter` stand before its mark.

### 12.5 Not checked

- **The hosted shadow suite, the i686 build and `codegen_same.py`**: the
  desktop's. `effect_1e`'s clone of `FishingPanel_S8Leave` records the same
  calls by the source (12.3); a reading, not a run. The Windows builds: CI's.
- **Frames in no take**: 32 (`GameMode8_Enter`), and 1 under 4 or 7 (stage 8
  under a field frame; the fishing spot runs in mode 8). Frames 4 and 7 are
  still in no take.
- **Frames 2 and 14, and the members' other callers** (12.1): not built; a
  yield there stays not portable.
- **The first cast's leaf** (`fishFails` Frame_Counter 1,444): a confirm
  press on the recipe frame before it; not taken.
- The moved base (`BOF3X_IMAGEBASE`); loads across builds (B3's matrix).
- `linux_tree.py --check`, `fnptr_census.py --check`: CI's.
