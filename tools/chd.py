#!/usr/bin/env python
"""Read a CHD disc image (MAME's compressed hunks, version 5) as the image it
was made from.

`open_image(path)` gives a read-only, seekable file whose bytes are the
source image's:

  a CD made by `chdman createcd` (a PlayStation disc): the first track's raw
      sectors, 2,352 bytes each - the `.bin` a `.cue` names as its first
      BINARY track. The later tracks (CD audio) are not read.
  an image made by `chdman createdvd` or `createraw` (a PSP disc): the
      `.iso`'s bytes.

So `psx_disc.Disc` reads a `.chd` as it reads a `.bin` or an `.iso`.

Written from the format, standard library only (zlib and lzma): the hunk
map's Huffman coding, the codecs `cdlz`, `cdzl`, `cdzs`, `lzma`, `zlib`, `zstd` and stored
hunks, and for a CD the sync bytes and the P and Q parity that `chdman` takes
out of a data sector and a reader computes again. What it does not read it
refuses with a sentence (ChdError): versions before 5, a CHD that needs a
parent, and the codecs `cdfl` / `flac` (FLAC, which `chdman` picks for CD
audio), `huff` and `avhu` where a hunk that is read uses one. Zstandard
(`zstd`, `cdzs`) is read where the Python has it: 3.14's own module, or the
`zstandard` package; with neither, a sentence.

    python tools/chd.py info  DISC.chd            the header, the tracks, the hunks by codec
    python tools/chd.py sha   DISC.chd            sha256 of the image (compare with the .bin's or .iso's)
    python tools/chd.py selftest                  the map decoder, the parity and a CHD made in memory

A CHD of a game disc is game data, as the disc is: never committed
(CLAUDE.md rule 1).
"""
import argparse
import functools
import hashlib
import io
import lzma
import operator
import os
import struct
import sys
import zlib

MAGIC = b"MComprHD"
V5_HEADER = 124
CD_FRAME, CD_SECTOR, CD_SUB = 2448, 2352, 96          # a CHD's CD frame: the raw sector and its subcode
CD_SYNC = b"\x00" + b"\xff" * 10 + b"\x00"
CD_TRACK_PAD = 4                                       # each track's frames are padded to a multiple of this
ECC_P, ECC_Q = 0x81C, 0x8C8                            # the parity fields of a raw sector

# the hunk map's entry types (a compressed map's symbols; 0..6 are also a decoded entry's type)
T_CODEC0, T_NONE, T_SELF, T_PARENT = 0, 4, 5, 6
T_RLE_SMALL, T_RLE_LARGE, T_SELF_0, T_SELF_1, T_PARENT_SELF, T_PARENT_0, T_PARENT_1 = 7, 8, 9, 10, 11, 12, 13


class ChdError(Exception):
    """One sentence for the player: why this CHD is not read."""


# ---------------------------------------------------------------- bits and the map's Huffman code

class _Bits:
    """A big-endian bit reader over bytes; reading past the end gives zeros, as MAME's does."""

    def __init__(self, data):
        self.v = int.from_bytes(data, "big")
        self.left = len(data) * 8

    def read(self, n):
        if n == 0:
            return 0
        self.left -= n
        if self.left >= 0:
            return (self.v >> self.left) & ((1 << n) - 1)
        return ((self.v << -self.left) & ((1 << n) - 1)) if self.left > -n else 0

    def peek(self, n):
        left = self.left - n
        if left >= 0:
            return (self.v >> left) & ((1 << n) - 1)
        return ((self.v << -left) & ((1 << n) - 1)) if left > -n else 0

    def skip(self, n):
        self.left -= n


def _huffman_rle_tree(bits, numcodes, maxbits):
    """The code lengths of `numcodes` symbols, stored run-length coded, and from
    them the lookup table of the canonical code: table[next maxbits bits] =
    (symbol, its length)."""
    numbits = 5 if maxbits >= 16 else 4 if maxbits >= 8 else 3
    lengths = []
    while len(lengths) < numcodes:
        n = bits.read(numbits)
        if n != 1:
            lengths.append(n)
            continue
        n = bits.read(numbits)
        if n == 1:
            lengths.append(1)
        else:
            lengths.extend([n] * (bits.read(numbits) + 3))
    if len(lengths) != numcodes:
        raise ChdError("This CHD's hunk map is damaged (its code table does not end where it should).")
    histo = [0] * 33
    for n in lengths:
        if n > maxbits:
            raise ChdError("This CHD's hunk map is damaged (a code longer than its limit).")
        histo[n] += 1
    start = 0
    for n in range(32, 0, -1):
        nxt = (start + histo[n]) >> 1
        if n != 1 and nxt * 2 != start + histo[n]:
            raise ChdError("This CHD's hunk map is damaged (its code table is not a full code).")
        histo[n] = start
        start = nxt
    table = [None] * (1 << maxbits)
    for sym, n in enumerate(lengths):
        if n:
            code = histo[n]
            histo[n] += 1
            shift = maxbits - n
            for i in range(code << shift, (code + 1) << shift):
                table[i] = (sym, n)
    return table


