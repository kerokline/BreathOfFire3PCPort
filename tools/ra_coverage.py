"""Classify every PS1 RAM address a RetroAchievements set reads by how it maps to BOF3.exe.

usage: python -I tools/ra_coverage.py <RACache/Data dir> <game id> symbols.toml

The inputs are RALibretro's cache for the set (<id>.json, <id>-Notes.json,
<id>-Rich.txt), written when a disc is loaded there signed in. They are
RetroAchievements' work, not ours: read them where they lie, never copy them
into the repo. Reads only; prints a report to stdout.

Classes, best first:
  A block       inside the save block (PSX 0x801448D4 = PC 0x9039E0, 0x10B0
                bytes, same offsets; character-record fields from +5 on sit
                4 bytes later on the PC - docs/save-editor-spec.md)
  B named       a pair written down in symbols.toml (psx =) or in EXTRA below
  C enemy rec   the enemy working records (PSX stride 0x118, PC 0x128): a
                per-field map is owed
  C pairable    a variable named on both sides, its PC address not yet
                paired per field
  D unknown     nothing in either repo
  X no PC home  a character-record byte the PC record has no room for
See docs/retroachievements-feasibility.md.
"""
import json, re, sys, collections, io

sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
data_dir, gid, sym_path = sys.argv[1], sys.argv[2], sys.argv[3]

SIZE = {"H": 1, "": 2, " ": 2, "W": 3, "X": 4, "I": 2, "J": 3, "G": 4,
        "L": 1, "U": 1, "K": 1, "M": 1, "N": 1, "O": 1, "P": 1, "Q": 1,
        "R": 1, "S": 1, "T": 1}
OPER = re.compile(r"(f[FBHIMLX]|0x)([HXMNOPQRSTLUWKIJG ]?)([0-9a-fA-F]+)")

# --- mappings -------------------------------------------------------------
BLOCK_PSX, BLOCK_PC, BLOCK_LEN = 0x1448D4, 0x9039E0, 0x10B0
CHR_OFF, CHR_STRIDE, CHR_N = 0x90, 0xA4, 8

named = {}  # psx phys addr -> (pc, name)
txt = open(sym_path, encoding="utf-8").read()
for blk in txt.split("[[data]]")[1:]:
    pc = re.search(r"^pc = (0x[0-9A-Fa-f]+)", blk, re.M)
    px = re.search(r"^psx = (0x[0-9A-Fa-f]+)", blk, re.M)
    nm = re.search(r'^name = "([^"]+)"', blk, re.M)
    if pc and px:
        p = int(px.group(1), 16)
        if 0x80000000 <= p < 0x80200000:
            named[p & 0x1FFFFF] = (int(pc.group(1), 16), nm.group(1) if nm else "?")

# pairs stated in our source headers / docs but not in symbols.toml
EXTRA = {
    0x14686C: (0x8034E0, 16, "Scenario state (live)"),
    0x143F00: (0x904EFC, 2, "Game_AreaNumber"),
    0x1462E4: (0x904AA8, 2, "Battle round flags"),
    0x1462E6: (0x904AAA, 2, "EventBattle_Id"),
    0x146324: (0x904AE8, 1, "Battle won byte"),
    0x146328: (0x904AEC, 4, "Battle_ExpTotal"),
    0x14632C: (0x904AF0, 4, "Battle zenny total"),
    0x146330: (0x904AF4, 0x20, "Battle drop items"),
    0x146350: (0x904B14, 0x20, "Battle drop counts"),
    0x1463D8: (0x939F00, 1, "Encounter_Slots"),
    0x143F22: (0x905B80, 2, "Field_StepCount"),
    0x146254: (0x9039A2, 1, "Field_ScriptFlags"),
}
ENEMY_PSX, ENEMY_STRIDE = 0x1EB620, 0x118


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
    for base, (pc, nm) in named.items():
        if base == a:
            return "B named", pc, nm
    for base, (pc, ln, nm) in EXTRA.items():
        if base <= a < base + ln:
            return "B named", pc + (a - base), nm
    if ENEMY_PSX <= a < ENEMY_PSX + ENEMY_STRIDE * 8:
        return "C enemy rec", None, f"enemy {(a-ENEMY_PSX)//ENEMY_STRIDE} +{(a-ENEMY_PSX)%ENEMY_STRIDE:#x}"
    # known on both sides in kind, PC pair not yet written down per field
    for lo, hi, why in ((0x145E8C, 0x146250, "battle party actor records"),
                        (0x1462E0, 0x146304, "battle phase/globals run"),
                        (0x143F02, 0x143F04, "area flags / Field_InputFlags"),
                        (0x143B90, 0x143B91, "Game_Mode (PC 0x66C7E8)"),
                        (0x148330, 0x148334, "message window rect"),
                        (0x146490, 0x146491, "File_LoadDone state")):
        if lo <= a < hi:
            return "C pairable", None, why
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
    worst = max(cats) if cats else "none"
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
print("\nachievements touching C/D:")
for i, (t, cats, worst) in ach_cats.items():
    if cats & {"C enemy rec", "C pairable", "D unknown", "X no PC home"}:
        bad = {c: " ".join(f"{a:#x}" for a in sorted(v)) for c, v in worst.items() if c[0] in "CDX"}
        print(f"  {i} {t}: {bad}")
