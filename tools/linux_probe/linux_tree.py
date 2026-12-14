#!/usr/bin/env python
"""Which source files compile for x86-64 Linux today (docs/linux-round.md, unit LB0).

Every `.cpp` under src/ but the launchers' own files (SKIP), the Win32 backend's and the fuzz files (`*_fuzz.cpp`: the 64-bit host
drops them, CMakeLists.txt, and a Linux build is the 64-bit host) and the Windows-only files by design
(WINDOWS_ONLY below, each with its reason) is compiled `-fsyntax-only` for
`x86_64-linux-gnu` with clang, as the based ELF compiles it (`-DBOF3X_BASED`), with no stub for any Windows header: a file that needs one fails on the include,
and that is the answer. `__cdecl` is `ms_abi`, the road stage LA3 chose. Reads src/ and symbols.toml; writes
nothing into the repository but the list, and only when asked.

    python tools/linux_probe/linux_tree.py                 # the counts, and the files that fail with their reason
    python tools/linux_probe/linux_tree.py --write         # also rewrite analysis/linux_tree.tsv
    python tools/linux_probe/linux_tree.py --check         # fail when a file not in analysis/linux_tree.tsv fails
                                                           # (the list may only shrink: a listed file that now
                                                           # compiles fails the check too, until --write)
    python tools/linux_probe/linux_tree.py --cmake-list IN OUT   # the Linux build's source list (cmake_list below;
                                                                 # cmake/linux_target.cmake runs it)
    options: --sysroot DIR   a Linux root with libstdc++'s headers (on Windows: //wsl.localhost/<distribution>)
             --sdl DIR       SDL3's include folder (default: the first build*/_deps/sdl3-src/include)
             --dxvk DIR      DXVK-native's headers (docs/linux-round.md section 6, call 1): a DXVK source tree's
                             include/native (default: the first build*/_deps/dxvk-src/include/native), or an
                             installed include/dxvk
             --rl-ach DIR    RecompLauncher's achievements SDK's include folder (cmake/rl_achievements.cmake; default:
                             the first build*/_deps/rl_achievements-src/sdk/include)
             --imgui DIR     Dear ImGui's source tree, for imstb_truetype.h (src/render/text_face.cpp;
                             cmake/overlay_text.cmake; default: the first build*/_deps/imgui-src)
             --work DIR      where the generated headers go (default: a temporary directory)
             --jobs N
             --target T  clang's target (default x86_64-linux-gnu; aarch64-linux-gnu for IDEAS I75's Pi probe). Not
                         x86: `__cdecl` is empty (one calling rule, no ms_abi), -ffp-contract=off and -fsigned-char are passed
                         (X0-f). --write and --check read the target's own list (LISTS below: x86-64's is
                         analysis/linux_tree.tsv, aarch64's analysis/linux_tree_aarch64.tsv) and are refused for a
                         target with none
             --codegen   compile to an object (-c, -O0) in place of -fsyntax-only, so the assembler reads each asm
                         block: on a target that is not x86, an x86 mnemonic fails only there (reason `asm`)
             --clang EXE the clang++ to run (default: clang++ on PATH; for an Android target, the NDK's)
             --ndk DIR   an Android target's NDK (the folder with meta/platforms.json); see Android below
             --no-d3d11  the build configured with -DBOF3X_D3D11=OFF (docs/sdl-gpu-s4-s5-round.md 5A): D3D11_ONLY's
                         files left out, -DBOF3X_D3D11=0, no DXVK header. --check reads the target's list as it is
                         (a D3D11_ONLY row is not read); --write is refused

    python tools/linux_probe/linux_tree.py --check --target aarch64-linux-gnu --codegen   # the ARM64 list's check
                                                           # (docs/arm64-linux-round.md section 2, proof 5)

    python tools/linux_probe/linux_tree.py --check --target aarch64-linux-android26 --codegen   # Android's list
                                                           # (docs/android-round.md section 2, proof 4)

    python3 tools/linux_probe/linux_tree.py --check --target arm64-apple-macos15 --codegen   # the Mac's list, on a
                                                           # Mac (docs/macos-round.md section 2, proof 6)

macOS (docs/macos-round.md, M0-l): `--target arm64-apple-macos15` (the least version, call 8) is compiled on a Mac
with Apple's clang++, which finds the SDK by itself (xcrun): no --sysroot and no --dxvk. The Mac build has no
Direct3D 11 (seam 1: BOF3X_D3D11=OFF), so the target always reads as --no-d3d11 does (D3D11_ONLY's files left out,
-DBOF3X_D3D11=0, no DXVK header), and its list is written in that view; --write needs --codegen, as for aarch64.
Run anywhere else, the target finds no SDK and every file fails on its first system header: the probe says so.

Android (docs/android-round.md, N0-l): `--target aarch64-linux-android26` (the least API, call 9) is compiled with
the NDK's own clang++, which brings bionic's headers and libc++ and needs no --sysroot: --clang names it, else
--ndk DIR, else $ANDROID_NDK_HOME, $ANDROID_NDK_ROOT or $ANDROID_NDK_LATEST_HOME, else the highest
$ANDROID_HOME/ndk/<version> (or $ANDROID_SDK_ROOT's); none of them is a stop that says so. DXVK has no Android
target (seam 1), so --dxvk is refused there and a file that includes d3d11.h fails on it: that row is seam 1's.
The emulator's `x86_64-linux-android26` has no list of its own: measured 2026-12-07 (N0-l), it refuses the same six
files for the same reasons and counts as aarch64's, since what Android refuses is bionic's and not the processor's.
Its plain run (no --write, no --check) is allowed, as for any target; a list for it is one LISTS row if they part. One more reason for Android: `api` (a name
bionic declares only at a later API than the target's: the header's `__INTRODUCED_IN`).

The aarch64 and Android lists are the `--codegen` word: `--write` for one needs `--codegen` (-fsyntax-only does not
run the assembler and would drop the `asm` rows). `--check` for it without `--codegen` reads what the compiler alone can:
a listed `asm` row whose file passes -fsyntax-only is named as not read, not failed. A row whose reason or error
count moved is named and does not fail the check (another clang counts differently); a file that joins or leaves
the list fails it, as for x86-64.

Needs `clang++` (any host: the target is named) and the headers of a Linux C++ library. On a Linux machine no
option is needed. The reasons in the list: `windows.h` and the other header names (the file includes it), `long`
(a layout static_assert of the generated header fails: `long` is 8 bytes here), `va_start` (a variadic function
under ms_abi), `name` (a name only Windows' C library has), `type` (a type that differs on LP64, `size_t` mostly).

DXVK-native's headers (--dxvk) carry a windows.h of their own, which d3d11.h includes. So that a file's own
windows.h is not answered by it, a file is compiled with them only when it fails without them on a Direct3D or DXGI
header, and then any windows.h (or other header of DXVK's windows folder) that a file outside DXVK's folders
includes is still that file's failure: `windows.h`, as without them.
"""
import argparse, collections, concurrent.futures, glob, os, platform, re, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIST = 'analysis/linux_tree.tsv'
# The developer launcher (launcher.cpp, Windows and 32-bit by design: the hosted build's injection and a moved
# image's fence; docs/launcher-portable.md section 6) is left out. The launcher's settings model and the start of
# the game with no window (start.cpp) are compiled (stage P0; the Linux round's C7). The Win32 dialogs and the
# launcher with no window (headless.cpp) went at the cutover (stage P6, 2026-11-20).
# The player's launcher (src/launcher/ui/, the drawn one, docs/launcher-portable.md stages P1 to P6) is not
# Windows': it is left out here because it needs Dear ImGui's headers, which the build fetches; its own target
# compiles and links it (bof3x_launcher, cmake/linux_target.cmake).
SKIP = ('src/os/win32/', 'src/launcher/launcher.cpp', 'src/launcher/ui/')
# Files that are Windows files by design and leave the Linux source list (docs/linux-round.md, "The 38 files, staged
# as one round"): exact names, one reason each. Not compiled; --check and --write do not list them.
WINDOWS_ONLY = (
    ('src/hook/gapwatch.cpp', 'R2: the gap watch - PAGE_GUARD pages, debug registers and a vectored handler'),
    ('src/hook/write_watch.cpp', 'R2: the write watch - debug registers through a thread CONTEXT and a vectored handler'),
    ('src/hook/calltrace.cpp', 'R2: the call trace - int3 at entries, single steps and a vectored handler'),
    ('src/hook/exe_host.cpp', 'R3: the PE exe host - maps, rebases and binds bof3x.exe in the process (Engine_Main)'),
    ('src/hook/exe_icon.cpp', 'R3: the window icon through HICON, WIC and COM'),
    ('src/hook/dllmain.cpp', 'R3: the DLL entry point'),
    ('src/hook/exe_window_win32.cpp', "WB5c: the based Windows build's first initialiser - the window, the image's pages and the stack, before any other initialiser (exe_host_posix.cpp's PreInit is its counterpart)"),
    ('src/hook/host_win32.cpp', "R3: tells the hosts apart by the main module's PE headers (DetectHost, VerifyImage; host.cpp is the portable part)"),
    ('src/hook/crash_win32.cpp', 'R8: the fault catcher - a vectored handler, MiniDumpWriteDump (crash_posix.cpp is its counterpart)'),
    ('src/hook/stackwatch_win32.cpp', "R8: the main thread's TEB and guard page (stackwatch_posix.cpp refuses)"),
    ('src/game/platform/game_window_win32.cpp', 'R6: the Win32 window path and the SDL window\'s HWND steps (game_window_other.cpp is its counterpart)'),
    ('src/game/platform/fmv_play_win32.cpp', 'R6m: the movie\'s GDI picture, and Fmv_WndProc and its pump on the Win32 window path (fmv_play.cpp refuses or stops elsewhere)'),
)
# Files of the based build alone (docs/based-image-design.md): each refuses any other build by an #error, and CMake
# adds it under BOF3X_BASED only (cmake/linux_target.cmake's target_sources, not cmake_list below). Every file is
# compiled with -DBOF3X_BASED (main: the based ELF's view), so these need nothing of their own; the list says why the
# Windows list's cmake_list never holds them.
BASED_ONLY = (
    ('src/common/window_room.cpp', 'WB3a: the room of ours, a bump allocator over the window (design 5.1)'),
    ('src/hook/exe_host_posix.cpp', "WD2-o: the ELF's start-up, the based image's alone since stage D's WD1-l"),
)
# Files the Windows list never holds that the Linux build adds (cmake_list below), each the Linux half of a
# WINDOWS_ONLY file or of a definition Windows makes in one (wave B, B1). Every one is compiled by this probe as any
# other file is (sources()); on Windows each compiles to nothing (#ifndef _WIN32; render_sdlgpu.cpp: BOF3X_SDLGPU)
# and no Windows list takes it.
LINUX_ONLY = (
    ('src/hook/exe_host_posix.cpp', "R3: the exe host's start-up as a Linux main (exe_host.cpp is Windows')"),
    ('src/hook/windows_only.cpp', "R2: the Windows-only watchers' entries, each a Fatal when its switch is set"),
    ('src/hook/exe_icon_sdl.cpp', "R3: the window icon through SDL3 (exe_icon.cpp is Windows': HICON and WIC)"),
    ('src/render/render_window_sdl.cpp', 'R9: SwapChainWindow and WindowClientSize over the SDL window'),
    ('src/render/render_sdlgpu.cpp', "the SDL GPU render backend (docs/sdl-gpu-round.md): in no Windows list; CMake's BOF3X_SDLGPU adds it there"),
)
# Files of the Android build alone (docs/android-round.md 8.4, seam 2): each refuses any other target by an #error,
# and only cmake/android_target.cmake's library takes it. sources() gives them for an Android target alone; neither
# the Windows list nor the Linux one (cmake_list below) holds them.
ANDROID_ONLY = (
    ('src/hook/android_start.cpp', "N1-so: SDL_main, the one-process start (the launcher's steps, then the game's)"),
)
# Files of the Direct3D 11 renderer alone (docs/sdl-gpu-s4-s5-round.md 5A; docs/android-round.md 1.3, seam 1): a
# build configured with -DBOF3X_D3D11=OFF leaves them out (--cmake-list ... --no-d3d11), and --no-d3d11 leaves them
# out of the probe. Every other file compiles in that build with BOF3X_D3D11=0 and no DXVK header.
D3D11_ONLY = (
    ('src/render/render_d3d11.cpp', 'the Direct3D 11 render backend: DXVK-native off Windows'),
    ('src/render/render_window_sdl.cpp', "R9: SwapChainWindow and WindowClientSize, render_d3d11.cpp's alone"),
)
# The headers DXVK-native stands in for: a file that fails on one of these first is compiled again with --dxvk.
DXVK_HEADERS = ('d3d11.h', 'dxgi.h', 'd3dcompiler.h', 'd3dcommon.h')
# DXVK-native's include/native/windows at v3.1.1: its stand-ins for Windows' own headers, which only its Direct3D
# headers may reach.
WINDOWS_STAND_INS = ('windows.h', 'windows_base.h', 'unknwn.h', 'objbase.h', 'ole2.h', 'oaidl.h', 'ocidl.h', 'rpc.h',
                     'rpcndr.h', 'poppack.h', 'pshpack4.h')
