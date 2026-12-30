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
// ACH_ITEM(prefix, category, id)                 prefix_<category>_<id>: the inventory list of the category
//                                                (0..3: ids at +0x774 + 0x80 * category, counts 0x200 after)
//                                                holds the id with a count
// ACH_KEY_ITEM(prefix, id)                       prefix_<id>: the key-item list (+0xB74, 32 ids) holds the id
// ACH_BUILDING(name, kind, row, level, count)    name: at least `count` of the 8 faerie buildings (+0xED0, 8
//                                                bytes each: kind, row, toggle, level) are of the kind, on the
//                                                row (255: any row) and at the level or above
// ACH_CHAPTER_EACH(prefix, first, last)          prefix_<n>: chapter n starts (Achievements_ChapterStarts);
//                                                a loaded save holds every chapter up to its own
// ACH_MASTER_DONE_EACH(prefix, first, last)      prefix_<n>: the masters window marks master n as done: the
//                                                game's own test, MasterWin_Available (0x59C780) - every skill
//                                                of the master's list known, or for masters 11..14 its flag
// ACH_MASTER_DONE_ALL(name, first, last)         name: that test holds for every master first..last
// ACH_EVENT(name)                                name: fired by its own place in the code (Achievements_Event)

ACH_FIGHT_EACH(fight_won, 1, 55)

// Chapters: Area_Enter's advance (item_trade.cpp). 1 is the end of the
// intro; 16 is the attract demo's and never starts in play; 17 follows 15
// after Myria (draft 1, the "true" ending).
ACH_CHAPTER_EACH(chapter, 1, 15)
ACH_CHAPTER_EACH(chapter, 17, 17)

// Story steps kept as scenario flags in the save (draft 1). The names say
// the flag, not the scene: what each scene is is the draft's reading.
// Chapter 3 flag 21 (+0x5CA bit 5), chapter 4 flag 12 (+0x5D1 bit 4),
// chapter 10 flag 18 (+0x602 bit 2).
ACH_BIT_ALL(story_ch3_flag_21, 0x5CA, 5, 5)
ACH_BIT_ALL(story_ch4_flag_12, 0x5D1, 4, 4)
ACH_BIT_ALL(story_ch10_flag_18, 0x602, 2, 2)

// Steps nothing saves, each fired where it happens.
ACH_EVENT(ending_power)     // Scena15_Run5 step 0xE: the other answer's ending, before its restart
ACH_EVENT(logs_20)          // EffectKind55_Finish: 20 or more logs when the clock ends
ACH_EVENT(highlow_won)      // CommuHiLo_Payout: the fourth card turned and the round not lost
ACH_EVENT(numbers_won)      // CommuHitBlow_Score: three hits
ACH_EVENT(fight_22_round_10)        // Achievements_RoundCounted: event fight 22's round counter reaches 10
ACH_EVENT(fight_27_no_help)         // Achievements_Fight27: enemy 1 fell at Boss27_End and no member took a turn but a Defend

// Items (draft 1, 5, 8): key item 1; category 3 item 0x33; category 1 item 25.
ACH_KEY_ITEM(key_item, 1)
ACH_ITEM(item, 3, 51)
ACH_ITEM(item, 1, 25)

// Dragon genes, Gene_Bits +0xC70, 18 bits (achievements-draft.md 3).
ACH_BIT_EACH(gene, 0xC70, 0, 17)
ACH_BIT_ALL(genes_all, 0xC70, 0, 17)

// Masters open, +0xC77, 17 bits (draft 4). Bits 11..14 are the four of
// Wyndia, one home.
ACH_BIT_EACH(master_open, 0xC77, 0, 16)
ACH_BIT_ALL(master_open_wyndia_four, 0xC77, 11, 14)
ACH_BIT_ALL(masters_open_all, 0xC77, 0, 16)
ACH_MASTER_DONE_EACH(master_done, 0, 16)
ACH_MASTER_DONE_ALL(masters_done_all, 0, 16)

// Formations, +0x681. Bits 0..2 are set at a new game; 3, 4 and 5 are
// taught by masters.
ACH_BIT_EACH(formation, 0x681, 3, 5)

// Enemy kinds beaten, +0x688, 256 bits: bit = the kind byte of the enemy's
// data record, set when an enemy of the kind falls (Battle_EnemyDefeated
// through Battle_SetEnemyKindFlag). Kinds 151..162 are Samples 1..12 (the
// ten event fights 39..48 at Myria Station); 124 and 180 are the two rare
// enemies of draft 8, met only after the game is cleared (the owner,
// 2026-12-09). The kinds were read from two installs with
// tools/bank_names.py (docs/achievements-recomp.md 3c).
ACH_BIT_ALL(samples_beaten_all, 0x688, 151, 162)
ACH_BIT_EACH(enemy_kind, 0x688, 124, 124)
ACH_BIT_EACH(enemy_kind, 0x688, 180, 180)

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

// The faerie village (draft 6): the culture level +0xCEC, 0..7; the 60 faerie
// records of 8 bytes at +0xCF0, byte 0 not 0 when in use, 20 the game's cap.
ACH_BYTE_MIN(faerie_culture, 0xCEC, 7)
ACH_BYTE_COUNT(faerie_population, 0xCF0, 60, 8, 20)
// Two merchant buildings (kind 5) of one row at level 11, the cap; the music
// building (kind 0xB) at level 39, 40 songs. Which row is which shop, and
// that 39 can be reached, are not measured (draft 6).
ACH_BUILDING(faerie_shops_full_0, 5, 0, 11, 2)
ACH_BUILDING(faerie_shops_full_1, 5, 1, 11, 2)
ACH_BUILDING(faerie_shops_full_2, 5, 2, 11, 2)
ACH_BUILDING(faerie_songs_40, 11, 255, 39, 1)
