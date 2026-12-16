# The launcher's Jukebox: the game's music from each source

**Status:** BUILT (2026-10-11, `launcher/music-player`, merged as PR #52) and
**in the owner's regular use**: the owner, 2026-10-12 night - "I've been using
the jukebox mode a lot, it's great"; they catalogued every song against the
soundtrack box set's official titles (section 4, `data/music-names.tsv`). The faerie-menu and PSF measurements in
section 4 are STABLE; the names themselves are the owner's catalogue.
**2026-10-12 (the PSP-only round):** the PSP source is lit - from a PSP-only
cache's `base\bgm` (DIV-0105), or beside a PlayStation disc's songs from the
`psp-music` layer, each song on its own directory's banks (DIV-0109) - and the
screen has a box for the battle chord as the PSP plays it (DIV-0113);
[`launcher-suites.md`](launcher-suites.md) 9.3 and 9.6.
**2026-10-18 (`jukebox/streams`):** the game's 11 recorded streams (the
`SND\NAME.DAT` MP3s that `Sound_LoadStream` plays: the inn's jingle, the staff
roll and the rest) are listed after the songs, from each source (section 6).
Checked headless, **not heard**; their titles are the owner's to give.

The owner asked for a music player reachable from the launcher, playing the
songs from whichever of the PSX disc, the PSP disc and the PC port the install
has, listed by disc name now and by natural names later (the owner's
cataloguing job). Songs only, no effects - until 2026-12-15, when issue 381
asked for the sound effects and the voice lines and the owner laid them out:
section 7.

## 1. What it is

`Jukebox...` on the settings dialog opens `IDD_MUSIC`
(`src/launcher/music_player.cpp`; since 2026-11-20 the drawn launcher's
Jukebox, `src/launcher/ui/page_jukebox.cpp` and `jukebox_play.cpp`, with the
same lists and words, [`launcher-portable.md`](launcher-portable.md) 13 and 14):

- **Source**: three radio buttons. A source the install lacks is greyed, with the reason
  under it (the Config screen's rule: everything listed, greyed by source).
- **Song**: a drop-down of every song by its number. Each entry shows the disc's own name for
  it (`BGM019.EMI sub 1` for the PSX, `BGM\019.DAT` for the PC), and a name when the catalogue has one.
  After the songs come the 11 recorded streams, `stream 0` .. `stream 10` (section 6); a stream the
  source lacks is drawn greyed, and Play on it says why.
- **Play / Stop / Close**. Changing the song or the source while playing switches at once.

The owner's calls of 2026-10-11:

- **Songs loop until stopped.** A song the game plays once plays once here, and the status says so.
- **The duplicates are dropped.** The list is by song number, so each song appears once. The 38
  battle, boss and demo bundles are whole copies of seven `BGM` files
  ([`seq-import.md`](seq-import.md)) and never appear.
- **The PSP's volume merge is played as the PSP has it**, when its import exists (section 3).

This is a launcher feature: it changes nothing the game does, so it has no
DIVERGENCE entry.

## 2. The sources

| Source | Where the songs are | What plays them |
|---|---|---|
| PlayStation disc | the cache's `base\bgm\NNN.DAT` and `bank\` ([`seq-format.md`](seq-format.md)): `BOF3X_CACHE`, else the Cache folder box as it stands | `psx::MusicSynth`, started as `music_seq.cpp`'s `Begin` starts a song (`Play(song, 1, 1)`, then `SetVolume(127, 127)`); the loop is in the data |
| PSP disc | not imported | greyed (section 3) |
| PC port | the game folder's `BGM\NNN.DAT` / `NNNN.DAT` | minimp3, decoded whole. Looping files loop at DIV-0081's measured points when `music_loops_table.inc` has a row for the file (same track, same size), with the same crossfade as `LoopDecode`; otherwise they rewind to the file's start, as the port does. `N` files play once |

Notes on the implementation:

- **Output is `waveOut`** (winmm): four 2,048-frame buffers at 44.1 kHz stereo, refilled by a
  thread of ours. The launcher's SDL is built without its audio subsystem, and that SDL build is
  the DLL's too, so turning SDL audio on would change the game's binary for a launcher feature.
- **A malformed song or bank** ends the launcher with a message naming the file (CLAUDE.md rule 4).
  This is the engine's `MusicFatal`, through a launcher hook.
- **The PC has file 166 and lacks 021.** The PSX lists 000..165.

## 3. The PSP: what is scaffolded

`ListPsp` greys the source with the reason. The PSP's songs (`pPMS`, a table of
SMFs) and its banks (`PPHD` / `pBVC`) need the importer and a PSP-native bank
format ([`psp-only-build.md`](psp-only-build.md) section 2.1, step 5). When
they exist, `ListPsp` lists the cache's PSP songs and `Play` gets a third
`Stream`. That stream is `psx::MusicSynth` over a bank whose tone volumes and
pans are already merged with their programs', as the PSP has them (the owner's
call, 2026-10-11). Until then, a PSP `Play` cannot be reached, and it aborts if it ever is.

