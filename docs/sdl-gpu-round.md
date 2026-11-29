# The SDL GPU render backend: a round, begun (IDEAS I63)

**Status: IN PROGRESS, 2026-11-28.** Stage S1 is built and measured on the
Linux laptop (branch `feat/renderer-sdl-gpu`): a second GPU half behind the
recorded frame, on SDL3's GPU API, chosen by `BOF3X_RENDER_API=sdlgpu`.
Direct3D 11 stays the default and is not changed in what it draws. Sections 2
to 5 are measured or built; section 6 is a plan; section 7 lists what is not
checked. Nothing here was built or run on Windows, and no frame of this
backend has been seen in a window. **The branch is not merged, by the
owner's word (2026-11-28): not until the Radeon fault is examined.** **The
fault is examined and the backend no longer shows it** (section 5.3, the
evening of 2026-11-28): the two draws of the draw by texel, one straight
after the other in one render pass, left 8 x 4 blocks of pixels on the
laptop's Radeon that differed from run to run. The draw by texel is now one
draw where its blend allows, and two with a new pass between them where it
does not (section 4.1). **The owner, 2026-11-28 (evening): the branch
merges into `main` after stage S3, and the launcher's setting waits until
then too** (section 6).

## 1. What is asked

The owner, 2026-11-28: start the work towards a renderer that does not
depend on one kind of hardware or system. IDEAS I63 names SDL3's GPU API as
the proposed road: SDL3 is in the build already, and one backend of ours
reaches Vulkan (Linux, Android, the Raspberry Pi), Direct3D 12 or Vulkan
(Windows) and Metal (macOS). Three ideas wait on it: I63 itself, I73 (macOS)
and I75 (Android), where DXVK-native cannot go.

I63's outcome of 2026-11-18 read two gaps in SDL 3.4.16's source, and both
still stand:

- **No Direct3D 11.** SDL's backends are Vulkan, Direct3D 12 and Metal
  (`src/gpu`). Its Direct3D 12 backend asks feature level 11_0 and resource
  binding tier 2 (`SDL_gpu_d3d12.c:116`, `:8664`); today's renderer accepts
  feature level 10_0. So this is a second backend beside Direct3D 11, not a
  replacement for it, until the owner decides otherwise (section 6, call 2).
- **No second-source blend factor** (`SDL_gpu.h:1238..1251`), which DIV-0160's
  draw by texel uses under Direct3D 11. Section 4 is how that draw is made
  here, and section 5 is the measure that it gives the same picture.

## 2. The interface the recorded frame asks of a GPU half

