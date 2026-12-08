# The low-memory probes for macOS and Android

**Status:** MEASURED (2026-11-30, branch `probe/lowmem-macos-android`; the Pi's row in section 5, 2026-12-03): the
second first-step probe of IDEAS I73 (macOS) and I75 (Android), run on GitHub's
hosted runners. No machine of the project's own ran any of it, no phone and no
real Mac's screen is in it, and no game code ran: the probe holds layout
constants only. What it does not answer is section 5. Section 6 (the same day, later, group WA3 of the
wide-image round): the window probe for the based image, run on Linux, then
in CI on macOS, Linux and Android; its Windows form on the desktop on
2026-12-01 (6.1).

## 1. The question

The 64-bit builds keep the game's image narrow: its records hold 32-bit
pointers, so the image, the task stacks and the heap's arena must lie below
4 GB ([`x64-build-round.md`](x64-build-round.md) section 1). Windows and Linux
give that ([`linux-round.md`](linux-round.md), "Stage LA as run"). Whether
macOS and an Android app's process give it sorts both ideas' roads: where the
answer is no, the build waits for the wide image (IDEAS I53).

## 2. The probe

`tools/platform_probe/lowmem_probe.cpp` is `tools/linux_probe/lowmem_probe.cpp`'s
question with calls the three systems share, for x86-64 and ARM64. One source,
built as a program (macOS, Linux, Android's shell) and as a library that a
one-screen Android app loads (`tools/platform_probe/android/`), run there
before the window exists and three seconds after. It asks for:

- the image, `0x400000`..`0x98F000` and then at the moved base `0xA00000`, at
  that place and no other, every page written and read;
- low code in the image's stub range, written and then made read-and-execute:
  x86-64's `jmp rel32` as `bind.cpp` writes it, and a thunk that holds a full
  64-bit pointer (what a code word becomes when our code lies above 4 GB);
- a 1 MB task stack at `0x60000` and at `0x20000000`, and a switch of the stack
  pointer onto it through a 32-bit word;
- a 1 GB arena, reserved with no access, at `0x40000000`, `0x80000000` or
  `0xC0000000`;
- the list of free ranges below 4 GB.

"Counted" lines decide the exit status: the image at either base, one form of
low code, one stack, one arena.

Run it:

- macOS: `bash tools/platform_probe/mac_run.sh OUT` builds and runs six link
  forms for each processor the Mac can run.
- Android: `android_build.sh` (the SDK's and NDK's tools, no Gradle) and
  `android_run.sh` (a device on `adb`).
- CI: the `Probes` workflow, on a change under `tools/platform_probe/` or by
  hand. A failed case is an answer, so the jobs pass when the scripts ran.

The runs: Actions run 46446255818 (the first) and 46449706081 (after the
change in 3.1, with its rerun), both on 2026-11-30.

## 3. macOS

Runners: `macos-15` (15.8.2, "Apple M1 (Virtual)", 16 KB pages; x86-64 forms
under Rosetta, 4 KB pages) and `macos-15-intel` (15.7.9, a Core i7-8700B).
Apple clang 17.0.0.

| Link form | ARM64 | x86-64 under Rosetta | x86-64 on Intel |
|---|---|---|---|
| defaults (`__PAGEZERO` 4 GB, PIE) | starts; nothing below 4 GB maps | the same | the same |
| `-pagezero_size 0x100000000` | the same as the defaults | the same | the same |
| `-pagezero_size 0x80000000` | **killed at start** | arena at `0xC0000000` only | the same as Rosetta |
| `-pagezero_size 0x4000`, PIE | **killed at start** | stack and arena; the image only where it lies above the slide | stack and arena; image no |
| the same with `-image_base 0x10000000` | **killed at start** | as the row above (the linker drops `-image_base` under PIE) | the same |
| the same with `-no_pie` | **killed at start** (the linker drops `-no_pie` for ARM64) | **every counted line passes** | **every counted line passes** |

What the table says:

1. **A native ARM64 Mac cannot hold the narrow image.** Every ARM64 form with a
   `__PAGEZERO` smaller than 4 GB is killed before `main` (`Killed: 9`, status
   137); the 4 GB forms start and are refused every address below 4 GB
   (`mach_vm_allocate`: invalid address). The rule is in the kernel's source,
   read 2026-11-30 from `apple-oss-distributions/xnu`, `bsd/kern/mach_loader.c`,
   `load_machfile()`: under `#if __arm64__`, an image whose type is
   `CPU_TYPE_ARM64` with less than `0x100000000` of hard page zero is
   `LOAD_BADMACHO`; `enforce_hard_pagezero` is `TRUE` and nothing in the part
   of the file read changes it. The check has no x86-64 form. So I73's ARM64
   build waits for the wide image (I53), as I73 said it might.
2. **The x86-64 build can hold it, on Intel and under Rosetta, when it is not
   PIE.** With `-pagezero_size 0x4000 -no_pie`: both bases map, read and write;
   the `rel32` stub and the 64-bit thunk both run after write-then-RX and the
   range goes back to RW; both stack places take a switched stack pointer; the
   arena reserves at `0x40000000`. Rosetta runs code that the process wrote.
3. **Under PIE the low end is lost to the slide.** With PIE the kernel refuses
   every address below the page zero's size plus the image's slide: slides seen
   were `0x64D000`..`0xC487000`, and one run with a slide of `0x64D000` mapped
   the image at `0xA00000` and not at `0x400000`. So the link is not PIE, or
   the game is started with address randomisation off (the launcher starts it;
   `posix_spawn` has a flag for that - not tried).
4. The linker warns that `-no_pie` and a non-standard `-pagezero_size` are
   "deprecated when targeting" new systems. Both worked on macOS 15. Whether
   macOS 26 still honours them is not measured (5).

### 3.1 A fault of the method, found and fixed

The first run asked for each place with `mmap` and a hint. On macOS a hint
below the program's own end is moved up whatever is free there, so the PIE
forms missed ranges the system would have given. The probe now asks Mach
(`mach_vm_allocate`, `VM_FLAGS_FIXED`), which refuses a used range and takes a
free one. The table is from the second run. The ARM64 kills are the same in
both.

## 4. Android

The emulator on a Linux runner with KVM: Android 15 (API 35), x86-64, kernel
6.6.50, the `google_apis` image (4 KB pages) and the `google_apis_ps16k` image
(16 KB pages).

| Form | 4 KB pages | 16 KB pages |
|---|---|---|
| a program from the shell | every counted line passes; all 4 GB below 4 GB is free | the same |
| a library in the app's process, before the window | every counted line passes | the same |
| the same, three seconds after the window | every counted line passes | the same |

Inside the app's process, both images, both starts of the app:

- Below 4 GB the process already holds 429 MB in 116 to 182 ranges. Free:
  `0`..`0x14000000` (320 MB), `0x20000000`..about `0x40039000` (512 MB), about
  623 MB above `0x4986F000`, about 1,860 MB above `0x77410000`, 325 MB at the
  top. The window added three or four small ranges and moved none of these.
- **The image maps at `0x400000` and at `0xA00000`**, and the stack at
  `0x60000` and at `0x20000000`: all inside the first free range.
- **The arena does not fit at `0x40000000`**: the Java runtime's large-object
  space lies there (`[anon:dalvik-large object space allocation]`, about 180
  ranges inside the 1 GB). It fits at `0x80000000`. So on Android the arena's
  place is found at run time from what is free, not fixed.
- Our code lies above 4 GB (near `0x7440A78BB000`), so `rel32` does not reach
  it, as I75 expected. **The 64-bit thunk runs**: an app may write memory and
  then make it executable, and back.
- On the 16 KB image the probe's sizes round up and every place asked is a
  multiple of 16 KB; nothing differed but the range counts.

So on this evidence the narrow image could go to Android with thunks, and I75
does not wait for the full widening. The owner's call of the same day is the
based image for Android all the same ([`wide-image-round.md`](wide-image-round.md)
6), which does not depend on these ranges being free on a phone.

### 4.1 A device: the owner's Switch (2026-12-07)

The first run of anything of ours on ARM64 Android, and on a device and not
the emulator. The APK and the shell programs were built on the desktop
(`android_build.sh` at `android/round` `b07206c5`, NDK 28.2.13676358,
build-tools 35.0.0) and run over `adb` by `android_run.sh`.

The device, read off it: Android 15, API 35, `arm64-v8a`; LineageOS
`22.2-20261206-NIGHTLY-nx_tab` (`lineage_nx_tab-userdebug 15
BP1A.250505.005`); model `Switch`, board platform `tegra`; kernel `4.9.141`;
**4 KB pages**; 4,076,360 kB of memory; a 1280x720 screen. The system declares
`android.hardware.vulkan.level=1` and `android.hardware.vulkan.version=4198400`
(`0x401000`, Vulkan 1.1.0); its OpenGL ES driver names itself `NVIDIA Tegra,
OpenGL ES 3.2 NVIDIA 495.00`. Those two lines are what the system says of
itself. No Vulkan call of ours has been made on it.

| Form | Result |
|---|---|
| the low-memory probe, a program from the shell | every counted line passes; all 4 GB below 4 GB is free |
| the window probe, a program from the shell | every counted line passes; the window at `0x2600000000` |
| both, a library in the app's process, before the window and three seconds after, two starts | every counted line passes, all four times; the window at `0x2a00000000` |

Inside the app's process:

- Below 4 GB the process already holds **813 MB in 112 to 114 ranges** (the
  emulator: 429 MB in 116 to 182). Six free ranges of 16 MB or more are left,
  the largest 1,877 MB.
- The image maps at `0x400000` and at `0xA00000`, the stack at `0x60000` and
  at `0x20000000`, as in the emulator.
- The arena does not fit at `0x40000000` (110 ranges in the way, the Java
  runtime's `dalvik-free list large object space` and its JIT caches among
  them) and fits at `0x80000000`, as in the emulator.
- **The window probe passes whole**: 4 GB reserved above 4 GB on a 4 GB
  boundary, the image, the pool's links, the stack switch (`sp` = base + word,
  a call on it), the arena, the code tokens through the lookup, and all nine
  unmapped words fault with the signal naming the word. This is the first run
  of the ARM64 stack switch and thunk on Android.
- The window's hint was `0x200000000000` and it landed at `0x26..` and
  `0x2a..`, so this kernel gives less address space than the hint asks, as
  the Pi's did. The probe finds its place all the same.
- A call through the token lookup took 8.4 to 8.6 ns against 5.3 to 7.0 ns
  through a pointer (`-O1`, ten million calls each).

The answers' text is kept on the desktop at
`D:\bof3x-runs\android\switch-answers-1207`, not in the repository.

## 5. Not measured

- **A phone, and a device with 16 KB pages.** The Switch (4.1) is one device
  with one vendor's libraries; another device's heap size, libraries and GPU
  driver decide what lies below 4 GB there. The app is the test: install
  `lowmem_probe.apk` and read the screen or the log.
- **ARM64 Android: run 2026-12-07** on the owner's Switch (4.1): both probes
  pass, from the shell and inside an app's process.
- **ARM64 Linux (the Pi): run 2026-12-03**, in
  [`x87-arm64-probes.md`](x87-arm64-probes.md) 2: both probes pass, `-pie` and
  `-no-pie`, built with GCC 14. The Pi's kernel has a 39-bit address space, so
  the window landed at `0x7e00000000`, not at its 32 TB hint.
- **macOS 26 and later**, and a Mac that is not a virtual one. `macos-26` got no
  runner in 15 minutes and `macos-14` was cancelled at once.
- **A hardened or notarised build.** The probe is signed ad hoc by the linker.
  A notarised x86-64 game wants the hardened runtime, where write-then-execute
  memory needs an entitlement; whether the stub range runs under it is not
  tried.
- **How long Rosetta lasts.** Apple's own statements, not read here.
- The tree compiled for either system (the other first-step probe of both
  ideas), and everything else in I73 and I75.

## 6. The window probe (the based image)

`tools/platform_probe/window_probe.cpp` asks the based image's question
([`wide-image-round.md`](wide-image-round.md), road (B);
[`based-image-code-words.md`](based-image-code-words.md) 7): can the process
reserve one 4 GB window anywhere, and hold inside it, at `base + word`, the
ranges that the narrow build holds below 4 GB? The ranges are the image at
word `0x400000` (`.stub` left no access), `.pool`'s 24-bit links, the stack
at `0x60000` with the stack pointer set to `base + word`, and the arena at
`0x80000000`. Code words are called through a lookup and need no memory in
the window. Every unmapped word must fault. It needs no special link and
holds no game data.

**Linux, x86-64 (this laptop, 2026-11-30; PIE and `-no-pie`, three runs):
every counted line passes.** The window landed at the first hint,
`0x200000000000`, on a 4 GB boundary. Each of the 9 unmapped words faulted
with the signal naming that word, and the system's map inside the window
was the 9 ranges asked for.

**The `Probes` workflow, run 46565946601 (2026-12-01 UTC, branch
`wide-image/WA3` at `c5281f7f`): every form passes, `result: ok (0 counted
lines failed)` in each.**

| Where | Form | Window landed at | Answer |
|---|---|---|---|
| `macos-15`, Apple silicon | ARM64, the linker's defaults | `0x200000000000` | **ok**: the case the low-memory probe cannot hold (section 3) |
| `macos-15` | x86-64 under Rosetta | `0x200000000000` | ok |
| `macos-15-intel` | x86-64 | `0x200000000000` | ok |
| `ubuntu-24.04` | x86-64 | `0x200000000000` | ok |
| `ubuntu-24.04-arm` | ARM64 | `0x200000000000` | ok: the first ARM64 run of the stack switch and the code call |
| Android API 35, `google_apis` | x86-64, the shell; the app before and after the window (`window-early`, `window-late`) | `0x200000000000` | ok |
| Android API 35, `google_apis_ps16k` | the same, 16 KB pages | `0x200000000000` | ok |
| the desktop, Windows 11 (6.1; not the workflow) | x86-64, `window_probe_win.cpp`, the linker's defaults | `0x200000000000` | ok, 15 counted lines, four runs |

On ARM64 macOS (`window_arm64.txt`): 16 KB pages; all 9 unmapped words
faulted with `SIGBUS` naming the word; a call through the code-word lookup
took 2.96 ns against 2.67 ns through a pointer (10 million calls each, one
run on a shared runner: an indication, not a measurement of the game). On
16 KB pages the header's page holds `.stub`'s first `0x3000` bytes, so those
words of the trap read and do not fault; the probe says so and tests the
first whole page of `.stub` instead
([`based-image-code-words.md`](based-image-code-words.md) has it as an open
question for the design).

Not measured: a phone (the app ran in the emulator only), the Pi, macOS 26.

### 6.1 Windows (the desktop, 2026-12-01)

`tools/platform_probe/window_probe_win.cpp`, run by
`tools/platform_probe/win_run.sh`. It is its own file because the POSIX form
is signals, `mmap` and `mprotect` throughout. The layout constants, the
code-word lookup and the counted lines are `window_probe.cpp`'s, and it ends
with the same `result:` line. It adds what only Windows asks: three ways to
reserve the window, and the main thread on a stack inside the window with
the thread block's limits set ([`based-image-design.md`](based-image-design.md)
2.3). It is x86-64 only. The based image has no 32-bit meaning: on the
32-bit build a word is an address.

