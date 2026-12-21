#!/usr/bin/env python
"""The macOS download: bof3x.app, with its own Python, signed ad hoc, in a zip.

    python tools/make_release.py --macos --version V [--build build-macos-arm64] [--out ZIP]
    python tools/release_macos.py --manifest OUT      # the Mac's recomplauncher.json alone

docs/macos-round.md, wave M3, units M3-k and M3-i. It runs on a Mac (codesign)
after the macos-arm64 preset's build and tools/strip_symbols.py --macos, and
writes bof3x-V-macos-arm64.zip, with these at the top of the zip, no folder
around them, as RecompLauncher asks for an app (its docs/DEVELOPERS.md, "Mac
apps", read 2026-12-20):

    bof3x.app/Contents/
      Info.plist
      MacOS/bof3x-launcher     the app's program
      MacOS/bof3x              the game, which the launcher starts beside it
      Resources/music-names.tsv, save-names.tsv
      Resources/runtime/       the zips' reached tools and their data
      Resources/runtime/python/bin/python3, lib/python3.13/
                               CPython with Pillow, capstone and zstandard
      _CodeSignature/          the ad hoc signature
    recomplauncher.json        the repository's file with the Mac's places
    README.txt  LICENSE  THIRD_PARTY.md  THIRD_PARTY_RUNTIME.txt  licenses/

The launcher finds runtime/ and the names files in Contents/Resources
(src/launcher/ui/tool_run.cpp LauncherDataDir), and no other Python is tried
in a bundle (call 7). Nothing is written into the app: the home is
~/Library/Application Support/bof3x, or RECOMPLAUNCHER_DATA (call 3).

The Python is python-build-standalone's CPython, pinned by sha256, the version
the Windows zip bundles: python.org has no relocatable build for a Mac. Tcl,
Tk, pip, the test suite and the headers are left out. numpy is not in it, as
it is not on Linux: a setup never imports it (tools/requirements.txt).

Every binary in the app is read back before the zip is written: arm64, no
newer macOS needed than the app's, and no library outside the app but the
system's. No icon is in the app: the icon is game art, which the game makes on
the player's machine (docs/exe-icon.md).
"""
import argparse
import json
import os
import plistlib
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import make_release as mr   # noqa: E402  reached_tools(), fetch(), scan(), the notices
from strip_symbols import macho_commands, macho_has_debug   # noqa: E402

# python-build-standalone's CPython for Apple silicon. The sha256 is the digest
# GitHub gives for the release's file, equal to the download's (2026-12-20).
PBS_TAG = "20261020"
PYTHON_TGZ = "cpython-%s+%s-aarch64-apple-darwin-install_only_stripped.tar.gz" % (mr.PYTHON_VERSION, PBS_TAG)
PYTHON_URL = ("https://github.com/astral-sh/python-build-standalone/releases/download/%s/%s"
              % (PBS_TAG, PYTHON_TGZ.replace("+", "%2B")))
PYTHON_SHA256 = "88b362e2e9754787c07f2847b717b127e60f77976e20847a0489f3043c925f2c"
PYTHON_XY = "3.13"

# requirements.txt's three, at its pins. The sha256 are PyPI's (its JSON, 2026-12-20).
WHEELS = [
    ("pillow==12.0.0", "pillow-12.0.0-cp313-cp313-macosx_11_0_arm64.whl",
     "5193fde9a5f23c331ea26d0cf171fbf67e3f247585f50c08b3e205c7aeb4589b"),
    ("capstone==5.0.9", "capstone-5.0.9-py3-none-macosx_11_0_arm64.whl",
     "fc269c5082e17d7f9f265cd6980e2fdc6ab572df913951d76db0357e06b8001d"),
    ("zstandard==0.24.0", "zstandard-0.24.0-cp313-cp313-macosx_11_0_arm64.whl",
     "498f88f5109666c19531f0243a90d2fdd2252839cd6c8cc6e9213a3446670fa8"),
]