Written down from `render_d3d11.cpp` as it stood (I63's first step). The
game-facing half (`render_shim.cpp`) is not changed by this round: it records
a frame and hands it over at the present.

| What | Direct3D 11 (`render_d3d11.cpp`) | SDL GPU (`render_sdlgpu.cpp`) |
|---|---|---|
| The calls | `render_backend.h`: `InitBackend`, the present and in-between hooks, `SaveFrame`, `SweepReleased`, the target's size and scale, `RequestScale`, `SetRescaleHook`, and off Windows `PresentMovie` | the same |
| A draw | pre-transformed `Vertex` lists (triangles, lines, points); no depth, no culling; one dynamic vertex buffer a frame | the same; the buffer is filled in a copy pass with `cycle` |
| State of a draw | a blend state by (src, dst), a flag word and alpha test in a constant buffer | a pipeline by (topology, blend), made once and kept; the flag word pushed as uniform data |
| A texture | `UpdateSubresource` of B8G8R8A8, and an R8 plane for bit 15 (DIV-0160) | a copy pass, which ends the scene's render pass; a snapshot is not sent again while the texture holds it (`Surface::gpu_serial`) |
| A clear in the frame | `ClearRenderTargetView` | the next render pass opens with a clear |
| A grab (DIV-0125) | `CopySubresourceRegion` from the target | a copy pass between two render passes |
| The draw by texel (DIV-0160) | one draw, dual-source blending | two draws (section 4) |
| An unbound texture slot | none bound; the shader asks the texture's size | a 1 x 1 stand-in, and flag 256 says the bit-15 plane is bound |
| The present | the target onto the swap chain by `PresentRect`, point or linear | the same rectangle onto SDL's swap chain texture |
| The read-back | a staging texture, `Map` | a download transfer buffer, a fence waited for |
| The movies (Linux) | a texture with mips made by `GenerateMips` | the same, `SDL_GenerateMipmapsForGPUTexture`; a shot draws once more into a texture, since a swap chain texture is not read back |
| The shaders | HLSL in the file, DXBC in `shaders_compiled.h` (`tools/compile_shaders.py`) | GLSL 4.50 in the file, SPIR-V in `shaders_spirv.h` (`tools/compile_shaders_spirv.py`) |
| The look (DIV-0043) | `satpixie.cpp`: four passes, a parameter block of 80 bytes | the same four passes and block (`satpixie_params.h`), the shaders in GLSL; drawn, not yet compared (section 5.4) |
| `BOF3X_PIXEL_OFFSET` | compiled at start-up on Windows | **not built**: asking for it stops by name |

## 3. What was built (stage S1)

- **`render_backend.h` / `.cpp`**: the calls the game makes, and the switch.
  `BOF3X_RENDER_API` is read once: unset or `d3d11` is Direct3D 11, `sdlgpu`
  is this backend, anything else stops the game. On Windows `sdlgpu` stops by
  name: the Windows build's SDL has no GPU API yet (section 6, S3). The six
  files that included `render_d3d11.h` include `render_backend.h`;
  `InitD3d11` is `InitBackend`.
- **`render_common.h` / `.cpp`**: what both GPU halves do the same way, moved
  out of `render_d3d11.cpp` with no change: the surface's pixels made
  B8G8R8A8 (`Convert`), the rule that merges draws (`SameState`), the factor
  pairs of the draw by texel (`StpFactors`), the present's rectangle
  (`PresentRect`), the BMP writer, the look asked for, the x87 guard. So the
  second backend has one text of each, not a copy to keep equal.
- **`render_d3d11.cpp`** is in `namespace render::d3d11` and uses the shared
  file. Its shaders are not touched (`compile_shaders.py --check` passes).
  Its shots of `textureglitch_ab` are the same bytes on four runs of this
  branch's builds.
- **`render_sdlgpu.cpp`** (Linux only: `tools/linux_probe/linux_tree.py`
  `LINUX_ONLY`): the scene, the grabs, the draw by texel, the present, the
  SatPixie look, the read-back, the movies, the in-between hook, the scale
  change.
- **`satpixie_params.h`**: the look's parameter block and its knobs
  (`BOF3X_SATPIXIE`), read once for either backend; `satpixie.cpp` keeps them
  and its HLSL is not touched.
- **The build**: `SDL_GPU` is on off Windows (its Vulkan backend alone);
  `SDL_RENDER_GPU` stays off, so the launcher's 2D renderer keeps the drivers
  it was measured on. The shaders need no compiler at build time or at
  start-up: `shaders_spirv.h` is committed (eight shaders), the game checks
  each source's sha256 against it at start-up, and CI runs
  `tools/compile_shaders_spirv.py --check`. Writing the header needs
  `glslangValidator` (on this laptop: `/usr/bin/glslangValidator`).
- **Two diagnostics.** `BOF3X_SDLGPU_STATS=1` logs one line every 600
  presents: render passes, draws, texture sends, and the draw by texel's
  single draws, runs and triangles. `BOF3X_SHOT_PICTURE=1` makes a saved
  frame the picture as the window shows it - the present's scaling and the
  look included - where a saved frame is otherwise the target.
- **One more switch, a developer's:** `BOF3X_SDLGPU_TEXEL=single` (section
  4.1; `exact` is the default and any other word stops the game).
