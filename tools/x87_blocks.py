#!/usr/bin/env python
"""The x87 map: every live x87 block, control-word block and `long double` function tied to its
function, that function's address in BOF3.exe and the shadow group that fuzzes it.

    python tools/x87_blocks.py            # write analysis/x87_blocks.tsv, print the counts
    python tools/x87_blocks.py --counts   # print the counts only, write nothing
    python tools/x87_blocks.py --check    # fail when the census and the committed table disagree
    python tools/x87_blocks.py --uncovered  # print the functions whose fuzz does not vary a block's inputs

Unit X0-m of the x87 round (docs/x87-yield-round.md section 3). The table is
analysis/x87_blocks.tsv, four kinds of row:

  block   one per live asm block of class x87 or cw in tools/width_census.py
          (`site` rows of class `asm`, standing `live`): 111 x87, 32 cw at the
          round's base. Its function is the C++ function the block sits in; a
          file-local helper's row lists the functions with an address that call
          it, directly or through other helpers (`users`).
  ldfile  one per file with a use of tools/width_census.py's long_double class
          (a token of code, never a comment or a string: `long double` spelled,
          a use of an alias such as `LD`, an L-suffixed literal), with the uses
          by kind and the alias names. A file that names the type only in a
          comment has no row.
  ld      one per outermost function holding such a use: the helpers (`X`,
          `Fl`, `Ftol`) and the arithmetic between them.
  fn      one per function with an address that a block or an ld function
          reaches: its address (symbols.toml [[func]] by name, or the asm name a
          BOF3_ASM_NAME declaration gives it), the shadow group that fuzzes it,
          whether that fuzz reaches the blocks with varied floating inputs
          (`reaches`), only passes them with fixed ones (`fixed`), does not run
          them (`not-reached`), or no group holds the function (`none`), and the
          fuzz line that says so.

The mechanical columns (kind, file, line, function, address, users, wave) are
computed from src/ and symbols.toml each run. The read columns (what, class,
group, reach, evidence, notes) are kept from the committed table by row id;
a row the table lacks gets `?` in them and --check fails until someone reads
it. A block's id is its file and its place among the file's blocks of its kind
(`x87:game/platform/d3d.cpp#3`), so a line that moves does not lose its reading;
a block added or removed in a file renumbers that file's rows, and --check names
them.

--check fails when: the block counts differ from the census's; the ldfile rows
differ from the census's long_double files and uses; any computed column differs
from the committed table; a row has no function or no address; a read column is
`?`; analysis/width_census.tsv is older than src/.

The sites come from the committed analysis/width_census.tsv, not a fresh scan:
`width_census.py --check` holds that file equal to src/, and this tool checks
each site's line against the source and the file's own #count lines, so a
census left behind by a change fails here too. --scan rescans instead.
Reads src/, symbols.toml and the census only; writes our own names, lines and
addresses.

A cw block in a function that also holds an x87 block (a helper's word saved
round its fistp) takes the x87 block's wave, not X4's.
"""

from __future__ import annotations

import argparse
import collections
import os
import re
import sys
import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

import cpp_items as ci  # noqa: E402

OUT = os.path.join('analysis', 'x87_blocks.tsv')
COLUMNS = ['row', 'id', 'kind', 'file', 'line', 'function', 'address', 'class', 'what', 'users', 'wave',
           'group', 'reach', 'evidence', 'notes']
REACH = {'reaches', 'fixed', 'not-reached', 'none', 'self-test', 'platform', 'uncalled', 'n/a'}
EXTS = ('.cpp', '.h', '.hpp', '.inc', '.c')


# ---- the census's blocks ----------------------------------------------------------------------

CENSUS = 'analysis/width_census.tsv'
CENSUS_COLS = ('file', 'line', 'class', 'detail', 'standing', 'token', 'type', 'expr')


def _ours(s):
    return s['standing'] == 'live' and (
        (s['class'] == 'asm' and s['detail'] in ('x87', 'cw')) or s['class'] == 'long_double')


