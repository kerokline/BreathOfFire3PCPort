#!/usr/bin/env python
"""The Android APK's interpreter and importer: python.org's CPython for Android, cut, and our tools.

    python tools/android_payload.py --out build-android/python [--abis arm64-v8a,x86_64]
                                    [--downloads DIR] [--openssl] [--check-only]

docs/android-install-round.md, wave I1, unit I1-i (seams 1 and 8). The game's
APK carries the importer the computers run (tools/importer.py) and the
interpreter that runs it (the owner's call 1: python.org's CPython 3.14
Android package). Android/app/build.gradle runs this before a build of the
game's flavour; nothing it writes is in the repository.

What it writes under --out:

  downloads/        python.org's two packages and the licence texts, each
                    pinned by sha256 below; fetched once, then read from
                    here (a build with no network works once they are here)
  <abi>/prefix/     the package for that ABI, unpacked: the headers and
                    libpython3.14.so that cmake/android_python.cmake compiles
                    and links the interpreter's start against
  assets/bof3x-python/common.zip      what both ABIs share: the standard
                    library (cut, below), the runner (android/python/), our
                    tools (make_release.reached_tools(), one list with the
                    Windows release) and the files they read (SHIPPED_DATA)
  assets/bof3x-python/<abi>.zip       libpython3.14.so, the extension modules
                    (lib-dynload, cut), and the three files of the standard
                    library that name the ABI (_sysconfigdata*, _sysconfig_vars*,
                    build-details.json)
  assets/bof3x-python/payload.id      the sha256 of the zips' contents: the
                    app unpacks again when it changes, and only then
  assets/licenses/python/             the notices of what the zips carry

The zips are written with fixed times and in a fixed order, so the same
inputs give the same zips and the same payload.id, and a rebuild with no
change leaves the device's unpacked copy alone. The step is skipped when the
inputs' digest is the one recorded beside the zips.

The cut: the standard library less what a setup on the device cannot reach
(the test suite, IDLE, Tk, pip's bootstrap, the REPL, the documentation
topics, the build's Makefile folder, SQLite, curses), and the extension
modules less the test modules, SQLite, SSL, the remote debugger and, unless
--openssl, OpenSSL's _hashlib (hashlib falls back to CPython's own
_sha2, _md5, _sha1, _blake2, _sha3: measured equal in unit I1-i's run).
Anything not named stays: the whole pure library is about 2.6 MB packed.

The same scan as the Windows release (make_release.scan): no file of a
game-data kind and no file fixtures.toml catalogues goes into a zip.
"""
import argparse
import hashlib
import io
import json
import os
import re
import shutil
import sys
import tarfile
import zipfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import make_release   # noqa: E402  reached_tools(), fetch(), sha_file(), scan()
from build_reuse import SHIPPED_DATA   # noqa: E402

# python.org's Android packages (docs/android-install-round.md 8.2). The
# sha256 of each is python.org's: the digest in its .sigstore bundle, read
# 2026-12-14 (unit I0-p downloaded them; I1-i read the bundles' digests).
PYTHON_VERSION = "3.14.11"
PYTHON_XY = "3.14"
PACKAGES = {
    "arm64-v8a": ("aarch64-linux-android", "7d4ee7897a964d7045a4f0938d19491583a5e747165d69ad25dfa038189e8ab4"),
    "x86_64": ("x86_64-linux-android", "01b813a6500a0408a5294883dec293ccd8aff1c8a906e4701aa097176c4b0cd0"),
}
PACKAGE_URL = "https://www.python.org/ftp/python/{v}/python-{v}-{t}.tar.gz"