**The machine:** Windows 11, build 10.0.26300.9974 (26H2), AMD Ryzen 5
7600X. llvm-mingw clang 22.1.8, `-std=c++20 -O1 -static`, the linker's
defaults: linked at `0x140000000` with `DYNAMIC_BASE` and `HIGH_ENTROPY_VA`,
loaded at `0x7FF6...`/`0x7FF7...`. One build run three times, then a fresh
build run once: **every counted line passed in all four runs (15 counted
lines, `result: ok (0 counted lines failed)`)**. The answers were the same
each time. Only the addresses that ASLR chooses changed, and `apphelp.dll`
was loaded only on the first run of each new build. The same source built
with MSYS2's GCC 16.2.0 also passed every line, run once.

| Case | Answer |
|---|---|
| (a) `VirtualAlloc2`, `MEM_ADDRESS_REQUIREMENTS`, alignment 4 GB | **accepted.** Lowest address 32 TB: landed at exactly `0x200000000000`. Lowest 256 GB, 4 GB or none: landed on a boundary between `0x17500000000` and `0x27500000000` (about 1.5 to 2.5 TB), a different one each run, the same for the three hints within a run; all three are below that address, so the hint did not decide it |
| (b) 8 GB reserved, released, the aligned 4 GB inside reserved | landed at the same address as (a) without the 32 TB hint, at the first try, every run |
| (c) an 8 GB placeholder (`MEM_RESERVE_PLACEHOLDER`), split at both boundaries by `VirtualFree(MEM_RELEASE \| MEM_PRESERVE_PLACEHOLDER)`, the ends released, the middle replaced (`MEM_REPLACE_PLACEHOLDER`) | works, and at the same address as (b), with no moment where the room is free |
| what the 4 GB reservation costs | **0 bytes of commit charge** (`PrivateUsage` the same before and after). Committing 16 MB of the arena cost 16 MB and 36 KB |
| the image, the pool's 24-bit links, the arena, the code words | as on POSIX: all pass. A call through the lookup took 0.94 to 1.31 ns against 0.95 to 1.26 ns through a pointer |
| 9 unmapped words | **each raised an access violation whose record names exactly that word** (`ExceptionInformation[1] = base + word`, and read or write as asked), caught by a vectored exception handler (`AddVectoredExceptionHandler`, first). The handler moves `rip` past the access. No frame-based handler is involved |
| the stack: `rsp = base + word`, a call there | passes; the callee's local at word `0x15FEC7`. `movl %esp` there gives `0x0015FEA0`, the word, as the 4 GB boundary promises. `GetCurrentThreadStackLimits` there gives words `0x5C000..0x160000`: it reads `DeallocationStack` and `StackBase` |
| `TEB + 0x1478` | is `DeallocationStack` on this build: it equals `VirtualQuery(StackLimit).AllocationBase` for the main thread's own stack |
| (i) a C++ exception thrown 4 frames deep on the window stack, fields set | **caught** on the window stack (libc++ and libunwind; with GCC, libgcc's unwinder). First in a child process (exit code 0), then in the probe |
| (iii) an access violation 4 frames deep, fields set | **reaches the frame-based handler** of a frame on the window stack (`.seh_handler`, as `__try` registers one; llvm-mingw has no `__try`). The handler unwinds to its frame with `RtlUnwindEx`. Code `0xC0000005` at word `0x10000000`; the handler's frame at word `0x15FE80` |
| (ii) the control: the same two with the fields NOT set, each in a child | **refused**: the throw's child ends with `0x20474343`, its exception code, unhandled. The fault's child ends with `0xC0000005`. The system's dispatcher does not use a frame outside `StackLimit..StackBase` |
| (iv) a touch near the bottom, the stack committed whole | `alloca` down to word `0x60FF0`; the toolchain's `___chkstk_ms` touches every page on the way and does not read the thread block (disassembled) |
| (iv) a stack with a guard page, in a child | **with the fields set, the system grows it as a thread's stack**: 64 KB committed, a guard page under it, `StackLimit` at the committed bottom. `alloca` down to word `0x70000` left those pages committed and `StackLimit` moved down. **Without the fields** the child ends with `0x80000001`, `STATUS_GUARD_PAGE_VIOLATION` |
| below 4 GB in this process | **two pages, both the system's**: one private page at `0x7FFE0000` and one at `0x7FFEE000`. 8 KB, the same before and after the cases. No module lies below 4 GB. The exe, `ntdll`, `kernel32`, `kernelbase`, `ucrtbase`, `msvcrt`, `advapi32`, `sechost`, `rpcrt4` (and `apphelp` on a first run) all lie at `0x7FF6...` to `0x7FF8...`. `malloc` and the main stack lie above 4 GB |
| the system's map inside the window | the 4 committed ranges asked for (stack, header page, `.game` and `.pool`, the arena's 16 MB); the rest reserved, no access |

