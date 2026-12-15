#!/usr/bin/env python
"""The player's sources: identify one for the launcher, keep the list, set up an install.

docs/install-sources.md. tools/importer.py's `identify --json`, `sources` and
`setup` commands are this module's; the launcher's Sources page runs them
with the bundled interpreter (tools/make_release.py) and reads their stdout.

What a source is: the 2001 PC port's game folder (BOF3.exe and DAT\\), a
PlayStation disc as .cue/.bin, a PSP disc as .iso, or a .zip holding any of
those. Each is identified against fixtures.toml exactly as importer.py
identify does (a catalogued per-file manifest whole, or a catalogued file's
sha256): an unknown or modified source imports nothing, and the player is
told why in one sentence. No game data is read into the repository; every
answer is a hash comparison.
"""
import contextlib
import datetime
import hashlib
import json
import os
import re
import shutil
import sys
import time
import uuid
import zipfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TOOLS)
import bof3x_home   # noqa: E402

# ffmpeg's download page, at the part for this system (Windows: the builds for Windows).
FFMPEG_LINK = "https://ffmpeg.org/download.html#build-" + (
    "windows" if os.name == "nt" else "mac" if sys.platform == "darwin" else "linux")

# The short text the launcher shows beside a source.
LABELS = {
    "pc-zh": "PC, the 2001 Chinese release",
    "psx-jp": "PlayStation, Japan",
    "psx-us": "PlayStation, USA",
    "psx-eu-en": "PlayStation, Europe (English)",
    "psx-fr": "PlayStation, France",
    "psx-de": "PlayStation, Germany",
    "psp-jp": "PSP, Japan",
    "psp-eu": "PSP, Europe",
}
PC_DISC_LABEL = "PC CD, the 2001 Chinese release"
# The same, as "the ... disc" in a sentence.
DISC_NAMES = {
    "psx-jp": "Japanese PlayStation", "psx-us": "USA PlayStation", "psx-eu-en": "European (English) PlayStation",
    "psx-fr": "French PlayStation", "psx-de": "German PlayStation", "psp-jp": "Japanese PSP", "psp-eu": "European PSP",
}
# The build's preference by role (docs/install-sources.md section 3): the PC
# install first, whose chunks are the recipe's target; PlayStation discs next;
# a PSP disc last, where it fills only what the others leave (importer.py
# resolve_preset's rule for a PSP disc beside a preset).
ROLE_ORDER = {"pc-folder": 0, "pc-disc": 0, "pc-exe": 0, "psx": 1, "psp": 2}
# The kinds that are the PC game whole: its folder, or its CD as an .iso
# (fixtures.toml pc-zh `iso`); setup lays the CD out as a folder.
PC_KINDS = ("pc-folder", "pc-disc")
SHIPPED_DAT = r"[A-Z0-9_]+\.DAT"
CD_EXT = (".cue", ".bin", ".iso", ".chd")
# MCI fails to open a movie whose full path is around 160 characters
# (docs/disc-only-install.md section 1, docs/fmv-import.md).
MCI_PATH_LIMIT = 150
# A PC folder source's row key (docs/exe-retire-round.md X3): the player plays
# from that folder as it is. setup then builds HOME/cache alone and lays out no
# HOME/game - the folder stays the game folder, with its saves and BOF3.CFG -
# and every later setup does the same. `setup --game-in-place DIR` sets it (the
# launcher's set-up of a game folder that has no image); removing the source
# drops it.
IN_PLACE_KEY = "play_in_place"


def _imp():
    import importer
    return importer


def result(path, ok=False, build=None, kind=None, label=None, problem=None):
    return {"path": path, "ok": ok, "build": build, "kind": kind, "label": label, "problem": problem}


def _sha_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 22), b""):
            h.update(b)
    return h.hexdigest()


def _fixtures():
    return _imp()._fixtures()


def _child(folder, name, want_dir):
    """The entry of `folder` named `name` in any case, or None."""
    try:
        for e in os.listdir(folder):
            p = os.path.join(folder, e)
            if e.lower() == name.lower() and os.path.isdir(p) == want_dir:
                return p
    except OSError:
        pass
    return None


def _catalogue_diff(have, want):
    """How many of the catalogued files are missing or differ, and how many are extra."""
    bad = sum(1 for n, v in want.items() if have.get(n) != v)
    return bad, len(set(have) - set(want))


# ---------------------------------------------------------------- the CD's pressing

def _pc_build():
    return next(b for b in _fixtures()["build"] if b["id"] == "pc-zh")


def pc_dat_check(have):
    """The PC's DAT tree against dat_tree: (bad, repairs, total). `have` is
    {name: (size, sha256)} of the shipped containers. A file that differs is a
    repair, not a fault, when it is a `cd_pressing` row's file with that row's
    hash (fixtures.toml: the CD's five sound-bank bits); `bad` counts the rest."""
    pc = _pc_build()
    want = _imp()._manifest_rows(pc["artifacts"]["dat_tree"]["manifest"])
    rows = {r["file"]: r for r in pc.get("cd_pressing", [])}
    bad, repairs = 0, []
    for n, v in want.items():
        if have.get(n) == v:
            continue
        r = rows.get(n)
        if r and have.get(n, (None, None))[1] == r["sha256"]:
            repairs.append(r)
        else:
            bad += 1
    return bad, repairs, len(want)


def repair_pressing(path, row):
    """Put back the one bit the CD's pressing changed in the DAT file `path`
    (a `cd_pressing` row): of the eight flips of the byte at the row's offset,
    the one whose file hashes as dat_tree's. The file is rewritten in place.
    Raises SetupError when the file is not the row's or no flip gives the hash."""
    want = _imp()._manifest_rows(_pc_build()["artifacts"]["dat_tree"]["manifest"])[row["file"]]
    with open(path, "rb") as f:
        b = bytearray(f.read())
    if hashlib.sha256(b).hexdigest() != row["sha256"] or not 0 <= row["offset"] < len(b):
        raise SetupError("%s is not the CD's copy that fixtures.toml records; the repair is not made." % path)
    for bit in range(8):
        b[row["offset"]] ^= 1 << bit
        if len(b) == want[0] and hashlib.sha256(b).hexdigest() == want[1]:
            with open(path, "wb") as f:
                f.write(b)
            return
        b[row["offset"]] ^= 1 << bit
    raise SetupError("%s: no one-bit repair at offset 0x%X gives the release's file." % (path, row["offset"]))


def lay_out_pc(src, out):
    """The PC game's files as a folder that copy_pc and importer.py build read
    (BOF3.exe, the shipped DAT containers, BGM\\, SND\\, capcom.avi), made in
    the new folder `out`, with the CD pressing's bits put back. `src` is a PC
    game folder or the CD's .iso. Returns `out`.

    `out` is setup's temporary folder under the cache, deleted when setup
    ends. BOF3.exe is laid here because importer.py build reads it there
    (base/exe/ and the language layers); copy_pc does not take it into the
    install's game folder."""
    os.makedirs(os.path.join(out, "DAT"))
    if os.path.isdir(src):
        for name, want_dir in (("BOF3.exe", False), ("BGM", True), ("SND", True), ("capcom.avi", False)):
            p = _child(src, name, want_dir)
            if p and want_dir:
                shutil.copytree(p, os.path.join(out, name))
            elif p:
                shutil.copy2(p, os.path.join(out, name))
        dat = _child(src, "DAT", True)
        for f in os.listdir(dat):
            if re.fullmatch(SHIPPED_DAT, f.upper()) and os.path.isfile(os.path.join(dat, f)):
                shutil.copy2(os.path.join(dat, f), os.path.join(out, "DAT", f.upper()))
    else:
        import psx_disc
        d = psx_disc.Disc(src)
        try:
            for n in sorted(d.files):
                top = n.split("/", 1)[0]
                keep = (n in ("BOF3.EXE", "CAPCOM.AVI") or top in ("BGM", "SND")
                        or (top == "DAT" and n.count("/") == 1 and re.fullmatch(SHIPPED_DAT, n[4:])))
                if not keep:
                    continue
                name = {"BOF3.EXE": "BOF3.exe", "CAPCOM.AVI": "capcom.avi"}.get(n, n)
                p = os.path.join(out, *name.split("/"))
                os.makedirs(os.path.dirname(p), exist_ok=True)
                with open(p, "wb") as f:
                    lba, size = d.files[n]
                    for piece in d.pieces(lba, size):      # never a file whole: the CD's movie
                        f.write(piece)
        finally:
            d.f.close()
    for r in _pc_build().get("cd_pressing", []):
        p = os.path.join(out, "DAT", r["file"])
        if os.path.isfile(p) and _sha_file(p) == r["sha256"]:
            repair_pressing(p, r)
    return out


