# The achievements round

**Status:** BUILT (all four stages, PRs #338 to #364, released in `v0.4.0-beta.4`; both services at once since PR #402. Written as a plan on 2026-12-09, when nothing was built. The owner's ask: the first draft of every achievement uploaded before `beta.3`, and a plan for the rest. Stage D rewritten 2026-12-11: RALibretro's pop-ups read, the badges fetched at the sign-in. Stage D's steps D-1, the notice queue, and D-2, the draw step, are built: 2026-12-12, section 5 "D-1 as built" and "D-2 as built"; the badge is a star until D-3. Step D-3, the badges, is built on the same branch, 2026-12-12, "D-3 as built": the owner changed D4 that day, and the game fetches the badges in the background while it is played.)

One plan for what is left of achievements (IDEAS I76, issue 313). It joins
four notes and does not repeat their findings:

| Note | Holds |
|---|---|
| [`achievements-draft.md`](achievements-draft.md) | The port's own list: 91 rows, their triggers, the owner's Ranked and board calls (9a to 9d) |
| [`achievements-recomp.md`](achievements-recomp.md) | What is built for Recomp Achievements: the library, the calls, `fight_won_<id>` |
| [`retroachievements-feasibility.md`](retroachievements-feasibility.md) | RetroAchievements (RA): the policy, the owner's calls, every address of set 11269 paired (sections 8, 9) |
| [`recomplauncher.md`](recomplauncher.md) | RecompLauncher itself: the manifest, the session, the wait, the exit codes |

Four stages. Stage A is the one `beta.3` waits for; B, C and D do not gate
it.

| Stage | What | Gate |
|---|---|---|
| A | The port's list, every row fired by the game, the first draft in RecompLauncher's developer hub | before `beta.3` |
| B | Ranked runs and the leaderboards | after A |
| C | RetroAchievements: the unknowns, then the build | after A; needs D |
| D | Pop-ups in the game: the notice and its badge | with C |

## 1. Where things stand (2026-12-09)

**Who does what, read from the two SDKs' own guides** (the library at the
pinned commit `89f4c47b`, `README.md`, `docs/SPEC.md`, `docs/adding-it.md`,
`docs/retroachievements.md`; RecompLauncher's source at `3f52f31`):

| | Recomp Achievements | RetroAchievements |
|---|---|---|
| The account and the sign-in | RecompLauncher's. The game never sees it | Inside the game: `rl_ra_login(user, password)` once, then a token the library keeps in a folder we name (`rl_ra_set_data_dir`) |
| The server | RecompLauncher talks to it; the game sends lines on a local pipe (`RL_SESSION`) | The library talks to retroachievements.org from the game, on its own threads (WinHTTP; the system's libcurl on Linux; on Android we give it the HTTP calls, `rl_ra_set_http`) |
| The list | Ours, hosted in the developer hub; the game fires named events | RA's set 11269 as it is; the library reads PlayStation memory through a reader we give it |
| The pop-up | RecompLauncher shows it (its `quiet` line tells a game to show none) | Ours to draw: `rl_ra_on_notice` hands each one over |
| Works without RecompLauncher | No | Yes |

So the library already carries most of what
`retroachievements-feasibility.md` section 7 listed as "not designed" for
RA: the HTTP calls, the token, the disc's fingerprint, casual-only, the
User-Agent. What stays ours for RA is the memory reader, the sign-in boxes,
and the pop-ups.

**Built** (`achievements-recomp.md`): the setting
`achievements=none|retroachievements|recomp`, the library in the build, the
start, the frame call, the save-loaded call, the Casual marks for cheats and
a quickload, and `fight_won_<id>` for the 55 event fights. Test Mode on the
Pi: fight 38 unlocks, the scripted loss of fight 13 does not.

**Measured 2026-12-09 on the owner's RecompLauncher install**
(0.95.0-beta.1): RecompLauncher opens an achievements session at each Play
and ends it when the game closes (its trail). With the launcher's wait
(PR 344) the session lasts from Play to the game's close. The install's
`bof3x.ini` has `achievements=none`, so the game's side has not run under a
real session yet. RecompLauncher's local store holds no list for the game.

**Not built:** only the rows a won event fight marks have an event that
can fire today; the bit, count and story rows have none (how many rows are
of each kind is counted when `list.json` is written, A2). No Ranked option,
no board, no RA client, no pop-up.

**The ranked key's secret** (`BOF3X_RANKED_KEY`, [`achievements-recomp.md`](achievements-recomp.md)):
the owner said on 2026-12-09 that it is made, and the repository's secrets
list it from that day (`gh secret list`, 2026-12-11). Release builds have
used it since: the `v0.3.1-beta.3` run of 2026-12-10 (run 48563462573) logs
"ranked key: 32 bytes written" in the "Draft release" job and both Linux
tarball jobs. (So
`achievements-recomp.md`'s "The workflow has not run with it" is out of
date.) A ranked save from such a build, saved and loaded, is not recorded.

## 2. Stage A: the list, complete, in the hub (before `beta.3`)

### A1. What the hub takes (from `docs/SPEC.md`)

One JSON file per game, written or pasted in the developer hub
(recompstore.com/hub, PC recomps, Achievements) once the game is claimed
there. The owner's claim was waiting for approval on 2026-12-09.

```json
{
  "format": 1,
  "game": "breathoffire3pcport",
  "source": "events",
  "console": "psx",
  "versions": ">=0.1.0",
  "achievements": [
    {"id": 1, "title": "...", "description": "...", "points": 10, "type": "progression", "event": "fight_won_1"}
  ]
}
```

Per row: `id` (ours, never reused), `title`, `description`, `points` (5, 10,
25 or 50), `event` (the name the game fires), and where it applies `type`
(`progression`, `win`, `missable`) or `bonus: true`. `console` is `psx`
here by the game's origin; the SDK's events example passes its console the
same way, and whether an events list needs it is not read. The list can change in
the hub without a release; the event names in the game cannot, so they are
fixed first.

What the format decides for us:

- **Beaten** needs every `progression` row and one `win` row; **Mastered**
  needs every row that is not `bonus`. So each row of the draft gets one of
  four marks: story rows `progression`, Myria `win`, draft section 2
  `missable`, and the owner chooses which rows are `bonus` (not needed for
  Mastered).
- **Points have a 50.** The draft uses 5 / 10 / 25.
- **No badge pictures.** Every achievement shows the same star in version 1
  of the format. Nothing to draw or upload.
- **`voids`** names settings of RecompLauncher's own boot profile. Our
  settings are in our launcher, so the game says Casual itself
  (`rl_ach_casual`), as it does now. No `voids`.
- **`versions`** ties the list to game versions; on another version
  RecompLauncher sends no list ("list paused" in its dev log). **Read from
  its source** (`ach.rs` `version_ok`, `boot.rs` `ver_key`, at `3f52f31`):
  the version compared is the one RecompLauncher recorded at install, the
  release's tag without its `v` (the owner's install: tag `v0.1.1-beta.2`,
  version `0.1.1-beta.2`), not what the game says of itself. A version is
  four numbers: `0.1.1-beta.2` is 0, 1, 1, 2, and **a version with no
  pre-release part counts after all of its betas**. Only the last number of
  the pre-release part is read, not its word. So:
  - `">=0.1.1"` does **not** match `0.1.1-beta.3` (a beta is before its
    release);
  - `">=0.1.1-beta.3"` matches `beta.3` and everything later; `">=0.1.0"`
    matches every `0.1.1` beta;
  - `alpha.5` counts above `beta.2` of the same numbers (5 against 2). No
    list should name an alpha.
  The first list's line: `">=<beta.3's tag without the v>"`. A fresh
  install of `beta.3` through RecompLauncher confirms it (the owner's
  check): the Achievements tab says why when a list is paused.

### A2. The list in the repository

The list is the port's own text (the draft's names and descriptions were
written for this project), so it lives in the repository and the hub gets a
copy:

- `tools/achievements/list.json`: the file the hub takes, the one source.
  It replaces `test-events.json` (55 placeholder rows) as Test Mode's list.
- A check (`tools/achievements/check_list.py`, in `checks.yml`): the format
  above; ids and event names unique; every event name is one the game can
  fire (a table of names in `src/game/achievements/`, read by the check);
  every name the game can fire is on the list or marked "not used yet".
