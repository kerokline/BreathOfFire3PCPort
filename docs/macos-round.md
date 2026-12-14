# The native macOS build, on Metal: the round outline

**Status:** DRAFT (2026-12-13; staged at the owner's word, **nothing built,
nothing launched**). IDEAS I73. Every line that names the source was read at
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

- **No file of `src/` has been compiled for macOS.** I73's first probe, the
  compile list, was never run. `src/`, `cmake/` and `CMakeLists.txt` hold no
  `__APPLE__` test (grep, 2026-12-13); only the two platform probes do.
- **No Metal shader exists.** `kShaderRows` is 2, SPIR-V and DXBC
  (`src/render/render_sdlgpu.cpp:596`). Stage S5a's 5D (the MSL row) and 5E
  (the GPU probe with no game in it) are not built: there is no
  `shaders_msl.h`, no `tools/platform_probe/gpu_probe.cpp`, and no tool in the
  repository names `spirv-cross`.
- **The game has not run on 16 KB pages.** Apple silicon uses 16 KB pages.
  The Pi and the Switch use 4 KB. The probes passed on 16 KB; the 16 KB
  emulator image was not run with the game
  ([`android-round.md`](android-round.md) 15.4).
- **Nothing of ours has run on a Mac with a screen.** The runners are virtual.
- **No preset, no toolchain file, no release job, no player's page.**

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
| 8 | **The signal context** | `cpu_context.h:44`, `:57`, `:72` and `crash_posix.cpp:159`..`178`, `:344`..`387` read Linux's `mcontext_t` (`c.pc`, `c.sp`, `greg_t`) | Darwin's context has other names and is reached through a pointer (from memory). **An unmapped word raises `SIGBUS` there, not `SIGSEGV`**: all nine of the window probe's words did ([`platform-probes.md`](platform-probes.md) 6). Every handler that waits for one signal is read: the crash catcher, `text.cpp`'s fault, the stack watch, the task guard |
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

### Wave M1, the seams (files mostly disjoint)

| Unit | Seams | Notes |
|---|---|---|
| **M1-o** the OS layer | 3, 4, 5, 6, 13, 14 | `src/os/posix` takes Darwin arms or a `src/os/darwin` folder beside it (the unit decides by how much differs, and says so). `os_census.py --check` holds the seam |
| **M1-c** the context | 8 | `cpu_context.h`, `crash_posix.cpp`, and every handler M0-c listed |
| **M1-a** the assembler | 9, 10, 11 | The spelling macros; `x18`; the stack switch body. **The x86 and aarch64 Linux objects must not move** but by a line number |
| **M1-h** the host | 2, 7, 12, 15 | `exe_host_posix.cpp`'s start on the road M0-s measured; the load address by call 6; the home by call 3 |
| **M1-r** the renderer | 16 | The MSL row in the game, Metal chosen by name, the density. The launcher's 2D renderer and its "Graphics API" box (one entry on a Mac) |

Proof for each: the Mac list's `--check` loses that unit's rows, and proof 5.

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
| **M3-k** the package | Seam 18: the bundle or folder, the icon made on the player's machine from the player's own data, as `tools/make_icon.py` makes the Windows one (no game art in the repository; whether that tool can write a Mac icon is not read), the ad hoc signature, `make_release.py --macos`, the `release.yml` job |
| **M3-i** the install | Seam 17 by call 7 |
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
builds only"). The others are open. A recommendation follows each.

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

- **Every "from memory" line**: Darwin's signal context names and its
  pointer; that `ucontext`'s three calls are deprecated and whether they
  still work on ARM64; that Mach-O has no `.preinit_array` and what order
  dyld runs initialisers in; the spawn flag that turns the slide off; Apple's
  ARM64 calling rule (`x18`, packed stack arguments, variadics); which of
  seam 13's names Darwin lacks; the default file system's case rule; where a
  downloaded app runs from; that a new Mac has no Python 3.11; the `PATH` of
  a program started from the Finder; that an ARM64 binary must carry at least
  an ad hoc signature. Wave M0 measures or reads each before M1 relies on it.
- **macOS 26**, a hardened runtime, and a real Mac: all three are still as
  [`platform-probes.md`](platform-probes.md) 5 left them.
- **Metal:** that `spirv-cross` keeps `invariant` and the `fma`s, SDL's
  binding order for MSL, Metal's default math mode
  ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 7). Which 2D renderer
  SDL gives the launcher on a Mac.
- **The seam table is a grep and a reading, not a compile.** The Linux and
  Android rounds both found rows the table did not have. M0-l is the check.
- **Whether the detour's read-write path is the only write the based host
  makes to a mapped page with code in it.** Read for ARM64 Linux (1.1); a
  run with a watch on `mprotect` was never made
  ([`arm64-linux-round.md`](arm64-linux-round.md) 7).
- **That the hosted self-tests need game data.** If a part of them does not,
  a runner can run it; not read.
- **`HANDOFF.md` and `STATUS.md` were read in part** (HANDOFF's head and
  items 1 to 6; STATUS by search). A macOS line elsewhere in either may add
  to this.
- The sizes of the waves.
