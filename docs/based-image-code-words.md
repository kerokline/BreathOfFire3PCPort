# The based image: code words

**Status:** PROPOSED (2026-11-30, the wide-image round's stage A, group WA3,
on `wide-image/WA3` from `main` `3cfbe61d`). A design, run nowhere in the
game: nothing under `src/` is changed and no game was built or run. The
counts are measured on this tree with the commands in section 9. The
window probe (`tools/platform_probe/window_probe.cpp`, section 7) ran on
this laptop's Linux. It has not run on macOS or Android: the `Probes`
workflow runs it there when the branch is pushed. Group WA2 folds this
into `docs/based-image-design.md`. This is IDEAS I75's "one design item",
done once for every 64-bit build ([`wide-image-round.md`](wide-image-round.md)
4, row WA3).

## 0. The design in one paragraph

**The game's code words keep the values they have today, and the memory
behind them goes.** In `bof3x.exe` and the ELF, a code word is already a
name and not our function's address: `(top << 24) | VA`, which points
at a 5-byte `jmp rel32` row of ours (`src/hook/bind.cpp`). Under (B),
`base + word` for such a word lies inside the window, and an executable
row there is not wanted. So the based build writes no rows. The token
range stays reserved with no access, so a code word read as data faults.
A call through a word becomes one lookup, `CodeTarget(word)`: a generated
table of 16-byte buckets over Capcom's code range gives the bind row and
its native pointer. A function of ours with no VA (a stand-in, an import
slot's function) gets a token on the page after the code range, which is
where the 64-bit build's import thunks already lie. Every word the game
holds, stores, copies, hashes or saves keeps the same value, so the state
hash compares byte for byte. What changes is the spelling at the call: about
40 per-file `Fn<T>(word)` helpers, 8 harness macro definitions, the
generated type of 26 code-table members, the 472 widenings that cast a
word to a function type, and 10 live sites that narrow a function of ours
into a word. On the 32-bit build and on the narrow 64-bit builds,
`CodeTarget` is the cast that these sites have today, so their machine
code does not change (`tools/codegen_same.py`, 0 differ, is WB4's gate).
Nothing executable is written at run time in the based build, on any
processor. That is also what ARM64 needs (I75: "an ARM64 processor cannot
run that row").

## 1. What a code word is today (measured)

| Build | A code VA's place (`Code(va)`) | A call through it | Where the place lies |
|---|---|---|---|
| 32-bit hosted (`BOF3.exe` maps Capcom's code) | the VA itself | jumps to Capcom's code, or to `Inject`'s `jmp` to ours | `0x401000..0x5C4000` |
| 32-bit and 64-bit `bof3x.exe`, the Linux ELF | `(top << 24) \| VA`, top byte `0x7C` first (`kTops`, `bind.cpp:78`) | jumps to the row, whose `jmp rel32` goes to ours | the table `(top << 24) \| 0x401000 .. \| 0x5C4000`, executable, below 4 GB |
| the same, an unbound VA | `Img(va)`, the trap | faults on the no-access `.stub` page; the crash reporter names the VA | the image's `.stub` |
| 64-bit, an import slot | `(top << 24) \| 0x5C4000 + 16 * i` (`Bind_ImportThunk`) | jumps to a 14-byte `jmp [rip+0]` thunk | the page after the rows |
| a function of ours with no VA, narrowed (`Low32(&f)`) | our address, `0x10xxxxxx` (the DLL and the ELF are linked at `0x10000000`) | jumps to ours directly | our image |

Four properties of the token form carry over to (B) without change. Each
is in `bind.cpp`'s header comment:

1. **The low three bytes are Capcom's VA.** Capcom's logic reads bytes and
   24-bit links out of code words (`EffectKind0B_Rise` reads
   `EffectKind0B_States[0]`'s low byte, the stage C2 proof).
2. **One VA, one token.** The state hash maps a token back to its VA by
   value (`Bind_VaOf`), so its references hold.
3. **A value check, not a memory read.** `IsCodeWord`, `Bind_VaOf`,
   `CodePlace`'s range test and the eight dispatchers' index checks read
   the word, never the memory behind it.
4. **The bucket rule.** No two bound VAs share a 16-byte bucket. Measured
   over `symbols.toml`: 10,088 `[[func]]` rows with `impl` (of 10,100);
   10,060 VAs are 16-aligned and 28 are not; the smallest gap between two
   is 11 bytes; at most 1 VA in any 16-byte (and any 8-byte) bucket.

## 2. Under (B): the token stays, the row goes

### 2.1 The window's code ranges

| Words | What is there under (B) | Access |
|---|---|---|
| `0x401000..0x5C4000` (the image's `.stub`) | the trap: `Img(va)` of an unbound VA, as today | none |
| `0x7C401000..0x7C5C4000` | the tokens of bound VAs | none |
| `0x7C5C4000..0x7C5C5000` | the own page: import slots `0..13` at `16 * i` (the same words as the narrow 64-bit build's thunks), then functions of ours from index 16 | none |

The top byte is fixed at `0x7C` in the based build. The window is ours,
so nothing else can hold that range, and the measured-byte fallback in
`BuildTable` (`0x20..0x7F`) is not needed. One result: `Bind_TableMeasured()`
is always true, so the state hash keeps its guarantee on every start.
**WA2's layout must keep `0x7C400000..0x7C5D0000` (64 KB-aligned) out of
the arena and of every other reservation.** The arena's floor today is
`0x80000000` (`os/heap.h`), which is above it.

### 2.2 The lookup

```
// image_base.h, the based build (BOF3X_BASED). Generated: kBucketRow, from symbols.toml.
[[gnu::always_inline]] inline void* CodeTarget(std::uint32_t word) {
    const std::uint32_t off = word - (kCodeTop | image::kCodeLo);
    if (off < kSpan) {                                  // a bound VA's token
        const unsigned r = kBucketRow[off >> 4];        // row + 1, 0 for none
        if (r && kBind[r - 1].va == (word & 0xFFFFFFu)) return kBind[r - 1].ours;
    } else if (off - kSpan < 0x1000 && (off & 15) == 0) {   // the own page
        if (void* f = g_own[(off - kSpan) >> 4]) return f;
    }
    return CodeMiss(word);   // out of line: Fatal naming the word, Bind_VaOf, Bind_FuncName
}
```

- `kBucketRow`: `(0x5C4000 - 0x401000) / 16` = 115,456 entries of 16 bits,
  which is 230,912 bytes of read-only data. It is generated by
  `tools/gen_symbols.py` beside `kBind` and is `constexpr`, so it holds
  before `main`: the namespace-scope callee tables call `Code()` during
  static initialisation (`image_base.h:219`). `DirectSoundCreate`'s thunk
  VA `0x5ACBBC` (`bind.cpp:38`) is one more row, as `BuildTable` already
  treats it (`i <= kRows`).
- `g_own[256]`: native pointers. Entries 0..13 are filled by `BindSlots`
  in place of `Bind_ImportThunk`. Entries from 16 on are filled by
  `OwnCode(&f)` (2.3), in the order of the calls, which is fixed by the
  start-up's order.
- A miss is a `Fatal` before the call, which names the VA and its function.
  Today the call faults on the trap and the crash reporter names it. The
  run stops in both cases; the based build's message comes earlier and
  names more.

The probe runs this lookup in small form (one row, the own page) and calls
through it on Linux: 2.2 to 2.6 ns a call against 2.2 ns through a plain
pointer. That is a hot one-row table, not the game's 10,088 rows; stage C
measures the game.

### 2.3 Every helper, by build

| Helper | 32-bit (hosted and `bof3x.exe`) | narrow 64-bit (`x86_64`, `linux-x86_64`) | based |
|---|---|---|---|
| `Code(va)`, `CodeToCall(va)` | unchanged | unchanged | the token `0x7C000000 \| va` without a table to build (the trap `Img(va)` for an unbound VA, as today) |
| `CodePlace(w)`, `CodePlaceToCall(w)` | unchanged | unchanged | unchanged (their range test reads the value) |
| `IsCodeWord(w)`, `Bind_VaOf(w)`, `Bind_Word` | unchanged | unchanged | unchanged, plus the own page for `IsCodeWord` |
| **`CodeTarget(w)`** (new) | `reinterpret_cast<void*>(static_cast<std::uintptr_t>(w))`, a macro as `Low32` is | the same cast (the rows and thunks stay until stage D) | the lookup above |
| **`CodeFn<Fn>(w)`** (new) | `reinterpret_cast<Fn>(static_cast<std::uintptr_t>(w))`: exactly today's spelling | the same | `reinterpret_cast<Fn>(CodeTarget(w))` |
| **`OwnCode(&f)`** (new) | `Low32(&f)` | `Low32(&f)` | the own page's token of `f`: assigned on the first call, found again on the next (at most 240) |
| `BuildTable`, `Bind_ImportThunk` | as today | as today | reserve the token range with no access; `BindSlots` fills `g_own[i]` and writes the token |
| `Low32(p)` of a function pointer | the cast | the 4 GB check | a compile error in the based build (`static_assert(!std::is_function_v<std::remove_pointer_t<P>>)`), so every site that is left is found by the compiler, not by a run |

The spelling for the 32-bit build is chosen by `codegen_same.py`, as
`Low32`'s was. The macro form is the safe one, because it expands to the
exact tokens the sites have today.

## 3. The call shapes, one by one

The counts are from live files only (a file whose name holds `fuzz` is
32-bit for ever and does not change), at `3cfbe61d`.

| # | Shape | Count | The word today | The word under (B) | How a call through it becomes native | 32-bit / narrow 64-bit |
|---|---|---|---|---|---|---|
| 1 | `Code(va)` made into a callee pointer: `Fn<T>(Code(...))` 274, `As<T>(...)` 44, `Raw<T>(...)` 19, `reinterpret_cast<T>(Code(...))` 7 | **344** of the 625 `Code(` sites, in about 25 files: the callee tables (`kOriginals`, `Callees*` structs), built once at namespace scope | the token | the token | the per-file helper calls `CodeFn<T>` (shape 2), once, at static initialisation. The struct then holds a native pointer, as today | unchanged: `CodeFn` is the cast |
| 1b | `Code(va)` kept as a word: stored by a helper 183, `static_cast<U>(Code(...))` 38, a table cell or an argument 38, assigned 9; and 5 in `bind.cpp` and `image_base.h` themselves | **273** (the other 8 of the 625: `code_bytes.cpp`'s own `Code()`, a different function over Capcom's code bytes, 6; the declaration and the definition, 2) | the token | **the same token** | no call: the game holds the word and copies, compares or hashes it | unchanged |
| 2 | the per-file helpers that turn a word into a function pointer: `Fn(std::uint32_t)` 27, `Fn(U)` 7, `As(std::uint32_t)` 4, `Raw(...)` 2 | **40** definitions (of 83 `As` / `Fn` / `Cast` / `Ptr` / `Call` / `Raw` templates, the rest over native pointers) | - | - | each body becomes `return ::bof3::CodeFn<T>(address);` | unchanged code |
| 3 | a word widened and cast to a function type (`width_census.py`'s `widen` rows whose type ends in `[fn]`): a word read from memory 293, other 123, a parameter 49, a `CodePlace` 7 | **472** of the 1,046 live widenings | a token from a `.data` table, a parameter, a `.Native()` | the same | `CodeFn<T>(w)` in place of `reinterpret_cast<T>(static_cast<std::uintptr_t>(w))`. **These must not go through `Wide()`**: `base + word` is the trap for a code word. WA1's census must class them apart from the data widenings, and WB1 must leave them to WB4 | unchanged |
| 4 | the four harnesses' `*_AT(type, va)` and `*_WORD(type, w)` | **8** definitions (`area_harness.h:106,112`, `boss_harness.h:202,208`, `magic_harness.h:78,84`, `scenario_harness.h:174,180`); uses: `AH_AT` 147, `BH_AT` 174, `MH_AT` 135, `SH_AT` 389 (845); `AH_WORD` 53, `BH_WORD` 9, `MH_WORD` 103, `SH_WORD` 19 (184) | `CodeToCall(va)` / `CodePlaceToCall(w)`, widened | the same token | `*_AT`: `Call(CodeFn<type>(CodeToCall(va)))`; `*_WORD`: `Call(CodeFn<type>(CodePlaceToCall(w)))`. **Only the 8 definitions change, and none of the 1,029 uses** | unchanged |
| 5 | the 26 code-table members of `GameData` (`ptr_member` `code_table`, `void *` ctype: `GameMode_Handlers`, `Title_States`, `ItemUse_Handlers`, `EventScript_Conditions`, `MoveScript_CounterOps`, the 21 effect tables) | **26** members, **126** cells; read by `.Native()` 3 (`title.cpp:1753`, `transition.cpp:639`, `item_use.cpp:254`), `CodeSlot<Fn>` 2 (`event_script.cpp:356`, `move_script.cpp:231`), `Addr(member)` / `Img(member_addr)` into per-file `CellCall` / `MoteRun` 21; `CodeSlot<` 21 uses in 12 files | `Slot32<void>`: the token | the same token | `gen_symbols.py` emits a code-table row as `CodeSlot32<T>`: on the based build a 4-byte struct whose `Native()` and conversion are `CodeTarget(v)`; `CodeSlot<Fn>` becomes an alias of it. The `CellCall` helpers are shape 3 | **on the 32-bit and narrow builds `CodeSlot32<T>` is `Slot32<T>`** (an alias), so no type changes there |
| 6 | a function of ours narrowed into a word (`width_census.py` `func_ours`: `Low32` 35, the helper callers 40 + 1) | **76** rows; read by hand in 6.1 | our address `0x10xxxxxx` | the own page's token (10 live sites); other rows as 6.1 | through shape 3 or 4: the word is a token like any other | `OwnCode` is `Low32` |
| 7 | the import slots (`.rdata` `0x5C4000..`) | **14** on Windows (`exe_host.cpp:399`), **14** on POSIX (`exe_host_posix.cpp:577`) | the thunk's place (64-bit), Windows' function (32-bit) | own page `0..13`: **the same words as the narrow 64-bit build's** | through shape 3 (the callee headers widen the slot's word) | unchanged |
| 8 | `fnptr_census.py`'s sites: `cast` (an explicit cast to a function type) and `call` (the `As<>` / `Fn<>` helpers) | **2,927** sites at its last recorded run, 2026-11-22 ([`linux-round.md`](linux-round.md), "Census"): ok 1,537, count 285, truncating 26, variadic 3, **unresolved 972** (a word known at run time), unknown 142. **Not run again here** (over 15 minutes; CI runs it) | - | - | the census follows an operand through casts to a function or a constant. It must learn to follow `CodeFn` / `CodeTarget` as it follows `Code`, or some 1,500 sites become `unresolved`. Proposed for WB4: a new verdict for a cast to a function type whose operand is a 32-bit word that does not go through `CodeFn`, which `--check` fails in the based preset | its view does not change until the presets build based (stage D): it runs on `build-linux-x86_64`, where `CodeFn` is the cast |
| 9 | code addresses in messages, and the one return address that is compared | **7**: `title.cpp:1582,1587`, `area_map.cpp:3299,3304` (`BOF3X_DRAWORDER`), `text.cpp:182` (the text log), `crt_rest.cpp:79` (`CallerText`), `msg_box.cpp:1433` (compared with the commits' tails and called) | `Low32(__builtin_return_address(0))` | not a word: our code lies outside the window | a message prints the native address or `bof3x+offset`, as `CallerText` already does for the ELF. `msg_box.cpp` compares native with native: in the live build `tails` are set only by the fuzz (`mode_states_fuzz.cpp:688`) | unchanged (a helper that is `Low32` there) |
| 10 | our own native vtables and callee structs (`sound_sdl.cpp`'s `g_device_vtable` and the others, the render shim's, `Callees*` structs) | - | native pointers in our memory: **not words** | unchanged | unchanged | - |

### 3.1 What one run of the based build looks like at a call

```
SH_WORD(Frame, MenuFrame_Draw())(x, y, 0x21, 0xD);       // title.cpp:1303, no change
  -> scenario_harness::Call(CodeFn<Frame>(CodePlaceToCall(word)))
       word is OwnCode(&Menu_DrawFrame) = 0x7C5C4100 (menu_frame.cpp:109), or Capcom's VA 0x...
       CodePlaceToCall: a VA becomes its token; a token passes
       CodeFn -> CodeTarget: the own page, entry 16 -> &Menu_DrawFrame, called natively
```

## 4. What the 32-bit and narrow 64-bit builds keep

- **Machine code.** `CodeFn`, `CodeTarget` and `OwnCode` are the casts they
  replace. Every shape-2, -3, -4 and -6 rewrite is gated by
  `codegen_same.py` on i686, 0 differ, and the ten state-hash routes on the
  narrow builds, as stage B states for `Wide`.
- **The rows and the thunks.** The narrow 64-bit builds go on building
  `BuildTable`'s `jmp rel32` rows and `Bind_ImportThunk`'s thunks until stage
  D retires the narrow spelling (the owner's call 2). The 32-bit build keeps
  its rows for as long as it exists.
- **The types.** `CodeSlot32<T>` is `Slot32<T>` on those builds, so no member
  of `GameData` changes type and `sizeof(GameData)` holds.

## 5. Faults, the crash reporter, the state hash, the quicksave

- **A code word read as data** (`*(base + token)`) faults on the no-access
  token range. The reporter subtracts the base (WA2's line) and names the
  word through `Bind_VaOf`.
- **A call through an unbound word** stops in `CodeMiss` before the call,
  with the VA and its `[[func]]`. Today the call faults on the trap.
- **The state hash** is unchanged: it reads tokens by value, and the
  tokens have the same values.
- **The quicksave**: the bind tokens are equal across the narrow and the
  based builds. The words of functions of ours with no VA are not equal (the
  narrow build holds `0x10xxxxxx`, the based build a token). By reading the
  10 live sites (6.1), none of them writes into `.data` or `.bss`
  (`0x5DA000..0x93E000`): they write our own variables (`g_ops`,
  `g_frame_draw`, `g_label_call`, `g_line_call`, `g_title_site_draw`) and two
  import slots in `.rdata`. **Not measured**: whether the quicksave's span
  holds `.rdata`. If it does, a load must bind the slots again (WA2, open
  question 3).

## 6. The detail

### 6.1 The 76 `func_ours` rows, read by hand

| Verdict | Rows | Sites | Under (B) |
|---|---|---|---|
| **A function of ours stored where a word is called** (live) | 10 | `sound_sdl.cpp:1258` `&Create` (the `DirectSoundCreate` slot), `game_clock.cpp:98` `&SessionTickCount` (the `GetTickCount` slot), `config_text.cpp:418,475` `&ConfigText_DrawSelected`, `menu_frame.cpp:109` `&Menu_DrawFrame`, `menu_verbs.cpp:141` `&MenuVerbs_DrawLabel`, `yes_no_layout.cpp:368,375,377` (`YesNo_Line`, `MasterAsk_Line`, `MasterAsk_Hand`), `battle_draw.cpp:162` `&ListTitle_DrawAt` | `OwnCode(&f)`; called through `*_WORD` or a slot |
| A code address in a message, or a compared return address | 7 | shape 9 | a message helper; no word |
| Hosted only: shadow self-tests, the `Inject` clone, code copies | 13 | `draw_emit.cpp:220..223`, `wide_rand.cpp:392,393` (stand-ins put into `MapCell_Handlers` and put back), `title_states.cpp:140` (a stub's recorded argument), `frame_callees.cpp:120,123`, `detour.cpp:332`, `text_immediate.cpp:52`, `move_script_bytes.h:51`, `text_draw.cpp:129` (clones of Capcom's code) | none of them runs in `bof3x.exe` or the ELF (the comments say why at each). They compile as they are; `OwnCode` where a function is stored, for one spelling |
| The harnesses' stand-in keys (a fuzz run only) | 25 | `*_harness.h` `Call` 4; `area_harness.cpp` 3, `boss_harness.cpp` 10, `magic_harness.cpp` 3, `scenario_harness.cpp` 3, `scenario_harness_ekh.cpp` 2 | the key is used only while `g_active` is set (hosted, 32-bit). For the based build, a key of the native pointer, or `OwnCode` |
| `bind.cpp`'s own table (`Key`) | 9 | `bind.cpp:144` (2), `292` (2), `298`, `299`, `433`, `451`, `478` | the based build builds `g_own` and no rows; `Bind_VaOfFunction` keys on the native pointer |
| Tools | 7 | `statehash.cpp:496` (a self-test of a data word equal to our address: in the based build no word can equal one), `gapwatch.cpp:670..737` (6; `Va` there is a `uintptr_t`, a Windows developer tool) | the self-test case is moot in the based build; gapwatch is unchanged |
| Not a function (the census's rule by name) | 5 | `world_map_ours.cpp:401`, `event_cond.cpp:453` (`entry` is data), `widescreen.cpp:431` (`float*`), `scenario_harness.cpp:146` (`&base`), `battle_obj.cpp:664` (`Key(f)`, a record) | WA1's object and image rows |

So the "41" of the round doc (the helper callers, 40 + 1) and the 35
direct `Low32` give **10 live sites to change** (plus the 2 import-slot
bindings in `BindSlots`). The rest are diagnostics, hosted-only paths or
misclassified rows.

### 6.2 Two shapes the census does not see

- `mode_tasks.cpp:410` and `move_script_ours.cpp:354` `memcpy` an array of
  native `void*` stubs (`kHandlers`, `kCounterStubs`) into `Title_States` and
  `MoveScript_CounterOps`. On x86-64 that copies 8-byte pointers into 4-byte
  cells. Both are shadow self-tests against Capcom's code and run hosted only,
  so this is harmless today. They are listed here because a third spelling of
  "a function into a word" exists, which `func_ours` cannot see (the round
  doc's section 7 asks how many such spellings exist).
- `sound_sdl.cpp`'s `PutObject` narrows an object of ours (`Low32(object)`),
  not a function. The vtable in that object is native (shape 10). It is
  WA1's and WA2's (an object of ours), not a code word.

## 7. The window probe

`tools/platform_probe/window_probe.cpp`: one source, as the low-memory
probe's, built as a program (Linux, macOS, Android's shell) and as a JNI
library loaded in the probe app beside `liblowmem_probe.so`. It reserves
8 GB with no access at a hint and trims it to the 4 GB that starts on a
4 GB boundary. The hints are tried high first: 32 TB, 256 GB, 4 GB, then
none. Inside the window, at the narrow ELF's words, it opens: the image
(header page RW, `.stub` left no access, `.game` and `.pool` RW); a 1 MB
stack at `0x60000` with the stack pointer switched to `base + word`; a
1 GB arena at `0x80000000` with 16 MB committed; 64 packets in `.pool`
walked by 24-bit links; code tokens called through the lookup. Then it
checks that 9 words outside those ranges fault, catching the signal. It
ends 0 when it ran to its end, and its last line says which counted lines
failed.

**The Linux answer** (2026-11-30, this laptop: Ubuntu, kernel
7.0.0-44-generic, Ryzen 5 3500U, clang 21.1.8, `clang++ -std=c++20 -O1`,
PIE and `-no-pie`; `mmap_min_addr` 65536; three runs, the same each time):

| Case | Answer |
|---|---|
| the window | **landed at the first hint, `0x200000000000`**, above 4 GB, on a 4 GB boundary |
| the image at word `0x400000` | mapped, every 4 KB step written and read through `base + word` |
| `.pool`'s 24-bit links | 64 packets walked from word `0x93F000` |
| the stack at `0x60000..0x160000` | the stack pointer set to `base + word`; the callee's local at word `0x15FEF7` |
| the arena | 16 MB of `0x80000000..0xC0000000` committed, written and read |
| a code token `0x7C4976D0` in `.data` | its low byte `0xD0`, the VA's; looked up and called natively (43) |
| an own-page token `0x7C5C4000` | looked up and called (42); a data word, a token + 1 and an own token + 4 look up as nothing |
| 9 unmapped words (null, the stack guard, `.stub` read and write, `0x10000000`, a token read, an own token written, the arena past its commit, `0xFFFFFFFC`) | **each faults (SIGSEGV), the signal names exactly that word**, and the probe goes on |
| `address - base` | a window address gives its word; our code (PIE `0x5b78...`, or `-no-pie` `0x401350`) and `malloc`'s block lie outside it |
| the system's map inside the window | 9 ranges, exactly the layout asked for |

Where it runs next (the `Probes` workflow, on a push under
`tools/platform_probe/`): `mac_run.sh` builds it with the linker's
defaults (PIE, the 4 GB `__PAGEZERO`) for ARM64 and for x86-64 under
Rosetta on `macos-15`, and for x86-64 on `macos-15-intel`, writing
`window_<arch>.txt`. **The ARM64 row is the gate of stage A**: the native
case where the low-memory probe is killed. The Android job runs it from
the shell (`window_shell.txt`) and inside the app before and after the
window. Its log lines are prefixed `window-`. A new `linux` job runs it on
`ubuntu-24.04` and `ubuntu-24.04-arm`. The ARM64 runner gives the first
ARM64 run of the stack switch and of a code-word call on any machine (the
Pi's processor; [`platform-probes.md`](platform-probes.md) 5). On a system
with 16 KB pages, the header page holds `.stub`'s first `0x3000` bytes. The
probe says so, and it tests `.stub` at its first whole page (open
question 4).

## 8. Open questions

For WA2:

1. **The token range in the layout**: `0x7C400000..0x7C5D0000` reserved with
   no access, and outside the arena. Is that agreed with the rest of the
   window's plan?
2. **The crash reporter**: subtract the base, then `Bind_VaOf`, so that a
   fault at a token names its VA.
3. **The quicksave's span**: does it hold `.rdata`, and so the two import
   slots that are patched to functions of ours (`game_clock.cpp:98`,
   `sound_sdl.cpp:1258`)? If it does, a load must bind them again. Stage C's
   load across builds needs this answer.
4. **16 KB pages** (ARM64 macOS, Android `ps16k`): `.stub`'s first 12 KB
   share the header's page, so a trap word `0x401000..0x403FFF` read as
   data reads the header and does not fault. Calls do not depend on this
   (the lookup stops them), but a data read of an unbound code word is
   quiet for those 3 pages. Accept it, or make the header page read-only.

For the owner:

5. **`Low32` of a function pointer as a compile error in the based
   build.** This finds every site before a run. It costs a second helper
   for the 7 message sites and the 25 harness keys.
6. **The census rule (shape 8)**: a cast to a function type of a 32-bit
   word that does not go through `CodeFn`, which fails `--check` in the
   based preset. It adds to a check that takes over 15 minutes in CI.

## 9. How the counts were made, and what was not measured

- `python3 tools/width_census.py --counts` (29 s) and `--out` to a scratch
  file: `widen_live` 1,046, `widen_live_fnptr` 472 (by detail: word read
  293, other 123, param 49, code_place 7), `ptr_member_code_table` 26
  (`--list ptr_member:code_table`; the 126 cells summed from its types),
  `low32_func_ours_live` 35, `narrow_func_ours_live` 1, `narrow_call`
  `func_ours` 40, `img_place_Code_live` 625.
- The uses of `Code(` by context, the harness macros, `CodeSlot<` and
  `.Native()`: a comment-stripping regex count over live files under `src/`.
  A context is read from the 160 characters before each match, so a
  borderline site can be counted in the next row. The totals per helper
  name are exact counts of the spelling.
- The bucket rule: `symbols.toml`'s `[[func]]` rows with `impl`, their `pc`
  values.
- The 76 `func_ours` rows: each read at its line.
- **Not measured**: `fnptr_census.py` (its last recorded numbers are
  quoted); the lookup's cost in the game; the probe on macOS and Android
  (the workflow's job); whether `codegen_same.py` holds at 0 differ for
  `CodeFn` spelled as a template rather than a macro.
