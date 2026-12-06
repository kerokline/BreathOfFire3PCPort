# The x87 control word: what each block means in a build with no x87

**Status:** DRAFT (2026-12-05, read at `9d82f217`; the owner's answers of 2026-12-06 in section 7; as built by wave X4 in sections 9 and 10). Unit X0-w of the x87 round
([`x87-yield-round.md`](x87-yield-round.md) section 3, wave X0). A decision
record: no source changes with it. The owner reads it before wave X4, which
does what it decides. Section 9 (2026-12-06, unit X4-g) records what wave X4
built for calls 2 and 9 and the one-time control-word check of the round
doc's 8.5 (`BOF3X_X87CW`).

The census counts 32 live control-word blocks (`python tools/width_census.py
--list asm`, class `cw`, standing `live`): 14 in game code and 18 in the
platform layer. The probes ([`x87-arm64-probes.md`](x87-arm64-probes.md) 6.4)
ask what each `fldcw` *means* once no x87 is left. This record answers per
block. Section 1 is the table; sections 2 to 6 are the reasons; section 7 the
owner's calls; section 8 what is not verified.

Three findings change the plan:

1. **12 of the 14 game-code blocks, and a 13th, are not game behaviour.** They
   are the hosted self-tests' scaffolding: they set the game's word around a
   copy of Capcom's code and put the thread's word back. They mean nothing
   without Capcom's i386 code (section 3.1).
2. **The one real game-code block, `effect_kind_80.cpp:79`, does not do what
   Capcom's code does.** It sets round-toward-zero *before* the subtraction;
   Capcom's code subtracts under round-to-nearest and truncates after. A
   probe shows the two differ on some inputs (section 3.2). The rewrite fixes
   it by following Capcom's order.
3. **The i686 build already computes `double` in SSE2**, not x87
   (section 6). Call X1 of [`x87-yield-round.md`](x87-yield-round.md)
   section 6 rests on the opposite.

## 1. The table

"Window" is the code between the set and the restore. "Off x86" is the
proposed meaning in a build with no x87 (ARM64), and in the x86-64 build
where it differs.

### 1.1 The 14 game-code blocks

The file and line numbers of rows 1 to 13 are those of `9d82f217`. Wave X4
moved them: section 9.1 says where each one is now.

| # | Block | Function (original) | Saves / sets / restores | Read by, inside the window | Proposed meaning |
|---|---|---|---|---|---|
| 1 | `core/prim.cpp:57` `fnstcw` | `GetControlWord`, for `SelfTestTexture` (`prim.cpp:70`) | saves the hosted thread's word | - | i686 self-test only (3.1) |
| 2 | `core/prim.cpp:60` `fldcw` | `SetControlWord`, around the clone of `Prim_SetTexture` `0x572A00` (`prim.cpp:100-102`; restore again at 114) | sets `0x027F`, `0x007F`, `0x037F`, `0x0F7F` by quarters (`prim.cpp:66`) | the clone's 8 `_ftol` calls (each sets chop itself) and 4 precision-dependent operations, all on small integers | i686 self-test only |
| 3 | `field/map_cells.cpp:64` `fnstcw` | `GetControlWord`, for `SelfTestHandlers` (`map_cells.cpp:262`) | saves | - | i686 self-test only |
| 4 | `field/map_cells.cpp:67` `fldcw` | around the clones of `MapCell_DrawQuads` `0x570020` and `MapCell_DrawRising` `0x570660` (`map_cells.cpp:357-359`; restore 415) | sets `0x027F` | Capcom's callees: `Prim_SetTexture` (8 `_ftol`), `Gte_DepthRamp` `0x5A8340` (`_ftol` by tail jump, 2 precision-dependent), `Gte_Perspective` `0x5A8380` (15 precision-dependent), `Gte_PrimDepths4_10` `0x5A9290` and `Gte_StoreDepthF4` `0x5A9170` (exact at any precision) | i686 self-test only |
| 5 | `field/sprite_draw.cpp:362` `fnstcw` | `GetControlWord`, for `SelfTest` (`sprite_draw.cpp:423`) | saves | - | i686 self-test only |
| 6 | `field/sprite_draw.cpp:365` `fldcw` | around the clones of `Sprite_Draw` `0x5935B0` and `SpriteCell_Reset` `0x5A6780` (`sprite_draw.cpp:485-488`, `548-550`; restore 608) | sets `0x027F` | `Sprite_Draw`'s two `fild` / `fmul` / `fstp dword` at `0x593688..0x59369E` (precision-dependent); no `_ftol`; its callees hold no x87 | i686 self-test only |
| 7 | `field/sprite_records.cpp:51` `fnstcw` | `GetControlWord`, for `SelfTest` (`sprite_records.cpp:83`) | saves | - | i686 self-test only |
| 8 | `field/sprite_records.cpp:54` `fldcw` | around the clone of `Sprite_AddDrawRecords` `0x57BAE0` (`sprite_records.cpp:185-187`; restore 233) | sets `0x027F` | Capcom's callees: `Gte_DepthRamp`, `Gte_Perspective`, `Gte_VectorNormal` `0x5A8B60` and `Gte_VectorNormalS` `0x5A8C00` (4 `_ftol` and 12 precision-dependent each), `Gte_NormalColor` `0x5A8CA0` (3 `_ftol` of its own), `Gte_StoreDepthF` `0x5A9110` | i686 self-test only |
| 9 | `platform/psx_gte_float.cpp:31` `fnstcw` | `GetControlWord`, for `SelfTest` (`psx_gte_float.cpp:101`) | saves | - | i686 self-test only |
| 10 | `platform/psx_gte_float.cpp:34` `fldcw` | around 19 clones, `Gte_DepthRamp` to `Gte_SetGeomScreen` (`psx_gte_float.cpp:180-184`; restore 203) | sets `0x027F`, `0x007F`, `0x037F` by thirds (`psx_gte_float.cpp:116`) | `Gte_DepthRamp`'s divide and multiply and its `_ftol` (tail `jmp` at `0x5A837B`); `Gte_Perspective`'s 15 precision-dependent operations; the depth stores' exact multiplies. `0x007F` and `0x037F` are the negative control: a difference is expected, and none is fatal (`psx_gte_float.cpp:213-214`) | i686 self-test only |
| 11 | `platform/psx_gte_transform.cpp:30` `fnstcw` | `GetControlWord`, for `SelfTest` (`psx_gte_transform.cpp:94`) | saves | - | i686 self-test only |
| 12 | `platform/psx_gte_transform.cpp:33` `fldcw` | around 14 clones, `Gte_Rtps` `0x5A8E90` to `Gte_SetBackColor` (`psx_gte_transform.cpp:151-153`; restore 164) | sets `0x027F` | the cloned `Gte_Perspective` and `Gte_DepthRamp`; `Gte_VectorNormal`, `Gte_VectorNormalS`, `Gte_NormalColor` with the runtime's own `_ftol` (`kFtol` is null, `psx_gte_transform.cpp:185`) | i686 self-test only |
| 13 | `platform/gte.cpp:146` `fnstcw` | `GetControlWord` in `LiveCountWord` (`gte.cpp:158`), from ours of `Gte_DepthRamp` `0x5A8340` (`gte.cpp:587`) and `Gte_Perspective` `0x5A8380` (`gte.cpp:603`), only when the `psx_gte_float` shadow armed the clones | reads; sets nothing | - (it counts the word: the measurement behind `0x027F`) | i686 shadow only |
| 14 | `effect/effect_kind_80.cpp:79` `fnstcw` (its `fldcw` pair is in the x87 block at line 81) | `FldSubFtol` (`effect_kind_80.cpp:76-86`) in `EffectKind80_TrailStep` `0x4873E0` (`effect_kind_80.cpp:215-216`) | saves the word; sets the word with rounding to chop (`cw \| 0x0C00`, precision and masks kept); restores | **`fsubs`** (precision 53 bits; rounding chop in ours, nearest in Capcom's) and `fistpll` (chop in both) | X0-c's `_ftol` helper on `double(a) - double(b)` in the default rounding, to nearest; no mode parameter (3.2) |

### 1.2 The 18 platform blocks

| # | Block | Function | Saves / sets / restores | What it is for | Proposed meaning |
|---|---|---|---|---|---|
| 15-18 | `hook/exe_host.cpp:619`, `620`, `621` (x87), `622` (`stmxcsr`) | `SetX87` (`exe_host.cpp:616-626`), called once in `Engine_Main` (`exe_host.cpp:814`) | reads the word, sets `0x027F`, reads it back (Fatal if not `0x027F`), reads MXCSR for the log | the Windows exe host (narrow i686 `bof3x.exe`, based x86-64): reproduces what Capcom's start-up left (2.1) | x86 only, behind an architecture test (call 7). An ARM64 host would read FPCR and stop unless it is the default (call 5) |
| 19-22 | `hook/exe_host_posix.cpp:720`, `721`, `722`, `723` (`stmxcsr`) | `SetX87` (`exe_host_posix.cpp:717-727`), step 15 of the start-up (`exe_host_posix.cpp:830`) | the same | the Linux exe host; the file is x86-64 only already (`#error` at `exe_host_posix.cpp:84-86`) | the same |
| 23-24 | `hook/stackwatch_win32.cpp:311`, `312` (`stmxcsr`) | the `fpu:` log line (`stackwatch_win32.cpp:309-318`) | reads both words | the log line that measured the injected thread's word ([`crt-startup.md`](crt-startup.md) 4.1) | x86 only: Windows' stack watch reads the x86 TEB anyway |
| 25-26 | `hook/stackwatch_posix.cpp:32`, `33` (`stmxcsr`) | `StackWatch_Start` (`stackwatch_posix.cpp:29-34`) | reads both words | the same log line on Linux | x86 behind an architecture test; on ARM64 the line logs FPCR instead (call 5) |
| 27-28 | `os/win32/own_stack.cpp:29` `fldcw`, `74` `fnstcw` | `Entry` and `OwnStack::Run` | `Run` saves the caller's word; `Entry` loads it on the fiber before each run | carries the game's word onto a fiber that keeps its own floating-point state (`FIBER_FLAG_FLOAT_SWITCH`, `own_stack.cpp:66`, `71`) (4.3) | x86 only: no Windows ARM64 target |
| 29-30 | `os/posix/own_stack.cpp:54` `fldcw`, `133` `fnstcw` | `Entry` and `OwnStack::Run` | the same, over `swapcontext` | the same; `#error` for any other architecture (`own_stack.cpp:27-29`) | **needs an ARM64 answer**: carry the rounding mode with `<cfenv>` (call 4) |
| 31-32 | `render/render_common.h:26` `fnstcw`, `27` `fldcw` | `FpuGuard`, 8 uses (`render_d3d11.cpp:974`, `1180`, `1233`, `1281`; `render_sdlgpu.cpp:1644`, `1724`, `1789`, `1830`) | saves on entry to a GPU API, restores on exit | a driver's present changed the word once and broke the frame after (4.4) | **needs an ARM64 answer, and an SSE one**: guard the whole floating-point control state per target (call 3) |

## 2. The game's word

### 2.1 Capcom's binary

The game runs under **`0x027F`**: 53-bit precision, round to nearest, every
exception masked. Measured on 11,272,192 live calls
([`psx-library-layer.md`](psx-library-layer.md) section 3) and on the main
thread's first context ([`crt-startup.md`](crt-startup.md) 4.1).

Where it is set: the runtime's `_fpmath` calls `_controlfp(_PC_53, _MCW_PC)`
at `0x5BADD5` (`0x5BF4DA`, which calls `0x5BF4A5`: `fnstcw` at `0x5BF4AB`,
`fldcw` at `0x5BF4D2`). Windows already starts a thread at `0x027F`, so the
call changes nothing on this OS ([`crt-startup.md`](crt-startup.md) 4).

Nothing in the game's own code changes it. A linear sweep of `.text` with
capstone (skipdata on; scratch script `cw_whole.py`, 2026-12-05) finds every
`fldcw`, `fnstcw`, `fninit`, `fldenv`, `frstor` of the image:

| Where | `fldcw` | `fnstcw` | Other writes of the word |
|---|---|---|---|
| Game code, below the runtime at `0x5B9380` | **0** | **0** | 0 |
| The runtime | 3: `_ftol` `0x5B9566`, `0x5B956C`; `_controlfp` `0x5BF4D2` | 2: `0x5B9557`, `0x5BF4AB` | 0 |

`_controlfp` has one caller (`0x5BADD5`). So the only window in Capcom's
binary is `_ftol`'s (`0x5B9550`, read with `tools/pe_disasm.py 0x5B9550`):
`fnstcw`, `or ah, 0x0C`, `fldcw`, **one** `fistp qword`, `fldcw` back. It
changes the rounding for one instruction and nothing else.

The same sweep counts the game's conversions: 264 `call _ftol` and 4 tail
`jmp _ftol` (round toward zero, 64 bits, low dword), and **21 direct `fist` /
`fistp`** that round under the ambient word, to nearest: `fist word` 7
(`0x53E3C1` ...), `fist dword` 6 (`0x54DE79` ...), `fistp dword` 7 (`0x429AF8`,
`0x551D90`, five at `0x5B4837..0x5B4AE6`), `fistp qword` 1 (`0x5491F4`).
No `frndint` in game code. X0-c's `fistp` helpers therefore need one mode,
round to nearest even; `frndint` appears only in the toolchain's `ceilf`,
`floorf` and `modff` in our DLL.

**Corrected 2026-12-05 (the coordinator, from X0-c's reading of each
address with `tools/pe_disasm.py`):** the 21 are not game code. 16 are a
linear sweep's misreads of jump-table bytes (`0x429AF8`, `0x551D90`,
`0x5491F4`, `0x53E3C1`, `0x53E3C9`, `0x54DE79` and on, `0x54E091` and on,
`0x55DFCD`, `0x55DFD5`, `0x56DB59`, `0x56DD85`: each is part of a
little-endian table entry), and the five `fistp dword` at
`0x5B4837..0x5B4AE6` are the MP3 decoder's (`0x5ADEA0..0x5B9380`,
`symbols.toml`), which is out of the round's scope. **The game's code
converts only through `_ftol`**: no conversion in it rounds to nearest under
the ambient word, and a rewrite needs `Ftol` / `Ftol64` alone
([`x87-yield-round.md`](x87-yield-round.md) 8.2). The difference this
record found at `effect_kind_80.cpp:79` is D445 in
[`known-defects.md`](known-defects.md).

