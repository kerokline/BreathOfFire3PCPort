#!/usr/bin/env python3
"""Read BOF3X_TASKCENSUS files (src/hook/task_census.cpp; docs/state-by-name-round.md 2).

    python3 tools/task_census.py --elf build-linux-x86_64/bof3x RUN.tsv [RUN.tsv ...]
    python3 tools/task_census.py --elf ... --tsv OUT.tsv RUN.tsv ...

A census file has one row per (task, chain of return addresses) with the frames
the task stood there at the frame boundary, and one row per combination of the
four tasks' sites. This names each address by the function of ours that holds
it (`nm` on the ELF, rebased by the run's #module base when the ELF is PIE, as the based build is; a run's
addresses are the file's), and prints, per run:

  - each site: frames, stack depth, the function that called Task_Sleep and the
    two candidates above it (a candidate above a task's entry frame is stale:
    the depth is the measure, the names are a reading aid);
  - with --flat NAME[,NAME...], the frames by how every live task stood: all in
    one of the named functions ("flat": a place a resume entry can stand for),
    or at least one elsewhere ("nested"). A task created and not yet run
    ("fresh") counts as flat: its place is its entry.

Over all runs it prints each yielding function once, with its frames, the runs
that reach it and its depths. Which functions are flat is a reading of the
source, not of the depth: the list is the caller's.

The yield word (src/hook/task_yield.h; docs/state-by-name-sites.md). A file
written by a build with the yield word has, per row, the site the task carried
at those frames (0: none) and the build's site list. Then, with --sites, the
chain and the word are checked against each other, both ways:

  - a row is "flat" by its chain when Task_Sleep was called by Task_YieldAt
    and Task_YieldAt by a function listed for a site (SITE_FUNCTIONS below:
    the body, its loop and its resume entry; the names are the source's);
  - every frame on which each live task is flat by its chain or fresh must
    carry, for each such task, the site its chain names ("a flat frame with
    no site" otherwise), and every row that carries a site must be flat by
    its chain at that very site ("a site the chain does not agree with"); a
    fresh row (created, not yet run) must carry none;
  - it prints the frames per site and task, and every disagreement.

The frame list (unit Y2a; task_yield.h FRAMES; docs/yield-site-record.md). A row
at site 27 also carries its packed list, and the file the build's frame rows.
With --sites each frame of the list must be found in the chain, in the list's
order (innermost first), by the functions FRAME_FUNCTIONS lists for its id, and
the chain must end in Field_Task's loop or a resume entry of task 0 ("a frame
the chain does not hold" otherwise). A frame with no function listed here is a
disagreement too: the unit that adds a row adds its functions.

With --callers, the nested rows (a task that is neither fresh nor, by its chain,
at a site) are tallied over all runs by their whole chain, named from the
yielding function up to the task body, innermost first, one return address a
name: where a nested yield's place is, caller by caller (B2,
docs/state-by-name-sites.md 8). Words above the body are stale and are cut at
the first task body (BODIES below).

With --list-runs SITE[,SITE...], it also lists the runs of frames (by
Frame_Counter) on which some task carried one of those sites: where to take a
quicksave that stands there.

Addresses of our code, names, counts and depths only: no game data.
"""
import argparse
import bisect
import collections
import os
import subprocess
import sys


def symbols(elf):
    out = subprocess.run(["nm", "-C", "--defined-only", elf], check=True, capture_output=True, text=True).stdout
    table = []
    for line in out.splitlines():
        parts = line.split(" ", 2)
        if len(parts) == 3 and parts[1] in "tTwW":
            table.append((int(parts[0], 16), parts[2]))
    table.sort()
    return [a for a, _ in table], [n for _, n in table]


