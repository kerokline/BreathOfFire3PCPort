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

**Two widenings are not addresses at all** (`side` `value_in_pointer`): the SDL
window id kept as `Game_Hwnd` (game_window_other.cpp:56), and a
`GetProcAddress` ordinal (exe_host.cpp:421). A blind `base + word` there is a
defect. With the six `intptr` and `int_literal` rows, eight widenings must
stay casts. The tool keeps them in `VALUE_IN_POINTER`.

**Narrowings the census did not see:**

| Spelling | Rows | What |
|---|---|---|
| `slot_store`: a store into a generated slot, `Snd_Device = p` | 767 (40 null) | narrowed by `Slot32::operator=` (slot32.h:89): one `low32` row stood for all of them. 662 store an image place; 64 store an object of ours, a system object or the heap, each read |
| `two_step`: `static_cast<std::uint32_t>(x)`, `x` a `std::uintptr_t` | 23 | a narrowing with no `Low32`: **silent under (B)**. mp3.cpp:119 (the decoder's frame word), gpu_2.cpp:198 (the ordering table's links), crash.cpp:133 and crash_posix.cpp:386 (a VA from `at - ImageBase()`), the start-up's scans |
| a checked helper of its own | 1 | stackwatch_win32.cpp:70-81 |

## 3. What lies on the other side

`side` per row (`analysis/based_census.tsv`):

| Class | Rows | image | heap | ours | code | system | word | value_in_pointer | native |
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
the eight `value_in_pointer` ones and the `native` round trips, and stage D wires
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

## 10. The `image_local` reading (W0-r)

Unit W0-r of [`wide-image-stage-b.md`](wide-image-stage-b.md), 2026-12-01,
off `main` `133acb6a`. Read from the source; nothing was built or run.

The census's rule (`tools/width_census.py` `classify_native`) gives a
narrowing in a game file the side `image` when its argument is a local, a
parameter or a call: "the record the function works on". That is true for
most rows. This reading looked for the exceptions: an object of ours whose
address reaches the local. In the based build such an object lies outside
the window, so its word is wrong.

### 10.1 Method

1. The rows: `analysis/based_census.tsv`, column 5 `image_local`: **679 rows**
   (537 `narrow_call`, 142 `low32`) in 265 files.
2. A scratch script found, for each row, the enclosing function, and every
   assignment to the local between the function's start and the row. For a
   parameter it listed the call sites in the same file; for an accessor call
   (`Sc()`, `Owner()`, `Task(n)`...) it printed the accessor's definition in
   that file.
3. Each origin was then read. An accessor was accepted only after its body
   was read (for example `Sc()` is `return Sprite_Current;` in all 169
   files that define it; `Owner()` is `Pointer(Img(BattleE2_Owner_addr))`).
   Every row the script could not settle (374) was read by hand.

### 10.2 Counts by pattern

| Pattern | Rows | What the local holds |
|---|---|---|
| A | 286 | an image record from an accessor of an image name: `Sprite_Current` (`Sc()`, `S()`, `SC()`, `Sprite()`), the owner, task, member, enemy, mote and pool records, `Field_State`, `Sprite_DrawList[i]`, words read back from the image (`Pointer(Img(..))`) |
| B | 49 | the draw pool: `Gfx_PacketNext`, `Rect()`, `PoolRect()`, `draw_pool::Items()`, a quad or layer in it (side `image`: the pool is in the image) |
| C | 76 | a call or view of an image name in the argument itself: `Key(Sc())`, `rv::Bytes(Sprite_Objects)`, `Party(who)`, an image cursor |
| D | 67 | a parameter: every caller in the file passes an image record, a pool packet or null (`SetPtr(child + 0x80, sc)`, the `Gpu_*Env` functions, `MapCell_*`) |
| E | 36 | the body of a one-line narrowing helper (`Addr`, `Key`, `AddressOf`, `PtrValue`...): its callers are rows of their own |
| F | 35 | a dispatch table printed in a `Fatal` or passed by a macro: every table is a `symbols.toml` name (`EffectKind37_States`, `PartyAction2_Forms`) |
| G | 6 | the pointer branch of a `Put<T>` template that no caller in its file instantiates with a pointer (`event_cond.cpp:165`, `menu_2.cpp:161`, `shisu.cpp:133`, `d3d.cpp:1319`, `sprite_2.cpp:170`, `sprite.cpp:160`) |
| H | 79 | shadow only: the four harnesses and functions under a `WantsShadow` gate (10.5). `BOF3X_SHADOW` is a `Fatal` in bof3x.exe (`exe_host.cpp:90`) |
| I | 3 | a stack local of ours on the main thread: `d3d.cpp:707` (`desc`, `:2269`), `widescreen.cpp:562` (`rec`, `:540`), `commu.cpp:112` (`stack_window`, `:553`, or a packet of the pool). The based build runs the engine on the placed stack inside the window (design 2.2, `exe_host_posix.cpp:825`), so these are right |
| J | 3 | a game heap block: `sound_ours.cpp:1187, 1194, 1229` (`g.malloc`, Crt_malloc). Verdict `heap` |
| K | 36 | **an object of ours (10.3)**. Verdict `move` |
| L | 1 | a function of ours: `win_main.cpp:199` writes exittrace's stand-in into an import slot. Verdict `code`, as `wav_dump.cpp:568` |
| M | 1 | a region the system reports: `draw_pool.cpp:223`, the hosted walk below 16 MB. Verdict `never` (WB5) |
| N | 1 | a format string printed in a `Fatal`: `crt_rest.cpp:100`. A literal of ours traps there under (B). Verdict `never` |
| **Sum** | **679** | |

