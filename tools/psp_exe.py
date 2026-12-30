#!/usr/bin/env python
"""The PSP's image of BOF3.exe's .data, and the game values every disc carries (docs/psp-image.md).

Since 2026-10-12 (the owner: "let's go ahead and fill them", docs/disc-gap-fills.md) the
four rules below fill the PSX builds too, from each PSX disc's own BATTLE.EMI / GAME.EMI /
BATE.EMI, with the disc's file ids from the boot EXE's table of start sectors (lba_table);
psxmap stays a PSP rule.

A disc-built image of .data (tools/exe_tables.py, docs/exe-import-engine.md) leaves
zero what no disc carries *verbatim* (recipes/exe-gaps.tsv). Four of the largest such
gaps are on a PSP disc in another shape, and this module fills them for a PSP-built
image:

    rows8    Magic_Rows' u16 effect file beside each row's code pointer: BOOT.BIN holds
             the table row for row (found by its relocations: the one run in .data of
             as many stride-8 rows as the PC's whose +4 word is relocated into .text and
             whose +0 word is not), in the disc's file numbering
    pairs    EventBattle_Records+0xE0, the file half of each (file, track) pair: the u16
             file array that follows the record table in BOOT.BIN (the catalogued
             event_battles place, tables.toml, + its count x stride), one entry per index
             the records' byte +3 names. The track half (2026-10-17, issue #83): the song
             the battle file's own music is in the disc's song table, or 0xFF when it has
             none (event_track)
    holes    Effect_HpDamageVariance's halfword tables (the dragon forms' set files): the
             bytes between two segments of exe_maps/<build>.tsv of one file at one
             displacement (BATTLE.EMI#15), in the disc's file numbering
    widen8   the formation wheel (Equip_SlotIcons+0x50): ten entries of an 8-byte name and
             three s16 (x, z) spots on the disc, a 16-byte name on the PC; the spots are
             copied, the names left to the language layer

Two more since 2026-10-12 evening (the owner's visual findings, docs/visual-findings-1012.md):

    twin     a short run the disc carries verbatim in the overlay whose code reads it, at
             another place than the map's: TWINS below names each run and that file; the
             run is the first copy in the file's sections, or the one TWINS names (found by BOF3.exe's bytes at
             recipe time, as the wheel's place is) and copied byte for byte. Every disc build
    msets    the zone music sets (Area_ZoneTrack's records, MUSIC_SETS): on a PSP disc the
             records' lists are packed in BOOT.BIN, found by its relocations (the one run of
             as many records as the PC's, each a relocated pointer at +0 and a count at +4,
             the pointers rising and ending before the run); the counts and each list's
             3-byte entries are copied to the PC's places, which the layout's pointer words
             name. PSP builds only (a PSX disc's boot EXE is placed by the map)

And wmrec, boxxy and cellhk (the constants below say what each reads; cellhk since
2026-10-13, docs/visual-findings-1012.md 10), faerie (2026-10-13,
docs/abc-sweep-1013-village.md 2): a field copied between record tables of different strides,
verb (2026-10-13, the owner's call, docs/abc-sweep-1013-village.md 4.1): one byte the Western
discs give a verb the port lacks, mapped to the port's, and
pspmap (2026-10-13, docs/exe-image-twins-1013.md
3): a psxmap run the PSP disc's file holds elsewhere than PSX-JP's place, read at the place
PSX-JP's own bytes either side of it put it in this disc's file (own_place; the recipe
needs the PSX-JP disc beside the PSP discs).

BOOT.BIN as a twin's file (2026-10-18, docs/install-gap-twins.md 5): the PSP links the
PSX's overlays into its one ELF, so a run one overlay holds on a PSX disc is often in
BOOT.BIN too, and the PSP's native code reads BOOT.BIN's copy. A `twin` that names
BOOT.BIN is placed by the ELF's relocations, not by the first equal bytes (boot_place): the
one copy in .rodata / .data that a .text hi16/lo16 relocation pair reads into, whose
pointer words the PC has before the run within its symbol are relocated words in the copy's
place too; none, or more than one, and the row is not written. PSP builds only. And

    margins  Sprite_ScreenMargins (two entries of x+, x-, y+, y- bytes): the PSP moved
             each x margin 32 out for its 384-wide view; read back to the 4:3 frame (x -
             32, y copied) from the copy BOOT.BIN's code reads, found as boot_place finds
             a twin's. PSP builds (DIV-0103's 16:9 re-framing undone, as unwide and boxxy)

The file numbering. A disc names a file by its index in the disc's file table; the PSP's
BOOT.BIN holds that table as 0x40-byte path records (found by the disc's own paths). The
PC names a DAT/ file by its index in Dat_FileNames (symbols.toml), whose words
recipes/exe-layout.tsv holds as addresses into the name pool src/hook/exe_own.cpp lays
from recipes/pc-zh.toml. So a disc id becomes a PC id by its path's stem: no number is
copied. A disc file the PC ships no DAT for keeps its directory's displacement into a
slot Dat_FileNames leaves null (exe-layout.tsv has no word there); anything else refuses.

recipes/exe-psp.tsv (generated by `recipe`, which needs BOF3.exe: a row is written only
when the filled bytes equal the PC's) holds each fill's place - addresses and counts
only. exe_tables.disc_image applies them to a PSP build's image (`fill`); exe_tables
`recipe` then records the image's hash as for any build.

    python tools/psp_exe.py recipe  --game DIR --disc PSX-JP [...] --disc PSP-JP --disc PSP-EU  # recipes/exe-psp.tsv
                                                                               # (every disc build; pspmap reads PSX-JP)
    python tools/psp_exe.py measure --game DIR --disc DISC [...] --out DIR    # the class-by-class comparison
    python tools/psp_exe.py beside  --game DIR --disc PSX --disc PSP           # what a PSP disc would fill in a
                                                                               # PSX-built image (report only)
    python tools/psp_exe.py check                                              # the recipe alone (CI)

Everything this tool writes outside recipes/ is derived from the player's files and goes
to a scratch or analysis/ directory (CLAUDE.md rule 1).
"""
import argparse
import bisect
import collections
import functools
import hashlib
import json
import os
import re
import struct
import sys
import tomllib

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)

PSP = ("psp-jp", "psp-eu")
PSX = ("psx-jp", "psx-us", "psx-eu-en", "psx-fr", "psx-de")
RECIPE = os.path.join(ROOT, "recipes", "exe-psp.tsv")
TRACK_NONE = 0xFF            # an event battle's track when its file has no music: the scene's song plays on (DIV-0149)
COLS = ["build", "rule", "pc", "pc_end", "file", "section", "addr", "filled"]
RULES = ("rows8", "pairs", "holes", "widen8", "widen10", "psxmap", "twin", "msets", "unwide", "wmrec", "boxxy", "cellhk",
         "faerie", "pspmap", "verb", "fishrec", "fishpen", "margins", "titlemark", "regional")   # widen<k>: the disc's name is k bytes
