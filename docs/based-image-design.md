# The based image: the design (WA2)

**Status:** PROPOSED (2026-11-30, the wide-image round's stage A, group WA2,
on `wide-image/round` after WA1 and WA3 merged). A design, run nowhere in
the game: nothing under `src/` is changed and no game was built or run.
What has run is the window probe (`tools/platform_probe/window_probe.cpp`,
section 1). Road (B) of [`wide-image-round.md`](wide-image-round.md), the
owner's call of 2026-11-30. The inputs are WA1's census
([`based-image-census.md`](based-image-census.md), `analysis/based_*.tsv`)
and WA3's code words ([`based-image-code-words.md`](based-image-code-words.md),
[`platform-probes.md`](platform-probes.md) 6). Section 10 lists the twelve
open items with a decision or a recommendation each; two are the owner's.

## 0. The design in one paragraph

The game's words stay 32-bit and keep their values. One 4 GB window is
reserved at start, no access, **on a 4 GB boundary**, anywhere the system
gives it. A word becomes an address by `base + word` (`Wide`), an address
becomes a word by `address - base`, checked (`Low32`). Inside the window, at
the words the narrow build uses today, the start-up opens the image (its
word `0x400000`), the main stack (`0x60000..0x160000`), the arena
(`0x80000000`) and one new range, **the room of ours** (`0x01000000`), where
the objects of ours that a word holds are placed. The code tokens
(`0x7C400000..0x7C5D0000`) stay closed, as WA3 designed. Everything else in
the window has no access, so a stray word faults and the crash reporter
names the word. On the 32-bit build every helper is the cast it replaces
(`tools/codegen_same.py`, 0 differ, gates each batch); on the narrow 64-bit
builds it is today's zero-extension. With `base = 0` every based formula is
the narrow one, which is why the based build can be held to the narrow
build's references byte for byte, and why stage D is mostly deletion.

## 1. What has run, and what has not

| | Run | Where |
|---|---|---|
| A 4 GB window reserved on a 4 GB boundary; image, stack, pool links, arena, code-token lookup inside; 9 stray words fault | **yes** | `window_probe.cpp`, the `Probes` workflow run 46565946601: macOS ARM64 and x86-64 (and Rosetta), Linux x86-64 and ARM64, Android API 35 at 4 KB and 16 KB pages; the window landed at `0x200000000000` each time ([`platform-probes.md`](platform-probes.md) 6) |
| `address - base` equals the address's low 32 bits | **yes**, checked by the probe | `window_probe.cpp:187` |
| The stack pointer set to `base + word`, a call made there | **yes** (x86-64 and ARM64) | the probe's stack case, [`based-image-code-words.md`](based-image-code-words.md) 7 |
| A window on Windows, the same cases inside it | **yes** (2026-12-01, the desktop, Windows 11 build 26300, x86-64) | `window_probe_win.cpp`: `VirtualAlloc2` with a 4 GB alignment landed at `0x200000000000`; 15 counted lines pass, four runs ([`platform-probes.md`](platform-probes.md) 6.1) |
| The main thread on a window stack on Windows, the unwinder accepting its frames | **yes**, in the probe, with `StackBase`, `StackLimit`, `DeallocationStack` set; **refused** without them | the same probe (2.3); `RunOnPlacedStack` for Windows under `src/` is not written |
| Anything in this document under `src/` | **no** | nothing built |
| The cost of `base + word` in the game | **no** | stage C measures it |

## 2. The window

### 2.1 Where the base is

- **4 GB, reserved with no access, on a 4 GB boundary.** The probe reserves
  8 GB at a hint and keeps the 4 GB inside it that starts on a boundary
  (`window_probe.cpp:150-159`); the hints are tried high first: 32 TB,
  256 GB, 4 GB, none (`window_probe.cpp:165`). Every form in the CI table
  took the first hint ([`platform-probes.md`](platform-probes.md) 6).
- **Why the boundary matters.** With `base % 4 GB == 0`, a window address's
  word is its low 32 bits (`window_probe.cpp:187`). So the narrowing is the
  truncation plus one compare of the high half, the task switch's 32-bit
  `movl %esp` store stays exactly as it is (section 6), and `Low32` costs
  what it costs today.
- **One variable, `image::g_window`** (a `std::uintptr_t`), set once by the
  start-up before any initialiser of ours runs, never changed. A second
  `image::g_imageAt = g_window + ImageBase() - 0x400000` serves the `asm`
  blocks (section 6).
- **Windows** (run 2026-12-01 on the desktop, Windows 11 build 26300;
  [`platform-probes.md`](platform-probes.md) 6.1): `VirtualAlloc2` with
  `MEM_ADDRESS_REQUIREMENTS`, alignment 4 GB and lowest address 32 TB,
  **landed at exactly `0x200000000000`** in each of four runs, as on POSIX.
  Without the 32 TB hint (or with 256 GB or 4 GB) it landed on a boundary
  between 1.5 and 2.5 TB, a different one each run. The fallback, where
  `VirtualAlloc2` is missing, is the probe's method (reserve 8 GB, release,
  reserve the aligned 4 GB inside, retry); it took the first try in every run.
  Windows cannot trim a reservation as `munmap` does, hence the release. A
  third method also works: an 8 GB placeholder split at both boundaries and
  its middle replaced by a reservation. It has no race, but it needs
  `VirtualAlloc2` as well, so it is no fallback for the first. **The
  4 GB reservation costs no commit charge** (measured: `PrivateUsage`
  unchanged). Each of the 9 unmapped words raised an access violation whose
  record names `base + word`.

### 2.2 The layout, in words