### 10.3 The finds

Each has a row in `analysis/based_verdicts.tsv` (verdict `move` unless
said).

- **`g_warp_message`** (`field_7.cpp:439`, static). `WarpBuildPage` sets
  `out = g_warp_message` (`:516`) and stores `Low32(out)` into `Msgbox_Base`
  and `MenuWindows_ListText` (`:548-549`). The box reads the town warp's page
  through them. The audit's find ([`quicksave-portable-audit.md`](quicksave-portable-audit.md) 3.5).
- **`g_lines`, `g_tabs`** (`fishing_text.cpp:130-131`, statics).
  `FishingText_Apply` passes them to `Repoint` as `buffers` (`:466, 468`);
  `buffer = buffers + i * room` (`:238`) is compared with the image's line
  and tab records (`:243`) and stored there (`:249`).
- **`kLabelCodes`** (`fishing_text.cpp:106`, a `constexpr` table) and
  **`g_disc_labels`** (`:139`, static). `FishingText_Label` and
  `FishingText_DiscLabel` (`:477-481, 522-525`) return them;
  `effect_kind_0f.cpp:133, 136` narrow them into `LabelDraw.text`, and
  `MessageLine` / `DrawText` widen the word again (`At`, `:165, 177`). The
  word never reaches the image, but `base + word` is wrong for it. Move them,
  or make `LabelDraw.text` a native pointer.
- **The labels buffers** `g_item_types` .. `g_parts_title`
  (`labels.cpp:247-250`, twelve statics, DIV-0064). `Labels_Apply` narrows
  `t->buffers[i]` (`:451, 481`) and stores the word into the image's pointer
  tables (`:486`) for the groups with tables (item types, skill types, sort
  menus, note sort, village lists). `Labels_Slot` (`:519-526`) hands the
  buffers to our draws, so `identify.cpp:452, 454` narrow
  `g_identify_words` (through `DrawHeading`, `:193-201`) for the high half
  of an argument.
- **The reading row's composed messages**: `std::malloc` blocks
  (`dat_load.cpp:380`), the system heap, not the arena. `ruby::Open`
  (`msgbox.cpp:111-127`) returns one in place of the plain message;
  `msg_box.cpp:303-304` store it into `Msgbox_Base` and
  `MenuWindows_ListText`, and `SetPtr` (`msgbox_callees.h:147`) stores it,
  and the stepper's pointers into it, from `msg_box.cpp:288-289, 1065-1066`
  and the stepper (`:347-796`). Not a static: the fix is `Crt_malloc`.
- **The moved system pool** (`msg_pool.cpp:84`, already `move`, DIV-0007):
  `Msg_SystemPtr`'s answer, through a local, in 15 rows:
  `battle_action.cpp:1426`; `battle_item_cmd.cpp:1139, 1263, 1586, 1648,
  1759, 1797, 1830`; `battle_result.cpp:150, 356`; `foretell.cpp:139`;
  `sanctuary_mote.cpp:290`; `skill_steal.cpp:68, 143`; `steal.cpp:231`.
