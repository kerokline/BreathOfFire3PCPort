# The ARM64 Linux build: the round outline

**Status:** MEASURED (2026-12-07; **the round is done and merged as PR #331**, `main` `c2f0ba87`. Launched 2026-12-06
at the owner's word on branch `arm64/round` off `main` `94537475`; section 6's calls are
answered; **waves A0 to A3 have run and proofs 1 and 3 pass**, section 3's
"as run" passages; what was not run is in section 3's last passage and in section 7). Staged as a draft on 2026-12-06, during the x87
round's wave X4, at the owner's word, so that it is on hand when that round
ends. IDEAS I75 step 2. Every count below was read at `b2e8795d` (the x87
round's tip with wave X3 merged; wave X4's two units not yet merged) unless
it names another source. The sizes of the waves are a plan, not a
measurement. Sections 1 and 2 are the plan as staged; section 3's "as run" passages say what was built and run.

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
**At the round's base `94537475` (A0-c, 2026-12-06): 65**: `stack` 34,
`other` 30, `fs` 1. The two new ones are wave X4's `os/fp_control.h:64`
and `:67`, the `mrs` / `msr fpcr` of its `__aarch64__` arm; the 63 are
the same blocks (compared by file, class and first statement). Beside
them, 6 live `cw` blocks. The table is the base's count.

| Class | Files (blocks) |
|---|---|
| `stack` | `core/sound.cpp` 8, `platform/music.cpp` 6, `task_switch_i686.h` 3, `hook/stackwatch_win32.cpp` 3, `battle/battle_3.cpp` 2, `field/area_map.cpp` 2, `field/event_cond.cpp` 2, `platform/magic_080.cpp` 2, `scenario/scena_09.cpp` 2, `scena_15.cpp` 2, `magic/breath_mote.cpp` 1, `os/win32/placed.cpp` 1 |
| `other` | `task_switch_x86_64.h` 6, `field/field_6.cpp` 5, `task_switch_i686.h` 3, `field/field_4.cpp` 2, `os/fp_control.h` 2, one each in `common/asm_name.h`, `core/mode_tasks.cpp`, `effect/effect_kind_06.cpp`, `effect/frame_callees.cpp`, `field/area_map.cpp`, `field/event_script.cpp`, `field/field_2.cpp`, `field/party_action.cpp`, `magic/magic_fx_4.cpp`, `menu/menu_2.cpp`, `text/text.cpp`, `hook/gapwatch.cpp` |
| `fs` | `common/image_base.h` 1 (the PEB read: Windows) |

**Each block now has a standing, read from the source** (A0-c;
`analysis/arm64_standings.tsv`, one row a block with the reason;
`python tools/width_census.py --arm64` prints them with today's lines).
`width_census.py --check` fails on a live block that has no row and on a
row whose block is gone, so the count of `needs_form` falls only when a
wave writes a form and changes the row.

| Standing | Blocks | Which |
|---|---|---|
| **needs_form** (no form an aarch64 build reaches) | **54** | A1-e 28: the 14 register entries' i686 and x86-64 arms (each pair's `#else` is the `#error` of 1.3 row 4). A1-t 12: the two task-switch headers (6 each). A1-m 14: eight `cltd; idivl` helpers in no arm (`effect_kind_06.cpp:110`, `frame_callees.cpp:40`, `area_map.cpp:393`, `event_script.cpp:83`, `field_2.cpp:113`, `field_4.cpp:167`, `field_6.cpp:149`, `menu_2.cpp:85`); the two byte-register merges (`field_4.cpp:160`, `magic_fx_4.cpp:65`); `area_map.cpp:3095` and `:3099`, naked tail jumps; `text.cpp:89`, the `in` fault; `breath_mote.cpp:726`, the padded `ret` |
| other_arm (C++ or a form in the arm aarch64 takes) | 0 | none: no x86 block today has an aarch64 arm beside it |
| windows (kept out of a Linux build) | 6 | `image_base.h:103` (its `#if defined(_WIN32) ...` at `:99`), `gapwatch.cpp:652` and `stackwatch_win32.cpp:351`, `:354`, `:411` (`linux_tree.py` WINDOWS_ONLY), `os/win32/placed.cpp:32` (`src/os/CMakeLists.txt`'s `if(WIN32)` glob) |
| arm64_form (the block is the aarch64 arm) | 2 | `os/fp_control.h:64`, `:67` |
| no_instruction | 3 | `common/asm_name.h:20` (the census reads `BOF3_ASM_NAME`'s label macro as a block), `mode_tasks.cpp:306` and `party_action.cpp:1457` (empty barriers) |

The `idivl` helpers keep Capcom's divide fault on x86. An aarch64 `sdiv`
does not trap (a zero divisor gives 0, `INT_MIN / -1` gives `INT_MIN`), so
each form must test both cases and stop, as `event_cond.cpp`'s
`Camera_EaseAngleFB` does above its `num / total`.

The census's asm classes are a first-statement reading: `field_6.cpp`'s
i686 `Scenario_CallA` / `CallB` blocks (`:2323`, `:2368`) are classed
`other` though they end in `jmp`, and `task_switch_x86_64.h`'s six read
`(empty)`, because the template's text stops at the first macro
(`BOF3_SYM`, `BOF3_TASK_*`). The standings do not depend on the class.
The classifier is left as it is: a fix changes the keys of
`analysis/width_census.tsv`.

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
| 4 | **Register entries** | "no ecx entry": `core/sound.cpp:1154`, `platform/music.cpp:697`, `717`, `842`, `scenario/scena_09.cpp:206`, `scena_15.cpp:44`; "no callee-table jump": `sound.cpp:624`, `635`, `675`; "no entry": `battle/battle_3.cpp:2191`, `field/event_cond.cpp:911`; "no tail jump": `field/field_6.cpp:2351`, `2396`; "no frame": `platform/magic_080.cpp:1026` | Each is a place where Capcom's code passes an argument in a register or jumps through a table, and ours enters through a small asm shim. 14 `#error` lines in 9 files, 28 asm blocks (an i686 and an x86-64 arm each; 1.2). On ARM64 there is one calling rule and the x86-64 arm of each shows the shape |
| 5 | The placed stack | `os/posix/placed.cpp:19` | `own_stack.cpp`'s `#error` went in wave X4 (call 4). `placed.cpp` "written for x86": the switch onto the placed stack, for `sp` |
| 6 | **The exe host** | `hook/exe_host_posix.cpp:87`, `:746` | The Linux host's start-up for ARM64. **The `#error`'s reason is stale** (read by A0-c): "the import slots' thunks, bind.h" - but no thunk is written: `Bind_ImportThunk` (`bind.cpp:507-520`) stores the function in the own page's atomic entry and returns its token. What does hold: `bind.h:100` declares `Bind_ImportThunk` under `defined(__x86_64__)` while `bind.cpp:501` defines it under `BOF3X_BASED`, so `BindSlots` (`exe_host_posix.cpp:688`) would meet an undeclared name on aarch64; and `SetX87`'s `#error` at `:746` wants its aarch64 arm (`RequireDefaultFpcr`, wave X4 call 5). The log line and comment of section 13 (`:511-513`, `:711`) still say "14-byte thunks". What else the file meets on aarch64 is the Pi's compile to say |
| 7 | Code words, the one check | `hook/bind.cpp`, `hook/detour.cpp` | **Read (A0-c): the based exe host writes no x86 instruction and maps nothing of the window executable.** The window is committed read-write (`exe_host_posix.cpp:217`, `:227`), `.stub` no access (`:374`). `Inject` and `RetargetCall` write nothing in the exe host (`detour.cpp:188-195`, `:228-232`); the word form of `PatchBytes` writes nothing in Capcom's code range (`:270-274`) and writes data bytes elsewhere; the native form writes a switch of ours with no change of protection (`:309-324`). The own page is an array of atomic pointers (`bind.cpp:245-249`); its tokens have no memory behind them. Two things for A1-h: the word form's data write raises the page to read-write-execute for the write (`detour.cpp:276`), which a system that refuses W^X would turn into a Fatal; and `WriteJmp` (`:149`) and `CloneOriginal` (`:333`) are a Fatal under `defined(__x86_64__)` only, so an aarch64 build compiles their i386 bodies (the `E9` writer) in place of the Fatal. Not reached in the exe host; the test should be `!defined(__i386__)` |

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

**The `#error`s an aarch64 build reaches** (A0-c: `width_census.py`'s
scan reads each file's `#if` arms as an aarch64 Linux based build sees
them; an arm on a macro it does not know counts as reached): 27. 22 need a
form: the 14 of row 4 (A1-e), `task_switch.h:57` (A1-t),
`cpu_context.h:40`, `:51`, `:64` and `crash_posix.cpp:167` (A1-c),
`exe_host_posix.cpp:87`, `:746` and `os/posix/placed.cpp:19` (A1-h). 5
are in Windows-only files: `exe_host.cpp:645`, `exe_window_win32.cpp:30`,
`stackwatch_win32.cpp:76`, `:318`, `os/win32/addr_window.cpp:24`. Each has
a row in `analysis/arm64_standings.tsv`, held by `--check` as the asm
blocks are.

**Forks with no `#error`, where aarch64 takes the i386 arm.** An
`#if defined(__x86_64__)` ... `#else` written when "not x86-64" meant
i686 sends an aarch64 build to the i686 text. In files a Linux build
compiles: `hook/detour.cpp:149` and `:333` (row 7), `hook/crash.cpp:234`,
`:250`, `:288`, `:309` (the report prints 32-bit registers and addresses),
`hook/crash_posix.cpp:317`, `:340` (`REG_EIP`, `REG_ESP`: no such names on
aarch64, so a compile error, row 3's). The others are Windows files
(`crash_win32.cpp:97`, `exe_host.cpp:692`, `gapwatch.cpp:542`,
`host_win32.cpp:104`, `os/win32/placed.cpp:87`, `os/win32/thread.cpp:52`).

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

### Wave A0 as run (2026-12-06, the desktop; three units off `dd1da30c`, merged into `arm64/round` one at a time)

No ARM64 code of the game changed, and nothing was built or run for
aarch64 on a real aarch64 system: each unit's last proof is the Pi's.

- **A0-c** (merge `ad251a4d`). `analysis/arm64_standings.tsv` gives each of
  the 65 live asm blocks beside the control-word ones and each of the 27
  `#error`s an aarch64 build reaches a standing read from the source
  (1.2, 1.3). `tools/width_census.py --check` holds the list: it fails on a
  block or `#error` with no row and on a row whose site is gone (shown both
  ways on a copy of the tree). `needs_form` 76 (A1-e 42, A1-m 14, A1-t 13,
  A1-c 4, A1-h 3); `other_arm` 0; `windows` 11; `arm64_form` 2;
  `no_instruction` 3. Row 6's reason is stale and row 7 was read, not run
  (1.3). Tools, the list and this doc only: no build was needed.
- **A0-b** (merge `4aed2305`). The `linux-aarch64` preset and
  `cmake/aarch64-linux.cmake`: native on an ARM64 Linux host, a cross build
  elsewhere with `BOF3X_LINUX_SYSROOT`. `__cdecl` is set per processor in
  `cmake/linux_target.cmake` (`ms_abi` on x86_64, empty on aarch64, any
  other processor stops the configure). `cmake/dxvk_native.cmake` builds
  DXVK only for the host's own processor, checks the `e_machine` of
  `BOF3X_DXVK_LIBDIR`'s libraries, and takes `BOF3X_DXVK_BUILD=OFF` (every
  object order-depends on DXVK's ExternalProject, so without it a first
  native build makes DXVK before any game file). `cmake/linux_sysroot.sh`
  makes an ARM64 sysroot when run on the Pi. **The x86 builds do not
  move:** i686 `codegen_same.py` 1,149 objects, 0 differ; the i686, x86_64
  and the WSL's `linux-x86_64` build files are the same with the roots
  written as one word; `linux_tree.py --check` ok; the WSL's build passes;
  `fnptr_census.py --check` 0 failing. Of that census's 16 waiting
  entries, the 3 `variadic` ones are System V matters that go on Linux
  ARM64 (and become real on Apple's arm64, for I73); the 13 `truncating`
  ones are LP64 width matters and stay. Each new stop was shown both ways
  with stand-in toolchains in the WSL. **Not run: any ARM64 configure.**
- **A0-l** (the merge after it). `tools/linux_probe/linux_tree.py --write`
  and `--check` take `--target aarch64-linux-gnu`; the list is
  `analysis/linux_tree_aarch64.tsv`, 28 rows, the Pi's `--codegen` word at
  `3bbe308c` put together from PR #324's comments (asm 11, type 12, name
  5). `--write` for aarch64 needs `--codegen`; `--check` without it names
  an `asm` row it cannot read and does not fail on it; a moved reason or
  count is named, not failed. The desktop, with a stand-in sysroot (the
  WSL's x86-64 glibc headers under aarch64's names, clang 21.1.8), finds
  the same 28 files and reasons; the counts are equal but for
  `crash_posix.cpp` (10 against the Pi's 14, cause not read). Each file's
  first error is a row of 1.3 or an asm block of A0-c's list. The stand-in
  is not to be trusted where aarch64's own system headers matter
  (`ucontext`, `mcontext_t`: A1-c's files). **The Pi's `--check` is the
  proof, and is pending.**
- **A0-r, the references** (a note; A0-l's reading, the two folders not
  opened again by the coordinator). The ten routes are held to two sets of
  narrow 64-bit hashes, kept and never regenerated
  ([`wide-image-stage-d.md`](wide-image-stage-d.md) WD0-x and 9.7): the
  desktop's `D:\bof3x-runs\sd\refs\win64-narrow\` and the laptop's
  `~/bof3x-runs/refs/linux-narrow/`, each with `SHA256SUMS` and a README.
  Both are fresh after the x87 round's end pass
  ([`x87-yield-round.md`](x87-yield-round.md) 8.13: at `3bbe308c` the based
  x86-64 exe and the i686 exe host are 10 of 10 identical to
  `win64-narrow`, the based ELF 10 of 10 to `linux-narrow`). **The Pi's
  runs compare against `linux-narrow`**: the same system and the same
  Linux harness, whose counts run some 25 ticks past Windows'
  ([`state-hash.md`](state-hash.md) 6). That set is copied to the Pi with
  its `SHA256SUMS` and checked there, under `orig6`'s conditions. `shop`'s
  jingle window is a known difference between machines
  ([`state-hash.md`](state-hash.md) 6).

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

### Wave A1 as run, the first three units (2026-12-06, the desktop; off `cc0eb426`, merged one at a time)

**Nothing of this has run on an ARM64 processor.** Each aarch64 arm was
compiled and assembled on the desktop with a stand-in sysroot (the WSL's
x86-64 glibc headers under aarch64's names, clang 21.1); its run is the
Pi's, with the probes named below. A1-c and A1-h wait for the Pi's real
sysroot (PR #331, the Pi's comment of 2026-12-06: 183 MB, made and
tested there).

- **A1-e, the register entries** (branch `arm64/A1-e`, 8 commits). The 14
  sites of 1.3 row 4 and `field_6.cpp`'s divide helper. Eight arms are
  C++: the six `ecx` entries forward their argument to the body,
  `Battle_StatusTint` and `ScriptFlags_Clear40` are the entry's one
  expression. Six are AAPCS64 asm from three macros in
  `src/game/register_entry_aarch64.h`: `SoundRest_g`'s three tail jumps
  through `x16`; `Scenario_CallA` / `CallB`, which keep `x0..x8` and
  `q0..q7` around `Scenario_CodeLookup` and then branch; `Cfg_Load`'s
  0x50 frame. Each C++ arm was run against the x86-64 asm arm on x86-64
  (a million calls each, 0 differ). The Pi's check of the asm arms:
  `tools/probes/register_entry_probe.cpp`.
- **A1-t, the task switch** (branch `arm64/A1-t`, 6 commits).
  `src/game/task_switch_aarch64.h`, chosen at `task_switch.h:56`: six
  naked entries to AAPCS64, the saved set `d8..d15`, `x19..x28`, `x29`,
  `x30` on the task's stack (160 bytes; `kFirstFrame` 0xA0, `kEntrySlot`
  0x98), the based rule `sp = window + word`, scratch `x9..x15` only.
  `tools/probes/taskstack_probe.cpp` now runs the tree's own switch
  header on a based window with an x86-64 and an aarch64 arm: 11 of 11
  cases on x86-64 Windows and in the WSL at `-O0` and `-O2`, and two
  planted faults are caught. The four files of 1.3 row 1 compile for
  aarch64 with no line of theirs changed. **The Pi wrote its own aarch64
  probe the same day** (branch `arm64/pi-taskstack`, not merged: it and
  A1-t's rewrite change the same file): it passes there with clang and
  g++, and measured three things this header must answer to - a signal
  handler with no alternate stack puts about 4.7 KB on the task's slice
  (the slice's size, `kStackSize` 0x8000, is not measured on aarch64;
  `BOF3X_TASKGUARD` can); GCC 14 on aarch64 ignores `naked`, so this
  header builds with clang alone, as every preset does; and FPCR is a
  global register by AAPCS64's text, neither saved nor destroyed, so the
  contract's point 5 holds as it does on x86.
- **A1-m, the rest** (branch `arm64/A1-m`, 8 commits). The seven
  `cltd; idivl` helpers take an aarch64 arm that stops with a `Fatal`
  where x86's `idiv` faults (a zero divisor, `INT_MIN / -1`: A64's `SDIV`
  gives 0 and `INT_MIN` there and does not fault) and then divides in
  C++ (`src/game/guest_divide.h`; `tools/probes/idiv_probe.cpp`:
  19,966,934 pairs against the asm on x86-64, 0 differ, the four fault
  cases a fault on one side and the `Fatal` on the other). The byte
  merges are `ldrb` + `bfi`; the naked tail jumps a `b`; the padded
  `ret` a bare `ret`; `GlyphTrap` a `Fatal` that names the original's
  faulting instruction, until the crash catcher fills aarch64's
  registers (A1-c); `mode_tasks.cpp`'s long jump is `sigsetjmp(b, 0)` /
  `siglongjmp` (`tools/probes/longjmp_probe.cpp`: the same hash as the
  builtin pair on x86-64). `os/posix/module.cpp` and `own_stack.cpp`
  take the page size from the system and refuse when it gives none.
  `tools/width_census.py` reads an asm under a preprocessor line as asm.
- **The x86 builds did not move**, each unit on its own tree: i686
  `codegen_same.py` 1,149 objects, 0 differ (three times); the based
  x86-64 build by function 0, 16 and 27 differ, each a line number or a
  path's length. The four self-tests pass on each unit's tree; the
  hosted `BOF3X_SHADOW='*'` suite on A1-e's and A1-m's (946 summary
  lines, every gated line 0).
- **After the three merges:** `analysis/arm64_standings.tsv` has
  `needs_form` 7 (A1-c 4, A1-h 3; from 76); `analysis/linux_tree_aarch64.tsv`
  has 6 files (from 28): `d3d.cpp`, `magic_080.cpp`, `win_main.cpp`
  (through `hook/cpu_context.h`) and `crash_posix.cpp` are A1-c's,
  `exe_host_posix.cpp` and `os/posix/placed.cpp` A1-h's. `reloc_census`'s
  `asm_operand` gate rose 66 to 104 on purpose (the new arms' operands).
- **What an ARM64 run can meet that an x86 run does not:** a divide by
  zero or `INT_MIN / -1` in one of the eight helpers, and a glyph index
  above the limit, end with a `Fatal` that names the place; on x86 the
  same input ends in the crash reporter. A stop both times. The ledger
  entry is DIV-0252 (the owner's call, 2026-12-06).
- **For A1-c, A1-h and wave A2:** `hook/task_census.cpp:82` knows x86's
  call encodings alone, so on aarch64 it finds no return address past
  the first (it compiles; its result is empty); `crash.cpp` and
  `crash_posix.cpp` fork on `__x86_64__` with the i686 text in the other
  arm; `bind.h:100`'s guard and `detour.cpp`'s two `__x86_64__` tests
  (A0-c); the naked arms carry no `bti c` and the macros use ELF
  relocation words (macOS wants its own); a binary marked for GCS would
  fault at the switch's `ret` onto another stack.

### Wave A1 as run, the last two units (2026-12-06, the desktop; off `d1e20b7b`, merged one at a time)

**Nothing of this has run on an ARM64 processor either.** These two units
compiled against the Pi's own sysroot (Debian 13, glibc 2.41, gcc 14's
headers; made on the Pi with `cmake/linux_sysroot.sh`, 186 MB unpacked,
sha256 of the archive `82458647...3e9d55a`), unpacked in the desktop's WSL
with clang 21.1.8; the stand-in is retired.

- **A1-c, the CPU context and the crash catcher** (branch `arm64/A1-c`,
  10 commits). `hook/cpu_context.h` reads `pc` and `sp` of Linux's
  `mcontext_t`. `hook/crash_aarch64.h` (new, no system header): `IsCall`
  (BL and BLR, the masks checked against clang's assembler),
  `EsrOf` (the kernel's `esr` record in `__reserved`), `AccessOf`
  (instruction or data abort, WnR) and `FillRegisters`, over words and
  bytes, so a probe checks them on x86-64 too. `crash_posix.cpp` and
  `crash.cpp` take aarch64 arms where they forked on `__x86_64__` with the
  i686 text in the other arm: the report prints `x0..x30`, `sp`, `pc`,
  `pstate`, `far` and `esr`, names the link register by `Where` (a leaf's
  return address is in `x30` alone), and gives the access kind from the
  syndrome where x86 reads trap 14's error code. `task_census.cpp`'s
  `AfterCall` reads the word before an aligned return address. The guard
  page under the armed stack is the system's page, not 4 KB.
  `d3d.cpp`, `magic_080.cpp` and `win_main.cpp` compile with no line of
  theirs changed. `tools/probes/crash_context_probe.cpp`: 24 of 24 on
  x86-64 (Windows, the WSL at `-O0` and `-O2`), `IsCall` over all 2^32
  words; its aarch64 half raises real signals and is the Pi's to run, as
  is `tools/linux_probe/crash_catch_test.sh`'s aarch64 modes (`udf`,
  `brk`, a raised SIGFPE). The x86-64 Linux report is unchanged.
- **A1-h, the host and the placed stack** (branch `arm64/A1-h`, 7
  commits). `exe_host_posix.cpp` compiles for aarch64: the `#error`'s
  reason (thunks) was stale since stage D, and what held was `bind.h`'s
  guard, which now takes `bind.cpp`'s test. Step 15 on aarch64 is
  `RequireDefaultFpcr` (reads FPCR, logs it, stops unless default; sets
  nothing), as wave X4's call 5 asks. The header page's `0x1000` is the
  PE image's own unit and says so. `os/posix/placed.cpp` is glibc's
  `getcontext` / `makecontext` / `swapcontext` on both processors.
  `detour.cpp`'s `WriteJmp` and `CloneOriginal` stop on every target but
  i386; the based build's `PatchBytes` word form asks read-write, not
  read-write-execute, for the two data bytes it writes (0x5C4014,
  0x5C407C), so a system that refuses W^X has nothing to refuse; i686
  asks as before. `cmake/linux_sysroot.sh` now also copies the
  processor's own include folders (`dbus-1.0/include`,
  `glib-2.0/include`), the multiarch `pkgconfig` and the development
  links SDL3 reads.
- **On the merged tip (`361f79c3`):** i686 `codegen_same.py` against the
  base, 1,149 objects, 0 differ; all 32 python steps of `checks.yml`
  pass; `analysis/arm64_standings.tsv` has `needs_form` 0 (from 76);
  `linux_tree.py --check --target aarch64-linux-gnu --codegen` with the
  Pi's sysroot: 850 files, 850 compile, `ok (0 files wait)` (from 28).
- **The first cross build of the `linux-aarch64` preset** (the WSL, the
  merged tip, the Pi's sysroot as it is today): the configure passes;
  every object of ours compiles; 44 objects of SDL3 stop on
  `dbus-arch-deps.h` and `glibconfig.h`, which the sysroot made before
  A1-h's change to the script does not hold. A1-h's experiment with
  stand-in copies of those two folders (not committed): every object
  compiles, `bof3x-launcher` links for aarch64, and `bof3x` has one
  undefined symbol, `D3D11CreateDeviceAndSwapChain` - DXVK's, which a
  cross build does not build. So the sysroot is to be remade on the Pi
  with the new script, and the first whole link is the Pi's native build.
- **The same build against the remade sysroot** (the Pi made it the same
  evening with the script at `63064121`: 242 MB unpacked, sha256 of the
  archive `37312d9e...f76d0b`, both folders in it; the round's tip
  `98b3dfba`): the list check `ok (0 files wait)`; the configure passes;
  **0 objects fail**, SDL3's included; `bof3x-launcher` links as an
  aarch64 ELF; `bof3x` fails at the link on the one symbol,
  `D3D11CreateDeviceAndSwapChain`. So the experiment's result holds with
  the real folders, and the desktop's cross loop (call 1) is whole but
  for DXVK's libraries, which are built on an aarch64 host or named by
  `BOF3X_DXVK_LIBDIR`.
- **Open at the wave's end:** nothing has run; `kStackSize` 0x8000 on
  aarch64 with the 4.7 KB signal frame; the `Fatal` stops are
  ledgered as DIV-0252 at the owner's word the same day; a `udf` at
  `GlyphTrap` would now be reported with registers, and the `Fatal` stays
  until a run shows it.

### Waves A0 and A1 on the Pi (2026-12-06, `63064121`; PR #331, the Pi's comment of 23:27 UTC)

Cortex-A72, Debian 13, clang 19.1.7 and g++ 14.2.0. **Every probe of wave
A1 passes on an ARM64 processor, at `-O0` and `-O2`.**

- The list: `linux_tree.py --check --target aarch64-linux-gnu --codegen`,
  `ok (0 files wait)`, 850 of 850 (34 min 53 s).
- A1-t, `taskstack_probe.cpp`: 0 of 11 counted lines failed. A fault on a
  slice reaches the handler and the task goes on; a task's rounding mode
  crosses the switch (contract point 5).
- A1-e, `register_entry_probe.cpp`: all 21 checks.
- A1-m, `idiv_probe.cpp`: 19,966,934 pairs, 0 differ, C++ hash `573AB329`;
  the machine's `sdiv` gives `0 r 5`, `0`, `-2147483648 r 0`, `-2147483648`
  with no fault, and each C++ fault case exits 42 (DIV-0252).
  `longjmp_probe.cpp`: `8961DF35` for both pairs.
- A1-c, `crash_context_probe.cpp`: all 44 checks, real signals included.
  `crash_catch_test.sh`: all 13 modes with g++ and with clang++; the read
  report names `x0..x30`, `sp`, `pc`, `pstate`, `far 0x10`,
  `esr 0x92000005`, "reading 0x10" and `lr` with its symbol.
- A0-b: the native configure passes; `bof3x_compile` 1206 of 1206 objects
  (44 min 20 s, 4 jobs).
- **One failure, a linker's default:** `os_tests` 597 checks, 1 failed
  (line 821, "a readable part that is not executable holds the constant").
  GNU ld for aarch64 puts `.rodata` in the code's `R E` segment (x86-64's
  binutils split them; `ld.lld` splits them on both), so the native `bof3x`
  had two `PT_LOAD`s where the cross build's keeps the constants apart, and
  "in our code" (the crash report, `task_census`) would take a constant's
  address for code. With `-Wl,-z,separate-code` the Pi's relink passes
  (599 checks, 0 failed). **Fixed on the desktop (`8b7f73c3`, `6219d44d`):** the aarch64
  link of `bof3x`, `bof3x-launcher` and `os_tests` asks for it; x86-64's
  link lines are unchanged. The Pi's relink of the game with it is owed.

### Wave A2, the first link and the first run

One unit, on the Pi, one step at a time, each a stop if it fails: the link;
the start-up to the log's first line; the image mapped and the start-up
checks (the window, FPCR by wave X4's call 5); the self-test
(`BOF3X_SELFTEST_ONLY=1`); the title screen headless; one route. What
breaks here is not predictable from a compile list, so this wave has no
size.

### Wave A2 as run (2026-12-06, the Pi, `1c72137e`; PR #331, the Pi's comments of 2026-12-07 00:54 and 01:25 UTC)

**The game runs on aarch64.** Each step passed; none needed a change to the
tree.

1. **The link.** `cmake --preset linux-aarch64 -DBOF3X_DXVK_BUILD=ON
   -DSDL_X11_XTEST=OFF`, DXVK `b1a1c99a` built native by meson: `bof3x`
   (62 MB, a PIE for aarch64, RUNPATH `$ORIGIN`), `bof3x-launcher`, DXVK's
   two libraries, `libSDL3.so.0`. 18 min 33 s on top of the compile.
2. **The start with no game data**, each line of `linux-build.sh start` by
   hand (the script fixed its preset; `BOF3X_LINUX_PRESET` names it since
   `8b7f73c3`): the ELF above 4 GB at one base from run to run, the window
   4 GB at `0x7E00000000` (not at its hint, as `x87-arm64-probes.md` 2
   found), the low fence, `Engine_Main` on the placed stack, the last line
   the data `Fatal`, exit 3, no `CRASH`. The launcher's `--check` exits 0.
3. **The self-test.** The install is the importer's, from the owner's three
   disc images (`pc-zh`, `psx-us`, `psp-eu`; 16 min 54 s; the `orig6`
   recipe). `BOF3X_SELFTEST_ONLY=1`: exit 0 in 3.4 s, no `FATAL`, no
   `CRASH`. Step 15 logs `FPCR 0x0`; the bind self-test 10,088 rows;
   snapshot, gfx_snapshot, behaviours, solo, solo battle and the quick menu
   pass.
4. **The title screen, through the SDL GPU backend only.** With DXVK the
   game stops at `D3D11CreateDeviceAndSwapChain` (`0x80004005`): DXVK
   skips the Pi 4's GPU (`V3D 4.2`, Mesa's V3DV) for the feature
   `depthClamp` and skips llvmpipe as a software driver, so **DXVK cannot
   run on the Pi 4**, and call 2's "first" is "only" on this machine. With
   `BOF3X_RENDER_API=sdlgpu`: `SDL GPU (vulkan)`, the recipe to its end,
   11 shots; frame 480 shows the logo with PRESS START BUTTON.
5. **One route.** `combat.txt`: the save loads, the recipe ends at frame
   2620, rc 0, a state hash file written.

**Not verified in this wave:** `kStackSize` 0x8000 under `BOF3X_TASKGUARD`;
the `cache/manifest.toml` hash on the Pi (`2539fb74...`) against an x86
install's, which the Pi did not read further; a window on a display (every
run was offscreen).

### Proof 1 as run (2026-12-06, the Pi, `1c72137e`; PR #331, the Pi's comment of 2026-12-07 02:29 UTC)

**The aarch64 build computes the x86-64 builds' game on the ten routes.**
References: the laptop's `linux-narrow` set (the narrow ELF at `1ee0bf5d`,
2026-12-03, `orig6`'s settings; `SHA256SUMS` passes on the Pi). Runs: the
Pi's ELF, `BOF3X_RENDER_API=sdlgpu`, `BOF3X_OPT=none BOF3X_LAYERING=0
BOF3X_SCALE=2`, the 179 skip ranges (list hash `AFD29A9A` on both sides),
headless, dummy sound. Every run ended `done`, no `CRASH`, no `FATAL`.

- **Byte-identical, 8 of 10:** combat, caughFish, field_menu, menu_screens,
  dragonTransform, cutsceneAndNue, masterAndManillo, whelpBoss (13,163
  ticks; it needs `--minutes 40` on the Pi, 12 min 52 s).
- **worldMapAndAreaTransition:** identical on all 2,113 compared ticks; the
  Pi's file holds 31 more, taken after the recipe's end before the harness
  stopped the game.
- **shop:** identical but for the jingle window of `state-hash.md` 6 (9
  pages, ticks 2672 to 2755; identical before, and on all 381 ticks from
  2756). **The window opens 40 ticks earlier on the Pi** (the laptop 2712,
  the desktop 2713) and ends in the same place. DIV-0201's transition
  follows the sound device's real time, so a slower machine placing it
  earlier fits the known cause; that cause is not proved on the Pi. A
  check of `shop` across machines reads the window from 2672.

Proof 2 (the arithmetic) passed as A0-x. Proof 4 (the x86 builds unmoved)
is the desktop's at each merge. **Open, wave A3:** proof 3 (takes across
processors), the pace, the picture against x86-64's shots, the CI job.

### Depth clip on, the device asked without depthClamp (A3-d, 2026-12-07, the desktop, `c4c4535c`)

**The Pi's finding (PR #331, its comment of 2026-12-07 03:11 UTC):** SDL's
Vulkan driver asks every device for `depthClamp` unless the caller declines
it, so on the Pi 4 SDL passed over V3DV for llvmpipe: 15.9 drawn frames a
second, where the Pi's experiment on V3DV drew 30.0.

**The change.** `render_sdlgpu.cpp` creates the device through
`SDL_CreateGPUDeviceWithProperties` with `SDL_CreateGPUDevice`'s own
properties and `SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN`
false, and every pipeline draws with `enable_depth_clip = true`. The
launcher's API probe (`gpu_probe.cpp`) asks the same question, so the
Graphics API page does not refuse a device the game takes. On every system
and driver. Direct3D 11 keeps `DepthClipEnable FALSE`.

- **By reading:** no pipeline has a depth target, and every vertex shader
  writes 0 <= z <= w with w > 0 (the scene's clamps z to 0..1 and scales it
  by w; the present one writes z 0, w 1), so the clip cuts nothing.
- **The one case where clip and clamp could differ** is a subnormal or
  non-finite `rhw` giving a NaN z. A scratch probe of every vertex of the
  five `_ab` recipes (about 36.8 M) found none: `rhw` 0.1 to 409.6, z
  0.000244 to 0.99. Not proved for every route.
- **The shots, before and after, RTX 3060 Ti:** 222 of 222 byte-equal
  under SDL GPU's Vulkan driver and 222 of 222 under its Direct3D 12
  driver, on the 32-bit and the 64-bit build (212 different pictures among
  the 222); the coordinator hashed them again at the merge. The 32-bit
  Vulkan run repeated: 222 of 222.
- **Gates:** `codegen_same` against `main` differs in `render_sdlgpu` and
  `gpu_probe` (and `config.cpp`, the round's ledger header); the shadow
  suite exits 0; all 32 `python tools/` steps of `checks.yml` pass.
- **No ledger entry:** the picture does not change.
- **Not verified:** the Pi taking V3DV with this tree, and its pace; the
  launcher's page on a device without `depthClamp`; Metal; Linux; the
  look, the wide ratios and the movies under the change.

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

### A3-d on the Pi, and the pace (2026-12-07, the Pi, `58257a0d`; PR #331, its comment of 10:43 UTC)

Native build, GNU ld, DXVK built.

- **The device.** In a Wayland window with no driver forced: `SDL GPU
  driver vulkan ..., device "V3D 4.2.14.0", its driver "V3DV Mesa"`.
- **The title's 11 shots:** byte-equal with the experiment's on V3DV; with
  llvmpipe forced, byte-equal with the tree's before the change.
- **The pace, `bridgeWalk` in a window on V3DV:** 30.01 drawn a second
  (minimum 29), 6.14 ms a draw on average; the logic 30.03 a second at
  0.47 ms. Wave A3's pace item, with a picture.
- **The launcher:** "Vulkan can start on this computer". The page still
  offers Direct3D 11 as the default, which cannot start on the Pi 4.
- **`-z separate-code`:** `bof3x` and the launcher have `R`, `R E`, `R`,
  `RW`. `linux-build.sh` with the preset named: `selftest` 329 checks, 0
  failed; `start` ends at the data `Fatal`.
- **`combat`'s hash on the new layout:** identical on all 2,602 compared
  ticks with the Pi's proof 1 run and with the laptop's `linux-narrow`.
- **A trap, new with A3-d: a headless run on the Pi stops at start-up.**
  With SDL's offscreen video (`input_run.py` without `--window`) SDL now
  takes V3D too, and `SDL_ClaimWindowForGPUDevice` fails
  (`vkCreateSwapchainKHR VK_ERROR_OUT_OF_DEVICE_MEMORY`). Before A3-d those
  runs fell to llvmpipe, which is how proof 1 ran. **The call (the
  coordinator's): the game does not change.** A headless run on the Pi
  names the software driver,
  `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`; a player's run
  has a window. The harness does not force it for every Linux machine: that
  would move what the laptop's headless runs draw with.

**The desktop's cross build, whole (the same day, `51b168ba`).** With the
Pi's two DXVK libraries (`dxvk-native` 3.1.1 built on the Pi at `58257a0d`;
sha256 `c6f6fc2c...95c288` and `bdee63b9...37ece8`, as the Pi posted) named
by `BOF3X_DXVK_LIBDIR` and the remade sysroot: the configure passes, 0
objects fail, 0 targets fail. `bof3x` is a PIE for aarch64, RUNPATH
`$ORIGIN`, needing DXVK's two and `libSDL3.so.0`, with `R`, `R E`, `RW`,
`RW` (`ld.lld`). Not run: that ELF on the Pi.

### Direct3D 11 asked, the default follows (A3-p, 2026-12-07, the desktop and the WSL, `bf240275`; DIV-0253)

The Graphics API page did not ask about Direct3D 11, so a new install on
the Pi started DXVK and stopped. Off Windows the launcher now asks DXVK
itself (`gpu_probe.cpp`, `AskDxvk`): its two libraries from the launcher's
folder, `D3D11CreateDevice` as the game calls it with no device asked back,
then unloaded. An SDL question cannot give DXVK's answer: DXVK needs
`depthClamp` and passes over llvmpipe while a hardware device is present.
`ConfigApiDefault` gives the first of Direct3D 11, 12 and Vulkan that can
start; an `api=` that cannot start, `d3d11` included, goes as that default,
and "(default)" marks it on the page. Windows asks nothing new: the page's
captures are byte-equal before and after.

- **The WSL (llvmpipe only):** Direct3D 11 "can start" in 25 ms: DXVK
  keeps a software device when it is the only one. With
  `DXVK_FILTER_DEVICE_NAME` naming no device: "cannot start ... 0x80004005",
  the default moves to Vulkan, the page says why. With no DXVK libraries,
  or with no Vulkan driver, `--check` still exits 0.
- `config_tests`: 5,440 checks, 0 failures (46 new, `TestApiDefault`).
- **On the Pi (`942de3f5`; PR #331, its comments of 2026-12-07 12:23 and
  13:15 UTC):** DXVK answers `0x80004005` in 126 to 171 ms and SDL's Vulkan
  "can start" in 73 to 76 ms; no crash at the unload in eight launcher
  starts; the page marks "Vulkan (default)". **A start with no ini**
  (`--no-config`, no `BOF3X_RENDER_API`, in a window) prints "api=d3d11 is
  not used ... The game uses Vulkan.", takes V3D and reaches the title.
  Two points of the page are left as they are: with an empty ini the closed
  box shows the grey Direct3D 11 entry (the entry an unset `api=` names;
  the line under it says what the game uses), and the DXVK line stands
  where Direct3D 11 cannot start. The reasons were shortened after this
  check (`a593c3af`); the short ones are read in the WSL, not on the Pi.

### Proof 3 and the picture as run (2026-12-07; PR #331, the Pi's and the laptop's comment of 11:21 UTC and the desktop's after it)

- **Proof 3, the takes across processors: passes both ways.**
  `quick_combat.txt` (F6 at frame 900), the Pi and the laptop at `58257a0d`,
  orig6's conditions, llvmpipe. The two live hash files are byte-identical;
  aarch64's take loaded on x86-64 and x86-64's take loaded on aarch64 are
  each equal to the other side's live run on 1,680 ticks. A `--direct` run
  needs `BOF3X_CACHE` beside `BOF3X_EXEIMAGE` (the music code reads it).
- **The picture: frame 900 of the ten orig6 routes on three sides**
  (`BOF3X_SHOT_EVERY=900`, recorded routes cut to 1,000 frames, SDL GPU):
  the Pi and the laptop on llvmpipe, the desktop's 64-bit Windows build
  (`8940a8e2`) on its NVIDIA card. Each side's state hash equals its
  reference. Pi against laptop: 10 to 68 pixels of 307,200 differ in a
  frame, most by 1 to 3 of 255, and in five routes one or two single
  pixels by 9 to 16, where the laptop's value is the Windows one. Laptop
  against Windows: 21 to 35 % of the pixels, by 7 at most. No region
  differs. The cause of the Pi's single pixels is not proved (the two
  llvmpipe builds differ: LLVM 19 at 128 bits, LLVM 21 at 256 bits). The
  pictures are the owner's, not the repository's.
- **The same frames on the Pi's own GPU** (V3D, in a Wayland window,
  `942de3f5`; hashes equal to the reference): 10 to 18 % of the pixels
  differ from the Windows picture by a few levels, and 10 to 25 pixels a
  frame differ by more than 8 from both the Windows and the laptop's
  picture (200 in the ten frames, 113 the largest). Each of the 200 is a
  single pixel; 194 have the value of a pixel beside them in the Windows
  picture, so V3D takes the texel or the edge one step over there. 6 are
  not explained. No region differs.
- **The Pi's check of DIV-0253** (the owner's picture of the page): Direct3D
  11 is grey, Vulkan is the default, the game uses Vulkan. The reason ran
  past the box's edge; the sentences are shorter since `a593c3af`.

### The CI job (A3-ci, 2026-12-07, the desktop)

`build.yml` has a fourth job, `linux-aarch64 (clang)`: the `linux-x86_64`
job's steps on GitHub's ARM64 Linux runner (`ubuntu-24.04-arm`, which
`probes.yml` already runs on) with `BOF3X_LINUX_PRESET=linux-aarch64`.
**Native, not the cross compile the outline planned:** the runner exists, a
native build needs no sysroot, and it builds and links DXVK-native's two
libraries, which the cross build cannot. It configures, builds, checks the
ELFs' shape, runs the launcher's and the keyboard's checks, runs
`linux_tree.py --check --target aarch64-linux-gnu --codegen` (the aarch64
list, to objects), starts the ELF to the first read of game data, and
uploads the build for 14 days. `fnptr_census.py` is left out: its question
is x86-64's argument passing. No release artefact. The job passes (7 min
19 s at `7d10cba5`, beside the nine other checks of PR #331).

### The task stack under the guard (2026-12-07, the Pi, `942de3f5`; PR #331, its comment of 13:15 UTC)

**`kStackSize` 0x8000 holds on aarch64 with room.** The ten routes at full
length in a window on V3D with `BOF3X_TASKGUARD=1`: 10 runs, no `Fatal`,
every route to its end (no state hash: a guard run is a diagnosis).

- The loop's least room is `0x63C0` of `0x7BA0` painted. Task 0's deepest
  is `0x11C0` on eight routes (when the save loads), **`0x1950` on `shop`
  (frame 2513) and `0x19A0` on `cutsceneAndNue` (frame 2737)**: 20 % of the
  slice. Task 1 `0xFA0`, task 2 `0x100` to `0x140`. The i686 sweep for
  comparison: task 0 `0x2418` of `0x4000`.
- **Unlike i686, two routes go deeper after the load.** The words at the
  deepest write are the loader's lazy-binding resolver
  (`ld-linux-aarch64.so.1` + `0x8AAC`; the ELF has no `BIND_NOW`) and
  glibc's `malloc` called from task 0. With `LD_BIND_NOW=1` the two routes
  reach `0x1680` and `0x16D0`, 720 bytes less. The `malloc`'s caller is not
  named.
- **`-z now` is not taken.** It would take the resolver's frame off a
  task's first call of a library function; the depth is a fifth of the
  slice with it there, so nothing asks for the change, and it would move
  every Linux link's start. It stays a known cost of 720 bytes.
- **Not run:** the Myria fight's recipe (the D444 case); MP3 music (the
  PC's `BGM`) in place of the cache's sequenced music; the window dragged,
  the focus changed, an input method.

## 4. Not this round's

- **macOS (I73).** It shares waves A1 to A3's code but for the host (a
  Mach-O, its own start-up, its signal context) and the renderer (Metal by
  SDL's GPU API). Its outline follows this round's result.
- **Android (I75 steps 3 to 5):** the app, one process, the install, touch.
  Staged on 2026-12-07 as [`android-round.md`](android-round.md).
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
- The owner moved the game's saves to the Pi on 2026-12-06, before wave A2
  ran there (section 3).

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
6. **The release artefact (wave A3).** *Answered 2026-12-09:* the owner
   called for it, as the Pi's runs passed and the arm64 code runs on the
   Switch. `release.yml`'s job `linux` builds
   `bof3x-<tag>-linux-aarch64.tar.gz` on `ubuntu-24.04-arm` beside the
   x86-64 tarball ([`releases/README.md`](releases/README.md), "The ARM64
   tarball").

## 7. Not verified

- ~~The 28 files of the Pi's list, each against a row of 1.3.~~ Done by A0-l with the desktop's stand-in
  sysroot (section 3, "as run"); the Pi's own `--check` passed, `ok (0 files wait)`, 850 of 850 (section 3, "Waves A0 and A1 on the Pi").
- ~~Which of the 63 live asm blocks need an ARM64 form.~~ Read by A0-c
  (1.2: 54 of 65). The standings are read from the source, not from a
  compile: the Pi's list (A0-l) is the check that each `needs_form` file
  fails for the reason named.
- That the based path writes and runs no x86 instruction (1.3, row 7):
  **read, not run.** The reading covers `detour.cpp`'s writers, the window's
  protections and the own page; a run with a watch on `mprotect` with
  `PROT_EXEC` has not been made.
- `exe_host_posix.cpp`'s reason for being x86-64 only (1.3, row 6): **read:
  stale.** What else stops its aarch64 compile past the two named lines is
  not known until the Pi compiles it with the `#error` lifted.
- That an aarch64 `sdiv` does not trap on a zero divisor or on
  `INT_MIN / -1`: from memory of the Arm architecture, not read today.
- The `#error` scan's model of the preprocessor: one file at a time, no
  macro an include defines, an unknown macro counted as reached. It lists
  27; a `#error` behind a macro set by an includer could be over-listed,
  none under-listed.
- That clang's refusal of `__builtin_setjmp` on ARM64 is of every clang
  version: read from the Pi's clang 19 alone.
- ~~That GitHub offers an ARM64 Linux runner fit for a native CI job.~~ It
  does: `build.yml`'s `linux-aarch64` job passes on it (section 3).
- The sizes of the waves. The x87 round's waves ran in one to two days
  each on the desktop; nothing says these do.
