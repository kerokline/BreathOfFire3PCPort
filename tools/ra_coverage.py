"""Classify every PS1 RAM address a RetroAchievements set reads by how it maps to BOF3.exe.

usage: python -I tools/ra_coverage.py <RACache/Data dir> <game id>

The inputs are RALibretro's cache for the set (<id>.json, <id>-Notes.json,
<id>-Rich.txt), written when a disc is loaded there signed in. They are
RetroAchievements' work, not ours: read them where they lie, never copy them
into the repo. Reads only; prints a report to stdout.

Classes, best first (RANK):
  A block       inside the save block (US PSX 0x801448D8 = PC 0x9039E0, 0x10B0
                bytes, same offsets; character-record fields from +5 on sit
                4 bytes later on the PC - docs/save-editor-spec.md)
  B paired      a pair measured field by field (PAIRS below; symbols.toml's
                psx = names are the JP disc's and are not used)
  B rule        a pair from a record's layout rule: the base and the shift
                measured, the field itself not traced one by one
  B synth       no PC variable; the view answers a constant (the CD loader)
  C pairable    a variable named on both sides, its PC address not yet
                paired per field
  D unknown     nothing in either repo
  X no PC home  a character-record byte the PC record has no room for

RA's set is written against the US disc (SLUS-00422); our PSX names (the
sibling's symbols.toml) are the JP disc's (SLPS-00990), whose work area sits
4 bytes lower from JP 0x80143F44 on (the US disc has a byte at 0x80143F44
that the JP disc has not). Every address here is US.
See docs/retroachievements-feasibility.md, sections 2, 8 and 9.
"""
import json, re, sys, collections, io

sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
data_dir, gid = sys.argv[1], sys.argv[2]   # a third argument (symbols.toml, before 2026-12-08) is ignored

SIZE = {"H": 1, "": 2, " ": 2, "W": 3, "X": 4, "I": 2, "J": 3, "G": 4,
        "L": 1, "U": 1, "K": 1, "M": 1, "N": 1, "O": 1, "P": 1, "Q": 1,
        "R": 1, "S": 1, "T": 1}
OPER = re.compile(r"(f[FBHIMLX]|0x)([HXMNOPQRSTLUWKIJG ]?)([0-9a-fA-F]+)")
RANK = ["A block", "B paired", "B rule", "B synth", "C pairable", "D unknown", "X no PC home"]

# --- mappings (US PSX physical -> PC) --------------------------------------
# The save block: US SLUS_004.22 0x8014EAF8..0x8014EB14 clears 0x10B0 bytes
# from 0x801448D8 (feasibility doc 8).
BLOCK_PSX, BLOCK_PC, BLOCK_LEN = 0x1448D8, 0x9039E0, 0x10B0
CHR_OFF, CHR_STRIDE, CHR_N = 0x90, 0xA4, 8

