"""What a setup can take from the previous cache instead of making again, and
what a release's tools would make differently (IDEAS I42, docs/install-sources.md
section 5; HANDOFF item 11, docs/install-staleness.md).

Each piece of the cache - a step: the base chunks, base/exe, base/bgm, base/snd,
each loc/<tag>, each opt/ layer, the manifest, the movie, the game folder - is
built inside a `Step`, which MEASURES what the step reads and keeps it in
<cache>/build-keys/<step>.json:

  code     every function of tools/ that ran during the step, by file and
           qualified name, with a digest of its compiled body (no line
           numbers, so an edit elsewhere in the file does not count).
           Measured with sys.monitoring's PY_START, each function once
           (DISABLE after its first call), so it costs next to nothing.
  globals  the module-level values of tools/ those functions name (a table
           like psp_exe.TWINS, a constant): every data-like global of a
           loaded tools module whose name a recorded function's code names,
           its value digested with the modules loaded anew (so a memo's
           contents, filled during the build, never count).
  data     every file of the release's data (SHIPPED_DATA: recipes/,
           fixtures/, ...) the step opened, with its sha256 - by an audit hook.
  inputs   what the caller says the step draws on: the source discs, the
           player's ffmpeg, digests of earlier steps' output.
  python   the interpreter's version.

A tool a step runs (loc_build.py) runs in this process (run_tool, which a
setup uses where it once started a child Python) and records into the same
step: the step names a file in BOF3X_STEP_RECORD, and the run's import of
this module starts the run's record, appended to that file at the run's end.

What a memo carries from one step to the next would be read without being
measured, so every step starts with the memos of tools/ emptied: each
functools.lru_cache, and the module-level memos in MEMOS. `python
tools/build_reuse.py lint` finds a module-level global the setup's tools
write at run time that MEMOS does not list (tools/importer.py check runs it).

A step's record HOLDS when the python and the inputs are the same and every
function, global and data file it lists still digests the same. Then setup
takes the previous cache's piece instead of building it (`Step.previous`), and
`importer.py stale` reports it fresh for this release. A function the step did
not run cannot change what it made unless a function it did run changed to
call it - which that function's own digest catches.

Nothing installs or walks build-keys/."""
import ast
import hashlib
import json
import os
import re
import sys

_TOOLS = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(_TOOLS)


def _under_root(path):
    try:
        root = os.path.normcase(_ROOT)
        return os.path.commonpath([os.path.normcase(os.path.abspath(path)), root]) == root
    except ValueError:   # another drive
        return False
_ROOT = os.path.dirname(_TOOLS)

KEYS_DIR = "build-keys"
RECORD_ENV = "BOF3X_STEP_RECORD"
FORMAT = 1                      # build-keys/<step>.json's shape; another number never holds

# What the tools read relative to ROOT (tools/make_release.py ships these as
# runtime data; measured 2026-10-15 by an audit hook on every open() under ROOT
# during setups, docs/install-sources.md section 6). Directories whole.
# data/furigana: the reading-row builder's character table and readings
# (tools/ruby_build.py), read by setup's second-language and mod steps since
# the reading-row round; listed 2026-10-25 when those steps were measured.
# src/hook/code_names.h: tools/mods.py reads its behaviours block as the
# release's behaviours, the list the game and the launcher are built with
# (docs/mods.md 11; listed 2026-11-12).
SHIPPED_DATA = ["fixtures.toml", "fixtures", "recipes", "symbols.toml", "tables.toml", "exe_maps",
                "src/hook/exe_own.cpp", "src/hook/code_names.h", "data/furigana", "data/mods"]

# The module-level memos of the setup's tools, emptied at each step's start:
# (module, global, its empty value). `lint` finds one missing.
MEMOS = [("cache_inventory", "_psp_table", None), ("exe_tables", "_PC_POINTER_BYTES", dict),
         ("exe_tables", "_RELOCATED", dict), ("psp_exe", "_BASE_IMAGE", dict),
         ("psp_standins", "_table", None), ("record_sizes", "_cache", dict), ("record_sizes", "_parsed", dict),
         ("region_diff", "_CODE_MEMO", dict), ("vag", "_CACHE", dict)]
