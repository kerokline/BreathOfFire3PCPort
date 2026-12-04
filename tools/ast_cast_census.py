#!/usr/bin/env python
"""The AST cast census: the based build's casts that the width census cannot see.

    python tools/ast_cast_census.py BUILD_DIR            # write analysis/ast_casts.tsv, print the counts
    python tools/ast_cast_census.py BUILD_DIR --check    # fail on a cast the committed file does not list,
                                                         # or a listed one no longer there
    python tools/ast_cast_census.py BUILD_DIR --out FILE # write elsewhere
    options: --jobs N (default: the CPU count), --only SUBSTR (the units whose path holds it; no --check)

BUILD_DIR is a configured based tree (`cmake --preset x86_64` or
`linux-x86_64`: both build the based image since stage D, WD1-w and WD1-l,
docs/wide-image-stage-d.md) with its generated headers built (the targets
bof3x_symbols, bof3x_rebase, bof3x_suites); its compile_commands.json names
the units. Each unit under src/ is parsed again by its own compiler with
`-fsyntax-only -Xclang -ast-dump`, and two kinds of explicit cast are listed:

  int   an integer-to-pointer cast (reinterpret_cast, a C-style or functional
        cast) whose operand is 32 bits wide or narrower. In the based build a
        game word is a place in the window only through Wide / CodeFn
        (src/common/image_base.h, code_word.h); a bare cast of one names
        the word with no window under it (docs/based-image-design.md 3).
  fn    a cast to a function pointer whose operand's type names a char
        pointer: a code word read as bytes and called (CodeFn's job, rule
        12b, design 9.4). The test is the type's text, so our own functions
        adapted through void* whose signature holds a char pointer are rows
        too (28 at the start, all listed).

Why: `width_census.py --check-based --no-bare-code` reads spellings. It does
not see a cast whose operand is a call, a symbol macro or a helper's result,
and WC4-r's route runs met five such faults in a tree that passed it
(docs/wide-image-stage-c.md, the WC4-r report on PR #316, faults 2 and 5..8).
The compiler's own types do not have that blind spot.

A row is keyed by (kind, file, the line's text, the operand's type, the
cast's type) with a count, not by its line number, so an edit above a cast
does not move it. Our own source lines only - no game data.
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
OUT = os.path.join(ROOT, 'analysis', 'ast_casts.tsv')
HEADER = ('# tools/ast_cast_census.py: the based build\'s explicit casts of a narrow word to a pointer (int) '
          'and of a byte pointer to a function pointer (fn), from clang\'s AST. Our own source lines only '
          '(docs/wide-image-stage-c.md, WC4-r).\n'
          '#kind\tfile\tcount\toperand\tcast\ttext\n')

# The first location of a node line: <file:L:C, <line:L:C or <col:C (the line unchanged).
BEGIN = re.compile(r' <(?:([A-Za-z]:[^:>]+|/[^:>]+):(\d+)|line:(\d+)|col:\d+)')
NARROW = {'unsigned int', 'int', 'unsigned short', 'short', 'unsigned char', 'char', 'signed char', 'unsigned long',
          'long', 'bool'}
CASTS = ('CXXReinterpretCastExpr', 'CStyleCastExpr', 'CXXFunctionalCastExpr')


def node_type(line):
    """The type at the end of a node line: 'T' or 'T':'canonical', then value-kind words."""
    m = re.search(r"'([^']*)'(?::'([^']*)')?((?: [a-z_]+)*)$", line.rstrip())
    if not m:
        return None
    return m.group(2) or m.group(1)


def depth(line):
    return len(line) - len(line.lstrip(' |`-'))


def rel(path):
    """The path from the checkout's root, with forward slashes; None outside src/."""
    p = os.path.normpath(path)
    try:
        r = os.path.relpath(p, ROOT)
    except ValueError:   # another drive
        return None
    r = r.replace('\\', '/')
    return r if r.startswith('src/') else None


def command(e):
    args = e.get('arguments') or shlex.split(e['command'], posix=os.name != 'nt')
    args = [a.strip('"') for a in args]
    cmd, skip = [], False
    for a in args:
        if skip:
            skip = False
            continue
        if a in ('-o', '-MF', '-MT', '-MQ'):
            skip = True
            continue
        if a in ('-c', '-MD', '-MMD') or (a.startswith('-o') and len(a) > 2):
            continue
        cmd.append(a)
    return cmd + ['-fsyntax-only', '-Xclang', '-ast-dump', '-fno-color-diagnostics']


def one(e):
    """The casts of one unit: (kind, file, line, operand, cast) tuples, and the compiler's exit code."""
    # The compiler's warnings to a file: a full stderr pipe would stall it while stdout is read.
    errf = tempfile.TemporaryFile()
    p = subprocess.Popen(command(e), cwd=e['directory'], stdout=subprocess.PIPE, stderr=errf, text=True,
                         errors='replace', bufsize=1 << 20)
    hits, cur_file, cur_line, pending = [], None, None, None
    for line in p.stdout:
        b = BEGIN.search(line) if ' <' in line else None
        if b:
            if b.group(1):
                cur_file, cur_line = b.group(1), int(b.group(2))
            elif b.group(3):
                cur_line = int(b.group(3))
        if pending is not None:
            d0, kind, loc, dest = pending
            if depth(line) <= d0:
                pending = None
            elif 'ImplicitCastExpr' in line and ('<NoOp>' in line or '<LValueToRValue>' in line):
                pass   # look through to the operand below
            else:
                t = node_type(line)
                if t is not None:
                    pending = None
                    if (kind == 'int' and t in NARROW) or (kind == 'fn' and ('char *' in t or 'uint8_t *' in t)):
                        hits.append((kind, loc[0], loc[1], t, dest))
        if not any(c in line for c in CASTS):
            continue
        if '<BitCast>' in line and '(*)' in line:
            kind = 'fn'
        elif '<IntegralToPointer>' in line:
            kind = 'int'
        else:
            continue
        dm = re.search(r"'([^']*)'", line)
        pending = (depth(line), kind, (cur_file, cur_line), dm.group(1) if dm else '?')
    p.wait()
    errf.seek(0)
    err = errf.read().decode('utf-8', 'replace')
    errf.close()
    return e['file'], hits, p.returncode, err