**Checked again at every byte offset, 2026-12-05 (the coordinator, for the
owner's question whether `0x027F` is the only word).** A linear sweep can
lose its alignment, so the code section (`0x401000..0x5C3668`) was searched
at each byte for every instruction that loads a control word: `fldcw`
(`D9 /5`), `fninit` (`DB E3`), `fldenv` (`D9 /4`), `frstor` (`DD /4`),
`fxrstor` and `ldmxcsr` (`0F AE /1`, `/2`), and each match was compared with
the sweep's instruction boundaries (capstone, skipdata on; the desktop's
scratch `cw_bytes.py`). On a boundary: the three `fldcw` above
(`0x5B9566`, `0x5B956C`, `0x5BF4D2`) and nothing else. The other 20 `fldcw`
patterns and the one `fninit` pattern each lie inside another instruction's
operand bytes (a `call` target, an absolute address, a `neg cx`); no
`fldenv`, `frstor` or `fxrstor` pattern is on a boundary. **So no code of
Capcom's image, the MP3 decoder included, sets a word other than `0x027F`
for longer than `_ftol`'s one instruction.**

**What that does not show.** Code outside the image: DirectX and the display
and sound drivers of 2001 (this record's Direct3D paragraph is a reading of
the cooperative-level flags, not a measurement), and, in our process, the
renderer's and the audio's libraries, which `FpuGuard` and the exe host's
start-up assertion bound but do not watch all the time. **The owner's call
(2026-12-05): a one-time check** logs the word at the entry of rewritten
functions during the round's end-pass routes
([`x87-yield-round.md`](x87-yield-round.md) 8.5).

