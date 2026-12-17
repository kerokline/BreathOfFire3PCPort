#!/usr/bin/env python
"""The macOS census: the asm an aarch64 build compiles, the signal sites and the page constants in src/.

    python tools/mac_census.py              # write analysis/mac_census.tsv, print the counts
    python tools/mac_census.py --out FILE   # write elsewhere
    python tools/mac_census.py --counts     # print the counts only, write nothing
    python tools/mac_census.py --list CLASS # print every site of one class (asm-apple, signal, page), write nothing
    python tools/mac_census.py --check      # fail on a site the committed file does not list, a listed site
                                            # gone, a site with no verdict, or a verdict that matches no site

Wave M0 of the macOS round, unit M0-c (docs/macos-round.md 1.3 seams 8, 11
and 12; section 3). Reads src/ only - no game data - and writes our own file
names, function names, source lines and reasons. It reuses
tools/data_census.py's reader (comments and string literals blanked, so a
spelling in a comment is not a site), as tools/os_census.py and
tools/width_census.py do.

**The classes** (the `class` column):

  asm-apple  every asm statement (`asm(`, `__asm__(`; width_census's ASM) that
             an aarch64 build may compile, read against Apple's ARM64 calling
             rule. "May compile": the preprocessor branch it sits in is
             evaluated with __aarch64__, __clang__, __GNUC__, BOF3X_BASED and
             __LP64__ defined; __i386__, __x86_64__, _WIN32, _WIN64, _M_IX86,
             _M_X64, _MSC_VER and __MINGW32__ not; every other name (the OS
             names __APPLE__, __linux__ and __ANDROID__ among them) unknown,
             so an arm behind an OS test counts: own_stack.cpp's Android arm
             is the one macOS is proposed to take (round doc call 5). A file
             named for another processor (`x86_64`, `i686`, `_win32` in its
             name) is not read, nor a file a Mac build does not compile
             (mac_compiles: the fuzz files, the Win32 backend, linux_tree.py's
             WINDOWS_ONLY and ANDROID_ONLY; the same rule for all three
             classes). Apple's rule, as measured with clang 22
             (--target=arm64-apple-macos15 against aarch64-linux-gnu; the M0-c
             report): x18 is never allocated and must not be written; stack
             arguments past the eighth are packed at their natural size and
             alignment; every variadic argument is on the stack; the caller
             extends a char or short argument to 32 bits and the callee a char
             or short result. The `x18` column says whether the template's text
             names x18 or w18 (raw text, so a macro's name is not followed:
             the verdict reads the macro).
  signal     every name of the signal interface in code: the SIG* numbers,
             sigaction, signal(, sigaltstack, SA_*, si_addr, si_code,
             SI_KERNEL, uc_mcontext, mcontext_t, greg_t, REG_*; in the fault
             catcher's own files (CONTEXT_FILES) also the context's members
             (.pc, .sp, .regs, .pstate, .fault_address, .__reserved) and
             ucontext_t; and a `case N:` in a function named for signals (the
             numbers as Linux has them). ucontext_t elsewhere is the stack
             switch's (seam 9), not a signal's.
  page       every literal a page could be spelled with (0x1000, 4096, 0xFFF,
             4095, 0x3000, 0x4000, 16384, 0x3FFF) in the platform layers
             (src/hook, src/os, src/common: PLATFORM_DIRS), and elsewhere on a
             code line that also names a page or a mapping (an identifier
             holding `page` or `guard` other than the texture and list pages,
             a Mem* call of os/memory.h, mmap, mprotect, munmap); and
             every ask for the system's page (sysconf(_SC_PAGESIZE),
             getpagesize, PAGE_SIZE). The verdict says what the number means:
             many such lines are not a page at all (a texture page, a header's
             size).

**Verdicts** come from the tables below (VERDICTS), written by reading the
source (the M0-c report gives the reading); a site the tables do not name is
`unread`, and --check fails on it. asm-apple: holds / breaks / no_instruction.
signal: holds / breaks / other_arm (an arm the macOS ARM64 build does not compile: x86's, or Linux's
behind an `__APPLE__` test).
page: page_sysconf (the size asked of the system: holds on 16 KB pages),
page_16k (whole 16 KB pages: holds), page_4k_holds (a 4 KB page assumed, but
harmless on 16 KB pages: the reason says why), page_4k_breaks, not_page
(another meaning, named in the reason), windows (a Windows-only file).

**Keys.** A row is keyed by (class, file, context, token, code): context is
the enclosing function (or `#define NAME`, or `file`), code the site's line
with comments and strings blanked and runs of blanks closed. A line moved, or
a comment edited, does not move a key. The ordinal of identical keys is kept
as a count (tools/width_census.py's rule). --check fails both ways: a key the
committed file lacks (a new site: read it and regenerate on purpose) and a
listed key gone (regenerate, so the table shrinks with the work).
"""
import argparse, bisect, collections, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'linux_probe'))
import data_census as dc  # noqa: E402
import linux_tree as lt  # noqa: E402

ROOT = dc.ROOT
# The files a Mac build does not compile (read as tools/linux_probe/linux_tree.py's sources() reads them):
# the fuzz files (every 64-bit build drops *_fuzz.cpp, CMakeLists.txt's _dll_sources filter), the Win32
# backend and the developer launcher (linux_tree.py SKIP, less the drawn launcher src/launcher/ui/, which a
# Mac build compiles), the Windows files by design (WINDOWS_ONLY) and the Android start (ANDROID_ONLY).
NOT_MAC_PREFIX = ('src/os/win32/', 'src/launcher/launcher.cpp')
NOT_MAC_FILES = {f for f, _ in lt.WINDOWS_ONLY} | {f for f, _ in lt.ANDROID_ONLY}


def mac_compiles(rel):
    return not (rel.endswith('_fuzz.cpp') or rel.startswith(NOT_MAC_PREFIX) or rel in NOT_MAC_FILES)
DEFAULT_OUT = 'analysis/mac_census.tsv'
CLASSES = ('asm-apple', 'signal', 'page')

