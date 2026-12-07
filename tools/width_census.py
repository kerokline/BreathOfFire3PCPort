#!/usr/bin/env python
"""The width census: every site in src/ that assumes a pointer is 32 bits wide.

    python tools/width_census.py                 # write analysis/width_census.tsv, print the counts
    python tools/width_census.py --out FILE      # write elsewhere
    python tools/width_census.py --counts        # print the counts only, write nothing
    python tools/width_census.py --check         # fail on a live site the committed file does not list,
                                                 # or a live asm block / aarch64 #error with no ARM64
                                                 # standing in analysis/arm64_standings.tsv, or a
                                                 # standing no block takes (the ARM64 section below)
    python tools/width_census.py --arm64         # the ARM64 standings, joined with today's lines
    python tools/width_census.py --list CLASS    # print every site of one class, write nothing
    python tools/width_census.py --list long_double   # every live use of long double, by file (the x87 round)
    python tools/width_census.py --based         # the based view: write analysis/based_census.tsv and
                                                 # analysis/based_code_words.tsv, print its counts
    python tools/width_census.py --based --counts  # the based view's counts only
    python tools/width_census.py --check-based   # fail on a new bare widening (any spelling) the committed
                                                 # analysis/based_census.tsv does not list, or a crossing
                                                 # of the window with no verdict in analysis/based_verdicts.tsv,
                                                 # or a verdict no row takes (an orphan), or a macro over a
                                                 # slot the census does not know;
                                                 # rule 12b: a new bare code-side widening fails with its fix
    python tools/width_census.py --check-based --no-bare-code
                                                 # rule 12b in full: every bare code-side widening fails,
                                                 # listed or not (after stage B's waves 1 to 3: call 4)

The based view (--based, --check-based) is group WA1 of the wide-image round
(docs/wide-image-round.md 4, docs/based-image-census.md): every live crossing
of the 4 GB window classed by what lies on the other side, the widening
spellings this census did not see, and the hand verdicts joined. Its section
is above "Counts, output, check"; it leaves the default outputs and --check as
they were. --check-based is for CI after stage B (WB1 rewrites the bare
widenings to one helper), not before.

Stage B's doors (unit W0-t, docs/wide-image-stage-b.md 3; the doors section
below): a use of `Wide(T, w)`, `CodeFn(T, w)`, `CodeTarget(w)` or `DInputOf(w)`
is a `widen_use` row of the based view, not a bare widening, and a door's own
body is spelled `door`; `OwnCode(f)` and `DInputWord(p)` are `low32` rows (the
checked narrowing, by construction); a cast inside `BOF3_VALUE_IN_POINTER(...)` is
side `value_in_pointer` by its spelling (design 9.3), beside the VALUE_IN_POINTER list
of lines kept until the markers land; a narrowing of a static declared by
`BOF3_IN_WINDOW(T, name, ...)` is side `room` (design 5.1). Rule 12b (design
9.4): in --check-based a bare `widen` row with side `code` fails, naming
file:line and the door to spell it with; the committed file's rows are
waves 1 to 3's to rewrite, so only a row it lacks fails until --no-bare-code.
`CallerTag(p)` (code_word.h) is a narrowing door as OwnCode is: a `low32`
row, func_ours. Wave 4's slot doors - `Slot.SetValue(p)`, `Slot.Value()`,
`Slot.v = w` and the per-file macros DInputSet / DInputAs / MUSIC_EVENT_SET /
MUSIC_EVENT / MUSIC_EVENT_CLOSED - are rows of the based view by their
spelling, with no verdict (the slot doors section there; unit W5-t).

A verdict row of analysis/based_verdicts.tsv is keyed by (class, file,
token, the line's text); one whose key no row of the based view holds is an
orphan - the site was rewritten, or the census stopped seeing it - and
--check-based fails on it (unit W5-t: a count that falls is read too).

Group XA1 of the 64-bit build round (docs/x64-build-round.md sections 0 and
3). The default view (--check, analysis/width_census.tsv) was that round's
census of the narrow 64-bit build. It reads source, not a build, so stage D's
retirement of the narrow build (docs/wide-image-stage-d.md, WD2-t) leaves it
standing: a site that assumes a pointer is 32 bits wide (a bare narrowing or
widening, a `long`, asm, a naked function, a width `#if`) is as wrong in the
based build, and --check still refuses a new one. `narrow` in it names a cast
that narrows a pointer, not the narrow build. Reads src/, symbols.toml and src/hook/exe_host.cpp - no game data - and
writes our own source lines, addresses and names only. It reuses
tools/data_census.py's reader (comment and string blanking, so a spelling in
a comment is not a site; the line numbering), as tools/reloc_census.py does.

**Standing** (the `standing` column): `fuzz` for any file whose name holds
`fuzz` (the shadow fuzz and its harnesses: hosted only, 32-bit for ever,
section 2 of the round doc), else `live`. Counts are given for both and for
the live files alone; --check gates the live rows only.

**The classes** (the `class` column), each with its `detail` sub-class:

  narrow        a native address narrowed into a 32-bit slot:
                `static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(x))`
                and the spellings with U / unsigned / unsigned long / uint32_t
                for the outer cast and size_t for the inner; `reinterpret_cast<U>(f)`
                (an integer cast of a pointer, `detail` prefixed `rc_int:`,
                which x86-64 refuses outright). `detail` says what is narrowed,
                read from the argument (classify_native):
                  helper_def    the body of a one-line helper (`Key(const void* p)`,
                                `Address`, `Addr`, `Va`, `AsU32`...): what it
                                narrows is its callers', listed as `narrow_call`
                                rows
                  func_ours     a function of ours (`&Name` of a function defined
                                in src/, `callee`, `entry`, `__builtin_return_address`)
                  object_ours   an object of ours (`&g_x`, a static table, a
                                local, a buffer of ours, `__ImageBase`)
                  pool          the draw pool (`draw_pool::Items()`, a packet or
                                primitive pointer into it: exe_layout.h's low block)
                  windows       a Windows object, function or handle (`BaseAddress`,
                                `ExceptionAddress`, the TEB, a module, `&GetTickCount`,
                                a DirectInput descriptor)
                  image         an address inside the image (a typed name, `Img(...)`,
                                a view of one, a pointer our text helpers return)
                  image_local   in a game file, a local pointer or an offset of one
                                (`s`, `o + 8`, `Cur() + 0x2E`, `Party(who)`, `rv::Bytes(X)`): the
                                record the function works on, handed out of the
                                image. By rule, not by eye: an object of ours in
                                a game file is `g_`-named or `&`-taken (above)
                  crt           our C run time's object (`Crt_GetPtd`, a FILE)
                  heap          a block from `malloc` / `Crt_malloc`: the heap the
                                game sees (XA2's low arena)
                  unread        none of the above matched: a row for stage B2 to
                                read by hand (the argument is in `token`)
  narrow_call   a call of a narrowing helper defined in the same file (or in a
                header the file includes), classified like `narrow`; the helper
                in `type`. A call spelled with a qualifier is one when the
                qualifier names a namespace the helper's definition lies in
                (`sound::Address(p)`, helper_ns); another qualifier or a member
                call is another function (unit WC1-c, 2026-12-03)
  widen         a 32-bit word used as a native address:
                `reinterpret_cast<T>(static_cast<std::uintptr_t>(w))` and
                `reinterpret_cast<T>(::bof3::Img(va))` (Img returns the 32-bit
                word today). `type` is T; `detail`:
                  code_place    the word is `::bof3::Code(...)`, `CodeToCall`,
                                `CodePlace`, `CodePlaceToCall`: a code place
                  img_place     `::bof3::Img(...)`: a data place
                  word_read     a word read out of memory (`Long(Mem(...))`,
                                `UL(At(...))`, `L(...)`, `D(...)`): a pointer
                                the image holds, data or code by `type`
                  param         a bare name or member (`address`, `a`, `va`, `s.address`)
                  other         anything else (the argument is in `token`)
                and `fnptr` in `type`'s suffix ` [fn]` when T is a function-pointer
                type (spelled, or an alias `using X = R (__cdecl*)(...)`).
                When T is a template parameter of the function the cast is in
                (`template <typename T> T Fn(U a) { return reinterpret_cast<T>(...); }`),
                its callers decide (template_side below): `type` gains
                ` [tmpl:fn]`, ` [tmpl:data]`, ` [tmpl:mixed]`, ` [tmpl:scalar]`
                or ` [tmpl:uncalled]`, and ` [fn]` when every instantiation is
                a function pointer (or an uncalled helper is named `Fn` / `Raw`).
  long          `unsigned long` and `long` spelled in src/ (not `long long`,
                not `long double`, which is the long_double class): `detail` ul or l. And the generated ctypes:
                one row per symbols.toml [[data]] / [[block]] entry whose ctype
                spells `long` (`file` symbols.toml, `detail` ctype:<ctype>).
                Marked, not judged: Win64 is LLP64 (32 bits), LP64 is not.
  asm           one row per inline-asm block (`asm(`, `__asm__(`, with or
                without volatile / goto), `detail` the class of section 0 of the
                round doc, the first that applies:
                  stack         its text has push, pop, call, jmp, ret, a j-branch,
                                esp or ebp
                  fs            else it reads fs:
                  x87           else any mnemonic is an x87 operation other than
                                fnstcw / fldcw / fnstsw
                  cw            else every mnemonic is fnstcw, fldcw, stmxcsr or ldmxcsr
                  other         else (cltd; idivl, a byte load, `in`, an empty barrier)
                `type` holds the distinct mnemonics; `token` the first statement.
  asm_alias     an asm label alias on a declaration: `__asm__("_Music_Play")`,
                `detail` underscore (the i686 leading underscore spelled in the
                alias), or plain for a name spelled as it is on a variable or
                function declaration, `asm("fe2_escape_esp")` (no width
                assumption; listed so that it is not read as an asm block)
  asm_symbol    an operand in an asm template that names a C symbol by its
                i686 spelling, `call _Task_SetStackBase`, `jmp *(_soundrest_g+8)`;
                `detail` imagemove for `_Bof3_ImageMove` (an absolute load
                x86-64 cannot encode outside the low 2 GB), else underscore
  naked         a function with `__attribute__((naked))`; `token` its name
  fs_read       an `fs:` read (inside asm; `__readfsdword` if ever spelled)
  valloc_addr   a `VirtualAlloc` whose first argument is not null: a block at
                a chosen address
  sizeof_ptr    `sizeof(void*)`, `sizeof(T*)`, `sizeof(std::uintptr_t)`
  uintptr       every spelling of `std::uintptr_t` / `uintptr_t` (the ones
                inside a narrow or widen site too; the count is section 0's)
  fmt_place     a `%p` or `%08X` / `%08x` conversion in a format string;
                `token` the argument it prints, `detail`:
                  narrowed      the argument narrows a native address itself
                                (`reinterpret_cast<std::uintptr_t>`, a helper
                                `Address(p)`, a return address): B2's helper
                                decides what the print shows
                  pointer       the argument is a pointer (`%p`, `(void*)x`, a
                                Windows base, `self`): printed whole, 16 digits
                                on x86-64 where the design does not keep it low
                  word          anything else (a VA word, a count, a flag):
                                32 bits by nature, listed to be sure
  import_slot   one of exe_host.cpp kSlots' import slots: a 32-bit word of the
                image the exe host fills with a system DLL's function (`detail`
                windows_function, `token` DLL!name, `expr` the VA)
  ptr_member    a symbols.toml [[data]] row whose ctype holds a `*`: a
                pointer-typed member of the generated GameData (`using X_type
                = void *;` in symbols.gen.h), which is a 4-byte slot of the
                image that a 64-bit build would widen - XA3's build measured
                sizeof(GameData) 3,654,176 against 3,649,536 - and so stage
                B3's first unit (tools/gen_symbols.py emits a 32-bit slot for
                a pointer ctype). `token` the member, `type` its ctype (and
                count), `expr` its VA; `detail` what the slot holds, from the
                name and the row's evidence (SLOT_RULES):
                  windows_function   an import slot's typed name (the 14 above,
                                     seen from symbols.toml)
                  windows_object     a COM object of Windows' (DirectSound's,
                                     DirectInput's, the FMV's DirectDraw)
                  windows_handle     an HWND, HINSTANCE, HANDLE
                  ours_render        the render shim's objects (DirectDraw- and
                                     Direct3D-shaped, render_shim.cpp)
                  ours_decoder       the MP3 decoder's handle (src/audio/mp3.cpp)
                  ours_crt           a FILE of the C run time (file_io.cpp)
                  heap               a Crt_malloc block the game owns
                  code_table         a table of code words (bound by name)
                  image              a pointer into the image itself (a record,
                                     a string, a cell): 32 bits by design
  callconv      count only (no rows): __cdecl, __stdcall, __fastcall,
                __thiscall, WINAPI, CALLBACK, STDMETHODCALLTYPE spellings
  img_place     count only: `Img(`, `VaOf(`, `Code(` spellings

The four classes below were added for stage D's audit (docs/x64-build-round.md
6, 2026-11-07), after stage B had moved every narrowing into the helpers: they
list what the 64-bit build runs, so that a reader can say which of it could
`Fatal` and which of it the i686 build still forks by width.

  low32         every call of `Low32(p)` / `LowBlock(p, n)`, bare or spelled
                `::bof3::` (src/common/
                image_base.h: the one checked narrowing, a Fatal outside the
                4 GB window in the based build - at or above 4 GB in the
                narrow 64-bit build stage D retired); `detail` is the narrowed argument's class as
                `narrow`'s (classify_native; `heap` for LowBlock, whose
                argument is the block), `type` the helper. The audit reads the
                rows whose class is not `image` / `image_local` / `object_ours`
                / `func_ours` / `pool`: those are the addresses the low-memory
                design kept below 4 GB by placement (design doc 2) and the
                based design keeps in the window; the rest
                (`windows`, `crt`, `heap`, `unread`) are where a Fatal could
                fire in a run no route has made.
  handle_array  a Windows API that reads a NATIVE array of handles or pointers
                (`WaitForMultipleObjects[Ex]`, `MsgWaitForMultipleObjects[Ex]`,
                `ReadFileScatter`, `WriteFileGather`, and the sound layer's
                `msg_wait` slot call): the class of stage C's one defect, where
                `Music_Pump` handed two 32-bit image slots to such a call
                (section 5 of the round doc). `token` the array argument,
                `detail`: `none` (null), `native` (a local or static array of
                native words), `slot` (an image slot array, a typed name or a
                place in the image - wrong on x86-64 unless the site is i686-
                only), `unread`
  ptr_overlay   a struct or class of ours with a pointer-typed member, laid
                over bytes by `reinterpret_cast<Name*>(...)` /
                `static_cast<Name*>(...)`: C1's 23 `pointer-field` rows in
                analysis/typed_left.tsv were this shape before stage C (a
                native pointer type read 8 bytes of an image record). `token`
                the cast's argument, `type` the struct, `detail` the argument's
                class as `narrow`'s: `image` / `image_local` lay a native
                pointer over the image's 4-byte words (a 64-bit defect), the
                other classes over an object of ours (fine on both widths)
  width_if      every `#if` / `#elif` block by width (`defined(__i386__)`,
                `defined(__x86_64__)`, `_WIN64`, `_M_X64`, `_M_IX86`) in src/,
                one row per `#if`; `token` the enclosing function (or the file),
                `detail`: `asm_pair` when every branch is asm statements, an
                `#include` or an `#error` (an i686/x86_64 register-contract pair
                that docs/x64-asm-policy.md 8 allows, or the task switch
                header's two includes), else `logic` (a fork of C++ by width:
                the audit names and explains each)

The class below was added for the x87 round (unit X0-l, docs/x87-yield-round.md
3; docs/x87-arm64-probes.md 4 and 6.1). It is no width assumption - the
`sites` totals leave it out - but it is listed and gated as the classes above,
so that `long_double_live` / `long_double_live_files` count the C++ written in
x87's type as `asm_x87_live` / `asm_x87_live_files` count the x87 blocks, and
fall to 0 as the round rewrites them; --check refuses a new use.

  long_double   a use of `long double` (x87's 80-bit type on i686; binary128 in
                software on ARM64, so a file that holds one builds there with
                other bits and no error). A use is a token of the blanked
                source - a spelling in a comment or a string is none - and
                `detail` says which kind (long_double_aliases above):
                  spelled       `long double` (or `double long`) written out,
                                an alias's own declaration included
                  alias         a use of a name declared as the type
                                (`using LD = long double;`, a typedef, a
                                `#define`, an alias of an alias) in the file
                                or a header it includes; `token` the name
                  literal       a floating literal with the `L` suffix
                                (`64.0L`): a long double without the word

The TSV (write_tsv) holds `site` rows, then `file` rows (per file, standing
and class), then `#count` lines. `--check` keys every live site by (class,
detail, file, token, the line's text with whitespace collapsed) - not the
line number - and fails when a key's count rises above the committed file's
or a key is new (tools/reloc_bare.py's rule): a new width assumption in a
live file is refused until the census is regenerated on purpose, and the
reviewer sees the row in the diff. Stage B lowers the counts.
"""
import argparse, collections, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import data_census as dc  # noqa: E402

ROOT = dc.ROOT
DEFAULT_OUT = 'analysis/width_census.tsv'
EXE_HOST = 'src/hook/exe_host.cpp'

CLASSES = ('narrow', 'narrow_call', 'widen', 'long', 'asm', 'asm_alias', 'asm_symbol', 'naked',
           'fs_read', 'valloc_addr', 'sizeof_ptr', 'uintptr', 'fmt_place', 'import_slot', 'ptr_member',
           'low32', 'handle_array', 'ptr_overlay', 'width_if', 'long_double')
# classes that are no pointer-width assumption: listed and gated as the rest, left out of the
# `sites` totals (which count width assumptions only)
NOT_WIDTH = ('long_double',)
ASM_CLASSES = ('x87', 'stack', 'cw', 'fs', 'other')
NARROW_CLASSES = ('helper_def', 'func_ours', 'object_ours', 'pool', 'windows', 'image', 'image_local', 'crt', 'heap', 'unread')
WIDEN_CLASSES = ('code_place', 'img_place', 'word_read', 'param', 'other')
SLOT_CLASSES = ('windows_function', 'windows_object', 'windows_handle', 'ours_render', 'ours_decoder',
                'ours_crt', 'heap', 'code_table', 'image')