# The notices of what the zips carry, at the versions the packages were built
# from (the package's android.py names its dependencies: bzip2-1.0.8,
# libffi-3.4.4, openssl-3.5.10, xz-5.4.6, zstd-1.6.0; sqlite is not carried).
# (file in assets/licenses/python/, url, sha256, needed only with --openssl).
# CPython's own LICENSE.txt is the package's file and is not fetched.
_CPY = "https://raw.githubusercontent.com/python/cpython/v%s/" % PYTHON_VERSION
NOTICES = [
    # "Licenses and Acknowledgements for Incorporated Software": mimalloc, SipHash, dtoa, the Mersenne
    # Twister, cfuhash, libmpdec, expat, libffi, zlib, the Zstandard bindings, asyncio, GUS, ...
    ("cpython-incorporated-software.rst", _CPY + "Doc/license.rst",
     "8a7329b25131f64b2bea284155f0824876b1af9f4a2f970e6335751d97dfa6dd", False),
    # HACL*: the hash modules (_sha2, _md5, _sha1, _sha3, _blake2, _hmac); MIT, in each file's head.
    ("hacl-star-MIT.txt", _CPY + "Modules/_hacl/Hacl_Hash_SHA2.c",
     "f8af382de7e29a73c726f9c70770498ddd99e2c4702489ed6e634f0b68597c95", False),
    ("expat-COPYING.txt", _CPY + "Modules/expat/COPYING",
     "31b15de82aa19a845156169a17a5488bf597e561b2c318d159ed583139b25e87", False),
    ("bzip2-LICENSE.txt", "https://sourceware.org/git/?p=bzip2.git;a=blob_plain;f=LICENSE;hb=bzip2-1.0.8",
     "c6dbbf828498be844a89eaa3b84adbab3199e342eb5cb2ed2f0d4ba7ec0f38a3", False),
    ("xz-COPYING.txt", "https://raw.githubusercontent.com/tukaani-project/xz/v5.4.6/COPYING",
     "29a1e305b2e34eefe5d4602d00cde1d528b71c5d9f2eec5106972cf6ddb6f73f", False),
    ("zstd-LICENSE.txt", "https://raw.githubusercontent.com/facebook/zstd/v1.6.0/LICENSE",
     "7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8", False),
    ("libffi-LICENSE.txt", "https://raw.githubusercontent.com/libffi/libffi/v3.4.4/LICENSE",
     "2c9c2acb9743e6b007b91350475308aee44691d96aa20eacef8e199988c8c388", False),
    ("openssl-LICENSE.txt", "https://raw.githubusercontent.com/openssl/openssl/openssl-3.5.10/LICENSE.txt",
     "7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a", True),
]

# The cut of the pure library: top-level names under lib/python3.14.
STDLIB_DROP = {"test", "idlelib", "tkinter", "turtledemo", "turtle.py", "ensurepip", "venv", "pydoc_data",
               "__phello__", "__hello__.py", "site-packages", "_pyrepl", "sqlite3", "curses", "lib-dynload",
               "LICENSE.txt"}
STDLIB_DROP_RE = re.compile(r"^config-\d+\.\d+-.*$")            # the build's Makefile and Setup files
ABI_FILES_RE = re.compile(r"^(_sysconfig(data_|_vars_)_android_.*\.(py|json)|build-details\.json)$")   # one per ABI
# The cut of lib-dynload, by the module's name before its first dot.
DYNLOAD_DROP_RE = re.compile(r"^(_test.*|_ctypes_test|xx.*|_xxtestfuzz|_sqlite3|_ssl|_remote_debugging)$")
OPENSSL_MODULES = {"_hashlib"}
LIBS = ["libpython%s.so" % PYTHON_XY]
OPENSSL_LIBS = ["libcrypto_python.so"]

# Our own files for the device: the runner the native start imports.
HOST_DIR = os.path.join(ROOT, "android", "python")
ZIP_TIME = (2026, 1, 1, 0, 0, 0)
FORMAT = 1           # this layout's version, in the inputs' digest