# ---- the preprocessor, three-valued ----------------------------------------
DEFINED = {'__aarch64__', '__clang__', '__GNUC__', 'BOF3X_BASED', '__LP64__'}
UNDEFINED = {'__i386__', '__x86_64__', '_WIN32', '_WIN64', '_M_IX86', '_M_X64', '_MSC_VER', '__MINGW32__'}
OTHER_CPU_FILE = re.compile(r'x86_64|i686|_win32')
COND = re.compile(r'^[ \t]*#[ \t]*(if|ifdef|ifndef|elif|else|endif)\b(.*)$')
TOKEN = re.compile(r'\s*(defined|\|\||&&|==|!=|<=|>=|<<|>>|[!()<>+\-*/%]|[A-Za-z_]\w*|0[xX][0-9A-Fa-f]+[uUlL]*|\d+[uUlL]*)')


def _tokens(expr):
    out, i = [], 0
    expr = expr.strip()
    while i < len(expr):
        m = TOKEN.match(expr, i)
        if not m:
            return None
        out.append(m.group(1))
        i = m.end()
        while i < len(expr) and expr[i].isspace():
            i += 1
    return out


def eval_cond(expr):
    """True, False or None (unknown) for an #if expression under the aarch64 assumptions."""
    toks = _tokens(expr)
    if toks is None:
        return None
    pos = [0]

    def peek():
        return toks[pos[0]] if pos[0] < len(toks) else None

    def take():
        t = peek()
        pos[0] += 1
        return t

    def primary():
        t = take()
        if t is None:
            return None
        if t == '!':
            v = primary()
            return None if v is None else (not v)
        if t == '(':
            v = orexpr()
            if peek() == ')':
                take()
            return v
        if t == 'defined':
            paren = peek() == '('
            if paren:
                take()
            name = take()
            if paren and peek() == ')':
                take()
            return True if name in DEFINED else (False if name in UNDEFINED else None)
        if re.match(r'\d', t):
            n = int(re.sub(r'[uUlL]+$', '', t), 0)
            return bool(n) if not more_arith() else None
        # an identifier: a macro's value, unknown (a bare name in DEFINED is non-zero only by luck: unknown too)
        more_arith()
        return None

    def more_arith():
        """Swallow an arithmetic or comparison tail; True if there was one (the value is then unknown)."""
        had = False
        while peek() in ('==', '!=', '<', '>', '<=', '>=', '+', '-', '*', '/', '%', '<<', '>>'):
            take()
            had = True
            t = take()
            if t == '(':
                orexpr()
                if peek() == ')':
                    take()
            elif t == '!':
                primary()
        return had

    def andexpr():
        v = primary()
        while peek() == '&&':
            take()
            w = primary()
            v = False if (v is False or w is False) else (True if (v and w) else None)
        return v

    def orexpr():
        v = andexpr()
        while peek() == '||':
            take()
            w = andexpr()
            v = True if (v is True or w is True) else (False if (v is False and w is False) else None)
        return v

    v = orexpr()
    return v if pos[0] >= len(toks) else None


def live_lines(code):
    """For each line (1-based): False when an enclosing branch is never taken on aarch64, else True."""
    stack = []   # [cur, prior] per open #if: cur this branch's value, prior any earlier branch's
    live = [True]
    for line in code.split('\n'):
        m = COND.match(line)
        if m:
            k, rest = m.group(1), m.group(2).strip()
            if k in ('if', 'ifdef', 'ifndef'):
                if k == 'if':
                    v = eval_cond(rest)
                else:
                    name = rest.split()[0] if rest.split() else ''
                    d = True if name in DEFINED else (False if name in UNDEFINED else None)
                    v = d if k == 'ifdef' else (None if d is None else not d)
                stack.append([v, v])
            elif k == 'elif' and stack:
                prior, v = stack[-1][1], eval_cond(rest)
                cur = False if prior is True else (v if prior is False else (False if v is False else None))
                stack[-1] = [cur, True if (prior is True or v is True) else (False if (prior is False and v is False) else None)]
            elif k == 'else' and stack:
                prior = stack[-1][1]
                stack[-1] = [None if prior is None else (not prior), True]
            elif k == 'endif' and stack:
                stack.pop()
        live.append(all(f[0] is not False for f in stack))
    return live


# ---- contexts: the enclosing function ----------------------------------------
DEFINE = re.compile(r'^[ \t]*#[ \t]*define[ \t]+(\w+)')
FUNC_HEAD = re.compile(r'(\w+)\s*$')
NOT_FUNC = {'if', 'for', 'while', 'switch', 'catch', 'return', 'sizeof', 'decltype', 'alignas', 'alignof',
            'static_assert', 'defined', '__attribute__', 'noexcept', 'requires'}


def contexts(code):
    """A list, one per character offset's line start: the function a position lies in. Returned as
    (sorted brace-open offsets, names) for bisect lookups."""
    spans = []   # (open, close, name)
    stack = []
    i, n = 0, len(code)
    while i < n:
        c = code[i]
        if c == '{':
            # the text before the brace: `name(...) [const] [noexcept] [-> T] {` makes a function
            j = i - 1
            while j >= 0 and code[j] in ' \t\n':
                j -= 1
            head = code[max(0, j - 400):j + 1]
            name = None
            mh = re.search(r'\)\s*(?:const\s*)?(?:noexcept\s*(?:\([^()]*\))?\s*)?(?:->\s*[\w:<>*&\s]+)?(?:override\s*)?$', head)
            if mh:
                # the matching '(' of that ')'
                k = j - (len(head) - mh.start()) + 1 + (mh.group(0).find(')'))
                depth = 0
                while k >= 0:
                    if code[k] == ')':
                        depth += 1
                    elif code[k] == '(':
                        depth -= 1
                        if depth == 0:
                            break
                    k -= 1
                mn = FUNC_HEAD.search(code[max(0, k - 200):k])
                if mn and mn.group(1) not in NOT_FUNC:
                    name = mn.group(1)
            stack.append((i, name))
        elif c == '}':
            if stack:
                o, name = stack.pop()
                if name:
                    spans.append((o, i, name))
        i += 1
    return spans