# The functions whose own yield each site stands for (task_yield.h kSites),
# by the name nm -C gives them with the namespace and the parameters taken
# off: the body, the loop the body and the resume entry share, and the resume
# entry (the compiler may inline a loop into either).
SITE_FUNCTIONS = {
    1: {"Field_Task", "FieldTaskLoop", "ResumeFieldTask"},
    2: {"TitleTask_Run", "TitleTaskRunLoop", "ResumeTitleTaskRun"},
    3: {"Title_Task", "TitleTaskLoop", "ResumeTitleTask"},
    4: {"Transition_FadeSub", "FadeSubLoop", "ResumeFadeSub"},
    5: {"Transition_FadeAdd", "FadeAddLoop", "ResumeFadeAdd"},
    6: {"SwingOut", "SwingOutLoop", "ResumeSwingOut"},
    7: {"SwingIn", "SwingInOpenLoop", "ResumeSwingInOpen"},
    8: {"SwingIn", "SwingInOpenLoop", "SwingInTurnLoop", "ResumeSwingInTurn"},
    26: {"Transition_Kind20", "Kind20Loop", "ResumeKind20"},   # Y1: task 2's kind 20, the fades' shape
    28: {"Scena17_EndTask", "Scena17EndTaskLoop", "ResumeScena17EndTask"},   # Y2a: the loop after the roll, site 1's shape
}
# Unit Y2a: the frame list (site 27). A leaf yields through Task_YieldFrames, which calls Task_YieldAt (or, with
# no path, the sleep itself: then the row carries no site and is nested). The functions whose frame each id is -
# the function that holds the marked call, and those the compiler may inline it into. Each unit that adds rows to
# task_yield.h's kFrames adds them here (docs/yield-site-record.md 8.3); a list naming an id with no entry here
# disagrees.
MODE5_STEPS = {"GameMode5_TurnSense", "GameMode5_Turn", "GameMode5_ToPlaces", "GameMode5_Load", "GameMode5_Script",
               "GameMode5_Place", "GameMode5_Leave"}
YIELD_FRAMES = "Task_YieldFrames"
SITE_FRAMES = 27
FRAME_FUNCTIONS = {
    # Unit Y2b, the scenes (docs/yield-site-record.md 9). A frame's marked call is in the function itself; on a
    # resume it is the rest that holds the frames outside the leaf, so the rest's name stands for it too.
    9: {"Field_FrameScripted", "FrameScriptedAfterDispatch"},
    23: {"Field_ModeDispatch", "ModeDispatchAfterSlot0"},
    24: {"GameMode_Field", "FieldAfterDispatch"},
    103: {"Scena10_Run4"},      # L3, step 0x15
    104: {"Scena13_Run1"},      # L4, step 2
    105: {"Scena13_Run4"},      # L5, step 0x1C
    106: {"Scena14_Run3"},      # L6, step 9
    107: {"Scena14_Run7"},      # L7, step 0x15
    108: {"Scena17_Outro00"},   # L8
    # Unit Y2c, the objects (docs/yield-site-record.md 10). Each rest calls the next marked call, so a call can lie in
    # the frame's own function or in any rest before it that the compiler inlined into it.
    3: {"Field_Frame"},
    4: {"Field_Frame", "FieldFrameAfterExtra"},
    5: {"Field_Frame", "FieldFrameAfterExtra", "FieldFrameAfterMembers"},
    6: {"Field_FrameScripted", "FrameScriptedAfterDispatch"},
    7: {"Field_FrameScripted", "FrameScriptedAfterDispatch", "ScriptedAfterExtra"},
    8: {"Field_FrameScripted", "FrameScriptedAfterDispatch", "ScriptedAfterExtra", "ScriptedAfterMembers"},
    10: {"Field_ObjectsFrame", "ObjectsFrom", "ObjectsFrameAfterIdle"},
    11: {"Party_ExtraFrame", "ExtraFrom", "ExtraFrameAfterIdle"},
    12: {"Field_ObjectIdle"},
    13: {"Field_ObjectTrigger"},
    15: {"BattleFrames", "BattleFramesAt"} | MODE5_STEPS,
    16: {"GameMode5_TurnSense", "BattleFramesAt"},
    17: {"GameMode5_Turn", "BattleFramesAt"},
    18: {"GameMode5_ToPlaces", "BattleFramesAt"},
    19: {"GameMode5_Load", "BattleFramesAt"},
    20: {"GameMode5_Script", "BattleFramesAt"},
    21: {"GameMode5_Place", "BattleFramesAt"},
    22: {"GameMode5_Leave", "BattleFramesAt"},
    25: {"GameMode_Field", "FieldAfterDispatch"},
    29: {"FieldWaitPass", "FieldWaitLoop", "Field_WaitTransition", "WaitResume", "FieldWaitAfterFrame"},
    30: {"Shop_Open"},
    102: {"Scena03_GiveFlier", "Scena03GiveFlierAfterSleep"},   # L2
    # Unit Y2d, the leader (docs/yield-site-record.md 12).
    1: {"Field_MembersFrame"},
    31: {"GameMode8_Frame"},
    32: {"GameMode8_Enter"},
    101: {"FishingPanel_S8Leave"},   # L1
}
# A list resumed by site 27 is put back as the task's marks, and each frame's rest is called by the walk after the
# rest inside it returns: a leaf whose rest yields again (L2's wait) records the frames outside it while only the
# walk stands for them in the chain. So a frame may also be found at the walk's word.
FRAMES_WALK = {"FramesWalk", "Task_ResumeFrames"}
FRAMES_RESUME = "ResumeFrames"   # site 27's resume entry: task 0's body, which makes Field_Task's pass end too
# Field_Task's pass end is its own function since B2; the nested sites' resume entries make it too, and a
# compiler may inline it into any of them, so each can call Task_YieldAt for site 1.
NESTED_RESUME = {9: "ResumeWaitEnter", 10: "ResumeWaitToMenu", 11: "ResumeWaitArea", 12: "ResumeWaitMenuBack",
                 13: "ResumeMenuWaitOpen", 14: "ResumeMenuWaitClose", 15: "ResumeMenuLeaveSleep"}