def census_sites(scan=False):
    """The width census's live sites this map reads: asm of detail x87 and cw, and every long_double use
    (a token of code, not a comment or a string: spelled, an alias's use, an L-suffixed literal).

    By default from the committed analysis/width_census.tsv, which `width_census.py --check` holds equal
    to src/; with scan=True from a fresh scan (about two minutes). Second value: the problems found."""
    problems = []
    if scan:
        import width_census as wc
        cwd = os.getcwd()
        os.chdir(ROOT)
        try:
            sites, _ = wc.scan()
        finally:
            os.chdir(cwd)
        return [s for s in sites if _ours(s)], problems
    sites, counts = [], {}
    with open(os.path.join(ROOT, CENSUS), encoding='utf-8') as fh:
        for ln in fh:
            f = ln.rstrip('\n').split('\t')
            if f[0] == 'site':
                s = dict(zip(CENSUS_COLS, f[1:]))
                s['line'] = int(s['line'])
                if _ours(s):
                    sites.append(s)
            elif f[0].startswith('#count '):
                counts[f[0][7:]] = int(f[1])
    # the census's own totals, and each site's line still where the census saw it: a census older than
    # the source fails here (rerun tools/width_census.py), not as a wrong map
    for key, n in (('asm_x87_live', sum(1 for s in sites if s['class'] == 'asm' and s['detail'] == 'x87')),
                   ('asm_cw_live', sum(1 for s in sites if s['class'] == 'asm' and s['detail'] == 'cw')),
                   ('long_double_live', sum(1 for s in sites if s['class'] == 'long_double'))):
        if counts.get(key) != n:
            problems.append(f'{CENSUS}: #count {key} {counts.get(key)}, its site rows {n}')
    for s in sites:
        lines = text_of(s['file']).split('\n') if os.path.exists(os.path.join(ROOT, s['file'])) else []
        have = ' '.join(lines[s['line'] - 1].split()) if s['line'] <= len(lines) else ''
        want = ' '.join(s['expr'].split())
        if not (want in have or have.startswith(want) or want.startswith(have)) or not have:
            problems.append(f"{CENSUS} is older than {s['file']}:{s['line']} (rerun tools/width_census.py)")
    return sites, problems


# ---- sources ----------------------------------------------------------------------------------

def all_sources():
    out = []
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'src')):
        dirnames.sort()
        for fn in sorted(filenames):
            if fn.endswith(EXTS):
                p = os.path.join(dirpath, fn)
                out.append(os.path.relpath(p, ROOT).replace(os.sep, '/'))
    return sorted(out)


_TEXT = {}


def text_of(rel):
    if rel not in _TEXT:
        with open(os.path.join(ROOT, rel), encoding='utf-8', errors='replace') as f:
            _TEXT[rel] = f.read().replace('\r\n', '\n')
    return _TEXT[rel]


class Fn:
    """A function definition: name, the asm name it is made under, its namespaces, its lines and
    the identifiers its code names (comments and strings not counted)."""

    def __init__(self, name, made, ns, first, last, uses):
        self.name, self.made, self.ns, self.first, self.last, self.uses = name, made, ns, first, last, uses


_CODE = {}


def _code_only(src):
    """The source with comments and string literals blanked, newlines kept."""
    if src in _CODE:
        return _CODE[src]
    _CODE[src] = _blank(src)
    return _CODE[src]


def _blank(src):
    out = list(src)
    for t in ci.lex(src):
        if t.kind in ('comment', 'str', 'chr'):
            for k in range(t.start, t.end):
                if out[k] != '\n':
                    out[k] = ' '
    return ''.join(out)


_FNS = {}


def functions_of(rel):
    """Every function definition of a file: cpp_items's items, or for a file it cannot cut
    (an `#if` that opens a brace in one branch) a brace scanner over the code with comments out."""
    if rel in _FNS:
        return _FNS[rel]
    src = text_of(rel)
    fns = []
    try:
        fi = ci.FileItems(src)
        for it in fi.functions():
            if not it.names:
                continue
            fns.append(Fn(it.names[0], (it.made or [None])[0], it.ns, it.code_line, it.last_line,
                          set(it.uses_unq) | set(it.uses)))
        for it in fi.leaves():                    # a struct's member functions (FpuGuard)
            if it.kind == 'type' and it.names:
                fns.append(Fn(it.names[0], None, it.ns, it.code_line, it.last_line, set(it.uses)))
    except (ValueError, IndexError):
        fns = _scan_functions(src)
    _FNS[rel] = fns
    return fns


FN_HEAD = re.compile(r'([A-Za-z_~][\w:~]*)\s*\(')
NOT_FN = {'if', 'for', 'while', 'switch', 'catch', 'return', 'sizeof', 'decltype', 'alignof', '__attribute__',
          '__asm__', 'asm', 'defined'}