**Direct3D.** The fullscreen set-up calls `SetCooperativeLevel(hwnd, 0x813)`
([`display-setup.md`](display-setup.md) 2.8). `0x800` is `DDSCL_FPUSETUP`
(the toolchain's `ddraw.h:975`; `DDSCL_ALLOWMODEX` is `0x40`, line 970): the
game promises Direct3D that it keeps the FPU set up, so Direct3D does not set
it. The windowed path passes `DDSCL_NORMAL` alone (2.7), so Direct3D's
default handling applies there. What DirectX 6 did to the word in windowed
mode on a 2001 machine is not measured (section 8). The 2026-09-20
measurement predates our Direct3D 11 backend (commit `340d3739`,
2026-09-23), so it ran Capcom's DirectX 6 path.

**For the rewrite:** precision control is always 53 bits in the game. No
original block ran at 24 or 64 bits; only our self-tests do, on purpose, as a
negative control. So "precision control becomes `double` arithmetic" holds
everywhere, with the one caveat the probes name (section 3): x87 at `0x027F`
keeps the 80-bit exponent range in an intermediate.

### 2.2 Ours

- **Hosted** (`bof3x-launcher.exe` injects the DLL): the injected thread and
  the game's main thread both run at `0x027F`, Windows' default
  ([`crt-startup.md`](crt-startup.md) 4.1). Nothing sets it.
- **Exe host** (`bof3x.exe`, Windows and Linux): `SetX87` sets and asserts
  `0x027F` once (rows 15-22). Our toolchain's start-up would otherwise leave
  `0x037F` ([`crt-startup.md`](crt-startup.md) 4.1).
- **Windows that ours open and close** (all restore what they found): the 32
  blocks of section 1; the x87 blocks that inline `_ftol` (18 live blocks
  with `fldcw` in the census, `effect_kind_80.cpp:81` among them, and `area_148.cpp:89`,
  `effect_kind_09.cpp:99`, `music.cpp:420`, `d3d.cpp:1589`, `gte.cpp:294`);
  and the compiler's own, around each `fistpll` it emits for a conversion
  to a 64-bit integer on i686 (for example `Gte_DepthRamp` in the base
  `gte.cpp.obj`, `fnstcw` / `fldcw` / `fistpll` / `fldcw` at `0x1693..0x16AE`;
  the base DLL holds 569 `fldcw` and 174 `fistpll` in all, `llvm-objdump -d`).
- Nothing of ours changes the word for longer than a window: `grep -rnE
  "fesetround|_controlfp|_control87|fesetenv|_fpreset|_mm_setcsr"` over `src/`
  finds none.

## 3. The 14 game-code blocks

### 3.1 Thirteen are scaffolding of the hosted shadow

Rows 1 to 13. Each file defines its own two-line `GetControlWord` /
`SetControlWord` (the census counts each line as a block), and calls them only
inside its `SelfTest`: save the thread's word, set the game's word around the
call to Capcom's clone, put the saved word back before ours runs, and put it
back once more at the end. Ours always runs under the thread's word, never
under the set one. `gte.cpp:146` only reads the word, to count it.

What reads the set word is Capcom's code in the clone and its callees
(column "read by"; counts from a capstone scan of each function's bytes at the
size its `CloneOriginal` call gives, scratch script `cw_reach.py`). All of it
is x87, i386 code of Capcom's.

**Without an x87, these mean nothing.** The shadow suite runs Capcom's i386
code beside ours; only the i686 hosted build can. The x86-64 build already
folds it away: `WantsShadow` is a constant `false` there (`hook/detour.h:150-154`),
so each `SelfTest` is dead and dropped. The blocks still compile on x86-64,
and on ARM64 they fail in the assembler, where `WantsShadow` is the real
function.

**Proposal (call 2):** the constant `false` covers every target that is not
i386 (`#if !defined(__i386__)` in place of `#if defined(__x86_64__)`), and
the scaffolding of these seven files moves behind `#if defined(__i386__)`
with its self-test. The six copies of the two helpers could become one
i386-only header. The blocks stay x87; they are not rewritten, since they
exist to run Capcom's x87 code.

### 3.2 `effect_kind_80.cpp:79`: the one window that is the game's

`EffectKind80_TrailStep` (`0x4873E0`) takes the screen difference of two
trail points. Capcom's bytes (`tools/pe_disasm.py 0x4873E0:200`):

    00487485  fld   dword ptr [esi - 0x20]
    00487488  fsub  dword ptr [esi]
    0048748a  call  0x5b9550            ; _ftol
    0048748f  fld   dword ptr [esi - 0x1c]
    00487492  fsub  dword ptr [esi + 4]
    0048749d  call  0x5b9550            ; _ftol

The subtraction runs under the ambient word, to nearest at 53 bits; `_ftol`
then sets chop for its one `fistp`. Ours (`effect_kind_80.cpp:79-84`) sets
chop first, then `flds`, `fsubs`, `fistpll`: **the subtraction rounds toward
zero.** Every other x87 block of ours that inlines `_ftol` does the arithmetic
first (the ten with arithmetic in the census list, read 2026-12-05).

When it matters: the 53-bit difference of two floats is inexact only when
one is below the other's last bit, and the integer part then changes only if
the larger one is a whole number. A probe on i686 (scratch
`order_probe.cpp`, `i686-w64-mingw32-clang++ -O2`, under `0x027F`) runs both
orders:

| a | b | Capcom's order | `FldSubFtol` |
|---|---|---|---|
| 160 | 1e-20 | 160 | **159** |
| -160 | -1e-20 | -160 | **-159** |
| 1e-20 | 160 | -160 | **-159** |
| 160 | 1e-14 | 160 | **159** |
| 160 | 4.7e-10 | 159 | 159 |
| 160.5 | 0.25 | 160 | 160 |
| 3 | 1 | 2 | 2 |

Whether a game input reaches it: the points come from
`EffectGte_ProjectPoint` through `Gte_Perspective`. In its two integer
branches a nonzero screen coordinate is at least about `1 / z`, near `2^-31`,
too large to vanish against a coordinate of a few hundred. Its third branch
(between the eye and the near plane) is floating point throughout and could,
by cancellation, give a coordinate near `2^-45`, which vanishes against a
whole-number coordinate above about 250. Reasoned, not measured: the
difference is reachable in principle and rare in practice.

**Meaning without x87:** X0-c's `_ftol` helper (truncate toward zero to 64
bits, keep the low dword; NaN and out of range answer 0) applied to
`static_cast<double>(a) - static_cast<double>(b)`. The double subtraction of
two floats is the x87 one at 53 bits, exactly: it cannot overflow or leave
the double exponent range, so the wide-exponent caveat does not reach it. No
rounding-mode parameter: the subtraction uses the default (nearest) and the
helper truncates. This matches Capcom's code and so needs no ledger entry;
the asm it replaces differs from Capcom's today, unledgered (call 1).