## 4. Names

**The catalogue is [`data/music-names.tsv`](../data/music-names.tsv).** The build copies it beside the
launcher, and the player reads that copy. Edit the repo's file: every build refreshes the copy.

- **Format:** UTF-8, tab-separated, `#` lines are comments.
- **Columns:** `song name box_disc box_track box_title source note`.
  - The Jukebox shows `box_title` where it is set, else `name`, with the spaces at either end trimmed.
  - A row whose `source` is `same-notes` is **not listed** (section 4.3).
  - A line whose first field is not a three-digit song number, or one of the 11 stream names
    (section 6), is skipped.
  - A stream's row shows its `box_title` where set, else the stream's name: its `name` is its
    file's name (`PURE`), which the entry shows anyway; the row's key must be that name. `same-notes` does not apply to a stream.
- **Committing it is the owner's call of 2026-10-11.** The box's track titles are public, and the
  file holds only our mapping of titles to song numbers, no audio.
- **Filled in by the owner on 2026-10-12.** The titles come from the collector's box, the *Breath of
  Fire Original Soundtrack Special Box*, discs 5–7. 134 rows have a `box_title`.
- **`source`**, as the owner set it:

  | `source` | Meaning | Rows |
  |---|---|--:|
  | `ossb` | the box's own track | 57 |
  | `game` | the faerie village's music menu, US disc (section 4.1); these rows carry box titles too | 40 |
  | `kk` | the owner's name from listening, mostly sound effects | 30 |
  | `psf` | the zophar rip, unsourced (section 4.2) | 4 |
  | `same-notes` | hidden | 37 |
  | `file` | a stream's row: the name is its file's, no title yet (section 6.3) | 10 |

- **`note`** holds the measurements and the clashes. The ripper's own comments are not carried over.

The first names came from two measured sources.

### 4.1 The faerie village's music menu (the game's own titles)

The community's music building lists up to 40 songs by title.

**The PC.** `CommuMusic_DrawList` `0x45FA80` draws the selected row's title. Read by capstone:

- `movsx eax,[0x675FD2]` reads the row.
- `mov dx,[eax*2+0x803A62]` reads the slot. That address is `MessagePools` `0x803580` + 2 × `0x271`,
  so the title is area text slot **`0x271 + row`**: slots `0x271..0x298` of the `AREA175..185` text
  block. The block is byte-identical across all 11 areas.
- `CommuMusic_Play` `0x45F950` passes the row's byte from a **40-byte table** to `Music_Play(song, 8)`.
  The table is at `BOF3.exe` `0x653098` (`.data`, file offset `0x253098`).

**The discs.** The same table is in `COMMU03.EMI` section 6 (dest `0x801D0C00`), at a different
offset per build:

