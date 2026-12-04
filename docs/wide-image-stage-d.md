# The wide-image round, stage D: every 64-bit build based, staged

**Status:** DRAFT; the laptop's lane launched 2026-12-04 (section 7 call 7:
WD0-e run and WD2-e built, section 9; WD0-p moved to the desktop), the
desktop's held.
Staged on `main` `428d07e0` (2026-12-04,
the PR #319 merge; stage C merged as PR #316). Stage D of
[`wide-image-round.md`](wide-image-round.md) section 4, cut into units for a
coordinator to launch wave by wave, as
[`wide-image-stage-c.md`](wide-image-stage-c.md) cut stage C. Nothing is
launched from this doc until the owner says so. Nothing under `src/` was
changed to write it, nothing was built, and no game ran. The counts in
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

Stage C's results are in PR #316's comments alone. `wide-image-stage-c.md`
still says "STAGED, not launched", and so do STATUS (lines 22-23) and HANDOFF
item 000 (lines 69-74). Today (`grep -n "as run" docs/wide-image-stage-c.md`:
no match).

### 1.2 Stage C's open findings

| # | Finding | Where measured | What stage D does |
|---|---|---|---|
| F1 | **The based ELF never loads its own quicksave EXACT.** The PIE loads at a new address each run (`quicksave   this build:` gives `0x5E9641D2E000`, `0x6055934D6000`, ...), so `dll_base` never matches and every load goes by name. On Windows the based DLL is linked high at a fixed base and loads EXACT | PR #316, the laptop's 2026-12-04 comment, WC3-q | WD0-e reads the cost; call 1 |
| F2 | **The narrow Windows exe's EXACT load of its own take crashed one tick after the restore** at `s290`, `w681`, `mm3320`: a task on slice 2 sat below a guard page the take's arena walk stopped at. **Fixed by PR #318** (2026-12-04): measured on Windows, all three EXACT and equal for 448 ticks; the Linux narrow ELF equal too (WC3-q) | WC4-r's table; PR #318's body; WC3-q | none: closed |
| F3 | **`s290` compares 448 ticks when the based build took it, 479 when the narrow build did.** The count follows the take, not the loader; the hashes agree to the shorter end. Cause not read | WC3-q; WC4-r (448 in all four cells) | WD0-x reads it |
| F4 | **The stack watch (R6) was run on neither machine.** `BOF3X_STACKWATCH=1` is a Fatal on the ELF (`stackwatch_posix.cpp:35`), so it is Windows-only | WC3-m; WC4-r's list | WD0-s |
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

## 3. The waves and units

Unit names are W for this round, D for this stage.

### Wave D0: the record, a census, probes and three readings (six units, parallel; no `src/` change)

| Unit | Goal | Owns | Machine |
|---|---|---|---|
| **WD0-r** stage C's record | Write "Stage C as run" into `wide-image-stage-c.md` from PR #316's comments (the waves, the eleven Windows faults with their commits, WC3-r/q/m, WC4-r/s/t, the traps), set its status; STATUS's and HANDOFF's stage C lines brought to what ran | `docs/wide-image-stage-c.md`, the stage C lines of STATUS and HANDOFF | desktop |
| **WD0-c** the retirement census | Every narrow-64-only branch, flag, preset, CI job, release step and tool path, one row each: file and line, what it is, **which builds compile it** (i686, i686 moved, narrow x64, based x64, narrow ELF, based ELF), its removal unit. A row any 32-bit build compiles is marked "stays". Output `analysis/narrow64_retire.tsv` and a section of this doc | `analysis/narrow64_retire.tsv`, this doc's section 3a | desktop |
| **WD0-x** the references and `s290`'s count | 2.3's two folders; `main`'s narrow Windows exe on the ten routes against WC4-r's narrow hashes; F3 read (why the based take of `s290` plays 52 fewer logic frames) | scratch, a note in this doc | desktop |
| **WD0-e** the based ELF's EXACT load (call 1) | Read what an EXACT load assumes of our module's address: `dll_base`'s test in `snapshot.cpp`, and every word of ours the snapshot keeps raw. Answer: can the test be made module-relative (or the ELF's load address fixed) in one unit, with no new hash noise? A size in files and lines, and the probe that would prove it | a note in this doc, section 7 call 1 | laptop |
| **WD0-p** Proton and Wine (call 2) | The window probe (`tools/platform_probe/window_probe.cpp`) built for Windows x86-64 and run under UMU-Proton 10.0-4 and the distribution's Wine on the laptop: the 4 GB window by `VirtualAlloc2` with `MEM_ADDRESS_REQUIREMENTS`, the placed stack with the thread block's three fields, `SetThreadStackGuarantee`. Then the based exe's self-test under Proton, then `field_menu`, then the ten routes against the references | scratch, a note in this doc | laptop |
| **WD0-s** the stack (F4) | `BOF3X_STACKWATCH=1` on the based Windows exe on the ten routes: the deepest use against the guard, per route, beside the narrow exe's | scratch, a note | desktop |

### Wave D1: the flip (two units, one per system; after D0, and after WD0-p passes)

| Unit | Goal | Owns | Machine |
|---|---|---|---|
| **WD1-w** Windows x86-64 based | `x86_64` builds based (`BOF3X_BASED` on for the 64-bit tree); `x86_64-based` removed (call 5); `build.yml`'s two x86-64 jobs become one, the AST cast census its last step; `release.yml`'s `win-x64` zip from the based tree; `make_release.py`'s checks of the based PE (the stamp, no `.stub`); the signing step on the based PE (jsign); the developer launcher's `--host exe` finds it | `CMakePresets.json`'s Windows rows, `CMakeLists.txt`'s option default, `.github/workflows/build.yml`'s x86-64 job, `release.yml`'s Windows half, `tools/make_release.py`'s Windows half | desktop |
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

## 4. Risks

| # | Risk | Evidence | Cheapest probe |
|---|---|---|---|
| R1 | A removal moves the 32-bit build (the `#else` trap of 1.3) | 1.3: the narrow branches are shared with i686 | WD0-c's "which builds compile it" column; i686 `codegen_same` after every unit |
| R2 | Wine lacks `MEM_ADDRESS_REQUIREMENTS` or places the window differently, so the `win-x64` zip stops working for tier 1 players | not run (F5) | WD0-p's probe, before any of D1 |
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

**Open:**

7. **Launch.** The laptop's lane launched at the owner's word, 2026-12-04
   ("start on the laptop track work"): WD0-e is run and WD2-e built
   (section 9). WD0-p moved to the desktop's lane the same day (the owner:
   "the desktop can take over WD0-p"). The desktop's lane is held until the
   owner's word.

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
