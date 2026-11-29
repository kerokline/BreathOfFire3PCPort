# Code review: the SDL GPU backend, stages S1 and S2

**Status: REVIEW, 2026-11-29 (the Windows desktop).** A read of branch
`feat/renderer-sdl-gpu` at `e4b39630` against `main` (12 commits, 34 files),
for the laptop to pick up. The round itself is
[`sdl-gpu-round.md`](sdl-gpu-round.md); this file adds what a second reader
found, and the first Windows build of the branch. Nothing here was run in
the game: it is a read of the code and two builds and checks.

## 1. Verdict

The branch also builds clean on Windows for the first time (section 4).
No correctness bug found in what the round claims. The refactor of
`render_d3d11.cpp` is a move, not a rewrite. The SDL GPU half follows
Direct3D 11's frame step by step, and where it differs the file's header
says why. The findings below are a performance risk on a path no recipe
reaches yet, two robustness nits, and follow-ups the round already lists.
Nothing blocks S3.

## 2. What was checked, and how

| Checked | How | Result |
|---|---|---|
| The parts moved to `render_common.cpp` (`Convert`, `MaskBits`, `Channel`, `SameState`, `StpFactors`, `LookWanted`, `FpuGuard`, the present's rectangle, the BMP writer) | The diff read side by side with the removed text | The same code. `Convert` now returns the bit-15 plane instead of setting `g_scratch_has_stp`, and `PutStp` takes it as an argument: the same behaviour |
| `render_d3d11.cpp`'s present with `BOF3X_SHOT_PICTURE` unset | Read | The same draws as `main`: `out` is `g_window_rtv`, and `ShownToWindow` returns at once |
| `BOF3X_SHOT_PICTURE` on Direct3D 11 | Read | `g_shown` is B8G8R8A8 and the client's size, the same as the back buffer after `WindowBuffers`. So `CopyResource` is valid under both DISCARD and FLIP_DISCARD |
| `render_backend.cpp` dispatch | Read | Windows always takes `d3d11::`. Linux reads `BOF3X_RENDER_API` once. `PresentMovie` before `InitBackend` reads it too, so the movies and the set-up cannot take different backends |
| The GLSL scene shader against the HLSL `kSceneShader` | Read line by line | It matches. `roundEven` is what FXC's `round` compiles to (`round_ne`). The `Fmod` emulation is section 4.3's. `DestFactor` handles only the factors that are one number, and flag 4096 is set for no other |
| The draw by texel's three forms (section 4.1) | Worked through the blend equations | 2048 (SRCALPHA / INVSRCALPHA, one draw) gives the dual-source draw's sum, factor for factor. In the two-draw form, each pixel is written by one of the two draws, because `blended` comes from the nearest texel |
| `Overlap` | Read | A separating-axis test over both triangles' edges, which is complete for two triangles. The shared-edge case is right. The margin is in game pixels, so it is more cautious at scale 2 and above. A zero-area triangle has no fragments, so treating it as no overlap is right |
| The snapshot cache in `Bind` (`gpu_serial`) | `render_shim.cpp` read | Correct: `next_serial` is set only in `InitShim` and is never rewound. The quicksave census keeps the shim's state across a restore |
| Upload memory (`Upload`, cycle on the first map of a frame) | Read against SDL's rules | Correct: all of a frame's copies are in one command buffer, which is submitted after the last write |
| Grabs (DIV-0125): a pending clear, a rectangle partly off the target | Compared with Direct3D 11's `Grab` | The same |
| D442's fix in `quick_menu.cpp` | Compared with `Gfx_StoreImage` (`d3d.cpp:1964`) | The same copy for the two fixed rectangles: rows 0x800 bytes apart, `w * 2` bytes a row. The original's lack of bounds checks does not matter here: both rectangles lie inside the shadow |
| `tools/compile_shaders_spirv.py --check`, `tools/compile_shaders.py --check` | Run here | Both pass (8 and 3 sources) |
| The shaders' sha256 on a CRLF checkout | `core.autocrlf=true` here, so `render_sdlgpu.cpp` is CRLF | No risk for S3: `compile_shaders.py` uses the same LF rule, and Direct3D 11's check already passes on Windows |
| **The Windows 32-bit build** | `cmake --preset i686 && cmake --build build` in a clean worktree | See section 4 |

## 3. Findings

### F1 - The draw by texel puts every line or point in a run of its own (performance, unmeasured)

`render_sdlgpu.cpp`, `Draw`, the loop at the end: `if (s.topology != 0)
joins = false;`. For a line list or point list drawn by texel, each primitive
becomes its own run. Each run is two draws with `EndPass(); Pass();` between
them, so a list of N lines costs 2N draws and N render passes. A field scene
with a few hundred such lines would bring back the cost that section 4.1
removed for triangles.

The round's section 7 says it was not checked whether a recipe reaches lines
or points by texel, so this may never happen. Proposed:

- Count it: add the line and point runs to the `BOF3X_SDLGPU_STATS` line as a
  number of their own, and run the state-hash routes once with the stats on.
- If any appear, apply `Overlap`'s idea to lines: two segments that share no
  pixel can share a run. Or, simpler, find out whether Capcom's code ever
  sends a textured, blended line with a bit-15 page.

### F2 - The movies' early device fixes the present mode (nit)

`MovieOnStack` makes the device with `early.vsync` from `BOF3X_VSYNC`, and
`InitOnStack` keeps that device without calling
`SDL_SetGPUSwapchainParameters` again with `options.vsync`. Today both come
from the same variable, so they agree. If `ReadOptions` ever takes vsync from
another source (the ini, a launcher setting in S4), the SDL GPU half would
keep the movies' mode without saying so. Direct3D 11's `MovieOnFiber` has the
same shape, so this is shared. Proposed: in `InitOnStack`'s keep-the-device
branch, call `SDL_SetGPUSwapchainParameters` again when `options.vsync`
differs, or stop with `Fatal` when they differ.

### F3 - `BOF3X_SHOT_PICTURE` saves the last shown picture while minimised (nit, diagnostic only)

In both backends, when there is no swap-chain texture (minimised, or the
window is gone), `g_shown` is not drawn. A `SaveFrame` then writes the
picture from before. It is a developer's switch, but a recipe shot taken
while minimised would be stale without a log line. Proposed: log once when
`SaveOnStack` / `SaveOnFiber` writes a `g_shown` that is older than the last
present.

### F4 - The open items the round already lists (no new work, only agreement)

- **Other places like D442.** The grep here found at least ten local
  `Addr()` / `Low32()` helpers in `src/game` (`area_111.cpp`, `battle_*.cpp`,
  `sound.cpp`, and others). Each one turns a pointer into a 32-bit word. The
  D442 hazard is a C runtime block that reaches one of them. That search is
  worth a round of its own on the Linux ELF, apart from this branch.
- **Lines and points by texel, the second grab of a page**: see F1. The
  recipes may not reach them.
- **The owner's eye on a window** (5.6): still owed. Nothing in this read
  replaces it.

## 4. The first Windows build of the branch

**It builds.** `cmake --preset i686 && cmake --build build` on a clean
worktree of `e4b39630`, with llvm-mingw (`i686-w64-mingw32-clang++`), the
machine's usual toolchain: 1,440 steps, exit 0, **no errors**. It writes
`bof3x.dll`, `bof3x.exe` and the launchers. `render_backend.cpp`,
`render_common.cpp`, the edited `render_d3d11.cpp` and `satpixie.cpp`, and
`quick_menu.cpp` (D442) compile **with no warnings**. The warnings in the log
come from SDL's own sources and from files that this branch does not touch.
So the first item of the round's section 7 ("nothing was compiled or run
there") is now half done: it compiles on Windows, but it was **not run**
there. No recipe and no shot was run under the Windows build.

**The quicksave census** (`tools/quicksave_census.py check` on that build):
every static of the branch's new and changed render files has a rule
(`render_backend.cpp`, `render_common.cpp`, `render_d3d11.cpp`,
`satpixie.cpp`, with the new `SatpixieKnobs()::read`). The run still exits 1,
with **778 statics in other files that have no rule** (`field_7.cpp` 41,
`sound_ours.cpp` 24, `map_rim.cpp` 24, `snapshot.cpp` 20, `quick_menu.cpp`'s
older statics, `interp.cpp`, and others). None of them are statics this
branch added. So the census is out of date on `main` too (not checked by
building `main` here). That is a job of its own, and not this branch's.

## 5. What this review did not do

- It did not run the game under either backend. The pixel claims of sections
  5.1 to 5.8 are the laptop's, and this file takes them as written.
- It did not compile `render_sdlgpu.cpp`. On Windows that file compiles to
  nothing (`#ifndef _WIN32`), and the Linux build stays the laptop's.

## 6. What the laptop did with the findings (2026-11-29)

Built and run on the Linux laptop, the branch's ELF; the round's section 5.9
has the same in short.

| Finding | Done | How it was checked |
|---|---|---|
| F1 | **The path cannot be reached from the game, and is now counted and named.** By reading: a draw by texel needs a bound texture, and each of the game's six line handlers and its one point handler unbinds it before the draw (`d3d.cpp`: `DrawLines` for F2 and F4, `D3d_DrawLineG2`, `F3`, `G3`, `G4`, and the point's branch of the tile handler - `SetTexture(0, 0)` in each). Those are every caller that hands `DrawVertices` type 1 or 3 (one and five sites). `BOF3X_SDLGPU_STATS`'s line has the count of such runs, and the first one is logged whether the counts are on or not. So `Overlap` for lines was not written | 14 routes under `sdlgpu` with the counts on (the ten state-hash routes, `textureglitch_ab`, `bridgeWalk`, `bossAndFlash`, `camera_rotate`): exit 0, no line or point run in any, and no line or point pipeline made at all - at scale 2 a line is drawn as quads (DIV-0079). One more run at scale 1 (`--wide 1`, the short recipe): the same |
| F2 | The set-up sets the present mode again when its vsync is not the movies' (`SetPresentMode`, `InitOnStack`). The mode has a log line of its own | Not reached: both read `BOF3X_VSYNC` today. The line itself: `vsync` with the variable set, `mailbox` without, one run of each |
| F3 | Both backends log once when a saved frame is a shown picture older than the last present | Not reached on this system: a minimised Wayland window still gets its swap-chain texture (the round's 5.6: the shots went on through the minimise). Read only; the Direct3D 11 half is not compiled on Windows yet with this edit |
| F4 | No work, as the review says. The search for other callers like D442's stays open | - |

After the edits the short recipe's 15 shots under `sdlgpu` are byte-equal to
Direct3D 11's on llvmpipe, as before.
