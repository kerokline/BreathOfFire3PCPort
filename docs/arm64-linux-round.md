# The ARM64 Linux build: the round outline

**Status:** IN PROGRESS (2026-12-06; launched at the owner's word on branch
`arm64/round` off `main` `94537475`, wave A0 first; section 6's calls are
answered). Staged as a draft the same day, during the x87
round's wave X4, at the owner's word, so that it is on hand when that round
ends. IDEAS I75 step 2. Every count below was read at `b2e8795d` (the x87
round's tip with wave X3 merged; wave X4's two units not yet merged) unless
it names another source. The sizes of the waves are a plan, not a
measurement. Nothing here has been built or run.

**What the round is for:** an ARM64 Linux build of the tree that runs the
game on the owner's Raspberry Pi 4 and gives the 64-bit builds' state hash
on the ten routes. It is the processor half of an Android port (I75) and the
larger part of what a native ARM64 Mac wants (I73). It follows the x87 round
([`x87-yield-round.md`](x87-yield-round.md)), which removed the arithmetic
that only an x86 processor can run.

## 1. Where the tree stands for ARM64

### 1.1 What already holds

| Piece | State | Source |
|---|---|---|
| The address space | The low-memory and window probes pass on the Pi, PIE and not; a 39-bit address space; the window lands at `0x7e00000000` | [`x87-arm64-probes.md`](x87-arm64-probes.md) 2 |
| The image | Every 64-bit build is the based image since stage D: the ELF is linked PIE and every word of the game is a place in a 4 GB window. No fixed low link is asked of the system | [`wide-image-stage-d.md`](wide-image-stage-d.md) 9; [`based-image-design.md`](based-image-design.md) 2 |
| **Code words** | **Answered.** The based build writes no `jmp rel32` rows. A call through a word is `CodeFn(T, w)` -> `CodeTarget(w)`, a generated bucket table over Capcom's code range (10,088 bound VAs). The probe ran the lookup on ARM64 macOS (2.96 ns a call against 2.67 ns) | [`based-image-design.md`](based-image-design.md) 4; [`based-image-code-words.md`](based-image-code-words.md) |
| The stack rule of the task switch | `sp = base + word`, probed on x86-64 and on ARM64 | [`based-image-design.md`](based-image-design.md) 6 |
| The arithmetic | No live x87 block and no `long double` (`tools/x87_blocks.py --check`: 0 x87, 31 cw, 0 `long double`). The x87's rules are C++ in `src/game/platform/x87_ops.h` and `x87_convert.h`; `Math_Ratan2` is a double-double arctangent in `atan2_dd.h` | [`x87-yield-round.md`](x87-yield-round.md) 8.10 |
| The flags | `-ffp-contract=off` and `-fsigned-char` on every target (`CMakeLists.txt:322`) | x87 round, X0-f |
| The control word | The 31 control-word blocks get an ARM64 meaning or an i386 guard in wave X4 (running) | [`x87-control-word.md`](x87-control-word.md) 7 |

IDEAS I75 names the bind table's x86 rows as "the one design item of the
half". That text is of 2026-11-27. Stage D retired those rows for every
64-bit build, so the item is closed for ARM64 by the code-word lookup above,
with one check left: 1.3, row 7.

### 1.2 What the compiler refuses today

The Pi's last full list (`linux_tree.py --target aarch64-linux-gnu
--codegen`, clang 19.1.7, at `15862856`, PR #324's comment of 2026-12-06):
850 files, 803 compile, 47 do not: asm 26, type 13, name 8. **At
`97596eb8`, wave X3 merged (the Pi, the same day): 809 compile, 41 do not:
asm 20, type 13, name 8.** The six files that left are X3-a's. **At
`3bbe308c`, wave X4 merged: 822 compile, 28 do not: asm 11, type 12, name
5.** That list (`~/bof3x-runs/arm64_reference_3bbe308c.tsv` on the Pi) is
the one this round starts from, and A0-l commits it.

Two rows the Pi read alone show what the `asm` and `type` rows now hold,
which is no arithmetic: `field/event_cond.cpp:911`, the `#error` of a
register entry (1.3, row 4), and `magic/magic_fx_4.cpp:65`, a byte-register
`movb` / `addb` block (`invalid output constraint '+q'`; class `other`
below).

The live asm that is not arithmetic (`python tools/width_census.py --list
asm`, standing `live`, at `b2e8795d`): **63 blocks beside the 31
control-word ones**: `stack` 34 in 12 files, `other` 28 in 16 files, `fs` 1.

