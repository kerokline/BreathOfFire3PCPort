# The SDL GPU backend, stages S4 and S5: a round, staged (IDEAS I63)

**Status: IN PROGRESS, 2026-11-30. S4's build and launcher groups (4A, 4B)
are built on the owner's word of the same day, with the ledger entry
(DIV-0251) and the docs of 4D, on branch `feat/sdl-gpu-s4-launcher`: section
2a is what was built and measured. The proposals of calls 1 to 5 were built
as proposed, and the owner kept them (section 6, answered the same day).
The build is in the owner's play folder for a look before S4 is closed. Of S4, 4C (the comparison
on the release's builds) is run on Windows (2a: the shots and the state
hash through the key, equal to S3's) and on Linux (2c, the laptop); **what PR 306 listed as not verified is run on the desktop, 2026-12-01 (2d)**; some of 4M is still not run. S5 is staged and not
launched.** Staged at `main` `3cfbe61d`. Asked by the owner the same day, after PR 302 merged stages S1 to S3
([`sdl-gpu-round.md`](sdl-gpu-round.md)): a round doc for S4 (the player's
setting) and S5 (the systems that need this backend). Section 1 is read from
the tree and cites its lines; sections 2 to 5 are a plan and have run
nowhere; section 6 is the owner's calls, answered 2026-11-30; section 7 lists what
is not checked. Statements made from memory are named as such where they
stand.

## 0. What the two stages are, and how they differ

`sdl-gpu-round.md` section 6 has them as two rows:

| Stage | What | What it waits for |
|---|---|---|
| S4 | A setting in the launcher, its ledger entry, and which backend is the default where | the owner's calls (section 6); what S3 left for a person (section 2, 4M) |
| S5 | The systems that need the backend: ARM64 Linux (the Pi), Android, macOS | for its last part, two other rounds: the based image ([`wide-image-round.md`](wide-image-round.md)) and the x87 rewrite (I75 step 1) |

**S4 can be built whole today.** Every machine it needs is on hand.

**S5 cannot, and most of it still can.** No ARM64 line exists in the tree,
and the owner's order of 2026-11-30 puts the based image and the x87 rewrite
before any ARM64 build. But what the *renderer* owes those systems does not
wait for either: it can be built and proved on the x86-64 machines, or with
no game code at all. This doc cuts S5 in two:

- **S5a, the renderer made ready** (section 3): a build that has this
  backend and no Direct3D 11, the device asked for no more than the backend
  uses, the shaders in Metal's form, and a GPU probe that carries the
  backend's own shaders and pipelines to the Pi, a Mac runner and Android
  with no game data.
- **S5b, the first picture on each system** (section 4): belongs to the
  rounds that make the game run there. It is listed so that nothing is
  forgotten, and is not staged here.

## 1. What stands today, read at `3cfbe61d`

### 1.1 The switch, and who can reach it

- `BOF3X_RENDER_API` is read once, in `render::ApiWanted()`
  (`src/render/render_backend.cpp:23-42`): unset or `d3d11` is Direct3D 11,
  `sdlgpu` is this backend, any other word stops the game. A build without
  the backend stops on `sdlgpu` by name (:33).
- `BOF3X_SDLGPU_DRIVER` names one of SDL's drivers
  (`src/render/render_sdlgpu.cpp:1546-1597`). Unset: on Windows `direct3d12`
  and then `vulkan`, each where the build has it (:1561-1570); elsewhere
  SDL's own choice (:1572).
- **The released Windows builds do not have the backend.** `BOF3X_SDLGPU` is
  off on Windows and on elsewhere (`CMakeLists.txt:219-223`);
  `BOF3X_SDLGPU_VULKAN` is a Windows option, off (:235-244). No preset and no
  workflow sets either (`CMakePresets.json`; `build.yml`, `release.yml`). So
  S3's Windows numbers are of a developer's build, and a player on Windows
  cannot reach the backend by any road.
- **The released Linux build has it**, beside DXVK-native, and Direct3D 11
  through DXVK-native is the default there (`render_backend.cpp:27`).
- **The launcher has no word of it**: no ini key, no box. A grep of
  `src/launcher` for `d3d11`, `d3d12`, `dxgi`, `vulkan`, `adapter` and
  `SDL_GetGPU` finds nothing: it does not ask what the machine can draw
  with.
- **The launcher does not learn of a failed start.** A player's start does
  not wait for the game (`src/launcher/start.cpp:337-342`), and nothing in
  the launcher reads `bof3x.log` or a crash file back.
- `render_backend.h:27-30` still says the backend is "off on Windows until
  stage S3". Stale since the merge; S4 corrects it.

### 1.2 How a launcher setting is made (the pattern `interp=` set)

