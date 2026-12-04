# The wide-image round, stage B: the rewrites, staged

**Status:** STABLE (stage B merged: waves 0 to 3 as PR #312, 2026-12-02; waves 4 and 5 as PR #315, 2026-12-03. 2026-12-01: wave 0 run on the laptop and merged into `wide-image/stage-b`
off `main` `133acb6a`, section 3 "Wave 0 as run"; waves 1 to 3 and the other spellings merged, the desktop's D-gate for waves 0 to 2 passed (0 differ), the narrow Linux ELF's ten routes identical to the base, and call 4 done (`--check-based --no-bare-code` in CI), 2026-12-02; the yield
track's Y1 is merged, PR #309; PR #312 merged as `main` `c06ca0a5`, the desktop's wave 3 gates and D-routes
passed, section 3; waves 4 and 5 run on the desktop on `wide-image/stage-b2`, merged as PR #315 on 2026-12-03, their gates and the ten routes on the Windows exe hosts and the narrow Linux ELF passed,
2026-12-02, section 3 "Wave 4 as run" and "Wave 5 as run"). The staging below was written on `wide-image/round` at `b6feeade`, the head of
PR #307, stage A, and its counts are that tree's unless a line says otherwise. Stage B of
[`wide-image-round.md`](wide-image-round.md) section 4, cut into units for a
coordinator to launch group by group. It waits for stage A's merge
(`wide-image-round.md` 6, call 6). Every count below is from the commands
in section 1, re-run today on this tree, unless a line says otherwise.

## 0. The shape in one paragraph

Stage A designed the based image and counted its sites
([`based-image-design.md`](based-image-design.md) 11). Stage B rewrites
them in the builds that exist, so that the 32-bit build's machine code does
not move (`tools/codegen_same.py`, 0 differ) and the narrow 64-bit builds
compute what they compute today. One wave of helpers and tools comes first
(W0). Then ten directory units take the widenings of WB1 and WB4 together,
one owner per file, with the `PatchBytes` sites of those files (WD1 to
WD10, waves 1 to 3, beside WB2). Then the objects of ours (WB3, wave 4) and
the start-up and the switch (WB5, wave 5). A separate, optional track names
the 16 unnamed yields (Y1, Y2), so that a quicksave under the PIE based
build loads across runs. It does not depend on stage B, but it shares four
directories with wave 3.

## 1. The counts, re-derived

| What | Count | Command, or source |
|---|---|---|
| widenings, by side | `image` 94 + `word` 455 = **549** in **236** files (WB1); `code` **495** in **340** files (WB4); `value_in_pointer` 2 | `python3 tools/width_census.py --based --based-out <scratch>`: the same rows as `analysis/based_census.tsv`; side counted from column 6 of class `widen` |
| files with both a WB1 and a WB4 row | 87; the union is 489 files | the same TSV |
| `--check-based` today | "no new bare widening, every crossing read; ok": 1,046 widenings, 26 other spellings, 5,081 helper uses, 343 crossings read, 0 unread | `python3 tools/width_census.py --check-based` (29 s) |
| `PatchBytes` sites that narrow a switch of ours | **97 in 67 files**: 85 direct `Low32(&g_x)` (61 files), 9 through a per-file helper (`Address`, `AddressOf`, `Addr`), 3 through a bare cast (`commu.cpp:700`, `commu_board.cpp:2976`, `d3d_draw.cpp:152`) | `analysis/based_verdicts.tsv`, rows whose reason names `PatchBytes`; the 85 by a scan of balanced `PatchBytes(...)` arguments over live files |
| crossings by verdict | 87 `move`, 22 `handle`, 206 `never`, 14 `heap`, 7 `image`, 4 `open`, 2 `door`, 1 `code`; `move` and `handle` in 28 files (32 with `open` and `door`) | `analysis/based_verdicts.tsv` column 8 |
| **`image_local` rows** | **679 in 265 files: 537 `narrow_call` and 142 `low32`** | `analysis/based_census.tsv`, column 5 `image_local` |
| the yield audit | 50 statements, 50 rows, 0 differences; 16 live and unnamed: 14 class (a), 2 class (b); places 21 to 73 | `python3 tools/yield_audit.py --check`; `analysis/yield_audit.tsv` columns `places_min`, `places_max` |

**One count differs from what stage A's notes say.** HANDOFF item 000 says
"the 537 `image_local` rows want a reading". The 537 are the `narrow_call`
rows alone (the census doc's table, [`based-image-census.md`](based-image-census.md)
1). **`g_warp_message`'s two stores are not among them:** they are `low32`
rows (`field_7.cpp:548, 549`, detail `image_local`). So the reading is of
**679 rows**, not 537 (unit W0-r).

**A second one.** [`based-image-design.md`](based-image-design.md) 9.2 says
"7 rows change" of the 23 two-step narrowings: `gpu_2.cpp:198` (WB1),
`mp3.cpp:119` (WB3), `crash.cpp:133`, `crash_posix.cpp:386` and
`exe_host_posix.cpp:220, 221, 267` (WB5). Its table also gives the four
diagnostic rows (`gapwatch.cpp:323`, `stackwatch_win32.cpp:80`,
`stallwatch.cpp:124, 129`) a change in WB5. So 11 rows change if those are
counted. WB5b takes all four either way.

## 2. The method, as the 64-bit round's

As [`x64-build-round.md`](x64-build-round.md) section 2 and 4, and
[`wide-image-round.md`](wide-image-round.md) 3:

- **Every change lands in the builds that exist.** On the 32-bit build each
  new helper is a macro that expands to today's tokens
  ([`based-image-design.md`](based-image-design.md) 3.1, as `Low32` is a
  macro there: `image_base.h:141-149`). So each unit's gate is
  `codegen_same.py`, 0 differ, on i686.
- **The narrow 64-bit builds keep their code by construction**: `Wide` is
  the zero-extension there and `CodeFn` the cast (design 3). Their state
  hash is checked once a wave, not once a unit.
- **One owner per file.** WB1 and WB4 share 87 files (section 1). The design
  asks that "two groups never edit one file at once" (design 11). So each
  directory unit takes both groups' rows in its files, and the `PatchBytes`
  sites in them too (design 5.5 made those a wave of their own; folded here
  so a file is opened once). WB3 and WB5 come after, in waves of their own.
