#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os on POSIX: the based image's window and the low fence
// (os/addr_window.h). mmap and munmap alone: the start-up calls these from
// the .preinit_array entry, before any initialiser. Android's FenceRange also
// reads /proc/self/maps with open and read; its FenceReport is a log call.
// macOS's FenceRange reserves nothing: it reads the program's Mach header and
// Mach's region list (seam 6).
#include "os/addr_window.h"

#include <cerrno>
#if defined(__ANDROID__)
#include <algorithm>
#include <cinttypes>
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

#if defined(__APPLE__)
#include <cstring>

#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif

#if !defined(MAP_FIXED_NOREPLACE) && !defined(__APPLE__)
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

#if !defined(__APPLE__)   // macOS lays no fence (FenceRange, below)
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
#endif  // !__APPLE__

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
                  "fence: [0x%" PRIX64 ", 0x%" PRIX64 "), %" PRIu64 " MB: %" PRIu64 " MB (%.1f%%) reserved no access, %" PRIu64
                  " MB (%.1f%%) held by the process before the fence in %u runs%s%s",
                  lo, hi, whole >> 20, f.bytes >> 20,
                  whole ? 100.0 * static_cast<double>(f.bytes) / static_cast<double>(whole) : 0.0,
                  f.held >> 20,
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
            std::uint64_t a = 0, b = 0;
            int used = 0;
            if (std::sscanf(text, "%" SCNx64 "-%" SCNx64 " %*s %*s %*s %*s %n", &a, &b, &used) < 2) continue;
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
        std::snprintf(line, sizeof line, "\nfence:   held %8" PRIu64 " KB in %3u ranges: %s", e.bytes >> 10, e.ranges,
                      name.c_str());
        out += line;
    }
    if (kept > named) {
        std::snprintf(line, sizeof line, "\nfence:   held %8" PRIu64 " KB that nothing maps now (given back since, or refused)",
                      (kept - named) >> 10);
        out += line;
    }
    return out;
}
#elif defined(__APPLE__)
// macOS (docs/macos-round.md 1.3, seam 6): nothing to reserve. ARM64 macOS
// kills a program whose __PAGEZERO is under 4 GB, and refuses every address
// below it ("invalid address", docs/platform-probes.md 3, item 1), so the
// program's own __PAGEZERO does what the fence does on Linux: a word read as
// a native address there faults (SIGSEGV, wave M0-c). This is the test that
// says so, from the first code that runs: the main program's __PAGEZERO
// (dyld's image 0, as lowmem_probe.cpp reads it) begins at or below `lo` and
// reaches `hi`, and Mach's map holds no region in [lo, hi) that could ever be
// given access (a maximum protection that is not none). Then `held` is the
// whole range, held by __PAGEZERO, and `bytes` is 0. Otherwise `error` says
// why - ERANGE: no __PAGEZERO, or one that does not hold the range;
// EADDRINUSE: a region inside it - and the caller stops by name. System calls
// alone: no allocation, nothing that logs.
void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept {
    if (hi <= lo || out->error != 0) return;
    const auto* const mh = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(0));
    bool found = false;
    if (mh && mh->magic == MH_MAGIC_64) {
        const auto* lc = reinterpret_cast<const load_command*>(mh + 1);
        for (std::uint32_t i = 0; i < mh->ncmds && !found; ++i) {
            if (lc->cmd == LC_SEGMENT_64) {
                const auto* const seg = reinterpret_cast<const segment_command_64*>(lc);
                if (std::strncmp(seg->segname, "__PAGEZERO", sizeof seg->segname) == 0) {
                    out->pagezero_lo = seg->vmaddr;
                    out->pagezero_hi = seg->vmaddr + seg->vmsize;
                    found = true;
                }
            }
            lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize);
        }
    }
    if (!found || out->pagezero_lo > lo || out->pagezero_hi < hi) {
        out->error = ERANGE;
        return;
    }
    for (mach_vm_address_t addr = lo; addr < hi;) {
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        if (mach_vm_region(mach_task_self(), &addr, &size, VM_REGION_BASIC_INFO_64, reinterpret_cast<vm_region_info_t>(&info),
                           &count, &object) != KERN_SUCCESS)
            break;   // no region at or above `addr`
        if (addr >= hi || size == 0) break;
        if (info.max_protection != VM_PROT_NONE) {
            out->error = EADDRINUSE;
            out->in_use = addr;
            return;
        }
        addr += size;
    }
    out->held += hi - lo;
}
#else
void FenceRange(std::uint64_t lo, std::uint64_t hi, Fenced* out) noexcept {
    Fence(lo, hi, static_cast<std::uint64_t>(getpagesize()), out);
}
#endif

}  // namespace bof3::os