CALLCONV = ('__cdecl', '__stdcall', '__fastcall', '__thiscall', 'WINAPI', 'CALLBACK', 'STDMETHODCALLTYPE')

U32 = r'(?:std::uint32_t|uint32_t|U|unsigned|unsigned\s+int|unsigned\s+long|DWORD|ULONG)'
UPTR = r'(?:std::uintptr_t|uintptr_t|std::size_t|size_t|ULONG_PTR|DWORD_PTR)'
NARROW = re.compile(r'static_cast<\s*' + U32 + r'\s*>\s*\(\s*reinterpret_cast<\s*' + UPTR + r'\s*>\s*\(')
RC_INT = re.compile(r'reinterpret_cast<\s*(?:std::uint32_t|uint32_t|U|unsigned|unsigned\s+long|DWORD|std::int32_t|int)\s*>\s*\(')
# the target type may spell a function pointer inline, `void (__cdecl*)(int)`: a `(conv*)(params)`
# declarator and nothing else in parentheses (42 live widenings, all code-side, were unseen before W0-t)
CAST_T = r'((?:[^;{}()]|\(\s*(?:__\w+\s*|WINAPI\s*|CALLBACK\s*)?\*\s*\)\s*\([^;{}()]*\))*?)'
WIDEN = re.compile(r'reinterpret_cast<\s*' + CAST_T + r'\s*>\s*\(\s*static_cast<\s*' + UPTR + r'\s*>\s*\(')
WIDEN_IMG = re.compile(r'reinterpret_cast<\s*' + CAST_T + r'\s*>\s*\(\s*(?=(?:::)?bof3::(?:Img|Code|CodeToCall|CodePlace|CodePlaceToCall)\s*\()')
HELPER_DEF = re.compile(r'(?:^|[;}\n])[ \t]*(?:(?:static|inline|constexpr)\s+)*(?:std::u?int32_t|U|unsigned|unsigned\s+long)\s+'
                        r'(\w+)\s*\(\s*(?:const\s+)?(?:volatile\s+)?(?:const\s+)?(?:void|unsigned\s+char|char)\s*\*\s*(\w+)\s*\)\s*\{'
                        r'\s*return\s+(?:static_cast<std::int32_t>\()?static_cast<\s*' + U32 + r'\s*>\s*\(\s*reinterpret_cast<\s*' + UPTR)
# the same helper spelled with the checked narrowing (stage B's rewrite): a
# one-line `U Key(const void* p) { return Low32(p); }`, or a template over T*
HELPER_DEF_LOW32 = re.compile(r'(?:^|[;}\n])[ \t]*(?:template\s*<[^>]*>\s*)?(?:(?:static|inline|constexpr)\s+)*'
                              r'(?:std::u?int32_t|U|unsigned|unsigned\s+long)\s+'
                              r'(\w+)\s*\(\s*(?:const\s+)?(?:volatile\s+)?(?:const\s+)?[\w:]+\s*\*\s*(\w+)\s*\)\s*\{'
                              r'\s*return\s+(?:static_cast<std::int32_t>\()?Low32\s*\(\s*\2\s*\)')
# a helper's one-line body, and the head of a two-line one (the name is group 1)
HELPER_LINE = re.compile(r'\b(\w+)\s*\(\s*(?:const\s+)?(?:volatile\s+)?(?:const\s+)?[\w:]+\s*\*\s*\w+\s*\)\s*\{\s*return\s+')
HELPER_HEAD = re.compile(r'\b(\w+)\s*\([^;{}]*\*\s*\w+\s*\)\s*\{?\s*$')
ASM = re.compile(r'(?<![\w.])(?:__asm__|__asm|asm)\s*(?:(?:volatile|__volatile__|goto|inline)\s*)*\(')
NAKED = re.compile(r'__attribute__\s*\(\(\s*(?:[a-z_]+\s*,\s*)*naked\b[^)]*\)\)')
FUNC_NAME_AFTER = re.compile(r'[^;{}]*?\b(\w+)\s*\(')
FUNC_NAME_BEFORE = re.compile(r'\b(\w+)\s*\([^;{}()]*\)\s*(?:const\s*)?$')
VALLOC = re.compile(r'\bVirtualAlloc(?:Ex)?\s*\(')
SIZEOF_PTR = re.compile(r'\bsizeof\s*\(\s*(?:void\s*\*|[\w:]+\s*\*|(?:std::)?uintptr_t)\s*\)')
UINTPTR = re.compile(r'(?<![\w])(?:std::)?uintptr_t\b')
LONG = re.compile(r'(?<![\w:])(unsigned\s+long|long)\b(?!\s*(?:long|double)\b)')
FMT = re.compile(r'%(?:0?8[Xx]|p)')
FS = re.compile(r'%%?fs:|__readfsdword|__readfsqword')
ASM_LABEL_ALIAS = re.compile(r'\)\s*(?:__asm__|__asm|asm)\s*\(\s*"(_\w+)"\s*\)')
# an asm operand naming a C symbol by the i686 spelling: a leading underscore
# after a mnemonic, with or without the `*` / `(` of an indirect form
ASM_SYMBOL = re.compile(r'(?<![\w%$.])_[A-Za-z]\w*')
FP_TYPE = re.compile(r'\(\s*(?:__\w+\s*|WINAPI\s*|CALLBACK\s*)?\*\s*\w*\s*\)')
WORD_READ = re.compile(r'^(?:static_cast<\s*(?:std::uint32_t|U|unsigned)\s*>\s*\(\s*)*(?:[\w:]+::)?(?:Long|UL|L|D|Dword|U32|GetLong|Mem|At|Word|W)\s*\(')
PLACER = re.compile(r'^(?:::)?bof3::(Img|Code|CodeToCall|CodePlace|CodePlaceToCall)\s*\(')

WINDOWS_ARG = re.compile(r'BaseAddress|ExceptionAddress|\bteb\b|NtCurrentTeb|GetModuleHandle|GetProcAddress|\bmodule\b|\bdll\b'
                         r'|\bhwnd\b|\bHMODULE\b|\brgodf\b|\bpguid\b|&GetTickCount\b|StackBase|StackLimit|\bdevice\b|\bhandle\b')
CRT_ARG = re.compile(r'\bCrt_\w+|\bFILE\b|\bstream\b')
POOL_ARG = re.compile(r'draw_pool::|\bpacket\b|\bprim\b|\bpacket_next\b|Gfx_PacketNext|\bot\b|\bhead\b|\bitems\b|g_prims')
FUNC_ARG = re.compile(r'^(?:callee|entry|code|ret|f|fn|handler|target|__builtin_return_address\(\d\)|Bind_Ours\(.*\))$')

# Stage D's classes
# the helpers live in namespace bof3 (common/image_base.h, code_word.h): a call may be
# spelled `::bof3::LowBlock(` (crt_rest.cpp's Crt_malloc); any other qualifier, or a
# member call, is another function of the same name (WC1-c)
LOW32_CALL = re.compile(r'(?<![\w.>:])(?:(?:::)?bof3::)?(Low32|LowBlock|OwnCode|DInputWord|CallerTag)\s*\(')
HANDLE_ARRAY = re.compile(r'(?<![\w])((?:Msg)?WaitForMultipleObjects(?:Ex)?|ReadFileScatter|WriteFileGather|(?:\w+\.)msg_wait|msg_wait)\s*\(')
OVERLAY_CAST = re.compile(r'(?:reinterpret_cast|static_cast)\s*<\s*(?:const\s+)?(?:volatile\s+)?((?:\w+::)*\w+)\s*\*\s*>\s*\(')
STRUCT_DEF = re.compile(r'\b(?:struct|class)\s+(?:alignas\s*\([^)]*\)\s*)?(\w+)\s*(?::\s*[^{;]*)?\{')
PTR_MEMBER = re.compile(r'(?:^|[;{}\n])\s*(?:const\s+)?(?:volatile\s+)?(?:unsigned\s+|signed\s+)?[\w:<>]+\s*\*\s*(?:const\s+)?\w+'
                        r'(?:\s*\[[^\]]*\])*\s*(?:=[^;]*)?;')
WIDTH_IF = re.compile(r'^\s*#\s*(if|elif|ifdef|ifndef|else|endif)\b(.*)$')
WIDTH_COND = re.compile(r'__i386__|__x86_64__|_WIN64|_M_X64|_M_IX86|_M_AMD64|__LP64__|BOF3X_WIDTH')


def pointer_member_structs(files):
    """rel -> the names of the structs and classes defined in that file with a
    pointer-typed data member (a function pointer member counts; a method does
    not). A one-letter name is a template parameter, not a struct of ours."""
    names = collections.defaultdict(set)
    for f in files:
        code = f.code
        for m in STRUCT_DEF.finditer(code):
            depth, i, n = 0, m.end() - 1, len(code)
            start = i
            while i < n:
                c = code[i]
                if c == '{':
                    depth += 1
                elif c == '}':
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            body = code[start + 1:i]
            # the top level of the body only: a nested struct is its own match
            flat, d = [], 0
            for c in body:
                if c == '{':
                    d += 1
                elif c == '}':
                    d -= 1
                elif d == 0:
                    flat.append(c)
            body = ''.join(flat)
            if len(m.group(1)) > 1 and (PTR_MEMBER.search(body)
                                        or re.search(r'\(\s*(?:__\w+\s*|WINAPI\s*|CALLBACK\s*)?\*\s*\w+\s*\)\s*\(', body)):
                names[f.rel].add(m.group(1))
    return names


def width_if_blocks(f):
    """(line, detail) for every `#if` / `#elif` block by width in the file:
    asm_pair when each branch holds only asm statements, an #include or an
    #error, else logic."""
    lines = f.lines
    out = []
    i, n = 0, len(lines)
    while i < n:
        m = WIDTH_IF.match(lines[i])
        if not (m and m.group(1) in ('if', 'ifdef', 'ifndef') and WIDTH_COND.search(m.group(2))):
            i += 1
            continue
        first = i
        depth, branches, cur = 0, [], []
        j = i
        while j < n:
            mm = WIDTH_IF.match(lines[j])
            if mm:
                k = mm.group(1)
                if k in ('if', 'ifdef', 'ifndef'):
                    depth += 1
                    if depth > 1:
                        cur.append(lines[j])
                elif k == 'endif':
                    depth -= 1
                    if depth == 0:
                        branches.append(cur)
                        break
                    cur.append(lines[j])
                elif k in ('elif', 'else') and depth == 1:
                    branches.append(cur)
                    cur = []
                else:
                    cur.append(lines[j])
            elif depth >= 1 and j != first:
                cur.append(lines[j])
            j += 1
        asm_only = True
        for b in branches:
            text = ' '.join(x.strip() for x in b if x.strip())
            text = re.sub(r'//.*', '', text)
            stmts = [s.strip() for s in re.split(r';|\n', text) if s.strip()]
            for s in stmts:
                if re.match(r'^(?:__asm__|__asm|asm)\b', s) or re.match(r'^#\s*(?:include|error)\b', s) \
                        or re.match(r'^:\s*(?:"[^"]*"\s*\([^)]*\)\s*,?\s*)*$', s) or re.match(r'^"[^"]*"', s):
                    continue
                asm_only = False
        out.append((first + 1, 'asm_pair' if asm_only else 'logic'))
        i = j + 1
    return out


def standing_of(rel):
    return 'fuzz' if 'fuzz' in os.path.basename(rel).lower() else 'live'


# --------------------------------------------------------------------------
# The names the classifier needs
# --------------------------------------------------------------------------

FUNC_DEF = re.compile(r'(?:^|[;}\n])[ \t]*(?:(?:extern\s+"[^"]*"|static|inline|constexpr|template\s*<[^>]*>|\w+_EXPORT'
                      r'|__attribute__\s*\(\([^()]*(?:\([^()]*\))?[^()]*\)\))\s+)*'
                      r'(?:(?:const|unsigned|signed|volatile|struct)\s+)*[A-Za-z_][\w:<>]*(?:\s*[*&])*\s+'
                      r'(?:__\w+\s+|WINAPI\s+|CALLBACK\s+)?(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?(?:\{|;)')


def defined_functions(files):
    """Names defined or declared as functions anywhere in src/ (a return
    type, a name, a parameter list, then `{` or `;`), and the names of
    symbols.toml's functions."""
    names = set()
    for f in files:
        for m in FUNC_DEF.finditer(f.code):
            names.add(m.group(1))
    names -= {'if', 'while', 'for', 'switch', 'return', 'sizeof', 'static_assert', 'catch'}
    return names


def typed_names(toml):
    import tomllib
    with open(toml, 'rb') as fh:
        t = tomllib.load(fh)
    data = t.get('data', [])
    blocks = t.get('block', [])
    funcs = t.get('func', [])
    typed = {e['name'] for e in data + blocks if 'ctype' in e}
    return typed, {e['name'] for e in funcs}, data, blocks


# --------------------------------------------------------------------------
# A widening whose target is a template parameter (W3-t, before stage B's wave 3)
# --------------------------------------------------------------------------
#
# `template <typename T> T Fn(std::uint32_t address) { return reinterpret_cast<T>(
# static_cast<std::uintptr_t>(address)); }`: T is not visibly a function type, so
# the type mark alone would call the row `word`, yet every caller may spell
# `Fn<void (__cdecl*)(int)>(::bof3::Code(k.v))` - a code word (22 rows of waves 1
# and 2 were this; docs/wide-image-stage-b.md 3). The side comes from the callers:
# the explicit template arguments at every use of the helper's name in its file
# (and, for a header, in the live files that include it). One argument is
#   fn      a function-pointer type, spelled or an alias the census knows (fp_aliases,
#           and the named rule of the type mark: Handler, HookFn, Step, *Fn)
#   data    a pointer type that is no function pointer (it spells `*`)
#   (none)  anything else, a scalar (`Get<short>`): it never reaches the cast
#           (shisu.cpp's `if constexpr (std::is_pointer_v<T>)`), so it does not vote
# and the row is `fn` if every vote is fn, `data` if every one is data, `mixed`
# with both, `scalar` when it is called but never with a pointer (area_map.cpp's
# `Get<float>`: the cast's branch is never instantiated), `uncalled` with no
# call that spells its arguments. An uncalled helper named `Fn` or `Raw` (or
# ending in `Fn`) counts as fn by its name - the units of waves 1 and 2 chose
# CodeFn for three uncalled `Fn<T>` helpers so; any other uncalled, scalar or mixed row
# keeps its side by the type mark (word) and shows its mark in `type`
# (the based view's side `template_mixed` for a mixed one), for a person to read.

TEMPLATE_KW = re.compile(r'\btemplate\s*<')
TEMPLATE_PARAM = re.compile(r'^\s*(?:typename|class)\s*(?:\.\.\.\s*)?(\w+)')


def angle_args(code, lt):
    """The top-level comma-separated arguments of the template argument list
    whose '<' is at lt, and the position after its '>'; None if unbalanced."""
    depth, paren, args, start = 0, 0, [], lt + 1
    for i in range(lt, min(len(code), lt + 2000)):
        c = code[i]
        if c in '([{':
            paren += 1
        elif c in ')]}':
            paren -= 1
            if paren < 0:
                return None
        elif c == ';' and paren == 0:
            return None
        elif paren == 0 and c == '<':
            depth += 1
        elif paren == 0 and c == '>':
            depth -= 1
            if depth == 0:
                args.append(code[start:i])
                return [' '.join(a.split()) for a in args], i + 1
        elif paren == 0 and depth == 1 and c == ',':
            args.append(code[start:i])
            start = i + 1
    return None


def template_functions(f):
    """(body_lo, body_hi, name, [param names]) of every function template
    defined in the file."""
    out = []
    code = f.code
    for m in TEMPLATE_KW.finditer(code):
        r = angle_args(code, m.end() - 1)
        if not r:
            continue
        params, after = r
        names = [pm.group(1) if pm else None for pm in (TEMPLATE_PARAM.match(p) for p in params)]
        hm = re.match(r'\s*(?:(?:static|inline|constexpr|\[\[\w+\]\])\s+)*[^;{}()=]*?\b(\w+)\s*\(', code[after:after + 400])
        if not hm or hm.group(1) in ('if', 'while', 'for', 'switch', 'return', 'sizeof', 'decltype'):
            continue
        pa = dc.balanced_args(code, after + hm.end() - 1)
        if not pa:
            continue
        bm = re.match(r'\s*(?:const\s*)?(?:noexcept\s*)?(?:->\s*[^;{}]*)?\{', code[pa[1]:pa[1] + 200])
        if not bm:
            continue
        lo = pa[1] + bm.end() - 1
        out.append((lo, _close_brace(code, lo), hm.group(1), names))
    return out


def fn_type(t, aliases):
    t = t.strip()
    return FP_TYPE.search(t) is not None or t.rstrip('*').strip() in aliases \
        or re.match(r'^(?:[\w:]+::)?(?:Handler|HookFn|Step|\w*Fn)$', t) is not None


def template_vote(arg, aliases):
    """fn, data or None for one explicit template argument (the section above)."""
    a = re.sub(r'^(?:const|volatile|typename)\s+', '', arg.strip())
    if fn_type(a, aliases):
        return 'fn'
    if a.endswith('*') or re.search(r'\*\s*(?:const\s*)?$', a):
        return 'data'
    return None


def template_calls(g, name, k, aliases, own_ns=None):
    """The votes of the explicit template arguments at the uses of `name` in g:
    [(pos, vote)] for the k-th argument (vote fn, data or None). With own_ns
    (the namespaces the helper is defined in) a use qualified by another
    namespace is another function (menu_list.cpp's `As` beside `rv::As`;
    shop_mode.cpp's `shop_states::Fn<Handler>` is its own)."""
    out = []
    for m in re.finditer(r'(?<![\w.])((?:(?:::)?\w+::)*)' + re.escape(name) + r'\s*<', g.code):
        q = re.findall(r'(\w+)::', m.group(1))
        if q and own_ns is not None and q[-1] not in own_ns:
            continue
        r = angle_args(g.code, m.end() - 1)
        if not r or len(r[0]) <= k:
            continue
        out.append((m.start(), template_vote(r[0][k], aliases)))
    return out


