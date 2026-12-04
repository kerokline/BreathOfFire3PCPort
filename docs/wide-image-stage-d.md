# The wide-image round, stage D: every 64-bit build based, staged

**Status:** DRAFT, launched 2026-12-04 at the owner's word (call 7): wave
D0's desktop units first; the laptop's WD0-e and WD0-p after Y2b. Staged on
`main` `428d07e0` (the PR #319 merge; stage C merged as PR #316). Stage D of
[`wide-image-round.md`](wide-image-round.md) section 4, cut into units for a
coordinator to launch wave by wave, as
[`wide-image-stage-c.md`](wide-image-stage-c.md) cut stage C. Sections 1 to 8
are the plan as staged: nothing under `src/` was changed to write it,
nothing was built, and no game ran. The counts in
section 1 were measured today with the commands named beside them; what was
sized by reading is in section 8.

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

### Wave D2: the removals (four units, disjoint by file; after D1)

Each removes WD0-c's rows marked with its name, and nothing a 32-bit build
compiles.

| Unit | Goal | Owns | Machine |
|---|---|---|---|
| **WD2-b** the bind and the code words | `bind.cpp`'s narrow x86-64 rows (the `rel32` jumps, `Bind_ImportThunk` on x86-64), the nine `Key()` calls, `code_word.h`'s and `image_base.h`'s narrow-64 branches; `based_code_words.tsv`'s `narrow_call` rows fall to what i686 still needs | `src/hook/bind.*`, `src/common/code_word.h`, `src/common/image_base.h` | desktop |
| **WD2-k** the links and the writers | The 64-bit fixed low DLL base (the i686 DLL keeps `:509`'s base), the 64-bit `bof3x-A00000.exe` (the based build moves by `BOF3X_IMAGEBASE`), `make_exe.py`'s narrow 64-bit writer path, the narrow ELF's `-fno-pie` and `-Ttext-segment` | `CMakeLists.txt`, `cmake/`, `tools/make_exe.py` | desktop |
| **WD2-o** the start-up, the window, the arena | The narrow-64 start-up paths in `exe_host.cpp`, `exe_host_posix.cpp`, `exe_window_win32.cpp`, `window_room.cpp`, the low arena's narrow placement, the diagnostics' narrow-64 lines (`gapwatch.cpp`, `crash*.cpp`, `stackwatch_win32.cpp`), `render_shim.cpp`, `file_token.cpp`; F6's line | those files; POSIX on the laptop, Win32 on the desktop, by file | both |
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
cause. **Not run:** the Linux half; the laptop can confirm it by
re-running WC3-q's `s290` cells with `--keep 600`, or by reading its
four `load_*.sh` tails (the 448 files end on a whole record, the 479
files one 4,096-byte block later, mid-record 501).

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
  `CheckLayout` (`exe_host.cpp:159-167`) stops it: `FATAL: layout: the
  main thread's StackLimit 0x200000060000 is not the stack guarantee's`.
  Wine's `SetThreadStackGuarantee` returns success and stores
  `GuaranteedStackBytes 0x10000`, but neither raises `StackLimit` nor
  makes guard pages, which `placed.cpp:115-127` (`05d4e24a`, R6) takes
  from Windows (`StackLimit` `0x72000`). The same binaries' self-test
  exits 0 on Windows. Under Wine a window-stack overflow ends unreported
  whatever the guarantee does.
- **Call 2: the flip waits** on a fix in `exe_host.cpp` / `placed.cpp`
  that accepts Wine's shape, then this unit's self-test, `field_menu` and
  ten routes under Proton (runner ready:
  `D:\bof3x-runs\sd\wd0p-scratch\hash_p.py`, `selftest` first). Anything
  after `CheckLayout` under Wine is not yet reached.

## 4. Risks

| # | Risk | Evidence | Cheapest probe |
|---|---|---|---|
| R1 | A removal moves the 32-bit build (the `#else` trap of 1.3) | 1.3: the narrow branches are shared with i686 | WD0-c's "which builds compile it" column; i686 `codegen_same` after every unit |
| R2 | Wine lacks `MEM_ADDRESS_REQUIREMENTS` or places the window differently, so the `win-x64` zip stops working for tier 1 players. **Window half retired; the start-up's stack check fails under Wine instead** (section 3b, WD0-p) | WD0-p under UMU-Proton 10.0-4 and Proton's wine | WD0-p's probe, before any of D1 |
| R3 | The based PE trips the signing step or Windows Defender (memory "Defender and the launcher": local launcher builds were quarantined before) | not run: no based PE has been signed | WD1-w's release dry run; a signed based exe started on the desktop |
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
| **Desktop** | WD0-r, WD0-c, WD0-x, WD0-s; WD1-w; WD2-b, WD2-k, WD2-t, WD2-o's Win32 files; WD3's Windows proof and the docs | runs i686 `codegen_same.py` on every laptop unit after its merge |
| **Laptop** | WD0-e, WD0-p; WD1-l; WD2-o's POSIX files; WD3's Linux and Proton proof | the only real Linux GPU driver (radv) and the Proton install |

## 7. The owner's calls

**Answered 2026-12-04:**

1. **The based ELF's EXACT load (F1).** "If the exact load is cheap enough,
   let's do it; otherwise, as long as the core of between-build and
   between-install quicksaves is satisfied, we can accept the only-by-name
   loads." So: WD0-e sizes it; if it is one unit's files and adds no hash
   noise, it is built in D2 (a fifth unit, `snapshot.cpp`'s owner); if not,
   by-name is the based ELF's path and this doc says so. The requirement
   either way: a quicksave taken by any build loads in any other and plays
   on equal (WC3-q's matrix).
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

7. **Launch: given 2026-12-04.** Wave D0's desktop units (WD0-r, WD0-c,
   WD0-x, WD0-s) launched that morning; the laptop takes WD0-e and WD0-p
   after its Y2b work.

8. **`crash_report.py`'s narrow-ELF path: removed with 1.0** (the owner,
   2026-12-04). It is the `ET_EXEC` test (`:234`) and two docstring lines
   (`:198-204`). Without it the script still prints a beta.2 Linux log's
   `CRASH` lines but names none of the engine's addresses, and nothing else
   names them; so it stays while beta builds are in players' hands. WD2-t
   leaves it.

## 8. Not verified

- **Nothing here was built or run.** 1.2 is read from PR #316's comments;
  1.3's counts were measured on `428d07e0` with the commands beside them.
- **The size of the removals** is by reading: WD0-c measures it. WD2-o is
  the least known (the start-up's narrow paths are interleaved with the
  32-bit ones).
- **The release workflow on a based binary** has not run; nor the signing.
- **Wine and Proton** with the based exe: not run (F5).
- **Other Windows versions** and other GPUs: as stage C's section 8.