# Unit Y1's nested sites (task_yield.h 16..25; docs/state-by-name-sites.md Part Y1): the mode steps of modes 8, 9
# and 10. Each is named from two ends of the chain: the function that called Task_YieldAt holds some sites (its own
# yields and those the compiler may inline into it, Y1_HOLDS), and the first anchor above it - the step, or a resume
# entry - reaches some sites (Y1_ANCHORS); the chain names the sites in both. Where inlining merges two yields of
# one step into one function the answer is a set, and the return address tells them apart (the notes pin it).
Y1_RESUME = {16: "ResumeWaitWordMode9Enter", 17: "ResumeWaitWordMode10Enter", 18: "ResumeWaitWordMode8Leave",
             19: "ResumeWaitWordMode9Leave", 20: "ResumeMenuModeSleep1Mode9", 21: "ResumeMenuModeSleep2Mode9",
             22: "ResumeMenuModeSleep1Mode10", 23: "ResumeMenuModeSleep2Mode10", 24: "ResumeMode9LeaveSleep1",
             25: "ResumeMode9LeaveSleep2"}
Y1_ANCHORS = {
    "GameMode9_Enter": {16, 20, 21}, "GameMode10_Enter": {17, 22, 23}, "GameMode8_Leave": {18},
    "GameMode9_Leave": {19, 24, 25},
    # a resume entry: the sites the rest after its yield reaches
    "ResumeWaitWordMode9Enter": {16, 20, 21}, "ResumeWaitWordMode10Enter": {17, 22, 23},
    "ResumeWaitWordMode8Leave": {18}, "ResumeWaitWordMode9Leave": {19},
    "ResumeMenuModeSleep1Mode9": {21}, "ResumeMenuModeSleep2Mode9": set(),
    "ResumeMenuModeSleep1Mode10": {23}, "ResumeMenuModeSleep2Mode10": set(),
    "ResumeMode9LeaveSleep1": {25, 19}, "ResumeMode9LeaveSleep2": {19},
}
Y1_HOLDS = {
    "WaitWord": {16, 17, 18, 19},
    "MenuModeAfterSleep1": {21, 23}, "MenuModeAfterWait": {20, 21, 22, 23}, "MenuModeEnter": {16, 17, 20, 21, 22, 23},
    "Mode9LeaveAfterSleeps": {19}, "Mode9LeaveAfterSleep1": {25, 19},
}
for _anchor, _sites in Y1_ANCHORS.items():
    Y1_HOLDS[_anchor] = set(_sites)
SITE_FUNCTIONS[1] = (SITE_FUNCTIONS[1] | {"FieldTaskPassEnd", FRAMES_RESUME} | set(NESTED_RESUME.values())
                     | set(Y1_RESUME.values()))

