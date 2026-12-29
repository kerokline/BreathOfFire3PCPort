// DIVERGENCE DIV-0064: the short labels from a language overlay.
//
// Five groups of NUL-padded slots in BOF3.exe's .data, each of which the US
// disc carries beside bytes the PC still has (read 2026-09-29,
// docs/dialogue-localisation.md section 8):
//
//   1  the status words, 2 x 8 at 0x66A0E8 - drawn by Text_DrawSmall after the
//      level in a member's panel (Menu_DrawMemberStatus, PartyForm_DrawReserve
//      and two more), their addresses immediates in the code;
//   2  the menu's stats, 4 x 8 at 0x66A0F8 - Text_DrawAt, immediates too;
//   3  the item types, 0x66A120: four slots of 8 and one of 12, behind the
//      pointer table 0x663970 and its copies 0x663994, 0x66AF10, 0x66B58C,
//      0x66B5C4 - the item lists' titles;
//   4  the skill types, 5 x 8 at 0x66A200 behind 0x663984 and its copy
//      0x66B5A0, the fifth behind 0x66B5B0 alone - the skill lists' titles;
//   5  the battle's stats, 4 x 8 at 0x669CF0 behind 0x64AE08;
//   6  the camp's master list (2026-10-07; src/game/rest_2h.cpp's
//      MasterWin_DrawList): its title, 8 bytes at 0x66A1F0, and the mark
//      beside a completed master, 4 bytes at 0x66A2D8 - shipped as the one
//      byte `t`, whose single-byte slot of the shipped font holds a star,
//      which the overlay's repaint of that slot made a lowercase t (the
//      owner's cross, 2026-10-06); the disc's own strings (MSTR and its
//      star, SHOP.EMI), both immediates in the code;
//   7  the sort menus (the owner's sortScreens route, 2026-10-07): eleven
//      slots of 8 or 12 from 0x66A170 behind the pointer table 0x66B12C,
//      the AP pair behind 0x66B374 too - the item sort's title and choices,
//      the equipment sort's, the ability sort's (START.EMI); nothing but
//      the tables reaches them, so repointed as groups 3 and 4 are: the
//      French PC elevé and Défense and the German AP niedr are over 8;
//   8  the camp's Skill Notes sort: its title 0x66A1DC and first choice
//      0x66A1E4 behind 0x66B36C (SHOP.EMI);
//   9  the Skill Ink count's label, 8 bytes at 0x66A118, an immediate in
//      SharedList_DrawItemCount (SHOP.EMI's "Ink");
//  10  the formation names: the first 16 bytes of each of the ten 28-byte
//      records at 0x6636B0 that Menu_DrawIconWheel reads through the base
//      at 0x573FC6, drawn by the 8 px draw as the status words are;
//  11  the zenny unit, 4 bytes at 0x66A31C - the one byte `s`, the port's
//      coin glyph in the shipped font, a letter after the overlay's repaint
//      (the same fault as the master list's star), four pushes in the code
//      (Menu_DrawMoneyBox's at 0x57465C checked); the US code 0x60, its Z;
//  12  the gene splicing window's three tabs (2026-10-10, the owner's
//      dragonMenu route): 3 x 8 at 0x66A14C behind the pointer table
//      0x66A164 that GeneWin_DrawChoices 0x598E90 reads (its one reader, a
//      `mov` at 0x598E9B) - BATTLE.EMI's Data / Pick / Best, 6-byte slots
//      between the AP / 1 / 0 bytes the PC has at 0x66AF38 and the pieces
//      and DATA / BEST it has at 0x66AF4E;
//  13  the faerie village's board lists (the owner's fairyVillage route):
//      twenty slots of 8 - the ten facility names 0x669E18.. behind
//      0x669E68 (CommuBoard_DrawListBox) and the ten choices 0x669E90..
//      behind 0x669EE0 (CommuBoard_DrawListBoxB: weapons / items / any,
//      speed / ability, job / culture, day trip / near / far) - reached by
//      nothing but the two tables (a scan of the image, 2026-10-10), so
//      repointed like groups 3, 4 and 7: COMMU01.EMI's Merchant, Explorer,
//      Antiques and Handyman are eight letters in 8-byte slots with no NUL;
//  14  the village's words, five slots read by our own draws through
//      Labels_Slot (so kept in buffers of ours, the slots untouched): the
//      panel's culture label 0x669E10 (`push` at 0x459143,
//      CommuBoard_DrawPanel; the disc's word is list 13's seventh); the
//      count glyph 名 0x669F08 that the ranked lists' headings draw after a
//      number (4 bytes; `push` at 0x4607B7, a second at 0x4609A5), which the
//      US disc has as the pair `faeries` / `faery` (COMMU05.EMI, right before
//      the kind table the PC has at 0x653180) - slots 1 and 2, the heading
//      picking the singular for a count of one; and the hi-lo game's money
//      and stake titles 0x669F60 / 0x669F68 (`push` at 0x45B4BD / 0x45B61D,
//      Commu_DrawZennyBox / Commu_DrawStakeBox): COMMU02.EMI's Cash and Pot,
//      each ending in the disc's zenny code 0x60, right after the 72 bytes
//      of sprite rectangles the PC has at 0x652D04;
//  15  the Identify panel's two headings 弱点 / 持有物 (0x66A3E0 / 0x66A3E8,
//      Identify_DrawMember / _DrawEnemy in magic_s12.cpp, `push` 0x4B10E5 /
//      0x4B1191), read by our draws through Labels_Slot: no disc carries a
//      word for them - the discs draw a small heading instead (below) - so
//      the overlay builder sends a space for each, which draws nothing
//      (2026-10-10, the owner's identify route; a ja-JP overlay too since
//      the amendment). Amended (DIVERGENCE DIV-0117, 2026-10-13): four more slots, the
//      words every PlayStation disc's MAGIC060.EMI draws on the panel in the
//      small font - WEAK and POINT on the weakness row, the item word above
//      the items - and the EXP label (US 0x801EF1E0..0x801EF2A0: WEAK at
//      (0x5A, 0x44), POINT at (0x80, 0x44), ITEM at (0x5A, 0x8A); the French
//      disc's OBJET, the German's OBJEKT and EP). Their shipped slots are the
//      PC's own copies of the Japanese disc's words beside EXP at 0x65AAB0
//      (WEAK 0x65AAA8, ITEM 0x65AAB4, POINT 0x65AABC: read by nothing in the
//      port), so a slot the overlay leaves empty - or an overlay built before
//      the amendment, whose chunk has the two headings alone - draws those;
//      the witness is Identify_DrawMember's push of EXP at 0x4B1150;
//  16  the faerie village's sixty faeries' names: the 16-byte name field of
//      each 20-byte trait record at 0x653200 (the name, then the four stat
//      bytes at 0x653210 + 20 r), which CommuSim_AddRecord copies five bytes
//      of into the save's name table at a birth (rest_4a.cpp's kRecordTraits,
//      the name entry's default rest_4d.cpp's kSlotDefaults) - COMMU00.EMI's
//      table of sixty 9-byte records (a 5-byte name, the same four stat
//      bytes), found by the stats, so the disc's record r is ours; the witness
//      is CommuEntry_DrawPanel's read of the bars at 0x45E945. Amended
//      2026-10-18 (the install-gap round, docs/install-gap-labels.md; D289):
//      the slots were 0x653214 + 20 r, record r + 1's name field, so faerie 0
//      kept the shipped name (zero on a disc-built image) and every other
//      showed its neighbour's; the sixtieth slot was the area-limit table
//      0x6536B0, which only the builder's empty string kept unwritten. An
//      overlay built before the amendment sends record 59 empty: its name
//      stays as shipped and the other fifty-nine are now in their own
//      records.
//  17  the name BattleExtra_EquipOpen 0x42DC20 copies over character record
//      7's as the equipment screen opens (DIVERGENCE DIV-0118, 2026-10-13):
//      the five bytes at 0x669CE8 (`push` operand at 0x42DC52), Capcom's
//      copy of 5 as the PlayStation's is - BATE.EMI's Beyd, right after
//      Whelp, the string its twin's copy (`addiu $a2, $zero, 5` two calls
//      after the sound 0x102) reads; four letters and a NUL, kept in a
//      buffer of ours that our BattleExtra_EquipOpen copies from (battle_e1.cpp),
//      so the .data page is left as shipped;
//  18  fight 26's turn counter (DIVERGENCE DIV-0119, 2026-10-13): the two
//      words Boss26Fx_DrawCount draws through 0x669D20 / 0x669D24 (0x669D10
//      before the count, 0x669D18 after) - BOSS025.EMI's word after the count
//      (`turns left`), the European discs' singular beside it, the French
//      disc's `Rest   tours` with the count between its words - kept in
//      buffers of ours with a third slot, the disc's layout: the count's x,
//      the words' x, and the singular's test (none, the turn equal to a
//      value, or at least it) with its value, read off the disc's routine by
//      the overlay builder;
//  19  the hi-lo game's three choices (DIVERGENCE DIV-0120, 2026-10-13): the
//      slots 0x669F44 / 48 / 4C behind 0x669F54 that CommuHiLo_DrawChoice
//      0x45B1E0 draws with the count 2 - COMMU02.EMI's HIGH / LOW / SET (the
//      French Haut / Bas / Mise, the German Hoch / Tief / Setz), three 4-byte
//      slots right before the 72 bytes of sprite rectangles the PC has at
//      0x652D04; kept in buffers of ours, read by our draw through
//      Labels_Slot, which centres each in its box as the discs do.
//  20  kind 0x5E's menu title (2026-10-18, the install-gap round,
//      docs/install-gap-labels.md): the 20 bytes at 0x66A098 that
//      EffectKind5E_DrawMenu 0x47F9E0 prints through "%s" (`push` operand at
//      0x47FA0D, its one reader) - SCENA10.EMI's twin's title (US 0x801F7E40,
//      `Choose parts`; the French 17 letters, which the draw then takes whole,
//      rest_3e.cpp); written in place;
//  21  the field panels' labels (the same): EQUIP 0x663668 (8, `push` at
//      0x573A9F, Menu_DrawEquipPanel), EXP 0x663670 (4) and NEXT 0x663674 (8)
//      (`mov eax` at 0x573C2E / 0x573C3C, Menu_DrawExpPanel) - START.EMI's
//      three slots after the label tail (the French SUIV., the German AUSR);
//      in place;
//  22  the shared list's title, 8 bytes at 0x664288 (NOTE; `push` at 0x5852A4
//      and 0x5852AE, SharedList_DrawList, which centres it by its length) -
//      SHOP.EMI's slot before group 9's SKILL slot (the French and German
//      LISTE); in place;
//  23  the gene list's title, 8 bytes at 0x66B1F0 (GENE; `push` at 0x59B046
//      and 0x59B050, MenuList_GeneWinDraw, centred likewise) - STATUS.EMI's
//      word after the bytes the PC has at 0x66B1E0 (the French Gene with its
//      accent, the German GEN); in place.
//  24  Super Combo's four prompt texts (2026-10-26, D393, the spell sweep's
//      catch on a disc-built install): the slots 0x66A0B0 (16), 0x66A0C0,
//      0x66A0C8 and 0x66A0D0 (8 each) behind the pointer table 0x66A0D8,
//      which SuperCombo_DrawText 0x49B420 (ours, magic_s02.cpp) reads in
//      place and draws as 12 x 12 quads of the effect's own glyph page - a
//      byte less 0x3F the glyph's index, 0xFF a half space - so the bytes
//      are raw, not the layer's font codes, and the disc's own (MAGIC003.EMI's
//      records on a PlayStation disc, BOOT.BIN's on a PSP; every disc the US
//      words but the French first text); in place, each slot witnessed by
//      its entry of the pointer table.
//  25  the chop's count word (2026-10-30, the owner's catch on the wood-chopping
//      minigame; install-gap-census.md's `0x66A094` row): the one glyph
//      EffectKind55_DrawCount 0x47EC30 draws after the count in its box
//      (`push 0x66A094` at 0x47EC72, its one reader), the PC's copy of the
//      Japanese disc's 回 - two slots in buffers of ours, read by our draw
//      (effect_2g.cpp): the word, and the layout as three raw bytes - the
//      box's width, the count's x, the word's x (0xFF: no word). Read off
//      each disc's AREA008.EMI by what its twin draws (loc_build.py
//      chop_count): the four Western discs draw the count alone in a box of
//      0x22 at 0xD1 (US 0x801F3D18), so their word is a space and the draw
//      skipped; the Japanese build the PC's own box of 0x2E, count at 0xCD
//      and word at 0xE5, so no Japanese layer carries the group; PSP-EU's
//      draw is BOOT.BIN's own (0x3FCF4, the West's layout), not its
//      AREA008.EMI's, which is the Japanese build's.
//
// Amended for D280 (2026-10-31, the exe-gap round's group JA): a ja-JP layer
// carries the groups too, from the Japan disc's own tables (loc_build.py
// convert_exe_ja), two bytes a character in the ja-JP font. Three changes
// follow: group 8 goes into buffers behind its one reader, the table
// 0x66B36C (the Japan disc's second choice is six characters, 13 bytes of
// the slot's 12); group 20 into a buffer of 32 that our
// EffectKind5E_DrawMenu prints (fifteen characters, 31 of the slot's 20);
// and group 26, fight 26's two turn words in place at 0x669D10 / 0x669D18
// for a disc whose routine is the PC's own (the Japan disc's - group 18 is
// the West's re-laid one).
//
// Groups 1, 2, 5, 6, 9..12, 16, 21..24 and 26 are written in place, one byte a letter in the
// single-byte slots the overlay paints with the dialogue font, so a draw
// through Text_DrawAt shows them as it shows every other overlay string.
// Groups 3, 4, 7, 8 and 13 are reached by nothing but their pointer tables (and
// groups 14, 15, 17, 18, 19, 20 and 25 by our code alone) (a scan of
// the image for each slot's address, 2026-09-29), so their strings go into
// buffers of ours, 16 bytes each, and every table is re-aimed: the French
// disc's ARMEMENT and CAPACITE and the German RUESTUNG are eight letters, one
// over an 8-byte slot (the owner's question, 2026-09-29). The status words go
// through the 8 px draw, which samples a whole glyph into an 8-unit quad: for
// them Text_DrawSmall asks Labels_SmallGlyph, and draws the overlay's 8 x 8
// cell of the same letter. Two bytes a letter, as the Config screen's text
// has them, would not fit: four letters and a NUL are 9 bytes of a slot's 8.
#include "game/labels.h"