| Class | Files (blocks) |
|---|---|
| `stack` | `core/sound.cpp` 8, `platform/music.cpp` 6, `task_switch_i686.h` 3, `hook/stackwatch_win32.cpp` 3, `battle/battle_3.cpp` 2, `field/area_map.cpp` 2, `field/event_cond.cpp` 2, `platform/magic_080.cpp` 2, `scenario/scena_09.cpp` 2, `scena_15.cpp` 2, `magic/breath_mote.cpp` 1, `os/win32/placed.cpp` 1 |
| `other` | `task_switch_x86_64.h` 6, `field/field_6.cpp` 5, `task_switch_i686.h` 3, `field/field_4.cpp` 2, one each in `common/asm_name.h`, `core/mode_tasks.cpp`, `effect/effect_kind_06.cpp`, `effect/frame_callees.cpp`, `field/area_map.cpp`, `field/event_script.cpp`, `field/field_2.cpp`, `field/party_action.cpp`, `magic/magic_fx_4.cpp`, `menu/menu_2.cpp`, `text/text.cpp`, `hook/gapwatch.cpp` |
| `fs` | `common/image_base.h` 1 (the PEB read: Windows) |

Not every block needs an ARM64 form: some sit in an i686 arm of an
architecture test with C++ in the other arm, some are Windows-only. **Which
is which is not measured.** A0 gives each of the 63 a standing.

`tools/linux_probe/asm_by_abi.py`: 22 live x86-64 blocks, 11 written to the
Win64 rule and 11 neutral.

### 1.3 The seams, each with its `#error`

The code names most of the work itself (`grep -rn "#error" src`, the lines
that name an architecture):

| # | Seam | Where | What ARM64 needs |
|---|---|---|---|
| 1 | **The task switch** | `game/task_switch.h:57`; through it `core/task.cpp`, `hook/snapshot.cpp`, `hook/task_census.cpp`, `hook/task_guard.cpp` | A third header, `task_switch_aarch64.h`: the six entries (`Task_RunAll`, `Task_BackToScheduler`, `Task_SetStackBase`, `Task_Sleep`, `Task_Restart`, `Task_Exit`) and the three frame constants, to the five-point contract in `task_switch.h`. The `#error` names the set: `x19..x28`, `fp`, `lr`, `d8..d15` on `sp` |
| 2 | The CPU context | `hook/cpu_context.h:40`, `51`, `64`; through it `platform/magic_080.cpp`, `platform/win_main.cpp` | The program counter and stack pointer of an ARM64 signal context |
| 3 | The crash catcher | `hook/crash_posix.cpp:167` | The ARM64 registers of `mcontext_t` for the report |
| 4 | **Register entries** | "no ecx entry": `core/sound.cpp:1150`, `platform/music.cpp:697`, `717`, `842`, `scenario/scena_09.cpp:206`, `scena_15.cpp:44`; "no callee-table jump": `sound.cpp:623`, `634`, `674`; "no entry": `battle/battle_3.cpp:2191`, `field/event_cond.cpp:911`; "no tail jump": `field/field_6.cpp:2351`, `2396`; "no frame": `platform/magic_080.cpp:1026` | Each is a place where Capcom's code passes an argument in a register or jumps through a table, and ours enters through a small asm shim. 14 `#error` lines in 9 files. On ARM64 there is one calling rule and the x86-64 arm of each shows the shape |
| 5 | The placed stack | `os/posix/own_stack.cpp:28`, `os/posix/placed.cpp:19` | `own_stack.cpp`'s is wave X4's (call 4). `placed.cpp` "written for x86": the switch onto the placed stack, for `sp` |
| 6 | **The exe host** | `hook/exe_host_posix.cpp:85` | The Linux host's start-up for ARM64. The `#error` gives its reason as "the import slots' thunks, bind.h"; the based build keeps import slots as indexes `0..13` with no thunk memory ([`based-image-design.md`](based-image-design.md) 4), so the reason may be stale. Read before it is believed |
| 7 | Code words, the one check | `hook/bind.cpp`, the generated bucket table | That nothing in the based path still writes or runs an x86 instruction: `PatchBytes` on a switch of ours ([`based-image-design.md`](based-image-design.md) 5.5) and the own page's tokens |

Two more have no guard, and a third is closed ([`x87-arm64-probes.md`](x87-arm64-probes.md) 5.2):

- `core/mode_tasks.cpp`: `__builtin_setjmp` and `__builtin_longjmp`, which
  clang refuses on ARM64.
- ~~`platform/gpu.cpp`, `gpu_2.cpp`, `psx_gte_transform.cpp`: SSE and MMX
  intrinsics.~~ Closed by wave X4 (X4-g): none of the three used an
  intrinsic; the unused `<emmintrin.h>` is dropped and the three compile
  for aarch64.
- `os/posix/module.cpp:38` holds a page size of `0x1000` as a constant. The
  Pi's kernel uses 4 KB pages; a 16 KB kernel (some ARM64 systems, Android)
  does not.

