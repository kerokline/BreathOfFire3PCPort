"""The importer's host in the app's setup process (Android only).

docs/android-install-round.md, wave I1, unit I1-i. android/native/bof3x_python.cpp
starts CPython once in the app's setup process and calls run() for each
command org.bof3x.app.Bof3xSetup is given; tools/android_payload.py packs
this file as host/bof3x_android_host.py.

run(argv) is `python tools/importer.py ARGV...` as a computer runs it, in
this interpreter:

  sys.argv     [<tools>/importer.py] + argv
  sys.stdout   a stream of our own, UTF-8, line-buffered: each line goes to
               Java (the listener of Bof3xSetup.run) as it is written; it takes
               importer.py's reconfigure(encoding="utf-8", ...)
  sys.stderr   the same, to logcat and the home's python.log (Java's side)
  the folder   the home (a path the command names is absolute anyway)
  the tools    every module loaded from <tools> is dropped from sys.modules
               first, so a second command imports them as the first did
  the end      SystemExit is the exit code, as the interpreter's own exit
               makes it (None 0, a number itself, anything else printed and
               1); an exception is printed and gives 1; KeyboardInterrupt
               (Bof3xSetup's cancel) prints and gives 130; then the atexit
               functions the command registered run, as at a process's end
"""
import atexit
import io
import os
import sys
import traceback

import _bof3x_android     # the native start's own module: write(stream, bytes)

TOOLS = None


class _Raw(io.RawIOBase):
    def __init__(self, stream):
        self._stream = stream

    def writable(self):
        return True

    def write(self, b):
        b = bytes(b)
        _bof3x_android.write(self._stream, b)
        return len(b)


def _text(stream):
    return io.TextIOWrapper(_Raw(stream), encoding="utf-8", errors="backslashreplace", line_buffering=True,
                            write_through=True)


def start(tools):
    """Once, after the interpreter starts: where our tools are; the streams."""
    global TOOLS
    TOOLS = os.path.abspath(tools)
    sys.stdout = sys.__stdout__ = _text(1)
    sys.stderr = sys.__stderr__ = _text(2)
    try:
        import _hashlib  # noqa: F401
        hashes = "OpenSSL's (_hashlib)"
    except ImportError:
        hashes = "CPython's own (no _hashlib)"
    print("bof3x_android_host: Python %s, hashlib %s" % (sys.version.split()[0], hashes), file=sys.stderr)


def _drop_tools():
    pre = os.path.join(TOOLS, "")
    for name, mod in list(sys.modules.items()):
        f = getattr(mod, "__file__", None)
        if name == "__main__" or (f and os.path.abspath(f).startswith(pre)):
            del sys.modules[name]


def run(argv, home):
    _drop_tools()
    sys.argv = [os.path.join(TOOLS, "importer.py")] + list(argv)
    # Fresh streams per command: importer.py may reconfigure them.
    sys.stdout = _text(1)
    sys.stderr = _text(2)
    if home and os.path.isdir(home):
        os.chdir(home)
    rc = 0
    try:
        import importer
        importer.main()
    except SystemExit as e:
        code = e.code
        if code is None:
            rc = 0
        elif isinstance(code, int):
            rc = code
        else:
            print(code, file=sys.stderr)
            rc = 1
    except KeyboardInterrupt:
        traceback.print_exc()
        rc = 130
    except BaseException:
        traceback.print_exc()
        rc = 1
    finally:
        try:
            atexit._run_exitfuncs()
        except BaseException:
            traceback.print_exc()
        for s in (sys.stdout, sys.stderr):
            try:
                s.flush()
            except Exception:
                pass
    return rc