def template_side(f, pos, targ, files, by_rel, aliases, memo):
    """The template mark of the widening at pos in f whose target is targ:
    (how, fn, k) with how fn / data / mixed / scalar / uncalled and k the parameter's
    index, or None when targ is not a
    template parameter of the function the cast is in. memo is the run's own
    cache (file -> its templates; file -> the files that include it)."""
    t = targ.strip()
    if not re.fullmatch(r'\w+', t):
        return None
    if ('tf', f.rel) not in memo:
        memo[('tf', f.rel)] = template_functions(f)
    enc = [x for x in memo[('tf', f.rel)] if x[0] < pos < x[1]]
    if not enc:
        return None
    lo, hi, name, params = max(enc, key=lambda x: x[0])   # the innermost
    if t not in params:
        return None
    k = params.index(t)
    pool = [f]
    if f.rel.endswith('.h'):
        if 'includers' not in memo:
            inc = collections.defaultdict(list)
            for g in files:
                if standing_of(g.rel) == 'live':
                    for h in dc.include_closure(g, by_rel):
                        if h.rel != g.rel:
                            inc[h.rel].append(g)
            memo['includers'] = inc
        pool += memo['includers'].get(f.rel, [])
    own_ns = None
    if not f.rel.endswith('.h'):
        own_ns = {m.group(1) for m in re.finditer(r'\bnamespace\s+(\w+)\s*\{', f.code[:lo])
                  if _close_brace(f.code, m.end() - 1) > lo}
    calls = [v for g in pool for p, v in template_calls(g, name, k, aliases, own_ns)
             if not (g is f and lo <= p < hi)]
    votes = {v for v in calls if v is not None}
    if votes == {'fn'}:
        return 'fn', True, k
    if votes == {'data'}:
        return 'data', False, k
    if votes:
        return 'mixed', False, k
    if calls:
        return 'scalar', False, k   # called, never with a pointer: the cast is not instantiated
    return 'uncalled', re.match(r'^(?:Fn|Raw|\w*Fn)$', name) is not None, k


def fp_aliases(files):
    out = set()
    for f in files:
        for m in re.finditer(r'\busing\s+(\w+)\s*=\s*([^;]*);', f.code):
            if FP_TYPE.search(m.group(2)):
                out.add(m.group(1))
        for m in re.finditer(r'\btypedef\b[^;]*\(\s*(?:__\w+\s*)?\*\s*(\w+)\s*\)\s*\(', f.code):
            out.add(m.group(1))
    return out


# The long_double class (unit X0-l of the x87 round, docs/x87-yield-round.md 3;
# docs/x87-arm64-probes.md 4 and 6.1). A use is a token of the blanked source
# (comments and strings are not code) that names the type: the spelling
# `long double` (or `double long`), a name declared as that type - `using X =
# long double;`, `typedef long double X;`, `#define X long double`, and a name
# declared as one of those - in the file or a header it includes, and a
# floating literal with the `L` suffix (`64.0L`, `9.2e18L`). An alias's own
# declaration is one `spelled` use; each later use of its name is an `alias`
# use, so a file that names the type only through a header's alias is listed.
LD_SPELL = re.compile(r'(?<![\w])(?:long\s+double|double\s+long)(?![\w])')
LD_LITERAL = re.compile(r'(?<![\w.])(?:\d[\d\']*\.[\d\']*(?:[eE][-+]?\d+)?|\.\d[\d\']*(?:[eE][-+]?\d+)?'
                        r'|\d[\d\']*[eE][-+]?\d+|0[xX][\da-fA-F\']*\.?[\da-fA-F\']*[pP][-+]?\d+)[lL](?![\w])')
LD_QUAL = r'(?:(?:const|volatile)\s+)*'


def long_double_aliases(files, by_rel):
    """rel -> {alias name: position of its declaring name} for the aliases a
    file declares, to a fixed point (an alias of an alias, and an alias a
    header declares, are aliases too); and rel -> the names in scope there."""
    own = collections.defaultdict(dict)
    scope = collections.defaultdict(set)
    changed = True
    while changed:
        changed = False
        for f in files:
            names = set(scope[f.rel])
            for h in dc.include_closure(f, by_rel):
                names |= set(own[h.rel])
            if names != scope[f.rel]:
                scope[f.rel], changed = names, True
            ty = r'(?:long\s+double|double\s+long' + ''.join('|' + re.escape(n) for n in sorted(names)) + r')(?![\w])'
            pats = (re.compile(r'\busing\s+(\w+)\s*=\s*' + LD_QUAL + ty + r'\s*;'),
                    re.compile(r'\btypedef\s+' + LD_QUAL + ty + r'\s+(\w+)\s*;'),
                    re.compile(r'#[ \t]*define[ \t]+(\w+)[ \t]+' + LD_QUAL + ty + r'[ \t]*$', re.M))
            for rx in pats:
                for m in rx.finditer(f.code):
                    if m.group(1) not in own[f.rel]:
                        own[f.rel][m.group(1)] = m.start(1)
                        scope[f.rel].add(m.group(1))
                        changed = True
    return own, scope


# --------------------------------------------------------------------------
# The doors (the wide-image round's stage B, unit W0-h: docs/wide-image-stage-b.md
# 3 wave 0, docs/based-image-design.md 3, docs/based-image-code-words.md 2.3)
# --------------------------------------------------------------------------
#
# The helpers a word crosses the 4 GB window through, defined in src/common/
# (image_base.h and the code-word header beside it). A use of one is a door,
# not a bare widening: on the 32-bit build each expands to today's cast (as it
# did on the narrow 64-bit build stage D retired), on the based build to the
# window's arithmetic or the code lookup.
#
#   Wide(T, w)      a word of the image or the heap -> a pointer T (side word)
#   CodeFn(T, w)    a code word -> a function pointer T (side code)
#   CodeTarget(w)   a code word -> void* (side code)
#   DInputOf(w)     a DirectInput handle word -> the object (side system)
#   OwnCode(f)      a function of ours -> its code word (a narrowing: a low32 row, func_ours)
#   DInputWord(p)   a DirectInput object -> its handle word (a narrowing: a low32 row, windows)
#   CallerTag(p)    a return address of ours -> the 32 bits a diagnostic prints or keys on
#                   (code_word.h: Low32 on 32-bit, the offset into our module in
#                   the based build; a low32 row, func_ours, so a code word's row as before)
#
# The slot doors of wave 4 (slot32.h; the per-file macros of d_input.cpp and
# music.cpp) are read in the based view, beside the Slot32 stores: the slot
# doors section there.
#
# A door's own body (its #define, with continuation lines, and any function in
# src/common/ whose name begins with a door's, such as a template `CodeFnOf`
# the 64-bit macro calls) is the one sanctioned cast: the based view spells its
# widen rows `door`, which neither the new-row ratchet nor rule 12b counts.

WIDEN_DOORS = {'Wide': 'word', 'CodeFn': 'code', 'CodeTarget': 'code', 'DInputOf': 'system'}
NARROW_DOORS = {'OwnCode': 'func_ours', 'DInputWord': 'windows', 'CallerTag': 'func_ours'}
DOORS = tuple(WIDEN_DOORS) + tuple(NARROW_DOORS)
DOOR_HOME = 'src/common/'
DOOR_FN = re.compile(r'(?<![\w.:])((?:' + '|'.join(DOORS + ('Widen',)) + r')\w*)\s*\([^;{}]*\)\s*(?:const\s*)?(?:noexcept\s*)?'
                     r'(?:->\s*[^;{}]*)?\{')
DOOR_DEFINE = re.compile(r'#[ \t]*define[ \t]+(' + '|'.join(DOORS) + r')\s*\(')
VALUE_IN_POINTER_MARK = re.compile(r'(?<![\w])BOF3_VALUE_IN_POINTER\s*\(')
IN_WINDOW_MARK = re.compile(r'(?<![\w])BOF3_IN_WINDOW\s*\(')
_door_cache = {}


def _close_brace(code, open_pos):
    depth = 0
    for i in range(open_pos, len(code)):
        if code[i] == '{':
            depth += 1
        elif code[i] == '}':
            depth -= 1
            if depth == 0:
                return i
    return len(code)


def door_spans(f):
    """[(lo, hi, door)] of a src/common/ file: each door's #define (through its
    continuation lines) and the body of each function named after a door."""
    if f.rel in _door_cache:
        return _door_cache[f.rel]
    out = []
    if f.rel.startswith(DOOR_HOME):
        code = f.code
        for m in DOOR_DEFINE.finditer(code):
            end = m.end()
            while True:
                nl = code.find('\n', end)
                if nl < 0:
                    nl = len(code)
                    break
                if code[code.rfind('\n', 0, nl) + 1:nl].rstrip(' \t\r').endswith('\\'):
                    end = nl + 1
                    continue
                break
            out.append((m.start(), nl, m.group(1)))
        for m in DOOR_FN.finditer(code):
            door = next((d for d in DOORS if m.group(1).startswith(d)), 'Wide')
            out.append((m.start(), _close_brace(code, m.end() - 1), door))
    _door_cache[f.rel] = out
    return out


def in_door(f, pos, door=None):
    """pos lies in a door's definition (that door's, when one is named)."""
    return any(lo <= pos <= hi and (door is None or d == door) for lo, hi, d in door_spans(f))


def marker_spans(f, rx=VALUE_IN_POINTER_MARK):
    """[(lo, hi)] of each use of a marker macro's argument list (not its #define)."""
    out = []
    for m in rx.finditer(f.code):
        line = f.lines[dc.line_of(f.starts, m.start()) - 1]
        if re.match(r'\s*#\s*define\b', line):
            continue
        r = dc.balanced_args(f.code, m.end() - 1)
        out.append((m.start(), r[1] if r else m.end()))
    return out


# --------------------------------------------------------------------------
# The classifiers
# --------------------------------------------------------------------------

def strip_parens(a):
    a = ' '.join(a.split())
    while a.startswith('(') and a.endswith(')') and dc.balanced_args(a, 0) and dc.balanced_args(a, 0)[1] == len(a):
        a = a[1:-1].strip()
    return a


def classify_native(arg, funcs, typed, toml_funcs, rel=''):
    """The sub-class of a narrowed native address, from its argument's text."""
    a = strip_parens(arg)
    # a pointer cast around the argument says nothing about what it is
    while True:
        m = re.match(r'^(?:reinterpret_cast|static_cast|const_cast)\s*<[^<>;]*(?:<[^<>;]*>[^<>;]*)*>\s*\((.*)\)$', a)
        if not m or dc.balanced_args(a, m.start(1) - 1) is None or dc.balanced_args(a, m.start(1) - 1)[1] != len(a):
            break
        a = strip_parens(m.group(1))
    if not a:
        return 'unread'
    if a == '&__ImageBase':
        return 'object_ours'
    if WINDOWS_ARG.search(a):
        return 'windows'
    if CRT_ARG.search(a):
        return 'crt'
    if re.search(r'\b(?:malloc|calloc|Crt_malloc|Crt_calloc)\s*\(|\bnew\b', a):
        return 'heap'
    if FUNC_ARG.match(a) or re.search(r'\.ours\b|^Stub(?:For|Of|At)\s*\(|^&\s*Stub\w*<', a):
        return 'func_ours'
    if re.search(r'\.data\(\)', a):
        return 'object_ours'
    if re.match(r'^AddressOf\s*\(', a):
        return 'image'
    if re.match(r'^&\s*\w+(?:\.\w+)+$', a):
        return 'object_ours'   # a member of a local or static of ours
    m = re.match(r'^&\s*(?:::)?((?:\w+::)*)(\w+)$', a)
    if m:
        name = m.group(2)
        if name in typed:
            return 'image'
        if name in funcs or name in toml_funcs:
            return 'func_ours'
        if re.match(r'g_|k[A-Z]', name) or m.group(1):
            return 'object_ours'
        return 'unread'
    m = re.match(r'^&\s*((?:\w+::)*)(\w+)\s*\[', a)
    if m:
        return 'object_ours' if re.match(r'g_|k[A-Z]', m.group(2)) else 'unread'
    if PLACER.match(a) or re.search(r'(?:^|[^\w:])(?:::)?bof3::Img\s*\(', a):
        return 'image'
    if POOL_ARG.search(a):
        return 'pool'
    m = re.match(r'^((?:\w+::)*)(\w+)\b', a)
    if m and m.group(2) in typed:
        return 'image'
    if re.match(r'^rv::As<records::', a) or re.match(r'^Enemy\(\)', a):
        return 'image'
    if m and re.match(r'^g_\w+', a):
        return 'object_ours'
    if re.match(r'^(?:Widescreen_SlideOperand|Labels_Slot|CountList|RouteTo|BH_CALL|g\.msg_system_ptr)\b', a):
        # a pointer our helper returns into the image's text or a table of ours
        return 'image'
    if rel.startswith('src/game/') and (
            re.match(r'^(?:this|[a-z]\w*)(?:(?:\.|->)\w+)*(?:\[[^\]]*\])?(?:\s*[-+]\s*[^&]+)?$', a)
            or re.match(r'^(?:[\w:]+::)?[A-Z]\w*\([^()]*(?:\([^()]*\)[^()]*)*\)(?:\s*\[[^\]]*\])?(?:\s*[-+]\s*.+)?$', a)
            or re.match(r'^rv::(?:Bytes|As)\b', a) or re.match(r'^(?:At|Mem|Ptr|PtrAt|Bytes|P)\s*\(', a)):
        # a game file's local pointer, or an offset of one, or a view of a
        # typed name: the record the function works on, which the game handed
        # it out of the image. Read by this rule, not by eye: an object of
        # ours in a game file is `g_`-named or `&`-taken (the classes above)
        return 'image_local'
    return 'unread'


def classify_word(arg):
    a = strip_parens(arg)
    m = PLACER.match(a)
    if m:
        return 'img_place' if m.group(1) == 'Img' else 'code_place'
    if WORD_READ.match(a):
        return 'word_read'
    if re.match(r'^[\w:]+(?:(?:\.|->)\w+)*(?:\[[^\]]*\])?$', a):
        return 'param'
    return 'other'


def asm_text(code, raw, a, b):
    """The template string of the asm block at code[a:b]: the string literals
    before the first `:` (the operands' strings are constraints), located in
    the blanked code (so a comment between two literals is skipped) and read
    from raw, concatenated, with \\n and \\t decoded."""
    seg = code[a:b]
    k = seg.find('(')
    tmpl = []
    j = k + 1
    while j < len(seg):
        m = re.match(r'\s*"', seg[j:])
        if not m:
            break
        s = j + m.end()
        e = seg.find('"', s)
        if e < 0:
            break
        tmpl.append(raw[a + s:a + e])
        j = e + 1
    text = ''.join(tmpl)
    return text.replace('\\n', '\n').replace('\\t', '\t').replace('\\"', '"')


def asm_statements(text):
    out = []
    for stmt in re.split(r'[\n;]', text):
        stmt = stmt.strip()
        if not stmt or stmt.startswith(('.', '#')):
            continue
        stmt = re.sub(r'^\d+:\s*', '', stmt)   # a local label
        if not stmt:
            continue
        out.append(stmt)
    return out


def classify_asm(text):
    stmts = asm_statements(text)
    mnems = []
    for s in stmts:
        m = re.match(r'([a-z][a-z0-9]*)', s)
        if m:
            mnems.append(m.group(1))
    lower = text.lower()
    if re.search(r'\b(push|pop|call|jmp|ret)[a-z]*\b', lower) or re.search(r'%[er]?[se]p\b', lower) \
            or any(re.match(r'^j[a-z]+$', m) for m in mnems):
        return 'stack', mnems
    if re.search(r'fs:', lower):
        return 'fs', mnems
    if any(m.startswith('f') and m not in ('fnstcw', 'fldcw', 'fnstsw') for m in mnems):
        return 'x87', mnems
    if mnems and all(m in ('fnstcw', 'fldcw', 'stmxcsr', 'ldmxcsr') for m in mnems):
        return 'cw', mnems
    return 'other', mnems


def format_args(code, pos):
    """The call that holds the string literal at pos, its arguments after the
    format string: (format_index, args) or None."""
    br, _ = reloc_enclosing(code, pos)
    if br is None:
        return None
    r = dc.balanced_args(code, br)
    if r is None:
        return None
    args, k = r[0], br + 1
    idx = None
    for i, a in enumerate(args):
        if k <= pos < k + len(a):
            idx = i
            break
        k += len(a) + 1
    if idx is None:
        return None
    return idx, [' '.join(a.split()) for a in args[idx + 1:]]


def reloc_enclosing(code, pos, limit=3000):
    depth = {')': 0, ']': 0, '}': 0}
    lo = max(0, pos - limit)
    k = pos - 1
    while k >= lo:
        c = code[k]
        if c in ')]}':
            depth[c] += 1
        elif c in '([{':
            close = {'(': ')', '[': ']', '{': '}'}[c]
            if depth[close]:
                depth[close] -= 1
            elif c == '(':
                return k, code[max(0, k - 100):k]
            else:
                return None, ''
        elif c == ';' and not any(depth.values()):
            return None, ''
        k -= 1
    return None, ''


# a format argument that narrows a native address itself (the narrowing is
# B2's helper's; the print then shows the low word), or that is a pointer
# (printed whole by %p: 16 digits on x86-64, a VA only if the design keeps it low)
NARROWED_FMT_ARG = re.compile(r'reinterpret_cast<\s*(?:std::)?uintptr_t|\buintptr_t\b|__builtin_return_address|'
                              r'\b(?:Key|AsU32|Va|Address|Addr|U32|PtrValue)\s*\(|&__ImageBase')