# Run-time-written globals of tools that are no memo of a build step: loc_build.py
# is loaded anew for each run a step makes of it (run_tool); the others are not the setup's
# (mem_dump's _move is the open game process's image move, proc_image.py;
# move_funcs's _eol is the checkout's line ending, the source mover's;
# linux_run's _mount_root is WSL's drive mount, read once for a harness run;
# width_census's _door_cache is the census's own per-run reading of which
# files define the based image's doors, docs/wide-image-stage-b.md wave 0;
# x87_blocks's _TEXT, _CODE, _FNS and _SYMS are the x87 map's own per-run
# reading of the sources and symbols.toml, docs/x87-yield-round.md X0-m;
# ledge_replay's tables are one run's reading of the exe it is given,
# docs/angel-tower-ledge.md 4).
LINT_EXEMPT = {"loc_build", "attract_run", "band_rows", "close_probe", "input_run", "magic_rows", "scenario_rows",
               "statehash", "build_reuse", "data_census", "quicksave_check", "quicksave_census", "quicksave_frames",
               "mem_dump", "move_funcs", "linux_run", "fnptr_census", "width_census",
               "x87_blocks", "ledge_replay"}

_MON_ID = 4                     # a sys.monitoring tool id no debugger, coverage or profiler takes
_CO_FUNCTION = 0x0001 | 0x0002  # CO_OPTIMIZED | CO_NEWLOCALS: a function's body, not a module's or class's


def _rel(path):
    """`path` relative to ROOT with forward slashes, or None outside it."""
    try:
        r = os.path.relpath(os.path.abspath(path), _ROOT)
    except (TypeError, ValueError):     # another drive, or not a path
        return None
    if r == ".." or r.startswith(".." + os.sep):
        return None
    return r.replace(os.sep, "/")


def _is_data(rel):
    return any(rel == d or rel.startswith(d + "/") for d in SHIPPED_DATA)


def _sha_file(path):
    with open(path, "rb") as fh:
        return hashlib.sha256(fh.read()).hexdigest()


# ---------------------------------------------------------------- code digests

def _code_digest(co, h=None):
    """A code object's behaviour without its position: bytecode, names,
    constants (a nested function by its qualified name - it has a record of
    its own if it ran; other nested code by its contents), flags and argument
    shape, the exception table."""
    top = h is None
    h = h or hashlib.sha256()
    for part in (co.co_code, co.co_exceptiontable):
        h.update(len(part).to_bytes(4, "little") + part)
    h.update(repr((co.co_names, co.co_varnames, co.co_freevars, co.co_cellvars, co.co_argcount,
                   co.co_posonlyargcount, co.co_kwonlyargcount, co.co_flags)).encode())
    for c in co.co_consts:
        if hasattr(c, "co_code"):
            if c.co_flags & _CO_FUNCTION:
                h.update(b"fn:" + c.co_qualname.encode())
            else:
                h.update(b"code:")
                _code_digest(c, h)
        else:
            h.update(b"k:" + repr((type(c).__name__, c)).encode())
    return h.hexdigest() if top else None


def _names(co):
    """Every name a code object's own code (and its non-function nested code) uses."""
    out = set(co.co_names)
    for c in co.co_consts:
        if hasattr(c, "co_code") and not c.co_flags & _CO_FUNCTION:
            out |= _names(c)
    return out


_file_cache = {}


def _file_code(rel):
    """{qualname: [(digest, names)]} for every function in ROOT/rel; None when
    the file is gone or does not compile."""
    if rel not in _file_cache:
        try:
            with open(os.path.join(_ROOT, rel), "rb") as fh:
                mod = compile(fh.read(), rel, "exec", dont_inherit=True)
        except (OSError, SyntaxError, ValueError):
            _file_cache[rel] = None
            return None
        out, todo = {}, [mod]
        while todo:
            co = todo.pop()
            for c in co.co_consts:
                if hasattr(c, "co_code"):
                    if c.co_flags & _CO_FUNCTION:
                        out.setdefault(c.co_qualname, []).append((_code_digest(c), _names(c)))
                    todo.append(c)
        _file_cache[rel] = out
    return _file_cache[rel]


# ---------------------------------------------------------------- global values

def _canon(v, depth=0):
    """A data-like value as a canonical, hashable text; None for anything else
    (a function, a class, a module, an open file)."""
    if depth > 50:
        return None
    if isinstance(v, str) and os.path.isabs(v) and _under_root(v):
        # A path under the release (ROOT, RECIPE, ...) by its place in it, so a
        # moved or renamed install is not every piece changed; the files it
        # names are measured as data.
        return repr(("path", os.path.relpath(os.path.abspath(v), _ROOT).replace(os.sep, "/")))
    if v is None or isinstance(v, (bool, int, float, complex, str, bytes)):
        return repr((type(v).__name__, v))
    if isinstance(v, re.Pattern):
        return repr(("re", v.pattern, v.flags))
    if isinstance(v, (list, tuple)):
        parts = [_canon(x, depth + 1) for x in v]
        return None if None in parts else "%s[%s]" % (type(v).__name__, ",".join(parts))
    if isinstance(v, (set, frozenset)):
        parts = [_canon(x, depth + 1) for x in v]
        return None if None in parts else "set[%s]" % ",".join(sorted(parts))
    if isinstance(v, dict):
        parts = [(_canon(k, depth + 1), _canon(x, depth + 1)) for k, x in v.items()]
        if any(a is None or b is None for a, b in parts):
            return None
        return "dict{%s}" % ",".join("%s:%s" % p for p in sorted(parts))
    return None


