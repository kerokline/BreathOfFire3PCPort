# The native macOS build, on Metal: the round outline

**Status:** DRAFT (2026-12-13; staged at the owner's word). **Wave M0 ran
2026-12-14** on GitHub's runners and the desktop (section 3, "Wave M0 as
run"); the waves after it are not launched. **Every call of section 6 is
answered (the owner, 2026-12-16)**; wave M1 waits for the owner's word. IDEAS I73. Every line that names the source was read at
`1fa158ed` on the Windows desktop. No Mac ran anything for this document: what
is known of macOS is the two probes of 2026-11-30 and 2026-12-01 on GitHub's
runners ([`platform-probes.md`](platform-probes.md) 3 and 6). A line that says
"from memory" is the writer's memory of macOS and is not a measurement; section
7 lists them. The sizes of the waves are a plan.

**What the round is for:** a native ARM64 macOS build of the tree that runs the
game on the owner's Mac, draws through Metal by SDL's GPU API, and gives the
64-bit builds' state hash on the ten routes. It is the last build
[`HANDOFF.md`](HANDOFF.md) item 5 names before 1.0.

**What is already decided** (not asked again in section 6):

- ARM64 only, native, no Rosetta build (the owner, 2026-11-30; I73 Outcome).
- The based image. ARM64 macOS kills a program whose `__PAGEZERO` is under
  4 GB, so the narrow image cannot exist there
  ([`platform-probes.md`](platform-probes.md) 3, item 1).
- Metal's shaders are MSL text made from the committed SPIR-V by `spirv-cross`
  ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 6, call 8).
- The betas ship signed ad hoc and not notarised (stage D doc 7, call 6, as
  [`HANDOFF.md`](HANDOFF.md) item 5 records it).
- The build goes in a later beta or in 1.0 (the owner, 2026-12-07). **Since
  2026-12-13: it waits for 1.0**; the RecompLauncher round goes first, in a
  0.4.1 release ([`recomplauncher-round.md`](recomplauncher-round.md) 6, call 14).
- The least version is macOS 15, and the first builds are Apple silicon
  alone (the owner, 2026-12-13; section 6, calls 8 and 11).
- The calls of 2026-12-16 (section 6, "Answered 2026-12-16"): a session on the
  owner's Mac runs the game; `bof3x.app`; the home under Application Support;
  SDL static; the Android stack switch; the spawn flag; a Python in the app.

## 1. Where the tree stands for macOS

### 1.1 What already holds

| Piece | State | Source |
|---|---|---|
| The address space | The window probe passes on `macos-15`, ARM64, with the linker's defaults: a 4 GB window at `0x200000000000`, the image, the pool's links, the stack switch, the arena, and the code-word lookup (2.96 ns a call against 2.67 ns) | [`platform-probes.md`](platform-probes.md) 6 |
| The low 4 GB | On ARM64 macOS nothing below 4 GB can be mapped at all. So the system does there what the low fence does on Linux: a narrow word used as an address faults | [`platform-probes.md`](platform-probes.md) 3, the first table row |
| The processor | The ARM64 round's seams are in `main` (PR #331): the task switch, the 14 register entries, the divide helpers, the control register, the crash catcher's ARM64 arm. The game runs on the Pi and on the owner's Switch | [`arm64-linux-round.md`](arm64-linux-round.md) 3; [`android-round.md`](android-round.md) 11 to 13 |
| Code words | The based host writes no instruction and maps nothing of the window executable. A data write in the window asks for read-write, not read-write-execute (`src/hook/detour.cpp:271`..`272`) | [`arm64-linux-round.md`](arm64-linux-round.md) 1.3, row 7 |
| A build with no Direct3D 11 | `BOF3X_D3D11=OFF`: no DXVK, the SDL GPU backend alone. Its comment names "macOS later" (`CMakeLists.txt:183`..`200`). Android builds this way | [`android-round.md`](android-round.md) 9.3, seam 1 |
| A stack switch with no `ucontext` | `Bof3Os_StackSwitch`, our own instructions for aarch64 and x86-64, written for Android (`src/os/posix/stack_switch.h`, `own_stack.cpp:237`..`414`) | [`android-round.md`](android-round.md) 10.1, N1-u |
| A start with no `.preinit_array` | Android maps the window from the library's first constructor (`src/hook/exe_host_posix.cpp:246`..`257`) | [`android-round.md`](android-round.md) 9.3, seam 3 |
| The renderer's device | The device is asked for what is used, depth clip is on, and the formats are tested before the first texture (stage S5a's 5B, built as the ARM64 round's A3-d) | [`arm64-linux-round.md`](arm64-linux-round.md) 3, "Depth clip on" |
| Sound, pad, window, movies, music | SDL3 for the first three; our own AVI and video decoders and minimp3 for the rest. None asks the system for a codec | [`replacing-mci.md`](replacing-mci.md) 8; [`mp3-decoder.md`](mp3-decoder.md) |
| The launcher | Dear ImGui on SDL3 from one source; it starts the game with `fork` and `execve` (`src/os/posix/process.cpp`) | [`launcher-portable.md`](launcher-portable.md) |
| A CI Mac | The `Probes` workflow has a `macos` job on `macos-15` and `macos-15-intel` (`.github/workflows/probes.yml:37`..`45`) | the workflow |

### 1.2 What no machine has done

- **No file of `src/` has been compiled for macOS** (true when this was
  written). Since wave M0: 844 of 859 compile on the runner, and the list
  holds the 15 that do not. `src/` still holds no `__APPLE__` test.