POINTER_FMT_ARG = re.compile(r'\((?:const\s+)?void\s*\*\)|<(?:const\s+)?void\s*\*>|\bself\b|\bthis\b|BaseAddress|ExceptionAddress|'
                             r'\bteb\b|StackBase|StackLimit|\bmodule\b|\bdll\b|\bvt\b|\bslot\b|\bbase\b|\bat\b|\bpool\b')


# --------------------------------------------------------------------------
# The scan
# --------------------------------------------------------------------------

NAMESPACE_OPEN = re.compile(r'\bnamespace\s+(\w+(?:::\w+)*)\s*\{')


def helper_ns(hf, name):
    """The named namespaces a definition of the narrowing helper `name` in file
    hf lies in (`sound` for music.cpp's `namespace sound { namespace {
    std::uint32_t Address(const volatile void* p) ... } }`): the qualifiers a
    call of it may be spelled with (scan's narrow_call). Read only when a
    qualified call is found."""
    key = (hf.rel, name)
    if key not in helper_ns.memo:
        out = set()
        opens = [(m.start(), m.end() - 1, m.group(1)) for m in NAMESPACE_OPEN.finditer(hf.code)]
        for d in re.finditer(r'[\w:>]\s+' + re.escape(name) + r'\s*\([^;{}()]*\*\s*\w+\s*\)\s*\{', hf.code):
            for s, o, ns in opens:
                if s < d.start() < _close_brace(hf.code, o):
                    out.update(ns.split('::'))
        helper_ns.memo[key] = out
    return helper_ns.memo[key]


helper_ns.memo = {}


def scan(toml='symbols.toml'):
    files = dc.load_sources()
    by_rel = {f.rel: f for f in files}
    funcs = defined_functions(files)
    typed, toml_funcs, data_entries, block_entries = typed_names(toml)
    aliases = fp_aliases(files)
    ld_own, ld_scope = long_double_aliases(files, by_rel)
    tmemo = {}   # template_side's per-run cache
    sites = []
    extra = collections.Counter()

    def add(f, pos, klass, detail, token, typ='-', raw_line=False):
        ln = dc.line_of(f.starts, pos)
        src = f.raw.split('\n')[ln - 1] if raw_line else f.lines[ln - 1]
        sites.append({'file': f.rel, 'line': ln, 'class': klass, 'detail': detail,
                      'standing': standing_of(f.rel), 'token': ' '.join(str(token).split())[:120],
                      'type': ' '.join(str(typ).split())[:80], 'expr': ' '.join(src.split())[:160], 'pos': pos})

    helpers = collections.defaultdict(set)   # rel -> {helper name}
    for f in files:
        for m in HELPER_DEF.finditer(f.code):
            helpers[f.rel].add(m.group(1))
        for m in HELPER_DEF_LOW32.finditer(f.code):
            helpers[f.rel].add(m.group(1))

    for f in files:
        code, raw = f.code, f.raw

        # narrow: the two-cast spelling
        for m in NARROW.finditer(code):
            r = dc.balanced_args(code, m.end() - 1)
            arg = r[0][0] if r else ''
            ln = dc.line_of(f.starts, m.start())
            line = f.lines[ln - 1]
            if re.match(r'\s*(?:(?:static|inline|constexpr)\s+)*(?:std::u?int32_t|U|unsigned|unsigned\s+long)\s+\w+\s*\('
                        r'\s*(?:const\s+)?(?:volatile\s+)?(?:const\s+)?(?:void|unsigned\s+char|char)\s*\*\s*\w+\s*\)\s*\{', line):
                detail = 'helper_def'
            elif re.match(r'\s*return\s+(?:static_cast<std::int32_t>\()?static_cast<', line) and ln >= 2 \
                    and re.match(r'\s*(?:(?:static|inline|constexpr)\s+)*(?:std::u?int32_t|U|unsigned|unsigned\s+long)\s+\w+\s*\('
                                 r'\s*(?:const\s+)?(?:volatile\s+)?(?:const\s+)?(?:void|unsigned\s+char)\s*\*\s*\w+\s*\)\s*\{?\s*$',
                                 f.lines[ln - 2]):
                detail = 'helper_def'
                helpers[f.rel].add(re.search(r'(\w+)\s*\(', f.lines[ln - 2]).group(1))
            else:
                detail = classify_native(arg, funcs, typed, toml_funcs, f.rel)
            add(f, m.start(), 'narrow', detail, arg)
        # narrow: reinterpret_cast<U>(pointer)
        for m in RC_INT.finditer(code):
            r = dc.balanced_args(code, m.end() - 1)
            arg = r[0][0] if r else ''
            a = strip_parens(arg)
            # an integer cast of an integer is a value cast, not a narrowing
            if re.match(r'^(?:0x[0-9A-Fa-f]+|\d+)', a) or re.match(r'^(?:[\w:]+::)?k[A-Z]\w*(?:\.v)?$', a) \
                    or re.match(r'^(?:[\w:]+::)?(?:Img|Code|VaOf|Long|UL|L|D)\s*\(', a):
                continue
            add(f, m.start(), 'narrow', 'rc_int:' + classify_native(arg, funcs, typed, toml_funcs, f.rel), arg)

        # widen
        for rx, how in ((WIDEN, 'word'), (WIDEN_IMG, 'img')):
            for m in rx.finditer(code):
                targ = ' '.join(m.group(1).split())
                r = dc.balanced_args(code, m.end() - 1)
                arg = r[0][0] if r else ''
                if how == 'img':
                    # reinterpret_cast<T>(::bof3::Img(va) + off): the placer is the word
                    arg = arg
                detail = classify_word(arg)
                fn = FP_TYPE.search(targ) is not None or targ.strip().rstrip('*').strip() in aliases \
                    or re.match(r'^(?:[\w:]+::)?(?:Handler|HookFn|Step|\w*Fn)$', targ.strip()) is not None
                tm = None if fn or in_door(f, m.start()) else template_side(f, m.start(), targ, files, by_rel, aliases, tmemo)
                if tm:
                    targ, fn = f'{targ} [tmpl:{tm[0]}]', tm[1]   # its callers decide (the template section above)
                add(f, m.start(), 'widen', detail, arg, targ + (' [fn]' if fn else ''))

        # long
        for m in LONG.finditer(code):
            add(f, m.start(), 'long', 'ul' if m.group(1).startswith('unsigned') else 'l', m.group(1))

        # long_double: the spelling, its aliases' uses, the L-suffixed literals (the section above
        # long_double_aliases)
        for m in LD_SPELL.finditer(code):
            add(f, m.start(), 'long_double', 'spelled', 'long double')
        if ld_scope[f.rel]:
            decl = set(ld_own[f.rel].values())
            arx = re.compile(r'(?<![\w.])(?<!->)(?:(?:::)?\w+::)*(' + '|'.join(map(re.escape, sorted(ld_scope[f.rel]))) + r')(?![\w])')
            for m in arx.finditer(code):
                if m.start(1) not in decl:
                    add(f, m.start(1), 'long_double', 'alias', m.group(1))
        for m in LD_LITERAL.finditer(code):
            add(f, m.start(), 'long_double', 'literal', m.group(0))

        # asm blocks, aliases, symbol operands
        for m in ASM.finditer(code):
            depth, k = 0, m.end() - 1
            while k < len(code):
                c = code[k]
                if c == '(':
                    depth += 1
                elif c == ')':
                    depth -= 1
                    if depth == 0:
                        break
                k += 1
            # What comes before the asm, less the preprocessor lines just above it: an arm's
            # `#if defined(__x86_64__)` ends in `)` as a declarator does (wave A1, A1-m).
            before = code[max(0, m.start() - 400):m.start()].rstrip()
            while re.search(r'(?:^|\n)[ \t]*#[^\n]*$', before):
                before = re.sub(r'(?:^|\n)[ \t]*#[^\n]*$', '', before).rstrip()
            text = asm_text(code, raw, m.start(), k + 1)
            if before.endswith(')') and re.match(r'^_\w+$', text.strip()):
                add(f, m.start(), 'asm_alias', 'underscore', text.strip(), raw_line=True)
                continue
            # A label on a declaration that spells the symbol as it is, with no i686
            # underscore (`std::uint32_t fe2_escape_esp asm("fe2_escape_esp") = 0;`): a
            # name after a declarator, then `=`, `;`, `,` or `{`. No instruction: before
            # the x87 round's wave X4 its first letters read as a mnemonic (`fe2...`, x87).
            after = code[k + 1:k + 40].lstrip()
            if re.match(r'^[A-Za-z_.$][\w.$]*$', text.strip()) and re.search(r'[\w)\]]$', before) \
                    and re.match(r'^(?:[=;,{]|__attribute__)', after) \
                    and not re.search(r'volatile|goto|inline', m.group(0)):
                add(f, m.start(), 'asm_alias', 'plain', text.strip(), raw_line=True)
                continue
            klass, mnems = classify_asm(text)
            stmts = asm_statements(text)
            add(f, m.start(), 'asm', klass, stmts[0] if stmts else '(empty)',
                ' '.join(sorted(set(mnems))) if mnems else '-', raw_line=True)
            for fm in FS.finditer(text):
                add(f, m.start(), 'fs_read', 'asm', text[max(0, fm.start() - 12):fm.end() + 8].strip(), raw_line=True)
            for s in stmts:
                body = re.sub(r'^[a-z][a-z0-9]*\s*', '', s)
                for sm in ASM_SYMBOL.finditer(body):
                    name = sm.group(0)
                    add(f, m.start(), 'asm_symbol', 'imagemove' if name == '_Bof3_ImageMove' else 'underscore',
                        name, s, raw_line=True)

        # naked
        for m in NAKED.finditer(code):
            after = code[m.end():m.end() + 300]
            nm = FUNC_NAME_AFTER.match(after)
            bm = FUNC_NAME_BEFORE.search(code[max(0, m.start() - 300):m.start()])
            name = (bm.group(1) if bm else None) or (nm.group(1) if nm else '?')
            add(f, m.start(), 'naked', '-', name)

        # VirtualAlloc with an address
        for m in VALLOC.finditer(code):
            r = dc.balanced_args(code, m.end() - 1)
            if r is None or not r[0]:
                continue
            first = r[0][0] if not m.group(0).startswith('VirtualAllocEx') else (r[0][1] if len(r[0]) > 1 else '')
            if re.match(r'^\s*(?:nullptr|NULL|0)\s*$', first) or re.match(r'^\s*[\w:]+\s*$', first) and first.strip() in (
                    'size', 'bytes', 'n', 'kBytes'):
                continue
            if re.match(r'^\s*$', first) or re.match(r'^\s*[\w:]+\s*$', first) and re.search(r'\b' + re.escape(first.strip())
                                                                                           + r'\s*=\s*VirtualAlloc', code):
                continue
            # a declaration (`void* VirtualAlloc(`) has no call arguments of this shape
            if re.match(r'^\s*(?:LPVOID|void\s*\*|DWORD|SIZE_T)\b', first):
                continue
            add(f, m.start(), 'valloc_addr', '-', first)

        # sizeof a pointer
        for m in SIZEOF_PTR.finditer(code):
            add(f, m.start(), 'sizeof_ptr', '-', m.group(0))

        # uintptr_t
        for m in UINTPTR.finditer(code):
            add(f, m.start(), 'uintptr', '-', m.group(0))

        # formats that print a place: read from raw (strings are blanked in code)
        for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', raw):
            if not FMT.search(m.group(1)):
                continue
            if m.start() < len(code) and code[m.start()] != '"':
                continue   # inside a comment
            convs = list(re.finditer(r'%(?:[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z|I64|I32|I)?[diouxXpsc%])', m.group(1)))
            fa = format_args(code, m.start())
            args = fa[1] if fa else []
            # a format with %% has no argument there
            ai = 0
            for c in convs:
                spec = c.group(0)
                if spec == '%%':
                    continue
                arg = args[ai] if ai < len(args) else '?'
                ai += 1
                if not FMT.fullmatch(spec):
                    continue
                if NARROWED_FMT_ARG.search(arg):
                    detail = 'narrowed'
                elif spec == '%p' or POINTER_FMT_ARG.search(arg):
                    detail = 'pointer'
                else:
                    detail = 'word'
                add(f, m.start(), 'fmt_place', detail, arg, spec, raw_line=True)

        # callconv and the placers: counts only
        for cc in CALLCONV:
            n = len(re.findall(r'\b' + cc + r'\b', code))
            if n:
                extra[f'callconv_{cc}'] += n
                extra[f'callconv_{cc}_{standing_of(f.rel)}'] += n
        for nm in ('Img', 'VaOf', 'Code'):
            n = len(re.findall(r'\b' + nm + r'\(', code))
            if n:
                extra[f'img_place_{nm}'] += n
                extra[f'img_place_{nm}_{standing_of(f.rel)}'] += n

    # Stage D's four classes (the docstring's second list).
    overlay_defs = pointer_member_structs(files)
    for f in files:
        code = f.code
        # the structs this file sees: its own and its headers'
        overlay_names = set(overlay_defs.get(f.rel, ()))
        for h in dc.include_closure(f, by_rel):
            overlay_names |= overlay_defs.get(h.rel, set())
        fn_starts = [(m.start(), m.group(1)) for m in FUNC_DEF.finditer(code)]
        # low32: every call of the checked narrowing helpers (not their definitions)
        for m in LOW32_CALL.finditer(code):
            ln = dc.line_of(f.starts, m.start())
            line = f.lines[ln - 1]
            if re.search(r'#\s*define\s+Low32\b|inline\s+std::uint32_t\s+Low32\b|inline\s+void\s*\*\s*LowBlock\b|using\s+::bof3::Low32', line):
                continue
            # a declaration of the helper itself (the 64-bit compile that is not
            # based declares Low32 and LowBlock and defines neither: WD2-b)
            if re.match(r'\s*(std::uint32_t\s+Low32|void\s*\*\s*LowBlock)\(', line):
                continue
            if m.group(1) in NARROW_DOORS and in_door(f, m.start(), m.group(1)):
                continue   # the door's own definition
            r = dc.balanced_args(code, m.end() - 1)
            arg = r[0][0] if r and r[0] else ''
            if m.group(1) in NARROW_DOORS:
                detail = NARROW_DOORS[m.group(1)]   # what the door narrows, by construction
            elif in_door(f, m.start()):
                detail = 'helper_def'   # inside a door's body (OwnCode is Low32 of its argument): its callers are rows
            elif m.group(1) == 'LowBlock':
                detail = 'heap'
            elif (hm := HELPER_LINE.search(line)) and hm.group(1) in helpers[f.rel]:
                detail = 'helper_def'   # its callers are narrow_call rows
            elif ln >= 2 and re.match(r'\s*return\s+Low32\s*\(', line) and (hm := HELPER_HEAD.search(f.lines[ln - 2])) \
                    and hm.group(1) in helpers[f.rel]:
                detail = 'helper_def'
            else:
                detail = classify_native(arg, funcs, typed, toml_funcs, f.rel)
            add(f, m.start(), 'low32', detail, arg, m.group(1))
        # handle_array: the array argument of an API that reads native handles
        for m in HANDLE_ARRAY.finditer(code):
            r = dc.balanced_args(code, m.end() - 1)
            args = r[0] if r else []
            arg = strip_parens(args[1]) if len(args) > 1 else ''
            if not arg or re.match(r'^(?:nullptr|0|NULL)$', arg):
                detail = 'none'
            elif re.match(r'^(?:&\s*)?(\w+)$', arg) and re.match(r'^(?:&\s*)?(\w+)$', arg).group(1) in typed \
                    or re.search(r'\bAt\s*\(|\bSlot32\b|(?:^|[^\w])(?:::)?bof3::Img\s*\(', arg):
                detail = 'slot'
            elif re.match(r'^(?:&\s*)?\w+(?:\[\d*\])?$', arg) or re.match(r'^&\s*\w+\[', arg):
                detail = 'native'
            else:
                detail = 'unread'
            if detail == 'slot':
                # inside an i686-only branch: Capcom's spelling kept by width (the audit names it)
                ln = dc.line_of(f.starts, m.start())
                for back in range(ln - 2, max(-1, ln - 12), -1):
                    pm = WIDTH_IF.match(f.lines[back])
                    if pm:
                        if pm.group(1) == 'if' and '__i386__' in pm.group(2):
                            detail = 'slot_i686'
                        break
            add(f, m.start(), 'handle_array', detail, arg, m.group(1))
        # ptr_overlay: a pointer-member struct of ours cast over bytes
        if overlay_names:
            for m in OVERLAY_CAST.finditer(code):
                name = m.group(1).split('::')[-1]
                if name not in overlay_names:
                    continue
                r = dc.balanced_args(code, m.end() - 1)
                arg = r[0][0] if r and r[0] else ''
                add(f, m.start(), 'ptr_overlay', classify_native(arg, funcs, typed, toml_funcs, f.rel), arg, name)
        # width_if: every #if by width, one row per block
        for ln, detail in width_if_blocks(f):
            pos = f.starts[ln - 1]
            fn = '-'   # the nearest function defined above the block
            for p, name in fn_starts:
                if p < pos:
                    fn = name
                else:
                    break
            add(f, pos, 'width_if', detail, fn, f.lines[ln - 1].strip())

    # narrow_call: every call of a narrowing helper, in its file and in the
    # files that include it when it is a header. A call spelled with a
    # qualifier (`sound::Address(p)`, `d3d_rest::Addr(p)`: a helper defined in
    # a named namespace, called from outside it) is the helper's when the
    # qualifier's last name is a namespace its definition lies in (helper_ns);
    # any other qualified call of the same name (`other::Addr(...)`), and a
    # member call (`x.Addr(`, `p->Addr(`), names another function - what the
    # lookbehind alone excluded before WC1-c, the qualified helper calls with it
    for rel, names in sorted(helpers.items()):
        hf = by_rel[rel]
        pool = [hf] + ([g for g in files if hf in dc.include_closure(g, by_rel)] if rel.endswith('.h') else [])
        for g in pool:
            for name in sorted(names):
                for m in re.finditer(r'(?<![\w.>:])((?:::)?(?:\w+::)*)' + re.escape(name) + r'\s*\(', g.code):
                    if m.group(1) and m.group(1).rstrip(':').split('::')[-1] not in helper_ns(hf, name):
                        continue   # another namespace's function of the same name
                    ln = dc.line_of(g.starts, m.start())
                    if re.match(r'\s*(?:template\s*<[^>]*>\s*)?(?:(?:static|inline|constexpr)\s+)*(?:std::u?int32_t|U|unsigned|unsigned\s+long)\s+'
                                + re.escape(name) + r'\s*\(', g.lines[ln - 1]):
                        continue   # the definition
                    r = dc.balanced_args(g.code, m.end() - 1)
                    arg = r[0][0] if r and r[0] else ''
                    add(g, m.start(), 'narrow_call', classify_native(arg, funcs, typed, toml_funcs, g.rel), arg, name)

    # the generated ctypes that spell long
    toml_lines = open(os.path.join(ROOT, toml), encoding='utf-8').read().split('\n')
    for ln, line in enumerate(toml_lines, 1):
        m = re.match(r'ctype\s*=\s*"([^"]*)"', line)
        if m and re.search(r'\blong\b', m.group(1)):
            sites.append({'file': toml, 'line': ln, 'class': 'long', 'detail': 'ctype:' + m.group(1),
                          'standing': 'live', 'token': m.group(1), 'type': '-', 'expr': ' '.join(line.split())[:160]})

    # the slots
    sites.extend(slot_rows(data_entries, block_entries))
    sites.sort(key=lambda r: (r['file'], r['line'], r['class'], r['detail'], r['token']))
    # kept for the based view (based_scan), which reads the same sources
    scan.state = {'files': files, 'by_rel': by_rel, 'typed': typed, 'aliases': aliases, 'funcs': funcs,
                  'toml_funcs': toml_funcs, 'data_entries': data_entries, 'block_entries': block_entries}
    return sites, extra