# Measured pairs: (US base, length) -> (PC base, why). A read at base + k is
# PC base + k. Feasibility doc section 8 holds each one's evidence.
PAIRS = {
    (0x143B90, 4): (0x66C7E8, "Game_Mode u16, its sub-step u16"),
    (0x143BB0, 1): (0x66C7D8, "Field_Request"),
    (0x143F00, 2): (0x904EFC, "Game_AreaNumber"),
    (0x143F02, 1): (0x905BA2, "Field_InputFlags (area descriptor +0x32)"),
    (0x143F03, 1): (0x8034F1, "Cond_ByteFD, the zone id"),
    (0x143F04, 2): (0x802290, "the previous area"),
    (0x143F06, 1): (0x905E68, "the previous zone"),
    (0x143F22, 2): (0x905B80, "Field_StepCount (below the shift's start: US = JP)"),
    (0x146258, 2): (0x9039A2, "Field_ScriptFlags u16 (bit 8: ScriptFlags_Set40 / Clear40)"),
    (0x146864, 4): (0x903848, "the four script counters (MoveScript_Variable cases 3..6)"),
    (0x1490D8, 16 * 0x20): (0x904CE0, "Text_Records (16 x 0x20, text control 0x07 nn)"),
    (0x1462E0, 0x100): (0x904AA0, "battle globals (one offset; Battle_Init's 21 resets)"),
    (0x146870, 16): (0x8034E0, "Scenario state (live)"),
    (0x148330, 22 * 0x24): (0x803160, "window records (22 x 0x24)"),
    (0x1DB07C, 4): (0x675F88, "casino: stake / winnings"),
    (0x1DB0B4, 1): (0x675F8C, "casino: cursor / guess row"),
    (0x1DB0C4, 1): (0x675F95, "casino: slide counter"),
    (0x1F294D, 1): (0x939A40, "casino: state"),
    (0x1F294E, 1): (0x939A3F, "casino: step"),
}
# Pairs from reference shapes, not traced term for term (feasibility doc 8).
RULE_PAIRS = {
    (0x1DB080, 0x30): (0x675F98, "casino: cards, guesses, picks"),
    (0x1DB0B8, 1): (0x675F8D, "casino: cursor"),
    (0x1DB0BC, 1): (0x675F8E, "casino: turn"),
    (0x1DB0C0, 1): (0x675F8F, "casino: lost"),
}
# The CD loader: the PC loads synchronously (File_LoadDone 0x454810 returns 1).
SYNTH = {
    # One achievement tests the dword at 0x146490 for not 0 (the count and
    # the retry word after it): zero only at a load's first step. Not 0 here.
    (0x146490, 2): (0x12D, "CD watchdog counter: 0x12D, its limit (never 0)"),
    (0x146492, 2): (0, "CD retry countdown: 0"),
    (0x146494, 1): (3, "loader state: 3, done"),
}
# The sprite head: the first 0x74 bytes of an effect object, a battle party
# record and an enemy record, at the same offsets on the PC (records.h
# SpriteHead; the PC's head is 0x80 long, three floats added at +0x74).
HEAD_LEN = 0x74
# Effect objects: US 0x80143FC8 + 0x74 n, PC Effect_Objects 0x7E11E0 + 0x80 n.
EFFECT_PSX, EFFECT_STRIDE, EFFECT_PC, EFFECT_PC_STRIDE, EFFECT_N = 0x143FC8, 0x74, 0x7E11E0, 0x80, 20

# Enemy working records: US 0x801EB630 + 0x118 n, PC 0x93B960 + 0x128 n; an
# offset from +0x7C on is 0x10 later on the PC; +1..+3 (the state) the same.
ENEMY_PSX, ENEMY_STRIDE, ENEMY_PC, ENEMY_PC_STRIDE, ENEMY_N = 0x1EB630, 0x118, 0x93B960, 0x128, 8
# Battle party actor records: US 0x80145E90 + 0x140 k, PC 0x802D40 + 0x14C k.
PARTY_PSX, PARTY_STRIDE, PARTY_PC, PARTY_PC_STRIDE, PARTY_N = 0x145E90, 0x140, 0x802D40, 0x14C, 3


def in_table(table, a):
    for (base, ln), v in table.items():
        if base <= a < base + ln:
            return base, v
    return None, None


def classify(a, size):
    if BLOCK_PSX <= a < BLOCK_PSX + BLOCK_LEN:
        off = a - BLOCK_PSX
        r = off - CHR_OFF
        if 0 <= r < CHR_STRIDE * CHR_N:
            f = r % CHR_STRIDE
            if f < 5:
                return "A block", BLOCK_PC + off, f"char rec field +{f:#x}"
            if f + 4 >= CHR_STRIDE:
                return "X no PC home", None, f"char rec tail +{f:#x}"
            return "A block", BLOCK_PC + off + 4, f"char rec field +{f:#x} (+4 on PC)"
        return "A block", BLOCK_PC + off, f"block +{off:#x}"
    base, v = in_table(PAIRS, a)
    if base is not None:
        return "B paired", v[0] + (a - base), v[1]
    base, v = in_table(RULE_PAIRS, a)
    if base is not None:
        return "B rule", v[0] + (a - base), v[1]
    base, v = in_table(SYNTH, a)
    if base is not None:
        return "B synth", None, v[1]
    if EFFECT_PSX <= a < EFFECT_PSX + EFFECT_STRIDE * EFFECT_N:
        n, o = divmod(a - EFFECT_PSX, EFFECT_STRIDE)
        return "B rule", EFFECT_PC + EFFECT_PC_STRIDE * n + o, f"effect object {n} +{o:#x}"
    if ENEMY_PSX <= a < ENEMY_PSX + ENEMY_STRIDE * ENEMY_N:
        n, o = divmod(a - ENEMY_PSX, ENEMY_STRIDE)
        pc = ENEMY_PC + ENEMY_PC_STRIDE * n
        if o >= 0x7C:
            return "B rule", pc + o + 0x10, f"enemy {n} +{o:#x} (PC +{o + 0x10:#x})"
        if o < HEAD_LEN:
            return "B rule", pc + o, f"enemy {n} head +{o:#x}"
        return "C pairable", None, f"enemy {n} +{o:#x} (between the head and the kind)"
    if PARTY_PSX <= a < PARTY_PSX + PARTY_STRIDE * PARTY_N:
        k, o = divmod(a - PARTY_PSX, PARTY_STRIDE)
        pc = PARTY_PC + PARTY_PC_STRIDE * k
        if o < HEAD_LEN:
            return "B rule", pc + o, f"party {k} head +{o:#x}"
        if 0x74 <= o <= 0x78 or o >= 0x118:
            return "B rule", pc + o + 0xC, f"party {k} +{o:#x} (PC +{o + 0xC:#x})"
        if 0x79 <= o < 0x114:
            return "B rule", pc + o + 0x10, f"party {k} +{o:#x} (PC +{o + 0x10:#x})"
        if 0x114 <= o < 0x118:
            return "X no PC home", None, f"party {k} char rec tail +{o:#x}"
    return "D unknown", None, ""