def _decode_map(raw, hunks, hunkbytes, unitbytes, header):
    """The compressed map: [(type, offset, length)] for every hunk. `header` is
    the map's 16 bytes (length, first offset, crc, the three field widths) and
    `raw` the bit stream after it."""
    first = int.from_bytes(header[4:10], "big")
    lengthbits, selfbits, parentbits = header[12], header[13], header[14]
    bits = _Bits(raw)
    table = _huffman_rle_tree(bits, 16, 8)

    def one():
        e = table[bits.peek(8)]
        if e is None:
            raise ChdError("This CHD's hunk map is damaged (a code that is in no table).")
        bits.skip(e[1])
        return e[0]

    types, last, rep = [], 0, 0
    for _ in range(hunks):
        if rep:
            rep -= 1
        else:
            v = one()
            if v == T_RLE_SMALL:
                rep = 2 + one()
            elif v == T_RLE_LARGE:
                rep = 2 + 16 + (one() << 4)
                rep += one()
            else:
                last = v
        types.append(last)
    # MAME writes a run's first entry and then counts the run; the entry above is that first one
    out, cur, last_self, last_parent = [], first, 0, 0
    per = hunkbytes // unitbytes
    for num, t in enumerate(types):
        off, length = cur, 0
        if t < T_NONE:
            length = bits.read(lengthbits)
            cur += length
            bits.read(16)
        elif t == T_NONE:
            length = hunkbytes
            cur += length
            bits.read(16)
        elif t == T_SELF:
            last_self = off = bits.read(selfbits)
        elif t == T_PARENT:
            last_parent = off = bits.read(parentbits)
        elif t in (T_SELF_0, T_SELF_1):
            last_self += t == T_SELF_1
            t, off = T_SELF, last_self
        elif t == T_PARENT_SELF:
            t = T_PARENT
            last_parent = off = num * per
        elif t in (T_PARENT_0, T_PARENT_1):
            if t == T_PARENT_1:
                last_parent += per
            t, off = T_PARENT, last_parent
        else:
            raise ChdError("This CHD's hunk map is damaged (an entry type that does not exist).")
        out.append((t, off, length))
    return out


# ---------------------------------------------------------------- a CD sector's parity

# Constants, built once at import and never written again: x -> 2x in GF(2^8)
# (the polynomial 0x11D), and the inverse of x -> x ^ 2x.
ECC_FWD = bytes(((i << 1) ^ (0x11D if i & 0x80 else 0)) & 0xFF for i in range(256))
ECC_BACK = bytes(sorted(range(256), key=lambda i: i ^ ECC_FWD[i]))


def _ecc_rows(major_count, minor_count, major_mult, minor_inc):
    """For each of the `minor_count` steps, a getter of the `major_count` source
    bytes that step adds, one for each parity byte."""
    size = major_count * minor_count
    rows = []
    for minor in range(minor_count):
        idx = [((m >> 1) * major_mult + (m & 1) + minor * minor_inc) % size for m in range(major_count)]
        rows.append(operator.itemgetter(*idx))
    return tuple(rows)


ECC_P_ROWS = _ecc_rows(86, 24, 2, 86)
ECC_Q_ROWS = _ecc_rows(52, 43, 86, 88)


def _ecc_block(src, rows, count):
    """The 2 * count parity bytes of one block: every parity byte's Reed-Solomon
    pair, all `count` at once as one integer."""
    a = b = 0
    for get in rows:
        t = int.from_bytes(bytes(get(src)), "big")
        b ^= t
        a = int.from_bytes((a ^ t).to_bytes(count, "big").translate(ECC_FWD), "big")
    hi = (int.from_bytes(a.to_bytes(count, "big").translate(ECC_FWD), "big") ^ b).to_bytes(count, "big").translate(ECC_BACK)
    return hi + (int.from_bytes(hi, "big") ^ b).to_bytes(count, "big")