#include <cstring>

#include "common/image_base.h"
#include "game/text_advance.h"
#include "hook/log.h"
#include "hook/code_bytes.h"
#include "hook/host.h"

namespace {

// A slot, and a place in the image that must hold its address: an entry of a
// pointer table, or the operand of a push. Every address here was read, not
// guessed; a chunk may only write the slots and the tables listed in this
// file. The tables hold VAs, names: a slot, a table entry or a witness word
// in .data is read and written at its place, Img(va), and a pointer word read
// there holds a place (the loader moved it with the image); an operand in
// Capcom's code is compared hosted, where it holds the VA.
struct Slot {
    std::uint32_t va, room, named_at;
    std::uint32_t expect = 0;   // what named_at holds: the slot (0), or a table base the slot is read from
};

// A group whose strings are repointed: the pointer tables that name its
// slots, four bytes an entry, `count` entries from slot `first` (the skill
// types' fifth table holds the fifth alone).
struct PointerTable {
    std::uint32_t at, first, count;
};

constexpr std::uint32_t kRoom = 16;   // our buffers: a title of 15 letters, which the 0x99-wide box holds
// A group's buffers are kBufferMax bytes; a chunk may fill kRoom of them, or
// the group's own buffer_room (group 20 under ja-JP, D280: the Japan disc's
// title is fifteen characters, thirty bytes in the ja-JP font).
constexpr std::uint32_t kBufferMax = 32;

constexpr std::uint32_t kMaxSlots = 60;

struct Table {
    std::uint32_t tag;
    const char* what;
    std::uint32_t count;
    Slot slots[kMaxSlots];
    PointerTable tables[5];   // none for a group written in place
    char (*buffers)[kBufferMax];   // ours, for a repointed group
    bool small;               // drawn by the 8 px draw: Labels_SmallGlyph serves its slots
    // The count an older overlay builder wrote, its strings the first slots
    // (0: none). The slots past it have a shipped string the draw may fall
    // back on, so the group counts as written once the first `legacy` are.
    std::uint32_t legacy = 0;
    std::uint32_t buffer_room = kRoom;   // the bytes a chunk may put in each buffer, its NUL included
};

// The image's pointer tables and our draws (Labels_Slot) name the buffers by
// words: the room of ours when based (docs/based-image-census.md 10.3).
BOF3_IN_WINDOW(char[5][kBufferMax], g_item_types);
BOF3_IN_WINDOW(char[5][kBufferMax], g_skill_types);
BOF3_IN_WINDOW(char[11][kBufferMax], g_sort_menus);
BOF3_IN_WINDOW(char[20][kBufferMax], g_village_lists);
BOF3_IN_WINDOW(char[5][kBufferMax], g_village_words);
BOF3_IN_WINDOW(char[6][kBufferMax], g_identify_words);
BOF3_IN_WINDOW(char[3][kBufferMax], g_turn_words);
BOF3_IN_WINDOW(char[3][kBufferMax], g_hilo_words);
BOF3_IN_WINDOW(char[1][kBufferMax], g_guest_name);
BOF3_IN_WINDOW(char[2][kBufferMax], g_chop_count);
BOF3_IN_WINDOW(char[2][kBufferMax], g_note_sort);
BOF3_IN_WINDOW(char[1][kBufferMax], g_parts_title);

constexpr std::uint32_t kFormations = 0x6636B0, kFormationBase = 0x573FC6;
constexpr std::uint32_t kFaeries = 0x653210;   // the trait records: four stats, a name of 16

// In the based build the buffers are references bound at start (above), so
// the table that names them is built at start too, after them.
// One opening brace for both forms: the tools that read a file's items match
// braces without the preprocessor (tools/cpp_items.py).
#if defined(BOF3X_BASED)
#define LABELS_TABLES_CONST const
#else
#define LABELS_TABLES_CONST constexpr
#endif
LABELS_TABLES_CONST Table kTables[] = {
    {1, "status words", 2, {{0x66A0E8, 8, 0x573661}, {0x66A0F0, 8, 0x57368F}}, {}, nullptr, true},
    {2, "menu stats", 4, {{0x66A0F8, 8, 0x5738CD}, {0x66A100, 8, 0x573928}, {0x66A108, 8, 0x573965},
                          {0x66A110, 8, 0x5739AB}}, {}, nullptr, false},
    {3, "item types", 5, {{0x66A120, 8, 0x663970}, {0x66A128, 8, 0x663974}, {0x66A130, 8, 0x663978},
                          {0x66A138, 8, 0x66397C}, {0x66A140, 12, 0x663980}},
     {{0x663970, 0, 5}, {0x663994, 0, 5}, {0x66AF10, 0, 5}, {0x66B58C, 0, 5}, {0x66B5C4, 0, 5}}, g_item_types, false},
    {4, "skill types", 5, {{0x66A200, 8, 0x663984}, {0x66A208, 8, 0x663988}, {0x66A210, 8, 0x66398C},
                           {0x66A218, 8, 0x663990}, {0x66A220, 8, 0x66B5B0}},
     {{0x663984, 0, 4}, {0x66B5A0, 0, 4}, {0x66B5B0, 4, 1}}, g_skill_types, false},
    {5, "battle stats", 4, {{0x669CF0, 8, 0x64AE08}, {0x669CF8, 8, 0x64AE0C}, {0x669D00, 8, 0x64AE10},
                            {0x669D08, 8, 0x64AE14}}, {}, nullptr, false},
    {6, "master list", 2, {{0x66A1F0, 8, 0x59C5B6}, {0x66A2D8, 4, 0x59C465}}, {}, nullptr, false},
    {7, "sort menus", 11, {{0x66A170, 8, 0x66B12C}, {0x66A178, 12, 0x66B130}, {0x66A184, 12, 0x66B134},
                           {0x66A190, 12, 0x66B138}, {0x66A19C, 8, 0x66B13C}, {0x66A1A4, 8, 0x66B140},
                           {0x66A1AC, 8, 0x66B144}, {0x66A1B4, 8, 0x66B148}, {0x66A1BC, 8, 0x66B14C},
                           {0x66A1C4, 12, 0x66B150}, {0x66A1D0, 12, 0x66B154}},
     {{0x66B12C, 0, 11}, {0x66B374, 7, 2}}, g_sort_menus, false},
    // 8: since D280's ja-JP layer, into buffers behind its one reader, the
    // table 0x66B36C (a scan of the image: no other word names the slots).
    {8, "note sort", 2, {{0x66A1DC, 8, 0x66B36C}, {0x66A1E4, 12, 0x66B370}}, {{0x66B36C, 0, 2}}, g_note_sort, false},
    {9, "ink label", 1, {{0x66A118, 8, 0x585965}}, {}, nullptr, false},
    {10, "formations", 10, {{kFormations, 16, kFormationBase, kFormations},
                            {kFormations + 28, 16, kFormationBase, kFormations},
                            {kFormations + 56, 16, kFormationBase, kFormations},
                            {kFormations + 84, 16, kFormationBase, kFormations},
                            {kFormations + 112, 16, kFormationBase, kFormations},
                            {kFormations + 140, 16, kFormationBase, kFormations},
                            {kFormations + 168, 16, kFormationBase, kFormations},
                            {kFormations + 196, 16, kFormationBase, kFormations},
                            {kFormations + 224, 16, kFormationBase, kFormations},
                            {kFormations + 252, 16, kFormationBase, kFormations}}, {}, nullptr, true},
    {11, "zenny unit", 1, {{0x66A31C, 4, 0x57465D}}, {}, nullptr, false},
    {12, "gene tabs", 3, {{0x66A14C, 8, 0x66A164}, {0x66A154, 8, 0x66A168}, {0x66A15C, 8, 0x66A16C}}, {}, nullptr, false},
    {13, "village lists", 20, {{0x669E18, 8, 0x669E68}, {0x669E20, 8, 0x669E6C}, {0x669E28, 8, 0x669E70},
                               {0x669E30, 8, 0x669E74}, {0x669E38, 8, 0x669E78}, {0x669E40, 8, 0x669E7C},
                               {0x669E48, 8, 0x669E80}, {0x669E50, 8, 0x669E84}, {0x669E58, 8, 0x669E88},
                               {0x669E60, 8, 0x669E8C}, {0x669E90, 8, 0x669EE0}, {0x669E98, 8, 0x669EE4},
                               {0x669EA0, 8, 0x669EE8}, {0x669EA8, 8, 0x669EEC}, {0x669EB0, 8, 0x669EF0},
                               {0x669EB8, 8, 0x669EF4}, {0x669EC0, 8, 0x669EF8}, {0x669EC8, 8, 0x669EFC},
                               {0x669ED0, 8, 0x669F00}, {0x669ED8, 8, 0x669F04}},
     {{0x669E68, 0, 10}, {0x669EE0, 10, 10}}, g_village_lists, false},
    {14, "village words", 5, {{0x669E10, 8, 0x459144}, {0x669F08, 4, 0x4607B8}, {0x669F08, 4, 0x4609A6},
                              {0x669F60, 8, 0x45B4BE}, {0x669F68, 8, 0x45B61E}}, {}, g_village_words, false},
    // The four words' shipped slots are the PC's own (see 15 above), witnessed
    // by the push of EXP at 0x4B1150 that names the block they sit in.
    {15, "identify words", 6, {{0x66A3E0, 8, 0x4B10E6}, {0x66A3E8, 8, 0x4B1192},
                               {0x65AAA8, 8, 0x4B1150, 0x65AAB0}, {0x65AABC, 8, 0x4B1150, 0x65AAB0},
                               {0x65AAB4, 8, 0x4B1150, 0x65AAB0}, {0x65AAB0, 4, 0x4B1150}},
     {}, g_identify_words, false, 2},
    {16, "faerie names", 60, {
                              {0x653200, 16, 0x45E945, kFaeries},
                              {0x653214, 16, 0x45E945, kFaeries},
                              {0x653228, 16, 0x45E945, kFaeries},
                              {0x65323C, 16, 0x45E945, kFaeries},
                              {0x653250, 16, 0x45E945, kFaeries},
                              {0x653264, 16, 0x45E945, kFaeries},
                              {0x653278, 16, 0x45E945, kFaeries},
                              {0x65328C, 16, 0x45E945, kFaeries},
                              {0x6532A0, 16, 0x45E945, kFaeries},
                              {0x6532B4, 16, 0x45E945, kFaeries},
                              {0x6532C8, 16, 0x45E945, kFaeries},
                              {0x6532DC, 16, 0x45E945, kFaeries},
                              {0x6532F0, 16, 0x45E945, kFaeries},
                              {0x653304, 16, 0x45E945, kFaeries},
                              {0x653318, 16, 0x45E945, kFaeries},
                              {0x65332C, 16, 0x45E945, kFaeries},
                              {0x653340, 16, 0x45E945, kFaeries},
                              {0x653354, 16, 0x45E945, kFaeries},
                              {0x653368, 16, 0x45E945, kFaeries},
                              {0x65337C, 16, 0x45E945, kFaeries},
                              {0x653390, 16, 0x45E945, kFaeries},
                              {0x6533A4, 16, 0x45E945, kFaeries},
                              {0x6533B8, 16, 0x45E945, kFaeries},
                              {0x6533CC, 16, 0x45E945, kFaeries},
                              {0x6533E0, 16, 0x45E945, kFaeries},
                              {0x6533F4, 16, 0x45E945, kFaeries},
                              {0x653408, 16, 0x45E945, kFaeries},
                              {0x65341C, 16, 0x45E945, kFaeries},
                              {0x653430, 16, 0x45E945, kFaeries},
                              {0x653444, 16, 0x45E945, kFaeries},
                              {0x653458, 16, 0x45E945, kFaeries},
                              {0x65346C, 16, 0x45E945, kFaeries},
                              {0x653480, 16, 0x45E945, kFaeries},
                              {0x653494, 16, 0x45E945, kFaeries},
                              {0x6534A8, 16, 0x45E945, kFaeries},
                              {0x6534BC, 16, 0x45E945, kFaeries},
                              {0x6534D0, 16, 0x45E945, kFaeries},
                              {0x6534E4, 16, 0x45E945, kFaeries},
                              {0x6534F8, 16, 0x45E945, kFaeries},
                              {0x65350C, 16, 0x45E945, kFaeries},
                              {0x653520, 16, 0x45E945, kFaeries},
                              {0x653534, 16, 0x45E945, kFaeries},
                              {0x653548, 16, 0x45E945, kFaeries},
                              {0x65355C, 16, 0x45E945, kFaeries},
                              {0x653570, 16, 0x45E945, kFaeries},
                              {0x653584, 16, 0x45E945, kFaeries},
                              {0x653598, 16, 0x45E945, kFaeries},
                              {0x6535AC, 16, 0x45E945, kFaeries},
                              {0x6535C0, 16, 0x45E945, kFaeries},
                              {0x6535D4, 16, 0x45E945, kFaeries},
                              {0x6535E8, 16, 0x45E945, kFaeries},
                              {0x6535FC, 16, 0x45E945, kFaeries},
                              {0x653610, 16, 0x45E945, kFaeries},
                              {0x653624, 16, 0x45E945, kFaeries},
                              {0x653638, 16, 0x45E945, kFaeries},
                              {0x65364C, 16, 0x45E945, kFaeries},
                              {0x653660, 16, 0x45E945, kFaeries},
                              {0x653674, 16, 0x45E945, kFaeries},
                              {0x653688, 16, 0x45E945, kFaeries},
                              {0x65369C, 16, 0x45E945, kFaeries}}, {}, nullptr, false},
    {17, "guest name", 1, {{0x669CE8, 5, 0x42DC52}}, {}, g_guest_name, false},
    // The third slot is the layout, four bytes (none zero): the count's x,
    // the words' x, the singular's test and its value; witnessed by the
    // second word's pointer as the second slot is.
    {18, "turn counter", 3, {{0x669D10, 8, 0x669D20}, {0x669D18, 8, 0x669D24}, {0x669D18, 8, 0x669D24}}, {},
     g_turn_words, false},
    {19, "hi-lo choices", 3, {{0x669F44, 4, 0x669F54}, {0x669F48, 4, 0x669F58}, {0x669F4C, 8, 0x669F5C}}, {},
     g_hilo_words, false},
    // 20: since D280, in a buffer of ours that our EffectKind5E_DrawMenu
    // prints (rest_3e.cpp, Labels_Slot), 32 bytes for the Japan disc's
    // fifteen characters; witnessed by the push that names the slot.
    {20, "parts title", 1, {{0x66A098, 20, 0x47FA0D}}, {}, g_parts_title, false, 0, kBufferMax},
    // 21..23: in place, each witnessed by the operand that names its slot.
    {21, "panel labels", 3, {{0x663668, 8, 0x573A9F}, {0x663670, 4, 0x573C2E}, {0x663674, 8, 0x573C3C}}, {}, nullptr,
     false},
    {22, "list title", 1, {{0x664288, 8, 0x5852A4}}, {}, nullptr, false},
    {23, "gene title", 1, {{0x66B1F0, 8, 0x59B046}}, {}, nullptr, false},
    // 24: in place behind the pointer table 0x66A0D8 (SuperCombo_DrawText's);
    // each slot witnessed by its own entry.
    {24, "combo prompts", 4, {{0x66A0B0, 16, 0x66A0D8}, {0x66A0C0, 8, 0x66A0DC}, {0x66A0C8, 8, 0x66A0E0},
                              {0x66A0D0, 8, 0x66A0E4}}, {}, nullptr, false},
    // 25: the word, then the layout (three raw bytes: the box's width, the
    // count's x, the word's x or 0xFF); both witnessed by the push operand
    // that names the shipped word, as group 18's layout is by its second word's.
    {25, "chop count", 2, {{0x66A094, 4, 0x47EC73}, {0x66A094, 4, 0x47EC73}}, {}, g_chop_count, false},
    // 26: fight 26's two turn-counter words in place (D280), for a layer whose
    // disc draws the PC's own layout (the Japan disc's BOSS025.EMI: a word,
    // the count, a word, at the PC's places), which Boss26Fx_DrawCount's
    // original path draws through 0x669D20 / 0x669D24; each witnessed by
    // that pointer word.
    {26, "turn words", 2, {{0x669D10, 8, 0x669D20}, {0x669D18, 8, 0x669D24}}, {}, nullptr, false},
};

// The overlay's 8 x 8 set: the US disc's code - 0x30 from here, and a letter
// or a digit has its ASCII byte for a code (tools/loc_build.py,
// SMALL_APPEND_AT).
constexpr unsigned kSmallSet = 0xA00;

// The tags whose every slot a chunk has written, for the 8 px draw.
bool g_small_written[32] = {};
// The tags whose every slot a chunk has written, any draw (Labels_Written).
bool g_written[32] = {};

}  // namespace

