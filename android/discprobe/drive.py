"""The disc probe's driver (android/discprobe): makes the test files, drives
the system's file picker by uiautomator dumps and taps, and runs the tests of
org.bof3x.app.Bof3xDisc on an emulator. Made-up files only; no game data.

    python android/discprobe/drive.py make DIR [--mb N]    the test files
    python android/discprobe/drive.py SERIAL ui            the screen's nodes
    python android/discprobe/drive.py SERIAL tests OUT FILES PART...   (run_tests.sh)

Wants on the device: discprobe.apk and discprobe-prov.apk (build.sh). ADB
names adb (default: $ANDROID_HOME/platform-tools/adb). Each test's logcat
lines go to OUT/api<level>_<label>.log; the last line printed is "ALL OK" or
"SOME FAILED".
"""
import array
import hashlib
import os
import re
import subprocess
import sys
import time

ADB = os.environ.get("ADB") or os.path.join(os.environ.get("ANDROID_HOME", "C:/Android/Sdk"), "platform-tools", "adb")
PROBE = "org.bof3x.tmp.discprobe"
PROV = "org.bof3x.tmp.discprov"
DL = "/sdcard/Download"
MB = 1 << 20

# ------------------------------------------------------------------ the test files

SYNC = b"\x00" + b"\xff" * 10 + b"\x00"


def disc_chunk(off, n, raw=True):
    """The bytes [off, off+n) of the test disc: the counter of Base.disc (the
    provider app), and sector 16 marked as a raw image's (or a cooked one's)."""
    a = array.array("I", range(off // 4, (off + n + 3) // 4))
    if sys.byteorder != "little":
        a.byteswap()
    b = bytearray(a.tobytes()[:n])
    marks = [(16 * 2352, SYNC), (16 * 2352 + 24, b"\x01CD001")] if raw else [(16 * 2048, b"\x01CD001")]
    for at, m in marks:
        for k, ch in enumerate(m):
            if off <= at + k < off + n:
                b[at + k - off] = ch
    return bytes(b)


def write_disc(path, size, raw=True):
    h = hashlib.sha256()
    with open(path, "wb") as f:
        off = 0
        while off < size:
            c = disc_chunk(off, min(MB, size - off), raw)
            f.write(c)
            h.update(c)
            off += len(c)
    return h.hexdigest()


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 22), b""):
            h.update(b)
    return h.hexdigest()


CUE = 'FILE "%s" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n'


def make(d, mb):
    """The files the tests pick from Downloads. Their names begin with dp_ so that the picker lists them together."""
    os.makedirs(d, exist_ok=True)
    out = {}
    out["dp_big.bin"] = write_disc(os.path.join(d, "dp_big.bin"), mb * MB)
    files = {
        "dp_big.cue": CUE % "dp_big.bin",
        "dp_case.cue": CUE % "DP_Big.BIN",              # the .bin by another letter case
        "dp_lone.cue": CUE % "dp_lone.bin",             # its .bin is never picked
        "dp_track2.cue": (CUE % "dp_big.bin") + 'FILE "dp_t2.bin" BINARY\r\n  TRACK 02 AUDIO\r\n',
        "dp_note.txt": "not a disc\n",
        "dp_bare.cue": "FILE dp_big.bin BINARY\r\n  TRACK 01 MODE2/2352\r\n",  # no quotes: the importer finds no track
    }
    for n, t in files.items():
        with open(os.path.join(d, n), "wb") as f:
            f.write(t.encode("ascii"))
        out[n] = sha(os.path.join(d, n))
    open(os.path.join(d, "dp_zero.bin"), "wb").close()
    out["dp_zero.bin"] = sha(os.path.join(d, "dp_zero.bin"))
    out["dp_small.iso"] = write_disc(os.path.join(d, "dp_small.iso"), 2 * MB, raw=False)
    out["dp_t2.bin"] = write_disc(os.path.join(d, "dp_t2.bin"), 1 * MB)
    out["dp_junk.bin"] = hashlib.sha256(b"").hexdigest()
    with open(os.path.join(d, "dp_junk.bin"), "wb") as f:      # bytes, but no file system at sector 16
        f.write(b"\x55" * (2 * MB))
    out["dp_junk.bin"] = sha(os.path.join(d, "dp_junk.bin"))
    with open(os.path.join(d, "sha256.txt"), "w") as f:
        for n in sorted(out):
            f.write("%s  %s\n" % (out[n], n))
    return out