| Build | Offset |
|---|---|
| JP, both PSPs | `+0xD00` |
| US | `+0xD18` |
| DE, EU | `+0xD38` |
| FR | `+0xD68` |

The PSPs also hold a copy in `BOOT.BIN`. **All eight builds hold the same 40 bytes.** The titles
are in `AREA175.EMI`'s text section (dest `0x80010000`), slots `0x271..0x298`, in each build's language.

**The fan wiki's numbers are menu rows, not song numbers.** Its list (Fandom, "Faerie Village") is
numbered 1..40 in menu order, and its names are the PSP-EU's text.

**For an importer later**, all from the player's own disc or exe, not copied into the repo:

- The 40 bytes go in `base/`. The repo holds only their hash.
- The titles go in `loc/<tag>/`, per language.
- The PC's Chinese titles are glyph indices into the port's font, with no table to Unicode.

### 4.2 The PSF rip (`Breath of Fire III (EMU).zophar.zip`)

**What the rip is.** 101 full `.psf` files: no minipsfs and no `_lib`. Each is a whole-RAM
snapshot of the US game (`SLUS_004.22`).

- One complete `BGM*.EMI` is loaded at `0x80010000`.
- A driver ("psf driver v1.0") sits at `0x80080000`.
- A parameter block at `0x80090000` holds: byte 0 the sub-song, byte 1 the sub count,
  byte 2 play-once, bytes 3–4 the volume.

**How each file was mapped**, by measurement and independently of the titles:

1. The EMI is identified by an exact byte match against the disc's 119 sequence-bearing EMIs.
2. The sub-song is byte 0. Two rips of one EMI differ in that byte alone.
3. (file, sub) gives the song number through the PSX song table.
4. Every song number was checked against the cache's song headers: 0 mismatches.

**The result:** 100 of 101 files give exactly one song.

- "Fight!" matches songs 151 and 153, which are identical files.
- The fanfare is song 165, the battle bundles' sub 1.
- 31 more songs play the same events as a ripped one under another bank.
- 29 songs have no tune match. Most are short or placeholder sequences.

**The tags** name the composers (Akari Kaida, Yoshino Aoki), copyright Capcom, ripped by Neill
Corlett; some comments are signed "YK". There is no licence text.

**Where the two sources disagree:**

- Song 9 is "30" in the game's menu, but the PSF titles it "Neverending Game"; the rip's own
  comment says it is really "30".
- The game's "Neverending Game" is song 125, which has no PSF.
- Songs 74 and 51 share their events under different banks; the game's menu names 51.

### 4.3 Hidden songs

The owner marks a row `same-notes` when it is the same song as another, or too like one to be worth
listing (2026-10-12). The Jukebox drops those songs from both sources' lists, which leaves 129 PSX
songs and 130 PC songs. Each is still a song the game plays; the mark only keeps it out of the list.

Three box tracks are still shared by more than one listed song. They are left as they are; each is
the owner's to hide or keep:

| Box track | Songs |
|---|---|
| 5-13 | 086, 166 |
| 5-27 | 009, 125 |
| 6-13 | 102, 106 |

The owner hid 153 (the disc's file for it is identical to 151's) and 090 (056's notes on other
channels) on 2026-10-12.

## 5. Checks

**Scripted, 2026-10-11.** The launcher was started with `--config`, and messages were posted to
the dialogs, looking windows up by the launcher's own process ID.

- **Sources:** PSX enabled with 166 songs, PC enabled with 166, PSP greyed with its reason.
- **Statuses on Play:**
  - PSX 001: looping.
  - PSX 009: once.
  - PC 001: looping at its measured points.
  - PC 004N: once.
- **Stop and Close:** both work; the launcher exited 0.
- **Names:** loaded from the catalogue, and a `box_title` shown over its row's `name` (song 51, a test row).
- **Hidden rows (2026-10-12):** with the owner's catalogue, 131 PSX and 132 PC songs listed; the first, last and three middle entries carry box titles; play, stop and close as before.