def context_at(spans, defines, line_no, pos):
    if line_no in defines:
        return '#define ' + defines[line_no]
    best = None
    for o, c, name in spans:
        if o < pos < c and (best is None or o > best[0]):
            best = (o, name)
    return best[1] if best else 'file'


def define_lines(code):
    """Line numbers inside a #define (its continuation lines too) -> the macro's name."""
    out = {}
    lines = code.split('\n')
    i = 0
    while i < len(lines):
        m = DEFINE.match(lines[i])
        if m:
            name = m.group(1)
            j = i
            while True:
                out[j + 1] = name
                if not lines[j].rstrip().endswith('\\') or j + 1 >= len(lines):
                    break
                j += 1
            i = j + 1
        else:
            i += 1
    return out


def norm(s):
    return re.sub(r'\s+', ' ', s).strip()


# ---- the three scanners -------------------------------------------------------
ASM = re.compile(r'(?<![\w.])(?:__asm__|__asm|asm)\s*(?:(?:volatile|__volatile__|goto|inline)\s*)*\(')
X18 = re.compile(r'\b[xw]18\b')

SIG_TOKENS = re.compile(r'(?<![\w.])(SIG[A-Z0-9]+|SA_[A-Z]+|SI_[A-Z]+|sigaction|sigaltstack|signal(?=\s*\()|si_addr|si_code'
                        r'|uc_mcontext|mcontext_t|greg_t|REG_[A-Z0-9]+|ESR_MAGIC)\b')
CTX_MEMBER = re.compile(r'(?<=\.)(pc|sp|regs|pstate|fault_address|__reserved)\b')
CONTEXT_FILES = {'src/hook/cpu_context.h', 'src/hook/crash_aarch64.h', 'src/hook/crash_posix.cpp'}
SIG_NUM_CASE = re.compile(r'\bcase\s+(\d+)\s*:')
NOT_SIGNAL = {'SIGSTKSZ'}   # none in src today; a size, not a signal

PAGE_LIT = re.compile(r'(?<![\w.])(0[xX]0*1000|4096|0[xX]0*[fF]{3}|4095|0[xX]0*3000|0[xX]0*4000|16384|0[xX]0*3[fF]{3})(?![\w.])')
PAGE_API = re.compile(r'(?<![\w.])(_SC_PAGESIZE|getpagesize|PAGE_SIZE|vm_page_size)\b')
PAGE_CONTEXT = re.compile(r'(?<![\w.])(\w*[Pp][Aa][Gg][Ee]\w*|\w*[Gg]uard\w*|Mem(?:Alloc|Commit|Decommit|Reserve|Release|Protect|Restore)'
                          r'|mmap|munmap|mprotect)\b')
# Identifiers holding `page` that are not a memory page: the PSX's texture pages and the game's list pages
# (a line with only these and a literal is not a page site).
PAGE_NOT_MEMORY = re.compile(r'^(kPage[XY]|kPageEntries|kPageCells|kPageTag|kPageFormat|kPageArrow|kPageCache\w*|kPagesUi\w*'
                             r'|kSubPageY|kSheetPageY|kPages|page|pages|tpage|tex_page|TexPage\w*|CommuList_Page\w*'
                             r'|Window16_Page\w*|g_page_\w+|kPageCacheBytes)$')


# The platform layers: every page literal of theirs is a site, whatever the line names (a page there is most
# often spelled as a bare number: `b % 0x1000`, `ImageBase() + 0x1000`).
PLATFORM_DIRS = ('src/hook/', 'src/os/', 'src/common/')


class Site:
    __slots__ = ('cls', 'file', 'line', 'context', 'token', 'code', 'x18', 'verdict', 'reason')

    def __init__(self, cls, file, line, context, token, code, x18=''):
        self.cls, self.file, self.line, self.context, self.token, self.code, self.x18 = cls, file, line, context, token, code, x18
        self.verdict, self.reason = 'unread', ''

    def key(self):
        return (self.cls, self.file, self.context, self.token, self.code)


def scan(files):
    sites = []
    for f in files:
        rel = f.rel
        if not mac_compiles(rel):
            continue
        base = os.path.basename(rel)
        code = f.code
        lines = code.split('\n')
        starts = f.starts
        line_of = lambda pos: bisect.bisect_right(starts, pos)
        spans = None
        defines = define_lines(code)

        def ctx(ln, pos):
            nonlocal spans
            if spans is None:
                spans = contexts(code)
            return context_at(spans, defines, ln, pos)

        live = None
        # asm-apple
        if not OTHER_CPU_FILE.search(base):
            for m in ASM.finditer(code):
                if live is None:
                    live = live_lines(code)
                ln = line_of(m.start())
                if not live[ln]:
                    continue
                depth, i = 0, m.end() - 1
                while i < len(code):
                    if code[i] == '(':
                        depth += 1
                    elif code[i] == ')':
                        depth -= 1
                        if depth == 0:
                            break
                    i += 1
                text = f.raw[m.start():i + 1]
                first = norm(lines[ln - 1])
                sites.append(Site('asm-apple', rel, ln, ctx(ln, m.start()), 'asm', first,
                                  'x18' if X18.search(text) else ''))
        # signal
        for m in SIG_TOKENS.finditer(code):
            tok = m.group(1)
            if tok in NOT_SIGNAL:
                continue
            ln = line_of(m.start())
            sites.append(Site('signal', rel, ln, ctx(ln, m.start()), tok, norm(lines[ln - 1])))
        if rel in CONTEXT_FILES:
            for m in CTX_MEMBER.finditer(code):
                ln = line_of(m.start())
                sites.append(Site('signal', rel, ln, ctx(ln, m.start()), '.' + m.group(1), norm(lines[ln - 1])))
            for m in re.finditer(r'(?<![\w.])ucontext_t\b', code):
                ln = line_of(m.start())
                sites.append(Site('signal', rel, ln, ctx(ln, m.start()), 'ucontext_t', norm(lines[ln - 1])))
        for m in SIG_NUM_CASE.finditer(code):
            ln = line_of(m.start())
            c = ctx(ln, m.start())
            if 'Signal' in c:
                sites.append(Site('signal', rel, ln, c, 'case ' + m.group(1), norm(lines[ln - 1])))
        # page
        for m in PAGE_API.finditer(code):
            ln = line_of(m.start())
            sites.append(Site('page', rel, ln, ctx(ln, m.start()), m.group(1), norm(lines[ln - 1])))
        for ln, text in enumerate(lines, 1):
            lits = list(PAGE_LIT.finditer(text))
            if not lits:
                continue
            if not rel.startswith(PLATFORM_DIRS):
                names = [n for n in PAGE_CONTEXT.findall(text) if not PAGE_NOT_MEMORY.match(n)]
                if not names:
                    continue
            pos = starts[ln - 1]
            for m in lits:
                sites.append(Site('page', rel, ln, ctx(ln, pos + m.start()), m.group(1).lower(), norm(text)))
    sites.sort(key=lambda s: (CLASSES.index(s.cls), s.file, s.line, s.token))
    return sites