def pc_source_exe(row):
    """BOF3.exe's bytes from a listed PC source, read as setup reads it: a
    folder's file, the CD image's BOF3.EXE, or either inside a .zip (unpacked
    to a temporary folder, deleted afterwards). importer.py verify's check of
    the cache's image against the source (docs/exe-retire-round.md, X5).
    Returns (bytes, None), or (None, one sentence that says why not)."""
    import tempfile
    path = row["path"]
    if not os.path.exists(path):
        return None, "The PC source %s is not there (moved or deleted)." % path

    def read(p):
        if os.path.isdir(p):
            exe = _child(p, "BOF3.exe", False)
            if exe is None:
                return None, "The PC source %s holds no BOF3.exe now." % path
            with open(exe, "rb") as f:
                return f.read(), None
        import psx_disc
        d = psx_disc.Disc(p)
        try:
            if "BOF3.EXE" not in d.files:
                return None, "The PC source %s holds no BOF3.EXE now." % path
            return d.read("BOF3.EXE"), None
        finally:
            d.f.close()
    try:
        if path.lower().endswith(".zip"):
            with tempfile.TemporaryDirectory(prefix="bof3_verify_") as tmp:
                return read(unpack_zip(path, tmp)[0])
        return read(path)
    except Exception as e:      # any failure to read is said, never taken as a match
        return None, "The PC source %s cannot be read (%s)." % (path, _one_line(e))


# ---------------------------------------------------------------- identify

def identify(path, tmp=None):
    """One identify-shaped dict for `path` (docs/install-sources.md section 4)."""
    shown = path
    try:
        if not os.path.exists(path):
            return result(shown, problem="There is nothing at this path.")
        if os.path.isdir(path):
            return identify_folder(path, shown)
        ext = os.path.splitext(path)[1].lower()
        with open(path, "rb") as f:
            magic = f.read(8)
        if ext == ".chd" or magic.startswith(b"MComprHD"):
            import chd
            try:                                    # the CHD's own refusals, each one sentence (tools/chd.py)
                chd.open_image(path).close()
            except chd.ChdError as e:
                return result(shown, problem=str(e))
            return identify_disc(path, shown)
        if ext in (".cso", ".zso") or magic[:4] in (b"CISO", b"ZISO"):
            return result(shown, problem="Compressed PSP images (.cso) are not supported yet; convert it back to a "
                          "plain .iso and add that.")
        if ext in (".7z", ".rar", ".gz", ".xz", ".bz2", ".tar"):
            return result(shown, problem="Only .zip archives are read; unpack this one and add the .cue, .iso or "
                          "game folder inside it.")
        if ext in (".ecm", ".pbp", ".mdf", ".mds", ".ccd", ".nrg"):
            return result(shown, problem="This image format is not read; use a .cue/.bin (PlayStation) or .iso "
                          "(PSP) image.")
        if ext == ".zip" or magic[:4] == b"PK\x03\x04":
            return identify_zip(path, shown, tmp)
        if ext in CD_EXT:
            return identify_disc(path, shown)
        return identify_file(path, shown)
    except Exception as e:      # never a traceback for the launcher: one sentence
        return result(shown, problem="This could not be read (%s)." % _one_line(e))
    except SystemExit as e:
        import psx_disc
        if isinstance(e, psx_disc.Incomplete):     # a file of the image past its end (identify_disc's reads)
            return result(shown, problem=str(e.code))
        raise


def _one_line(e):
    s = str(e).strip().splitlines()
    return (s[0] if s else type(e).__name__)[:300]


def identify_file(path, shown):
    """A single file by whole-file sha256 against fixtures.toml's artifacts:
    BOF3.exe is the one a player adds this way."""
    h = _sha_file(path)
    for b in _fixtures()["build"]:
        for name, art in b.get("artifacts", {}).items():
            if art.get("sha256") == h:
                if (b["id"], name) == ("pc-zh", "exe"):
                    return result(shown, True, "pc-zh", "pc-exe", "PC BOF3.exe, the 2001 Chinese release")
                return result(shown, False, b["id"], None, LABELS.get(b["id"]),
                              "This file (%s) is part of a release, not a source on its own; add the whole game "
                              "folder or disc image instead." % art.get("name", name))
    if os.path.basename(path).lower() == "bof3.exe":
        return result(shown, False, None, "pc-exe", "PC BOF3.exe",
                      "This BOF3.exe is not the 2001 Chinese release's (patched, cracked or another version); "
                      "the unmodified one is needed.")
    return result(shown, problem="This is not a Breath of Fire III source: add the PC game folder, a PlayStation "
                                 ".cue/.bin, a PSP .iso, or a .zip of one.")


def identify_folder(path, shown):
    import region_diff
    exe = _child(path, "BOF3.exe", False)
    dat = _child(path, "DAT", True)
    if exe is None:
        parent = os.path.dirname(os.path.abspath(path))
        if os.path.basename(os.path.abspath(path)).lower() == "dat" and _child(parent, "BOF3.exe", False):
            return result(shown, kind="pc-folder", problem="This is the game's DAT folder; choose the folder above "
                                                           "it, which holds BOF3.exe.")
        if dat is None:
            return result(shown, problem="This folder holds no BOF3.exe and DAT folder; for a disc image, choose "
                                         "the .cue, .iso or .zip file itself.")
        return result(shown, kind="pc-folder", problem="This folder has a DAT folder but no BOF3.exe; the PC "
                                                       "game's BOF3.exe is needed beside it.")
    if dat is None:
        return result(shown, kind="pc-folder", problem="This folder has BOF3.exe but no DAT folder; choose the "
                                                       "complete PC game folder.")
    pc = next(b for b in _fixtures()["build"] if b["id"] == "pc-zh")
    exe_ok = _sha_file(exe) == pc["artifacts"]["exe"]["sha256"]
    body = region_diff.manifest(dat, SHIPPED_DAT)[0]
    have = {n: (int(s), h) for n, s, h in (l.split("\t") for l in body.splitlines() if l)}
    bad, repairs, total = pc_dat_check(have)
    label = LABELS["pc-zh"]
    if exe_ok and not bad:
        r = result(shown, True, "pc-zh", "pc-folder", label)
        if repairs:
            r["repairs"] = len(repairs)     # copied from the CD: setup puts its bits back
        return r
    if not exe_ok and not bad:
        why = ("The DAT folder matches the 2001 Chinese release, but this BOF3.exe does not (patched, cracked or "
               "another version); the unmodified BOF3.exe is needed.")
    elif exe_ok:
        why = ("BOF3.exe is the 2001 Chinese release's, but %d of the %d files in DAT are missing or differ "
               "(an incomplete or modified copy)." % (bad, total))
    else:
        why = ("Neither BOF3.exe nor the DAT folder matches the 2001 Chinese release (%d of the %d DAT files are "
               "missing or differ)." % (bad, total))
    return result(shown, False, None, "pc-folder", "PC game folder", why)


def _disc_platform(d):
    """("psx" | "psp" | None, serial or None) from a disc's own files."""
    if "PSP_GAME/PARAM.SFO" in d.files:
        serial = None
        if "UMD_DATA.BIN" in d.files:
            serial = d.read("UMD_DATA.BIN").split(b"|", 1)[0].decode("latin1").strip() or None
        return "psp", serial
    if "SYSTEM.CNF" in d.files:
        m = re.search(rb"BOOT\s*=\s*cdrom:\\?([A-Z]{4})[_-](\d{3})\.(\d{2})", d.read("SYSTEM.CNF"), re.I)
        return "psx", ("%s-%s%s" % (m.group(1).decode().upper(), m.group(2).decode(), m.group(3).decode())
                       if m else None)
    return None, None


