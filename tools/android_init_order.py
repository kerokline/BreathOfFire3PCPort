#!/usr/bin/env python
"""The order of a linked ELF's initialisers (docs/android-round.md 1.3, seam 3; unit N1-so).

On Linux the game's window is mapped by a DT_PREINIT_ARRAY entry, which the loader runs before every initialiser.
Android's loader ignores DT_PREINIT_ARRAY in a library (measured by N0, section 9.3), so there the window is mapped
by the library's first constructor (src/hook/exe_host_posix.cpp PreInitFirst, priority 101 by
src/hook/android_start.h). The linker puts a constructor of a priority ahead of every plain one, whatever the link
order; this reads the linked file and says so, or fails.

    python tools/android_init_order.py LIB [--first NAME] [--list]

    LIB      a linked ELF (64-bit, little-endian: x86-64 or AArch64), not stripped: libmain.so as the NDK's link
             leaves it before Gradle strips the APK's copy (build-android/cxx/.../obj/<abi>/libmain.so), or any
             executable
    --first  a part of the symbol of the function that must be the first initialiser of ours (default
             PreInitFirst). Every .init_array entry before it must be the runtime's (the C++ library's, or
             compiler-rt's on AArch64: init_have_lse_atomics, __init_cpu_features), whose symbols this reads as not
             ours (RUNTIME below); one of ours before it, or no entry with that name, fails.
    --list   print every entry of DT_PREINIT_ARRAY and DT_INIT_ARRAY, in the order the loader calls them, with its
             symbol

The entries are function addresses the loader relocates: this reads them from the section's bytes, else from the
dynamic relocations (RELA's RELATIVE, or RELR); Android's packed form (APS2) is refused by name. Reads the file
only; no tool of the NDK is needed.
"""
import argparse, bisect, struct, sys

SHT_SYMTAB, SHT_RELA, SHT_RELR, SHT_ANDROID_REL, SHT_ANDROID_RELA = 2, 4, 19, 0x60000001, 0x60000002
R_RELATIVE = {62: 8, 183: 1027}     # e_machine -> R_X86_64_RELATIVE, R_AARCH64_RELATIVE
R_ABS64 = {62: 1, 183: 257}         # e_machine -> R_X86_64_64, R_AARCH64_ABS64: an exported function's address
# The C++ library's and the compiler's own initialisers (c++_static, compiler-rt): not ours. A symbol that matches
# none of these and is not ours by its name is printed as unknown and counts as ours (the safe side).
RUNTIME = ('_GLOBAL__I_000100', 'std::', '_ZNSt', '_ZSt', 'frame_dummy', '__do_global_ctors', 'register_tm_clones',
           '__libc_csu', 'init_have_lse_atomics', '__init_cpu_features')   # the last two: compiler-rt's (AArch64)


def fail(msg):
    sys.exit('android_init_order: ' + msg)