SLOT_RULES = [
    # (regex on the name, regex on the evidence, detail)
    (r'^(Imp_|PsxRest_Import|Sound_Import|Shell_Import)', None, 'windows_function'),
    (r'^(Snd_Device|Snd_Primary|Music_Buffer|Music_Notify|SndStream_Buffer)$', None, 'windows_object'),
    (r'^DInput_', None, 'windows_object'),
    (r'^Fmv_DDraw$', None, 'windows_object'),
    (r'^(Music_Events|Game_Hwnd|Game_HInstance)$', None, 'windows_handle'),
    (r'^(Dd_|DDraw_|D3d_)', None, 'ours_render'),
    (r'^Music_Decoder$', None, 'ours_decoder'),
    (r'^File_Slots$', None, 'ours_crt'),
    (r'^(Music_Data|Music_File|Font_GlyphData)$', None, 'heap'),
    (None, r'\bCrt_malloc\b', 'heap'),
    (r'(_Kinds|_Phases|_Steps|_Handlers|_States|_CounterOps|_Conditions|_Types)$', None, 'code_table'),
]


def slot_rows(data_entries, block_entries):
    rows = []
    text = open(os.path.join(ROOT, EXE_HOST), encoding='utf-8').read()
    starts = dc.line_starts(text)
    kslots = {}
    for m in re.finditer(r'\{\s*(0x[0-9A-Fa-f]+)\s*,\s*"([^"]+)"\s*,\s*(?:"([^"]+)"|nullptr)\s*,\s*(\d+)\s*\}', text):
        va = int(m.group(1), 16)
        name = m.group(3) or f'#{m.group(4)}'
        kslots[va] = name
        rows.append({'file': EXE_HOST, 'line': dc.line_of(starts, m.start()), 'class': 'import_slot',
                     'detail': 'windows_function', 'standing': 'live', 'token': f'{m.group(2)}!{name}',
                     'type': 'FARPROC', 'expr': f'{m.group(1)} kSlots'})
    toml_text = open(os.path.join(ROOT, 'symbols.toml'), encoding='utf-8').read().split('\n')
    line_of_name = {}
    for ln, line in enumerate(toml_text, 1):
        m = re.match(r'name\s*=\s*"([^"]+)"', line)
        if m and m.group(1) not in line_of_name:
            line_of_name[m.group(1)] = ln
    for e in data_entries + block_entries:
        ct = e.get('ctype', '')
        if '*' not in ct:
            continue
        name, ev = e['name'], e.get('evidence', '') or ''
        detail = None
        for nrx, erx, d in SLOT_RULES:
            if nrx and re.search(nrx, name) or erx and re.search(erx, ev):
                detail = d
                break
        if detail is None:
            if e['pc'] in kslots:
                detail = 'windows_function'
            elif re.search(r'IDirect(Sound|Input)', ev):
                detail = 'windows_object'
            elif re.search(r'IDirect(Draw|3D)', ev):
                detail = 'ours_render'
            elif ct.startswith('void') and e.get('count', 1) != 1 and re.search(r'\bcode\b|\bcall\b|\bjmp\b', ev):
                detail = 'code_table'
            else:
                detail = 'image'
        rows.append({'file': 'symbols.toml', 'line': line_of_name.get(name, 0), 'class': 'ptr_member', 'detail': detail,
                     'standing': 'live', 'token': name, 'type': ct + (f' [{e["count"]}]' if e.get('count', 1) != 1 else ''),
                     'expr': f'{e["pc"]:#x}'})
    return rows


# --------------------------------------------------------------------------
# The based view (group WA1 of docs/wide-image-round.md; docs/based-image-census.md)
# --------------------------------------------------------------------------
#
# Under road (B) a word becomes an address by `base + word` and an address a
# word by `address - base`, checked against a 4 GB window. So each live
# crossing is classed by what lies on the other side (`side`):
#
#   image       a place in the image (Img, a typed name, a record handed out of it,
#               the draw pool): inside the window by construction
#   heap        a block of the game's heap (Crt_malloc, the arena): inside the window
#               once the arena is placed there (WA2)
#   ours        an object of ours (a static, a buffer, a C++ allocation): outside the
#               window unless moved; each row has a verdict (analysis/based_verdicts.tsv)
#   code        a function of ours, or a code place: a code word (group WA3's lookup;
#               the list is analysis/based_code_words.tsv)
#   system      an object, handle or region of the system's: never in the window
#   word        a widening of a word whose other side is whatever the word names: right
#               under (B) when every narrowing that made such a word is right
#   value_in_pointer a widening of an integer that is no address (a window id, an ordinal):
#               it must NOT become base + word
#   native      an integer that holds a native address and is cast back (a round trip
#               within one width): not a crossing of the window
#   unread      read by hand: the verdict file says what it is
#
# `spelling` says how a widening is written: the two the census has always seen
# (cast_uptr: reinterpret_cast<T>(static_cast<std::uintptr_t>(w)); cast_place:
# reinterpret_cast<T>(::bof3::Img/Code...(...))), and the ones it did not:
#
#   uptr_var    reinterpret_cast<T*>(x) where x is a std::uintptr_t parameter or local
#               (the zero-extension happened earlier, at an assignment or a call)
#   intptr      reinterpret_cast<T*>(static_cast<std::intptr_t>(x))
#   int_literal reinterpret_cast<T*>(0x10), reinterpret_cast<void*>(1)
#   bit_cast    std::bit_cast<T*>(x)                      (none today)
#   cstyle      (T*)(uintptr_t)x, (T*)Img(...)            (none today)
#   use         a call of a one-line widening helper or macro (`Mem(w)`, `Widen<T>(w)`,
#               `MH_AT(type, va)`): the helper's own body is a cast_uptr row; the uses
#               are where the word becomes an address
#
# and a narrowing: the census's narrow / narrow_call / low32 rows, plus
#
#   slot_store  a store into a generated Slot32<T> row (`Snd_Device = p`): narrowed by
#               Slot32::operator= (slot32.h), one Low32 row for all of them. Its side is
#               the slot's (SIDE_OF_SLOT, from the ptr_member detail), except for a data
#               slot (side image): there the value's spelling decides where it can
#               (slot_value_side, unit WC1-c) - a string literal, a static of ours
#               (`g_x`, `kX`, with an offset, an element or a member), `&x`, `x.data()`
#               are `ours` (or `room`, `image`) and asked for a verdict; a call, a typed
#               name, a local or a parameter leave the slot's side, `type` `-`; the
#               value's reading is in `type` (`value:literal`, `value:name`...)
#   two_step    static_cast<std::uint32_t>(x) where x is a std::uintptr_t local that
#               holds a native address (`d->frame = static_cast<std::uint32_t>(frame)`)
#
# The slot doors (stage B wave 4, unit W5-t): a slot's word stored or read
# through a door, not through Slot32's own operator= and conversion. Each is a
# row again, by its spelling, and none takes a verdict - the door is the
# decision, made once where it is defined:
#
#   Slot.SetValue(p)    slot_store, side value_in_pointer: a value kept in the word
#                       (Game_Hwnd, Game_HInstance: slot32.h; design 5.4, 9.3), the
#                       32 bits themselves in the based build, a Fatal above 4 GB
#   Slot.Value()        widen_use `Value`, side value_in_pointer: the word read back
#                       as that value, never window + word
#   Slot.v = w          slot_store, side word: the word itself copied back (a
#                       self-test restoring what it saved); any narrowing that made
#                       w is a row of its own
#   a per-file macro over a slot (SLOT_DOOR_MACROS): DInputSet(slot, p) /
#                       MUSIC_EVENT_SET(slot, e) a slot_store, side handle (index + 1
#                       into a table of ours in the based build); DInputAs(T, slot) /
#                       MUSIC_EVENT(slot) a widen_use, side system (the table's
#                       object); MUSIC_EVENT_CLOSED(slot) a widen_use, side handle
#                       (the entry released, no address made). `type` is the macro.
#
# A macro of a live file whose body reaches a slot through `(param).v`,
# `(param).Value()` or `(param).SetValue(` and that SLOT_DOOR_MACROS does not
# name is a blind spot: --check-based fails on it until it is taught here.
#
# The 1,337 std::uintptr_t spellings (class `uintptr`) get a `side` too: word (it
# carries a word into an address), address (it holds a native address), integer
# (a size, an offset, a count), param (a parameter: what it holds is its callers'),
# unread.

BASED_OUT = 'analysis/based_census.tsv'
VERDICTS = 'analysis/based_verdicts.tsv'
CODE_WORDS = 'analysis/based_code_words.tsv'
BASED_HDR = ['rec', 'file', 'line', 'class', 'spelling', 'side', 'verdict', 'token', 'type', 'expr']
VERDICT_HDR = ['file', 'line', 'class', 'detail', 'token', 'expr', 'object', 'verdict', 'why']
VERDICT_KINDS = ('move', 'handle', 'never', 'open', 'image', 'heap', 'code', 'system', 'door')
SIDE_OF_DETAIL = {'image': 'image', 'image_local': 'image', 'pool': 'image', 'heap': 'heap', 'object_ours': 'ours',
                  'crt': 'ours', 'func_ours': 'code', 'windows': 'system', 'unread': 'unread'}
SIDE_OF_SLOT = {'image': 'image', 'heap': 'heap', 'code_table': 'code', 'windows_function': 'code',
                'ours_render': 'ours', 'ours_decoder': 'ours', 'ours_crt': 'ours',
                'windows_object': 'ours', 'windows_handle': 'system'}
# The widenings whose word is no address (read by hand, docs/based-image-census.md 3):
# (file, token) -> why. A blind `base + word` here is a defect.
VALUE_IN_POINTER = {
    ('src/game/platform/game_window_other.cpp', 'id'): 'an SDL window id stored as Game_Hwnd (a handle, not a place)',
    ('src/hook/exe_host.cpp', 's.ordinal'): 'a GetProcAddress ordinal (MAKEINTRESOURCE): Windows reads it as a number',
}
# The uptr_var widenings that carry a word (read by hand): (file, function) -> why.
# Every other uptr_var row is a round trip of a native address (`native`).
UPTR_WORD = {
    ('src/hook/task_census.cpp', 'Native'): 'called with ::bof3::Img(...) and words read from the task records',
}
# The per-file macros over a slot (the slot doors above): name -> (kind, the slot's
# argument index, side). store: the other argument is the value stored.
SLOT_DOOR_MACROS = {
    'DInputSet': ('store', 0, 'handle'),          # d_input.cpp: DInputWord(p) in the based build
    'DInputAs': ('read', 1, 'system'),            # d_input.cpp: DInputOf(T, (slot).v)
    'MUSIC_EVENT_SET': ('store', 0, 'handle'),    # music.cpp: (slot).SetValue(MusicEventWord(e))
    'MUSIC_EVENT': ('read', 0, 'system'),         # music.cpp: MusicEventOf((slot).Value())
    'MUSIC_EVENT_CLOSED': ('release', 0, 'handle'),  # music.cpp: MusicEventClosed((slot).Value())
}
# the sides a slot_store takes no verdict for: the image, null, a code word, and the doors' own
SLOT_STORE_SETTLED = ('image', 'null', 'code', 'value_in_pointer', 'handle', 'word', 'room')
MACRO_DEF = re.compile(r'^[ \t]*#[ \t]*define[ \t]+(\w+)\(([^)]*)\)(.*(?:\\\n.*)*)', re.M)
ALT_RC = re.compile(r'reinterpret_cast<\s*([^;{}()]*?\*\s*(?:const\s*)?)>\s*\(')
UPTR_DECL = r'(?:const\s+)?(?:std::)?(?:uintptr_t|ULONG_PTR|DWORD_PTR)'
TWO_STEP = re.compile(r'static_cast<\s*' + U32 + r'\s*>\s*\(\s*(\w+)\s*(?:[-+][^()]*)?\)')
BIT_CAST_PTR = re.compile(r'\bbit_cast\s*<\s*[^<>;]*\*\s*>\s*\(')
CSTYLE_WIDEN = re.compile(r'\(\s*(?:const\s+)?[\w:]+\s*\*+\s*\)\s*\(?\s*(?:\(\s*(?:std::)?u?intptr_t\s*\)|(?:::)?(?:bof3::)?(?:Img|Code|CodePlace)\s*\()')
INTPTR_WIDEN = re.compile(r'reinterpret_cast<\s*[^;{}()]*\*\s*(?:const\s*)?>\s*\(\s*static_cast<\s*(?:std::)?intptr_t\s*>\s*\(')


def _func_spans(f):
    """(start, body_open, name) of every function definition in the file."""
    return [(m.start(), m.end() - 1, m.group(1)) for m in FUNC_DEF.finditer(f.code) if f.code[m.end() - 1] == '{']


def _enclosing(spans, pos):
    best = None
    for s, b, n in spans:
        if b < pos:
            best = (s, b, n)
        else:
            break
    return best


def _decl_type(code, name, lo, pos):
    """The declared type of `name` between lo and pos (the last declaration), or None."""
    before = code[lo:pos]
    ds = list(re.finditer(r'(?:^|[(,;{\s])((?:const\s+)?(?:volatile\s+)?[\w:]+(?:\s*<[^<>;]*>)?(?:\s*[*&]+\s*|\s+))(?:const\s+)?'
                          + re.escape(name) + r'\s*(=|;|,|\)|\{|\[)', before))
    if not ds:
        return None
    t = ds[-1].group(1).strip()
    if ds[-1].group(2) == '[':
        return t + '[]'
    return t


def widen_helpers(files, by_rel, aliases):
    """(file, name) -> kind for every one-line widening helper and macro:
    a function whose body is one `return reinterpret_cast<T>(static_cast<
    std::uintptr_t>(...))` (or a place cast), or a `#define NAME(...)` whose
    body is one. kind is `code` when T is a function type, else `data`; for a
    template helper whose T is its k-th parameter, ('tmpl', k, kind) - each
    use's own template argument decides that use (template_side's votes), the
    helper's kind by its callers any use whose argument does not vote."""
    out = {}
    tmemo = {}
    body_rx = re.compile(r'^\s*return\s+(?:reinterpret_cast<([^;{}()]*?)>\s*\(\s*(?:static_cast<\s*' + UPTR
                         + r'\s*>|(?:::)?bof3::(?:Img|Code|CodeToCall|CodePlace|CodePlaceToCall)\s*\())[^;]*;\s*$')
    for f in files:
        if standing_of(f.rel) != 'live':
            continue
        for s, b, name in _func_spans(f):
            r = dc.balanced_args(f.code, b) if False else None
            depth, i = 0, b
            while i < len(f.code):
                c = f.code[i]
                if c == '{':
                    depth += 1
                elif c == '}':
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            m = body_rx.match(f.code[b + 1:i])
            if m and name not in DOORS and not in_door(f, b):
                t = m.group(1) or ''
                kind = 'code' if FP_TYPE.search(t) or re.search(r'Fn\b|\bF\b', t) else 'data'
                tm = None if kind == 'code' else template_side(f, b + 1, t, files, by_rel, aliases, tmemo)
                out.setdefault((f.rel, name), ('tmpl', tm[2], 'code' if tm[1] else 'data') if tm else kind)
        for m in re.finditer(r'#\s*define\s+(\w+)\s*\(\s*(\w+)\s*(?:,\s*(\w+)\s*)?\)\s*([^\n]*)', f.code):
            body = m.group(4)
            if re.search(r'reinterpret_cast<[^;]*>\s*\(\s*static_cast<\s*' + UPTR + r'\s*>', body) or \
                    re.search(r'reinterpret_cast<[^;]*>\s*\(\s*(?:::)?bof3::(?:Img|Code|CodeToCall|CodePlace|CodePlaceToCall)\s*\(', body):
                if m.group(1) == 'Low32' or m.group(1) in DOORS:
                    continue   # Low32 is the narrowing; a door's uses are counted as doors
                kind = 'code' if re.search(r'Code', body) else 'data'
                out.setdefault((f.rel, m.group(1)), kind)
    return out