## 4. The 18 platform blocks

### 4.1 The exe hosts (rows 15-22)

`SetX87` is the exe host's copy of Capcom's start-up: it sets `0x027F`,
reads it back, and logs MXCSR without setting it. The Windows host builds
for i686 and x86-64; the Linux host is x86-64 only. Both are x86 by nature
(bound import slots, an x86 image layout), so the blocks stay asm behind an
architecture test, as the round's call X2 proposes.

What changes after the rewrite: on x86-64 the game's arithmetic is SSE, so
the state it depends on is MXCSR (rounding to nearest, flush-to-zero and
denormals-are-zero off), which the host logs but does not check. Call 6
proposes a check. An ARM64 host, when one exists (I73), has FPCR in the same
place: it should read FPCR and stop unless the rounding mode is
round-to-nearest and FZ, DN and AH are clear (the defaults). It sets nothing,
since nothing else sets it either.

### 4.2 The stack watch (rows 23-26)

Both files read the two words for one log line, the `fpu:` line that
[`crt-startup.md`](crt-startup.md) 4.1 measured with. Windows' stack watch
reads the x86 thread block anyway: x86 only. The POSIX one is a log line and a
refusal: x86 behind an architecture test, and on ARM64 the line logs FPCR
(`mrs` of `fpcr`, or `__builtin_aarch64_get_fpcr`), so a run still says what
its main thread runs under.

