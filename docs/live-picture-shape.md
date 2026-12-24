# The picture's shape changed during play (DIV-0041, DIV-0258)

**Status:** BUILT. Section 5 says what was checked and what was not (2026-12-24). Asked for by an Android player
([issue 409](https://github.com/kerokline/BreathOfFire3PCPort/issues/409)); the owner's call of 2026-12-24: the live
switch itself, not a setting that waits for the next start.

The Config screen's QoL page has a row, **Screen**: 4:3, 16:10, 16:9 or 21:9. Left and right scroll through them, and the
picture takes the new shape at once. The launcher's choice (`wide=` in `bof3x.ini`, `BOF3X_WIDE`) is what a run starts
as; the row writes it back when the Config screen closes.

## 1. The one switch

`src/game/platform/widescreen.cpp` holds the shape in one place. `Widescreen_Mode()` is the shape chosen, in
`BOF3X_WIDE`'s numbers (0 4:3, 1 16:9, 2 21:9, 3 16:10). The first ask reads the environment; `Widescreen_SetMode`
changes it. Every reader of the width already went through that file's functions, at each use, so all that draws
(fills, anchors, culls, backdrops, the pillarbox) follows with no change of its own.

What was *built* from the width once, at the start, is made again at a change (`Widescreen_FrameBoundary`):

| What | How it follows |
|---|---|
| The render target | `render::RequestPad` with `RequestScale`; both backends remake it at the end of a present, as they did for DIV-0042's scale |
| The window | A windowed one keeps its height and takes the new shape's width, less where the screen is too narrow (`game_window::Reshaped`). Borderless, maximized and Android windows keep their size |
| The terrain cull, the area map's frame ranges, the inset, the backdrop's pairs | `Apply()` writes them again. The range operands name floats of ours at every width now, Capcom's values while 4:3, so a change writes no code |
| Menu boxes parked past the edge | `ReboundSlides()`. The faster slide's splits are now kept while 4:3 too, where the drawn x is Capcom's |
| The view ring's rim ([`wide-ring-round.md`](wide-ring-round.md)) | Wide to 4:3: its draw items go back to the pool. 4:3 to wide: filled at the next `MapView_Build`, because the title has no map to fill it from |
| The scene staging ([`wide-staging.md`](wide-staging.md)) | The rows are checked at every width at the start. A walk begun wide ends as it was planned; none starts at 4:3 |
| Smooth motion's kept frame (DIV-0230) | Dropped: it is of the other shape |

## 2. The order in a frame

A choice is made while a frame is recorded. That frame is presented in the old shape. At the end of the present the
backend remakes its target; then, on the game's thread and before the next frame is recorded, the game's columns change.
So no frame is drawn half in each.

## 3. The row

It is a scroll row (the owner, 2026-12-24, who chose these arrows from four; [`config-pages.md`](config-pages.md) 3): the shape in effect alone between two
arrows, because the four names together are as wide as the options column, with no gap. The order is from the narrowest
to the widest, and wraps. Init sets 4:3, the launcher's default. The row is disabled where the renderer is not ours.
With it the QoL page has six rows, which fills it.

On Android, where no launcher makes `bof3x.ini`, the options pages now make the file when it is absent. Before, a
change on them lasted to the end of the run there.

## 4. Quicksaves

A quicksave already loaded at another width ([`quicksave.md`](quicksave.md)), and the shape is not in it: it stays as
the player has it. A take between a change to wide and the next map build has an empty rim, so it is recorded as a
narrow take.

## 5. Checked, and not

2026-12-24, on the desktop, in `C:\Users\kerok\bof3x-runs\liveshape`, US English from the disc.

**The main check: a run that changes its shape against a run that starts in that shape**, the same recipe and the same
frames, compared pixel for pixel. Every compared picture was the same.

| Where | Changes | Pictures the same, for each change |
|---|---|---|
| A town, from the field menu | all 12 | 4 of 4 |
| The same, SDL's GPU renderer with smooth motion, on Direct3D 12 | 16:9 and 4:3 both ways, 16:10 to 21:9, 21:9 to 16:9 | 4 of 4 |
| The same, on Vulkan | 16:9 and 4:3 both ways, 16:9 to 21:9 | 4 of 4 |
| The world map and an area change | 16:9 and 4:3 both ways, 16:9 to 21:9 | 20 of 20 |
| A fight | the same three | 24 of 24 |
| Area 31, which the pillarbox frames; changed on the title | the same three | 39 of 39 |
| A quicksave taken before the change and loaded after it | 16:9 and 4:3 both ways | 6 of 6 |

- **The window** (Windows, windowed, in both window paths): the client went 640, 768, 852, 1120 and 640 x 480 with its
  corner in place. The first build drew one frame at half the scale at each change, because the scale was asked for
  before the window took its width; `game_window::TakesShape` ends that, and the log then has one target for each change.
  The town's comparison was run again after it: four changes, 4 of 4 pictures the same for each.
- **Android** (the x86-64 emulator, Android 15, key presses, no `bof3x.ini` at the start): the row changed 4:3 to 16:10
  to 16:9 on the title's Config screen, the file was made with `wide=1`, and the next start was 16:9. This was before
  the `TakesShape` change; the app builds with it and was not run again.
- **Self-tests:** the whole hosted suite at 4:3 and at 16:9, no mismatch (before the scroll rows); on the final build
  the modules changed here at all four shapes, and the suite on the disc-built image at its own base and moved to
  `0xA00000`. The i686, x86_64 and Android builds link.

**Not checked:** a real phone; Linux and macOS; a maximized or borderless window; a window on a screen too narrow for
the new shape; a change while a scene is in progress; French and German; a desktop player's `bof3x.ini` written by
the row (a recipe's run never writes it, and only Android was driven by hand).