def uintptr_reading(code, pos):
    """The side of one std::uintptr_t spelling at pos: word, address, integer,
    param, unread (the rules in the section comment above)."""
    pre = code[max(0, pos - 300):pos]
    post = code[pos:pos + 200]
    if re.search(r'sizeof\s*\(\s*(?:std::)?$', pre) or re.search(r'sizeof\s*\(\s*$', pre):
        return 'integer'
    if re.search(r'reinterpret_cast<\s*(?:const\s+)?(?:volatile\s+)?(?:std::)?$', pre):
        if re.match(r'(?:std::)?uintptr_t\s*\*', post) or re.match(r'uintptr_t\s*\*', post):
            return 'address'   # a native word in memory: a stack scan, a vtable
        return 'address'
    if re.search(r'static_cast<\s*(?:std::)?$', pre):
        # static_cast<std::uintptr_t>(x): inside a reinterpret_cast to a pointer it widens a word
        if re.search(r'reinterpret_cast<[^;{}()]*>\s*\(\s*static_cast<\s*(?:std::)?$', pre):
            return 'word'
        return 'integer'
    if re.search(r'(?:^|[^\w])(?:std::)?$', pre) and re.match(r'(?:std::)?uintptr_t\s*[{(]', post):
        return 'integer'
    if re.search(r'\(\s*(?:__\w+\s*)?\*\s*\w*\s*\)\s*\([^;{}]*$', pre):
        return 'param'   # a parameter of a function-pointer type: what it holds is the callers'
    m = re.match(r'(?:std::)?uintptr_t\s*(?:const\s+)?([*&]?)\s*(\w+)\s*(=|;|,|\)|\{|\[)', post)
    if m and re.fullmatch(r'off|offset|size|bytes|count|n|page', m.group(2)):
        return 'integer'
    if m:
        if m.group(1) == '*':
            return 'address'
        # a declaration: the initializer decides; a parameter is its callers'
        if m.group(3) in (',', ')') and re.search(r'[(,]\s*(?:const\s+)?(?:std::)?$', pre):
            return 'param'
        init = post[m.end():m.end() + 160] if m.group(3) in ('=', '{') else ''
        if re.match(r'\s*reinterpret_cast<|\s*bof3::Ctx|\s*(?:bof3::)?Ctx(?:Sp|Ip)\b|\s*\w+\s*\.\s*(?:base|lo|hi)\b|\s*&', init):
            return 'address'
        if re.match(r'\s*(?:::)?(?:bof3::)?(?:Img|Code|Long|UL|D|Dword)\s*\(|\s*static_cast<\s*(?:std::)?uint32_t', init):
            return 'word'
        if re.match(r'\s*(?:0x[0-9A-Fa-f]+|\d+)', init) or re.match(r'\s*~', init):
            return 'integer'
        if m.group(3) == ';' or m.group(3) == ',':
            return 'address' if re.search(r'\b(?:lo|hi|base|top|end|at|sp|ip|addr|address|p)\b', m.group(2)) else 'unread'
        return 'unread'
    if re.match(r'(?:std::)?uintptr_t\s*>', post):
        return 'integer'   # a template argument (std::numeric_limits<std::uintptr_t>, a vector's type)
    return 'unread'


def _top_ternary(a):
    """(then, else) of a top-level `c ? x : y`, or None."""
    depth, q = 0, -1
    for i, c in enumerate(a):
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
        elif depth == 0 and c == '?' and q < 0:
            q = i
        elif depth == 0 and c == ':' and q >= 0 and a[i - 1:i + 1] != '::' and a[i:i + 2] != '::':
            return a[q + 1:i].strip(), a[i + 1:].strip()
    return None


def slot_value_side(rhs, typed, in_window):
    """The side of the value a data slot is assigned, read from its spelling
    (WC1-c): (side, how), or None when the spelling does not say and the slot's
    declared side stands. A string literal, a static of ours (`g_x`, `kX`, with
    an offset, an element or a member), `&x` and `x.data()` say; a call, a
    typed name and a local or parameter (`Slot = p`) do not: a local, a
    parameter or a call that hands back an object of ours is the rule's blind
    spot (docs/based-image-census.md 11.5, WC0-v's find)."""
    a = strip_parens(rhs)
    while True:
        m = re.match(r'^(?:reinterpret_cast|static_cast|const_cast)\s*<[^<>;]*(?:<[^<>;]*>[^<>;]*)*>\s*\((.*)\)$', a)
        if not m or dc.balanced_args(a, m.start(1) - 1) is None or dc.balanced_args(a, m.start(1) - 1)[1] != len(a):
            break
        a = strip_parens(m.group(1))
    t = _top_ternary(a)
    if t:
        sides = [slot_value_side(x, typed, in_window) for x in t]
        rank = {'unread': 3, 'ours': 2, 'room': 1, 'image': 0}
        got = [s for s in sides if s]
        if not got:
            return None
        return max(got, key=lambda s: rank[s[0]])
    if re.match(r'^(?:u8|L|u|U)?"', a):
        return 'ours', 'literal'   # a string literal of ours: our .rdata, outside the window
    m = re.match(r'^&\s*((?:::)?(?:\w+::)*)(\w+)', a)
    if m:
        name = m.group(2)
        if name in typed:
            return 'image', 'address'
        if name in in_window:
            return 'room', 'address'
        if re.match(r'g_|k[A-Z]', name) or m.group(1):
            return 'ours', 'address'
        return 'unread', 'address'   # the address of a local, a parameter's member: read by hand
    m = re.match(r'^((?:::)?(?:\w+::)*)(\w+)(?:(?:\.|->)\w+|\[[^\]]*\])*\s*\.\s*data\s*\(\s*\)', a)
    if m:
        return ('image' if m.group(2) in typed else 'ours'), 'data'
    m = re.match(r'^(?:(?:::)?(?:\w+::)*)(g_\w+|k[A-Z]\w*)\b(?!\s*[(<])', a)
    if m and m.group(1) not in typed:
        return ('room' if m.group(1) in in_window else 'ours'), 'name'
    return None


def based_scan(sites):
    """The based view's rows: every live crossing of the window (the census's
    widen / narrow / narrow_call / low32 rows with a side, and the spellings
    the census did not see), and every std::uintptr_t spelling read."""
    st = scan.state
    files, by_rel, aliases, typed = st['files'], st['by_rel'], st['aliases'], st['typed']
    live_files = [f for f in files if standing_of(f.rel) == 'live']
    rows = []

    marks = {}

    def add(f, pos_or_line, klass, spelling, side, token, typ='-', line=None, pos=None):
        ln = line if line is not None else dc.line_of(f.starts, pos_or_line)
        p = pos if pos is not None else (pos_or_line if line is None else None)
        if p is not None and klass in ('widen', 'widen_alt'):
            if f.rel not in marks:
                marks[f.rel] = marker_spans(f)
            if any(lo <= p < hi for lo, hi in marks[f.rel]):
                side = 'value_in_pointer'   # inside BOF3_VALUE_IN_POINTER(...): by its spelling (design 9.3)
        rows.append({'file': f.rel, 'line': ln, 'class': klass, 'spelling': spelling, 'side': side, 'verdict': '-',
                     'token': ' '.join(str(token).split())[:120], 'type': ' '.join(str(typ).split())[:80],
                     'expr': ' '.join(f.lines[ln - 1].split())[:160]})

    def is_fn(targ):
        t = targ.strip()
        return FP_TYPE.search(t) is not None or t.rstrip('*').strip() in aliases \
            or re.match(r'^(?:[\w:]+::)?(?:Handler|HookFn|Step|\w*Fn)$', t) is not None

    # the statics of ours declared by BOF3_IN_WINDOW(T, name, ...): a block of the
    # room of ours, inside the window by construction (design 5.1)
    in_window = set()
    for f in live_files:
        for lo, hi in marker_spans(f, IN_WINDOW_MARK):
            r = dc.balanced_args(f.code, f.code.index('(', lo))
            if r and len(r[0]) >= 2 and re.fullmatch(r'\s*\w+\s*', r[0][1]):
                in_window.add(r[0][1].strip())

    # 1. the census's widenings, with the spelling and the side
    for r in sites:
        if r['standing'] != 'live' or r['class'] not in ('widen', 'narrow', 'narrow_call', 'low32'):
            continue
        f = by_rel[r['file']]
        if r['class'] == 'widen':
            line = f.lines[r['line'] - 1]
            spelling = 'cast_place' if re.search(r'reinterpret_cast<[^;{}()]*?>\s*\(\s*(?:::)?bof3::', line) and \
                not re.search(r'reinterpret_cast<[^;{}()]*?>\s*\(\s*static_cast<', line) else 'cast_uptr'
            if in_door(f, r['pos']):
                spelling = 'door'   # a door's own body: the one sanctioned cast (the doors section above)
            if (r['file'], strip_parens(r['token'])) in VALUE_IN_POINTER:
                side = 'value_in_pointer'
            elif r['type'].endswith('[fn]') or r['detail'] == 'code_place':
                side = 'code'
            elif r['type'].endswith('[tmpl:mixed]'):
                side = 'template_mixed'   # its callers instantiate it with code and data (the template section)
            elif r['detail'] == 'img_place':
                side = 'image'
            else:
                side = 'word'
            add(f, None, 'widen', spelling, side, r['token'], r['type'], line=r['line'], pos=r['pos'])
        else:
            d = r['detail'].replace('rc_int:', '')
            if d == 'helper_def':
                continue   # its callers are rows
            side = SIDE_OF_DETAIL.get(d, 'unread')
            held = re.match(r'^&?\s*(?:::)?(?:\w+::)*(\w+)', strip_parens(r['token']))
            if side == 'ours' and held and held.group(1) in in_window:
                side = 'room'   # a BOF3_IN_WINDOW static: in the window (design 5.1)
            add(f, None, r['class'], d, side, r['token'], r['type'], line=r['line'])

    # 2. the widening spellings the census did not see
    for f in live_files:
        code = f.code
        spans = _func_spans(f)
        for m in ALT_RC.finditer(code):
            targ = m.group(1)
            r = dc.balanced_args(code, m.end() - 1)
            if not r or not r[0]:
                continue
            arg = ' '.join(r[0][0].split())
            if re.match(r'^static_cast<\s*' + UPTR + r'\s*>|^(?:::)?bof3::(?:Img|Code)', arg):
                continue   # the census's two spellings
            if re.match(r'^(?:0x[0-9A-Fa-f]+|\d+)[uUlL]*$', arg):
                add(f, m.start(), 'widen_alt', 'int_literal', 'value_in_pointer', arg, targ)
                continue
            mm = re.match(r'^(\w+)(?:\s*[-+]\s*.+)?$', arg)
            if not mm:
                continue
            enc = _enclosing(spans, m.start())
            lo = enc[0] if enc else max(0, m.start() - 4000)
            t = _decl_type(code, mm.group(1), lo, m.start())
            if t and not t.endswith('[]') and re.fullmatch(UPTR_DECL, t):
                fn = enc[2] if enc else '-'
                side = 'word' if (f.rel, fn) in UPTR_WORD else 'native'
                add(f, m.start(), 'widen_alt', 'uptr_var', side, arg, targ)
            elif t and not t.endswith('[]') and re.fullmatch(r'(?:const\s+)?' + U32, t):
                add(f, m.start(), 'widen_alt', 'int_name', 'unread', arg, targ)
        for rx, spelling in ((INTPTR_WIDEN, 'intptr'), (BIT_CAST_PTR, 'bit_cast'), (CSTYLE_WIDEN, 'cstyle')):
            for m in rx.finditer(code):
                side = 'value_in_pointer' if spelling == 'intptr' and f.rel.startswith('src/launcher/') else 'unread'
                add(f, m.start(), 'widen_alt', spelling, side, m.group(0))

    # 3. the uses of the one-line widening helpers and macros, and of the doors
    door_home = {}
    for f in files:
        for lo, hi, d in door_spans(f):
            if d in WIDEN_DOORS:
                door_home.setdefault(d, f.rel)
    if door_home:
        rx = re.compile(r'(?<![\w.>:])(?:(?:::)?bof3::(?:\w+::)?)?(' + '|'.join(sorted(door_home, key=len, reverse=True))
                        + r')\s*(?:<[^<>;()]*(?:<[^<>;()]*>[^<>;()]*)?>)?\s*\(')
        for g in live_files:
            closure = {h.rel for h in dc.include_closure(g, by_rel)} | {g.rel}
            seen = {d for d, rel in door_home.items() if rel in closure}
            # a file's own function of the same name is not the door (the launcher's Wide(std::string))
            seen = {d for d in seen if g.rel.startswith(DOOR_HOME)
                    or not re.search(r'[\w>*&]\s+' + d + r'\s*\([^;{}]*\)\s*\{', g.code)}
            if not seen:
                continue
            for m in rx.finditer(g.code):
                d = m.group(1)
                if d not in seen or in_door(g, m.start()):
                    continue
                add(g, m.start(), 'widen_use', d, WIDEN_DOORS[d], door_home[d])
    helpers = widen_helpers(files, by_rel, aliases)
    by_file = collections.defaultdict(dict)
    for (rel, name), kind in helpers.items():
        by_file[rel][name] = kind
    includers = collections.defaultdict(list)
    for g in live_files:
        for h in dc.include_closure(g, by_rel):
            if h.rel in by_file:
                includers[h.rel].append(g)
    for rel, names in sorted(by_file.items()):
        pool = [by_rel[rel]] + includers.get(rel, [])
        rx = re.compile(r'(?<![\w.>:])(' + '|'.join(re.escape(n) for n in sorted(names, key=len, reverse=True))
                        + r')\s*(?:<[^<>;()]*(?:<[^<>;()]*>[^<>;()]*)?>)?\s*\(')
        for g in pool:
            for m in rx.finditer(g.code):
                ln = dc.line_of(g.starts, m.start())
                line = g.lines[ln - 1]
                if re.search(r'#\s*define\s+' + re.escape(m.group(1)) + r'\b', line) or \
                        re.search(r'[\w>*&]\s+' + re.escape(m.group(1)) + r'\s*(?:<[^<>]*>)?\s*\([^;]*\)\s*(?:const\s*)?\{', line):
                    continue   # the definition
                kind = names[m.group(1)]
                if isinstance(kind, tuple):   # a template helper: this use's own argument, if it votes
                    ta = angle_args(g.code, g.code.index('<', m.start())) if '<' in m.group(0) else None
                    vote = template_vote(ta[0][kind[1]], aliases) if ta and len(ta[0]) > kind[1] else None
                    kind = {'fn': 'code', 'data': 'data'}.get(vote, kind[2])
                add(g, m.start(), 'widen_use', m.group(1), 'code' if kind == 'code' else 'word', rel)

    # 4. the narrowings the census did not see: Slot32 stores, two-step casts
    slot_detail, slot_array = {}, set()
    for r in sites:
        if r['class'] == 'ptr_member':
            slot_detail[r['token']] = r['detail']
            if r['type'].endswith(']'):
                slot_array.add(r['token'])   # an array of slots: `Name[i] = p` stores into slot i
    srx = re.compile(r'(?<![\w.:>])(?:(?:::)?bof3::(?:addr::)?)?(' + '|'.join(sorted(map(re.escape, slot_detail), key=len, reverse=True))
                     + r')(\s*\[[^\]]*\])?\s*(=(?!=)|\+=|-=|\+\+|--)')
    drx = re.compile(r'(?<![\w.:>])(?:(?:::)?bof3::(?:addr::)?)?(' + '|'.join(sorted(map(re.escape, slot_detail), key=len, reverse=True))
                     + r')(\s*\[[^\]]*\])?\s*\.\s*(?:(SetValue|Value)\s*\(|(v)\s*=(?!=))')
    unknown_slot_macros = []
    for f in live_files:
        code = f.code
        for m in srx.finditer(code):
            # a declaration of a local of the same name is not a store
            pre = code[max(0, m.start() - 40):m.start()]
            if re.search(r'(?:auto|const|[\w:]+\s*[*&])\s*$', pre) and not re.search(r'(?:return|[=(,;{}])\s*$', pre):
                continue
            if m.group(2) and m.group(1) not in slot_array:
                continue   # `Name[i] = v` writes through a single slot's pointer, not into the slot
            end = code.find(';', m.end())
            rhs = ' '.join(code[m.end():end if end > 0 else m.end() + 80].split())
            rhs = rhs.split(',')[0].strip()
            d = slot_detail[m.group(1)]
            side = 'null' if re.match(r'^(?:nullptr|0|NULL)$', rhs) else SIDE_OF_SLOT.get(d, 'unread')
            how = '-'
            if side == 'image':
                # a data slot: the value's side where its spelling says (WC1-c), not the slot's type
                by_value = slot_value_side(rhs, typed, in_window)
                if by_value:
                    side, how = by_value[0], 'value:' + by_value[1]
            add(f, m.start(), 'slot_store', d, side, f'{m.group(1)} = {rhs}'[:120], how)
        # the slot doors (the section comment above): a slot's own SetValue / Value / .v
        for m in drx.finditer(code):
            if m.group(2) and m.group(1) not in slot_array:
                continue
            d = slot_detail[m.group(1)]
            slot = m.group(1) + (m.group(2) or '').replace(' ', '')
            how = m.group(3) or 'v'
            if how == 'Value':
                add(f, m.start(), 'widen_use', 'Value', 'value_in_pointer', 'src/common/slot32.h', 'Value')
                continue
            if how == 'SetValue':
                r = dc.balanced_args(code, m.end() - 1)
                rhs = ' '.join(r[0][0].split()) if r and r[0] else ''
                side, tok = 'value_in_pointer', f'{slot}.SetValue({rhs})'
            else:
                end = code.find(';', m.end())
                rhs = ' '.join(code[m.end():end if end > 0 else m.end() + 80].split())
                side, tok = 'word', f'{slot}.v = {rhs}'
            if re.match(r'^(?:nullptr|0|NULL)$', rhs):
                side = 'null'
            add(f, m.start(), 'slot_store', d, side, tok[:120], how)
        # the per-file macros over a slot (SLOT_DOOR_MACROS), in the file that defines them
        defined = {dm.group(1) for dm in MACRO_DEF.finditer(code)}
        for dm in MACRO_DEF.finditer(code):
            params = [p.strip() for p in dm.group(2).split(',')]
            body = dm.group(3)
            if dm.group(1) not in SLOT_DOOR_MACROS and any(
                    re.search(r'\(\s*' + re.escape(p) + r'\s*\)\s*\.\s*(?:v\b|Value\s*\(|SetValue\s*\()', body)
                    for p in params if p):
                unknown_slot_macros.append((f.rel, dc.line_of(f.starts, dm.start()), dm.group(1)))
        names = [n for n in SLOT_DOOR_MACROS if n in defined]
        if names:
            mrx = re.compile(r'(?<![\w.>:])(' + '|'.join(sorted(names, key=len, reverse=True)) + r')\s*\(')
            for m in mrx.finditer(code):
                ln = dc.line_of(f.starts, m.start())
                if re.match(r'\s*#\s*define\b', f.lines[ln - 1]):
                    continue   # the macro's own definition
                kind, at, side = SLOT_DOOR_MACROS[m.group(1)]
                r = dc.balanced_args(code, m.end() - 1)
                args = [' '.join(x.split()) for x in r[0]] if r else []
                slot = args[at] if len(args) > at else ''
                sm = re.match(r'^(?:(?:::)?bof3::(?:addr::)?)?(\w+)\s*(\[[^\]]*\])?$', slot)
                d = slot_detail.get(sm.group(1), 'unread') if sm else 'unread'
                if kind == 'store':
                    rhs = args[1 - at] if len(args) == 2 else ''
                    add(f, m.start(), 'slot_store', d, 'null' if re.match(r'^(?:nullptr|0|NULL)$', rhs) else side,
                        f'{m.group(1)}({slot}, {rhs})'[:120], m.group(1))
                else:
                    add(f, m.start(), 'widen_use', m.group(1), side, f.rel, m.group(1))
        spans = _func_spans(f)
        for m in TWO_STEP.finditer(code):
            name = m.group(1)
            enc = _enclosing(spans, m.start())
            lo = enc[0] if enc else max(0, m.start() - 4000)
            t = _decl_type(code, name, lo, m.start())
            if t and re.fullmatch(UPTR_DECL, t) or t in ('auto', 'const auto') and re.search(
                    r'\bauto\s+' + re.escape(name) + r'\s*=\s*reinterpret_cast<\s*(?:std::)?uintptr_t\s*>', code[lo:m.start()]):
                add(f, m.start(), 'two_step', 'two_step', 'unread', m.group(0))

    # 5. the std::uintptr_t spellings, read
    for f in live_files:
        for m in UINTPTR.finditer(f.code):
            side = uintptr_reading(f.code, m.start())
            if side == 'unread' and re.match(r'src/(?:hook|os|common)/', f.rel):
                # read by hand (docs/based-image-census.md 5): the hook and platform layers'
                # declarations hold register values, stack words, module and region bounds
                side = 'address'
            add(f, m.start(), 'uintptr', 'uintptr', side, m.group(0))

    rows.sort(key=lambda r: (r['file'], r['line'], r['class'], r['spelling'], r['token']))
    based_scan.unknown_slot_macros = unknown_slot_macros
    return rows