# twin: (PC range, the disc file whose code reads it, what). Each is zero on every disc-built
# image before this rule (recipes/exe-gaps.tsv), and each file is the one its reader's PSX twin
# is loaded from (docs/visual-findings-1012.md 2, 3); a fifth field limits a run to those builds
# (the PSX builds place it already, exe-places.tsv, and a twin there would split that place;
# None: every build), and a sixth takes the file's n-th copy (0-based) instead of the first,
# for a file that holds the run more than once and whose reader reads a later one; a seventh
# (the pieced rule, docs/install-gap-twins.md 2) lists sub-ranges of the run: the place is
# where every one holds BOF3.exe's bytes at one displacement, and each becomes a recipe row
# of its own (so fill's other-file rule, D268's, applies per segment); an eighth (the regional
# rule, docs/exe-gap-round.md section 4 PL, the coordinator's call of 2026-10-31) lists whole
# fields between the segments that the run's builds hold as their own release's values: each
# is a `regional` row, copied from the same place, the disc's own value (no BOF3.exe compare).
# Addresses and names only.
TWINS = [
    (0x64AE18, 0x64AE28, "BATTLE/BATTLE.EMI", "the BATE equipment screen's slot icons and categories"),
    (0x64E31C, 0x64E324, "BATTLE/BATTLE.EMI", "the battle windows' '/' and ':' texts"),
    (0x64E328, 0x64E334, "BATTLE/BATTLE.EMI", "the party's ability bonus by level class (s16 x 6)"),
    (0x64E4E4, 0x64E4FC, "BATTLE/BATTLE.EMI", "the battle item command's slot categories and the facing step pairs", PSP),
    (0x64E524, 0x64E52A, "BATTLE/BATTLE.EMI", "Escape_Chance's row", PSP),
    (0x654830, 0x65483A, "ETC/START.EMI", "the save slot's play-time format"),
    (0x6639A8, 0x6639B0, "ETC/START.EMI", "a figure's maximum format"),
    (0x6639B0, 0x6639B8, "ETC/START.EMI", "a figure's current format"),
    (0x6639B8, 0x6639C1, "ETC/START.EMI", "the EXP panel's text for no next level"),
    (0x6639C4, 0x6639C8, "ETC/START.EMI", "the EXP value's format"),
    (0x6639C8, 0x6639D0, "ETC/START.EMI", "the count format 'n / total'"),
    (0x6639D0, 0x6639D4, "ETC/START.EMI", "the save slot's play-time colon"),
    (0x66A49C, 0x66A4AC, "ETC/GAME.EMI", "Item_IconByKind (the item-trade screen's icons)"),
    (0x66AF24, 0x66AF34, "ETC/GAME.EMI", "the battle result window's icon by item kind"),
    (0x66B5B4, 0x66B5C4, "BATTLE/BATTLE.EMI", "the battle menu equipment window's slot icons and categories"),
    (0x653EC0, 0x653EC5, "ETC/GAME.EMI", "the item list's count format"),
    (0x66ADBC, 0x66ADD8, "ETC/GAME.EMI", "the walk poses by direction and Area_ClassifyPending's world-map areas"),
    (0x5E10C0, 0x5E10C3, "BATTLE/BATL_END.EMI", "the number format '%d' (the result's EXP, zenny; Area08_MessageFormat)"),
    (0x654900, 0x654903, "BATTLE/BATL_END.EMI", "the '%s' format of battle_e7's ability lines"),
    (0x6641DC, 0x6641E1, "ETC/SHOP.EMI", "the shop's cost format"),
    (0x66AF8C, 0x66AF92, "BATTLE/BATTLE.EMI", "the gene list's AP cost format"),
    (0x64ADD0, 0x64ADD6, "ETC/BATE.EMI", "the result tally's step per count"),
    (0x64E3DE, 0x64E3EB, "BATTLE/BATTLE.EMI", "Battle_WakeRoll's chances (with the placed table before them)"),
    (0x656A34, 0x656A44, "BATTLE/BATTLE.EMI", "Battle_OpenEnemyNames' column places by layout"),
    (0x656AA4, 0x656AAC, "ETC/GAME.EMI", "GameMode5_Turn's approach pairs (the battle's view centre step)"),
    # the world maps' own tables, each from its area's overlay (docs/visual-findings-1012.md 7)
    (0x5E5FF0, 0x5E6008, "WORLD00/AREA016.EMI", "Area16_Buttons"),
    (0x5E6024, 0x5E602C, "WORLD00/AREA016.EMI", "Area16_Record8Anims"),
    (0x5E6034, 0x5E603E, "WORLD00/AREA016.EMI", "Area16_DriftUV"),
    (0x5F76E8, 0x5F7700, "WORLD01/AREA045.EMI", "Area45_Buttons"),
    (0x5F771C, 0x5F7724, "WORLD01/AREA045.EMI", "Area45_Record8Anims"),
    (0x5F772C, 0x5F7736, "WORLD01/AREA045.EMI", "Area45_DriftUV"),
    (0x604914, 0x60492C, "WORLD01/AREA065.EMI", "Area65_Buttons"),
    (0x604948, 0x604950, "WORLD01/AREA065.EMI", "Area65_Record8Anims"),
    (0x6126E4, 0x6126EC, "WORLD02/AREA087.EMI", "Area87_Record8Anims"),
    (0x613060, 0x613068, "WORLD02/AREA088.EMI", "Area88_Record8Anims"),
    # MapCell_DrawUprights' tables (the field's upright quads: area 61's trees, the PSP-EU
    # A/B/C finding of docs/visual-findings-1012.md 10): BOOT.BIN holds the nine tables
    # 0x66313C..0x663280 packed without the PC's padding, so the four the map leaves zero
    # are each a run of their own there; the PSX builds place them from the boot EXE.
    (0x66313C, 0x663145, "BOOT.BIN", "MapCell_UprightCounts", PSP),
    (0x663234, 0x663246, "BOOT.BIN", "MapCell_UprightV01", PSP),
    (0x66325C, 0x663265, "BOOT.BIN", "MapCell_UprightU02", PSP),
    (0x663274, 0x66327D, "BOOT.BIN", "MapCell_UprightClut", PSP),
    # The A/B/C sweep's fixes (docs/abc-sweep-1012-fixes.md 3): the faerie board's help
    # messages by kind and pick-list row (CommuBoard_PickHelp / _PickList read 0x652AF0 +
    # 2 kind and 0x652AF8 + 2 row; the first two words were zero, help 0 drew the area's
    # message 0 and reached the glyph trap - the PSP-EU crash), the village's area limits
    # (0x653601 + area: PSX-JP and PSX-EU only, the others' maps place them), the field
    # equipment compare panel's slot icons (Menu_DrawEquipCompare; STATUS.EMI holds the
    # panel's copy and the compare's, the compare's second), the gene window's AP label.
    (0x652AF8, 0x652AFC, "ETC/COMMU01.EMI", "the faerie board's help messages, kinds 4 and 5 (pick rows 0 and 1)"),
    (0x6536AC, 0x6536BB, "ETC/COMMU00.EMI", "the faerie village's area limits (CommuBoard_PickHelp, rest_4b)",
     ("psx-jp", "psx-eu-en")),
    (0x66386C, 0x663872, "ETC/STATUS.EMI", "the field equipment compare panel's slot icons", None, 1),
    (0x66AF38, 0x66AF3C, "BATTLE/BATTLE.EMI", "the gene window's AP label (GeneWin_DrawGrid)"),
    # The disc-unplaced runs one file alone carries (docs/exe-image-twins-1013.md 2): each
    # the PC's whole run found in that file only, on every build whose gap it closes (the
    # fifth field; the others place it or hold other bytes), and read there by the overlay's own
    # code (a lui/imm pair into the table, the doc's evidence column). Area94_EffectArgsD is
    # the third of AREA094's three equal copies (the one its map neighbour's displacement and
    # its handler +0x3C[8] name); EffectKind49's two runs are SCENA07's two equal copies in
    # the PC's order, 0x20 apart as on the PC.
    (0x5F6307, 0x5F6314, "WORLD01/AREA042.EMI", "Area42_Placements' tail"),
    (0x609470, 0x609487, "WORLD01/AREA073.EMI", "Area72_Weights+0x50 (area 73's)", PSX),
    (0x616DDC, 0x616DE4, "WORLD02/AREA094.EMI", "Area94_EffectArgsD", None, 2),
    (0x64D158, 0x64D16A, "BOSS/BOSS022.EMI", "BossGolem_Hooks+0xC"),
    (0x653F88, 0x653F98, "SCENARIO/SCENA03.EMI", "EffectKind36_Frames"),
    (0x65436C, 0x6543AC, "SCENARIO/SCENA04.EMI", "EffectKind2C_States+0xC"),
    (0x6544EC, 0x65450C, "WORLD02/AREA080.EMI", "EffectKind44_SparkColours"),
    (0x6545EC, 0x6545FC, "SCENARIO/SCENA07.EMI", "EffectKind49_V3States+0xC"),
    (0x65460C, 0x65461C, "SCENARIO/SCENA07.EMI", "EffectKind49_V4States+0x10", None, 1),
    (0x654F28, 0x654F38, "WORLD01/AREA068.EMI", "EffectKind8A_States+0x24", PSX),
    (0x658F08, 0x658F48, "BOOT.BIN", "ItemUse_HandlerIndex+0xD0", PSP),
    (0x65DE5F, 0x65DE78, "WORLD02/AREA109.EMI", "EffectKind18Sub08_States+0x8B", ("psx-eu-en",)),
    (0x65EC54, 0x65EC64, "WORLD04/AREA169.EMI", "EffectKind18Sub3B_States+0x14"),
    # The game-value runs one file alone carries (docs/exe-image-twins-1013.md 4): the same
    # finding as the block above for the runs exe_own classes game-value rather than
    # disc-unplaced, each read in its file by a lui/imm pair into its table. Left out: runs
    # the file holds more than once with no reader to choose by (Area154_ChoicePairs+0x18C8),
    # a run that is only the start of another table's copy (EffectKind18Sub38_States+0x10,
    # inside AREA166's Sub35 run) and BOOT.BIN's ConfigMenu_Steps+0xC (no reader found then;
    # since 2026-10-18 Char_TraitLists' list 1, placed through its table, below).
    (0x617EBC, 0x617EC8, "WORLD02/AREA098.EMI", "Area96_Handlers+0x194 (area 98's)"),
    (0x63FF40, 0x63FF48, "WORLD04/AREA173.EMI", "Area172_EffectStates+0x100C (area 173's)"),
    (0x654308, 0x654310, "WORLD01/AREA042.EMI", "EffectKind28_States+0x10"),
    (0x654344, 0x65434C, "BOOT.BIN", "EffectKind2A_States+0x10", PSP),
    (0x6544A8, 0x6544B0, "WORLD03/AREA120.EMI", "EffectKind6B_Frame"),
    (0x654750, 0x654758, "WORLD03/AREA135.EMI", "EffectKind56_States+0x10", ("psx-us", "psx-eu-en", "psx-fr", "psx-de")),
    (0x654AB0, 0x654AB8, "WORLD03/AREA139.EMI", "EffectKind6F_States+0x10", PSX),
    (0x655214, 0x655220, "SCENARIO/SCE15EF1.EMI", "EffectKindA0_States+0x30"),
    (0x65A5EC, 0x65A5F4, "BMAGIC/MAGIC006.EMI", "MindSword_BladeRadii"),
    (0x65ABF9, 0x65AC00, "BMAGIC/MAGIC064.EMI", "WeretigerStreak_Offsets+0x1"),
    (0x65AC10, 0x65AC20, "BMAGIC/MAGIC064.EMI", "WeretigerImage_UV"),
    (0x65B7F5, 0x65B808, "BMAGIC/MAGIC103.EMI", "SimoonDust_Offsets+0x5", ("psx-us", "psx-eu-en", "psx-fr")),
    (0x65BC7C, 0x65BC84, "BMAGIC/MAGIC130.EMI", "VenomRing_ScreenY"),
    (0x65C309, 0x65C318, "BMAGIC/MAGIC223.EMI", "TempestGust_Angles+0x1"),
    (0x65E010, 0x65E018, "WORLD03/AREA117.EMI", "EffectKind18Sub0E_States+0x18"),
    # The fishing spot's strings (D303, D286; docs/fishing-rule-pages.md): the panels' ROD /
    # LURE / EQUIP / GUIDE fields after the disc's tabs, and the Rule pages' counter format
    # with the data page's total at the head of the module's rodata (0x801D0C08 on every
    # disc), each read there by the module's own code. FR and DE re-lay the panel titles at
    # other widths, so the PC's four fields have no copy on those discs.
    (0x653EA0, 0x653EB4, "WORLD00/AREA030.EMI", "EffectKind0F_PanelTitles",
     ("psx-jp", "psx-us", "psx-eu-en", "psp-jp", "psp-eu")),
    (0x653EB4, 0x653EC0, "WORLD00/AREA030.EMI", "EffectKind0F_PageFormat and EffectKind0F_CountLabel"),
    (0x65E02C, 0x65E034, "WORLD03/AREA117.EMI", "EffectKind18Sub13_States+0x14"),
    (0x65E8A4, 0x65E8B0, "WORLD03/AREA139.EMI", "EffectKind18Sub27_States+0x14", PSX),
    (0x65E940, 0x65E948, "WORLD03/AREA140.EMI", "EffectKind18Sub42_States+0x78", PSX),
    (0x65EB44, 0x65EB50, "WORLD04/AREA158.EMI", "EffectKind18Sub2E_States+0x14", ("psx-eu-en",)),
    (0x65EB64, 0x65EB6C, "WORLD04/AREA160.EMI", "EffectKind18Sub2F_States+0x14", ("psx-eu-en",)),
    (0x65EB80, 0x65EB88, "WORLD04/AREA161.EMI", "EffectKind18Sub30_States+0x14", ("psx-us", "psx-fr")),
    (0x65EBB8, 0x65EBC0, "WORLD04/AREA163.EMI", "EffectKind18Sub32_States+0x14", ("psx-fr",)),
    (0x65EBEC, 0x65EBF4, "WORLD04/AREA165.EMI", "EffectKind18Sub34_States+0x14"),
    (0x65EC1C, 0x65EC28, "WORLD04/AREA166.EMI", "EffectKind18Sub35_States+0x14"),
    (0x65EC74, 0x65EC80, "WORLD02/AREA105.EMI", "EffectKind18Sub40_States+0x10"),
    (0x660D5C, 0x660D68, "SCENARIO/SCENA02.EMI", "Scena00_ObjectHooks+0x4"),
    # The us set's sweep (docs/abc-sweep-1013-us.md 4): the ranked lists' page counter format
    # (CommuRank_Show's kPageFormat, rest_4e.cpp); COMMU05.EMI's code section opens with it and
    # its reader passes it to sprintf with the page + 1 and the count.
    (0x6531F4, 0x6531F9, "ETC/COMMU05.EMI", "the faerie ranked lists' page counter format (CommuRank_Show)"),
    # D311: the village hi-lo game's payouts by turn (CommuHiLo_DealSteps+0x14, u16 x 8;
    # CommuHiLo_Payout, rest_4c_callees.h). Zero, the game paid nothing. COMMU02.EMI's
    # section 8 holds the 16 bytes verbatim on every PSX disc (COMMU02B.EMI#7 a copy).
    (0x652CF4, 0x652D04, "ETC/COMMU02.EMI", "the hi-lo game's payouts by turn (CommuHiLo_Payout)"),
    # D267: MeteorStrikeChip_Lifts, four dwords (MeteorStrikeChip_Launch / _Rise). Its
    # first 11 bytes were a gap and the BATTLE.EMI#15 segment, starting inside it, put 0
    # at +0xE: every lift 0. MAGIC226.EMI#3 holds the table whole on all seven discs;
    # the twin takes back the segment's differing byte (fill's other-file rule).
    (0x65C374, 0x65C384, "BMAGIC/MAGIC226.EMI", "the Meteor Strike chip's four lifts (MeteorStrikeChip_Launch)"),
    # D282 (issue #77): the Config screen's row -> first record and row -> option count
    # tables (rest_4f_callees.h kOptionFirst / kOptionCount). A language layer writes the
    # records before them, never these; zero, every row drew no option value. START.EMI and
    # STATUS.EMI each hold the 13 bytes on all seven discs, after the build's own records;
    # the padding past them differs by disc, so the run stops at the count table's last row.
    (0x653808, 0x653815, "ETC/START.EMI", "the Config screen's row tables (first record, option count)"),
    # The install-gap round's P2 twins (docs/install-gap-twins.md 1): each run BOF3.exe's
    # verbatim in its reader's overlay, the file chosen by the overlay's code (a lui/imm pair
    # into the table, or the effect kind's handler reading the state table before it) or by
    # the PSX-US map's neighbouring segments where several overlays hold the bytes. A range
    # that stops short of the census row stops where the disc's own bytes begin; every byte
    # the PC has non-zero past it is said in the doc.
    (0x62034C, 0x6203A4, "WORLD03/AREA115.EMI", "Area115_Sprites (world map 115's legend frame)"),
    (0x6203A4, 0x6203BC, "WORLD03/AREA115.EMI", "Area115_Buttons"),
    (0x62390C, 0x623910, "WORLD03/AREA121.EMI", "Area121_Cells+0x26C (the next map segment's displacement)", PSX),
    # Area146_EffectStates+0x1230..+0x1250 and Area169_Rects+0xB9C are areas 148 and 170's
    # attach vectors (Area_Descriptors[148] / [170] +0x0C tables, MoveCmd_AttachOffset;
    # docs/install-gap-readers.md 4.2): the tables + 4 and + 0x10. AREA170 holds the four
    # bytes three times; the third is its table's (0x801F6448 + 0x10 on all seven discs).
    (0x635344, 0x635364, "WORLD03/AREA148.EMI", "area 148's attach vectors (Area146_EffectStates+0x1230)"),
    (0x63CA48, 0x63CB03, "WORLD04/AREA170.EMI", "Area169_Rects+0xC, area 170's three dial grids (EffectKind7D_SetMap, _DrawDial)", PSX),
    (0x63D5D8, 0x63D5DC, "WORLD04/AREA170.EMI", "area 170's attach vectors + 0x10 (Area169_Rects+0xB9C)", None, 2),
    (0x64D478, 0x64D484, "BOSS/BOSS029.EMI", "BossDolphin_Anims"),
    (0x64D798, 0x64D7A0, "BOSS/BOSS035.EMI", "BossGaist_Sounds"),
    (0x653FA8, 0x653FB9, "SCENARIO/SCENA03.EMI", "EffectKind3C_Op", ("psx-us", "psx-eu-en", "psx-fr")),
    (0x6543F0, 0x654400, "WORLD00/AREA026.EMI", "EffectKind33_SignX (kind 0x33's handler is AREA026's)"),
    (0x654400, 0x654410, "WORLD00/AREA026.EMI", "EffectKind33_SignZ"),
    (0x654D88, 0x654D99, "SCENARIO/SCENA13.EMI", "EffectKind86_States+0x14, EffectKind86_Spawn's 17-byte EventOp operand"),
    (0x6550E0, 0x655100, "WORLD03/AREA134.EMI", "EffectKind99_States+0x10 (kind 0x99's handler is AREA134's)"),
    (0x655208, 0x655210, "SCENARIO/SCE15EF1.EMI", "EffectKindA0_States+0x24"),
    (0x65B8F4, 0x65B918, "BMAGIC/MAGIC106.EMI", "SpellDeath_ShardTables", PSX),
    (0x65C1A8, 0x65C1B8, "BMAGIC/MAGIC172.EMI", "MagicBallOrb_Shades' first eight pairs (the section ends there)"),
    (0x65C21C, 0x65C224, "BMAGIC/MAGIC218.EMI", "AuraBreathDome_V"),
    (0x65DE5E, 0x65DE76, "WORLD02/AREA109.EMI", "EffectKind18Sub08_States+0x8A", ("psx-jp", "psx-us", "psx-fr", "psx-de")),
    (0x65F438, 0x65F44E, "WORLD04/AREA174.EMI", "EffectKind18Sub5D_States+0x14", ("psx-jp", "psx-us", "psx-fr", "psx-de")),
    (0x66ADBC, 0x66ADD6, "ETC/GAME.EMI", "Fish_Kinds+0x72C on PSX-JP (its last two bytes are the disc's own)", ("psx-jp",)),
    # Pieced (a seventh field, the segments): one table at one place, the segments BOF3.exe's
    # bytes there and the bytes between them the disc's own (the Western discs' re-laid
    # numbers, FR / DE's own label words), which stay unfilled (docs/install-gap-twins.md 2).
    # The three fields between the segments are each release's own layout (the place records' x of
    # EffectKind66_DrawPiece; Rest3e_Windows' board width, the menu box's x and width): on a Western
    # PSX build no disc holds BOF3.exe's, so they are the Western disc's own (regional, the eighth
    # field; DIVERGENCE's entry for the regional fields). Each field whole, never half one release's.
    (0x654770, 0x654798, "WORLD03/AREA135.EMI", "EffectKind66_States+0x18 (u16 fields; three are the West's own)",
     ("psx-us", "psx-eu-en", "psx-fr", "psx-de"), 0, ((0x654772, 0x654778), (0x65477A, 0x654780), (0x654782, 0x654798)),
     ((0x654770, 0x654772), (0x654778, 0x65477A), (0x654780, 0x654782))),
    (0x654858, 0x654876, "SCENARIO/SCENA10.EMI", "EffectKind5B_States+0xC (u16 fields; three are the West's own)",
     ("psx-us", "psx-eu-en", "psx-fr", "psx-de"), 0, ((0x654858, 0x65486C), (0x65486E, 0x654870), (0x654872, 0x654874)),
     ((0x65486C, 0x65486E), (0x654870, 0x654872), (0x654874, 0x654876))),
    (0x653104, 0x653150, "ETC/COMMU03.EMI", "the music player's labels FR / DE keep in the PC's words (at the US map's place)",
     ("psx-fr", "psx-de"), 0, ((0x65310C, 0x65311C), (0x65313C, 0x653142))),
    # PB's BOOT.BIN twins (docs/install-gap-twins.md 5): each copy the one the PSP's relocated
    # lui / lo16 pairs read (boot_place); the PSX builds keep these as gaps.
    (0x663B20, 0x663B28, "BOOT.BIN", "the default light pair (Area_Enter's kDefaultLight, Light_Angles)", PSP),
    (0x66978C, 0x6697A2, "BOOT.BIN", "MoveScript_EffectArg+0x48: a leader climbing move script", PSP),
    (0x6697A4, 0x6697B0, "BOOT.BIN", "MoveScript_EffectArg+0x60: the next move script's head", PSP),
    (0x65E2DC, 0x65E2E0, "BOOT.BIN", "EffectKind18Sub1C_States+0x14", PSP),
    (0x65E2F4, 0x65E2F8, "BOOT.BIN", "EffectKind18Sub1D_States+0x14", PSP),
    (0x65EBD4, 0x65EBD8, "BOOT.BIN", "EffectKind18Sub33_States+0x14", PSP),
    (0x65F578, 0x65F57C, "BOOT.BIN", "EffectKind18Sub64_States+0x1C", PSP),
    # Char_TraitLists' list 1 (the census's ConfigMenu_Steps+0xC; docs/install-gap-readers.md 2,
    # install-gap-twins.md 6.1): BOOT.BIN's one copy is no pair's, but entry 1 of the PSP's
    # trait-list table (read by Char_ApplyTraits' twin), lined up with the PC's 0x667548
    # (boot_place's table route). The five bytes Char_ApplyTraits reads; the PC's two
    # alignment bytes after them are zero and the PSP's list is 2-aligned.
    (0x667518, 0x66751D, "BOOT.BIN", "Char_TraitLists' list 1 (ConfigMenu_Steps+0xC)", PSP),
    # Equip_SlotIcons' six slot icons on DE (docs/install-gap-labels.md 2.2, install-gap-twins.md
    # 6.2): the map's segment stops at the German labels after them, 8 bytes under its window.
    # BATE.EMI's second of three copies: the one its Menu_DrawEquipPanel twin reads (the label
    # + 8 read just before it, + 0x10 by the EXP panel's), where every other PSX map takes
    # 0x663660.. from and DE's own map its 0x663677 at the same displacement.
    (0x663660, 0x663668, "ETC/BATE.EMI", "Equip_SlotIcons: the equipment panel's slot icons (Menu_DrawEquipPanel)",
     ("psx-de",), 1),
    # CW (docs/install-gap-live-rows.md): the two live rows RW found read while zero.
    (0x65A608, 0x65A62C, "BMAGIC/MAGIC009.EMI", "ChlorineCloud_Offsets (ChlorineCloud_Start's twin 0x801EF198 reads it at 0x801EF8B0)"),
    (0x669738, 0x669743, "BOOT.BIN", "Char_WhelpSlot+0x2: the member flag bytes (Field_MemberSprite's kMemberFlags, to sprite +0x2B)", PSP),
    # PL (docs/exe-gap-round.md section 4): PSP-EU's GAME.EMI mixes the layouts, so the overlay
    # twin's pair forms an address holding other bytes; BOOT.BIN's copy read at its first byte by
    # LinkedObjectD_ShowAmount's native twin (the +4 index, the status bit, the call with 5). PSP-JP
    # places it from GAME.EMI already (an immref row).
    (0x660CCC, 0x660CD0, "BOOT.BIN", "LinkedObjectD_Amounts (LinkedObjectD_ShowAmount's amounts)", ("psp-eu",)),
]
# unwide: MsgBox_PlacementTable's side placements (entries 3..6, u16 x at +0; the table
# 0x66AE10, 4-byte entries), which the PSP moved 32 toward its wider frame's edges
# (docs/psp-widescreen.md 3a row 5): put back by the rule x + 32 left of the centre (160),
# x - 32 right of it. Addresses only; the PSP's values are read from its disc.
UNWIDE = [0x66AE10 + 4 * e for e in (3, 4, 5, 6)]
_BASE_IMAGE = {}            # bid -> (image, owner) of the recipe's base image (psxmap_rows)
# wmrec: WorldMap_Records (0x653910, eleven 0x1C-byte records: five code pointers, a data
# pointer, the world map's area byte at +0x18), read by WorldMap_RecordIndex; the area bytes
# are copied from the disc's own record table of the same shape (GAME.EMI#0 on every disc),
# found by them at recipe time as the wheel's spots are.
WM_RECORDS, WM_COUNT, WM_STRIDE, WM_AREA = 0x653910, 11, 0x1C, 0x18
# cellhk: Area_CellHooks (0x662F28, 28 eight-byte records: the area word at +0, a code
# pointer at +4), read by Area_CellHook 0x56E670 against Game_AreaNumber. The area words are
# copied from the disc's own table of that shape in GAME.EMI#0, found by them as wmrec's are.
# PSP builds: psxmap reads PSX-JP's place, which is PSP-JP's GAME.EMI place and not PSP-EU's
# (its GAME.EMI is laid out 0x1000 earlier there); the PSX builds place it from their maps.
CH_RECORDS, CH_COUNT, CH_STRIDE, CH_AREA = 0x662F28, 28, 8, 0
# faerie: the sixty faeries' trait records (rest_4a_callees.h kRecordTraits 0x653200: 20 bytes
# each, a name of 16 and the four stat bytes at +0x10 the community's ticks and the board's bars
# read). ETC/COMMU00.EMI#0 holds the sixty as 9-byte records, a 5-byte name and the same four
# stats at +5, on every disc (docs/abc-sweep-1013-village.md 2; DIV-0064 16 found them by the
# stats). The stats are copied record for record, found by them at recipe time (all sixty, in
# order); the names are the language layer's (labels group 16). Every build: the range stops at
# record 59's stats, which sit in the area-limit run the maps place (or D261's twin row).
FA_RECORDS, FA_COUNT, FA_STRIDE, FA_FIELD = 0x653200, 60, 0x14, 0x10
FA_FILE, FA_DISC_STRIDE, FA_DISC_FIELD = "ETC/COMMU00.EMI", 9, 5
FA_END = FA_RECORDS + FA_STRIDE * (FA_COUNT - 1) + FA_FIELD      # 0x6536AC: the area-limit run's start
# fishrec, fishpen (D313, 2026-10-17; docs/fishing-text.md 8.8): the fishing banner's thirteen
# line records (EffectKind0D_States+0x20, 0x653B98: 8 bytes each, the string pointer at +0 and
# at +4 the label byte, the pause byte and two zero bytes - effect_1a.cpp's LineType /
# LineNext) and the label pens by label byte (0x653C00, three bytes) behind them. The fishing
# module (WORLD00/AREA030.EMI#4 on a PSX disc; BOOT.BIN on a PSP disc, whose fishing code is
# there) holds the records as 12 bytes - a count, the pointer, then the PC's four bytes at +8
# (all thirteen, all seven discs) - and right after them three 3-byte label entries, the
# label's text (its button's code and a NUL) and its pen at +2, before the row table the PC
# has at 0x653C04 (9 or 12 bytes later). fishrec copies the four bytes record for record,
# found by them as faerie's stats are. fishpen copies the three pens from the entries after
# the records fishrec found: each release's own buttons' pens (the US module's LineNext
# 0x801D3CF4..0x801D3D04 reads the entry at 0x801E1F14 + 3 * label and its pen at + 2), so
# they are BOF3.exe's on the Japanese builds and the West's or PSP-EU's elsewhere -
# src/game/fishing_text.cpp reads them in the image's release's terms.
FI_RECORDS, FI_COUNT, FI_STRIDE, FI_FIELD = 0x653B98, 13, 8, 4
FI_DISC_STRIDE, FI_DISC_FIELD = 12, 8
FI_PENS, FI_ENTRY = 0x653C00, 3                      # three pens; the disc's entries are 3 bytes, the pen at +2
FI_ROWS, FI_ROWS_LEN = 0x653C04, 36                  # the row table after them (verbatim on every disc)
FI_FILE_PSX = "WORLD00/AREA030.EMI"
# verb: Menu_ButtonSets (0x66383C, nine 5-byte records: a count, up to four indices into the
# verb table Menu_DrawButtons labels them from). Set 8 is (2, 0x14, 0x0B) on the PC and the
# JP-shaped discs; the US, European, French and German releases gave its second button a verb
# of their own, the 23rd of their 23-entry table (index 0x16, `End`), where the port's 22-entry
# table has none - index 0x16 would read past the PC's pointer table into Menu_ButtonSets
# itself, so the map refuses the disc's byte and the image held 0 (`Knd` / `Use`). The owner's
# call (2026-10-13, docs/abc-sweep-1013-village.md 4.1 option 1): keep the port's `Quit`. The
# rule maps the Western discs' 23rd verb to the PC's `Quit` (index 0x0B) for that one byte and
# refuses any other disc byte; the record is found by sets 0..7, which every disc carries
# verbatim, in VERB_FILE (the file the next twin row, 0x66386C, is read from). DIV-0101's
# amendment of 2026-10-13.
VERB_SETS, VERB_SET, VERB_SLOT = 0x66383C, 8, 2          # set 8's second verb: 0x663866
VERB_AT = VERB_SETS + 5 * VERB_SET + VERB_SLOT
VERB_FILE, VERB_WEST, VERB_PORT = "ETC/STATUS.EMI", 0x16, 0x0B   # the Western 23rd verb -> the port's Quit
VERB_BUILDS = ("psx-us", "psx-eu-en", "psx-fr", "psx-de")
# titlemark (D266, 2026-10-20): the title's mark is Title_Sprites (0x653850, 17 entries of
# u16 u, v, w, h, clut) entry 1, drawn from the disc's own glyph page on a disc-only install
# (DIV-0114): the (R) on the PC and the Japanese discs, 10 wide; the TM on the Western discs,
# 12 wide. The width's low byte is the disc's own, so no segment matches BOF3.exe's and the
# image held 0 (the mark drawn zero wide). The owner's call (2026-10-13, the away day; IDEAS
# I43, docs/exe-gap-round.md 3): the disc's own width. The table is found in TM_FILE (the
# title's overlay, GAME.EMI#1 on every disc) by entries 0..6 equal to BOF3.exe's but for that
# byte (entries 7..9 are regional too: the US notice line, FR's entry 7), and the one byte is
# copied. DIV-0101's amendment of 2026-10-20.
TM_TABLE, TM_AT, TM_ANCHOR_END = 0x653850, 0x65385E, 0x65389A   # entry 1's width; entry 7's width
TM_FILE = "ETC/GAME.EMI"
TM_BUILDS = VERB_BUILDS
TM_WIDTHS = range(8, 17)                                          # a mark glyph's width: refuse anything else
# boxxy: the dialogue box's two position tables (window_task.cpp kBoxXY 0x66ADD8, kBoxAltXY
# 0x66ADE8: 7 x (u8 x, u8 y) and two zero bytes each). The PSP's BOOT.BIN holds them as 7 x
# (s16 x, s16 y), the two tables 0x1C apart, with entries 3..6 framed for its 384-wide view:
# entries 3 and 5 x - 32, 4 and 6 x + 32 (docs/psp-widescreen-a.md). PSP builds: the pairs
# read back to the 4:3 frame by that rule undone, into the PC's u8 layout; found by the
# entries the PSP left alone (0..2), the PC's at recipe time.
BOX_XY, BOX_TABLES, BOX_ENTRIES, BOX_PC_STRIDE, BOX_PSP_STRIDE = 0x66ADD8, 2, 7, 0x10, 0x1C
BOX_UNWIDE = {3: 32, 4: -32, 5: 32, 6: -32}
# margins: Sprite_ScreenMargins (field_frame.cpp: Sprite_ProjectA's off-screen test, x above
# 0x140 + [0] or below -[1], y above 0xF0 + [2] or below -[3], entry 0 or 1 by the record's
# byte 3 bit 3). The PSP's BOOT.BIN holds the two entries with each x margin 32 wider, the
# 32 columns either side of its 384-wide view (docs/psp-widescreen.md 2.4); the y margins as
# the PC's. PSP builds: x - 32, y copied.
MARGINS, MARGIN_ENTRIES, MARGIN_X, MARGIN_UNWIDE = 0x663B28, 2, (0, 1), 32
MUSIC_SETS = 0x669A48       # Area_ZoneTrack's 8-byte records (window_task.cpp: a list pointer, a count)
PSX_MAP = "psx-jp"          # psxmap: the map whose segments a PSP disc's same files are read by
_RECIPE_BASE = False        # True while `recipe` builds the image the fills are found against
DATA_LO, DATA_HI = 0x5DA000, 0x676000
NAME_RECORD = 0x40          # BOOT.BIN's file table: one path record per disc file id
R_MIPS_32, R_MIPS_HI16, R_MIPS_LO16 = 2, 5, 6


