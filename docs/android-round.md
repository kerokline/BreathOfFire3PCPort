# The Android build: the round outline

**Status:** IN PROGRESS (2026-12-08, a truth pass at the round's tip `f50ad5cb`: branch `android/round`, PR #335, open
and not merged; `main` is `8850851a` (`git ls-remote origin`, `gh pr view 335`, 2026-12-08). Waves N0, N1 and N2 are
done (sections 9 to 11): the game links for Android and runs on the owner's Switch (LineageOS, Android 15, arm64) and in
the emulator. Wave N3: proof 1 has passed on the Switch on the terms the owner accepted (12), proof 2 has passed (13),
proofs 3 and 4 are shown in part (15.1). **Proof 5, the owner's play on the Switch, is not done, so the round is not
closed.** All of section 6's calls are answered. What the round still owes: section 15.)

IDEAS I75 steps 4 and 5, for handhelds with physical controls. Sections 1
to 8 are the outline as staged: every file and line in them was read at
`main` `c2f0ba87` (the PR #331 merge) by a read-only pass of that day unless
it names another source, and when they were written nothing had been built
or run. Sections 9 to 14 hold what ran. A row of sections 1 to 8 that a
later section measured or overtook carries a short note in place that
names that section. The sizes of the waves were a plan, not a measurement.
What rested on memory of Android or of SDL and not on a file is marked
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

- **Nothing of the game has run on ARM64 Android or on the Switch.**
  *(As staged. Since wave N2 it has: 11.3; the ten routes, 12.)* The
  probes have (2026-12-07, [`platform-probes.md`](platform-probes.md) 4.1):
  the low-memory and window probes pass on the Switch, from the shell and
  inside an app's process. The device is Android 15 (API 35), 4 KB pages,
  kernel 4.9.141, 4 GB of memory, 1280x720; the system declares Vulkan 1.1.
- **Nothing of the game has been linked for Android.** As staged there was no
  Android preset, no NDK toolchain file and no `__ANDROID__` guard in `src`
  (grep: 0). Since wave N0 (section 9) the tree has the presets and a Gradle
  project that builds an empty `SDL_main` APK, and 844 of the 850 files
  compile for `aarch64-linux-android26`. *(Wave N2 links the game: 11.1.)*
- The probe APK is built in CI and not kept: `probes.yml`'s android job
  uploads `answers/*.txt` alone (`:139`..`144`). *(Still so for that probe.
  `build.yml`'s `android` job, N0-b's, keeps the debug APKs of every
  flavour, the game's included, for 14 days: 15.1.)*
- This desktop had no Android SDK, NDK or `adb` when the round was staged.
  **Installed 2026-12-07 at the owner's word (call 8):** the SDK under
  `%LOCALAPPDATA%\Android\Sdk` with `platform-tools`, `platforms;android-35`,
  `build-tools;35.0.0`, `ndk;28.2.13676358` (the version SDL's project names),
  the emulator and both API 35 x86-64 images. The probe's APK builds there and
  its probes pass in the local emulator (4 KB pages; the 16 KB image was not
  run there). *(The SDK moved to `C:/Android/Sdk` the same day: 9.4. The
  desktop now has three emulator devices, all `google_apis` x86-64:
  `bof3x35` (API 35; 11.3), `bof3x26` (API 26; 14.6) and `bof3x29` (API 29;
  14.7), read in `~/.android/avd` on 2026-12-08. The 16 KB image is still
  not run with the game.)*

### 1.3 The seams

Each row is a place where the Linux build does what an app cannot.

| # | Seam | Where | What Android needs |
|---|---|---|---|
| 1 | **A build with no Direct3D 11** | `bof3x` links DXVK's libraries (`cmake/linux_target.cmake:142`); `BOF3X_DXVK_BUILD=OFF` is a compile measure that leaves DXVK's names undefined (`cmake/dxvk_native.cmake:86`). No `BOF3X_D3D11` option exists (grep of `CMakeLists.txt`, `cmake`, `src`, `tools`: none) | The option [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 5A proposed and nobody built: SDL GPU as the one renderer, linked whole. DXVK has no Android target. The Pi runs this way in effect already, with DXVK linked and unused. *Built: `BOF3X_D3D11` (9.1, N0-d).* |
| 2 | **The game is a program** | `add_executable(bof3x)` (`cmake/linux_target.cmake:104`); `int main` at `src/hook/exe_host_posix.cpp:904`, with no `SDL_main.h` | A shared library with an `SDL_main` entry that SDL's activity loads. *Done: 10.1, N1-so; 11.1.* |
| 3 | **The start before any initialiser** | A `.preinit_array` entry maps the window before any static initialiser runs (`exe_host_posix.cpp:232`) | Another road to the same order. **From memory:** a `.preinit_array` runs in the main program alone and not in a library loaded later. If so this is the round's largest structural item: either no static initialiser of ours may touch the window, or the window is mapped by a small library loaded first. *Measured and done: 9.3, 10.1 N1-so (a `constructor(101)` function).* |
| 4 | **Two processes** | The launcher starts the game with `fork` and `execve` (`src/os/posix/process.cpp:115`, `:130`; `src/launcher/start.cpp:314`..`331`) and passes every setting as an environment variable; a game started alone starts the launcher (`exe_host_posix.cpp:752`..`775`); the importer is a third process (`src/launcher/ui/tool_run.cpp:283`) | One process. The settings reach the game without an environment. The harness needs the same road: a recipe, `BOF3X_STATEHASH` and the rest are environment variables today. *Done: 10.1, N1-so (one process, a run file).* |
| 5 | **The load address** | `FixLoadAddress` sets `personality(ADDR_NO_RANDOMIZE)` and runs `/proc/self/exe` again (`process.cpp:233`, called at `exe_host_posix.cpp:916`; `BOF3X_ASLR=1` skips it) so that an EXACT quicksave finds its code where it was | An app cannot start itself again. So a quicksave on Android loads by name (the yield track's portable takes, [`yield-site-record.md`](yield-site-record.md)), which is call 7. *Done: call 7; takes load by name, 13.* |
| 6 | **The own stack** | `getcontext`, `makecontext` and `swapcontext` in `src/os/posix/own_stack.cpp:26`, `65`, `100`, `153` and `placed.cpp:14`; aarch64 uses glibc's (`own_stack.cpp:8`..`11`) | **From memory:** Android's C library has none of the three. A body without them: the aarch64 task switch's own instructions are the model (`src/game/task_switch_aarch64.h`). *Measured and done: 9.3, 10.1 N1-u, 11.2.* |
| 7 | **The low fence** | `addr_window.cpp:34` reserves [64 KB, 4 GB) so that a narrow word used as an address faults by name | In an app's process 429 MB below 4 GB is already held in 116 to 182 ranges ([`platform-probes.md`](platform-probes.md) 4). What the fence does when a range is taken, and what the based build still needs of it, is read before it is changed. *Measured and done: 9.3, 10.1 N1-f (three ranges).* |
| 8 | **`/proc` and the paths** | `env.cpp:38` reads `/proc/self/exe`; `memory.cpp:111` and `placed.cpp:77` read `/proc/self/maps`; `running.cpp:48` scans `/proc/<id>`. The home is `BOF3X_HOME`, else the program's folder (`src/common/home.h:18`..`21`), with `game/`, `cache/`, `sources.toml` and `runtime/` in it; `bof3x.ini` and the log sit beside the launcher; the saves are relative to the game folder ([`save-files.md`](save-files.md)) | A home in the app's storage, in a place the player can copy an install into and read a log and saves out of. Which folder is call 3's. *Done: 10.1, N1-f.* |
| 9 | **The app's life** | No handling of an app going to the background or coming back: a grep of `src` for `ENTER_BACKGROUND`, `ENTER_FOREGROUND`, `LOW_MEMORY` and `TERMINATING` finds nothing. Touch events are flushed (`game_window.cpp:495`) | The game holds still while the app is paused; the swap chain is claimed again when the surface comes back ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) S5b's Android row). A change of behaviour here is a [`DIVERGENCE.md`](DIVERGENCE.md) entry. *Done: 10.1, N1-a, DIV-0254; run with the game, 14.7.* |
| 10 | **The install** | `tools/importer.py` is Python and calls `ffmpeg` for the PSP's audio and a disc's logo movie. A disc-only install is about 400 MB of `game/` and 423 MB of `cache/` ([`install-sources.md`](install-sources.md)) | Call 3: an install made on a computer and copied over. No doc describes copying a finished install between machines, and the Pi made its own; whether a copied install is byte-equal to one made on the device is not measured. *Overtaken: call 3 as changed; the app imports a finished install, 14.1.* |
| 11 | **The package** | Nothing | A Gradle project from SDL's `android-project`, an NDK toolchain, a signing key, a CI job that keeps the APK. *Done: 9.1 N0-b, 14.1, 14.3, 14.5.* |

Not a seam: the pad. SDL's gamepad API is the same on Android; what the
Switch's attached controls report through it is read on the device (N0-p).

## 2. What "done" means

As on ARM64 Linux, Capcom's code cannot run beside ours here, so the proof
is against our own 64-bit builds.

1. **The state hash on the ten routes** on the Switch, equal to the Linux
   references tick for tick, with the same allowance the Pi's run has
   (`shop`'s jingle window; [`arm64-linux-round.md`](arm64-linux-round.md)
   3, proof 1). *Passed on the Switch on the terms the owner accepted on
   2026-12-07: section 12.*
2. **The takes load across:** a portable take of the x86-64 Linux build
   loads in the app and the run goes on with the same hash, and the
   reverse. *Passed: section 13.*
3. **The other builds do not move.** `tools/codegen_same.py` on i686 and
   the based x86-64 build against the round's base; the self-tests and
   `BOF3X_SHADOW='*'` at 0; the x86-64 and aarch64 Linux builds' routes
   untouched. A unit that adds an Android arm changes no other build's
   object but by a line number. *Shown in part: 15.1.*
4. **The compile list for Android is a committed file with a `--check`**
   (`linux_tree.py --target`, as `analysis/linux_tree_aarch64.tsv` is), and
   a CI job builds the APK and keeps it. *Shown in part: 15.1.*
5. **A person plays it:** the owner starts the game on the Switch from an
   install, with the attached controls, through a save, a battle, an area
   change and a movie, and the app survives a press of Home and a return.
   *Not done (2026-12-08): section 15.*

A seam is **fully written or it stops with a `Fatal`** (hard rule 4). No
Android arm returns a placeholder so that the link passes.

## 3. The waves

### Wave N0, the preparation (no game code changes behaviour)

| Unit | What | Proof |
|---|---|---|
| **N0-p** the probe on the Switch | `probes.yml` keeps the probe's APK as an artefact. The owner installs it on the Switch: the low-memory and window probes inside an app's process on ARM64 Android, the device's page size and Android version read out. With it the SDL GPU probe of [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 5E in an SDL activity, which is also the first use of SDL's Android project: the Vulkan driver's features and formats, and what the attached controls report | the answers in this doc; they decide seam 7 and say whether the Tegra's driver takes the backend at all. *Done: 9.1, 9.2.* |
| **N0-d** no Direct3D 11 | The option of seam 1 on Linux x86-64 and aarch64: a build that links no DXVK | the ten routes on the laptop under it equal the references; the builds with it off do not move. *Built; the ten routes under it not run: 9.1, 15.* |
| **N0-b** the build | An Android preset and an NDK toolchain file; the Gradle project; a debug-signed APK of an empty `SDL_main` in CI. Where the SDK and NDK are installed is call 8 | the APK installs and starts in the emulator. *Done: 9.1; the CI job runs, 15.1.* |
| **N0-l** the list | `linux_tree.py --target aarch64-linux-android<api> --codegen`: which files the NDK's compiler and Android's C library refuse, each with a reason, committed with a `--check` | the list; it turns the two "from memory" rows of 1.3 into measurements. *Done: 9.1, 10; its `--check` in no CI job, 15.* |
| **N0-s** the settings' road | The design of seam 4: how the launcher's settings, and the harness's recipe and state-hash switches, reach a game in the same process. One page in this doc, and the owner's word on call 4 | the page. *Done: section 8; the calls answered, 6.* |

### Wave N1, the seams

| Unit | Rows of 1.3 | Notes |
|---|---|---|
| **N1-s** the start | 2, 3 | The game as a library with `SDL_main`; the window mapped before anything of ours reads it. The Linux programs keep `main` and `.preinit_array`. *Done with N1-o as N1-so: 10.1.* |
| **N1-o** one process | 4, 5 | The game started from the launcher's code in the same process, by N0-s's design; no second start for the load address. *Done as N1-so: 10.1.* |
| **N1-u** the own stack | 6 | A body without `ucontext`, proved by `tools/probes/taskstack_probe.cpp`'s kind of probe on the device before the game uses it. *Done: 10.1.* |
| **N1-f** the fence and `/proc` | 7, 8 | What N0-p's answers ask for; the home in the app's storage. *Done: 10.1.* |
| **N1-a** the app's life | 9 | Pause, resume, the surface lost and given back. The ledger entry with it. *Done: 10.1, DIV-0254.* |

Each unit's gate: its files leave the Android list, the other builds do not
move (proof 3), and the unit that needs a device says what ran on one.

### Wave N2, the first APK and the first run

One unit, one step at a time, each a stop if it fails. In the x86-64
emulator first (I75 step 4), where a fault is cheap to read: the link; the
start to the log's first line; the image mapped and the start-up checks;
the self-test; the title. Then the same on the Switch with an install
copied in. What breaks here is not predictable from a compile list, so
this wave has no size. *Done: section 11.*

### Wave N3, the proof and the beta

- The ten routes on the Switch (proof 1) and the takes across (proof 2).
  *Done: 12, 13.*
- The pace and the picture on the Tegra; one frame of each route against
  the Linux build's, as the Pi's were. *The pace is measured (11.3: 29.9
  frames a second); the frames against Linux's are not compared: 15.*
- The owner's play (proof 5). *Not done: 15.*
- The CI job's APK, signed for release (call 5), and the release routine's
  Android lines ([`releases/README.md`](releases/README.md)). *The signing
  and the release job are written (14.3) and have not run; the release
  routine's lines are not written: 15.*
- The page a player reads: how to make an install on a computer and copy
  it over, in Simplified Technical English. *Not written: 15.*
- The tester of discussion #291 (an AYN Odin 2 Portal), when there is an
  APK to give: the first answer about a Qualcomm driver. *No APK given
  yet: 15.*

## 4. Not this round's

- **Touch controls and phones.** After 1.0 (the standing call).
- **An import on the device.** It needs the importer without Python
  (IDEAS I40). The first form is an install made on a computer (call 3).
  *Call 3 as changed on 2026-12-08: the install is still made on a
  computer, and the app copies it in (14.1). Making it on the device stays
  out of this round.*
- **A store listing.** The APK is sideloaded.
- **An OpenGL ES backend** (the standing call).
- **macOS (I73).** It has no outline yet; call 1 says which goes first.
  *Call 1 answered: Android first (6).*
- **Winlator** (the Windows build under translation on the Switch, IDEAS
  I75's device note): a tier 1 check that needs no code of ours. It can be
  tried at any time and is not a gate.

## 5. Machines

- **The desktop** writes the seams against the x86 builds' proof and builds
  the APK, if call 8 puts the SDK and NDK there. *It did: `C:/Android/Sdk`
  (9.4).*
- **The Switch** is the device. How a build reaches it (`adb` over USB or
  the network, or a file copied to its card) is not tried. *`adb` (11.3,
  12); an install also comes in through the app's import (14.1).*
- **The emulator** (x86-64, in CI and wherever the SDK is) runs wave N2's
  first half and the probes. It says nothing of ARM64 or of a real driver.
  *Three devices on the desktop: `bof3x35`, `bof3x26`, `bof3x29` (1.2).
  The game's runs there used `-gpu host` with no window;
  `swiftshader_indirect` ends or hangs the emulator (11.3, 14.7).*
- **The Pi and the laptop** show that the Linux builds do not move.
  *Neither ran anything for this round; the WSL stood in for the laptop
  (9.1, 12, 13): 15.1.*

## 6. For the owner

**Answered 2026-12-07:** calls 1 and 2, by the owner's "Yeah, let's do android before mac, in the beta":
Android before macOS, and Android in the next beta. Then, asked whether that beta also waits for the macOS build: "We can put iOS off till either another beta or 1.0"
(read here as the macOS build: no iOS build is planned in any doc, and the open question put to the owner was whether the beta waits for macOS). So **the next beta
does not wait for macOS**; the Mac build goes in a later beta or in 1.0. This
replaces the rule of 2026-12-04 (no beta until the macOS build lands,
[`wide-image-stage-d.md`](wide-image-stage-d.md) section 7, call 4). Calls 3
to 7 and 9 were open then; call 8 is answered below.

**Answered 2026-12-07, after wave N0:** calls 3, 4, 6 and 7, by the owner's
"Yup, go with the recommendations and launch N1", said to the four as section
8.5 and this section put them. Call 3: the install is made on a computer and
copied to the app's own external files folder (`getExternalFilesDir`), with
no import on the device. Call 4: the app starts straight into the game with
its settings from `<home>/bof3x.ini`; a home with no install stops with one
sentence. Call 6: the game holds still while the app is paused and takes no
quicksave by itself. Call 7: quicksaves load by name on Android. Calls 5 (the
app id and the release key) and 9 (the least Android version; API 26 until
said otherwise) are open. *(Both answered on 2026-12-08, below.)*

**Answered 2026-12-08, call 3 changed:** the owner read how other Android
builds of this kind take their game data ("gradle project, prompt to pick a
folder with the game data, apk on github. most built locally, not on the
device") and, asked whether to add a first-start screen that picks a folder
and copies it into the app's own folder: "yeah, lets add option 1". So the
install is still made on a computer, and the app imports it: on a start with
no install it asks for the folder (Android's folder picker), copies it into
its external files folder, and starts the game. No "All files access"
permission. Making the install on the device is not this round's.

**Answered 2026-12-08, call 5:** the app id is `io.github.kerokline.bof3x`
(the owner: "io.github.kerokline.bof3x works"). The release key is the
owner's, made with `keytool` on the owner's machine (alias `bof3x`), and is in
the repository's secrets as `ANDROID_KEYSTORE_BASE64`,
`ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` and `ANDROID_KEY_PASSWORD`
(their names read with `gh secret list`, 2026-12-08). Per-push builds keep the
debug key. Both are wired: section 14. The debug build stays beside the
release one under its own name (the owner, 2026-12-08); its id is
`io.github.kerokline.bof3x.debug` (14.5).

**Answered 2026-12-08, call 9:** the app's least version stays API 26
(Android 8.0), and **the supported floor is Android 10 (API 29)**, from which
a 64-bit device must have Vulkan 1.1 (the owner's reading of Android's
compatibility rules; not re-read here). The owner chose this over raising the
least version ("I would go with option 2"): an older device that has Vulkan
may run the game, unsupported, and one without it installs and stops at the
renderer (14.6). A software renderer, if the game ever gets one, would widen
the devices with no change of the Android version. All of section 6's calls
are now answered.

The list below is the calls as they were put on 2026-12-07, kept as the
record; each is answered above.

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

As staged. Each row carries where a later section closed it; what is still
open is in section 15.

- **From memory, to be measured by N0-l or read at the source:** that
  Android's C library has no `getcontext`, `makecontext` or `swapcontext`;
  that a `.preinit_array` does not run in a library loaded after start;
  that `personality(ADDR_NO_RANDOMIZE)` and a second start are closed to an
  app. *Closed: 9.3 (the first two measured; the third reasoned, not run,
  and moot under call 7).*
- The Switch's Android version and page size are read (section 1.2). Its
  Vulkan driver's features and formats, and what its controls report, are
  N0-p's second half (the SDL GPU probe in an SDL activity), not written yet.
  *Closed: 9.1, 9.2.*
- Whether the Tegra's Vulkan driver gives what the SDL GPU backend asks.
  IDEAS I75's device note calls the driver desktop-class, from memory.
  *Closed: 9.1 (the probe), 11.3 and 12 (the game draws and runs).*
- Whether the game's link needs `max-page-size=16384`, as the probe's has.
  *Closed: 9.3.*
- Whether an install copied from an x86 computer equals one made on the
  device: the Pi's `cache/manifest.toml` was not compared with an x86
  install's ([`arm64-linux-round.md`](arm64-linux-round.md) 3). *Deferred:
  no install is made on the device in this round (call 3 as changed). An
  install made on x86 and copied computes the x86 build's game on the
  Switch (12).*
- Where on Android 15 an app may read a folder the player copied in
  without a permission the store forbids; a sideloaded app has more room,
  and how much was not read. *Closed: 14.1 (Android's folder picker, no
  permission).*
- Which of SDL's 2D renderers the launcher's pages get on Android
  ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 7). *Deferred: the
  launcher's pages are not on the device (call 4); 15.*
- The licences of what a Gradle build pulls in beside SDL's own project,
  against [`LICENSING.md`](LICENSING.md) 4. *Closed: 9.1, N0-b.*
- The sizes of the waves. *Closed: the waves ran (9 to 14); their sizes
  were not measured.*

## 8. The settings' road (N0-s)

A design, from a reading of the code at the round's base `83924059`. Nothing
was built or run. Every file and line is at that commit; what SDL does is read
in the fetched `release-3.4.16` (`build/_deps/sdl3-src`). What rests on memory
of Android is marked **from memory**.

### 8.1 What reads the environment

The census is in the unit's scratch (`D:\bof3x-runs\android\n0s-scratch\census.tsv`,
by `census.py` there): every string literal in `src` that is a whole variable
name.

| Measure | Count |
|---|---|
| Names in `src` | 279 |
| Read by the 64-bit ELF (the list `linux_tree.py --cmake-list` makes, with `src/os/posix`, `src/media`) | 142, at 209 read sites |
| Of those: player settings that the launcher sets from `bof3x.ini` | 31 |
| Of those: paths and start marks (`BOF3X_CACHE`, `_EXEIMAGE`, `_LAUNCHER`, `_HANDOFF`, `_IMAGEBASE`, `_ASLR` and four more) | 10 |
| Of those: harness switches (`BOF3X_INPUT`, `_RECORD`, `_STATEHASH*`, `_SELFTEST_ONLY`, `_SHOT_*`, `_WAV_*`, `_SPEED` and others) | 20 |
| Of those: developer switches (logs, censuses, watches) | 79 |
| Of those: DXVK's, which the game sets for DXVK | 2 |
| Read by the launcher alone (`BOF3X_HOME`, `BOF3_GAME_DIR`, `BOF3X_FFMPEG`, `BOF3X_PYTHON`, `DXVK_LOG_LEVEL`) | 5 |
| In the i686 hosted build's fuzz files or Windows-only files alone | 132 |
| ELF names that a tool under `tools/` names | 58 |

- **One seam holds almost every read.** 169 lines of the ELF's files call
  `os::GetEnv` or `os::GetEnvW` (`src/os/env.h:23`; `std::getenv` in
  `src/os/posix/env.cpp:18`). Seven call `std::getenv` directly
  (`sound_sdl.cpp:238`, `:1249`; `sound_ours.cpp:79`, `:1333`;
  `boss_harness_eh.cpp:178`; `scenario_harness_ekh.cpp:171`;
  `effect_kind_18_sub_12.cpp:220`). `FixLoadAddress` reads its own mark
  (`process.cpp:219`).
- **When.** One read comes before every initialiser: `BOF3X_IMAGEBASE`, from
  the block the loader gives the `.preinit_array` entry
  (`exe_host_posix.cpp:165`..`176`). Two come in `main` before the log:
  `BOF3X_ASLR` (`:915`) and the re-start mark. No namespace-scope
  initialiser calls a reader (grep of lines at column 0 with a reader and an
  `=`: 0; a constructor that calls one is not ruled out). The rest come after
  `Engine_Main` starts, each when its `Start` or its first caller runs; at
  least 30 sites keep the first answer in a function-local static (a grep for
  the cache; not exact).
- **Who sets them.** The launcher, in one function: `ConfigApplyEnvironment`
  (`src/launcher/config.cpp:587`..`858`), after `ConfigLoad` read the file
  (`:355`). Each variable is set only where the environment has none
  (`:598`, `:730` and the rest), and none for its default value (`:855`). A
  preset adds its ledger switches the same way (`ConfigPresetEnvironment`,
  `:2145`). `StartApply` (`src/launcher/start.cpp:239`..`313`) calls both and
  sets `BOF3X_EXEIMAGE` (`:269`); `StartGame` sets `BOF3X_LAUNCHER` (`:323`).
  The harness sets its own (`tools/input_run.py:349`..`362`;
  `tools/linux_run.py:84` passes every `BOF3X_`, `SDL_`, `DXVK_` name).
- **The game does not read `bof3x.ini`.** No file of the ELF opens it;
  `config.cpp`, `start.cpp` and `common/home.cpp` are in
  `BOF3X_LAUNCHER_SOURCES` (`CMakeLists.txt:349`..`381`) and not in the
  game's list.

### 8.2 What the launcher does that the game relies on

In order, `src/launcher/ui/main.cpp:817`..`921` with `--no-config`:

| Step | Where | On Android |
|---|---|---|
| The ini path: the launcher's own folder | `main.cpp:817`..`820`, `start.cpp:120` | `<home>/bof3x.ini` |
| `BOF3_GAME_DIR` | `main.cpp:844` | read as now |
| Hosted-only switches forwarded | `main.cpp:861` | refused: the game refuses them too (`exe_host_posix.cpp:243`..`260`) |
| `BOF3X_IMAGEBASE` other than 0x400000 forwarded | `main.cpp:867`..`873` | refused by name (the image base is placed before any setting exists, 8.4) |
| The game folder: working folder, `<home>/game`, the in-place folder of `sources.toml`, else `bof3` | `StartFindGame`, `start.cpp:127`..`165` | as now; the working folder of an app is not ours, so `<home>/game` |
| `bof3x.ini` read and checked (language, `opt=`, `psp=`) | `StartReadSettings`, `start.cpp:167`..`228` | as now |
| The Sources page first, the stale check, the pages | `main.cpp:468`..`497`; `start.h:92` | not run: `want_dialog` 0 turns all three off, as `--no-config` does. A home with no install is refused (`StartRefuseNoImage`, `start.cpp:230`) |
| The manifest checked, `.data`'s source, the preset, `BOF3.CFG` written, the environment set | `StartApply`, `start.cpp:239`..`313` | as now |
| The game started with the game folder as its working folder | `StartGame`, `start.cpp:315`..`349`; `chdir` at `process.cpp:128` | a `chdir` in the process |
| A start of the game alone hands over to the launcher | `HandOffToLauncher`, `exe_host_posix.cpp:752`..`775` | returns at once: `BOF3X_LAUNCHER` is set first (`:753`) |
| The load address fixed by a second start | `FixLoadAddress`, `process.cpp:216`..`236`, called at `exe_host_posix.cpp:916` | not called (call 7) |

There is **no single-instance check** at the start. The `/proc` scan
(`src/os/posix/running.cpp`) serves the Saves page alone
(`page_saves.cpp:161`). The importer (`tool_run.cpp:283`) is not this round's
(section 4). So a direct start (call 4) is complete with the steps above, and
lacks three things that are written for a window: the first-run Sources page,
the stale check and the settings pages.

### 8.3 Where a path comes from

| What | Where it is looked for | On Android |
|---|---|---|
| The home | `BOF3X_HOME`, else the folder of `ExecutablePath` (`src/common/home.cpp:27`..`42`), which is `/proc/self/exe` (`env.cpp:38`) | The program is the system's app process (**from memory**: `/system/bin/app_process64`). The start sets `BOF3X_HOME` before anything asks |
| `bof3x.ini`, `sources.toml`, `game/`, `cache/` | the home (`home.h`; `main.cpp:820`) | the home |
| The log | the module's path with `.log` (`src/hook/log.cpp:130`..`137`) | the library's folder (`SDLActivity.java:276`: `nativeLibraryDir`), not writable (**from memory**). `LogOpen` then returns with no log and no word. Must move to the home |
| `bof3x.window`, the F11 frames | beside the module (`game_window.cpp:85`..`91`, `magic_080.cpp:347`..`353`) | the same: must move |
| The build's identity for a take | the module file hashed (`snapshot.cpp:418`..`421`; a `Fatal` if it cannot) | opens only if the library is a file on disk (**from memory**: not when the APK keeps it uncompressed and unextracted) |
| The saves, `BOF3.CFG`, `DAT/` | relative to the working folder, the game folder (`start.cpp:318`..`321`) | the game folder in the home, which must be writable |
| The cache, `.data`'s image | `BOF3X_CACHE`, `BOF3X_EXEIMAGE` (`cache_manifest.cpp:236`..`245`) | as now. A copied `bof3x.ini` that names `cache=` with a computer's path is refused by the manifest check |

SDL's answers on Android: `SDL_GetAndroidInternalStoragePath` is
`Context.getFilesDir()` (`src/core/android/SDL_android.c:2919`..`2971`);
`SDL_GetAndroidExternalStoragePath` is `Context.getExternalFilesDir(null)`
(`:3013`..`3056`); `SDL_GetPrefPath` is the internal path
(`src/filesystem/android/SDL_sysfilesystem.c:41`..`54`). SDL asks for no
permission for either; its manifest keeps `WRITE_EXTERNAL_STORAGE` commented
out, "on Android 5.1 and older" (`AndroidManifest.xml:45`..`46`). **From
memory:** the external one needs no permission since API 19, `adb` reaches
it, and since Android 11 many file managers do not; the internal one is
reached only by the app (and `adb shell run-as` on a debuggable build).

### 8.4 The roads

**Settings.**

- **A. The launcher's own steps in the process, then `setenv`.** SDL_main
  runs 8.2's steps from the same functions (`StartFindGame`,
  `StartReadSettings` with `want_dialog` 0, `StartApply`), which end in
  `os::SetEnv`, that is `setenv` (`process.cpp:22`..`23`). Every reader, the
  seven direct ones too, keeps working unchanged. SDL does the same for its
  manifest's variables (`SDL_android.c:1643`..`1645`). Cost: the library
  links `config.cpp`, `start.cpp`, `suites.cpp`, `home.cpp` and
  `launcher/exe_image.cpp`, code that exists, and defines its own
  `StartDie` (`start.h:28`; the launcher's is `main.cpp:722`). Risk: `setenv`
  beside a thread that reads; at that point the game has started none.
- **B. A settings table behind `os::GetEnv`**, seeded from the environment
  on a computer and from the ini on Android. The same answer with more
  change: the seven direct reads move to `os::GetEnv` (files the other
  builds compile: a `codegen_same.py` proof), and the launcher writes the
  table and the environment both. Its gain: a read before the seeding can
  stop by name.
- **C. Intent extras.** A player starts from the icon with none, so the ini
  is read in the process in any case. Fit for the harness only.

*Recommended:* **A**, with B's gain alone: on Android `os::GetEnv` stops with
a `Fatal` if it is asked before the start has set the environment (a flag
in `src/os/posix/env.cpp` under `__ANDROID__`). Then a static initialiser
that reads a setting is a stop, not a setting quietly missed. Every library
is loaded, and so every initialiser runs, in `SDLActivity.onCreate`
(`SDLActivity.java:380`), before SDL_main (`:864`..`866`).

**The harness.** `SDLActivity.getArguments()` returns an empty array
(`SDLActivity.java:319`..`321`); SDL hands what it returns to SDL_main as
`argv[1]`.. after `"app_process"` (`SDL_android.c:856`..`903`). So extras
reach the game only through our activity's override of it.

- **H1. Every variable as an extra.** Two shells deep through
  `adb shell am start`; lists with commas (`BOF3X_OFF`) and paths with spaces
  are fragile (**from memory**).
- **H2. A run file, named by one extra.** The tool pushes
  `<home>/runs/<name>.env` (`NAME=VALUE` lines, as the environment holds
  them) and starts `am start -W -n <app>/<activity> --es bof3x.run <name>`
  (**from memory**: the `am` syntax). The start sets those variables first,
  so they win over the ini as the environment does today. Without the extra
  no file is read, so a stray file in a copied home does nothing.
- **H3. A fixed file read and deleted at each start.** Rejected: a copied
  home can carry one into a player's start.

*Recommended:* **H2.** The results come back by `adb pull`: the log (in the
home), the state-hash file and the shots (paths in the run file). An app
has no exit status the harness can read: SDL drops SDL_main's
(`SDL_android.c:920`..`921`) and the game ends with `std::_Exit`
(`exe_host_posix.cpp:976`) or `os::EndProcess(3)` from `Fatal`
(`log.cpp:239`). So the app writes `<home>/runs/<name>.exit` with the code
on each of those roads, and the tool waits for that file; a process gone
with no file (a signal before the crash handler) is a fault the tool reads
from `adb logcat`. A self-test run is the same with `BOF3X_SELFTEST_ONLY=1`
in the file (`exe_host_posix.cpp:868`..`876`). Not on a device: the
unattended marker under `/dev/shm` (`:857`..`862`; its failure is logged,
not fatal) and `BOF3X_SHOT_WAIT`'s tool-side wait; a run uses
`BOF3X_SHOT_DIR` alone.

**The one-process start, in order.**

1. `onCreate` loads the library: its initialiser runs. Nothing of the
   settings exists, so nothing there may read one (the guard above). Where
   the window is mapped is N1-s's (seam 3); `BOF3X_IMAGEBASE` cannot reach
   that point and is refused by name if the run file sets it.
2. SDL_main: the home from SDL (call 3), set as `BOF3X_HOME`.
3. The log opened in the home: before anything that can stop.
4. The run file, if the extra names one: its variables set.
5. 8.2's steps: `StartFindGame`, `StartReadSettings`, `StartApply`. The
   API check refuses Direct3D (`ConfigSetApiCheck`, `config.cpp:570`), so
   the ini's default goes as Vulkan (`ConfigApiDefault`, `:572`..`577`).
   `StartSay`'s lines go to the log, not to `stderr`.
6. `BOF3X_LAUNCHER=1`; `chdir` to the game folder.
7. The game's own start (`exe_host_posix.cpp:904`..`976`, less
   `FixLoadAddress`), to `Game_WinMain`.
8. At its end, or at a `Fatal`: the exit file, if the run has one.

**Files a later unit changes** (sizes are estimates):

| Unit | File | What | Size |
|---|---|---|---|
| N1-o | a new `src/hook/android_start.cpp` | steps 2 to 6 and 8; its `StartDie`, a `Fatal` with the message in Simplified Technical English | 250 to 400 lines |
| N1-o | `src/hook/exe_host_posix.cpp` | `main`'s body callable from SDL_main; no `FixLoadAddress`, its log line saying why (shared with N1-s) | 30 to 60 lines |
| N1-o | `src/os/posix/env.cpp` | the read-before-start guard | 10 lines |
| N1-o | `src/hook/log.cpp`, `src/os/posix/process.cpp` (`EndProcess`) | the exit file | 20 lines |
| N1-o | the Android CMake list (N0-b's) | the five launcher files and their generated headers | 10 to 20 lines |
| N1-o | the activity (N0-b's Gradle project) | `getArguments()` from the intent | 10 lines of Java |
| N1-f | `log.cpp:130`, `game_window.cpp:85`, `magic_080.cpp:347` | the home, not the module's folder | 5 to 15 lines each |
| N1-f | `snapshot.cpp:418` | the build's identity without opening the library, or a library kept as a file | to be read |
| N1-f | `home.cpp:36` | no fallback to the program's folder on Android: a `Fatal` | 5 lines |

### 8.5 For the owner

- **Call 3, the home.** (a) `getExternalFilesDir`: no permission, `adb`
  reaches it, a file manager may not (**from memory**). (b) `getFilesDir`:
  private; nothing outside the app copies an install in. (c) A folder of
  shared storage: both reach it, with the all-files permission, which the
  player grants on a settings screen (**from memory**). *Recommended:* (a)
  for the first APK; (c) later if a player needs a file manager.
- **Call 4, what the app shows first.** *Recommended:* the direct start of
  8.4, settings from `<home>/bof3x.ini` made with the launcher on the
  computer. A home with no install stops with one sentence that says what
  to copy where. The settings pages follow if a pad can drive them.
- **Call 7, quicksaves.** `FixLoadAddress` runs `/proc/self/exe` again
  (`process.cpp:233`), which in an app is the system's program (**from
  memory**), not ours. (a) Quicksaves load by name. (b) A fixed address
  through the loader's reserved-address option for our library (**from
  memory**: `android_dlopen_ext`), not read or measured. *Recommended:* (a).
- **Settings road A and harness road H2**, as recommended in 8.4.

### 8.6 Not verified

As written for N0-s. Each row carries where a later section closed it;
what is still open is in section 15.

- Every "from memory" above: `app_process` as `/proc/self/exe`; the
  library's folder not writable, and `dladdr`'s name for a library not
  extracted; the storage rules; `am start`'s quoting and syntax; what the
  system does when an app's process ends with `_Exit`. *Overtaken: the
  log, the window file and the frames go to the home and the build id comes
  from the build-id note (10.1, N1-f); a run is started with `--run` (10.1,
  12); the end writes the exit file (10.1, 11.2); the storage, 14.1.*
- That no constructor run at load reads a setting: the grep sees direct
  calls only. The guard of 8.4 makes it a measurement on the device.
  *Closed: the guard is built (10.1, N1-so) and the game starts under it
  (11.3, 12).*
- That `config.cpp` and the other four link into the game's library with no
  name twice. *Closed: 11.1 (the library links).*
- That bionic's `setenv` and `getenv` are safe on the start's thread while
  SDL's Java threads run (SDL relies on it at `SDL_android.c:1645`). *Still
  open: 15.*
- How a relative `cache=` in a copied `bof3x.ini` resolves. *Still open:
  15.*
- The timing column of the census past the first three reads. *Not needed
  since the guard (10.1): an early read stops by name.*

## 9. Wave N0: what it found (2026-12-07, the desktop)

Four units in worktrees under `D:\bof3x-runs\android`, merged one at a time
into `android/round`. On the merge of the four (`8b208f22`; the one commit after it changes the probe app alone) the 32 `python tools/...`
steps of `checks.yml` pass and `linux_tree.py --check --target
aarch64-linux-android26 --codegen` passes. Nothing is pushed, so no CI job of
this wave has run. *(Since: `android/round` is pushed as PR #335, made
2026-12-07 19:40 UTC, and CI runs on its pushes: 15.1.)*

### 9.1 The units

| Unit | Result | Open |
|---|---|---|
| **N0-p** the probes on the Switch | The low-memory and window probes pass, from the shell and inside an app's process ([`platform-probes.md`](platform-probes.md) 4.1). The SDL GPU probe (`android/native/gpu_pad_probe.cpp`, the questions read out of `render_sdlgpu.cpp`) ends with nothing missing: the driver is NVIDIA's Tegra X1 495.00, Vulkan 1.1.178; it gives the device as the game asks for it, both formats, the 8 shaders, the 13 pipelines, a 4480x1920 target and the mipmap path; the window is claimed, VSYNC and MAILBOX are offered and IMMEDIATE is not (the game asks MAILBOX first), the swap chain is `R8G8B8A8_UNORM` at 1280x720, and a frame was presented | SDL logs `Opaque presentation unsupported! Expect weird transparency bugs!` at each swap chain set-up: to be looked at when the game draws (N2). The pad: 9.2. *Looked at: 11.3, 14.7 (no visible effect at the title and on the field menu's route); 15* |
| **N0-d** no Direct3D 11 (`86200381`) | `-DBOF3X_D3D11=OFF` (Linux; refused on Windows and without `BOF3X_SDLGPU`) builds with no DXVK header, library or symbol; the SDL GPU backend is the one renderer, `BOF3X_RENDER_API=d3d11` stops by name, the launcher greys Direct3D 11. With the option on, i686 (1,149 objects), x86-64 (by function) and Linux x86-64 (863 objects) are codegen-identical to the base. With it off, the Linux x86-64 and aarch64 builds link in the WSL with `libSDL3` and the system's libraries alone; the self-tests pass; `field_menu` is identical to the default build on all 1,409 ticks (llvmpipe) | **The ten routes against the references**: not run. The Linux references are on the laptop; the script is `n0d-scratch\routes_no_d3d11.sh`. `.github/scripts/linux-build.sh check` still requires DXVK's libraries, so no CI job builds the option yet. *Both still so (2026-12-08): 15* |
| **N0-b** the build (`a2b6a77f`, `ce12903b`) | `android/` is a Gradle project run through SDL's own wrapper (`android/build.sh`); SDL's C and Java, Gradle 8.12 and the Android Gradle plugin 8.7.3 all follow the one SDL tag in `CMakeLists.txt`, and no copy of SDL is in the repository. `CMakeLists.txt` hands an Android configure to `cmake/android_target.cmake`; presets `android-arm64-v8a` and `android-x86_64`; API 26, SDK 35, NDK 28.2.13676358; 16 KB alignment checked by `android/check_apk.sh`. The empty `SDL_main` APK starts in the emulator. The APK holds SDL's Java classes and our two libraries and nothing else; the plugin's Maven tree (mostly Apache-2.0, some LGPL and CDDL tools) stays on the build machine. The i686 and x86-64 configure outputs are byte-identical to the base | `build.yml`'s `android` job is written and has not run. The app ids are temporary (`org.bof3x.tmp.*`): call 5. *Since: the job runs on PR #335's pushes and passes (15.1); the game's ids are `io.github.kerokline.bof3x` and `.debug` (14.1, 14.5)* |
| **N0-l** the list (`e5323b0d`) | `analysis/linux_tree_android_aarch64.tsv`: 6 of 850 files wait. `own_stack.cpp`, `placed.cpp` (`name`: no `getcontext`, `makecontext`, `swapcontext`; seam 6); `render_d3d11.cpp`, `satpixie.cpp` (`d3d11.h`; seam 1, and with `--no-d3d11` both leave the list: 4 wait); `file_move.cpp` (`api`: `renameat2` is API 30); `thread.cpp` (`type`: `std::size_t` with no `<cstddef>` under libc++). No file waits for `asm`. The emulator's `x86_64-linux-android26` refuses the same six, so it has no list of its own | The Android check is in no CI job yet (it needs the NDK: N0-b's job is the place). *Still so (2026-12-08): 15* |
| **N0-s** the settings' road (`cee4168d`) | Section 8 | Calls 3, 4 and 7, restated in 8.5 |

### 9.2 The Switch's controls

The owner's Joy-Cons are aftermarket and attach without Bluetooth (the owner,
2026-12-07). The Switch presents the pair as one device, `Nintendo Switch
Combined Joy-Cons`, vendor `0x057e`, product `0x2008`, GUID
`050060e87e05000008200000dfff3f00`, with a vendor key layout
(`/vendor/usr/keylayout/Vendor_057e_Product_2008.kl`; not readable without
root). The kernel lists 14 keys, two sticks, two 0-to-1 trigger axes and a
hat for it (`getevent -lp`).

**SDL 3.4.16 gives it no gamepad mapping**, so `SDL_IsGamepad` is false and
`src/input/pad_sdl.cpp` would not open it. The cause, read in the fetched
SDL: `SDL_CreateMappingForAndroidGamepad` (`src/joystick/SDL_gamepad.c:705`)
builds a mapping from the device's button and axis masks for every vendor
but Nintendo, and for Nintendo only for a single left or right Joy-Con. The
masks in this GUID (`0xffdf`, `0x003f`) name every button but Home and six
axes. Whether a later SDL covers product `0x2008` was not checked.

What the owner's presses gave, as SDL joystick numbers (the probe's press
log, two runs; `coord-tmp\switch_presses.txt`, `switch_presses2.txt`):

| Control | SDL joystick |
|---|---|
| Face bottom (printed B), right (A), left (Y), top (X) | buttons 1, 0, 3, 2 |
| D-pad up, down, left, right | buttons 11, 12, 13, 14 |
| L, R | buttons 9, 10 |
| Minus, Plus | buttons 4, 6 |
| Left and right stick click | buttons 7, 8 |
| Left stick | axes 0 (right is high) and 1 (up is low) |
| Right stick | axes 2 (right is high) and 3 (up is low) |
| ZL | axes 4 and 6 together, full low to full high: one kernel event, `ABS_Z` 0 to 1, which Android reports as both `LTRIGGER` and `BRAKE`. Digital, and no button event |
| Home | leaves the app: the system's |

- **The face buttons follow the printed letters, not the positions.** The
  layout reports the right-hand button as Android's `BUTTON_A`, which SDL
  files as button 0, its "south". A mapping made the way SDL makes one for
  other vendors (`a:b0,b:b1,x:b2,y:b3`) would put every face button one seat
  off. By position the mapping is `a:b1,b:b0,x:b3,y:b2`.
- **ZR and Capture gave no event**, to SDL or to the kernel's device
  (`getevent -lt` beside the second run recorded `ABS_Z` twice and no
  `ABS_RZ`, no key). Whether ZR was pressed, or the controller did not send
  it, is not settled: the owner saw a light lit on the controller and reads
  ZL as an extra binding of the aftermarket hardware. By the kernel's list ZR
  would be `ABS_RZ`, SDL axes 5 and 7. To be pressed again.
- So the first mapping for this GUID, for a later unit to add with
  `SDL_AddGamepadMapping` and to prove on the device, is by position:
  `a:b1,b:b0,x:b3,y:b2,back:b4,start:b6,leftstick:b7,rightstick:b8,leftshoulder:b9,rightshoulder:b10,dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,leftx:a0,lefty:a1,rightx:a2,righty:a3,lefttrigger:a4,righttrigger:a5`,
  with `righttrigger` not yet seen. It fixes this device id; a genuine pair
  over Bluetooth or a Pro Controller may report under ids SDL knows, and
  was not measured. The names a player sees are the game's own Nintendo-style
  switch (the owner, 2026-12-07).

### 9.3 The rows of sections 1.3 and 7 that N0 measured

- **Seam 1** is built: `BOF3X_D3D11`. The Android configure sets it off.
- **Seam 3, measured:** `ld.lld` keeps `DT_PREINIT_ARRAY` in a `-shared`
  object without a word; bionic's loader ignores it, with a logcat line
  `ignoring DT_PREINIT_ARRAY in shared library!`, for a library loaded at
  start and for one loaded with `dlopen` (API 35 emulator, x86-64). SDL loads
  the libraries in `onCreate`, so every static initialiser has run before
  `SDL_main`. The failure is silent, so N1-s proves the start's order another
  way.
- **Seam 4, new items:** bionic declares `sem_open` and does not implement it
  (`semaphore.h`), so the named event (`src/os/posix/named_event.cpp`) fails
  at run time. SDL drops `SDL_main`'s status, and `getArguments()` is empty
  unless our activity overrides it (section 8).
- **Seam 5:** reasoned, not run. `personality` is declared in the NDK, but an
  app's `/proc/self/exe` is `app_process64` and an app cannot start itself.
- **Seam 6, measured:** the NDK's `<ucontext.h>` declares none of the three
  functions; a use fails to compile, and declared by hand fails to link, at
  API 26 and at API 35.
- **Seam 7, measured on the Switch:** an app's process holds 813 MB below
  4 GB in 112 to 114 ranges, so [64 KB, 4 GB) cannot be reserved whole there.
- **Seam 8, new items:** the log, `bof3x.window` and the F11 frames are
  written beside the module (`log.cpp:130`, `game_window.cpp:85`,
  `magic_080.cpp:347`); `snapshot.cpp:418` stops if it cannot open the
  module's file; `HomeDir` falls back to the folder of `/proc/self/exe`. What
  Android does at each is from memory (section 8.6).
- **A new small seam, the API level:** `renameat2` (API 30) in
  `file_move.cpp`, which already falls back to `link` and `unlink`. At
  compile time API 26 costs this one row (call 9).
- **Section 7's `max-page-size` row:** not needed with NDK r28, whose default
  is 16 KB (`LOAD` `Align 0x4000` with and without the flag, both ABIs); the
  flag is kept so that the result does not rest on the default.
- **Section 7's licence row:** answered in 9.1, N0-b.
- **Section 7's install row** (a copied install against one made on the
  device) is still not measured. *Deferred: 7.*

### 9.4 The machine

The Android SDK is at `C:/Android/Sdk` (`ANDROID_HOME`). It was first
installed under `%LOCALAPPDATA%`, where section 1.2 names it, and moved on
2026-12-07 at the owner's word: the Claude desktop app redirects its own
`AppData/Local`, so the folder a session installed into was not the one its
name said, and shells outside the app and the WSL did not find it. After the
move the probe's APK and the empty `SDL_main` APK build from it and the
emulator boots.

## 10. Wave N1: the seams (2026-12-07, the desktop, the emulator, the Switch)

Four units in worktrees, merged one at a time into `android/round`; the last
merge is `4db083a6`, whose tree is the one unit N1-so tested. On it the 32
`python tools/...` steps of `checks.yml` pass, and each unit reports
`codegen_same` 0 differ for i686, x86-64 (by function) and Linux x86-64
against a base built in its own worktree. **The game is not linked for
Android yet** *(wave N2 links it: 11)*: each unit's device proof is a probe flavour of `android/app`
that holds the unit's code. The Android compile list
(`analysis/linux_tree_android_aarch64.tsv`) now holds two rows, both
`d3d11.h` (`render_d3d11.cpp`, `satpixie.cpp`), and none with `--no-d3d11`.

### 10.1 The units

| Unit | Result | Open |
|---|---|---|
| **N1-u** the own stack, seam 6 (`7c283d96`) | bionic has no `getcontext`, `makecontext` or `swapcontext`. The own stack and the placed stack switch through `Bof3Os_StackSwitch` (`src/os/posix/stack_switch.h`), written for aarch64 and x86-64. The probe `tools/probes/ownstack_probe.cpp` passes 22 of 22 on the Switch and in the emulator | Linux keeps `ucontext` today. Whether it moves to the same switch is a later choice. *Deferred: 15* |
| **N1-f** the fence, the home, the paths, seams 7 and 8 and the API seam (`4abaddd0` to `623fe7fa`) | The whole low fence starves ART on x86-64 (the emulator), so on Android the fence covers three word ranges only: `[0x10000, 0x2000000)`, `[0x7C400000, 0x7C5D0000)` and `[0x80000000, 0x90000000)`. `bof3x::AndroidHome()` gives the app's external files folder and `AndroidNoInstall()` the one sentence for a home with no install (`src/common/home.h`). The log, `bof3x.window` and the F11 frames go to the home. The build identity comes from the GNU build-id note, not from the module's file. Hard links are refused in the home (`EACCES`), and `file_move.cpp` takes its other road there | **Less protection than the desktop:** a truncated pointer that lands outside the three ranges is not caught on Android. The routes on a device (N3) are the proof that none is there. *The ten routes passed on the Switch (12)* |
| **N1-so** the start and one process, seams 2 to 5 (`18cc1f60`, `d22149bd`) | `src/hook/android_start.cpp`: `SDL_main` does the launcher's windowless steps and then starts the game in the same process. A run's settings come from `<home>/runs/<name>.env` (the activity passes `--run <name>`; `Bof3xActivity.java`), and the exit code goes to `<home>/runs/<name>.exit`. Seam 3 is measured: the loader does not run `DT_PREINIT_ARRAY` of a shared library, so the game's window is mapped by a `constructor(101)` function, and `tools/android_init_order.py` checks on the linked library that it is first. `os::GetEnv` stops if it is called before the environment is set | Three exits write no exit file: `crash_posix.cpp` 240 and 253, `audio/mp3.cpp` 676. The 1 s that `onDestroy` gives is not measured against the game's end path. *The three exits: 11.2. The 1 s: 15* |
| **N1-a** the app's life, seam 9, and the pad (`94334c7c`) | The game holds still while paused (DIV-0254): SDL's block-on-pause, the game clock held, the window claimed again on a new surface (`src/game/platform/app_life.h`, `src/render/sdlgpu_surface.h`). The `appLifeProbe` flavour shows it in the emulator and on the Switch (no tick in 13.8 s of pause). The Joy-Con pair has no mapping in SDL 3.4.16 (`SDL_gamepad.c:705` leaves Nintendo's vendor out), so `src/input/pad_android.h` gives one, from the owner's presses (9.2) | Movies are paced on `os::Counter` and not on the game clock (`battle_menu_win.cpp`): a pause during a movie is not measured. SDL's touch-to-mouse is on. ZR was never seen pressed. *A pause with the game: 14.7 (the emulator). A pause during a movie: measured and fixed in 14.8 (`e75b0097`). The rest: 15* |

### 10.2 The pad: the owner's call

The pair's mapping gives each button the name Android gives it (`a:b1`,
`b:b0`, `x:b3`, `y:b2`; the triggers as half axes, `+a4` and `+a5`). The
game's `auto` layout sees a Nintendo pad and follows the printed letters, so
printed B confirms and printed A cancels. The owner, 2026-12-07: "I kind of
want to let them land as android names them, and let people remap as
desired". So the mapping stays, and no Android default layout is added.
**Open for N2:** where a player changes buttons when there is no launcher
on the device (the remap is the launcher's page today, by this doc's
section 6, call 4). *Answered in part: the game's own Config swap screen
(11.4); 15.*

### 10.3 What wave N2 adds to the build

From N1-so's hand-back, for `cmake/android_target.cmake`:

- The Linux source list, with `android_start.cpp`, the launcher's
  `config.cpp`, `start.cpp`, `suites.cpp`, `exe_image.cpp` and
  `save/finds.cpp`, and `common/home.cpp`; less the Direct3D 11 files.
- The generated headers `symbols.gen.h` and `suites.gen.h`.
- `BOF3X_BASED=1`, `BOF3X_D3D11=0`, empty `__cdecl` and `__stdcall`;
  `-fdeclspec -fsigned-char -ffp-contract=off -fno-strict-aliasing
  -std=c++20`.
- `-Wl,-Bsymbolic` (the assembly's PC-relative references to
  `Bof3_ImageAt`, `Bof3_Window`, `SoundRest_g`, `StackWatch_Armed` and
  `Task_FrameDepth` must bind inside the library) and
  `-Wl,--pack-dyn-relocs=none`; `android_init_order.py` run on the
  unstripped `libmain.so`; SDL3 shared and `log`.

### 10.4 Not verified

- The game itself on Android: nothing of it has been linked or run.
  *Closed: 11, 12.*
- The ten routes under `BOF3X_D3D11=OFF` (section 9.1, N0-d): still not run.
  *Still so: 15.*
- How a player gets an install onto the device. The plan stands (made on a
  computer, copied over); the owner is reading how other Android builds do
  it, and no "pick an install zip" unit is added. *Closed: call 3 as
  changed (6), the import (14.1).*
- No CI job builds `BOF3X_D3D11=OFF` or runs the Android list's `--check`.
  *Still so (2026-12-08): 15.*

## 11. Wave N2: the first link and the first run (2026-12-07)

One unit (`android/N2`, four commits, merged as `38b05487`). **The game
links for Android and reaches the title in the emulator and on the owner's
Switch.** Nobody has played it: no button was pressed and nobody listened.

### 11.1 The build

`BOF3X_ANDROID_MAIN=game` links the game as `libmain.so`
(`cmake/android_game.cmake`): the Linux list with no Direct3D 11 from
`linux_tree.py --cmake-list` (802 files), the start's files, `bof3x_os` and
`bof3x_media`, with the flags of 10.3. `android/app`'s `game` flavour is
`org.bof3x.tmp.game` *(as of wave N2; since 14.1 and 14.5 it is
`io.github.kerokline.bof3x`, and `io.github.kerokline.bof3x.debug` for the
debug build)*. The DLL's source list and the generated headers'
rules moved word for word out of `CMakeLists.txt` into
`cmake/dll_sources.cmake` and `cmake/gen_headers.cmake`, so that both
builds read one text.

- `android/build.sh ... assembleGameDebug`: one APK of 50 MB for both ABIs.
  The link is `--no-undefined`; no name was answered with a stub.
- `tools/android_init_order.py` on the unstripped libraries: the window's
  constructor is entry 0 of 191 on x86-64, and entry 2 of 193 on arm64 with
  the runtime's own two before it (`init_have_lse_atomics`,
  `__init_cpu_features`).
- `android/check_apk.sh`: every library's `LOAD` alignment is 0x4000.
- The desktop builds do not move: `codegen_same` i686 1,149 objects 0
  differ; x86-64 by function, 21,714 definitions, 0 differ. **The Linux
  build was not built in the WSL in this wave**: its three changed files
  change under `__ANDROID__` alone; CI's Linux jobs are the check.

### 11.2 Two fixes the devices asked for (Android alone)

- **The placed stack is a thread of its own** (`98953e54`,
  `src/os/posix/placed.cpp`): ART aborts a JNI call made from a stack that
  is not the thread's recorded one, so on Android the placed stack is a
  `pthread` made with `pthread_attr_setstack`. `tools/probes/ownstack_probe.cpp`'s
  placed-overflow case sets `sigaltstack` on the calling thread and no
  longer matches Android: it wants a revisit before it runs there again.
  *Still so (`git log` of the probe: last changed `7c283d96`): 15.*
- **The window's creation focus is handed to the game** (`3fd663a0`,
  `game_window.cpp`). On the Switch the first title run ran no frame after
  the first: `App_Active` stayed 0 and the loop took `magic_080.cpp`'s
  `if (!App_Active) continue;` (simpleperf's samples: `Game_WinMain`,
  `Input_Latch`, `Pad_Read`, `Pump`; no `Sound_Tick`, no `Task_RunAll`).
  SDL's Android window takes the keyboard focus inside `SDL_CreateWindow`
  (`SDL_androidwindow.c:64`), before our window pointer is set, so the event
  was dropped; the activity's own focus change came later in the emulator
  and did not on the Switch. Now a window that has the focus after its
  creation posts the activation. No ledger entry: it is the activation that
  `ShowWindow` gives on Windows.