# ---- the verdicts (read by hand; the M0-c report) -------------------------------------------------
# asm-apple: (file, context) -> (verdict, reason)
H = 'holds'
B = 'breaks'
ASM_VERDICTS = {
    ('src/common/asm_name.h', '#define BOF3_ASM_NAME'):
        ('no_instruction', 'an asm label on a declaration (BOF3_SYM gives the `_` prefix on Mach-O); no instruction'),
    ('src/game/core/mode_tasks.cpp', 'RunTask'):
        ('no_instruction', 'an empty barrier, `asm volatile("" ::: "memory")`'),
    ('src/game/field/party_action.cpp', 'Form2BeginRest1e'):
        ('no_instruction', 'an empty template, `asm volatile("" : "+r"(upper))`: a value kept in a register'),
    ('src/os/fp_control.h', 'Fpcr'):
        (H, '`mrs %0, fpcr`: no argument, no stack, no x18'),
    ('src/os/fp_control.h', 'SetFpcr'):
        (H, '`msr fpcr, %0`: no argument, no stack, no x18'),
    ('src/game/field/field_4.cpp', 'DirectionInPointer'):
        (H, '`ldrb` and `bfi` on compiler-given registers (operands, not a call); clang allocates no x18 on Apple'),
    ('src/game/magic/magic_fx_4.cpp', 'AnimationInPointer'):
        (H, '`ldrb`, `add`, `bfi` on compiler-given registers (operands, not a call)'),
    ('src/game/magic/breath_mote.cpp', 'Port_DroppedCall'):
        (H, 'a lone `ret` in a naked function: nothing read or written'),
    ('src/game/field/area_map.cpp', 'MoveCmd_TestFB'):
        (H, '`b FieldMisc_TestFB`: a tail jump, w0, w1, lr and the stack left as the caller put them; caller and callee '
            'are both compiled for Apple, so the packed stack and the caller-extended narrow arguments are theirs'),
    ('src/game/field/area_map.cpp', 'MoveCmd_TestFC'):
        (H, '`b FieldMisc_TestFC`: as MoveCmd_TestFB'),
    ('src/game/core/sound.cpp', 'Sound_StopMusic'):
        (H, 'BOF3_A64_TABLE_JUMP: x16 only, x0..x8, q0..q7 and sp untouched, so any argument count and any packing '
            'reach the target as the Apple-compiled caller put them; no x18 (the :lo12: spelling is seam 10)'),
    ('src/game/core/sound.cpp', 'Sound_ResumeAll'):
        (H, 'BOF3_A64_TABLE_JUMP: as Sound_StopMusic'),
    ('src/game/core/sound.cpp', 'Sound_MusicPlaying'):
        (H, 'BOF3_A64_TABLE_JUMP: as Sound_StopMusic'),
    ('src/game/field/field_6.cpp', 'Scenario_CallA'):
        (H, 'BOF3_A64_SCENARIO_CALL: x9..x12, x16 scratch; x0..x8 and q0..q7 saved in a 0xE0 frame and sp back to '
            'its arrival value before `br`, so stack arguments lie where the caller packed them; w0 & 0xFF is a '
            'zero-extended 32-bit `unsigned` (Scenario_CallA(unsigned)); Scenario_CodeLookup(uint32_t) gets w0 = a '
            '32-bit word; no x18'),
    ('src/game/field/field_6.cpp', 'Scenario_CallB'):
        (H, 'BOF3_A64_SCENARIO_CALL: as Scenario_CallA'),
    ('src/game/platform/magic_080.cpp', 'Cfg_Load'):
        (H, 'BOF3_A64_CFG_FRAME: no argument in, x0 = the frame out to a one-argument body; fp/lr pair kept, sp '
            '16-aligned; no x18'),
    ('src/game/task_switch_aarch64.h', 'Task_RunAll'):
        (H, 'no argument; saves AAPCS64 callee-saved x19..x30, d8..d15 (Apple keeps the same set); no x18; '
            'x9..x14 scratch'),
    ('src/game/task_switch_aarch64.h', 'Task_BackToScheduler'):
        (H, 'reached by `b`; x9..x12 scratch; no x18'),
    ('src/game/task_switch_aarch64.h', 'Task_SetStackBase'):
        (H, 'the watch path saves the temporaries around its `bl`; on Apple without x18 (BOF3_TASK_SAVE_X18_X30: '
            '`str x30` / `ldr x30` at the pair\'s slot), which a program must not write; Linux keeps `stp x18, x30` '
            '(M1-a; the census found it breaking in M0-c)'),
    ('src/game/task_switch_aarch64.h', 'Task_Sleep'):
        (H, 'one `int` argument in w0, stored with `strh` (the low 16 bits): Apple\'s caller extension does not '
            'matter; no x18'),
    ('src/game/task_switch_aarch64.h', 'Task_Restart'):
        (H, 'one pointer argument in x0; no x18'),
    ('src/game/task_switch_aarch64.h', 'Task_Exit'):
        (H, 'no argument; no x18'),
    ('src/os/posix/own_stack.cpp', 'file'):
        (H, 'Bof3Os_StackSwitch(void**, void*): two pointer arguments in x0, x1; saves x19..x30, d8..d15, FPCR, FPSR; '
            'never touches x18 (Android\'s and Apple\'s platform register). Its symbols and the `.type`, `.size`, '
            '`.hidden` lines are in both formats\' spelling by common/asm_name.h (seam 10, M1-a)'),
}

