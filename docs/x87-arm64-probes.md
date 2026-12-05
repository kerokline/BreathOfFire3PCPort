# The x87 round's probes on ARM64 (the Raspberry Pi 4)

**Status:** MEASURED (2026-12-03, the owner's Raspberry Pi 4; `main` at `7d9a342c`, the tree compile at
`7d9a342c` too). Prep for the x87 rewrite (IDEAS I75 step 1), and I75's first step 1, the Pi probe
([`platform-probes.md`](platform-probes.md) 5), which this runs. No game data is on the machine and no game code
ran: the probes hold layout constants, the tree compile is `clang++` with no link, and the floating-point probe is
section 3's twenty lines.

The x87 rewrite is proved on Windows, in the 32-bit hosted fuzz, where Capcom's code and the rewrite run side by
side; an ARM64 machine cannot run that. What the Pi can answer is what the rewrite is *for*: what the target
compiler does with the C++ that replaces the asm, and which of the tree's files the target refuses. Sections 3 to
5 are that; section 6 is what the round should take from it.

## 1. The machine

| | |
|---|---|
| Board | Raspberry Pi 4 Model B Rev 1.4, 8 GB (7.6 GiB seen), 2 GB of swap |
| Processor | 4 x Cortex-A72 (r0p3), 1.8 GHz; features `fp asimd evtstrm crc32 cpuid` |
| System | Debian 13 (trixie), kernel `6.18.65+rpt-rpi-v8` |
| Address space | **39-bit virtual addresses** (`CONFIG_ARM64_VA_BITS=39`): user space ends at `0x8000000000` (512 GB) |
| Pages | 4 KB (`CONFIG_ARM64_4K_PAGES`, `getconf PAGESIZE` 4096) |
| `vm.mmap_min_addr` | 4096 |
| Binder | `CONFIG_ANDROID_BINDER_IPC=y`, `CONFIG_ANDROID_BINDERFS=y` (Waydroid's precondition, I75) |
| Vulkan | `vulkaninfo --summary`: V3DV (Mesa 26.2.7), "V3D 4.2.14.0", API 1.3.354; llvmpipe also listed |
| Compilers | GCC 14.2.0; Debian clang 19.1.7; `g++-x86-64-linux-gnu` 14.2.0 (the cross headers for section 5's control) |

The kernel facts are `/proc/config.gz`; the rest are the commands named.

## 2. The low-memory and window probes

`tools/platform_probe/lowmem_probe.cpp` and `window_probe.cpp` as they are, built with
`g++ -std=c++20 -O1` once with `-no-pie` and once with `-pie`, each run once.

| Probe | `-no-pie` | `-pie` |
|---|---|---|
| `lowmem_probe` | `result: ok (0 counted lines failed)` | `result: ok (0 counted lines failed)` |
| `window_probe` | `result: ok (0 counted lines failed)` | `result: ok (0 counted lines failed)` |

**The window did not land at its hint.** Both window runs print `hint 0x200000000000: landed at 0x7e00000000`.
32 TB lies past a 39-bit address space, so the kernel took the hint as a hint and placed the 8 GB reservation
below its top; the probe's trim to a 4 GB boundary kept `0x7e00000000`. Every other machine in
[`platform-probes.md`](platform-probes.md) 6 landed at the hint. Nothing failed, and the probe and
`src/os/posix/addr_window.cpp:61` read the address `mmap` returns, not the hint; but this is the first machine
where the two differ, and a design note or log line that says the window is "at 32 TB" is wrong here. The second
hint, `0x4000000000` (256 GB), fits a 39-bit space and was not reached.

Not run: `vulkaninfo`'s full feature list against DXVK-native's requirements, and a DXVK-native start; Waydroid.

## 3. What the compiler does with C++ that stands in for x87

The rewrite's claim is that C++ gives the x87 bits. Three things decide whether the same C++ gives the same bits
on ARM64, and each was measured here with one program
(`g++ -std=c++20 -O2`, GCC 14.2.0; the source is below):

```cpp
#include <cfloat>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstring>
volatile double big=3e9, nanv=NAN, neg=-3e9;
volatile double da=0.1, db=3.0, dc=-0.3;
int main(){
 printf("sizeof(long double)=%zu LDBL_MANT_DIG=%d FLT_EVAL_METHOD=%d char signed=%d\n",
        sizeof(long double),LDBL_MANT_DIG,FLT_EVAL_METHOD,(char)-1<0);
 printf("(int)3e9=%d (int)NaN=%d (int)-3e9=%d (int64)NaN=%lld\n",(int)big,(int)nanv,(int)neg,(long long)nanv);
 double r=da*db+dc; double f=std::fma((double)da,(double)db,(double)dc);
 uint64_t a,b; memcpy(&a,&r,8); memcpy(&b,&f,8);
 printf("a*b+c=%016llx fma=%016llx contracted=%d\n",(unsigned long long)a,(unsigned long long)b,a==b);
}
```

| | `-std=c++20 -O2` | `-std=gnu++20 -O2` | `-std=c++20 -O2 -ffp-contract=off` |
|---|---|---|---|
| `sizeof(long double)`, `LDBL_MANT_DIG` | 16, **113** | 16, 113 | 16, 113 |
| `char` signed | **no** | no | no |
| `(int)3e9`, `(int)-3e9`, `(int)NaN` | **`0x7FFFFFFF`**, `0x80000000`, 0 | the same | the same |
| `0.1*3.0 + -0.3` | `3c80000000000000` = the fused result | the fused result | `3c90000000000000`, not fused |

`-S` of the same file holds two `fmadd`/`fmsub` in both language modes without the flag.

What each means for the round:

1. **`long double` is IEEE binary128 here, computed in software.** On x86 GCC and clang (the Linux build and the
   llvm-mingw Windows builds) it is the x87 80-bit type, and its arithmetic is x87 instructions, which the game's
   control word `0x027F` rounds to 53 bits. So C++ written in `long double` is exact on x86 *because* it is x87,
   and on ARM64 it is a different, slower computation with no error from the compiler. Section 4 counts it.
2. **GCC fuses multiply-add on ARM64 even in ISO mode.** The project builds with `CMAKE_CXX_EXTENSIONS OFF`
   (`-std=c++20`), and the product was still fused. I75 named `-ffp-contract=off` as a flag to settle; it is
   measured as required, and no file under `CMakeLists.txt` or `cmake/` sets it today
   (`grep -rn ffp-contract CMakeLists.txt cmake`). clang's default (`on`, fusing within one expression) was not
   measured here and wants the same flag.
3. **A float-to-int cast saturates.** `(int)3e9` is `0x7FFFFFFF` on ARM64. Capcom's `_ftol` (`0x5B9550`)
   truncates to 64 bits and keeps the low dword, `0xB2D05E00`; a 32-bit `fistp` answers the integer indefinite,
   `0x80000000`. The cast is undefined behaviour in C++ for an out-of-range value, so it differs by machine and
   by optimiser. NaN happens to agree (0 either way). Every conversion the rewrite writes goes through a helper
   that states the x87 answer for out-of-range and NaN, as `Ftol` in `src/game/effect/effect_kind_66.cpp:82`
   already does.
4. **`char` is unsigned.** I75 named `-fsigned-char`; confirmed.

`FLT_EVAL_METHOD` is 0 on ARM64 (each operation in its own type), as SSE2 on x86-64. The x87 at `0x027F` is not
quite that: its significand is 53 bits but its exponent range is the 80-bit one, so a result that underflows or
overflows a double in an intermediate is not rounded there. The hosted fuzz is where that edge is decided; it is
named here so the fuzz's inputs include it.

## 4. The `long double` files: outside the 111

`tools/width_census.py --counts` counts asm blocks: 111 live x87 blocks in 46 files (`asm_x87_live`,
`asm_x87_live_files`). It does not count C++ written in `long double`, the "x87 as the original has it" form of
`effect_4e.cpp` (a `using LD = long double;`, `X` / `XI` / `Fstp` / `Ftol` helpers, the arithmetic in between).

- `grep -rlw "long double" src`: **27 files**, none of them a fuzz file; 89 uses
  (`grep -rwo "long double" src | wc -l`).
- 15 of the 27 are among the census's 46 x87 files (an asm helper such as `F()`'s `flds` in
  `effect_kind_a8.cpp`); **12 hold no x87 asm**.
- **11 of the 27 compile and assemble for ARM64 today** (section 5's codegen pass): `effect_gte.cpp`,
  `effect_kind_18_sub_17.cpp`, `_18_sub_1c`, `_18_sub_21`, `_18_sub_44`, `_18_sub_5b`, `effect_kind_34.cpp`,
  `_5d`, `_66`, `rest_3g.cpp`, `rest_4f.cpp` (all under `src/game/effect/`). The twelfth with no asm,
  `src/game/platform/psx_gte_float.cpp`, fails on its two control-word blocks.

So the census's 111 is the count of what an ARM64 compiler *refuses*; it is not the count of what changes
behaviour on ARM64. These 11 files would build, link and run with different bits, which is the silent fork
`CLAUDE.md` rule 4 is about. The other 16 would join them as soon as their asm helpers are rewritten, unless the
rewrite takes their arithmetic too.

**The census's `long_double` row** (added 2026-12-05 at `9d82f217` by the x87 round's unit X0-l, after this
measurement; the class is in `tools/width_census.py`'s docstring). A use is a token of the blanked source, so a
comment is not one: `long double` spelled (`spelled`), a use of a name declared as the type, such as `LD`
(`alias`), and a literal with the `L` suffix (`literal`). `--list long_double` prints the rows; `--check` refuses
a new one. At `9d82f217` it reads **229 uses in 25 files** (`long_double_live`, `long_double_live_files`): 77
spelled in 25 files, 120 `LD` uses in 16, 32 literals in 11. The grep above counts 27 files and 89 uses; its other
12 uses are comments. Two of the 27 hold `long double` only in a comment: `rest_4f.cpp` (line 26, which says
its arithmetic is done in `long double`; no code there names the type) and `psx_gte_float.cpp` (line 17, which
says `long double` is not used). So `rest_4f.cpp` is not a silent fork for this reason, and the files with no
x87 asm that do use `long double` are 10.

## 5. The tree compiled for ARM64

`tools/linux_probe/linux_tree.py`'s method for `aarch64-linux-gnu`, clang 19.1.7, the headers at the pinned
versions (SDL `release-3.4.16`; DXVK `b1a1c99a` with its `include/native/directx` submodule), fetched beside the
repository and passed with `--sdl` and `--dxvk`.

**This used two options not in `main`:** `--target T` (the script names `x86_64-linux-gnu` in its `clang++`
line; with a target that is not x86, `__cdecl` is defined empty, one calling rule and no `ms_abi`, and `--write`
and `--check` are refused because `analysis/linux_tree.tsv` is the x86-64 list) and `--codegen` (`-c -O0 -o
/dev/null` in place of `-fsyntax-only`, so the assembler reads each asm block; a new reason `asm` for a
constraint, register or mnemonic error). This PR is documents only; the script's change is on the Pi and follows
as its own PR.

| Run | Files | Compile | Do not | By reason | Time (4 jobs) |
|---|---|---|---|---|---|
| x86-64, `--check` (the control) | 847 | 847 | 0 | | 33 min 38 s |
| ARM64, syntax only | 847 | 780 | 67 | asm 50, type 10, name 7 | 30 min 5 s |
| ARM64, codegen | 847 | 765 | 82 | asm 65, type 10, name 7 | 33 min 58 s |

12 Windows-only files are left out of each (`WINDOWS_ONLY`). **The control:** the x86-64 run's `--check` printed
`linux_tree --check: ok (0 files wait)`, the committed list, so the Pi's clang agrees with the machines that made
it and the ARM64 differences are the target's. (A first x86-64 run before the cross headers were installed failed
845 files on `<cstddef>`; the script names only a missing `*.h`, so it called those `type`.)

**Syntax alone misses 15 asm files.** clang's front end checks a constraint (`"=t"`, x87's top of stack) but not
a mnemonic; `fpatan` in a template with ordinary constraints passes `-fsyntax-only` and fails only in the
assembler. An ARM64 count from `-fsyntax-only` is short.

