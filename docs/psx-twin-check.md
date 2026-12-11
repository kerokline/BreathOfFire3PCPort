# Checking a suspected bug against the PlayStation: the twin read

**Status:** METHOD (2026-10-05) - first used the same night on
`FieldMenu_CampAllowedCell` ([`rest_2d.md`](rest_2d.md) L1); the owner's
words after it: "we can read the original psx calls to see if they match
functionality or are pc-original bugs - a useful validation path for the
open questions".

Every round leaves latent defects "described, not fixed" and some of them
"for the owner": a compare that cannot match, a record read from the wrong
character, a bound that reads on. Each one hides a question the ledger
needs answered before anything is changed - **is it Capcom's design, Capcom's
bug, or the porting house's?** The PC's code cannot say. The PlayStation's
can, because the two binaries are compilations of one source tree
([`SHARED_SOURCE.md`](SHARED_SOURCE.md)): read the PSX twin of the function,
and

- **the same on the PSX** - Capcom's. Fixing it is a divergence from the
  original in the ledger's sense (an Intent entry, the owner's word), and
  the sibling repo may want the finding (an unnamed PSX function with a
  reproducible bug: STATUS's "write findings back" obligation);
- **different on the PSX** - the port's. Fixing it is a restoration; the
  entry says what the PlayStation does and that ours now does the same.

Either way the entry's "Also in the PSX version?" line stops being a guess.

## 1. The method

1. **Find the twin.** `analysis/pairs_propagated.json` first; the group doc's
   `psx` field; the sibling's `names/*.toml` and `symbols.toml`. For the
   functions this question tends to land on there is often no pair, because
   they are reached through tables and the pairing grew along call edges.
   Then find it by the **caller's** shape, not the function's constants:
   the PC caller's sound ids, input masks and global addresses survive
   compilation where small compares do not (below). `FieldMenu_TopBarInput`'s
   twin was found by `li 0x101` / `li 0x104` / `li 0x107` and `andi 0xA000`
   inside one window, and the cell test was the `jal` beside the camp flag.
2. **Get the bytes.** The sibling repo (`../BreathOfFire3Recomp`) has the JP
   disc: `python tools/disc_ls.py "disc/Breath of Fire III (Japan).cue"`
   lists the files with their start sectors, `--extract BIN/ETC/X.EMI --out
   <scratch>` pulls one, and `python tools/emi.py list <file>` gives its
   sections with their RAM destinations (the code section is the large
   `misc/untyped` one at `0x80......`). `SLPS_009.90` is the resident
   executable (`disc/`; its text starts at file offset `0x800`, the
   destination dword at `0x18`). Extract to scratch, never into either repo.
3. **Read it.** capstone, `CS_ARCH_MIPS`, `CS_MODE_MIPS32 |
   CS_MODE_LITTLE_ENDIAN`, the section's bytes at its destination. Read the
   twin to its `jr $ra`, as a PC takeover reads to its `ret`.
4. **Record it** in the group doc's latent-defect entry: the twin's address,
   the module, the instructions that decide the question, and the verdict;
   the ledger entry's "Also in the PSX version?" line when one is written.

## 2. What the compiler hides

GCC for the R3000 folds what MSVC keeps. The camp test's
`x == 0xA0 || x == 0xA1` became `addiu v1, v1, 0x60; andi v1, v1, 0xFF;
sltiu v1, v1, 2` - a range test, no `0xA0` or `0xA1` anywhere - and the
`== 0x91` became `xori v0, a0, 0x91; sltu v0, zero, v0`. So a scan for the
PC's immediates finds nothing and proves nothing: three disc-wide scans for
the four camp constants found no window holding even three of them. Search
for the caller's larger constants, then read.

The order of operations is what the question usually turns on (the mask
before the compares, the leader's record against record 0), and that order
is what survives: a `andi 0xF0` before the range test is the same bug
however the compares are spelt.

**What the overlay reload hides (2026-10-07).** Matching logic is not
matching state. The PlayStation's enemy objects (`0x801EB5A0`, stride
`0x118`) sit inside `BATTLE.EMI#3`'s file image (`0x801D0C00..0x801ED93F`,
md5 `8a80230e`, all zeros there), which is read from disc over the field
overlay at every battle entry; the PC's (`0x93B960`) are `.bss`, zeroed once
at process start, and `BattleEnemy_ClearStates` clears only bytes `+0..+4`
at a fight's end. So anything the PlayStation "resets by reload" persists on
the PC. Found behind the owner's Volt report: the AI row-done byte `+0xF1`
(PSX `+0xE1`) stayed set from an earlier fight, the logic matched the twin
line for line, and the verdict was the port's (DIV-0082,
[`battle_sprites.md`](battle_sprites.md) 3). For an "enemy behaves so on the
first fight only / on some slots only" report, suspect object bytes outside
the spawn's clear list before suspecting the logic.

## 3. Where things are