# signal: (file, context, token or '*'[, a piece of the code line]) -> (verdict, reason)
O = 'other_arm'
SIG_VERDICTS = {
    # Wave M1-c (docs/macos-round.md seam 8): the catcher's Darwin arms read the record through the pointer; the
    # Linux arms keep their names, behind `#if !defined(__APPLE__)` or `#elif` after the Darwin arm.
    ('src/hook/cpu_context.h', 'CtxIp', '.pc'): (O, "Linux's mcontext_t member (c.pc), its arm alone; the Darwin arm "
                                                 "reads c.__ss.__pc (measured, M0-c) of the record *uc_mcontext"),
    ('src/hook/cpu_context.h', 'CtxSp', '.sp'): (O, "Linux's mcontext_t member (c.sp), its arm alone; the Darwin arm "
                                                 "reads c.__ss.__sp (from memory; crash_context_probe reads it)"),
    ('src/hook/cpu_context.h', 'CtxSetIp', '.pc'): (O, "Linux's member, written, its arm alone; the Darwin arm writes "
                                                    "c.__ss.__pc (crash_context_probe resumes there)"),
    ('src/hook/crash_aarch64.h', 'FillRegisters', '*'): (O, "Linux's mcontext_t members (regs[31], pstate, "
                                                         "fault_address, the __reserved records' esr): FillRegisters "
                                                         "is Linux's; macOS takes FillRegistersDarwin"),
    ('src/hook/crash_aarch64.h', 'FillRegistersDarwin', '*'): (H, "r.pstate, r.fault_address: the report's own "
                                                               "fields, filled from Darwin's __ss.__cpsr and "
                                                               "__es.__far (from memory; crash_context_probe reads "
                                                               "them against real faults)"),
    ('src/hook/crash_posix.cpp', 'file', 'SIGSEGV'): (H, 'kSignals: the catcher arms SIGSEGV'),
    ('src/hook/crash_posix.cpp', 'file', 'SIGBUS'): (H, 'kSignals: the catcher arms SIGBUS too, which macOS ARM64 '
                                                     'raises for a mapped page without the access (M0-c)'),
    ('src/hook/crash_posix.cpp', 'file', 'SIGILL'): (H, 'kSignals: a POSIX name'),
    ('src/hook/crash_posix.cpp', 'file', 'SIGFPE'): (H, 'kSignals: a POSIX name'),
    ('src/hook/crash_posix.cpp', 'file', 'SIGABRT'): (H, 'kSignals: a POSIX name'),
    ('src/hook/crash_posix.cpp', 'file', 'sigaction'): (H, 'g_old[NSIG], g_old_trap, Handled\'s parameter: struct '
                                                        'sigaction, POSIX'),
    ('src/hook/crash_posix.cpp', 'file', 'ucontext_t'): (H, "Fill's parameter type: POSIX's name (<signal.h>'s on "
                                                         "macOS)"),
    ('src/hook/crash_posix.cpp', 'Name', '*'): (H, 'the names by the POSIX constants, not numbers: right on Darwin'),
    ('src/hook/crash_posix.cpp', 'Handled', '*'): (H, 'SA_SIGINFO, sa_sigaction: POSIX'),
    ('src/hook/crash_posix.cpp', 'Fill', 'greg_t'): (O, 'the x86 arms (gregs): not compiled for ARM64'),
    ('src/hook/crash_posix.cpp', 'Fill', 'REG_*'): (O, 'the x86 arms (gregs): not compiled for ARM64'),
    ('src/hook/crash_posix.cpp', 'Fill', 'uc_mcontext', 'gregs'): (O, 'the x86 arms (gregs)'),
    ('src/hook/crash_posix.cpp', 'Fill', 'uc_mcontext', '*uc->uc_mcontext'): (H, "the Darwin arm: the record through "
                                                                              "the pointer (measured, M0-c), to "
                                                                              "FillRegistersDarwin, CtxIp, CtxSp"),
    ('src/hook/crash_posix.cpp', 'Fill', 'uc_mcontext'): (O, "Linux's aarch64 arm, which hands uc_mcontext by value; "
                                                           "behind the Darwin arm's #elif"),
    ('src/hook/crash_posix.cpp', 'Fill', 'ESR_MAGIC'): (O, "Linux's aarch64 arm (asm/sigcontext.h's record); the "
                                                         "Darwin arm reads __es.__esr"),
    ('src/hook/crash_posix.cpp', 'Fill', 'SI_KERNEL'): (O, "Linux's `sent` test, its arm alone; the Darwin arm tells "
                                                         "a fault by the exception state (crash_aarch64.h "
                                                         "IsAccessFault)"),
    ('src/hook/crash_posix.cpp', 'Fill', 'si_code', 'sent'): (O, "`si_code <= 0` as sent, Linux's arm alone (M0-c "
                                                               "measured it false on a Mac: raise gives 2, kill 0)"),
    ('src/hook/crash_posix.cpp', 'Fill', 'si_code'): (H, 'the sub-code copied into the report: POSIX'),
    ('src/hook/crash_posix.cpp', 'Fill', 'SIGSEGV'): (H, 'the access address is read for SIGSEGV or SIGBUS: both, so '
                                                      "macOS's SIGBUS for a mapped page is named"),
    ('src/hook/crash_posix.cpp', 'Fill', 'SIGBUS'): (H, 'as SIGSEGV in Fill'),
    ('src/hook/crash_posix.cpp', 'Fill', 'si_addr'): (H, 'POSIX'),
    ('src/hook/crash_posix.cpp', 'Fill', '.sp'): (H, "f.sp: the report's own field, not the context"),
    ('src/hook/crash_posix.cpp', 'Fill', '.pstate'): (H, "f.a64.pstate: the report's own field, not the context"),
    ('src/hook/crash_posix.cpp', 'Fill', '.fault_address'): (H, "f.a64.fault_address: the report's own field, not "
                                                              "the context"),
    ('src/hook/crash_posix.cpp', 'PassOn', 'si_code'): (O, "`si_code <= 0` re-raises a sent signal: Linux's arm "
                                                         "alone; the Darwin arm tells SIGSEGV and SIGBUS by "
                                                         "IsAccessFault and sends any other again"),
    ('src/hook/crash_posix.cpp', 'PassOn', 'uc_mcontext'): (H, "the Darwin arm: the record through the pointer, for "
                                                             "IsAccessFault"),
    ('src/hook/crash_posix.cpp', 'PassOn', 'ucontext_t'): (H, 'a cast; POSIX'),
    ('src/hook/crash_posix.cpp', 'PassOn', 'SIGSEGV'): (H, "the Darwin arm: the two access signals, told by the "
                                                        "exception state"),
    ('src/hook/crash_posix.cpp', 'PassOn', 'SIGBUS'): (H, 'as SIGSEGV in PassOn'),
    ('src/hook/crash_posix.cpp', 'PassOn', 'si_addr'): (H, 'POSIX'),
    ('src/hook/crash_posix.cpp', 'PassOn', '*'): (H, 'sigaction, SA_SIGINFO, sa_sigaction: POSIX'),
    ('src/hook/crash_posix.cpp', 'ResumeInEndAsFatal', '*'): (H, "the Darwin arm's step-23 end: the record through "
                                                               "the pointer, its __ss.__sp, __fp, __lr and pc "
                                                               "(CtxSetIp) written; that the kernel resumes there is "
                                                               "from memory, crash_context_probe measures it"),
    ('src/hook/crash_posix.cpp', 'OnSignal', 'ucontext_t'): (H, 'a cast; POSIX'),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'ucontext_t'): (H, 'a cast; POSIX'),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'greg_t'): (O, 'the x86 arms (gregs)'),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'REG_*'): (O, 'the x86 arms (gregs)'),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'uc_mcontext', 'gregs'): (O, 'the x86 arms (gregs)'),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'uc_mcontext', '*static_cast'): (H, "the Darwin arm: the record through "
                                                                            "the pointer, to CtxIp / CtxSp"),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'uc_mcontext'): (O, "Linux's aarch64 arm (`const mcontext_t& m`, by value); "
                                                             "behind the Darwin arm's #elif"),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'mcontext_t'): (O, "as uc_mcontext in OnTrap: Linux's arm"),
    ('src/hook/crash_posix.cpp', 'OnTrap', '.pstate'): (O, "m.pstate: Linux's member, its arm alone; the Darwin arm "
                                                         "reads __ss.__cpsr"),
    ('src/hook/crash_posix.cpp', 'OnTrap', 'si_code'): (H, 'printed and named in the Fatal: POSIX'),
    ('src/hook/crash_posix.cpp', 'OnTrap', '*'): (H, 'sigaction, SA_SIGINFO: POSIX'),
    ('src/hook/crash_posix.cpp', 'Crash_WatchBreaks', '*'): (H, 'SIGTRAP with SA_SIGINFO | SA_ONSTACK: POSIX; that macOS '
                                                              'raises SIGTRAP for `brk` is from memory '
                                                              '(crash_context_probe checks it)'),
    ('src/hook/crash_posix.cpp', 'Crash_Start', '*'): (H, "sigaltstack (64 KB; Darwin's MINSIGSTKSZ is 32 KB, measured "
                                                        "in M0-c) and sigaction for kSignals: POSIX. Linux's log line "
                                                        "names `signals 4, 6, 7, 8, 11` (a string); the Darwin arm's "
                                                        "names them by these constants"),
    ('src/hook/crash.cpp', 'SignalName', '*'): (O, "Linux's numbers (4 SIGILL, 6 SIGABRT, 7 SIGBUS, 8 SIGFPE, 11 "
                                                 "SIGSEGV), behind #if !defined(__APPLE__); on macOS, where SIGBUS is "
                                                 "10 and 7 SIGEMT (measured, M0-c), crash.cpp declares SignalName "
                                                 "and crash_posix.cpp defines it by the constants"),
    ('src/os/posix/process.cpp', 'ChildEnd', 'SIGKILL'): (H, 'sends SIGKILL (9 by POSIX\'s XSI on both systems); no '
                                                           'handler'),
}