# ------------------------------------------------------------------ the device

def adb(serial, *a, check=True, timeout=600):
    r = subprocess.run([ADB, "-s", serial] + list(a), capture_output=True, text=True, encoding="utf-8",
                       errors="replace", timeout=timeout)
    if check and r.returncode:
        raise SystemExit("adb %s: %s" % (" ".join(a), r.stderr))
    return r.stdout


def nodes(serial):
    for _ in range(5):
        out = adb(serial, "shell", "uiautomator dump /sdcard/ui.xml", check=False)
        if "dumped" in out:
            break
        time.sleep(1)
    s = adb(serial, "shell", "cat /sdcard/ui.xml")
    return [dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(0))) for m in re.finditer(r"<node [^>]*>", s)]


def center(b):
    x1, y1, x2, y2 = map(int, re.findall(r"\d+", b))
    return (x1 + x2) // 2, (y1 + y2) // 2


def show(serial):
    for a in nodes(serial):
        if a.get("text") or a.get("content-desc"):
            print("%r | %r | %s | %s" % (a.get("text"), a.get("content-desc"), a.get("resource-id"), a.get("bounds")))


def find(serial, texts, tries=6):
    for _ in range(tries):
        for a in nodes(serial):
            for t in texts:
                if a.get("text") == t or a.get("content-desc") == t:
                    return a
        time.sleep(1.5)
    return None


def tap(serial, *texts, tries=6, long=False):
    a = find(serial, texts, tries)
    if a is None:
        print("  (not found: %s)" % " / ".join(texts))
        return False
    x, y = center(a["bounds"])
    if long:
        adb(serial, "shell", "input swipe %d %d %d %d 1200" % (x, y, x, y))
    else:
        adb(serial, "shell", "input tap %d %d" % (x, y))
    time.sleep(1.5)
    return True


def visible(a):
    x1, y1, x2, y2 = map(int, re.findall(r"\d+", a["bounds"]))
    return x2 > x1 and y2 > y1


def tap_item(serial, name, long=False):
    """Tap a file of the picker's list, scrolling down and then up to find it."""
    for swipe in ["540 1500 540 900"] * 8 + ["540 700 540 1500"] * 16:
        for a in nodes(serial):
            if a.get("text") == name and visible(a):
                x, y = center(a["bounds"])
                if long:
                    adb(serial, "shell", "input swipe %d %d %d %d 1200" % (x, y, x, y))
                else:
                    adb(serial, "shell", "input tap %d %d" % (x, y))
                time.sleep(1.5)
                return True
        adb(serial, "shell", "input swipe %s 300" % swipe)
        time.sleep(0.8)
    print("  (not found in the list: %s)" % name)
    return False


def picker_to(serial, root):
    """Into the picker's place `root` (Downloads, or a provider's title), list view."""
    time.sleep(2)
    if not tap(serial, "Show roots", "Open navigation drawer", tries=4):
        return False
    # The drawer's entry (android:id/title), not the toolbar's title of the same text behind it.
    for _ in range(4):
        hit = [a for a in nodes(serial) if a.get("text") == root and a.get("resource-id") == "android:id/title"
               and visible(a)]
        if hit:
            adb(serial, "shell", "input tap %d %d" % center(hit[0]["bounds"]))
            time.sleep(2)
            tap(serial, "List view", tries=1)
            return True
        time.sleep(1.5)
    print("  (no place %s in the drawer)" % root)
    return False