### 5.1 The asm files against the census

The census's live asm sites by class (`analysis/width_census.tsv`, `site` rows of class `asm`): x87 111, stack 34,
control word 32, other 30, `fs` 1, in 83 files. Against the 65 files that fail on asm in the codegen run:

- **All 46 files with an x87 block fail, and no x87 failure lies outside them.** For x87, the census's count is the
  ARM64 assembler's.
- 63 of the 65 are census files. The other two, `src/render/render_d3d11.cpp` and `render_sdlgpu.cpp`, fail in
  `src/render/render_common.h:26-27`, `FpuGuard`'s `fnstcw` / `fldcw`, which the census counts once in the header.
- 20 census files do not fail on asm: headers no ARM64 file includes (`task_switch_i686.h`,
  `task_switch_x86_64.h`), files behind an `#error` that stops them first (5.2), Windows-only ones, and blocks
  already behind an architecture test.

### 5.2 The 17 that fail for another reason

Each was compiled again alone to read its first error. 14 stop on an `#error` the code already carries, naming the
seam:

| Seam | Files | The error |
|---|---|---|
| The task switch | `game/core/task.cpp`, `hook/snapshot.cpp`, `hook/task_census.cpp` | `task_switch.h:57`: "no switch for this architecture (an ARM64 variant: x19..x28, fp, lr, d8..d15 on sp; docs/x64-build-design.md 7.5)"; the other two through `kStackSize`, `kEntrySlot` |
| The CPU context | `game/platform/magic_080.cpp`, `game/platform/win_main.cpp` | `hook/cpu_context.h:40,51,64`: no program counter, no stack pointer for this architecture |
| The crash catcher | `hook/crash_posix.cpp` | no `#error`: `REG_EIP`, `REG_ESP`, `REG_EFL`, `mcontext_t::gregs` are x86's |
| Register entries | `game/scenario/scena_09.cpp`, `scena_15.cpp`; `game/battle/battle_3.cpp`; `game/field/event_cond.cpp` | "no ecx entry for this architecture"; `Battle_StatusTint`, `ScriptFlags_Clear40`: "no entry for this architecture" |
| The control word on a placed stack | `os/posix/own_stack.cpp`, `os/posix/placed.cpp` | "the x87 control word is carried on x86 alone; this architecture needs its own answer"; "written for x86, as os/own_stack is" |
| The exe host | `hook/exe_host_posix.cpp` | "the Linux exe host is the 64-bit build alone (the import slots' thunks, bind.h)" |

