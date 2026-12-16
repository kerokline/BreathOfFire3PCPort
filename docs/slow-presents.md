# The slow presents left on the desktop: a texture's own heap

**Status:** MEASURED and fixed on branch `render/slow-presents`, 2026-12-16,
on the Windows desktop (RTX 3060 Ti, driver 621.24, SDL GPU on Direct3D 12).
Follows [`music-thread-round.md`](music-thread-round.md) 14.8, whose guess,
"the first use of new textures", was half of it. Not run: an AMD or Intel
card, the Direct3D debug layer (it is not installed on this machine), the
owner's eye. **Direct3D 12 alone had it**: Direct3D 11, the players' default,
and Vulkan, the owner's own setting, show none of the spikes (section 3).

## 1. What was slow

With smooth motion on, the in-between is the first picture that draws a
frame's recorded commands, so it pays for every texture that is new in them.
`BOF3X_FPS_LOG=2` now writes a `present` line for each present of 3 ms or
more (section 4). On the route `balioAndSunder_2` the spikes are of two kinds:

| Frame | In-between, ms | What the line says |
|---|---|---|
| 539 | 23.2 | 84 textures made: 19.9 ms of it |
| 215 | 13.2 | 44 made: 10.3 ms |
| 737 | 8.7 | 20 made: 5.8 ms |
| 7874 | 24.9 | none made; 24.5 ms in the swap chain's acquire |
| 10933 | 14.6 | none made; 14.2 ms in the acquire |
| 838 | 7.2 | none made; 6.9 ms in the acquire |

- **Making.** The pixels are not it: their conversion and their copy were 1.4
  of frame 539's 23.2 ms. It is `SDL_CreateGPUTexture`, about 0.25 ms each.
- **Freeing.** Before 7874, 10933, 838 and 8505 the game gave up 250, 148, 66
  and 54 textures (a scene change): 24.5, 14.2, 6.9 and 5.9 ms, about 0.1 ms
  each. SDL destroys what was released inside `D3D12_WaitForFences`
  (`PerformPendingDestroys`), which the acquire calls.
- **Pipelines are not it:** none was made after the start in any run.

**The cause of both.** SDL 3.4.16's Direct3D 12 driver makes every texture
with `CreateCommittedResource`: a heap of its own, made and freed with it. A
test program on this machine, 84 textures of 32 x 32 and 256 x 256, BGRA and
R8, twice:

| | Make 84, ms | Free 84, ms |
|---|---|---|
| Committed, as SDL | 18.4 to 21.8 | 7.2 to 10.1 |
| Committed, `CREATE_NOT_ZEROED` | 18.5 to 22.0 | 7.7 to 10.0 |
| Placed in one heap | 0.27 to 0.52, and the heap 0.7 to 2.1 | 0.02 to 0.04 |

## 2. The fix

[`cmake/patches/sdl-d3d12-texture-heaps.patch`](../cmake/patches/sdl-d3d12-texture-heaps.patch),
a change of ours to SDL's driver: a texture that is only sampled (no target,
no storage, not the swap chain's) and takes 1 MB or less is placed in a shared
heap of 16 MB, in slots of 64 KB. Its slots are free again when SDL destroys
it, which is after the commands that use it have run. An aliasing barrier goes
before its first transition, as the memory may have been another texture's.
Any other texture, or one Direct3D refuses, is made as before. Heaps are kept
until the device goes.

`cmake/sdl_patches.cmake` applies it at configure time, once, on the Windows
builds, and stops the configure when it does not fit. SDL's `main` had nothing
like it on 2026-12-16: **when SDL's tag moves, look again, and drop ours if it
does.**

**Not taken:** keeping freed textures for the next of the same size. The route
makes 2,285 textures of 221 sizes, and of frame 539's 84 one would have been
found: the worst frames are the first use of new sizes.

## 3. The numbers

`balioAndSunder_2`, `BOF3X_INTERP=1 BOF3X_RENDER_API=sdlgpu BOF3X_FPS_LOG=2
BOF3X_DATLOG=1`, `--no-front`, a window of 640 x 480, each run cut at seven
minutes (12,350 passes), the sides in turn:

| | SDL's, run 1 | run 2 | patched, run 1 | run 2 |
|---|---|---|---|---|
| Pictures more than 20 ms late | 27 | 28 | 10 | 8 |
| - the in-between's | 21 | 20 | 3 | 2 |
| - the logic's | 5 | 7 | 6 | 5 |
| - the start's | 1 | 1 | 1 | 1 |
| The longest in-between, ms | 24.9 | 26.2 | 4.9 | 4.5 |
| Presented, 1% low (mean 59.94) | 51.48 | 51.45 | 52.98 | 53.13 |
| Presented, 0.1% low | 41.50 | 41.63 | 48.27 | 48.76 |