def sector_ecc(sector):
    """The 276 bytes of P then Q parity for a raw 2,352-byte data sector
    (bytes 0x81C..0x92F). A mode 2 sector's address counts as zeros."""
    src = bytearray(sector[12:ECC_P])
    if sector[15] == 2:
        src[0:4] = b"\0\0\0\0"
    p = _ecc_block(src, ECC_P_ROWS, 86)
    return p + _ecc_block(bytes(src) + p, ECC_Q_ROWS, 52)


# ---------------------------------------------------------------- the hunks' codecs

def _inflate(data, size):
    d = zlib.decompressobj(-15)
    out = d.decompress(data, size)
    if len(out) != size:
        raise ChdError("This CHD is damaged (a zlib hunk is %d bytes of %d)." % (len(out), size))
    return out


def _unlzma(data, size):
    # chdman's LZMA: a bare LZMA1 stream with lc 3, lp 0, pb 2, no header and no end mark;
    # the dictionary is at most the hunk, so any size from the hunk's up decodes it
    d = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[
        {"id": lzma.FILTER_LZMA1, "lc": 3, "lp": 0, "pb": 2, "dict_size": max(1 << 16, size)}])
    try:
        out = d.decompress(data, size)
    except lzma.LZMAError as e:
        raise ChdError("This CHD is damaged (an LZMA hunk does not decode: %s)." % e)
    if len(out) != size:
        raise ChdError("This CHD is damaged (an LZMA hunk is %d bytes of %d)." % (len(out), size))
    return out


@functools.lru_cache(maxsize=None)
def _zstd_module():
    """Zstandard's one-shot decompress: Python 3.14's own module, else the
    `zstandard` package if this Python has it, else None."""
    try:
        from compression import zstd                   # Python 3.14 and later
        return zstd.decompress
    except ImportError:
        pass
    try:
        import zstandard
        return lambda data: zstandard.ZstdDecompressor().decompressobj().decompress(data)
    except ImportError:
        return None


def _unzstd(data, size):
    dec = _zstd_module()
    if dec is None:
        raise ChdError("This CHD is packed with Zstandard, which this Python (%d.%d) does not read: Python 3.14 "
                       "does, and so does the `zstandard` package. Or convert the image back (chdman extractcd "
                       "or extractdvd) and add that." % sys.version_info[:2])
    try:
        out = dec(data)
    except Exception as e:
        raise ChdError("This CHD is damaged (a Zstandard hunk does not decode: %s)." % e)
    if len(out) != size:
        raise ChdError("This CHD is damaged (a Zstandard hunk is %d bytes of %d)." % (len(out), size))
    return out


_PLAIN = {b"zlib": _inflate, b"lzma": _unlzma, b"zstd": _unzstd}
_CD = {b"cdzl": (_inflate, _inflate), b"cdlz": (_unlzma, _inflate), b"cdzs": (_unzstd, _unzstd)}   # the sectors', the subcode's
_NAMES = {b"cdfl": "FLAC (cdfl), which chdman uses for CD audio", b"flac": "FLAC",
          b"huff": "Huffman (huff)", b"avhu": "the laserdisc codec (avhu)"}


def _cd_hunk(codec, data, hunkbytes):
    """A CD hunk: the parity flags, the length of the sectors' stream, that
    stream by the codec's first decoder, then the subcode by its second. The
    sync is put back in each flagged sector; its parity is not, and the frames
    that still want it are returned with the hunk (`Chd.parity`): most reads
    take a sector's 2,048 bytes of data and never its parity, and the parity
    is three quarters of the time of a read."""
    base, subcode = codec
    frames = hunkbytes // CD_FRAME
    flag_bytes = (frames + 7) // 8
    len_bytes = 2 if hunkbytes < 65536 else 3
    n = int.from_bytes(data[flag_bytes:flag_bytes + len_bytes], "big")
    head = flag_bytes + len_bytes
    sectors = base(data[head:head + n], frames * CD_SECTOR)
    sub = subcode(data[head + n:], frames * CD_SUB)
    out, owed = bytearray(hunkbytes), set()
    for f in range(frames):
        at = f * CD_FRAME
        out[at:at + CD_SECTOR] = sectors[f * CD_SECTOR:(f + 1) * CD_SECTOR]
        out[at + CD_SECTOR:at + CD_FRAME] = sub[f * CD_SUB:(f + 1) * CD_SUB]
        if data[f >> 3] & (1 << (f & 7)):
            out[at:at + 12] = CD_SYNC
            owed.add(f)
    return out, owed


# ---------------------------------------------------------------- the file

