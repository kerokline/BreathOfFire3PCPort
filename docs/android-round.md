# The Android build: the round outline

**Status:** DRAFT (2026-12-07; staged at the owner's word, not launched).
IDEAS I75 steps 4 and 5, for handhelds with physical controls. Every file
and line below was read at `main` `c2f0ba87` (the PR #331 merge) by a
read-only pass of that day unless it names another source. Nothing here has
been built or run. The sizes of the waves are a plan, not a measurement.
What rests on memory of Android or of SDL and not on a file is marked
**from memory**, and section 7 lists it again.

**What the round is for:** an APK that a person sideloads on an Android
handheld with physical controls, which runs the game from an install the
player made, and gives the 64-bit builds' state hash on the ten routes. The
first device is the owner's first-model Switch on LineageOS (IDEAS I75's
device note, 2026-12-06: `nx_tab` variant 1, Android 15 by the owner's
reading of LineageOS's page; the version was not read off the device).

**The owner's word (2026-12-07):** "lets do a doc cleanup, and then stage
the android round. With the switch running as a test bed, we're in a better
position to do that as a beta build now". Read here as: Android for
handhelds goes out in a beta. Before that day it was a 1.0 item after macOS
([`wide-image-stage-d.md`](wide-image-stage-d.md) section 7). **Calls 1 and 2 of section 6 are answered (the owner, later the same day):**
"Yeah, let's do android before mac, in the beta". Android comes before macOS, and it is in the next beta.

**Calls that already stand:**

| Call | Source |
|---|---|
| Handhelds with physical controls first; no touch layer; the engine as a `.so` in SDL's Android project; a sideloaded APK; phone apps (touch) after 1.0 | [`wide-image-stage-d.md`](wide-image-stage-d.md) section 7 (2026-12-04) |
| The based image for Android, not the narrow image with thunks | [`wide-image-round.md`](wide-image-round.md) section 6, call 3 (2026-11-30) |
| The SDL GPU backend is the renderer; a device SDL's Vulkan driver refuses is a stop by name, and there is no OpenGL ES backend | [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) section 6, call 11; [`arm64-linux-round.md`](arm64-linux-round.md) section 6, call 2 |
| Rule 1: the APK holds the engine and no game data | `CLAUDE.md`; [`LICENSING.md`](LICENSING.md) 3 |

## 1. Where the tree stands for Android

### 1.1 What already holds

| Piece | State | Source |
|---|---|---|
| The processor | The tree builds and runs as an aarch64 Linux ELF; the ten routes equal the x86-64 Linux references on the Pi; takes load across processors both ways | [`arm64-linux-round.md`](arm64-linux-round.md) 3 (PR #331) |
| The image | Every 64-bit build is the based image: PIE, every word of the game a place in a 4 GB window found at run time | [`wide-image-stage-d.md`](wide-image-stage-d.md) 9 |
| The renderer | The SDL GPU backend draws the game on Vulkan (the Pi's V3DV, 30 frames a second) and asks for no `depthClamp` since A3-d | [`arm64-linux-round.md`](arm64-linux-round.md) 3 |
| The window, pad and sound | SDL3 `release-3.4.16` by FetchContent (`CMakeLists.txt:248`): the gamepad API (`src/input/pad_sdl.cpp`), the sound (`src/audio/sound_sdl.cpp`) | the files |
| Music and movies | Decoded in the tree: minimp3 (`third_party/minimp3`, `src/audio/mp3.cpp`); `src/video/avi_reader.cpp`, `cinepak.cpp`, `movie.cpp`, `src/media/str_movie.cpp`. No system library and no `ffmpeg` at run time | the files |
| The page size | No `0x1000` constant is left in `src/os/posix`: `sysconf(_SC_PAGESIZE)` at `memory.cpp:36`, `module.cpp:60`, `own_stack.cpp:72`; the window room commits in 64 KB grains (`window_room.cpp:34`). The `module.cpp:38` notes in [`arm64-linux-round.md`](arm64-linux-round.md) 1.3 and IDEAS I75 are older than that fix (`d9a7c0eb`) | the files |
| An app's address space | In the x86-64 emulator (API 35, 4 KB and 16 KB pages) the low-memory and window probes pass inside an app's process | [`platform-probes.md`](platform-probes.md) 4 |
| SDL's own Android project | The fetched SDL holds `android-project/`, a Gradle project (compileSdk 35, targetSdk 35, minSdk 21, `abiFilters 'arm64-v8a'`). `SDLActivity.getLibraries()` loads `SDL3` and `main`; `nativeRunMain` finds `SDL_main` by name and calls `SDL_RunApp` (`src/core/android/SDL_android.c:827`..`903`) | `build/_deps/sdl3-src` at `release-3.4.16` |
| A probe APK | `tools/platform_probe/android_build.sh` builds one with the NDK's `clang++`, `javac`, `d8`, `aapt2`, `zipalign` and `apksigner`, no Gradle; ABIs `x86_64` and `arm64-v8a`, API 26 the least, linked with `max-page-size=16384`. Its `ProbeActivity` is a plain `Activity` with no SDL | the script; `tools/platform_probe/android/` |

### 1.2 What no machine has done

- **Nothing of the game has run on ARM64 Android or on the Switch.** The
  probes have (2026-12-07, [`platform-probes.md`](platform-probes.md) 4.1):
  the low-memory and window probes pass on the Switch, from the shell and
  inside an app's process. The device is Android 15 (API 35), 4 KB pages,
  kernel 4.9.141, 4 GB of memory, 1280x720; the system declares Vulkan 1.1.
- **Nothing of the game has been compiled for Android**, on any processor.
  There is no Android preset, no NDK toolchain file and no `__ANDROID__`
  guard in `src` (grep: 0).
- The probe APK is built in CI and not kept: `probes.yml`'s android job
  uploads `answers/*.txt` alone (`:139`..`144`).
- This desktop had no Android SDK, NDK or `adb` when the round was staged.
  **Installed 2026-12-07 at the owner's word (call 8):** the SDK under
  `%LOCALAPPDATA%\Android\Sdk` with `platform-tools`, `platforms;android-35`,
  `build-tools;35.0.0`, `ndk;28.2.13676358` (the version SDL's project names),
  the emulator and both API 35 x86-64 images. The probe's APK builds there and
  its probes pass in the local emulator (4 KB pages; the 16 KB image was not
  run there).

### 1.3 The seams

Each row is a place where the Linux build does what an app cannot.

| # | Seam | Where | What Android needs |
|---|---|---|---|
| 1 | **A build with no Direct3D 11** | `bof3x` links DXVK's libraries (`cmake/linux_target.cmake:142`); `BOF3X_DXVK_BUILD=OFF` is a compile measure that leaves DXVK's names undefined (`cmake/dxvk_native.cmake:86`). No `BOF3X_D3D11` option exists (grep of `CMakeLists.txt`, `cmake`, `src`, `tools`: none) | The option [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 5A proposed and nobody built: SDL GPU as the one renderer, linked whole. DXVK has no Android target. The Pi runs this way in effect already, with DXVK linked and unused |
| 2 | **The game is a program** | `add_executable(bof3x)` (`cmake/linux_target.cmake:104`); `int main` at `src/hook/exe_host_posix.cpp:904`, with no `SDL_main.h` | A shared library with an `SDL_main` entry that SDL's activity loads |
| 3 | **The start before any initialiser** | A `.preinit_array` entry maps the window before any static initialiser runs (`exe_host_posix.cpp:232`) | Another road to the same order. **From memory:** a `.preinit_array` runs in the main program alone and not in a library loaded later. If so this is the round's largest structural item: either no static initialiser of ours may touch the window, or the window is mapped by a small library loaded first |
| 4 | **Two processes** | The launcher starts the game with `fork` and `execve` (`src/os/posix/process.cpp:115`, `:130`; `src/launcher/start.cpp:314`..`331`) and passes every setting as an environment variable; a game started alone starts the launcher (`exe_host_posix.cpp:752`..`775`); the importer is a third process (`src/launcher/ui/tool_run.cpp:283`) | One process. The settings reach the game without an environment. The harness needs the same road: a recipe, `BOF3X_STATEHASH` and the rest are environment variables today |
| 5 | **The load address** | `FixLoadAddress` sets `personality(ADDR_NO_RANDOMIZE)` and runs `/proc/self/exe` again (`process.cpp:233`, called at `exe_host_posix.cpp:916`; `BOF3X_ASLR=1` skips it) so that an EXACT quicksave finds its code where it was | An app cannot start itself again. So a quicksave on Android loads by name (the yield track's portable takes, [`yield-site-record.md`](yield-site-record.md)), which is call 7 |
| 6 | **The own stack** | `getcontext`, `makecontext` and `swapcontext` in `src/os/posix/own_stack.cpp:26`, `65`, `100`, `153` and `placed.cpp:14`; aarch64 uses glibc's (`own_stack.cpp:8`..`11`) | **From memory:** Android's C library has none of the three. A body without them: the aarch64 task switch's own instructions are the model (`src/game/task_switch_aarch64.h`) |
| 7 | **The low fence** | `addr_window.cpp:34` reserves [64 KB, 4 GB) so that a narrow word used as an address faults by name | In an app's process 429 MB below 4 GB is already held in 116 to 182 ranges ([`platform-probes.md`](platform-probes.md) 4). What the fence does when a range is taken, and what the based build still needs of it, is read before it is changed |
| 8 | **`/proc` and the paths** | `env.cpp:38` reads `/proc/self/exe`; `memory.cpp:111` and `placed.cpp:77` read `/proc/self/maps`; `running.cpp:48` scans `/proc/<id>`. The home is `BOF3X_HOME`, else the program's folder (`src/common/home.h:18`..`21`), with `game/`, `cache/`, `sources.toml` and `runtime/` in it; `bof3x.ini` and the log sit beside the launcher; the saves are relative to the game folder ([`save-files.md`](save-files.md)) | A home in the app's storage, in a place the player can copy an install into and read a log and saves out of. Which folder is call 3's |
| 9 | **The app's life** | No handling of an app going to the background or coming back: a grep of `src` for `ENTER_BACKGROUND`, `ENTER_FOREGROUND`, `LOW_MEMORY` and `TERMINATING` finds nothing. Touch events are flushed (`game_window.cpp:495`) | The game holds still while the app is paused; the swap chain is claimed again when the surface comes back ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) S5b's Android row). A change of behaviour here is a [`DIVERGENCE.md`](DIVERGENCE.md) entry |
| 10 | **The install** | `tools/importer.py` is Python and calls `ffmpeg` for the PSP's audio and a disc's logo movie. A disc-only install is about 400 MB of `game/` and 423 MB of `cache/` ([`install-sources.md`](install-sources.md)) | Call 3: an install made on a computer and copied over. No doc describes copying a finished install between machines, and the Pi made its own; whether a copied install is byte-equal to one made on the device is not measured |
| 11 | **The package** | Nothing | A Gradle project from SDL's `android-project`, an NDK toolchain, a signing key, a CI job that keeps the APK |

Not a seam: the pad. SDL's gamepad API is the same on Android; what the
Switch's attached controls report through it is read on the device (N0-p).

## 2. What "done" means

As on ARM64 Linux, Capcom's code cannot run beside ours here, so the proof
is against our own 64-bit builds.

1. **The state hash on the ten routes** on the Switch, equal to the Linux
   references tick for tick, with the same allowance the Pi's run has
   (`shop`'s jingle window; [`arm64-linux-round.md`](arm64-linux-round.md)
   3, proof 1).
2. **The takes load across:** a portable take of the x86-64 Linux build
   loads in the app and the run goes on with the same hash, and the
   reverse.
3. **The other builds do not move.** `tools/codegen_same.py` on i686 and
   the based x86-64 build against the round's base; the self-tests and
   `BOF3X_SHADOW='*'` at 0; the x86-64 and aarch64 Linux builds' routes
   untouched. A unit that adds an Android arm changes no other build's
   object but by a line number.
4. **The compile list for Android is a committed file with a `--check`**
   (`linux_tree.py --target`, as `analysis/linux_tree_aarch64.tsv` is), and
   a CI job builds the APK and keeps it.
5. **A person plays it:** the owner starts the game on the Switch from an
   install, with the attached controls, through a save, a battle, an area
   change and a movie, and the app survives a press of Home and a return.

A seam is **fully written or it stops with a `Fatal`** (hard rule 4). No
Android arm returns a placeholder so that the link passes.

## 3. The waves

### Wave N0, the preparation (no game code changes behaviour)

| Unit | What | Proof |
|---|---|---|
| **N0-p** the probe on the Switch | `probes.yml` keeps the probe's APK as an artefact. The owner installs it on the Switch: the low-memory and window probes inside an app's process on ARM64 Android, the device's page size and Android version read out. With it the SDL GPU probe of [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 5E in an SDL activity, which is also the first use of SDL's Android project: the Vulkan driver's features and formats, and what the attached controls report | the answers in this doc; they decide seam 7 and say whether the Tegra's driver takes the backend at all |
| **N0-d** no Direct3D 11 | The option of seam 1 on Linux x86-64 and aarch64: a build that links no DXVK | the ten routes on the laptop under it equal the references; the builds with it off do not move |
| **N0-b** the build | An Android preset and an NDK toolchain file; the Gradle project; a debug-signed APK of an empty `SDL_main` in CI. Where the SDK and NDK are installed is call 8 | the APK installs and starts in the emulator |
| **N0-l** the list | `linux_tree.py --target aarch64-linux-android<api> --codegen`: which files the NDK's compiler and Android's C library refuse, each with a reason, committed with a `--check` | the list; it turns the two "from memory" rows of 1.3 into measurements |
| **N0-s** the settings' road | The design of seam 4: how the launcher's settings, and the harness's recipe and state-hash switches, reach a game in the same process. One page in this doc, and the owner's word on call 4 | the page |

### Wave N1, the seams

| Unit | Rows of 1.3 | Notes |
|---|---|---|
| **N1-s** the start | 2, 3 | The game as a library with `SDL_main`; the window mapped before anything of ours reads it. The Linux programs keep `main` and `.preinit_array` |
| **N1-o** one process | 4, 5 | The game started from the launcher's code in the same process, by N0-s's design; no second start for the load address |
| **N1-u** the own stack | 6 | A body without `ucontext`, proved by `tools/probes/taskstack_probe.cpp`'s kind of probe on the device before the game uses it |
| **N1-f** the fence and `/proc` | 7, 8 | What N0-p's answers ask for; the home in the app's storage |
| **N1-a** the app's life | 9 | Pause, resume, the surface lost and given back. The ledger entry with it |

Each unit's gate: its files leave the Android list, the other builds do not
move (proof 3), and the unit that needs a device says what ran on one.

### Wave N2, the first APK and the first run

One unit, one step at a time, each a stop if it fails. In the x86-64
emulator first (I75 step 4), where a fault is cheap to read: the link; the
start to the log's first line; the image mapped and the start-up checks;
the self-test; the title. Then the same on the Switch with an install
copied in. What breaks here is not predictable from a compile list, so
this wave has no size.

### Wave N3, the proof and the beta

- The ten routes on the Switch (proof 1) and the takes across (proof 2).
- The pace and the picture on the Tegra; one frame of each route against
  the Linux build's, as the Pi's were.
- The owner's play (proof 5).
- The CI job's APK, signed for release (call 5), and the release routine's
  Android lines ([`releases/README.md`](releases/README.md)).
- The page a player reads: how to make an install on a computer and copy
  it over, in Simplified Technical English.
- The tester of discussion #291 (an AYN Odin 2 Portal), when there is an
  APK to give: the first answer about a Qualcomm driver.

## 4. Not this round's

- **Touch controls and phones.** After 1.0 (the standing call).
- **An import on the device.** It needs the importer without Python
  (IDEAS I40). The first form is an install made on a computer (call 3).
- **A store listing.** The APK is sideloaded.
- **An OpenGL ES backend** (the standing call).
- **macOS (I73).** It has no outline yet; call 1 says which goes first.
- **Winlator** (the Windows build under translation on the Switch, IDEAS
  I75's device note): a tier 1 check that needs no code of ours. It can be
  tried at any time and is not a gate.

## 5. Machines

- **The desktop** writes the seams against the x86 builds' proof and builds
  the APK, if call 8 puts the SDK and NDK there.
- **The Switch** is the device. How a build reaches it (`adb` over USB or
  the network, or a file copied to its card) is not tried.
- **The emulator** (x86-64, in CI and wherever the SDK is) runs wave N2's
  first half and the probes. It says nothing of ARM64 or of a real driver.
- **The Pi and the laptop** show that the Linux builds do not move.

## 6. For the owner

**Answered 2026-12-07:** calls 1 and 2, by the owner's "Yeah, let's do android before mac, in the beta":
Android before macOS, and Android in the next beta. Then, asked whether that beta also waits for the macOS build: "We can put iOS off till either another beta or 1.0"
(read here as the macOS build: no iOS build is planned in any doc, and the open question put to the owner was whether the beta waits for macOS). So **the next beta
does not wait for macOS**; the Mac build goes in a later beta or in 1.0. This
replaces the rule of 2026-12-04 (no beta until the macOS build lands,
[`wide-image-stage-d.md`](wide-image-stage-d.md) section 7, call 4). Calls 3
to 7 and 9 are open; call 8 is answered below.

1. **Android before macOS?** Your word of 2026-12-07 stages this round
   next; the recorded order had macOS first. *Recommended:* Android first.
   The device is in hand, the ARM64 work is fresh, and seams 1, 6 and 9
   (no Direct3D 11, the own stack, a surface that goes away) are ones a Mac
   build wants too.
2. **Which beta carries it?** The recorded rule is no beta until stage D,
   the x87 rewrite and the macOS build land. *Recommended:* cut the next
   beta when this round's proof passes, with the APK marked experimental,
   and let macOS follow in a later beta. That changes the recorded rule, so
   it needs your word.
3. **The install.** *Recommended:* made on a computer with the launcher,
   then the home folder copied to the device; the app reads it from its own
   folder under shared storage, where a file manager and `adb` both reach
   the log and the saves. No import on the device in this round.
4. **What the app shows first.** The launcher's pages (settings, sources,
   the save editor) were drawn for a mouse and keys; whether a pad can
   drive them is not measured. *Recommended:* the first APK starts straight
   into the game with its settings read from `bof3x.ini`; the launcher's
   settings page follows in wave N3 if a pad can drive it, and the Sources
   page stays on the computer.
5. **The package's name and its key.** *Recommended:* SDL's Gradle project
   (the standing call); test builds signed with a debug key; release builds
   with a key of yours kept as a GitHub secret, as the Windows signing
   identity is. An app id is needed and is yours to choose. A key cannot be
   changed later without every player uninstalling.
6. **The app paused.** *Recommended:* the game holds still, as it does on
   a desktop when the window loses the focus, and takes no quicksave by
   itself. A system that ends the paused app loses what was not saved; a
   quicksave on pause is a later choice with its own ledger entry.
7. **Quicksaves load by name on Android.** There is no fixed load address
   in an app. *Recommended:* accept it. The yield track exists for this;
   its frames that are not yet portable ([`HANDOFF.md`](HANDOFF.md) item 2)
   become a quicksave the app refuses there, said in a sentence.
8. **Where the APK is built.** *Answered 2026-12-07:* the owner asked for
   the tools on the desktop, on the C: drive, with an emulator; they are
   installed (section 1.2). The CI half is N0-b's. As asked: This desktop has no Android SDK or NDK.
   *Recommended:* install both and `adb` on the desktop (your machine, your
   word), and build in CI as well so that every merge keeps an APK.
9. **The least Android version.** SDL's project says API 21, the probe was
   built for API 26, the Switch runs Android 15 by your reading.
   *Recommended:* API 26, raised if N0-l finds a reason.

## 7. Not verified

- **From memory, to be measured by N0-l or read at the source:** that
  Android's C library has no `getcontext`, `makecontext` or `swapcontext`;
  that a `.preinit_array` does not run in a library loaded after start;
  that `personality(ADDR_NO_RANDOMIZE)` and a second start are closed to an
  app.
- The Switch's Android version and page size are read (section 1.2). Its
  Vulkan driver's features and formats, and what its controls report, are
  N0-p's second half (the SDL GPU probe in an SDL activity), not written yet.
- Whether the Tegra's Vulkan driver gives what the SDL GPU backend asks.
  IDEAS I75's device note calls the driver desktop-class, from memory.
- Whether the game's link needs `max-page-size=16384`, as the probe's has.
- Whether an install copied from an x86 computer equals one made on the
  device: the Pi's `cache/manifest.toml` was not compared with an x86
  install's ([`arm64-linux-round.md`](arm64-linux-round.md) 3).
- Where on Android 15 an app may read a folder the player copied in
  without a permission the store forbids; a sideloaded app has more room,
  and how much was not read.
- Which of SDL's 2D renderers the launcher's pages get on Android
  ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 7).
- The licences of what a Gradle build pulls in beside SDL's own project,
  against [`LICENSING.md`](LICENSING.md) 4.
- The sizes of the waves.
