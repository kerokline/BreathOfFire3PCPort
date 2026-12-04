#!/usr/bin/env python3
"""Every place in src/ where a task can give up its frame (docs/quicksave-portable-audit.md).

    python3 tools/yield_audit.py            list the yield statements found
    python3 tools/yield_audit.py --check    compare them with analysis/yield_audit.tsv
    python3 tools/yield_audit.py --exe BOF3.exe   Task_Sleep's call sites in Capcom's binary

A task (docs/task_sched.md) gives up its frame only inside Task_Sleep: Task_Restart
and Task_Exit leave no frame behind (a restarted task is "created and not yet
run", its place its entry; an exited task is free). So the audit's unit is a
statement of ours that reaches Task_Sleep, by any of the spellings the source
uses:

  - a call through a call-through macro or by name: SH_CALL(Task_Sleep)(n),
    Task_Sleep(n);
  - a callee table's member filled with Task_Sleep (`sleep`, `task_sleep`:
    mode_flow, mode_states, mode_tasks, title_states, field_event, field_modes,
    shop_states2, save_menu - each kOriginals list naming Task_Sleep);
  - Task_YieldAt(site, ...), the yield word's sleep (hook/task_yield.h);
  - Task_YieldFrames(leaf, ...), a frame list's leaf (hook/task_yield.h FRAMES,
    site 27; docs/yield-site-record.md);
  - a `sleep` parameter called by the function that receives it (WaitSleep).

Not counted: *_fuzz.cpp (built into the 32-bit hosted build alone), comment
lines, the definitions in task.cpp and task_switch_*.h. A statement is keyed by
its file, the function it lies in (the last line at column 0 that opens a
function before it) and its ordinal among the yields of that function, so a
line moved by an edit elsewhere keeps its key. --check fails on a statement the
TSV does not list or a TSV row the source no longer has: a yield added since
the audit is a place a quicksave may stand at that nobody has classified.

The cross-check against the binary (the audit's section 2.1): BOF3.exe has 76
call sites of Task_Sleep 0x5A9949, all direct `call`s, no reference to it as
data; each lies in a function whose symbols.toml `impl` is in src/.
Our names and source lines only: no game data.
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TSV = os.path.join(ROOT, "analysis", "yield_audit.tsv")

YIELD = re.compile(
    r"\b\w*_CALL\(Task_Sleep\)\s*\("          # SH_CALL(Task_Sleep)(1)
    r"|(?<![\w:.>])Task_Sleep\s*\(\s*\d"       # Task_Sleep(1)
    r"|[.>]\s*(?:task_)?sleep\s*\("            # g.sleep(1), g.task_sleep(1)
    r"|\bTask_YieldAt\s*\("                    # the yield word
    r"|\bTask_YieldFrames\s*\("                # a frame list's leaf (site 27)
    r"|(?<![\w.>:])sleep\s*\(\s*(?:1|frames)\s*\)"  # a `sleep` parameter called
)
FUNC = re.compile(r"^(?!\s)(?!namespace|struct|class|enum|union|#|//|}).*?\b([A-Za-z_]\w*)\s*\([^;]*\)\s*(?:const\s*)?\{\s*(?://.*)?$")
SKIP_FILES = ("task.cpp", "task_switch_i686.h", "task_switch_x86_64.h", "task_yield.h")


def scan():
    rows = []
    for dirpath, _, files in os.walk(os.path.join(ROOT, "src")):
        for f in sorted(files):
            if not f.endswith((".cpp", ".h")) or f.endswith("_fuzz.cpp") or f in SKIP_FILES:
                continue
            path = os.path.join(dirpath, f)
            rel = os.path.relpath(path, ROOT).replace(os.sep, "/")   # the TSV's paths, on Windows too
            func, ordinal = "-", {}
            with open(path, encoding="utf-8", errors="replace") as fh:
                for n, line in enumerate(fh, 1):
                    m = FUNC.match(re.sub(r"__attribute__\(\(.*?\)\)\s*", "", line))
                    if m:
                        func = m.group(1)
                    code = line.split("//", 1)[0]
                    if not code.strip() or not YIELD.search(code):
                        continue
                    if re.match(r"\s*(?:void|using)\b.*\(__cdecl\s*\*", code):
                        continue   # a member's declaration, not a call
                    k = ordinal.get(func, 0) + 1
                    ordinal[func] = k
                    rows.append((rel, func, k, n, code.strip()))
    return rows


def exe_calls(exe_path):
    """The call and jump sites of Task_Sleep 0x5A9949 in BOF3.exe's .text, each
    with the symbols.toml [[func]] it lies in, and whether a call of
    File_LoadDone 0x454810 lies in the 0x20 bytes before it (a load's wait)."""
    import bisect
    import struct
    import tomllib
    d = open(exe_path, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    nsec, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    base = struct.unpack_from("<I", d, pe + 52)[0]
    for i in range(nsec):
        s = pe + 24 + opt + 40 * i
        if d[s:s + 8].rstrip(b"\0") == b".text":
            vs, va, rs, ro = struct.unpack_from("<IIII", d, s + 8)
            break
    text, tva = d[ro:ro + min(vs, rs)], base + va
    funcs = sorted((f["pc"], f["name"], f.get("impl", "")) for f in tomllib.load(open(os.path.join(ROOT, "symbols.toml"), "rb"))["func"])
    pcs = [f[0] for f in funcs]

    def target(i):
        return tva + i + 5 + struct.unpack_from("<i", text, i + 1)[0]

    rows = []
    for i in range(len(text) - 5):
        if text[i] in (0xE8, 0xE9) and target(i) == 0x5A9949:
            site = tva + i
            p, name, impl = funcs[bisect.bisect_right(pcs, site) - 1]
            load = any(text[j] == 0xE8 and target(j) == 0x454810 for j in range(i - 0x20, i))
            rows.append((site, "call" if text[i] == 0xE8 else "jmp", f"{name}+{site - p:#x}", impl, "load" if load else "other"))
    as_data = d.count(struct.pack("<I", 0x5A9949))
    return rows, as_data


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="compare with analysis/yield_audit.tsv")
    ap.add_argument("--exe", metavar="BOF3.EXE", help="list Task_Sleep's call sites in Capcom's binary instead")
    a = ap.parse_args()
    if a.exe:
        rows, as_data = exe_calls(a.exe)
        for site, op, where, impl, kind in rows:
            print(f"{site:#08x}\t{op}\t{where}\t{impl}\t{kind}")
        n = {k: sum(1 for r in rows if r[4] == k) for k in ("load", "other")}
        print(f"{len(rows)} sites of Task_Sleep 0x5A9949 ({n['load']} after a File_LoadDone call, {n['other']} other); "
              f"{as_data} dword(s) holding 0x5A9949", file=sys.stderr)
        return 0
    rows = scan()
    if not a.check:
        for rel, func, k, n, code in rows:
            print(f"{rel}:{n}\t{func}#{k}\t{code}")
        print(f"{len(rows)} yield statements", file=sys.stderr)
        return 0
    listed = {}
    with open(TSV, encoding="utf-8") as fh:
        head = fh.readline()
        while head.startswith("#"):
            head = fh.readline()
        head = head.rstrip("\n").split("\t")
        fi, fu, fo = head.index("file"), head.index("function"), head.index("ordinal")
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) > fo:
                listed[(c[fi], c[fu], int(c[fo]))] = line
    found = {(r[0], r[1], r[2]): r for r in rows}
    bad = 0
    for key in sorted(found.keys() - listed.keys()):
        r = found[key]
        print(f"not in the TSV: {r[0]}:{r[3]} {r[1]}#{r[2]}  {r[4]}")
        bad += 1
    for key in sorted(listed.keys() - found.keys()):
        print(f"in the TSV, not in the source: {key[0]} {key[1]}#{key[2]}")
        bad += 1
    print(f"yield_audit: {len(found)} statements in src/, {len(listed)} rows; {bad} difference(s)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