# --- the set ----------------------------------------------------------------
st = json.load(open(f"{data_dir}/{gid}.json", encoding="utf-8"))
notes = {int(n["Address"], 16): n["Note"] for n in json.load(open(f"{data_dir}/{gid}-Notes.json", encoding="utf-8"))}

uses = collections.defaultdict(set)    # addr -> achievement ids
sizes = collections.defaultdict(set)
pointer_ach = set()
ach_cats = {}
for s in st["Sets"]:
    for ach in s["Achievements"]:
        cats = set()
        worst = collections.defaultdict(set)
        for cond in re.split(r"_|(?<=[0-9a-fA-F.])S(?=[A-Za-z]:|[dpbv~]?0x|f)", ach["MemAddr"]):
            if cond.startswith("I:"):
                pointer_ach.add(ach["ID"])
            # AddSource/SubSource/AddAddress/Remember use only the left
            # operand; editors pad the right with 0xH000000, which is no read.
            if cond[:2] in ("A:", "B:", "I:", "K:"):
                cond = re.split(r"[=!<>*/&^%+-]", cond[2:], maxsplit=1)[0]
            for m in OPER.finditer(cond):
                a = int(m.group(3), 16)
                sz = SIZE.get(m.group(2), 4) if m.group(1) == "0x" else 4
                uses[a].add(ach["ID"]); sizes[a].add(sz)
                c = classify(a, sz)[0]
                cats.add(c)
                worst[c].add(a)
        ach_cats[ach["ID"]] = (ach["Title"], cats, worst)

rich = open(f"{data_dir}/{gid}-Rich.txt", encoding="utf-8").read()
rich_addrs = {int(m.group(3), 16) for m in OPER.finditer(rich)}

# --- report -------------------------------------------------------------------
print(f"achievements {len(ach_cats)}, distinct addresses {len(uses)}, rich-presence addresses {len(rich_addrs)}")
print(f"achievements using AddAddress (pointer) chains: {len(pointer_ach)}")
byc = collections.Counter()
rows = []
for a in sorted(uses):
    c, pc, why = classify(a, max(sizes[a]))
    byc[c] += 1
    rows.append((c, a, pc, why, len(uses[a]), notes.get(a, "")))
print("addresses by class:", dict(sorted(byc.items())))
ac = collections.Counter()
for t, cats, _ in ach_cats.values():
    worst = max(cats, key=RANK.index) if cats else "none"
    ac[worst] += 1
print("achievements by worst class:", dict(sorted(ac.items())))
print("rich presence by class:", collections.Counter(classify(a, 1)[0] for a in rich_addrs))
print()
for c, a, pc, why, n, note in rows:
    pcs = f"{pc:#08x}" if pc is not None else "-"
    print(f"{c:13} psx {a:#08x} pc {pcs:9} used {n:3} {why:34} | {note.splitlines()[0][:90] if note else ''}")
print("\nrich-presence addresses:")
for a in sorted(rich_addrs):
    c, pc, why = classify(a, 1)
    print(f"  {c:13} {a:#08x} {why} | {notes.get(a,'').splitlines()[0][:80] if notes.get(a) else ''}")
print("\nachievements with an address not A or B paired:")
for i, (t, cats, worst) in ach_cats.items():
    if cats - {"A block", "B paired"}:
        bad = {c: " ".join(f"{a:#x}" for a in sorted(v)) for c, v in worst.items() if c not in ("A block", "B paired")}
        print(f"  {i} {t}: {bad}")
