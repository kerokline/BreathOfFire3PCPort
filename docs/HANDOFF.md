# Handoff — next session

**Status:** IN PROGRESS (2026-12-14: a truth pass written at the branch `recomplauncher/round` `64ad7221`; **since then that branch merged
as PR #368 and `macos/m0-work` as PR #369, so `main` is `017817a6`** (`git ls-remote origin main`, the same day): the
RecompLauncher round's waves L0 to L2 and the macOS round's wave M0 are in `main`, not released; the lines below
that name the two branches were corrected after the merges; no pull request is open (`gh pr list`, 2026-12-14); the last published release
is `v0.4.0-beta.4`, 2026-12-13 (`gh release list`). Rewritten on 2026-12-06; on 2026-12-14 this header, the
paragraph, item 0 (new), item 5, item 7's achievements entry, "How to run things"' build line, "In flight" and
"Waiting on someone else" were brought to `64ad7221`; items 1 to 4, 6 and 8 onward are as on 2026-12-08 but for
lines found false. On 2026-12-17 item 5, item 6's S5 lines and the branch list under "In flight" were brought to
wave M1 of the macOS round, on the branch `macos/m1-docs`.)
[`STATUS.md`](STATUS.md) says where the project stands. This file is what to
pick up, how, and the traps already paid for. It **points at evidence rather
than restating it**.

**Maintenance rule: rewrite, do not append.** At the end of a session, replace
the sections below so they are true *now*. No dated banners stacked on top of
old paragraphs, no "the claim above is withdrawn" — the sibling's handoff
accreted that way and became hard to read. History belongs in `git log` and in
the investigation docs; anything durable moves to `STATUS.md`.

## Where things stand in one paragraph