- **Streams (2026-10-18, section 6.4).**

**Owed:**

- **The owner's listen:** each source, a loop seam (PC 001, PSX 001), and a song that plays once.
- **The streams:** a listen (the PC's, the PSP layer's), and their titles (section 6.3).
- Pad navigation in the Jukebox dialog. The settings dialogs' `padnav` is not attached here.

## 6. The recorded streams

The game plays 11 recorded pieces that are not numbered songs: `Sound_LoadStream`'s kind 0
(`0x587910`, ours in `src/game/save_menu.cpp`), names from kind 0's list in the tables at
`0x6653B0`, opened as `SND\%s.DAT`. Each is an MP3 of an `S_XA00.STR` clip
([`sound-import.md`](sound-import.md) 4; `recipes/pc-zh.snd.toml`'s kind-0 rows) and plays once
(`Music_Start(..., 0)`). The song list held only `BGM\NNN.DAT`, so none of them could be reached
from the Jukebox before.

### 6.1 Where each source's stream is

The game's lookup (DIV-0089, DIV-0110; `dat_cache.cpp` `SoundPath`): with the cache armed, the
`opt=` layers' `snd\` (the last first), then `base\snd\`, then the game folder's `SND\`. Each
source lists the file that lookup lands on with that source's version in play:

| Source | File | When it is there |
|---|---|---|
| PC port | the game folder's `SND\NAME.DAT` | a PC install |
| PlayStation disc | the cache's `base\snd\NAME.DAT`, or `base\psx-jingles\NAME.DAT` beside a PC install (the manifest's `[snd_jingles] dir`) | the manifest's `[snd_jingles]` names a PSX build: any cache built from a PSX disc (DIV-0129; beside a PC install since 2026-10-21, DIV-0150); since 2026-11-11 the files are XA clips, decoded by `src/media/xa_clip` (DIV-0215), and no ffmpeg is needed. An older cache's MP3s still play |
| PSP disc | the cache's `opt\psp-snd\snd\NAME.DAT` (DIV-0110), or `base\snd\NAME.DAT` when `[snd] build` is a PSP build (a PSP-only cache, DIV-0106) | the manifest lists the layer (`ManifestOffersLayer`); the layer's name is the audio suite's `snd` member |

All three are MP3s in the PC's form, so all play through the PC's decoder (`Mp3Stream`, no loop).
A stream a source lacks is listed **greyed with its reason** (the Config screen's rule), and the
source's radio button is greyed only when it has neither a song nor a stream it can play. The PSP
layer is offered whether or not `opt=` names it, as the PSP's songs are (DIV-0109).

`common/cache_manifest` now reads `[snd_jingles] build` (`snd_jingles_build`) and, since
DIV-0150, `dir` (`snd_jingles_dir`); nothing in the DLL reads them. In the game, the order
over the three sources is the Music box's (DIV-0150), and the game logs each stream's file
as it starts (`sound       DIV-0150: stream NAME from PATH`).

### 6.2 Where the game plays each

Measured by the call sites of `Sound_LoadStream` in `src/game/` (a constant argument, or one
computed from game state), 2026-10-18:

| Id | Name | Callers |
|--:|---|---|
| 0 | OYASUMI | the inn (`Rest_LoadJingle` `0x580560`, `InnNight_Jingle` `0x57FC40`), `FieldTail_HealAndMenu` `0x56DB80`, four area tails (150, 191, 192, 193) and 19 scenario calls |
| 1 | AKURYOU | `Scena02_Scene11` `0x540100` |
| 2 | ITEM01 | `Area113_TailReward` `0x418960`, `Area135_Tail18` `0x41E630`, eight scenario calls |
| 3 | NAKAMA02 | six scenario calls (`Scena03`, `Scena04`, `Scena08`, `Scena09`) |
| 4 | MIMI01 | `Scena04_Scene1` |
| 5 | WIN | `Scena11_Scene5`, `Scena13_Run5` |
| 6 | SIPPAI01 | `Area75_TailPresses`, `Scena11_Scene5`, `Scena11_Scene6` |
| 7 | GAAN01 | `Scena11_Scene6` |
| 8 | PURE | the staff roll, `Scena17_Roll0` `0x56C6D0` (`Scena17_Roll1` waits on `Sound_StreamDone`); and `CommuTail60_Stream` `0x457590` when the byte `0x939A3C` is 0 |
| 9 | DRAGON | `FieldTail_FlagMessage` `0x56DE50` (`field_e2.cpp:1321`) |
| 10 | KARA | no constant caller: `CommuTail60_Stream` `0x457590` (`rest_4b.cpp:468`) loads it when the byte `0x939A3C` is non-zero |

The rows' `note` column has the files and lines. Event op `0x89` (`move_groups.cpp`, the PSX's
op 89) takes its id from the script's bytes, and kind 1's `Battle_LoadSoundByKey` adds `0x1000`;
which scripts name which kind-0 id through op `0x89` was **not traced**.

### 6.3 Names

The catalogue's stream rows are keyed by the stream's name (`PURE`), with `name` the same
(`PURE`), `source` `file`, and the box columns empty: **the titles are the owner's to fill
in.** None is guessed. The key must be the stream's file name: the Jukebox finds a stream row
by it, and skips any other key that is not three digits (a `STREAM08` key is not read). The
streams are listed in stream order whatever the rows' order. A title goes in `box_title`, as on
any row: the Jukebox reads a stream row's `name` as its file's, never as a title. PURE has one,
"Pure Again ~Staff Roll~" (`source` `ossb`, disc 7 track 24); it first went into `name`, so the
list still showed `PURE` until 2026-10-21 (the review of PR #92).

### 6.4 Checks, 2026-10-18

Scripted as section 5, on a scratch launcher folder with no ini, messages posted to the dialogs by
the launcher's process ID:

- **The main checkout's `bof3\` PC install, no cache:** PSX and PSP greyed; PC 130 songs and the 11
  streams, all playable. PC PURE: "once, as in the game"; PC GAAN01 ended by itself after 3.3 s
  ("Ended"); PC 001 and 004 as before. A `box_title` set on KARA's row (a test copy of the
  catalogue) shown in its entry.
- **The same install with `BOF3X_CACHE` on `game\cache`** (PC, five PSX and both PSP sources, the
  PSP layers; read only): PSX 129 songs and its 11 streams greyed, Play saying the cache holds no
  disc streams with a PC install among its sources; PSP 129 songs and the 11 from
  `opt\psp-snd\snd\`, PURE, KARA and GAAN01 played (GAAN01 ended at 3.3 s); PC 130 and 11.
- **Two made-up caches in scratch** (a manifest of a few lines and one MP3): `[snd_jingles] build =
  "psx-us"` lists the PSX's `base\snd\` streams (GAAN01 played, PURE greyed: not in the folder);
  `[snd] build = "psp-eu"` lists the PSP's from `base\snd\`. A source with streams and no songs
  says why it has no songs.
- The launcher exited 0 after every run; the host tests (`tools/launcher_host`), with a new
  `[snd_jingles]` check: 249 checks, 0 failures.

Not run: a real PSX-only cache's jingles.

This is a launcher feature like the rest of the Jukebox: it changes nothing the game does, so it
has no DIVERGENCE entry.

## 7. The effects and the voice lines

**Status:** BUILT 2026-12-15 (`feat/jukebox-effects`, issue 381); checked in the launcher's `--check`
mode, then in the owner's hands the same day ("This is great"). The owner's layout: four buttons under the sources - **Songs**,
**Misc. Effects**, **Voices**, **Spells** - and, for two of them, a second list under the first.

| List | First list | Second list | From |
|---|---|---|---|
| Songs | the songs and the 11 streams, as before | none | sections 2 and 6 |
| Misc. Effects | the sounds of a place, each different sound once | **Place**: seven families of containers (menus and shops, battle, the party, dragon forms, enemies, bosses, the party in the field), then the 200 areas | every `DAT` container but `MAGICNNN` |
| Voices | a character's lines, by ability | **Character**: nine, then "Other lines" (`VOICE00` to `04`, whose use is not traced) | `SND\NNN_KK.DAT` |
| Spells | the sounds of each `MAGICNNN.DAT` | none | 128 containers, 202 sounds |

**What they are.** An effect is a cue of a kind-2 bank in a `DAT` container, which is an EMI's VAB on
the disc ([`sound-import.md`](sound-import.md) 1 and 2). A voice line is not in an EMI: it is a clip
of `BIN/BMAG_XA/MAGIC00.STR` (its section 3). `sound 205` is the number `Sound_PlayEffect` takes,
bank << 8 | cue, so it is the number the code and these docs use.

**The voice files' names, confirmed** (measured 2026-12-15 on `BOF3.exe`). `Battle_LoadSoundByKey`
`0x446E40` takes its set from `BattleE3_SoundSet`, which `BattleAction_AbilityCommit` writes with the
ability's id, and its key from the caster's `+0x89`, the character. In its lists (`0x6565BC`, 148 sets
from the first to 229) the key is `KK` in every entry, and each of the 105 `NNN` groups they name is a
list of the ability `NNN` itself; 41 groups also serve a second ability 84 to 104 higher, the same
spell's other row. So **`NNN` is the ability's id and `KK` the character**: 0 to 6 Ryu, Nina, Garr,
Teepo, Rei, Momo, Peco, 7 adult Ryu, 8 adult Nina ([`door-sweep.md`](door-sweep.md)). No list names the
groups 027, 061 and 142 (24 clips).

**Names** are rows of `data/music-names.tsv`, keyed `spell NNN`, `character K` and
`effect FILE BCC` (its header says how). All 158 abilities that a `MAGICNNN` file or a voice line
numbers have the US release's name; without a row the file's name shows. **No misc. effect is named
yet**: those are the owner's to give. An `effect` row names the sound in that one container, not the
same sound in another. An area's name is `data/save-names.tsv`'s. A `MAGICNNN` file that several
spells share shows the name of spell NNN alone.

**How they sound.** As in our game, not as on a PlayStation: `src/audio/cue_bank.h` reads the bank as
`Snd_LoadBank` does and mixes the cue's voices by the game mixer's rule (`sound_sdl.cpp`), each at the
cue word's rate, at full level and centred. The PC's bank has no volume, pan or reverb
(`sound-import.md` 10). A looping effect loops until Stop. After Play, a new choice in an effect
list sounds at once, until Stop.

**The sources.** The cache's `base\dat` is the PlayStation disc's where one is a source of the cache,
else the PSP's; `base\snd` likewise, or the PSP's from the `psp-snd` layer. The PC port's are the game
folder's `DAT\` and `SND\`, and grey on a disc install, whose game folder is a copy of the cache's. A
source with none is grey with its reason, list by list.

**Checks, 2026-12-15** (`--check`, SDL's dummy driver):

- **The samples** of four spell effects (four voices, three, a two-voice loop), one looping area effect
  and two voice lines equal a separate Python render of the same files: greatest difference 0.
- **Every entry of every list chosen and played** on the owner's install (PC, PlayStation and PSP): 202
  spells, 880 voice lines (881 from the PC, with `019_02`), 2,176 effects over 207 places; the 2,176 from
  the PC folder only. No refusal.
- **A disc-only install** (PlayStation and PSP) and **a PC folder with no cache**: the right sources grey.
- **A song** (005, 600,000 bytes) equals the launcher's before this change.
- `tools/launcher_host`'s `config_tests` has the bank reader's checks, five refusals among them.

Not run: a PSP-only install, Linux, and the pad in the new lists. The PSP's effects beside another
source are IDEAS I82.
