# The wide-image round, stage B: the rewrites, staged

**Status:** IN PROGRESS (2026-12-01: wave 0 run on the laptop and merged into `wide-image/stage-b`
off `main` `133acb6a`, section 3 "Wave 0 as run"; waves 1 to 3 and the other spellings merged, the desktop's D-gate for waves 0 to 2 passed (0 differ), the narrow Linux ELF's ten routes identical to the base, and call 4 done (`--check-based --no-bare-code` in CI), 2026-12-02; the yield
track's Y1 is merged, PR #309). The staging below was written on `wide-image/round` at `b6feeade`, the head of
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

### Wave 5: the start-up and the switch (WB5, three units)

| Unit | What | Files | Machine |
|---|---|---|---|
| **WB5a** the POSIX start-up and the task switch | The window in the `.preinit_array` entry; the layout table, one line per range with `static_assert`s (design 2.2, 2.3); the low fence `[0x10000, 4 GB)` (2.4, recommended there); the header page left closed and `Mode()` the constant 2 (2.5, item 10: the 16 KB page); `exe_host_posix.cpp:220, 221, 267` and `:111` (9.2, the `uptr_var` row); `LowArena::OpenAt` "inside the window" (2.3 step 7); `task_switch_x86_64.h` (design 6: `Bof3_ImageAt`, `sp = base + word`, `Task_Restart`'s entry, `Task_SetStackBase`'s check); then the other x86-64 `asm` blocks, read one by one (23 in all: `wide-image-round.md` 1; a `grep` for `__x86_64__` and `asm` in one live file names 14 files, and `task_switch_x86_64.h` is x86-64 whole) | `src/hook/exe_host_posix.cpp`, `src/os/posix/`, `task_switch_x86_64.h`, `crt_rest.cpp`, `heap_arena.cpp`, the `asm` files | laptop |
| **WB5b** the snapshot, the reporter, the diagnostics | **`snapshot.cpp:854`'s `entry >> 32`** (the audit's find, [`quicksave-portable-audit.md`](quicksave-portable-audit.md) 3.3): in the based build map the native entry back with `Bind_VaOfFunction`; the census lists lines 852-853 but not 854, so no check catches it. The quicksave's `dll_base` as the module's page number (design 7, `snapshot.cpp:288, 412-413`); the crash reporter (design 8: `crash.cpp:131-139`, `crash_posix.cpp:383-388`, the window named once); the four diagnostic two-step rows (section 1) | `src/hook/snapshot.cpp`, `crash.cpp`, `crash_posix.cpp`, `gapwatch.cpp`, `stackwatch_win32.cpp`, `stallwatch.cpp` | laptop; `crash_win32.cpp` and `stackwatch_win32.cpp` compile on the desktop and in CI |
| **WB5c** the Windows start-up | The window by `VirtualAlloc2` (after W0-p proves it); the reservations in `src/os/win32` in the order of 2.3, in `bof3x.dll`'s first initialiser (`.CRT$XCB`); **a Windows `RunOnPlacedStack`** that sets the thread block's `StackBase`, `StackLimit` and `DeallocationStack` as a fiber switch does (2.3: "not written, not run"); **`ImageBase()` from `g_runBase` on Windows** and `DetectHost` without `Low32(base)` (3.3, `host_win32.cpp:24`); the based `bof3x.exe` without `.stub`, `.game`, `.pool`, the image mapped into the window (3.3, option (b) of [`x64-build-design.md`](x64-build-design.md) 1.4) | `src/os/win32/`, `src/hook/host_win32.cpp`, `src/hook/exe_host.cpp`, the link | **desktop** |

WB5a and WB5b share no file and run in parallel; WB5c runs on the desktop
beside them. WB5c is the least known unit: a new loader for the based exe,
designed but not tried.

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
| **Y2** the field and the scenes | `LeaderPanel_S8Leave` (1 to 11 chains), `PartySet_ErrorLoop` (1), six scene steps (1 to 5 each), `Scena17_EndTask` (1), `Scena03_Object5` (class (b): 1 byte, 9 nested in a wait; 1 to 19 chains) | 10 to 62 | `leader_panel.cpp`, `mode_11.cpp`, `scena_03.cpp`, `scena_10_3.cpp`, `scena_13_2.cpp`, `scena_14_2.cpp`, `scena_17.cpp`, `field_3.cpp` (the callers' cuts), `task_yield.h` | 0 |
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