- **`tools/quicksave_census.py`** has rows for the new files (not run: it
  reads the Windows build's objects).

**Not a ledger entry at this stage.** The ledger's own rule leaves out
"renderer changes that produce the same image at the same time"; the switch
is a developer's, with no launcher control. A launcher option, when there is
one, is new behaviour for a player and is the owner's call 1 below.

**A fault of the tree found on the way: D442**
([`known-defects.md`](known-defects.md)). The quick menu gave a C runtime
block to `Gfx_StoreImage`, which needs an address below 4 GB; on llvmpipe
with this backend in the process the block lay above, and the game stopped
at the title's load. Fixed in `quick_menu.cpp`; not a fault of the backend,
and not limited to it.

## 4. Two things the API made different

### 4.1 The draw by texel without a second-source factor

Under Direct3D 11 a blended draw of a texture that carries bit 15 is one
draw: the pixel shader writes the colour and, as a second output, the two
blend factors for that pixel - the draw's own D3DBLEND pair where the nearest
texel has bit 15, and (cover, 1 - cover) where it has not.

Here it is one of two forms, by the draw's blend (since the evening of
2026-11-28; before that every such draw was the second form, with no new
pass):

**SRCALPHA / INVSRCALPHA: one draw** (flag 2048), in the draw's own blend
state. A texel the draw does not blend writes the cover as its alpha, and
SRC_ALPHA / ONE_MINUS_SRC_ALPHA is then (cover, 1 - cover) for it: the sum
the dual-source draw makes, factor for factor. No order question, and no
overlap test. This is most of the draws by texel (section 5.2).

**Any other pair: two draws of the same triangles**, with one shader:

1. flag 512: texels the draw blends are kept, the others discarded; the
   pipeline's blend is the draw's own pair.
2. **A new render pass** (the first is ended and one that loads the target
   is begun). Section 5.3 says why: without it the Radeon's result differed
   from run to run.
3. flag 1024: the other texels are kept and the blended ones discarded; the
   colour's alpha is the cover and the blend is SRC_ALPHA /
   ONE_MINUS_SRC_ALPHA.

Each pixel of a triangle is written by one of the two, by the same sum the
dual-source draw makes. **Order:** two triangles that lie over each other
must be drawn in their order, and two draws of a whole batch would put every
triangle's first draw before any triangle's second. So the pair is drawn for
each run of consecutive triangles of which no two can cover a common pixel
(`Overlap`), at most 64 triangles a run. Two triangles share a run only when
they share an edge and lie on opposite sides of it (the halves of a quad,
two quads of a grid), or a line keeps them an eighth of a pixel apart. The
first form of the test let any two that only touch share a run; five pixels
on a tree's edge in `textureglitch_ab` then differed from Direct3D 11's by
up to 14 steps in both runs made with it, and in none of the runs made
since. (That reading is not certain: the fault of 5.3 moved small groups of
pixels in those runs too.)

**A third form, not the default: `BOF3X_SDLGPU_TEXEL=single`.** Any pair
whose destination factor is one number for the three channels (ZERO, ONE,
SRCALPHA, INVSRCALPHA) in one draw (flag 4096) under ONE / SRC_ALPHA: the
shader multiplies the colour by the pixel's source factor and writes the
destination factor as alpha. That leaves two draws only for SRCCOLOR and
INVSRCCOLOR: 113 runs in 600 presents of `textureglitch_ab`'s field, where
the default makes 4,122. **Its cost is exactness:** the product is made in
the shader and rounded to the target's 8 bits before the blend adds it,
where a blend state multiplies first. On llvmpipe `textureglitch_ab` then
differs from Direct3D 11's in 3 of 36 shots (3,669 pixels, one of them by
more than one step; `f00120` to `f00240`), where the default is byte-equal
in all 36. On the Radeon six runs of the short recipe with it were
byte-equal to each other. (Those seven runs were of a build that made the
SRCALPHA / INVSRCALPHA draws this way too. The switch as built now was run
once on the Radeon, the short recipe: exit 0, 940 passes and 113 runs in 600
presents; not on llvmpipe.) Kept as a measured option for call 5 of section 6.

**One difference, in a channel nothing reads:** where a draw by texel
writes a texel it does not blend, the target's alpha is the cover, where
Direct3D 11 writes the colour's alpha. The
present, the grabs' shader, the frame save and SatPixie's first pass read the
target's red, green and blue alone.