**10,088 functions are ours in the exe host, 10,087 in a hosted run** (the game's own code is all ours since PR #43;
last recorded at `a7c7a9e5`, [`STATUS.md`](STATUS.md) "Where we are"; not measured since). **`main` is `017817a6`**
(PR #369, merged 2026-12-14); no pull request is open. **The RecompLauncher round's waves L0 to L2 are in `main`**
(PR #368, merged 2026-12-14, the branch `recomplauncher/round` at `64ad7221` with its gate and docs on top), and
so is the macOS round's wave M0 (PR #369); neither is released (items 0 and 5). **Since the last pass (`main` `7c8a2348`, PR #355, 2026-12-11) `main` took**
achievements' stage D, the notices on the window with their badges, their sound and their corner setting (PRs #359,
#361, and #362 and #363 by way of #364; DIV-0256, DIV-0257; item 7); the Config screen's QoL and Cheat pages and
seven settings rows on RecompLauncher's page (PR #360; DIV-0258); a fix of the music tick trace and SDL built
without warnings (PR #357); and docs: stage D's plan (PR #356), the session notes moved out of one machine's memory
into [`session-practice.md`](session-practice.md) and fourteen docs (PR #358), ROM Editor 2.2a and the data-map
proposal (PR #365, IDEAS I80), the macOS round staged (PR #366) and the RecompLauncher round staged (PR #367)
(`gh pr view`, 2026-12-14). [`STATUS.md`](STATUS.md) has a line for each. **Releases**, all pre-releases:
`v0.1.0-beta.1` (2026-11-09), `v0.1.0-beta.2` (2026-11-24), `v0.1.1-beta.2` (2026-11-28), `v0.3.0-beta.3` (tagged at
`402ee11e`; release run 48455381930 proved R3, item 1), `v0.3.1-beta.3` (PR #354, a fix release), both 2026-12-10,
and **`v0.4.0-beta.4`** (2026-12-13, tagged at `f9cb20c3`, the PR #364 merge; release run 49075898884 passed every
job). `v0.5.0-beta.5` was published on 2026-12-16 (`gh release list`); `v0.5.1-beta.5`, a fix release
with Auto Text (DIV-0265, issue 378), the same day; `v0.6.0-beta.6`, with the first macOS app, on 2026-12-21; `v0.6.1-beta.6` on 2026-12-22; `v0.6.2-beta.6` on 2026-12-23; `v0.6.3-beta.6` on 2026-12-24; **`v0.6.4-beta.6` is next (below).**
`v0.1.2-beta.2` was never tagged; its fixes went out in beta.3. **What is scheduled** (the owner's call 14 of
the RecompLauncher round, 2026-12-13): that round was for a 0.4.1 release; it goes out in **`v0.5.0-beta.5`** instead (the owner, 2026-12-15; notes and version in PR #384, the tag after its merge); **the native macOS build
was to wait for 1.0 and goes in `v0.6.0-beta.6`** (the owner, 2026-12-20; item 5). Achievements' stage D is merged and released (item 7). **The order of 2026-12-04 is
spent:** stage D, the x87 rewrite and the ARM64 Linux round are done (items 1, 3, 4), and beta.3 shipped Android
without macOS, as the owner decided on 2026-12-07. The open issues are #109 (a randomizer) and #292 (Android); #313
(achievements) closed on 2026-12-13 (`gh issue list`, 2026-12-14). Owed throughout: the owner's play, eye and ear
([`owner-review.md`](owner-review.md)); 1.0 needs that backlog worked through.

## Pick up here

- **`v0.6.4-beta.6`, a fix release for Android** (the owner, 2026-12-25): integer scaling is off by default in the app, so the picture
  fills the screen (issue 412; DIV-0042 as amended). Notes and version are in PR #414; the tag goes on its merge
  ([`releases/README.md`](releases/README.md)). Before the draft is published, look that the APK and the macOS zip are on it.
  Owed: the answer of the player in issue 412. **Open:** 1 start of 14 in the emulator drew the picture squashed, for an
  upright surface stretched over the sideways screen; its cause is not known (DIV-0042's amendment of 2026-12-25). SDL
  3.4.16 ignores `VK_SUBOPTIMAL_KHR` on Android (`SDL_gpu_vulkan.c`), the first thing to look at.

- **`v0.6.3-beta.6`, a small release** (published 2026-12-24; the owner, 2026-12-24): the picture's shape changes during play ([`live-picture-shape.md`](live-picture-shape.md)), and every connected controller is read as one
  (DIV-0050 as amended), for a player whose Steam Controller did nothing in the game on a docked Steam Deck. Notes and
  version are in PR #410; the tag goes on its merge ([`releases/README.md`](releases/README.md)). Before the draft is
  published, look that the APK and the macOS zip are on it. Owed: that player's answer (woodyc87, Reddit).

- **`v0.6.2-beta.6`, a fix release for Android** (published 2026-12-23; the owner, 2026-12-23, so that players on RecompLauncher get it as a
  regular update): issue 407, a Mali-G57 refused for a feature the game does not use ([`android-round.md`](android-round.md)
  16). Notes and version are in PR #408; the tag goes on its merge ([`releases/README.md`](releases/README.md)). Before
  the draft is published, look that the APK and the macOS zip are on it. Owed: the reporter's answer on issue 407.

- **`v0.6.1-beta.6`, a small release with issue 404's cheats** (published 2026-12-22; the owner, 2026-12-22): notes and version are on the
  branch `release/v0.6.1-beta.6`; the tag goes on its merge ([`releases/README.md`](releases/README.md)). Before the
  draft is published, look that the macOS zip and the APK are on it.

- **`v0.6.0-beta.6`, the first beta with the macOS app** (published 2026-12-21; the owner, 2026-12-20; it replaces item 5's "for 1.0" for
  the Mac): notes, version and wave M3's package are on the branch `release/v0.6.0-beta.6`
  ([`macos-round.md`](macos-round.md) "Wave M3 as run"); the tag goes on its merge
  ([`releases/README.md`](releases/README.md)). Before the draft is published, on the owner's Mac: download the zip
  with a browser, open the app by its README's steps, set up from a disc and play; then the same through
  RecompLauncher. Its page of the game named Windows, Linux and Android alone on 2026-12-20; it takes up a new
  system's build by itself once a release has one, as it did for Linux and Android (the owner, the same day).
  **RecompLauncher on a Mac is confirmed (the owner, 2026-12-22):** the install, and a cloud save downloaded and loaded.

- **The PlayStation's sound levels are built (DIV-0264, D450; 2026-12-15, branch `sound/psx-levels`, on top of
  PR 382's):** effects 8.5 dB down, songs at sequence volume 97, MP3s and voice lines to match, switch
  `PsxSoundLevels`, on by default. The route `balioAndSunder_2` no longer clips, and the owner hears it as the
  PlayStation's. Owed: an ear on a sound with a place (DIV-0171's, now up to 8.5 dB over a flat one; a spell or
  the faerie village), on the voice lines, on the MP3 path, and on whether a movie is now too loud.
- **The music's synthesis on its own thread: steps one and two are in `main` (PR 377, 2026-12-15); step three,
  the ring-out's notes rendered on the thread, is PR 382, branch `music/ring-out-thread` (section 14): no ring-out
  tick is left on the desktop, the Pi or the laptop. Its last fix (14.6) is borne out by the Pi's and the laptop's runs. Owed: the owner's ear and eye, Android, and the Pi's one run-out of 33.8 ms.
  The lead left there (14.8) was followed on 2026-12-16, branch `render/slow-presents`:
  textures made and freed one heap each by SDL's Direct3D 12 driver, fixed by a patch of ours to SDL
  ([`slow-presents.md`](slow-presents.md)); Direct3D 11 and Vulkan never had it.** [`music-thread-round.md`](music-thread-round.md) section 9 is the record: the ring's
  next half is rendered ahead on a second thread from copies of the synth (the seam's synth still stands at the
  ring's count, so nothing that reads it changed), `BOF3X_MUSIC_THREAD=0` is the pump as it was and `=check` renders
  each half both ways. On `balioAndSunder_2` with smooth motion on: slow pictures 251 and 246 before, 39 and 41
  after. **Step two (section 11):** the pump keeps a notification whose half is not ready and answers it on a
  later spin; a stream's first half is 4,096 samples in `Music_Start`'s frame and the rest written to the ring
  by the thread, and until `Settle` has run the seam's synth stands behind the ring's count (**a new reader of
  `g_s.synth` calls `Settle` first**). Long ticks 23 before, 9 after, all the ring-out's render, which is left
  by measurement; slow pictures 37 before, 28 and 26 after. **The Pi rechecked it (section 12, its session's report):** `=check` clean on 426 halves,
  a first half's rest in 33 ms of its 93, long ticks 1,507 / 34 / 10 for `=0` / `=half` / step two; **the ten left
  are ring-outs of 20.6 to 37.6 ms, a whole frame there**, and one start paid 33.8 ms for DIV-0250's run-out.
  Step three is section 14, built since. A new wait for the thread is looked for in the logic's longest frames on
  a slow machine: the desktop's thread is done too soon to show one (14.6).
  The MP3 path stays as it is (the owner's order). A `D449` log line names every `Sound_Tick` of 3 ms or more
  and every song's start. A new
  case that needs the thread itself cannot be a self-test: they run under the loader's lock, where a thread does
  not start (the first build of case 9 hung there) - use `=check` on a route. Two WAV dumps of one route differ
  by the pump's timing whatever the build, so the dump proves nothing about the music's samples.

0. **The RecompLauncher round: waves L0 to L2 are in `main` (PR #368, merged 2026-12-14; the branch
   `recomplauncher/round`); not released. It goes out in `v0.5.0-beta.5` (notes in PR #384), which took the place of the planned 0.4.1.** The outline and
   each lane's record are [`recomplauncher-round.md`](recomplauncher-round.md) ("L0-n as run" to "L2-m and L2-a as
   run"); the file is [`recomplauncher.md`](recomplauncher.md); the door is
   [`android-save-door.md`](android-save-door.md); the ledger entries are DIV-0259 to DIV-0263. **A gate ran on the merged tip** (the round doc, "The gate on the
   merged tip": the builds at both Windows widths, Linux and Android, CI's steps, 0 game objects moved, the ten
   routes hash-equal to `main` at 64 bits, Easy Setup then Play under RecompLauncher on Linux). It found that a
   refusal of our launcher was silent under RecompLauncher; **that is fixed** (DIV-0263: exit 30 or 31 and
   `bof3x-launcher.log`; "The silent refusal, as fixed"). The gate's other two options, a fall-back language
   and another default on the language row, are not built and are the owner's call.
   [`STATUS.md`](STATUS.md) has the paragraph. **What the branch holds:** the 64-bit Windows zip is the players'
   default and the 32-bit zip is `bof3x-<v>-win-x86.zip`; `recomplauncher.json` has `inputs`, `prepare`, `system`,
   `retroachievements`, `saves` (the saves alone), `looks` and `exit_codes`, and `tools/recomplauncher_check.py`
   holds it to RecompLauncher's schema in `checks.yml`; `bof3x-launcher --prepare --copy=<path>`, the setup step
   with no window (DIV-0260); Big Picture (DIV-0261); the "now playing" line (DIV-0262); the Android save door
   (DIV-0259), built from a description by an agent that never saw RecompLauncher's code and tested on the
   emulators at API 35, 29 and 26 with a test caller of ours, **not yet met by the real RecompLauncher**. The home's
   move to `{data}` (L2-h) is dropped from this round to the macOS round (L0-w, W.3 item 7).
   **Next:** wave L3 (the round doc, section 3): the proofs on the
   owner's machines (L3-p), the `v0.5.0-beta.5` release and its notes (L3-r: the notes say the rename to players,
   [`releases/README.md`](releases/README.md) step 1), the docs (L3-d), the owner's page (L3-o). The owner's rows
   are in [`owner-review.md`](owner-review.md), "2026-12-14".
   **The owner's open calls** (each points at its section):
   - **Shared saves between the phone and a PC** (call 7, `android_saves_shared`): the door is built for layout A,
     no sharing; layout B, sixteen places on both sides, is one function's change
     ([`android-save-door.md`](android-save-door.md) 3 and 7.2).
   - **A restore while the game is paused in the background** (the door's question 7.7.3): writes are refused only
     while the game's activity is started; a restore under a game alive in the background is taken, and its save
     menu shows the old slots until it lists the folder again (7.4).
   - **Key rotation** (question 7.7.2): the door takes RecompLauncher's current signer alone; a rotated key would
     need its new digest, or a check through the key's lineage.
   - **Defaults built without an answer, each reversible** (the round doc's "The calls this lane decided" under
     "L1 as run", and "The calls defaulted, and how to reverse each" under "L2-m and L2-a as run"): Big Picture
     skips our window and starts full screen (call 5); the "now playing" line's words (call 6); `looks.allowed:
     false` (call 10); the README badge (call 11); no Android TV (call 13).
   - **Two setup choices** ("L2-p as run", section 7): "Verified Copies" by the discs' serials (`check.ids`) and not
     by `dumps`, since RecompLauncher would read the `.cue` sheet as the dump; a `.bin` given alone is refused with
     a sentence that asks for the `.cue`.
   **Not verified** (each lane's list): nothing of the round under RecompLauncher on Windows; the release workflow
   with the new names and the delete step on `latest`; a PC or PSP copy through the setup step; Big Picture under
   RecompLauncher's own mode; the line on a profile.

1. **The wide-image round's stage D: every 64-bit build based. Done: merged as PR #320 (`d25140cc`, 2026-12-05,
   `gh pr view 320`), with Y2b in it (`65e12eb9`).** [`wide-image-stage-d.md`](wide-image-stage-d.md) is in `main`
   (sections 3b to 3e and 9 for what ran). The
   `x86_64` and `linux-x86_64` presets build the based image, the `-based` presets are gone, a 64-bit tree configured
   with `BOF3X_BASED` OFF is refused, and the end proof passed on both systems (Windows 3e, the laptop 9.7);
   [`STATUS.md`](STATUS.md) has the paragraph. **R3, a signed based PE: proven** (call 9) by release run 48455381930 of tag `v0.3.0-beta.3` (2026-12-10): jsign signed all six binaries; `make_exe.py --verify-only --based` read `build-x86_64/bof3x.exe` as `PE32+ based`, base `0x140000000`, certificate table present; on the owner's Windows desktop the draft's `win-x64.zip` gave `Valid`, timestamped, for `bof3x.exe`, `bof3x.dll` and `bof3x-launcher.exe` (`Get-AuthenticodeSignature`), and a Defender scan (`MpCmdRun -Scan -ScanType 3`) of the unzipped files found no threats. Stage C's open findings F1 to F5
   were all closed in stage D (stage D doc 1.2).
   - **Behind it:** stage A (PR #307), stage B (PRs #312, #315), stage C (PR #316;
     [`wide-image-stage-c.md`](wide-image-stage-c.md) section 11, "Stage C as run").
   - **The trap stage D named, and kept:** most `#else` branches of `BOF3X_BASED` are the i686 build's code too; only
     what no 32-bit build compiles was removed. And a comment's line count moves code: a `__builtin_LINE()` or
     `__LINE__` below a changed comment moves every object that uses it (WD2-b's `slot32.h`: 2,342 symbols), so a
     comment is edited in place with its line count kept.

2. **The yield track (portable quicksaves under PIE): Y2's four units are all in `main`.** Y1 (PR #309), Y2a (PRs #310,
   #311), Y2b (with PR #320; [`yield-site-record.md`](yield-site-record.md) 9), Y2c (PR #327; 10), Y2d (PR #330; 12),
   and Y2b-r's takes (section 11, carried by PR #324). Each unit's state hash is `main`'s on the eight routes (9.4,
   with Y1's two known differences; 10.4; 12.4). **Owed** (each section's "Not checked"): **frame 9** (mode 4) is in no take - 19 recipes of chapters
   10, 14 and 17 reach no scene step's sleep (11.4); Y2c's frames 3-7, 11, 15-22, 25, 29, 30 in no take (10.5); Y2d's
   frame 32, and frame 1 under frames 4 or 7, in no take, and frames 2 and 14 not built, so a yield there stays not
   portable (12.5); frames 26-28 (the menu) stay not portable until a route shows a run under the menu (the owner,
   2026-12-01, section 6). Y2c's desktop i686 halves passed ([`x87-yield-round.md`](x87-yield-round.md) 8.3); Y2d's
   desktop halves (the hosted shadow suite, i686 `codegen_same.py`) are not recorded in either doc (not verified since
   2026-12-05). **Found and left open:** the jingle wait's length differs run to run and a restore does not carry the
   jingle's position, so no take in that wait matches the live run past it (10.4, 10.5; a SOUND-path unit with its own
   ledger entry if wanted). No unit after Y2d is staged (`yield-site-record.md` 5, `x87-yield-round.md` 4). A resume
   entry no take has proved is not built. The track lands before 1.0, which promises quicksaves across 1.x.

3. **The x87 rewrite (IDEAS I75 step 1): done. Merged as PR #324 (`94537475`, 2026-12-06)**, with its lanes PR #325
   (the conversion oracle's `INT64_MIN`, found on the Pi) and PR #326 (`linux_tree.py --target`, `--codegen`). The
   record is [`x87-yield-round.md`](x87-yield-round.md) section 8 (8.13 the end pass). **What holds:** no live x87
   block, no `long double`, no hand-written `_ftol` copy; the six control-word blocks are in two headers behind an
   architecture test (`x87_word.h`, `os/fp_control.h`); the ten routes identical on the based x86-64 exe, the i686 exe
   host (`BOF3X_X87CW=1`, every reading `0x027F`) and the laptop's based ELF; the Pi's ARM64 list 822 of 850 files
   compile (28 left: asm 11, type 12, name 5); `tools/probes/x87_native_probe.cpp` prints the expected file on the
   Pi's Cortex-A72 (8.13). D445 and D446 were found in the round and fixed by wave X2's X2-c ([`known-defects.md`](known-defects.md)).
   **What it left open** (8.13 "Not verified", PR #324's body): a route on the tip after `e6fdce81` (the objects shown
   not to move); anything of the game linked or run on ARM64 (item 4); `RequireDefaultFpcr` and `FpuGuard`'s FPCR arm
   not run; `EffectTrail_DrawCap`'s control word in a real run (no route enters kinds 48, 52 or 80); the MXCSR stop
   never fired on a real host; the based x86-64 code of the changed functions against Capcom's (the shadow groups run
   on i686 alone); the harness's one random stream for every group (8.10) - **a reset for each group is the owner's
   call**; `Math_Ratan2` in C++ costs about 15 times the asm a call, and calls a frame are not measured. A wave's gate
   should run `ast_cast_census.py build-x86_64 --check` and the Linux job's census step beside `checks.yml`'s python
   steps (8.13). Owed by a person: the probe's app on a phone (from the 2026-12-04 list; not verified since).

4. **The ARM64 Linux build (IDEAS I75 step 2): done. Merged as PR #331 (`c2f0ba87`, 2026-12-07, `gh pr view 331`).**
   The record is [`arm64-linux-round.md`](arm64-linux-round.md) section 3's "as run" passages; each machine's report
   is a comment of PR #331 (`gh pr view 331 --comments`). [`STATUS.md`](STATUS.md) has the paragraph. **What holds:**
   the `linux-aarch64` preset builds the based image as an aarch64 ELF (native on an ARM64 machine, or a cross build
   with `BOF3X_LINUX_SYSROOT`, `cmake/aarch64-linux.cmake`); the game runs on the Pi through the SDL GPU backend;
   proof 1 (the ten routes equal the laptop's `linux-narrow` references: 8 byte-identical,
   `worldMapAndAreaTransition` identical on every compared tick, `shop` identical outside its jingle window) and
   proof 3 (the takes across processors, both ways) pass; frame 900 of the ten routes is one picture on the Pi, the
   laptop and 64-bit Windows but for rounding; 30 drawn frames a second in a window on V3DV; `kStackSize` 0x8000
   holds under `BOF3X_TASKGUARD`; `build.yml`'s `linux-aarch64` job builds natively on GitHub's ARM64 runner.
   **DXVK cannot run on the Pi 4** (its GPU lacks `depthClamp`), so the SDL GPU backend is the only renderer there;
   the launcher starts the game on the first graphics API that can start (DIV-0253). aarch64's `Fatal` where x86
   ends in the crash reporter is DIV-0252. **Trap: a headless run on the Pi stops at the swap chain; name llvmpipe
   with `VK_DRIVER_FILES`** (round doc 3). **Left open** (round doc 3's last passage and section 7): the Myria
   fight's recipe under the guard; MP3 music on the Pi; the short launcher reasons on the Pi; a watch on `mprotect`
   with `PROT_EXEC` in a based run; the cause of the Pi's single differing pixels; no aarch64 release artefact is
   made (the owner's call, wave A3). The worktrees under `D:\bof3x-runs\arm64\` are on a merged branch now.

5. **The Android round (IDEAS I75 steps 4 and 5): merged as PR #335 (2026-12-08) before the owner's play, at the
   owner's word ("Lets merge the PR pre live testing", [`android-round.md`](android-round.md) 15); the round stays IN
   PROGRESS until proof 5 is recorded.** The record is [`android-round.md`](android-round.md): sections 9 to 14 as
   run, section 15 what the round still owes, 15.1 the five proofs one by one (section 15 was read at `f50ad5cb`,
   2026-12-08, and not since). [`STATUS.md`](STATUS.md) has the paragraph. **What holds:** the game links as
   `libmain.so` in SDL's Android project and runs on the owner's Switch (LineageOS, Android 15, arm64; 11.3) and in
   the x86-64 emulator (API 35; API 29, the supported floor, 14.7; API 26 up to the renderer, as that image has no
   Vulkan driver, 14.6); proof 1, the ten routes on the Switch, on the terms the owner accepted (12); proof 2, the
   takes across (13); the first-start import of an install made on a computer (14.1); two apps,
   `io.github.kerokline.bof3x` and `io.github.kerokline.bof3x.debug`, and a setting for the system bars (14.5);
   DIV-0254, the game held still while the app is paused. **Since the merge:** the release job ran and signed with
   the owner's key: `v0.3.0-beta.3`'s release run made the APK on a tag's run, and the release-signed APK is on the
   Switch beside the debug one (14.9); a release build runs no lint (PR #347); RecompLauncher's session comes from the
   intent (PR #350; in the emulator the game connected, and on the Switch it read the session but the computer's
   listener through `adb reverse` got no connection, not explained, [`achievements-recomp.md`](achievements-recomp.md)
   6); the owner installed and played the game through RecompLauncher on the Switch on 2026-12-09
   ([`STATUS.md`](STATUS.md) header). On Android the app's own first screen still does the setup. That play is not
   written up against proof 5's list, so proof 5 is not recorded as passed. **Pick up next** (section 15): **(a)**
   proof 5, the owner's, against 15.2's list (Home and a return, the sound by ear, a Joy-Con press in the app, ZR,
   F5's menu by pad, the game's Config swap screen, scenes with heavy transparency), or the owner's word that the
   play of 2026-12-09 covers it; **(b)** without the owner: the ten routes under `BOF3X_D3D11=OFF` on Linux against
   the Linux references (N0-d); a CI step for `BOF3X_D3D11=OFF` and one for the Android list's `--check`; an Android
   host for `tools/input_run.py`; the routes and takes again on an APK of the tip; **(e)** the install made on the device: staged 2026-12-14 as
   [`android-install-round.md`](android-install-round.md) (IDEAS I81); **waves I1 and I2 ran on 2026-12-15 on the unpushed branch `android-install/round`** (its sections 9 and 10: the app makes the install from one picked PlayStation disc file, on the Switch in 13 min from a `.bin` and 25 from a `.chd`, every data file as the desktop's, and the ten routes hold on it; open: the bar's weights, a `Sound_Tick` hitch on the Switch, the swap window, calls 6 and 10); **its wave I0 ran on 2026-12-14** (its section 8: python.org's CPython 3.14 in a probe app made the US install in the emulator, every data file as the desktop's; one process gives the same install on the desktop; the picked file must be copied into the home), units I0-a (the Pi) and I0-r (the Switch, the owner's) not run, calls 1, 9 and 10 with the owner, wave I1 next; **(c)** the player's page, not
   written (3, wave N3); **(d)** Android cloud saves (IDEAS I78): our own save door is built and in `main`
   (PR #368; DIV-0259, item 0), from a description of RecompLauncher's client
   ([`android-save-door.md`](android-save-door.md)), **never from their GPL-3.0 `RecompSaveDoor.java`** (I78 "Not
   their file"; [`LICENSING.md`](LICENSING.md) 4); its proof with the real RecompLauncher is the owner's, on the
   Switch. **Trap:** the emulator's `-gpu swiftshader_indirect` ends or
   hangs the emulator at the first movie's draw; the game's runs use `-gpu host` with no window (11.3, 14.7).
   **Calls that stand:** handhelds with physical controls first, no touch layer; phone apps after 1.0 (PR #320, call
   5); the engine as a `.so` in SDL's Android project, a sideloaded APK; API 26 the least version, Android 10 the
   supported floor ([`android-round.md`](android-round.md) section 6).
   **Then native macOS ARM64 (IDEAS I73), for 1.0** (the owner, 2026-12-13: the RecompLauncher round's 0.4.1 goes
   first, "and then macOS waits for 1.0"; [`recomplauncher-round.md`](recomplauncher-round.md) 6, call 14). ARM64
   macOS refuses a `__PAGEZERO` below 4 GB, so it needs the based image ([`platform-probes.md`](platform-probes.md)),
   which every 64-bit build now is (item 1); the window probe passes there (stage A). The outline is
   [`macos-round.md`](macos-round.md) (PR #366, staged 2026-12-13): ARM64 only, Metal by SDL's GPU API, macOS 15 the
   least version, Apple silicon alone to start; eighteen seams, seven proofs, waves M0 to M3, all eleven calls
   answered (the last nine on 2026-12-16, its section 6). **Wave M0 ran on 2026-12-14** on the branch `macos/m0-work` (merged as PR #369 the same day), on
   GitHub's `macos-15` runner and the desktop; its findings are in [`macos-round.md`](macos-round.md),
   "Wave M0 as run" (among them the compile list, 844 of 859 files). **Wave M1 was launched at the owner's word on
   2026-12-17 and ran the same day** on the branch `macos/m1` (six units from `743af836`, merged at `4bd1b9c6`;
   in `main` by PR #391, 2026-12-17; [`macos-round.md`](macos-round.md) "Wave M1 as run"): on GitHub's `macos-15`
   runner all 859 files compile, the player's launcher links and runs with no window, and the game links and starts
   as far as its stop for the missing game data (runs 50057186757 and 50059129980).
   **Wave M2, the first run on the owner's Mac, ran on 2026-12-17 and merged as PR #395 on 2026-12-18** (the
   owner's MacBook Air, Apple M2, macOS 27.3; [`macos-round.md`](macos-round.md) "Wave M2 as run"): the launcher and
   the game run natively, on Metal; the owner played the intro; the ten routes' game state equals `win64-narrow` but
   for three platform pages (and shop's DIV-0201 jingle window), after two Apple arm64 ABI fixes (variadic calls
   through fixed-argument types; byte and word arguments through dword pointer types); D444's stack switch on macOS
   and Linux; DIV-0266 (Frame present). **The tail of M2** is "Wave M2's tail" in that doc (2026-12-18, the branch
   `macos/m2-tail`): the route shots of the Mac, the laptop and the Pi compared; the narrowing result rows; the WSLg
   frame-1 stop (a focus that never came; DIV-0033 amended for Linux); `launcher_host`'s Mac arms. Left for a
   session on the Mac: `config_tests` at the branch's tip; F8 both ways with `BOF3X_TASKGUARD=1`;
   the choice of MSL form; `WindowedRect` on the 2x display. **Next: wave M3** (the proofs, `bof3x.app`, the CI job,
   the player's page). **macOS betas ship ad-hoc signed, not notarised** (stage D doc 7, call
   6); whether the window needs a hardened-runtime entitlement is not checked. The owner has a Mac to test on
   ([`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) section 6, call 8). The release routine is
   [`releases/README.md`](releases/README.md). **What 1.0 holds** (stage D doc 7, call 6): the
   [`owner-review.md`](owner-review.md) backlog worked through; a quicksave of any 1.x build loads in every later
   one; the owner's play to the ending on Windows, Linux x86-64 and ARM64 Linux (the Pi); the macOS build on the
   owner's Mac; Android handhelds with physical controls (the owner's Switch; discussion #291's AYN Odin 2 Portal,
   whose owner offered to test; issue #292). Android phone apps (touch controls) come after 1.0.

6. **The SDL GPU render backend (IDEAS I63).** S1 to S3 merged as PR #302 (2026-11-30;
   [`sdl-gpu-round.md`](sdl-gpu-round.md)), S4 as PR #306 (2026-12-01; the launcher's "Graphics API" box,
   `api=d3d11|d3d12|vulkan`, DIV-0251; [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 2a to 2d). Direct3D 11 stays
   the default. **Left of S4:** the owner's look at the page and at a window under each entry (a drag, F8, borderless,
   minimise, the focus lost, 125 %, vsync), the ending's movie, frame times (4M item 1), and 4M's items 2 (a driver
   forced absent), 4 and 6. The look's grain under Vulkan on the RTX 3060 Ti is left at the owner's word (2026-11-30;
   DIV-0043 not amended). **S5 was never launched as a round; later rounds built its parts** (read 2026-12-14 from the tree and those
   rounds' docs, nothing run again): the build with no Direct3D 11 is the option `BOF3X_D3D11=OFF` (`CMakeLists.txt`,
   the Android round's N0-d); S5a's 5B, the device asked for what is used, is in part the ARM64 round's A3-d (depth clamping declined, depth
   clip on; 5B's format and largest-texture questions were never built, [`macos-round.md`](macos-round.md) 1.1,
   corrected 2026-12-17); 5D and 5E, the MSL row (`src/render/shaders_msl.h`) and the GPU
   probe (`tools/platform_probe/gpu_probe.cpp`), are the macOS round's M0-g (PR #369). Of S5b, the first picture on
   each system, the Pi's is in the ARM64 round (item 4) and Android's in the Android round (item 5); the Mac's is the
   macOS round's wave M2, not launched (wave M1 put the MSL row in the game; nothing drawn). The S4 and S5 round doc's own status line still says "staged and not
   launched"; which of S5's twelve calls the later rounds answered is not checked. Found 2026-12-01 and not re-measured since:
   `quicksave_census.py check` had 783 objects with no rule (not in CI; its rules are behind the tree).

7. **Owed from the merges since `v0.1.0-beta.1`** (each doc's own list is the authority; [`owner-review.md`](owner-review.md)
   has the owner's part):
   - **State by name** (PR #290, [`state-by-name-round.md`](state-by-name-round.md) 4b,
     [`state-by-name-proof.md`](state-by-name-proof.md) 10): the cause of the two title takes (`s100`, `s180`) differing
     on Windows; the 32-bit task census; the owner's eye on F5's question and on the fishing menu's held leave choice
     (DIV-0121's amendment, D439).
   - **The layering and the scene fixes** (PRs #288, #303; [`scene-touchups-1125.md`](scene-touchups-1125.md); DIV-0071
     amended, DIV-0246 withdrawn, DIV-0247, DIV-0041 amended for D284): the owner's eye on the scenes
     (owner-review's sections of 2026-11-25 and 2026-11-29); the ten state-hash routes (not run; DIV-0071 is off in a
     hashed run); a look at 21:9; the skies of kind 0x18's sub-kinds 0x15, 0x44 and 0x61.
   - **A PSP disc's text on a PC install** ([`loc-build-psp.md`](loc-build-psp.md) 12; the last commit of PR #284): the
     owner's play under `en-150` there. Open for the owner: the launcher calls `en-150` "European PlayStation script"
     when the PSP built it; the PSP's English is not offered beside the European disc's (one tag).
   - **The beta.2 hardening proofs** ([`hardening-1123.md`](hardening-1123.md)) left: `BattleFlow_TaskCurrent+0x38` in the
     skip list or the fold for disc-built installs; `AbilityList_ForType` in the `rest_2e` fuzz group's callees; the
     ten routes with smooth motion on; the hosted fuzz with `TownWarp` on.
   - **Smooth motion** (DIV-0230, experimental, off by default; [`frame-interpolation.md`](frame-interpolation.md) 6):
     the owner's play and eye (the row in owner-review's "Decided and built, not yet seen live"), the music by ear
     (IDEAS I68); a ten-route proof of the smooth-motion fixes is not recorded; D426's fix (DIV-0237) wants a run at
     `BOF3X_SPEED` above 1 and under the hosted `BOF3.exe`; the frame doc's item 19 open; the ground
     pairing of PR #300 owes the owner's play.
   - **The solo-character mode** (PRs #240, #277, #299; [`solo-character-proof.md`](solo-character-proof.md) 6e): the
     save editor's Solo champion field not looked at; the harness could not end fight 35 with record 6 or fight 46 with
     record 2; fight 22 and a won bout of fights 18 to 20 argued from the code only.
   - **The New Game round** (PRs #247, #289; [`new-game-round.md`](new-game-round.md) 4g): the owner's play
     (owner-review's section of 2026-11-14) and the PR's list not run by anyone (the 64-bit build in play, smooth motion
     under the state hash, a PSP-only install laid out by the launcher, the new routes in fr-FR / de-DE / en-150, a name
     through `save_convert.py`); no Mednafen reference of the PlayStation's screen (3a M10).
   - **The romhack's behaviours and mods** ([`disc-patch-round.md`](disc-patch-round.md) 6a to 6d and 11,
     [`mods.md`](mods.md) 12): all ten played by the owner under version 1.0; **1.4's rules are not played** (the warp's
     learning, Ally in one of the five areas); the self-tests, the ten routes with the behaviours off and the fuzz on a
     quiet machine (a run with `TownWarp` on and no mod layer stops at the title by design); `DoubleHitSwords` and
     `SmokeSkill`'s encounter side have no automated cover; the owner's word on the leave pose skipped for masters 3, 5
     and 9 ([`camp-masters.md`](camp-masters.md)) and on 6a's four choices; a mod added by itself played, both listed
     mods on together, the mod under `en-150`; D416 parked, D418 open. A new version of a hack: measure it, then a
     `[[patch]]` in `data/mods/known.toml`.
   - **The drawn launcher and `BOF3.exe` out of the player's run** (PRs #266, #267;
     [`launcher-portable.md`](launcher-portable.md) 14, [`exe-retire-round.md`](exe-retire-round.md)): a real key and pad
     on the bind capture (Pause and NumLock after D427's fix); one install made through the Sources page on a screen;
     the save editor used on a save and on a disc-built install; the Jukebox's and the save editor's drivers; the
     release's archives on clean machines and Defender's verdict on the new executable.
   - **The save editor** ([`save-editor.md`](save-editor.md)): the named rows (PR #243) never opened in the window;
     chest positions not checked beside a chest in play; the owner's eye on the two file boxes; the pad does not move
     through its dialog. Its next steps are under "In flight".
   - **The Linux round** ([`linux-round.md`](linux-round.md); PRs #259 to #285): the owner ran the Linux ELF on the
     laptop's desktop (PR #284: D434, D435 fixed) and the ten routes agree with Windows (PR #285). Left: D3, the
     people's checks (tier 1's rows 5, 7 and 9 to 12 under Proton, the native build's checklist by a Linux tester);
     with an AltGr layout and `BOF3X_OFF=KeyboardSdl`, AltGr's log line (DIV-0239's list); D431 (a crash in
     `MoveFileKeep`'s third way leaves a zero-byte slot file); a 64-bit Windows battle on a disc-built install;
     `ffmpeg` in the WSL for the PSP install's effects, voices and logo movie (the owner's).
   - **Smaller:** the save slot's EXP bar
     (PR #235) has no full `BOF3X_SHADOW='*'` run, no state-hash run and no PlayStation twin read; a `table-edit` mod
     added by hand on the Mods tab ([`image-layer-round.md`](image-layer-round.md) 6a); IDEAS I58's next step, EMI patch
     mods; issue #109 (a randomizer): nothing staged, the `table-edit` kind (DIV-0213) the likely base; issue #313
     (achievements): its own entry below.
   - **Achievements (IDEAS I76, issue #313, closed 2026-12-13).** The plan is
     [`achievements-round.md`](achievements-round.md); what is built is in
     [`achievements-recomp.md`](achievements-recomp.md) (Recomp Achievements, Ranked, the boards) and
     [`retroachievements-feasibility.md`](retroachievements-feasibility.md) (RA). **In `main`:** the launcher's
     `achievements=none|retroachievements|recomp` setting (and `both` since 2026-12-22, branch
     `feat/achievements-both`: achievements-round.md 7) and Recomp Achievements' game side (PR #338); every address
     of RA's set 11269 paired to the PC, the RA choice open only for a US-disc build (PR #340); 160 event names, with
     `tools/achievements/list.json` held to them by `check_list.py` in CI, Ranked runs (DIV-0255) and four
     leaderboards (PRs #345, #346); Ranked turns off the extras that change play and the mods of more than text (PR
     #349); RetroAchievements' client in casual mode, with the sign-in on the launcher's page (PR #348); **stage D,
     the notices on the window** (achievements-round.md 5, "D-1 as built" to "D-4 as built"): the queue, the draw
     step on both renderers and the badges fetched during play (PR #359, DIV-0256), the card's drum of the
     PlayStation's bank `BGM013`, silent with no PlayStation bank (PR #361, DIV-0257), and `notices=`, a corner or
     off, behind the Achievements page's **Configure...** (PR #362 by way of #364); all released in
     `v0.4.0-beta.4`. `recomplauncher.json` is in the release (PR #314). **Seen live:** a ranked New Game under
     RecompLauncher sent `fight_won_1`, `fight_won_4`, `fight_won_6` and `chapter_1`, and an unlock showed in
     RecompLauncher (2026-12-09, the owner; achievements-recomp.md 3f); RA unlock 106960 reached the owner's account
     page (2026-12-09; achievements-round.md 4; the other 98 rules have no live proof); in the owner's play of
     2026-12-12 (the 32-bit build, a real account), 194 badges fetched and six unlocks' cards with their badges and
     the sound (achievements-round.md "D-5 as built"). **In `main` since PR #368 (2026-12-14), not released:**
     the hub's "now playing" line (`rl_ach_presence`, DIV-0262, item 0), seen in Test Mode only. **Not run:** a
     quickload's Casual mark, the cheats check (achievements-recomp.md 6); RA's notices on Linux on screen (Android has
     no RA part). **Android under RecompLauncher, 2026-12-17 (the owner's Switch):** `fight_won_3` sent and credited
     in RecompLauncher, but no toast shows over the game (achievements-recomp.md 6; a card of our own is IDEAS I83);
     the `notices=` page looked at on screen, and the setting in play. **Traps:** RA's set is keyed to the US disc, the
     sibling's PSX names to the JP disc (feasibility doc 8a); the CD watchdog's constant must not be 0 (9g); the gift
     shop achievement compares the item name's text bytes (9f).

8. **A player's report.** **When a player files a report:** the template `.github/ISSUE_TEMPLATE/bug-report.md` asks for
   the release's name (the zip's name, or the exe's Properties > Details > Product version, stamped by
   `src/version.rc`), the Sources page's list and the language, the preset, what was done and seen, and the `CRASH n:`
   block from `bof3x.log`; it says in bold not to attach the `bof3x.crash-*.dmp` files (game data,
   [`crash-reporter.md`](crash-reporter.md) 3; CLAUDE.md rule 1) - if one is attached, ask for its removal before
   reading on. A `CRASH` block is read with `tools/crash_report.py` (`--dll` for a stripped release; or
   `llvm-symbolizer` on a layout-identical build of the reported commit); a report on a disc-built install wants the
   install's shape rebuilt in a harness root (the i130 pattern, `D:\bof3x-runs\i130`). Issues #163 (the Gaist's ash,
   D217, fixed by DIV-0186's particle room, PR #167) and #190 (the gene window, not seen since the alphas) are closed;
   a new report of either reopens the reading ([`known-defects.md`](known-defects.md) D217). The owner-review sweep of
   2026-11-08 is a proposal sheet the owner has not answered ([`owner-review-sweep-1108.md`](owner-review-sweep-1108.md):
   40 strikes / 82 keeps / 29 questions; not verified since).

9. **Owed from the rounds before `v0.1.0-beta.1`** (one entry each; the pointer holds the detail; the owner's part is in
   [`owner-review.md`](owner-review.md)):
   - **The ending scenes** (PR #209): `tools/recipes/goodEnding.txt` (the owner's re-recording of 2026-12-05; `myriaFightAndEnding.txt` is retired, its
     fight no longer played as recorded) saves over slot 0 near its end on purpose:
     replay with `--slot0-hold`; at `--speed 8` the roll and the *Fin* disc fall off the recorded frames. `kFinRadius` in
     `scena_sc15.cpp` is the one constant if the owner says "tighter" or "wider".
   - **The FMV decoders** (DIV-0205): a 4:3 fit without a whole multiple is the untried `HALFTONE` path.
   - **The no-fail minigames** (DIV-0188; [`cheats.md`](cheats.md) 7): the next minigame when the owner records its start
     (`BOF3X_RECORD`): the antenna, the ram or the dock's parts menu (the crane and the sailor's tides are left out, the
     owner's call of 2026-11-03). The pattern: read the judgement (a `watch` / `peek` replay finds the subsystem when the
     docs do not), guard it on `Cheats_MinigameNoFail()`, a losing variant of the route seen to go on, the table in
     `cheats.md` 7.
   - **The away day of 2026-10-27** (PR #158): the census routes not reached ([`stp-census.md`](stp-census.md) 6.5: the
     minigames other than fishing want the owner's recordings); the owner's 2026-10-27 lines in owner-review.
   - **The ledger-fields round** (PRs #162, #164; [`ledger-fields-round.md`](ledger-fields-round.md)): the owner's eye on
     the Preset page at 200 % scale; the ten `Toward: none` entries that want a twin read (section 3's "as run"); the
     fixture TSVs under `tools/launcher_host/` not checked in CI; the `BOF3X_OFF=` log line cut at about 1 KB; which
     sound name makes `0x7DE000` vary.
   - **The relocatable-image round** (PR #168; [`relocatable-image-round.md`](relocatable-image-round.md) 5): the two
     sub-word reads not proven and the 729 not read (question 3); the exit trace's stack scan in `bof3x.exe`.
   - **The spell sweep and the boss sweep** ([`spell-sweep.md`](spell-sweep.md), [`boss-sweep.md`](boss-sweep.md)): the
     owner's eye on Super Combo's prompts under a Latin layer on the PC install, the French disc's own first text, the
     green popup over Ryu reading 543 where Raise Dead leaves 250, Ammonia leaving status `0x2000` with HP 1, Ward's
     tilts; the boss sweep's calls (its 7.9); fight 35's US-disc and PSP runs. Not reached: the stallion route's first
     fight; by-kind runs on a PSP install; a PSP-JP install; a disc-built install's play of the twelve rows the twin
     read placed.
   - **Issue #149's Bone Dance and cart** (PR #151, DIV-0182): the owner's play of both.
   - **The every-door sweep** (PR #147; [`door-sweep.md`](door-sweep.md)): run it with `abc_run.py prepare --set
     us-disc`, then `door_sweep.py run --set us-disc` (a scratch `--installs` with `discs` at `D:/bof3x-runs/discs`),
     about 43 minutes an install at `--speed 4`. Open: (a) area 135's marker when a save starts in zone 6 or 7
     (DIV-0180); (b) the owner's saves for area 54 (the rocket route) and area 104 (key item 0xA), and their reading of
     area 122; (c) a whole-sweep re-run with the taps; (d) other donors for the indirect links, and the `eu` set's
     installs (`--confirm` cross); (e) a walking form.
   - **Issues #142 and #143** (PRs #145, #148; DIV-0181 / D360): the owner's eye on the Dauna Mine exchange; a
     state-hash run (render-only; expected identical); the hosted all-original replay of `minecartToZombieDragon`
     crashes at frame 742, so that route has no original side. #143: ask the reporter whether Garr was in front, or
     whether a battle, menu or save came between the pushes.
   - **A disc-built install's exits** (issues #130 / #134 / #139; [`exe-import-engine.md`](exe-import-engine.md) 7.8 to
     7.11): a camp-diary save loads into area 62 on the PC install and into camp area 90, then the world map, on the
     disc-built one; the owner's thought: the area-read logic of a load may differ between releases. Start from the
     save's area word and what reads it on each install.
   - **Issue #121's lift stall** (PR #135, DIV-0158 / D357, DIV-0178 / D358): the owner's play with the floor, a look at
     the flash, the reporter's confirmation.
   - **The sound layer** (PRs #117, #122; signed off 2026-11-11): the two calls D350 and D344 in owner-review; D340 held
     with its measurement. **The PC already carries two US fixes**, so "the PC follows the JP" is not to be assumed per
     function (`D:/bof3x-runs/frost/records_audit/REPORT.md`, private).
   - **The wide-ring round** (PR #104; [`wide-ring-round.md`](wide-ring-round.md) 6, 9): the owner's play of each change;
     left open by design: D292's kind 0x8D first frames, area 19's camera-out, the D300 rule's broadening.
   - **The typed-data round** (PR #100; [`typed-data-stage-c.md`](typed-data-stage-c.md)): IDEAS I49. **The method that
     held:** `tools/codegen_same.py` against a baseline build of the base commit after every batch, `0 differ`; after
     every typing pass a read-only family audit by other agents, because the gate cannot see a pointer typed as the
     wrong struct; a new pass builds its own baseline worktree.
   - **The PlayStation verdict pass** (PRs #115, #116, #123; [`twin-pairs-check.md`](twin-pairs-check.md)): `docs/effect_1e.md`
     and `install-gap-pairs.md` still cite `0x801DA068` (the function before the twin). Maps and bundles:
     `D:/bof3x-runs/frost/` (`map`, `pilot`, `verdicts`); private notes in `docs/gitIgnored/`.
   - **The exe-gap round** (PR #176; [`exe-gap-round.md`](exe-gap-round.md) 4a, 7): 9 gap rows pending (the FR / DE
     music-player labels, the owner's open question); the owner's listen to the loss tune and the PAL banks on a
     European disc-only install; the eye on DIV-0195's regional boxes and on the empty save slot.
   - **The 64-bit build round** (PRs #183, #187, #207; [`x64-build-round.md`](x64-build-round.md)): the audit is
     `tools/width_census.py --list width_if|low32|handle_array|ptr_overlay` (`--check` in CI); the first non-x86 target
     is items 3 and 4.
   - **The source-layout round and I60** (PRs #214, #217; [`source-layout-round.md`](source-layout-round.md) 5, 7c): the
     owner's eye on the reading row, which no route covers. Left of I60: the self-tests written in a file of ours (with
     I61), five files whose arming runs before their self-test, the six `<group>_ours.cpp` names, the mover's
     reconciliation (B5's `df5c19ce`, `cff3a6a0`, `984b1478` and B2's `35518a3e`, `2e28ee7d`, `25f8d0eb` were lost at
     the merges and none applies as a patch), I48's comments (stage E).
   - **The ultrawide round's own** ([`ultrawide-round.md`](ultrawide-round.md) 5b): the six `# save` headers D298 names;
     the band census's two follow-ups (D299); a log line for case zero's north steps; a `gameover` hash for D285; the
     four CPU readers of the grab (D297); `inject_all.cpp`'s comments ([`ultrawide-slides.md`](ultrawide-slides.md) 9).
   - **No owner needed:** the all-calls tracer stalls a hosted run before any recipe frame (D276,
     [`hidden-start-scan.md`](hidden-start-scan.md) 8: bisect the DLL); the JP world map's camera (D281); groups 17
     and 18 from PSP-EU and ja-JP ([`labels-1013.md`](labels-1013.md) 7); the `_pre1013` entry lists in `analysis/`;
     D270's look, D285 not traced, D287; [`exe-import-engine.md`](exe-import-engine.md) 5's remainder;
     [`cache-read.md`](cache-read.md) 10; the music's long-fade row ([`music-open-ends.md`](music-open-ends.md) 4) and
     `SsUtKeyOnV`; the loop rows `084`, `109`, `130` ([`wav-dump.md`](wav-dump.md) 5); the exe's remaining Chinese
     ([`exe-chinese-remaining.md`](exe-chinese-remaining.md) 3 and 7).
   - **The follow-up of disc-only and PSP polish**: D256's framing, a look at a PSP-EU title capture (owner-review, the
     PSP-only round's "Still open").
   - **The reading-row round** (PR #106; [`reading-row-round.md`](reading-row-round.md)): the owner's calls (the
     next-page arrow at a timed stop; D332, English over Japanese); the owner's play of the sheets' scenes
     (owner-review 2026-10-22); **the owner's read of the readings sheet** ([`readings-audit.md`](readings-audit.md);
     its root `rr_audit` is gone and not in the archive, checked 2026-12-30, so the sheet must be made again), then a
     multi-token rule in the builder; the gap only if the
     owner reads it otherwise in play. **Release gate:** SudachiPy and its dictionary are not bundled
     (`tools/make_release.py` `NOT_BUNDLED`), so a player's `setup` with the furigana mod stops loudly until
     `data/furigana/lexicon.toml` lands or the owner decides to bundle (about 70 MB): do not release the mod zip as
     playable before one of the two.
   - **The PSP's Peco level table is a repair, not a rebalance** (read 2026-10-16): DIV-0104 / DIV-0111 call roster index
     6's 249 differing `Char_ExpTable` bytes a PSP balance change; decoded row by row they are one row inserted. To do:
     (a) the owner decides whether it becomes a Sensible-tier repair on every install; (b) reword those entries; (c)
     name the six gain stats; (d) see Peco 97 -> 99 in play.
   - **Signing:** submit the binaries' hashes as false positives to Microsoft and Avira; pin jsign's jar by hash
     ([`releases/README.md`](releases/README.md) "Signing"; it is pinned by version today). Not known to be done.
   - **Small, left over:** [`round-14-cleanup.md`](round-14-cleanup.md) 4's last paragraph; the 61 run-time raw calls
     ([`round-13-cleanup.md`](round-13-cleanup.md) 1.3); E2E's 19 unreachable names
     ([`round-13-review.md`](round-13-review.md) 3); the PSP's eleven map-band changes; Capcom's type-1 routine;
     DIV-0041's terrain margin at the bridge's edge cells; `Sprite_FlashClut`'s row mask; seven older hosts in
     `entries_logic.txt`; `importer.py verify`'s `opt/area4-walls` note on a US-only cache; `dragonMenu`'s frame 720.

**Older open items** (one line each; the pointer holds the detail):

- **The owner's older checks** (move to `owner-review.md`): DIV-0063 in game; the compass needle (DIV-0044) and the
  sky's bands (DIV-0041); the wide game over in a fight, the trees at the field's edges, a held pad input across a
  video's start (DIV-0066); the Config screen under an overlay; French, German and Japanese in game; DIV-0064's
  labels; [`USER_CHECKS.md`](USER_CHECKS.md)'s list. The button round's contact sheets: their root was deleted
  2026-10-21, so re-prepare one under `C:\Users\kerok\bof3x-runs\` and regenerate them (`button-routes.md`'s commands)
  before the owner's check.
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
  build: `cmake --preset x86_64 && cmake --build build-x86_64` (exe host only; the players' default since the
  owner's call of 2026-12-13, since PR #368 the release's `-win-x64.zip` beside the 32-bit
  `-win-x86.zip`, item 0;
  [`x64-build-round.md`](x64-build-round.md)). Since stage D (item 1) both 64-bit presets build the based image
  ([`based-image-design.md`](based-image-design.md)); `x86_64-based` and `linux-x86_64-based` are gone, and a 64-bit
  tree configured with `BOF3X_BASED` OFF is refused. The Linux ELF: `linux-x86_64`, in the WSL or on the laptop
  ([`linux-round.md`](linux-round.md)).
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
  <main>/bof3 --launcher <copy>/bof3x-launcher.exe` with `BOF3X_STATEHASH`, then `statehash.py check <pair A> <pair B> <run>`
  ([`abc-sweep-1012.md`](abc-sweep-1012.md) 6 is a worked example). **The current references** are under the
  179-range skip list: `cn_<route>_orig7` / `_orig7b` (Capcom's side, hosted, 32 bits, on `<main checkout>\bof3`) and
  `_o7w32` / `_o7w64` (ours, the exe host at both widths, on the `orig6` install with `BOF3X_SCALE=2`)
  ([`state-by-name-proof.md`](state-by-name-proof.md) 10.5; `orig6`, the install any machine can rebuild, is
  [`state-hash.md`](state-hash.md) 6). They stage the save list: a change of the saves in `bof3\` makes the `orig7`
  pair stale. Record or check only on a quiet machine. A build is also compared by `statehash.py diff` against a run
  of its base. Open from the `orig3` reading: which of the button round's glyph changes moves `masterAndManillo`'s
  pages, and `Sound_Banks`' heap pointers on whelpBoss (a skip-list candidate).
  **With the next recording of the pairs (the owner's ask, 2026-12-15): the frame times and the music's
  numbers, to compare builds and releases.** Set `BOF3X_FPS_LOG=2` and `BOF3X_MUSIC_META=1` on our side's runs
  (`_o7w32` / `_o7w64`'s successors, and a Linux machine's), copy each route's `bof3x.log` beside its hash before
  the next route overwrites it, and keep per route `python tools/frame_times.py <log>`'s head (mean, 1% low, 0.1%
  low, longest; engine and presented) and `python tools/music_meta.py <log> --tsv` (each music start's track,
  resume sample and level, the level of its first 50 ms and last 10 ms, its largest gain step). `music_meta.py
  A.log B.log` compares two runs: the track and levels equal, a resume's sample within 4,096 (`--samples`; it is
  the device's heard position at the halt, so it moves by a device period between runs and by far more on a
  slower machine), the decibel readings within 6 dB. From the first Linux runs (the laptop's 40 and the Pi's 20,
  commit `6c45397e`, 2026-12-15; their files are on those machines, `~/bof3x-runs/refs/linux-pr374/` on the
  laptop): the readings at a fade's ends (`head_peak`, `tail_peak`) moved by more than 6 dB between two runs of
  one build on four routes of ten, so a difference there alone is the clock's, not a change. What to
  know first: (1) the `frame` line is written by our `WinMain`, so Capcom's side (`--original "*,-Game_Clock"`)
  has none, and its pace is not the game's anyway (Traps, the all-original run); the `music_meta` lines are the
  device's, ours on both sides (DIV-0201). (2) Frame times are the machine's as well as the build's: compare runs
  of one machine, quiet, the window in front. (3) The numbers hold none of the game's sound and may be committed.
  The mix itself (`BOF3X_MIX_PCM=<file>`) is for a hunt: two runs' mixes are never the same samples, and a `.pcm`
  is the game's sound - under `D:\bof3x-runs`, never in the repo (rule 1). (4) Open from the first table
  (two attract runs, 2026-12-15): the play cut by a `Music_Play` in the same frame (DIV-0250's case; the demo's
  track 6 at frame 4031) stops with a last 10 ms at -13 dB under a level of -84 dB - the old buffer is released
  before its level's ramp has moved. Not heard as a fault by the owner at a battle's start; not looked into.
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

- **Open pull requests (2026-12-14, `gh pr list`):** none.
- **Branches with patches not in `main`** (`git cherry origin/main <branch>` over every local branch and every branch
  on `origin`, 2026-12-14; the DCO rewrite makes an ancestry check useless, Traps): `recomplauncher/round` with its lanes (`rl/*`) and `macos/m0-work` were in this list when it was written; both
  merged the same day as PRs #368 and #369 (the list was not run again after the merges); on `origin`, `arm64/pi-taskstack` (one commit, the Pi's own task-switch
  probe; not merged: the round kept A1-t's rewrite of the same file); local only: `gameplay/angel-tower-skip` (one
  commit, 2026-10-27, the Angel Tower skip measured and unexplained, IDEAS I32 P1; held, not for merge),
  `macos/m1` (on `origin`; wave M1 of the macOS round, 2026-12-17) with its unit branches `macos/m1-o`, `-c`, `-a`,
  `-h`, `-r`, `-l` (local, all merged into `macos/m1`), `macos/m1-gates` (the gate's, local) and `macos/m1-docs` (the wave's docs,
  local);
  `docs/linux-laptop-catalog` (one commit, 2026-11-26, what only the Linux laptop can run; unpushed on purpose,
  offered when Linux checks come up), `render/vulkan-toggle-v0` (one commit, 2026-11-18, the V0 probe of DXVK
  against Microsoft's Direct3D 11 on Windows). Every other branch has nothing outside `main`, the branches of PRs
  #356 to #367 included. `docs/idea-android` and `docs/idea-android-switch` were deleted from `origin` on 2026-12-06
  at the owner's word; IDEAS I75's device note keeps what they said. Branches that live only on the Linux laptop or
  the Pi are not verified from the desktop.
- **Worktrees:** `git worktree list` holds 20 on 2026-12-14, the main checkout included (120 on 2026-12-11; the
  merged rounds' worktrees are gone, and when is not recorded here). Beside the main checkout: the RecompLauncher
  round's lanes, its gate and this pass under `.claude\worktrees\rl-*`, with `D:\bof3x-runs\rl0\gate\base` and
  `D:\bof3x-runs\rl0\l2p\base` (detached at `726dc3fa` and `1266f191`); `.claude\worktrees\ach-round`,
  `memory-sort`, `notice-setting` and `rl-settings` on branches merged since; `D:\bof3x-runs\macos\m0` on
  `macos/m0-work`; `D:\bof3x-runs\lxcat` on `docs/linux-laptop-catalog`. The scratch roots under `D:\bof3x-runs\`
  and `C:\Users\kerok\bof3x-runs\` are game-derived and the owner's to delete; `D:\bof3x-runs\discs` (the seven
  discs extracted), `i130`, `orig6` and `frost` are kept.
- **The run folders were cleaned up on 2026-12-28.** `C:\b3g` and `C:\b3p` are gone, with no file kept. What was worth keeping of `C:\Users\kerok\bof3x-runs`
  and `D:\bof3x-runs` (6,089 files: scripts and notes not in git, saves, memory cards, the sound references, crash and
  device evidence, comparison sheets) is on the desktop only, in the main checkout's `archive\run-folders-2026-12-28\`,
  gitignored because it holds game data. Old paths keep their shape there: `D:\bof3x-runs\x87\a.py` is
  `D\bof3x-runs\x87\a.py` under that folder. `MANIFEST.tsv` lists every file with its old path: search it before you
  call a run file a doc cites lost. Installs, caches, builds, frame captures and logs were not kept. Still in place on
  `D:\bof3x-runs` (2026-12-30): `discs`, `dodai` (D452), `frost`, `i130`, `lxcat` and `orig6`.
- **The save editor's next steps** (talked about 2026-11-10; [`save-editor.md`](save-editor.md),
  [`save-editor-spec.md`](save-editor-spec.md) 16): the knowledge map for the link lists (IDEAS I58); names still
  missing or doubtful (72 of 200 areas had no name on 2026-11-10, before PR #287 named 40 more; rows of
  `data/save-names.tsv`); entrances beyond doors (the 357 scripted arrivals); the faerie village and Options out of the
  advanced box; the spec's later stages (creation from nothing, story points); DexDrive `.gme` and single-save files;
  EU, FR and DE card names for a new save. `tools/recipe_saves/README.md` says `ammoniteBoss.DAT` is in area 134; the
  save holds 137.
- **Other sessions work in the main checkout**: check `git status` and the branch before a commit there, and never
  build in `build/` while its game runs.

Local only, gitignored, worth keeping:

- `bof3/BOF3.CFG`, `build/bof3x.ini` (the owner's; do not edit); the owner's saves `bof3/BISLPS*.DAT`; **the
  recipes' saves are `tools/recipe_saves/*.DAT`** ([`input-script.md`](input-script.md) §1a).
- `analysis/statehash/` - the route pairs (`orig7` / `orig7b`, `o7w32` / `o7w64`, `orig5`, and the older `_orig4` / `_orig3` / `_orig2`), the overlay pairs
  `en_<route>_sh3a` / `_sh3b`, `attract_r14_orig*`; the `orig6` install is `D:\bof3x-runs\orig6\home`;
  `analysis/calltrace/`; `analysis/attract/orig_a.tsv`; `analysis/memdump/clutref_*`.
- `analysis/cache/pc-plus-us`; `bof3/DAT/<tag>.*.DAT`; `analysis/font/`; `analysis/shots/` - every capture and sheet
  sent to the owner.
- `CDImage/` - the owner's PSX discs (USA, Europe, Japan, Germany, France; also a Japanese demo disc) and two PSP
  images, zipped. Never commit.

## Traps already paid for

_One line each, with a pointer. Add when something costs more than an hour. The methods and traps moved out of
session notes on 2026-12-11 (PR #358) are [`session-practice.md`](session-practice.md), which points back here where a
trap is already listed._

- **A unit that adds a cast runs `width_census.py --check` before its push** (2026-12-03, PR #316's comments): WC2-s
  added three census rows and the merge failed the check; `reloc_census.py --check` failed on the round tip the same
  way. Regenerate the censuses on the merged tree.
- **A stage C record lives in PR comments until someone writes it down** (2026-12-04, stage D doc 1.1): a round run
  across two machines in one draft PR leaves the doc at "staged". Write each "as run" into the round doc before the
  merge.
- **The cut of a release** (2026-11-08..28, [`releases/README.md`](releases/README.md)): a release note never claims
  more than STATUS; the `latest` pre-release is never GitHub's latest; test the upgrade with the draft's signed zip,
  not a local build (Defender); a quicksave's portability is what the notes say it is, no more.
- **A proof run wants the machine quiet as well as hands-off** (2026-11-12, the image-layer round): a state-hash chain
  run while build agents compiled gave five false differences. Since D420's fix (PR #249) a recipe clears the real
  keyboard's bytes and a hashed run draws every frame, so typing no longer moves the hash; a compiler beside it still
  can.
- **Layers built before DIV-0148 carry no staff roll, and a language built before 2026-11-11 has no card-name chunk**:
  rebuild a language (`importer.py build`, or `loc_build.py all --discs` for an install's `DAT\<tag>.*.DAT`) before
  comparing one.
- **A recipe regeneration needs a `data_diff.py run` with the seven discs** before CI passes
  ([`data-diff.md`](data-diff.md) 5).
- **A fresh `psx_pair.py propagate` brings back the retired pairs**: run `check --retire` after it
  ([`twin-pairs-check.md`](twin-pairs-check.md)).
- **A full `exe_twins.py` survey re-run brings a pass-2 drift** of the maps made on 2026-10-08 that wants its own read
  before anyone regenerates `exe_maps/` in full ([`install-gap-labels.md`](install-gap-labels.md) 9.2).
- **A door reached from a plain cell acts on the last place a link armed** (DIV-0191): arm in the step hook; the map's
  corners are the mesh, not the paint; check the object list before the cells. `tools/cell_peek.py` reads a running
  game's cells around the leader.
- **A map's spare palette rows feed the compass and the place plate** (DIV-0204): the ring's colours go at palette
  14's tail, checked zero before each lay.
- **The ledger's switches** ([`ledger-fields-round.md`](ledger-fields-round.md)): an empty `ini:opt=` means the key set
  to empty, not unset (DIV-0110..0113); a preset never turns an entry on; a `Languages:` other than `any` is skipped by
  a preset when the chosen language is not listed; the hosted fuzz's rows assume their switch on (D396), so a fuzz run
  keeps every code name on.
- **The relocatable image** ([`relocatable-image-round.md`](relocatable-image-round.md)): `Code(Code(x))` compiles; a
  word read from game memory is already a place (`CodePlace` passes it, `Img` must not be applied);
  `tools/reloc_bare.py --check` lists a new bare address - place it, or regenerate the list if it is a name.
  `BOF3X_IMAGEBASE=0xA00000` takes `bof3x-A00000.exe` through `bof3x-launcher-dev.exe`.
- **The 64-bit round** ([`x64-build-round.md`](x64-build-round.md)): a quit-ended recipe copy must lose the recipe's own
  `end` line or the quit never runs; a moved run's hash wants the `0x400000` side recorded with
  `BOF3X_STATEHASH_FOLD=<base>`; the hosted `BOF3X_SHADOW='*'` suite takes about forty minutes - count its log's lines a
  minute apart before calling it hung.
- **The source-layout round** ([`source-layout-round.md`](source-layout-round.md)): a check that asks `IsEnabled`
  belongs after the bind it tests, in the file that binds it (`InjectReport` stops the game otherwise); an agent's
  zero-context `git apply --cached` lands hunks lines off (gate per commit, or squash); after each merge prune the
  exception rows the gate calls unused; a loop that deletes stale objects must name the target's object directory; a
  build directory that saw files in their old place keeps their objects (delete them before gating); a whole-file move
  changes `__FILE__` and a deleted include line changes `__LINE__`, both code on x86_64; a here-document passed to
  `python -` loses a level of backslashes on this machine; the census files key by path; the git stash list is shared
  by every worktree (no stash); `git commit --amend` loses the trailer; shadow suites of several builds on one game
  folder collide; an exception table or a static local follows its function.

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
  (the round's `dolphin_fix.txt` was one; its root `r_ruby` is gone and not in the archive, checked 2026-12-30). Never
  change `tools/recipes/` for it.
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
  their replacements (the current references are `orig7` / `orig7b` and `o7w32` / `o7w64`, "How to run things").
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

- **The owner:** proof 5 of the Android round (item 5); the RecompLauncher round's proofs on the owner's machines
  (RecompLauncher on Windows, and the save door against the real RecompLauncher on the Switch) and its open calls
  (item 0); the calls the x87 round left (item 3: the harness's random stream);
  [`owner-review.md`](owner-review.md) - its sections from
  the newest, then the older eye, ear and play checks and open calls; 1.0 needs that backlog worked through.
- **frost (raulcorreia7):** the Linux round's people's checks on his machine (D3: tier 1's rows 5, 7 and 9 to 12 under
  Proton, [`linux-round.md`](linux-round.md) 2c).
- **Testers:** discussion #291's AYN Odin 2 Portal owner for the Android handheld (item 5); the owner's own Mac for macOS
  (item 5).
- **RecompLauncher's author:** nothing at present. The save door's protocol was read from RecompLauncher's client code
  for the facts, and its signing certificate measured from its release APK (2026-12-14,
  [`android-save-door.md`](android-save-door.md) 1 and 4); what their own door does is left unread (its section 6).
- **TheRealBiggs** - not yet contacted ([`STATUS.md`](STATUS.md) obligations).