def _scan_functions(src):
    """The fallback: a `{` at namespace depth whose head reads `name(...)` opens a function."""
    code = _code_only(src)
    code = re.sub(r'^[ \t]*#.*$', lambda m: ' ' * len(m.group(0)), code, flags=re.M)
    fns, stack, i, n = [], [], 0, len(code)
    head_start = 0
    while i < n:
        c = code[i]
        if c == '{':
            head = code[head_start:i]
            in_fn = any(k == 'fn' for k, *_ in stack)
            kind = 'block'
            if not in_fn:
                if re.search(r'\bnamespace\b[\w:\s]*$', head) or re.search(r'extern\s*"C"\s*$', src[head_start:i]):
                    kind = 'ns'
                elif re.search(r'\b(struct|class|union|enum)\b[^;()]*$', head):
                    kind = 'type'
                else:
                    names = [m.group(1) for m in FN_HEAD.finditer(head) if m.group(1) not in NOT_FN]
                    if names and ')' in head:
                        kind = 'fn'
            line = code.count('\n', 0, i) + 1
            name = None
            if kind == 'fn':
                names = [m.group(1) for m in FN_HEAD.finditer(head) if m.group(1) not in NOT_FN]
                name = names[0].split('::')[-1]
            stack.append((kind, name, line, i))
            head_start = i + 1
        elif c == '}':
            if stack:
                kind, name, line, at = stack.pop()
                if kind == 'fn':
                    body = code[at:i]
                    fns.append(Fn(name, None, (), line, code.count('\n', 0, i) + 1,
                                  set(re.findall(r'[A-Za-z_]\w*', body))))
            head_start = i + 1
        elif c == ';':
            head_start = i + 1
        i += 1
    return fns


def holder(rel, line):
    """The innermost function whose lines hold `line`."""
    best = None
    for f in functions_of(rel):
        if f.first <= line <= f.last and (best is None or f.last - f.first < best.last - best.first):
            best = f
    return best


# ---- addresses --------------------------------------------------------------------------------

_SYMS = None


def symbols():
    """[[func]] name -> (pc, impl) from symbols.toml."""
    global _SYMS
    if _SYMS is None:
        with open(os.path.join(ROOT, 'symbols.toml'), 'rb') as f:
            t = tomllib.load(f)
        _SYMS = {}
        for e in t.get('func', []):
            if 'name' in e and 'pc' in e:
                _SYMS.setdefault(e['name'], (e['pc'], e.get('impl', '')))
    return _SYMS


def address_of(fn):
    """A function's address in BOF3.exe, by its name or its asm name, or None."""
    s = symbols()
    for nm in (fn.made, fn.name):
        if nm and nm in s:
            return s[nm][0]
    return None


def symbol_name(fn):
    s = symbols()
    for nm in (fn.made, fn.name):
        if nm and nm in s:
            return nm
    return fn.name


# ---- users ------------------------------------------------------------------------------------

def _named(ns):
    """Namespaces less the anonymous ones (whose names their enclosing scope sees)."""
    return tuple(n for n in ns if n)


def _ns_ok(helper, user):
    h, u = _named(helper.ns), _named(user.ns)
    return u[:len(h)] == h


USING_NS = re.compile(r'\busing\s+namespace\s+([\w:]+)\s*;')


def _body(rel, f):
    return '\n'.join(_code_only(text_of(rel)).split('\n')[f.first - 1:f.last])


def _resolves_to(rel, name, user, same, file_using):
    """Which of the same-named helpers an unqualified or qualified `name` in `user` means: a
    qualified `ns::name` that function spells; else the enclosing namespaces (the innermost); else
    the namespaces a `using namespace` brings in (file scope or the function's own)."""
    body = _body(rel, user)
    quals = set(re.findall(rf'(\w+)\s*::\s*{re.escape(name)}\b', body))
    q = [h for h in same if _named(h.ns) and _named(h.ns)[-1] in quals]
    if q:
        return q
    enc = [h for h in same if _ns_ok(h, user)]
    if enc:
        top = max(len(_named(h.ns)) for h in enc)
        best = [h for h in enc if len(_named(h.ns)) == top]
        if top or len(same) == 1:
            return best
    using = file_using | set(USING_NS.findall(body))
    via = [h for h in same if _named(h.ns) and _named(h.ns)[0] in using]
    return via or enc


def callers(rel, fn):
    """The functions of the file that name `fn`, resolved among same-named helpers by namespace."""
    fns = functions_of(rel)
    same = [g for g in fns if g.name == fn.name]
    file_using = set(re.findall(r'^using\s+namespace\s+([\w:]+)\s*;', _code_only(text_of(rel)), re.M))
    out = []
    for g in fns:
        if g is fn or fn.name not in g.uses:
            continue
        if g.first <= fn.first and fn.last <= g.last:
            continue
        if fn in _resolves_to(rel, fn.name, g, same, file_using):
            out.append(g)
    return out