HEADER = ('# tools/linux_probe/linux_tree.py: the source files that do not compile for x86_64-linux-gnu, and why. '
          'File names and reasons only.\n#file\treason\terrors\n')
# Each target with a committed list: its file and the header --write gives it (the aarch64 one names the machine
# and the clang that wrote the rows: header_for below).
LISTS = {
    'x86_64-linux-gnu': LIST,
    'aarch64-linux-gnu': 'analysis/linux_tree_aarch64.tsv',
    'aarch64-linux-android26': 'analysis/linux_tree_android_aarch64.tsv',
    'arm64-apple-macos15': 'analysis/linux_tree_macos_arm64.tsv',
}
ANDROID_HEADER = ('# tools/linux_probe/linux_tree.py --target {target} --codegen: the source files that bionic or the '
                  "NDK's compiler refuse for {target} (the assembler reads each asm block), and why. File names and "
                  'reasons only (docs/android-round.md section 2, proof 4; the seams are its section 1.3).\n'
                  '# Written by --write: every row is the word of one run, {run}. No DXVK headers: Android has no '
                  'Direct3D 11 (seam 1), so a d3d11.h row is that seam.\n'
                  '#file\treason\terrors\n')
MACOS_HEADER = ('# tools/linux_probe/linux_tree.py --target {target} --codegen: the source files that do not compile '
                'for {target} (the assembler reads each asm block), and why. File names and reasons only '
                '(docs/macos-round.md section 1.3 and wave M0, M0-l).\n'
                '# Written by --write: every row is the word of one run, {run}. The view of a build with '
                'BOF3X_D3D11=OFF (seam 1): no DXVK header, the Direct3D 11 files left out.\n'
                '#file\treason\terrors\n')