- The three exits of 10.1 now write the exit file (`41e3e10b`). None of
  them was made to happen on a device.

### 11.3 The runs

The install is a copy of a harness home, pushed with `adb push` to the
app's external files folder: 1,146,451,895 bytes in 6,703 files, 19 s to the
emulator and 38 s to the Switch.

| Step | Emulator (`bof3x35`, x86-64) | Switch (arm64-v8a) |
|---|---|---|
| No install | `AndroidNoInstall()`'s sentence in logcat and in a dialog; after OK the process ends | The same |
| Self-tests (`BOF3X_SELFTEST_ONLY=1` in a run file) | Pass; exit file 0. Window 4 GB at `0x200000000000`; image base set by the first constructor | Pass in 11 s; exit file 0. The window lands at `0x2A00000000` |
| The title | The game's own frame at recipe frame 540 is the title; F9 twice ends with exit file 1 | After the focus fix: frames at 480 and 780 are the title; `NVIDIA Tegra X1 (nvgpu)`, window 1280x720, target 960x720 |

- **Speed on the Switch:** two frames 300 apart were written 10.025 s
  apart: 29.9 frames a second, the game's own rate.
- **Sound on the Switch:** AAudio at 44,100 Hz stereo, 882 frames a buffer,
  27.6 s mixed. Whether it was heard: not checked.
