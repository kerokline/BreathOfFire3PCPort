# The native macOS build, on Metal: the round outline

**Status:** IN PROGRESS (2026-12-13 staged at the owner's word; **wave M0 ran
2026-12-14** on GitHub's runners and the desktop, section 3, "Wave M0 as
run"; **every call of section 6 answered by the owner on 2026-12-16**;
**wave M1 launched at the owner's word on 2026-12-17 and ran the same day**
on the branch `macos/m1` (base `743af836`, six units, the merge at
`4bd1b9c6`), section 3, "Wave M1 as run"; **wave M2 ran
2026-12-17 and 2026-12-18** on the owner's Mac; both are in `main`. **Wave
M3's package, install, CI jobs and player's page ran 2026-12-20**, "Wave M3 as
run"; its proofs on the owner's Mac and the owner's play have not.) IDEAS I73.
Sections 1 and 2 were written at `1fa158ed` on the Windows desktop; section
1's rows carry what wave M1 changed. No real Mac had run anything when they
were written: what they know of macOS is the probes of 2026-11-30 and 2026-12-01
([`platform-probes.md`](platform-probes.md) 3 and 6), wave M0's runs and wave
M1's, all on GitHub's virtual `macos-15` runners. A line that says "from
memory" is the writer's memory of macOS and is not a measurement; section 7
lists them. The sizes of the waves are a plan.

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
  2026-12-20: it goes in `v0.6.0-beta.6`** (from 2026-12-13 to then it waited
  for 1.0); the RecompLauncher round goes first, in a
  0.4.1 release ([`recomplauncher-round.md`](recomplauncher-round.md) 6, call 14).
- The least version is macOS 15, and the first builds are Apple silicon
  alone (the owner, 2026-12-13; section 6, calls 8 and 11).
- The calls of 2026-12-16 (section 6, "Answered 2026-12-16"): a session on the
  owner's Mac runs the game; `bof3x.app`; the home under Application Support;
  SDL static; the Android stack switch; the spawn flag; a Python in the app.
- Wave M1, launched at the owner's word on 2026-12-17.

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
| The renderer's device | The device is made by `SDL_CreateGPUDeviceWithProperties` with depth clamping declined, and every pipeline has depth clip on (the ARM64 round's A3-d: `render_sdlgpu.cpp:919`, `:1780`). That is part of stage S5a's 5B, not all of it. **Corrected 2026-12-17 (wave M1):** this row said that the formats are tested before the first texture. They are not: 5B's format question and its largest-texture question were never built. `SDL_GPUTextureSupportsFormat` is called in `tools/platform_probe/gpu_probe.cpp:629`..`630` alone, nowhere in `src/` (grep at `f5bcc0e2`). On Metal both formats reach the driver's `return true` (M1-r's reading) and M0-g measured both usable on the runner | [`arm64-linux-round.md`](arm64-linux-round.md) 3, "Depth clip on"; [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 3, 5B |
| Sound, pad, window, movies, music | SDL3 for the first three; our own AVI and video decoders and minimp3 for the rest. None asks the system for a codec | [`replacing-mci.md`](replacing-mci.md) 8; [`mp3-decoder.md`](mp3-decoder.md) |
| The launcher | Dear ImGui on SDL3 from one source; it starts the game with `fork` and `execve` (`src/os/posix/process.cpp`); on a Mac with `posix_spawn` since M1-h | [`launcher-portable.md`](launcher-portable.md) |
| A CI Mac | The `Probes` workflow has a `macos` job on `macos-15` and `macos-15-intel` (`.github/workflows/probes.yml:66`), and since wave M1 a `macos-m1` job, by hand alone (`:350`) | the workflow |

### 1.2 What no machine has done

- **No file of `src/` has been compiled for macOS** (true when this was
  written). Since wave M0: 844 of 859 compile on the runner, and the list
  holds the 15 that do not. **Since wave M1: 859 of 859** (run 50057186757),
  and the game and the player's launcher link (runs 50059129980 and
  50057186757). The committed list still holds M0's 15 rows (open, "Wave M1
  as run").