- **No Metal shader exists** (true when this was written). `kShaderRows` is
  2, SPIR-V and DXBC (`src/render/render_sdlgpu.cpp:596`). Since wave M0:
  `src/render/shaders_msl.h` (5D's text) and `tools/platform_probe/gpu_probe.cpp`
  (5E) exist and run on the runner's Metal device; no game file uses them.
- **The game has not run on 16 KB pages.** Apple silicon uses 16 KB pages.
  The Pi and the Switch use 4 KB. The probes passed on 16 KB; the 16 KB
  emulator image was not run with the game
  ([`android-round.md`](android-round.md) 15.4).
- **Nothing of ours has run on a Mac with a screen.** The runners are virtual.
- **No release job, no player's page.** The preset and `cmake/macos_target.cmake`
  are wave M0's (M0-b); they build SDL and the probes, not the game.

### 1.3 The seams

Each row is a place where the Linux build does what macOS does not allow or
does not have. "Where" is today's source.

| # | Seam | Where | What macOS needs |
|---|---|---|---|
| 1 | **The build target** | `CMakePresets.json` has six presets and none for a Mac; `cmake/linux_target.cmake` is the one POSIX desktop target; SDL is built shared off Windows because DXVK opens it by name (`CMakeLists.txt:96`..`110`) | A `macos-arm64` preset, a `cmake/macos_target.cmake`, `BOF3X_BASED=ON`, `BOF3X_D3D11=OFF`, SDL's Metal support on and its Vulkan support off. With no DXVK, SDL can be static (call 4) |
| 2 | **The start before any initialiser** | A `.preinit_array` entry maps the window first (`exe_host_posix.cpp:261`). It is an ELF section | Mach-O has no such section. The road Android took, the first constructor by priority, or a small program that maps the window and then loads the game as a library. What order dyld gives is to be measured, not assumed |
| 3 | **The loaded image's extents** | `dl_iterate_phdr` and `<link.h>`: `crash_posix.cpp:68`, `:474`; `os/posix/module.cpp:9`, `:63`, `:116`; `exe_host_posix.cpp:994`..`1027` (`__ehdr_start`) | dyld's image list and the Mach header, for the same three answers: the engine's own range, a module's range by address, the build's identity note |
| 4 | **`/proc`** | `env.cpp:84` (`/proc/self/exe`), `memory.cpp:111` and `addr_window.cpp:137`, `:227` (`/proc/self/maps`), `running.cpp` (`/proc/<id>`) | The program's own path, the process's map and the list of processes by the system's calls. `lowmem_probe.cpp`'s `__APPLE__` arms already list a process's free ranges through Mach and are ours to read |
| 5 | **A mapping at one place and no other** | `MAP_FIXED_NOREPLACE`: `memory.cpp:45`, `addr_window.cpp:62` | macOS has no such flag, and a hint is moved without a word ([`platform-probes.md`](platform-probes.md) 3.1). The probe's way: `mach_vm_allocate` with `VM_FLAGS_FIXED`, which refuses a used range |
| 6 | **The low fence** | `addr_window.cpp` reserves [64 KB, 4 GB) | Nothing to reserve: `__PAGEZERO` holds it (1.1). The seam is a test that says so at start, and stops by name if it is ever false |
| 7 | **The load address** | `FixLoadAddress`: `personality(ADDR_NO_RANDOMIZE)` and a second start (`process.cpp:233`) so an EXACT quicksave finds its code | macOS has no `personality`. The launcher starts the game, and `posix_spawn` has a flag that turns the slide off (from memory; "not tried", [`platform-probes.md`](platform-probes.md) 3, item 3). Or the Android answer: takes load by name only (call 6) |
| 8 | **The signal context** | `cpu_context.h:44`, `:57`, `:72` and `crash_posix.cpp:159`..`178`, `:344`..`387` read Linux's `mcontext_t` (`c.pc`, `c.sp`, `greg_t`) | Darwin's context has other names and is reached through a pointer (measured in M0-c). **Both signals come:** an unmapped word raises `SIGSEGV`, a mapped page without the access raises `SIGBUS` (M0-c); the window probe's nine words were reserved pages and all raised `SIGBUS` ([`platform-probes.md`](platform-probes.md) 6). Every handler that waits for one signal is read: the crash catcher, `text.cpp`'s fault, the stack watch, the task guard |
| 9 | **The stacks** | `own_stack.cpp` and `placed.cpp` take `getcontext`, `makecontext`, `swapcontext` unless `__ANDROID__` (`own_stack.cpp:37`..`46`, `placed.cpp:22`..`26`) | macOS marks the three as deprecated (from memory; "not looked up", [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 7). Proposed: the Android body, which needs none of them (call 5) |
| 10 | **The assembler's spelling** | `:lo12:` page relocations in `task_switch_aarch64.h:136`, `:246`, `:325` and `register_entry_aarch64.h:46`..`77`; `.type`, `.size`, `.hidden` in `own_stack.cpp:241`..`308` | Mach-O spells them `@PAGE` and `@PAGEOFF` and has no `.type` or `.size`; the header says so itself (`register_entry_aarch64.h:30`..`33`). One macro pair for the two spellings. The `_` prefix is already `BOF3_SYM`'s (`common/asm_name.h:19`) |
| 11 | **Apple's ARM64 calling rule** | `task_switch_aarch64.h:261`, `:277` save and load `x18`. `register_entry_aarch64.h:26`..`28` forwards stack arguments "where they lie" | Apple reserves `x18` and packs stack arguments by their own size, and passes every variadic argument on the stack (from memory). Each asm block and each entry with more than eight arguments is read against Apple's rule, as `asm_by_abi.py` read the x86-64 blocks against Win64's |
| 12 | **16 KB pages** | The stack's guard is already 16 KB (`exe_host_posix.cpp:126`); `.stub`'s first `0x3000` bytes share the header's page and do not fault ([`based-image-design.md`](based-image-design.md) 2.5) | The first run of the game on 16 KB pages. Every `0x1000` that means "a page" is read; the page size comes from `sysconf` already in `memory.cpp:36`, `module.cpp:60`, `crash_posix.cpp:486` |
| 13 | **Small names of the C library** | `pipe2` (`crash_posix.cpp:490`), `renameat2` (`file_move.cpp:57`), `clock_nanosleep` (`named_event.cpp:142`), the semaphore calls (`named_event.cpp:26`, `:109`), `syscall(SYS_gettid)` (`env.cpp:108`) | Each has a Darwin form or the fallback the file already holds for Android. The compile list (wave M0) names every one; this row is the ones a grep shows |
| 14 | **The file system** | `os/posix/case_fold.cpp`, `os/case_check.h`: written because Linux's file systems tell `DAT` from `dat` | A Mac's default file system does not (from memory). The fold must not break there, and a path check that expects a miss must be read |
| 15 | **The home** | `BOF3X_HOME`, else the program's folder (`src/common/home.h`) | A program inside an app bundle cannot write beside itself, and a downloaded app may be run from a read-only place (from memory). The home is then a folder under the user's `Library` (call 3) |
| 16 | **Metal** | `render_sdlgpu.cpp:596`..`635`, the shader table | The MSL row (stage S5a's 5D) and what it must keep: `invariant` on the position, the two `fma`s, the arithmetic's order ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 1.3). The window at a Retina density. The launcher's own 2D renderer |
| 17 | **The install** | The setup runs `tools/importer.py` on the player's Python 3.11 with Pillow and capstone; the tarball holds no Python (`README.md:116`); a PSP source and the PC logo movie take the player's `ffmpeg` | A new Mac has no Python 3.11 (from memory), and a program started from the Finder does not get the shell's `PATH`, so a Homebrew `ffmpeg` is not found by name (from memory). How the player gets both is call 7 |
| 18 | **The package** | `tools/make_release.py --linux`; `release.yml` has no Mac job | An app bundle or a folder (call 2), an icon, an ad hoc signature on every binary, the release job, and the player's page with the steps past Gatekeeper |

Not a seam, by reading: the arithmetic (no x87, `-ffp-contract=off` and
`-fsigned-char` on every target), the code words, the write-then-execute rule
(the based host needs no executable page of its own making).

## 2. What "done" means

The ARM64 round's rule holds: Capcom's code is i386 and cannot run on the Mac,
so the proof is against our own 64-bit builds.

1. **The state hash on the ten routes**, on the owner's Mac, identical to the
   64-bit references tick for tick, on the terms the Pi's proof 1 was accepted
   on ([`arm64-linux-round.md`](arm64-linux-round.md) 3, "Proof 1 as run").
2. **The arithmetic headers run native.** `tools/probes/x87_native_probe.cpp`
   prints the expected file on Apple silicon. No game data, so a runner can
   do it, and it comes first.
3. **The takes load across.** A portable quicksave of the x86-64 Linux or
   Windows build loads on the Mac and the run goes on with the same hash, and
   the reverse.
4. **The picture.** Frame 900 of the ten routes against the Linux SDL GPU
   shots, every different pixel counted. The GPU probe's digests on Metal
   against llvmpipe's.
5. **The other builds do not move.** `codegen_same.py` on i686, the based
   x86-64 and the aarch64 Linux build; the self-tests and `BOF3X_SHADOW='*'`
   at 0; the Pi's and Android's compile lists still pass their `--check`.
6. **The compile list is zero and held.** A committed list for the Mac target
   with a `--check`, and a `build.yml` job that builds and links on a Mac
   runner.
7. **A person's play.** The owner at the Mac: the launcher, a setup from a
   disc, a window, full screen, the sound by ear, a pad, a movie, a quicksave.

A seam is **fully written or it stops with a `Fatal`** (hard rule 4).

**Game data never goes to a runner** (hard rule 1). So proofs 1, 3, 4's shots
and 7 run on the owner's Mac alone. A runner compiles, links, runs the probes
and whatever self-test needs no game file.

## 3. The waves

### Wave M0, the preparation (no game code changes behaviour)

All of it runs on GitHub's runners or the desktop. None needs the owner's Mac.

| Unit | What | Proof |
|---|---|---|
| **M0-l** the list | `tools/linux_probe/linux_tree.py` given a Mac target (`arm64-apple-macos`), run on `macos-15`: how many of the 850 files compile, and a reason for each that does not. The list committed with `--write` and `--check`, as the aarch64 and Android lists are. **I73's first probe, never run** | the runner's list equals the file |
| **M0-b** the build | The preset and `cmake/macos_target.cmake` (seam 1). The configure step and SDL's own build on the runner. What `linux_target.cmake` assumes that a Mac does not have | the configure passes; no other build's objects move |
| **M0-x** the arithmetic | Proof 2 on the runner | the expected file |
| **M0-g** the GPU probe and the MSL row | Stage S5a's 5D and 5E, as staged in [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 3: `shaders_msl.h` from the committed SPIR-V with its source hash, the probe that carries this backend's shaders, pipelines and draws with no game in it, in the `Probes` workflow | the digests on llvmpipe first; then whether a runner gives a Metal device that draws and reads back. If it does not, the Metal half waits for M2 |
| **M0-s** the start order | A probe, no game code: which of a constructor by priority, a `__mod_init_func` entry and a loader program runs before every other initialiser on macOS, static SDL and shared (seam 2) | the probe's lines on the runner |
| **M0-c** the census | Each asm block read against Apple's rule (seam 11); each `SIGSEGV` handler listed (seam 8); each `0x1000` that means a page (seam 12). A census row for each so the counts are a ratchet | the tables; `width_census.py --check` |
| **M0-r** the references | Which references the ten routes are held to, where they are, and that they are fresh | a note in this doc |

### Wave M0 as run (2026-12-14)

The lane ran on branch `macos/m0-work` (worktree `D:\bof3x-runs\macos\m0`),
based on `726dc3fa`. Every Mac line below is from GitHub's `macos-15` runner,
by the `Probes` workflow's new `macos-m0` job
(`tools/platform_probe/mac_m0.sh`): runs 49285358720 and 49289708059. No game
data went to a runner. The runner is macOS 15.8.3 (24H241), an "Apple M1
(Virtual)" with 3 cores and 16 KB pages, Apple clang 17.0.0
(clang-1700.0.13.5), SDK 15.5, CMake 4.5.1, Python 3.15.2. The first run's
`macos-15` job got no runner in 15 minutes and was cancelled (run
49282529204), and so did the third (49286940637); the others got one at
once.

**M0-l as run: done.** `linux_tree.py` takes `--target arm64-apple-macos15`
(Apple's clang finds the SDK itself; the target always reads as
`--no-d3d11`, the Mac build's view). On the runner: **859 files, 844
compile, 15 do not** (225 s, `--codegen`). The list is
`analysis/linux_tree_macos_arm64.tsv`, committed from the runner's
`--write`, and held by `--check` on the Mac. Each row's first error:

| File | Reason | First error | Seam |
|---|---|---|---|
| `src/game/core/sound.cpp`, `src/game/platform/music.cpp` | `malloc.h` | no such header on a Mac | 13 |
| `src/game/core/task.cpp` (42), `src/game/field/field_6.cpp` (12) | `asm` | "ADR/ADRP relocations must be GOT relative": the `:lo12:` spelling (`task_switch_aarch64.h:176`; `field_6.cpp:2375`, the `SCENARIO_CALL` macro) | 10 |
| `src/hook/crash_posix.cpp`, `src/os/posix/module.cpp` | `link.h` | no `dl_iterate_phdr` header | 3 |
| `src/hook/exe_host_posix.cpp` | `type` | `.preinit_array` is not a Mach-O section specifier (`:261`) | 2 |
| `src/os/posix/case_fold.cpp` (4), `src/os/posix/wide_file.cpp` (2) | `type` | `struct stat` has no `st_mtim` / `st_ctim` (Darwin spells them `st_mtimespec`) | 14 (new: not in the table) |
| `src/os/posix/memory.cpp` | `name` | `MAP_FIXED_NOREPLACE` | 5 |
| `src/os/posix/named_event.cpp` | `name` | `TIMER_ABSTIME` (`clock_nanosleep`) | 13 |
| `src/os/posix/own_stack.cpp` (6), `src/os/posix/placed.cpp` (5) | `name` | "The deprecated ucontext routines require _XOPEN_SOURCE to be defined"; then `MAP_STACK` (own_stack) | 9 |
| `src/os/posix/process.cpp` | `sys/personality.h` | no such header | 7 |
| `src/os/posix/thread.cpp` | `name` | `pthread_getattr_np` | 13 (new: not in the table) |

What the list does not show: a file stops at its first fatal error, so
what lies behind a missing header (`crash_posix.cpp`'s Linux signal context,
seam 8) is not counted. The census (M0-c) reads those lines. Seam 4's
`/proc` reads compile on a Mac (the paths are strings) and fail at run
time: no compile can find them. The game's other 844 files, `src/game`
nearly whole, compile for the Mac today. The two rows the table lacked are
`thread.cpp` (the stack's extent of a thread) and the `stat` time fields.

**M0-b as run: done.** `--preset macos-arm64` (`CMakePresets.json`:
`CMAKE_OSX_ARCHITECTURES=arm64`, `CMAKE_OSX_DEPLOYMENT_TARGET=15.0`,
`BOF3X_BASED=ON`, `BOF3X_D3D11=OFF`, Ninja, no toolchain file) and
`cmake/macos_target.cmake`, which `CMakeLists.txt` includes under `APPLE` in
place of Linux's file. It checks the processor, the least version, the based
image and no Direct3D 11, then what SDL made of the switches (`SDL_GPU_METAL`
and `SDL_VIDEO_METAL` on, `SDL_GPU_VULKAN` and `SDL_VIDEO_VULKAN` off). SDL is
static there (call 4's recommendation; `CMakeLists.txt` takes `WIN32 OR
APPLE`), with `SDL_METAL` on. The game's targets are not configured: M1 adds
them when the list is empty. On the runner: the configure passes in 50 s
(SDL: video `cocoa dummy offscreen`, render `metal`, GPU `metal`, audio
`coreaudio`); target `bof3x_m0` (SDL, Dear ImGui, the generated headers, the
GPU probe) builds in 23 s; `otool -l` of the probe gives `minos 15.0`, `sdk
15.5`. Of the libraries M0 leaves out of `all`: `rl_achievements` and
`bof3x_overlay_text` **build** (so the achievements' library builds on a Mac
for free, section 4); `bof3x_os` stops at `case_fold.cpp` (the list's row).
SDL 3.4.16's Metal driver asks no more than macOS 15: its `@available` tests
name macOS 10.14, 10.15 and 11 at most (`SDL_gpu_metal.m`, read), and it asks
`MTLGPUFamilyMac2` of the device (`:4555`..`4556`).
**What `linux_target.cmake` assumes that a Mac lacks** (read; written in
`macos_target.cmake`'s head): the `__cdecl` line by `CMAKE_SYSTEM_PROCESSOR`
(CMake says `arm64` on a Mac, not `aarch64`); `-pie` (ld64 links PIE by
default and has no such flag); RUNPATH `$ORIGIN` and `--enable-new-dtags`
(Mach-O's spelling is `@executable_path`); `-z separate-code` (an ELF
option); the copy of `libSDL3.so.0` beside the ELF (SDL is static here). The
source list's rule (`--cmake-list`) serves the Mac as it is.
**No other build's objects moved:** `codegen_same.py` on i686, `build/` of the
base `726dc3fa` against `build/` of the lane's tree, 1,162 objects, 0 differ;
on the x86_64 preset the same, 885 objects, 0 differ (the base's worktree
renamed to a path of the lane's length first: with `base` against `m0`, 459
objects differed by a shifted `__FILE__` string alone, two bytes in each
`leaq`). Every `CMakeLists.txt` line that moved is under `APPLE` or a
comment. The Linux and Android builds were not built by the lane: their
compile commands cannot change (no source file moved, the CMake lines are
under `APPLE`). Not run: `build.yml` on the branch, and the x86-64 and
aarch64 lists' `--check` (their files and flags did not change).

**M0-x as run: done, proof 2 holds.** `tools/probes/x87_native_probe.cpp` on
the runner, Apple clang 17.0.0 with the game's flags: **`-O0` and `-O2` print
the expected file line for line** (24 lines). Without `-ffp-contract=off
-fsigned-char` the `-O2` output differs: the two flags matter on this
compiler, as on the Pi's.

**M0-g as run: done; the Metal half answered on a virtual device.**
`tools/compile_shaders_msl.py` writes `src/render/shaders_msl.h` from the
committed SPIR-V (not the GLSL) with spirv-cross `vulkan-sdk-1.4.335.0`
(built in the WSL; the header names it): `--msl --msl-version 20100
--msl-decoration-binding --msl-default-point-size 1`, and a second form of
each shader with `--msl-invariant-float-math`. Each shader carries the GLSL's
hash, the SPIR-V's hash and a key; `--check` needs no tool. No game file
includes it yet (M1-r). Read against 1.3's list of
[`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md): `invariant` is kept
(`float4 gl_Position [[position, invariant]]`), the two `fma`s are kept, the
remainder is written out as the GLSL has it; `clamp` becomes `fast::clamp`.
`tools/platform_probe/gpu_probe.cpp` is 5E: the device as `CreateDeviceWith`
asks it, the eight shaders from the committed headers, the pipelines as
`MakePipeline` makes them (twelve: six scene modes, present, overlay, the
look's four), the two formats, the draws through each shader and flag, a
4,480 x 1,920 target, a 333 x 217 mip chain; each result read back, its
FNV-1a digest printed and its bytes kept. It builds with this build's SDL on
a Mac and with SDL alone elsewhere (`tools/platform_probe/gpu_probe/`).
- **llvmpipe first.** The WSL (Mesa 26.0.8, LLVM 21.1.8) runs it with no
  failure, the same digests twice. The `Probes` workflow's new `linux-gpu`
  job (Mesa 25.2.8, LLVM 20.1.2) runs it with no failure, but **the two
  llvmpipes do not agree**: the scene by 16 pixels of 307,200 (each byte at
  most 1 off), the linear present by 552,144 of 1,228,800 (at most 2). So a
  reference digest is one Mesa version's, and a Metal picture is compared by
  counting pixels, not by digest.
- **Metal: the runner has a device that draws and reads back.** SDL gives
  `metal` on "Apple Paravirtual device", shader formats MSL and metallib, both
  formats usable. All eight shaders compile in all three forms (plain,
  precise, and plain with `#pragma METAL fp math_mode(safe)` first: Metal's
  compiler takes the pragma), every pipeline is made, every draw reads back:
  0 failures.
- **One defect found and fixed in the text:** the GLSL writes no point size,
  and the first run (49285358720) drew the probe's 64 one-pixel points as
  blots (82 and 253 pixels on two rows where llvmpipe has 64 on one), and
  other blots in each form. The header now has `--msl-default-point-size 1`;
  run 49289708059 draws the 64 points on one row, as llvmpipe does. On Vulkan
  an unwritten point size is not defined either; llvmpipe gives 1. The GLSL
  is not changed: that is the renderer's (M1-r).
- **The three forms (run 49289708059):** the scene, the presents, the
  overlay, the accumulate pass, the 4,480 x 1,920 target and the mip chain
  are **identical** in plain, precise and pragma. Only the look's blurs (695
  and 1,389 pixels, each 1 level) and its picture (982,235 pixels, at most 5
  levels) move with the math mode. The pragma's picture is nearer the
  precise form's than the plain one's.
- **Against llvmpipe (the CI's)**, pixels differing, the plain form: the
  scene 63,618 of 307,200 (bytes up to 255 off), the point present 254,472 of
  1,228,800, the linear present 576,413 (up to 146), the look's picture
  1,205,242 (up to 28), the mip chain 8,318 of 17,928 (up to 2: the driver's
  own downsampling). The scene's differences lie in the blended quads, the
  draw-by-texel quads (a texel picked at an edge is a full-scale
  difference) and the lines; the textured quad with no blend does not
  differ. The math mode does not explain them (the forms agree there): the
  raster, the blend and the texel pick do. Which of them is the device's and
  which an Apple GPU shares is M2's question.
- **What this does not settle:** the runner's device is paravirtual, not an
  Apple GPU; which form the game takes (plain, precise, the pragma) is for M2
  against the owner's Mac and the Linux shots. SDL makes the Metal library with
  `options:nil` (`SDL_gpu_metal.m:865`), so Metal's default math mode applies;
  the pragma is the one way the text can change it without a change asked of
  SDL.

**M0-s as run: done** (`tools/platform_probe/start_order/`; run
49289708059). Each initialiser prints a line as it runs; the program links a
shared `libdep.dylib` (standing for a shared SDL) and SDL's static library.
- **A shared library's initialisers all run before any of the program's**:
  libdep's constructor and C++ static are lines 1 and 2, before every
  initialiser of `start_static`.
- **In the program, by file:** the `__mod_init_func` entry put there by hand
  ran first (line 3), then `constructor(101)`, `constructor(65535)`, the
  plain constructor and the C++ static of the same file, and only then the
  second file's `constructor(101)` and static. **A priority orders a file's
  own initialisers and does not reach across files**; the compiler gives no
  warning. The linked program has an `__init_offsets` section (28 bytes), not
  `__mod_init_func`: the linker moved the entry there.
- **SDL's static library has no initialiser** (0 objects with either
  section), so a static SDL adds nothing to the order (call 4).
- **The window's place** [0x200000000000, +4 GB) is free at the program's
  first initialiser (the first region at or above it is at 0x600000000000).
- **The loader road:** `start_loader`'s `main` runs after libdep's
  initialisers (lines 1, 2) and before every initialiser of `libgame.dylib`
  (lines 4 to 10); it maps the window's place with `mach_vm_allocate` and
  `VM_FLAGS_FIXED` (0, mapped), and the library's first initialiser then
  finds the place taken. **Only the loader runs before every initialiser of
  the game.** A first constructor of the program runs after every shared
  library's, which nothing of ours may then rely on having mapped first;
  with SDL static and no other library of ours, what runs before it is the
  system's libraries alone.
- **The load address (call 6):** `posix_spawn` with flag 0x0100: both
  children at `0x100000000`, slide 0; plain children slid (`0x798000`,
  `0x2c0c000`).

**M0-c as run: done.** `tools/mac_census.py` writes
`analysis/mac_census.tsv` and holds it (`--check`): **186 sites**. Keys are
(class, file, function, token, code), so a line that moves or a comment edit
does not move a row.
- **Seam 11, Apple's calling rule, measured** with clang 22.1.8 on the desktop
  (`--target=arm64-apple-macos15` against `aarch64-linux-gnu`, `-S`) and Apple
  clang 17 on the runner: Apple packs stack arguments past the eighth at their
  size (`strb w0, [sp]`, `strh w0, [sp, #2]`, `str w0, [sp, #4]`; Linux: 8-byte
  slots); a variadic call puts every variadic argument on the stack (`stp x9,
  x8, [sp]` before `bl _vf`; Linux: in registers); the caller extends a `char`
  or `short` argument (`sxtb w0, w0`) and the callee extends its result; clang
  never gives x18 a value on the Apple target (0 lines on both compilers for a
  function with 30 live values at `-O2`; 9 lines on Linux). **23 asm sites: 19
  hold, 3 have no instruction, 1 breaks** - `Task_SetStackBase`
  (`task_switch_aarch64.h:261`, `:277`) saves and loads x18 around its call.
  It is reached only with `BOF3X_STACKWATCH=1`, which stops by name on POSIX
  today; M1-a drops x18 from the pair. No register entry has more than eight
  arguments or reads one from the stack, and no naked function is variadic.
  Seam 10, measured on the desktop: `:lo12:` fails on the Apple target ("must
  be GOT relative"), `_sym@PAGE` / `_sym@PAGEOFF` assembles.
- **Seam 8, the handlers: one.** `OnSignal` (`crash_posix.cpp:503`, over
  `kSignals` at `:90`) already takes `SIGBUS` with `SIGSEGV`, and `Fill`
  (`:189`) reads `si_addr` for both. `OnTrap` takes `SIGTRAP`. `text.cpp`'s
  fault, the stack watch and the task guard install none on POSIX (each is a
  `Fatal` or paints stacks). 27 rows break: the Linux context's names
  (`cpu_context.h:44`, `:57`, `:72`; `crash_aarch64.h:91`..`94`;
  `crash_posix.cpp:176`..`178`, `:353`..`387`), `ESR_MAGIC`, `SI_KERNEL`,
  `si_code <= 0` as "sent" (`:188`, `:222`), and `SignalName`'s Linux numbers
  (`crash.cpp:106`..`110`). `tools/probes/crash_context_probe.cpp:394` waits
  for `SIGSEGV` and would get `SIGBUS` (outside `src/`, not a row).
  **Measured on the runner** (`tools/platform_probe/signal_probe.cpp`, run
  49289708059): `SIGBUS` is 10 (7 is `SIGEMT`), `SI_USER` is 0x10001, there
  is no `SI_KERNEL`, `PIPE_BUF` is 512, `MINSIGSTKSZ` 32,768 (the crash
  catcher's alternate stack is 64 KB, enough), the page 16,384, and
  `uc_mcontext` **is a pointer** (`uc->uc_mcontext->__ss.__pc` read the
  faulting pc). Which signal: a read or write of an **unmapped** address,
  under 4 GB (0x1000, 0x7fff0000, 0xfffff000) or above (0x300000000000),
  raises **`SIGSEGV`** (`si_code` 2); a **mapped page without the access** -
  `PROT_NONE`, a write to a read-only page, a call into a page that is not
  executable, a file mapped past its end - raises **`SIGBUS`** (`si_code`
  1). So the window probe's nine words (all `SIGBUS`,
  [`platform-probes.md`](platform-probes.md) 6) were in reserved pages, and
  the based image will see both signals: `SIGSEGV` for the low 4 GB,
  `SIGBUS` inside the window. `__builtin_trap` raises `SIGTRAP`.
  `raise(SIGSEGV)` arrives with `si_code` 2 and `si_addr` 0, and
  `kill(SIGUSR1)` with `si_code` 0: `crash_posix.cpp`'s `si_code <= 0` test
  for "sent" does not hold on a Mac (M1-c).
- **Seam 12, the pages: 44 rows**, none edited (hard rule 3): 6 read the size
  from the system, 4 are already 16 KB (`window_layout.h:85`, `:86`, the stack's
  guard), 4 are 4 KB and hold under 16 KB (`heap_arena.cpp`'s checks, whose
  every reserve is by 64 KB; `snapshot.cpp:94`'s touch), and 30 are not pages
  (the PE header's `0x1000`, buffer sizes, units). One finding by reading:
  `exe_host_posix.cpp:222` commits `.game` and `.pool`, [0x5C4000, 0x987000),
  whose end is not on a 16 KB edge; if the system rounds the length up, the
  first 4 KB of the closed reach above it opens. **Measured:**
  `mprotect` of 0x1000 bytes at a page's start closes the whole 16 KB page (a
  write at +0x1000 faults), a length of a page and one byte closes two pages,
  and a start that is not on a 16 KB edge is refused (`EINVAL`), as is a
  `MAP_FIXED` mapping there. So the finding holds if that commit goes through
  `mprotect`; M1-h reads it.
- `width_census.py --check`, `reloc_census.py --check`, `os_census.py
  --check` and `mac_census.py --check` pass at the lane's tip; no source file
  changed, so no cast was added and `ast_cast_census.py` was not run.

**M0-r as run: done, by reading** (no game was run; a worker read the docs,
the runs on this desktop and `git log`).
- **The routes:** `field_menu`, `menu_screens`, `combat`, `shop`,
  `dragonTransform`, `cutsceneAndNue`, `whelpBoss`,
  `worldMapAndAreaTransition`, `caughFish`, `masterAndManillo`
  (`tools/recipes/<route>.txt`). The hash is the game's `BOF3X_STATEHASH`
  with `tools/statehash_skip.txt` (list hash `AFD29A9A`), under `BOF3X_OPT=none
  BOF3X_LAYERING=0 BOF3X_SCALE=2`, the recipe saves and the `orig6` install;
  `tools/statehash.py diff` compares, to the shorter file.
- **The references are the two kept narrow sets**, never made again:
  `win64-narrow` at `D:\bof3x-runs\sd\refs\win64-narrow\` (this desktop; 22
  run files of 2026-12-03 and a `SHA256SUMS` that passes today; from
  `wide-image/stage-c` `08c27d37`), and `linux-narrow` at
  `~/bof3x-runs/refs/linux-narrow/` on the laptop (from `1ee0bf5d`; not on
  this desktop). The Pi's proof 1 was held to `linux-narrow`; Android's to
  `win64-narrow`, since the other was not reachable. The two agree on every
  compared tick of nine routes; `shop` differs in its DIV-0201 jingle window.
- **Fresh: expected, not measured at the tip.** The last ten-route check
  against both was the x87 round's end pass (2026-12-06, `3bbe308c`): 10 of 10
  on each. Since then no commit touched the ten recipes, the skip list,
  `statehash.py`, `statehash.cpp` or `input_run.py`; 50 commits touched
  `src/game`, read as ARM64 and Android arms, switches off by default, and
  the Config pages (DIV-0258), which `config_pages.cpp:445` shows only under
  a Latin language overlay, which the references do not run. No run at the
  tip is recorded. Before M3-p: the ten routes at the round's base on the
  desktop (based x86-64 against `win64-narrow`) or the laptop (against
  `linux-narrow`), and a route that differs is named, not re-recorded.
- **For the Mac:** `linux-narrow` is the nearer set (a POSIX harness, the
  Pi's), copied from the laptop with its `SHA256SUMS`. `input_run.py` refuses
  every system but Windows unless `--host linux` (`:319`..`320`); whether
  that path runs on Darwin was not read. Android's run showed that a forced
  scale and the colour depth break byte identity: the Mac's window may too.

**What wave M0 changes for M1 and M2.**
- M1 is 15 files in the list and what lies behind their first errors. M1-o
  takes `memory`, `module`, `named_event`, `process`, `thread`, `case_fold`,
  `wide_file`, and `malloc.h` in `sound.cpp` and `music.cpp`; M1-a takes
  `task.cpp` and `field_6.cpp` (the `@PAGE` spelling), `own_stack` and
  `placed`, and x18 in `Task_SetStackBase`; M1-c takes `crash_posix.cpp`,
  `cpu_context.h`, `crash_aarch64.h` and `crash.cpp`'s signal names, with both
  `SIGSEGV` and `SIGBUS` as faults and no `si_code <= 0` test; M1-h takes
  `exe_host_posix.cpp`.
- **M1-h's start, on M0-s's evidence:** a first constructor cannot run
  before every initialiser (every shared library's runs first, and a
  priority does not cross files). Either the window is mapped by a loader
  program before `dlopen` of the game (the one road that runs first), or the
  host shows that no initialiser before it maps anything the window needs
  (with SDL static, only the system's libraries run before it, and the
  window's place was free at the first constructor on the runner). The unit
  decides and says why.
- **The load address:** the spawn flag works, so EXACT takes are in reach
  (call 6).
- **M1-r:** the MSL row with point size 1; the form (plain, precise or the
  pragma) is chosen against the owner's Mac in M2.
- **M2:** the runner links and runs the probes and has a Metal device; it
  cannot run the game (no game data on a runner), so the first start is the
  owner's Mac, as planned.

### Wave M1, the seams (files mostly disjoint)

| Unit | Seams | Notes |
|---|---|---|
| **M1-o** the OS layer | 3, 4, 5, 6, 13, 14 | `src/os/posix` takes Darwin arms or a `src/os/darwin` folder beside it (the unit decides by how much differs, and says so). `os_census.py --check` holds the seam |
| **M1-c** the context | 8 | `cpu_context.h`, `crash_posix.cpp`, and every handler M0-c listed |
| **M1-a** the assembler | 9, 10, 11 | The spelling macros; `x18`; the stack switch body. **The x86 and aarch64 Linux objects must not move** but by a line number |
| **M1-h** the host | 2, 7, 12, 15 | `exe_host_posix.cpp`'s start on the road M0-s measured; the load address by call 6; the home by call 3 |
| **M1-r** the renderer | 16 | The MSL row in the game, Metal chosen by name, the density. The launcher's 2D renderer and its "Graphics API" box (one entry on a Mac) |
| **M1-l** the player's launcher (added 2026-12-16) | none of the table's | The 24 files of `src/launcher/ui/` compiled for the Mac. `linux_tree.py` leaves them out of every list (`SKIP`: they need Dear ImGui's headers), so the 859 of M0-l do not hold them and no compiler has read them for a Mac. Linux's target builds them as `bof3x_launcher` (`cmake/linux_target.cmake`); the Mac's file gets the same target, built on the runner |

Proof for each: the Mac list's `--check` loses that unit's rows, and proof 5.
M1-l's proof is the target's objects built on the runner; it cannot link before
M1-o's `bof3x_os` builds.

### Wave M2, the first link and the first run (the owner's Mac)

The first link on the runner, then the first start on a real Mac with the
owner's game data: the launcher, a setup, the title screen, one route by
hand. Expect what the Pi's and the Switch's first runs showed: faults no
reading found ([`arm64-linux-round.md`](arm64-linux-round.md) "Wave A2 as
run"; [`android-round.md`](android-round.md) 11.2, 11.4). Each is fixed in
its seam's file and written up here.

### Wave M3, the proof, the package and the beta

| Unit | What |
|---|---|
| **M3-p** the proofs | 1, 3 and 4 on the owner's Mac |
| **M3-k** the package | Seam 18: `bof3x.app` (call 2), the icon made on the player's machine from the player's own data, as `tools/make_icon.py` makes the Windows one (no game art in the repository; whether that tool can write a Mac icon is not read), the ad hoc signature, `make_release.py --macos`, the `release.yml` job |
| **M3-i** the install | Seam 17 by call 7: a Python with Pillow and capstone inside the app; the launcher finds the player's `ffmpeg` in the places it is installed to, and says so when it is missing |
| **M3-ci** the CI job | Proof 6's `build.yml` job |
| **M3-d** the player's page | In Simplified Technical English: what to download, how to open an app that is not notarised, what to install first |
| **M3-o** the owner's play | Proof 7, and its rows in [`owner-review.md`](owner-review.md) |

## 4. Not this round's

- **An x86-64 Mac build, and Rosetta.** Decided against (2026-11-30).
- **Notarisation and a Developer ID.** The betas are ad hoc (decided). Whether
  1.0 is notarised is a call for the 1.0 pass, with a yearly cost to it.
- **iOS and iPadOS.** Not asked.
- **MoltenVK or DXVK on a Mac.** The SDL GPU backend's Metal driver is the
  one renderer.
- **The achievements clients on a Mac.** Whether either builds there was
  not read; the round builds without them unless the compile list says they
  come for free. RecompLauncher itself has a Mac build, Apple silicon only
  (call 8), so `recomplauncher.json` takes a `system.macos` block in M3-k.
- **The yield track's open frames** ([`HANDOFF.md`](HANDOFF.md) item 2). A
  frame not portable on Linux is not portable here.

## 5. Machines

- **GitHub's `macos-15` runner** (ARM64, virtual, 16 KB pages): compiles,
  links, runs the probes. No game data, no screen. Whether it has a Metal
  device that draws is M0-g's first answer.
- **The owner's Mac**: every run of the game. Its model, its macOS version
  and whether it is Apple silicon are not written down anywhere: the first
  thing to ask (call 1).
- **The desktop** writes the seams against the x86 builds' proof and
  cross-checks with `-fsyntax-only` where it has a Mac target's headers. It
  has none today; whether it may hold Apple's SDK is a licence question, and
  the proposal is that it does not: the runner compiles.
- **The laptop and the Pi** hold the references and show the Linux builds
  did not move.

## 6. The owner's calls

**Answered 2026-12-13:** calls 8 and 11 ("Both those recommendations make
sense - lets set macOS 15 as the target, and start with apple silicon
builds only").

**Answered 2026-12-16 (the owner): the other nine.** Calls 4 to 6 were put as one
question and accepted together. Each
entry below keeps its recommendation as it was written.

| Call | Answer |
|---|---|
| 1, the Mac | Apple silicon on macOS 15 or later (the owner's word; the model and the exact version are not written down). The runs are a Claude Code session's on that Mac, with a checkout and the owner's data, from wave M2 on |
| 2, the package | An app bundle, `bof3x.app`, with the launcher as its program |
| 3, the home | `~/Library/Application Support/bof3x`. `BOF3X_HOME` is read first, then `RECOMPLAUNCHER_DATA`, then this. The five writes beside the program that take the home on a Mac are named in [`recomplauncher-round.md`](recomplauncher-round.md) W.3, item 5 |
| 4, SDL | Static |
| 5, the stack switch | The Android body (`Bof3Os_StackSwitch`) for both files |
| 6, the load address | The launcher starts the game with the spawn flag; the load by name stays behind it |
| 7, Python and `ffmpeg` | **Not as recommended:** the app carries a Python with Pillow and capstone from its first build, as the Windows zip does (`runtime/python/`); the Android app carries a Python too, without those two. `ffmpeg` stays the player's |
| 9, when; 10, launch | **Not launched.** The answers are written down and wave M1 waits for the owner's word. The build is still 1.0's |

The same day the owner added the player's launcher to wave M1 (unit M1-l).

**What call 7 leaves to M3-i, not read yet:** which build of CPython for macOS
arm64 (Windows takes python.org's embeddable one and Android python.org's
Android package; neither serves a Mac), its licence texts in
[`THIRD_PARTY.md`](THIRD_PARTY.md), the wheels pinned as `make_release.py` pins
the Windows ones, and the ad hoc signature on every binary it brings.

**What wave M0 measured for the calls open on 2026-12-14 (section 3, "Wave M0
as run").** Evidence and a recommendation only, as written before the answers.
- **Call 4, SDL static or shared.** Static SDL 3.4.16 configures, builds and
  links on the runner with its Metal driver (M0-b). Its static library has no
  initialiser section (0 objects with `__mod_init_func` or `__init_offsets`),
  so it adds nothing to the start order; a shared library's initialisers run
  before every one of the program's (M0-s). *Recommended, now on evidence:*
  static.
- **Call 5, the stack switch.** The SDK marks `getcontext`, `makecontext` and
  `swapcontext` "first deprecated in macOS 10.6 - No longer supported", and
  its `ucontext.h` stops a file that does not define `_XOPEN_SOURCE`: that is
  the first error of `own_stack.cpp` and `placed.cpp` in the Mac's list.
  With `_XOPEN_SOURCE` defined the three still compile and run on the
  runner: a coroutine made by `makecontext` ran and `swapcontext` came back. *Recommended, unchanged:* the Android body
  (`Bof3Os_StackSwitch`) for both files.
- **Call 6, quicksaves and the load address.** The spawn flag holds on the
  runner: two children started with `_POSIX_SPAWN_DISABLE_ASLR` (0x0100) both
  load at `0x100000000` with slide 0; two plain children slide (`0x4c5c000`,
  `0x2ed4000`). The flag is not in the public `spawn.h` (it is XNU's,
  `bsd/sys/spawn_internal.h`, from memory of the source; the value worked).
  *Recommended:* the launcher starts the game with the flag, so a Mac loads
  EXACT takes as Linux does; the load by name stays behind it for a system
  where the flag stops working. Checked again on the owner's Mac in M2.
- **Call 7, Python and `ffmpeg`.** Not answered: the runner has Python 3.15.2
  and no `ffmpeg` on `PATH`, but a runner is not a new Mac.
- **Call 10, launch.** M0's list says how large M1 is: **15 files of 859**,
  in 8 seams (2, 3, 5, 7, 9, 10, 13, 14), plus what lies behind the missing
  header that stops 5 of them (`crash_posix.cpp`'s context above all). The game's other 844 files compile
  for the Mac as they stand.
- Calls 1, 2, 3 and 9: nothing measured.

1. **The Mac, and who runs it.** Which Mac (the processor, the macOS
   version), and how the game's runs happen there: a Claude Code session on
   the Mac with a checkout and the owner's data, as the Pi and the laptop
   had, or the owner runs a script and sends the output. *Recommended:* a
   session on the Mac from wave M2 on. An Intel Mac cannot run this build.
2. **A folder or an app bundle.** *Recommended:* an app bundle,
   `Breath of Fire III.app` in name only if the owner wants the game's name
   on it, else `bof3x.app`, with the launcher as its program. A bundle is
   what a Mac player expects, and it is where an icon and a signature live.
3. **The home on a Mac.** *Recommended:* `~/Library/Application
   Support/bof3x`, with `BOF3X_HOME` still first. A bundle cannot be its own
   home (seam 15).
4. **SDL static or shared.** *Recommended:* static. The reason for the
   shared library on Linux is DXVK, and a Mac build has none.
5. **The stack switch.** *Recommended:* the Android body
   (`Bof3Os_StackSwitch`) for both `own_stack.cpp` and `placed.cpp`, so that
   no deprecated call is in the build and one body serves two systems.
6. **Quicksaves and the load address.** *Recommended:* try the spawn flag
   in M0-s's probe. If it holds, the Mac loads EXACT takes as Linux does. If
   it does not, the Mac loads by name alone, as Android does.
7. **Python and `ffmpeg` on a Mac.** The roads: the player installs both
   (Homebrew or python.org) and the launcher looks in the places they
   install to; or the release carries a Python. *Recommended:* the first for
   the beta, with the launcher's refusal saying what to install, and the
   second looked at for 1.0 with Linux, which has the same gap.
8. **The least macOS version. Answered 2026-12-13: macOS 15.** The
   preset's deployment target and the manifest's `system.macos.version`
   are 15. The owner's two candidates (2026-12-13):
   macOS 15, the oldest version Apple still gives security fixes, and
   macOS 27, the first with no Intel support (both the owner's words, not
   read at Apple). What RecompLauncher says (its README, `docs/BUILDING.md`
   and the 0.95.0-beta.2 notes, and the SDK's schema, read 2026-12-13): its
   Mac build is Apple silicon only ("Intel launcher builds are not part of
   this initial support"), one `aarch64.dmg`; its deployment target is
   macOS 11, "a build target, not a claim that every older macOS release
   has been tested"; it states no least version for players. The manifest
   has a `system.macos.version` field, "the oldest macOS it runs on", and no
   processor field: the processor goes in the file's name (`arm64`).
   *Recommended:* macOS 15. It is the version both probes ran on
   (`macos-15`), so it is a floor a runner can test, and `macos-26` gave no
   runner on 2026-11-30. macOS 27 as the floor keeps out no Intel Mac that
   the ARM64 binary does not keep out already. M0-b checks that SDL
   3.4.16's Metal driver asks for no more than 15.
9. **When.** This round, IDEAS I78 (Android cloud saves, scheduled for the
   next release) and the achievements' stage D are all waiting. The owner's
   rule is one round at a time. *Recommended:* M0 can run beside either,
   since it changes no game code and needs no Mac; M1 on takes its own turn.
10. **Launch.** M0 on one word; M1 on a second, when M0's list says how
    large M1 is.

11. **An Intel build after this one** (the owner's question, 2026-12-13).
    **Answered the same day: Apple silicon builds only to start; no wave
    M4 is staged.** The recommendation's last sentence stands as the rule
    for wave M1.
    It would be a wave M4, an x86-64 Mach-O beside the ARM64 one, joined in
    one universal app. What it shares: every macOS seam of wave M1 but the
    processor's (the OS layer, the host, the home, the package, the MSL
    row). What it has already: the x86-64 arms of the task switch, the
    register entries and the stack switch, from Linux; and the window probe
    passes on `macos-15-intel` and under Rosetta
    ([`platform-probes.md`](platform-probes.md) 6). What it adds: the
    Mach-O spelling of the x86-64 asm blocks, Darwin's x86-64 signal
    context, a second compile list and CI job, the picture on an Intel
    Mac's GPU, and the join. Who proves it: the `macos-15-intel` runner
    compiles and links; the owner's Mac can run it under Rosetta if that
    Mac is Apple silicon; a real Intel Mac needs a tester. Three things
    against: RecompLauncher has no Intel build, so an Intel player installs
    by download alone; it reopens the call of 2026-11-30 ("no Rosetta
    build"); and it fixes call 8 at macOS 15, since an Intel Mac cannot run
    27. *Recommended:* leave it out of this round, write the Mac seams so
    that nothing in them names ARM64 without need, and decide on M4 when M3
    has passed and someone with an Intel Mac has asked.

## 7. Not verified

- **The "from memory" lines, after wave M0** (section 3, "Wave M0 as run").
  *Measured on the `macos-15` runner:* `uc_mcontext` is a pointer and its pc
  is `__ss.__pc`; `SIGBUS` is 10, `SI_USER` 0x10001, no `SI_KERNEL`, and an
  unmapped word raises `SIGSEGV` while a mapped page without the access
  raises `SIGBUS`; `ucontext`'s three calls are deprecated ("first deprecated
  in macOS 10.6 - No longer supported"), need `_XOPEN_SOURCE`, and still run;
  Mach-O takes no `.preinit_array` (the compiler refuses the section name),
  and dyld runs a shared library's initialisers before the program's, a
  file's by priority and the files in link order; the spawn flag 0x0100 turns
  the slide off; Apple's calling rule (packed stack arguments, variadics on
  the stack, x18 never given a value, the caller's extension of `char` and
  `short`; also measured with LLVM's clang on the desktop); the names of
  seam 13 that Darwin lacks (`malloc.h`, `TIMER_ABSTIME`,
  `pthread_getattr_np`, `MAP_STACK`, `MAP_FIXED_NOREPLACE`, `st_mtim`); the
  runner's file system finds `dat` for `DAT` (case-insensitive). *Still from
  memory:* that a Darwin kernel may change x18 (the verdict rests on Apple's
  rule and on clang never using it); where the spawn flag is declared
  (XNU's `spawn_internal.h`); Darwin's other context names (`__es`, the
  registers); `pipe2`, `renameat2`, `sem_timedwait` and `syscall(SYS_gettid)`,
  which the list does not reach behind its first errors; where a downloaded
  app runs from; that a new Mac has no Python 3.11 (the runner has 3.15); the
  `PATH` of a program started from the Finder; that an ARM64 binary must
  carry at least an ad hoc signature (the runner's programs had no signing
  step and ran; that the linker signed them ad hoc is from memory, and
  `codesign -dv` was not run).
- **macOS 26**, a hardened runtime, and a real Mac: all three are still as
  [`platform-probes.md`](platform-probes.md) 5 left them. The runner is a
  virtual M1 with a paravirtual GPU.
- **Metal:** read and measured in M0-g: `spirv-cross` keeps `invariant` and
  the `fma`s; SDL's binding order holds by `--msl-decoration-binding` (every
  draw reads back on the runner); SDL makes its library with `options:nil`,
  and the math mode moves the look's blurs and picture only. Not known: what
  an Apple GPU (not the paravirtual one) draws, and which of the three forms
  the game should take. Which 2D renderer SDL gives the launcher on a Mac:
  SDL's configure names `metal` as its one render driver (M0-b); not run.
- **The seam table was a grep and a reading.** M0-l's compile added two rows
  (`thread.cpp`, the `stat` time fields) and stops at each file's first
  fatal error, so the rows behind a missing header are the census's reading,
  not a compile.
- **The reference digests of the GPU probe are one Mesa's.** Two llvmpipes
  (Mesa 25.2.8 and 26.0.8) disagree on every picture but the 1 x 1 mip.
- **Whether the detour's read-write path is the only write the based host
  makes to a mapped page with code in it.** Read for ARM64 Linux (1.1); a
  run with a watch on `mprotect` was never made
  ([`arm64-linux-round.md`](arm64-linux-round.md) 7).
- **That the hosted self-tests need game data.** If a part of them does not,
  a runner can run it; not read.
- **`HANDOFF.md` and `STATUS.md` were read in part** (HANDOFF's head and
  items 1 to 6; STATUS by search). A macOS line elsewhere in either may add
  to this.
- **The references at today's `main`.** M0-r read them as fresh at `726dc3fa`. The
  music, sound-level and text changes merged since (PRs #374, #376, #377, #382,
  #384, #387, #388) were not read against the state hash, and no ten-route run at
  the tip is recorded. The check M0-r asks for before M3-p stands.
- **The compile list at `26c9cbf8`** (`v0.5.1-beta.5`) is as M0-l left it: the
  `Probes` run 49862485869 (2026-12-16) gives 859 files, 844 compile, `--check` ok.
  Measured, and written here for the next reader.
- The sizes of the waves.