- **The pad:** opened (`Nintendo Switch Combined Joy-Cons`); no press tested.
- **`Opaque presentation unsupported!`** (9.1): the game's frame and a
  screen capture of the Switch both show the title on solid black. No
  visible effect. SDL shows the line only with `SDL_LOGGING=gpu=warn`.
- **The emulator's GPU:** `-gpu swiftshader_indirect` ends or hangs the
  emulator at the first movie's draw; the title runs used `-gpu host`, with
  no window.

### 11.4 What the first run showed, open

- **The system's bars are drawn over the game** (the status bar and the
  navigation handle): the activity is not immersive. *Closed: 14.2, and a
  setting to show them, 14.5.*
- **The physical bindings change only through `bof3x.ini`**
  (`pad.<input>=<action>`, read by `src/launcher/config.cpp`, or `BOF3X_PAD`
  in a run file): the launcher's Controls dialog is not on the device, and
  many file managers cannot open `Android/data`. The game's own button
  screen (the Config menu's swap table, saved with the save;
  `controls.md` section 4) is the game's and is the road for the owner's
  "let people remap as desired" (10.2). It is not tried on a device yet.
  *Still so: 15.*
- **The no-install dialog** waits for OK, and its text starts `start: `.
  *Overtaken for a start from the icon: the import screen shows instead
  (14.1). A start with a run file still stops with the sentence.*