def _globals_here(wanted):
    """{module: {name: digest}} for the data-like globals named, as the
    modules now loaded give them (_globals loads them anew first). A module
    that will not import, or a name that is no longer there or not
    data-like, gets "gone"."""
    sys.path.insert(0, _TOOLS)
    out = {}
    for mod, names in wanted.items():
        try:
            m = __import__(mod)
        except Exception:
            out[mod] = {n: "gone" for n in names}
            continue
        row = out.setdefault(mod, {})
        for n in names:
            c = _canon(getattr(m, n)) if hasattr(m, n) else None
            row[n] = hashlib.sha256(c.encode()).hexdigest() if c is not None else "gone"
    return out


_globals_memo = {}      # (module, name): digest - a module's source does not change during a run


def _globals(wanted):
    """_globals_here with every tools module loaded anew (_globals_fresh): the
    values as the modules define them, not as a build has filled them. Each
    value is asked for once per run: a setup judges and records some forty
    steps, and each new load of the modules costs about half a second."""
    if not wanted:
        return {}
    missing = {m: [n for n in names if (m, n) not in _globals_memo] for m, names in wanted.items()}
    missing = {m: names for m, names in missing.items() if names}
    if missing:
        for m, row in _globals_fresh(missing).items():
            for n, h in row.items():
                _globals_memo[(m, n)] = h
    return {m: {n: _globals_memo[(m, n)] for n in names} for m, names in wanted.items()}


# ---------------------------------------------------------------- one process
#
# A setup runs every tool in its own process, on every system (the Android
# install round, docs/android-install-round.md 8.3: an app has no Python
# program to start). What a child Python gave, the two functions below give
# in this interpreter: tools modules as a new interpreter has them (each one
# loaded taken out of sys.modules for the run, loaded anew by it, and the
# first ones put back after), sys.argv, sys.path, os.environ, the working
# folder and the three streams saved and put back, the output captured, an
# exit code and stderr text as the child's, and a run's record kept the way
# the child kept it. Nothing here uses a file descriptor of the process.

def _tools_name(path):
    """The module name of a top-level tools/*.py, or None."""
    rel = _rel(path) if path else None
    if rel and rel.startswith("tools/") and rel.endswith(".py") and "/" not in rel[6:]:
        return rel[6:-3]
    return None


def _tool_keys():
    """The sys.modules keys whose module is a top-level tools/*.py, but __main__."""
    return [k for k, m in list(sys.modules.items()) if k != "__main__" and _tools_name(getattr(m, "__file__", None))]


class _Clean:
    """The process as a new interpreter would start a tool: every loaded tools
    module out of sys.modules (put back at the end, and those the block loaded
    dropped), `environ` as the environment, the streams StringIOs; sys.argv,
    sys.path, the environment, the working folder and the streams put back at
    the end, whatever the block raised. `loaded` is then the tools modules the
    block left loaded, by name, as _loaded_tools gives them."""

    def __init__(self, environ):
        self.environ = environ
        self.out, self.err = None, None
        self.loaded = set()

    def __enter__(self):
        import io
        self.stash = {k: sys.modules.pop(k) for k in _tool_keys()}
        self.path, self.argv = list(sys.path), list(sys.argv)
        self.saved_env = dict(os.environ)
        self.streams = (sys.stdin, sys.stdout, sys.stderr)
        self.cwd = os.getcwd()
        if self.environ != self.saved_env:
            os.environ.clear()
            os.environ.update(self.environ)
        self.out, self.err = io.StringIO(), io.StringIO()
        sys.stdin, sys.stdout, sys.stderr = io.StringIO(), self.out, self.err
        return self

    def __exit__(self, *exc):
        sys.stdin, sys.stdout, sys.stderr = self.streams
        self.loaded = {_tools_name(sys.modules[k].__file__) for k in _tool_keys()}
        for k in _tool_keys():
            del sys.modules[k]
        sys.modules.update(self.stash)
        self.stash = None
        sys.path[:] = self.path
        sys.argv[:] = self.argv
        if dict(os.environ) != self.saved_env:
            os.environ.clear()
            os.environ.update(self.saved_env)
        if os.getcwd() != self.cwd:
            os.chdir(self.cwd)
        return False


