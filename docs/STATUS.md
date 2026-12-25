# Status

**Status:** IN PROGRESS (2026-12-14, a truth pass written at the branch `recomplauncher/round` `64ad7221`; **since then that branch merged as PR #368 and `macos/m0-work` as PR #369, so `main` is `017817a6`** (`git ls-remote origin main`, 2026-12-14). **What the RecompLauncher round adds is in `main` and not released**; its paragraph is the first below. No pull request is open (`gh pr list`, 2026-12-14). Since the last pass (`main` `7c8a2348`, PR #355, 2026-12-11) `main` took PRs #356 to #367 (the list under "Merged 2026-12-11..14" below): **achievements' stage D**, the notices on the game's window with their badges, their sound and a setting for their corner (PRs #359, #361, and #362 and #363 by way of #364; DIV-0256, DIV-0257); **the Config screen's QoL and Cheat pages** and seven settings rows on RecompLauncher's page (PR #360; DIV-0258); and docs: the session notes moved out of one machine's memory (PR #358), the ROM Editor 2.2a reading and the data-map proposal (PR #365, IDEAS I80), the macOS round and the RecompLauncher round staged (PRs #366, #367). Issue #313 (achievements) closed on 2026-12-13; the open issues are #109 and #292 (`gh issue list`, 2026-12-14). **The game runs on the owner's Switch (LineageOS, Android 15, arm64)**, and the owner installed and played it through RecompLauncher there and on the Linux laptop on 2026-12-09; proof 5 of the Android round, the owner's play against its list ([`android-round.md`](android-round.md) 15.2), is not recorded, so that round is not closed. **The game runs on the owner's Raspberry Pi 4 (aarch64 Linux, the SDL GPU backend) and its ten state-hash routes equal the x86-64 Linux references, `shop`'s jingle window apart** ([`arm64-linux-round.md`](arm64-linux-round.md) 3). **Releases**, all pre-releases (`gh release list`, 2026-12-14): `v0.1.0-beta.1` on 2026-11-08 from `44fd3204`, `v0.1.0-beta.2` on 2026-11-24 from `37325426` (the PR #286 merge), `v0.1.1-beta.2` on 2026-11-28 from `f19e7cd4` (the PR #297 merge), `v0.3.0-beta.3` on 2026-12-10 from `402ee11e` (the PR #351 merge; notes [`releases/v0.3.0-beta.3.md`](releases/v0.3.0-beta.3.md)), `v0.3.1-beta.3` on 2026-12-10, a fix release (beta.3's 64-bit builds stopped at the start with a wide picture; PR #354; notes [`releases/v0.3.1-beta.3.md`](releases/v0.3.1-beta.3.md)), and **`v0.4.0-beta.4`** on 2026-12-13 from `f9cb20c3` (the PR #364 merge; notes [`releases/v0.4.0-beta.4.md`](releases/v0.4.0-beta.4.md): the notices, the Config pages, the settings rows on RecompLauncher's page). Release run 48455381930 of `v0.3.0-beta.3` passed every job and proved R3; run 49075898884 of `v0.4.0-beta.4` passed every job (both Windows widths, both Linux tarballs, the APK; `gh run view`, 2026-12-14). The notes for `v0.1.2-beta.2` merged as PR #304 but that tag was never made; its fixes went out in beta.3. On Android the app's own first screen still does the setup. **Next** (the owner's call 14 of the RecompLauncher round, 2026-12-13): that round goes out in a 0.4.1 release, which is not cut; the native macOS build waits for 1.0 ([`macos-round.md`](macos-round.md), staged; its wave M0 ran on the branch `macos/m0-work`, and its wave M1 on 2026-12-17 on the branch `macos/m1`, below). The state-hash references: `orig6` (2026-11-24, any machine can rebuild it) and, under the 179-range list of 2026-11-26, `orig7` / `orig7b` with `o7w32` / `o7w64`, [`state-hash.md`](state-hash.md) 4 and 6; the x87 round's end pass compared against stage D's references (`D:\bof3x-runs\sd\refs\`, [`x87-yield-round.md`](x87-yield-round.md) 8.13). Before this pass the header read 2026-12-11, `main` `7c8a2348`.)

Where the project actually is, what is in flight, and what is blocked.
[`PLAN.md`](PLAN.md) says what we intend to do and why; this file says what is
true today. When they disagree, this one is right and `PLAN.md` needs updating.

## Where we are

**`v0.6.4-beta.6`, 2026-12-25 (PR #413; not tagged, not published).** A fix release for Android (the owner): the picture fills the screen, because integer scaling is off by default in the app (issue 412, an Odin 2 Portal; DIV-0042 as amended; [`releases/v0.6.4-beta.6.md`](releases/v0.6.4-beta.6.md)). Checked in the emulator at 1920 x 1080; not tried on a phone or an Odin.

**The picture's shape changes during play, 2026-12-24 (branch `feat/live-picture-shape`, in `v0.6.3-beta.6` by way of PR #410; DIV-0041 and DIV-0258 amended; [`live-picture-shape.md`](live-picture-shape.md)).** The Config screen's QoL page has a Screen row, 4:3, 16:10, 16:9 or 21:9, on every platform (issue 409, an Android player's). It and the Cheat page's EXP, Zenny and Faerie rows scroll between two arrows, and those three now take each number from 0 to 10, less what the mods refuse. Its section 5 says what was checked; not on a real phone, and the owner has not played it.

**`v0.6.3-beta.6`, 2026-12-24 (merged as PR #410; published 2026-12-25 UTC).** A small release (the owner), with the picture's shape above and a fix for controllers: the game reads every connected controller as one, where it read only the first (DIV-0050 as amended; [`releases/v0.6.3-beta.6.md`](releases/v0.6.3-beta.6.md)). A player's report of a Steam Controller on a docked Steam Deck. The owner played with two controllers on Windows, one of them through Steam Link. Not tried on a Steam Deck.

**`v0.6.2-beta.6`, 2026-12-23 (merged as PR #408; published 2026-12-23).** A fix release for Android (the owner): the game no longer asks the GPU for four optional features it does not use, one of which no Mali-G57 has (issue 407; [`android-round.md`](android-round.md) section 16, [`releases/v0.6.2-beta.6.md`](releases/v0.6.2-beta.6.md)). Not tried on a Mali device.

**`v0.6.1-beta.6`, 2026-12-22 (merged as PR #406; published 2026-12-22).** A small release after beta.6 (the owner): the Cheats groups and issue 404's cheats, and both achievement services at once ([`releases/v0.6.1-beta.6.md`](releases/v0.6.1-beta.6.md)). The release's downloads are tried again when a site is busy. **On a Mac, the owner installed the game from RecompLauncher, downloaded a cloud save and loaded it (the owner, 2026-12-22).**

**The launcher's Cheats groups, 2026-12-22 (merged as PR #405, 2026-12-22; [`cheats.md`](cheats.md), "The launcher's page").** The Cheats sub-tab lists five groups, each with a Configure... button that opens its cheats in place of the tabs; Page 1 to Page 3 are gone. The no-fail switch is five now, one for each minigame (DIV-0188 amended; an older `cheat.no_fail=1` is still all five), and **one hit defeats Zig** in Beyd's duel (DIV-0267), the race against the tides has no time limit (DIV-0268) and the ship's engine never overheats (DIV-0269): the first three of issue 404's cheats. The rest followed the same day: no HP loss in battle (not in the two fights that must be lost), no AP cost, items that do not run out, no random battles, masters that teach at once (DIV-0270 to DIV-0274), and a **Triggered cheats** group with a key and a pad button for each cheat that acts once: restore HP and AP, catch the fish (DIV-0275). Seen in the harness, but not a talk with a master, an item used in battle or the Garr fight that must be lost; not yet played by the owner.

**Both achievement services at once, 2026-12-22 (merged as PR #402, 2026-12-22; [`achievements-round.md`](achievements-round.md) section 7).** The launcher's Achievements page has boxes in place of radio buttons, and `achievements=both` runs RetroAchievements and Recomp Achievements side by side. Checked with stand-ins for both services; not yet with a signed-in account and the real RecompLauncher.

**The macOS app and `v0.6.0-beta.6`, 2026-12-20 (merged as PR #400; published 2026-12-21).** The owner asked for one more beta with the Mac in it, to get players' reports on the Mac install and on RecompLauncher there; it replaces "the native macOS build waits for 1.0". Wave M3's package, install and CI units are built ([`macos-round.md`](macos-round.md) "Wave M3 as run"): `make_release.py --macos` writes `bof3x-<tag>-macos-arm64.zip`, `bof3x.app` with a Python of its own, signed ad hoc. **Not done:** proofs 1, 3, 4 and 7. An install from RecompLauncher and a cloud save on a Mac are confirmed (the owner, 2026-12-22).

**Auto Text, 2026-12-16 (branch `feat/auto-text`, off `feat/esc-and-american-text`, not merged; DIV-0265).** A text box can go on without a button: 32, 16 or 0 frames at each prompt (the owner, 2026-12-19; 48, 32 and 16 before), never at a choice. Off by default; the launcher's Mods, Extras, the Config screen's QoL page, and F2 in play. The entry says what was checked; the owner has not played it.

**The RecompLauncher round, 2026-12-13..14 (staged as PR #367; run on the branch `recomplauncher/round` off `main` `726dc3fa`, five lanes merged, tip `64ad7221`; merged to `main` as PR #368 on 2026-12-14, not released; for a 0.4.1 release that is not cut; [`recomplauncher-round.md`](recomplauncher-round.md) "L0-n as run" to "L2-m and L2-a as run").** Worked on the desktop, with RecompLauncher 0.95.0-beta.2 in the WSL's Bazzite userspace for the Linux checks. **Wave L0** read and measured: the store takes our Windows build by its pattern `bof3x-*-win-x64.zip`, not by the words in the names (L0-n); RecompLauncher's live schema and the `system` values (L0-m); every file the launcher, the importer and the game write (L0-w); the file in RecompLauncher's Developer tab on Linux, its rows, the wait and code 3 ([`recomplauncher.md`](recomplauncher.md) 5); the inputs on Linux (L0-i); and the save door's protocol from RecompLauncher's client code, read for the facts at the owner's word, their GPL-3.0 door not opened ([`android-save-door.md`](android-save-door.md)). **Wave L1:** the 64-bit Windows zip is the players' default (the owner's call 2) and the 32-bit zip is `bof3x-<v>-win-x86.zip`, for compatibility and for developers; `release.yml` deletes the two old 32-bit names from `latest` (not run on GitHub); `recomplauncher.json` gains `system`, `retroachievements` and `looks` (`allowed: false`), and `saves` is the saves alone (`BISLPS0*.DAT`); `tools/recomplauncher_check.py` holds the file to RecompLauncher's own schema (a pinned commit and hash, the schema not in the tree) in `checks.yml`; the README has the "Get it on RecompLauncher" badge. No ledger entry for L1. **Wave L2:** `bof3x-launcher --prepare --copy=<path>`, the setup step with no window, with `inputs`, `prepare` and exit codes 20 to 25 in the file (DIV-0260): on Windows a US disc's `.cue` built an empty home in 107 s and a second run said "Already built"; under RecompLauncher on Linux the same disc set up from RecompLauncher's own screen in 79 s, and the game's page showed "Full Support". Big Picture (DIV-0261): under `RECOMPLAUNCHER_MODE=bigpicture` no window of ours opens when the install is ready, and the run is full screen; seen with the variables set by hand, not under RecompLauncher's own Big Picture; a first setup or a rebuild from it still needs a keyboard and a mouse. The "now playing" line (DIV-0262): `Chapter <n> - Ryu level <l>`, with ` - Ranked run` in a ranked run, seen in the SDK's Test Mode on four recipes, the state hash of `combat_exp` unchanged; not seen on a profile. **The Android save door** (DIV-0259): a provider of ours that serves `BISLPS00.DAT` to `BISLPS0F.DAT` to RecompLauncher alone, built from the description by an agent that read none of RecompLauncher's code, and tested on the emulators at API 35, 29 and 26 with a test caller of ours; **it has not met the real RecompLauncher**, which is the round's proof 5 on the owner's Switch. The home's move to RecompLauncher's `{data}` folder (L2-h) is dropped from this round: by L0-w's census it is the macOS round's. Defaults built without the owner's answer, each reversible: Big Picture skipping our window, the line's words, `looks.allowed: false`, the README badge, no Android TV (L1's and L2-m/L2-a's "calls" passages). **The gate on the merged tip** (the round doc's section of that name): both Windows widths, the Linux ELF and the Android APKs build; CI's 34 python steps pass; of 1,162 i686 objects against `main` 9 differ, none the game's; the hosted and exe-host self-tests end with 0 mismatches; the ten routes are hash-equal to `main` at 64 bits (32 bits not run); under RecompLauncher on Linux, Easy Setup then Play reached the title. It found a refusal of our launcher silent under RecompLauncher (exit 1 is "ok" in the file and the box is off). **Fixed, DIV-0263:** under RecompLauncher a refusal ends 30, or 31 for a language the install does not hold, and writes `bof3x-launcher.log`; RecompLauncher's window showed each sentence on Linux ("The silent refusal, as fixed"). The ledger holds 263 entries. **Not verified** (each lane's "Not verified"): nothing of the round under RecompLauncher on Windows; the release workflow with the new names; a PC or PSP copy through the setup step.

**Achievements' stage D, the notices on the window, 2026-12-12 (PRs #359, #361, and #362 by way of #364, merged 2026-12-12..13; DIV-0256, DIV-0257; [`achievements-round.md`](achievements-round.md) section 5, "D-1 as built" to "D-4 as built"; released in `v0.4.0-beta.4`).** With RetroAchievements on, an unlock is a card on the window for a few seconds (the badge, the title, the text, the points), a completed set a larger card, progress and challenges small marks, other messages a line. They are drawn after the scale step and any look, on both renderers, and are not in a capture of the game's picture or in a save. The badges are fetched from RetroAchievements during play, a star until a file is there. A card comes with one drum hit of the PlayStation's own bank `BGM013`, made from the player's cache, so a PC-only or PSP-only install has no sound. `notices=` (bottom-left by default, the other corners, or `off`) is on the launcher's Achievements page behind **Configure...**. **Seen in the owner's play, 2026-12-12** (the 32-bit build, a real account, 103 minutes): 194 badges fetched, six unlocks' cards with their badges, the sound. **Not done:** the notices on Linux and Android on screen (Android has no RetroAchievements part); the launcher's setting looked at on screen; the setting in play; during a movie the card is not drawn but its sound plays.

**The Config screen's QoL and Cheat pages, and RecompLauncher's settings rows, 2026-12-12 (PR #360, merged 2026-12-13; DIV-0258, DIV-0102 amended; [`config-pages.md`](config-pages.md), [`recomplauncher.md`](recomplauncher.md) 4; released in `v0.4.0-beta.4`).** In play, the Config screen's top bar goes to a QoL page (60 FPS, Filter, Fast Text, Blue Skill) and a Cheat page (EXP, Zenny and Faerie speed, Perfect Steal, Perfect Learn, Enemy Info); a change has its effect at once and is written to `bof3x.ini` when the screen closes; `off=ConfigPages` gives the original screen. Seen in captures and in the owner's first play (config-pages.md 5); no setting was changed during that play, and French, German and the wide pictures are not seen. `recomplauncher.json` has seven settings rows over `bof3x.ini`, and a start with no window now writes the language it chose. With PR #363 (by way of #364) the launcher's Game Options are tidier: Release Differences on one page, "Solo character" is **Game Modes**, and "Account..." is **Configure...**.

**The macOS round, staged 2026-12-13 (PR #366, [`macos-round.md`](macos-round.md), IDEAS I73).** Waits for 1.0 (the RecompLauncher round's call 14). Its wave M0 ran on 2026-12-14 on GitHub's `macos-15` runner and the desktop and merged the same day (PR #369); its findings are in that doc, "Wave M0 as run", among them the Mac's compile list, 844 of 859 files (the same at `26c9cbf8`, `Probes` run 49862485869, 2026-12-16; the list leaves out the player's launcher, `src/launcher/ui/`). The owner answered the round's last nine calls on 2026-12-16 (its section 6). **Wave M1 was launched at the owner's word on 2026-12-17 and ran the same day** on the branch `macos/m1` (six units from `743af836`, merged at `4bd1b9c6`; in `main` by PR #391), written up in that doc's "Wave M1 as run": on GitHub's `macos-15` runner all 859 files compile for the Mac (run 50057186757), the player's launcher links and runs with no window, and the game links (814 objects, ad hoc signed by the linker) and starts as far as its stop for the missing game data (run 50059129980). **Wave M2, the first run on the owner's Mac, ran on 2026-12-17 and merged as PR #395 on 2026-12-18** ("Wave M2 as run"): on the owner's MacBook Air (Apple M2, macOS 27.3) the launcher and the game run natively on Metal and the owner played the intro; the ten routes' game state equals the Windows x86-64 reference `win64-narrow` apart from three platform pages and shop's DIV-0201 jingle window, after two Apple arm64 ABI fixes (variadic `Crt_sprintf` / `Crt_sscanf` through fixed-argument types; byte and word arguments through dword pointer types, `tools/callee_width_check.py`). With it: D444's stack switch on macOS and Linux (F8 under Wayland), DIV-0266 (Frame present: Mailbox, Vsync or Immediate), DIV-0032 and DIV-0033 amended for macOS, `input_run.py --host mac`. M2's tail (2026-12-18, "Wave M2's tail") is on the branch `macos/m2-tail`. Wave M3 (the proofs, the package, the beta) is next.

**Achievements, 2026-12-09 (merged as PRs #345 and #346, with Ranked's holds as PR #349 and RetroAchievements' client as PR #348, all 2026-12-09; the plan is [`achievements-round.md`](achievements-round.md)):** the game fires 160 event names (`src/game/achievements/events.inc`): the fights, a scan of the save block (genes, masters, formations, counts, items, the faerie village, three story flags), the chapters, and four steps fired in place; a loaded save's are reported as earlier. `tools/achievements/list.json` is the list for RecompLauncher's hub, 92 rows, held to the events by `check_list.py` in `checks.yml`; every row of the draft has its event. **Ranked runs are built (DIV-0255):** the launcher's Ranked run box under Recomp Achievements (which is on by default when RecompLauncher starts the launcher), no cheats with it, a mark, a frame count and a keyed tag in the save; the key comes from the secret `BOF3X_RANKED_KEY` in `release.yml`. Seen live since (2026-12-09, the owner): a ranked New Game under RecompLauncher sent `fight_won_1`, `fight_won_4`, `fight_won_6` and `chapter_1`, and an unlock showed in RecompLauncher ([`achievements-recomp.md`](achievements-recomp.md) 3f); and RetroAchievements' client (PR #348, casual mode, a US-disc install, the sign-in on the launcher's page) sent unlock 106960 to the owner's account ([`achievements-round.md`](achievements-round.md) 4; the other 98 rules have no live proof). Ranked turns off the extras that change play and the mods of more than text (PR #349). Seen first in Test Mode on Windows ([`achievements-recomp.md`](achievements-recomp.md) 3a to 3c); not seen: a ranked New Game, the launcher's pages on screen, a run under RecompLauncher. Four leaderboards go out when Myria falls in a ranked run (clear time, Ryu's level, battles, rounds against Myria). The launcher's save editor clears the ranked fields on every write; the web editor fork does not yet.

**Achievements, 2026-12-08 (IDEAS I76, issue #313; branch `achievements/ra-pairing` off `main` `0f663835`, merged as PR #338 on 2026-12-08, the pairing's end as PR #340 on 2026-12-09):** the launcher's one setting, `achievements=none|retroachievements|recomp` (Game Options, Achievements; [`launcher-settings.md`](launcher-settings.md)), is in. **Recomp Achievements is built**: the game links RecompLauncher's SDK (pinned at `89f4c47b`, its license section 2), and `BOF3X_ACHIEVEMENTS=recomp` sends `fight_won_<id>` when an event fight is won, the save loads, and Casual marks for a quickload or a cheat ([`achievements-recomp.md`](achievements-recomp.md), DRAFT); under the SDK's Test Mode `ammoniteBoss` unlocked `fight_won_38` and the lost fight 13 unlocked nothing. The launcher gives the choice only when RecompLauncher started it (`RL_SESSION`) and runs no `rl_ach_*` code itself (the license's section 3). RetroAchievements stayed gray that day: no client yet (built since: PR #348, the paragraph above); it will also be gray on an install not built from the US PlayStation disc (`psx-us`; the owner's call of 2026-12-08, no made-up hash for other installs). The class-C addresses of RA's set are paired to the PC, and the pairing found that **RA's set reads the US disc's addresses** while the sibling's PSX names, and so `tools/ra_coverage.py`'s first run, were the JP disc's - 4 bytes apart from somewhere after `0x80143F06` ([`retroachievements-feasibility.md`](retroachievements-feasibility.md) 8). The tool is US-keyed now; its re-run waits for the RA cache on the Pi. `config_tests` 5,504 checks, 0 failures; the launcher built and its page drawn on the Pi.

**The Android round, 2026-12-07..08 (IDEAS I75 steps 4 and 5; branch `android/round` off `main` `bfec9054`, `main`
`8850851a` merged in at `6e67fe08`; merged as PR #335 on 2026-12-08 before the owner's play, at the owner's word, tip `f50ad5cb`; [`android-round.md`](android-round.md) sections 9
to 14 as run, section 15 what it still owes).** Waves N0, N1 and N2 on the desktop, the emulator and the owner's Switch.
**The game links for Android** as `libmain.so` in SDL's Android project (`android/`, `cmake/android_game.cmake`) **and
runs on the Switch** (LineageOS, Android 15, arm64, the Tegra X1's Vulkan 1.1) at 29.9 frames a second, and in the
x86-64 emulator. What the round built: `BOF3X_D3D11=OFF`, a Linux build with no DXVK (9.1); the own stack and the
placed stack without `ucontext` (10.1, 11.2); one process with the launcher's steps in `SDL_main` and a run file for the
harness (10.1); the fence of three word ranges, the home in the app's external files folder (10.1); the game held
still while the app is paused (DIV-0254; 10.1, run with the game in the Android 10 emulator, 14.7); the Joy-Con pair's
mapping (9.2, 10.2); a first-start screen that copies an install made on a computer into the app (14.1); the system
bars hidden, with a setting and a settings screen to show them (14.2, 14.5); two app ids, `io.github.kerokline.bof3x`
and `io.github.kerokline.bof3x.debug` (14.5); release signing with the owner's key in `release.yml` (14.3); a `Fatal`
that says the device needs a Vulkan driver (14.7). **Proof 1:** the ten routes on the Switch equal the x86-64 Linux
build run at k 3 on the same install but for `Desktop_Bpp`, on the terms the owner accepted on 2026-12-07 (12).
**Proof 2:** the takes load across the Linux x86-64 build and the Switch both ways (13). **Proofs 3 and 4 in part**
(15.1): `codegen_same` 0 differ for i686 and x86-64 at each merge, and `build.yml`'s `android` job keeps the debug APKs;
not run: `BOF3X_SHADOW='*'`, the Linux builds' routes at the tip, the Android list's `--check` in CI. The emulator
runs Android 10 (the supported floor, the owner's call 9) like the Switch, and Android 8.0 to the renderer, where its
image has no Vulkan driver (14.6, 14.7). **Since the merge:** the release job ran with the owner's key, and the release-signed APK is on the Switch (14.9); RecompLauncher's session comes from the intent (PR #350); a release build runs no lint (PR #347); the save door for RecompLauncher's cloud saves is built on the branch `recomplauncher/round`, not in `main` yet (the RecompLauncher round, above). **Not done:** proof 5, the owner's play on the Switch, recorded against its list; the ten routes under `BOF3X_D3D11=OFF` against the Linux
references; no player's page (section 15 has the rest).

**The ARM64 Linux round, 2026-12-06..07 (IDEAS I75 step 2; branch `arm64/round` off `main` `94537475`, merged as
PR #331, `main` `c2f0ba87`, 2026-12-07; [`arm64-linux-round.md`](arm64-linux-round.md) section 3's "as run" passages,
and PR #331's comments for each machine's report).** Waves A0 to A3 on the desktop, the Pi and the laptop. **The tree
builds and runs as an aarch64 Linux ELF**: the `linux-aarch64` preset, `task_switch_aarch64.h`, the aarch64 CPU
context and crash catcher, the 14 register entries' aarch64 arms, the exe host and the placed stack; `needs_form` 0
and no file on `analysis/linux_tree_aarch64.tsv`'s refused list. **On the Pi** the native link, the self-test (step 15
logs `FPCR 0x0`) and the title through the SDL GPU backend pass; **proof 1:** the ten routes equal the laptop's
`linux-narrow` references, 8 byte-identical, `worldMapAndAreaTransition` identical on every compared tick, `shop`
identical outside its jingle window; **proof 3:** the takes load across x86-64 and aarch64 both ways; frame 900 of
the ten routes is one picture on the Pi, the laptop and 64-bit Windows but for rounding; 30 drawn frames a second in
a window on V3DV; `kStackSize` 0x8000 holds under `BOF3X_TASKGUARD` (the deepest task `0x19A0`). **DXVK cannot run on
the Pi 4** (no `depthClamp`), so SDL GPU is the one renderer there; SDL GPU itself no longer asks for `depthClamp`
(A3-d). **The launcher starts the game on the first graphics API that can start** (DIV-0253). aarch64's `Fatal` where
x86 ends in the crash reporter is DIV-0252. `build.yml` has a `linux-aarch64` job, native on GitHub's ARM64 runner
(it passed on the merge: `gh run list --branch main`, 2026-12-07). **Not run** (round doc 3, its last passage, and
section 7): the Myria fight's recipe under the guard; MP3 music on the Pi; the short launcher reasons on the Pi; a
watch on `mprotect` with `PROT_EXEC` in a based run; the window dragged, the focus changed, an input method. **The
release artifact for aarch64** (the owner's call, 2026-12-09; round doc section 6, call 6): `release.yml`'s job `linux`
is a matrix of x86_64 and aarch64, and the second leg makes `bof3x-<tag>-linux-aarch64.tar.gz` on GitHub's ARM64
runner ([`releases/README.md`](releases/README.md), "The ARM64 tarball"); no release run has made one yet.

**The x87 rewrite, track X of the x87 round, 2026-12-05..06 (IDEAS I75 step 1; branch `x87/round` off PR #320's head
`9d82f217`, merged as PR #324, `main` `94537475`, 2026-12-06; [`x87-yield-round.md`](x87-yield-round.md) section 8,
8.13 the end pass, and PR #324's body).** Waves X0 to X4 on the desktop, with lanes on the laptop (the based ELF's
routes, track Y) and the Pi (the ARM64 lists, PRs #325 and #326). **The tree holds no live x87 block, no `long
double` and no hand-written `_ftol` copy** (`tools/x87_blocks.py --check`: 0 x87, 6 control-word, 0 `long double`
files); the six control-word blocks are in two headers behind an architecture test (`src/game/platform/x87_word.h`,
i386 only; `src/os/fp_control.h`, x86 only, with FPCR forms for ARM64). The x87's arithmetic rules are C++ in
`x87_ops.h` and `x87_convert.h`, and `Math_Ratan2` is a double-double arctangent (`atan2_dd.h`). Each rewritten block
was proved by its shadow group against Capcom's code; the routes were batched at the round's end on the owner's call
(8.5). **The end pass (8.13):** the ten routes identical on the based x86-64 exe and on the i686 exe host with
`BOF3X_X87CW=1` (every control-word reading `0x027F`) against the stage D references, and on the laptop's based ELF
at every wave; the Pi's ARM64 list 822 of 850 files compile (28 left: asm 11, type 12, name 5; 82 did not at the
round's start); `tools/probes/x87_native_probe.cpp` prints x86's 22 hashes on the Pi's Cortex-A72 (clang 19.1.7 and
g++ 14.2.0, `-O0` and `-O2`) and refuses a build that fuses multiply-add. No `render: FpuGuard at` line in the
desktop's twenty logs or the laptop's ten. In the ledger, DIV-0094's text now names a start-up stop: the x86 exe hosts
stop unless MXCSR's control bits are the default, where they logged and went on (`3bbe308c`;
[`x87-control-word.md`](x87-control-word.md) 10). **Found on the way** (PR #324's body): the i686 build already computes
`double` in SSE2; Capcom's game code writes the control word nowhere; D445 (`EffectKind80_TrailStep` subtracting under
chop) and D446 (`EffectKindAE_Start`'s NaN operand), ours, fixed by X2-c; the hand-written `_ftol` copies all equaled
`bof3::x87::Ftol`; `-fsyntax-only` does not run the assembler, so the Pi's `--codegen` lists are the ARM64 check; the
scenario harness's one random stream moves every later group's seeds when a group is added (8.10). **Not verified**
(8.13): a route on the tip after `e6fdce81`; anything of the game linked or run on ARM64 (since done by the ARM64 Linux round, the paragraph above,
[`arm64-linux-round.md`](arm64-linux-round.md), PR #331);
`RequireDefaultFpcr` and `FpuGuard`'s FPCR arm; `EffectTrail_DrawCap`'s control word in a real run; the MXCSR stop on a
real host; the based x86-64 code of the changed functions against Capcom's. A reset of the random stream for each
group is the owner's call. Track Y's units in the same round are the yield track's lines below (PRs #327, #330) and
Y2b-r's takes ([`yield-site-record.md`](yield-site-record.md) 11, carried by PR #324).

**The wide-image round's stage D, every 64-bit build based, 2026-12-04 (branch `wide-image/stage-d`, merged as
PR #320, `main` `d25140cc`, 2026-12-05, with Y2b in it; [`wide-image-stage-d.md`](wide-image-stage-d.md) 3b, 3c, 3e and 9).** Worked by both machines on the owner's word.
Waves D0 to D2 are built: the `x86_64` and `linux-x86_64` presets build the based image (WD1-w, WD1-l), the `-based`
presets are gone (call 5), and every narrow-64-only row of `analysis/narrow64_retire.tsv` is removed (WD2-b, WD2-k,
WD2-t, WD2-o on both systems); a 64-bit build that is not based is refused at configure. The based exe starts under Wine and Proton (WD1-s) and plays the ten routes equal to the narrow
references under UMU-Proton 10.0-4; the based ELF loads its own quicksave EXACT (WD2-e: one load address per run);
beta.2's narrow quicksaves load PORTABLE in the based builds and play on equal (WD1-w on Windows, WD1-l on Linux); the
stack watch runs on the based exe (WD2-o-w). i686 `codegen_same.py` is 0 differ of 1,134 objects after every unit; the
based Windows objects are equal by function to the flip's (`20d7af9d`) but the stack watch's four functions. The ten routes on the
based ELF are identical to the references after WD2-e and after WD2-o's POSIX part (the laptop); on the based Windows
exe after WD1-w. Nothing a player sees changes; no ledger entry. **Wave D3's end proof passed on both systems.** The Windows half
(`wide-image-stage-d.md` 3e: every Windows build's self-test; the 32-bit code 0 differ against `428d07e0` plus Y2b;
the ten routes on the based exe natively and under Proton identical to the references; beta.2's quicksaves; music; the
frame rate; the beta.2 `win-x64` upgrade in place). The Linux half (`wide-image-stage-d.md` 9.7, the laptop): the ten routes on the based ELF on the Radeon identical to
the narrow references, beta.2's Linux quicksaves, music, the frame rate, the beta.2 tarball upgrade in place. R3,
the signing of a based PE: **proven** by release run 48455381930 of tag `v0.3.0-beta.3` (2026-12-10): jsign signed all six binaries; `make_exe.py --verify-only --based` read `build-x86_64/bof3x.exe` as `PE32+ based`, base `0x140000000`, certificate table present; on the owner's Windows desktop the draft's `win-x64.zip` gave `Valid`, timestamped, for `bof3x.exe`, `bof3x.dll` and `bof3x-launcher.exe` (`Get-AuthenticodeSignature`), and a Defender scan (`MpCmdRun -Scan -ScanType 3`) of the unzipped files found no threats.

**The wide-image round's stage C, the first based run, 2026-12-03..04 (branch `wide-image/stage-c`, PR #316, merged as
`main` `fc5bfdcc` on 2026-12-04; [`wide-image-stage-c.md`](wide-image-stage-c.md) section 11, "Stage C as run", written from PR #316's comments).**
Worked by two machines at once on the owner's word: the desktop for Windows and the shared code, the Linux laptop for
the ELF. The based build links and runs on both systems. **Linux** (the laptop, Direct3D 11 through DXVK on the Radeon,
no language, `orig6`'s settings): the based ELF is identical to the narrow ELF of the same commit on all ten state-hash
routes, every tick (45,257 in all), and the narrow ELF identical to stage B's laptop references; again at the merged tip
`4a584461` (with PR #318 merged in) against the same narrow hashes. The quicksave matrix (`quicksave_check.py matrix`,
six takes) passes in all four directions, every load playing on equal. `music_heard.py` passes on every run, and the
frame-rate gate (the owner's call 5) is met on two routes by both builds. **Windows** (WC4-r, the desktop, against the
narrow 64-bit exe host on `D:\bof3x-runs\orig6\home`): the based exe's self-test passed after six start faults (WC4-s),
and it plays the ten routes identical after eleven fixes found on the way (fault 11 the last, `bbaa0fa8`); the matrix loads across the builds by name (PORTABLE) and plays on
equal; the music passes and the frame rate holds. The narrow 64-bit exe's EXACT-load crash on its own takes at s290,
w681 and mm3320, found here, was fixed on `main` by PR #318 (2026-12-04, the take copies every task slice; its body
measures the three takes EXACT and equal on Windows; the Linux narrow ELF with it does not crash, not measured without it). CI gained the `linux-x86_64-based` job (WC2-ci) and, in
the Windows job, the based build's cast census (`ast_cast_census.py`, WC4-t; `.github/workflows/build.yml`). Nothing a player sees changes; no ledger entry. **Open, for stage D:** the stack
watch (risk R6, `BOF3X_STACKWATCH=1`) was run on neither machine - it is a Fatal on the ELF, and WC4-r's list did not
name it; nothing was run under Proton; s290 taken by the based ELF compares 448 ticks against 479 for the narrow take
(the count follows the take; cause not read; Windows gave 448 in all four cells); the based ELF never loads its own
take EXACT, because the PIE loads at a new address on each run, so its EXACT path is never used. Stage D (every 64-bit
build based) was launched on 2026-12-04 on PR #320 (branch `wide-image/stage-d`, `docs/wide-image-stage-d.md`;
the paragraph above), and closed these: the stack watch and the EXACT load by WD2-o-w and WD2-e, Proton by WD1-s, the
`s290` count read by WD0-x as the hash file's flushed length.

**Merged 2026-11-25..12-06 and not given a paragraph here, one line each** (from each PR's title, `gh pr list --state
merged`; the PR is the record). In `v0.1.1-beta.2` (tag at the PR #297 merge): **#287** 40 more area names, sliding
platforms, pulling partner; **#289** New Game starts the scenario after the Config screen (wrong menu sounds); **#290**
state by name, a quicksave that outlives its build (IDEAS I54); **#293** IDEAS I75, Android (issue #292, open);
**#294** the quick menu's save-screen backdrop in every scene (DIV-0147 amended); **#295** the PSP's graphics draw the
PSP's demo badge (DIV-0249, D440); **#296** a sequenced song starts after the last song's notes have run out (DIV-0250,
D441); **#297** the notes for `v0.1.1-beta.2`. After it, unreleased: **#299** solo mode, a rest that heals the joined
heals the champion (DIV-0228 amended); **#300** smooth motion pairs the ground by the map's draw items (DIV-0230);
**#301** README; **#303** layering, a sprite's opaque cells against the map (DIV-0246 withdrawn); **#304** the notes for
`v0.1.2-beta.2` (not tagged); **#305** low-memory probes for macOS and Android, the wide-image round staged; **#308**
the moved base's quicksave self-test (D443); **#309**, **#310**, **#311** the yield track Y1 and Y2a (portable
quicksaves under PIE) and Y2a's state hash; **#314** `recomplauncher.json` for RecompLauncher; **#317** the fishing
panel's names (naming only); **#318** the quicksave's take copies every x64 task slice (the EXACT-load crash, above);
**#319** docs, the x87 round's probes on the Raspberry Pi 4. **Merged 2026-12-04..06** (`gh pr list --state merged`, 2026-12-06), beside #320 (stage D, above) and #324 (the x87 round, above):
**#321** docs, the truth pass at `main` `428d07e0`; **#322** docs, the achievements draft and the RetroAchievements
feasibility (IDEAS I76, issue #313), no code; **#323** docs, `Shisu_DrawModel`'s PSX twin read (`symbols.toml` and a comment,
no code change); **#325** `x87_convert`'s self-test oracle without negating `INT64_MIN` (test code only, found on the Pi);
**#326** tools, `linux_tree.py`'s `--target` and `--codegen` (the x87 round's X0-p); **#327** the yield track's Y2c, the
Flier's gift and the objects' frames ([`yield-site-record.md`](yield-site-record.md) 10); **#328** recipes, three
recordings of the ending replace `myriaFightAndEnding.txt`, no code; **#329** D444, the music loop's 21 KB stack frame
over task 0's stack, a crash at 1x (DIV-0081 amended, `BOF3X_TASKGUARD=1`); **#330** the yield track's Y2d, the fishing
panel's stage 8 ([`yield-site-record.md`](yield-site-record.md) 12). **Merged 2026-12-07** (`gh pr list --state merged`, 2026-12-08): **#332** docs, a third-party disc editor read against our tree, eleven tables named (IDEAS I77; [`rom-editor-v21.md`](rom-editor-v21.md)); **#331** the ARM64 Linux round (above); **#333** docs, a truth pass at the PR #331 merge and the Android round staged; **#334** docs, RetroAchievements' casual-mode policy for recomps and the owner's calls (IDEAS I76). **Merged 2026-12-08..10** (`gh pr list --state merged`, 2026-12-11): **#335** the Android round (above); **#336** docs, the Android release job's first run and the key's first signature; **#337** `os_tests`, the placed-stack test accepts a block that Linux joined with a neighbor; **#338** achievements, the launcher setting, the RA pairing and Recomp Achievements' game side (above); **#339** CI, Gradle's downloads cached for the two Android jobs; **#340** RA, every address of the set has a PC answer, the choice open only for a US-disc build; **#341**, **#342** README, the site and its wiki, LICENSING's two screenshots; **#343** release, the ARM64 Linux tarball beside the x86-64 one; **#344** logs name no account and no full path, the launcher waits under RecompLauncher; **#345** the achievements round's stage A and Ranked (above); **#346** achievements, the last six rows and the rows' types; **#347** Android, a release build runs no lint; **#348** RetroAchievements' client, casual mode, for a US-disc install (above); **#349** Ranked turns off the play-changing extras and non-text mods, F1 runs x1 during a jingle wait; **#350** Android, RecompLauncher's session from the intent; **#351** the notes for `v0.3.0-beta.3`, version 0.3.0; **#352** docs, `rest_1g`'s rod record read again from the code; **#353** docs, R3 proven by the release run; **#354** `v0.3.1-beta.3`, DIV-0041's range floats in the window, version 0.3.1; **#355** Linux ELF, a recipe's quit logs done, `goodEnding` ends in quit, the four-width check. **Merged 2026-12-11..14** (`gh pr view`, 2026-12-14): **#356** docs, stage D's plan and the truth pass at `7c8a2348`; **#357** the music tick trace's overrun in `seq.cpp`, SDL's own sources built without warnings; **#358** docs, the session notes moved out of one machine's memory ([`session-practice.md`](session-practice.md) and additions to fourteen docs); **#359** stage D's D-1 to D-3, the notices and the badges (DIV-0256, above); **#360** RecompLauncher's settings rows and the Config pages (DIV-0258, above); **#361** D-5, the card's sound (DIV-0257); **#362** and **#363**, merged into their base branches and carried to `main` by **#364** (D-4, the notices' corner; the launcher's pages); **#364** also the notes for `v0.4.0-beta.4`, version 0.4.0; **#365** docs, ROM Editor 2.2a read, an editor's disc as a mod, the data-map proposal (IDEAS I80, [`data-map-audit.md`](data-map-audit.md), PROPOSED); **#366** docs, the macOS round staged; **#367** docs, the RecompLauncher round staged.

**The wide-image round's stage B, waves 4 and 5, 2026-12-02 (branch `wide-image/stage-b2` off `main` `c06ca0a5`; merged
with stage C's staging doc as PR #315, `main` `068553b6`, 2026-12-03).** Run on the desktop, six Opus agents in worktrees, the Linux halves in the WSL. Wave 4 put our
objects in the window: the room of ours (`0x01000000..0x02000000`, a bump allocator; 42 objects, 905,126 bytes), the
`move` rows on the arena, the DirectInput handles as a table, the FileToken as an index, `Music_Events` as an index
table, `Game_Hwnd` / `Game_HInstance` through `Slot32::Value()` / `SetValue()`. Wave 5 wrote the start-up: the layout
table (15 ranges), the window and the low fence on POSIX, the task switch's based form, the snapshot's task entry and
`dll_base` page (the quicksave format unchanged), the crash reporter, and the Windows start-up with a placed stack
whose first frame handles what nothing else does (a probe, 29 lines, 0 failed); a compile-only `x86_64-based` preset (gone since stage D);
a census tool unit (W5-t) so that orphan verdicts fail. i686 `codegen_same.py` 0 differ of 1,134 on every unit's
branch and on the wave 4 tip and on the wave 5 tip; the hosted suite 0 mismatches and the exe host's self-tests exit 0 on both tips; the ten state-hash routes identical to the base on the Windows exe hosts at 64 and 32 bits and on the narrow Linux ELF (the WSL, a US-disc home; 45,270 ticks); the based compile 0 errors on Linux and Windows; it does not link (three names: `CodeLookup`, `PatchBytes`,
`OwnToken`; stage C links it). Nothing a player sees changes; no ledger entry. The `Game_HInstance` call is answered (stage B doc
section 7, call 6: the word holds `ImageBase()`, Windows takes the real handle directly). What waves 4 and 5 left for stage C ([`wide-image-stage-b.md`](wide-image-stage-b.md) section 3)
was staged on 2026-12-02 and run on 2026-12-03..04: the paragraph above.

**The wide-image round's stage B, waves 0 to 3, 2026-12-01..02 (branch `wide-image/stage-b`, PR #312, merged as `main`
`c06ca0a5`).** Every
crossing of the based image's window that stage A counted is written through one door: `Wide` for a game word to a data
pointer, `CodeFn` / `CodeTarget` for a code word, `OwnCode` for a function of ours, `BOF3_VALUE_IN_POINTER` for a value
a pointer only carries; on the 32-bit build each door is a macro of today's tokens. Bare widenings 1,093 to 34, bare
code-side 536 to 0; the compile-only based preset `linux-x86_64-based` compiles every object (616 failed at wave 0). The
narrow Linux ELF's ten routes are identical to the round's base on all 45,257 ticks; the desktop's i686 `codegen_same.py`
for waves 0 to 2 is 0 differ of 1,134 objects. CI runs `width_census.py --check-based --no-bare-code`. Nothing a player
sees changes; no ledger entry. The desktop's wave 3 checks ran on 2026-12-02 (PR #312's comments; the doc's "The
desktop's gates for wave 3"): i686 0 differ, the hosted suite 0 mismatches, and the ten routes on the Windows exe hosts
identical to the base at 64 and 32 bits; `f490088c` alone 0 differ.

**The wide-image round's stage A, run 2026-11-30 (branch `wide-image/round`, merged as PR #307, `main` `31878235`,
2026-12-01; IDEAS I53, road (B), the based image).** On the owner's word. Nothing in `src/` changed. **The window probe passes on every system the `Probes`
workflow runs** (run 46565946601): a 4 GB window, no access, reserved at `0x200000000000` and holding the image, the draw
pool's 24-bit links, a stack switched to `base + word`, the arena and code words called through a lookup, every
unmapped word faulting by name - on macOS ARM64 native (where the narrow image cannot hold), macOS x86-64, Linux x86-64
and ARM64, and the Android emulator at 4 KB and 16 KB pages ([`platform-probes.md`](platform-probes.md) 6). The census
(`width_census.py --based`, `--check-based`; in CI since stage B, the paragraph above) reads every crossing by hand: 343 verdicts, 4 left to the
design ([`based-image-census.md`](based-image-census.md)); the code words keep their values and are looked up
([`based-image-code-words.md`](based-image-code-words.md)); the window's layout and the twelve open items are decided
or put to the owner ([`based-image-design.md`](based-image-design.md), PROPOSED). **The owner's three calls, 2026-12-01:** PIE accepted, items
12a and 12b yes. The audit of the places a quicksave is not portable: 16 unnamed yields, none
never portable, 0.12 % of frames measured ([`quicksave-portable-audit.md`](quicksave-portable-audit.md)). Stage A merged as PR #307; stage B is the paragraph above.

**A second render backend, begun 2026-11-28 (branch `feat/renderer-sdl-gpu`; stages S1 to S3 merged as PR #302,
`main` `3cfbe61d`, 2026-11-30; stage S4, the launcher's Graphics API box, as PR #306, `main` `b8938ea7`, 2026-12-01,
DIV-0251; IDEAS I63).** The owner's
word to start toward a renderer that does not hang on one system's API. `render_sdlgpu.cpp` runs the frame the game
records through SDL3's GPU API - Vulkan on Linux today, with Direct3D 12 and Metal behind the same code later - chosen by
`BOF3X_RENDER_API=sdlgpu`; Direct3D 11 stays the default and draws what it drew (its shaders untouched, the parts both
share moved to `render_common`). Headless on the laptop: a recipe plays to its end, the shots are byte-equal to
Direct3D 11's on Mesa's software driver, and on the Radeon they differ by one color step where DIV-0160's draw by texel
is made. **Stage S2, 2026-11-29:** the SatPixie look is Direct3D 11's picture to one step on at most 210 pixels of a
shot; the wide picture, scales 1 to 3, the movies and the in-between picture are byte-equal on the software driver;
both backends pass the same window tests on a headless Mutter (the laptop's session was locked) and hold 30 frames a
second with a draw step under 2.2 ms. On the Radeon two runs of one build differed on small blocks of pixels; traced the
same evening to that draw's two draws following each other in one pass on a compressed target, and the backend now
makes it as one draw or with a pass between the two (its section 5.3; the runs are byte-equal since). The owner's word: the branch merges after
stage S3 (Windows), and a launcher setting waits until then. **Superseded 2026-12-04:** S3 ran on Windows on 2026-11-29
(Direct3D 12 and Vulkan draw the same bytes; [`sdl-gpu-round.md`](sdl-gpu-round.md) 6c), the branch merged as PR #302,
and S4 put the setting in the launcher (PR #306, [`sdl-gpu-s4-s5-round.md`](sdl-gpu-s4-s5-round.md) 2a to 2d). **Open:**
a person's eye on a window under each entry ([`sdl-gpu-round.md`](sdl-gpu-round.md) 7; part of S4's 4M not run);
stage S5 is staged and not launched.
D442 was found and fixed on the way (a stop at the title's load on Linux, the quick menu's). The measurements, the
stages and the owner's five calls: [`sdl-gpu-round.md`](sdl-gpu-round.md).

**Three scene faults from the owner's play, 2026-11-25 (branch `fix/scene-touchups`, merged as PR #288, `main`
`e7bce8c0`, 2026-11-25).** Teepo drawn over
Ryu on the Yraall road (D436) and Rei's tail half over Bunyan's table (D437) were DIV-0071's rule moving a sprite past
something Capcom's order draws over it: fixed by its amendment (the first for every pair of sprites in one layer, the
second for Rei at that table only - its general form cut feet elsewhere and was withdrawn). Rei's tail over the table during his swipe is new, the
owner's request (DIV-0246; withdrawn 2026-11-30 on branch `fix/layering-opaque-box`, the PlayStation's picture kept), and so is the plate on that table drawn whole (DIV-0247). **The hosted suite
`BOF3X_SHADOW='*'` stopped in the sound group on `main`** (D438, `SndBuf_Play`, found by this work; fixed 2026-11-26, [`known-defects.md`](known-defects.md) D438). Area 23's sunset sky staying blue in a wide picture was D284, on record since 2026-10-13 and
never right at 16:9 or 21:9: the grown ring's rim cells turned the area's backdrop on over the sunset's own sky; fixed by
DIV-0041's amendment. [`scene-touchups-1125.md`](scene-touchups-1125.md) has the measurements and what was not run.

**The beta.2 gates, 2026-11-24 (`main` `a1f7fa47`, the PR #285 merge).** Three things, and the notes
([`releases/v0.1.0-beta.2.md`](releases/v0.1.0-beta.2.md)) updated for them and for what merged after their draft.
(1) **The owner's word on the Linux build:** the first scenes played on the laptop; the buttons work, the sounds play
and the game goes on as expected - so the three fixes of the first desktop run below are heard and seen in play.
Nothing further has been played on Linux. (2) **Windows and Linux agree** on the ten state-hash routes (`orig6`, PR #285,
[`state-hash-clean-install.md`](state-hash-clean-install.md); `shop`'s jingle window the one known exception).
(3) **The beta.1 upgrade path, run for the first time.** Two installs made by the signed `v0.1.0-beta.1` zip and its
own importer (PC folder + US disc; US disc alone), the signed `latest-e16f999e` zip unzipped over each, the launcher
driven by `--check --start` (root `D:\bof3x-runs\up1124`): the launcher reads each install as stale and names eight
parts; **No** starts nothing and leaves every file of `game\` and `cache\` as it was (size and time); **Yes** rebuilds
(47 s and 84 s), a second start says "not stale" and opens Configure; the 17 save files are the same bytes; a
beta.1-shaped `bof3x.ini` (a moved key, `ruby_key=f7`, `off=`, `wide=1`, `cheat.exp=2`) is saved back with every value
kept and the new keys at their defaults; `combat` runs to `done` at frame 2,620 on each upgraded install, no FATAL.
`BOF3.CFG` is not carried by the rebuild; the launcher writes it from the ini at each start. Also read: beta.2 ships
every file beta.1 shipped (no orphan after an unzip over), the same Python, and no settings key or switch name of
beta.1's is gone. **Not covered:** the draft's own zip (six commits of tools newer), the question clicked in the real
window, a beta.1 quicksave's refusal on this path, an install with a mod, an upgrade from an alpha.

**A PSP disc's text on a PC install, 2026-11-23 (PR #284; [`loc-build-psp.md`](loc-build-psp.md) 12,
DIV-0090 amended).** Setup builds a PSP disc's language beside the PC game too: a PC + US disc + PSP-EU install now holds
`en-150` (the PSP's English) with Chinese and `en-US`, and a PC + PSP-JP install holds `ja-JP`. A PlayStation disc of the
same tag still wins. Built through the importer and diffed against the PlayStation layers (169 of 247 and 192 of 245
containers identical, every difference the PSP's own text, names and font cells); `importer.py verify` 0 problems; setup
(`importer.py setup`) on PC + US disc + PSP-EU lays 247 `en-US` and 247 `en-150` overlays and both reading-row pairs.
**Not played; the launcher not opened on it.**

**The owner's first Linux run on a desktop, 2026-11-23 (a laptop, GNOME on Wayland, a real sound device; the release tarball `latest-e16f999e`, the PSP preset).** Four reports. Three are fixed on branch `fix/linux-desktop-run` (merged as PR #284, 2026-11-24), built and self-tested on the laptop (`BOF3X_SELFTEST_ONLY=1`, exit 0), and seen and heard in the owner's play of 2026-11-24 (the beta.2 gates above): every sound effect looped, the heap arena above 2 GB setting the bit the original packs the loop flag into ([`known-defects.md`](known-defects.md) D434); the game held on the logo movie's last frame until the focus changed, Wayland giving the one activation to the movie (D435, DIV-0049 amended); and on a desktop scaled by a fraction (125 %) the compositor stretched the snapped picture by 1.25 (DIV-0042 amended: the window's buffer in the display's pixels). The fourth - the PSP's English script not in the language box - is the design as written (`tools/player_sources.py` `languages_for`: beside the PC game only PSX discs give a language), and the owner takes it on the desktop.

**The beta.2 hardening proofs, 2026-11-23 (`main` `0805b220`; [`hardening-1123.md`](hardening-1123.md)).** Scripted runs on a
quiet machine, nothing in `src/` changed: the ten state-hash routes equal ours of 2026-11-20 and 2026-11-16 (seven on
every tick, three but for the noise page `0x6C3000`) on the 32-bit exe host, and the 64-bit exe host equals the 32-bit
one the same way; the hosted shadow suite 922 lines of 0; the exe host's self-test at 32-bit, the moved base and 64-bit;
`music_heard.py` on two routes; two routes under `BOF3X_ARENA=1` identical to the runs without it; the three recipes
that end with `quit`. On a new US-disc install: the Definitive Edition 1.4 mod added by its patch alone, the self-test
with it on (12 of 14 behaviors) and off at both widths, two routes with it on, and `combat` and `whelpBoss` at both
widths with every frame the same bytes. Read and left: one text-pointer word the hash does not fold on a disc-built
install, and the `rest_2e` fuzz's missing callee with `LevelSkillCatchUp` on. Not played; the tag was held for a
person's check of the Linux build, which came on 2026-11-24 (above), and `v0.1.0-beta.2` was published that day.

**The Linux round's wave C, 2026-11-22 (merged as PR #276; groups D1 and D2, the banner unit and its follow-up).** CI
builds and checks the Linux target on every pull request: `build.yml`'s `linux-x86_64 (clang)` job on `ubuntu-24.04`
(`.github/scripts/linux-build.sh`: the build, the ELFs' shape and libraries, the checks with no game data,
`linux_tree.py --check`, `fnptr_census.py --check`), and `checks.yml` runs the config tests and a header ratchet
(`os_census.py --headers`) on Linux. `tools/make_release.py --linux` makes `bof3x-<tag>-linux-x86_64.tar.gz` (the ELF, the
launcher, SDL3 and DXVK-native's libraries, the importer, the notices; no Python, no game data); `release.yml` builds it
first and puts it on the release with the zips, so "latest" and every draft release carry a Linux tarball, and a Linux
failure blocks the release as a Windows one does (the owner). A US-disc install and a PSP-only install made in the WSL
pass the ELF's self-test and end the ten state-hash routes headless with no fault. One fault was met there and fixed: the
battle banner's text read from a half-written stack slot on the 64-bit builds (D433 amended). `tools/fnptr_census.py`
searches that class: the two banner sites were its only real cases, its 20 word-in-a-register calls were fixed too, and 25
latent findings stay listed with their reasons. The MinGW DirectX headers' license was checked at the source
([`THIRD_PARTY.md`](THIRD_PARTY.md) section 8). The record: [`linux-round.md`](linux-round.md), "D1 as run" to "Wave C as
run". **What ran on GitHub:** the pull request's checks, the Linux job among them. **`release.yml`'s Linux jobs, read 2026-11-23**
(runs 45054087685 and 45100087822, and the tarball on "latest"): both jobs passed, the attestation verifies
(`gh attestation verify`), the layout and the libraries are right, and the launcher's `--check` passes from the unpacked
tarball in the WSL. One defect, fixed that day: the ELF carried the default tag `v0.1.0`, not the release's
(`linux-build.sh configure` got no tag). The same day the downloads of both systems lost their debug information to
symbols zips and the log gained a `build:` line ([`releases/README.md`](releases/README.md) "Symbols"). **That run, read the same
day** (45231155748, "latest" at 3398f7bb): the 64-bit strip, the signing after the strip (`bof3x.dll` and the launcher
`Valid` to Windows) and the three symbols zips; the win zip 45.0 MB where it was 74.6, the tarball 14.2 where it was 39.1;
a made fault on each system named from its symbols zip ([`releases/README.md`](releases/README.md) "Symbols"). **Found
and fixed:** Windows reported `bof3x.exe` (written by `tools/make_exe.py`, signed by jsign) as `NotSigned`, in
this download and in beta.1's: its header said linker version 1.0, and Windows reads no signature below 3.0
([`releases/README.md`](releases/README.md) "Signing"). `make_exe.py` writes 14.0 now, and the six binaries of "latest"
at 5e1b6dd6 (run 45263911609), both `bof3x.exe` among them, are `Valid` and timestamped to `Get-AuthenticodeSignature`.
**Job `publish`, seen both ways (2026-11-23):** run 45259981400 was canceled in its Windows build by the next push, its
publish skipped, and "latest" stayed whole at 3398f7bb; run 45263911609 published, and the tag and the seven files
are 5e1b6dd6's. Not seen: a newer push during a publish (the wait), and a `v*` tag's draft through the new job. **Not done:** no person has seen the Linux picture and nothing ran on a GPU, a real desktop or a sound device
(group D3, with the tarball: frost's machine or a tester's); the banner fault's twin on 64-bit Windows was never looked
for, and that build ran no route with the fixes; the PSP install in the WSL had no effects, voices or logo movie (no
`ffmpeg` there); a build on `ubuntu-24.04` needs glibc 2.38 or newer.

**The Linux round's wave B, 2026-11-21 (merged as PR #270).** The game links as an
x86-64 Linux ELF, `bof3x`, beside its own `libSDL3.so.0` and DXVK-native's two libraries, and the Linux `bof3x-launcher`
starts it. Headless in the WSL (llvmpipe, SDL's offscreen driver) it passes its self-test and ends the ten state-hash routes
with no fault; against the 64-bit Windows references the pages that differ are the desktop's size, the known Direct3D noise
page on three routes, and 44 ticks of `shop` around the inn's jingle, read as the sound device's clock. `music_heard.py`, a
quicksave with its load, the files' case on ext4 and a forced fault's report pass there. Five units (B1, B2a, B2b, B2c and an
unstaged B2d for the routes) and the coordinator's gate: [`linux-round.md`](linux-round.md), "B1 as run" to "Wave B as run".
Met and fixed on the way: `long` taken for 32 bits in the render shim and the sound backend, stale stack words in
`Window_DispatchKind` (latent on 64-bit Windows too), and `Crt_sprintf` called through the wrong convention (D433). DIV-0094
and DIV-0238 are amended; no new ledger entry. The gate's Windows half ran the same evening on the 32-bit build: the ten routes equal
`_c0x32` (three differ on the Direct3D page `0x6C3000` alone, as two Windows runs do), and each system refuses the other's
quicksave with one log line and plays on - a quicksave is its build's, so none crosses the systems, by design. Stage LC's
gate is closed on what headless runs can show. **Not done:** no person has seen the Linux picture, and nothing ran on a GPU
or a real desktop.

**The cutover: the drawn launcher is `bof3x-launcher`, 2026-11-20 (stage P6 of
[`launcher-portable.md`](launcher-portable.md), its section 14; merged as PR #267, 2026-11-20).** The owner's call 3: "no need to keep both". `bof3x-launcher` is the drawn launcher on
Windows at both widths and on Linux, and the Win32 dialogs are gone, with the four `ctypes` drivers and
`tools/jukebox_host` (11,469 lines removed in all). It takes the Win32 launcher's command line and start as they were;
`--set` and `--list` came from the launcher with no window, which went too. The hosted build and a moved image go to
`bof3x-launcher-dev.exe`, now Win32 with no window, through a new call of the seam (a child on its parent's own file or
pipe). A refusal shows no message box under `--check`, `--no-config`, a self-test or a redirected output. **Measured:**
from one ini and a stand-in game, the old Win32 launcher and the new one give the game the same environment, command
line, folder, `BOF3.CFG` and ini, byte for byte, and print the same lines but the pid (eight cases); the harness's
self-test, its hosted hand-over and a two-minute attract run go through a launcher copy; an untouched window writes the
owner's ini byte for byte; the release zip carries `licenses\` (Dear ImGui, Droid Sans, TeX Gyre Pagella). **The owner's
hand, 2026-11-20**, from `game\` with this branch's game files: every toggle the owner could think of is in place, and
the Jukebox works (heard). **Owed:** what the owner did not report on (the document's section 14, last paragraph: a pad,
bindings with Pause and NumLock, the pickers and questions, an install through the Sources page, the save editor on a
save); the release started on a clean machine and Windows Defender's verdict on the new executable.

**The drawn launcher's Jukebox and save editor, 2026-11-20 (stage P5 of [`launcher-portable.md`](launcher-portable.md),
its section 13; merged as PR #267, 2026-11-20).** With them every window of the Win32 launcher is in the
drawn one. The Jukebox plays through SDL's audio stream: its samples equal the Win32 player's byte for byte for seven
songs of different kinds (`tools/jukebox_host`), and one song's on Linux. The save editor is over the unchanged format
core: `save_editor_check.py` says the Win32 driver's 33 checks again and 64 more with no window (97, 0 failures), and
the files both editors write from one input are the same byte for byte. "A game is running" is asked of the seam
(`os/running.h`), the game unchanged. `ui_compare.py` is 66 cases, 66 equal. What is owed of it is
the cutover's paragraph above.

**The drawn launcher's Sources and Mods pages, 2026-11-20 (stage P4 of [`launcher-portable.md`](launcher-portable.md),
its section 12; merged as PR #267, 2026-11-20).** The Sources page, the Mods tab's Data page and the
start's flows that need them: a first run opens the Sources page, an install of an older release asks for the rebuild,
Data's Sources... button, and the settings read again after a build. The importer and `tools/mods.py` run through the
seam's process call, their lines read on a thread. **The proof:** an install built from the US disc through the page by
script, on Windows and in the WSL, has a cache manifest that differs from the importer's own build in the build time
alone. `ui_compare.py` is 66 cases, 66 equal. A drawn launcher on Linux can now make an install and start the game with
no text file. One change in the seam: a child's arguments are quoted by the C runtime's rules (a folder `D:\` arrived
as `D:"` before); the game's self-tests end 0 after it. What is owed of it is the cutover's paragraph above.

**The drawn launcher's Controls pages, 2026-11-20 (stage P3 of [`launcher-portable.md`](launcher-portable.md), its
section 11; merged as PR #267, 2026-11-20).** The three Controls pages and the bind capture: a key
from SDL's key event through `input/key_sdl.h`, the pad shared with Dear ImGui's navigation. A host test
(`tools/key_host/capture_tests.cpp`) walks every code a key can send: the 159 keys SDL knows store the same number in both
launchers; Ctrl+Pause is the one key that differs (the Win32 capture stores its own number, SDL calls it Pause).
`ui_compare.py` is 64 cases, 64 equal. **D427 is fixed** (the owner's call that day; DIV-0240 amended): a stored key
number is DirectInput's for every key, in both launchers' captures and in the function keys' reader, so a game button
and a function key bound to Pause are both worked by Pause. What is owed of it is the cutover's paragraph above.

**The drawn launcher's settings pages, 2026-11-20 (stage P2 of [`launcher-portable.md`](launcher-portable.md), its
section 10; merged as PR #267, 2026-11-20).** Every settings page is written from the Win32 page's fill
and read-back code: Settings, Preset, the three suites, the cheats, the solo character, Extras, New Game, Music, the
cache folder, SatPixie's options. The window saves as the Win32 one does. `tools/launcher_host/ui_compare.py` makes the
same choices in both launchers and compares the settings files: 48 cases, 48 equal byte for byte, on the owner's
install read and not written. The banner is TeX Gyre Pagella, built in ([`THIRD_PARTY.md`](THIRD_PARTY.md) section 7; the
owner's choice), the same on both systems. What is owed of it is the cutover's paragraph above.

**The drawn launcher's frame, 2026-11-20 (stage P1 of [`launcher-portable.md`](launcher-portable.md), IDEAS I69; merged as PR #267, 2026-11-20).** Asked by the owner that morning. A second executable,
`bof3x-launcher-ui`, drawn by Dear ImGui `v1.92.9b` on SDL3's renderer ([`THIRD_PARTY.md`](THIRD_PARTY.md) section 6): the
title page, Configure's tabs and rows, Play through stage P0's start, and a sample page of every widget for the look. The
pages are written against `src/launcher/ui/ui.h`, which names no library. It builds and runs at both Windows widths and
in the WSL; a page is captured and its keyboard and pad checked with no screen (`--capture`, `--keys`). SDL's 2D renderer
(Direct3D 11 on Windows, 0.4 ms a frame where the software one cost 12 to 44) and file dialog are now built, with SDL's audio
and pad drivers as before; `bof3x.dll` is 2.5 MB larger for it, and its self-tests and a two-minute attract run pass.
The banner's font is the owner's choice (stage P2). Not run: a scaled display, a Deck. The document's section 9 is the
record.

**`BOF3.exe` out of the player's run, 2026-11-19 (the exe-retire round, IDEAS I70; merged as PR #266, 2026-11-20).** Asked by the owner the same day: "remove the original exe from any post-install player
usage". After an install is made, nothing a player runs opens `BOF3.exe` (DIV-0242): `.data` is the cache's image on every
install kind, hashed as mapped against the manifest's `[exe] sha256` (1.8 to 2.1 ms); the install's kind is the cache's
`[build] install_kind`; new installs hold no `BOF3.exe` in `game\`; the save editor reads the image and gains the party
table, the entrances, the chests and the passages on a disc-built install. A PC game folder with no image is set up in
place before its first start, its saves left where they are (DIV-0241). DIV-0212 amended (its comparison moved to the
importer's `verify` and the developer's runs; the presets no longer read the file), DIV-0100 and DIV-0102 amended, D432
fixed. The importer still reads the file as a source, the hosted build runs inside it, and `BOF3X_EXEFILE=1` is the
developer's switch to read it. Measured by each group ([`exe-retire-round.md`](exe-retire-round.md), "As run"): both
builds, the host tests, the censuses, the exe host's self-test with and without the switch, the hosted suite. On 2026-11-20 at `main`
`e9c1fb41`: the ten state-hash routes on `<main checkout>\bof3`, on an install with no `BOF3.exe` and with a wrong-bytes
`BOF3.exe` beside the game, each the same as before the round but for known noise pages, and `music_heard.py` on both
(round doc 9a). The owner checked the Sources page's window, the save editor's window and the Jukebox on a game folder
with no `BOF3.exe` (2026-11-20). **Not run:** the save editor's window on a disc-built install, the Jukebox's and the save
editor's drivers. Not played.

**A PlayStation disc needs no ffmpeg, 2026-11-11 (DIV-0214, DIV-0215; merged as PR #228, frost's PR #225 with the review's commits;
[`psx-media-round.md`](psx-media-round.md)).** The importer copies the logo movie's sectors
(`CAPCOM30.STR`) and keeps the 11 jingles as XA clips; the engine and the Jukebox decode both with our
own STR / MDEC / XA decoders (`src/media`, from psx-spx and frost's (raulcorreia7) MIT bof3-player). Proven
against ffmpeg's decode and `tools/xa.py`, both widths, and under Proton on a Linux machine with a GPU,
where `main` also draws with nothing added to the prefix ([`linux-round.md`](linux-round.md) 2c). The PC
movie's repair and the PSP's sound and movie still take the player's ffmpeg.

**Merged since the beta, 2026-11-08..22, one line each (all of it released in `v0.1.0-beta.2`, 2026-11-24; the other pull requests of 2026-11-20..22, #268 to #275, are not listed here):**

- **PR #276 (2026-11-22):** the Linux round's wave C: the Linux CI job, the Linux release tarball, the banner fault of disc-built installs and its class (above; D433 amended).
- **PR #270 (2026-11-21):** the Linux round's wave B: the game as a Linux ELF, started by the Linux launcher (above; D433).
- **PR #267 (2026-11-20):** the drawn launcher replaces the Win32 dialogs, one launcher for Windows and Linux (stages P1 to P6, above).
- **PR #266 (2026-11-20):** `BOF3.exe` out of the player's run (above; DIV-0241, DIV-0242).
- **PR #265 (2026-11-20):** the Linux round's stage LC, wave A: the launcher's model off Windows, the OS seam's last Windows-only names, paths and case, the Linux target, the exe host's start-up as steps ([`linux-round.md`](linux-round.md), "Wave A as run"). No behavior change on Windows.
- **PR #264 (2026-11-19):** the review of the Linux round's PRs (below; D428..D431).
- **PR #263 (2026-11-19):** the launcher's Function keys page, each function action bound to any key and a pad input (DIV-0240).
- **PR #262 (2026-11-19):** the Linux round's wave 2: every source file compiles for x86-64 Linux; the window and the keyboard on SDL3.
- **PR #261 (2026-11-18):** the Linux round's wave 1: 794 of 806 files compile for x86-64 Linux.
- **PR #260 (2026-11-18):** docs only, the state-hash route pairs recorded again as `orig5` ([`state-hash.md`](state-hash.md) 6).
- **PR #259 (2026-11-18):** the Linux round's unit LB0 (below).
- **PR #258 (2026-11-17):** SatPixie's scan lines roll the same under smooth motion (DIV-0230 amended); a 19th wide-staging row (area 28).
- **PR #257 (2026-11-16):** late frames: the waiting frame is presented (DIV-0237, D426); no in-between after one; smooth motion's statistics and motion checker.
- **PR #256 (2026-11-16):** docs only, the owner's word of 2026-11-16 and a staleness pass.

- **PRs #252, #254 and #255 (2026-11-15):** smooth motion's faults from the owner's play at 21:9, presentation only, within DIV-0230 ([`frame-interpolation.md`](frame-interpolation.md) section 6, items 10, 13 to 15, 17 and 18). PR #252: a scaled sprite keeps its look, a changed cel carries the motion its kept draw was shown with, a surface votes by its looks drawn once (`tools/interp_holes.py`). PR #254: SatPixie's trail fades by the whole knob on every picture, so it is as strong as with the in-between off and lasts half as long (DIV-0230 amended; seen by the owner in play). PR #255: a figure whose cel changed box and texture is paired by its place in the list (route `pathCouple`: 13 of 94 in-betweens apart before, none of 96 after). Item 18 is open: after a late frame both builds show holes in the sea. No ten-route state-hash proof is recorded for the three.
- **PR #253 (2026-11-15):** the sea bridge's far end at 21:9 (DIV-0041 amended) - under the wide picture the deck's slope runs on past the original's rows (`BOF3X_BRIDGE_ROWS`) and the cloud strips go behind the map layers. `bridgeWalk`: narrow identical on 34 captures, 21:9 differs at the far end only; `BOF3X_SHADOW='*'` narrow and at 21:9 exit 0.
- **PR #251 (2026-11-15):** two DIV-0041 amendments on the owner's play at 21:9 - the band draws model sprites (D425, the big tree in area 9 that vanished with half of it in the picture), and area 90's camp is no longer pillarboxed (the list is area 31 alone). `BOF3X_SHADOW='*'` exit 0 narrow, 16:9 and 21:9; both seen fixed on the owner's saves replayed at 21:9.
- **PR #250 (2026-11-15):** a PPF patch is applied to the disc's data track alone, so *Better Descriptions* builds from a split-track dump as from a one-file dump; `data/mods/known.toml`'s result hash is the patched data track's ([`mods.md`](mods.md) 12.1). An install that added the mod before this keeps the old hash: remove the mod and add it again.
- **PR #249 (2026-11-15):** D420 fixed, harness only. The state hash's page `0x7DE000` noise on a machine in use was the real keyboard's bytes and a late frame's skipped draw, not the sound device ([`known-defects.md`](known-defects.md) D420, [`state-hash.md`](state-hash.md) 5a, `tools/statehash_explain.py`); a recipe clears the key bytes and a hashed run draws every frame. `cutsceneAndNue` under injected keys and load is identical to a quiet run; the solo round's missing `identical` on that route is supplied ([`solo-character-proof.md`](solo-character-proof.md) 6e). No ledger entry: nothing a player's game does changes.
- **PR #248 (2026-11-15), the cleanup of that day:** DIV-0231 and DIV-0232 are tier Intent, the owner's answer of 2026-11-15 to PR #247's question - only "As shipped" turns the two New Game screens off; D422 seen under `ja-JP` and fixed by DIV-0057's amendment (`TextPairs_ExpandFirst` in `BattleWin_DrawPartyStatus` and `BattleWin_DrawTargetMember`; the `combat` route's state hash unchanged under the original and `en-US` but for the sound page's noise, D420; no ten-route proof); `dialog_test.py` finds its own process, [`stale-overlay-state.md`](stale-overlay-state.md) and its tools landed, the crane and the sailor's tides are left out of DIV-0188 (the owner, 2026-11-03).
- **PR #213:** the World Map Heal fix (DIV-0208 `FieldHealParty`, D408), renames and doc fixes from the review of Red Herring's notes; D409, IDEAS I59.
- **PRs #214 and #217:** the source-layout round's stages B0 to D with the cleanup round (IDEAS I60); PR #217 fixed the `IsEnabled`-before-bind regression that `main` held from PR #214 (the paragraph on the 64-bit round below has the record).
- **PR #218:** the save editor's reference ([`save-editor-spec.md`](save-editor-spec.md), [`save-block.md`](save-block.md), [`story-flags.md`](story-flags.md)); DIV-0133 amended, DIV-0209, DIV-0210.
- **PR #219:** Proton - the shaders' bytecode in the build (D411), file streams above 4 GB (D412), [`linux-round.md`](linux-round.md) staged (issue #215; IDEAS I62, I63).
- **PRs #220 and #227:** romhacks as mods (issue #216; [`romhack-mods.md`](romhack-mods.md), [`disc-patch-round.md`](disc-patch-round.md)): the `.xdelta` reader, the census, the `disc-patch` mod kind built on the player's machine from the player's disc, a check box that turns a mod off (`mods_off=`); DIV-0157, DIV-0212 and DIV-0213 amended. The release (group D) is held by the owner's call 1. **The behaviors round, 2026-11-11..12** ([`disc-patch-round.md`](disc-patch-round.md) 6a to 6c, [`mods.md`](mods.md) 11, [`camp-masters.md`](camp-masters.md)): the hack's code edits were read whole (of 189 census rows called code, 73 are relinked addresses and 10 padding), a mod names the behaviors it needs (`needs`, sent to the game as `BOF3X_ON`), and eight behaviors of ours are built, each off unless a mod or `on=` asks: `DoubleHitSwords`, `AllyAnywhere`, `SmokeSkill`, `EasierMasters`, `VillageCountPlural`, `ShortSkillLockout`, `DemoSkipButtons`, `CampMasters` (DIV-0216..0223). The builder no longer lays the hack's code as `shop_records` cells (D415) and counts the 15 files the patched disc holds outside its directory. Proven with the game: the self-tests, the ten state-hash routes with the behaviors off, the fuzz with them on, the mod started through the launcher. (merged as PR #232, 2026-11-12.) **The owner played the 1.0 mod with all ten behaviors on, 2026-11-12** (`main` `db9619da`; [`owner-review.md`](owner-review.md)). **The last two, the same day, at the owner's word:** `LevelSkillCatchUp` (DIV-0224: Select on the abilities menu gives the level rows' skills to characters already past them) and `TownWarp` (DIV-0225, [`town-warp.md`](town-warp.md): a warp from the world map to the towns entered, 11 on the hack's disc; its table and text are the hack's, carried from the player's patched disc as chunk kind 21 of `FIRST.DAT`; the visited word rides in the save at `+0x10AC`). (merged as PR #233.) Both were in the owner's play of 2026-11-12; with the game they have only PR #239's smoke runs (the exe host's self-test with the 1.4 mod, two recorded routes) - the self-tests, the ten routes with the behaviors off and the fuzz are owed (HANDOFF item 00). Not found: an edit behind the readme's Parch stock, the faster faerie village, or the swords' second hit.
- **PRs #221 and #222:** the launcher's save editor (DIV-0211, [`save-editor.md`](save-editor.md)) for PC saves and PlayStation memory cards, with conversion between them. **Used by the owner as a converter, an edited save played, and a PC-made card read in Mednafen (said 2026-11-11).**
- **PR #224:** the image-layer round ([`image-layer-round.md`](image-layer-round.md), IDEAS I58 step 2): the exe's tables one file per table, a PC install reading `.data` from the cache (DIV-0212), the `table-edit` mod kind (DIV-0213); DIV-0111 amended. **The round's measurements were finished on 2026-11-12** ([`image-layer-round.md`](image-layer-round.md) 2 and 6a): the ten state-hash routes identical against the commit before the PR, with no layer and with `psp-tables`; the start-up cost 22 ms on the PC install and 44 ms on a US disc-only one; `.rdata` holds no game table. Left: the owner's look at one `table-edit` mod's number in the game.
- **PR #231 (2026-11-12):** the image-layer round's remaining measurements, docs only (above, in PR #224's line).
- **PRs #228 and #229:** the PSX media round (above) and the Linux native groundwork (below); the owner says the state-hash runs ran for both.
- **PR #230 (2026-11-12):** a docs truth pass - STATUS, HANDOFF and owner-review true at `main` `c14b805c`.
- **PR #234 (2026-11-12):** the learn cheat, DIV-0226 - `cheat.learn=1` / `BOF3X_LEARN=1`, an examining member always learns the enemy's skill (below, "The learn cheat"; [`cheats.md`](cheats.md) 8). Seen right by the owner on 2026-11-12; the eye on the Cheats sub-tab's Page 2 is owed.
- **PR #235 (2026-11-12):** the save slot's EXP bar drawn over its frame and held to its 57-unit track (DIV-0227 `SaveSlotExpBar`, the owner's request); captures at three widths and three fuzz groups, the owner confirmed it in their own game the same day. Not run: the full `BOF3X_SHADOW='*'` suite and the state-hash routes; the PlayStation twin not settled.
- **PR #236 (2026-11-12):** docs only, the owner's play of `main` `db9619da` - the ten romhack behaviors, the learn cheat, DIV-0208's heal, the PSX logo movie and jingles, D406's listen and the rest struck in [`owner-review.md`](owner-review.md); D416 parked.
- **PRs #237 and #238 (2026-11-12):** docs only, the New Game round staged ([`new-game-round.md`](new-game-round.md), IDEAS I34, I65) and the solo-character round staged, measured and designed ([`solo-character-round.md`](solo-character-round.md) and its group docs, IDEAS I56).
- **PR #239 (2026-11-12):** the Definitive Edition's version 1.4 ([`disc-patch-round.md`](disc-patch-round.md) 6d). `TownWarp` and `AllyAnywhere` follow 1.4's rules (DIV-0225 and DIV-0217 amended; [`town-warp.md`](town-warp.md) 7), the mod builder keeps a number its author changed by a moved distance (D417, five `exp_table` cells), and the package takes 1.4's hashes. Built and self-tested with the 1.4 mod's layers; **1.4's rules are not played.**
- **PR #240 (2026-11-13):** the solo-character mode (DIV-0228 `SoloCharacter`, DIV-0229 `SoloChampionIfPresent`; IDEAS I56, issue #223; [`solo-character-round.md`](solo-character-round.md)): the save's champion mark at `+0x1041`, the level-1 start at New Game and the combat swap, with the field, menus and members screens the original's; the fights with their own rule (round doc 6d to 6k); the launcher's Solo character tab and the save editor's Solo champion field; D419. Both builds and the self-tests in both hosts pass; boss fights run under the harness with each champion. **Passed by the owner on a condition:** the off-proof ([`solo-character-proof.md`](solo-character-proof.md) 6e) has nine of ten routes identical with the mode off and ten of ten with it on and no champion; `cutsceneAndNue` with the mode off differs on the sound page `0x7DE000` alone, carried as D420. **Owed:** D420's follow-up and the owner's play.
- **PRs #241 and #242 (2026-11-13):** a romhack's patch is added as the file its author released, with no zip of ours ([`mods.md`](mods.md) 12; DIV-0157 amended). The release's list `data/mods/known.toml` names the patches the project has measured (the Definitive Edition 1.4, and *Better Descriptions* 1.1.1 by Naro, a PPF patch: `tools/ppf.py` reads that format, mods.md 12.1; D418 open); PR #242 reads the patch out of its author's `.7z` or `.zip` archive (`tools/sevenzip.py`, mods.md 12.2). A listed patch is that mod, with its author and behaviors; an unlisted one is added **unverified** (data and text only, the Mods tab says so); a file that is no patch is refused. The 1.4 file added by itself builds the same bytes as the zip did. **Not played; the launcher's new text not seen by the owner.**
- **PR #243 (2026-11-13):** `tools/story_watch.py`, a read-only watcher beside the game that logs each story change with where it happened, and names for the records and finds bits read from the player's install (`tools/bank_names.py`; the save editor's "Records and finds" rows; DIV-0211 amended). Measured on the owner's install over 88 real saves; nobody has opened the editor with the named rows.
- **PR #244 (2026-11-13):** a romhack's patch of the US disc is also built for the European English text (`en-150`: the European PlayStation disc's, the PSP's) when the install holds that text beside the US disc - a third layer `mod-<id>-en-150`, the patch's lines put into that text slot by slot ([`disc-patch-round.md`](disc-patch-round.md) 11; DIV-0157 amended). On the Definitive Edition 1.4, 124 of the patch's 125 text sections are carried over the PSP's text and all 125 over the European disc's; the launcher plays the mod under either English. The US disc is still needed: a PSP-only install cannot build the mod. **Not played under `en-150`.**
- **PRs #245 and #246 (2026-11-14):** smooth motion, DIV-0230 (PR #245 the prototype, PR #246 the fixes, the launcher option and the ledger entry) - an optional frame between each two of the game's frames, built from the draws of both and shown from WinMain's wait loop, so no frame is shown later than it was ([`frame-interpolation.md`](frame-interpolation.md)). **Off by default and experimental**: the Settings page's "Smooth motion: 60 frames each second (experimental)" box, `interp=` in `bof3x.ini`. Nothing the game computes changes by the state hash on four routes and, on 2026-11-14, the ten proof routes (off: ten identical; on: nine, and the tenth on its repeat - one sound page, `0x7DE000`, differed on its first run; the music staging buffer identical throughout, frame doc section 5); the ear on the music is still owed (IDEAS I68). Its open items want play, not code: the frame doc's section 6 and the row in [`owner-review.md`](owner-review.md).
- **PR #247 (2026-11-15):** the New Game round ([`new-game-round.md`](new-game-round.md), IDEAS I34): the PlayStation's name entry at New Game (DIV-0231 `NewGameNameEntry`) and in the faerie village's renamer (DIV-0233 `CommuNameGrid`), from one routine over a grid chunk (kind 22) read from the player's own disc; the options screen at New Game in every language (DIV-0232 `NewGameOptions`); D18's glyph-cache fix (DIV-0234 `GlyphCacheReuse`); the tiled frame's windows (DIV-0235, D421); the `START` word and the French panel label from the disc (DIV-0236). DIV-0016, DIV-0020 and DIV-0075 amended. The whole 32-bit shadow suite and six routes with the switches off identical to `main` (round doc 4e); the launcher's host tests pass. The state-hash proof ran on a quiet machine (round doc 4g, tip `63b44ba1`): the ten routes with the two New Game switches off identical to `main` as merged (`129ceaa4`, a pair recorded fresh, and PR 246's pair), and the four new routes deterministic, recorded as their own pairs. **Owed:** the owner's play; the PR's list of what was not run (HANDOFF item 18).

**The beta, `v0.1.0-beta.1`, was published on 2026-11-08 from `44fd3204`** (the PR #212 merge: Capcom's logo alone, DIV-0202 amended; the
checklist is [`beta-readiness.md`](beta-readiness.md), the notes [`releases/v0.1.0-beta.1.md`](releases/v0.1.0-beta.1.md),
the routine [`releases/README.md`](releases/README.md)). It is the first public release since `v0.1.0-alpha.5`
(2026-10-22; alpha.6 was tagged at `b7bd1d29` on 2026-10-29, stayed a draft and was deleted on 2026-11-08, the tag kept) and holds alpha.6's list and
everything merged after it: issue #141's model box (PR #171), the no-fail minigames cheat (PRs #172, #198), the
item sort (PR #173), the dock's legend (PR #174), the mountain passes (PR #175), the exe-gap round (PR #176),
issues 177..179 (PRs #181, #182), the 64-bit build round (PRs #183, #187, #207), DIV-0202 (PR #186), issue #185
(PR #188), issues 184 and 189 (PR #193), issue #191 (PR #194), the desert faerie entrance (PR #202), the FMV
decoders (in PR #207) and the ending scenes (PR #209) - each below with its ledger entry. **What the two clears
established** (beta-readiness section 1): the owner finished the game and validated the clear save on 2026-11-07
on the PC install under the furigana row at 21:9, with the sound on; ScrubOasis did the same on a PSX-US + PSP-EU
disc-built install in English; a third player is deep into a PSX-FR disc-only install. That retires alpha.6's
"watched, not played" list down to a PSP-only and a PSX-JP install, German and Japanese as main languages, the
three presets other than Recommended, the 32-bit build's movies through our decoder, the alpha.5 upgrade path,
D406's quick-load listen and DIV-0203's German - the notes say exactly that. **The one open crash report was
issue #190** (the dragon gene window; not reproduced in many tries; left open by the owner to gather data; closed
2026-11-22, `gh issue view 190`).
The tag and the release are made; PR #211, the readiness docs, is merged.

**The Linux round's unit LB0, 2026-11-17 (branch `linux/long-pass`, merged as PR #259 on 2026-11-18).** `long` is 8 bytes on x86-64 Linux and 4 on
Windows; `src/game` (5,077 sites) and the generated header now spell the image's word as `std::int32_t` / `std::uint32_t`.
Variadic functions carry no `__cdecl`, and the save list's directory search and the file layer's descriptor calls went
into the OS seam (`os/find.h`, `os/stream.h`, a Win32 and a POSIX backend each, `os_tests` passing on both).
`tools/linux_probe/linux_tree.py` measures it: 764 of the 802 source files a 64-bit host builds compile for x86-64 Linux,
where 40 of 813 did; the 38 that do not are listed with a reason in `analysis/linux_tree.tsv` (the window, DirectInput,
Direct3D's headers, the crash and fiber files, `_msize`). On Windows both widths build; the first part left the machine code
that of `main` `7999aa1a` but for the offsets of log formats that lost an `l`, the second changed four objects, and the
hosted shadow suite passes over both ([`linux-round.md`](linux-round.md), "LB0 as run"). One weakness of the 64-bit Windows
build went with it: the save list kept the C runtime's search handle in a 32-bit word. No ledger entry; the routes were not
run. Nothing links or runs on Linux yet.

**The review of the Linux round's three PRs, 2026-11-18 (#259, #261, #262; branch `launcher/game-runs-sdl-class`).** One fault a
Windows player could meet: on SDL's window the save editor did not see a running game and would write a PC slot under it
(D428; the window's class is `Bof3` again). Also fixed: the pad's events left in SDL's queue during a pause, refusal messages'
error numbers (D430), and the Linux-only ones (D429, D431, Alt keys and F11 off Windows) - [`linux-round.md`](linux-round.md),
"The review of the round's three PRs". Owed by the owner: AltGr with `BOF3X_OFF=KeyboardSdl` (DIV-0239's list).

**The Linux native round's groundwork, PR #229 (frost's PR #226 with the Windows review's commits on top;
merged 2026-11-11 evening, `main` `c14b805c`).** [`linux-round.md`](linux-round.md) is the round's record; this is only where it
stands. The PR holds stage LA (the OS census, the low-memory and calling-convention probes, the DXVK-native
probe) and unit LB1, the operating-system seam: the engine's OS services behind `src/os` (`bof3::os`, a Win32
and a POSIX backend), about 362 call sites converted, `windows.h` gone from about 105 files, and the gates
`tools/os_census.py --check` and `--boundary`. Nothing of it is a behavior change on Windows by intent, and it
carries no ledger entry. **The review on Windows found one blocker, fixed in its commits:** the seam read every
narrow name as UTF-8, so hosted in `BOF3.exe` a cache or game folder under a name outside ASCII ended the game
at start-up where the A calls had found it; a narrow name is now the ANSI code page on Windows and UTF-8 on
POSIX, converted in the backends, and nothing in the seam's file calls throws (`linux-round.md`, "The narrow
encoding"). Also fixed: `SaveFrame`'s result taken before the close, a second copy of `SameName`. **The branch
holds `main` `ed444dec`** (PRs #227 and #228 merged in, `0fcdd7f5`). **Proven at that tip:** both presets build;
the hosted suite with `BOF3X_SHADOW='*'` exits 0 with 916 `MISMATCHES` lines, none above 0 (32-bit, the PC
install with the game folder itself under a name with `é`); `os_census --check` (3869 sites), `--boundary`,
`width_census --check`, `ledger_check` and the other no-game-data gates pass; `tools/os_host`'s `os_tests`
passes against the Win32 backend at both widths and against the POSIX one, in CI too (jobs `os-host`,
`os-host-windows`). **Proven before the merge of `main`, at `86cb727d`:** hosted in `BOF3.exe` with
`BOF3X_CACHE` under a name with `é` the self-tests run to their end where PR #226's head ended with
`0xC0000409`; and **the state hash, A/B against `main` `8d2d987d`** (two runs of `main` as the references, the
`orig4` pairs being stale; `bof3x.exe`, 32-bit, `BOF3X_OPT=none BOF3X_LAYERING=0`): all ten routes identical on
every compared tick (combat 2561, shop 3137, caughFish 3841, field_menu 1409, menu_screens 1729,
dragonTransform 4289, cutsceneAndNue 7361, masterAndManillo 5505, worldMapAndAreaTransition 2113, whelpBoss
13185). **Merged at the owner's word**, who says the hash runs ran. Not recorded as run: the
64-bit hosted suite and routes, a route hosted in `BOF3.exe`, a machine with a double-byte code page. The
**Decided** marks in `linux-round.md` section 6 are frost's working answers, the owner's to confirm at each
unit's merge.

**The ending scenes, 2026-11-07 evening** (merged as PR #209 the same night, `main` `67c3259b`): the owner's
four reports off their `myriaFightAndEnding` route - the *Fin* disc's rim short of the 21:9 corners, the bands'
one-frame flash before the desert's fade, and Garr and Rei blinking in Myria's chamber where Nina and Momo
scattered. DIV-0127 amended twice (the rim, the bands), DIV-0142 amended (the frame upload queue drained
before a capture composes: the two sprites' frames are uploaded on demand into the capture page) and DIV-0206
new (the pixel-particle pools given rooms, `PixelRoom`: Rei 1,651 and Garr 3,458 particles against the
original's 1,306 before `Sprite_Current`, D217's shape), then DIV-0207 `FinNight` at the owner's word off the
sheet: the disc held at 1,000 and the night kept under the *Fin* panel. Verified by shots in the harness;
**played and approved by the owner** (the night, the disappear and reappear effect).

**The 64-bit build round, 2026-11-01..07: stages A and B merged as PR #183, stage C as PR #187, stage D as
PR #207 (2026-11-07)** ([`x64-build-round.md`](x64-build-round.md); the owner's calls of 2026-11-01: the narrow image - the
image's words stay 32 bits inside a 64-bit process, so saves, quicksave and the state-hash references are
unchanged - x86-64 Windows alone, a developer build beside the 32-bit player's default, SDL3). Stage A
measured and designed (the width census, the low-memory design, the asm policy, the `x86_64` preset); stage B
rewrote the source to build both widths with the i686 objects unchanged (`codegen_same.py`) but for one change
on both widths: the sound output through SDL3 audio in place of DirectSound (DIV-0201, `BOF3X_OFF=SoundSdl` for
the original). **Stage C links and runs the 64-bit build:** the ten routes match the 32-bit host but for pages two
runs of one width also differ on; the quicksave holds and refuses the other width's take; both AVIs play; the
task-stack slice size holds (`0x5628` of `0x8000` at the deepest). It found one defect, fixed in #183: the 64-bit
music stopped after a quarter second (`Music_Pump` handed 32-bit handle slots to an API that reads 8-byte
handles), which no state hash saw. **Stage D audited and closed the round** (section 6 "as run"): every width
`#if` in a game file is an asm pair the policy allows but `Music_Pump`'s, no `Low32()` narrows an address the
design places above 4 GB, and the two census rows the defect asked for exist (`tools/width_census.py`'s
`width_if`, `low32`, `handle_array`, `ptr_overlay`); the moved base runs on the 64-bit host through the mixed
launcher copy (combat identical on every tick), the last two routes' stackwatch agrees with the other eight,
`tools/music_heard.py` reads a `BOF3X_MUSIC_LOG=1` run and fails on a stalled ring (the ear the hash lacks;
the ten routes pass it on the 64-bit host, stage C's pre-fix log fails it);
the `x86_64` CI job is a gate and the release carries `bof3x-<tag>-win-x64.zip` beside the 32-bit zip. No DIV
entry: the 64-bit build adds no behavior. **What the player saw:** the 32-bit build stayed the default through `v0.4.0-beta.4`; its one
change is DIV-0201's sound output, whose music the owner approved by ear on 2026-11-07. The owner's ear, 2026-11-07, on the 64-bit build (its first play): the inn's night, the combat loop and the voices all sound right, so the WAV pair's 546 ms offset of the song under SDL3 is the dump's model, not the ear's; a quick-load during a battle voice played the voice before the song returned (D406, ours: a 10 ms head start measured on both widths and removed by DIV-0145's amendment the same day; the owner's listen after it owed). **The one 64-bit defect seen: the Capcom movie played with no picture (D407) - Windows has no 64-bit Cinepak decompressor - fixed the same day by DIV-0205 (below) and confirmed by the owner's eye on the 64-bit build copied into `game\`.** The Sources page looks right. The 64-bit build was a developer build by the owner's call of 2026-11-01, shipped as `bof3x-<tag>-win-x64.zip` beside the 32-bit `-win.zip` through `v0.4.0-beta.4`. **Since the owner's call 2 of 2026-12-13 it is the players' default**, and on the branch `recomplauncher/round` (not in `main` yet, not released) the 32-bit zip is `bof3x-<tag>-win-x86.zip`, for compatibility and for developers ([`recomplauncher-round.md`](recomplauncher-round.md) "L1 as run"; the paragraph at the top). PR #207 also carried the source-layout round's stage A ([`source-layout-round.md`](source-layout-round.md) 3: the unit census, the 556-file proposal on the owner's sheet `analysis/tu_layout_sheet.md`, the mover's dry run); stage B0 ran on 2026-11-08 on `source-layout/stage-b` - the helper renames, the gate's exception list, the shared-state decisions, 35 PlayStation twins re-pointed - and the owner decided the sheet the same evening (659 units in 612 files: stand-alone units, one-area and one-function joins, bosses one file each, back-order seams apart, the six PlayStation-joined neighbors joined); the same night the shared-state gate classes landed (42 of 62 blocked promotions applied, 191 exception rows) and the qualification pass wrote 6,380 `X::` qualifiers (761 rows); on 2026-11-09 night 58 more file-locals were renamed, `main` 7f215457 merged in, and the mover's check reads no ambiguity and no clash, the gates at 0 differ on both widths; on 2026-11-09 morning the owner's calls promoted the 25 file-static items under two new gate classes and joined the sparkle family's four units, so the mover refuses nothing and its map is written, and the ten-route state-hash proof of the tip build passed against main's own: the moves B1..B5 are next (HANDOFF item 14b). **On 2026-11-09 the moves themselves ran (stage B, six groups, `source-layout/stage-b` tip `2ee99f2a`, unpushed): all 10,088 functions are in the files of their recovered units - 609 files under 14 folders of `src/game/` - with the per-function gate at 0 differ on both widths (3,994 exception rows, each a named class with its gate line), the renames and census checks clean, and the three headless self-tests passing; stages B0 and B merged as PR #214 on 2026-11-09. **Stage C ran the same day** on `source-layout/stage-c` (off `main` `1a817eba`; round doc 5 "Stage C as run"): of the 336 flat group files 177 were pure shells and are retired (28 callee seams into the file of their group's lowest function, 170 self-test lines into `src/hook/inject_all.cpp` where the `_Inject()` calls stood), and the 253 fuzz files and 158 files that still hold code of ours moved whole into the folders, to be dissolved in the cleanup round (the owner's call; IDEAS I60). `src/game/` holds 14 folders and, flat, the seven harness files, the runtime's two and the headers. Both gates read 0 differ (3,681 exception rows), the hosted shadow suite, the exe host and the moved image pass their self-tests with the suite's self-test lines the same and in the same order as before, and CI checks that every function is in its unit's file and that no group file is flat. [`source-layout.md`](source-layout.md) is the tree's reader. **The cleanup round (IDEAS I60) ran the same evening on that branch, before stage D, at the owner's word** (round doc 5, "The cleanup round, I60, as run"): the build takes `-fno-auto-import` (no `.refptr` slot between files of ours; the gate's baseline is `main` `7f215457` with the flag), 41 more callee seams went to their group's lowest function's file, each divergence's switch and its arming went beside the function that reads it (four agents, 70 files), and 39 files left as pure shells are retired - 119 files of ours stay. Both gates read 0 differ (1,881 exception rows), the three self-tests pass with the same 963 lines, the censuses hold no count higher. **It found a regression of stage B's that is on `main` until this branch merges:** checks that ask `IsEnabled` ran before the bind they test, so the reading row was never armed and `BOF3X_TEXT_SPEED=1`, `BOF3X_UNLEARNED_BLUE=1`, `BOF3X_ENEMY_INFO=1` and `BOF3X_NO_FAIL=1` each stopped the game at start; each check now follows its bind, and the game stops at start for any check that does not. **Stage D, the ten-route proof, ran that night** for stage C and I60 together (round doc 6, "Stage D as run"): 50 runs - the branch's build, `main`'s own, folded, moved to `0xA00000` and the 64-bit build on each of the ten routes - and no difference that follows the branch; what differs is on pages that differ between two runs of one build. The `orig4` reference pairs are stale against `main` and want recording again. Merged as PR #217 (2026-11-10; HANDOFF 14b).

**The FMVs decoded in-process, 2026-11-07 (DIV-0205, IDEAS I7 built; merged in PR #207).**
The owner's first play of the 64-bit build showed no Capcom movie (D407): Windows ships its Cinepak and Video 1
decompressors for 32-bit processes only, and MCI drew nothing. `Fmv_Play` now decodes both shipped AVIs itself
(`src/video`, written from the public format descriptions, nothing vendored), draws them into DIV-0035's
rectangle by GDI on the wall clock and plays the PCM stream through SDL3; the modal loop, the skips and the pause
are as before, and MCI is not called on either width. Every frame of the three movies is bit-exact against
ffmpeg's decode; the gates pass ([`replacing-mci.md`](replacing-mci.md) 8). The owner saw the Capcom movie
through it on the 64-bit build the same evening (owner-review); the 32-bit build goes through the same code and
has not been started since - one start of the released 32-bit zip covers it (beta-readiness section 4, item 2).

**Horis's desert directions say east in every Western layer, 2026-11-03** (issue #184, DIV-0203, merged as
PR #193 with issue #189's fade on 2026-11-03; STATUS called it unpushed until 2026-11-07). Capcom's Japanese says to turn east and keep going east when the
Evening Star is due west, spoken (AREA193 slot 17) and in the camp's note (AREA191 / AREA192 slot 108); the US,
European, PSP-EU, French and German discs each got some of those words wrong, and disagree among themselves.
`tools/loc_build.py` now corrects them in the layer it builds, by a rule table that names each message by
language, area and slot and holds its measured hash, so another disc revision is left as it is; the corrected
block is a kind-19 chunk beside the disc's own, and `BOF3X_OFF=DesertDirections` gives the disc's text back.
A layer gets it when it is rebuilt. Not played; the German wording is owed your eye (owner-review).

**The player reports of 2026-11-01..07, each fixed and merged:** issues #177, #178 and #179 (ScrubOasis, a
PSX-US + PSP-EU disc-built install) as PR #181 - the talk button at the faerie village's plaque read address 3
in an area with no passage list, Capcom's PC code (DIV-0197, D399); the dock's parts list 16 px under its hand on
a Western disc-built image, the West's box with Japan's margin (DIV-0198, D400); a screen-rectangle quad sampling
the texel past its far edge, the line under the ENGINE gauge and the crane button's border (DIV-0199, D198); and
a faerie's Chinese name read past its five-byte slot into the glyph trap, a crash on the village's boards
(DIV-0200, D401) - then the village deaths page's cause column at the Western discs' x (PR #182, DIV-0064
amended). Issue #185, the Desert of Death drawn as a band and the party only in the wide modes (PR #188: D402 the
wide ring over area 189's own view, DIV-0041 amended; D403 the exe host's cull bounds read as 0). Issue #189,
Weretiger's cross-fade drawing nothing (PR #193, D404, DIV-0142 amended: a palette set in the capture's frame
read from the CLUT strip), and issue #191, Station Myria's hologram in a box of the PC title's art (PR #194,
D405, DIV-0142 amended: kind 0x9D clears its page; the stripe at its edge the owner saw in play fixed 2026-11-07
as PR #208, the clear 25 x 49). D226, area 196's sand hill not drawn on a later showing in one session (2026-11-05, DIV-0182
amended). The owner's F5 in a battle drawing a corrupt menu and a load from it stopping the game (2026-11-06,
DIV-0145 amended: the menu's lines from `FIRST.DAT`'s pool, no backdrop in a battle; since 2026-11-27 the backdrop
in a battle too, its cells copied at `START.DAT`'s load and put in while the menu is open, DIV-0147 amended,
[`quicksave.md`](quicksave.md) QM.9). Area 198, Myria's chamber,
taken off the pillarbox list (2026-11-07, DIV-0041 amended). **And the owner's request, DIV-0204 (PR #202,
2026-11-05):** a second faerie village entrance on the desert map near Caer Xhan, off by default (Mods, Extras),
with its flower ring made at load from the player's own `AREA151.DAT`; played and approved ("That worked great",
"Looks good").

**The PC game folder leaves out the porting house's logo movie, 2026-11-02, merged as PR #186** (DIV-0202). The
owner's call: `tools/player_sources.py` copies `capcom.avi` and no longer `logos.avi`, so a game folder built from
the PC install starts as a disc-built one does. A `logos.avi` put in the folder by hand still plays.

**The exe-gap round, 2026-10-31** (merged as PR #176 the same day;
[`exe-gap-round.md`](exe-gap-round.md) 4a). Staged in the morning (re-measured: 71 distinct `gap` ranges, 20..51 a
build) and run the same day by five Opus agents: **AC** wrote `recipes/exe-gaps-accepted.tsv`, an answer and a
pointer for every `gap` row of a disc-built image, with a CI check; **AU** gave disc-only installs the loss tune
(DIV-0192, D320), blanked the empty save slot everywhere (DIV-0193), took the European disc's own eight area banks
(DIV-0194, D257) and did the disc-only review's notes; **PL** placed three more families from the discs and the six
Western layout fields as regional twins (DIV-0195, the owner's call), and made the Identify words the engine's own
(a psp-jp install drew no EXP label); **JA** built the `ja-JP` layer's kinds 7..15 from the Japan disc, so the PC
under `ja-JP` and the Japanese disc-only installs draw Japanese where they drew the port's Chinese or nothing (D280,
nine entries amended); **ST** made the image carry each gap's answer and the engine refuse, by default, a disc-built
image with an unanswered gap or one built by an older release (DIV-0101 amended; `BOF3X_EXEIMAGE_STRICT=0` runs
it). Gap rows a build are 40 / 41 / 44 / 44 / 18 / 18 / 16, all accounted, 9 pending for the owner. Every disc-built
install is rebuilt at its next start. **The end batch passed whole** (77 route runs on the seven rebuilt installs under
the default, the read watch at 0 of 60 ranges read, the PC install's state hash with no game-page difference; the
round doc's 9a). After it, DIV-0196: the Config screen's label column left-aligned at the row box under a Japanese
layer, the owner's rule on JA's sheets, seen and approved. Owed the owner: the listens, DIV-0195's boxes, the word
on a fresh orig4 re-record.

**Mt. Zublo and Mt. Levett passable on the world map, 2026-10-30 night, merged as PR #175** (`main` `43e98773`; DIV-0191,
switch `MountainPasses`; [`mountain-passes.md`](mountain-passes.md)). The owner's request of the evening: once the way
through is open, the two mountains should not need their area walked every time. Zublo's drawn walkway (four cells
beside the volcano's doors) is made passage from chapter 9, its doors' links armed on approach (the first build's
road faulted the plate's unbounded place search, now bounded in three maps' `PlateShow`), the strip's party members
drawn ahead; Levett's hidden blocking object is dropped once the party has crossed area 70 door to door, recorded in a
byte of ours in the save block (`+0x1040`). Read live on the owner's chapter-10 game with `tools/cell_peek.py`; six builds
by the owner's eye, approved ("Brilliant"). A child-era save keeps Zublo's wall.

**The consumables sorted by id, 2026-10-30, merged as PR #173** (DIV-0189, switch `ItemSortById`;
[`rest_2e.md`](rest_2e.md)). The owner's call: the Items screen's `NormalItem` / `CombatItem` rows only partition
the list by a flag bit and leave each half in pick-up order, so within each half the entries now sort by item id (the
EMI's order: healing, throwables, boosts, odds and ends, fish, Momo's parts). The passes, the other sorts and the
hand-arranging are unchanged; a hand-written type order is the possible next step. Headless: the `rest_2e` fuzz at 0
mismatches with the switch armed after the self-test. Not yet played.

**The dock's legend words, 2026-10-30 evening, merged as PR #174** (DIV-0190). The owner's new recording `shipPartsMenu.txt` reached the dock's parts menu (area 128) under en-US with its button legend still the area page's Japanese paint (○…決定 / ×…終了 / △…メモを見る), the one screen text no layer touched. Every Western disc repainted the three words on its own page and nothing else there (US / EU / PSP-EU `OK` / `End` / `Memo`, French `Fin`, German `Ende` / `Notiz`; the JP disc's page the PC's), so `loc_build.py` now carries the panel's word columns into `<tag>.AREA128.DAT` as DIV-0088 carries the village board's buttons, the icon column kept the port's for DIV-0137's cell reading ([`rest_3e.md`](rest_3e.md) 11.7). Seen in the replay under en-US, fr-FR and de-DE, and by the owner on their own install on 2026-10-31.

**The faerie village's speed, 2026-11-21, branch `cheats/faerie-speed`, merged as PR #273, `main` `fa008e33`, 2026-11-22** (IDEAS I71). **DIV-0243:** `cheat.faerie=n` / `BOF3X_FAERIE=n`, 0 to 10, a slider on a new Page 3 of the Cheats sub-tab: the village counts each battle since its stamps n times, and the clearing and building count adds n a battle; the battle count and the save are as they were. The catalog of the village's fifteen reads is [`cheats.md`](cheats.md) section 9. Headless: unset, the whole fuzz suite at 0 mismatches; at 10 and 0 the village's functions differ and nothing else. **Not played.** The Definitive Edition turns on two new behaviors (the owner's call): `FasterFaerieVillage`, DIV-0245, the speed 5 while the slider is at 1, and `ExamineAlwaysLearns`, DIV-0244, the learn switch; a mod added before this needs the patch added again. I72 (the Parch sellers) is PR #272.

**The learn cheat, 2026-11-12, PR #234** (`cheat/learn-always`, `main` `2da78ec2` merged in). The owner asked for the romhack's "100% learn chance" as a Cheats switch. **DIV-0226:** `cheat.learn=1` / `BOF3X_LEARN=1` makes `Battle_MemberRollByAction` `0x453910` answer 1 after its refusals, so a member that examines an enemy learns the skill it uses at the first use; a skill the party knows and a full list are as before, `Rand` is called as before, and the coin flip for a skill that cannot be learned (the "cannot be learned" notice) is not touched. A third group on the Cheats sub-tab's Page 2; off by default; a Fatal when the function is left as Capcom's. Headless checks in [`cheats.md`](cheats.md) section 8; **not played.**

**The no-fail minigames cheat, 2026-10-30, merged as PR #172** (off `main` `494c270a`, the PR #171 merge; DIV-0188; the two Cheats pages, a rope pull with the box on and the chop's count box seen by the owner on 2026-10-31). The owner's call: one switch, `cheat.no_fail=1` / `BOF3X_NO_FAIL=1`, under which a minigame cannot be lost, each minigame joining as a recorded route reaches it - the rope pull (`Area75_PhasePlay`'s judgment skipped) and the lighthouse valve (effect kind `0x45`'s, `EffectKind45_Tune` / `_Aim`) first, from the owner's two recordings of that morning (`ropeMiniGame.txt`, `lighthousePowerMiniGame.txt`, [`button-routes.md`](button-routes.md) 5), each seen to lose without the switch and go on with it. The cheats on two pages of the Cheats sub-tab (a third row of buttons, Page 1 / Page 2, the owner's word), the sub-tabs placed per tab. Headless: the `area_w1f` and `effect_2d` fuzzes differ in the three guarded functions alone under the switch, the whole shadow self-test at 0 without it; [`cheats.md`](cheats.md) 7. **The afternoon:** the chop joined the switch from the owner's `bunyanHouseChoppingMiniGame.txt` (`EffectKind55_Finish`, the clock effect's judgment), and the one-glyph word after the chop's count - the owner's catch in that recording - became DIV-0064's group 25: the West's own layout (the count alone in the narrower box) read off every disc's `AREA008.EMI` and PSP-EU's `BOOT.BIN`, the Japanese build's glyph only under its own layer ([`install-gap-labels.md`](install-gap-labels.md) 4.3's open row closed). **The well and the shisu joined the switch on 2026-11-03, merged as PR #198** (the owner's `vinegarMinigame.txt` and `shisuMinigame.txt`: `EffectKind8C_Fail` ends as the pass; the shisu's score raised to the best prize's, the owner's call). **Played with and working well (the owner, 2026-11-07 night).**

**The enemy-information cheat, 2026-10-29, merged as PR #169** (off `main` `628aa521`, the PR #167 merge). A player asked for every enemy's HP bar shown; the owner named the lever, the enemy record's "discovered" byte `+0x8F`, which the HP gauge and Identify's panel read and which the original copies from the save's "kind beaten before" bit set (0 for a boss). **DIV-0187:** `cheat.enemy_info=1` / `BOF3X_ENEMY_INFO=1` makes `Battle_SetupEnemy` and `Battle_PlaceBossActor` write 1, so every enemy and every boss shows its gauge and its stats from the first meeting; the save's bit set is untouched. A box on the Cheats sub-page beside Steal; off by default; a Fatal when a writer is left as Capcom's. Headless checks in [`cheats.md`](cheats.md) section 6; **played with and working well (the owner, 2026-11-07 night).**

**The relocatable-image round, 2026-10-28..29, merged as PR #168 (`main` `e839eaf7`)** (off `main` `15518394`, the PR #164 merge; stages A (census, address-independent state hash, loader design), B (every address in the source spelled as a VA placed by `Img` / `Code`, machine code identical throughout), C (the move, C1, and the binding, C2) and D (the audit, the docs, the rule); Opus agents in worktrees under `C:\Users\kerok\bof3x-runs\ri1027`, merged one at a time, the proof by the coordinator; `main` merged through PR #169 before it; [`relocatable-image-round.md`](relocatable-image-round.md), sections 2..5). **The image is movable** (IDEAS I44 stage 3): the base is read at run time, `.data`'s pointer words are rebased at load, and the code words are bound by name to places of ours - `(top << 24) | VA`, a table of jumps (`src/hook/bind.cpp`) - so the **entry-stub page is gone** and `.stub` is a no-access trap. **What the player sees: nothing changed** - `bof3x.exe` stays at `0x400000`, and its state hash matches the references on all ten routes; the developer switch `BOF3X_IMAGEBASE=0xA00000` (the developer launcher, which fences the linked span) runs the same ten routes hash-equal to `0x400000`, and a quicksave across bases is refused. Stage D found two defects and fixed both (`BOF3X_MP3_COMPARE` reaching Capcom's decoder, now refused in `bof3x.exe`; a place handed to `PatchBytes`), the PR's day a third the gate had not run for (the hosted shadow suite's fault in `field_misc`'s fuzz: `draw_pool`'s pointers initialized in an order the move made unspecified, now null until the switch), and `tools/reloc_bare.py --check` (CI) refuses a new bare image address. No ledger entry: no behavior a player meets changed. **Owed the owner's eye: nothing player-visible**; the open items are in the round doc's section 5 "Left".

**Stage D of the ledger-fields round, 2026-10-28, merged as PR #164 (`main` `15518394`)** (off `main` `de7aeb3d`, the PR #162
merge; three Opus agents D0, D1, D2 one worktree each under `C:\Users\kerok\bof3x-runs\lfd1028`, merged one at a
time, the proof by the coordinator; [`ledger-fields-round.md`](ledger-fields-round.md)
section 5's four "as run" subsections). **The player's switch exists:** `BOF3X_OFF=<names>` (ini `off=`, the
`BOF3X_ORIGINAL` list syntax) is read by both hosts for the code names - a `PatchBytes` or `RetargetCall` name,
whose original path is in our code - so the 67 former `cheap` entries are `Player: yes` (126 `yes`, 28 `costly`,
30 `never`; `cheap` retired, the checker refuses it). A known name the start did not ask for (a language layout
under another language) is logged; an unknown name or a detour's stops the game (`src/hook/code_names.h`,
generated and gated). **The registry:** `tools/ledger_registry.py` writes `src/launcher/ledger_registry.h` from
the six fields (CI refuses a stale header) and `presets` is the reference the launcher must match. **The
presets:** `preset=recommended|shipped|repaired|playstation` in `bof3x.ini`, a Preset sub-tab under Settings that
lists what the chosen one changes for the chosen language and install, applied at launch on top of the ini (code
names into `BOF3X_OFF`, `env:` switches set, `ini:` values sent in place of the player's and the controls grayed);
a preset only turns entries off; the PlayStation preset leaves `Toward: none` alone (the owner, 2026-10-28) and
turns off the `psp`-only entries, one today. **D395 fixed** (`scale=` named is always sent, empty follows the
display; DIV-0036 amended). **The proof:** ten routes, the exe host under `BOF3X_OFF` against the hosted build
under `BOF3X_ORIGINAL` with the same 66 names, identical on every page but the DirectSound page, which a repeat
of either side shows to be run-to-run noise under the list. **New: D396** (the hosted fuzz's rows assume their
switch on). Owed the owner's eye: the Preset page.

**The ledger-fields round, 2026-10-28, merged as PR #162** (off `main` `ac1682fe`, the PR #161 merge;
LF0, four groups, an audit and a fix agent, Opus, one worktree each under `C:\Users\kerok\bof3x-runs\lf1027`,
merged one at a time; [`ledger-fields-round.md`](ledger-fields-round.md), the
three "as run" sections). **Every ledger entry now carries six machine-read fields** - `Switch:`, `Default:`,
`Player:`, `Toward:`, `Languages:`, `State:` - and `tools/ledger_check.py` refuses an entry without them, a switch name
nothing in `src/` or the launcher reads, or a `Player:` the names do not give; `tools/ledger_switches.py`
measures every switch name's class from the source (in CI). Over the 184 entries: **59 a player can switch
today, 67 `cheap`** (the original path is in our code; stage D's `BOF3X_OFF` makes them a player's), **28
`costly`** (the original is Capcom's function alone; left, the owner's call 4), **30 `never`**; 90 list `psx`,
16 `psp`, none `pc`. The sixth, `Languages:` (the owner's call, 2026-10-28), names the engine's tags an entry
acts under (`any` for 137, a list for 47) so that the launcher's language pick, not a preset, decides where a
language entry is on. No behavior changed. Four `Reversible?` lines were corrected from the code (DIV-0006,
0012, 0087, 0150), DIV-0037 is counted withdrawn, and one defect came of it: **D395**, `scale=2` in `bof3x.ini`
cannot pin a window at k = 2 on a scaled desktop (the launcher's; fixed by stage D, above). Merged as PR #162.

**The away day, 2026-10-27, on `away1027/integration`** (off `main` `e84aaf6d`, the PR #156 merge; four Opus
agents and a coordinator while the owner was away; merged as PR #158 the same evening). The evidence is in each
agent's doc; one line each:

- **`lang`:** `exe_own.py`'s `language` name rule now covers only its symbol's own bytes. Area 9's entry script
  places on both PSPs from their `AREA009.EMI`; the byte the rule had hidden in the faerie village (areas 178..182,
  184, 185, the four Western PSX builds) is talk script 6's message number, which the Western discs set differently
  (`0x6D`; the PC and the JP disc `0xE1`) - [`install-gap-labels.md`](install-gap-labels.md) 9 and 9.1. The
  `exe_twins.py` tie-break that places it (agent `twins`, the same day; `install-gap-labels.md` 9.2): between
  equal holders the map continues the segment before in its own file, every Western image holds `0x6D` in all
  eleven areas, `placed_differ` +7 per Western build and nothing else moves; `exe_maps/` carries only the
  rule's effect, since a full survey re-run brings an unrelated pass-2 drift (9.2) that wants its own read.
- **`desc`:** the descriptor-table rule, 7.8's "left" ([`exe-import-engine.md`](exe-import-engine.md) 7.11): each
  build's own `Area_Descriptors` found by shape, the fishing spots' `+0x30..+0x43` (areas 89 and 129) placed on the
  five PSX builds, `placed_differ` unchanged, the `fishing-spot-input-flags` hole gone from `data-known.toml`; a
  crafted save opens both spots on a US-only install frame for frame as on the PC.
- **`stp`:** the bit-15 census on fourteen more routes and the sweep's member side
  ([`stp-census.md`](stp-census.md) 6): the world map's button legend is the first family that mixes the two kinds
  of texel, so DIV-0160's per-texel draw stands and the per-primitive fallback is ruled out; no frame is wrong.
- **`sweep`:** the enemy and item sides identical on the PC, US-only and PSP-EU-only installs; `--kind` sweeps by
  enemy kind, 26 ids cast by their own kind, the PC and the US-only install equal to the frame; Nue Stomp cast by a
  real Nue does not stall (the Gooey's stall was the harness's) - [`spell-sweep.md`](spell-sweep.md) 10 and 11.
- **The coordinator's batched validation** (self-tests, every check, `data_diff.py`, the recipe chain regenerated
  once over the seven discs): see the integration's final commit message.

No DIV or D number came of it. The owner's calls and looks are in [`owner-review.md`](owner-review.md) (the
2026-10-27 lines).

**Merged since the reading-row round, everything through PR #161** (`origin/main` `ac1682fe`):

- **The spell sweep** (PR #155, [`spell-sweep.md`](spell-sweep.md)): `tools/spell_sweep.py` casts every ability,
  enemy-only skill and consumable in the `combat` route's fight made endless, six shots a cast, with the gap watch on
  a disc-built install. **Its fix wave** (PR #156, `main` `e84aaf6d`): Paralyzer's crash through a null cue table
  (D102, DIV-0183), Super Combo's prompts on disc-built installs (label group 24, D393), the harness's Howling stall
  (D391), Foretell's blank box settled as the game's design, the effect, boss and scene `game-value` rows read at
  their twins and twelve placed ([`exe-immediate-places.md`](exe-immediate-places.md) 7), the revives over a fallen
  member, and the PSP-only install's revive halo (D394) and Simoon's dusts (D245).
- **The ledger-fields and relocatable-image rounds staged** (PR #157, docs only;
  [`ledger-fields-round.md`](ledger-fields-round.md), [`relocatable-image-round.md`](relocatable-image-round.md)):
  the ledger-fields round run and merged on 2026-10-28 (PRs #162 and #164, above); the relocatable-image round
  run 2026-10-28..29 and merged as PR #168 (above).
- **After PR #157:** the away day (PR #158, above); D42, the world map's opaque dial, drawn semi-transparent as on
  the PlayStation (PR #159, DIV-0184); the boss sweep (PR #161, [`boss-sweep.md`](boss-sweep.md)): the `battle ID` op,
  crafted pre-fight saves and `spell_sweep.py run --fight`, fifteen fights played to the death on PC, US-disc and
  PSP, six of the seven boss-only skills cast by their own boss.
- **Build-difference prevention** (PR #147, `main` `95ef451a`): the static data diff
  ([`data-diff.md`](data-diff.md); `data_diff.py check` in CI, so a recipe regeneration needs a `data_diff.py run`
  over the seven discs), the every-door sweep ([`door-sweep.md`](door-sweep.md): 1,520 doors driven, the PC and the
  disc-built install agree), and area 135's crash, Capcom's port reading address 3 through a never-placed marker
  after a save in zones 4, 6 or 7 (DIV-0180).
- **Issue fixes:** #149, Bone Dance's beat lengths on disc-built installs and area 108's cart put back at the area's
  load (PR #151, DIV-0182); #142, the dragon-zombie puddle drawn whole (PR #145, DIV-0125 amended) and Ryu's turning
  in the Dauna Mine exchange, the port's stale cell-texture cache (PR #148, DIV-0181, D360); #132, Garr's spear over
  Ryu at the camp (PR #146, DIV-0071 amended); #141, Garr's block in Angel Tower, the model box (PR #171, DIV-0071
  amended again, D398); #152, the faerie board's Yes / No tile (PR #154, DIV-0027 amended);
  #139, #130 and #134, a disc-built install's missing or wrong exits (PRs #144 and #136,
  [`exe-import-engine.md`](exe-import-engine.md) 7.8, 7.9); #121, the lift stall under instant text (PR #135,
  DIV-0158's pacing floor, D357) with the console flash's 32-bit wrap (DIV-0178, D358); #118 and #120 (PR #129,
  D355, D356, DIV-0177); #133, fight 26's turn count (PR #137); #127, the battle banner's Latin count (PR #131). A
  player's disc-built install needs the rebuild for each importer fix (`importer.py stale` names `exe`).
- **The rest:** the launcher's text in ASD-STE100 and the Renderer box removed (PR #125, #124); a skill the party
  can still learn named in blue, off by default (PR #138, DIV-0179); a faster upgrade (PR #150); the Sunder loop
  (PR #126, DIV-0176, the owner's look taken); **the sound-layer round** (PR #122,
  [`sound-layer-round.md`](sound-layer-round.md), DIV-0169..0175: the PlayStation's positional sound, pause and cuts
  back - **signed off by the owner, 2026-11-11**) and the twin-diff remainder beside it (PR #123,
  [`twin-pairs-check.md`](twin-pairs-check.md)); fix wave 1023 (PR #117, DIV-0161..0168); the PlayStation verdict
  pass and the twin-diff round two (PRs #115, #116, D335..D347); the bit-15 round (PR #114, DIV-0160,
  [`stp-blend.md`](stp-blend.md)); Amalgam's melt (PR #112, DIV-0159); faster text (PR #110, DIV-0158).

**The reading-row round, 2026-10-22, merged as PR #106** ([`reading-row-round.md`](reading-row-round.md), issue
#97, IDEAS I21 and I50 built). The dialogue box draws an optional **reading row** over each text row: composed
messages in kind-18 side chunks keyed by slot, the arena's text never rewritten, two row pairs a page at pen y 2, 9,
21, 28, F4 hiding the readings ([`reading-row.md`](reading-row.md)). **Furigana** (DIV-0155) built on the player's
machine from their `ja-JP` layer ([`reading-row-builder.md`](reading-row-builder.md)); **a second language**
(DIV-0156), every ordered pair of held languages ([`reading-row-second.md`](reading-row-second.md)); **mods**
(DIV-0157), the launcher's Mods tab, the furigana readings the first mod ([`mods.md`](mods.md)). Findings
D326..D332. **Owed:** the owner's play ([`owner-review.md`](owner-review.md) 2026-10-22), the readings follow-on
(the agent pass ran, [`readings-audit.md`](readings-audit.md): 178 candidate rules for the owner's approval; the
lexicon and the fugashi compare still to do), SudachiPy for a player's build of the mod (not bundled: the release
gate).

**The wide-ring round, 2026-10-21, merged as PR #104** (off `main` `31249d0c`, which took PR #103, a
cleanup with DIV-0149 and DIV-0150; then PR #105 regenerated the recipes;
[`wide-ring-round.md`](wide-ring-round.md), its section 6 every owner call, section 9 the end batch's gate). In the
wide modes the field's draw walks the PSP's 33 x 58 view ring - Capcom's 28 x 56 kept at every width for the logic,
a draw-only rim beside it, `BOF3X_WIDE_RING=0` the reversal (IDEAS I37, [`wide-ring.md`](wide-ring.md)); effect kind
0xD's slide and area 172's shade are drawn mapped onto the wide picture, their logic untouched (I38,
[`wide-sweeps.md`](wide-sweeps.md)); areas 31 and 90 are pillarboxed, the owner's list (198 taken out 2026-11-07)
([`narrow-pillarbox.md`](narrow-pillarbox.md)) - all three DIV-0041 amendments; area 175's table faerie is drawn over
its table (DIV-0151, D300, [`faerie-fix.md`](faerie-fix.md)); Garr is drawn under the camp's fire in two more camps
(DIV-0071's third amendment, D301, [`garr-fire.md`](garr-fire.md)). D292 narrows to kind 0x8D's first frames (the
owner accepts the rest). Area 194's first-visit crash was the crafted save's, Capcom's `Leave` on an empty party; no
guard ([`area194-entry.md`](area194-entry.md)). Crafted chapter saves (`tools/chapter_jump.py`, group CS) reached the
far-camera scenes and the pillarboxed areas for the captures. **Owed: the owner's play of each change**
([`owner-review.md`](owner-review.md), 2026-10-21).

**`main` was `dc921a0c`** before PR #103 (2026-10-21): since `61023304` it took the typed-data round's stage C (PR #100, below; no
behavior change, the machine code identical) and the reading-row round's staging (PR #101,
[`reading-row-round.md`](reading-row-round.md): furigana, IDEAS I21, and a second language, I50, in a half-height row
above each dialogue row; group SL's census [`second-language-census.md`](second-language-census.md) run and the
owner's calls on it taken; the rest of stage A not launched). **2026-10-21, a cleanup:** every worktree but the main
checkout removed and every branch but `main` deleted, local and on `origin` (each one found merged by `git cherry`
first); the older harness roots in the user folder deleted by the owner, the stage C and reading-row scratch kept under
`C:\Users\kerok\bof3x-runs\` (`c_typed`, `r_ruby`).

**2026-10-20** (`fix/d266-title-mark` and `docs/handoff-1020`, merged as PRs #98 and #99): a
Western disc-only install draws its disc's title mark (D266, DIV-0101's `titlemark` rule) and rolls its own release's
staff roll (DIV-0148, D323: the roll differs by release - US, PAL, Japan = PC - and follows the language played, as
kind 17 of a Western layer, since `.data`'s pointer words stay the PC's). The recipes are regenerated with the second pairing
pass's rows (`gap` rows 49..74 per build); what is left before `BOF3X_EXEIMAGE_STRICT=1` can be the default is framed
in [`exe-gap-round.md`](exe-gap-round.md). The quicksave refuses a load across the original Chinese and a translation
(PR #96). The ten state-hash pairs are re-recorded (`cn_<route>_orig3`); ours differs from them only by ledgered
changes, each shown with the change off ([`state-hash.md`](state-hash.md) 6).

**The typed-data round, 2026-10-19..20** ([`typed-data-round.md`](typed-data-round.md), IDEAS I44 stages 1 and 2): our
code's reads of Capcom's data image become named, typed accesses, with **no behavior change**; the proof throughout is
`tools/codegen_same.py`, every object disassembling the same as the baseline build's, so no run of the game was needed.
**Stages A and B are on `main`** (PR #94): the globals typed (488 new `symbols.toml` `[[data]]` entries, widths by
`tools/data_widths.py`), the nine record families (`src/game/records.h`, every offset static-asserted), the census
(`tools/data_census.py`, a CI ratchet), every global site by `tools/typed_convert.py` and the record sites by seven
file groups, each part re-derived by an independent agent and a family audit after; raw data sites 50,943 -> 27,394.
The PR also carried the install-gap round's second pairing pass ([`install-gap-pairs.md`](install-gap-pairs.md) 8).
**Stage C is on `main`** (PR #100, merged 2026-10-20 as `cc019988`; the smoke run passed the same day - both self-tests, the combat route identical to `main`'s build on every tick;
[`typed-data-stage-c.md`](typed-data-stage-c.md), each step as run in the round doc's section 3): C0 one shared
views header (`src/game/record_views.h`) in place of seven dialects of per-file helpers; C1 the types (a shared
0x80-byte `SpriteHead` the five sprite families derive from, the audits' renames, views for fields that change
meaning, new structs for the character and community records, the GPU packets, the effect sub-pools); C2 the sites
they unlock by seven groups (27,408 -> 19,705); C3 the module-only entries, the pointer cells retyped, and a naming
pass by meaning; C4 the tables as `records::` arrays and blocks, the damage scratch block renamed `SharedScratch`
with its per-function names kept as typed per-file aliases (the owner's calls, 2026-10-20), the data image as one
generated `GameData` struct (0x37B000 bytes from 0x5C4000, 2,965 members, each address `static_assert`ed against
`symbols.toml`), and the strict CI rule (`data_census.py --strict`: a raw site in `src/game` fails unless
`analysis/typed_left.tsv` lists it with a reason; 27,327 exceptions). Every typing pass had a read-only family audit
by other agents (the gate cannot see a pointer typed as the wrong struct), and C2's and C4's findings went through a
fix branch. The census reads **27,389** (27,390 before main's PRs #96 and #98 were merged in): up from 18,630 after C4's fix branch because it now counts `<Name>_addr` accessor
spellings and `rv::Bytes` subscripts too, a wider count, not a regression; every site has a reason.

**The quicksave round, 2026-10-19** (`quicksave/round`, merged as PR #95; [`quicksave-round.md`](quicksave-round.md),
[`quicksave.md`](quicksave.md)): save states. F6 saves the whole game state between two logic frames - the data span,
the task stacks and three participants' records (our statics, sound, graphics) - into a rotating set of sixteen
quicksaves (`BISLPS10..1F.DAT`), F7 restores the newest to the frame, and F5 opens a load-only menu drawn as the title's
load screen (DIV-0145..0147); the save list is split from the quicksaves and bounded (DIV-0146, fixing D322).
`bof3x.dll` now links at a fixed base. Proven by the state hash (no page of game state differs after a restore beyond
two by-design words) and by 22 pixel-equal capture pairs over six routes, two conditions, the PC, US disc-only and
PSP-EU installs and wide mode, in-process and across processes. Not yet played by the owner.

**`61023304`** (2026-10-20: PR #96, the quicksave's language guard; PR #98, D266's title mark and DIV-0148;
PR #99, the day's docs - over `56d81b42`: the typed-data round's stages A and B, PR #94, and the quicksave round,
PR #95). Before that, `19180e63`: the button round (PR #85, below) and the event battles' own music on
disc-only installs (PR #86, D316); sprites flagged for capture drawn into VRAM, restoring Amalgam's melt (PR #87, D317 /
DIV-0142); Ryu's dream silent as on the PlayStation (PR #90, D318 / DIV-0143); the install-gap round (PR #91,
[`install-gap-round.md`](install-gap-round.md): disc-built images from the player's discs, the read watch, D279 and
D321; its live end batch passed on every install kind, 2026-10-18); the jukebox's eleven recorded streams, the staff
roll's *Pure Again* among them (PR #92).

**The button unification round, 2026-10-17** (`buttons/round`, its end on `buttons/round-end`; merged as PR #85;
[`button-unification-round.md`](button-unification-round.md)): one table, `σ`, read from the save's Config, decides
every button the game names or tests. Menus confirm on Speak's button and cancel on Action's (DIV-0133); an install
starts with the Config of the release it was built from, the PC's own data counting as Japan's (DIV-0134); the world
map's legend draws the buttons as glyphs with no key names (DIV-0135), the fishing banner's labels (DIV-0136), the
dock's legend (DIV-0137), the item lists' L1 / R1 corner (DIV-0138), the hard-coded tests (DIV-0139) and the dialogue's
button mentions (DIV-0140) all follow it; PSP-EU's Config screen has its words (DIV-0141, D246). With the Config
untouched nothing changes on a PC install; RC's routes measured it identity and swapped on four install kinds
([`button-routes.md`](button-routes.md) 9..9.2). Riding along: D312 (the Controller panel's crash with no layer),
D313 (the disc-only fishing records), the capture's late-pass fix. **Owed:** the minigame starts (RC's placed saves,
the owner to record) and the owner's eye on the contact sheets. `main` (`b5ee8bdd`) has PR #81
(`install/recipe-version`, `v0.1.0-alpha.4`'s notes) and PR #82 (the fishing panel's duck, DIV-0132 / D308).

**Installs against the release, and what a one-source install lacks, 2026-10-17** (`install/recipe-version`, merged as PR #81,
[`install-staleness.md`](install-staleness.md), [`install-gap-census.md`](install-gap-census.md)): every piece of an
install's cache records what it was measured to read (the functions of `tools/` that ran, the module values they
name, the recipes and fixtures opened); `importer.py stale` says which pieces a release would make differently, the
launcher asks once per release, and setup rebuilds only those (a no-change setup 270 s -> 62 s, measured). The census
gives every byte a disc-built `.data` image lacks a status, and a byte scan of each of the seven one-source images
against the PC's (`tools/exe_scan.py`) finds nothing beyond the gap and language rows: the recipes are current, no
`none` byte hides a PC value. Its P1 fixes that need no owner are in (D310, D311, D278, D267, D268; DIV-0101
amended), and the PSP-only title's logo is cut where the PSP's art lies (D256, DIV-0131). Captured, not played by the
owner. Before it, `main` (`85b46618`) took the PSX-only player reports #77..#79 (PR #80: D282, D306, D307 / DIV-0130) and
`v0.1.0-alpha.3`, the first release with signed binaries (PRs #72, #74).

**The player install, 2026-10-15** (`install/sources-gui`, [`install-sources.md`](install-sources.md),
[`install_process.md`](install_process.md)): the launcher's **Sources** page - a first run with no install opens
it; the player adds the PC folder, a PlayStation `.cue`/`.bin`, a PSP `.iso` or a `.zip` of one; the importer
checks it against `fixtures/*.files.tsv` and builds the home's `game\` and `cache\` - and a release zip
(`tools/make_release.py`, 58.9 MB) carrying python.org's embeddable Python, so a player installs nothing else. The
home is the launcher's folder (or `BOF3X_HOME`); every older path and flag still wins. Measured end to end from the
release zip with no system Python: the US disc's zip added on the page, built in 205 s, the settings opened on
en-US. The release workflow (`.github/workflows/release.yml`, a pre-release on a `v*` tag) has made
`v0.1.0-alpha.2` and `v0.1.0-alpha.3` (signed through Trusted Signing); the owner has played a PSX-only install
(the reports of 2026-10-16, fixed in PRs #73 and #80).

**Phase 0 is done: our code runs inside the game.** A launcher starts the
player's own `BOF3.exe` suspended and loads `bof3x.dll` into it; a five-byte
detour hands one original function at a time to a reimplementation; and
`symbols.toml` generates the header that makes taking over a function a
four-line change with no edits to its callers
([`SCAFFOLDING.md`](SCAFFOLDING.md)). The exit test passed 2026-09-19 with
`File_Read` `0x5A7470`, under llvm-mingw, in both directions of the A/B switch.
**10,088 functions are ours on `main`** (`inject: 10088 ours` from the exe host at `a7c7a9e5`, 10,087 in a hosted run; the game's own code all ours since the platform round's step 3, PR #43,
[`platform-round-2.md`](platform-round-2.md): the C runtime's fourteen entries and the two game functions no
catalog held; the complete hidden-start scan says the game's own code is now all ours). The rest of that week
merged as PRs #44 (the unified-data round: the importer, the exe tables by build, the BCP 47 tags, DIV-0086),
#45 (`loc_build all --discs`) and #46 (the PlayStation's music from the disc, DIV-0087), and the owner's play
reports of 2026-10-07..08 as DIV-0082..0085. **On 2026-10-10 the four PRs were reviewed and the findings fixed** ([`review-2026-10-10.md`](review-2026-10-10.md),
merged in PR #47 with the faerie village's text; PR #48 the same day read the PSP-only build). **The afternoon of
2026-10-10 ran the testing catch-up and built the four no-owner items** (HANDOFF's items of that day,
`cleanup/testing-catchup-1010`): the language and layer self-tests pass, the importer's cache is built and installed,
the state hash is identical to Capcom's code on every tick (the 2026-10-05 route pairs went stale with the owner's
saves and were re-recorded); the engine reads the cache (DIV-0089), step 8's engine half is begun, a language layer
builds from a disc alone (DIV-0090), and DIV-0081's loop table is 39 rows pinned to the sequence's periods - nothing
of it played or heard yet. **The evening of 2026-10-10 replaced the MP3 decoder** (`platform/mp3-decoder`, DIV-0091,
[`mp3-decoder.md`](mp3-decoder.md)): minimp3 behind the music seam, compared against Capcom's on all 177 MP3s in
one process - same shape everywhere, Capcom's the less accurate by ffmpeg's verdict, and its stale end-of-stream
count found (D240, mirrored for now); heard by the owner 2026-10-11, no difference (DIV-0091). The decoder's 200
functions are no longer called; since state 3 (#53) `bof3x.exe` maps no code of Capcom's at all, and only the hosted
build still runs Capcom's start-up, per-thread data and the software renderer's converters. The
C runtime's remainder followed the same evening on `crt/allocator` (over the decoder's branch and
`crt/atoi-and-startup`): `Crt_atoi` and `Crt_sscanf` exact, `malloc` / `calloc` / `free` the toolchain's as a set,
19 runtime entries ours and two left for the cutover ([`crt-rest.md`](crt-rest.md); the start-up read in
[`crt-startup.md`](crt-startup.md)); `inject: 10086 ours`. **PRs #49 and #50 merged on 2026-10-10 night** (`main` `a30f1916`), and the
night's branch `platform/state2-prework` (merged as PR #51 on 2026-10-11) held the prework for states 2 and 3: `MoveCmd_Move`
`0x578C10`, the one game function still Capcom's, taken (`inject: 10087 ours`; `tools/owned_sweep.py`); the seven mid-function
code pointers read as numbers; the state hash address-independent (`BOF3SH3`); the main thread's stack measured (Windows gives
256 KB; our toolchain's start-up sets the x87 word to 0x037F - state 3 must set 0x027F); the code page audited. **Two music
defects of the owner's route fixed the same night:** every fade had stalled after one step since DIV-0047 (DIV-0028 amended:
the step keys on `Frame_Counter`), and the port never resumed the field's music after a fight nor played it on a load of a
save without a track (DIV-0092: the area's own track) - the owner: "that sounds correct now"; **and the true resume at the
song's position, the PlayStation's behavior, merged that night and heard on the morning of 2026-10-11 with its fade at half
a second: "excellent"** (DIV-0092 amended; the fanfare loop `165` of DIV-0081 heard on the MP3 path: "much better"). **State 2
is proved** ([`state2-proof.md`](state2-proof.md), 2026-10-11): of 550 starts not ours armed over the ten routes and the
attract sequence, 37 entered, every one at logic frame 0 - nothing of Capcom's runs after the entry point's hand-off. The
state hash's two-build check under an overlay passed the same morning once the 17 words the battle's messages fill joined
the slots ([`state-hash.md`](state-hash.md) 7). **Merged since, 2026-10-11..12:** PR #51 (the state-2 prework), #53 (state 3:
`bof3x.exe`, no code of Capcom's mapped, DIV-0094 / 0095), #52 (the launcher's Jukebox), #54 (the event battle's music
restart), #55 (the disc-only round, DIV-0096..0102) and #56 (the PSP-only round, DIV-0103..0114) - `main` `a7c7a9e5`.
**The night of 2026-10-12** (`cleanup/abc-crash-1012`, merged as PR #57, `main` `d0d9162a`): the areas 16 / 45 crash does not reproduce on any of
seven installs; the A/B/C sweep of ten routes found no regression and four defects of the disc-built image, D260 among
them a crash (PSP-EU, the faerie village) - all four fixed by `twin` rows, with D258 / D259 (the PSP's trees, PSP-EU's cell
hooks) ([`abc-sweep-1012.md`](abc-sweep-1012.md), [`abc-sweep-1012-fixes.md`](abc-sweep-1012-fixes.md)).
**On 2026-10-13, the owner away** (`platform/more-hardening`, merged as PR #58; PR #59, D270's crash held by
DIV-0121, after it - `main` `11e2cfe9`): fifteen agent branches merged one at a
time - the disc-data inventory and its policy (DIV-0115), D56's repair (DIV-0116), four label groups
(DIV-0117..0120), the village's stats, the WAV dump, the us and jp sweeps, an eye batch - and D266..D289 numbered;
nothing of it played by the owner ([`HANDOFF.md`](HANDOFF.md) lists them; the questions in
[`owner-review.md`](owner-review.md)).
**The ultrawide round, 2026-10-13..14** (`wide/ultrawide-round`, pushed for review, PR #60;
[`ultrawide-round.md`](ultrawide-round.md) 5a, 5b): a fixed **21:9 mode**, `BOF3X_WIDE=2` (560 x 240, 120 columns a
side, the launcher's three-way box), beside 16:9. Its census and state hash found the wide picture changing *logic*
at 16:9 since 2026-09-30, by three causes, now each split so the picture widens and the logic stays Capcom's: the
off-screen flag (bit 7 at Capcom's bound at every width), the band cells' `Rand` (D283) and the windows' slide-off
bounds (the faster slide) - DIV-0041 amended. With them, the eleven hash routes and `dolphinBoss` keep narrow's
`Rand` and game pages at 16:9 and 21:9. Also four Capcom culls widened, the 16:9 re-staging of the scenes' edge
actors (DIV-0122), case zero as the PSP stages it (DIV-0123), the 21:9 hide in field scenes (DIV-0124); and the
restorations met on the way: Depress's swirl and the fishing pedestal (the frame grab, DIV-0125), the lighthouse's
rays (the GTE's identity, DIV-0126; D215, D243), the bulb's filament and the camp's fire (DIV-0071 amended twice).
The owner approved the rays, the swirl and pedestal, case zero's walk and the campfire (2026-10-14); the faster slide
is not yet seen. Defects D290..D301; the owner's calls in [`owner-review.md`](owner-review.md).
#54 was heard by the owner (2026-10-11 night); the disc-only and PSP-only installs were watched in the end batch
(2026-10-12), not played; the Jukebox is in the owner's regular use ("it's great", 2026-10-12 night); state 3's icon and window are not yet looked at
([`owner-review.md`](owner-review.md)). The catalog has 10,246 starts; at round fourteen's cut 1,341
of the game's own functions were left, the rest of what is not ours being
the platform and library layer (533) and jump-table cases (210) -
round fourteen's section 0. The spell round counts pointer-reached starts
the ~2,952 recorded never had, since `pe_funcs.py` misses every function
reached only through a pointer ([`attract-remaining.md`](attract-remaining.md)
§3). Every round's rows below are on `main`. How they arrived, one row
a wave; the detail - controls, batch results, the defects written down - is in
each wave's own doc, and the counts are the ones the batch reported, not
re-derived:

| When | Wave | Added | Ours after | Batch | Doc |
|---|---|---|---|---|---|
| 09-19..20 | Stage 1 by hand: the file layer, the texture cache, the first logic, the PSX library layer | ~130 | | oracle, dumps, frame hash | this section, [`psx-library-layer.md`](psx-library-layer.md) |
| 09-20 | The text path | 3 | | fuzz | [`dialogue-localisation.md`](dialogue-localisation.md) |
| 09-21 | The draw-order pass's callees; map-cell handlers; attach handle and draw key | 16 + 4 + 2 | | `ab18`, `ab19` | [`sprite-draw-order.md`](sprite-draw-order.md) §12-17 |
| 09-22 | The movement-script interpreter and the object update | 21 | | `ab20` | [`movement-script.md`](movement-script.md) |
| 09-22 | Five groups: field frame, kind-2, object kinds, map layers, mode tasks | 52 | | `ab21` | [`field-frame.md`](field-frame.md) and siblings |
| 09-22 | Seven groups: field modes, events, frame callees, title states, map scroll, blocked test | 119 | | `ab22` | [`field-modes.md`](field-modes.md) and siblings |
| 09-22 | Round 3: message box, window/task, mode flow, move commands, sprite pose | 140 | | `ab24` | [`takeover-queue-round3.md`](takeover-queue-round3.md) |
| 09-22 | Round 4: area entry, item use, sound, glyph draw, Direct3D handlers | 101 | | `ab25` | [`takeover-queue-round4.md`](takeover-queue-round4.md) |
| 09-23 | Rounds 5 and 6: the attract queue closed at 0, the shop route | 222 | 789 | `ab26` | [`takeover-queue-round6.md`](takeover-queue-round6.md) |
| 09-23 | The display overhaul: `Display_Setup`, WinMain, WndProc, `Fmv_Play` | | 796 | `wm1`, `wm1b` | [`window-modes.md`](window-modes.md) |
| 09-23 | The world-map route's front: HUD, needle, sky backdrop | | 807 | | [`world-map-hud.md`](world-map-hud.md) |
| 09-24 | Round 7: the battle engine in ten groups | | 1,020 | wave 2 | [`takeover-queue-round7.md`](takeover-queue-round7.md) |
| 09-24 | `Fmv_WndProc`, the pad's `DInput_Init` / `Pad_Read` / `DInput_Shutdown`, and `Config_DrawControllerRow` (DIV-0051) | | 1,025 | | [`controls.md`](controls.md) |
| 09-25 | Round 8: the three routes' pointer-reached functions, the all-calls traces never armed, in 22 groups (the battle engine's phase, enemy AI, object and window states; the shop overlay, the field menu, the world map's areas, the event script's leader) | 440 | 1,465 | `r8` | [`takeover-queue-round8.md`](takeover-queue-round8.md) |
| 09-26 | Round 9: the task scheduler (EA), the spell harness and Steal (SH), the harness folded (HX) | 11 | 1,476 | `r9` | [`takeover-queue-round9.md`](takeover-queue-round9.md) |
| 09-26 | Spell wave 1: the effect library and MAGIC071..110 (L, S16..S25) | 527 | 2,003 | `r9` | [`takeover-queue-round9-spells.md`](takeover-queue-round9-spells.md) |
| 09-26 | Spell wave 2: the cut content (C1..C3), the engine rows (E), MAGIC114..143 (S26..S31) | 465 | 2,468 | | [`takeover-queue-round9.md`](takeover-queue-round9.md) section 9 |
| 09-26 | Spell wave 3: MAGIC001..044 (S01..S08) | 377 | 2,845 | | [`takeover-queue-round9.md`](takeover-queue-round9.md) section 10 |
| 09-27 | Spell wave 4: MAGIC045..069 (S09..S15) | 320 | 3,165 | | [`takeover-queue-round9.md`](takeover-queue-round9.md) section 11 |
| 09-27 | Spell wave 5: MAGIC144..227 (S32..S38) - the spell round complete, every `Magic_Rows` overlay ours | 345 | 3,510 | `r9` re-recorded at 3,164: identical but frame 0 | [`takeover-queue-round9.md`](takeover-queue-round9.md) section 12 |
| 09-27 | The round closed out: raw-address calls between spell groups rebound to names (58 targets, 38 files), the defects numbered D89..D132, `origin/main` merged in | | 3,510 | `'*'` 0 mismatches | [`takeover-queue-round9.md`](takeover-queue-round9.md) section 12, [`known-defects.md`](known-defects.md) |
| 09-27 | Round 10 wave 1: the scenario harness and chapter 0 (SCH), the area harness, area 11 and the cell hook (ARH), the area tool (ART), the chapters' shared helpers (SE), chapters 1, 3+4, 11, 12's first block (SC1, SC3, SC11, SC12) | 175 | 3,685 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round10.md`](takeover-queue-round10.md) section 4 |
| 09-27..28 | Round 10 wave 2: the chapter call tables' block (CALLS), chapters 5, 6, 7+8, 9's first block (SC5, SC6, SC7, SC9a), world 0's areas (AR0A, AR0B, AR0C) | 417 | 4,102 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round10.md`](takeover-queue-round10.md) section 7 |
| 09-28 | Round 10 wave 3: chapters 2, 9's tail + 10, 12's tail + 13 + 14, 15..19 (the staff roll), the engine callees (SX), world 1's areas 38..52 (AR1A..AR1C) - **the scenario round complete**, every chapter bank ours | 451 | 4,554 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round10.md`](takeover-queue-round10.md) section 10 |
| 09-28 | Round 10 wave 4: the second engine group (SX2, 13), world 1's areas 53..75 (AR1D..AR1F) - **world 1 complete** - and world 2's areas 76..103 (AR2A..AR2D) | 382 | 4,936 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round10.md`](takeover-queue-round10.md) section 13 |
| 09-28 | Round 10 wave 5: world 2's areas 104..113 (AR2E, AR2F) - **world 2 complete** - and world 3's areas 115..146 (AR3A..AR3F) | 422 | 5,358 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round10.md`](takeover-queue-round10.md) section 16 |
| 09-28 | Round 10 wave 6: world 3's areas 148..151 (AR3G) and world 4 (AR4A..AR4F) - **the area round complete**, every area overlay ours; with the scenario round, round ten took 2,195 functions in 47 groups | 348 | 5,706 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round10.md`](takeover-queue-round10.md) section 19 |
| 09-28 | Round 10's cleanup, the part a session without the game can do ([`round-10-cleanup.md`](round-10-cleanup.md)): every raw address whose target is ours rebound to its name (234 constants, 41 files, values unchanged), the round's defects numbered D133..D161 with the docs' contradictions written into the entries, the harness docs' five notes, `area_rows.py --no-write` | 0 | 5,706 | the i686 build and the repository checks; the shadow self-tests, hash and A/Bs are owed at the tip | [`known-defects.md`](known-defects.md) D133..D161 |
| 09-28 | Round 11 wave 1 (the boss round, [`takeover-queue-bosses.md`](takeover-queue-bosses.md)): the boss harness and the band's 20 shared helpers plus the six spawn helpers (BH), then fights 1..26, 30, 39, 46, 48 and their kinds (BSA..BSE, chapters 0..7) | 284 | 5,990 | `'*'` 0 mismatches, fuzz only | [`takeover-queue-round11.md`](takeover-queue-round11.md) section 2 |
| 09-28 | Round 11 wave 2: fights 27..29, 31..38, 40..45, 47, 49..55 and their kinds, Myria, and the boss effect tasks (BSF..BSJ) - **the boss round complete**, every BOSS overlay's code ours; round eleven took 531 functions in 11 groups | 247 | 6,237 | `'*'` 0 mismatches, fuzz only; the hash and combat A/B at the tip in section 8 | [`takeover-queue-round11.md`](takeover-queue-round11.md) section 3 |
| 09-28 | Round 11's cleanup, the part a session without the game can do ([`round-11-cleanup.md`](round-11-cleanup.md)): the six harness fold-backs (the standard stand-ins louder, `OtherStates` shared, `kTask`'s state draw, the disturbance below `phase_span`, the `DataTable` order logged, the dispatcher contract written), 195 raw constants in 28 files rebound to their names (values unchanged), the defects numbered D162..D173 (D166 a fix candidate, D167 the owner's question), `boss_rows.py --no-write` | 0 | 6,237 | the i686 build and the repository checks; `'*'` at the tip is owed and the cleanup doc says which groups' counts it may move | [`known-defects.md`](known-defects.md) D162..D173 |
| 09-28..29 | Round 12 stage A ([`takeover-queue-field-battle.md`](takeover-queue-field-battle.md)): the band tool (RT, `tools/band_rows.py`), `boss_harness` widened to the battle runs (EH), `scenario_harness` widened to the field runs (FH) | 0 | 6,237 | `'*'` 0 mismatches at the base and after each merge; every boss and scenario shadow identical before and after | [`takeover-queue-round12.md`](takeover-queue-round12.md) section 2 |
| 09-29 | Round 12 wave 1: the battle engine's resident code no route had entered (BE1..BE7) - the command menu's tail and the result screen, the action tasks, the enemy ops and battle objects, damage and escape, the enemy AI helpers and the Dragon command, the transformation, the battle windows | 316 | 6,553 | `'*'` 0 mismatches; **live**: the attract hash and the combat A/B at their baselines, `dragonTransform` and `whelpBoss` identical but frame 0 as frame hashes against the original | [`takeover-queue-round12.md`](takeover-queue-round12.md) sections 3 and 5 |
| 09-29 | The party's dragon form with a partner missing answers 0 (DIV-0063, the owner's account of the game) | 0 | 6,553 | `'*'` 0 mismatches, seven rows on ours alone; the owner's check in game owed | [`DIVERGENCE.md`](DIVERGENCE.md) DIV-0063 |
| 09-29 | Round 12 wave 2: the field engine's resident code no route had entered (FC1..FS) - the effect-record kinds, object steering and the leader's movement, the event script's commands and panels, draw layers, field objects and the save-slot panel, the shop's remainder - **round twelve complete**, 654 functions in 14 groups | 338 | 6,891 | `'*'` 0 mismatches; **live**: the attract hash and five routes identical but frame 0 as frame hashes, the pictures at their baselines | [`takeover-queue-round12.md`](takeover-queue-round12.md) sections 8 and 9 |
| 09-29 | Round 13 stage A ([`takeover-queue-round13.md`](takeover-queue-round13.md), the effect engine): the four `EffectGte_*` helpers (EGT) and `kEffect` in `scenario_harness` (EKH: the current object an effect record, 109 effect-standard stand-ins) | 4 | 6,895 | `'*'` 0 mismatches | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 11 |
| 09-29 | Round 13 wave 1 (E1A..E1G): a field menu in effect record 6, kinds 0xF's states and children, 0x11, 0x12, 0x14, 0x21..0x27, 0x92, the item-trade screen's rest, the leader's state 9 | 278 | 7,173 | `'*'` 0 mismatches narrow, and wide at the first four merges and the tip | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 12 |
| 09-29 | Round 13 wave 2 (E2A..E2G): kinds 0x15, 0x2F..0x5F, 0x66, 0x6B, kind 0x18's sub-kind 0x20 | 395 | 7,568 | `'*'` 0 mismatches narrow and wide | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 13 |
| 09-30 | Three fixes off the owner's `gameover.txt` recipe (a fight with the Equip window, the party lost, back to the title): DIV-0064's second load no longer aborts (the title's `FIRST.DAT` after a game over found the item-type table already re-aimed); the battle Equip window's stat labels beside their own values (DIV-0065 - Capcom's `0x27` put each beside the next value and the fourth off the box, shown under `BOF3X_ORIGINAL='*'`); the loss screen's black 426 wide under the wide picture (DIV-0041 amended); a pad press skips an FMV as a key does (DIV-0066, the pump polls the pad between messages); and, off the owner's `cutsceneAndNue.txt`, the night tint, the critical flash and seven more full-frame fills widened through `Widescreen_Fill()`, armed after every self-test (DIV-0041 section 3c); the sunset sky `0x4FD350` found by a detail call trace and taken over as `Gfx_DrawSkyGradient`, and its glow `0x4FD3E0` as `Gfx_DrawSunsetGlow` (20,000 rounds each, 0 mismatches); the route's trace settles fight 2 = the area-23 Nue (`boss_sa.md`); four field x culls (uprights, animated cells, quads, sprites) moved out by the columns after the owner saw trees pop; DIV-0067, opt-in (`draw_rand=1`): the rising squares' random numbers from a generator of their own - **its premise withdrawn the same night** (all game code runs every logic frame; the fish differed because of shifted shot copies), the switch **removed** at the owner's word and DIV-0067 a withdrawn record; what stands: the CRT `rand` is never reseeded (no `srand` in the binary), and recorded and scripted runs log the `Rand` count a frame (on round thirteen's branch, after its wave two) | 2 | 7,570 | `'*'` 0 mismatches (both flags set after their fuzz); the recipe (`# save combat`) on ours to `done`, `analysis/shots/gameover_ours` frames 540, 720, 2970 against `gameover_orig` | [`DIVERGENCE.md`](DIVERGENCE.md) DIV-0065 |
| 10-01 | Round 12's cleanup, the part sessions without the game can do ([`takeover-queue-round12.md`](takeover-queue-round12.md) section 7): the defects numbered D175..D196 (PR #37), 82 raw constants in 14 files rebound to their names (PR #38), the harness folds into both sets - the masks, the louder stand-ins, `Zenny_Add`'s test, two field regions (PR #39) - and two tools whose first run is the owner's: `band_rows.py --pointer-scan` (the starts only a `.data` cell names, the cases a table read short) and `tools/entries_audit.py` (the 33 owned starts without an `entries_logic.txt` line: covered, excluded, or wanting a line) | 0 | 7,570 | the i686 build and the repository checks; `'*'` at the tip is owed and moves FC1..FS's counts (0 mismatches the bar); the pointer scan's first run (305 hits, six real: BE5's `Effect_Handlers` slots 4, 7, 11, 47, 91 and `ShopMode_States[9]`; four runs, settled at 29 rows: the six, thirteen candidates for the band owners to read, ten `0x5N0000` values to settle by a read each; the flag off identical on section 6's seven outputs), the audit run | [`band-rows.md`](band-rows.md) section 7.1 |
| 10-03 | Round 13 wave 3 (E3A..E3D): kinds 0x60..0x82 (kind 0x77 whole); kind 0x64's glow from the center's depth (DIV-0068, the owner's word with wave 4) | 216 | 7,786 | `'*'` 0 mismatches narrow and wide | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 14 |
| 10-03 | The fix wave off the owner's live check, and `BOF3X_SPEED` (scripted runs started fast, `input_run.py --speed N`; F1's toggle `g_speed` shared with it - [`round-13-review.md`](round-13-review.md) item 1): the fishing minigame's text in the overlay's language (DIV-0069), a space in a growing shout draws nothing (DIV-0070), Manillo's per-item prompt laid out as the leave prompt (DIV-0027), walkable floor no longer covering a sprite's feet (DIV-0071, on by default, `BOF3X_LAYERING=0` the original's order), D197..D199 | 1 | 7,787 | `'*'` narrow and wide; the fix wave validated live by the owner | [`DIVERGENCE.md`](DIVERGENCE.md) DIV-0069..0071 |
| 10-03 | Round 13 wave 4 (E4A..E4F): kind 0x82's states 11..23 to 0xBA, the screen tint | 316 | 8,103 | `'*'` 0 mismatches narrow and wide | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 15 |
| 10-03 | Round 13 wave 5 (E5A..E5G): kind 0x18's sub-kinds 0x04..0x4A; a panel's far corners from the quad's own x (DIV-0072, kept as written) | 346 | 8,449 | `'*'` 0 mismatches narrow and wide | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 16 |
| 10-03 | Round 13 wave 6 (E6A..E6D): the rest of kind 0x18's sub-kinds - **round thirteen complete**, the effect engine ours: 35 groups and two stage-A groups, 6,891 -> 8,648 | 199 | 8,648 | `'*'` 0 mismatches narrow and wide | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 17 |
| 10-03..04 | Round 13's end: the rebinding (58 constants in 20 files, values unchanged; 61 run-time raw calls of ours into ours left as a decision), the harness fold, the last two full-frame fills widened (all nine of DIV-0041's list), the defects D200..D238; merged as PR #40 after the sign-off rewrite (hard rule 7) | 0 | 8,648 | `'*'` narrow and wide at `f0d720c`, `ledger_check` 0 errors; **live**: the attract hash's new reference `r13_origb` (twin `r13_origc`, identical on 10,308 frames), ours identical but frame 0; six recipes as frame hashes, each ours identical but frame 0 | [`takeover-queue-round13.md`](takeover-queue-round13.md) section 18, [`round-13-cleanup.md`](round-13-cleanup.md) |
| 10-04 | Round 14 stage A and wave 1 ([`takeover-queue-round14.md`](takeover-queue-round14.md), the remainder of the game's code; the state hash built first, [`state-hash.md`](state-hash.md)): seven shared helpers (R0A), then the party sets' field actions and the fishing minigame (R1A..R1G) | 341 | 8,989 | `'*'` 0 mismatches narrow and wide; the state hash | [`takeover-queue-round14.md`](takeover-queue-round14.md) section 9 |
| 10-04 | Round 14 wave 2 (eight groups): the menus, windows, shop and master screens; the masters' model's light matrix zeroed past its first row (DIV-0073, kept) | 354 | 9,343 | `'*'` 0 mismatches narrow and wide | [`takeover-queue-round14.md`](takeover-queue-round14.md) section 10 |
| 10-04 | Round 14 wave 3 (seven groups) - **paused** at the owner's word; the live checks held for one validation after wave four (R4A..R4F, 326 functions), Chinese against Chinese | 338 | 9,681 | `'*'` 0 mismatches narrow and wide; live checks held | [`takeover-queue-round14.md`](takeover-queue-round14.md) section 11 |
| 10-05 | Round 13's code review, read-only ([`round-13-review.md`](round-13-review.md)): F1's double speed held at x1 while a stream plays, the `Rand` counter bypassed on reference sides, E2E's kind-0x48 names, this file brought forward, eighteen low items | 0 | 9,681 | none: a read of the source, nothing changed | [`round-13-review.md`](round-13-review.md) |
| 10-05 | Round 14's review and its fixes: the group disturbance's dead third made live in 22 fuzzes, every one of those groups' controls re-run and 176 planted on the formerly dead cases; the Rand counter on reference sides; `statehash.py`'s header check; wave four still to launch | 0 | 9,681 | `'*'` 0 mismatches narrow and wide at `dd528ff`; `combat.txt` Chinese against Chinese identical on the state hash | [`round-14-review.md`](round-14-review.md), [`takeover-queue-round14.md`](takeover-queue-round14.md) section 12 |
| 10-05 | Round 14 wave 4 (six groups): the community band, the Config screen's machine, effect kinds 2, 7, 8, 9 and 0xB - **round fourteen's takeovers complete**, the game's own code all ours; DIV-0074 (a stale-stack pick leveled), DIV-0075 (the name entry ends where the port's never left its step) | 328 | 10,009 | `'*'` 0 mismatches narrow and wide at `1bf5964`; the round's validation, Chinese against Chinese: the attract sequence and nine of ten routes identical on the state hash, `shop` as before wave two | [`takeover-queue-round14.md`](takeover-queue-round14.md) section 13 |
| 10-05 | Round fourteen's end, begun the evening `main` took it (`phase-3/round14-end`): the state hash's reference pairs recorded again under the 168-range skip list, the attract sequence and all ten routes, ours identical to each; the shop route's week-old difference traced to the runner's early hand-back of slot 0 (`input_run.py --slot0-hold`), not the game; F1's x2 no longer held at x1 while a stream plays (round 13 review item 1, DIV-0048's note); the platform plan's first step measured - a reach trace with every remaining Capcom start armed, joined to a static caller scan: 40 of the 86 non-runtime, non-decoder starts alive under ours, 35 original-only ([`platform-read-pass.md`](platform-read-pass.md)); the owner's words on DIV-0074 (kept) and the plan's order (audio before the no-Capcom-code proof) | 0 | 10,009 | the state hash, eleven pairs; `'*'` narrow and wide on the F1 build | [`state-hash.md`](state-hash.md) section 6, [`platform-read-pass.md`](platform-read-pass.md) |
| 10-05 night | Round fourteen's end, five agents side by side ([`round-14-cleanup.md`](round-14-cleanup.md)): 101 cross-group constants rebound (values unchanged), 67 harness rows to the `_OURS` form and three masks narrowed, 75 host-extent lines split in `entries_logic.txt`, the review's lows 7, 8, 12..17, 19 and the nits, every thin control of sections 12.2 and 13 refused in the hundreds (`rest_1g` back to 6,000 rounds), DIV-0075's ours-alone row; and the owner's decisions: **DIV-0076** (the save slot's summary names record 0, whose level it shows), debt 12a measured (91 `0x91` cells on nine world maps - bridges and a harbor - where the camp opens against the written compare; **the PlayStation's `0x801D21C4` has the same bug**) | 0 | 10,009 | `'*'` narrow at `969c8ed`, 0 mismatches; then with the platform groups below | [`round-14-cleanup.md`](round-14-cleanup.md) |
| 10-05 night | The platform round's step 2 ([`platform-round.md`](platform-round.md)): sound's nine with `Snd_Init` (PS), the shell's seven (PW), the PSX library's seventeen (PL), the Direct3D handlers' ten with `Gfx_StoreImage` (PH), and **game modes 3..6 and their steps, thirteen functions no catalog ever held** (PM: `GameMode_Field`'s over-long `pc_funcs.json` extent hid them from fourteen rounds); the software render path settled original-only | 56 | 10,065 | `'*'` 0 mismatches narrow and wide at `cdcadb9`, twice over; **live**: the state hash - the attract sequence and all ten routes identical to Capcom's on every tick | [`platform-round.md`](platform-round.md) |
| 10-06 | The platform round's step 3 ([`platform-round-2.md`](platform-round-2.md)), four groups in a day: the hidden-start scan (`tools/pe_jumptables.py`, its control finds PM's thirteen; **two Capcom functions left in game code**, `Item_UseFlags` and `ItemTrade_Dispatch`, taken the same day as `game_last`), the C runtime's entries (`crt_rest`: `Rand` exact with the randlog folded in, `sprintf` over the game's 44 formats, strings / `_findfirst` / the file layer over the toolchain's; `malloc` / `free`, `GetPtd`, `atoi`, `sscanf`, `_ftol` left for the cutover), round fourteen's debts (369 raw constants rebound, `kInflict` split, a mask, seven hosts, nine thin controls); three divergences decided off captures the same morning - DIV-0077 (TILE_1 a scale-sized quad), DIV-0078 (`Cfg_Load`'s key table ours, no overrun), DIV-0079 (the six LINE kinds as quads of the scale's width); `docs/owner-review.md` opened | 16 | 10,081 | `'*'` narrow and wide at every merge (`BOF3X_LANG=original`); **live**: the attract sequence and all ten routes identical on the state hash, `Rand` counts the references'; the save write (slot 6, ours against Capcom's) byte-identical | [`platform-round-2.md`](platform-round-2.md) |
| 10-06 evening | [`platform-next.md`](platform-next.md)'s A and B run the same day: the region diff ([`region-diff.md`](region-diff.md) - US, FR, DE PSX verified; the regional builds differ beyond text in 83 rows of four kinds; the PSP one base plus a language layer; **DIV-0080**, Dauna Mine's minecart map walled by coordinate as every later release did), the music ([`bgm-comparison.md`](bgm-comparison.md) 6-12 - file N is song N, the MP3s' format, the loops; the owner heard the seams: **DIV-0081**, the loop-point table, 13 tracks), the PSP's Stallion ([`psp-stallion.md`](psp-stallion.md): P6 palettes only, P7 a name, P4 the Holy Mantle refuted), [`unified-data-plan.md`](unified-data-plan.md); DIV-0076 seen by the owner | 0 | 10,081 | `'*'` narrow at each merge; DIV-0080's attract on against off; DIV-0081's offline splice proof and the `sound` self-test | [`platform-round-2.md`](platform-round-2.md) |
| 10-08 | The unified-data round, steps 1, 2 and 5 in two cloud sessions (`platform/unified-data-round`): the EMI type-1 decompressor (all 65 arenas proved against the PSP's and the PC's copies; the port's 14 own edits; [`type1-compression.md`](type1-compression.md)); the importer and its generated recipe (`tools/importer.py`, `recipes/pc-zh.toml`: 742 of 742 containers rebuilt from JP + PC, 2,171 chunks from the disc; the language layers by `loc_build.py` from the player's discs, 245 of 245 each against the owner's overlays; [`importer.md`](importer.md)); the exe-resident tables in every held build (29 tables, `tools/exe_twins.py`, `exe_maps/`; [`exe-tables-by-build.md`](exe-tables-by-build.md)); `psx-eu-en` held, verified, and **not the US English** (`en-150`); BCP 47 language tags per build | 0 | 10,081 | offline only: the recipe against `fixtures/pc-zh.DAT.files.tsv`, the overlays against the owner's install; no engine change | [`importer.md`](importer.md), [`exe-tables-by-build.md`](exe-tables-by-build.md) |
| 10-08 later | **The unified-data round, steps 3, 4, 6 and 8's importer half, and the engine's language tags, in one cloud session** (`claude/unified-data-steps3-6-…`, merged into `platform/unified-data-round`): the engine and launcher read BCP 47 tags (`en-US` the default English, the owner's choice; `loc_build.py --lang` defaults to the disc's tag); the transforms for a disc-only install ([`importer-transforms.md`](importer-transforms.md): `widen` as a split, `remap-dest` unnecessary, two port changes by rule, the stand-ins); the banks and `SND/` from any PSX disc, **byte-identical** - 901 / 901 and 880 / 880, the port's converters pinned down and the `SND/` cut table found in the PSX boot EXE ([`sound-import.md`](sound-import.md)); the PSP's content as five `opt/` layers, the loader's second prefix **DIV-0086** (`BOF3X_OPT`), 11 presets, `install` ([`opt-layers.md`](opt-layers.md)); `base/exe/` from the PC's exe or any disc alone, 87 % of `.data` byte-equal, every cataloged table identical, and the finding that state 3 must handle 9,142 code pointers ([`exe-import.md`](exe-import.md)). **A US disc alone now writes 727 of 742 containers** (13 this morning), `base/snd/` and `base/exe/`; what it lacks is 14 port-edited arenas and every language layer. `symbols.toml`'s 25 quoted value runs reworded. | 0 | 10,081 | offline: JP + PC 742 of 742 after every merge, every layer's chunks and compositions hashed; mingw syntax check of the touched sources. built with llvm-mingw and `'*'` narrow and wide with PR #46 on 2026-10-09 (default environment); self-tested under ja-JP, en-US and `psp-art` on 2026-10-10 (the 10-10 afternoon row); not seen | [`importer-transforms.md`](importer-transforms.md), [`sound-import.md`](sound-import.md), [`opt-layers.md`](opt-layers.md), [`exe-import.md`](exe-import.md) |
| 10-08 night | **The unified-data round's step 9, music from the disc, in one cloud session** (`claude/audio-sequence-from-disc-…`, cut from `audio/sequence-from-disc`; [`sequenced-music-plan.md`](sequenced-music-plan.md)): the SPU at the register level from nocash's description alone ([`spu-model.md`](spu-model.md), `src/audio/spu.*`, 431,706 host checks); Psy-Q 3.7's libsnd read from `SLPS_009.90` by address and a sequencer with its semantics ([`libsnd-reading.md`](libsnd-reading.md), `src/audio/seq.*`: `SS_TICK60` at 737.137 samples a tick, reverb Room depth 40 and never changed, the title at sequence volume 97); `tools/seq.py` writing `base/bgm/` from any PSX disc - 166 songs, 81 banks, bank format v2 for the 27 VABs with sparse programs ([`seq-import.md`](seq-import.md), [`seq-format.md`](seq-format.md)); **DIV-0087**, the engine seam at `Music_Decode` with the MP3 path kept whole as the fallback (`BOF3X_CACHE` / `cache=`, `BOF3X_MUSIC` / `music=`; [`music-seq-engine.md`](music-seq-engine.md)). **Measured against Mednafen renders of all 165 songs** (157 made in the cloud, bit-identical to the owner's on the boot): 160 at >= 0.99 of 0.25 s windows once the game's VBlank-interrupt jitter (+-1 sample a tick) is put back, every loop period equal in VSyncs, 112 to the sample; three SPU readings the renders demanded (key-on at sample 3, the 6-sample KON latency, silence past the ADPCM). Found: the 38 bundles are copies of seven `BGM` files, the fanfare plays through the fight's bank on the PSX; no note-off status, no tempo event, CC 6 / 7 / 10 / 99 only; song 21 is silent on the PSX too. | 0 | 10,081 | offline: the host tests, `importer.py check`, `seq.py verify`, the render table; mingw GCC syntax checks of the engine sources; **2026-10-09 at the owner's machine: built with llvm-mingw, `sound` and `'*'` narrow and wide 0 mismatches** (the self-test's once-only oracle corrected to one synth across songs, PR #46). **Not heard yet**: the listen with `BOF3X_CACHE` is owed | [`sequenced-music-plan.md`](sequenced-music-plan.md), [`libsnd-reading.md`](libsnd-reading.md) 9, [`music-seq-engine.md`](music-seq-engine.md) |
| 10-10 | The faerie village's board and the gene window's tabs in English ([`village-text-scan.md`](village-text-scan.md)): DIV-0064's groups 12..14 - `Data` / `Pick` / `Best` (`BATTLE.EMI`), the board's twenty list slots (`COMMU01.EMI`, repointed), its words `Culture`, `faeries` / `faery`, `Cash` / `Pot` (`COMMU05` / `COMMU02`), the Identify panel's headings gone as the US has none (the owner's wiki capture), its small `ITEM` label back, the sixty faeries' names (`COMMU00`'s table, found by the stats - the port's faeries are the PlayStation's fixed sixty); the list boxes sized to their words as the discs sized them (US / DE `0x50`, FR `0x60`); the draws' Chinese-sized glyph counts widened under a written group, the heading centered clear of the page counter, the culture number moved off the word; **DIV-0088**, the board's `Hunt` / `Clear` / `Build` from each disc's paint of the sprite sheet (`<tag>.COMMU01.DAT` / `COMMU05.DAT`); `tools/faerie_names.py` renaming the faeries in a save (the owner's three, six faeries each); `tools/text_scan.py`, the static scan of the exe's text, and the list of what the overlays still leave | 0 | 10,081 | `magic_s12`, `rest_4a` / `4b` / `4c` / `4e` self-tests 0 mismatches; the owner's four routes replayed under `en-US`; `ledger_check` 0 errors | [`village-text-scan.md`](village-text-scan.md), DIV-0064, DIV-0088 |
| 10-10 | **The week reviewed and fixed** ([`review-2026-10-10.md`](review-2026-10-10.md); `fix/review-1010`, in the localization branch's PR): five reviewers over PRs #43..#46, then five agents on the findings - a bank change that aborted the sequencer (voices kept the old bank's tones; the PSX's `SsVabClose` leaves them too), the importer's language layers on Windows (symlinks refused), a start-up Fatal from a plausible ini (text layers chosen from the language exported, one tag list), the SPU's aborts logged and the cache checked at start-up, DIV-0081's shifted rows gated on their stand-in as the docstring said (**51 -> 39 rows**, then 37), `loc_build --discs` English first, DIV-0041's wide bands bounded, the bare language codes retired with an error wherever a language is read (the owner's call, first mapped), and **DIV-0080 without Capcom's coordinates** - no rule reproduces the 72 cells (58 others share their signature), so the walls are an `opt/` layer, `area4-walls`, from the player's Western disc - built, installed and played by default where one is a source, `opt=none` to turn off; the cells' coordinates out of the docs; DIV-0081's 151 and 153 refused too (37 rows), the owner's calls the same day. Counting note: `gen_symbols.py`'s 10,082 counts one `impl` row `inject` does not detour; `inject`'s 10,081 is the number | 0 | 10,081 | the llvm-mingw build; `'*'` narrow and wide from an ini-less launcher copy, exit 0, `inject: 10081 ours`, 0 mismatches; `ledger_check` 87 entries 0 errors; `importer.py check` 0 errors; nothing played | [`review-2026-10-10.md`](review-2026-10-10.md) |
| 10-10 afternoon | **The testing catch-up and the four no-owner items** (`cleanup/testing-catchup-1010`; HANDOFF's items of that day): `'*'` under ja-JP, `'*,-field_c1'` under en-US, `psp-art`; the cache built and installed; the attract identical to the 2026-10-05 pair with `BOF3X_OPT=none`, the routes identical to Capcom's side the same day (the old pairs stale by the owner's saves, re-recorded); the engine reading the cache (DIV-0089, [`cache-read.md`](cache-read.md)), step 8's data-pointer rebuild and places, `.rdata`'s 44 constants and `BOF3X_EXEIMAGE` ([`exe-import-engine.md`](exe-import-engine.md)), the disc-only language build (DIV-0090, [`loc-build-disc-only.md`](loc-build-disc-only.md)), DIV-0081's second cut and the measurement's open ends ([`music-open-ends.md`](music-open-ends.md)), `verify` on `base/bgm/`, the host suite on Windows and in CI, the launcher's Music / Cache / PSP boxes | 0 | 10,081 | `'*'` 0 mismatches narrow (1,064 lines) | this row's docs |
| 10-10 evening | **The MP3 decoder replaced** (`platform/mp3-decoder`, DIV-0091, [`mp3-decoder.md`](mp3-decoder.md)): minimp3 (CC0, `third_party/`) answers the eight decoder entries through the callee table, the seam's shape kept; `BOF3X_MP3_COMPARE` runs both decoders over all 177 MP3s from WinMain (the start-up self-tests have no runtime heap for Capcom's): same frame counts, sizes and restart on every file; **D240** - Capcom's leaves the last frame's count at the end of a stream, so the original plays 26 ms of stale music at every rewind (mirrored, the fix is the owner's); ffmpeg sides with ours to within 1 unit where Capcom's is off by up to 370. D241, the owner's report of battle music running on, cataloged | 0 | 10,081 | `sound` and `'*'` headless narrow and wide; the comparison table; **not heard** | [`mp3-decoder.md`](mp3-decoder.md) |
| 10-10 evening, later | **The C runtime's remainder** (`crt/allocator` over `platform/mp3-decoder` and `crt/atoi-and-startup`; [`crt-rest.md`](crt-rest.md) 2.6, 2.7; [`crt-startup.md`](crt-startup.md)): `Crt_atoi` exact (an Opus agent: MSVC 6's `atol`, wrapping modulo 2^32, 200,000 rounds against Capcom's), `Crt_sscanf` exact over `Cfg_Load`'s `"%d %d"` (200,000 rounds against Capcom's input engine), `malloc` / `calloc` / `free` the toolchain's as a set - every allocator pair inside one heap by an E8 scan of all 115 call sites, `realloc` reachable only through `_tzset`; the start-up read for state 3 (the x87 control word, the main stack, the exit code to reproduce; the heap, per-thread data, stdio, the environment to drop). **The owner's first start crashed** - minimp3's 13 KB stack scratch on a 16 KB task-stack slice; `Mp3_Decode` runs on its own 256 KB stack since, and `Crt_sscanf` learned the decoder's `%lx@%lx` (the `BOF3X_MP3=original` A/B had lost it) | 5 | 10,086 | `crt_rest` 0 mismatches; `'*'` narrow and wide headless, 0; **seen**: the title and the attract sequence through the MP3s with no cache, three minutes, eight tracks | [`crt-rest.md`](crt-rest.md) |
| 10-11 | **The launcher's Jukebox** (`launcher/music-player`, [`music-player.md`](music-player.md)): the songs from each source the install has - the PSX disc's through the cache and our sequencer, the PC's MP3s through minimp3 with DIV-0081's loops - by number, looping until stopped, out through `waveOut`; the PSP grayed until its music import (step 5); names from `data/music-names.tsv` (copied beside the launcher; columns for the collector's box titles, which take over; provisional names from the two sources below). Measured for the names: the faerie village's music menu (40 rows, the row-to-song table identical in all eight builds, titles at area text slots `0x271..0x298`) and the zophar PSF rip (100 of 101 files to one song by exact EMI match and the driver's sub-song byte) | 0 | 10,086 | the dialog driven by script: both sources list 166, play, stop, close; **not heard** | [`music-player.md`](music-player.md) |
| 10-11..12 | **State 2's prework and state 3** (PR #51, `platform/state2-prework`: `MoveCmd_Move` `0x578C10` taken, the state hash address-independent, the stack and the code page measured; PR #53, `platform/state3`: `bof3x.exe`, an image of ours at `0x400000` that imports `bof3x.dll`, no code of Capcom's mapped, DIV-0094, the whelp icon DIV-0095) and the event battle's music restart (PR #54, DIV-0092's second amendment, heard) | 1 | 10,087 hosted (10,088 in the exe host) | state 2 proved ([`state2-proof.md`](state2-proof.md)); the exe host identical to the hosted build on the attract and the ten routes | [`state3-build.md`](state3-build.md) |
| 10-12 | **The disc-only round** ([`disc-only-round.md`](disc-only-round.md); `platform/disc-only-round`): a playable build from a US PlayStation disc alone, with no `BOF3.exe` - eleven groups in a day: every pointer word of a disc-built image from a layout table (`recipes/exe-layout.tsv`, unfilled pointer bytes 49,408 -> 0), the port's own 20,886 bytes held by the engine by meaning (`src/hook/exe_own.*`), the 43 operand reads replaced by 77 values of ours, `.rdata` and the key table from the engine with the file optional (and the keyboard dead in `bof3x.exe` since state 3 found and fixed), the 13 port-edited arenas and `START` read (animation scripts only; a US disc alone 741 of 741 `base/`), the language layer's 18 missing images as the disc's own by the port's re-lay rule, the disc's one movie converted at import by the player's ffmpeg, the integration (`exe-gaps.tsv`'s classes, `install --base`, the gate's skip list), then the field button map and the story-flag seed (two gaps the gate's readings found; a rule and a place from `GAME.EMI`) and the refusal of a language the install cannot play. DIV-0096..0102. The review's six gating items fixed. | 0 | 10,087 | hosted `'*'` narrow, wide and `en-US` 0 mismatches; the exe host from the file, both caches and from an install with nothing of the PC's; the gate (the disc-only attract against the PC-plus-US one) 96 pages, every one a ledger entry of the round or the references' noise, two disc-only runs identical on 11,649 ticks; the attract and three routes identical to their pairs, combat identical hosted and in the exe host (the tick-3 pages were DIV-0095's first-run icon); four Chinese pairs stale (DIV-0092). **Not played.** | this row's docs |
| 10-12 evening | **The PSP-only round** ([`psp-only-round.md`](psp-only-round.md); `psp/round`, merged as PR #56 with `main` merged in): a working install from the player's PSP disc alone, eleven groups in two waves - the PSP's own sections as a PSP-only base (SI, DIV-0103; MB's dropped tone restored by rule, 901 of 901 banks), the PSP's image of `.data` with its level table and item 87 as base (IM, DIV-0104), the PSP's 166 songs on its 81 banks with the volume / pan merge inverted (MS, MB, DIV-0105), the PSP's language layers from `BOOT.BIN` (LG, DIV-0090 / 0097 amended), the PSP's effects, jingles and logo movie by the player's ffmpeg (PN, DIV-0106), the launcher's three suites (LT, DIV-0107) and their engine half as `opt/` layers beside a PlayStation base (TG, DIV-0109..0113: music, effects, the exe tables, P8, the Jukebox's battle-chord box), the PSP code diff (CD: 9,624 of 13,134 PSX functions paired, 1,225 differing pairs classed; two battle changes, a PSP-only mode), its two battle changes as switches on by default under a PSP base (PB, DIV-0108: the Beyd-Zig duel's loss, Myria's item word), and the four largest game-value gaps filled from every disc, PSX builds too (IM2, DIV-0101 amended: US game-value gap bytes 2,196 -> 1,336). D244..D250. | 0 | 10,087 | per group, headless: the hosted `'*'` narrow exit 0; the exe host from a PSX disc-only and a PSP-only install exit 0 (10,088 ours there); the launcher host suite 137 checks; the PC and PSX caches byte-identical to the round base's but for the manifest's `[build]` table. **Then, the same night:** RF's seven review fixes merged; `main` (PR #55) merged in; the end batch (V1: both PSP caches 741 containers; V2: the exe host from both PSP-only installs exit 0; V3: the attract pair, the ten routes - caughFish and masterAndManillo crashed at area entry until `wmrec` - the contact sheet, `dialog_test.py` all ok; [`psp-end-batch.md`](psp-end-batch.md)); the A/B/C harness ([`abc-harness.md`](abc-harness.md)); WS's survey and WA's option (a), the PSP's widescreen choices at 53 columns (DIV-0041 amended); the owner's visual findings, each a gap of every disc-built image filled from the disc's own overlay (VF: the battle framing, the equip icons, the number formats, the areas 16 / 45 crash; DIV-0101 and DIV-0103 amended, DIV-0114). D251..D257. **Merged as PR #56; not played, not heard; the rest is the follow-up round.** | this row's docs |
| 10-13 | **The away day** (`platform/more-hardening`, fifteen `away/1013-*` branches merged one at a time, the owner away; [`HANDOFF.md`](HANDOFF.md) lists each with its doc): the disc-data inventory ([`disc-data-inventory.md`](disc-data-inventory.md)) and, on the owner's morning answers, the base policy `recipes/prefer.toml` with the 27A loop its first member (DIV-0115), DIV-0114 corrected, set 8's `verb` rule; the arena renders ([`arena-render-1013.md`](arena-render-1013.md)) and the key icons ([`key-icons-by-mapping.md`](key-icons-by-mapping.md)) for the owner's calls; the exe's remaining Chinese ([`exe-chinese-remaining.md`](exe-chinese-remaining.md)) and the labels round (DIV-0117..0120, [`labels-1013.md`](labels-1013.md)); D264 / D265 fixed ([`abc-sweep-1013-village.md`](abc-sweep-1013-village.md)); 39 more `twin` rows and `pspmap` ([`exe-image-twins-1013.md`](exe-image-twins-1013.md)); D56's repair (DIV-0116, [`d56-encounter-bounds.md`](d56-encounter-bounds.md)); the WAV dump and the listen set ([`wav-dump.md`](wav-dump.md)); `BOF3X_DATLOG`, the harness's `# save` refusal, `pe_funcs` / `pe_hidden` past undecodable bytes and the entry lists replaced ([`hidden-start-scan.md`](hidden-start-scan.md) 8); the us and jp A/B/C sweeps ([`abc-sweep-1013-us.md`](abc-sweep-1013-us.md), [`abc-sweep-1013-jp.md`](abc-sweep-1013-jp.md)) and the eye batch ([`eye-batch-1013.md`](eye-batch-1013.md)). D266..D289 numbered at the fold-in; D255 found to be a hang. **Not played; a state-hash signal on `cutsceneAndNue` not yet chased** (HANDOFF item 3). | 0 | 10,088 | the self-tests on each merge that changed `src/` (tooling, wav, d56, labels): `'*'` and `en-US` headless, exit 0 each; the table checks (`ledger_check` 120 entries 0 errors, `importer.py`, `exe_tables.py`, `psp_exe.py check`) at each merge | this row's docs |

The first takeovers, 2026-09-19..21, in order: `LoadDatFile` `0x454590`, the DAT
container loader every asset passes through (faithful); the whole file layer
`0x5A7370`..`0x5A7510` (eight functions, [`asset-loading-path.md`](asset-loading-path.md)
§1) — seven faithful, and `File_OpenWrite` with a null check the original
lacks (DIV-0003, not yet exercised in game) — `Save_WriteFile`, which
carries the project's first *code* divergence: a fix for saves vanishing from
the save menu ([`DIVERGENCE.md`](DIVERGENCE.md) DIV-0002,
[`save-files.md`](save-files.md)), found, traced, fixed and verified in game
on 2026-09-19 — and `Gfx_BeginFrame` `0x4FD230`, which carries the second: the
first **crash** fixed. Queued image uploads pile up over unrendered frames
(window unfocused, title bar held) until one flush overruns its scratch buffer
into the draw structures; reproduced on all-original code, fixed by draining on
unrendered frames, confirmed in game the same day (DIV-0004,
[`known-defects.md`](known-defects.md) D4). The newest two are faithful:
`Gfx_LoadImage` `0x59EA70`, which writes the PSX-VRAM shadow, and
`Font_SetGlyphData` `0x5A6800` — the first takeover checked in *bytes*, the
1 MiB shadow identical to an all-original run, with a deliberately wrong build
failing the same check ([`asset-loading-path.md`](asset-loading-path.md) §2).
The fourteenth is `Gfx_InvalidateTextures` `0x59E700`, the texture-cache
invalidation and **the first function of the presentation layer**
([`IDEAS.md`](IDEAS.md) I8), faithful down to an off-by-one at every page
edge. Nothing external can see what it does, so it brought a new kind of
check: run a byte-copy of the original beside ours in the same process and
compare, live and under a start-up fuzz ([`SCAFFOLDING.md`](SCAFFOLDING.md)
§2, the shadow check). Three more followed it the same day, the
converted-palette cache: `Gfx_ConvertRow`, `Gfx_LoadImageIfChanged` and
`Gfx_ClutPixels`; then the two rendered-frame flushes, `Gfx_FlushDirtyStrip`
and `Gfx_FlushUploadQueue`, and the unpackers they dispatch to,
`Gfx_UploadPacked5` and `Gfx_UploadLzss`; then `Gfx_ClearImage`,
`Gfx_MoveImage` and `Gfx_MoveCells`; and the texture cache's lookup,
`Gfx_TexCacheFind`, which completed the cache entry's layout. On 2026-09-20
the regenerated takeover queue gave the first nineteen **logic** functions,
all small and all around the field's sprite structures
([`sprite-draw-order.md`](sprite-draw-order.md)): the draw-order pass's two
exchange helpers, the draw-item index pool's alloc and release,
`Prim_SetShade`, `MapView_CellToMap`, `Sprite_FindNearby`, `Field_CopyInput`,
the four functions of the sprite animation script (its format is now known),
`DrawItemPool_ReleaseCell` - at 863,659 calls the hottest function the
attract run has - `AreaMap_ByteAt`, `Sprite_PointInReach`,
`Sprite_RestoreClut`, `DrawLayers_Reset`, `DrawTable_Sort` and
`MapView_SetElevation`. Reading them fixed the **sprite object arrays - 30 + 4
objects of `0xA4` bytes at `0x7DEE80` / `0x802000`**, which 53 functions
reference. All nineteen pass the oracle, the memory dumps and a re-recorded frame
hash. The same day the queue's hottest entries turned out to be one thing:
**the port's own implementation of Sony's libraries**
([`psx-library-layer.md`](psx-library-layer.md)) - libgpu primitive setters
and ordering-table links, `getTPage`, `getClut`, a sine, and a GTE whose
registers are globals. Sixty-eight of its functions are ours, `ApplyMatrix`
at 2.6 million calls a run among them - and, since the same day, the ones that
go through x87. What x87 computes depends on the control word, so that was
measured first: **`0x027F`, 53-bit precision, on every one of 11 million live
calls**, which makes each x87 operation the IEEE double operation and the
functions plain `double` - no `long double`, no emulated rounding. The
perspective division, the depth-cue ramp and the per-vertex depth stores came
first (a live shadow compared 11 million results bit for bit), then the GTE's
transform commands over them, `RTPS` at 4 million calls a cycle among them,
the vector normalizations, and a `NormalColor` whose lit color the port
overwrites with the unlit one. The draw-order pass's primitive commit and
layer close followed, and then **the pass itself**, `Sprite_DrawPass` - the
first takeover with callees that are not ours, fuzzed with recording
stand-ins in their place ([`sprite-draw-order.md`](sprite-draw-order.md) §9). Two things came out of the integer batch that outlast it:
`-fno-strict-aliasing` is now a project-wide compile option, found necessary
when the optimiser repaired a deliberately wrong build; and the frame hash's
exclusion list was rebuilt (`calltrace.py wallclock --static`) after the
faster traced game exposed wall-clock draw code no slow run had entered -
settled by comparing original against original
([`call-trace.md`](call-trace.md) §6). **Stage 2 began on 2026-09-20 and the game is
playable in English the same day** ([`dialogue-localisation.md`](dialogue-localisation.md)):
overlay `DAT`s built on the player's machine from the player's US disc carry
every area's dialogue, the system pools, the item and ability names and the
US font, and `BOF3X_LANG=en` loads them - five ledger entries, DIV-0005 to
DIV-0009. What was learned on the way: the port's text code IS the glyph
index; English on the PlayStation is monospaced at 8 px, so there was no width
table to port; Capcom made room for English by moving the system pool, and so
did we, because it has one reader against the script's forty-one; and the
Chinese port's name fields are 16 bytes where the US disc's are 12. Three
functions of the text path are ours - `Msg_SystemPtr`, `Text_DrawString`,
`Text_DrawImmediate` - each fuzzed against a clone; the last one's fuzz found
a slip of Capcom's the read had missed. The same evening the owner walked the field menu while
it was sampled read-only ([`menu-screens.md`](menu-screens.md)): its state
machine is mapped, and the first of four defects of the 2001 menu is fixed -
**DIV-0010**, the Direct3D sprite handlers' far texture edge, which cut the
bottom off every menu numeral ([`known-defects.md`](known-defects.md) D1).
It began as three copies of Capcom's handlers with two operands re-aimed;
round six rewrote them with the divergence inside
([`sprt-draw.md`](sprt-draw.md)). **DIV-0011** followed: the Config panel's frame, whose
draw the PC build compiled to an empty function, drawn again from a read of
the PlayStation's, found by searching the owner's disc for the call's
arguments; the reserve list on "change party members" had the same empty
call and got the same frame. The owner's next report, a glow round PC text,
turned out to be two things: bilinear filtering under a low alpha test
(**DIV-0012**, an opt-in `BOF3X_FILTER=point`, the first half of a look
toggle the owner wants - [`IDEAS.md`](IDEAS.md) I15) and a white text palette
the PC team brightened (**DIV-0013**, restored from the disc by the English
overlay). Later the same evening the title menu, which is artwork and not
text, was rebuilt from the disc - NEW GAME, LOAD GAME, and a CONFIG cut from
their letters (**DIV-0014**, [`title-menu.md`](title-menu.md); confirmed in
game by the owner off a recipe capture, 2026-09-21). The frame hash was re-recorded with all of it up to DIV-0013
(`ab15_*`, recorded with DIV-0010 in and before DIV-0011..0013, none of
which touches a traced function): identical over 7,936 frames. Sixteen of the hundred and nine from stage 1 are beyond
the attract sequence's reach and rest on the differential fuzz alone -
`Gfx_UploadLzss`, `Gfx_MoveImage`, `Gfx_MoveCells`, nine of the depth stores,
`Gte_RotTransPers3`, the two `RotAverage`s and `Gte_ScaleMatrix` - as do
`Field_CopyInput`'s button exchange and the two branches of the perspective
division for a vertex behind the near plane, which the attract run never
produces.

What is established:

- The two binaries are **compilations of one C source tree**, and the source's
  *file decomposition* survived into both ([`SHARED_SOURCE.md`](SHARED_SOURCE.md)).
- **Name transfer works**, by two independent techniques — global block deltas
  and constant-table value search — on both a well-documented subsystem and a
  cold one ([`kinship-probe-text-engine.md`](kinship-probe-text-engine.md),
  [`kinship-probe-battle-engine.md`](kinship-probe-battle-engine.md)).
- **Ghidra BSim works cross-ISA** and is a seed generator rather than an oracle
  ([`bsim-evaluation.md`](bsim-evaluation.md)).
- **The `DAT/` container is parsed** — 742 of 742 files, unencrypted, and most
  non-audio sections are byte-identical to the JP disc's `.EMI`s (2,120 of
  2,680, full census; the 560 differences reduce to a handful of causes) ([`DAT_CONTAINER.md`](DAT_CONTAINER.md), `tools/dat.py`). Done
  ahead of step 0 at the owner's direction, 2026-09-19.
- **The media stack is surveyed, and the first divergence has shipped.**
  `BOF3.exe` is DirectDraw + `IDirect3D3`, DirectSound 1, DirectInput 3, MCI/VFW
  for FMV, and a statically-linked MP3 decoder. Exactly one thing was broken —
  `capcom.avi` is Indeo 5, which Windows has not decoded since XP — and it is
  now fixed by re-encoding to Cinepak, the ledger's first entry
  ([`media-stack-survey.md`](media-stack-survey.md),
  [`DIVERGENCE.md`](DIVERGENCE.md) DIV-0001). Audio needs nothing. The FMV path
  is read and ours, still through MCI, into our window (DIV-0035, DIV-0049;
  [`replacing-mci.md`](replacing-mci.md)). The DirectDraw presentation layer,
  once the long-term liability ([`IDEAS.md`](IDEAS.md) I8), now draws through
  our Direct3D 11 backend behind DirectX 6's own objects (DIV-0031,
  [`render-backend.md`](render-backend.md)), with no mode-set anywhere
  (DIV-0032).
- **The asset-loading path is partly read** ([`asset-loading-path.md`](asset-loading-path.md)):
  a 16-slot `FILE*` file layer at `0x5A7370`..`0x5A75F0`, and `LoadDatFile`'s
  four chunk kinds. Kind-0 data lands in **one arena at `0x803580 + tag`** — the
  port's repacked image of PSX RAM from `0x80010000`, which closes
  `DAT_CONTAINER.md`'s open question.
- **There is a regression oracle.** The port is deterministic from launch
  through its attract sequence — identical `Rand` call count, message index and
  area word at every one of 7,478 frames across fresh launches — because the
  seed is fixed at 1, the binary has no `srand`, game logic cannot reach a
  clock, and all of it runs on one thread inside a four-coroutine task system.
  Original-vs-ours already compares identical
  ([`attract-mode.md`](attract-mode.md)). The attract run's own reach is two
  field scenes; the owner's recorded routes - the shop, the world map, a whole
  combat, each playing back identically run to run - carry the check past it
  ([`input-script.md`](input-script.md)).
- **The PC save format is solved** ([`save-interchange.md`](save-interchange.md)):
  the PSX `0x10B0`-byte game block from file offset 0, same checksum rule, same
  field offsets, with the character-record name widened 5→9 bytes and later
  record fields +4. `tools/save_convert.py` converts both ways; round trip is
  byte-identical and the sibling's verifier accepts a PC save. **Both
  converted saves load, play and re-save on PC** (owner, 2026-09-19); PC→PSX
  is still static only.
- 3,574 functions, 8 global blocks and 922 data items named in
  [`symbols.toml`](../symbols.toml), tiered (`tomllib`, 2026-09-27); 3,510
  functions carry an `impl`, one for every detour (`tools/ledger_check.py`,
  0 errors 2026-09-27; `Fmv_WndProc` `0x59E570` was the one without, until
  2026-09-26).
- **An in-process call tracer and a crash reporter** live in the injected DLL.
  The tracer ([`call-trace.md`](call-trace.md)) gives which functions a run
  reaches (540 of 2,936 in the attract sequence), call counts and edges, a
  per-frame call hash that is identical across launches and passes
  original-vs-ours, and a takeover work queue. The reporter
  ([`crash-reporter.md`](crash-reporter.md)) is always on and caught its first
  real crash the day it was built.
- **Known defects are written down** ([`known-defects.md`](known-defects.md),
  D1..D58 - most of them latent, found by reading code as it was taken over).
  The first ones were observed in play: clipped stat numerals (D1, fixed by
  DIV-0010), the mojibake window title (D2, English since DIV-0039), the
  crash above, and a frame deadline kept in a 32-bit float, which makes game
  speed depend on Windows uptime — 31.25 fps at 4.5 days up, as measured,
  and **half speed past 6.2 days, observed 2026-09-21** (every run that day,
  original included; D5). With Fast Startup that "uptime" survives nightly
  shutdowns, so players meet it within a week; past 12.4 days the game runs
  unthrottled and, by the code, draws nothing. **Fixed short term by
  DIV-0022** (the game's clock starts with the game: 30.00 logic frames a
  second; the owner confirmed the speed in game, 2026-09-22); **fixed completely by
  DIV-0047** (2026-09-24: the deadline a double at the PlayStation's 29.97,
  against `QueryPerformanceCounter`).
- **The launcher has a settings dialog** (2026-09-20, grown since;
  [`launcher-settings.md`](launcher-settings.md)), a plain Win32 `DIALOGEX`
  with nothing vendored: language (every built overlay language since
  2026-09-27), look (texture filter, SatPixie with its options dialog -
  DIV-0012, DIV-0043; our own CRT look DIV-0037 withdrawn 2026-09-27), display, keep running
  unfocused (DIV-0033), widescreen (DIV-0041), snap to whole multiples
  (DIV-0042), **Cheats...** (DIV-0045, DIV-0046) and **Controls...**
  (DIV-0050), every dialog walkable with a pad. Settings reach the DLL
  through the environment the game inherits, `bof3x.ini`, or the game's own
  `BOF3.CFG` (display and renderer - the original's input, not a patch).
  Also established there: the disc's `START.EXE` is
  an autorun shell reached through `WinExec` and the registry, `SETUP.EXE` is
  InstallShield 5, and neither has anything to do with game configuration —
  `BOF3.CFG` is the only config filename in the exe. **Scripted runs now need
  `--no-config`.**
- **The in-game Config screen is translated** (2026-09-20, DIV-0015,
  [`config-screen.md`](config-screen.md)). Its text is in `BOF3.exe`, not in
  any `DAT`: six label addresses built into the row draw, seventeen 16-byte
  option records, six controller names. The US disc's `START.EMI` holds the
  same structures with the same two row tables **byte for byte**, so the
  strings come from the player's own disc through a kind-7 chunk, counts and x
  offsets included - quirks and two unused records and all. **Confirmed in game by the owner, 2026-09-21.**
  The donor's **second** Latin set came with it: the same 100 characters at
  8 x 8, appended at glyph `0xA00` and stored **tripled**, because the 8-unit
  quad scales a whole 24 x 24 glyph down to 16 x 16 rather than cropping one.
  This screen draws with it - and a
  glyph-index guard that now follows the loaded table instead
  of the original's flat `0xA00` (DIV-0016). The row under the cursor is drawn
  in the 8 x 12 dialogue font on the same 8 advance, as the disc does, instead
  of the UI glyph blown up and thrown left (DIV-0017). All of it confirmed in game by the owner, 2026-09-21. The font table is no longer
  capped by anything but that guard, which is in our own `Text_DrawString`.
- **PSX functions pair with PC ones at scale** (2026-09-21,
  [`attract-remaining.md`](attract-remaining.md) §5): the PSX area descriptor
  table has a PC twin at `0x667590` (198 of 200 areas agree), and from its 728
  pairs `tools/psx_pair.py` grows 3,330 through call lists, size-checked
  position, shared tables and callers - 433 of them boot EXE functions - each
  method measured against call edges it was not chosen on. The same day's
  catalog found that `pe_funcs.py` misses every function reached only
  through a pointer, some 7,300 (§3 there), and that the WndProc is
  `0x4FC6F0`.
- **An agent can walk the game unattended** (2026-09-21,
  [`input-script.md`](input-script.md)): recipes of pad presses played inside
  the game, counted in its own frames and so repeatable from launch, with the
  window captured at each `shot`. Built on two measured facts: the pad word is
  the PlayStation's bit layout, and the input latch runs more often than
  frames, so the recipe keys on `Frame_Counter` `0x937F94`. It reached the
  Config screen, a save's field menu, and the first in-menu A/B of DIV-0010.
- **More of the exe's own text is English** (2026-09-21,
  [`dialogue-localisation.md`](dialogue-localisation.md) §8): the menu's
  button verbs on Config, Items, Ability, Equipment and Tactics (DIV-0018),
  the battle's command labels (DIV-0019), and New Game's default names -
  Ryu ... Peco, the Whelp - and Manillo the fish merchant's (DIV-0020);
  on 2026-09-29 the list headers, the stats and the status words
  (DIV-0064, kind 15). Each
  is a slot table in `.data` whose US twin sits beside data the PC kept byte
  for byte, which is how the build finds it on the player's disc. All but
  Manillo's are captured in game. Saves keep their names; the owner accepted
  gibberish across a language switch until a language-independent name
  system exists.
- **Battle is reachable unattended**: a new game plays into the opening's
  scripted fight (field mode 5), its command cross captured command by
  command ([`input-script.md`](input-script.md) §4); and since 2026-09-23 the
  owner's recorded combat route plays a random encounter back identically
  run to run - the oracle round 7 took the battle engine over against
  ([`takeover-queue-round7.md`](takeover-queue-round7.md)). The game also
  writes its own captures (`BOF3X_SHOT_DIR`, F11), so a run needs no window
  in front (DIV-0049).
- **Controls are ours** (2026-09-24, [`controls.md`](controls.md), PR 16):
  the pad through SDL3 - one pad (every connected pad, read as one, since 2026-12-24), hot-plug, a Nintendo-layout toggle - and
  the keyboard path as the original (DIV-0050); key and pad bindings in
  `bof3x.ini`, set in the launcher's Controls dialog by pressing the input;
  the Config panel's Controller row back to the PlayStation's one icon
  column (DIV-0051). All confirmed by the owner with their Xbox pad. The
  in-game binding screen is deferred ([`IDEAS.md`](IDEAS.md) I20).
- Four comparable projects surveyed for what they learned the hard way
  ([`prior-art/`](prior-art/)).

**State 3 is built (2026-10-11 afternoon and evening, `platform/state3`, merged as PR #53 on 2026-10-12):** `bof3x.exe`, an 8 KB image of
ours based at `0x400000` whose sections occupy Capcom's range, written by `tools/make_exe.py` and verified at build time,
imports `bof3x.dll` instead of being injected with it; `Engine_Main` maps `.rdata` and `.data` from the player's file or
the cache, binds the import slots, fills the stub page with `int3` and lets `InjectAll` write the jumps, sets x87
`0x027F`, and calls our `WinMain` on the main thread - no code of Capcom's is mapped ([`state3-design.md`](state3-design.md)
the brief, [`state3-build.md`](state3-build.md) the build and its checks, DIV-0094). The hosted build stays the fuzz
harness. The exe declares DPI awareness with DIV-0036's k from the display scale; the whelp portrait becomes its icon on
the player's machine (DIV-0095, [`exe-icon.md`](exe-icon.md)). **The away batch:** the exe host identical to the hosted
build on every page of the attract sequence and the ten Chinese routes; three findings, none the exe host's (four
Chinese pairs stale since DIV-0092; three raw pointer words of ours under `en-US`; one `en-US` route differing from its
pairs on `main`'s build too). **Watched by the owner in the end batch's disc-only installs (2026-10-12); not yet played; the icon and window not yet
looked at ([`exe-icon.md`](exe-icon.md)).**

**The disc-only round is done (2026-10-12, `platform/disc-only-round`, merged as PR #55, [`disc-only-round.md`](disc-only-round.md)):**
a cache built from a US PlayStation disc alone - `importer.py build`, `install --base`, the launcher's `cache=` - is an
image `bof3x.exe` maps and plays with no `BOF3.exe` anywhere: the pointer words from a layout table, the port's own
bytes from the engine by meaning, no operand of Capcom's read back, `.rdata` and the key table the engine's, the arenas
and the language layer's images the disc's own, the Capcom logo from the disc's movie by the player's ffmpeg. What a
disc cannot give is classed and logged (`recipes/exe-gaps.tsv`: at the round's end 2,183 bytes of Capcom's game values in 319 ranges - after the PSP round's
IM2 and VF, PSX-US 285 ranges and 1,141 game-value bytes - zero in a disc-built image, DIV-0101 provisional - the owner's call); two such gaps the attract reached were a rule (the
button map) and a place (the story-flag seed, on every disc in `GAME.EMI`). DIV-0096..0102. **Not played by anyone**
([`owner-review.md`](owner-review.md): the install, a key press in `bof3x.exe`, the movie, the disc's arenas and images).

**The PSP-only round is done (2026-10-12 night, `psp/round`, merged as PR #56, [`psp-only-round.md`](psp-only-round.md)):**
a cache built from a PSP disc alone - JP or EU, no PC file, no PlayStation disc - fills every `base/` container from the
PSP's own sections (the PSP's look as the base, the owner's call), its music from the PSP's sequences and banks, its
effects, jingles and Capcom logo from the PSP's ATRAC3plus and PMF by the player's ffmpeg, its language layer and its
image of `.data` from `BOOT.BIN`; the launcher offers three suites (graphics, audio, data), each the PlayStation's or the
PSP's, grayed by the discs the cache was built from, and beside a PlayStation base the PSP's audio, tables and Ryu's forms
are layers of their own. The PSP's two battle changes are switches, on under a PSP base. The owner's "fill them" took the
four largest game-value gaps off every disc build, PSX included. The same night: RF's review fixes and `main` merged
in, the end batch run live ([`psp-end-batch.md`](psp-end-batch.md)), the A/B/C harness built and run, the PSP's
widescreen choices taken at our 53 columns (DIV-0041), and the owner's visual findings fixed as more disc-carried gaps
(VF: the battle framing, the equip icons, the save menu's formats, the areas 16 / 45 crash; PSX-US gap ranges 351 to
285). DIV-0103..0114, D244..D257. **Merged as PR #56** (2026-10-12); next the follow-up round
(disc-only and PSP polish) and the disc-data preference inventory; the owner's eye, ear and play
([`owner-review.md`](owner-review.md)).

## The immediate order of work

**Direction set by the owner, 2026-09-19** — three stages, in this order:

1. **Replace every function the attract sequence reaches.** It was the part
   of the game with a regression oracle: 540 of 2,936 functions
   ([`call-trace.md`](call-trace.md)), each testable the day it was taken
   over. **Closed 2026-09-23 at 0 in scope** - what the attract sequence
   still runs of Capcom's is the CRT, the MP3 decoder, the Windows shell,
   the task system and the run-once platform set-up, left for
   [`IDEAS.md`](IDEAS.md) I8 / I12 by the owner's choice. The input-reached
   queue carries it on: routes the owner records, each A/B'd and traced -
   the shop (round six), the world map, a combat (round seven). The attract
   sequence's text boxes are the in-game dialogue engine
   ([`attract-mode.md`](attract-mode.md) §6), so stage 2 inherited a
   regression check from stage 1.

   Since then, by the owner's direction, other work has run alongside the
   routes, in this order:

   - **The UI overhaul** (from 2026-09-23,
     [`display-overhaul.md`](display-overhaul.md)). A Direct3D 11 backend
     behind DirectX 6's own objects (DIV-0031,
     [`render-backend.md`](render-backend.md)); WinMain, WndProc and the FMV
     player ours (796 ours, [`window-modes.md`](window-modes.md)) - a
     resizable window or a borderless one the size of the monitor with no
     mode-set anywhere (DIV-0032), the game running while unfocused with the
     pads zeroed (DIV-0033), the frame debt clamped (DIV-0034), the FMVs
     through MCI into the window at an integer scale (DIV-0035); the oracle
     and memory dump through `wm1`, the frame hash re-referenced as `wm1b`
     after a review found why every traced all-original run had ended 16 s
     in (the tracer's single step saved by a `pushfd` in Capcom's
     software-renderer set-up). Then integer scaling (DIV-0036), the CRT
     look (DIV-0037, [`crt-look.md`](crt-look.md); withdrawn 2026-09-27 for
     SatPixie, DIV-0043), **the widescreen survey
     build** (DIV-0041, [`widescreen.md`](widescreen.md)) - 426 x 240, the
     view shifted the PSP's way ([`psp-widescreen.md`](psp-widescreen.md)),
     culls widened, backdrop, fades and slide-outs re-authored - **the
     resizable window** (DIV-0042; the owner: both modes "work perfect"),
     and **the SatPixie look** (DIV-0043, [`THIRD_PARTY.md`](THIRD_PARTY.md)),
     the owner's chosen MIT shader with a sliders dialog. Owed: the oracle and
     hash once wide, a rescale under the older CRT look, the owner's tuning of
     the look.
   - **The world-map route** (2026-09-23 night, [`world-map.md`](world-map.md)):
     its A/B found the compass needle the PC port never draws, fixed in the
     backend (D41, DIV-0044); two groups then took the route's front - the
     map's frame, HUD and needle ([`world-map-hud.md`](world-map-hud.md), D42)
     and the sky backdrop with the wide bands filled (DIV-0041 amended,
     [`area-backdrop.md`](area-backdrop.md)) - 807 ours.
   - **The battle engine, round seven** (merged 2026-09-24 morning,
     [`takeover-queue-round7.md`](takeover-queue-round7.md)): the owner's
     combat route plays back identically run to run, so its 209 reached
     functions went in ten parallel groups - **1,020 ours**, the wave-2 batch
     passed: the combat A/B within the tile-edge class, oracle, memory dump
     and frame hash identical; D43..D57 written down.
   - **Quality of life** (2026-09-24): the sibling's three cheats as launcher
     settings (DIV-0045, DIV-0046, [`cheats.md`](cheats.md)); D5's complete
     fix, the frame deadline a double at the PlayStation's 29.97 (DIV-0047;
     the frame hash identical on all 10,319 frames, since logic reads no
     clock); **F1 toggles 2x** speed (DIV-0048), with a backend defect found
     and fixed on the way ([`render-backend.md`](render-backend.md)); the
     logo videos playing on when the window is not in front (DIV-0049) and
     the game writing its own captures (`BOF3X_SHOT_DIR`, F11,
     [`input-script.md`](input-script.md)).
   - **Controls** (2026-09-24, [`controls.md`](controls.md)): SDL3 pads and
     `bof3x.ini` bindings with a Controls dialog (DIV-0050), the Config
     panel's PlayStation icon column (DIV-0051) - 1,025 ours. Steps 1..3 of
     its plan are done and confirmed; step 4, the in-game binding screen, is
     [`IDEAS.md`](IDEAS.md) I20.
   - **The pointer-reached rounds, eight to ten** (2026-09-25..28; the wave
     table above): round eight took the 440 functions the three routes enter
     that no all-calls trace had armed; round nine the task scheduler and,
     through one fuzz harness, every spell overlay (D89..D132); round ten,
     through two more harnesses built on the same pattern, every chapter
     bank (the scenario round, I24) and every area overlay of worlds 0..4
     (the area round, I25), the round's debts in [`round-10-cleanup.md`](round-10-cleanup.md)
     and its defects D133..D161; round eleven, through a fourth harness,
     every BOSS overlay's code (the boss round, I26,
     [`takeover-queue-round11.md`](takeover-queue-round11.md)), round eleven's debts in
     that doc's section 7; round twelve, through the boss and scenario
     harnesses widened, the battle and field engines' resident code
     ([`takeover-queue-round12.md`](takeover-queue-round12.md)) - **6,891
     ours**, and since 2026-09-29 five recorded routes that enter rounds
     nine to twelve's code and match the original frame for frame.

   What is next is [`HANDOFF.md`](HANDOFF.md)'s to say.
2. **Then the text swap** - [`dialogue-localisation.md`](dialogue-localisation.md):
   overlay `DAT`s and an upscaled font table, both built locally from the
   player's discs. **Begun 2026-09-20: English dialogue draws in the attract
   sequence**, and by the evening the owner was playing it: dialogue,
   narration, menus, item and ability names (DIV-0005..0009); on 2026-09-21
   the menu's buttons, the battle's command labels and New Game's names
   (DIV-0018..0020); on 2026-09-24 the enemy names and banner words
   (DIV-0052, DIV-0053).
   **Four languages since 2026-09-24:** English, French and German
   (DIV-0054) and Japanese (DIV-0056), each from the player's own disc,
   `BOF3X_LANG=en|fr|de|ja` then, the tags `en-US|en-150|fr-FR|de-DE|ja-JP`
   since 2026-10-08 (the bare codes retired with an error 2026-10-10,
   DIV-0005). The world-map place plates follow the language
   (DIV-0055). Japanese names use pair codes (DIV-0057), and a layout switch
   keeps the original's full-width layout for `ja` / `zh` (DIV-0056).
   Japanese is seen by capture only; French and German are captured on the
   world map only. Still Chinese: some labels and headers, and text in artwork
   (the exe's own strings in Japanese mode are the Japan disc's since the exe-gap round's group JA,
   2026-10-31, D280)
   ([`HANDOFF.md`](HANDOFF.md)). What this means in detail is the owner's to
   say; the asset side of selectable languages is surveyed below ("A stated
   goal worth recording now"), and any swap is a divergence in the ledger
   sense.
3. **Then the combat module.** **Begun 2026-09-23/24, ahead of its turn:**
   the attract sequence never enters it, but the owner's recorded combat
   route became its oracle, and round seven took the 209 functions that
   route reaches. What the route does not reach - boss and event battles,
   the rest of the battle state handlers - needs further routes, or save
   states ([`IDEAS.md`](IDEAS.md) I13).

The numbered steps below are the history of how the project got here; this is
what orders new work.

### 0. Verify launch and stability — **passed 2026-09-19, enough to proceed**

Owner-tested on this machine, 2026-09-19: the launcher starts the game, the
intro FMVs play, the start screen works, and play continues **into the first
area**. That is the gate this step existed for — the game runs here — so
**phase 0 proper is unblocked** and is now the next piece of building work.

It also settles what was an open worry: the legacy DirectDraw display path,
including the exclusive-fullscreen `SetDisplayMode(640, 480, 16)` that FMV
performs before the title screen, works on Windows 11 today. Replacing it was
[`IDEAS.md`](IDEAS.md) I8, deliberate phase-3 work, not an emergency - and was
largely done on 2026-09-23 (DIV-0031, DIV-0032: no mode-set anywhere).

What this test did **not** cover, carried forward rather than blocking (kept
as the record of the time; menus, saves, battle and the attract sequence have
all been exercised since - see above):

- No written baseline of what "working" looks like beyond the first area — no
  battle, menu, save/load or long-session stability check.
- The known defects (fullscreen fallback, resolution handling) have not been
  reproduced and recorded.
- **There is an attract sequence — answered by the owner, 2026-09-19.** Left
  idle, the start screen plays through several areas with story text on screen.
  It is **not FMV**: on the PSX it ran through the overlays and the ordinary
  area code, so it is the real engine being driven, which is exactly the
  property that made TR1X's demos a determinism oracle
  ([`prior-art/tr1x.md`](prior-art/tr1x.md) §2.5). It is "not a full attract
  mode" — no recorded gameplay input is known — so what it can police is area
  load, scripting, text and rendering, not battle. What drives it and
  whether it is deterministic were [`IDEAS.md`](IDEAS.md) I6, answered the
  same day: it is deterministic, `Rand` included
  ([`attract-mode.md`](attract-mode.md)).

### 1. Read the exe, starting with asset loading

Set 2026-09-19. The `DAT/` work ([`DAT_CONTAINER.md`](DAT_CONTAINER.md)) left
concrete anchors — `LoadDatFile` `0x454590`, the filename table, the `SND\`/`BGM\`
name strings — in a subsystem whose inputs and outputs we can now parse and
diff, which also makes it the natural first replacement target for phase 0.
Steps are in [`HANDOFF.md`](HANDOFF.md). Overlaps phase 0 and does not gate it.

**Save file interchange was priority 1 here until 2026-09-19.** It is now
[`IDEAS.md`](IDEAS.md) I1: still the first visible win to go for, but only once
the game is up and running, since a converted save cannot be verified without
loading it. Step 0 cleared that gate and it was done the same day: both
directions convert, and PSX saves load and play on PC
([`save-interchange.md`](save-interchange.md)); PC→PSX is still checked
statically only.

### 2. The overlay corpus

**Demoted 2026-09-18, and worth less than believed.** Investigated in
[`overlay-transfer-feasibility.md`](overlay-transfer-feasibility.md):

- The corpus is **121 named overlay functions across 8 of 406 overlays**, not
  the 29,036 repeated across five documents. That figure had no artifact behind
  it. What the overlays really offer is **5,805 statically discovered function
  entries** — structure, not names — and a human role for 216 of 406 overlays.
- Indexing them is **actively risky**, not merely pending: it grows the BSim
  candidate pool ~17x and, done the way the sibling's tooling seeds the boot EXE
  into every overlay program, would flatten BSim's rarity scoring and silently
  degrade the boot-EXE ranks already published.
- The images are already extracted and complete on disk (406/406 verified), and
  the machine time is about an hour. Cheap to do, easy to do wrong.

This is a **PSX-side problem only**: overlays are a 2 MB-RAM technique, and the
PC port is one flat image with every function resident. It matters because the
name corpus is keyed by overlay and a bare PSX address is ambiguous without
knowing which was loaded.

Consequence: this drops below exe reading and phase 0. When it is done, it
must be on a database copy with the nine BSim pairs re-scored before and after.

### 3. Phase 0 proper — **done 2026-09-19**

Launcher, detour layer, generated symbol header, one toolchain. Described in
[`SCAFFOLDING.md`](SCAFFOLDING.md); exit test in its §5. Numbered 3 for history.

What phase 0 deliberately did not build: register-argument thunks for
non-standard MSVC6 conventions (wait for the first real case), a progress
report, the Ghidra round-trip (phase 1), and any CI — at the time no
workflow compiled `src/` (one has since 2026-09-25, `.github/workflows/build.yml`
beside the ledger checks in `checks.yml`), and the receipt policy below now has
something to bite on.

## A stated goal worth recording now

**Selectable localizations, built from the original releases' own assets.**
Japanese, English, German, French and Chinese all shipped officially. This is a
phase-5 target, not near-term work, but two findings make it worth writing down
while the groundwork is being laid:

- **There is no machinery to inherit.** Each PlayStation language was a separate
  compiled build on its own SKU — no language subdirectories, no language
  strings in any executable, and the regional executables are not
  address-compatible with each other
  ([`regional-builds.md`](../../BreathOfFire3Recomp/docs/regional-builds.md)).
  Language switching is something this project would *build*, and it is
  therefore a divergence in the ledger sense, not a port of existing behavior.
- **The asset side is enumerable and already surveyed.** Exactly **37 image
  sections** carry language, and 36 of 37 hash as four distinct images across
  the five releases — JP, US+EU sharing, France, Germany. The glyph atlas is a
  32 KB *texture* (not code), duplicated into every module that draws menus;
  plus the ending/kanji font and ~11 areas with text baked into scenery art.
  Every one of those sections is readable from a donor disc.

The design constraint that follows: **the player supplies the discs, the engine
reads the sections.** Shipping extracted glyph atlases would be distributing
Capcom's assets and would break the engine/data split that
[`LICENSING.md`](LICENSING.md) §3 says is not negotiable. Same model as
DevilutionX and OpenRCT2.

[`fixtures.toml`](../fixtures.toml) already carries all five PSX SKUs for this
reason — four as eventual localization donors, Europe/English cataloged only so
an unrecognized disc can be named rather than guessed at.

## Open decisions

- **How to CI an oracle that needs undistributable game data.** *Decided
  2026-09-18, partially.* Contributors are expected to supply their own copies
  — having both sides locally for side-by-side comparison is the workflow
  anyway, so validation is a formalization of it rather than new infrastructure.
  The shared contract is hashes, not artifacts: [`fixtures.toml`](../fixtures.toml)
  catalogs known builds and `tools/verify_fixtures.py` checks a local install
  against it, so two people can confirm like-for-like without anyone hosting a
  runner. That also removes the self-hosted-runner question and its fork-PR
  attack surface entirely.

  **Staleness policy, decided 2026-09-18: warn always, fail when the diff
  touches `src/`.** A documentation or tooling change should not be blocked on a
  differential run it cannot affect; a change to the game code should not merge
  on an assertion nobody re-checked. The warning is the part that matters — it
  is what stops the harness dying quietly the way OpenRCT2's did
  ([`prior-art/README.md`](prior-art/README.md) §1). **As of 2026-09-19 `src/`
  exists**, so the "fail" half of this policy is no longer hypothetical, and the
  receipt below is the next piece of infrastructure owed.

  **Receipt shape** (to build when there is something to verify, not before):
  a committed file recording the git SHA it ran against, the date, the
  `fixtures.toml` build ids on both sides, what was covered, the result, and the
  hashes of the vectors used. CI validates structure and freshness only — it
  never needs a byte of game data. **Still not built** - it was deferred while
  there was no `src/` and no harness; both exist now (the oracle, the memory
  dump, the frame hash), so it is owed. The CI workflow that compiles `src/`
  exists since 2026-09-25 (`.github/workflows/build.yml`, with the ledger and
  symbol checks in `checks.yml` beside the DCO check); the receipt does not.
- **Size floors for the matcher.** [`bsim-evaluation.md`](bsim-evaluation.md)
  shows tiny wrappers and very large functions are unreliable; nine pairs is too
  few to fit a cutoff.
- **The away day's calls (2026-10-13)** - [`owner-review.md`](owner-review.md), "2026-10-13, the away day": the
  disc-data inventory's Q6 and Q7, the arenas and Ryu's byte (D288), the Western weakness row, the hi-lo count, the
  US title layout (D277), wide and `Rand` (D283), the key icons' five questions, the two headerless recipes'
  saves. Answered and built since: D255's fix (DIV-0129, 2026-10-16), the Japanese fishing crash (D279,
  DIV-0144, 2026-10-18), the Western title mark (D266, PR #98, 2026-10-20) and the `ja-JP` layer for the exe's
  strings (D280, the exe-gap round's group JA, 2026-10-31).
- ~~**Phase 3 subsystem order.**~~ Moot since 2026-10-06: the game's own code is all ours (PR #43), and the
  platform layer followed through state 3 (#53).

## Outstanding obligations

- **Write findings back to the archival sibling.** We answered its open `0x0C`
  question from the PC side and established that `Rand` does not match between
  the binaries — which constrains *its* differential-testing plans too. The
  cross-reference relationship is reciprocal and we have taken without giving.
- **Contact TheRealBiggs** ([`PLAN.md`](PLAN.md) §8 step 1). Worth doing now
  specifically because there is finally something to offer rather than only
  questions.

## Known gaps in the record

- **No CLA**, and the DCO does not substitute for one
  ([`LICENSING.md`](LICENSING.md) §7).
- **No legal review** of the provenance, which `LICENSING.md` §5 says should
  happen before any commitment to a commercial timeline.
- **The exact MSVC product versions** behind `BOF3.exe`'s Rich header are
  unidentified — the public build-number tables consulted did not cover them
  ([`SHARED_SOURCE.md`](SHARED_SOURCE.md) §2).
- **`MsgBox_Step` returning a single BSim candidate** is unexplained and matters
  before relying on BSim for large battle functions.