def verdict_key(r):
    return (r['class'], r['file'], r['token'], r['expr'])


def load_verdicts(path):
    """(class, file, token, expr) -> the verdict row of analysis/based_verdicts.tsv."""
    out = {}
    if not os.path.exists(path):
        return out
    with open(path, encoding='utf-8') as fh:
        for line in fh:
            if line.startswith('#') or not line.strip():
                continue
            v = dict(zip(VERDICT_HDR, line.rstrip('\n').split('\t')))
            out[(v['class'], v['file'], v['token'], v['expr'])] = v
    return out


def orphan_verdicts(path, rows):
    """[(line in the verdict file, verdict row)] of each verdict whose key no
    row of the based view holds: the site was rewritten or left the census."""
    have = {verdict_key(r) for r in rows}
    out = []
    if not os.path.exists(path):
        return out
    with open(path, encoding='utf-8') as fh:
        for ln, line in enumerate(fh, 1):
            if line.startswith('#') or not line.strip():
                continue
            v = dict(zip(VERDICT_HDR, line.rstrip('\n').split('\t')))
            if (v['class'], v['file'], v['token'], v['expr']) not in have:
                out.append((ln, v))
    return out


def needs_verdict(r):
    """The rows a person reads: a narrowing whose other side is not the image,
    the heap or a code word (an object of ours, a system object, unread), a
    Slot32 store of something other than the image, null, a code word or a
    slot door's (SLOT_STORE_SETTLED), a two-step cast."""
    if r['class'] == 'low32' and r['type'] in NARROW_DOORS:
        return False   # a door: OwnCode's code word, DInputWord's handle (design 5.4), by construction
    if r['class'] in ('narrow', 'narrow_call', 'low32'):
        return r['side'] in ('ours', 'system', 'unread', 'heap')
    if r['class'] == 'slot_store':
        return r['side'] not in SLOT_STORE_SETTLED
    if r['class'] == 'two_step':
        return True
    return False


def based_counts(rows):
    c = collections.OrderedDict()
    for k in ('widen', 'widen_alt', 'widen_use', 'narrow', 'narrow_call', 'low32', 'slot_store', 'two_step', 'uintptr'):
        rs = [r for r in rows if r['class'] == k]
        c[k] = len(rs)
        c[f'{k}_files'] = len({r['file'] for r in rs})
        for sp in sorted({r['spelling'] for r in rs}):
            if k in ('widen', 'widen_alt', 'slot_store', 'two_step'):
                c[f'{k}_spelling_{sp}'] = sum(1 for r in rs if r['spelling'] == sp)
        for sd in sorted({r['side'] for r in rs}):
            c[f'{k}_side_{sd}'] = sum(1 for r in rs if r['side'] == sd)
        vs = collections.Counter(r['verdict'] for r in rs if r['verdict'] != '-')
        for v, n in sorted(vs.items()):
            c[f'{k}_verdict_{v}'] = n
    c['widen_use_helpers'] = len({(r['type'], r['spelling']) for r in rows if r['class'] == 'widen_use'})
    c['needs_verdict'] = sum(1 for r in rows if r.get('read', needs_verdict(r)))
    c['needs_verdict_unread'] = sum(1 for r in rows if r.get('read', needs_verdict(r)) and r['verdict'] == '-')
    return c


def write_based(path, rows, counts):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    clean = lambda s: str(s).replace('\t', ' ')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# tools/width_census.py --based: every live crossing of the window under the based image, by what lies on '
                'the other side. Our own source lines, addresses and names only (docs/based-image-census.md).\n')
        f.write('#' + '\t'.join(BASED_HDR) + '\n')
        for r in rows:
            f.write('site\t' + '\t'.join(clean(r[k]) for k in BASED_HDR[1:]) + '\n')
        for k, v in counts.items():
            f.write(f'#count {k}\t{v}\n')


# Code-word rows read by hand (docs/based-image-census.md 7): (file, token) -> note.
CODE_NOTES = {
    ('src/game/field/event_cond.cpp', 'entry'): 'misread: an image record (the sprite entry), not a function - image',
    ('src/game/area/world_map_ours.cpp', 'entry'): 'misread: an image table entry, printed in a Fatal - image',
    ('src/game/scenario_harness.cpp', '&base'): 'misread: a local on the stack (OnStack) - shadow only',
    ('src/game/menu/text_immediate.cpp', 'code'): 'a clone\'s copy of Capcom\'s code (SelfTest(clone)) - shadow only',
    ('src/game/text/text_draw.cpp', 'code'): 'a clone\'s copy of Capcom\'s code (SelfTest) - shadow only',
    ('src/game/move_script_bytes.h', 'code'): 'a clone\'s copy of Capcom\'s code (Relocate) - shadow only',
    ('src/game/core/title_states.cpp', 'entry'): 'a stand-in\'s argument recorded for the shadow log - shadow only',
    ('src/hook/detour.cpp', 'callee'): 'CloneOriginal, a Fatal on x86-64 (detour.cpp:291-296) - hosted only',
    ('src/game/crt_rest.cpp', 'ret'): 'a return address printed by CallerText - diagnostic',
    ('src/hook/wav_dump.cpp', 'to'): 'a hook of ours put into an image slot (PatchSlotWord)',
}


def code_note(r):
    n = CODE_NOTES.get((r['file'], r['token']))
    if n:
        return n
    if re.match(r'src/game/(?:area|boss|magic|scenario)_harness', r['file']) or r['file'] == 'src/game/effect/frame_callees.cpp':
        return 'a stand-in of the shadow harness - shadow only'
    if r['file'] == 'src/hook/gapwatch.cpp' or r['file'] == 'src/hook/bind.cpp' and 'SelfTest' in r['expr']:
        return 'a self-test compares a function\'s place with a word - diagnostic'
    if r['type'] == 'CallerTag':
        return 'CallerTag: a return address as a diagnostic\'s 32 bits (code_word.h), no word of the game'
    if '__builtin_return_address' in r['token']:
        return 'a return address kept as a word (a log, a resume point)'
    return '-'


def write_code_words(path, rows):
    """The code words: every live narrowing of a function of ours, and every
    Slot32 store of a code table - group WA3's input."""
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# tools/width_census.py --based: every live narrowing of a function of ours into a word (a code word), '
                'for group WA3 (docs/wide-image-round.md 4). Our own source lines and names only.\n')
        f.write('#file\tline\tclass\ttoken\tnote\texpr\n')
        for r in rows:
            if r['side'] == 'code' and r['class'] in ('narrow', 'narrow_call', 'low32', 'slot_store'):
                r = dict(r, note=code_note(r))
                f.write('\t'.join(str(r[k]).replace('\t', ' ') for k in ('file', 'line', 'class', 'token', 'note', 'expr')) + '\n')


def committed_based_keys(path):
    c = collections.Counter()
    if not os.path.exists(path):
        return None
    with open(path, encoding='utf-8') as f:
        for row in f:
            if not row.startswith('site\t'):
                continue
            r = dict(zip(BASED_HDR, row.rstrip('\n').split('\t')))
            if r['class'] in ('widen', 'widen_alt'):
                c[(r['class'], r['spelling'], r['file'], r['token'], r['expr'])] += 1
    return c


def bare_code(r):
    """Rule 12b's row: a bare widening whose other side is code (a cast of a
    code word to a callable pointer that does not go through the door)."""
    return r['class'] == 'widen' and r['side'] == 'code' and r['spelling'] != 'door'


def door_fix(r):
    """The door a bare code-side widening should be spelled with."""
    t = r['type'].replace(' [fn]', '').strip()
    w = strip_parens(r['token'])
    if re.fullmatch(r'(?:const\s+)?void\s*\*', t):
        return f'CodeTarget({w})'
    return f'CodeFn({t}, {w})'


def based_main(a, sites):
    rows = based_scan(sites)
    verdicts = load_verdicts(VERDICTS)
    for r in rows:
        r['read'] = needs_verdict(r)   # before a verdict names the side it turned out to be
        v = verdicts.get(verdict_key(r))
        if v:
            r['verdict'] = v['verdict']
            if r['side'] == 'unread' and v['verdict'] in ('image', 'heap', 'code', 'system'):
                r['side'] = v['verdict']
    counts = based_counts(rows)
    if a.check_based:
        have = committed_based_keys(a.based_out)
        if have is None:
            print(f'width_census --check-based: {a.based_out} is missing; run tools/width_census.py --based')
            return 1
        key = lambda r: (r['class'], r['spelling'], r['file'], r['token'], r['expr'])
        # a door's body is the sanctioned cast, and a widening of no address crosses nothing (a
        # BOF3_VALUE_IN_POINTER cast keeps passing when its line moves: design 9.3)
        now = collections.Counter(key(r) for r in rows if r['class'] in ('widen', 'widen_alt') and r['spelling'] != 'door'
                                  and r['side'] != 'value_in_pointer')
        # rule 12b (design 9.4; the owner, 2026-12-01): a bare code-side widening fails. Until waves 1 to 3
        # rewrite today's (the committed file lists them) only one the committed file lacks fails - the
        # ratchet of the other rows; with --no-bare-code every one fails (the end of wave 3: call 4)
        code_now = collections.Counter(key(r) for r in rows if bare_code(r))
        code_new = {k for k, n in code_now.items() if a.no_bare_code or n > have.get(k, 0)}
        new = [(k, n - have.get(k, 0)) for k, n in now.items() if n > have.get(k, 0) and k not in code_new]
        unread = [r for r in rows if r['read'] and r['verdict'] == '-']
        orphans = orphan_verdicts(VERDICTS, rows)
        unknown = getattr(based_scan, 'unknown_slot_macros', [])
        print(f"width_census --based: {counts['widen']} widenings, {counts['widen_alt']} in other spellings, "
              f"{counts['widen_use']} helper uses, {counts['slot_store']} slot stores; {counts['needs_verdict']} crossings "
              f"read by hand, {len(unread)} unread, {len(orphans)} orphan verdict(s); "
              f"{sum(code_now.values())} bare code-side widening(s) left")
        bad = 0
        if orphans:
            # a verdict whose row is gone: the site was rewritten (its line's text, a door) or the census
            # stopped seeing it (a blind spot: docs/wide-image-stage-b.md, "W5-t"). Either way it is read again
            bad = 1
            print(f'width_census --check-based: {len(orphans)} verdict row(s) of {VERDICTS} that no census row takes - '
                  f'its key (class, file, token, the line\'s text) names no live crossing. Read the site: re-key the row '
                  f'to the line that now holds it, or remove it if the crossing is gone (a door, a rewrite); if the '
                  f'site is still a crossing the census does not see, teach the census:')
            for ln, v in orphans:
                print(f"  {VERDICTS}:{ln}  {v['class']:11} {v['file']}:{v['line']}  {v['token'][:60]}  ({v['verdict']})")
        if unknown:
            bad = 1
            print(f'width_census --check-based: {len(unknown)} macro(s) over a slot the census does not know - its '
                  f'uses store or read a slot\'s word unseen; add it to SLOT_DOOR_MACROS (tools/width_census.py):')
            for rel, ln, name in unknown:
                print(f'  {rel}:{ln}  {name}')
        if code_new:
            bad = 1
            by_key = collections.defaultdict(list)
            for r in rows:
                if bare_code(r) and key(r) in code_new:
                    by_key[key(r)].append(r)
            hits = []
            for k, rs in by_key.items():
                # a key the committed file holds n times: the rows past the first n are the new ones
                hits += rs if a.no_bare_code else rs[have.get(k, 0):]
            print(f'width_census --check-based: {len(hits)} bare code-side widening(s) (rule 12b, '
                  f'docs/based-image-design.md 9.4): a code word becomes a callable pointer through CodeFn(T, w), '
                  f'or CodeTarget(w) for a void*, never through a bare cast or Wide - under the based image base + word '
                  f'is the closed token range. Rewrite each; regenerating {a.based_out} does not answer this rule:')
            for r in sorted(hits, key=lambda r: (r['file'], r['line'])):
                print(f"  {r['file']}:{r['line']}  {r['token'][:50]}  ->  {door_fix(r)[:90]}")
        if new:
            bad = 1
            print(f'width_census --check-based: {sum(n for _, n in new)} new bare widening(s) in live files - a word '
                  f'becomes an address through a door: Wide(T, w) for the image or the heap, CodeFn / CodeTarget for '
                  f'code (docs/based-image-design.md 3, docs/based-image-census.md 6); if deliberate, rerun '
                  f'tools/width_census.py --based and commit {a.based_out}:')
            lines = {}
            for r in rows:
                lines.setdefault((r['class'], r['spelling'], r['file'], r['token'], r['expr']), r['line'])
            for k, n in sorted(new, key=lambda x: (x[0][2], lines.get(x[0], 0))):
                print(f'  {k[0]:10} {k[1]:11} {k[2]}:{lines[k]}  {k[3][:60]}  (x{n})')
        if unread:
            bad = 1
            print(f'width_census --check-based: {len(unread)} crossing(s) with no verdict in {VERDICTS} - read each '
                  f'and give it one (move / handle / never / open, or the side it turned out to be):')
            for r in unread[:60]:
                print(f"  {r['class']:11} {r['side']:7} {r['file']}:{r['line']}  {r['token'][:70]}")
        if not bad:
            print('width_census --check-based: no new bare widening, every crossing read, every verdict taken; ok')
        return bad
    for k, v in counts.items():
        print(f'{k}\t{v}')
    if not a.counts:
        write_based(a.based_out, rows, counts)
        write_code_words(CODE_WORDS, rows)
        print(f'wrote {a.based_out}: {len(rows)} rows; {CODE_WORDS}')
    return 0


# --------------------------------------------------------------------------
# The ARM64 standings (unit A0-c of the ARM64 Linux round)
# --------------------------------------------------------------------------
#
# docs/arm64-linux-round.md 1.2 and 1.3, wave A0's census: every live asm
# block that is not a control-word block (class asm, detail not cw; the cw
# blocks are tools/x87_blocks.py's) and every #error an aarch64 Linux build
# reaches by its #if arms has a hand-read standing in analysis/arm64_standings.tsv:
#
#   needs_form      (a) an aarch64 build reaches no form of it: the block's
#                   arms are x86 and the arm an aarch64 build takes is an
#                   #error, or the block is in no arm at all. `where` names
#                   the wave A1 unit that writes the form (A1-t, A1-c, A1-e,
#                   A1-h, A1-m), `why` the #error or the reason
#   other_arm       (b) the block sits in an x86 arm; the arm an aarch64 build
#                   takes holds C++ or an aarch64 form: `where` names that
#                   arm's file:line
#   windows         (c) the file or the arm is Windows only: `where` names the
#                   guard or the build list that keeps it out of a Linux build
#   android         the file or the arm is the Android build's alone: `where`
#                   names the guard or the build list that keeps it out of a
#                   Linux build (an Android aarch64 build takes it)
#   arm64_form      the block is itself the aarch64 form (in an
#                   `#elif defined(__aarch64__)` arm)
#   no_instruction  the template holds no instruction (an empty barrier, an
#                   asm label): it compiles for any target
#
# A row is keyed as --check keys a census site, by (kind, file, detail,
# token, the line's text), not the line number; two blocks with one key are
# two rows. --check fails on a block or an #error with no row (a new one, or
# one whose line's text changed), and on a row that no block or #error takes
# (an orphan: the site was rewritten or removed, and its row must go with it
# - so the count of needs_form falls only on purpose, as the waves write the
# forms). The `line` column is where the row was read; it is not keyed.