def unpack(abi, out, downloads):
    """<out>/<abi>/prefix from the pinned package; returns its path."""
    triplet, sha = PACKAGES[abi]
    name = "python-%s-%s.tar.gz" % (PYTHON_VERSION, triplet)
    tgz = make_release.fetch(PACKAGE_URL.format(v=PYTHON_VERSION, t=triplet), name, sha, downloads)
    top = os.path.join(out, abi)
    stamp = os.path.join(top, "unpacked.sha256")
    prefix = os.path.join(top, "prefix")
    if os.path.isfile(stamp) and open(stamp).read().strip() == sha and \
            os.path.isfile(os.path.join(prefix, "lib", "libpython%s.so" % PYTHON_XY)):
        return prefix
    shutil.rmtree(top, ignore_errors=True)
    os.makedirs(top)
    with tarfile.open(tgz) as t:
        # prefix/ alone; its links (libsqlite3.so.0 and the like, none the payload takes) are left out:
        # a Windows checkout cannot always make them.
        members = [m for m in t.getmembers()
                   if (m.name[2:] if m.name.startswith("./") else m.name).startswith("prefix/")
                   and not (m.issym() or m.islnk())]
        t.extractall(top, members=members, filter="data")
    with open(stamp, "w") as f:
        f.write(sha + "\n")
    return prefix


def stdlib_files(prefix):
    """(path in the zip under lib/python3.14/, file) of the cut pure library, sorted; and the ABI's own files."""
    lib = os.path.join(prefix, "lib", "python" + PYTHON_XY)
    common, own = [], []
    for top in sorted(os.listdir(lib)):
        if top in STDLIB_DROP or STDLIB_DROP_RE.match(top):
            continue
        p = os.path.join(lib, top)
        if os.path.isfile(p):
            (own if ABI_FILES_RE.match(top) else common).append((top, p))
            continue
        for d, dirs, fs in os.walk(p):
            dirs[:] = sorted(x for x in dirs if x != "__pycache__")
            for f in sorted(fs):
                q = os.path.join(d, f)
                common.append((os.path.relpath(q, lib).replace(os.sep, "/"), q))
    return common, own


def dynload_files(prefix, openssl):
    d = os.path.join(prefix, "lib", "python" + PYTHON_XY, "lib-dynload")
    got = []
    for f in sorted(os.listdir(d)):
        mod = f.split(".")[0]
        if DYNLOAD_DROP_RE.match(mod) or (mod in OPENSSL_MODULES and not openssl):
            continue
        got.append(("lib/python%s/lib-dynload/%s" % (PYTHON_XY, f), os.path.join(d, f)))
    for lib in LIBS + (OPENSSL_LIBS if openssl else []):
        got.append(("lib/" + lib, os.path.join(prefix, "lib", lib)))
    return got


def tool_files():
    """(path in the zip, file): the reached tools, the runner and SHIPPED_DATA."""
    tools, _third = make_release.reached_tools()
    got = [("bof3x/tools/%s.py" % m, os.path.join(TOOLS, m + ".py")) for m in tools]
    for f in sorted(os.listdir(HOST_DIR)):
        if f.endswith(".py"):
            got.append(("host/" + f, os.path.join(HOST_DIR, f)))
    for rel in SHIPPED_DATA:
        p = os.path.join(ROOT, *rel.split("/"))
        if os.path.isdir(p):
            for d, dirs, fs in os.walk(p):
                dirs[:] = sorted(x for x in dirs if x != "__pycache__")
                for f in sorted(fs):
                    q = os.path.join(d, f)
                    got.append(("bof3x/" + os.path.relpath(q, ROOT).replace(os.sep, "/"), q))
        elif os.path.isfile(p):
            got.append(("bof3x/" + rel, p))
        else:
            raise SystemExit("%s: SHIPPED_DATA names it and it is not in the tree" % rel)
    return got, tools


def write_zip(path, entries):
    """A zip of entries in the given order, deflated, with fixed times: the same entries give the same bytes."""
    tmp = path + ".part"
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for arc, src in entries:
            zi = zipfile.ZipInfo(arc, ZIP_TIME)
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            with open(src, "rb") as f:
                z.writestr(zi, f.read())
    os.replace(tmp, path)


