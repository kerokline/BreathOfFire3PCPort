#!/usr/bin/env python3
"""Check tools/achievements/list.json against the events the game can fire.

list.json is the list RecompLauncher's developer hub takes (its format:
the library's docs/SPEC.md; docs/achievements-round.md A1). The names the
game can fire are the lines of src/game/achievements/events.inc. This fails
when the list is not in the format, when an id or an event is used twice,
or when a row names an event the game cannot fire. It prints the events no
row uses; that is not a failure (a name can wait for its row).

    python tools/achievements/check_list.py [--list PATH] [--verbose]
"""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
EVENTS = os.path.join(ROOT, "src", "game", "achievements", "events.inc")

POINTS = (5, 10, 25, 50)
TYPES = ("progression", "win", "missable")
ROW_KEYS = {"id", "title", "description", "points", "type", "bonus", "event"}
TOP_KEYS = {"format", "game", "source", "console", "versions", "achievements", "leaderboards"}


def num(text):
    return int(text, 0)


def events_of(path):
    """The names events.inc's lines make, as achievements.cpp's macros do."""
    names = []
    line_re = re.compile(r"^(ACH_[A-Z_]+)\(([^)]*)\)")
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("//"):
                continue
            m = line_re.match(line)
            if not m:
                raise SystemExit("%s:%d: not a macro line: %s" % (path, n, line))
            macro, args = m.group(1), [a.strip() for a in m.group(2).split(",")]
            if macro in ("ACH_FIGHT_EACH", "ACH_CHAPTER_EACH", "ACH_MASTER_DONE_EACH"):
                names += ["%s_%d" % (args[0], i) for i in range(num(args[1]), num(args[2]) + 1)]
            elif macro == "ACH_BIT_EACH":
                names += ["%s_%d" % (args[0], i) for i in range(num(args[2]), num(args[3]) + 1)]
            elif macro in ("ACH_BIT_ALL", "ACH_BUILDING", "ACH_EVENT", "ACH_MASTER_DONE_ALL"):
                names.append(args[0])
            elif macro == "ACH_BIT_COUNT":
                names.append("%s_%d" % (args[0], num(args[3])))
            elif macro == "ACH_BYTE_COUNT":
                names.append("%s_%d" % (args[0], num(args[4])))
            elif macro == "ACH_BYTE_MIN":
                names.append("%s_%d" % (args[0], num(args[2])))
            elif macro == "ACH_ITEM":
                names.append("%s_%d_%d" % (args[0], num(args[1]), num(args[2])))
            elif macro == "ACH_KEY_ITEM":
                names.append("%s_%d" % (args[0], num(args[1])))
            else:
                raise SystemExit("%s:%d: a macro this check does not know: %s" % (path, n, macro))
    twice = sorted({x for x in names if names.count(x) > 1})
    if twice:
        raise SystemExit("%s: a name is made twice: %s" % (path, ", ".join(twice)))
    return names


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", default=os.path.join(HERE, "list.json"))
    ap.add_argument("--verbose", action="store_true")
    a = ap.parse_args()
    names = events_of(EVENTS)
    with open(a.list, encoding="utf-8") as f:
        doc = json.load(f)
    bad = []
    for k in set(doc) - TOP_KEYS:
        bad.append("an unknown key at the top: %s" % k)
    if doc.get("format") != 1:
        bad.append("format is not 1")
    if doc.get("game") != "breathoffire3pcport":
        bad.append("game is not breathoffire3pcport")
    if doc.get("source") != "events":
        bad.append("source is not events")
    if not isinstance(doc.get("versions"), str) or not doc["versions"]:
        bad.append("versions is missing")
    rows = doc.get("achievements")
    if not isinstance(rows, list) or not rows:
        raise SystemExit("%s: no achievements" % a.list)
    ids, used, wins = set(), {}, 0
    for i, row in enumerate(rows):
        where = "row %d (id %r)" % (i + 1, row.get("id"))
        for k in set(row) - ROW_KEYS:
            bad.append("%s: an unknown key %s" % (where, k))
        rid = row.get("id")
        if not isinstance(rid, int) or isinstance(rid, bool) or rid < 1:
            bad.append("%s: id is not a whole number above 0" % where)
        elif rid in ids:
            bad.append("%s: the id is used twice" % where)
        ids.add(rid)
        for k in ("title", "description"):
            if not isinstance(row.get(k), str) or not row[k].strip():
                bad.append("%s: no %s" % (where, k))
        if row.get("points") not in POINTS:
            bad.append("%s: points %r is not one of %s" % (where, row.get("points"), POINTS))
        if "type" in row and row["type"] not in TYPES:
            bad.append("%s: type %r is not one of %s" % (where, row["type"], TYPES))
        if "bonus" in row and row["bonus"] is not True:
            bad.append("%s: bonus is given and is not true" % where)
        if "bonus" in row and "type" in row:
            bad.append("%s: a row is bonus or has a type, not both" % where)
        wins += row.get("type") == "win"
        ev = row.get("event")
        if not isinstance(ev, str) or ev not in names:
            bad.append("%s: the game cannot fire the event %r (src/game/achievements/events.inc)" % (where, ev))
        elif ev in used:
            bad.append("%s: the event %s is also row id %r's" % (where, ev, used[ev]))
        else:
            used[ev] = rid
    # The leaderboards: the ids are the ones achievements.cpp reports (kBoard*).
    board_ids = set(int(m) for m in re.findall(r"constexpr std::uint32_t kBoard\w+ = (\d+);",
                                               open(os.path.join(ROOT, "src", "game", "achievements", "achievements.cpp"),
                                                    encoding="utf-8").read()))
    formats = ("score", "time", "frames", "millisecs", "seconds", "minutes", "value")
    seen = set()
    for i, b in enumerate(doc.get("leaderboards", [])):
        where = "leaderboard %d (id %r)" % (i + 1, b.get("id"))
        for k in set(b) - {"id", "title", "description", "format", "lower_is_better"}:
            bad.append("%s: an unknown key %s" % (where, k))
        if b.get("id") in seen:
            bad.append("%s: the id is used twice" % where)
        seen.add(b.get("id"))
        if b.get("id") not in board_ids:
            bad.append("%s: the game reports no board of this id (achievements.cpp kBoard*)" % where)
        if not isinstance(b.get("title"), str) or not b["title"].strip():
            bad.append("%s: no title" % where)
        if b.get("format") not in formats:
            bad.append("%s: format %r is not one of %s" % (where, b.get("format"), formats))
        if "lower_is_better" in b and not isinstance(b["lower_is_better"], bool):
            bad.append("%s: lower_is_better is not true or false" % where)
    for missing in sorted(board_ids - seen):
        bad.append("the game reports board %d and the list has no such leaderboard" % missing)
    if wins == 0:
        bad.append("no row has type win: the list can never be Beaten")
    unused = [n for n in names if n not in used]
    print("%s: %d rows, %d points; the game can fire %d events, %d with no row"
          % (os.path.relpath(a.list, ROOT), len(rows), sum(r.get("points", 0) for r in rows if isinstance(r.get("points"), int)),
             len(names), len(unused)))
    if a.verbose and unused:
        print("events with no row: " + ", ".join(unused))
    for b in bad:
        print("FAIL: " + b)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
