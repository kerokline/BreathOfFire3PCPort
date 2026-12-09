// The event names the game can fire for Recomp Achievements, one line each
// (docs/achievements-round.md A3; docs/achievements-recomp.md). Read twice:
// by achievements.cpp, which defines the macros, and by
// tools/achievements/check_list.py, which reads the lines as text - so keep
// one macro call per line, every argument a plain number or name.
//
// A name, once in a release, is not changed: the list in RecompLauncher's
// hub points at it. Offsets are of the save block (0x9039E0, 0x10B0 bytes;
// docs/save-editor-spec.md has each field's evidence). Bit n of a field is
// bit n % 8 of its byte n / 8, as Flags_Test reads it.
//
// ACH_FIGHT_EACH(prefix, first, last)            prefix_<id>: an event fight won (Achievements_BattleOver)
// ACH_BIT_EACH(prefix, offset, first, last)      prefix_<n>: bit n of the field is set
// ACH_BIT_ALL(name, offset, first, last)         name: every bit first..last is set
// ACH_BIT_COUNT(prefix, offset, bits, value)     prefix_<value>: at least `value` of the field's bits are set
// ACH_BYTE_COUNT(prefix, offset, count, stride, value)
//                                                prefix_<value>: at least `value` of the `count` bytes at
//                                                offset + i * stride are not 0
// ACH_BYTE_MIN(prefix, offset, value)            prefix_<value>: the byte is `value` or more

ACH_FIGHT_EACH(fight_won, 1, 55)

// Dragon genes, Gene_Bits +0xC70, 18 bits (achievements-draft.md 3).
ACH_BIT_EACH(gene, 0xC70, 0, 17)
ACH_BIT_ALL(genes_all, 0xC70, 0, 17)

// Masters open, +0xC77, 17 bits (draft 4). Bits 11..14 are the four of
// Wyndia, one home.
ACH_BIT_EACH(master_open, 0xC77, 0, 16)
ACH_BIT_ALL(master_open_wyndia_four, 0xC77, 11, 14)
ACH_BIT_ALL(masters_open_all, 0xC77, 0, 16)

// Formations, +0x681. Bits 0..2 are set at a new game; 3, 4 and 5 are
// taught by masters.
ACH_BIT_EACH(formation, 0x681, 3, 5)

// Collection (draft 7): chest and field-object contents +0x6EC, passage
// finds +0x72C, abilities learnt +0x6A8, 256 bits each.
ACH_BIT_COUNT(chests, 0x6EC, 256, 50)
ACH_BIT_COUNT(chests, 0x6EC, 256, 100)
ACH_BIT_COUNT(searches, 0x72C, 256, 60)
ACH_BIT_COUNT(skills, 0x6A8, 256, 15)
ACH_BIT_COUNT(skills, 0x6A8, 256, 45)
ACH_BIT_COUNT(skills, 0x6A8, 256, 75)

// Fishing (draft 5): the largest catch of each kind +0x70C, a byte a kind,
// 23 kinds; the rank +0xC14, 0..12.
ACH_BYTE_COUNT(fish_kinds, 0x70C, 23, 1, 1)
ACH_BYTE_COUNT(fish_kinds, 0x70C, 23, 1, 23)
ACH_BYTE_MIN(fish_rank, 0xC14, 12)

// The faerie village (draft 6): the lit level +0xCEC, 0..7; the 60 faerie
// records of 8 bytes at +0xCF0, byte 0 not 0 when in use, 20 the game's cap.
ACH_BYTE_MIN(faerie_culture, 0xCEC, 7)
ACH_BYTE_COUNT(faerie_population, 0xCF0, 60, 8, 20)