### 4.3 The own stack's carried word (rows 27-30)

`OwnStack` runs a function on a stack of its own: a fiber on Windows, a
`swapcontext` stack on POSIX. Each side keeps its own floating-point state
(`FIBER_FLAG_FLOAT_SWITCH`; glibc's x86 `swapcontext` saves the x87
environment and MXCSR, `own_stack.cpp:4-8`). With `callers_x87` set, `Run`
saves the caller's word and `Entry` loads it on the own stack before each run.
Two users set it: the MP3 decode (`audio/mp3.cpp:214`) and the snapshot's
jobs (`hook/snapshot.cpp:1729`). The two render stacks do not
(`render_d3d11.cpp:1097`, `render_sdlgpu.cpp:1877`).

What it protects: code on the own stack runs under the game's word, not the
stack's default (Windows' new-fiber default, or on POSIX the word of the
thread when the stack was made). Today that protects little.
`mp3.cpp:201-204` says minimp3's decode is SSE, with no x87 outside the
self-test's report (measured 2026-11-18). The snapshot's jobs hash and copy
memory. The carry keeps an invariant, not a measured result.

**On ARM64** the matching state is FPCR. Its rounding mode is the only part
our code could depend on (FZ, DN and AH are not set by anything in the tree).
Nothing in `src/` changes the rounding mode (2.2), and a `swapcontext` stack's
first context comes from the caller's thread. So nothing needs carrying for
correctness today. Call 4 proposes carrying the rounding mode all the same,
with `<cfenv>` (`fegetround` in `Run`, `fesetround` in `Entry`), which keeps
the spec's promise ("the run sees the caller's mode") on every target at the
cost of two library calls. The x86 path keeps `fnstcw` / `fldcw`, since x87
precision control has no `<cfenv>` form.

### 4.4 `FpuGuard` (rows 31-32)

The guard keeps the x87 word across every entry into a GPU API. It came in
with the Direct3D 11 backend (commit `340d3739`), whose message says the frame
after a driver's present converted wrongly the first time. The driver changed
the word; the guard puts it back.

After the rewrite the word still matters on i686: the 32-bit ABI returns a
`float` or `double` in `st(0)`, and a conversion through it rounds by the
word's rounding control; 64-bit integer conversions go through `fild` /
`fistp` (reasoned from the ABI and the counts in 2.2, not traced per site).
Precision control then no longer reaches any of our arithmetic.

**The non-x87 state needs the same guard.** Our `double` arithmetic is SSE2
on both x86 builds (section 6), so a driver that set flush-to-zero, or changed
MXCSR's rounding, inside a present would change the game's results silently.
On ARM64 the same holds for FPCR. Whether any driver does is not measured.
Call 3 proposes one guard of the floating-point control state per target (x87
word and MXCSR on x86, FPCR on ARM64), with a log line the first time a
restore finds the state changed. That line is the measurement.

## 5. The SSE side: MXCSR

- **Nothing of ours wrote MXCSR when this was read; since wave X4,
  `FpuGuard` puts its control bits back (section 10).** The base i686 DLL holds no `ldmxcsr`
  (`llvm-objdump -d bof3x.dll`, `D:\bof3x-runs\x87\base\build`), and `src/`
  calls no `_mm_setcsr`. `stmxcsr` appears only in the four reads of rows 18,
  22, 24 and 26.
- **The values measured:** `0x1F80` on Capcom's main thread at its first
  instruction and in a host program; `0x1FA0` (the precision flag sticky) on
  the injected thread ([`crt-startup.md`](crt-startup.md) 4.1). Rounding to
  nearest, FTZ and DAZ off, in every case.
