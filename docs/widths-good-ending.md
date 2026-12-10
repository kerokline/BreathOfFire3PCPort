# The good ending at the four widths

**Status:** STABLE (2026-12-10) - MEASURED on the laptop, headless, Linux ELF.
Not looked at by the owner beyond the 16:9 contact sheets.

PR #354 found that DIV-0041's four area-map range floats lay above the
based image's window on Windows, so the 64-bit builds stopped at the start
whenever widescreen was on. This check asks whether anything else of the
wide picture was missed: one long route at every width, `BOF3X_WIDE` 0 to 3.

## 1. The runs

- **Build:** the Linux ELF (`linux-x86_64` preset, based) of PR #354's head,
  `11d76792` (branch `fix/widescreen-ranges-in-window`).
- **Route:** `tools/recipes/goodEnding.txt` from `preMyriaFight`: Myria's
  dialogue, the Myria fight, the desert walk, the staff roll, Fin, and the
  clear-game save. 37,203 recipe frames. Played at 1x, as the recipe
  requires.
- **Command**, once for each of `--wide 1`, `2`, `3` and `0`, in that order:

  ```
  python3 tools/input_run.py tools/recipes/goodEnding.txt --host linux \
    --elf build-linux-x86_64/bof3x --game game/game --out DIR --lang en-US \
    --direct --only-slot0 --slot0-hold --wide W --minutes 35 \
    --env BOF3X_CACHE=$PWD/game/cache --env BOF3X_EXEIMAGE=$PWD/game/cache \
    --env BOF3X_SCALE=2 --env BOF3X_FILTER=point --env BOF3X_SHOT_EVERY=600
  ```

- **Where:** `~/bof3x-runs/ws1210/` on the laptop (`w0`..`w3`; the scripts
  in `tools/` there; not in the repo, since the frames are game pictures).

## 2. Results

| Width | Columns a side (log) | Time | Recipe frames | Frames saved | FATAL / CRASH / "outside the window" |
|---|---|---|---|---|---|
| 0 (4:3) | - | 1,250 s | 37,203 | 61 | none |
| 1 (16:9) | 53 | 1,250 s | 37,203 | 61 | none |
| 2 (21:9) | 120 | 1,250 s | 37,203 | 61 | none |
| 3 (16:10) | 32 (culls and staging at 53) | 1,249 s | 37,203 | 61 | none |

- **The 16:9 run passed the injection that PR #354 fixes:** `room ranges
  0x010DD1E0 16 (widescreen.cpp:110)`, then `area-map frame ranges [-252, 572]
  and [-102, 422]`.
- **The game is the same at every width.** The `randlog` lines (one random
  number a frame) of the four logs have the same MD5,
  `d362b922a295e2f2c1e0de2cd61d56c2`, 37,203 lines each. The fight takes the
  same course, and the wide picture changes only what is drawn.
- **Every run ended "exit 1", with no `done` line.** This is a fault of the
  harness, not of the width: section 3.

## 3. The finish: no recipe that quits logged `done` on Linux

The recipe ends with the owner's quit, F9 twice. The game left its loop,
took its window, sound and input down and returned 1, the normal exit, but
the harness logged neither `done` nor `FAILED`. Two causes:

1. `goodEnding.txt` had no `quit` step after the second `key f9`. Without it,
   `InputScript_Stop` would call the exit FAILED.
2. **On the Linux ELF `InputScript_Stop` was never called at all.** Windows
   calls it from `DllMain`'s `DLL_PROCESS_DETACH` (`src/hook/dllmain.cpp`), with
   `WavDump_Stop` and `StackWatch_Exit`. The ELF has no DLL. Its `main`
   (`src/hook/exe_host_posix.cpp`) closed the log and called `_Exit`, so no
   recipe that quits the game ever logged `done` there. The proof:
   `tools/recipes/f9ExitMode.txt`, which exists to test F9's quit and ends in
   `quit timeout 600`, ended `end: game exited`, exit 1, on the ELF from
   `cdb6dc3b`.

**The fix** (this PR): `EngineMain` in `exe_host_posix.cpp` calls the three
detach steps after `Game_WinMain` returns (step 26), and `goodEnding.txt`
ends with `quit` straight after the second `key f9`. The recorded `wait 1`
between them is gone: the game quits one frame after the press, so with the
wait in place the exit came during the wait, which `InputScript_Stop` counts
as neither the key step nor the `quit` step. That run logged `FAILED at
recipe frame 37203 ... with line 658 current` (the `wait 1`). After the fix:

- `f9ExitMode`: `input done at recipe frame 404 (Frame_Counter 403); the game
  quit as the recipe's quit step expected`, `end: done`, exit 0.
