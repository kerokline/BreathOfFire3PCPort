# The x87 rewrite and the yield track's remainder: the round outline

**Status:** MEASURED for track X (2026-12-06: waves X0 to X4 merged and the end pass run on the three
machines, section 8.13); DRAFT for track Y's remainder (Y2b-r, section 4). Section 8 is the record. Sections 1 to 7 are the outline
as staged; PR #320 carried it to `main`. Every count below was
read again at `3c99dc60` on this date; the sizes of the waves are a plan, not a measurement.

Two tracks, run by the same coordinator, share no file and merge one at a
time:

- **Track X, the x87 rewrite** (IDEAS I75 step 1; HANDOFF item 3). The next
  gate on the release path after stage D: no beta until stage D, this and the
  native macOS build (I73) land (the owner, 2026-12-04; `wide-image-stage-d.md`
  section 7, call 4).
- **Track Y, the yield track's remainder** (HANDOFF item 2): what Y2b still
  owes, then units Y2c and Y2d of [`yield-site-record.md`](yield-site-record.md)
  section 5. It lands before 1.0, which promises quicksaves across 1.x.

## 1. Track X: what there is to rewrite

Measured with `tools/width_census.py` (`analysis/width_census.tsv` at
`3c99dc60`, `site` rows of class `asm`, standing `live`) and `grep -rlw "long
double" src`:

| Piece | Count | Where |
|---|---|---|
| Live x87 blocks | **111 in 46 files** (`asm_x87_live`, `asm_x87_live_files`) | 67 in 36 files under `src/game/effect/`; `platform/d3d.cpp` 26; `core/sound.cpp` 4; `field/mode_11.cpp` 4; `platform/music.cpp` 2; `magic/eye_beam.cpp` 2; `area/area_148.cpp` 2; one each in `platform/gte.cpp`, `area/area_40.cpp`, `area_45.cpp`, `area_189.cpp` |
| Files of `long double` C++ | **27** (89 uses), no fuzz file among them | 15 are among the 46; 12 hold no x87 asm: `effect_gte.cpp`, `effect_kind_18_sub_17`, `_18_sub_1c`, `_18_sub_21`, `_18_sub_44`, `_18_sub_5b`, `effect_kind_34`, `_5d`, `_66`, `rest_3g.cpp`, `rest_4f.cpp` (all `src/game/effect/`) and `src/game/platform/psx_gte_float.cpp` |
| Live control-word blocks | **32 in 15 files** (`asm_cw_live`) | game code 14: `core/prim.cpp` 2, `field/map_cells.cpp` 2, `field/sprite_draw.cpp` 2, `field/sprite_records.cpp` 2, `platform/psx_gte_float.cpp` 2, `platform/psx_gte_transform.cpp` 2, `platform/gte.cpp` 1, `effect/effect_kind_80.cpp` 1; the platform layer 18: `hook/exe_host.cpp` 4, `exe_host_posix.cpp` 4, `stackwatch_win32.cpp` 2, `stackwatch_posix.cpp` 2, `os/win32/own_stack.cpp` 2, `os/posix/own_stack.cpp` 2, `render/render_common.h` 2 (`FpuGuard`, lines 26-27) |
| `Math_Ratan2` | 1 function, 70 call sites | `src/game/platform/gte.cpp:291` |

The Pi's probes ([`x87-arm64-probes.md`](x87-arm64-probes.md) 3 to 5) say
why the 27 files count as much as the 111 blocks: on ARM64 `long double` is
binary128 in software, so those files build and run with different bits and
no error. 11 of them already compile there. The census counts what an ARM64
assembler refuses, not what changes behaviour.

**Not this round's:** the 17 files that fail on ARM64 for a reason other
than asm (probes 5.2: the task switch, the CPU context, `crash_posix`'s
registers, the register entries, the placed stack's control word, the exe
host, `__builtin_setjmp` in `mode_tasks.cpp`, the SSE intrinsics in
`gpu.cpp`, `gpu_2.cpp` and `psx_gte_transform.cpp`). They are I75 step 2's
and I73's, which need them on macOS too. This round's end leaves the 46
files compiling on ARM64 and those 17 still failing.

## 2. Track X: what "done" means for one block

A rewritten block is C++ that gives Capcom's bits on every target, with no
asm and no `long double`, proved four ways:

1. **The hosted fuzz against Capcom's code.** The i686 hosted build runs our
   function beside Capcom's in the shadow suite (`BOF3X_SHADOW=<group>`, the
   scenario harness of `docs/scenario_harness.md`); the reference is the
   original function in `BOF3.exe`, not our asm, so the asm can go with no
   copy kept. A block counts as proved when its function's group gives 0
   mismatches **and** the edge cases of section 3's X0-c reach it (random
   inputs seldom hit an out-of-range conversion or a near-integer angle).
