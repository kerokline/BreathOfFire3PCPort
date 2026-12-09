#!/usr/bin/env python
"""Paths as a log shows them: a folder of the player's machine written short.

    python tools/log_paths.py --self-test

setup.log (tools/player_sources.py) is written through ShortLog, the Python
side of src/common/log_paths.h; docs/log-paths.md has the rule and why. A log
leaves the machine (a player attaches it to an issue; a launcher that started
the game can send its end with a report), so it names no account and no full
address:

    the install's home folder     {install}
    the user's own folder         ~
    a folder a source is in       {sources}

The names of files and of the folders under those stay: they say which disc
and which of our files, which is what a log is read for.
"""
import os
import re
import sys

_SEP = r"(?:\\\\|\\|/)"          # a doubled backslash (a repr), a backslash, a slash
_END = r"(?=$|[\\/ \t\r\n\"'\)\],;:])"
_START = r"(?<![0-9A-Za-z_.\-\u0080-\uffff])"


def _pattern(folder, windows):
    parts = [p for p in re.split(r"[\\/]+", folder.rstrip("\\/")) if p]
    if not parts:
        return None
    head = _SEP if folder[:1] in "\\/" else ""       # a POSIX root, or a UNC name's start
    start = _START if not head else r"(?<![0-9A-Za-z_.\-\u0080-\uffff\\/])"
    return re.compile(start + head + _SEP.join(re.escape(p) for p in parts) + _END, re.I if windows else 0)


class Rules:
    """Folders and what stands for each, the longest folder first."""

    def __init__(self, windows=None):
        self.windows = (os.name == "nt") if windows is None else windows
        self.rows = []

    def hide(self, folder, shown):
        """`folder` is shown as `shown` from now on. A drive's root, a folder
        no longer than its stand-in and an empty name are left as they are."""
        folder = (folder or "").rstrip("\\/")
        if len(folder) <= 3 or len(folder) < len(shown) or any(f.lower() == folder.lower() for f, _, _ in self.rows):
            return
        pat = _pattern(folder, self.windows)
        if pat is not None:
            self.rows.append((folder, shown, pat))
            self.rows.sort(key=lambda r: -len(r[0]))

    def short(self, text):
        for _, shown, pat in self.rows:
            text = pat.sub(lambda m: shown, text)
        return text


def player_rules(install, windows=None):
    """The rules every log of the install starts with: its home folder and the
    user's own folder. BOF3X_LOG_PATHS=full gives none, as in the game."""
    r = Rules(windows)
    if os.environ.get("BOF3X_LOG_PATHS") == "full":
        return r
    r.hide(os.path.abspath(install), "{install}")
    user = os.path.expanduser("~")
    if user and user != "~":
        r.hide(user, "~")
    return r


class ShortLog:
    """A text file written a whole line at a time, each line through `rules`.
    A part of a line waits for its end; close() writes what is left."""

    def __init__(self, fh, rules):
        self.fh, self.rules, self.part = fh, rules, ""

    def hide(self, folder, shown):
        if os.environ.get("BOF3X_LOG_PATHS") != "full":
            self.rules.hide(folder, shown)

    def write(self, s):
        self.part += s
        if "\n" in self.part:
            whole, self.part = self.part.rsplit("\n", 1)
            self.fh.write(self.rules.short(whole) + "\n")
            self.fh.flush()
        return len(s)

    def flush(self):
        self.fh.flush()

    def close(self):
        if self.part:
            self.fh.write(self.rules.short(self.part))
            self.part = ""
        self.fh.flush()


def _self_test():
    bs = chr(92)
    w = lambda s: s.replace("|", bs)
    r = Rules(windows=True)
    r.hide(w("C:|Users|Ann Lee"), "~")
    r.hide(w("C:|Users|Ann Lee|Games|bof3x"), "{install}")
    r.hide(w("D:|Discs|PlayStation"), "{sources}")
    cases = [
        (w("manifest: C:|Users|Ann Lee|Games|bof3x|cache.new|manifest.toml"), w("manifest: {install}|cache.new|manifest.toml")),
        (w("ffmpeg: c:|users|ann lee|AppData|ffmpeg.EXE"), w("ffmpeg: ~|AppData|ffmpeg.EXE")),
        # a list's repr doubles the backslashes
        (w("sources: ['D:||Discs||PlayStation||Breath (USA).cue']"), w("sources: ['{sources}||Breath (USA).cue']")),
        (w("psx-us (D:|Discs|PlayStation|a b.cue)"), w("psx-us ({sources}|a b.cue)")),
        ("to C:/Users/Ann Lee/Games/bof3x/tools/x.txt", "to {install}/tools/x.txt"),
        (w("C:|Users|Ann Lee|Games|bof3x-old|a"), w("~|Games|bof3x-old|a")),
        (w("C:|Users|Ann Leeds|a"), w("C:|Users|Ann Leeds|a")),
        (w("D:|Discs|other|a.cue"), w("D:|Discs|other|a.cue")),
    ]
    p = Rules(windows=False)
    p.hide("/home/ann", "~")
    p.hide("/home/ann/bof3x", "{install}")
    posix = [
        ("open /home/ann/bof3x/cache/a and /home/ann/.config/b", "open {install}/cache/a and ~/.config/b"),
        ("open /mnt/home/ann/a", "open /mnt/home/ann/a"),
        ("/home/anna/a", "/home/anna/a"),
        ("/home/Ann/a", "/home/Ann/a"),
    ]
    bad = [(a, r.short(a), b) for a, b in cases if r.short(a) != b] + [(a, p.short(a), b) for a, b in posix if p.short(a) != b]
    t = Rules(windows=True)
    t.hide(w("C:|"), "~")
    t.hide(w("D:|g"), "{install}")
    if t.rows:
        bad.append(("a root or a folder shorter than its stand-in", t.rows, []))

    class Sink:
        def __init__(self):
            self.text = ""

        def write(self, s):
            self.text += s

        def flush(self):
            pass

    sink = Sink()
    log = ShortLog(sink, r)
    for piece in (w("a C:|Users|Ann"), w(" Lee|x\nb "), w("C:|Users|Ann Lee|y")):
        log.write(piece)
    log.close()
    if sink.text != w("a ~|x\nb ~|y"):
        bad.append(("a line written in parts", sink.text, w("a ~|x\nb ~|y")))
    for row in bad:
        print("FAILED %r -> %r, wanted %r" % row)
    print("log_paths: %d checks, %d failed" % (len(cases) + len(posix) + 2, len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    if sys.argv[1:] == ["--self-test"]:
        sys.exit(_self_test())
    sys.exit(__doc__)