def census(build, jobs, only):
    db = json.load(open(os.path.join(build, 'compile_commands.json'), encoding='utf-8'))
    units = [e for e in db if rel(e['file']) and e['file'].endswith('.cpp') and (not only or only in e['file'])]
    if not units:
        sys.exit(f'ast_cast_census: no unit under src/ in {build}/compile_commands.json')
    print(f'ast_cast_census: {len(units)} units of {build}', flush=True)
    rows = collections.Counter()
    texts = {}
    failed = []
    # Processes, not threads: the parse of the dump is Python's, and threads would share one core.
    with concurrent.futures.ProcessPoolExecutor(jobs) as ex:
        for f, hits, rc, err in ex.map(one, units, chunksize=4):
            if rc != 0:
                failed.append((f, err.strip().splitlines()[-3:]))
            for kind, path, line, operand, dest in hits:
                r = rel(path) if path else None
                if not r:
                    continue
                if (r, line) not in texts:
                    try:
                        with open(os.path.join(ROOT, r), encoding='utf-8', errors='replace') as fh:
                            lines = fh.read().splitlines()
                        texts[(r, line)] = ' '.join(lines[line - 1].split()) if 0 < line <= len(lines) else '?'
                    except OSError:
                        texts[(r, line)] = '?'
                # one cast, however many units include its line: a header's cast counts once
                rows[(kind, r, texts[(r, line)], operand, dest, line)] = 1
    if failed:
        for f, tail in failed:
            print(f'ast_cast_census: the compiler failed on {f}:', *tail, sep='\n  ')
        sys.exit(f'ast_cast_census: {len(failed)} unit(s) did not parse; is {build} configured and its '
                 'generated headers built (bof3x_symbols, bof3x_rebase, bof3x_suites)?')
    keyed = collections.Counter()
    for (kind, r, text, operand, dest, _line) in rows:
        keyed[(kind, r, text, operand, dest)] += 1
    return keyed


def read(path):
    rows = collections.Counter()
    with open(path, encoding='utf-8') as fh:
        for line in fh:
            if line.startswith('#') or not line.strip():
                continue
            kind, f, count, operand, dest, text = line.rstrip('\n').split('\t')
            rows[(kind, f, text, operand, dest)] += int(count)
    return rows


def write(path, rows):
    with open(path, 'w', encoding='utf-8', newline='\n') as fh:
        fh.write(HEADER)
        for (kind, f, text, operand, dest), n in sorted(rows.items()):
            fh.write(f'{kind}\t{f}\t{n}\t{operand}\t{dest}\t{text}\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('build')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--out', default=OUT)
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 4)
    ap.add_argument('--only')
    a = ap.parse_args()
    if a.check and a.only:
        sys.exit('ast_cast_census: --check reads every unit; --only is for a look at one')
    rows = census(a.build, a.jobs, a.only)
    counts = collections.Counter(k[0] for k in rows.elements())
    print(f'ast_cast_census: int {counts["int"]}, fn {counts["fn"]}')
    if not a.check:
        write(a.out, rows)
        print(f'ast_cast_census: wrote {os.path.relpath(a.out, ROOT)}')
        return
    if not os.path.exists(a.out):
        sys.exit(f'ast_cast_census --check: {a.out} is missing; run tools/ast_cast_census.py {a.build}')
    have = read(a.out)
    new = rows - have
    gone = have - rows
    for (kind, f, text, operand, dest), n in sorted(new.items()):
        how = ('a narrow word cast to a pointer: spell it Wide(T, w), or CodeFn(T, w) for a code word, or '
               'BOF3_VALUE_IN_POINTER(...) for a number kept in a pointer' if kind == 'int' else
               'a byte pointer cast to a function pointer: a code word read as data is CodeFn(T, w)')
        print(f'NEW  {kind}\t{f}\t{operand} -> {dest}\t{text}\n     {how}')
    for (kind, f, text, operand, dest), n in sorted(gone.items()):
        print(f'GONE {kind}\t{f}\t{operand} -> {dest}\t{text}')
    if new:
        sys.exit(f'ast_cast_census --check: {sum(new.values())} cast(s) the committed list does not hold. '
                 'Rewrite each through its door; one that is meant (read, and said why in the commit) is listed by '
                 f'running tools/ast_cast_census.py {a.build}')
    if gone:
        sys.exit(f'ast_cast_census --check: {sum(gone.values())} listed cast(s) no longer found; regenerate the list '
                 f'(tools/ast_cast_census.py {a.build})')
    print('ast_cast_census --check: every cast listed; ok')


if __name__ == '__main__':
    main()
