# The based image: the census (WA1)

**Status:** STABLE for stage A (verified 2026-11-30, at `origin/main`
`3cfbe61d`, branch `wide-image/WA1`). Group WA1 of
[`wide-image-round.md`](wide-image-round.md) section 4, road (B). Nothing in
`src/` is changed. Every number below comes from `tools/width_census.py`
over our own source; nothing was built or run.

Under road (B) a word becomes an address by `base + word`, and an address
becomes a word by `address - base`, checked against a 4 GB window placed
anywhere. This census says, for each place where a word and an address meet,
what lies on the other side. It lists the objects of ours that a word holds
and gives each a verdict.

## 0. What was run

```
python3 tools/width_census.py --counts         # the 64-bit round's counts, unchanged
python3 tools/width_census.py --based          # the based view: writes the two files below
python3 tools/width_census.py --check-based    # the gate for stage B (not in CI yet)
```

| File | What |
|---|---|
| `analysis/based_census.tsv` | 10,183 rows: every live crossing of the window, with `spelling`, `side` and `verdict`; every `std::uintptr_t` spelling, read |
| `analysis/based_verdicts.tsv` | 343 rows read by hand: the object, the verdict, the reason |
| `analysis/based_code_words.tsv` | 77 rows: every function of ours narrowed into a word, for WA3 |

The default output (`analysis/width_census.tsv`) and `--check` did not
change: a rerun gives the committed file byte for byte.

## 1. The counts of the round doc's section 1, reproduced

The round doc counted at `0aea87ac`. This tree is `3cfbe61d`, after PR 302.

| Section 1 | Then | Now | Note |
|---|---|---|---|
| widenings | 1,046 in 490 files | 1,046 in 490 files | same |
| of them: word read / param / `Img()` / code place / other | 364 / 362 / 94 / 30 / 196 | 364 / 362 / 94 / 30 / 196 | same |
| `Low32(p)` | 745 in 474 files | 735 in 472 files, census | 745 is a `grep`: it counts comments and the two definitions. The census blanks comments |
| `LowBlock` | 4 | 2 calls, both missed by the census | `::bof3::LowBlock(` (crt_rest.cpp:416, 424): the census's `low32` regex refuses a name after `:`. Both are the heap |
| generated pointer members | 111 | 111 | same |
| narrowed: image / image_local / ours / code / pool / system / crt / heap / unread | 829 / 537 / 67+3 / 40+1 / 15 / 5+2 / 2 / 1 / 43+3 | the same | same rows |
| `std::uintptr_t` spelled | 1,337 in 527 files | 1,337 in 527 files | same |
| `%p` and `%08X` | 528: 394 / 111 / 23 | 537: 394 / 120 / 23 | PR 302 added nine `%p` lines (commit `c104eb8d`; `git show 0aea87ac:analysis/width_census.tsv`) |

**One gap in section 1.** Its "what the narrowed address is" row counts the
`narrow` and `narrow_call` rows only (1,548). It leaves out the 355 direct
`Low32(x)` calls that are not a helper's body (`low32` rows). Of those, 98
are objects of ours, 35 functions of ours, 25 unread, 5 system, 1 the C
run time. So the rows to read were 255, not 87. All 255 are read (section 4).

## 2. The widening spellings found

The census saw two spellings. A search over every live file for each way
C++ turns an integer into a pointer found the following. Counts are rows of
`analysis/based_census.tsv` (`#count` lines).

