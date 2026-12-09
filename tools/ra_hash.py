"""RetroAchievements' fingerprint of the player's own US PlayStation disc, worked out at setup.

RetroAchievements names a game by a hash of its disc. For a PlayStation disc
the rule (rcheevos' rc_hash_psx, src/hash/rc_hash_disc.c, read at the commit
cmake/rl_achievements.cmake pins) is the MD5 of:

    the boot file's name, as SYSTEM.CNF's BOOT line gives it after "cdrom:"
    and any backslashes, up to a space or a ";"
    then the boot file's bytes: 2048 (its header) and the size its PS-X EXE
    header states at +28

The importer runs this on the US disc (build psx-us) alone, from the disc the
player gave, and writes the result to the cache's manifest as

    [retroachievements]
    build = "psx-us"
    hash = "<32 hex digits>"

The launcher hands the hash to the game (BOF3X_RA_HASH), whose library asks
RetroAchievements for the game of that hash. No hash is written for any other
disc, and none is ever taken from a list: it is the hash of the bytes the
player owns (docs/retroachievements-feasibility.md 7, the owner's call 3;
docs/achievements-round.md C1 item 6).

    python tools/ra_hash.py <disc>                 print the disc's hash
    python tools/ra_hash.py <disc> --cache <dir>   and write it to <dir>/manifest.toml
"""
import argparse
import hashlib
import os
import re
import struct
import sys

BUILD = "psx-us"            # the one build this is worked out for
TABLE = "[retroachievements]"


def boot_name(cnf):
    """The boot file's name from SYSTEM.CNF's bytes, by rc_hash_find_playstation_executable's
    steps, or None when no BOOT line names one."""
    text = cnf.split(b"\0", 1)[0].decode("latin1")
    for line in text.split("\n"):
        m = re.match(r"\s*BOOT\s*=\s*(.*)", line)
        if not m:
            continue
        rest = m.group(1)
        if rest.startswith("cdrom:"):
            rest = rest[len("cdrom:"):]
        rest = rest.lstrip("\\")
        name = re.match(r"[^\s;]*", rest).group(0)
        return name or None
    return None


def psx_hash(disc):
    """The hash of a psx_disc.Disc. SystemExit when the disc does not have what the rule reads."""
    if "SYSTEM.CNF" not in disc.files:
        raise SystemExit("ra_hash: the disc has no SYSTEM.CNF")
    name = boot_name(disc.read("SYSTEM.CNF"))
    if not name or name not in disc.files:
        raise SystemExit("ra_hash: SYSTEM.CNF names no boot file that is on the disc (%r)" % name)
    body = disc.read(name)
    if body[:7] != b"PS-X EX":
        raise SystemExit("ra_hash: %s has no PS-X EXE header" % name)
    size = struct.unpack_from("<I", body, 28)[0] + 2048
    if size > len(body):
        raise SystemExit("ra_hash: %s states %d bytes and the file holds %d" % (name, size, len(body)))
    return hashlib.md5(name.encode("latin1") + body[:size]).hexdigest()


def record(sources, out):
    """For the importer's build: the [retroachievements] table appended to out/manifest.toml when
    the US PlayStation disc is among `sources`. Returns the hash, or None."""
    src = next((s for s in sources if s.id == BUILD and hasattr(s, "build")), None)
    if src is None:
        return None
    return write(out, psx_hash(src.build.disc))


def write(out, digest):
    """The table in out/manifest.toml: appended, in place of an earlier one."""
    path = os.path.join(out, "manifest.toml")
    with open(path, "r", newline="", encoding="utf-8") as f:
        text = f.read()
    # An earlier table: from its comment line, when it has one, to the next table or the end.
    text = re.sub(r"\n(?:#[^\n]*\n)?" + re.escape(TABLE) + r"\n(?:(?!\[)[^\n]*\n)*", "\n", text)
    lines = ["", "# RetroAchievements' hash of the player's own US PlayStation disc (tools/ra_hash.py).",
             TABLE, 'build = "%s"' % BUILD, 'hash = "%s"' % digest]
    with open(path, "w", newline="\n", encoding="utf-8") as f:
        f.write(text.rstrip("\n") + "\n" + "\n".join(lines) + "\n")
    print("  retroachievements  the %s disc's hash, written to the manifest" % BUILD)
    return digest


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("disc", help="the US PlayStation disc: a .cue or a .bin")
    ap.add_argument("--cache", help="write the hash to this cache's manifest.toml")
    a = ap.parse_args()
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import importer
    ident = importer.identify(a.disc)
    if not ident or ident[0] != BUILD:
        raise SystemExit("ra_hash: %s is not the US PlayStation disc (%s): no hash is made for another disc"
                         % (a.disc, ident[0] if ident else "not a build fixtures.toml catalogues"))
    src = importer.open_source(a.disc)
    digest = psx_hash(src.build.disc)
    print(digest)
    if a.cache:
        write(a.cache, digest)


if __name__ == "__main__":
    main()