class _Paused:
    """The step's recorder off for the block (what runs in it is not the
    step's own code), and on again after with what it had recorded."""

    def __enter__(self):
        self.was = _rec.on
        if self.was:
            self.code, self.data, _ = _rec.stop()
        return self

    def __exit__(self, *exc):
        if self.was:
            _rec.start()
            _rec.code |= self.code
            _rec.data |= self.data
        return False


def _globals_fresh(wanted):
    """_globals_here as `build_reuse.py globals` gave it in a child Python:
    every tools module (this one too) loaded anew, the step's runs (_Runs) not
    named, the step's recorder off."""
    import gc
    import traceback
    env = dict(os.environ)
    env.pop(RECORD_ENV, None)
    got = None
    try:
        with _Paused(), _Clean(env) as box:
            try:
                got = _globals_here(wanted)
            except KeyboardInterrupt:
                raise
            except BaseException:     # a module's import that ends the interpreter (SystemExit)
                traceback.print_exc(file=sys.stderr)
    finally:
        gc.collect()
    if got is None:
        raise RuntimeError("build_reuse globals failed:\n%s%s" % (box.out.getvalue(), box.err.getvalue()))
    return got


class ToolRun:
    """What a tool's run gave: returncode, stdout, stderr (text)."""

    def __init__(self, returncode, stdout, stderr):
        self.returncode, self.stdout, self.stderr = returncode, stdout, stderr


class _RecordFromImport:
    """A sys.meta_path finder for one run_tool run. The run's first `import
    build_reuse` gets this module back (a process has one recorder and one
    audit hook) and, as this module's import did in a child Python a step
    started, starts the run's record when the environment names a step's
    runs (_Runs): what ran before that import is not the run's record."""

    def __init__(self, me):
        self.me, self.path = me, None

    def find_spec(self, name, path=None, target=None):
        if name != "build_reuse":
            return None
        import importlib.util
        return importlib.util.spec_from_loader(name, self)

    def create_module(self, spec):
        return None

    def exec_module(self, module):
        sys.modules["build_reuse"] = self.me     # the import machinery returns what is in sys.modules
        name = os.environ.get(RECORD_ENV)
        if name in _runs.held and self.path is None:
            self.path = name
            _rec.start()


def _exit_code(e, err):
    """A child Python's exit code for SystemExit `e`, and its stderr text into `err`."""
    if e.code is None:
        return 0
    if isinstance(e.code, int):
        return e.code
    print(e.code, file=err)
    return 1


def _child_traceback(e, script):
    """The traceback a child Python running `script` prints for `e`: from the
    script's own first frame, without the frames that ran it here."""
    import traceback
    tb, want = e.__traceback__, os.path.normcase(os.path.abspath(script))
    while tb is not None and os.path.normcase(os.path.abspath(tb.tb_frame.f_code.co_filename)) != want:
        tb = tb.tb_next
    return "".join(traceback.format_exception(type(e), e, tb))


def run_tool(script, argv, env=None):
    """`python script argv...` as a child Python ran it, with its stdout and
    stderr captured (`env`: its environment, else this process's), in this
    process (the section's head). Returns a ToolRun: the exit code and the
    two texts as the child gave them - a SystemExit's code, or its text on
    stderr and 1; an uncaught exception's traceback on stderr and 1.
    KeyboardInterrupt is not caught.

    When the environment names a step's runs (BOF3X_STEP_RECORD: a Step's,
    or a ChildStep's env(); _Runs), the run is recorded there as a child
    recorded itself, from its first import of this module to its end; the
    step's own recorder is off meanwhile."""
    import gc
    import runpy
    me = sys.modules.get("build_reuse")
    if me is None or me.__dict__ is not globals():
        raise RuntimeError("build_reuse.run_tool needs this module imported as build_reuse")
    finder = _RecordFromImport(me)
    code = 0
    try:
        with _Paused(), _Clean(dict(os.environ) if env is None else dict(env)) as box:
            sys.argv[:] = [script] + list(argv)
            sys.path.insert(0, os.path.dirname(os.path.abspath(script)))
            sys.meta_path.insert(0, finder)
            try:
                if not os.path.isfile(script):
                    # a child's text, but "python" for the interpreter's path, which no setup step reads
                    print("python: can't open file %r: [Errno 2] No such file or directory"
                          % os.path.abspath(script), file=sys.stderr)
                    code = 2
                else:
                    runpy.run_path(script, run_name="__main__")
            except SystemExit as e:
                code = _exit_code(e, sys.stderr)
            except KeyboardInterrupt:
                raise
            except BaseException as e:
                sys.stderr.write(_child_traceback(e, script))
                code = 1
            finally:
                sys.meta_path.remove(finder)
                if finder.path:
                    ran, data, _ = _rec.stop()
        if finder.path:
            mods = box.loaded | ({_tools_name(script)} - {None})
            _runs.held[finder.path].append({"code": set(ran), "data": set(data), "modules": set(mods)})
        return ToolRun(code, box.out.getvalue(), box.err.getvalue())
    finally:
        gc.collect()