- `achievements-draft.md` stays the reasoning; a row's text is changed in
  `list.json`.

### A3. The events to build

One place fires each kind, as the draft's "How the port reports them" says.
Names are generic and stable; the list maps them to rows.

| Kind | Rows (draft sections) | Event names | Where it fires | State |
|---|--:|---|---|---|
| Fight won | the draft's "F n" rows | `fight_won_<id>` | `GameMode5_Leave` | Built. Not checked in play: Myria (55), and that the six scripted losses leave the won bit clear |
| Save-block bit, 0 to 1 | genes (3, 18), masters and formations (4, 18), enemy kinds beaten (8) | `gene_<n>`, `master_open_<n>`, `formation_<n>`, `enemy_kind_<n>` | one scan of the named bit ranges, once a second and after each load | Built 2026-12-09, the enemy kinds as well (`enemy_kind_124`, `enemy_kind_180`, and `samples_beaten_all` over kinds 151 to 162): `events.inc`, [`achievements-recomp.md`](achievements-recomp.md) 3a |
| Save-block count reaches a value | fishing (5), the faerie village (6), collection (7) | `<what>_<value>`, one name per threshold on the list | the same scan | Built 2026-12-09 for the counts and the two ranks; the shops, the songs, the two items and the card games are not |
| Story step | story (1) that no fight marks, the two endings, the minigames | `chapter_<n>`, `story_ch<c>_flag_<n>`, `ending_power`, `logs_20`, `highlow_won`, `numbers_won` | the step's own place, or a scenario flag in the same scan where one exists | Built 2026-12-09 ([`achievements-recomp.md`](achievements-recomp.md) 3c). The three challenges built the same day (`fight_won_16`, `fight_22_round_10`, `fight_27_no_help`) |

The scan is one function over the save block (`save-editor-spec.md` has the
offsets): it keeps the last values it saw, fires a name when a bit rises or
a count passes a threshold, and does nothing in the frames a load is in
progress.

**What a loaded save already holds.** After `rl_ach_save_loaded()` the scan
runs once over the loaded block and reports every bit and count already
there with `rl_ach_event_earlier(name)`: kept by RecompLauncher, never
Ranked. Fight and story events have no bit of their own in every case; where
a scenario flag proves a fight was won, the scan reports it as earlier too,
and where none does, the row is earned only by play. Which fights have such
a flag is a reading task (`boss-fights.md`).

**The draft's open readings** ("Totals and what is open": Hide and Seek,
Momo's tower, the two endings, the rank names, the merchants' order, the
song cap, the GooKingSword's id) are each settled before its row's event is
written, by one read or one check in play. A row that cannot be settled in
time is left off the first upload, not guessed.

### A4. The owner's calls for the first upload

From the draft's "Decisions for the owner", plus what the format adds:

1. Which rows to cut or add; masters by opening or by last skill.
2. Whether draft section 2 (the missable challenges) is in the first list.
3. Names and descriptions, final for the draft upload. The owner renamed
   draft achievements themselves (2026-12-04): their names are kept, not
   reworded by an agent.
4. Points on the hub's scale, with or without 50s.
5. Which rows are `bonus`.
6. The solo rows (draft 9b): on the first list as Casual-open rows, or held
   for stage B.

### A5. Checks before the upload

1. **Test Mode, every kind.** `RL_ACH_TEST=tools/achievements/list.json`
   with recipes: an event fight won, a gene taken, a count passed, a story
   step, a save loaded that already holds unlocks (they come as "earlier"),
   a quickload (Casual). A name not on the list is marked PROBLEM.
2. **The library's fake launcher** (`sdk/tests/fake_launcher.py`): the
   lines the game sends, on Windows and on Linux.
3. **One run under RecompLauncher** with the list as a draft in the hub and
   `achievements=recomp`: an unlock, its pop-up over our window (windowed
   and full screen; RecompLauncher draws it, not us), the unlock in the
   launcher's Achievements tab, and an event with no row (what the launcher
   does with it is not known).
4. **Android and Linux:** the channel differs there (`tcp:` on Android, a
   socket on Linux). One unlock on each, or a line in the release notes
   that says they are not checked.

### A6. Done when

The list in the hub holds every row the owner kept; each row's event has
fired once in Test Mode; one unlock has been seen in RecompLauncher; the
`versions` line matches `beta.3`.

## 3. Stage B: Ranked runs and the leaderboards

The design is the owner's (draft 9a, 9c, 9d; calls of 2026-12-04). This
stage builds it. Nothing below is a new decision except the items marked
open.

### B1. What to build

| Piece | Where | From |
|---|---|---|
| The launcher's Ranked check box; with it on, every cheat off and grey | the launcher's Game Options page, `bof3x.ini` | 9c. The launcher makes no library call (`retroachievements-feasibility.md` 5a, risk 1) |
| The ranked byte, set at New Game with Ranked on | save block `+0x1042` | 9c, answer 4 |
| The run's frame count, one per logic tick from New Game | save block `+0x1043..+0x1046` | 9a |
| The keyed tag over the block, written at each ranked save, checked at load | save block `+0x1047..+0x104E`; the key from a GitHub secret at release build | 9d |
| A save written with Ranked off, a quickload, or a tag that does not match: the run is Casual from there | the save and load paths, `DoLoad` | 9c, answers 1 and 2 |
| `rl_ach_casual(...)` before any report unless Ranked is on now and the save carries the byte | `src/game/achievements/` | 9c, "The check" |
| The boards: fastest clear, lowest level, fewest battles, fewest turns against Myria | `rl_ach_lboard(id, value)` when fight 55 is won; `leaderboards` rows in `list.json` (`format`: `frames` for the first, `value` for the rest, `lower_is_better`) | 9a |
| The save editor clears the byte and the tag on every write | `../bof3-save-editor` | 9c |
| The three new save fields in the save's table | [`save-editor-spec.md`](save-editor-spec.md) | 9c |
| A ledger entry: a mode that locks options and three new save fields | [`DIVERGENCE.md`](DIVERGENCE.md) | 9c |

### B2. Open, to settle before building

1. **The tick.** Which counter is "one per logic tick" (the state-hash
   tools count one), its rate, and that it runs in menus, movies and loads
   as 9a asks. The board's `frames` format shows a time from a count: at
   what rate does RecompLauncher read frames? If its rate is fixed and is
   not ours, report milliseconds computed from our count instead.
2. **What else is Casual.** `achievements-recomp.md` section 2 left these
   out on purpose until Ranked: fast-forward (DIV-0048), the frame between
   frames (DIV-0230), the solo mode, the `on=` behaviours, the desert
   faerie (DIV-0204), mods, a language layer. A board that times a run
   needs an answer for each. The frame count does not change with
   fast-forward, so it may stay allowed; the owner's call.
   **Settled 2026-12-09 (the owner):** a mod that changes more than text,
   the desert faerie and the blue skill name (DIV-0179) are off under
   Ranked, grey in the launcher as the cheats are; a text-only mod, a
   language layer and furigana stay on
   ([`achievements-recomp.md`](achievements-recomp.md) 3b). The same day:
   **fast-forward and the frame between frames stay allowed.** The count
   rises once a logic pass, so neither lowers it (the in-between is a
   second present inside one pass; read from `magic_080.cpp`, no pair of
   runs compared). Fast-forward could only add frames where a scene waits
   on audio, so F1 now runs x1 during such a wait (DIV-0048, amended).
   Still open: the solo mode, the ini's `on=`.
3. **The key.** Chosen once (changing it makes every ranked save Casual).
   Where a build without the secret stands: it makes no ranked saves, which
   is the point (9d). Does the Linux tarball, the Android package and the
   Flatpak build get the same key? Each is a release artefact of ours.
4. **A ranked run across devices.** A save copied by RecompLauncher's cloud
   to another PC of the same player: RecompLauncher's own "copied save"
   check may mark it Casual whatever our tag says. Read its rule before
   promising it.
5. **The solo rows** (9b): Ranked only, or open; "champion if present";
   the level-1 start as its own tier.
6. **The board's entry when the run is Casual.** Draft 9a: a value counts
   only from a ranked run. So with the byte clear the game sends no
   `rl_ach_lboard` at all, not a Casual one.

### B3. Checks

