#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os on POSIX: the based image's window and the low fence
// (os/addr_window.h). mmap and munmap alone: the start-up calls these from
// the .preinit_array entry, before any initialiser. Android's FenceRange also
// reads /proc/self/maps with open and read; its FenceReport is a log call.
#include "os/addr_window.h"

#include <cerrno>
#if defined(__ANDROID__)
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h>
#endif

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

#if defined(__ANDROID__)
// [lo, hi) held by something else: counted, and kept as a run. The runs come
// in address order, so one that starts where the last ended lengthens it.
void Held(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept {
    out->held += hi - lo;
    if (out->runs > 0 && out->run_end == lo) {
        if (out->runs <= Fenced::kRuns) out->held_at[out->runs - 1].hi = hi;
    } else {
        if (out->runs < Fenced::kRuns) out->held_at[out->runs] = Fenced::Run{lo, hi};
        ++out->runs;
    }
    out->run_end = hi;
}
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
#if defined(__ANDROID__)
    // Android runs on kernels before 4.17 (the Switch's is 4.9.141), which
    // read MAP_FIXED_NOREPLACE as no flag at all: the address is a hint, and a
    // hint not taken - the run is not wholly free - maps elsewhere. That is
    // the flag's EEXIST without the flag, so it is read as one (a newer
    // kernel answers EEXIST itself). On Linux such a kernel stops the fence
    // (EOPNOTSUPP, below): there the fence is meant to be whole.
    if (p != MAP_FAILED) {
        munmap(p, hi - lo);
        errno = EEXIST;
    }
#else
    if (p != MAP_FAILED) {   // a kernel before 4.17 took the flag as a hint and mapped elsewhere
        munmap(p, hi - lo);
        out->error = EOPNOTSUPP;
        return;
    }
#endif
    if (errno != EEXIST) {
        out->error = errno;
        return;
    }
    if (hi - lo <= page) {   // a page something holds
#if defined(__ANDROID__)
        Held(lo, hi, out);
#else
        out->held += hi - lo;
#endif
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

#if defined(__ANDROID__)
namespace {

// The mappings that overlap [lo, hi), from /proc/self/maps, read whole before
// anything is mapped (the file is made as it is read, so a fence laid while
// reading could move its lines), in address order. read() into the caller's
// buffers: no allocation. False when the file cannot be read; `*n` stops at
// `cap` and the rest is left to Fence's halving.
bool HeldRanges(std::uint64_t lo, std::uint64_t hi, Fenced::Run* at, unsigned cap, unsigned* n) noexcept {
    *n = 0;
    const int fd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    char buf[4096];
    std::size_t have = 0;
    bool line_start = true;   // the next byte begins a line
    std::uint64_t a = 0, b = 0;
    int field = 0;            // 0: the start's digits, 1: the end's, 2: the rest of the line
    for (;;) {
        const ssize_t got = read(fd, buf, sizeof buf);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        have += static_cast<std::size_t>(got);
        for (ssize_t i = 0; i < got; ++i) {
            const char c = buf[i];
            if (line_start) a = b = 0, field = 0, line_start = false;
            if (c == '\n') {
                line_start = true;
                if (field == 2 && b > lo && a < hi && *n < cap) at[(*n)++] = Fenced::Run{a < lo ? lo : a, b > hi ? hi : b};
                continue;
            }
            if (field == 2) continue;
            const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (d >= 0) {
                std::uint64_t& v = field == 0 ? a : b;
                v = v * 16 + static_cast<std::uint64_t>(d);
            } else {
                ++field;   // '-' ends the start, ' ' the end
            }
        }
    }
    close(fd);
    return have > 0;
}

}  // namespace

// Android: the free runs between what the process holds (/proc/self/maps)
// fenced one call each, and the held ones kept as runs. Halving every held
// run down to its pages, as Linux's path does, costs some 400,000 calls for
// the 813 MB the Switch's app process holds (docs/platform-probes.md 4.1). A
// run taken between the read and the fence (the Java runtime's threads run
// beside this) is found by Fence's halving, as on Linux.
void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept {
    const std::uint64_t page = static_cast<std::uint64_t>(getpagesize());
    Fenced::Run held[1024];
    unsigned n = 0;
    if (!HeldRanges(lo, hi, held, sizeof held / sizeof held[0], &n)) {
        Fence(lo, hi, page, out);
        return;
    }
    std::uint64_t at = lo;
    for (unsigned i = 0; i < n && out->error == 0; ++i) {
        const std::uint64_t a = held[i].lo & ~(page - 1), b = (held[i].hi + page - 1) & ~(page - 1);
        if (b <= at) continue;
        if (a > at) Fence(at, a, page, out);
        if (out->error != 0) break;
        Held(a > at ? a : at, b, out);
        at = b;
    }
    if (out->error == 0 && at < hi) Fence(at, hi, page, out);
}

std::string FenceReport(std::uint64_t lo, std::uint64_t hi, const Fenced& f) {
    char line[512];
    const std::uint64_t whole = hi - lo;
    std::snprintf(line, sizeof line,
                  "fence: [0x%llX, 0x%llX), %llu MB: %llu MB (%.1f%%) reserved no access, %llu MB (%.1f%%) held by the "
                  "process before the fence in %u runs%s%s",
                  static_cast<unsigned long long>(lo), static_cast<unsigned long long>(hi),
                  static_cast<unsigned long long>(whole >> 20), static_cast<unsigned long long>(f.bytes >> 20),
                  whole ? 100.0 * static_cast<double>(f.bytes) / static_cast<double>(whole) : 0.0,
                  static_cast<unsigned long long>(f.held >> 20),
                  whole ? 100.0 * static_cast<double>(f.held) / static_cast<double>(whole) : 0.0, f.runs,
                  f.runs > Fenced::kRuns ? " (the first 256 kept)" : "", f.error ? "; NOT completed" : "");
    std::string out = line;
    if (f.error) {
        std::snprintf(line, sizeof line, "; the system refused a run (errno %d, %s): the rest of the range is not fenced",
                      f.error, std::strerror(f.error));
        out += line;
    }
    // What holds the kept runs now, by name: the bytes of each mapping inside
    // a run, summed per name. A run nothing holds now was taken and given back,
    // or refused by the system (below its least mapping address).
    struct Name {
        std::uint64_t bytes = 0;
        unsigned ranges = 0;
    };
    std::map<std::string, Name> names;
    std::uint64_t named = 0, kept = 0;
    const unsigned runs = f.runs < Fenced::kRuns ? f.runs : Fenced::kRuns;
    for (unsigned i = 0; i < runs; ++i) kept += f.held_at[i].hi - f.held_at[i].lo;
    if (std::FILE* maps = std::fopen("/proc/self/maps", "r")) {
        char text[1024];
        unsigned r = 0;
        while (std::fgets(text, sizeof text, maps)) {
            unsigned long long a = 0, b = 0;
            int used = 0;
            if (std::sscanf(text, "%llx-%llx %*s %*s %*s %*s %n", &a, &b, &used) < 2) continue;
            while (r < runs && f.held_at[r].hi <= a) ++r;
            for (unsigned k = r; k < runs && f.held_at[k].lo < b; ++k) {
                const std::uint64_t x = a > f.held_at[k].lo ? a : f.held_at[k].lo;
                const std::uint64_t y = b < f.held_at[k].hi ? b : f.held_at[k].hi;
                if (y <= x) continue;
                std::string name = used > 0 ? text + used : "";
                while (!name.empty() && (name.back() == '\n' || name.back() == ' ')) name.pop_back();
                if (name.empty()) name = "(anonymous, no name)";
                Name& e = names[name];
                e.bytes += y - x;
                ++e.ranges;
                named += y - x;
            }
        }
        std::fclose(maps);
    } else {
        out += "\nfence: /proc/self/maps cannot be read now: the holders are not named";
    }
    std::vector<std::pair<std::string, Name>> order(names.begin(), names.end());
    std::sort(order.begin(), order.end(), [](const auto& x, const auto& y) { return x.second.bytes > y.second.bytes; });
    for (const auto& [name, e] : order) {
        std::snprintf(line, sizeof line, "\nfence:   held %8llu KB in %3u ranges: %s",
                      static_cast<unsigned long long>(e.bytes >> 10), e.ranges, name.c_str());
        out += line;
    }
    if (kept > named) {
        std::snprintf(line, sizeof line, "\nfence:   held %8llu KB that nothing maps now (given back since, or refused)",
                      static_cast<unsigned long long>((kept - named) >> 10));
        out += line;
    }
    return out;
}
#else
void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept {
    Fence(lo, hi, static_cast<std::uint64_t>(getpagesize()), out);
}
#endif

}  // namespace bof3::os