class Elf:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        d = self.data
        if d[:4] != b'\x7fELF' or d[4] != 2 or d[5] != 1:
            fail(f'{path} is not a 64-bit little-endian ELF')
        (self.type, self.machine, _, _, _, self.shoff, _, _, _, _, self.shentsize, self.shnum,
         self.shstrndx) = struct.unpack_from('<HHIQQQIHHHHHH', d, 16)
        if self.machine not in R_RELATIVE:
            fail(f'{path}: e_machine {self.machine} is not x86-64 (62) or AArch64 (183)')
        self.sections = []
        for i in range(self.shnum):
            name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack_from(
                '<IIQQQQIIQQ', d, self.shoff + i * self.shentsize)
            self.sections.append(dict(name=name, type=typ, addr=addr, off=off, size=size, link=link, entsize=entsize))
        strtab = self.sections[self.shstrndx]
        for s in self.sections:
            s['name'] = self.cstr(strtab['off'] + s['name'])

    def cstr(self, off):
        end = self.data.index(b'\0', off)
        return self.data[off:end].decode('utf-8', 'replace')

    def section(self, name):
        return next((s for s in self.sections if s['name'] == name), None)

    def dynsym_value(self, sec, index):
        """The value of symbol INDEX of the symbol table a relocation section links to."""
        sym = self.sections[sec['link']]
        _, _, _, shndx, value, _ = struct.unpack_from('<IBBHQQ', self.data, sym['off'] + 24 * index)
        return value if shndx else None

    def relative(self):
        """address -> target of every RELATIVE relocation (RELA and RELR), and of every absolute one to a symbol the
        library defines (an exported function's address: the linker writes those as a symbol's, not RELATIVE)."""
        out = {}
        rel_type = R_RELATIVE[self.machine]
        abs_type = R_ABS64[self.machine]
        for s in self.sections:
            if s['type'] in (SHT_ANDROID_REL, SHT_ANDROID_RELA):
                fail(f"section {s['name']} holds Android's packed relocations (APS2), which this does not read: link "
                     'with -Wl,--pack-dyn-relocs=none or =relr')
            if s['type'] == SHT_RELA:
                for k in range(s['size'] // 24):
                    off, info, addend = struct.unpack_from('<QQq', self.data, s['off'] + 24 * k)
                    if info & 0xFFFFFFFF == rel_type:
                        out[off] = addend
                    elif info & 0xFFFFFFFF == abs_type:
                        value = self.dynsym_value(s, info >> 32)
                        if value is not None:
                            out[off] = value + addend
            elif s['type'] == SHT_RELR:
                where = 0
                for k in range(s['size'] // 8):
                    (w,) = struct.unpack_from('<Q', self.data, s['off'] + 8 * k)
                    if w & 1 == 0:
                        out[w] = None
                        where = w + 8
                    else:
                        b = w >> 1
                        for j in range(63):
                            if b >> j & 1:
                                out[where + 8 * j] = None
                        where += 8 * 63
        return out

    def word_at(self, addr):
        for s in self.sections:
            if s['type'] != 8 and s['addr'] <= addr < s['addr'] + s['size']:   # not NOBITS
                (v,) = struct.unpack_from('<Q', self.data, s['off'] + addr - s['addr'])
                return v
        return 0

    def symbols(self):
        sym = next((s for s in self.sections if s['type'] == SHT_SYMTAB), None)
        if not sym:
            fail('no .symtab: the file is stripped. Read the unstripped library (the link\'s own output)')
        strs = self.sections[sym['link']]
        out = []
        for k in range(sym['size'] // 24):
            name, info, other, shndx, value, size = struct.unpack_from('<IBBHQQ', self.data, sym['off'] + 24 * k)
            if info & 0xF == 2 and value:   # STT_FUNC
                out.append((value, self.cstr(strs['off'] + name)))
        out.sort()
        return out


def entries(elf, name, rel, syms):
    s = elf.section(name)
    if not s:
        return []
    addrs = [a for a, _ in syms]
    out = []
    for k in range(s['size'] // 8):
        at = s['addr'] + 8 * k
        target = elf.word_at(at)
        if at in rel:
            target = rel[at] if rel[at] is not None else target
        i = bisect.bisect_right(addrs, target) - 1
        sym = syms[i][1] if i >= 0 and syms[i][0] == target else (syms[i][1] + '+?' if i >= 0 else '?')
        out.append((k, target, sym))
    return out


def ours(sym):
    return not any(sym.startswith(r) or r in sym for r in RUNTIME)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('lib')
    ap.add_argument('--first', default='PreInitFirst')
    ap.add_argument('--list', action='store_true')
    a = ap.parse_args()
    elf = Elf(a.lib)
    rel, syms = elf.relative(), elf.symbols()
    pre = entries(elf, '.preinit_array', rel, syms)
    init = entries(elf, '.init_array', rel, syms)
    if a.list:
        for name, es in (('.preinit_array', pre), ('.init_array', init)):
            print(f'{name}: {len(es)} entries')
            for k, target, sym in es:
                print(f'  {k:5d}  0x{target:012X}  {sym}{"" if ours(sym) else "   (the runtime: the C++ library or compiler-rt)"}')
    first = next((e for e in init if a.first in e[2]), None)
    if not first:
        fail(f'{a.lib}: no .init_array entry is {a.first} ({len(init)} entries): the window is not mapped by a '
             'constructor of the library')
    before = [e for e in init[:first[0]] if ours(e[2])]
    if before:
        fail(f'{a.lib}: {len(before)} initialiser(s) of ours run before {first[2]} (entry {first[0]}): '
             + ', '.join(e[2] for e in before[:8]))
    print(f'android_init_order: {a.lib}: {first[2]} is .init_array entry {first[0]} of {len(init)}; the '
          f'{first[0]} before it are the runtime\'s ({", ".join(e[2] for e in init[:first[0]]) or "none"}); '
          f'{len(pre)} .preinit_array entries')
    return 0


if __name__ == '__main__':
    sys.exit(main())