def identify_disc(path, shown):
    import psx_disc
    imp = _imp()
    if path.lower().endswith(".cue"):
        with open(path, "r", errors="replace") as f:
            m = re.search(r'FILE\s+"([^"]+)"\s+BINARY', f.read(), re.I)
        if not m:
            return result(shown, problem="This .cue names no BINARY track.")
        if not os.path.isfile(os.path.join(os.path.dirname(os.path.abspath(path)), m.group(1))):
            return result(shown, problem="This .cue names \"%s\", which is not in the same folder." % m.group(1))
    try:
        d = psx_disc.Disc(path)
    except psx_disc.Incomplete as e:        # the file cut short: one sentence that names it
        return result(shown, problem=str(e.code))
    except (SystemExit, OSError, ValueError, IndexError):
        return result(shown, problem="This is not a disc image with a readable file system (an audio track such "
                                     "as Track 2, or a damaged file); choose the .cue or the data track.")
    platform, serial = _disc_platform(d)
    if platform is None and "BOF3.EXE" in d.files:
        return identify_pc_disc(d, shown)
    cooked_psx = platform == "psx" and not d.raw
    have = {}
    for n in sorted(d.files):
        have[n] = d.sha256(n)         # in pieces: the largest file is 80 MB
    best = None
    for b in _fixtures()["build"]:
        for name, art in b.get("artifacts", {}).items():
            if "manifest" not in art or art.get("match") is not None:
                continue
            want = imp._manifest_rows(art["manifest"])
            if have == want:
                best = (b, 0, len(want))
                break
            bad, extra = _catalogue_diff(have, want)
            if b.get("serial") and b["serial"] == serial and (best is None or bad < best[1]):
                best = (b, bad + extra, len(want))
        if best and best[1] == 0:
            break
    what = {"psx": "PlayStation", "psp": "PSP"}.get(platform, "disc")
    if best and best[1] == 0:
        b = best[0]
        if cooked_psx:
            return result(shown, False, b["id"], "psx", LABELS.get(b["id"]),
                          "This is a 2048-byte .iso of the %s disc: its files match the catalogued release, but the "
                          "format has lost the disc's audio and movie sectors, which the import needs. Use the "
                          ".bin/.cue (or a .zip of them)." % DISC_NAMES.get(b["id"], b["id"]))
        return result(shown, True, b["id"], b["id"].split("-", 1)[0], LABELS.get(b["id"]))
    label = "%s disc%s" % (what, ", " + serial if serial else "")
    if cooked_psx:
        return result(shown, False, None, "psx", label,
                      "This is a 2048-byte .iso of a PlayStation disc; it has lost the disc's audio and movie "
                      "sectors. Use the .bin/.cue (or a .zip of them).")
    if best:
        b, n, tot = best
        return result(shown, False, None, platform, label,
                      "This looks like the %s disc (%s), but %d of its %d files differ from the catalogued release "
                      "(a patched or damaged image?); nothing would be imported from it."
                      % (DISC_NAMES.get(b["id"], b["id"]), serial, n, tot))
    if platform is None:
        return result(shown, False, None, None, None,
                      "This disc image is neither a PlayStation nor a PSP disc of Breath of Fire III.")
    return result(shown, False, None, platform, label,
                  "This %s disc%s is not a catalogued release of Breath of Fire III (a demo or another game?); "
                  "nothing would be imported from it." % (what, " (%s)" % serial if serial else ""))


def identify_pc_disc(d, shown):
    """The PC game's CD as an .iso (fixtures.toml pc-zh `iso`): its BOF3.exe
    by sha256 and its DAT tree by pc_dat_check, read from the image."""
    pc = _pc_build()
    exe_ok = d.sha256("BOF3.EXE")[1] == pc["artifacts"]["exe"]["sha256"]
    have = {}
    for n in d.files:
        if n.startswith("DAT/") and n.count("/") == 1 and re.fullmatch(SHIPPED_DAT, n[4:]):
            have[n[4:]] = d.sha256(n)
    bad, repairs, total = pc_dat_check(have)
    if exe_ok and not bad:
        r = result(shown, True, "pc-zh", "pc-disc", PC_DISC_LABEL)
        r["repairs"] = len(repairs)
        return r
    if not exe_ok:
        return result(shown, False, None, "pc-disc", "PC CD",
                      "This is a PC CD of Breath of Fire III, but its BOF3.exe is not the 2001 Chinese release's. "
                      "Other versions (for example the Traditional Chinese one) are not supported yet.")
    return result(shown, False, None, "pc-disc", "PC CD",
                  "This CD's BOF3.exe is the 2001 Chinese release's, but %d of the %d files in DAT are missing or "
                  "differ (a damaged or modified image)." % (bad, total))


# ---------------------------------------------------------------- .zip

def _zip_members(z):
    return [i for i in z.infolist() if not i.is_dir()]


def _whole_file_match(z, info):
    """(build, artifact) when a zip member is a catalogued file by size and
    sha256 (a PSX data track or a PSP .iso) - read without unpacking - else None."""
    cands = [(b, name, art) for b in _fixtures()["build"] for name, art in b.get("artifacts", {}).items()
             if art.get("size") == info.file_size and art.get("sha256") and name in ("data_track", "iso")]
    if not cands:
        return None
    h = hashlib.sha256()
    with z.open(info) as f:
        for blk in iter(lambda: f.read(1 << 22), b""):
            h.update(blk)
    h = h.hexdigest()
    return next(((b, name) for b, name, art in cands if art["sha256"] == h), None)


class _Counted:
    """A zip member open for reading that tells build_reuse.progress the
    bytes read so far, of `of` (_CountingZip)."""

    def __init__(self, f, z):
        self.f, self.z = f, z

    def read(self, n=-1):
        b = self.f.read(n)
        if b:
            import build_reuse
            self.z.done += len(b)
            build_reuse.progress(self.z.part, self.z.done, self.z.of)
        return b

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.f.close()
        return False

    def __getattr__(self, k):
        return getattr(self.f, k)


class _CountingZip(zipfile.ZipFile):
    """A ZipFile whose extract and extractall say how far they are: `part`
    (a key of setup's PARTS, or None for nothing said), `of` the bytes the
    caller will extract."""

    part, of, done = None, 0, 0

    def open(self, name, mode="r", pwd=None, **kw):
        f = super().open(name, mode, pwd, **kw)
        return _Counted(f, self) if mode == "r" and self.part else f


def unpack_zip(path, tmp, part=None):
    """Unpack what a .zip's source needs into a new folder under `tmp`:
    (the source's path inside it, the folder to delete). A .cue and the files
    it names; else a lone .iso or .bin; else a folder holding BOF3.exe, whole.
    Raises ValueError with the player's sentence when the zip holds none.
    `part`: the key setup's progress lines know the unpacking by."""
    z = _CountingZip(path)
    mem = _zip_members(z)
    names = {i.filename.replace("\\", "/"): i for i in mem}
    low = {n.lower(): n for n in names}
    bad = [n for n in names if n.lower().endswith((".cso", ".7z", ".rar"))]
    cues = sorted(n for n in names if n.lower().endswith(".cue"))
    isos = sorted(n for n in names if n.lower().endswith((".iso", ".bin", ".chd")))
    exes = sorted(n for n in names if n.lower().rsplit("/", 1)[-1] == "bof3.exe")
    if len(cues) + (len(isos) if not cues else 0) + len(exes) == 0:
        if bad:
            raise ValueError("This .zip holds %s, which is not supported yet; unpack it and convert to "
                             ".cue/.bin or .iso." % bad[0].rsplit("/", 1)[-1])
        raise ValueError("This .zip holds no disc image (.cue/.bin or .iso) and no game folder with BOF3.exe.")
    out = os.path.join(tmp, "zip-" + uuid.uuid4().hex[:8])
    os.makedirs(out)
    try:
        if cues:
            if len(cues) > 1:
                raise ValueError("This .zip holds %d .cue files; one disc per .zip, please." % len(cues))
            cue = cues[0]
            folder = cue.rsplit("/", 1)[0] + "/" if "/" in cue else ""
            text = z.read(names[cue]).decode("latin1")
            want = [cue]
            for f in re.findall(r'FILE\s+"([^"]+)"\s+BINARY', text, re.I)[:1]:     # the data track; the build reads no other
                n = low.get((folder + f).lower())
                if n is None:
                    raise ValueError("The .cue in this .zip names \"%s\", which the .zip does not hold." % f)
                want.append(n)
            z.part, z.of = part, sum(names[n].file_size for n in want)
            for n in want:
                z.extract(names[n], out)
            return os.path.join(out, *cue.split("/")), out
        if exes:
            if len(exes) > 1:
                raise ValueError("This .zip holds more than one BOF3.exe; one game folder per .zip, please.")
            z.part, z.of = part, sum(i.file_size for i in mem)
            z.extractall(out)
            folder = exes[0].rsplit("/", 1)[0] if "/" in exes[0] else ""
            return os.path.join(out, *folder.split("/")) if folder else out, out
        if len(isos) > 1:
            raise ValueError("This .zip holds several images and no .cue; add the .cue/.bin or .iso itself.")
        z.part, z.of = part, names[isos[0]].file_size
        z.extract(names[isos[0]], out)
        return os.path.join(out, *isos[0].split("/")), out
    except BaseException:
        shutil.rmtree(out, ignore_errors=True)
        raise