# page: (file, context, token or '*'[, a piece of the code line]) -> (verdict, reason)
NOT_PAGE = 'not_page'
PAGE_VERDICTS = {
    ('src/hook/crash_darwin.h', 'file', '4096'): (NOT_PAGE, 'kMaxImages: a count of loaded images'),
    ('src/os/posix/memory.cpp', 'PageSize', '_SC_PAGESIZE'): ('page_sysconf', "the system's page; PageSpan (MemProtect, "
                                                              'MemRestore) and MemQuery round by it'),
    ('src/os/posix/own_stack.cpp', 'PageBytes', '_SC_PAGESIZE'): ('page_sysconf', "the own stack's guard, a whole "
                                                                  'system page (its comment: 4 KB is wrong on 16 KB)'),
    ('src/os/posix/module.cpp', 'ModuleImage', '_SC_PAGESIZE'): ('page_sysconf', "a module's load address, its first "
                                                                 "segment's page (dl_iterate_phdr: seam 3 on macOS)"),
    ('src/hook/crash_posix.cpp', 'Crash_Start', '_SC_PAGESIZE'): ('page_sysconf', "g_page: the stack-overflow test's "
                                                                  'page under the armed stack'),
    ('src/os/posix/addr_window.cpp', 'FenceRange', 'getpagesize'): ('page_sysconf', "the low fence's halving stops at a "
                                                                     'page (seam 6: no fence on macOS)'),
    ('src/os/posix/addr_window.cpp', 'HeldRanges', '4096'): (NOT_PAGE, 'a /proc/self/maps line buffer (seam 4)'),
    ('src/os/posix/env.cpp', 'ExecutablePath', '4096'): (NOT_PAGE, "a path buffer (PATH_MAX's size)"),
    ('src/os/posix/running.cpp', 'ProgramsRunning', '4096'): (NOT_PAGE, 'a /proc link buffer (seam 4)'),
    ('src/os/posix/process.cpp', 'ChildStart', '4096'): (NOT_PAGE, "a child's input cap, a pipe's capacity, not a "
                                                         "page: Linux's comment says PIPE_BUF; the Darwin arm's says a "
                                                         'pipe holds 16 KB there (from memory; PIPE_BUF is 512, measured '
                                                         'in M0-c), which tools/platform_probe/m1/spawn_probe.cpp measures '
                                                         '(M1-h)'),
    ('src/os/posix/process.cpp', 'FixLoadAddress', '4096'): (NOT_PAGE, "a path buffer for _NSGetExecutablePath (M1-h)"),
    ('src/hook/exe_host_posix.cpp', 'file', '0x4000'): ('page_16k', "kMacPage: Apple silicon's 16 KB page (M0-c, "
                                                        'measured); PreInit commits .game and .pool to its edge, and '
                                                        "CheckLayout reads the run's end back (M1-h)"),
    ('src/os/heap_arena.cpp', 'OpenAt', '0x1000'): ('page_4k_holds', 'a 4 KB-aligned base and size are accepted; Open '
                                                    'reserves and CommitTo commits by kGrain (64 KB), so every commit '
                                                    'is whole 16 KB pages'),
    ('src/os/heap_arena.cpp', 'OpenInWindow', '0x1000'): ('page_4k_holds', 'the size is checked against 4 KB, the base '
                                                          'against kGrain (64 KB); CommitTo commits by kGrain'),
    ('src/hook/window_layout.h', 'file', '0x4000'): ('page_16k', "the stack's guard and the stack on whole 16 KB pages "
                                                     '(design 2.5): holds on 16 KB pages'),
    ('src/hook/window_layout.h', 'file', '0x1000'): (NOT_PAGE, "the PE header's own size (kStubVa - kImageBase), a "
                                                     "layout fact; on 16 KB pages it shares a page with .stub's first "
                                                     '0x3000 bytes, and both are closed (the assert after it)'),
    ('src/hook/exe_window.h', 'file', '0x1000'): (NOT_PAGE, "kImageSpan: the PE header's 0x1000 in the image's span"),
    ('src/hook/exe_host_posix.cpp', 'Fence', '0x1000'): (NOT_PAGE, "the PE header's own size in a refusal's range "
                                                         '(row 1a); its comment says so'),
    ('src/hook/exe_host_posix.cpp', 'CheckLayout', '0x1000'): (NOT_PAGE, "the PE header's own size (design 2.5); its "
                                                               'comment says so'),
    ('src/hook/snapshot.cpp', 'file', '0x1000', 'kPage'): ('page_4k_holds', "kPage: CurrentSpan rounds .bss's end for "
                                                           'the hosted build (not a Mac build); ArenaReady touches one '
                                                           'byte every 4 KB, finer than 16 KB, so every page is still '
                                                           'touched; the self-test aligns a stand-in arena'),
    ('src/hook/snapshot.cpp', 'file', '0x1000'): (NOT_PAGE, "a game range's size in the quicksave's list of ranges "
                                                  '(the row names Gfx_ClutRows)'),
    ('src/hook/snapshot.cpp', 'file', '0x4000'): (NOT_PAGE, "kSlice: a 32-bit build's task slice"),
    ('src/hook/snapshot.cpp', 'EnvValue', '16384'): (NOT_PAGE, 'a text buffer'),
    ('src/hook/statehash.cpp', 'file', '0x1000'): (NOT_PAGE, "kPage: the state hash's block of the image (its file "
                                                   'format), never mapped or protected by it'),
    ('src/hook/bind.cpp', 'file', '0x1000'): (NOT_PAGE, "kOwnBytes: the retired narrow build's thunk page, a count of "
                                              'own-page tokens'),
    ('src/hook/bind.cpp', 'Bind_Report', '0x1000'): (NOT_PAGE, "kPage: a log line's count of Capcom's .data pages (VA "
                                                     'arithmetic), no protection'),
    ('src/hook/crash.cpp', 'file', '0x1000'): (NOT_PAGE, "kOwnPageBytes: the own page's tokens, no memory behind them"),
    ('src/hook/code_bytes.cpp', 'Add', '0x1000'): (NOT_PAGE, "an operand run's size cap"),
    ('src/hook/detour.cpp', 'file', '16384'): (NOT_PAGE, 'kMaxOwned: a count of functions'),
    ('src/hook/draw_order.cpp', 'TagList', '4096'): (NOT_PAGE, "a walk's step cap"),
    ('src/hook/stp_census.cpp', 'SampleCells', '4096'): (NOT_PAGE, "a walk's cell cap"),
    ('src/hook/exe_icon_sdl.cpp', 'EnvPath', '4096'): (NOT_PAGE, 'a path buffer'),
    ('src/hook/exe_image.cpp', 'ReadWhole', '4096'): (NOT_PAGE, 'a read buffer'),
    ('src/hook/exe_image.cpp', 'ReadText', '4096'): (NOT_PAGE, 'a read buffer'),
    ('src/hook/exe_image.cpp', 'ExeImage_OptSelfTest', '0x1000'): (NOT_PAGE, "a self-test image's VA"),
    ('src/hook/exe_own.cpp', 'GpuGteConstants', '0x1000'): (NOT_PAGE, "the GTE's fixed-point one (1.0 as 4.12)"),
    ('src/hook/input_script.cpp', 'file', '*'): (NOT_PAGE, "the pad's button bits"),
    ('src/hook/log.cpp', 'LogOpen', '4096'): (NOT_PAGE, 'a path buffer'),
}