def _data_globals(mods):
    """{module: set of its data-like global names} as the modules define them
    is _globals' job; here the candidates: every top-level assignment
    target of each module's source."""
    out = {}
    for mod in mods:
        try:
            with open(os.path.join(_TOOLS, mod + ".py"), encoding="utf-8") as fh:
                tree = ast.parse(fh.read())
        except (OSError, SyntaxError, ValueError):
            out[mod] = set()
            continue
        names = set()
        for n in tree.body:
            targets = n.targets if isinstance(n, ast.Assign) else [n.target] if isinstance(n, (ast.AnnAssign,
                                                                                             ast.AugAssign)) else []
            for t in targets:
                for x in ast.walk(t):
                    if isinstance(x, ast.Name):
                        names.add(x.id)
        out[mod] = names
    return out


# ---------------------------------------------------------------- recording

def _reset_memos():
    """Every memo of a loaded tools module emptied (module docstring)."""
    for name, m in list(sys.modules.items()):
        f = getattr(m, "__file__", None)
        if not f or _rel(f) is None or not _rel(f).startswith("tools/"):
            continue
        for v in list(vars(m).values()):
            for fn in [v] + (list(vars(v).values()) if isinstance(v, type) else []):
                if hasattr(fn, "cache_clear") and hasattr(fn, "cache_info"):
                    fn.cache_clear()
    for mod, name, empty in MEMOS:
        m = sys.modules.get(mod)
        if m is not None and hasattr(m, name):
            setattr(m, name, empty() if empty else None)


class _Recorder:
    """The code that ran, the tools modules loaded and the data files opened, while on."""

    def __init__(self):
        self.on = False
        self.code = set()       # (rel, qualname)
        self.data = set()       # rel
        self._hooked = False

    def start(self):
        if not self._hooked:
            sys.addaudithook(self._audit)       # cannot be removed: `on` gates it
            self._hooked = True
        mon = sys.monitoring
        if mon.get_tool(_MON_ID) is None:
            mon.use_tool_id(_MON_ID, "bof3x build_reuse")
            mon.register_callback(_MON_ID, mon.events.PY_START, self._py_start)
        mon.restart_events()                    # a function seen by an earlier step fires again
        mon.set_events(_MON_ID, mon.events.PY_START)
        self.on = True

    def stop(self):
        self.on = False
        sys.monitoring.set_events(_MON_ID, 0)
        code, data = self.code, self.data
        self.code, self.data = set(), set()
        return code, data, _loaded_tools()

    def _py_start(self, co, offset):
        if not self.on:
            return None         # off for a moment (progress's sink): not disabled, a later call is recorded
        rel = _rel(co.co_filename)
        # not this module: the measuring (its audit hook runs on every open), not the making; FORMAT covers it
        if rel and rel.startswith("tools/") and rel.endswith(".py") and rel != "tools/build_reuse.py":
            self.code.add((rel, co.co_qualname))
        return sys.monitoring.DISABLE

    def _audit(self, event, args):
        if not self.on or event != "open" or not args or not isinstance(args[0], (str, bytes, os.PathLike)):
            return
        mode = args[1] if len(args) > 1 and isinstance(args[1], str) else "r"
        if any(m in mode for m in "wax+"):
            return
        try:
            rel = _rel(os.fsdecode(args[0]))
        except (TypeError, ValueError):
            return
        if rel and _is_data(rel) and os.path.isfile(os.path.join(_ROOT, rel)):
            self.data.add(rel)


def _loaded_tools():
    out = set()
    for name, m in list(sys.modules.items()):
        f = getattr(m, "__file__", None)
        rel = _rel(f) if f else None
        if rel and rel.startswith("tools/") and rel.endswith(".py") and "/" not in rel[6:]:
            out.add(rel[6:-3])
    return out


_rec = _Recorder()


class _Runs:
    """The records of the tool runs a step's run_tool runs made, held in
    memory by the step's name for them (`held`: name -> [record]). The name
    goes in BOF3X_STEP_RECORD, as a file's path did when the runs were child
    Pythons: a run is recorded only when the environment names a step that
    is open here. One process makes and reads them, so a setup writes no
    temporary file for them (the Android install round, unit I1-m)."""

    def __init__(self):
        self.made = 0
        self.held = {}

    def open(self):
        self.made += 1
        name = "bof3x-step-%d" % self.made
        self.held[name] = []
        return name


