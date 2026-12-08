# RetroAchievements: can the PC port run the PlayStation set?

**Status:** DRAFT (2026-12-02; measured against RA game 11269's set as RALibretro cached it that day, and `main` `c06ca0a5`'s `symbols.toml`. Nothing built, nothing run in the port. 2026-12-07: RA's policy for recomps and decomps and the owner's calls on it, section 7; it answers section 4's step 1. 2026-12-08: the class-C pairing and a correction: RA's set reads the US disc's addresses, ours were the JP disc's; section 8. `tools/ra_coverage.py` is US-keyed since; section 2's counts are the 2026-12-02 run and wait for a re-run.)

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
python -I tools/ra_coverage.py game/ralibretro/RACache/Data 11269
```

**2026-12-08: the counts below are the 2026-12-02 run, keyed to the JP
disc's addresses; section 8 found the set is keyed to the US disc's. The
class-A count is a range test and should stand within a few addresses at the
block's two ends; every other row wants the re-run.**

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

**Read again at `89f4c47b` (2026-12-07's commit, read 2026-12-08), the
commit the build pins.** Two paragraphs were added to section 2, and nothing
else changed in the terms read above:

- "A Game may also talk to RecompLauncher over the channel with its own
  code, written from the documentation, under any license the Game likes."
  So a client of our own would now sit outside the licence; the earlier
  "gains nothing" stands only in that theirs is the less work.
- Games under the GPL or another OSI-approved licence may use the library
  under their own licence instead. Ours is PolyForm Noncommercial, which is
  not OSI-approved, so this does not apply: section 2's terms do.

The same commit range added RetroAchievements (casual) to the library
(`rl_retroachievements.h`, built only with `RL_ACH_RETROACHIEVEMENTS=ON`),
a Test Mode (`RL_ACH_TEST=<list.json>`: events logged and checked against a
list, with no launcher), `rl_ach_event_earlier` for what a loaded save
already holds, and unlocks kept across a dropped connection. The launcher
still makes no `rl_ach_*` call: it reads `RL_SESSION` to grey its choice,
which is its own environment, not the library.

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

## 8. The pairing (2026-12-08)

The class-C addresses of section 2, paired to the PC field by field, and the
class-D variables whose PC side could be found without the set. Read in the
US disc's `SLUS_004.22` and its `BATTLE.EMI`, `GAME.EMI` and `COMMU02.EMI`
(from `CDImage/`, extracted to a scratch folder and not kept), and
`BOF3.exe`, with capstone 5.0.7 (`~/bof3x-runs/venv` on the Pi). The RA cache
was not on the machine, so the class-D addresses RA reads and its read sizes
were not seen. All addresses are KSEG0 (physical is minus `0x80000000`).

### 8a. RA's set reads the US disc; our PSX names are the JP disc's

The sibling's `symbols.toml`, and so `tools/ra_coverage.py` before this
section, name the **JP** disc's addresses (`SLPS-00990`). RA's set is written
against the **US** disc (`SLUS-00422`). From somewhere after `0x80143F06` the
US work area sits 4 bytes higher:

| What | JP (the sibling's) | US | Evidence |
|---|---|---|---|
| Save block | `0x801448D4` | **`0x801448D8`** | US `SLUS_004.22` `0x8014EAF8..0x8014EB14`: a byte-clear loop of `0x10B0` from `0x801448D8` (read twice: the pairing's run, and again for this note) |
| Party actor records | `0x80145E8C` | `0x80145E90` | US battle set-up (`BATTLE.EMI` section 3, `0x801D12A0`) stores `0x80145E90` into the party pointer at the step where the PC's `0x42E4E9` stores `0x802D40` into `0x939EC4` (the PC store read again for this note) |
| Battle globals | `0x801462DC + k` | `0x801462E0 + k` | 8c |
| Scenario state | `0x8014686C` | `0x80146870` | 4 byte loads in the US exe |
| Window records | `0x8014832C` | `0x80148330` | 8f |
| Enemy records | `0x801EB5A0` | `0x801EB630` | 8b |
| `Game_Mode`, `Game_AreaNumber`, `0x80143F02` | `0x80143B90`, `0x80143F00`, `0x80143F02` | the same | 8d, 8e |

**Why RA's is the US layout:** section 2's enemy reads fall at `+0x8C` and
`+0xA4` from `0x801EB620` modulo `0x118`. On the US layout those are exactly
the enemy kind byte (`+0x7C`) and HP (`+0x94`) of the US records at
`0x801EB630 + 0x118 n`; on the JP layout they mean nothing. The code notes in
the cache will confirm it at the save block's first byte.

This also explains section 2's "not one constant offset" in the battle phase
bytes: the rows were JP-keyed, and the battle globals are one offset on the
US side (8c). **Not measured:** where the shift starts between `0x80143F06`
and `0x801448D8`. `Field_StepCount` (JP `0x80143F22`) and `Field_ScriptFlags`
(JP `0x80146254`) are classed "C doubtful" until it is; the JP pair
`Encounter_Slots` (`0x801463D8`) is dropped, since US `0x801463D8` is the
battle word at PC `0x904B98`.

### 8b. Enemy records (MEASURED)

US record n is `0x801EB630 + 0x118 n`; PC record n (`BattleEnemy`,
`src/game/records.h`) is `0x93B960 + 0x128 n`. From `+0x7C` on, a field is
`0x10` later on the PC (the PC's longer name); `+1..+3`, the state bytes, are
at the same offsets.

| RA reads | US | PC | Size | Field |
|---|---|---|---|---|
| enemy id | `0x801EB6AC + 0x118 n` | `0x93B9EC + 0x128 n` | u8 | `enemy_kind`: both sides pass it to the "kind defeated" bit set (US `0x801E55FC`; PC `0x437518` to `0x494ED0`, the bits at save block `+0x688`) |
| enemy HP | `0x801EB6C4 + 0x118 n` | `0x93BA04 + 0x128 n` | u16 | `hp` (records.h `+0xA4`) |

Evidence: the US enemy-defeated routine (`BATTLE.EMI` section 3,
`0x801E54EC`) and the PC's `0x437470`, read side by side term for term
(kind `+0x7C`/`+0x8C`, status `+0x82`/`+0x92`, zenny `+0x84`/`+0x94`, EXP
`+0x86`/`+0x96`, max HP `+0xA0`/`+0xB0`); the US HP update at `0x801E496C`.
That the two discs number enemy kinds alike is inferred (the same data's
lineage), not compared.

### 8c. Battle globals (MEASURED)

**US `0x801462E0 + k` is PC `0x904AA0 + k`**, at least for k from 0 to
`0xFF`. The US battle set-up (`0x801D129C..0x801D1360`) and the PC's
`0x42E4A0` reset the same 21 variables in the same order, each at this one
offset; the enemy-defeated routines agree on the EXP and zenny totals, the
enemies-left count, the won byte's bit 1 and the round flags' bit
`0x4000`. Access widths agree. Among them: `0x801462E8` the round flags
(`0x904AA8`), `0x801462EA` `EventBattle_Id`, `0x801462F3`
`Battle_EnemiesLeft`, `0x80146328` the won byte (`0x904AE8`), `0x8014632C`
and `0x80146330` the EXP and zenny totals, `0x80146334` and `0x80146354` the
drop lists. One difference: the US set-up also clears `0x801462EF`
(`BattleE4_Picking`); the PC's does not at that step.

### 8d. Area bytes (MEASURED)

| US | PC | Size | What |
|---|---|---|---|
| `0x80143F00` | `0x904EFC` | u16 | `Game_AreaNumber` (as before) |
| `0x80143F02` | `0x905BA2` | u8 | `Field_InputFlags`: on both, the area descriptor's byte `+0x32` (US `Area_Enter`, `GAME.EMI` `0x8019FBD0..0x8019FBF8`; PC [`mode-flow.md`](mode-flow.md) 204) |
| `0x80143F03` | `0x8034F1` | u8 | **the zone id** (`Cond_ByteFD`), not a flag byte: US `0x8019FC30..0x8019FC3C` stores the zone lookup's result here, as the PC's step 7 does |
| `0x80143F04` | `0x802290` | u16 | the previous area |
| `0x80143F06` | `0x905E68` | u8 | the previous zone |
| `0x80143BB0` | `0x66C7D8` | u8 | `Field_Request` |

### 8e. `Game_Mode` (MEASURED)

US `0x80143B90` (u16) is PC `0x66C7E8` (u16), and the sub-step
`0x80143B92` is `0x66C7EA`. The US dispatcher (`GAME.EMI` `0x80196F78`)
clears both and jumps on the mode; the US code writes modes 1, 2, 5, 7, 8, 9
and 10, the PC's set. The one difference is the title: the PlayStation's
options screen is a mode 2 there that the PC's title does not have
([`new-game-round.md`](new-game-round.md)); in play the two agree.

### 8f. The window records (MEASURED)

US `0x80148330 + k` is PC `0x803160 + k`: 22 records `0x24` apart, walked by
the same loop (US `0x80158D04..0x80158D88`; PC `WindowRecords`, records.h
`WindowRecord`). Section 2's "message window rect" (`0x80148330..33`) is
record 0's in-use, handler, kind and state bytes on the US disc; the
rectangle is `0x80148334` / `0x80148336` (PC `0x803164` / `0x803166`).

### 8g. The CD loader (no PC home)

US `0x80146490` is a u16 CD watchdog count (cleared at a load, counted to
301), and `0x80146494` the loader's state (3 when done; US `File_LoadDone`
`0x80162D00`). The PC loads at once (`File_LoadDone` `0x454810` returns 1),
so the view answers constants: `0x80146490` reads 0 and `0x80146494` reads 3.
Whether that meets the achievement's condition is to read in the cache.

### 8h. The party actor records (base MEASURED, fields by rule)

US record k is `0x80145E90 + 0x140 k`, PC record k (`PartyMember`) is
`0x802D40 + 0x14C k`, k 0 to 2. The US record holds the character record at
`+0x74`, the PC at `+0x80` (4 bytes wider from its `+5`, as in the save):

| US offset | PC offset | What |
|---|---|---|
| `+1..+3` | the same | state bytes |
| `+0x74..+0x78` | `+0xC` | the name's first 5 bytes |
| `+0x79..+0x113` | `+0x10` | the character record's `+5..+0x9F` |
| `+0x114..+0x117` | none | the record's `+0xA0..+0xA3`; no room on the PC (class X) |
| `+0x118..+0x13F` | `+0xC` | the battle tail |

So slot 0's HP is US `0x80145F18` = PC `0x802DD8` (records.h `+0x98`; the
kinship probe measured this pair on the JP side), max HP `0x80145F20` =
`0x802DE0`, status `0x80145F10` = `0x802DD0` (`0x4000` knocked out on both),
character id `0x80145F09` = `0x802DC9`. The base and the shift are measured;
the fields are by the rule, not each traced.

### 8i. Class D: what has a PC side

| Variable | PC | US | Confidence |
|---|---|---|---|
| The faerie village's casino (`COMMU02`; section 2's `0x801DB07C..C4`) | stake `0x675F88`, cursor `0x675F8C`, slide count `0x675F95`, step `0x939A3F`, state `0x939A40` | `0x801DB07C`, `0x801DB0B4`, `0x801DB0C4`, `0x801F294E`, `0x801F294D` | MEASURED: US `0x801D0DE0` against PC `0x459FC0`, term for term |
| The rest of the casino's run | `0x675F98 + k` (cards, guesses, picks), `0x675F8D..8F` | `0x801DB080 + k` (k below `0x30`), `0x801DB0B8`, `BC`, `C0` | INFERRED from the shapes of the references; not one offset across the block. The Western discs' second table set (`COMMU02B`) is the same size and loads at the same address; not read |
| Woodcutting count | `0x90384B`, the low 7 bits | not found | - |
| Fishing state | the leader's state bytes `0x802D41..43` | `0x80145E91..93` (8h) | INFERRED; RA's byte may be another |
| The battle window's shown enemy HP | window record `+0x14` of the enemy's window (r 5 to 12) | `0x80148330 + 0x24 r + 0x14` (8f) | INFERRED: the record is measured, the field's US use not read |
| Dialogue active | the box's state block `0x7DEE40`; window record 0's in-use `0x803160` | `0x801490A0`; `0x80148330` | INFERRED |
| Gift shop item | the entry at `0x9039F5`, `+2` and `+3` | not paired | - |
| Item-menu cursor | not found | - | - |

An overlay's addresses (the casino's) mean that overlay only while it is
loaded: the view must answer them from the PC's variables only while the PC
runs the same game, and the RA condition will say what it checks first.

### 8j. The tool, and what is left

`tools/ra_coverage.py` now holds these pairs, keyed to the US disc: the
classes are A block, B paired (measured), B rule (by a record's rule), B
synth (a constant), C pairable, C doubtful, D unknown and X. Its third
argument, `symbols.toml`, is no longer read (its PSX names are the JP
disc's). It was checked on a made-up set only.

Left, in order:

1. **Re-run the tool on the cache** (the owner's to copy to the Pi) and
   replace section 2's counts.
2. **Find where the 4-byte shift starts** between `0x80143F06` and
   `0x801448D8`: it settles the two "C doubtful" rows and any other read in
   that band.
3. **Pair the class-D addresses the cache names** against 8i.
4. **Watch the 16 save-block-only achievements** in a disc-built install
   (section 3), now at the US addresses.
