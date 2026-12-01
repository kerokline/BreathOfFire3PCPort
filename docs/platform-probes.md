# The low-memory probes for macOS and Android

**Status:** MEASURED (2026-11-30, branch `probe/lowmem-macos-android`): the
second first-step probe of IDEAS I73 (macOS) and I75 (Android), run on GitHub's
hosted runners. No machine of the project's own ran any of it, no phone and no
real Mac's screen is in it, and no game code ran: the probe holds layout
constants only. What it does not answer is section 5. Section 6 (the same day, later, group WA3 of the
wide-image round): the window probe for the based image, run on Linux only so
far.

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

## 5. Not measured

- **A phone.** The emulator's process is laid out by the same runtime, but a
  device's own heap size, its vendor's libraries and its GPU driver decide what
  lies below 4 GB there. The app is the test: install
  `lowmem_probe.apk` on a phone and read the screen or the log.
- **ARM64 Android.** The library builds for `arm64-v8a` (it is in the APK) and
  has not run anywhere. The ARM64 stack switch and thunk have run on no machine:
  on macOS the ARM64 forms that reach them are refused the memory first.
- **ARM64 Linux (the Pi).** I75's other probe. The program builds from this
  source there: `clang++ -std=c++20 -O1 -no-pie lowmem_probe.cpp`.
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