### 1.4 What no machine has done

- **Nothing of ours has been linked or run on aarch64.** Every ARM64 result
  so far is a compile to `/dev/null`.
- `x87_ops.h`, `x87_convert.h` and `atan2_dd.h` have run there in the
  probe alone (`tools/probes/x87_native_probe.cpp`: x86's hashes on the
  Pi, x87 round 8.13), not in the game. `os/posix/own_stack.cpp`'s carried mode has run there
  (x87 round 8.13).
- The picture. V3DV on the Pi reports Vulkan 1.3; DXVK-native has not been
  started there ([`x87-arm64-probes.md`](x87-arm64-probes.md) 1, its Vulkan row). The SDL GPU
  backend (`BOF3X_RENDER_API=sdlgpu`, `src/render/render_sdlgpu.cpp`) is in
  the tree and has not been started there either.

## 2. What "done" means

An x86 build proves a function against Capcom's code in the hosted shadow
suite. **An ARM64 build cannot:** Capcom's code is i386 and does not run
there. So the proof is against our own 64-bit builds, which the shadow suite
and the routes already hold to Capcom's.

1. **The state hash on the ten routes**, headless on the Pi, identical to
   the 64-bit references tick for tick (`BOF3X_STATEHASH`,
   `tools/statehash.py`; the laptop's `refs/linux-narrow/` and the desktop's
   pair are the references the x87 round's end pass confirms).
2. **The arithmetic headers run native.** The inputs of the x87 round's
   probes and fuzz seeds through `x87_ops.h`, `x87_convert.h` and
   `atan2_dd.h`, hashed, on aarch64 and on x86-64: the same hash. This needs
   no game data and comes first.
3. **The takes load across.** A quicksave written by the x86-64 Linux build
   loads on ARM64 and the run goes on with the same hash, and the reverse
   (track Y's portable takes, [`yield-site-record.md`](yield-site-record.md)).
4. **The x86 builds do not move.** `tools/codegen_same.py` on i686 and the
   based x86-64 build against the round's base: a unit that adds an ARM64
   arm changes no x86 object but by a line number. The self-tests and
   `BOF3X_SHADOW='*'` stay at 0.
5. **The compile list falls to zero and stays there.** The Pi's list
   becomes a committed file with a `--check`, as `analysis/linux_tree.tsv`
   is for x86-64, and a CI job compiles the tree for aarch64.

A seam is **fully written or it stops with a `Fatal`** (hard rule 4). No
ARM64 arm returns a placeholder so that the link passes.

## 3. The waves

### Wave A0, the preparation (no ARM64 code of the game changes)

| Unit | What | Proof |
|---|---|---|
| **A0-l** the list | The Pi's `--target aarch64-linux-gnu --codegen` list at the round's base, committed (`analysis/linux_tree_aarch64.tsv`) with `--write` and `--check` for that target; one reason for each file | the Pi's run equals the file |
| **A0-c** the census | Each of the 63 live `stack`, `other` and `fs` blocks and the 14 register-entry `#error`s gets a standing: needs an ARM64 form, has C++ in another arm, or Windows only. A census row so the count is a ratchet | the table; `width_census.py --check` |
| **A0-b** the build | A `linux-aarch64` preset and toolchain file; what `cmake/linux_target.cmake` assumes of x86 (`-D__cdecl=__attribute__((ms_abi))` at `:50` and `:63` is x86 only: on ARM64 `__cdecl` is empty, as the Pi's script already sets); `tools/fnptr_census.py`'s findings read again under one calling rule; the page size from the system | the configure step passes on the Pi; the x86 builds' objects do not move |
| **A0-x** the arithmetic, native | The driver of section 2, proof 2. **Written** (2026-12-06): `tools/probes/x87_native_probe.cpp` with `x87_native_probe.expected.txt`, the same on i686 and on x86-64 Windows and Linux | the Pi prints the expected lines. **Passed** (2026-12-06: clang 19.1.7 and g++ 14.2.0, `-O0` and `-O2`, Cortex-A72) |
| **A0-r** the references | Which references the ten routes are held to, where they are, and that they are fresh after the x87 round's end pass | a note in this doc |

### Wave A1, the seams (rows of 1.3; files disjoint but for the task switch)

| Unit | Rows | Notes |
|---|---|---|
| **A1-t** the task switch | 1 | `task_switch_aarch64.h`. The model is `task_switch_x86_64.h` (317 lines) and `tools/probes/taskstack_probe.cpp`, which runs the contract with no game. The probe passes on the Pi before the header is used. Contract point 5 (control state is not saved across a switch) holds on ARM64 only if FPCR is callee-preserved in practice: say so with the ABI's text |
| **A1-c** the context and the crash catcher | 2, 3 | Small, and needed before the first run so that a fault names its place |
| **A1-e** the register entries | 4 | 14 sites in 9 files. Each from Capcom's instructions at the entry, as the x86-64 arm was. `sound.cpp` and `music.cpp` hold 14 of the 34 `stack` blocks between them |
| **A1-h** the host and the placed stack | 5, 6, 7 | `exe_host_posix.cpp` (957 lines) for ARM64, `placed.cpp`, the code-word check |
| **A1-m** the rest | the two with no guard, and what A0-c's census says needs a form among the `other` blocks | `mode_tasks.cpp`'s jump; the page size; `magic_fx_4.cpp:65`'s byte-register block; one block at a time |

Each unit's gate: its files compile for aarch64 (the list's `--check`
moves only by its files), the x86 builds do not move (proof 4), and the
x86-64 Linux build and its routes are untouched.

### Wave A2, the first link and the first run

One unit, on the Pi, one step at a time, each a stop if it fails: the link;
the start-up to the log's first line; the image mapped and the start-up
checks (the window, FPCR by wave X4's call 5); the self-test
(`BOF3X_SELFTEST_ONLY=1`); the title screen headless; one route. What
breaks here is not predictable from a compile list, so this wave has no
size.

### Wave A3, the proof and the picture

- The ten routes headless against the references (proof 1); a difference is
  bisected by tick with `tools/statehash_explain.py`.
- The takes across (proof 3).
- The pace on the Pi: frames a second headless and with a picture.
  `Math_Ratan2` in C++ costs about 15 times the asm on x86 for each call
  (x87 round, X1); the Pi's own timing is in PR #324.
- The picture: the SDL GPU backend on V3DV, or DXVK-native if it starts.
  One screenshot route against the x86-64 Linux build's.
- A CI job that compiles for aarch64 (cross, on an x86 runner, as the Pi's
  script does with a sysroot), and a release artefact only when the owner
  calls for one.

## 4. Not this round's

- **macOS (I73).** It shares waves A1 to A3's code but for the host (a
  Mach-O, its own start-up, its signal context) and the renderer (Metal by
  SDL's GPU API). Its outline follows this round's result.
- **Android (I75 steps 3 to 5):** the app, one process, the install, touch.
- **Windows on ARM64.** No target is planned ([`x87-control-word.md`](x87-control-word.md) 1.2, rows 27-28).
- **A fuzz of ARM64 code against Capcom's.** It cannot exist (section 2).

## 5. Machines

- **The Pi** builds and runs. A full compile of the tree there takes about
  34 minutes with 4 jobs at `-O0`; an optimised build has not been timed.
- **The desktop** writes the seams against the x86 builds' proof (proof 4)
  and cross-compiles for aarch64 with `-fsyntax-only`, as the x87 round's
  units did.
- **The laptop** holds the x86-64 Linux references and runs the routes that
  show the Linux build did not move.
- The owner moved the game's saves to the Pi on 2026-12-06. They wait there
  for wave A2.

## 6. The owner's calls

**Answered 2026-12-06:** the owner took each recommendation below as
written. Call 3's wait is over: the x87 round's end pass merged with PR #324
(`main` `94537475`), so A0 and A1 may both start.

1. **Where the ARM64 build is made.** On the Pi (slow, true), or
   cross-compiled on the desktop or laptop and copied over (fast, needs a
   sysroot with SDL). *Recommended:* cross-compile for the loop, and one
   native build on the Pi before the proof is called done.
2. **The picture's backend on the Pi.** *Recommended:* the SDL GPU backend
   first, since macOS and Android need it too; DXVK-native only if it starts
   with no work.
3. **Whether the round waits for the x87 round's end pass.** *Recommended:*
   A0 can start when wave X4 merges; A1 waits for the end pass, so that a
   route difference found there is the x87 round's and not this one's.
4. **How much of macOS rides along.** *Recommended:* none in A0 to A2; read
   I73's host needs when A2 has run, and decide then whether A3 takes them.
5. ~~The SSE intrinsics: plain C++, or NEON.~~ No call is left: wave X4
   found no intrinsic in use (1.3).

## 7. Not verified

- The 28 files of the Pi's list, each against a row of 1.3: A0-l's.
- Which of the 63 live asm blocks need an ARM64 form (A0-c).
- That the based path writes and runs no x86 instruction (1.3, row 7).
- That `exe_host_posix.cpp`'s reason for being x86-64 only is stale (1.3,
  row 6).
- That clang's refusal of `__builtin_setjmp` on ARM64 is of every clang
  version: read from the Pi's clang 19 alone.
- That GitHub offers an ARM64 Linux runner fit for a native CI job: from
  memory, not read; the outline assumes a cross compile.
- The sizes of the waves. The x87 round's waves ran in one to two days
  each on the desktop; nothing says these do.