TERMINAL = re.compile(r'SelfTest|_Inject$')


def users_of(rel, fn):
    """The functions with an address that reach `fn` through file-local calls; `fn` itself when it
    has one. Second value: the functions without an address the walk stopped at (no caller)."""
    if address_of(fn) is not None:
        return [fn], []
    seen, todo, found, dead = {id(fn)}, [fn], [], []
    while todo:
        f = todo.pop()
        cs = callers(rel, f)
        if not cs and f is not fn:
            dead.append(f)
        for g in cs:
            if id(g) in seen:
                continue
            seen.add(id(g))
            if TERMINAL.search(g.name) and address_of(g) is None:
                dead.append(g)            # a self-test or an Inject: test or start-up code, not a caller
            elif address_of(g) is not None:
                found.append(g)
            else:
                todo.append(g)
    if not found and not dead:
        dead.append(fn)
    found.sort(key=lambda g: g.first)
    return found, dead


# ---- waves ------------------------------------------------------------------------------------

X1_FILES = {'src/game/platform/d3d.cpp', 'src/game/core/sound.cpp', 'src/game/platform/music.cpp',
            'src/game/platform/gte.cpp'}
X3_FILES = {'src/game/field/mode_11.cpp', 'src/game/magic/eye_beam.cpp', 'src/game/area/area_148.cpp',
            'src/game/area/area_40.cpp', 'src/game/area/area_45.cpp', 'src/game/area/area_189.cpp'}


def wave_of(rel, kind, x87_files):
    """The round doc's wave (section 3): X1, X2a (kinds 0x09..0x6f and effect_kind_18*), X2b (0x73..0xb9),
    X3a (the seven non-effect files), X3b (the asm-free long double files), X4 (the control word)."""
    if kind == 'cw':
        return 'X4'
    if rel in X1_FILES:
        return 'X1'
    if rel in X3_FILES:
        return 'X3a'
    m = re.match(r'src/game/effect/effect_kind_([0-9a-f]{2})', rel)
    if m and rel in x87_files:
        return 'X2a' if int(m.group(1), 16) <= 0x6F else 'X2b'
    if kind == 'ld' and rel not in x87_files:
        return 'X3b'
    return '?'


# ---- the long double files --------------------------------------------------------------------

def ld_files(sites):
    """rel -> the census's long_double sites of the file, for every file with one in code (a comment
    never counts: the census blanks comments and strings before it looks)."""
    out = collections.defaultdict(list)
    for s in sites:
        if s['class'] == 'long_double':
            out[s['file']].append(s)
    return dict(out)


def outermost(rel, line):
    """The outermost function whose lines hold `line` (a lambda's uses count for its holder)."""
    best = None
    for f in functions_of(rel):
        if f.first <= line <= f.last and (best is None or f.last - f.first > best.last - best.first):
            best = f
    return best


def ld_functions(rel, uses):
    """The functions of a file holding long_double uses, outermost, in source order: (function,
    Counter of the uses' kinds); and the uses outside any function (declarations, constants)."""
    by, outside = {}, []
    for s in uses:
        f = outermost(rel, s['line'])
        if f is None:
            outside.append(s)
            continue
        by.setdefault(id(f), (f, collections.Counter()))[1][s['detail']] += 1
    return sorted(by.values(), key=lambda fc: fc[0].first), outside


# ---- what a block does ------------------------------------------------------------------------

ASM_START = re.compile(r'\b(?:__asm__|asm)\b(?:\s+(?:volatile|__volatile__))?\s*\(')
OPERAND_NAME = re.compile(r'%\[(\w+)\]|%(\d)')


def asm_text(rel, line):
    """The instructions of the asm statement that starts on `line` (or holds it), `;`-joined, with the
    operand placeholders kept as written (`%[a]`, `%1`)."""
    lines = text_of(rel).split('\n')
    k = line - 1
    while k > 0 and not ASM_START.search(lines[k]):
        k -= 1
    src = '\n'.join(lines[k:k + 40])
    m = ASM_START.search(src)
    if not m:
        return '?'
    i, depth, out = m.end(), 1, []
    while i < len(src) and depth:
        c = src[i]
        if c == '"':
            j = i + 1
            while j < len(src) and src[j] != '"':
                j += 2 if src[j] == '\\' else 1
            out.append(src[i + 1:j])
            i = j + 1
            continue
        if c == ':' and depth == 1:
            break
        m2 = re.match(r'[A-Za-z_]\w*', src[i:])
        if m2 and depth == 1:                     # a macro that expands to instructions (BOF3X_FTOL)
            out.append(';' + m2.group(0) + ';')
            i += m2.end()
            continue
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
        i += 1
    text = ''.join(out).replace('\\n', ';').replace('\\t', ' ')
    ins = [' '.join(t.split()) for t in text.split(';') if t.strip()]
    return '; '.join(ins) if ins else '(empty)'