2. **The code moves only where it was meant to.** `tools/codegen_same.py` on
   i686 against the wave's base: only the wave's files differ. Based x86-64
   with `--by-function` (object mode shifts `__FILE__` strings with the
   source root's length).
3. **The ten state-hash routes** on i686 and on the based x86-64 exe, against
   `D:\bof3x-runs\sd\refs\win64-narrow` (the 179 ranges and the skip list),
   and on the laptop's based ELF against `~/bof3x-runs/refs/linux-narrow/`.
   `combat`, `dragonTransform`, `cutsceneAndNue` and `whelpBoss` are the ones
   that draw effects. Identical, or the wave stops.
4. **The wave's files assemble for ARM64** on the Pi
   (`linux_tree.py --target aarch64-linux-gnu --codegen`, the probes' method),
   and none of its rewritten files is in that run's failures.

**The ledger.** A rewrite that matches is not a divergence and gets no
`DIVERGENCE.md` entry. If a block cannot match on every target (x87's wide
exponent in an intermediate, section 3 of the probes, is the likely one) and
the difference is accepted, that block gets an entry naming the inputs where
it differs; an unrecorded difference is a bug (CLAUDE.md rule 2). No block is
left half-done: it is rewritten and proved, or it stays asm (rule 4).

## 3. Track X: the waves

One agent per row, desktop unless named. Rows in the same wave own disjoint
files; waves run in order.

### Wave X0, the preparation (no game code changes behaviour)

| Unit | What | Gate |
|---|---|---|
| **X0-f** the flags | `-ffp-contract=off` and `-fsigned-char` in `CMakeLists.txt` for every target (probes 6.2; no file under `CMakeLists.txt` or `cmake/` sets either today) | i686 `codegen_same` 0 differ (no FMA and `char` already signed on x86, so neither flag should move a byte); based x86-64 0 differ `--by-function`; the Pi's x86-64 `linux_tree --check` still ok |
| **X0-c** the conversions | one header of helpers for `_ftol` (`0x5B9550`: truncate to 64 bits, keep the low dword), `fistp` at 16, 32 and 64 bits under a stated rounding mode, and `frndint`, each with its out-of-range and NaN answer (the model is `Ftol`, `effect_kind_66.cpp:82`); a self-test that runs each helper against the x87 instruction itself on i686 over the edges (±2^31, ±2^63, NaN, ±0, halves, near-integers, values past a double's exponent range) | the self-test passes on i686 and the helpers' fixed-answer cases pass on x86-64 and ARM64 |
| **X0-l** the census | a `long double` row in `width_census.py` (live, by file; probes 6.1), so the 27 stay counted as `asm_x87_live` counts the 111; `--check` refuses a new one | the row reads 27 files, 89 uses |
| **X0-m** the map | each of the 111 blocks and 27 files tied to its function, and each function to the shadow group that fuzzes it, in `analysis/x87_blocks.tsv`; any function no group covers named | the table is complete; uncovered functions are the first list for X1..X3, which add their fuzz before the rewrite |
| **X0-w** the control word | a decision record: what each of the 14 game-code control-word blocks sets and which later conversion or rounding reads it, and the ARM64 meaning chosen for each (probes 6.4); for the 18 platform blocks, whether they stay x86-only behind an architecture test (the exe host and the stack watch are x86 by nature) or need an ARM64 answer (`own_stack.cpp`'s carried word, `FpuGuard`) | owner reads it before X4 |
| **X0-r** `Math_Ratan2` | the fuzz design and its harness, from the fuzz that already checks the function's doubles (`gte.cpp:34`): `fpatan` at the full 64-bit significand, two `fmul` at 53 bits, `_ftol`'s truncation (probes 6.5); inputs concentrated where the scaled angle lies near a whole number; the candidate C++ (`atan2` in double, or a table-checked form) measured against the x87 on i686 over a dense sweep | the sweep's mismatch count, reported; the rewrite of `gte.cpp` waits on it (X1) |
| **X0-p** the Pi's script (the Pi or the laptop) | `linux_tree.py`'s `--target` and `--codegen`, which ran on the Pi for the probes and are not in `main` (probes 5) | its x86-64 `--check` still ok; an ARM64 `--codegen` run reproduces probes 5's 765 / 82 |

X0-f, X0-c, X0-l, X0-m and X0-p own disjoint files and can run in parallel.
X0-w and X0-r are read-and-measure; X0-r's harness is a fuzz file.

### Wave X1, the platform blocks (33 blocks, 4 files)

`platform/d3d.cpp` (26), `core/sound.cpp` (4), `platform/music.cpp` (2),
`platform/gte.cpp` (1, `Math_Ratan2`, on X0-r's answer). `d3d.cpp` is one
agent by itself; the other three a second. This wave runs first because
`gte.cpp` is under everything and `d3d.cpp` is the largest single file, and
because the routes see both at once.

### Wave X2, the effects (67 blocks, 36 files; the 15 overlapping `long double` files with them)

Two agents by file, split near the middle of the kind range: kinds `0x09`
to `0x6f` (with `effect_kind_18*`), and `0x73` to `0xb9`. A file with x87
asm and `long double` is rewritten whole by its agent: its asm helpers and
the `LD` arithmetic between them, in one change (probes 4: a file with both
would otherwise join the silent 11 once its asm goes).

### Wave X3, the rest (11 blocks, 7 files; the 12 asm-free `long double` files)

`field/mode_11.cpp` (4), `magic/eye_beam.cpp` (2), `area/area_148.cpp` (2),
`area_40.cpp`, `area_45.cpp`, `area_189.cpp` (1 each): one agent. The 12
asm-free `long double` files: a second agent (11 effect files and
`psx_gte_float.cpp`, whose control-word blocks wait for X4).

### Wave X4, the control word and the audit

The 14 game-code control-word blocks, `FpuGuard` and `own_stack.cpp`'s
carried word, as X0-w decided; then the audit: `asm_x87_live` 0, the
`long double` row 0, the 46 files and the 27 compiling for ARM64 in the
Pi's codegen run, the full shadow suite (`BOF3X_SHADOW='*'`) 0 mismatches,
the ten routes on all three builds, the hosted fuzz's edge cases. Then the
round's doc goes STABLE and the round's PR goes to the owner.

Block count: X1 33 + X2 67 + X3 11 = 111.

## 4. Track Y: the yield remainder

The yield units share `task_yield.h`, `transition.cpp` and `field_3.cpp`, so
they run one at a time (`yield-site-record.md` 5). None of their files is
any of track X's (checked against section 1's lists: `scena_03.cpp`,
`field_3.cpp`, `field_4.cpp`, `field_6.cpp`, `field_7.cpp`,
`event_cond.cpp`, `fishing_panel.cpp`, `transition.cpp`, `task_yield.h`,
`task.cpp`), so the tracks run side by side. Each unit's gate is Y2's
(`yield-site-record.md` 2(d), 3(d)): the state hash identical to `main`'s on
the eight routes, the takes loaded portable and equal tick for tick, the
desktop's i686 `codegen_same` and shadow suite. Each updates
`yield_audit.py`'s `site` column for its rows. The laptop built Y2b on the
Linux ELF; the same split is assumed here.

| Unit | What | Proof | Waits on |
|---|---|---|---|
| **Y2b-r** what Y2b owes | takes only, no code unless a take fails: **L8** (`Scena17_Outro00`) and **site 28** (`Scena17_EndTask`), which no take has reached because `myriaFightAndEnding` loses a fight and goes to the title on `main` too; **frame 9** (mode 4, `Field_FrameScripted`), in no take yet | each take loaded portable and equal to its file's end | a route that plays the ending (section 6, call Y1); a recipe that quicksaves in a scripted field frame |
| **Y2c** the objects | leaf L2; frames 3-8, 10-13, 15-22, 25, 29, 30; B2's rests after the field waits. Files `scena_03.cpp`, `field_3.cpp`, `field_7.cpp`, `event_cond.cpp`, `transition.cpp` | `tools/recipes/genmelFlier.txt` played with `--env BOF3X_TEXT_SPEED=1` reaches `Scena03_GiveFlier` at recipe frame 10,359 ([`scena_sc3.md`](scena_sc3.md) 2.2); a take there loads portable | Y2b merged (it is, with PR #320) |
| **Y2d** the leader | leaf L1; frames 1, 2, 14, and the members' callers whose locals fit. Files `fishing_panel.cpp`, `field_3.cpp`, `field_4.cpp`, `field_6.cpp`, `transition.cpp` | `fishFails.txt` (stages 7 and 6, three frames in `FishingPanel_S8Leave+0x95`) and `fishFails2.txt` (stage 5, one frame) reach stage 8 (`yield-site-record.md` 3, its census of 2026-12-03); takes there load portable | Y2c merged (shared files) |

Standing answers that bound this track (the owner, 2026-12-01,
`yield-site-record.md` 6): the frame record, not a site per chain; no resume
entry is built that a take has not proved; frames 26-28 (the menu) stay not
portable until a route shows a run under the menu.

`tools/recipes/ending17.txt` (a chapter-17 craft from `dolphinBoss.DAT`)
does not stand in for the ending route: `Scena17_EnterArea` resets the part
to 1 on every area entry, so it starts chapter 17's intro, not part 3.

## 5. Order, branches and machines

1. PR #320 merges. Both tracks branch from that `main`.
2. **Track X** on a round branch, `x87/round`; each unit on its own branch
   off the round's tip, merged into it one at a time with the gate lines of
   the earlier rounds (memory: parallel rounds). One PR for the round, as
   stage D. **Track Y** as Y2b was: each unit its own branch off `main`
   (`yield/y2b-r`, `yield/y2c`, `yield/y2d`) and its own PR, so a yield unit
   can land without waiting for the rewrite.
3. **Machines.** The desktop: X0, X1 to X4 (the hosted fuzz is the i686
   Windows build), the i686 halves of track Y's gates. The laptop: track Y's
   builds and takes, the Linux routes of each X wave. The Pi: X0-p, and each
   X wave's ARM64 codegen check.
4. Proof runs on a quiet, hands-off machine, one game at a time, a runner
   that ends a game by exact PID at any `FATAL:` line (stage D's lessons).

## 6. For the owner

Calls this outline needs before or during the round. None blocks X0 except
where named.

- **X1. What the rewrite's C++ compiles to in the 32-bit build.** The i686
  toolchain sets no `-msse2` or `-mfpmath` (`cmake/i686-llvm-mingw.cmake`),
  so its `double` arithmetic is x87 under the game's `0x027F`: a rewrite
  fuzzed there passes partly because it is still x87. The x86-64 and ARM64
  builds compute in SSE2 or NEON doubles (`FLT_EVAL_METHOD` 0), the wide
  exponent apart. Options: (a) the shadow suite also runs a second hosted
  build with the rewritten files under `-msse2 -mfpmath=sse`, so the fuzz
  proves the semantics the other targets run, and the player's i686 build
  stays as it is; (b) the player's i686 build moves to SSE2 too (its
  minimum processor rises to SSE2's); (c) the i686 build only, relying on the
  routes on x86-64 for the rest. Recommended: (a). Needed by X0-c.
- **X2. The x87-only blocks in the platform layer** (the exe host, the stack
  watch): left as x86-only behind an architecture test, as X0-w would
  propose. They are not the game's arithmetic.
- **Y1. A route that plays the ending.** L8 and site 28 need a run that wins
  the last fight. A new recording from the owner, or a crafted save in the
  last area with the party raised, is the likely path; until then both stay
  "built, never taken".
- **The release path stays as written:** after this round, macOS ARM64 (I73),
  which also needs the 17 seams of section 1; then the next beta, whose
  release run signs the first based PE (stage D call 9).

## 7. Not verified

- The waves' sizes and splits are a plan. No block has been read for how hard
  its rewrite is; `d3d.cpp`'s 26 may need two agents.
- That every function holding an x87 block is covered by a shadow group: X0-m
  measures it. A function with no group needs its fuzz first.
- That `-ffp-contract=off` and `-fsigned-char` move no byte on x86: expected
  (no FMA without `-mfma`; `char` is signed on x86), not run.
- clang's contraction default on ARM64 (probes 6, not measured there); the
  flag settles it either way.
- Whether any rewrite can match x87's wide-exponent intermediates on SSE2 and
  NEON for every input the game gives; the fuzz decides, block by block.
- That the yield units' files and track X's stay disjoint after X0-m: a
  helper header shared by both would break it, and would be named there.
- A route that wins the ending exists in no recipe today.

## 8. The round as run

The record of what was launched and merged, and the open lanes of each
machine. Sections 1 to 7 are the outline as staged on 2026-12-04; where this
section disagrees with them, this section is the later reading.

### 8.1 Where the round stands (2026-12-05)

PR #320 merged (`d25140cc`). The round branch `x87/round` was cut at its head
`9d82f217` and holds `main`'s merge. Wave X0 was launched on the desktop the
same day: six units, each in a worktree under the desktop's
`D:\bof3x-runs\x87`, each on a branch `x87/X0-<letter>` (local to the desktop
until merged here).

| Unit | State | Merged as |
|---|---|---|
| **X0-l** the census | merged | `40e1a919`, `066f4ce0` |
| **X0-w** the control word | merged | `26120679` ([`x87-control-word.md`](x87-control-word.md), DRAFT) |
| **X0-f** the flags | merged on the owner's call (2026-12-05: merge, and prove it with the routes); **the proof is owed** (8.2) | `a0483392` |
| **X0-c** the conversions | merged | `555098b3` (`src/game/platform/x87_convert.h`) |
| **X0-m** the map | merged | `2c97baa7`, `f1e79c6c` (`analysis/x87_blocks.tsv`, `tools/x87_blocks.py`; its `--check` reads the census's `long_double` rows: 25 files, 229 uses) |
| **X0-r** `Math_Ratan2` | merged | `2193deb8` (`src/game/platform/gte_fuzz.cpp`, group `gte_ratan2`) |
| **X0-p** the Pi's script | merged (the Pi, PR #326) | `1da36db6` (`linux_tree.py --target`, `--codegen`) |

Wave X1 is merged and closed (8.6); the Pi's ARM64 check of it passed (8.3).
Wave X2 is merged and closed (8.8): its three units, the helpers moved
into the header and the extended edge seeds; the Pi's ARM64 check of it
passed. Waves X3 and X4 are not started. Track Y runs on the laptop (8.3): Y2c and Y2d are in
`main` (PR #327, PR #330) and in this branch; Y2b-r's record is on this
branch.

### 8.2 What X0 has found so far

- **The `long double` count is 25 files and 229 uses, not 27 and 89** (X0-l;
  `python tools/width_census.py --counts`, `long_double_live`,
  `long_double_live_files`). Section 1's number was a `grep`: its 89 are 77
  spellings in code and 12 in comments, and it does not see the 120 uses of
  the file-local `LD` alias or the 32 `L`-suffixed literals.
  `src/game/effect/rest_4f.cpp` and `src/game/platform/psx_gte_float.cpp`
  name the type only in a comment, so the files with `long double` and no x87
  asm are 10, not 12. `--check` refuses a new use; `--list long_double`
  lists them. The regenerated `analysis/width_census.tsv` also drops 13 sites
  that stage D's late POSIX removals had left stale in it.
- **The i686 build already computes `double` in SSE2** (X0-w, section 6 of
  its record; read again by the coordinator: `i686-w64-mingw32-clang++ -dM
  -E` defines `__SSE2__` and `__SSE2_MATH__`). So section 6's call X1 rests
  on a wrong premise: the hosted fuzz on i686 runs the arithmetic the 64-bit
  builds run, and no second hosted build is needed for `double`. X0-c and
  X0-r compare against `-mfpmath=387` instead and report what is left of the
  call.
- **Capcom's game code writes the control word nowhere** (X0-w, a capstone
  sweep of `.text`): the ambient `0x027F` is the runtime's
  `_controlfp(_PC_53)`, and `_ftol` (`0x5B9550`) sets chop for its one
  `fistp`. The game has no `frndint`; its direct `fist`/`fistp` round to
  nearest under the ambient word.
- **13 of the 14 game-code control-word blocks are our hosted-shadow
  scaffolding** (they set the word around Capcom's clone in a `SelfTest`);
  they mean nothing off i386.
- **`effect_kind_80.cpp:79-84` differs from Capcom's order** (X0-w, section
  3.2 of its record): our asm sets chop before the subtract; Capcom's code
  subtracts to nearest and then calls `_ftol`. A probe gives 160 against 159
  for one input pair. Whether the game reaches such inputs is reasoned as
  rare, not measured. It is a latent difference that is in no ledger: wave
  X2 rewrites the block in Capcom's order; it is D445 in
  [`known-defects.md`](known-defects.md).
- **`-ffp-contract=off` moves code on x86; `-fsigned-char` does not** (X0-f,
  merged). The gate said 0 differ. Measured: 15 i686
  objects (`codegen_same.py`) and 41 based x86-64 functions
  (`--by-function`) differ, every one from the contract flag (each object
  rebuilt with `-fsigned-char` alone matches the base). clang 22's default
  is `-ffp-contract=on` on i686, x86-64 and aarch64: `a*b+c` is an
  `llvm.fmuladd` until instruction selection, so with `off` the optimiser
  vectorises and schedules differently. X0-f's reading is that it is shape
  only: no fused instruction on either side, and a probe finds no `a*b+c`
  that the base folded at compile time (LLVM folds `fmuladd` with one
  rounding, the one way the default could have changed a value on x86).
  **No run proves it yet.** The owner's call (2026-12-05): merge, and prove
  it with the routes. Owed at this tip, on a quiet machine: the shadow
  suite, and the ten state-hash routes on i686 and on the based x86-64 exe
  against `refs\win64-narrow`; the laptop's based ELF against its
  references. If a route differs, the flag comes off x86. Also measured: `char` is
  unsigned on aarch64-linux-gnu only; aarch64 emits `fmadd` by default; the
  flags reach every target of the project's own sources and neither SDL3
  nor Dear ImGui (minimp3 takes them, compiled inside `src/audio/mp3.cpp`).
  Later waves compare against this tip's build, not `9d82f217`'s.
- **The conversion helpers** (X0-c): `Ftol` / `Ftol64` (`_ftol`, read from
  its bytes), `Fistp16/32/64` and `Frndint` under a `Round` parameter, from
  the double's bits in integers alone (no asm, no `long double`, no
  floating arithmetic). Fixed answers on every target
  (`x87_convert.cpp`) and an i686 sweep against the x87 instructions and,
  hosted, Capcom's own `_ftol` (`x87_convert_fuzz.cpp`,
  `BOF3X_SHADOW=x87_convert`): 0 mismatches in 28.0 M comparisons; the
  based x86-64 exe's fixed answers 0 mismatches; the same digest from the
  default build and from `-march=i686 -mfpmath=387`. For ARM64 it is
  compiled and linked only (no aarch64 sysroot in the desktop's WSL): **the
  run is the Pi's** (8.3).
- **Every float-to-integer conversion in the game's code is `_ftol`'s**
  (X0-c's survey): the 18 `fistpll` blocks of ours are all its sequence, and
  of the 21 `fist`/`fistp` a linear sweep of `BOF3.exe` shows, 16 are
  jump-table bytes and 5 are the MP3 decoder's. X0-w's record says the 21
  round to nearest in game code; X0-c's reading of each address is the
  later one, and the record carries the correction.
- **The map** (X0-m): 111 blocks by class: 54 arithmetic, 26 copies
  (`fld`/`fstp` alone), 15 arithmetic with `_ftol`, 8 integer-to-float, 6
  `_ftol`, 1 compare, **1 transcendental** (`Math_Ratan2`'s `fpatan`). No
  `fsin`, `fcos`, `fptan`, `fsqrt` or `frndint` in any block. The waves
  hold: X1 33 in 4 files, X2 38 in 20 and 29 in 16, X3 11 in **6** files
  (section 3 says 7 and names six). All 151 `BOF3.exe` functions a block
  reaches are cloned by a shadow group that varies their inputs, but for
  `Gte_DepthRamp` and `Gte_Perspective` (the live comparison only). Nine
  functions with `_ftol` blocks are fuzzed by a whole-region harness that
  seeds no edge (the `edges:` notes): they get edge seeds before their
  rewrite. `d3d.cpp`'s 26 are one agent's. `core/sound.cpp` holds X1's
  blocks and a yield site of track Y (`:1456`): the two merge one at a
  time. `rest_3g.cpp`'s `FtolRest3g` is dead code.
- **X0-f's proof, part 1** (built at `f2fbc6e9`). `codegen_same.py`
  against `9d82f217`: i686 18 of 1134 objects differ (X0-f's 15, X0-c's two
  new objects, `inject_all`); based x86-64 `--by-function` 48 differ
  (X0-f's 41, X0-c's 6 new symbols, `InjectAll`); nothing else moved. The
  self-tests (i686 hosted, i686 exe host, based x86-64 exe host) end done,
  `x87_convert` 0 mismatches. The whole shadow suite on the i686 hosted
  build: 1340 s, 923 summary lines, each 0 mismatches, no Fatal. Of the
  code X0-f moved, the only clones of Capcom's functions are
  `Gte_NormalColor`, `Gte_VectorNormal` and `Gte_VectorNormalS`, held by
  `psx_gte_transform` (36000 rounds, 0). `layering`, DIV-0199's
  `quad_far_edge` and the renderer, audio and launcher code that moved have
  no shadow group, and the state hash sees neither pixels nor sound. **The
  ten routes on i686 and the based x86-64 exe are still owed**: they wait
  for the owner's word on a hands-off window.
- **`Math_Ratan2`** (X0-r). It computes `trunc(fl(2048 * round53(fpatan64) *
  c))`, range -2049..2049. The group `gte_ratan2` runs ours against
  Capcom's copy on 748,363 inputs for each control word, aimed at the 2049
  integer thresholds: 0 mismatches today, and it catches a
  divide-by-3.14 stand-in. Candidates were swept against the x87 sequence
  on the desktop's Ryzen 5 7600X under `0x027F`: every integer pair in
  [-32768, 32768] squared (4.3e9), 20 M random floats, and an exhaustive
  set of every float pair near a threshold (160,276 classes, the closest
  0.000847 of a 53-bit ulp from a turn). **A double-double `atan2` that
  carries its own arithmetic (no libm but `sqrt`, no `long double`, no
  fused multiply) gives 0 mismatches in every sweep and every build**
  (i686 SSE2, i686 x87 doubles, x86-64, glibc): it is X1's form. libm's
  `atan2` also gives 0 here but is the operating system's function on
  Windows, so it is refused. `fpatan` on this processor is within 0.62 of
  a 64-bit ulp and not correctly rounded; no float pair lies within 1.73 of
  a threshold, which is the margin the proof rests on (the x87's bound is
  measured, not proved; one processor swept). After the rewrite
  `move_cmds_fuzz.cpp:581`'s runs under `0x037F` and `0x007F` no longer
  apply (SSE code does not read the word): X1 drops them with the reason.
- X0-w's record lists ten calls for the owner (its section 7); they are wave
  X4's and block nothing before it.

### 8.3 The lanes of the laptop and the Pi

What another machine can take now, without waiting for the desktop. Each
lane names its branch; none touches a file a desktop unit owns.

| Lane | Machine | Branch | What | Waits on |
|---|---|---|---|---|
| **X0-p** | the Pi or the laptop | `x87/X0-p` off `x87/round` | `tools/linux_probe/linux_tree.py`'s `--target` and `--codegen`, as run on the Pi for the probes ([`x87-arm64-probes.md`](x87-arm64-probes.md) 5), brought into the tree. Gate: its x86-64 `--check` still ok; an ARM64 `--codegen` run gives the probes' 765 / 82 again (or says what moved since `428d07e0`). Its ARM64 compile line passes `-ffp-contract=off -fsigned-char` (X0-f: without them ARM64 fuses `a*b+c` and reads `char` unsigned) | nothing |
| **The Pi's ARM64 baseline** | the Pi | none (a report on the PR) | with X0-p's script, the ARM64 `--codegen` failure list at `x87/round`'s tip, kept as the list each later wave is compared against (section 2, proof 4) | X0-p |
| **X0-f on ARM64** | the Pi | none (a report) | clang's `-ffp-contract` default on ARM64, measured (section 7 says it is not), and that the tree's ARM64 compile takes `-ffp-contract=off` and `-fsigned-char` | nothing (X0-f is merged) |
| **X0-c on ARM64** | the Pi | none (a report) | the conversion helpers' fixed-answer test, built and run native on ARM64: `src/game/platform/x87_convert.cpp` with a driver that stubs `bof3::Log`, `Fatal`, `Host`, `WantsShadow` and `os::GetEnv` and calls `bof3::x87::RunSelfTest(false)` (`clang++ -std=c++20 -O2 -Isrc driver.cpp src/game/platform/x87_convert.cpp`) | nothing (X0-c is merged) |
| **The Linux tree check** | the laptop (CI runs it too) | none (a report) | `linux_tree.py --check` and the Linux build with X0-c's new files at this branch's tip | nothing |
| **Y2c** the objects | the laptop | `yield/y2c` off `main` | section 4's row: leaf L2 and its frames, proved with `tools/recipes/genmelFlier.txt`. Its own PR, as Y2b was | nothing (Y2b is in `main` with PR #320) |
| **Y2d** the leader | the laptop | `yield/y2d` off `main` | section 4's row | Y2c merged |
| **Y2b-r** | the laptop | `yield/y2b-r` off `main` | takes only: L8, site 28, frame 9 | the owner's call Y1 (a route that wins the ending); frame 9 needs only a recipe that quicksaves in a scripted field frame |
| **X0-f's Linux proof** | the laptop | none (a report) | the ten routes on the based ELF of this tip against `~/bof3x-runs/refs/linux-narrow/`: identical, or name the first differing tick and page | nothing |
| **The Linux reference check** | the laptop | none | that `~/bof3x-runs/refs/linux-narrow/` and the based ELF of `main` still give the ten routes identical, so the references are ready when wave X1 asks for them | nothing |
| **The Linux routes of a wave** | the laptop | none (a report) | section 2, proof 3, on the based ELF | wave X1 merged here (not before) |

The desktop's i686 halves of track Y's gates (`codegen_same.py`, the shadow
suite) are run on the desktop when a yield branch is pushed.

A machine that takes a lane says so on the round's pull request, and reports
there: the commands, the results, and what was not verified.

**Taken and reported so far** (PR #324's comments, 2026-12-05):

- **X0-c on ARM64, the Pi: done.** The helpers give 0 mismatches native on
  aarch64 with clang 19 (`-O2`, `-O0`, with and without X0-f's flags). g++
  14 reported 65 false mismatches: the self-test's oracle negated
  `INT64_MIN` (undefined), not the helpers. Fixed by PR #325 (`1777c997`,
  merged into this branch): 0 mismatches and no UBSan report under both
  compilers.
- **The Linux reference check, the laptop: done.** `main`'s based ELF
  (`d25140cc`) against `~/bof3x-runs/refs/linux-narrow/`: the ten routes
  identical. The references are ready for X0-f's Linux proof and wave X1.
- **X0-p, the Pi: done** (PR #326, merged into this branch). `linux_tree.py`
  takes `--target` and `--codegen`; for a target that is not x86 it passes
  X0-f's flags and refuses `--write` and `--check`. Its x86-64 `--check`: 848
  of 848 compile.
- **The ARM64 baseline, the Pi: done.** `--target aarch64-linux-gnu
  --codegen` at `1da36db6`: 848 files, 766 compile, **82 do not** (asm 65,
  type 10, name 7): the probes' 82, with X0-c's new file compiling. All 46
  files with an x87 block fail on `asm`; 19 others fail on `asm` (6 hold
  control-word blocks, two renderers through `FpuGuard`, the rest stack and
  other blocks); 17 fail for section 1's other reasons. The list by file is
  in PR #324's comments. A later wave is compared against it: a rewritten
  file leaves the `asm` rows and nothing is added.
- **X0-f on ARM64, the Pi: done.** clang's contraction default is `on`
  there; the tree's native configure passes both flags to all 880 of our
  sources and to no SDL3 or Dear ImGui source. Configure only: nothing was
  built or run on aarch64.
- **Wave X1's ARM64 check: the Pi has taken it**, to run when X1 is merged
  here. Its reading for X1: `d3d.cpp`, `music.cpp` and `gte.cpp` also fail
  on `<emmintrin.h>` (unused in the first two), so they leave the list only
  if the include goes with the asm (X1's units drop it, 8.4);
  `core/sound.cpp` stays in the list for its seams that are not x87 (the
  callee-table jump, the `ecx` entry), and the measure there is its asm
  errors going.
- **Wave X1's ARM64 check, the Pi: passed** (two reports, at `daa768b1`
  for X1-d and at `af7b9025` for the wave). `--target aarch64-linux-gnu
  --codegen`: 848 files, 766 compile, 82 do not, **asm 62, type 13**, name 7
  (the baseline: 65 / 10 / 7). Against the baseline only X1's four files
  moved. `d3d.cpp`, `music.cpp` and `core/sound.cpp` hold no asm error; what
  each still fails on is a seam of section 1 (`hook/cpu_context.h`'s
  `#error` lines, "no ecx entry", "no callee-table jump"). `gte.cpp` holds
  one asm error, `:144`'s `fnstcw` in `GetControlWord`: a control-word
  block, wave X4's, not one of X1's 33. `x87_ops.h` and `atan2_dd.h` compile
  clean for aarch64 under X0-f's flags. A compile probe only: nothing was
  built or run on aarch64, and `Math_Ratan2` was not timed there. **The
  list at `af7b9025` is the reference for wave X2's check:** X2's 36 effect
  files should leave the `asm` rows, and nothing else should move.
- **Y2c, the laptop: merged** (PR #327, `yield/y2c`). Y2d is free of its
  wait. **The desktop's i686 halves of Y2c's gate: pass** (2026-12-05,
  `922cba72` against `d25140cc`). `codegen_same.py`: 7 of 1,134 objects
  differ, Y2c's five source files and the two that hold `task_yield.h`'s
  frame table (`core/task.cpp`, `hook/task_census.cpp`); its seven other
  includers are equal. `BOF3X_SHADOW='*'` on the hosted build: 927 summary
  lines, each 0, no Fatal; the plain self-test done. Not run: the exe-host
  self-test, the based builds, a suite on the base. Outputs in
  `D:\bof3x-runs\x87\y2c-scratch`.
- **Y2b-r: taken** (the laptop, 2026-12-05; [`yield-site-record.md`](yield-site-record.md)
  11). On the owner's `goodEnding.txt` at 1x: L8 and site 28 each taken and
  loaded portable in a fresh process, identical to an exact load and to the
  run it was taken in (site 28: 340 ticks against the live run; L8: 3,905
  ticks, one overlay page apart). Frame 9 is in no take: 19 recipes of
  chapters 10, 14 and 17 played with the census reach no scene step's sleep;
  they show no drift like the Myria fight's. `task_census.py` names site 12
  where Y2c's build inlines the wait (11.3).


### 8.4 Wave X1 as staged (2026-12-05; not launched)

Wave X0's desktop units are all merged; X0-p and the ARM64 and Linux
reports of 8.3 are open. Wave X1 is staged on the desktop and starts at the
owner's word. Section 3's plan holds, with what X0 found:

| Unit | Files | Blocks | Shadow groups |
|---|---|---|---|
| **X1-d** | `platform/d3d.cpp` | 26: 18 arithmetic, 5 arithmetic with `_ftol`, 3 copies; 27 functions | `d3d_draw`, `d3d_rest`, `sprt_draw`, `battle_draw`, `field_misc`, `tex_cells` |
| **X1-s** | `core/sound.cpp`, `platform/music.cpp`, `platform/gte.cpp` | 4 + 2 + 1 (`Math_Ratan2`) | `sound`, `sound_rest`, `gte_ratan2`, `move_cmds` |

- **The base is the round branch's tip**, not `9d82f217`: X0-f's flag moved
  code against that build.
- **A rewrite is `double` arithmetic operation by operation in Capcom's
  order** (`0x027F`: each x87 result rounds to 53 bits), one rounding to
  `float` at a `float` store, and `bof3::x87::Ftol` for every conversion.
  No hand-written `Ftol` copy stays in a rewritten file.
- **The fuzz first:** a block's group passes on the base, edge seeds are
  added where the group's inputs lack them, and a deliberately wrong
  rewrite must fail before the real one is accepted.
- **`Math_Ratan2`** takes X0-r's double-double form, in a file of its own,
  with X0-r's near-threshold sweep run again on the function as it stands
  in the tree. `move_cmds_fuzz.cpp:581`'s runs under `0x037F` and `0x007F`
  go, with the reason. `gte.cpp`'s two `_mm_sqrt_sd` become `std::sqrt`.
- **`core/sound.cpp:1456-1484` is track Y's** (the `TitleTaskRun` yield
  site): X1-s does not touch those lines, and a yield unit that edits
  `sound.cpp` merges before or after X1-s, not beside it.
- **The units run no route.** The routes are batched (8.5).
- **ARM64:** the desktop shows only that a rewritten file's asm errors are
  gone (`aarch64-w64-mingw32-clang++ -fsyntax-only`); the Pi's
  `linux_tree --codegen` run is the check (8.3), after X0-p.

The effect waves (X2) need what X1 settles first: the pattern for a helper
used by many functions, and the edge seeds for the nine functions whose
harness seeds none (8.2). D445 (`effect_kind_80.cpp:79`) is X2's.

Launched 2026-12-05 at the owner's word, both units on the desktop.

### 8.5 The routes are batched at the round's end (the owner, 2026-12-05)

Section 2's proof 3 (the ten state-hash routes) is not run for each wave.
The owner's call:

- **One full pass at the end of the round** (wave X4's audit): the ten
  routes on i686 and the based x86-64 exe, the laptop's based ELF, and the
  Pi's ARM64 codegen list, on the round's tip. X0-f's own routes (8.2) fold
  into that pass: they are not run alone.
- **One sample after wave X1 merges and before wave X2 launches:** `combat`
  and `field_menu` on i686 and the based x86-64 exe, against
  `refs\win64-narrow`. X1 holds `gte.cpp` and `d3d.cpp`, which are under
  everything, and X2 copies the pattern X1 sets into 67 blocks.
- **Why it is safe:** the proof of a block is its shadow group against
  Capcom's code, run by each unit as it works; the routes are the backstop
  for inputs the fuzz does not reach. **What it costs:** a difference is
  found late. It is then found by bisection: the round branch holds one
  merge for each unit and each unit commits helper by helper, so a step is
  a build and one run of the route that differed. If the end pass differs,
  X0-f's flag is one of the candidates.
- Both windows are hands-off and wait for the owner's word.
- **A one-time control-word check rides on the end pass** (the owner,
  2026-12-05). The i686 build logs the x87 control word at the entry of a
  sample of rewritten functions (`Math_Ratan2`, a `d3d.cpp` draw handler,
  `Sound_Tick`, an effect of wave X2) through a route run, behind a
  developer's switch, as `gte.cpp`'s `LiveCountWord` does for two GTE
  functions today: every reading `0x027F`, or the word, the function and the
  tick of the first that is not. It answers what the byte search of
  [`x87-control-word.md`](x87-control-word.md) 2 cannot: whether anything
  outside Capcom's code leaves another word in force while the game's
  arithmetic runs in our process. The probe is i386 asm, a diagnostic, and
  goes behind the architecture test with the other control-word blocks (wave
  X4).

### 8.6 Wave X1 as run (2026-12-05)

| Unit | State | Blocks | `asm_x87_live` |
|---|---|---|---|
| **X1-d** `platform/d3d.cpp` | merged (`x87/X1-d`, 13 commits to `e05b89b0`) | 26 of 26 in C++; no block stays asm | 111 to 85 |
| **X1-s** `core/sound.cpp`, `platform/music.cpp`, `platform/gte.cpp` | merged (`x87/X1-s`, to `5416db47`) | 7 of 7 in C++ | with X1-d's: **78 in 42 files** |

**X1-d.**

- **The pattern.** An `x87op` core in `d3d.cpp`: one x87 register is one
  `double`; each `fadd`, `fsub`, `fmul`, `fdiv`, `fimul`, `fidiv` is one
  `double` operation in Capcom's order (read with `tools/pe_disasm.py` at
  every handler: no drift from our asm was found); `fstp dword` is one
  rounding to `float`; `_ftol` is `bof3::x87::Ftol`. The per-namespace
  helper copies and the `BOF3X_FTOL` macro are gone; `<emmintrin.h>` is
  gone.
- **The x87's NaN rules are written out**, since SSE2 and ARM64 do not share
  them: a load quiets a signalling NaN (so a copy block `fld; fstp` is not a
  bit copy); with one NaN operand the result is that NaN, quieted; with two,
  a signalling memory operand loses to the stack operand, else the larger
  significand wins, and on a tie the positive one; a NaN made from two
  numbers (0 times infinity and the like) is the indefinite, sign set. ARM64
  gives a positive default NaN there, so the rule is code, not the
  processor's.
- **The six `d3d` harnesses run under `0x027F` alone** (the coordinator's
  ruling, as 8.4's for `Math_Ratan2`): they drew one of three control words
  for each round, around Capcom's clone and ours, and C++ does not read the
  word. Measured before the change, each round forced to one word: `0x027F`
  all six groups 0 mismatches; `0x007F` and `0x037F` thousands (`d3d_draw`
  4645 and 62, `sprt_draw` 13140 and 163). Round counts and seeds are
  unchanged, and every loop that uses the words fuzzes `d3d.cpp`'s functions
  alone. Capcom's game code runs under `0x027F` only
  ([`x87-control-word.md`](x87-control-word.md) 2).
- **Fuzz first.** A new group `d3d_x87` (`src/game/platform/d3d_x87_fuzz.cpp`)
  seeds NaNs of both kinds and signs, infinities, zeros, denormals and near
  values into six handlers, 40000 rounds each. Six deliberately wrong
  rewrites (SSE's NaN choice, a sum rounded to `float`, a copy without the
  quieting, ARM's positive NaN, two wrong orders) each failed at least one
  group.
- **Its gate:** the six groups and `d3d_x87` 0 mismatches; `BOF3X_SHADOW='*'`
  on the i686 hosted build 934 summary lines, each 0, no Fatal; the three
  self-tests done; `codegen_same.py` i686 8 of 1137 objects differ (its
  files), based x86-64 `--by-function` 42 differ, all in `d3d.cpp`'s object
  but for `__LINE__` constants. On ARM64 (`-fsyntax-only`, the desktop)
  `d3d.cpp` has no asm error; what is left is `hook/cpu_context.h`'s
  `#error` lines, section 1's seams.
- **At the merge, the coordinator's:** `analysis/typed_left.tsv` and
  `data_census.tsv` regenerated for the new fuzz file (27223 sites, its five
  new rows given the reason `harness`); `width_census.tsv` and
  `x87_blocks.tsv` regenerated (85 x87 blocks, 128 functions).
  `tools/tu_renames.py` learned a `#gone` line: nine rows of the
  source-layout round's rename record name helpers X1-d removed
  (`X87MulBattleDraw` and the like); the rows stay, the line says the item
  is gone, and the check fails on a marker that matches no row or whose
  item is still there. Wave X2 will need it too.
- **What the two-route sample will not see in `d3d.cpp`** (X1-d's list): NaN,
  denormal and 0-times-infinity operands; DIV-0077's and DIV-0071's paths;
  DIV-0199; `D3d_AfterDraw` (a capture only); one-texel triangles; and
  pixels: the state hash sees none, so a wrong vertex rounding that changes
  no game state is invisible to a route.

**X1-s.**

- `sound.cpp`'s four blocks and `music.cpp`'s two are `double` arithmetic
  operation by operation with the same NaN rules (`X87Nan`,
  `X87AddFloats`), `_ftol` through `Ftol`. A new group `sound_x87`: 188,978
  inputs, 0 mismatches; a wrong build gives 35,141 there. Scratch runs over
  every input (all 2^32 levels and volumes, about 6e10 for each fade): 0.
- **`Math_Ratan2`** is `Ftol((dd::Atan2(y, x).hi * 2048.0) * kInversePi)`,
  with the double-double arctangent in `src/game/platform/atan2_dd.h` (its
  table is `constexpr`: nothing runs before `main`). `gte_ratan2` 748,363
  inputs 0; X0-r's 641,104 near-threshold inputs against the function as it
  stands in the tree 0, the same integers on i686 and x86-64; the 4.3e9
  integer grid 0. **It costs about 15 times the asm** (about 0.7 against
  0.05 microseconds a call, timed on a busy machine; calls a frame not
  measured).
- `BOF3X_SHADOW='*'` without `sound` and `sound_rest`: 940 lines, 0
  mismatches at the gate word.
- **Settled 2026-12-05: the owner allowed the edit** ("restrict the control
  word"), after the byte search of `x87-control-word.md` 2. X1-s restricts
  the two files, takes the round's tip, and moves the x87 rules that
  `d3d.cpp` and `sound.cpp` each hold into one header for wave X2; it is
  merged when its whole suite passes with nothing left out. As first
  reported:
- **The open call.** `sound_fuzz.cpp` and `sound_rest_fuzz.cpp` run every
  fifth round under `0x037F` or `0x007F` and give 13 and 25 mismatches there
  after the rewrite. They are the same case as the six `d3d` harnesses, but
  the unit's edit of those two files was refused by the session's
  permissions, and the coordinator does not make an edit a unit was refused:
  it is the owner's to allow. Until then X1-s is not merged, since the whole
  suite would fail at the tip.
- One of its commits does not build alone (`d5fe0c21`; `49bc333b` mends
  it): a bisection skips it.

**For wave X2:** the pattern above; a harness that draws `0x007F` or `0x037F`
needs the same change and the same before-and-after runs; `X87Nan`,
`Indefinite` and the two-NaN choice are local copies in `d3d.cpp` and
`sound.cpp` today and move to `x87_convert.h` before X2, so 36 effect files
share one; removing a multi-line helper can rename other sites' keys in
`data_census` (its `function_start` walks back to the nearest closing brace
at column 0); `reloc_census` counts a hex literal that looks like an image
address, so a bit mask is spelled as shifts.

**Wave X1 closed (2026-12-05).** All 33 blocks are C++: `asm_x87_live` 111
to **78 in 42 files**, no X1 block left (`tools/x87_blocks.py --check`: 78
x87, 32 control-word, 121 functions). X1-s's second pass, on the round's tip
with X1-d in it:

- **`sound_fuzz.cpp` and `sound_rest_fuzz.cpp` run under `0x027F` alone**
  (the owner's word). Only the word selection changed; round counts and seeds
  are as they were; no function of either loop (23 and 9) still holds x87
  asm, so none lost a round. `move_cmds_fuzz.cpp`'s log line says the same.
- **`src/game/platform/x87_ops.h`** (namespace `bof3::x87`) is the one home
  for the x87's arithmetic in C++: the register type, `Fld`, `Fild`,
  `FildQ`, one function for each of `fadd`, `fsub`, `fsubr`, `fmul`, `fdiv`,
  `fdivr`, `fimul`, `fidiv`, `fchs`, then `Fstp` and `Ftol`, with the NaN
  rules of X1-d above written from the bits. `d3d.cpp` and `sound.cpp` use
  it; their local copies are gone. The two files' rules were compared and
  did not differ in any case. The header against the real x87 under
  `0x027F` (six operations with and without `fchs`, `fidiv`, the fade's
  step; 450 operand values of every NaN class): 2,439,900 inputs, 0
  mismatches, built for i686 and for x86-64. `d3d.cpp`'s i686 object is
  byte for byte the same before and after the move.
- **The gate, on that merged tree:** the twelve groups each 0 mismatches;
  **`BOF3X_SHADOW='*'` with nothing left out**: 952 s, every summary line 0
  at the gate word, no Fatal (the only counts above 0 are `gte_ratan2`'s
  logged runs under the two words the game does not set); the three
  self-tests done (`x87_convert` 24.0 M comparisons against the x87, 0).
  At the merge the coordinator regenerated the censuses and the map; every
  python step of `checks.yml` passes.
- **`Math_Ratan2`'s cost, timed again** (a million calls, three runs, one
  other game process on the machine): about 0.57 microseconds a call
  against 0.037 for the asm, 15.6 times, the same on i686 and x86-64. How
  many calls a frame makes is not measured.
- **Not verified:** anything run on ARM64 (the header and `atan2_dd.h` are
  compiled there, not run; the Pi's codegen check of the wave is its lane);
  the Linux build of the tip; the tip itself was not built again after the
  merge (it is X1-s's tested tree with regenerated tables and docs on top).

**The two-route sample of 8.5: identical** (the desktop, 2026-12-05). The
round tree built at `af7b9025`, the references' conditions (the install
`orig6\home`, `BOF3X_OPT=none BOF3X_LAYERING=0 BOF3X_SCALE=2`, the skip
list, `--no-front`, no music log), `statehash.py diff` against
`D:\bof3x-runs\sd\refs\win64-narrow`:

| Route | Build | Result |
|---|---|---|
| `field_menu` | based x86-64 | identical, 1,409 ticks |
| `field_menu` | i686 exe host | identical, 1,409 ticks; identical to the x86-64 run |
| `combat` | based x86-64 | identical, 2,561 ticks |
| `combat` | i686 exe host | identical, 2,625 ticks; identical to the x86-64 run on its 2,561 |

Every run: rc 0, no `FATAL` line, no compiler seen. **Not a clean window
for one run:** another session's game started about 50 s before the i686
`field_menu` run ended. A busy machine has given false differences before
and no false match, so the result is read as good; it was not run again.
Not covered: 8.6's list of what the sample cannot see. Outputs in
`D:\bof3x-runs\x87\coord-scratch\sample\sh`.

**Next:** wave X2 (8.7), launched.

### 8.7 Wave X2 as staged (2026-12-05; launched the same day)

Launched 2026-12-05 at the owner's word, after wave X1's two-route sample
(8.6: identical): three units on the desktop, branches `x87/X2-a`, `X2-b`,
`X2-c` off `bb22bc68` (local to the desktop until merged here).
Section 3 planned two agents; the map and X1's experience make it three,
with disjoint files:

| Unit | Effect kinds | x87 blocks | `long double` functions | Needs edge seeds first |
|---|---|---|---|---|
| **X2-a** | `0x09` to `0x44`, with `effect_kind_18*` (10 files) | 21 | 26 | `EffectKind01_Draw`, `EffectKind10_Run`, `EffectKind18Sub0D_DrawGlow` |
| **X2-b** | `0x48` to `0x6f` (10 files) | 17 | 26 | `EffectKind69_UpdateScreenXY`, `EffectKind6F_DrawSegment` |
| **X2-c** | `0x73` to `0xb9` (16 files) | 29, and `effect_kind_80.cpp:79`'s control-word block | 16 | `EffectKind80_TrailStep`, `EffectKind8A_DrawSegment` |

67 blocks in 36 files, as section 3 has it, and the one control-word block
that goes with its helper. What the units are told beyond X1's rules:

- **`x87_ops.h` is the way to write the arithmetic**, and no unit edits it:
  an instruction it lacks is written and tested against the real x87 in the
  unit's own file, and the coordinator moves it into the header at the
  merge.
- **Capcom's instructions are the source of truth, not our asm and not our
  `long double` C++.** Under `0x027F` an `LD` expression is the header's
  calls operation by operation only if its operands are what Capcom loaded:
  each constant is checked against the disassembly. An `L`-suffixed literal
  that is not exactly a `double`, or one of the x87's built-in constants
  (`fldpi` and the like, a 64-bit significand until the next operation
  rounds), stops the unit on that function: the header holds no wider type.
- **A file with asm and `long double` is rewritten whole.** When a unit
  hands back, its files are absent from `width_census.py --list
  long_double` and `--list asm:x87`.
- **Edge seeds first** for the seven functions above, in a fuzz file of the
  unit's own; for every function, a deliberately wrong version that some
  group catches.
- **D445 is X2-c's:** the fuzz is seeded so that it fails on today's block,
  then the block is rewritten in Capcom's order.
- The control-word ruling of 8.6 stands for a fuzz file whose functions are
  all one unit's.

After X2: wave X3 (11 blocks in 6 files; 33 `long double` functions in 10
files with no asm) and wave X4 (the control word, the one-time check of 8.5,
the audit and the end pass).

### 8.8 Wave X2 as run (2026-12-05)

| Unit | State | Files | Its edge fuzz |
|---|---|---|---|
| **X2-a** kinds `0x09` to `0x44` | merged (`x87/X2-a`, 20 commits to `e9b9d202`) | 10, none left as it was | `effect_x2a` (`EffectKind01_Draw`, `EffectKind10_Run`, `EffectKind18Sub0D_DrawGlow`; 60,000 rounds) |
| **X2-b** kinds `0x48` to `0x6f` | merged (`x87/X2-b`, 23 commits to `7892849a`) | 10, none left | `effect_x87b` (`EffectKind69_UpdateScreenXY`, `EffectKind6F_DrawSegment`; 80,000 rounds) |
| **X2-c** kinds `0x73` to `0xb9` | merged (`x87/X2-c`, 19 commits to `4a439a88`) | 16, none left | `effect_x87c` (13 functions; 78,000 rounds) |

**All 67 blocks are C++.** At the three merges: `asm_x87_live` 78 to **11**
(wave X3's), the control-word blocks 32 to 31 (`effect_kind_80.cpp`'s went
with its helper), `long double` 229 uses in 25 files to **86 in 10**
(`tools/x87_blocks.py --check`: 11 x87, 31 control-word, 24 functions). No
function met an x87 built-in constant or a wide-exponent intermediate, so
none was left.

- **The pattern held.** Every function was read from Capcom's instructions
  and written as `x87_ops.h`'s calls in that order. Where our `long double`
  C++ had drifted from Capcom's operand order, the rewrite follows Capcom:
  kind `A0`'s `Offset` (`fild; fsubr / fadd m32`, written `F - I` / `I + F`
  before), `A0`'s and `B9`'s trail (the constant at `0x5C41B8` read as a
  memory operand at each use, not once), `2D_Start`'s scale (`fmul`, plain
  `double` before).
- **D445 fixed** (it was D444 until `main`'s PR #329 took that number).
  X2-c's fuzz on the tree before the rewrite: `EffectKind80_TrailStep`
  mismatched in 5,345 of 6,000 rounds; after it, 0 in 78,000.
- **D446, found by the same run:** `EffectKindAE_Start`'s `long double`
  subtraction did not give Capcom's bits on 40 NaN rounds. The rewrite fixes
  it ([`known-defects.md`](known-defects.md)).
- **The compare** (the round's only `fcomp` block, `effect_kind_80.cpp`'s
  `FcompSame` in `DrawTrail` `0x4875C0`): Capcom's code reads only C3
  (`fnstsw ax; test ah,0x40`). An unordered compare sets C3, so a NaN counts
  as equal, and a point whose x and y are both equal or NaN is skipped. A
  probe of 432,964 pairs against the real `fcomps`: 0 mismatches, i686 and
  x86-64. X2-a met four more compares in the `long double` code (`test
  ah,1`, below or unordered; `test ah,0x41`, below, equal or unordered) in
  kinds `3d`, `43` and `44`.
- **Each unit's gate, on its own branch:** its groups 0; `BOF3X_SHADOW='*'`
  with nothing left out, every summary line 0 but `gte_ratan2`'s two logged
  words; the hosted, i686 exe-host and based x86-64 exe-host self-tests
  done; `codegen_same.py` i686 showing its files and its fuzz alone, based
  x86-64 `--by-function` its objects alone; ARM64 `-fsyntax-only` (the
  desktop) 0 errors in its files.
- **Wrong versions.** Every function failed some group for a wrong operation,
  operand order or sign; the tables are in the units' reports
  (`D:\bof3x-runs\x87\coord-scratch\x2a_report_notes.md`, `x2b_`, `x2c_`).
  **Not caught by any group**, since the functions' older groups seed no x87
  edge: an integer rounded to `float` before a lone `fild; fadd; fstp`, C
  `float` arithmetic at some one-operation sites, an int32 truncation for
  `_ftol` at `DrawGlow`'s screen position, two compare tests where y never
  equals the integer. The units argue most are equal on the values the game
  can give; none is proved. **The owner's word (2026-12-05): extend the
  edge-seeded fuzz to them.** That is unit X2-e, running.
- **Helpers the header lacked** were written and probed in the units' own
  files: `Fiadd` (five copies), the register `Fadd` / `Fsub` and `FaddP`,
  three compare helpers, and pointer-operand overloads. Unit X2-h, running,
  moves them into `x87_ops.h` with the generated code unchanged.
- **At the merges, the coordinator's:** the censuses and the map
  regenerated; `typed_left.tsv` took 11 rows for `effect_x87c_fuzz.cpp` and
  one changed row (`effect_kind_51.cpp`'s `Jump`). On the merged tree with
  `main` in it (`24f1fd89`): both widths build, PR #329's frame gate passes,
  every python step of `checks.yml` passes, the plain and exe-host
  self-tests are done, the three edge groups are 0.
- **`main` was merged three times during the wave** (Y2c with PR #328's
  recipes, PR #329, Y2d). PR #329's frame gate needed one row regenerated:
  minimp3's `mp3dec_decode_frame` is 17,448 bytes in this tree against
  `main`'s 17,396 (it runs on the pump's own stack; the cause, most likely
  X0-f's `-ffp-contract=off`, was not confirmed).
- **A slip of the coordinator's:** the first merge was built in the tree
  the units compare against (`round\build`) for about four minutes. The
  tree was put back at `bb22bc68` and rebuilt, the two units still running
  were told, and both ran `codegen_same.py` again after it. A stale object
  of `effect_x87c_fuzz.cpp` stayed in that build folder and shows as `GONE`
  in their lists. Merges are built in `D:\bof3x-runs\x87\rtip` since.
- **The map was wrong in one row:** `EffectKindA7_DrawGlow` is cloned in
  `rest_3f`, not `effect_4e`.
- **The whole suite on the merged tip** (`24f1fd89`'s code: the three units
  with `main` through PR #330), `BOF3X_SHADOW='*'` with nothing left out:
  939 summary lines, each 0 but `gte_ratan2`'s two logged words; no Fatal.
- **X2-e, the edge seeds: merged** (`x87/X2-e`, `6416b877`). A new group
  `effect_x2e` (`src/game/effect/effect_x2e_fuzz.cpp`) clones `DrawBeam`
  `0x475390`, `6B_Scatter` `0x475F20`, `RingDraw` `0x476A00`, `Crash`
  `0x4FE920`, `DrawRays` `0x5020C0` and `DrawTrail` `0x5073D0`, 8,000 rounds
  each, with edge floats written by the projection stand-ins. **No group
  failed on the tree as it stands**, and every item of the three units'
  uncaught lists ended one of two ways:
  - **Caught** (the wrong version fails `effect_x2e` where the function's
    older group gave 0): `CentreQuad` and `Offset` with a `float`
    intermediate (1,726 and 4,314 of 8,000 rounds), `DrawBeam`'s dx as SSE
    with both ends NaN (74), `RingDraw`'s middle rounded to `float` (2,385),
    `Crash` with the subtraction's sign turned (7,548), `6B_Scatter`
    converting the 53-bit y for the stored float (505). The three pairs of
    wrongs that had gone into one build each fail alone, and the `fild`s no
    wrong build had tested fail a sign-lost version.
  - **Not reachable, read from the disassembly:** the operand is an
    `.rdata` constant (8.0 at `0x5C41CC`, 1.0 at `0x5C41B8`, 2.0 at
    `0x5C41C0`, and the like), a `movsx` word, a byte, or a `sar eax,0xc`
    result of at most 2^20, so the C `float` form is the same function on
    the whole domain; `DrawGlow`'s screen position is bounded by the cull
    before the conversion (`0x4FF69B..0x4FF6F6`); the two compare tests
    differ only where the store writes back the word it read. The list by
    item, with addresses, is in
    `D:\bof3x-runs\x87\coord-scratch\x2e_report_notes.md`. These rest on the
    instructions read, not on a wrong build (the two compare tests were also
    run: 0).
  - Its gate: `effect_x2e` 0 in 48,000 rounds; `'*'` clean; the three
    self-tests done; `codegen_same.py` i686 shows its fuzz object and
    `inject_all.cpp` alone. One `typed_left.tsv` row at the merge.
- **The wave's ARM64 check, the Pi: passed** (at `66deec3d`, the three
  units merged; PR #324's comment). `linux_tree.py --target
  aarch64-linux-gnu --codegen`: 850 files, 803 compile, **47 do not: asm
  26, type 13, name 8** (at `af7b9025`: 82, asm 62 / 13 / 7). All 36 of
  X2's effect files left the list, for any reason. One row was added and is
  not X2's: `src/hook/task_guard.cpp` (`name`), new from `main`'s PR #329,
  on `game/task_switch.h:57`'s `#error`, the task-switch seam of section 1.
  No other row moved. A compile probe only; X2-h and X2-e were not in that
  tip. The list at `66deec3d` is the reference for wave X3's check.
- **Wave X1's Linux routes, the laptop: identical on all ten** (the based
  ELF of `109ee031`, X1 merged and X2 not, against
  `~/bof3x-runs/refs/linux-narrow/`; PR #324's comment). Run ahead of the
  end pass of 8.5, which still covers the tip with X2. The laptop's build
  found three unused leftovers of X1-d's in `platform/d3d.cpp`
  (`kPrimBytes` and `kPartBytes` at `:1209`, a `PutWord` overload at
  `:1382`): warnings `main` does not have, to remove after X2-h merges.
- **X2-h, the helpers into the header: merged** (`x87/X2-h`, 23 commits to
  `500ea0d2`). `x87_ops.h` gained `Fiadd`, the register forms `Fadd(St,
  St)` and `Fsub(St, St)` (`faddp st(1)` is `Fadd(st1, st0)`), the
  pointer-operand forms (`Fld`, `Fadd`, `Fsub`, `Fsubr`, `Fmul`, `Fdiv`,
  `Fdivr`, `Fstp`, `Dword`), and one compare primitive `FcomStatus` (C3, C2
  and C0 in the x87's bit positions) with `FcomC0` and `FcomC0C3` over it.
  `x87_ops_x2a.h` is gone. The additions against the real x87 under
  `0x027F`: 6,737,118 inputs, 0 differences, i686 and x86-64; ten wrong
  headers each caught.
  - **The code moved in 19 of the 36 files, though the brief asked for
    none.** 17 objects are byte for byte the same on i686, with `d3d.cpp`'s
    and `sound.cpp`'s. In the other 19 the compiler picks other loads and
    stores (a dword read as an integer where a `float` load was), and the
    registers, frames and branch offsets follow. The unit compared, for
    each function, the sequence of floating-point arithmetic, conversion
    and compare instructions and of call targets: none differs, on i686 and
    on x86-64 (a swapped `Fadd` was caught by the same script). That is the
    unit's classification; the proof of the functions is the fuzz below.
  - **Left local, with the reason:** the `float` compares `EqualOrUnordered`
    (kinds `48`, `51`) and `BelowOrUnordered` (`69`), since the header's
    form adds a NaN test and would change their code; helpers that
    `data_census` keys a site on (`18_sub_0d`'s `F`, `3d`'s `FAt` / `MAt`,
    `43`'s and `44`'s `FAt`, `09`'s `CopyDword`).
  - Its gate: 25 groups each 0; `'*'` clean; the three self-tests done;
    ARM64 `-fsyntax-only` 0 errors on the header and the 36 files.
- **X1-d's three unused leftovers in `d3d.cpp` are gone** (the laptop's
  finding): the two constants removed on their line, the `PutWord` overload
  marked `[[maybe_unused]]`, so no line moved. `d3d.cpp`'s i686 object is
  byte for byte the same before and after.
- **Found, not changed: 16 files hold a hand-written `_ftol` copy with the
  2^63 bound** (`9.2233720368547758e18`), the form X0-c's report gives a
  latent band near 2^63: `effect_gte.cpp`, `effect_kind_18_sub_17.cpp`,
  `_18_sub_44`, `_18_sub_45`, `_18_sub_59`, `_18_sub_5b`, `effect_kind_21.cpp`,
  `_28`, `_2a`, `_2d`, `rest_3g.cpp`, `field/event_cond.cpp`,
  `field/sprite.cpp`, `magic/kaiser_ring.cpp`, `magic_fx_4.cpp`,
  `shadow_mote.cpp`. They are plain C++ with no asm and no `long double`,
  so the map never listed them; only `effect_kind_2d.cpp` is a file of
  this wave. Proposed for wave X3: each becomes `bof3::x87::Ftol`, with its
  group as the proof.

**Wave X2 closed (2026-12-05).** The gate on the tip with every piece
merged (the three units, X2-e, X2-h, the `d3d.cpp` lines, `main` through
PR #330), built for i686 and the based x86-64 exe:

- `codegen_same.py` i686 against X2-h's own build: 2 of 1,144 objects
  differ, X2-e's fuzz object and `inject_all.cpp`.
- **`BOF3X_SHADOW='*'` with nothing left out:** 940 summary lines, each 0
  but `gte_ratan2`'s two logged words; no Fatal; no "mismatched in" line.
- The plain and exe-host self-tests done; PR #329's frame gate passes;
  every python step of `checks.yml` passes; `tools/x87_blocks.py --check`:
  11 x87, 31 control-word, 86 `long double` uses in 10 files, 24 functions.
- **Not verified:** any route on a tip with X2 (the end pass of 8.5); the
  Linux build of the tip beyond CI's job; ARM64 with X2-h's header (the
  desktop's `-fsyntax-only` alone; the Pi's check ran before X2-h); the
  based x86-64 exe's self-test on this last tip (X2-h ran it on its
  branch).

**Next:** wave X3, at the owner's word: the 11 blocks in 6 files, the 86
`long double` uses in 10 files, and, if the owner agrees, the 16 `_ftol`
copies above.

### 8.9 Wave X3 as staged (2026-12-05; launched the same day)

Launched 2026-12-05 at the owner's word: three units on the desktop,
branches `x87/X3-a`, `X3-b`, `X3-f` off `15862856` (local to the desktop
until merged here). Section 3 planned two agents; the owner added the 16
`_ftol` copies of 8.8, which makes a third. The files are disjoint:

| Unit | Files | What |
|---|---|---|
| **X3-a** | `field/mode_11.cpp` (4), `magic/eye_beam.cpp` (2), `area/area_148.cpp` (2), `area_40.cpp`, `area_45.cpp`, `area_189.cpp` (1 each) | the last 11 x87 blocks, six functions; edge seeds first, since each is fuzzed by a clone inside a whole-region harness |
| **X3-b** | `effect_kind_18_sub_17.cpp`, `_18_sub_1c`, `_18_sub_21`, `_18_sub_44`, `_18_sub_5b`, `effect_gte.cpp`, `effect_kind_34.cpp`, `_5d`, `_66`, `rest_3g.cpp` (all `src/game/effect/`) | the 86 `long double` uses, rewritten through `x87_ops.h` from Capcom's instructions; the `_ftol` copies of five of these files go with them |
| **X3-f** | `effect_kind_18_sub_45.cpp`, `_18_sub_59`, `effect_kind_21.cpp`, `_28`, `_2a`, `_2d`, `field/event_cond.cpp`, `field/sprite.cpp`, `magic/kaiser_ring.cpp`, `magic_fx_4.cpp`, `shadow_mote.cpp` | the `_ftol` copies in the 11 files that hold no asm and no `long double` |

- **The 16 files of 8.8 split in two.** `effect_gte.cpp`, `_18_sub_17`,
  `_18_sub_44`, `_18_sub_5b` and `rest_3g.cpp` are `long double` files too
  (8.8 called all 16 plain C++; these five are not), so they are X3-b's.
  `_18_sub_44` and `_18_sub_5b` each hold two copies, one on `double` and
  one on `long double`: 18 copies in the 16 files
  (`grep -rn "9.2233720368547758e18" src` at `15862856`).
- **X3-f is not a substitution alone.** For each copy the unit reads every
  caller against Capcom's instructions at its address: an argument computed
  in `float` where Capcom's code keeps 53 bits to the conversion would be
  D445's class. The map never listed these files, so the unit also ties
  each caller to its shadow group and seeds the edges the group lacks.
- **`field/event_cond.cpp` is a track Y file.** X3-f changes the one helper
  (near `:114`) and its calls, in a commit of its own. A yield branch on
  the laptop should keep off that helper until X3-f merges.
- What the units are told beyond X2's rules: `x87_ops.h` holds X2-h's
  additions and is still no unit's to edit; `_ftol` is `bof3::x87::Ftol`
  with no local copy; one wrong version at a time for every function;
  a unit that adds a file runs the Linux tree check; ARM64 `-fsyntax-only`
  on its changed files. The gate is X2's, with `BOF3X_SHADOW='*'` at the
  end and no route.
- The compare base is this tip, built for i686 and the based x86-64 exe in
  a tree detached at `15862856`.

**Lanes open for the other machines** (none blocks X3; reports go on the
round's pull request):

| Lane | Machine | What | Waits on |
|---|---|---|---|
| **The ARM64 list at `15862856`** | the Pi | `linux_tree.py --target aarch64-linux-gnu --codegen` against the list at `66deec3d`. That check ran before X2-h changed `x87_ops.h`; the desktop has `-fsyntax-only` alone for the header. No row should move; the new list is wave X3's reference | nothing |
| **`x87_ops.h` run on ARM64** | the Pi, with a driver from the desktop | the header's arithmetic has been compiled for aarch64 and never run there, and its NaN rules are what SSE2 and ARM64 do not share. X2-h's probe inputs through the header, hashed, against the same hash from an x86-64 build | the driver (not written) |
| **`atan2_dd.h` across machines** | the Pi, with the same driver | X0-r's 641,104 near-threshold inputs through `Math_Ratan2`'s C++ on aarch64, hashed, against x86-64 | the driver (not written) |
| **Wave X3's ARM64 check** | the Pi | X3-a's six files should leave the `asm` rows. X3-b's files compile there today (binary128 in software), so the compile probe says nothing of them: the check for those is that `long double` is gone | X3 merged here |
| **The Linux routes at `15862856`** | the laptop | the ten routes on the based ELF, as it ran for X1. Not required before the end pass (8.5); it would bound a later difference to one wave | nothing |
| **The Linux build's warnings** | the laptop | warnings the tip has and `main` does not, as it found for X1-d; X2's 36 files and `x87_ops.h` were not checked | nothing |

**Not verified:** nothing of wave X3 has reported.

### 8.10 Wave X3 as run (2026-12-05 to 2026-12-06)

The three units of 8.9 handed back and are merged here, one merge each
(`x87/X3-a`, `X3-f`, `X3-b`, in that order). **The tree now holds no live
x87 block and no `long double`**: `tools/x87_blocks.py --check` says 0 x87,
31 control-word, 0 `long double` files. `asm_x87_live` 11 to **0**; the
`long double` row 86 to **0**. No hand-written `_ftol` copy is left
(`grep -rn "9.2233720368547758e18" src`: nothing). The control-word blocks
are wave X4's.

- **X3-a, the last 11 blocks** (14 commits to `69188302`). `mode_11.cpp`'s
  four, `eye_beam.cpp`'s two, `area_148.cpp`'s two and the one each of
  `area_40.cpp`, `area_45.cpp` and `area_189.cpp` go through `x87_ops.h`,
  one commit each, from the instructions at each function's address.
  - **No block had drifted from Capcom's order.** `area_148.cpp`'s
    `FtolDiff` already subtracted before it set chop: not D445's case.
  - One difference of shape, same values: `WorldMap_DrawNeedle`'s y corners
    (`0x408530`). Capcom's code stores the integer as a `float` and then
    subtracts that `float`; ours subtracts the integer. The integer is at
    most about 32,900, exact in a `float`. The asm block did the same.
  - **A new group `x87_x3a`** (`src/game/platform/x87_x3a_fuzz.cpp`), the
    edge seeds, written first: `Mode11_ObjectDraw`, `EyeBeamSpark_DrawDisc`,
    `Area148_DrawBeam` and `Area40_DrawGrid` with NaNs of both kinds,
    2^24 to 2^64, and near-whole values. 0 mismatches on the asm and on the
    rewrite.
  - 13 wrong versions, each built alone, each caught. `field_e2` alone
    gives 0 for `Mode11_ObjectDraw`'s `_ftol` as an `int32` cast; `x87_x3a`
    gives 1,095. The wrong versions were run before the fuzz file's last
    cleanup and move and not again after.
  - The six i686 objects hold no x87 instruction (`llvm-objdump -d`; the
    base object of `mode_11.cpp` held 20).
- **X3-f, the `_ftol` copies of 11 files** (14 commits to `649dcaa2`).
  - **Every copy equalled `bof3::x87::Ftol`.** The bound
    `9.2233720368547758e18` is exactly 2^63 as a `double` and as a `float`.
    Measured: all 2^32 `float` patterns and 335,708,186 `double` inputs, 0
    differ, i686 and x86-64. The band X0-c's report named belongs to the
    `long double` spelling alone (X3-b's files).
  - **Every caller already passed Capcom's argument** (the difference at
    53 bits in `EffectKind28_DrawBeam` and `2A_DrawBeam`, the stored `float`
    in `EffectDrops_Launch`): no defect, no answer changed. The rewrite is
    the argument chain through the header.
  - **Two new groups, `effect_x3f` and `magic_x3f`.** `effect_2a`,
    `effect_1d`, `magic_s30`, `battle_items` and `field_frame` never draw a
    `float` of 2^31 or more, the only band where `_ftol` and an `int32`
    cast differ, so that wrong version gave 0 there. With the new groups it
    is caught in the nine functions where it can differ.
  - The two ring functions (`EffectKind18Sub45_DrawRing` `0x512040`,
    `Sub59_DrawRing` `0x512D30`) cannot reach that band: their operands are
    bounded below 2^31 by the instructions before the conversion. Their
    operand-order and `float`-sum wrongs are caught by `effect_6c`.
  - `field/event_cond.cpp` (a track Y file): one commit, `4f5d1301`, the
    include, the helper, and its two calls in `Sprite_ProjectA`.
- **X3-b, the 86 `long double` uses** (14 commits to `9d8653ad`). The ten
  files of 8.9 through the header, from Capcom's instructions; their seven
  `_ftol` copies gone (`rest_3g.cpp`'s had no caller).
  - **The operation order of the `long double` code matched Capcom's in
    all ten files**, and no `L` literal was wrong. What was wrong was the
    type: 64 bits of significand on x86-64, binary128 on ARM64. On i686
    under `0x027F` the code already gave Capcom's bits. No x87 built-in
    constant and no wide intermediate was met.
  - **A new group `effect_x3b`** (nine clones). It also seeds the panel box
    at `0x654888`: `rest_3e` leaves that box as the game holds it, and a
    wrong integer store in `EffectKind5E_DrawPanel` gave 0 there.
  - Each function's wrong version is caught, but for five that cannot
    occur, each argued from the instructions (integer operands below 2^23,
    exact in a `float`): `DrawPatch`'s and `Sub41_DrawRings`' and
    `Sub5C_DrawPanel`'s `int32` cast, `DrawRing`'s one `float` add,
    `Sub68_Draw`'s signed `fild`.
- **The harness has one random stream for every group**
  (`scenario_harness.cpp`'s `g_rng`, never reset between groups), so a new
  group moves the seeds of every group after it. X3-b's whole-suite run
  stopped on it: `effect_x87c` drew, for `EffectKindA0_DrawTrail`, a
  `from` x of `0x800081DA`. The seed (and `effect_4e`'s, the same lines)
  adds an offset down to -0x10000 to that x; within 0x10000 of the lowest
  long the sum wraps to the top, the dots would run for 2^31 / (16 * pull)
  steps, and ours stops with a Fatal at `kMostDots` (D222's guard,
  `docs/effect_4e.md` 7). **Fixed in the two fuzz files** (`2707c04d`):
  the seed holds `from`'s x 0x10000 above the lowest long, and draws
  nothing more from the stream. Shown on X3-b's tree, where the Fatal
  repeats: with the fix, `BOF3X_SHADOW='*'` ends with 941 summary lines and
  no Fatal. The stream itself is not changed: a reset for each group would
  make the suite's result independent of order, and would move every
  group's seeds once. Left for the owner.
- **At the merges.** One conflict each for X3-f and X3-b, in
  `inject_all.cpp` (each unit added its fuzz declaration at one place):
  all kept. The i686 objects of each unit in the merged build are the
  unit's own tested objects (`codegen_same.py` against each unit's build).
  `typed_left.tsv`: 29 keys gone with X3-f's raw reads, 25 rows for
  three of the new fuzz files and the seed fix; `tu_renames.tsv`: `FtolEffect6d`
  and `FtolRest3g` gone.

**The gate on the tip with every piece merged** (`a95ed54b`; i686 and the
based x86-64 exe built):

- **`BOF3X_SHADOW='*'` with nothing left out** (at `7351dedc`, the three
  merges; the seed fix adds no draw, and its two groups were run again
  after it, each 0): 946 summary lines, each 0 but `gte_ratan2`'s two
  logged words; no Fatal. The four new groups are 0.
- The plain, exe-host and based x86-64 self-tests done, no Fatal.
- Every python step of `checks.yml` passes; PR #329's frame gate passes.
- The WSL at `a95ed54b`: `linux_tree.py --check` ok (850 files compile),
  the Linux build passes.
- ARM64 `-fsyntax-only` with X0-f's flags, by each unit on its branch: the
  changed files pass, but for `event_cond.cpp` and `magic_fx_4.cpp`, whose
  errors are in the files at `15862856` and not on changed lines.

**Not verified:**

- Any route (the end pass of 8.5).
- Anything built or run on ARM64: the Pi's check of this wave has not run.
- The moved-base self-test on this tip.
- The based x86-64 code of the changed functions against Capcom's: the
  shadow groups run on i686 alone. Each unit classified the x86-64
  differences by function and did not read every instruction.
- X3-a's wrong versions on its fuzz file as merged.

**For wave X4:** the 31 control-word blocks and the one-time check of 8.5;
`rest_4f.cpp:26`'s comment still says the arithmetic is done in
`long double`; `width_census.py --list asm:x87` lists `asm("...")` symbol
labels in fuzz files (`field_e2_fuzz.cpp:49-52` among them), which are not
x87; the docs of six groups still name the removed `Ftol16`.

### 8.11 Wave X4 as staged (2026-12-06; launched the same day)

The owner accepted the recommended answer of calls 2, 3, 4, 5, 6, 7 and 9
of [`x87-control-word.md`](x87-control-word.md) section 7 (2026-12-06). The
wave is the 31 control-word blocks, in two units with no file in common,
then the audit and the end pass of 8.5.

| Unit | What | Files |
|---|---|---|
| **X4-g** the game code | call 2: the twelve self-test blocks of six files into one i386-only header, `WantsShadow` constant `false` on every target but i386, `gte.cpp`'s `LiveCountWord` with them; the one-time control-word check of 8.5 behind a developer's switch; call 9, the unused `<emmintrin.h>`; what 8.10 left for this wave | `core/prim.cpp`, `field/map_cells.cpp`, `sprite_draw.cpp`, `sprite_records.cpp`, `platform/psx_gte_float.cpp`, `psx_gte_transform.cpp`, `gte.cpp`, `hook/detour.h`, `gpu.cpp`, `gpu_2.cpp` |
| **X4-p** the platform layer | call 3: `FpuGuard` guards the x87 word and MXCSR on x86 and FPCR on ARM64, and logs the first change it finds; call 4: the POSIX own stack carries the rounding mode with `<cfenv>` on ARM64; call 5: the POSIX stack watch reads FPCR on ARM64 and stops unless it is the default; call 6: the x86 exe hosts stop unless MXCSR is the default; call 7: the exe hosts, the stack watches and the Windows own stack x86 only behind an architecture test | `render/render_common.h`, `os/posix/own_stack.cpp`, `os/win32/own_stack.cpp`, `hook/exe_host.cpp`, `exe_host_posix.cpp`, `stackwatch_win32.cpp`, `stackwatch_posix.cpp` |

- **The proof is not a fuzz group**, since no game arithmetic changes: the
  i686 code does not move where a unit only guards a helper
  (`codegen_same.py`); ARM64 `-fsyntax-only` passes on each changed file or
  names what is left; each new check is shown passing and shown firing; the
  self-tests, the whole shadow suite, the Linux build and the OS seam host
  suite in the WSL.
- **Call 6 is the one change that can stop a run that passes today**: a
  machine whose MXCSR is not the default at start-up gets a Fatal where it
  got a log line. The unit reports the MXCSR each build reads.
- **After both merge, the coordinator's:** the audit of section 3 and the
  end pass of 8.5 (the ten routes on i686 and the based x86-64 exe, the
  laptop's based ELF, the Pi's ARM64 list, the one-time control-word
  check), in a hands-off window at the owner's word.
- **The Pi's routes.** The owner moved the saves to the Pi (2026-12-06). No
  ARM64 build runs yet: the task switch, the bind table's x86 rows and the
  exe host have no ARM64 form (section 1, "Not this round's"; I75 step 2).
  The saves wait there for that build.

**Not verified:** anything of wave X4; the Pi's ARM64 check of wave X3 has
not reported.

### 8.12 Wave X4 as run (2026-12-06): the control-word blocks

The two units of 8.11 handed back and are merged, one merge each
(`x87/X4-p` `5283106d`, `x87/X4-g` `9106ecf1`). **No game file and no
platform file holds a control-word block.** `tools/x87_blocks.py --check`:
0 x87, **6 cw**, 0 `long double`. The six are in two headers, each behind
an architecture test: two in `src/game/platform/x87_word.h` (i386 only) and
four in `src/os/fp_control.h` (x86 only). The record of both units is
[`x87-control-word.md`](x87-control-word.md) sections 9 and 10. **The audit
and the end pass of 8.5 are not run.**

- **X4-g, the game code** (12 commits to `46377239`).
  - **Call 2:** the twelve self-test blocks of six files are in
    `x87_word.h`; the files' shadow sections and `gte.cpp`'s live count
    (row 13) are behind `#if defined(__i386__)`; `WantsShadow` is a
    constant `false` on every target but i386. i686: 0 of 1,149 objects
    differ after it.
  - **Found:** the x86-64 build held an `fnstcw` in `Gte_DepthRamp` and
    `Gte_Perspective`, in a branch behind a flag x86-64 never sets. Gone
    with the guard.
  - **Call 9:** none of `gpu.cpp`, `gpu_2.cpp` and `psx_gte_transform.cpp`
    used an intrinsic. The includes are dropped and no byte moved. Section
    1's "the SSE intrinsics in `gpu.cpp`, `gpu_2.cpp` and
    `psx_gte_transform.cpp`" was stale: the three compile for aarch64 now.
  - **The one-time check of 8.5 is `BOF3X_X87CW=1`**, on the i686 build.
    It reads the control word at the entry of `Math_Ratan2`,
    `D3d_DrawPolyFT4`, `Sound_Tick` and `EffectTrail_DrawCap` (the effect of
    wave X2; kinds 48, 52 and 80 draw through it). It logs under `x87cw`:
    the first reading that is not `0x027F` with the function, the frame and
    the reading's number, and the counts at each power of two, each 60 s
    and at the end of a hosted run. Shown passing (every reading `0x027F`)
    and firing (`gte_ratan2`'s fuzz runs ours under `0x037F`; a build with
    `0x037F` set before `Sound_Tick`). Off, it is one compare a call: the
    four functions gained 5 to 9 instructions each. For a route: `--env
    BOF3X_X87CW=1` on the route's usual `tools/input_run.py` line.
  - What 8.10 left: `rest_4f.cpp`'s comment; `width_census.py` no longer
    counts an asm label on a declaration as an asm block (fuzz x87 rows 11
    to 7); five docs named `Ftol16`, not six.
- **X4-p, the platform layer** (4 commits to `84e6cc0c`). One header,
  `os/fp_control.h`, holds every read and write of the floating-point
  control state.
  - **Call 3:** `FpuGuard` keeps the x87 word and MXCSR's control bits
    (FPCR on ARM64) at the eight GPU entries, restores on every exit, and
    logs the first change for each register with the site. Its self-test
    runs first in each exe host's self-test.
  - **Call 4:** the POSIX own stack carries the rounding mode with
    `<cfenv>` on ARM64; its `#error` is gone. glibc's aarch64 `swapcontext`
    saves and restores FPCR (read).
  - **Call 5:** on ARM64 the POSIX stack watch logs FPCR and stops unless
    it is the default (`RequireDefaultFpcr`). It compiles; it has not run.
  - **Call 6:** the x86 exe hosts stop unless `mxcsr & 0xFFC0` is
    `0x1F80`. **No build stops on the desktop:** the i686 exe host, the
    moved base, the based x86-64 exe host and the Linux exe host in the WSL
    each read `0x1FA1`. A build with the rounding control set on purpose
    stops with the Fatal. DIV-0094's text names the stop.
  - **Call 7:** `SetX87` and both `fpu:` lines are x86 only.
  - ARM64, compiled to an object (`-c`): both render backends,
    `render_common.cpp`, the Windows own stack and `stackwatch_posix.cpp`
    failed on the control-word asm at the base and pass now.
- **`-fsyntax-only` does not run the assembler** (both units, and the
  Pi's probes 5 said so first): it passed the control-word asm on ARM64 at
  the base. The desktop's ARM64 statements of waves X2 and X3 by
  `-fsyntax-only` say less than they read; the Pi's `--codegen` list is the
  check, and it passed for X2 and X3.
- **The census counts a guarded block as live.** `width_census.py` has no
  notion of an `#if`, so the six header blocks are `cw`, `live`. Both units
  propose a standing for asm inside an architecture test. No tool was
  changed for it.

**The other machines on wave X3** (PR #324, 2026-12-06):

- **The Pi's ARM64 list at `97596eb8`:** 850 files, 809 compile, 41 do not
  (asm 20, type 13, name 8), from 47 at `15862856`. The six gone are
  X3-a's; no row was added. `x87_blocks.py --check` passes there.
- **The laptop's ten Linux routes:** identical to `refs/linux-narrow/` on
  `15862856` (X2) and on `a95ed54b` (X3). No warning the tip has and
  `main` lacks.

**The gate on the tip with both units merged** (`f8bae575`; i686 and the
based x86-64 exe built):

- Each unit's i686 objects in the merged build are its own tested objects
  (`codegen_same.py` against each unit's build: the only objects that
  differ are the other unit's).
- The plain, exe-host, moved-base (the image at `0xA00000`) and based
  x86-64 self-tests: each rc 0, no Fatal. Each exe host logs MXCSR
  `0x1FA1`, "its control bits the default 0x1F80 (checked, not set)".
- **`BOF3X_SHADOW='*'` with nothing left out:** 946 summary lines, each 0
  but `gte_ratan2`'s two logged words; no Fatal.
- `BOF3X_X87CW=1` over `d3d_draw`, `sound` and `effect_2f`: every reading
  `0x027F` (`D3d_DrawPolyFT4` 20,000, `Sound_Tick` 2,535,
  `EffectTrail_DrawCap` 6,000).
- Every python step of `checks.yml` passes; the frame gate passes.
- The WSL: `linux_tree.py --check` ok, the Linux build passes.

**Not verified:**

- Any route on a tip with wave X4, and the one-time check through a route
  (the end pass).
- Anything on ARM64 beyond the compiler: the FPCR arms of `FpuGuard`, the
  start-up check and the carry have not run; `os/posix/own_stack.cpp` was
  not compiled for aarch64 Linux on the desktop; `kFpcrControl`'s bits are
  from memory of Arm's layout.
- The Pi's list on this tip.
- The eight real `FpuGuard` sites in a run that draws frames: a line
  `render: FpuGuard at` whose site is not `FpuGuard_SelfTest` means a
  driver changed the state.
- The MXCSR Fatal firing on Linux; what the laptop's Linux host reads.
- The based x86-64 code of the changed functions, instruction by
  instruction: each unit classified the differences by function.

**Next:** the audit of section 3 and the end pass of 8.5, in a hands-off
window at the owner's word: the ten routes on i686 (with `BOF3X_X87CW=1`)
and the based x86-64 exe, the laptop's based ELF, the Pi's list. Then this
doc goes STABLE and PR #324 goes to the owner.

### 8.13 The end pass (2026-12-06): track X is done

Section 3's audit and 8.5's pass, on the tip with wave X4 (`3bbe308c`'s
code, built at `f8bae575`). **Every route is identical on every build, on
the three machines.**

| Check | Machine | Result |
|---|---|---|
| The ten routes, based x86-64 exe, against `D:\bof3x-runs\sd\refs\win64-narrow\` | the desktop | **10 of 10 identical** on every compared tick |
| The ten routes, i686 exe host, `BOF3X_X87CW=1`, against the same references | the desktop | **10 of 10 identical** |
| The ten routes, based ELF, against `refs/linux-narrow/` | the laptop (Radeon, DXVK) | **10 of 10 identical**; with its runs at X1, X2 and X3, identical at every wave |
| The ARM64 list, `linux_tree.py --target aarch64-linux-gnu --codegen` | the Pi | 850 files, **822 compile, 28 do not** (asm 11, type 12, name 5), from 82 at the round's start; every file named for wave X4 left the `asm` rows |
| The arithmetic headers run native | the desktop; the Pi (aarch64) | `tools/probes/x87_native_probe.cpp`: the same 22 lines on i686, x86-64 Windows, x86-64 Linux and aarch64 (below) |

- **The desktop's twenty runs:** the conditions of the references' README
  (orig6, `BOF3X_OPT=none`, `BOF3X_LAYERING=0`, `BOF3X_SCALE=2`, the skip
  list, `--no-front`, `shop` with `--slot0-hold`); one game at a time; no
  run saw a compiler; no Fatal; the references' `SHA256SUMS` pass after.
  Compared ticks: field_menu 1,409, menu_screens 1,729, combat 2,625
  (x86-64) and 2,561 (i686), shop 3,137, dragonTransform 4,289,
  cutsceneAndNue 7,361 and 7,425, whelpBoss 13,121,
  worldMapAndAreaTransition 2,113, caughFish
  3,841, masterAndManillo 5,505 (the logs: `coord-scratch\endpass\sh`).
- **The one-time control-word check (8.5): every reading `0x027F`, on all
  ten routes.** The last summary of each i686 run: `D3d_DrawPolyFT4` 71,539
  to 5,324,152 readings, `Sound_Tick` 33 million to 370 million,
  `Math_Ratan2` 1 (dragonTransform) and 169 (whelpBoss) and 0 on the other
  eight, `EffectTrail_DrawCap` 0 on all ten: no route enters kinds 48, 52
  or 80. So nothing outside Capcom's code left another word in force at
  those entries in these runs. The exe host logs no end line, so each
  summary can lag the run's end by up to 60 s.
- **`FpuGuard` in the routes:** no `render: FpuGuard at` line in any of the
  desktop's twenty logs or the laptop's ten. Direct3D 11 on the desktop's
  driver and DXVK with RADV on the laptop did not change the x87 word or
  MXCSR's control bits at a guarded site.
- **Call 6 on real machines:** MXCSR `0x1FA0` at `SetX87` in the desktop's
  route runs (`0x1FA1` in the self-tests) and `0x1FA0` / `0x1FA1` on the
  laptop's Linux host: `0x1F80` under the mask each time. The Linux host's
  x87 word is `0x037F` before `SetX87` and `0x027F` after.
- **The Pi on wave X4** (PR #324): `os/posix/own_stack.cpp` compiles for
  aarch64 and its carried mode **runs** there (a 40-line driver of the
  suite's ARM64 arm: the caller's rounding mode is carried when asked, kept
  when not; FPCR `0x0` before and after). `kFpcrControl`'s bits agree with
  glibc, the kernel's `VFP_FPSCR_CTRL_MASK` and the A72 for the trap
  enables, IDE, RMode, FZ and DN; nothing on the Pi names FIZ, AH, NEP and
  FZ16 (FEAT_AFP's and FEAT_FP16's, which the A72 lacks). AHP (bit 26) is
  writable on the A72 and outside the mask by design.
- **The native probe** (`tools/probes/x87_native_probe.cpp`, the Pi's lane
  3): fixed edge inputs (80 floats, 68 doubles, 23 integers, in every pair)
  and a fixed random stream through every entry of `x87_ops.h`,
  `x87_convert.h` and `atan2_dd.h`, and `Math_Ratan2`'s last step: 22
  groups, one hash each. `x87_native_probe.expected.txt` (2,000,000 random
  inputs a group) is what llvm-mingw clang prints on i686 and x86-64 and
  what clang 21 and g++ 15 print on x86-64 Linux; `-O0` equals `-O2` at
  200,000. A build with `-ffp-contract=fast -mfma` is refused by the probe.
  **The Pi's run passes** (2026-12-06, at `f8bd2e34`, Cortex-A72, native):
  clang 19.1.7 and g++ 14.2.0 at `-O2` each print the expected file (all
  22 groups, the whole hash `CF48A070318DFA67`); clang `-O0`, g++ `-O0`
  and g++ `-O2` equal clang `-O2` at 200,000. Built without
  `-ffp-contract=off`, clang there emits `fmadd` and the probe prints
  `REFUSED` and exits 2.
- **The laptop's six warnings** (unused definitions of the i386 shadow in
  `map_cells.cpp`, `sprite_draw.cpp`, `sprite_records.cpp` on a 64-bit
  build) are marked `[[maybe_unused]]` (`e6fdce81`). No line and no code
  moves: against X4-g's builds the only objects that differ are X4-p's four
  on i686 and its 24 functions on x86-64, as before the change. The routes
  above ran before it.
- **Two shrink-only lists the round's gate did not run failed in CI after
  wave X4 and are fixed:** `analysis/ast_casts.tsv` (two casts of the
  self-test files, `9097c7d3`) and `tools/fnptr_census.py`'s `WAITING`
  (nine findings of the same files, `a8583705`), each gone with call 2's
  guard. **A wave's gate should run `ast_cast_census.py build-x86_64
  --check` and the Linux job's census step** beside the python steps of
  `checks.yml`.

**The audit of section 3:** `asm_x87_live` 0; the `long double` row 0;
control-word blocks 6, in two headers behind an architecture test; the 46
files of section 1 compile for ARM64 in the Pi's list, but for `d3d.cpp` and
`sound.cpp`, which stop on seams that are not arithmetic (the CPU context,
the callee-table jump: [`arm64-linux-round.md`](arm64-linux-round.md) 1.3);
`BOF3X_SHADOW='*'` 946 summary lines, each 0 but `gte_ratan2`'s two logged
words (8.12); the routes above.

**Not verified:**

- The probe on any ARM core but the A72, or with any compiler but those
  two.
- Anything of the game linked or run on ARM64: the next round's
  ([`arm64-linux-round.md`](arm64-linux-round.md)).
- `RequireDefaultFpcr` and `FpuGuard`'s FPCR arm run on ARM64.
- `EffectTrail_DrawCap`'s control word in a real run: no route reaches it.
  Its shadow group does (8.12).
- A route on the tip after `e6fdce81`: the objects are shown not to move.
- The harness's shared random stream (8.10) is as it was: the owner's call.
- Track Y's remainder (Y2b-r: L8, site 28, frame 9) is not this pass's.