- **The copied home had no `bof3x.ini`:** the defaults ran (`api=d3d11`,
  logged and mapped to the SDL GPU backend). Its `sources.toml` names
  Windows paths; that did not stop the start. *The settings screen writes
  an ini (14.5).*
- **In the emulator**, a folder that `adb` makes under the app's folder is
  the shell's, and the app cannot write in it (FUSE). On the Switch
  (sdcardfs) pushed files are the app's. A save into a pushed folder in the
  emulator is not tested. *Overtaken for a player: an import's files are
  the app's (14.1).*
- The `quit` step logs no `done` line on Android; F9 twice returns 1.
  Whether the desktop returns 1 there too was not compared. *Still so: 15.*
- Not done: the ten routes (wave N3), a pause with the game itself
  (DIV-0254's "not verified"), a movie, a save, a quicksave. *The routes:
  12; quicksaves: 13; a pause with the game: 14.7 (the emulator). A
  person's movie and save are proof 5's: 15.*

## 12. Wave N3, proof 1: the ten routes on the Switch (2026-12-07)

Run over `adb` with the Switch awake and untouched (the owner's word). The
APK is wave N2's (`3fd663a0`; no code changed up to `c90c9c9e`). No commit:
the runner is a scratch script
(`D:\bof3x-runs\android\n2-scratch\n3\route.sh`: the run file, the recipe,
the skip list and the recipe save pushed; the app started with `--run`; the
log polled; the hash pulled). `tools/input_run.py` has no Android host yet.

**All ten routes end `done`, with no `CRASH` and no `FATAL`. The Switch
computes the x86-64 Linux build's game on every compared tick of all ten,
but for one word that holds the screen's depth. They are not byte-identical
to the stored references, for two measured reasons that are the device's.**

- **The install** on the Switch is `orig6`'s: sha256-identical on all 6,702
  files. The references are the desktop's `win64-narrow`
  (`SHA256SUMS` passes; the laptop's `linux-narrow`, which section 2 names,
  was not reachable). Settings as theirs: `BOF3X_OPT=none
  BOF3X_LAYERING=0 BOF3X_SCALE=2`, the 179 skip ranges, no language overlay.
- **Against `win64-narrow`:** every route differs on the same four pages
  from tick 0 to the end, and on nothing else.
  - `0x66B000`, `0x7C9000`, `0x7DE000`: **the scale.** The Android window
    is the whole 1280 x 720 screen, so the render target's k is 3 (the log:
    "DIV-0036 scale 3 for the windowed client 1280 x 720"); `BOF3X_SCALE=2`
    cannot hold there. The x86-64 Linux ELF (the WSL, `83924059`, the same
    install) run with `BOF3X_SCALE=3` shows exactly these three pages
    against the references on every route; at k 2 it is identical to them
    (`field_menu`, 1,409 ticks).
  - `0x939000`: **`Desktop_Bpp` `0x939A2C`**, 16 on the Switch (the display
    mode's format has 2 bytes a pixel) and 32 on the desktops.
    `statehash_explain.py` names that one byte at ticks 100 and 1000.
    `magic_080.cpp:737` writes it, nothing of ours reads it, and
    `snapshot.cpp:283` already treats it as the machine's. It is not in the
    skip list.
- **Against the x86-64 Linux ELF at k 3:** identical on every compared tick
  of all ten routes but `0x939000` (checked again by the coordinator on
  `field_menu`, `whelpBoss` and `shop`). `shop`'s jingle window
  (`state-hash.md` 6) falls on the Switch where the Windows reference has
  it; the WSL run is the one that places it otherwise (from tick 2713).
- **Repeatable:** two `field_menu` runs on the Switch are identical on all
  1,473 ticks.

| Route | Ticks compared | Time on the Switch | Peak RSS |
|---|---|---|---|
| field_menu | 1,409 | 61 s | 241 MB |
| menu_screens | 1,729 | 71 s | 243 MB |
| combat | 2,625 | 102 s | 244 MB |
| shop | 3,137 | 122 s | 244 MB |
| dragonTransform | 4,289 | 161 s | 245 MB |
| cutsceneAndNue | 7,425 | 259 s | 253 MB |
| whelpBoss | 13,121 | 458 s | 246 MB |
| worldMapAndAreaTransition | 2,113 | 87 s | 245 MB |
| caughFish | 3,841 | 144 s | 250 MB |
| masterAndManillo | 5,505 | 199 s | 254 MB |

The ten took 27.7 minutes, at the game's own 30 frames a second.
`BOF3X_FRAME_MS=1` (no pacing) gives the same hash on `field_menu` in 42 s
against 61 s, with 54 `DIV-0034` lines; not tried on the other routes.

**Answered 2026-12-07 (the owner: "Yes, accept it"):** proof 1 on Android is the
signature below (three scale pages and `Desktop_Bpp`) against the stored
references, and identity with an x86-64 build run at k 3 on the same
install. Proof 1 has passed on the Switch on those terms. As asked:
**how proof 1 is judged on Android.** The device forces k 3
and a 16-bit screen whatever it is compared with. *Recommended:* accept the
signature (three scale pages and `Desktop_Bpp`) and hold Android to an
x86-64 build run at k 3 on the same install, as here. The other roads: an
Android-only change that takes the target's k from `BOF3X_SCALE` (it
changes the picture path, so a ledger entry); or `Desktop_Bpp` in the skip
list (it changes the list's hash and so ends the two kept reference sets).

**Not verified:** a compare at k 2, which the device cannot run; what the
three scale pages may hide on themselves beyond what the k 3 run shows;
`Desktop_Bpp` at ticks other than 100 and 1000; the laptop's
`linux-narrow`; a rebuild of the APK at the round's tip. New in the log on
Android: `SDL_SetWindowAspectRatio: That operation is not supported`. Still
open in this wave: proof 2 (takes across), proof 5 (the owner plays), the
release-signed APK and the player's page. *Proof 2 closed: 13. The rest:
15.*

## 13. Wave N3, proof 2: the takes across (2026-12-07)

The x86-64 Linux build at `02bfc3ab` (the WSL, no Direct3D 11) and the
Switch's APK (`3fd663a0`, equal code). No commit: no code change was needed.
The ARM64 round's method: `quick_<route>.txt` (F6 writes `BISLPS10.DAT`, F7
300 frames later in the same process), `quick_<route>_cross.txt` in a second
process with the other side's file, `tools/quicksave_check.py cross`.
`orig6`'s conditions on both sides, Linux at `BOF3X_SCALE=3`.

**Proof 2 passes both ways at two take points.** Each side's take loads in
the other by name ("restored PORTABLE": the build ids differ; the 10,088
bound addresses and their hash agree), and the run goes on equal to the
other side's live run but `Desktop_Bpp` (page `0x939000`, as proof 1), and
equal to its own side's live run on every tick.

| Direction | Take point | Against the other side's live run | Against its own side's live run |
|---|---|---|---|
| Linux to the Switch | `combat`, F6 at 900 (a battle) | 1,715 ticks, `0x939000` alone | equal, 1,792 ticks |
| The Switch to Linux | the same | 1,717 ticks, `0x939000` alone | equal, 1,715 ticks |
| Linux to the Switch | `worldMapAndAreaTransition`, F6 at 595 (the field) | 1,544 ticks, `0x939000` alone | equal, 1,600 ticks |
| The Switch to Linux | the same | 1,547 ticks, `0x939000` alone | equal, 1,544 ticks |
| Linux at k 2 to the Switch at k 3 | `combat`, 900 | (k differs) | equal, 1,792 ticks |

The coordinator ran `quicksave_check.py cross` again on one row of each
direction with the same result. As for proof 1, the runners are scratch
scripts, not committed: `D:\bof3x-runs\android\n2-scratch\n3\qs\run2.sh`
(the Switch's side) and `wsl_qs.sh` beside it (the Linux side).

- **The exact load in one process runs on the Switch** (`quicksave_check.py
  inproc`: the 300 ticks after the restore equal the 300 after the take, on
  both routes). So the placed stack as a thread (11.2) holds through the
  restore of the tasks' stacks.
- The scale's words and `Desktop_Bpp` are the loading process's, not the
  take's: the k 2 take loaded at k 3 equals the k 3 run.
- A take is `<home>/game/BISLPS10.DAT`.
- **No recipe makes a take that is not portable today:** the field menu
  open, and `masterAndManillo` at 3297, are both written portable now. The
  refusal's sentence was seen through other settings instead
  (`BOF3X_DESERT_FAERIE=1`): "Quickload refused: other settings
  (desert-faerie) - use F5 to load the save in it", and the run went on.

**Not verified:** a take that is not portable, in the app; whether a pad
reaches F5's menu on Android; a Switch take loaded on Linux at k 2; a third
take point; an APK rebuilt at the round's tip. *All still open: 15.*

## 14. Wave N3: the import, the bars, the app id, the release key (2026-12-08)

Unit N3-i (`060fbd1e`, `67d5a26b`; Java, Gradle and strings alone, so no
desktop or Linux object moves) and the coordinator's signing commit
(`a3395933`). The owner's calls are in section 6 (call 3 changed, call 5
answered).

### 14.1 The first-start import

The game's app is **`io.github.kerokline.bof3x`**. A start from the icon
with no install shows a screen of `Bof3xActivity` before `SDL_main`
(`Bof3xImport.java`; its text is `res/values/strings.xml`, in Simplified
Technical English):

- **Pick:** Android's own folder picker (`ACTION_OPEN_DOCUMENT_TREE`). No
  permission is asked and the manifest gains none.
- **Check:** the start's own rule, `game/DAT` a folder and
  `cache/manifest.toml` a file, stated once in Java. A wrong folder gets one
  sentence that names what is missing, and the folder one level up names the
  install folder in it. The free space is checked against the tree's size
  plus 64 MB.
- **Copy:** through `ContentResolver` streams on a worker thread into
  `<home>/.bof3x-import`, each file synced and its length checked, the
  screen kept on, files and bytes shown. The copy goes on in the background
  (Home). If the process ends, the next start deletes `.bof3x-import` and
  asks again.
- **Into place:** nothing of the home's is deleted. What the copy replaces
  moves to `<home>/before-import-<date>-<time>`, the copy's entries move in
  with `game/` last, and the player's own files of the old `game/` (the
  save slots `BISLPS00..0F.DAT`, the quicksaves `BISLPS10..1F.DAT`,
  `BOF3.CFG`) are copied into the new `game/` where the picked install has
  no file of that name. The finished sentence says what was moved and
  copied, and that the source folder can be deleted.
