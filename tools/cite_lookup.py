"""Where does a `src/game/...` citation point now? (the source-layout round, the owner's call 4)

The docs keep the paths they were written with; the source-layout round moves
functions between files (docs/source-layout-round.md 2, 7). This answers a
citation through analysis/tu_moves.tsv (tools/move_funcs.py writes it):

    python tools/cite_lookup.py src/game/rest_3f.cpp:1109 [src/game/x.cpp ...]
    python tools/cite_lookup.py --scan docs/ [--scan CLAUDE.md ...] [--strict]

A citation `path:line` (or `path:first-last`) is answered with the function or
file-local item that held that line, its pc, and where it lives now, path and
line:

1. a map row whose old_path is the path and whose old_first..old_last holds
   the line (the narrowest): the item moved; its new place is read from the
   tree now;
2. else, when the path was a move's source, the file as it was at the map's
   `base` commit (git show) is cut into items (tools/cpp_items.py) and the
   item holding the line is looked up by name - in the same file if it
   stayed, through the map if it moved;
3. else, when no move touched the path and it still exists, the citation
   stands as written.

A line outside every item of a file that moves touched (an `#include`, the
file's head comment, a blank line), a path that no longer exists and is in
no map row, or a name no longer found anywhere is **unresolved**. A path
without a line resolves when the file exists, or - when it was a move's
source and no longer exists - to the files its items went to.

--scan reads every text file under each path given (.md, .txt, .cpp, .h,
.py, .toml, .yml, .tsv) for `src/game/...cpp|h` citations and lists the
unresolved ones as `file:line: citation: reason`, then counts. Exit 0, or 1
with --strict when any is unresolved. The docs are never rewritten (call 4).
"""

from __future__ import annotations

import argparse
import csv
import os
import re
import subprocess
import sys
from functools import lru_cache
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cpp_items as ci  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CITE = re.compile(r"(?<![\w/.])(src/game/[\w/]+\.(?:cpp|h))(?::(\d+)(?:\s*(?:-|\.\.|–)\s*(\d+))?)?")
SCAN_SUFFIXES = {".md", ".txt", ".cpp", ".h", ".py", ".toml", ".yml", ".yaml", ".tsv"}