# Group B2's nested sites (task_yield.h 9..15; docs/state-by-name-sites.md 8). A wait's own yield is
# Task_YieldAt called by WaitSleep or by the wait's pass, loop or body (any may be inlined into the next); its
# kind is the first Field_/Menu_ wait function in the chain, and its caller the first caller function above
# that (the step, a function of the step's tail, or the resume entry). A resume entry names its site alone.
# GameMode_Field holds two sites (10, 11): the chain names both, and the return address tells them apart
# (--callers prints it; the notes pin it against the disassembly).
FIELD_WAIT = {"FieldWaitPass", "FieldWaitLoop", "Field_WaitTransition"}
MENU_WAIT = {"MenuWaitPass", "MenuWaitLoop", "Menu_WaitTransition"}
WAIT_GLUE = {"WaitSleep", "WaitResume"}
NESTED_WAITS = {   # site -> (the wait's functions, its callers)
    9: (FIELD_WAIT, {"GameMode_Enter"}),
    10: (FIELD_WAIT, {"GameMode_Field"}),
    11: (FIELD_WAIT, {"GameMode_Field"}),
    12: (FIELD_WAIT, {"GameMode3_Leave", "MenuCloseAfterSleep", "MenuCloseAfterWait", "ResumeMenuWaitClose",
                      "ResumeMenuLeaveSleep"}),
    13: (MENU_WAIT, {"GameMode3_Enter"}),
    14: (MENU_WAIT, {"GameMode3_Leave"}),
}
# A wait inlined whole into its caller (Field_WaitTransition, its loop and WaitSleep all in the caller's body): the
# caller calls Task_YieldAt itself, and no wait function is left in the chain. Each caller listed here has no other
# Task_YieldAt of its own, so the call names the site. MenuCloseAfterSleep: since Y2c (2026-12-05) the Linux build
# inlines site 12's wait there; its load waits (WaitLoad) call Task_Sleep, not Task_YieldAt.
WAIT_INLINED = {"MenuCloseAfterSleep": 12}
# Site 15, GameMode3_Leave's own sleep: Task_YieldAt called by MenuCloseAfterWait, or by what it is inlined into.
SLEEP_15 = {"MenuCloseAfterWait", "GameMode3_Leave", "ResumeMenuWaitClose"}
NESTED_CALLERS = set().union(*(c for _, c in NESTED_WAITS.values())) | set(NESTED_RESUME.values())
YIELD_AT = "Task_YieldAt"
# The task bodies and their loops and resume entries: a chain's words past the first of these are above the task's
# first frame, so stale (--callers cuts there).
BODIES = (set().union(*SITE_FUNCTIONS.values()) - {"FieldTaskPassEnd"}) | set(NESTED_RESUME.values()) | set(Y1_RESUME.values())
# The bodies a frame list may stand under: Field_Task's loop and task 0's resume entries (each ends in that loop).
FIELD_BODIES = {"Field_Task", "FieldTaskLoop", "ResumeFieldTask", FRAMES_RESUME} | set(NESTED_RESUME.values()) | set(Y1_RESUME.values())


def frames_of(packed_hex, frame_rows):
    """A packed frame list (hex of the site's 16 bytes) as [(id, locals bytes)], innermost first; or a string
    saying why it is none, by the file's frame rows (id -> {"bytes", ...})."""
    try:
        b = bytes.fromhex(packed_hex)
    except ValueError:
        return f"not hex: {packed_hex!r}"
    if len(b) != 16 or b[0] == 0:
        return f"{len(b)} bytes, count {b[0] if b else '-'}"
    out, at = [], 1
    for _ in range(b[0]):
        if at >= len(b) or b[at] not in frame_rows:
            return f"frame {b[at] if at < len(b) else '-'} is no row of the build's"
        n = frame_rows[b[at]]["bytes"]
        out.append((b[at], b[at + 1:at + 1 + n]))
        at += 1 + n
    if any(b[at:]):
        return "bytes after the frames"
    return out


