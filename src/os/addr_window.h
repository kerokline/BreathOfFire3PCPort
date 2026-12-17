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
#if defined(__ANDROID__)
#include <string>
#endif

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
#if defined(__ANDROID__)
    // Android (docs/android-round.md seam 7): an app's process holds hundreds
    // of MB below 4 GB before our code runs (the Java runtime's heaps, its JIT
    // caches, the boot image: docs/platform-probes.md 4, 4.1), so the fence is
    // never whole there. The runs it found held, adjacent pages merged, in
    // address order: the first kRuns of them; `runs` counts every one.
    // FenceReport names what holds them.
    struct Run {
        std::uint64_t lo, hi;
    };
    static constexpr unsigned kRuns = 256;
    Run held_at[kRuns] = {};
    unsigned runs = 0;
    std::uint64_t run_end = 0;   // the last run's end, kept past kRuns too
#endif
#if defined(__APPLE__)
    // macOS (docs/macos-round.md 1.3, seam 6): the program's __PAGEZERO as its
    // Mach header gives it, [pagezero_lo, pagezero_hi), both 0 when it has
    // none; and on EADDRINUSE the start of the region found inside the range.
    std::uint64_t pagezero_lo = 0, pagezero_hi = 0;
    std::uint64_t in_use = 0;
#endif
};

// [lo, hi) reserved with no access around whatever lies there already: the
// whole run when it is free, else its two halves, down to a page. `lo` and
// `hi` native addresses on page boundaries (64-bit numbers: never words of
// the game). Adds to `*out`.
// macOS reserves nothing: the program's __PAGEZERO holds the low 4 GB there,
// and the call is the test that it holds [lo, hi) and that nothing else is
// mapped inside (`held` the whole range), or an `error` - ERANGE or
// EADDRINUSE - that the start-up turns into a stop by name.
void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept;

#if defined(__ANDROID__)
// The fence's coverage for the log, once the log is open (not a start-up
// call: it allocates and reads /proc/self/maps): how much of [lo, hi)
// FenceRange reserved, how much was held and in how many runs, and what holds
// those runs now, by the mapping's name, largest first. `lo` and `hi` are the
// range FenceRange was given. Several lines, no trailing new line.
std::string FenceReport(std::uint64_t lo, std::uint64_t hi, const Fenced& f);
#endif

}  // namespace bof3::os