| Words | What | Access | Evidence |
|---|---|---|---|
| `0x00000000..0x0005C000` | nothing: null, small integers, the handles of section 5.4 | none | a word below `0x10000` faults today (`mmap_min_addr` 65536, the probe's Linux run) |
| `0x0005C000..0x00060000` | the stack's guard: 16 KB, so it is a whole page on 16 KB systems | none | today one 4 KB page at `0x5F000` (`exe_host_posix.cpp:95, 174`); `0x5F000` is not 16 KB-aligned |
| `0x00060000..0x00160000` | the main thread's stack; the four task slices (`4 x 0x8000`) under its arrival `rsp` | RW | `exe_host_posix.cpp:95`; `task_switch_x86_64.h:51, 160-175`; the probe's stack |
| `0x00160000..0x00400000` | nothing | none | |
| `0x00400000..0x00404000` | the image's header page: **no access** in the based build (2.5) | none | today read-only (`exe_host_posix.cpp:151-160`) |
| `0x00401000..0x005C4000` | `.stub`, the trap for an unbound code VA | none | `exe_layout.h` `kStubVa`, `kStubSize` |
| `0x005C4000..0x0093F000` | `.game`: `.rdata`, `.data`, `.bss` | RW | `exe_layout.h` `kGameVa`, `kGameSize`; `exe_host_posix.cpp:164` |
| `0x0093F000..0x00987000` | `.pool`, the draw items, **below 16 MB for the packets' 24-bit links** | RW | `exe_layout.h` `kPoolVa`, `kPoolSize`; the probe walked 64 packets from `0x93F000` |
| `0x00987000..0x01000000` | the rest of the 24-bit reach, kept free | none | |
| `0x01000000..0x02000000` | **the room of ours** (section 5.1): 16 MB, committed as blocks are taken | RW where taken | new |
| `0x02000000..0x7C400000` | nothing | none | |
| `0x7C400000..0x7C5D0000` | the code tokens: bound VAs' tokens and the own page (WA3) | none | [`based-image-code-words.md`](based-image-code-words.md) 2.1 |
| `0x7C5D0000..0x80000000` | nothing | none | |
| `0x80000000..0x90000000` | the arena: the game heap and the window heap (5.3), 256 MB, committed as it fills | RW where committed | `crt_rest.cpp:369` `kArenaBytes`; floor `heap_arena.cpp:86`, `os/heap.h:59`; the probe's arena |
| `0x90000000..0x100000000` | nothing | none | |

Each range is a constant in one table (`exe_layout.h`'s style: one line per
constant), with `static_assert`s that no two ranges overlap and that none
touches `0x7C400000..0x7C5D0000`. A developer's moved image
(`BOF3X_IMAGEBASE`) keeps today's rule: a 64 KB-aligned base whose span ends
below 16 MB (`exe_host_posix.cpp:128`), so it cannot reach the room of ours.
A base that would overlap the stack is refused as today (row 3's
`RefuseRange`).

The narrow ELF's statics lie at its link base, `0x10000000`
(`exe_host_posix.cpp:11`), above 16 MB, and the ten routes pass there. So
no object of ours needs the 24-bit reach, and the room of ours may lie above
it.

### 2.3 The order at start-up

A window is born with no access, so nothing else can land in it. The order
inside it is not a race; what matters is that the window exists before the
first `Wide`.

1. **The window** (2.1). POSIX: in the `.preinit_array` entry, before every
   initialiser, as the image is mapped today (`exe_host_posix.cpp:138-180`).
   Windows: in `bof3x.dll`'s first initialiser (`.CRT$XCB`, ahead of the
   `.CRT$XCU` constructors), since the DLL's start-up runs the
   namespace-scope tables before `DllMain` (`exe_host_steps.h` step 1).
2. **`SetImageBase`** with the image's word base (3.3), and `g_window`,
   `g_imageAt`.