### 4.2 The position's arithmetic

A vertex one unit in the last place away is, on a few edges, a different
pixel. The GLSL vertex shader therefore makes the position by the operations
DXVK makes of Direct3D 11's compiled shader, in their order - read from the
SPIR-V DXVK dumps (`DXVK_SHADER_DUMP_PATH`): the two sums, the division, an
`fma` for each of FXC's two `mad`s, the position `invariant`, nothing marked
`precise`. Two other spellings were tried and moved pixels on the Radeon
(three, with `precise` and a plain `* 2.0 - 1.0`). Again not certain: those
runs were made while the fault of 5.3 moved pixels from run to run, and the
spellings were not tried again after it. The form kept is the one that is
the same operations by reading.

## 5. Measured (2026-11-28, the Linux laptop)

AMD Radeon Vega 8 (RADV) and llvmpipe 26.0.8 (Mesa's software Vulkan driver,
picked by `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`). The ELF is
the branch's build; Direct3D 11 is DXVK-native v3.1.1 as on `main`. Each run:
`tools/input_run.py RECIPE --host linux --direct --only-slot0 --env
BOF3X_SCALE=2 --lang en-US`, headless (SDL's offscreen video driver), the
shots written by the game from the target (`BOF3X_SHOT_DIR`), 640 x 480. Runs
and the compare scripts' output: `~/bof3x-runs/sdlgpu1128/` (not in the
repository). llvmpipe matters here because it computes what the shaders and
the blend say, with no card's rounding.

### 5.1 The two backends against each other

**The first run.** `bridgeWalk` plays to its end under `sdlgpu`, exit 0, in
78 s - the same time as under Direct3D 11.