- **No Metal shader exists** (true when this was written). `kShaderRows` is
  2, SPIR-V and DXBC (`src/render/render_sdlgpu.cpp:596`). Since wave M0:
  `src/render/shaders_msl.h` (5D's text) and `tools/platform_probe/gpu_probe.cpp`
  (5E) exist and run on the runner's Metal device. Since wave M1 the game
  takes the MSL row on a Mac (M1-r); no game frame has been drawn with it.
- **The game has not run on 16 KB pages** (true when this was written).
  Apple silicon uses 16 KB pages. The Pi and the Switch use 4 KB. The probes
  passed on 16 KB; the 16 KB emulator image was not run with the game
  ([`android-round.md`](android-round.md) 15.4). Since wave M1 the game has
  started on the runner's 16 KB pages, as far as its stop for the missing
  game data: the window, the layout and the placed stack, no game tick.
- **Nothing of ours has run on a Mac with a screen.** The runners are virtual.
- **No release job, no player's page.** The preset and `cmake/macos_target.cmake`
  are wave M0's (M0-b). Since wave M1 they also build the game (`bof3x`) and
  the player's launcher (`bof3x-launcher`), each out of `all`; nothing packs
  them.

### 1.3 The seams

Each row is a place where the Linux build does what macOS does not allow or
does not have. "Where" is the source as it was at `1fa158ed`. The words in
italics at the end of a row say what wave M1 did there (section 3, "Wave M1
as run").

| # | Seam | Where | What macOS needs |
|---|---|---|---|
| 1 | **The build target** | `CMakePresets.json` has six presets and none for a Mac; `cmake/linux_target.cmake` is the one POSIX desktop target; SDL is built shared off Windows because DXVK opens it by name (`CMakeLists.txt:96`..`110`) | A `macos-arm64` preset, a `cmake/macos_target.cmake`, `BOF3X_BASED=ON`, `BOF3X_D3D11=OFF`, SDL's Metal support on and its Vulkan support off. With no DXVK, SDL can be static (call 4). *M1-l: the game `bof3x`, `bof3x_launcher`, `bof3x_media` and `bof3x_compile` targets; the game and the launcher link on the runner, each out of `all`.* |
| 2 | **The start before any initialiser** | A `.preinit_array` entry maps the window first (`exe_host_posix.cpp:261`). It is an ELF section | Mach-O has no such section. The road Android took, the first constructor by priority, or a small program that maps the window and then loads the game as a library. What order dyld gives is to be measured, not assumed. *M1-h: one Mach-O program; `exe_host_posix.cpp` is its first source and its `constructor(101)` maps the window; the start reads its own initializer section and stops by name if that is not first. Passed on the runner.* |
| 3 | **The loaded image's extents** | `dl_iterate_phdr` and `<link.h>`: `crash_posix.cpp:68`, `:474`; `os/posix/module.cpp:9`, `:63`, `:116`; `exe_host_posix.cpp:994`..`1027` (`__ehdr_start`) | dyld's image list and the Mach header, for the same three answers: the engine's own range, a module's range by address, the build's identity note. *M1-o: dyld's images searched by segment, the Mach header as base, `LC_UUID` as the build id; M1-c: the crash catcher's own image table from dyld's add-image callback. Both measured on the runner.* |
| 4 | **`/proc`** | `env.cpp:84` (`/proc/self/exe`), `memory.cpp:111` and `addr_window.cpp:137`, `:227` (`/proc/self/maps`), `running.cpp` (`/proc/<id>`) | The program's own path, the process's map and the list of processes by the system's calls. `lowmem_probe.cpp`'s `__APPLE__` arms already list a process's free ranges through Mach and are ours to read. *M1-o: `_NSGetExecutablePath` with `realpath`; libproc's `proc_listpids`, `proc_pidpath`, `proc_name`. Measured on the runner.* |
| 5 | **A mapping at one place and no other** | `MAP_FIXED_NOREPLACE`: `memory.cpp:45`, `addr_window.cpp:62` | macOS has no such flag, and a hint is moved without a word ([`platform-probes.md`](platform-probes.md) 3.1). The probe's way: `mach_vm_allocate` with `VM_FLAGS_FIXED`, which refuses a used range. *M1-o: `mach_vm_allocate` with `VM_FLAGS_FIXED`; `MemQuery` by `mach_vm_region`. Measured on the runner.* |
| 6 | **The low fence** | `addr_window.cpp` reserves [64 KB, 4 GB) | Nothing to reserve: `__PAGEZERO` holds it (1.1). The seam is a test that says so at start, and stops by name if it is ever false. *M1-o and M1-h: `FenceRange` tests `__PAGEZERO` and the start stops by name if it fails. Passed in the game's start on the runner.* |
| 7 | **The load address** | `FixLoadAddress`: `personality(ADDR_NO_RANDOMIZE)` and a second start (`process.cpp:233`) so an EXACT quicksave finds its code | macOS has no `personality`. The launcher starts the game, and `posix_spawn` has a flag that turns the slide off (from memory; "not tried", [`platform-probes.md`](platform-probes.md) 3, item 3). Or the Android answer: takes load by name only (call 6). *M1-h: the launcher spawns with flag 0x0100; a game started alone starts itself again once with `POSIX_SPAWN_SETEXEC`. Slide 0 in the game's start on the runner.* |
| 8 | **The signal context** | `cpu_context.h:44`, `:57`, `:72` and `crash_posix.cpp:159`..`178`, `:344`..`387` read Linux's `mcontext_t` (`c.pc`, `c.sp`, `greg_t`) | Darwin's context has other names and is reached through a pointer (measured in M0-c). **Both signals come:** an unmapped word raises `SIGSEGV`, a mapped page without the access raises `SIGBUS` (M0-c); the window probe's nine words were reserved pages and all raised `SIGBUS` ([`platform-probes.md`](platform-probes.md) 6). Every handler that waits for one signal is read: the crash catcher, `text.cpp`'s fault, the stack watch, the task guard. *M1-c: Darwin arms; a fault is told from a sent signal by the exception state. `crash_context_probe` 73 of 73 on the runner.* |
| 9 | **The stacks** | `own_stack.cpp` and `placed.cpp` take `getcontext`, `makecontext`, `swapcontext` unless `__ANDROID__` (`own_stack.cpp:37`..`46`, `placed.cpp:22`..`26`) | macOS marks the three as deprecated (from memory; "not looked up", [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 7). Proposed: the Android body, which needs none of them (call 5). *M1-a: `Bof3Os_StackSwitch` in both files (call 5); no `ucontext`. `stack_switch_probe` passes on the runner.* |
| 10 | **The assembler's spelling** | `:lo12:` page relocations in `task_switch_aarch64.h:136`, `:246`, `:325` and `register_entry_aarch64.h:46`..`77`; `.type`, `.size`, `.hidden` in `own_stack.cpp:241`..`308` | Mach-O spells them `@PAGE` and `@PAGEOFF` and has no `.type` or `.size`; the header says so itself (`register_entry_aarch64.h:30`..`33`). One macro pair for the two spellings. The `_` prefix is already `BOF3_SYM`'s (`common/asm_name.h:19`). *M1-a: `BOF3_PAGE`, `BOF3_PAGEOFF`, `BOF3_LOCAL`, `BOF3_ALT_ENTRY` in `asm_name.h`. `task.cpp`, `field_6.cpp` and `sound.cpp` compile on the runner.* |
| 11 | **Apple's ARM64 calling rule** | `task_switch_aarch64.h:261`, `:277` save and load `x18`. `register_entry_aarch64.h:26`..`28` forwards stack arguments "where they lie" | Apple reserves `x18` and packs stack arguments by their own size, and passes every variadic argument on the stack (from memory). Each asm block and each entry with more than eight arguments is read against Apple's rule, as `asm_by_abi.py` read the x86-64 blocks against Win64's. *M1-a: `Task_SetStackBase` leaves x18 alone on Apple; `mac_census` has 0 sites that break.* |
| 12 | **16 KB pages** | The stack's guard is already 16 KB (`exe_host_posix.cpp:126`); `.stub`'s first `0x3000` bytes share the header's page and do not fault ([`based-image-design.md`](based-image-design.md) 2.5) | The first run of the game on 16 KB pages. Every `0x1000` that means "a page" is read; the page size comes from `sysconf` already in `memory.cpp:36`, `module.cpp:60`, `crash_posix.cpp:486`. *M1-h: the commit asks for whole 16 KB pages, to `0x988000`; the 0x1000 bytes above `.pool` are open and logged. Read back in the game's start on the runner.* |
| 13 | **Small names of the C library** | `pipe2` (`crash_posix.cpp:490`), `renameat2` (`file_move.cpp:57`), `clock_nanosleep` (`named_event.cpp:142`), the semaphore calls (`named_event.cpp:26`, `:109`), `syscall(SYS_gettid)` (`env.cpp:108`) | Each has a Darwin form or the fallback the file already holds for Android. The compile list (wave M0) names every one; this row is the ones a grep shows. *M1-o: `pthread_threadid_np`, `nanosleep`, `pthread_get_stackaddr_np`, `renamex_np`, no `malloc.h`; M1-c and M1-h: `pipe` and `FD_CLOEXEC`. Measured on the runner.* |
| 14 | **The file system** | `os/posix/case_fold.cpp`, `os/case_check.h`: written because Linux's file systems tell `DAT` from `dat` | A Mac's default file system does not (from memory). The fold must not break there, and a path check that expects a miss must be read. *M1-o: `st_mtimespec`; on a volume that ignores case the exact-name `lstat` answers first. The runner's volume ignores case (measured).* |
| 15 | **The home** | `BOF3X_HOME`, else the program's folder (`src/common/home.h`) | A program inside an app bundle cannot write beside itself, and a downloaded app may be run from a read-only place (from memory). The home is then a folder under the user's `Library` (call 3). *M1-h: `BOF3X_HOME`, then `RECOMPLAUNCHER_DATA`, then `~/Library/Application Support/bof3x`; seven writes go there. Not run with a bundle.* |
| 16 | **Metal** | `render_sdlgpu.cpp:596`..`635`, the shader table | The MSL row (stage S5a's 5D) and what it must keep: `invariant` on the position, the two `fma`s, the arithmetic's order ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 1.3). The window at a Retina density. The launcher's own 2D renderer. *M1-r: the MSL row in the game, `BOF3X_SDLGPU_MSL`, `api=metal`; M1-l: the launcher's window asks for the display's pixels. Nothing drawn.* |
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

### Wave M1 as run (2026-12-17)

Launched at the owner's word on 2026-12-17 and run the same day. Six units,
each in its own worktree under `D:\bof3x-runs\macos\m1\` on a branch
`macos/m1-<u>` from `743af836`; a coordinator merged them into `macos/m1`
(`git log --first-parent 743af836..macos/m1`: `9ef417ac` to `4bd1b9c6`, then
`f5bcc0e2`, which changes the runner script alone). The desktop has no macOS
SDK and gets none (a license question), so every Mac compile, link and run is
GitHub's `macos-15` runner, by the `Probes` workflow's new `macos-m1` job
(`tools/platform_probe/mac_m1.sh`). The runner is as in M0: macOS 15.8.3
(24H241), "Apple M1 (Virtual)", 3 cores, 16 KB pages, Apple clang 17.0.0,
SDK 15.5. No game data went to a runner.

**What the runner measured, run by run** (each run's files are kept on the
desktop under `D:\bof3x-runs\macos\m1\ci\<run>\`):

| Run | Commit | What it showed |
|---|---|---|
| 50048795518 | `9ef417ac` | The base: 844 of 859 files compile (M0's list, no row moved). `bof3x_os` fails in 9 files, 22 error lines. Apple clang 17 also refuses a conditional branch to a label that is not assembler-local (`task_switch_aarch64.h:184` and five more), which the desktop's LLVM clang 22 takes |
| 50053455709 | `ba014984` | 851 compile. `sound.cpp`'s next error shows behind `malloc.h` (the `asm` of its table jump). The bundle probe runs. `os_darwin_probe` does not compile (`kill` undeclared: Darwin's `wait.h` does not bring it; fixed in `958133c1`) |
| 50054729451 | `958133c1` | 856 compile. `bof3x_os` fails in `process.cpp` alone. `bof3x_overlay_text`, `rl_achievements` and `bof3x_media` build. `os_darwin_probe`: 0 failed. `stack_switch_probe`: one counted line failed, the guard's child ("exit -1"; the probe's fault, M1-a below) |
| 50056194206 | `9d56f5c7` | 857 compile. `crash_context_probe`: 73 of 73 |
| 50057186757 | `5a415a54` | **859 of 859 compile.** `bof3x_os` builds. The player's launcher links (48 objects, 5,867,008 bytes, `minos 15.0`, system libraries and frameworks alone) and runs `--list`, an unknown switch and `--prepare` (below). `stack_switch_probe`, `spawn_probe` and `first_init_probe` in both link orders give what is wanted. The game compiles (813 objects); its link lacks `bof3x::HomeDir()` alone (fixed in `4bd1b9c6`). `mac_census.py --check`: 213 sites |
| 50059129980 | `4bd1b9c6` | **The game links:** 814 objects, 16,826,648 bytes, `minos 15.0`, `sdk 15.5`, system libraries and frameworks alone, 0 undefined names that are not the system's. `codesign -dv`: `flags=0x20002(adhoc,linker-signed)`, so the linker signs it ad hoc by itself. Its first start, below |

**The game's first start** (run 50059129980, `game_bof3x.log`): no launcher,
no game data, an empty working folder, `BOF3X_HOME` a scratch folder. In the
log's order:
- the start-order check passes: the program's first initializer is
  `PreInitFirst` (header + 0x6CF0), and none of the 442 images dyld loaded is
  from the program's own folder;
- slide 0 "by the launcher or by its own second start": started alone, the
  game started itself again once with `POSIX_SPAWN_SETEXEC` and ASLR off; the
  program at `0x100000000..0x102BD0000`; the build line names its `LC_UUID`;
- `ImageBase()` `0x400000` set by `exe_host_posix.cpp`'s `constructor(101)`;
  `Engine_Main` on the placed stack `0x200000060000..0x200000160000`;
- the window: 4 GB at `0x200000000000`, reserved before any initializer of
  ours;
- the fence: `__PAGEZERO` `0x0..0x100000000` holds `[0x10000, 4 GB)` with no
  access, and nothing else is mapped there;
- the layout on 16 KB pages: `.pool`'s last page runs to word `0x00988000`,
  so the 0x1000 bytes at `0x00987000..0x00988000` are read-write (logged);
  `.stub` `0x00401000..0x005C4000` is no-access;
- then the stop by name that a start with no install must give: "FATAL:
  data: BOF3X_EXEIMAGE unset."

The process did not end after its `FATAL` line: the script's 120 s limit
ended it (exit 142, `SIGALRM`).
It waited on `Fatal`'s message box, which no one clicks on a runner (run
50066533647, the game alone in a folder): `sample` after 15 s has the main
thread in `Fatal`, `SDL_ShowSimpleMessageBox`, `-[NSAlert runModal]` and
AppKit's event loop, all of it on our placed stack. The same stop with
`BOF3X_SELFTEST_ONLY=1` (no box) ends with exit 3. With `bof3x-launcher`
beside it, a game that no launcher started hands over to it and ends 0, as on
the other systems (run 50062142153, the full job on the merged tip: every
step passed).

**M1-o, the OS layer (seams 3, 4, 5, 6, 13, 14; `macos/m1-o` to `6c216692`).**
- *Decision: Darwin arms in `src/os/posix`, no `src/os/darwin` folder.*
  `linux_tree.py` compiles every file under `src/`, so a folder of its own
  would have put Darwin files in the Linux and Android lists and kept
  `posix/module.cpp` in the Mac's. Two parts differ whole (`module.cpp`, and
  `ProgramsRunning` in `running.cpp`); the rest differ by a few lines.
- Seam 5: a fixed place is `mach_vm_allocate` with `VM_FLAGS_FIXED`, its
  protection set after. A start off a system page's edge is refused
  (`EINVAL`) before Mach is asked. `MemQuery` is `mach_vm_region`.
- Seam 6: `FenceRange` reserves nothing. It tests that the program's
  `__PAGEZERO` holds `[64 KB, 4 GB)` and that no region inside it could get
  access.
- Seam 3: dyld's images, searched by segment and not by their order; the
  base is the Mach header; the build id is `LC_UUID`.
- Seam 4: `_NSGetExecutablePath` with `realpath`; libproc's `proc_listpids`,
  `proc_pidpath` and `proc_name`.
- Seam 13: `pthread_threadid_np` (`syscall(SYS_gettid)` compiles on Darwin
  but is another call there, from memory: a fault no compile list shows);
  the named event polls a `sem_open` semaphore and naps by `nanosleep`;
  `pthread_get_stackaddr_np` and `pthread_get_stacksize_np`;
  `renamex_np(RENAME_EXCL)` first; `malloc.h` out of `sound.cpp` and
  `music.cpp`, its line kept as a comment so that `__LINE__` holds (deleting
  it moved immediates in the x86_64 objects).
- Seam 14: `st_mtimespec`. On a volume that ignores case the exact-name
  `lstat` answers first, so the fold does not walk.
- *Measured* (`tools/platform_probe/m1/os_darwin_probe.cpp`, which links the
  real files; run 50057186757, 0 failed): a fixed reservation, and its
  refusal over a used range (`KERN_NO_SPACE`, errno 17). **Mach itself takes
  a start off a page's edge and moves it down** (asked `0x100141000`, got
  `0x100140000`), which is why the layer refuses first. `mprotect` of an
  unmapped range gives `ENOMEM`; a file's mapping is not private and the
  heap is; `FenceRange` passes; `ModuleImage`'s base equals `dladdr`'s and
  dyld's image 0; `LC_UUID`; the program's path; two threads, two ids; a
  thread's stack holds its locals; `ProgramsRunning`, a name longer than 16
  bytes included; the named event (56 and 59 ms for a 50 ms wait); the move
  that keeps an existing name; the temporary folder's volume ignores case.

**M1-c, the context (seam 8, and the crash catcher's part of seam 3;
`macos/m1-c` to `4877de5b`).**
- Darwin arms in `cpu_context.h`, `crash_aarch64.h` (`FillRegistersDarwin`,
  `IsAccessFault`), `crash_posix.cpp` and `crash.cpp`, and a new
  `crash_darwin.h`: the catcher's own image table, filled by dyld's
  add-image callback before any fault, with `Peek` by
  `mach_vm_read_overwrite`. Nothing at the fault calls dyld, allocates or
  takes a lock.
- *Decision: a fault is told from a sent signal by the exception state.*
  `si_code` does not tell them apart on a Mac (M0-c). A `SIGSEGV` or
  `SIGBUS` is a fault when its syndrome's class is an abort (EC 0x20, 0x21,
  0x22, 0x24, 0x25) and `__far` equals `si_addr`.
- *Decision: the reporter is woken by a byte down a pipe*, not by an unnamed
  semaphore (Darwin's fail, from memory) and not by `pipe2` (Darwin has
  none).
- *Decision: step 23's end runs on the faulting thread.* SDL 3.4.16's Cocoa
  message box does a `dispatch_sync` onto the main queue from any other
  thread (read, `SDL_cocoamessagebox.m:134`), so the reporter's `Fatal`
  would wait for ever while the main thread waits in the handler. Once the
  report is written, the handler returns into `EndAsFatal` on a stack of its
  own, and `Fatal` shows its box and ends with code 3. macOS's ReportCrash
  then writes nothing (from memory); `bof3x.log` is the record.
- No pointer-signature stripping: our code signs nothing, and the runner's
  `lr` values carry no bits above 47.
- *Measured* (`crash_context_probe`, run 50056194206 and again in
  50057186757, 73 of 73): a read of `0x10` raises `SIGSEGV` (code 2, esr
  `0x92000006`, `far` equal to `si_addr`); a write to a read-only page and a
  call into a no-access page raise `SIGBUS`; `udf` raises `SIGILL`; `brk`
  raises `SIGTRAP` with pc on the `brk`; `raise` and `kill` carry a system
  call's syndrome (esr `0x56000080`) and are not faults; a handler that
  writes pc and sp resumes there; `Peek` refuses what it cannot read; the
  image table holds 44 images and adds a `dlopen` made later (`libz.1.dylib`).

**M1-a, the assembler and the stacks (seams 9, 10, 11; `macos/m1-a` to
`a550c959`, and `7e6d037d` for the probe).**
- `src/common/asm_name.h`: `BOF3_PAGE` / `BOF3_PAGEOFF` (`:lo12:` on ELF,
  `@PAGE` / `@PAGEOFF` on Mach-O), `BOF3_LOCAL` (`.L` / `L`),
  `BOF3_ALT_ENTRY`, and the `.hidden`, `.type` and `.size` lines
  (`.private_extern` and nothing on Mach-O). On ELF each gives the text the
  blocks had.
- *Decision: `Task_RunAll`'s `next` is an `.alt_entry` symbol.* On Mach-O a
  `.L` label is an ordinary local symbol that starts an atom. With a plain
  `L` label, `Task_BackToScheduler`'s `b` into `Task_RunAll` got no
  relocation, and under ld64.lld 21 with `-dead_strip -order_file` it landed
  outside any function. With the alt entry it has a `BR26` relocation and
  lands at `Task_RunAll+0xc4`. Measured with LLVM's linker on the desktop,
  not with Apple's.
- Seam 11: `Task_SetStackBase` leaves x18 alone on Apple (`str` / `ldr x30`
  in the pair's slot); `mac_census` has 0 sites that break.
- Seam 9: `own_stack.cpp` and `placed.cpp` take `Bof3Os_StackSwitch` on a
  Mac (call 5), with no `ucontext` and no `MAP_STACK`. *Decision:*
  `placed.cpp` switches the calling thread onto the range; it does not make
  Android's thread, because Cocoa wants the main thread (from memory).
  `MemHolders` walks `mach_vm_region`.
- *Measured* (`stack_switch_probe`, run 50057186757, 0 counted lines
  failed): on the own stack and on the placed stack, `malloc`, `snprintf`, a
  C++ throw caught there, a 96 KB frame touched page by page, still the main
  thread, a signal's handler with and without `SA_ONSTACK`, the own stack
  run from the placed one and back, a top that is not 16-aligned refused.
  An overrun into the placed stack's guard raises `SIGBUS` (code 1), and the
  handler runs on the alternate stack. **After `fork`, Darwin gives the child
  its alternate stack disabled** (flags `0x4`): the same overrun with it so
  killed the child (signal 4), which the probe's first form read as a
  failure. The counted case sets the stack again in the child: the game
  does not fork after the crash catcher sets its alternate stack.

**M1-h, the host (seams 2, 7, 12, 15; `macos/m1-h` to `6ac3de9a`).**
- *Decision, seam 2: road B, one Mach-O program.* `exe_host_posix.cpp` is
  the first source of the `bof3x` target, and its `constructor(101)`,
  `PreInitFirst`, maps the window. The host reads the program's own
  `__init_offsets` (or `__mod_init_func`) and stops by name if its
  initializer is not first, or if a library of ours is loaded. Road A (a
  loader and the game as a library) was not taken: the spawn flag's slide 0
  is measured for a program, not for a library opened by `dlopen`, and the
  system's libraries initialize first on both roads.
- Seam 7, call 6: the launcher spawns the game with
  `_POSIX_SPAWN_DISABLE_ASLR` (0x0100). A game started with no launcher
  starts itself again once, in place, with `POSIX_SPAWN_SETEXEC` and the
  flag, and logs Fixed at slide 0, or Refused with the slide or the errno.
  `BOF3X_ASLR=1` keeps the random base. Darwin has no `pipe2`: `pipe` and
  `FD_CLOEXEC`.
- Seam 12: the commit of `[0x5C4000, 0x987000)` asks for whole 16 KB pages,
  to `0x988000`, and a read-back checks the run's end. `.pool` is used whole,
  so the 0x1000 bytes above it cannot be closed on 16 KB pages; they are
  logged, as design 2.5 does for the header's gap. Linux and Android are
  unchanged.
- Seam 15, call 3: `HomeDir` is `BOF3X_HOME`, then `RECOMPLAUNCHER_DATA`,
  then `~/Library/Application Support/bof3x`, made when absent. On a Mac
  these go to the home: `bof3x.log`, `bof3x.ini` (the Config pages, the
  launcher, and `--prepare`), `bof3x.window`, the F11 frame
  (`magic_080.cpp`) and `bof3x-launcher.log`. A sixth folder, Python's
  bytecode cache, goes to `<home>/python-cache` through M1-l's
  `PYTHONPYCACHEPREFIX`.
- The window in points (`game_window.cpp` `WindowedRect`, Mac only): the
  target's scale counts pixels and the window's size is in points, so on a
  2x display a windowed start with no saved placement opened twice the
  size; the scale is now divided by `SDL_GetWindowPixelDensity`. Read, not
  run.
- *Measured* (run 50057186757): `POSIX_SPAWN_SETEXEC` is `0x40`; a restart
  with it keeps the process id and takes slide `0x44c4000` to 0; a child
  with the flag and `posix_spawn_file_actions_addchdir_np` at slide 0 in its
  folder; a missing program gives `ENOENT` from `posix_spawn` itself; a
  pipe holds **65,536 bytes** (the unit's report said 16 KB, from memory;
  the 4,096-byte input cap holds either way); `PIPE_BUF` 512. The first
  initializer test gives "yes" and "no" for the two link orders, and its
  walk agrees with what ran. The game's start above.

**M1-r, the renderer (seam 16; `macos/m1-r` at `388ac55d`).**
- `render_sdlgpu.cpp` takes the MSL row on a Mac alone: `shaders_msl.h`
  included there only, entry `main0`, the size without the raw string's
  zero, the GLSL's hash as the source check. These are the GPU probe's
  values, which ran on the runner in M0.
- `BOF3X_SDLGPU_MSL=plain|precise|pragma`, a developer's switch for M2;
  unset is `plain`, the form SDL compiles with `options:nil`; another word
  stops the start. A Mac's no-device stop names Metal.
- The launcher: `Api::kMetal`, read, written and offered on a Mac alone;
  `metal` is the default and the box's one entry. A `d3d11`, `d3d12` or
  `vulkan` from another system is refused by the existing check, the game
  gets Metal with a line on stderr, and the next save writes `api=metal`. A
  Windows build reads `metal` as an unknown word. `gpu_probe.cpp` answers
  for Metal (M1-r's change, applied by M1-l). `checks.yml` runs
  `compile_shaders_msl.py --check`.
- *Read in SDL 3.4.16, not run:* the Metal driver reads none of the four
  feature properties; depth clip becomes `MTLDepthClipModeClip`; both of the
  game's formats reach `METAL_SupportsTextureFormat`'s `return true`; the
  present modes are VSYNC and IMMEDIATE alone, no MAILBOX, so a run with
  vsync off is IMMEDIATE; 2 frames in flight; the SDR layer is tagged sRGB.
  The game's window already asks for the display's pixels off Windows, and
  Cocoa's content scale is 1, so the window opens at 640 x 480 points.
  `NSHighResolutionCapable` must be true in `Info.plist`
  (`SDL_cocoametalview.m:120`..`122`).
- *Measured:* the launcher's `--list` on the runner prints `api=metal`.
  Nothing has been drawn on a Mac.

**M1-l, the player's launcher, the targets and the runner job (`macos/m1-l`
to `dd303452`).**
- `tools/platform_probe/mac_m1.sh` and the `macos-m1` job: by hand alone
  (`job: macos-m1`, `steps` for a part), not in `all`. It configures, builds
  each library, the launcher and the game with every error (`-k 0`), writes
  the Mac list with every error of each file, runs `mac_census.py --check`,
  runs the wave's probes from a table (`M1_PROBES`), and starts the launcher
  and the game with no window and no game data. Nothing M0 settled runs
  again. *Decision:* a push that changes `mac_m1.sh`,
  `tools/platform_probe/m1/` or the workflow file alone no longer starts the
  short jobs (before, a change to the workflow file started every job of
  `all` on each branch it was pushed to).
- `cmake/macos_target.cmake` has the targets that `linux_target.cmake` has:
  the game `bof3x` from `--cmake-list --no-d3d11` with `exe_host_posix.cpp`
  first (the configure stops if the list lacks it), `bof3x_launcher`
  (`bof3x-launcher`) with the two names files beside it, `bof3x_media` and
  `bof3x_compile`. Each is out of `all` (`_macos_not_in_all`), the game and
  the launcher too, though they link now. No `-pie`, `-no-pie`, RUNPATH,
  `-z separate-code` or `--error-limit`; SDL is static and brings its
  frameworks.
- The launcher, all under `__APPLE__`: in `bof3x.app` it finds `runtime/`
  and the names files in `Contents/Resources` (`LauncherDataDir`), and a
  plain folder works as on Linux; in the app only the app's own Python is
  tried (call 7); `ffmpeg` and Python are also looked for in
  `/opt/homebrew/bin`, `/usr/local/bin` and `/opt/local/bin`, and the
  importer is given the `ffmpeg` found; the binding cells name Option and
  Command; the window asks for the display's pixels (not a check's hidden
  window); in a bundle, Python children get `PYTHONPYCACHEPREFIX=<home>/python-cache`.
- *Measured* (`bundle_probe`, from run 50053455709 on): as a plain program
  and inside `Probe.app` started by its path, `SDL_GetBasePath` and
  `LauncherDataDir` agree. Started through a symbolic link to the program in
  the bundle, they do not: `SDL_GetBasePath` gives the link's folder, and
  `LauncherDataDir` (from the real path) gives `Contents/Resources`. The
  launcher uses the second. The launcher on the runner (run 50057186757,
  `BOF3X_HOME` a scratch folder): `--list` prints the settings, exit 0; an
  unknown switch prints the usage, exit 1; `--prepare` finds the importer
  and stops on the runner's own Python, "Python does not have the package
  Pillow", exit 21.

**The other builds did not move.** Each unit compiled its touched objects
at its base and its tip and compared them with `codegen_same.py`: Windows
i686 and x86_64, and Linux x86-64 and aarch64 in the WSL (base and tip
built in one folder), 0 differ in each unit; M1-a also Android's
`own_stack` and `placed`, byte-identical without debug information.
`tools/os_host` passed at both Windows widths and on Linux x86-64 in units
o, a and h, and in M1-a also with the Mac's stack bodies built on Linux
(`-DBOF3_OS_OWN_SWITCH=1 -DBOF3_OS_PLACED_SWITCH=1`, 808 checks, 0 failed).
**The gate at the full merge (`4bd1b9c6`):** Windows i686, 1,164 objects,
and x86_64, 887 objects, 0 differ from the base.
**The other builds**, each built at the base and at the tip in one folder:
Linux x86-64, 878 objects, and aarch64 (cross), 878; the Android arm64-v8a
game, 829; `src/os`'s 28 by stripped objdump on each: 0 differ. The aarch64
game does not link there, at the base either (no DXVK library for the cross
build). `linux_tree.py --check`: x86-64 861 of 861, aarch64 861 of 861,
Android 860 of 862 (the two that wait need `d3d11.h`). `fnptr_census --check`:
0 failing. `os_tests` on Linux: 808 checks, 0 failed.
**`checks.yml`'s 33 `python tools/...` steps** passed at the merge but one:
`width_census --check-based` found two bare widenings in
`exe_host_posix.cpp`'s `FirstInitialiser`, which reads a Mach-O section at
its native address and no game word, so they stay and are listed in
`analysis/based_census.tsv` (`15d4d8fb`; that file's rows alone: some 1,600
others were behind at the base already). `os_census.py --headers` now sees
`mach/`, `mach-o/` and `crt_externs.h` (`2c8b7142`). **Not built:** Android
x86_64.

`analysis/linux_tree_macos_arm64.tsv` is the runner's `--write` at `5a415a54`
(run 50057186757): no row, every file compiles.

**Still from memory after wave M1** (each unit's report; not measured on the
runner): `sem_init` failing on macOS; ReportCrash writing nothing after
`_exit(3)`; that dyld runs its callbacks under its lock; Cocoa's
main-thread rule; that `fork` is not safe once Cocoa is loaded (the reason
for `posix_spawn`); ld64 loading an archive member only for a name left
undefined (the start's own check holds the order whatever it does);
Darwin's `SYS_gettid` being another call; that every Apple-silicon Mac has
`MTLGPUFamilyMac2`; the compositor's color match of the sRGB layer;
whether IMMEDIATE tears in a window; Metal's 16,384 texture limit; a
Finder-started program's short `PATH`; Homebrew's and MacPorts' folders;
that a new Mac's `/usr/bin/python3` only offers to install the command-line
tools; `PYTHONPYCACHEPREFIX` read since Python 3.8; that a `MemAlloc` asking
for read-write-execute may be refused without `MAP_JIT`.

**Not checked by wave M1:** nothing has drawn a frame, played a sound, read
a pad or run with game data on a Mac. No real Mac has run anything: every
line above is the virtual runner's. The launcher's window and the game's
window have never opened on a Mac, no app bundle has been made, and no
`Info.plist` exists. The aarch64 Linux half of `crash_context_probe` (the
Pi's) and `tools/os_host` on a Mac were not run. Two threads that fault at
once, the second the main thread, still hang at the box (M1-c, noted, not
fixed); `OnTrap`'s `Fatal` still runs inside the handler.

**What wave M1 leaves for M2** (a session on the owner's Mac, not launched):
- The three MSL forms of `BOF3X_SDLGPU_MSL`: first `gpu_probe` on the Mac,
  pixels counted against the Linux reference (never digests, M0-g); then one
  recorded route three times with the SatPixie look on, its frames counted
  against the Linux shots; the form with the fewest different pixels in the
  look's picture is the one to take.
- The present modes: VSYNC and IMMEDIATE alone on Metal. A run with vsync
  off, and whether IMMEDIATE tears in a window.
- `WindowedRect` on a 2x display: F8 to windowed with no saved placement
  opens at the same size in points as on a 1x display.
- `tools/os_host` on a Mac needs two Mac arms first: `TestNamedEventClose`
  looks for `/dev/shm` under `!_WIN32`, and Darwin has none;
  `TestCaseFold` expects a volume that tells case, and the runner's does not
  (it needs the "folds" arm the case-check test already has).
- The open line above: what the game's stop waits on.

**What wave M1 leaves for M3-k** (the package):
- `NSHighResolutionCapable` true in `Info.plist` (SDL's own note), or the
  windows get no high-density backing.
- The two programs in `Contents/MacOS`, side by side (`StartOwnDirectory`
  stays that folder); `runtime/` and the two names files in
  `Contents/Resources` (`LauncherDataDir`).
- The manifest's `folders.logs` is the home: `bof3x.log` and
  `bof3x-launcher.log` are written there on a Mac.
- The app's own Python with Pillow (and capstone) at
  `runtime/python/bin/python3`: in a bundle the launcher tries no other.
- `PYTHONPYCACHEPREFIX`: the launcher sets it in a bundle; the bundle stays
  unwritten.
- Not assigned: `exe_icon_sdl.cpp` writes a developer's self-test icon
  beside the program (`OwnDir`, `:302`), which inside a bundle is
  `Contents/MacOS`.

**A finding outside this round:** `WindowedRect` on Wayland at 200 % has the
same arithmetic (a scale in pixels times a size in logical units), so a
windowed start with no saved placement there opens twice the size. Read,
not run, and not fixed: the fix would move the Linux objects.

### Wave M2, the first link and the first run (the owner's Mac)

**Launched 2026-12-17 on the owner's Mac ("Wave M2 as run" below).** The first link on
the runner was done in wave M1 (run 50059129980). What is left is the first
start on a real Mac with the owner's game data: the launcher, a setup, the
title screen, one route by hand, and the items "Wave M1 as run" leaves for
M2. Expect what the Pi's and the Switch's first runs showed: faults no
reading found ([`arm64-linux-round.md`](arm64-linux-round.md) "Wave A2 as
run"; [`android-round.md`](android-round.md) 11.2, 11.4). Each is fixed in
its seam's file and written up here.

### Wave M2 as run (2026-12-17)

**The machine:** the owner's MacBook Air (Mac14,2, Apple M2, 8 GB), macOS
27.3 (26C62), its built-in Retina display (2560 x 1664); Apple clang 21.0.0
from the Command Line Tools, no Xcode. The worktree at `7bf779e9`
(`macos/m1`), then the branch `macos/m2-pump-stack` from `main` `9e1976ac`.

**The setup:** `importer.py setup --home ~/bof3x-runs/home` from three
sources (the PC CD's zip, the PlayStation USA disc, the PSP Europe disc):
167 s, exit 0; 742 DAT, 166 BGM and 893 SND files, en-US and en-150 laid in,
`capcom.avi` re-encoded to Cinepak. The build of `bof3x` and the launcher:
exit 0 (one `ld` warning, SDL's library named twice). The self-test start:
done, exit 0.

**The launcher:** opens on Metal (`renderer metal`). **Fault 2, fixed:** its
own capture (`--script "shot ..."`) was 1280 x 960 with the page drawn in the
top-left 640 x 480 only. Dear ImGui's SDL_Renderer backend scales its clip
rectangles by the framebuffer scale and leaves the vertices to the
renderer's scale, which the program sets (`SDL_SetRenderScale`, as its
`example_sdl3_sdlrenderer3` does); `FrameEnd` now sets it on macOS. The same
capture after: the page fills the backing, the letters at full density.
Seen in the capture only: remote control gave this session no screen.

**The first game start, fault 1: D444's class on macOS** (`known-defects.md`
D444, the amendment of this day). The title drawn on Metal, and at frame 502
a jump to address 0 from `Task_RunAll`: the window icon's AppKit call
(DIV-0095) from WinMain's loop took the loop to 0xED0 bytes above
`Task_StackTop` and task 0's suspended frame was zeroed. `pump_stack` was
Windows' alone; it now switches on macOS too, and the icon goes through it.
After the fix the same route reaches the title menu (the PC's own Chinese,
the language with no ini), the guard's least room 0x6F60.
**Its neighbors, found by reading on the Windows desktop the same day:** F8's
mode change and the pointer's show and hide called SDL from the loop's own
room too. Both now go through `pump_stack` (`game_window.cpp`). **To run on
the Mac:** F8 to fullscreen and back, at the title and in a field, with
`BOF3X_TASKGUARD=1`, and its least room.

**The stop's wait (M1's open line), settled as designed:** after the fault
the process waited on `Fatal`'s box, as M1's `sample` showed on the runner
(`NSAlert runModal` on the main thread). `Fatal` shows its box unless
`BOF3X_SELFTEST_ONLY` is set (`hook/log.cpp`), on every system but Android's
harness runs: a player reads it and the game ends with code 3 on OK. An
unattended run on a Mac has nothing to press it; `tools/input_run.py` has no
Mac host yet, so a hand-made run ends it with `kill -9`. SIGTERM did not end
it while the box was up (SDL turns SIGTERM into a quit event, from memory;
not read).

**The GPU probe on an Apple GPU** (`gpu_probe`, the Apple M2, driver
`metal`, MSL and metallib): 0 failures in the three forms. Its 54 pictures
against the macos-15 runner's paravirtual device (run 49289708059): **33
identical by digest** (the scene, both presents, the overlay, the look's
four passes, the 4,480 x 1,920 target, mip levels 0 and 1, in every form);
the 21 that differ are mip levels 2 to 8, the driver's own downsampling.
So the differences M0-g counted against llvmpipe are the Apple GPU's, not
the paravirtual device's. Between the forms, as on the runner: the scene
and the presents identical; the look's blurs 666 to 1,389 pixels (1
level), its picture 358,600 (pragma) and 982,235 (precise) pixels from the
plain form, 5 levels at most. Which form the game takes still needs the
look's route against the Linux shots, which are not on this Mac.

**`tools/os_host` on the Mac:** died with SIGBUS in its first memory test;
given its page, 28 of 806 checks failed, every one the test's assumption:
the page size (16 KB), a read-write-execute page (W^X), below 4 GB
(`__PAGEZERO`'s: the arena now opens in a window, as the based game's),
a constant in `(__TEXT,__const)` inside the executable segment, the guard
page's SIGBUS, the volume that folds case (the arm M1 named), and no
`/dev/shm` (the arm M1 named). After the Mac's arms: 782 checks, 0 failed.

**The route by hand:** the owner played the intro on the fixed build
("it feels pretty good"); the one thing seen was a slight tear.

**The present modes (M1's item), settled by DIV-0266:** that tear. Metal has VSYNC and IMMEDIATE only, and
with no vsync asked the renderer took IMMEDIATE. The Settings page now has
"Frame present" (Mailbox, the default, else Vsync; Vsync; Immediate), so a
Mac takes VSYNC unless the player asks otherwise; the log line says which
was asked and which was taken. A timing run on a Mac pins
`BOF3X_PRESENT_MODE=immediate`; the frames and the hash do not depend on it.
`tools/launcher_host`'s `config_tests` on the Mac: 5,954 checks, 63
failures, the same 63 before and after the change; the suite is a Windows
host's (the API defaults, the language list) and has no Mac arms yet.

**Route replays on the Mac (`input_run.py --host mac`):** the Linux path
with three Darwin arms in `tools/linux_run.py`: a process asked of `ps`
(no `/proc`), the log in the home, and a window, since SDL's offscreen
driver gives Metal no device ("SDL_HINT_GPU_DRIVER metal unsupported"); the
sound goes to the dummy driver. `title_timeline`: 11 frozen shots, done at
601. `combat` with its save: done at 2,620. `combat_ab` twice: 43 of 43
shots identical, the last on "You won the battle!". `abc_run.py` and
`attract_run.py` were not tried.

**Control runs: the ten routes twice on the Mac (2026-12-17, `a1b5691c`,
`bof3x` sha256 `43cb4ff0f2dffb0b...`).** `input_run.py --host mac
--only-slot0 --minutes 40`, `BOF3X_OPT=none BOF3X_LAYERING=0 BOF3X_SCALE=2`,
`tools/statehash_skip.txt` (179 ranges, list hash `AFD29A9A` in every
file), no language, the `home` install (`orig6`'s three discs), Metal, a
window (unfocused), dummy sound. Every run ended `done`, with no `CRASH` or
`FATAL` line. `statehash.py diff` of pass a against pass b:
- **Identical, 9 of 10:** field_menu (1,409 ticks), menu_screens (1,729),
  combat (2,561), dragonTransform (4,289), cutsceneAndNue (7,361),
  whelpBoss (13,121; 7 min 30 s here, 12 min 52 s on the Pi),
  worldMapAndAreaTransition (2,113), caughFish (3,841),
  masterAndManillo (5,505).
- **shop:** 9 pages differ on ticks 2728..2771, identical before and on
  every tick after (3,137 compared): the DIV-0201 jingle window of
  `state-hash.md` 6 (the laptop 2712, the desktop 2713, the Pi 2672).

So the Mac's own runs repeat, and the 2x display does not move the hash.
The files are on the Mac in `~/bof3x-runs/m2/hash/`, and with the
desktop's result sets. Proof 1 itself (against `linux-narrow`) is open:
the references are not on the Mac.

**Not done in M2 so far:** the choice of MSL form (the look's route against
the Linux shots), `launcher_host`'s Mac arms,
`WindowedRect` on this 2x display, and a look at the windows on the screen
itself; F8 (above).

**The other builds (the Windows desktop, 2026-12-17):** with the icon, F8 and
the pointer on the pump's stack, Windows i686 and x86_64 build, and against
`main` `9e1976ac` `magic_080.cpp` and `game_window.cpp` alone differ (2 of
1,164 objects, 2 of 887). Linux x86-64 builds. `os_tests` with the Mac's arms
on Linux: 808 checks, 0 failed. The game was not run on either system. DIV-0266's setting came after this; it was
checked on the desktop afterwards (below).

**DIV-0266 on Windows and Linux (the desktop, 2026-12-17, at `d259b245`).**
Windows i686 and x86_64 and Linux x86-64 build. Each choice gives its mode,
and the log names it: on Windows (64-bit and 32-bit; Vulkan, Direct3D 12 and
11), and on Linux under X11. Under WSLg's Wayland, Immediate falls back to
Mailbox: the window does not offer it. Mailbox stays the default where it
was. Vsync draws 61 frames a second at x8 while the logic runs 244, and the
game holds 30 at x1, so Vsync slows nothing down. The entry failed
`ledger_check.py` and `ledger_registry.py --check` as pushed; `6e1ae5ae`
repaired the fields, regenerated the launcher's table and the preset
fixtures, and grays the box under a preset (Shipped and Repaired set
`present=vsync`).

**The Mac's routes against the references: two variadic calls (the desktop,
2026-12-17).** Against `win64-narrow`, the Mac's control runs differ in game
state on five routes, each time from the tick a menu or window opens
(field_menu and menu_screens 1109, worldMapAndAreaTransition 640,
whelpBoss 613, shop 2714), plus four pages from tick 0: `0x65D000`
(`Cfg_Fullscreen` 1 under a windowed `BOF3.CFG`), `0x66B000`, `0x7C9000`
and `0x7DE000`. A fresh Linux x86-64 run at `52e64904` (headless, `orig6`'s
install, `--only-slot0`) is identical to `win64-narrow` on all 1,409 ticks
of field_menu, so the reference held and the difference was the Mac's.
Dumps at ticks 100, 1108..1110 on both: the party's records are the same
bytes; only the text buffer at `0x904BA0` differs, and the Mac's card
reads LV 18, HP 18/18, AP 18/18, TIME 00:00 where Linux shows 38, 332/332,
125/125, 42:39. The cause: three callee types called the game's variadic
`Crt_sprintf` and `Crt_sscanf` through fixed-argument pointer types
(`map_field_objects_callees.h` `sprintf`, `shell_callees.h` `scan_pair`
and `format`). Apple's arm64 passes every variadic argument on the stack, so
the callee read the stack, not the registers the caller filled; Windows and
Linux pass the first ones the same way either way. `Cfg_Load`'s
`scan_pair` is the `0x65D000` page. The fix makes the three types variadic,
as the definitions are (and the two fuzz files' stand-ins). Windows
objects: i686 1,164 compared, only the two fuzz objects differ; x86_64 887
compared, one line number in `magic_080.cpp`'s `Gfx_BeginFrame` (a `Fatal`'s
`__LINE__`, three lines moved). Linux x86-64 with the fix: field_menu and
menu_screens identical to `win64-narrow`. **Not run on the Mac yet.** Every
other route into the two functions is through the variadic type
(`sprintf_` in six callee headers, the harnesses' direct calls).

**After the fix (the desktop, 2026-12-17).** At `fa9aa865` the Mac's runs
hung at tick 0: `BOF3.CFG` now read rightly opened a window, which a
process started from another one is not made key on macOS, so no
activation came and the loop waited for it. Every earlier Mac run was
fullscreen through the misread flag, which took the focus. `c7abafe2`
starts the loop unfocused on macOS (DIV-0033's entry), and the Mac's pass c
ran all ten to `done`, with menu_top0 reading LV 38, 332/332, 125/125 and
42:39. `statehash.py diff` against `win64-narrow`:

| Route | Windows x86-64 at `fa9aa865` | Linux x86-64 at `fa9aa865` | Mac pass c at `c7abafe2` |
|---|---|---|---|
| field_menu, menu_screens, combat, dragonTransform, cutsceneAndNue, worldMapAndAreaTransition, caughFish, masterAndManillo | identical | identical | the four pages alone |
| shop | identical | the jingle window, 2713..2771 | the four pages; the jingle window, 2714..2771 |
| whelpBoss | identical | identical | the four pages; `0x802000` 613..615, `0x903000` 613 |

"The four pages" are `0x65D000`, `0x66B000`, `0x7C9000` and `0x7DE000`,
from tick 0: the display, the sound and the settings page; Android's proof
saw three of them. So the references held at the tip (the M0-r check:
Windows 10 of 10, Linux 9 of 10 and shop's known window), and the Mac
matches the game's state on nine routes. Open: whelpBoss's three ticks and
what still differs on `0x65D000`, by dumps at 100 and 612..615 on both
sides. The Windows and Linux runs were headless or `--no-front`, on the
desktop's own copy of `orig6`'s install (`D:\bof3x-runs\macos\m2\win`).

**Narrow parameters through wide pointers (the desktop, 2026-12-17).**
whelpBoss's `0x802000` at 613: the Mac's log at frame 612 has
`Party_PlaceForBattle` -> `Sprite_EnsureAnimation` -> `Sprite_SetAnimation`
(argument 8400131). `field_6.cpp`'s `EnsureAnimation` called
`Sprite_EnsureAnimation` through `unsigned char (*)(std::uint32_t)` with
`(Low32(s) & 0xFFFFFF00) | s[8]`, 0x802C03 - the whole dword the original
pushes. The definition (`sprite.cpp`) takes an `unsigned char` and compares
it with the sprite's `+0x4B`, 3. Apple's arm64 has the caller zero- or
sign-extend a char or short argument to 32 bits, and the callee trusts that
and does not mask; so on the Mac 0x802C03 was not 3 and the animation
started again. The Windows and Linux x86-64 runs matched the reference
there. The class: one of our functions with a byte or word parameter called
through a pointer type whose parameter is a dword - a callee table's field,
a `Fn<>` or `reinterpret_cast` of `Code(addr)` or of the function, an
`SH_AT`. `tools/callee_width_check.py BUILD` lists them from
`symbols.gen.h`'s signatures and `bind.gen.h`'s addresses: 39 sites before
the fix and 13 after, those left on purpose (below). The callees:
`Sprite_EnsureAnimation`, `Sprite_SetAnimation`, `Sprite_SetAnimationBank`,
`Sprite_ScriptStart`, `Sprite_SetTint`, `Sprite_PointInReach`,
`Sound_PlayEffect`, `Sound_PlayById`, `AreaMap_ByteAt`, `MoveCmd_TestFB` and
`Area192_TalkMessage`. The fix types each pointer as the definition is and
passes the low byte or word at the call (the originals read no more), and
the fuzz stand-ins for those fields take the same types. Left:
`Port_DroppedCall` (an empty function), the i386-only shadow self-tests that
call ours through the game's dword signature on purpose (`prim.cpp`,
`map_view.cpp`, `sprite_find.cpp`, `sprite_anim.cpp`), and the casts of
Capcom's clones there. The script's `--results` also lists byte or word
results read through a wider type (116 rows; the callers read there take
`al` or mask, as the callee headers say, but the rows are not checked one by
one); they are not changed. Windows objects against the tip: i686 1,164
compared, code differs in 22 (ten fuzz objects, `field_blocked.cpp`'s
stand-ins, and the callers that now narrow the argument); x86_64 887
compared, code differs in 13. The hosted i686 self-test with
`BOF3X_SHADOW='*'` exits 0 (about 25 minutes), every touched group's
fuzz at 0 MISMATCHES (field_hidden, field_event, field_blocked,
battle_items, battle_misc, battle_odds, battle_actor_copies, battle_windows,
map_field_objects, menu_windows; the event_ops fuzz is called from nowhere);
the exe host's self-test exits 0 on i686 and x86_64. The ten routes at
c8377a60 against win64-narrow: Windows x86-64 10/10 identical; Linux x86-64
(WSL) 9 identical and shop's DIV-0201 jingle window from tick 2713, as at
fa9aa865. The Mac's pass f at 996de6c5 (the ini-less home) against
win64-narrow: whelpBoss now differs only in the three platform pages
(0x66B000, 0x7C9000, 0x7DE000) that every route shows on the Mac; the
0x802000 and 0x903000 differences at 613..615 are gone. Shop adds its
jingle window (0x66C000 and others from tick 2714); the other eight routes
show only the three platform pages.

### Wave M2's tail (2026-12-18)

On the branch `macos/m2-tail` from `main` `dd6221f4` (the PR #395 merge), on
the Windows desktop, with the Mac's, the laptop's and the Pi's sessions
sending their results.

**The route shots of three machines.** The four routes that take shots
(cutsceneAndNue 5, dragonTransform 1, field_menu 7, menu_screens 5): the
Mac's pass f at `996de6c5` (windowed, the ini-less home), the Linux laptop's
and the Pi's at `c7abafe2` (headless; the laptop D3D11 through DXVK on RADV,
the Pi SDL GPU on llvmpipe); all `BOF3X_OPT=none BOF3X_LAYERING=0
BOF3X_SCALE=2`. The files are under `D:\bof3x-runs\macos\m2\shots\` (game
pictures: not in the repository). The laptop's and the Pi's are 640 x 480 and
agree within rounding: 15 to 33 % of the pixels differ, by 1 to 7 levels at
most (22 on one pixel of `sunset_tint`). The Mac's are 1280 x 960, a real
twice-size picture (not a 2x copy of one at 640 x 480: the wood's grain and
the letters have twice the detail). Taken down to 640 x 480 (a box filter),
29 to 89 % of the pixels differ from the Pi's, by up to 110 levels, and a map
of the pixels that differ by more than 16 levels outlines only the edges of
the letters, the frames and the sprites. Read by eye on `menu_top0` and on the
two with the most such pixels (`equip_window`, `ability`): the same frame,
words, figures (LV 38, HP 332/332, AP 125/125, TIME 42:39, 52216 z) and
places. So the Mac's shots match the other two in what they show; a byte or
level comparison needs the two sides at one size, which these runs were not
(why the headless laptop and Pi gave 640 x 480 under `BOF3X_SCALE=2` was not
read).

**The narrowing result rows.** `callee_width_check.py --results` listed 116
rows of a result read through a pointer of another width, not checked one by
one. Compiled for each target with clang (a two-line probe, 2026-12-18):
Apple's arm64 callee zero-extends an `unsigned char` result (`and w0, w8,
#0xff`) and its caller trusts that (`cmp w0, #3`, no mask), where the Linux
aarch64 caller masks (`and w8, w0, #0xff`) and the x86 callers compare the
low byte (`cmpb $3, %al`). So the rows are of two kinds:
- **Widening** (a byte or word definition read through a dword pointer; 107
  rows): on the Mac our callee extends, so the reader sees the definition's
  value. Elsewhere the upper bits are the compiler's, as before; the routes
  match there. Not changed.
- **Narrowing** (a dword definition read through a byte or word pointer; 17
  rows): the Mac's reader trusts upper bits that our callee never cleared.
  Each definition was read: `Item_UseFlags` returns `(id * 13) & ~0xFF | flags`
  for armor and `(id * 11) & ~0xFF | flags` for items (the original's eax,
  kept), so for an item with an id of 24 or more a Mac reader's flag tests
  went wrong; `Fixed_HighRoundUp` returns `sign`'s high half above the result;
  `Party_DropIn` `(table & ~0xFF) | 1`; `Window_Alloc` `slot | 0xFF`;
  `Camera_TurnToDegrees` the yaw's dword. Nine sites: the four callee fields
  (`battle_menu_states.item_flags`, `mode_flow.place_party`,
  `battle_sprites.item_class`, `battle_sprites.window_open`) and the five
  direct calls are now typed as the definitions are, and a reader that keeps
  the narrow value takes the low byte or word itself, as the original read al
  or ax; the two fuzz stand-ins of those fields return a dword. The other
  eight sites stay, as `KNOWN_RESULTS` in the script says why: their values
  always fit (`CharId_ToRosterIndex`, `AreaMap_CornerHeight`,
  `CommuName_NthSlot`, five calls of `Field_CellTriggerAt`) or the row is the
  script's misreading (`field_7.cpp`'s call of the scenario's own hook).
  `callee_width_check.py --check` now fails on a narrowing row not in
  `KNOWN_RESULTS`, as on an argument row; the tree passes (15 argument rows
  and 9 narrowing rows, all known).
- **Windows unchanged:** both widths build with no warning; of the 2,116 i686
  and 1,576 x86_64 objects only the changed files' differ, and
  `codegen_same.py` on those (8 and 5) finds the same code in all but
  `battle_item_cmd.cpp`, where the optimizer now drops a `movzbl %al, %eax`
  that only `testb` on al followed (i686), and on x86_64 turns a `testb
  $0x20; cmove` into `cmpb $0x20; cmovb` after tests that have cleared bits 6
  and 7, and drops one repeated compare - the same reads of al. No route was
  run for it; the Mac's routes at the tip are M3-p's.

**`launcher_host`'s Mac arms.** `config_tests` on the Mac at `996de6c5`:
5,973 checks, 63 failures (the Mac's session, 2026-12-18; the FAIL lines
read here): 49 of the API, 1 of the language played, 13 of RetroAchievements.
- **The API (49):** the suite held Windows' default. Its Mac arms now hold
  config.h's: no `api=` line, or a word that is not an API, reads as Metal; a
  refused API plays as Metal with the reason and sends `sdlgpu metal`; a
  `metal` row; and `TestApiDefault` has a Mac form (Metal the default, no API
  asked for it, every `api=` sending Metal, the reason for any but Metal).
  `g_api_asked` had three slots and `kMetal` is the fourth: a write past it
  on the Mac, now four.
- **The language and RetroAchievements (14): the suite's, not the
  launcher's.** `ConfigRetroHash` gave the Mac's real hash in every case; the
  Mac's session found it in `~/Library/Application Support/bof3x/cache` (an
  early setup into the default home, 2026-12-17). The same binary with
  `HOME` moved to an empty folder: 49 failures, the 14 gone; with
  `BOF3X_HOME` set to it instead: all 63 (the suite's `TestHomeDefaults`
  unsets `BOF3X_HOME`). The way in: the suite let the home go back to the
  default, and on a Mac that is the player's own; an earlier check's
  `ConfigApplyEnvironment` then reads that home's cache and exports it as
  `BOF3X_CACHE` for the game (DIV-0089), which outranks the `BOF3X_HOME` the
  RetroAchievements block sets. On Windows and Linux the default home is the
  program's folder, with no cache. Measured on Linux: a cache with that hash
  planted beside the unchanged suite's binary gives 17 failures (the same 13
  RetroAchievements lines word for word, and four of the PC install's
  checks); beside the changed one, none. The suite now starts with a home of
  its own, an empty folder, where it let the home go back to the default, and
  from none of the launcher's variables (every `BOF3X_`, `RL_` and
  `RECOMPLAUNCHER_` one, each named on stdout when cleared).
