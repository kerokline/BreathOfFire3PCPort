# The based image: code words

**Status:** STABLE (merged with stage A as PR #307, 2026-12-01; stages B and C built on it, PRs #312, #315, #316). Proposed 2026-11-30, the wide-image round's stage A, group WA3,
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

## 10. The own table and the lookup, to the line (stage C, WC0-d1)

**Status:** PROPOSED (2026-12-03, the wide-image round's stage C, unit
WC0-d1, on `wide-image/WC0-d1` from `main` `068553b6`). A design to the
line for unit WC1-l (`CodeLookup`, `OwnToken`, `g_own`, the based
`Bind_ImportThunk`, the based `Bind_SelfTest`, `Bind_VaOfFunction` and
`statehash.cpp:496, 787`) and for WC1-g (`exe_host.cpp`'s based
`BindSlots`), so that they write and do not decide
([`wide-image-stage-c.md`](wide-image-stage-c.md) 3, row WC0-d1). Nothing
under `src/` is changed. Each claim cites the line read at `068553b6`; the
measurements are in 10.10. Where this section and sections 2 to 6 differ,
this section is the later decision and 10.9 lists each difference.

### 10.1 The rules, one line each

| # | Rule | Rests on |
|---|---|---|
| 1 | **The own page's index.** Entries `0..15` are the import slots', given by `Bind_ImportThunk(i, target)` on both systems (`0..13` used); entries `16..255` are `OwnToken`'s, in the order of first calls. The word of entry `k` is `(g_table \| kSpanHi) + 16 * k` = `0x7C5C4000 + 16 * k`, so a slot's word is the narrow 64-bit build's thunk word | 2.1; `crash.cpp:120-126`; `bind.cpp:364` (the narrow thunk word); `exe_host_posix.cpp:761` |
| 2 | **Windows `BindSlots`, based** (WC1-g): `exe_host.cpp:526` calls `Bind_ImportThunk(i, reinterpret_cast<const void*>(Resolve(kSlots[i])))` in place of `OwnToken(...)`; the read-back at `:529-536` and the call at `:537-543` stay | 10.2 |
| 3 | **Threads.** `OwnToken` and `Bind_ImportThunk` run on the start-up thread only: no lock; a call from another thread is a `Fatal`. `g_own`'s entries are `std::atomic<const void*>`, stored with release and loaded with acquire, so `CodeLookup` reads them from any thread with no lock | 10.3 |
| 4 | **`CodeLookup` stays out of line**, in `bind.cpp`, with the signature `code_word.h:61` declares | `code_word.h:61, 72, 84, 149`; `field_6.cpp:2279` |
| 5 | **`CodeLookup`'s answers.** Word 0: null. A bound VA's token: its function. The `DirectSoundCreate` thunk's token: `DirectSoundThunk`. A filled own-page entry: its function. The trap `Img(va)` of an unbound VA: `window + word`, the no-access `.stub`, so a call faults there and the reporter names the VA. Any other word: a `Fatal` naming the word | 10.4 |
| 6 | **The bucket table is built at start**, in the based `Mode()`, not generated; `CodeLookup` calls `Mode()` first. `gen_symbols.py`'s `write_bind` gains the bucket rule as a check that fails the build, and writes the same bytes | 10.5 |
| 7 | **`OwnToken(null)` is 0**, as `Low32(nullptr)`; a function already given a token gets the same token; the 241st function is a `Fatal` | 10.6 |
| 8 | **`Bind_ImportThunk` based**: `index < 16`, `target` not null, an entry bound once (the same target again passes); returns entry `index`'s word | 10.6 |
| 9 | **`IsCodeWord` stays as written** (`bind.cpp:278-281`): an own-page word is not a code word, as the narrow build's thunk words and `Low32(&f)` words are not | 10.4 |
| 10 | **`Bind_SelfTest` based**: the lookup in place of the `E9 rel32` read (`:501-505`) and of `Key` (`:486`, `:531`), plus the own page and the bucket table | 10.7 |
| 11 | **`Bind_VaOfFunction(std::uint32_t)` based answers 0**, because no site of the based build can store a function of ours as a word but `OwnCode` (the compile error, `image_base.h:204-206`); `statehash.cpp:787` is unchanged | 10.8 |
| 12 | **`statehash.cpp:496` based**: the data word is an own-page word, `Bind_TableHi() + 16 * ((next() >> 8) % 256)`, the based build's word for a function of ours; the test that it hashes raw (`:499-500`) is unchanged | 10.8 |
| 13 | **A reporter's accessor**: `const void* Bind_OwnEntry(unsigned index)` (based only), the entry or null, for WC2-r (`crash.cpp:120-126`) | 10.6 |

### 10.2 The index rule

Three places in the tree read three ways today:

- `crash.cpp:120-126` names an own-page word "an import slot" for entry
  below 14 and "a function of ours" from there, after 2.1 ("import slots
  `0..13` at `16 * i` ..., then functions of ours from index 16").
- POSIX `BindSlots` (`exe_host_posix.cpp:758-763`) binds slot `i` by
  `Bind_ImportThunk(i, kSlots[i].ours)`; the based `Bind_ImportThunk`
  (`bind.cpp:348-359`) is the stage C `Fatal`, and its comment says the
  slot's word is "`0x7C5C4000 + 16 * index`, the narrow build's thunk place".
- Windows' based `BindSlots` (`exe_host.cpp:523-528`) binds slot `i` by
  `OwnToken(Resolve(kSlots[i]))`. Under rule 1's `OwnToken` the slots would
  take entries 16 to 29, in the order of `kSlots`, and the reporter would
  call each "a function of ours".

**Decided: `Bind_ImportThunk(i, target)` on both systems** (the
recommendation of the stage C doc's row, confirmed). Why: it is the one
form where the slot words are the narrow 64-bit build's words on both
systems (`bind.cpp:364`: `(g_table | kSpanHi) + index * kThunkStride`, with
`g_table` `0x7C000000` whenever the first measured top byte was free); the
reporter's line is right as written; the two `BindSlots` keep one shape
(narrow `exe_host.cpp:558-563` already calls `Bind_ImportThunk`); and the
index is the slot's place in `kSlots`, not a count of earlier calls. The
change in `exe_host.cpp` is the one line `:526`; the read-back at `:533`
already goes through `CodeLookup`. Its comment at `:515-522` ("bound ... in
WA3's own table (OwnToken, code_word.h)") becomes "bound by
`Bind_ImportThunk` to the own page's entry `i`", and the log line at `:544`
stays true.

Entries 14 and 15 stay empty: room for two more slots without moving
`OwnToken`'s first index. `kSlots` has 14 rows on both systems
(`exe_host.cpp:484-499`, `exe_host_posix.cpp:737-752`).

The two slots that a function of ours later takes (`sound_sdl.cpp:1261`
`&Create` into `0x5C4014`; `game_clock.cpp:98` `&SessionTickCount` into
`0x5C407C`; `wav_dump.cpp:746` and `win_main.cpp:199` under developer
switches) get `OwnToken` words from 16, as the narrow build's get
`Low32(&f)`: the slot's word changes there on every build, and the entry
`Bind_ImportThunk` gave stays filled.

### 10.3 Which threads call `OwnToken`

The based ELF has 16 calls to `OwnToken` in 10 objects (the stage C doc
1.1, measured again here: 10.10). Each read at its line:

| Call | Function | When, on which thread |
|---|---|---|
| `sound_sdl.cpp:1261` | `SoundSdl_Start` | step 14 (`exe_host_posix.cpp:913`, `exe_host.cpp:802`), the start-up thread |
| `game_clock.cpp:98` | `GameClock_Inject` | `InjectAll` (`inject_all.cpp:1006`), step 18 |
| `config_text.cpp:418`, `:475` | `ConfigText_Inject` | `inject_all.cpp:1009`, step 18; one function, so one entry |
| `menu_verbs.cpp:141` | `MenuVerbs_Inject` | `inject_all.cpp:1010`, step 18 |
| `menu_frame.cpp:109` | `MenuFrame_Inject` | `inject_all.cpp:1026`, step 18 |
| `yes_no_layout.cpp:368`, `:375`, `:377` | `YesNoLayout_Inject` | `inject_all.cpp:1095`, step 18 |
| `win_main.cpp:199` (one template, four instances) | `PatchImport` from `WinMain_Inject` (`:206-211`), `BOF3X_EXITTRACE` only | `inject_all.cpp:1135`, step 18 |
| `battle_draw.cpp:162` | `BattleDraw_Inject` | `inject_all.cpp:1145`, step 18 |
| `crt_rest.cpp:588` | `CrtRest_Inject` | `inject_all.cpp:2799`, step 18, **and never in the exe host**: the branch tests `!bof3::IsExeHost()` (`crt_rest.cpp:586`) |
| `wav_dump.cpp:746` | `WavDump_Start`, `BOF3X_WAV_DIR` only | step 22 (`exe_host_posix.cpp:941`, `exe_host.cpp:825`), after the self-test's exit at step 20 |

`InjectAll` is called once on each system (`exe_host_posix.cpp:928`,
`exe_host.cpp:814`); each `*_Inject` and `*_Start` above has that one
caller (`grep` of their names over `src/`). Steps 13 to 25 run in order on
one thread, the one that then calls `Game_WinMain`
(`exe_host_posix.cpp:906-955`, `exe_host.cpp:795-834`). The `OwnCode`
calls of `kind2_object.cpp:294`, `object_kinds.cpp:515`, `draw_emit.cpp:220-223`
and `wide_rand.cpp:392-393` are in shadow self-tests, dropped on x86-64
because `WantsShadow` is the constant `false` there (`detour.h:150-151`);
the based objects hold no `OwnToken` relocation for them (10.10).

So **no lock**. The rule is checked, not assumed: `OwnToken` and
`Bind_ImportThunk` keep the `os::ThreadId()` (`os/env.h:38`) of their first
call and a call from another thread is a `Fatal` naming both. Readers are
another matter: the mixer and the music thread may call through a slot's
word (`sound_callees.h`'s `CreateEventA`, `MsgWaitForMultipleObjects`), so
`CodeLookup` may run on any thread. An entry is written once, before its
word is returned, and a reader has the word only after that, so the entry
needs release on the store and acquire on the load, not a lock: both are a
plain `mov` on x86-64, and correct on ARM64 (I75), which a plain `void*`
would not be. `g_ownNext` and the thread number are the writer's alone.

### 10.4 `CodeLookup`

**Out of line**, as `code_word.h:61` declares it. Section 2.2's sketch had
an inline body with an out-of-line miss. Out of line wins for three
reasons: an asm caller needs a symbol (`field_6.cpp:2279`,
`Scenario_CodeLookup`, called from the naked `Scenario_CallA` / `CallB`
halves at `:2293`); the 4,282 call sites in 487 objects (stage C doc 1.1)
would each hold the body and the tables' addresses; and the bucket table
and `g_own` stay private to `bind.cpp`, as `kBind` is
(`bind.gen.h`: "Included by src/hook/bind.cpp only"). Its cost is a
measurement in stage C, not a gate (the stage C doc 7, call 5).

The body, in this order (all in `bind.cpp`'s based part):

```
// The native function a code word names, or null (a miss); no Fatal. Mode()
// first: it builds the bucket table on the first use (10.5).
const void* Lookup(std::uint32_t word) {
    Mode();
    const std::uint32_t off = word - (g_table | kSpanLo);
    if (off < kSpan) {                                          // the token range
        const unsigned r = g_bucketRow[off >> 4];               // row + 1, 0 for none
        if (r && kBind[r - 1].va == (word & 0xFFFFFFu)) return kBind[r - 1].ours;
        if ((word & 0xFFFFFFu) == kDirectSoundThunk) return reinterpret_cast<const void*>(&DirectSoundThunk);
        return nullptr;
    }
    if (off - kSpan < kOwnBytes)                                // the own page
        return (off & (kOwnStride - 1)) ? nullptr : g_own[(off - kSpan) / kOwnStride].load(std::memory_order_acquire);
    if (word - Img(image::kCodeLo) < kSpan) return Wide(const void*, word);   // the trap: .stub, no access
    return nullptr;
}

void* CodeLookup(std::uint32_t word) {
    if (const void* f = Lookup(word)) return const_cast<void*>(f);
    if (word == 0) return nullptr;
    CodeMiss(word);   // [[noreturn]], out of line: a Fatal naming the word
}
```

- **Word 0 gives null**, as the narrow builds' cast does and as
  `CodeSlot32::Native` already does before it calls (`code_word.h:149`).
  A call through it faults at 0 on every build.
- **The trap gives `window + word`, not a `Fatal`.** `Code(va)` of an
  unbound VA returns the trap `Img(va)` and counts it (`bind.cpp:261-266`,
  `Miss`), and such words are converted to function pointers without a
  call: at namespace scope, before `main` (`battle_3.cpp:446-449`
  `kOriginals`, `Fn<F1>(::bof3::Code(kPrevTarget.v))`). A narrow 64-bit
  gate run logged "23 distinct VAs a table placed with no function of ours
  (23 times)" (10.10). A lookup that stopped on the trap would stop the
  based start where the narrow one runs. `window + word` lies in the
  window's `.stub`, no access (2.1, step 10 `TrapStub`), so a call faults
  there and the reporter names the VA as the trap (`crash.cpp:102-109`), as
  the narrow build's call faults on its `.stub`. Code words 5's "a call
  through an unbound word stops in `CodeMiss` before the call" does not
  hold for the trap, by this rule; it holds for every other word.
- **The `DirectSoundCreate` thunk** (`bind.cpp:38`, `0x5ACBBC`) has no row
  in `kBind`, and `DirectSoundThunk` is in `bind.cpp`'s anonymous
  namespace, so a generator could not name it. It is tested on the bucket
  miss path only, so a hit costs nothing for it. Its bucket holds no bound
  VA (10.10).
- **`CodeMiss(word)`** says which kind of word it was: a token with no
  bound VA (`word & 0xFFFFFF`, `Bind_FuncName`'s name and offset); an
  own-page word, its entry, and "not 16-aligned" or "no function bound to
  it"; or "no code word: not a token, not the own page, not the trap". Each
  message names `docs/based-image-code-words.md` 10.4.
- **`IsCodeWord` is not widened to the own page**, though 2.3's table says
  "plus the own page". The narrow build's `IsCodeWord` is `Bind_VaOf(w) != 0`
  (`bind.cpp:278-281`), false for a slot's thunk word (its VA
  `0x5C4000 + 16 * i` is no row, and `0x5C4000` is past every bound VA:
  10.10) and for `Low32(&f)`. Its 19 callers are the dispatchers' table
  checks (`effect_kind_06.cpp:84` and the others), which must refuse a word
  a Capcom table should not hold. Widening it would make the based build
  accept what the narrow one refuses.

### 10.5 The bucket table: built at start

`g_bucketRow`: `std::uint16_t[(kSpanHi - kSpanLo) / 16]`, 115,456 entries,
230,912 bytes of `.bss`, row index + 1 (0: no row). The highest value is
`kRows + 1` = 10,089, which fits 16 bits.

It is built in the based `Mode()` (`bind.cpp:197-204`) on its first call,
beside `g_table` and `g_measured`: for each row, the row's VA must lie in
`kSpanLo..kSpanHi` and its bucket must be empty, or a `Fatal` naming the
two rows. `Mode()` is reached before any token exists: every maker of a
token calls it (`Code`, `CodeToCall`, `Bind_Word` through `PlaceOf` /
`PlaceAt`... and now `OwnToken`, `Bind_ImportThunk`), and `CodeLookup`
calls it first, so the order of the namespace-scope initialisers does not
matter. Those run on one thread before `main`, so the build needs no lock.
`kBind` is filled by the loader's relocations before any initialiser runs
(it is static data, `bind.gen.h`'s comment). A `Fatal` before `main` is
already what the narrow `Mode()` does (`bind.cpp:220-221`).

**Not generated**, though 2.2 and the stage C doc's row WC1-l say so. Why:

- A generated table needs a new output of the custom command at
  `CMakeLists.txt:89-105` (its `OUTPUT` list, and a flag or a file), and
  `CMakeLists.txt` is WC1-e's file in wave C1. Built at start, WC1-l
  changes no build file.
- `bind.gen.h` stays byte for byte as before on every build, with no
  `#if` in a generated header and no second header for the based tree.
- The literal would be 404,478 bytes of text to compile into `bind.cpp`
  (10.10).
- The constant-initialisation that 2.2 asked of a generated table (the
  namespace-scope tables call through `Code()` before `main`; 2.2's cite,
  `image_base.h:219`, is now `Low32`'s line) is had by building it inside
  `Mode()`.

What it costs: a 10,088-row loop at the first `Code()`; and a load of
`g_mode` and one branch in each lookup. The bucket rule's failure would come
at start rather than at build. So `gen_symbols.py`'s `write_bind`
(`tools/gen_symbols.py:357-362`, beside its ascending check) gains the same
test, "no two rows in one 16-byte bucket", as a `fail(...)` naming the two
rows: a `symbols.toml` change that breaks the rule fails the build, and
the generated bytes do not change.

### 10.6 `g_own`, `OwnToken`, `Bind_ImportThunk`, the accessor

In `bind.cpp`, based only:

```
constexpr std::uint32_t kOwnBytes = 0x1000;            // the narrow build's kThunkBytes (bind.cpp:89)
constexpr unsigned kOwnStride = 16, kOwnEntries = kOwnBytes / kOwnStride;   // 256
constexpr unsigned kOwnFirst = 16;                     // entries 0..15: the import slots
std::atomic<const void*> g_own[kOwnEntries];           // C++20: constant-initialised to null
unsigned g_ownNext = kOwnFirst;
std::uint32_t g_ownThread = 0;                         // os::ThreadId() of the first writer
std::uint32_t OwnWord(unsigned k) { return (g_table | kSpanHi) + kOwnStride * k; }
```

- **`OwnToken(f)`**: null gives 0. Else `Mode()`, the thread check, then
  entries `kOwnFirst .. g_ownNext - 1` searched for `f` (at most 240,
  start-up only); found, its word. Else, with `g_ownNext == kOwnEntries`, a
  `Fatal` ("the own page is full: 240 functions of ours", naming `f`);
  else the entry stored (release), `g_ownNext` raised, its word returned.
  The search does not look at entries `0..15`: a slot's function and an
  `OwnCode` function are different functions on both systems today (the
  POSIX `Slot*` functions and Windows' are never `OwnCode`'s arguments).
- **`Bind_ImportThunk(index, target)`** (replacing `bind.cpp:348-359`):
  `Mode()`, the thread check; `index >= kOwnFirst` is a `Fatal` (the
  narrow form's bound is `kThunks`, 256, `bind.cpp:363`); a null `target`
  is a `Fatal`; an entry already bound to another target is a `Fatal`
  ("bound twice"); then the store (release) and `OwnWord(index)`. The
  declaration (`bind.h:98-107`) is unchanged; its comment gains the based
  case.
- **`Bind_OwnEntry(index)`** (new, `bind.h`, based only): the entry
  (acquire), or null past 255. For the reporter (WC2-r), which today names
  the entry and kind only (`crash.cpp:121-126`); it is safe in a signal
  handler, a load.

Capacity: the based ELF's calls name at most 14 distinct functions
(`config_text.cpp`'s two calls are one function; `crt_rest.cpp:588` never
runs there), against 240.

### 10.7 `Bind_SelfTest` in the based build

`Bind_SelfTest` (`bind.cpp:471-542`) runs at the end of `InjectAll`
(`detour.cpp:452` `Bind_Report`, `bind.cpp:468`), after steps 13 and 14 and
every `Inject`'s `OwnToken`. What reads memory or narrows a function of
ours, and what replaces it:

| Line | Today | Based |
|---|---|---|
| `:486` | `Bind_VaOf(Key(r.ours)) != 0`: our function's own address is not a code place | dropped: no word can hold it (rule 11). In its place, `Lookup(PlaceAt(r.va)) != r.ours` is a `Fatal` ("does not look up as its row") |
| `:490-495` | `Code`, `CodeToCall`, `CodePlace`, `IsCodeWord` of the place: values | unchanged |
| `:496-500` | `Bind_VaOf` of the place, `+ 1`, `+ 4`: values | unchanged |
| `:501-505` | reads the row's `E9 rel32` through `Wide(...)`, expects it to reach `Key(r.ours)` | replaced: `Lookup(expect + 1)` and `Lookup(expect + 4)` null (no two rows are closer than 11 bytes: 10.10; not `+ 15`, which can be the next row's VA). This read faults today on the closed token range under `BOF3X_SELFTEST_ONLY` (the stage C doc 1.2) |
| `:508-514` | the gaps: `Bind_Ours`, `Bind_Word`: values | unchanged |
| `:525-528` | data and the trap not code words; slot `0x5C4014` read through `Wide`: the window's `.rdata`, mapped | unchanged |
| `:529-531` | the thunk's place; `Bind_VaOf(Key(&DirectSoundThunk))` | `Key` dropped; `Lookup(PlaceAt(kDirectSoundThunk)) == &DirectSoundThunk` in its place |
| new | - | the bucket table: the count of non-zero buckets equals `kRows`, and each row's bucket holds that row (the first loop can test it per row) |
| new | - | the trap: `Lookup(Img(kBind[0].va + 1))` is `window + word` (`Wide(const void*, ...)`), not null |
| new | - | the own page: entries `0..15` filled from 0 without a gap, at least one (the slots are bound by step 13); entries `g_ownNext..255` null; for each filled entry `k`, `Lookup(OwnWord(k))` is the entry, `Lookup(OwnWord(k) + 4)` null, `Bind_VaOf(OwnWord(k))` 0 and `IsCodeWord(OwnWord(k))` false (rule 9); for each `k >= 16`, `OwnToken(entry k)` is `OwnWord(k)` and `g_ownNext` does not move; `OwnToken(nullptr)` is 0; `Lookup(OwnWord(g_ownNext))` null when the page is not full; `Lookup(0)` null |

The closing log line (`:537-541`) says "placed (as its own jump, the VA
under a top byte)"; the based line says "looked up (a token, no row), the
bucket table N buckets, the own page S slots and F functions of ours".
`Bind_Report`'s line at `:424-427` ("their places jumps at") gains the same
based wording. A self-test that calls through a miss to see the `Fatal` is
not possible in a self-test; `Lookup`, the non-`Fatal` half, is what makes
the misses testable.

### 10.8 `Bind_VaOfFunction(std::uint32_t)` and the state hash

- **`Bind_VaOfFunction(std::uint32_t)`** (`bind.cpp:305-321`, `Key` at
  `:313, :319, :320`): the based body is `return 0;` with its reason in a
  comment, and `:305-321` move under `#if !defined(BOF3X_BASED)`. The
  question it answers is "is this word our function's own address, stored
  without `Code()`" (`statehash.cpp:765-773`). In the based build a function
  of ours becomes a word only through `OwnCode`, and `Low32` of a function
  pointer does not compile (`image_base.h:204-206`), so no site can store
  one. This is the reason, not the height of our code: under call 4's other
  answer (the DLL at a fixed `0x10000000`, the stage C doc 7) a data word
  could equal one of our addresses, and it would still not be a code word of
  ours. This is not a stub (CLAUDE.md rule 4): it is the full answer to the
  question in that build. Its one caller is `statehash.cpp:787`
  (`grep Bind_VaOfFunction src`; `snapshot.cpp:890` calls the native form,
  `bind.cpp:323-341`).
- **The code-word watch** (`statehash.cpp:774-800`) needs no change. Its
  first branch (`:784-786`, a value in the token range that is not a bound
  VA's token) holds in the based build as written (`Bind_TableLo/Hi`,
  `Bind_VaOf`: values). Its second branch (`:787`) answers 0. An own-page
  word lies at or past `Bind_TableHi()`, outside `[lo, hi)`, and reaches
  `continue`, as the narrow build's thunk words and `Low32(&f)` words do
  (neither is a bound row).
- **The self-test's case (a)** (`statehash.cpp:493-500`): today a data word
  equal to `Low32(Bind_Ours(row))`, which is a `Fatal` in the based build
  (`Bind_Ours` lies outside the window; `Low32` of a `const void*` is the
  run-time check, `image_base.h:207-215`). Code words 6.1 called the case
  moot. **Kept, with the based build's word for a function of ours**: under
  `BOF3X_BASED`, `w = Bind_TableHi() + 16 * ((next() >> 8) % 256)`, an
  own-page word. The test that the page hashes as its raw bytes (`:499-500`)
  is then the based build's question: an own-page word has no VA
  (`Bind_VaOf` 0), so the hash must not rename it. `Bind_TableHi()` is set
  (`Mode()` has run since the first `Code()`), and no entry need be filled:
  the hash reads values. The comment at `:479-487` gains the based case.
  Case (b) (`:501-534`) reads values only and is unchanged.

### 10.9 Where this section, the code and the earlier sections disagree

| Where | It says | Decided here |
|---|---|---|
| 2.2, third bullet | entries `0..13` "filled by `BindSlots` in place of `Bind_ImportThunk`" | filled by `Bind_ImportThunk`, which `BindSlots` calls (rule 1) |
| `exe_host.cpp:515-528` (code) | Windows' based slots through `OwnToken`, so at entries 16..29 | `Bind_ImportThunk(i, ...)`; disagrees with `crash.cpp:121-126` and 2.1 today |
| 2.2's sketch | `CodeTarget` inline, `CodeMiss` out of line | `CodeLookup` out of line, as `code_word.h:61` already declares |
| 2.2, first bullet; the stage C doc's WC1-l row | `kBucketRow` generated by `gen_symbols.py`, `constexpr` | built at start in `Mode()`; the generator only checks the rule (10.5) |
| 2.2, first bullet | `image_base.h:219` as the namespace-scope call's cite | that line is now `Low32`'s; the example is `battle_3.cpp:446-449` |
| 2.2, first bullet | the thunk VA "is one more row" | a test on the bucket miss path; `kBind` has no row for it |
| 2.2, last bullet; 5 | a miss, the trap included, is a `Fatal` before the call | the trap gives `window + word` and faults at the call; other misses are the `Fatal` |
| 2.3, `IsCodeWord` row | "plus the own page" | not widened (`bind.cpp:278-281` as written) |
| 6.1, `Tools` row | `statehash.cpp:496`'s case "moot" | kept with own-page words |
| the stage C doc, R11 | the 16 sites run in steps 13, 14, 18 | and `wav_dump.cpp:746` at step 22, the same thread; `crt_rest.cpp:588` never in the exe host |
| the stage C doc, row WC0-d1 | `Bind_VaOfFunction(std::uint32_t)`: "no word can equal a native address: 0" | 0, by the compile error, not by the address (10.8) |

Not this unit's files, found on the way, for the coordinator:

- **`exe_host_posix.cpp:585-586` and `:789-792`** (WC1-x's file): the
  comment and the log line say "14-byte thunks" in the based build too,
  where the slots hold own-page words.
- **The generated callers of Capcom's 9 unbound functions bypass
  `CodeFn`**: `tools/gen_symbols.py:577` writes
  `#define Mp3_Create (reinterpret_cast<...>(::bof3::Code(0x5adf00)))` (and
  `Crt_GetPtd`, 7 more `Mp3_*`), and `:593` `Original<F, Va>::operator F()`
  casts `Code(Va)` the same way. In the based build that is a native pointer
  equal to the word, outside the window, not the window's `.stub`; a call
  faults at a native address the reporter does not name as the trap. They
  are used at namespace scope (`sound.cpp:326-329` `kOriginals`). Spelled
  `CodeFn(T, ::bof3::Code(va))` they reach rule 5's trap answer. It is
  `gen_symbols.py`, WC1-l's file; it changes `symbols.gen.h`'s bytes (not
  `bind.gen.h`'s), so `codegen_same.py` on i686 is its gate. `--no-bare-code`
  did not count them: the census does not read the generated header (not
  checked beyond its count of 0).

### 10.10 How it was measured, and what was not

- **The 16 calls**: the WSL, `~/src/sb2-wb5c/build-linux-x86_64-based`
  (stage B's WB5c tree, `21499eea`; `git diff --stat 21499eea 068553b6 --
  src` is `labels.cpp`, `os/placed.h`, `os/win32/placed.cpp` only), `objdump
  -r` of every object, lines naming `OwnToken`: `menu_frame` 1,
  `menu_verbs` 1, `yes_no_layout` 3, `battle_draw` 1, `game_clock` 1,
  `win_main` 4, `crt_rest` 1, `config_text` 2, `sound_sdl` 1, `wav_dump` 1.
  `kind2_object.cpp.o` and `object_kinds.cpp.o` are in the tree and hold
  none (`nm -C` of `kind2_object.cpp.o`: `Kind2Object_Inject` and no
  `SelfTest`).
- **The bucket rule and the table's size**: `python -I
  D:\bof3x-runs\sc\wc0d1-scratch\buckets.py symbols.toml` (a scratch
  script, not in the repo) at `068553b6`: 10,100 `[[func]]` rows, 10,088
  with `impl`, all in `0x401000..0x5C4000`; at most 1 VA in any 16-byte and
  any 8-byte bucket; the thunk `0x5ACBBC`'s bucket holds no bound VA;
  smallest gap 11; 115,456 buckets, 230,912 bytes; the generated literal (16
  numbers a line) 404,478 bytes. Of the 12 rows without `impl`, 9 have a
  signature and so a macro (`Crt_GetPtd`, 8 `Mp3_*`).
- **The trap words a table places**: `D:\bof3x-runs\sb2\gate5\exe64.log`
  (stage B's gate, the narrow 64-bit exe host): "23 distinct VAs a table
  placed with no function of ours (23 times)", the first three `Mp3_Create`,
  `Mp3_MemoryIo`, `Mp3_SetIo`.
- **Not verified**: nothing was built or run for this section. That
  `std::atomic<const void*>` arrays compile to plain moves and are
  constant-initialised under the toolchains here (by the C++20 rule, not
  by a compile); the bucket build's time at start; that no site converts a
  word other than 0 or the trap without calling it (a `Fatal` there would
  come at the conversion): the searched patterns (`= CodeFn(`, `=
  CodeTarget(`, null tests of either) found none, which is not every
  spelling; whether the mixer thread does call through a slot's word in the
  based build (the reason for the acquire load; harmless if not); the
  Windows half (`exe_host.cpp`) by reading only.