Three have no guard:

- **`game/core/mode_tasks.cpp`:** `__builtin_setjmp` (line 304) and `__builtin_longjmp` (line 114): "not supported
  for the current target" in clang on ARM64.
- **`game/platform/gpu.cpp`, `gpu_2.cpp`, `psx_gte_transform.cpp`:** they reach `xmmintrin.h` / `mmintrin.h`,
  x86's SSE and MMX intrinsics ("only meant to be used on x86 and x64 architecture"). `psx_gte_transform.cpp`
  also holds two control-word blocks in the census.

## 6. What the x87 round should take from this

1. **Its scope is the 111 blocks and the 27 `long double` files.** Every `long double` in the game's code
   becomes `double` with the x87 edges stated, or a named type whose meaning on each target is written down; the
   hosted fuzz proves the files as it proves the blocks. A census row for `long double` (live, by file) would keep
   the count honest, as `asm_x87_live` does for the blocks.
2. **`-ffp-contract=off` on every target, and `-fsigned-char`,** before the first rewritten file is compared on
   ARM64. The first is measured as required (section 3).
3. **One set of conversion helpers** for `_ftol`, `fistp` at each width and `frndint`, each with its out-of-range
   and NaN answer, and no bare cast from a floating type to an integer in rewritten code.
4. **The control-word sites have an ARM64 meaning chosen, not dropped:** the 32 control-word blocks, `FpuGuard`,
   and `own_stack.cpp`'s carried word (5.2). If no x87 remains, the question is what the game's `fldcw` writes
   *mean* (the rounding mode a later conversion uses, or nothing), and the census's 32 are where it is answered.
   The SSE intrinsics (5.2) carry MXCSR, the same question for SSE.
5. **`Math_Ratan2` (`src/game/platform/gte.cpp:291`, 70 call sites) wants its own fuzz.** It runs `fpatan` at the
   full 64-bit significand (precision control does not touch it), then two `fmul` at 53 bits and `_ftol`'s
   truncation. No C library's `atan2` is specified to give x87's `fpatan` bits; the integer answer differs only
   where the scaled angle lies near a whole number, so the fuzz's inputs belong there. An ARM64 machine can give
   a reference closer than the x87's own (`atan2l` in binary128, section 3); it cannot give x87's answer. `fsqrt`
   is correctly rounded on both and needs no such care, x87's wide exponent apart.
6. **The 39-bit address space is the case to remember for the based image** (section 2): the window lies where
   `mmap` puts it, not where it was asked for.

Not measured: clang's contraction default on ARM64, any rewritten function on ARM64 (none exists), and anything
in section 5.2 beyond its first error.