def load_map(path: Path) -> list[dict]:
    if not path.exists():
        return []
    with open(path, encoding="utf-8", newline="") as f:
        return list(csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t"))


@lru_cache(maxsize=None)
def items_now(path: str):
    p = ROOT / path
    if not p.exists():
        return None
    return ci.FileItems(p.read_text(encoding="utf-8").replace("\r\n", "\n"))


@lru_cache(maxsize=None)
def items_at(commit: str, path: str):
    r = subprocess.run(["git", "show", f"{commit}:{path}"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        return None
    return ci.FileItems(r.stdout.replace("\r\n", "\n"))


@lru_cache(maxsize=None)
def symbol_names() -> dict[int, str]:
    """pc -> the [[func]] / [[data]] name symbols.toml gives it now."""
    p = ROOT / "symbols.toml"
    if not p.exists():
        return {}
    text = p.read_text(encoding="utf-8")
    return {int(a, 16): n for a, n in re.findall(r'^pc = (0x[0-9A-Fa-f]+)\r?\nname = "([^"]+)"', text, re.M)}


def current_name(pc: str) -> str | None:
    if not pc:
        return None
    try:
        return symbol_names().get(int(pc, 16))
    except ValueError:
        return None


def find_now(path: str, name: str):
    """(line, item) of the item called `name` in `path` today, or None."""
    fi = items_now(path)
    if fi is None:
        return None
    ns, _, short = name.rpartition("::")     # a seam's row names it `<group>::g`
    for it in fi.leaves():
        if ns:
            if short in it.names and it.ns == (ns,):
                return it.code_line, it
        elif name in it.names or "/".join(it.names) == name:
            return it.code_line, it
    return None


class Lookup:
    def __init__(self, map_path: Path):
        self.rows = load_map(map_path)
        self.by_old: dict[str, list[dict]] = {}
        self.by_name: dict[str, list[dict]] = {}
        self.whole: list[tuple[str, str]] = []   # a file that moved whole: old path -> where it went, in the moves' order
        self.retired: set[str] = set()       # a pure shell, deleted in stage C
        for r in self.rows:
            if r["kind"] == "file":
                self.whole.append((r["old_path"], r["new_path"]))
                continue
            if r["kind"] == "shell":
                self.retired.add(r["old_path"])
                continue
            self.by_old.setdefault(r["old_path"], []).append(r)
            self.by_name.setdefault(r["name"], []).append(r)

    def now_path(self, path: str) -> str:
        """Where `path` is now: through the map's `file` rows, one after another (a file that moved
        whole and was later renamed, as src/game/field/leader_panel.cpp to fishing_panel.cpp), in
        the table's order: a path one move freed may be taken by a later one (magic/steal.cpp)."""
        for old, new in self.whole:
            if path == old:
                path = new
        return path

    def where(self, name: str, hint: str | None, pc: str = "") -> str | None:
        """`path:line` of `name` today: in `hint` if it is there, else where the map sent it. A
        function the map gives a pc is also looked for by its name in symbols.toml now (renamed
        since the move, as LeaderPanel_* to FishingPanel_*, 2026-12-03)."""
        names = [name]
        now = current_name(pc)
        if now and now != name:
            names.append(now)
        for n in names:
            if hint:
                h = self.now_path(hint)
                f = find_now(h, n)
                if f:
                    return f"{h}:{f[0]}"
            for r in self.by_name.get(name, []):
                p = self.now_path(r["new_path"])
                f = find_now(p, n)
                if f:
                    return f"{p}:{f[0]}"
        return None

    def resolve(self, path: str, line: int | None) -> tuple[bool, str]:
        rows = self.by_old.get(path, [])
        here = self.now_path(path)            # the file itself, where it is now
        exists = (ROOT / here).exists()
        moved = f" (the file moved whole from {path})" if here != path else ""
        if line is None:
            if exists:
                return True, here + moved + (" (some of its items moved: " + ", ".join(sorted({r["new_path"] for r in rows})) + ")"
                                             if rows else "")
            if rows:
                return True, f"{path} is gone; its items went to " + ", ".join(sorted({r["new_path"] for r in rows}))
            if path in self.retired:
                return True, f"{path} is gone: a shell stage C retired, nothing of Capcom's left in it"
            if here in self.retired:
                return True, f"{path} moved whole to {here} and was retired there (the cleanup round): nothing left in it but its self-test call"
            if path.endswith(".h") and path[:-2] + ".cpp" in self.retired:
                return True, f"{path} is gone with its shell (stage C): it declared the group's _Inject() and SelfTest() alone"
            return False, "no such file, and no move came from it"
        if not rows:
            if exists:
                return True, f"{here}:{line}" + (moved or " (no move touched the file)")
            if path in self.retired:
                return False, f"{path} is gone (a shell stage C retired) and line {line} was in no moved item"
            return False, "no such file, and no move came from it"
        hits = [r for r in rows if int(r["old_first"]) <= line <= int(r["old_last"])]
        if hits:
            r = min(hits, key=lambda r: int(r["old_last"]) - int(r["old_first"]))
            now = self.where(r["name"], r["new_path"], r["pc"])
            pc = f" ({r['pc']})" if r["pc"] else ""
            if now is None:
                return False, f"{r['kind']} {r['name']}{pc} moved to {r['new_path']} but is not found there now"
            if r["kind"] == "copied":        # the original stayed; the target holds a copy
                stay = self.where(r["name"], here, r["pc"]) if exists else None
                copies = sorted({x["new_path"] for x in hits if x["name"] == r["name"]})
                return True, (f"local {r['name']}, " + (f"still {stay}" if stay else "gone from it")
                              + f"; copied to {', '.join(copies)}")
            return True, f"{r['kind']} {r['name']}{pc}, now {now}"
        # the tree the citation was written against: the oldest rows' base (a seam's row is stage C's)
        base = next((r["base"] for r in rows if r["kind"] != "seam"), rows[0]["base"])
        fi = items_at(base, path)
        if fi is None:
            return False, f"git show {base}:{path} failed"
        it = fi.at_line(line)
        while it is not None and it.kind in ("namespace", "linkage") and it.children:
            inner = [c for c in it.children if c.first_line <= line <= c.last_line]
            if not inner:
                break
            it = inner[0]
        if it is None or it.kind in ("pp", "namespace", "linkage") or not it.names:
            what = ("file-level (an #include or other directive, or the comment above one)"
                    if it is not None and it.kind == "pp" else "in no item (a file comment or a blank line)")
            return False, f"line {line} of {path} at {base} is {what}, in a file a move touched"
        name = it.names[0]
        now = self.where(name, here if exists else None)
        if now is None:
            # the cleanup round (I60): the file moved whole, gave up its seam and its switches, and was retired
            for r in self.by_old.get(here, []):
                if r["kind"] == "seam":
                    f = find_now(r["new_path"], name)
                    if f:
                        return True, f"{it.kind} {name} (line {line} at {base}), with the group's seam now {r['new_path']}:{f[0]}"
            if here in self.retired and name.endswith("_Inject"):
                return True, (f"{name} (line {line} at {base}) is gone with its shell (the cleanup round): the self-test call is in "
                              "src/hook/inject_all.cpp, each arming beside its reader (docs/source-layout.md)")
            return False, f"{name} (line {line} at {base}) is not found in the tree now"
        return True, f"{it.kind} {name} (line {line} at {base}), now {now}"


def scan(paths: list[Path]):
    for p in paths:
        files = [p] if p.is_file() else sorted(q for q in p.rglob("*") if q.is_file() and q.suffix in SCAN_SUFFIXES)
        for f in files:
            try:
                text = f.read_text(encoding="utf-8")
            except (UnicodeDecodeError, OSError):
                continue
            for n, line in enumerate(text.splitlines(), 1):
                for m in CITE.finditer(line):
                    yield f, n, m


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cite", nargs="*", help="src/game/<file>[:line[-line]]")
    ap.add_argument("--scan", action="append", type=Path, default=[], help="a file or directory to read citations from")
    ap.add_argument("--map", type=Path, default=ROOT / "analysis" / "tu_moves.tsv")
    ap.add_argument("--strict", action="store_true", help="--scan: exit 1 when any citation is unresolved")
    a = ap.parse_args()
    look = Lookup(a.map)
    if not a.cite and not a.scan:
        ap.error("give a citation or --scan")
    bad = 0
    for c in a.cite:
        m = CITE.fullmatch(c.replace("\\", "/"))
        if not m:
            print(f"{c}: not a src/game/... citation")
            bad += 1
            continue
        ok, text = look.resolve(m.group(1), int(m.group(2)) if m.group(2) else None)
        print(f"{c}: {text}" if ok else f"{c}: UNRESOLVED: {text}")
        bad += not ok
    if a.scan:
        total = 0
        for f, n, m in scan(a.scan):
            total += 1
            ok, text = look.resolve(m.group(1), int(m.group(2)) if m.group(2) else None)
            if not ok:
                bad += 1
                where = f.resolve().relative_to(ROOT).as_posix() if f.resolve().is_relative_to(ROOT) else str(f)
                print(f"{where}:{n}: {m.group(0)}: {text}")
        print(f"cite_lookup: {total} citations read, {total - bad} resolved, {bad} unresolved")
        return 1 if (bad and a.strict) else 0
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