- Windows: 5,975 checks, 0 failures. Linux (the WSL, clang 21) with
  `BOF3X_CACHE`, `BOF3X_LANG` and `RL_SESSION` set: 5,973 checks, 0 failures,
  the three cleared. **Not run on the Mac yet.**

**The WSLg frame-1 stop (D444's "not explained").** A worker agent in the
WSL, at `main` `dd6221f4` with the Wayland SDL of `~/bazzite-sbx/work/fresh`
and D444's title recipe (F8 at 300 and 390): 9 of 27 Wayland runs stopped at
recipe frame 1. Not a block in SDL but wave M2's own class on Linux: the
window got no keyboard focus, `App_Active` stayed 0, and the loop spun on
the latch and the pump at one full core; `App_Active` set by hand ran three
stopped runs to their end (the evidence is D444's "Explained 2026-12-18").
The trigger, by timing only: the window mapped while the owner worked in
another Windows program. The fix: the macOS check, `WinGame_StartUnfocused`, runs on Linux too (not
Android); DIV-0033 amended. Three forms, each run:
- `e01c1a4d`, the check in `Create`'s pump as on the Mac: 0 stops in 22
  Wayland runs, but the unfocused line in all 22 - a Wayland window has no
  focus until it shows a picture, so it fired before the movie every time.
- `e1aa81a1`, the check from the loop's message steps alone, on every
  system: 0 stops and no line in 20 Wayland runs (each had the focus). On the
  Mac, `field_menu` and `whelpBoss` then differed from pass f on page
  `0x6BC000` at tick 0 alone: `App_Active` (`0x6BC63B`) was set one step
  later than pass f's, where Windows sets it inside `Create`.
- `3df266f5`, as committed: `Create`'s pump skips the check under SDL's
  `wayland` driver alone. The Mac's `field_menu` is identical to pass f on
  all 1,409 ticks, the line back before "entering the loop". In the WSL, 10
  Wayland runs: 0 stops; the line in 5, each at the loop's first step, in
  each after the owner clicked another program during the movie (the
  foreground log) - **the unfocused branch run on Linux**, in runs that would
  have waited before the fix. 3 X11 runs, the first of any form: 0 stops; the
  line in one from `Create`'s pump, its window brought to the front about 1 s
  later (X11's focus comes after the map: the window starts unfocused and the
  focus that follows sets it in front, as on the Mac).
`field_menu` headless (the offscreen driver, `orig6`'s game) at all three:
identical to `win64-narrow` on all 1,409 ticks, no unfocused line. The agent's files are in the WSL under
`~/bof3x-runs/wslg-hang/` (its `fg.log` holds the owner's window titles:
not to be copied anywhere). Not measured: X11 runs of this build; whether a
click on a stopped window frees it; which WSLg surface held the foreground in
one run.

### Wave M3, the proof, the package and the beta

| Unit | What |
|---|---|
| **M3-p** the proofs | 1, 3 and 4 on the owner's Mac |
| **M3-k** the package | Seam 18: `bof3x.app` (call 2), the icon made on the player's machine from the player's own data, as `tools/make_icon.py` makes the Windows one (no game art in the repository; whether that tool can write a Mac icon is not read), the ad hoc signature, `make_release.py --macos`, the `release.yml` job |
| **M3-i** the install | Seam 17 by call 7: a Python with Pillow and capstone inside the app; the launcher finds the player's `ffmpeg` in the places it is installed to, and says so when it is missing |
| **M3-ci** the CI job | Proof 6's `build.yml` job |
| **M3-d** the player's page | In Simplified Technical English: what to download, how to open an app that is not notarised, what to install first |
| **M3-o** the owner's play | Proof 7, and its rows in [`owner-review.md`](owner-review.md) |

### Wave M3 as run (2026-12-20, in part)

The owner asked for one more beta before 1.0 with the Mac in it, for players'
reports on the install and on RecompLauncher there. M3-k, M3-i, M3-ci and
M3-d ran on the Windows desktop and GitHub's `macos-15` runner, on the branch
`release/v0.6.0-beta.6`. **M3-p and M3-o have not run.**

- **M3-k, the package.** `make_release.py --macos` (`tools/release_macos.py`)
  writes `bof3x-<tag>-macos-arm64.zip`: `bof3x.app`, `recomplauncher.json`
  and the license texts. It is signed ad hoc from the inside out, and not
  notarized. The app holds no icon: no unit of this wave makes one on a Mac.
  `strip_symbols.py --macos` keeps each program's `.dSYM` in a second zip.
- **M3-i, the install.** The app holds python-build-standalone's CPython
  3.13.16 (release 20261020, pinned by SHA-256) with Pillow 12.0.0, capstone
  5.0.9 and zstandard 0.24.0. Nothing writes to the app: Python's cache goes
  to the home by `PYTHONPYCACHEPREFIX`. The Mac's `recomplauncher.json` is
  made from the shared one, with the folders the port writes under `{data}`.
- **M3-ci, the jobs.** `build.yml` and `release.yml` each have a `macos` job:
  build, strip, lay out and sign, then `.github/scripts/macos-build.sh try`
  on the finished zip.
- **M3-d, the player's page.** The README's macOS section and the notes of
  `v0.6.0-beta.6`.

**Measured on the runner**, run 50717972808 at `622ed824`: the build took
6 min 12 s with an empty ccache; stripping took the game from 16.8 to
14.8 MB and the launcher from 5.9 to 5.2 MB; the zip is 845 files and 27.0 MB
with 33 signed binaries, and its game-data scan is clean. Extracted with
`ditto` to a folder with a space and an apostrophe in its name, the app is
"valid on disk" and "satisfies its Designated Requirement"; its Python loads
the three packages and `importer.py check` gives 0 errors; the launcher's
`--prepare` ended 25 with no copy and 20 with a wrong one. The job then
failed in the script, not in the app: perl's `exec @ARGV` with one argument
gives it to a shell, and the apostrophe broke it. The script now names the
program (`exec { $ARGV[0] } @ARGV`).

**Not verified:** the app with game data; the app on a real Mac or through
Gatekeeper; a setup from a disc; the app under RecompLauncher, whose own
document says its `{data}` folder has not been tried on a Mac. **Since
2026-12-22** (the owner, on a Mac): the install from RecompLauncher works, and
a cloud save was downloaded and loaded there.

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
| 9, when; 10, launch | **Not launched** on 2026-12-16: the answers were written down and wave M1 waited for the owner's word. **Wave M1 was launched at the owner's word on 2026-12-17** (section 3, "Wave M1 as run"). The build is still 1.0's |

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
- **The "from memory" lines after wave M1** are listed in "Wave M1 as run".
  Of the earlier list, the runner has since measured `pipe2`'s absence
  (Darwin's `process.cpp` and `crash_posix.cpp` compile and run without it),
  Darwin's other context names (`__ss.__x`, `__fp`, `__lr`, `__sp`, `__cpsr`,
  `__es.__far`, `__es.__esr`, read in `crash_context_probe`), and that the
  linker signs a program ad hoc by itself (`codesign -dv`:
  `adhoc,linker-signed`). `renameat2`, `sem_timedwait` and
  `syscall(SYS_gettid)` are no longer called on a Mac.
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
