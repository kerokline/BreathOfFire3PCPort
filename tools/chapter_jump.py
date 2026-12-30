#!/usr/bin/env python
"""Chapter-jump saves: a recipe save rewritten to start in a chosen scenario
chapter, run and step, in a chosen area at a chosen position, with chosen
chapter and story flags - so a scene no recorded route reaches can be loaded
and captured (memory note chapter-jump-save; docs/ending-backdrop.md 1; the
wide-ring round's group CS, docs/narrow-pillarbox.md 10, docs/wide-ring.md 8).

    python tools/chapter_jump.py list                 # the named crafts
    python tools/chapter_jump.py make cs194 [cs98 ..] # -> <out>/NAME.DAT
    python tools/chapter_jump.py make all --out DIR

The donor is a save in tools/recipe_saves (game data, gitignored; CLAUDE.md
rule 1). The output is game data too: it goes to `--out` (default
BOF3X_RECIPE_SAVES, else tools/recipe_saves), never into the tree. This tool
prints only the bytes it sets, never a donor's contents.

The game block (docs/save-interchange.md; the PC file is the 0x10B0-byte
block from offset 0, the live copy at 0x9039E0):

| Block | RAM | What | Read by |
|---|---|---|---|
| +0x00..+0x0F | 0x8034E0.. | byte 0 the chapter (`Scenario_Chapter`), 1 `Field_StatusBits`, 2 the chapter's state, 4 its run (`MoveScript_Var7`), 5 the run's step | `LoadMenu_Apply` copies the 16 bytes |
| +0x20..+0x23 | 0x903A00 | the four scenario counters (`0x903848`) | `LoadMenu_Apply` |
| +0x24, +0x27, +0x28, +0x2C | 0x903A04.. | the area to enter: u16 area, u8 entry flags, s32 x, s32 z (16.16, a cell is 0x10000) | `GameMode_Start` -> `Field_ChangeArea` |
| +0x70 | | u16 checksum: the byte sum of +0..+0x10AF with this word zeroed | the load menu ("file is damaged" when wrong) |
| +0x5B0 + 8 c | `Cond_Flags` + 8 c | chapter c's flag row (`Chapter_FlagRow`), bit n at byte n >> 3, bit n & 7 | `Flags_Test` |
| +0x30..+0x35 | 0x903A10 | a saved party (`Scena13_SaveParty7` writes it; `party='saved'` copies it to +0x682) | chapter 13's call table A |
| +0x682..+0x687 | 0x904062 | the two party lists, three member ids each (0xFF none) | the load's joins, `Party_Join`, 0x534030 |
| +0x74C | 0x90412C | the party set (`PartySet_Current`, with its 0x80 bit): the sprite-set row the load's members must be in (`party_set=`) | `PartySet_Select`, `Field_MemberSprite` |
| +0x650 | `Cond_Flags` + 0xA0 | the story flags the area inits test (`Area167_Init`'s 0x8F / 0x90) | `Flags_Test` |

The rest of the first 16 bytes is zeroed (as `craft.py` of group SW and
`ending17` did). On the load `Area_Enter` stores state 1 and runs the
chapter's EnterArea for the area, then state 2 runs the run at its step - so
a craft with state 2 resumes a run at the step after its own
`Field_ChangeArea`, the way the original arrives there.
"""
import argparse
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVES = os.path.join(ROOT, 'tools', 'recipe_saves')
BLOCK = 0x10B0
SUM_AT = 0x70
CHAPTER_ROWS = 0x5B0
STORY = 0x650
SAVED = 0x30    # 0x903A10: a saved party, two lists of three ids (Scena13_SaveParty7)
KEY_ITEMS = 0xB74  # 0x904554: the key items' ids, 32 bytes
PARTY = 0x682   # 0x904062 / 0x904065: the two party lists the load joins from
PARTY_SET = 0x74C  # 0x90412C PartySet_Current: which members' sprites the load brings in

