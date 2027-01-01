# The SDL GPU render backend: a round, begun (IDEAS I63)

**Status: IN PROGRESS, 2026-11-28.** Stages S1 and S2 are built and measured
on the Linux laptop (branch `feat/renderer-sdl-gpu`): a second GPU half behind
the recorded frame, on SDL3's GPU API, chosen by `BOF3X_RENDER_API=sdlgpu`.
Direct3D 11 stays the default and is not changed in what it draws. Sections 2
to 5 are measured or built; section 6 is a plan; section 7 lists what is not
checked. **S3 is run on Windows but for a person's eye (6c, 2026-11-29):**
Direct3D 12 and Vulkan draw the same bytes, and Direct3D 11's but for the
draw by texel's one step; the movies and the Win32 window path work; the
look's grain under Vulkan on that card is another grain (the owner,
2026-11-30: leave it, 6c.7). **The laptop's four
edits before S3 are in (5.10, 2026-11-29):** a build switch, the SDL window
handed over by itself, the driver by name, the shaders as a table by format.
**The desktop's prework is done too (6b, 2026-11-29):** SDL's GPU API in
both Windows builds, the Direct3D 12 shaders, the movies' answer, Direct3D
11's reference shots. **S2 (sections 5.4 to
5.9, the night of 2026-11-28):** the SatPixie look, the wide picture, the
scales, the movies and the in-between picture are the same as Direct3D 11's
on llvmpipe, and both backends pass the same window tests - on a headless
Mutter, since the laptop's own session was locked, so **no person has seen a
frame of this backend in a window yet**. **The branch is not merged, by the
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
| The look (DIV-0043) | `satpixie.cpp`: four passes, a parameter block of 80 bytes | the same four passes and block (`satpixie_params.h`), the shaders in GLSL; the same picture but for one step on at most 210 pixels of a shot (section 5.4) |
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
  look included - where a saved frame is otherwise the target. Direct3D 11
  has the same switch since S2 (its present then draws into a texture and
  copies that to the back buffer; unset, its present is as it was: 15 shots
  of the short recipe are the bytes of the day before).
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