**The shots, Direct3D 11 against SDL GPU, the build with section 4.1's
forms** (the evening's; Direct3D 11's runs are the morning's, its code
unchanged; one run of each on llvmpipe, two of SDL GPU on the Radeon; a cell
is "shots byte-equal of shots; the most pixels that differ in one shot of
307,200; pixels over one step in all shots"):

| Recipe | llvmpipe | Radeon | The Radeon's two runs |
|---|---|---|---|
| `textureglitch_ab` | **36 of 36** | 1 of 36; 1,244; 2 | byte-equal |
| `combat_ab` | **43 of 43** | 3 of 43; 303; 0 | byte-equal |
| `dragonTransform_ab` | **73 of 73** | 2 of 73; 275; 3 | byte-equal |
| `worldMapAndAreaTransition_ab` | **35 of 35** | 2 of 35; 762; 7 | byte-equal |
| `shop_ab` | 34 of 35; 80; 80 | 2 of 35; 543; 0 in the first run | byte-equal but `f02880` |

`shop_ab`'s shot `f02880` is not the renderer: the text box holds one more
or one fewer letter of "Good morning" from run to run. The route waits on a
sound there, the known exception of the state-hash comparison
([`STATUS.md`](STATUS.md), "`shop`'s jingle window"). It is the 80 pixels on
llvmpipe and the 260 between the Radeon's two runs. Every other shot of the
five recipes is byte-equal on llvmpipe: 221 of 222.

The two backends draw the same picture wherever the arithmetic is exact. On
the Radeon they differ in the draw by texel, by one step in a channel: with
that draw off (`BOF3X_OFF=StpBlend`) `combat_ab`'s 43 shots were byte-equal
(the morning's build), and 512 of the 654 differing pixels of its shot
`f00600` lay on bit-15 texels (`BOF3X_STPVIEW`). That is the card's rounding
of a dual-source blend against a fixed blend;
[`vulkan-toggle-round.md`](vulkan-toggle-round.md) 2a already measured that
dual-source draws differ between two cards under one API. Which of the two
this card rounds "right" is not decided here. The pixels over one step are
few (12 in 222 shots) and the same in both runs; they were not looked at one
by one.

**The game hands both the same frames:** `BOF3X_FRAMEHASH=1` logs 2,175
frame hashes for `textureglitch_ab`, the same file under Direct3D 11 and
under two SDL GPU runs.

### 5.2 The cost of the two draws

`BOF3X_SDLGPU_STATS=1`, a present, from each recipe's lines of 600 presents
on the Radeon (the lowest and the highest line):

| Recipe | Draws | Render passes | By texel in one draw | Runs in two draws |
|---|---|---|---|---|
| `textureglitch_ab` | 33 to 88 | 8 to 21 | 15 to 36 | 7 to 19 |
| `combat_ab` | 26 to 85 | 2 to 12 | 9 to 21 | 1 to 11 |
| `dragonTransform_ab` | 27 to 143 | 4 to 7 | 21 to 66 | 1 to 4 |
| `worldMapAndAreaTransition_ab` | 56 to 206 | 8 to 18 | 37 to 171 | 6 to 16 |
| `shop_ab` | 57 to 228 | 3 to 31 | 44 to 79 | 1 to 28 |

Before the evening's change every draw by texel was runs of two draws under
the cautious overlap test: `textureglitch_ab`'s field made 570 to 1,140
draws a present in 280 to 560 runs. Each run now costs a render pass, and
most draws by texel are one draw. No frame time was measured; the recipes
ran in the same wall time as under Direct3D 11, which says only that the
game's own pacing was kept.

### 5.3 Traced: on the Radeon, two runs differed

**What was seen (the morning).** `textureglitch_ab`, 36 shots, the same
binary, the draw by texel as two draws in one pass:

| Runs | Result |
|---|---|
| Direct3D 11, four runs | the same bytes |
| SDL GPU, three runs | two the same; the third differs from them on 33 pixels in 3 shots, 26 of them by more than one step, an 8 x 4 block at (464..471, 456..459) of shot `f00840` among them |
| SDL GPU, `RADV_DEBUG=nofastclears`, three runs | one differs from the other two on 27 or 28 pixels (the same block) |
| SDL GPU, `RADV_DEBUG=nodcc`, three runs | the same bytes |
| SDL GPU, `RADV_DEBUG=nodcc,nofastclears`, two runs | the same bytes; one pixel differs from the `nodcc` runs |
| SDL GPU, `BOF3X_OFF=StpBlend`, two runs | the same bytes |

Four more runs with `BOF3X_SHOT_PICTURE=1`, whose shots sample the target
where the others copy it, split two and two: it is the rendering, not the
read-back. The game hands the backend the same frames in both outcomes: the
two frame-hash runs of 5.1 are one of each (29 pixels apart, the same hash
file).

**What was done (the evening).** A short form of the recipe (its first 900
frames, through `f00900`; 40 s a run) shows the block of `f00840` in about
half its runs. Against Direct3D 11 the runs with the block are the wrong
ones (30 pixels over one step; the runs without it 4). Every pixel that
moves lies in a block 8 wide and 4 high on the target's 8-pixel grid. Runs,
scripts and the driver's source as read: `~/bof3x-runs/radeon1128/`.

| Tried | Runs | Result |
|---|---|---|
| SDL's memory defragmentation, logged from inside SDL (a line in `VULKAN_INTERNAL_MarkAllocationsForDefrag` and one in `VULKAN_INTERNAL_DefragmentMemory`, in the build tree's copy, since put back) | 2 | both with the block; SDL looks for fragmented blocks three times a run and copies nothing. **Not the cause** (the morning's suspect) |
| `SDL_WaitForGPUIdle` after every submit, so that no clean-up of an earlier frame is still to come | 4 | 2 with the block, 2 without. **Not SDL's clean-up timing** |
| The Khronos validation layer 1.4.341 with its synchronization checks (the package unpacked beside the runs, not installed) | 1 | with the block; the layer reports nothing but its own settings warning. **No rule of Vulkan is broken that the layer sees**, by SDL or by this backend |
| `RADV_DEBUG=zerovram` | 4 | 2 with, 2 without: **not memory left over** |
| `RADV_DEBUG=nobinning` | 4 | 3 differ from the fourth (another 20 pixels) |
| `RADV_DEBUG=nodcc` | 3 | the same bytes |
| `BOF3X_OFF=StpBlend` | 4 | the same bytes |
| The pass ended and begun again **after** each pair of draws | 4 | 2 with the block, 2 without |
| The pass ended and begun again **between** the two draws of each pair | 4 | the same bytes; 2 pixels over one step against Direct3D 11 |
| Both | 5 | the same bytes as the row above |

**What that says.** The fault needs three things together: the Radeon's
colour compression of the target (DCC), the draw by texel as two draws, and
the second draw coming straight after the first in one render pass. The two
draws are the same triangles under two blend states, each discarding the
pixels the other writes, so both write part of the same compression blocks.
Ending the pass between them makes the driver flush the colour buffer and
its compression data (a barrier from COLOR_ATTACHMENT_OPTIMAL), and the
result is then the same in every run and nearer Direct3D 11's than either
outcome was. **Where the fault lies below that is not known:** the driver
(Mesa 26.0.8, RADV, `RAVEN`) or the card. The driver's source sets an
"overwrite combiner" for compressed targets (`radv_cmd_buffer.c`,
`CB_DCC_CONTROL`), which by its name joins writes to one block; it is a
candidate by reading alone, and no measure here points at it. Not tried:
another AMD card, another Mesa, a small program outside the game that shows
it (what a report to Mesa needs), Direct3D 12.

**What the backend does now** (section 4.1): most draws by texel are one
draw, and the rest have the new pass between their two. With that:

- the short recipe, five runs: the same bytes;
- the five recipes in full, two runs each on the Radeon: byte-equal run to
  run but `shop_ab`'s known shot (5.1's table), `textureglitch_ab`'s 36
  shots among them;
- llvmpipe: byte-equal to Direct3D 11's as before (5.1's table).

