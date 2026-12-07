# RetroAchievements: can the PC port run the PlayStation set?

**Status:** DRAFT (2026-12-02; measured against RA game 11269's set as RALibretro cached it that day, and `main` `c06ca0a5`'s `symbols.toml`. Nothing built, nothing run in the port. 2026-12-07: RA's policy for recomps and decomps and the owner's calls on it, section 7; it answers section 4's step 1.)

The owner asked (2026-12-02) whether this port could take part in
[RetroAchievements](https://docs.retroachievements.org/developer-docs/) (RA)
for Breath of Fire III. RA's set for the game is written against the
PlayStation: its conditions read PS1 RAM addresses. This note measures how many
of those addresses already have a known home in `BOF3.exe`'s memory, which is
the first question; the policy questions after it are RA's to answer.
[`IDEAS.md`](IDEAS.md) I76 holds the proposal.

## 1. What RA needs from a client (from RA's docs, 2026-12-02)

- **The library** is `rcheevos`, MIT licensed ("MIT License, Copyright (c) 2018
  RetroAchievements.org", its `LICENSE`). Not copyleft, so it does not touch the
  commercial path ([`LICENSING.md`](LICENSING.md) §4). The client supplies the
  HTTP calls, the pop-ups, one memory-read callback, and one
  `rc_client_do_frame` call per frame
  ([rc_client integration](https://github.com/RetroAchievements/rcheevos/wiki/rc_client-integration)).
- **The game is named by a hash.** For PlayStation, of `SYSTEM.CNF`'s `BOOT=`
  path and the boot executable's bytes
  ([game identification](https://docs.retroachievements.org/developer-docs/game-identification.html)).
  A disc-built install has the disc to hash; a PC-CD-only install has none.
- **Addresses are PS1 physical RAM**, `$000000` up. The port would expose a
  PS1-shaped view: each read translated to the PC address of the same variable.
- **Hardcore needs validation.** Unvalidated clients have hardcore unlocks
  turned into softcore by the server; validation is by contacting RAdmin
  (same wiki page). Hardcore forbids loading states, cheats that change play,
  slow-down and recorded-input playback - here the quicksaves, `cheat.exp`, the
  no-fail minigames (DIV-0188) and the input queues. RA's docs say nothing
  about a client that is not an emulator.
- **The web API does not give the logic.** `API_GetGameExtended` returns a
  32-hex `MemAddr` hash per achievement, not its conditions, and no endpoint
  returns code notes ([API docs](https://api-docs.retroachievements.org/)).
  The conditions come to an emulator signed in, so the owner loaded the disc
  once in RALibretro (Beetle PSX core), which cached the set, its code notes
  and its rich-presence script under `game/ralibretro/RACache/Data/` (git
  ignores `game/`). Those files are RA's work: they stay there and nothing from
  them is copied into this repo beyond counts and the addresses' kinds.

## 2. The measurement

```
python -I tools/ra_coverage.py game/ralibretro/RACache/Data 11269 symbols.toml
```

The set as cached: 1 core set, **100 achievements**, 0 leaderboards, 1,731
code notes; the conditions read **681 distinct addresses** (the right side of
an AddSource, AddAddress or Remember condition is not counted: RA ignores it
and the editor pads it with `0xH000000`); none uses an AddAddress (pointer)
chain; the rich-presence script reads 5.

How an address maps, best first (the classes are `tools/ra_coverage.py`'s):

| Class | Addresses | What it rests on |
|---|---:|---|
| A: in the save block | 606 | PSX `0x801448D4` and PC `0x9039E0` hold the same `0x10B0` bytes at the same offsets, except that a character record's fields from `+5` sit 4 bytes later on the PC ([`save-editor-spec.md`](save-editor-spec.md); its PSX to PC to PSX round trip comes back identical) |
| B: paired by name | 9 | `Game_AreaNumber` (PSX `0x80143F00`, PC `0x904EFC`, `symbols.toml`; 81 achievements read it) and the battle's drop list (PC `0x904AF4`, `src/game/battle_flow_callees.h:59-62`) |
| C: enemy records | 11 | PSX `0x801EB620` stride `0x118`; PC `EnemyBattleData` `0x93B9E0` stride `0x128`. Two fields are read: enemy id (`+0x8C`) and HP (`+0xA4`); their PC offsets are not written down |
| C: named, not paired per field | 25 | the battle party actor records (PSX `0x80145E8C..0x8014624F`, stride `0x140`), the battle's phase bytes (PSX `0x801462E0..`, PC `0x904AA0..`, `docs/battle_flow.md:24`; not one constant offset - `0x801462E0` is PC `0x904AA0` but `0x801462E4` is `0x904AA8`), the area flags (PC `Field_InputFlags`), `Game_Mode` (PC `0x66C7E8`), the message window rect, the file loader's state |
| D: nothing in either repo | 30 | two "dialogue active" bytes, a fishing byte, the woodcutting count, the gift shop's item (2), two shown enemy HPs, an item-menu cursor, and 21 bytes of the casino's number games in an area overlay (`0x801DB07C..0x801DB0C4`) |

By achievement, each counted at its worst address:

| Worst class | Achievements |
|---|---:|
| A or B: every address has a PC home today | **76** |
| C: needs pairs that are named on both sides | **17** |
| D: needs new reading | **7** |

The 7 are one fishing achievement, the casino's two number games, the
woodcutting job, the gift shop, and two boss fights that also watch an enemy's
HP as the battle window shows it. Of the 17, 13 are battle achievements that
read the enemy records, the party actor records or the battle's phase bytes;
one paired run of battle globals serves most of them. The
rich-presence script reads only save-block addresses: all 5 map.

## 3. What the numbers do and do not say

- **They say where the bytes are, not that they mean the same.** Class A rests
  on the save converter's round trip, so the layout is measured; that the
  values agree too (item ids, area numbers, flag numbers) is likely, since the
  PC port runs the same scripts and tables, but is not checked here. One
  live check would settle most of it: the 16 save-block-only achievements are
  the cheapest to watch fire.
- **"Live" is assumed for class A.** The PC keeps the block at `0x9039E0` as
  its working copy ([`save-block.md`](save-block.md)); the set watches the PSX
  block live, and the two agree on that, but no achievement has been run.
- **Some D bytes are where the port diverges.** The fishing and casino
  achievements read minigame state, and the no-fail minigames (DIV-0188) change
  those games. Under hardcore that option would be off anyway.
- **The hash, the client and the policy are untouched by this.** 93 of 100
  mapping with known work says the memory side is not the obstacle. Whether RA
  accepts a native port as a client for a PlayStation set, and how a
  PC-CD-only install is identified, are questions for RA.

## 4. If it is taken up

1. Ask RA (the owner's to send): a native port of the PC release, reading the
   PS1 set through a translated memory view, softcore first; is that
   acceptable, and on what terms for hardcore. **Answered 2026-12-07 without
   the ask (section 7):** acceptable in casual mode, no approval; hardcore is
   not open yet.
2. Pair the 25 class-C named addresses and the enemy record's two fields; that
   takes 93 of 100.
3. Build behind a launcher toggle, off by default: `rcheevos` vendored (MIT),
   the translated view, softcore only, the pop-ups as an overlay. A
   [`DIVERGENCE.md`](DIVERGENCE.md) entry for the hardcore lock-outs when they
   come.
4. The 7 D achievements last, each a small reading round.

The owner's expectation (2026-12-02): RA may allow a set made for the PC port,
not this port reading the general PlayStation set. A PC-only set would be
written against the PC's own addresses, so the translated view would not be
needed; section 2 still shows which variables a set would watch and where they
live. RA's policy (2026-12-07, section 7) went the other way: the existing set,
as it is.

## 5. Another road: Recomp Achievements (RecompLauncher)

Raised by the owner (2026-12-02). Read from
[the repo](https://github.com/elripalda/RecompAchievements) (README, `LICENSE`,
`docs/SPEC.md`, commit list) and
[recomplauncher.com/sdk](https://recomplauncher.com/sdk) that day; the SDK's
source and its examples were not read.

- **What it is.** An achievement service run by RecompLauncher/RecompStore, open
  to "any game", with source ports named outright. A list per game, hosted by
  the launcher, drives one of three sources: `memory` (rules over console RAM,
  `rcheevos` inside), `native`, or `events` (the game calls
  `rl_ach_event("name")` where a thing happens).
- **How a game joins.** A C99 library (`rl_ach_*`), which talks only to the
  launcher, over a named pipe (`RL_SESSION`, one JSON object per line). "The
  recomp never talks to accounts or servers." Started without the launcher, the
  library does nothing. So the game must be started from RecompLauncher for
  unlocks to count, and being listed asks for a portable build and a
  `recomplauncher.json`.
- **Cheating.** No hardcore mode: unlocks after cheats, save states or a copied
  save are kept and marked Casual instead of Ranked. Settings named in the
  list's `voids` force Casual. That fits this port better than RA's hardcore:
  the quicksaves, `cheat.exp` and the no-fail minigames would mark a run Casual
  and stop nothing.
- **The licence is not open source.** "Recomp Achievements License, version
  1.0", the author's own. Read in full on 2026-12-04: section 5a.
- **Its open questions.** The list's `console` field names consoles only (`psx`
  among them; no PC); how a PC-CD install is identified (`copies` takes a SHA-1
  or a disc serial); whether players need an account. Young: first commit
  2026-11-10, six commits, alpha in the README and open beta on the site.

- **The port is already listed** (found by the owner, 2026-12-02; not submitted
  by the project):
  [recomplauncher.com/game/breathoffire3pcport](https://recomplauncher.com/game/breathoffire3pcport).
  Read that day, the page links only to this repo on GitHub and says the
  launcher holds no game files and every game needs the player's own copy. It
  names no release asset, shows no setup or launch steps and no achievements,
  and does not say who submitted it or whether it is claimed. No
  `recomplauncher.json` exists in this repo, so how the launcher would install
  and start the port (the importer, the player's disc or PC CD) is not yet
  defined. Claiming it in the developer hub is the owner's step.

### The two roads side by side

| | RetroAchievements | Recomp Achievements |
|---|---|---|
| Set | PS1 set exists (100); a PC-only set is RA's call | none yet; written with the launcher's team |
| How the port reports | memory view (`rcheevos`, MIT) | `events` calls, or a memory list |
| Cheats and quicksaves | hardcore forbids them; softcore without validation | allowed, unlocks marked Casual |
| Game started from | anywhere | RecompLauncher |
| Licence | MIT | the author's own; free for a game, paid or free (section 5a) |
| Players reached | RA's whole community | RecompLauncher's users |

`events` suits a living port: an achievement is a line where the thing happens
in our own code, and it survives any later change to memory layout (the wide
image, I53) that would break address rules. A memory list for either service
could reuse section 2's map.

### 5a. The licence against `LICENSING.md` (read 2026-12-04)

Read from the repo's `LICENSE` at commit `ba51afdb16` (2026-12-02), with its
README's licence paragraph and `docs/adding-it.md`. This is the project's
reading, not legal advice (`LICENSING.md`'s own caveat applies).

What the licence says, in short:

| Section | Says |
|---|---|
| 1 | "The Software" is the library, bridges, tests, docs, **and the list format and channel** they describe. A "Game" includes a source port. A "Launcher" finds, installs, starts, manages or shows **games made by other people** |
| 2 | A Game may use, copy, change and ship it, in source or compiled form, **"for free or as part of a paid product"**, without asking. Terms: keep the licence and copyright notice with any copy of the source, and keep the notices of rcheevos and cJSON (both MIT) |
| 3 | Use "in or for a Launcher" needs written permission. Its examples include reading or showing lists, unlocks or leaderboards, and **"to offer the same achievements under another name"** |
| 4 | No rights to the names or logos, beyond saying truthfully that a game supports Recomp Achievements |
| 7 | A breach ends the permission; it comes back if fixed within 30 days, the first time |

Against the project's rules:

- **Copyleft (`LICENSING.md` §4): clear.** Nothing in it reaches our own
  code. Our code stays PolyForm Noncommercial; the library keeps its own
  licence beside it, as the fonts and SDL do.
- **The commercial path (`LICENSING.md` goal): clear for the game itself.**
  Section 2 names paid products, so the earlier reading ("silent on selling")
  was wrong. We cannot relicense the library at a handoff, but we do not need
  to: a distributor ships it under section 2 as it is, with its notice. The
  one condition is the notice, which `THIRD_PARTY.md` already does for
  everything else.
- **Rule 5, "vendor nothing": the same as SDL and Dear ImGui.** Fetch the SDK
  at a pinned commit through CMake's `FetchContent`, carry nothing in the
  repo, and give it a `THIRD_PARTY.md` section. That register says today that
  everything in it is permissive; this one is not quite, so its header needs a
  line when the SDK is added. `CONTRIBUTING.md` asks for an issue before
  vendoring; with `FetchContent` nothing is vendored, but an issue is a cheap
  record of the decision.
- **Pin the version.** The terms are "version 1.0" of a two-week-old
  project. A pinned commit keeps the terms we read; a later version may
  change them.
- **A client written here from `SPEC.md` gains nothing.** Section 1 counts
  the channel and the list format as "the Software", so our own client would
  still sit under section 2. It saves no terms and costs work. Use theirs.

The two risks, both section 3:

1. **Our own launcher.** `bof3x-launcher` starts only this game, which reads
   as part of the Game, not a "Launcher" (it handles no "games made by other
   people"). To keep that reading easy, every `rl_ach_*` call goes in
   `bof3x.exe`, and the launcher holds only the Ranked option, which uses
   none of the SDK.
   This costs nothing: the launcher only writes the Ranked setting to
   `bof3x.ini` and greys out the cheats. The game reads the setting and makes
   every SDK call. The launcher passes its own environment on to the game
   (`EnvBlock` in `src/os/win32/process.cpp` and the `environ` copy in
   `src/os/posix/process.cpp` add to it, never replace it), so the
   `RL_SESSION` that RecompLauncher gives our launcher reaches `bof3x.exe`.
2. **The same achievements in a store.** "To offer the same achievements
   under another name" would touch a store release with the same list. The
   owner's call (2026-12-04): there will be no commercial release; a handoff
   or repackaging would be a fork with pieces removed, so this is not a
   question to ask now.

Verdict: **usable now**, under these conditions: pinned commit through
`FetchContent`, a `THIRD_PARTY.md` entry with the notices, all calls in the
game and none in our launcher. No question to the author is needed for that
shape.

## 6. What the two RA sets agree on (2026-12-02)

To find a "default" list for the port's own set, the owner loaded the PSP
release in RALibretro too (RA game 3044, cached beside 11269). Its set is much
larger: 178 core and 93 bonus achievements and 4 leaderboards (fastest clock,
lowest level, fewest battles and fewest turns at the final boss). The PS1 set's
100 were matched to the PSP's by reading both lists, not by text similarity
(that scored too loosely to use). The match is a reading, not a measurement.

| PS1 achievement has, on the PSP | Count |
|---|---:|
| the same goal (thresholds may differ) | 68 |
| the same subject, another condition | 25 |
| nothing | 7 |

- **The shared core (both sets):** every story boss and the main story steps,
  the ending and the other ending; each dragon gene and all of them; the three
  formations; the fishing milestones; the faerie village's culture rank, songs,
  population, shops and both card games; counted totals of chests, other
  containers and skill notes; the rare-enemy fights and the rare sword.
- **Same subject, other condition:** the masters (PS1: each master's last skill
  taught; PSP: each master unlocked) and a handful of boss fights with
  different extra conditions.
- **PS1 only (7):** the cooking minigame on the first try, a plain win over
  one late boss, the top fishing rank, two faerie village shops' services, a
  rare escaping enemy, and one character-form challenge.
- **PSP only:** every area's "all item pick-ups" (about 25), items stolen from
  bosses (about 7), harder variants of most boss fights (no knock-outs, no
  items menu, turn limits), single chests, and the bonus runs (low level,
  items only, one hit) for each boss. Four are about the PSP's Gallery Mode,
  which the PC port does not have.

Read as a default list: the shared core (about 70) plus the masters is what
both sets' authors chose independently; the PSP's area and challenge
achievements are a second tier. Nothing here is copied into the repo: the
titles and texts are their authors' work, and the port's set will be written in
its own words.

## 7. RA's policy for recomps and decomps (2026-12-07)

RA published a policy, which the owner pasted into the session on 2026-12-07.
The owner saw it as a post in RA's Discord, in its community-news section;
there was no website post that day, so there is no link here. Cite the website
post when RA makes one. What it says:

- Recomp and decomp developers may integrate with RA's existing sets **in
  casual mode, from that day, with no approval process**.
- **Casual mode only**: no hardcore unlocks are to be submitted.
- **The existing set for the original game, as it is.**
- Network requests carry a clear, unique User-Agent in the form
  `Name/version (OS)`; RA's example is `Shipwright/9.3.1 (Windows 11)`.
- Hardcore for these clients is undecided, with no date. RA points to its
  [hardcore compliance requirements](https://docs.retroachievements.org/general/hardcore-compliance-requirements.html)
  for those who want to prepare. That page has not been read here.

Against this note:

- **Section 4's step 1 is answered.** No question to RA is needed for casual
  mode.
- **The owner's expectation of a PC-only set (section 4) did not hold.** The
  set is the original game's, so the PS1-shaped memory view is needed, and
  section 2's counts (76 / 17 / 7 of 100) are the work to do.
- **Section 1's hardcore lock-outs do not apply yet.** Quicksaves, `cheat.exp`,
  the no-fail minigames (DIV-0188) and the input queues do not stop a casual
  unlock.
- **The User-Agent** would be the port's name, its version and the OS, and
  nothing about the player.

### The owner's calls (2026-12-07)

1. **Three choices, one setting:** no achievements, RetroAchievements (with the
   player's RA login), or Recomp Achievements (RecompLauncher). RA is added
   beside Recomp Achievements; it does not replace it.
2. **The PlayStation set (RA game 11269) is the port's set.** The owner's
   reason: the project rebuilds the PlayStation game; the PSP's uplifts are
   toggles and its PSP-only functions (the Gallery Mode among them, section 6)
   are not in the port. The PSP set (RA game 3044) is not integrated.

Still open after the policy and the calls:

- **Identification without a PlayStation disc.** RA names a game by a hash of
  the disc (section 1). A PSP-only install has a disc that hashes to RA game
  3044, and a PC-CD-only install has none. How such an install loads the
  PlayStation set, or whether RA achievements are offered there at all, is not
  decided; the policy does not speak of it. Under call 2 the option can be
  greyed out by source, as the launcher's other source-dependent options are.
- **The login.** RA's client signs the player in (a user name and password
  once, a token after that). The port needs a prompt for it, a place to keep
  the token, the HTTP calls and the pop-ups; none of that is designed.
- **Values, not only places** (section 3): still unchecked. No achievement has
  been watched firing in the port.
- **The wide image (I53)** moves memory. A translated view must follow it; the
  `events` road does not have this cost.
- **Both services in one build.** Recomp Achievements' licence (section 5a) was
  read for that service alone. RA's set and the port's own list
  ([`achievements-draft.md`](achievements-draft.md)) are different lists in
  different words, and the setting runs one at a time; the licence has not
  been read again for this case.
- **The port's divergences.** A living port changes behaviour on purpose
  ([`DIVERGENCE.md`](DIVERGENCE.md)); a condition written against the original
  may fire differently here. Not surveyed.

The first step is unchanged and now ungated: pair the class-C addresses, and
watch the 16 save-block-only achievements against a disc-built install.