ARM64_STANDINGS = 'analysis/arm64_standings.tsv'
ARM64_HDR = ['kind', 'file', 'line', 'detail', 'token', 'expr', 'standing', 'where', 'why']
ARM64_KINDS = ('needs_form', 'other_arm', 'windows', 'arm64_form', 'no_instruction', 'android')
ARM64_UNITS = ('A1-t', 'A1-c', 'A1-e', 'A1-h', 'A1-m')
# The preprocessor's view of an aarch64 Linux build (the based image: every
# 64-bit tree is based since stage D). A macro in neither set is unknown, and
# an arm that depends on it counts as reachable: the scan over-lists, never
# under-lists.
AARCH64_DEFINED = {'__aarch64__', '__linux__', '__unix__', '__ELF__', '__LP64__', '__clang__', '__GNUC__',
                   '__cplusplus', 'BOF3X_BASED'}
AARCH64_UNDEFINED = {'__i386__', '__x86_64__', '__amd64__', '_WIN32', '_WIN64', '_M_IX86', '_M_X64', '_M_AMD64',
                     '_M_ARM64', '_MSC_VER', '__MINGW32__', '__MINGW64__', '__APPLE__', '__arm__', '_ILP32'}
AARCH64_VALUES = {'UINTPTR_MAX': 0xFFFFFFFFFFFFFFFF, 'SIZE_MAX': 0xFFFFFFFFFFFFFFFF, '__SIZEOF_POINTER__': 8}


def _pp_tokens(s):
    return re.findall(r'0[xX][0-9a-fA-F]+[uUlL]*|\d+[uUlL]*|[A-Za-z_]\w*|&&|\|\||==|!=|<=|>=|[()!<>+\-*/,]', s)


def pp_eval(expr):
    """An #if condition for an aarch64 Linux build: 1, 0, or None (unknown)."""
    toks = _pp_tokens(expr)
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
        if t == '(':
            v = lor()
            if peek() == ')':
                take()
            return v
        if t == '!':
            v = primary()
            return None if v is None else int(not v)
        if t == '-':
            v = primary()
            return None if v is None else -v
        if t == 'defined':
            paren = peek() == '('
            if paren:
                take()
            name = take()
            if paren and peek() == ')':
                take()
            return 1 if name in AARCH64_DEFINED else 0 if name in AARCH64_UNDEFINED else None
        if re.match(r'\d', t):
            return int(re.sub(r'[uUlL]+$', '', t), 0)
        if t in AARCH64_VALUES:
            return AARCH64_VALUES[t]
        if t in AARCH64_UNDEFINED:
            return 0   # an undefined name in #if is 0
        if peek() == '(':   # a function-like macro or __has_include: unknown
            depth = 0
            while peek() is not None:
                x = take()
                depth += x == '('
                depth -= x == ')'
                if depth == 0:
                    break
        return None

    def cmp():
        a = primary()
        while peek() in ('==', '!=', '<', '>', '<=', '>='):
            op, b = take(), primary()
            a = None if a is None or b is None else int({'==': a == b, '!=': a != b, '<': a < b, '>': a > b,
                                                          '<=': a <= b, '>=': a >= b}[op])
        return a

    def land():
        a = cmp()
        while peek() == '&&':
            take()
            b = cmp()
            a = 0 if a == 0 or b == 0 else (None if a is None or b is None else 1)
        return a

    def lor():
        a = land()
        while peek() == '||':
            take()
            b = land()
            a = 1 if (a not in (0, None)) or (b not in (0, None)) else (None if a is None or b is None else 0)
        return a

    v = lor()
    return v if v is None else int(bool(v))


def aarch64_errors(files):
    """Each #error an aarch64 Linux build reaches by its file's #if arms (an
    unknown condition counts as reachable): rows keyed as the asm rows are."""
    rows = []
    for f in files:
        if standing_of(f.rel) != 'live':
            continue
        raw = f.raw.split('\n')
        # each frame: [this arm reachable (1/0/None), an earlier arm was taken for certain, parent reachable]
        stack = []
        reach = 1
        for i, line in enumerate(f.lines, 1):
            m = re.match(r'\s*#\s*(if|ifdef|ifndef|elif|else|endif|error)\b(.*)', line)
            if not m:
                continue
            d, rest = m.group(1), m.group(2)
            if d in ('if', 'ifdef', 'ifndef'):
                if d == 'if':
                    c = pp_eval(rest.split('//')[0])
                else:
                    name = rest.split()[0] if rest.split() else ''
                    c = 1 if name in AARCH64_DEFINED else 0 if name in AARCH64_UNDEFINED else None
                    if d == 'ifndef' and c is not None:
                        c = int(not c)
                stack.append([c, c == 1, reach])
                reach = 0 if reach == 0 or c == 0 else (None if reach is None or c is None else 1)
            elif d in ('elif', 'else') and stack:
                fr = stack[-1]
                c = 1 if d == 'else' else pp_eval(rest.split('//')[0])
                if fr[1]:
                    c = 0
                fr[0] = c
                fr[1] = fr[1] or c == 1
                parent = fr[2]
                reach = 0 if parent == 0 or c == 0 else (None if parent is None or c is None else 1)
            elif d == 'endif' and stack:
                reach = stack.pop()[2]
            elif d == 'error' and reach != 0:
                text = raw[i - 1] if i - 1 < len(raw) else line
                msg = re.search(r'#\s*error\s+(.*)$', text)
                rows.append({'kind': 'error', 'file': f.rel, 'line': i, 'detail': '-',
                             'token': ' '.join((msg.group(1) if msg else '').split())[:120],
                             'expr': ' '.join(text.split())[:160]})
    return rows


def arm64_rows(sites, files):
    """The rows that need a standing: the live non-cw asm blocks, then the #errors."""
    out = [{'kind': 'asm', 'file': r['file'], 'line': r['line'], 'detail': r['detail'], 'token': r['token'],
            'expr': r['expr']}
           for r in sites if r['class'] == 'asm' and r['standing'] == 'live' and r['detail'] != 'cw']
    return out + aarch64_errors(files)


def arm64_key(r):
    return (r['kind'], r['file'], r['detail'], r['token'], r['expr'])


def load_arm64(path):
    """[(line in the file, row)] of analysis/arm64_standings.tsv."""
    out = []
    if not os.path.exists(path):
        return out
    with open(path, encoding='utf-8') as fh:
        for ln, line in enumerate(fh, 1):
            if line.startswith('#') or not line.strip():
                continue
            out.append((ln, dict(zip(ARM64_HDR, line.rstrip('\r\n').split('\t')))))   # a CRLF checkout too
    return out


def arm64_check(sites, path=ARM64_STANDINGS, show=False):
    """--check's ARM64 part: 0 when every row has a standing and every standing
    a row, else 1 (each failure printed). With show, the joined table."""
    files = dc.load_sources()
    rows = arm64_rows(sites, files)
    standings = load_arm64(path)
    bad = [(ln, s) for ln, s in standings
           if s.get('standing') not in ARM64_KINDS or s.get('kind') not in ('asm', 'error')
           or (s.get('standing') == 'needs_form' and s.get('where') not in ARM64_UNITS)
           or not s.get('where') or not s.get('why')]
    pool = collections.defaultdict(list)
    for ln, s in standings:
        pool[arm64_key(s)].append((ln, s))
    joined, unread = [], []
    for r in rows:
        k = arm64_key(r)
        if pool[k]:
            joined.append((r, pool[k].pop(0)[1]))
        else:
            unread.append(r)
    orphans = [x for k in pool for x in pool[k]]
    blocks = [s for r, s in joined if r['kind'] == 'asm']
    errors = [s for r, s in joined if r['kind'] == 'error']
    tally = lambda xs: ', '.join(f'{k} {n}' for k, n in sorted(collections.Counter(x['standing'] for x in xs).items()))
    units = collections.Counter(s['where'] for r, s in joined if s['standing'] == 'needs_form')
    print(f"arm64 standings: {len(blocks)} live asm block(s) beside the cw ones ({tally(blocks)}); "
          f"{len(errors)} #error(s) an aarch64 build reaches ({tally(errors)}); "
          f"needs_form {sum(units.values())}: " + ', '.join(f'{u} {units[u]}' for u in ARM64_UNITS if units[u]))
    if show:
        for r, s in joined:
            print(f"  {s['standing']:14} {s['where']:28} {r['kind']:5} {r['file']}:{r['line']}  {r['token'][:50]}")
    rc = 0
    if bad:
        print(f'width_census --check: {len(bad)} row(s) of {path} with no standing of {ARM64_KINDS}, or a needs_form '
              f'with no unit of {ARM64_UNITS}, or no where / why:')
        for ln, s in bad:
            print(f"  {path}:{ln}  {s.get('file')}  standing {s.get('standing')!r} where {s.get('where')!r}")
        rc = 1
    if unread:
        print(f'width_census --check: {len(unread)} live asm block(s) or aarch64 #error(s) with no ARM64 standing in '
              f'{path} - read each and add its row (docs/arm64-linux-round.md 1.2; the standings above this '
              f'section of tools/width_census.py):')
        for r in unread:
            print(f"  {r['kind']:5} {r['detail']:6} {r['file']}:{r['line']}  {r['token'][:60]}  {r['expr'][:90]}")
        rc = 1
    if orphans:
        print(f'width_census --check: {len(orphans)} row(s) of {path} that no live block or #error takes - the site '
              f'was rewritten or removed (a needs_form that got its form is now other_arm or arm64_form): '
              f'correct or drop each row:')
        for ln, s in sorted(orphans, key=lambda x: x[0]):
            print(f"  {path}:{ln}  {s['standing']:14} {s['where']:6} {s['kind']:5} {s['file']}:{s['line']}  {s['token'][:60]}")
        rc = 1
    return rc


# --------------------------------------------------------------------------
# Counts, output, check
# --------------------------------------------------------------------------

def counts_of(sites, extra):
    c = collections.OrderedDict()
    all_sites = sites
    sites = [r for r in all_sites if r['class'] not in NOT_WIDTH]
    live = [r for r in sites if r['standing'] == 'live']
    c['sites'] = len(sites)
    c['sites_live'] = len(live)
    c['sites_fuzz'] = len(sites) - len(live)
    c['fuzz_files'] = len({r['file'] for r in sites if r['standing'] == 'fuzz'})
    sites = all_sites
    for k in CLASSES:
        rows = [r for r in sites if r['class'] == k]
        lrows = [r for r in rows if r['standing'] == 'live']
        c[f'{k}'] = len(rows)
        c[f'{k}_live'] = len(lrows)
        c[f'{k}_live_files'] = len({r['file'] for r in lrows})
        c[f'{k}_fuzz'] = len(rows) - len(lrows)
        c[f'{k}_fuzz_files'] = len({r['file'] for r in rows if r['standing'] == 'fuzz'})
        subs = sorted({r['detail'] for r in rows})
        for s in subs:
            srows = [r for r in rows if r['detail'] == s]
            c[f'{k}_{s}'] = len(srows)
            c[f'{k}_{s}_live'] = sum(1 for r in srows if r['standing'] == 'live')
            c[f'{k}_{s}_live_files'] = len({r['file'] for r in srows if r['standing'] == 'live'})
    c['asm_live_x87_only_files'] = len({f for f in {r['file'] for r in live if r['class'] == 'asm'}
                                        if all(r['detail'] == 'x87' for r in live if r['class'] == 'asm' and r['file'] == f)})
    c['widen_live_fnptr'] = sum(1 for r in live if r['class'] == 'widen' and r['type'].endswith('[fn]'))
    c['long_src'] = sum(1 for r in sites if r['class'] == 'long' and r['file'] != 'symbols.toml')
    c['long_src_game'] = sum(1 for r in sites if r['class'] == 'long' and r['file'].startswith('src/game/'))
    c['long_src_game_ul'] = sum(1 for r in sites if r['class'] == 'long' and r['file'].startswith('src/game/') and r['detail'] == 'ul')
    c['long_ctype'] = sum(1 for r in sites if r['class'] == 'long' and r['file'] == 'symbols.toml')
    for k, v in sorted(extra.items()):
        c[k] = v
    return c


SITE_HDR = ['rec', 'file', 'line', 'class', 'detail', 'standing', 'token', 'type', 'expr']
FILE_HDR = ['rec', 'file', 'standing', 'class', 'detail', 'n']


def key_of(r):
    return (r['class'], r['detail'], r['file'], r['token'], r['expr'])


def write_tsv(path, sites, counts):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    clean = lambda s: str(s).replace('\t', ' ')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# tools/width_census.py: every site in src/ that assumes a pointer is 32 bits wide. '
                'Our own source lines, addresses and names only (docs/x64-build-round.md 3, XA1).\n')
        f.write('#' + '\t'.join(SITE_HDR) + '\n')
        for r in sites:
            f.write('site\t' + '\t'.join(clean(r[k]) for k in SITE_HDR[1:]) + '\n')
        f.write('#' + '\t'.join(FILE_HDR) + '\n')
        per = collections.Counter((r['file'], r['standing'], r['class'], r['detail']) for r in sites)
        for (fl, st, k, d), n in sorted(per.items()):
            f.write(f'file\t{fl}\t{st}\t{k}\t{d}\t{n}\n')
        for k, v in counts.items():
            f.write(f'#count {k}\t{v}\n')


def committed_keys(path):
    c = collections.Counter()
    with open(path, encoding='utf-8') as f:
        for row in f:
            if not row.startswith('site\t'):
                continue
            parts = row.rstrip('\n').split('\t')
            r = dict(zip(SITE_HDR, parts))
            if r['standing'] == 'live':
                c[key_of(r)] += 1
    return c


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', default=DEFAULT_OUT)
    ap.add_argument('--toml', default='symbols.toml')
    ap.add_argument('--counts', action='store_true', help='print the counts, write nothing')
    ap.add_argument('--check', action='store_true', help='fail on a live site the committed --out file does not list')
    ap.add_argument('--list', metavar='CLASS', help='print every site of one class (or CLASS:DETAIL), write nothing')
    ap.add_argument('--based', action='store_true', help=f'the based view: write {BASED_OUT} and {CODE_WORDS}')
    ap.add_argument('--check-based', action='store_true',
                    help=f'fail on a new bare widening the committed {BASED_OUT} does not list, or a crossing with no verdict')
    ap.add_argument('--no-bare-code', action='store_true',
                    help='with --check-based: fail on every bare code-side widening, listed or not (rule 12b after '
                         'stage B\'s waves 1 to 3), not only on one the committed file lacks')
    ap.add_argument('--based-out', default=BASED_OUT)
    ap.add_argument('--arm64', action='store_true',
                    help=f'print each live asm block and aarch64 #error with its standing in {ARM64_STANDINGS}, and '
                         f'fail as --check does on one with no standing or a standing with no site')
    a = ap.parse_args()
    os.chdir(ROOT)
    sites, extra = scan(a.toml)
    if a.based or a.check_based:
        return based_main(a, sites)
    counts = counts_of(sites, extra)
    if a.arm64:
        return arm64_check(sites, show=True)
    if a.list:
        k, _, d = a.list.partition(':')
        for r in sites:
            if r['class'] == k and (not d or r['detail'] == d):
                print(f"{r['standing']}\t{r['file']}:{r['line']}\t{r['class']}\t{r['detail']}\t{r['token']}\t{r['type']}\t{r['expr']}")
        print(f"{sum(1 for r in sites if r['class'] == k and (not d or r['detail'] == d))} rows")
        return 0
    if a.check:
        if not os.path.exists(a.out):
            print(f'width_census --check: {a.out} is missing; run tools/width_census.py')
            return 1
        have = committed_keys(a.out)
        now = collections.Counter(key_of(r) for r in sites if r['standing'] == 'live')
        new = [(k, n - have.get(k, 0)) for k, n in now.items() if n > have.get(k, 0)]
        stale = [k for k in have if now.get(k, 0) < have[k]]
        print(f"width_census: {counts['sites_live']} live sites in "
              f"{len({r['file'] for r in sites if r['standing'] == 'live' and r['class'] not in NOT_WIDTH})} files, "
              + ', '.join(f"{k} {counts[k + '_live']}" for k in CLASSES))
        if stale:
            print(f'width_census --check: {len(stale)} listed key(s) fewer or gone (fine; rerun tools/width_census.py to drop them)')
        if new:
            lines = {}
            for r in sites:
                lines.setdefault(key_of(r), r['line'])
            print(f'width_census --check: {sum(n for _, n in new)} new width assumption(s) in live files - '
                  f'a narrowing goes through the Low32 helper, a widening through Img / Code or a door (Wide, CodeFn, '
                  f'CodeTarget), asm by its class '
                  f'(docs/x64-build-round.md 3 and 4), no long double in new code (the x87 round, '
                  f'docs/x87-yield-round.md); if the site is deliberate, rerun tools/width_census.py and commit {a.out}:')
            for (k, d, fl, tok, expr), n in sorted(new, key=lambda x: (x[0][2], lines.get(x[0], 0))):
                print(f'  {k:12} {d:14} {fl}:{lines[(k, d, fl, tok, expr)]}  {tok[:60]}  (x{n})  {expr[:100]}')
        rc_arm64 = arm64_check(sites)
        if new or rc_arm64:
            return 1
        print('width_census --check: no new width assumption in a live file, every live asm block and aarch64 '
              '#error has its ARM64 standing; ok')
        return 0
    for k, v in counts.items():
        print(f'{k}\t{v}')
    if not a.counts:
        write_tsv(a.out, sites, counts)
        print(f'wrote {a.out}: {len(sites)} rows')
    return 0


if __name__ == '__main__':
    sys.exit(main())