# What of lib/python3.13 the app leaves out.
STDLIB_DROP = {"test", "idlelib", "tkinter", "turtledemo", "turtle.py", "ensurepip", "venv", "pydoc_data",
               "__phello__", "__hello__.py", "_pyrepl", "site-packages", "config-3.13-darwin"}
DYNLOAD_DROP = ("_tkinter.", "_test", "_xxtestfuzz.", "xx")

APP = "bof3x.app"
BUNDLE_ID = "io.github.kerokline.bof3x"      # the Android app's id too
MIN_MACOS = "15.0"                           # docs/macos-round.md, call 8
PROGRAMS = ("bof3x-launcher", "bof3x")       # the first is the app's program
NAMES = ("music-names.tsv", "save-names.tsv")
SYSTEM_LIBS = ("/usr/lib/", "/System/Library/")

README = """Breath of Fire III - bof3x {version} ({stage}), macOS
{rule}

A renovation of the 2001 PC port of Breath of Fire III. This download holds
no game data. You supply your own copy of the game.

This is the first macOS build. Please tell us what works and what does not.

What you need
-------------

- A Mac with Apple silicon (M1 or newer). This build does not run on an Intel
  Mac.
- macOS 15 or newer.
- Your own copy of the game: a PlayStation disc image, a PSP disc image, or the
  PC game.
- ffmpeg (optional): a PlayStation disc needs none. Only the logo movie of a PC
  install and the sound effects and logo movie of a PSP disc need it. With
  Homebrew: brew install ffmpeg

You do not need to install Python. It is in the app.

How to start
------------

1. Move bof3x.app to a folder of your choice, for example Applications.
2. Open bof3x.app. The first time, macOS says that it cannot check the app.
   Apple does not know this app, because it is not notarized. Select Done.
3. Open System Settings, Privacy & Security. Go down to Security. Next to the
   text about bof3x, select Open Anyway. macOS asks for your password.
   You do this one time for each new version.
4. On the Sources page, add what you own - any of:
     - a PlayStation disc image as .cue/.bin or .chd (or a .zip)
     - a PSP disc image as .iso or .chd (or a .zip)
     - the PC game's folder (the one holding BOF3.exe and DAT)
   Each is checked against the known releases. The first one makes the
   install. Later ones add their languages and extras.
5. Play.

Where your files are
--------------------

The install, your saves, the settings (bof3x.ini) and the logs (bof3x.log and
bof3x-launcher.log) are in this folder:

  ~/Library/Application Support/bof3x

In the Finder, select Go, Go to Folder, and type that line. With RecompLauncher
they are in the game's own folder, in recompdata. Your own copy of the game is
only read, never changed. To use another folder, set BOF3X_HOME.

To remove the game, move bof3x.app to the Trash. That folder stays, with your
saves. Delete it too if you do not want them.

If something goes wrong, send us bof3x.log and tell us your Mac's model and its
macOS version: https://github.com/kerokline/BreathOfFire3PCPort/issues

{stage_note} See
the release notes for what is known. Licences: LICENSE (this project),
THIRD_PARTY.md and THIRD_PARTY_RUNTIME.txt (what it uses). The licenses/ folder
holds the licence texts of the work inside the app: Dear ImGui, the fonts Droid
Sans and TeX Gyre Pagella, SDL3, Recomp Achievements, and Python.
"""

RUNTIME_NOTES = """Third-party software in bof3x.app/Contents/Resources/runtime
=============================================================

python/
  CPython {py} for Apple silicon, as python-build-standalone built it
  ({tgz}).
  Tcl, Tk, pip, the test suite and the headers are left out, and the program is
  signed again with the app. Nothing else is changed.
  Licence: the PSF License Agreement. licenses/python/ holds it, with the
  notices of the software linked into it: bzip2, expat, HACL*, libffi, liblzma,
  libuuid, mpdecimal, OpenSSL and SQLite.

python/lib/python{xy}/site-packages/ (from PyPI wheels, unmodified but for the
signature)
{wheels}
  Each package's own licence text is in its *.dist-info folder there.
    Pillow    - MIT-CMU (HPND); its text also lists the libraries it holds
    capstone  - BSD-3-Clause
    zstandard - BSD-3-Clause; it holds the Zstandard library, which is
                BSD-3-Clause or GPL-2.0 at the taker's choice (taken as BSD)

tools/, fixtures*, recipes/ and the others are this project's own files
(LICENSE). They hold names, sizes and hashes, never game data.
"""


