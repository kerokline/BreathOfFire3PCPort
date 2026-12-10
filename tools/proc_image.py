"""Where the game's image lies in a running process, for the live readers.

The tools speak VAs, symbols.toml's frame (docs/relocatable-image-design.md
9). The game's image lies at 0x400000 - BOF3.exe always, and the player's
bof3x.exe - but a developer's bof3x.exe may be written at another base
(tools/make_exe.py --image-base, the launcher's BOF3X_IMAGEBASE). A reader
that takes a VA adds the move, the process's main module base less 0x400000,
to an address in the linked span 0x400000..0x98F000; any other address (a
heap block, a stack, our DLL) is read as it is. At a moved base nothing of
the process lies in the linked span (the launcher reserves it, src/hook/
exe_host.cpp Fence), so the two cannot be confused. tools/task_stacks.py,
tools/attract_watch.py and tools/mem_dump.py read through this.

The x86-64 bof3x.exe (the release build) is a small host executable high in
the address space; the game lies in a 4 GB window on a 4 GB boundary
(docs/based-image-design.md, the log's "window:" line, 0x200000000000 when
the first hint is taken), each 32-bit word of the game at window + word. There
the move is the window's base and every address below 4 GB is a word of the
window, so a stack or heap word read from the game is placed too.
"""
import sys
if sys.platform != 'win32':
    _WHY = 'proc_image.py is a Windows tool: it reads a running game through psapi, so it does not run here.'
    if __name__ == '__main__':
        sys.exit(_WHY)
    raise ImportError(_WHY)   # crash_report.py catches it and keeps its own place() and va()
import ctypes
from ctypes import wintypes as w

LINKED_BASE, LINKED_END = 0x400000, 0x98F000

_psapi = ctypes.WinDLL('psapi', use_last_error=True)
_psapi.EnumProcessModulesEx.argtypes = [w.HANDLE, ctypes.POINTER(w.HMODULE), w.DWORD, ctypes.POINTER(w.DWORD), w.DWORD]
_psapi.EnumProcessModulesEx.restype = w.BOOL


def main_module_base(handle):
    """The process's main module base (its first module), or None. The handle
    needs PROCESS_QUERY_INFORMATION | PROCESS_VM_READ (0x0410)."""
    mods = (w.HMODULE * 1)()
    need = w.DWORD()
    if not _psapi.EnumProcessModulesEx(handle, mods, ctypes.sizeof(mods), ctypes.byref(need), 0x03):   # LIST_MODULES_ALL
        return None
    return mods[0] or None


WINDOW = 1 << 32
GAME_VA = 0x5C4000          # .game, committed read-write in the window (exe_layout.h)

_k32 = ctypes.WinDLL('kernel32', use_last_error=True)


class _MBI(ctypes.Structure):
    _fields_ = [('BaseAddress', ctypes.c_uint64), ('AllocationBase', ctypes.c_uint64),
                ('AllocationProtect', w.DWORD), ('_a1', w.DWORD), ('RegionSize', ctypes.c_uint64),
                ('State', w.DWORD), ('Protect', w.DWORD), ('Type', w.DWORD), ('_a2', w.DWORD)]


_k32.VirtualQueryEx.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.POINTER(_MBI), ctypes.c_size_t]
_k32.VirtualQueryEx.restype = ctypes.c_size_t
MEM_COMMIT = 0x1000


def _query(handle, addr):
    m = _MBI()
    if _k32.VirtualQueryEx(handle, ctypes.c_void_p(addr), ctypes.byref(m), ctypes.sizeof(m)) != ctypes.sizeof(m):
        return None
    return m


def is_pe32_plus(handle, base):
    """True when the module at base is a PE32+ (x86-64) image."""
    import struct
    def rd(a, n):
        buf = ctypes.create_string_buffer(n)
        got = ctypes.c_size_t()
        ok = _k32.ReadProcessMemory(handle, ctypes.c_void_p(a), buf, n, ctypes.byref(got))
        return buf.raw[:got.value] if ok else b''
    head = rd(base, 0x40)
    if len(head) < 0x40:
        return False
    magic = rd(base + struct.unpack_from('<I', head, 0x3C)[0] + 24, 2)
    return len(magic) == 2 and struct.unpack('<H', magic)[0] == 0x20B


def window_of(handle):
    """The 4 GB window's base in an x86-64 game, or None: a 4 GB boundary above
    4 GB whose .game page is committed. Walks the process's regions once."""
    seen, addr = set(), WINDOW
    while addr < (1 << 47):
        m = _query(handle, addr)
        if m is None or m.RegionSize == 0:
            break
        if m.State == MEM_COMMIT:
            cand = m.BaseAddress & ~(WINDOW - 1)
            if cand >= WINDOW and cand not in seen:
                seen.add(cand)
                g = _query(handle, cand + GAME_VA)
                if g is not None and g.State == MEM_COMMIT:
                    return cand
        addr = m.BaseAddress + m.RegionSize
    return None


def move_of(handle):
    """The image's move: its base less 0x400000 (the 32-bit game), or the
    window's base (the x86-64 game); 0 when neither is known."""
    base = main_module_base(handle)
    if base and base >= WINDOW and is_pe32_plus(handle, base):
        return window_of(handle) or 0
    return (base - LINKED_BASE) if base else 0


def place(addr, move):
    """A VA in the linked span as its place in the process; any other address as it is.
    In an x86-64 game every word below 4 GB is a word of the window."""
    if move >= WINDOW:
        return addr + move if addr < WINDOW else addr
    return addr + move if LINKED_BASE <= addr < LINKED_END else addr


def va(addr, move):
    """A place in the moved image as its VA; any other address as it is."""
    if move >= WINDOW:
        return addr - move if move <= addr < move + WINDOW else addr
    return addr - move if move and LINKED_BASE + move <= addr < LINKED_END + move else addr