def fail(msg):
    raise SystemExit("psp_exe: " + msg)


# ------------------------------------------------------------------ BOOT.BIN

class Elf:
    """PSP_GAME/SYSDIR/BOOT.BIN: its first program header as an image at link-time
    offset 0 (tools/psp_elf.py's convention), its sections and its relocations."""

    def __init__(self, raw):
        if raw[:4] != b"\x7fELF" or struct.unpack_from("<H", raw, 18)[0] != 8:
            fail("BOOT.BIN is not a plain MIPS ELF")
        shoff, = struct.unpack_from("<I", raw, 32)
        shsz, shn, shstr = struct.unpack_from("<HHH", raw, 46)
        shs = [struct.unpack_from("<10I", raw, shoff + i * shsz) for i in range(shn)]
        so = shs[shstr][4]
        self.sections = {}
        rels = []
        for s in shs:
            name = raw[so + s[0]:raw.index(b"\0", so + s[0])].decode()
            self.sections[name] = (s[3], s[5])                    # address, size
            if name.startswith(".rel"):
                rels.append((name[4:], s[4], s[5]))
        phoff, = struct.unpack_from("<I", raw, 28)
        _, off, va, _, fs, _, _, _ = struct.unpack_from("<8I", raw, phoff)
        if va != 0:
            fail("BOOT.BIN's first program header is not at 0")
        self.img = raw[off:off + fs]
        self.rel = {}
        for name, off, size in rels:
            self.rel[name] = [struct.unpack_from("<II", raw, off + 8 * i) for i in range(size // 8)]

    def span(self, name):
        a, n = self.sections[name]
        return a, a + n

    def word(self, a):
        return struct.unpack_from("<I", self.img, a)[0]

    @functools.cached_property
    def data_pointers(self):
        """The .data words a R_MIPS_32 relocation names (the ELF's pointer words)."""
        return {off for off, info in self.rel.get(".data", []) if info & 0xFF == R_MIPS_32}

    @functools.cached_property
    def pointer_words(self):
        """The .rodata and .data words a R_MIPS_32 relocation names."""
        return {off for sec in (".rodata", ".data") for off, info in self.rel.get(sec, [])
                if info & 0xFF == R_MIPS_32}

    @functools.cached_property
    def text_refs(self):
        """{address in the first program header: [.text addresses that read it]}: the code's
        hi16 / lo16 relocation pairs settled. A relocation's info is its type (bits 0..7), the
        program header its place is in (8..15) and the one its address is in (16..23); the
        image is unrelocated, at 0, so an address in the first header is the pair's value as it
        stands. A lo16 pairs with the latest hi16 whose lui wrote its base register, in the
        same header and at most 0x400 bytes before it (the PSP's compiler interleaves pairs,
        so the list's order alone does not pair them); a lo16 with none is left out."""
        out = collections.defaultdict(list)
        his = {}
        for loc, info in self.rel.get(".text", []):
            kind, to = info & 0xFF, (info >> 16) & 0xFF
            w = self.word(loc)
            if kind == R_MIPS_HI16:
                his[(w >> 16) & 31] = (loc, w, to)
            elif kind == R_MIPS_LO16:
                h = his.get((w >> 21) & 31)
                if h is None or h[2] != to or not 0 <= loc - h[0] <= 0x400 or to != 0:
                    continue
                lo = w & 0xFFFF
                out[((h[1] & 0xFFFF) << 16) + (lo - 0x10000 if lo & 0x8000 else lo)].append(loc)
        return dict(out)

    def readers(self, lo, hi):
        """The .text addresses whose relocated pair reads into [lo, hi)."""
        return sorted(r for t, rs in self.text_refs.items() if lo <= t < hi for r in rs)


def boot_bin(disc):
    return Elf(disc.read("PSP_GAME/SYSDIR/BOOT.BIN"))


def disc_paths(disc):
    """The disc's game files as BOOT.BIN names them: USRDIR/<language>/ stripped."""
    out = set()
    for p in disc.files:
        m = re.match(r"PSP_GAME/USRDIR/[^/]+/(.+)$", p)
        if m:
            out.add(m.group(1))
    return out


def file_table(elf, paths):
    """[path by disc file id] from BOOT.BIN's table of NAME_RECORD-byte path records,
    found by the disc's own paths: the start most of them agree on, walking back
    record by record while a record holds a path, then forward the same way."""
    lo, hi = elf.span(".data")
    ok = re.compile(rb"[A-Z0-9_]+(/[A-Z0-9_]+)*\.[A-Z0-9]+")

    def path_at(a):
        if a < lo or a + NAME_RECORD > hi:
            return None
        p = elf.img[a:a + NAME_RECORD].split(b"\0")[0]
        return p.decode() if ok.fullmatch(p) else None
    starts = collections.Counter()
    for p in sorted(paths)[::16]:
        a = elf.img.find(p.encode() + b"\0", lo, hi)
        if a < 0:
            continue
        while path_at(a - NAME_RECORD):
            a -= NAME_RECORD
        starts[a] += 1
    if not starts:
        fail("BOOT.BIN holds no table of the disc's paths")
    a = starts.most_common(1)[0][0]
    out = []
    while path_at(a + NAME_RECORD * len(out)):
        out.append(path_at(a + NAME_RECORD * len(out)))
    on_disc = sum(1 for p in out if p in paths)
    if on_disc * 10 < len(out) * 9:
        fail("BOOT.BIN's path table: only %d of %d records name a file on the disc" % (on_disc, len(out)))
    return out


def lba_table(disc, srcs):
    """[path by disc file id] on a PSX disc: the boot EXE's table of start sectors, one
    u32 per disc file - found as the longest run of aligned words in the boot EXE each
    of which is the start sector of a file on the disc (the disc's own directory) -
    each sector named by its file. The leading BIN/ is dropped, as BOOT.BIN's names
    have no such folder."""
    by_lba = {lba: p for p, (lba, size) in disc.files.items()}
    base, blob = srcs[("BOOT", None)]
    best = (0, 0)
    a = 0
    while a + 4 <= len(blob):
        n = 0
        while a + 4 * (n + 1) <= len(blob) and struct.unpack_from("<I", blob, a + 4 * n)[0] in by_lba:
            n += 1
        if n > best[1]:
            best = (a, n)
        a += 4 * max(n, 1)
    a, n = best
    if n < len(by_lba) // 2:
        fail("the boot EXE holds no table of the disc's start sectors (the longest run: %d of %d files)" % (n, len(by_lba)))
    paths = [by_lba[struct.unpack_from("<I", blob, a + 4 * i)[0]] for i in range(n)]
    return [p[4:] if p.startswith("BIN/") else p for p in paths]


def disc_ids(disc, bid, srcs, elf=None):
    """[path by disc file id]: BOOT.BIN's path records on a PSP disc, the boot EXE's
    sector table on a PSX one."""
    if bid in PSP:
        return file_table(elf or boot_bin(disc), disc_paths(disc))
    return lba_table(disc, srcs)


# ------------------------------------------------------------------ the PC's file ids

def data_symbol(name):
    with open(os.path.join(ROOT, "symbols.toml"), "rb") as f:
        for e in tomllib.load(f)["data"]:
            if e["name"] == name:
                return e
    fail("symbols.toml has no [[data]] %s" % name)


@functools.lru_cache(None)
def pc_file_ids():
    """({DAT name: PC file id}, set of null ids) from Dat_FileNames' layout words
    (recipes/exe-layout.tsv) into the name pool exe_own.cpp lays downward from its
    region's top in recipes/pc-zh.toml's order."""
    import exe_own
    import exe_tables
    with open(os.path.join(ROOT, "recipes", "pc-zh.toml"), "rb") as f:
        names = [x["name"] for x in tomllib.load(f)["file"]]
    pool = [r for r in exe_own.own_regions() if r[2].startswith("Dat_FileNames")]
    if len(pool) != 1:
        fail("src/hook/exe_own.cpp has no single Dat_FileNames name pool")
    lo, top, _ = pool[0]
    at = {}
    for n in names:
        top -= (len(n) + 1 + 3) & ~3          # exe_own.cpp's Slot()
        at[top] = n
    if top != lo:
        fail("the DAT name pool does not fill its region")
    sym = data_symbol("Dat_FileNames")
    first, count = sym["pc"], sym["count"]
    ids = {}
    for a, kind, t in exe_tables.load_layout():
        if first <= a < first + 4 * count:
            if kind != "data" or int(t, 16) not in at:
                fail("exe-layout.tsv 0x%06X: not a word into the DAT name pool" % a)
            ids[at[int(t, 16)]] = (a - first) // 4
    if len(ids) != len(names):
        fail("Dat_FileNames' layout names %d of %d DAT files" % (len(ids), len(names)))
    return ids, set(range(count)) - set(ids.values())


def id_rule(table):
    """{disc file id: PC file id}. By name: the path's stem + .DAT. A disc file the PC
    ships no DAT for: its directory's displacement, when the named ids on either side
    in that directory agree on it and the slot is one Dat_FileNames leaves null."""
    ids, null = pc_file_ids()
    stem = lambda p: p.rsplit("/", 1)[-1].rsplit(".", 1)[0] + ".DAT"
    rule = {d: ids[stem(p)] for d, p in enumerate(table) if stem(p) in ids}
    for d, p in enumerate(table):
        if d in rule:
            continue
        folder = p.split("/")[0]
        below = [rule[e] - e for e in range(d - 1, -1, -1) if e in rule and table[e].split("/")[0] == folder][:1]
        above = [rule[e] - e for e in range(d + 1, len(table)) if e in rule and table[e].split("/")[0] == folder][:1]
        if below and below == above and d + below[0] in null and d + below[0] not in rule.values():
            rule[d] = d + below[0]
    return rule


def map_ids(rule, v, keep=(0, 0xFFFF)):
    if v in keep:
        return v
    if v not in rule:
        raise KeyError(v)
    return rule[v]


# ------------------------------------------------------------------ the finds

def sources_of(disc):
    import exe_twins
    return {(f, s): (base, blob) for f, s, base, blob in exe_twins.sources(disc)}


def find_rows8(elf):
    """Magic_Rows in BOOT.BIN: the one run in .data of exactly the PC's row count of
    stride-8 rows whose +4 word a relocation points into .text and whose +0 word none
    does. (address, rows)."""
    sym = data_symbol("Magic_Rows")
    rows = sym["count"] // 2
    lo, hi = elf.span(".data")
    tlo, thi = elf.span(".text")
    ptr = elf.data_pointers

    def row(a):
        return (a + 4) in ptr and a not in ptr and tlo <= elf.word(a + 4) < thi
    runs = []
    for phase in (0, 4):
        a = lo + phase
        while a + 8 <= hi:
            n = 0
            while a + 8 * (n + 1) <= hi and row(a + 8 * n):
                n += 1
            if n:
                runs.append((a, n))
            a += 8 * max(n, 1)
    hits = [a for a, n in runs if n == rows]
    if len(hits) != 1:
        fail("BOOT.BIN: %d runs of %d code-pointer rows (want one)" % (len(hits), rows))
    return hits[0], rows


def find_rows8_psx(srcs, file):
    """Magic_Rows on a PSX disc: in the sections of `file` (the battle engine's, the
    file exe_maps places Effect_HpDamageVariance from), the one run of exactly the
    PC's row count of stride-8 rows whose +4 word is a main-RAM code address
    (4-aligned, 0x80010000..0x80200000) and whose +0 word is no such address.
    (section, address, rows)."""
    rows = data_symbol("Magic_Rows")["count"] // 2
    hits = []
    for (f, s), (base, blob) in sorted(srcs.items(), key=lambda kv: (kv[0][0], kv[0][1] or 0)):
        if f != file:
            continue

        def row(a):
            w0, w4 = struct.unpack_from("<II", blob, a)
            return 0x80010000 <= w4 < 0x80200000 and w4 % 4 == 0 and not 0x80000000 <= w0 < 0x80200000
        for phase in (0, 4):
            a = phase
            while a + 8 <= len(blob):
                n = 0
                while a + 8 * (n + 1) <= len(blob) and row(a + 8 * n):
                    n += 1
                if n == rows:
                    hits.append((s, base + a))
                a += 8 * max(n, 1)
    if len(hits) != 1:
        fail("%s: %d runs of %d code-pointer rows (want one)" % (file, len(hits), rows))
    return hits[0][0], hits[0][1], rows


def event_place(bid):
    """BOOT.BIN's u16 file array of EventBattle_Records: the catalogued table's place
    in this build + its count x stride (on the PC the (file, track) pairs follow it at
    the same offset)."""
    import tables
    cat, syms, _ = tables.load()
    t = next(t for t in cat["table"] if t.get("symbol") == "EventBattle_Records")
    rows = [p for p in t.get("psx", []) if p["build"] == bid]
    rows.sort(key=lambda p: p["file"] != "BOOT.BIN")          # on a PSP disc the ELF's copy
    if not rows:
        fail("tables.toml has no place of EventBattle_Records for %s" % bid)
    return syms[t["symbol"]], rows[0]["file"], rows[0].get("section"), rows[0]["addr"], t["count"], t["stride"]


def emi_music(disc, path):
    """An EMI's music sections - its bank headers, SEPs and bank bodies (types 6, 10, 7) -
    as a frozenset of (type, sha256); `path` as disc_ids names it (no BIN/, no USRDIR/<lang>/)."""
    import region_diff
    full = [p for p in disc.files if p == "BIN/" + path or re.fullmatch(r"PSP_GAME/USRDIR/[^/]+/" + re.escape(path), p)]
    if len(full) != 1:
        fail("%s: %d copies on the disc (want one)" % (path, len(full)))
    return frozenset((ty, hashlib.sha256(body).digest())
                     for _, ty, _, body in region_diff.emi_sections_blob(disc.read(full[0])) if ty in (6, 10, 7))


@functools.lru_cache(None)
def song_bundles(disc, bid):
    """{the music sections of a BIN/BGM file: [its sub-song 0's song numbers]} over the disc's
    own song table (seq.songs on a PSX disc, ppms.songs on a PSP one). Byte-identical files
    (BGMBAT00 and BGMBAT02 on the PSX discs) share a key, so their songs are one entry."""
    import ppms
    import seq
    out = collections.defaultdict(list)
    for s in (ppms.songs(disc, bid) if bid in PSP else seq.songs(disc, bid)):
        if s["sub"] == 0:
            out[emi_music(disc, s["emi"])].append(s["song"])
    return {k: sorted(v) for k, v in out.items()}


def event_track(disc, bid, path):
    """The track half of one (file, track) pair: (track, every song the disc makes the same).
    The PSX's GameMode5_Load (0x80198C94) loads the battle file and names no song: the boss
    file's own music plays. A file that carries music carries a whole copy of one BIN/BGM
    file's bank header, SEP and bank body (docs/seq-import.md), and the PC's track is that
    file's sub-song 0 in the disc's song table - the PC's numbering is the PSX's songs
    (docs/bgm-comparison.md 6.3). A file with no SEP plays nothing of its own: TRACK_NONE,
    the scene's music playing on (DIV-0149). Several songs only when their files are
    byte-identical (on the PSX discs one boss file, BOSS033, matches BGMBAT00 and
    BGMBAT02, songs 151 and 153); the highest is written. Where the two files differ -
    the PSP discs - that boss matches BGMBAT02 (153), as the PC port has it, and on the
    PSX's own music the two are one sound, so the choice is heard only with the PSP's
    music layer (the owner, 2026-10-21: "have the fight use BGMBAT02"). Until then the
    lowest was written, and a PSX base with the PSP's music played BGMBAT00's recording."""
    have = emi_music(disc, path)
    if not any(ty == 10 for ty, _ in have):
        return TRACK_NONE, (TRACK_NONE,)
    hits = [songs for k, songs in song_bundles(disc, bid).items() if k <= have]
    if len(hits) != 1:
        fail("%s: %s carries %d BGM files' music (want one)" % (bid, path, len(hits)))
    return hits[0][-1], tuple(hits[0])


def hole_segments(bid, lo):
    """The exe_maps/<build>.tsv segments either side of the unplaced run holding `lo`
    when they are one file at one displacement: (file, section, disc address of lo)."""
    import tables
    segs = sorted(tables.read_map(os.path.join(tables.MAPS, bid + ".tsv")), key=lambda r: r["pc"])
    k = bisect.bisect_right([r["pc"] for r in segs], lo) - 1
    a, b = segs[k], segs[k + 1]
    if not (a["pc_end"] <= lo < b["pc"]) or (a["file"], a["section"]) != (b["file"], b["section"]) \
            or a["addr"] - a["pc"] != b["addr"] - b["pc"]:
        return None
    return a["file"], a["section"], a["addr"] - a["pc"] + lo, b["pc"]


# ------------------------------------------------------------------ the fills

def build_fill(row, disc, elf, rule, srcs):
    """One recipe row's bytes: (pc, bytes, mask) - mask True where the byte is the
    rule's to write (False: left to whatever else fills it)."""
    rl, lo, hi = row["rule"], row["pc"], row["pc_end"]
    base, blob = (0, elf.img) if row["file"] == "BOOT.BIN" else srcs[(row["file"], row["section"])]
    at = row["addr"] - base
    out, mask = bytearray(hi - lo), [False] * (hi - lo)
    if rl == "rows8":
        for r in range((hi - lo) // 8):
            w0, w4 = struct.unpack_from("<II", blob, at + 8 * r)
            ok = ((at + 8 * r + 4) in elf.data_pointers and (at + 8 * r) not in elf.data_pointers) if elf else \
                (0x80010000 <= w4 < 0x80200000 and not 0x80000000 <= w0 < 0x80200000)
            if not ok:
                fail("%s: %s 0x%X row %d is no code-pointer row" % (row["build"], row["file"], row["addr"], r))
            f, x = struct.unpack_from("<HH", blob, at + 8 * r)
            struct.pack_into("<HH", out, 8 * r, map_ids(rule, f), x)
            mask[8 * r:8 * r + 4] = [True] * 4
    elif rl == "pairs":
        paths = disc_ids(disc, row["build"], srcs, elf)
        for i in range((hi - lo) // 4):
            f, = struct.unpack_from("<H", blob, at + 2 * i)
            struct.pack_into("<HH", out, 4 * i, map_ids(rule, f), event_track(disc, row["build"], paths[f])[0])
            mask[4 * i:4 * i + 4] = [True] * 4
    elif rl == "holes":
        for i in range((hi - lo) // 2):
            v, = struct.unpack_from("<H", blob, at + 2 * i)
            struct.pack_into("<H", out, 2 * i, map_ids(rule, v, keep=(0,)))
            mask[2 * i:2 * i + 2] = [True] * 2
    elif rl.startswith("widen"):
        k = int(rl[5:])                                   # the disc's name width; its entry k + 12
        for i in range((hi - lo) // 28):
            out[28 * i + 16:28 * i + 28] = blob[at + (k + 12) * i + k:at + (k + 12) * i + k + 12]
            mask[28 * i + 16:28 * i + 28] = [True] * 12
    elif rl in ("psxmap", "pspmap", "twin", "regional"):
        out[:] = blob[at:at + hi - lo]
        mask = [True] * (hi - lo)
    elif rl == "boxxy":
        for t in range(BOX_TABLES):
            for e in range(BOX_ENTRIES):
                x, y = struct.unpack_from("<hh", blob, at + BOX_PSP_STRIDE * t + 4 * e)
                x += BOX_UNWIDE.get(e, 0)
                if not (0 <= x < 0x100 and 0 <= y < 0x100):
                    fail("%s: BOOT.BIN 0x%X box %d.%d is off the PC's u8 layout" % (row["build"], row["addr"], t, e))
                o = BOX_PC_STRIDE * t + 2 * e
                out[o], out[o + 1] = x, y
                mask[o:o + 2] = [True, True]
    elif rl == "wmrec":
        for i in range((hi - lo) // WM_STRIDE):
            o = WM_STRIDE * i + WM_AREA
            out[o:o + 4] = blob[at + o:at + o + 4]
            mask[o:o + 4] = [True] * 4
    elif rl == "cellhk":
        for i in range((hi - lo) // CH_STRIDE):
            o = CH_STRIDE * i + CH_AREA
            out[o:o + 4] = blob[at + o:at + o + 4]
            mask[o:o + 4] = [True] * 4
    elif rl == "faerie":
        for i in range(faerie_records(hi - lo)):
            o, d = FA_STRIDE * i + FA_FIELD, FA_DISC_STRIDE * i + FA_DISC_FIELD
            out[o:o + 4] = blob[at + d:at + d + 4]
            mask[o:o + 4] = [True] * 4
    elif rl == "fishrec":
        if (lo, hi) != (FI_RECORDS, FI_RECORDS + FI_COUNT * FI_STRIDE):
            fail("%s: a fishrec row is not the thirteen line records" % row["build"])
        for i in range(FI_COUNT):
            o, d = FI_STRIDE * i + FI_FIELD, FI_DISC_STRIDE * i + FI_DISC_FIELD
            out[o:o + 4] = blob[at + d:at + d + 4]
            mask[o:o + 4] = [True] * 4
    elif rl == "fishpen":
        if (lo, hi) != (FI_PENS, FI_PENS + 3):
            fail("%s: a fishpen row is not the three label pens" % row["build"])
        for i in range(3):
            out[i] = blob[at + FI_ENTRY * i + 2]
            mask[i] = True
    elif rl == "margins":
        if (lo, hi) != (MARGINS, MARGINS + 4 * MARGIN_ENTRIES) or row["file"] != "BOOT.BIN":
            fail("%s: a margins row is not BOOT.BIN's Sprite_ScreenMargins" % row["build"])
        for i in range(hi - lo):
            v = blob[at + i] - (MARGIN_UNWIDE if i % 4 in MARGIN_X else 0)
            if v < 0:
                fail("%s: BOOT.BIN 0x%X margin %d is under the PSP's widening" % (row["build"], row["addr"], i))
            out[i], mask[i] = v, True
    elif rl == "titlemark":
        if (lo, hi) != (TM_AT, TM_AT + 1) or blob[at] not in TM_WIDTHS:
            fail("%s: %s 0x%X is not the title mark's width (%d)" % (row["build"], row["file"], row["addr"], blob[at]))
        out[0], mask[0] = blob[at], True
    elif rl == "verb":
        if hi - lo != 1 or lo != VERB_AT or blob[at] != VERB_WEST:
            fail("%s: %s 0x%X is not set 8's Western 23rd verb (0x%02X)" % (row["build"], row["file"], row["addr"], VERB_WEST))
        out[0], mask[0] = VERB_PORT, True
    elif rl == "msets":
        # A list is its entries and the bytes after them up to the next list (Area_ZoneTrack
        # reads the entry past the last as the fallback): the disc's span, as far as the
        # PC's room for it reaches.
        sets = music_sets_layout()
        recs = [struct.unpack_from("<II", blob, at + 8 * i) for i in range(len(sets))]
        disc_ends = [p for p, _ in recs[1:]] + [at]
        pc_ends = sorted({l for _, l in sets} | {sets[0][0]})
        for i, (rec, lst) in enumerate(sets):
            p, n = recs[i]
            room = min(e for e in pc_ends if e > lst) - lst
            span = min(disc_ends[i] - p, room)
            if not (lo <= lst and rec + 8 <= hi and n < 0x100 and 3 * n < span):
                fail("%s: BOOT.BIN 0x%X record %d does not fit the PC's music sets" % (row["build"], row["addr"], i))
            out[rec + 4 - lo:rec + 8 - lo] = struct.pack("<I", n)
            mask[rec + 4 - lo:rec + 8 - lo] = [True] * 4
            out[lst - lo:lst - lo + span] = blob[p:p + span]
            mask[lst - lo:lst - lo + span] = [True] * span
    else:
        fail("exe-psp.tsv: unknown rule %s" % rl)
    return lo, bytes(out), mask


def load_recipe(path=RECIPE):
    out = collections.defaultdict(list)
    if not os.path.exists(path):
        return out
    with open(path, encoding="utf-8") as f:
        lines = [l.rstrip("\n") for l in f if not l.startswith("#")]
    if not lines or lines[0].split("\t") != COLS:
        fail("exe-psp.tsv: the column line is not %s" % "\t".join(COLS))
    for l in lines[1:]:
        c = l.split("\t")
        out[c[0]].append({"build": c[0], "rule": c[1], "pc": int(c[2], 16), "pc_end": int(c[3], 16), "file": c[4],
                          "section": None if c[5] == "-" else int(c[5]), "addr": int(c[6], 16), "filled": int(c[7])})
    return out


def fill(disc, bid, owner, rows=None, srcs=None, ranges=None, img=None, say=None):
    """The PSP fills for a PSP build's image (exe_tables.disc_image's call): [(pc,
    bytes, where, disc address)] for the runs of each recipe row's bytes that nothing
    has filled yet. No row for another build. `srcs`: exe_twins.sources as
    {(file, section): (base, bytes)}, if the caller has it.

    `ranges` and `img` (disc_image's [pc, end, how, where, addr] and image so far):
    given, a `twin` row also takes back a byte a `map` segment of ANOTHER file
    placed with another value - a segment that ran past its own data into the
    structure the twin's own overlay holds (D267: BATTLE.EMI#15 over MAGIC226's
    lifts; D268: AREA111's over AREA112's link list). A twin's bytes are BOF3.exe's
    by construction (the recipe keeps no other); a byte that already equals the
    twin's, and every byte of a segment from the twin's own file, keep their
    owner, so no disc value is lost and nothing placed by those bytes moves
    (taking the equal bytes too moved 13 of the PSP's places, measured 2026-10-17).
    `say(f)`: told how far it is, f from 0 to 1 (exe_tables.disc_image's)."""
    say = say or (lambda f: None)
    rows = load_recipe()[bid] if rows is None else rows
    if not rows or _RECIPE_BASE:
        return []
    elf = boot_bin(disc) if bid in PSP else None
    srcs = sources_of(disc) if srcs is None else srcs
    say(0.1)
    rule = id_rule(disc_ids(disc, bid, srcs, elf))
    out = []
    for n, row in enumerate(rows):
        say(0.5 + 0.5 * n / len(rows))
        if row["rule"] == "unwide":
            continue                                  # applied after the fills (unwide)
        lo, raw, mask = build_fill(row, disc, elf, rule, srcs)
        where = "%s%s:%s" % (row["file"], "" if row["section"] is None else "#%d" % row["section"], row["rule"])

        def free(x):
            k = owner[x - DATA_LO]
            if k is None:
                return True
            if ranges is None or img is None or row["rule"] != "twin":
                return False
            r = ranges[k]
            return (r[2] == "map" and r[3].split("#")[0] != row["file"]
                    and img[x - DATA_LO] != raw[x - lo])
        i = 0
        while i < len(raw):
            if not mask[i] or not free(lo + i):
                i += 1
                continue
            j = i
            while j < len(raw) and mask[j] and free(lo + j):
                j += 1
            out.append((lo + i, raw[i:j], where, row["addr"]))
            i = j
    return out


# ------------------------------------------------------------------ recipe

def find_rows(disc, bid, pc, ref_srcs=None):
    """Every fill this build's disc gives, located by the rules above and kept only
    where its bytes equal BOF3.exe's: recipe rows."""
    psp = bid in PSP
    elf = boot_bin(disc) if psp else None
    srcs = sources_of(disc)
    table = disc_ids(disc, bid, srcs, elf)
    rule = id_rule(table)
    print("  %s: %d disc file ids, %d with a PC file id" % (bid, len(table), len(rule)))
    rows = []
    sym = data_symbol("Magic_Rows")
    hv = data_symbol("Effect_HpDamageVariance")
    if psp:
        a, n = find_rows8(elf)
        f8, s8 = "BOOT.BIN", None
    else:
        import tables
        seg = next(r for r in tables.read_map(os.path.join(tables.MAPS, bid + ".tsv"))
                   if r["pc"] <= hv["pc"] < r["pc_end"])
        s8, a, n = find_rows8_psx(srcs, seg["file"])
        f8 = seg["file"]
    rows.append({"build": bid, "rule": "rows8", "pc": sym["pc"], "pc_end": sym["pc"] + 8 * n, "file": f8,
                 "section": s8, "addr": a})
    pcs, ef, es, place, count, stride = event_place(bid)
    eb, eblob = (0, elf.img) if ef == "BOOT.BIN" else srcs[(ef, es)]
    n_files = 1 + max(eblob[place - eb + stride * i + 3] for i in range(count))
    rows.append({"build": bid, "rule": "pairs", "pc": pcs + count * stride, "pc_end": pcs + count * stride + 4 * n_files,
                 "file": ef, "section": es, "addr": place + count * stride})
    lo = hv["pc"] + 2 * hv["count"]                       # the records after the s16 table
    import exe_tables
    targets = sorted({int(t, 16) for a_, k, t in exe_tables.load_layout() if lo <= a_ < lo + 0x100 and k == "data"})
    targets = [t for t in targets if t > lo]          # the records' own words end where the first table starts
    first, last = targets[0], targets[-1]
    span = min(b - a_ for a_, b in zip(targets, targets[1:]) if b - a_ >= 0x10)   # a table's length
    h = hole_segments(bid, first)
    if h:
        f, s, addr, _ = h
        rows.append({"build": bid, "rule": "holes", "pc": first, "pc_end": last + span, "file": f, "section": s,
                     "addr": addr})
    w = wheel_place(elf, pc) if psp else wheel_place_psx(srcs, pc)
    if w:
        rows.append({"build": bid, "rule": "widen%d" % w[5], "pc": w[0], "pc_end": w[1], "file": w[3],
                     "section": w[4], "addr": w[2]})
    for tlo, thi, tfile, _, *extra in TWINS:
        only = extra[0] if extra else None
        nth = extra[1] if len(extra) > 1 else 0
        segs = extra[2] if len(extra) > 2 else ((tlo, thi),)
        fields = extra[3] if len(extra) > 3 else ()
        if only and bid not in only:
            continue
        if tfile == "BOOT.BIN":
            if not psp or nth or len(segs) > 1:
                fail("TWINS 0x%06X: a BOOT.BIN twin is a PSP build's, its copy the one its reader reads (no n-th, no segments)" % tlo)
            a, rd, via = boot_place(elf, pc[tlo - DATA_LO:thi - DATA_LO], tlo)
            if a is None:
                print("  %s twin 0x%06X..0x%06X: BOOT.BIN, %s" % (bid, tlo, thi, rd))
                continue
            print("  %s twin 0x%06X..0x%06X: BOOT.BIN 0x%X, %sread at %s" % (
                bid, tlo, thi, a, "" if via is None else "entry +0x%X of the table 0x%X, " % (via[1], via[0]),
                " ".join("0x%X" % r for r in rd[:4]) + (" ..." if len(rd) > 4 else "")))
            rows.append({"build": bid, "rule": "twin", "pc": tlo, "pc_end": thi, "file": tfile, "section": None,
                         "addr": a})
            continue
        t = twin_place(srcs, pc, tlo, thi, tfile, nth, segs)
        if t:
            for slo, shi in segs:                     # the pieced rule: a recipe row per segment
                rows.append({"build": bid, "rule": "twin", "pc": slo, "pc_end": shi, "file": tfile, "section": t[0],
                             "addr": t[1] + slo - tlo})
            for flo, fhi in fields:                   # the regional rule: the release's own whole fields
                rows.append({"build": bid, "rule": "regional", "pc": flo, "pc_end": fhi, "file": tfile,
                             "section": t[0], "addr": t[1] + flo - tlo})
        else:
            print("  %s twin 0x%06X..0x%06X: not in %s" % (bid, tlo, thi, tfile))
    rows += link_rows(bid, srcs, pc)
    wm = wmrec_place(srcs, pc)
    if wm:
        rows.append({"build": bid, "rule": "wmrec", "pc": WM_RECORDS, "pc_end": WM_RECORDS + WM_COUNT * WM_STRIDE,
                     "file": wm[0], "section": wm[1], "addr": wm[2]})
    else:
        print("  %s wmrec: the world maps' record table not found in ETC/GAME.EMI" % bid)
    fa = records_place(srcs, pc, FA_FILE, FA_RECORDS, FA_COUNT, FA_STRIDE, FA_FIELD, FA_DISC_STRIDE, FA_DISC_FIELD)
    if fa:
        rows.append({"build": bid, "rule": "faerie", "pc": FA_RECORDS, "pc_end": FA_END,
                     "file": fa[0], "section": fa[1], "addr": fa[2]})
    else:
        print("  %s faerie: the faeries' trait records not found in %s" % (bid, FA_FILE))
    fi = fish_place(srcs, pc, psp)
    if fi:
        (ff, fs, fa_), fe = fi
        rows.append({"build": bid, "rule": "fishrec", "pc": FI_RECORDS, "pc_end": FI_RECORDS + FI_COUNT * FI_STRIDE,
                     "file": ff, "section": fs, "addr": fa_})
        rows.append({"build": bid, "rule": "fishpen", "pc": FI_PENS, "pc_end": FI_PENS + 3,
                     "file": ff, "section": fs, "addr": fe})
    else:
        print("  %s fishrec: the fishing banner's line records not found" % bid)
    v = verb_place(srcs, pc) if bid in VERB_BUILDS else None
    if v:
        rows.append({"build": bid, "rule": "verb", "pc": VERB_AT, "pc_end": VERB_AT + 1, "file": VERB_FILE,
                     "section": v[0], "addr": v[1]})
    elif bid in VERB_BUILDS:
        print("  %s verb: set 8 with the 23rd verb not found in %s" % (bid, VERB_FILE))
    tm = twin_place(srcs, pc, TM_TABLE, TM_ANCHOR_END, TM_FILE, 0,
                    ((TM_TABLE, TM_AT), (TM_AT + 1, TM_ANCHOR_END))) if bid in TM_BUILDS else None
    if tm:
        rows.append({"build": bid, "rule": "titlemark", "pc": TM_AT, "pc_end": TM_AT + 1, "file": TM_FILE,
                     "section": tm[0], "addr": tm[1] + TM_AT - TM_TABLE})
    elif bid in TM_BUILDS:
        print("  %s titlemark: Title_Sprites not found in %s" % (bid, TM_FILE))
    if psp:
        ch = records_place(srcs, pc, "ETC/GAME.EMI", CH_RECORDS, CH_COUNT, CH_STRIDE, CH_AREA)
        if ch:
            rows.append({"build": bid, "rule": "cellhk", "pc": CH_RECORDS,
                         "pc_end": CH_RECORDS + CH_COUNT * CH_STRIDE, "file": ch[0], "section": ch[1], "addr": ch[2]})
        else:
            print("  %s cellhk: the cell hooks' record table not found in ETC/GAME.EMI" % bid)
        b = boxxy_place(elf, pc)
        if b is not None:
            rows.append({"build": bid, "rule": "boxxy", "pc": BOX_XY, "pc_end": BOX_XY + BOX_TABLES * BOX_PC_STRIDE,
                         "file": "BOOT.BIN", "section": None, "addr": b})
        else:
            print("  %s boxxy: the dialogue box tables not found in BOOT.BIN" % bid)
        m = msets_place(elf)
        sets = music_sets_layout()
        if m is not None:
            rows.append({"build": bid, "rule": "msets", "pc": min(l for _, l in sets), "pc_end": sets[-1][0] + 8,
                         "file": "BOOT.BIN", "section": None, "addr": m})
        else:
            print("  %s msets: no single run of %d records in BOOT.BIN" % (bid, len(sets)))
        mg, rd = margins_place(elf, pc)
        if mg is not None:
            rows.append({"build": bid, "rule": "margins", "pc": MARGINS, "pc_end": MARGINS + 4 * MARGIN_ENTRIES,
                         "file": "BOOT.BIN", "section": None, "addr": mg})
        else:
            print("  %s margins: Sprite_ScreenMargins not found in BOOT.BIN (%s)" % (bid, rd))
    rows.sort(key=lambda r: r["pc"])
    kept = []
    for r in rows:
        lo_, raw, mask = build_fill(r, disc, elf, rule, srcs)
        bad = [i for i in range(len(raw)) if mask[i] and raw[i] != pc[lo_ + i - DATA_LO]]
        if r["rule"] == "pairs":
            bad = [i for i in bad if not same_song(disc, bid, r, i, pc, srcs, elf)]
        r["filled"] = sum(mask)
        print("  %s %-6s 0x%06X..0x%06X from %s%s 0x%X: %d bytes, %d not BOF3.exe's" % (
            bid, r["rule"], r["pc"], r["pc_end"], r["file"], "" if r["section"] is None else "#%d" % r["section"],
            r["addr"], r["filled"], len(bad)))
        # fishpen: the release's own pens, BOF3.exe's only on a Japanese build; kept by its
        # place (fish_place) beside the fishrec row, whose bytes are BOF3.exe's
        # titlemark: the release's own mark width (D266), BOF3.exe's only on a Japanese disc
        # regional: the release's own fields between a pieced twin's segments (TWINS' eighth field)
        if not bad or r["rule"] in ("titlemark", "regional") or (r["rule"] == "fishpen" and any(k["rule"] == "fishrec" for k in kept)):
            kept.append(r)
    if not psp:
        return kept
    taken = {x for r in kept for x in range(r["pc"], r["pc_end"])}
    psx = psxmap_rows(disc, bid, pc, srcs, taken, ref_srcs)
    for rl, where in (("psxmap", "at %s's places" % PSX_MAP), ("pspmap", "at their own places (%s's segments moved)" % PSX_MAP)):
        rs = [r for r in psx if r["rule"] == rl]
        print("  %s %s: %d runs, %d bytes (%d of them non-zero on the PC) from the PSP's own files %s" % (
            bid, rl, len(rs), sum(r["filled"] for r in rs),
            sum(1 for r in rs for x in range(r["pc"], r["pc_end"]) if pc[x - DATA_LO]), where))
        for r in rs if rl == "pspmap" else ():
            print("  %s pspmap 0x%06X..0x%06X from %s#%s 0x%X" % (bid, r["pc"], r["pc_end"], r["file"], r["section"], r["addr"]))
    rows = kept + psx
    u = unwide_row(bid, pc)
    if u:
        rows.append(u)
    return sorted(rows, key=lambda r: r["pc"])


def same_song(disc, bid, row, i, pc, srcs, elf):
    """Byte i of a pairs row differs from BOF3.exe's in a track word naming a song the disc
    makes the same as the PC's (event_track: byte-identical BGM files). Since 2026-10-21
    event_track writes the highest of such a set, which is the PC's in the one case
    measured (BOSS033, 153), so no row has differed; kept for a disc that ties otherwise."""
    if i % 4 < 2:
        return False
    base, blob = (0, elf.img) if row["file"] == "BOOT.BIN" else srcs[(row["file"], row["section"])]
    f, = struct.unpack_from("<H", blob, row["addr"] - base + 2 * (i // 4))
    want, = struct.unpack_from("<H", pc, row["pc"] + 4 * (i // 4) + 2 - DATA_LO)
    return want in event_track(disc, bid, disc_ids(disc, bid, srcs, elf)[f])[1]


def unwide_bytes(img, owner):
    """UNWIDE applied to an image's placed bytes: [(pc, 2 bytes)], or None when a word
    is not placed."""
    out = []
    for a in UNWIDE:
        if owner[a - DATA_LO] is None or owner[a + 1 - DATA_LO] is None:
            return None
        x, = struct.unpack_from("<h", img, a - DATA_LO)
        out.append((a, struct.pack("<h", x + 32 if x < 160 else x - 32)))
    return out


def unwide_row(bid, pc):
    """The unwide row for a PSP build, written only when the rule gives BOF3.exe's bytes
    from the image the other rules build (psxmap_rows keeps it)."""
    img, owner = _BASE_IMAGE[bid]
    got = unwide_bytes(img, owner)
    if got is None or any(raw != pc[a - DATA_LO:a - DATA_LO + 2] for a, raw in got):
        print("  %s unwide: not BOF3.exe's, no row" % bid)
        return None
    print("  %s unwide: %d side placements back to the 4:3 frame, 0 not BOF3.exe's" % (bid, len(got)))
    return {"build": bid, "rule": "unwide", "pc": UNWIDE[0], "pc_end": UNWIDE[-1] + 2, "file": "-",
            "section": None, "addr": 0, "filled": 2 * len(got)}


def unwide(bid, img, owner, rows=None):
    """A PSP build's image: the PSP's 16:9 re-framing undone (UNWIDE), when the recipe has
    the build's unwide row. [(pc, bytes, where, address)] for exe_tables.disc_image."""
    rows = load_recipe()[bid] if rows is None else rows
    if _RECIPE_BASE or not any(r["rule"] == "unwide" for r in rows):
        return []
    got = unwide_bytes(img, owner)
    if got is None:
        fail("%s: the message box's side placements are not placed; the unwide row does not apply" % bid)
    return [(a, raw, "unwide", 0) for a, raw in got]


def psxmap_rows(disc, bid, pc, srcs, taken, ref_srcs=None):
    """What the PSP build's image leaves unfilled that PSX_MAP's segments (exe_maps,
    exe-places.tsv) place from a file the PSP disc also has: each unfilled run of such
    a segment - not an engine-own byte, not a language range of exe-gaps.tsv, not a
    rule's - read from the PSP's file at the same address, kept only when the whole
    run equals BOF3.exe's and holds a non-zero byte."""
    import exe_tables
    import tables
    import psp_exe as imported      # exe_tables' copy (this file may be running as __main__)
    imported._RECIPE_BASE = True
    try:
        img, owner, _, _, _ = exe_tables.disc_built(disc, bid, exe_tables.load_pointers(),
                                                    exe_tables.load_rebuild_refused()[bid])
    finally:
        imported._RECIPE_BASE = False
    _BASE_IMAGE[bid] = (img, owner)
    skip = set(taken) | exe_tables.own_bytes()
    gaps, _ = exe_tables.load_gaps()
    skip.update(x for lo, hi, how, _, _ in gaps.get(bid, []) if how == "language" for x in range(lo, hi))
    segs = tables.read_map(os.path.join(tables.MAPS, PSX_MAP + ".tsv")) + exe_tables.load_places().get(PSX_MAP, [])
    out = []
    for s in sorted(segs, key=lambda r: r["pc"]):
        if (s["file"], s["section"]) not in srcs:
            continue
        base, blob = srcs[(s["file"], s["section"])]
        ref = ref_srcs.get((s["file"], s["section"])) if ref_srcs else None
        x = s["pc"]
        while x < s["pc_end"]:
            if owner[x - DATA_LO] is not None or x in skip:
                x += 1
                continue
            y = x
            while y < s["pc_end"] and owner[y - DATA_LO] is None and y not in skip:
                y += 1
            want = pc[x - DATA_LO:y - DATA_LO]
            at = s["addr"] + x - s["pc"] - base
            if any(want):
                if blob[at:at + y - x] == want:
                    out.append({"build": bid, "rule": "psxmap", "pc": x, "pc_end": y, "file": s["file"],
                                "section": s["section"], "addr": s["addr"] + x - s["pc"], "filled": y - x})
                elif ref is not None:
                    own = own_place(blob, base, ref[1], s["addr"] + x - s["pc"] - ref[0], want)
                    if own is not None:
                        out.append({"build": bid, "rule": "pspmap", "pc": x, "pc_end": y, "file": s["file"],
                                    "section": s["section"], "addr": own, "filled": y - x})
            x = y
    return out


OWN_CTX = 16                # pspmap: the bytes either side of a run that anchor it


def own_place(blob, base, ref_blob, ref_at, want):
    """pspmap: where this PSP disc's copy of a file holds a run that PSX_MAP's disc holds at
    `ref_at` (an offset into ref_blob, the same file there) when the PSP's file is laid out
    otherwise (PSP-EU's GAME.EMI from 0x1000 earlier on, docs/exe-image-twins-1013.md 3): the
    one place whose bytes are BOF3.exe's run `want` with PSX_MAP's disc's OWN_CTX bytes just
    before it or just after it beside them (a context of at least four distinct values). The
    disc address, or None when no place or more than one has that."""
    n = len(want)
    sides = []
    before = ref_blob[ref_at - OWN_CTX:ref_at] if ref_at >= OWN_CTX else b""
    after = ref_blob[ref_at + n:ref_at + n + OWN_CTX]
    for ctx, off in ((before, OWN_CTX), (after, -n)):
        if len(ctx) == OWN_CTX and len(set(ctx)) >= 4:
            sides.append((ctx, off))
    found = set()
    for ctx, off in sides:
        i = blob.find(ctx)
        while i >= 0:
            c = i + off
            if 0 <= c and blob[c:c + n] == want:
                found.add(c)
            i = blob.find(ctx, i + 1)
    return base + found.pop() if len(found) == 1 else None


def wheel_place(elf, pc):
    """The formation wheel's disc twin in BOOT.BIN: the PC's ten 28-byte entries (a
    16-byte name, three s16 spots) as 20-byte entries (an 8-byte name), found by the
    spots (BOF3.exe's, at recipe time only); the lowest of the copies, which must all
    be equal. (pc, pc_end, address) or None."""
    sym = data_symbol("Equip_SlotIcons")
    lo = sym["pc"] + 0x50
    n = 10
    spots = [pc[lo + 28 * i + 16 - DATA_LO:lo + 28 * i + 28 - DATA_LO] for i in range(n)]
    dlo, dhi = elf.span(".data")
    hits = []
    a = elf.img.find(spots[0], dlo, dhi)
    while a >= 0:
        if all(elf.img[a + 20 * i:a + 20 * i + 12] == spots[i] for i in range(n)):
            hits.append(a - 8)
        a = elf.img.find(spots[0], a + 1, dhi)
    if not hits:
        return None
    if len({elf.img[h:h + 20 * n] for h in hits}) != 1:
        fail("BOOT.BIN's copies of the formation wheel differ")
    return lo, lo + 28 * n, hits[0], "BOOT.BIN", None, 8


def wheel_place_psx(srcs, pc):
    """The formation wheel on a PSX disc: as wheel_place, in the EMIs (each menu
    overlay carries a copy, found by BOF3.exe's spots at recipe time); the first in
    path order, all copies' spots equal. (pc, pc_end, address, file, section) or None."""
    sym = data_symbol("Equip_SlotIcons")
    lo = sym["pc"] + 0x50
    n = 10
    spots = [pc[lo + 28 * i + 16 - DATA_LO:lo + 28 * i + 28 - DATA_LO] for i in range(n)]
    hits = []
    for (f, s), (base, blob) in sorted(srcs.items(), key=lambda kv: (kv[0][0], kv[0][1] or 0)):
        a = blob.find(spots[0])
        while a >= 0:
            for k in (8, 10, 12):                         # the disc's name width (the stride less the spots)
                if a >= k and all(blob[a + (k + 12) * i:a + (k + 12) * i + 12] == spots[i] for i in range(n)):
                    hits.append((f, s, base + a - k, k))
            a = blob.find(spots[0], a + 1)
    if not hits:
        return None
    f, s, addr, k = hits[0]
    return lo, lo + 28 * n, addr, f, s, k


@functools.lru_cache(None)
def music_sets_layout():
    """[(record address, its list's address)] for Area_ZoneTrack's records: the layout's
    data pointer words at MUSIC_SETS + 8 i, as long as they run (recipes/exe-layout.tsv)."""
    import exe_tables
    words = {a: int(t, 16) for a, k, t in exe_tables.load_layout() if k == "data"}
    out, a = [], MUSIC_SETS
    while a in words:
        out.append((a, words[a]))
        a += 8
    if not out:
        fail("exe-layout.tsv has no pointer word at the music sets 0x%X" % MUSIC_SETS)
    return out


def msets_place(elf):
    """BOOT.BIN's music-set records, by its relocations: the one run in .data of as many
    8-byte records as the PC's whose +0 word is relocated and points before the run,
    rising, and whose +4 word is a count 1..255 that fits before the next list. The
    address or None."""
    n = len(music_sets_layout())
    dlo, dhi = elf.span(".data")
    dp = elf.data_pointers
    hits = []
    for a in range(dlo, dhi - 8 * n, 4):
        if not all(a + 8 * i in dp for i in range(n)):
            continue
        rec = [struct.unpack_from("<II", elf.img, a + 8 * i) for i in range(n)]
        if all(1 <= c < 0x100 for _, c in rec) and all(dlo <= p < a for p, _ in rec) \
                and all(rec[i][0] + 3 * rec[i][1] <= rec[i + 1][0] for i in range(n - 1)) \
                and rec[-1][0] + 3 * rec[-1][1] <= a:
            hits.append(a)
    if len(hits) != 1:
        return None
    return hits[0]


def boxxy_place(elf, pc):
    """BOOT.BIN's dialogue box tables: the one place in .data where both tables' entries
    0..2 are the PC's pairs as s16, 0x1C apart. The address or None."""
    keys = [b"".join(struct.pack("<hh", pc[BOX_XY + BOX_PC_STRIDE * t + 2 * e - DATA_LO],
                                 pc[BOX_XY + BOX_PC_STRIDE * t + 2 * e + 1 - DATA_LO]) for e in range(3))
            for t in range(BOX_TABLES)]
    dlo, dhi = elf.span(".data")
    hits = []
    a = elf.img.find(keys[0], dlo, dhi)
    while a >= 0:
        if elf.img[a + BOX_PSP_STRIDE:a + BOX_PSP_STRIDE + len(keys[1])] == keys[1]:
            hits.append(a)
        a = elf.img.find(keys[0], a + 1, dhi)
    return hits[0] if len(hits) == 1 else None


AREA_COUNT, LINK_PTR, LINK_LAST, LINK_SIZE = 200, 0x20, 0x30, 12


def link_rows(bid, srcs, pc):
    """`twin` rows for the areas' link lists (Area_LinkAt, area_entry.cpp: the descriptor's
    +0x20 list of 12-byte records, +0x30 the last index), each the first copy of the PC's
    list in the area's own overlay AREAnnn.EMI. The descriptors, pointers and counts are
    BOF3.exe's addresses and counts; the bytes are the disc's. Only lists the disc carries."""
    def word(a):
        return struct.unpack_from("<I", pc, a - DATA_LO)[0]
    files = {}
    for f, _s in srcs:
        m = re.search(r"AREA(\d{3})\.EMI$", f)
        if m:
            files.setdefault(int(m.group(1)), f)
    out = []
    descriptors = data_symbol("Area_Descriptors")["pc"]
    for area in range(AREA_COUNT):
        d = word(descriptors + 4 * area)
        if not DATA_LO <= d < DATA_HI or area not in files:
            continue
        lp = word(d + LINK_PTR)
        n = pc[d + LINK_LAST - DATA_LO] + 1
        if not DATA_LO <= lp < DATA_HI or lp + LINK_SIZE * n > DATA_HI:
            continue
        t = twin_place(srcs, pc, lp, lp + LINK_SIZE * n, files[area])
        if t:
            out.append({"build": bid, "rule": "twin", "pc": lp, "pc_end": lp + LINK_SIZE * n, "file": files[area],
                        "section": t[0], "addr": t[1]})
    return out


def wmrec_place(srcs, pc):
    """The disc's world-map record table in ETC/GAME.EMI: the place whose eleven 0x1C-byte
    records hold BOF3.exe's area words at +0x18 (found by them, at recipe time). (file,
    section, address of record 0) or None."""
    return records_place(srcs, pc, "ETC/GAME.EMI", WM_RECORDS, WM_COUNT, WM_STRIDE, WM_AREA)


def records_place(srcs, pc, file, records, count, stride, field, disc_stride=None, disc_field=None):
    """The disc's copy of a PC record table in `file`: the first place whose `count`
    records of `stride` bytes hold BOF3.exe's 4-byte words at +`field` (wmrec, cellhk) -
    or, where the disc's records have another shape (faerie), whose records of
    `disc_stride` bytes hold them at +`disc_field`. (file, section, address of record 0)
    or None."""
    ds = stride if disc_stride is None else disc_stride
    df = field if disc_field is None else disc_field
    want = [pc[records + stride * i + field - DATA_LO:records + stride * i + field + 4 - DATA_LO]
            for i in range(count)]
    for (f, s), (base, blob) in sorted(srcs.items(), key=lambda kv: (kv[0][0], kv[0][1] or 0)):
        if f != file:
            continue
        a = blob.find(want[0])
        while a >= 0:
            if all(blob[a + ds * i:a + ds * i + 4] == want[i] for i in range(count)):
                return f, s, base + a - df
            a = blob.find(want[0], a + 1)
    return None


def verb_place(srcs, pc):
    """VERB_FILE's copy of Menu_ButtonSets whose sets 0..7 are BOF3.exe's and whose set 8
    is (2, 0x14, VERB_WEST): (section, the disc address of set 8's second verb) or None."""
    sets = pc[VERB_SETS - DATA_LO:VERB_SETS + 5 * VERB_SET - DATA_LO]
    head = pc[VERB_AT - VERB_SLOT - DATA_LO:VERB_AT - DATA_LO]
    for (f, s), (base, blob) in sorted(srcs.items(), key=lambda kv: (kv[0][0], kv[0][1] or 0)):
        if f != VERB_FILE:
            continue
        a = blob.find(sets)
        while a >= 0:
            b = a + len(sets)
            if blob[b:b + VERB_SLOT] == head and blob[b + VERB_SLOT] == VERB_WEST:
                return s, base + b + VERB_SLOT
            a = blob.find(sets, a + 1)
    return None


def fish_place(srcs, pc, psp):
    """The fishing module's line records and label entries: ((file, section, address of
    record 0), the address of entry 0) or None. The records are found by BOF3.exe's four
    bytes at +4 of each (records_place, the disc's at +8 of 12); the entries are the nine
    bytes right after record 12, and the place is kept only when BOF3.exe's row table
    follows them within the 12 bytes the disc leaves (12 on a PSX disc, 9 in BOOT.BIN)."""
    file = "BOOT.BIN" if psp else FI_FILE_PSX
    got = records_place(srcs, pc, file, FI_RECORDS, FI_COUNT, FI_STRIDE, FI_FIELD, FI_DISC_STRIDE, FI_DISC_FIELD)
    if got is None:
        return None
    base, blob = srcs[(got[0], got[1])]
    entries = got[2] + FI_COUNT * FI_DISC_STRIDE
    rows = pc[FI_ROWS - DATA_LO:FI_ROWS + FI_ROWS_LEN - DATA_LO]
    if not any(blob[entries - base + g:entries - base + g + FI_ROWS_LEN] == rows for g in range(3 * FI_ENTRY, 13)):
        return None
    return got, entries


def faerie_records(n):
    """How many trait records' stats a faerie row of n bytes from FA_RECORDS covers."""
    return (n - FA_FIELD - 4) // FA_STRIDE + 1 if n >= FA_FIELD + 4 else 0


def twin_place(srcs, pc, lo, hi, file, nth=0, segs=None):
    """The nth (0: the first) copy of BOF3.exe's [lo, hi) in `file`'s sections, in
    section and address order: (section, disc address of lo) or None.

    `segs` (the pieced rule, docs/install-gap-twins.md 2): sub-ranges of [lo, hi); a copy
    is then a place where every segment holds BOF3.exe's bytes at one displacement from
    lo - the bytes between them are the disc's own and are not compared. Found by the
    longest segment's copies, each checked for the rest in the same section."""
    segs = segs or ((lo, hi),)
    key_lo, key_hi = max(segs, key=lambda s: s[1] - s[0])
    nd = pc[key_lo - DATA_LO:key_hi - DATA_LO]
    for (f, s), (base, blob) in sorted(srcs.items(), key=lambda kv: (kv[0][0], kv[0][1] or 0)):
        if f == file:
            at = blob.find(nd)
            while at >= 0:
                a = at - (key_lo - lo)               # lo's offset in the section
                if a >= 0 and all(blob[a + s0 - lo:a + s1 - lo] == pc[s0 - DATA_LO:s1 - DATA_LO] for s0, s1 in segs):
                    if nth == 0:
                        return s, base + a
                    nth -= 1
                at = blob.find(nd, at + 1)
    return None


@functools.lru_cache(None)
def _data_starts():
    with open(os.path.join(ROOT, "symbols.toml"), "rb") as f:
        return sorted(e["pc"] for e in tomllib.load(f)["data"])


@functools.lru_cache(None)
def _layout_pointers():
    import exe_tables
    return frozenset(a for a, k, _ in exe_tables.load_layout() if k in ("code", "data", "rdata", "bss"))


@functools.lru_cache(None)
def _layout_data_targets():
    """{PC pointer word: its target} for the layout's `data` words (recipes/exe-layout.tsv)."""
    import exe_tables
    return {a: int(t, 16) for a, k, t in exe_tables.load_layout() if k == "data"}


def pc_tables_to(lo):
    """The PC's pointer tables with an entry naming `lo`: [(table, the entry's offset, the
    offsets of the table's pointer words)], a table being the symbols.toml symbol that
    holds the entry, to the next symbol's start, and its pointer words the layout's."""
    starts, tg = _data_starts(), _layout_data_targets()
    out = []
    for w in sorted(x for x, t in tg.items() if t == lo):
        i = bisect.bisect_right(starts, w) - 1
        if i < 0:
            continue
        t0, t1 = starts[i], starts[i + 1] if i + 1 < len(starts) else DATA_HI
        out.append((t0, w - t0, frozenset(x - t0 for x in tg if t0 <= x < t1)))
    return out


def table_hits(elf, a, k, offs):
    """BOOT.BIN's tables whose entry at offset `k` is a relocated word naming `a`, whose
    relocated words sit at exactly the PC table's pointer-word offsets `offs` (over the PC
    table's span to its last pointer word: a null where the PC has a null), and which a
    .text relocated pair reads into: [(table, readers)]."""
    span = max(offs) + 4
    out = []
    for w in sorted(x for x in elf.pointer_words if elf.word(x) == a):
        t = w - k
        if {o for o in range(0, span, 4) if t + o in elf.pointer_words} != set(offs):
            continue
        rd = elf.readers(t, t + span)
        if rd:
            out.append((t, rd))
    return out


def boot_place(elf, want, lo, tables=None):
    """BOOT.BIN's copy of `want` (BOF3.exe's bytes from `lo`) that the PSP's code reads:
    among the copies in .rodata and .data, those a .text relocation pair reads into
    (Elf.readers) and whose place agrees with the PC's pointer words before `lo` in its
    symbols.toml symbol (each a relocated word in the copy's place too).

    When no copy is read so, a copy reached through a relocated pointer table
    (docs/install-gap-twins.md 6.1, Char_TraitLists' list 1): the PC has a table of the
    layout's data words with an entry naming `lo` (pc_tables_to, or `tables` given), and
    BOOT.BIN a table a relocated pair reads into whose same entry is a relocated word naming
    the copy and whose relocated words line up with the PC table's pointer words
    (table_hits). The entry names `lo` itself, so the words before `lo` in its symbol are
    not asked for (they are another table's, ConfigMenu_Steps' there).

    (address, readers, (table, entry offset) or None) for exactly one such copy, else
    (None, why, None)."""
    starts = _data_starts()
    i = bisect.bisect_right(starts, lo) - 1
    sym = starts[i] if i >= 0 else lo
    ptrs = [x for x in range(sym, lo) if x in _layout_pointers()]
    copies, hits = [], []
    for sec in (".rodata", ".data"):
        s0, s1 = elf.span(sec)
        a = elf.img.find(want, s0, s1)
        while a >= 0:
            copies.append(a)
            rd = elf.readers(a, a + len(want))
            if rd and all(a - (lo - x) in elf.pointer_words for x in ptrs):
                hits.append((a, rd, None))
            a = elf.img.find(want, a + 1, s1)
    why = "%d copies, %d read by a relocated pair with the symbol's pointer words in place" % (len(copies), len(hits))
    if len(hits) > 1 and sym == lo:
        # a run that starts at its symbol is read at its first byte (the PC's operand names
        # the symbol itself): of several copies read, the one a pair forms the address of
        # (LinkedObjectD_Amounts on PSP-EU, whose other copy a pair reads one byte in;
        # docs/exe-gap-round.md section 4, PL)
        first = [h for h in hits if h[0] in elf.text_refs]
        if len(first) == 1:
            return first[0]
        why += ", %d of them at their first byte" % len(first)
    if not hits:
        tabs = pc_tables_to(lo) if tables is None else tables
        for a in copies:
            for _, k, offs in tabs:
                hits += [(a, rd, (t, k)) for t, rd in table_hits(elf, a, k, offs)]
        why += "; %d through a relocated table lined up with the PC's %s" % (
            len(hits), ", ".join("0x%06X+0x%X" % (t0, k) for t0, k, _ in tabs) or "(no PC table names it)")
    if len(hits) == 1:
        return hits[0]
    return None, why, None


class _FakeElf(Elf):
    """check()'s synthetic BOOT.BIN: an image, its sections, relocated words and pairs."""

    def __init__(self, img, sections, pointer_words, refs):
        self.img, self.sections = bytes(img), sections
        self.__dict__["pointer_words"] = frozenset(pointer_words)
        self.__dict__["text_refs"] = refs


def table_selftest():
    """boot_place's table route on a synthetic BOOT.BIN: the lined-up table is accepted;
    near misses (the table unread, one entry a null where the PC's is a pointer, an extra
    relocated word where the PC's is a null, the entry naming another copy) refused.
    Returns the problems."""
    want, lo = b"\x01\x02\x03\x04\x0e", 0x667518          # five bytes; the place is synthetic
    offs = frozenset((4, 8, 0x10))                       # the PC table's pointer words
    tables = [(0x667548, 4, offs)]
    img = bytearray(0x400)
    data = (0x100, 0x300)
    copy, other, t = 0x140, 0x180, 0x200
    img[copy:copy + 5] = img[other:other + 5] = want
    for o, v in ((4, copy), (8, 0x150), (0x10, 0x160)):
        struct.pack_into("<I", img, t + o, v)

    def case(pw, refs, image=img):
        e = _FakeElf(image, {".rodata": (0, 0), ".data": (data[0], data[1] - data[0])}, pw, refs)
        return boot_place(e, want, lo, tables)[0]

    good = {t + 4, t + 8, t + 0x10}
    errs = []
    if case(good, {t: [0x40]}) != copy:
        errs.append("table_selftest: the lined-up table is not accepted")
    if case(good, {}) is not None:
        errs.append("table_selftest: an unread table is accepted")
    if case(good - {t + 0x10}, {t: [0x40]}) is not None:
        errs.append("table_selftest: a table with a null where the PC has a pointer is accepted")
    if case(good | {t + 0xC}, {t: [0x40]}) is not None:
        errs.append("table_selftest: a table with a pointer where the PC has a null is accepted")
    moved = bytearray(img)                           # the entry names no copy; a later one does
    struct.pack_into("<I", moved, t + 4, 0x170)
    struct.pack_into("<I", moved, t + 0x14, copy)
    if case(good | {t + 0x14}, {t: [0x40]}, moved) is not None:
        errs.append("table_selftest: a copy named at another entry is accepted")
    twice = bytearray(img)                           # two lined-up tables name the copy
    for o, v in ((4, copy), (8, 0x150), (0x10, 0x160)):
        struct.pack_into("<I", twice, t + 0x80 + o, v)
    if case(good | {t + 0x84, t + 0x88, t + 0x90}, {t: [0x40], t + 0x80: [0x48]}, twice) is not None:
        errs.append("table_selftest: a copy two tables name is accepted")
    return errs


def margins_place(elf, pc):
    """BOOT.BIN's Sprite_ScreenMargins: BOF3.exe's bytes with each x margin MARGIN_UNWIDE
    wider, at the one place boot_place accepts. (address, readers) or (None, why)."""
    want = bytearray(pc[MARGINS - DATA_LO:MARGINS + 4 * MARGIN_ENTRIES - DATA_LO])
    for e in range(MARGIN_ENTRIES):
        for k in MARGIN_X:
            want[4 * e + k] += MARGIN_UNWIDE
    return boot_place(elf, bytes(want), MARGINS)[:2]


def write_recipe(rows):
    lines = ["# recipes/exe-psp.tsv - GENERATED by `tools/psp_exe.py recipe`; do not edit.",
             "# The game values a disc carries in another shape than BOF3.exe's (docs/psp-image.md,",
             "# docs/disc-gap-fills.md): per disc build (PSX and PSP), the PC range [pc, pc_end) a rule fills",
             "# from `file` (BOOT.BIN or an EMI and its section) at `addr` - rows8 (Magic_Rows' file ids),",
             "# pairs (EventBattle_Records' (file, track) pairs), holes (Effect_HpDamageVariance's set-file tables),",
             "# widen<k> (the formation wheel's spots, the disc's name k bytes), psxmap (a PSP disc's own EMI",
             "# at the PSX-JP map's place; pspmap: the same segment at this disc's own place), twin (a short run verbatim in its reader's overlay, psp_exe.TWINS),",
             "# msets (the zone music sets from BOOT.BIN's packed lists), faerie (the faeries' stats from",
             "# COMMU00's 9-byte records), verb (set 8's Western 23rd verb as the port's Quit), fishrec and",
             "# fishpen (the fishing banner's line records and the release's own label pens, D313), margins",
             "# (Sprite_ScreenMargins from BOOT.BIN, the PSP's x margins less its 32 columns), titlemark (the",
             "# Western title mark's width, the disc's own, D266), regional (a release's own whole field between",
             "# a pieced twin's segments, psp_exe.TWINS' eighth field) - and how",
             "# many bytes it fills.",
             "# A row is written only when every",
             "# byte equals BOF3.exe's, but a fishpen row (each release's own pens), a titlemark row, a regional row and a pairs track",
             "# naming a song the disc makes the same (byte-identical BGM files).",
             "# Addresses and counts only (CLAUDE.md rule 1).",
             "\t".join(COLS)]
    for r in rows:
        lines.append("%s\t%s\t0x%06X\t0x%06X\t%s\t%s\t0x%08X\t%d" % (
            r["build"], r["rule"], r["pc"], r["pc_end"], r["file"], "-" if r["section"] is None else r["section"],
            r["addr"], r["filled"]))
    with open(RECIPE, "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def cmd_recipe(a):
    import exe_tables
    pc, _ = exe_tables.pc_data(os.path.join(a.game, "BOF3.exe"))
    rows = []
    discs = exe_tables.discs(a.disc)
    ref = dict(discs).get(PSX_MAP)
    if ref is None and any(bid in PSP for bid, _ in discs):
        fail("recipe: a PSP build's pspmap rows are found through the %s disc's own bytes; give it too" % PSX_MAP)
    ref_srcs = sources_of(ref) if ref is not None else None
    for bid, disc in discs:
        rows += find_rows(disc, bid, pc, ref_srcs if bid in PSP else None)
    write_recipe(rows)
    print("-> %s: %d rows" % (os.path.relpath(RECIPE, ROOT), len(rows)))


# ------------------------------------------------------------------ measure / beside

def cmd_measure(a):
    """The PSP-built images against PSX-JP's, class by class: recipes/exe-gaps.tsv's
    rows (the ranges and bytes per class, and those only one side has), and the
    placed bytes that differ from BOF3.exe's, by symbol (exe_tables.disc_built)."""
    import exe_tables
    out = os.path.abspath(a.out)
    if out.startswith(ROOT + os.sep) and not out.startswith(os.path.join(ROOT, "analysis") + os.sep):
        fail("--out inside the repository must be under analysis/ (gitignored)")
    os.makedirs(out, exist_ok=True)
    pc, _ = exe_tables.pc_data(os.path.join(a.game, "BOF3.exe"))
    gaps, _ = exe_tables.load_gaps()
    syms = exe_tables.data_symbols()
    cover = {}
    for bid in gaps:
        cover[bid] = {x: (how, kind) for lo, hi, how, kind, _ in gaps[bid] for x in range(lo, hi)}
    report = {}
    pointers = exe_tables.load_pointers()
    refused = exe_tables.load_rebuild_refused()
    for bid, disc in exe_tables.discs(a.disc):
        img, owner, ranges, _, _ = exe_tables.disc_built(disc, bid, pointers, refused[bid])
        by_class = collections.Counter()
        for lo, hi, how, kind, _ in gaps[bid]:
            by_class["%s/%s ranges" % (how, kind)] += 1
            by_class["%s/%s bytes" % (how, kind)] += hi - lo
        differ = collections.defaultdict(collections.Counter)
        for i in range(len(pc)):
            if owner[i] is not None and img[i] != pc[i]:
                name, _ = exe_tables.symbol_at(syms, DATA_LO + i)
                differ[name][ranges[owner[i]][2]] += 1
        rep = {"gaps": dict(by_class), "placed_differ": {k: dict(v) for k, v in differ.items()},
               "identical": sum(x == y for x, y in zip(img, pc)),
               "filled_by_psp": sum(r[1] - r[0] for r in ranges if r[2] == "place" and ":" in r[3])}
        if bid != "psx-jp" and "psx-jp" in cover:
            only = collections.Counter()
            gone = collections.Counter()
            for x, c in cover[bid].items():
                if x not in cover["psx-jp"]:
                    only["/".join(c)] += 1
            for x, c in cover["psx-jp"].items():
                if x not in cover[bid]:
                    gone["/".join(c)] += 1
            rep["bytes in a row here, not on psx-jp"] = dict(only)
            rep["bytes in a row on psx-jp, not here"] = dict(gone)
        report[bid] = rep
        print("== %s: %d of %d bytes identical; placed and differing, by symbol:" % (bid, rep["identical"], len(pc)))
        for name, c in sorted(differ.items(), key=lambda kv: -sum(kv[1].values())):
            print("     %-34s %s" % (name, dict(c)))
    with open(os.path.join(out, "psp_measure.json"), "w") as f:
        json.dump(report, f, indent=1)
    print("-> %s" % out)


def cmd_beside(a):
    """A PSX-built image with the PSP disc's fills laid over what it leaves unfilled:
    the bytes they would fill, equal to BOF3.exe's or not. Reports only: a PSX-only
    cache is not changed (the gaps are the owner's open call)."""
    import exe_tables
    pc, _ = exe_tables.pc_data(os.path.join(a.game, "BOF3.exe"))
    pointers = exe_tables.load_pointers()
    refused = exe_tables.load_rebuild_refused()
    ds = exe_tables.discs(a.disc)
    psp = [(b, d) for b, d in ds if b in PSP]
    psx = [(b, d) for b, d in ds if b not in PSP]
    if not psp or not psx:
        fail("beside wants a PSX disc and a PSP disc")
    pbid, pdisc = psp[0]
    rows = load_recipe()[pbid]
    for bid, disc in psx:
        img, owner, ranges, _, _ = exe_tables.disc_built(disc, bid, pointers, refused[bid])
        gaps, _ = exe_tables.load_gaps()
        gap = {x for lo, hi, how, _, _ in gaps[bid] if how == "gap" for x in range(lo, hi)}
        c = collections.Counter()
        for lo, raw, where, _ in fill(pdisc, pbid, owner, rows):
            for i, v in enumerate(raw):
                x = lo + i
                c[where.split(":")[1], "equal" if v == pc[x - DATA_LO] else "differ",
                  "gap" if x in gap else "none"] += 1
        print("== %s beside %s:" % (bid, pbid))
        for k, v in sorted(c.items()):
            print("     %-7s %-6s in a %-4s range: %5d bytes" % (k[0], k[1], k[2], v))


# ------------------------------------------------------------------ the manifest

def manifest_build(exe):
    """The manifest's [build] keys this module owns (docs/psp-only-round.md 4, the
    contract with LT): `exe_tables_from`, the build base/exe/ was made from - pc-zh,
    a PSX build, or a PSP build (whose image carries the PSP's tables: roster index
    6's level table, consumable 87, and recipes/exe-psp.tsv's fills).
    The line goes inside the one [build] table psp_standins.manifest_lines opens;
    `exe` is importer.cmd_build's (build, sha256), or None when no base/exe/ was made."""
    return ['exe_tables_from = "%s"' % exe[0]] if exe else []


# ------------------------------------------------------------------ check

def check():
    """The recipe alone: its columns and rules, each row inside .data, in order per
    build, of a PSP build, sized as its rule wants, and clear of every pointer word."""
    import exe_tables
    errs = []
    for tlo, thi, tfile, _, *extra in TWINS:            # a pieced row's segments: inside, in order, apart
        segs = extra[2] if len(extra) > 2 else ((tlo, thi),)
        if not (DATA_LO <= tlo < thi <= DATA_HI) or not segs or any(
                not (tlo <= s0 < s1 <= thi) for s0, s1 in segs) or any(
                a[1] > b[0] for a, b in zip(segs, segs[1:])):
            errs.append("TWINS 0x%06X..0x%06X %s: a segment outside the run, empty or out of order" % (tlo, thi, tfile))
        fields = extra[3] if len(extra) > 3 else ()      # the regional fields: inside, between the segments
        if fields and (len(segs) < 2 or any(not (tlo <= f0 < f1 <= thi) for f0, f1 in fields) or any(
                f0 < s1 and s0 < f1 for f0, f1 in fields for s0, s1 in segs)):
            errs.append("TWINS 0x%06X..0x%06X %s: a regional field outside the run or over a segment" % (tlo, thi, tfile))
    errs += table_selftest()
    rows = load_recipe()
    ptr = set()
    for p, n, _ in exe_tables.load_pointers():
        ptr.update(range(p, p + 4 * n))
    for bid, rs in rows.items():
        if bid not in exe_tables.ORDER:
            errs.append("exe-psp.tsv: rows for %s, not a disc build" % bid)
        last = DATA_LO
        for r in rs:
            n = r["pc_end"] - r["pc"]
            if r["rule"] not in RULES or not (DATA_LO <= r["pc"] < r["pc_end"] <= DATA_HI) or r["pc"] < last:
                errs.append("exe-psp.tsv: %s 0x%06X: unknown rule, outside .data or out of order" % (bid, r["pc"]))
            last = r["pc_end"]
            if n % {"rows8": 8, "pairs": 4, "holes": 2, "widen8": 28, "widen10": 28}.get(r["rule"], 1):
                errs.append("exe-psp.tsv: %s 0x%06X: %d bytes do not fit %s" % (bid, r["pc"], n, r["rule"]))
            want = {"rows8": n // 2, "pairs": n, "holes": n, "widen8": 12 * n // 28, "widen10": 12 * n // 28, "psxmap": n, "pspmap": n, "twin": n, "wmrec": 4 * n // WM_STRIDE, "cellhk": 4 * n // CH_STRIDE, "faerie": 4 * faerie_records(n), "boxxy": 2 * BOX_ENTRIES * BOX_TABLES, "verb": n,
                    "fishrec": 4 * FI_COUNT, "fishpen": 3, "margins": n, "titlemark": 1}.get(r["rule"])
            if r["rule"] == "unwide" and (bid not in PSP or r["pc"] != UNWIDE[0] or r["filled"] != 2 * len(UNWIDE)):
                errs.append("exe-psp.tsv: %s 0x%06X: an unwide row off the rule" % (bid, r["pc"]))
            if want is not None and r["filled"] != want:
                errs.append("exe-psp.tsv: %s 0x%06X: %d bytes filled, the rule fills %d" % (bid, r["pc"], r["filled"], want))
            if r["rule"] == "cellhk" and (bid not in PSP or r["pc"] != CH_RECORDS):
                errs.append("exe-psp.tsv: %s 0x%06X: a cellhk row off the rule" % (bid, r["pc"]))
            if r["rule"] == "verb" and (bid not in VERB_BUILDS
                                        or (r["pc"], r["pc_end"], r["file"]) != (VERB_AT, VERB_AT + 1, VERB_FILE)):
                errs.append("exe-psp.tsv: %s 0x%06X: a verb row off the rule" % (bid, r["pc"]))
            if r["rule"] == "titlemark" and (bid not in TM_BUILDS
                                             or (r["pc"], r["pc_end"], r["file"]) != (TM_AT, TM_AT + 1, TM_FILE)):
                errs.append("exe-psp.tsv: %s 0x%06X: a titlemark row off the rule" % (bid, r["pc"]))
            if r["rule"] == "margins" and (bid not in PSP or (r["pc"], r["pc_end"], r["file"])
                                           != (MARGINS, MARGINS + 4 * MARGIN_ENTRIES, "BOOT.BIN")):
                errs.append("exe-psp.tsv: %s 0x%06X: a margins row off the rule" % (bid, r["pc"]))
            if r["rule"] == "twin" and r["file"] == "BOOT.BIN" and bid not in PSP:
                errs.append("exe-psp.tsv: %s 0x%06X: a BOOT.BIN twin on a PSX build" % (bid, r["pc"]))
            if r["rule"] == "faerie" and (r["pc"], r["pc_end"], r["file"]) != (FA_RECORDS, FA_END, FA_FILE):
                errs.append("exe-psp.tsv: %s 0x%06X: a faerie row off the rule" % (bid, r["pc"]))
            if r["rule"] == "fishrec" and (r["pc"], r["pc_end"]) != (FI_RECORDS, FI_RECORDS + FI_COUNT * FI_STRIDE):
                errs.append("exe-psp.tsv: %s 0x%06X: a fishrec row off the rule" % (bid, r["pc"]))
            if r["rule"] == "fishpen" and ((r["pc"], r["pc_end"]) != (FI_PENS, FI_PENS + 3)
                                           or not any(q["rule"] == "fishrec" and q["file"] == r["file"] for q in rs)):
                errs.append("exe-psp.tsv: %s 0x%06X: a fishpen row off the rule, or without its fishrec row" % (bid, r["pc"]))
            if r["rule"] not in ("rows8", "msets", "wmrec", "cellhk", "fishrec") and any(x in ptr for x in range(r["pc"], r["pc_end"])):
                errs.append("exe-psp.tsv: %s 0x%06X: over a pointer word" % (bid, r["pc"]))
    try:
        ids, null = pc_file_ids()
        if not ids:
            errs.append("no PC file ids")
    except SystemExit as e:
        errs.append(str(e))
    return errs


def cmd_check(a):
    errs = check()
    for e in errs:
        print(e)
    print("psp_exe check: %s" % ("%d problems" % len(errs) if errs else "OK"))
    return 1 if errs else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("recipe")
    p.add_argument("--game", required=True, help="the directory holding BOF3.exe")
    p.add_argument("--disc", action="append", required=True)
    p.set_defaults(fn=cmd_recipe)
    p = sub.add_parser("measure")
    p.add_argument("--game", required=True)
    p.add_argument("--disc", action="append", required=True)
    p.add_argument("--out", required=True)
    p.set_defaults(fn=cmd_measure)
    p = sub.add_parser("beside")
    p.add_argument("--game", required=True)
    p.add_argument("--disc", action="append", required=True)
    p.set_defaults(fn=cmd_beside)
    sub.add_parser("check").set_defaults(fn=cmd_check)
    a = ap.parse_args()
    return a.fn(a)


if __name__ == "__main__":
    sys.exit(main())