AARCH64_HEADER = ('# tools/linux_probe/linux_tree.py --target aarch64-linux-gnu --codegen: the source files that do not '
                  'compile for aarch64-linux-gnu (the assembler reads each asm block), and why. File names and reasons '
                  'only (docs/arm64-linux-round.md 1.2).\n'
                  '# Written by --write: every row is the word of one run, {run}.\n'
                  '#file\treason\terrors\n')


def gen_headers(work):
    gen = os.path.join(work, 'gen')
    os.makedirs(os.path.join(gen, 'bof3'), exist_ok=True)
    run = lambda *a: subprocess.run([sys.executable, *a], check=True, cwd=ROOT, capture_output=True)
    run('tools/gen_symbols.py', '--toml', 'symbols.toml', '--out', os.path.join(gen, 'bof3', 'symbols.gen.h'),
        '--bind-out', os.path.join(gen, 'bof3', 'bind.gen.h'))
    run('tools/gen_rebase.py', '--pointers', 'recipes/exe-pointers.tsv', '--out', os.path.join(gen, 'bof3', 'rebase.gen.h'))
    # the launcher's suites (CMakeLists.txt bof3x_suites): its settings model and the start compile here since C7
    os.makedirs(os.path.join(gen, 'launcher'), exist_ok=True)
    run('tools/suites.py', 'gen', '--out', os.path.join(gen, 'launcher', 'suites.gen.h'))
    # CMake's configure_file of src/version.h.in (snapshot.cpp reads the tag): the numbers do not matter to a compile.
    with open(os.path.join(ROOT, 'src', 'version.h.in'), encoding='utf-8') as f:
        text = re.sub(r'@PROJECT_VERSION_(MAJOR|MINOR|PATCH)@', '0', f.read())
    text = text.replace('@PROJECT_VERSION@', '0.0.0').replace('@BOF3X_VERSION_TAG@', 'linux-probe')
    with open(os.path.join(gen, 'version.gen.h'), 'w', encoding='utf-8') as f:
        f.write(text)
    return gen


