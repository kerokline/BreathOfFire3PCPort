# The wide-image round, stage D: every 64-bit build based, staged

**Status:** DONE (merged as PR #320, 2026-12-05; as run), on both
machines: the desktop's D0 units (WD0-r, WD0-c, WD0-x, WD0-s, and WD0-p in
its WSL, WD1-w, WD1-s) in section 3b, its wave D2 (WD2-b, WD2-k, WD2-t,
WD2-o-w) in section 3c, and wave D3's docs (WD3-d) in section 3d and its Windows end proof (WD3-p) in
section 3e; the
laptop's WD0-e, WD2-e, WD1-l and WD2-o's POSIX part in section 9. **Every
64-bit build is the based image and the narrow 64-bit spelling is removed;
the end proof passed on both systems: the Windows half in 3e, the Linux
half in 9.7.** Staged on
`main` `428d07e0` (the PR #319 merge; stage C merged as PR #316). Stage D of
[`wide-image-round.md`](wide-image-round.md) section 4. Sections 1 to 8 are
the plan as staged (nothing built or run to write them); sections 3a to 3e
and 9 are what ran.

## 0. The shape in one paragraph

Stage C proved the based build on both systems: on Linux the based ELF is
identical to the narrow ELF on all ten routes, quicksaves load across the two
builds in all four directions, and the music and frame-rate gates pass; on
Windows the based exe plays the ten routes equal to the narrow exe after
eleven fixes (PR #316's comments, "WC3-r", "WC3-q", "WC4-r"). By the owner's
call 2 of 2026-11-30 the based image now becomes **the one memory model of the
64-bit builds**: the `x86_64` and `linux-x86_64` presets build based, the
`win-x64` zip and the Linux tarball with them, and the narrow 64-bit spelling
is retired, each removal held to the ten routes. The 32-bit player's build is
not a 64-bit build and does not change: i686 `codegen_same.py` 0 differ holds
through the whole stage. No new references are made: the narrow builds' last
hashes are the references (round doc 4). One wave of records, a census and
probes comes first (WD0), because stage C's record is still only in PR
comments and four of its findings are open. Then the flip (WD1), the removals
(WD2), and the audit and the docs (WD3). No ledger entry is expected: a based
build computes what the narrow build computes.

## 1. What stage C left, measured

### 1.1 The record

Stage C's record is written: [`wide-image-stage-c.md`](wide-image-stage-c.md)
section 11, "Stage C as run" (WD0-r, 2026-12-04), from PR #316's comments,
each claim citing a comment (c1..c10) or a commit. STATUS's stage C paragraph
and HANDOFF item 1 point at it. Found while writing it: section 3's
`x86_64-based` CI job (the based DLL and exe, `make_exe.py --verify-only`)
was never made; `build.yml`'s only based Windows step is WC4-t's cast
census, which links nothing.

### 1.2 Stage C's open findings

| # | Finding | Where measured | What stage D does |
|---|---|---|---|
| F1 | **The based ELF never loads its own quicksave EXACT.** The PIE loads at a new address each run (`quicksave   this build:` gives `0x5E9641D2E000`, `0x6055934D6000`, ...), so `dll_base` never matches and every load goes by name. On Windows the based DLL is linked high at a fixed base and loads EXACT | PR #316, the laptop's 2026-12-04 comment, WC3-q | WD0-e reads the cost; call 1 |
| F2 | **The narrow Windows exe's EXACT load of its own take crashed one tick after the restore** at `s290`, `w681`, `mm3320`: a task on slice 2 sat below a guard page the take's arena walk stopped at. **Fixed by PR #318** (2026-12-04): measured on Windows, all three EXACT and equal for 448 ticks; the Linux narrow ELF equal too (WC3-q) | WC4-r's table; PR #318's body; WC3-q | none: closed |
| F3 | **`s290` compares 448 ticks when the based build took it, 479 when the narrow build did.** Read by WD0-x: not a defect. The count is how much of the hash file was flushed before the runner killed the game, not the play (section 3b) | WC3-q; WC4-r (448 in all four cells); WD0-x | none: closed |
| F4 | **The stack watch (R6) was run on neither machine.** `BOF3X_STACKWATCH=1` is a Fatal on the ELF (`stackwatch_posix.cpp:35`), so it is Windows-only. Run by WD0-s (section 3b): the stack holds on the ten routes, but **the watch crashes the based exe at start-up**, and on the narrow exe its exit scan stops at the guard gap | WC3-m; WC4-r's list; WD0-s | WD2-o fixes the watch (section 3b) |
| F5 | **Proton and Wine have never run the based exe.** `VirtualAlloc2` with `MEM_ADDRESS_REQUIREMENTS` under Wine is not checked. Linux tier 1 is the Windows release under Proton ([`linux-round.md`](linux-round.md):27) | stage C doc section 8 | WD0-p; call 2 (a gate) |
| F6 | `exe_host_posix.cpp`'s rebase line says "a jmp to our function each" in the based build (text only; WC4-t fixed the Windows twin) | PR #316, WC4-t's comment | WD2-o |
| F7 | The narrow tree's ELF said `v0.1.0`, the based one `v0.1.2`: the version is fixed at configure time | WC3-q | none: a stale configure, not a defect; noted so that no one chases it |

### 1.3 The narrow 64-bit spelling, sized today

| Count | Command |
|---|---|
| 199 mentions of `BOF3X_BASED` in `src`, `tools`, `cmake`, `CMakeLists.txt`, the presets and `.github`; 54 files under `src` | `grep -rn BOF3X_BASED ... \| wc -l`; `grep -rln BOF3X_BASED src \| wc -l` |
| 11 `!defined(BOF3X_BASED)` / `#ifndef BOF3X_BASED` in 8 files (`render_shim.cpp` 2, `bind.cpp` 2, `file_token.cpp` 2, `gapwatch.cpp`, `exe_window_win32.cpp`, `exe_host.cpp`, `window_room.cpp`, `image_base.h`) | `grep -rn -E '!defined\(BOF3X_BASED\)\|ifndef BOF3X_BASED' src` |
| `bind.cpp`'s x86-64 rows: `#if defined(__x86_64__)` at `:104`, `:172`, `:541` (the narrow form) beside `:521` (the based form); the nine `Key()` calls (`based_code_words.tsv`'s `narrow_call` rows: `:145` twice, `:313` twice, `:319`, `:320`, `:486`, `:504`, `:531` as stage C counted them; lines will have moved) | `grep -n -E '__x86_64__\|_WIN64' src/hook/bind.cpp`; stage C doc 1.4 |
| The fixed low links: the DLL's `--disable-dynamicbase --image-base 0x10000000` (`CMakeLists.txt:509`, the `else` of `:506`, which **the i686 DLL also takes**); the narrow ELF's `-fno-pie` (`cmake/linux_target.cmake:50`) and its `-Ttext-segment` link | the files |
| `bof3x-A00000.exe` (`CMakeLists.txt:561-587`), built for `BOF3X_WIDTH` 32 and 64 when not based | the file |
| The presets: `x86_64`, `linux-x86_64` (narrow), `x86_64-based`, `linux-x86_64-based` | `CMakePresets.json:13-48` |

**The trap in this table:** most `#else` branches of `BOF3X_BASED` are the
i686 build's code as well as the narrow 64-bit build's. Retiring "the narrow
spelling" removes only what **no 32-bit build reaches**: a branch under
`__x86_64__` / `_WIN64` and not `BOF3X_BASED`, a link flag the 64-bit tree
alone takes, a 64-bit writer path in `make_exe.py`. A blind removal of
`#else` branches would move the player's build. WD0-c lists each row with
the builds that compile it before anything is removed.

## 2. The method

As stage C's section 2, with the roles turned: the based builds are now the
ones that must not move, and the narrow 64-bit builds are retired.

1. **The 32-bit builds keep their code.** i686 `codegen_same.py
   <base>/build <tip>/build`: 0 differ after every unit (the desktop). The
   32-bit exe host, the moved 32-bit base `0xA00000` and the hosted shadow
   suite: their self-tests and the ten routes identical to `428d07e0`'s.
2. **The based builds keep their play.** After every removal unit: the ten
   routes on the based Windows exe (desktop, `orig6`'s home) and on the based
   ELF (the laptop's Radeon, or the WSL headless) identical to **the
   references** of 2.3, under the 179 ranges and the skip list
   ([`state-hash.md`](state-hash.md) 6's conditions).
3. **A quicksave carries over.** The players of `v0.1.0-beta.2`'s `win-x64`
   zip and Linux tarball have narrow quicksaves. `quicksave_check.py matrix`
   with a narrow take loaded by the based build (PORTABLE, equal to the end)
   is a gate of the flip (WD1) and of the end (WD3), on the six takes of
   `state_by_name_takes.txt` WC4-r and WC3-q used.
4. **The censuses every unit:** `width_census.py --check`, `--check-based
   --no-bare-code`, `reloc_census.py --check` (stage C's trap: a new
   comparison raises `addr_eq`), `reloc_bare.py --check`, `data_census.py
   --strict`, `yield_audit.py --check`, `fnptr_census.py --check`,
   `ast_cast_census.py BUILD_DIR --check`. Generated files are the
   coordinator's, regenerated after each merge. A census whose narrow-64
   view no longer has a build to read is changed in the unit that removes the
   build (WD2-t), not left failing.

### 2.3 The references

The round doc's rule: "no new references". **The references are the narrow
builds' hashes at stage C's end**, which the based builds were proved equal
to:

- Linux: the narrow ELF's ten hash sets at `1ee0bf5d`
  (`~/bof3x-runs/wc3_1203/sh_*` on the laptop); the based ELF at `4a584461`
  is identical to them.
- Windows: WC4-r's narrow exe hash sets (the desktop's `sc` scratch).

WD0-x copies both sets into one named folder on each machine before the
narrow builds are removed, and checks once that `main` `428d07e0` still
reproduces them (PR #318 changed the take, not the play: WC3-r at
`4a584461` says so for Linux; Windows is not measured). Once the narrow
64-bit builds are gone these files are the only way to compare: they are
kept, never regenerated from a based build.

A comparison against them runs to the shorter file (WD0-x, section 3b):
a run whose hash file ends one 64-tick flush block earlier or later than
the reference is not a difference.

## 3. The waves and units

Unit names are W for this round, D for this stage.

### Wave D0: the record, a census, probes and three readings (six units, parallel; no `src/` change)

| Unit | Goal | Owns | Machine |
|---|---|---|---|
| **WD0-r** stage C's record | Write "Stage C as run" into `wide-image-stage-c.md` from PR #316's comments (the waves, the eleven Windows faults with their commits, WC3-r/q/m, WC4-r/s/t, the traps), set its status; STATUS's and HANDOFF's stage C lines brought to what ran | `docs/wide-image-stage-c.md`, the stage C lines of STATUS and HANDOFF | desktop |
| **WD0-c** the retirement census | Every narrow-64-only branch, flag, preset, CI job, release step and tool path, one row each: file and line, what it is, **which builds compile it** (i686, i686 moved, narrow x64, based x64, narrow ELF, based ELF), its removal unit. A row any 32-bit build compiles is marked "stays". Output `analysis/narrow64_retire.tsv` and a section of this doc | `analysis/narrow64_retire.tsv`, this doc's section 3a | desktop |
| **WD0-x** the references and `s290`'s count | 2.3's two folders; `main`'s narrow Windows exe on the ten routes against WC4-r's narrow hashes; F3 read (why the based take of `s290` compares 52 fewer ticks) | scratch, a note in this doc | desktop |
| **WD0-e** the based ELF's EXACT load (call 1) | Read what an EXACT load assumes of our module's address: `dll_base`'s test in `snapshot.cpp`, and every word of ours the snapshot keeps raw. Answer: can the test be made module-relative (or the ELF's load address fixed) in one unit, with no new hash noise? A size in files and lines, and the probe that would prove it | a note in this doc, section 7 call 1 | laptop |
| **WD0-p** Proton and Wine (call 2) | The window probe (`tools/platform_probe/window_probe.cpp`) built for Windows x86-64 and run under UMU-Proton 10.0-4 and the distribution's Wine on the laptop: the 4 GB window by `VirtualAlloc2` with `MEM_ADDRESS_REQUIREMENTS`, the placed stack with the thread block's three fields, `SetThreadStackGuarantee`. Then the based exe's self-test under Proton, then `field_menu`, then the ten routes against the references | scratch, a note in this doc | laptop |
| **WD0-s** the stack (F4) | `BOF3X_STACKWATCH=1` on the based Windows exe on the ten routes: the deepest use against the guard, per route, beside the narrow exe's | scratch, a note | desktop |

### Wave D1: the flip (two units, one per system; after D0, and after WD0-p passes)

| Unit | Goal | Owns | Machine |
|---|---|---|---|
| **WD1-w** Windows x86-64 based | `x86_64` builds based (`BOF3X_BASED` on for the 64-bit tree); `x86_64-based` removed (call 5); `build.yml`'s x86-64 job builds based (there is no separate `x86_64-based` job: stage C doc 11.7), the AST cast census its last step; `release.yml`'s `win-x64` zip from the based tree; `make_release.py`'s checks of the based PE (the stamp, no `.stub`); the signing step on the based PE (jsign); the developer launcher's `--host exe` finds it | `CMakePresets.json`'s Windows rows, `CMakeLists.txt`'s option default, `.github/workflows/build.yml`'s x86-64 job, `release.yml`'s Windows half, `tools/make_release.py`'s Windows half | desktop |
| **WD1-l** Linux based | `linux-x86_64` builds based (PIE); `linux-x86_64-based` removed; `.github/scripts/linux-build.sh`, `build.yml`'s Linux jobs and `release.yml`'s `linux` job; `make_release.py --linux`; the start check (WC2-ci's `start` step) on the one ELF | `CMakePresets.json`'s Linux rows, `cmake/linux_target.cmake`, `linux-build.sh`, the Linux jobs, `make_release.py`'s Linux half | laptop |

Gate for each: 2's items 1 to 4; a release dry run (the `release` workflow on
a throwaway tag in a fork, or `make_release.py` by hand) whose zip or tarball
holds the based binaries; a beta.2 install's quicksave loaded by the new
build. **The two units share `CMakePresets.json` and `build.yml`**: WD1-w
merges first and WD1-l merges `main` of the round branch before its push
(one owner per file at a time, as stage C).

### Wave D2: the removals (four units, disjoint by file; after D1) and WD2-e

Each removes WD0-c's rows marked with its name, and nothing a 32-bit build
compiles.

| Unit | Goal | Owns | Machine |
|---|---|---|---|
| **WD2-b** the bind and the code words | `bind.cpp`'s narrow x86-64 rows (the `rel32` jumps, `Bind_ImportThunk` on x86-64), the nine `Key()` calls, `code_word.h`'s and `image_base.h`'s narrow-64 branches; `based_code_words.tsv`'s `narrow_call` rows fall to what i686 still needs | `src/hook/bind.*`, `src/common/code_word.h`, `src/common/image_base.h` | desktop |
| **WD2-k** the links and the writers | The 64-bit fixed low DLL base (the i686 DLL keeps `:509`'s base), the 64-bit `bof3x-A00000.exe` (the based build moves by `BOF3X_IMAGEBASE`), `make_exe.py`'s narrow 64-bit writer path, the narrow ELF's `-fno-pie` and `-Ttext-segment` | `CMakeLists.txt`, `cmake/`, `tools/make_exe.py` | desktop |
| **WD2-o** the start-up, the window, the arena | The narrow-64 start-up paths in `exe_host.cpp`, `exe_host_posix.cpp`, `exe_window_win32.cpp`, `window_room.cpp`, the low arena's narrow placement, the diagnostics' narrow-64 lines (`gapwatch.cpp`, `crash*.cpp`, `stackwatch_win32.cpp`), `render_shim.cpp`, `file_token.cpp`; F6's line | those files; POSIX on the laptop, Win32 on the desktop, by file | both |
| **WD2-e** the based ELF's EXACT load (call 1, built 2026-12-04, section 9.4) | One load address from run to run: `os::FixLoadAddress` sets `ADDR_NO_RANDOMIZE` and executes the program again, first in the ELF's `main`; `BOF3X_ASLR=1` keeps the random base; a refusal loads by name as before | `src/os/process.h`, `src/os/posix/process.cpp`, `src/hook/exe_host_posix.cpp`'s `main` | laptop |
| **WD2-t** the tools and CI | The censuses' narrow-64 views, the `codegen_same.py` and route scripts' narrow-64 options, `checks.yml` steps that build or read a narrow-64 tree, the test lists | `tools/`, `analysis/` generators, `.github/workflows/checks.yml` | desktop |

### Wave D3: the audit, the docs, the end proof (the coordinator)

- **Docs:** `SCAFFOLDING.md` (the presets, the build lines), 
  [`x64-build-design.md`](x64-build-design.md) (the memory model is the
  based one), [`based-image-design.md`](based-image-design.md)'s status,
  `CONTRIBUTING.md` if it names a preset, the round doc's status, STATUS,
  HANDOFF item 000, IDEAS I53, I73 and I75 brought to what was built.
- **The end proof** (one machine at a time, hands off: memory "proof runs
  need a hands-off, quiet machine"): the ten routes on the based Windows
  exe, the based ELF (the Radeon) and the based exe under Proton, against
  the references; the 32-bit exe host, the moved 32-bit base and the hosted
  suite identical to `428d07e0`; the self-tests of every build left (i686,
  i686 `0xA00000`, based x64, based x64 under `BOF3X_IMAGEBASE`, based ELF);
  the quicksave matrix with beta.2's narrow takes; `music_heard.py`; one
  `BOF3X_FPS_LOG` pair per system.
- **The upgrade path,** as beta.2's was tested hands-off (memory
  "Beta.2 tagged"): a beta.2 `win-x64` and Linux install upgraded in place
  to the round's build, its saves and quicksaves loading.

## 3a. The retirement census (WD0-c, 2026-12-04, at `336f598d`)

`analysis/narrow64_retire.tsv` (179 rows) lists what the narrow 64-bit
spelling is made of and which builds compile or use each part: i686, the
i686 tree's `bof3x-A00000.exe` (it carries the i686 DLL), narrow and based
Windows x86-64, narrow and based ELF. Every row has its six build columns.

**How the source rows were found.** Every `#if`, `#ifdef`, `#ifndef`,
`#elif` and `#else` under `src/` was evaluated under each build's macros
(`_WIN32`, `_WIN64`, `__i386__`, `__x86_64__`, `__linux__`, `BOF3X_BASED`,
`UINTPTR_MAX`) and each file's membership in the CMake source lists (fuzz
files 32-bit only; `addr_window.cpp` 64-bit Windows only; `window_room.cpp`
and `exe_window_win32.cpp` based only; the ELF's list from `linux_tree.py
--cmake-list`). A row is a run of lines a narrow 64-bit build compiles and
the based build of the same system does not. The Windows lists match the
configured `x86_64` and `x86_64-based` trees' `build.ninja` (879 and 881
files). The ELF columns were read, not compiled.

| Kind | Rows | Units |
|---|---|---|
| Source, narrow 64-bit only | 33 regions in 14 files, about 220 lines | WD2-b 12, WD2-o 21 |
| Source found by reading (`bind.cpp:104-106`, read only by narrow code; F6's text, `exe_host_posix.cpp:589-593`) | 2 | WD2-b, WD2-o |
| Source shared with i686 (the `#else` of `BOF3X_BASED`) | 94 regions in 42 files | **stays** |
| Presets and CMake | 16 | WD1-w, WD1-l, WD2-k; 5 stay |
| CI and release | 17 | WD1-w, WD1-l; none in `checks.yml` |
| Tools | 17 | WD2-t, WD1-w, WD1-l, WD2-k; 1 stays |

**The trap, measured.** Five "stays" blocks collapsed to their based branch
(`crt_rest.cpp:416`, `battle/dat_load.cpp:305`, `snapshot.cpp:295`,
`exe_host.cpp:481`, `gapwatch.cpp:391`) changed the i686 objects:
`codegen_same.py` 5 compared, 5 differ; 0 differ after the restore. The
other way: an `#error` in six narrow-only rows fails the `x86_64` objects
and neither the i686 nor the `x86_64-based` ones.

**What it changes in section 3's rows.**

1. **WD2-b:** the rel32 jump writer (`bind.cpp:122-192`) and the nine
   `Key()` calls of `based_code_words.tsv`'s `narrow_call` rows (`bind.cpp`
   `:161`, `:479`, `:485`, `:486`, `:681`, `:707`, `:738`) are the i686 exe
   host's code too: they stay. `bind.cpp`'s narrow x86-64 part is
   `:104-106`, `:173-182`, `:542-561`. With it: `code_word.h:77`, `:89`,
   `:102`; `image_base.h:104-108`, `:218-227`, `:260-266`, `:304`; and,
   in no row before, `slot32.h:83-88` and `field_6.cpp:2304-2306` (not a
   Y2b file).
2. **WD2-k:** the fixed low DLL base (`CMakeLists.txt:509`) and
   `bof3x-A00000.exe` (`:561-590`) are i686's; after WD1-w only i686
   reaches them, and no line goes. WD2-k's rows are the narrow ELF's link
   (`cmake/linux_target.cmake:64-86`), `make_exe.py`'s width-64 path
   without `--based` (`:37-52`, `:144`, `--image-base` at width 64) and
   the comments.
3. **WD1-l:** `-fno-pie` at `cmake/linux_target.cmake:50` is the
   launcher's in both ELF trees (`:171-173`) and stays; the narrow ELF's
   own lines are `:61` and `:120-123`.
4. **WD1-w:** `release.yml`'s signed-layout step (`:214-224`) runs
   `make_exe.py --verify-only --width 64` without `--based`; on a based
   `bof3x.exe` it would expect base `0x400000`, six sections and
   RELOCS_STRIPPED (`make_exe.py:590-606`). The flip adds `--based`.
5. **WD2-o** also takes, in no row before: `host_win32.cpp:78-83`,
   `:90-94` (DetectHost's x86-64 refusals), `crt_rest.cpp:109`, `:117`,
   `task_switch_x86_64.h:139-143`, `:157-164`.
6. **WD2-t:** `linux_tree.py --check` compiles the tree as the narrow ELF
   (`-DBOF3X_BASED` for `BASED_ONLY` files alone, `:176-180`); it becomes
   the based view. `crash_report.py`'s narrow-ELF path (`:198-204`,
   `:234`) names the addresses of beta.2 Linux crash logs: it stays
   through stage D and goes with 1.0 (section 7, call 8).
7. `checks.yml` builds no narrow tree; its `os-host-windows` job builds the
   seam suite at x86-64 without `BOF3X_BASED`, which is a width, not the
   narrow spelling.
8. Stale citations in 1.3: `CMakeLists.txt:561-587` is now `:561-590`; the
   presets are `CMakePresets.json:12-49`.

**Not verified:** the ELF columns by a compile; that every header but
`task_switch_x86_64.h` is reached by every build; a full search for code
the based build compiles that only narrow code reads.

## 3b. Wave D0 as run

**WD0-r (the desktop):** stage C's record written as
[`wide-image-stage-c.md`](wide-image-stage-c.md) section 11; STATUS and
HANDOFF point at it (section 1.1).

**WD0-c (the desktop):** the retirement census, section 3a.

**WD0-x (the desktop half):** WC4-r's ten narrow hash sets (the wave C1
gate's `tip64` runs, the narrow exe of `08c27d37`) copied to
`D:\bof3x-runs\sd\refs\win64-narrow\` with `SHA256SUMS` and a README.
`main` `428d07e0`'s narrow exe (`x86_64`) is identical to them on all ten
routes, on a quiet machine with the game lock per run; `field_menu` twice
is identical (the noise floor). The Linux references are the laptop's.

**F3, read: the count is the hash file's flushed length, not the play.**
The exe flushes its state-hash file every 64 ticks and at no other time
(`statehash.cpp:857-858`), and the runner kills the game at the recipe's
end (`input_run.py:665`). So a file ends at the last flush the game
reached, or on Linux also at a 4,096-byte block that glibc's buffer
filled. `quicksave_check.py` compares to the shorter file (`:486`). A
500-frame load keeps ticks 0..448 on Windows always, and on Linux unless
it lives to tick 501, where the `s290` load's tail first fills a block
(records 449..500: 4,040 bytes). That is WC3-q's 448 against 479: one
tick of kill timing. On Windows, `s290` taken by `main`'s narrow and
based exe, each take loaded by both with `--keep 600`: all four equal
for 543 ticks (the live file's end), each build loading its own take
EXACT and the other's PORTABLE, and the four loaded hash files
byte-identical through tick 576. A route's count can drop by 64 between
two runs of one build in the same way (cutsceneAndNue 7,425 against
7,361, both `recipe done at recipe frame 7421`). WC3-q's "follows the
take" and WC4-r's "64 ticks fewer with the music log on" have this
cause. **The Linux half, read on the laptop (2026-12-04):** WC3-q's four
`s290` load files (`~/bof3x-runs/wc3_1203/q_take{B,N}/s290_*/load_{B,N}.sh`).
The based take's two are 64,996 bytes and end on a whole record, tick 448
(7 x 64, a flush). The narrow take's two are 69,092 bytes, one 4,096-byte
block more: whole records to tick 500, then 56 bytes of tick 501's record.
The live files (89,284 bytes) end on whole records. So the 448 against 479
is the kill's timing against glibc's buffer, as above, on Linux too; F3
closed on both systems. (Not re-run with `--keep 600`.)

**WD0-s (the desktop):** the ten routes on the based and the narrow
Windows x86-64 exes built at `336f598d`, each recipe with a tail (a
`mark`, F9 four times, `quit`) so that the DLL unloads and the watch
writes its exit lines (`dllmain.cpp:97`).

- **`BOF3X_STACKWATCH=1` crashes the based exe at start-up.**
  `StackWatch_Start` reads `Long(Img(kTaskStackTop))`
  (`stackwatch_win32.cpp:394`), and `Long` (`:132-136`) takes the 32-bit
  game word `0x66C858` as a native address; the next lines convert with
  `Wide()` first. The same `Long` use is at `:408`, `:420`, `:449`,
  `:459`, `:467`, `:483`, `:490`. Stage C's WC1-m gate started the watch
  on the narrow exe's self-test alone. **WD2-o owns the fix**
  (`stackwatch_win32.cpp` is in its row); it is a diagnostic, not play.
- **On the narrow exe the exit scan stops at the guard gap**
  (crt-startup 11.5): it walks committed pages down from the top and
  stops at `0x14A000`, so it reports the deepest use as `0x15D18` and
  slice 2 as 0, while slice 2's words sit on page `0x147000`. Its slice
  0 and 1 numbers agree with the outside reading on every route. The
  file header (`:26-28`) and crt-startup 11.4 ("the deepest page
  touched") are wrong for narrow x86-64. The based exe commits its whole
  stack at start-up, so there only the watch's non-zero and changed-word
  scans can measure depth.
- **The depth, read from outside the process** (`VirtualQueryEx`,
  `ReadProcessMemory` at the route's end: the lowest non-zero word below
  `StackBase` `0x160000`, overall and per `0x8000` slice). Based /
  narrow: deepest `0x18B88` / `0x18A68` (slice 2's first context),
  **`0xD5478` / `0xE7598` bytes above the guard**. Slice 0 peaks at
  `0x5AD8` / `0x5AF8` of `0x8000` (cutsceneAndNue: 71%, 9.5 KB left);
  slice 1 is `0x5498` on every route; slice 2 holds a few hundred bytes;
  slice 3 is never written. The two builds differ by at most `0x30` in a
  slice. The x86-64 slice use is 2.1 times i686's `0x2B14` of `0x4000`,
  as the `0x8000` estimate assumed; `task_switch_x86_64.h:45-51` and
  `snapshot.cpp:83-89` still call it an estimate awaiting this run.
- Every route's state hash is identical between the two builds (the
  narrow with the watch, the based without). **Not covered:** the render
  fiber's and the mp3 decoder's stacks; routes beyond the ten; the F9
  return and quit on the based exe. `0x8000` holds on these ten routes;
  that is not proof for deeper ones. Runs: `D:\bof3x-runs\sd\wd0s-scratch\`.

**WD0-p (the desktop's WSL, not the laptop: the owner, 2026-12-04; the
laptop has no Proton or Wine).** UMU-Proton 10.0-4 (`wine-10.0`,
umu-launcher 1.4.4, `steamrt3`, DXVK on llvmpipe), and Proton's own
`files/bin/wine` outside the runtime standing in for a distribution's
Wine (none is installed; wined3d with Proton's vkd3d DLLs). No GPU and no
real distribution Wine.

- **The window probe** (`window_probe_win.cpp`; the row's
  `window_probe.cpp` is the POSIX form): 0 counted lines failed under both.
  `VirtualAlloc2` with `MEM_ADDRESS_REQUIREMENTS` places the 4 GB window
  at each hint (`0x200000000000`, `0x4000000000`; `0x200000000` for the
  low hints), and the two fallback methods work. The placed stack with
  the thread block's three fields catches a throw and a frame-handler
  fault. **R2's window half is retired for Wine 10.**
- **`based_start_win.cpp`:** 5 of 59 lines fail under both. The four
  closed-guard overflow cases end with exit 1 and no handler, with or
  without `SetThreadStackGuarantee` (Wine: "Exception frame is not in
  stack limits"); an access violation in `WM_CREATE` is swallowed
  (`user_callback_handler ignoring exception`). On Windows two other
  lines fail, both the probe's staleness (it predates `05d4e24a`).
- **The based exe of `1d5e05c6` does not start under Proton or Wine.**
  `CheckLayout` (`exe_host.cpp:159-167` at `1d5e05c6`) stops it: `FATAL: layout: the
  main thread's StackLimit 0x200000060000 is not the stack guarantee's`.
  Wine's `SetThreadStackGuarantee` returns success and stores
  `GuaranteedStackBytes 0x10000`, but neither raises `StackLimit` nor
  makes guard pages, which `placed.cpp:115-127` (at `1d5e05c6`; `05d4e24a`, R6) takes
  from Windows (`StackLimit` `0x72000`). The same binaries' self-test
  exits 0 on Windows. Under Wine a window-stack overflow ends unreported
  whatever the guarantee does.
- **Call 2: the flip waits** on a fix in `exe_host.cpp` / `placed.cpp`
  that accepts Wine's shape, then this unit's self-test, `field_menu` and
  ten routes under Proton (runner ready:
  `D:\bof3x-runs\sd\wd0p-scratch\hash_p.py`, `selftest` first). Anything
  after `CheckLayout` under Wine is not yet reached.

**WD1-s (the desktop, and its WSL for Proton): the based exe starts under
Wine** (`bfe76e45`, merged as `accb6dda`; the owner asked for the fix,
2026-12-04). `CheckLayout` (`exe_host.cpp:153` on) reads the thread
block's `GuaranteedStackBytes` (TEB + 0x1748), which must be the
guarantee's 0x10000 (`os::kPlacedStackGuarantee`, `placed.h:70`), then
accepts exactly one of two shapes: Windows' (`StackLimit` a few pages over
word `0x60000`, those pages the guarantee's, as `05d4e24a` checked) or
Wine's (`StackLimit` at word `0x60000`, the whole stack committed
read-write, no guard page). Any other shape stops the start. The shape is
read, not the system's name; one log line after `layout:` names it. Under
Wine a window-stack overflow still ends the process unreported: the check
records that and does not fix it.

- i686 `codegen_same.py`: 1134 objects, 0 differ. Windows: the self-test
  passes in Windows' shape (`StackLimit` word `0x72000`); `field_menu`
  identical to the reference (1409 ticks). `os_tests` x86-64: 657 checks,
  0 failed. The four census checks pass.
- Proton's bare wine and UMU-Proton 10.0-4: the self-test passes in
  Wine's shape. Under UMU-Proton **the ten routes are identical** to
  `refs\win64-narrow` (the common ticks: 1409, 1729, 2561, 3137, 4289,
  7361, 13121, 2113, 3841, 5505). **Call 2's gate is met.** Runs:
  `D:\bof3x-runs\sd\wd1s-scratch\`.
- Left open: `tools/os_host/os_tests.cpp:2206-2219` asserts Windows'
  shape and would fail under Wine; an overflow under Wine is unreported
  (no remedy found: the guarantee makes no guard pages there); R6's
  remedy text in `wide-image-stage-c.md` (about 762-765) holds on Windows
  only. Not run: a real distribution Wine, a real GPU, the ten routes
  under bare wine.

**WD1-w (the desktop): `x86_64` is the based build** (`c7252dab`, the
round merged in as `69eea4fb`; merged into the round as `820c80a1`).
The preset sets `BOF3X_BASED`, which is also the default of a 64-bit
Windows tree, and OFF is refused there (`CMakeLists.txt:478`; it also
catches an old `build-x86_64` cache); `x86_64-based` is gone (call 5).
`build.yml`'s one x86-64 job checks `bof3x.exe` with `make_exe.py
--verify-only --based` and ends with the AST cast census on
`build-x86_64`. `release.yml`'s signed-layout check passes `--based` for
the 64-bit tree (3a item 4; the step is now `:214-228`).
`make_release.py` refuses a 64-bit `bof3x.exe` that is not the based one.
The launchers take the `bof3x.exe` beside them, so `--host exe` needed no
change.

- On the merged tree: i686 `codegen_same` 1134 objects, 0 differ (against
  `0994c651`); `make_exe.py --verify-only --based` passes (PE32+, base
  `0x140000000`, three sections, no relocations); the based self-test
  clean; every `checks.yml` tool step passes but `os_census.py --check`,
  which WD1-s's two new sites failed on the round too (regenerated,
  `651a5ffe`).
- The ten routes identical to `refs\win64-narrow` (`field_menu` twice
  identical; `combat` again identical on 2625 ticks). A pre-merge
  `combat` differed on one page at tick 2621, after the recipe's last
  frame; neither merged run repeated it: the runner's kill, read as noise.
- **R4:** quicksaves taken by the released **`v0.1.1-beta.2`** `win-x64`
  zip (the zip already on the machine, sha256 equal to the release asset;
  its exe narrow and signed) load PORTABLE in the based build and play on
  equal on WC4-r's six takes (c901 444, s1111 448, s290 448, w681 448,
  mm3320 448, wb1090 255 ticks: each file's flushed end).
- A release dry run by hand: the `-win-x64` zip holds the based
  `bof3x.exe` and `bof3x.dll`; `make_release.py` refuses beta.2's narrow
  exe ("first section is .stub").
- **Not run:** the signing (jsign; no Trusted Signing secrets here, **R3
  open**); the workflows on GitHub; the zip's own binaries started.
- Still naming the removed preset: `tools/ast_cast_census.py:10`,
  `tools/linux_probe/linux_link.py:20,67` (its `ours` kind now reads based
  objects: WD2-t checks it); `CONTRIBUTING.md:178`, `HANDOFF.md:309`,
  `SCAFFOLDING.md:295,300`, `STATUS.md:55`, `based-image-design.md:910-925,
  990` (WD3).

**WD2-e's desktop check (owed by the laptop's comment):** i686
`codegen_same.py` of `65e12eb9` (the round before WD2-e) against
`0994c651` (WD2-e and WD1-s in): 1134 objects, 0 differ.

## 3c. Wave D2 on the desktop, as run (2026-12-04)

WD2-b, WD2-k, WD2-t and WD2-o's Win32 half (WD2-o-w) ran in parallel in worktrees under `D:\bof3x-runs\sd\`, cut at `20d7af9d`, each against base builds of that commit (i686, based x86-64, and a based ELF in the WSL). The object comparisons of the based Windows trees use `codegen_same.py --by-function`: in object mode the source root's length in `__FILE__` strings moves 459 objects (`codegen_same.py`'s docstring, lines 76-92). The laptop left four files both systems compile to the desktop (the owner, 2026-12-04): `crash.cpp`, `file_token.cpp`, `crt_rest.cpp`, `task_switch_x86_64.h`; WD2-o-w took them. WD2-o's POSIX half (`exe_host_posix.cpp`, `crash_posix.cpp`) is the laptop's.

**WD2-t (the desktop): the tools read the based trees** (`e4a3e9b0`, `8fdded34`, `22aec602`). `linux_tree.py --check` compiles every file with `-DBOF3X_BASED`, the based ELF's view (847 of 847 compile). `linux_link.py`, `fnptr_census.py`, `ast_cast_census.py` and `gen_symbols.py`'s comment name the based trees; no tool names a removed preset. `width_census.py`'s default view stays: it reads source, and its `long`, asm, naked, width-`#if`, handle-array and pointer-overlay classes guard the based build as they guarded the narrow one, which `--check-based` does not gate. Its words no longer call the narrow build current. `crash_report.py`'s narrow-ELF path is untouched (call 8). The three `lowmem_probe.cpp` files, `lowdll_probe.cpp` and `mmap_trace_run.sh` keep their code and say at their head that they are records of the narrow design. `checks.yml` needed no change (3a item 7). Gate: every `checks.yml` tool step and the census lines pass; i686 `codegen_same` 1134 objects, 0 differ; based x86-64 `codegen_same --by-function` 0 differ (object mode differs only by the source root's length in `__FILE__` strings); `fnptr_census --check` on the based ELF 0 failing; `ast_cast_census --check` ok. Correction to 3b: `linux_link.py:20,67` name `x86_64` / `build-x86_64`, which exist; the docstring now says the folders are based. Not run: `linux-build.sh check`/`selftest`/`start` on this unit's tree (no `src/` change).

**WD2-b (the desktop): the bind and the code words** (`724b6fe4`, `c95bc70e`; merged as `5a236bf8`). The narrow 64-bit rows of `bind.cpp` (the thunk page `kThunkBytes`/`kThunkStride`/`kThunks`, the rel32 reach check, the narrow `Bind_ImportThunk`), `code_word.h`, `image_base.h` (the gs:0x60 PEB read, the narrow `Low32`, `LowBlock`, `WidenWord`), `slot32.h`'s narrow `Native()` and `field_6.cpp`'s narrow `Scenario_Call` macros are gone. The rel32 writer and the nine `Key()` calls stay (i686's; now `bind.cpp:152` twice, `:459` twice, `:465`, `:466`, `:640`, `:666`, `:697`). **The 64-bit launcher compiles these headers without `BOF3X_BASED`** (the define is the `bof3x` target's alone; `exe_image.cpp` through `symbols.gen.h`, `ui_imgui.cpp:33`): WD0-c's build columns cover the `bof3x` target only and miss it. So in a 64-bit compile that is not based the doors (`Low32`, `LowBlock`, `Wide`, `CodeFn`, `CodeTarget`, `OwnCode`) are declared and never defined, and a use is a link error; `field_6.cpp`'s 64-bit non-based branch is an `#error`. Gate: i686 `codegen_same` 1134 objects, 0 differ; based x86-64 `--by-function` 0 differ (21,625 definitions), after `slot32.h`'s store went back to line 115: its `__builtin_LINE()` had moved 2,342 symbols; based ELF `--ext .o` 860 objects, one differing by the source root's length alone (`sound_ours.cpp.o`, equal once the root is replaced); `linux-build.sh check`, `selftest` (329, 0 failed) and `census` pass; `linux_tree.py --check` passes on WD2-t's based view (it fails on the narrow view, so WD2-b merged after WD2-t); the based Windows self-test done. The coordinator's follow-up (`9720131e`): `width_census.py` skips the two declaration lines it read as new `low32` sites, and the removed PEB read's verdict (`based_verdicts.tsv`, `image_base.h:108`) is dropped; `--check`, `--check-based` and `--check-based --no-bare-code` pass. `based_code_words.tsv`'s `narrow_call` rows move with the lines above at its next regeneration. Not run: routes (the based code is equal by function).

**WD2-k (the desktop): the links and the writers** (`64129a60`, `12fad08d`; merged as `962443bc`). `cmake/linux_target.cmake` no longer holds the narrow ELF's base (`BOF3X_LINUX_BASE 0x10000000`, the `-Ttext-segment` / `--image-base` checks); `-fno-pie` stays, the launcher's alone. `make_exe.py` refuses `--width 64` without `--based`, and with it `--image-base` at width 64; `write()` and `verify()` assert `based == (width == 64)`. `CMakeLists.txt` changed in comments only: the fixed low DLL base (now `:532`) and `bof3x-A00000.exe` (now `:593-617`) are the 32-bit tree's and stay.
- i686: `codegen_same` 1134 objects, 0 differ; `bof3x.exe` and `bof3x-A00000.exe` byte for byte the base's; `bof3x.dll` the same in every loaded section (its debug sections carry the source path).
- Based Windows: `codegen_same --by-function` 0 differ; `bof3x.exe` byte for byte the base's.
- Based ELF, built at a source root of the base's length: `codegen_same --ext .o` 860 objects, 0 differ; program headers and every allocated section the base's but the build id; `check`, `selftest`, `start`, `linux_tree.py --check`, `fnptr_census.py --check` pass.
- Every `checks.yml` tool step and the stage's censuses pass; no generated file changed.

**WD2-o-w (the desktop): the Windows start-up, the shared files and the stack watch** (`0c303b22` .. `aadd8b62`; it merged the round at `962443bc` before its gate, so its tested tree is the tip's; merged as `c7b0f673`). The narrow Windows x86-64 regions of `exe_host.cpp` (the narrow `BindSlots` and its 14-byte thunks), `host_win32.cpp` (DetectHost's two x86-64 refusals) and `stackwatch_win32.cpp` (`Narrow()`'s 4 GB test, a found thread's narrowed rip and rax) are removed, with the four files both systems compile, which the laptop left to the desktop (the owner, 2026-12-04): `crash.cpp`'s narrow stack line, `file_token.cpp`'s narrow table, `crt_rest.cpp`'s narrow-ELF `CallerText` lines, `task_switch_x86_64.h`'s narrow macros and `TaskSched_StackAbove4G`. Each of the seven files refuses a 64-bit build that is not based with an `#error`. `tools/linux_probe/crash_catch_test.sh` compiles `crash.cpp` with `-DBOF3X_BASED=1` and gives it the based doubles (13 of 13 modes in the WSL).

**The stack watch runs on the based exe** (a diagnostic; no play changes). Four faults: `Long()` took a 32-bit game word as a native address (WD0-s's start-up crash; it now reads through `Wide()`); `Task_SetStackBase`'s line printed the low half of a native return address; at the DLL's detach the main thread has left the placed stack, so its `StackLimit` is the loader's and `Narrow()` stopped the process (the based exe now prints it as a native address); and the exit line's depth: the placed stack is committed whole at start-up, so the committed range is no depth, and the based line names the deepest non-zero dword, the word WD0-s read from outside the process. The third fault raised a Fatal's modal box on the owner's screen during the unit's first route run; the unit's runner now ends a run by exact PID at a `FATAL:` line in its log.

- i686 `codegen_same` 1134 objects, 0 differ.
- Based x86-64 `--by-function`: 4 of 21,625 functions differ, all in `stackwatch_win32.cpp` (`StackWatch_Start`, `StackWatch_Exit`, `StackWatch_AtSetStackBase`, and `RunDown`, whose one change is a `__builtin_LINE` moved by the longer file header).
- Based ELF `--ext .o`: 860 objects, one differing by the source root's length alone (`sound_ours.cpp.o`); `linux-build.sh check`, `selftest` (329, 0 failed), `census` pass; `linux_tree.py --check` (WD2-t's based view) ok.
- Based Windows self-test done, plain and with `BOF3X_STACKWATCH=1` (the armed check passes).
- `field_menu` with the watch and WD0-s's tail: identical on all 1,409 compared ticks to `refs\win64-narrow`; the watch's exit lines (deepest `0x18B58` below the base; slices `0x54F8`, `0x5498`, `0x198`, 0) equal WD0-s's outside reading of the based exe exactly.
- `based_verdicts.tsv` loses the removed `crt_rest.cpp:108` row (`8b0b771a`); `os_census --check` ok (2023 sites); `ast_cast_census --check` ok.

Not run: the other nine routes with the watch on; Proton and Wine; the ELF at the unit's last two commits (they touch `stackwatch_win32.cpp` and a verdict row only).

**The merged tip (the coordinator, the desktop).** The four units merged one at a time into `wide-image/stage-d` (`ee38398f` WD2-t, `5a236bf8` WD2-b, `962443bc` WD2-k, then `c7b0f673` WD2-o-w, which had merged `962443bc` before its own gate). Two census files regenerated: `width_census.tsv` (`732e4ad5`: WD2-o-w's new `#if` lines and moved stack-watch lines; 22 keys of removed narrow code gone) and `data_census.tsv` (`044edec7`: one deliberate rise, the stack watch's native read of the thread block's `StackLimit`). On the tip: i686 `codegen_same` against `20d7af9d` 1134 objects, 0 differ; every `python tools/...` step of `checks.yml`, `width_census --check-based` and `yield_audit --check` pass. The based builds' gates are the units' (the tip adds only those two census files to WD2-o-w's tested tree). **No route ran on the based builds in D2 but WD2-o-w's `field_menu`:** each unit's based code is equal by function to `20d7af9d`'s except the stack watch, so the ten routes are left to D3's end proof.

**After the laptop's WD2-o POSIX half (section 9.6) merged in** (the desktop, 2026-12-04): its two `crash_posix.cpp` rows, given to WD2-t after that unit had handed back, went in `0a0a3b35`: `Where`'s and `Crash_Start`'s narrow forms are gone and the file refuses a build that is not based. `reloc_census.tsv` regenerated (`addr_eq` 115 to 113, `ptr_sub` 78 to 77: sites in the removed POSIX branches). On the tip `2ec1bad9`: i686 `codegen_same` 1134 objects, 0 differ (at the merge, before the two POSIX-only commits, which no 32-bit build compiles); in the WSL the based ELF builds, `linux-build.sh check` and `selftest` (329, 0 failed) pass, `linux_tree.py --check` ok, `fnptr_census.py --check` 0 failing, and `crash_catch_test.sh` ends every mode as it must. **Wave D2 is complete on both systems**: every row of `narrow64_retire.tsv` marked for a D2 unit is removed, and what stays is i686's or call 8's.

**Left for D3 (found by the units):** `docs/x64-build-design.md` 3 and 4 (the rel32 reach and the thunk page as current); `docs/IDEAS.md:2817` (the ELF's `-Ttext-segment` as current); `docs/crt-startup.md` 11.4 ("the deepest page touched": i686 only); `src/common/file_token.h` and `image_base.h:196` comments naming the narrow table and "the narrow builds' asm"; `build.yml:144`'s comment ("`make_exe.py --width 64`"; the call passes `--based`); `.github/scripts/linux-build.sh` calls `python`, which a WSL without a `python` link lacks (CI unaffected); `CMakeLists.txt:454` ("no launcher yet" for Linux, stale but not narrow text); `analysis/based_code_words.tsv`'s `narrow_call` lines move with `bind.cpp` at its next regeneration; WD0-c's build columns count the `bof3x` target only, not the 64-bit launcher, which compiles `image_base.h`, `slot32.h` and `code_word.h` without `BOF3X_BASED` (WD2-b). Stale citations in this doc: 3a item 2's `linux_target.cmake:64-86` was `:64-87`; `CMakeLists.txt:509` and `:561-590` are now `:532` and `:593-617`; 3b's `stackwatch_win32.cpp:394` and the `Long` lines have moved and are fixed. **Correction to 3b's WD1-w list:** `linux_link.py:20,67` name `x86_64` / `build-x86_64`, which exist; only their meaning changed (WD2-t).

## 3d. Wave D3: the docs (WD3-d, the desktop, 2026-12-04)

The docs are brought to what D0 to D2 built (`86d4e49a`, `0a961cc6`,
`a622cb67`). Records stay records: an old round's history is not rewritten,
and a line that called the narrow 64-bit build current gets a dated note or
is brought to today.

- **Brought to today:** [`SCAFFOLDING.md`](SCAFFOLDING.md) 4 (three presets,
  both 64-bit ones based; OFF refused at configure; three CI jobs);
  `CONTRIBUTING.md`'s build and CI lines; [`STATUS.md`](STATUS.md) (a stage D
  paragraph, the end proof open and what each machine owes);
  [`HANDOFF.md`](HANDOFF.md) item 1 and the build line; the round doc's
  status; [`IDEAS.md`](IDEAS.md) I53, I73 (the narrow ELF's
  `-Ttext-segment` named as retired) and I75; `docs/README.md`'s index, with
  a row for this doc.
- **Marked as the record of the narrow build:**
  [`x64-build-design.md`](x64-build-design.md) is SUPERSEDED by
  [`based-image-design.md`](based-image-design.md), with notes at sections
  0, 3, 4 and 7.4; `based-image-design.md` 13.9 and 13.11's preset lines;
  [`linux-round.md`](linux-round.md)'s status;
  [`crt-startup.md`](crt-startup.md) 11.4 ("the deepest page touched" holds
  on i686 only; the based exe's exit line names the deepest non-zero dword,
  WD2-o-w).
- **Source comments, edited in place with their line counts kept:**
  `file_token.h:4-13` and `:21`, `image_base.h:38-39`, `CMakeLists.txt:454`,
  `build.yml:144`. 3c's `image_base.h:196` item had already been fixed by
  WD2-b (`724b6fe4`).
- **Gate:** i686 `codegen_same` against `base20d7` 1134 objects, 0 differ;
  based x86-64 `--by-function` 4 of 21,625 differ, WD2-o-w's four in
  `stackwatch_win32.cpp`; every `checks.yml` tool step passes
  (`width_census --check-based` after `1d4fd2ff`); `ledger_check.py` 0
  errors; the touched links resolve. No ledger entry. Not run: the WSL
  checks (two header comments, line counts kept).

## 3e. Wave D3: the Windows end proof (WD3-p, the desktop, 2026-12-04)

Built at `2b7d168f` (`1d4fd2ff` and later add a verdict row and docs, no
source). Runs are in `D:\bof3x-runs\sd\wd3p-scratch\`. One game ran at a
time, under the game lock, on a quiet machine; a runner ended each game by
exact PID at any `FATAL:` line, and no run raised one.

- **The self-tests** (`BOF3X_SELFTEST_ONLY=1`): at the tip, i686 hosted, its
  shadow suite (`BOF3X_SHADOW='*'`: 32,225 lines, 922 result lines, every
  count 0), the exe host, the moved base `0xA00000` and the based x86-64 exe
  each end done with 0 FATAL; at `428d07e0` the exe host, the moved base and
  the shadow suite give the same (the two shadow logs differ in 12 lines,
  all fuzz call counts). **The based exe under `BOF3X_IMAGEBASE=0xA00000`:**
  started by itself, it moves the image to word `0xA00000` in its window
  (the data words by `0x600000`) and its self-test passes; the player's
  launcher refuses it, handing a moved base to `bof3x-launcher-dev.exe`,
  which no 64-bit tree has (based-image-design 13.9 still holds).
- **The 32-bit builds' code:** against `428d07e0`, 9 of 1134 objects differ,
  all Y2b's (`2ab873ce`, merged into the round at `65e12eb9`: `task.cpp`,
  `transition.cpp`, `field_3.cpp`, `field_7.cpp`, four scenario files, and
  `task_census.cpp` through `task_yield.h`). Against `2ab873ce`, which is
  `428d07e0`'s code plus Y2b, **0 differ**: stage D moved nothing in the
  32-bit build. The i686 `bof3x.exe` and `bof3x-A00000.exe` are byte for
  byte `428d07e0`'s. The exe host and the moved base on `field_menu` and
  `combat` are identical at the tip and at `428d07e0` (1,409 and 2,561
  ticks).
- **The ten routes on the based exe:** identical to `refs\win64-narrow` (the
  179 ranges and the skip list) on every route, with the music log on:
  `field_menu` 1,409, `menu_screens` 1,729, `combat` 2,625, `shop` 3,137,
  `dragonTransform` 4,289, `cutsceneAndNue` 7,425, `whelpBoss` 13,121,
  `worldMapAndAreaTransition` 2,113, `caughFish` 3,841, `masterAndManillo`
  5,505 ticks. The noise floor, `field_menu` again without the music log, is
  identical to both.
- **Under UMU-Proton 10.0-4** (the WSL, WD1-s's runner): the self-test passes;
  the ten routes are identical to the references (the coordinator's diffs:
  1,409 to 13,121 ticks; `cutsceneAndNue` 7,361, one flush block shorter).
  No music log under Proton.
- **beta.2's quicksaves:** WD1-w's six takes from the `v0.1.1-beta.2` zip
  load PORTABLE in the based exe and play on equal to each file's end (c901
  444, s1111 448, s290 448, w681 448, mm3320 448, wb1090 255 ticks).
- **`music_heard.py`** passes on the ten native routes (2 to 6 tracks each).
- **The frame rate** (`combat`, `BOF3X_FPS_LOG=1`): beta.2's narrow exe and
  the based exe both draw 31 frames and run 31 logic frames a second; the
  draw step's median is 0.17 ms against 0.18 ms (p95 0.24 against 0.25);
  both runs' hashes are identical to the reference.
- **The upgrade path:** a `v0.1.1-beta.2` `win-x64` install, set up by its
  own importer, with two saves and two quicksaves (one taken by that
  install, loaded by it EXACT and equal for 444 ticks), unpacked over in
  place with the tip's zip (`make_release.py --keep-debug` by hand; the
  based PE verified, the game-data scan clean). The launcher's start check
  reads the install as stale and names eight parts; answered yes, it
  rebuilds in 32 s and carries the three saves; a second check says not
  stale. The saves and all 2,054 files of the game folder hash the same
  before the unzip, after it and after the rebuild. The install's own
  quicksave loads PORTABLE in the upgraded install and plays on equal for
  444 ticks; `combat` loads its save from the title and runs to its end
  (its hash is that install's, not comparable to the orig6 reference).
- **Not run:** the signing (R3; no Trusted Signing secrets here; the zip
  was not stripped); the stale question clicked in a real window (answered
  through `--check`); a route at a moved based base; the music log under
  Proton.

## 4. Risks

| # | Risk | Evidence | Cheapest probe |
|---|---|---|---|
| R1 | A removal moves the 32-bit build (the `#else` trap of 1.3) | 1.3: the narrow branches are shared with i686 | WD0-c's "which builds compile it" column; i686 `codegen_same` after every unit |
| R2 | Wine lacks `MEM_ADDRESS_REQUIREMENTS` or places the window differently, so the `win-x64` zip stops working for tier 1 players. **Retired for Wine 10 / Proton 10.0-4**: the window by WD0-p, the start-up's stack check by WD1-s (section 3b) | WD0-p under UMU-Proton 10.0-4 and Proton's wine | WD0-p's probe, before any of D1 |
| R3 | The based PE trips the signing step or Windows Defender (memory "Defender and the launcher": local launcher builds were quarantined before) | **proven 2026-12-10** by the `v0.3.0-beta.3` release run (item 9 of section 7) | WD1-w's release dry run; a signed based exe started on the desktop |
| R4 | A player's beta.2 quicksave does not load in the based build | WC4-r and WC3-q load narrow takes PORTABLE in the based build at stage C's tips; not with beta.2's own files | WD1's gate 3 with takes made by the beta.2 binaries |
| R5 | The references drift: a route change on `main` during the stage leaves no narrow build to re-record against | the round doc's rule | WD0-x copies the references once; a `main` change that moves a route is merged into the round only with the round's owner's word, and named |
| R6 | Linux players' quicksaves never load EXACT (F1) | WC3-q | call 1's rule: by-name loading satisfies the requirement |

## 5. The gates, by unit

| Unit | Gate |
|---|---|
| WD0-r | the doc reads true against PR #316's comments; STATUS and HANDOFF say "merged as PR #316" |
| WD0-c | every row has its builds column; a sample of five "stays" rows checked by compiling i686 with the branch removed (it must differ) |
| WD0-x | the references copied, with a hash list; `main`'s narrow exe equal to WC4-r's on the ten routes, or each difference named |
| WD0-e | a size and a probe; call 1 answered by it |
| WD0-p | the probe's lines under Proton and Wine; then the based exe's ten routes under Proton against the references |
| WD0-s | ten routes' deepest use, based beside narrow |
| WD1-w, WD1-l | section 2's items 1 to 4; the release dry run; a beta.2 quicksave loaded |
| WD2-* | section 2's items 1, 2, 4; i686 0 differ; the based routes identical |
| WD3 | the end proof above |

## 6. Machines (the owner, 2026-12-04: as stage C's section 10)

**Y2b runs beside this stage** (the owner, 2026-12-04; [`yield-site-record.md`](yield-site-record.md) section 5): its files - the four scenario files, `field_7.cpp`, `field_3.cpp`, `transition.cpp` - are no unit's here, and it merges on its own branch. A stage D unit that finds it must touch one of them asks first.

One draft pull request on `wide-image/stage-d`; unit branches off it; fetch
and merge the round branch before each push; `git commit -s` on every
commit; one owner per file across both machines.

| Lane | Units | Notes |
|---|---|---|
| **Desktop** | WD0-r, WD0-c, WD0-x, WD0-s, WD0-p (the owner, 2026-12-04: moved from the laptop, which has no Wine, Proton or Windows compiler; section 9.3); WD1-w; WD2-b, WD2-k, WD2-t, WD2-o's Win32 files; WD3's Windows proof and the docs | runs i686 `codegen_same.py` on every laptop unit after its merge |
| **Laptop** | WD0-e, WD2-e; WD1-l; WD2-o's POSIX files; WD3's Linux and Proton proof | the only real Linux GPU driver (radv) and the Proton install |

## 7. The owner's calls

**Answered 2026-12-04:**

1. **The based ELF's EXACT load (F1).** "If the exact load is cheap enough,
   let's do it; otherwise, as long as the core of between-build and
   between-install quicksaves is satisfied, we can accept the only-by-name
   loads." So: WD0-e sizes it; if it is one unit's files and adds no hash
   noise, it is built in D2 (a fifth unit, `snapshot.cpp`'s owner); if not,
   by-name is the based ELF's path and this doc says so. The requirement
   either way: a quicksave taken by any build loads in any other and plays
   on equal (WC3-q's matrix). **WD0-e's answer (section 9): cheap.** The one
   thing that keeps the based ELF's own quicksave from loading EXACT is the
   PIE's random base; started with ASLR off, a take loaded EXACT in a second
   process and played equal for 17,153 ticks. The build is about 40 lines in
   three files (9.2). **Built as a fifth D2 unit, WD2-e** (the owner,
   2026-12-04: "build the quicksave exacts as a fifth D2 unit"; 9.4).
2. **Proton gates the flip (F5): yes.** WD1-w does not merge before WD0-p's
   based exe passes the ten routes under Proton.
3. **The machine split: as stage C** (section 6).
4. **The release path.** The owner, 2026-12-04: no beta cut between now and
   the Apple and x87 builds; push through this round, the x87 rewrite (I75
   step 1) and the native macOS build (I73), then cut the next beta, then
   call it a full release once those are better tested.
5. **The `-based` preset names: removed in D1** (the owner, 2026-12-04:
   "when we switch over to based builds we can drop the -based preset").
   One preset per system: `x86_64`, `linux-x86_64`.
6. **What a 1.0 holds** beyond the Apple and x87 builds (call 4), the
   owner's answers of 2026-12-04:
   - **The owner-review backlog** ([`owner-review.md`](owner-review.md)) is
     worked through before 1.0.
   - **Quicksaves stay compatible after 1.0:** a quicksave taken by any 1.x
     build loads in every later one (with call 1's by-name path as the
     floor).
   - **The held crash reports are closed:** issue 163 (the Gaist's ash,
     D217) was fixed by DIV-0186's particle room (PR #167, 2026-10-29);
     issue 190 (the gene window) closed by the owner, not seen since the
     alphas.
   - **macOS betas ship ad-hoc signed and not notarised** (the player
     allows the first start under System Settings, Privacy & Security,
     "Open Anyway"); a Developer ID and notarisation wait until interest
     justifies the cost. Notarisation needs the hardened runtime, which
     refuses writable and executable memory without an entitlement:
     whether the window needs one is not checked.
   - **Android game handhelds with physical controls are in 1.0**
     (discussion #291's AYN Odin 2 Portal, whose owner offered to test),
     after the macOS build: they need no touch layer, so they share
     everything on the Apple path but the app shell (the engine as a `.so`
     in SDL's Android project, a sideloaded APK) and the import of the
     player's game data. Android phone apps (touch controls) are after 1.0.
   - **One play to the ending by the owner on Windows, Linux x86-64 and
     ARM64 Linux (the Pi)**, the systems the owner has (2026-12-04). The
     owner tests the macOS build on their own Mac (2026-12-04); the Android
     handheld rests on discussion #291's tester.
   - The renderer's launcher setting (S4) is not a 1.0 question: it merged
     as PR #306 (2026-12-01, DIV-0251).

**Answered at the launch:**

7. **Launch: given 2026-12-04, both lanes.** The desktop's wave D0 units
   (WD0-r, WD0-c, WD0-x, WD0-s) launched that morning, then WD0-p in the
   desktop's WSL (the owner: the laptop has no Proton or Wine), WD1-w and
   the fix unit WD1-s. The laptop's lane launched at the owner's word the
   same day ("start on the laptop track work"): WD0-e is run and WD2-e
   built (section 9), after its Y2b work.

8. **`crash_report.py`'s narrow-ELF path: removed with 1.0** (the owner,
   2026-12-04). It is the `ET_EXEC` test (`:234`) and two docstring lines
   (`:198-204`). Without it the script still prints a beta.2 Linux log's
   `CRASH` lines but names none of the engine's addresses, and nothing else
   names them; so it stays while beta builds are in players' hands. WD2-t
   leaves it.

9. **R3, a signed based PE: proven by the next beta's release run** (the
   owner, 2026-12-04). **Done 2026-12-10:** release run 48455381930 of tag `v0.3.0-beta.3` (2026-12-10): jsign signed all six binaries; `make_exe.py --verify-only --based` read `build-x86_64/bof3x.exe` as `PE32+ based`, base `0x140000000`, certificate table present; on the owner's Windows desktop the draft's `win-x64.zip` gave `Valid`, timestamped, for `bof3x.exe`, `bof3x.dll` and `bof3x-launcher.exe` (`Get-AuthenticodeSignature`), and a Defender scan (`MpCmdRun -Scan -ScanType 3`) of the unzipped files found no threats. The signing secrets are the Azure Trusted Signing
   identity's, not a binary's (`release.yml`'s "Sign the binaries" step),
   so the based exe needs none of its own. What is open is the file: jsign
   on the based PE, the signed layout check (`make_exe.py --verify-only
   --based`) and Defender. No throwaway tag is made to test it now; the
   first tag after this stage (call 4: after the x87 and macOS builds)
   signs and checks it.

## 8. Not verified

- **Nothing here was built or run** but WD0-e's probe (section 9, the
  laptop, 2026-12-04). 1.2 is read from PR #316's comments;
  1.3's counts were measured on `428d07e0` with the commands beside them.
- **The size of the removals** is by reading: WD0-c measures it. WD2-o is
  the least known (the start-up's narrow paths are interleaved with the
  32-bit ones).
- **The release workflow on a based binary** has not run; nor the signing.
- **Wine and Proton** with the based exe: not run (F5).
- **Other Windows versions** and other GPUs: as stage C's section 8.

## 9. WD0-e, the based ELF's EXACT load, as run (2026-12-04, the laptop)

### 9.1 What an EXACT load needs of our addresses

`snapshot.cpp`'s `Parse` takes the EXACT road only when the file's build is
this one (the tag and the module's SHA-256) and five places are this
process's: the module (`dll_base`, in the based build its page number, base
`>> 12`), the task arena's top and size, the table of code places
(`Bind_TableLo`), and the image base. The task stacks come back as raw bytes,
so every return address of ours in them must name the same code: that is
what `dll_base` stands for. On the based ELF the module is a PIE that Linux
places at a random base each run (F1), so `dll_base` never matches and every
load goes by name. The window, the arena, the code places and the image are
at fixed places of ours already.

**The probe.** The based ELF of `build-linux-x86_64-based` (configured at
stage C, built 2026-12-03) started through a two-line wrapper, `exec setarch
-R .../bof3x "$@"` (`setarch -R` is `personality(ADDR_NO_RANDOMIZE)`), in
Y2b's take form (`~/bof3x-runs/wd0e/qs.sh`, after `~/bof3x-runs/y2b/bin/qs.sh`
with `BOF3X_QSPORTABLE=0`): the craft `y2b4`, F6 at `Frame_Counter` 276, then
a fresh process that loads the file at frame 0 and plays on. Both processes
logged `quicksave   this build: v0.1.2, ... at 0x555555554000 (page
0x55555554), exe host`; the second logged `F7 BISLPS10.DAT restored at
Frame_Counter 1: back to Frame_Counter 276` - **EXACT, not PORTABLE** - and
`quicksave_check.py cross`: **equal, 17,153 ticks from the restore, tick for
tick.** (Both runs went on to the harness's time limit instead of ending at
the recipe's end: the harness reads `bof3x.log` beside the program it starts,
which was the wrapper. Not a fault of the build.) So nothing else of ours
moves between two runs of one based ELF: the base is the whole of F1.

### 9.2 The size

| File | What | Lines |
|---|---|--:|
| `src/os/process.h`, `src/os/posix/process.cpp` | `os::FixedLoadAddress(argv)`: if the process's personality lacks `ADDR_NO_RANDOMIZE`, set it and `execv("/proc/self/exe", argv)` with the environment as it is; on a refusal (a sandbox that forbids `personality`, an exec that fails) return false and go on, by name as today. The header `sys/personality.h` stays inside `src/os` (`os_census.py --headers`) | ~30 |
| `src/hook/exe_host_posix.cpp` | the call, first in `main` under `BOF3X_BASED` (the `.preinit_array` reservations are made again by the new image; the exec drops the first ones), and one log line naming the answer | ~8 |
| a switch | `BOF3X_ASLR=1` keeps the random base (a player or a developer who wants it); the log says which | ~3 |

**No new hash noise:** the state hash already folds our module's moving
address in the based ELF (stage C's ten routes identical with a different
base each run); a fixed base is one of those. **What it costs:** one exec at
start-up (the program is mapped twice), and ASLR off for the game's process -
a hardening the Windows build does not have either (its DLL is linked at a
fixed base). It changes no game behaviour, so no ledger entry; the owner
decides whether the trade is wanted (call 1 said "if it is cheap enough").
The probe that proves a build: this section's take, the ELF started bare
(no `setarch`), EXACT and equal; and the same with `BOF3X_ASLR=1`, by name
and equal.

### 9.3 WD0-p's needs (moved to the desktop, the owner, 2026-12-04)

The laptop has no Wine, no Proton and no Windows compiler (2026-12-04:
`which wine umu-run` finds nothing, `apt-cache policy wine64` "Installed:
(none)"; no `x86_64-w64-mingw32-clang++`; `sudo` asks for a password). WD0-p
needs, from the owner: `sudo apt install wine64` (the distribution's Wine,
10.0 in Ubuntu's archive), UMU-Proton 10.0-4 (a user install,
`umu-launcher`), and the Windows binaries - the window probe
(`tools/platform_probe/win_run.sh` builds it with llvm-mingw) and the based
exe. Neither is in CI's artifacts (`build.yml` uploads the i686, narrow
x86-64 and Linux trees). So either the desktop builds both and copies them
over, or llvm-mingw is unpacked here (a user download, no `sudo`) and the
based Windows tree is built on the laptop (about 30 minutes at `-j 2`).


### 9.4 WD2-e, as built (2026-12-04, the laptop)

Branch `wide-image/WD2-e` off `wide-image/stage-d` `b37e8d59`. Built as 9.2
sized it:

- `os::FixLoadAddress(argv, &error)` (`src/os/process.h`, POSIX only;
  `src/os/posix/process.cpp`): reads the personality; with
  `ADDR_NO_RANDOMIZE` already set answers Fixed; otherwise sets it, checks it
  took, puts `BOF3X_FIXED_BASE_EXEC=1` in the environment and `execv`s
  `/proc/self/exe` with the same arguments. The new image finds the flag set
  and the marker (which it takes out of the environment) and answers Fixed;
  if the flag is still missing there it answers Refused and does not execute
  again. A failed `personality` or `execv` puts the persona and the
  environment back and answers Refused with errno.
- The based ELF's `main` (`src/hook/exe_host_posix.cpp`) calls it first,
  unless `BOF3X_ASLR=1`, and logs one `start-up: the ELF at ...` line once the
  log is open: one base, a random base by `BOF3X_ASLR=1`, or a random base
  the system kept (with errno). The narrow ELF and Windows are untouched (the
  call is under `BOF3X_BASED`; the declaration under `!_WIN32`).
- No ledger entry: no game behaviour changes; a based ELF computes what it
  computed at any base (9.2).

Measured, the based tree `build-linux-x86_64-based` (`-j 2`, incremental),
the runs in `~/bof3x-runs/wd2e/` on the laptop:

- **The self-test** (`BOF3X_SELFTEST_ONLY=1`): exit 0, 10,479 log lines, the
  self-tests passed, the log's `bof3x started ... (the ELF at
  0x555555554000..)` after the one exec.
- **EXACT across processes:** the craft `y2b4`'s take at `Frame_Counter`
  276 (Y2b's form, `BOF3X_QSPORTABLE=0`), the ELF started bare: both
  processes at `0x555555554000`, the second `restored` (EXACT), **equal for
  1,089 ticks**. Again on the final build (after the width census's change
  below): the same.
- **`BOF3X_ASLR=1`:** each process at its own random base (`0x638374413000`,
  `0x632996062000`), the second `restored PORTABLE` (by name, task 0 at site
  27), **equal for 1,089 ticks**.
- **The ten routes against the references** (2.3: the narrow ELF's hashes at
  `1ee0bf5d`, `~/bof3x-runs/wc3_1203/sh_narrow`; stage C's `sh_lane.sh`
  conditions, Direct3D 11 on the Radeon, no language): `caughFish` 3,881,
  `combat` 2,602, `cutsceneAndNue` 7,396, `dragonTransform` 4,322,
  `field_menu` 1,409, `masterAndManillo` 5,505, `menu_screens` 1,729, `shop`
  3,137, `whelpBoss` 13,163, `worldMapAndAreaTransition` 2,113 ticks:
  **identical on every tick of all ten**; each run ended `done`, no Fatal,
  `music_heard.py` 0.
- **The censuses:** `os_census.py --check`, `--headers`, `--boundary`,
  `width_census.py --check` and `--check-based --no-bare-code` (the first
  version cast `personality`'s argument to `unsigned long`, a new `long`
  site; the casts are gone), `reloc_census.py --check`, `reloc_bare.py
  --check`, `data_census.py --strict`, `tu_census.py --check --strict`,
  `yield_audit.py --check`: all ok.

**Not checked:** the i686 `codegen_same.py` (the desktop's; no 32-bit file
compiles the change); the launcher's own start of the game (it starts the ELF
as the harness does, and the exec keeps the process id); a sandbox that
refuses `personality` (Flatpak, a Steam runtime container): by the code it
logs the refusal and loads by name; `linux_tree.py --check`,
`fnptr_census.py --check`, the AST cast census: CI's.

### 9.5 WD1-l, as built (2026-12-04, the laptop)

Branch `wide-image/WD1-l` off `wide-image/stage-d` `4cc449b8`. Held until
WD1-w merged (they share `CMakePresets.json` and `build.yml`; section 3,
D1); then the round branch at `d0cf4962` (WD1-w, WD1-s) merged into it: one
conflict, the build presets' list, where each side had dropped its own
`-based` row (resolved to `i686`, `x86_64`, `linux-x86_64`). The merged tree
built incrementally and passed `check` and `start` again before the merge
into the round branch.

| File | What changed |
|---|---|
| `CMakePresets.json` | `linux-x86_64` sets `BOF3X_BASED` ON; the `linux-x86_64-based` configure and build presets are gone (call 5) |
| `cmake/linux_target.cmake` | the ELF's options and link are the based ones alone (`-fPIE`, `-pie`, `window_room.cpp`); `BOF3X_BASED` OFF on Linux is a configure error naming WD1-l. The narrow link's base flag (`_linux_base_flag`, `:64-86`) is left for WD2-k, unused |
| `.github/scripts/linux-build.sh` | one preset; `check` holds the based shape (`bof3x` DYN and PIE, its first segment at 0; the launcher EXEC); `start` no longer asks for the based preset |
| `.github/workflows/build.yml` | the `linux-x86_64-based` job folded into `linux-x86_64`: its `start` step after the census; the text says the job is the based ELF |
| `.github/workflows/release.yml` | the `linux` job runs `start` after `check`; its text names the based ELF |
| `tools/make_release.py` | `--linux` refuses an ELF that is not type DYN (a narrow ELF left in a build folder configured before the flip) |

Measured on the laptop, `build-linux-x86_64` configured again with the
preset (it had been the narrow tree) and built from it at `-j 2`:

- **The CI script's steps:** `check` passes (`bof3x` type DYN, its first
  LOAD at 0; the launcher EXEC); `selftest` passes (the launcher's pages,
  `key_host`: 329 checks, 0 failed); `start` passes (the ELF stops at
  `FATAL: data: BOF3X_EXEIMAGE unset`, exit 3, as the step wants).
- **The same code as the routes' ELF:** the `.text` of this tree's `bof3x`
  and of `build-linux-x86_64-based`'s (WD2-e's, 9.4, the ten routes
  identical to the references) are the same size and differ in one byte:
  the version tag `EnsureBuild` writes into a quicksave (`movl $0x302e31`,
  "1.0", against `$0x322e31`, "1.2"), the tag each tree was configured with
  (F7). So the ten routes of 9.4 stand for this tree; they were not run
  again.
- **A beta.2 quicksave loaded by the new build** (gate 3; R4): the release's
  own `bof3x-v0.1.1-beta.2-linux-x86_64.tar.gz` (downloaded from the
  project's release, no game data), its ELF taking stage C's six takes
  (`takes6.txt`: `c901`, `s1111`, `s290`, `w681`, `mm3320`, `wb1090`;
  `quicksave_check.py matrix`, no language, `BOF3X_SCALE=2`), each loaded
  by beta.2 itself and by this tree's ELF: **beta.2 EXACT and the based ELF
  PORTABLE, all twelve equal tick for tick** (489, 490, 448, 480, 479 and
  297 ticks). `~/bof3x-runs/wd1l/q_beta2/results.tsv`.
- **The release dry run:** `make_release.py --linux --keep-debug --version
  v0.1.0` (the tree's configured tag; another tag is refused, as it should
  be) writes the tarball with the based ELF (type DYN) beside the launcher,
  the three libraries and the runtime, "game-data scan: clean". Against the
  beta.2 folder (a narrow ELF) it refuses with the new message.
- **The function-pointer census on the based tree** (`fnptr_census.py
  --build build-linux-x86_64 --check`, as CI's `census` step now runs it):
  878 translation units, 0 parse errors, 2,929 sites, 25 waiting (its
  `WAITING` list), **0 failing**; exit 0.

**Not run here:** the `release` workflow itself (a tag in a fork); the
strip step on the based ELF (`strip_symbols.py --linux`; the dry run kept
the debug sections); `linux_tree.py --check` (its view is the narrow one
until WD2-t, and it compiles the tree with its own flags, so the flip does
not move it).

### 9.6 WD2-o's POSIX part, as built (2026-12-04, the laptop)

Branch `wide-image/WD2-o-posix` off `wide-image/stage-d` `20d7af9d`. The
owner's split (2026-12-04): the laptop takes WD2-o's POSIX files; the four
files every 64-bit build compiles (`file_token.cpp`, `crt_rest.cpp`,
`task_switch_x86_64.h`, `crash.cpp`) go to the desktop with the Win32 ones
(`exe_host.cpp`, `host_win32.cpp`, `stackwatch_win32.cpp`).

- **`src/hook/exe_host_posix.cpp`:** the census's nine rows. Each of the
  file's 19 `#if defined(BOF3X_BASED)` blocks keeps its based branch and
  loses its `#else`: the narrow `PreInit` (the span reserved at
  0x400000, the header page written, row 2's fence of a moved base), the
  narrow `kGuardLo`, `Native` and `WordEnd`, the free-run walk's narrow
  half, the slots' read of a thunk's jump target, the hinstance, and the
  narrow tail of `Fence` (its log lines and row 2's refusal, unreachable
  after the based `return`). `kGuard` and `Reserved::fence_errno` went with
  them (nothing reads them). The file now refuses a build without
  `BOF3X_BASED` (`#error`, naming WD1-l). F6's line: the rebase's log says
  "a token each, which the lookup turns into our function: bind.cpp", as
  WC4-t made the Windows twin say. The header and four comments no longer
  describe the narrow ELF.
- **`tools/linux_probe/linux_tree.py`:** `exe_host_posix.cpp` joins
  `BASED_ONLY` (compiled with `-DBOF3X_BASED`), or the tree's narrow view
  would meet the `#error`. A WD2-t file; two lines, named here for the
  desktop.
- **Left: `src/hook/crash_posix.cpp`'s two rows** (`Where`'s and
  `Crash_Start`'s `#else`). `tools/linux_probe/crash_catch_test.sh` compiles
  the file without `BOF3X_BASED`, and its based view does not link:
  `Bind_OwnEntry`, `Bind_TableLo`, `Bind_TableHi`, `Bind_VaOf` and
  `Bof3_Window` undefined (clang, 2026-12-04). The rows and the probe must
  change together: **given to WD2-t** with the probe.

Measured, `build-linux-x86_64` (the based tree since WD1-l), incremental:

- The build: clean, no warning in the file. `linux-build.sh check` and
  `start`: pass; the start's log has WD2-e's one-base line.
- **The ten routes against the references** (stage C's `sh_lane.sh`
  conditions, as 9.4): `caughFish` 3,881, `combat` 2,602, `cutsceneAndNue`
  7,396, `dragonTransform` 4,322, `field_menu` 1,409, `masterAndManillo`
  5,505, `menu_screens` 1,729, `shop` 3,137, `whelpBoss` 13,163,
  `worldMapAndAreaTransition` 2,113 ticks: **identical on every tick of all
  ten**; each ended `done`, no Fatal, `music_heard.py` 0.
  `~/bof3x-runs/wd2o/`.
- **`linux_tree.py --check`** (with the file in `BASED_ONLY`): 847 files,
  847 compile, 0 wait; ok.
- The censuses: `os_census.py --check`, `--headers`, `--boundary`;
  `width_census.py --check`, `--check-based --no-bare-code`;
  `reloc_bare.py --check`; `data_census.py --strict`; `tu_census.py --check
  --strict`: ok. `reloc_census.py --check`: ok, two counts lower than the
  committed file (`addr_eq` 115 to 113, `ptr_sub` 78 to 77: sites in the
  removed branches); the file is the coordinator's to regenerate after the
  merge (section 2, item 4).

### 9.7 WD3's Linux proof, as run (2026-12-04, the laptop)

The round tip `1d4fd2ff` (wave D2 complete), the based ELF built from
`build-linux-x86_64` at `-j 2` (785 steps), Direct3D 11 on the laptop's
Radeon. One game at a time, the machine otherwise quiet. Runs in
`~/bof3x-runs/d3/` on the laptop.

**The references, kept (WD0-x's Linux half):** the narrow ELF's ten hash
sets at `1ee0bf5d` copied to `~/bof3x-runs/refs/linux-narrow/` with
`SHA256SUMS` and a README (what they are, how they were run, never to be
regenerated from a based build).

| Proof | Result |
|---|---|
| The self-test (`BOF3X_SELFTEST_ONLY=1`) | exit 0, 10,479 log lines, no Fatal; the self-tests passed |
| The ten routes against the references (stage C's `sh_lane.sh`: `orig6`'s settings, no language, `BOF3X_MUSIC_LOG=1`) | **identical on every tick of all ten**: `caughFish` 3,881, `combat` 2,602, `cutsceneAndNue` 7,396, `dragonTransform` 4,322, `field_menu` 1,409, `masterAndManillo` 5,505, `menu_screens` 1,729, `shop` 3,137, `whelpBoss` 13,163, `worldMapAndAreaTransition` 2,113; each `done`, no Fatal, **`music_heard.py` 0 on all ten** |
| The quicksave matrix with beta.2's narrow takes (`v0.1.1-beta.2`'s Linux ELF from its release tarball takes `takes6.txt`'s six; it and the tip load each) | beta.2 EXACT and **the tip PORTABLE, all twelve equal tick for tick** (`c901` 489, `s1111` 490, `s290` 448, `w681` 480, `mm3320` 479, `wb1090` 297 ticks) |
| One `BOF3X_FPS_LOG` pair (the player's defaults, no state hash; stage C's `fps.sh`) | `worldMapAndAreaTransition`: beta.2 and the tip both 30 drawn / 30 logic a second (median), no second under 30; draw step median 0.27 / 0.26 ms. `combat`: the same, 0.24 / 0.20 ms |

**The upgrade path** (as beta.1's on Windows, STATUS (3); `~/bof3x-runs/d3/up/`):

1. **A beta.2 install made by beta.2:** its tarball extracted, its README's
   steps 2 and 3 (`runtime/python` by `venv`, Pillow 12.0.0 and capstone
   5.0.7), the PC CD and the US disc added (`importer.py sources add`) and
   `importer.py setup`: done in 227 s.
2. **Played as beta.2, through its own launcher:** two saves put in slots 0
   and 1 (`combat`, `bridgeWalk`); `c901`'s take recipe: the game started by
   `bof3x-launcher`, `this build: v0.1.1-beta.2 ... at 0x10000000` (the
   narrow ELF), F6 at `Frame_Counter` 901, portable. Beta.2's launcher saved
   its `bof3x.ini` (164 lines, 91 keys).
3. **Upgraded in place:** a tarball of the tip (`make_release.py --linux`,
   the tree tagged `v0.1.2-d3up` for this test; "game-data scan: clean")
   extracted over the install folder. `importer.py stale`: two parts, the
   music and the program data (`symbols.toml changed`).
4. **The launcher's start** (`--check --start`): it names the install stale
   with those two parts. **No:** nothing starts, and every file of `game/`
   and `cache/` is as it was (size and time). **Yes:** the rebuild runs, 167
   s, and the launcher's stale check after it says "the install is not
   stale".
5. **What came through:** the three save files (slots 0, 1 and the
   quicksave) are the same bytes; `bof3x.ini` keeps all 91 of beta.2's keys
   with their values.
6. **The tip on the upgraded install, through its launcher:** the ELF at one
   base (WD2-e's line), `this build: v0.1.2-d3up ... at 0x555555554000`;
   **beta.2's quicksave `restored PORTABLE`** (taken by v0.1.1-beta.2,
   64-bit; task 0 at site 1) and the run to `done`; **slot 0's save loaded**
   and `combat` to recipe frame 2,620, `done`. No Fatal and no CRASH in
   either log.

**Not covered here:** a person at the window (the question answered by the
check's script, not clicked); the release workflow itself; an install with a
mod; the PSP's sources (the test install has the PC CD and the US disc).