_runs = _Runs()


def _record(code, data, mods, inputs):
    """The JSON record of a measured step."""
    by_file = {}
    for rel, q in sorted(code):
        by_file.setdefault(rel, set()).add(q)
    out_code, used = {}, set()
    for rel, quals in by_file.items():
        now = _file_code(rel)
        if now is None:
            continue
        row = out_code.setdefault(rel, {})
        for q in sorted(quals):
            row[q] = sorted({d for d, _ in now.get(q, [])})
            for _, names in now.get(q, []):
                used |= names
    cand = _data_globals(sorted(mods))
    wanted = {m: sorted(n & used) for m, n in cand.items() if n & used}
    return {"format": FORMAT, "python": sys.version, "inputs": inputs, "code": out_code,
            "globals": _globals(wanted),
            "data": {rel: _sha_file(os.path.join(_ROOT, rel)) for rel in sorted(data)}}


def inputs_digest(*parts):
    return hashlib.sha256("\0".join(str(p) for p in parts).encode()).hexdigest()


def why_stale(rec, inputs=None, globals_now=None):
    """None when `rec` (a build-keys record) holds for this release's tools and
    data - and, given `inputs`, for these inputs; else the first reason, one
    short phrase. `globals_now`: the current values of rec's globals, when the
    caller has them (stale() asks once for every record)."""
    if not isinstance(rec, dict) or rec.get("format") != FORMAT:
        return "built by an older release (no measured record)"
    if rec.get("python") != sys.version:
        return "another Python (%s)" % sys.version.split()[0]
    if inputs is not None and rec.get("inputs") != inputs:
        return "other sources or tools given"
    for rel, quals in rec.get("code", {}).items():
        now = _file_code(rel)
        if now is None:
            return "%s is gone" % rel
        for q, digests in quals.items():
            if not set(digests) <= {d for d, _ in now.get(q, [])}:
                return "%s changed (%s)" % (rel, q)
    want = rec.get("globals", {})
    now = globals_now if globals_now is not None else _globals({m: sorted(n) for m, n in want.items()})
    for mod, row in want.items():
        for n, h in row.items():
            if now.get(mod, {}).get(n) != h:
                return "tools/%s.py changed (%s)" % (mod, n)
    for rel, h in rec.get("data", {}).items():
        p = os.path.join(_ROOT, rel)
        if not os.path.isfile(p) or _sha_file(p) != h:
            return "%s changed" % rel
    return None


def read_record(cache, step):
    try:
        with open(os.path.join(cache, KEYS_DIR, step + ".json"), encoding="utf-8") as fh:
            return json.load(fh)
    except (OSError, ValueError):
        return None


class Step:
    """One cache piece built under measurement:

        with Step(out, reuse, "snd", disc.id, version) as st:
            src = st.previous(os.path.join("base", "snd"))
            if src:
                ...take() it...          # the previous record is kept
            else:
                ...build it...           # what ran and what was read is recorded

    The record is written to <out>/build-keys/<name>.json when the block ends
    without an exception. Steps do not nest."""

    def __init__(self, out, reuse, name, *inputs):
        self.out, self.reuse, self.name = out, reuse, name
        self.inputs = inputs_digest(*inputs)
        self.adopted = None
        self.child = None

    def __enter__(self):
        if _rec.on:
            raise RuntimeError("build_reuse.Step %s inside another step" % self.name)
        self._open_child()
        self._env = os.environ.get(RECORD_ENV)
        os.environ[RECORD_ENV] = self.child
        _reset_memos()
        _rec.start()
        return self

    def _open_child(self):
        self.child = _runs.open()

    def previous(self, rel=None):
        """The previous cache's `rel` folder (or True with no `rel`) when its
        record for this step holds; else None. Holding, its record is the one
        this step keeps."""
        if not self.reuse:
            return None
        rec = read_record(self.reuse, self.name)
        if rec is None or why_stale(rec, self.inputs) is not None:
            return None
        src = os.path.join(self.reuse, rel) if rel is not None else None
        if src is not None and not os.path.isdir(src):
            return None
        self.adopted = rec
        return src if src is not None else True

    def __exit__(self, kind, value, tb):
        code, data, mods = _rec.stop()
        if self._env is None:
            os.environ.pop(RECORD_ENV, None)
        else:
            os.environ[RECORD_ENV] = self._env
        self._children(code, data, mods)
        if kind is not None:
            return False
        self._write(code, data, mods)
        return False

    def _children(self, code, data, mods):
        """The child runs' records added to code, data and mods, and let go
        (_Runs). Returns how many runs there were."""
        got = _runs.held.pop(self.child, [])
        for run in got:
            code |= run["code"]
            data |= run["data"]
            mods |= run["modules"]
        return len(got)

    def _write(self, code, data, mods):
        rec = dict(self.adopted, inputs=self.inputs) if self.adopted else _record(code, data, mods, self.inputs)
        os.makedirs(os.path.join(self.out, KEYS_DIR), exist_ok=True)
        with open(os.path.join(self.out, KEYS_DIR, self.name + ".json"), "w", encoding="utf-8", newline="\n") as fh:
            json.dump(rec, fh, indent=1, sort_keys=True)
            fh.write("\n")


