#!/usr/bin/env python
"""Read a PE's headers, sections, imports, exports and resources.

The project's PE parser without capstone: tools/pe_funcs.py takes its
parse_pe from here, and tools/make_exe.py verifies the executable it writes
with it (docs/state3-design.md section 1.3). Reads layout only; prints
nothing of a file's content.

Both widths: a PE32 (optional header magic 0x10B: BOF3.exe, the 32-bit
bof3x.dll and bof3x.exe) and a PE32+ (magic 0x20B: the 64-bit build's,
docs/x64-build-round.md 3 "XA4"). The two differ in the optional header's
layout alone - the PE32+ has no BaseOfData, an 8-byte ImageBase and 8-byte
stack and heap sizes, and its import thunks are 8 bytes with the ordinal
flag in bit 63 - which Pe reads by the magic; `Pe.width` says which (32 or
64). The section table, exports and resources are the same in both.

    python tools/pe_read.py build/bof3x.exe     # headers, sections, imports

The dump also names the non-empty data directories and each debug
directory entry's type, with a type 20 entry's flags (CETCOMPAT is bit 0;
docs/based-image-design.md 13.5): the based build's executable has no debug
directory and its bof3x.dll none that sets the bit.
"""
import struct
import sys

PE32, PE32PLUS = 0x10B, 0x20B
# The optional header's data directories, by index (the dump's names).
DIRECTORY_NAMES = ('export', 'import', 'resource', 'exception', 'certificate', 'base relocation', 'debug',
                   'architecture', 'global ptr', 'TLS', 'load config', 'bound import', 'IAT',
                   'delay import', 'CLR', 'reserved')


def parse_pe(data):
    """(image base, entry VA, sections) - the shape pe_funcs.py has always used."""
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    assert data[pe:pe + 4] == b'PE\0\0', 'not a PE'
    nsec, = struct.unpack_from('<H', data, pe + 6)
    optsz, = struct.unpack_from('<H', data, pe + 20)
    opt = pe + 24
    magic, = struct.unpack_from('<H', data, opt)
    entry, = struct.unpack_from('<I', data, opt + 16)
    if magic == PE32PLUS:
        base, = struct.unpack_from('<Q', data, opt + 24)
    else:
        base, = struct.unpack_from('<I', data, opt + 28)
    secs = []
    off = opt + optsz
    for i in range(nsec):
        s = off + i * 40
        name = data[s:s + 8].rstrip(b'\0').decode('latin1')
        vsz, va, rsz, raw = struct.unpack_from('<IIII', data, s + 8)
        secs.append(dict(name=name, va=base + va, vsz=vsz, raw=raw, rsz=rsz))
    return base, base + entry, secs