def sources():
    out = []
    windows_only = {f for f, _ in WINDOWS_ONLY} | (set() if android(TARGET) else {f for f, _ in ANDROID_ONLY})
    for d, _, fs in os.walk(os.path.join(ROOT, 'src')):
        for f in fs:
            rel = os.path.relpath(os.path.join(d, f), ROOT).replace('\\', '/')
            if f.endswith('.cpp') and not f.endswith('_fuzz.cpp') and not rel.startswith(SKIP) and rel not in windows_only:
                out.append(rel)
    return sorted(out)


def reason(errs):
    """One word for why a file fails: the first cause, in the order a port meets them."""
    for e in errs:
        m = re.search(r"'([\w./]+\.h)' file not found", e)
        if m:
            return m.group(1)
    if any('static assertion failed' in e for e in errs):
        return 'long'
    if any("'va_start' used in Win64 ABI function" in e for e in errs):
        return 'va_start'
    if any('constraint' in e or 'invalid instruction' in e or 'unrecognized instruction' in e
           or 'unknown register' in e or 'invalid operand' in e
           or 'relocations must be GOT relative' in e or 'fixup kind' in e for e in errs):   # Mach-O's assembler (seam 10)
        return 'asm'
    if any(': error: [api] ' in e for e in errs):   # compile_one's mark: declared at a later Android API alone
        return 'api'
    if any('use of undeclared identifier' in e for e in errs):
        return 'name'
    return 'type'


def dxvk_dirs(d):
    """The include folders of DXVK-native's headers under `d`: a source tree's include/native has windows/ and
    directx/ (the mingw-directx-headers submodule); an installed include/dxvk holds both flat."""
    split = [os.path.join(d, 'windows'), os.path.join(d, 'directx')]
    if all(os.path.isfile(os.path.join(x, h)) for x, h in zip(split, ('windows.h', 'd3d11.h'))):
        return split
    if os.path.isfile(os.path.join(d, 'windows.h')) and os.path.isfile(os.path.join(d, 'd3d11.h')):
        return [d]
    sys.exit(f'linux_tree: --dxvk {d}: neither windows/windows.h and directx/d3d11.h (the include/native of a source '
             'tree, with its directx submodule) nor windows.h and d3d11.h (an installed include/dxvk)')


TARGET = 'x86_64-linux-gnu'
CODEGEN = False
CLANG = 'clang++'
# Android: the NDK's root and the highest API its sysroot knows (meta/platforms.json), set by main().
NDK = None
API_MAX = None


def android(target):
    return '-linux-android' in target


def darwin(target):
    return '-apple-macos' in target


def find_ndk(given):
    """The NDK's root folder: --ndk, else the environment's NDK, else the highest $ANDROID_HOME/ndk/<version>.
    None found is a stop that names what to pass."""
    cands = [given] if given else [os.environ.get(v) for v in ('ANDROID_NDK_HOME', 'ANDROID_NDK_ROOT',
                                                              'ANDROID_NDK_LATEST_HOME')]
    if not given:
        for v in ('ANDROID_HOME', 'ANDROID_SDK_ROOT'):
            sdk = os.environ.get(v)
            if sdk and os.path.isdir(os.path.join(sdk, 'ndk')):
                vers = sorted(os.listdir(os.path.join(sdk, 'ndk')), key=lambda s: [int(x) if x.isdigit() else -1
                                                                                  for x in s.split('.')])
                cands += [os.path.join(sdk, 'ndk', x) for x in reversed(vers)]
    for c in cands:
        if c and os.path.isfile(os.path.join(c, 'meta', 'platforms.json')):
            return c
    sys.exit(f'linux_tree: --target {TARGET} needs the NDK: pass --ndk DIR or --clang (the NDK\'s clang++), or set '
             'ANDROID_NDK_HOME or ANDROID_HOME' + (f' ({given} has no meta/platforms.json)' if given else ''))


