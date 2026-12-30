# Leaving low memory: the wide image, staged (IDEAS I53)

**Status:** DONE (stage D merged as PR #320, 2026-12-05, its end proof passed on both systems. As written on 2026-12-04: stage A merged as PR #307, 2026-12-01; stage B as PRs #312 and
#315, 2026-12-02 and 2026-12-03; stage C as PR #316, 2026-12-04; stage D runs in PR #320:
its flip and its removals are built on both systems, so every 64-bit build is the based image and the
narrow 64-bit spelling is gone ([`wide-image-stage-d.md`](wide-image-stage-d.md) 3b, 3c, 9), and its
end proof passed on both systems (2026-12-04).
Staged 2026-11-30 at `main` `0aea87ac`, branch
`probe/lowmem-macos-android`, merged as PR #305). Asked by the owner on 2026-11-30, after the
low-memory probes ([`platform-probes.md`](platform-probes.md)): "stage the
wide image work, and do that before the x87 work". Nothing in `src/` is
changed. The counts below are measured; the design in sections 2 and 4 is
proposed and has run nowhere. **The owner answered the six calls on
2026-11-30 (section 6): the based image is the round; every 64-bit build
becomes based once stage C passes; Android takes the based image; no Rosetta
build, the Mac build is ARM64; stage A is held for the owner's word.**

**Stage A: done but for the owner's review (2026-11-30, branch
`wide-image/round`).** Its three documents:
[`based-image-census.md`](based-image-census.md) (WA1, the census),
[`based-image-code-words.md`](based-image-code-words.md) (WA3, the code words
and the window probe, which passed in CI on every form:
[`platform-probes.md`](platform-probes.md) 6) and
[`based-image-design.md`](based-image-design.md) (WA2, the design; two items
in its section 10 are the owner's). Section 1's counts below are corrected
from WA1's census; stage B's sizes are the design's section 11. Stage B
waits for the owner's review.

## 0. Why now

The 64-bit builds keep the image narrow: the game's words are 32 bits, so
everything a word can point at must lie below 4 GB
([`x64-build-round.md`](x64-build-round.md) section 1). The probes of
2026-11-30 say where that holds:

| System | The narrow image |
|---|---|
| Windows, Linux x86-64 | holds (built, released) |
| macOS x86-64, Intel and under Rosetta | holds when the link is not PIE, with two linker options Apple calls deprecated |
| Android app, x86-64 emulator | holds with thunks; a phone is not asked |
| **macOS ARM64** | **cannot hold: the kernel refuses any `__PAGEZERO` below 4 GB** |

So one target, the native Apple silicon build (I73), cannot be reached by the
narrow image at all, and a second (I75, a phone) reaches it only where a
vendor's process leaves the low ranges free. I53 was written as the answer:
"no low-memory requirement".

## 1. What the requirement is, measured

Counted with `python tools/width_census.py --counts` and `grep` over `src/`
(2,391 source files), live files only (the 250 fuzz files are 32-bit for
ever):

| What | Count | Where the width lives |
|---|---|---|
| `Img(va)` places | 16,082 | a 32-bit word on every host (`src/common/image_base.h`): unchanged by either road below |
| a native address narrowed into a word | 735 `Low32(p)` in 472 files (745 was a `grep` that counted comments and the two definitions: WA1), 2 `LowBlock` calls | **one helper**: a `Fatal` at or above 4 GB |
| a word widened into a native address | **1,046 sites in 490 files** | **no one helper**: `reinterpret_cast<T*>(static_cast<std::uintptr_t>(w))` spelled at each, and in small helpers per file |
| of them: a word read from memory / a parameter / `Img()` / a code place / other | 364 / 362 / 94 / 30 / 196 | |
| the generated pointer-typed members | 111, through `Slot32<T>` | one generated type |
| what the narrowed address is (the helper's callers) | the image 829, a record handed out of the image 537, **an object of ours 67 + 3**, **a function of ours 40 + 1**, the draw pool 15, a system object 5 + 2, our C run time 2, the heap 1, unread 43 + 3 | WA1: these leave out the 355 direct `Low32` calls; with them **255 narrowings were read by hand**, not 87 |
| `std::uintptr_t` spelled | 1,337 in 527 files | a reading each: some hold a native address, some a word |
| `%p` and `%08X` of a place in a message | 537 (528 before PR 302) | 394 print a word, 120 a pointer, 23 narrow |
| x86-64 `asm` blocks | 23 (10 to the Win64 rule) | the task switch loads the stack pointer from a 32-bit word |
| record offset sites, for the full widening | 9,059 record sites and 27,427 raw sites (`data_census.py`, as I53 has them; not counted again today) | |

Two things in that table carry the design:

1. **The image itself never asks for low memory.** A word is a name. It
   becomes an address at 1,046 + 111 places and an address becomes a word at
   749. Between those the game computes on words.
2. **Narrowing has one door and widening has none.** The 64-bit round gave
   every narrowing one spelling so it could be trapped. Widening stayed a bare
   cast because zero-extension was always right.

## 2. The three roads

| | (R) Stay narrow | **(B) The based image** (recommended) | (W) The wide image, as I53 has it |
|---|---|---|---|
| The image's words | 32-bit, as today | 32-bit, as today, **the same values** | every pointer slot 64-bit; every record's layout re-derived |
| A word becomes an address by | zero-extension | **`base + word`**: one 64-bit value added at the widening sites | nothing: the slot holds the address |
| An address becomes a word by | `Low32`: the cast, checked | `Low32`: `address - base`, checked against the 4 GB window | nothing |
| What must lie where | everything below 4 GB | everything the game can see inside one 4 GB window, **placed anywhere** | anywhere |
| Sites changed | 0 | the 1,046 widenings to one helper, `Low32`'s body, `Slot32`, the 70 objects of ours, the 41 code words, the task switch, the start-up | those, 9,059 + 27,427 offset sites, every record struct, every generated offset |
| Saves, quicksave, cache, data files | as today | **as today** | every format versioned and translated; the quicksave's span redesigned |
| The state hash against the 64-bit references | - | **compares byte for byte**: the words are the same words | a new normalisation, new references, no comparison across widths |
| The 32-bit build's machine code | - | unchanged (the helper is the cast there: `codegen_same.py`) | changed everywhere |
| Reaches ARM64 macOS | **no** | yes | yes |
| Depends on a phone's free low ranges | yes | no | no |
| Gives records with real pointers (I44's readability) | no | no | yes |
| The 4 GB cap on what the game holds | stays | stays | goes |

**(B) is what the Mac needs and (W) is what I53 describes; they are not the
same work.** I53 lists two gains: no low-memory requirement, and native
pointers in the records. The probes ask only for the first. (B) gives it for
about 2,000 sites behind helpers and keeps every proof the project has. (W)
gives both for some 36,000 more sites and gives up the comparison against the
references "at the moment the code is most likely to break" (I53's own words).

**Recommended: (B) now, as this round. (W) stays I53, unchanged, and starts
from (B) with the proof in hand** - as the 64-bit round said of the narrow
image. **The owner's call, 2026-11-30: (B)**, after asking what real pointers
in the records would give over it (readable fields, which a typed based slot
like `Slot32<T>` gives most of; no 4 GB cap; no window for our own objects -
against every format translated and the references lost).

What (B) costs at run time: one addition where a word is dereferenced. Not
measured. The draw step is under 2.2 ms of a 33.3 ms frame today
(PR 302's numbers), so the room is large; stage C measures it.

## 3. The method: one source, a third build, the references the oracle

As the 64-bit round's ([`x64-build-round.md`](x64-build-round.md) section 2):

- **The rewrite is done in the builds that exist.** `Wide<T>(word)` on the
  32-bit build is the cast, a macro as `Low32` is, so every batch is gated by
  `tools/codegen_same.py`: 0 differ. On the narrow 64-bit builds it is the
  zero-extension, and the ten routes' state hashes do not move.
- **The based build is a build option, not a run-time switch**: a preset
  beside `x86_64` and `linux-x86_64` in which `Wide` adds the base and `Low32`
  subtracts it. The player's build and the narrow builds keep their code.
- **The based build is proved on x86-64 first**, on Linux and then Windows,
  with a base well above 4 GB and nothing of the game's below it. A widening
  the rewrite missed then reads an unmapped address and stops by name. Its ten
  routes are held to the 64-bit references, byte for byte; a quicksave of the
  narrow build loads in it and the reverse (format 2).
- **No ARM64 code is in this round.** The based build on x86-64 is the whole
  proof. ARM64 then needs what I75 lists (the x87 blocks, the task switch, the
  flags), with the memory question already answered.

## 4. The stages

Unit names are W for this round; the 64-bit round's were X.

### Stage A: census, design, probe (three groups, in parallel, no `src/game` change)

| Group | What | Files | Gate |
|---|---|---|---|
| **WA1** the census | `width_census.py` given the based view: every live widening and narrowing classed by what lies on the other side (the image, the window's heap, an object of ours, a code word, a system object). The 70 objects of ours, the 7 system objects, the 2 run-time ones and the 46 unread rows each read by hand and listed with a verdict. The 1,337 `uintptr_t` spellings sorted into address and word. `--check` so a new bare widening fails CI after stage B | `tools/width_census.py`, `analysis/` | the counts of section 1 reproduced; every unread row read |
| **WA2** the design | The window: where the base is, what is reserved and in which order (the image at its word `0x400000`, the stacks at theirs, the arena, the draw pool below word 16 MB for the packets' 24-bit links), what the rest of the 4 GB is (no access, so a stray word stops). `Wide`, `Low32`, `Slot32`, `ImageBase` by build. The task switch (`sp = base + word`). The quicksave's header and the crash reporter's lines (they speak VAs and words; what changes, if anything). The objects of ours: moved into the window, or a handle | `docs/based-image-design.md` | each claim cites a line or a probe |
| **WA3** code words and the probe | A code word under (B): our functions lie outside the window, so a word cannot be an address to jump to. The lookup that `Code()` and `CodePlace()` become, and every call shape that goes through a word (`fnptr_census.py`, the four harnesses' `*_AT` and `*_WORD`, the 26 code-table members). This is I75's "one design item" and is designed once, here. With it `tools/platform_probe/`: a window probe - 4 GB reserved anywhere, the image's and the stacks' words mapped inside, written and read - on the macOS ARM64 runner, in the Android app and on Linux | the design doc's section; `tools/platform_probe/window_probe.cpp`; the `Probes` workflow | the probe passes on ARM64 macOS, where the low-memory probe cannot |

### Stage B: the rewrites, in the builds that exist (after stage A merges)

| Group | What | Size | Gate |
|---|---|---|---|
| **WB1** `Wide` | The helper in `image_base.h`; the 1,046 widenings rewritten to it, by directory, in waves as the 64-bit round's B2 was. The per-file helpers (`Widen`, `FrameOf`, ...) keep their names and call it | 490 files | `codegen_same.py` 0 differ on i686; the x86-64 and Linux builds compile; the hosted shadow suite |
| **WB2** the generated slots | `Slot32<T>`'s two conversions through `Wide` and `Low32`; `gen_symbols.py` | 1 header, the generator | the same; `sizeof(GameData)` asserts hold |
| **WB3** our objects | Each of the 70 objects of ours that a word holds, by WA1's verdict: allocated in the window at start, or reached by a handle | about 20 files | the same; each site named in the design |
| **WB4** code words | The lookup behind `Code()`, `CodePlace()` and the call spellings, chosen by the build; the narrow builds keep their rows | `src/hook/bind.cpp`, the harnesses | the same; `fnptr_census.py --check` |
| **WB5** the start-up and the switch | The reservations in the written order inside the window (`src/os/posix`, then `src/os/win32`), the arena, the draw pool, the task switch and the other x86-64 `asm` blocks that load a word, the quicksave's and the crash reporter's lines | `src/os`, `task_switch_x86_64.h`, `crt_rest.cpp`, `sound_ours.cpp` | the narrow builds' ten routes identical to the references (nothing moved) |

WB1 is the wide, shallow group and can run beside the others; WB3 and WB4
want WA1 and WA3 merged; WB5 is last.

**Staged in units, waves and gates (2026-12-01):**
[`wide-image-stage-b.md`](wide-image-stage-b.md).

**The sizes after stage A** ([`based-image-design.md`](based-image-design.md)
11): the census splits the 1,046 widenings by what lies behind the word.
**WB1 takes 549 in 236 files** (the image and data words); **WB4 takes 495
in 340 files** (the code words: WA3's 472 function-type casts plus 23
`void*` task entries, harness macros and a `WNDPROC`), so WB4 is the larger
in files and the two share many: run them by directory in step. 2 stay
casts. **WB3 grows by a wave**: the `PatchBytes` overload's 97 sites in 67
files, besides the objects in about 30 files and the state hash's sections
of ours (design 5.6).

### Stage C: the first based run (one agent, then the coordinator's runs)

1. The preset `linux-x86_64-based`: the same source, `Wide` and `Low32` with
   the base, the program linked PIE and high so that nothing of ours lies
   below 4 GB.
2. The self-test, then one route, then **the ten state-hash routes against the
   64-bit references: identical**, under the 179 ranges as they stand.
3. A quicksave written by the narrow Linux build loaded in the based build,
   and the reverse, playing on to the same hashes.
4. `music_heard.py`, the hosted suite, the frame times against the narrow
   build's.
5. The same on Windows x86-64 (the developer's build), where the low 4 GB
   cannot be emptied: the hashes are the proof there, not the faults.

**Staged in units, waves and gates (2026-12-02):**
[`wide-image-stage-c.md`](wide-image-stage-c.md).

### Stage D: every 64-bit build based, audit and docs

By the owner's call 2 the based image becomes the one memory model of the
64-bit builds once stage C passes: the `x86_64` and `linux-x86_64` presets
build based, the Linux release with them, and the narrow 64-bit spelling
(the fixed low link, the low arena's placement, the `rel32` bind rows on
x86-64) is retired in the same stage, each removal held to the ten routes.
The 32-bit player's build is not a 64-bit build and does not change. The
narrow builds' last hashes are the references the based builds were proved
against; no new references are made.

The census's `--check` in CI; `SCAFFOLDING.md` and `x64-build-design.md`
amended; STATUS, HANDOFF, I53, I73 and I75 brought to what was built. No
ledger entry is expected: a based build computes what the narrow build
computes, and a player sees no difference. If stage C finds one, it is a
defect or an entry, by the ledger's rule.

**Staged in units, waves and gates (2026-12-04):**
[`wide-image-stage-d.md`](wide-image-stage-d.md). Waves D0 to D2 ran the
same day on both systems (that doc's 3b, 3c and 9): the `x86_64` and
`linux-x86_64` presets build based, the `-based` presets are gone, and every
narrow-64-only row of `analysis/narrow64_retire.tsv` is removed; the i686
objects are unchanged throughout (`codegen_same.py` 0 differ). Wave D3: the
docs are done and the end proof passed on both systems (that doc's 3d,
3e, 9.7).

## 5. What follows this round, and what does not

- **The x87 rewrite** (I75 step 1) is next after it, by the owner's order of
  2026-11-30. Nothing in this round waits for it and it waits for nothing
  here: it could run beside stage B if the order is ever relaxed.
- **ARM64 Linux on the Pi** (I75 step 2) then takes the based build or the
  narrow one; the Pi's kernel allows both.
- **macOS**: the build is native ARM64 and nothing else (the owner's call 4):
  no x86-64 Mac build under Rosetta is made. It needs this round, the x87
  rewrite, the renderer's stage S5 and a person with a Mac.
- **Android** takes the based image (call 3), so it does not depend on what a
  phone's process leaves free below 4 GB, and the probe's thunks are not built
  on. The probe's app on a phone is still worth a run as a record.
- **Not in this round:** any ARM64 code; the full widening (W); the renderer;
  an Android app; a macOS target in the build.

## 6. The owner's calls, answered 2026-11-30

1. **Is the based image the work asked for?** **Yes: the based image is this
   round.** I53's full widening stays as written, for a later day, and starts
   from the based build. (The other answer was (W) now, with the state-hash
   comparison given up from the start.)
2. **Which builds become based?** **Every 64-bit build, once stage C passes.**
   One memory model; the released Linux build moves with it (stage D). The
   recommendation had been only the builds that must.
3. **Android: thunks in low memory, or the based image?** **The based image,
   now**, without waiting for a phone. The recommendation had been to decide
   after one.
4. **A Mac build under Rosetta before the ARM64 one?** **No: ARM64 only.**
5. **The order.** This round, then the x87 rewrite (the owner, the same day).
   PR 302 (the renderer, S3) is not touched by either.
6. **Launch.** **Held.** Stage A's three groups touch no game source and start
   on the owner's word in a later session; stage B waits for A's merge.

## 7. Not verified, and the measurements missing

- **Nothing here has been built.** That `Wide` as a macro leaves the 32-bit
  code byte for byte is expected from `Low32`'s history, not measured.
- **The census sees two spellings of a widening.** Answered by WA1: a search
  found three more (`uptr_var` 20, `intptr` 3, `int_literal` 3) and 5,081
  uses of 88 one-line helpers; 8 widenings are not addresses
  ([`based-image-census.md`](based-image-census.md) 2). A spelling hidden in
  a template or an `asm` block would still be missed.
- **The cost of the addition** is not measured. The probe's code-word lookup
  cost 2.2 to 2.6 ns against 2.2 ns on Linux, 2.96 against 2.67 ns on ARM64
  macOS: one row, a hot table, not the game.
- **Whether every object of ours can move into the window**: answered by
  WA1's reading (87 move, 22 handle, ten of the moves statics) and decided
  by WA2 (a block each in a room of ours,
  [`based-image-design.md`](based-image-design.md) 5). Not built.
- **The window on ARM64 macOS**: answered. WA3's probe passed there and on
  every other form in CI, the window at `0x200000000000` each time
  ([`platform-probes.md`](platform-probes.md) 6). The Windows form
  (`window_probe_win.cpp`) ran on the desktop on 2026-12-01 (Windows 11
  build 26300, x86-64): every counted line passes, the window at
  `0x200000000000`, and the main thread on the window stack with the
  thread block's limits set, the unwinder accepting its frames
  ([`platform-probes.md`](platform-probes.md) 6.1).
- **The 9,059 and 27,427** are I53's figures from 2026-11-01, not counted
  again.
- **How long each stage takes.** A guess, not an estimate: stage A is a day's
  round, WB1 is the size of the 64-bit round's B2, stage C is one or two days
  of runs.