TRANSCENDENTAL = {'fpatan', 'fsin', 'fcos', 'fsincos', 'fptan', 'f2xm1', 'fyl2x', 'fyl2xp1', 'fscale', 'fprem',
                  'fprem1'}
ARITH = re.compile(r'^f(?:i?add|i?sub|i?subr|i?mul|i?div|i?divr|chs|abs)p?[slt]?$')


def block_class(kind, ops, what=''):
    """The class that predicts how hard a bit-exact rewrite is, from the block's mnemonics:
    transcendental (no C library promises x87's bits) > frndint / fsqrt > _ftol (a truncating 64-bit
    fistp under a saved and restored control word) > compare (fcom / fnstsw) > arith (one or more
    arithmetic operations, each rounded at the control word's 53 bits) > int-to-float (fild, fstp) >
    copy (fld, fstp: quiets a signalling NaN). Control-word blocks: cw-save / cw-load / mxcsr."""
    o = set(ops.split())
    if kind == 'cw':
        if 'stmxcsr' in o or 'ldmxcsr' in o:
            return 'mxcsr-save'
        return 'cw-load' if 'fldcw' in o else 'cw-save'
    t = sorted(o & TRANSCENDENTAL)
    if t:
        return 'transcendental (' + ','.join(t) + ')'
    if 'frndint' in o:
        return 'frndint'
    if 'fsqrt' in o:
        return 'fsqrt'
    arith = any(ARITH.match(x) for x in o)
    if 'BOF3X_FTOL' in what:                      # d3d.cpp's macro: the _ftol sequence the census cannot see
        o |= {'fistpll', 'fldcw', 'fnstcw'}
    if any(x.startswith('fistp') or x.startswith('fist') for x in o):
        return 'arith+_ftol' if arith else '_ftol'
    if 'fnstsw' in o or any(x.startswith('fcom') or x.startswith('fucom') for x in o):
        return 'compare'
    if arith:
        return 'arith'
    if any(x.startswith('fild') for x in o):
        return 'int-to-float'
    return 'copy'


PLATFORM_DIRS = ('src/hook/', 'src/os/', 'src/render/')


# ---- the table --------------------------------------------------------------------------------

def short(rel):
    return rel[4:] if rel.startswith('src/') else rel


def fmt_users(users):
    return f'{len(users)}: ' + ', '.join(f'{symbol_name(u)}@0x{address_of(u):X}' for u in users)


def no_address(rel, dead):
    """Why a holder without users has no address: platform code, a self-test, or nothing found."""
    if rel.startswith(PLATFORM_DIRS):
        return 'platform'
    if dead and all(TERMINAL.search(d.name) for d in dead):
        return 'self-test'
    if dead and not any(TERMINAL.search(d.name) for d in dead):
        return 'uncalled'                 # no caller in its file at all: dead code, no address to give
    return '?'


