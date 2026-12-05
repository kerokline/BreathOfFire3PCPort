#!/usr/bin/env python
"""The frame census: every function of the DLL whose stack frame is large.

    python tools/frame_census.py build            # write analysis/frame_census.tsv, print the counts
    python tools/frame_census.py build --check    # fail on a large frame the committed file does not allow
    python tools/frame_census.py build --list     # print today's large frames, write nothing

Why (docs/task_sched.md 9, docs/known-defects.md D444): the game's four tasks
run on 16 KB slices of the main thread's stack (i686), and WinMain's loop runs
above them with 16 KB of room. A function with a frame of kilobytes, reached
from the loop or from a task, runs into a suspended task's stack - D444 was a
21 KB frame in the music decode. On i686 a frame of 4 KB or more also writes a
word at its low end as it is entered, used or not (`__alloca`).

The measure is the compiler's: the DLL is built with -fstack-usage
(CMakeLists.txt), which writes a .su file beside each object with one line a
function: `file:line:col:function<TAB>bytes<TAB>static|dynamic`. This reads
every .su under BUILD/CMakeFiles/bof3x.dir. A build of the i686 preset is the
one that counts: the slices and the room are twice the size on the 64-bit
builds.

The committed file lists each function at or over LIMIT bytes: its bytes, its
source file, its name as the object has it, and `where` - a hand's word for
what stack it runs on:

    start-up    before Task_SetStackBase, on the whole thread stack (Inject,
                Arm, the loads at start)
    self-test   a self-test or a fuzz: at start-up on the whole thread stack
    own-stack   on a stack of its own (os/own_stack.h)
    thread      on a thread of its own, not the game's
    loop        from WinMain's loop, read and inside the room
    task        from a task, read and inside the slice
    unread      not traced: a row from before the gate, or one nobody has read

--check fails on a function at or over LIMIT that has no row, on one that
grew past its row's bytes, on a frame the compiler calls dynamic with no row
(an alloca or a variable-length array: no bound), and on a row whose `where`
is empty. A new large frame is fixed by making the buffer a static or a heap
block, or by running the call on a stack of its own; if it is deliberate, add
its row with its `where` (run this without --check, then write the word).
Rows of functions that shrank under LIMIT or left are dropped on a rewrite;
--check names them and passes.

Reads the build's .su files and writes our own function names and sizes: no
game data.
"""
import argparse
import os
import re
import sys

LIMIT = 2048
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIST = os.path.join(ROOT, 'analysis', 'frame_census.tsv')
WHERE = ('start-up', 'self-test', 'own-stack', 'thread', 'loop', 'task', 'unread')
# `file:line:function` as clang writes it (gcc adds a column); a Windows path's drive colon is not a line's
SITE = re.compile(r'^(.*?):\d+:(?:\d+:)?(.*)$')
HEAD = '# tools/frame_census.py: functions of bof3x.dll (i686) with a stack frame of %d bytes or more. Columns: bytes, kind, file, function, where.' % LIMIT


def rel(path):
    """A source path as the repository names it, whatever the build machine's root."""
    p = path.replace('\\', '/')
    for mark in ('/src/', '/third_party/'):
        i = p.rfind(mark)
        if i >= 0:
            return p[i + 1:]
    return p.rsplit('/', 1)[-1]


def read_su(build):
    top = os.path.join(build, 'CMakeFiles', 'bof3x.dir')
    if not os.path.isdir(top):
        sys.exit('frame_census: %s is not there: build the i686 preset first' % top)
    found, files = {}, 0
    for d, _, names in os.walk(top):
        for n in names:
            if not n.endswith('.su'):
                continue
            files += 1
            with open(os.path.join(d, n), encoding='utf-8', errors='replace') as f:
                for line in f:
                    parts = line.rstrip('\n').split('\t')
                    if len(parts) != 3:
                        continue
                    where, size, kind = parts
                    m = SITE.match(where)
                    if not m:
                        continue
                    key = (rel(m.group(1)), m.group(2))
                    size = int(size)
                    # a function of a header is in many objects: the largest, and dynamic if any is
                    old = found.get(key, (0, 'static'))
                    found[key] = (max(size, old[0]), kind if kind != 'static' else old[1])
    if files == 0:
        sys.exit('frame_census: no .su file under %s: the DLL was not built with -fstack-usage' % top)
    return {k: v for k, v in found.items() if v[0] >= LIMIT or v[1] != 'static'}, files


def read_list():
    rows = {}
    if not os.path.exists(LIST):
        return rows
    with open(LIST, encoding='utf-8') as f:
        for line in f:
            line = line.rstrip('\n')
            if not line or line.startswith('#'):
                continue
            size, kind, path, func, where = line.split('\t')
            rows[(path, func)] = (int(size), kind, where)
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('build', help='the build directory of the i686 preset')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--list', action='store_true')
    args = ap.parse_args()
    now, files = read_su(args.build)
    listed = read_list()
    order = sorted(now.items(), key=lambda kv: (-kv[1][0], kv[0]))
    print('frame_census: %d .su files, %d functions with a frame of %d bytes or more (or dynamic); the largest %d'
          % (files, len(now), LIMIT, order[0][1][0] if order else 0))
    if args.list:
        for (path, func), (size, kind) in order:
            print('%6d  %-7s  %s  %s' % (size, kind, path, func))
        return 0
    if args.check:
        bad = 0
        for (path, func), (size, kind) in order:
            row = listed.get((path, func))
            if row is None:
                print('frame_census --check: %s: %s has a %s frame of %d bytes and no row' % (path, func, kind, size))
                bad += 1
            elif size > row[0]:
                print('frame_census --check: %s: %s grew from %d to %d bytes' % (path, func, row[0], size))
                bad += 1
            elif kind != row[1]:
                print('frame_census --check: %s: %s is %s now, its row says %s' % (path, func, kind, row[1]))
                bad += 1
        for (path, func), (size, kind, where) in sorted(listed.items()):
            if where not in WHERE:
                print('frame_census --check: %s: %s: `where` is "%s", not one of %s' % (path, func, where, ', '.join(WHERE)))
                bad += 1
        gone = [k for k in listed if k not in now]
        if gone:
            print('frame_census --check: %d listed row(s) under the limit now or gone (fine; rerun tools/frame_census.py to drop them)'
                  % len(gone))
        if bad:
            print('frame_census --check: %d large frame(s) not allowed - a buffer of this size is a static or a heap block, '
                  'or the call runs on a stack of its own (os/own_stack.h; docs/task_sched.md 9); if the frame is '
                  'deliberate, rerun tools/frame_census.py, write its `where` and commit analysis/frame_census.tsv' % bad)
            return 1
        print('frame_census --check: no new large frame; ok')
        return 0
    with open(LIST, 'w', encoding='utf-8', newline='\n') as f:
        f.write(HEAD + '\n')
        for (path, func), (size, kind) in order:
            old = listed.get((path, func))
            f.write('%d\t%s\t%s\t%s\t%s\n' % (size, kind, path, func, old[2] if old else ''))
    new = [k for k in now if k not in listed]
    print('wrote %s: %d rows, %d new (their `where` is empty: write it)' % (os.path.relpath(LIST, ROOT), len(now), len(new)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
