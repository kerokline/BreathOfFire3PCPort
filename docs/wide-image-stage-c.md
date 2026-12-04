# The wide-image round, stage C: the first based run, staged

**Status:** STABLE (stage C run 2026-12-03..04 on `wide-image/stage-c` and merged as PR #316,
`main` `fc5bfdcc`, 2026-12-04; section 11 is stage C as run, from PR #316's comments. Staged 2026-12-02 on `wide-image/stage-b2` at
`c8d0bf47`, merged with stage B's waves 4 and 5 as PR #315, 2026-12-03). Stage C of [`wide-image-round.md`](wide-image-round.md) section
4, cut into units for a coordinator to launch wave by wave, as
[`wide-image-stage-b.md`](wide-image-stage-b.md) cut stage B. Nothing is
launched from this doc until the owner says so. Nothing under `src/` was
changed to write it, nothing was built, and no game ran. The counts in section
1 were measured today with the commands named beside them; what was sized by
reading is in section 8.

## 0. The shape in one paragraph

Stage B left a based build that compiles on Linux and on Windows and links on
neither: three names are undefined, and a handful of based branches are a
`Fatal` that names stage C (section 1). Stage C writes those, links the based
ELF as PIE with the low fence in its own process, starts it, runs its
self-test, then one route, then the ten state-hash routes against the narrow
ELF of the same commit, a quicksave across the two builds, and the music,
frame-rate and stack measures (round doc stage C steps 1 to 4). Then the same
on Windows x86-64, where the low 4 GB cannot be emptied and the hashes are the
proof (step 5): a based `bof3x.exe` written by `make_exe.py`, the DLL linked
high, `Game_HInstance`'s two lines as the owner decided, the diagnostics that
narrow a native address. One wave of design notes and probes comes first
(WC0), because three mechanisms the code needs are not designed to the line
(the own table's index rule, the based PE's layout, what the state hash can
compare across the two builds). Then one wave of writing units, disjoint by
file (WC1), then the first Linux start (WC2), the Linux runs (WC3) and the
Windows runs (WC4). The builds that exist keep their code: i686
`codegen_same.py` 0 differ, the narrow builds' ten routes identical, as in
stage B. Stage D (every 64-bit build based, the narrow spelling retired) is
not in this doc.

## 1. The counts, re-derived

### 1.1 The based link

| What | Count | Command, or source |
|---|---|---|
| undefined names in the based ELF's link | **3**: `bof3::CodeLookup(unsigned)`, `bof3::PatchBytes(const char*, const volatile void*, const unsigned char*, const unsigned char*, unsigned)`, `bof3::OwnToken(const void*)`; no other error | the WSL, `~/src/sb2-wb5c/build-linux-x86_64-based` (WB5c's tree, `21499eea`: `git diff 21499eea c8d0bf47 -- src cmake CMakeLists.txt CMakePresets.json` is empty, so its sources are this tip's): the link line from `ninja -t commands bof3x`, run by hand with the output to `/tmp/sc-link/bof3x` and the three libraries the tree had not built (`libbof3x_media.a`, `src/os/libbof3x_os.a`, `libSDL3.so.0.4.16`) taken from WB5a's based tree `~/src/sb2-wb5a/build-linux-x86_64-based` (`96124654`; its `src/os` differs from the tip only in `src/os/win32` and `placed.h`). Nothing was compiled; rc 1 |
| the linker's own lines | `CodeLookup` 229, `PatchBytes` 95, `OwnToken` 16, plus 40 "more undefined references ... follow" (39 `CodeLookup`, 1 `PatchBytes`) | the same, `grep "undefined reference"`. GNU ld caps its lines per object, so these are not reference counts. Stage B's "228, 95, 16" (WB5a's tree, `96124654`) is the same measure one tree earlier |
| call sites behind them | **`CodeLookup` 4,282 in 487 objects; the native `PatchBytes` 98 in 67 objects; `OwnToken` 16 in 10 objects** | `objdump -r` over the tree's objects, `R_X86_64_PLT32` relocations against each name (no other relocation type names them); objects by `nm -u` |

The 16 `OwnToken` calls lie in `win_main.cpp` (4, one template
instantiated four times), `yes_no_layout.cpp` (3), `config_text.cpp` (2) and
one each in `menu_frame.cpp`, `menu_verbs.cpp`, `battle_draw.cpp`,
`game_clock.cpp`, `crt_rest.cpp`, `sound_sdl.cpp`, `wav_dump.cpp`; the six
`OwnCode` rows of `draw_emit.cpp` and `wide_rand.cpp` are in no object of
the ELF (hosted stand-ins: code words 6.1). The 98 `PatchBytes` calls are stage B's 97 switch sites and one more
(`PatchBytes(` calls in all: 181, W5-t).

### 1.2 The based branches that name stage C, or stop a based run

Each read at its line today. "Fatal" means the based build stops there by
name; "faults" means it reaches a closed word.

| Site | What it does in the based build | Unit |
|---|---|---|
| `src/hook/bind.cpp:348-359` `Bind_ImportThunk` | **Fatal naming stage C**: "the own page's table g_own and CodeLookup are not written yet" | WC1-l |
| `src/hook/exe_host_posix.cpp:761` (POSIX `BindSlots`) | calls `Bind_ImportThunk` for each of the 14 slots: the Fatal above, at start-up step 13, before any self-test | WC1-l (through `Bind_ImportThunk`) |
| `src/hook/exe_host.cpp:514-545` (Windows `BindSlots`, based) | binds each slot by `OwnToken(function)`, so a slot's index is the order of `OwnToken`'s first calls; `src/hook/crash.cpp:120-126` and code words 2.2 say "import slots at 0..13, functions of ours from 16" | WC0-d1 decides, WC1-l writes |
| `src/hook/bind.cpp:28` `Key(p)` = `Low32(p)` of our function | Fatal in the based build (our code lies outside the window). Reached from `Bind_VaOfFunction(std::uint32_t)` (`:305-321`: its sort, `:313`, `:319`, `:320`) and from `Bind_SelfTest` (`:486`, `:504`, `:531`); `:145` is in `BuildTable`, not compiled based (`:105`) | WC1-l |
| `src/hook/bind.cpp:496-505` (`Bind_SelfTest`, `Bind_Active()`) | reads the token's `E9 rel32` row through `Wide(const std::uint8_t*, expect)`: **faults** on the closed token range under `BOF3X_SELFTEST_ONLY` | WC1-l |
| `src/hook/statehash.cpp:496` | the self-test's `Low32(Bind_Ours(...))`: Fatal (code words 6.1 calls the case moot in the based build) | WC1-l |
| `src/hook/statehash.cpp:787` | `Bind_VaOfFunction(w)` for a page word, in the code-word watch (`:765-`): reaches `Key`, Fatal on its first call | WC1-l |
| `src/game/platform/magic_080.cpp:686` `Game_HInstance.SetValue(hinstance)` | Fatal on Windows, where the hinstance lies above 4 GB (`slot32.h:140`'s message); the owner's call 6 (stage B doc section 7) | WC1-g |
| `src/game/platform/shell.cpp:135` `g.dinput_init(Game_HInstance.Value(), ...)` | would hand DirectInput the word `0x400000` once the store holds `ImageBase()` | WC1-g |
| `src/hook/exe_host.cpp:739-746` | the comment that says the store is a Fatal "until stage C settles the word" | WC1-g |
| `src/hook/gapwatch.cpp:133` `Va(p)` = `Low32(p)` | Fatal for a place of the DLL (21 uses of `Va(` in the file; a Windows developer tool, `BOF3X_GAPWATCH`) | WC1-m |
| `src/hook/stackwatch_win32.cpp:269-270` | `Narrow(ImageBase + AddressOfEntryPoint)` of the executable: the based exe lies above 4 GB, so Fatal when the watch starts | WC1-m |
| `src/game/crt_rest.cpp:81-85` `CallerText` | `Low32(ret)` of a return address of ours and `Low32` of our module's base: Fatal on `Crt_sprintf`'s refusal path only | WC1-m |
| `src/common/code_word.h:57-65`, `:72`, `:84`, `:97`, `:149` | the declarations and the four callers of `CodeLookup` / `OwnToken`; `code_word.h:32-39` says "until then nothing defines them" | WC1-l |
| `src/hook/detour.h:85-88` | the native `PatchBytes` declared, not defined (`detour.h:75-84` says so) | WC1-p |
| `cmake/linux_target.cmake:48-50`, `:96-106` | the based ELF compiled `-fno-pie`, linked `-no-pie -Wl,-Ttext-segment=0x10000000`, left out of `all` | WC1-x |
| `CMakeLists.txt:452-512` | the based DLL compiled, left out of `all`, linked (if it were) `--disable-dynamicbase --image-base 0x10000000` (`:498`); no based `bof3x.exe` step | WC1-e |
| `CMakePresets.json` build presets `linux-x86_64-based`, `x86_64-based` | `targets: ["bof3x_compile"]` | WC1-x |

**Not stage C's, though their comments say "stage C":**
`src/game/task_switch_x86_64.h:45-51` and `src/hook/snapshot.cpp:83-89`
name the 64-bit round's stage C `BOF3X_STACKWATCH=1` run that sets the task
slice (`kSlice` `0x8000`, an estimate: [`x64-build-design.md`](x64-build-design.md)
7.4). It is still open; WC3-m measures it on the based ELF because the window
stack's guard is a closed range (section 4, R6). The many other "stage C"
comments in `src/` and `tools/` are other rounds' (relocatable image C2,
typed data C1 to C4, source layout, New Game).

### 1.3 What stage B's notes said would stop a based run, re-read

| Note (stage B doc section 3, "What waves 4 and 5 leave") | Today, read at its line |
|---|---|
| the own stacks of the mp3 decoder and the snapshot lie outside the window | `src/audio/mp3.cpp:214` `g_stack` (`OwnStack`, `kStackBytes`), `src/hook/snapshot.cpp:1729` `g_own_stack` (256 KB..1 MB) and its 17 `OnOwnStack` calls. A word of the game cannot name a local there; a `Low32(&local)` on either would be a Fatal. **None found by reading `mp3.cpp`'s decoder call path; the snapshot's Take/Restore not read to the end** (section 8). Run on Linux by WC2-s (the snapshot self-test), on Windows by WB5c's probe (an `OwnStack` from the window stack ran) |
| `MAP_32BIT` | **no use in `src/`**: `grep -rn MAP_32BIT src` finds one comment, `src/os/heap.h:60`. The risk is a library's (section 4, R1) |
| `effect_kind_64.cpp:177`'s `g_pixels` | a static of ours, read and written natively through `Particle(i)` (`:179-186`, callers `:308, 339, 379`); **no narrowing of it found** (the file's one `Low32` helper, `AddressOf` `:67`, narrows `table` at `:111`, an image table). By this reading it needs nothing in the based build; WC0-v confirms and records a verdict |
| `crt_rest.cpp`'s `CallerText` (`:81`) | in 1.2; WC1-m |
| `Game_HInstance`'s two lines | in 1.2; WC1-g |
| the done `move` verdicts that may want reading again as `heap` | `analysis/based_verdicts.tsv`; W5-t's note, not counted again here. WC0-v |
| `typed_left --check` stale | **still stale: "6 new sites, 0 keys gone"** (`python tools/typed_left.py --check`, today). `typed_left.py --check` is not a step of `checks.yml` (its `run:` lines, 116-200); `data_census.py --strict` is, and reads `analysis/typed_left.tsv`. The coordinator regenerates it (section 2) |
| `gapwatch.cpp`'s `Va()`, `stackwatch_win32.cpp:270` | in 1.2; WC1-m |
| `g_own` in the reporter | `src/hook/crash.cpp:120-126` names an own-page word by entry and kind only ("g_own holds the function, not this reporter"). WC2-r |

### 1.4 The census, today

| What | Count | Command |
|---|---|---|
| `--check-based --no-bare-code` | ok: **30 widenings, 26 in other spellings, 1,079 helper uses, 767 slot stores; 227 crossings read by hand, 0 unread, 0 orphan verdicts; 0 bare code-side widenings** | `python tools/width_census.py --check-based --no-bare-code` (37 s on the desktop) |
| `analysis/based_code_words.tsv` | **81 rows**: `low32` 41, `narrow_call` 39, `narrow` 1. With no note: 23 `low32` and 10 `narrow_call`. The 23 `low32` rows are 19 `OwnCode` sites, `kind2_object.cpp:294` and `object_kinds.cpp:515` (WD6's based slot stores), `widescreen.cpp:434` (code words 6.1: not a function) and `statehash.cpp:496`; the 10 `narrow_call` rows are `battle_obj.cpp:664` (6.1: not a function) and **the nine `Key()` calls of `bind.cpp`** (`:145` twice, `:313` twice, `:319`, `:320`, `:486`, `:504`, `:531`) | the file, columns 3 and 5 (`awk -F'\t'`), today |
| based compile, Linux and Windows | 0 errors (stage B, WB5c and the final tip's gate; **not run again here**) | stage B doc, "Wave 5 as run" |

## 2. The method: "done" for a build that has never run

As stage B's section 2, and the round doc's section 3, with one change: the
build under change is new, so each step is gated by the step before it, and
the builds that exist are gated as in stage B.

### 2.1 The four firsts, each gated

1. **First link.** The based ELF links PIE with no undefined name; the based
   DLL and `bof3x.exe` link and `make_exe.py --verify-only` passes on the
   based exe. Checked by the build alone, then by `readelf -h -l` (type
   `DYN`, no `LOAD` segment below 4 GB) and `pe_read.py` (the PE32+ header,
   `DYNAMIC_BASE`). CI can hold this (WC2-ci).
2. **First start.** The based ELF reaches `Engine_Main` and its log names
   the window (`0x200000000000` on every form the probe ran), the fence and
   `ImageBase()`. No game data is needed to reach `RefuseWindow`
   (`exe_host_posix.cpp:995`); the rest of the start needs an install.
3. **First self-test.** `BOF3X_SELFTEST_ONLY=1` (with `BOF3X_SHADOW` unset:
   the shadow fuzz is hosted and 32-bit, a Fatal in the exe host, `exe_host.cpp:96-97`) exits 0 with no
   `FATAL` and no `CRASH`, and its log has the narrow ELF's self-test lines
   but for the lines that name a native address or a base. The narrow ELF's
   self-test gives 10,542 lines in the WSL (stage B, WB5a and WB5b); the
   based count is compared, and each line that differs is read.
4. **First route, then the ten.** One route (`field_menu`, 1,409 ticks, the
   shortest) to `end: done`, its state hash compared with the narrow ELF's
   of the same commit on the same home; then the ten. Section 2.3 says what
   "identical" can mean here.

A fault at any step is found, fixed in its unit's file, and the step run
again; the round doc's "a widening the rewrite missed reads an unmapped
address and stops by name" is the point of the fence, so a Linux fault is
evidence, not a setback. Each fix is a commit that names the fault.

### 2.2 The builds that exist keep their code

- **i686:** `codegen_same.py <base>/build <tip>/build`, 0 differ, once per
  wave on the desktop (stage B call 5). Most stage C edits are in
  `BOF3X_BASED` branches, which the i686 build does not compile; the ones
  that are not (`gen_symbols.py`'s output, `make_exe.py`, `CMakeLists.txt`,
  `bind.cpp`'s shared lines) are why the gate stays.
- **The narrow `bof3x.exe`:** `make_exe.py` writes the 32-bit and the
  narrow 64-bit file byte for byte as before (its docstring says so of the
  32-bit file today): the sha256 of both files before and after WC1-e.
- **The narrow 64-bit builds:** the ten routes on the narrow Linux ELF and
  on the Windows exe hosts at both widths, identical to `c06ca0a5`'s (or the
  stage C base's) once, at the end of wave C1, as stage B did after waves 3
  and 5 ([`state-hash.md`](state-hash.md) 6's conditions: `--only-slot0`,
  `BOF3X_SCALE=2`, `BOF3X_OPT=none`, `BOF3X_LAYERING=0`, the skip list).
- **The hosted shadow suite** and the exe host's self-tests (32-bit, the
  moved base `0xA00000`, 64-bit), once per wave on the desktop.
- **The censuses**, every unit: `width_census.py --check`,
  `--check-based --no-bare-code`, `reloc_census.py --check`,
  `reloc_bare.py --check`, `data_census.py --strict`, `yield_audit.py
  --check`. Generated files (`analysis/width_census.tsv`,
  `based_census.tsv`, `based_code_words.tsv`, `typed_left.tsv`, the reloc
  censuses) are the coordinator's, regenerated after each merge.

### 2.3 What a based run's state hash can be compared with

**What the design says.** The words the game holds keep their values
(design 0, 4): the image, the pool, the stack and the arena lie at the same
words in the window; code tokens keep their values and the hash reads them by
value (code words 5); a word into the room of ours is hashed by the bytes it
names, since `OurImage` lists the room as its one content section in the
based build (design 5.6, `span_words.h:177-187`). So the round doc expects
"identical, under the 179 ranges as they stand" (stage C step 2).

**What the code says, which is narrower.** The state hash names a word of
ours by content **only in one of Capcom's pointer slots** recorded before the
injects (`span_words.h` `g_slots`, `IsSlot`; [`state-hash.md`](state-hash.md)
7, design point 1). A word of ours stored anywhere else in the span is
hashed raw: in the narrow ELF as its address in our module (`0x10xxxxxx`),
in the based ELF as its word in the room (`0x01xxxxxx`). Measured evidence
that such words exist: Y1's state hash moved on `masterAndManillo` from tick
715, page `0x7E1000`, when our `.bss` moved a page, because words naming
`fishing_text.cpp`'s buffers are hashed raw (HANDOFF item 000; stage B doc,
W0-r). Those buffers are now in the room (WB3a). **So the based ELF against
the narrow ELF is expected to differ on that page of `masterAndManillo`,
and on any page where a moved object's address is kept outside a slot and
outside the skip list.** Not run: the count of such words.

**What does compare, by construction:** two based runs against each other
(the room's words are the same in every based run: the bump allocator takes
blocks in a fixed order of initialisers - **not verified**, section 8);
the based ELF against the narrow ELF on every page that holds no word of
ours outside a slot.

**The gate proposed** (the owner's call 2, section 7): identical under the
179 ranges; a page that differs is read with `tools/statehash_explain.py`
on raw dumps (`BOF3X_STATEHASH_DUMP`); a difference is accepted only if
every differing word is, in both runs, a pointer to the same object of ours
(narrow: our module; based: the room) at the same offset - a listed pair,
named in this doc with its holder - and anything else is a defect. WC0-h
lists the candidates by reading before the first route, so the list is not
written from what the runs show.

### 2.4 Where the gates run

| Gate | Desktop | Laptop | CI |
|---|---|---|---|
| i686 build, `codegen_same.py`, the hosted suite | yes (llvm-mingw) | no (stage B 2.1) | the i686 build only |
| x86-64 Windows narrow and based builds; `make_exe.py --verify-only` | yes | no | yes, after WC2-ci |
| Linux narrow and based builds, the link | yes, the WSL (stage B waves 4 and 5) | yes (`-j 2`, about 25 minutes from clean) | yes, after WC2-ci |
| the based ELF's start, self-test, routes | yes, the WSL: headless, SDL `offscreen` and `dummy` audio, DXVK on llvmpipe (the WSL has no GPU: memory, "WSL Linux toolchain") | yes, the Radeon (radv) and a real desktop | the start to `RefuseWindow` at most (no game data in CI) |
| the narrow ELF's ten routes | yes (the WSL, a US-disc home: `D:\bof3x-runs\sb2\routes-scratch\route.sh`) | yes (`orig6`'s home) | no |
| the Windows exe hosts' routes, narrow and based | yes (`D:\bof3x-runs\orig6\home`) | no | no |
| the censuses | yes | yes | `--check`, `--check-based --no-bare-code` (`checks.yml:179-182`) |

**The desktop can do every step but one**: a based ELF under a real GPU
driver. Stage B's waves 4 and 5 ran whole on the desktop. The laptop's
Radeon is the only Linux GPU driver either machine has (section 4, R1).

## 3. The waves and units

The round doc's own order: step 1 (the preset, PIE and high), step 2 (the
self-test, one route, the ten), step 3 (the quicksave across builds), step 4
(the music, the hosted suite, the frame times), step 5 (Windows). WC0 and
WC1 are the writing that step 1 needs on both systems; WC2 and WC3 are steps
1 to 4 on Linux; WC4 is step 5.

Unit names are W for this round (round doc 4); C for this stage.

### Wave C0: three design notes, the probes, a reading (five units, all parallel; no `src/` change)

| Unit | What | Files | Machine | Blocked on |
|---|---|---|---|---|
| **WC0-d1** the own table, designed to the line | **Not designed today:** how an own-page index is given. Code words 2.2 and 2.3 say slots `0..13` by slot index, functions of ours from 16 "in the order of the calls"; `crash.cpp:120-126` assumes the same; WB5c's Windows `BindSlots` (`exe_host.cpp:524-527`) binds the slots through `OwnToken(function)`, which gives an index by order of first call, and POSIX `BindSlots` goes through `Bind_ImportThunk(i, ours)`. Decide one rule (recommended: `Bind_ImportThunk(i, target)` fills `g_own[i]` and returns `0x7C5C4000 + 16 * i` on both systems, so the slot words are the narrow build's thunk words; `OwnToken` takes indexes from 16); whether `OwnToken` is called from more than the game's thread (a lock or not); whether `CodeLookup` stays out of line (as `code_word.h:61` declares it) or is the inline body of code words 2.2; whether `kBucketRow` is generated by `gen_symbols.py` (constant-initialised, so the namespace-scope callee tables that call `CodeFn` before `main` find it: code words 2.2) or built at start; what `Bind_SelfTest` checks in the based build in place of `:486` and `:496-505`; what `Bind_VaOfFunction(std::uint32_t)` answers there (no word can equal a native address: 0); what `statehash.cpp:496`'s case becomes | a new section of [`based-image-code-words.md`](based-image-code-words.md) | either | - |
| **WC0-d2** the based Windows link, designed to the line | **Not designed today beyond design 3.3** ("a PE32+ without `.stub`, `.game` and `.pool`, `DYNAMIC_BASE` allowed"): the based file's sections (`.text` with the entry, `.idata`, `.rsrc`), what `make_exe.py`'s 64-bit writer keeps (`build_entry64`, `build_idata`, the manifest), the stamp `DetectHost` reads (`host_win32.cpp:22-38`: PE32+, our stamp, no `.stub`), `HIGH_ENTROPY_VA`, the stack reserve (the window stack is ours; the exe's own stack only runs the start-up), what `make_exe.py verify` checks for it; the DLL's link flags in the based build (`CMakeLists.txt:498` gives the narrow DLL a fixed low base; the based DLL with `DYNAMIC_BASE`, so it lies above 4 GB as the owner's call 6 prefers, or not: section 7, call 4); where the based exe and DLL are written (`build-x86_64-based`), and how the developer launcher starts them (`--host exe` and `BOF3X_EXEFILE`) | a new section of [`based-image-design.md`](based-image-design.md) | desktop | - |
| **WC0-h** the state hash across the two builds | Read the 42 objects of the room (stage B doc, WB3a's table) and the `move` rows of `analysis/based_verdicts.tsv` for where each object's address is kept: in a Capcom slot (`span_words.h` `g_slots`: hashed by content in both builds), in the skip list (`tools/statehash_skip.txt`), or elsewhere in the span (hashed raw: a difference between the builds). List the third kind with page and holder; propose the comparison rule of 2.3 in `tools/statehash.py`'s terms, or a hash rule. No run | a new section of [`state-hash.md`](state-hash.md) | either | - |
| **WC0-p** the probes | Linux: `strace -f -e trace=mmap,mremap` of the narrow ELF's self-test and of one route's first 2,000 ticks, in the WSL (llvmpipe) and on the laptop (radv): every `MAP_32BIT` and every mapping below 4 GB that is not the image's (R1). Windows: `tools/platform_probe/based_start_win.cpp` given five cases on the window stack - a window created and its messages pumped, a Direct3D 11 device and a present, `DirectInput8Create` with the real hinstance, a stack overflow, the fallback window method forced (R4, R5, R6, R8) - and the `IMAGE_DLLCHARACTERISTICS_EX` read from the probe exe (R7). Each case a counted line, as WB5c's | `tools/platform_probe/` (Windows); the Linux probe is a command, its output in this doc's section 4 | desktop (Windows, WSL); laptop (radv) | - |
| **WC0-v** the reading | The done `move` verdicts re-read for `heap` (W5-t's note: `Music_File`'s turned out to be one); `effect_kind_64.cpp:177`'s `g_pixels` (1.3: no narrowing found) given a verdict row; the two own stacks' call paths (`mp3.cpp` decode, `snapshot.cpp` Take / Restore) read for a `Low32` of a local | `analysis/based_verdicts.tsv`, a new section of [`based-image-census.md`](based-image-census.md) | either; no build | - |

### Wave C1: the writing (six units, all parallel, disjoint by file)

| Unit | What | Files | Machine | Blocked on |
|---|---|---|---|---|
| **WC1-l** the code lookup and the own table | `CodeLookup` (a bound VA's token through `kBucketRow` and `kBind`; the own page through `g_own`; a miss a `Fatal` naming the word, `Bind_VaOf`, `Bind_FuncName`: code words 2.2); `OwnToken`; `g_own[256]`; the based `Bind_ImportThunk` by WC0-d1's rule; `Bind_SelfTest`'s and `Bind_VaOfFunction(std::uint32_t)`'s based forms; `statehash.cpp:496` and `:787`; `kBucketRow` from `gen_symbols.py` under `BOF3X_BASED` only (the i686 and narrow `bind.gen.h` unchanged); `exe_host.cpp`'s Windows `BindSlots` brought to the same rule is WC1-g's file, so WC1-l states the call and WC1-g writes it | `src/hook/bind.cpp`, `src/hook/bind.h`, `src/common/code_word.h`, `src/hook/statehash.cpp`, `tools/gen_symbols.py` | desktop (WSL for Linux; i686 for the D-gate) | WC0-d1 |
| **WC1-p** the based `PatchBytes` | The native overload's body (design 5.5): the bytes compared at `ours`, `CodeOff(name)` honoured, the write, the log line with `%p` and the name; no linked-span test. Read whether `MemProtect` to read-write-execute is wanted on a data byte of ours (the narrow body does it, `detour.cpp:276`; a switch of ours is never code) | `src/hook/detour.cpp` | desktop | - |
| **WC1-x** the PIE link on Linux | In the based tree only: `-fPIE` for `bof3x`, `bof3x_os` and `bof3x_media` (they are linked into the ELF; the narrow tree keeps `-fno-pie`, so the narrow ELF's code does not move), `-pie`, no `-Ttext-segment`; the based ELF in `all` of its own tree; the two based build presets' targets from `bof3x_compile` to the program. Then the link: first with the three names undefined (any other undefined name or a relocation the PIE refuses, `R_X86_64_32` against a symbol, is this unit's: an `asm` operand spelled absolute, R2), and once WC1-l and WC1-p merge, none. `exe_host_posix.cpp` where it assumes the ELF at `0x10000000` (its line 11's comment; `g_ownBase` is the module's run-time base already, WB5a step 5) | `cmake/linux_target.cmake`, `CMakePresets.json`, `src/hook/exe_host_posix.cpp` | desktop (WSL) | - |
| **WC1-e** the based exe and DLL | `make_exe.py --based` (with `--width 64`) by WC0-d2's layout; `pe_read.py` reading it; `CMakeLists.txt`'s Windows based part: the DLL's link flags by WC0-d2 and call 4, the based exe written beside the DLL, both in `all` of the based tree. The narrow files byte for byte as before (2.2) | `tools/make_exe.py`, `tools/pe_read.py`, `CMakeLists.txt` | desktop | WC0-d2 |
| **WC1-g** `Game_HInstance` and the Windows slots | The owner's call 6: in every based build the word holds `ImageBase()` (`magic_080.cpp:686`'s store, based Windows: `SetValue` of the word, as POSIX hands it, `exe_host_posix.cpp:889-893`); the one reader that hands it to the system, `shell.cpp:135`, takes `GetModuleHandleW(nullptr)` on based Windows; `game_window_win32.cpp` already takes `Engine_Main`'s native argument (stage B doc, call 6). `exe_host.cpp:739-746`'s comment brought to it, and `exe_host.cpp`'s based `BindSlots` (`:514-545`) to WC0-d1's index rule | `src/game/platform/magic_080.cpp`, `src/game/platform/shell.cpp`, `src/hook/exe_host.cpp` | desktop | WC0-d1 for `BindSlots` only |
| **WC1-m** the messages and diagnostics that narrow a native address | `gapwatch.cpp`'s `Va()` (a native address of the DLL is not a word in the based build: the window test for an image place, the module offset for ours, as `CallerTag` does); `stackwatch_win32.cpp:269-270` (the executable's entry as a native address in a message, not a word); `crt_rest.cpp:81-85` `CallerText` (`CallerTag`'s offset in the based build) | `src/hook/gapwatch.cpp`, `src/hook/stackwatch_win32.cpp`, `src/game/crt_rest.cpp` | desktop (both are Windows-compiled; `crt_rest.cpp` both) | - |

After wave C1 the coordinator: merges in order WC1-p, WC1-l, WC1-x (the
link then has no undefined name), then WC1-g, WC1-m, WC1-e; regenerates the
censuses; runs the D-gate (i686 0 differ, the hosted suite, the exe host's
three self-tests) and the narrow builds' ten routes (2.2).

### Wave C2: the first Linux start (three units, parallel)

| Unit | What | Files | Machine | Blocked on |
|---|---|---|---|---|
| **WC2-s** first start, first self-test | The based ELF from a clean based tree in the WSL; the start to `Engine_Main` and the log's window, fence and image lines; then `BOF3X_SELFTEST_ONLY=1` on the US-disc home. Every fault read (the reporter names the word: design 8) and fixed in the file that holds it, a commit each; the self-test's log against the narrow ELF's (2.1, step 3). Then the same on the laptop's Radeon, once, for R1 | **any file a fault names**, but those of WC2-r and WC2-ci; each fix's file listed in the report | desktop (WSL); laptop once | wave C1 merged |
| **WC2-r** the reporter names our functions | `crash.cpp`'s own-page branch (`:120-126`) names the function from `g_own` (WC1-l's accessor); `crash_posix.cpp` and `crash_win32.cpp` the same where they name a window word; a forced fault (`BOF3X_CRASH_TEST=0` under `BOF3X_SELFTEST_ONLY=1`, as WB5b ran it) read before and after on the narrow ELF and, once WC2-s starts, on the based one | `src/hook/crash.cpp`, `src/hook/crash_posix.cpp`, `src/hook/crash_win32.cpp` | desktop | WC1-l |
| **WC2-ci** CI | `build.yml`: a `linux-x86_64-based` job (configure, build the ELF, the shape check: type `DYN`, no segment below 4 GB) and an `x86_64-based` job (the DLL and the based exe, `make_exe.py --verify-only`); `.github/scripts/linux-build.sh` given the based shape check. What `--check-based --no-bare-code` already holds stays in `checks.yml:181-182`. Whether a job runs the ELF to `RefuseWindow` with no game data (the window and the fence on a hosted runner) is this unit's to try and report | `.github/workflows/build.yml`, `.github/scripts/linux-build.sh` | desktop; CI | WC1-x, WC1-e |

### Wave C3: the Linux runs (the coordinator's, one game at a time; one unit)

| Unit | What | Files | Machine | Blocked on |
|---|---|---|---|---|
| **WC3-r** one route, then the ten | The based ELF and the narrow ELF of the same commit, both built in the WSL, one home copy each, `route.sh`'s method (the lock `D:\bof3x-runs\sb2\game.lock`, the quiet-machine wait, `orig6`'s settings); `field_menu` first, its narrow side twice (the noise floor); then the ten. Each difference read with `statehash_explain.py` and held to the rule of 2.3 (call 2) | none in the repo; a scratch under `D:\bof3x-runs\` and `~/bof3x-runs/` | desktop (WSL) | WC2-s; WC0-h |
| **WC3-q** the quicksave across builds | A take in the narrow ELF loaded in the based ELF, and the reverse, each played on to the end of the route with its state hash (round doc step 3). The take at a place that is portable today (a named site; Y1's 16..26, B2's 0..15): the load goes by name (format 2's portable path, design 7) because `dll_base` differs (a page number against a `Low32`); the `rdata_fnv` line differs by the two import slots (design 7: expected, logged, not a refusal). A take at one of the 13 unnamed places is refused as not portable on both builds, as today (Y2b..Y2d, section 7 call 3). The cases from [`quicksave-routes.md`](quicksave-routes.md)'s recipes and `BOF3X_QSPORTABLE` as Y1 used it | none in the repo (scratch) | desktop (WSL) | WC3-r's first route |
| **WC3-m** the music, the frame rate, the stack | `tools/music_heard.py` on the based route logs (every route); `BOF3X_FPS_LOG=1` (drawn and logic frames a second, and the draw step's time) on two routes, based and narrow, quiet machine; `BOF3X_STACKWATCH=1` on the ten routes for the deepest use of the main stack and each task slice (R6) | none in the repo (scratch) | desktop (WSL); laptop for a frame-rate pair on a GPU | WC3-r |

Round doc step 4 also names "the hosted suite": it is the i686 build's and
runs in each wave's D-gate (2.2); the based build has no hosted form.

### Wave C4: Windows (one unit, then the coordinator's runs)

| Unit | What | Files | Machine | Blocked on |
|---|---|---|---|---|
| **WC4-s** the first Windows based start | The based exe and DLL from a clean `build-x86_64-based`; started through the developer launcher's copy with `--no-config` and `--host exe`; the log's window and image lines; then `BOF3X_SELFTEST_ONLY=1`. Each fault fixed where it lies, a commit each (as WC2-s). The arena's high mark logged at the end of a route (design 5.3, "stage C step 5 logs the arena's high mark": since WC4-t, a `heap        the arena at ...` line at a recipe's end and at the self-test's end; 5.7 MB of 256 MB on `field_menu`, 0.3 MB on the self-test) | any file a fault names | desktop | wave C2 merged |
| **WC4-r** the Windows routes and the quicksave | The ten routes on the based exe against the narrow 64-bit exe host of the same commit, `D:\bof3x-runs\orig6\home`, `hash5.py`'s method; the quicksave across the two builds as WC3-q; `music_heard.py`; `BOF3X_FPS_LOG=1` on two routes | none in the repo (scratch) | desktop | WC4-s |

### What is left to stage D, and after the round

- **Stage D** (round doc 4): the `x86_64` and `linux-x86_64` presets build
  based, the Linux release with them; the narrow 64-bit spelling retired
  (the fixed low link, the low arena's placement, the `rel32` rows and the
  import thunks on x86-64, `Key()`), each removal held to the ten routes;
  `SCAFFOLDING.md`, [`x64-build-design.md`](x64-build-design.md) amended;
  STATUS, HANDOFF, I53, I73, I75 brought to what was built. `--check-based`
  is in CI already (stage B call 4). The narrow builds' last hashes are the
  references; no new references (round doc 4).
- **Not in stage C:** the based build as a player's build (stage D); Proton
  or Wine running the based exe (section 8); ARM64 code of any kind.
- **After the round** (round doc 5): the x87 rewrite (I75 step 1); ARM64
  Linux on the Pi; the native macOS ARM64 build (I73), which needs this
  round, the x87 rewrite, the renderer's stage S5 and a person with a Mac;
  Android on the based image (call 3 of 2026-11-30).

### Blocked-on, in one list

WC0-*: nothing. WC1-l and WC1-g's `BindSlots` on WC0-d1; WC1-e on WC0-d2;
WC1-p, WC1-x, WC1-m on nothing. WC2-s on wave C1 merged; WC2-r on WC1-l;
WC2-ci on WC1-x and WC1-e. WC3-r on WC2-s and WC0-h; WC3-q and WC3-m on
WC3-r. WC4-s on wave C2 merged (Linux first: call 1); WC4-r on WC4-s.

## 4. Risks, each with its evidence and the cheapest probe

| # | Risk | Evidence today | Cheapest probe, before a unit depends on it |
|---|---|---|---|
| R1 | **A library maps with `MAP_32BIT` or a fixed low hint under the low fence** (llvmpipe's JIT, radv, DXVK, SDL, the C library), and fails or crashes where the narrow ELF ran | none in `src/` (1.3); the fence's start test held nothing (stage B, WB5a: a program linking the start-up alone, no GPU library loaded); the probe of `platform-probes.md` 6 loads no driver | WC0-p's `strace` of the narrow ELF in the WSL and on the laptop: no `MAP_32BIT`, no low hint, retires it for those two drivers. Then WC2-s's first start on each |
| R2 | **The PIE link refuses an operand** spelled for a non-PIE ELF (an `asm` block that names a symbol by absolute address; `-fno-pie` objects in a static library) | the 64-bit round counted 29 `asm` symbol operands in 10 live files (`x64-build-round.md` 1); WB5a rewrote the task switch to `(%rip)` forms and read every other block for words, not for PIE | WC1-x's first link: GNU ld names each `R_X86_64_32` / `32S` it refuses. Minutes, no run |
| R3 | **DXVK-native and SDL in a PIE process** | they are shared libraries, position-independent already; the narrow ELF is the odd one, not they. No based run | WC2-s's first start |
| R4 | **The Windows unwinder, and the system's callbacks, beyond what the probe ran**: window messages dispatched on the window stack (user-mode callbacks), a Direct3D 11 device and present, DirectInput, the crash reporter's stack walk from the window stack | WB5c's probe: a C++ throw, an access violation, a minidump, an `OwnStack` and the filter, all on the window stack, 29 lines, 0 failed; no window, no device, no DirectInput | WC0-p's Windows cases (a window pumped, a device, `DirectInput8Create`), each a counted line |
| R5 | **`VirtualAlloc2` absent** (Windows before 10 1803, and Wine or Proton if theirs lacks `MEM_ADDRESS_REQUIREMENTS`) | the fallback (reserve 8 GB, release, reserve the aligned 4 GB) is written (WB5c, `src/os/win32/addr_window.cpp`) and ran in the probe's own form; **never in the game's** | WC0-p forces the fallback in `based_start_win.cpp`. Proton: not in stage C (section 8) |
| R6 | **A stack overflow on the window stack** | the guard is a closed range, not a guard page; on Linux the reporter runs on an alternate stack (`crash_posix.cpp:99, 358, 454-457`: `sigaltstack`, `SA_ONSTACK`), so a fault there is named; **on Windows no `SetThreadStackGuarantee` in `src/`** (`grep`), so the dispatcher may find no stack below the fault and the process end unreported. The task slice `0x8000` is the 64-bit round's estimate, not measured (1.2) | WC0-p's overflow case on Windows; WC3-m's `BOF3X_STACKWATCH=1` on the ten routes |
| R7 | **CET user shadow stacks** under a based exe (the task switch moves `rsp` and returns on another stack) | the narrow exe runs today with the same switch, so CET is off for it; the probe's process had shadow stacks off (design 12); `CETCOMPAT` is not named in `make_exe.py`, `pe_read.py` or `CMakeLists.txt` (`grep`) | WC0-p reads the extended characteristics of the probe exe; WC1-e's verify checks the based exe does not set `CETCOMPAT` |
| R8 | **The state hash cannot be identical across the two builds** where a word of ours lies outside Capcom's slots | 2.3: `masterAndManillo` page `0x7E1000` moved when our `.bss` did (Y1); the hash names words of ours only in slots | WC0-h's reading, before WC3-r |
| R9 | **The room's order across runs** (the bump allocator's blocks taken by initialisers whose order is the link's) | WB3a: a `constinit` cursor, blocks in initialiser order; one order per link, so two runs of one build agree; two builds do not need to (words into the room hash by content in slots, 2.3) | WC3-r's noise floor (two based runs of `field_menu`) |
| R10 | **An object of ours used during static initialisation** before its room block is bound (design 5.1: "a use before the reference is bound reads through a null reference and faults at once") | a reading of where the objects are used (design 12) | WC2-s's first start: it faults at once if so |
| R11 | **`OwnToken` from another thread** (the sound thread, the log writer) | the 16 sites run in `Inject`s and start-up steps (`exe_host_steps.h` steps 13, 14, 18) by reading; `wav_dump.cpp:746` and `win_main.cpp:199` are developer switches | WC0-d1's reading of each caller's thread |

## 5. The gates, by unit

| Unit | Gate | The finds it must take |
|---|---|---|
| WC0-d1, WC0-d2, WC0-h | the note answers each question in its row, each claim citing a line or a run; the coordinator reads it before the unit it blocks | the own-page index rule (1.2); the PE's sections; the words hashed raw (2.3) |
| WC0-p | each case a counted line, passing or failing; the Linux `strace` lines quoted with their addresses | R1, R4, R5, R6, R7 |
| WC0-v | `--check-based --no-bare-code` passes; every row read | `g_pixels`; the own stacks |
| WC1-l | i686 0 differ; the narrow `bind.gen.h` unchanged; the based compile 0 errors; the based link's undefined names fall to `PatchBytes` alone (or none with WC1-p) | the nine `Key()` calls; `statehash.cpp:496, 787`; `Bind_ImportThunk` |
| WC1-p | i686 0 differ; the based compile; the link has no `PatchBytes` name | - |
| WC1-x | the narrow ELF's objects unchanged (`codegen_same.py --ext .o` against the base's, W0-t's extension); the based ELF links PIE (with WC1-l and WC1-p: no undefined name); `readelf` type `DYN` | R2 |
| WC1-e | the narrow 32-bit and 64-bit `bof3x.exe` byte for byte (sha256); i686 0 differ; the based DLL and exe link and `make_exe.py --verify-only` passes on the based exe | R7's bit |
| WC1-g | i686 0 differ; the x86-64 narrow and based builds compile | call 6 |
| WC1-m | i686 0 differ; the narrow and based Windows builds compile; `BOF3X_GAPWATCH` and `BOF3X_STACKWATCH` started on the narrow 64-bit exe host's self-test, their lines unchanged | - |
| end of wave C1 | the D-gate (i686 0 differ, the hosted suite, the exe host's three self-tests); the narrow ELF's and the Windows exe hosts' ten routes identical to the base; the censuses | - |
| WC2-s | the based ELF's self-test exits 0, 0 `FATAL`, 0 `CRASH`; its lines against the narrow ELF's read; the same once on the laptop | R1, R3, R10 |
| WC2-r | a forced fault on the based ELF names the window, a word and an own-page function by name | - |
| WC2-ci | the two jobs green on the branch's push | - |
| WC3-r | `field_menu` to `done`, then the ten: each identical to the narrow ELF of the same commit, or each differing word a listed pair (2.3, call 2); a second based `field_menu` identical to the first | R8, R9 |
| WC3-q | both directions load by name and play on to the hashes of WC3-r's rule; the refusals are the expected ones | - |
| WC3-m | `music_heard.py` clean on every route; logic frames 30 a second in every second on both builds (call 5); the deepest stack use recorded against the guard | R6 |
| WC4-s | the based exe's self-test exits 0, 0 `FATAL`; the arena's high mark recorded | R4, R5 |
| WC4-r | the ten routes as WC3-r against the narrow 64-bit exe host; the quicksave as WC3-q; the music; the frame rate | - |

## 6. Machines, and what a person must run

**The desktop** (Windows 11 build 26300, llvm-mingw, the WSL with clang,
cmake and SDL headers, Vulkan through llvmpipe only): every unit, every
build, every route of WC3 and WC4, as stage B's waves 4 and 5 ran. Its game
runs one at a time under `D:\bof3x-runs\sb2\game.lock`, on a quiet machine
(no compiler running: `route.sh`'s watch). Agents work in worktrees under
`D:\bof3x-runs\` (Defender: the memory note on harness roots), the Linux
trees under `~/src/` in the WSL.

**The laptop** (Linux, the Radeon, a real desktop, about 5 GiB, two agents at
most): WC0-p's `strace` under radv; WC2-s's one start under radv; WC3-m's
frame-rate pair on a GPU. Not needed for anything else.

**CI**: the i686 and narrow builds as today; the two based jobs after
WC2-ci; the census checks. No game data, so no self-test of the game and no
route.

**What a person must run:** nothing in stage C's gates. The owner's eye on
the based ELF in a window on the laptop's own desktop is worth one look
(a window that never has the focus leaves the game at frame 1: HANDOFF 00,
the SDL GPU round), and is not a gate. Other Windows versions (10, Server,
ARM) and Proton are not on either machine (section 8).

## 7. The owner's calls

**Already answered, carried here:**

- 2026-11-30 (round doc 6): the based image is the round (1); every 64-bit
  build becomes based once stage C passes (2); Android takes the based image
  (3); ARM64 only for the Mac (4); this round, then the x87 rewrite (5);
  launch held for the owner's word (6).
- 2026-12-01 (design 10): PIE accepted for the based ELF, after the
  quicksave audit (item 7); `Low32` of a function pointer a compile error in
  the based build (12a); the function-cast rule in `--check-based` (12b).
- 2026-12-01 (stage B doc 7): Y1 then; per chain for Y1, a note before Y2;
  the compile-only based preset in stage B; `--check-based` in CI at the end
  of wave 3; i686 `codegen_same.py` on the desktop once a wave (calls 1 to
  5). Y2's shape: decided ([`yield-site-record.md`](yield-site-record.md) 6;
  Y2a built and merged into `main` before stage B's wave 3, `6af70e0f`).
- 2026-12-02 (stage B doc 7, call 6): `Game_HInstance` holds `ImageBase()`;
  Windows is handed the real handle directly; the based exe stays above
  4 GB, "the louder failure", more so where CI checks for it.
- 2026-12-02: `BOF3_VALUE_IN_POINTER`, the marker's name (design 9.3).

**Answered 2026-12-03 (the owner, at the launch of wave C0):**

- **Call 1: neither as proposed.** The Linux work goes to the laptop and the
  Windows work stays on the desktop, the two in parallel, through one draft
  pull request on `wide-image/stage-c`. So WC4 no longer waits for WC2: the
  Windows based run may come before the Linux one, without the fence's
  help. Section 10 has the split.
- **Call 2: identical but for listed pairs** (the recommendation).
- **Call 3: no**, WC3-q first (the recommendation).
- **Call 4: high** (`DYNAMIC_BASE` with `HIGH_ENTROPY_VA`; the owner: "I
  think linking high makes sense"), after asking what it does to a
  quicksave between starts: the exact load holds while the DLL's base
  holds (the same on one boot in WC0-d2's probe, a stand-in DLL), and a
  moved base loads by name at a named site. Section 13.8 of
  [`based-image-design.md`](based-image-design.md) holds both answers; the
  low one is the alternative not taken. The owner asked in the same breath
  for the path to naming the 13 unnamed places: the yield track's Y2b to
  Y2d (HANDOFF item 000, step 2).
- **Call 5: not asked yet.**

**As staged (recommendation first):**

1. **Linux, then Windows; or both together?** The round doc orders the runs
   (stage C steps 1 to 4 on Linux, step 5 "the same on Windows"), so the
   question is only whether the Windows units are written beside the Linux
   ones. **Recommended: written together (wave C1 holds both; they share no
   file), run Linux first** (WC4 after WC2), because the fence makes a
   missed widening fault by name on Linux and Windows has no fence, so a
   fault class found on Linux is fixed before the Windows run hides it. The
   other answer: the Windows units after WC3 passes, which costs the
   calendar time of one wave and saves rework only if Linux changes a
   decision the Windows units took (WC0-d1's index rule is the one shared
   decision, and it lands in wave C0 either way).
2. **What "identical" means for the routes.** The round doc says identical
   under the 179 ranges; the code says words of ours outside Capcom's slots
   hash raw, so some pages are expected to differ (2.3). **Recommended:
   identical, except words that WC0-h lists before the run as a pointer to
   the same object of ours in both builds at the same offset**, accepted as
   named pairs by a comparison rule in `tools/statehash.py`, the hash itself
   unchanged, the references kept (round doc stage D: "no new references").
   The other answer: strict identity, with the hash taught to name those
   words by content (a new hash revision, the narrow references recorded
   again on both systems before the comparison), which is the stronger
   proof and is the larger change. A third, weaker one: run to `done` with a
   based hash pair of its own (based against based), which proves
   determinism and not equality, and is not recommended as the gate.
3. **Y2b before stage C's quicksave unit?** **Recommended: no.** WC3-q
   proves the cross-build load at places portable today; the 13 unnamed
   places are refused in both builds alike, which is no new behaviour, and
   Y2b's gate is chapter-jump saves that WC3-q does not need. The other
   answer: Y2b first (HANDOFF item 000's next step on the yield track), so
   the proof also covers the scene steps; it delays WC3-q by Y2b's unit.
4. **The based DLL's link: high or low?** Not answered by call 6, which
   spoke of the exe. **Recommended: `DYNAMIC_BASE` with
   `HIGH_ENTROPY_VA`, so the DLL lies above 4 GB**, by call 6's reason (a
   missed narrowing of our address faults); `dll_base`'s page number was
   designed for a moving module (design 7). The other answer: keep the
   narrow DLL's fixed `0x10000000` (`CMakeLists.txt:498`), which keeps a
   based quicksave's exact load across runs on Windows (the DLL does not
   move) and puts our code back below 4 GB, where a `Low32` of it passes.
5. **The frame-rate gate.** The one counter that exists, `BOF3X_FPS_LOG=1`,
   gives drawn and logic frames a second and the draw step's time (the SDL
   GPU round's 5.7); the based cost (`Wide`'s test and add, `CodeLookup`) is
   in the logic step, which no counter times. **Recommended: the gate is
   "30 logic frames a second in every second" on both builds, and the cost
   a measurement, not a gate**; a logic-step timer is a tooling change for
   a later day. The other answer: a logic-step timer written in WC3-m
   (a developer switch, no ledger entry) and a bound on the difference.

## 8. Not verified

- **Nothing here was built or run** but the link of 1.1 (existing objects,
  a hand-run link line, three libraries from an older tree) and the census
  and `typed_left` checks.
- **The call-site counts** of 1.1 are relocations in objects compiled at
  `-O2`: inlining makes them a count of calls in the code, not of source
  sites.
- **The own stacks** (1.3): `mp3.cpp`'s decoder path was read for a
  narrowing of a local; the snapshot's Take and Restore were not read to
  the end. WC0-v reads them.
- **`effect_kind_64.cpp:177`** needs nothing by one reading (1.3).
- **2.3's expected differences** are inferred from Y1's `masterAndManillo`
  page and the hash's slot rule; how many words, on which routes, is
  WC0-h's to list and WC3-r's to measure.
- **The room's block order** (R9) is the order of the initialisers in one
  link, by reading WB3a's report; not run.
- **That `-fPIE` for the based tree leaves the narrow tree's code as it
  is** follows from their being separate configurations; WC1-x's gate
  measures it.
- **Proton and Wine** with the based exe: not on either machine's list, and
  not in stage C. It matters at stage D, when the 64-bit Windows build
  becomes based ([`linux-round.md`](linux-round.md) tier 1 runs the exe
  under Proton). `VirtualAlloc2` with `MEM_ADDRESS_REQUIREMENTS` under Wine
  is not checked.
- **The arena's high-mark line** (design 5.3) may not exist in the log;
  not checked.
- **Unit sizes** are by reading: WC1-l (the lookup, the own table, the
  self-test's based form, a generated table) is the largest; WC1-e (a new
  writer mode) the least known, as WB5c was in stage B. WC2-s and WC4-s are
  open-ended by nature: their size is the number of faults the first runs
  find.
- **Other Windows versions** (10, Server, ARM) and a process with the
  game's drivers loaded on another GPU: not on either machine.

## 9. The brief, per unit

Every unit reads first: [`wide-image-round.md`](wide-image-round.md) (stage
C and D), this doc (its row, sections 2 and 5),
[`based-image-design.md`](based-image-design.md) (2, 3.3, 4, 7, 8),
[`based-image-code-words.md`](based-image-code-words.md) (2, 5, 6.1), and
[`wide-image-stage-b.md`](wide-image-stage-b.md) section 3's "as run"
subsections for waves 4 and 5. The working rules, as stage B's:

- **One owner per file.** A unit edits only the files of its row. WC2-s and
  WC4-s may edit any file a fault names but those another unit of their
  wave owns; each such file is in the report.
- **Generated files are the coordinator's** (2.2): a unit does not commit
  `analysis/width_census.tsv`, `based_census.tsv`, `based_code_words.tsv`,
  `typed_left.tsv` or the reloc censuses. `analysis/based_verdicts.tsv` is
  hand-written and WC0-v's.
- **No stub** (CLAUDE.md rule 4): a based branch is written in full or is a
  `Fatal` naming the case. An address is a constant, never reformatted (rule
  3). No game data in a doc, a log quoted or a commit (rule 1).
- **`git commit -s`**, every commit; the message ends with the
  `Co-Authored-By` line the session gives.
- **`--no-config`** on every launcher start, so no window opens on the
  owner's screen (the incident of wave 4).
- **Game runs one at a time** under `D:\bof3x-runs\sb2\game.lock` (or the
  wave's own lock), **routes on a quiet machine** (no compiler; `route.sh`'s
  watch), the owner away or told.
- A usage cut resumes with a message naming the next step; only the
  hand-back report means merge.

**WC0-d1.** Goal: the own table and the lookup designed to the line, so
WC1-l writes and does not decide. Owns: a new section of
`based-image-code-words.md`. Read: code words 2.1 to 2.3, 6.1;
`src/hook/bind.cpp`, `bind.h`, `src/common/code_word.h`,
`src/hook/exe_host.cpp:514-545`, `src/hook/exe_host_posix.cpp:750-790`,
`src/hook/crash.cpp:100-130`, `src/hook/statehash.cpp:480-500, 765-800`,
`tools/gen_symbols.py`'s bind table. Done: each question of the unit's row
answered with the line it rests on. Report: the rules, one line each; any
place the code and the design disagree.

**WC0-d2.** Goal: the based Windows exe and DLL designed to the line. Owns:
a new section of `based-image-design.md`. Read: design 3.3;
[`x64-build-design.md`](x64-build-design.md) 1 and 2; `tools/make_exe.py`
(its docstring, `write`, `verify`, `build_entry64`, `build_idata`),
`tools/pe_read.py`, `src/hook/exe_window_win32.cpp`, `src/hook/host_win32.cpp`,
`CMakeLists.txt:452-575`. Done: the sections, header fields, stamp, flags
and checks listed; the DLL's flags with call 4's answer. Report: the
layout table; what `verify` will check.

**WC0-h.** Goal: the list of words a based run hashes differently from a
narrow run. Owns: a new section of `state-hash.md`. Read: `state-hash.md`
3, 6, 7, 8; `src/hook/span_words.h`; `tools/statehash_skip.txt`; stage B's
WB3a table and `analysis/based_verdicts.tsv`'s `move` rows. Done: each of
the 42 room objects and each `move` row placed in one of the three kinds of
2.3, the third kind with page and holder; the comparison rule written in
`statehash.py`'s terms. Report: the list; the rule; anything that would
need a hash change.

**WC0-p.** Goal: R1, R4 to R7 retired or confirmed before a unit depends on
them. Owns: `tools/platform_probe/` (Windows). Read: section 4;
`platform-probes.md` 6, 6.1; stage B's WB5c probe table;
`tools/platform_probe/based_start_win.cpp`, `.sh`. Done: the Linux `strace`
lines from the WSL and the laptop, and the five new Windows cases plus the
CET read, each a counted line. Report: as WB5c's table, a row a case.

**WC0-v.** Goal: the readings stage B left. Owns:
`analysis/based_verdicts.tsv`, a new section of `based-image-census.md`.
Done: each `move` row re-read for `heap`; `g_pixels`' verdict; the own
stacks' paths read; `--check-based --no-bare-code` passes. Report: rows
changed, with reasons.

**WC1-l.** Goal: `CodeLookup`, `OwnToken`, `g_own`, the based
`Bind_ImportThunk`, and the based forms of `Bind_SelfTest`,
`Bind_VaOfFunction(std::uint32_t)` and `statehash.cpp:496, 787`, by WC0-d1.
Owns: `src/hook/bind.cpp`, `bind.h`, `src/common/code_word.h`,
`src/hook/statehash.cpp`, `tools/gen_symbols.py`. Done: i686 0 differ; the
i686 and narrow `bind.gen.h` byte for byte as before; the based compile 0
errors on Linux and Windows; the based link has no `CodeLookup` or
`OwnToken` name; a scratch program (not a repo file) linking `bind.cpp`
looks up every bound VA's token and an own-page token, and a miss
`Fatal`s with the VA's name. Report: the lookup's form, the table's size,
the scratch program's lines.

**WC1-p.** Goal: the native `PatchBytes` body. Owns: `src/hook/detour.cpp`.
Read: design 5.5; `detour.cpp:244-286`; `detour.h:75-95`. Done: i686 0
differ; the based compile; the based link has no `PatchBytes` name.
Report: the body's lines that differ from the word form's, and why.

**WC1-x.** Goal: the based ELF linked PIE. Owns: `cmake/linux_target.cmake`,
`CMakePresets.json`, `src/hook/exe_host_posix.cpp`. Read:
`linux_target.cmake:40-115`; the round doc stage C step 1; design 2.4.
Done: the narrow tree's flags unchanged and its objects compare equal to
the base's (`codegen_same.py --ext .o`); the based ELF's link reports no
relocation refused and, with WC1-l and WC1-p merged, no undefined name;
`readelf -h` type `DYN`. Report: the flags by target and tree; each
relocation refused and its fix.

**WC1-e.** Goal: the based `bof3x.exe` and `bof3x.dll`. Owns:
`tools/make_exe.py`, `tools/pe_read.py`, `CMakeLists.txt`. Read: WC0-d2's
section; call 4's answer. Done: the narrow 32-bit and 64-bit files' sha256
unchanged; i686 0 differ; the based DLL and exe written by the build and
`make_exe.py --verify-only` passing; `pe_read.py`'s dump of the based exe.
Report: the header dump; the sha256s.

**WC1-g.** Goal: `Game_HInstance` by call 6, and the Windows slots by
WC0-d1's rule. Owns: `src/game/platform/magic_080.cpp`,
`src/game/platform/shell.cpp`, `src/hook/exe_host.cpp`. Read: stage B doc
section 7, call 6; `exe_host.cpp:514-545, 728-760`;
`exe_host_posix.cpp:885-895`. Done: i686 0 differ; the narrow and based
x86-64 builds compile; the store holds `ImageBase()` and DirectInput gets
`GetModuleHandleW(nullptr)` in the based Windows build only. Report: the
lines, by build.

**WC1-m.** Goal: no diagnostic narrows a native address in the based
build. Owns: `src/hook/gapwatch.cpp`, `src/hook/stackwatch_win32.cpp`,
`src/game/crt_rest.cpp`. Read: design 9.2; `code_word.h:111-136`
(`CallerTag`). Done: i686 0 differ; both Windows builds compile; the two
watches started on the narrow 64-bit exe host's self-test with their lines
as before. Report: each site's based form.

**WC2-s.** Goal: the based ELF starts and passes its self-test. Owns: the
files its faults name (not WC2-r's, not WC2-ci's). Read: section 2.1; design
2.3, 8; HANDOFF "How to run things"; `route.sh` for the WSL's run method.
Done: section 5's WC2-s row, in the WSL and once on the laptop. Report:
each fault (the reporter's lines, the file, the fix's commit); the
self-test's line count against the narrow ELF's and every differing line
read.

**WC2-r.** Goal: the reporter names an own-page word's function. Owns:
`src/hook/crash.cpp`, `crash_posix.cpp`, `crash_win32.cpp`. Done: a forced
fault on the narrow ELF gives the same lines as before; on the based ELF the
window, the word and a function's name. Report: the lines before and after.

**WC2-ci.** Goal: CI builds and checks both based forms. Owns:
`.github/workflows/build.yml`, `.github/scripts/linux-build.sh`. Done: both
jobs green on a push of the branch; the narrow jobs unchanged. Report: the
jobs' steps and times; whether a start to `RefuseWindow` runs on a hosted
runner.

**WC3-r, WC3-q, WC3-m, WC4-r** are the coordinator's runs; a unit agent may
script them. Each run's scratch under `D:\bof3x-runs\<stage-c dir>` and
`~/bof3x-runs/`, its `all.sh`, `all.out`, the hash files kept. Done:
section 5's rows. Report: a table per route as stage B's (ticks, based
against narrow, each difference with its reading), the noise floor run, the
quicksave cases, `music_heard.py`'s lines, the frames-a-second figures, the
stack depths.

**WC4-s.** As WC2-s, on Windows, through the developer launcher's copy with
`--no-config --host exe`. Report: as WC2-s's, and the arena's high mark.

## 10. The split between the two machines (the owner, 2026-12-03)

The owner's answer to call 1: one draft pull request on
`wide-image/stage-c`; the laptop takes the Linux work, the desktop the
Windows work and what both systems share, in parallel. Each machine works on
unit branches and merges into `wide-image/stage-c` one unit at a time
(fetch and merge the round branch before each push; one owner per file
holds across the machines as it does across units).

| Lane | Units | Notes |
|---|---|---|
| **Desktop** | wave C0 whole (launched 2026-12-03); WC1-l, WC1-p (shared code: the Linux link needs both, so they are pushed first); WC1-e, WC1-g, WC1-m; WC4-s, WC4-r; WC2-ci's `x86_64-based` job | WC1-l and WC1-p are gated here by the i686 0 differ and the based compile on Windows and in the WSL |
| **Laptop** | WC0-p's `strace` under radv; WC1-x (the PIE link; it can start at once with the three names undefined); WC2-s; WC2-r; WC2-ci's `linux-x86_64-based` job; WC3-r, WC3-q, WC3-m | the laptop cannot run the i686 `codegen_same.py` gate (section 2.4): the desktop runs it on each laptop unit's merge |

**What the split changes.** Section 3's order had Linux first because the
fence names a missed widening there. With the lanes in parallel, a fault
class the laptop finds is sent to the desktop's lane as a message on the
pull request, and WC4-r's routes are not called done before WC2-s's
self-test has passed on the laptop.

## 11. Stage C as run (2026-12-03..04; written 2026-12-04 by stage D's unit WD0-r)

Stage C ran on two machines at once (section 10) on `wide-image/stage-c`,
draft PR #316, and merged as `main` `fc5bfdcc` on 2026-12-04 at 11:55 UTC
(`gh pr view 316 --json mergedAt,mergeCommit`). Its record was written as
the pull request's comments; this section is that record, each claim citing
the comment or the commit it rests on. The PR's body was last written at
the launch of wave C0 and does not say what ran after it.

The ten comments, in order (`gh pr view 316 --comments`), cited below as
c1..c10:

| | Machine, date | What it reports |
|---|---|---|
| c1 | laptop, 2026-12-03 | WC0-p's radv half; WC1-x pushed |
| c2 | desktop, 2026-12-03 | wave C1 whole on the round branch, its gate |
| c3 | desktop, 2026-12-03 | WC4-s: the first based Windows start, six faults |
| c4 | laptop, 2026-12-03 | the Linux gate at `08c27d37`; WC2-s, the based ELF's first start |
| c5 | desktop, 2026-12-03 | WC2-s merged; the Windows half of wave C1's gate at `08c27d37` |
| c6 | desktop, 2026-12-03 | WC4-r: the eleven faults, the ten routes, the quicksave, the frame rate |
| c7 | laptop, 2026-12-03 | WC2-ci done; WC3 starts |
| c8 | desktop, 2026-12-03 | WC4-t merged: the three small open items of WC4-s and WC4-r |
| c9 | laptop, 2026-12-03/04 | WC3-r: the Linux based routes |
| c10 | laptop, 2026-12-04 | `main` merged; WC3-r again; WC3-q; WC3-m |

### 11.1 The waves as they ran

Dates and times are the merge commits' (`git show -s --date=format:...`,
the desktop's clock, UTC-5).

- **Wave C0** (the desktop, 2026-12-03 06:56..07:23): WC0-d2 `41207d2f`,
  WC0-d1 `11e12529`, WC0-h `911a8def`, WC0-v `90cab49e`, WC0-p `98e37b4f`.
  The probes (the PR's body): R1 retired for llvmpipe, R4 and R5 retired,
  R6 confirmed with a remedy measured, R7 a hazard not live today. The radv
  half of R1 ran on the laptop (c1): every `mmap` below 4 GB was the host's
  own four `MAP_FIXED_NOREPLACE` ranges, no `MAP_32BIT`, no library mapping
  below 4 GB; "R1 under radv: nothing found". The owner's calls 1 to 4 were
  answered the same morning (`69c65c4f`, `52e3c35d`, `26864dc0`); call 5,
  the frame-rate gate, was open at launch (the PR's body).
- **Wave C1** (the desktop, 2026-12-03 07:56..09:06), merged in this order
  (c2; `git log --first-parent`): WC1-c `0509521c`, WC1-g `d55af2a9`, WC1-m
  `c63fe2f6`, WC1-p `a227da63`, WC1-f `710f2b97`, WC1-x `7b9b76ce` (the
  laptop's), WC1-e `ecb5e46d` with the preset line `a506e7dc`, WC1-l
  `344fb2d6`, WC1-k `56dbedb1`. Section 3's order (WC1-p, WC1-l, WC1-x, then
  WC1-g, WC1-m, WC1-e) did not hold, and three units were added: **WC1-f**
  (six based faults found by reading), **WC1-c** (two blind spots of the
  width census) and **WC1-k** (every census and hand verdict on the merged
  tree) (c2). Gate on the merged tip (c2): i686 `codegen_same.py` against
  `068553b6`, 1,134 objects, 0 differ; the based x86-64 Windows build linked
  for the first time. Nothing based had run.
- **WC4-s ran before wave C2**, in parallel with it, by section 10's split:
  merged 2026-12-03 09:15 (`04b169b6`); the based Windows self-test exit 0,
  10,475 lines, 0 `FATAL`, 0 `CRASH`, against the narrow 64-bit exe host's
  10,422 (c3).
- **Wave C2** (the laptop, not the WSL as section 3 said): the round tip's
  Linux gate at `08c27d37`, the first whole based link on Linux, and the
  based ELF's first start, which stopped on one fault (c4; table 11.3).
  WC2-s `849788a0`, merged by the desktop 2026-12-03 13:12 (`58c584ee`, c5).
  WC2-ci `a085adc5` (c7), merged 2026-12-04 06:07 (`e576e536`). WC2-r
  `d7c381dd`, merged 2026-12-04 06:21 (`fc1a87f1`); its merge message holds
  the only record of it: the based exe's forced fault `:own` is named
  "a function of ours, bof3x.dll+0x1388E0", `Create (sound_sdl.cpp:569)`, as
  the laptop's ELF named it.
- **The end of wave C1's gate, Windows half** (2026-12-03, at `08c27d37`,
  c5): the three builds rc 0; i686 `codegen_same.py` against `main`
  `7d9a342c` 3 differ of 1,135 (`scena_03.cpp`, `scena_sc3_fuzz.cpp`,
  `bind.cpp`, each by the `Scena03_GiveFlier` name alone); the hosted shadow
  suite rc 0, 0 mismatches; the exe host's three self-tests rc 0, 10,422
  lines each; the ten routes at 32 and 64 bits, 30 of 30 identical. The
  routes' base was PR #315's stored hashes, not a run of that day's `main`
  (c5). The Linux half (c4, c9): the narrow ELF's self-test 10,428 lines, and
  its ten routes identical to stage B's laptop references (`sb1202`).
- **Wave C4's runs**: WC4-r on the desktop at `bbaa0fa8`, 2026-12-03 (c6;
  11.4), then **WC4-t**, a unit not in section 3, merged 2026-12-03 22:15
  (`14fc4437`, c8).
- **Wave C3** (the laptop, 2026-12-03/04): WC3-r at `1ee0bf5d` (built as
  `a380bd87`), then again at `4a584461` after `main` was merged in; WC3-q and
  WC3-m at `4a584461` (c9, c10; 11.5).
- **`main` merged into the round branch** three times: PR #317 (`08c27d37`),
  PR #318 (`e5390c7c`, the laptop, c10), and two side branches at the
  owner's request (`e2d8b145` `scenario/give-flier`, c3; `6daab5c7`, Y2d's
  recipes).

### 11.2 WC4-s: the six faults of the first based Windows start (c3)

The self-test path alone ran: no window, no route (c3). Two of the six are
shared code and would have stopped the based ELF too, by reading (c3).

| # | Fault | Commit |
|---|---|---|
| 1 | the four fuzz harnesses' namespace-scope callee tables narrowed our functions at start-up (`HarnessKeyOf` in `code_word.h`) | `5bed61b5` |
| 2 | every generated named-data macro in `symbols.gen.h` cast the image word bare (3,175 macros and `BOF3_GAME`); `gen_symbols.py` now writes `BOF3_IMG_AT(Img(va))` | `066b2eec` |
| 3 | `frame_callees`' fuzz `g_sprites` not in the room | `42c462ec` |
| 4 | `field_frame`'s fuzz `g_records` not in the room | `f9c29971` |
| 5 | the keyboard format's object table: its word now names a copy in the window (Windows) | `363edea0` |
| 6 | `SaveLists` patched its switch through the narrow `PatchBytes`; now the native overload | `59a5e65f` |

Beside them, R6's remedy (`05d4e24a`): `RunOnPlacedStack` sets
`SetThreadStackGuarantee(64 KB)` on Windows x86-64, so a forced overflow on
the based exe is reported with a dump (c3). The commits are the merge
`04b169b6`'s second parent (`git log 04b169b6^1..04b169b6^2`).

### 11.3 WC2-s: the based ELF's one start fault (c4)

`FATAL: a shadow harness's key: the function ... lies neither in the window
0x200000000000.. nor in our module at 0x0`. The four fuzz harnesses' tables
call `HarnessKeyOf` (WC4-s's `5bed61b5`) before `main`, and on Linux
`image::g_ownBase` was set in `main` alone. Fixed in `849788a0`: the based
`.preinit_array` entry sets `g_ownBase` from `__ehdr_start`, and `main`
checks it against `dl_iterate_phdr`. After it: exit 0, 10,478 lines, 0
`FATAL`, 0 `CRASH`, against the narrow ELF's 10,428, every differing line an
expected kind; the `[heap]` above 4 GB (c4).

### 11.4 WC4-r: the eleven Windows faults, the routes, the quicksave (c6)

The based exe crashed on its first route; the self-test path reaches none
of these (c6). Each was symbolised against the based `bof3x.dll`, fixed, and
checked with i686 `codegen_same.py` (c6).

| # | As the log said | Cause | Commit |
|---|---|---|---|
| 1 | executing `0x7C5C4100` from `Snd_Init` | `DirectSoundThunk` read the 4-byte import slot pointer-wide | `efb6c283` |
| 2 | executing window + `0x7C5C4110` from `Game_WinMain` | `magic_080.cpp` `Tick()` widened a code word as data | `98e18231` |
| 3 | Fatal at `music.cpp:122` | `Music_CreateBuffer`'s native out-slot held a 4-byte room word | `62aab301` |
| 4 | Fatal at `render_shim.cpp:1010` `Device_SetTexture` | `d3d.cpp`'s COM call types pass pointers as 32-bit words | `23104566`, replaced by `bbaa0fa8` |
| 5 | a read in `PlayVoiceFrom` | channel and voice words cast bare | `9a3a11f2` |
| 6 | executing window + `TitleFlow_Begin`'s token | code words widened with a data helper; five battle hooks the same | `9a3a11f2`, `e37661ea` |
| 7 | a read in `Flags_Test` from `Scena14_EnterArea` | 34 bare casts of scalar 32-bit symbols | `72501dc3` |
| 8 | a write in `Gpu_LinkPrim` | `area_map.cpp` link words cast bare; by clang's AST, 19 code words and 5 data | `eeb56d71` |
| 9 | a read in `window_kinds::S` from `Window_HpGaugeTrack` | `Window_DispatchKind` handed its eight image words bare | `9ce2f3d8` |
| 10 | no crash: one page differed from the narrow hashes from the first talk on | `Field_ObjectTalk` stored a native pointer into a 4-byte word with `sizeof member`; the high half, 0 on the narrow build, hid it | `22410635` |
| 11 | a read in `Dd_CreateSurface` on every narrow quicksave the based exe loaded | fault 4's `Arg` took a native pointer for a word | `bbaa0fa8` (`WordArg` at the callers; `Arg` reverted) |

The censuses were regenerated after the fixes (`7f18024b`, `99c7ac7a`, and
in `9ce2f3d8`, `22410635`, `bbaa0fa8`) (c6).

**The routes** (the based exe of `bbaa0fa8` against the narrow 64-bit exe
host of `08c27d37`, `D:\bof3x-runs\orig6\home`, `hash5.py`'s method,
`BOF3X_MUSIC_LOG=1`): all ten identical, "no pair to list"; `music_heard.py`
passes on each; `field_menu` twice on the based exe identical, the noise
floor (c6).

**The quicksave** (`quicksave_check.py matrix`, six takes): every load
across the builds PORTABLE and equal to the end; the based exe's own takes
EXACT and equal; the narrow exe's EXACT load of its own take crashed one
tick after the restore at `s290`, `w681`, `mm3320` (c6). That crash is
stage D's F2, closed by PR #318 (11.7).

**The frame rate** (`BOF3X_FPS_LOG=1`, two routes): both builds read the
same, never fewer than 30 logic frames a second (c6).

### 11.5 WC4-t (c8)

A unit not in section 3, for the three small items WC4-s and WC4-r left:
the arena's high mark logged (`34e71f34`: 0.3 MB of 256 MB at the self-test's
end, 5.7 MB on `field_menu`); two start-up lines made true in the based build
(text only); the AST cast census as a CI step (`8792f475`,
`tools/ast_cast_census.py BUILD_DIR --check` against `analysis/ast_casts.tsv`,
in `build.yml`'s x86_64 job).

### 11.6 WC3-r, WC3-q, WC3-m: the Linux runs (c9, c10)

- **WC3-r passes** (c9): at `1ee0bf5d` (built as `a380bd87`, the same code),
  the based ELF identical to the narrow ELF of the same commit on all ten
  routes, 45,257 ticks in all, `field_menu` 1,409 to `whelpBoss` 13,163; no
  pair to list, no new fault; the noise floor `field_menu` twice on each
  build. Direct3D 11 through DXVK on the Radeon, no language (the owner's
  word), `orig6`'s settings, `BOF3X_MUSIC_LOG=1`. Again at `4a584461` (`main`
  and WC4-t merged in) against the same narrow hashes: all ten identical,
  the same tick counts (c10).
- **WC3-q passes** (c10): the same six takes, `--lang none`; every load in
  all four directions plays on equal to the end of the shorter run. The
  narrow ELF's EXACT load of its own take is equal at `s290`, `w681`,
  `mm3320`, where WC4-r's narrow exe crashed; that tree had PR #318, the
  desktop's had not. The based ELF loads its own take PORTABLE, never EXACT
  (F1). `s290` taken by the based ELF compares 448 ticks, by the narrow 479
  (F3).
- **WC3-m** (c10): `music_heard.py` passes on all 30 route runs with the
  same counts on both builds; the frame-rate gate met on both builds, 0
  seconds under 30 logic frames on two routes. The stack watch cannot run
  on the ELF (`stackwatch_posix.cpp:35`, a Fatal), so R6's measure is open
  on both machines (F4).

### 11.7 What stage C left (stage D doc 1.2's F1..F7)

| # | Finding | Rests on | State at the merge |
|---|---|---|---|
| F1 | the based ELF never loads its own quicksave EXACT: the PIE loads at a new address each run, so `dll_base` never matches and every load goes by name; the based Windows DLL is linked high at a fixed base and loads EXACT | c10 (WC3-q); c6 | open (stage D's WD0-e) |
| F2 | the narrow Windows exe's EXACT load of its own take crashed one tick after the restore at `s290`, `w681`, `mm3320` | c6 | **closed by PR #318** (`d3389fa5`, merged 2026-12-04 03:15 UTC): the take commits all four x64 task slices; its body measures the narrow exe on Windows, the three takes EXACT and equal for 448 ticks; the Linux narrow ELF equal with it (c10) |
| F3 | `s290` compares 448 ticks when the based build took it, 479 when the narrow build did; the count follows the take, the hashes agree to the shorter end; cause not read | c10; c6 (448 in all four cells) | open (WD0-x) |
| F4 | the stack watch (R6) run on neither machine; a Fatal on the ELF | c10; c6's "Not verified" | open (WD0-s) |
| F5 | Proton and Wine have never run the based exe | section 8 | open (WD0-p) |
| F6 | `exe_host_posix.cpp`'s rebase line says "a jmp to our function each" in the based build (text only) | c8 (WC4-t fixed the Windows twin) | open (WD2-o) |
| F7 | the narrow tree's ELF said `v0.1.0`, the based one `v0.1.2`: the version is fixed at configure time | c10 | not a defect |

Also left: section 3's `x86_64-based` CI job (the DLL, the based exe,
`make_exe.py --verify-only`) was not made. `build.yml`'s only based step on
Windows is WC4-t's cast census, which builds three generated-header targets
and links nothing (`.github/workflows/build.yml`, the step "The based
build's casts (no game data)").

### 11.8 The traps

- **A based self-test that passes says little.** WC4-s's self-test passed;
  the based exe then crashed on its first route, and none of WC4-r's eleven
  faults is on the self-test path (c6).
- **The width census does not see a cast whose operand is a call, a symbol
  macro or a helper's result.** `--check-based --no-bare-code` passed with
  faults 2 and 5..8 in the tree (c6). The AST census reads types and is in
  CI since WC4-t (c8); it covers the Windows units only (c8).
- **A fault the narrow build hides.** Fault 10 wrote 8 bytes into a 4-byte
  word; the high half was 0 on the narrow build. It showed only as a state-hash
  difference, found by dumping both builds at the first differing tick (c6).
- **Start-up order.** Namespace-scope tables reach `ImageBase()` before
  `main`; a base set in `main` is too late (c2 point 3; c4).
- **A merge that adds a cast or a comparison fails a census.** WC2-s's merge
  failed `width_census.py --check` (c5, `2d948afe`); the round tip `14fc4437`
  failed `reloc_census.py --check` (`addr_eq` 115 against 114, c10,
  `4a584461`); `e37661ea` added a raw data site and CI's `data_census --check`
  failed on PR #316 (`1ee0bf5d`'s message). Run the three before a push.
- **A logging switch can change the compared length.** On Windows `combat`
  and `cutsceneAndNue` compared 64 ticks fewer with `BOF3X_MUSIC_LOG=1`
  (the run's tail after the recipe ends); on Linux they did not (c6, c9).
- **A stale configure changes the version string** (F7; c10).
- **A based `Low32` that logs each miss and goes on** (a scratch build, not
  committed) found two faults in one run (c3).
- **`gh` fails outside a git checkout**, and `git merge` takes
  `--signoff`, not `-s` (`analysis/wide_image_wc4r_handoff.md`, "Traps of
  this session", not tracked).
