// The based image's address window and the low fence (docs/based-image-
// design.md 2.1, 2.4): 4 GB of address space reserved with no access on a
// 4 GB boundary, where every word of the game is a place as window + word,
// and a range reserved with no access around whatever already lies in it.
//
// Both are called from the start-up's earliest code - on POSIX the ELF's
// .preinit_array entry, before any initialiser of a library or of ours - so
// they make system calls only: no allocation, no C++ library object, nothing
// that logs. The caller keeps the answer and reports it once the log is open.
//
// Part of the operating-system seam (docs/linux-round.md, LB1). The backend is
// posix/addr_window.cpp; Windows' (VirtualAlloc2 with a 4 GB alignment, the
// window probe's form: docs/platform-probes.md 6.1) is the Windows start-up's
// to write. This library is compiled without BOF3X_BASED (the launcher links
// it), so nothing here depends on the build being based.
#pragma once

#include <cstdint>

namespace bof3::os {

// The window: its base (0 when every hint was refused), the hint it was
// reserved at, and the errno of the last refusal.
struct AddrWindow {
    std::uintptr_t base = 0;
    std::uint64_t hint = 0;
    int error = 0;
};

// 8 GB with no access at a hint, trimmed to the 4 GB inside it that starts on
// a 4 GB boundary; the hints high first - 32 TB, 256 GB, 4 GB, none - as the
// window probe (tools/platform_probe/window_probe.cpp), which landed at the
// first on every system it ran on. A base is never 0 or below 4 GB: it is a
// 4 GB boundary above a mapping's start.
AddrWindow ReserveAddrWindow() noexcept;

// What FenceRange did: the bytes it reserved with no access, the bytes
// something held before it (left as they were), and the errno of a refusal
// other than "held", which stops the fence where it is.
struct Fenced {
    std::uint64_t bytes = 0;
    std::uint64_t held = 0;
    int error = 0;
};

// [lo, hi) reserved with no access around whatever lies there already: the
// whole run when it is free, else its two halves, down to a page. `lo` and
// `hi` native addresses on page boundaries (64-bit numbers: never words of
// the game). Adds to `*out`.
void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept;

}  // namespace bof3::os