class Pe:
    """Every header field make_exe.py's verification reads, by name."""

    def __init__(self, data):
        self.data = data
        pe = struct.unpack_from('<I', data, 0x3C)[0]
        if data[:2] != b'MZ' or data[pe:pe + 4] != b'PE\0\0':
            raise ValueError('not a PE')
        (self.machine, nsec, self.timestamp, _, _, optsz,
         self.characteristics) = struct.unpack_from('<HHIIIHH', data, pe + 4)
        opt = pe + 24
        self.magic, = struct.unpack_from('<H', data, opt)
        if self.magic == PE32:
            self.width = 32
        elif self.magic == PE32PLUS:
            self.width = 64
        else:
            raise ValueError(f'optional header magic {self.magic:#x}: neither PE32 nor PE32+')
        self.entry_rva, = struct.unpack_from('<I', data, opt + 16)
        # Up to +24 the two layouts agree. PE32: BaseOfData at +24, ImageBase
        # at +28, the stack and heap sizes at +72 four bytes each, the
        # directory count at +92. PE32+: no BaseOfData, ImageBase the eight
        # bytes at +24, the sizes eight bytes each, the count at +108.
        if self.width == 32:
            self.image_base, = struct.unpack_from('<I', data, opt + 28)
            size_fmt, ndirs_at = '<IIII', 92
        else:
            self.image_base, = struct.unpack_from('<Q', data, opt + 24)
            size_fmt, ndirs_at = '<QQQQ', 108
        self.section_alignment, self.file_alignment = struct.unpack_from('<II', data, opt + 32)
        (self.os_major, self.os_minor, _, _, self.subsys_major,
         self.subsys_minor) = struct.unpack_from('<HHHHHH', data, opt + 40)
        self.size_of_image, self.size_of_headers, self.checksum = struct.unpack_from('<III', data, opt + 56)
        self.subsystem, self.dll_characteristics = struct.unpack_from('<HH', data, opt + 68)
        (self.stack_reserve, self.stack_commit, self.heap_reserve,
         self.heap_commit) = struct.unpack_from(size_fmt, data, opt + 72)
        ndirs, = struct.unpack_from('<I', data, opt + ndirs_at)
        self.dirs = [struct.unpack_from('<II', data, opt + ndirs_at + 4 + 8 * i) for i in range(ndirs)]
        self.sections = []
        for i in range(nsec):
            s = opt + optsz + i * 40
            name = data[s:s + 8].rstrip(b'\0').decode('latin1')
            vsz, va, rsz, raw = struct.unpack_from('<IIII', data, s + 8)
            ch, = struct.unpack_from('<I', data, s + 36)
            self.sections.append(dict(name=name, va=va, vsz=vsz, raw=raw, rsz=rsz, ch=ch))

    def offset(self, rva):
        for s in self.sections:
            if s['va'] <= rva < s['va'] + s['rsz']:
                return s['raw'] + rva - s['va']
        raise ValueError(f'rva {rva:#x} has no file bytes')

    def cstr(self, rva):
        o = self.offset(rva)
        return self.data[o:self.data.index(b'\0', o)].decode('latin1')

    def imports(self):
        """[(dll, [name or '#ordinal', ...]), ...] from the import directory."""
        rva, size = self.dirs[1]
        out = []
        if not rva:
            return out
        p = self.offset(rva)
        while True:
            ilt, _, _, name, iat = struct.unpack_from('<IIIII', self.data, p)
            p += 20
            if not name:
                return out
            q = self.offset(ilt or iat)
            fns = []
            # A thunk is the width's word, the ordinal flag its top bit; a
            # name thunk's low 31 bits are the hint/name RVA.
            fmt, step, flag = ('<I', 4, 0x80000000) if self.width == 32 else ('<Q', 8, 1 << 63)
            while True:
                e, = struct.unpack_from(fmt, self.data, q)
                q += step
                if not e:
                    break
                fns.append(f'#{e & 0xFFFF}' if e & flag else self.cstr((e & 0x7FFFFFFF) + 2))
            out.append((self.cstr(name), fns))

    def exports(self):
        """The export directory's names."""
        rva, size = self.dirs[0]
        if not rva:
            return []
        o = self.offset(rva)
        n_names, = struct.unpack_from('<I', self.data, o + 24)
        names_rva, = struct.unpack_from('<I', self.data, o + 32)
        q = self.offset(names_rva)
        return [self.cstr(struct.unpack_from('<I', self.data, q + 4 * i)[0]) for i in range(n_names)]

    def debug_entries(self):
        """Data directory 6: [{type, size, rva, ptr, data, flags}, ...], one
        per IMAGE_DEBUG_DIRECTORY (28 bytes), [] when the directory is empty.
        `data` is the entry's bytes at its file pointer; `flags` the first
        word of a type 20 entry's (IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS:
        bit 0 CETCOMPAT, docs/based-image-design.md 13.5), else None."""
        rva, size = self.dirs[6] if len(self.dirs) > 6 else (0, 0)
        out = []
        if not rva:
            return out
        o = self.offset(rva)
        for i in range(size // 28):
            (_, _, _, _, kind, dsize, drva,
             ptr) = struct.unpack_from('<IIHHIIII', self.data, o + 28 * i)
            data = self.data[ptr:ptr + dsize] if ptr else b''
            flags = struct.unpack_from('<I', data)[0] if kind == 20 and len(data) >= 4 else None
            out.append(dict(type=kind, size=dsize, rva=drva, ptr=ptr, data=data, flags=flags))
        return out

    def resources(self):
        """{(type, name, lang): bytes} - ids as ints, names as str."""
        rva, size = self.dirs[2]
        out = {}
        if not rva:
            return out
        base = self.offset(rva)

        def entries(o):
            named, ids = struct.unpack_from('<HH', self.data, o + 12)
            for i in range(named + ids):
                name, target = struct.unpack_from('<II', self.data, o + 16 + 8 * i)
                if name & 0x80000000:
                    so = base + (name & 0x7FFFFFFF)
                    n, = struct.unpack_from('<H', self.data, so)
                    name = self.data[so + 2:so + 2 + 2 * n].decode('utf-16-le')
                yield name, target

        for t, t_off in entries(base):
            for n, n_off in entries(base + (t_off & 0x7FFFFFFF)):
                for lang, d_off in entries(base + (n_off & 0x7FFFFFFF)):
                    drva, dsize, _, _ = struct.unpack_from('<IIII', self.data, base + d_off)
                    o = self.offset(drva)
                    out[(t, n, lang)] = self.data[o:o + dsize]
        return out


def main():
    pe = Pe(open(sys.argv[1], 'rb').read())
    print(f'PE32{"+" if pe.width == 64 else ""} machine {pe.machine:#x} base {pe.image_base:#x} entry {pe.image_base + pe.entry_rva:#x} timestamp {pe.timestamp:#x} '
          f'characteristics {pe.characteristics:#x} dll characteristics {pe.dll_characteristics:#x} '
          f'subsystem {pe.subsystem} {pe.subsys_major}.{pe.subsys_minor} '
          f'stack {pe.stack_reserve:#x}/{pe.stack_commit:#x} size {pe.size_of_image:#x}')
    for s in pe.sections:
        print(f"  {s['name']:8} {pe.image_base + s['va']:#010x} +{s['vsz']:#08x}  raw {s['rsz']:#07x}  {s['ch']:#010x}")
    for i, (rva, size) in enumerate(pe.dirs):
        if rva or size:
            print(f'  directory {i:2} ({DIRECTORY_NAMES[i] if i < len(DIRECTORY_NAMES) else "?"}) {rva:#x} +{size:#x}')
    for e in pe.debug_entries():
        flags = f" flags {e['flags']:#x}{' (CETCOMPAT)' if e['flags'] & 1 else ''}" if e['flags'] is not None else ''
        print(f"  debug type {e['type']} size {e['size']:#x}{flags}")
    for dll, fns in pe.imports():
        print(f'  import {dll}: {", ".join(fns)}')
    for name in pe.exports():
        print(f'  export {name}')
    for key, blob in pe.resources().items():
        print(f'  resource {key}: {len(blob)} bytes')


if __name__ == '__main__':
    main()