class ChildStep(Step):
    """A step whose piece one builder run makes - run_tool(builder, argv,
    env=st.env()) - so only that run is recorded, from its import of
    build_reuse on, and not the caller's code around it. The builder must
    import build_reuse (ruby_build.py does, first). A run that recorded
    nothing - a stand-in builder, one that does not import it - leaves no
    record, so the piece is built again next time: a record of no code would
    hold for every release."""

    def __enter__(self):
        self._open_child()
        return self

    def env(self):
        """The child's environment: this process's, and this step's runs (_Runs)."""
        return dict(os.environ, **{RECORD_ENV: self.child})

    def __exit__(self, kind, value, tb):
        code, data, mods = set(), set(), set()
        runs = self._children(code, data, mods)
        if kind is not None:
            return False
        if self.adopted or runs:
            self._write(code, data, mods)
        else:
            try:
                os.remove(os.path.join(self.out, KEYS_DIR, self.name + ".json"))
            except OSError:
                pass
        return False


# ---------------------------------------------------------------- progress

class _Progress:
    """Where a setup's long work says how far it is (`progress`): the sink
    setup sets (player_sources.cmd_setup, its `progress` lines,
    docs/install-sources.md section 4). Held here because a run_tool run loads
    every other tools module anew and this one not (_RecordFromImport), so a
    tool's run reports to the setup that runs it; its stdout and stderr stay
    captured, and only the sink writes to the setup's stdout."""

    def __init__(self):
        self.sink = None


_progress = _Progress()


def progress_sink(sink):
    """`sink(part, done, total)` the process's progress sink from now (None: no
    sink); returns the sink before it, to put back."""
    was, _progress.sink = _progress.sink, sink
    return was


def progress(part, done, total):
    """`done` of `total` units of `part` are done: a tool's long loop says so,
    in its own units (files, bytes, sectors), `total` known before the loop
    starts. `part` is a short key that setup names for the player (setup's
    PARTS). Nothing happens when no setup listens: the tool run alone, or a
    check. Not measured: neither this module nor the sink (setup's lines are
    not what a step makes, and a change to them alone makes no step stale)."""
    sink = _progress.sink
    if sink is not None:
        was, _rec.on = _rec.on, False
        try:
            sink(part, done, total)
        finally:
            _rec.on = was


def take(src, dst):
    """The previous cache's piece `src` (a file, or a folder whole) into the
    new cache at `dst`, each file hard-linked rather than copied: setup swaps
    the new cache in and deletes the previous one, so the link is all that is
    left. A file already at `dst` is replaced. Where a link cannot be made
    (another volume, a file system without them) the file is copied.

    A taken file is shared with the previous cache until the swap, so nothing
    may write into it in place afterwards (open(..., "wb") on it would change
    the previous cache too, which a failed setup keeps): replace it - remove,
    then write - as every step does today (docs/install-staleness.md 5)."""
    import shutil
    if os.path.isfile(src):
        pairs = [(src, dst)]
    else:
        pairs = []
        for root, dirs, files in os.walk(src):
            rel = os.path.relpath(root, src)
            os.makedirs(os.path.join(dst, rel) if rel != "." else dst, exist_ok=True)
            pairs += [(os.path.join(root, f), os.path.join(dst, rel, f) if rel != "." else os.path.join(dst, f))
                      for f in files]
    for a, b in pairs:
        if os.path.lexists(b):
            os.remove(b)
        try:
            os.link(a, b)
        except OSError:
            shutil.copy2(a, b)


def packages(prefix):
    """The installed third-party packages whose name starts with `prefix`,
    with their versions: an input for the code build_reuse does not measure
    (the reading-row builder's SudachiPy and its dictionary)."""
    from importlib import metadata
    got = set()
    for d in metadata.distributions():
        name = (d.metadata["Name"] or "").lower().replace("_", "-")
        if name.startswith(prefix):
            got.add("%s=%s" % (name, d.version))
    return ";".join(sorted(got)) or "no " + prefix


# ---------------------------------------------------------------- the rest