| Part | Where | `interp=` as the example |
|---|---|---|
| The field | `src/launcher/config.h` | :242 |
| Read from the ini | `config.cpp`, `ConfigLoad` | :291-293 (a value that is not one of its words keeps the default) |
| Written to the ini | `ConfigText` | :482-484 |
| Handed to the game | `ConfigApplyEnvironment` | :738-739 (set only when the environment has no value of its own) |
| The key's variable, for presets | `IniVariable()` | :1854 |
| The box | `src/launcher/ui/page_settings.cpp` | :338; a combo with grey entries is `ComboGreyed` (:292), each grey entry with its reason appended (:55-76) |
| The rule on greys | `src/launcher/ui/ui.h:151-154` | "a page greys a widget, it does not leave it out" (the owner's standing call) |
| Its test | `tools/launcher_host/config_tests.cpp` | :2187-2217 |
| The presets fixtures | `tools/launcher_host/presets_<lang>.tsv` | made by `tools/ledger_registry.py presets` |
| The settings doc | [`launcher-settings.md`](launcher-settings.md) | the table at :258, the sample ini at :646 |

The pages have no grey by system today: the one `_WIN32` in `src/launcher`
is in `key_codes_check.cpp`. The drawn launcher is one source on Windows and
Linux.

### 1.3 What ties the renderer to x86, to two systems, or to two shader forms

| What | Where | What it means for S5 |
|---|---|---|
| `FpuGuard`: `fnstcw` / `fldcw` in inline asm, with no `#if` | `src/render/render_common.h:24-33`; four uses in each backend | does not assemble off x86 |
| The render stack: every job of the backend runs on `os::OwnStack` | `render_sdlgpu.cpp:1871`, :1894-1900 | `src/os/posix/own_stack.cpp:27-29` is an `#error` off x86, and it is made of `makecontext` / `swapcontext` |
| The default API off Windows is Direct3D 11, which is DXVK-native | `render_backend.cpp:17`, :27 | a system with no DXVK has no default |
| The build off Windows always takes DXVK's headers and builds DXVK-native | `CMakeLists.txt:388-390`, `cmake/linux_target.cmake:76` | no build without Direct3D 11 exists |
| The shaders: SPIR-V rows on every system, DXBC rows on Windows | `render_sdlgpu.cpp:590` (`kShaderRows = 2`), :603-635 | Metal takes neither; the table takes a third row with no code (`kShaderRows`, a macro, a generated header: the comment at :573-576) |
| The device is asked with no properties | `SDL_CreateGPUDevice`, :1527 | SDL's Vulkan driver then asks the device for every optional feature (below) |
| Depth clip is off | :802 (`enable_depth_clip = false`, "as Direct3D 11's DepthClipEnable FALSE") | SDL's Vulkan driver makes that a depth clamp (`SDL_gpu_vulkan.c:6483`), which needs the device feature `depthClamp` |
| No format is asked about before it is used | no `SDL_GPUTextureSupportsFormat` in the file; `B8G8R8A8_UNORM` (:452) and `R8_UNORM` (:973) | a device without one fails where a texture is made, not by name |
| No size is asked about | the target is at most 4,480 x 1,920 (scale 8, the 21:9 picture) | a device with a smaller limit fails at the scale change |
| Mips for a fitted movie, of a size that is no power of two | `SDL_GenerateMipmapsForGPUTexture`, :1820 | to be seen on each driver |
| `BOF3X_PIXEL_OFFSET` | stops by name under this backend (:1639-1641) | a developer's switch; the launcher does not set it (grep) |

**What SDL's Vulkan driver asks of a device**
(`build-*/_deps/sdl3-src/src/gpu/vulkan/SDL_gpu_vulkan.c`, SDL 3.4.16):
`independentBlend`, `sampleRateShading` and `imageCubeArray` always
(:12706-12708); `samplerAnisotropy`, `depthClamp`, the clip distance and
`drawIndirectFirstInstance` unless the caller declines each by a property
(:12700-12703; `SDL_gpu.h:237-240`, :2380-2383). A device that lacks one that
is asked is refused (:12263-12269). This backend uses none of the seven but
`depthClamp`, and that one only for the table's depth clip row.
*All four optional ones are declined since 2026-12-23
([`android-round.md`](android-round.md) 16).*

**The GLSL** is `#version 450` with no extension. What a translator to
Metal's language must keep: `invariant gl_Position` and the two `fma`s
(`render_sdlgpu.cpp:96`, :101), which were chosen so that the position is
DXVK's bit for bit (`sdl-gpu-round.md` 4.2); `texelFetch` on the R8 plane
(:187-188); `roundEven` (:194); `fwidth` (:424); the remainder written out as
FXC compiles `fmod` (:137-141, :330-334; `sdl-gpu-round.md` 4.3).

**Nothing in the repository names a Metal tool.** No `spirv-cross`,
`SDL_shadercross`, `xcrun` or `metallib` in `tools/`, `cmake/`,
`CMakeLists.txt` or `.github/`. SDL's Metal driver compiles MSL text at
start-up (`SDL_gpu_metal.m:865`, `newLibraryWithSource`), and sets no math
mode there (a grep of the file for `fastMath` and `mathMode` finds nothing),
so Metal's default applies - which, from memory and not read, lets the
compiler reorder arithmetic.

**The probes that exist** (`tools/platform_probe/`, the `Probes` workflow):
the low-memory probe on `macos-15` (ARM64), `macos-15-intel` and the Android
x86-64 emulator. No GPU code runs in it.

## 2. Stage S4: the player's setting

### 2.1 The design proposed

**One box on the Settings page, "Graphics API".** Its entries are the roads
that exist, every one listed on every system, a grey one with its reason
(1.2's rule):

| Entry (proposed) | ini `api=` | What the launcher hands the game | Windows | Linux x86-64 |
|---|---|---|---|---|
| Direct3D 11 | `d3d11` | nothing (the default) | Microsoft's; the default | DXVK-native over Vulkan; the default |
| Direct3D 12 | `d3d12` | `BOF3X_RENDER_API=sdlgpu`, `BOF3X_SDLGPU_DRIVER=direct3d12` | SDL GPU | grey: "Direct3D 12 is on Windows only." |
| Vulkan | `vulkan` | `BOF3X_RENDER_API=sdlgpu`, `BOF3X_SDLGPU_DRIVER=vulkan` | SDL GPU | SDL GPU |

The ini's word is the road a player knows, not the library: the launcher
turns it into the two variables the game already reads, as it does for every
other key, and only where the environment has none of its own. The game gets
no new switch.

**The two names on Linux are call 1.** There both entries reach Vulkan, one
through DXVK. The table's proposal keeps "Direct3D 11" and adds a line under
the box on Linux: "Direct3D 11 uses Vulkan through DXVK on this system."

**A grey entry by what the machine has.** SDL has a call that answers, with
no device made, whether a driver can start for a set of shader forms:
`SDL_GPUSupportsShaderFormats(formats, driver)` (`SDL_gpu.h:2213`). The
launcher links the same static SDL as the game, so with the GPU API built in
it can ask for `direct3d12` with DXBC and for `vulkan` with SPIR-V when the
Settings page opens, and grey the entry that cannot start: "This computer
has no Direct3D 12 device that the game can use." Read from the header only:
what the call does inside each driver, how long it takes, and whether its
answer is the game's own are 4M's to measure.

**When the ini asks for a road the probe refuses:** the launcher starts the
game on Direct3D 11 and says so on the page ("The game uses Direct3D 11.
Vulkan did not start on this computer."). The ini keeps the player's word.

**The game keeps its stops.** A device that cannot be made after the probe
passed is still a stop that names the driver, what SDL has and what the
build has (`render_sdlgpu.cpp:1577`). The harness depends on that: a proof
run must never pass on another API than the one asked. The other design -
the game falls back to Direct3D 11 by itself and leaves a note for the
launcher's next start, as [`vulkan-toggle-round.md`](vulkan-toggle-round.md)
3 had it - needs `ApiWanted` to change after it was read, a note file and a
strict form for the harness. It is call 4's alternative.

**The Windows build gets the backend.** `BOF3X_SDLGPU` and
`BOF3X_SDLGPU_VULKAN` on by default on Windows, at both widths. Measured
before the merge (`sdl-gpu-round.md` 6b.1): about 100 KB for Direct3D 12 and
165 KB more for Vulkan in each stripped binary, the launcher too; no new
import, and no new file to ship or sign - SDL loads `d3d12.dll` and
`vulkan-1.dll` at run time, and only when asked.

**Defaults do not change in S4** (call 3). Windows stays on Microsoft's
Direct3D 11: it takes feature level 10_0 where SDL's Direct3D 12 driver asks
11_0 and binding tier 2, and it is the road every route was proved on. Linux
stays on DXVK-native until S5a's build without it is proved and the owner
has played the backend in a window (`sdl-gpu-round.md` call 2).

**A ledger entry: one**, numbered at the merge (the ledger stands at
DIV-0250). The rule leaves out "renderer changes that produce the same image
at the same time" (`DIVERGENCE.md:39-41`), and this is not quite that:

- the option itself is new behaviour for a player;
- on a real card the draw by texel differs from Direct3D 11's by one step on
  up to 1,080 pixels of a shot (accepted, counted: `sdl-gpu-round.md` call
  3, 6c.2);
- the look's grain is the card's own under each driver (the owner,
  2026-11-30: leave it);
- on Windows the movies are drawn by the renderer and not by GDI under
  these two entries (the same frames: 6c.4).

`Switch: ini:api=d3d11`, `Default: off`, `Player: yes`, `Toward: none`.

**`vulkan-toggle-round.md` is superseded** (call 6): its "Vulkan" was DXVK's
DLLs on Windows, four files of someone else's build to ship and sign. This
round reaches the same word with none.

### 2.2 The groups

| Group | What | Files | Gate |
|---|---|---|---|
| **4M** measure first | (1) What S3 left for a person on Windows (`sdl-gpu-round.md` 6c.5): **the owner's eye on a window** under each entry - a drag of the edge, F8, borderless, minimise, the focus lost, 125 %, vsync; the ending's movie; frame times on the desktop's card. (2) `SDL_GPUSupportsShaderFormats`: read in each driver, timed in the launcher at both widths, and its answer against the game's on this machine and with a driver forced absent. (3) The 32-bit game's address room under Direct3D 12 and under Vulkan: the toggle round's V0 found DXVK failing with 1,500 MB of 2 GB taken (its 2a, finding 3); the same probe against SDL's two drivers. (4) Start-up time to the first present, each entry. (5) Whether a quicksave written under one entry loads under another (the settings in its header). (6) A machine with no Direct3D 12 at 11_0, or none like it: what the probe and the stop say there | a doc section; a probe program beside `tools/dxvk_win_probe/` | the numbers, written in this file |
| **4A** the build | The two options on by default on Windows; `build.yml`'s import check still passes; the sizes of the release's four binaries before and after; `render_backend.h`'s stale comment | `CMakeLists.txt`, the header | both presets build; the hosted suite, the exe-host run, the moved-base run; Direct3D 11's shots byte-equal to `sdl-gpu-round.md` 6b.4's digests |
| **4B** the launcher | The key `api=`, its three words, the two variables; the box with `ComboGreyed`; the grey by system and by 4M's probe; the notice; the line under the box on Linux; `IniVariable`'s row; the test beside `interp=`'s; all text in Simplified Technical English | `src/launcher/config.*`, `ui/page_settings.cpp`, `tools/launcher_host/config_tests.cpp` | `config_tests`; the drawn launcher's `--check` script; `os_census.py --check` (the probe is SDL's call, not a system header); the owner's look at the box |
| **4C** the comparison | No code. On the release's own builds, both widths: the five `_ab` recipes and the ten state-hash routes under each entry, started **through the launcher's key** and not by hand-set variables; the look, the three wide ratios, the in-between picture, the movies; a quicksave across entries | harness time, hands-off | `sdl-gpu-round.md` 6c.2's and 6c.6's numbers again, to the pixel counts; Linux the same on the laptop |
| **4D** the ledger and the docs | The entry; `ledger_registry.h` and the presets fixtures regenerated; `launcher-settings.md`'s row and sample ini; `render-backend.md`; the release notes; I63's outcome; `vulkan-toggle-round.md`'s status line; STATUS and HANDOFF | docs, generated files | `ledger_check.py`, `ledger_switches.py --check`, `ledger_registry.py --check`, `TestPresetsFixture` |

4M first, and its item 1 is the owner's alone. 4A and 4B can run side by
side (they share no file); 4C wants both merged and the machine left alone;
4D last. One agent each for 4A and 4B is enough: this is a small round.

### 2a. S4 as built (2026-11-30, the desktop)

Windows 11, llvm-mingw, the RTX 3060 Ti. Scratch `D:\bof3x-runs\s4`
(`run2.sh`, the shots, the logs); the game folder is S3's
(`D:\bof3x-runs\sdlgpu-desk\game`).

**4M item 2, read: what SDL's question does.**
`SDL_GPUSupportsShaderFormats` is `SDL_GPUSelectBackend`
(`SDL_gpu.c:599-637`, :668-694): the named driver's `PrepareDriver`, which
is also the first thing `SDL_CreateGPUDeviceWithProperties` calls. It needs
SDL's video up (:605). The Direct3D 12 driver loads `d3d12.dll` and
`dxgi.dll`, takes the high-performance adapter and makes a device at the
driver's feature level, then asks its binding tier
(`SDL_gpu_d3d12.c:8517` on); the Vulkan driver loads the loader, makes an
instance and looks for a device with its features
(`SDL_gpu_vulkan.c:12731`). So the launcher's answer is the game's own first
step, made in another process a moment earlier: a device that fails after
it is possible and is still the game's stop.

**Timed** (the launcher's own line on stderr, four starts): Direct3D 12 in
49 to 241 ms, Vulkan in 91 to 107 ms. The question is asked when the
Graphics API page is first shown, and at a start whose ini names `d3d12` or
`vulkan`; a start on `d3d11` asks nothing.

**4A, the build.** `BOF3X_SDLGPU` is on by default on every system, and
`BOF3X_SDLGPU_VULKAN` follows it on Windows. Both presets configure (`SDL's
GPU API on Windows: Direct3D 12 '1', Vulkan '1'`) and build with no error.
Stripped (`llvm-strip --strip-debug`), 32-bit, against the main checkout's
build of 2026-11-27 with the backend off - another commit, so the numbers
are near, not exact: `bof3x.dll` 21,892,096 to 22,319,616 (+427,520: SDL's
share and the backend's own file with its Direct3D 12 shaders);
`bof3x-launcher.exe` 6,558,720 to 6,829,568 (+270,848); `bof3x.exe` the
same. The DLL's import list is the same list.

**4B, the launcher.**

- `api=d3d11|d3d12|vulkan` (`src/launcher/config.{h,cpp}`): read, written
  with its comment, and sent as the two variables when the environment has
  neither. Another word keeps the default.
- `src/launcher/gpu_probe.{h,cpp}`: why an API cannot start here - the
  system (Direct3D 12 off Windows), the build (SDL has no such driver), then
  SDL's answer - asked once in a process. `config.cpp` stays free of SDL: it
  takes the question as a function (`ConfigSetApiCheck`), which the drawn
  launcher sets and the tests and the developer's launcher do not.
- A refused API is not sent: the game starts on Direct3D 11 and the launcher
  says so on stderr and on the page.
- **The box is on a page of its own**, "Graphics API", the Settings tab's
  third: the Settings page has no free row while the row above the text is
  shown. The box lists the three entries, a grey one with its reason; three
  lines say what it is for; on Linux one more line says that Direct3D 11
  uses Vulkan through DXVK there. A preset that sets `api` greys the box as
  it greys the others. The owner's eye on the page (its place, its
  words): given 2026-11-30, section 6.
- CI's launcher check already opens that page (`open settings 2` in
  `.github/scripts/linux-build.sh`, which showed the first page again
  before), so the question is asked on CI's Linux runner too.

**Checked:**

| Check | Result |
|---|---|
| `config_tests` on the host, with `TestApi` (read, write, the two variables, the environment's own value kept, a refused API not sent) and the presets fixtures regenerated | 5,380 checks, 0 failures |
| The launcher's `--check`: the page drawn; `set api=1` on an ini with `api=vulkan` | saves `api=d3d12` |
| `textureglitch_ab` started **through the ini's key**, no variable set by hand, 32-bit, windowed at scale 2, once for each word | the log names Direct3D 11, then SDL's `direct3d12` driver with DXBC, then its `vulkan` driver with SPIR-V; each plays to its end, 36 shots |
| Those shots against S3's on the merged tree (`sdl-gpu-round.md` 6c.6, `s3m`), each API against itself | 36 of 36 byte-equal, all three |
| Direct3D 12 against Direct3D 11, these runs | 1 of 36; at most 342 pixels; one step: 6c.2's numbers |
| `ledger_check.py`, `ledger_switches.py --check`, `ledger_registry.py --check`, `os_census.py --check` and `--boundary`, `width_census.py --check`, the two shader checks | pass |

**4C on Windows, run the same day** (`s4chain.py`, its log `s4chain.log`,
`cmp_shots.txt` and `cmp_extra.txt` in the scratch folder). 97 runs, each
started by the launcher from an ini with `api=<word>` and
`display=windowed` and no render variable set by hand; a run is counted
only when the game's log names the API asked for, it ended with code 0, and
no compiler ran beside it. The machine was left alone. The owner closed a
window once (18:07): three starts of one run (`shop`, Direct3D 12, the
state hash) ended at the recipe's first frame, were set aside by the chain
and the fourth played to its end. No other run was set aside.

| What | Direct3D 11 | Direct3D 12 | Vulkan |
|---|---|---|---|
| The five `_ab` recipes, 32-bit, against that API's shots of `sdl-gpu-round.md` 6c.6 (36, 43, 73, 35, 35 shots) | 222 of 222 byte-equal | 222 of 222 | 222 of 222 |
| The same, the 64-bit build against the 32-bit | 222 of 222 | 222 of 222 | 222 of 222 |
| Against Direct3D 11, the five recipes: files equal; most pixels in a file; largest step | - | 1 of 36, 342, 1; 4 of 43, 788, 2; 5 of 73, 1,080, 1; 3 of 35, 556, 1; 2 of 35, 178, 1 | the same numbers: Vulkan is byte-equal to Direct3D 12 on all 222 |
| The look (`BOF3X_PRESENT=satpixie`), `combat_ab`, against S3's shots of that API | 38 of 43 against reference `a`, 39 against `b`, at most 2 pixels, one step (the references differ by as much: 38 of 43) | 43 of 43 | 43 of 43 |
| The look with no roll, the same | 42 of 43, 1 pixel, one step | 43 of 43 | 43 of 43 |
| The look with no roll against Direct3D 11 | - | 1 of 43; 994; 2 (6c.2's numbers) | 0 of 43; 49,083; 5: the other grain of 6c.3 |
| The wide ratios 1, 2, 3, `textureglitch_ab`, against S3's shots of that API | 36 of 36, each ratio | 36 of 36, each ratio | 36 of 36, each ratio |
| The wide ratios against Direct3D 11: most pixels in a file, one step | - | 430, 505, 382 | the same |
| The opening movie's frames (`BOF3X_FMV_SHOT_DIR`) against S3's | none written: the movie is GDI's under Direct3D 11 on Windows | 108 of 108 byte-equal | 107 written, the 102 that S3 has byte-equal; the 107 byte-equal to Direct3D 12's |

**The state hash through the key** (32-bit, the ten routes, `BOF3X_OPT=none`,
`BOF3X_LAYERING=0`, the skip list; Direct3D 11 twice, then each of the
others): on every route the two Direct3D 11 runs are identical, Direct3D 12
and Vulkan are each identical to them where they agree (`statehash.py
check`, 0 pages in disagreement), and Direct3D 12 is identical to Vulkan.
Ticks compared: `field_menu` 1,409, `menu_screens` 1,729, `combat` 2,561,
`shop` 3,137, `dragonTransform` 4,289, `cutsceneAndNue` 7,361, `whelpBoss`
13,121, `worldMapAndAreaTransition` 2,113, `caughFish` 3,841,
`masterAndManillo` 5,505: 45,066 in all.

So the key reaches the backend on both widths, and what it starts is what
S3 measured. Both game folders' `BOF3.CFG` are windowed after the chain.

**A tear, seen by the owner in the window (2026-11-30), and the present
mode.** Playing the build, the owner saw a tear under Direct3D 12 and under
Vulkan and none under Direct3D 11, the look on or off. No comparison above
can see it: they read the game's frames, not the screen. **Read:** with no
vsync asked (the default; the launcher has no key for it) Direct3D 11
presents a one-buffer `DISCARD` swap chain with interval 0
(`render_d3d11.cpp:925`), which in a window goes through the desktop's
compositor; the backend asked SDL for `IMMEDIATE` first, and SDL's Direct3D
12 driver presents that with `DXGI_PRESENT_ALLOW_TEARING`
(`SDL_gpu_d3d12.c:8086-8095`; `MAILBOX` is the same interval 0 without the
flag). The owner's log said `render: present mode immediate`. **Changed,
the owner's word:** `SetPresentMode` asks for `MAILBOX` first, then
`IMMEDIATE`; neither waits for the display, so the game's pace is its own
as before. **Checked:** `textureglitch_ab` through the key under each
driver logs `present mode mailbox`, ends with code 0, and its 36 shots are
byte-equal to the runs above. **The owner, at the screen, the same day:
"Gone on both"** (the play folder's build, Direct3D 12 and Vulkan). The Vulkan driver's side of `IMMEDIATE` was not read. Not run
again with this build: the rest of the chain, the 64-bit build, Linux
(there the Wayland window had no `IMMEDIATE` and took `MAILBOX` already,
`sdl-gpu-round.md` 5). A vsync box in the launcher is not built and is its
own item if the owner wants one.

**Not counted:** the state hashes written beside the look's runs. They were
taken without the skip list and differ on the pages that hold the window's
handle at tick 0, under every pair; they say nothing.

**Not done** (most of it run since: 2d)**:** of 4C, the 64-bit state hash, the in-between picture, a
quicksave across entries (Linux through the key is the laptop's, 2c); 4M's items 1 and
3 to 6;
the hosted suite, the exe-host run and the moved-base run on this branch;
`data_census`, `reloc_census`, `quicksave_census`; the Linux build is left
to CI; `render-backend.md` and the release notes. A first try of the runs
left the display at the ini's
default and so wrote "full screen" into S3's game folder's `BOF3.CFG`; it
is put back to windowed, and those three runs are not counted.

### 2b. 4C on Linux: what the laptop runs (asked 2026-11-30; run that day, 2c)

The desktop's chain is `D:\bof3x-runs\s4\s4chain.py` (not in the
repository; its method is below). The same on the Linux build of this
branch, where the build did not change (the backend was on there already)
and what is new is the launcher: the key, the page, the question to SDL.

- **Every run through the key.** A `bof3x.ini` beside the launcher with
  `api=<word>` and `display=windowed`, and neither `BOF3X_RENDER_API` nor
  `BOF3X_SDLGPU_DRIVER` in the environment. A run counts only when the
  game's log names the API asked for: `render: API d3d11` for `d3d11`,
  `SDL GPU driver vulkan` for `vulkan`.
- **`api=d3d12` on Linux:** the launcher must say on stderr that it is not
  used, with "Direct3D 12 is on Windows only.", and the game must start on
  Direct3D 11 (DXVK-native). One run is enough.
- **The shots:** the five `_ab` recipes under `d3d11` and `vulkan`, on
  llvmpipe and on the Radeon, against `sdl-gpu-round.md` 6c.7's and 5.1's
  runs: byte-equal on llvmpipe, and the Radeon's own numbers again.
- **The state hash:** the ten routes, `d3d11` twice and `vulkan` once, as
  6c.7 ran them: identical on every tick.
- **The page:** `bof3x-launcher --check --script "open settings 2"
  --capture <file.png>` draws it; on Linux it has the line about DXVK, and
  "Direct3D 12" is grey. Headless (SDL's offscreen or dummy video driver)
  SDL may refuse Vulkan too - its driver asks the video driver for a Vulkan
  surface (`SDL_gpu_vulkan.c`, `VULKAN_PrepareDriver`) - so the question's
  answer on a headless run and in a real session are two things to write
  down. **If a headless start through the key therefore falls back to
  Direct3D 11, that is a finding**: the harness's runs are headless, and
  the key would then not reach the backend there.
- **The owner's eye**, still owed from S2: the box and a window under each
  entry on the laptop's own desktop.

### 2c. 4C on Linux, run (the laptop, 2026-11-30)

The branch at `f2ec1c5d`, built on the laptop (clang; the ELF and the
launcher, no error). Scratch `~/bof3x-runs/s4_1130` (`krun.sh`,
`shots.sh`, `hrun.sh`, `hash.sh`; `L/` is the launcher's folder of the
runs, `page/` the page's pictures).

**Every run through the key.** A folder with the launcher, the ELF and
the three libraries; before each run its `bof3x.ini` is written with
`api=<word>`, `display=windowed`, `scale=2`, `wide=0`, `interp=0`,
`opt=none`, the language and `cache=`; `tools/input_run.py --launcher`
starts the launcher there, headless (SDL's offscreen video driver), with
neither variable in the environment. Each of the 52 runs ended rc 0 and its
log names the API its ini asked for (`render: API d3d11`, or `render: API
sdlgpu` with `SDL GPU driver vulkan`).

**Headless, the key reaches the backend.** Under the offscreen video
driver SDL answers that Vulkan can start (`bof3x-launcher: Vulkan can start
on this computer (SDL's driver vulkan, asked in 27 ms)`; 39 to 43 ms in the
page's runs), and the game starts on it. The fall-back 2b asked about does
not happen on this machine, on llvmpipe or on the Radeon.

**The shots**, the five `_ab` recipes, English, 640 x 480 (a cell is
"shots byte-equal of shots; the most pixels that differ in one shot; pixels
over one step in all shots"):

| Recipe | llvmpipe: `vulkan` against `d3d11` | llvmpipe: `vulkan` against S2's SDL GPU run (`sdl-gpu-round.md` 5.4's build, `v_`) | The Radeon: `vulkan` against `d3d11` |
|---|---|---|---|
| `textureglitch_ab` | 36 of 36 | 36 of 36 | 1 of 36; 3,172; 2 |
| `combat_ab` | 43 of 43 | 43 of 43 | 3 of 43; 739; 0 |
| `dragonTransform_ab` | 73 of 73 | 73 of 73 | 2 of 73; 713; 3 |
| `worldMapAndAreaTransition_ab` | 35 of 35 | 35 of 35 | 2 of 35; 3,239; 7 |
| `shop_ab` | 35 of 35 | 35 of 35 | 2 of 35; 2,027; 0 |

The Radeon's column is `sdl-gpu-round.md` 5.1's, number for number, but
`shop_ab`'s 2,027 for 2,030 (the route's wait on a jingle). `d3d11`'s
`textureglitch_ab` on llvmpipe is byte-equal to 6c.7's direct run too. So a
start through the launcher with these ini lines draws what a direct start
drew.

**The state hash**, the ten routes, `orig6`'s settings but for the start
(through the key; Chinese, `opt=none`, `BOF3X_LAYERING=0`, the tree's skip
list), on the Radeon: `d3d11` twice and `vulkan` once.

| Compared | Result |
|---|---|
| The two `d3d11` runs | no page differs on any route, `shop` among them |
| `vulkan` against the pair (`statehash.py check`) | identical on every tick of all ten routes: 45,257 ticks |
| `vulkan` against 6c.7's SDL GPU runs (a direct start, the variable set by hand) | identical on every tick of all ten |

**`api=d3d12`.** One run: the launcher's stderr has `bof3x-launcher:
api=d3d12 is not used. Direct3D 12 is on Windows only. The game uses
Direct3D 11.`, the game's log `render: API d3d11 (BOF3X_RENDER_API unset)`,
and the run plays to its end (15 shots).

**The page.** `bof3x-launcher --check --script "open settings 2;click 365
168;shot <file>"` draws it with the box open: "Direct3D 11 (default)",
"Direct3D 12 - Direct3D 12 is on Windows only." in grey, "Vulkan"; under
the three lines, "On this system, Direct3D 11 uses Vulkan through DXVK."
Drawn twice with the same answer from SDL: headless (the offscreen driver)
and on the laptop's own Wayland session (`wayland-0`; the session was
locked, so no person saw it). The check saves `api=d3d11`.

**Not run:** the look, the wide ratios, the movies and a quicksave across
entries through the key; `set api=` in the page's script; the launcher's
host tests (`config_tests`: CI's); the slow checks (CI's). **Owed, as
before: the owner's eye** on the box and on a window under each entry on
the laptop's own desktop.

### 2d. What PR 306 listed as not verified, run on the desktop (2026-12-01)

`main` `b8938ea7` (PR 306's merge; its tree is `0fa545d7`'s), both widths
built again, so the 64-bit build has the present-mode change too. Scratch
`D:\bof3x-runs\s4b` (`chain.py`, `chain.log`, `cmp.txt`, `vm.tsv`,
`gates.sh`, `gates/`, `qs/`). The chain is 2a's method: every run through
the launcher from an ini with `api=<word>` and `display=windowed`, no render
variable set by hand; a run counts when the log names the API asked for,
it ended with code 0 and no compiler ran beside it. The owner was away.
**127 game runs, none set aside.** Each of the 54 runs outside the quicksave
matrix that asked for Direct3D 12 or Vulkan logs `present mode mailbox`.
The references are 2a's runs of 2026-11-30 (`D:\bof3x-runs\s4`).

**The pictures after the present-mode change:**

| What | Direct3D 11 | Direct3D 12 | Vulkan |
|---|---|---|---|
| The five `_ab` recipes, 32-bit, against 2a's shots of that API | 222 of 222 byte-equal | 222 of 222 | 222 of 222 |
| The same, the 64-bit build against 2a's 64-bit shots | 222 of 222 | 222 of 222 | 222 of 222 |
| The look, `combat_ab` | 40 of 43; at most 4 pixels, one step (Direct3D 11's own grain between runs, as 2a has it) | 43 of 43 | 43 of 43 |
| The look with no roll | 42 of 43; 1 pixel, one step | 43 of 43 | 43 of 43 |
| The wide ratios 1, 2, 3, `textureglitch_ab` | 36 of 36, each ratio | 36 of 36, each ratio | 36 of 36, each ratio |
| The opening movie's frames | none written (GDI's, as 2a) | 108 of 108 | 107 of 107 |

So the present mode changed no frame the game draws, at either width.

**The in-between picture** (4C's item; DIV-0230): `textureglitch_ab`,
32-bit, `BOF3X_INTERP=1`, `BOF3X_FRAME_MS=100` so that no pass is late,
`BOF3X_INTERP_DUMP` with `BOF3X_INTERP_DUMP_EVERY=20`: 399 pictures a run,
218 frames and 181 in-betweens. Direct3D 11 twice, then each of the others.

| Compared | Result |
|---|---|
| Direct3D 11 against Direct3D 11 | 399 of 399 byte-equal |
| Direct3D 12 against Vulkan | 399 of 399 byte-equal |
| Direct3D 12 (and Vulkan) against Direct3D 11 | 28 of 399; at most 401 pixels in a picture; no pixel over one step: 2a's grain of the plain frames, and no more in an in-between |
| The recipe's 36 shots with the in-between on, against the plain run's, each API | 36 of 36 |

**The state hash, 64-bit** (the ten routes, 2a's settings, `L64`):
Direct3D 11, Direct3D 12 and Vulkan once each. **Identical on every tick of
every route, each pair**, and each 64-bit Direct3D 11 run is identical to
2a's 32-bit Direct3D 11 run of the route. Ticks: `field_menu` 1,409,
`menu_screens` 1,729, `combat` 2,561, `shop` 3,137, `dragonTransform` 4,289,
`cutsceneAndNue` 7,361, `whelpBoss` 13,121 (13,185 between the two Direct3D
runs), `worldMapAndAreaTransition` 2,113, `caughFish` 3,841,
`masterAndManillo` 5,505: 45,066. A second Direct3D 11 run was to be made
only on a difference; none was needed.

**A quicksave across the entries** (4M item 5; `quicksave_check.py matrix`,
32-bit, three launcher copies that differ in the ini's `api=` word alone,
the takes `c901`, `s1111`, `s2638`, `w681`, `bf3000` of
`state_by_name_takes.txt`; each entry takes, the other two load in a second
process): 30 loads.

- **The key is not among the settings a quicksave compares**: the settings'
  FNV-1a is `114FA51B` in every file, whichever entry wrote it.
- **Every load is answered `EXACT`.** 24 of the 30 then play equal to the
  live run tick for tick, 444 to 448 ticks.
- The six loads of `s2638` differ from k = 211 on 11 pages, the same in all
  six pairs. That take is [`state-by-name-proof.md`](state-by-name-proof.md)
  4's timing class (the shop's jingle, k = 210 to 227 there with one API);
  it was a poor choice of take and says nothing about the entries.

**The 32-bit game's address room** (4M item 3, in part): the peak virtual
size and peak commit of the game's process, sampled every 4 s
(`NtQueryInformationProcess`), over the 52 32-bit runs above. Short recipes,
640 x 480, one area or two each.

| | Direct3D 11 | Direct3D 12 | Vulkan |
|---|---|---|---|
| Peak virtual size | 654 MB | 690 MB | 988 to 997 MB |
| Peak commit | 152 to 164 MB | 179 to 192 MB | 246 to 263 MB |

The executable is large-address-aware (`make_exe.py`), so the room is 4 GB
on 64-bit Windows. Vulkan's driver takes about 340 MB more of it than
Direct3D 11 here. On the 64-bit build Vulkan reserves about 520 GB and
commits at most 400 MB. Not measured: a long play, a large scale, the room
nearly full (the toggle round's DXVK failure was at 1,500 MB of 2 GB).

**The gates** (an ini-less launcher copy, the main checkout's `bof3`):

| Gate | Result |
|---|---|
| The hosted shadow suite, `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'` | exit 0; 10,087 ours; 922 summary lines, each `0 MISMATCHES`; no Fatal |
| The exe host's self-test (`BOF3X_EXEFILE=1`) | exit 0 |
| The moved base (`BOF3X_IMAGEBASE=0xA00000`) | **exit 3: five checks of the snapshot self-test fail. Not this PR's**: the same five fail from builds of `250097a6` (2026-11-26), `8dcba922` and `d3a7ce8c`. Diagnosed and fixed on its own branch, below |
| `data_census.py --check` and `--strict`, `reloc_census.py --check`, `reloc_bare.py --check` | pass (CI's `Ledgers and symbols` job ran them on the PR too) |
| `quicksave_census.py check`, both builds | **exit 1: 783 objects with no rule on the 32-bit build, 1,301 on the 64-bit**, in about 200 files across `src/game`, `src/hook`, `src/audio` and `src/render`. **None is in a file PR 306 changed** (`render_sdlgpu.cpp`'s objects have their rule). The census is not in CI and its rules have fallen behind the tree; when is not searched |

**Found on the way: the moved base's quicksave naming** (branch
`fix/movedbase-snapshot-selftest`, a defect entry with it). In
`snapshot.cpp`'s `NameWord` the fold of an image-shaped word ran before the
test for a slot that holds text of ours. At the linked base the fold does
nothing; at `0xA00000` a text pointer of ours whose low 24 bits fall in the
moved image's range was written as an ordering-table link, so a quicksave
taken at a moved base placed such a slot wrongly on a load. The moved base
is a developer's switch (`BOF3X_IMAGEBASE`); no player's path has it. The
state hash already names slots before it folds
([`state-by-name-format.md`](state-by-name-format.md) 3). With the fix the
self-test passes at both bases and the hosted suite is as above. It matters
for the based image, where no build runs at the linked addresses.

**Still not done:** 4M's item 1 beyond the owner's look of 2026-11-30, item
2's driver forced absent, item 4 (start-up time to the first present) and
item 6 (a computer with no Direct3D 12); Linux after the present-mode change
(its Wayland window took `MAILBOX` already); `render-backend.md` and the
release notes.

### 2.3 What S4 does not do

- It does not change a default, on any system.
- It does not take DXVK out of the Linux release (S5a's 5A makes that
  possible; call 7 decides when).
- It does not give the game a fall-back of its own, unless call 4 says so.
- It does not build `BOF3X_PIXEL_OFFSET` for this backend.

## 3. Stage S5a: the renderer made ready, on the machines that exist

None of these needs ARM64 code, the based image or the x87 rewrite. Each is
proved by the pictures and hashes the round already has.

| Group | What | Proof, and where |
|---|---|---|
| **5A** a build with no Direct3D 11 | A build option, `BOF3X_D3D11` (on by default where it is today): off, the build takes no DXVK header, does not build DXVK-native, compiles neither `render_d3d11.cpp` nor the HLSL's holders, and `sdlgpu` is the default API and the only one; `d3d11` then stops by name, as `sdlgpu` does today in a build without it. `linux_tree.py`, `make_release.py --linux` and the launcher's box (Direct3D 11 grey: "This build has no Direct3D 11.") follow the option. **This is the build every S5 system has**, made first where it can be compared | Linux x86-64, the laptop: the ten state-hash routes identical to the references; the five recipes' shots byte-equal to the SDL GPU shots of the build that has both; the movies; the window tests of `sdl-gpu-round.md` 5.6. The tarball's size with and without the two DXVK libraries |
| **5B** the device asked for what is used | `SDL_CreateGPUDeviceWithProperties`, the four optional features declined; depth clip on in the scene's pipeline, so that no depth clamp is asked - the scene's vertex shader already holds z inside 0 to w (`render_sdlgpu.cpp:102`) and there is no depth target, so no pixel should move; a format question before the first texture (`SDL_GPUTextureSupportsFormat` for the two formats, target and sampler uses) and a stop by name; the largest texture the device takes, so that a scale it cannot hold is refused as the scale change refuses one today | every backend and machine the round has: llvmpipe, the Radeon, the desktop's card under Direct3D 12 and Vulkan - the shots byte-equal to the shots before the edit, each driver against itself |
| **5C** the guard and the stack, by processor | `FpuGuard` behind the processor: the x87 control word on x86, as now; on ARM64 the floating-point control register, or nothing if a reading says a driver cannot leave it changed (call 10). The renderer's part alone. `os::OwnStack` off x86 is the ARM64 round's (I75 step 2), named here because the backend cannot run without it | x86 code unchanged: `codegen_same.py` on the 32-bit build, the Linux build's shots. The ARM64 body compiles on a cross compiler and runs nowhere yet |
| **5D** the shaders in Metal's form | A third row in `kShaders`: MSL text, made from the committed SPIR-V by a tool at a developer's desk, committed as `shaders_msl.h` with the hash of the source it came from, and checked in CI with no tool, as the SPIR-V header is. Proposed tool: `spirv-cross` with SDL's binding order (call 8 has the other roads). The translator's output read against 1.3's list: `invariant`, the `fma`s, the remainder. Metal's math mode set so that the arithmetic is not reordered, by a line in each shader if the language has one or by a change asked of SDL if not | No Mac needed to write them. That they compile and draw is 5E's, on the runner |
| **5E** a GPU probe with no game in it | `tools/platform_probe/gpu_probe.cpp`: SDL's GPU API and this backend's own bytes - the device as 5B asks for it, the eight shaders from the committed headers, the six pipelines, the two formats, a 4,480 x 1,920 target, a mip chain of an odd size, the draw by texel in its three forms over a made-up texture, a read-back - and a digest of each result against llvmpipe's. It prints the driver, the device, its features and its limits. No game data and no game code, so it runs in the `Probes` workflow and on any machine a person has | see the table below |

**Where 5E runs, and what each run answers:**

| System | How | The question it settles |
|---|---|---|
| Linux x86-64, llvmpipe and the Radeon | the laptop; CI's Linux job on llvmpipe | the reference digests; that the probe says what the game's shots say |
| Windows, Direct3D 12 and Vulkan | the desktop | the same, for the DXBC rows |
| ARM64 Linux, the Pi 4 (V3DV) | the owner's Pi: one program, no install | whether V3DV is given a device at all - `imageCubeArray` and the other two that SDL always asks (1.3), not known for that driver; its size limit against 4,480 (from memory it is 4,096, which would cap the scale there); the one-step count of the draw by texel on that GPU |
| macOS ARM64 and x86-64, Metal | the `macos-15` runners | that the MSL rows compile and the six pipelines are made; the digests where the runner's GPU draws (whether a hosted runner gives a Metal device that reads back is not known: if it does not, this row waits for a person with a Mac) |
| Android x86-64, the emulator | the probe's app, as the low-memory probe's | SDL's Vulkan driver inside an app's process on the emulator's software Vulkan; nothing of a phone's GPU |
| An Android phone | the same APK, installed by a person | the first answer about a phone's driver: the features, the formats, the digests. Owed by a person, as the low-memory APK is |

5A and 5B are one agent each, on the Linux laptop and then the desktop. 5D
and 5E go together: the probe is how the MSL is tried. 5C is an hour.

**Order inside S5a:** 5B before 5E (the probe asks as the backend asks); 5A
beside them; 5D with 5E. Nothing here touches `src/game`.

## 4. Stage S5b: the first picture on each system (not staged here)

Listed with what each waits for. The renderer's own remainder is short once
S5a is done; the list is mostly other rounds' work.

| System | Waits for | The renderer's remainder there |
|---|---|---|
| ARM64 Linux, the Pi | the x87 rewrite; the ARM64 task switch, `OwnStack` and code-word lookup (I75 step 2); the based or the narrow image, either (`wide-image-round.md` 5) | 5A's build for `aarch64`; the recipes' shots against llvmpipe's on the Pi; frame times on four Cortex-A72 cores; the launcher's own 2D renderer on that system |
| macOS, ARM64 only (the owner, 2026-11-30) | the based image; the x87 rewrite; the ARM64 work above; a Mach-O target, signing (I73); a person with a Mac | the Metal row in the game; `SDL_METAL` in the build; the window at a Retina density (the SDL path asks for pixel sizes off Windows already, `game_window.cpp:434`); the launcher's renderer |
| Android | the based image; the ARM64 work for a phone, none of it for the emulator; one process for launcher and game; the app's life; touch; the install (I75's system half) | the surface taken away and given back while the app is paused - the swap chain claimed again, the target kept; a phone's driver, by 5E's answers; no `swapcontext` in Android's C library (from memory), so the render stack needs another body there |

**The owner's order stands:** the wide-image round, then the x87 rewrite.
S5b comes after both, system by system, the Pi first: it is the one machine
on hand, and I75 has it as step 2.

## 5. The gate, and where the round sits

**Every group that changes source:** both Windows presets and the Linux
preset build; the hosted shadow suite, the exe-host run and the moved-base
run; `data_census --strict`, `reloc_census --check`, `width_census.py
--check`, `os_census.py --check`, `ledger_check.py`, the two shader
`--check`s; `quicksave_census.py check` for a new static.

**A picture claim** is the round's own measure: shots byte-equal, or every
different pixel counted, against the numbers in `sdl-gpu-round.md`. **A
state claim** is the ten routes' hashes. Runs are hands-off, one at a time.

**Beside the wide-image round.** That round's stage A touches no game
source; its stage B rewrites 1,046 widenings in 490 files, and
`src/render/render_shim.cpp` is likely among them (its `LowAlloc`, :70).
S4 edits the launcher, `CMakeLists.txt` and one header's comment. S5a edits
`render_sdlgpu.cpp`, `render_common.h`, `render_backend.*`, the build and
`tools/`. So S4 and S5a share almost no file with either stage, but the
owner's rule is one round at a time. Proposed in call 9: S4 now, before
stage A launches or beside it; S5a's 5E beside stage A as well (it is a
probe, like that stage's own); 5A, 5B and 5D before stage B starts or after
it ends, never during.

## 6. The owner's calls (answered 2026-11-30, but call 12's last part)

**The owner, 2026-11-30:** calls 1 to 5 "all make sense to me as built";
calls 6, 7, 9, 10 and 11 are taken as proposed; call 8, "I might have a mac
we can test a build on, but otherwise yeah we can try generating the
shaders from spirv-cross"; call 12, the build is copied into the owner's
`game\` folder "so I can check it out before we wrap s4" - S4 is not
closed until the owner has looked. **Looked, the same day:** "wording and
screen works for me" (the Graphics API page), a window played under each
entry, and the pull request opened on the owner's word. No word yet
launches S5a.

1. **The names in the box.** Proposed: "Direct3D 11", "Direct3D 12",
   "Vulkan", the same three on every system, with the one line on Linux that
   says Direct3D 11 goes through Vulkan there. The other form: on Linux the
   first entry reads "Vulkan (DXVK)" and the third "Vulkan (SDL)".
2. **Vulkan on Windows as a player's entry.** It costs 165 KB a binary and
   draws Direct3D 12's bytes (329 of 329 shots). Proposed: yes - it is the
   second road for a machine whose Direct3D 12 driver is poor, and the road
   Linux takes, under the owner's eye.
3. **The defaults.** Proposed: no change in S4. Windows: Direct3D 11. Linux:
   Direct3D 11 through DXVK-native.
4. **A road that cannot start.** Proposed: the launcher asks SDL, greys the
   entry, and starts on Direct3D 11 with a line that says so; the game keeps
   its stop. The other: the game falls back by itself and tells the launcher
   at its next start.
5. **The ledger entry.** Proposed: one, as 2.1 has it.
6. **`vulkan-toggle-round.md`.** Proposed: SUPERSEDED by this round; its V0
   measurements stay as the record they are.
7. **DXVK in the Linux release.** After 5A the tarball can lose two
   libraries and DXVK's need of Vulkan 1.3. Proposed: not before 5A is
   proved, the owner has played the backend in a window, and one release has
   carried the box with Vulkan as a choice; then the default moves, and
   DXVK-native leaves in the release after that.
8. **Metal's shaders.** Proposed: MSL text from the committed SPIR-V by
   `spirv-cross`, committed and hash-checked, no tool in the build. The
   others: `SDL_shadercross` (SDL's own translator, one more tool to pin);
   MSL written by hand (a third text to hold equal to two); a compiled
   `metallib` (needs a Mac to write).
9. **Where the round sits** beside the wide-image round (section 5).
   Proposed: S4 first; 5E beside stage A; the rest of S5a outside stage B.
10. **`FpuGuard` on ARM64.** Proposed: save and put back the control
    register as on x86, so the game's rounding cannot be changed by a
    driver, until the x87 rewrite says what the game's arithmetic needs
    there.
11. **A floor for a device.** SDL's Vulkan driver asks Vulkan 1.0 and three
    features always. Proposed: a device it refuses is a stop by name, and no
    second backend (OpenGL ES) is written for such a device.
12. **Launch.** S4's 4M item 1 is the owner's at the machine and can be done
    today. Proposed: the rest of S4 on the owner's word; S5a on a second
    word.

## 7. Not verified

- **Nothing here is built.** Every design line of sections 2 and 3 is a
  proposal.
- **`SDL_GPUSupportsShaderFormats`** was read in the header alone. Whether
  it makes a device inside, what it costs at the launcher's start, and
  whether it can say yes where the game's device then fails: 4M.
- **A machine without Direct3D 12 at feature level 11_0** is not on hand.
  The grey and the notice may have to be proved with a driver forced absent.
- **The 32-bit game under Direct3D 12 or Vulkan with its address room
  nearly full** was not measured; S3's 32-bit runs were short recipes. 2d has
  the peak sizes on short recipes (Vulkan under 1 GB of 4 GB).
- **A quicksave across the entries**: tried 2026-12-01 (2d). The key is not
  among the settings its header compares, and every load is exact.
- **Depth clip on** (5B) is expected to move no pixel, by reading the vertex
  shader. Not run.
- **V3DV's features and limits** on the Pi 4 are from memory or not known;
  5E on the Pi is the measure. No phone's driver was read.
- **Metal:** that `spirv-cross` keeps `invariant` and the `fma`s, SDL's
  binding order for MSL, Metal's default math mode and whether a line in the
  shader can set it, and whether a GitHub runner has a Metal device that
  draws and reads back - all from memory or not known. 5D and 5E answer
  them.
- **`makecontext` / `swapcontext`** on macOS ARM64 and in Android's C
  library were not looked up.
- **The launcher's 2D renderer** (`SDL_CreateRenderer`, with SDL's GPU
  renderer off) on macOS and Android was not read: which of SDL's renderers
  it gets there is I73's and I75's question, named in section 4 only.
- **The sizes of 2.1** are of SDL alone, before the backend's file was in
  the build (`sdl-gpu-round.md` 6b.1). 4A measures the release's binaries.
- **How long each group takes.** A guess, not an estimate: S4 is two or
  three days with its comparison; S5a's four code groups a day each, and the
  probe's answers as fast as its machines can be reached.