**What is not shown:** that no other pair of draws the game makes can meet
the same fault. Two draws of the same triangles one after the other, each
discarding part, is this backend's own pattern and Direct3D 11's path has
none like it (its four runs were the same bytes, on DXVK and the same
card). A draw of the game's own that happens to do the same was not looked
for. Seven runs of `textureglitch_ab`'s frames with the same bytes, where
about half differed before, is the evidence; it is not a proof for every
scene.

### 5.4 The SatPixie look

`combat_ab` under `sdlgpu` with `BOF3X_PRESENT=satpixie` and
`BOF3X_SHOT_PICTURE=1`: exit 0, 43 shots of the picture as shown. Looked at
(one shot beside Direct3D 11's plain one): the scan lines, the vignette and
the trail behind a moving sprite are there, and the log has the look's line
with the preset's defaults. **Not compared with Direct3D 11's look**: a shot
there is the target before the look, and `BOF3X_SHOT_PICTURE` is this
backend's alone. That comparison is S2's.

## 6. The stages, and the owner's calls

| Stage | What | State |
|---|---|---|
| S0 | The interface written down; SDL's GPU API read against it | done (section 2) |
| S1 | The backend on Linux behind `BOF3X_RENDER_API`: scene, grabs, draw by texel, present, look, read-back, movies | built and measured (sections 3 to 5); 5.3 traced and avoided 2026-11-28 |
| S2 | What S1 did not run: the look against Direct3D 11's (a shown-picture shot there too), the wide picture and the scale change, the in-between frame, the movies' picture and shot, a window on the laptop's desktop (Wayland: resize, the window modes, vsync, a minimised window), frame times, the ten state-hash routes | not started |
| S3 | Windows: SDL's GPU API in the Windows build (Vulkan first; Direct3D 12 needs the shaders as DXIL, from the SPIR-V by SDL_shadercross or from a second source), the renderer handed the SDL window and not the HWND (`game_window_win32.cpp` hands `g_hwnd`), every recipe's shots against Microsoft's Direct3D 11 | not started |
| S4 | A setting in the launcher, its ledger entry, and which backend is the default where | the owner's calls |
| S5 | The systems that need it: ARM64 Linux (the Pi), Android, macOS (the shaders as MSL; `FpuGuard` is x87 and needs its ARM form) | I73, I75 |

**The owner's calls** (none blocks S2; 1, 2 and 3 answered 2026-11-28):

1. **A player's setting, and its name.** `vulkan-toggle-round.md` proposed a
   "Graphics API" box with "Direct3D 11" and "Vulkan", by DXVK on Windows.
   This backend is another way to the same word. Proposed: one box, and what
   stands behind "Vulkan" on Windows is decided by S3's measure.
   **Answered 2026-11-28 (evening): no box until after S3**, which is also
   when the branch merges into `main`. The box is possible today on Linux
   alone (the backend is chosen at start-up by `BOF3X_RENDER_API`, and the
   launcher hands its settings to the game as such variables; the Windows
   build has the backend compiled out). Still to settle when it is built:
   the two names a player reads - on Linux both choices reach Vulkan, one
   through DXVK - and its ledger entry.
2. **Linux: DXVK-native or SDL GPU as the default.** SDL GPU would drop two
   libraries from the tarball (`libdxvk_d3d11.so.0`, `libdxvk_dxgi.so.0`) and
   DXVK's Vulkan 1.3 requirement; SDL's Vulkan backend asks Vulkan 1.0 with a
   short list of features (`SDL_gpu_vulkan.c:12263`), four of which a caller
   may decline by property (`SDL_gpu.h:237`). Proposed: no change until 5.3
   is traced, S2 is done and every route's shots are compared; then the
   owner's play decides. **Answered 2026-11-28: agreed** - DXVK-native stays
   the Linux default until the Radeon fault is traced. (Traced the same
   evening, section 5.3; the call is open again, with S2 still to do.)
3. **The one-step difference of 5.1.** It exists only against a dual-source
   blend on real hardware. Proposed: accept it, counted, as the toggle
   round's gate did for `linear` ("counted, not waved through").
   **Answered 2026-11-28: accepted, counted.**
4. **GLSL as the second shader source.** Two texts of each shader must now
   agree (HLSL for Direct3D 11, GLSL for SDL GPU). The other road is one
   HLSL text for both, compiled by DXC or SDL_shadercross at build time,
   which needs a tool this laptop and CI do not have. Proposed: keep GLSL
   through S2, decide at S3, where Direct3D 12 needs DXIL in any case.
5. **The cost of the draw by texel** (5.2). It was a thousand draws a
   present in a field scene; with section 4.1's forms it is 30 to 230 draws
   and up to 31 render passes. `BOF3X_SDLGPU_TEXEL=single` takes most of the
   remaining passes away and costs byte-equality with Direct3D 11 on
   llvmpipe (3 shots of 36 in the one recipe run with it). Proposed: keep
   the exact form as the default; look again only if a frame time measure
   (S2) says the passes matter.
6. **A report to Mesa** of 5.3's fault. It needs a small program that shows
   it outside the game, which is not written. Proposed: not now; the backend
   no longer depends on it.

## 7. Not verified

- **Windows**: nothing was compiled or run there. `render_backend.cpp`,
  `render_common.cpp`, the edited `render_d3d11.cpp` and `satpixie.cpp` are
  in the Windows list; CI's Windows builds are their first compile.
- **The 32-bit build** takes the same files; not built here.
- **A real window.** Every run was headless on SDL's offscreen driver:
  resize, the window modes, vsync, focus loss and a minimised window are
  S2's.
- **The wide picture (DIV-0041), a scale other than 2, the in-between frame
  (DIV-0230)**: the code is there and was not run.
- **The movies' picture**: drawn in every run (the logo movies); its shot
  (`MoviePicture::shot`) was not compared with Direct3D 11's.
- **The grabs (DIV-0125), a second grab of one page, lines and points by
  texel**: whether a recipe run here reaches them was not checked.
- **Frame times, start-up time, memory.**
- **The slow checks** (`linux_tree.py --check`, `fnptr_census.py --check`)
  were left to CI, as this machine's notes say.
- **The state hash**: the renderer writes no game memory but through the
  rescale hook; the ten routes were not run against their references under
  `sdlgpu`.
- **Other callers like D442's**: places that hand a C runtime block to a
  function of the game's that takes a 32-bit address were not searched for.
