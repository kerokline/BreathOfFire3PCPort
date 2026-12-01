# The yield track's unit Y2: a site per chain, or a record per frame

**Status:** DECIDED (the owner, 2026-12-01; section 6), not built (2026-12-01, read against `quicksave/y2-design`
off `quicksave/y1-transition` `d475773c`; nothing built, nothing run). The
owner's stage B call 2 ([`wide-image-stage-b.md`](wide-image-stage-b.md) 7,
on the wide-image round's branch): "decide for Y2 by a short design note
first". Every count here is a reading of the source; section 7 says what was
not checked.

## 0. The answer

**Y2 uses a record per frame for its eight nested statements, and two plain
sites for its two loops.** `LeaderPanel_S8Leave`, `Scena03_Object5` and the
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
awk -F'\t' '$2 ~ /LeaderPanel_S8Leave|PartySet_ErrorLoop|Scena03_Object5|Scena1[0-7]_(Run|Outro|End)/ \
  && $7=="live" {mn+=$10; mx+=$11; n++} END {print n, mn, mx}' analysis/yield_audit.tsv
10 10 62
```

Per statement: `LeaderPanel_S8Leave` 1..11, `PartySet_ErrorLoop` 1,
`Scena03_Object5` 1..19, each scene step 1..5, `Scena17_EndTask` 1. All 16
unnamed live rows sum to 21..73, the audit's "up to 73". The statements are
at the lines the TSV gives on this branch too (`grep -n Task_Sleep` over the
eight files: `leader_panel.cpp:1559`, `mode_11.cpp:382`, `scena_03.cpp:1369`,
`scena_10_3.cpp:1405`, `scena_13_2.cpp:406, 740`, `scena_14_2.cpp:889, 1506`,
`scena_17.cpp:563, 1062`).

### 1.2 The chains, re-read

The frames from each statement up to the task body, and what each leaves
after its call:

- **Tail dispatches leave nothing.** `LeaderPanel_S8` (`leader_panel.cpp:1550`,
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
| `LeaderPanel_S8Leave` | 11 | 9 | `Field_MembersFrame` under `Field_Frame`'s 7 rests and `Field_FrameScripted`; `Field_PartyFirstFrame` 1 |
| `Scena03_Object5` | 19 | 32 | `Field_ObjectsFrame` under 7 + 1 + the seven mode-5 steps (`BattleFrames`, `transition.cpp:245-248`; callers `:1115..1346`) = 15; `Party_ExtraFrame` under 7 + 1 = 8; `Field_PassageTrigger` under the leader's 9 |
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
  1594`), `GameMode8_Frame` (`leader_panel.cpp:3179`; called by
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

Each adds about one chain to `LeaderPanel_S8Leave` and one to each of
`Object5`'s passage chains: **about 95 per chain, and still not a closure.**
Under the frame record each adds one or two frame rows.

### 1.4 The frames, and what is alive at each

A frame row is a call whose caller has work after it. Leaves first, then
the frames up the chains. "Locals" is what the rest reads that is not in
the span or a constant.

| # | Frame (the rest after the call) | Locals | Source |
|--:|---|---|---|
| L1 | `LeaderPanel_S8Leave` after its sleep: the camera, `Transition_Start(3)`, the animation, `+3 = 1` | none | `leader_panel.cpp:1558-1570` |
| L2 | `Scena03_Object5` after its sleep: the loop's test, `Sound_ResumeAll` | none (the two arguments are not read after) | `scena_03.cpp:1361-1372` |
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
of `LeaderPanel_S8Leave` under `Field_Frame` runs `objects()`, which may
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
  the owner's whole ending with the roll (its header). Long ("--speed 8");
  its census was never run. `ending17.txt` starts chapter 17's intro, not
  part 3.
- **`Scena03_Object5`:** chapter 3's key item and stream. No recipe; a
  chapter-jump save beside the object and a new recorded touch would.
- **`LeaderPanel_S8Leave`:** leader state 9, stage 8. `caughFish` was in the
  staging census (`state-by-name-round.md` 2.1) and did not reach it. Which
  play does is not known.
- **`PartySet_ErrorLoop`:** a data error (`mode_11.cpp:367-372`); a crafted
  party set could reach it. A take there loads into the same error screen.
- **A forced take** (a switch that yields at a chosen statement) does not
  exist. Not proposed: it would prove the walker, not the rests.

A row no take reaches is listed "built, never taken", as Y1 did.

## 4. What Y2 uses

| Statements | Shape | Ids | Why |
|---|---|---|---|
| `LeaderPanel_S8Leave`, `Scena03_Object5`, the six scene steps | the frame record | site 27 (`kSiteFrames`), frames from 1 | 38 rows against 79 chains; no hand-pushed marks on resume; a frame proven once serves every chain through it |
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
| **Y2d** the leader | leaf L1; frames 1, 2, 14, and the members' callers of 1.3 whose locals fit | `leader_panel.cpp`, `field_3.cpp`, `field_4.cpp`, `field_6.cpp`, `transition.cpp` | a play that reaches stage 8, or "built, never taken" |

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