def build(scan=False):
    """Every row's computed columns, in table order, and the census's own counts."""
    sites, problems = census_sites(scan)
    blocks = [s for s in sites if s['class'] == 'asm']
    x87_files = {b['file'] for b in blocks if b['detail'] == 'x87'}
    # a cw block in a function that also holds an x87 block is that block's half (a helper's saved and
    # restored word around its fistp): it goes with the x87 block's wave, not X4's
    x87_holders = set()
    for b in blocks:
        if b['detail'] == 'x87':
            f = holder(b['file'], b['line'])
            if f is not None:
                x87_holders.add((b['file'], f.first))
    rows, fn_rows = [], {}

    def add_fn(u, rel, reached_by, wave):
        nm = symbol_name(u)
        r = fn_rows.get(nm)
        if r is None:
            r = fn_rows[nm] = {'row': 'fn', 'id': f'fn:{nm}', 'kind': 'fn', 'file': short(rel), 'line': str(u.first),
                               'function': nm, 'address': f'0x{address_of(u):X}', 'class': '-', 'what': '-',
                               '_by': [], '_waves': set()}
        r['_by'].append(reached_by)
        r['_waves'].add(wave)

    ordinal = collections.Counter()
    for b in sorted(blocks, key=lambda s: (s['file'], s['line'])):
        rel, kind = b['file'], b['detail']
        ordinal[(rel, kind)] += 1
        bid = f'{kind}:{short(rel)}#{ordinal[(rel, kind)]}'
        fn = holder(rel, b['line'])
        wave = wave_of(rel, kind, x87_files)
        if kind == 'cw' and fn is not None and (rel, fn.first) in x87_holders:
            wave = wave_of(rel, 'x87', x87_files)
        row = {'row': 'block', 'id': bid, 'kind': kind, 'file': short(rel), 'line': str(b['line']),
               'function': fn.name if fn else '?', 'address': '?', 'users': '?', 'wave': wave,
               'what': asm_text(rel, b['line'])}
        row['class'] = block_class(kind, b['type'], row['what'])
        if fn is None:
            problems.append(f'{bid}: no function holds line {b["line"]}')
        else:
            users, dead = users_of(rel, fn)
            a = address_of(fn)
            if a is not None:
                row['address'] = f'0x{a:X}'
                row['users'] = 'itself'
                if symbol_name(fn) != fn.name:
                    row['function'] = f'{fn.name} ({symbol_name(fn)})'
            else:
                row['address'] = 'helper' if users else no_address(rel, dead)
                row['users'] = fmt_users(users) if users else '0'
                if dead:
                    row['users'] += '; no address: ' + ', '.join(sorted({d.name for d in dead}))
            for u in users:
                add_fn(u, rel, bid, wave)
        rows.append(row)

    ldf = ld_files(sites)
    for rel in sorted(ldf):
        uses = ldf[rel]
        kinds = collections.Counter(s['detail'] for s in uses)
        names = sorted({s['token'] for s in uses if s['detail'] == 'alias'})
        fns, outside = ld_functions(rel, uses)
        wave = wave_of(rel, 'ld', x87_files)
        rows.append({'row': 'ldfile', 'id': f'ldfile:{short(rel)}', 'kind': 'ld', 'file': short(rel), 'line': '-',
                     'function': '-', 'address': '-', 'class': 'ld-file',
                     'what': (f"uses {len(uses)}: spelled {kinds['spelled']}, alias {kinds['alias']}, "
                              f"literal {kinds['literal']}; alias names {','.join(names) or '-'}"),
                     'users': f'{len(fns)} functions; {len(outside)} uses outside a function', 'wave': wave})
        for f, k in fns:
            direct, via, lit = k['spelled'], k['alias'], k['literal']
            users, dead = users_of(rel, f)
            a = address_of(f)
            fid = f'ld:{short(rel)}#{f.name}'
            k = sum(1 for r in rows if r['id'] == fid or r['id'].startswith(fid + '~'))
            if k:
                fid += f'~{k + 1}'
            head = ' '.join(text_of(rel).split('\n')[f.first - 1].split())[:110]
            row = {'row': 'ld', 'id': fid, 'kind': 'ld', 'file': short(rel), 'line': str(f.first),
                   'function': f.name if a is None or symbol_name(f) == f.name else f'{f.name} ({symbol_name(f)})',
                   'address': f'0x{a:X}' if a is not None else ('helper' if users else no_address(rel, dead)),
                   'class': 'ld-expr' if a is not None else 'ld-helper',
                   'what': f'spelled {direct}, alias {via}, literal {lit}: {head}',
                   'users': (('itself' if a is not None else (fmt_users(users) if users else '0'))
                             + (f'; no address: {", ".join(sorted({d.name for d in dead}))}' if dead else '')),
                   'wave': wave}
            rows.append(row)
            for u in users:
                add_fn(u, rel, fid, wave)

    for nm in sorted(fn_rows, key=lambda k: (fn_rows[k]['file'], int(fn_rows[k]['line']))):
        r = fn_rows[nm]
        r['users'] = f'{len(r["_by"])}: ' + ', '.join(r['_by'])
        r['wave'] = '+'.join(sorted(r['_waves']))
        rows.append(r)
    counts = {
        'x87': sum(1 for b in blocks if b['detail'] == 'x87'),
        'x87_files': len(x87_files),
        'cw': sum(1 for b in blocks if b['detail'] == 'cw'),
        'cw_files': len({b['file'] for b in blocks if b['detail'] == 'cw'}),
        'ld_files': len(ldf),
        'ld_uses': sum(len(v) for v in ldf.values()),
    }
    return rows, counts, problems