def ndk_clang(ndk):
    """The NDK's own clang++ under toolchains/llvm/prebuilt/<host>/bin: it knows its sysroot (bionic, libc++)."""
    exe = 'clang++.exe' if os.name == 'nt' else 'clang++'
    found = sorted(glob.glob(os.path.join(ndk, 'toolchains', 'llvm', 'prebuilt', '*', 'bin', exe)))
    if not found:
        sys.exit(f'linux_tree: no {exe} under {ndk}/toolchains/llvm/prebuilt/*/bin')
    return found[0]
# A target that is not x86: one calling rule (`__cdecl` empty, no ms_abi), and the two flags of X0-f
# (docs/x87-yield-round.md 8.2): without them ARM64 fuses `a*b+c` (clang's default -ffp-contract=on emits fmadd)
# and reads a plain `char` as unsigned, which the code written for x86 does not expect.
NOT_X86 = ['-D__cdecl=', '-ffp-contract=off', '-fsigned-char']


def clang(f, flags, target=None):
    target = target or TARGET
    x86 = target.startswith(('x86_64', 'i386', 'i686'))
    mode = ['-c', '-O0', '-o', os.devnull] if CODEGEN else ['-fsyntax-only']
    r = subprocess.run([CLANG, '--target=' + target, '-std=c++20', *mode, '-ferror-limit=0', '-w',
                        '-fdeclspec', *(['-D__cdecl=__attribute__((ms_abi))'] if x86 else NOT_X86), '-D__stdcall=',
                        *flags, f],
                       capture_output=True, text=True, cwd=ROOT)
    errs = [l for l in r.stderr.splitlines() if ': error: ' in l or ': fatal error: ' in l]
    if r.returncode and not errs:
        errs = ['fatal error: ' + (r.stderr.strip().splitlines() or ['clang++ failed'])[-1]]
    return r, errs


def windows_leak(f, tree, dirs):
    """A header of DXVK's windows folder (WINDOWS_STAND_INS) that a file outside DXVK's folders includes, from
    clang's -H tree: the includer and the header, or None."""
    norm = lambda p: os.path.normcase(os.path.normpath(os.path.join(ROOT, p)))
    roots = [norm(x) + os.sep for x in dirs]
    inside = lambda p: any(norm(p).startswith(r) for r in roots)
    stack = [f]
    for line in tree.splitlines():
        m = re.match(r'^([.]+) (.+)$', line)
        if not m:
            continue
        depth, path = len(m.group(1)), m.group(2).strip()
        del stack[depth:]
        parent = stack[-1] if stack else f
        if os.path.basename(path) in WINDOWS_STAND_INS and inside(path) and not inside(parent):
            return parent, os.path.basename(path)
        stack.append(path)
    return None


def compile_one(args):
    f, flags, dxvk = args
    r, errs = clang(f, flags)
    if errs and API_MAX and reason(errs) == 'name':
        # Android: a name bionic declares only at a later API (`__INTRODUCED_IN`) is undeclared below it. When every
        # undeclared name of the file is declared at the NDK's highest API, the reason is `api`, not `name`.
        undeclared = lambda es: {m.group(1) for e in es for m in [re.search(r"undeclared identifier '(\w+)'", e)] if m}
        here = undeclared(errs)
        _, later = clang(f, flags, re.sub(r'android\d+$', f'android{API_MAX}', TARGET))
        if here and not (here & undeclared(later)):
            errs = [e.replace(': error: ', ': error: [api] ', 1) for e in errs]
    if errs and dxvk and reason(errs) in DXVK_HEADERS:
        r, errs = clang(f, flags + [x for d in dxvk for x in ('-I', d)] + ['-H'])
        leak = windows_leak(f, r.stderr, dxvk)
        if leak:   # DXVK's windows.h answered the file's own include: the file still needs the seam
            errs = [f"{leak[0]}: fatal error: '{leak[1]}' file not found (DXVK-native's own stood in for it)"] + errs
    return f, errs


def read_list():
    path = os.path.join(ROOT, LIST)
    if not os.path.exists(path):
        return {}
    rows = [l.rstrip('\n').split('\t') for l in open(path, encoding='utf-8') if l.strip() and not l.startswith('#')]
    return {r[0]: r[1] for r in rows}


def read_counts():
    """The error count of each row of LIST, as written (a string)."""
    path = os.path.join(ROOT, LIST)
    if not os.path.exists(path):
        return {}
    rows = [l.rstrip('\n').split('\t') for l in open(path, encoding='utf-8') if l.strip() and not l.startswith('#')]
    return {r[0]: (r[2] if len(r) > 2 else None) for r in rows}


