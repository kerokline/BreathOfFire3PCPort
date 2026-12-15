#!/usr/bin/env python
"""The unified-data importer: recipes, identity, plan, cache, verify.

docs/importer.md; docs/unified-data-plan.md section 3 (step 2). One recipe
file per target build says, for every chunk of every container, which
held builds carry it byte for byte and how to get it out of each. The
importer resolves every chunk against the player's ordered sources and writes
one cache: `base/` (language-neutral) and `loc/<tag>/` (a BCP 47 tag from
fixtures.toml: zh-CN, en-US, en-150, ...), each a tree of
ordinary DAT containers, plus a manifest recording where every chunk came
from.

    python tools/importer.py recipes  --dat DAT --disc JP --disc US ... [--out recipes/pc-zh.toml]
    python tools/importer.py identify [--json] PATH ...
    python tools/importer.py sources  --home HOME list [--json] | add PATH [--json] | remove PATH
    python tools/importer.py setup    --home HOME [--json-progress [--permille]] [--ffmpeg FFMPEG] [--second-rows]
    python tools/importer.py build    --source PATH [--source PATH ...] [--preset NAME] [--lang TAG ...]
                                      [--opt LAYER ...] [--no-opt LAYER ...] --out CACHE
    python tools/importer.py verify   --cache CACHE
    python tools/importer.py check    (CI: the recipes against fixtures/, no game data)
    python tools/importer.py opt-recipes --dat DAT --disc JP --disc US --disc PSPJP --disc PSPEU
    python tools/importer.py install  --cache CACHE --game DIR [--lang TAG ...] [--opt LAYER ...] [--no-opt LAYER ...]
    python tools/importer.py stale    --home HOME | --cache CACHE   (the pieces this release would make differently)

`recipes` is the generator: it hashes every section of every disc given
(type-1 sections also decoded, tools/type1.py), and every PC chunk is looked up
by its hash, so **every source a recipe names is a proven byte-for-byte match**.
A chunk no disc carries keeps the PC install as its only source; its class
(region_diff.py's, PC against JP) decides its layer. Besides `copy` and
`type1`, three transforms make a disc a source of what the port changed
(`widen` the enemy tables, whose names go to the language layer; `icons`;
`ryud`; `hold`, docs/arena-edits.md), and a PSX disc's own section can stand in (`own`) where the PC kept
Japan's language or drew its own art, or edited an arena - docs/importer-transforms.md (step 3).
recipes/prefer.toml lists the port changes the owner has decided to take from a disc instead
(the base policy, DIV-0115: the JP disc's form where it is a source; docs/disc-data-inventory.md 9).
`build` also writes base/exe/, BOF3.exe's .data in the PC's layout, from the
PC's executable or else the first disc (tools/exe_tables.py, docs/exe-import.md,
step 8; from a disc the data pointers rebuilt by the map run backwards,
docs/exe-import-engine.md). `--lang` builds loc/<tag>/ with tools/loc_build.py: against the PC's
DAT/ and BOF3.exe when both are sources, else disc-only against the cache's own
base/ (docs/loc-build-disc-only.md). `opt/<name>/` layers carry a PSP disc's content changes the player may
turn on, and `area4-walls` a Western PSX disc's walls in area 4 (DIV-0080),
built and installed by default when such a disc is given (`--no-opt` leaves it
out) (recipes/opt.toml, docs/opt-layers.md, step 4); `--preset` is a named
source order plus layers; `install` copies a cache's layers into a game's DAT/
under the overlay names the engine walks. The recipe holds names,
indices, sizes and hashes - never bytes - so it is committed. The cache is game
data: it lives outside the repo or under analysis/ (CLAUDE.md rule 1).
"""
import argparse
import collections
import contextlib
import datetime
import hashlib
import json
import os
import re
import struct
import sys
import time
import tomllib

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import dat          # noqa: E402
import exe_tables   # noqa: E402
import psp_exe      # noqa: E402  (the manifest's exe_tables_from, docs/psp-image.md)
import language_tags  # noqa: E402  (the retired bare codes, DIV-0005)
import type1        # noqa: E402
import vag          # noqa: E402  (wave-from-vag, docs/sound-import.md)
import xa           # noqa: E402  (wave-from-xa)
import at3          # noqa: E402  (psp-at3, docs/psp-only-build.md 2.1.1)
from build_reuse import Step, progress, read_rows, run_tool, take, tree_digest, write_rows   # noqa: E402  (IDEAS I42, HANDOFF 11)
import seq          # noqa: E402  (base/bgm/, docs/seq-import.md)
import ppms         # noqa: E402  (base/bgm/ from a PSP disc, docs/psp-music.md)
import psp_standins  # noqa: E402  (a PSP-only base, docs/psp-stand-ins.md)
import psp_layers   # noqa: E402  (the suites' engine half: opt/ layers beside a PSX base, docs/launcher-suites.md 9)
import ra_hash      # noqa: E402  (the manifest's [retroachievements], docs/achievements-round.md C1 item 6)

RECIPE = os.path.join(ROOT, "recipes", "pc-zh.toml")
PREFER = os.path.join(ROOT, "recipes", "prefer.toml")
PAL_BANKS = os.path.join(ROOT, "recipes", "pal-banks.toml")
PAL_BUILDS = ("psx-eu-en", "psx-fr", "psx-de")   # the European PlayStation releases (region-diff.md 8.4)
TARGET = "pc-zh"
# The order a recipe lists a chunk's disc sources in; the player's source
# order, not this, decides which one is used.
DISC_ORDER = ("psx-jp", "psx-us", "psx-eu-en", "psx-fr", "psx-de", "psp-jp", "psp-eu")
TEXT_CLASSES = ("text", "layout+text")


def sha(b):
    return hashlib.sha256(b).hexdigest()


# ---------------------------------------------------------------- identity

def _fixtures():
    with open(os.path.join(ROOT, "fixtures.toml"), "rb") as f:
        return tomllib.load(f)


def tag_of(bid):
    """A build's language tag (fixtures.toml `tag`, BCP 47): the name of its
    language layer."""
    return next(b["tag"] for b in _fixtures()["build"] if b["id"] == bid)


def primary(tag):
    return tag.split("-", 1)[0].lower()


def _manifest_rows(rel):
    with open(os.path.join(ROOT, rel), newline="") as f:
        return {n: (int(s), h) for n, s, h in (l.split("\t") for l in f.read().replace("\r\n", "\n").splitlines())}


def identify(path):
    """(build id, artifact name) when a path matches a catalogued per-file
    manifest whole, or (a single file) a catalogued artifact's sha256; None
    otherwise. Unknown builds import nothing."""
    import region_diff
    if os.path.isfile(path) and not re.search(r"\.(cue|bin|iso|chd)$", path, re.I):
        with open(path, "rb") as f:
            h = sha(f.read())
        for b in _fixtures()["build"]:
            for name, art in b.get("artifacts", {}).items():
                if art.get("sha256") == h:
                    return b["id"], name
        return None
    trees = {}
    for b in _fixtures()["build"]:
        for name, art in b.get("artifacts", {}).items():
            if "manifest" not in art:
                continue
            if os.path.isdir(path) != (art.get("match") is not None):
                continue
            m = art.get("match")
            if m not in trees:
                body = region_diff.manifest(path, m)[0]
                trees[m] = {n: (int(s), h) for n, s, h in (l.split("\t") for l in body.splitlines() if l)}
            if trees[m] == _manifest_rows(art["manifest"]):
                return b["id"], name
    return None


def in_any_case(folder, name):
    """folder/name, or on a case-sensitive system the entry of `folder` that
    is `name` in another case: a PC game folder as the player copied it
    (`dat/`, `area000.dat`), whose names the recipes spell in upper case.
    Windows opens any case, so there it is always the first path."""
    p = os.path.join(folder, name)
    if os.path.exists(p):
        return p
    try:
        return next((os.path.join(folder, e) for e in sorted(os.listdir(folder)) if e.lower() == name.lower()), p)
    except OSError:
        return p


class PcSource:
    def __init__(self, bid, path):
        self.id, self.path, self._cache = bid, path, {}

    def chunks(self, name):
        if name not in self._cache:
            self._cache = {name: dat.load(in_any_case(self.path, name))}
        return self._cache[name]

    def get(self, name, slot, how):
        blob, chunks = self.chunks(name)
        c = chunks[slot]
        return blob[c.offset:c.offset + c.size]


class DiscSource:
    def __init__(self, bid, path):
        import region_diff
        self.id, self.path = bid, path
        self.build = region_diff.Build(bid, path)
        self._key, self._secs = None, None

    def sections(self, key):
        if key != self._key:
            self._key, self._secs = key, {s[0]: s for s in self.build.sections(key)}
        return self._secs

    def get(self, name, slot, how):
        _, key, idx = how
        b = self.sections(key)[idx][3]
        return TRANSFORMS[how[0]](b)


class ExeSource:
    def __init__(self, bid, path):
        self.id, self.path = bid, path


# ---------------------------------------------------------------- transforms
#
# Each takes one disc section and returns the PC's chunk, or None when the
# section is not that shape. The generator indexes every section through each
# (disc_index), so a recipe names a transform only where its output was hashed
# equal to the PC's chunk; the build hashes it again before writing.

# widen-enemy-names. The enemy table, AREAnnn's kind-0 chunk at 0xC2000 (the
# disc's 0x800E4000): a 0x48-byte header and eight records, on every disc of
# stride 0x88 with an 8-byte name first, on the PC of stride 0x8C with a
# 12-byte name (DAT_CONTAINER.md section 2). Past the names every byte is the
# same in all seven held builds, 200 of 200 tables (docs/importer-transforms.md
# section 2). The names are glyph codes of a language layer's own font
# (loc_build.encode_text, DIV-0053), so `base/` holds the table with every name
# blank and each language layer lays its names over it, one 12-byte kind-0
# chunk per record - the chunks loc_build.py already writes for en / fr / de / ja.
ENEMY_TAG, ENEMY_DEST, ENEMY_HEAD, ENEMY_COUNT = 0xC2000, 0x000E4000, 0x48, 8
DISC_STRIDE, DISC_NAME, PC_STRIDE, PC_NAME = 0x88, 8, 0x8C, 12


def widen_enemies(s):
    """A disc's enemy table in the PC's layout, every name blank."""
    if len(s) != ENEMY_HEAD + ENEMY_COUNT * DISC_STRIDE:
        return None
    return s[:ENEMY_HEAD] + b"".join(
        bytes(PC_NAME) + s[ENEMY_HEAD + k * DISC_STRIDE + DISC_NAME:ENEMY_HEAD + (k + 1) * DISC_STRIDE]
        for k in range(ENEMY_COUNT))


def split_enemies(c):
    """The PC's enemy table -> (it with every name blank, [(tag, 12-byte name)]
    for each record whose name field is not all zero)."""
    body, names = bytearray(c), []
    for k in range(ENEMY_COUNT):
        at = ENEMY_HEAD + k * PC_STRIDE
        if any(c[at:at + PC_NAME]):
            names.append((ENEMY_TAG + at, bytes(c[at:at + PC_NAME])))
            body[at:at + PC_NAME] = bytes(PC_NAME)
    return bytes(body), names


# respace-icons. FIRST's image page 0x080F0201: the port moved the seven
# item-type icons (24 x 24 px, 4 bpp, on a 24-px pitch along the page's top)
# to a 32-px pitch and changed no pixel (docs/importer-transforms.md section 4).
# In halfwords: 6 wide, from column 6i to 8i, rows 0..23; the page is two
# tiles of 32 x 32 halfwords side by side.
ICON_PAGE, ICONS, ICON_W, ICON_H, ICON_FROM, ICON_TO = 0x080F0201, 7, 6, 24, 6, 8
PAGE_COLS, TILE = 2, 0x800