Frame 539's 84 textures take 0.70 ms where they took 19.9.

**What is left.** The logic's are battle starts and scene loads, 3.5 to 7.8 ms
of logic. The in-between's are 20.2 to 20.8 ms after the picture before, from
builds of 4.5 to 4.9 ms: about 2 ms of matching (`interp::Build`) and 1 ms of
converting six pages that change each frame.

**The other two APIs**, the same route on the patched build (the patch is not
in their path), without the `present` line on Direct3D 11:

| | Direct3D 11, run 1 | run 2 | Vulkan, one run |
|---|---|---|---|
| Pictures more than 20 ms late | 13 | 9 | 16 |
| - the in-between's | 6 | 3 | 5 |
| - the logic's, the start's | 6, 1 | 5, 1 | 6, 1 |
| - the music's | 0 | 0 | 4 |
| The longest in-between, ms | 5.3 | 4.0 | 7.1 |
| Presented, 0.1% low | 48.48 | 48.70 | 44.81 |

The Vulkan run's four of the music are `Sound_Tick`s of up to 17.7 ms, which no
other run of the day had; one run, not looked into.

Neither had the spikes: frame 539 took 3.8 ms at most on Direct3D 11 and 7.1 on
Vulkan (its 84 textures made in 3.7 ms), and 7874 under 3.6 on both. So a player
sees a difference only with Direct3D 12 chosen. The runs of
[`music-thread-round.md`](music-thread-round.md) set `BOF3X_RENDER_API=sdlgpu`
with no driver named, which on Windows is Direct3D 12.

**The pictures.** `worldMapAndAreaTransition_ab`, `textureglitch_ab` and
`whelpBoss_ab`, SDL's driver against the patched one on Direct3D 12: 35, 36 and
109 saved frames, each pair the same byte for byte (4 of them dark). The saved
frames are the engine's, not the in-betweens.

**Gates:** the i686 and x86-64 Windows builds; the Linux x86-64 build in WSL with
`linux_tree` and `fnptr_census` (the patch is not applied there; the `present`
line is compiled); the self-tests, hosted with every shadow, the exe host and the
moved base, each rc 0; `checks.yml`'s Python steps that need no prepared folder;
`frame_census build --check`. Not run: the Android build.

## 4. The `present` line

    present     fc N mid|frame total T build B run R create C convert V put P acquire A submit S made M uploads U bytes Y buffers F

Times in ms. `build` is the in-between's matching, `run` the recording of the
frame with `create`, `convert` and `put` inside it, `acquire` the swap chain's
texture (and SDL's freeing), `submit` the commands sent. The SDL GPU half
writes it; Direct3D 11 does not.

## 5. A lead: a wait at every present, cause not found

In the first two runs of the day the acquire waited 6 to 16 ms at **every**
present for up to a minute at a time (frames 788 to 1425, 2192 to 3810 and 3955
to the end of one; seven stretches of 4 to 51 s in the other), with no texture
made or freed, beginning and ending at different frames in each run. The owner
was at the machine, and the window was not in front. The five runs after them
had none.

**The wait is the graphics', not the engine's.** In the longer run, over 5,518
passes with the wait and 16,312 without: logic 0.08 and 0.09 ms a pass, 29.8 and
30.0 passes a second, the two pictures of a pass about 16.4 ms each against about
0.5. But the present is on the engine's thread, so the two waits take nearly the
whole 33.3 ms: 30 passes of more than 50 ms against 1.

**A covered window did not bring it back** (`balioAndSunder_2`, 25 s a phase,
one run an API, present mode mailbox, one 60 Hz screen). A script put a window of
its own over the game's:

| In-between, median / longest ms | Direct3D 12 (game never active) | Vulkan (game always active) |
|---|---|---|
| Visible | 0.82 / 4.0 | 0.66 / 3.5 |
| Covered | 0.80 / 2.0 | 0.59 / 1.2 |
| Half covered | 0.94 / 2.3 | 0.62 / 2.2 |
| Visible again | 0.56 / 1.5 | 0.28 / 0.7 |
| Covered again | 0.54 / 1.4 | 0.30 / 0.6 |

All ten phases ran 29.97 passes a second. So neither being inactive nor being
covered is enough on Direct3D 12. The owner then put the game behind
live windows (Direct3D 12, 3,348 frames, inactive and wholly covered by Chrome in
every sample, two a second): no wait, the in-between 0.76 ms in the median and
4.8 at the longest, 29.97 passes a second.

Not tried: an inactive window on Vulkan, a
minimized one, one being moved, another program drawing hard at the same time.