# ---- recomplauncher.json for a Mac ------------------------------------------------

def mac_manifest():
    """The repository's recomplauncher.json with the Mac's places (docs/recomplauncher-round.md W.3, item 5).
    A Mac's install is in {data}, never beside the program, and its one renderer is Metal: a file for all
    systems cannot say both, so the Mac's zip carries its own."""
    with open(os.path.join(ROOT, "recomplauncher.json"), encoding="utf-8") as f:
        doc = json.load(f)

    def moved(v):
        if isinstance(v, str):
            return v.replace("{install}", "{data}")
        if isinstance(v, list):
            return [moved(x) for x in v]
        if isinstance(v, dict):
            return {k: moved(x) for k, x in v.items()}
        return v

    for key in ("saves", "config", "folders", "prepare"):
        doc[key] = moved(doc[key])
    doc["start"]["program"] = [APP]
    doc["prepare"]["program"] = [APP]
    n = len(doc["settings"])
    doc["settings"] = [s for s in doc["settings"] if s["id"] != "api"]     # Metal alone
    if len(doc["settings"]) != n - 1:
        raise SystemExit("recomplauncher.json has no setting `api`, which the Mac's file leaves out")
    doc["exit_codes"]["21"] = "The setup cannot run its importer. The app is not complete. Install the game again."
    del doc["exit_codes"]["22"]                                            # Windows alone
    if doc.get("system", {}).get("macos", {}).get("version") != MIN_MACOS.split(".")[0]:
        raise SystemExit("recomplauncher.json's system.macos.version is not %s" % MIN_MACOS.split(".")[0])
    text = json.dumps(doc, indent=2, ensure_ascii=False) + "\n"
    if "{install}" in text or ".exe" in text:
        raise SystemExit("the Mac's recomplauncher.json still names {install} or an .exe")
    return text


# ---- The binaries ------------------------------------------------------------------

def is_macho(p):
    with open(p, "rb") as f:
        return f.read(4) in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xce\xfa\xed\xfe")


def version_of(n):
    return "%d.%d" % (n >> 16, (n >> 8) & 0xFF)


def check_macho(p, app):
    """Problems of one binary: another processor, a newer macOS than the app's, a library that a player's
    Mac does not have."""
    rel = os.path.relpath(p, app)
    bad, rpaths, libs = [], [], []
    least = None
    for cmd, body in macho_commands(p):
        if cmd in (0xC, 0x80000018, 0x8000001F, 0x20):     # LC_LOAD_DYLIB, _WEAK, _REEXPORT, _LAZY
            at, = struct.unpack_from("<I", body, 8)
            libs.append(body[at:].split(b"\0")[0].decode())
        elif cmd == 0x8000001C:                             # LC_RPATH
            at, = struct.unpack_from("<I", body, 8)
            rpaths.append(body[at:].split(b"\0")[0].decode())
        elif cmd == 0x32:                                   # LC_BUILD_VERSION
            platform, least = struct.unpack_from("<II", body, 8)
            if platform != 1:
                bad.append("%s: its platform is %d, not macOS" % (rel, platform))
        elif cmd == 0x24:                                   # LC_VERSION_MIN_MACOSX
            least, = struct.unpack_from("<I", body, 8)
    want = tuple(int(x) for x in MIN_MACOS.split("."))
    if least is None:
        bad.append("%s: it names no macOS version" % rel)
    elif (least >> 16, (least >> 8) & 0xFF) > want:
        bad.append("%s: it needs macOS %s, and the app says %s" % (rel, version_of(least), MIN_MACOS))

    def real(name):
        exe = os.path.join(app, "Contents", "Resources", "runtime", "python", "bin")
        return name.replace("@loader_path", os.path.dirname(p)).replace("@executable_path", exe)
    for lib in libs:
        if lib.startswith(SYSTEM_LIBS):
            continue
        if lib.startswith("@rpath/"):
            places = [real(r) + lib[len("@rpath"):] for r in rpaths]
        else:
            places = [real(lib)]
        inside = [os.path.normpath(x) for x in places]
        if not any(os.path.isfile(x) and x.startswith(app + os.sep) for x in inside):
            bad.append("%s: it needs %s, which is not in the app" % (rel, lib))
    return bad