- **What depends on it:** all of our `double` and `float` arithmetic on both
  x86 builds, which is SSE (section 6); `_mm_sqrt_sd` in `gte.cpp:257` and
  `323` (correctly rounded under MXCSR's rounding, so to nearest); and two
  `cvtps2dq` in minimp3's `mp3d_synth_granule`, which round by MXCSR. Our
  truncating conversions (`cvttsd2si`, `cvttss2si`) do not read it. `lrint` in
  `audio/sound_sdl.cpp:332-333` and `hook/wav_dump.cpp:405` rounds by the
  current mode; which unit the toolchain's `lrint` uses on i686 is not checked.
- **The intrinsics of probes 5.2:** `gpu.cpp:7`, `gpu_2.cpp:6` and
  `psx_gte_transform.cpp:3` include `<emmintrin.h>` and use **no** intrinsic
  (`grep "_mm_\|__m128\|__m64"`: none). So do `d3d.cpp:9` and `music.cpp:10`,
  whose asm fails first on ARM64. Only `gte.cpp` uses one: `_mm_sqrt_sd`
  twice. The ARM64 answer: drop the five unused includes, and in `gte.cpp`
  write the root as `std::sqrt` (IEEE square root, correctly rounded on SSE2
  and on ARM64 alike) or a one-line helper per target. No code here depends on
  a changed MXCSR rounding mode, because none is ever set.

## 6. What the i686 build computes `double` in

[`x87-yield-round.md`](x87-yield-round.md) section 6, call X1, says the i686
toolchain's "`double` arithmetic is x87 under the game's `0x027F`". Measured
otherwise, 2026-12-05:

- `i686-w64-mingw32-clang++ -dM -E` (clang 22.1.8) defines `__SSE2__`,
  `__SSE2_MATH__` and `__pentium4__`: the target's default processor is the
  Pentium 4.
- A probe prints `FLT_EVAL_METHOD=0`.
- `Gte_DepthRamp` in the base build's `gte.cpp.obj` divides with `divsd` and
  multiplies with `mulsd`; only the conversion to a 64-bit integer is
  `fldl` / `fistpll` in the compiler's own control-word window.
- `psx_gte_float.cpp:16` and [`psx-library-layer.md`](psx-library-layer.md)
  section 3 already say so ("which this toolchain compiles to SSE2").

So a rewrite in `double` is already fuzzed on i686 under the semantics x86-64
and ARM64 run (`FLT_EVAL_METHOD` 0), the conversions and the wide exponent
apart. A conversion is the helpers' business (X0-c). `long double` stays x87
on every x86 build. Call X1's option (a), a second hosted build under
`-msse2 -mfpmath=sse`, would change nothing for `double` (call 8).

## 7. The owner's calls

1. **`effect_kind_80.cpp`'s order.** The asm subtracts under chop; Capcom's
   code subtracts to nearest and then truncates (3.2; the probe gives 159
   against 160). *Recommended:* X2 rewrites it in Capcom's order, which needs
   no ledger entry. Until then the coordinator records the present difference
   as a known defect, closed by X2.
2. **The self-test scaffolding** (rows 1-13). *Recommended:* `WantsShadow`
   constant `false` on every target but i386, and the helpers and their
   `SelfTest`s behind `#if defined(__i386__)`, in X4; one shared i386-only
   header for the six copies.
3. **`FpuGuard`.** *Recommended:* guard the whole floating-point control
   state per target (x87 word and MXCSR on x86; FPCR on ARM64), and log the
   first restore that finds a change. Before X4's routes, so a driver that
   touches MXCSR shows up as a line, not as a hash difference.
4. **The POSIX own stack on ARM64.** *Recommended:* carry the rounding mode
   with `<cfenv>`; keep `fnstcw` / `fldcw` on x86. The other choice is to carry
   nothing, since nothing changes FPCR today. Rename `callers_x87` when it
   means more than x87.
5. **ARM64's start-up check.** *Recommended:* the ARM64 exe host (when it
   exists) and the POSIX stack watch read FPCR, log it, and stop unless it is
   the default; they set nothing.
6. **MXCSR in the x86 exe hosts.** `SetX87` logs MXCSR "not set". *Recommended:*
   stop unless MXCSR's masks, rounding, FTZ and DAZ are the default
   (`mxcsr & 0xFFC0` is `0x1F80`), as `0x027F` is asserted. The x86-64 game's
   arithmetic depends on it now that it is SSE.
7. **The round's call X2** (exe host and stack watch x86-only).
   *Recommended:* yes, as rows 15-28 propose.
8. **The round's call X1.** Its premise does not hold (section 6).
   *Recommended:* no second hosted build for `double`; keep the edge cases of
   X0-c's helpers on x86-64 and ARM64 as the check of the conversions.
9. **The unused `<emmintrin.h>`** in five files. *Recommended:* drop them in
   X4 (or with each file's own wave), with `gte.cpp`'s two roots in X1. No byte
   should move; `codegen_same` proves it.
10. **Windowed DirectX 6.** Capcom's windowed path did not promise
    `DDSCL_FPUSETUP`, so Direct3D may have set single precision there on period
    machines. *Recommended:* no action: the project's word is `0x027F`, the
    fullscreen promise and the measurement agree, and the port no longer runs
    DirectX 6.

**The owner's answers.** Calls 2, 3, 4, 5, 6, 7 and 9: the recommended answer
for each (the owner, 2026-12-06). Wave X4 does them
([`x87-yield-round.md`](x87-yield-round.md) 8.11). Call 1 was done by wave X2
(D445, closed by X2-c). Call 8: the round ran with no second hosted build
([`x87-yield-round.md`](x87-yield-round.md) 8.2). Call 10 has no answer recorded, and its recommendation is no action.
Call 9 now names three files, not five: `gpu.cpp`, `gpu_2.cpp` and
`psx_gte_transform.cpp` (`grep -rl emmintrin src` at `97596eb8`); `gte.cpp`'s
went with wave X1.

## 8. Not verified

(Of the record as written in wave X0. What wave X4 built is in section 9,
with its own list.)

- What any GPU driver does to MXCSR or FPCR inside a present: not measured
  (call 3 makes the measurement).
- What DirectX 6's windowed path did to the word on Windows of 2001, and in
  which window mode the 2026-09-20 measurement ran.
- That the game can reach the inputs where `effect_kind_80`'s order differs:
  reasoned from `Gte_Perspective`'s branches (3.2), not measured.
- The callee lists of rows 4, 6 and 8 beyond the named functions: a scan that
  follows calls to the next `ret` is a heuristic, and the counts in the table
  use only function sizes the source gives.
- The linear sweep of 2.1 can lose sync in data inside `.text`; the zero count
  of game-code `fldcw` agrees with [`crt-startup.md`](crt-startup.md) but was
  not checked by recursive descent.
- ~~glibc's `swapcontext` on ARM64 saving FPCR: from memory, not read.~~
  Read by X4-p (section 10): it saves and restores FPCR.
- Which unit `lrint` uses in the i686 runtime.
- The ABI paths of 4.4 (`st(0)` returns, `fild` / `fistp` conversions) were
  reasoned, not traced in the DLL site by site.
- The thread words of threads other than the game's (the SDL audio thread;
  Linux starts a thread at `0x037F`): no x87 code of ours was traced onto one.
- Nothing ran on the Pi or under the WSL; no game ran for this record.

Scratch (not in the tree): `D:\bof3x-runs\x87\x0w-scratch\cw_whole.py` (the
sweep of 2.1), `cw_reach.py` (the counts of section 1), `order_probe.cpp`
(3.2), `fem2.cpp` (section 6).

## 9. As built in wave X4 (unit X4-g, 2026-12-06)

Branch `x87/X4-g` from `b2e8795d`. Calls 2 and 9 done as the owner answered
them, and the one-time check of [`x87-yield-round.md`](x87-yield-round.md)
8.5 added. Measured against the round's base build
(`D:\bof3x-runs\x87\round`, read only).