def identify_zip(path, shown, tmp):
    try:
        z = zipfile.ZipFile(path)
    except zipfile.BadZipFile:
        return result(shown, problem="This .zip cannot be read (damaged or not a zip).")
    mem = _zip_members(z)
    # The quick road: one member is a catalogued data track or PSP image,
    # byte for byte (fixtures.toml's sha256) - no unpacking.
    for info in sorted(mem, key=lambda i: -i.file_size)[:2]:
        if info.filename.lower().endswith((".bin", ".iso")):
            m = _whole_file_match(z, info)
            if m:
                b = m[0]
                if b["id"] == "pc-zh":       # the PC's CD (fixtures.toml pc-zh `iso`)
                    r = result(shown, True, "pc-zh", "pc-disc", PC_DISC_LABEL)
                    r["repairs"] = len(b.get("cd_pressing", []))
                    return r
                return result(shown, True, b["id"], b["id"].split("-", 1)[0], LABELS.get(b["id"]))
    tmp = tmp or bof3x_home.tmp_dir()
    os.makedirs(tmp, exist_ok=True)
    try:
        inner, folder = unpack_zip(path, tmp)
    except ValueError as e:
        return result(shown, problem=str(e))
    try:
        r = identify(inner, tmp)
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    r["path"] = shown
    if r["problem"]:
        r["problem"] = "Inside this .zip: " + r["problem"][0].lower() + r["problem"][1:]
    return r


# ---------------------------------------------------------------- sources.toml

def _norm(p):
    return os.path.normcase(os.path.normpath(os.path.abspath(p)))


def load_sources(h):
    import tomllib
    p = bof3x_home.sources_file(h)
    if not os.path.isfile(p):
        return []
    with open(p, "rb") as f:
        return tomllib.load(f).get("source", [])