- **Then the game starts** in the same launch. With an install present
  nothing shows. A start with a run file (`bof3x.run`) never shows the
  screen: with no install it stops with the start's sentence and exit file
  3, as before, so a harness never waits on a screen.
- **The pad:** A presses the focused button, B is Back, the d-pad moves the
  focus.
- The rule cannot be asked of the native `AndroidNoInstall()` before
  `SDL_main`: `os::IsDirectory` reads `BOF3X_CASECHECK` and the
  environment's guard (10.1) stops the process. Measured; that is why the
  rule is in Java.

**As run.** The emulator and the Switch, driven by `adb` key events on our
screen and taps in the system's picker: the first screen, both wrong-folder
sentences, the progress, a copy of the 1.1 GB install (6,703 files) whose
sha256 list equals the source's on both devices, the title after it, a
second start straight into the game, a copy cut by a force-stop cleaned up
at the next start, a copy that finished behind Home, and the harness road
(a self-test through a run file: exit file 0). The copy took 47 s to 179 s
in the emulator (its disk varies) and **4 min 45 s on the Switch** (4.3
MB/s; the cause of the pace is not found; each file is synced). A home with
`game/` holding save files and no `cache/` (the emulator, test files of
random bytes): after the import the saves are in the new `game/` and in the
`before-import` folder with the same sha256, and the install's own
`BOF3.CFG` is the one in `game/`.