3. **The image**: `.game` and `.pool` committed RW, the pool's stamp
   written (`exe_host_posix.cpp:164-167`). `.stub` and the header page are
   left as they were born. At a moved base the linked span needs no fence:
   it is already closed (today's row 2, `exe_host_posix.cpp:172`, goes).
4. **The stack** and its guard: the stack committed RW, the guard left
   closed.
5. **The room of ours**: nothing to do until the first block is taken (5.1).
6. **The code tokens**: nothing to do; `BindSlots` fills WA3's `g_own` table
   in place of the import thunks.
7. **The arena**: `LowArena::OpenAt(g_window + 0x80000000, kArenaBytes)` at
   the first `Crt_malloc`, as `Open` is lazy today (`crt_rest.cpp:400-401`).
   `OpenAt`'s "below 4 GB" test becomes "inside the window".

Then `main` runs the engine on the placed stack, as today
(`exe_host_posix.cpp:825` `RunOnPlacedStack`). **Windows needs a
`RunOnPlacedStack` of its own** (not written under `src/`; WB5's): today the
PE header's stack is the main stack (`exe_layout.h` `kStackReserve`). A
switch onto a window stack on Windows must also set the thread block's
`StackBase`, `StackLimit` and `DeallocationStack` (`TEB + 0x1478` on x64),
as a fiber switch does, and restore them after. **Tried in the probe
(2026-12-01, [`platform-probes.md`](platform-probes.md) 6.1):** with the
three fields set to the window stack (`base + 0x160000`, `base + 0x60000`,
`base + 0x5C000`), a C++ exception thrown 4 frames deep was caught there,
and an access violation 4 frames deep reached a frame-based handler there,
which unwound to its frame by `RtlUnwindEx`. **Without the fields, each
case ended its process unhandled** (`0x20474343`, the throw's code;
`0xC0000005`), so the design's "or the unwinder refuses the frames" is
measured, not assumed. `GetCurrentThreadStackLimits` on the window stack
reports the window stack once the fields are set.

**The window stack is committed whole** (decided here): 1 MB of commit
charge, as POSIX maps it whole today, and nothing depends on the kernel's
stack growth. The probe also showed the other form works: with the fields
set, 64 KB committed and a `PAGE_GUARD` page under it, the system grew the
stack down as it grows a thread's stack and moved `StackLimit`. Without the
fields, the guard page raised `STATUS_GUARD_PAGE_VIOLATION` and the process
ended. So guard-page growth is there if the commit charge ever matters, but
only with the fields set. The toolchain's stack probe (`___chkstk_ms`)
touches each page and reads no thread-block field, so either form serves it.

### 2.4 What the rest of the window and the process are

- **The rest of the window has no access.** A word nothing opened faults,
  and the probe saw each of 9 such words fault with the signal naming it
  (`SIGSEGV` on Linux, `SIGBUS` on ARM64 macOS).
- **Below 4 GB, outside the window.** A widening the rewrite missed reads
  `word` itself, not `base + word`. Where the low 4 GB is empty, that faults.
  - macOS ARM64: the kernel's 4 GB `__PAGEZERO` gives that for nothing
    ([`platform-probes.md`](platform-probes.md) 3).
  - Linux: **recommended for the based Linux build: reserve
    `[0x10000, 4 GB)` with no access in the `.preinit_array` entry**, the
    "low fence". Then stage C's "a missed widening stops by name"
    (`wide-image-round.md` 3) holds whatever the C library does later. Not
    run.
  - Windows and Android: the low 4 GB holds the system's own ranges
    ([`x64-build-design.md`](x64-build-design.md) 1.3, 2;
    [`platform-probes.md`](platform-probes.md) 4). There the state hash is the
    proof, not the faults (`wide-image-round.md` stage C step 5). Measured
    on Windows in the probe's process (2026-12-01, a high-entropy ASLR
    build): only two pages of the system's lie below 4 GB, at `0x7FFE0000`
    and `0x7FFEE000`; no module, heap or stack does. A process with the
    game's drivers loaded is not measured, and the system may place more
    there, so the state hash stays the proof.

### 2.5 The header page on 16 KB pages (item 10)

On 16 KB pages, `.stub`'s first `0x3000` bytes share the header's page, so a
data read of a trap word `0x401000..0x403FFF` does not fault (the probe on
ARM64 macOS and Android `ps16k`). **Decision: the based build leaves the
header page closed.** Its one reader is `bind.cpp:186-195` `Mode()`, which
reads the header's stamp to tell the exe host from the hosted build; the
based build is the exe host by construction, so `Mode()` is the constant 2
there and needs no memory. The trap is then whole on every page size. If
stage C finds a second reader, the fallback is to accept the 12 KB gap:
calls are stopped by `CodeTarget` before any memory is read (WA3 2.2).

## 3. The helpers, by build

| Helper | 32-bit (hosted and `bof3x.exe`) | narrow 64-bit (`x86_64`, `linux-x86_64`) | based (`BOF3X_BASED`) |
|---|---|---|---|
| `ImageBase()` | the PEB read (`image_base.h:75-81`) | Windows: the PEB read, narrowed (`:82-87`); POSIX: `g_runBase` (`:109-113`) | **`g_runBase` on every system**: the image's word base, `0x400000` or `BOF3X_IMAGEBASE` (3.3) |
| `Img(va)`, `VaOf(place)` | word arithmetic (`:119, 125`) | the same | the same: a word in, a word out |
| **`Wide(T, w)`** (new) | `reinterpret_cast<T>(static_cast<std::uintptr_t>(w))`, a macro: today's exact tokens | the same | `w ? reinterpret_cast<T>(g_window + w) : nullptr`; refuses a function type at compile time (3.1) |
| `Low32(p)` | the cast, a macro (`:169`) | Fatal at or above 4 GB (`:157-167`) | `p` null gives 0; else Fatal unless `p >> 32 == g_window >> 32`; then the low 32 bits (3.2) |
| `LowBlock(p, n)` | identity (`:197`) | Fatal above 4 GB (`:189-195`) | Fatal outside the window |
| `Slot32<T>` | the pointer itself (`slot32.h:64-66`) | a word; `Native()` zero-extends (`slot32.h:61-62`); `operator=` is `Low32` (`:86-91`) | `Native()` is `Wide(T*, v)`; `operator=` is `Low32` |
| `CodeSlot32<T>`, `CodeTarget`, `CodeFn`, `OwnCode` (WA3) | the casts; `CodeSlot32` is `Slot32` | the same | the lookup and the own page (section 4) |
| `BOF3_VALUE_IN_POINTER(expr)` (new) | `(expr)` | `(expr)` | `(expr)`: a marker the census reads (section 9) |
| `image::g_window` | - | - | the window's native base |

### 3.1 `Wide` and null

**A null word widens to a null pointer.** The game's null tests run after
the widening in many places: `Slot32`'s `operator T*` feeds `if (slot)`, and
a per-file `Mem(w)` result is tested against `nullptr`. If `Wide(0)` were
`base`, every such test would pass on a null word. So the based `Wide` is a
test and a conditional move, then the add. The cost is not measured; stage
C measures it. On ARM64 the add is one instruction (`add x0, xb, w1, uxtw`).

A word below `0x10000` that is not 0 (a small integer read as an address)
widens to `base + w`, inside the closed first range: it faults, as a low
address faults today.

`Wide` refuses `T` a function pointer (`static_assert` on
`std::is_function_v<std::remove_pointer_t<T>>`): `base + token` is the
token range, closed, so a code word must go through `CodeFn` (WA3 shape 3).

**Spelling on the 32-bit build: a function-like macro**, `Wide(T, w)`, as
`Low32` is a macro there (`image_base.h:141-149`: an always-inline function
moved i686 blocks). The same holds for `CodeFn(T, w)` and `CodeTarget(w)`:
WA3 wrote `CodeFn<Fn>(w)`, and left open whether a template keeps 0 differ
(its section 9). The macro form is chosen because `Low32` proved it. On the
64-bit builds the macro calls a template.

### 3.2 `Low32`

The based body:

```
if (!p) return 0;
const auto v = reinterpret_cast<std::uintptr_t>(p);
if ((v >> 32) != (image::g_window >> 32)) Fatal("%s:%u %s: %p lies outside the window 0x%llX..", ...);
return static_cast<std::uint32_t>(v);
```

It keeps the narrow `Low32`'s two-spelling rule and caller names
(`image_base.h:141-167`). The message names the window.

### 3.3 `ImageBase()` on Windows (item 2)

**Decision: in the based build `ImageBase()` is the image's word base on
every system, read from `image::g_runBase` as POSIX reads it today**
(`image_base.h:93-113`). It is `0x400000`, or a developer's
`BOF3X_IMAGEBASE`, set by the start-up when it maps the image (2.3 step 2).
The PEB read (`image_base.h:82-87`) and `DetectHost`'s `Low32(base)`
(`host_win32.cpp:24`) are not compiled in the based build.

- **The executable is not the image.** The based `bof3x.exe` is a PE32+
  without `.stub`, `.game` and `.pool`, `DYNAMIC_BASE` allowed: option (b)
  of [`x64-build-design.md`](x64-build-design.md) 1.4 ("the three big
  sections dropped, a new loader"). The start-up maps the image into the
  window, as the ELF's start-up maps it today. Option (b) lost in the narrow
  round because it put the rest of the process above 4 GB; under (B) that
  costs nothing.
- **`GetModuleHandle(nullptr)`** is the executable's base, unrelated to the
  image. `DetectHost` reads the identity (the stamp) from the executable's
  header and logs the base with `%p`. The engine's own base for messages is
  `image::g_ownBase` (`image_base.h:102`), already a native value.
- **`BOF3X_IMAGEBASE` stays.** It keeps the relocatable-image proof that a
  VA was not used as a place. It costs nothing in the based build, since
  `ImageBase()` is a variable there already.
- **The hosted build** (`bof3x.dll` in `BOF3.exe`) is 32-bit and never based.

## 4. Code words (WA3, summarised)

The full design is [`based-image-code-words.md`](based-image-code-words.md).
In short:

- **A code word keeps its value**: `(0x7C << 24) | VA` for a bound VA, the
  trap `Img(va)` for an unbound one. The state hash reads tokens by value, so
  it compares across the builds.
- **The memory behind a token goes.** The based build writes no `jmp rel32`
  rows and no import thunks. The token range is closed, so a token read as
  data faults (2.2).
- **A call through a word** is `CodeFn(T, w)` -> `CodeTarget(w)`: a generated
  bucket table over Capcom's code range (10,088 bound VAs, at most one in a
  16-byte bucket) gives the native function; a miss is a `Fatal` naming the
  VA before the call.
- **A function of ours with no VA** (10 live sites: WA3 6.1) gets a token on
  the own page, `0x7C5C4000 + 16 * i`; import slots keep indexes `0..13`,
  the same words as the narrow 64-bit build's thunks.
- **What changes in the source**: about 40 per-file `Fn` helpers, the 8
  harness macro definitions (not their 1,029 uses), the generated type of
  the 26 code-table members (`CodeSlot32<T>`), the code-side widenings
  (section 9: 495, not 472), the 10 live narrowings of our functions.
- **The probe ran the lookup** on Linux (2.2 to 2.6 ns a call against 2.2
  ns) and on ARM64 macOS (2.96 against 2.67 ns), one row, a hot table.

WA3's questions to WA2 are answered here: the token range is in the layout
(2.2), the crash reporter subtracts the base (section 8), the quicksave's
span does not hold `.rdata` (section 7), and the 16 KB header page is closed
(2.5).

## 5. The objects of ours

WA1 read 343 crossings: 87 `move`, 22 `handle`, 206 `never`, 14 `heap`, 7
`image`, 4 `open`, 2 `door`, 1 `code` (counted in `analysis/based_verdicts.tsv`
column 8; the census doc's section 4 says 21 and 207 for two of these).

### 5.1 Statics: a block each, in the room of ours (item 1)

**Decision: a block each, taken at start from the room of ours.** Our data
section cannot be mapped inside the window:

- the ELF is PIE (stage C step 1) and its `.data` lies where the loader put
  it; a second mapping of the same pages at a window address would give one
  object two addresses, and `object == &g_device` (`sound_sdl.cpp:989`'s
  kind of test) would fail between them;
- on Windows the DLL's sections are the loader's and cannot be aliased.

**The holder.** One macro declares each such static:

```
BOF3_IN_WINDOW(Device, g_device, {g_device_vtable, 0, false, 0});
```

- 32-bit and narrow 64-bit: it expands to `Device g_device = {...};`, the
  declaration as it is, so the code is unchanged by construction.
- based: it expands to a reference, `Device& g_device = *window::Place<Device>(...)`,
  bound in a dynamic initialiser to a block of the room of ours, constructed
  there. Uses (`g_device.refs`, `&g_device`, `g_pool[i]`) keep their
  spelling. An array is `T[N]`. A function-local static (`msg_pool.cpp:84`)
  becomes `static auto& pool = *window::Place<...>()`.
- The room of ours is a bump allocator over `0x01000000..0x02000000`,
  committed a page at a time; blocks are never freed. It is ready before any
  initialiser (2.3 step 1).

The objects are not used during static initialisation (they are the render
shim's, the sound layer's and the text rooms', reached from the game's
frame); a use before the reference is bound reads through a null reference
and faults at once. Stage C sees it if one exists.

### 5.2 The ten hard cases, one by one

| Object | Where | Decision |
|---|---|---|
| the render shim's COM singletons `g_dd`, `g_device`, `g_viewport`, `g_material` | `render_shim.cpp:136-139` | `BOF3_IN_WINDOW` each; their vtables stay native in our image (WA3 shape 10: not words) |
| the sound device `g_device` and the buffer pool `g_pool` (1,024 buffers, `sound_sdl.cpp:90`) | `sound_sdl.cpp:220-221` | `BOF3_IN_WINDOW` each |
| the moved system message pool (DIV-0007), `0x8000` bytes (`msg_pool.cpp:19`) | `msg_pool.cpp:83-87`, a function-local static | `BOF3_IN_WINDOW` as a function-local reference |
| the battle messages' rooms `g_messages` | `battle_text.cpp:44` | `BOF3_IN_WINDOW` |
| the Config screen's rooms `g_ctrl`, `g_labels` | `config_text.cpp:72, 77` | `BOF3_IN_WINDOW` each |
| the pause screen's rooms `g_text` | `pause_text.cpp:53` | `BOF3_IN_WINDOW` |
| the particle rooms `g_particles`, `g_pixels` | `effect_kind_43.cpp:149`, `effect_kind_a0.cpp:207` | `BOF3_IN_WINDOW` each, `alignas(4)` kept |
| DIV-0010's far-edge table `g_far` | `sprt_draw.cpp:81` | `BOF3_IN_WINDOW`; `g_far_base` (`:82`) stays a word |
| the `.rdata` copies `kCopies` | `rdata_consts.h:130` | **no block**: in the based build `rdata::Const` answers `Img(pc)`. `rdata::Map()` already writes the 44 copies at their PC addresses in the exe host's `.rdata` (`rdata_consts.h:150-156`), so the image holds the same bytes. `kCopies` stays for `Verify`. Every reader runs after start-up step 3 (`exe_host_steps.h`), when `Map` has run |
| the extra map layer `g_extra`, 12 words | `map_rim.cpp:32` | `BOF3_IN_WINDOW`; `gfx_snapshot.cpp:492-494` rebases its words as today |

The other `move` rows are not statics:

- every render `Surface` and its pixels, through `LowAlloc` (5.3);
- an mp3 `Decoder` (`mp3.cpp:109`): taken from the arena, constructed in
  place; its frame word (`mp3.cpp:111-119`) becomes `Low32(&d->frame_store)`;
- the staff roll's `g_roll_text` (`scena_sc15.cpp:204`): a `std::vector`
  with an allocator over the arena;
- the self-tests' stand-ins (`snapshot.cpp:2189-2191`, `sound_sdl.cpp:1022,
  1119, 1160`, `sound_ours.cpp:1328`): taken from the arena inside each
  self-test. They run under `BOF3X_SELFTEST_ONLY` in the based ELF, so they
  must be right too.

### 5.3 The heap: the arena on every based build (item 8)

- **The arena is always on in the based build.** Today Windows uses the
  toolchain's heap unless `BOF3X_ARENA=1` (`crt_rest.cpp:371-399`); the
  toolchain's heap lies outside the window, so in the based build
  `BOF3X_ARENA=0` is a `Fatal` on every system, as it is on Linux today
  (`crt_rest.cpp:384-386`).
- **`LowAlloc` takes the arena on every system** (`render_shim.cpp:69-80`:
  today `calloc` on Windows, `Crt_calloc` elsewhere): in the based build it
  is `Crt_calloc` everywhere, and `LowFree` is `Crt_free`.
- **One arena, 256 MB.** It holds the game's files (60 times the largest,
  `crt_rest.cpp:369`) and, on Linux today, the render surfaces already. The
  surfaces, the decoder and the roll text add some megabytes. Not measured
  on Windows; stage C step 5 logs the arena's high mark.

### 5.4 Handles (item 6)

A handle word is a value, never `base + word`. Its readers call a lookup.

| Word | Today | Based |
|---|---|---|
| a DirectInput object (`DInput_*`, Windows; 6 rows: `d_input.cpp`, `pad_read.cpp`) | the system's object, narrowed | **a handle table**: `g_dinput[8]` of native pointers; the word holds `index + 1`, so 0 stays null and a stray widening of a handle lands in the closed first range. Readers call `DInputOf(word)`. On the 32-bit and narrow builds `DInputWord(p)` is `Low32(p)` and `DInputOf(w)` the widening |
| a `FileToken` (`File_Slots`, `Music_File`; 7 rows) | on x86-64 the address of a slot of a table of ours (`file_token.h`, D412) | the slot's index; reader `FileOfToken` |
| `Music_Events` (5 rows) | an event of ours | kept as a value |
| `Game_Hwnd` (an SDL window id on Linux, an HWND on Windows; 3 rows), `Game_HInstance` (1 row) | values | values; their widenings are `BOF3_VALUE_IN_POINTER` (section 9) |

### 5.5 `PatchBytes` on a switch of ours (item 3)

**Decision: an overload on a native address.** 97 sites in 67 files pass
`Low32(&g_switch)` (WA1's `never` rows), and `PatchBytes` widens the word
again at once (`detour.cpp:262-263`). Under (B) that `Low32` traps, since
our statics lie outside the window.

- New: `PatchBytes(const char* name, const volatile void* ours, ...)`. On
  the 32-bit and narrow builds an always-inline wrapper over the word form,
  `PatchBytes(name, Low32(ours), ...)`, so each call compiles to what it
  compiles to today (codegen_same gates it). In the based build its own body,
  with no linked-span test (`detour.cpp:259-263`): a switch of ours is never
  code.
- The 97 sites drop their `Low32`. A mechanical edit.

### 5.6 The state hash's sections of ours (found here)

`span_words.h:169-206` `OurImage` lists our module's sections so that a word
of the game that points into them (text of ours, a room of ours) is hashed
by its bytes, not its value. Its base is `Low32(image.base)`
(`span_words.h:183`). Under (B) that `Low32` traps (our module lies outside
the window), and the objects such words point at live in the room of ours.
**So in the based build `OurImage` lists the room of ours as its one content
section**, and the module is not read for it. The quicksave's naming
(`snapshot.cpp:664, 674, 758`, `g_ours.Named`) reads the same table. Then a
word into a room of ours hashes by content in both builds, and the
comparison with the narrow references holds. This belongs to WB3, with the
objects.

## 6. The task switch

`task_switch_x86_64.h` keeps its contract and its five functions. The task
records' saved stack pointers stay 32-bit words (`:19-25`). Changes, based
build only:

| Where | Today | Based |
|---|---|---|
| the image's base in a register (`:120, 153, 174, 215, 233, 258`) | `movslq Bof3_ImageMove(%rip), %rbx` (`host.cpp:34`, a 32-bit move) | `movq Bof3_ImageAt(%rip), %rbx`: the native `g_imageAt` (2.1). One instruction for one |
| a saved sp stored (`:121, 219, 242`) | `movl %esp, rec` | **unchanged**: with the window on a 4 GB boundary, the low 32 bits of `rsp` are its word |
| a saved sp loaded (`:133, 154`) | `movl rec, %esp` (zero-extends) | `movl rec, %ecx; addq Bof3_Window(%rip), %rcx; movq %rcx, %rsp`: `sp = base + word`. `rsp` never holds the bare word, so a signal between the instructions finds a valid stack. `rcx` is free there (the set is popped after; `rax` is kept for contract point 2, `:40-44`) |
| `Task_Restart`'s entry store (`:243`) | `movq %rcx, kEntrySlot(%rbx)`, `rbx` the 32-bit sp | `addq Bof3_Window(%rip), %rbx` first, after the word is stored |
| `Task_SetStackBase`'s check (`:167-169`) | `shrq $32` of `rsp`, non-zero is a `Fatal` | `rsp - g_window`, then `shrq $32`: outside the window is the `Fatal`, which names the window |

The stack is in the window because the start-up runs the engine on the
placed stack (2.3); the four slices hang from its arrival `rsp`
(`task_switch_x86_64.h:160-175`). The probe set `sp = base + word` and
called there on x86-64 and ARM64. The i686 half (`task_switch_i686.h`) does
not change. The other x86-64 `asm` blocks (23 in all, 10 to the Win64 rule:
`wide-image-round.md` 1) are WB5's to read one by one; any that loads a
word as an address takes the same shape.

## 7. The quicksave (item 7)

The header's fields are words, and the based build writes the same values
as the narrow one, but for one:

| Field (`snapshot.cpp:124-152`) | Based |
|---|---|
| `span_base`, `span_bytes`, `pool_*`, `arena_top`, `arena_bytes` | the same words: the image, the pool and the stack lie at the same words in the window |
| `table_lo` (`Bind_TableLo`) | `0x7C401000`, a constant: the top byte is fixed in the based build (WA3 2.1) |
| `image_base` | `ImageBase()`, the word base |
| `pointer_bytes` | 8 |
| **`dll_base`** (`snapshot.cpp:132, 412`) | today `Low32(module)` (`snapshot.cpp:288`), which traps. **Decision: the module's page number, `static_cast<U>(module >> 12)`**. Two bases give the same value only if they differ by a multiple of 16 TB (`2^32` pages of 4 KB). The field keeps its 32 bits and its rule ("the task stacks name its code where it was", `snapshot.cpp:1202-1205, 1301-1303`). The log line (`:413`) prints the native base with `%p` |

- **`.rdata` is not in the span.** `CurrentSpan` writes `.data`, `.bss` and
  `.pool` (`snapshot.cpp:314-325`); `.rdata` is hashed at a take and only
  logged at a load (`snapshot.cpp:302-306`, `rdata_fnv`). So the two import
  slots that hold functions of ours (`game_clock.cpp:98`,
  `sound_sdl.cpp:1258`) are never restored, and a load binds nothing again.
  Across the narrow and based builds their words differ (`0x10xxxxxx`
  against an own-page token), so the `rdata_fnv` line differs: expected,
  logged, not a refusal. Stage C step 3 must not read it as a fault.
- **A consequence of PIE, accepted by the owner on 2026-12-01** (the audit of the places a quicksave is not portable comes first: `quicksave-portable-audit.md`). The based ELF's code
  moves at every run, so `dll_base` differs between two runs and a
  quicksave loads **exactly** only in the process that took it; across runs
  it loads by name (format 2's portable path, `snapshot.cpp:1296-1310`).
  The narrow ELF (fixed at `0x10000000`) loads exactly across runs today.
  The portable path is what stage C step 3 proves anyway (a narrow file in
  the based build is another build).
- **No format change.** The header keeps its size (`snapshot.cpp:165-166`
  `static_assert`s). No new state revision.

## 8. The crash reporter (item 11)

**Decision: subtract the base before naming a VA**, and name the word.

- `crash.cpp:131-139`: `at` is native. Based: when `at` lies in the window,
  `word = at - g_window`; a word in `.stub` gives
  `va = word - ImageBase() + kBase`, as today; a word in the token range
  gives `Bind_VaOf(word)` and its `[[func]]` ("a code word read as data");
  a word on the own page gives the function's name from `g_own`; any other
  word is printed as "window word 0x%08X". An address outside the window is
  named as today (module + offset, `dladdr`).
- `crash_posix.cpp:383-388` `Where`: the same rule for the image's range,
  whose bounds become `g_window + Img(...)`.
- The report's first lines name the window once: "the window
  `0x0000200000000000..0x0000200100000000`".
- These are WA1's two silent `two_step` rows (`crash.cpp:133`,
  `crash_posix.cpp:386`): a bare truncation there would print a wrong VA.

## 9. What stage B splits, rewrites or leaves

### 9.1 The widenings: by side, not by type (item 9)

WA3 counted 472 widenings to a function type. WA1's census classes 495
widenings with `side` = `code` (`analysis/based_census.tsv`, class `widen`):
the 472, plus 23 more whose type is not a function type:

- the 8 harness macro definitions (`area_harness.h:106, 112` and the other
  three harnesses'), typed by their `type` parameter;
- 14 task entries cast to `void*` for `Task_Create` / `Task_Restart`
  (`title.cpp:1877, 1934`, `transition.cpp:437, 1834`, `scena_17.cpp:724,
  732, 1116`, `snapshot.cpp:1436, 2271, 2534` and others);
- `game_window_win32.cpp:101`, `Game_WndProc` as a `WNDPROC`.

**Rule for stage B: the census's `side` decides.** `side = code` goes to WB4
and becomes `CodeFn(T, w)` (or `CodeTarget(w)` for a `void*`). `side` =
`image` or `word` goes to WB1 and becomes `Wide(T, w)`. `Wide`'s
`static_assert` catches a function-typed one that lands in WB1 by mistake; a
`void*` one would fault on the closed token range in the based build and be
named by the reporter (section 8).

| Side (class `widen`) | Rows | Files | Group |
|---|---|---|---|
| `image` + `word` | 94 + 455 = **549** | **236** | WB1 |
| `code` | **495** | **340** | WB4 |
| `value_in_pointer` | 2 | 2 | left (9.3) |

The 5,081 helper uses keep their spelling: the 88 helper bodies are rows
above, 1,051 code-side uses (the `*_AT` / `*_WORD` calls) and 4,030
data-side (WA1 section 2).

### 9.2 The narrowings that bypass `Low32` (item 4)

WA1 lists 23 `two_step` rows. By verdict:

| Rows | What | Decision |
|---|---|---|
| `mp3.cpp:119` | the decoder's frame word | `Low32(&d->frame_store)` (WB3, with the decoder in the arena) |
| `gpu_2.cpp:198` | `Gpu_ClearOTagR`'s links | `Low32(reinterpret_cast<void*>(at - 4))`: the table is the image's or the pool's, both in the window; the terminator is already `Low32` (`:202`; `Gpu_OtTerminator` is an image object, `exe_own.cpp:284`) |
| `image_base.h:87, 166` | the PEB base; `Low32`'s own body | not compiled in the based build (3.3, 3.2) |
| `crash.cpp:133`, `crash_posix.cpp:386` | a VA for a message | native subtraction from the window (section 8) |
| `exe_host_posix.cpp:220, 221, 267` | the start-up's scans of the low 16 MB | rewritten for the window (WB5) |
| `dat_load.cpp:197` (2) | an offset from a module base, printed | left: an integer, not an address |
| `mode_tasks.cpp:86-88`, `title_states.cpp:81-83`, `move_groups.cpp:89` | shadow fuzz only (`BOF3X_SHADOW` is a `Fatal` in `bof3x.exe`, `exe_host.cpp:90`) | left |
| `gapwatch.cpp:323`, `stackwatch_win32.cpp:80`, `stallwatch.cpp:124, 129` | diagnostics | the window test in place of "above 4 GB", or the native address printed (WB5) |
| `heap_arena.cpp:158` | an offset inside the arena | left |

So 7 rows change, in WB1 (1), WB3 (1) and WB5 (5); the rest are left.

### 9.3 The values carried in a pointer (item 5)

`game_window_other.cpp:56` (an SDL window id), `exe_host.cpp:421` (a
`GetProcAddress` ordinal), the launcher's three ImGui ids
(`ui_imgui.cpp:1222, 1239, 1468`), `sound_sdl.cpp:1034` (a sentinel), and
the two crash tests' fault addresses (`crash_posix.cpp:295`,
`crash_win32.cpp:174`). Stage B's WD5 found five more: the GTE shadow
tests pass numbers in pointer-typed argument slots when `e.by_value`
(`psx_gte_float.cpp:178, 181`, `psx_gte_transform.cpp:146-148`).

**Decision: each is wrapped in `BOF3_VALUE_IN_POINTER(...)`, a macro that
expands to its argument on every build.** The code cannot change, by
construction. `width_census.py` classes a cast inside the marker as
`value_in_pointer` by its spelling, in place of the tool's list of lines,
so `--check-based` keeps passing when the lines move. Stage B's rewrite
skips the marker. (Named `BOF3_NOT_ADDRESS`, side `not_address`, until
2026-12-02, when the owner asked for a name that says what each site is: a
plain value - an id, an ordinal, a count, a deliberate fault address, a
number - carried in a pointer type, naming no place in the game's memory.
The thirteen sites above are the class.)

### 9.4 The census rules (item 12, part 2)

WA3 proposed a rule in `fnptr_census.py`: a cast to a function type of a
32-bit word that does not go through `CodeFn` fails `--check`.
**Recommendation: put the rule in `width_census.py --check-based`, not in
`fnptr_census.py`.** After WB4 a bare `widen` row with `side = code` is
exactly that cast, and `width_census.py` already sees it (the 29 s run, WA3
section 9). `fnptr_census.py --check` takes over 15 minutes
(`CLAUDE.local.md`) and runs in CI on every pull request already; it need
only learn to follow `CodeFn` and `CodeTarget` as it follows `Code`, so the
some 1,500 sites WA3 names do not fall to `unresolved`. Cost: none beyond
the census's own `--check-based`, which stage D wires into CI.

## 10. The twelve items

| # | Item | Answer | Whose |
|---|---|---|---|
| 1 | statics into the window | a block each in the room of ours, `BOF3_IN_WINDOW`; `kCopies` by `Img(pc)` (5.1, 5.2) | decided |
| 2 | `ImageBase()` on Windows | the image's word base from `g_runBase` on every system; the based `bof3x.exe` drops the three big sections and maps the image into the window (3.3) | decided |
| 3 | `PatchBytes` on a native address | the overload; an inline wrapper on the other builds (5.5) | decided |
| 4 | the 23 two-step narrowings | 7 change, 16 left (9.2) | decided |
| 5 | the eight non-address widenings | `BOF3_VALUE_IN_POINTER(...)`, an identity macro the census reads (9.3) | decided |
| 6 | DirectInput objects | a handle table, `index + 1` (5.4) | decided |
| 7 | the quicksave's module line; `.rdata` | `dll_base` the page number; `.rdata` not in the span, nothing rebound (7) | decided; **the owner, 2026-12-01: PIE accepted**, after an audit of the places a quicksave is not portable (`quicksave-portable-audit.md`) |
| 8 | `LowAlloc` on Windows | `Crt_calloc`, the arena always on in the based build (5.3) | decided |
| 9 | the function-type widenings | split by the census's `side`: 495 code rows to WB4; `Wide` refuses a function type (9.1) | decided |
| 10 | 16 KB pages | the header page closed; `Mode()` a constant (2.5) | decided |
| 11 | the crash reporter | subtract the base, name the word, the token, the own entry (8) | decided |
| 12a | `Low32` of a function pointer a compile error in the based build | **recommended: yes.** It finds every site at build time; a missed one otherwise stops only on the path that runs it. Cost: a helper for the 7 message sites (WA3 shape 9) and `OwnCode` or a native key for the 25 harness keys, which are hosted-only | **the owner, 2026-12-01: yes** |
| 12b | a census rule failing a function-type cast that skips `CodeFn` | **recommended: yes, in `width_census.py --check-based`** (9.4): no added CI time; `fnptr_census.py` only learns to follow `CodeFn` | **the owner, 2026-12-01: yes** |

## 11. For stage B: sizes and order

The round doc's stage B rows, with the census's counts:

- **WB1 `Wide`**: 549 widenings in 236 files (not 1,046 in 490), plus the
  two `uptr_var` rows that carry a word (`task_census.cpp:57`,
  `exe_host_posix.cpp:111`: WA1 section 2) and `Gpu_ClearOTagR` (9.2).
  Smaller than the round doc said.
- **WB4 code words**: 495 widenings in 340 files, the 40 `Fn` helpers, the 8
  harness macros, the 26 code-table members, the 10 own sites. **Larger than
  WB1 in files.** It touches many of the same files: run WB1 and WB4 by
  directory, in the same waves, or one after the other per directory, so two
  groups never edit one file at once.
- **WB3 our objects**: the 10 statics and the other `move` rows (5.2), the
  handle rows (5.4), `OurImage` (5.6): about 30 files (the `move` and
  `handle` rows lie in 28, `analysis/based_verdicts.tsv`). **Plus the
  `PatchBytes` overload's 97 sites in 67 files** (5.5): mechanical, but it
  is a wave of its own.
- **WB2 slots**: unchanged (one header, the generator).
- **WB5 start-up and switch**: the window, the layout table, the low fence,
  the Windows placed stack, the task switch (section 6), the other `asm`
  blocks, the quicksave's `dll_base`, the crash reporter, the 5 two-step
  rows of 9.2, the census marker for 9.3.

Order: WB2 and WB1 can start at once. WB4 after WA3's design is accepted
(it is, by this round's merge), in step with WB1 by directory. WB3 needs the
holder (`BOF3_IN_WINDOW`) and the room of ours in `image_base.h` or a header
beside it, which is small and comes first in WB3. WB5 last.

## 12. Not verified

- **Nothing here has been built.** That `BOF3_IN_WINDOW`, `Wide(T, w)`,
  `BOF3_VALUE_IN_POINTER` and the `PatchBytes` wrapper leave the 32-bit machine
  code byte for byte is expected from `Low32`'s history, not measured.
- **The window on Windows** has run on one machine only: Windows 11 build
  26300 on an AMD Zen 4 desktop, in the probe's process
  ([`platform-probes.md`](platform-probes.md) 6.1). Not run: other Windows
  versions (10, Server), Windows on ARM, a process with a GPU driver,
  DirectInput, audio or SDL loaded, and the `windows-latest` job in the
  `Probes` workflow (added, not run).
- **The Windows placed stack** (2.3) is tried in the probe only, not
  written under `src/`: `RunOnPlacedStack` for Windows is WB5's. Not tried:
  an exe linked `/CETCOMPAT` (user shadow stacks were off in the probe's
  process), a stack overflow on the committed window stack (whether the
  system can still dispatch the fault there), and the crash reporter's
  stack walk from it.
- **The low fence on Linux** (2.4) is not tried.
- **The cost** of `Wide`'s null test and add, and of `CodeTarget` in the
  game, is not measured.
- **That no object of ours is used in static initialisation** (5.1) is a
  reading of where the ten are used, not a run.
- **The 16 TB argument for `dll_base`** (section 7) rests on the address
  ranges where Linux and Windows place a 64-bit module; not measured here.
- **WA1's verdict counts** differ by one between its doc and its TSV
  (section 5); the TSV's are quoted.