def tree_digest(d):
    """Every file under `d` by its path and content, or "none"."""
    if not os.path.isdir(d):
        return "none"
    h = hashlib.sha256()
    for root, dirs, files in os.walk(d):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(root, f)
            h.update(os.path.relpath(p, d).replace(os.sep, "/").encode() + b"\0")
            with open(p, "rb") as fh:
                h.update(hashlib.sha256(fh.read()).digest())
    return h.hexdigest()


def write_rows(out, step, rows):
    """A step's manifest rows beside its record: what reusing it writes."""
    os.makedirs(os.path.join(out, KEYS_DIR), exist_ok=True)
    with open(os.path.join(out, KEYS_DIR, step + ".rows.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump([list(r) for r in rows], fh)


def read_rows(reuse, step):
    try:
        with open(os.path.join(reuse, KEYS_DIR, step + ".rows.json"), encoding="utf-8") as fh:
            return [tuple(r) for r in json.load(fh)]
    except (OSError, ValueError):
        return None


# Steps every cache the measured importer builds has a record of.
REQUIRED = ("base", "manifest")


def stale(cache):
    """[(step, reason)] for every piece of `cache` whose record does not hold
    for this release - its own code, globals or data changed (the inputs are
    the player's and are not re-measured here). A cache without the measured
    records - built before them, or a build that stopped part-way - is
    reported whole, as "cache"."""
    d = os.path.join(cache, KEYS_DIR)
    names = sorted(os.listdir(d)) if os.path.isdir(d) else []
    steps = [n[:-5] for n in names if n.endswith(".json") and not n.endswith(".rows.json")]
    # An old release's keys were <step>.txt; checked.txt is a launcher's stamp
    # (kept here before 2026-10-21), not a key.
    if any(r not in steps for r in REQUIRED) or any(n.endswith(".txt") and n != "checked.txt" for n in names):
        return [("cache", "built by an older release (no measured record)")]
    recs = {s: read_record(cache, s) for s in steps}
    wanted = {}
    for rec in recs.values():
        for mod, row in (rec or {}).get("globals", {}).items():
            wanted.setdefault(mod, set()).update(row)
    now = _globals({m: sorted(n) for m, n in wanted.items()})
    out = []
    for step, rec in sorted(recs.items()):
        why = why_stale(rec, globals_now=now)
        if why:
            out.append((step, why))
    return out


# ---------------------------------------------------------------- lint

def lint():
    """Module-level globals the setup's tools write at run time (a `global`
    statement, an item or method store on a module-level name) that MEMOS
    does not list: [(module, name)]."""
    listed = {(m, n) for m, n, _ in MEMOS}
    out = []
    for f in sorted(os.listdir(_TOOLS)):
        mod = f[:-3]
        if not f.endswith(".py") or mod in LINT_EXEMPT:
            continue
        with open(os.path.join(_TOOLS, f), encoding="utf-8") as fh:
            tree = ast.parse(fh.read())
        top = set()
        for n in tree.body:
            if isinstance(n, ast.Assign):
                top |= {t.id for t in n.targets if isinstance(t, ast.Name)}
        written = set()
        for fn in ast.walk(tree):
            if not isinstance(fn, (ast.FunctionDef, ast.AsyncFunctionDef)):
                continue
            for n in ast.walk(fn):
                if isinstance(n, ast.Global):
                    written |= set(n.names)
                targets = n.targets if isinstance(n, ast.Assign) else [n.target] if isinstance(n, ast.AugAssign) else []
                for t in targets:
                    if isinstance(t, ast.Subscript) and isinstance(t.value, ast.Name) and t.value.id in top:
                        written.add(t.value.id)
                if isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and isinstance(n.func.value, ast.Name) \
                        and n.func.value.id in top and n.func.attr in ("append", "add", "update", "setdefault",
                                                                        "extend", "insert", "pop", "clear"):
                    written.add(n.func.value.id)
                # a module-level mutable handed to a call (vag's bank(..., _CACHE))
                if isinstance(n, ast.Call):
                    for x in n.args:
                        if isinstance(x, ast.Name) and x.id in top and x.id.startswith("_") and x.id.isupper():
                            written.add(x.id)
        out += [(mod, n) for n in sorted(written) if (mod, n) not in listed]
    return out


def main(argv):
    if argv[:1] == ["lint"]:
        bad = lint()
        for mod, n in bad:
            print("tools/%s.py: %s is written at run time and is not in build_reuse.MEMOS (a memo a step would "
                  "read unmeasured); list it there, or in LINT_EXEMPT if no build step reaches it" % (mod, n))
        return 1 if bad else 0
    if argv[:1] == ["stale"] and len(argv) == 2:
        for step, why in stale(argv[1]):
            print("%s: %s" % (step, why))
        return 0
    print("usage: build_reuse.py lint | stale CACHE", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