**The Switch now holds** `io.github.kerokline.bof3x` (a debug-signed APK of
`67d5a26b`, with an install made by the import) and, untouched, the old
`org.bof3x.tmp.game` with wave N2's install (1.1 GB): the owner's to remove.
*(Overtaken: 14.5.)*

### 14.2 The system bars

SDL's window-style requests are replaced in `Bof3xActivity.sendCommand` by a
hide of the status and navigation bars (API 30 and up:
`WindowInsetsController`; API 26 to 29: the immersive sticky flags), applied
again on resume and on a focus gain. `dumpsys window` shows both bars not
visible during the title on both devices. **A second finding, fixed:** after
any key press Android drew its default focus highlight round SDL's surface,
a 2 px frame over the whole game; it is turned off on that surface. The
probe flavours run with the bars hidden as well. 11.4's first item is closed.

### 14.3 The release key

`android/app/build.gradle` signs a release build with the key named by
`BOF3X_ANDROID_KEYSTORE`, `_KEYSTORE_PASSWORD`, `_KEY_ALIAS` and
`_KEY_PASSWORD`, and stops by name without them; `versionCode` and
`versionName` are properties. `release.yml`'s job `android` runs after
`publish` and is needed by nothing: it writes the keystore from the
repository's secret, builds `assembleGameRelease` (versionCode the commit
count, versionName the tag or `latest-<commit>`), checks and attests the
APK, and uploads `bof3x-<tag>-android.apk` to the tag's draft or to
`latest`. Without the secrets it makes no APK and says so. Built on the
desktop with a throwaway key (deleted after): `apksigner` names that key,
the package is `io.github.kerokline.bof3x`, `check_apk.sh` passes.

### 14.5 Two apps side by side, and the system bars' setting (`ad8d08e6`)

The owner, 2026-12-08: the debug and the release builds stay side by side
under their own names, and a switch shows or hides the system bars.

- **Two apps.** The release build is `io.github.kerokline.bof3x`. The debug
  build of the game is `io.github.kerokline.bof3x.debug`, named "bof3x
  (debug)" (the probes keep `org.bof3x.tmp.*`). Each has its own home
  (`Android/data/<id>/files`; read from the log on both devices). A harness
  runs the debug build.
- **The bars.** Hidden by default. `android_bars=1` in the home's
  `bof3x.ini` (`src/launcher/config.cpp`, under `__ANDROID__` alone), or
  `BOF3X_ANDROID_BARS=1` in a run file, shows them, and the game fits
  between them: on the Switch the client is 1280 x 650 and the scale goes
  from 3 to 2 (target 640 x 480); in the emulator from 4 to 3. On Android 15
  an app is edge to edge, so the content is padded by the bars' insets while
  they show; checked by a capture on both devices.
- **The settings screen** (`Bof3xSettings.java`, one switch, pad and
  touch): from the import screen's Settings button, and from the "Settings"
  shortcut of a long press on the app's icon (a static shortcut, so it is
  there with no install too, and then its button leads to the import). It
  writes its own line of `bof3x.ini` and keeps every other line byte for
  byte. A harness start shows no screen.