| | |
|---|---|
| The field menu | `BIN/ETC/START.EMI` and `BIN/ETC/STATUS.EMI`, whose code sections (`0x801D0C00`, 117,858 bytes) are byte-identical |
| The field, the world map | `BIN/ETC/GAME.EMI` section 0 (`GameMode_Field`'s twin `0x80198378`), `FIRST.EMI` |
| Battles | the `BIN/BATTLE/*.EMI` and `BIN/BOSS/BOSS*.EMI` - the boss overlays repeat the battle engine's code (47 copies of one block showed up in a disc-wide scan), so a scan over the whole image is noise there |
| Areas | `BIN/WORLDnn/AREAnnn.EMI`; the PC's `DAT/AREAnnn.DAT` sections are mostly byte-identical to them ([`DAT_CONTAINER.md`](DAT_CONTAINER.md)), so a *data* question (a cell plane, a table) can be read on the PC side |
| Names | `../BreathOfFire3Recomp/names/places.toml` (the areas, with the developers' map names), `names/*.toml`, `symbols.toml`; `docs/PC_PORT_CROSS_REFERENCE.md` there |

## 3a. When reading is not enough: run the PlayStation

Some questions are about what the PlayStation *draws*, not what its code
says. The sibling's Mednafen oracle (`../BreathOfFire3Recomp/tools/mednafen_ctl.py`)
answers them:

- **A PC save on a PlayStation card.** A PC recipe save's `0x10B0`-byte
  block drops into a JP memory card at `slot * 0x2000 + 0x200`, its checksum
  at `+0x70` unchanged (`tools/save_convert.py pc2psx` does it;
  [`layering-opaque-box.md`](layering-opaque-box.md) 8 used it).
  `mednafen_ctl.py launch --card X` overwrites the sibling's JP cards: back
  them up first and put them back after.
- **A crafted save keeps the parent's scenario block** (Mednafen, JP and US
  discs, 2026-10-26). A save crafted the way the PC recipe saves were (the
  scenario bytes at `+0x08` zeroed, "state 2, run 0, step 0") loads with the
  leader walking up and down 16- and 24-unit steps freely; the real rules
  come back only after a link transition. Keeping the parent save's whole
  scenario block and changing only `+0x24` (area), `+0x27` (facing) and
  `+0x28` / `+0x2C` (x, z) loads straight into the real rules. The first
  Angel Tower trial "walked onto" the walkway this way and looked like a
  PlayStation-only walk difference; it was the crafted save. Before trusting
  a walk or placement result, test the ring step: from (56.5, 48.5) in area
  83 the leader must not reach z 49.5. (The trial's RAM reader, with the US
  disc's +4 shift, and its waypoint walker were scratch scripts, not in
  `tools/`; worth moving there if the oracle is used again - IDEAS I52.)
- **A save state holds the VRAM.** That settled issue 191: the rectangle
  was empty on the PlayStation (D405).

A "data or engine" question can be split without the emulator (issue 142,
D360): a US-disc install drew the same frames (so not the data), the twin
map called the JP / US path exact (so not the engine's logic), and then an
upload log showed the drawn frame could not be the entry's. The PlayStation
GPU samples VRAM at each draw; the PC's `D3d_CellTexture` cache keys on the
cell records and the CLUT, so it kept a stale composition (DIV-0181).

## 4. Done so far

| Question | Twin | Verdict |
|---|---|---|
| `FieldMenu_CampAllowedCell` `0x589FB0` masks the cell before comparing with `0xA1`, `0xAF`, `0x91`, so `0x91` cells (bridges, a harbour: 91 cells on nine world maps) allow the camp | `0x801D21C4`, START / STATUS.EMI, called from `0x801D1B94` beside the camp flag `0x80145046` | **Capcom's**: `andi 0xF0` first, then the three tests on the masked byte ([`rest_2d.md`](rest_2d.md) L1) |
| 2026-10-23, in one batch: the ten ledger entries whose line said Unknown or Not read (DIV-0002, 0021, 0023, 0024, 0065, 0068, 0072, 0073, 0074, 0076) and the 21 known-defects left for the owner (D43, D51, D67, D87, D99, D102, D103, D129, D166, D167, D168, D181, D184, D187, D194, D203, D221, D222, D224, D225, D238) | found through `tools/region_twin_map.py` (the US function starts mapped onto the JP overlays by masked words, then onto the PC through our citations and the propagated pairs) where the overlay was in its targets, else by section 1's method in the JP overlays | ten DIV lines: seven the port's, three Capcom's; the defects: fifteen Capcom's outright, D102 / D103's reach, D187's count, D221's session-long tag and one D238 item the port's; each entry carries a **PlayStation** paragraph. The battle twin-diff that followed (377 takeovers against their twins): `known-defects.md` D335..D339 |

Open and suited to it (the 2026-10-23 batch took DIV-0076 and every "for the owner" entry of rounds nine to thirteen): debt 3's `PartyAction_WaitEffectDone` reading inside
`Gfx_PacketPools` ([`rest_1d.md`](rest_1d.md) L1); DIV-0076's "Also in the
PSX version?" (the save summary's name against its level); PH's question
whether FT3 / GT3 share the sprite handlers' far-edge slip
([`d3d-rest.md`](d3d-rest.md)); every "for the owner" entry in the wave
docs of rounds twelve to fourteen.