A ranked New Game to a save and back (the byte, the count and the tag
hold); each way to Casual (Ranked off at save, a quickload, an edited byte,
an edited block with the old tag, a dev build's save); the editor's write;
the board line in Test Mode at a crafted fight 55; the cheats grey with
Ranked on.

## 4. Stage C: RetroAchievements

The places are found: every address of set 11269 has a PC answer
(`retroachievements-feasibility.md` 9a). The library carries the client
(section 1 above). What is left is unknowns first, then a small build.

### C1. Unknowns to investigate

| # | Unknown | How to settle it |
|---|---|---|
| 1 | **Values, not only places.** No achievement has been watched firing | With the reader built: the 16 save-block-only achievements first, then one battle achievement, in an install built from the US disc. The library's `ra_check` tool lists the set with the owner's own account before any of our code runs |
| 2 | **The casino's cards** (18 addresses, 2 achievements) are inferred; the Western discs load `COMMU02B`, only `COMMU02` was read | Read `COMMU02B` on the US disc |
| 3 | **Text bytes.** One achievement compares an item name's bytes (9f); another language's text will not match | List which installs hold the US disc's bytes there. The owner accepts the difference for casual mode (call 3); the launcher's page should say it |
| 4 | **Overlay addresses** mean their variable only while that overlay is loaded | The reader answers 0 outside it, or what the PlayStation would hold; decide per range and check against RALibretro's behaviour on one |
| 5 | **Our divergences against RA's rules.** The no-fail minigames (DIV-0188) and the fishing, woodcutting and casino achievements; every cheat; mods | Survey the ledger against the set's subjects. The library's rule: `rl_ra_hold(1)` while a gameplay-changing mod or cheat is on. Which of ours count is the owner's call, the same list as B2 item 2 |
| 6 | **The fingerprint.** RA names the game by a hash of the disc (`SYSTEM.CNF`'s boot file). The install is built from the disc; is the disc still there at play? | `sources.toml` holds the disc's path: `rl_ra_load_game_file(path)` while it exists. If the player moved the disc: hash once at setup and keep the hash (`rl_ra_load_game_hash`), which stays honest because the hash is of the player's own disc. The owner's call 3 forbids a hash we did not compute from their disc |
| 7 | **`psx` through this library.** Its guide lists `psx` as a console; whether its hash code reads a `.cue`/`.bin` pair, a `.chd` and each form our importer takes is not read | Read the pinned rcheevos' hash code and try `ra_check` on each form we accept |
| 8 | **The sign-in's place.** The library's sign-in is a call in the game's process; our rule keeps library calls out of the launcher | Options: (a) boxes in the game (the quick menu or a first-run screen), (b) the launcher runs `bof3x.exe` in a sign-in mode that draws nothing and ends, (c) read the licence again for `rl_ra_*` in our own launcher: the rule came from section 3 of a licence about Recomp Achievements' launcher terms, and RA's part talks to RA, not to RecompLauncher. (c) first: it is a reading task and may make (a) and (b) unneeded |
| 9 | **The token's folder.** A token is account data | In the home, not in `game\`: RecompLauncher's cloud copies only `game/BISLPS*.DAT`, so it would not upload it; keep it out of the logs (`log-paths.md` covers paths, not this). Android: the app's own folder |
| 10 | **The quicksave.** The library wants its state stored with a save state (`rl_ra_state_save` / `_load`) and `rl_ra_reset()` at a reset | The quicksave format gains a block; a quicksave from before has none. Read `quicksave.md` for where a new block goes |
| 11 | **The wide image (I53)** moves memory | The reader is a table of ranges over symbols, not fixed PC numbers; check it against a moved image |
| 12 | **Pause.** `rl_ra_idle()` about once a second while paused | Where our loop does not call `rl_ach_frame` (it calls it every pass today, paused or not: nothing to do unless that changes) |
| 13 | **Both services in one build.** The setting runs one at a time (until 2026-12-22: section 7); the library builds both in with `RL_ACH_RETROACHIEVEMENTS=ON` | The licence note (5a) was read for Recomp Achievements alone: read it again for this build. `THIRD_PARTY.md` section 9 gains rcheevos' `hash` part if it is new |
| 14 | **RA's hardcore page** was not read; hardcore is closed to recomps | Read it once, so nothing built now has to be undone later. No hardcore work |
| 15 | **The credit.** "Powered by RetroAchievements (retroachievements.org)" where it is used | The launcher's Achievements page and the README |

### C1a. What the reading settled (2026-12-09)

Read: the library at the pinned commit `89f4c47b` (`LICENSE`,
`docs/retroachievements.md`, `sdk/CMakeLists.txt`, `sdk/src/rl_ra.c`,
`sdk/tests/ra_check.c`) and the rcheevos inside it
(`src/hash/rc_hash.c`, `rc_hash_disc.c`, `rc_cdreader.c`,
`src/client/rc_client_do_frame.c`, `src/runtime/rc_consoleinfo.c`).

| # | Settled | How |
|---|---|---|
| 7 | **A `.cue` hashes, and so does a single `.bin`. A `.chd` and a `.zip` do not.** | `rc_hash_psx` opens track 1, reads `SYSTEM.CNF`'s `BOOT` line and hashes the boot file's name and its bytes (the size from the PS-X EXE header, plus 2048). The library's own disc reader opens `.cue` and `.gdi`, and anything else as one raw track (`cdreader_open_track_iterator`); a `.bin` over 32 MB is tried as a PlayStation disc. It has no `.chd` reader, and the build sets `RC_HASH_NO_ZIP`. Our importer takes `.cue`/`.bin` and `.zip`: a zipped disc needs item 6's second road (the hash kept at setup, computed from the player's own disc bytes by the same rule) |
| 8 | **(c) does not make (a) and (b) unneeded.** The licence makes no difference between `rl_ach_*` and `rl_ra_*`: both are "the Software", and section 3 is about any use "in or for a Launcher". Our launcher reads as part of the Game, as before (feasibility doc 5a, risk 1), and the margin that put every `rl_ach_*` call in the game holds for `rl_ra_*` the same | Proposed: road (b). The launcher takes the name and the password in its own boxes and starts `bof3x.exe` in a sign-in mode that draws nothing: it reads the two on its standard input, calls `rl_ra_login`, waits for the notice, and ends with a code. Only the token stays, in the home. Sign-out and the list (`rl_ra_list`) go the same way. The owner's call |
| 13 | **Both services in one build: allowed.** Section 2 covers the whole Software for a Game, and `rl_retroachievements.h` is under the same licence. The added rcheevos sources (`client`, `api`, `hash`) are the same MIT rcheevos; `RC_HASH_NO_ENCRYPTED` leaves the 3DS decryption out | `THIRD_PARTY.md` section 9 says it. One note: with `retroachievements` chosen under RecompLauncher, `rl_ach_init` still opens RecompLauncher's channel; the game then sends it no event |
| 14 | **Hardcore: nothing built here has to be undone.** Hardcore forbids loading a state, cheats, and slow or stepped time; a client must be validated by RA for it, and a User-Agent RA does not know has its hardcore unlocks made casual by the server. The library never turns hardcore on | RA's FAQ and the rcheevos wiki's `rc_client` integration page, read 2026-12-09. RA's "global leaderboard and achievement hardcore rules" page and its docs' own `rc_client` page gave 404 that day and were not read |

Also read, and it shapes the reader: **an address the reader does not answer
turns the achievement off, not wrong.** At a set's load rcheevos reads one
byte at every address (`rc_client_validate_addresses`); a read that gives 0
bytes marks every achievement and leaderboard that uses the address
"Unsupported" and stops checking it. So the view answers 0 bytes for what
has no PC home, and never a made-up value. RA's PlayStation addresses are
`0x000000..0x1FFFFF` for the main memory and `0x200000..0x2003FF` for the
scratchpad (`rc_consoleinfo.c`); the set reads none of the scratchpad.

### C2. The build, once the unknowns allow

**Built 2026-12-09** (branch `achievements/ra-client`): steps 1 and 2 and
the log half of step 4, with nothing yet watched against the server.

- The library's RetroAchievements part is on for Windows and Linux
  (`cmake/rl_achievements.cmake`); Android stays off until it has an HTTP
  path (`rl_ra_set_http`).
- The reader, `src/game/achievements/ra_view.cpp`: the tool's tables as
  `constexpr` ranges, each PC address through `Img()` (so a moved image
  reads right, item 11), with `static_assert`s on one sample of each rule
  and a start-up check that no two ranges overlap. It is written by hand
  beside the tool, not generated: change the two together. The port's own
  bytes in the save block's free tail (+0x1041..+0x10AB) read as 0, which
  is what the PlayStation holds there.
- `BOF3X_ACHIEVEMENTS=retroachievements` (`Achievements_Start`): needs
  `BOF3X_RA_HASH` (the hash of the player's US disc, from setup; below) or
  `BOF3X_RA_DISC`, the path of that disc's image (`.cue` or one `.bin`,
  for a hand-set environment), and `BOF3X_RA_DIR`, the folder for `retroachievements.json`
  (the token, item 9: the launcher will name the home; the desktop game
  does not link `common/home.cpp`), and is a Fatal without either.
  `rl_ach_init("psx", RaView_Read)`, `rl_ra_enable("bof3x", <version>)`,
  `rl_ra_load_game_file`.
- Notices go to the log as `retro` lines (the sign-in ones without their
  text, which names the account). Of rcheevos' own lines only the
  "Invalid address" warnings are logged.
- A cheat does not hold the rules (below; the first build's `rl_ra_hold(1)` is out). A quickload
  starts every half-done rule again (`rl_ra_state_load(NULL, 0)`), until a
  quicksave holds the rules' state (item 10).
- **The sign-in, road (b) (the owner's call, 2026-12-09).** The game
  program has an account mode (`Achievements_Account`, called by both exe
  hosts before anything of the game is set up): `BOF3X_RA_ACCOUNT=status`,
  `signin` or `signout`, with `BOF3X_RA_DIR`. `signin` reads the user name
  and the password as two lines of standard input and nothing else carries
  them. One line comes back on standard output: `signed-in <name>`,
  `signed-out`, `signed-out expired`, or `failed <why>` (exit code 2). The
  mode opens no log (`LogOpen`), so the last game's `bof3x.log` stays.
- The launcher's Achievements page has one line of the account and an
  Account... button, which shows the account in place of the tabs, as
  SatPixie's Options... does (the owner, 2026-12-09: the window has room
  for what hardcore mode will need). The window has the notice (the
  launcher keeps a token and the user name in `retroachievements.json` in
  the home, never the password; the file's path is shown), the boxes (user
  name, password shown as dots, "Make an account token"; or "Signed in as"
  and "Delete the account token"), and the credit line. The page asks the
  status once when it opens. The password box is cleared when the sign-in
  starts and when the window closes. The launcher makes no library call: it starts the game
  program (`ToolRun::StartProgram`) with the input on a pipe
  (`os::ChildSpec::input`, new in the seam, at most 4096 bytes).
- The launcher's choice is open (`kAchievementsClients{true, true}`) for an
  install built from the US disc. At a start it hands over
  `BOF3X_ACHIEVEMENTS=retroachievements`, `BOF3X_RA_HASH` and
  `BOF3X_RA_DIR` (the home) when the cache's manifest holds the disc's
  hash (`ConfigRetroHash`); for a cache built before the hash was kept it
  hands over nothing and says why, on stderr and on the page (build the
  install again).
- **The hash at setup (item 6; the owner, 2026-12-09: from the US
  PlayStation disc only).** `tools/ra_hash.py` works out RetroAchievements'
  PlayStation hash (rcheevos' `rc_hash_psx`: the MD5 of the boot file's
  name and its bytes) from the disc the player gave, in whatever form
  setup read it (a `.zip` too). The importer's manifest step writes it as
  `[retroachievements] build = "psx-us"`, `hash = ...`, for build `psx-us`
  alone; `ManifestRead` keeps it only for that build and only as 32 hex
  digits. The game hands it to `rl_ra_load_game_hash`. No hash is in the
  repository and none comes from a list. Measured 2026-12-09: on the
  owner's US disc `ra_hash.py` and rcheevos' own `rc_hash_generate` (the
  pinned library, built for the test) gave the same 32 digits, and a setup
  from that disc into `D:\bof3x-runs\ra\home` wrote the table.

- **Cheats do not hold the checks (the owner, 2026-12-09).** The first
  build called `rl_ra_hold(1)` while a cheat was on, which was not the
  owner's call and is stricter than casual mode asks. It is taken out: with
  no hardcore mode here there is no reason to block cheats, and when
  RetroAchievements allows one it will say what must be off. Measured the
  same day on the owner's install (`bof3x.log`): signed in, the set loaded
  by the hash (99 achievements, casual), no "Invalid address" line.

- **The first live unlock (2026-12-09, the owner's play).** A new game on
  the owner's install, cheats on, RetroAchievements chosen: `bof3x.log`
  has `retro       unlock 106960` (3 points), and the owner saw the unlock
  on the account's page at RetroAchievements. This proves the sign-in, the
  hash, the reader for that rule's addresses, and the send. The other 98
  rules have no live proof.

Checked: `config_tests` 5,600 checks and `os_tests` 680 checks, 0 failures
(Windows; the new input pipe has a test there, its POSIX half is not run).
The account mode answered `signed-out` for `status` and `signout` with no
sign-in kept. The page and the account window were drawn in a check
(`--script "open game 4; ...; press Account...##ra; ..."`). The sign-in and a game start with the hash
are the owner's, below. No name or
password was sent to RetroAchievements from this work; the first is the
owner's.

Not built: the quicksave block (item 10), `rl_ra_idle` (item 12), the pop-ups
(stage D), the list on the launcher's page, the credit in the README.

1. The reader: `tools/ra_coverage.py`'s tables become a generated range
   table in the game (block, paired, rule, synthetic), PlayStation address
   in, bytes out. US-disc addresses.
2. `rl_ach_init("psx", reader, NULL)` when the setting is
   `retroachievements`; `rl_ra_set_data_dir`, `rl_ra_enable("bof3x",
   <version>)`, the fingerprint (C1 item 6).
3. The sign-in (C1 item 8) and the launcher's page: signed in as, sign out,
   "achievements are casual", the list (`rl_ra_list`), the credit.
4. The notices through stage D (its badges are fetched at the sign-in: D4).
5. (Dropped 2026-12-09, the owner: cheats do not hold casual mode.) `rl_ra_hold` from the same test that says Casual for Recomp
   Achievements (one function, two services).
6. The library's `test_ra` runs the flow against a pretend server; then the
   owner's account and one real unlock.

## 5. Stage D: pop-ups in the game

**Why we need our own.** RetroAchievements' notices are ours to draw: the
library hands over a kind, a title, a text, points and a picture address
(`rl_ra_on_notice`, `rl_ra_notice_t.image_url`), and asks that they be marked
as RetroAchievements'. Today `RetroNotice` in
`src/game/achievements/achievements.cpp` writes each one to the log and
nothing more. Recomp Achievements' pop-ups are RecompLauncher's, and it tells
the game to show none; ours stays silent in that mode unless check A5 item 3
shows that RecompLauncher's cannot be seen over our window in full screen, on
Linux or on Android.

### D0. What RALibretro does, and why we do not use it (read 2026-12-11)

RALibretro's pop-ups are not its own: they are `RA_Integration.dll`
(RAIntegration, RetroAchievements' toolkit for desktop emulators), read in
the owner's kit under `CDImage/ralibretro` (git-ignored). Its strings name
`OverlayManager`, `PopupMessageViewModel`, `OverlayWindow::CreateOverlayWindow`
and `LocalBadgesModel`. What the kit holds:

| Part | What it is |
|---|---|
| `Overlay/theme.json` | The pop-up's look: one font (Tahoma), sizes 26 / 18 / 16 for title, subtitle and detail; a background for each mode (softcore, hardcore, mastery), a border, a text shadow, a colour for the title, the description and the detail |
| `Overlay/*.wav` | A sound for each kind: `unlock`, `rareunlock`, `info`, `login`, `acherror`, `lb`, `lbcancel` |
| `RACache/Badge/` | The badges: `<BadgeName>.png` and `<BadgeName>_lock.png`, 64 x 64 PNG. Set 11269 (`RACache/Data/11269.json`): 100 achievements, 96 badge names, both forms of each present, 707 KB for all of them |
| `RAPrefs_RALibRetro.cfg` | A corner for each kind: unlock and information bottom-left, mastery top-middle, challenge and leaderboard counter bottom-right. (This file also holds the owner's RA token: it stays where it is.) |

**Not used as code, for three reasons.** (1) It is Windows only and draws
in a window of its own over the emulator's, which is the case D2 item 1
avoids (full screen, Linux, Android). (2) It is a different client: it
takes the place of rcheevos' `rc_client`, which our library already runs
through `RaView_Read`, and it brings RA's hardcore and developer tools,
which this round leaves out. (3) The sounds and the background are RA's
files; their terms are not read, so we ship none of them.

**The sounds, read 2026-12-12.** The seven `.wav` files are in
RetroAchievements' `RAInterface` repository (`overlay/`), which is under
the MIT licence. A `sounds.txt` beside them says where each one is from:
`unlock` is the Xbox 360's achievement sound, `rareunlock` is from Super
Mario 64, and the other five are effects of Super Mario Bros. 3. A licence
cannot grant what its giver does not hold, so reason (3) stands and is
firmer. (Steam Achievement Notifier, which the owner has used, has three
sounds and no licence at all for them or for its code: read the same day.)

**Used as a reference:** the card's layout (a 64-pixel badge left, title,
description, points), the badge's two forms and their names, and the corner
for each kind as our first defaults.

### D1. What a notice is

| Kind (the library's) | Shown as |
|---|---|
| unlock | a card: badge, title, points, "RetroAchievements" |
| set completed | a larger card |
| progress ("12/30"), challenge under way | a small corner mark, until hidden |
| game ready ("3 of 40 unlocked (casual)") | a short line at the start of play |
| signed in, sign-in failed, sign in again, no set for this copy, server error, offline and back | a short line; the sign-in ones also beside the sign-in boxes |

### D2. Design questions

1. **The layer.** Drawn after the game's frame, in the window's own pixels,
   so it is sharp at every scale and filter and is not part of a capture of
   the game's frame or of the state hash. The quick menu
   (`src/game/menu/quick_menu.cpp`) draws inside the game's frame with the
   game's font; a notice is not game content and should not use the game's
   window code. Read how the renderers (Direct3D 11, SDL GPU, Vulkan paths)
   can take one more textured quad and a line of text after the scale step.
2. **The text.** Titles and descriptions come from RA in RA's words, in
   Latin script; our own lines ("Signed in", "Offline") are ours and follow
   the STE rule. The font: the launcher's (Droid Sans is in the tree), not
   the game's glyph set.
3. **The badge.** Settled in D4: fetched at the sign-in, kept in the home,
   read from disk during play.
4. **The queue.** One card at a time, a few seconds each, several unlocks
   in a row, a burst after a load joined into one line.
5. **Where and how long.** First defaults from D0 (unlock bottom-left,
   completed top-middle, challenge and progress bottom-right); the owner
   tunes them by eye from captures. A setting for off, and for the corner.
6. **Sound.** A short sound of our own, or none. Not a game sound, and not
   RA's `unlock.wav`. The owner's call.
7. **Pause, movies, the quick menu, fast-forward.** A card waits while a
   movie plays? Shown over the quick menu? Its time counted in real time,
   not game frames.
8. **The ledger.** The game shows something it did not: an entry, with the
   setting that turns it off.
9. **Reuse.** The same card can serve Recomp Achievements where
   RecompLauncher's pop-up is not seen (if A5 shows that), and later
   notices of our own (a quicksave made, a route recorded). Build it as a
   notice queue with a draw step, not as an RA feature.

### D3. Checks

Each kind shown from a test switch with no server (a list of fake notices);
every renderer; windowed, full screen and each scale; a capture of the
game's frame holds no card; the state hash of a run is the same with cards
on and off. For the badges: a sign-in with no connection keeps the token
and fetches the pictures at the next `status` run; a server that does
not answer releases the page within 20 seconds, during the sign-in and
during the badges; a sign-out deletes the
folder; a run stopped in the middle of the fetch leaves no partial file.

### D4. The badges: fetched at the sign-in (the owner's call, 2026-12-11)

> **Changed 2026-12-12 (the owner's call).** The check at this section's end
> found that a load of the set starts an RA session
> (`rc_client_begin_start_session`, `rc_client_load.c`, in every load). So
> the account run does not load the set and fetches nothing. The game
> fetches the badges in the background while it is played, and a card shows
> a star until its file is there. Items 2, 3 and 7 and the 15-second limit
> on the two sign-in waits are built as written. Items 1, 4, 5 and 6, the
> page's hold of Play, the `badges <n> <of>` lines and the launcher's
> 20-second stop are not built and are not planned. "D-3 as built" below is
> the record; the text here is the plan as it was.

The launcher's "Make an account token" button already runs the game program
once, in account mode (`BOF3X_RA_ACCOUNT=signin`, `Achievements_Account`),
and that run writes `retroachievements.json` to the home. The badges are
fetched in the same run, so play never waits on the network for a picture.

1. **After `signed-in`,** when the launcher also gives `BOF3X_RA_HASH` (a
   `psx-us` install; on any other install RA is grey and no badge is
   needed), the run loads the set by hash (`rl_ra_load_game_hash`), waits
   for `RL_RA_NOTICE_GAME_READY`, and reads every achievement's
   `image_url` with `rl_ra_list`.
2. **Both forms.** `rl_ra_list` gives the unlocked badge for an unlocked
   achievement and the locked one otherwise. RA names them
   `<BadgeName>.png` and `<BadgeName>_lock.png` at the same address (D0),
   so the run makes the other name from the one it has and fetches both.
   About 192 files, about 0.7 MB for set 11269.
3. **The cache:** `<home>/retroachievements/badges/`, beside the token,
   not in `game\` (RecompLauncher's cloud copies `game\`). A file is
   written under a temporary name and renamed when whole, so a run that is
   stopped leaves no half picture. A file already there is not fetched
   again; a badge RA changes later has a new `BadgeName`, so names never go
   stale.
4. **The fetch.** The library offers no HTTP for this, so the account run
   fetches them itself: WinHTTP on Windows, the same path as
   `rl_ra_set_http` on Android, and on Linux what the library's own HTTP
   uses there. One request at a time is enough for 192 small files; the
   launcher's line says "Getting the achievement pictures (n of 192)...".
   A failure leaves the token as it is: the account is signed in, and
   the pictures that are missing are fetched next time.
5. **Next time:** the launcher's `status` run (each time the page opens)
   does step 1 again, but fetches only the files that are not there. So
   a set that RA revises, or a sign-in made with no connection, gets its
   pictures later without a new sign-in.
6. **In play:** the card reads `<BadgeName>.png` from the cache (the name
   is the last part of `image_url`) and decodes the PNG once. A file not
   there shows a plain star. The game makes no request for a badge.
7. **Sign out** deletes the token and the `badges/` folder with it.

**The page waits for the run, 15 seconds at most (the owner's call,
2026-12-11).** The page already greys its buttons while an account run is
under way (`RetroAccountPage`'s `busy`), but nothing limits how long that
lasts: the game program waits 30 seconds for a kept token and then 60
for an answer to a sign-in (`AccountWait`). The new limits are:

- **One limit, 15 seconds, for each wait on RetroAchievements:** the kept
  token's check, the answer to a sign-in, the set's load, and each badge.
  It is a limit on silence, not on the whole run. So 192 badges can take
  longer than 15 seconds in total, but one request that does not answer
  in 15 seconds stops the run. `AccountWait(30, ...)` and
  `AccountWait(60, ...)` both become 15.
- **The page holds while the run works.** The boxes, both buttons and
  **Play** are grey, and the line under the boxes says what the run waits
  for: "Asking RetroAchievements for a token...", then "Getting the
  achievement pictures (n of 192)...". The run writes one line for each
  stage (`badges <n> <of>`), so the page can show the count. Play is held
  so that the game does not start and read the token or the cache while
  the account run still writes them.
- **The launcher's own limit.** If the run writes no line for 20 seconds
  (the 15-second limit and some time to start), the launcher stops it
  and says "RetroAchievements did not answer in 15 seconds. Try again
  later." This also covers a run that stopped responding.
- **What a timeout leaves.** During the sign-in: no token, signed out,
  the line above. During the badges: the token stays and the account is
  signed in. The page says "Some achievement pictures are missing. The
  launcher gets them the next time you open this page." (item 5). Files
  are renamed only when complete, so a stopped run leaves no partial picture.
- **The status run** (when the page opens) holds the page in the same way,
  but it holds Play only while it fetches badges. Checking a kept token
  does not hold Play: the game checks the token again at its start.

**To check before building item 1.** Loading the set in the account run
may start an RA session (`rc_client` sends a "start session" when a game
loads), which can show on the player's RA profile as "playing Breath of
Fire III" for a moment. Read `rl_ra.c`'s load path and the server's reply
with `test_ra`'s pretend server. If it does, ask RecompLauncher's
maintainer for a call that returns the set's list without a session,
or read the patch data's badge names from the reply the load already
gets.

### D5. The build, in steps

| Step | What | Done when |
|---|---|---|
| D-1 | **Built 2026-12-12** ("D-1 as built", below). The notice queue: kinds, times in real seconds, a burst joined into one line; a test switch (`BOF3X_NOTICE_TEST`) that feeds a list of fake notices with no server | Each D1 kind goes through the queue in the log, in order, with its times |
| D-2 | **Built 2026-12-12** ("D-2 as built", below; Linux, Android and full screen not seen). The draw step after the scale step, on each renderer: one textured quad (the badge), text in Droid Sans, a panel behind it | Each kind drawn from the test switch on each renderer, windowed and full screen, at each scale |
| D-3 | **Built 2026-12-12** ("D-3 as built", below; changed that day: the game fetches in play, not the account run). The badges (D4): the account run's fetch and the cache, the 15-second limits and the page's hold, then the card's read | A sign-in on a `psx-us` install leaves 192 files; a card shows its badge; a missing file shows the star; a server that does not answer (`test_ra`'s pretend server, held) frees the page in 20 seconds with the line above |
| D-4 | **Built 2026-12-12** ("D-4 as built", below; branch `feat/notice-setting`). The setting (off, the corner) on the launcher's page, the ledger entry, our own lines in STE | `config_tests` passes; the entry is in `DIVERGENCE.md` |
| D-5 | **Built 2026-12-12** ("D-5 as built", below; DIV-0257; six real unlocks' cards in the owner's play, the sound made at the first). Sound: the owner's call (D2 item 6): a drum of the PlayStation's own bank, played high | As the owner decides |

### D-1 as built (2026-12-12, branch `feat/notice-queue`)

The queue shows nothing yet: each change is a line in `bof3x.log`. No
ledger entry until something is drawn (D-4).

| Part | Where |
|---|---|
| The queue: no system calls, the caller gives the time in real milliseconds | `src/common/notice_queue.h`, `.cpp` |
| The game's side: the loop's clock (`os::TickMs64`), the log lines, the test list | `src/game/notice/notice.h`, `.cpp`; `Notice_Start` and `Notice_Frame` beside the achievements calls in our `Game_WinMain` |
| RetroAchievements' notices go to the queue and, as before, to the log | `RetroQueue` in `src/game/achievements/achievements.cpp` |
| Tests on times of their own | `TestNoticeQueue` in `tools/os_host/os_tests.cpp` |

**Two lanes.** Messages (card, big card, line) are shown one at a time, in
the order posted, with 250 ms of nothing between two. Marks (progress,
challenge) are shown at once, beside the messages, and stay until the
poster hides them: one progress mark (a new one takes its place), one
challenge mark for each id.

**First values, for the owner to tune from captures in D-2** (the constants
at the top of `NoticeQueue`):

| What | Value |
|---|---|
| A card (an unlock) | 5 s |
| The big card (the set completed) | 8 s |
| A line | 4 s |
| The gap between two messages | 0.25 s |
| A run of cards (D2 item 4) | Up to 3 cards of one source can wait as cards. One more makes all that wait into one "joined" message (their count and the sum of their points, 5 s), in the first one's place; later cards go into it until it is shown. The card that is shown stays as it is |
| The lane's room | 32 messages waiting. One more drops the oldest waiting line (a `drop` line in the log); a card is dropped only when no line waits |

**How D1's kinds go in.** Unlock: a card. Set completed: the big card.
Progress and challenge: the marks. Every other kind: a line. The library's
words are shown as they are; where it gives none the line is ours, in STE
(`RetroQueue`; D-4 reads them again). The picture's name is the last part
of the library's `image_url` (D4 item 6). A notice whose words name the
account (signed in, the sign-in failed) is marked `named`, and the log
gives its kind alone.

**The test switch.** `BOF3X_NOTICE_TEST=1` feeds 24 made-up notices from
the loop's first frame: one of each D1 kind, then six cards at one moment,
then the lines and the big card. It needs no server and no achievements
setting; any other value is a Fatal.

**Proof (2026-12-12).** `os_tests`: 829 checks, 0 failed (x86_64, this
machine). The 32-bit build, `attract_run.py --minutes 2 --no-front` with
the switch set, root `C:\Users\kerok\bof3x-runs\notice-queue`: every kind in
`L32\bof3x.log` in order with its times (line 0.000 to 4.000, card 8.547
to 13.547, the six cards joined at 20.016 as "6, 21 points", the big card
50.922 to 58.922, "the test list is done"). The 64-bit build gave the same
lines to 20.016 s, where the run ended: `attract_watch.py` stopped with an
error on that launcher copy, not read further.

**Not done, and open for D-2.** A card's time runs while a movie plays and
while the game is paused (D2 item 7 is not decided). `Notice_Frame` runs in
the loop alone; whether the loop turns during a movie in play is not read.
The words of a joined message are the
draw step's to make from the count and the points. No setting turns the
queue off (D-4). RetroAchievements' notices through the queue are not seen
live: the library's calls are as before and the mapping is by reading.

### D-2 as built (2026-12-12, branch `feat/notice-queue`; DIV-0256)

**The layer (D2 item 1).** Each notice is made into one opaque picture in
memory (a panel, text, the badge's place) and the renderer draws it as one
quad after the scale step and any look, in the window's pixels. It uses
the present's own shaders: the present pass already samples a texture
into a viewport, so the quad's place is the viewport, and it is mixed with
what is under it by one number for the whole picture (Direct3D 11's blend
factor, SDL GPU's blend constants). So no shader was added, on either
backend, and none waits for macOS. The cost: no see-through edge and no
round corner, only a whole card that fades.

| Part | Where |
|---|---|
| The overlay: up to 3 pictures a present, each with a place and an alpha | `OverlayItem`, `SetOverlay` in `src/render/render_common.h` |
| Direct3D 11: a texture for each slot, a blend state by blend factor | `DrawOverlay` in `render_d3d11.cpp`, in `Show`, before the present |
| SDL GPU: the same, a pipeline of the present's shaders with constant blend | `OverlayLoad`, `OverlayDraw` in `render_sdlgpu.cpp` |
| Text and shapes into a picture: Droid Sans by stb_truetype | `src/render/text_face.cpp`, the library `bof3x_overlay_text` (`cmake/overlay_text.cmake`; THIRD_PARTY section 6) |
| The pictures: card, big card, joined, line, the two marks | `src/game/notice/notice_draw.cpp` |

**The look, first values for the owner to tune** (the constants at the top
of `notice_draw.cpp`). Sizes are points, 1/720 of the height of the game's
picture on the window, and never under half size. A card: a 64-point badge
(a gold star on a tile until D-3), the title at 22 points, up to two lines
of text at 15, a foot line with the source and the points. The big card
has a 26-point title and a gold edge. A line: the source, small, over the
words at 16 points. Messages are bottom-left and the big card top-middle;
the marks are bottom-right, challenges over progress (D0's corners). A
message fades in over 0.2 s and out over 0.3 s at 95 %; marks are at 90 %.
A text that does not fit ends in three points.

**A second test switch.** `BOF3X_NOTICE_SHOTS=<folder>` saves a frame 0.7 s
after each notice comes on. With `BOF3X_SHOT_PICTURE` the frame is what the
window shows, the notice in it; without, it is the game's target.

**Proof (2026-12-12, Windows, the 64-bit build, the test list).**

| Run | Seen in the saved frames |
|---|---|
| Direct3D 11, scale 2, clean | line, card, the marks (the run ended at 20 s) |
| SDL GPU (Direct3D 12 driver), scale 3, clean | all 13 frames: every kind, "the test list is done" |
| Direct3D 11, scale 4, SatPixie | card and mark, sharp over the look |
| SDL GPU (Vulkan driver), scale 2, SatPixie | card and mark |
| Direct3D 11, scale 2, no `BOF3X_SHOT_PICTURE` | the target: no card in it (D3) |

The 32-bit build builds; `os_census`, `frame_census --check` and
`os_tests` pass; `text_face.cpp` and the queue compile under g++ 15 and
clang 21 in the WSL.

**Not done.** Full screen and a fit that is not a whole multiple; Linux
and Android (built by CI alone so far); the 32-bit build on screen; a
state hash with cards on and off (nothing here writes the game's memory);
a real RetroAchievements notice. Nothing is drawn during a movie
(`PresentMovie` has no overlay; D2 item 7). A window under 360 lines high
keeps half-size letters, and a long card can then be wider than the
picture.

### D-3 as built (2026-12-12, branch `feat/notice-queue`)

**The owner's call, 2026-12-12.** The list of a set's badges comes only
with the set's load, and a load starts an RA session (read in
`rc_client_load.c` at the library's pin: `rc_client_begin_start_session`
runs in each load, with no switch). In the account run that would show the
player as playing each time the launcher's page opens. The owner's answer:
make the cache's folder at the sign-in, and let the game fill it during
play. So the session that the fetch needs is the real one.

- **The folder:** `<BOF3X_RA_DIR>/retroachievements/badges/`. The account
  run's sign-in makes it, empty. The sign-out deletes it and every file in
  it (`Badges_Delete`), with the token.
- **The fetch** (`src/game/achievements/badges.cpp`). At
  `RL_RA_NOTICE_GAME_READY` the game reads the set with `rl_ra_list` and
  asks for each badge in both forms (`common/badge_names.h` makes the other
  form's address). A file in the folder is not asked for. The rest are
  fetched one at a time: `Badges_Frame`, once a pass of the loop, takes an
  answer if one came and starts the next request. The loop never waits.
  The request is the library's own (`rl__ra_http_builtin`: WinHTTP, or
  libcurl on Linux), on the library's thread. That name is not in the
  library's public header; `badges.cpp` declares it, so a rename at a later
  pin fails the link. Android's build has no RetroAchievements part, and
  fetches nothing.
- **What is kept:** an answer with status 200, the PNG signature and at
  most 1 MB, written as `<name>.part` and renamed when whole. Three
  failures in a row end the fetch for the session, with one log line; the
  next start tries again.
- **A server's address and a path.** Only the address's last part names
  the file, and only when the address is `https` and the part is 5 to 64
  of letters, digits, `_`, `-` and `.`, does not start with a point and
  ends in `.png` (`BadgeFileOf`; `os_tests` has its cases).
- **A notice's own badge first.** A notice that is posted asks for its
  picture before the ones that wait. When a file arrives
  (`Notice_PicturesChanged`), a notice on show is drawn again with it.
- **The read** (`src/game/notice/picture_file.cpp`, `notice_draw.cpp`):
  SDL's `SDL_LoadPNG` (SDL 3.4; nothing new is vendored), mixed over the
  tile's colour where the file is not opaque, kept in memory by path (256
  at most). The card, the progress mark and each challenge mark draw their
  picture; a file not there is the star. The joined message keeps the
  star.
- **The limits.** `AccountWait` is 15 seconds for the kept token's check
  and for the sign-in's answer (was 30 and 60). The account run ends by
  itself, so the launcher's page needs no stop of its own.
- **`BOF3X_NOTICE_TEST_PICTURES=<folder>`** gives the test list's notices
  a folder to read their pictures from (`00101.png` and the rest of
  `kTest`'s names), to see a badge with no server.

**Seen (Windows, 64-bit, 2026-12-12).**

| Check | Result |
|---|---|
| The test list with ten made-up PNG files, SDL GPU, scale 3 | The card, the completed card, the progress mark and one challenge mark show their pictures; the challenge with no file shows the star; a see-through corner is mixed over the tile |
| A host program with `badges.cpp` and the library, against RA's media address | One badge's two forms fetched (64 x 64 PNG, 3.6 KB and 3.1 KB); an `http` address and an address with `%2F` refused; a name RA does not have: status 404, logged |
| The same again | Nothing asked for: the cache holds both |
| A host name that does not resolve, five badges | Three failures, then "no more this session" |
| `BOF3X_RA_ACCOUNT=signout` on that home | `signed-out`, the `retroachievements` folder gone |
| `os_tests` | 847 checks, 0 failed (18 new, `TestBadgeNames`) |

**Not seen:** the whole path in the game with a real account (the set's
list, 192 files, a real unlock's badge on its card): it needs the owner's
sign-in and a session on the owner's account. Linux (libcurl's path) and
the 32-bit build on screen. The time one `SDL_LoadPNG` takes on the
present's thread was not measured (a 4 KB file, once for each picture).

### D-5 as built (2026-12-12, branch `feat/notice-sound`; DIV-0257)

**The owner's calls, 2026-12-12.** D2 item 6 said "not a game sound". The
owner changed that: a drum of the game's own music, played high with
reverb, so that the sound is of a piece with the game and close in spirit
to a console's unlock sound. The repository holds the recipe; the sample
stays in the player's bank (CLAUDE.md rule 1).

- **Why this works with no game data in the tree.** The PlayStation's music
  is a list of note events and a bank of short recorded samples, one for
  each instrument. `src/audio/spu.cpp` (our model of the sound chip) plays a
  sample at any rate. So the game reads one sample from the player's own
  bank and plays it once.
- **Chosen by ear.** A host tool rendered two drums at seven pitches and
  four reverbs each: the snare that opens song 000 (bank `BGM000`, the drum
  kit's note 40) and the drum that opens song 017 (bank `BGM013`, program
  7, note 42). The owner chose the second, with the game's own reverb, and
  then asked for it higher three times: the choice is the highest pitch the
  chip has. The renders are in `D:\bof3x-runs\ding1212` (game data: not in
  the repository).
- **The recipe** (`kHit` in `src/game/notice/notice_sound.cpp`): bank
  `BGM013`; the tone of program 7 whose range holds note 42; PITCH `0x3FFF`
  (four times the sample's own rate; the song plays it at `0x0574`, about a
  third); the tone's own envelope; both sides at `0x2800`; the Room reverb
  at the music's depth; key off after half a second. The tone is found by
  program and note, as the song finds it, not by the sample's number.
- **Always the PlayStation's bank** (the owner's call): `<BOF3X_CACHE>\base\bgm\bank\BGM013.DAT`,
  whatever music plays. RetroAchievements needs the US disc, so a player
  who sees a card has that bank. No cache, a cache with a PSP base (its
  `base\bgm` is the PSP's), or no such file: no sound, and one log line
  says why. A notice of our own on a PC-only install is silent too.
- **Which notices sound** (the owner agreed): an unlock's card and the
  set's larger card. A run of cards joined into one message sounds once. A
  line and a mark are silent. The set's card has the same sound for now.
- **The parts.** `src/audio/bank_hit.h` (`psx::RenderBankHit`, portable):
  the tone looked up, the sample put in the model's memory, one voice keyed
  on, rendered until the voice is off and 50 ms are quiet.
  `notice_sound.cpp`: the bank read and the samples made at the first card
  (29,762 samples, 0.67 s, with the owner's cache), then kept.
  `SoundSdl_PlayOnce` (`src/audio/sound_sdl.cpp`): one sound of ours added
  to the mix beside the game's buffers; a second call while it plays starts
  it again. `notice.cpp`: the queue's listener calls it at a card's `Show`.
- **The level is fixed.** No volume setting of the game's or of ours for
  effects was found to follow, so the sound has the level of the renders
  the owner chose from. The mono setting needs nothing: the hit is in the
  centre (the reverb's echo differs a little between the sides).
- **The setting.** Step D-4's "off" will turn the cards and the sound off
  together: the sound plays only when a card comes on.

**Seen (Windows, 2026-12-12).**

| Check | Result |
|---|---|
| `seq_tests` "one note of a bank" (a made-up bank) | The render, its cut end, the same samples twice, and four refusals: 70 checks, 0 failures |
| The 64-bit game's self-test (`BOF3X_SELFTEST_ONLY=1`) | The mixer adds a once-only sound across two passes and drops it: 0 mismatches, exit code 0 |
| The 64-bit game, `BOF3X_NOTICE_TEST=1`, the owner's cache | The log: the sound is made (bank `BGM013`, program 7, note 42, pitch `3FFF`, 29,762 samples) and played at the first card |
| The 32-bit build | Compiles and links |
| The owner heard the test list's card in the 64-bit game | "I liked it" |
| The owner's play, the 32-bit build in `game\`, a real account (103 min, the log) | 194 badges fetched, 0 failed. 6 unlocks, each a card with its badge's name on the log line; the sound made at the first card (the same 29,762 samples) and no "not played" line. 76 progress marks. The owner: "it triggered plenty of achievements" |

**The owner, after that play (2026-12-12):** the sound "was there but not
obtrusive", so its fixed level stays; "the badges all loaded with their
expected cards". **Not done:** Linux and Android (not built). **Known:**
during a movie no card is drawn, but the sound plays.

**From the same log: one progress mark came on again with no change (closed
2026-12-12).** Achievement 107183's mark came on 46 times in 103 minutes
while its count went only from 1 to 4 of 18 (24 times at "4/18"); the owner
saw it at each area load. The two other measured achievements (107249,
106959) showed a new count each time.

- **Cause.** rcheevos sends the progress event when an achievement's measured
  value is not the value of the frame before
  (`rc_client_do_frame.c`, "if the measured value changed"), and it does not
  send one for a fall to 0 (0 is not more than the tracker's 0). So a count
  that goes to 0 and comes back, as this one does at an area load, gives the
  same words again each time. The rule is RetroAchievements'; we do not
  change when it is read.
- **Fix, in the queue.** `NoticeQueue::MarkShow` keeps the last words shown
  for each source and id. A Progress mark with those same words is not shown:
  the event `MarkSame`, the log's `mark same`. New words are shown, also a
  count from before (an older save loaded). Challenge marks are not changed.
- **Seen.** `os_tests` at both widths (869 and 855 checks, 0 failed), with a
  block for this in `TestNoticeQueue`; both Windows games build. Not yet seen
  in play.

### D-4 as built (2026-12-12, branch `feat/notice-setting`; DIV-0256, DIV-0257)

**One setting, five words.** `notices=` in `bof3x.ini`, `BOF3X_NOTICES` to
the game: `bottom-left` (the default), `bottom-right`, `top-left`,
`top-right`, `off`. The words are in one place for the launcher and the game
(`kNoticePlaceWords`, `src/common/notice_place.h`).

| Word | What the game does |
|---|---|
| A corner | The messages (a card, a line, a joined run) are in that corner. The marks are on the other side of the same edge, the progress mark nearest the edge. The set's larger card is top-middle always |
| `off` | Nothing is drawn, queued or sounded (`Notice_Off`): the posting calls do nothing, RetroAchievements' notices go to the log alone and no badge is fetched. Unlocks are still made. `BOF3X_NOTICE_TEST` is not read |
| Any other word | The game stops with a message. The launcher says it on stderr and reads `bottom-left` |

**The parts.**

| Part | Where |
|---|---|
| The words and their order | `src/common/notice_place.h` |
| The game: the read, off, the place | `Notice_Start`, `Notice_Off`, `Notice_Place` in `src/game/notice/notice.cpp`; `Notice_Start` now runs before `Achievements_Start`, so a poster never posts before the setting is read |
| The corners | `Overlay` in `src/game/notice/notice_draw.cpp` |
| RetroAchievements with notices off | `RetroNotice` in `src/game/achievements/achievements.cpp` |
| The launcher: the key, the ini's comment, the hand-over (only when not the default; an environment's value wins) | `ConfigLoad`, `ConfigSave`, `ConfigApplyEnvironment`, `IniVariable` in `src/launcher/config.cpp` |
| The page: "Show notices:" and a list, grey unless RetroAchievements is the choice. First built under RetroAchievements on the Achievements page; moved the same day (the owner's call) to the screen that the page's button shows, in a "Notices" box under the account. The button is now "Configure...", not "Account..." | `RetroAccountPage` in `src/launcher/ui/page_achievements.cpp` |
| The ledger | DIV-0256 and DIV-0257: `Switch: ini:notices=off`, `Player: yes`. `Default: off` as before, so no preset sets the key |

**The page's words (STE).** The label "Show notices:"; the list "Bottom
left", "Bottom right", "Top left", "Top right", "Off"; the grey reason "Only
RetroAchievements shows notices."

**Seen (Windows, 2026-12-12).**

| Check | Result |
|---|---|
| `config_tests`, a new block `TestNotices` | Each word read and written, five bad words read as the default, the hand-over for each word, an environment's value kept: 5,685 checks, 0 failures |
| The 64-bit game, the test list, `BOF3X_NOTICES=top-right`, window captures | The card top-right, the challenge mark top-left |
| The same, `bottom-right` | The card bottom-right, the mark bottom-left |
| The same, `off` | One log line ("no notice is shown and no sound is played"), no other notice line, no frame saved; the game ran |
| Both Windows games and the launcher's tests | Build |

**Not done:** the launcher's page looked at on screen (the row is by
reading the layout's numbers); `top-left`, and a line or the progress mark
in a top corner, in a capture; Linux and Android (not built); the setting
in the owner's play.

## 6. Order, and what `beta.3` needs

1. **Now:** the owner's calls A4; the hub claim.
2. **Build A3** (the scan, the story events, the "earlier" reports),
   `list.json` and its check. Settle the draft's open readings as each row
   is reached.
3. **A5's checks, then the upload.** `beta.3` after A6.
4. **In parallel, reading only:** C1 items 2, 7, 8(c), 13, 14 and D2
   item 1. None changes the game.
5. **After `beta.3`:** stage B (it changes the save format and needs a
   ledger entry, so it is not rushed into the tag), then D, then C2.

Not in this round: the PSP-only tiers (the draft's second list), RA's
hardcore, a PC-only RA set, segment boards.

## 7. Both services at once (2026-12-22)

**The owner's calls, 2026-12-22.** The launcher's three radio buttons become
boxes: RetroAchievements and Recomp Achievements, one or both, and "No
achievements" above them, which greys the two. Two pop-ups for one moment are
wanted: they are two sets, not one shared one. Ranked stays as it is, for it
breaks nothing of RetroAchievements'. If RetroAchievements opens a hardcore
mode to ports, its restrictions and Ranked's should become one rule, if they
can. Android waits (its build has no RetroAchievements part).

**What started it.** PrimeRecomp (`gminustwo/primerecomp`, read at
`6e4b0094`) sends its own local achievements to RetroAchievements: its game
finds a milestone, and a table gives the id of the set's achievement. It has no
Recomp Achievements. That road was not taken: here RetroAchievements' own
rules decide, over the memory view (section 4), and the two lists differ (92
rows and 100).

**How it works.** The library is made for it: `rl_ach_init` starts once, with
the console and the memory reader that RetroAchievements needs, and one
`rl_ach_frame` a pass runs both services. `BOF3X_ACHIEVEMENTS=both` turns on
the two parts, which share nothing else. The one difference for RecompLauncher
is the library's first line, which then says `"console":"psx","memory":true`
in place of no console and no memory. In the launcher, `achievements=both`
goes as the one service that can be used when the other cannot (no US disc's
hash, or no RecompLauncher), with a stderr line. An older launcher reads the
word as `none`.

**Seen (Windows, 2026-12-22).**

| Check | Result |
|---|---|
| `config_tests` | The word read and written, the hand-over in the four cases (both, each alone, none), Ranked with `both`: 6,004 checks, 0 failures |
| The library alone, a pretend RetroAchievements server and a pretend RecompLauncher | One frame call sent the unlock to the first and the event to the second; neither got anything of the other's |
| The 64-bit game, started by the launcher with `achievements=both`, RetroAchievements signed out, a pretend RecompLauncher, `balioAndSunder_2` | Both parts on; the load's nine earlier events, `gene_0` and `fight_won_16` reached the pretend RecompLauncher. An earlier run failed at frame 17,959: the owner was at the computer and it stuck in a menu |
| The launcher's page, `--check` | Pictures with both, none, and no RecompLauncher; eight cases saved as asked, and a box under "No achievements" cannot be set |
| Both Windows builds | Build |

**Not done:** a signed-in RetroAchievements session with both on; the real
RecompLauncher with the first line that says `memory`; the two pop-ups on
screen at once, and whether they cover each other; Linux and macOS.
