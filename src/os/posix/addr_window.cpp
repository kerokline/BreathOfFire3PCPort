#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os on POSIX: the based image's window and the low fence
// (os/addr_window.h). mmap and munmap alone: the start-up calls these from
// the .preinit_array entry, before any initialiser.
#include "os/addr_window.h"

#include <cerrno>

#include <sys/mman.h>
#include <unistd.h>

#if !defined(MAP_FIXED_NOREPLACE)
#define MAP_FIXED_NOREPLACE 0x100000   // Linux 4.17's value; an older kernel reads the flag as a hint (FenceRange)
#endif

namespace bof3::os {

namespace {

constexpr std::uint64_t k4G = 0x100000000ull;

#if defined(MAP_NORESERVE)
constexpr int kNoReserve = MAP_NORESERVE;
#else
constexpr int kNoReserve = 0;
#endif

// The range as 64-bit numbers: native addresses below 4 GB, never words.
void Fence(std::uint64_t lo, std::uint64_t hi, std::uint64_t page, Fenced* out) noexcept {
    if (hi <= lo || out->error != 0) return;
    void* const p = mmap(reinterpret_cast<void*>(lo), hi - lo, PROT_NONE,
                         MAP_PRIVATE | MAP_ANONYMOUS | kNoReserve | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == reinterpret_cast<void*>(lo)) {
        out->bytes += hi - lo;
        return;
    }
    if (p != MAP_FAILED) {   // a kernel before 4.17 took the flag as a hint and mapped elsewhere
        munmap(p, hi - lo);
        out->error = EOPNOTSUPP;
        return;
    }
    if (errno != EEXIST) {
        out->error = errno;
        return;
    }
    if (hi - lo <= page) {   // a page something holds
        out->held += hi - lo;
        return;
    }
    const std::uint64_t mid = lo + (((hi - lo) / 2) & ~(page - 1));
    Fence(lo, mid, page, out);
    Fence(mid, hi, page, out);
}

}  // namespace

AddrWindow ReserveAddrWindow() noexcept {
    AddrWindow w;
    const std::uint64_t hints[] = {0x200000000000ull, 0x4000000000ull, k4G, 0};
    for (const std::uint64_t hint : hints) {
        void* const p = mmap(reinterpret_cast<void*>(hint), 2 * k4G, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | kNoReserve, -1, 0);
        if (p == MAP_FAILED) {
            w.error = errno;
            continue;
        }
        // The 4 GB boundary inside, and the two ends given back around it.
        const std::uint64_t lo = reinterpret_cast<std::uintptr_t>(p);
        const std::uint64_t skip = ((lo + k4G - 1) & ~(k4G - 1)) - lo;
        char* const base = static_cast<char*>(p) + skip;
        if (skip) munmap(p, skip);
        if (k4G - skip) munmap(base + k4G, k4G - skip);
        w.base = reinterpret_cast<std::uintptr_t>(base);
        w.hint = hint;
        w.error = 0;
        return w;
    }
    return w;
}

void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept {
    Fence(lo, hi, static_cast<std::uint64_t>(getpagesize()), out);
}

}  // namespace bof3::os