void Labels_Apply(std::uint32_t tag, const std::uint8_t* payload, std::uint32_t size) {
    const Table* t = nullptr;
    for (const Table& k : kTables)
        if (k.tag == tag) t = &k;
    if (!t) bof3::Fatal("labels chunk tag is 0x%X, no table of that number", (unsigned)tag);
    const std::uint8_t* p = payload;
    const std::uint8_t* const end = payload + size;
    // An older builder's chunk (t->legacy) carries the first slots alone;
    // the rest keep their shipped strings.
    const std::uint32_t count = p < end ? *p : 0;
    if (p >= end || (count != t->count && (t->legacy == 0 || count != t->legacy)))
        bof3::Fatal("%s chunk: count is not %u", t->what, (unsigned)t->count);
    ++p;
    if (count != t->count)
        bof3::Log("DIV-0064: %s chunk of %u strings from an older overlay builder: the other %u as shipped "
                  "(rebuild the overlay with tools/loc_build.py)", t->what, (unsigned)count,
                  (unsigned)(t->count - count));
    std::uint32_t written = 0, required = 0;
    const std::uint32_t needed = t->legacy ? t->legacy : t->count;
    for (std::uint32_t i = 0; i < count; ++i) {
        const Slot& slot = t->slots[i];
        const auto* s = reinterpret_cast<const char*>(p);
        while (p < end && *p) ++p;
        if (p >= end) bof3::Fatal("%s chunk: ran out inside string %u", t->what, (unsigned)i);
        ++p;
        const std::size_t len = std::strlen(s);
        const std::uint32_t room = t->buffers ? t->buffer_room : slot.room;
        if (len + 1 > room)
            bof3::Fatal("%s chunk: string %u is %u bytes, the slot holds %u", t->what, (unsigned)i,
                        (unsigned)len + 1, (unsigned)room);
        // Every write is into BOF3.exe's .data, so check first that the slot
        // is the one the image names there.
        // For a repointed group the witness is its first pointer table's
        // entry, which an earlier load of the overlay re-aimed at our
        // buffer: the title's FIRST.DAT is loaded again after a game over
        // (the owner's gameover recipe, 2026-09-30: the second load aborted
        // here), so that address is the slot's too.
        // A push operand in Capcom's code is registered for the hosted check
        // (code_bytes.h; nothing of ours re-aims one) - in the exe host there
        // is no code to read; a table in .data is read, in either host.
        const auto ours = t->buffers ? Low32(t->buffers[i])
                                     : ::bof3::Img(slot.va);
        const std::uint32_t expect = slot.expect ? slot.expect : slot.va;   // a VA
        if (bof3::InCode(slot.named_at)) {
            bof3::OperandExpect(t->what, slot.named_at, &expect, sizeof expect);
        } else {
            std::uint32_t named;
            std::memcpy(&named, Wide(const void*, ::bof3::Img(slot.named_at)),
                        sizeof named);
            if (named != ::bof3::Img(expect) && named != ours)
                bof3::Fatal("%s: 0x%08X holds 0x%08X, expected 0x%08X (VA 0x%08X)", t->what, (unsigned)slot.named_at,
                            (unsigned)named, (unsigned)::bof3::Img(expect), (unsigned)expect);
        }
        if (len == 0) continue;   // the overlay's builder had no string that fits: as shipped
        auto* dest = t->buffers ? t->buffers[i] : Wide(char*, ::bof3::Img(slot.va));
        std::memset(dest, 0, t->buffers ? kBufferMax : room);
        std::memcpy(dest, s, len);
        ++written;
        if (i < needed) ++required;
    }
    if (p != end) bof3::Fatal("%s chunk: %u bytes left over", t->what, (unsigned)(end - p));
    if (t->buffers) {
        // Every table entry must name the shipped slot (or our buffer, from
        // an earlier load of the overlay) before it is re-aimed; a slot kept
        // as shipped keeps its entries.
        for (const PointerTable& table : t->tables) {
            for (std::uint32_t k = 0; k < table.count; ++k) {
                const std::uint32_t i = table.first + k;
                if (i >= count) continue;   // an older chunk's: not sent, so not re-aimed
                auto* entry = Wide(std::uint32_t*, ::bof3::Img(table.at) + 4 * k);
                const auto ours = Low32(t->buffers[i]);
                if (*entry != ::bof3::Img(t->slots[i].va) && *entry != ours)
                    bof3::Fatal("%s: table 0x%08X entry %u holds 0x%08X, expected 0x%08X (VA 0x%08X)", t->what,
                                (unsigned)table.at, (unsigned)k, (unsigned)*entry, (unsigned)::bof3::Img(t->slots[i].va),
                                (unsigned)t->slots[i].va);
                if (t->buffers[i][0]) *entry = ours;
            }
        }
    }
    if (t->small && required == needed && tag < sizeof g_small_written / sizeof g_small_written[0])
        g_small_written[tag] = true;
    if (required == needed && tag < sizeof g_written / sizeof g_written[0]) g_written[tag] = true;
    bof3::Log("DIV-0064: %u of %u %s", (unsigned)written, (unsigned)t->count, t->what);
}