def save_sources(h, rows):
    os.makedirs(h, exist_ok=True)
    rows = sorted(rows, key=lambda r: ROLE_ORDER.get(r["kind"], 9))       # stable: added order within a role
    lines = ["# The player's sources, in the order the build prefers them: the PC game first, then",
             "# PlayStation discs (the first added is the base), then PSP discs. Written by",
             "# tools/importer.py sources (docs/install-sources.md); change it with that command.", ""]
    for r in rows:
        lines += ["[[source]]"] + ["%s = %s" % (k, json.dumps(r[k], ensure_ascii=False))
                                   for k in ("path", "build", "kind", "label", "added")]
        if r.get(IN_PLACE_KEY):     # the PC folder played in place (setup --game-in-place)
            lines.append("%s = true" % IN_PLACE_KEY)
        lines.append("")
    p = bof3x_home.sources_file(h)
    with open(p + ".tmp", "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    os.replace(p + ".tmp", p)
    return rows


def _emit(obj, as_json):
    if as_json:
        print(json.dumps(obj, ensure_ascii=False), flush=True)
    elif obj.get("ok"):
        print("%s: %s (%s)" % (obj["path"], obj["label"], obj["build"]), flush=True)
    else:
        print("%s: not usable - %s" % (obj["path"], obj["problem"]), flush=True)


def cmd_identify_json(paths, h=None):
    rc = 0
    tmp = bof3x_home.tmp_dir(h) if h else None
    for p in paths:
        r = identify(p, tmp)
        _emit(r, True)
        rc |= not r["ok"]
    return rc


def cmd_sources(a):
    h = os.path.abspath(a.home)
    rows = load_sources(h)
    if a.action == "list":
        for r in rows:
            gone = not os.path.exists(r["path"])
            obj = result(r["path"], not gone, r.get("build"), r.get("kind"), r.get("label"),
                         "This source is no longer at this path; add it again or remove it." if gone else None)
            if a.json:
                _emit(obj, True)
            else:
                print("%d. %s - %s%s" % (rows.index(r) + 1, r.get("label"), r["path"], "  (missing)" if gone else ""))
        if not rows and not a.json:
            print("no sources listed in %s" % bof3x_home.sources_file(h))
        return 0
    if a.action == "remove":
        keep = [r for r in rows if _norm(r["path"]) != _norm(a.path)]
        if len(keep) == len(rows):
            print("not in the list: %s" % a.path, flush=True)
            return 1
        save_sources(h, keep)
        print("removed: %s" % a.path, flush=True)
        return 0
    # add
    tmp = bof3x_home.tmp_dir(h)
    if os.path.isdir(a.path) and not _pc_folder_like(a.path):
        return _add_folder(a.path, h, rows, tmp, a.json)
    r = _add_one(a.path, rows, tmp)
    _emit(r, a.json)
    if r["ok"]:
        save_sources(h, rows)
    return 0 if r["ok"] else 1


# A folder that is not the PC game's is searched for sources (the owner,
# 2026-10-15): a folder of disc images, each in a folder of its own or not.
SCAN_DEPTH = 4                         # folders below the one chosen
SCAN_EXT = (".cue", ".iso", ".chd", ".zip")    # and a .bin with no .cue beside it
# The order a scan adds discs in (the owner, 2026-10-15): the PlayStation's,
# the USA disc first so that it is a disc-only install's base (section 3),
# then the PSP's, Europe before Japan. A base already in the list stays the
# base; anything else (the PC game) comes before them.
SCAN_ORDER = ("psx-us", "psx-jp", "psx-eu-en", "psx-fr", "psx-de", "psp-eu", "psp-jp")


def _pc_folder_like(path):
    """The folder is, or is meant as, the PC game's: BOF3.exe or DAT in it, or
    it is a DAT folder. identify_folder's sentences answer those."""
    return (_child(path, "BOF3.exe", False) is not None or _child(path, "DAT", True) is not None
            or os.path.basename(os.path.abspath(path)).lower() == "dat")


def scan_folder(folder, skip=()):
    """The sources a folder may hold, in a stable order: each PC game folder
    (not searched further), and each image - .cue, .iso, .zip, and a .bin with
    no .cue beside it (a .cue names its own tracks) - down to SCAN_DEPTH
    folders. Folders under `skip` (the install's own) are left out."""
    skip = [_norm(x) for x in skip if x]
    base = len(os.path.abspath(folder).rstrip("\\/").split(os.sep))
    found = []
    for root, dirs, files in os.walk(folder):
        dirs.sort(key=str.lower)
        here = _norm(root)
        if any(here == k or here.startswith(k + os.sep) for k in skip):
            dirs[:] = []
            continue
        if _child(root, "BOF3.exe", False) is not None and _child(root, "DAT", True) is not None:
            found.append(root)
            dirs[:] = []
            continue
        if len(os.path.abspath(root).split(os.sep)) - base >= SCAN_DEPTH:
            dirs[:] = []
        cue = any(f.lower().endswith(".cue") for f in files)
        for f in sorted(files, key=str.lower):
            ext = os.path.splitext(f)[1].lower()
            if ext in SCAN_EXT or (ext == ".bin" and not cue):
                found.append(os.path.join(root, f))
    return found


def _add_folder(folder, h, rows, tmp, as_json):
    """Every source in the folder that identifies as a catalogued release is
    added - the first of each release, the rest refused as its duplicates -
    and each one found says so, a line each. Exit 0 when any was added."""
    # the install's own folders, never a source (a game\ laid out from the PC copy would look like one)
    found = scan_folder(folder, [os.path.join(h, d) for d in ("game", "cache", "runtime")])
    if not found:
        _emit(result(folder, problem="This folder holds no BOF3.exe and DAT folder, and no disc image (.cue, .iso, "
                                     ".bin or .zip) in it or the %d folders below it." % SCAN_DEPTH), as_json)
        return 1
    print("Found %d possible source%s in %s; checking each against the known releases."
          % (len(found), "" if len(found) == 1 else "s", folder), flush=True)
    # Identify every one, then add in SCAN_ORDER (the rest first, as found).
    ids = [identify(path, tmp) for path in found]
    rank = lambda i: (SCAN_ORDER.index(ids[i]["build"]) + 1 if ids[i]["build"] in SCAN_ORDER else 0, i)
    added = 0
    for i in sorted(range(len(found)), key=rank):
        r = _add_one(found[i], rows, tmp, ids[i])
        _emit(r, as_json)
        if r["ok"]:
            added += 1
            save_sources(h, rows)   # each one kept as it is added
    print("Added %d of the %d found." % (added, len(found)), flush=True)
    return 0 if added else 1


def _add_one(path, rows, tmp, r=None):
    """identify (unless `r` is its answer already), then add to `rows` (not
    saved) when usable and not a release already listed: the result as `add`
    emits it."""
    r = r or identify(path, tmp)
    if r["ok"] and r["kind"] == "pc-exe":
        # A BOF3.exe chosen in a file dialog: the folder that holds it is the source.
        parent = os.path.dirname(os.path.abspath(path))
        up = identify(parent, tmp)
        if not up["ok"]:
            r = result(path, False, "pc-zh", "pc-exe", r["label"],
                       "BOF3.exe alone cannot make an install, and the folder holding it is not a complete PC "
                       "game: %s" % up["problem"][0].lower() + up["problem"][1:])
        else:
            r = up
    if r["ok"]:
        same = next((x for x in rows if _norm(x["path"]) == _norm(r["path"]) or x.get("build") == r["build"]), None)
        if same:
            r = dict(r, ok=False, problem="%s is already a source (%s); remove that one first to use this copy "
                                          "instead." % (r["label"], same["path"]))
    if not r["ok"]:
        return r
    rows.append({"path": os.path.normpath(os.path.abspath(r["path"])), "build": r["build"], "kind": r["kind"],
                 "label": r["label"], "added": datetime.datetime.now().isoformat(timespec="seconds")})
    r["path"] = os.path.normpath(os.path.abspath(r["path"]))
    return r


# ---------------------------------------------------------------- setup

class _Log:
    """The build's own lines: into setup.log, and to the console unless the
    launcher is reading progress; a few become progress updates."""

    def __init__(self, fh, echo, on_line):
        self.fh, self.echo, self.on_line, self.buf = fh, echo, on_line, ""

    def write(self, s):
        self.fh.write(s)
        self.fh.flush()
        if self.echo:
            sys.__stdout__.write(s)
        self.buf += s
        while "\n" in self.buf:
            line, self.buf = self.buf.split("\n", 1)
            self.on_line(line)
        return len(s)

    def flush(self):
        self.fh.flush()


class SetupError(Exception):
    pass


def needs_layout(row, path):
    """True when setup lays the PC source out anew (lay_out_pc): the CD's
    .iso, or a folder holding one of the CD pressing's files (only those five
    are hashed, now, not trusted from when the folder was added)."""
    if row["kind"] == "pc-disc":
        return True
    dat = _child(path, "DAT", True)
    for r in _pc_build().get("cd_pressing", []):
        p = _child(dat, r["file"], False) if dat else None
        if p and _sha_file(p) == r["sha256"]:
            return True
    return False


def languages_for(rows):
    """The language layers setup builds: every PlayStation disc's language and
    every PSP disc's, with the PC game or without it (loc_build reads a PSP
    disc's text over the PC's DAT\\ too since 2026-11-23, DIV-0090's amendment,
    docs/loc-build-psp.md 12). In the sources' order, each tag once; where a
    PlayStation disc and a PSP disc carry the same tag the importer builds it
    from the PlayStation disc (importer.resolve_languages)."""
    imp = _imp()
    out = []
    for r in rows:
        if r["kind"] in ("psx", "psp"):
            t = imp.tag_of(r["build"])
            if t not in out:
                out.append(t)
    return out


def second_language_pairs(cache):
    """Every ordered pair (second, main) of the text layers `cache` holds - a
    loc/<tag>/dat/FIRST.DAT for a tag the engine plays - in the engine's order:
    the second-language reading-row layers setup builds (docs/reading-row-second.md 5)."""
    import language_tags
    held = [t for t in language_tags.TAGS if os.path.isfile(os.path.join(cache, "loc", t, "dat", "FIRST.DAT"))]
    return [(over, main) for main in held for over in held if over != main]


def build_second_layers(cache, say, pairs=None, reuse=None):
    """The second-language layers into `cache`: for each pair, ruby-<second>-<main>
    built by tools/ruby_build.py second into opt/.<layer>.new/dat, swapped into
    opt/<layer>/ and listed in the manifest's [cache] opt rows the way a mod's
    layer is (tools/mods.py build_layer), so the launcher's Row above the text
    offers it. A builder that fails or writes nothing raises SetupError (rule 4).
    Returns the layers built.

    Each pair is a measured step of its own (build_reuse.ChildStep, named for
    its layer): `reuse`, a previous cache whose layer is taken when its record
    holds - the builder's code and data/furigana the same, the three text
    layers it reads (the two languages' and zh-CN's) the same bytes, the same
    SudachiPy. The builders run one after another in this process
    (build_reuse.run_tool), in the pairs' order, up to the first that fails;
    the log, the swaps and the manifest rows follow in that order."""
    import mods
    from build_reuse import ChildStep, packages, run_tool, take, tree_digest
    builder = os.path.join(TOOLS, "ruby_build.py")
    if not os.path.isfile(builder):
        raise SetupError("The second-language rows need tools/ruby_build.py, and this release does not have it.")
    pairs = list(pairs if pairs is not None else second_language_pairs(cache))
    if not pairs:
        say("Built 0 second-language row layer(s)")
        return []
    # what each builder reads of the cache (ruby_build.py Second: loc/<lang>, loc/<over>, loc/zh-CN)
    text = {t: tree_digest(os.path.join(cache, "loc", t, "dat")) for t in {t for p in pairs for t in p} | {"zh-CN"}}
    tokeniser = packages("sudachi")

    def one(pair):
        """(layer, its log lines, None or the failure's message): built or taken into opt/.<layer>.new."""
        over, main = pair
        layer = "ruby-%s-%s" % (over, main)
        work = os.path.join(cache, "opt", "." + layer + ".new")
        shutil.rmtree(work, ignore_errors=True)
        os.makedirs(work)
        lines = ["Building the %s rows over the %s text into opt/%s" % (over, main, layer)]
        try:
            with ChildStep(cache, reuse, layer, "ruby-second", over, main, text[over], text[main], text["zh-CN"],
                           tokeniser) as st:
                kept = st.previous(os.path.join("opt", layer))
                if kept:
                    take(kept, work)
                    lines.append("  %s: the previous cache's, built the same way" % layer)
                    return layer, lines, None
                p = run_tool(builder, ["second", "--cache", cache, "--lang", main, "--over", over, "--out",
                                       os.path.join(work, "dat")], env=st.env())
                lines += ["  " + line for line in (p.stdout + p.stderr).splitlines()]
                dd = os.path.join(work, "dat")
                dats = [n for n in os.listdir(dd) if n.upper().endswith(".DAT")] if os.path.isdir(dd) else []
                if p.returncode != 0 or not dats:
                    last = next((l for l in reversed((p.stderr + p.stdout).splitlines()) if l.strip()), "no output")
                    # raised inside the step, so it keeps no record of a failed build
                    raise SetupError("The second-language rows %s could not be built (exit %d, %d files): %s"
                                     % (layer, p.returncode, len(dats), last.strip()))
        except SetupError as e:
            return layer, lines, str(e)
        return layer, lines, None

    results = []
    import build_reuse
    for i, pair in enumerate(pairs):
        build_reuse.progress("rows %d" % i, 0, 1)      # a setup's progress: each pair as it starts and ends
        results.append(one(pair))
        build_reuse.progress("rows %d" % i, 1, 1)
        if results[-1][2]:
            break
    failed = next((r for r in results if r[2]), None)
    if failed:
        for line in failed[1]:
            say(line, quiet=True)
        for layer, _, _ in results:
            shutil.rmtree(os.path.join(cache, "opt", "." + layer + ".new"), ignore_errors=True)
        raise SetupError(failed[2])
    done = []
    for (over, main), (layer, lines, _) in zip(pairs, results):
        for line in lines:
            say(line, quiet=True)
        final = os.path.join(cache, "opt", layer)
        work = os.path.join(cache, "opt", "." + layer + ".new")
        dd = os.path.join(work, "dat")
        dats = sorted(n for n in os.listdir(dd) if n.upper().endswith(".DAT"))
        rows = []
        for n in dats:
            with open(os.path.join(dd, n), "rb") as f:
                blob = f.read()
            try:
                chunks = mods._chunks(blob, n)
            except mods.BuildError as e:
                raise SetupError(str(e))
            for i, (_, _, body) in enumerate(chunks):
                rows.append((n, i, "ruby_build.py second:%s:%s" % (over, main), mods.sha_bytes(body)))
        shutil.rmtree(final, ignore_errors=True)
        os.rename(work, final)
        mods._manifest_rows(cache, layer, rows)
        done.append(layer)
    say("Built %d second-language row layer(s)" % len(done))
    return done


def _rmtree(p):
    if os.path.lexists(p):
        shutil.rmtree(p, ignore_errors=False)


# The parts of a setup's work that say how far they are (build_reuse.progress):
# the key a tool reports, the words of its progress line, and its weight - its
# seconds in a first setup on the desktop (2026-12-14: the US and Japan discs as
# .cue; docs/install-sources.md section 6.3), which places the part in the
# whole for --permille. A key ending in a space takes a word after it (a
# source's path, a language's tag, a mod's name, a pair's number). Parts with
# the same words are one part to the player; no words: the step's text alone.
PARTS = {
    "unpack ": ("", 4),
    "disc ": ("checking the sources", 1),
    "chunks": ("the game files", 11),
    "sound": ("the sound", 25),
    "jingles": ("the sound", 2),
    "music": ("the music", 2),
    "exe": ("the executable's tables", 6),
    "loc ": ("language layer %s", 5),
    "mod ": ("%s", 10),
    "rows ": ("", 6),
    "layout ": ("", 1),
}


def _part_key(key):
    """A part's key with a path after it ("disc <path>", "unpack <path>") in
    one form, as the plan and the tool may write the path differently."""
    kind, _, rest = key.partition(" ")
    return "%s %s" % (kind, _norm(rest)) if kind in ("disc", "unpack") and rest else key


class _Lines:
    """setup's stdout lines (docs/install-sources.md section 4): `progress
    <done> <total> [<permille>] <text>`. Called with a text, a step's line, as
    setup always printed them; `part` is build_reuse.progress's sink, a line
    in the step that runs: its text the step's, then the part's words and its
    percent. Those lines go only to a reader of --json-progress: one when a
    part starts, then one when its percent changes but not within 1 s of the
    last, and the same again after 1.5 s while the part reports; never two
    within 0.1 s. A percent or a permille never goes down: a report for a
    part before the last one that reported is not said."""

    def __init__(self, out, fine, permille):
        self.out, self.fine, self.permille = out, fine, permille
        self.done, self.total = 0, 0
        self.text = ""
        self.plan = []          # [(key, words, weight)], in the order setup runs them
        self.at = 0.0           # the whole's part done, 0..1
        self.pct = {}           # words -> the last percent said
        self.last = (0.0, None, None)      # (time, words, percent) of the last part line
        self.started = {}       # "rows" -> "rows 2": the part of that kind that last started
        self.latest = -1        # the plan's index of the last part that reported

    def set_plan(self, parts):
        """`parts`: [key] in the order setup runs them, each key PARTS's (with
        its word after the space where PARTS's key has one)."""
        self.plan = []
        for key in parts:
            base = key if key in PARTS else key.split(" ", 1)[0] + " "
            words, weight = PARTS[base]
            self.plan.append((_part_key(key), words % key.split(" ", 1)[1] if "%s" in words else words, weight))

    def __call__(self, text, step=True, short=None):
        """A step's line (`short`: its text in the part lines that follow, the
        text itself by default), or with step=False a line in the step."""
        if step:
            self.done += 1
            self.text = short or text
        self._write(text)

    def _write(self, text):
        p = "%d " % min(1000, int(self.at * 1000)) if self.permille else ""
        self.out.write("progress %d %d %s%s\n" % (min(self.done, self.total), self.total, p, text))
        self.out.flush()

    def part(self, key, done, total):
        key = _part_key(key)
        if " " in key:
            self.started[key.split(" ", 1)[0]] = key
        else:       # a tool's run that does not know which of its kind it is ("rows"): the last started
            key = self.started.get(key, key)
        i = next((i for i, row in enumerate(self.plan) if row[0] == key), None)
        if i is None or total <= 0 or i < self.latest:
            return          # not planned, or a part before the one that runs (a mod's build runs loc_build again)
        self.latest = i
        words = self.plan[i][1]
        frac = min(1.0, max(0.0, done / total))
        whole = sum(w for _, _, w in self.plan) or 1
        self.at = max(self.at, (sum(w for _, _, w in self.plan[:i]) + self.plan[i][2] * frac) / whole)
        group = [n for n, row in enumerate(self.plan) if row[1] == words]
        gw = sum(self.plan[n][2] for n in group) or 1
        pct = int(100 * (sum(self.plan[n][2] for n in group if n < i) + self.plan[i][2] * frac) / gw)
        pct = max(pct, self.pct.get(words, 0))
        self.pct[words] = pct
        now = time.monotonic()
        t, w0, p0 = self.last
        if not self.fine or now - t < 0.1 or words == w0 and now - t < (1.0 if pct != p0 else 1.5):
            return
        self.last = (now, words, pct)
        self._write("%s: %s%d %%" % (self.text, words + ", " if words else "", pct))


def cmd_setup(a):
    h = os.path.abspath(a.home)
    import build_reuse
    # the launcher's pipe; the build's own prints are redirected away from it
    progress = _Lines(sys.stdout, a.json_progress, a.json_progress and getattr(a, "permille", False))
    os.makedirs(h, exist_ok=True)
    logp = os.path.join(h, "setup.log")
    import log_paths
    was = build_reuse.progress_sink(progress.part)
    try:
        with open(logp, "w", encoding="utf-8") as fh, \
                contextlib.closing(log_paths.ShortLog(fh, log_paths.player_rules(h))) as log:
            # setup.log leaves the machine with a report (docs/log-paths.md): every
            # line goes through `log`, which writes the home as {install}, the
            # user's folder as ~ and a source's folder as {sources}.
            try:
                game, cache = run_setup(a, h, log, progress)
            except SetupError as e:
                print("error %s" % e, flush=True)
                log.write("error %s\n" % e)
                return 1
            except SystemExit as e:        # the importer's own refusals
                msg = _one_line(e.code if isinstance(e.code, str) else e) or "the build stopped"
                print("error %s (details in %s)" % (msg, logp), flush=True)
                log.write("error %s\n" % e)
                return 1
            except Exception as e:
                import traceback
                traceback.print_exc(file=log)
                print("error %s: %s (details in %s)" % (type(e).__name__, _one_line(e), logp), flush=True)
                return 1
    finally:
        build_reuse.progress_sink(was)
    print("done game=%s cache=%s" % (game, cache), flush=True)
    return 0


class _Times:
    """setup's own steps' wall times (IDEAS I42), written to setup.log as the
    build's `time` lines are, and all of them again at the end."""

    def __init__(self, log):
        self.log, self.rows, self.start = log, [], time.perf_counter()

    @contextlib.contextmanager
    def step(self, what):
        t = time.perf_counter()
        try:
            yield
        finally:
            self.rows.append((what, time.perf_counter() - t))
            self.log.write("  time      %-28s %7.1f s\n" % self.rows[-1])

    def summary(self):
        self.log.write("setup times:\n")
        for what, secs in self.rows:
            self.log.write("  %-34s %7.1f s\n" % (what, secs))
        self.log.write("  %-34s %7.1f s\n" % ("total", time.perf_counter() - self.start))


def run_setup(a, h, log, progress):
    import argparse
    import at3
    from build_reuse import Step
    imp = _imp()
    times = _Times(log)
    rows = load_sources(h)
    if not rows:
        raise SetupError("No sources are listed: add the PC game folder, a PlayStation disc or a PSP disc first.")
    if hasattr(log, "hide"):
        for r in rows:      # a disc image's folder, or the folder a PC game folder is in
            log.hide(os.path.dirname(os.path.abspath(r["path"])), "{sources}")
    for r in rows:
        if not os.path.exists(r["path"]):
            raise SetupError("A listed source is no longer there (%s): add it again or remove it." % r["path"])
        if r["kind"] == "pc-exe":
            raise SetupError("BOF3.exe alone is listed (%s): add the PC game folder that holds it instead." % r["path"])
    if a.ffmpeg:
        os.environ["BOF3X_FFMPEG"] = a.ffmpeg
    try:
        ffmpeg = at3.find_ffmpeg()
    except SystemExit:
        raise SetupError("The ffmpeg given (%s) is not there." % os.environ.get("BOF3X_FFMPEG"))
    pc = next((r for r in rows if r["kind"] in PC_KINDS), None)
    asked = getattr(a, "game_in_place", None)
    if asked:
        # The launcher's set-up of a game folder that has no image (X3): that
        # folder must be the listed PC game folder, and stays the game folder.
        if not pc or pc["kind"] != "pc-folder" or _norm(pc["path"]) != _norm(asked):
            raise SetupError("The game folder %s is not the PC game folder in the source list. Add it as a source "
                             "first." % asked)
        pc[IN_PLACE_KEY] = True
    in_place = pc["path"] if pc and pc["kind"] == "pc-folder" and pc.get(IN_PLACE_KEY) else None
    zips = [r for r in rows if r["path"].lower().endswith(".zip")]
    langs = languages_for(rows)
    import mods        # the player's mods (docs/mods.md): built after the language layers
    mod_rows = mods.load_rows(h)
    # The second-language rows only when asked (`--second-rows`, the launcher's
    # build box; the owner's call of 2026-12-14, docs/reading-row-second.md 5):
    # without it no pair is built, the step is not counted, and no
    # ruby-<second>-<main> layer of the previous cache is carried over.
    rows_asked = bool(getattr(a, "second_rows", False))
    seconds = rows_asked and len(langs) > 1     # every ordered pair of held text layers gets its reading-row layer
    # in place: no copy of the PC game's files and no game folder laid out
    progress.total = len(zips) + 1 + (0 if in_place else (1 if pc else 0) + 1) + 1 + (1 if mod_rows else 0) + \
        (1 if seconds else 0)

    def plan(src):
        """The parts this setup runs, for --permille (PARTS): `src` the
        build's source paths (a .zip's own path until it is unpacked)."""
        disc = any(r["kind"] == "psx" for r in rows)
        pairs = len(langs) * (len(langs) - 1)
        progress.set_plan(["unpack " + r["path"] for r in zips] + ["disc " + p for p in src] + ["chunks"]
                          + (["sound", "jingles"] if disc else []) + ["music", "exe"] + ["loc " + t for t in langs]
                          + ["mod " + r["name"] for r in mod_rows] + ["rows %d" % i for i in range(pairs)]
                          + ([] if in_place else ["layout base", "layout layers"]))
    game, cache = os.path.join(h, "game"), os.path.join(h, "cache")
    new_game, new_cache = game + ".new", cache + ".new"
    tmp = os.path.join(cache, "tmp")
    echo = not a.json_progress

    def on_line(line):        # importer.py build's own lines, as it prints them
        m = re.match(r"  loc/(\S+)\s+from ", line)
        if m:
            progress("Building the data cache: language layer %s done" % m.group(1), step=False)
        elif line.startswith("  base/fmv  converting"):
            progress("Building the data cache: converting the logo movie with ffmpeg", step=False)
        elif line.startswith("  base/exe  from"):
            progress("Building the data cache: the executable's tables done", step=False)

    if in_place:
        log.write("game folder: %s, played in place (%s): no game folder laid out, the folder not changed\n"
                  % (in_place, IN_PLACE_KEY))
    elif os.name == "nt" and len(os.path.join(game, "CAPCOM.AVI")) > MCI_PATH_LIMIT:    # MCI is Windows's
        progress("Warning: the install folder's path is long (%d characters to the movie); Windows may not play "
                 "the logo movie from it. A shorter folder avoids that." % len(os.path.join(game, "CAPCOM.AVI")),
                 step=False)
    psp = [r for r in rows if r["kind"] == "psp"]
    if not ffmpeg:
        lost = []
        if psp and not any(r["kind"] in ("psx",) + PC_KINDS for r in rows):
            lost.append("the PSP's sound effects, voices and logo movie")
        if pc:
            lost.append("the PC logo movie's repair (DIV-0001)")
        if lost:
            progress("No ffmpeg found: skipping %s. Get ffmpeg from %s and run setup again to add them."
                     % (", ".join(lost), FFMPEG_LINK), step=False)
    log.write("sources: %s\nlanguages: %s\nffmpeg: %s\n" % ([r["path"] for r in rows], langs, ffmpeg))

    for p in (new_game, new_cache):
        _rmtree(p)
    unpacked, paths = [], {}
    plan([r["path"] for r in rows])
    try:
        for r in zips:
            progress("Unpacking %s" % r["label"], short="Unpacking the .zip")
            os.makedirs(tmp, exist_ok=True)
            try:
                with times.step("unpack " + r["build"]):
                    inner, folder = unpack_zip(r["path"], tmp, "unpack " + r["path"])
            except ValueError as e:
                raise SetupError(str(e))
            unpacked.append(folder)
            paths[r["path"]] = inner
        if pc and needs_layout(pc, paths.get(pc["path"], pc["path"])):
            # The CD's .iso, or a folder copied from it: laid out as the PC
            # folder, its pressing's bits put back (fixtures.toml cd_pressing).
            progress("Reading the PC game from %s" % pc["label"])
            os.makedirs(tmp, exist_ok=True)
            folder = os.path.join(tmp, "pc-" + uuid.uuid4().hex[:8])
            unpacked.append(folder)
            with times.step("lay out pc-zh"):
                paths[pc["path"]] = lay_out_pc(paths.get(pc["path"], pc["path"]), folder)
        src = []
        for r in rows:
            p = paths.get(r["path"], r["path"])
            if r["kind"] in PC_KINDS:
                src += [_child(p, "DAT", True), _child(p, "BOF3.exe", False)]
            else:
                src.append(p)
        plan(src)
        progress("Building the data cache from %s (several minutes)" % ", ".join(r["label"] for r in rows),
                 short="Building the data cache")
        # The install's current cache: what it already made the same way is taken, not made again (IDEAS I42).
        reuse = cache if os.path.isfile(os.path.join(cache, "manifest.toml")) else None
        ns = argparse.Namespace(source=src, out=new_cache, lang=list(langs), opt=[], no_opt=[], preset=None,
                                recipe=None, opt_recipe=None, prefer=None, reuse=reuse,
                                psp_available=True)   # every PSP layer, for the suites to offer (the owner, 2026-10-15)
        with contextlib.redirect_stdout(_Log(log, echo, on_line)), times.step("build (importer.py build)"):
            imp.cmd_build(ns)
        if mod_rows:
            # Each mod's layer into the new cache, after its language layers
            # (docs/mods.md 4): a mod whose language the install lacks is said and
            # skipped; one that cannot be built stops the setup (CLAUDE.md rule 4).
            progress("Building the mods: %s" % ", ".join(r["name"] for r in mod_rows), short="Building the mods")
            def say(text, quiet=False):
                log.write(text + "\n")
                if not quiet:
                    progress(text, step=False)
            try:
                with times.step("mods (tools/mods.py)"):
                    mods.setup_step(h, new_cache, say, reuse=reuse)
            except mods.BuildError as e:
                raise SetupError(str(e))
        pairs = second_language_pairs(new_cache) if rows_asked else []
        if not rows_asked:
            log.write("second-language rows: not asked (setup --second-rows builds them), none built\n")
        if pairs:
            # The second-language reading-row layers (docs/reading-row-second.md 5):
            # every ordered pair of held text layers, after the mods' step, so the
            # launcher's Row above the text lists each other held language.
            progress("Building the second-language rows: %d pairs of %s"
                     % (len(pairs), ", ".join(sorted({m for _, m in pairs}))), step=seconds,
                     short="Building the second-language rows")

            def say2(text, quiet=False):
                log.write(text + "\n")
                if not quiet:
                    progress(text, step=False)
            with times.step("second-language rows (ruby_build.py)"):
                build_second_layers(new_cache, say2, pairs, reuse)
        # A PC folder played in place (X3) is the game folder as it is: its DAT/
        # is the PC's, the engine reads the cache's chunks and layers in place of
        # it (DIV-0089), and its saves and BOF3.CFG stay where they are. Nothing
        # is copied or laid out, no save is moved, and the folder is not written.
        if not in_place:
            os.makedirs(new_game)
            if pc:
                progress("Copying the PC game's files (the original folder is not changed)")
                with contextlib.redirect_stdout(_Log(log, echo, lambda line: None)), times.step("copy the PC game"), \
                        Step(new_cache, None, "game-pc", pc["build"]):     # measured: `stale` (HANDOFF item 11)
                    copy_pc(paths.get(pc["path"], pc["path"]), new_game, ffmpeg, log, progress)
            progress("Laying out the game folder" + (" with %s" % ", ".join(langs) if langs else ""),
                     short="Laying out the game folder")
            ns = argparse.Namespace(cache=new_cache, game=new_game, base=not pc, lang=list(langs), opt=[], no_opt=[])
            with contextlib.redirect_stdout(_Log(log, echo, lambda line: None)), times.step("install (lay out game)"), \
                    Step(new_cache, None, "game-install", *langs):
                imp.cmd_install(ns)
            carry_saves(h, game, new_game, lambda t: (log.write(t + "\n"), progress(t, step=False)))
    except BaseException:
        for p in unpacked:
            shutil.rmtree(p, ignore_errors=True)
        for p in (new_game, new_cache):
            shutil.rmtree(p, ignore_errors=True)
        raise
    for p in unpacked:
        shutil.rmtree(p, ignore_errors=True)
    shutil.rmtree(tmp, ignore_errors=True)
    progress("Replacing the previous install")
    with times.step("swap into place"):
        # in place: the cache alone; a HOME/game an earlier setup laid is left as it is
        swap(h, (("cache", new_cache),) if in_place else (("game", new_game), ("cache", new_cache)))
    if asked:
        save_sources(h, rows)       # the PC row's play_in_place, kept for every later setup
    times.summary()
    return (in_place or game), cache


# The player's saves across a setup. `setup` lays the game out afresh in
# game.new and swaps it in, removing the previous game folder - which held
# the saves (BISLPS0?.DAT, the quicksaves BISLPS1?.DAT, docs/quicksave.md)
# until 2026-10-22, when a re-run lost them (D331). The layout before
# 2026-10-15 was the home folder itself as the game directory, so saves
# left there are moved down too (the owner's first install of the
# reading-row round found its saves one folder up, unlisted). A file already
# in the new folder is never overwritten; what is left behind is said.
SAVE_PATTERN = re.compile(r"^BISLPS[0-9A-F]{2}\.DAT$", re.IGNORECASE)


def carry_saves(h, old_game, new_game, say):
    """Saves from the previous game folder (copied; the folder goes at the
    swap) and from the home folder itself (moved) into `new_game`. Returns
    (carried, left) counts."""
    carried, left = 0, 0
    for where, src, move in (("the previous game folder", old_game, False), ("the home folder", h, True)):
        if not os.path.isdir(src) or os.path.normcase(os.path.abspath(src)) == os.path.normcase(os.path.abspath(new_game)):
            continue
        names = sorted(n for n in os.listdir(src) if SAVE_PATTERN.match(n) and os.path.isfile(os.path.join(src, n)))
        done, kept = [], []
        for n in names:
            dst = os.path.join(new_game, n)
            if os.path.exists(dst):
                kept.append(n)
                continue
            if move:
                shutil.move(os.path.join(src, n), dst)
            else:
                shutil.copy2(os.path.join(src, n), dst)
            done.append(n)
        if done:
            say("saves: %d %s from %s (%s)" % (len(done), "moved" if move else "carried", where, ", ".join(done)))
        if kept:
            say("saves: %d left in %s, the new game folder already has them (%s)" % (len(kept), where, ", ".join(kept)))
        carried += len(done)
        left += len(kept)
    return carried, left


def swap(h, pairs):
    """Each new folder into its place; the previous one kept until all are
    moved, and put back if one cannot be (the game still running, say)."""
    moved = []
    try:
        for name, new in pairs:
            cur, old = os.path.join(h, name), os.path.join(h, name + ".old")
            _rmtree(old)
            if os.path.exists(cur):
                os.rename(cur, old)
            moved.append((cur, old))
            os.rename(new, cur)
    except OSError as e:
        for cur, old in reversed(moved):
            if os.path.exists(old):
                if os.path.exists(cur):
                    shutil.rmtree(cur, ignore_errors=True)
                os.rename(old, cur)
        for _, new in pairs:
            shutil.rmtree(new, ignore_errors=True)
        raise SetupError("The previous install could not be replaced, and is left as it was (is the game still "
                         "running, or a file in it open?): %s." % (e.strerror or _one_line(e)))
    for _, old in moved:
        shutil.rmtree(old, ignore_errors=True)


# DIV-0001's command (docs/media-stack-survey.md section 3): the Indeo 5 logo
# re-encoded to Cinepak, the audio stream copied.
DIV0001_ARGS = ["-c:v", "cinepak", "-c:a", "copy", "-fflags", "+bitexact", "-flags:v", "+bitexact"]


def copy_pc(src, dst, ffmpeg, log, progress):
    """The PC game's files a game folder needs, copied: the 742 shipped DAT
    containers (no overlay a tool left there), BGM\\, SND\\ and capcom.avi.
    capcom.avi as shipped (Indeo 5) is re-encoded by DIV-0001's command when
    ffmpeg is there, else copied as it is. logos.avi, the porting house's
    logos, is not copied (DIV-0202): a folder built from the PC starts as one
    built from a disc does, with the Capcom logo alone.

    BOF3.exe is not copied (the exe-retire round, docs/exe-retire-round.md
    section 3 item 5): the importer reads it once, as a source - its .data
    into the cache's base/exe/ - and nothing a player runs after the install
    reads it. The source list keeps the PC folder's path for a later build
    that reads it again (a language layer, a mod)."""
    imp = _imp()
    pc = next(b for b in imp._fixtures()["build"] if b["id"] == "pc-zh")
    dat = _child(src, "DAT", True)
    os.makedirs(os.path.join(dst, "DAT"))
    n = 0
    for f in sorted(os.listdir(dat)):
        if re.fullmatch(SHIPPED_DAT, f.upper()) and os.path.isfile(os.path.join(dat, f)):
            shutil.copy2(os.path.join(dat, f), os.path.join(dst, "DAT", f.upper()))
            n += 1
    print("copied %d DAT files (BOF3.exe is the cache's base/exe, not copied)" % n)
    for d in ("BGM", "SND"):
        s = _child(src, d, True)
        if s:
            shutil.copytree(s, os.path.join(dst, d))
            print("copied %s: %d files" % (d, len(os.listdir(s))))
        else:
            os.makedirs(os.path.join(dst, d))
            print("no %s in the PC folder: left empty" % d)
    cap =_child(src, "capcom.avi", False)
    if cap is None:
        print("no capcom.avi in the PC folder")
        return
    out = os.path.join(dst, "capcom.avi")
    if _sha_file(cap) == pc["artifacts"]["capcom_avi"]["sha256"] and ffmpeg:
        import subprocess
        part = out + ".part.avi"
        r = subprocess.run([ffmpeg, "-v", "error", "-y", "-i", cap] + DIV0001_ARGS + [part], capture_output=True)
        if r.returncode == 0 and os.path.isfile(part):
            os.replace(part, out)
            print("capcom.avi: re-encoded to Cinepak (DIV-0001)")
            return
        print("capcom.avi: ffmpeg could not re-encode it (%s); copied as shipped"
              % r.stderr.decode(errors="replace").strip()[-200:])
        if os.path.exists(part):
            os.remove(part)
    elif _sha_file(cap) == pc["artifacts"]["capcom_avi"]["sha256"]:
        print("capcom.avi: Indeo 5 as shipped, copied (no ffmpeg for DIV-0001's repair)")
    shutil.copy2(cap, out)