- `bridgeWalk` (a route that ends without a quit) and `goodEnding` at 4:3:
  section 5.

The WAV dump is refused on the ELF (`FATAL: wav: DSOUND.dll is not loaded`),
so `WavDump_Stop` returns at once there. It is called for the same order as
Windows' detach.

## 4. The pictures

The frames are written by the game itself (`BOF3X_SHOT_DIR`): 640 x 480 at
4:3 (`BOF3X_SCALE=2`), 426, 560 and 384 x 240 for the wide widths.

- **Centre against 4:3.** The central 320 columns of each wide frame
  compared with the 4:3 frame brought to 320 x 240 (nearest): mean
  difference 0 to 14 of 255 in every one of the 61 frames, and the same for
  16:9, 21:9 and 16:10. The rest comes from 4:3 being drawn at twice the
  resolution. Nothing is moved or missing in the middle of the picture.
- **The sides.** Width-by-width sheets of the area map, the dialogue, the
  fight (spells, menus, Nina's Charm, Ryu's Aura, the damage numbers, the
  HUD), the island scenes, the tunnel ride, the desert, the staff roll and
  Fin: the wide sides are filled at every width (walls, battle backdrop and
  effect lines, sky, sand, the vignette). Dialogue boxes, battle menus, the
  HUD and the staff roll stay in place.
- **Intended, by the owner's word (2026-12-10):** the red lines over Myria's
  island scenes move in the background; the shot of the sword in the sand is
  framed at 4:3, as the staff roll it leads from is.
- **Two notes, neither from PR #354:**
  - Recipe frame 15,000: the DRAGON menu is caught partway through its slide
    in, at a different point at each width. At 16:10 and 4:3 it is cut at the
    right edge, at 16:9 and 21:9 whole. This fits DIV-0041's faster slide. The
    next frame saved is 600 frames later, so the slide's end is not seen.
  - At 4:3 only, Fin's vignette leaves the floor lit in a few pixels at the
    two top corners (90 lit pixels in the 12 x 4 corners, against 0 at every
    wide width). Not compared with the PlayStation; likely Capcom's own
    picture at 4:3.

## 5. After the fix

The fix was built on `main` at `cdb6dc3b`, which does not have PR #354.

- **PR #354's fault is on Linux too, not only on Windows.** `goodEnding` at
  `--wide 1` on that ELF stopped at the start: `FATAL: widescreen.cpp:456
  Widescreen_Inject: 0x55555629b674 lies outside the window
  0x200000000000..0x200100000000`, exit 3. The ELF's statics lie at its own
  load address, above the window, as `bof3x.dll`'s do on Windows. With PR
  #354 (section 2) the same route passes the injection.
- `bridgeWalk` (no quit; the harness ends the game): `input done at recipe
  frame 2099`, `end: done`, exit 0, as before the fix.
- `goodEnding` at `--wide 0`, ending in `quit` with no `wait 1`: `input done
  at recipe frame 37203 (Frame_Counter 37202); the game quit as the recipe's
  quit step expected`, `end: done`, exit 0. Its `randlog` MD5 is the four
  width runs' `d362b922a295e2f2c1e0de2cd61d56c2`.