def digest_entries(entries):
    h = hashlib.sha256()
    for arc, src in entries:
        h.update(arc.encode() + b"\0" + make_release.sha_file(src).encode() + b"\n")
    return h.hexdigest()


def notices(downloads, out_dir, prefix, openssl):
    """assets/licenses/python/: CPython's LICENSE.txt from the package, the fetched notices and an index."""
    shutil.rmtree(out_dir, ignore_errors=True)
    os.makedirs(out_dir)
    shutil.copy2(os.path.join(prefix, "lib", "python" + PYTHON_XY, "LICENSE.txt"),
                 os.path.join(out_dir, "cpython-LICENSE.txt"))
    nd = os.path.join(downloads, "notices")
    for name, url, sha, ossl in NOTICES:
        if ossl and not openssl:
            continue
        p = make_release.fetch(url, name, sha, nd)
        with open(p, "rb") as f:
            data = f.read()
        if name.startswith("hacl-star"):
            end = data.index(b"*/")                # the MIT notice is the file's first comment
            data = data[:end + 2] + b"\n"
        with open(os.path.join(out_dir, name), "wb") as f:
            f.write(data)
    with open(os.path.join(out_dir, "README.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(INDEX.format(v=PYTHON_VERSION, openssl=OPENSSL_LINE if openssl else NO_OPENSSL_LINE))


INDEX = """Third-party software in assets/bof3x-python/ (the importer that runs on the device)
==================================================================================

python.org's CPython {v} for Android (arm64-v8a and x86_64), the standard
library cut to what a setup can reach, unmodified. Licence: the PSF License
Agreement, cpython-LICENSE.txt (the package's own LICENSE.txt). CPython
incorporates code under other permissive licences; CPython's own list of
them, with each notice, is cpython-incorporated-software.rst (Doc/license.rst
of the same release): among them mimalloc and SipHash (libpython), David
Gay's dtoa, the Mersenne Twister (_random), cfuhash, libmpdec (_decimal),
expat (pyexpat; also expat-COPYING.txt), libffi (_ctypes), the Zstandard
bindings (_zstd) and asyncio.

The hash modules (_md5, _sha1, _sha2, _sha3, _blake2, _hmac) are HACL*'s
code, MIT: hacl-star-MIT.txt.

Libraries the package's extension modules are linked with, at the versions
its android.py names:
  bzip2 1.0.8 (_bz2)        bzip2-LICENSE.txt (BSD-style)
  xz 5.4.6, liblzma (_lzma) xz-COPYING.txt (liblzma: public domain)
  zstd 1.6.0 (_zstd)        zstd-LICENSE.txt (BSD-3-Clause; zstd is offered
                            under BSD or GPL-2.0, taken under BSD)
  libffi 3.4.4 (_ctypes)    libffi-LICENSE.txt (MIT)
{openssl}
zlib is the device's own (libz.so of Android), not carried.

The tools under bof3x/ and host/ are this project's own files (its LICENSE).
"""
OPENSSL_LINE = "  OpenSSL 3.5.10 (_hashlib) openssl-LICENSE.txt (Apache License 2.0)\n"
NO_OPENSSL_LINE = "  (No OpenSSL: hashlib uses CPython's own hashes.)\n"


def check_so(entries):
    """Every carried ELF is ours to load from the app's files folder: 64-bit, and an Android build."""
    for arc, src in entries:
        if arc.endswith(".so"):
            with open(src, "rb") as f:
                head = f.read(5)
            if head != b"\x7fELF\x02":
                raise SystemExit("%s: not a 64-bit ELF" % arc)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True)
    ap.add_argument("--abis", default="arm64-v8a,x86_64")
    ap.add_argument("--downloads", help="where the pinned downloads are kept (default OUT/downloads)")
    ap.add_argument("--openssl", action="store_true", help="carry OpenSSL's _hashlib (3.4 MB for two ABIs)")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    downloads = os.path.abspath(a.downloads or os.path.join(out, "downloads"))
    abis = [x for x in a.abis.split(",") if x]
    for abi in abis:
        if abi not in PACKAGES:
            raise SystemExit("no python.org package for the ABI %r (have %s)" % (abi, ", ".join(PACKAGES)))

    prefixes = {abi: unpack(abi, out, downloads) for abi in abis}
    commons, owns = {}, {}
    for abi, prefix in prefixes.items():
        commons[abi], owns[abi] = stdlib_files(prefix)
    first = abis[0]
    for abi in abis[1:]:          # the pure library must be the same for every ABI, or one zip cannot serve
        if [x[0] for x in commons[abi]] != [x[0] for x in commons[first]] or \
                digest_entries(commons[abi]) != digest_entries(commons[first]):
            raise SystemExit("the pure standard library of %s differs from %s's" % (abi, first))
    tools, names = tool_files()
    common = [("lib/python%s/%s" % (PYTHON_XY, arc), p) for arc, p in commons[first]] + tools
    per_abi = {abi: [("lib/python%s/%s" % (PYTHON_XY, arc), p) for arc, p in owns[abi]]
               + dynload_files(prefixes[abi], a.openssl) for abi in abis}
    for abi in abis:
        check_so(per_abi[abi])

    assets = os.path.join(out, "assets")
    pay = os.path.join(assets, "bof3x-python")
    inputs = hashlib.sha256(json.dumps([FORMAT, PYTHON_VERSION, a.openssl, abis, digest_entries(common)]
                                       + [digest_entries(per_abi[x]) for x in abis]).encode()
                            + open(os.path.abspath(__file__), "rb").read()).hexdigest()
    stamp = os.path.join(out, "payload.inputs")
    if os.path.isfile(stamp) and open(stamp).read().strip() == inputs and os.path.isfile(os.path.join(pay, "payload.id")):
        print("android_payload: unchanged (%s)" % open(os.path.join(pay, "payload.id")).read().strip())
        return 0

    shutil.rmtree(assets, ignore_errors=True)
    os.makedirs(pay)
    stage = os.path.join(out, "scan")              # make_release.scan walks a folder: the zips' files, by link or copy
    shutil.rmtree(stage, ignore_errors=True)
    for arc, src in common + [e for abi in abis for e in per_abi[abi]]:
        dst = os.path.join(stage, *arc.split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if not os.path.exists(dst):
            shutil.copyfile(src, dst)
    bad = make_release.scan(stage)
    shutil.rmtree(stage, ignore_errors=True)
    if bad:
        raise SystemExit("refusing the payload: game data in it:\n  " + "\n  ".join(bad))

    write_zip(os.path.join(pay, "common.zip"), common)
    for abi in abis:
        write_zip(os.path.join(pay, abi + ".zip"), per_abi[abi])
    pid = hashlib.sha256()
    for f in ["common.zip"] + [abi + ".zip" for abi in abis]:
        pid.update(f.encode() + b"\0" + make_release.sha_file(os.path.join(pay, f)).encode() + b"\n")
    payload_id = "%s-%s" % (PYTHON_VERSION, pid.hexdigest()[:32])
    with open(os.path.join(pay, "payload.id"), "w", newline="\n") as f:
        f.write(payload_id + "\n")
    notices(downloads, os.path.join(assets, "licenses", "python"), prefixes[first], a.openssl)
    with open(stamp, "w") as f:
        f.write(inputs + "\n")
    sizes = ", ".join("%s %d" % (f, os.path.getsize(os.path.join(pay, f))) for f in sorted(os.listdir(pay)))
    print("android_payload: %s; %d tools, %d files in common.zip; %s" % (payload_id, len(names), len(common), sizes))
    return 0


if __name__ == "__main__":
    sys.exit(main())
