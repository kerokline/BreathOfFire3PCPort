# Where a quicksave cannot be portable: the yield audit

**Status:** MEASURED (2026-12-01, the laptop, the Linux x86-64 ELF of
`bb215ace`, whose game source is `wide-image/yield-audit`'s; on
`wide-image/yield-audit`). An audit for the wide-image round: nothing under
`src/` is changed. Built: `tools/yield_audit.py` and
`analysis/yield_audit.tsv` (kept by a `.gitignore` exception, as the other
censuses). No ledger entry: no behaviour changes. Not
played by the owner.

**The owner's question.** The based build links the Linux ELF as PIE
([`based-image-design.md`](based-image-design.md) 7), so an exact quicksave
loads only in the process that took it. Across runs a quicksave loads only
by the portable path ([`state-by-name-round.md`](state-by-name-round.md),
[`state-by-name-sites.md`](state-by-name-sites.md)). How many places can a
quicksave be taken at that are not portable today, and are any of them never
going to be portable under this design?

## 0. The answer

- **Places a task can give up its frame: 50 statements in `src/`**
  (`python3 tools/yield_audit.py`), the whole of Capcom's 76 calls of
  `Task_Sleep` (`0x5A9949`) taken over (section 1.2).
- **10 of them are the 15 named sites.** 23 can never sleep in any build:
  they wait for a load, and `File_LoadDone` answers 1 at once
  (`src/game/battle/dragon_cmd.cpp:3047`; Capcom's is `mov eax, 1`). 1 runs
  only when Capcom's code calls ours (the hosted build).
- **16 statements are live and not named.** By class:

  | Class | Statements | Places (statement, chain) | Which |
  |---|--:|--:|---|
  | (a) nameable with no locals | 14 | 19 to 53 | `WaitWord`, `MenuModeEnter` (2), `GameMode9_Leave` (2), `FishingPanel_S8Leave`, `PartySet_ErrorLoop`, six scene steps, `Scena17_EndTask` |
  | (b) nameable with a few bytes | 2 | 2 to 20 | `Transition_Kind20` (4 bytes), `Scena03_GiveFlier` (the objects' loop index, 1 byte) |
  | (c) needs a restructure | 0 | 0 | - |
  | (d) never portable under this design | **0** | 0 | - |

  A place is a statement under one chain of callers, as B2 counted its sites
  (a site per wait and caller). The low count is one chain each; the high
  count is every chain found by reading the callers (section 2).
- **None is never portable in a player's build.** Every yield is in our
  code. No chain has recursion. What is alive across each yield is a byte of
  the span, a constant of the caller, or a small number: at most 9 bytes,
  nested in a wait included, below the 16 a site holds. No native pointer to
  an object of ours is alive across one (section 2.3). The one structural
  case is the hosted build (`BOF3.exe` with Capcom's code): Capcom's bodies
  sleep inside Capcom's code, and `kNpHosted` already marks its every take.
- **Measured share: 28 frames in 79,020 on 16 routes (0.035 %).** Only
  three of the 16 statements were ever reached: `GameMode8_Leave`'s
  `WaitWord` (16 frames, `masterAndManillo`), `MenuModeEnter` (6) and
  `GameMode9_Leave` (6, both `shisuMinigame`). This audit's four runs on
  today's build (`masterAndManillo`, `shisuMinigame`, `bossAndFlash`,
  `cutsceneAndNue`) find the same 28 frames in 22,920 (0.12 %), and none on
  the battle and the scene route (section 4). The other 13 statements were
  reached on no route.
- **The other six reasons** (section 3): `kNpHosted` is the hosted build's
  alone. `kNpTableUnmeasured` cannot happen in the based build (the top byte
  is fixed). `kNpSlotCode`, `kNpRuntimeSlot`, `kNpTextOurs` are value tests
  that no route has met; all three are fixable by naming. **`kNpTaskEntry`
  never happens today, but in the based build it would mark every take on a
  frame where a task is new (2 frames a route), unless `TaskPlace` reads a
  native entry** (section 3.3). That is a design gap, small and fixable.

**Three things that surprised.**

1. Half of Capcom's sleeps are dead on the PC: 38 of the 76 calls follow a
   call of `File_LoadDone` in the 0x20 bytes before them, and one more
   (`Scenario_Start`) waits the same way with a frame call between. Our
   source keeps them as 23 statements that never sleep.
2. Under one-site-per-chain, the nested field yields multiply: a scene
   step's sleep can be reached under five chains, an object handler's under
   nineteen. Naming them as B2 did gives up to 73 sites. A site record per
   frame (each frame on the chain names its own resume point, and a resume
   entry calls the next one in) would make the count additive: one cut per
   call edge. That is a design choice for the round that names them.
3. In the based build, two things in the snapshot need more than the design
   says: `TaskPlace`'s entry test (section 3.3) and `g_warp_message`, a static
   of ours whose address the game holds (section 3.5).

## 1. How the list was found

### 1.1 Our source

A task gives up its frame only inside `Task_Sleep`. `Task_Restart` and
`Task_Exit` leave no frame: a restarted task is "created and not yet run"
and its place is its entry; an exited task is free
(`src/hook/snapshot.cpp:843-875`, `TaskPlace`). So the unit is a statement
of ours that reaches `Task_Sleep`. The source spells it five ways:

- `SH_CALL(Task_Sleep)(n)` and `Task_Sleep(n)`;
- a callee table's member filled with `Task_Sleep`: `sleep` or
  `task_sleep` in the eight tables whose `kOriginals` name it (`mode_flow`,
  `save_menu` in `dragon_cmd.cpp:602, 657`; `mode_tasks` `title.cpp:303`;
  `title_states` `title.cpp:1785`; `field_event` `field_2.cpp:198`;
  `field_modes` `field_6.cpp:549`; `shop_states2` `shop_trade.cpp:267`;
  `mode_states` `transition.cpp:413`);
- `Task_YieldAt(site, ...)` (`hook/task_yield.h:207`);
- a `sleep` parameter called by the function that receives it
  (`WaitSleep`, `transition.cpp:1535-1542`).

`tools/yield_audit.py` finds every one (fuzz files, comments and the
definitions left out) and keys it by file, function and ordinal.
`analysis/yield_audit.tsv` has a row for each, classified by hand.
`python3 tools/yield_audit.py --check` fails when a statement is added or
goes: a new yield is a place nobody has classified. Today: **50 statements,
50 rows, 0 differences.**

### 1.2 Against Capcom's binary

`python3 tools/yield_audit.py --exe BOF3.exe` lists every `call` and `jmp`
to `0x5A9949` in `BOF3.exe`'s `.text` (the 2,584,576-byte build that
`symbols.toml` describes, sha256 `15984158...dfb8cb`, read from the
ZH-S disc image into the laptop's scratch folder, not kept):

- **76 sites, all `call`**, and no dword in the file holds `0x5A9949`: no
  table reaches `Task_Sleep`. That is `docs/task_sched.md`'s "76 calls".
- Each lies in a `[[func]]` whose `impl` is a file of `src/`. So in a player's
  build every one of them is ours.
- 38 have a call of `File_LoadDone` (`0x454810`) in the 0x20 bytes before:
  a load's wait. `Scenario_Start+0x6c` is one more, with
  `Field_LoadingFrame` between the test and the sleep. The other 37 are
  the live ones: 16 under the 15 sites (the swing kinds 10 and 17 share site
  6; kinds 11 and 18 share sites 7 and 8; the two waits' two sleeps each are
  sites 9 to 14), and 21 under the 16 live statements of section 2
  (`WaitWord` stands for the waits inlined in `GameMode8_Leave`,
  `GameMode9_Enter`, `GameMode9_Leave` and `GameMode10_Enter`;
  `MenuModeEnter` for `GameMode9_Enter` and `GameMode10_Enter`'s bodies).

So the two counts agree: 37 live calls in Capcom's code, 26 live statements
of ours (10 named, 16 not); the difference is bodies our source shares.

### 1.3 The chains

A place is a statement and the chain of callers above it, because a resume
entry must run the rest of every frame on the chain. The chains were read
from the source and from Capcom's call sites (the same `--exe` scan, aimed at
a caller's VA): `Field_Frame` (`0x517200`) is called by `GameMode_Field`,
`Shop_Open` (twice), `Shop_Close`, `GameMode9_Leave` and
`Field_WaitTransition`; `Field_ModeDispatch` (`0x56D690`) by
`GameMode_Field`, `Field_FrameScripted`, `Menu_Frame`, `Area_Enter` and
`Scenario_Start`; `Menu_Frame` by `GameMode3_Leave` and
`Menu_WaitTransition`; `Field_ObjectsFrame` by `Field_Frame`,
`Field_FrameScripted` and seven mode-5 steps; `Field_ObjectIdle` by
`Field_ObjectsFrame` and `Party_ExtraFrame`; `Field_ObjectTrigger` by
`Field_ObjectIdle` and `Field_PassageTrigger`; `Field_LeaderFrame` by
`Field_MembersFrame` and `Field_PartyFirstFrame`. The callers of
`Party_ExtraFrame`, `Field_PassageTrigger` and `Field_PartyFirstFrame` were
not followed further, so the high counts are the chains found, not a proof
that there are no more.

## 2. The 16 live statements that no site names

Every row is in `analysis/yield_audit.tsv` with its line, its chains, what
is alive across it and what a site needs. Grouped here.

### 2.1 Class (a): nameable with no locals (14 statements)

"No locals" means every value read after the yield is in the span or is a
constant of the caller that the site's id can stand for. The recipe is B2's
(`state-by-name-sites.md` 7-8): a site per (statement, chain), the yielding
function and each caller cut after the call into functions of the span
alone, the resume entry "the rest of the yield's function, the rest of each
caller, `Field_Task`'s pass end, its loop".

| Statement | Where | Chains | Alive across | Frames measured |
|---|---|--:|---|---|
| `WaitWord`'s sleep (`transition.cpp:344-349`) | the framed wait on `Transition_Busy` | 4: `MenuModeEnter` under `GameMode9_Enter` and under `GameMode10_Enter`; `GameMode8_Leave`; `GameMode9_Leave` | the frame callback, a constant of each caller | 16 + 4 + 4 |
| `MenuModeEnter`'s two sleeps (`:385`, `:386`) | modes 9 and 10, step 0 | 2 each | `file` (`0xCB` or `0x31A`), a constant of each caller | 1 + 1 |
| `GameMode9_Leave`'s two sleeps (`:1470`, `:1471`) | modes 9 and 10, step 2 (one function; the dispatch has no rest after it) | 1 each | nothing | 1 + 1 |
| `FishingPanel_S8Leave` (`fishing_panel.cpp:1559`) | the leader's state 9, stage 8, step 0 | 1 to 11: every chain to `Field_MembersFrame` | nothing: `Sprite_Current`, `Field_State` and the step bytes are the span's, and `Field_MembersFrame` (`field_3.cpp:587`) reads its flags again for the next member | 0 |
| `PartySet_ErrorLoop` (`mode_11.cpp:375-384`) | `PartySet_Find`'s end when no row holds the three ids: a data error | 1: it never returns, so no caller's rest is owed | nothing | 0 |
| six scene steps: `Scena10_Run4` (`scena_10_3.cpp:1405`), `Scena13_Run1` (`scena_13_2.cpp:406`), `Scena13_Run4` (`:740`), `Scena14_Run3` (`scena_14_2.cpp:889`), `Scena14_Run7` (`:1506`), `Scena17_Outro00` (`scena_17.cpp:563`) | one frame's sleep in a run's step, then `SetRequest(6)` and the next step | 1 to 5 each: `Field_ModeDispatch` while the chapter's state is 2 runs under `GameMode_Field`, `Field_FrameScripted` (mode 4) and `Menu_Frame` (under `GameMode3_Leave`, and inside `Menu_WaitTransition` at sites 13 and 14). `Area_Enter` and `Scenario_Start` reach the dispatch too, but set the state to 1 (`item_trade.cpp:1019-1020`) and 0 (`field_7.cpp:202`) first, where no run is called, and every state 0 and 1 sleep is a load's wait | nothing: the step, the request and the counters are span bytes; `Field_ModeDispatch` (`field_7.cpp:231-235`) reads the chapter afresh, and `GameMode_Field`, `Field_FrameScripted` and `Menu_Frame` (`field_3.cpp:498, 548`) are plain sequences of calls | 0 |
| `Scena17_EndTask` (`scena_17.cpp:1062`) | task 0's body after `Scena17_Outro12` restarts it there: the game's end | 1 | nothing: `Game_Step` and the private words are the span's | 0 |

A scene step inside `Menu_WaitTransition` also carries the wait's own 8
bytes (`WaitLocals`), as the wait does at its sites: still (a) for the step,
8 bytes for the site.

### 2.2 Class (b): a few bytes of locals (2 statements)

| Statement | Chains | Alive across | What a site needs |
|---|--:|---|---|
| `Transition_Kind20` (`transition.cpp:511-519`), task 2 | 1 | `level`, 4 bytes (the angle word it turns is `Cond_AngleFB`, in the span) | the fades' shape (A2's sites 4, 5): the loop from its test with `level`, then `SetFadeHold(0)` and `task_exit` |
| `Scena03_GiveFlier` (`scena_03.cpp:1361-1373`), the stream's wait | 1 to 19: `Field_ObjectsFrame` under the nine `Field_Frame` chains, `Field_FrameScripted` and the seven mode-5 steps; `Party_ExtraFrame`; `Field_PassageTrigger` | the objects' loop counter in `Field_ObjectsFrame` (`field_3.cpp:658-701`; the object pointer and its context are derived from it): 1 byte. Nested in `Field_WaitTransition`'s frame, the wait's 8 bytes too: 9 in all | the rest of `Object5` (`Sound_ResumeAll`), `Field_ObjectTrigger`'s `+0x86`, `Field_ObjectIdle`'s rest (`field_3.cpp:829`), the rest of that pass of the objects' loop, then the loop, then each caller's rest |

`Scena03_GiveFlier` waits for `Sound_StreamDone`. A load (exact or portable)
puts the stream back as the `SOUND` participant does
([`state-by-name-participants.md`](state-by-name-participants.md) 2, 10.2),
not as the site does: that is the participant's matter, not the place's.

### 2.3 Why there is no class (c) or (d)

- **Every yield is in our code** in `bof3x.exe` and the ELF (1.2). A yield
  inside Capcom's code exists only in the hosted build.
- **No recursion.** Each chain in 1.3 is a fixed sequence: modes, steps,
  frames, a dispatch by a span byte, a handler. None of the functions on a
  chain calls itself or a caller.
- **What is alive is small and nameable.** The two native pointers that are
  alive across a yield are both rebuildable without the take: `WaitWord`'s
  frame callback is one of two functions of ours, fixed by the call site;
  `Field_ObjectsFrame`'s object pointer is `Sprite_Objects + n * 0xA4` of
  its counter. No C++ object of ours is alive across a yield (the B2 waits'
  `WaitAt` is cleared by the wait at its entry, `state-by-name-sites.md` 8).
- **No unbounded waits on our state.** `Transition_Busy`, the chapter's
  bytes and the stream's flag are read again after each sleep.

### 2.4 The 34 that are not places

- **The 10 statements of the 15 sites** (`Task_YieldAt`, and `WaitSleep`'s
  second path for sites 9 to 14).
- **`WaitSleep`'s first path** (`transition.cpp:1537`): a wait entered with
  no site named. In a player's build all six callers name one (B2, 7); only
  Capcom's code calling ours (hosted) or a fuzz enters it so. Hosted only.
- **23 load waits** (the TSV's `dead` rows): each asks `File_LoadDone`
  before its first sleep, and ours answers 1 (`dragon_cmd.cpp:3047`).
  If the loads ever become asynchronous, each becomes a live place, and
  `tools/yield_audit.py --check` does not catch that: its rows say `dead`
  by a reading of `File_LoadDone`.

## 3. The other six reasons

`snapshot.cpp:181-187` lists seven reasons; `kNpTaskNowhere` is sections 1
and 2. Where each other one is set, and when it can happen in a player's
build (`bof3x.exe`, the ELF; the based ELF).

### 3.1 `kNpHosted` (`snapshot.cpp:987`)

Set when `!IsExeHost() || !Bind_Active()`. In `bof3x.exe` and the ELF the
host is the exe host (`exe_host_posix.cpp:818`) and the bind table is active
(`bind.cpp:264`); B2's 23 forced portable loads on the ELF were all written
portable (`state-by-name-sites.md` 11). So: **the hosted build's every take,
a player's never.** Structural to that build, by design.

### 3.2 `kNpTableUnmeasured` (`snapshot.cpp:988`)

Set when the table of code places lies under none of the five measured top
bytes `0x7C, 0x70, 0x7E, 0x7B, 0x7D` (`bind.cpp:78`): `BuildTable`
(`bind.cpp:118-135`) falls back to any free top byte when the process holds
part of all five ranges. Today possible in a player's build, never seen
("a differing top byte has not been seen",
`state-by-name-participants.md` 10.7). **In the based build it cannot
happen**: the top byte is fixed at `0x7C` inside the window and
`Bind_TableMeasured()` is always true
([`based-image-code-words.md`](based-image-code-words.md) 2.1).

### 3.3 `kNpTaskEntry` (`snapshot.cpp:861`) - a based-build gap

Set for a task created and not yet run whose entry word is not a code
place: `entry >> 32 ? 0 : Bind_VaOf(entry)` (`snapshot.cpp:852-854`).

- **Today: never.** Every `Task_Create` and `Task_Restart` of ours passes
  `::bof3::Code(VA)` (`transition.cpp:437, 1834`, `title.cpp:1877, 1934`,
  `sound.cpp:1281`, `battle_loss.cpp:221`, `scena_15_2.cpp:1095`,
  `scena_17.cpp:724, 732, 1116`), a place `Bind_VaOf` names. The census
  writes the entry: `0x7C495800`, `0x7C588E70` on every route.
- **In the based build: every frame with a new task.** The design converts
  the 14 task entries to `CodeTarget(w)` (`based-image-design.md` 9.1), the
  native address of our function, because the scheduler's `ret` must reach
  it and the token range is closed. Then the entry slot holds a native
  pointer above 4 GB, `entry >> 32` is not 0, and `TaskPlace` writes the take
  not portable. WA1's census lists lines 852 and 853 (`based_census.tsv`, an
  integer and a widening) but not the test at 854. **Measured cost: 2 frames
  a route** (task 0 created at `TitleTask_Run` and restarted at
  `Field_Task`; section 4). Task 2 is created and run in the same walk, so it
  is never new at a frame's end.
- **Fix: one line.** In the based build, map the native entry back with
  `Bind_VaOfFunction` keyed on the native pointer, as WA3 already gives it
  (`based-image-code-words.md`, the `Key` row). Not structural.

### 3.4 `kNpSlotCode` (`snapshot.cpp:764`)

Set when one of Capcom's pointer slots (a word of `.data` that pointed into
`BOF3.exe`'s image before the injects, `span_words.h:227-240`) holds a
function of ours by its own address rather than its place. Code words are
caught first by `Bind_VaOf` (`snapshot.cpp:732-742`), so only a function
stored without `Code()` reaches the test. The state hash's watch logs such a
word (`statehash.cpp:765-797`); B1b's differential found none on seven routes
(`state-by-name-participants.md` 10.4: what a take still writes raw is the
participants' words alone). **A guard; never met.** In the based build such
a store is a `Low32` of a native function, which traps. Fixable by storing
`Code()` (or `OwnCode`), not structural.

### 3.5 `kNpRuntimeSlot` and `kNpTextOurs` (`snapshot.cpp:731`)

Set when one of the 17 run-time message slots (`kNpRuntimeSlot`) or one of
the four text words or a fishing line's cursor (`kNpTextOurs`) names our
module outside the message pool and the slots' texts. Known causes
(`state-by-name-participants.md` 10.2): DIV-0225's town warp aims
`Msgbox_Base` and `MenuWindows_ListText` at `g_warp_message`
(`field_7.cpp:439, 548-549`), which needs the Definitive Edition mod's
data; the reading row's composed system text (`msgbox.cpp:795`), which
needs a reading-row mod. **A player's build with those mods can meet it;
no route has.**

- Today such a take loads exactly in the same build, across runs.
- **Under PIE it is refused across runs**, as every take that is not
  portable is: a second run is another `dll_base`. So this reason moves from
  "another build" to "another run".
- **Fixable by naming:** the warp page and the composed row are buffers of
  ours with a fixed meaning. A rule that names a word into them by the
  buffer and the offset (as `kWordTextCopy` names a cursor by its slot), with
  the buffer's bytes in a participant, makes them portable. Not structural.
- **A based-build note.** WA1's census lists the two stores
  (`based_census.tsv`, `field_7.cpp:548, 549`) with side `image`, and
  `g_warp_message` is not among the design's ten statics in the room of ours
  (`based-image-design.md` 5.2). By the source it is a static of ours
  (`field_7.cpp:439`), so in the based build its `Low32` traps unless it is
  placed in the room. For WB1 to check.

## 4. Measured

Four census runs on the ELF of the main checkout's `bb215ace` (its game
source is this branch's: `git diff --stat bb215ace HEAD -- src` changes only
`src/launcher/` and `src/render/`), one at a time, headless, `--direct`,
`en-US`, `BOF3X_TASKCENSUS` set. Scripts and captures in
`~/bof3x-runs/yaudit1201/` on the laptop (`run.sh`, `tc/`). Read with
`python3 tools/task_census.py --elf ... --sites --callers`.

| Route | Frames | Every live task at a site or new | Not portable by task place | Where | Disagreeing |
|---|--:|--:|--:|---|--:|
| `masterAndManillo` | 5,460 | 5,444 | 16 (0.29 %) | `GameMode8_Leave+0x167` (`WaitWord`) | 0 |
| `shisuMinigame` | 4,560 | 4,548 | 12 (0.26 %) | `MenuModeEnter` 6 (`WaitWord` 4, each sleep 1, under `GameMode10_Enter`); `GameMode9_Leave` 6 (`WaitWord` 4, each sleep 1) | 0 |
| `bossAndFlash` (battles, modes 4 and 5) | 5,520 | 5,520 | 0 | - | 0 |
| `cutsceneAndNue` (scenes, mode 4) | 7,380 | 7,380 | 0 | - | 0 |
| **all four** | **22,920** | **22,892** | **28 (0.12 %)** | | 0 |

(A file is written every 60 frames, so a route's count stops at its last
multiple of 60.) The return addresses were read against `objdump` of the
ELF: in `MenuModeEnter`, `+0x67` follows the inlined `WaitWord`'s call of
`Task_Sleep`, `+0x107` the call at `+0x102` (the first sleep), `+0x13a` the
call at `+0x137` (the second); in `GameMode9_Leave`, `+0x80` and `+0xac`
the two sleeps and `+0x157` `WaitWord`'s.

**Over 16 routes.** The staging census (`~/bof3x-runs/tc1124/all.txt`, 16
routes, 79,020 frames, a build before the sites) found 2,252 frames with a
task nested. The sites A2 and B2 added stand for all of them but 28 frames:
`GameMode8_Leave` 16, `MenuModeEnter` 6, `GameMode9_Leave` 6. **0.035 % of
frames.** No route reached `Transition_Kind20`, a scene step's sleep,
`Scena03_GiveFlier`, `FishingPanel_S8Leave`, `PartySet_ErrorLoop` or
`Scena17_EndTask`.

**New tasks.** On each route 2 frames carry a task created and not yet run
(the census's `fresh` rows, task 0 at `0x7C588E70` and `0x7C495800`): the
frames `kNpTaskEntry` would cost in the based build as designed (3.3).

The other reasons were not measured here: no probe writes a take's reason
each frame. B3's proof took 88 quicksaves on the laptop and the desktop; the
only ones written not portable stood at `GameMode8_Leave`'s wait
(`state-by-name-proof.md`, row 4: `mm3297`, `cp5100`).

## 5. Not checked

- The callers of `Party_ExtraFrame`, `Field_PassageTrigger` and
  `Field_PartyFirstFrame` (1.3): the high place counts may grow.
- Whether every scene step can in fact run under every chain listed (a
  run's step under `Menu_Frame` needs the menu open while a run is in
  state 2). The counts are what the code allows.
- No site was built and no take was made at the 16 statements: the classes
  are a reading of the source.
- The 32-bit and Windows builds: the same source, so the same statements; not
  built here.
- The portable load's other checks (participants' versions, the span, the
  build fields) under PIE: outside this audit.
- `BOF3X_ORIGINAL` naming a body with a sleep: the developer's, as the round
  doc treats it; such a body sleeps in Capcom's code, where no site exists.