- **`g_dd`** (`render_shim.cpp:136`, already `move`):
  `PutPtr(kDirect3D, render::DirectDrawObject())`, `d3d.cpp:791`.
- **`g_fakes`** (`sound_ours.cpp:1376`, already `move` as
  `sound_snapshot::SelfTest`'s stand-ins): `EntryBuffer` widens a bank
  entry's word to a fake buffer, and `Banks()` narrows it into
  `Sound_Channels` (`:1671-1673`) and compares (`:1736`, three rows).
- **The bank payload in the self-test**: `Snd_LoadBank` narrows `payload`
  (`sound.cpp:763`) and widens it again (`CopyDwords`). On the game's path
  it is a Crt_malloc file block (`dat_load.cpp:264`); in
  `sound_snapshot::SelfTest` it is a `std::vector`'s data
  (`sound_ours.cpp:1665-1667, 1696-1697`), which runs under
  `BOF3X_SELFTEST_ONLY`.

**Found outside the 679**, in rows the census classed `image` by its
helper-name rule (`BH_CALL`, `Labels_Slot`, `Widescreen_SlideOperand` in
`classify_native`):

- the moved system pool: `battle_action.cpp:1384, 1396`,
  `battle_result.cpp:287` (`Low32(BH_CALL(Msg_SystemPtr)(n))`);
- `g_guest_name` (`labels.cpp:249`): `battle_extra.cpp:335`, widened again by
  `Memcpy`;
- **`g_slides`** (`widescreen.cpp:143`, static): `Widescreen_SlideOperand`
  (`:334-338`) returns `&s.now`; `menu_list.cpp:601` keeps the word in
  `menu_draw_helpers::g`, and `shop_win_2.cpp:486` in `g_master_bound`,
  widened again at `:510`.

With these, `analysis/based_verdicts.tsv` holds 392 rows: 130 `move`, 22
`handle`, 208 `never`, 17 `heap`, 7 `image`, 4 `open`, 2 `door`, 2 `code`
(column 8, 2026-12-01). Section 4's table is WA1's.

One more row: `snapshot.cpp:2631` (`Va(kTextA)`) is newer than the census
and had no verdict, so `--check-based` failed on `main`. It is the same
object as `snapshot.cpp:2633` and has the same verdict.

### 10.4 What WB3a takes

`BOF3_IN_WINDOW` on `g_warp_message`, `g_lines`, `g_tabs`, `g_heads` (no
narrowing seen; same file), `g_disc_labels`, `kLabelCodes`, the twelve
labels buffers and `g_slides`; `Crt_malloc` for the reading row's blocks and
the self-test's bank payloads. The rest are objects WB3a already moves.

### 10.5 Shadow-only objects of ours (no verdict rows)

These narrow statics or stack buffers of ours, but only under
`BOF3X_SHADOW`: `effect_1a.cpp:166-221` (`kEmpty`, `kSpace`, `:164-165`);
`band_census.cpp:483` (`kFrame`); the harnesses' stand-ins (`g_records`,
`boss_harness.cpp:100`; `g_packets`, `g_scratch`,
`scenario_harness.cpp:106, 113`); `sprite_records.cpp:23` (`scratch`,
`:78`); `sprite_anim.cpp:44` (`script`, `frames`, `:75-76`);
`sprite_draw.cpp:35` (`g_live`, `:387`); `sprite_find.cpp:44` (`g_records`,
`:81`); `sound_sp.cpp:531-597` (`world`, `:510`); `shoulder_glyphs.cpp:349`
(`kPlanted`, `kEmpty`, `:345-346`); `kind2_object.cpp:285` (`kTable`,
`:173`); `field_frame.cpp:524` (`kHandlerStubs`, functions of ours);
`object_kinds.cpp:533` (a clone of Capcom's code); `psx_gpu.cpp:79` (a
stack buffer).

### 10.6 Not verified

- A parameter's callers were read in its own file. A function with external
  linkage could have a caller elsewhere that passes an object of ours; the
  extern "C" ones (`MapCell_*`, `Gpu_*Env`, `Sprite_*`) were checked by name
  across `src/`, the others were not.
- An accessor was read where the script found its definition first in the
  file. A file with two accessors of one name (an overload) was read by
  the one that matched the call.
- "Shadow only" rests on each function's `WantsShadow` gate, read by hand,
  and on `exe_host.cpp:90`.
- The reading row's block and the self-test's `std::vector` are above 4 GB
  only where the system heap is (PIE, design 5.1). Not run.