- **Generated files are the coordinator's.** `analysis/width_census.tsv`
  (CI's `--check`), `analysis/based_census.tsv` and
  `analysis/based_code_words.tsv` are regenerated by the coordinator after
  each merge (`python3 tools/width_census.py` and `--based`). A unit does
  not commit them, so parallel units cannot conflict in them. Both checks
  fail only on a row the committed file lacks (`width_census.py:1430-1432`),
  so a unit that only removes bare rows passes against the old file.

### 2.1 Where the gates run

| Gate | Laptop | Desktop | CI |
|---|---|---|---|
| `codegen_same.py` on i686 | **no**: it reads `*.obj` alone (`codegen_same.py:202`), looks for `llvm-objdump` by that name (`:187-196`; the laptop has `/usr/bin/llvm-objdump-21`), and there is no i686 build (no llvm-mingw: `CLAUDE.local.md`) | yes | no job runs it |
| the x86-64 Windows and i686 builds compile | no | yes | yes, every push (`build.yml`, jobs `i686`, `x86_64`) |
| the Linux build compiles, the self-test | yes (`linux-x86_64`, `-j 2`) | - | yes (`build.yml`, `linux-x86_64`) |
| the hosted shadow suite (`BOF3X_SHADOW='*'`, 899 s on the desktop: [`hardening-1123.md`](hardening-1123.md) 2) | no: it runs in `BOF3.exe` | yes | no |
| the ten state-hash routes, narrow Linux ELF | yes (`orig6`'s conditions, [`state-hash.md`](state-hash.md) 6) | - | no |
| the ten routes, narrow Windows exe hosts | no | yes | no |
| `width_census.py --check` / `--check-based` | yes (29 s each) | yes | `--check` yes (`checks.yml:171-172`); `--check-based` not yet (call 4) |
| `fnptr_census.py --check` | no: over 15 minutes (`CLAUDE.local.md`) | - | yes (`build.yml:337`) |
| `yield_audit.py --check` | yes (under a second) | yes | no |

So the laptop writes and compiles the Linux side and runs the Linux routes;
the desktop runs i686 `codegen_same.py` and the hosted suite **once per
wave**, on the wave's merged tip against the wave's base. A unit on the
laptop is merged on its Linux compile, the census checks and a green CI;
the wave is closed by the desktop's run. If that run finds a difference,
the unit whose files differ reopens. This is a looser gate than the 64-bit
round's per-unit `0 differ`; call 5 asks whether to buy it back.

A fresh worktree's first Linux build is the full build, about 25 minutes at
`-j 2` (`CLAUDE.local.md`). `/usr/bin/ccache` is installed and CI's Linux
job uses it (`build.yml:295-300`); configuring a unit's worktree with
`-DCMAKE_CXX_COMPILER_LAUNCHER=ccache` should share objects between
worktrees. Not measured here.

## 3. The waves and units

The waves are a batching for the gates and for the yield track's files.
They are not a dependency inside stage B's waves 1 to 3: the ten directory
units are disjoint by directory and all need only W0-h. **On the laptop at
most two agents run at once and one heavy process at a time** (a build or a
game run behind one `flock`, as [`state-by-name-round.md`](state-by-name-round.md)
4a did). On the desktop a whole wave can run at once.

### Wave 0: the helpers, the tools, the reading, the probe (four units, all parallel)

| Unit | What | Files | Machine |
|---|---|---|---|
| **W0-h** the helpers | `Wide(T, w)` (design 3, 3.1: a macro, today's tokens on i686; on 64-bit a template that refuses a function type); `BOF3_VALUE_IN_POINTER(expr)` (9.3); `CodeFn(T, w)`, `CodeTarget(w)`, `OwnCode`, `CodeSlot32<T>` as the casts and `Slot32` on the 32-bit and narrow builds ([`based-image-code-words.md`](based-image-code-words.md)); the `PatchBytes` native overload, an always-inline wrapper over the word form (5.5); `BOF3_IN_WINDOW` expanding to the declaration (5.1); `DInputWord` / `DInputOf` as `Low32` and the widening (5.4); the `BOF3X_BASED` branch of each, with `Low32` of a function pointer a compile error there (the owner, 2026-12-01, item 12a). With call 3: a compile-only `linux-x86_64-based` preset | `src/common/image_base.h`, a code-word header beside it, `src/hook/detour.h`, `CMakePresets.json` (call 3) | laptop; desktop for i686 |
| **W0-t** the tools | `width_census.py`: read `Wide(`, `CodeFn(`, `CodeTarget(` as the door, not a bare widening; class a cast inside `BOF3_VALUE_IN_POINTER(...)` as `value_in_pointer` by spelling, keeping the `VALUE_IN_POINTER` list (`width_census.py:1019-1022`) until the markers land; **the 12b rule**: in `--check-based`, a bare `widen` row with `side = code` fails (design 9.4; the owner, 2026-12-01). `fnptr_census.py`: follow `CodeFn` and `CodeTarget` as it follows `Code` (`fnptr_census.py:430`), so WA3's some 1,500 sites do not fall to `unresolved` (design 9.4). Optional: `codegen_same.py` given `--ext .o` and `llvm-objdump-NN`, so the laptop can compare two Linux builds' objects (an extra gate; it does not replace i686) | `tools/width_census.py`, `tools/fnptr_census.py`, `tools/codegen_same.py` | laptop (`fnptr_census.py --check` is CI's) |
| **W0-r** the `image_local` reading | Read the **679** rows (537 `narrow_call`, 142 `low32`, 265 files: section 1) for a static of ours that the rule classed `image` because a local holds it, as `out` holds `g_warp_message` (`field_7.cpp:439`, stored at `:548-549`). A second, found by Y1's state hash on 2026-12-01: `fishing_text.cpp`'s `g_lines` and `g_tabs` (`:130`), stored into the image's line and tab records through the local `buffer` (`Addr(buffer)`, `:243, 249`, rows classed `image_local`); `masterAndManillo`'s hash differs at page `0x7E1000` when our `.bss` moves a page, because the state hash does not name those words either. Each one found gets a verdict row (`move`), a line in this doc, and goes to WB3a. Most lie in `src/game/magic` (217), `field` (165), `effect` (91) | `analysis/based_verdicts.tsv`, `docs/based-image-census.md` (a section added) | laptop; no build |
| **W0-p** the Windows window probe | A Windows form of `tools/platform_probe/window_probe.cpp`: `VirtualAlloc2` with `MEM_ADDRESS_REQUIREMENTS` at 4 GB alignment, else reserve 8 GB, release, reserve the aligned 4 GB, retry once (design 2.1). "Owed before stage C step 5" (design 2.1). Run on the desktop and, if it fits, as a Windows job in `probes.yml` | `tools/platform_probe/`, `.github/workflows/probes.yml` | **desktop** |

W0-h merges first: every later unit uses its helpers. W0-t merges before
any WD unit, so `fnptr_census.py --check` in CI follows the new spelling
from the first rewrite.

#### Wave 0 as run (2026-12-01, the laptop; branch `wide-image/stage-b`)

W0-h, W0-t and W0-r ran in parallel, one worktree each, and are merged into
`wide-image/stage-b` (W0-h `a4bf08d2`, W0-t `eea5b393` and `5aade5dc`, W0-r
`1c20e755`). W0-p was done before (`platform-probes.md` 6.1).

- **W0-h.** The helpers are in `src/common/image_base.h` (`Wide`,
  `BOF3_VALUE_IN_POINTER`, `BOF3_IN_WINDOW` with `_ALIGNED` and `_EXTERN`,
  `DInputWord` / `DInputOf(T, w)`, the based `Low32` and `LowBlock`), in the
  new `src/common/code_word.h` (`CodeFn`, `CodeTarget`, `OwnCode`,
  `CodeSlot32`) and in `src/hook/detour.h` (the native `PatchBytes`
  overload). On i686 each is a macro of today's tokens; on the narrow 64-bit
  builds a template named after its door (`WidenWord`, `CodeFnOf`, ...), so
  W0-t's census reads its body as the door. The based branches declare what
  later units define: `image::g_window` (WB5a), `window::RoomTake` (WB3a),
  `CodeLookup` and `OwnToken` (WB2, WB4, stage C), `DInputHandle` /
  `DInputObject` (WB3b), the based `PatchBytes` body. So the based build
  compiles and does not link. `-DBOF3X_BASED=ON` and the preset
  `linux-x86_64-based` build `bof3x_compile` and leave the ELF out of `all`.
  **Measured:** the Linux build, 1,269 steps, 0 errors; its self-test exit 0
  (12,665 log lines). A scratch file compiled in the narrow and based modes;
  each refusal fires where design 3.1 and item 12a say (`Wide` of a function
  type on both 64-bit builds; `Low32` of a function pointer and `OwnCode` of
  an object in the based build only). **The based compile today:** 616 objects
  fail, every error item 12a's refusal (5,985 shown before clang's error
  limit). About 97 % are the four harnesses' `Call` key
  (`scenario_harness.h:168, 172`, `magic_harness.h:72, 76`,
  `area_harness.h:100, 104`, `boss_harness.h:196, 200`), reached by every use
  of a harness: the "25 harness keys" of
  [`based-image-code-words.md`](based-image-code-words.md) 6.1, which are
  hosted only. They hide what else each file holds, so the based error list is
  read again once WD8 gives the keys `OwnCode` or a native key. **Not run:**
  the i686 build (no llvm-mingw here: CI's job and the desktop's
  `codegen_same.py`, the D-gate); the 64-bit Windows build (CI).
- **W0-t.** `width_census.py` reads `Wide(`, `CodeFn(`, `CodeTarget(`,
  `DInputOf(` as doors (`widen_use` rows) only in a file that includes the
  header defining them (the launcher has its own `Wide` functions);
  `OwnCode` and `DInputWord` as `low32` rows that need no verdict; a cast in
  `BOF3_VALUE_IN_POINTER(...)` as `value_in_pointer` by spelling; a narrowing of a
  `BOF3_IN_WINDOW` static as side `room`. **Rule 12b** in `--check-based`: a
  bare code-side `widen` row the committed `based_census.tsv` lacks fails,
  with its own message; `--no-bare-code` fails on every one, for the end of
  wave 3 (call 4). `fnptr_census.py` follows `CodeFn` and `CodeTarget` as it
  follows `Code` (one scratch file; the full `--check` is CI's).
  `codegen_same.py` takes `--ext .o` and `--objdump`, so two Linux builds'
  objects compare (an extra gate, not i686's). **A census gap it found and
  closed (`5aade5dc`):** a cast to a function pointer spelled inline
  (`reinterpret_cast<void (__cdecl*)()>(...)`) was no row. **41 live code-side
  widenings in 24 files** were missed; WB4's count is **536**, not 495, and
  the live `widen` rows 1,093 with the helpers' own bodies.
- **W0-r.** All 679 rows read: 36 narrow an object of ours, and 6 more rows
  outside the set do (the census classed them `image` by a helper's name).
  The finds, the pattern counts and what WB3a takes:
  [`based-image-census.md`](based-image-census.md) section 10. It also gave
  `snapshot.cpp:2631` (PR #308's, newer than the census) its verdict, without
  which `--check-based` failed on `main`.
- **The coordinator.** Regenerated `analysis/width_census.tsv` and
  `analysis/based_census.tsv` on the merged tip, and gave the `PatchBytes`
  wrapper's own `Low32(ours)` (`detour.h:92`) a `never` verdict.
  `--check`: ok, 8,096 live sites. `--check-based`: ok, 1,093 widenings, 346
  crossings read, 0 unread, 536 bare code-side widenings left.

#### The harness keys, as run (2026-12-01; branch `wide-image/WH-keys`, the owner's word)

Taken ahead of WD8, because the keys hid every other based error. The four
harnesses' `Call` (`area_harness.h`, `boss_harness.h`, `magic_harness.h`,
`scenario_harness.h`) keeps today's code on the 32-bit and narrow builds.
In the based build the stand-in path is a `Fatal` and the key is never made:
the fuzz runs only in the hosted 32-bit build, so a 64-bit process never sets
`g_active`. The early return is the same test as today's.

**The based compile after it** (`cmake --build --preset linux-x86_64-based
-- -k 0`, `-ferror-limit=0`): **12 objects fail, 14 errors**, all item 12a
(`Low32` of a function pointer). This is the based work order of
[`based-image-code-words.md`](based-image-code-words.md) 6.1, by unit:

| Site | What | Unit |
|---|---|---|
| `sound_sdl.cpp:1258` `&Create`, `game_clock.cpp:98` `&SessionTickCount` | an import slot bound to ours | WD5 (6.1: `BindSlots` takes them in the based build) |
| `config_text.cpp:418, 475`, `menu_frame.cpp:109`, `menu_verbs.cpp:141`, `yes_no_layout.cpp:368, 375, 377` | a function of ours stored where a word is called | WD9: `OwnCode` |
| `battle_draw.cpp:162` | the same | WD5: `OwnCode` |
| `draw_emit.cpp:220`, `wide_rand.cpp:392` | hosted-only stand-ins (6.1) | WD6: `OwnCode`, for one spelling |
| `kind2_object.cpp:291`, `object_kinds.cpp:512` | a shadow self-test stores a function into a `Slot32` of a function type (`slot32.h:89`) | WD6 |
| `crt_rest.cpp:555` | `Low32(Crt_GetPtd)` for the hosted call trace | WD8 |

`config_text.cpp:475` stores the same function type as `:418`, so clang
names it once; it is listed by reading. Every other object compiles in the
based build. This is the based compile's whole list on today's tree. Other
code-side work (the bare widenings, `PatchBytes`, the objects of ours) is
not a compile error in the based build; the census and the runs find it.

**Two traps from CI on wave 0** (fixed in `c06e8b56`): a 32-bit-only file
(`save_menu_fuzz.cpp`) defined its own two-argument `Wide`, which the 32-bit
macro swallowed - the Linux build never compiles fuzz files, so only CI's
i686 job sees such a clash (renamed `WideNoise`); and
`tools/ledger_switches.py` read the native `PatchBytes` overload as a wrapper
with no literal (it now skips an overload of the API itself).

#### WD1 and WD2, as run (2026-12-01, the laptop, two agents in parallel)

- **WD1** (`src/game/effect`, `e066a4c0`): 20 `Wide`, 149 `CodeFn`, the 8
  `PatchBytes` sites on the native overload; 123 files. Every site was
  today's exact spelling; no row left, none misclassed. The 129 effect
  objects compile narrow and based, 0 errors. `frame_callees.cpp:120, 123`
  store our functions through `Address(reinterpret_cast<const void*>(&f))`,
  not `Low32(&f)`: hosted only (code words 6.1), no based compile error,
  left.
- **WD2** (`src/game/magic`, `boss`, `21a5eb7e`): 17 `Wide`, 109 `CodeFn`;
  98 files. One row misclassed: `ebonfire_ring.cpp:176`, a `Fn` helper the
  census gave side `word`; every caller passes a function type and a
  `Code(...)` word, so it is `CodeFn`. The 195 objects compile narrow and
  based, 0 errors.
- **The coordinator**, after both merged: `--check` ok; `--check-based` ok,
  798 widenings, 338 crossings read, 0 unread, **278 bare code-side
  widenings left** (536 before). A rewrite changes the text of a line that
  also holds a narrowing, and the census keys a row by its text, so a unit's
  `--check` reports those rows as new until the coordinator regenerates
  (WD1: 4). Regenerate before every push.
- **Not run:** i686 `codegen_same.py` (the desktop's D-gate for wave 1), CI's
  `fnptr_census.py --check` (this PR's run), a game run.

#### WB2 and WD3, as run (2026-12-02, the laptop, two agents in parallel)

- **WB2** (`9db71740`): `Slot32<T>`'s 32-bit body is untouched. On the narrow
  64-bit build `Native()` is `CodeFn(T*, v)` for a function type and
  `Wide(T*, v)` otherwise (the same zero-extension); in the based build a
  `Slot32` over a function type is refused (`static_assert`), and
  `CodeSlot<Fn>` is `CodeSlot32<remove_pointer_t<Fn>>` on every build (an
  alias of `Slot32` on the 32-bit and narrow builds, the lookup's cell
  based). `gen_symbols.py` spells the 26 code-table members
  `::bof3::CodeSlot32<void>` from an explicit list, checked both ways (a
  listed name must be a `void *` row; an unlisted row with a code-table name
  fails the run). One file outside its two: `sudden_death_child.cpp`'s
  `CellCall` / `MoteRun` take `const CodeSlot32<void>*`. The full narrow build
  0 errors, the self-test exit 0; the based build the same 14 errors as
  before. **Left:** the two function stores into a slot (`kind2_object.cpp:291`,
  `object_kinds.cpp:512`, WD6) want `cell.v = OwnCode(f)` in the based build
  and today's `cell = f` elsewhere (`v` is `T*` on 32-bit); `AimTable` points a
  cloned `jmp [eax*4 + table]` at our `kTable`, outside the window (WB3a, WD6;
  hosted only today).
- **WD3** (`0fc018b5`): 41 `Wide`, 53 `CodeFn`, the 8 `PatchBytes` sites on the
  native overload (two bare casts among them, `commu.cpp:700`,
  `commu_board.cpp:2976`); 75 files; no row left, no name clash. The 160
  objects compile narrow and based, 0 errors. **Two rows misclassed**
  (`area_29.cpp:43`, `world_map_ours.cpp:45`): as WD2's `ebonfire_ring.cpp:176`,
  a template helper `Fn<T>` / `Raw<T>` over a `T` the census calls `word`,
  every caller passing a function type and a `Code(...)` word, so `CodeFn`.
  **Later units: expect this pattern in per-file template helpers.**
- **The coordinator**, after both merged: `--check` ok; `--check-based` ok, 703
  widenings, 330 crossings read, 0 unread, **227 bare code-side left**; the
  ledger, data, relocation, OS and importer checks pass.

**`main` merged in after Y2a (PR #310, `5f25c268`):** Y2a adds no widening and
no crossing; the based compile of the merged tip is the same 12 objects and
14 errors as before.

#### WD4 and WD5, as run (2026-12-02, the laptop, two agents in parallel)

- **WD4** (`src/game/battle`, `shop`; `dbd5edbb`): 47 `Wide`, 62 `CodeFn`, 1
  `CodeTarget` (`battle_loss.cpp:221`, `Task_Restart`'s `void*`), the 13
  `PatchBytes` sites; 34 files. **19 rows misclassed**: 18 template `Fn<T>`
  helpers the census calls `word` (three of them with no caller) and
  `enemy_op.cpp:424` (a `boss_harness::Hook` called through). Left:
  `dat_load.cpp:60`, `reinterpret_cast<std::uint8_t*>(Img(...))`, a
  `cast_place` row with no `uintptr_t` step. 40 objects narrow and based, 0
  errors.
- **WD5** (`src/game/platform`, `input`, `audio`, `render`, `os`, `common`,
  `launcher`; `652383ae`): 72 `Wide`, 13 `CodeFn`, 1 `CodeTarget`, the 27
  `PatchBytes` sites, 4 `OwnCode`, the 5 markers of design 9.3; 36 files.
  - **The import slots** (`sound_sdl.cpp:1258`, `game_clock.cpp:98`):
    `OwnCode(&f)`, as code words 6.1 lists them; the based build stores the
    own page's token, which `CodeLookup` resolves. **A quiet fault found on
    the way:** `game_clock.cpp`'s `Imp_GetTickCount.Native() == ours` is
    always false in the based build (a slot read as a pointer is never the
    token), which would turn the game clock off with no message; a based
    branch compares the slot's word instead.
  - `win_main.cpp:199`, `Low32(reinterpret_cast<const void*>(ours))` (the exit
    trace's import slot, which the census's `func_ours` rule cannot see
    through the cast): `OwnCode(ours)`. **On i686 its tokens differ from
    today's by that cast alone: the D-gate should look at it.**
  - `gpu_2.cpp:198` (design 9.2): `Low32(reinterpret_cast<void*>(at - 4u)) |
    kLinkFlag`, the same word on 32-bit; the narrow build gains Low32's check.
  - Left, with reasons: `rdata::Const`'s 6 rows (`music.cpp:419, 420, 625,
    626`, `d_input.cpp:284, 371`: the conversion is `Low32(&kCopies[...])`,
    WB3a's); 3 `cast_place` rows; 5 rows in `psx_gte_float.cpp` /
    `psx_gte_transform.cpp` that pass numbers in pointer-typed slots
    (**markers or not is the owner's call**: design 9.3 names eight); 5 rows
    in `launcher.cpp` (addresses in the child process, Windows only); 2 in
    `heap_arena.cpp` (native addresses); the helpers' own bodies.
  - Misclassed: `mp3.cpp:54` (`Frame` is a struct of ours: `Wide`, not code),
    `battle_draw.cpp:47` (a template `Fn<T>`).
  - A dormant clash: `src/os/win32/running.cpp:15` defines a three-argument
    `Wide` and includes no `image_base.h`; it would meet the 32-bit macro if
    it ever did.
  - Windows-only lines edited (CI is their check): `game_window_win32.cpp:37,
    101`, `d_input.cpp:446`. 35 objects narrow and based, 0 errors; the
    self-test exit 0.
- **The coordinator**, after both merged: `width_census` and `reloc_census`
  regenerated (`abs_call` 1,415: WD5's `CodeFn(WNDPROC, ...)` is now read as
  a call through `CodeFn`); `--check` and `--check-based` ok, 507 widenings,
  289 crossings read, 0 unread, **169 bare code-side left**; the ledger,
  data, relocation, OS and importer checks pass.
- **The census's template-helper rule:** 22 rows across WD2..WD5 were template
  helpers `Fn<T>` / `Raw<T>` the census calls `word`. Wave 3 holds more; the
  units follow the type, so nothing is wrong in the tree, but the census's
  `side` for a template helper should come from its callers (a W0-t-sized
  change, before or with wave 3).

#### W3-t, the census's template-helper rule (2026-12-02, the laptop)

`tools/width_census.py` now reads a widening whose target is a template
parameter of the function it is in from that helper's callers: the explicit
template argument at each use of its name in the file (a header's: in the live
files that include it; a use qualified by a namespace the helper is not in is
another function). A function-pointer type (spelled, or an alias the census
knows) votes `fn`, any other pointer `data`, a scalar does not vote (it never
reaches the cast: the `if constexpr (std::is_pointer_v<T>)` helpers). The row's
`type` gains ` [tmpl:fn|data|mixed|scalar|uncalled]`, and ` [fn]` (side `code`)
when every vote is `fn`, or when an uncalled helper is named `Fn`, `Raw` or
`*Fn` (the choice WD4 and WD5 made for three). `mixed` is side
`template_mixed` in the based view, for the unit to decide; `scalar`,
`uncalled` (another name) and `data` keep `word`. A use of a one-line
template helper (`widen_use`) takes its own argument's side. No row key
changes, so `--check` and `--check-based` pass on the tree as it is.

- **On the pre-rewrite base `9d290115`:** the 20 `T` / `To` template helpers
  waves 1 and 2 rewrote to `CodeFn` come out `code` (17 by their callers, 3
  uncalled by the name rule: `battle_phases.cpp:36`, `battle_windows.cpp:43`,
  `battle_draw.cpp:47`); the 3 `F` helpers (`battle_action.cpp:373, 450`,
  `dragon_cmd.cpp:671`) were `code` already. `shisu.cpp:123` stays `word`
  (`[tmpl:data]`).
- **Wave 3's directories, today's tree:** 13 rows `word` -> `code`
  (`core`: `save_menu.cpp:53` uncalled `Fn`, `title.cpp:275`,
  `transition.cpp:435`; `field`: `area_map.cpp:1073`, `field_2.cpp:171`,
  `field_4.cpp:244, 310`, `field_menu.cpp:72`, `member.cpp:136, 184`; `menu`:
  `item_trade.cpp:250`, `menu_windows.cpp:54` uncalled `Fn`; `text`:
  `msg_box.cpp:167`), 2 `word` -> `template_mixed` (`item_trade.cpp:219`'s
  `Fn` and `menu_list.cpp:520`'s `As`: each called with `Handler` and with
  `const unsigned char*` - the unit splits the helper or rewrites at the
  callers). `scenario`, the harnesses and `src/hook` have none. Bare
  code-side widenings left: 182 (169 + 13); `widen_live_fnptr` 148 -> 161.

#### The desktop's D-gate, waves 0 to 2 (2026-12-02; PR #312's comment of that day)

Run on the Windows desktop at the tip `16a8f133` against `9d290115` (the
merge base with `main`, after Y2a), so that a difference would be stage B's
alone. One comparison covers waves 0, 1 and 2.

| Check | Result |
|---|---|
| the i686 build (llvm-mingw) of the tip and of the base | both build, 0 errors |
| `codegen_same.py <base>/build <tip>/build`, code and data | 1,134 objects compared, **0 differ** |
| the hosted shadow suite (`BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*' BOF3X_LANG=original`, a launcher copy with no ini) | `done` in 924 s, exit 0; 922 `MISMATCHES` lines, all 0; no FATAL |
| the exe host's self-test, 32-bit (`BOF3X_EXEFILE=1 --host exe`) | exit 0, 10,422 log lines, no FATAL |
| the same on the moved base (`BOF3X_IMAGEBASE=0xA00000`) | exit 0, 10,422 log lines, no FATAL |

`win_main.cpp:199` (WD5's `OwnCode(ours)`, whose i686 tokens lost a
pointer-to-pointer cast) is among the 0 differ. **So the 32-bit machine code
did not move in waves 0 to 2**, as the helpers' macro form promised. W0-p ran
before (`platform-probes.md` 6.1). **Not run:** the ten state-hash routes on
the Windows exe hosts (D-routes) and on the narrow Linux ELF, owed after
wave 3 (section 5).

#### Before wave 3: the template-helper rule and the marker's name (2026-12-02)

- **W3-census** (`c43280d3`): a widening whose target is a template parameter
  takes its side from the helper's callers in the file (and the files that
  include a header): all function types `code`, all data `word`, both kinds
  `template_mixed` (the unit decides), none `uncalled` (`code` for a helper
  named `Fn` / `Raw` / `*Fn`, else `word`). On the pre-rewrite tree
  `9d290115` the 23 template-helper rows waves 1 and 2 rewrote to `CodeFn` all
  come out `code` and `shisu.cpp:123` stays `word`. In wave 3's directories
  13 rows move to `code`; `item_trade.cpp:219` and `menu_list.cpp:520` are
  `template_mixed`.
- **`BOF3_NOT_ADDRESS` is `BOF3_VALUE_IN_POINTER`** (`501f8547`), the census
  side `value_in_pointer` (the owner, 2026-12-02: the name says what each site
  is; design 9.3). The five GTE rows WD5 left are wrapped: thirteen sites in
  all. The macro is its argument, so no code changes.
- At `501f8547`: the whole narrow tree builds and the self-test exits 0; the
  based compile fails in 9 objects, all in wave 3's files.

#### WD6 and WD7, as run (2026-12-02, the laptop, two agents in parallel)

- **WD6** (`src/game/field`, `31bc60b3`): 54 `Wide`, 58 `CodeFn`, the 14
  `PatchBytes` sites, 6 `OwnCode` (`draw_emit.cpp:220-223`,
  `wide_rand.cpp:392-393`), 4 `BOF3_VALUE_IN_POINTER` (sentinel script ids and
  random values in self-tests); 44 files. **The slot stores**
  (`kind2_object.cpp:291`, `object_kinds.cpp:512`): under `#if
  defined(BOF3X_BASED)`, `cell.v = OwnCode(f)`; the `#else` keeps today's
  `cell = f` line verbatim (one spelling cannot serve all three builds: `.v`
  is `T*` on 32-bit). 4 rows misclassed (`HandlerFieldEvent`,
  `HandlerRest1e`, `area_harness::Hook`: function types the census called
  `word`); the template rows were right. 64 objects narrow and based, 0
  errors: **WD6's four based errors are gone.**
- **WD7** (`src/game/scenario`, `0e2ba003`): 35 `Wide`, 62 `CodeFn`, 4
  `CodeTarget` (`Task_Restart`'s `void*`: `scena_15_2.cpp:1095`,
  `scena_17.cpp:725, 733, 1135`), the 2 `PatchBytes` sites; 23 files; no row
  misclassed, no yield site moved. 47 objects narrow and based, 0 errors.
  `scena_17.cpp:971`'s `Wide` reads a roll entry that in the language roll is
  `Low32` of `g_roll_text`, a heap vector: right in the based build only once
  WB3a moves it (its `move` verdict stands).
- **The coordinator**, after both merged: `width_census`, `reloc_census`
  (`abs_call` 1,417) and `reloc_bare` regenerated - `reloc_bare` keys a row by
  its line's text too, so a rewritten hosted-only line
  (`field_blocked.cpp:436, 437`, Capcom's code read at its VA on purpose)
  reads as new until it is regenerated. **Later units also run
  `reloc_bare.py --check`.** `--check` and `--check-based` ok: **294
  widenings, 273 crossings read, 0 unread, 62 bare code-side left.**
- **The other spellings, a unit of their own after wave 3.** Each WD unit
  left the casts not spelled the macro's way: `reinterpret_cast<T>(Img(...))`
  with no `uintptr_t` step (WD4 1, WD5 3, WD6 10, WD7 5; the census's 27
  "other spellings") and `reinterpret_cast<Fn>(Code(k.v))` (`field_6.cpp`, 7).
  They compile in the based build and compute the wrong place there. Through
  `Wide` / `CodeFn` they gain a `static_cast<std::uintptr_t>` around a 32-bit
  word, which should leave the i686 code as it is but is not today's tokens:
  so one unit, gated by the desktop's `codegen_same.py` at once.

#### WD8 and WD9, as run (2026-12-02, the laptop, two agents in parallel)

- **WD8** (the files directly in `src/game/`, `73b48172`): 54 `Wide`, the 8
  harness macro definitions through `CodeFn(type, ::bof3::CodeToCall(...))` /
  `CodePlaceToCall(...)` (none of their 1,037 uses changed; each use parsed:
  two top-level arguments, no `type` with a top-level comma), `OwnCode` at
  `crt_rest.cpp:555`; 13 files. The full narrow `bof3x_compile` 0 errors.
  Code addresses through `Wide(const void*, ...)` on the harnesses' hosted
  fuzz paths (`StubOf`, `ForOurs`, `boss_harness.cpp:1210, 1400, 1416`):
  `CodeTarget` would change the 32-bit tokens (`void*`, not `const void*`),
  and in the based build `Call` stops before them.
- **WD9** (`src/game/menu`, `core`, `text`; `5401de2b`): 65 `Wide`, 39
  `CodeFn`, 5 `CodeTarget` (task entries), the 25 `PatchBytes` sites, 7
  `OwnCode` (the item-12a sites); 38 files. **The two `template_mixed`
  helpers** (`item_trade.cpp`'s `Fn`, `menu_list.cpp`'s `As`): one body,
  `if constexpr (std::is_function_v<std::remove_pointer_t<T>>) return
  CodeFn(T, w); else return Wide(T, w);` - the same cast on 32-bit per
  instantiation; **the D-gate should look at these two objects.** The shape-9
  sites (`title.cpp:1582, 1587`, `text.cpp:182`, `msg_box.cpp:1433`: a
  return address narrowed for a message or a compare) are left: each wants a
  message helper outside the unit, and each `Fatal`s in the based build only
  when its developer switch is on. `sound.cpp:645` (`rdata::Const`) is
  WB3a's. 55 objects narrow and based, 0 errors.
- **The based compile has no error left** in any directory WD1..WD9 own; WD10
  (`src/hook`) is the last of wave 3.
- **A census blind spot, fixed by the coordinator** (`tools/reloc_census.py`):
  `find_callers` knew a call-through macro by `reinterpret_cast<type>` in its
  body, so once WD8 spelled the harness macros through `CodeFn`, about 1,300
  uses fell out of `abs_call` (1,417 to 118) - and the ratchet, which fails
  only on a count going up, did not see it. `CodeFn(T, w)` is now a
  function-pointer cast to the census, as to `fnptr_census.py` (W0-t). And the
  data doors `Wide` / `DInputOf` are no call-through macro: their body casts
  to the type argument too, so since WD6 two hosted reads of Capcom's code
  bytes (`field_blocked.cpp:436, 437`) had been counted as calls. `abs_call`
  1,415 after both (1,417 before, less those two). **A count that falls is
  read as well as one that rises.**
- **The coordinator**, after both merged: every census regenerated; `--check`,
  `--check-based`, `reloc_census`, `reloc_bare`, `data_census --strict`, the
  ledger, OS and importer checks, `build_reuse lint` pass.

#### WD10, as run (2026-12-02, the laptop): wave 3 complete

- **WD10** (`src/hook`, `e0d7c9c3`): 49 `Wide`, 2 `CodeFn` (the
  `GetTickCount` word read from its import slot, `exe_host.cpp:458`,
  `exe_host_posix.cpp:617`), 3 `CodeTarget` (task entries in `snapshot.cpp`),
  the three value markers (`exe_host.cpp:421`, `crash_posix.cpp:295`,
  `crash_win32.cpp:174`); 21 files, 6 of them compiled only in CI or on the
  desktop (`exe_host.cpp`, `crash_win32.cpp`, `stackwatch_win32.cpp`,
  `write_watch.cpp`, `calltrace.cpp`, `gapwatch.cpp`). No wave 5 row touched;
  no yield site moved. 26 objects narrow and based, 0 errors; the self-test
  exit 0. **Left:** `task_census.cpp:66` `Native(std::uintptr_t a)` carries
  both 32-bit words (`:149, 167, 170`) and a native return address (`:80`,
  `AfterCall`): `Wide` in the body would be wrong for the second, so the word
  callers want a helper of their own (a caller change, the coordinator's
  unit); `wav_dump.cpp:568` `Low32(to)` narrows a `void*` the verdict calls a
  code word (`OwnCode` takes only a function pointer); `bind.cpp`'s table keys
  and `statehash.cpp:496` (code words 6.1, stage C's).
- **The coordinator**, after the merge: every census regenerated; all checks
  pass. **`--check-based`: 67 widenings left, 247 crossings read, 0 unread,
  7 bare code-side** - exactly the `field_6.cpp:546-565` casts of
  `Code(...)` (the other spellings' unit). `--no-bare-code` names those seven
  and nothing else.

**Wave 3's state against section 5's gate** (as of WD10): **the based compile of the
merged tip (`185f9d2a`, `cmake --build build-linux-x86_64-based --target
bof3x_compile -- -k 0`) has 0 errors in 0 objects** - 616 failing objects at
wave 0, every one item 12a's refusal, all resolved (it compiles; it does not
link until the window, the room of ours and the code lookup exist); the ten
state-hash routes on the narrow Linux ELF and the Windows exe hosts, and the
desktop's D-gate for wave 3, are owed; call 4 (`--check-based` in CI) waits
for the other spellings' unit, which takes the seven bare code-side rows to 0.

#### The other spellings, as run (2026-12-02, the laptop; `f490088c`)

- **26 `reinterpret_cast<T>(::bof3::Img(X))` -> `Wide(T, ::bof3::Img(X))`**
  (`dat_load`, `sound`, `field_2`, `field_7`, `layering`, `member`, `music`,
  `sound_ours`, the five scenario cell finds, `msg_pool`, `msgbox`, `text`,
  `text_draw`) and **7 `reinterpret_cast<Fn>(::bof3::Code(k.v))` ->
  `CodeFn(Fn, ::bof3::Code(k.v))`** (`field_6.cpp:546-565`); 18 files. On
  i686 each gains a `static_cast<std::uintptr_t>` around a 32-bit word, an
  identity there: **not today's exact tokens, so the desktop's
  `codegen_same.py` reads this commit on its own.**
- **A third census blind spot** (`tools/reloc_bare.py`): it knew a
  non-placing accessor by `reinterpret_cast<T*>(static_cast<std::uintptr_t>(p))`
  in its body and flagged a VA name handed to `reinterpret_cast<T*>(...)`;
  once the waves spelled those `Wide`, seven accessor sites in the harnesses
  (`scenario_harness.cpp:1034`, six `InPlace` rows in
  `scenario_harness_ekh.cpp`) fell out of its list, and the ratchet did not see
  it. The doors are now the cast for it, and `CodeFn(T, 0x4...)` a bare code
  literal: `accessor` 109, `main`'s count before stage B.
- `analysis/typed_left.tsv`: `member.cpp`'s `kControlStates` row keyed under
  the function `data_census` now reads it in (a line that starts `Wide(`).
- **Measured:** the whole narrow tree builds; the based `bof3x_compile` 0
  errors; the self-test exit 0. **`--check-based --no-bare-code` passes: 34
  widenings left, 0 bare code-side** - the value markers, the native
  addresses (`draw_pool`, `heap_arena`, the launcher's child process), the
  `rdata::Const` rows (WB3a) and the doors' own bodies. Call 4's condition is
  met. Still owed: the ten routes on the Windows exe hosts, and the
  desktop's D-gate for wave 3 and for this commit.

#### Wave 3's state-hash gate on the narrow Linux ELF (2026-12-02, the laptop)

The round's tip (the ELF of `f490088c`, whose sources are the tip's) against
its base `9d290115` (the merge base with `main` after Y2a, the D-gate's base),
both built here, the ten routes under `orig6`'s settings
([`state-hash.md`](state-hash.md) 6: `--only-slot0`, `BOF3X_SCALE=2`,
`BOF3X_OPT=none`, `BOF3X_LAYERING=0`, the skip list), Direct3D 11 on the
Radeon; scratch `~/bof3x-runs/sb1202` (`all.sh`, `all.out`).

| Route | Ticks | Tip against base |
|---|--:|---|
| `combat` | 2,602 | identical |
| `caughFish` | 3,881 | identical |
| `cutsceneAndNue` | 7,396 | identical |
| `dragonTransform` | 4,322 | identical |
| `field_menu` | 1,409 | identical |
| `masterAndManillo` | 5,505 | identical |
| `menu_screens` | 1,729 | identical |
| `shop` | 3,137 | identical |
| `whelpBoss` | 13,163 | identical |
| `worldMapAndAreaTransition` | 2,113 | identical |

**Identical on all 45,257 ticks**, every route ending `done`, the same run
times on both sides. So the narrow Linux build computes what it computed
before stage B, as the helpers' narrow bodies promise.

#### The desktop's gates for wave 3, as run (2026-12-02)

From PR #312's two comments of that day (17:56Z and 21:07Z), and one
comparison run after them.

**The D-gate, wave 3.** Run on the Windows desktop at the tip `984089c5`
against `9d290115` (the merge base with `main`, unchanged; its build of that
morning reused), so the comparison covers waves 0 to 3 together.

| Check | Result |
|---|---|
| the i686 build (llvm-mingw) of the tip | builds, 0 errors |
| `codegen_same.py <base>/build <tip>/build`, code and data | 1,134 objects compared, **0 differ** |
| the hosted shadow suite (`BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*' BOF3X_LANG=original`, a launcher copy with no ini) | `done` in 959 s, exit 0; 922 `MISMATCHES` lines, all 0; no FATAL |
| the exe host's self-test, 32-bit (`BOF3X_EXEFILE=1 --host exe`) | exit 0, 10,422 log lines, no FATAL |
| the same on the moved base (`BOF3X_IMAGEBASE=0xA00000`) | exit 0, 10,422 log lines, no FATAL |

The objects the doc asked the D-gate to look at (WD9's two `template_mixed`
helpers, `item_trade.cpp` and `menu_list.cpp`) are among the 0 differ, as is
every other object.

**The other spellings on their own.** `codegen_same.py` of `main` `c06ca0a5`
(PR #312's merge) against the build of the wave 3 tip `984089c5`, so the
commit `f490088c` alone: **1,134 objects, 0 differ** (the desktop,
2026-12-02, `D:\bof3x-runs\sb2\codegen_f490.txt`). Its `uintptr_t` step on a
32-bit word changes no i686 byte.

**The D-routes after wave 3.** The ten state-hash routes on the Windows exe
hosts, ours against ours: the tip `984089c5` against `9d290115`, at 64 and 32
bits, on the install `D:\bof3x-runs\orig6\home` (`BOF3X_OPT=none`,
`BOF3X_LAYERING=0`, `BOF3X_SCALE=2`, the tip's `tools/statehash_skip.txt`;
the conditions of Y2a's check and of `o7w32` / `o7w64`). 42 runs, each rc 0
at its first attempt, on a quiet machine with the owner away; no compiler
seen during any; none set aside.

| Route | Ticks compared | base64 against tip64 | base32 against tip32 | tip32 against tip64 |
|---|---|---|---|---|
| `field_menu` | 1,409 | identical | identical | identical |
| `menu_screens` | 1,729 | identical | identical | identical |
| `combat` | 2,561 | identical | identical | identical |
| `shop` | 3,137 | identical | identical | identical |
| `dragonTransform` | 4,289 | identical | identical | identical |
| `cutsceneAndNue` | 7,425 (7,361 at 32 bits) | identical | identical | identical |
| `whelpBoss` | 13,185 (13,121 at 32 bits) | identical | identical | identical |
| `worldMapAndAreaTransition` | 2,113 | identical | identical | identical |
| `caughFish` | 3,841 | identical | identical | identical |
| `masterAndManillo` | 5,505 | identical | identical | identical |

- **The noise floor:** a second base run of `field_menu` at each width is
  identical to the first on all 1,409 ticks.
- **64 ticks:** on `cutsceneAndNue` and `whelpBoss` the 32-bit runs are 64
  ticks shorter than the 64-bit runs, on the base and the tip alike, so it is
  not stage B's. Not looked into.
- **Not compared:** Capcom's side (the `orig7` pairs).

With these, everything section 6 names as the desktop's after wave 3 is run.

#### Wave 4 as run (2026-12-02, the desktop; branch `wide-image/stage-b2` off `main` `c06ca0a5`)

Wave 4 ran on the desktop, not on the laptop as section 6 planned for WB3a:
two Opus agents in parallel, each in a worktree under `D:\bof3x-runs\sb2`,
the Linux half built in the WSL. Merge order on `wide-image/stage-b2`: WB3b
(`697435db`; census `9073364f`), then WB3a (`da56fdfd`), then the
coordinator's `1f5d406d`.

**WB3b, the handles** (one commit, `162c2392`). Every based branch written in
full; on i686 and the narrow 64-bit builds each change is today's tokens.

- **The DirectInput table** (design 5.4). `d_input.cpp` spells the four
  slots' stores and reads through two local macros, `DInputSet(slot, p)` and
  `DInputAs(T, slot)`: the slot's own `=` and `static_cast` on the 32-bit and
  narrow builds, `slot.v = DInputWord(p)` and `DInputOf(T, slot.v)` in the
  based build (the macros are needed because on i686 the slot's `v` is the
  pointer, so `slot.v = DInputWord(p)` cannot be written for every build).
  `g_dinput[8]` and the lookups `DInputHandle` / `DInputObject` that wave 0
  declared are defined at the end of `d_input.cpp` (based only). A handle is
  index + 1; the same object stored twice keeps its handle; an entry no slot
  names is taken again, so the table cannot fill (four slots, eight entries).
  `pad_read.cpp`'s self-test copies the two slots' words (`.v`) and puts them
  back without a door.
- **The FileToken as an index.** In the based build every stream goes into
  `file_token.cpp`'s table (64 slots) and the token is `Wide(char*, index + 1)`;
  `File_Slots[slot]` and Cfg_Load's local store it through `Slot32` as any
  word (0 stays "no stream" for File_Open's scan). A token outside the window
  or past the table is a Fatal. `file.cpp`, `music_seq.cpp`, `sound_in.cpp`
  needed no code change; the 32-bit and narrow builds keep D412's table.
- **`Game_Hwnd`, `Game_HInstance`: what the design had wrong.** It said "left
  as values", but a `Slot32` store is `Low32`, a Fatal in the based build for an
  HWND, an SDL window id or a module handle, and a read is window + word. New
  `Slot32::Value()` / `SetValue(p)` (`slot32.h`): the slot's own read and
  store on the 32-bit and narrow builds; in the based build the 32 bits
  themselves (`Value()` inside `BOF3_VALUE_IN_POINTER`), and `SetValue` a
  Fatal for a value above 4 GB. Writers `game_window_win32.cpp:150, 303`,
  `game_window_other.cpp:57`, `magic_080.cpp:686`; readers moved to
  `Value()` `game_window.cpp:539`, `shell.cpp:135`,
  `input_script.cpp:796, 803`.
- **Census corrections.** `Music_File` is not a FileToken: it is the
  `Crt_malloc` block the BGM file is read into (`symbols.toml`), so
  `music_seq.cpp:267` and `sound_in.cpp:387` are `heap` (and WB3a's
  `sound.cpp:538`, `sound_ours.cpp:1453` the same). `sound_in.cpp:238` stores
  the self-test's stand-in `file[16]`, a static of ours: a `move`
  (`BOF3_IN_WINDOW_ALIGNED`). One verdict added: `slot32.h:143` `two_step`,
  `handle`.
- **`Music_Events` could not be done as written** in WB3b's files: on POSIX
  the event is the address of an object in `os/posix/event.cpp`'s static
  `g_pool`, outside the window. Left to WB3a (below).
- **Measured:** i686 `codegen_same.py` against `D:\bof3x-runs\sb2\base\build`
  1,134 objects, 0 differ; the x86-64 Windows build rc 0; eleven changed
  files compiled for Windows x86-64 with `-DBOF3X_BASED -fsyntax-only` (the
  DirectInput branch is Windows code the Linux based preset does not
  compile), 0 errors; the preprocessed `d_input.cpp` holds 4 `DInputHandle`
  and 8 `DInputObject` uses; in the WSL the narrow `linux-x86_64` build and
  the based `bof3x_compile` rc 0, 0 errors. The exe host's self-test at 32 and
  64 bits: exit 0, 10,422 lines, 0 FATAL each. `reloc_census`, `data_census
  --strict`, `reloc_bare`, `--check-based --no-bare-code` ok;
  `width_census --check` 4 new rows, all deliberate. **Not run:**
  `pad_read`'s own self-test (only under `BOF3X_SHADOW=pad_read`); the based
  branches (no link before stage C).

**WB3a, the room of ours and the statics** (`6360c022`, `39de3c07`, then WB3b
merged in with no conflict, `f0d4eb6a`, then `70178955`, `97606639`).

- **The room of ours** (`src/common/window_room.cpp`, compiled in the based
  build alone): `window::RoomTake(bytes, align)`, a bump allocator over the
  window's words `0x01000000..0x02000000` (`window::kRoomLo`, `kRoomHi` in
  `image_base.h`'s based block), the cursor a `constinit` atomic (ready before
  any initialiser), a block's pages committed in 64 KB grains by
  `os::MemCommit` when taken; a Fatal for no room, a bad alignment, a refused
  commit, or `g_window` still 0. `window::RoomUsed()` for a message.
- **`BOF3_IN_WINDOW` on 42 objects** (sizes from the narrow x86-64 ELF,
  `nm -S`):

  | Objects | Size |
  |---|---|
  | render shim `g_dd`, `g_device`, `g_viewport`, `g_material` | 8 B each |
  | sound `g_device`; `g_pool` | 0x18; 0x3C000 |
  | the self-test's `fmt_mono`, `fmt_ring`, `fmt_8` | 0x12 each |
  | the moved system pool (function-local) | 0x8000 |
  | `g_messages` | 0x9C |
  | `g_ctrl`, `g_labels` | 0xC0 each |
  | pause `g_text` | 0x180 |
  | `g_particles`, `g_pixels` (both `_ALIGNED(4)`) | 0x1C200, 0x38400 |
  | `g_far`; `g_extra` | 0x40400; 0x30 |
  | `g_warp_message` | 0x400 |
  | `kLabelCodes`, `g_lines`, `g_tabs`, `g_heads`, `g_disc_labels` | 0x12, 0x340, 0x30, 0x40, 0x18 |
  | the twelve labels buffers | 0x800 together |
  | `g_slides` (now `Slide[14]`) | 0xE0 |
  | `g_fakes`, `g_fake_device` | 0x3000, 0x30 |
  | snapshot's `kTextA`, `kTextB`, `g_test_warp_page` | 0x1F, 0x23, 0x40 |

  **The room's total: 905,126 bytes (0xDCFA6), at most 905,197 with
  alignment, 5.4 % of its 16 MB.**
- **From the arena in the based build** (`game/arena_alloc.h`, a standard
  allocator over `Crt_malloc` / `Crt_free`): the mp3 `Decoder` (placement in a
  `Crt_malloc` block, its frame word `Low32(&d->frame_store)`), `g_roll_text`,
  the reading row's blocks (`READING_ROW_MALLOC` / `_FREE` in `dat_load.cpp`),
  the SOUND self-test's bank payloads, snapshot's stand-in arenas. `LowAlloc` /
  `LowFree` are `Crt_calloc` / `Crt_free` on every based system; the arena is
  always on there (`BOF3X_ARENA=0` a Fatal).
- `rdata::Const` answers `Img(pc)` in the based build; its five readers in
  WB3a's files (`music.cpp:419, 420, 625, 626`, `sound.cpp:645`) go through
  `Wide(const float*, ...)`. `OurImage` (`span_words.h`) lists the room as its
  one content section in the based build.
- Wave 3's leftovers: `task_census.cpp` `WordPlace(U)` for the three word
  callers (`Native` keeps the return address); `wav_dump.cpp`'s
  `PatchSlotWord(slot, OwnCode(&HookDirectSoundCreate))`; `CallerTag(p)` in
  `code_word.h` (`Low32` on 32-bit and narrow; the offset into our module in
  the based build) at `title.cpp:1581, 1586`, `area_map.cpp:3298, 3303`,
  `text.cpp:182`, `msg_box.cpp:1433`.
- **`Music_Events` kept as a value, by an index table, not the window: what
  the design had wrong.** In the based build the slots hold index + 1 into a
  table in `music.cpp` (`MUSIC_EVENT_SET` / `MUSIC_EVENT` /
  `MUSIC_EVENT_CLOSED`), not `os/posix/event.cpp`'s `g_pool` moved into the
  window: `bof3x_os` is compiled without `BOF3X_BASED` (the launcher links
  it), so `BOF3_IN_WINDOW` there would stay the plain declaration.
  `BOF3_IN_WINDOW_ALIGNED` puts `alignas` after the name on the 32-bit and
  narrow builds, so `static` in front compiles.
- **Measured:** i686 `codegen_same.py` against `D:\bof3x-runs\sb2\base\build`
  1,134 objects, 0 differ (before and after the WB3b merge); i686 and x86-64
  Windows builds and the narrow Linux ELF, 0 errors; the based `bof3x_compile`
  0 errors (`window_room.cpp` among the objects); self-tests exit 0, 0 FATAL:
  the exe host at 32 and 64 bits (10,422 lines each), the narrow ELF in the
  WSL (10,542 lines). On the unit's branch `--check-based --no-bare-code` ok
  (31 widenings, 224 crossings read, 0 unread, 0 bare code-side);
  `reloc_census`, `reloc_bare`, `data_census --strict`, `yield_audit` ok;
  `typed_left --check` stale as at the base (3 new, 0 gone). **Not run:** the
  routes, the hosted suite, anything based at run time.

**The coordinator's part.** WB3a left two `rdata::Const` readers in WB3b's
file: `d_input.cpp`'s keyboard GUID and joystick IID, now `Wide(T, word)` as
`music.cpp`'s and `sound.cpp`'s (`1f5d406d`). The census regenerated after
each merge; at `1f5d406d` **29 widenings, 224 crossings read, 0 unread, 0
bare code-side**. The merged tip `1f5d406d` against `c06ca0a5`: i686
`codegen_same.py` **1,134 objects, 0 differ**; the x86-64 Windows build
compiles.

**The gate on `1f5d406d`** (`D:\bof3x-runs\sb2\gate4`, `run.sh`, `out.txt`):

| Check | Result |
|---|---|
| the hosted shadow suite (`BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*' BOF3X_LANG=original`) | exit 0 in 1,700 s (beside the wave 5 agents' builds), 32,225 lines; 922 `MISMATCHES` lines, all 0; no FATAL |
| the exe host's self-test, 32-bit (`BOF3X_EXEFILE=1 --host exe --no-config`) | exit 0, 10,422 lines, no FATAL |
| the same on the moved base (`BOF3X_IMAGEBASE=0xA00000`) | exit 0, 10,422 lines, no FATAL |

`out.txt`'s "nonzero 845" column for the hosted suite is the script's own
pattern (it looks for a digit after the word; the log writes "0 MISMATCHES"):
counted again, the log holds 926 matches of `[0-9,]* MISMATCHES`, every one
"0 MISMATCHES". **An incident:** a self-test started without `--no-config`
opens the player's launcher window.

#### Wave 5 as run (2026-12-02, the desktop)

Four Opus agents in parallel, in worktrees under `D:\bof3x-runs\sb2` off the
wave 4 tip `1f5d406d`: WB5a, WB5b, WB5c, and **W5-t, a tools unit not in the
staging**, added because wave 4's new spellings (`SetValue`, `Value()`,
`DInputSet`, `MUSIC_EVENT*`, `CallerTag`) took rows out of the census and left
verdict rows that named no row, and no check saw it. Merge order: W5-t
(`08818ad2`, census `d15b2168`), WB5b (`695bc1bc`), WB5a (`e8e8c6af`, census
`eaa68c9d`), WB5c (`c12b8800`), then the censuses (`53e5f8bf`).

**W5-t, the census's slot doors and orphan verdicts** (`c199d26a`).

- **A fourth census blind spot** (`tools/width_census.py`): wave 4 took 12
  `slot_store` rows and 6 `low32` rows out of the census (slot stores 767 to
  755, `low32` 274 to 272 at `1f5d406d`), and 113 verdict rows of
  `analysis/based_verdicts.tsv` named no row any more. `--check-based` saw
  none of it: its ratchet reads widenings only.
- **The rules.** `CallerTag(p)` is a narrowing door as `OwnCode` is (`low32`,
  `func_ours`, no verdict; its `#define` the door body). The slot doors are
  rows by spelling, none taking a verdict: `Slot.SetValue(p)` a `slot_store`,
  side `value_in_pointer`; `Slot.Value()` a `widen_use` `Value`, side
  `value_in_pointer`; `Slot.v = w` a `slot_store`, side `word`; `DInputSet` /
  `MUSIC_EVENT_SET` a `slot_store`, side `handle`; `DInputAs` / `MUSIC_EVENT`
  a `widen_use`, side `system`; `MUSIC_EVENT_CLOSED` a `widen_use`, side
  `handle`. `READING_ROW_MALLOC` / `_FREE` and `ArenaAllocator` need no rule:
  they cast nothing.
- **`--check-based` now fails on an orphan verdict** (its key - class, file,
  token, the line's text - names no row) and on a macro over a slot that
  `SLOT_DOOR_MACROS` does not name. A planted verdict row and a planted
  unknown macro each failed the check (rc 1).
- **The verdict file: 398 rows to 285.** Removed: 97 `PatchBytes` switch
  narrowings (all 181 `PatchBytes(` calls now pass the pointer; `detour.h:92`'s
  verdict kept), 12 wave 4 slot stores now through a slot door, 3 now
  `OwnCode` (`crt_rest.cpp:567`, `win_main.cpp:199`, `wav_dump.cpp:746`), 1
  `CallerTag`'s `#define`; re-keyed 1 (`gpu_2.cpp:198`'s `open` verdict to the
  `Low32` row that replaced its `two_step`). Counts on the branch: `widen_use`
  1,050 to 1,070, `slot_store` 755 to 767, `low32` 272 to 277, crossings read
  224 to 223, orphan verdicts 114 to 0 (the tip's 113 and the `#define`'s).
  `reloc_census --check` and `reloc_bare --check` ok: neither is blinded by
  these spellings. **Not run:** builds (nothing under `src/` changed).

**WB5b, the snapshot, the reporter, the diagnostics** (`eae98fe0`, `4cb6cf39`).

- **`snapshot.cpp` `TaskPlace`** (the audit's find, 3.3; now line 887): in the
  based build a new task's entry is `CodeTarget`'s native function, named back
  by a based-only overload `Bind_VaOfFunction(const void*)` (`bind.h` /
  `bind.cpp`, the rows sorted by `kBind[i].ours` as a native address). The
  self-test's entry check compares with the same in the based build.
- **`dll_base`** (design 7): `static_cast<U>(module >> 12)` in the based
  build; the refusals say "our code was at page ..., here at page ..." there
  (`BOF3X_DLL_WAS`). **The quicksave format is unchanged:** the field keeps its
  32 bits, the header its size, no new revision; a narrow or 32-bit build
  writes what it wrote. A based file and a narrow file never share a sha, so
  a page and a base are never compared.
- **The reporter** (design 8): `crash.cpp` names the window once; an access
  in the window by its word (`.stub` the trap line, a bound token, the own page
  by entry and kind only since `g_own` does not exist yet, else "window word
  0x%08X"); `VaOf` prints the VA for every address in the image.
  `crash_posix.cpp` and `crash_win32.cpp` `Where` likewise; on Windows the
  image's range from its words in the window, not the executable.
- **Diagnostics** (design 9.2): `gapwatch.cpp` tests the window in place of
  "above 4 GB"; `stackwatch_win32.cpp` `Narrow` a Fatal outside the window;
  `stallwatch.cpp` names a window address by its word. Six verdict rows.
- **The reporter, before and after** (the forced fault, `BOF3X_CRASH_TEST=0`
  under `BOF3X_SELFTEST_ONLY=1`): the narrow ELF gives the same eight `CRASH 0`
  lines before and after (`signal 11 ... at 0x0000000010088216
  (bof3x+0x88216)`, `reading 0x0000000000000010`), launcher exit 139, and
  `crash_report.py --log` names `SelfTest(unsigned long) (crash_posix.cpp:296)`
  both times; Windows 32-bit the same seven lines before and after
  (`exception 0xC0000005 at 0x10060FCC (bof3x.dll+0x60FCC)`, the dump
  written); 64-bit after, eight lines at `0x000000001006D12C
  (bof3x.dll+0x6D12C)`.
- **Measured:** i686 `codegen_same.py` 1,134 objects, 0 differ; i686 and
  x86-64 Windows builds rc 0; the narrow ELF builds; the based `bof3x_compile`
  0 errors (one error at first, `lower_bound` over mixed pointer types, fixed
  in `4cb6cf39`); self-tests exit 0, 0 FATAL (narrow ELF 10,542 lines with
  "snapshot: self-test passed"; exe host 32 and 64 bits 10,422 lines each).
  On the branch `--check-based --no-bare-code` ok (29 widenings, 230
  crossings read). **Not run:** the based reporter's own lines; the
  quicksave-across-builds proofs; a Windows based compile of `crash_win32.cpp`,
  `gapwatch.cpp`, `stackwatch_win32.cpp` (no preset then; WB5c's
  `x86_64-based` compiles them since its merge).

**WB5a, the POSIX start-up and the task switch** (`e1eaafdb`, `a091c574`,
`96124654`).

- **The layout table**, `src/hook/window_layout.h` (new), 15 ranges tiling
  the words 0 to 4 GB:

  | Range | Words | Open |
  |---|---|---|
  | null | `0..0x5C000` | no |
  | the stack's guard (16 KB) | `0x5C000..0x60000` | no |
  | the stack | `0x60000..0x160000` | RW |
  | nothing | to `0x400000` | no |
  | the header page | `0x400000..0x401000` | no |
  | `.stub` | to `0x5C4000` | no |
  | `.game` | to `0x93F000` | RW |
  | `.pool` | to `0x987000` | RW |
  | the rest of the 24-bit reach | to `0x1000000` | no |
  | the room of ours | `0x1000000..0x2000000` | as taken |
  | nothing | to `0x7C400000` | no |
  | the code tokens | to `0x7C5D0000` | no |
  | nothing | to `0x80000000` | no |
  | the arena | `0x80000000..0x90000000` | as the arena opens it |
  | nothing | to 4 GB | no |

  The image's bounds are `exe_layout.h`'s names. `static_assert`s: the ranges
  tile in order, none empty; no open range touches the tokens; tokens and
  arena on 64 KB grains; the image's sizes are `exe_layout.h`'s; `.pool` below
  16 MB; guard and stack on whole 16 KB pages; the room equals `kRoomLo` /
  `kRoomHi` and the arena `crt_rest.cpp`'s `kArenaBytes`.
- **The window and the low fence** (`src/os/addr_window.h`,
  `src/os/posix/addr_window.cpp`, in `bof3x_os`, so without `BOF3X_BASED`;
  system calls only): `ReserveAddrWindow()` is the probe's method (8 GB with
  no access at 32 TB, 256 GB, 4 GB, none; trimmed to the 4 GB boundary);
  `FenceRange(lo, hi)` reserves `[lo, hi)` around what is mapped there,
  halving down to a page. The fence's bounds `[0x10000, 4 GB)`.
- **The `.preinit_array` entry, based** (`exe_host_posix.cpp`): the window,
  `image::g_window`, `image::g_imageAt` (asm names `Bof3_Window`,
  `Bof3_ImageAt`); `.game`, `.pool` and the stack opened, the header page and
  the guard closed; a moved image over the guard or the stack refused
  (`EEXIST`); then the low fence. `LogLowFreeRun`, `CheckSection` and
  `TrapStub` take a run's end through `WordEnd(native)`; `AtU` is gone (its
  uses are `At`); one verdict row (`WordEnd`, `image`) replaces the three of
  the old lines 220, 221, 267. The hinstance, based: the word `ImageBase()`
  inside `BOF3_VALUE_IN_POINTER`.
- **`Mode()` the constant 2** (`bind.cpp`, based only: `g_table` `0x7C << 24`;
  `Reserve` and `BuildTable` not compiled). `Bind_ImportThunk`, based, is a
  Fatal naming stage C. The arena opens inside the window
  (`LowArena::OpenInWindow`, at `Wide(void*, 0x80000000)`).
- **The task switch** (`task_switch_x86_64.h`): five macros, today's text on
  the narrow build: the image's place `movq Bof3_ImageAt(%rip)` (6 places); a
  saved sp as `movl rec, %ecx; addq Bof3_Window(%rip), %rcx; movq %rcx, %rsp`;
  `Task_Restart`'s `addq Bof3_Window(%rip), %rbx`; `Task_SetStackBase`'s check
  `(rsp - window) >> 32`, its Fatal `TaskSched_StackOutsideWindow`. The `movl
  %esp` stores are unchanged (the window is on a 4 GB boundary).
- **The `asm` blocks:** `task_switch_x86_64.h` and `Scenario_CallA` /
  `CallB` (`field_6.cpp`, three `BOF3_SCENARIO_*` macros, today's text on the
  narrow build) change; every other block was read and is unchanged.
- **Measured:** i686 `codegen_same.py` 1,134 objects, 0 differ (`96124654`);
  i686, x86-64 Windows (1,175 steps) and the narrow ELF build, 0 errors; the
  based `bof3x_compile` 0 errors; narrow objects against the base's
  (`objdump -d -r`): `task.cpp.o`, `field_6.cpp.o`, `bind.cpp.o` identical,
  `crt_rest.cpp.o` three `__LINE__` immediates, `heap_arena.cpp.o` the added
  `OpenInWindow`, `exe_host_posix.cpp.o` rewritten. The narrow ELF's self-test
  in the WSL: exit 0, 10,542 lines, 0 FATAL, 0 CRASH, the log equal to WB3a's
  but the build id. `typed_left --check` stale as at the base (6 new: the
  base's 3 and 3 of WB5a's).
- **A start-up test** (`D:\bof3x-runs\sb2\wb5a-scratch\based_start_test.cpp`,
  not a repo file; linking `addr_window.cpp`, `memory.cpp`, `heap_arena.cpp`,
  `placed.cpp`, `window_layout.h` and the based `task_switch_x86_64.h`, built
  with `BOF3X_BASED`, run in the WSL): **33 counted lines, 0 failed.** The
  window at `0x200000000000`; the fence `0xFFFF0000` bytes, nothing held (a
  PIE program); 11 words fault where they must (the null word, the guard, the
  header page, `.stub`, the room, a token, the arena, and native `0x10000`,
  `0x5C4000`, `0x10000000`, `0xFFFFF000`); the arena's blocks' words widen
  back; two tasks run on the window's stack in the walk's order `10 30 11 12
  20`, a local kept across each yield; `Task_SetStackBase` off the window and
  `Low32` of a static of ours stop with their Fatals.
- **The based link** (`cmake --build build-linux-x86_64-based --target
  bof3x`): three undefined names remain, `bof3::CodeLookup(unsigned)` (228
  references), `bof3::PatchBytes(const char*, const volatile void*, ...)`
  (95), `bof3::OwnToken(const void*)` (16).
- **Not run:** anything in the based ELF; the fence in its own process (the
  based preset still links non-PIE at `0x10000000`, so its fence would hold
  the ELF's pages and its `brk` heap); `Scenario_CallA`/`CallB`'s based text
  (it needs `CodeLookup`).

**WB5c, the Windows start-up** (`6630e345`, `29601c00`, `560a5634`,
`2b395ad6`, `cca15e6b`, `21499eea`). Written and compiled; its system-facing
parts run outside the game by a probe that links them unchanged.

- `src/os/win32/placed.cpp`: **`os::RunOnPlacedStack` for Windows x86-64**,
  setting the thread block's `StackBase`, `StackLimit` and `DeallocationStack`
  (TEB + 0x1478) for the run and putting them back after; two `asm` routines
  with unwind data (`Bof3_PlacedSwitch`, `Bof3_PlacedBottom`), the bottom one
  carrying a frame-based handler (`.seh_handler`) that does what the thread's
  first frame does for an unhandled exception: `UnhandledExceptionFilter`, then
  the process ended with the code.
- `src/os/win32/addr_window.cpp`: the Windows backend of `ReserveAddrWindow`
  (`VirtualAlloc2`, `MEM_ADDRESS_REQUIREMENTS`, 4 GB alignment, the hints 32
  TB, 256 GB, 4 GB, none; else 8 GB reserved, released, the aligned 4 GB
  reserved, twice). Not in the 32-bit build. No Windows `FenceRange` (design
  2.4 fences on Linux alone).
- `src/hook/exe_window_win32.cpp` (based Windows only): the `.CRT$XCB` entry
  in design 2.3's order (the window; `SetImageBase`; `g_window`, `g_imageAt`,
  `g_ownBase`; `.game`, `.pool` and the stack committed; the header page,
  `.stub` and the rest closed) on WB5a's `window_layout.h`. `ImageBase()` from
  `g_runBase` on Windows too; the based `DetectHost` reads the executable's
  identity (PE32+, our stamp, no `.stub`; a narrow `bof3x.exe` refused);
  `exe_host.cpp`'s based `CheckLayout`, `Fence`, `BindSlots` (the 14 import
  slots to own-page tokens through `OwnToken`, read back through `CodeLookup`),
  and `Engine_Main` on the window stack by `os::RunOnPlacedStack`.
- **The preset `x86_64-based`**, compile only (`bof3x_compile`; the DLL and
  both executables out of `all`).

**The probe** (`tools/platform_probe/based_start_win.cpp`, `.sh`): a DLL
compiled with `BOF3X_BASED` from `exe_window_win32.cpp`, `addr_window.cpp`,
`placed.cpp`, `memory.cpp`, `own_stack.cpp`, and a thin exe importing its one
function as `bof3x.exe` imports `Engine_Main`; llvm-mingw clang 22.1.8,
`-O1 -static`, Windows 11 build 26300. Three runs, each **29 counted lines, 0
failed**:

| Case | Answer |
|---|---|
| order | the `.CRT$XCB` entry ran before a `.CRT$XCC` entry, before the namespace-scope constructors (which saw `ImageBase()` 0x400000), before `DllMain` |
| the window | `VirtualAlloc2` at the 32 TB hint, at `0x200000000000`; a second, `0x200100000000`; `g_imageAt` = the window |
| the rows | all 15 rows as the system maps them: the stack, `.game`, `.pool` committed read-write, the other 12 reserved with no access |
| a function on the window stack | a local at word `0x15FF9F`; `movl %esp` = `0x0015FF70`; the thread block and `GetCurrentThreadStackLimits` give words `0x60000..0x160000`; the caller's limits back after |
| a C++ throw 4 frames deep | caught on the window stack |
| an access violation 4 frames deep | reached a frame-based handler there, unwound by `RtlUnwindEx` (`0xC0000005` at word `0x10000000`) |
| a crash dump across it | a vectored handler wrote a minidump; its thread stack words `0x15D268..0x160000`, the exception's rsp word `0x15FF78` |
| an OwnStack (a fiber) run from it | ran; a throw caught on the fiber's stack; each stack's limits right before, during and after |
| unhandled, a filter set | an access violation and a C++ throw each reached the filter (exit codes `0x5EF1`, `0x5EF2`) |
| unhandled, no filter | `0xC0000005` |
| control: fields set, no handler on the window stack | the filter did **not** run: `0xC0000005`, and `0x20474343` for the throw |

**What the unwinder did:** with the three fields set, the C++ unwinder and the
system's structured dispatch accept the window stack's frames (as W0-p
found), and a minidump records it. It does not walk from the window stack to
the caller's frames on the executable's stack: an exception nothing on the
window stack handles ends the process unfiltered unless a handler sits on the
window stack's first frame. That handler is now part of `RunOnPlacedStack`.

- **Measured** (on `21499eea`, the unit with `wide-image/stage-b2` at
  `e8e8c6af` merged in): i686 `codegen_same.py` 1,134 objects, 0 differ (also
  before the merge); i686 and x86-64 Windows builds rc 0; the exe host's
  self-test (`--no-config --host exe`) rc 0 at both widths, 10,422 lines each,
  the same 27 self-test "refused" lines as wave 4's logs; `x86_64-based`
  `bof3x_compile` 0 errors, 1,155 steps (nothing else in the tree fails the
  based compile on Windows); in the WSL `linux-x86_64` and the
  `linux-x86_64-based` compile 0 errors before and after the merge;
  `yield_audit --check` 0 differences.
- **`Game_HInstance` in a based Windows exe.** WB5a passes `ImageBase()` as
  the hinstance on POSIX. Windows cannot alone: `game_window_win32.cpp`
  registers its class and loads the icon with it, and `DInput_Init` hands it
  to DirectInput, so `Engine_Main` passes the executable's real handle (above
  4 GB: the based exe has `DYNAMIC_BASE`), and `magic_080.cpp:686`'s
  `Game_HInstance.SetValue(hinstance)` stops there by its Fatal. Two answers,
  in the stage C list below.
- **Not run:** a based `bof3x.exe` (`make_exe.py` writes no based form); the
  based DLL linked; the fallback window method; a stack overflow on the window
  stack; `/CETCOMPAT`; another Windows version.

**The coordinator's part.** W5-t merged clean. At WB5b's merge,
`analysis/based_verdicts.tsv` had one conflict (W5-t removed three rows
beside the six WB5b adds); the first resolution brought the three removed
rows back, and **W5-t's new orphan check caught it**; the merge keeps both
sides (`695bc1bc`). After WB5a, the stale `AtU` entry was removed from
`width_census.py` (`eaa68c9d`). WB5c had merged the round branch itself
(`cca15e6b`) before its last commit, so **the merged sources equal its tested
tree `21499eea`**: `git diff 21499eea c12b8800` touches only
`analysis/based_census.tsv`, `based_code_words.tsv`, `width_census.tsv` and
`tools/width_census.py`'s `AtU` line (`eaa68c9d`). After the last merge
`reloc_census` `range_cmp` 103 to 104, deliberate: `exe_window_win32.cpp`'s
`BaseAsked`, the Windows twin of `exe_host_posix.cpp`'s counted range test
(`53e5f8bf`). On the final tip `53e5f8bf`: `width_census --check`,
`--check-based --no-bare-code` (0 unread, 0 orphan verdicts), `reloc_bare`,
`data_census --strict`, `yield_audit`, `ledger_check` ok.

**The final tip's gate** (`53e5f8bf`, the desktop, `D:\bof3x-runs\sb2\gate5`):
the i686 build 0 errors, `codegen_same.py` against `c06ca0a5`'s build 1,134
objects, **0 differ**; the x86-64 Windows build 0 errors; the
`x86_64-based` `bof3x_compile` 0 errors; the hosted shadow suite exit 0 in
916 s, 922 `MISMATCHES` lines, all 0, no FATAL; the exe host's self-test
exit 0 with 10,422 log lines and no FATAL at 32 bits, on the moved base
(`0xA00000`) and at 64 bits. The narrow Linux build and the based Linux
compile were run by WB5c at `21499eea`, whose sources are this tip's; they
were not run again on the tip, and the narrow ELF's self-test ran on WB5a's
and WB5b's branches only.

**The ten state-hash routes for waves 4 and 5, the Windows exe hosts**
(2026-12-02 evening, the desktop quiet and the owner away;
`D:\bof3x-runs\sb2\hash5.py`, `hash5.out`, `sh\`): the final tip's build
(`53e5f8bf`) at 64 and 32 bits against the base hashes of the wave 3
D-routes (`9d290115`, recorded that afternoon on the same install
`D:\bof3x-runs\orig6\home` under the same skip list and settings), so one
comparison covers `f490088c` and waves 4 and 5. 20 new runs, each rc 0 at
its first attempt, no compiler seen during any, none set aside.

| Route | Ticks compared | base64 against tip64 | base32 against tip32 | tip32 against tip64 |
|---|--:|---|---|---|
| `field_menu` | 1,409 | identical | identical | identical |
| `menu_screens` | 1,729 | identical | identical | identical |
| `combat` | 2,561 | identical | identical | identical |
| `shop` | 3,137 | identical | identical | identical |
| `dragonTransform` | 4,289 | identical | identical | identical |
| `cutsceneAndNue` | 7,361 (7,425 at 32 bits) | identical | identical | identical |
| `whelpBoss` | 13,121 | identical | identical | identical |
| `worldMapAndAreaTransition` | 2,113 | identical | identical | identical |
| `caughFish` | 3,841 | identical | identical | identical |
| `masterAndManillo` | 5,505 | identical | identical | identical |

The 64 ticks the afternoon's runs showed between the widths on
`cutsceneAndNue` and `whelpBoss` are not the width's: here `whelpBoss` ends
at 13,121 ticks at both widths, and `cutsceneAndNue`'s longer pair is the
32-bit one. A run's length varies by 64 ticks from run to run; not looked
into. Not compared: Capcom's side (the `orig7` pairs).

**The same on the narrow Linux ELF** (2026-12-02 evening, the desktop's WSL, headless: SDL's
`offscreen` video and `dummy` audio; `~/bof3x-runs/sb2-routes`, `all.out`, `diffs.txt`): the tip's
build (`21499eea`, whose sources are `53e5f8bf`'s) against `main` `c06ca0a5`'s, both built there,
under `orig6`'s settings (`--only-slot0`, `BOF3X_SCALE=2`, `BOF3X_OPT=none`, `BOF3X_LAYERING=0`,
the skip list). **The home is not the laptop's**: a copy for each side of the Linux round's `us`
home, built from the US PlayStation disc alone, language `en-US`. 21 runs, each rc 0 and
`end: done`, no compiler seen during any, none set aside.

| Route | Ticks | Tip against base |
|---|--:|---|
| `field_menu` | 1,409 | identical |
| `menu_screens` | 1,729 | identical |
| `combat` | 2,602 | identical |
| `shop` | 3,137 | identical |
| `dragonTransform` | 4,322 | identical |
| `cutsceneAndNue` | 7,410 | identical |
| `whelpBoss` | 13,163 | identical |
| `worldMapAndAreaTransition` | 2,113 | identical |
| `caughFish` | 3,880 | identical |
| `masterAndManillo` | 5,505 | identical |

**Identical on all 45,270 ticks**; a second base run of `field_menu` is identical to the first.
Eight routes have the laptop's tick counts of wave 3's gate; `cutsceneAndNue` is 14 ticks longer
here and `caughFish` one shorter (another install and host; not looked into). So section 5's
gates for WB3a, WB3b, WB5a, WB5b and WB5c are met on what the builds that exist can run; nothing
based has run.

#### What waves 4 and 5 leave for stage C

- **The based link's three names:** `bof3::CodeLookup(unsigned)` (228
  references), `bof3::PatchBytes(const char*, const volatile void*, ...)`
  (95), `bof3::OwnToken(const void*)` (16).
- **`Bind_ImportThunk`**, based, is a Fatal naming stage C: the own page's
  `g_own` and `CodeLookup`.
- **`g_own` in the reporter:** the based reporter names the own page by entry
  and kind only until `g_own` exists.
- **A based Windows build's diagnostics:** `gapwatch.cpp`'s `Va()` and
  `stackwatch_win32.cpp:270` (it `Narrow`s the executable's `ImageBase` plus
  its entry point, which a based exe puts above 4 GB), compiled by
  `x86_64-based` since WB5c but never run.
- **`Game_HInstance` on based Windows - the owner's call, answered 2026-12-02: the first
  answer below** (section 7, call 6).
  One answer (WB5c's proposal): the word holds `ImageBase()` (0x400000, its
  value in every narrow build, so quicksaves and the state hash agree) in
  every based build, and the readers that hand a module to the system take
  `GetModuleHandleW(nullptr)` on based Windows (`magic_080.cpp:686`, the store;
  `shell.cpp:135`, `DInput_Init`'s argument; `game_window_win32.cpp` already
  takes the native argument). The other answer: a based exe at a fixed base
  below 4 GB, which keeps the store as it is but puts the executable (and,
  without `DYNAMIC_BASE`, the process's own allocations:
  [`x64-build-design.md`](x64-build-design.md) 2) back below 4 GB, where a
  missed widening would read it instead of faulting.
- **`make_exe.py`'s based PE:** no based `bof3x.exe` is written yet.
- **The PIE link, and the low fence in the ELF's own process:** the based
  preset links non-PIE at `0x10000000`, so the fence would hold the ELF's
  pages and its `brk` heap.
- **Risks named, not tried:** `MAP_32BIT`, and the own stacks (`OwnStack`
  run from the window stack ran in WB5c's probe; a stack overflow on the
  window stack, whose guard is a closed range and not a guard page, was not
  tried).
- **`effect_kind_64.cpp:177`'s `g_pixels`** (a static of ours, `alignas(4)`,
  not `effect_kind_a0.cpp:209`'s, which WB3a put in the room, and not
  `BOF3_IN_WINDOW`) and **`crt_rest.cpp`'s
  `CallerText`** (`:81`), named by the units for stage C to read.
- **The done `move` verdicts** that W5-t says may want reading again as
  `heap` (as `Music_File`'s turned out to be).
- **`typed_left --check`** is stale as at the base (6 new at WB5a: the base's
  3 and 3 of WB5a's).

### Waves 1 to 3: the widenings and the switches, by directory (ten units and WB2)

Each WD unit rewrites, in its own files only: the `side = image` and
`word` widenings to `Wide(T, w)`; the `side = code` widenings to
`CodeFn(T, w)` (or `CodeTarget(w)` for a `void*`); the per-file helpers'
bodies (`Widen`, `FrameOf`, the `Fn` helpers: they keep their names,
design 9.1); and the `PatchBytes` sites to the native overload (drop the
`Low32`, the helper or the cast). Sizes from section 1's TSVs:

| Unit | Wave | Directories | WB1 rows | WB4 rows | `PatchBytes` rows (files) | Files | Also |
|---|--:|---|--:|--:|--:|--:|---|
| **WD1** | 1 | `src/game/effect` | 20 | 144 | 8 (7) | 122 | |
| **WD2** | 1 | `src/game/magic`, `src/game/boss` | 17 | 108 | 0 | 98 | |
| **WB2** | 1 | `src/common/slot32.h`, `tools/gen_symbols.py` | - | - | - | 2 | `Slot32<T>`'s two conversions through `Wide` and `Low32`; `CodeSlot32<T>` for the 26 code-table members ([`based-image-code-words.md`](based-image-code-words.md)) |
| **WD3** | 2 | `src/game/area`, `community`, `minigame` | 43 | 51 | 8 (5) | 75 | |
| **WD4** | 2 | `src/game/battle`, `src/game/shop` | 67 | 42 | 13 (11) | 33 | |
| **WD5** | 2 | `src/game/platform`, `src/input`, `src/audio`, `src/render`, `src/os`, `src/common`, `src/launcher` | 94 | 8 | 27 (17) | 38 | `gpu_2.cpp:198`, the two-step row of WB1 (design 9.2); markers at `game_window_other.cpp:56`, `ui_imgui.cpp:1222, 1239, 1468`, `sound_sdl.cpp:1034` (9.3) |
| **WD6** | 3 | `src/game/field` | 82 | 36 | 14 (9) | 42 | |
| **WD7** | 3 | `src/game/scenario` | 40 | 66 | 2 (2) | 23 | |
| **WD8** | 3 | `src/game/*.{cpp,h}` (the four harnesses, `msgbox_callees.h`, `move_script_bytes.h`) | 54 | 8 | 0 | 12 | the 8 harness macro definitions (`area_harness.h:106, 112` and the three others: design 9.1), not their 1,029 uses |
| **WD9** | 3 | `src/game/menu`, `core`, `text` | 83 | 29 | 25 (16) | 37 | |
| **WD10** | 3 | `src/hook` | 49 | 3 | 0 | 19 | `task_census.cpp:57`, a `uptr_var` row that carries a word (design 11); markers at `exe_host.cpp:421`, `crash_posix.cpp:295`, `crash_win32.cpp:174` |
| **total** | | | **549** | **495** | **97 (67)** | **499** | |

The 499 files are the 489 with a widening and 10 with a `PatchBytes` site
alone. Each WD unit also takes, in its files, the 10 live narrowings of our
functions (to `OwnCode`) and the 7 message sites of WA3's shape 9
([`based-image-code-words.md`](based-image-code-words.md) 6.1 and shape 9),
since item 12a makes each a based compile error.

**Pairs on the laptop:** WD1 and WD2; then WB2 and WD3; then WD4 and WD5;
then WD6 and WD7; then WD8 and WD9; then WD10 alone. WD1 is the
largest in files (122, at 1.3 rows a file: mechanical). **Wave 3 is the
yield track's directories** (`src/game/core`, `field`, `scenario`,
`src/hook`; section 4): it runs after Y1 and Y2 merge, or before they
start, never beside them.

**After wave 3:** the coordinator regenerates the census; `--check-based`
should then show 0 bare widenings but the two `value_in_pointer` rows inside
their markers, and the 12b rule 0 failures. That is the point for call 4.

### Wave 4: the objects of ours (WB3, two units)

| Unit | What | Files | Machine |
|---|---|---|---|
| **WB3a** the room of ours and the statics | The room of ours (`0x01000000..0x02000000`, a bump allocator, design 2.2, 5.1) beside `image_base.h`; `BOF3_IN_WINDOW` on the ten hard cases (design 5.2: the render shim's four COM singletons, the sound device and buffer pool, the message pool, the battle, Config and pause rooms, the two particle rooms, `g_far`, `g_extra`; `kCopies` by `Img(pc)`); **`g_warp_message`** (`field_7.cpp:439`, the audit's find: [`quicksave-portable-audit.md`](quicksave-portable-audit.md) 3.5) and any W0-r found; the other `move` rows (render surfaces through `LowAlloc`, the mp3 decoder and `mp3.cpp:119`, `g_roll_text`, the self-tests' stand-ins: design 5.2); `LowAlloc` / `LowFree` as `Crt_calloc` / `Crt_free` and the arena always on in the based build (5.3); `span_words.h:183`'s `OurImage` listing the room of ours as its one content section in the based build (5.6) | `move` rows' files (`analysis/based_verdicts.tsv`): `render_shim.cpp`, `gfx_snapshot.cpp`, `sound_sdl.cpp`, `sound_ours.cpp`, `music.cpp`, `sound.cpp`, `msg_pool.cpp`, the text rooms, `effect_kind_43.cpp`, `effect_kind_a0.cpp`, `sprt_draw.cpp`, `rdata_consts.h`, `map_rim.cpp`, `field_7.cpp`, `mp3.cpp`, `scena_sc15.cpp`, `snapshot.cpp`, `crt_rest.cpp`, `span_words.h`, and the rest of the 28 | laptop; desktop for i686 |
| **WB3b** the handles | The DirectInput table `g_dinput[8]`, `index + 1` (design 5.4, 6 rows: `d_input.cpp`, `pad_read.cpp`); the `FileToken` as an index (`file_token.h`, `file.cpp`, 7 rows); `Music_Events` kept as a value; `Game_Hwnd` and `Game_HInstance` left as values. Files with handle rows alone: `d_input.cpp`, `pad_read.cpp`, `file.cpp`, `game_window_win32.cpp`, `game_window_other.cpp`, `magic_080.cpp`, `music_seq.cpp`, `sound_in.cpp`; files with both kinds (`sound_ours.cpp`, `music.cpp`, `sound.cpp`) are WB3a's | **desktop** (DirectInput is Windows code; CI compiles it) |

WB3a and WB3b share no file, so they run in parallel.

*As run (a note; the table above is the staging):* both units ran on the
desktop on 2026-12-02, WB3a's Linux half in the WSL ("Wave 4 as run").

### Wave 5: the start-up and the switch (WB5, three units)

| Unit | What | Files | Machine |
|---|---|---|---|
| **WB5a** the POSIX start-up and the task switch | The window in the `.preinit_array` entry; the layout table, one line per range with `static_assert`s (design 2.2, 2.3); the low fence `[0x10000, 4 GB)` (2.4, recommended there); the header page left closed and `Mode()` the constant 2 (2.5, item 10: the 16 KB page); `exe_host_posix.cpp:220, 221, 267` and `:111` (9.2, the `uptr_var` row); `LowArena::OpenAt` "inside the window" (2.3 step 7); `task_switch_x86_64.h` (design 6: `Bof3_ImageAt`, `sp = base + word`, `Task_Restart`'s entry, `Task_SetStackBase`'s check); then the other x86-64 `asm` blocks, read one by one (23 in all: `wide-image-round.md` 1; a `grep` for `__x86_64__` and `asm` in one live file names 14 files, and `task_switch_x86_64.h` is x86-64 whole) | `src/hook/exe_host_posix.cpp`, `src/os/posix/`, `task_switch_x86_64.h`, `crt_rest.cpp`, `heap_arena.cpp`, the `asm` files | laptop |
| **WB5b** the snapshot, the reporter, the diagnostics | **`snapshot.cpp:854`'s `entry >> 32`** (the audit's find, [`quicksave-portable-audit.md`](quicksave-portable-audit.md) 3.3): in the based build map the native entry back with `Bind_VaOfFunction`; the census lists lines 852-853 but not 854, so no check catches it. The quicksave's `dll_base` as the module's page number (design 7, `snapshot.cpp:288, 412-413`); the crash reporter (design 8: `crash.cpp:131-139`, `crash_posix.cpp:383-388`, the window named once); the four diagnostic two-step rows (section 1) | `src/hook/snapshot.cpp`, `crash.cpp`, `crash_posix.cpp`, `gapwatch.cpp`, `stackwatch_win32.cpp`, `stallwatch.cpp` | laptop; `crash_win32.cpp` and `stackwatch_win32.cpp` compile on the desktop and in CI |
| **WB5c** the Windows start-up | The window by `VirtualAlloc2` (after W0-p proves it); the reservations in `src/os/win32` in the order of 2.3, in `bof3x.dll`'s first initialiser (`.CRT$XCB`); **a Windows `RunOnPlacedStack`** that sets the thread block's `StackBase`, `StackLimit` and `DeallocationStack` as a fiber switch does (2.3: "not written, not run"); **`ImageBase()` from `g_runBase` on Windows** and `DetectHost` without `Low32(base)` (3.3, `host_win32.cpp:24`); the based `bof3x.exe` without `.stub`, `.game`, `.pool`, the image mapped into the window (3.3, option (b) of [`x64-build-design.md`](x64-build-design.md) 1.4) | `src/os/win32/`, `src/hook/host_win32.cpp`, `src/hook/exe_host.cpp`, the link | **desktop** |

WB5a and WB5b share no file and run in parallel; WB5c runs on the desktop
beside them. WB5c is the least known unit: a new loader for the based exe,
designed but not tried.

*As run (a note; the table above is the staging):* all three ran on the
desktop on 2026-12-02, beside a fourth unit, W5-t (the census tools), the
Linux halves in the WSL ("Wave 5 as run").

## 4. The yield track (optional, parallel to stage B; the order is the owner's)

**Goal:** a quicksave taken under the PIE based build loads across runs as
today's narrow build does, by naming the places that are not portable now.
The audit sizes it ([`quicksave-portable-audit.md`](quicksave-portable-audit.md)
0, 2): 16 live statements, none never portable; 28 frames in 22,920 on four
routes (0.12 %), every one at a statement of Y1.

**Behaviour-neutral, as the state-by-name round's B2**
([`state-by-name-sites.md`](state-by-name-sites.md) 9): the game's functions
call what they called in the same order, cut into functions; the writes are
to statics of ours outside the span. Gate: the state hash identical tick for
tick to the track's base on the routes that reach the statements and two
that do not (`masterAndManillo`, `shisuMinigame`, `bridgeWalk`, `combat`);
`task_census.py --sites` with 0 disagreements; `yield_audit.py --check`
updated (each row's `site` column); a quicksave at each reached statement
loaded across two runs. **It does not depend on stage B**, and stage B does
not depend on it. It shares files with wave 3 (section 3).

| Unit | Statements | Places (min to max) | Files | Frames measured |
|---|---|--:|---|--:|
| **Y1** `transition.cpp` | `WaitWord`'s sleep (`:344-349`, 4 chains), `MenuModeEnter`'s two (`:385, 386`, 2 chains each), `GameMode9_Leave`'s two (`:1470, 1471`), and `Transition_Kind20` (`:511-519`, class (b): `level`, 4 bytes) | 11 to 11 | `src/game/core/transition.cpp`, `src/hook/task_yield.h` (the site list) | all 28 |
| **Y2** the field and the scenes | `FishingPanel_S8Leave` (1 to 11 chains), `PartySet_ErrorLoop` (1), six scene steps (1 to 5 each), `Scena17_EndTask` (1), `Scena03_GiveFlier` (class (b): 1 byte, 9 nested in a wait; 1 to 19 chains) | 10 to 62 | `fishing_panel.cpp`, `mode_11.cpp`, `scena_03.cpp`, `scena_10_3.cpp`, `scena_13_2.cpp`, `scena_14_2.cpp`, `scena_17.cpp`, `field_3.cpp` (the callers' cuts), `task_yield.h` | 0 |
| **Y3** (optional) the warp page and the composed row | `kNpRuntimeSlot` / `kNpTextOurs` (audit 3.5): a rule that names a word into `g_warp_message` and the reading row's composed text by buffer and offset, with the buffer's bytes in a participant | - | `snapshot.cpp`, `span_words.h`, `field_7.cpp`, `msgbox.cpp` | 0 (needs the Definitive Edition mod's data, or a reading-row mod) |

The places sum to 21 to 73, the audit's "up to 73 sites"
(`analysis/yield_audit.tsv`). Site ids: Y1 takes 16 to 26, Y2 from 27, so
the two can be written without a clash in `task_yield.h`'s `SiteId`
(`task_yield.h:92-111` ends at 15, B2's last). Y1 and Y2 both touch
`task_yield.h`; run them one after the other, Y1 first.

**The per-chain or per-frame question** (audit 0, "three things", 2): one
site per (statement, chain), as B2 did, gives up to 73 sites, most in Y2.
A site record per frame (each frame on the chain names its own resume
point) makes the count additive: one cut per call edge. Y1 is one chain a
statement but `WaitWord` (4) and `MenuModeEnter` (2), so it is the same
work either way. Y2 is where the choice matters (call 2).

What the track does not cover: `kNpTaskEntry` is stage B's (WB5b);
`kNpTableUnmeasured` cannot happen in the based build; `kNpSlotCode` is a
guard never met, and item 12a makes its cause a compile error in the based
build; `kNpHosted` is the hosted build's alone (audit 3).

## 5. The gates, by group

| Group | Gate | The stage A finds it must take |
|---|---|---|
| W0-h | i686 `codegen_same.py` 0 differ (the headers reach every object); the three builds compile; the self-test | `Wide` refusing function types (design 3.1); `Low32` of a function pointer a compile error in the based build (12a); `BOF3_VALUE_IN_POINTER` (9.3); the `PatchBytes` wrapper (5.5) |
| W0-t | `width_census.py --check` and `--check-based` pass on today's tree; CI's `fnptr_census.py --check` passes | the 12b rule in `--check-based`, not in `fnptr_census.py` (design 9.4); the marker read by spelling (9.3) |
| W0-r | every one of the 679 rows read; `--check-based` passes | `g_warp_message` and its kind (audit 3.5; HANDOFF 000) |
| W0-p | the probe passes on the desktop (a window on a 4 GB boundary, the image's and stack's words mapped, stray words fault) | design 2.1, 12 ("the window on Windows has not run") |
| WB2 | i686 0 differ; the three builds compile; `sizeof(GameData)` asserts hold (`wide-image-round.md` 4) | - |
| WD1..WD10 | i686 0 differ (the desktop, once per wave); the three builds compile; CI's `fnptr_census.py --check`; `--check-based` passes; no based compile error left in the unit's files (call 3); the hosted shadow suite on the wave's tip (desktop) | the 8 non-address markers in their units; `gpu_2.cpp:198` (WD5); the 10 own narrowings and 7 message sites (12a); the `PatchBytes` sites |
| end of wave 3 | the ten routes on the narrow Linux ELF identical to the round base's pair (laptop); the same on the Windows 64-bit exe host (desktop); `--check-based` with no bare widening (call 4) | - |
| WB3a | i686 0 differ (`BOF3_IN_WINDOW` and the overload are today's tokens there); the three builds compile; the ten routes on the narrow Linux ELF unchanged; the self-test (its stand-ins move) | `g_warp_message`; `span_words.h:183`'s `OurImage`; `mp3.cpp:119` |
| WB3b | i686 0 differ; the x86-64 Windows build compiles; the hosted suite | - |
| WB5a | the narrow Linux ELF's ten routes identical (nothing moved: `wide-image-round.md` 4); the self-test; the based compile (call 3) | the 16 KB header page closed (design 2.5); `exe_host_posix.cpp`'s three two-step rows |
| WB5b | the same; `snapshot.cpp`'s self-test passes; the reporter's text read from a forced fault on the narrow ELF | `snapshot.cpp:854`'s `entry >> 32`; `dll_base` (design 7); the crash reporter's two rows |
| WB5c | the i686 build's code unchanged (0 differ); the Windows 64-bit exe host's ten routes identical | W0-p's answer; the Windows placed stack |
| Y1, Y2 | section 4 | the per-chain or per-frame choice (call 2) |

The "three builds" are i686 and x86-64 (llvm-mingw; CI or the desktop) and
`linux-x86_64` (the laptop and CI).

## 6. Laptop and desktop

**The laptop** (`CLAUDE.local.md`: Linux, about 5 GiB, two agents at most,
no llvm-mingw): W0-h, W0-t, W0-r; WB2; WD1 to WD10 (writing and the Linux
compile); WB3a; WB5a, WB5b; the narrow Linux ELF's routes each wave; Y1,
Y2, Y3.

**The desktop**, named for hand-off:

| Hand-off | What | When |
|---|---|---|
| D-gate | i686 `codegen_same.py` of each wave's merged tip against its base; the hosted shadow suite; the i686 and x86-64 builds by hand when CI is not enough | at the end of each wave (0 to 5) |
| W0-p | the Windows window probe | wave 0; before WB5c and before stage C step 5 |
| WB3b | the DirectInput handle table | wave 4 |
| WB5c | the Windows start-up, placed stack, `ImageBase()` on Windows, the based exe | wave 5 |
| D-routes | the ten routes on the Windows 64-bit (and 32-bit) exe hosts | after waves 3, 4 and 5 |

**As run (2026-12-02).** Waves 0 to 3 ran as planned: the units on the
laptop, the desktop's D-gate after waves 0 to 2 and after wave 3, and its
D-routes after wave 3 (section 3, "The desktop's gates for wave 3"). **Waves
4 and 5 ran wholly on the desktop**, on branch `wide-image/stage-b2`: every
unit (WB3a, WB3b; WB5a, WB5b, WB5c, W5-t) as an Opus agent in a worktree
under `D:\bof3x-runs\sb2`, the Linux builds and the narrow ELF's self-tests
in the WSL, the gates by the coordinator there. Owed: the ten routes for
waves 4 and 5 on the Windows exe hosts at both widths and on the narrow Linux
ELF.

## 7. The owner's calls

**Answered by the owner, 2026-12-01:** call 1, **Y1 now** (launched the same day, while the desktop runs
PR #307's checks); calls 2 to 5 **as recommended** (per chain for Y1 and a design note before Y2; the
compile-only based preset in W0-h; `--check-based` in CI at the end of wave 3; i686 `codegen_same.py` on the
desktop, once per wave).

1. **When does the yield track run?** Recommended: **Y1 now**, beside
   stage A's review and waves 0 to 2 (its one source file is in wave 3's
   `core`); Y2 after a short note on call 2; both merged before wave 3
   opens their directories, and before the next beta. The other answer:
   after stage B, which delays a portable quicksave under PIE to stage C.
2. **The site record: per chain or per frame?** Recommended: **per chain
   for Y1** (11 sites, B2's shape, no format question), and **decide for Y2
   by a short design note** first: Y2 holds up to 62 of the 73 places and
   no route reached any of its statements. Whether a per-frame record changes
   the `TASKS` record's format is not checked.
3. **The based compile in stage B?** Recommended: **yes**. W0-h adds a
   compile-only `linux-x86_64-based` preset, so `Wide`'s refusal and item
   12a fail at build time from the first unit. Stage C then makes it link
   PIE and run (`wide-image-round.md` stage C step 1). The other answer
   keeps the preset in stage C, and the `BOF3X_BASED` branches are compiled
   nowhere until then.
4. **When does `--check-based` enter CI?** Recommended: **at the end of
   wave 3**, with the 12b rule, once the coordinator's regenerated census
   shows no bare widening: CI then holds the line while waves 4 and 5 and
   stage C run. The round doc put it at stage D (`wide-image-round.md` 4).
5. **Where does the i686 `codegen_same.py` run?** Recommended: **on the
   desktop, once per wave** (section 2.1). The other answer is a per-unit
   gate, as the 64-bit round had, which on the laptop needs llvm-mingw
   fetched as CI fetches it (`build.yml:54-69`) and two i686 builds per
   check in 5 GiB.

**Answered by the owner, 2026-12-02 (raised by WB5c that day):** call 6, **the word holds
`ImageBase()` and Windows is handed the real handle directly** - the owner prefers the louder
failure in general, more so where CI checks for it, so the based exe stays above 4 GB and a missed
widening faults. Stage C writes the two lines.

6. **`Game_HInstance` in a based Windows exe.** The first answer below is the owner's; both
   are in section 3, "What waves 4 and 5 leave for stage C". One: the word
   holds `ImageBase()` (0x400000) in every based build, and the readers that
   hand a module to the system take `GetModuleHandleW(nullptr)` on based
   Windows. The other: a based exe at a fixed base below 4 GB, which keeps
   the store as it is and puts the executable (and, without `DYNAMIC_BASE`,
   the process's own allocations) back below 4 GB.

## 8. Not verified

- **Nothing here was built or run.** That `Wide`, `CodeFn`, `BOF3_IN_WINDOW`,
  `BOF3_VALUE_IN_POINTER` and the `PatchBytes` wrapper keep the i686 code byte for
  byte is expected from `Low32`'s history (design 12), not measured.
- **That the narrow 64-bit code does not move** is by construction, not by a
  comparison: `codegen_same.py` reads no Linux objects today (W0-t's
  optional extension would measure it).
- **The unit sizes** count census rows. A per-file helper's uses (5,081:
  [`based-image-census.md`](based-image-census.md) 2) are not edited but
  depend on the helper's body; their compile is the check.
- **The 10 own narrowings and 7 message sites** were not mapped to units by
  file here; each unit finds its own from WA3 6.1.
- **The `image_local` reading** may find more statics of ours than
  `g_warp_message`; WB3a's size grows by what W0-r finds.
- **The 23 x86-64 `asm` blocks** are the round doc's count; the 14 files
  here are a `grep`, not a census.
- **ccache across worktrees** on the laptop is not measured.
- **The yield track's place counts** are the audit's reading; it did not
  follow three callers (audit 5), so Y2's high count may grow.
- **WB5c** (a based exe with the image mapped by our loader, a Windows
  placed stack) is designed, not tried. W0-p is its first evidence.

## 9. The brief, per group

Each brief names the goal, the files it owns, the docs to read first
([`wide-image-round.md`](wide-image-round.md), this doc,
[`based-image-design.md`](based-image-design.md) 3, 5, 9, 11,
[`based-image-code-words.md`](based-image-code-words.md),
[`based-image-census.md`](based-image-census.md)), its worktree and build
directory, the checks that mean done, and the hand-back report. Rules 1, 3,
4 and 7 restated: no game data in a doc or a commit; an address is a
constant, never reformatted; no stub (a based branch is written in full or
it is a `Fatal` naming the case); every commit `git commit -s`. A unit does
not commit the generated census files (2). A usage cut resumes with a
message naming the next step; only the hand-back report means merge.

- **W0-h.** Write the helpers of section 3's wave 0 row, each with its three
  bodies (32-bit macro, narrow 64-bit, `BOF3X_BASED`). Spell each 32-bit
  form as the tokens it replaces. Owns `src/common/image_base.h`, a new
  code-word header, `src/hook/detour.h`, `CMakePresets.json` if call 3 is
  yes. Done: the three builds compile, the self-test passes, the desktop's
  i686 `codegen_same.py` 0 differ. Report: each helper's three bodies, the
  object count compared.
- **W0-t.** Teach `width_census.py` the new doors, the marker and the 12b
  rule; teach `fnptr_census.py` `CodeFn` and `CodeTarget`. Owns `tools/`
  only. Done: both census checks pass on today's tree; a scratch file with a
  bare function-type widening fails `--check-based`; CI green. Report: the
  rule's message, the counts before and after.
- **W0-r.** Read the 679 `image_local` rows; give each static of ours a
  `move` verdict with its line. Owns `analysis/based_verdicts.tsv` and a new
  section of `based-image-census.md`. Done: every row read, `--check-based`
  passes. Report: what was found, by file.
  **Done 2026-12-01** ([`based-image-census.md`](based-image-census.md) 10): 36 of the
  679 rows narrow an object of ours; 42 `move` rows added (those 36, and 6 rows outside the set):
  - `g_warp_message` (`field_7.cpp:439`; rows `:548-549`);
  - `g_lines`, `g_tabs` (`fishing_text.cpp:130-131`; rows `:243, 249`);
  - `kLabelCodes`, `g_disc_labels` (`fishing_text.cpp:106, 139`; rows `effect_kind_0f.cpp:133, 136`);
  - the twelve labels buffers (`labels.cpp:247-250`; rows `:451, 481`, `identify.cpp:452, 454`, `battle_extra.cpp:335`);
  - the reading row's `std::malloc` blocks (`dat_load.cpp:380`; rows `msg_box.cpp:303-304`, `msgbox_callees.h:147`);
  - `g_slides` (`widescreen.cpp:143`; rows `menu_list.cpp:601`, `shop_win_2.cpp:486`);
  - the self-test's bank payloads (`std::vector`; row `sound.cpp:763`);
  - objects already moving: the system pool (18 rows), `g_dd` (`d3d.cpp:791`), `g_fakes` (6 rows).
- **W0-p (desktop).** The Windows window probe. Owns
  `tools/platform_probe/` and `probes.yml`. Done: a passing run on the
  desktop, its window address and each case. Report: as
  [`platform-probes.md`](platform-probes.md) 6's rows.
- **WB2.** `Slot32` through `Wide` / `Low32`; `CodeSlot32` for the 26
  code-table members. Owns `src/common/slot32.h`, `tools/gen_symbols.py`.
  Done: `sizeof(GameData)` asserts hold; the three builds compile; i686 0
  differ.
- **WD1 to WD10.** Rewrite every `widen` row of your directories (section 3
  table) by its census `side`: `image`/`word` to `Wide(T, w)`, `code` to
  `CodeFn(T, w)` or `CodeTarget(w)`; the `PatchBytes` sites to the native
  overload; the own narrowings to `OwnCode`; the markers and two-step rows
  your row names. Touch no file outside your directories. Take the rows from
  `analysis/based_census.tsv` (`class = widen`) and
  `analysis/based_verdicts.tsv` (reason names `PatchBytes`). Done: no `widen`
  row of your files is left in a fresh `--based` run but the markers; the
  Linux build compiles; no based compile error in your files; CI green.
  Report: rows rewritten by kind, files, anything the census classed wrong.
- **WB3a.** The room of ours and every `move` row (section 3, wave 4),
  `g_warp_message` and W0-r's finds (`g_lines`, `g_tabs`, `g_disc_labels`,
  `kLabelCodes`, the labels buffers, `g_slides`; `Crt_malloc` for the reading
  row's blocks and the self-test's bank payloads), `LowAlloc`, `OurImage`. Done: i686 0
  differ; the narrow Linux ELF's ten routes unchanged; the self-test; the
  based compile. Report: each object, its holder, its size in the room.
- **WB3b (desktop).** The handle tables. Done: i686 0 differ; the x86-64
  build compiles; the hosted suite. Report: each handle's reader.
- **WB5a.** The POSIX window and layout, the low fence, the header page, the
  task switch, the `asm` blocks. Done: the narrow ELF's routes identical; the
  self-test; the based compile. Report: each `asm` block's verdict.
- **WB5b.** `snapshot.cpp:854`, `dll_base`, the crash reporter, the four
  diagnostics. Done: as WB5a, and a forced fault's report read. Report: the
  report's lines before and after.
- **WB5c (desktop).** The Windows start-up and placed stack, `ImageBase()`,
  the based exe. Done: the i686 code unchanged; the Windows 64-bit exe
  host's routes identical. Report: what was tried and what the unwinder did.
- **Y1, Y2.** Name the statements of section 4 as B2 named its sites
  ([`state-by-name-sites.md`](state-by-name-sites.md) 7 to 9): a site per
  (statement, chain), or per frame for Y2 if call 2 says so. Owns the files
  of its row and `task_yield.h`'s ids in its range. Done: section 4's gate.
  Report: the sites, the frames at no site before and after, the hashes.
