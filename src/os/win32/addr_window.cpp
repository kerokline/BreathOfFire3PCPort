// bof3::os on Windows: the based image's address window (os/addr_window.h;
// docs/based-image-design.md 2.1; stage B, WB5c). x86-64 alone: the based
// build is 64-bit, and src/os/CMakeLists.txt leaves this file out of the
// 32-bit build, whose objects stay as they were (tools/codegen_same.py).
//
// The window probe's methods (docs/platform-probes.md 6.1), in its order:
//   (a) VirtualAlloc2 with MEM_ADDRESS_REQUIREMENTS, alignment 4 GB, at the
//       lowest-address hints 32 TB, 256 GB, 4 GB, none - the probe's window
//       landed at 32 TB in each of four runs; and
//   (b) where VirtualAlloc2 is missing (before Windows 10 1803) or refused
//       every hint: 8 GB reserved anywhere, released, and the aligned 4 GB
//       inside reserved at its address - twice, since another thread may take
//       the room between (Windows cannot trim a reservation as munmap does).
// Only system calls: the based start-up calls it from bof3x.dll's .CRT$XCB
// entry (hook/exe_window_win32.cpp), before any initialiser of ours.
//
// FenceRange has no Windows body: the design fences the low 4 GB on Linux
// alone (2.4: on Windows the low 4 GB holds the system's own ranges, and the
// state hash is the proof there), and no Windows start-up calls it - a caller
// would fail to link, loudly.
#include "os/addr_window.h"

#if !defined(__x86_64__)
#error "os/win32/addr_window.cpp: the based image's window is the 64-bit build's alone"
#endif

#include <windows.h>

namespace bof3::os {
namespace {

constexpr std::uint64_t k4G = 0x100000000ull;

using VirtualAlloc2Fn = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);

// VirtualAlloc2, looked up: the executable must still load where it is
// missing, and then (b) serves.
VirtualAlloc2Fn FindVirtualAlloc2() {
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    if (!kb) return nullptr;
    return reinterpret_cast<VirtualAlloc2Fn>(reinterpret_cast<void*>(GetProcAddress(kb, "VirtualAlloc2")));
}

}  // namespace

AddrWindow ReserveAddrWindow() noexcept {
    AddrWindow w;
    if (const VirtualAlloc2Fn va2 = FindVirtualAlloc2()) {
        const std::uint64_t hints[] = {0x200000000000ull, 0x4000000000ull, k4G, 0};
        for (const std::uint64_t hint : hints) {
            MEM_ADDRESS_REQUIREMENTS req{};
            req.LowestStartingAddress = reinterpret_cast<PVOID>(hint);
            req.HighestEndingAddress = nullptr;
            req.Alignment = k4G;
            MEM_EXTENDED_PARAMETER param{};
            param.Type = MemExtendedParameterAddressRequirements;
            param.Pointer = &req;
            void* const p = va2(GetCurrentProcess(), nullptr, k4G, MEM_RESERVE, PAGE_NOACCESS, &param, 1);
            const auto at = reinterpret_cast<std::uintptr_t>(p);
            if (p && at % k4G == 0 && at >= k4G) {
                w.base = at;
                w.hint = hint;
                w.error = 0;
                return w;
            }
            if (p) {   // never seen: off a boundary, or below 4 GB with no hint
                VirtualFree(p, 0, MEM_RELEASE);
                w.error = ERROR_INVALID_ADDRESS;
            } else {
                w.error = static_cast<int>(GetLastError());
            }
        }
    }
    for (unsigned t = 0; t < 2; ++t) {
        void* const p = VirtualAlloc(nullptr, 2 * k4G, MEM_RESERVE, PAGE_NOACCESS);
        if (!p) {
            w.error = static_cast<int>(GetLastError());
            return w;
        }
        // The first 4 GB boundary inside the 8 GB, as a place in the block.
        void* const at = static_cast<char*>(p) + (k4G - reinterpret_cast<std::uintptr_t>(p) % k4G) % k4G;
        VirtualFree(p, 0, MEM_RELEASE);
        void* const got = VirtualAlloc(at, k4G, MEM_RESERVE, PAGE_NOACCESS);
        if (got == at) {
            w.base = reinterpret_cast<std::uintptr_t>(got);
            w.hint = 0;
            w.error = 0;
            return w;
        }
        w.error = got ? ERROR_INVALID_ADDRESS : static_cast<int>(GetLastError());
        if (got) VirtualFree(got, 0, MEM_RELEASE);
    }
    return w;
}

}  // namespace bof3::os