# ---- The app -----------------------------------------------------------------------

def lay_python(pydir, tgz, wheels):
    """runtime/python: the cut interpreter and the three packages. No link is left: a zip's links are not
    kept by every program that extracts one."""
    lib = "python/lib/python%s/" % PYTHON_XY
    with tarfile.open(tgz) as t:
        for m in t:
            if m.name == "python/bin/python%s" % PYTHON_XY:
                rel = "bin/python3"
            elif m.name.startswith(lib) and m.isfile():
                rest = m.name[len(lib):].split("/")
                if rest[0] in STDLIB_DROP or (rest[0] == "lib-dynload" and rest[-1].startswith(DYNLOAD_DROP)):
                    continue
                rel = "lib/python%s/%s" % (PYTHON_XY, "/".join(rest))
            else:
                continue
            p = os.path.join(pydir, *rel.split("/"))
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with t.extractfile(m) as src, open(p, "wb") as f:
                shutil.copyfileobj(src, f)
    for must in ("bin/python3", "lib/python%s/os.py" % PYTHON_XY, "lib/python%s/LICENSE.txt" % PYTHON_XY):
        if not os.path.isfile(os.path.join(pydir, *must.split("/"))):
            raise SystemExit("%s holds no %s" % (tgz, must))
    site = os.path.join(pydir, "lib", "python" + PYTHON_XY, "site-packages")
    os.makedirs(site)
    for _, name, _ in WHEELS:
        with zipfile.ZipFile(os.path.join(wheels, name)) as z:
            odd = [n for n in z.namelist() if ".data/" in n or n.startswith(("/", "../"))]
            if odd:
                raise SystemExit("%s holds %s: unpacking it is not installing it" % (name, odd[0]))
            z.extractall(site)


def plist(build, version):
    number = mr.cache_value(build, "CMAKE_PROJECT_VERSION")
    if not number:
        raise SystemExit("%s: CMakeCache.txt names no CMAKE_PROJECT_VERSION" % build)
    return plistlib.dumps({
        "CFBundleDevelopmentRegion": "en",
        "CFBundleDisplayName": "bof3x",
        "CFBundleExecutable": PROGRAMS[0],
        "CFBundleIdentifier": BUNDLE_ID,
        "CFBundleInfoDictionaryVersion": "6.0",
        "CFBundleName": "bof3x",
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": number,
        "CFBundleSupportedPlatforms": ["MacOSX"],
        "CFBundleVersion": number,
        "LSApplicationCategoryType": "public.app-category.role-playing-games",
        "LSArchitecturePriority": ["arm64"],
        "LSMinimumSystemVersion": MIN_MACOS,
        "NSHighResolutionCapable": True,      # SDL's own note: without it no window gets a high-density backing
        "NSPrincipalClass": "NSApplication",
        "Bof3xVersionTag": version,
    })


def files_under(top):
    return sorted(os.path.join(d, n) for d, _, fs in os.walk(top) for n in fs)