- The census's `image` rows by helper name (`BH_CALL`, `Labels_Slot`,
  `Widescreen_SlideOperand`, `CountList`, `RouteTo`) were read only as far
  as 10.3 says: 8 rows; `char.cpp:864` (`CountList`) is the image's,
  `boss_harness_eh.cpp:133` (`RouteTo`) is shadow only.

## 11. The stage C reading (WC0-v)

Unit WC0-v of [`wide-image-stage-c.md`](wide-image-stage-c.md) (section 3,
wave C0), 2026-12-03, off `main` `068553b6`. Read from the source; nothing
was built or run. The gate, `python tools/width_census.py --check-based
--no-bare-code`, passes after the edits below ("227 crossings read by hand,
0 unread, 0 orphan verdict(s)").

### 11.1 The `move` verdicts, read again for `heap`

W5-t's note ([`wide-image-stage-b.md`](wide-image-stage-b.md), wave 4's
census corrections): `Music_File`'s verdict was a `heap` read as something
else. So each of the 131 `move` rows of `analysis/based_verdicts.tsv` was
read at its line today (a scratch script found the line by the row's text
and the preprocessor branch around it), and the object was read where it is
made. The rule: `heap` when the object is a block that is allocated (the
game heap, the arena inside the window), `move` when it is a static of ours
placed in the room (`BOF3_IN_WINDOW`, `common/image_base.h:322-382`).

| Rows (TSV line) | Object | Was | Now | Why, read today |
|---|---|---|---|---|
| 3 (`mp3.cpp:132`) | an mp3 `Decoder` | move | heap | the based branch takes it from `Crt_malloc` (`mp3.cpp:114-116`); this line is the `#else` (`:121-133`) |
| 111 (`music.cpp:453`), 142 (`sound_ours.cpp:1460`) | an mp3 `Decoder` in `Music_Decoder` | move | heap | as row 3 |
| 101, 102 (`d3d.cpp:3685-3686`) | the primary and back `Surface` | move | heap | `LowAlloc` is `Crt_calloc` in the based build (`render_shim.cpp:71-77`; `MakeSurface` `:1183`) |
| 278-283 (`gfx_snapshot.cpp:637-642`) | the self-test's three surfaces and their texture facets | move | heap | as rows 101, 102 |
| 285 (`render_shim.cpp:694`), 286 (`:762`) | a surface's pixels (`:1212, 1225`); a surface's texture facet | move | heap | as rows 101, 102 |
| 98 (`msgbox_callees.h:147`), 203, 204 (`msg_box.cpp:303-304`) | the reading row's composed messages | move | heap | `READING_ROW_MALLOC` is `Crt_malloc` in the based build (`dat_load.cpp:305-307`, used `:392`) |
| 185 (`scena_sc15.cpp:223`) | the staff roll's text `g_roll_text` | move | heap | a `std::vector` over `ArenaAllocator` in the based build (`scena_sc15.cpp:196-197`; `game/arena_alloc.h`: `Crt_malloc`) |
| 232-235 (`snapshot.cpp:2095-2096, 2262-2263`) | the self-test's stand-in arena | move | heap | `StandInBytes` is a vector over `ArenaAllocator` in the based build (`snapshot.cpp:2078-2079`) |
| 57 (`sound.cpp:763`) | a bank's payload | move | heap | the game's is a `Crt_malloc` file block (`dat_load.cpp:264`); the self-test's is `PayloadBytes`, a vector over `ArenaAllocator` (`sound_ours.cpp:1622-1626`) |
| 184 (`rdata_consts.h:147`) | `kCopies` | move | image | WA2 took the row's second road: in the based build `rdata::Const` answers `::bof3::Img(pc)` (`rdata_consts.h:144-145`), the image's own `.rdata`, which start-up writes; the `Low32` is the narrow build's `#else` |
| 97 (`window.cpp:718`) | the list text, a round trip | move | move | kept; the reason now names all four things the word can hold: the image, the moved pool (`msg_pool.cpp:86`), `g_warp_message` (`field_7.cpp:441`) and a reading-row message (heap) |
| 284 (`render_shim.cpp:566`) | `PutObject`'s object | move | move | kept for the four singletons (`render_shim.cpp:141-144`, statics in the room); the surfaces it also writes are heap |