class Chd:
    """A version 5 CHD: its header, its metadata, its map, and any hunk."""

    CACHE = 16

    def __init__(self, path):
        self.name = path
        self.f = open(path, "rb")
        try:
            self._open()
        except Exception:
            self.f.close()
            raise

    def _open(self):
        h = self.f.read(V5_HEADER)
        if h[:8] != MAGIC:
            raise ChdError("This is not a CHD file.")
        length, version = struct.unpack_from(">II", h, 8)
        if version != 5:
            raise ChdError("This CHD is version %d; version 5 is read (chdman copy makes one)." % version)
        if length != V5_HEADER or len(h) != V5_HEADER:
            raise ChdError("This CHD is damaged (its header is cut short).")
        self.codecs = [h[16 + 4 * i:20 + 4 * i] for i in range(4)]
        self.logicalbytes, self.mapoffset, self.metaoffset = struct.unpack_from(">QQQ", h, 32)
        self.hunkbytes, self.unitbytes = struct.unpack_from(">II", h, 56)
        if any(h[104:124]):
            raise ChdError("This CHD needs a parent CHD (it holds only what differs from another image); "
                           "a whole one is read.")
        if not self.hunkbytes or not self.unitbytes or self.hunkbytes % self.unitbytes:
            raise ChdError("This CHD is damaged (its hunk size is not a whole number of units).")
        self.hunks = (self.logicalbytes + self.hunkbytes - 1) // self.hunkbytes
        self.compressed = any(self.codecs[0])
        self.meta = self._metadata()
        self.map = self._map()
        self._cache = {}

    def _metadata(self):
        out, off, seen = [], self.metaoffset, 0
        while off:
            self.f.seek(off)
            e = self.f.read(16)
            if len(e) != 16 or seen > 4096:
                raise ChdError("This CHD is damaged (its metadata list does not end).")
            n = int.from_bytes(e[5:8], "big")
            out.append((e[0:4], self.f.read(n)))
            off = int.from_bytes(e[8:16], "big")
            seen += 1
        return out

    def _map(self):
        self.f.seek(self.mapoffset)
        if not self.compressed:                        # stored: a 4-byte hunk number for each hunk
            raw = self.f.read(4 * self.hunks)
            return [(T_NONE, struct.unpack_from(">I", raw, 4 * i)[0] * self.hunkbytes, self.hunkbytes)
                    for i in range(self.hunks)]
        header = self.f.read(16)
        return _decode_map(self.f.read(struct.unpack_from(">I", header, 0)[0]), self.hunks, self.hunkbytes,
                           self.unitbytes, header)

    def close(self):
        self.f.close()

    def hunk(self, num):
        """[the hunk's bytes, the CD frames in it whose parity is not computed yet
        (`parity` computes one); None where the hunk has no such frames]."""
        got = self._cache.get(num)
        if got is None:
            got = list(self._hunk(num, 0))
            if len(self._cache) >= self.CACHE:
                self._cache.pop(next(iter(self._cache)))
            self._cache[num] = got
        return got

    @staticmethod
    def parity(entry, frame):
        """Put the P and Q parity into `frame` of a hunk `hunk` returned, if it is owed."""
        if entry[1] and frame in entry[1]:
            at = frame * CD_FRAME
            entry[0][at + ECC_P:at + ECC_P + 276] = sector_ecc(entry[0][at:at + CD_SECTOR])
            entry[1].discard(frame)

    def _hunk(self, num, depth):
        t, off, length = self.map[num]
        if t == T_SELF:
            if off >= self.hunks or depth > 8:
                raise ChdError("This CHD is damaged (a hunk repeats one that is not there).")
            return self._hunk(off, depth + 1)
        if t == T_PARENT:
            raise ChdError("This CHD needs a parent CHD; a whole one is read.")
        if t == T_NONE and not off and not self.compressed:
            return bytes(self.hunkbytes), None         # a stored CHD's hunk 0 offset: never written
        self.f.seek(off)
        data = self.f.read(length)
        if len(data) != length:
            raise ChdError("This CHD is cut short (hunk %d of %d is past its end)." % (num, self.hunks))
        if t == T_NONE:
            return data, None
        codec = self.codecs[t]
        if codec in _PLAIN:
            return _PLAIN[codec](data, self.hunkbytes), None
        if codec in _CD:
            return _cd_hunk(_CD[codec], data, self.hunkbytes)
        raise ChdError("This CHD's hunk %d is packed with %s, which is not read here. Convert the image back "
                       "(chdman extractcd or extractdvd) and add that." % (num, _NAMES.get(codec, repr(codec))))

    def tracks(self):
        """A CD's tracks from the metadata: [{track, type, frames, start}], `start`
        the track's first frame in the CHD. Empty for an image that is not a CD."""
        out, start = [], 0
        for tag, data in self.meta:
            if tag not in (b"CHT2", b"CHTR"):
                continue
            words = data.split(b"\0")[0].decode("latin1").split()
            row = dict(w.split(":", 1) for w in words if ":" in w)
            try:
                frames = int(row["FRAMES"])
                out.append(dict(track=int(row["TRACK"]), type=row["TYPE"], frames=frames, start=start,
                                pregap=int(row.get("PREGAP", 0))))
            except (KeyError, ValueError):
                raise ChdError("This CHD is damaged (a track's description does not read).")
            start += frames + (-frames) % CD_TRACK_PAD
        if any(tag in (b"CHCD", b"CHGD", b"CHGT") for tag, _ in self.meta) and not out:
            raise ChdError("This CHD describes its tracks in a form that is not read (an old CD or a GD-ROM).")
        return sorted(out, key=lambda r: r["track"])

    def codec_census(self, first=0, last=None):
        """{codec name or 'stored' / 'repeat': hunks} over the hunks [first, last)."""
        out = {}
        for t, _, _ in self.map[first:last]:
            k = ("stored" if t == T_NONE else "repeat" if t == T_SELF else "parent" if t == T_PARENT
                 else self.codecs[t].decode("latin1"))
            out[k] = out.get(k, 0) + 1
        return out