# name: donor, chapter, state, run, step, area, entry flags, x, z, chapter flags
# set / cleared, story flags set / cleared, counters; and why, with the code
# that arrives there.
CRAFTS = {
    'cs53': dict(donor='ninaWalkBehindBlock', chapter=6, state=2, run=3, step=0xB, area=0x35, flags=0x80,
                 x=0x230000, z=0x290000, cset=[0xA], cclr=[0xB],
                 why='chapter 6 run 3 after its step 0xA (scena_sc6.cpp Scena06_Run03): the camera '
                     'turned to pitch 0 by kind 0x13 and back over 0x78 frames. The donor is the chapter-6 '
                     'save from before the scene (its flag 0xA clear); preLighthouse (after it) crashed in '
                     "Scena06_EnterArea's party join (Sprite_LoadPalette)"),
    'cs98': dict(donor='identify', chapter=10, state=2, run=0, step=0, area=0x62, flags=1,
                 x=0x380000, z=0x240000, cclr=[4],
                 why="area 98 at Scena10_Run2's entry position, no run (the field)"),
    'cs149': dict(donor='adult_ryu', chapter=15, state=2, run=6, step=0x32, area=0x95, flags=0x82,
                  x=0x80000, z=0xC0000, cset=[0x16],
                  why='chapter 15 run 6 after its step 0x31 (Scena15_Run6): Scena15_EnterArea starts the '
                      'camera at distance 0xD00 and zooms it in; step 0x33 shifts the view'),
    'cs153': dict(donor='adult_ryu', chapter=14, state=2, run=0, step=0, area=153, flags=1,
                  x=0x120000, z=0x180000, why='area 153, no scene names it (the field)'),
    'cs154': dict(donor='adult_ryu', chapter=14, state=2, run=0, step=0, area=154, flags=1,
                  x=0x120000, z=0x180000, why='area 154, no scene names it (the field)'),
    'cs186': dict(donor='adult_ryu', chapter=14, state=2, run=0, step=0, area=0xBA, flags=0x80,
                  x=0x48000, z=0x640000,
                  why="area 186 at Area173_Tail38's entry position (area_w4c.cpp): the corridor"),
    'cs192': dict(donor='adult_ryu', chapter=14, state=2, run=0, step=0, area=192, flags=1,
                  x=0x120000, z=0x180000, why='area 192, no scene places it (the field)'),
    'cs194': dict(donor='adult_ryu', chapter=13, state=2, run=2, step=1, area=0xC2, flags=1,
                  x=0x130000, z=0x190000, cclr=[2, 3, 4],
                  why='chapter 13 run 2 after its step 0 (Scena13_Run2): the first visit, '
                      'Camera_Distance 0xF200 pulled back over 0x1E frames (Scena13_EnterArea). CRASHES '
                      'on this donor (a chapter-14 save rewound): the frame after Scena13_SaveParty7 '
                      "swaps the party, Sprite_DrawPass's sort reads past Sprite_DrawList "
                      '(docs/narrow-pillarbox.md 10). The craft, not the code: the donor\'s one-member party '
                      'underflows Capcom\'s Leave; cs194e / cs194f restore it (docs/area194-entry.md)'),
    'cs194b': dict(donor='adult_ryu', chapter=13, state=2, run=0, step=0, area=0xC2, flags=1,
                   x=0x130000, z=0x190000, cset=[2, 3, 4],
                   why='area 194 after its first visit (chapter 13 flags 2..4 set): the field, no scene'),
    # Group CR (docs/area194-entry.md): cs194 crashes because the donor's party is already the one
    # Scena13_SaveParty7 leaves (one member); run again, its three Leave calls take Field_MemberCount
    # below zero and Capcom's 0x534030 smears the member records over Sprite_DrawListCount. These
    # restore the party from the donor's own record of that moment (+0x30, 0x903A10, written by the
    # same function on the owner's real arrival) before the entry runs it again.
    'cs194e': dict(donor='adult_ryu', chapter=13, state=2, run=2, step=1, area=0xC2, flags=1,
                   x=0x130000, z=0x190000, cclr=[2, 3, 4], party='saved',
                   why='cs194 with the party restored: the first visit, the close camera'),
    'cs194f': dict(donor='adult_ryu', chapter=13, state=2, run=2, step=0, area=0x9B, flags=1,
                   x=0x28000, z=0x308000, cclr=[2, 3, 4], party='saved',
                   why="area 155 at the step-hook cell that starts run 2 (Scena13_StepHook: x 0x28000, z "
                       "0x30..0x31, flag 2 clear), run 2 from step 0: the scenario's own "
                       'Field_ChangeArea(0xC2, 0x130000, 0x190000, 1) takes the party in'),
    'cs194g': dict(donor='ending17', chapter=13, state=2, run=2, step=0, area=0x9B, flags=1,
                   x=0x28000, z=0x308000, cclr=[2, 3, 4],
                   why='cs194f from the chapter-17 donor (its own three-member party, as found)'),
    'cs194p': dict(donor='adult_ryu', chapter=13, state=2, run=2, step=1, area=0xC2, flags=0x81,
                   x=0x3C8000, z=0xB0000, cclr=[2, 3, 4],
                   why="cs194 (party NOT restored) at run 2's other entry position (step 2's "
                       'Field_ChangeArea(0xC2, 0x3C8000, 0xB0000, 0x81)): the position test'),
    'cs198': dict(donor='adult_ryu', chapter=15, state=2, run=6, step=0, area=0xC6, flags=0x80,
                  x=0x160000, z=0x120000, cclr=[0x13, 0x14, 0x15, 0x16],
                  why="chapter 15 run 6 from step 0, as Scena15_Run5's step 0x24 leaves it in area 198"),
    'cs167': dict(donor='adult_ryu', chapter=14, state=2, run=0, step=0, area=0xA7, flags=0x0A,
                  x=0x280000, z=0x630000, sset=[0x8F], sclr=[0x90],
                  why='Area167_Init (area_w4a.cpp): Area_ZoneId 0, story flag 0x8F set and 0x90 clear '
                      '-> Camera_Distance 0x980'),
    'cs19s3': dict(donor='yraallRoad', chapter=1, state=2, run=0, step=0, area=0x13, flags=3,
                   x=0x1B0000, z=0x1B8000, cset=[0x1B], cclr=[2, 3],
                   why="area 19 inside Scenario chapter 1's step-hook box (mode_states.cpp): a step "
                       'there arms run 3 (Scena01_Scene03): the camera out to 0xA00 and back'),
    # The boss sweep's pre-fight states (docs/boss-sweep.md "Step 2", docs/boss-fights.md): each the run and
    # step before the scene's own Field_StartEventBattle, in the fight's area.
    'tide': dict(donor='overheatAndDeepSea', chapter=11, state=2, run=0, step=0, area=0x68, flags=1,
                 x=0x420000, z=0x420000, key=0xA,
                 why='area 104, the race against the tides, at area 121\'s link into it, with key item 0xA '
                     '(without it Area104_Init sends the boat back)'),
    'bf27': dict(donor='preBeyd', chapter=6, state=2, run=9, step=5, area=0x5C, flags=0x89,
                 x=0x180000, z=0x3D0000, cset=[0x1D], counters=[0xF, 0, 4, 0],
                 why='fight 27 (Beyd against Zig, 0x1B): Scena06_Run09 at step 5 with counter 0 at 0xF, as '
                     'Run09Enter and the area\'s field script leave it (scena_06_3.cpp)'),
    'bf54': dict(donor='radiationRoom', chapter=9, state=2, run=9, step=0, area=0x77, flags=1,
                 x=0xA0000, z=0x28000, cset=[0x16], cclr=[0x1E],
                 why='fight 54 (Shroom): Scena09_Run9 from step 0 in area 119, as Scena09_StepHook starts it '
                     '(scena_sc9b.cpp:283-291; flag 0x1E clear, 0x16 set so the entry does not arm run 8)'),
    'bf35': dict(donor='radiationRoom', chapter=10, state=2, run=0xD, step=0xF, area=0x78, flags=1,
                 x=0x250000, z=0x748000, cset=[0x39, 0x3A, 0x3B], cclr=[0x3C, 0x3D],
                 why='fight 35 (Gaist, Torch): Scena10_Run13 from step 0xF in area 120 at the cell '
                     'Scena10_ArriveHook tests (scena_sc9b.cpp:2375-2381)'),
    'bf35tx': dict(donor='adult_ryu', chapter=10, state=2, run=0, step=0, area=0x78, flags=0x81,
                   x=0x208000, z=0x738000, cset=[0x38, 0x39, 0x3A], cclr=[0x3B, 0x3C, 0x3D], party=[7, 4, 2],
                   party_set=7, why="fight 35's room (bf35's position before the talks: run 0, flags 0x38..0x3A) with adult Ryu, Rei and "
                       "Garr - Rei second: third, Rei loaded with no frame and the first field draw crashed (2026-10-29)"),
    'bf35v': dict(donor='adult_ryu', chapter=10, state=2, run=0, step=0, area=0x78, flags=1,
                  x=0x58000, z=0x118000, cclr=list(range(0x37, 0x3E)), party=[7, 2], party_set=0xB,
                  why="fight 35 from the town: area 120's zone-0 cell Scena10_StepHook tests (x 0x58000, z near "
                      "0x11; flag 0x37 clear, a member of kind 2) - run 0xD from step 0 takes the party into the "
                      "room (scena_sc9b.cpp:2306-2322); adult Ryu and Garr"),
    'bf38': dict(donor='radiationRoom', chapter=12, state=2, run=9, step=0xA, area=0x86, flags=1,
                 x=0x200000, z=0x258000, cset=[1, 0x2F],
                 why='fight 38 (Ammonite): Scena12_Run9 from step 0xA in area 134, as Scena12_StepHook '
                     'starts it (scena_sc12.cpp:220-233; flag 0x2F set so the entry does not restart the run)'),
    'bf50': dict(donor='adult_ryu', chapter=14, state=2, run=5, step=0xA, area=0xC5, flags=1,
                 x=0xB8000, z=0x728000, cset=[0xD], cclr=[0xF],
                 why='fight 50 (Chimera): Scena14_Run5 from step 0xA in area 197 (scena_sc13.cpp:1606-1617; '
                     "the entry's DropIn(2) for an arrival from zone 5 is skipped)"),
    'bf55': dict(donor='ending17', chapter=15, state=2, run=6, step=0, area=0xC6, flags=0x80,
                 x=0x160000, z=0x120000, cclr=[0x13, 0x14, 0x15, 0x16],
                 why='fight 55 (Myria): cs198 from the chapter-17 donor (a four-member party): Scena15_Run6 '
                     "from step 0, as Scena15_Run5's step 0x24 leaves it (scena_sc15.cpp:1223-1231)"),
    'bf55b': dict(donor='ending17', chapter=15, state=2, run=6, step=0xB, area=0xC6, flags=0x80,
                  x=0x170000, z=0x120000, cclr=[0x13, 0x14, 0x15, 0x16], counters=[0xF, 0, 0, 0],
                  why="fight 55 (Myria) on Scena15_Run6's timers alone: step 0xB with counter 0 at 0xF, so "
                      "steps 0xB..0xD need no field-script bump (skips the run's music, effects 0xA9 / 0xA8 "
                      "and step 7's party placement at (0x170000, 0x120000))"),
    # Issue 191 (owner's request, 2026-11-03): the walk to Myria. Scena15_ArriveHook (scena_sc15.cpp) starts
    # run 5 in area 174 on x 0x310000, z's cell 0x27..0x28 once flags 2, 4 and 5 are set - at step 5 (on to
    # area 172 and the fight in 198) when 0xC..0x10 are set too. Run 5 sets 0x11 / 0x12 and the fight's
    # aftermath 0x13..0x16, so those are cleared. The position is the area's one door in: area 173's link 3
    # (the recipe op `links`: cells 17,97 -> area 174 x 0x3380 z 0x0200 flags 5).
    'myriaHall': dict(donor='ending17', chapter=15, state=2, run=0, step=0, area=0xAE, flags=5,
                      x=0x338000, z=0x20000, cset=[2, 3, 4, 5, 0xC, 0xD, 0xE, 0xF, 0x10],
                      cclr=[0x11, 0x12, 0x13, 0x14, 0x15, 0x16],
                      why="area 174 at its entrance from area 173, before Scena15_ArriveHook's run-5 cell "
                          "(x 0x310000, z 0x27): the walk to Myria"),
    'bf54b': dict(donor='radiationRoom', chapter=9, state=2, run=9, step=3, area=0x77, flags=1,
                  x=0xA0000, z=0x28000, cset=[0x16], cclr=[0x1E], counters=[0x28, 0, 0, 0],
                  why="fight 54 (Shroom) at Scena09_Run9's battle step 3 with counter 0 at 0x28 "
                      "(scena_sc9a.cpp:1151-1155): the step places the party and calls the battle itself"),
    'bf35b': dict(donor='radiationRoom', chapter=10, state=2, run=0xD, step=0x13, area=0x78, flags=1,
                  x=0x250000, z=0x748000, cset=[0x39, 0x3A, 0x3B], cclr=[0x3C, 0x3D], counters=[0x13, 0, 0, 0],
                  why="fight 35 at Scena10_Run13's battle step 0x13 with counter 0 at 0x13 (scena_sc9b.cpp:1995-1999)"),
    'bf38c': dict(donor='radiationRoom', chapter=12, state=2, run=9, step=0x14, area=0x86, flags=1,
                  x=0x348000, z=0x258000, cset=[1, 0x2F], counters=[0x17, 0, 0, 0],
                  why="fight 38 (Ammonite) from Scena12_Run9's step 0x14 (DropIn(4), Kind2_Place(4)) with "
                      "counter 0 at 0x17: steps 0x15 / 0x16 then wait on the field's 0x18 and 0x19"),
    'bf50c': dict(donor='adult_ryu', chapter=14, state=2, run=5, step=0xB, area=0xC5, flags=1,
                  x=0xB8000, z=0x728000, cset=[0xD], cclr=[0xF], counters=[0x1E, 0, 0, 0],
                  why="fight 50 (Chimera) from Scena14_Run5's step 0xB with counter 0 at 0x1E: the run sets "
                      "its own timers from there (scena_sc13.cpp:2236-2269)"),
    # Chapter 15's sample fights: a link's arrival into the area (the image's link lists, the recipe op
    # `links`) in the zone Scena15_EnterArea starts the area's battle in (scena_sc15.cpp:366-401).
    'bf39': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=158, flags=0x1,
                 x=0x98000, z=0x1a0000, cclr=list(range(0x20, 0x30)),
                 why='fight 39: area 158 at a link arrival in zone 0; the entry starts its battle (run 2)'),
    'bf40': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=159, flags=0x1,
                 x=0x48000, z=0x1a0000, cclr=list(range(0x20, 0x30)),
                 why='fight 40: area 159 at a link arrival in zone 0; the entry starts its battle (run 2)'),
    'bf41': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=160, flags=0x1,
                 x=0x1e8000, z=0xc0000, cclr=list(range(0x20, 0x30)),
                 why='fight 41: area 160 at a link arrival in zone 1; the entry starts its battle (run 2)'),
    'bf42': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=161, flags=0x3,
                 x=0x1f0000, z=0x48000, cclr=list(range(0x20, 0x30)),
                 why='fight 42: area 161 at a link arrival in zone 1; the entry starts its battle (run 2)'),
    'bf43': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=162, flags=0x7,
                 x=0xe0000, z=0x108000, cclr=list(range(0x20, 0x30)),
                 why='fight 43: area 162 at a link arrival in zone 0; the entry starts its battle (run 2)'),
    'bf44': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=162, flags=0x3,
                 x=0x1d0000, z=0xc8000, cclr=list(range(0x20, 0x30)),
                 why='fight 44: area 162 at a link arrival in zone 1; the entry starts its battle (run 2)'),
    'bf45': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=163, flags=0x1,
                 x=0x48000, z=0x180000, cclr=list(range(0x20, 0x30)),
                 why='fight 45: area 163 at a link arrival in zone 0; the entry starts its battle (run 2)'),
    'bf46': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=164, flags=0x1,
                 x=0x48000, z=0x180000, cclr=list(range(0x20, 0x30)),
                 why='fight 46: area 164 at a link arrival in zone 0; the entry starts its battle (run 2)'),
    'bf47': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=165, flags=0x5,
                 x=0x268000, z=0x30000, cclr=list(range(0x20, 0x30)),
                 why='fight 47: area 165 at a link arrival in zone 1; the entry starts its battle (run 2)'),
    'bf48': dict(donor='adult_ryu', chapter=15, state=2, run=0, step=0, area=166, flags=0x1,
                 x=0x88000, z=0x1a0000, cclr=list(range(0x20, 0x30)),
                 why='fight 48: area 166 at a link arrival in zone 0; the entry starts its battle (run 2)'),
    # Unit Y2b (docs/yield-site-record.md 9): a scene step that sleeps a frame below Field_ModeDispatch, each
    # crafted at that step in the run's own area, the chapter flags set so that the area entry neither restarts
    # the run nor calls a scene in (Area_ZoneId is 0: the craft zeroes the first 16 bytes). The step sleeps on its
    # first frame in state 2 once its test passes (the transition word clear, or Field_Request not 2), so a take
    # there is a frame-list take at site 27.
    'y2b3': dict(donor='identify', chapter=10, state=2, run=4, step=0x14, area=0x80, flags=1,
                 x=0x188000, z=0x118000, cset=[0xB], cclr=[0xE],
                 why="leaf L3: Scena10_Run4 at step 0x14 in area 128, at Scena10_StepHook's cell that starts it "
                     "there (FD 0, flag 0xB set, 0xE clear); step 0x15 sleeps once the transition is clear"),
    'y2b4': dict(donor='adult_ryu', chapter=13, state=2, run=1, step=2, area=0x7E, flags=1,
                 x=0x4E0000, z=0x2C8000, cset=[0],
                 why="leaf L4: Scena13_Run1 at step 2 in area 126 (flag 0 set, so the entry does not start run 1 "
                     "from step 0); at step 3's own position"),
    'y2b5': dict(donor='adult_ryu', chapter=13, state=2, run=4, step=0x1C, area=0x56, flags=3,
                 x=0x100000, z=0x98000, cset=[0xC, 0xD, 0xE],
                 why="leaf L5: Scena13_Run4 at step 0x1C in area 86 (flag 0xE set, so the entry calls no scene "
                     "in); at step 0x1D's own position"),
    'y2b6': dict(donor='adult_ryu', chapter=14, state=2, run=3, step=9, area=0x96, flags=5,
                 x=0x1C8000, z=0x148000, cset=[0xA, 0xB],
                 why="leaf L6: Scena14_Run3 at step 9 in area 150 (flags 0xA and 0xB set, so the entry calls no "
                     "scene in), where run 2's step 0x24 starts run 3"),
    'y2b7': dict(donor='adult_ryu', chapter=14, state=2, run=7, step=0x15, area=0xAC, flags=0x89,
                 x=0x208000, z=0x268000, cset=[0x12], cclr=[0x13],
                 why="leaf L7: Scena14_Run7 at step 0x15 in area 172 (flag 0x12 set, 0x13 clear: the entry does "
                     "nothing), where its step 0xF puts the party"),
}