def load(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding='utf-8') as f:
        lines = [ln.rstrip('\n') for ln in f if ln.strip() and not ln.startswith('#')]
    if not lines:
        return []
    head = lines[0].split('\t')
    return [dict(zip(head, ln.split('\t'))) for ln in lines[1:]]


def merge(rows, old):
    """The read columns from the committed table, by id: a fn row's group, reach and evidence; any
    row's notes."""
    by = {r['id']: r for r in old}
    for r in rows:
        o = by.get(r['id'], {})
        r['notes'] = o.get('notes', '') or ''
        if r['row'] == 'fn':
            for c in ('group', 'reach', 'evidence'):
                r[c] = o.get(c, '?') or '?'
    return rows


RANK = {'none': 0, 'not-reached': 1, 'fixed': 2, 'reaches': 3}


def derive(rows):
    """A block's and an ld row's group and reach, from the fn rows of its users: the groups listed, and
    the weakest reach (none < not-reached < fixed < reaches); a row with no user its reason."""
    fn = {r['function']: r for r in rows if r['row'] == 'fn'}
    for r in rows:
        if r['row'] == 'fn':
            continue
        r['evidence'] = '-'
        if r['row'] == 'ldfile':
            r['group'], r['reach'] = '-', '-'
            continue
        if r['users'] == 'itself':
            names = [re.sub(r'.*\((\w+)\)$', r'\1', r['function'])]
        else:
            names = re.findall(r'(\w+)@0x', r['users'])
        gs = [fn[n]['group'] for n in names if n in fn]
        rs = [fn[n]['reach'] for n in names if n in fn]
        if gs:
            r['group'] = ' | '.join(sorted(set(gs)))
            r['reach'] = min(rs, key=lambda x: RANK.get(x, -1))
        else:
            r['group'] = '-'
            r['reach'] = r['address'] if r['address'] in ('platform', 'self-test', 'uncalled') else '?'
    return rows


HEADER = """# The x87 map (unit X0-m, docs/x87-yield-round.md section 3), written by tools/x87_blocks.py; --check holds it to src/.
# Rows: block (a live x87 or cw asm block of tools/width_census.py), ldfile (a file with a long_double use of the census, code only),
# ld (a function naming `long double` or its alias in code), fn (a function with an address that a block or ld row reaches).
# Computed each run: every column but a fn row's group, reach and evidence and any row's notes, which are read by hand
# and kept by id. A block or ld row's group and reach come from its users' fn rows (the weakest reach).
# reach: reaches = the group's fuzz runs the function with varied floating inputs at the block; fixed = fixed inputs only;
# not-reached = the group holds the function but does not run the block; none = no group compares the function;
# self-test / platform = the block is test scaffolding or platform code, not a function of BOF3.exe; n/a = diagnostic;
# uncalled = a helper nothing in its file calls (dead code), so no function of BOF3.exe holds it.
# address: BOF3.exe's, from symbols.toml [[func]] by name (or BOF3_ASM_NAME); helper = a file-local helper (see users);
# platform / self-test / uncalled = why there is none.
"""


def write(path, rows):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(HEADER)
        f.write('\t'.join(COLUMNS) + '\n')
        for r in rows:
            f.write('\t'.join(str(r.get(c, '')).replace('\t', ' ') for c in COLUMNS) + '\n')


def summary(rows, counts):
    out = [f"x87 blocks {counts['x87']} in {counts['x87_files']} files; cw blocks {counts['cw']} in "
           f"{counts['cw_files']} files; long double files {counts['ld_files']}, uses {counts['ld_uses']} "
           f"(the census's long_double class: code only)"]
    blocks = [r for r in rows if r['row'] == 'block']
    for col in ('wave', 'class', 'reach'):
        c = collections.Counter((r['kind'], r[col]) for r in blocks)
        out.append(f'blocks by {col}: ' + ', '.join(f'{k}/{v}={n}' for (k, v), n in sorted(c.items())))
    files = collections.defaultdict(set)
    for r in blocks:
        files[(r['kind'], r['wave'])].add(r['file'])
    out.append('files by wave: ' + ', '.join(f'{k}/{w}={len(v)}' for (k, w), v in sorted(files.items())))
    lds = [r for r in rows if r['row'] == 'ld']
    c = collections.Counter((r['wave'], r['class']) for r in lds)
    out.append(f'ld functions {len(lds)}: ' + ', '.join(f'{w}/{k}={n}' for (w, k), n in sorted(c.items())))
    fns = [r for r in rows if r['row'] == 'fn']
    c = collections.Counter(r['reach'] for r in fns)
    out.append(f'fn rows {len(fns)}: ' + ', '.join(f'{k} {n}' for k, n in sorted(c.items())))
    return '\n'.join(out)