class Image(io.RawIOBase):
    """The source image of a CHD as a read-only file: `unit` bytes are kept of
    each `stride` bytes of the CHD's data, `size` bytes in all."""

    def __init__(self, chd, unit, stride, size):
        super().__init__()
        self.chd, self.unit, self.stride, self.size = chd, unit, stride, size
        self.name = chd.name
        self.pos = 0

    def readable(self):
        return True

    def seekable(self):
        return True

    def tell(self):
        return self.pos

    def seek(self, off, whence=0):
        self.pos = off if whence == 0 else self.pos + off if whence == 1 else self.size + off
        return self.pos

    def read(self, n=-1):
        end = self.size if n is None or n < 0 else min(self.size, self.pos + n)
        out = bytearray()
        per = self.chd.hunkbytes // self.stride
        while self.pos < end:
            unit, within = divmod(self.pos, self.unit)
            hunk, u = divmod(unit, per)
            entry = self.chd.hunk(hunk)
            take = min(end - self.pos, self.unit - within)
            if entry[1] and within + take > ECC_P:      # a read that reaches a CD sector's parity
                self.chd.parity(entry, u)
            data = entry[0]
            if within == 0 and take == self.unit and self.stride == self.unit:      # whole units, no gaps: to the hunk's end
                take = min(end - self.pos, (per - u) * self.unit)
            out += data[u * self.stride + within:u * self.stride + within + take]
            self.pos += take
        return bytes(out)

    def readinto(self, b):
        data = self.read(len(b))
        b[:len(data)] = data
        return len(data)

    def close(self):
        if not self.closed:
            self.chd.close()
        super().close()


def open_image(path):
    """The CHD at `path` as the image it was made from (the module's text)."""
    chd = Chd(path)
    try:
        tracks = chd.tracks()
        if tracks:
            if chd.unitbytes != CD_FRAME:
                raise ChdError("This CHD is damaged (a CD whose frames are %d bytes)." % chd.unitbytes)
            t = tracks[0]
            if t["type"] == "AUDIO":
                raise ChdError("This CHD's first track is CD audio; a game disc's first track holds its files.")
            if t["start"]:
                raise ChdError("This CHD is damaged (its first track does not start the disc).")
            return Image(chd, CD_SECTOR, CD_FRAME, t["frames"] * CD_SECTOR)
        return Image(chd, chd.unitbytes, chd.unitbytes, chd.logicalbytes)
    except Exception:
        chd.close()
        raise


def is_chd(path):
    try:
        with open(path, "rb") as f:
            return f.read(8) == MAGIC
    except OSError:
        return False


# ---------------------------------------------------------------- self-test: no game data