def frames_in_chain(frames, fns):
    """Whether each frame of a list (innermost first) is in the chain `fns` (names innermost first, cut at the task
    body) in that order, each by a function FRAME_FUNCTIONS lists for it, under a field body. None, or why not."""
    names = [base_name(f) for f in fns]
    at = 0
    for fid, _ in frames:
        want = FRAME_FUNCTIONS.get(fid)
        if not want:
            return f"frame {fid} has no function listed in FRAME_FUNCTIONS"
        hit = next((i for i in range(at, len(names)) if names[i] in want or names[i] in FRAMES_WALK), None)
        if hit is None:
            return f"frame {fid} ({'/'.join(sorted(want))}) is not in the chain after word {at}"
        at = hit   # two frames of one function (a wait and its caller inlined) may share a word
    if not names or names[-1] not in FIELD_BODIES:
        return f"the chain ends in {names[-1] if names else 'nothing'}, no field body"
    return None


def base_name(fn):
    """A function's name without its namespaces and parameters: what SITE_FUNCTIONS holds."""
    if "(" in fn and fn.endswith(")"):
        depth = 0
        for i in range(len(fn) - 1, -1, -1):
            depth += {")": 1, "(": -1}.get(fn[i], 0)
            if depth == 0:
                fn = fn[:i]
                break
    fn = fn.replace("(anonymous namespace)::", "")
    return fn.rsplit("::", 1)[-1]


def name_of(addrs, names, a):
    i = bisect.bisect_right(addrs, a) - 1
    if i < 0:
        return f"{a:#x}"
    return f"{names[i]}+{a - addrs[i]:#x}"


def read(path):
    sites, frames, meta, yields, runs, frame_rows = {}, [], {}, {}, [], {}
    for line in open(path, encoding="utf-8"):
        f = line.rstrip("\n").split("\t")
        if f[0] == "#module":
            meta = {"base": int(f[1], 16), "extent": int(f[2], 16), "frames": int(f[4]), "slice": int(f[6], 16)}
        elif f[0] == "#yieldsite":
            yields[int(f[1])] = {"name": f[2], "bytes": int(f[3])}
        elif f[0] == "#yieldframe":
            frame_rows[int(f[1])] = {"name": f[2], "bytes": int(f[3]), "leaf": f[4] == "1",
                                     "outer": [int(x) for x in f[5].split(",") if x] if len(f) > 5 else []}
        elif f[0] == "site":
            sites[(int(f[1]), int(f[2]))] = {
                "frames": int(f[3]), "first": int(f[4]), "min": int(f[5], 16), "max": int(f[6], 16),
                "fresh": int(f[7]), "modes": f[8], "chain": [int(x, 16) for x in f[9].split()],
                "yield": int(f[10]) if len(f) > 10 else None,
                "list": f[11] if len(f) > 11 and f[11] != "-" else None}
        elif f[0] == "frame":
            frames.append(([int(x) for x in f[1:5]], int(f[5])))
        elif f[0] == "run":
            runs.append({"first": int(f[1]), "frames": int(f[2]), "rows": [int(x) for x in f[3:7]],
                         "yields": [int(x) for x in f[7:11]]})
    return meta, sites, frames, yields, runs, frame_rows