def respace_icons(s):
    if len(s) % (PAGE_COLS * TILE):
        return None
    out = bytearray(s)
    for y in range(ICON_H):
        at = [(x // 32) * TILE + (y * 32 + x % 32) * 2 for x in range(PAGE_COLS * 32)]  # halfword x of row y
        row = [s[o:o + 2] for o in at]
        new = [b"\0\0"] * len(row)
        for i in range(ICONS):
            new[ICON_TO * i:ICON_TO * i + ICON_W] = row[ICON_FROM * i:ICON_FROM * i + ICON_W]
        for o, hw in zip(at, new):
            out[o:o + 2] = hw
    return bytes(out)


# The RYUD00..03 byte. Ryu's form data: the PC holds 0xFF where every disc
# holds 0xF7, at one offset, in all four files - unexplained (region-diff.md 9),
# but the PC's, so base/ carries it.
RYUD_BYTE, RYUD_WAS, RYUD_IS = 0x7ACE, 0xF7, 0xFF
RYUD_FILES = ("RYUD00", "RYUD01", "RYUD02", "RYUD03")


def ryud_byte(s):
    if len(s) <= RYUD_BYTE or s[RYUD_BYTE] != RYUD_WAS:
        return None
    return s[:RYUD_BYTE] + bytes([RYUD_IS]) + s[RYUD_BYTE + 1:]


# The 27A arenas' loop (docs/arena-edits.md section 4). An arena is three u32
# offsets, one bank per party member in the order its name's digits list them;
# a bank opens with four u32 offsets - images, palette, scripts, frame entries
# (Sprite_SetFrameQueueUpload reads [0], [8], [0xC]) - and its scripts are a
# u16 offset table, each script `frames, steps`, then (hold, frame) per step
# (sprite-draw-order.md, the animation script). Member A's bank in BPLD27A and
# BPLU27A holds two identical scripts, a loop of four frames at four ticks a
# step on every disc; the port held the second of them eight ticks a step - the
# arenas' only difference from the disc's decode.
HOLD_FILES, HOLD_BANK, HOLD_STEPS, HOLD_WAS, HOLD_IS = ("BPLD27A", "BPLU27A"), 2, 4, 4, 8   # bank 2: member A


def arena_bank(a, k):
    """(start, end) of the k-th bank of a decoded arena."""
    at = struct.unpack_from("<3I", a, 0)
    return at[k], (at[k + 1] if k < 2 else len(a))


def hold_loop(s):
    """A PSX disc's 27A arena, decoded, with the second of member A's two
    four-step loops held HOLD_IS ticks a step; None when it is not that shape."""
    try:
        a = type1.decode(s)
    except type1.Type1Error:
        return None
    return hold_arena(a)


def hold_arena(d):
    """hold_loop on an arena already decompressed (a PSP disc's, which ships it
    so; tools/psp_standins.py); None when it is not that shape."""
    a = bytearray(d)
    lo, hi = arena_bank(a, HOLD_BANK)
    scripts = lo + struct.unpack_from("<I", a, lo + 8)[0]
    n = struct.unpack_from("<H", a, scripts)[0] // 2
    loops = [scripts + o for o in struct.unpack_from("<%dH" % n, a, scripts)
             if a[scripts + o:scripts + o + 2] == bytes([HOLD_STEPS, HOLD_STEPS])
             and all(a[scripts + o + 2 + 2 * i:scripts + o + 4 + 2 * i] == bytes([HOLD_WAS, i]) for i in range(HOLD_STEPS))]
    if len(loops) != 2 or a[loops[0]:loops[0] + 2 + 2 * HOLD_STEPS] != a[loops[1]:loops[1] + 2 + 2 * HOLD_STEPS]             or not lo < loops[0] < loops[1] < hi:
        return None
    for i in range(HOLD_STEPS):
        a[loops[1] + 2 + 2 * i] = HOLD_IS
    return bytes(a)


TRANSFORMS = {"copy": lambda s: s, "type1": type1.decode, "widen": widen_enemies,
              "icons": respace_icons, "ryud": ryud_byte, "hold": hold_loop}


def open_source(path):
    ident = identify(path)
    if not ident:
        raise SystemExit("%s: not a build fixtures.toml catalogues whole - nothing is imported from it" % path)
    bid, art = ident
    if art == "exe":
        return ExeSource(bid, path)
    return (PcSource if os.path.isdir(path) else DiscSource)(bid, path)


# ---------------------------------------------------------------- the recipe generator

def disc_index(src):
    """sha256 -> [(how, emi key, section index)] for every section of a disc;
    a PSX type-1 section is indexed by its decode too (the PSP's ship
    decompressed under the same type number, region-diff.md 5.1)."""
    idx = collections.defaultdict(list)
    for key in sorted(src.build.emis):
        stem = key.rsplit("/", 1)[-1][:-4]
        for i, t, dest, b in src.build.sections(key):
            idx[sha(b)].append(("copy", key, i))
            if t == 1 and src.id.startswith("psx-"):
                idx[sha(type1.decode(b))].append(("type1", key, i))
            for how, wanted in (("widen", dest & 0x7FFFFFFF == ENEMY_DEST),
                                ("icons", t == 3 and dest == ICON_PAGE and stem == "FIRST"),
                                ("ryud", stem in RYUD_FILES),
                                ("hold", t == 1 and stem in HOLD_FILES and src.id.startswith("psx-"))):
                out = TRANSFORMS[how](b) if wanted else None
                if out is not None:
                    idx[sha(out)].append((how, key, i))
    return idx


def best(cands, stem, census_key, census_sec):
    """One locator among byte-identical candidates: the census's own pairing,
    then the same-named EMI, then the first."""
    for c in cands:
        if c[1] == census_key and c[2] == census_sec:
            return c
    same = [c for c in cands if c[1].rsplit("/", 1)[-1][:-4] == stem]
    return (same or cands)[0]


def classify_rows(region_json):
    """(DAT stem, chunk index) -> (class, what) from region_diff.py pc."""
    out = {}
    r = json.load(open(region_json))
    for key, rows in r["files"].items():
        stem = key.rsplit("/", 1)[-1][:-4]
        for row in rows:
            if row.get("b") is None:
                continue
            cls = "identical" if row["verdict"] == "identical" else row.get("class", "differs")
            out[(stem, row["b"])] = (cls, row.get("what", ""), key, row["a"])
    return out


TYPE1_EDITS = ("BPLD012", "BPLD015", "BPLD016", "BPLD27A", "BPLU27A", "START",
               "PL012", "PL025", "PL026", "PL247", "PL257", "PL267", "PL278", "PL27A")


# The world map's dial page (kind 1, tag 0x0A081000) in the 16 world-map
# areas: region_diff.py calls it "words painted on" by its destination, but
# the port's change is one 14-tile block, byte-identical in all 16, and it holds
# no Chinese - the keyboard controls legend (SPACE / X / ENTER keys with
# pictograms, for the PlayStation's buttons and words), the button glyphs
# removed, the gauge bar and the ENGINE / OVER HEAT frames restyled, their
# words English as on the JP disc (rendered and read, 2026-10-08,
# docs/importer.md section 3). Port art every language on the PC wants: base.
DIAL_PAGE = 0x0A081000

# DIVERGENCE DIV-0130 (GitHub issue #78): a disc's dial page bakes its release's
# default button into the legend's first two labels, where the code draws the
# live glyph of the save's words (WorldMap_DrawFrame: the frame, sprite 0, at
# (x, y); label 1 at x + 0x30, its glyph at x + 0x38, y + 8; label 2's at
# x + 0x38, y + 0x10). Over Japan's words a Western page shows two icons at
# once. The icon is baked twice: dim in the frame (u 56..63, v 8..24 - drawn
# always) and lit in labels 1 and 2 (u 16..23, v 88..104), each with the second
# icon's one-row shadow; the same place on every PSX and PSP page. Each block is
# repainted with the panel's background, the plain column beside it (u 64 and
# u 24 on every page), so the glyph is the one icon left, as the save's Config
# has it. The page is 32 x 32-halfword tiles, 16 across, from VRAM x 320; the
# sprites read it through texture page 0x9C (8-bit at x 768), so u 0 is byte
# 896 of a 1,024-byte row.
DIAL_ICON_CELLS = (((56, 64), (8, 25), 64), ((16, 24), (88, 105), 24))   # (u range, v range, background u)


def dial_icons_blank(body):
    """The disc's dial page with the legend's baked button icons painted over."""
    if len(body) != 128 * 2048:
        raise SystemExit("the dial page is %d bytes, not the 128 tiles every disc's is" % len(body))
    out = bytearray(body)

    def at(u, v):
        x = 896 + u
        return ((v // 32) * 16 + x // 64) * 2048 + (v % 32) * 64 + x % 64

    for us, vs, back_u in DIAL_ICON_CELLS:
        for v in range(*vs):
            back = out[at(back_u, v)]
            for u in range(*us):
                out[at(u, v)] = back
    return bytes(out)


def dial_icons_of(ch, body):
    """A stand-in's body as the cache keeps it: a disc's (PSX or PSP) dial page
    standing in for the port's with its baked icons painted over, anything else
    as it is. Only stand-ins reach here: the PC's own page has no baked icon.
    The class matters: four `language` stand-ins (other areas' pages) share the
    tag; `art` at that tag is the 16 world-map dial pages alone."""
    return dial_icons_blank(body) if is_dial_page(ch) else body


def is_dial_page(ch):
    return ch["kind"] == 1 and ch["tag"] == DIAL_PAGE and ch["class"] == "art"


# DIVERGENCE (button round's DIV-0135, docs/button-unification-round.md 3
# IC-W): the port's own dial page with a PSX disc's button shapes. The port's
# legend names keys - SPACE, X and ENTER, lit in the labels (u 11..34, v
# 88..112) and dim in the frame (u 51..74, v 8..32: the labels' place in sprite
# 0, u + 40, v - 80) - and blanked the 8 x 8 key-glyph sheet (u 64..95, v
# 80..111) the code still draws from. With a PSX disc among the sources, the
# key names are painted over with the panel and the disc's glyph sheet and its
# START (lit in label 3, u 12..27, v 106..112; dim in the frame, u 52..67, v
# 26..32) are laid in: the legend then shows the PlayStation's shapes for the
# buttons the save's Config holds (the owner's answer 2, 2026-10-17: the
# glyphs alone, no label text; the port's pictograms stay). The sheet and the
# START are byte-identical on the JP, EU, FR and DE pages of all 16 areas, and
# the US page's on area 16's (measured 2026-10-17), so any PSX disc gives the
# same page; a PSP page's sheet differs (404 of 1,024 bytes on area 16's) and
# is not taken. Five of the 16 pages (areas 19, 34, 66, 120, 123) have no
# sheet on any disc and no frame draws there: they keep the port's page. With
# no PSX disc the engine repaints the key names itself and draws the port's
# stand-ins (world_map.cpp, world_map_legend), by the same rule, checked
# against the same two hashes below.
#
# The repaint: the panel behind the key names is one index (0x0C) with a
# diagonal band of three (0x52, 0x54, 0x59) at its top left, running down to
# the left one texel a row; every other index in the two boxes is the key
# names' ink. Row by row from the top (the top rows hold no ink), an ink
# texel takes the texel up and to the right when that is panel, else the one
# above (panel by then) - so the band runs on under the words.
DIAL_PORT_BOXES = (((51, 75), (8, 33)), ((11, 35), (88, 113)))      # (u range, v range): the frame's, the labels'
DIAL_PORT_PANEL = (0x0C, 0x52, 0x54, 0x59)
DIAL_SHEET = ((64, 96), (80, 112))
DIAL_DISC_START = (((52, 68), (26, 33)), ((12, 29), (106, 113)))    # the frame's dim START, label 3's lit one
DIAL_DISC_PANEL = 0x5B
# FNV-1a 32 of the two boxes' texels, row by row, the frame's box first: the
# port's page (all 16 areas, measured 2026-10-17) and the same after the
# repaint. world_map.cpp checks the same two numbers against VRAM.
DIAL_PORT_FNV, DIAL_REPAINTED_FNV = 0x498B8D15, 0x0D297D59


def _dial_at(u, v):
    x = 896 + u
    return ((v // 32) * 16 + x // 64) * 2048 + (v % 32) * 64 + x % 64


def dial_boxes_fnv(body):
    h = 0x811C9DC5
    for us, vs in DIAL_PORT_BOXES:
        for v in range(*vs):
            for u in range(*us):
                h = ((h ^ body[_dial_at(u, v)]) * 0x01000193) & 0xFFFFFFFF
    return h


def dial_port_repaint(out):
    """The port's key names painted over with the panel, in place (a bytearray page)."""
    for us, vs in DIAL_PORT_BOXES:
        for v in range(vs[0] + 1, vs[1]):
            for u in range(*us):
                if out[_dial_at(u, v)] in DIAL_PORT_PANEL:
                    continue
                up_right = out[_dial_at(u + 1, v - 1)]
                out[_dial_at(u, v)] = up_right if up_right in DIAL_PORT_PANEL else out[_dial_at(u, v - 1)]


def dial_with_disc_shapes(pc, disc):
    """The port's dial page (`pc`) with its key names painted over and a PSX
    disc's (`disc`, that area's own section) glyph sheet and START laid in."""
    if len(pc) != 128 * 2048 or len(disc) != 128 * 2048:
        raise SystemExit("the dial page is not the 128 tiles every one is")
    if dial_boxes_fnv(pc) != DIAL_PORT_FNV:
        raise SystemExit("the PC's dial page is not the port's legend this rule was measured on (FNV %08X)"
                         % dial_boxes_fnv(pc))
    out = bytearray(pc)
    (u0, u1), (v0, v1) = DIAL_SHEET
    if any(out[_dial_at(u, v)] for v in range(v0, v1) for u in range(u0, u1)):
        raise SystemExit("the PC's dial page has a glyph sheet: not the port's blank one")
    if not any(disc[_dial_at(u, v)] for v in range(v0, v1) for u in range(u0, u1)):
        raise SystemExit("the disc's dial page has no glyph sheet")
    dial_port_repaint(out)
    if dial_boxes_fnv(out) != DIAL_REPAINTED_FNV:
        raise SystemExit("the repainted dial page is not the one the engine checks (FNV %08X)" % dial_boxes_fnv(out))
    for v in range(v0, v1):
        for u in range(u0, u1):
            out[_dial_at(u, v)] = disc[_dial_at(u, v)]
    for (a0, a1), (b0, b1) in DIAL_DISC_START:
        for v in range(b0, b1):
            if disc[_dial_at(a1, v)] != DIAL_DISC_PANEL:
                raise SystemExit("the disc's dial page has no plain panel right of START at v %d" % v)
            for u in range(a0, a1):
                t = disc[_dial_at(u, v)]
                if t != DIAL_DISC_PANEL:
                    out[_dial_at(u, v)] = t
    return bytes(out)


def dial_check():
    """The repaint on synthetic pages (no game data): the panel's band and
    random ink in both boxes below their top rows; after it no ink is left in
    either box, nothing outside them changed, every panel texel in them kept,
    and a second pass changes nothing. world_map.cpp's self-test runs the same
    cases."""
    import random
    rng, errs = random.Random(0x2468ACE1), []
    inside = {(u, v) for us, vs in DIAL_PORT_BOXES for v in range(*vs) for u in range(*us)}
    tops = {(u, vs[0]) for us, vs in DIAL_PORT_BOXES for u in range(*us)}
    area = [(u, v) for v in range(0, 120) for u in range(8, 80)]
    for _ in range(16):
        page = bytearray(128 * 2048)
        for u, v in area:
            band = u + v
            page[_dial_at(u, v)] = 0x52 if band < 70 else 0x59 if band < 76 else 0x54 if band < 80 else 0x0C
        for u, v in sorted(inside - tops):
            if rng.randrange(3) == 0:
                page[_dial_at(u, v)] = 0xD0 + rng.randrange(32)
        before = bytes(page)
        dial_port_repaint(page)
        for u, v in area:
            b, a = before[_dial_at(u, v)], page[_dial_at(u, v)]
            if (u, v) not in inside and b != a:
                errs.append("the dial repaint changed u %d v %d outside the boxes" % (u, v))
            elif (u, v) in inside and a not in DIAL_PORT_PANEL:
                errs.append("the dial repaint left ink at u %d v %d" % (u, v))
            elif (u, v) in inside and b in DIAL_PORT_PANEL and a != b:
                errs.append("the dial repaint changed the panel at u %d v %d" % (u, v))
        again = bytearray(page)
        dial_port_repaint(again)
        if again != page:
            errs.append("the dial repaint is not idempotent")
    return errs[:10]


def dial_disc_shapes(f, slot, ch, chunked, body):
    """The PC's own dial page as the cache keeps it: with the first PSX disc's
    shapes (dial_with_disc_shapes) when one is among the sources - (build,
    ("dial", EMI, section), page) - else None (the engine's stand-ins)."""
    if not is_dial_page(ch):
        return None
    for s in chunked:
        if not s.id.startswith("psx-"):
            continue
        for b, key, sec, h in owns_of(ch):
            if b != s.id:
                continue
            disc = s.get(f["name"], slot, ("copy", key, sec))
            if sha(disc) != h:
                raise SystemExit("%s chunk %d from %s's own section: hash differs from the recipe" % (f["name"], slot, b))
            (u0, u1), (v0, v1) = DIAL_SHEET
            if not any(disc[_dial_at(u, v)] for v in range(v0, v1) for u in range(u0, u1)):
                return None     # areas 19, 34, 66, 120, 123: no sheet on any disc, no frame draws there
            return s.id, ("dial", key, sec), dial_with_disc_shapes(body, disc)
    return None


def why_pc_only(stem, c, cls):
    """The reason a chunk has no disc source, in a few words."""
    if c.kind == 1 and c.tag == DIAL_PAGE and cls and cls[1] == "an area page (words painted on)":
        return "art", "the world map's dial page: the port's keyboard legend and gauge frames, no text"
    if c.kind == 2:
        return "bank", "audio bank: the disc's VAG samples as WAV (step 6, wave-from-vag)"
    if c.kind == 3:
        return "font", "the port's Chinese font (asset-loading-path.md section 2)"
    if cls is None:
        return "unpaired", "no census pair"
    k, what = cls[0], cls[1]
    if k == "layout" and stem in ARENA_FROM:
        return "pc-edit", "PL012's PC arena, which the port gives START (arena-edits.md 5)"
    if k == "layout" and stem in TYPE1_EDITS:
        return "pc-edit", "type 1 decoded, then members' animation scripts edited by the port (arena-edits.md)"
    return k, what


def toml_str(s):
    return json.dumps(s, ensure_ascii=False)


# The own-section stand-ins (docs/importer-transforms.md section 5). A chunk the
# PC carries as JP's bytes, or as the port's art, that a Western disc carries
# only in its own form: from that disc alone, the disc's own section at the
# same place stands in, at the PC's tag (the Western discs' kind-0 sections sit
# 0x8000 higher; the tag, not the destination, places a chunk). Allowed only
# for the kinds below, each hashed into the recipe per build.
OWN_WHY = {
    "language": "the disc's own language in a section the PC kept as Japan's: its plates, pages, glyph atlases",
    "page-clut": "the palette the disc's own repainted area page is drawn with",
    "div-0080": "AREA004's map band and placement map as every later disc has them: DIV-0080's walls already in",
    "port-art": "the disc's own dial page, the PlayStation's buttons where the port drew its keyboard legend",
    "arena": "the disc's own arena, decoded: the members' animation scripts as the PlayStation has them, where the port edited them",
    "start-arena": "PL012's arena, decoded from the disc, as the PC gives START (the port's choice)",
}
OWN_FROM = ("psx-jp", "psx-us", "psx-eu-en", "psx-fr", "psx-de")
# The port-edited arenas (docs/arena-edits.md): the stand-in is a type-1
# section, so it is decoded; START's is PL012's, as the PC has it.
OWN_TYPE1, ARENA_FROM = ("arena", "start-arena"), {"START": "PL012"}


def load_pairs(region_dir, discs):
    """{build: {(JP EMI key, JP section): region_diff.py pair row}} for every
    PSX disc but JP's own."""
    out = {}
    for s in discs:
        if s.id == "psx-jp" or s.id not in OWN_FROM:
            continue
        p = os.path.join(region_dir, "psx-jp_vs_%s.json" % s.id)
        if not os.path.exists(p):
            raise SystemExit("%s missing: python tools/region_diff.py pair psx-jp=JP %s=DISC --out %s" % (p, s.id, p))
        rows = {}
        for key, rs in json.load(open(p))["files"].items():
            for row in rs:
                if row.get("a") is not None and row.get("b") is not None:
                    rows[(key, row["a"])] = row
        out[s.id] = rows
    return out


def own_sections(c, k, jp_at, carried, discs, pairs, stem):
    """[(build, EMI key, section, sha256, why)] for each PSX disc that lacks the
    chunk but carries its own form of it (OWN_WHY)."""
    if k == "pc-edit":
        return arena_owns(discs, carried, stem)
    out = []
    for s in discs:
        if s.id not in OWN_FROM or s.id in carried or not jp_at:
            continue
        if s.id == "psx-jp":
            if k != "art":
                continue
            key, i, why = jp_at[0], jp_at[1], "port-art"
        else:
            row = pairs[s.id].get(tuple(jp_at))
            if not row:
                continue
            pc_class = row.get("class") if row["verdict"] != "identical" else None
            if k == "art":
                why = "port-art"
            elif pc_class == "text":
                why = "language"
            elif pc_class == "logic-data" and stem == "AREA004":
                why = "div-0080"
            elif pc_class == "art" and row.get("what") == "a CLUT section (palettes)":
                why = "page-clut"
            else:
                continue
            key, i = jp_at[0], row["b"]
        _, t, dest, b = s.sections(key)[i]
        if c.kind == 1 and (t != 3 or dest != c.tag):
            continue
        out.append((s.id, key, i, sha(b), why))
    return out


def arena_owns(discs, carried, stem):
    """The stand-ins of a port-edited arena: each PSX disc's one type-1 section
    of the same-named EMI (PL012's for START), hashed as decoded."""
    out = []
    want = ARENA_FROM.get(stem, stem)
    for s in discs:
        if s.id not in OWN_FROM or s.id in carried:
            continue
        found = [(key, i, b) for key in sorted(s.build.emis) if key.rsplit("/", 1)[-1][:-4] == want
                 for i, t, dest, b in s.sections(key).values() if t == type1.TYPE1]
        if len(found) != 1:
            raise SystemExit("%s: %d type-1 sections named %s on %s" % (stem, len(found), want, s.id))
        key, i, b = found[0]
        out.append((s.id, key, i, sha(type1.decode(b)), "start-arena" if stem in ARENA_FROM else "arena"))
    return out


def cmd_recipes(a):
    pc = open_source(a.dat)
    if pc.id != TARGET:
        raise SystemExit("%s is %s, not the %s DAT tree" % (a.dat, pc.id, TARGET))
    discs = [open_source(p) for p in a.disc]
    discs.sort(key=lambda s: DISC_ORDER.index(s.id) if s.id in DISC_ORDER else 99)
    print("indexing %s" % ", ".join(s.id for s in discs))
    idx = {s.id: disc_index(s) for s in discs}
    cls = classify_rows(a.region)
    pairs = load_pairs(a.pairs, discs)
    names = sorted(_manifest_rows("fixtures/pc-zh.DAT.files.tsv"))
    lines, stats = [], collections.Counter()
    for name in names:
        stem = name[:-4]
        blob, chunks = pc.chunks(name)
        lines.append("\n[[file]]\nname = %s\nchunks = [" % toml_str(name))
        rows_out = []
        for c in chunks:
            body = blob[c.offset:c.offset + c.size]
            h = sha(body)
            hb = None
            if c.kind == 0 and c.tag == ENEMY_TAG and c.size == ENEMY_HEAD + ENEMY_COUNT * PC_STRIDE:
                hb = sha(split_enemies(body)[0])
            row = cls.get((stem, c.index))
            ck, cs = (row[2], row[3]) if row else (None, None)
            src, primary = [], None
            for s in discs:
                cands = idx[s.id].get(hb or h)
                if cands:
                    loc = best(cands, stem, ck if s.id == "psx-jp" else None, cs)
                    if primary and any(c[1:] == primary for c in cands):
                        loc = next(c for c in cands if c[1:] == primary)  # one place on every disc, where it can be
                    primary = primary or loc[1:]
                    src.append([s.id] + list(loc))
            hows = {x[1] for x in src}
            if src:
                layer = "base"
                k, what = (row[0], row[1]) if row else ("identical", "")
                k = "disc" if k == "identical" else k
                if "type1" in hows:
                    k, what = "type1", ""
                elif "widen" in hows:
                    k, what = "enemy-table", "the stats in base/, the names in the language layer (widen-enemy-names)"
                elif "icons" in hows:
                    k, what = "pc-icons", "the item-type icons respaced 24 to 32 px by the port (respace-icons)"
                elif "ryud" in hows:
                    k, what = "pc-byte", "the disc's section with the PC's one byte at +0x7ACE (region-diff.md 9)"
                elif "hold" in hows:
                    k, what = "pc-hold", "type 1 decoded, the second of member A's two four-step loops held 8 ticks a step as the port has it (arena-edits.md 4)"
            else:
                k, what = why_pc_only(stem, c, row)
                layer = "loc/" + tag_of(TARGET) if (k in TEXT_CLASSES or c.kind == 3) else "base"
            jp = next((x[2:] for x in src if x[0] == "psx-jp"), None) or ((ck, cs) if k == "art" and ck else None)
            own = own_sections(c, k, jp, {x[0] for x in src}, discs, pairs, stem) if layer == "base" else []
            rows_out.append([c, h, hb, layer, k, what, src, primary, own])
        # a palette stands in only beside the area page it colours
        page = {o[0] for r in rows_out if r[0].kind == 1 for o in r[8] if o[4] == "language"}
        for r in rows_out:
            r[8] = [o for o in r[8] if o[4] != "page-clut" or o[0] in page]
            if len({o[4] for o in r[8]}) > 1:
                raise SystemExit("%s: one chunk with stand-ins of two kinds" % name)
        for c, h, hb, layer, k, what, src, primary, own in rows_out:
            stats[(layer, k, "disc" if src else "pc only")] += 1
            for o in own:
                stats[("own", o[0], o[4])] += 1
            fields = "kind = %d, tag = 0x%08X, size = %d, sha256 = %s, layer = %s, class = %s" % (
                c.kind, c.tag, c.size, toml_str(h), toml_str(layer), toml_str(k))
            if what:
                fields += ", what = %s" % toml_str(what)
            if hb and src:
                fields += ", base = %s, names = %s" % (toml_str(hb), toml_str("loc/" + tag_of(TARGET)))
            if src:
                at = [x for x in src if tuple(x[2:]) == tuple(primary)]
                alt = [x for x in src if tuple(x[2:]) != tuple(primary)]
                fields += ", emi = %s, on = [%s]" % (toml_str("%s#%d" % tuple(primary)),
                                                      ", ".join(toml_str("%s:%s" % (x[0], x[1])) for x in at))
                if alt:
                    fields += ", alt = [%s]" % ", ".join(toml_str("%s:%s:%s#%d" % tuple(x)) for x in alt)
            if own:
                fields += ", own = [%s], own_why = %s" % (
                    ", ".join(toml_str("%s:%s#%d:%s" % o[:4]) for o in own), toml_str(own[0][4]))
            lines.append("  { %s }," % fields)
        lines.append("]")
    head = [
        "# recipes/pc-zh.toml - GENERATED by `tools/importer.py recipes`; do not edit by hand.",
        "# Every chunk of the PC port's 742 DAT/ containers, in file order: kind, tag, size,",
        "# the sha256 of its payload, the cache layer it belongs to, why, and every held build",
        "# that carries it byte for byte - [build, how, EMI, section] with how `copy`,",
        "# `type1` (tools/type1.py), `widen`, `icons`, `ryud` or `hold` (importer.py's transforms) -",
        "# and last the PC install itself, [pc-zh, chunk, index]. `base` / `names`: the",
        "# enemy table's stats and where its names go; `own`: a disc's own section that",
        "# stands in when no source carries the chunk (docs/importer-transforms.md).",
        "# Hashes and indices only, no game data (CLAUDE.md rule 1). docs/importer.md.",
        "",
        "[meta]",
        "target = %s" % toml_str(TARGET),
        "generated = %s" % datetime.date.today().isoformat(),
        "builds = [%s]" % ", ".join(toml_str(s.id) for s in [pc] + discs),
        "classes = %s" % toml_str(os.path.basename(a.region)),
        "pairs = [%s]" % ", ".join(toml_str("psx-jp_vs_%s.json" % b) for b in sorted(pairs)),
    ]
    out = a.out or RECIPE
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(head + lines) + "\n")
    tot = sum(n for k, n in stats.items() if k[0] != "own")
    print("%s: %d files, %d chunks" % (out, len(names), tot))
    for (layer, k, s), n in sorted(stats.items()):
        print("  %-9s %-12s %-10s %5d" % (layer, k, s, n))


# ---------------------------------------------------------------- build

def load_recipe(path=None):
    with open(path or RECIPE, "rb") as f:
        return tomllib.load(f)


def load_prefer(path=None):
    """recipes/prefer.toml: {(file, kind, tag): row} - the chunks whose disc form the base
    policy takes ahead of the PC's (DIV-0115, docs/disc-data-inventory.md 9)."""
    path = path or PREFER
    if not os.path.exists(path):
        return {}
    with open(path, "rb") as f:
        rows = tomllib.load(f).get("prefer", [])
    return {(r["file"], r["kind"], r["tag"]): r for r in rows}


def prefer_sha(path=None):
    path = path or PREFER
    if not os.path.exists(path):
        return None
    with open(path, "rb") as f:
        return sha(f.read())


def preferred(f, slot, ch, chunked, prefer):
    """The base policy (recipes/prefer.toml): when the chunk has a row and a disc the row
    names is among the sources (the row's order), (build, ("prefer", EMI, section), payload,
    None) - the disc's section through the row's transform, hashed against the row; else None."""
    row = (prefer or {}).get((f["name"], ch["kind"], ch["tag"]))
    if not row:
        return None
    key, sec = row["emi"].rsplit("#", 1)
    for b in row["from"]:
        s = next((x for x in chunked if x.id == b), None)
        if s is None:
            continue
        body = s.get(f["name"], slot, (row["how"], key, int(sec)))
        if body is None or sha(body) != row["sha256"]:
            raise SystemExit("%s chunk %d from %s (prefer, %s): hash differs from recipes/prefer.toml"
                             % (f["name"], slot, b, row["how"]))
        return s.id, ("prefer", key, int(sec)), body, None
    return None


# ---------------------------------------------------------------- the PAL banks (D257)
#
# The owner's call of 2026-10-31: a European disc-only install takes its disc's
# own area banks. Eight area banks of the European PlayStation releases are the
# PAL sample swap (region-diff.md 8.4): wave-from-vag builds them faithfully,
# but not to the recipe's hash (the PC's, which is Japan's and the US's), so
# until now they were refused and those eight containers were not written.
# recipes/pal-banks.toml holds one row per such chunk - the European builds
# whose disc gives it, the section, the PAL bank's hash and the recipe hash it
# stands for - written by `importer.py pal-banks` from the discs. A row, not a
# second hash in recipes/pc-zh.toml: that file is generated from the PC's DAT/
# and the discs' sections (`recipes`), which never builds a bank, so a hash
# added there would not survive its next run, and a second hash alone could not
# say which releases it belongs to.

def load_pal_banks(path=None):
    """recipes/pal-banks.toml: {(file, kind, tag): row}, {} without the file."""
    path = path or PAL_BANKS
    if not os.path.exists(path):
        return {}
    with open(path, "rb") as f:
        rows = tomllib.load(f).get("pal", [])
    return {(r["file"], r["kind"], r["tag"]): r for r in rows}


def pal_bank(s, f, slot, ch, chunked, pal):
    """A European PSX disc's own area bank where recipes/pal-banks.toml has the
    chunk's row: (build, ("pal", EMI, section), payload, None), or None - no
    row, not a build the row names, or the PC's DAT/ among the sources (a PC
    install keeps the PC's banks, so only a disc-only install takes these).
    Built by wave-from-vag and hashed against the row; a mismatch, or a row
    written against another recipe, stops the build."""
    row = (pal or {}).get((f["name"], ch["kind"], ch["tag"]))
    if not row or s.id not in row["from"] or not hasattr(s, "build"):
        return None
    if any(isinstance(x, PcSource) for x in chunked):
        return None
    if row["for"] != ch["sha256"]:
        raise SystemExit("%s chunk %d: recipes/pal-banks.toml was written against another recipe - regenerate it "
                         "(importer.py pal-banks)" % (f["name"], slot))
    got = vag.bank_from_disc(s.build, f["name"], sum(1 for c in f["chunks"][:slot] if c["kind"] == 2))
    if got is None or "%s#%d" % got[:2] != row["emi"] or sha(got[2]) != row["sha256"]:
        raise SystemExit("%s chunk %d from %s (pal, wave-from-vag): not the bank recipes/pal-banks.toml records"
                         % (f["name"], slot, s.id))
    return s.id, ("pal", got[0], got[1]), got[2], None


def cmd_pal_banks(a):
    """recipes/pal-banks.toml from the European discs: every recipe `bank` chunk
    a disc builds to another hash than the recipe's. Hashes and indices only."""
    rec = load_recipe(a.recipe)
    discs = [open_source(p) for p in a.disc]
    if not discs or any(d.id not in PAL_BUILDS for d in discs):
        raise SystemExit("pal-banks takes the European PSX discs (%s) only" % ", ".join(PAL_BUILDS))
    rows = collections.OrderedDict()
    for f in rec["file"]:
        for slot, ch in enumerate(f["chunks"]):
            if ch.get("class") != "bank":
                continue
            ordinal = sum(1 for c in f["chunks"][:slot] if c["kind"] == 2)
            for d in discs:
                got = vag.bank_from_disc(d.build, f["name"], ordinal)
                if got is None or sha(got[2]) == ch["sha256"]:
                    continue
                key = (f["name"], ch["kind"], ch["tag"])
                row = rows.setdefault(key, dict(emi="%s#%d" % got[:2], sha256=sha(got[2]), sources=[]))
                if row["emi"] != "%s#%d" % got[:2] or row["sha256"] != sha(got[2]):
                    raise SystemExit("%s chunk %d: the European discs build two different banks" % (f["name"], slot))
                row["sources"].append(d.id)
                row["for"] = ch["sha256"]
    lines = [
        "# recipes/pal-banks.toml - the European PlayStation releases' own area banks (D257; written by",
        "# `tools/importer.py pal-banks` from the European discs, then read by `build`, `verify` and `check`).",
        "#",
        "# The owner's call of 2026-10-31: \"let's take the pal banks\" (docs/exe-gap-round.md 7). Eight area",
        "# banks of the European discs are the PAL sample swap (docs/region-diff.md 8.4): one sound replaced. A",
        "# disc-only install takes the European disc's own bank at that disc's place in the player's order (a",
        "# source before it that gives the recipe's bank wins), hashed against `sha256`; with the PC's DAT/",
        "# among the sources the PC's bank stays. `for` is the recipe's (the PC's) hash, so a row cannot outlive the",
        "# recipe it was written against. The manifest records such a chunk as `<build>:pal:<emi>`.",
        "# Names, indices and hashes only - no byte of the game (CLAUDE.md rule 1).",
    ]
    why = "the PAL sample swap of region-diff.md 8.4, the European disc's own bank (D257, the owner's call of 2026-10-31)"
    for (name, kind, tag), r in rows.items():
        lines += ["", "[[pal]]", "file = %s" % toml_str(name), "kind = %d" % kind, "tag = 0x%08X" % tag,
                  "from = [%s]" % ", ".join(toml_str(b) for b in PAL_BUILDS if b in r["sources"]),
                  "emi = %s" % toml_str(r["emi"]), "sha256 = %s" % toml_str(r["sha256"]),
                  "for = %s" % toml_str(r["for"]), "why = %s" % toml_str(why)]
    out = a.out or PAL_BANKS
    with open(out, "w", newline="\n", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    print("%s: %d rows from %s" % (out, len(rows), ", ".join(d.id for d in discs)))


def check_pal_banks(rec, path=None):
    """recipes/pal-banks.toml's shape against the recipe and fixtures.toml (no game data)."""
    errs = []
    try:
        pal = load_pal_banks(path)
    except (tomllib.TOMLDecodeError, KeyError) as e:
        return ["pal-banks.toml: %s" % e]
    builds = {b["id"] for b in _fixtures()["build"]}
    chunks = {(f["name"], c["kind"], c["tag"]): c for f in rec["file"] for c in f["chunks"]}
    for k, r in pal.items():
        name = "pal-banks.toml %s 0x%08X" % (k[0], k[2])
        c = chunks.get(k)
        if c is None or c.get("class") != "bank" or c["layer"] != "base":
            errs.append("%s: not a base/ bank chunk of the recipe" % name)
            continue
        if r.get("for") != c["sha256"]:
            errs.append("%s: `for` is not the recipe's hash - regenerate it (importer.py pal-banks)" % name)
        if not r.get("from") or any(b not in builds or b not in PAL_BUILDS for b in r["from"]):
            errs.append("%s: from %s - European PSX builds fixtures.toml holds" % (name, r.get("from")))
        if not re.fullmatch(r"[0-9a-f]{64}", r.get("sha256", "")) or r["sha256"] == c["sha256"]:
            errs.append("%s: sha256 not a hash, or the recipe's own" % name)
        if not re.fullmatch(r"[A-Z0-9_/]+\.EMI#\d+", r.get("emi", "")) or not r.get("why"):
            errs.append("%s: emi or why" % name)
    return errs


def check_prefer(rec, path=None):
    """recipes/prefer.toml's shape against the recipe and fixtures.toml (no game data)."""
    errs = []
    try:
        prefer = load_prefer(path)
    except (tomllib.TOMLDecodeError, KeyError) as e:
        return ["prefer.toml: %s" % e]
    builds = {b["id"] for b in _fixtures()["build"]}
    chunks = {(f["name"], c["kind"], c["tag"]): c for f in rec["file"] for c in f["chunks"]}
    for k, r in prefer.items():
        name = "prefer.toml %s 0x%08X" % (k[0], k[2])
        c = chunks.get(k)
        if c is None:
            errs.append("%s: no such chunk in the recipe" % name)
            continue
        if c["layer"] != "base" or "base" in c:
            errs.append("%s: not a base/ chunk (or an enemy table, whose names are the PC's)" % name)
        if not r.get("from") or any(b not in builds or not b.startswith("psx-") for b in r["from"]):
            errs.append("%s: from %s - PSX builds fixtures.toml holds" % (name, r.get("from")))
        if r.get("how") not in TRANSFORMS or r.get("how") == "copy" and c.get("class") == "type1":
            errs.append("%s: how %s" % (name, r.get("how")))
        if r.get("emi") != c.get("emi"):
            errs.append("%s: emi %s, the recipe's chunk is %s" % (name, r.get("emi"), c.get("emi")))
        if not re.fullmatch(r"[0-9a-f]{64}", r.get("sha256", "")) or r["sha256"] == c["sha256"]:
            errs.append("%s: sha256 not a hash, or the PC's own" % name)
        if not r.get("why"):
            errs.append("%s: no why" % name)
    return errs


def sources_of(ch):
    """A recipe chunk's sources: (build, how, EMI, section) for each disc,
    then (pc-zh, "chunk", None, None)."""
    out = []
    if "emi" in ch:
        key, sec = ch["emi"].rsplit("#", 1)
        for x in ch["on"]:
            b, how = x.split(":")
            out.append((b, how, key, int(sec)))
    for x in ch.get("alt", []):
        b, how, rest = x.split(":", 2)
        key, sec = rest.rsplit("#", 1)
        out.append((b, how, key, int(sec)))
    return out + [(TARGET, "chunk", None, None)]


def owns_of(ch):
    """A recipe chunk's stand-ins: (build, EMI, section, sha256)."""
    out = []
    for x in ch.get("own", []):
        b, rest = x.split(":", 1)
        at, h = rest.rsplit(":", 1)
        key, sec = at.rsplit("#", 1)
        out.append((b, key, int(sec), h))
    return out


def chunk_bytes(kind, tag, body):
    return struct.pack("<4I", kind, tag, len(body), 0) + body


# Why a chunk is still missing, by (layer, class): the build's report.
MISSING_WHY = {
    "bank": "audio banks, the disc's VAG samples as WAV: step 6 (wave-from-vag); from a PSP disc all but one bank in 16 containers, whose dropped tone only a PSX disc or the PC carries (psp-only-build.md 2.1)",
    "pc-edit": "the port's edits to type-1 arenas (arena-edits.md): the PC install, or a PSX disc's own arena standing in",
    "art": "the port's dial page: the PC install, or a PSX disc whose own page stands in",
    "enemy-names": "the enemy tables' Chinese names",
}
FROM_OTHER_BUILDS = "on builds not given (the recipe's `on`); a PSP disc's differ: step 4"


def get_chunk(f, slot, ch, chunked, prefer=None, pal=None):
    """(build, (how, EMI, section), payload, names): the base policy's disc form when
    recipes/prefer.toml lists the chunk and names a disc given (`prefer`); else from the
    first source in the player's order that the recipe lists - or, on a disc-only install,
    whose European disc's own bank recipes/pal-banks.toml records (`pal`, D257); else the
    first stand-in (own) in the player's order; else None. Every payload is hashed against
    the recipe, or the row that stands for it.
    `names` is the enemy table's [(tag, name)] when the PC gave it, else None."""
    got = preferred(f, slot, ch, chunked, prefer)
    if got:
        return got
    want = ch.get("base", ch["sha256"])
    for s in chunked:          # the player's order decides
        for src in sources_of(ch):
            if src[0] != s.id:
                continue
            body, names = s.get(f["name"], slot, src[1:]), None
            if "base" in ch and src[1] == "chunk":
                if sha(body) != ch["sha256"]:
                    raise SystemExit("%s chunk %d from %s: hash differs from the recipe" % (f["name"], slot, s.id))
                body, names = split_enemies(body)
            if sha(body) != want:
                raise SystemExit("%s chunk %d from %s (%s): hash differs from the recipe"
                                 % (f["name"], slot, s.id, src[1]))
            if s.id == TARGET and is_dial_page(ch):     # DIV-0135: a PSX disc's shapes on the port's page
                dial = dial_disc_shapes(f, slot, ch, chunked, body)
                if dial:
                    return dial + (None,)
            if "base" in ch and names is None:      # the names have one source: the PC's chunk
                pc = next((p for p in chunked if p.id == TARGET), None)
                if pc:
                    full = pc.get(f["name"], slot, ("chunk", None, None))
                    if sha(full) != ch["sha256"] or sha(split_enemies(full)[0]) != want:
                        raise SystemExit("%s chunk %d from %s: hash differs from the recipe" % (f["name"], slot, pc.id))
                    names = split_enemies(full)[1]
            return s.id, src[1:], body, names
        bank = vag.importer_source(s, f, slot, ch)      # wave-from-vag (docs/sound-import.md), hashed inside
        if bank:
            return bank[0], bank[1][1:], bank[2], None
        got = pal_bank(s, f, slot, ch, chunked, pal)    # D257: a European disc's own bank, disc-only
        if got:
            return got
    for s in chunked:
        for b, key, sec, h in owns_of(ch):
            if b != s.id:
                continue
            body = s.get(f["name"], slot, ("type1" if ch.get("own_why") in OWN_TYPE1 else "copy", key, sec))
            if sha(body) != h:
                raise SystemExit("%s chunk %d from %s's own section: hash differs from the recipe" % (f["name"], slot, b))
            return s.id, ("own", key, sec), dial_icons_of(ch, body), None
    # PSP discs alone (base_policy psp): the PSP's own section (docs/psp-stand-ins.md)
    got = psp_standins.stand_in(f, slot, ch, chunked)
    return got and got[:2] + (dial_icons_of(ch, got[2]),) + got[3:]


# ---------------------------------------------------------------- reuse (IDEAS I42)
#
# A setup that adds a source, or follows a new release, rebuilds the whole
# cache. The steps whose record still holds - the language layers, the
# PlayStation's sound effects, the PSP layers, the PlayStation's jingles - are
# taken from the previous cache instead. A step's record (tools/build_reuse.py
# Step) is what it was measured to read: the functions of tools/ that ran, the
# recipes and fixtures it opened, the sources it draws on and the cache files
# it builds against - so a release that changes none of those keeps it. The
# records are kept in <cache>/build-keys/, a folder nothing installs or walks;
# `importer.py stale` reads them for the launcher (HANDOFF item 11).

def snd_from_psx(sources, out, reuse=None):
    """xa.importer_snd, or the previous cache's base/snd/ when it was made
    from the same first PSX disc by the same code. Returns (snd, jingles):
    snd is xa.importer_snd's (or None without a PSX disc); jingles is
    (build id, "xa-clip", {name: sha256}, [why not], dir) or None.

    The 11 jingles (D255, DIV-0129, DIV-0150): xa.jingles writes them from the
    same disc as XA clip files (docs/psx-media-round.md 2.2; no ffmpeg). With
    no PC install among the sources they go in base/snd/, so the inn's and
    the camp's `OYASUMI` is there on a PSX-only install. With one they go in
    base/psx-jingles/, which only a chosen music source reads (BOF3X_MUSIC psx,
    psp or pc, DIV-0150): base/snd/ would otherwise put them over the
    install's own MP3s (SND/, docs/sound-import.md 7) wherever no source is
    chosen. The tuple ends with that folder."""
    disc = next((s for s in sources if s.id.startswith("psx-") and hasattr(s, "build")), None)
    if disc is None:
        return None, None
    pc = any(isinstance(s, PcSource) for s in sources)
    dst = os.path.join(out, "base", "snd")
    jdir = "base/psx-jingles" if pc else "base/snd"
    jdst = os.path.join(out, *jdir.split("/"))
    jingles = None
    with Step(out, reuse, "snd", "snd-xa", disc.id, ("pc " if pc else "") + "xa-clip") as st:
        src = st.previous(os.path.join("base", "snd"))
        if src:
            take(src, dst)
            jsrc = st.previous(os.path.join("base", "psx-jingles")) if pc else None
            if jsrc:
                take(jsrc, jdst)
            print("  base/snd  the previous cache's, made from %s the same way (not decoded again)" % disc.id)
            snd = (disc.id, len(os.listdir(dst)))
            rows = read_rows(reuse, "snd") or []
            jingles = (disc.id, "xa-clip", {r[0]: r[1] for r in rows if len(r) == 2},
                       [r[0] for r in rows if len(r) == 1], jdir)
        else:
            snd = xa.importer_snd(sources, out)
            written, skipped = xa.jingles(disc.path, jdst)
            jingles = (disc.id, "xa-clip", written, skipped, jdir)
    if jingles:
        write_rows(out, "snd", [(n, h) for n, h in sorted(jingles[2].items())] + [(w,) for w in jingles[3]])
    return snd, jingles


@contextlib.contextmanager
def timed(what):
    """A build step's wall time, as a `time` line after its own lines
    (IDEAS I42: where a setup's minutes go). setup.log keeps them."""
    t = time.perf_counter()
    try:
        yield
    finally:
        time_line(what, t)


def time_line(what, since):
    print("  time      %-28s %7.1f s" % (what, time.perf_counter() - since), flush=True)


def _build_base(a):
    """build's first part, measured as the step `base`: the sources identified,
    the recipe and the base policy read, every base and layer chunk written."""
    rec = load_recipe(a.recipe)
    sources = [open_source(p) for p in a.source]
    if len({(s.id, type(s)) for s in sources}) != len(sources):
        raise SystemExit("two sources are the same build")
    if a.preset:
        sources, lang, opt = resolve_preset(a.preset, sources)
        a.lang, a.opt = a.lang + [x for x in lang if x not in a.lang], a.opt + [x for x in opt if x not in a.opt]
    discs = {s.id for s in sources if isinstance(s, DiscSource)}
    if getattr(a, "psp_available", False):
        a.opt = a.opt + [n for n in psp_available(sources, a.opt_recipe) if n not in a.opt]
    a.opt = default_opt(a.opt, a.no_opt, lambda name: bool(discs & set(DEFAULT_OPT[name])))
    a.opt, tg_opt = psp_layers.take(a.opt, sources)     # recipes/psp-layers.toml's layers, not opt.toml's
    print("sources, in order: %s" % ", ".join("%s (%s)" % (s.id, s.path) for s in sources))
    chunked = [s for s in sources if not isinstance(s, ExeSource)]
    prefer = load_prefer(getattr(a, "prefer", None))
    pal = load_pal_banks(getattr(a, "pal_banks", None))
    assets, missing, used = [], collections.Counter(), collections.Counter()
    written, blocked = collections.Counter(), collections.Counter()
    t_chunks = time.perf_counter()
    for i, f in enumerate(rec["file"]):
        progress("chunks", i, len(rec["file"]))
        layers, tails = collections.OrderedDict(), collections.defaultdict(list)
        lacks = collections.defaultdict(set)
        for slot, ch in enumerate(f["chunks"]):
            got = get_chunk(f, slot, ch, chunked, prefer, pal)
            layers.setdefault(ch["layer"], [])
            if "names" in ch:
                layers.setdefault(ch["names"], [])
            if not got:
                missing[(ch["layer"], ch["class"])] += 1
                lacks[ch["layer"]].add(ch["class"])
                layers[ch["layer"]].append(None)
                assets.append((f["name"], slot, ch["layer"], None, ch["sha256"]))
                continue
            bid, how, body, names = got
            used[(bid, ch["layer"], how[0] if how[0] in ("own", "prefer", "dial", "pal") else "")] += 1
            layers[ch["layer"]].append(chunk_bytes(ch["kind"], ch["tag"], body))
            h = ch.get("base", ch["sha256"]) if how[0] not in ("own", "prefer", "dial", "pal") else sha(body)
            assets.append((f["name"], slot, ch["layer"], (bid,) + how, h))
            if "names" in ch:
                if names is None:          # from a disc: the stats only
                    missing[(ch["names"], "enemy-names")] += 1
                    lacks[ch["names"]].add("enemy-names")
                    tails[ch["names"]].append(None)
                else:
                    tails[ch["names"]] += [chunk_bytes(0, t, n) for t, n in names]
                    assets.append((f["name"], slot, ch["names"], (bid, "names", None, None),
                                   sha(b"".join(n for _, n in names))))
        for layer, parts in layers.items():
            parts = parts + tails[layer]
            if any(p is None for p in parts):
                blocked[(layer, " + ".join(sorted(lacks[layer])))] += 1
                continue          # a container is written whole or not at all
            d = os.path.join(a.out, layer, "dat")
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, f["name"]), "wb") as fh:
                fh.write(b"".join(parts))
            written[layer] += 1
    time_line("base and layer chunks", t_chunks)
    return rec, sources, tg_opt, assets, missing, used, written, blocked


def cmd_build(a):
    # Each part a measured step (tools/build_reuse.py): what it ran and read is kept in
    # build-keys/, for `stale` and the next setup's reuse (HANDOFF item 11).
    with Step(a.out, None, "base", *a.source):
        rec, sources, tg_opt, assets, missing, used, written, blocked = _build_base(a)
    reuse = getattr(a, "reuse", None)
    with timed("base/snd"):
        snd, psx_jingles = snd_from_psx(sources, a.out, reuse)
        psp_snd = None
        if not snd:     # no PSX disc: the PSP's, by the player's ffmpeg
            with Step(a.out, None, "snd-psp", *(s.id for s in sources)):
                psp_snd = at3.importer_snd(sources, a.out)
    with timed("base/bgm"):
        with Step(a.out, None, "bgm", *(s.id for s in sources)):
            bgm = seq.importer_bgm(sources, a.out) or ppms.importer_bgm(sources, a.out)   # no PSX: the PSP's
    # base/exe/ (docs/exe-import.md): from the PC's executable when given, else the first disc.
    # Before the languages: a disc-only language layer is built against it.
    exe_src = next((s for s in sources if isinstance(s, ExeSource)), None) or \
        next((s for s in sources if isinstance(s, DiscSource)), None)
    with timed("base/exe"):
        with Step(a.out, None, "exe", exe_src.id if exe_src else "none"):
            exe = exe_tables.build_from(exe_src.path, exe_src.id, a.out) if exe_src else None
    if exe:
        print("  base/exe  from %-9s data.bin %s" % exe)
    with timed("loc (every language)"):
        loc_assets = build_languages(a.lang, sources, a.out, reuse)
    with timed("opt"):
        # taken from the previous cache when built the same way: the layers asked for, from the same discs
        with Step(a.out, reuse, "opt", "opt", *a.opt, *(s.id for s in sources)) as st:
            opt_assets = read_rows(reuse, "opt") if st.previous() else None
            if opt_assets is not None and all(os.path.isdir(os.path.join(reuse, "opt", n)) for n in a.opt):
                for name in a.opt:
                    take(os.path.join(reuse, "opt", name), os.path.join(a.out, "opt", name))
                    print("  opt/%-16s the previous cache's, built the same way" % name)
            else:
                st.adopted = None       # a record without its rows or layers: built again, and measured
                opt_assets = build_opt(a.opt, sources, a.out, a.opt_recipe)
        write_rows(a.out, "opt", opt_assets)
    with Step(a.out, None, "manifest"):
        write_manifest(a.out, a.recipe or RECIPE, rec, sources, assets, loc_assets, opt_assets, a.opt_recipe, exe,
                       bgm, psp_snd, getattr(a, "prefer", None), psx_jingles)
        ra_hash.record(sources, a.out)    # [retroachievements]: the US PlayStation disc's hash, that disc alone
    with timed("base/fmv"):
        with Step(a.out, None, "fmv", *(s.id for s in sources)):   # measured even when kept: its own rule decides
            fmv_build(sources, a.out, reuse)   # base/fmv/ (docs/fmv-import.md); its [fmv] after the manifest
    with timed("psp layers"):
        psp_layers.build(tg_opt, sources, a.out, reuse)   # opt/psp-music etc.; its [psp_layers] after that
    for (bid, layer, own), n in sorted(used.items()):
        print("  %-9s from %-9s %5d chunks%s" % (layer, bid, n, {
            "own": " (its own sections standing in)",
            "prefer": " (the base policy's disc form, recipes/prefer.toml)",
            "pal": " (the European disc's own area banks, recipes/pal-banks.toml, D257)",
            "dial": " (the port's dial page with this disc's button shapes, DIV-0135)"}.get(own, "")))
    for layer, n in sorted(written.items()):
        print("  %-9s %d containers written" % (layer, n))
    if snd:
        print("  base/snd  from %s: %d files (wave-from-xa)" % snd)
    if psp_snd and psp_snd[1]:
        print("  base/snd  from %s: %d files (psp-at3, %s)" % (psp_snd[0], len(psp_snd[2]), psp_snd[1]))
    for why in (psp_snd[3] if psp_snd else []):
        print("  base/snd  not written: %s" % why)
    if psx_jingles and psx_jingles[1]:
        print("  %s  from %s: %d jingles (psx-xa-clip)" % (psx_jingles[4], psx_jingles[0], len(psx_jingles[2])))
    for why in (psx_jingles[3] if psx_jingles else []):
        print("  base/snd  not written: %s" % why)
    if bgm:
        print("  base/bgm  from %s: %d files (%s)" % (bgm[0], len(bgm[1]), "ppms.py" if bgm[0].startswith("psp-") else "seq.py"))
    if missing:
        print("  missing (no source given carries them):")
        for (layer, k), n in sorted(missing.items()):
            why = ("the Chinese layer: the PC install only; not needed unless %s is played" % layer[4:]
                   if layer == "loc/" + tag_of(TARGET) else MISSING_WHY.get(k, FROM_OTHER_BUILDS))
            print("    %-9s %-12s %5d  %s" % (layer, k, n, why))
        print("  containers not written, by what they lack:")
        for (layer, k), n in sorted(blocked.items()):
            print("    %-9s %5d  %s" % (layer, n, k))
    print("manifest: %s" % os.path.join(a.out, "manifest.toml"))


def resolve_languages(asked, sources):
    """Each --lang to (tag, donor): a tag (`en-150`) is the disc whose
    fixtures.toml tag it is, exactly (docs/importer.md section 5,
    docs/importer-transforms.md section 7). The bare codes of before
    2026-10-08 (`en`, fr, de, ja) are retired and refused (DIV-0005,
    tools/language_tags.py). tools/loc_build.py reads a PSX disc or a PSP
    disc, over the PC install as over a disc-only cache; a PSX disc of a tag
    wins over a PSP disc of the same tag (docs/loc-build-psp.md; over the PC
    install since 2026-11-23, section 12 there)."""
    donors = [s for s in sources if isinstance(s, DiscSource) and s.id.startswith("psx-")]
    donors += [s for s in sources if isinstance(s, DiscSource) and s.id.startswith("psp-")]
    out = {}
    for want in asked:
        language_tags.refuse_retired(want, "--lang")
        d = next((s for s in donors if tag_of(s.id) == want), None)
        if not d:
            have = ", ".join("%s (%s)" % (s.id, tag_of(s.id)) for s in donors) or "none"
            raise SystemExit("--lang %s: no PSX or PSP disc given carries it; the discs given: %s" % (want, have))
        out[tag_of(d.id)] = d
    return sorted(out.items(), key=lambda kv: (primary(kv[0]) != "en", kv[0]))


def _place(src, dst):
    """The player's file at dst in build_languages' scratch game: a symlink,
    else a hard link, else a copy. Windows refuses a symlink without Developer
    Mode or the privilege (WinError 1314) and a hard link across volumes; a
    copy always works. tools/loc_build.py only writes new <tag>.* files beside
    these, never through them, so a link cannot change the player's tree."""
    import shutil
    src = os.path.abspath(src)
    try:
        os.symlink(src, dst)
        return
    except OSError:
        pass
    try:
        os.link(src, dst)
        return
    except OSError:
        pass
    shutil.copy2(src, dst)


def build_languages(asked, sources, out, reuse=None):
    """loc/<tag>/ for each language asked for, built by tools/loc_build.py
    from its donor disc (resolve_languages) against the PC's own containers
    and BOF3.exe - exactly the overlays it writes into a game's DAT/, so the
    engine reads them unchanged. English goes first: the French and German
    title menus borrow its CONFIG row (loc_build.build_title).

    With neither the PC's DAT/ nor its BOF3.exe among the sources, the layer is
    built disc-only: `loc_build.py all --cache` against this cache's base/dat/
    and base/exe/, which the build has already written
    (docs/loc-build-disc-only.md: what differs from the PC build, and why).

    `reuse`: a previous cache whose layer is taken when built under the same
    key - the donor, the PC sources, the layers built before it in this run
    (the French and German borrow the English one's row), the code."""
    import shutil
    import tempfile
    pc = next((s for s in sources if isinstance(s, PcSource)), None)
    exe = next((s for s in sources if isinstance(s, ExeSource)), None)
    if not asked:
        return []
    if not pc and not exe:
        return build_languages_disc_only(asked, sources, out, reuse)
    if not (pc and exe):
        raise SystemExit("a language layer is built against the PC's DAT/ and BOF3.exe (give both as sources), "
                         "or against the disc alone (give neither)")
    assets = []
    with tempfile.TemporaryDirectory(prefix="bof3_loc_") as game:
        os.makedirs(os.path.join(game, "DAT"))
        _place(exe.path, os.path.join(game, "BOF3.exe"))
        for name in _manifest_rows("fixtures/pc-zh.DAT.files.tsv"):
            _place(in_any_case(pc.path, name), os.path.join(game, "DAT", name))
        for tag, donor in resolve_languages(asked, sources):
            t = time.perf_counter()
            d = os.path.join(out, "loc", tag, "dat")
            with Step(out, reuse, "loc-" + tag, "loc-pc", tag, donor.id, pc.id, exe.id,
                      tree_digest(os.path.join(out, "loc"))) as st:
                src = st.previous(os.path.join("loc", tag, "dat"))
                if src:
                    # the previous cache's layer, and in the game folder as loc_build would have left it,
                    # for a later layer that reads it (the French and German title menus)
                    take(src, d)
                    for name in os.listdir(d):
                        shutil.copyfile(os.path.join(d, name), os.path.join(game, "DAT", tag + "." + name))
                else:
                    r = run_tool(os.path.join(TOOLS, "loc_build.py"), ["all", "--disc", donor.path, "--build",
                                                                       donor.id, "--game", game, "--lang", tag])
                    if r.returncode:
                        raise SystemExit("loc_build.py --lang %s failed:\n%s%s" % (tag, r.stdout, r.stderr))
                    os.makedirs(d, exist_ok=True)
                    for f in sorted(os.listdir(os.path.join(game, "DAT"))):
                        if f.startswith(tag + "."):
                            shutil.copyfile(os.path.join(game, "DAT", f), os.path.join(d, f[len(tag) + 1:]))
            n = 0
            for name in sorted(os.listdir(d)):
                with open(os.path.join(d, name), "rb") as fh:
                    assets.append((name, "loc/" + tag, "%s:loc_build" % donor.id, sha(fh.read())))
                n += 1
            print("  loc/%-7s from %-9s %d containers (tools/loc_build.py%s)"
                  % (tag, donor.id, n, "; the previous cache's, built the same way" if src else ""))
            time_line("loc/" + tag, t)
    return assets


def build_languages_disc_only(asked, sources, out, reuse=None):
    """loc/<tag>/ from the donor disc against the cache's own base/ (DiscCache).
    `reuse`: a previous cache whose layer is taken when built under the same
    key - the donor, this cache's base/dat/ and base/exe/, the layers built
    before it in this run, the code."""
    assets = []
    base = None
    for tag, donor in resolve_languages(asked, sources):
        t = time.perf_counter()
        d = os.path.join(out, "loc", tag, "dat")
        if os.path.isdir(d):            # a rebuild: no container of an earlier layer left behind
            for f in os.listdir(d):
                os.remove(os.path.join(d, f))
        if base is None:                # what loc_build reads of this cache (DiscCache)
            base = (tree_digest(os.path.join(out, "base", "dat")), tree_digest(os.path.join(out, "base", "exe")))
        others = tree_digest(os.path.join(out, "loc"))
        with Step(out, reuse, "loc-" + tag, "loc-disc-only", tag, donor.id, *base, others) as st:
            src = st.previous(os.path.join("loc", tag, "dat"))
            if src:
                take(src, d)
            else:
                r = run_tool(os.path.join(TOOLS, "loc_build.py"), ["all", "--disc", donor.path, "--build", donor.id,
                                                                   "--cache", out, "--lang", tag])
                if r.returncode:
                    raise SystemExit("loc_build.py --cache --lang %s failed:\n%s%s" % (tag, r.stdout, r.stderr))
        names = sorted(os.listdir(d))
        for name in names:
            with open(os.path.join(d, name), "rb") as fh:
                assets.append((name, "loc/" + tag, "%s:loc_build-disc-only" % donor.id, sha(fh.read())))
        print("  loc/%-7s from %-9s %d containers (tools/loc_build.py, disc-only%s)"
              % (tag, donor.id, len(names), "; the previous cache's, built the same way" if src else ""))
        time_line("loc/" + tag, t)
    return assets


# The install's kind as a recorded fact (docs/exe-retire-round.md, X1): the
# launcher and the engine read it (common/cache_manifest.h ManifestInstallKind)
# where they once looked for BOF3.exe beside the game. "pc": the PC game's DAT/
# is a source - base/ and loc/zh-CN/ are its chunks, and setup lays the game
# folder from that PC folder; "disc": it is not - a disc (PlayStation or PSP) is
# the base and setup lays the game folder from the cache (install --base).
# BOF3.exe alone among discs is "disc": its .data makes base/exe/, not DAT/.
INSTALL_KIND_KEY = "install_kind"


def install_kind(sources):
    return "pc" if any(isinstance(s, PcSource) for s in sources) else "disc"


def write_manifest(out, recipe_path, rec, sources, assets, loc_assets=(), opt_assets=(), opt_recipe=None, exe=None,
                   bgm=None, psp_snd=None, prefer_path=None, psx_jingles=None):
    with open(recipe_path, "rb") as f:
        rsha = sha(f.read())
    psha = prefer_sha(prefer_path)
    lines = ["# The cache's provenance, written by tools/importer.py build. Every chunk: its",
             "# container, slot, layer, the build and recipe step it came from (`own`: that",
             "# disc's own section standing in; `prefer`: the base policy's disc form,",
             "# recipes/prefer.toml; `pal`: a European disc's own area bank,",
             "# recipes/pal-banks.toml; `names`: an enemy table's names), its hash.",
             "", "[meta]",
             "target = %s" % toml_str(rec["meta"]["target"]),
             "recipe_sha256 = %s" % toml_str(rsha)] + (
                 ["prefer_sha256 = %s" % toml_str(psha)] if psha else []) + [
             "built = %s" % toml_str(datetime.datetime.now().isoformat(timespec="seconds")),
             ""]
    lines += psp_standins.manifest_lines(sources)     # [build] base_policy: the launcher's key (LT)
    lines[-1:-1] = psp_exe.manifest_build(exe)        # [build] exe_tables_from, in the same table (docs/psp-image.md)
    lines[-1:-1] = ["%s = %s" % (INSTALL_KIND_KEY, toml_str(install_kind(sources)))]   # the same table (X1)
    for s in sources:
        lines += ["[[source]]", "build = %s" % toml_str(s.id), "path = %s" % toml_str(os.path.basename(os.path.normpath(s.path))), ""]
    lines += ["[cache]", "assets = ["]          # a table of its own, not the last [[source]]'s
    for name, slot, layer, src, h in assets:
        where = "" if not src else src[0] + ":" + src[1] + ("" if src[2] is None else ":%s#%d" % (src[2], src[3]))
        lines.append("  [%s, %d, %s, %s, %s]," % (toml_str(name), slot, toml_str(layer), toml_str(where), toml_str(h)))
    lines.append("]")
    if loc_assets:
        lines += ["", "# Language layers: whole overlay containers, as tools/loc_build.py writes them.", "overlays = ["]
        for name, layer, where, h in loc_assets:
            lines.append("  [%s, %s, %s, %s]," % (toml_str(name), toml_str(layer), toml_str(where), toml_str(h)))
        lines.append("]")
    if opt_assets:
        with open(opt_recipe or OPT_RECIPE, "rb") as f:
            osha = sha(f.read())
        lines += ["", "# Optional layers (opt/<name>/, docs/opt-layers.md): every chunk, its layer, its",
                  "# index in that layer's container, the build and what it was cut from, its hash.",
                  "opt_recipe_sha256 = %s" % toml_str(osha), "opt = ["]
        for name, layer, i, where, h in opt_assets:
            lines.append("  [%s, %s, %d, %s, %s]," % (toml_str(name), toml_str(layer), i, toml_str(where), toml_str(h)))
        lines.append("]")
    if bgm:
        lines += ["", "# base/bgm/: the disc's songs and banks (tools/seq.py, docs/seq-format.md): file, source, hash.",
                  "bgm = ["]
        for rel, where, h in bgm[1]:
            lines.append("  [%s, %s, %s]," % (toml_str(rel), toml_str(where), toml_str(h)))
        lines.append("]")
    if psp_snd and psp_snd[1]:
        lines += ["", "# base/snd/: the PSP's ATRAC3plus clips decoded by the player's ffmpeg (tools/at3.py,",
                  "# docs/psp-only-build.md 2.1.1); not the PC's bytes, so each file's own hash.", "[snd]",
                  "build = %s" % toml_str(psp_snd[0]), 'how = "psp-at3"', "ffmpeg = %s" % toml_str(psp_snd[1]),
                  "files = ["]
        for name, h in sorted(psp_snd[2].items()):
            lines.append("  [%s, %s]," % (toml_str(name), toml_str(h)))
        lines.append("]")
    if psx_jingles and psx_jingles[2]:
        lines += ["", "# The 11 jingles in `dir`: the disc's S_XA00.STR clips as XA clip files, undecoded",
                  "# (tools/xa.py jingles, D255 / DIV-0129); not the PC's bytes, so each file's own hash. base/snd",
                  "# on a PSX-only install; base/psx-jingles beside a PC install, read only under a chosen music",
                  "# source (DIV-0150).", "[snd_jingles]",
                  "build = %s" % toml_str(psx_jingles[0]), 'how = "psx-xa-clip"',
                  "dir = %s" % toml_str(psx_jingles[4]), "files = ["]
        for name, h in sorted(psx_jingles[2].items()):
            lines.append("  [%s, %s]," % (toml_str(name), toml_str(h)))
        lines.append("]")
    if exe:
        lines += ["", "# base/exe/data.bin: BOF3.exe's .data in the PC's layout (tools/exe_tables.py); the hash is the",
                  "# image's with its table files laid in (base/exe/tables/, docs/image-layer-round.md).", "[exe]",
                  "build = %s" % toml_str(exe[0]), 'file = "base/exe/data.bin"', "sha256 = %s" % toml_str(exe[1])]
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "manifest.toml"), "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


# ---------------------------------------------------------------- opt/ layers
#
# docs/opt-layers.md (unified-data step 4). A later build's content change the
# player may turn on (docs/unified-data-plan.md section 7): opt/<name>/dat/
# NAME.DAT, ordinary containers the engine walks after the language overlay
# (DIV-0086, BOF3X_OPT). A layer carries exactly the measured change, as
# sub-range chunks landing inside the base chunk they change: a kind-0 chunk at
# the base chunk's tag + the offset (LoadDatFile copies to the arena + tag), a
# kind-1 chunk at the tile rectangle of the tiles it replaces (the tag is a
# rectangle, asset-loading-path.md section 2), a kind-5 chunk on one name
# record (DIV-0008, record-granular since DIV-0086). recipes/opt.toml is
# generated (`opt-recipes`) from the player's discs: every chunk's hash, what
# it is cut from, and the hash of each base chunk it lands on with the layer
# laid over it (`composed`), so `verify` proves the composition with no disc.

OPT_RECIPE = os.path.join(ROOT, "recipes", "opt.toml")
PSP = ("psp-jp", "psp-eu")
CLUT_ROW, PAGE_TILE, BAND_GAP = 32, 0x800, 16
P6_DEST, CLUT_DEST, PAGE_DEST, BAND_DEST = 0x8002D800, 0x8002BE00, 0x0A081000, 0x80104000
# Stallion's palette rows (psp-stallion.md section 2): area 67 rows 6-7, area 166
# rows 0-7 of the 0x8002D800 section (PC tag 0xA000). The generator asserts the
# counts.
P6_ROWS = {"AREA067": [6, 7], "AREA166": list(range(8))}
# The demo's corner badge (Title_DrawBadge 0x4624F0: Title_Sprites entry 10, its
# CLUT word row 494, on the page 0x1A080400). Row 494 is the last 256-colour row
# of an area's 0x8002BE00 section (the section starts at row 483), and the areas
# of the demo fill the unused rows before it with the same palette. The PSP
# redrew the badge and its palette; the badge's page is not taken (a language
# page, OPT_EXCLUDED), so its palette is not taken either: on the PC's badge it
# drew the PSP's colours over the PlayStation's picture (DIV-0086, amended
# 2026-11-27). The palette is read from AREA004's section on each disc.
# The badge is a layer of its own per PSP disc instead (BADGE_LAYERS): the
# page's tiles in AREA004 (the demo's areas draw the badge from the page
# AREA004 loads) and the palette's rows in the demo's three areas, all from
# that one disc, since two of the page's tiles differ PSP-JP to PSP-EU (the
# mark beside the logo). The suite lists Japan's first, so Europe's lands on
# top when a cache holds both (the owner, 2026-11-27).
BADGE_EMI, BADGE_AT, BADGE_SIZE = "WORLD00/AREA004.EMI", (494 - 483) * 512, 512
BADGE_PAGE = 0x1A080400
BADGE_LAYERS = {"psp-badge-jp": "psp-jp", "psp-badge-eu": "psp-eu"}
BADGE_CLUT_EMIS = ("WORLD00/AREA002.EMI", "WORLD00/AREA004.EMI", "WORLD00/AREA031.EMI")
OPT_LAYERS = {
    "psp-art": "P6: Stallion's palettes, AREA067 rows 6-7 and AREA166 rows 0-7 of the 0x8002D800 "
               "section, as the PSP discs ship them (psp-stallion.md 2)",
    "psp-tiles": "the PSP's other art in the areas: the 0x0A081000 page tiles it redrew or blanked "
                 "(the port's own dial-page tiles kept) and the rows of the 0x8002BE00 palettes it changed",
    "psp-maps": "the PSP's edits to ten areas' map bands (0x80104000, PC tag 0xC8000): texture "
                "coordinates, tile words and cell-run records; no cell byte, no height (AREA004 is DIV-0080's)",
    "psp-names-en-150": "the PSP-EU's item and ability names where they differ from the US disc's "
                        "tables (P7: ability 116; three more abilities, four items)",
    "psp-names-ja-JP": "the PSP-JP's renamed ability 116 and key items 2, 5, 7, 9",
    "psp-badge-jp": "the demo's corner badge as the PSP-JP disc draws it: the 0x1A080400 page's tiles in "
                    "AREA004 and the badge's palette rows in AREA002, AREA004 and AREA031 (DIV-0249)",
    "psp-badge-eu": "the demo's corner badge as the PSP-EU disc draws it: the same tiles and rows from that disc",
    "area4-walls": "DIV-0080: AREA004's collision as the Western PSX discs ship it - the area block's whole "
                   "cell-byte plane (in PC tag 0xC8000) and the whole battle placement map (PC tag 0xC0800); "
                   "not the tile words or texture records",
}
# area4-walls (DIV-0080, docs/opt-layers.md section 1): from a Western PSX disc,
# not a PSP one. Two chunks: the area block's whole cell-byte plane
# (AreaMap_Bytes: 4 x the header's dword +0x14, width x depth bytes), so the
# later discs' re-texture of 30 cells (tile words, texture records) is not
# carried, and the whole placement map. Whole planes, not the differing bytes,
# so that no cell's place or value is in the recipe. JP's section is found by its
# destination, the Western twin by the same index, type and size (its kind-0
# sections sit 0x8000 higher).
WALLS_LAYER, WALLS_EMI, WALLS_DESTS = "area4-walls", "WORLD00/AREA004.EMI", (0x80104000, 0x8002A000)
WESTERN = ("psx-us", "psx-eu-en", "psx-fr", "psx-de")
OPT_SOURCES = PSP + WESTERN
# The layers on by default, each with the builds that carry it: `build` builds
# one whenever such a disc is among its sources, `install` installs one
# whenever the cache holds it, and the launcher plays one whenever it is
# installed and the ini's opt= is empty (src/launcher/config.h kOptDefault).
# `--no-opt NAME` leaves it out of a build or an install. DIV-0080's walls,
# on by default since 2026-10-10 (the owner's word).
DEFAULT_OPT = {WALLS_LAYER: WESTERN}


def default_opt(asked, without, have):
    """`asked` (--opt) plus each DEFAULT_OPT layer `have(name)` says is
    available, less `without` (--no-opt). A name in both lists, or one no
    layer has, is refused."""
    for name in without:
        if name not in OPT_LAYERS:
            raise SystemExit("--no-opt %s: no such layer; there are %s" % (name, ", ".join(OPT_LAYERS)))
        if name in asked:
            raise SystemExit("--opt %s and --no-opt %s together" % (name, name))
    out = list(asked)
    for name in DEFAULT_OPT:
        if name not in out and name not in without and have(name):
            out.append(name)
            print("  %s: on by default (--no-opt %s leaves it out)" % (name, name))
    return out
# A names layer: the PSP build it reads, the PSX build its records differ from,
# and its text's encoding (Japanese or not, loc_build.py's).
NAME_LAYERS = {"psp-names-en-150": ("psp-eu", "psx-us", False), "psp-names-ja-JP": ("psp-jp", "psx-jp", True)}
NAME_FILE, NAME_FIELD, NAME_ROOM = "FIRST.DAT", 16, 15


def _runs(idx, gap=0):
    """Sorted ints -> [(first, last)] runs, merging gaps of at most `gap`."""
    out = []
    for i in idx:
        if out and i - out[-1][1] <= gap + 1:
            out[-1][1] = i
        else:
            out.append([i, i])
    return [tuple(r) for r in out]


def badge_rows(jp, psp, badge):
    """The 32-byte rows of a palette section that hold the demo badge's palette:
    each whole 256-colour row that is the JP disc's badge palette on the JP side
    and the PSP's on the PSP side (`badge`, the two palettes)."""
    out = set()
    for at in range(0, len(jp) - BADGE_SIZE + 1, BADGE_SIZE):
        if (jp[at:at + BADGE_SIZE], psp[at:at + BADGE_SIZE]) == badge:
            out.update(range(at // CLUT_ROW, (at + BADGE_SIZE) // CLUT_ROW))
    return out


def opt_units(layer, kind, tag, jp, psp, pc, badge=None):
    """The chunks a layer carries for one section: [(kind, tag, at, size)], `at`
    a byte offset into the section. Where the PC's chunk is not the JP section
    (the port's dial page), a unit the port changed is not taken; nor is a
    palette row of the demo's badge (`badge`, BADGE_EMI's comment)."""
    if kind == 1:
        cols, x0, y0 = (tag >> 8) & 0xFF, tag >> 24, (tag >> 16) & 0xFF
        diff = [i for i in range(len(jp) // PAGE_TILE)
                if jp[i * PAGE_TILE:(i + 1) * PAGE_TILE] != psp[i * PAGE_TILE:(i + 1) * PAGE_TILE]
                and pc[i * PAGE_TILE:(i + 1) * PAGE_TILE] == jp[i * PAGE_TILE:(i + 1) * PAGE_TILE]]
        out = []
        for a, b in _runs(diff):
            while a <= b:            # one chunk per run within a page row
                e = min(b, a - a % cols + cols - 1)
                x, y, n = x0 + a % cols, y0 + a // cols, e - a + 1
                out.append((1, (x << 24) | (y << 16) | (n << 8) | (tag & 0xFF), a * PAGE_TILE, n * PAGE_TILE))
                a = e + 1
        return out
    if layer == "psp-maps":
        diff = [i for i in range(len(jp)) if jp[i] != psp[i] and pc[i] == jp[i]]
        return [(0, tag + a, a, b - a + 1) for a, b in _runs(diff, BAND_GAP)]
    left = badge_rows(jp, psp, badge) if badge else set()
    diff = [r for r in range(len(jp) // CLUT_ROW)
            if jp[r * CLUT_ROW:(r + 1) * CLUT_ROW] != psp[r * CLUT_ROW:(r + 1) * CLUT_ROW] and r not in left]
    return [(0, tag + a * CLUT_ROW, a * CLUT_ROW, (b - a + 1) * CLUT_ROW) for a, b in _runs(diff)]


def opt_layer_of(stem, t, dest):
    if t == 0 and dest == P6_DEST and stem in P6_ROWS:
        return "psp-art"
    if (t == 0 and dest == CLUT_DEST and stem.startswith("AREA")) or (t == 3 and dest == PAGE_DEST):
        return "psp-tiles"
    if t == 0 and dest == BAND_DEST and stem != "AREA004":
        return "psp-maps"
    return None


# What the PSP changed that no layer carries, by (region_diff class, what):
# the reason, for the generator's report and docs/opt-layers.md section 3.
OPT_EXCLUDED = {
    ("art", "an image page"): "the PSP's shoulder-button labels on the battle UI page, DEMO's logo "
                              "pages, SCENA17's page: the PSP's buttons, its title, an unassigned scene",
    ("art", "the glyph atlas"): "the PSX font's tiles; the PC draws with its own font",
    ("art", "the ending / kanji font sheet"): "the PSX kanji sheet; the PC draws with its own font",
    ("art", "the title menu page"): "P14, the PSP's title menu (its fishing entry); the PC's own page",
    ("art", "DEMO's language page"): "language pages (they differ PSP-JP to PSP-EU)",
    ("art", "a CLUT section (palettes)"): "beside a page not taken (DEMO's logo, SCENA17) or START's",
    ("logic-data", "data"): "AREA004's band (DIV-0080's walls are area4-walls, from a Western PSX disc; the "
                            "PSP's form lacks the placement half) and Ryu's form data (P8, unread)",
    ("logic-data", "a sound bank's cue entries"): "the cue byte (region-diff.md 8.3): nothing on the PC",
    ("text", "the area message block (an edit within one language)"): "text, not names: a language layer's",
    ("text", "the system message pool (an edit within one language)"): "text, not names: a language layer's "
                                                                       "(the battle pool's filled slot among them)",
}
# The PSP's own formats (region-diff.md 5.1) are not content changes: what
# psp-unwrap undoes, the base's business, not a layer's.
OPT_CONVERTED = "the PSP's format, not a content change (psp-unwrap; the base's, not a layer's)"


def name_records(src, t, n_len):
    """A disc's (PSX GAME.EMI or PSP BOOT.BIN) records of one name table, by
    tables.toml's recorded address for that build."""
    import tables
    where = next((w for w in t.get("psx", []) if w["build"] == src.id), None)
    if where is None:
        raise SystemExit("tables.toml records no %s table for %s" % (t["key"], src.id))
    st = t["stride"] - NAME_FIELD + n_len
    raw = tables.psx_bytes(src.build.disc, where, st * t["count"])
    return [raw[i * st:(i + 1) * st] for i in range(t["count"])]


def encode_name(raw, ja):
    """A disc name -> the PC's 16-byte field in a language layer's encoding
    (loc_build.py's, as its convert_names writes them); None when it cannot be
    encoded, or would need a pair code (DIV-0057), which belongs to the ja-JP
    layer's own pair table."""
    import loc_build
    loc_build.donor_ja = ja
    loc_build.ja_pairs.clear()
    enc = loc_build.ja_name(raw, NAME_ROOM) if ja else loc_build.encode_text(raw)
    if enc is None or len(enc) > NAME_ROOM or loc_build.ja_pairs:
        return None
    return enc.ljust(NAME_FIELD, b"\0")


def name_tables():
    """[(table, PC address of its record 0)] of the item and ability tables
    (tables.toml, symbols.toml)."""
    import tables
    cat, syms, _ = tables.load()
    return [(t, syms[t["symbol"]]) for t in cat["table"] if t.get("group") == "items" and "name" in t]


def name_len(bid):
    return 8 if tag_of(bid).startswith("ja") else 12


def cmd_opt_recipes(a):
    discs = {s.id: s for s in (open_source(p) for p in a.disc)}
    need = {"psx-jp", "psx-us"} | set(PSP)
    if need - set(discs):
        raise SystemExit("opt-recipes wants the discs %s; missing %s" % (", ".join(sorted(need)),
                                                                        ", ".join(sorted(need - set(discs)))))
    pc = open_source(a.dat)
    if pc.id != TARGET or not isinstance(pc, PcSource):
        raise SystemExit("%s is not the %s DAT tree" % (a.dat, TARGET))
    rec = load_recipe(a.recipe)
    files = {f["name"]: f for f in rec["file"]}
    where = {}
    for f in rec["file"]:
        for slot, ch in enumerate(f["chunks"]):
            for b, how, key, sec in sources_of(ch):
                if b == "psx-jp" and how == "copy":
                    where[(key, sec)] = (f["name"], slot)
    p = os.path.join(a.pairs, "psx-jp_vs_psp-jp.json")
    if not os.path.exists(p):
        raise SystemExit("%s missing: python tools/region_diff.py pair psx-jp=JP psp-jp=PSPJP --out %s" % (p, p))
    jp, pj, pe = discs["psx-jp"], discs["psp-jp"], discs["psp-eu"]
    layers = collections.defaultdict(lambda: collections.OrderedDict())
    excluded, stats = collections.Counter(), collections.Counter()
    badge = tuple(next(b for _, t, dest, b in d.sections(BADGE_EMI).values() if t == 0 and region_nd(t, dest) == CLUT_DEST)
                  [BADGE_AT:BADGE_AT + BADGE_SIZE] for d in (jp, pj))
    if len(badge[0]) != BADGE_SIZE or badge[0] == badge[1]:
        raise SystemExit("%s: the badge's palette row is not where BADGE_AT says, or the PSP's is Japan's" % BADGE_EMI)
    for key, rows in sorted(json.load(open(p))["files"].items()):
        stem = key.rsplit("/", 1)[-1][:-4]
        for r in rows:
            if r["verdict"] == "identical" or r.get("a") is None or r.get("b") is None:
                continue
            _, t, dest, jb = jp.sections(key)[r["a"]]
            layer = opt_layer_of(stem, t, dest)
            if layer is None:
                excluded[(r.get("class"), r.get("what"))] += 1
                continue
            _, tb, db, pb = pj.sections(key)[r["b"]]
            # PSP-EU: the same section index (its kind-0 bands sit 0x8000 higher, the
            # Western layout, region-diff.md 7 (3)), of the same type and size
            eu = [s for s in [pe.sections(key).get(r["b"])] if s and s[1] == tb and len(s[3]) == len(pb)]
            if tb != t or region_nd(tb, db) != dest or len(pb) != len(jb) or len(eu) != 1:
                raise SystemExit("%s section %d: the PSP's twin is not the same shape" % (key, r["a"]))
            name = stem + ".DAT"
            got = where.get((key, r["a"]))
            if got is None:          # the port's own art over the JP section: the PC chunk by its tag
                got = next(((name, i) for i, c in enumerate(files[name]["chunks"])
                            if t == 3 and c["kind"] == 1 and c["tag"] == dest and c["layer"] == "base"), None)
            if got is None:
                raise SystemExit("%s section %d: no PC base chunk it lands on" % (key, r["a"]))
            slot = got[1]
            ch = files[name]["chunks"][slot]
            blob, chunks = pc.chunks(name)
            c = chunks[slot]
            pcb = blob[c.offset:c.offset + c.size]
            is_clut = layer == "psp-tiles" and ch["kind"] == 0
            units = opt_units(layer, ch["kind"], ch["tag"], jb, pb, pcb, badge if is_clut else None)
            if is_clut:
                n = len(badge_rows(jb, pb, badge))
                stats[(layer, "palette rows left out (the demo badge's)")] += n
                stats[(layer, "sections with the demo badge's palette")] += n > 0
            if not units and is_clut:   # the PSP changed the badge's palette only
                stats[(layer, "sections wholly the demo badge's palette")] += 1
                continue
            if not units:            # every tile the PSP changed is one the port redrew too
                stats[(layer, "sections wholly under the port's dial page")] += 1
                continue
            if layer == "psp-art" and [u[2] // CLUT_ROW + k for u in units for k in range(u[3] // CLUT_ROW)] != P6_ROWS[stem]:
                raise SystemExit("%s: the PSP's palette rows are not psp-stallion.md's" % name)
            composed = bytearray(pcb)
            out = []
            for kind, tag, at, size in units:
                body = pb[at:at + size]
                on = ["psp-jp"] + (["psp-eu"] if eu[0][3][at:at + size] == body else [])
                composed[at:at + size] = body
                out.append((kind, tag, at, size, sha(body), on))
                stats[(layer, "chunks")] += 1
                stats[(layer, "tiles" if kind == 1 else "bytes")] += size // PAGE_TILE if kind == 1 else size
                stats[(layer, "on both PSP discs")] += len(on) == 2
            if pcb == jb and bytes(composed) != pb and not (is_clut and badge_rows(jb, pb, badge)):
                raise SystemExit("%s slot %d: the layer over the PC's chunk is not the PSP's section" % (name, slot))
            if pcb != jb:
                stats[(layer, "port-art sections (the port's tiles kept)")] += 1
            stats[(layer, "sections")] += 1
            layers[layer].setdefault(name, []).append((slot, key, r["b"], sha(bytes(composed)), out))
    walls_recipe(discs, jp, where, files, pc, layers, stats)
    badge_recipe(discs, jp, where, files, pc, layers, stats)
    for lname, (psp_id, base_id, ja) in NAME_LAYERS.items():
        src, base = discs[psp_id], discs[base_id]
        for t, pc_at in name_tables():
            n = name_len(psp_id)
            a_ = name_records(base, t, name_len(base_id))
            b_ = name_records(src, t, n)
            for i in range(t["count"]):
                if a_[i][:n] == b_[i][:n]:
                    continue
                field = encode_name(b_[i][:n].split(b"\0")[0], ja)
                if field is None:
                    raise SystemExit("%s: %s record %d cannot be encoded for the layer" % (lname, t["key"], i))
                tag = pc_at + t["name"]["at"] + i * t["stride"]
                layers[lname].setdefault(NAME_FILE, []).append((None, t["key"], i, None, [(5, tag, 0, NAME_FIELD, sha(field), [psp_id])]))
                stats[(lname, "records")] += 1
    head = [
        "# recipes/opt.toml - GENERATED by `tools/importer.py opt-recipes`; do not edit by hand.",
        "# The optional layers (docs/opt-layers.md): for each, every container it overlays and",
        "# every chunk - kind, tag, size, the sha256 of its payload, what it is cut from (`emi`",
        "# the PSP EMI and section, `at` the byte offset in it; or `table` / `record` for a name",
        "# from the PSP's BOOT.BIN), the PSP builds that carry it byte for byte (`on`) - and,",
        "# for each PC base chunk it lands on (`over`, its slot in recipes/pc-zh.toml), the",
        "# sha256 of that chunk with the layer laid over it (`composed`). Hashes and offsets",
        "# only, no game data (CLAUDE.md rule 1).",
        "",
        "[meta]",
        "target = %s" % toml_str(TARGET),
        "generated = %s" % datetime.date.today().isoformat(),
        "recipe_sha256 = %s" % toml_str(sha(open(a.recipe or RECIPE, "rb").read())),
        "pairs = [\"psx-jp_vs_psp-jp.json\"]",
    ]
    lines = []
    for lname in OPT_LAYERS:
        lines += ["", "[[layer]]", "name = %s" % toml_str(lname), "what = %s" % toml_str(OPT_LAYERS[lname])]
        for name, parts in sorted(layers[lname].items()):
            lines += ["[[layer.file]]", "name = %s" % toml_str(name)]
            if parts[0][0] is not None:
                lines.append("composed = [%s]" % ", ".join("{ over = %d, sha256 = %s }" % (s, toml_str(h)) for s, _, _, h, _ in parts))
            lines.append("chunks = [")
            for slot, key, sec, _, out in parts:
                for kind, tag, at, size, h, on in out:
                    src = ("over = %d, emi = %s, at = %d" % (slot, toml_str("%s#%d" % (key, sec)), at)) if slot is not None \
                        else "table = %s, record = %d" % (toml_str(key), sec)
                    lines.append("  { kind = %d, tag = 0x%08X, size = %d, sha256 = %s, %s, on = [%s] },"
                                 % (kind, tag, size, toml_str(h), src, ", ".join(toml_str(x) for x in on)))
            lines.append("]")
    out = a.out or OPT_RECIPE
    with open(out, "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(head + lines) + "\n")
    print("%s:" % out)
    for (layer, k), n in sorted(stats.items()):
        print("  %-17s %-42s %6d" % (layer, k, n))
    print("  not carried (region_diff class, what: sections):")
    for (k, what), n in sorted(excluded.items(), key=str):
        print("    %-10s %-34s %4d  %s" % (k, what, n, OPT_CONVERTED if k == "converted" else OPT_EXCLUDED[(k, what)]))


def badge_recipe(discs, jp, where, files, pc, layers, stats):
    """The two badge layers (BADGE_LAYERS), each whole from its own PSP disc:
    every tile of AREA004's 0x1A080400 page that differs from Japan's, and
    every palette row badge_rows finds in the demo's three areas. The PC's
    chunks must be JP's sections, and the composed page the PSP disc's."""
    for lname, bid in BADGE_LAYERS.items():
        src = discs[bid]
        def twin(key, t, dest):
            # JP's section and the PSP-JP's by destination; this disc's by the PSP-JP's index
            # (the PSP-EU's kind-0 bands sit 0x8000 higher, as in cmd_opt_recipes)
            out = []
            for d in (jp, discs["psp-jp"]):
                idx = [i for i, sec in d.sections(key).items() if sec[1] == t and region_nd(sec[1], sec[2]) & ~1 == dest]
                if len(idx) != 1:
                    raise SystemExit("%s: %d sections at 0x%08X on %s" % (key, len(idx), dest, d.id))
                out.append((idx[0], d.sections(key)[idx[0]][3]))
            mine = src.sections(key).get(out[1][0])
            if not mine or mine[1] != t or len(mine[3]) != len(out[1][1]):
                raise SystemExit("%s section %d: %s's twin is not the same shape" % (key, out[1][0], src.id))
            return [out[0], (out[1][0], mine[3])]
        pal = tuple(b[BADGE_AT:BADGE_AT + BADGE_SIZE] for _, b in twin(BADGE_EMI, 0, CLUT_DEST))
        if pal[0] == pal[1]:
            raise SystemExit("%s: %s's badge palette is Japan's" % (lname, bid))
        for key, t, dest in [(BADGE_EMI, 3, BADGE_PAGE)] + [(k, 0, CLUT_DEST) for k in BADGE_CLUT_EMIS]:
            (ji, jb), (pi, pb) = twin(key, t, dest)
            name = key.rsplit("/", 1)[-1][:-4] + ".DAT"
            got = where.get((key, ji))
            if got is None or len(pb) != len(jb):
                raise SystemExit("%s section %d: no PC base chunk it lands on, or the PSP's twin another size" % (key, ji))
            slot = got[1]
            ch = files[name]["chunks"][slot]
            blob, chunks = pc.chunks(name)
            c = chunks[slot]
            pcb = blob[c.offset:c.offset + c.size]
            if pcb != jb:
                raise SystemExit("%s slot %d: the PC's chunk is not JP's section" % (name, slot))
            if t == 3:
                units = opt_units(lname, 1, ch["tag"], jb, pb, pcb)
            else:
                units = [(0, ch["tag"] + a * CLUT_ROW, a * CLUT_ROW, (b - a + 1) * CLUT_ROW)
                         for a, b in _runs(sorted(badge_rows(jb, pb, pal)))]
            if not units:
                raise SystemExit("%s: %s has nothing of the badge at 0x%08X" % (lname, key, dest))
            composed = bytearray(pcb)
            out = []
            for kind, tag, at, size in units:
                composed[at:at + size] = pb[at:at + size]
                out.append((kind, tag, at, size, sha(pb[at:at + size]), [bid]))
                stats[(lname, "chunks")] += 1
                stats[(lname, "tiles" if kind == 1 else "palette rows")] += size // (PAGE_TILE if kind == 1 else CLUT_ROW)
            if t == 3 and bytes(composed) != pb:
                raise SystemExit("%s slot %d: the layer over the PC's page is not %s's" % (name, slot, bid))
            stats[(lname, "sections")] += 1
            layers[lname].setdefault(name, []).append((slot, key, pi, sha(bytes(composed)), out))


def walls_recipe(discs, jp, where, files, pc, layers, stats):
    """The area4-walls layer's two chunks (DIV-0080): AREA004's area block cell
    plane and its placement map, each whole as the US disc has it - not cut to
    the bytes that differ, so the recipe records no cell's place or value, only
    the planes' tags, sizes and hashes - with `on` the Western discs given that
    carry it byte for byte. The PC's chunks must be JP's sections exactly, the
    US disc's must differ from them, and the composed chunks must be the US
    disc's (the cell plane; the placement map whole)."""
    us = discs["psx-us"]
    stem = WALLS_EMI.rsplit("/", 1)[-1][:-4]
    name = stem + ".DAT"
    js = jp.sections(WALLS_EMI)
    western = [discs[b] for b in WESTERN if b in discs]
    for dest in WALLS_DESTS:
        idx = [i for i, s in js.items() if s[1] == 0 and s[2] == dest]
        if len(idx) != 1:
            raise SystemExit("%s: %d JP sections at 0x%08X" % (WALLS_EMI, len(idx), dest))
        i = idx[0]
        jb = js[i][3]
        twins = {}
        for s in western:
            t = s.sections(WALLS_EMI).get(i)
            if not t or t[1] != 0 or len(t[3]) != len(jb):
                raise SystemExit("%s section %d: %s's twin is not the same shape" % (WALLS_EMI, i, s.id))
            twins[s.id] = t[3]
        ub = twins["psx-us"]
        if dest == 0x80104000:       # the cell-byte plane alone (AreaMap_Bytes)
            lo = struct.unpack_from("<I", jb, 0x14)[0] * 4
            hi = lo + jb[0] * jb[1]
        else:
            lo, hi = 0, len(jb)
        got = where.get((WALLS_EMI, i))
        if got is None:
            raise SystemExit("%s section %d: no PC base chunk it lands on" % (WALLS_EMI, i))
        slot = got[1]
        ch = files[name]["chunks"][slot]
        blob, chunks = pc.chunks(name)
        c = chunks[slot]
        pcb = blob[c.offset:c.offset + c.size]
        if pcb != jb:
            raise SystemExit("%s slot %d: the PC's chunk is not JP's section" % (name, slot))
        changed = sum(jb[k] != ub[k] for k in range(lo, hi))
        if not changed:
            raise SystemExit("%s section %d: the US disc's equals JP's" % (WALLS_EMI, i))
        composed = bytearray(pcb)
        body = ub[lo:hi]
        on = [s for s in WESTERN if s in twins and twins[s][lo:hi] == body]
        composed[lo:hi] = body
        out = [(0, ch["tag"] + lo, lo, len(body), sha(body), on)]
        stats[(WALLS_LAYER, "chunks")] += 1
        stats[(WALLS_LAYER, "bytes")] += len(body)
        stats[(WALLS_LAYER, "bytes that differ from JP's")] += changed
        stats[(WALLS_LAYER, "chunks on every Western disc given")] += len(on) == len(twins)
        if composed[lo:hi] != ub[lo:hi]:
            raise SystemExit("%s slot %d: the layer over the PC's chunk is not the US disc's" % (name, slot))
        stats[(WALLS_LAYER, "sections")] += 1
        stats[(WALLS_LAYER, "Western discs read")] = len(twins)
        layers[WALLS_LAYER].setdefault(name, []).append((slot, WALLS_EMI, i, sha(bytes(composed)), out))


def region_nd(t, d):
    import region_diff
    return region_diff.nd(t, d)


def load_opt_recipe(path=None):
    with open(path or OPT_RECIPE, "rb") as f:
        r = tomllib.load(f)
    return {l["name"]: l for l in r.get("layer", [])}


def opt_payload(s, ch, cache):
    """One layer chunk's payload from a PSP source, before its hash check."""
    if ch["kind"] == 5:
        t = next(t for t, _ in name_tables() if t["key"] == ch["table"])
        rec = cache.setdefault((s.id, t["key"]), name_records(s, t, name_len(s.id)))[ch["record"]]
        return encode_name(rec[:name_len(s.id)].split(b"\0")[0], tag_of(s.id).startswith("ja"))
    key, sec = ch["emi"].rsplit("#", 1)
    body = s.sections(key)[int(sec)][3]
    return body[ch["at"]:ch["at"] + ch["size"]]


def psp_available(sources, path=None):
    """Every PSP layer these sources can build - recipes/opt.toml's whose every
    chunk is on a PSP disc among them, then recipes/psp-layers.toml's
    (psp_layers.available) - and none on a PSP base, whose base is the PSP's
    already. setup builds them all (--psp-available, the owner, 2026-10-15),
    so the launcher's suites can offer the PSP's side; none is played until
    chosen there."""
    import psp_standins
    if psp_standins.policy(sources) == "psp":
        return []
    ids = {s.id for s in sources if isinstance(s, DiscSource) and s.id in PSP}
    names = [name for name, layer in load_opt_recipe(path).items() if name.startswith("psp-") and ids
             and all(ids & set(ch["on"]) for f in layer.get("file", []) for ch in f["chunks"])]
    return names + psp_layers.available(sources)


def build_opt(asked, sources, out, path=None):
    """opt/<name>/dat/NAME.DAT for each layer asked for, from the first disc in
    the player's order that carries each chunk (a PSP disc; for area4-walls a
    Western PSX one); every payload hashed against recipes/opt.toml. A layer is
    written whole or not at all."""
    if not asked:
        return []
    layers = load_opt_recipe(path)
    assets = []
    for name in asked:
        if name not in layers:
            raise SystemExit("--opt %s: no such layer; recipes/opt.toml has %s" % (name, ", ".join(layers)))
        psp = [s for s in sources if s.id in OPT_SOURCES and isinstance(s, DiscSource)]
        files, cache, used = [], {}, collections.Counter()
        for f in layers[name].get("file", []):
            parts = []
            for i, ch in enumerate(f["chunks"]):
                s = next((s for s in psp if s.id in ch["on"]), None)
                if s is None:
                    raise SystemExit("--opt %s: %s chunk %d is on %s; the sources given carry none of them"
                                     % (name, f["name"], i, " / ".join(ch["on"])))
                body = opt_payload(s, ch, cache)
                if body is None or sha(body) != ch["sha256"] or len(body) != ch["size"]:
                    raise SystemExit("--opt %s: %s chunk %d from %s: hash differs from recipes/opt.toml"
                                     % (name, f["name"], i, s.id))
                parts.append(chunk_bytes(ch["kind"], ch["tag"], body))
                src = ("%s:name:%s#%d" % (s.id, ch["table"], ch["record"]) if ch["kind"] == 5
                       else "%s:copy:%s@%d" % (s.id, ch["emi"], ch["at"]))
                assets.append((f["name"], "opt/" + name, i, src, ch["sha256"]))
                used[s.id] += 1
            files.append((f["name"], b"".join(parts)))
        d = os.path.join(out, "opt", name, "dat")
        os.makedirs(d, exist_ok=True)
        for fname, body in files:
            with open(os.path.join(d, fname), "wb") as fh:
                fh.write(body)
        print("  opt/%-16s %d containers, %s" % (name, len(files), ", ".join("%d chunks from %s" % (n, b) for b, n in used.items())))
    return assets


def verify_opt(cache, path=None):
    """Each opt/<name>/ layer of the cache: every chunk against the manifest and
    the recipe (kind, tag, hash), and every base chunk it lands on composed with
    it - the cache's base/ chunk with the layer laid over it, as LoadDatFile
    lays it (arena + tag, VRAM by the tag's rectangle) - against `composed`."""
    d = os.path.join(cache, "opt")
    if not os.path.isdir(d):
        return 0
    layers = load_opt_recipe(path)
    rec = {f["name"]: f for f in load_recipe()["file"]}
    with open(os.path.join(cache, "manifest.toml"), "rb") as fh:
        man = {(n, l, i): h for n, l, i, w, h in tomllib.load(fh)["cache"].get("opt", [])}
    unlisted = psp_layers.verify_listed(cache)   # a folder the manifest does not list: a problem, not offered
    rc = 1 if unlisted else 0
    for name in sorted(n for n in os.listdir(d) if n not in unlisted):
        bad, chunks_ok, comp_ok, comp_absent = [], 0, 0, 0
        if psp_layers.is_layer(name):    # recipes/psp-layers.toml's: its own check
            rc |= psp_layers.verify_layer(cache, name)
            continue
        if name not in layers:
            print("verify opt/%s: not a layer recipes/opt.toml knows" % name)
            rc = 1
            continue
        want = {f["name"]: f for f in layers[name].get("file", [])}
        have = set(os.listdir(os.path.join(d, name, "dat")))
        if have != set(want):
            bad.append("containers: %d in the cache, %d in the recipe" % (len(have), len(want)))
        for fname in sorted(have & set(want)):
            blob, chunks = dat.load(os.path.join(d, name, "dat", fname))
            f = want[fname]
            if len(chunks) != len(f["chunks"]):
                bad.append("%s: %d chunks, the recipe has %d" % (fname, len(chunks), len(f["chunks"])))
                continue
            bodies = []
            for i, (c, ch) in enumerate(zip(chunks, f["chunks"])):
                body = blob[c.offset:c.offset + c.size]
                if (c.kind, c.tag) != (ch["kind"], ch["tag"]) or sha(body) != ch["sha256"] \
                        or man.get((fname, "opt/" + name, i)) != ch["sha256"]:
                    bad.append("%s chunk %d: not the chunk the recipe and manifest record" % (fname, i))
                else:
                    chunks_ok += 1
                bodies.append(body)
            for comp in f.get("composed", []):
                base = os.path.join(cache, "base", "dat", fname)
                if not os.path.exists(base):
                    comp_absent += 1
                    continue
                bblob, bchunks = dat.load(base)
                slots = [i for i, ch in enumerate(rec[fname]["chunks"]) if ch["layer"] == "base"]
                bc = bchunks[slots.index(comp["over"])]
                img = bytearray(bblob[bc.offset:bc.offset + bc.size])
                for ch, body in zip(f["chunks"], bodies):
                    if ch.get("over") != comp["over"]:
                        continue
                    if ch["kind"] == 0:
                        at = ch["tag"] - bc.tag
                    else:                        # the tile rectangle inside the page's
                        cols = (bc.tag >> 8) & 0xFF
                        at = (((ch["tag"] >> 16) & 0xFF) - ((bc.tag >> 16) & 0xFF)) * cols + (ch["tag"] >> 24) - (bc.tag >> 24)
                        at *= PAGE_TILE
                    if at < 0 or at + len(body) > len(img):
                        bad.append("%s: a chunk lands outside the chunk it overlays" % fname)
                        continue
                    img[at:at + len(body)] = body
                if sha(bytes(img)) == comp["sha256"]:
                    comp_ok += 1
                else:
                    bad.append("%s slot %d: composed with the layer, not the recipe's" % (fname, comp["over"]))
        ncomp = sum(len(f.get("composed", [])) for f in want.values())
        print("verify opt/%s: %d containers, %d of %d chunks as recorded, %d of %d base chunks composed as recorded%s, "
              "%d problem(s)" % (name, len(have), chunks_ok, sum(len(f["chunks"]) for f in want.values()), comp_ok,
                                 ncomp, " (%d not in this cache's base/)" % comp_absent if comp_absent else "", len(bad)))
        for b in bad[:10]:
            print("   ", b)
        rc |= bool(bad)
    return rc


def check_opt(path=None):
    """recipes/opt.toml against recipes/pc-zh.toml and fixtures.toml alone (CI):
    every layer known, every chunk a known kind landing inside a base chunk of
    its own kind (kind 0 inside the bytes, kind 1 inside the page's rectangle),
    every name chunk on one record of a name table, every source a PSP build
    (area4-walls: a Western PSX build)."""
    if not os.path.exists(path or OPT_RECIPE):
        return ["recipes/opt.toml missing"]
    layers = load_opt_recipe(path)
    rec = {f["name"]: f for f in load_recipe()["file"]}
    import loc_build          # the tables NameTables_Apply accepts (src/game/name_tables.cpp's kTables)
    tabs = [(va + at, st, n) for _, va, st, n, at in loc_build.NAME_TABLES]
    errs = []
    if set(layers) != set(OPT_LAYERS):
        errs.append("layers: %s" % ", ".join(sorted(set(layers) ^ set(OPT_LAYERS))))
    for lname, l in layers.items():
        for f in l.get("file", []):
            if f["name"] not in rec:
                errs.append("%s: %s not a PC container" % (lname, f["name"]))
                continue
            pcs = rec[f["name"]]["chunks"]
            for ch in f["chunks"]:
                allowed = WESTERN if lname == WALLS_LAYER else PSP
                if not ch["on"] or any(b not in allowed for b in ch["on"]) or len(ch["sha256"]) != 64:
                    errs.append("%s %s: source or hash" % (lname, f["name"]))
                if ch["kind"] == 5:
                    if lname not in NAME_LAYERS or ch["size"] != NAME_FIELD or not any(
                            ch["tag"] >= b and (ch["tag"] - b) % st == 0 and (ch["tag"] - b) // st < n for b, st, n in tabs):
                        errs.append("%s %s: name chunk 0x%X" % (lname, f["name"], ch["tag"]))
                    continue
                o = pcs[ch["over"]] if 0 <= ch.get("over", -1) < len(pcs) else None
                if o is None or o["layer"] != "base" or o["kind"] != ch["kind"]:
                    errs.append("%s %s: lands on no base chunk of its kind" % (lname, f["name"]))
                elif ch["kind"] == 0 and not (o["tag"] <= ch["tag"] and ch["tag"] + ch["size"] <= o["tag"] + o["size"]):
                    errs.append("%s %s: kind-0 chunk 0x%X outside 0x%X" % (lname, f["name"], ch["tag"], o["tag"]))
                elif ch["kind"] == 1:
                    cols, n = (o["tag"] >> 8) & 0xFF, (ch["tag"] >> 8) & 0xFF
                    x, y = (ch["tag"] >> 24) - (o["tag"] >> 24), ((ch["tag"] >> 16) & 0xFF) - ((o["tag"] >> 16) & 0xFF)
                    if not (0 <= x and x + n <= cols and 0 <= y and (y * cols + x + n) * PAGE_TILE <= o["size"]
                            and ch["size"] == n * PAGE_TILE):
                        errs.append("%s %s: kind-1 chunk 0x%08X outside 0x%08X" % (lname, f["name"], ch["tag"], o["tag"]))
            for comp in f.get("composed", []):
                if not any(ch.get("over") == comp["over"] for ch in f["chunks"]):
                    errs.append("%s %s: composed slot %d has no chunk" % (lname, f["name"], comp["over"]))
    return errs


# ---------------------------------------------------------------- install

def install_base(cache, game):
    """A disc-only install (docs/disc-only-install.md): the game directory laid
    from the cache alone, as the PC's install lays it - DAT/NAME.DAT for every
    container the cache has a chunk of, its base/ and loc/zh-CN/ chunks in the
    manifest's slot order and then the zh file's names (DIV-0089's walk, so the
    engine reads the same chunks from DAT/ as from the cache), a slot whose layer
    the cache lacks left out (a disc-only cache has no Chinese text; the
    language layer installed over it carries the text; a container with no
    chunk the cache has - AFLDKWA, wholly Chinese - written empty for the layer
    to fill); SND/ the cache's
    base/snd; BGM/ empty (the music is the cache's base/bgm, DIV-0087).

    Refuses a cache whose kind is the PC's (docs/exe-retire-round.md X1:
    [build] install_kind, for an older manifest its loc/zh-CN rows -
    language_tags.cache_kind, common/cache_manifest.cpp's rule): a PC install
    keeps the PC game's own DAT/, which setup copies (player_sources.py copy_pc).
    BOF3.exe is not asked. And refuses a directory that is a game folder already
    (DAT/FIRST.DAT): --base lays a new one, and never writes over the DAT/ of
    a folder it did not make - the PC game's own folder among them."""
    import shutil
    man = os.path.join(cache, "manifest.toml")
    if not os.path.isfile(man):
        raise SystemExit("--base: %s has no manifest.toml (importer.py build writes it)" % cache)
    if language_tags.cache_kind(cache) == "pc":
        raise SystemExit("--base: %s is a PC install's cache (the PC game's DAT/ is its base) - a PC install keeps "
                         "its own DAT/; --base lays a disc-built one" % cache)
    if os.path.isfile(os.path.join(game, "DAT", "FIRST.DAT")):
        raise SystemExit("--base: %s is a game folder already (DAT/FIRST.DAT) - --base lays a new one; give an empty "
                         "or new folder" % game)
    with open(man, "rb") as fh:
        assets = tomllib.load(fh)["cache"]["assets"]
    order = collections.OrderedDict()
    for name, slot, layer, where, _ in assets:
        if where.split(":")[1:2] == ["names"]:
            continue
        order.setdefault(name, []).append(layer)
    dat_dir = os.path.join(game, "DAT")
    os.makedirs(dat_dir, exist_ok=True)
    written, partial, none, no_base = 0, [], [], []
    for name, layers in order.items():
        progress("layout base", written, len(order))       # a setup's: each container
        files, at, parts, left = {}, collections.Counter(), [], 0
        for layer in set(layers):
            p = os.path.join(cache, *layer.split("/"), "dat", name)
            files[layer] = dat.load(p) if os.path.isfile(p) else None
        if "base" in files and files["base"] is None:
            no_base.append(name)    # base/ lacks it: no language layer fills that (docs/psp-install.md 1)
        for layer in layers:
            got = files[layer]
            if got is None:
                left += 1
                continue
            blob, chunks = got
            c = chunks[at[layer]]
            at[layer] += 1
            parts.append(blob[c.offset - 16:c.offset + c.size])
        for layer, got in files.items():           # past the layer's slots: the enemy names
            if got is not None:
                blob, chunks = got
                parts += [blob[c.offset - 16:c.offset + c.size] for c in chunks[at[layer]:]]
        if not parts:
            none.append(name)     # every chunk a layer's the cache lacks: an empty container the overlay fills
        with open(os.path.join(dat_dir, name), "wb") as fh:
            fh.write(b"".join(parts))
        written += 1
        if left and parts:
            partial.append(name)
    snd_src, snd_dir = os.path.join(cache, "base", "snd"), os.path.join(game, "SND")
    os.makedirs(snd_dir, exist_ok=True)
    snd = sorted(os.listdir(snd_src)) if os.path.isdir(snd_src) else []
    for f in snd:
        shutil.copyfile(os.path.join(snd_src, f), os.path.join(snd_dir, f))
    os.makedirs(os.path.join(game, "BGM"), exist_ok=True)
    print("base: DAT/ %d containers (%d without the slots of a layer the cache lacks - the Chinese text a language "
          "layer replaces; %d with no chunk at all, written empty for the language layer to fill: %s), SND/ %d "
          "files, BGM/ empty (the music is the cache's base/bgm, played with cache= / BOF3X_CACHE)"
          % (written, len(partial), len(none),
                                                                  ", ".join(none) or "none", len(snd)))
    if no_base:
        # A cache whose base/ is incomplete (a PSP disc alone, until its
        # stand-ins: docs/psp-install.md 1): those containers are written from
        # what the cache has, but the game will not find their base chunks.
        print("base: WARNING - %d of the %d containers have no base/ file in this cache, so their base chunks are "
              "missing from DAT/ (not text a language layer replaces): %s%s"
              % (len(no_base), written, ", ".join(no_base[:8]), ", ..." if len(no_base) > 8 else ""))


def cmd_install(a):
    """Copy a cache's layers into a game's DAT/ under the overlay names the
    engine walks: loc/<tag>/dat/NAME.DAT as DAT/<tag>.NAME.DAT (DIV-0005),
    opt/<name>/dat/NAME.DAT as DAT/<name>.NAME.DAT (DIV-0086). A layer's old
    files in DAT/ (<name>.*.DAT) are removed first, so none is left stale. The
    engine reads DAT/ in the game directory until it reads the cache.

    A DEFAULT_OPT layer (area4-walls) is installed whenever the cache holds it;
    `--no-opt NAME` leaves it out and removes its files from DAT/, so the
    launcher's default (it plays an installed default layer) does not
    keep an old copy on."""
    import shutil
    for tag in a.lang:
        language_tags.refuse_retired(tag, "--lang")
    if getattr(a, "base", False):          # cache_walk.py check calls this with the layer arguments only
        install_base(a.cache, a.game)
    dat_dir = os.path.join(a.game, "DAT")
    if not os.path.isfile(os.path.join(dat_dir, "FIRST.DAT")):
        raise SystemExit("%s: no DAT/FIRST.DAT - not a game directory" % a.game)
    opt = default_opt(a.opt, a.no_opt, lambda name: os.path.isdir(os.path.join(a.cache, "opt", name, "dat")))
    psp_layers.refuse_install(opt, a.cache)     # a bgm / snd / exe layer is the cache's alone
    for name in a.no_opt:
        old = [f for f in os.listdir(dat_dir) if f.startswith(name + ".")]
        for f in old:
            os.remove(os.path.join(dat_dir, f))
        print("opt/%s: left out%s" % (name, ", %d installed files removed from DAT/" % len(old) if old else ""))
    # a setup's part "layout layers": the files of each layer copied, of all of them
    copies = [len(os.listdir(os.path.join(a.cache, kind, name, "dat")))
              for kind, names in (("loc", a.lang), ("opt", opt)) for name in names
              if os.path.isdir(os.path.join(a.cache, kind, name, "dat"))]
    copied = 0
    for kind, names in (("loc", a.lang), ("opt", opt)):
        for name in names:
            src = os.path.join(a.cache, kind, name, "dat")
            if not os.path.isdir(src):
                raise SystemExit("%s/%s is not in %s: build it first (importer.py build --%s %s)"
                                 % (kind, name, a.cache, "lang" if kind == "loc" else "opt", name))
            files = sorted(os.listdir(src))
            missing = [f for f in files if not os.path.isfile(os.path.join(dat_dir, f))]
            if missing:
                raise SystemExit("%s/%s overlays %s, which %s lacks" % (kind, name, ", ".join(missing[:5]), dat_dir))
            stale = [f for f in os.listdir(dat_dir) if f.startswith(name + ".") and f[len(name) + 1:] not in files]
            for f in stale:
                os.remove(os.path.join(dat_dir, f))
            for f in files:
                shutil.copyfile(os.path.join(src, f), os.path.join(dat_dir, "%s.%s" % (name, f)))
                copied += 1
                progress("layout layers", copied, sum(copies))
            print("%s/%s: %d files as DAT/%s.*.DAT%s" % (kind, name, len(files), name,
                                                          ", %d stale removed" % len(stale) if stale else ""))
            if kind == "opt" and name in DEFAULT_OPT:
                print("  played by default (the launcher's ini opt= empty); opt=none turns it off")
            elif kind == "opt":
                print("  play with opt=%s in bof3x.ini or BOF3X_OPT (comma-separated, in order, for several)" % name)
    # Overlays under a retired bare code (DAT/en.*.DAT, DIV-0005) are not
    # this install's to remove; it says they are dead weight.
    language_tags.note_retired_overlays(dat_dir)
    # DIV-0102: an install with no Chinese text (no BOF3.exe, no
    # loc/zh-CN in the cache) is refused `original` by the launcher and the
    # engine; it says which languages it holds and which the launcher plays.
    if not language_tags.original_available(a.game, a.cache):
        held = language_tags.languages_held(a.game, a.cache)
        print("languages: no Chinese text (a disc-only install; DIV-0102) - language=original is refused; %s"
              % ("held: %s, the launcher's default %s" % (", ".join(held), held[0]) if held else
                 "no language layer held: install one with --lang <tag>, or the game cannot start"))
    fmv_install(a.cache, a.game)


# ---------------------------------------------------------------- presets
#
# A preset is a named source order plus layers (docs/unified-data-plan.md
# section 3 item 2). The player gives the files in any order; the preset puts
# them in its own, and refuses when one it names is missing or one given is not
# its. (build, what): `dat` a PC DAT/ tree, `exe` BOF3.exe, `disc` a disc.
# A preset with a Western PSX disc builds area4-walls from it as any build
# with such a disc does (DEFAULT_OPT; DIV-0080, the walls every later build
# has), so no preset lists it; `--no-opt area4-walls` leaves it out.
PRESETS = {
    "pc-install": ([("pc-zh", "dat"), ("pc-zh", "exe")], [], []),
    "us-disc": ([("psx-us", "disc")], [], []),
    "jp-disc": ([("psx-jp", "disc")], [], []),
    "eu-en-disc": ([("psx-eu-en", "disc")], [], []),
    "fr-disc": ([("psx-fr", "disc")], [], []),
    "de-disc": ([("psx-de", "disc")], [], []),
    "pc-plus-us-text": ([("pc-zh", "dat"), ("pc-zh", "exe"), ("psx-us", "disc")], ["en-US"], []),
    "pc-plus-eu-en-text": ([("pc-zh", "dat"), ("pc-zh", "exe"), ("psx-eu-en", "disc")], ["en-150"], []),
    "pc-plus-fr-text": ([("pc-zh", "dat"), ("pc-zh", "exe"), ("psx-fr", "disc")], ["fr-FR"], []),
    "pc-plus-de-text": ([("pc-zh", "dat"), ("pc-zh", "exe"), ("psx-de", "disc")], ["de-DE"], []),
    "pc-plus-jp-text": ([("pc-zh", "dat"), ("pc-zh", "exe"), ("psx-jp", "disc")], ["ja-JP"], []),
}


def source_kind(s):
    return "exe" if isinstance(s, ExeSource) else "dat" if isinstance(s, PcSource) else "disc"


def resolve_preset(name, sources):
    """(sources in the preset's order, its --lang, its --opt)."""
    if name not in PRESETS:
        raise SystemExit("--preset %s: no such preset; there are %s" % (name, ", ".join(PRESETS)))
    order, lang, opt = PRESETS[name]
    have = {(s.id, source_kind(s)): s for s in sources}
    missing = [w for w in order if w not in have]
    if missing:
        raise SystemExit("--preset %s wants %s; not given: %s" % (
            name, ", ".join("%s %s" % w for w in order), ", ".join("%s %s" % w for w in missing)))
    # A PSP disc beyond the preset's own is the --opt layers' source: it goes
    # last, where it can only fill what the preset's sources leave. Any other
    # extra would change what the preset means, and is refused.
    extra = [w for w in have if w not in order and w[0] not in PSP]
    if extra:
        raise SystemExit("--preset %s takes %s (and a PSP disc for --opt); also given: %s (drop them, or build "
                         "without the preset)" % (name, ", ".join("%s %s" % w for w in order),
                                                  ", ".join("%s %s" % w for w in extra)))
    psp = [w for w in have if w not in order]
    print("preset %s: %s%s%s%s" % (name, " then ".join("%s %s" % w for w in order),
                                  ", then %s for the optional layers" % " and ".join(w[0] for w in psp) if psp else "",
                                  "; --lang " + " ".join(lang) if lang else "", "; --opt " + " ".join(opt) if opt else ""))
    return [have[w] for w in order + psp], lang, opt


# ---------------------------------------------------------------- verify

def cmd_verify(a):
    """Two checks. Every container the cache holds, chunk by chunk against the
    hashes the manifest recorded (which the build took from the recipe) - this
    covers a cache with a disc's own sections standing in, which cannot be the
    PC's. Then base/ + loc/zh-CN/ composed back into the PC's containers, in the
    recipe's slot order with the enemy tables' names laid over their stats, and
    each hashed against fixtures/pc-zh.DAT.files.tsv."""
    rec = load_recipe(a.recipe)
    want = _manifest_rows("fixtures/pc-zh.DAT.files.tsv")
    with open(os.path.join(a.cache, "manifest.toml"), "rb") as fh:
        assets = tomllib.load(fh)["cache"]["assets"]
    man = {(n, slot, layer): h for n, slot, layer, where, h in assets}
    own = {n for n, slot, layer, where, h in assets if where.split(":")[1:2] in (["own"], ["dial"])}
    prefer, pbad = load_prefer(getattr(a, "prefer", None)), []
    pal = load_pal_banks(getattr(a, "pal_banks", None))
    took = {}
    for n, slot, layer, where, h in assets:
        if where.split(":")[1:2] == ["pal"]:
            own.add(n)
            f = next(f for f in rec["file"] if f["name"] == n)
            ch = f["chunks"][slot]
            row = pal.get((n, ch["kind"], ch["tag"]))
            if (not row or row["sha256"] != h or row["for"] != ch["sha256"] or where.split(":")[0] not in row["from"]
                    or where.split(":", 2)[2] != row["emi"]):
                pbad.append("%s slot %d: a `pal` row recipes/pal-banks.toml does not give" % (n, slot))
        if where.split(":")[1:2] == ["prefer"]:
            took[n] = took.get(n, 0) + 1
            f = next(f for f in rec["file"] if f["name"] == n)
            ch = f["chunks"][slot]
            row = prefer.get((n, ch["kind"], ch["tag"]))
            if not row or row["sha256"] != h or where.split(":")[0] not in row["from"]:
                pbad.append("%s slot %d: a `prefer` row recipes/prefer.toml does not give" % (n, slot))
    held, held_ok, owned = 0, [], 0
    ok, bad, absent = 0, [], []
    for f in rec["file"]:
        files = {}
        for ch in f["chunks"]:
            for layer in (ch["layer"], ch.get("names")):
                if layer and layer not in files:
                    p = os.path.join(a.cache, layer, "dat", f["name"])
                    files[layer] = dat.load(p) if os.path.exists(p) else None
        at = collections.Counter()
        tables, parts = [], []
        for slot, ch in enumerate(f["chunks"]):
            got = files[ch["layer"]]
            if got is None:
                parts = None
                continue
            blob, chunks = got
            c = chunks[at[ch["layer"]]]
            at[ch["layer"]] += 1
            body = blob[c.offset:c.offset + c.size]
            if sha(body) != man.get((f["name"], slot, ch["layer"])) or (c.kind, c.tag) != (ch["kind"], ch["tag"]):
                bad.append("%s slot %d: not the chunk the manifest recorded" % (f["name"], slot))
            if "names" in ch:
                tables.append((len(parts), ch) if parts is not None else None)
            if parts is not None:
                parts.append([c.kind, c.tag, bytearray(body)])
        for layer, got in files.items():
            if got is None:
                continue
            held += 1
            blob, chunks = got
            names = chunks[at[layer]:]          # past the layer's slots: enemy names
            for c in names:
                j = next((j for j, ch in filter(None, tables)
                          if parts and parts[j][1] <= c.tag and c.tag + c.size <= parts[j][1] + ch["size"]), None)
                if c.kind != 0 or not any(t and t[1].get("names") == layer for t in tables):
                    bad.append("%s: %s holds a chunk past its slots that is no enemy name" % (f["name"], layer))
                elif j is not None:
                    o = c.tag - parts[j][1]
                    parts[j][2][o:o + c.size] = blob[c.offset:c.offset + c.size]
        if parts is None or any(files.get(ch.get("names")) is None for _, ch in filter(None, tables)):
            absent.append(f["name"])
            continue
        body = b"".join(chunk_bytes(k, t, bytes(p)) for k, t, p in parts)
        if (len(body), sha(body)) == want[f["name"]]:
            ok += 1
        elif f["name"] in own or f["name"] in took:
            owned += 1          # a stand-in or the base policy's disc form: its chunks were checked above
        else:
            bad.append("%s: composed, it is not the PC's" % f["name"])
    bad += pbad
    print("verify %s: %d containers held, %d problem(s)"
          % (a.cache, held, len(bad)))
    print("  against fixtures/pc-zh.DAT.files.tsv: %d of %d containers byte-identical, %d hold a disc's own "
          "sections or the base policy's form, %d incomplete" % (ok, len(want), owned, len(absent)))
    if took:
        print("  the base policy (recipes/prefer.toml): %d chunk(s) in %s the disc's form, each its row's hash%s"
              % (sum(took.values()), ", ".join(sorted(took)), "" if not pbad else " - NOT: %d" % len(pbad)))
    for n in bad[:20]:
        print("   ", n)
    with open(os.path.join(a.cache, "manifest.toml"), "rb") as fh:
        exe = tomllib.load(fh).get("exe")
    if exe:
        errs = exe_tables.verify_cache(a.cache)
        if sha(exe_tables.read_image(os.path.join(a.cache, "base", "exe"), [])[1]) != exe["sha256"]:   # its lines: verify_cache's
            errs.append("%s: not the image the manifest recorded" % exe["file"])
        print("  base/exe/ (%s): %s" % (exe["build"], "; ".join(errs) if errs else
                                         "the image recipes/exe.toml records for it"))
        bad += errs
        bad += verify_exe_source(a.cache, getattr(a, "pc", None), exe)
    rc = 1 if bad else 0
    rc |= verify_bgm(a.cache)
    rc |= verify_opt(a.cache, a.opt_recipe)
    rc |= fmv_verify(a.cache)
    if a.overlays:
        rc |= verify_overlays(a.cache, a.overlays)
    return rc


def verify_exe_source(cache, pc_path, exe):
    """The image against the PC source's BOF3.exe (exe_tables.verify_against_pc):
    the checks the engine made at every start against a BOF3.exe beside the
    game, made once here (docs/exe-retire-round.md, X5). The source is `pc_path`
    (--pc: a PC game folder, its CD's .iso or a .zip of either), else the first
    PC source of the source list beside the cache (<home>/sources.toml, the
    cache being <home>/cache). With none, or one that cannot be read, one line
    says so and the image is checked against the manifest's hash alone (above).
    Returns the problems."""
    import player_sources
    if pc_path:
        row = {"path": os.path.abspath(pc_path), "kind": "pc-folder"}
    else:
        home = os.path.dirname(os.path.abspath(cache))
        row = next((r for r in player_sources.load_sources(home) if r.get("kind") in player_sources.PC_KINDS), None)
    if row is None:
        if exe["build"] == "pc-zh":
            print("  base/exe/ against the PC source: no PC source is listed beside this cache (give --pc); the "
                  "image is checked against the manifest's hash alone")
        return []
    data, why = player_sources.pc_source_exe(row)
    if data is None:
        print("  base/exe/ against the PC source: %s The image is checked against the manifest's hash alone." % why)
        return []
    errs, info = exe_tables.verify_against_pc(cache, data)
    for line in info:
        print("  base/exe/ against the PC source (%s): %s" % (row["path"], line))
    for e in errs:
        print("  base/exe/ against the PC source (%s): %s" % (row["path"], e))
    return errs


def verify_bgm(cache):
    """base/bgm/ (docs/seq-import.md): every file the manifest's `bgm` rows name,
    hashed against its row; no file there that no row names; each song and bank
    read back by seq.py's reader, and each song's bank present; then the rows
    against fixtures/bgm.tsv's for the build they came from - what seq.py makes
    of that build's disc. A cache built with no PSX disc has neither rows nor
    files, and passes."""
    with open(os.path.join(cache, "manifest.toml"), "rb") as fh:
        rows = tomllib.load(fh)["cache"].get("bgm", [])
    root = os.path.join(cache, "base", "bgm")
    held = set()
    for d, _, fs in os.walk(root):
        held |= {os.path.relpath(os.path.join(d, f), cache).replace(os.sep, "/") for f in fs}
    if not rows and not held:
        return 0
    errs, songs, banks, builds = [], {}, set(), set()
    for rel, where, h in rows:
        builds.add(where.split(":", 1)[0])
        p = os.path.join(cache, rel)
        if not os.path.exists(p):
            errs.append("%s: missing" % rel)
            continue
        with open(p, "rb") as fh:
            body = fh.read()
        if sha(body) != h:
            errs.append("%s: not the file the manifest recorded" % rel)
            continue
        try:
            if rel.startswith("base/bgm/bank/"):
                banks.add(seq.read_bank(body)["name"])
            else:
                songs[rel] = seq.read_song(body)["bank"]
        except (ValueError, struct.error) as e:
            errs.append("%s: %s" % (rel, e))
    for rel in sorted(held - {r[0] for r in rows}):
        errs.append("%s: in base/bgm/ but not in the manifest" % rel)
    for rel, b in sorted(songs.items()):
        if b not in banks:
            errs.append("%s: its bank %s is not in the cache" % (rel, b))
    fix, _ = seq.load_fixture() if os.path.exists(seq.FIXTURE) else ({}, None)
    fix.update(ppms.load_fixture())      # a PSP build's rows: fixtures/bgm-psp.tsv (ppms.py)
    against = []
    for bid in sorted(builds):
        want = fix.get(bid)
        if want is None:
            against.append("%s: no fixture rows" % bid)
            continue
        mine = {r[0]: r[2] for r in rows if r[1].startswith(bid + ":")}
        differ = sorted(r for r in mine if r not in want or want[r][2] != mine[r])
        absent = sorted(set(want) - set(mine))
        for r in differ[:10]:
            errs.append("%s: not what seq.py makes of the %s disc (fixtures/bgm.tsv)" % (r, bid))
        if absent:
            errs.append("%d file(s) fixtures/bgm.tsv lists for %s are not in the manifest: %s"
                        % (len(absent), bid, ", ".join(absent[:3])))
        against.append("%s: %d of %d as fixtures/bgm.tsv" % (bid, len(mine) - len(differ), len(want)))
    print("  base/bgm/ (%s): %d files, %d songs, %d banks; %s; %d problem(s)"
          % (", ".join(sorted(builds)) or "no build", len(held), len(songs), len(banks), "; ".join(against), len(errs)))
    for e in errs[:20]:
        print("   ", e)
    return 1 if errs else 0


def verify_overlays(cache, theirs):
    """Each loc/<tag>/ layer (but the target's own, which the recipe checks)
    against an install's <tag>.<NAME>.DAT overlays, byte for byte, both ways.
    A tag the install has no overlays under is not compared. Overlays under a
    retired bare code (`en.`, DIV-0005) are never compared: the engine
    refuses the code, so they are only noted, to delete."""
    rc = 0
    language_tags.note_retired_overlays(theirs)
    loc = os.path.join(cache, "loc")
    for tag in sorted(os.listdir(loc)) if os.path.isdir(loc) else []:
        if tag == tag_of(TARGET):
            continue
        d = os.path.join(loc, tag, "dat")
        ours = set(os.listdir(d))
        lang = tag
        if not any(f.startswith(tag + ".") for f in os.listdir(theirs)):
            print("verify loc/%s: the install has no %s.*.DAT - not compared" % (tag, tag))
            continue
        inst = {f[len(lang) + 1:] for f in os.listdir(theirs) if f.startswith(lang + ".")}
        same = [n for n in sorted(ours & inst)
                if open(os.path.join(d, n), "rb").read() == open(os.path.join(theirs, lang + "." + n), "rb").read()]
        differ = sorted((ours & inst) - set(same))
        print("verify loc/%s against %s/%s.*.DAT: %d identical, %d differ, %d only in the cache, %d only in the install"
              % (tag, theirs, lang, len(same), len(differ), len(ours - inst), len(inst - ours)))
        for n in (differ + sorted(ours ^ inst))[:10]:
            print("   ", n)
        rc |= bool(differ or ours ^ inst)
    return rc


# ---------------------------------------------------------------- the disc's movie
#
# docs/fmv-import.md, docs/psx-media-round.md 2.1. Fmv_Play (src/game/fmv_play.cpp)
# opens CAPCOM.AVI through MCI, from the game directory (the working directory)
# and then the disc root. A PlayStation disc carries the same logo as one MDEC
# stream, LOGO/CAPCOM30.STR: the importer copies its 1,155 raw 2,352-byte sectors
# unchanged to base/fmv/CAPCOM30.STR and the engine decodes them (no ffmpeg). A
# game directory's own CAPCOM.AVI (the PC's) plays first. The same 1,155
# sectors are on all five PSX discs. The PSP's movie (CAPLOGO.PMF) is converted
# by the player's ffmpeg into base/fmv/CAPCOM.AVI (tools/psp_fmv.py).

FMV_NAME, FMV_STR = "CAPCOM.AVI", "LOGO/CAPCOM30.STR"
FMV_STR_NAME = "CAPCOM30.STR"
FMV_DIR = os.path.join("base", "fmv")
# sha256 of the 1,155 sectors' subheader-to-end bytes (raw[16:2352]; the header
# before it holds the sector's address, which differs per disc): measured
# 2026-10-12 on the JP, US, EU, FR and DE images, all equal (docs/fmv-import.md 1).
FMV_SOURCE_SHA256 = "c496080be2e134dba766e89a52bacbae7616239e1e26fe9d0c1242a92d12e915"
FMV_SECTOR = 2352


def fmv_build(sources, out, reuse=None):
    """build's movie row: base/fmv/CAPCOM30.STR from the first PSX disc among
    the sources (its raw sectors, unchanged), and an [fmv] table appended to
    the manifest (the source sectors' hash, the file's hash; or why it was not
    written). No PSX disc and no PC source: the first PSP disc's CAPLOGO.PMF
    instead (tools/psp_fmv.py, by the player's ffmpeg); otherwise nothing, and
    no table. `reuse` is unused: a copy is not worth reusing."""
    import psx_disc
    disc = next((s for s in sources if s.id.startswith("psx-") and hasattr(s, "build")), None)
    # The PSP's movie only where nothing else gives one: no PSX disc and no PC
    # install (whose own capcom.avi install keeps).
    psp = None if any(s.id.startswith("pc-") for s in sources) else \
        next((s for s in sources if s.id.startswith("psp-") and hasattr(s, "build")), None)
    if disc is None and psp is None:
        return
    d = os.path.join(out, FMV_DIR)
    for stale in (FMV_NAME, FMV_STR_NAME, FMV_STR_NAME + ".part"):
        p = os.path.join(d, stale)
        if os.path.exists(p):
            os.remove(p)        # never a stale movie beside a manifest that does not name it
    if disc is None:            # the PSP case: CAPLOGO.PMF (tools/psp_fmv.py, docs/psp-install.md 2)
        import psp_fmv
        fmv_record(out, psp_fmv.convert(psp.id, psp.path, os.path.join(d, FMV_NAME), at3.find_ffmpeg()))
        return
    # Nothing here fails the build: a cooked image or a disc without the file
    # leaves a `skipped` row (review item 1).
    row = {"build": disc.id, "source": FMV_STR}
    image = psx_disc.Disc(disc.path)
    if not image.raw:
        row["skipped"] = ("%s is a cooked image (2,048-byte sectors): the movie's raw sectors are not in it; "
                          "a raw (2,352-byte sector) image carries them" % os.path.basename(disc.path))
    elif FMV_STR.upper() not in image.files:
        row["skipped"] = "no %s on %s" % (FMV_STR, disc.id)
    else:
        secs = xa.sectors(image, FMV_STR)
        src_sha = sha(b"".join(raw[16:] for _, raw in secs))
        row["source_sha256"] = src_sha
        if src_sha != FMV_SOURCE_SHA256:
            row["skipped"] = "%s on %s is not the stream docs/fmv-import.md measured" % (FMV_STR, disc.id)
        else:
            os.makedirs(d, exist_ok=True)
            dst = os.path.join(d, FMV_STR_NAME)
            body = b"".join(raw for _, raw in secs)
            # a temporary name, renamed on success only: no half movie for install to copy (review item 6)
            with open(dst + ".part", "wb") as fh:
                fh.write(body)
            os.replace(dst + ".part", dst)
            row.update(file=FMV_DIR.replace(os.sep, "/") + "/" + FMV_STR_NAME, sha256=sha(body))
    fmv_record(out, row)


def fmv_record(out, row):
    """The [fmv] table appended to the manifest, and build's line."""
    what = ("the disc's logo movie converted by the player's ffmpeg" if "ffmpeg" in row
            else "the disc's logo movie, its raw sectors")
    lines = ["", "# base/fmv/: %s (docs/fmv-import.md)." % what, "[fmv]"]
    lines += ["%s = %s" % (k, toml_str(v)) for k, v in row.items()]
    with open(os.path.join(out, "manifest.toml"), "a", newline="\n", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    if "skipped" in row:
        print("  base/fmv  not written: %s" % row["skipped"])
    else:
        print("  base/fmv  from %s: %s%s" % (row["build"], os.path.basename(row["file"]),
                                            " (%s)" % row["ffmpeg"] if "ffmpeg" in row else ""))


def fmv_avi_header(body):
    """(width, height, frames, video fourcc) from an AVI's avih and first strh, or None."""
    if body[:4] != b"RIFF" or body[8:12] != b"AVI ":
        return None
    at, strh = body.find(b"avih"), body.find(b"strh")
    if at < 0 or strh < 0:
        return None
    frames = struct.unpack_from("<I", body, at + 8 + 16)[0]
    w, h = struct.unpack_from("<II", body, at + 8 + 32)
    return w, h, frames, body[strh + 12:strh + 16].decode("latin1")


def fmv_verify(cache):
    """verify's movie row: present (the file the manifest recorded: the PSX
    disc's STR sectors, or the PSP's AVI of the form psp_fmv writes) or absent
    and why. Absent is not a problem: a cache with no PSX disc has no movie.
    A cache a release before 2026-11-11 built from a PSX disc has the older
    row - `file = base/fmv/CAPCOM.AVI`, the AVI the player's ffmpeg made, with
    an `ffmpeg` key - and `verify` can meet it before a set-up rebuilds it
    (run by hand, or by a tool, on a cache `stale` reports): that row is
    checked as the PSP's AVI is, not as STR sectors. The engine still plays
    that file first (DIV-0214)."""
    with open(os.path.join(cache, "manifest.toml"), "rb") as fh:
        row = tomllib.load(fh).get("fmv")
    stray = [n for n in (FMV_NAME, FMV_STR_NAME) if os.path.isfile(os.path.join(cache, FMV_DIR, n))]
    if row is None or "skipped" in row:
        why = "no PSX or PSP disc among the sources" if row is None else row["skipped"]
        print("  base/fmv/: absent - %s%s" % (why, "; but a %s is there the manifest does not name" % stray[0]
                                             if stray else ""))
        return 1 if stray else 0
    errs, msg = [], ""
    psp = row["build"].startswith("psp-")
    # an AVI by ffmpeg: the PSP's, or the older PSX row (the docstring)
    avi = psp or ("ffmpeg" in row and row.get("file", "").upper().endswith(".AVI"))
    if psp:         # the PSP case (tools/psp_fmv.py)
        import psp_fmv
        if row["source_sha256"] != psp_fmv.SOURCE_SHA256:
            errs.append("its source is not the PMF docs/psp-install.md measured")
    elif row["source_sha256"] != FMV_SOURCE_SHA256:
        errs.append("its source is not the stream docs/fmv-import.md measured")
    path = os.path.join(cache, row["file"])
    if not os.path.isfile(path):
        errs.append("%s: missing" % row["file"])
    else:
        with open(path, "rb") as fh:
            body = fh.read()
        if sha(body) != row["sha256"]:
            errs.append("%s: not the file the manifest recorded" % row["file"])
        if avi:
            hdr = fmv_avi_header(body)
            if hdr is None or hdr[:2] != (640, 480) or hdr[3] != "cvid":
                errs.append("%s: not a 640 x 480 Cinepak AVI (%s)" % (row["file"], hdr))
            else:
                msg = "present, %d x %d, %d frames, %s, as recorded" % hdr
        else:
            n, rest = divmod(len(body), FMV_SECTOR)
            if rest or sha(b"".join(body[i + 16:i + FMV_SECTOR] for i in range(0, len(body), FMV_SECTOR))) \
                    != FMV_SOURCE_SHA256:
                errs.append("%s: its sectors are not the stream docs/fmv-import.md measured" % row["file"])
            else:
                msg = "present, %d raw sectors, as recorded" % n
    print("  base/fmv/: %s from %s (%s); %s" % (os.path.basename(row["file"]), row["build"],
                                               row.get("ffmpeg", "raw sectors"), "; ".join(errs) if errs else msg))
    return 1 if errs else 0


def fmv_check():
    """CI (importer.py check): fmv_verify's row forms on synthetic caches, no
    game data. The older PSX row (an AVI by ffmpeg) passes with a 640 x 480
    Cinepak AVI and fails with a file that is not one; the STR row fails with
    sectors that are not the measured stream's; no row passes; a `skipped` row
    passes, and fails beside a movie file the manifest does not name."""
    import io
    import tempfile
    avih = b"avih" + struct.pack("<I", 56) + struct.pack("<14I", 33333, 0, 0, 0, 231, 0, 2, 0, 640, 480, 0, 0, 0, 0)
    strh = b"strh" + struct.pack("<I", 56) + b"vids" + b"cvid" + bytes(48)
    avi = b"RIFF" + struct.pack("<I", 4 + len(avih) + len(strh)) + b"AVI " + avih + strh
    psx = "psx-us"
    cases = [   # (name, the [fmv] row or None, {file name: bytes}, verify's result)
        ("an older ffmpeg AVI row", dict(build=psx, source=FMV_STR, source_sha256=FMV_SOURCE_SHA256,
                                         file="base/fmv/" + FMV_NAME, sha256=sha(avi), ffmpeg="ffmpeg 7.1"),
         {FMV_NAME: avi}, 0),
        ("an older row whose file is not an AVI", dict(build=psx, source=FMV_STR, source_sha256=FMV_SOURCE_SHA256,
                                                       file="base/fmv/" + FMV_NAME, sha256=sha(b"not an AVI"),
                                                       ffmpeg="ffmpeg 7.1"),
         {FMV_NAME: b"not an AVI"}, 1),
        ("an STR row whose sectors are not the stream", dict(build=psx, source=FMV_STR,
                                                             source_sha256=FMV_SOURCE_SHA256,
                                                             file="base/fmv/" + FMV_STR_NAME,
                                                             sha256=sha(bytes(2 * FMV_SECTOR))),
         {FMV_STR_NAME: bytes(2 * FMV_SECTOR)}, 1),
        ("an STR row without its file", dict(build=psx, source=FMV_STR, source_sha256=FMV_SOURCE_SHA256,
                                             file="base/fmv/" + FMV_STR_NAME, sha256=sha(b"")), {}, 1),
        ("no row", None, {}, 0),
        ("a skipped row", dict(build=psx, source=FMV_STR, skipped="a cooked image"), {}, 0),
        ("a skipped row beside a movie", dict(build=psx, source=FMV_STR, skipped="a cooked image"), {FMV_NAME: avi}, 1),
    ]
    errs = []
    for name, row, files, want in cases:
        with tempfile.TemporaryDirectory() as cache:
            os.makedirs(os.path.join(cache, FMV_DIR))
            with open(os.path.join(cache, "manifest.toml"), "w", newline="\n", encoding="utf-8") as fh:
                fh.write("version = 1\n")
                if row is not None:
                    fh.write("[fmv]\n" + "".join("%s = %s\n" % (k, toml_str(v)) for k, v in row.items()))
            for f, body in files.items():
                with open(os.path.join(cache, FMV_DIR, f), "wb") as fh:
                    fh.write(body)
            with contextlib.redirect_stdout(io.StringIO()) as said:
                got = fmv_verify(cache)
            if got != want:
                errs.append("%s: verify gave %d, not %d (%s)" % (name, got, want, said.getvalue().strip()))
    return errs


def fmv_install(cache, game):
    """install's movie row: the movie the manifest recorded (base/fmv/CAPCOM30.STR
    from a PSX disc, CAPCOM.AVI from a PSP's) to the game directory, where
    Fmv_Play opens it, unless the directory holds a file of that name already
    (under any case): the player's file is kept. A CAPCOM.AVI there stays
    whichever movie is installed: the engine plays it first."""
    import shutil
    names = [n for n in (FMV_NAME, FMV_STR_NAME) if os.path.isfile(os.path.join(cache, FMV_DIR, n))]
    if not names:
        return
    with open(os.path.join(cache, "manifest.toml"), "rb") as fh:
        row = tomllib.load(fh).get("fmv")
    # Only the movie the manifest recorded, whole (review item 6): a file a
    # cut-short build left beside a row that does not name it is not installed.
    name = os.path.basename(row["file"]) if row and "file" in row else None
    if row is None or "skipped" in row or "sha256" not in row or name not in names:
        print("fmv: %s in the cache is not the manifest's (a build cut short?): not installed; rebuild the cache"
              % names[0])
        return
    src = os.path.join(cache, row["file"])
    with open(src, "rb") as fh:
        if sha(fh.read()) != row["sha256"]:
            print("fmv: %s in the cache is not the file the manifest recorded: not installed; rebuild the cache"
                  % name)
            return
    have = [f for f in os.listdir(game) if f.upper() == name.upper()]
    if have:
        print("fmv: %s kept (the game directory's own; remove it to install the disc's)" % have[0])
        return
    shutil.copyfile(src, os.path.join(game, name))
    print("fmv: %s, the disc's logo movie, installed" % name)


# ---------------------------------------------------------------- identify, check

def cmd_identify(a):
    if a.json:      # the launcher's form (docs/install-sources.md section 4)
        import player_sources
        return player_sources.cmd_identify_json(a.path, a.home)
    rc = 0
    for p in a.path:
        r = identify(p)
        print("%s: %s" % (p, "%s (%s)" % r if r else "unknown - nothing would be imported"))
        rc |= r is None
    return rc


def cmd_check(a):
    """The recipe against fixtures/ alone: every container's chunks add up to
    the manifest's size, every source names a build fixtures.toml holds and a
    transform importer.py has, every layer is base or the target's language,
    every enemy table splits into base and that language, and every stand-in
    is a PSX disc's with a known reason. Needs no game data (CI)."""
    rec = load_recipe(a.recipe)
    want = _manifest_rows("fixtures/pc-zh.DAT.files.tsv")
    builds = {b["id"] for b in _fixtures()["build"]}
    errs = []
    names = [f["name"] for f in rec["file"]]
    if sorted(names) != sorted(want):
        errs.append("files: %d in the recipe, %d in the manifest" % (len(names), len(want)))
    n = 0
    for f in rec["file"]:
        size = sum(16 + c["size"] for c in f["chunks"])
        if f["name"] in want and size != want[f["name"]][0]:
            errs.append("%s: chunks add to %d, the manifest says %d" % (f["name"], size, want[f["name"]][0]))
        for c in f["chunks"]:
            n += 1
            if c["layer"] != "base" and c["layer"] != "loc/" + tag_of(TARGET):
                errs.append("%s: layer %s" % (f["name"], c["layer"]))
            for s in sources_of(c):
                if s[0] not in builds:
                    errs.append("%s: source build %s not in fixtures.toml" % (f["name"], s[0]))
                if s[1] not in TRANSFORMS and s[1] != "chunk":
                    errs.append("%s: how %s" % (f["name"], s[1]))
            if ("base" in c) != ("names" in c) or ("names" in c and (c["names"] != "loc/" + tag_of(TARGET)
                                                                      or c["layer"] != "base" or c["kind"] != 0)):
                errs.append("%s: an enemy table's base / names" % f["name"])
            for b, key, sec, h in owns_of(c):
                if b not in OWN_FROM or c["layer"] != "base" or c.get("own_why") not in OWN_WHY or len(h) != 64:
                    errs.append("%s: stand-in %s" % (f["name"], b))
    errs += check_prefer(rec, getattr(a, "prefer", None))
    errs += check_pal_banks(rec, getattr(a, "pal_banks", None))
    oerrs = check_opt(a.opt_recipe)
    serrs = ["seq.py: " + e for e in seq.check()]     # base/bgm/'s writer and reader, a synthetic round trip
    serrs += ["seq.py: " + e for e in seq.check_fixture(builds)]   # fixtures/bgm.tsv's shape and format versions
    serrs += ["ppms.py: " + e for e in ppms.check() + ppms.check_fixture(builds)]   # pPMS round trip, bgm-psp.tsv
    serrs += ["at3.py: " + e for e in at3.check()]   # recipes/psp.snd.toml against the PC's SND/ recipe
    serrs += ["psp_standins.py: " + e for e in psp_standins.check(recipe=a.recipe)]   # recipes/psp-standins.toml
    serrs += ["dial page: " + e for e in dial_check()]   # DIV-0135's repaint, on synthetic pages
    import loc_build                                   # kind 22, the name grid, on a synthetic grid and layer (5a)
    serrs += ["loc_build.py kind 22: " + e for e in loc_build.name_grid_selfcheck()]
    import psp_fmv                                     # the PSP's logo movie: the PSMF demux on a synthetic file
    serrs += ["psp_fmv.py: " + e for e in psp_fmv.check()]
    serrs += ["fmv verify: " + e for e in fmv_check()]   # the [fmv] row's forms, the older ffmpeg AVI row among them
    import cache_walk                                  # DIV-0089: the engine's cache walk against cmd_install
    werrs = cache_walk.check()
    import suites                                      # the launcher's suites against opt.toml and fixtures.toml
    werrs += ["suites.py: " + e for e in suites.check()]
    import build_reuse                                 # a memo a measured step would read unmeasured (HANDOFF 11)
    werrs += ["build_reuse.py: tools/%s.py %s is written at run time and is not in MEMOS" % x
              for x in build_reuse.lint()]
    for e in (errs + oerrs + serrs + werrs)[:30]:
        print("ERROR", e)
    print("importer check: %d files, %d chunks, %d error(s); recipes/opt.toml %d layers, %d error(s)"
          % (len(names), n, len(errs), len(load_opt_recipe(a.opt_recipe)) if os.path.exists(a.opt_recipe or OPT_RECIPE) else 0,
             len(oerrs)))
    print("seq / ppms / at3 / psp_fmv check: synthetic SEP, pPMS and VAB round trips, fixtures/bgm.tsv and "
          "bgm-psp.tsv, recipes/psp.snd.toml, "
          "recipes/psp-standins.toml, a synthetic PSMF, the [fmv] row's forms, the dial page's repaint, "
          "kind 22's name grid in a synthetic FIRST.DAT layer (docs/new-game-round.md 5a), "
          "%d error(s)" % len(serrs))
    print("cache_walk / suites / build_reuse check: the engine's cache walk against install on a synthetic cache, "
          "the suites, the memos every measured step empties, %d error(s)" % len(werrs))
    errs += oerrs + serrs + werrs
    return exe_tables.cmd_check(a) | (1 if errs else 0)


# Functions the exe-retire round changed in how a piece is made and not in
# what a player plays with it (docs/exe-retire-round.md X3, step 5): measured
# 2026-11-19 on an install the base's importer (5d6bcbd9) made from the PC
# folder, `stale` named game-pc (copy_pc: BOF3.exe no longer copied, X5) and
# manifest (write_manifest: [build] install_kind, X1, which an older manifest
# answers from its loc/zh-CN rows); game-install also reads original_available
# and, on a disc-built install, install_base (X3: the cache's kind in place of
# BOF3.exe beside the game). A re-setup for these alone would swap the game
# folder whole to drop a file nothing reads. Each is pinned by its build_reuse
# digest before and after the round (CPython 3.13's bytecode, the release's
# Python): a record whose only difference is one of these holds; any other
# change to the function - before or after - is stale as ever.
STALE_SAME = (
    ("tools/player_sources.py", "copy_pc",
     "44f15e1d1fcab5acd4639efdb5e9890a00c60946740256511bf92fd4a2711ba3",
     "6702f0f232006099b84eca62974a61bf8598ee13a6cc8932754db2030457c579"),
    ("tools/importer.py", "write_manifest",
     "3cb06b824955e0a63c56b005c710ddf2612c00874d01962d257e9ddb84339008",
     "8e58b610c87bf2ba76a0210ed5154a84c240962cd2106835bdf1eb28a2a4156e"),
    ("tools/language_tags.py", "original_available",
     "2a918dc4ef45ef3f4520ba489f908c916c340713abd6cd2881201a996016592d",
     "7f04c57949cea71581883a4078df99916ade1dea80a2b91f03df045f2e1c552d"),
    ("tools/importer.py", "install_base",
     "73d17d83e1c3ce738989b7fa69428d85d34d8e5b3635cf0b1cd2887ab61e0310",
     "7ad6af21b4b3bc58db4ad687c45dd6098f09321052ee3336351bf31e1b7f723b"),
)
# The same for a data file a step reads whole (build_reuse.SHIPPED_DATA), by
# its sha256 before and after: on a disc-built install made by the base's
# importer, `stale` named exe (src/hook/exe_own.cpp changed): X2 changed one
# log line's text there, and X6 (D432) one more, not a region exe_tables.py
# reads. The after-digest is of the file as checked out on Windows (CRLF).
STALE_SAME_DATA = (
    ("src/hook/exe_own.cpp",
     "1e6f881f4c7864d12aa3de4d8b41ee3ca94d8e81152d6c28282a44e26c286120",
     "640dd46df1450865ac1fdf7e193bcf8d20d2229ed5396d7b49afc9b3a42ce441"),
)


def stale_same(cache, step):
    """True when `step`'s record holds once each STALE_SAME function recorded at
    its digest before the round is read at its digest after it, and the file
    holds exactly that after-digest now; each STALE_SAME_DATA file likewise
    by its sha256."""
    import copy
    import build_reuse
    rec = build_reuse.read_record(cache, step)
    if not isinstance(rec, dict):
        return False
    patched, changed = copy.deepcopy(rec), False
    for rel, q, before, after in STALE_SAME:
        row = patched.get("code", {}).get(rel, {})
        now = build_reuse._file_code(rel)
        if row.get(q) == [before] and now is not None and {d for d, _ in now.get(q, [])} == {after}:
            row[q] = [after]
            changed = True
    data = patched.get("data", {})
    for rel, before, after in STALE_SAME_DATA:
        p = os.path.join(ROOT, rel)
        if data.get(rel) != before or not os.path.isfile(p):
            continue
        with open(p, "rb") as fh:
            if sha(fh.read()) == after:
                data[rel] = after
                changed = True
    return changed and build_reuse.why_stale(patched) is None


def cmd_stale(a):
    """Which pieces of an install's cache this release's tools would make
    differently (HANDOFF item 11, docs/install-staleness.md): each step's
    measured record (tools/build_reuse.py) against the code, the module
    values and the data files as they are now. For the launcher: one line
    `stale <step>\t<reason>` a piece, then `stale N` and exit 1; or `fresh`
    and exit 0; or `none` and exit 2 when there is no cache to judge. A
    setup then rebuilds the stale pieces and takes the rest from the cache.
    A piece whose only change is one of STALE_SAME's is not stale: it is said
    on a `same <step>\t<reason>` line, which the launcher does not read."""
    import build_reuse
    cache = a.cache or os.path.join(a.home, "cache")
    if not os.path.isfile(os.path.join(cache, "manifest.toml")):
        print("none")
        return 2
    try:
        rows = build_reuse.stale(cache)
        same = [(step, why) for step, why in rows if stale_same(cache, step)]
    except Exception as e:      # judged stale, never fresh, when the check itself fails
        rows, same = [("cache", "the check failed: %s: %s" % (type(e).__name__, e))], []
    for step, why in same:
        print("same %s\t%s, a change of the exe-retire round that plays the same" % (step, why))
    rows = [r for r in rows if r not in same]
    for step, why in rows:
        print("stale %s\t%s" % (step, why))
    print("stale %d" % len(rows) if rows else "fresh", flush=True)
    return 1 if rows else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = ap.add_subparsers(dest="cmd", required=True)
    p = s.add_parser("recipes")
    p.add_argument("--dat", required=True, help="the PC port's DAT/ directory")
    p.add_argument("--disc", action="append", default=[], help="a held disc, any order; repeat")
    p.add_argument("--region", default=os.path.join(ROOT, "analysis", "region", "psx-jp_vs_pc-zh.json"),
                   help="region_diff.py pc's output, for the class of chunks no disc carries")
    p.add_argument("--pairs", default=os.path.join(ROOT, "analysis", "region"),
                   help="where region_diff.py pair's psx-jp_vs_<build>.json are, for the own-section stand-ins")
    p.add_argument("--out")
    p = s.add_parser("identify")
    p.add_argument("path", nargs="+")
    p.add_argument("--json", action="store_true", help="one JSON object a line: path, ok, build, kind, label, "
                   "problem (docs/install-sources.md); also folders, .zip, BOF3.exe")
    p.add_argument("--home", help="unpack a .zip under HOME/cache/tmp (default BOF3X_HOME's, else the system's temp)")
    p = s.add_parser("sources", help="the player's source list, HOME/sources.toml (docs/install-sources.md)")
    p.add_argument("--home", required=True)
    sa = p.add_subparsers(dest="action", required=True)
    q = sa.add_parser("list")
    q.add_argument("--json", action="store_true")
    q = sa.add_parser("add")
    q.add_argument("path")
    q.add_argument("--json", action="store_true")
    q = sa.add_parser("remove")
    q.add_argument("path")
    p = s.add_parser("setup", help="build HOME/cache and lay out HOME/game from HOME/sources.toml")
    p.add_argument("--home", required=True)
    p.add_argument("--json-progress", action="store_true",
                   help="stdout carries only progress / done / error lines; the build's own lines go to HOME/setup.log")
    p.add_argument("--permille", action="store_true",
                   help="with --json-progress: each progress line carries the whole setup's part done, in thousandths, "
                        "after <total> (docs/install-sources.md section 4)")
    p.add_argument("--ffmpeg", help="the player's ffmpeg.exe (else BOF3X_FFMPEG, else the PATH's)")
    p.add_argument("--game-in-place", metavar="DIR",
                   help="DIR, the PC game folder in the source list, stays the game folder: setup builds HOME/cache "
                        "alone, lays out no HOME/game and does not change DIR; kept in sources.toml for every later "
                        "setup (the launcher's set-up of a game folder that has no image, docs/exe-retire-round.md X3)")
    p.add_argument("--second-rows", action="store_true",
                   help="also build the second-language reading-row layers ruby-<second>-<main>, one for every "
                        "ordered pair of held text languages (docs/reading-row-second.md 5; slow with many "
                        "languages). Without it none is built, and none of the previous cache is kept")
    p = s.add_parser("build")
    p.add_argument("--source", action="append", required=True, help="a PC DAT/, BOF3.exe or a disc; order is preference")
    p.add_argument("--out", required=True)
    p.add_argument("--lang", action="append", default=[],
                   help="a language layer to build (repeat): a tag (en-US, en-150, fr-FR, de-DE, ja-JP; the "
                        "bare en/fr/de/ja are retired, DIV-0005); needs the PC's DAT/, BOF3.exe and that disc")
    p.add_argument("--opt", action="append", default=[],
                   help="an optional layer to build (repeat): %s; needs a PSP disc, area4-walls a US, European, "
                        "French or German PSX disc, and is built by default when one is given (docs/opt-layers.md); "
                        "beside a PlayStation base also %s (docs/launcher-suites.md 9)"
                        % (", ".join(OPT_LAYERS), ", ".join(psp_layers.load())))
    p.add_argument("--no-opt", action="append", default=[],
                   help="a default layer not to build (repeat): %s" % ", ".join(DEFAULT_OPT))
    p.add_argument("--preset", help="a named source order plus layers: %s; the sources are still given "
                                    "with --source, in any order" % ", ".join(PRESETS))
    p.add_argument("--recipe")
    p.add_argument("--opt-recipe")
    p.add_argument("--prefer", help="the base policy's table (default recipes/prefer.toml)")
    p.add_argument("--pal-banks", help="the European discs' own area banks (default recipes/pal-banks.toml, D257)")
    p.add_argument("--psp-available", action="store_true",
                   help="also every PSP layer the sources can build (not on a PSP base): what setup builds, so the "
                        "launcher's suites can offer them (docs/install-sources.md 5)")
    p.add_argument("--reuse", help="a previous cache: its movie, sound effects and language layers are taken "
                                   "when made from the same inputs by the same code (IDEAS I42)")
    p = s.add_parser("opt-recipes")
    p.add_argument("--dat", required=True, help="the PC port's DAT/ directory")
    p.add_argument("--disc", action="append", default=[], help="the JP, US and both PSP discs, and any other "
                   "Western PSX disc for area4-walls' `on`; repeat")
    p.add_argument("--pairs", default=os.path.join(ROOT, "analysis", "region"),
                   help="where region_diff.py pair's psx-jp_vs_psp-jp.json is")
    p.add_argument("--recipe")
    p.add_argument("--out")
    p = s.add_parser("install")
    p.add_argument("--cache", required=True)
    p.add_argument("--game", required=True, help="a game directory: its DAT/ receives the overlays")
    p.add_argument("--base", action="store_true",
                   help="a disc-only install: lay DAT/, SND/ and BGM/ from the cache first (no BOF3.exe there)")
    p.add_argument("--lang", action="append", default=[], help="a loc/<tag>/ layer to install (repeat)")
    p.add_argument("--opt", action="append", default=[], help="an opt/<name>/ layer to install (repeat)")
    p.add_argument("--no-opt", action="append", default=[],
                   help="a default layer (%s, installed whenever the cache holds it) to leave out, removing "
                        "its files from DAT/ (repeat)" % ", ".join(DEFAULT_OPT))
    p = s.add_parser("verify")
    p.add_argument("--cache", required=True)
    p.add_argument("--overlays", help="an install's DAT/ whose <lang>.*.DAT overlays the cache's loc/ layers must equal")
    p.add_argument("--pc", help="the PC source to check base/exe/ against (a PC game folder, its CD's .iso or a .zip "
                                "of either); default the first PC source of <cache>/../sources.toml")
    p.add_argument("--recipe")
    p.add_argument("--opt-recipe")
    p.add_argument("--prefer")
    p.add_argument("--pal-banks")
    p = s.add_parser("check")
    p.add_argument("--recipe")
    p.add_argument("--opt-recipe")
    p.add_argument("--prefer")
    p.add_argument("--pal-banks")
    p = s.add_parser("pal-banks", help="recipes/pal-banks.toml from the European PSX discs (D257)")
    p.add_argument("--disc", action="append", required=True, help="a European PSX disc; repeat")
    p.add_argument("--recipe")
    p.add_argument("--out")
    p = s.add_parser("stale", help="which pieces of an install's cache this release would make differently")
    g = p.add_mutually_exclusive_group(required=True)
    g.add_argument("--home", help="the install's home folder; its cache folder is judged")
    g.add_argument("--cache")
    a = ap.parse_args()
    if a.cmd in ("sources", "setup", "stale") or (a.cmd == "identify" and a.json):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")     # the launcher's forms: player paths in any script
    if a.cmd in ("sources", "setup"):
        import player_sources
        sys.exit((player_sources.cmd_sources if a.cmd == "sources" else player_sources.cmd_setup)(a) or 0)
    fn = {"recipes": cmd_recipes, "identify": cmd_identify, "build": cmd_build, "verify": cmd_verify,
          "check": cmd_check, "opt-recipes": cmd_opt_recipes, "install": cmd_install, "stale": cmd_stale,
          "pal-banks": cmd_pal_banks}[a.cmd]
    sys.exit(fn(a) or 0)


if __name__ == "__main__":
    main()