- **A side effect, measured:** with no ini the start takes the display mode
  from `game/BOF3.CFG`; an ini made by the switch stops that, and the mode is
  the default (the log's "windowed" becomes "borderless"). The client size,
  the scale and the target did not change in the emulator.
- **The Switch now holds** `io.github.kerokline.bof3x.debug` with an install
  made by the import (266.7 s), and the three probe apps. The old
  `org.bof3x.tmp.game` and the debug-signed app under the release id are
  removed (the owner's word; neither held a save).
- `codegen_same`: i686 1,149 objects, x86-64 21,714 functions, 0 differ. The
  32 `python tools/...` steps pass on the merge.
- **Lint** (`lintGameDebug`, the coordinator, 2026-12-08): one `NewApi`
  finding, `InputDevice#isExternal` (API 29) in SDL's own
  `SDLGenericMotionListener_API29`, a class SDL uses from API 29 alone. No
  finding in our Java. The native side is compiled for API 26, which refuses
  a newer function (9.3).
  *Since 2026-12-09 a release build runs no lint (`checkReleaseBuilds
  false`, `android/app/build.gradle`): `lintVital`'s libraries are in no
  debug build's downloads, so the Gradle cache did not hold them, and Maven
  Central answered 429 for them in release run 48369626703. The task list
  of `assembleGameRelease --dry-run` loses the four `lintVital` tasks and
  `extractProguardFiles` and no other (58 tasks to 53). Lint by hand is
  `lintGameDebug`.*
- **Not verified:** the bars on Android 8 to 10; a release-signed APK beside
  the debug one on one device; the picture on Android 8.0 (14.6). *The bars:
  14.6 and 14.7 (the emulator); the picture on 8.0: 14.6 (no Vulkan in that
  image). The release-signed APK: 15.*

### 14.6 Android 8.0 (API 26), the least version, in the emulator (`ec5a422d`)

The emulator device `bof3x26` (`google_apis` x86-64, installed 2026-12-08 at
the owner's word), the debug APK. **Everything but the picture works; the
game does not draw there, because that emulator image has no Vulkan
driver.**

| Step | Result |
|---|---|
| Install, the import screen | Pass |
| The bars hidden (the legacy immersive flags of API 26 to 29) | Pass: `vsysui=0x1706`, surface 1080 x 1920. Android 8 shows its own "Viewing full screen" notice once |
| The bars shown | Pass: the window keeps the content clear itself on API 26 (frame `[0,0][1080,1794]`) |
| The import through 8.0's picker | Pass: 6,703 files in 38.8 s, the sha256 list equal to the source's. The picker opens on Recent, lists Downloads alone, its button is SELECT, and it asks for no access |
| The fence, the first log lines | Pass: the three ranges reserved, 100 % each |
| The self-tests through a run file | **Failed, fixed:** Android 8.0 starts an app with no `TMPDIR`, and the snapshot self-test stopped at `/data/local/tmp` (error 13). The activity now sets `TMPDIR` to the app's cache folder when the system gave none. Exit file 0 |
| The renderer | **Stops:** `render (SDL GPU): no device (vulkan: SDL_HINT_GPU_DRIVER vulkan unsupported!)`, with `-gpu host` and with `swiftshader_indirect`. `pm list features` has no Vulkan entry and `/vendor/lib64/hw` holds no Vulkan driver: the image's limit |
| The title, a pause and a resume | Not reached |
| A missing symbol or Java call at load | None in logcat |

A second fix of the same commit: the settings screen's switch was not drawn
at all (no thumb, no track), on API 26 and on the Switch; it now takes the
device's default theme.

**What follows.** The game's one renderer on Android is SDL's GPU API on
Vulkan, so a device with no Vulkan driver cannot draw the game whatever its
Android version. A device below API 35 that has Vulkan is not measured.
*(14.7: the Android 10 emulator.)*
The `Fatal`'s sentence there is 14.7's. On a player's start a `Fatal` shows SDL's message box and the
process waits for OK.

### 14.7 Android 10 (API 29), the supported floor, in the emulator; the no-Vulkan sentence (`d25636bf`)

The emulator device `bof3x29` (`google_apis` x86-64, installed 2026-12-08 at
the owner's word), `-gpu host`, the debug APK. **The game runs on Android 10
as it does on the Switch.**

- **Vulkan:** the guest has Vulkan 1.1 (`vulkan.ranchu.so`,
  `android.hardware.vulkan.version=4198400`), where the 8.0 image has no
  driver.
- **The app's own screens:** the import through API 29's picker (it opens in
  Downloads and asks ALLOW after the pick), 6,703 files in 29 s with the
  sha256 list equal; the bars hidden by the legacy flags and shown through
  the settings screen (client 1794 x 1017 between them, scale 4 kept).
  Android 10 sets no `TMPDIR`, as 8.0 does not; the app sets it.
- **The game:** the self-tests (exit file 0); the title, by the game's own
  frame; `render: SDL GPU driver vulkan`, present mode mailbox, window
  1920 x 1080, target 1280 x 960, scale 4; the sound stream open and mixing;
  `field_menu` with its recipe save to `done` (1,454 frames, no `FATAL`, no
  `CRASH`, peak RSS 151 MB).
- **A pause with the game itself** (DIV-0254's "not verified", now run): at
  the title, Home and back. The log: `app_life:
  SDL_EVENT_WILL_ENTER_BACKGROUND: the clock stopped`, no line for the 6 s
  away, then `render: the window claimed again after a pause (1 since the
  start)`, and the capture after it is the title.
- SDL's GPU warnings there (`SDL_LOGGING=gpu=warn`): `VK_EXT_debug_utils is
  not supported`, `Out of BAR memory, allocating uniform buffers on
  host-local memory`, `Opaque presentation unsupported`. The picture is
  right.
- `-gpu swiftshader_indirect` gives the guest Vulkan too, but the emulator
  stops answering about 30 s after the game's start, as on API 35 (11.3).

**The no-Vulkan sentence** (the owner, 2026-12-08: "let's add a note about
needing vulkan on android devices without it"). On Android the `Fatal` of
`render_sdlgpu.cpp`'s `CreateDevice` now reads: "The game cannot start on
this device. The device has no Vulkan driver that the game can use, and the
game needs Vulkan to show its picture. Devices with Android 10 or later and
a 64-bit processor have a Vulkan driver. Some older devices do not have
one.", with SDL's own reason after it in brackets. Read in SDL's message box
on the Android 8.0 image; OK ends the process. The desktop sentence is as it
was: `codegen_same` i686 1,149 objects and x86-64 21,714 functions, 0
differ.

*The sentence was changed on 2026-12-23 (section 16): it named a missing
driver to a player whose driver was there.*

**For the player's page:** "The app needs Android 10 or later on a device
with a 64-bit processor. The device must have a Vulkan graphics driver:
devices with Android 10 or later have one, and some older devices do not."

**Not verified:** a real device between Android 10 and 14; the pace on
Android 10; a pad on the 8.0 and 10 images (taps alone); a pause during a
movie; translucent drawing under the "opaque presentation" warning beyond
the title and the field menu's run. *All still open: 15.*

### 14.4 Not verified

Written after 14.3 and before 14.5 to 14.7, which is why it comes last.
What is still open is in section 15.

- ~~The job `android` of `release.yml` has never run, and the owner's key
  has signed nothing.~~ *Run and signed on 2026-12-08: 14.9.*
- A release-signed APK started on a device (the debug-signed one is what
  ran). *Installed and started on the Switch, with no install in it: 14.9.*
- The Joy-Cons on the import screen: every press was an `adb` key event.
- The paths made to fail: storage full, access taken back, a file that
  cannot be read, a cut during the move into place.
- The bars on API 26 to 29 and on a screen with a cutout; a swipe that shows
  the bars for a moment during play. *API 26 and 29 in the emulator: 14.6,
  14.7.*
- Saves carried through an import on the Switch (the emulator alone).
- An install folder that also holds the launcher's Windows files: it is
  copied whole.

### 14.8 The owner's two tests: a pause in the intro movie, the ending's music and save (`e75b0097`)

Unit N3-i again, over `adb`, the Switch awake and untouched, 2026-12-08.

**A pause during the intro movie: a defect, found and fixed.** `CAPCOM.AVI`
(112 frames, 7.47 s) is the one movie a cold start plays. Home 3.6 s into
it and the app again after 11 s: the movie ended at once and the game went
on to its opening and the title, with no crash ("skipped after 14.48 s, 54
of 112 frames shown" on the Switch; "skipped after 13.27 s, 45 of 112" in
the API 35 emulator). The cause: the movie loop is paced on `os::Counter`,
the pause stops the game's thread inside the loop's `SDL_PumpEvents`, and
the counter goes on through the wait. DIV-0049's activation pause does not
catch it: the focus events come after the wait, and with DIV-0033's run
unfocused the movie ignores them. The fix (`battle_menu_win.cpp`, Android
only): an SDL event watch for the length of the movie pauses the movie at
`SDL_EVENT_WILL_ENTER_BACKGROUND` and resumes it at
`SDL_EVENT_DID_ENTER_FOREGROUND`; the watch failing to register is a
`Fatal`. It is part of DIV-0254.

| Device | Step | Log |
|---|---|---|
| Switch | Home, back after 10 s | "the movie holds at frame 56", "goes on at frame 56 after 10.96 s held", "ended after 7.53 s, 112 of 112 frames shown" |
| API 35 emulator | Home, back | holds at frame 43, goes on after 10.28 s, "ended after 7.54 s, 112 of 112" |
| API 35 emulator | the screen off, then on | holds at frame 45, goes on after 9.76 s, "ended after 7.53 s, 112 of 112" |

A capture 1.5 s after each return shows a frame of the movie, and one 25 s
after it the title. No `FATAL`, no `CRASH`. Gates: `codegen_same` i686 0 of
1,149 objects differ, x86-64 by function 0 of 21,714; the Python checks 0
failed; `check_apk` and `android_init_order` pass on both ABIs.

**The ending's music and save: no problem found.** `tools/recipes/goodEnding.txt`
(37,203 recipe frames) from the recipe save `preMyriaFight`, at the game's
own pace, the player's defaults (preset recommended), `en-US`, the point
filter, `BOF3X_MUSIC_LOG=1`, on the Switch and the API 35 emulator at the
same time.

| | Switch (arm64) | Emulator (x86-64) |
|---|---|---|
| End | the recipe's F9 at frame 37,202, 1,256 s, no `FATAL`, no `CRASH` | the same frame, 1,251 s, none |
| Peak RSS | 286 MB | 224 MB |
| Music | sequenced, from the cache; the same order of tracks on both; the staff roll's stream played to its end; no line with an error, a fail or an underrun; 1,241.4 s mixed | the same |
| The clear save | written at frame 37,029 to slot 0, 4,784 bytes, the game's checksum at `+0x70` correct | written at the same frame; **the same sha256 as the Switch's** |

The two music logs differ by 2 frames from the stop after the staff roll
on (frame 33,237 against 33,239): the roll waits on the sound's own clock.
The written saves were deleted from both devices after the check.

**Not verified:** the sound of either test by ear (whether the movie's
sound comes back in step with its picture; how the staff roll and the last
track sound): the owner's, with proof 5. The ending against a desktop
x86-64 run (the two Android architectures agree on the save, byte for
byte). A pause in a movie other than `CAPCOM.AVI`. A pause during the
ending.

### 14.9 The release job's first run, and the owner's key's first signature (2026-12-08)

PR #335 merged to `main` as `0f663835` on the owner's word (15), and
`release.yml` ran on that push (run 48104996189): all four jobs passed, the
new job `android` among them.

- **The APK:** `bof3x-latest-android.apk` on the release `latest`,
  34,587,058 bytes, sha256
  `e7c929cbfb135e06fd32050472a6e230e8d95923bcdff4ec790e1914c6af86f0`, with
  an attestation for that digest. versionCode 6289 (the commit count),
  versionName `latest-0f663835`.
- **The job's own check:** `check_apk.sh` passes (both ABIs, 16 KB pages,
  `zipalign`), and `apksigner` names the signer: "CN=Kevin.Kline,
  OU=KeroWare, O=KeroWare, L=Cary, ST=North Carolina, C=US", certificate
  SHA-256 `4ee8d17a7b0eca5c496b05efd674053138fee0977997f5a8465167fdb2fdff01`.
  That digest is the key every later release must show.
- **On the Switch:** the downloaded file has the same sha256. `adb install`
  succeeds beside the debug app: `io.github.kerokline.bof3x` (versionCode
  6289, no `DEBUGGABLE` flag) and `io.github.kerokline.bof3x.debug`. A start
  of the release app shows its activity in front and the import's line "no
  install in the home"; it was then stopped. It holds no install.

**Not verified:** the release app with an install (the import, the game,
a route); the certificate digest against the owner's own keystore (the
owner's to read with `keytool -list -v`); `gh attestation verify` printed
no line that was read here; a tag's run (the draft road), which this push
does not take; an upgrade from one release-signed APK to the next.

### 14.10 The save door in the manifest (RecompLauncher round, unit L2-s, 2026-12-14)

The game's flavour's manifest (`android/app/src/game/AndroidManifest.xml`)
gains, for RecompLauncher's Android cloud saves:

- a **provider**, `org.bof3x.app.Bof3xSaveDoor`, authority
  `${applicationId}.recompsaves` (`io.github.kerokline.bof3x.recompsaves`;
  the debug build's `io.github.kerokline.bof3x.debug.recompsaves`, read
  from both APKs with `aapt2`), `exported` true with no permission and
  `grantUriPermissions` false. The door checks each caller itself and
  answers RecompLauncher alone; it serves the sixteen save files of
  `game/` and nothing else;
- a **`<queries>`** entry for the package `com.recomplauncher.app`, so the
  door can read RecompLauncher's certificate on Android 11 and later.

No permission is added. The probes' flavours do not register the provider.
`Bof3xActivity` tells the door when it starts and stops (the door refuses
changes while it is started; DIV-0259). Each build type has its own
`Bof3xDoorCallers` (`src/debug`, `src/release`); the debug build type has a
`BuildConfig` field `DOOR_TEST_CALLER`, empty unless the build is given
`-Pbof3x.doorTestCaller`. `assembleDebug` also builds the door's test caller,
`android/doorcaller` (its own APK, `org.bof3x.tmp.doorcaller`, no native
code); `assembleGameRelease` does not. The protocol, the design and the
tests: [`android-save-door.md`](android-save-door.md) section 7.

## 15. What the round still owes (2026-12-08)

The one list of what is open, made from section 7, 8.6 and the "not
verified" and "open" lists of sections 9 to 14, de-duplicated. Each item
names where it was found; an item a later section closed is struck in its
own list with a note in place and is not here. Read on 2026-12-08 at
`f50ad5cb`, against `git`, `gh` and the files named.

**The owner's word, 2026-12-08: the PR merges before the live test.** "Lets merge the PR pre live testing - That
will trigger the CI, so we can make sure the latest build deploys / has the signing, right? Then, I'll get
achievements added, and can batch test them all together for beta.3." So the round's branch goes to `main` with
proof 5 open, the release job's first run follows that merge, and the owner's play is batched with the achievements
work before `beta.3`. The round stays IN PROGRESS until proof 5. The owner named two tests for that batch, run
over `adb` the same day (14.8): a pause (Home, then the app again) during the intro movie, which found a defect that
is fixed, and the ending's music and save through the Myria fight's route, which found none. What is left of both is
the sound by ear.

### 15.1 The five proofs of section 2

1. **The ten routes: passed** on the Switch on the terms the owner accepted
   on 2026-12-07 (12): the three scale pages and `Desktop_Bpp` against the
   stored references, and identity with the x86-64 Linux build run at k 3
   on the same install. Not shown: a compare at k 2 (the device cannot run
   it), the laptop's `linux-narrow` references (not reachable; the
   desktop's `win64-narrow` stood in), and an APK of the round's tip (the
   routes ran on `3fd663a0`'s APK; Java and native code changed after it,
   14.1 to 14.7).
2. **The takes across: passed** both ways at two take points (13).
3. **The other builds do not move: shown in part.** Shown: `codegen_same`
   0 differ for i686 (1,149 objects) and the based x86-64 build (by
   function; 21,714 at the last merges) at each wave's merges (10, 11.1,
   14.5, 14.7), and for Linux x86-64 at waves N0 and N1 (9.1, 10); CI's
   `linux-x86_64` and `linux-aarch64` jobs build, pass `linux_tree.py
   --check` and the self-test that needs no game data on PR #335's pushes
   (run 48081059064 at `423659fb`, 2026-12-08: every job passed). Not shown:
   `BOF3X_SHADOW='*'` (no run of it is recorded in this round); the desktop
   builds' self-tests with game data at the tip (not recorded); the Linux
   objects after wave N1 (11.1: not built in the WSL in N2; of the
   changes since N1's merge that the Linux builds compile, all are under
   `__ANDROID__` but an include line in `mp3.cpp`, a comment in
   `os/placed.h` and DIV-0254's row in `ledger_registry.h`, read in `git
   diff 4db083a6 f50ad5cb -- src`; CI compiles them, no compare was made);
   the x86-64 and aarch64 Linux builds' ten routes at the tip
   against their references (the x86-64 ELF ran at the base `83924059` for
   12 and at `02bfc3ab` for two routes' takes in 13; the aarch64 build ran
   nothing in this round).
4. **The compile list and the CI APK: shown in part.** Shown: the list is
   committed (`analysis/linux_tree_android_aarch64.tsv`) and its `--check`
   passes on the desktop (9, 10); `build.yml`'s `android` job builds the
   debug APKs of all six flavours, the game's included, checks them with
   `android/check_apk.sh` and keeps them for 14 days (run 48081059064's job
   log: `app-game-debug.apk`, 34,602,796 bytes; artefact
   `bof3x-android-<sha>`). Not shown: the list's `--check` in any CI job
   (grep of `.github/`, 2026-12-08). The release-signed APK is shown since
   14.9.
5. **The owner's play: not done.** So the round cannot close.

### 15.2 Needs the owner

- **Proof 5:** the owner starts the game on the Switch from an install,
  with the attached controls, through a save, a battle, an area change and
  a movie, and the app survives Home and a return (2). With it, what only
  a person can give: the sound heard (11.3), a Joy-Con press in the app,
  on the import screen and in the game (10.1, 11.3, 14.4: every press so
  far was an `adb` key event), ZR pressed again (9.2, 10.1), whether a pad
  reaches F5's menu (13), the game's own Config swap screen tried as the
  remap (10.2, 11.4), and the picture in scenes with heavy transparency
  under the "Opaque presentation unsupported" warning (9.1, 11.3, 14.7).
- **The release app on the Switch** (14.9: installed beside the debug one,
  with no install in it): the owner's import into it and a play of it, with
  proof 5. The certificate's SHA-256 of 14.9 against the owner's keystore.
- **The three probe apps on the Switch** (`org.bof3x.probe`,
  `org.bof3x.tmp.gpupadprobe`, `org.bof3x.tmp.applifeprobe`; `pm list
  packages`, 2026-12-08): the owner's to remove.
- **A real device between Android 10 and 14, and one below 10 that has
  Vulkan** (14.6, 14.7: both were emulator images). The tester of
  discussion #291 (an AYN Odin 2 Portal) is the first offer, when there is
  an APK to give (3, wave N3).
- **The player's page** (3, wave N3): its place and text for the owner to
  accept; not in the tree. And the release routine's Android lines in
  [`releases/README.md`](releases/README.md) (3).

### 15.3 Can be done without the owner

On the Switch, when it is free and awake (the owner's leave of 12), or on
the desktop, the WSL and the laptop:

- **The ten routes under `BOF3X_D3D11=OFF` on Linux against the Linux
  references** (N0-d, 9.1; the script is `n0d-scratch\routes_no_d3d11.sh`,
  the references are on the laptop).
- **CI:** no job builds `BOF3X_D3D11=OFF` (`linux-build.sh check` still
  requires DXVK's libraries, 9.1) and none runs the Android list's `--check`
  (9.1, 10.4; N0-b's job is the place).
- **`tools/input_run.py` has no Android host:** the routes and the takes
  ran from scratch scripts (12, 13).
- **`tools/probes/ownstack_probe.cpp`'s placed-overflow case** no longer
  matches Android's placed stack (11.2).
- **The routes and the takes again with an APK of the round's tip** (12,
  13); one frame of each route against the Linux build's (3, wave N3);
  `Desktop_Bpp` at ticks other than 100 and 1000 (12); a Switch take
  loaded on Linux at k 2, a third take point, a take that is not portable
  in the app (13).
- **A pause on the Switch in play** (14.7 ran it at the title in the
  Android 10 emulator; 14.8 ran it in the intro movie on the Switch), and a
  pause in a movie other than `CAPCOM.AVI` and during the ending (14.8).
- **The import:** its failure paths (storage full, access taken back, a
  file that cannot be read, a cut during the move into place; 14.4); saves
  carried through an import on the Switch (14.4); the slow copy on the
  Switch, 4 min 45 s at 4.3 MB/s, cause not found (14.1); an install folder
  that holds the launcher's Windows files is copied whole (14.4).
- **The bars** on a screen with a cutout, and a swipe that shows them for a
  moment during play (14.4).
- **SDL's touch-to-mouse** is on (10.1); not looked at.
- The 1 s that `onDestroy` gives against the game's end path (10.1).
- The `quit` step's exit code against the desktop's (11.4).
- The pace on Android 10, and a pad on the API 26 and 29 images (14.7).
- `SDL_SetWindowAspectRatio: That operation is not supported` in the log
  (12): not looked at.
- **The emulator's `swiftshader_indirect`** ends or hangs the emulator at
  the first movie's draw (11.3, 14.7); the runs use `-gpu host`. The cause
  is not looked for.
- Readings left from N0-s (8.6): bionic's `setenv` beside SDL's threads; a
  relative `cache=` in a copied `bof3x.ini`.

### 15.4 Deferred, with a pointer

- **Whether Linux moves to the new stack switch** (`Bof3Os_StackSwitch`) or
  keeps `ucontext`: a later choice (10.1, N1-u).
- **The physical bindings have no road on the device** but `bof3x.ini` and
  a run file; the game's own Config swap screen is the remap (the owner's
  call, 10.2; 11.4). A bindings page on the device is not planned.
- **Less fence protection on Android** (three word ranges, 10.1 N1-f): the
  ten routes show no stray pointer (12); a pointer outside the ranges is
  still not caught.
- **The install made on the device** (4; IDEAS I40), and so section 7's
  comparison of a copied install with one made there.
- **The launcher's pages on the device** (call 4; section 7's 2D renderer
  row).
- **A device with no Vulkan driver** stops with one sentence (14.7); a
  software renderer would widen the devices (call 9).
- **The 16 KB-page emulator image** with the game (1.2).
- **Touch, phones, a store listing, OpenGL ES, Winlator** (4).

## 16. A Mali-G57 refused for a feature the game does not use (issue 407, 2026-12-23)

**The report:** a Blackview MEGA 8 (Unisoc T620, Mali-G57, Android 15) stops
at the start with the no-Vulkan sentence of 14.7; SDL's reason is `vulkan:
SDL_HINT_GPU_DRIVER vulkan unsupported!`.

**The cause, as far as it can be read without the device.** SDL 3.4.16 asks
four optional features of every Vulkan device unless the caller declines
each, and passes over a device without one
([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md), "What SDL's Vulkan
driver asks of a device"). The game declined `depthClamp` alone.
`vulkan.gpuinfo.org`'s Android lists, read on 2026-12-23, for
`shaderClipDistance`: 1,507 of 3,767 reports lack it, and all 458 of the
Mali-G57 are among them, none among those that have it. No Mali-G57 report
lacks `samplerAnisotropy`, `drawIndirectFirstInstance`, `imageCubeArray` or
`sampleRateShading`. The T620 tablet itself was not found in the lists.

**The change:** all four are declined, in one list for the game and the
launcher's question (`src/render/sdlgpu_ask.h`); the three probes likewise.
The backend uses none: its SPIR-V declares the capabilities `Shader` and
`ImageQuery` only, no draw is indirect, and no sampler enables anisotropy.
The sentence on Android now reads: "The game cannot start on this device.
The game needs Vulkan to show its picture. This device has no Vulkan driver,
or its driver does not have a function that the game needs.", with SDL's
reason after it.

**Checked, 2026-12-23, Windows, the 32-bit build, a GeForce RTX 3060 Ti:**

- With a Vulkan layer that answers `shaderClipDistance` false, the build
  before the change stops with the report's own `vulkan unsupported!`, and
  the build with it plays the `config_screen` recipe to its end.
- `config_screen` (8 frames) and `combat` (4) under Vulkan: every frame equal
  to the build before the change. `config_screen` under Direct3D 12 equals
  Vulkan's.
- The Android debug APKs build and pass `android/check_apk.sh`. In the API 35
  emulator (the same card, no feature hidden) the GPU probe makes the device
  with all four declined. The game itself was not run on Android.

**Not checked:** a Mali-G57 device; the tester's answer on the issue is what
confirms the cause and shows whether anything after the device's creation
stops there.