def chain_site(fns):
    """The sites a chain's own yield can be at, by its names (empty: none). `fns` is the chain innermost first, cut
    at the task body. Task_Sleep called by Task_YieldAt, called by a function listed for a flat site; or, for a
    nested site (B2), the wait's functions and its caller as NESTED_WAITS has them. A function listed for two
    sites (SwingIn's two loops when inlined; GameMode_Field's two waits) gives a set."""
    # Y2b: Task_YieldAt is in Task_YieldFrames' file, and the Linux build inlines it there, so a leaf's yield is
    # the sleep called by Task_YieldFrames itself (measured 2026-12-04, docs/yield-site-record.md 9.2).
    if fns and base_name(fns[0]) == YIELD_FRAMES:
        return {SITE_FRAMES}
    if len(fns) < 2 or base_name(fns[0]) != YIELD_AT:
        return set()
    names = [base_name(f) for f in fns]
    out = {sid for sid, fset in SITE_FUNCTIONS.items() if names[1] in fset}
    if names[1] in SLEEP_15:
        out.add(15)
    if names[1] in WAIT_INLINED:
        out.add(WAIT_INLINED[names[1]])
    # Y2a: a leaf's yield, Task_YieldAt called by Task_YieldFrames (or by the leaf it is inlined into: then the
    # chain names no site and the row disagrees until the leaf is listed in SITE_FUNCTIONS[27]).
    if names[1] == YIELD_FRAMES or names[1] in SITE_FUNCTIONS.get(SITE_FRAMES, ()):
        out.add(SITE_FRAMES)
    # a nested wait: Task_YieldAt called by the wait's glue or its own functions. WaitSleep is often inlined into
    # the loop, and a stale word (a return address left in the loop's frame by a call it made, Menu_Frame's) can
    # then lie between Task_YieldAt and the loop: the wait's functions are looked for in the three words above.
    near = names[1:4]
    if any(n in WAIT_GLUE | FIELD_WAIT | MENU_WAIT for n in near):
        kind = next((n for n in names[1:] if n in FIELD_WAIT | MENU_WAIT), None)
        at = names.index(kind) + 1 if kind else 1
        caller = next((n for n in names[at:] if n in NESTED_CALLERS), None)
        for sid, (wait, callers) in NESTED_WAITS.items():
            if caller == NESTED_RESUME[sid] or (caller in callers and kind in wait):
                out.add(sid)
    # Y1: the yielder's sites, narrowed by the first anchor at or above it. As for the waits, a stale word (the
    # frame callback's return, Field_LoadingFrame's; an old Boot_Task word) can lie between Task_YieldAt and the
    # yielder, so the yielder is the first function of Y1_HOLDS in the three words above.
    yielder = next((n for n in names[1:4] if n in Y1_HOLDS), None)
    if yielder is not None:
        anchor = next((n for n in names[names.index(yielder):] if n in Y1_ANCHORS), None)
        if anchor is not None:
            out |= Y1_HOLDS[yielder] & Y1_ANCHORS[anchor]
    return out