def pick(serial, names, root="Downloads"):
    """Pick names in the system's picker: one by a tap, more by a long press on the first and taps on the rest."""
    if not picker_to(serial, root):
        return False
    if len(names) == 1:
        return tap_item(serial, names[0])
    if not tap_item(serial, names[0], long=True):
        return False
    for n in names[1:]:
        if not tap_item(serial, n):
            return False
    return tap(serial, "Select", "SELECT", "Open", "OPEN", tries=4)


def clear(serial):
    """logcat -c, which the emulator sometimes refuses once ("failed to clear the 'main' log")."""
    for _ in range(5):
        if subprocess.run([ADB, "-s", serial, "logcat", "-c"], capture_output=True).returncode == 0:
            return
        time.sleep(1)
    raise SystemExit("adb logcat -c failed five times")


def logcat(serial):
    return adb(serial, "logcat", "-d", "-s", "DPROBE:I", "DPROV:I", "bof3x-disc:I")


def wait(serial, label, timeout=600, until="DONE"):
    t0 = time.time()
    pat = re.compile(r"DPROBE\s*:\s*%s %s" % (re.escape(label), until))
    while time.time() - t0 < timeout:
        out = logcat(serial)
        if pat.search(out):
            return out
        time.sleep(1)
    return logcat(serial) + "\nTIMEOUT %s\n" % label


# ------------------------------------------------------------------ the tests