### 9.1 Rows 1 to 13 (call 2)

- **One header for the twelve helper lines.** `src/game/platform/x87_word.h`
  holds `bof3::x87::kGameControlWord` (`0x027F`), `GetControlWord` (the
  `fnstcw`) and `SetControlWord` (the `fldcw`), all inside
  `#if defined(__i386__)`; off i386 the header is empty. The six files of rows
  1 to 12 (`core/prim.cpp`, `field/map_cells.cpp`, `field/sprite_draw.cpp`,
  `field/sprite_records.cpp`, `platform/psx_gte_float.cpp`,
  `platform/psx_gte_transform.cpp`) lost their own copies and name the
  header's with a `using`.
- **The self-tests behind the guard.** In each of the six files the shadow
  section (the helpers' users, the clones' signatures, `SelfTest`) and the
  `Inject`'s block that arms it are inside `#if defined(__i386__)`. What the
  live code shares stays outside: `map_cells.cpp`'s `HandlerFn`, and
  `sprite_draw.cpp`'s `State` and its constants (`sprite_2.cpp` uses them).
- **Row 13.** `gte.cpp`'s `LiveCountWord`, its `g_live` and its report are
  inside the guard; `Gte_DepthRamp` and `Gte_Perspective` keep the compare
  branch under `#if defined(__i386__)` and call ours straight through
  otherwise.
- **`WantsShadow`.** A constant `false` on every target but i386
  (`hook/detour.h`, `#if !defined(__i386__)` in place of
  `#if defined(__x86_64__)`); `hook/detour.cpp` defines the real function on
  i386 alone, so ARM64 does not get two definitions.

Measured:

- **i686: no byte moved.** `tools/codegen_same.py` by object, the base build
  against this one: 1149 objects, 0 differ (code and data), after the header,
  the guards and row 13.
- **x86-64: only dead code went.** `--by-function` against the base's
  x86-64 build: `Gte_DepthRamp` (148 instructions to 73) and
  `Gte_Perspective` lost the compare branch, which held an `fnstcw` behind a
  test of a clone pointer that x86-64 never sets; `DepthRamp` and
  `Perspective` are no longer separate functions, and `g_live` is gone. The
  other differences are line numbers in `Fatal` calls of files that grew or
  shrank, and the check's refusal in `Gte_Inject` (9.3).
- **ARM64.** X2-h's flags with `-fsyntax-only` pass on every changed file,
  but they passed at the base too: `-fsyntax-only` does not run the
  assembler, so the x87 lines never failed there. With `-c` (code
  generation) the six files and `gte.cpp` failed at the base on their
  control-word lines ("unrecognized instruction mnemonic") and compile now.

### 9.2 Call 9

`gpu.cpp`, `gpu_2.cpp` and `psx_gte_transform.cpp` no longer include
`<emmintrin.h>`; none used an intrinsic. i686 by object: the three objects
identical to the base's. With `-c` for ARM64, `gpu.cpp` and `gpu_2.cpp`
failed at the base on the header and compile now. 5.2 above still names
five files: `d3d.cpp`'s and `music.cpp`'s went before this wave, and
`gte.cpp`'s with wave X1.

### 9.3 `BOF3X_X87CW=1`: the one-time check

A developer switch, off by default, i686 only. With it set, the build reads
the x87 control word at the entry of one function of each kind the round
rewrote:

| Function | Wave | File |
|---|---|---|
| `Math_Ratan2` | X1 | `platform/gte.cpp` |
| `D3d_DrawPolyFT4` (a draw handler) | X1 | `platform/d3d.cpp` |
| `Sound_Tick` | X1 | `core/sound.cpp` |
| `EffectTrail_DrawCap` (drawn by effect kinds 52 and 80 and kind 48's trail) | X2 | `effect/effect_kind_51.cpp` |

It logs, under the tag `x87cw`:

- one line when it starts, naming the four functions;
- at once, the first reading that is not `0x027F`:
  `MISS: x87 control word 037F, not 027F, at the entry of Sound_Tick, Frame_Counter N (reading K)`;
- a summary at every power of two of readings, once a minute, and at the
  end of a hosted run (the DLL's two exits, `hook/dllmain.cpp`):
  `Frame_Counter N: every reading 027F - Math_Ratan2 a, D3d_DrawPolyFT4 b, Sound_Tick c, EffectTrail_DrawCap d`,
  or, after a miss,
  `NOT ALL 027F - other words in <function> m of n, ...; the first 037F at the entry of Sound_Tick, Frame_Counter N`.

The end line reads `at the end of the run, Frame_Counter N: ...`. The exe
host (`bof3x.exe`) and a game that is killed end without it: there the last
summary can lag the end by up to a minute. Read any `MISS` line for the
verdict and the last summary for the counts. Frame_Counter is the game's logic tick; under a shadow
fuzz it is a random value, since the fuzz writes it.

Any value other than `1` is a Fatal. On a build that is not i686 the switch
is a Fatal from `Gte_Inject`: the check would read nothing there.

**Off, the cost** is one byte compare and a branch not taken, at each
sampled function's entry; the call to `WordCheckRead` sits in a cold block
after the function's return. The first sampled call reads the switch and
turns the flag off when it is unset. Measured on i686 (`--by-function`,
instructions of the function body):

| Function | Base | With the check |
|---|---|---|
| `Math_Ratan2` | 93 | 100 |
| `D3d_DrawPolyFT4` | 154 | 160 |
| `Sound_Tick` | 175 | 180 |
| `EffectTrail_DrawCap` | 748 | 757 (registers allocated anew) |

Besides them only `DllMain` differs in the i686 DLL (131 instructions to
133: the two calls of `WordCheckEnd`, and its unwind table); `gte.cpp` gains
`g_word_check`, the counts, `WordCheckRead`, `WordSummary` and
`WordCheckEnd`.

**Shown both ways** (`BOF3X_SELFTEST_ONLY=1`, the hosted i686 build):

- every reading `0x027F` under `BOF3X_SHADOW=d3d_draw,sound,effect_2f`:
  `at the end of the run, Frame_Counter 0: every reading 027F - Math_Ratan2 0,
  D3d_DrawPolyFT4 20000, Sound_Tick 2535, EffectTrail_DrawCap 6000`;
- the miss under `BOF3X_SHADOW=gte_ratan2`, whose fuzz runs our
  `Math_Ratan2` under `0x037F` and `0x007F` on purpose: first `037F` at
  reading 748364, 1348789 of 2097152 readings other than `0x027F`;
- the miss in a build (not committed) that set `0x037F` before
  `Sound_Tick`'s sample: `MISS ... at the entry of Sound_Tick ... (reading 1)`;
- without the switch: no `x87cw` line; with `BOF3X_X87CW=2`: the Fatal.

**For a route run**, on the i686 build: add `--env BOF3X_X87CW=1` to the
route's `tools/input_run.py` command, with nothing else changed. A run that
does not enter an effect of kinds 48, 52 or 80 counts
`EffectTrail_DrawCap` 0; that is no miss.

### 9.4 What the census makes of it

`tools/width_census.py --list asm` has no notion of an `#if` guard: it
counts the two lines of `x87_word.h` as live `cw` blocks, the same as the
twelve they replace. Live `cw` rows went from 31 to 20 (the two of the
header and the 18 platform blocks of 1.2); row 13 left the list because
`gte.cpp` now calls the header's helper. `tools/x87_blocks.py`, regenerated,
gives the header's two rows the reach `uncalled` (it finds no caller of an
inline helper named through a `using`): they are called, by the self-tests
and the check, on i386 alone. Neither tool was changed; the TSVs are not
regenerated in this branch.

### 9.5 Not verified

- A route with the switch on: none ran for this record (the coordinator's).
- A miss on the exe host (`bof3x.exe`): its self-test with the switch on
  logs the counts (every reading `0x027F`, no end line); only the hosted
  build was shown firing.
- ARM64 beyond the compiler: `d3d.cpp` and `sound.cpp` still fail `-c` on
  their own `#error`s (`hook/cpu_context.h`, `sound.cpp`'s callee table), not
  on any line of this wave; nothing was linked or run for ARM64.

## 10. The platform blocks as built (wave X4, unit X4-p, 2026-12-06)

Rows 15 to 32 of section 1.2, as merged on `x87/round` (`5283106d`). The
line numbers of section 1.2 are the base's and no longer hold.

**One header holds every read and write:** `src/os/fp_control.h`
(`bof3::os::fp`), behind the architecture test: `StoreX87`, `LoadX87`,
`StoreMxcsr`, `LoadMxcsr` on x86; `Fpcr`, `SetFpcr` on ARM64; an `#error`
elsewhere. The 18 blocks leave their eight files. The census counts the
header's four.

| Rows | Call | As built |
|---|---|---|
| 15-22 | 6, 7 | `SetX87` in both exe hosts, x86 only. **New: a Fatal unless `mxcsr & 0xFFC0` is `0x1F80`.** `0xFFC0` is bits 6 to 15: DAZ, the six masks, the rounding control, FZ, and no sticky flag (Intel SDM vol. 1, 10.2.3). The log line ends "its control bits the default 0x1F80 (checked, not set)". Ledger: DIV-0094 |
| 23-26 | 5, 7 | The `fpu:` line, x86 only. On ARM64 the POSIX stack watch calls `RequireDefaultFpcr` (`hook/stackwatch.h`): it logs FPCR and stops unless its control bits are 0; it sets nothing. A later ARM64 exe host calls it where `SetX87` is called today (`exe_host_posix.cpp`, step 15) |
| 27-30 | 4 | Both own stacks call `fp::SaveCarried` / `fp::LoadCarried`: the x87 word on x86, the rounding mode by `<cfenv>` on ARM64. `callers_x87` is `callers_fp_mode`. The POSIX file's `#error` is gone. The Windows own stack is not wrapped in a test of its own: its asm is in the header's x86 arm |
| 31-32 | 3 | `FpuGuard` keeps the x87 word and MXCSR's control bits (FPCR on ARM64) at the eight GPU entries, restores on every exit, and logs the first change **for each register**, with the site, the value found and the value put back. The sticky flags of MXCSR are not compared and not restored: they differ from run to run (`0x1FA0`, `0x1FA1`, `0x1FA3`, `0x1FAB`, `0x1FBF` in this round's logs) |

**Measured at `SetX87` on the desktop:** MXCSR `0x1FA1` in the i686 exe
host, the moved base, the based x86-64 exe host and the Linux exe host in
the WSL: `0x1F80` under the mask. A build with the rounding control set on
purpose stops with the Fatal (i686 and x86-64; not tried on Linux).
`FpuGuard_SelfTest` runs first in each exe host's self-test and shows the
guard silent with no change and logging both registers with one.

**glibc's `swapcontext` on ARM64** (`sysdeps/unix/sysv/linux/aarch64`, read
by X4-p): `swapcontext.S` stores FPSR and FPCR and branches to
`__setcontext`, which loads both when the context's `FPSIMD_MAGIC` record is
present; `getcontext.S` writes that record. So each side keeps its own FPCR,
as on x86, and the carry is what gives the own stack its caller's mode.

**Not in the record before:** on x86-64 the own stack still carries the x87
word alone, which x86-64 game code no longer reads. MXCSR is kept for each
side by the fiber and by `swapcontext`; it is not carried.

**Not verified:** anything on ARM64 beyond the compiler (`RequireDefaultFpcr`,
`FpuGuard`'s FPCR arm, the carry: none has run); `os/posix/own_stack.cpp`
compiled for aarch64 Linux (the desktop has no sysroot; the Pi's list shows
it); `kFpcrControl`'s bit positions, from memory of Arm's FPCR layout and not
checked against the document; the eight real `FpuGuard` sites in a run that
draws frames (the end pass); the MXCSR Fatal firing on Linux.