**One `heap` row is wrong the other way** (found on the way, not a `move`
row): line 4, `mp3.cpp:363`, `Low32(data)` in `DecodeAll`. Its object said
`Music_Data`, but `DecodeAll`'s `data` is a `std::vector` of `ReadWhole`
(`mp3.cpp:457-468`), passed by `CompareFile` (`:551-554`,
`BOF3X_MP3_COMPARE`, run from `WinMain`, `magic_080.cpp:632`) and by
`SelfTest` (`:669-705`, `BOF3X_SHADOW=sound`). That is the C runtime's heap,
not the arena: in the based build `Low32` stops there. Now `move`, with
**"NOT DONE"** in its reason: the vector wants `ArenaAllocator` in the based
build (as `StandInBytes`), or the comparison stays a narrow-build tool. The
game's own decoder name is `Music_OpenDecoder`'s (`music.cpp:504`, a
`sprintf` of `Music_Data`, a `Crt_malloc` copy, `:445-446`), which the census
has no row for.

The other 105 `move` rows are statics of ours placed by `BOF3_IN_WINDOW`
(the moved system pool, the labels buffers, the fishing text, the particle
rooms, `g_far`, `g_extra`, `g_slides`, `g_warp_message`, the battle, Config
and pause rooms, the render singletons, `sound_sdl`'s `g_device` and `g_pool`
and what is made from them, the sound self-test's `g_fakes` and
`g_fake_device`, `sound_in.cpp:228`'s stand-in file, `snapshot.cpp:2252-2254`'s
`kTextA`, `kTextB`, `g_test_warp_page`, `sound_sdl.cpp`'s `fmt_*`): `move`
is right for each. Today's column 8 (295 rows, with 11.5's five): 114
`move`, 43 `heap`, 9 `image`, 116 `never`, 6 `handle`, 4 `open`, 2 `door`.
Each changed row's
reason starts its new part with "WC0-v (2026-12-03): was ...".

### 11.2 `g_pixels` in `effect_kind_64.cpp`

Every use read. `g_pixels` (`effect_kind_64.cpp:177`) is a static of ours
in the file's unnamed namespace (`:39-206`), `alignas(4)`, not
`BOF3_IN_WINDOW` (it is not `effect_kind_a0.cpp:209`'s array of the same
name, which is). Its one reader is `Particle(i)` (`:179-187`), which hands
back `g_pixels + i * stride` as a native pointer when DIV-0206's room is
armed. `Particle`'s three callers - `EffectKind61_Scatter` (`:308`),
`_Arm` (`:339`), `_Twinkle` (`:379`) - write and read the particle through
that pointer (`SetWord`, `StF`, `F`, `p[...]`); `_Twinkle` copies its
values into a draw packet (`Copy12(prim + 8, p + 4)`, `:396`). The pointer
is never handed on, stored or narrowed. The file's one narrowing helper,
`AddressOf` (`:67`), has one call (`:111`), on a dispatch table of the
image. The game's code never names the room: only these three states
replace the two bodies that name 0x92DF80 (the comment at `:24-36`).