def _put_bits(fields):
    v = n = 0
    for value, width in fields:
        v = (v << width) | value
        n += width
    pad = (-n) % 8
    return (v << pad).to_bytes((n + pad) // 8, "big")


def _make_sector(lba, mode, body):
    """A raw sector with a right sync and parity, by the plain definition of the
    parity (byte by byte), so the fast one above is checked against it."""
    s = bytearray(CD_SECTOR)
    s[0:12] = CD_SYNC
    m, sec, fr = (lba + 150) // 4500, (lba + 150) // 75 % 60, (lba + 150) % 75
    s[12:16] = bytes([m // 10 * 16 + m % 10, sec // 10 * 16 + sec % 10, fr // 10 * 16 + fr % 10, mode])
    s[16:16 + len(body)] = body
    src = bytearray(s[12:])
    if mode == 2:
        src[0:4] = b"\0\0\0\0"
    for count, minors, mult, inc, at in ((86, 24, 2, 86, ECC_P - 12), (52, 43, 86, 88, ECC_Q - 12)):
        size = count * minors
        for major in range(count):
            idx, a, b = (major >> 1) * mult + (major & 1), 0, 0
            for _ in range(minors):
                t = src[idx % size]
                idx += inc
                a = ECC_FWD[a ^ t]
                b ^= t
            a = ECC_BACK[ECC_FWD[a] ^ b]
            src[at + major], src[at + major + count] = a, a ^ b
    s[12:] = src
    s[12:16] = bytes([m // 10 * 16 + m % 10, sec // 10 * 16 + sec % 10, fr // 10 * 16 + fr % 10, mode])
    return bytes(s)


def _make_cd_chd(sectors, frames_per_hunk=4):
    """A version 5 CD CHD of `sectors` (raw, one track), in memory: hunks by
    cdzl, cdlz, stored and repeat in turn, every data sector's sync and parity
    taken out as chdman does."""
    hunkbytes = frames_per_hunk * CD_FRAME
    count = len(sectors)
    total = count + (-count) % frames_per_hunk
    sectors = list(sectors) + [bytes(CD_SECTOR)] * (total - len(sectors))
    hunks = total // frames_per_hunk
    body, entries, seen = bytearray(), [], {}
    lz = [{"id": lzma.FILTER_LZMA1, "lc": 3, "lp": 0, "pb": 2, "dict_size": 1 << 16}]
    first = V5_HEADER
    for h in range(hunks):
        group = sectors[h * frames_per_hunk:(h + 1) * frames_per_hunk]
        key = b"".join(group)
        if key in seen:
            entries.append((T_SELF, seen[key], 0))
            continue
        seen[key] = h
        if h % 3 == 2:                                 # stored: the frames as they are
            raw = b"".join(s + bytes(CD_SUB) for s in group)
            entries.append((T_NONE, 0, len(raw)))
            body += raw
            continue
        flags, stream = bytearray((frames_per_hunk + 7) // 8), bytearray()
        for i, s in enumerate(group):
            s = bytearray(s)
            if s[0:12] == CD_SYNC and bytes(s[ECC_P:ECC_P + 276]) == sector_ecc(s):
                flags[i >> 3] |= 1 << (i & 7)
                s[0:12] = bytes(12)
                s[ECC_P:ECC_P + 276] = bytes(276)
            stream += s
        codec = h % 3
        if codec == 0:
            c = zlib.compressobj(9, zlib.DEFLATED, -15)
            packed = c.compress(bytes(stream)) + c.flush()
        else:
            c = lzma.LZMACompressor(lzma.FORMAT_RAW, filters=lz)
            packed = c.compress(bytes(stream)) + c.flush()
        c = zlib.compressobj(9, zlib.DEFLATED, -15)
        sub = c.compress(bytes(frames_per_hunk * CD_SUB)) + c.flush()
        raw = bytes(flags) + len(packed).to_bytes(2, "big") + packed + sub
        entries.append((codec, 0, len(raw)))
        body += raw
    # the map: sixteen symbols of four bits each, so a symbol is its own code
    fields = [(4, 4)] * 16
    fields += [(t, 4) for t, _, _ in entries]
    for t, off, length in entries:
        fields += [(length, 16), (0, 16)] if t < T_NONE else [(0, 16)] if t == T_NONE else [(off, 8)]
    mapbits = _put_bits(fields)
    meta_at = first + len(body)
    text = ("TRACK:1 TYPE:MODE2_RAW SUBTYPE:NONE FRAMES:%d PREGAP:0 PGTYPE:MODE2_RAW PGSUB:NONE POSTGAP:0"
            % count).encode() + b"\0"
    meta = b"CHT2" + b"\x01" + len(text).to_bytes(3, "big") + bytes(8) + text
    map_at = meta_at + len(meta)
    maphead = (struct.pack(">I", len(mapbits)) + first.to_bytes(6, "big") + bytes(2) + bytes([16, 8, 8, 0]))
    head = (MAGIC + struct.pack(">II", V5_HEADER, 5) + b"cdzl" + b"cdlz" + bytes(8)
            + struct.pack(">QQQ", total * CD_FRAME, map_at, meta_at) + struct.pack(">II", hunkbytes, CD_FRAME) + bytes(60))
    return head + bytes(body) + meta + maphead + mapbits


def _make_plain_chd(data, pack, codec, hunkbytes=2048):
    """A version 5 CHD of `data` that is not a CD (a DVD's shape: units of 2048,
    a `DVD ` metadata entry): every hunk by `pack`, named `codec`."""
    data += bytes((-len(data)) % hunkbytes)
    body, fields = bytearray(), [(4, 4)] * 16
    packed = [pack(data[i:i + hunkbytes]) for i in range(0, len(data), hunkbytes)]
    fields += [(0, 4)] * len(packed)
    for p in packed:
        fields += [(len(p), 16), (0, 16)]
        body += p
    mapbits = _put_bits(fields)
    meta_at = V5_HEADER + len(body)
    meta = b"DVD " + b"\x01" + (1).to_bytes(3, "big") + bytes(8) + b"\0"
    maphead = struct.pack(">I", len(mapbits)) + V5_HEADER.to_bytes(6, "big") + bytes(2) + bytes([16, 8, 8, 0])
    head = (MAGIC + struct.pack(">II", V5_HEADER, 5) + codec + bytes(12)
            + struct.pack(">QQQ", len(data), meta_at + len(meta), meta_at) + struct.pack(">II", hunkbytes, 2048)
            + bytes(60))
    return head + bytes(body) + meta + maphead + mapbits


def _zstd_packer():
    try:
        from compression import zstd
        return zstd.compress
    except ImportError:
        pass
    try:
        import zstandard
        return zstandard.ZstdCompressor().compress
    except ImportError:
        return None


def selftest():
    import random
    import tempfile
    rnd = random.Random(5)
    errs = []
    # 1. the parity: the fast form against the definition, both modes
    for mode in (1, 2):
        s = _make_sector(1234, mode, bytes(rnd.randrange(256) for _ in range(2048 + 8)))
        if sector_ecc(s) != s[ECC_P:ECC_P + 276]:
            errs.append("parity: mode %d differs from the definition" % mode)
    # 2. the map's code table: a run-length coded table and its canonical code
    # lengths 1, 2, 3, 3 and twelve zeros: the escape for a length of 1, and a run of twelve
    bits = _Bits(_put_bits([(1, 4), (1, 4), (2, 4), (3, 4), (3, 4), (1, 4), (0, 4), (9, 4)]))
    table = _huffman_rle_tree(bits, 16, 8)
    got = [table[i] for i in (0x00, 0x20, 0x40, 0x80, 0xFF)]
    if got != [(2, 3), (3, 3), (1, 2), (0, 1), (0, 1)]:
        errs.append("map: the canonical code of a run-length coded table is wrong: %r" % (got,))
    # 3. a CD made here, read back: zlib, LZMA, stored and repeated hunks, parity put back
    body = lambda: bytes(rnd.randrange(256) if rnd.random() < 0.3 else 0 for _ in range(2048 + 8))
    form2 = bytearray(CD_SYNC + bytes([0, 2, 0x20, 2]) + bytes(rnd.randrange(256) for _ in range(CD_SECTOR - 16)))
    sectors = [_make_sector(i, 2, body()) for i in range(8)]               # hunks 0 and 1
    sectors += sectors[0:4]                                                # hunk 2 repeats hunk 0
    sectors += [bytes(form2)] + [_make_sector(20 + i, 1, body()) for i in range(7)]    # hunks 3 and 4
    sectors += [_make_sector(40, 2, body()), bytes(form2)]                 # hunk 5: stored, and the track ends inside it
    want = b"".join(sectors)
    with tempfile.TemporaryDirectory(prefix="bof3x-chd-") as tmp:
        p = os.path.join(tmp, "t.chd")
        with open(p, "wb") as f:
            f.write(_make_cd_chd(sectors))
        img = open_image(p)
        try:
            census = img.chd.codec_census()
            if set(census) != {"cdzl", "cdlz", "stored", "repeat"}:
                errs.append("made CHD: the hunk kinds are %r" % census)
            got = img.read()
            if got != want:
                errs.append("made CHD: the image read back differs (%d bytes of %d)" % (len(got), len(want)))
            for off, n in ((0, 1), (2351, 3), (CD_SECTOR * 5 + 7, CD_SECTOR * 6), (len(want) - 5, 50)):
                img.seek(off)
                if img.read(n) != want[off:off + n]:
                    errs.append("made CHD: a read of %d at %d differs" % (n, off))
        finally:
            img.close()
        # 3b. an image that is not a CD (a PSP disc's shape), by each plain codec this Python has
        plain = bytes(rnd.randrange(256) if rnd.random() < 0.2 else 7 for _ in range(2048 * 5 + 100))
        packers = {b"zlib": lambda b: zlib.compress(b, 9, -15),
                   b"lzma": lambda b: lzma.compress(b, lzma.FORMAT_RAW, filters=lz_plain)}
        lz_plain = [{"id": lzma.FILTER_LZMA1, "lc": 3, "lp": 0, "pb": 2, "dict_size": 1 << 16}]
        if _zstd_packer():
            packers[b"zstd"] = _zstd_packer()
        else:
            print("chd selftest: no Zstandard in this Python; the zstd case is not run")
        for codec, pack in packers.items():
            with open(p, "wb") as f:
                f.write(_make_plain_chd(plain, pack, codec))
            img = open_image(p)
            try:
                got = img.read()
                if got[:len(plain)] != plain or any(got[len(plain):]) or img.chd.tracks():
                    errs.append("made CHD (%s, not a CD): the image read back differs" % codec.decode())
                img.seek(2047)
                if img.read(3) != plain[2047:2050]:
                    errs.append("made CHD (%s, not a CD): a read across two hunks differs" % codec.decode())
            finally:
                img.close()
        # 4. the refusals
        bad = bytearray(_make_cd_chd(sectors))
        bad[16:20] = b"cdfl"
        with open(p, "wb") as f:
            f.write(bad)
        img = open_image(p)
        try:
            img.read()
            errs.append("refusal: a FLAC hunk was read")
        except ChdError as e:
            if "FLAC" not in str(e):
                errs.append("refusal: a FLAC hunk's sentence does not name FLAC: %s" % e)
        finally:
            img.close()
        for change, word in (((12, struct.pack(">I", 4)), "version 4"), ((104, b"\1" * 20), "parent")):
            bad = bytearray(_make_cd_chd(sectors))
            bad[change[0]:change[0] + len(change[1])] = change[1]
            with open(p, "wb") as f:
                f.write(bad)
            try:
                open_image(p).close()
                errs.append("refusal: a CHD with %s was opened" % word)
            except ChdError as e:
                if word not in str(e):
                    errs.append("refusal: the sentence for %s does not say so: %s" % (word, e))
    for e in errs:
        print("FAIL", e)
    print("chd selftest: %d errors" % len(errs))
    return 1 if errs else 0


# ---------------------------------------------------------------- commands

def cmd_info(a):
    chd = Chd(a.chd)
    print("%s: version 5, %d bytes in %d hunks of %d (units of %d), codecs %s"
          % (a.chd, chd.logicalbytes, chd.hunks, chd.hunkbytes, chd.unitbytes,
             " ".join(c.decode("latin1") for c in chd.codecs if any(c)) or "none"))
    tracks = chd.tracks()
    per = chd.hunkbytes // chd.unitbytes
    for t in tracks:
        first, last = t["start"] // per, (t["start"] + t["frames"] + per - 1) // per
        print("  track %d %-10s %7d frames from frame %7d  hunks by codec: %s"
              % (t["track"], t["type"], t["frames"], t["start"], chd.codec_census(first, last)))
    if not tracks:
        print("  not a CD (metadata: %s); hunks by codec: %s"
              % (" ".join(tag.decode("latin1") for tag, _ in chd.meta) or "none", chd.codec_census()))
    chd.close()


def cmd_sha(a):
    img = open_image(a.chd)
    h, n = hashlib.sha256(), 0
    while True:
        b = img.read(1 << 20)
        if not b:
            break
        h.update(b)
        n += len(b)
    img.close()
    print("%s  %d bytes  %s" % (h.hexdigest(), n, a.chd))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("info", "sha"):
        sub.add_parser(name).add_argument("chd")
    sub.add_parser("selftest")
    a = ap.parse_args()
    try:
        if a.cmd == "selftest":
            return selftest()
        (cmd_info if a.cmd == "info" else cmd_sha)(a)
    except ChdError as e:
        raise SystemExit("%s" % e)
    return 0


if __name__ == "__main__":
    sys.exit(main())