def cut_at_body(fns):
    """A named chain up to and including its first task body (BODIES): the words above are stale."""
    out = []
    for f in fns:
        out.append(f)
        if base_name(f) in BODIES:
            break
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--elf", required=True, help="the ELF the runs were made with")
    ap.add_argument("--flat", default="", help="functions whose own yield a resume entry can stand for, by name")
    ap.add_argument("--tsv", help="also write every site of every run as one table")
    ap.add_argument("--sites", action="store_true", help="check the yield word against the chain (the A2 census)")
    ap.add_argument("--callers", action="store_true", help="tally the nested rows by their whole named chain")
    ap.add_argument("--list-runs", default="", help="list the runs of frames that carry these site ids")
    ap.add_argument("runs", nargs="+")
    a = ap.parse_args()
    addrs, names = symbols(a.elf)
    with open(a.elf, "rb") as f:   # e_type at 16: 3 is ET_DYN, a PIE
        elf_pie = f.read(18)[16] == 3
    flat_names = {x for x in a.flat.split(",") if x}
    want_runs = {int(x) for x in a.list_runs.split(",") if x}
    rows = []
    total = collections.Counter()
    by_fn = {}
    per_site = collections.Counter()      # (task, site) -> frames, over all runs
    disagree_total = collections.Counter()
    callers = {}   # (task, named chain) -> {"frames", "routes": Counter, "min", "max", "modes"}
    for path in a.runs:
        meta, sites, frames, ysites, runs, frame_rows = read(path)
        route = os.path.splitext(os.path.basename(path))[0]
        lo, hi = meta["base"], meta["base"] + meta["extent"]
        # The based ELF is linked PIE (docs/wide-image-stage-d.md, WD1-l): nm gives offsets from the module, which
        # the run loaded at the #module base. A fixed-address build (the narrow ELF) gives addresses at the base.
        rel = meta["base"] if elf_pie else 0
        print(f"== {route}: {meta['frames']} frames, slice {meta['slice']:#x}")
        kind = {}
        for (task, sid), s in sorted(sites.items(), key=lambda kv: (kv[0][0], -kv[1]["frames"])):
            chain = [name_of(addrs, names, x - rel) if lo <= x < hi else f"{x:#x}" for x in s["chain"][:3]]
            fn = chain[0].rsplit("+", 1)[0]
            if base_name(fn) == YIELD_AT and len(chain) > 1:   # the body that called Task_YieldAt is the place
                fn = chain[1].rsplit("+", 1)[0]
            fresh = s["fresh"] == s["frames"]
            if a.sites and not flat_names:   # flat by the chain: Task_YieldAt called by a site's function
                raw = [name_of(addrs, names, x - rel).rsplit("+", 1)[0] if lo <= x < hi else f"{x:#x}" for x in s["chain"]]
                is_flat = bool(chain_site(cut_at_body(raw)))
            else:
                is_flat = fn in flat_names
            k = "fresh" if fresh else ("flat" if is_flat else "nested")
            kind[(task, sid)] = k
            if a.callers and k == "nested":
                named = []
                for x in s["chain"]:
                    nm = base_name(name_of(addrs, names, x - rel).rsplit("+", 1)[0]) if lo <= x < hi else f"{x:#x}"
                    off = f"+{x - rel - addrs[bisect.bisect_right(addrs, x - rel) - 1]:#x}" if lo <= x < hi else ""
                    named.append(nm + off)
                    if nm in BODIES:
                        break
                c = callers.setdefault((task, tuple(named)), {"frames": 0, "routes": collections.Counter(),
                                                               "min": s["min"], "max": s["max"], "modes": set()})
                c["frames"] += s["frames"]
                c["routes"][route] += s["frames"]
                c["min"], c["max"] = min(c["min"], s["min"]), max(c["max"], s["max"])
                c["modes"].update(x for x in s["modes"].split(",") if x)
            y = s["yield"]
            ytext = "" if y is None else f"yield {y}:{ysites.get(y, {}).get('name', '?') if y else '-'}  "
            print(f"  task {task} site {sid:>3} {k:<6} {s['frames']:>7} frames  depth {s['min']:#x}..{s['max']:#x}  "
                  f"modes {s['modes']:<10} {ytext}{' < '.join(chain)}")
            rows.append((route, task, sid, k, s["frames"], s["first"], s["min"], s["max"], s["modes"], " < ".join(chain)))
            if not fresh:
                e = by_fn.setdefault((task, fn), {"frames": 0, "routes": set(), "min": s["min"], "max": s["max"]})
                e["frames"] += s["frames"]
                e["routes"].add(route)
                e["min"], e["max"] = min(e["min"], s["min"]), max(e["max"], s["max"])
        tally = collections.Counter()
        for ids, n in frames:
            ks = [kind[(t, i)] for t, i in enumerate(ids) if i >= 0]
            tally["nested" if "nested" in ks else "flat"] += n
        seen = sum(tally.values())
        total.update(tally)
        if a.sites:
            if any(s["yield"] is None for s in sites.values()):
                print("  no yield column: a file from a build without the yield word")
            else:
                full = {}
                for (task, sid), s in sites.items():
                    fns = [name_of(addrs, names, x - rel).rsplit("+", 1)[0] if lo <= x < hi else f"{x:#x}" for x in s["chain"]]
                    full[(task, sid)] = (chain_site(cut_at_body(fns)), s["fresh"] == s["frames"], s["fresh"])
                    if s["fresh"] != s["frames"] or s["yield"]:
                        per_site[(task, s["yield"])] += s["frames"] - (s["fresh"] if not s["yield"] else 0)
                bad = collections.Counter()
                for (task, sid), (cs, fresh, nfresh) in full.items():
                    y, n = sites[(task, sid)]["yield"], sites[(task, sid)]["frames"]
                    if fresh and y:
                        bad[f"task {task} row {sid}: created and not yet run, carrying site {y}"] += n
                    elif nfresh and y:
                        bad[f"task {task} row {sid}: carrying site {y} on {nfresh} frames it stood created"] += nfresh
                    elif y and y not in cs:
                        bad[f"task {task} row {sid}: site {y}, the chain names {sorted(cs) or 'no site'}"] += n
                    elif y == SITE_FRAMES:   # the frame list against the chain, frame by frame
                        s = sites[(task, sid)]
                        lst = frames_of(s["list"] or "", frame_rows)
                        fns = [name_of(addrs, names, x - rel).rsplit("+", 1)[0] if lo <= x < hi else f"{x:#x}" for x in s["chain"]]
                        why = lst if isinstance(lst, str) else frames_in_chain(lst, cut_at_body(fns))
                        if why:
                            bad[f"task {task} row {sid}: the frame list {s['list']}: {why}"] += n
                flat_frames = carried = 0
                for ids, n in frames:
                    live = [(t, i) for t, i in enumerate(ids) if i >= 0]
                    if all(full[(t, i)][1] or full[(t, i)][0] for t, i in live):
                        flat_frames += n
                        miss = [(t, i) for t, i in live if not full[(t, i)][1] and sites[(t, i)]["yield"] not in full[(t, i)][0]]
                        if miss:
                            for t, i in miss:
                                bad[f"task {t} row {i}: flat by its chain at {sorted(full[(t, i)][0])}, carrying "
                                    f"{sites[(t, i)]['yield']}"] += n
                        else:
                            carried += n
                print(f"  the yield word: {flat_frames} frames flat by the chain, {carried} of them with every live task "
                      f"carrying its site; {sum(bad.values())} disagreeing (task, frame) counts")
                for text, n in sorted(bad.items()):
                    print(f"    DISAGREE {n:>6} frames  {text}")
                disagree_total.update(bad)
        if want_runs:
            for r in runs:
                hit = [(t, y) for t, y in enumerate(r["yields"]) if y in want_runs]
                if hit:
                    print(f"  run Frame_Counter {r['first']}..{r['first'] + r['frames'] - 1} ({r['frames']} frames): "
                          f"yields {r['yields']}")
        if flat_names or a.sites:
            print(f"  frames with every live task flat: {tally['flat']} of {seen} ({100.0 * tally['flat'] / seen:.1f} %); "
                  f"with a task nested: {tally['nested']} ({100.0 * tally['nested'] / seen:.1f} %)")
    seen = sum(total.values())
    print(f"== all runs: {seen} frames, {len(a.runs)} runs")
    for (task, fn), e in sorted(by_fn.items(), key=lambda kv: (kv[0][0], -kv[1]["frames"])):
        print(f"  task {task} {'flat  ' if fn in flat_names or base_name(fn) in set().union(*SITE_FUNCTIONS.values()) and a.sites else 'nested'} {e['frames']:>7} frames  {len(e['routes']):>2} runs  "
              f"depth {e['min']:#x}..{e['max']:#x}  {fn}")
    if flat_names or a.sites:
        print(f"  frames with every live task flat: {total['flat']} ({100.0 * total['flat'] / seen:.1f} %); "
              f"with a task nested: {total['nested']} ({100.0 * total['nested'] / seen:.1f} %)")
    if a.sites:
        print("  frames per task and yield word (0: none; created-and-not-yet-run frames left out):")
        for (task, y), n in sorted(per_site.items()):
            print(f"    task {task} site {y}: {n} frames")
        print(f"  disagreements over all runs: {sum(disagree_total.values())}")
    if a.callers:
        print("  nested rows by their whole chain (innermost first, cut at the task body):")
        for (task, named), c in sorted(callers.items(), key=lambda kv: (kv[0][0], -kv[1]["frames"])):
            routes = ", ".join(f"{r} {n}" for r, n in c["routes"].most_common())
            print(f"    task {task} {c['frames']:>6} frames  depth {c['min']:#x}..{c['max']:#x}  modes "
                  f"{','.join(sorted(c['modes'], key=int))}\n      {' < '.join(named)}\n      routes: {routes}")
    if a.tsv:
        with open(a.tsv, "w", encoding="utf-8", newline="\n") as f:
            f.write("# tools/task_census.py: where each task stood at the frame boundary, per run. Names of our "
                    "functions, counts and depths only (docs/state-by-name-round.md 2).\n")
            f.write("#route\ttask\tsite\tkind\tframes\tfirst_frame\tmin_depth\tmax_depth\tmodes\tchain\n")
            for r in rows:
                f.write("\t".join(str(x) if not isinstance(x, int) or i not in (6, 7) else f"{x:#x}"
                                  for i, x in enumerate(r)) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