def uncovered(rows):
    return [r for r in rows if (r['row'] == 'fn' and r['reach'] != 'reaches')
            or (r['row'] in ('block', 'ld') and r['reach'] in ('uncalled', '?'))]


def check(rows, old, counts, problems, out_name):
    bad = list(problems)
    by = {r['id']: r for r in old}
    for r in rows:
        o = by.get(r['id'])
        if o is None:
            bad.append(f"{r['id']}: not in {out_name}")
            continue
        for c in COLUMNS:
            if c == 'notes':
                continue
            if (o.get(c, '') or '') != str(r.get(c, '')):
                bad.append(f"{r['id']}: {c} is {r.get(c)!r} now, {o.get(c)!r} in {out_name}")
        if r['row'] == 'fn':
            for c in ('group', 'reach', 'evidence'):
                if r.get(c, '?') in ('?', ''):
                    bad.append(f"{r['id']}: {c} not read")
            if r['reach'] not in REACH:
                bad.append(f"{r['id']}: reach {r['reach']!r} is not one of {sorted(REACH)}")
        if r['row'] != 'ldfile' and r['function'] in ('?', '-', ''):
            bad.append(f"{r['id']}: no function")
        if r['row'] in ('block', 'ld') and r['address'] == '?':
            bad.append(f"{r['id']}: no address, no user with one, and not platform or self-test code")
    for i in sorted(set(by) - {r['id'] for r in rows}):
        bad.append(f'{i}: in {out_name}, gone from the source')
    nb = collections.Counter(r['kind'] for r in old if r.get('row') == 'block')
    if nb['x87'] != counts['x87'] or nb['cw'] != counts['cw']:
        bad.append(f"block rows x87 {nb['x87']}, cw {nb['cw']}; the census {counts['x87']}, {counts['cw']}")
    nl = [r for r in old if r.get('row') == 'ldfile']
    luses = sum(int(m.group(1)) if (m := re.match(r'uses (\d+)', r['what'])) else -10 ** 6 for r in nl)
    if len(nl) != counts['ld_files'] or luses != counts['ld_uses']:
        bad.append(f"ldfile rows {len(nl)} / {luses} uses; the census's long_double "
                   f"{counts['ld_files']} files / {counts['ld_uses']} uses")
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', default=OUT)
    ap.add_argument('--counts', action='store_true', help='print the counts, write nothing')
    ap.add_argument('--check', action='store_true', help='fail when the census and the committed table disagree')
    ap.add_argument('--uncovered', action='store_true',
                    help="print the fn rows whose group does not run the blocks with varied inputs, "
                         "and the block and ld rows no function of BOF3.exe holds for want of a caller")
    ap.add_argument('--scan', action='store_true',
                    help=f'scan src/ with tools/width_census.py (about two minutes) instead of reading {CENSUS}')
    a = ap.parse_args()
    path = os.path.join(ROOT, a.out)
    old = load(path)
    rows, counts, problems = build(a.scan)
    rows = derive(merge(rows, old))
    if a.uncovered:
        for r in uncovered(rows):
            print(f"{r['id']}\t{r['address']}\t{r['file']}:{r['line']}\t{r['wave']}\t{r['group']}\t{r['reach']}\t{r['evidence']}")
        return 0
    if a.check:
        bad = check(rows, old, counts, problems, a.out)
        if bad:
            for b in bad[:60]:
                print(f'x87_blocks --check: {b}')
            print(f'x87_blocks --check: FAILED, {len(bad)} difference(s); rerun tools/x87_blocks.py and read the rows')
            return 1
        print(f"x87_blocks --check: ok ({counts['x87']} x87, {counts['cw']} cw, {counts['ld_files']} long double "
              f"files / {counts['ld_uses']} uses; {sum(1 for r in rows if r['row'] == 'fn')} functions)")
        return 0
    print(summary(rows, counts))
    for p in problems:
        print(f'problem: {p}')
    if any(p.startswith(CENSUS) for p in problems):
        print(f'wrote nothing: {CENSUS} does not describe src/ (rerun tools/width_census.py, or pass --scan)')
        return 1
    if not a.counts:
        write(path, rows)
        print(f'wrote {a.out}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