def cmake_list(src, out, no_d3d11=False):
    """The Linux build's source list from a Windows one (cmake/linux_target.cmake runs this at configure time, so
    the build and this probe read one table: WINDOWS_ONLY and SKIP above). `src` holds the 64-bit Windows list, one
    path per line, in link order; `out` gets a CMake file that sets BOF3X_LINUX_SOURCES. A resource script, a fuzz
    file, a file under SKIP and a WINDOWS_ONLY file leave the list; a `<x>_win32.cpp` that leaves is replaced, in its
    place, by `<x>_posix.cpp` or `<x>_other.cpp` when one exists and the list does not hold it already (a file with
    neither has its Linux half in `<x>.cpp`, under #ifndef _WIN32). Every file of the result is one this probe
    compiles (sources()): the build cannot take a file the probe does not check. `no_d3d11` (the build configured
    with -DBOF3X_D3D11=OFF) leaves D3D11_ONLY's files out as well."""
    windows_only = {f for f, _ in WINDOWS_ONLY} | ({f for f, _ in D3D11_ONLY} if no_d3d11 else set())
    paths = [l.strip().replace('\\', '/') for l in open(src, encoding='utf-8') if l.strip()]
    paths = [os.path.relpath(os.path.join(ROOT, p), ROOT).replace('\\', '/') if os.path.isabs(p) else p for p in paths]
    have, out_list, dropped, dropped_linux = set(paths), [], [], []
    for p in paths:
        if (p.endswith('.rc') or p.endswith('_fuzz.cpp') or p.startswith(SKIP) or p in windows_only):
            dropped.append(p)
            m = re.match(r'^(.*)_win32\.cpp$', p)
            if m:
                for alt in (m.group(1) + '_posix.cpp', m.group(1) + '_other.cpp'):
                    if os.path.isfile(os.path.join(ROOT, alt)) and alt not in have:
                        out_list.append(alt)
                        have.add(alt)
                        break
            continue
        out_list.append(p)
    for p, _ in LINUX_ONLY:
        if p in have:
            sys.exit(f'linux_tree --cmake-list: {p} is in LINUX_ONLY and in the Windows list as well')
        if p in windows_only:   # a D3D11_ONLY file under no_d3d11
            dropped_linux.append(p)
            continue
        out_list.append(p)
        have.add(p)
    probed = set(sources())
    unprobed = [p for p in out_list if p not in probed]
    if unprobed:
        sys.exit('linux_tree --cmake-list: the Linux list would hold files this probe does not compile: '
                 + ', '.join(unprobed))
    with open(out, 'w', encoding='utf-8', newline='\n') as o:
        o.write('# Written by tools/linux_probe/linux_tree.py --cmake-list at configure time: do not edit.\n')
        o.write('# Left out: ' + ' '.join(dropped + dropped_linux) + '\n')
        o.write('set(BOF3X_LINUX_SOURCES\n' + ''.join(f'  {p}\n' for p in out_list) + ')\n')
    print(f'linux_tree --cmake-list: {len(out_list)} files for Linux, {len(dropped)} of the Windows list left out'
          + (f', and {len(dropped_linux)} of LINUX_ONLY (no Direct3D 11)' if no_d3d11 else ''))
    return 0


def header_for(sysroot):
    """The header --write gives the list of TARGET: x86-64's is fixed (HEADER); aarch64's and Android's name the run."""
    if TARGET not in ('aarch64-linux-gnu',) and not android(TARGET) and not darwin(TARGET):
        return HEADER
    r = subprocess.run([CLANG, '--version'], capture_output=True, text=True)
    version = (r.stdout.strip().splitlines() or ['clang++ (version not read)'])[0]
    if android(TARGET):
        rev = 'NDK (version not read)'
        props = os.path.join(NDK, 'source.properties') if NDK else None
        if props and os.path.isfile(props):
            kv = dict(l.split(' = ', 1) for l in open(props, encoding='utf-8').read().splitlines() if ' = ' in l)
            rev = f"NDK {kv.get('Pkg.ReleaseName', '?')} ({kv.get('Pkg.Revision', '?')})"
        return ANDROID_HEADER.format(target=TARGET, run=f'{rev}: {version}, on an {platform.machine()} machine')
    if darwin(TARGET):
        sdk = subprocess.run(['xcrun', '--show-sdk-version'], capture_output=True, text=True).stdout.strip() or '?'
        return MACOS_HEADER.format(target=TARGET, run=f'{version}, SDK {sdk}, on an {platform.machine()} '
                                   f'{platform.system()} {platform.mac_ver()[0]} machine')
    run = (f'{version}, on an {platform.machine()} machine, '
           + ('--sysroot given' if sysroot else 'its own headers (no --sysroot)'))
    return AARCH64_HEADER.format(run=run)