unsigned Labels_SmallGlyph(const unsigned char* text) {
    const auto at = Low32(text);
    for (const Table& t : kTables) {
        if (!t.small || !g_small_written[t.tag]) continue;
        for (std::uint32_t i = 0; i < t.count; ++i) {
            const Slot& s = t.slots[i];
            if (at < ::bof3::Img(s.va) || at >= ::bof3::Img(s.va) + s.room) continue;
            const unsigned c = text[0];
            const bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
            return plain ? kSmallSet + c - 0x30 : 0;
        }
    }
    return 0;
}

bool Labels_SmallWritten(std::uint32_t tag) {
    return tag < sizeof g_small_written / sizeof g_small_written[0] && g_small_written[tag];
}

bool Labels_Written(std::uint32_t tag) {
    return tag < sizeof g_written / sizeof g_written[0] && g_written[tag];
}

const unsigned char* Labels_Slot(std::uint32_t tag, std::uint32_t i) {
    for (const Table& t : kTables) {
        if (t.tag != tag) continue;
        if (i >= t.count) bof3::Fatal("Labels_Slot: %s has no slot %u", t.what, (unsigned)i);
        if (t.buffers && t.buffers[i][0]) return reinterpret_cast<const unsigned char*>(t.buffers[i]);
        return Wide(const unsigned char*, ::bof3::Img(t.slots[i].va));
    }
    bof3::Fatal("Labels_Slot: no group %u", (unsigned)tag);
}

unsigned Labels_MaxWidth(std::uint32_t tag) {
    unsigned widest = 0;
    for (const Table& t : kTables) {
        if (t.tag != tag) continue;
        for (std::uint32_t i = 0; i < t.count; ++i) {
            const auto* text = t.buffers ? reinterpret_cast<const unsigned char*>(t.buffers[i])
                                         : Wide(const unsigned char*, ::bof3::Img(t.slots[i].va));
            if (!text[0]) continue;
            const unsigned w = TextAdvance_Width(text);
            if (w > widest) widest = w;
        }
    }
    return widest;
}