def lookup(table, s):
    """The most specific entry: one with a piece of the code line first, then (context, token), (context, *),
    (*, token), (*, *)."""
    tok = 'REG_*' if s.token.startswith('REG_') else s.token
    for k in table:
        if len(k) == 4 and k[0] == s.file and k[1] == s.context and k[2] in (tok, '*') and k[3] in s.code:
            return table[k], k
    for k in ((s.file, s.context, tok), (s.file, s.context, '*'), (s.file, '*', tok), (s.file, '*', '*')):
        if k in table:
            return table[k], k
    return None, None


def attach(sites):
    """Fill each site's verdict; return the table keys no site used."""
    used = set()
    for s in sites:
        if s.cls == 'asm-apple':
            k = (s.file, s.context)
            if k in ASM_VERDICTS:
                s.verdict, s.reason = ASM_VERDICTS[k]
                used.add(('asm-apple',) + k)
            # a block naming x18 cannot hold (the ratchet: a new x18 is refused until read)
            if s.x18 and s.verdict == H:
                s.verdict, s.reason = 'unread', 'names x18 but its verdict says holds: read it again'
        else:
            v, k = lookup(SIG_VERDICTS if s.cls == 'signal' else PAGE_VERDICTS, s)
            if v:
                s.verdict, s.reason = v
                used.add((s.cls,) + k)
    stale = [('asm-apple',) + k for k in ASM_VERDICTS if ('asm-apple',) + k not in used]
    stale += [('signal',) + k for k in SIG_VERDICTS if ('signal',) + k not in used]
    stale += [('page',) + k for k in PAGE_VERDICTS if ('page',) + k not in used]
    return stale