def checksum(b):
    s = sum(b[:SUM_AT]) + sum(b[SUM_AT + 2:BLOCK])
    return s & 0xFFFF


def flag(b, base, n, on):
    i, m = base + (n >> 3), 1 << (n & 7)
    b[i] = (b[i] | m) if on else (b[i] & ~m & 0xFF)


def make(name, out_dir, donor_dir):
    c = CRAFTS[name]
    src = os.path.join(donor_dir, c['donor'] + '.DAT')
    b = bytearray(open(src, 'rb').read())
    if len(b) < BLOCK:
        sys.exit(f'{src}: {len(b)} bytes, not a game block')
    got = struct.unpack_from('<H', b, SUM_AT)[0]
    if got != checksum(b):
        sys.exit(f'{src}: its checksum does not follow the rule (+0x70 {got:#06x}); refusing to craft from it')
    b[0:16] = bytes(16)
    b[0], b[2], b[4], b[5] = c['chapter'], c['state'], c['run'] & 0xFF, c['step']
    b[0x20:0x24] = bytes(c.get('counters', [0, 0, 0, 0]))
    struct.pack_into('<H', b, 0x24, c['area'])
    b[0x27] = c['flags']
    struct.pack_into('<ii', b, 0x28, c['x'], c['z'])
    row = CHAPTER_ROWS + 8 * c['chapter']
    for n in c.get('cset', []):
        flag(b, row, n, True)
    for n in c.get('cclr', []):
        flag(b, row, n, False)
    for n in c.get('sset', []):
        flag(b, STORY, n, True)
    for n in c.get('sclr', []):
        flag(b, STORY, n, False)
    if 'key' in c:
        # A key item in the first free slot of the 32 (0x904554, KeyItem_Has).
        keys = b[KEY_ITEMS:KEY_ITEMS + 32]
        if c['key'] not in keys:
            b[KEY_ITEMS + keys.index(0)] = c['key']
    if isinstance(c.get('party'), list):
        # Both party lists set to the given member ids (names/characters.toml in the sibling: Garr 2,
        # Rei 4; adult Ryu 7), padded with 0xFF.
        ids = (c['party'] + [0xFF] * 3)[:3]
        b[PARTY:PARTY + 6] = bytes(ids + ids)
        # The party set (PartySet_Current 0x90412C, saved with its 0x80 bit): the row of the sprite-set
        # table at MoveScript_EffectArg + 0xC the load reads member sprites from. A member not in the
        # row walks Field_MemberSprite off the bank table (fight 35's first Garr-and-Rei craft, 2026-10-29).
        b[PARTY_SET] = 0x80 | c['party_set']
    if c.get('party') == 'saved':
        # The two party lists (0x904062, 0x904065) from the saved-party record (0x903A10..15),
        # as Scena13_SaveParty7 wrote it; refused when the record is empty.
        if all(x in (0, 0xFF) for x in b[SAVED:SAVED + 3]):
            sys.exit(f"{src}: no saved party at +{SAVED:#x} to restore")
        b[PARTY:PARTY + 6] = b[SAVED:SAVED + 6]
    struct.pack_into('<H', b, SUM_AT, checksum(b))
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, name + '.DAT')
    open(out, 'wb').write(b)
    print(f"{name}: from {c['donor']}, chapter {c['chapter']} state {c['state']} run {c['run']} step {c['step']:#x}, "
          f"area {c['area']} flags {c['flags']:#x} at ({c['x']:#x}, {c['z']:#x}) -> {out}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('verb', choices=('list', 'make'))
    ap.add_argument('names', nargs='*')
    ap.add_argument('--out', default=os.environ.get('BOF3X_RECIPE_SAVES') or SAVES)
    ap.add_argument('--donors', default=SAVES, help='where the donor saves are (default tools/recipe_saves)')
    a = ap.parse_args()
    if a.verb == 'list':
        for n, c in CRAFTS.items():
            print(f"{n:8} {c['donor']:14} {c['why']}")
        return
    names = list(CRAFTS) if a.names == ['all'] else a.names
    for n in names:
        if n not in CRAFTS:
            sys.exit(f'{n}: no such craft (list them with `list`)')
        make(n, a.out, a.donors)


if __name__ == '__main__':
    main()