def main():
    global TARGET, CODEGEN, LIST, CLANG, NDK, API_MAX
    if len(sys.argv) in (4, 5) and sys.argv[1] == '--cmake-list':
        if len(sys.argv) == 5 and sys.argv[4] != '--no-d3d11':
            sys.exit(f'linux_tree --cmake-list IN OUT [--no-d3d11]: {sys.argv[4]} is not --no-d3d11')
        return cmake_list(sys.argv[2], sys.argv[3], no_d3d11=len(sys.argv) == 5)
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--sysroot')
    ap.add_argument('--sdl')
    ap.add_argument('--dxvk')
    ap.add_argument('--rl-ach')
    ap.add_argument('--imgui')
    ap.add_argument('--work')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 4)
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--target', default=TARGET)
    ap.add_argument('--codegen', action='store_true')
    ap.add_argument('--clang', default=None)
    ap.add_argument('--ndk', default=None)
    ap.add_argument('--no-d3d11', action='store_true')
    a = ap.parse_args()
    if a.no_d3d11 and a.write:
        sys.exit('linux_tree: --write and --no-d3d11: the committed lists are the default build\'s (Direct3D 11 in)')
    if a.no_d3d11 and a.dxvk:
        sys.exit('linux_tree: --no-d3d11 compiles with no DXVK header; --dxvk contradicts it')
    if a.target not in LISTS and (a.write or a.check):
        sys.exit(f'linux_tree: --write and --check read and write a target\'s own list ({", ".join(LISTS)}); '
                 f'there is none for --target {a.target}')
    if (a.target == 'aarch64-linux-gnu' or android(a.target) or darwin(a.target)) and a.write and not a.codegen:
        sys.exit(f'linux_tree: --write for {a.target} needs --codegen: -fsyntax-only does not run the assembler '
                 'and would drop the asm rows')
    TARGET, CODEGEN, LIST = a.target, a.codegen, LISTS.get(a.target, LIST)
    if android(TARGET):
        if a.dxvk:
            sys.exit('linux_tree: --dxvk is refused for an Android target: DXVK has no Android target (seam 1 of '
                     'docs/android-round.md 1.3), so a file that includes d3d11.h fails on it there')
        if a.sysroot:
            sys.exit("linux_tree: --sysroot is refused for an Android target: the NDK's clang++ brings its own "
                     '(bionic and libc++)')
        if a.clang:
            CLANG = a.clang
            # the NDK's root, four folders above its clang++ (toolchains/llvm/prebuilt/<host>/bin)
            root = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(a.clang)), *(['..'] * 4)))
            NDK = a.ndk or (root if os.path.isfile(os.path.join(root, 'meta', 'platforms.json')) else None)
            if not NDK:
                sys.exit(f'linux_tree: --clang {a.clang} is not under an NDK (no meta/platforms.json four folders '
                         'up): pass --ndk DIR as well')
        else:
            NDK = find_ndk(a.ndk)
            CLANG = ndk_clang(NDK)
        import json
        API_MAX = json.load(open(os.path.join(NDK, 'meta', 'platforms.json'), encoding='utf-8'))['max']
    elif a.clang:
        CLANG = a.clang
    if darwin(TARGET):
        if a.dxvk or a.sysroot:
            sys.exit('linux_tree: --dxvk and --sysroot are refused for a macOS target: the Mac build has no Direct3D 11 '
                     '(seam 1), and Apple\'s clang++ finds its SDK by itself')
        a.no_d3d11 = True   # the Mac build's view (BOF3X_D3D11=OFF), the list's too
    if a.ndk and not android(TARGET):
        sys.exit(f'linux_tree: --ndk is for an Android target; --target is {TARGET}')
    where = 'Linux' if TARGET == 'x86_64-linux-gnu' else TARGET

    work = a.work or tempfile.mkdtemp(prefix='linux_tree_')
    sdl = a.sdl or next(iter(sorted(glob.glob(os.path.join(ROOT, 'build*', '_deps', 'sdl3-src', 'include')))), None)
    # The based ELF's view: the only Linux ELF since stage D (docs/wide-image-stage-d.md, WD1-l; cmake/linux_target.cmake
    # refuses BOF3X_BASED OFF), so every file is compiled with BOF3X_BASED, as the bof3x target's are. The narrow ELF's
    # view (BOF3X_BASED for BASED_ONLY files alone) went with it (WD2-t). The libraries compiled without it (bof3x_os,
    # bof3x_media, the launcher's sources) test no BOF3X_BASED in any #if, so the one flag reads them as their build does.
    flags = ['-I', 'src', '-I', 'third_party', '-I', gen_headers(work), '-DBOF3X_BASED=1']
    if sdl:
        flags += ['-I', sdl]
        rev = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(sdl))), '_deps', 'sdl3-build', 'include-revision')
        if os.path.isdir(rev):
            flags += ['-I', rev]
    # The achievements SDK's one header (src/game/achievements/achievements.cpp; docs/achievements-recomp.md).
    rl_ach = a.rl_ach or next(iter(sorted(glob.glob(os.path.join(ROOT, 'build*', '_deps', 'rl_achievements-src', 'sdk', 'include')))), None)
    if rl_ach:
        flags += ['-I', rl_ach]
    # stb_truetype's header, in Dear ImGui's tree (src/render/text_face.cpp; cmake/overlay_text.cmake).
    imgui = a.imgui or next(iter(sorted(glob.glob(os.path.join(ROOT, 'build*', '_deps', 'imgui-src')))), None)
    if imgui:
        flags += ['-I', imgui]
    if a.sysroot:
        flags.append('--sysroot=' + a.sysroot)
    dxvk_root = a.dxvk or next(iter(sorted(glob.glob(os.path.join(ROOT, 'build*', '_deps', 'dxvk-src', 'include', 'native')))), None)
    dxvk = dxvk_dirs(dxvk_root) if dxvk_root and not android(TARGET) else None   # Android: none (seam 1)
    d3d11_only = {f for f, _ in D3D11_ONLY}
    if a.no_d3d11:   # the build with -DBOF3X_D3D11=OFF: its files, its define, no DXVK header
        dxvk = None
        flags.append('-DBOF3X_D3D11=0')

    files = [f for f in sources() if not (a.no_d3d11 and f in d3d11_only)]
    gone = [f for f in d3d11_only if not os.path.isfile(os.path.join(ROOT, f))]
    if gone:
        sys.exit('linux_tree: D3D11_ONLY names a file that does not exist: ' + ', '.join(gone))
    gone = [f for f, _ in WINDOWS_ONLY if not os.path.isfile(os.path.join(ROOT, f))]
    if gone:
        sys.exit('linux_tree: WINDOWS_ONLY names a file that does not exist: ' + ', '.join(gone))
    gone = [f for f, _ in LINUX_ONLY if not os.path.isfile(os.path.join(ROOT, f))]
    if gone:
        sys.exit('linux_tree: LINUX_ONLY names a file that does not exist: ' + ', '.join(gone))
    gone = [f for f, _ in ANDROID_ONLY if not os.path.isfile(os.path.join(ROOT, f))]
    if gone:
        sys.exit('linux_tree: ANDROID_ONLY names a file that does not exist: ' + ', '.join(gone))
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        res = dict(ex.map(compile_one, [(f, flags, dxvk) for f in files]))
    bad = {f: (reason(e), len(e)) for f, e in res.items() if e}
    if len(bad) == len(files):
        sys.exit(f'linux_tree: no file compiled; {CLANG} does not find the C++ headers ('
                 + ('the NDK\'s sysroot' if android(TARGET) else 'a Mac\'s SDK: run it on a Mac' if darwin(TARGET)
                    else 'pass --sysroot') + '), or is absent')
    why = collections.Counter(r for r, _ in bad.values())
    print(f'linux_tree: {len(files)} files, {len(files) - len(bad)} compile for {TARGET}{" (codegen)" if CODEGEN else ""}, {len(bad)} do not; '
          f'{len(WINDOWS_ONLY)} Windows-only files left out'
          + (' (no SDL3 headers found: files that include them fail on that)' if not sdl else '')
          + (' (--no-d3d11: no DXVK header, BOF3X_D3D11=0, ' + str(len(d3d11_only)) + ' D3D11_ONLY files left out)'
             if a.no_d3d11 else
             ' (no DXVK-native headers: Android has no Direct3D 11, seam 1)' if android(TARGET) else
             ' (no DXVK-native headers found: files that include d3d11.h fail on that; --dxvk)' if not dxvk else ''))
    for k, v in why.most_common():
        print(f'  {v:4d}  {k}')
    print(f'linux_tree: {len(WINDOWS_ONLY)} files are Windows-only by design and not compiled (WINDOWS_ONLY)')

    if a.write:
        with open(os.path.join(ROOT, LIST), 'w', encoding='utf-8', newline='\n') as o:
            o.write(header_for(a.sysroot))
            for f in sorted(bad):
                o.write(f'{f}\t{bad[f][0]}\t{bad[f][1]}\n')
        print(f'linux_tree: wrote {LIST}')
        return 0
    if a.check:
        windows_only = {f for f, _ in WINDOWS_ONLY} | (d3d11_only if a.no_d3d11 else set())
        listed ={f: r for f, r in read_list().items() if f not in windows_only}   # not compiled: a row of one says nothing
        new = sorted(f for f in bad if f not in listed)
        fixed = sorted(f for f in listed if f not in bad)
        unread = []
        if TARGET != 'x86_64-linux-gnu':
            # -fsyntax-only does not run the assembler: an `asm` row it passes is not read, not fixed
            unread = [f for f in fixed if listed[f] == 'asm' and not CODEGEN]
            fixed = [f for f in fixed if f not in unread]
        for f in new:
            print(f'{f}: does not compile for {where} ({bad[f][0]}) and is not in {LIST}')
            for e in res[f][:3]:
                print('    ' + e)
        for f in fixed:
            print(f'{f}: listed in {LIST} but compiles for {where} now: remove the row (--write)')
        if TARGET != 'x86_64-linux-gnu':
            for f in unread:
                print(f'{f}: listed in {LIST} as asm; not read: -fsyntax-only does not run the assembler (--codegen)')
            counts = read_counts()
            for f in sorted(set(bad) & set(listed)):
                if (bad[f][0], str(bad[f][1])) != (listed[f], counts.get(f)):
                    print(f'{f}: still fails; listed {listed[f]} {counts.get(f)}, now {bad[f][0]} {bad[f][1]} '
                          '(not a failure of the check)')
        if new or fixed:
            return 1
        print(f'linux_tree --check: ok ({len(bad)} files wait'
              + (f'; {len(unread)} asm rows not read without --codegen' if unread else '') + ')')
        return 0
    for f in sorted(bad):
        print(f'{f}\t{bad[f][0]}\t{bad[f][1]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