**Since 2027-01-01 the player's "Fast transparency" (DIV-0279)**, on by
default in the Android app and off elsewhere: on a chip that draws in tiles
the passes do show in the frame time (a Raspberry Pi 4, the entry's numbers).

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

### 4.3 The remainder

HLSL's `fmod` is not an exact remainder as FXC compiles it. DXVK's SPIR-V of
the compiled shaders (`DXVK_SHADER_DUMP_PATH`, read with a small lister,
`spv.py` beside the runs) has, for `fmod(x, y)`: the quotient - `x / y`, or
`x` times the reciprocal where `y` is a constant - then the fraction of its
absolute value, the quotient's sign put back, times `y`. For 934 of the first
2,000 picture times `fmod(frame_count, 640.0)` is then not the whole number:
763 a little over (361.00003 for 361) and 171 a little under (5.99998 for
646), by the same arithmetic done in 32-bit floats outside the game. The
GLSL had `x - y * trunc(x / y)`, which is exact.

It showed in one place: the SatPixie look's grain (section 5.4), whose hash
is seeded by that time. The look's rolling scan lines are made so that a time
just under a whole number draws as the whole number does (`satpixie.cpp`,
"the roll"), so nothing else of the look moved. Both GLSL remainders now do what the compiled HLSL
does: the look's (a constant `y`) and the scene shader's (the cell inside a
grab, DIV-0125; `x / y`). The scene's shots did not change by it: the five
recipes of 5.1 are again 221 of 222 byte-equal to Direct3D 11's on llvmpipe.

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
| `textureglitch_ab` | **36 of 36** | 1 of 36; 3,172; 2 | byte-equal |
| `combat_ab` | **43 of 43** | 3 of 43; 739; 0 | byte-equal |
| `dragonTransform_ab` | **73 of 73** | 2 of 73; 713; 3 | byte-equal |
| `worldMapAndAreaTransition_ab` | **35 of 35** | 2 of 35; 3,239; 7 | byte-equal |
| `shop_ab` | 34 of 35; 80; 80 | 2 of 35; 2,030; 0 in the first run | byte-equal but `f02880` |

(The Radeon column's middle numbers were counted again on 2026-11-29 from
the kept runs, with the evening's own script and with S2's: the table had
1,244, 303, 275, 762 and 543, which no pair of the kept runs gives. The
other numbers stand. S2's build draws the same bytes on the Radeon as the
evening's: `textureglitch_ab` 36 of 36, `shop_ab` 34 of 35.)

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
most draws by texel are one draw. The frame's time is in section 5.7.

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

### 5.4 The SatPixie look, against Direct3D 11's

**The look is the same picture.** `combat_ab` with `BOF3X_PRESENT=satpixie`,
`BOF3X_SHOT_PICTURE=1` under both backends (43 shots of the picture as
shown, 640 x 480), and `BOF3X_STATEHASH` set, which makes every frame drawn
(below). The build is the one with section 4.3's remainder:

| Compared | Result |
|---|---|
| Direct3D 11, two runs, llvmpipe | 43 of 43 byte-equal |
| Direct3D 11 against SDL GPU, llvmpipe | 2 of 43 byte-equal; at most 210 pixels of 307,200 differ in a shot, each by one step; 3,932 in the 43 |
| Direct3D 11 against SDL GPU, the Radeon | at most 753 pixels in a shot; the largest step 2; 158 pixels over one step in the 43 |
| SDL GPU, two runs, the Radeon (before 4.3) | 43 of 43 byte-equal |
| The look in a maximised window of the headless Mutter (5.6), the picture fitted into 1366 x 699 from a target at scale 3, llvmpipe | 15 shots; at most 565 pixels of 954,834 in a shot, each by one step |

The pixels left are a rounding of the look's arithmetic: the compiled HLSL
has fused multiply-adds (FXC's `mad`, which DXVK emits as `Fma`) where the
GLSL multiplies and then adds. They were not made equal one by one.

**Two things had to be right before the numbers said so:**

1. **A late frame is not drawn, and the look's clock counts pictures.** Two
   runs of one backend at different loads then stand at different clock
   values on the same shot: the scan lines' phase and the trail behind a
   moving sprite differ (the first pair of runs: nearly every pixel, up to
   85 steps at a sprite). A state-hashed run draws every frame
   (`statehash.h`, D420), so the comparison runs set `BOF3X_STATEHASH`.
   This is true of Direct3D 11 alone too, and is not a fault: the look's
   clock is a clock of pictures.
2. **The grain.** With every frame drawn, 29 of the 43 shots still differed
   on most of their pixels, by up to 4 steps, in bands with no shape of the
   picture's: the grain
   (0.015 of full scale: 3.8 steps). With the look's roll off
   (`BOF3X_SATPIXIE=scanroll=0`, which also holds the grain's time at 0) all
   43 agreed to one step on at most 182 pixels. The cause was section 4.3's
   remainder: the grain's hash is seeded by `fmod(frame_count, 640.0)`,
   which under Direct3D 11 is not a whole number for about half the
   picture times. Two guesses made before DXVK's dump was read down to the
   remainder - the seed's product marked `precise`, then the seeds and the
   dot product written as fused multiply-adds - changed 24 pixels and none.

### 5.5 The wide picture, the scales, the movies, the in-between

All on llvmpipe, Direct3D 11 against SDL GPU, shots of the target unless
said. Headless, the window is 640 wide and the scale follows it (2 at 4:3, 1
in a wide picture: `BOF3X_SCALE` does not size the offscreen driver's
window), so the larger targets were run in a window of the headless Mutter
(5.6).

| What | Runs | Result |
|---|---|---|
| The wide picture (DIV-0041): 16:9, 21:9, 16:10 at scale 1 (426, 560, 384 x 240) | `textureglitch_ab`, headless | 36 of 36 byte-equal at each |
| 21:9 at scale 2 (1120 x 480) | the short recipe, in a window | 15 of 15 |
| 16:9 at scale 2 (852 x 480; the window asked for at scale 3 did not fit the 1366 x 768 screen) | the same | 15 of 15 |
| Scale 3 at 4:3 (960 x 720) | the same | 15 of 15 |
| The scale changed in a run (DIV-0042): 2 to 3 to 2 by F8, borderless and back (5.6) | `textureglitch_ab`, the Radeon | both backends remake the target at the same two lines of the log and play on |
| The present's scaling: the picture fitted into a maximised client (1366 x 699), `BOF3X_SHOT_PICTURE`, linear, then point | the short recipe, in a window | 15 of 15 byte-equal with each filter |
| The shown picture at 1:1 | `combat_ab`, headless, `BOF3X_SHOT_PICTURE` | 43 of 43 |
| The movies (`BOF3X_FMV_SHOT_DIR`: each frame drawn, the whole client): a whole multiple, 640 x 480 in 640 x 480 | three runs of each backend | 110, 110 and 109 frames, all byte-equal |
| The movies in a borderless window, 1366 x 768: at 640 x 480 in the middle (whole multiples) | one run of each | 110 of 110 |
| The movies as a fit, 1024 x 768 (`BOF3X_SNAP=0`): every mip level, drawn linear | one run of each | 108 of 108 |
| The in-between picture (DIV-0230, `BOF3X_INTERP=1`, `BOF3X_INTERP_DUMP`), at `BOF3X_FRAME_MS=100` so that no pass is late | the short recipe, headless | 165 in-betweens and 182 frames, 347 of 347 byte-equal; the 15 shots too |

The in-between at the game's own pace on llvmpipe: the 70 in-betweens that
both runs dumped are byte-equal; 14 of 105 dumped frames differ, each a
frame after a late pass, where the two runs were late on different passes
(161 and 97 of them). That is the load, not the backend: the slowed pair
above has neither.

### 5.6 A window

**The laptop's own desktop could not be used.** Its session was locked
(`loginctl`: `LockedHint=yes`). A window opened there is made and gets no
focus, and the game's loop does not start a frame until the window was
active once (`App_Active`, Capcom's): both backends stood at frame 1 until
stopped. No backend's fault, and a locked session is not a case a player
meets.

**The stand-in: a headless Mutter.** `gnome-shell --headless --wayland
--virtual-monitor 1366x768@60` on a D-Bus session of its own and its own
socket (`wayland-s2`) is the laptop's compositor (GNOME Shell 50.1) with no
screen: a real Wayland swap chain (Mesa's, with `wp_fifo_v1` and
`wp_commit_timing_v1`), SDL's Wayland driver, libdecor's title bar. A
virtual keyboard through `org.gnome.Mutter.RemoteDesktop` gives the seat a
keyboard - without one no window gets the focus - leaves the shell's
start-up overview (Esc), and presses the keys of the tests; Shift+Print
makes the compositor's own screenshot. The scripts are beside the runs
(`shell.sh`, `keys.py`, `wtest.sh`). What it is not: the laptop's panel, its
125 % scaling, a person's eye.

**The same sequence under each backend** (`textureglitch_ab`, 36 shots with
`BOF3X_SHOT_PICTURE`, the Radeon; the keys by wall time, so the two runs
change size on different frames):

| Step | Keys | Seen, both backends |
|---|---|---|
| The window | - | 640 x 480 with a title bar, the game's picture in it (the compositor's screenshot) |
| Maximised | Super+Up | the client 1366 x 699; the target stays at scale 2 and is drawn 1:1 in the middle (whole multiples) |
| Back | Super+Down | 640 x 480 |
| Borderless | F8 | 1366 x 768; `DIV-0042 target 960 x 720 at scale 3`, drawn in the middle |
| Windowed | F8 | 640 x 480; `target 640 x 480 at scale 2` |
| Minimised | Super+H | the compositor's screenshot has no window; the game goes on at 30 frames a second, each shot written on time |
| Back | Alt+Tab | the screenshot has the window again, with the picture of that moment |

Exit 0 and all 36 shots under both. Where the two runs' shots are of one
size they differ as 5.1's Radeon runs do (at most 4,057 pixels of a shot;
two pixels over one step in all).

**Vsync** (`BOF3X_VSYNC=1`, in the window): SDL GPU logs `present mode
vsync`, Direct3D 11 presents with interval 1; both draw 30 frames in every
second of the run. Without it SDL GPU takes `mailbox` here (the Wayland
window offers no `immediate`).

**Not run:** a resize by dragging an edge (the keys' resizes are the
compositor's own, with the same configure events); a display at 125 %; two
monitors; the focus lost to another window; the laptop's panel.

### 5.7 Frame times

The Radeon, nothing else running, `BOF3X_FPS_LOG=1`: for each second, the
game thread's time in the draw step of a frame - the present of the frame
before (the whole of the backend's work on that thread) and the recording of
the next. `textureglitch_ab` (72 seconds of field and cutscene) unless said.

| Run | Direct3D 11: median, highest second | SDL GPU: median, highest second |
|---|---|---|
| Headless, two runs of each | 0.47 and 0.48 ms; 0.85 ms | 0.86 and 0.86 ms; 1.44 ms |
| In the window (5.6), no vsync | 0.50 ms; 0.82 ms | 0.95 ms; 1.55 ms |
| In the window, vsync | 1.58 ms; one second of 13 frames (below) | 0.98 ms; 1.64 ms |
| In the window, the SatPixie look | 0.51 ms; 0.84 ms | 1.01 ms; 1.54 ms |
| In the window at scale 3 (960 x 720) | 0.49 ms; 0.80 ms | 0.95 ms; 1.68 ms |
| `shop_ab`, headless (105 s) | 0.82 ms; 1.23 ms | 1.17 ms; 2.17 ms |

**Both hold the game's 30 frames a second in every second** but two: one
second of `shop_ab`, the same second under each backend, in which the loop
itself ran 5 frames (not the draw: 0.68 and 0.93 ms a frame there), and one
under Direct3D 11 with vsync.

**What the numbers are and are not.** A frame is 33.3 ms; the draw step is
under 2.2 ms in the worst second of either backend. SDL GPU's number is
about twice Direct3D 11's, and that is not a like-for-like cost: DXVK hands
its Vulkan work to a thread of its own, and the number is the game thread's
alone. The CPU time of a whole run, every thread and the harness with
it, is 81.9 s under Direct3D 11 and 79.8 s under SDL GPU for 86.7 s of wall
time (`/usr/bin/time`, one headless run of each); most of it is the game's
own wait, which spins, so it says only that neither backend adds time that
shows there. The GPU's load (`gpu_busy_percent`, read each second) has
means of 5 to 18 % under both, with no order between them; the process's
memory is 97 MB (SDL GPU) against 111 MB headless and 133 MB against 147 MB
in the window. So call 5 of section 6 has its measure: the passes of the
draw by texel do not show in a frame's time on this laptop.

**One stall, Direct3D 11's.** With vsync in the window, one second of the
Direct3D 11 run drew 13 frames, 415 ms each in the draw step: about five
seconds in presents. The same run earlier in the night (with another run
beside it) had none, and neither SDL GPU run with vsync had one. Not looked
into: it is DXVK's present on the headless Mutter, not this backend.

### 5.8 The state hash

The ten routes of [`state-hash.md`](state-hash.md) 6, `orig6`'s settings
(`--only-slot0`, `BOF3X_SCALE=2`, the 179-range skip list), the branch's ELF
under each backend, headless on the Radeon:

| Compared | Result |
|---|---|
| Direct3D 11 against SDL GPU, nine routes (`combat`, `caughFish`, `cutsceneAndNue`, `dragonTransform`, `field_menu`, `masterAndManillo`, `menu_screens`, `whelpBoss`, `worldMapAndAreaTransition`) | identical on every tick: 42,151 ticks |
| SDL GPU against the laptop's reference pair of 2026-11-23 (`main`'s ELF, Direct3D 11), the same nine | identical on every tick where the tool compares (the three ranges added to the list since are left out by it) |
| `shop`, either way | 9 pages over ticks 2,713 to 2,756 of 3,137: the pages and the ticks on which the two references differ from each other (their ticks 2,712 to 2,755) - the route's wait on a jingle, the known exception |

So the backend writes no game memory that the hash reads, the rescale
hook's words among them (`D3d_ScaleX`, `D3d_ScaleY`: the same under both).

### 5.9 The desktop's review (2026-11-29)

[`s1-s2-code-review.md`](s1-s2-code-review.md): a second read of the branch
on the Windows desktop, and its first Windows build (32-bit, llvm-mingw:
no error, and no warning in the round's files; not run there). No
correctness fault found. Its three findings, each taken up (its section 6):

- **Lines and points by texel** would each be two draws and a pass. The game
  sends none - every line and point handler unbinds the texture, and at
  scale 2 a line is quads - and 14 routes run with the count on have none.
  The count is in `BOF3X_SDLGPU_STATS`'s line and the first such draw is
  logged.
- **The present mode** is set again by the set-up when its vsync is not the
  one the movies' early device took.
- **A shown-picture shot older than the last present** is said once in the
  log, in both backends.

### 5.10 The laptop's edits before S3 (2026-11-29)

The four of section 6a, built and run on Linux. None changes a picture:

| Run (llvmpipe, headless) | Against the run before the edits | Result |
|---|---|---|
| `tg900` at scale 1, SDL GPU: 15 shots, and the opening movie's 109 frames (the device brought up by the movie) | S2's `scale1_sg`, `fmv1_sg` | byte-equal, all |
| The same under Direct3D 11 | S2's `scale1_d3d`, `fmv1_d3d` | byte-equal, all |
| `textureglitch_ab` at scale 2, SDL GPU, `BOF3X_SDLGPU_DRIVER=vulkan` | S2's `v_textureglitch_ab` | 36 of 36 byte-equal |
| `combat_ab` with the SatPixie look, the picture shown, every frame drawn (`BOF3X_STATEHASH`), SDL GPU | the ELF of the morning (`s2_1128/elf2`), run again beside it | 43 of 43 byte-equal |
| The state hash, `orig6`'s settings (5.8): `combat` and `worldMapAndAreaTransition` under SDL GPU, `combat` under Direct3D 11 | S2's runs of the same routes | identical on every tick (2,602, 2,113 and 2,602) |

The look's first pair of runs, without `BOF3X_STATEHASH`, differed by up to
87 steps, and so did two runs of the one ELF: 5.4's first point again, not
the edits. The look's two hashed runs were made without the skip list and
differ on the pages that hold the system's own objects, as two runs of one
ELF do.

Scratch: `~/bof3x-runs/s3pre_1129` (`batch1.sh`, `batch2.sh`, `sh.sh`).

**1. The build switch.** `BOF3X_SDLGPU` (`render_backend.h`) is 1 where the
backend is built; CMake's option of the same name sets it, on off Windows
and off on Windows. It decides three things together: `render_sdlgpu.cpp`
has a body, `render_backend.cpp` takes the name `sdlgpu`, and SDL is
configured with `SDL_GPU`. On Windows the option also adds
`render_sdlgpu.cpp` to the DLL's list (it is in no Windows list: the Linux
list takes it from `linux_tree.py`'s `LINUX_ONLY`). A compile outside CMake
(`linux_tree.py`'s probe) takes the same defaults from the header. The
movies' call, `render::PresentMovie`, stays under `#ifndef _WIN32`: it is
about GDI, not about the backend (6a, the desktop's item 3);
`MoviePicture` is declared on every system, so the backend's half of it
compiles wherever the backend does.

**2. The window.** `render::Options` and `MoviePicture` carry
`sdl_window` beside `hwnd`, filled from a call of its own,
`game_window::SdlWindow` (`game_window.cpp`): the SDL path's `SDL_Window`,
or null for a window that is not SDL's (the Win32 window path; a window
handed in by Capcom's `WinMain`). The backend reads `sdl_window` alone:
it no longer goes through `render_window.h` (`SwapChainWindow`,
`WindowClientSize`), which on Windows are Direct3D 11's and take an HWND.
A null stops by name (`WindowHanded`). So on Windows the SDL path needs
nothing more, and the Win32 window path stops with its reason until S3
makes an SDL window for its HWND and returns it from `SdlWindow`.

**3. The driver.** `BOF3X_SDLGPU_DRIVER`, a developer's switch: one of
SDL's names for a driver in this build of it. Unset: on Windows
`direct3d12` and then `vulkan`, each where SDL has it (the owner's order,
6a); elsewhere SDL's choice. The log has the driver, the device and its
driver's version, and the shader format:

    render: SDL GPU driver vulkan (BOF3X_SDLGPU_DRIVER unset), device "llvmpipe (LLVM 21.1.8, 256 bits)", its driver "llvmpipe" Mesa 26.0.8-1ubuntu0.3 (LLVM 21.1.8), shaders SPIR-V

The stops, each run here (exit 1 at start):

| Asked | The stop |
|---|---|
| `BOF3X_SDLGPU_DRIVER=direct3d12`, or `metal` | `...=direct3d12 is not a driver of this build's SDL, which has: vulkan` |
| No Vulkan driver on the machine (`VK_DRIVER_FILES` names no file) | `no device (SDL's choice: No supported SDL_GPU backend found!). This build's SDL has the drivers: vulkan. This build has its shaders as: SPIR-V. ...` |
| The same with `BOF3X_SDLGPU_DRIVER=vulkan` | `no device (vulkan: SDL_HINT_GPU_DRIVER vulkan unsupported!). ...` |

Windows' order of two drivers was not run: Linux has one driver.

**4. The shaders.** `kShaders` (`render_sdlgpu.cpp`): a row for each
shader - its name, stage, and counts of samplers and uniform blocks - with
its bytes by format (`ShaderCode`: format, bytes, entry point, and where
there is one the source text and the hash the bytes were made from). SDL
is asked for a device with the formats that every shader has bytes in, and
the device's own list (`SDL_GetGPUShaderFormats`) picks the row. Direct3D
12 is then a generated header and a second entry in each row
(`{SDL_GPU_SHADERFORMAT_DXBC, bytes, size, entry, source, hash}`;
`kShaderRows` is 2), and no code. The counts are SDL's and the same for
every format; the register spaces they imply for HLSL are in `SDL_gpu.h`
at `SDL_CreateGPUShader`. Only SPIR-V rows exist, so the choice between
two formats was not run.

## 6. The stages, and the owner's calls

| Stage | What | State |
|---|---|---|
| S0 | The interface written down; SDL's GPU API read against it | done (section 2) |
| S1 | The backend on Linux behind `BOF3X_RENDER_API`: scene, grabs, draw by texel, present, look, read-back, movies | built and measured (sections 3 to 5); 5.3 traced and avoided 2026-11-28 |
| S2 | What S1 did not run: the look against Direct3D 11's (a shown-picture shot there too), the wide picture and the scale change, the in-between frame, the movies' picture and shot, a window (Wayland: resize, the window modes, vsync, a minimised window), frame times, the ten state-hash routes | measured 2026-11-28 and 29 (sections 5.4 to 5.8), the window on a headless Mutter; **owed: the owner's eye on a window of the laptop's own desktop** |
| S3 | Windows: SDL's GPU API in the Windows build, Direct3D 12 first and then Vulkan (6a), the renderer handed the SDL window and not the HWND (`game_window_win32.cpp` hands `g_hwnd`), every recipe's shots against Microsoft's Direct3D 11 | staged 2026-11-29 (6a); the laptop's four edits done (5.10); the desktop's part not started |
| S4 | A setting in the launcher, its ledger entry, and which backend is the default where | staged 2026-11-30 ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md)); the owner's calls |
| S5 | The systems that need it: ARM64 Linux (the Pi), Android, macOS (the shaders as MSL; `FpuGuard` is x87 and needs its ARM form) | I73, I75; staged 2026-11-30 in two parts, the same doc |

**The owner's calls** (1, 2 and 3 answered 2026-11-28; after S2, call 2 is
open again and call 5 has its measure; the answers on S3 are in 6a):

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
   evening, section 5.3. S2 is done, 5.4 to 5.8: the call is the owner's
   again, and wants the owner's play in a window first.)
3. **The one-step difference of 5.1.** It exists only against a dual-source
   blend on real hardware. Proposed: accept it, counted, as the toggle
   round's gate did for `linear` ("counted, not waved through").
   **Answered 2026-11-28: accepted, counted.**
4. **GLSL as the second shader source.** Two texts of each shader must now
   agree (HLSL for Direct3D 11, GLSL for SDL GPU). The other road is one
   HLSL text for both, compiled by DXC or SDL_shadercross at build time,
   which needs a tool this laptop and CI do not have. Proposed: keep GLSL
   through S2, decide at S3, where Direct3D 12 needs DXIL in any case.
   (It does not: 6a, which also says where the call stands.)
5. **The cost of the draw by texel** (5.2). It was a thousand draws a
   present in a field scene; with section 4.1's forms it is 30 to 230 draws
   and up to 31 render passes. `BOF3X_SDLGPU_TEXEL=single` takes most of the
   remaining passes away and costs byte-equality with Direct3D 11 on
   llvmpipe (3 shots of 36 in the one recipe run with it). Proposed: keep
   the exact form as the default; look again only if a frame time measure
   (S2) says the passes matter.
   **Measured in S2 (5.7):** the draw step is under 2.2 ms of a 33.3 ms
   frame in its worst second, passes and all. Proposed: the exact form
   stays, and `single` stays a developer's switch.
6. **A report to Mesa** of 5.3's fault. It needs a small program that shows
   it outside the game, which is not written. Proposed: not now; the backend
   no longer depends on it.

## 6a. S3, staged (2026-11-29)

**A correction first.** This file said Direct3D 12 needs its shaders as
DXIL. It does not: SDL's Direct3D 12 backend also takes DXBC of shader model
5.1 (`SDL_gpu.h:1038`, `SDL_GPU_SHADERFORMAT_DXBC`; `SDL_gpu_d3d12.c:8537`
asks which of the two the caller has), and that is what FXC writes. So the
Direct3D 12 shaders are the HLSL this project has, with SDL's register
spaces (`SDL_gpu.h`, at `SDL_CreateGPUShader`), compiled by
`tools/compile_shaders.py` as `vs_5_1` and `ps_5_1`. No DXC, no
SDL_shadercross. By reading only: no such shader was compiled yet.

**The owner's answers, 2026-11-29:**

- **Direct3D 12 first on Windows**, then Vulkan: it is what a player expects
  there, and it asks no Vulkan loader of the machine.
- **The Win32 window path stays supported under `sdlgpu`.** It is the window
  of `BOF3X_OFF=WindowSdl` and of a run where `Game_WndProc`, `Fmv_Play` or
  `Fmv_WndProc` is Capcom's (`game_window.cpp`, `Start`): a developer's
  path, and the one the hosted hash checks take. The backend needs an SDL
  window there too: one made for the HWND
  (`SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER`). Not tried.
- **The movies on Windows: the desktop looks into it** (below).
- **A draft pull request**, so that CI builds Windows and Linux on every
  push; CI runs on pull requests and `main` alone. It does not merge before
  S3's end.

**Call 4 after this** (one shader text or two): the HLSL now serves
Direct3D 11 and Direct3D 12, and the GLSL serves Vulkan and is held equal to
what FXC makes of the HLSL (4.2, 4.3). Still the owner's; nothing in S3
waits on it.

**Before S3, on the laptop** (each testable on Linux; **all four done
2026-11-29, section 5.10**):

1. A build switch in place of `#ifndef _WIN32`: `render_sdlgpu.cpp` and the
   `sdlgpu` name of `render_backend.cpp` behind one CMake define. Windows
   then turns the backend on with one option, and is as it is until then.
2. The window hand-off: the backend asks the window layer for the SDL
   window by a call of its own, and no longer reads `Options::hwnd` as one.
3. The driver by name - a developer's switch, `direct3d12` or `vulkan`,
   handed to `SDL_CreateGPUDevice` - the driver in the log, and a stop that
   names the cause when there is no device.
4. The shaders as a table by format (SPIR-V, DXBC), so that Direct3D 12
   adds bytes and no code.

**Before S3, on the desktop:**

1. SDL's GPU API on in the Windows build: Direct3D 12 comes in when
   `dxgi1_6.h` is found, Vulkan with `SDL_VULKAN` (SDL's `CMakeLists.txt`,
   `if(SDL_GPU)`). That it configures and links at both widths, and its
   size.
2. Reference shots under Microsoft's Direct3D 11, some with
   `BOF3X_SHOT_PICTURE` and the look.
3. **The movies.** Windows draws them with GDI, and the ending's plays after
   the device exists. Whether GDI can draw into a window that an SDL GPU
   swap chain owns is not known; if it cannot, Windows under `sdlgpu` takes
   `PresentMovie`, as Linux does.
4. The Direct3D 12 shaders, as the correction above says.

**S3 itself:** the backend on under Direct3D 12; the Win32 window path; the
recipes' shots and the state hash against Microsoft's Direct3D 11; then
Vulkan; then the measures of S2 that a Windows desktop can make and the
headless Mutter could not (a person's eye, a drag resize, scaling).

## 6b. The desktop's prework, done (2026-11-29)

The Windows desktop (Windows 11, llvm-mingw; an NVIDIA GeForce RTX 3060 Ti
and the processor's AMD Radeon adapter - which of the two drew was not read),
the branch at `a2d09094` with this section's edits.
Scratch: `D:\bof3x-runs\sdlgpu-desk` (not in the repository).

### 6b.1 SDL's GPU API in the Windows build

Measured with two build options of this section's own, off by default,
which set SDL's options and nothing else: SDL's GPU API (its Direct3D 12
backend comes in because `SDL_DIRECTX` finds `dxgi1_6.h`), and its Vulkan
backend too (by `SDL_VULKAN`). **At the merge with the laptop's edits
(5.10) the first became the laptop's switch, `BOF3X_SDLGPU`, and the second
is `BOF3X_SDLGPU_VULKAN`** (Windows; it needs the first). SDL's 2D renderer
takes neither as a driver (`SDL_RENDER_GPU`, `SDL_RENDER_VULKAN` off), and
`CMakeLists.txt` stops the configure when SDL's own answer is not what was
asked. The sizes below are SDL's share: the backend's own file was not in
the build.

Both widths configure, compile and link with each (`cmake --preset i686` /
`x86_64` with the first option, then with both): no error, no new warning of ours,
and no new import (`llvm-objdump -p`: the DLL list of `bof3x.dll` is the
same; SDL loads `d3d12.dll` and `vulkan-1.dll` at run time). Sizes in bytes,
stripped as a release is (`llvm-strip --strip-debug`), nothing of ours
calling the API yet:

| Binary | Off | Direct3D 12 | Direct3D 12 and Vulkan |
|---|---|---|---|
| `bof3x.dll`, 32-bit | 21,910,528 | 22,008,832 (+98,304) | 22,169,088 (+258,560) |
| `bof3x-launcher.exe`, 32-bit | 6,559,744 | 6,660,096 (+100,352) | 6,819,328 (+259,584) |
| `bof3x.dll`, 64-bit | 14,507,008 | 14,613,504 (+106,496) | 14,784,000 (+276,992) |
| `bof3x-launcher.exe`, 64-bit | 6,442,496 | 6,549,504 (+107,008) | 6,720,000 (+277,504) |

Turned off again, each binary is the size it was before the options existed
(as built and stripped). The launcher grows too: it links the same static
SDL. As built, with its debug information, the 32-bit `bof3x.dll` goes from
95,101,440 to 95,584,768 and 96,569,856.

### 6b.2 The Direct3D 12 shaders

**One HLSL text serves Direct3D 11 and Direct3D 12.** The macro `SDLGPU`
(`render_d3d11.cpp`'s `kSceneShader` and `kPresentShader`, `satpixie.cpp`'s
`kShader`) gives each text what SDL's Direct3D 12 backend asks:

- SDL's register spaces (`SDL_gpu.h`, at `SDL_CreateGPUShader`): a vertex
  shader's uniforms `space1`, a pixel shader's textures and samplers
  `space2`, its uniforms `space3`.
- The vertex inputs named `TEXCOORD0` to `TEXCOORD3` (SDL names every input
  so: `SDL_gpu_d3d12.c:3146`), and the two colours swizzled `.bgra`, since
  SDL has them as `UBYTE4_NORM` in memory order where Direct3D 11's layout
  says B8G8R8A8.
- The SDL GPU backend's `DrawConstants` (`factors`, the four grab vectors)
  and its flags: 256 in place of the plane's size test, and a pixel shader
  `PSGpu` that is `kSceneFragment` from flag 512 on (section 4.1), in place
  of `PS` and `PSStp`.

`tools/compile_shaders.py` writes a second header, `shaders_d3d12.h`
(namespace `bof3::shaders_d3d12`): eight shaders, 27,508 bytes, compiled by
`d3dcompiler_47.dll` as `vs_5_1` and `ps_5_1` with `SDLGPU=1`. Its `--check`
reads both headers (CI's step is the same command). The look's four passes
have no vertex shader of their own there: `kPresentVS` draws them, as
`kPresentVertex` does under Vulkan.

**Direct3D 11's bytecode did not change.** Written again after the edit,
`shaders_compiled.h` differs in six lines, the three sources' hashes and
keys; every byte of the ten shaders is the same. Direct3D 11 never defines
the macro.

**Checked by disassembly** (`D3DDisassemble` of each array): every binding
is in the space above (`cb0,space1` for the scene's vertex shader;
`t0`..`t3` and `s0`, `s1` in `space2` and `cb0,space3` for `PSGpu`; the
look's `t0`, `t1`, `s0` in `space2` and `cb0,space3`), and the scene's
vertex inputs are `TEXCOORD` 0 to 3.

**Checked in a Direct3D 12 device** (the probe of 6b.3, both widths): SDL
makes all eight shaders (`SDL_GPU_SHADERFORMAT_DXBC`) and the six pipelines
`render_sdlgpu.cpp` makes of them - the scene with its vertex layout, the
present, the look's four. One frame through two of them: a white 2 x 2
texture drawn by the scene pipeline (flags 1) over a 320 x 240 target with
the vertices' colour `D3DCOLOR 0xFF80FF40`, the target drawn onto the swap
chain by the present pipeline. The screen read R 128 G 255 B 64 at the
centre and at a corner: the position's arithmetic, the uniform at
`b0,space1`, the texture and sampler at `space2`, the constants at
`b0,space3` and the colours' byte order are right. The look's pipelines were
made, not drawn.

Two things for S3 that this fixes or leaves:

- `grab_b` (slot 3) is sampled with `grab_smp` (`s1`), as under Direct3D 11.
  `render_sdlgpu.cpp` binds slots 1 and 3 with one sampler, so it is the
  same sampler; the look's `tex1` is read with `lin` (`s0`) and both slots
  are bound with one linear sampler too. A change to either binding there
  is a change here.
- The source check at start-up (`CheckShaderSource`) for Direct3D 12 needs
  the HLSL strings, which are private to `render_d3d11.cpp` and
  `satpixie.cpp`. Not written: it belongs with the laptop's table by format
  (6a, its item 4).

### 6b.3 The movies: GDI is not shown in a window that an SDL GPU swap chain has presented to

A probe program (SDL built as in 6b.1; a 640 x 480 window, a GPU device, the
window claimed) presents coloured frames, draws into the window with
`StretchDIBits` as `fmv_play_win32.cpp` does, and after each step reads the
composed desktop at the window's centre (`GetPixel` on the screen's DC) and
the window's own DC:

| Step | The screen shows | The window's DC holds |
|---|---|---|
| 30 blue presents | blue | black |
| One GDI draw, red | **blue** | red |
| 30 more GDI draws, 66 ms apart, no present between | **blue** | red |
| 30 green presents | green | red |
| One more GDI draw | **green** | red |
| The window released from the device (`SDL_ReleaseWindowFromGPUDevice`), then a GDI draw | **the last present** | red |

The same under Direct3D 12 and under Vulkan, 32-bit and 64-bit (five runs).
`StretchDIBits` succeeds and the window's DC reads the movie's pixels back,
but the desktop shows the swap chain's last picture: SDL's Direct3D 12 swap
chain is a flip chain (`DXGI_SWAP_EFFECT_FLIP_DISCARD`,
`SDL_gpu_d3d12.c:7017`), and once a flip chain has presented, the window's
GDI surface is no longer what the compositor shows. Releasing the window
from the device does not give it back.

**Before the first present GDI is shown:** with the window claimed and
nothing presented, the red draw is on the screen (one run, Direct3D 12).
That is the opening's movies if the device is made and nothing is presented
before them; it is not the ending's.

**So Windows under `sdlgpu` takes `PresentMovie`,** as Linux does: a movie
after the first present cannot be drawn with GDI. Taking it for every movie
is one path in place of two. Direct3D 11's default swap chain is the copy
kind (`BOF3X_SWAP` unset: `DXGI_SWAP_EFFECT_DISCARD`), which is why GDI
works there; `BOF3X_SWAP=flip` was not tried against a movie.

### 6b.4 Reference shots under Microsoft's Direct3D 11

The 32-bit build at this section's commit, Direct3D 11 as Microsoft ships it
(feature level 11_0, the copy swap chain), the exe host from a launcher copy
with no ini. Each run: `tools/input_run.py RECIPE --lang en-US --no-front
--env BOF3X_SCALE=2` on a game folder with slot 0 alone and the two-line
`BOF3.CFG` of a state-hash run (windowed, renderer 1), the shots written by
the game (`BOF3X_SHOT_DIR`), in a window on the desktop, not headless.
Eighteen runs, every one exit 0. The shots are kept in
`D:\bof3x-runs\sdlgpu-desk\ref\<run>` with each run's log; they are game
pictures and are not in the repository. "Pixels" below is the first 16 hex
digits of the sha256 over each shot's name and RGB bytes in name order
(`cmp.py` beside them), so that S3 can tell the same pictures without the
files.

| Run | Switches beside the scale | Shots | Size | Pixels | Against its second run |
|---|---|---|---|---|---|
| `textureglitch_ab` | none | 36 | 640 x 480 | `57f6fcac0a6b241e` | 36 of 36 byte-equal |
| `combat_ab` | none | 43 | 640 x 480 | `41cbc3ed4b998021` | 43 of 43 |
| `dragonTransform_ab` | none | 73 | 640 x 480 | `31c292564b9be576` | 73 of 73 |
| `worldMapAndAreaTransition_ab` | none | 35 | 640 x 480 | `984601b9c4e49286` | 35 of 35 |
| `shop_ab` | none | 35 | 640 x 480 | `5ec05f926b2342cb` | 35 of 35 |
| `combat_ab`, the shown picture | `BOF3X_SHOT_PICTURE=1` | 43 | 640 x 480 | `41cbc3ed4b998021` | one run: byte-equal to the target's shots above |
| `combat_ab`, the look | `BOF3X_PRESENT=satpixie`, `BOF3X_SHOT_PICTURE=1`, `BOF3X_STATEHASH` | 43 | 640 x 480 | `fa62bb9a1792c728` and `1e65d2889f435bca` | 38 of 43; the other five differ on 1 or 2 pixels, by one step |
| `combat_ab`, the look, no roll | the same and `BOF3X_SATPIXIE=scanroll=0` | 43 | 640 x 480 | `428b301403fdc763` | one run |
| `textureglitch_ab`, 16:9 | `BOF3X_WIDE=1` | 36 | 852 x 480 | `5aff4f6ecdfea2f9` | one run |
| `textureglitch_ab`, 21:9 | `BOF3X_WIDE=2` | 36 | 1120 x 480 | `6c66b3cf041a106b` | one run |
| `textureglitch_ab`, 16:10 | `BOF3X_WIDE=3` | 36 | 768 x 480 | `52cbcef5b8b8e23d` | one run |
| `textureglitch_ab`, frame hashes | `BOF3X_FRAMEHASH=1` | 36 | 640 x 480 | `57f6fcac0a6b241e` | byte-equal to the plain run; the log holds the frames' hashes for S3 |

What they say before S3 uses them:

- **The edited Direct3D 11 half runs on Windows.** It had not been compiled
  there since the review's build at `e4b39630`; both widths now compile at
  the head with this section's shader edit, and the 32-bit build draws the
  ten plain runs the same bytes twice. The 64-bit build was compiled, not
  run.
- **`shop_ab`'s two runs are byte-equal here** (the jingle's shot `f02880`
  differed from run to run on the laptop, 5.1). Two runs: not a claim that
  it never differs.
- **A wide picture on Windows is the wide target at scale 2** (852, 1120
  and 768 x 480): a window on a desktop follows `BOF3X_SCALE`, where the
  laptop's offscreen driver held the window at 640 and the scale at 1
  (5.5).
- **The look differs from run to run by one step on 1 or 2 pixels** of five
  shots, under one backend on one card. S3's comparison of the look against
  SDL GPU has that as its floor here. Not looked into.
- **Not a proof run.** The owner was at the machine, so the runs were not
  hands-off. The two look runs' state hashes differ from
  tick 3 on the texture cache's and the display's pages
  (`statehash.py diff`); that was not looked into, and the hash was set
  there only so that every frame is drawn (5.4). Take the shots as
  references and the hashes as nothing.
- **These are this card's pictures.** S3 compares SDL GPU against Direct3D
  11 on the same machine and build; a second machine makes its own.

### 6b.5 After the merge with the laptop's edits: the backend's first run on Windows

The merged tree (5.10 and this section) builds at both widths with
`BOF3X_SDLGPU` off, and the three shader checks pass. With
`-DBOF3X_SDLGPU=ON -DBOF3X_SDLGPU_VULKAN=ON` the 32-bit build compiles and
links: `render_sdlgpu.cpp` met a Windows compiler with its body in, with no
error.

One run of it, not S3: `textureglitch_ab` as in 6b.4 with
`BOF3X_RENDER_API=sdlgpu BOF3X_SDLGPU_DRIVER=vulkan`. The log: `SDL GPU
driver vulkan, device "NVIDIA GeForce RTX 3060 Ti", its driver "NVIDIA"
621.24, shaders SPIR-V`. It plays to its end, exit 0, 36 shots. Against
6b.4's Direct3D 11 shots: 1 of 36 byte-equal, at most 342 pixels of 307,200
differ in a shot, 3,123 in the 36, none by more than one step - the size of
the Radeon's difference in 5.1. Which pixels was not looked at. The SDL
window path alone; no movie played in the run.

## 6c. S3 on the desktop: the backend on Windows (2026-11-29)

The same machine as 6b (the log names the device: `NVIDIA GeForce RTX 3060
Ti`), the merged tree, built with `-DBOF3X_SDLGPU=ON
-DBOF3X_SDLGPU_VULKAN=ON` at both widths. Runs as in 6b.4; scratch
`D:\bof3x-runs\sdlgpu-desk\s3` (shots, logs, `s3chain.sh`, `cmp2.py`).
Windows' default is unchanged: the switch is still off there, and a build
without it is the build of before.

### 6c.1 What was built

1. **The Direct3D 12 shaders are rows of `kShaders`** (Windows): each of the
   eight has a DXBC row beside its SPIR-V one, from `shaders_d3d12.h`, with
   the HLSL text checked against the hash the bytes were made from.
   `render_d3d11.cpp` and `satpixie.cpp` hand their texts out for that
   (`SceneHlsl`, `PresentHlsl`, `SatpixieHlsl`); a row names the tool that
   writes it, for the stop's sentence. With both formats built, Windows asks
   for `direct3d12` first, as 5.10 has it, and gets it.
2. **The movies are the renderer's under `sdlgpu` on Windows** (6b.3's
   answer). `fmv_play_win32.cpp`'s draw goes to `render::PresentMovie` when
   `render::MoviesByRenderer()` says so; the Linux draw's body is
   `fmv_play::DrawByRenderer`, one text for both systems. Under Direct3D 11
   on Windows the movies are GDI's, as before.
3. **The Win32 window path has an SDL window under `sdlgpu`**
   (`game_window::SdlWindow`, `native::SdlWindowFor`): for a window that is
   not the SDL path's, and only when the renderer is the SDL GPU backend, an
   SDL window is made for the HWND
   (`SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER`) at the first call and kept.
   SDL's video comes up for it with the SDL path's two hints and SDL's own
   window class ("Bof3" is the Win32 path's there; registering it a second
   time was the first try's stop). SDL's procedure calls the window's own
   for every message, and the game's pump is the one that runs. Under
   Direct3D 11 nothing is made.

### 6c.2 The shots

A cell: shots byte-equal of shots; the most pixels that differ in one shot;
the largest step. 32-bit, the SDL window path, one run each.

| Run | Direct3D 12 against Direct3D 11 (6b.4) | Vulkan against Direct3D 12 |
|---|---|---|
| `textureglitch_ab` | 1 of 36; 342 of 307,200; 1 | **36 of 36** |
| `combat_ab` | 4 of 43; 788; 2 (3 pixels over one step) | **43 of 43** |
| `dragonTransform_ab` | 5 of 73; 1,080; 1 | **73 of 73** |
| `worldMapAndAreaTransition_ab` | 3 of 35; 556; 1 | **35 of 35** |
| `shop_ab` | 2 of 35; 178; 1 | **35 of 35** |
| `combat_ab`, the shown picture (`BOF3X_SHOT_PICTURE`) | as `combat_ab`; byte-equal to its own target shots | **43 of 43** |
| `textureglitch_ab`, 16:9, 852 x 480 | 1 of 36; 430; 1 | **36 of 36** |
| `textureglitch_ab`, 21:9, 1120 x 480 | 1 of 36; 505; 1 | **36 of 36** |
| `textureglitch_ab`, 16:10, 768 x 480 | 1 of 36; 382; 1 | **36 of 36** |
| `combat_ab` with the draw by texel off (`BOF3X_OFF=StpBlend`, all three run so) | **43 of 43** | **43 of 43** |
| `combat_ab`, the look | 0 of 43; 993; 2 | 0 of 43; 152,696; 4 (below) |
| `combat_ab`, the look, no roll | 1 of 43; 994; 2 | 0 of 43; 48,541; 4 |

- **Direct3D 12 and Vulkan draw the same bytes** wherever the look is not
  on: 329 of 329 shots.
- **All of the difference from Direct3D 11 is the draw by texel.** With it
  off, the three APIs draw `combat_ab` the same bytes. With it on, SDL GPU
  differs from Direct3D 11 by one step on at most 1,080 pixels of a shot
  (three pixels of `combat_ab` by two): Direct3D 11 blends it with a
  second-source factor and SDL GPU with the forms of 4.1, as on the
  laptop's Radeon (5.1). Not looked at pixel by pixel.
- **The frames handed over are the same:** `BOF3X_FRAMEHASH`'s lines of
  `textureglitch_ab` agree on every frame number the runs share (2,178
  under Direct3D 12, 2,177 under Vulkan, of Direct3D 11's 2,179; the runs
  end one or two frames apart).
- **The build's own Direct3D 11 is 6b.4's:** `textureglitch_ab` again, 36 of
  36 byte-equal to the reference.

### 6c.3 The look under Vulkan on this card: another grain

Under Direct3D 12 the look is Direct3D 11's to the draw by texel's pixels
(993 against 788 without the look): the same HLSL, the same card. Under
Vulkan it differs from both on up to half the pixels of a shot, by up to
four steps. In one shot with the roll off (`f00420`): the differences are
on every row, and their steps are -4 to 4 in near-equal numbers each way
(1,476 / 9,798 / 19,982 / 31,545 below, 31,726 / 19,879 / 9,620 / 1,440
above), mean -0.0008 of a step. That is the size of the grain (0.015 of full
scale, 3.8 steps) and it has no picture in it.

**Read, not proven:** the grain's hash is `fract(sin(dot(...)) * 43758.5453)`
(`rand`, in both texts), which takes its value from the last bits of `sin`.
This card's Vulkan compiler and its Direct3D compiler give `sin` different
last bits, so the grain is a different grain of the same strength. On the
laptop both APIs went through one Vulkan driver (DXVK), and the grain was
equal (5.4). No knob turns the grain alone off, so the rest of the look
under Vulkan was not shown equal apart from it.

**The owner's call, not taken here:** leave it (a grain is noise, and no two
cards need draw the same one), or give the look a hash that does not depend
on `sin` - which changes the grain under every API, Direct3D 11 included,
and is an amendment to DIV-0043.

### 6c.4 The movies and the windows

| What | Run | Result |
|---|---|---|
| The opening's movie by the renderer, the device brought up by it | `textureglitch_ab` under Direct3D 12 and under Vulkan, `BOF3X_FMV_SHOT_DIR` | 112 of 112 frames shown in each; the frames saved (108 and 102: a save is of a frame drawn) are the decoder's own bytes (`bof3x-fmvdump`), 108 of 108, and equal between the two, 102 of 102; the 36 shots after it are the shots of a run before the change |
| The Win32 window path (`BOF3X_OFF=WindowSdl`) | Direct3D 12 | the SDL window is made for the HWND, the movie plays, 36 of 36 byte-equal to the SDL window path's |
| The same path under Direct3D 11 | | 36 of 36 byte-equal to 6b.4 |
| The hosted `BOF3.exe` with Capcom's window procedure (`--host bof3`, `BOF3X_ORIGINAL=Game_WndProc`) | Direct3D 12, then Direct3D 11 | 36 of 36 byte-equal to the SDL window path's under each |
| The 64-bit build | Direct3D 12, then Direct3D 11 | 36 of 36 byte-equal to the 32-bit build's under each |

### 6c.5 Not done in S3 yet

- **A person's eye on a window**, which 6a left for this machine: a drag of
  the edge, F8 and the scale change, borderless, minimise and back, the
  focus lost, a display at 125 %, two monitors, tearing, vsync. Every run
  here was a 640 x 480 window (or the wide ones) left alone, with vsync as
  the recipes have it.
- **The state hash against Direct3D 11.** Run on 2026-11-30: 6c.6.
- **Frame times** and the draw by texel's cost on this card.
- **The ending's movie** (a movie after the game has presented): the
  opening's ran. The path is the same call; not played.
- **Linux after these edits**: `battle_menu_win.cpp`, `game_window.cpp`,
  `game_window_other.cpp` and `render_sdlgpu.cpp` changed and were not
  compiled for Linux here. CI's Linux build on the pull request compiles
  them and passes (the merge `1d199d1e`). Run on the laptop 2026-11-30:
  6c.7 (the state hash and three picture runs; not the rest of S2).
- **The device's driver name** is "?" in the log under Direct3D 12: SDL has
  no such property for that driver. Left.
- **The switch's default on Windows, and the launcher's setting**: the
  owner's, with the merge (section 6).

### 6c.6 The state hash, and the shots again on the merged tree (2026-11-30)

The tree is the merge of `main` at `1d199d1e` (0.1.2-beta.2 and the layering
change of DIV-0071's amendment), the same 32-bit build with both formats.
The machine was left alone for the chain; each run waited for a quiet
machine, and none was set aside (no compiler seen, every run ended rc 0).
Scratch `D:\bof3x-runs\sdlgpu-desk\hash` (the hash files, the run logs,
the `check_` and `diff_` texts; `hashchain.py` beside it).

**The state hash.** The ten routes of the `o7w` pairs (docs/state-hash.md),
with their settings: the install `D:\bof3x-runs\orig6\home`, Chinese,
`BOF3X_OPT=none`, `BOF3X_LAYERING=0`, `BOF3X_SCALE=2`, the tree's skip list.
Each route four times: Direct3D 11 twice (the reference pair), SDL GPU
under Direct3D 12, SDL GPU under Vulkan. `statehash.py check` of each SDL
GPU run against the pair, and `diff` of the pair and of the two SDL GPU
runs.

| Route | Ticks | The pair | Direct3D 12 against the pair | Vulkan against the pair | Direct3D 12 against Vulkan |
|---|---|---|---|---|---|
| `field_menu` | 1,409 | identical | identical | identical | identical |
| `menu_screens` | 1,729 | identical | identical | identical | identical |
| `combat` | 2,561 | identical | identical | identical | identical |
| `shop` | 3,137 | identical | identical | identical | identical |
| `dragonTransform` | 4,289 | identical | identical | identical | identical |
| `cutsceneAndNue` | 7,361 | identical | identical | identical | identical |
| `whelpBoss` | 13,121 | identical | identical | identical | identical |
| `worldMapAndAreaTransition` | 2,113 | identical | identical | identical | identical |
| `caughFish` | 3,841 | identical | identical | identical | identical |
| `masterAndManillo` | 5,505 | identical | identical | identical | identical |

45,066 ticks; the references disagree on no page of any route, so nothing
was left out as noise. **The game's state does not depend on which API
draws it**, on these routes. This is ours against ours on one build: it
says nothing new of Capcom's side, which the `orig7` pairs are for.

**The shots on the merged tree.** The five recipes of 6c.2 once more under
each API (English, the scratch install), to `s3m`:

| Recipe | Direct3D 12 against Direct3D 11 | Vulkan against Direct3D 12 | Direct3D 12 against 6c.2's Direct3D 12 |
|---|---|---|---|
| `textureglitch_ab` | 1 of 36; 342; 1 | 36 of 36 | 36 of 36 |
| `combat_ab` | 4 of 43; 788; 2 (3 pixels over one step) | 43 of 43 | 43 of 43 |
| `dragonTransform_ab` | 5 of 73; 1,080; 1 | 73 of 73 | 73 of 73 |
| `worldMapAndAreaTransition_ab` | 3 of 35; 556; 1 | 35 of 35 | 35 of 35 |
| `shop_ab` | 2 of 35; 178; 1 | 35 of 35 | 35 of 35 |

The numbers are 6c.2's: the merge changed no shot of these recipes. The
look, the wide ratios, the movies and the window paths of 6c.2 to 6c.4 were
not run again on the merged tree.

### 6c.7 Linux on the merged tree, and the two grains seen (the laptop, 2026-11-30)

The same tree, `1d199d1e`, built on the laptop (the ELF, clang). Scratch
`~/bof3x-runs/hash1130` (`sh.sh`, `cmpsh.sh`, `all.sh`, `look.sh`).

**The state hash.** The ten routes under `orig6`'s settings (5.8), each
once under Direct3D 11 (DXVK-native) and once under SDL GPU, on the Radeon,
headless; all twenty runs ended rc 0.

| Compared | Result |
|---|---|
| Direct3D 11 against SDL GPU, the one ELF | identical on every tick of all ten routes: 45,257 ticks |
| SDL GPU against the laptop's reference pair of 2026-11-23 (`main`'s ELF of that day, Direct3D 11; `statehash.py check`) | identical on every tick of all ten, where the tool compares (the pair was hashed under a shorter skip list: the pages of the ranges added since are left out) |
| SDL GPU against S2's SDL GPU runs (5.8) | identical on nine routes; `shop` on 9 pages from tick 2,713 - the route's wait on a jingle, the known exception (the pair disagrees with itself on 8 pages there). `shop` under the two backends of this ELF is identical on its 3,137 ticks |

**The pictures**, on llvmpipe, 5.10's runs again:

| Run | SDL GPU against Direct3D 11, this ELF | SDL GPU against S2's run |
|---|---|---|
| `tg900` at scale 1 | 15 of 15 byte-equal | 15 of 15 |
| The opening movie's frames (`BOF3X_FMV_SHOT_DIR`) | 110 of 110 byte-equal | 109 of 109 |
| `textureglitch_ab` at scale 2 | 36 of 36 byte-equal | 36 of 36 |

So the desktop's S3 edits and the merge changed no picture of these and no
state on Linux. Not run again: the look against Direct3D 11's shot by shot
beyond the lines below, the wide ratios, the in-between picture, the window
tests.

**The two grains (6c.3), on the laptop.** The laptop has them too, between
its two Vulkan drivers: `combat_ab` with the look, the picture shown, the
roll off, every frame drawn, under SDL GPU.

| Compared, 43 shots of 640 x 480 | Result |
|---|---|
| The Radeon against llvmpipe | no shot equal; up to 285,861 pixels of a shot, the largest step 9 |
| In `f00420`, the Radeon against llvmpipe, pixels by step | 0: 21,339; 1: 122,887; 2: 90,642; 3: 53,606; 4: 17,567; 5 and over: 1,159 |
| SDL GPU against Direct3D 11, both on the Radeon | at most 760 pixels of a shot, the largest step 2 (5.4's numbers); 6 pixels of `f00420`, each one step |

The difference, made 28 times as large, is even noise over the whole frame
with no shape of the picture in it: 6c.3's reading, a second grain of the
same strength, and here it follows the driver and not the API.

**The owner's call on 6c.3, 2026-11-30: leave it.** The owner looked at
`f00420` under the two grains, whole and in a crop at four times its size,
with the difference beside them: "by eye, I don't see any difference. Even
zoomed in I can't tell". The grain's hash stays; a card may draw its own
grain of the look; DIV-0043 is not amended.

## 7. Not verified

- **Windows under `sdlgpu`**: what 6c.5 lists - a person's eye on a window,
  frame times, the ending's movie.
- **The look under Vulkan on the desktop's card** has another grain (6c.3;
  the owner's call, 6c.7: leave it); the rest of the look there was not
  shown equal apart from it.
- **A movie under `BOF3X_SWAP=flip`** (Direct3D 11) was not tried (6b.3).
- **A person's eye on a window.** The window tests of 5.6 ran on a headless
  Mutter and were read from the log, the shots and the compositor's
  screenshots. Not run at all: the laptop's panel, a drag of the window's
  edge, a display at 125 %, two monitors, the focus lost to another window,
  tearing or its absence.
- **The look's last pixels** (5.4): one step on at most 210 pixels of a shot
  on llvmpipe, from fused multiply-adds in the compiled HLSL. Not made
  equal.
- **The look's knobs** other than the preset's defaults and `scanroll=0`:
  ghosting, the shadow mask, the overscan crop, the wiggle and the blurs
  were not run under either backend in S2.
- **The grabs (DIV-0125), a second grab of one page**: whether a recipe run
  here reaches them was not checked. The scene shader's remainder (4.3) is
  in a grab's path alone, so its change is proven only as far as the recipes
  reach one. (Lines and points by texel: the game sends none, 5.9.)
- **Scale 4 and above**: the headless Mutter's screen is 1366 x 768.
- **Start-up time.** Memory is one number a run (5.7), not a study.
- **The slow checks** (`linux_tree.py --check`, `fnptr_census.py --check`)
  were left to CI, as this machine's notes say.
- **Other callers like D442's**: places that hand a C runtime block to a
  function of the game's that takes a 32-bit address were not searched for.
- **Direct3D 11's stalled second with vsync** (5.7): seen once, not
  repeated, not looked into.
