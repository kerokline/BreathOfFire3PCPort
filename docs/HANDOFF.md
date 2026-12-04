# Handoff — next session

**Status:** IN PROGRESS (2026-12-02: item 000's step 1 rewritten for the wide-image round's stage B, waves 4 and 5 on
branch `wide-image/stage-b2` off `main` `c06ca0a5`, the PR #312 merge; 2026-11-23: `main` is `1071ec91`, the PR #278 merge, the PSP preset; item 00's first bullet is that day's proofs, run at the tip before it, `0805b220`; the rest of this file is as of 2026-11-20: `main` was `e9c1fb41`, the PR #267 merge; `v0.1.0-beta.1` was published on 2026-11-08 from `44fd3204`, the PR #212 merge; merged since the beta: PRs #213, #214, #217..#222, #224 and #227..#267 ([`STATUS.md`](STATUS.md) has a line each), none of it released; the item numbers below were not renumbered by this pass)
[`STATUS.md`](STATUS.md) says where the project stands. This file is what to
pick up, how, and the traps already paid for. It **points at evidence rather
than restating it**.

**Maintenance rule: rewrite, do not append.** At the end of a session, replace
the sections below so they are true *now*. No dated banners stacked on top of
old paragraphs, no "the claim above is withdrawn" — the sibling's handoff
accreted that way and became hard to read. History belongs in `git log` and in
the investigation docs; anything durable moves to `STATUS.md`.

## Where things stand in one paragraph

**10,088 functions are ours in the exe host, 10,087 in a hosted run** (the game's own code is all ours since PR #43; the count was last recorded at `a7c7a9e5`, [`STATUS.md`](STATUS.md) "Where we are"; not measured again at `ce75c996`).
**`origin/main` is `e9c1fb41`** (PR #267, 2026-11-20). **`v0.1.0-beta.1` is published** (2026-11-08, the tag at `44fd3204`, the PR #212 merge; `v0.1.0-alpha.6` stayed a draft and was deleted that day, its tag kept). **Since the beta, `main` took** the World Map Heal fix (PR #213, DIV-0208), the source-layout round's stages B0 to D with the cleanup round (PRs #214, #217), the save editor and its reference (PRs #218, #221, #222; DIV-0209..0211), the Proton fixes (PR #219, D411, D412), romhacks as mods (PRs #220, #227; issue #216), the image-layer round and its measurements (PRs #224, #231; DIV-0212, DIV-0213), the PSX media round (PR #228, DIV-0214, DIV-0215), the Linux native groundwork (PR #229), a docs truth pass (PR #230), the romhack's ten behaviours (PRs #232, #233; DIV-0216..0225) and its version 1.4 (PR #239), the learn cheat (PR #234, DIV-0226), the save slot's EXP bar (PR #235, DIV-0227), the owner's answers of 2026-11-12 (PR #236), the New Game and solo-character rounds' staging docs (PRs #237, #238), the solo-character mode (PR #240, DIV-0228, DIV-0229; issue #223), a romhack's patch added by itself, from its author's archive and under European English (PRs #241, #242, #244), the story watcher and the records' names (PR #243), smooth motion (PRs #245, #246; DIV-0230) the New Game round (PR #247, DIV-0231..0236), the cleanup and D420's fix (PRs #248, #249), a PPF applied to the data track alone (PR #250), the wide picture's model sprites, area 90 and the sea bridge's far end (PRs #251, #253; DIV-0041 amended, D425) and smooth motion's faults from the owner's play (PRs #252, #254, #255) - none of it is in a release (item 00). Before the beta, since the reading-row round (PR #106) it took the faster
text, the bit-15 round, the PlayStation verdict pass and twin-diff, fix wave 1023, the sound-layer round, the
issue fixes of 2026-10-24..26, build-difference prevention (the data diff and the every-door sweep), the spell
sweep and its fix wave, the two staged rounds, the away day (PR #158), D42's dial (PR #159), the boss sweep (PR #161), the ledger-fields round (PRs #162, #164), D397 and issue #163
(PRs #166, #167), the relocatable-image round (PR #168), the enemy-information cheat (PR #169), the pool fold (PR #170), and after alpha.6 issue #141's model box (PR #171), the no-fail minigames cheat (PR #172), the item sort (PR #173), the dock's legend (PR #174), the mountain passes (PR #175), the exe-gap round (PR #176),
issues 177..179 (PRs #181, #182), the 64-bit build round (PRs #183, #187, #207, the FMV decoders DIV-0205 in the
last), DIV-0202 (PR #186), issue #185 (PR #188), issues 184 and 189 (PR #193), issue #191 (PR #194), the desert
faerie entrance DIV-0204 (PR #202) and the ending scenes (PR #209)
([`STATUS.md`](STATUS.md) lists them with their PRs). Every round branch the earlier versions of this file called
local or unpushed is merged; the local branches with commits not in `main` are listed under "In flight". **No PR is open** but this records PR, `docs/exe-retire-proofs` (2026-11-20).
Owed throughout:
the owner's play, eye and ear ([`owner-review.md`](owner-review.md), item 13). Layers built before DIV-0148 carry
no staff roll and the tooling install's `en-US` overlay predates DIV-0069's fishing tag 3: rebuild a language
(`importer.py build`, or `loc_build.py all --discs` for an install's `DAT\<tag>.*.DAT`) before comparing one.

## Pick up here

000. **The road to macOS and Android** (the owner's order, 2026-11-30: the wide-image round, then the x87 rewrite).
     **Stage A of the wide-image round is merged (PR #307, 2026-12-01)**: the based image (IDEAS I53, road (B)),
     [`wide-image-round.md`](wide-image-round.md), [`based-image-design.md`](based-image-design.md) (the owner's calls:
     PIE; `Low32` of a function pointer a compile error in the based build; the function-cast rule in
     `width_census.py --check-based`), [`based-image-census.md`](based-image-census.md),
     [`based-image-code-words.md`](based-image-code-words.md), [`quicksave-portable-audit.md`](quicksave-portable-audit.md).
     The window probe passes on ARM64 macOS, x86-64 macOS, Linux x86-64 and ARM64, the Android emulator and Windows
     (`platform-probes.md` 6, 6.1; on Windows the placed stack with the thread block's three fields set works).
     **The yield track's Y1 is this PR's** (`state-by-name-sites.md` Part Y1): 11 sites (16 to 26) in
     `transition.cpp`; the 28 not-portable frames the audit measured stand at sites; 11 takes loaded forced-portable in a
     second process, equal for 471 to 488 ticks; `bridgeWalk` and `combat` hash identical to the base, `shisuMinigame`
     one tick of the music thread's flags (the base gives both), `masterAndManillo` one page from tick 715 (words
     naming our `fishing_text.cpp` buffers, moved a page as the code grew: a gap in the state hash). The desktop's
     checks (`D:\bof3x-runs\s4b`, `y1.sh`): the i686 build compiles, 1,128 of 1,134 objects byte-equal to `main`'s,
     the code differing in `transition.cpp` and the three users of `task_yield.h`; the hosted shadow suite 0 mismatches;
     the exe host's self-test exit 0. Not run: the moved base (D443, PR #308), the 64-bit build, the ten routes on
     Windows. Sites 16, 20, 21, 26 no route reaches. `analysis/yield_audit.tsv` carries Y1's sites (`--check` 0).
     **Next, for a new session (the owner, 2026-12-01: stage B and Y2a go to another session):**
       1. **Stage B: waves 0 to 3 merged (PR #312, `main` `c06ca0a5`); waves 4 and 5 run on the desktop on branch
          `wide-image/stage-b2`, not merged, no PR yet** ([`wide-image-stage-b.md`](wide-image-stage-b.md) section 3,
          the "as run" subsections). Waves 0 to 3 (2026-12-01..02, the laptop): every widening through the doors,
          1,093 bare widenings to 34, 536 bare code-side to 0, the based compile 616 failing objects to 0; call 4
          (`--check-based --no-bare-code` in CI). **The desktop's wave 3 checks ran** (2026-12-02, PR #312's comments,
          now the doc's "The desktop's gates for wave 3"): i686 0 differ of 1,134, the hosted suite 0 mismatches, the
          ten routes on the Windows exe hosts identical to the base at 64 and 32 bits, and `f490088c` alone 0 differ.
          Waves 4 and 5 (2026-12-02, the desktop, six Opus agents in worktrees under `D:\bof3x-runs\sb2`, the Linux
          halves in the WSL): the room of ours and our statics in it, the handles, the start-up on POSIX and
          Windows, the task switch, the snapshot and the reporter, and W5-t's orphan-verdict check; i686 0 differ on
          every unit and on the wave 4 tip, the based compile 0 errors on Linux and on the new `x86_64-based`
          preset; it does not link. The final tip's gate passed (the hosted suite, the exe host's self-tests at
          both widths and on the moved base), and the ten routes are identical to the base on the Windows exe
          hosts at 64 and 32 bits and on the narrow Linux ELF (the WSL, a US-disc home). **Owed:** the PR, at
          the owner's word. **The owner's call of 2026-12-02:** `Game_HInstance` in a
          based Windows exe holds `ImageBase()`, and Windows is handed the real handle directly (the doc's
          section 7, call 6: the louder failure is preferred); stage C writes it. **Next: stage C, the first
          based run** - the list is the doc's "What waves 4 and 5 leave for stage C" (the link's three names
          `CodeLookup`, `PatchBytes`, `OwnToken`; the PIE link; `make_exe.py`'s based PE; and the rest).
          **Stage C is staged** ([`wide-image-stage-c.md`](wide-image-stage-c.md), 2026-12-02, not launched):
          wave C0 (three design notes - the own table's index rule, the based PE, the state hash across the
          two builds - the probes and a reading), C1 (six writing units, disjoint by file), C2 (the first
          Linux start), C3 (the Linux runs), C4 (Windows); its section 7 holds five calls for the owner.
       2. **Y2a is built (2026-12-01, the desktop, branch `quicksave/y2a-frame-record`;
          [`yield-site-record.md`](yield-site-record.md) 8)**: the frame record - the table (`kFrames`, no row yet),
          the marks (`FrameAt`, `FrameBody` around `FieldTaskLoop`'s handler call), `Task_YieldFrames`, the list at
          site 27 and its walker (`ResumeFrames`), `Parse`'s refusal of a list this build cannot resume from,
          `Scena17_EndTask` at site 28, the census's frame check. `PartySet_ErrorLoop` not named (29 stays free).
          Two things the design note lacked: `Task_Restart` zeroes the task's mark depth (one store of ours in each
          switch header - a restart leaves frames without returning through them), and an exact load marks the
          marks unknown until the loop's next pass. The state hash is identical to `main`'s on eight routes (its 8.5);
          site 28 is built and never taken (8.6).
          **Next: Y2b, the scenes** (its section 5 and 8.3: leaves L3-L8, frames 9, 23, 24; chapter-jump saves at
          each step's sleep; `Scena17_Outro00` and site 28 on `myriaFightAndEnding`). The scene steps under the
          menu are left not portable. **Y2c has its recipe** (2026-12-03): `tools/recipes/genmelFlier.txt` (play with
          `--env BOF3X_TEXT_SPEED=1`) reaches `Scena03_GiveFlier`, chapter 3's object handler 5 (was `Scena03_Object5`),
          at recipe frame 10,359 ([`scena_sc3.md`](scena_sc3.md) 2.2). **Y2d has its recipes** (2026-12-03):
          `tools/recipes/fishFails.txt` and `fishFails2.txt` reach `FishingPanel_S8Leave`, the fishing panel's stage 8
          ([`yield-site-record.md`](yield-site-record.md)). A resume entry no take has proved is not built.
     **After the round, the x87 rewrite** (IDEAS I75 step 1). Owed by a person: the probe's app on a phone; a recipe for
     Y2d. **The Pi's probes are run (2026-12-03, [`x87-arm64-probes.md`](x87-arm64-probes.md))**: the
     low-memory and window probes pass, the tree compiles for ARM64 but 82 of 847 files, and the round's scope
     grows by the 27 `long double` files (its section 6 is the prep list).

00. **Next, 2026-11-16** (the order is the owner's; these are the candidates):
   - **The SDL GPU render backend (IDEAS I63): stages S1 and S2 done on the laptop, 2026-11-28 and 29, branch
     `feat/renderer-sdl-gpu`, not merged to `main`** ([`sdl-gpu-round.md`](sdl-gpu-round.md); scratch
     `~/bof3x-runs/sdlgpu1128`, `radeon1128`, `s2_1128`). `BOF3X_RENDER_API=sdlgpu` runs the recorded frame through
     SDL3's GPU API (Vulkan, Linux only); Direct3D 11 is still the default. **The owner, 2026-11-28 (evening): the
     branch merges into `main` after S3, and the launcher's setting waits until then.**
     **S1:** the shots are byte-equal to Direct3D 11's on llvmpipe; on the Radeon they differ by one step in the
     draw by texel (accepted, counted). The Radeon's run-to-run fault is traced and avoided (its 5.3).
     **S2 (its 5.4 to 5.8):** the SatPixie look is Direct3D 11's picture to one step on at most 210 pixels of a
     shot, once the GLSL's remainder was made what FXC compiles `fmod` to (its 4.3: the look's grain is seeded by
     it); the wide picture at three ratios, scale 1 to 3, the present's scaling, the movies (a whole multiple and a
     fit) and the in-between picture are byte-equal on llvmpipe; both backends pass one window sequence (maximise,
     borderless and back with the scale change, minimise, back) and vsync; a frame's draw step is under 2.2 ms on
     the game thread under either. `BOF3X_SHOT_PICTURE=1` is now Direct3D 11's too.
     **The window tests ran on a headless Mutter, not on the laptop's panel:** the laptop's session was locked, and
     a window that never gets the focus leaves the game at frame 1 (`App_Active`). **Owed: the owner's eye on a
     window of the laptop's own desktop under `BOF3X_RENDER_API=sdlgpu`** (a drag resize, F8, the 125 % scaling),
     in `sdl-gpu-round.md` 5.6's "Not run".
     **Next is S3, Windows, staged 2026-11-29** ([`sdl-gpu-round.md`](sdl-gpu-round.md) 6a has it in full). The
     owner's answers that day: **Direct3D 12 first** on Windows (what a player expects there; it needs no Vulkan
     loader); the Win32 window path stays supported under `sdlgpu`, for the hash checks; draft pull request #302 is
     open so that CI builds every push (it does not merge before S3's end). SDL's Direct3D 12 backend takes the
     DXBC that FXC writes (shader model 5.1), so no DXC and no DXIL: the round's earlier line on that was wrong.
     **The laptop's four edits before S3 are done, 2026-11-29** ([`sdl-gpu-round.md`](sdl-gpu-round.md) 5.10;
     scratch `~/bof3x-runs/s3pre_1129`): no picture changed (the shots and the movie's frames byte-equal to S2's
     under both backends on llvmpipe). What the desktop finds:
       1. **The build switch:** `-DBOF3X_SDLGPU=ON` (off on Windows by default). It adds `render_sdlgpu.cpp`,
          takes the name `sdlgpu`, and sets `SDL_GPU`; SDL's Vulkan driver on Windows still wants `SDL_VULKAN`.
          Never configured on Windows.
       2. **The window:** the backend reads `Options::sdl_window` (`game_window::SdlWindow`), not `hwnd`. The SDL
          window path needs nothing more; the Win32 window path returns null and the backend stops by name, until
          S3 makes an SDL window for the HWND and returns it there.
       3. **The driver:** `BOF3X_SDLGPU_DRIVER=direct3d12|vulkan`; unset, Windows tries `direct3d12` then `vulkan`.
          The driver, the device and the shader format are one log line; no device is a stop that names what SDL
          has and what the build has.
       4. **The shaders:** `kShaders` in `render_sdlgpu.cpp`. Direct3D 12 is a generated header and a second entry
          in each of the eight rows; nothing else.
       `render::PresentMovie` is still off Windows alone (the desktop's item 3 decides).
     **The desktop, before S3: done 2026-11-29** ([`sdl-gpu-round.md`](sdl-gpu-round.md) 6b; scratch
     `D:\bof3x-runs\sdlgpu-desk`):
       1. SDL's GPU API links into both Windows widths with the laptop's switch on (`BOF3X_SDLGPU`), and
          its Vulkan driver with a second option, `BOF3X_SDLGPU_VULKAN` (measured before the two were merged, as
          SDL alone; the backend's own file not yet compiled in). Direct3D 12 adds about 100 KB to a stripped binary, Vulkan about 165 KB more; no new import.
       2. Reference shots under Microsoft's Direct3D 11: eighteen runs, exit 0, kept beside the scratch with a
          digest of each in the doc - the five `_ab` recipes twice (every pair byte-equal), the shown picture,
          the look (one step on 1 or 2 pixels from run to run), three wide ratios, the frame hashes. The edited
          Direct3D 11 half compiles at both widths and the 32-bit build ran them; the 64-bit build was not run.
       3. **The movies: GDI is not shown** in a window that an SDL GPU swap chain has presented to, under
          Direct3D 12 and Vulkan, at both widths (a probe: the draw succeeds, the screen keeps the last present,
          also after the window is released). So Windows under `sdlgpu` takes `PresentMovie`, as Linux does.
       4. The Direct3D 12 shaders exist: `shaders_d3d12.h`, eight shaders as `vs_5_1` / `ps_5_1`, from the one
          HLSL text with the macro `SDLGPU` (`tools/compile_shaders.py` writes and checks both headers).
          Direct3D 11's bytecode is byte-equal to before. SDL makes the backend's six pipelines of them in a
          Direct3D 12 device and a frame through the scene and present pipelines reads back right; the look's
          four were made, not drawn. They are not yet rows of `kShaders`, and the start-up source check for them is not written: S3's first step.
     **S3 on the desktop: run 2026-11-29 but for a person's eye** ([`sdl-gpu-round.md`](sdl-gpu-round.md) 6c;
     scratch `D:\bof3x-runs\sdlgpu-desk\s3`), built with `-DBOF3X_SDLGPU=ON -DBOF3X_SDLGPU_VULKAN=ON` (the switch
     is still off by default on Windows). The Direct3D 12 shaders are rows of `kShaders`; the movies are the
     renderer's under `sdlgpu`; the Win32 window path gets an SDL window for its HWND. On an RTX 3060 Ti:
     Direct3D 12 and Vulkan draw the same bytes (329 of 329 shots without the look); against Direct3D 11 they
     differ by one step on at most 1,080 pixels of a shot, and not at all with the draw by texel off; the frame
     hashes agree; the opening's movie is the decoder's bytes; the Win32 path, the hosted `BOF3.exe` with Capcom's
     procedure and the 64-bit build each draw the 32-bit SDL path's bytes. **The look under Vulkan on that card has
     another grain** (its hash reads `sin`'s last bits). **The owner, 2026-11-30: leave it** - seen side by side on the laptop,
     where the Radeon and llvmpipe differ the same way, no difference by eye (6c.7); DIV-0043 is not amended.
     **The state hash, 2026-11-30** (6c.6; the merge of `main` at `1d199d1e`): the ten `o7w` routes under
     Direct3D 11 twice, Direct3D 12 and Vulkan, identical on all 45,066 ticks; the five shot recipes on the merged
     tree give 6c.2's numbers. CI's Linux build compiles the S3 edits. The pull request is out of draft.
     **Left of S3:** the owner's eye on a window (a drag, F8, borderless, minimise, the focus lost, 125 %, vsync),
     frame times, the ending's movie. **Linux on the merged tree, the laptop, 2026-11-30** (6c.7; scratch
     `~/bof3x-runs/hash1130`): the ten state-hash routes identical between Direct3D 11 and SDL GPU on all 45,257
     ticks and against the pair of 2026-11-23; `tg900`, the opening's movie and `textureglitch_ab` byte-equal
     between the backends and to S2's on llvmpipe. Of S2's runs not repeated there: the wide ratios, the
     in-between picture, the window tests. Then the owner's
     merge (done: PR #302, `3cfbe61d`) and the launcher's setting. **S4's build and launcher are built, 2026-11-30, branch
     `feat/sdl-gpu-s4-launcher`, pushed, no PR** ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 2a; scratch
     `D:\bof3x-runs\s4`): the backend is in both Windows builds by default, `api=d3d11|d3d12|vulkan` and the
     Settings tab's "Graphics API" page (a grey entry by SDL's answer), DIV-0251; one recipe through the key under
     each word is byte-equal to S3's shots. **Linux through the key, the laptop, 2026-11-30** (its 2c; scratch
     `~/bof3x-runs/s4_1130`): headless, `api=vulkan` reaches the backend; the five `_ab` recipes byte-equal between
     `d3d11` and `vulkan` on llvmpipe and to S2's, the Radeon's numbers again; the ten state-hash routes identical
     on 45,257 ticks; `api=d3d12` is refused in words and starts Direct3D 11; the page draws. **On Windows, the desktop, the same day** (2a): the comparison through the key (4C): the five recipes
     on both widths, the look, the wide ratios and the movie's frames equal to S3's, the state hash identical under
     the three entries on the ten routes. **What PR 306 listed as not verified, run on the desktop 2026-12-01** (its
     section 2d, 127 runs): the shots, the look, the wide ratios and the movie equal to 2a's after the present-mode
     change, both widths; the in-between picture; the 64-bit state hash identical under the three entries (45,066
     ticks); a quicksave across the entries exact on 30 loads (the key is not in its settings); the hosted suite and
     the exe host pass. **Two finds, neither S4's:** the moved base's snapshot self-test fails since 2026-11-26 (a
     quicksave's word naming at a moved base; fixed on branch `fix/movedbase-snapshot-selftest`, not merged), and
     `quicksave_census.py check` has 783 objects with no rule (not in CI; its rules are behind the tree). Left of S4:
     4M's items 2 (a driver forced absent), 4 and 6. **S5 is staged, not launched**: S4 is the launcher's "Graphics API" box and the backend
     in the Windows release, with no default changed; S5a makes the renderer ready on the machines that exist (a
     build with no Direct3D 11, the shaders as MSL, a GPU probe for the Pi, the Mac runners and Android); S5b, the
     first picture on each system, waits for the based image and the x87 rewrite. The twelve owner's calls are answered
     (2026-11-30, its section 6: all as proposed; a Mac of the owner's may test the Metal build); the S4 build is in
     the owner's play folder, and S4 is closed after the owner's look at the page and at a window. No word yet
     launches S5a. Found on the way and fixed: D442 (S1). **The desktop's review**
     ([`s1-s2-code-review.md`](s1-s2-code-review.md), 2026-11-29): the 32-bit Windows build compiles at `e4b39630`
     (not run), no correctness fault, three findings taken up on the laptop the same day (its section 6).
   - **State by name (IDEAS I54): RUN on the laptop 2026-11-25, branch `sbn/round`, not merged to `main`, no PR**
     ([`state-by-name-round.md`](state-by-name-round.md) 4b; scratch `~/bof3x-runs/sbn1125`). A quicksave is format 2;
     a take at one of fifteen yield sites loads in another build; anything else another build refuses and offers as
     its save (F5 asks). DIV-0248 (the came-from place in a save's tail), DIV-0145 / 0147 / 0121 amended, D439.
     **Run on the desktop 2026-11-26** ([`state-by-name-proof.md`](state-by-name-proof.md) 10): both Windows builds
     compile, the self-tests and the hosted suite pass (one stop, `SndBuf_Play`, was `main`'s: `fe203d57`), the width
     and system rows load portable and equal on 34 or 35 of 42 portable takes in every direction, and the seven or eight that
     differ do so under a load that is not portable too or on the page the hash reads raw. **The owner's calls of
     2026-11-26 are made** (the round doc 4b): a code word is named by where it is; the state hash skips our text
     pointers (179 ranges) and the pairs are `orig7` / `o7w`. **Still owed:** the cause of the two title takes
     (`s100`, `s180`) differing on Windows, the 32-bit task census, the owner's eye on F5's question and on
     the fishing menu's held leave choice (DIV-0121's amendment, D439). The editor's zero tail
     is the editor's repository's. What follows is the staging's text.
     ([`state-by-name-round.md`](state-by-name-round.md), branch `docs/state-by-name-staging`): the owner's first
     larger change after `v0.1.0-beta.2`. Measured on the laptop: the task census (`BOF3X_TASKCENSUS`, a read-only
     probe; 16 routes on the Linux build). The round is two waves - the quicksave's format 2 and the words written by
     what they name, the yield word and its resume entries, the region table, a refused quicksave loading as its
     save; then the participants, the fade waits, and the cross-build proof. **Before a launch:** the owner's calls 3
     to 8 (section 7 there; 1 and 2 answered 2026-11-24), and section 9's list - the census is from the 64-bit Linux build only.
   - **Three scene faults, 2026-11-25 (branch `fix/scene-touchups`, [`scene-touchups-1125.md`](scene-touchups-1125.md)):**
     DIV-0071's two amendments (sprites of one layer keep Capcom's order; Rei kept in his layer at Bunyan's table - the
     general form, a second list tested against what the sprite drew, cut feet on other routes and was withdrawn, so
     that class is open), DIV-0246 (Rei's tail over Bunyan's table during the swipe; withdrawn 2026-11-30 on branch `fix/layering-opaque-box`), DIV-0247 (the plate drawn whole) and DIV-0041's amendment (D284, the sunset's sky
     in a wide picture). Owed: the owner's eye on the three scenes, the question in
     [`owner-review.md`](owner-review.md)'s top section, ~~D438~~ (the sound group's self-test: traced and fixed in the state-by-name round, `fe203d57`), the ten state-hash routes (DIV-0071 is off in a hashed run, so
     they are expected unchanged; not run), a look at 21:9, and the skies of kind 0x18's sub-kinds 0x15, 0x44 and 0x61
     against the backdrop conflict.
   - **A PSP disc's text on a PC install (2026-11-23, [`loc-build-psp.md`](loc-build-psp.md) 12):** built and diffed
     and run through setup (PC + US disc + PSP-EU). Owed: the owner's play under `en-150` there (fight 26's turn
     counter, the fishing equip headings and the staff roll stay the port's under that layer; not seen). Open for the
     owner: the launcher's name for `en-150` says "European PlayStation script" when the PSP built it; and the PSP's
     English is not offered beside the European disc's (one tag).
   - **The beta.2 hardening proofs ran on 2026-11-23 at `main` `0805b220`** ([`hardening-1123.md`](hardening-1123.md)):
     the ten routes at both widths, the hosted suite, the self-tests, the three `quit` recipes, a game under
     `BOF3X_ARENA=1`, the Definitive Edition 1.4 mod on a new US-disc install, and two battles on that install at both
     widths, all passed or explained. **Where a bullet below says one of these is owed or not run, this is newer:** the
     smooth-motion fixes' ten routes (with the box clear), PR #246's three recipes, the 64-bit build with a game, the
     save list on the 64-bit build (every route opens it), the 64-bit battle on a disc-built install, `BOF3X_ARENA=1`,
     and the romhack behaviours' self-tests, routes off and fuzz off. D431's open item was closed by wave B's B2c
     ([`linux-round.md`](linux-round.md)). **Left by it:** `BattleFlow_TaskCurrent+0x38` in the skip list or the fold
     for disc-built installs; `AbilityList_ForType` in the `rest_2e` fuzz group's callees; the ten routes with smooth
     motion on; the hosted fuzz with `TownWarp` on (no mod layer in a PC folder). The runs' root is
     `D:\bof3x-runs\hard1123` (the worktree `wt`, the install `home`, the outputs `p`), removable once read.
     **The `v0.1.0-beta.2` tag is no longer held (2026-11-24):** the owner played the Linux build's first scenes, the ten routes agree with Windows (PR #285), the beta.1 upgrade path ran ([`STATUS.md`](STATUS.md), its top entry), and the owner gave the word to tag.
   - **D420 is fixed (merged as PR #249, 2026-11-15; the cleanup below merged as PR #248, `main`
     `31925318`):** the state hash's "sound page" noise was the real keyboard's bytes (`Key_State`, typed anywhere on the
     machine) and a late frame's undrawn environments, named from the solo proof's kept runs with the new
     `tools/statehash_explain.py` ([`state-hash.md`](state-hash.md) 5a; [`known-defects.md`](known-defects.md) D420). A
     recipe now clears the key bytes and a hashed run draws every frame: `cutsceneAndNue` under injected keys and full
     load is identical to a quiet run on every tick, where `main` differs on 3,000 ticks. **So a proof run in the exe
     host no longer needs hands off the keyboard**; a build beside it still gave false differences once (the
     image-layer round's trap) and that is not measured again. Not run: the ten routes, the 64-bit build with a game,
     the hosted shadow suite. A proof whose base is older than this branch compares a build with the fix against one
     without: identical on a quiet machine (measured on this route), noise on the old side only.
   - **The cleanup of 2026-11-15 (merged as PR #248):** DIV-0231 and DIV-0232 are tier Intent, the owner's
     answer of 2026-11-15 to PR #247's question, so only "As shipped" turns the two New Game screens off; D422 (a
     `ja-JP` name with a pair code drawn with the pair's placeholder in the party row and the member target banner)
     was seen in a game and fixed by DIV-0057's amendment ([`known-defects.md`](known-defects.md) D422; the 64-bit
     build of it not run in a game, no ten-route proof); three local branches' work landed (`dialog_test.py` by its own
     process, [`stale-overlay-state.md`](stale-overlay-state.md) with its two tools, the crane and the sailor's tides
     left out of DIV-0188); 28 worktrees, the merged local branches and every branch on `origin` but `main` removed.
   - **The owner's word of 2026-11-16** ([`owner-review.md`](owner-review.md), its top section): the New Game screen
     seen right under English and Japanese; smooth motion and the solo mode in the owner's play, an issue raised for
     each thing met; the two known romhacks apply and unapply. Where a bullet below says "nobody has played" of
     those, this is newer.
   - **The wide picture and smooth motion, PRs #250 to #255 (2026-11-15)** ([`STATUS.md`](STATUS.md) has a line
     each): owed is the ten-route state-hash proof for the three smooth-motion fixes (none recorded), and
     [`frame-interpolation.md`](frame-interpolation.md) section 6 item 18 is open (holes in the sea after a late frame,
     in both builds).
   - **`v0.1.0-beta.2`.** Everything merged since `44fd3204` is unreleased. The routine is
     [`releases/README.md`](releases/README.md). To settle first: whether a `disc-patch` mod ships as playable (the
     disc-patch round's group D, the release, is held by the owner's call 1, [`disc-patch-round.md`](disc-patch-round.md);
     the owner played the Definitive Edition 1.0 mod on 2026-11-12, and 1.4's rules, a patch added by itself and the
     `en-150` build are not played); whether smooth motion ships as it is (off by default, experimental, its open items
     in [`frame-interpolation.md`](frame-interpolation.md) 6); **the state-hash pairs are recorded again
     as `cn_<route>_orig5` / `_orig5b`** (2026-11-16 and 2026-11-18, a build of `main` `df083903`; item 15,
     [`state-hash.md`](state-hash.md) 6): every pair agrees with itself on every tick, ours at that build
     (`_m1116`) differs only by ledgered changes, and a hosted run of ours with those changes off is identical to
     the pair on all ten routes. A run of ours at `main` `e9c1fb41` (2026-11-20, the exe-retire round's proofs,
     [`exe-retire-round.md`](exe-retire-round.md) 9a): identical to `_m1116` on every tick but for the noise pages
     `0x6C3000` and combat's last-tick `0x7E1000`, so the pairs' reading still holds.
   - **The New Game round is merged** (item 18; PR #247, 2026-11-15). The owner saw it right under English and Japanese (2026-11-16). Owed: the rest of the play list
     ([`owner-review.md`](owner-review.md), section "2026-11-14, the New Game round") and what the PR lists as not run.
   - **The solo-character mode is merged** (PR #240, 2026-11-13; IDEAS I56, issue #223 closed;
     [`solo-character-round.md`](solo-character-round.md), [`solo-character-proof.md`](solo-character-proof.md) 6e). The
     owner's condition is met (2026-11-15, D420 fixed: the page's bytes were the real keyboard's and a late frame's, and
     `cutsceneAndNue` with the mode off is identical to the round's pair on two replays; proof doc 6e). The owner is playing through it (said 2026-11-16, no finding yet; owner-review's top section); the save
     editor's Solo champion field has not been looked at in the editor; the harness could not end fight 35 with record 6
     or fight 46 with record 2; fight 22 and a won bout of fights 18 to 20 are argued from the code only; fight 16's extra
     section on installs other than the PC files.
   - **Smooth motion** (DIV-0230; the prototype PR #245 and PR #246, 2026-11-14; [`frame-interpolation.md`](frame-interpolation.md)):
     off by default and experimental. Owed: the owner's play and eye (frame doc section 6, the row in
     [`owner-review.md`](owner-review.md) "Decided and built, not yet seen live": battles, menus, bossAndFlash's beam, the
     Settings page's tighter layout), the music by ear (IDEAS I68). PR #246's own tip did not run the ten-route proof (the
     changes after the 2026-11-14 proof are in the in-between's builder and the launcher); the three recipes it ended with
     `quit` (`desertSummary`, `overheatAndDeepSea`, `shisuMinigame`) have not run since. 2026-11-16 (branch `render/interp-qc`): no in-between after a late frame (frame doc 6, item 18, closed); D426, the original's missing present after a late frame, fixed by DIV-0237 (owed: the owner's eye, a run at `BOF3X_SPEED` above 1 and under the hosted `BOF3.exe`); item 19 open; `tools/interp_stats.py` and `tools/interp_motion.py`, and the loose battle frames they list, not read (frame doc 4a). 2026-11-28 (branch `render/interp-map-cells`): the ground's quads paired by the map's draw items, which closes the seams of a turning camera on Mt. Gauss (frame doc 6, item 22; owed: the owner's play); the cliff corner that wiggled after the slope was not reproduced, by the dumps or by the owner on either build, and is set down at their call (item 23).
   - **The Linux round, unit LB0 (2026-11-17, branch `linux/long-pass`, merged as PR #259 on 2026-11-18):** `long` in `src/game` and the generated
     header is fixed-width, variadic functions carry no `__cdecl`, and the save list's search and the file layer's descriptor
     calls are in the OS seam (`os/find.h`, `os/stream.h`): 764 of 802 source files compile for x86-64 Linux (40 of 813
     before; [`linux-round.md`](linux-round.md), "LB0 as run" and its second part). The hosted shadow suite passes; the
     routes were not run. The 38 files left are L2's, L3's, the renderer's headers and `_msize` (`analysis/linux_tree.tsv`).
     Not read: `long` in `src/render` and `src/audio`. On the 64-bit Windows build the save list's search handle is now a
     slot number (it was a narrowed address): open the save list there once.
   - **The three PRs were reviewed after their merges, 2026-11-18** ([`linux-round.md`](linux-round.md), "The review of the
     round's three PRs"; D428..D431). Owed by the owner: with an AltGr layout and `BOF3X_OFF=KeyboardSdl`, press AltGr in
     the game and read the log for `DIK 0x1D ... is down to DirectInput and up to SDL` (DIV-0239's list). Open for stage
     LC: a crash in `MoveFileKeep`'s third way leaves a zero-byte slot file that the next F6 refuses (D431).
   - **The 38 files are staged as one round** of ten groups in two waves ([`linux-round.md`](linux-round.md), "The 38 files,
     staged as one round"). **Wave 1 ran on 2026-11-17** (the owner: the round runs here) on the branch
     `linux/wave1`: 794 of 806 files compile for x86-64 Linux, 12 wait for wave 2, 9 are Windows files by design
     ("Wave 1 as run"). **The ten state-hash routes ran on the merged branch on 2026-11-18:** seven identical to
     `m1116` on every tick, three differ on the one page `0x6C3000`, which two runs of the same build also differ on.
     The hosted shadow suite (922 lines of 0), the exe host and the moved base passed there the same day.
     **LB0 and wave 1 are on `main` (PRs #259 and #261, merged 2026-11-18).** Not known to have run: a game with `BOF3X_ARENA=1` (`music_heard.py`
     passed on two routes on 2026-11-20, [`exe-retire-round.md`](exe-retire-round.md) 9a). **Wave 2 ran and is on
     `main`** (PR #262; the review, PR #264): every source file compiles for x86-64 Linux, and the keyboard is on SDL3
     with no launcher option. Call 1 is answered (the owner, 2026-11-18): frost takes the round over when he is ready.
     Call 3 is answered (the owner, 2026-11-18): no release with both paths.
   - **Stages LC and LD are staged as one round, not launched (2026-11-19, branch `docs/linux-lc-staging`):** fourteen groups in
     three waves ([`linux-round.md`](linux-round.md), "Stages LC and LD, staged as one round"), five calls for the owner before a
     launch; **wave A is on `main`** (PR #265, 2026-11-20; [`linux-round.md`](linux-round.md), "Wave A as run").
     Call 1 chose DXVK-native, so the second backend is no longer tier 2's gate. Found for the staging:
     nothing on Linux reads `bof3x.ini`, the seam starts no process, the movie's picture is a `Fatal` off Windows, LB8 did
     not run, and no Windows 64-bit state-hash reference is recorded. **A launcher for both systems** is estimated in
     [`launcher-portable.md`](launcher-portable.md) (IDEAS I69); its stage P0 is the round's group C7. **Its stages P1 to P6 are built
     (2026-11-20, merged as PR #267 the same day):
     the drawn launcher, Dear ImGui on SDL3 - the title page, Configure, every settings page, the Controls pages and the
     bind capture, the Sources and Mods pages, the Jukebox and the save editor, its sections 9 to 13 - and since P6, the
     cutover (section 14; the owner's call 3: "no need to keep both"), it is `bof3x-launcher` on Windows at both widths
     and on Linux, and the Win32 dialogs are gone.** It takes the Win32 launcher's command line and start as they were
     (`--game`, `BOF3_GAME_DIR`, `--config`, `--no-config`, `--host`, `--`, and `--set`/`--list`); the hosted build and
     a moved image go to `bof3x-launcher-dev.exe`, the developer launcher, Win32 and 32-bit with no window. A page is
     checked with no screen by `build/bof3x-launcher.exe --check --ini IN --save OUT --script "open settings; set wide=1;
     press Back; press Exit"`. **The owner's hand, 2026-11-20:** every toggle in place, the Jukebox heard, and the Sources
     page and the save editor opened on a game folder with no `BOF3.exe`. Next there: a real key and pad on the capture
     (Pause and NumLock after D427's fix); one install made through the Sources page, the pickers and the questions
     seen on a screen, the save editor used on a save; the release's zips and tarball started on clean machines and
     Windows Defender's verdict on the new executable (section 14, "Not run"). The checks with no window:
     `tools/launcher_host/save_editor_check.py` (97 checks; copies of saves only), `tools/key_host`, and `--check`
     scripts (`SDL_AUDIODRIVER=dummy`; a check's Jukebox is silent whatever it says). Two rules the gates taught: no
     widget call named as an engine accessor is (`At`), and a colour as red, green and blue, never one hexadecimal
     number. A refusal of the start shows a modal message box only when no script can wait for it: never under
     `--check`, `--no-config`, a self-test, or a redirected stdout and stderr (section 14).
   - **`BOF3.exe` out of the player's run: merged (PR #266, 2026-11-20):** [`exe-retire-round.md`](exe-retire-round.md) "As run", IDEAS I70, DIV-0241, DIV-0242,
     DIV-0212 amended, D432. A player's start reads no `BOF3.exe`; a PC folder with no image is set up in place first.
     **The proofs ran on 2026-11-20 at `main` `e9c1fb41`** (round doc 9a): the ten routes on `<main checkout>\bof3`, on
     an install with no `BOF3.exe` and with a wrong-bytes `BOF3.exe` beside the game, every one the same as before the
     round but for known noise pages; `music_heard.py` on both; the hosted suite, the exe host and the moved base.
     The owner checked the Sources page's window, the save editor's window and the Jukebox on a game folder with no
     `BOF3.exe` (2026-11-20: "both are working as expected"). **Owed:** the save editor's window on a disc-built install; the
     Sources page through a set-up in place; the Jukebox's and the save editor's drivers; the owner's play.
   - **The Linux round's wave C ran on 2026-11-22 (branch `linux/lcC`)** ([`linux-round.md`](linux-round.md), "D1 as run" to
     "Wave C as run"): a Linux CI job, the Linux release tarball built in `release.yml` (a Linux failure blocks the release),
     and the banner fault of disc-built installs fixed (D433 amended, `tools/fnptr_census.py`). A US-disc and a PSP-only
     install end the ten routes headless in the WSL. **Next:** read the first runs of the new jobs on GitHub (the CI job on the
     pull request, the release jobs on the merge's push to `main`) and fix what the runner shows; group D3, a person's look at
     the Linux picture on a GPU and a real desktop (frost's machine or a tester's), with the tarball; a 64-bit Windows run of a
     battle on a disc-built install (the banner fault's twin there, never looked for). The census's 20 register-narrow calls
     were fixed the same day at the owner's word (25 findings stay listed: places below 4 GB, the shadow fuzz tables, two
     variadic calls), and the MinGW DirectX headers' licence reading was checked at the source (`THIRD_PARTY.md` section 8).
     `fnptr_census.py --check` is in the Linux CI job (same counts with the runner's libclang 18 as with 21).
     **Open, the owner's:** `ffmpeg` in the WSL to make the PSP install's effects, voices and logo movie there.
   - **The Linux round's wave B ran on 2026-11-21 (merged as PR #270)**
     ([`linux-round.md`](linux-round.md), "Wave B as run"): the game is a Linux ELF that starts through the Linux launcher and
     ends the ten state-hash routes headless in the WSL on llvmpipe, each differing page explained; `music_heard.py`, a
     quicksave and its load, and a forced fault pass there. The gate's Windows half ran the same evening: the ten routes equal `_c0x32`,
     and each system refuses the other's quicksave cleanly (a quicksave is its build's; none crosses the systems, by
     design), so LC's gate is closed on what headless runs show. **Owed by a person:** a look at the Linux picture, on a GPU and a real
     desktop (frost's machine or a tester's). D433; DIV-0094 and DIV-0238 amended. As staged
     ([`linux-round.md`](linux-round.md), "Wave B, staged"): wave A is on `main` (PR #265). The owner's call of 2026-11-19: what can be done here is done here,
     frost takes it up when he has time. Built natively in the WSL, the link of `main` `e9c1fb41` is 7 names short
     (`main`, `__ImageBase`, the gap watch's two entries, `ExeIcon_Frame`, the render window's two functions); DXVK-native
     builds and links there. Four units: B1 alone (the link and the start-up to the ELF's self-test), then B2a (the
     picture and the movies), B2b (faults) and B2c (paths and saves) side by side, then B3, LC's gate. The owner answered
     all five calls on 2026-11-20 (in that section) and gave the word on 2026-11-21. The brief is `analysis/linux_lcB_brief.md` in the main checkout (not
     tracked). The second backend no longer gates tier 2 (call 1 of section 6 chose DXVK-native). Tier 1's rows 5, 7
     and 9 to 12 are still to run on frost's Linux machine (2c).
   - **The romhack's behaviours** ([`disc-patch-round.md`](disc-patch-round.md) 6a to 6d; PRs #232, #233, #239): ten built,
     eight proven with the game, **all ten played by the owner on 2026-11-12** under version 1.0 (`main` `db9619da` from
     `game\`, the mod on: "all mod fields and behaviors appear to be working as intended"; [`owner-review.md`](owner-review.md);
     D416, a row-above layer against some masters, parked). **Next:** the two's proof (6b and 6c list what each does;
     `DoubleHitSwords` and `SmokeSkill`'s encounter side have no automated cover, 6c); `LevelSkillCatchUp` and `TownWarp`
     (DIV-0224, DIV-0225, [`town-warp.md`](town-warp.md)) have only PR #239's smoke runs with the game (the exe host's
     self-test with the 1.4 mod, 10 of 10 behaviours on, and two recorded routes) - the self-tests, the ten routes with
     the behaviours off and the fuzz are owed on a quiet, hands-off machine (6c's method; a run with `TownWarp` on and no
     mod layer stops at the title by design, so a proof names the mod's layers or leaves `TownWarp` out). The mod's
     `mod.toml` must name all ten in `needs`. The owner's word is owed on the leave pose skipped for masters 3, 5 and 9
     ([`camp-masters.md`](camp-masters.md)), and on the mechanism's four choices (6a).
     `tools/launcher_host/dialog_test.py` finds its window by title: make it find its own process before it is run
     again - **done on 2026-11-15** (`capture_page.windows_of`, landed by the cleanup; no run of it recorded; "In flight").
     The reading and the function bundles are game-derived and stay in `D:\bof3x-runs\de1112`.
     **The hack's version 1.4 (PR #239, 2026-11-12; [`disc-patch-round.md`](disc-patch-round.md) 6d):** `TownWarp` and
     `AllyAnywhere` follow 1.4's rules (DIV-0225 and DIV-0217 amended), the builder keeps a number changed by a moved
     distance (D417), and the package needs 1.4's two hashes (`D:\bof3x-runs\de14\zip`). **Since PRs #241 and #242
     (2026-11-13; [`mods.md`](mods.md) 12) there is no package:** the player adds the author's `.xdelta` (or `.ppf`, or
     the author's `.7z` / `.zip`) by itself and `data/mods/known.toml` gives it its name, author and `needs`; a patch the
     list does not have is added unverified. Owed there: the owner's look at the Mods tab's new text, a play of a mod
     added that way, and both listed mods on together (which text wins where both change a description); D418 open. A
     new version of a hack = measure it, then a `[[patch]]` in the list. **1.4's rules are not played**: the owner's
     play above was 1.0. Owed: the owner's play of the warp's new learning and of Ally in one of the five areas; the ten
     routes with the behaviours off.
     **Under European English (PR #244, 2026-11-13; [`disc-patch-round.md`](disc-patch-round.md) 11):** a patch of the
     US disc also builds `mod-<id>-en-150` where the install holds `en-150` text (the European disc's or the PSP's)
     beside the US disc, and the launcher plays the mod under either English. Owed: the owner's play under `en-150`;
     `dialog_test.py` for the row's new words; the 64-bit build; the installs rebuilt after the merge of `main`. The US
     disc is still needed - a PSP-only install cannot build a US patch, and nothing short of the US track can change
     that (IDEAS I67 measured the alternative, nothing built).
   - **The save editor's newer parts:** the records and finds rows named from the install (PR #243, DIV-0211
     amended) - nobody has opened the window with the named rows, chest positions are not checked beside a chest in
     play, and on a disc-built install the chests and passages now come from its image (the exe-retire round's X4,
     not seen in the window); `tools/story_watch.py` beside the game
     logs each story change ([`story-flags.md`](story-flags.md)).
   - **The smaller merges of 2026-11-12:** the learn cheat (PR #234, DIV-0226) was seen right by the owner; owed is
     the eye on the Cheats sub-tab's Page 2 (the third group has no sentence under its box, "Minigames" moved up 2
     units). The save slot's EXP bar (PR #235, DIV-0227) was confirmed by the owner in their game; not run: the full
     `BOF3X_SHADOW='*'` suite and the state-hash routes on that PR, and its PlayStation twin is not settled.
   - **Issue #109, a randomizer:** nothing staged; the `table-edit` mod kind (DIV-0213) is the likely base.
   - **The image-layer round is measured whole** (PRs #224, #231; [`image-layer-round.md`](image-layer-round.md) 6a,
     2026-11-12); the owner saw the disc-patch mod's changed names and descriptions in play on 2026-11-12; a
     `table-edit` mod added by hand on the Mods tab is what is left. **Trap paid:** a state-hash chain run while build
     agents compiled gave five false differences; a proof run wants the machine quiet as well as hands-off.
   - **IDEAS I58's next step:** EMI patch mods. The save editor's entrance list and party table on a disc-built install
     came with the exe-retire round's X4 (the editor reads the cache's image; the window not opened on one).
   - **Merged on 2026-11-11:** the PSX media round (PR #228) and the Linux groundwork (PR #229); the owner says the
     state-hash runs ran for both. The jingles and the PSX logo movie, picture and sound, were heard and
     seen right by the owner on 2026-11-12 ([`owner-review.md`](owner-review.md)).
0. **The beta's reports.** `v0.1.0-beta.1` is published (2026-11-08, the tag at `44fd3204`;
   [`beta-readiness.md`](beta-readiness.md), the checklist; [`releases/v0.1.0-beta.1.md`](releases/v0.1.0-beta.1.md),
   the notes). PR #211 (the readiness docs) and PR #212 (Capcom's logo alone, DIV-0202 amended, `CapcomMovieOnly`)
   are merged. **When a player files a report:** the
   template `.github/ISSUE_TEMPLATE/bug-report.md` asks for the release's name (the launcher shows no version:
   the zip's name, or the exe's Properties > Details > Product version, stamped by `src/version.rc`), the Sources
   page's list and the language, the preset, what was done and seen, and the `CRASH n:` block from `bof3x.log`;
   it says in bold not to attach the `bof3x.crash-*.dmp` files (game data, [`crash-reporter.md`](crash-reporter.md)
   3; CLAUDE.md rule 1) - if one is attached, ask for its removal before reading on. A `CRASH` block is read
   with `tools/crash_report.py` (or `llvm-symbolizer` on a layout-identical build of the reported commit, as
   DIV-0197's reading did); a report on a disc-built install wants the install's shape rebuilt in a harness root
   (the i130 pattern, `D:\bof3x-runs\i130`). **Issue #190, the dragon gene window crash**, stays open by the
   owner's decision (not reproduced at several places, in long and short plays, bosses and ordinary fights; the
   harness attempt in `D:\bof3x-runs\i190`, window 21 as an enemy gauge): each new report of it adds its `CRASH`
   lines, install and language to the issue, and the first reproducible one reopens the reading. **Owed the
   owner after the cut** (owner-review; DIV-0203's German, DIV-0189's sort, the ending scenes, DIV-0208's heal and the
   learn cheat were seen right on 2026-11-12): D406's listen is done too - a quick-load in the middle of a voice brings
   the voice back with the song (the 32-bit build; [`known-defects.md`](known-defects.md) D406: the route's take at frame 900 is in
   the line's quiet tail, so a listen wants the take at 888);
   the owner-review sweep of what the two clears cover (section 4 item 7: the proposal sheet is
   [`owner-review-sweep-1108.md`](owner-review-sweep-1108.md), 40 strikes / 82 keeps / 29 questions; the owner
   answers its section 2 and says which strikes stand, then the file changes). Traps paid on the cut: a release note never claims more than STATUS; the
   `latest` pre-release is never GitHub's latest; test the upgrade with the draft's signed zip, not a local build
   (Defender); a quicksave is bound to the build that made it (the notes say so).

0a. **Folded from the merged items of 2026-10-30..11-07** (each in [`STATUS.md`](STATUS.md) with its PR; only
   what is still owed or worth keeping stays here):
   - **The ending scenes** (PR #209): approved by the owner in play (the night, the scatter and gather). The route
     `tools/recipes/myriaFightAndEnding.txt` saves over slot 0 near its end on purpose (the clear-save path):
     replay with `--slot0-hold`; past the staff roll it waits on the song's stream, so at `--speed 8` the roll and
     the *Fin* disc fall off the recorded frames. `kFinRadius` in `scena_sc15.cpp` is the one constant if the
     owner says "tighter" or "wider". Root `D:/bof3x-runs/end1107` (shots `shots_v4`, `shots_e2`, `shots_o`,
     `shots_p2`), removable.
   - **The FMV decoders** (DIV-0205, in PR #207): the picture seen by the owner on both widths (the 32-bit
     build on 2026-11-08, the beta's item 2). A 4:3 fit without a whole multiple is the untried `HALFTONE` path. Root
     `C:\Users\kerok\bof3x-runs\fmv1107` (game-derived), removable.
   - **The mountain passes** (DIV-0191, PR #175): nothing owed. Traps paid: a door reached from a plain cell acts
     on the last place a link armed, so arm in the step hook; the map's corners are the mesh, not the paint; check
     the object list before the cells. `tools/cell_peek.py` reads a running game's cells around the leader.
   - **The no-fail minigames** (DIV-0188, PRs #172 and #198; played with, 2026-11-07 night). **Next minigame**,
     when the owner records its start (`BOF3X_RECORD`): the antenna, the ram or the dock's parts menu (the crane and the legendary sailor's tides are left out, the owner's call of 2026-11-03, [`cheats.md`](cheats.md) 7).
     The pattern: read the judgement (a `watch` / `peek` replay finds the subsystem when the docs do not: the
     lighthouse was effect kind `0x45` in area 77, not the button round's area 135), guard it on
     `Cheats_MinigameNoFail()`, the module's inject `Fatal` when the function is not ours, a losing variant of the
     route seen to go on, the table in [`cheats.md`](cheats.md) 7. The well's start recording is still wanted for
     the harness, not for the release.
   - **The dock's legend** (DIV-0190, PR #174) and **the desert faerie entrance** (DIV-0204, PR #202): seen and
     approved by the owner; nothing owed. DIV-0204's trap: a map's spare palette rows feed the compass and the
     place plate - the ring's colours go at palette 14's tail, checked zero before each lay.

1. **The away day of 2026-10-27 is merged as PR #158** (with `away1027/twins` and `away1027/docs`; four Opus
   agents, [`STATUS.md`](STATUS.md) has a line each; the evidence in [`install-gap-labels.md`](install-gap-labels.md)
   9..9.2, [`exe-import-engine.md`](exe-import-engine.md) 7.11, [`stp-census.md`](stp-census.md) 6 and
   [`spell-sweep.md`](spell-sweep.md) 10 and 11; the reports `C:\Users\kerok\bof3x-runs\away1027\<agent>\REPORT.md`).
   After it: D42's dial as PR #159 (DIV-0184) and the boss sweep as PR #161 (item 3). **Trap kept:** a full
   `exe_twins.py` survey re-run brings a pass-2 drift of the maps made on 2026-10-08 that wants its own read
   before anyone regenerates `exe_maps/` in full (9.2). The tooling install's `en-US` overlay was rebuilt that
   evening; the `game\` folder's is 2026-10-25's and differs in `FIRST.DAT` alone. **Owed, no owner:** the census
   routes still not reached ([`stp-census.md`](stp-census.md) 6.5: the minigames other than fishing want the
   owner's recordings). **For the owner** ([`owner-review.md`](owner-review.md), the 2026-10-27 lines): the faerie
   operand under a Western layer on the PC install, area 9 on a PSP-built install, the fishing spots' crafted-save
   evidence, `kind_sheet.png`, the seven boss-only skills' routes (the stp pairs and D42's dial were seen the same
   evening). The worktrees under
   `away1027` are removable.

2. **The two rounds staged by PR #157**, both run:
   - **The ledger-fields round is done, stages A..D merged** (stages A..C on `ledger-fields/round`, off `main` `ac1682fe`, the
     PR #161 merge; LF0, four groups, an audit and a fix agent, one worktree each under
     `C:\Users\kerok\bof3x-runs\lf1027`, merged one at a time;
     [`ledger-fields-round.md`](ledger-fields-round.md), the "as run" sections of 2, 3 and 4; the reports
     `lf1027\<group>\REPORT.md`). Every entry carries the six fields `Switch:` / `Default:` / `Player:` / `Toward:` /
     `Languages:` / `State:`, `ledger_check.py` is strict, and the counts are in [`STATUS.md`](STATUS.md). The round
     merged as PR #162 (2026-10-28 morning). **Stage D done the same day on `ledger-fields/stage-d`** (section 5's
     four "as run" subsections; three Opus agents, worktrees under `C:\Users\kerok\bof3x-runs\lfd1028`, reports
     `lfd1028\d<n>\REPORT.md`; **merged as PR #164**, `main` `15518394`): `BOF3X_OFF` (ini `off=`) read by both hosts
     for code names only, with a known-but-inactive name logged and an unknown one a Fatal (`src/hook/code_names.h`,
     generated); `cheap` retired, the 67 entries `Player: yes`; `tools/ledger_registry.py` writes
     `src/launcher/ledger_registry.h` (CI gate) and `presets` is the Python reference; the launcher's `preset=`
     (`recommended` / `shipped` / `repaired` / `playstation`) applied at launch on top of the ini, a Preset sub-tab
     under Settings that lists what it changes, `BOF3X_PRESET` logged by the game; D395 fixed (`scale=` named is
     sent, empty follows the display; DIV-0036 amended). The proof: ten routes, the exe host under `BOF3X_OFF=<66
     names>` against the hosted build under `BOF3X_ORIGINAL=<the same>`, every page identical but the DirectSound
     page `0x7DE000`, shown to be run-to-run noise under the list (a repeat of one side differs from itself; the
     injection state is the same under both variables). **The owner's calls of 2026-10-28:** `Toward: none` is
     related to no release, so the PlayStation preset leaves it alone and turns off only `psp`-only entries (one
     today, DIV-0123). **New: D396**, the hosted fuzz's rows assume their switch on (DIV-0075's), so a fuzz run
     keeps every code name on. **Owed the owner's eye:** the Preset page (screenshots `lfd1028\d2\shots`) and at
     200 % scale; an ini written before this stage holds an auto-written `scale=2`, which now fixes k = 2 on a
     scaled desktop until the line is emptied (it matters only until `bof3x.window` exists). **Left:** the fixture
     TSVs under `tools/launcher_host/` are not checked in CI (Windows only); the `BOF3X_OFF=` log line is cut at
     about 1 KB; which sound name makes `0x7DE000` vary. Traps paid for: an empty `ini:opt=`
     means the key set to empty, not unset (DIV-0110..0113); a preset never turns an entry on (an `ini:` / `env:`
     switch holds only the off value), it lists a `Default: off` entry it would want as "also available"; a
     `Languages:` other than `any` is the language pick's, skipped by a preset when the chosen language is not
     listed. **For the owner:** the ten `Toward: none` entries that want a twin read (section 3's "as run").
     Both PRs are in, so the worktrees under `lf1027` and `lfd1028` are removable. Also on `main` since PR #162: the
     regenerated `analysis/data_census.tsv` (line numbers only).
   - **The relocatable-image round is done and merged** (built through stage D on `relocatable-image/round`, off `main`
     `15518394`, `main` merged through PR #169; [`relocatable-image-round.md`](relocatable-image-round.md)
     sections 2..5 "as run" and "Before the PR", the reports
     `C:\Users\kerok\bof3x-runs\ri1027\<group>\REPORT.md`, the proofs `c1\PROOF.md` and `c2\PROOF.md`; **merged as
     PR #168, 2026-10-29**). The image is movable and the stub page gone ([`STATUS.md`](STATUS.md)); nothing a player sees
     changed. The PR's day found what the stage D gate had skipped: the hosted `BOF3X_SHADOW='*'` suite, which
     faulted in `field_misc`'s fuzz on a static-initialisation order the move created (`draw_pool`'s pointers,
     fixed `41372e3c`, section 5 "Before the PR"). **Next**, for whoever picks the round's ends up (none needs the owner): the two sub-word reads not proven and the 729 not read (section 5, question 3);
     the exit trace's stack scan in `bof3x.exe`. **Done since:** the run-time base's cost on the attract's pace,
     measured the evening of 2026-10-29 (section 5 "Left": the cap at both bases, no effect); the fold's width,
     `BOF3SH5` to `.pool`'s end, merged as PR #170 the same evening and proven on the ten routes at both
     bases plus the lifted-mask pair ([`statehash-pool-fold.md`](statehash-pool-fold.md) 7).
     **Developer switch:** `BOF3X_IMAGEBASE=0xA00000` takes `bof3x-A00000.exe` through
     `bof3x-launcher-dev.exe`. **Traps paid for:** `Code(Code(x))` compiles; a word read from game memory is
     already a place (`CodePlace` passes it, `Img` must not be applied); `tools/reloc_bare.py --check` lists a new
     bare address - place it, or regenerate the list if it is a name. The PR is in, so the worktrees under `ri1027`
     are removable.

3. **The spell sweep** ([`spell-sweep.md`](spell-sweep.md); the tool PR #155, its fix wave PR #156, the enemy and
   item sides on the disc-only installs and the sweep by enemy kind on item 1's branch). What is left of it:
   - **Owed the owner's eye:** Super Combo's prompts under a Latin layer on the PC install (label group 24 now
     takes the disc's half spaces, narrower than the PC's own) and the French disc's own first text in play; the
     green popup over Ryu reading 543 where Raise Dead leaves 250, and Ammonia leaving status `0x2000` with HP 1
     (both installs the same, so ours either way; IDEAS I52's harness for the PlayStation side, when wanted);
     Ward's tilts by eye.
   - **The boss sweep** ([`boss-sweep.md`](boss-sweep.md), 2026-10-27/28, branch `boss-sweep/integration`): the
     `battle ID` op, crafted pre-fight saves ([`boss-fights.md`](boss-fights.md)) and `spell_sweep.py run --fight`:
     fifteen fights played to the death on PC, US-disc and PSP, six of the seven boss-only skills cast by their
     own boss; fight 35 (Gaist, Corona) reached by the owner's route `geist` on 2026-10-29 and Corona cast on the PC (its
     section 8; the US-disc / PSP runs of it not done); left: the owner's calls in its section 7.9.
   - **Issue #163, the Gaist's ash crash** (merged as PR #167, 2026-10-29; DIV-0186): D217's kind 0x6B overrun
     ([`known-defects.md`](known-defects.md) D217 has the measurements). The ash captures `Sprite_Objects` record 2;
     with the owner's `geist` save (crafted lineage) it is a Torch's freed record - 600 particles on PC and PSX
     (Mednafen) alike - while a let's play crumbles the Gaist. The room for every particle is built and merged
     (DIV-0186, PR #167). Still open: a natural save before the fight (the owner's or the reporter's), record 2
     read on the PC and on Mednafen (`gaist_sampler.py` in `C:\Users\kerok\bof3x-runs\g35abc\psx`).
   - **Not reached:** the stallion route's first fight (no pick within 300 frames); by-kind runs on a
     PSP install; a PSP-JP install; a disc-built install's D.Zombie-class play of the twelve rows the twin read
     placed (the Ward / Revive / Air Raid spells, area 121's band, scene 2's effects). The rows this item left
     unplaced are answered by item 14's round ([`exe-gap-round.md`](exe-gap-round.md) 4a, PL):
     `LinkedObjectD_Amounts` on PSP-EU and the PSPs' `Area121_BandHeights+0x1` placed, `WardMote_Tilts+0x8`
     accounted unread (the PlayStation's table is followed by zero padding too), the regional
     `EffectKind66_States` and `Rest3e_Windows` fields placed as the Western disc's own (DIV-0195).
   - **Settled:** Foretell's blank box (the game's design, [`magic_s15.md`](magic_s15.md) 1); Howling's stall
     (D391, the harness's); Nue Stomp (section 11, the Gooey's missing animation). The member and item sides keep
     the fixed Defend blocks - a member-side cast that statuses a member could desync them (not seen).
   The worktree `C:\Users\kerok\bof3x-runs\ss1026\wt_wave` is gone; the roots under `ss1026` are removable.

4. **Issue #149's Bone Dance and cart** (PR #151, DIV-0182; [`magic_c2.md`](magic_c2.md) 2,
   [`exe-immediate-places.md`](exe-immediate-places.md) 3). **Owed:** the owner's play of both. The owner's
   `zombieDragonAndCartReset` route predates the recorder's F-keys, so its two F9 presses went in by hand (`hold f9
   5`); the garrAbility side thread is settled (Garr's ability button does nothing by Capcom's own test; the cart's
   "Maybe Garr would be able to push it..." is its unconditional examine text). Root `C:\Users\kerok\bof3x-runs\i149`.

5. **The every-door sweep and the data diff** (PR #147; [`door-sweep.md`](door-sweep.md),
   [`data-diff.md`](data-diff.md)). **Any recipe regeneration needs a `data_diff.py run` with the seven discs**
   (data-diff.md 5) before CI passes. Run the sweep: `abc_run.py prepare --set us-disc`, then `door_sweep.py run
   --set us-disc` (a scratch `--installs` with `discs` at `D:/bof3x-runs/discs`), about 43 minutes an install at
   `--speed 4`. **Open:** (a) the owner's eye on area 135's marker when a save starts in zone 6 or 7 (DIV-0180
   places it at its zone-4 start); (b) the owner's saves for area 54 (the rocket route) and area 104 (key item
   0xA), and their reading of area 122; (c) a whole-sweep re-run with the taps (only six areas were); (d) other
   donors (a chapter 1 save) for the indirect links' other alternatives, and the `eu` set's installs (their confirm
   button is cross: `--confirm` and the preamble both); (e) a walking form, which wants each area's walkable cells.
   The roots `C:\Users\kerok\bof3x-runs\everydoor` and `door135`.

6. **Issue #142's scene** (PRs #145 and #148; DIV-0125 amended, DIV-0181 / D360). **Owed:** the owner's eye on
   the Dauna Mine exchange and on the other turns they remember (DIV-0181 is general: any sprite whose parts repeat
   across images), and a state-hash run (render-only; expected identical). `BOF3X_POSELOG=1` and
   `BOF3X_EFFECTLOG=1` are the instruments ([`input-script.md`](input-script.md)); the hosted all-original replay
   of `minecartToZombieDragon` crashes at frame 742, so that route has no original side. **Issue #143** (the mine
   cart): the route pushes twice on both installs; the reporter's screenshot shows Ryu at the cart, and
   `Field_LeaderEffectTest` pushes only for member kinds 3 and 6 - ask the reporter whether Garr was in front, or
   whether a battle, menu or save came between the pushes.

7. **A disc-built install's exits** (issues #130 / #134, PR #136, [`exe-import-engine.md`](exe-import-engine.md)
   7.8; #139, PR #144, 7.9; the descriptor holes closed by item 1's 7.11). **Next to track:** the same save - made
   at the camp diary, not an F12 save - loads into area 62 on the PC install and into camp area 90, then the world
   map, on the disc-built one, with every gap filled and with a JP-disc image, so not the exe image; the owner's
   thought (2026-10-24): the area-read logic of a load may differ between releases. Start from the scratch
   install's `fix2_run.log` against `game\bof3x.log` in the session scratchpad `i130`, then the save's area word
   and what reads it on each install. The `gap` rows no disc has at a neighbour's displacement
   (`Scena17_EndSteps`, `Equip*`, `Area121_BandHeights`) are answered by item 14's round (accepted unread, the
   layer, and placed on the PSPs).

8. **Issue #121's lift stall** (PR #135; [`issue-121-lift-stall.md`](issue-121-lift-stall.md); DIV-0158's pacing
   floor, D357; the console flash DIV-0178, D358) and #118 / #120 (PR #129). **Owed:** the owner's play with the
   floor (does instant text still feel instant?), a look at the flash, and the reporter's confirmation on the next
   build. Instruments under `C:\Users\kerok\bof3x-runs\i121y`. The local branches `tools/recorder-fkeys` (in
   `main` by patch, `d2089fde`) and `test/alpha4-fasttext` (a test build) are gone.

9. **The sound-layer round** (PR #122; [`sound-layer-round.md`](sound-layer-round.md) sections 4..6, DIV-0169..0175)
   and **fix wave 1023** (PR #117, DIV-0161..0168). **Signed off by the owner (2026-11-11): the listens are closed.** The two calls (D350, D344)
   stay in [`owner-review.md`](owner-review.md) until answered by name; D340 (`caughFish` never draws the panel's marker) is held
   with its measurement. The gate's runs and diffs: `C:\Users\kerok\bof3x-runs\sl1023\merge\`. The second twin-diff step's
   private notes: `D:/bof3x-runs/frost/records_audit/REPORT.md` and `region_census/REPORT.md` (**the PC already
   carries two US fixes**, so "the PC follows the JP" is not to be assumed per function).

10. **The wide-ring round is merged** (PR #104); the owner's play of each change
   ([`owner-review.md`](owner-review.md) 2026-10-21: the ring at a pulled-out camera and a quickload across widths;
   the READY! banner and the *Fin* wipe; the table faerie in `dolphinBoss`; areas 31, 90, 198 framed; Garr at the
   camps of areas 53 and 192). Every call is answered (round doc section 6); the end batch's measured gate is its
   section 9. Left open by design: D292's kind 0x8D first frames (accepted), area 19's camera-out (no save reaches
   it, [`wide-ring.md`](wide-ring.md) 8), the D300 rule's broadening (when a second example is seen). The round's
   runs: `C:\Users\kerok\bof3x-runs\r_ring\<group>`.

11. **The typed-data round is done through stage C** (PR #100; [`typed-data-stage-c.md`](typed-data-stage-c.md),
   each step as run in [`typed-data-round.md`](typed-data-round.md) 3). Next in that line is I44's stage 3, the
   relocatable image (staged, item 2), and IDEAS I49 (what `Battle_AutoTargetCheck`'s `+0xBA`
   test means, after `kEnemyHp` became `kEnemyIntel`). **The method that held** (stage C's section 1):
   `tools/codegen_same.py` against a baseline build of the base commit after every batch, `0 differ`; after every
   typing pass a read-only family audit by other agents, because the gate cannot see a pointer typed as the wrong
   struct; build before calling anything done. A new typing pass builds its own baseline worktree (the old ones were
   removed 2026-10-21). Stage C's scratch: `C:\Users\kerok\bof3x-runs\c_typed` (the coordinator's log `RESUME.md`,
   the briefs, the audit reports `audit\`); stages A and B's scratch is deleted.

12. **The PlayStation verdict pass and the battle twin-diff** (2026-10-23, PRs #115 and #116; the remainder PR #123):
   `tools/region_twin_map.py` maps the US disc's function starts onto the JP overlays by masked instruction words
   (4,131 of 4,397 exact) and onto the PC through our `(PSX 0x...)` citations and the propagated pairs;
   `tools/twin_bundles.py` puts a takeover beside its twin for reading. With it: every ledger line that said
   Unknown or Not read is answered (seven the port's, three Capcom's), the 21 known-defects left for the owner
   carry a **PlayStation** paragraph (D102 / D103's reach, D187's count, D221's tag and one D238 item the
   port's), and 377 battle takeovers read beside their twins gave D335..D339 (the scaled damage's width, two
   unsigned coordinate reads, the effect preload's missing voice cut, a dword read, four wrong propagated pairs)
   and the owner's three calls ([`owner-review.md`](owner-review.md) 2026-10-23). The dragon AP drain's halving
   is confirmed on the PlayStation. **Later the same day** the read ran over the remaining targets (game/00,
   start, shop, area030, the scenario and area overlays, the boot exe: 955 bundles, fifteen agent-reads) and
   gave D340..D347 (a fishing-panel offset, two `+0x70` writes, an object-kind pointer, the inn night's lost
   pause and resume, a skipped save message, three empty positional-sound hooks, `Music_Play(0xFF)`, the
   ten-frame fade where the PSX cuts), D34's remove side, D339's longer list, DIV-0030 / 0027 / 0057 / 0092's
   PlayStation lines answered or corrected (`0x8015DDF4` is `SsSepStop`, not a restart), two citations and
   `region_twin_map.py` fixed (any `PSX 0x...` on a marker's line; a pair matches its own overlay only). Both next
   steps (the typed-record offsets and the 128 US-vs-JP functions) ran 2026-10-23 evening (fix wave 1023, item 9). **The remainder** (2026-10-23
   night, `audit/twins-remainder`): the "193" was 752 under the old reader - `region_twin_map.py` now reads every citation form and 497 markers
   were added (19 withheld with reasons, [`twin-pairs-check.md`](twin-pairs-check.md)); `psx_pair.py check` flags
   propagated pairs the `us_jp.tsv` map contradicts and retired 38 (3,292 left; D339 amended: two of its four were
   right, read against the wrong overlay) - **a fresh `propagate` brings them back: run `check --retire` after it**;
   the records audit's N1 / N2 / N4 / N5 typing pass (`height_whole` s16, the enemy drops, `skill_class`,
   `PartyMember`'s armour / hp scale / crit chance / four ability lists) with `codegen_same.py` 0 differ against
   `main`'s build, audited read-only by a second agent and its five findings fixed. The main checkout's
   `analysis/pairs_propagated.json` is the retired set. `docs/effect_1e.md` and `install-gap-pairs.md` still cite
   `0x801DA068` (the function before the twin). Maps and bundles: `D:/bof3x-runs/frost/` (`map`, `pilot`, `verdicts`); the private notes in `docs/gitIgnored/`.

13. **The owner's checks** (each in [`owner-review.md`](owner-review.md), newest first):
   - **2026-11-14** (owner-review's section of that date): the New Game round's play (item 18). The smooth motion
     row (owner-review "Decided and built, not yet seen live") and the merges of 2026-11-12..14 that owe a play but
     have no owner-review section yet: the solo-character mode, the romhack's 1.4 rules, a patch added by itself,
     the mod under `en-150` (item 00).
   - **2026-11-12** (owner-review's section of that date): struck at the owner's word - the ten romhack behaviours
     under 1.0, the learn cheat, DIV-0208's heal, the mod's names and descriptions, the PSX logo movie and jingles,
     DIV-0203's German, DIV-0189's sort, the ending scenes, D406's listen. Still open from that play: a `table-edit`
     mod added by hand, the Cheats tab's Page 2.
   - **2026-11-11** (owner-review's section of that date): the sound-layer round signed off; the save editor used as a
     converter, an edited save played, a PC-made card read in Mednafen. Still open there: D350 and D344.
   - **2026-11-07** (owner-review's two sections of that date): the ending scenes approved in play; the 64-bit
     build heard right, D406's listen after its fix owed; DIV-0203's German on a rebuilt `de-DE` layer.
   - **2026-10-28..31** (owner-review's section of that name): the exe-gap round's listens and DIV-0195's boxes
     (item 14); the Preset page opened and toggled, the other three presets not played (item 2); the item sort in
     play (item 0, DIV-0189). Struck 2026-11-07 night: the enemy-information cheat (DIV-0187) and the no-fail
     cheats (DIV-0188), both played with and working well.
   - **The away day of 2026-10-27** (item 1): the faerie operand's call, area 9 on a PSP-built install, the
     fishing spots, the kind sheet, the seven boss-only skills' routes (the stp pairs seen, owner-review).
   - **The spell sweep's looks** (item 3), **the sound-layer listens** (item 9), **issues #121, #142, #149** (items
     8, 6, 4).
   - **The reading-row round** (item 19): play of the furigana row, F4, a second language and the Mods tab's
     install; nothing to decide unless the gap reads wrong in play.
   - **The wide-ring round** (item 10): play of the five changes; nothing to decide.
   - **Quicksaves** (DIV-0145..0147): not played yet; whether F6 / F7 get an on-screen line (logged only today, as
     F12's is, DIV-0032); IDEAS I47 (one translation's quicksave loaded under another) when they want it.
   - **From the button round (PR #85):** record the minigame starts with `BOF3X_RECORD`
     ([`button-routes.md`](button-routes.md) 5; **the rope pull is recorded, `ropeMiniGame.txt`, 2026-10-30** - six sites
     left) and look at the contact sheets; `Scena19_Run0`'s R1. **The root
     `C:\Users\kerok\b_rc` that held the placed saves and the sheets was deleted 2026-10-21**: before the owner's
     check, re-prepare a root under `C:\Users\kerok\bof3x-runs\` and regenerate them (`button-routes.md`'s commands,
     `abc_run.py prepare --set sigma`, `sigma_saves.py`, `sigma_sheets.py`, with the new root). **From PR #81:** the stale-install prompt in a real start, the PSP-only title in play, D310.
   - The ultrawide round's and the away day's looks, listens and calls (owner-review's 2026-10-14 and 2026-10-13
     sections); Peco's EXP table (item 22).

14. **The exe-gap round is merged as PR #176** (2026-10-31; [`exe-gap-round.md`](exe-gap-round.md) 4a
   "as run", 7 the owner's calls; the end batch's record with it). Five groups merged the same day: AC (`recipes/exe-gaps-accepted.tsv`, 221 rows, the CI check),
   AU (DIV-0192 the loss tune on disc-only installs, DIV-0193 `SaveSlotBlank`, DIV-0194 the European disc's own
   banks; D320 and D257 fixed), PL (three families placed, DIV-0195 the Western disc's regional fields - the
   owner's word: "using the PSX bytes for a psx-only build instead of saving hardcoded values is fine" - and the
   Identify words engine-own), JA (the `ja-JP` layer's kinds 7..15 from the Japan disc, nine amendments, D280
   closed), ST (the accepted answers travel in the image's `data.toml`; a disc-built image with an unanswered
   gap, or built by an older release, is refused at start by default; DIV-0101 amended). Gap rows a build
   40 / 41 / 44 / 44 / 18 / 18 / 16 (US, EU-en, FR, DE, JP, PSP-JP, PSP-EU), every one accounted, 9 pending (the
   FR / DE music-player labels, the owner's open question). **Every existing disc-built install is rebuilt**
   (the launcher's stale prompt names the `exe` step). **Owed the owner:** a listen to the loss tune and the PAL
   banks on a European disc-only install; the eye on DIV-0195's regional boxes on a Western PSX-only install, and on the empty save slot. JA's four sheets were seen and approved by the owner the same afternoon, and the Config labels got the owner's
   rule as DIV-0196 (`ConfigLabelJapanese`: left-aligned at the row box under a Japanese layer).
   **The end batch ran unattended after the merge and passed whole** (section 9a: 77 route runs on the seven
   rebuilt installs under the default, the read watch at 0 of 60 ranges read, the PC install's state hash with no
   game-page difference against the pool-fold proof's runs; `end\REPORT.md`). **Owed the owner, new:** the word on a
   fresh `cn_<route>_orig4` re-record with the current saves (the references carry the standing SunderLoop and
   slot-6 signature).

14a. **The 64-bit build round: stages A..D done, stage D merged as PR #207 (2026-11-07)**
   ([`x64-build-round.md`](x64-build-round.md); the owner's four calls of 2026-11-01 in its
   section 7: the narrow image, x86-64 Windows alone, a developer build and a second release artefact, SDL3).
   Stages A and B merged as PR #183, stage C as PR #187 (2026-11-02): `cmake --preset x86_64 && cmake --build
   build-x86_64` links a 64-bit `bof3x.exe`, `bof3x.dll` and launcher that play every route; stage C's proof is
   section 5 (root `C:\Users\kerok\bof3x-runs\x641101\proof`), its one defect `Music_Pump`'s handle array,
   fixed in #183. **Stage D is section 6 "as run"** (root `C:\Users\kerok\bof3x-runs\x641107`; worktrees
   `wt_ci`, `wt_music` and the branches `x64/d-ci`, `x64/d-music` merged into it, removable):
   - **The audit is a command now:** `tools/width_census.py --list width_if|low32|handle_array|ptr_overlay`
     (`analysis/width_census.tsv`, `--check` in CI). On the tip: 16 width `#if` blocks in 10 game files, 15 asm
     pairs by [`x64-asm-policy.md`](x64-asm-policy.md) 8 and `Music_Pump`'s logic fork; no `Low32()` narrows an
     address the design places above 4 GB (the classes outside the design read one by one, section 6); the
     handle-array class has three rows, the pointer-overlay class none over the image. No DIV entry.
   - **The runs:** the moved base through the mixed copy (the 64-bit launcher has no developer launcher to
     forward `BOF3X_IMAGEBASE` to), combat identical on every tick with `BOF3X_STATEHASH_FOLD`; the stackwatch
     on `field_menu` and `menu_screens` agrees with the other eight (slice 0 `0x5508` of `0x8000`); the WAV pair
     of `shop` under DIV-0201 and `BOF3X_OFF=SoundSdl`: **the song lies 546 ms later in the SDL3 dump**, the
     effects in place; the owner's ear hears nothing late (2026-11-07), so the figure is the dump's model.
   - **The ear beside the hash:** `tools/music_heard.py <copy>/bof3x.log` after a route run with `--env
     BOF3X_MUSIC_LOG=1` ("How to run things"); `Sound_Tick` logs a `ring` line every 60 frames under the
     switch. Fails on the defect's shape (a track playing with no advance of the heard sample); the ten routes
     on the 64-bit exe host pass it, `shop` on the 32-bit one too, and stage C's pre-fix `shop` log fails it.
   - **CI and release:** the `x86_64` job of `build.yml` is a gate with the import check; `release.yml` builds
     both widths, signs six binaries in one jsign call and attaches `bof3x-<tag>-win-x64.zip` beside the 32-bit
     zip, which stays the player's default ([`releases/README.md`](releases/README.md)). The six-file jsign
     call has run: the `latest` builds of PR #208's and PR #209's merges passed (`gh run list
     --workflow=release.yml`, 2026-11-08; PR #207's own run was cancelled by the next push); the beta's draft is
     its first `v*` run.
   **The owner's listens, 2026-11-07, on the 64-bit build:** the inn's night, the combat loop and the voices all
   sound right (the first play of the 64-bit build), so the 546 ms figure is the dump's model, not the ear's; one observation became D406 (a quick-load during a battle
   voice played the voice before the song returned: the rebuild's order, measured at 10 ms on both widths and fixed by DIV-0145's amendment the same day; the owner's listen owed). **Seen on
   that play: the Capcom movie has no picture on the 64-bit build - D407, Windows ships no 64-bit Cinepak
   decompressor (`iccvid.dll` is in `SysWOW64` alone), so stage C's "plays to its end" proved the pump, not
   the picture; the fix is IDEAS I7 (a decoder of ours), built the same day as DIV-0205 and merged in this
   PR (item 0a); the owner saw the Capcom movie through it on the 64-bit build the same evening.** Still owed (owner-review):
   the Sources page looks right (its
   list read from an earlier build's config; an import from the 64-bit launcher is unexercised). **Traps paid:** a quit-ended recipe copy must lose the recipe's own `end` line or the quit never runs;
   a moved run's hash wants the `0x400000` side recorded with `BOF3X_STATEHASH_FOLD=<base>`; the hosted
   `BOF3X_SHADOW='*'` suite takes about forty minutes - count its log's lines a minute apart before calling it
   hung (one run was killed half-way on a stale tail and had to be run again).
   **After this round:** IDEAS I53 (the wide image, one struct at a time, gated by the hash) and I5's
   translation-unit layout, at the owner's word; the first non-x86 target is a round of its own (section 9).

14b. **The source-layout round is merged: stages A, B0 and B as PRs #207 and #214, stage C, the cleanup round (I60) and stage D's proof as PR #217 (2026-11-10)**
   (off `main` `1a817eba`, 2026-11-09; root `C:\Users\kerok\bof3x-runs\slc1109`: worktree `wt`, scripts and logs
   `scratch`, the launcher copy `c_L`, the baseline `base3`, the agents' worktrees `k1`..`k4` and reports
   `reports`; [`source-layout-round.md`](source-layout-round.md) section 5, "Stage C as run" and "The cleanup
   round, I60, as run", the owner's calls in 7c; [`source-layout.md`](source-layout.md) is the tree's reader,
   generated by `tools/source_layout_doc.py`). **Stage C:** `tools/retire_shells.py` moved the 253 fuzz files and
   158 files of ours whole into their folders and retired 177 pure shells. **I60, the same evening, before
   stage D at the owner's word:** `-fno-auto-import` (the gate's baseline is now `slc1109\base3`, `main`
   `7f215457` plus the flag; no `refptr` class left); 41 more seams to their group's lowest function's file;
   four agents (K1..K4, 70 files) put each switch and its arming beside its reader, the arming in the unit
   file's `_Inject()` or a new `<Home>From<Group>_Inject()` on the line after the group's; 39 files left as
   pure shells retired, 119 files of ours stay. Both gates **0 differ** against base3 (1,881 exception rows);
   the hosted shadow suite, the exe host and the moved image exit 0, the 963 self-test lines the same as stage
   B's (`scratch\i60_st`); the censuses regenerated, no count higher; every CI check passes locally.
   **A regression of stage B's, on `main` from PR #214 until PR #217 merged:** stage B left `IsEnabled` checks running before the bind they test -
   the reading row is never armed (silent), and `BOF3X_TEXT_SPEED=1`, `BOF3X_UNLEARNED_BLUE=1`,
   `BOF3X_ENEMY_INFO=1`, `BOF3X_NO_FAIL=1` each stop the game at start. Repaired on this branch, and
   `InjectReport` now stops the game for any `IsEnabled` asked before its `Inject`.
   **Stage D ran 2026-11-09 22:50 .. 01:13** (round doc 6, "Stage D as run"; `slc1109\d\proof_d.sh`, output
   `d\proof_d.out`, hashes `d\sh`): ten routes, five runs each (the branch's build, `main` `7f215457`'s own
   build, folded, moved to `0xA00000`, x86_64), all 50 `rc 0`. Branch against `main`'s build: identical on five
   routes, the rest only on pages that differ between two runs of one build (`0x6C3000`'s heap pointers on
   caughFish / masterAndManillo / worldMapAndAreaTransition, the sound page `0x7DE000` on combat, whelpBoss's
   VRAM window on `main`'s run); dragonTransform's moved run differed once on 28 pages and was identical on
   the second pair. **Merged as PR #217.** Owed: the owner's
   eye on the reading row, which no route covers. **The `orig4` pairs are stale against `main`** (answered 2026-11-18 by the `orig5` pairs, item 15; both builds
   fail them alike): record them again at the merged tip before they gate anything. **Left of I60:** the self-tests written in a
   file of ours (to fuzz files, with I61), five files whose arming runs before their self-test, the six
   `<group>_ours.cpp` names, the mover's reconciliation (the tool on `main` is B3's; B5's `df5c19ce`,
   `cff3a6a0`, `984b1478` and B2's `35518a3e`, `2e28ee7d`, `25f8d0eb` were lost at the merges and none applies
   as a patch), I48's comments (stage E). **Commands:** the gate is `scratch\gate.sh TAG` (both widths against
   base3), the build `scratch\build.sh TAG`, the self-tests `scratch\st.sh`. **Traps paid in I60:** a check
   that asks `IsEnabled` belongs after the bind it tests, in the file that binds it; an agent's zero-context
   `git apply --cached` lands hunks lines off (gate per commit, or squash the branch); after each merge prune
   the exception rows the gate calls unused, since one group's variable can undo another's row; a loop that
   deletes stale objects must name the target's object directory or it deletes every target's.
   **Traps paid in stage C:** a build directory
   that saw files in their old place keeps their objects and the gate reads them too - delete the objects
   whose source is gone before gating; a whole-file move changes `__FILE__` and a deleted include line changes
   `__LINE__`, both code on x86_64 (`--moved-map` for the first, two comment lines in `scenario_harness.cpp`
   for the second, until stage E); a here-document passed to `python -` loses a level of backslashes on this
   machine's tool path - write a script with a regex or an escape to a file; the census files key by path, so
   substitute the moved paths first (a commit of its own) and regenerate after, and `typed_left.py` runs once
   on the committed list. **Traps carried from stage B:** the git stash list is shared by every worktree of a
   repo (no stash); `git commit --amend` loses the trailer; shadow suites of several builds on one game
   folder collide (run alone, wait for the log); a merge of two groups that moved out of one source is
   resolved by "what both sides kept", then parsed and scanned for statements at brace depth 0; an exception
   table or a static local follows its function. **The main-side finding is answered (2026-11-18):** the shop
   route's signature that moved between b7bd1d29 and 7f215457 (`0x66C000` / `0x7E1000` / `0x7C9000` at ticks
   2714..2757, a mode transition one frame apart after the `r2` confirm at recipe frame 2579) is DIV-0201's - a
   hosted run with `SoundSdl` off has none of those pages ([`state-hash.md`](state-hash.md) 6, the `orig5`
   line). Removable now that PR #217 is
   in `main`: every worktree under `slb1108`, `slb1109`, `sl1107` and `slc1109`, and the launcher copies beside them
   (2026-11-15, `git worktree list`: `slc1109\k1` on `source-layout/k1`, squash-merged as `e17b74e5`, and
   `slc1109\base3`, which stage D has outlived but which the I60 remainder's gate above still names as its
   baseline).
15. **The state hash's route pairs are `cn_<route>_orig5` / `_orig5b`** (2026-11-16 and 2026-11-18, a build of
   `main` `df083903`, [`state-hash.md`](state-hash.md) 6, which has each route's signature and the switches that
   remove it; ours before a change is `cn_<route>_m1116`, for `statehash.py diff`). They stage the owner's save
   list: a change of the saves in `bof3\` makes them stale. Record or check only on a quiet machine -
   `D:\bof3x-runs\orig1116\chain3.py` waits for one and sets aside a run made beside a compiler. The `orig4`
   pairs (2026-10-23 at `main` `b13eb30a`) were stale from 2026-11-11; the `orig3` pairs of 2026-10-20 went
   stale at the reading-row round's tip (D330). Open from the `orig3` reading: which of the button round's glyph changes moves `masterAndManillo`'s pages
   (not DIV-0138 or DIV-0140 alone), and `Sound_Banks`' heap pointers on whelpBoss (a skip-list candidate). Scripts
   of that reading: `C:\Users\kerok\bof3x-runs\away1020`.

16. **Open technical items, no owner needed:**
   - **The ultrawide round's own** ([`ultrawide-round.md`](ultrawide-round.md) 5b and the group docs): the six
     `# save` headers D298 names; the band census's two follow-ups (D299) and a `+0x83` column naming a census row's
     script; a log line for case zero's north steps; a `gameover` hash at 1 and 2 against narrow for D285; the four
     CPU readers of the grab (D297); `inject_all.cpp`'s comments at `MenuDrawHelpers_Inject`, `Rest2G_Inject`,
     `Rest2H_Inject` and `Rest2F_Inject` ([`ultrawide-slides.md`](ultrawide-slides.md) 9).
   - **The all-calls tracer stalls** a hosted run before any recipe frame (D276,
     [`hidden-start-scan.md`](hidden-start-scan.md) 8): bisect the DLL.
   - **The JP world map's camera** (D281, [`abc-sweep-1013-jp.md`](abc-sweep-1013-jp.md) 3.3).
   - **Groups 17 and 18 from PSP-EU and ja-JP** ([`labels-1013.md`](labels-1013.md) 7): not built.
   - **The `_pre1013` entry lists** in `analysis/`: remove once nothing reads them.
   - D270's look owed; D284 fixed 2026-11-25 (DIV-0041's amendment), D285 not traced; D287 (the launcher's clipped lines); DIV-0064's 2026-10-18 amendment confirmed by the owner 2026-10-31
     the owner's confirmation.

17. **The follow-up round: disc-only and PSP polish** is folded into item 14's round (group AU: D320; PL: the
   PSP-EU image's remainder, [`exe-image-twins-1013.md`](exe-image-twins-1013.md) 6, where a reader is found).
   D257 (the PAL banks) was answered and fixed there (DIV-0194). Left to the owner: D256's framing, a look at a
   PSP-EU title capture ([`owner-review.md`](owner-review.md), the PSP-only round's "Still open").

18. **The New Game round is merged as PR #247** (2026-11-15, `main` `ce75c996`; staged by PR #237 on 2026-11-12;
   [`new-game-round.md`](new-game-round.md) 4d, 4e, 4f, 4g; IDEAS I34; DIV-0231..0236, DIV-0016, DIV-0020 and
   DIV-0075 amended, D18 and D421 fixed, D422 open, D423 and D424 fixed). **The proof ran before the PR** (4g,
   2026-11-14, tip `63b44ba1`, quiet machine): the ten state-hash routes with the round's switches off identical to
   `main` as merged, and the new routes (`newGameName`, `newGameOriginal`, `newGameBlankName`, `newGameQuit`)
   deterministic, their pairs in `D:\bof3x-runs\ng1114\pf\root\sh`. `tools/input_run.py` turns the two New Game
   switches off for every route unless the recipe has `# screens new-game`. **The PR's two open calls:** the tier of
   DIV-0231 and DIV-0232 (answered by the owner on 2026-11-15: Intent) and D422 (to be fixed) - both this session's
   work in flight (item 00). **Owed:** the owner's play ([`owner-review.md`](owner-review.md), section "2026-11-14, the
   New Game round"); and, not run by anyone (the PR's list): the 64-bit build in play, smooth motion on under the
   state hash, a PSP-only install laid out by the launcher, a `psp-eu` layer rebuilt with the `START` word, the
   renamer by a player's route and its slot path with save and reload on the final tree, the new routes in fr-FR,
   de-DE and en-150 under the state hash, a name through `save_convert.py`, `dialog_test.py`. No Mednafen reference
   capture of the PlayStation's screen was taken (3a M10). The research is
   [`name-entry-restoration.md`](name-entry-restoration.md). The empty save slot the round was first to carry is done by
   item 14's round (DIV-0193 `SaveSlotBlank`). The round's worktrees under `D:\bof3x-runs\ng1114` and
   `C:\Users\kerok\bof3x-runs\ng1112` hold branches with nothing outside `main` ("In flight").

19. **The reading-row round is merged** (PR #106; [`reading-row-round.md`](reading-row-round.md), status and "as
   built" at its top; issue #97; IDEAS I21 and I50). The dialogue box draws an optional reading row over each text
   row from kind-18 side chunks - furigana from the player's `ja-JP` layer (DIV-0155, the readings shipped as the
   first mod zip, DIV-0157) or any other held language (DIV-0156, every ordered pair built by `setup`); two row
   pairs a page at pen y 2, 9, 21, 28; F4 hides the readings (`ruby_key=` / `BOF3X_RUBY_KEY`, `none` frees it);
   chosen in the launcher's *Row above the text*. **The afternoon's three changes, all merged:** under a layer a
   timed box stops for a confirm press and the offset-pen / effect pages are composed, so the new game's opening
   shows the second script (group OS; DIV-0155 / DIV-0156 amended; sheets
   `C:\Users\kerok\bof3x-runs\rr_os\sheets\`); the dropdown is hidden unless the Mods page's *Extras*
   sub-button's toggle (`ruby_ui=`, on by itself when a reading-row mod is added) shows it, and Settings closes the
   gap (group LX); `setup` carries an install's saves across a re-run (D331 fixed - before it a re-run removed them
   with the previous game folder); and the second mode re-flows pages, never rows (group NR: every authored row
   kept, a third text row to a new page, a write-time check that no composed row is wider than its authored one,
   D332 fixed; about 3,700 more pages on a Japanese main, the owner's trade). Findings D326..D332. What is next:
   - **The owner's call:** the next-page arrow at a timed stop (today it is the plain end-of-message wait, no
     arrow; drawing one is a renderer change and a DIV amendment, OS's hand-back) and D332 (English over
     Japanese: the opening's speaker names are glyphs, not an insert, so the re-break runs a name into its speech
     and one row reaches the frame).
   - **The owner's play** of the sheets' scenes ([`owner-review.md`](owner-review.md) 2026-10-22, "to play"): the
     dolphin fight with furigana, F4, English over Japanese, the Mods tab's install of the zip. Sheets in
     `C:\Users\kerok\bof3x-runs\rr_rr\shots\sheets\`.
   - **The gap**, only if the owner reads it otherwise in play: built as 1.5 units of clear space over and under a
     reading (the nearest even spacing to "2 and 2" on the unit grid; 2.5 / 2.5 at pitch 21 is the other even
     choice), one table, `msgbox.cpp` `kRowTable` ([`reading-row.md`](reading-row.md) 3.3, RR's hand-back 4).
   - **The readings follow-on group** (decided 2026-10-22, owner-review). **The agent pass ran 2026-10-22**
     ([`readings-audit.md`](readings-audit.md), `tools/ruby_audit.py`): 6,014 distinct messages read blind by 21
     agents, 21,207 words diffed against the builder's, 92.3 % agree; 279 disagreement lines judged, 178 candidate
     rules in `C:\Users\kerok\bof3x-runs\rr_audit\candidate_readings.toml` with the sheet `proposals.md` beside
     it, each rule's reach measured. **The owner's read of the sheet is what is next**: the plain rules of its 3.1
     go in as written, the OVERREACH bin wants narrowing (来る, 長, 実, 者, 戦, 方), the 13 owner calls a decision
     (賢樹, 外海, 海人 ...). Found on the way: a sidecar rule keyed on a compound Sudachi splits (大武会 as 大武 +
     会, おおたけ for だいぶかい; 34 such rules) matches no token - **a multi-token rule in the builder** is the
     follow-on, or `--dict full` measured against the 34 first. Still to do from the group: `data/furigana/lexicon.toml`
     from the owner's machine so a player's build needs no SudachiPy, and `--compare` with fugashi + UniDic (not
     installed here). Derived files in the harness root only (D328).
   - **The release gate:** SudachiPy and its dictionary are not bundled (`tools/make_release.py` `NOT_BUNDLED`), so
     a player's `setup` with the furigana mod installed stops loudly until the lexicon lands or the owner decides to
     bundle (about 70 MB). Do not release the mod zip as playable before one of the two.
   - **The state-hash pairs** (D330): re-recorded 2026-10-23 as `orig4` (item 15); the round's own gate was
     ours against the base tip's runs (`C:\Users\kerok\bof3x-runs\rr_rr\statehash\`).
   - Not reached: AREA014's scarecrow and AREA150's prompt (no route or save), the faerie village's tutorials (no
     recipe), Japanese over English on a capture; a page whose text rows are all empty draws no readings (none
     seen; a rule is the contract's call, RR's hand-back 6). Hand-backs:
     `C:\Users\kerok\bof3x-runs\r_ruby\{fb,ml,pr,rr,sb,sl,os,lx,nr}\HANDBACK.md`.

20. **Work that needs no owner** (each doc's own list is the authority):
   [`exe-import-engine.md`](exe-import-engine.md) 5's remainder; [`cache-read.md`](cache-read.md) 10; the music's
   long-fade row ([`music-open-ends.md`](music-open-ends.md) 4) and `SsUtKeyOnV`; the loop rows `084`, `109`, `130`
   ([`wav-dump.md`](wav-dump.md) 5); the exe's remaining Chinese
   ([`exe-chinese-remaining.md`](exe-chinese-remaining.md) 3 and 7).

21. **Small, left over:** [`round-14-cleanup.md`](round-14-cleanup.md) 4's last paragraph; the 61 run-time raw calls
   ([`round-13-cleanup.md`](round-13-cleanup.md) 1.3); E2E's 19 unreachable names
   ([`round-13-review.md`](round-13-review.md) 3); the PSP's eleven map-band changes; Capcom's type-1 routine;
   DIV-0041's terrain margin at the bridge's edge cells; `Sprite_FlashClut`'s row mask; seven older hosts in
   `entries_logic.txt`; `importer.py verify`'s `opt/area4-walls` note on a US-only cache; `dragonMenu`'s frame 720.

22. **Revisit: the PSP's Peco level table is a repair, not a rebalance** (read 2026-10-16; owner's call). DIV-0104 /
   DIV-0111 and their docs call roster index 6's 249 differing `Char_ExpTable` bytes a PSP balance change; decoded
   row by row they are **one row inserted** (the PSP adds a level-36 row; the PSX's last row is all zero), Capcom's
   defect by the PSX-twin rule, which the PSP fixed. **To do:** (a) the owner decides whether it becomes a
   Sensible-tier repair on every install; (b) reword those entries; (c) name the six gain stats; (d) see Peco 97 -> 99
   in play. A second gap (41 -> 42 on the PSP) and Peco's empty level-1 ability are in the same reading (session
   9c821506's scratchpad).

23. **After the first signed release** (`v0.1.0-alpha.3`): submit the binaries' hashes as false positives to
   Microsoft and Avira; pin jsign's jar by hash ([`releases/README.md`](releases/README.md) "Signing").

**Older open items** (one line each; the pointer holds the detail):

- **The owner's older checks** (move to `owner-review.md`): DIV-0063 in game; the compass needle (DIV-0044) and the
  sky's bands (DIV-0041); the wide game over in a fight, the trees at the field's edges, a held pad input across a
  video's start (DIV-0066); the Config screen under an overlay; French, German and Japanese in game; DIV-0064's
  labels; [`USER_CHECKS.md`](USER_CHECKS.md)'s list.
- **The layering (DIV-0071):** on by default; a launcher key not built
  ([`sprite-draw-order.md`](sprite-draw-order.md) 19).
- **The fix wave's questions** ([`yes-no-prompts.md`](yes-no-prompts.md) 6); D198 is Capcom's renderer, not fixed.
- **Round eleven's open set-ups** ([`round-11-cleanup.md`](round-11-cleanup.md)); [`round-10-cleanup.md`](round-10-cleanup.md)'s
  remaining items.
- **Localisation** ([`dialogue-localisation.md`](dialogue-localisation.md) 6 and 8); furigana is IDEAS I21.
- **Widescreen's debts** ([`widescreen.md`](widescreen.md) 4, 5): the sky `0x571C85`, the message-box table, the corner
  pop at margin 100.
- **[`new-code-audit.md`](new-code-audit.md)**: eight bugs confirmed by reading, ten unchecked reports, six
  questions; A1 and A2 the owner's. The lifter's first run ([`lifter-feasibility.md`](lifter-feasibility.md) 7).
- **`analysis/pairs_propagated.json`**'s three wrong pairs ([`battle_damage.md`](battle_damage.md)); then
  [`attract-remaining.md`](attract-remaining.md) 5.1.
- **The first receipt** ([`STATUS.md`](STATUS.md) open decisions).
- **IDEAS:** I13; I15's look toggle key and I19; I45 shrink the quicksave files; I46 what loading one trusts; I47
  quick-loading across translations.
- **The display overhaul's owed checks** ([`display-overhaul.md`](display-overhaul.md) 5,
  [`window-modes.md`](window-modes.md) 6).
- **Stage 2's regression check** ([`attract-mode.md`](attract-mode.md) 6).
- **The asset path** ([`asset-loading-path.md`](asset-loading-path.md) 4).
- **Obligations** ([`STATUS.md`](STATUS.md)): contact TheRealBiggs; write findings back to the sibling.

## How to run things

_Verified 2026-09-24; the disc-only, A/B/C, state-hash, WAV and save lines 2026-10-12..13._

- **Build:** `cmake --preset i686 && cmake --build build` - llvm-mingw's `i686-w64-mingw32-clang++` (the `retcomm`
  toolchain under `~/.local/share`), **not** MSYS2's. The first configure fetches SDL3 (network). The 64-bit
  developer build: `cmake --preset x86_64 && cmake --build build-x86_64` (exe host only; item 14a).
- **Run:** `BOF3X_EXEFILE=1 build/bof3x-launcher.exe --game bof3 --no-config` from a script (`--no-config` opens no
  window and shows no message box, [`launcher-settings.md`](launcher-settings.md) §4; the launcher is the drawn one
  since 2026-11-20, [`launcher-portable.md`](launcher-portable.md) 14); log in `build/bof3x.log`. `<main checkout>\bof3` is
  a PC folder with no cache, and since the exe-retire round a player's start refuses a game folder with no image: the
  developer's switch `BOF3X_EXEFILE=1` reads its `BOF3.exe` as before. `input_run.py`, `attract_run.py` and `abc_run.py`
  set it themselves when the game folder holds `BOF3.exe` and no cache is named, and say so in one line; the hosted
  build (`--host bof3`) needs no switch; an install with a cache image needs none. `BOF3X_ORIGINAL=NAME` / `=*` /
  `*,-NAME` for original behaviour. Nothing mode-sets (DIV-0032); the game runs unfocused (DIV-0033), so
  `attract_run.py --no-front` leaves the desktop alone for all-ours runs; `--launcher DIR/bof3x-launcher.exe` runs a
  copy with its own `bof3x.ini` (or none: self-tests and references want an ini-less copy, Traps). End a run with
  `taskkill //F //IM BOF3.exe` only for a game you started (the runners do exactly that now,
  [`world-map.md`](world-map.md) §6); batches run detached.
- **Self-tests, headless:** `BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*' build/bof3x-launcher.exe --game <dir> --no-config` (a hosted run: the player's launcher hands it to `bof3x-launcher-dev.exe` beside it since 2026-10-15, [`launcher-settings.md`](launcher-settings.md) 2; through the seam since 2026-11-20, [`launcher-portable.md`](launcher-portable.md) 14). **Keep the `BOF3X_SHADOW='*'`:** without it only the start-up self-tests run, not the shadow fuzz suite - the relocatable-image round's gate dropped it and shipped a fault the suite finds in its first module (2026-10-29, [`relocatable-image-round.md`](relocatable-image-round.md) 5 "Before the PR"). A fault inside a self-test is silent (the crash reporter's thread cannot run under the loader lock; the process exits 0xC0000005 after 20 s): the log's last line names the module, and a `Log` in `crash.cpp`'s handler itself names the fault. Beside it the exe host's: `BOF3X_EXEFILE=1 ... --host exe`, and moved: `BOF3X_EXEFILE=1 BOF3X_IMAGEBASE=0xA00000 ... --host exe` (the switch on `<main checkout>\bof3`, which has no cache; none on an install with a cache image).
  **A launcher copy holds four files** - `bof3x-launcher.exe`, `bof3x-launcher-dev.exe`, `bof3x.dll` and `bof3x.exe`
  (the exe host) - and no `bof3x.ini`; the names files `music-names.tsv` and `save-names.tsv` are not needed for a
  `--no-config` start (measured 2026-11-20). Without `bof3x.exe` the launcher stops with "bof3x.exe is missing" on
  stderr and exit 1, with no box under `--no-config` (Traps). `abc_run.py prepare` copies all four; a hand-made copy
  must too. Unattended runs that pass a hosted-only switch go through `bof3x-launcher-dev.exe`, which the player's
  launcher hands them to; with no developer launcher beside it (a release) it refuses with a sentence and exit 1:
  exit 0 passed, 3 a Fatal ([`SCAFFOLDING.md`](SCAFFOLDING.md) §2). Shadow names per module are in each module's
  doc; comma-separated lists work.
- **A disc-only install** ([`disc-only-install.md`](disc-only-install.md)): `python tools/importer.py build --source
  "CDImage/Breath of Fire III (USA).cue" --lang en-US --out <cache>` (about 3.5 minutes with the movie; ffmpeg on the
  PATH or `BOF3X_FFMPEG`), `python tools/importer.py install --base --cache <cache> --game <empty dir>`, then the
  launcher with `cache=<cache>` in its ini (or `BOF3X_CACHE`) and `--game <that dir>`: no `BOF3.exe` needed,
  `BOF3X_EXEIMAGE` set from the cache by the launcher. The exe host's self-test from such an install:
  `BOF3X_SELFTEST_ONLY=1 BOF3X_EXEIMAGE=<cache> BOF3X_CACHE=<cache> BOF3X_LANG=en-US <copy>/bof3x-launcher.exe --game
  <dir> --no-config`. The gate: `python tools/exe_tables.py gate-skip --cache <cache> --game bof3` writes
  `<cache>/base/exe/gate-skip.txt`; two attract runs under it (`attract_run.py ... --lang en-US`, one from the
  disc-only install, one from the real install with `analysis/cache/pc-plus-us`) and `statehash.py diff`.
- **The A/B/C harness** ([`abc-harness.md`](abc-harness.md)): `python tools/abc_run.py prepare --set eu --root <root>`
  builds each install's cache and game directory and the ini-less launcher copy `<root>/L`; `python tools/abc_run.py
  run --set eu --tag T --route R --root <root>` plays a recipe on every install and writes `report_T_R.md`;
  `abc_compare.py --side A=<run> --side B=<run>` compares two builds' runs of one install. The roots are
  game-derived, never in the tree (the sets' roots below).
- **The WAV dump** ([`wav-dump.md`](wav-dump.md) 2): `BOF3X_WAV_DIR=<dir>` writes the game's audio mix to
  `<dir>\<n>_<label>.wav` (`BOF3X_WAV_LABEL`, default the recipe's name); `input_run.py --wav <dir> [--wav-label L]`
  sets both; `tools/wav_diff.py` lines two dumps up. The recipe step `music TRACK [FRAMES]` plays a track
  (instrumentation, like `poke`). The dump is at 44.1 kHz, not the device's format.
- **The ear beside the hash:** a route run with `--env BOF3X_MUSIC_LOG=1`, then `python tools/music_heard.py
  <copy>/bof3x.log` - exit 0 when every track's heard sample advances while it plays, 1 on a stall (the 64-bit
  round's `Music_Pump` defect, which no hash saw), 2 when the log has no ring lines (the switch unset, or no
  music played). The ring's words are in the hash skip list, so this is the one check that hears the music.
- **Which files a route loads:** `BOF3X_DATLOG=1` logs one line per file `LoadDatFile` walks, overlays included
  ([`asset-loading-path.md`](asset-loading-path.md) 5).
- **A recipe's save:** `input_run.py` (and `abc_run.py run`) take `--save NAME` (that `tools/recipe_saves` save in
  slot 0 on every side) or `--no-save` (slot 0 left alone); the harness refuses a recipe with no `# save` header
  unless one is given ([`abc-harness.md`](abc-harness.md) 3a). `input_run.py` removes the launcher directory's old
  `bof3x.log` before a launch (the stale `recipe done` trap, closed 2026-10-13).
- **The harness's sets and roots** ([`abc-harness.md`](abc-harness.md) 2): `--set eu`, `--set us`, `--set jp`; one
  agent per root, each session preparing its own under `C:\Users\kerok\bof3x-runs\` or `D:\bof3x-runs\` (both
  Defender-excluded; `--root` or `BOF3X_ABC_ROOT`, the default `~\abc`). The older roots named in the round docs
  (`ab`, `abu`, `abj`, `abv`, `abx`, `b_rc`) were deleted 2026-10-21.
- **The state hash** ([`state-hash.md`](state-hash.md)): from an ini-less launcher copy, `BOF3X_OPT=none
  BOF3X_LAYERING=0`, `tools/statehash_skip.txt`; `python tools/input_run.py tools/recipes/R.txt --no-front --game
  <main>/bof3 --launcher <copy>/bof3x-launcher.exe` with `BOF3X_STATEHASH`, then `statehash.py check cn_R_orig5.sh
  cn_R_orig5b.sh <run>` (the current pairs, item 15) ([`abc-sweep-1012.md`](abc-sweep-1012.md) 6 is a worked example).
- **Oracle:** `attract_run.py --out ref.tsv --original "*,-Game_Clock"`, the same without `--original`, then
  `attract_diff.py ref.tsv new.tsv` ([`attract-mode.md`](attract-mode.md) §6).
- **Memory dump:** `attract_run.py --minutes 2.4` and within seconds `mem_dump.py --label X`; `mem_dump.py --compare A
  B`. Always two reference runs.
- **Frame hash:** `analysis/validate_wm1b.sh` is the set-up; rebuilding the exclusion list is
  [`call-trace.md`](call-trace.md) §6 (`calltrace.py wallclock --static 59E000-5A6000,5A9600-5AB000 --also
  5BC8E0,5BDA20`); `BOF3X_CALLTRACE_DETAIL=lo-hi` on both sides to see a differing frame.
- **Routes and captures:** `python tools/input_run.py tools/recipes/X.txt --out analysis/shots/X [--lang en-US]
  [--no-front]` - the game writes its own frames (`BOF3X_SHOT_DIR`, [`input-script.md`](input-script.md) §3); the
  owner records with `BOF3X_RECORD`. `--speed 8` runs a recipe fast (`BOF3X_SPEED`, DIV-0048's tooling note: same
  frames, same shots; compare the `randlog` against an x1 run once per route). Route A/Bs:
  `analysis/validate_combat.sh`, `validate_shop.sh`, the world map's in [`world-map.md`](world-map.md).
- **What the live runs cost:** `attract_run.py` and `input_run.py` append a line a run to `analysis/run_times.tsv`;
  `python tools/run_times.py [--since "2026-10-03"] [--by tool|what|side]` sums it, with frames / 60 beside the wall
  time.
- **Takeover recipe:** read to the last instruction; `symbols.toml` entry with evidence and `impl`; clone and fuzz
  under `BOF3X_SHADOW`, every call out re-aimed at a recording stand-in, boundaries seeded; plant a bug per behaviour
  and see it refused; live: oracle, dump, hash beside an original-vs-original pair; say in the doc what none of it
  reached. The details (clone ordering in `inject_all.cpp`, x87 `0x027F`, jump tables, MATRIX padding per DIV-0021)
  are in [`SCAFFOLDING.md`](SCAFFOLDING.md) and [`sprite-draw-order.md`](sprite-draw-order.md).
- **The parallel method** (rounds two to fourteen and the platform rounds): split by file or group, each group in its
  own worktree with its own shadow name; **before spawning, commit and register the boundary callees** in
  `symbols.toml`; agents self-test headless only; merge one branch at a time `--no-ff`, the build and
  `BOF3X_SHADOW='*'` after each, reading the build's output; resolve `symbols.toml` by entry, keyed on `pc`, then a
  `tomllib` check; `CMakeLists.txt`, `inject_all.cpp` and `docs/README.md` want both sides. Only an agent's hand-back
  report means merge; a usage cut resumes with a message naming its next step. One live batch after the merges.
- **A suspected bug against the PlayStation:** read the twin ([`psx-twin-check.md`](psx-twin-check.md)) - the
  sibling's `tools/disc_ls.py --extract` and `tools/emi.py list`, capstone MIPS32 LE; find it by the caller's
  constants, not the function's (GCC folds small compares). Same on the PSX = Capcom's, a DIV; different = the port's,
  a restoration.
- **Other:** `save_convert.py` (docstring; `cygpath -m` paths in Git Bash); `crash_report.py` after `CRASH` lines (or
  `llvm-symbolizer` on the launcher copy's `bof3x.dll`, ImageBase `0x10000000`); `loc_build.py all --discs`; `dat.py
  survey`; `verify_fixtures.py`; `ghidra_pc.py import`.

## In flight / uncommitted

- **The Linux native round's groundwork is merged as PR #229 (2026-11-11 evening; frost's PR #226 plus the review's
  commits).** State and what was proven: [`STATUS.md`](STATUS.md), "The Linux native round's groundwork"; the record
  is [`linux-round.md`](linux-round.md) (LB1 as run, the narrow encoding, the walk's cost). A launcher change on
  `main` wants `analysis/os_census.tsv` regenerated (the census counts the launcher's sites too, or the `os-host`
  job turns red). The state-hash A/B's scripts and runs are in
  `D:\bof3x-runs\pr226fix` (`chain.sh <routes>`, `chain.log`; `Lbase` and `Ltip` are launcher copies of the
  two builds). **The rule the later units must keep** (LB8 above all): a `char` name in the engine is the
  system's narrow encoding - the process's ANSI code page on Windows - and crosses to and from a path only
  through `os::Path` and `os::Narrow`; `os::ToUtf8` / `os::ToWide`, `ExecutablePath` and `ModulePath` are
  UTF-8 and never meet one. A new narrow-name call site gets a case in `tools/os_host/os_tests.cpp`
  `TestNarrowNames` if it does anything the existing ones do not.

- **The save editor (merged as PRs #221 and #222, 2026-11-10..11; DIV-0211, [`save-editor.md`](save-editor.md)).**
  The Mods tab's Save Editor... button and its dialog, for PC save files: every field from one table
  (`src/launcher/save/block.cpp`), the advanced fields, checks and backups on save, names from
  `data/save-names.tsv` beside the launcher, one Position field with the area's entrances read from
  `BOF3.exe`. Format tests: 937 checks, 0 failures on 113 real PC saves
  (`tools/launcher_host/save_tests.cpp`; fixtures are the player's saves, never committed). The owner has
  the build in `game\` and has opened it on the real saves.

  **Memory cards and conversion (2026-11-11, PR #222,
  [`save-editor.md`](save-editor.md) 7):** the file box opens a raw card file and lists its saves; "Write to"
  takes a card save, a new save on the card or a new card file, and a save that changes kind is converted
  (`src/launcher/save/card.cpp`), with the names the game gave written as the other release's
  (`namemap.cpp`, [`save-editor.md`](save-editor.md) 8: every name is read from the install - `loc_build.py`
  now writes each disc's own names and card file name into its layer's `FIRST.DAT` as chunk kind 20, and a new
  card save is offered for the languages installed. **A layer built before 2026-11-11 has no chunk: build the
  languages again**, the owner's `game\` included; whether the launcher's stale check offers that rebuild by
  itself for this change was not run). `save_tests.cpp --layers`: 1,557 checks, 0 failures, 113 PC saves and 46 saves of 45 real cards; the window driven by `tools/launcher_host/save_editor_drive.py` (33 checks; it finds its
  windows by the process it started). **A PC-made card was read in Mednafen (the owner, 2026-11-11)**; the sibling's psxrecomp has not read one. Owed: the
  owner's eye on the two file boxes. Not built: EU, FR and DE card names for a new save (a save of those releases opens and is
  replaced), a name codec per release (a name the player wrote is written as it is),  DexDrive `.gme` and single-save
  files.

  **Owed before it is called done:**
  - ~~An edited save loaded and played in the game~~ - **done by the owner (said 2026-11-11), who also used the
    editor as a converter.** Which fields were edited is not recorded.
  - **`tools/launcher_host/dialog_test.py` was not run** against the new button on the Mods row: it finds the
    launcher by its window title and presses Play, and the owner's launcher was open. Run it with no other
    launcher open, or change it to find its own process's window first (the scratch driver of this session
    did: windows by the PID it started). The second landed on 2026-11-15 (the cleanup; windows by the PID it started,
    through `capture_page.windows_of`), with no run of it recorded.
  - The pad does not move through the editor's dialog (`padnav` is private to `config_dialog.cpp`).

  **Next, in the order talked about (2026-11-10):**
  1. **The knowledge map for the link lists** (IDEAS I58). The entrance list and the party table on a
     disc-built install came with the exe-retire round's X4: the editor reads the cache's image, which holds
     both there, and the chests and passages; the default names it does not hold
     ([`save-editor.md`](save-editor.md) 4.2). Not seen in the window on a disc-built install.
  2. **Names still missing or doubtful.** 72 of 200 areas have no name and show as a number; six cited
     names may not be the US words (areas 61, 67, 69, 70, 71, 99); several chapter labels still say "ends
     in area N". All of it is rows of `data/save-names.tsv`, editable by hand; the list of unnamed areas
     is in the research notes (`C:\Users\kerok\bof3x-runs\se1110\research\names-b.md` section 2, not in
     the repo). The file is English only: masters, genes and formations could be read from the install's
     own text instead (system pool messages `0x111 + n`, `0x4172 + n`, label entries `4 + n`), as the fish
     already are from the item names.
  3. **Entrances beyond doors.** The list is the link lists only. Not in it: the 357 scripted arrivals
     (`Field_ChangeArea` with literal arguments in our source), which can depend on the story state. The
     list does not know the story state either: an indirect link's alternative is offered whether or not
     its flag holds.
  4. **Bring the faerie village and Options back out of the advanced box** when their pages are worth
     showing (the owner put them there "for now"): the village wants names for building kinds and places.
  5. **The spec's later stages** ([`save-editor-spec.md`](save-editor-spec.md) section 16): memory cards and
     conversion (stage 2; `tools/save_convert.py` is the reference), creation from nothing (stage 5), story
     points (stage 6; the chapter maps in [`story-flags.md`](story-flags.md) are its material).
  6. **Smaller things left out on purpose:** equipment does not move the inventory count; no warning for
     EXP past the level (needs the install's EXP curve); the button words are read-only; a save with a bad
     checksum opens for editing after one question, not read-only.
  7. `tools/recipe_saves/README.md` says `ammoniteBoss.DAT` is in area 134; the save holds 137.
- **Local branches and worktrees, 2026-11-16:** the only local branch with a patch not in `main` (`git cherry`) is
  `gameplay/angel-tower-skip` (one commit, 2026-10-27, the Angel Tower skip measured and unexplained, IDEAS I32 P1;
  held, not for merge). Six worktrees of branches merged on 2026-11-15 are still on disk and removable:
  `.claude\worktrees\satpixie-trail` and, under `D:\bof3x-runs`, `chunk1115\wt`, `cl1115\d422\wt`, `cl1115\round\wt`,
  `cull1115\wt` and `d420\wt`; `orig1116\wt` is this pass's own (`docs/owner-answers-1116`). At the cleanup of
  2026-11-15 `origin` had `main` alone; not looked at again. The cleanup removed 28 worktrees, 25 local branches whose
  patches were all in `main` (`git cherry`), the 47 branches on `origin` (heads of merged PRs, and two with no PR
  and no patch outside `main`) and the superseded `claude/focused-brahmagupta-18db93` and `source-layout/k1`; the
  work of `claude/bold-fermi-cbc0b2`, `cheat/no-fail-vinegar` and `tools/dialog-test-own-process` was landed first.
  The source-layout gate's baseline worktree `base3` went with them: a later gate makes its own. The scratch roots
  of merged rounds (`x641107`, `x641101`, `fmv1107`, `logos1102`, `eg1031`, `spm1030`, `ss1026`, `stg1027`, `sl1107`,
  `end1107`, `holo1107`) still exist on disk, game-derived, the owner's to delete.
- **Scratch kept, game-derived, never in the tree:** `C:\Users\kerok\bof3x-runs\c_typed` (stage C's log, briefs and
  audits), `C:\Users\kerok\bof3x-runs\r_ruby` (the reading-row round's briefs and hand-backs),
  `C:\Users\kerok\bof3x-runs\rr_sl` (group SL's run), `amalgam_111` and `stp_census` (PRs #112 and #114's runs),
  `away1020` and `D:\bof3x-runs\away1020` (2026-10-20's launcher copies, disc-only caches and installs);
  **`D:\bof3x-runs\discs`, the seven discs extracted** - `CDImage\` holds them zipped, and
  `recipes/abc-installs.toml` still names `{main}/CDImage/*.cue` (Traps).
- **Older scratch:** the owner's scratch disc-only installs `C:\b3g` and `C:\b3p` (built before `wmrec`: rebuild
  or remove).
- **Other sessions work in the main checkout**: check `git status` and the branch before a commit there, and never
  build in `build/` while its game runs.

Local only, gitignored, worth keeping:

- `bof3/BOF3.CFG`, `build/bof3x.ini` (the owner's; do not edit); the owner's saves `bof3/BISLPS*.DAT`; **the
  recipes' saves are `tools/recipe_saves/*.DAT`** ([`input-script.md`](input-script.md) §1a).
- `analysis/statehash/` - **the route pairs `cn_<route>_orig5` / `_orig5b` (2026-11-18)**, the older `_orig4` / `_orig3` / `_orig2` pairs,
  the overlay pairs `en_<route>_sh3a` / `_sh3b`, `attract_r14_orig*`; `analysis/calltrace/`;
  `analysis/attract/orig_a.tsv`; `analysis/memdump/clutref_*`.
- `analysis/cache/pc-plus-us`; `bof3/DAT/<tag>.*.DAT`; `analysis/font/`; `analysis/shots/` - every capture and sheet
  sent to the owner (2026-10-20: `d266-title-mark-1020/`, `ending-roll-1020/`).
- `CDImage/` - the owner's PSX discs (USA, Europe, Japan, Germany, France; also a Japanese demo disc) and two PSP
  images, zipped. Never commit.

## Traps already paid for

_One line each, with a pointer. Add when something costs more than an hour._

- **Never run anything unattended that can show a dialog** (2026-10-27): a launcher copy without `bof3x.exe` stops
  on a modal "bof3x.exe is missing" dialog, and the release launcher given a hosted-only switch shows another (the
  736 s one of 2026-10-26); nobody clicks it, the run waits and the game lock stays held. Before a chain starts,
  check its launcher folder holds the four files (How to run things, the self-tests line) and use
  `bof3x-launcher-dev.exe` for `BOF3X_ORIGINAL` / `BOF3X_SHADOW` runs.
- **`exe_tables.py`'s placement rounds are a budget of 8, and the European builds already use 7** (2026-10-27,
  [`exe-import-engine.md`](exe-import-engine.md) 7.11): a new placement stage run as a round of its own took the
  neighbour stage's round and 85 places went silently on the three European builds (area 98's exit alternative
  among them). Share an existing round; `data_diff.py run` is what caught it.
- **A disc-only install run from a worktree needs `BOF3X_RECIPE_SAVES`** naming the main checkout's
  `tools/recipe_saves` (2026-10-27, [`spell-sweep.md`](spell-sweep.md) 10): `recipe_saves.py` finds those saves only
  for a game folder that is the main checkout's, so every run ends at once with "no recipe save".
- **`spell_sweep.py --kind` with a boss kind crashes in the sprite draw** (2026-10-27,
  [`spell-sweep.md`](spell-sweep.md) 11): a boss kind (animation bank `0xFFFF`) set up as a random encounter reads
  address 0 in `sprite_draw.cpp` - a state the game never makes, harness misuse, not a defect. Boss kinds come from
  the owner's routes cut at their battle.

- **A DLL-side table that holds a DirectSound buffer must be told before `Snd_LoadBank` releases it** (2026-10-23,
  D354): a bank reload at a battle's end freed a buffer DIV-0171's voice table still held, and the next frame's
  `GetStatus` crashed inside DSOUND.dll. Re-reading the bank entry is not a guard (a new buffer can land at the old
  address): `Snd_LoadBank` calls `sound_sp::Released` / `sound_st::Released` by address. The groups' headless fuzzes
  never reload a bank, so only the live route found it.
- **A detached end-batch chain cannot be stopped from an agent session** (2026-10-23 night): the process kill was
  refused, so a chain running a build later found wrong ran to its end (an hour of crashing routes). Give a chain a
  stop file it checks between runs, or run the routes one `input_run` at a time from the session.
- **One DIV number a group does not use shifts every later group's** (2026-10-23): the ledger allows no gap, so IN's
  unused 0170 renumbered SP's and ST's entries down by one at merge and HM's reservation with them; their commit
  messages carry the old numbers (the merge commits say so). Reserve exactly what a group will use, or number at merge.
- **A scratch copy of a recipe loses its save** (2026-10-23): `recipe_shots.py` output made from a recipe with no
  `# save` header loads whatever slot 0 holds; `input_run` says `slot 0: left alone` in its first line. A rope
  measurement ran an hour in the owner's whelpBoss area before it was caught. Check that line, or pass `--save`.
- **The release launcher refuses the A/B switches** (2026-10-23): `BOF3X_ORIGINAL` / `BOF3X_SHADOW` want
  `bof3x-launcher-dev.exe` beside the launcher; the player's launcher hands such a run to it. With none beside it
  (a release zip) it refuses: since 2026-11-20 ([`launcher-portable.md`](launcher-portable.md) 14) the refusal is a
  line on stderr and exit 1 under `--no-config`, a self-test or a redirected output, with no box; before, the Win32
  launcher showed a modal dialog on the owner's screen and the run waited.

- **A recorded route splits pages under a reading-row layer** (2026-10-22, D329): every page the builder splits adds
  a confirm press, so a route recorded without the layer desyncs at the first one (`dolphinBoss.txt` under
  `ruby-furigana-ja-JP` answers the Fairy Tear prompt "no"). Routes, the state hash and the self-tests run with no
  layer; a run with one wants its own recording or a press per split page
  (`C:\Users\kerok\bof3x-runs\r_ruby\rr\recipes\dolphin_fix.txt`). Never change `tools/recipes/` for it.
- **`tools/mods.py`'s chunk walker and `tools/dat.py` must agree on header word 3** (2026-10-22, commit `5ad20bb2`):
  a kind-18 chunk carries the pool half (0 or 1) there, which `dat.py` refused before FB and `mods.py` walks on its
  own; a change to the container's header goes into both, or a layer reads in one and is refused by the other.

- **The launcher always sets `BOF3X_MUSIC` since DIV-0150** (2026-10-21): an empty `music=` is `psx`, so a PC + PSX
  cache rebuilt since then plays the disc's 11 streams from `base\psx-jingles\`, and a stream's length is what
  `Sound_StreamDone`'s waits read. A reference run on a PC install wants `--env BOF3X_MUSIC=seq` (the old order) or a
  re-record; caches built before DIV-0150 have no `psx-jingles` and play as before.

- **Capcom's WndProc freezes an unfocused game** (2026-10-13, [`wav-dump.md`](wav-dump.md) 4a): an all-original side
  run with `--no-front` made 2,404 frames in ten minutes. Such a side wants `--original '*,-Game_Clock,-Game_WndProc'`.
  **Paid again 2026-10-20:** the state-hash pairs' Capcom side (`*,-Game_Clock`, as section 4 of
  [`state-hash.md`](state-hash.md) records them) stops writing the moment any other game window takes the focus - a
  side run beside a reference chain cost 10 minutes until the window was activated by PID. Run nothing with a window
  beside a reference recording, or give the focus back (`WScript.Shell.AppActivate(<pid>)`). The hash is per tick, so
  a pause costs time, not data.
- **`CDImage\` holds the discs zipped** (found so 2026-10-20; when they were zipped is not recorded): every tool that takes `--disc` /
  `--source` wants a `.cue` / `.bin` or `.iso`, and `recipes/abc-installs.toml` names `{main}/CDImage/*.cue`. An
  extracted copy is at `D:\bof3x-runs\discs` (the seven, by Python's `zipfile`); point the tools there, or extract
  again into a root of your own.
- **A script named after a standard module shadows it** (2026-10-20): a `bisect.py` in a scratch root ran whenever a
  Python script started from that folder imported anything that imports `bisect` (Pillow does) - twice a second,
  untracked bisect chain, racing the real one on the same launcher folder and slot 0 of `bof3\`, holding the folder so three
  queued control runs failed at once (`bof3x.log cannot be removed: a game of this launcher folder is still running`).
  Before trusting a chain's results, list `python.exe` by command line and stop strays by exact PID, letting a running
  `input_run.py` end on its own so slot 0 comes back.
- **The ending's roll is not in `.data` under a Western language** (2026-10-20, DIV-0148): its lines come from the
  layer's kind 17. A layer built before that has none and rolls the Japanese credits on a PC install, D323's
  patchwork on a Western disc-only one. Rebuild the language.
- **`bof3\` is the tooling's install since 2026-10-15** (the owner plays from `game\`): its slot 0 held the recipe save
  `camping.DAT` after 2026-10-20's slot race. Recipes swap slot 0 there freely; the owner's saves are `game\`'s.
- **A title-start recipe with no `# save` lands on CONFIG in a harness folder** (2026-10-13,
  [`abc-sweep-1013-jp.md`](abc-sweep-1013-jp.md)): the recipe presses for a cursor that starts on LOAD GAME, which it
  does only when a save exists; the harness's game folders have none. Give it a save or a `--save`.
- **`abc_run.py prepare` rebuilding a cache deletes `base/exe/gate-skip.txt`** (2026-10-13,
  [`abc-sweep-1013-us.md`](abc-sweep-1013-us.md) 8): the next `--statehash-skip` run stops at once with `FATAL:
  BOF3X_STATEHASH_SKIP: cannot open`. Run `exe_tables.py gate-skip` again after any `prepare` that rebuilt a cache.
- **A TaskStop'd regeneration's children keep running** (2026-10-13): stopping the background task that ran a
  recipe regeneration (`exe_tables.py` / `psp_exe.py recipe` chains) leaves its `python` children writing the
  recipes. Check `tasklist` for them and stop each by its exact PID before regenerating again.
- **A branch from before 2026-10-04 looks unmerged by an ancestry check** (2026-10-13): the DCO rewrite gave 185
  commits new hashes, so `git branch --merged` and `merge-base --is-ancestor` call an old branch unmerged though its
  content is in `main`. Use `git cherry main <branch>` (a `-` line is in `main` by patch) before deleting or merging
  one.
- **`abc_run.py prepare` fails with WinError 32 while the root's `L\` is in use** (2026-10-13): it recopies the
  launcher copy, `bof3x.exe` included, so a game running from `L\` blocks it. Let the run finish (or stop it by its
  exact PID) first.
- **A recipe without a `# save` header loads each install's own slot 0** (2026-10-13, `fairyVillage`): the harness's
  three sides can start from different saves. Since the tooling merge the harness refuses such a recipe without `--save` / `--no-save`. Add the header in a scratch copy ([`abc-harness.md`](abc-harness.md);
  [`abc-sweep-1012.md`](abc-sweep-1012.md) 1).
- **Two agents can run games at once only from separate harness roots** (2026-10-13): `kill_stale` ends any game
  started from its own launcher directory, so two runners sharing a root kill each other's games. Give each its own
  `--root` (tonight `ab` and `abx`); the machine is then not quiet, so a state-hash reading wants a repeat.
- **A round branch cut before a PR merged numbers its ledger against the wrong tip** (2026-10-12): `psp/round` sits on
  `98c17e8b`, and `main` took DIV-0102 after it, so numbering from the branch's DIV-0101 would have collided at the
  rebase. `psp/ledger` took `main`'s ledger first and numbered from DIV-0103. Check that `main` is an ancestor of the
  branch (`merge-base --is-ancestor`) before numbering.
- **`dialog_test.py` needed a `bof3x.exe` beside the launcher** since state 3, or the dialog never opened (LT placed a
  stand-in); and the Jukebox's `IDD_MUSIC` grew 36 dialog units for the chord box (TG), which moved its buttons. The
  tool and the Win32 dialogs went at stage P6 of [`launcher-portable.md`](launcher-portable.md) (2026-11-20).
- **`attract_run.py` overrides `BOF3X_LANG` with its own `--lang`, default `original`** (2026-10-12): the round's end
  batch set the language in the environment and both gate runs played under the port's Chinese - which a disc-only
  cache does not have - so the disc side stalled in area 4's text box and 349 pages differed. Pass `--lang en-US` to
  the tool. Since DIV-0102 such a start is refused loudly instead.
- **The exe host's first run from a fresh launcher copy differs at tick 3** (2026-10-12, round doc 4.5): DIV-0095's
  icon generation at the load screen (one more CLUT row, `bof3x.icon` and `bof3x.exe.new` written) puts five
  VRAM-shadow pages, `0x7DE000` and `0x937000` a tick apart from the pair; the second run in the same directory is
  identical on every tick. Run the exe host once from a fresh copy before recording with it.
- **MCI refuses a movie whose full path is about 160 characters** (error 304; the 8.3 form opens; the PC's own AVI has
  the same limit): keep a disc-only install's path short.
- **A disc-built image maps 2,183 bytes of Capcom's game values as zero** (DIV-0101, `BOF3X_EXEIMAGE_STRICT=1`
  refuses): a disc-only route that behaves oddly may be one of them (`recipes/exe-gaps.tsv`, the gap lines in the
  log); the two the attract reached are fixed (the button map, the story-flag seed). A third, found 2026-10-16: the
  forest sprite after the mine drawn in pieces (members 7 and 9's animation records, `0x669868`), fixed the same day
  by placing a region from the pointers into it (I43 step 1; EU gap ranges 185 to 177); settling the rest is
  [`IDEAS.md`](IDEAS.md) I43.
- **`'*'` under a Latin overlay stops at `field_c1`** (2026-10-10, the morning's trap read right): `BOF3X_LANG=en-US`
  (en-150, fr-FR, de-DE) re-aims `Config_DrawRowLabel + 0x9F` through the `ConfigText` patch and the clone check
  refuses it after 979 lines. `ja-JP` passes whole. The language self-test is `BOF3X_SHADOW='*,-field_c1'` (the list
  takes `-name`), and `field_c1` is covered by the `BOF3X_LANG=original` run beside it.
- **Every state-hash and attract run wants `BOF3X_OPT=none`** since the walls layer is installed (2026-10-10): the
  layer arms at start-up and the VRAM shadow and `Gfx_CurrentEnv` pages differ at tick 3 on every route, area 4 or
  not. The morning's item 1.1 said "`BOF3X_OPT` unset"; the traps' line was the right one.
- **The route pairs stage the owner's save list** (2026-10-10): a new or rewritten save slot changes `Save_Staging`'s
  page (`0x92A000`) and one beside it (`0x905000`) from the route's first save-list read, on Capcom's side as much as
  ours. Before blaming a tip, run Capcom's side once (`--original "*,-Game_Clock"`, never `'*'` alone: Capcom's clock
  is the wall clock and the play-time digits drift) and `check` it against the pair; if it differs the same way,
  re-record the pair (state-hash.md 6). The 2026-10-05 pairs went stale this way; `cn_<route>_orig2` / `_orig2b` were
  their replacements (the current pairs are `_orig5` / `_orig5b`, item 15).
- **Killing a queued chain by a command-line pattern kills its waiters** (2026-10-10): chains that wait on each
  other's markers name each other in their launch commands when the script text was written and launched in one
  command. Write the script in one command, launch by path in another, and stop one by the exact PID of its `bash`,
  its runner and `BOF3.exe`. The owner walking up to the attract window means that run alone restarts.
- **Cloud sessions** (2026-10-08): `git commit -s` there signs as the environment's identity (Claude), not the owner -
  write the owner's `Signed-off-by` and the `Co-authored-by` lines by hand. Uploads go to scratch only (rule 1).
  `apt-get install g++-mingw-w64-i686` gives `-fsyntax-only` checks with `gen_symbols.py`'s header - not the project's
  llvm-mingw, so the owner's build is the check (PR #44's C++ was merged on that alone; the review found a
  Windows-only failure in it). Mednafen 1.29 from Ubuntu runs headless (`xvfb-run -a /usr/games/mednafen -sound.driver
  dummy -soundrecord`) and renders bit-identical to the owner's 1.32.1; background jobs die with the VM's restarts, so
  a keepalive script restarts long runs. Commits reach the owner as `git format-patch` files or a pushed `claude/...`
  branch.
- **A stopped background chain kept running** (2026-10-06): a `bash chain.sh` launched in the background and then
  stopped through the harness left its child shell alive; a second launch of the same chain ran beside it. Both waited
  on `tasklist` for the previous launcher, both slipped through the one-second gap between its narrow and wide runs,
  the second's `cmake --build` failed (`ninja: error: opening deps log: Permission denied`, the launcher exe
  unwritable) and left the **previous tip's DLL** in `build/` - so a live check that read `inject: 10079 ours` had
  validated the tip before. Read the `inject:` count against what the tip should report before trusting a chain's
  result, and give one chain the machine: check `tasklist` for a stray `bash` or launcher before starting another.
- **`BOF3X_SHADOW='*'` in the main checkout's `build/` fails under the owner's settings** (2026-10-06):
  `build/bof3x.ini` is the owner's (`language=en` then; a bare code stops the launcher since 2026-10-10, DIV-0005 -
  the owner's line wants `en-US`), the launcher exports it as `BOF3X_LANG`, and under English the `ConfigText` patch
  re-aims the call at `Config_DrawRowLabel + 0x9F` - which `field_c1`'s clone check reads (`FATAL: ... the site is
  re-aimed already, cannot clone`, exit 3, 978 of the 1,056 `MISMATCHES` lines reached). An environment variable wins
  over the ini: run every self-test with `BOF3X_LANG=original` (the agents' worktrees never saw it - their inis are
  defaults). Do not edit the owner's ini.
- **`BOF3X_OPT` changes the arena and VRAM** (2026-10-08, DIV-0086): a state-hash or attract reference run, and any
  `'*'` meant to match the record, want it unset; the launcher exports the ini's `opt=` as the language's `language=`
  is - a copy with no ini, as for `cheat.exp`. **Since 2026-10-10 an empty `opt=` (or no ini) plays the default
  `area4-walls` when it is installed** (DIV-0080), and area 4 is in the attract demo: a reference run from an install
  that has the layer wants `BOF3X_OPT=none`. And **a recipe recorded under `BOF3X_LANG=en` plays under `en-US`** since
  the tags (the 29 headers said `en`; they say `en-US` since 2026-10-10, comment lines only; `input-script.md`).
- **The bare language codes are retired** (2026-10-10, DIV-0005): `BOF3X_LANG=en` (`fr`, `de`, `ja`), an ini
  `language=en` or `--lang en` to any tool stops it with the tag to use - the launcher by a message box (which a
  scripted run would wait on; the runners check first; since 2026-11-20 no box under `--no-config`, a self-test or
  a redirected output), the DLL by a Fatal. Old commands in the round docs that say
  `--lang en` want `--lang en-US`.
- **`git am` of a cloud session's patches** (2026-10-08): it refuses a file that already exists untracked (a copy
  downloaded earlier) and a tracked file with uncommitted changes ("does not match index"), and a failed run leaves
  `.git/rebase-apply`, which blocks the next ("previous rebase directory still exists"). `git am --abort`, move the
  copy aside, `git stash`, apply, `git stash pop`. Never `git am -s`: the patches carry the sign-off.
- **A `shot` line is a frame of the route** (2026-09-30). `shot NAME 1 [BUTTONS]` holds its buttons for one frame; a
  shot inserted without taking that frame out of the run it splits puts every later input a frame late. An ad-hoc
  splitter did that to copies of the owner's recordings - menus and dialogue tolerated it, a fishing cast did not, and
  three committed recipes had to be repaired (`9689c71`). Use `tools/recipe_shots.py RECIPE --every N --out COPY`,
  which keeps the total; a hand-placed shot replaces a frame (decrement its neighbour).
- **Every commit wants its `Signed-off-by`** (`.github/workflows/dco.yml`, CONTRIBUTING.md): seven commits made by
  cloud sessions on 2026-10-01 and 2026-10-04 had none and PR #40's check failed. At the owner's word the branch was
  rewritten on 2026-10-04 (`git filter-branch --msg-filter` from `69e9d3c`, messages only: every tree identical) and
  force-pushed: **185 commits from the old `2ab349b` on have new hashes**, the docs' citations were rewritten to them,
  and the old-to-new map is `analysis/round13_signoff_sha_map.tsv`. The cloud sessions' SSH signatures on the
  rewritten commits are gone (a rewritten commit cannot keep one). The old local branches that pointed at the
  pre-rewrite commits were deleted on 2026-10-13. Commit with `git commit -s`; check `git log --format=%B <base>..HEAD`
  before opening a PR.
- **A route A/B's off-list and scratch ini go stale**: the three `validate_*.sh` scripts' `DIVS` lists lacked the four
  09-27 centring and layout divergences (DIV-0058..0061), and a scratch launcher ini copied from an older session had
  `cheat.steal=1` - the 2026-09-28 combat A/B "stole" and every banner differed by a few hundred pixels until both
  were fixed. After a DIV that moves pixels, add its `BOF3X_ORIGINAL` name to the scripts; check the ini's `cheat.*`
  lines before a combat run; and `validate_shop.sh` must pin `BOF3X_WIDE=0 BOF3X_SCALE=2` and a launcher copy like the
  other two or ours writes 1704 x 960 frames against 640 x 480 grabs (fixed in the local copy).
- **A spell fuzz's call counts depend on the build directory**: the harness stores pointers into our DLL in game
  memory, so a worktree and the main checkout take different branches (Steal: 9,278 against 9,850, 0 mismatches in
  both). Judge a merge by 0 mismatches and controls refused (round9 doc section 6).
- **Parallel agents share `analysis/calltrace/entries_logic.txt`**; one agent's script emptied it (round9 doc section
  10). Snapshots `entries_logic_0926_*_raw.txt` exist; after a wave, check every `impl` start has a line.
- **A token-pasting inject macro hides `BOF3_INJECT` lines from `ledger_check.py`** (S16's forty); write the injects
  out.
- **A usage cap cuts every agent at once**: tell them to commit early; a cut agent resumes with SendMessage, its
  worktree intact. Waves of about 350 functions fit one window.
- **Past 12.4 days of Windows uptime (counted from the last Restart; Fast Startup keeps it counting, only a Restart
  resets it) an all-original run stops pacing and, by the code, draws nothing** - `--original "*"` turns
  DIV-0022 / DIV-0047 off with the rest. Reference sides run `*,-Game_Clock` (the clock changes pace, never logic).
  Already past 6.2 days, all-original runs go at half speed (D5): hash verdicts stand (logic frames), wall times do
  not. Pace figures before 2026-09-21 are the 31.25 band.
- **An A/B original side that keeps a function ours can keep a dependency of it original.** `Text_DrawString`'s glyph
  guard was set only by `Font_SetGlyphData`, so with the English overlay the `*,KEEP` side trapped at the first battle
  banner (glyph `0xA6B` over `0xA00`), every run, tracer or not - found 2026-09-25 by the combat route, which no A/B
  had played since DIV-0052. Fixed in `LoadDatFile` (DIV-0016, amended). When a KEEP list keeps ours a function that
  reads state another of ours writes, keep the writer too, or set the state where both sides run.
- **An all-original side cannot write its own frames**: with `Display_Setup` original there is no Direct3D 11 device,
  `render::SaveFrame` returns false (`NOT saved:` in the log), and the runner falls back to the window grab at every
  frozen shot - the screen must be uncovered, and a covered one hung a run at its shot on 2026-09-25. A trace needs no
  captures: play the recorded route file itself (`combat.txt`), not its `_ab` twin.
- BSim produced one high-confidence wrong match; no BSim name exceeds `hypothesis` without a PC-side read
  ([`bsim-evaluation.md`](bsim-evaluation.md)).
- Indexing PSX overlays into the BSim database degrades published ranks unless done on a copy
  ([`overlay-transfer-feasibility.md`](overlay-transfer-feasibility.md)).
- Figures repeated across docs are not evidence - count them (the 29,036 case).
- A Python `'''` string or a bash heredoc eats backslashes (`\0` became two NUL bytes in `loc_build.py`), and a
  heredoc holding triple quotes or C++ apostrophes dies with "unexpected EOF". Write source with the editor tools;
  keep backslashes out of `symbols.toml` evidence strings.
- Capcom's WndProc freezes the game when its window is not in front and replays the missed time unrendered
  ([`windowed-mode.md`](windowed-mode.md)); ours does not (DIV-0033), so this bites under `BOF3X_BACKGROUND=0` or an
  all-original side - where **`attract_run.py --no-front` makes 0 logic frames** (`wm1`). Reference sides keep the
  foreground hold.
- A scripted run takes the language and filter from the owner's `build/bof3x.ini` unless the environment sets them: an
  English run against the Chinese reference looks exactly like a `LoadDatFile` regression. `attract_run.py` pins them;
  check the recording's second `#` line.
- A foreground-holding run sends **anything the owner types into the game**; an oracle or hash run on the owner's
  desktop needs keyboard and mouse left alone (lost runs 2026-09-19 and the wave-2 first start).
- A rebuild fails at link with "Permission denied" while a launched game holds `bof3x.dll`. Close the game.
- `pe_xref.py` indexes data memory operands only: "(no references)" for a function means nothing (use `callees` in
  `analysis/pc_funcs.json` or an E8/E9 scan), and `add eax, 0x803580` is invisible to it - walk the `imms` / `offs` /
  `globals_` lists ([`dialogue-localisation.md`](dialogue-localisation.md) §6).
- **The `clut` region is off by one palette row** in most dumps (row 506 all-original, 482 ours): `clutref_a` predates
  DIV-0022. A one-row `clut` difference with arena and VRAM identical is that
  ([`sprite-draw-order.md`](sprite-draw-order.md) §17); re-recording is two all-original dumps.
- `mem_dump.py`'s `clut` region and `attract_diff.py` are unreliable under `BOF3X_CALLTRACE_MODE=all`. Dumps and the
  oracle at full speed, the hash under the tracer, never mixed ([`asset-loading-path.md`](asset-loading-path.md) §2).
- One disagreeing oracle frame at a state change is a torn sample until a re-run says otherwise; a two-frame skew from
  ~3376 on is the `wm1_ours` kind. The frame hash is the arbiter ([`attract-mode.md`](attract-mode.md) §6).
- `--original "*"` unquoted in `$(...)` or `echo` is glob-expanded, and the `cp` after it saves the PREVIOUS run's
  callframes. Check the `inject:` line says what the run was meant to be.
- A fuzz of random bytes barely tests a comparison with a constant: seed the boundaries and let the negative control
  say whether you did ([`sprite-draw-order.md`](sprite-draw-order.md) §6).
- **A frame-hash difference means nothing without an original-vs-original pair**: wall-clock draw code appears as
  tracing gets faster; `wallclock --static` is the fix ([`call-trace.md`](call-trace.md) §6).
- **An owned function missing from `entries_logic.txt` breaks the hash** with every count equal (`ab21`: 23 functions,
  5,236 frames). The tracer reads a size only for an owned entry, so a wrong size matters once its function is taken
  over. Check the list before every batch.
- **The frame hash counts the CRT's `sscanf` by characters** (`ab26`, frame 5524): `Mp3_MemoryIo` scans the music
  buffer's address in hex, so a shorter address is four fewer calls. Extra `0x5BCF64` calls (`0x5BD989` / `0x5BD9C0`
  pairs under `0x5B9AA6`) at one frame are this.
- **The compiler's tail call at a task's top frame shows in the hash** (`ab24`, `Boot_Task`): fix with
  `__attribute__((disable_tail_calls))`; deeper tail calls are harmless. Found in two minutes with
  `BOF3X_CALLTRACE_DETAIL=1-1` and a `diff`.
- The optimiser can hide a wrong build from the fuzz (strict aliasing); `-fno-strict-aliasing` is project-wide - do
  not remove it ([`psx-library-layer.md`](psx-library-layer.md) §2).
- **clang 22.1.8 miscompiles** `(a & 0xFFFFFF00) | ((unsigned char*)a)[8]` at -O2 to a plain byte load. Write it as
  inline asm, as `event_ops.cpp`'s `DirectionInPointer` does ([`event-ops.md`](event-ops.md) §8).
- A negative control NOT refused is information: the quirk may be unobservable (`MapView_SetElevation`, `Gte_Rtpt`),
  the fuzz may be blind (`Gte_DepthRamp` needed seeded values), or the change may change nothing (six on 2026-09-22).
  Ask whether any input could tell them apart; seed it. A control refused by a HANG proves less than one refused by a
  count.
- **A stand-in quieter than the real callee hides what the caller undoes**: give it the side effects the caller reads
  or reverts ([`movement-script.md`](movement-script.md) §1b).
- A fault in a start-up self-test **hangs at start-up** with nothing after the `cloned` lines; `Get-Process BOF3 |
  select CPU` near zero is a fault. A harness restoring a block too far can fault the original's copy.
- **A self-test runs before `BOF3.exe`'s C runtime**: anything reaching `_getptd` (`Rand` does) ends the process with
  only "could not load the dll". Give the fuzz a stand-in ([`sprite-draw-order.md`](sprite-draw-order.md) §16).
- A clone of a function with a jump table runs its cases in the ORIGINAL body; relocate the entries and the `jmp
  [reg*4 + table]` operand, as `text_draw.cpp` does.
- A fuzz can generate the original's own trap: `Text_DrawString` executes `in al, dx` for a glyph above `0xA00`.
- Pairing EMI sections to DAT chunks by order or address mis-pairs 47 files; use `dat_census.align`
  ([`DAT_CONTAINER.md`](DAT_CONTAINER.md) §2). A raw byte scan of the `DAT`s drowns in audio - walk the chunks, keep
  kind 0; the movement scripts are in the exe's `.data` ([`movement-script.md`](movement-script.md) §3).
- A recipe's `shot NAME 10` can back out before the grab; keep the default 30 on anything that changes
  ([`input-script.md`](input-script.md) §3).
- The field's buttons are save data (`0x903584` / `0x90358E` / `0x903590`, save 5 differs): press `@0x903584`, not a
  shape; `seek` the remembered top-bar cursor ([`input-script.md`](input-script.md) §4).
- Window grabs include Windows 11's rounded corners (mask 8 x 8 each), and a run not through `input_run.py` does not
  freeze for its shots. **A black screen cover makes grabbed captures black and every A/B "identical"** (`ab25`) -
  only the grab fallback now that the game writes its own frames; check captures are not black.
- **Agent worktrees start from `main`, not the current branch**: commit first, and have each agent `git merge-base
  --is-ancestor <commit> HEAD` and reset onto it.
- **`symbols.toml` does not merge by text**: git splices one group's block onto another's (twice in round two, again
  in round three). Rebuild by entry, three-way on `pc`, then check with `tomllib` that no address or name is bound
  twice. **Group names collide** across groups (W / Y, Z / V1): rename in the later group's files.
- **Our own scaffolding has ceilings, and they fail like hangs**: the `BOF3X_ORIGINAL` / `BOF3X_SHADOW` lists (2,048
  characters), the tracer's owned-function table (256, then 2,048 - hit again at 3,165 ours on 2026-09-27, 8,192 until
  2026-10-03, now 32,768 in `calltrace.cpp`) and the detour's owned table (4,096, hit at 4,097 on 2026-09-27, now 16,384 in `detour.cpp`)
  ended in a `Fatal` before the window. Read the log when a run is slow; a `Fatal` dialog blocks the runner until it
  is dismissed.
- **Do not build or self-test in the main checkout while a frame-hash reference side records**: the `orig` side
  recorded under the S32 merge's build made 9,675 logic frames against ~10,300 and four frames of 25,000..33,000 calls
  where its twin had 2 (`r9_orig_0927_loaded`). Agents' worktree self-tests ran under every side without harm.
- **A failed build leaves the previous `bof3x.dll`** and the self-tests pass on it. Read the build's output, not only
  the exit code.
- **A divergence that stretches time must not stretch what the game sees** (DIV-0028): keep the logical state on the
  original's schedule, let only the audible or visible part linger; the traced hash with the DIV on is the check.
- Check a patch's expected bytes against the image, not the disassembly in your head (`0x461A61`); dump the bytes
  first.
- **`BOF3X_ORIGINAL=*` switched off the input recipe**: instruments pass `instrument = true`. `*,-NAME` excludes one
  name (`validate_shop.sh`).
- **An A/B's two sides need the same divergences**, or every capture "differs" by sub-pixel sampling (the first
  backdrop A/B).
- **The game's task stacks lie inside the main thread's stack**: DXGI's `Present` ran off a 16 KB task stack. Anything
  heavier than a few hundred bytes of stack runs on its own fiber (`render_d3d11.cpp`, `RunOnFiber`). Three hours.
- `DrawState` is a Win32 macro and `pass` an HLSL keyword.
- The crash reporter's stack scan misses the faulting frame: use the exception stream's context (the scratch
  `dumpstack.py`; worth folding into `tools/crash_report.py`).
- **The tracer's single step is visible to `pushfd`**: a stray step reached the CRT's `__except` (`0x5BA154`) and
  `_exit(code)` - no dialog, no CRASH line. `calltrace.cpp` handles it now. **A silent exit whose stack holds
  `0x5BA15F` is an unhandled exception**: `BOF3X_EXITTRACE=1` logs it ([`window-modes.md`](window-modes.md) §4a).
- **`renderer=0` in `bof3x.ini` selects Capcom's software renderer** on an all-original side; reference runs pin
  `renderer=1` in a scratch ini.
- **Our code calls ours directly**: `BOF3X_ORIGINAL=NAME` switches only what Capcom's code calls; where it matters
  from our side, call through `bof3::orig::NAME`.

## Waiting on someone else

- **The owner:** [`owner-review.md`](owner-review.md) - its sections from the newest (item 13), then the older eye, ear and
  play checks and open calls. The owner has played a PSX-only install (the reports of 2026-10-16); nobody has
  played a PSP-only one.
- **frost (raulcorreia7):** the Linux round's next units (L2 on, [`linux-round.md`](linux-round.md) 6) on his
  fork; PR #229 is merged (2026-11-11), so he continues from `main`. The Linux side of
  the seam (the POSIX backend under his native build) is his to run; here it is only `os_tests` in WSL and CI.
- **TheRealBiggs** - not yet contacted ([`STATUS.md`](STATUS.md) obligations).
