#!/usr/bin/env python
"""Callee width check: our functions reached through a pointer type wider than
their definition.

    python tools/callee_width_check.py BUILD_DIR          # list the mismatches
    python tools/callee_width_check.py BUILD_DIR --check  # also exit 1 on an argument row not in
                                                          # KNOWN or a narrowing result row not in
                                                          # KNOWN_RESULTS
    options: --results (list the widening result rows too), --unresolved (list the
             casts whose target the script could not name)

BUILD_DIR is a configured tree with its generated headers built
(gen/bof3/symbols.gen.h, gen/bof3/bind.gen.h): symbols.gen.h declares every
extern "C" function of ours with the definition's own signature, and
bind.gen.h says which original address each one stands at.

Why: Apple's arm64 ABI has the *caller* zero- or sign-extend a char or short
argument to 32 bits, and the callee trusts that and does not mask. A call
through `void (*)(unsigned)` to a definition `void F(unsigned char)` hands
the callee the whole word; F then compares or indexes with bits the original
(which read only the low byte off the stack) never saw. The i686, x86-64 and
Linux aarch64 builds saw the low byte. On the Mac this restarted the party's
battle-placement animation at frame 612 of the whelpBoss route
(docs/macos-round.md, "Narrow parameters through wide pointers").

The script reads spellings, not the compiler's types: every `NAME<TYPE>(ARG)`
(Fn<>, Raw<>, As<>, CodeFnOf<>, reinterpret_cast<> and the groups' own
helpers), `CodeFn(TYPE, ARG)` and the harnesses' `XX_AT` / `XX_WORD` /
`XX_AS(TYPE, ARG)` whose TYPE is a function pointer or function type (after
the `using` aliases of the file and the headers it includes, and
`decltype(x.field)` of a callee table's field), and whose ARG names one of our
functions - `addr::Name`, a hex address that bind.gen.h binds, a `k...`
constant spelled from either, the function's own name, or a local assigned
one of those just above. It also lists `extern "C"` redeclarations in src/
whose parameter widths differ from the definition. A callee table filled
with the bare function name is the compiler's to check, and needs no row.

Rows are file:line, the callee, the parameter, the definition's type and the
pointer's. A row in KNOWN is printed with its reason and does not fail
--check. Our own source lines only - no game data.

Results, the same rule from the other side (measured with clang for each
target, 2026-12-18): Apple's arm64 callee zero- or sign-extends a char or
short result to 32 bits and its caller trusts that, so `cmp w0, #3` with no
mask; Linux aarch64 and x86 callers mask or compare the low byte. So:
- a *narrowing* row - a definition returning a dword read through a pointer
  whose result is a byte or a word - hands a Mac caller the definition's upper
  bits, which the original's caller (reading al or ax) never saw. Item_UseFlags
  returns `(id * 13) & ~0xFF | flags` and was read that way at five sites.
  These rows are always listed and fail --check unless KNOWN_RESULTS has them.
- a *widening* row - a byte or word definition read through a dword pointer -
  is safe on the Mac (our callee extends) and leaves the upper bits to the
  compiler elsewhere; the readers mask or test bits of the low byte. --results
  lists them; they are not checked one by one.
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Rows left on purpose, by (file, callee): --check does not fail on them.
KNOWN = {
    # An empty function (a bare ret): the argument is never read.
    ('src/game/battle/battle_action.cpp', 'Port_DroppedCall'): 'empty function',
    ('src/game/magic/pentagram.cpp', 'Port_DroppedCall'): 'empty function',
    # The i386-only shadow self-tests (hook/detour.h WantsShadow): ours called
    # through the game's dword signature on purpose, to show that it ignores
    # the upper bits as the original does; and the casts of Capcom's clones.
    ('src/game/core/prim.cpp', 'Prim_SetShade'): 'i386 shadow self-test',
    ('src/game/field/map_view.cpp', 'AreaMap_ByteAt'): 'i386 shadow self-test',
    ('src/game/field/sprite_anim.cpp', 'Sprite_ScriptStart'): 'i386 shadow self-test',
    ('src/game/field/sprite_find.cpp', 'Sprite_PointInReach'): 'i386 shadow self-test',
    ('src/game/field/sprite_find.cpp', 'Sprite_ObjectByHandle'): 'i386 shadow self-test',
}

# Narrowing result rows left on purpose, by (file, callee): the definition's
# value always fits the reader's type, so no upper bits reach the reader.
KNOWN_RESULTS = {
    ('src/game/battle/battle_result.cpp', 'CharId_ToRosterIndex'): 'a roster byte, or 0',
    ('src/game/area/area_189.cpp', 'AreaMap_CornerHeight'): 'a corner height times 32, within a short',
    ('src/game/community/commu.cpp', 'CommuName_NthSlot'): 'an index below 256 or 0xFF, and masked',
    ('src/game/field/field_7.cpp', 'Scenario_CellHook'): "the scenario's own hook (a byte), not Scenario_CellHook: the name in the string",
    ('src/game/scenario/scena_01_2.cpp', 'Field_CellTriggerAt'): 'an index below the count, or 0xFF',
    ('src/game/scenario/scena_05_2.cpp', 'Field_CellTriggerAt'): 'an index below the count, or 0xFF',
    ('src/game/scenario/scena_06_3.cpp', 'Field_CellTriggerAt'): 'an index below the count, or 0xFF',
    ('src/game/scenario/scena_09_2.cpp', 'Field_CellTriggerAt'): 'an index below the count, or 0xFF',
    ('src/game/scenario/scena_12_2.cpp', 'Field_CellTriggerAt'): 'an index below the count, or 0xFF',
}

NARROW = {
    'char': 1, 'unsigned char': 1, 'signed char': 1, 'std::uint8_t': 1, 'uint8_t': 1,
    'std::int8_t': 1, 'int8_t': 1, 'bool': 1, 'u8': 1, 's8': 1, 'i8': 1, 'byte': 1,
    'short': 2, 'unsigned short': 2, 'signed short': 2, 'short int': 2, 'unsigned short int': 2,
    'std::uint16_t': 2, 'uint16_t': 2, 'std::int16_t': 2, 'int16_t': 2,
    'u16': 2, 's16': 2, 'i16': 2,
}
WIDE_INT = {
    'int', 'unsigned', 'unsigned int', 'signed', 'signed int', 'long', 'unsigned long',
    'std::uint32_t', 'uint32_t', 'std::int32_t', 'int32_t', 'u32', 'i32', 's32', 'U', 'I',
    'std::uintptr_t', 'uintptr_t', 'std::size_t', 'size_t', 'DWORD', 'UINT', 'LONG', 'BOOL',
}
TYPE_WORDS = {'unsigned', 'signed', 'char', 'short', 'int', 'long', 'bool', 'void', 'const', 'volatile'}


def norm_type(t):
    t = re.sub(r'\s+', ' ', t.strip())
    t = t.replace(' *', '*').replace('* ', '*')
    return t.lstrip(':')


def width(t):
    """1 or 2 for a narrow integer, 4 for a wide one, None for anything else
    (a pointer, a struct, void, a type the script does not know)."""
    t = norm_type(t)
    if '*' in t or '&' in t:
        return None
    t = re.sub(r'\s+', ' ', re.sub(r'\bconst\b|\bvolatile\b', '', t)).strip()
    if t in NARROW:
        return NARROW[t]
    if t in WIDE_INT:
        return 4
    return None


def strip_comments(text):
    """Comments blanked (their newlines kept, so line numbers hold); string
    and character literals kept as they are."""
    def repl(m):
        s = m.group(0)
        return re.sub(r'[^\n]', ' ', s) if s.startswith('/') else s
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', repl, text, flags=re.S)


def split_top(s, sep=','):
    out, depth, cur = [], 0, []
    for ch in s:
        if ch in '(<[{':
            depth += 1
        elif ch in ')>]}':
            depth -= 1
        if ch == sep and depth == 0:
            out.append(''.join(cur))
            cur = []
        else:
            cur.append(ch)
    out.append(''.join(cur))
    return out


def strip_param_name(p):
    p = p.strip()
    if p in ('', 'void'):
        return None
    if p == '...':
        return '...'
    p = re.sub(r'\s*=.*$', '', p)        # a default argument
    p = re.sub(r'\[[^\]]*\]$', '*', p)   # an array parameter is a pointer
    m = re.match(r'^(.*?[\s\*&])(\w+)$', p)
    if m and m.group(2) not in TYPE_WORDS and m.group(1).strip():
        return m.group(1).strip()
    return p


def params_of(s):
    return [p for p in (strip_param_name(x) for x in split_top(s)) if p is not None]


def parse_fnptr(t):
    """'RET (__cdecl* name)(PARAMS)' or 'RET __cdecl(PARAMS)' -> (ret, [params]), else None."""
    t = t.strip()
    m = re.match(r'^(.*?)\(\s*(?:__cdecl|__stdcall|__fastcall|WINAPI|CALLBACK)?\s*\*\s*\w*\s*\)\s*\((.*)\)\s*$', t, re.S)
    if not m:
        m = re.match(r'^((?:const\s+)?(?:\w+::)*\w+(?:\s+\w+)*\s*\**)\s*(?:__cdecl|__stdcall)?\s*\((.*)\)\s*$', t, re.S)
        if not m or m.group(1).strip() in ('decltype', 'sizeof'):
            return None
    return m.group(1).strip(), params_of(m.group(2))


def load_sigs(build):
    sym = open(os.path.join(build, 'gen', 'bof3', 'symbols.gen.h'), encoding='utf-8').read()
    sigs, src = {}, {}
    last_src = None
    for line in sym.splitlines():
        if line.startswith('// src/'):
            last_src = line[3:].strip()
            continue
        m = re.match(r'^extern "C" (.*?)\s*(?:__cdecl|__stdcall)\s+(\w+)\((.*)\);', line)
        if m:
            ret, name, ps = m.groups()
            sigs[name] = (ret.strip(), params_of(ps))
            src[name] = last_src
    addr_name = {}
    for m in re.finditer(r'inline constexpr std::uint32_t (\w+) = (0x[0-9A-Fa-f]+);', sym):
        addr_name.setdefault(int(m.group(2), 16), m.group(1))
    bind = open(os.path.join(build, 'gen', 'bof3', 'bind.gen.h'), encoding='utf-8').read()
    bound = {}
    for m in re.finditer(r'\{0x([0-9A-Fa-f]+)u, reinterpret_cast<const void\*>\(&::(\w+)\)\}', bind):
        bound[int(m.group(1), 16)] = m.group(2)
    return sigs, src, addr_name, bound


def find_matching(text, i, open_ch, close_ch):
    """text[i] is open_ch: the index of its match, -1 if none (angle brackets
    count parentheses too, and stop at a semicolon)."""
    depth = 0
    for j in range(i, len(text)):
        c = text[j]
        if c == open_ch or (open_ch == '<' and c == '('):
            depth += 1
        elif c == close_ch or (open_ch == '<' and c == ')'):
            depth -= 1
            if depth == 0:
                return j
        elif c == ';' and open_ch == '<':
            return -1
    return -1


def collect_aliases(text):
    al = {}
    for m in re.finditer(r'\busing\s+(\w+)\s*=\s*([^;]*);', text):
        al[m.group(1)] = m.group(2)
    for m in re.finditer(r'\btypedef\s+([^;]*?)\(\s*(?:__cdecl\s*)?\*\s*(\w+)\s*\)\s*\(([^;]*)\)\s*;', text):
        al[m.group(2)] = '%s (*)(%s)' % (m.group(1), m.group(3))
    return al


def collect_consts(text):
    """k-constants spelled from an address: name -> an int address or our name."""
    c = {}
    for m in re.finditer(r'\b(k\w+)\s*(?:=|\{)\s*(?:::)?(?:bof3::)?(?:image::CodeVa\{)?\s*(?:::)?'
                         r'(?:bof3::addr::(\w+)|(0x[0-9A-Fa-f]{6}))', text):
        c[m.group(1)] = m.group(2) if m.group(2) else int(m.group(3), 16)
    return c


def resolve_target(arg, consts, sigs, addr_name, bound):
    m = re.search(r'addr::(\w+)', arg)
    if m:
        return m.group(1)
    m = re.search(r'\b0x([0-9A-Fa-f]{6})u?\b', arg)
    if m:
        a = int(m.group(1), 16)
        return bound.get(a) or addr_name.get(a) or ('0x%X' % a)
    for w in re.findall(r'\b(\w+)\b', arg):
        if w in sigs:
            return w
        if w in consts:
            v = consts[w]
            if isinstance(v, int):
                return bound.get(v) or addr_name.get(v) or ('0x%X' % v)
            return v
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('build')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--results', action='store_true')
    ap.add_argument('--unresolved', action='store_true')
    a = ap.parse_args()
    sigs, src, addr_name, bound = load_sigs(a.build)

    files = []
    for d, _, fs in os.walk(os.path.join(ROOT, 'src')):
        for f in fs:
            if f.endswith(('.cpp', '.h', '.hpp', '.inc')):
                files.append(os.path.join(d, f))
    texts = {f: strip_comments(open(f, encoding='utf-8', errors='replace').read()) for f in files}
    global_alias, global_const, file_alias, file_const = {}, {}, {}, {}
    for f, t in texts.items():
        file_alias[f] = collect_aliases(t)
        file_const[f] = collect_consts(t)
        for k, v in file_alias[f].items():
            if '(' in v:
                global_alias.setdefault(k, set()).add(v)
        for k, v in file_const[f].items():
            global_const.setdefault(k, v)
    direct = {}
    for f, t in texts.items():
        inc = []
        for m in re.finditer(r'#include\s+"([^"]+)"', t):
            for base in (os.path.dirname(f), os.path.join(ROOT, 'src'), os.path.join(ROOT, 'src', 'game')):
                p = os.path.normpath(os.path.join(base, m.group(1)))
                if p in texts:
                    inc.append(p)
                    break
        direct[f] = inc
    includes = {}
    for f in texts:
        seen_h, todo = [], list(direct[f])
        while todo:
            h = todo.pop(0)
            if h in seen_h or h == f:
                continue
            seen_h.append(h)
            todo.extend(direct[h])
        includes[f] = seen_h

    def alias_for(f, name):
        if name in file_alias[f]:
            return file_alias[f][name]
        for h in includes[f]:
            if name in file_alias[h]:
                return file_alias[h][name]
        s = global_alias.get(name)
        if s and len(s) == 1:
            return next(iter(s))
        return None

    def consts_for(f):
        c = dict(global_const)
        for h in includes[f]:
            c.update(file_const[h])
        c.update(file_const[f])
        return c

    def field_type(f, field):
        rx = re.compile(r'([^;{}]*?)\(\s*(?:__cdecl\s*)?\*\s*%s\s*\)\s*\(([^;]*)\)\s*;' % re.escape(field))
        for h in [f] + includes[f]:
            m = rx.search(texts[h])
            if m:
                return '%s (*)(%s)' % (m.group(1).strip().split('\n')[-1].strip(), m.group(2))
        return None

    def resolve_type(f, t):
        t = t.strip()
        m = re.match(r'^decltype\(\s*[\w:]*?(?:\.|->|::)(\w+)\s*\)$', t)
        if m:
            t = field_type(f, m.group(1)) or t
        for _ in range(3):
            fp = parse_fnptr(t)
            if fp:
                return fp
            m = re.match(r'^(?:\w+::)*(\w+)$', t)
            if not m:
                return None
            r = alias_for(f, m.group(1))
            if not r:
                return None
            t = r.strip()
        return None

    rows, results, narrowing, unresolved = [], [], [], []
    seen = set()
    for f, t in sorted(texts.items()):
        rel = os.path.relpath(f, ROOT).replace('\\', '/')
        consts = consts_for(f)
        sites = []
        for m in re.finditer(r'\b(\w+)\s*<', t):
            i = m.end() - 1
            j = find_matching(t, i, '<', '>')
            if j < 0:
                continue
            k = j + 1
            while k < len(t) and t[k] in ' \t\r\n':
                k += 1
            if k >= len(t) or t[k] != '(':
                continue
            e = find_matching(t, k, '(', ')')
            if e < 0:
                continue
            sites.append((m.start(), t[i + 1:j], t[k + 1:e]))
        for m in re.finditer(r'\b(CodeFn|[A-Z][A-Z0-9]*_(?:AT|WORD|AS))\s*\(', t):
            k = m.end() - 1
            e = find_matching(t, k, '(', ')')
            if e < 0:
                continue
            parts = split_top(t[k + 1:e])
            if len(parts) >= 2:
                sites.append((m.start(), parts[0], ','.join(parts[1:])))
        for pos, ty, arg in sites:
            line = t.count('\n', 0, pos) + 1
            fp = resolve_type(f, ty)
            if not fp:
                continue
            target = resolve_target(arg, consts, sigs, addr_name, bound)
            if not target and re.match(r'^\s*\w+\s*$', arg):
                # a local holding the callee: its last assignment above
                prior = list(re.finditer(r'\b%s\s*=\s*([^;]*);' % arg.strip(), t[max(0, pos - 2000):pos]))
                if prior:
                    target = resolve_target(prior[-1].group(1), consts, sigs, addr_name, bound)
            if not target or target not in sigs:
                if a.unresolved and any(width(p) for p in fp[1]) and re.search(r'addr::|0x[0-9A-Fa-f]{6}|\bk[A-Z]', arg):
                    unresolved.append('%s:%d  %s  <- %s' % (rel, line, ' '.join(ty.split()), ' '.join(arg.split())[:80]))
                continue
            key = (rel, line, target)
            if key in seen:
                continue
            seen.add(key)
            dret, dparams = sigs[target]
            pret, pparams = fp
            for n, (dp, pp) in enumerate(zip(dparams, pparams)):
                dw, pw = width(dp), width(pp)
                if dw and pw and dw < pw:
                    rows.append('%s:%d  %s  arg %d: definition %s, pointer %s  (%s)' %
                                (rel, line, target, n, dp, pp, src[target]))
            rw, pw = width(dret), width(pret)
            if rw and pw and pw < rw:
                narrowing.append('%s:%d  %s  result: definition %s, pointer %s' % (rel, line, target, dret, pret))
            elif rw and pw and rw != pw:
                results.append('%s:%d  %s  result: definition %s, pointer %s' % (rel, line, target, dret, pret))
        # extern "C" redeclarations of ours
        for m in re.finditer(r'extern\s+"C"\s+([^;{()]*?)\s*(?:__cdecl|__stdcall)?\s+(\w+)\s*\(([^;{)]*)\)\s*;', t):
            name = m.group(2)
            if name not in sigs:
                continue
            dret, dparams = sigs[name]
            for n, (dp, pp) in enumerate(zip(dparams, params_of(m.group(3)))):
                dw, pw = width(dp), width(pp)
                if dw and pw and dw != pw:
                    line = t.count('\n', 0, m.start()) + 1
                    rows.append('%s:%d  %s  arg %d: definition %s, redeclared %s' % (rel, line, name, n, dp, pp))

    new_rows = 0
    for r in rows:
        f, callee = r.split()[0].rsplit(':', 1)[0], r.split()[1]
        why = KNOWN.get((f, callee))
        if why:
            print(r + '  [known: %s]' % why)
        else:
            print(r)
            new_rows += 1
    print('%d argument rows, %d not known' % (len(rows), new_rows), file=sys.stderr)
    new_results = 0
    for r in narrowing:
        f, callee = r.split()[0].rsplit(':', 1)[0], r.split()[1]
        why = KNOWN_RESULTS.get((f, callee))
        if why:
            print(r + '  [known: %s]' % why)
        else:
            print(r)
            new_results += 1
    print('%d narrowing result rows, %d not known' % (len(narrowing), new_results), file=sys.stderr)
    if a.results:
        for r in results:
            print(r)
        print('%d widening result rows' % len(results), file=sys.stderr)
    if a.unresolved:
        for r in unresolved:
            print('unresolved  ' + r)
        print('%d unresolved' % len(unresolved), file=sys.stderr)
    return 1 if (a.check and (new_rows or new_results)) else 0


if __name__ == '__main__':
    sys.exit(main())