class Run:
    def __init__(self, serial, out):
        self.s, self.out, self.fail = serial, out, 0
        self.api = adb(serial, "shell", "getprop ro.build.version.sdk").strip()
        self.home = "/storage/emulated/0/Android/data/%s/files" % PROBE
        os.makedirs(out, exist_ok=True)

    def ok(self, what, cond, got=""):
        print(("ok: %s" if cond else "FAIL: %s") % what + ("" if cond else "  [%s]" % got[:600]))
        if not cond:
            self.fail = 1

    def start(self, label, op, **extras):
        clear(self.s)
        adb(self.s, "shell", "am force-stop %s" % PROBE)
        args = ["shell", "am", "start", "-n", "%s/org.bof3x.discprobe.Probe" % PROBE, "--es", "op", op, "--es", "label", label]
        args += self.extras(extras)
        adb(self.s, *args)

    @staticmethod
    def extras(extras):
        a = []
        for k, v in extras.items():
            if isinstance(v, bool):
                a += ["--ez", k, "true" if v else "false"]
            elif isinstance(v, int) and k in ("need", "cancelAt"):
                a += ["--el", k, str(v)]
            elif isinstance(v, int):
                a += ["--ei", k, str(v)]
            else:
                a += ["--es", k, str(v)]
        return a

    def send(self, label, auth, docs, **extras):
        clear(self.s)
        adb(self.s, "shell", "am force-stop %s" % PROBE)
        args = ["shell", "am", "start", "-n", "%s/org.bof3x.discprov.Tool" % PROV, "--es", "op", "send",
                "--es", "auth", "%s.%s" % (PROV, auth), "--es", "docs", docs, "--es", "label", label]
        adb(self.s, *(args + self.extras(extras)))

    def save(self, label, text):
        lines = [l for l in text.splitlines() if (" %s " % label) in l or "bof3x-disc" in l or "DPROV" in l or "TIMEOUT" in l]
        with open(os.path.join(self.out, "api%s_%s.log" % (self.api, label)), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
        return "\n".join(lines)

    def done(self, label, timeout=600):
        return self.save(label, wait(self.s, label, timeout))

    def scratch(self):
        return adb(self.s, "shell", "ls -a %s/.bof3x-disc 2>/dev/null; echo rc=$?" % self.home, check=False)

    def stop_is(self, label, text, why):
        self.ok("%s: refused with %s" % (label, why), re.search(r"STOP why=%s " % why, text) is not None,
                text[-600:])
        self.ok("%s: nothing left in the home" % label, "after the stop scratch=false" in text, text[-300:])

    def file_sha(self, text, name):
        m = re.search(r" file %s size=(\d+) sha256=([0-9a-f]{64})" % re.escape(name), text)
        return m.group(2) if m else None


def tests(serial, out, parts, files):
    r = Run(serial, out)
    want = {}
    with open(os.path.join(files, "sha256.txt")) as f:
        for l in f:
            h, n = l.split()
            want[n] = h
    mb700 = 700 * MB
    for part in parts:
        print("== %s (API %s)" % (part, r.api))
        if part == "push":
            for n in sorted(want):
                adb(serial, "push", os.path.join(files, n).replace("\\", "/"), "%s/%s" % (DL, n), timeout=900)
                adb(serial, "shell", "am broadcast -a android.intent.action.MEDIA_SCANNER_SCAN_FILE -d file://%s/%s"
                    % (DL, n), check=False)
            got = adb(serial, "shell", "sha256sum %s/dp_big.bin" % DL, timeout=300).split()
            r.ok("push: dp_big.bin on the device has the desktop's sha256", got and got[0] == want["dp_big.bin"], str(got))
        elif part == "provmake":
            clear(serial)
            adb(serial, "shell", "am start -n %s/org.bof3x.discprov.Tool --es op make --ei mb 700" % PROV)
            t0 = time.time()
            while time.time() - t0 < 300 and "make ok" not in logcat(serial):
                time.sleep(2)
            r.ok("provmake: real.bin made", "bytes=%d" % mb700 in logcat(serial), logcat(serial))
        elif part == "real":         # another app's provider, a real file, by a granted URI
            r.send("real", "real", "real.bin")
            t = r.done("real")
            r.ok("real: copied, kind RAW", "kind=RAW bytes=%d" % mb700 in t, t)
            r.ok("real: the copy's sha256 is the test disc's", r.file_sha(t, "real.bin") == want["dp_big.bin"], t)
            r.ok("real: deleted after", "deleted scratch=false" in t, t)
        elif part == "pipe":         # a pipe with its size given
            r.send("pipe", "pipe", "pipe.bin")
            t = r.done("pipe")
            r.ok("pipe: copied", "kind=RAW bytes=%d" % mb700 in t, t)
            r.ok("pipe: the copy's sha256 is the test disc's", r.file_sha(t, "pipe.bin") == want["dp_big.bin"], t)
        elif part == "nosize":       # a pipe with no size: the plan says so, the copy asks the space as it goes
            r.send("nosize", "pipe", "nosize.bin")
            t = r.done("nosize")
            r.ok("nosize: the size is -1 and the plan says unknown", "size=-1 " in t and "sizeUnknown=true" in t, t)
            r.ok("nosize: copied whole", r.file_sha(t, "nosize.bin") == want["dp_big.bin"], t)
            free = int(re.search(r"usable=(\d+)", t).group(1)) if re.search(r"usable=(\d+)", t) else 0
            # The need is more than what is free once the copy is half done: refused during the copy.
            need = free - mb700 // 2
            r.send("nosize_full", "pipe", "nosize.bin", need=need)
            t = r.done("nosize_full")
            r.stop_is("nosize_full", t, "NO_SPACE")
            r.ok("nosize_full: the check passed before the copy", "space ok" in t, t)
        elif part == "short":
            r.send("short", "pipe", "short.bin")
            r.stop_is("short", r.done("short"), "LENGTH_DIFFERS")
        elif part == "fail":
            r.send("fail", "pipe", "fail.bin")
            r.stop_is("fail", r.done("fail"), "READ_FAILED")
        elif part == "space":        # not enough free space: refused before the copy, by id, with the numbers
            r.send("space", "real", "real.bin", need=1 << 50)
            t = r.done("space")
            r.stop_is("space", t, "NO_SPACE")
            r.ok("space: no byte read of the file", "real open" not in t, t)
        elif part == "cancel":       # the cancel flag in the middle of the copy: the .part and the folder are gone
            r.send("cancel", "real", "real.bin", cancelAt=300 * MB, slowMs=0)
            t = r.done("cancel")
            r.stop_is("cancel", t, "CANCELLED")
            r.ok("cancel: a .part was there during the copy", "parts=1" in t, t)
            r.ok("cancel: the folder is gone on the device", "rc=1" in r.scratch() or "No such file" in r.scratch(), r.scratch())
        elif part == "kill":         # the process ended in the middle of the copy, then a start cleans
            r.send("kill", "real", "real.bin", slowMs=20)
            t = wait(serial, "kill", 120, until=r"progress done=\d+")
            r.ok("kill: the copy is running", "progress done=" in t, t)
            ls = r.scratch()
            r.ok("kill: a .part is in the scratch folder", "real.bin.part" in ls, ls)
            adb(serial, "shell", "am force-stop %s" % PROBE)
            time.sleep(2)
            pid = adb(serial, "shell", "pidof %s" % PROBE, check=False).strip()
            r.ok("kill: the process is gone", pid == "", pid)
            ls = r.scratch()
            r.ok("kill: the cut left the scratch folder", "real.bin.part" in ls, ls)
            r.save("kill", t)
            r.start("kill_clean", "clean")
            t = r.done("kill_clean")
            r.ok("kill_clean: the start saw the leftover", "start home=" in t and "scratch=true" in t, t)
            r.ok("kill_clean: cleanAtStart deleted it", "clean deleted=true scratch=false" in t, t)
            ls = r.scratch()
            r.ok("kill_clean: the folder is gone on the device", "rc=1" in ls or "No such file" in ls, ls)
        elif part == "pickbig":      # the real picker: the 700 MiB file from Downloads
            r.start("pickbig", "pick")
            r.ok("pickbig: picked in the picker", pick(serial, ["dp_big.bin"]))
            t = r.done("pickbig")
            r.ok("pickbig: copied", "kind=RAW bytes=%d" % mb700 in t, t)
            r.ok("pickbig: sha256 equal", r.file_sha(t, "dp_big.bin") == want["dp_big.bin"], t)
        elif part == "pickcue":      # a .cue with its .bin
            r.start("pickcue", "pick")
            r.ok("pickcue: picked two", pick(serial, ["dp_big.cue", "dp_big.bin"]))
            t = r.done("pickcue")
            r.ok("pickcue: the source is the .cue", re.search(r"copied source=\S+/\.bof3x-disc/dp_big\.cue kind=RAW", t) is not None, t)
            r.ok("pickcue: the .bin's sha256", r.file_sha(t, "dp_big.bin") == want["dp_big.bin"], t)
            r.ok("pickcue: the .cue's sha256", r.file_sha(t, "dp_big.cue") == want["dp_big.cue"], t)
        elif part == "pickcase":     # the .cue names the .bin in another case: copied under the .cue's name
            r.start("pickcase", "pick")
            r.ok("pickcase: picked two", pick(serial, ["dp_case.cue", "dp_big.bin"]))
            t = r.done("pickcase")
            r.ok("pickcase: the .bin copied as DP_Big.BIN", r.file_sha(t, "DP_Big.BIN") == want["dp_big.bin"], t)
        elif part == "picktrack2":   # a PAL-style .cue: its second track picked too and not copied
            r.start("picktrack2", "pick")
            r.ok("picktrack2: picked three", pick(serial, ["dp_track2.cue", "dp_big.bin", "dp_t2.bin"]))
            t = r.done("picktrack2")
            r.ok("picktrack2: one skipped", "skipped=1 " in t, t)
            r.ok("picktrack2: the track 2 not copied", " file dp_t2.bin " not in t and "copied source=" in t, t)
        elif part == "pickalone":    # a .cue alone
            r.start("pickalone", "pick")
            r.ok("pickalone: picked", pick(serial, ["dp_big.cue"]))
            r.stop_is("pickalone", r.done("pickalone"), "CUE_ALONE")
        elif part == "pickzero":
            r.start("pickzero", "pick")
            r.ok("pickzero: picked", pick(serial, ["dp_zero.bin"]))
            r.stop_is("pickzero", r.done("pickzero"), "EMPTY")
        elif part == "pickjunk":
            r.start("pickjunk", "pick")
            r.ok("pickjunk: picked", pick(serial, ["dp_junk.bin"]))
            t = r.done("pickjunk")
            r.stop_is("pickjunk", t, "NOT_A_DISC")
        elif part == "picktxt":
            r.start("picktxt", "pick")
            r.ok("picktxt: picked", pick(serial, ["dp_note.txt"]))
            r.stop_is("picktxt", r.done("picktxt"), "NOT_A_DISC")
        elif part == "pickextra":
            r.start("pickextra", "pick")
            r.ok("pickextra: picked", pick(serial, ["dp_big.cue", "dp_big.bin", "dp_note.txt"]))
            r.stop_is("pickextra", r.done("pickextra"), "EXTRA_FILE")
        elif part == "picktwo":
            r.start("picktwo", "pick")
            r.ok("picktwo: picked", pick(serial, ["dp_big.bin", "dp_small.iso"]))
            r.stop_is("picktwo", r.done("picktwo"), "TWO_DISCS")
        elif part == "pickbare":
            r.start("pickbare", "pick")
            r.ok("pickbare: picked", pick(serial, ["dp_bare.cue", "dp_big.bin"]))
            r.stop_is("pickbare", r.done("pickbare"), "CUE_NO_TRACK")
        elif part == "pickiso":
            r.start("pickiso", "pick")
            r.ok("pickiso: picked", pick(serial, ["dp_small.iso"]))
            t = r.done("pickiso")
            r.ok("pickiso: copied, kind COOKED", "kind=COOKED" in t, t)
            r.ok("pickiso: sha256 equal", r.file_sha(t, "dp_small.iso") == want["dp_small.iso"], t)
        elif part == "pickpipe":     # the real picker on the provider app's pipe
            r.start("pickpipe", "pick")
            r.ok("pickpipe: picked", pick(serial, ["pipe.bin"], root="discprobe pipe"))
            t = r.done("pickpipe")
            r.ok("pickpipe: sha256 equal", r.file_sha(t, "pipe.bin") == want["dp_big.bin"], t)
        elif part == "pickreal":     # the real picker on the provider app's real file
            r.start("pickreal", "pick")
            r.ok("pickreal: picked", pick(serial, ["real.bin"], root="discprobe real"))
            t = r.done("pickreal")
            r.ok("pickreal: sha256 equal", r.file_sha(t, "real.bin") == want["dp_big.bin"], t)
        elif part == "clean":
            adb(serial, "shell", "rm -f %s/dp_*" % DL, check=False)
            clear(serial)
            adb(serial, "shell", "am start -n %s/org.bof3x.discprov.Tool --es op del" % PROV)
            time.sleep(2)
            r.ok("clean: the provider's file deleted", "del true" in logcat(serial), logcat(serial))
        else:
            raise SystemExit("no part %s" % part)
    print("ALL OK" if not r.fail else "SOME FAILED")
    return r.fail


if __name__ == "__main__":
    if sys.argv[1] == "make":
        mb = int(sys.argv[sys.argv.index("--mb") + 1]) if "--mb" in sys.argv else 700
        for n, h in sorted(make(sys.argv[2], mb).items()):
            print(h, n)
        sys.exit(0)
    serial, cmd = sys.argv[1], sys.argv[2]
    if cmd == "ui":
        show(serial)
    elif cmd == "tests":
        sys.exit(tests(serial, sys.argv[3], sys.argv[5:], sys.argv[4]))
    else:
        raise SystemExit(__doc__)