HDR = ['row', 'class', 'file', 'line', 'context', 'token', 'x18', 'verdict', 'reason', 'code']


def write_tsv(path, sites, counts):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    clean = lambda v: str(v).replace('\t', ' ')
    with open(path, 'w', encoding='utf-8', newline='\n') as o:
        o.write('# analysis/mac_census.tsv: the asm an aarch64 build compiles read against Apple\'s ARM64 calling rule, '
                'the signal sites and the page constants in src/ (tools/mac_census.py; docs/macos-round.md 1.3 seams '
                '8, 11, 12, wave M0, unit M0-c). Our own file names, functions, source lines and reasons only. Keyed '
                'by (class, file, context, token, code); line is where it was read.\n')
        o.write('#' + '\t'.join(HDR) + '\n')
        for s in sites:
            o.write('site\t' + '\t'.join(clean(x) for x in (s.cls, s.file, s.line, s.context, s.token, s.x18,
                                                              s.verdict, s.reason, s.code)) + '\n')
        for k, v in counts:
            o.write(f'#count\t{k}\t{v}\n')


def counts_of(sites):
    out = [('sites', len(sites))]
    for c in CLASSES:
        out.append(('class:' + c, sum(1 for s in sites if s.cls == c)))
    by = collections.Counter((s.cls, s.verdict) for s in sites)
    for (c, v) in sorted(by, key=lambda k: (CLASSES.index(k[0]), k[1])):
        out.append((f'{c}:{v}', by[(c, v)]))
    out.append(('asm-apple:names_x18', sum(1 for s in sites if s.x18)))
    return out


def committed(path):
    c = collections.Counter()
    with open(path, encoding='utf-8') as f:
        for row in f:
            if row.startswith('site\t'):
                p = row.rstrip('\n').split('\t')
                r = dict(zip(HDR, p))
                c[(r['class'], r['file'], r['context'], r['token'], r['code'])] += 1
    return c


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', default=DEFAULT_OUT)
    ap.add_argument('--counts', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--list', metavar='CLASS')
    a = ap.parse_args()

    files = dc.load_sources()
    sites = scan(files)
    stale = attach(sites)
    counts = counts_of(sites)
    if a.list:
        for s in sites:
            if s.cls == a.list:
                print(f'{s.file}:{s.line}\t{s.context}\t{s.token}\t{s.x18}\t{s.verdict}\t{s.code[:120]}')
        print(f'{sum(1 for s in sites if s.cls == a.list)} rows')
        return 0
    if a.counts:
        for k, v in counts:
            print(f'{k}\t{v}')
        return 0
    if a.check:
        path = os.path.join(ROOT, a.out) if not os.path.isabs(a.out) else a.out
        if not os.path.exists(path):
            print(f'mac_census --check: {a.out} is missing; run tools/mac_census.py')
            return 1
        have = committed(path)
        now = collections.Counter(s.key() for s in sites)
        new = [(k, n - have.get(k, 0)) for k, n in sorted(now.items()) if n > have.get(k, 0)]
        gone = [(k, have[k] - now.get(k, 0)) for k in sorted(have) if now.get(k, 0) < have[k]]
        unread = [s for s in sites if s.verdict == 'unread']
        line = {}
        for s in sites:
            line.setdefault(s.key(), s.line)
        fail = 0
        if new:
            fail = 1
            print(f'mac_census --check: {sum(n for _, n in new)} site(s) the committed file does not list - read each '
                  f'against Apple\'s rule, its signal or its page, give it a verdict in tools/mac_census.py and rerun it:')
            for k, n in new:
                print(f'  {k[0]:9} {k[1]}:{line[k]}  {k[2]}  {k[3]}  (x{n})  {k[4][:100]}')
        if gone:
            fail = 1
            print(f'mac_census --check: {sum(n for _, n in gone)} listed site(s) gone - rerun tools/mac_census.py so '
                  f'the file shrinks with the work:')
            for k, n in gone:
                print(f'  {k[0]:9} {k[1]}  {k[2]}  {k[3]}  (x{n})  {k[4][:100]}')
        if unread:
            fail = 1
            print(f'mac_census --check: {len(unread)} site(s) with no verdict (the VERDICTS tables):')
            for s in unread:
                print(f'  {s.cls:9} {s.file}:{s.line}  {s.context}  {s.token}  {s.reason}')
        if stale:
            fail = 1
            print(f'mac_census --check: {len(stale)} verdict(s) that match no site - remove them:')
            for k in stale:
                print('  ' + '  '.join(k))
        if fail:
            return 1
        print('mac_census: ok (' + ', '.join(f'{k} {v}' for k, v in counts) + ')')
        return 0
    out = os.path.join(ROOT, a.out) if not os.path.isabs(a.out) else a.out
    write_tsv(out, sites, counts)
    for k, v in counts:
        print(f'{k}\t{v}')
    try:
        print('wrote', os.path.relpath(out, ROOT).replace(os.sep, '/'))
    except ValueError:   # another drive
        print('wrote', out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