**Verdict: needs nothing in the based build. No verdict row**: the census
has no crossing for it (`grep g_pixels analysis/based_census.tsv` finds
only `effect_kind_a0.cpp:211`), and a verdict row with no crossing is an
orphan. Tried: a row for it appended, `--check-based` failed ("1 orphan
verdict(s)"), the row removed.

### 11.3 The two own stacks, read to the end

A local of a function that runs on an own stack lies outside the window in
the based build (POSIX: `mmap` anywhere, `os/posix/own_stack.cpp` `Make`;
Windows: `CreateFiberEx`, `os/win32/own_stack.cpp`). A `Low32` of its
address is the Fatal of `image_base.h:209-213`.

**The decoder's stack** (`mp3.cpp:213-214`, `g_stack`, 256 KB). Read:
`Decode` (`:231-237`), `OwnStack::Run` and `Entry` (both backends),
`DecodeOnOwnStack` (`:224-227`), `DecodeFrame` (`:241-279`), `FrameOf`
(`:54`, a widening of the decoder's frame word), `bof3::Fatal`
(`hook/log.cpp:221-240`). `media::XaClip::Read` (`xa_clip.cpp:87-98`) read;
its callees in `xa_clip.cpp`, `xa_adpcm.cpp` and `resample.cpp` searched for
the narrowing spellings, none. `mp3dec_decode_frame` (third_party, verbatim)
searched, none. **No narrowing.** The one local that leaves its frame is
`Decode`'s `call` (`:232`), passed to `Run` as a native `void*`.

**The snapshot's stack** (`snapshot.cpp:1729`, `g_own_stack`, 1 MB). 18
`OnOwnStack` calls, not 17 (`:2115` to `:3002`; 18 at `c8d0bf47` too): the
game's two, `DoTake` (`:2993`) and `DoLoad` (`:3002`), and 16 in the
self-tests, which run `Take` and `Restore` with the stand-in participants
`TEST` and `EMPTY`. Read, by caller:

- the core: `RunJob`, `OnOwnStack` (`:1731-1736`); `DoTake` (`:1762-1789`):
  `FilesClosed`, `Show`, `CurrentSpan`, `Take`, `Stamp`, `EnsureBuild`,
  `WriteNewest`, `WriteAll`, `Rotate`, `EmptySlotFile`, `Exists`,
  `SlotPath`, `SlotName`, `PathText`, `Printf`, `NotPortableText`;
  `DoLoad` (`:1792-1860`): `ReadSlot`, `Parse`, `ParseFormat1`,
  `ParseRecords`, `Refuse`, `Field`, `SameSpan`, `SpanText`, `Settings`,
  `SettingsDiff`, `NameList`, `EnvValue`, `SaveHalfWhole`, `Committed`,
  `Fnv`, `Rdata`, `BindPrint`, `FnvBytes`, `LiveWordPlace`, `PlaceWord`,
  `CodeWordPlace`, `TextExtent`, `LineCursorField`, `Unnamed`, `U16`,
  `U32`, `Restore` (`:1508-1549`), `WriteRange`, `PlaceTasks`,
  `TaskRecord`; `Take` (`:1011-1123`): `TaskPlace`, `FirstFrame`,
  `ReadTextSlots`, `TextSlotOf`, `NameWord`, `ArenaCommitted`,
  `GameSaveHalf`, `FakeSaveHalf`; the `ST` participant `StSave`,
  `StCheck`, `StRestore` (`:1877-1959`);
- what they call outside the file: `field_save.cpp` `Save_BuildBlock`
  (`:936-978`, through `orig::`); `save_tail.cpp` `Build`; `task.cpp`
  `Task_Create` (`:42-60`, the entry stored full width) and
  `FramesUnknown`; `task_yield.h` `FindSite`; `msg_pool.cpp`
  `MsgPool_Moved`; `crt_rest.cpp` `RandSeedCell`, `BlockBytes`,
  `Crt_malloc`, `Crt_free`, `Crt_strncpy`; `sigma.cpp` `RecipeTranslating`,
  `SnapshotRestored`; `bind.cpp` `Bind_VaOf`, and in the based build
  `Bind_VaOfFunction(const void*)` (`:323-`);
- the participants, each `save`, `check`, `discard` and `restore`:
  `NEWGAME` (`new_game.cpp:322-371`: `Live`, `Admits`, `SnapSave`,
  `SnapCheck`, `SnapRestore`); `BEHAVIOURS` (`field_7.cpp:780-904`, and
  `dat_load.cpp` `DatLoad_TextBlockPutSideBack`); `SOLOCB`
  (`solo_battle.cpp:320-417`: `PutBytes`, `GetBytes`, `ReadBody`,
  `ReadRecord`); `SOUND` (`sound_ours.cpp:956-1314`) and its callees
  `HeardFolded`, `SetVolumeBits`, `Playing`, `MusicFileSize`, and in
  `music.cpp` `Music_Start` (`:441-490`), `Music_OpenDecoder`,
  `Music_CreateBuffer`, `Music_SetNotify`, `Music_Release`, `Music_Stop`,
  `Music_Decode` (`:611-638`), `LoopBegin`, `LoopDecode`, `LoopFrame`,
  `SndBuf_FromWave`, `SndBuf_CreateFromWave`, `SndBuf_Release`,
  `SndBuf_Stop`, `SndBuf_Write`, `SndStream_Play`, `SndStream_Stop`;
  `sound.cpp` `Music_LoadFile` (`:520-543`); `sound_ours.cpp` `ResumeSkip`
  (`:306-332`); `music_seq.cpp` `Begin`, `Decode`, `FastForward`, `IsSong`,
  `Forget`, `Probe`, `Active`; `GFX` (`gfx_snapshot.cpp:138-503`: `Before`,
  `ReleaseLiveCaches`, `Save`, `SubBytes`, `CheckRecord`, `Restore`,
  `RestoreRows`, `RebuildGlyphs`, `RebaseWords`) and its sub-records
  (`layering.cpp` `SnapshotSave` / `SnapshotRestore`; `map_layers.cpp`
  `QuickSaveSides` / `QuickRestoreSides`; `widescreen.cpp`
  `Widescreen_QuickSave` / `_QuickRestore`; `wide_rand.cpp` and
  `map_rim.cpp` `QuickSave` / `QuickRestore`, with `ExtraLayer`, `Active`,
  `ExtraReset`, `RimFill`, `InWindow`, and `area_map.cpp`
  `DrawItemPool_ReleaseCell`); `render_shim.cpp` `PipeForSnapshot`,
  `RestorePipe`, `ForgetGrabs`, `ReleaseAfterPresent`, `ClearColor`;
  `d3d.cpp` `Font_BuildGlyphTexture` (`:3249-3286`), `Dd_InitSurfaceDesc`,
  `Dd_CreatePlainSurface`, `Dd_CreateTextureSurface` (`:2305-2357`),
  `Dd_ClearSurface` (`:3293-3297`), `Gfx_ClutPixels`; `tex.cpp`
  `Font_UnpackGlyph`.

**No narrowing of the address of a local on either path.** Every local whose
address leaves its frame goes as a native pointer: `Restore`'s `stack_top`
into `WriteRange` (`snapshot.cpp:1521`); `SnapSave`'s `frequency`,
`position`, `write` into the sound objects' methods (`sound_ours.cpp:990-991,
1010`); `Font_BuildGlyphTexture`'s `desc`, `key`, `rect` and
`Dd_Create*Surface`'s `desc` into the render shim's methods (`d3d.cpp:3252,
3271, 3278, 2325, 2344`); `Music_OpenDecoder`'s `io` and `name`
(`music.cpp:500-504`); `RestoreRows`' `generation` and `has`
(`gfx_snapshot.cpp:383-387`), used in place. The narrowings on the path name
the image, the room (`map_rim.cpp:216`, `g_extra`), the heap (a surface, a
row's block, a bank's data, the decoder) or a slot (`d3d.cpp:2355`).

**One narrowing of a static of ours on the snapshot's path** (a static, not
a local: the stack it runs on does not matter). `ResumeSkip` decodes into
`static unsigned char scratch[kHalf]` (`sound_ours.cpp:313`) through
`Music_Decode` (`:320`), which narrows `dst`: `sound::Address(dst)`
(`music.cpp:624, 629`; `Address` is `Low32`, `:122`) - unless the synth
plays (`:612-615`) or a measured loop row is set (`:619-622`).
`LoopBegin(-1, ...)` leaves no row (`:147-151`) for a stream that is not
`Music_File`'s track and for a track with no row. Reached from the restore
(`SnapRestore` arms the skip and calls `Music_Start`,
`sound_ours.cpp:1268-1272`; `Music_Start` calls `ResumeSkip`,
`music.cpp:465-469`) and from DIV-0092's resume of a track (`:470-476`). In
the based build `scratch` lies outside the window: a Fatal. It wants
`BOF3_IN_WINDOW`, or `Music_Decode` given a native road for a destination
of ours (as `LoopDecode` writes `dst` natively).

**A census blind spot under it.** `width_census.py`'s `narrow_call`
search (`:1174`, `(?<![\w.>:])`; `LOW32_CALL`, `:305`, has the same) passes over a qualified call of a helper,
so none of these 27 narrowings is a census row: `music.cpp` 17
`sound::Address(` (`:158, 169, 209, 286, 287, 291, 311, 334, 390, 428, 581,
589, 616, 624, 625, 629, 634`), `sound.cpp` 5 (`:354, 375, 571, 695, 724`),
`d3d.cpp` 5 (`d3d_rest::Addr` `:1973, 2301` x3; `tex_cells::Addr` `:3296`).
Read: the decoder (heap) at `music.cpp:158, 169, 209, 616, 625, 634`; the
image (`Snd_WaveFormat`, `Snd_BufferDesc`, `Sound_Banks`, `Music_Volume`,
`Sound_Channels`); a wave in a bank's data or a stream file (heap,
`:287, 311`); a `sound_sdl` buffer (room, `:334, 390, 428`); `Music_Decode`'s
`dst` (`Music_Staging`, the image, from the game; `scratch`, above;
`music_seq.cpp`'s self-test captures, a `std::vector`, only with the synth
playing, where `Music_Decode` does not narrow); `Gfx_StoreImage`'s `to`
(`d3d.cpp:1973`, the image from its callers); a surface (heap,
`d3d.cpp:3296`); and **two more stack locals of ours**,
`D3d_AfterDraw`'s `dst_rect` and `src_rect` (`d3d.cpp:2297-2301`), on the
game's render path beside W0-r's `d3d.cpp:707` (10.2, pattern I), right
for the same reason (the engine runs on the placed stack inside the
window). A verdict row for any of them would be an orphan until the
census sees the spelling.

### 11.4 Not verified

- Nothing was built or run; no based binary exists to run the restore of a
  stream, which is where 11.3's `scratch` would stop.
- "Read" in 11.3 is by reading each function's body and searching it for
  the narrowing spellings (a scratch script over `Low32`, `Va`, `Addr*`,
  `Address`, `Key`, `uintptr_t`, slot stores, `SetPtr` / `PutPtr`). The
  third-party decoder and `xa_adpcm.cpp`, `resample.cpp` were searched,
  not read. A narrowing in a spelling none of those names would be missed,
  as the qualified calls were missed by the census.
- The render shim's COM methods were read for narrowings (`render_shim.cpp`
  has four `Low32`: `:566, 694, 762, 1010`), not line by line.
- A participant registered by a future file, or a self-test's own
  participants other than `TEST` and `EMPTY`, are not covered.
- The verdict rows' `line` column was brought to today's line for the rows
  changed only; the other rows keep the line they were written at (the key
  does not use it).

### 11.5 `Overlay_Text`'s stores (WC0-h's find)

`Overlay_Text` is a `Slot32<const char>` (symbols.toml: `const char *`):
WinMain's overlay draws through it (`magic_080.cpp:861`). Its six stores,
read:

| Store | Value | Verdict |
|---|---|---|
| `quick_menu.cpp:509, 802` | `g_f7_line`, a static `char[160]` of ours (`:224`) | `move`, NOT DONE |
| `snapshot.cpp:1748` (`Show`) | `g_overlay`, a static `char[128]` of ours (`:1743`) | `move`, NOT DONE |
| `magic_080.cpp:345, 590` | string literals of ours, through `constexpr const char*` (`:237-243`) | `move`, NOT DONE |
| `magic_080.cpp:573` | `StrWinMain(Img(kStrSaveOk.v))`, a string of the image | right; no row |

A `Slot32` store is `Low32` (`slot32.h:115`), so the five are Fatals in the
based build. They have verdict rows now (the census has a row for each, so
the rows are taken: `--check-based` "0 orphan verdict(s)"); the fix is
`src/`'s (a room copy for each text, `BOF3_IN_WINDOW`), not this unit's.

**Why the census missed them.** A `slot_store`'s side comes from the slot's
declared type, not from the value stored (`width_census.py:1669`:
`SIDE_OF_SLOT.get(d, ...)`, `d` the slot's `ptr_member` detail). A
`const char *` or other data-pointer slot is `image`, and `image` is a
settled side (`SLOT_STORE_SETTLED`, `:1368`): no verdict is asked. So any
`Slot32` of a data type that is assigned an object of ours is classed
`image` and passes.

**Whether it hides more.** The 662 `image` slot stores were searched for a
value that is a `g_` or `k` name, a string literal, `&x` or `.data()` (a
scratch `grep`): 25 rows. Five are these; the other 20 are shadow-only
self-tests and fuzz, each under a `WantsShadow` gate
(`mode_tasks.cpp:406`, `title_states.cpp:438`, `field_objects.cpp:305`,
`kind2_object.cpp:340`, `move_groups.cpp:364, 404`,
`move_script_ours.cpp:357, 385`, `object_kinds.cpp:137, 138, 475`,
`map_cells.cpp:310`, `gfx_flush.cpp:81`, and `button_tests.cpp:255, 276,
285` under `inject_all.cpp:2810`). **Not searched**: a store whose value is
a local or parameter that holds an object of ours (`Slot = p`); the search
above sees only a value spelled as one of ours. The census rule wants the
value's side for a data slot, as `classify_native` gives a narrowing's.