def sign(app):
    """Ad hoc (the owner's call: the betas are not notarized), from the inside out: each binary by itself,
    then the app, whose seal covers every other file."""
    def run(*args):
        r = subprocess.run(["codesign", *args], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit("codesign %s failed:\n%s" % (" ".join(args), r.stderr.strip()))
        return r.stderr
    launcher = os.path.join(app, "Contents", "MacOS", PROGRAMS[0])
    inner = [p for p in files_under(app) if is_macho(p) and p != launcher]
    run("--force", "--sign", "-", "--timestamp=none", *inner)
    run("--force", "--sign", "-", "--timestamp=none", "--identifier", BUNDLE_ID, app)
    run("--verify", "--deep", "--strict", app)
    return len(inner) + 1


def write_zip(stage, out):
    """The zip, with the modes of a Mac written in it (create_system 3, Unix)."""
    os.makedirs(os.path.dirname(out), exist_ok=True)
    files = files_under(stage)
    links = [p for p in files if os.path.islink(p)]
    if links:
        raise SystemExit("a link in the release: %s" % links[0])
    with zipfile.ZipFile(out + ".part", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for p in files:
            info = zipfile.ZipInfo.from_file(p, os.path.relpath(p, stage).replace(os.sep, "/"))
            info.create_system = 3
            info.external_attr = (0o100755 if is_macho(p) else 0o100644) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            with open(p, "rb") as f:
                z.writestr(info, f.read(), compresslevel=9)
    os.replace(out + ".part", out)
    return files


def main_macos(a):
    stage_word, stage_note = mr.stage_of(a.version)
    build = os.path.abspath(a.build or os.path.join(ROOT, "build-macos-arm64"))
    missing = [f for f in PROGRAMS + NAMES if not os.path.isfile(os.path.join(build, f))]
    if missing:
        raise SystemExit("%s lacks %s: build first, on a Mac (.github/scripts/macos-build.sh configure, then build)"
                         % (build, ", ".join(missing)))
    # The tag in the program is the release's, as main_linux checks it.
    tag = mr.cache_value(build, "BOF3X_VERSION_TAG")
    if tag != a.version:
        raise SystemExit("%s was configured with BOF3X_VERSION_TAG=%s, and the release is %s: configure with "
                         "BOF3X_VERSION_TAG=%s and build again" % (build, tag or "(none)", a.version, a.version))
    with open(os.path.join(build, "bof3x"), "rb") as f:
        if a.version.encode() + bytes(1) not in f.read():
            raise SystemExit("%s/bof3x does not hold the tag %s: it was not built since the configure. Build again."
                             % (build, a.version))
    with_debug = [f for f in PROGRAMS if macho_has_debug(os.path.join(build, f))]
    if with_debug and not a.keep_debug:
        raise SystemExit("%s: %s still name their debug information. Run\n"
                         "  python tools/strip_symbols.py --macos --build %s --out <symbols zip>\n"
                         "first, or pass --keep-debug." % (build, ", ".join(with_debug), build))

    # Each package a player's setup can import is in the app, or is named as not needed.
    tools, third = mr.reached_tools()
    have = {w[0].split("==")[0] for w in WHEELS}
    req = mr.requirement_names(os.path.join(TOOLS, "requirements.txt"))
    extra = mr.requirement_names(os.path.join(TOOLS, "requirements-extra.txt"))
    if have != req:
        raise SystemExit("WHEELS (%s) is not tools/requirements.txt (%s)" % (", ".join(sorted(have)), ", ".join(sorted(req))))
    lost = sorted(k for k in third if k not in mr.NOT_BUNDLED and mr.PROVIDES.get(k, k).lower() not in have | extra)
    if lost:
        raise SystemExit("the importer imports %s, which the app does not hold" % ", ".join(lost))

    out = os.path.abspath(a.out or os.path.join(ROOT, "build", "release", "bof3x-%s-macos-arm64.zip" % a.version))
    tgz = mr.fetch(PYTHON_URL, PYTHON_TGZ, PYTHON_SHA256, a.downloads)
    wheels = mr.fetch_wheels(a.downloads, WHEELS, "macosx_11_0_arm64")

    tmp = tempfile.mkdtemp(prefix="bof3x_release_")
    stage = os.path.abspath(a.stage) if a.stage else os.path.join(os.path.realpath(tmp), "stage")
    try:
        if a.stage and os.path.exists(stage):
            shutil.rmtree(stage)
        app = os.path.join(stage, APP)
        macos, res = os.path.join(app, "Contents", "MacOS"), os.path.join(app, "Contents", "Resources")
        os.makedirs(macos)
        os.makedirs(res)
        for f in PROGRAMS:
            shutil.copyfile(os.path.join(build, f), os.path.join(macos, f))
        for f in NAMES:
            shutil.copyfile(os.path.join(build, f), os.path.join(res, f))
        with open(os.path.join(app, "Contents", "Info.plist"), "wb") as f:
            f.write(plist(build, a.version))
        rt = os.path.join(res, "runtime")
        lay_python(os.path.join(rt, "python"), tgz, wheels)
        os.makedirs(os.path.join(rt, "tools"))
        for m in tools:
            shutil.copyfile(os.path.join(TOOLS, m + ".py"), os.path.join(rt, "tools", m + ".py"))
        for d in mr.DATA:
            s, t = os.path.join(ROOT, *d.split("/")), os.path.join(rt, *d.split("/"))
            os.makedirs(os.path.dirname(t), exist_ok=True)
            (shutil.copytree if os.path.isdir(s) else shutil.copyfile)(s, t)

        lic = os.path.join(stage, "licenses")
        sdl = mr.cache_value(build, "FETCHCONTENT_SOURCE_DIR_SDL3") or os.path.join(build, "_deps", "sdl3-src")
        notices = [("dear-imgui", mr.imgui_notice(build), "LICENSE.txt"),
                   ("sdl3", os.path.join(sdl, "LICENSE.txt"), "LICENSE.txt")]
        notices += [("recomp-achievements", p, f) for f, p in mr.rl_achievements_notices(build)]
        notices += [(folder, os.path.join(ROOT, *src.split("/")), os.path.basename(src)) for folder, src in mr.LICENSES]
        pylic = os.path.join(ROOT, "third_party", "python-macos")
        notices += [("python", os.path.join(pylic, n), n) for n in sorted(os.listdir(pylic))]
        for folder, src, name in notices:
            os.makedirs(os.path.join(lic, folder), exist_ok=True)
            shutil.copyfile(src, os.path.join(lic, folder, name))

        def text(name, body):
            with open(os.path.join(stage, name), "w", encoding="utf-8", newline="\n") as f:
                f.write(body)
        for src, dst in mr.TOP:
            if dst != "recomplauncher.json":
                shutil.copyfile(os.path.join(ROOT, src), os.path.join(stage, dst))
        text("recomplauncher.json", mac_manifest())
        text("README.txt", README.format(version=a.version, stage=stage_word, stage_note=stage_note,
                                         rule="=" * len("Breath of Fire III - bof3x %s (%s), macOS"
                                                        % (a.version, stage_word))))
        text("THIRD_PARTY_RUNTIME.txt", RUNTIME_NOTES.format(
            py=mr.PYTHON_VERSION, xy=PYTHON_XY, tgz=PYTHON_TGZ, wheels="\n".join("  %s (%s)" % w[:2] for w in WHEELS)))

        binaries = [p for p in files_under(app) if is_macho(p)]
        for p in binaries:
            os.chmod(p, 0o755)
        bad = [b for p in binaries for b in check_macho(p, app)]
        if bad:
            raise SystemExit("the app would not run on a player's Mac:\n  " + "\n  ".join(bad[:20]))
        bad = mr.scan(stage)
        if bad:
            raise SystemExit("game data in the release - refusing to write it:\n  " + "\n  ".join(bad[:20]))
        signed = sign(app)
        files = write_zip(stage, out)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("%s: %d files, %.1f MB, from %s" % (out, len(files), os.path.getsize(out) / 1e6, build))
    print("  signed ad hoc: %d binaries and the app; not notarized" % signed)
    print("  python %s (%s), %s" % (mr.PYTHON_VERSION, PBS_TAG, ", ".join(w[0] for w in WHEELS)))
    print("  runtime/tools: %d files" % len(tools))
    print("  game-data scan: clean")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--manifest", metavar="OUT", required=True, help="write the Mac's recomplauncher.json here")
    a = ap.parse_args()
    with open(a.manifest, "w", encoding="utf-8", newline="\n") as f:
        f.write(mac_manifest())
    return 0


if __name__ == "__main__":
    sys.exit(main())