What this settles for the design: the window may be taken by (a) with the
32 TB hint where `VirtualAlloc2` exists (Windows 10 1803 and later by
Microsoft's documentation; only build 26300 was run here). (b) is the
fallback where it does not exist; (c) needs `VirtualAlloc2` too, so it is no
fallback for (a), only a race-free form of (b). The placed stack needs the
three fields, as designed. With them, both the C++ unwinder and structured
exception dispatch accept the frames, and a guard page grows the stack. The
low 4 GB of this process holds only two pages of the system's, so on this
machine "nothing of ours below 4 GB" is true. A missed widening that reads a
small word still faults here, unless it falls on one of those two pages.

Not verified on Windows: another Windows version (10, Server, or an older
build of 11); Windows on ARM; a process with a GPU driver, audio, DirectInput
or SDL loaded, which may place ranges below 4 GB; the game itself; an exe
linked `/CETCOMPAT` (the user shadow stack was off in this process) and how
`RtlUnwindEx` behaves under it; the 32-bit build under WOW64 (no meaning
here); stack overflow on the committed window stack (with no guard page
growth, the overflow faults on the closed guard, and whether the system can
still dispatch it there is not tried); and the `windows-latest` job in the
`Probes` workflow, added but not run (nothing pushed).

One run, the fresh build's first run of three (clang; the machine lines
`win_run.sh` writes are left out):