| Spelling | Rows | What | Under (B) |
|---|---|---|---|
| `cast_uptr`: `reinterpret_cast<T>(static_cast<std::uintptr_t>(w))` | 1,020 | known | to `Wide` |
| `cast_place`: `reinterpret_cast<T>(::bof3::Img/Code...(...))` | 26 | known | to `Wide` |
| `uptr_var`: `reinterpret_cast<T*>(x)`, `x` a `std::uintptr_t` | 20 | **new**: the zero-extension happened earlier, at a call or an assignment | 2 carry a word (task_census.cpp:57 `Native`, called with `Img(...)`; exe_host_posix.cpp:111 `AtU`, called with the window's constants). 18 are round trips of a native address |
| `intptr`: through `std::intptr_t` | 3 | **new** | the launcher's ImGui ids (ui_imgui.cpp:1222, 1239, 1468): no address |
| `int_literal`: `reinterpret_cast<void*>(1)`, `(int*)0x10` | 3 | **new** | no address (sound_sdl.cpp:1034; the crash test's fault, crash_posix.cpp:295, crash_win32.cpp:174) |
| C-style `(T*)(uintptr_t)w`, `(T*)Img(...)` | 0 | searched | the nine C-style pointer casts in live files all cast pointers for `%p` |
| `std::bit_cast<T*>` | 0 | searched | the 96 `bit_cast`s are floats and ints |
| `memcpy` into a pointer | 8 | searched | each reads a COM object's vtable pointer out of an object of ours, at the native width: no word |
| a union, an alias's functional cast `P(w)` | 0 | searched | |
| **helper and macro uses** | 5,081 uses of 88 helpers | **new as a count** | a one-line helper or macro whose body is a `cast_uptr` row (`Mem(w)`, `At(w)`, `Ptr(cell)`, `Widen<T>(w)`, the harnesses' `AH_AT` / `MH_WORD`...). The body is one row; the uses are where words become addresses. 1,051 are code (the `*_AT` / `*_WORD` calls), 4,030 data. WB1 rewrites the body; the uses keep their spelling |
| `Slot32<T>::Native()` | 1 row (slot32.h:64) | known | the 111 generated slots; WB2 |

**Two widenings are not addresses at all** (`side` `not_address`): the SDL
window id kept as `Game_Hwnd` (game_window_other.cpp:56), and a
`GetProcAddress` ordinal (exe_host.cpp:421). A blind `base + word` there is a
defect. With the six `intptr` and `int_literal` rows, eight widenings must
stay casts. The tool keeps them in `NOT_ADDRESS`.

**Narrowings the census did not see:**

| Spelling | Rows | What |
|---|---|---|
| `slot_store`: a store into a generated slot, `Snd_Device = p` | 767 (40 null) | narrowed by `Slot32::operator=` (slot32.h:89): one `low32` row stood for all of them. 662 store an image place; 64 store an object of ours, a system object or the heap, each read |
| `two_step`: `static_cast<std::uint32_t>(x)`, `x` a `std::uintptr_t` | 23 | a narrowing with no `Low32`: **silent under (B)**. mp3.cpp:119 (the decoder's frame word), gpu_2.cpp:198 (the ordering table's links), crash.cpp:133 and crash_posix.cpp:386 (a VA from `at - ImageBase()`), the start-up's scans |
| a checked helper of its own | 1 | stackwatch_win32.cpp:70-81 |

## 3. What lies on the other side

`side` per row (`analysis/based_census.tsv`):

| Class | Rows | image | heap | ours | code | system | word | not_address | native |
|---|---|---|---|---|---|---|---|---|---|
| widen | 1,046 | 94 | | | 495 | | 455 | 2 | |
| widen_alt | 26 | | | | | | 2 | 6 | 18 |
| widen_use | 5,081 | | | | 1,051 | | 4,030 | | |
| narrow + narrow_call + low32 | 1,903 | 1,576 | 5 | 171 | 77 | 12 | | | |
| slot_store | 767 | 662 | 13 | 43 | | 9 | | | |

The narrowings' sides are after the reading: 62 rows the census left
unread are now move, never, door or open, and 4 image, 4 heap and 1 code
from the same reading (section 4). The other 40 `slot_store` rows store null.

A `word` widening names whatever the word names. It is right under (B) when
every narrowing that made such a word is right. So the narrowings carry the
work: the verdicts of section 4 are what makes the 4,485 `word` rows right.

## 4. The verdicts

343 rows are read by hand: every narrowing whose other side is an object of
ours, a system object, the heap or unread; every `slot_store` of something
other than the image; every `two_step`. `analysis/based_verdicts.tsv` gives
each the object, the verdict and the reason. `--check-based` fails if one
has none.

| Verdict | Rows | Meaning |
|---|---|---|
| move | 87 | the object moves into the window: allocated there at start |
| handle | 22 | the word becomes an index or a value, never `base + word` |
| never | 206 | the word never reaches the game |
| heap | 14 | resolved: a block of the game heap |
| image | 7 | resolved: the image after all (a census misreading) |
| open | 4 | WA2 decides |
| door | 2 | a helper's body (`Low32` itself, `Slot32::operator=`) |
| code | 1 | a code word the census read as unread (wav_dump.cpp:568) |

The counts are the TSV's column (`awk -F'\t' '{print $(NF-1)}'`, 2026-12-01). A first draft of this table said 21 and 207, and 77 shadow-only rows; the TSV is the record.

Of section 1's own sets: the 70 objects of ours are 7 move, 60 never, 3
image. The 7 system objects are 7 never. The 2 run-time ones are the heap.
The 46 unread are 36 move, 3 heap, 3 image, 3 never, 1 door.

### 4.1 Move into the window

| Object | Where it is made | Hard case |
|---|---|---|
| the render shim's four COM singletons `g_dd`, `g_device`, `g_viewport`, `g_material` | render_shim.cpp:136-139 | **yes: statics the game holds in image words** (`Dd_DirectDraw`, `D3d_Device`...) |
| every render Surface and its pixels | `LowAlloc`, render_shim.cpp:69, 1178, 1207, 1220 | no, but `LowAlloc` is `calloc` on Windows (render_shim.cpp:70): it must take the window heap |
| the sound device `g_device` and the buffer pool `g_pool` | sound_sdl.cpp:220-221 | **yes: statics** (`Snd_Device`, `Music_Buffer`, the bank entries) |
| the moved system message pool (DIV-0007) | msg_pool.cpp:84 | **yes: a static**; `Msg_SystemPtr` hands out places in it and the queue keeps them |
| the battle messages' rooms `g_messages` | battle_text.cpp:44 | **yes**: the image's pointer table holds them |
| the Config screen's rooms `g_ctrl`, `g_labels` | config_text.cpp:72, 77 | **yes** |
| the pause screen's rooms `g_text` | pause_text.cpp:53 | **yes** |
| the particle rooms `g_particles`, `g_pixels` | effect_kind_43.cpp:149, effect_kind_a0.cpp:207 | **yes**: `Particles()` hands the game their word |
| DIV-0010's far-edge table `g_far` | sprt_draw.cpp:81 | **yes**, through the word `g_far_base` |
| the `.rdata` copies `kCopies` | rdata_consts.h:130 | **yes: a `constexpr` table**. `rdata::Const` turns a VA into its copy's word. Or WA2 places the copies at the image's own `.rdata` place |
| the extra map layer `g_extra` | map_rim.cpp:32 | **yes**: the game keeps words into it (gfx_snapshot.cpp:492-494 rebases them) |
| an mp3 `Decoder` | `new Decoder()`, mp3.cpp:109 | no: take it from the window heap. The game reads its frame word at +0x14 |
| the staff roll's text `g_roll_text` | a `std::vector`, scena_sc15.cpp:204 | no |
| the self-tests' objects in bof3x.exe: snapshot.cpp's stand-in arena, `kTextA`/`kTextB`, `g_test_warp_page`; sound_sdl.cpp's `fmt_*`; `sound_snapshot::SelfTest`'s stand-ins | snapshot.cpp:2189-2191, sound_sdl.cpp:1022, 1119, 1160, sound_ours.cpp:1328 | no: test objects, but the tests run under `BOF3X_SELFTEST_ONLY` |

**The hard case is common.** Ten of the fourteen rows of this table
are statics or a `constexpr` table. A static cannot be placed in the
window by the linker. Each becomes a pointer to a block the start-up takes
from the window, or the window maps our data there. That is WA2's choice.

### 4.2 Handle

| Object | Rows | What reads it |
|---|---|---|
| a `FileToken` (`File_Slots`, `Music_File`) | 7 | on x86-64 the token is already the address of a slot of a table of ours (file_token.h, D412). Under (B) it becomes the slot's index. Reader: `FileOfToken` |
| a DirectInput object of the system's (`DInput_*`, Windows) | 6 | an index into a table of ours. Readers: d_input.cpp, pad_read.cpp |
| `Music_Events` (an event of ours) | 5 | the music thread; kept as a value |
| `Game_Hwnd`: an SDL window id (Linux), an HWND (Windows) | 3 | already values; their widening must stay a cast |
| `Game_HInstance` | 1 | handed back to Windows only (shell.cpp:135) |

### 4.3 Never reaches a word

- **97 switches of ours patched through `PatchBytes`.** The word is
  `PatchBytes`' address argument, widened again at once
  (detour.cpp:262-263). No one keeps it. Under (B) `Low32` would stop on
  each. WB3 gives `PatchBytes` an overload on a native address.
- **76 shadow-only rows**: the four harnesses, `frame_callees`, `field_frame`,
  `draw_pass`'s stubs, `sound_sp`'s and the shadow sound self-tests, the
  `Id()` keys of three shadow logs. `BOF3X_SHADOW` is a Fatal in bof3x.exe
  (exe_host.cpp:90), and on x86-64 `WantsShadow` is a constant false
  (detour.h:128).
- **20 diagnostics**, and 13 more of the same kind: a narrowed address
  printed or compared, or a region walk at start-up. They still need a
  rewrite: under (B) a `Low32` there traps, and a `two_step` there prints a
  wrong VA in silence (crash.cpp:133, crash_posix.cpp:386).

### 4.4 Open (for WA2)

- `ImageBase()` on x86-64 Windows is the executable's base, narrowed
  (image_base.h:87, host_win32.cpp:24). Under (B) the executable lies
  outside the window. What is `ImageBase()`?
- `Gpu_ClearOTagR` narrows its ordering table's links with a bare cast
  (gpu_2.cpp:198). Silent under (B). WB1 must route it through `Low32`.

## 5. The `std::uintptr_t` spellings

| Reading | Rows | Rule |
|---|---|---|
| word | 1,020 | the `static_cast<std::uintptr_t>` of a `cast_uptr` widening |
| address | 158 | `reinterpret_cast<std::uintptr_t>(p)`, a native slot, a declaration that holds a register, a stack word, a module or region bound (in src/hook, src/os and src/common: 57 read by hand) |
| integer | 90 | `sizeof`, an offset, a count, a functional cast, a template argument |
| param | 69 | a parameter: what it holds is its callers' (8 are a game function type's, menu_list.cpp:990) |

## 6. The check

`--check-based` fails on two things:

1. a live bare widening, in any spelling of section 2, that the committed
   `analysis/based_census.tsv` does not list (keyed by class, spelling, file,
   token and the line's text, not the line number);
2. a crossing of section 4 with no row in `analysis/based_verdicts.tsv`.

Tried: with one row taken out of a copy of the census, it names that row
(game_window_other.cpp:56). It is not in CI. Stage B rewrites the
widenings to `Wide`; then the census is regenerated, the bare rows fall to
the eight `not_address` ones and the `native` round trips, and stage D wires
the check in.

## 7. The code words (WA3's input)

`analysis/based_code_words.tsv`: 77 rows, each with a note. 76 are the
census's function-of-ours narrowings (40 + 1 + 35), and one is wav_dump.cpp:568.

| Note | Rows |
|---|---|
| shadow only (harness stand-ins, clones' code copies, a shadow log) | 32 |
| diagnostic (self-tests comparing places, a printed return address) | 7 |
| a return address kept as a word (a log, a resume point: msg_box.cpp:1433) | 6 |
| misread, an image record (event_cond.cpp:453, world_map_ours.cpp:401) | 2 |
| hosted only (detour.cpp:332) | 1 |
| a hook of ours put into an image slot (wav_dump.cpp:568) | 1 |
| the rest: the game's code words in a based run | 28 |

The 28 include the bind table (bind.cpp:144, 292-299), `Create` written into
an import slot (sound_sdl.cpp:1258), our draw functions patched into operands
(`ConfigText_DrawSelected`, `Menu_DrawFrame`, `YesNo_Line`...), and two stand-in
tables (draw_emit.cpp:220-223, wide_rand.cpp:392-393). The 1,051 code-side
helper uses and 495 code-side widenings of section 3 are the other end.

## 8. For WA2 to decide

1. **Statics in the window.** Ten hard cases (4.1). A block per object
   from the window at start, or our data section mapped inside the window.
2. **`ImageBase()` and the executable's base on Windows** (4.4).
3. **`PatchBytes` on a switch of ours**: an overload (WB3), so 97 words
   vanish.
4. **The two-step narrowings** (23 rows): each a `Low32`, or a native
   computation, in WB1/WB5. They do not trap.
5. **The eight non-address widenings** stay casts; `Wide` must not take them.
6. **System objects held in words** (DirectInput on Windows): a handle table.
7. **The quicksave's build lines** record a module base (snapshot.cpp:412):
   what it says under (B).

## 9. Not verified

- The verdicts are a reading of the source, not a run. Nothing was built.
- "Shadow only" rests on `BOF3X_SHADOW` being refused in bof3x.exe
  (exe_host.cpp:90) and on the 64-bit builds being bof3x.exe alone. A row
  gated by a function name the tool could not see was read by its file and
  line range (music_seq.cpp's self-test, 795-1160).
- The search for spellings is by pattern. A widening hidden inside a template
  the patterns do not open, or inside an `asm` block, would be missed. The
  23 x86-64 `asm` blocks are WB5's.
- The `uintptr_t` readings of src/hook, src/os and src/common were read in a
  batch, not one by one against each caller.
- The helper uses (5,081) are counted by name in the helper's file and the
  files that include it. A helper name reused by another file's own function
  of the same name is counted there once each.