```
window_probe: Windows, x86-64, a program
Windows 10.0.26300.9974 (26H2)
processor                AMD Ryzen 5 7600X 6-Core Processor
page size                0x1000, allocation granularity 0x10000
this code 00007FF6D1D815D0, its stack 0000009F1E4FE940, malloc(1 MB) 000001B56E079040
the exe: linked at 0x140000000, loaded at 00007FF6D1D80000; DYNAMIC_BASE yes, HIGH_ENTROPY_VA yes, NX_COMPAT yes, GUARD_CF no
  the PE header's stack: reserve 0x100000, commit 0x1000
ASLR policy:  bottom-up 1, force-relocate 0, high-entropy 1; user shadow stack (CET): 0
  module 0x7ff6d1d80000  0x000a1000 bytes  (this program)
  module 0x7ff829cf0000  0x0026c000 bytes  ntdll.dll
  module 0x7ff8281d0000  0x000cb000 bytes  KERNEL32.DLL
  module 0x7ff827160000  0x00409000 bytes  KERNELBASE.dll
  module 0x7ff823cc0000  0x0009f000 bytes  apphelp.dll
  module 0x7ff827570000  0x0014c000 bytes  ucrtbase.dll
  module 0x7ff8292f0000  0x000bc000 bytes  ADVAPI32.dll
  module 0x7ff8296a0000  0x000a9000 bytes  msvcrt.dll
  module 0x7ff8293c0000  0x000a8000 bytes  sechost.dll
  module 0x7ff828420000  0x00118000 bytes  RPCRT4.dll
  no module below 4 GB                       ok   (info)  10 modules, 0 below 4 GB
the main thread's stack: StackBase 0000009F1E500000, StackLimit 0000009F1E4FC000, DeallocationStack (TEB + 0x1478) 0000009F1E400000
  TEB + 0x1478 is DeallocationStack          ok   (info)  VirtualQuery(StackLimit).AllocationBase 0000009F1E400000
-- below 4 GB in this process, at start (VirtualQuery)
  0x7ffe0000  0x000001000 bytes  private
  0x7ffee000  0x000001000 bytes  private
  2 reservations (2 VirtualQuery ranges), 0x2000 bytes reserved or committed, 0x2000 committed
-- the window: 4 GB, no access, on a 4 GB boundary
  VirtualAlloc2 found in kernelbase.dll
  (a) VirtualAlloc2, alignment 4 GB, lowest 0x200000000000: landed at 0x200000000000
  (a) VirtualAlloc2, alignment 4 GB, lowest 0x4000000000: landed at 0x1b600000000
  (a) VirtualAlloc2, alignment 4 GB, lowest 0x100000000: landed at 0x1b600000000
  (a) VirtualAlloc2, alignment 4 GB, lowest 0x0: landed at 0x1b600000000
  (a) MEM_ADDRESS_REQUIREMENTS, 4 GB aligned ok   (info)  a window above 4 GB on a boundary
  (b) 8 GB reserved, released, 4 GB reserved inside: landed at 0x1b600000000 (try 1)
  (b) reserve, release, reserve inside       ok   (info)  a window above 4 GB on a boundary
  (c) 8 GB placeholder split, the middle replaced: landed at 0x1b600000000
  (c) placeholder, split, replaced           ok   (info)  a window above 4 GB on a boundary, no race
  the cases run in (a)'s window (the first hint that gave one)
window reserved                              ok    base 0x200000000000 .. 0x200100000000
  above 4 GB                                 ok   (info)  nothing of the window lies below 4 GB
  on a 4 GB boundary                         ok   (info)  so address - base is the address's low 32 bits
  commit charge (PrivateUsage): 0xc8000 before the reservations, 0xc8000 with the window held: +0 bytes
-- the image at word 0x400000 (base + 0x400000 = 0000200000400000)
image: mapped, written and read              ok    words 0x400000..0x401000 and 0x5C4000..0x987000, every 4 KB
pool: 24-bit links walked through base       ok    64 packets from word 0x93F000, .pool 0x93F000..0x987000
-- the stack at words 0x60000..0x160000, committed whole; words 0x5C000..0x60000 under it the guard (no access)
  mapped, written and read                   ok   (info)  the whole 1 MB, every 4 KB
stack: sp = base + word, a call on it        ok    the callee's local at word 0x15FEC7
  movl %esp there is the word                ok   (info)  esp 0x0015FEA0: the task switch's 32-bit store holds the word
  GetCurrentThreadStackLimits there          ok   (info)  words 0x5C000..0x160000 (it reads DeallocationStack and StackBase)
placed stack: the thread block restored      ok    StackBase, StackLimit, DeallocationStack as before the switch
-- the placed stack and the system's unwinder (the thread block's three fields set for the time on it)
  (i) in a child: a C++ throw, fields set    ok   (info)  exit code 0x00000000, the case passed
placed stack: a C++ throw 4 frames deep caught ok    caught on the window stack; the throwing frame at word 0x15FD83
  (iii) in a child: a fault to a frame handler, fields set ok   (info)  exit code 0x00000000, the case passed
placed stack: a fault 4 frames deep reaches its handler ok    code 0xC0000005 at word 0x10000000, the handler's frame at word 0x15FE80, unwound to it by RtlUnwindEx
  (ii) control, NOT set: the throw refused   ok   (info)  the child's exit code 0x20474343, the C++ throw's code, unhandled
  (ii) control, NOT set: the fault refused   ok   (info)  the child's exit code 0xC0000005, STATUS_ACCESS_VIOLATION
placed stack: a touch near its bottom        ok    alloca down to word 0x60FF0, every page probed on the way (committed stack)
  (iv) in a child: a guard page grows the stack ok   (info)  exit code 0x00000000, the system committed down to word 0x70000 and moved StackLimit
  (iv) control, NOT set: the stack grows     no   (info)  exit code 0x80000001, STATUS_GUARD_PAGE_VIOLATION
-- the arena: 1 GB at word 0x80000000, 16 MB of it committed 1 MB at a time as it fills
arena: committed, written and read           ok    words 0x80000000..0x81000000 of 0x80000000..0xC0000000
  commit charge for the 16 MB: +16814080 bytes
-- code words: tokens with no memory behind them
  the word's low byte is the VA's            ok   (info)  0xD0 (Capcom's logic reads bytes of code words)
a code token called through the lookup       ok    word 0x7C4976D0 -> 00007FF6D1D815D0, returned 43
an own-page token called through the lookup  ok    word 0x7C5C4000 -> 00007FF6D1D815E0, returned 42
a data word is no code word                  ok    0x005DA000, a token + 1 and an own token + 4 look up as nothing
  the bucket table: 115456 buckets, 230912 bytes (16-bit row indices)
  a call through the lookup 0.94 ns, a call through a pointer 0.95 ns (10000000 calls each; -O as built)
-- words outside the mapped ranges: each must fault (a vectored exception handler catches it)
  read  word 0x00000000                      ok   (info)  the null word: access violation, the record names this word (read)
  read  word 0x0005FFFC                      ok   (info)  the stack's guard: access violation, the record names this word (read)
  read  word 0x00401000                      ok   (info)  .stub, the trap (its first whole page): access violation, the record names this word (read)
  write word 0x00497740                      ok   (info)  .stub, a write: access violation, the record names this word (write)
  read  word 0x10000000                      ok   (info)  0x10000000, the narrow ELF's place: access violation, the record names this word (read)
  read  word 0x7C4976D0                      ok   (info)  a code token read as data: access violation, the record names this word (read)
  write word 0x7C5C4000                      ok   (info)  an own-page token written as data: access violation, the record names this word (write)
  read  word 0x81000000                      ok   (info)  the arena past its commit: access violation, the record names this word (read)
  read  word 0xFFFFFFFC                      ok   (info)  the window's last word: access violation, the record names this word (read)
every unmapped word faults, and is caught    ok    9 cases, each naming its word
-- an address becomes a word: address - base
an address in the window narrows to its word ok    0x005DA123
  this code lies outside the window          ok   (info)  a word cannot hold it: code words are tokens
  malloc's block lies outside the window     ok   (info)  the game's heap is the arena
-- the system's map inside the window after the cases
  word 0x000060000..0x000160000  committed, protect 0x4
  word 0x000400000..0x000401000  committed, protect 0x4
  word 0x0005c4000..0x000987000  committed, protect 0x4
  word 0x080000000..0x081000000  committed, protect 0x4
  4 committed ranges inside the window; the rest of it reserved, no access
-- below 4 GB in this process, after the cases (VirtualQuery)
  0x7ffe0000  0x000001000 bytes  private
  0x7ffee000  0x000001000 bytes  private
  2 reservations (2 VirtualQuery ranges), 0x2000 bytes reserved or committed, 0x2000 committed
result: ok (0 counted lines failed)
```
