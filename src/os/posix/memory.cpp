#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os memory on Linux: mmap, mprotect, munmap, /proc/self/maps; on macOS a
// fixed place by mach_vm_allocate and the query by mach_vm_region.
// A MemQuery run is one mapping of /proc/self/maps, not the merged run
// VirtualQuery reports; a PROT_NONE mapping reads as Reserved. See os/memory.h.

#include "os/memory.h"
#include "os/os.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif

#if !defined(MAP_FIXED_NOREPLACE) && !defined(__APPLE__)
#define MAP_FIXED_NOREPLACE 0x100000   // Linux 4.17's value; an older kernel reads the flag as a hint (MapAt)
#endif

namespace bof3::os {

namespace {

int NativeProt(Prot p) {
    switch (p) {
        case Prot::None: return PROT_NONE;
        case Prot::Read: return PROT_READ;
        case Prot::ReadWrite: return PROT_READ | PROT_WRITE;
        case Prot::ReadExec: return PROT_READ | PROT_EXEC;
        case Prot::ReadWriteExec: return PROT_READ | PROT_WRITE | PROT_EXEC;
    }
    return PROT_NONE;
}

std::size_t PageSize() {
    static const std::size_t n = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
    return n;
}

#if defined(__APPLE__)
// macOS (docs/macos-round.md 1.3, seam 5): no MAP_FIXED_NOREPLACE, and a hint
// that is not taken is moved without a word (docs/platform-probes.md 3.1). A
// place is asked of Mach: mach_vm_allocate with VM_FLAGS_FIXED, and without
// VM_FLAGS_OVERWRITE, refuses a range in use or outside the map - the low
// 4 GB with "invalid address" - as tools/platform_probe/lowmem_probe.cpp's
// MapAt and start_order_loader.cpp do it on the macos-15 runner. The pages
// come read-write and zero on their first touch; another protection is set
// after, and a refusal of that gives the range back.
//
// 16 KB pages (seam 12): mmap and mprotect refuse a start off a page's edge
// (EINVAL, measured in wave M0-c), and Mach would move such a start down to
// its page's edge, so it is refused here before Mach is asked: a fixed place
// is the place asked or nothing. A length is rounded up to whole pages, as
// mmap and mprotect round it (measured: 0x1000 bytes close a 16 KB page): the
// caller that reserves, commits or protects a length that is not a whole page
// gets the rest of its last page too (os/memory.h).
int KernErrno(kern_return_t kr) {
    switch (kr) {
        case KERN_NO_SPACE: return EEXIST;          // the range, or part of it, is in use
        case KERN_INVALID_ADDRESS: return ENOMEM;   // outside the map: below __PAGEZERO's end, or past the top
        case KERN_INVALID_ARGUMENT: return EINVAL;
        default: return ENOMEM;
    }
}

void* MapAt(void* at, std::size_t size, int prot, int extra) {
    if (!at) {
        void* const p = mmap(nullptr, size, prot, MAP_PRIVATE | MAP_ANONYMOUS | extra, -1, 0);
        return p == MAP_FAILED ? nullptr : p;
    }
    const auto a = reinterpret_cast<std::uintptr_t>(at);
    if (size == 0 || (a & (PageSize() - 1)) != 0) {
        errno = EINVAL;
        return nullptr;
    }
    mach_vm_address_t place = a;
    const kern_return_t kr = mach_vm_allocate(mach_task_self(), &place, size, VM_FLAGS_FIXED);
    if (kr != KERN_SUCCESS) {
        errno = KernErrno(kr);
        return nullptr;
    }
    if (place != a) {   // never for a fixed place on a page's edge; held to it all the same
        munmap(reinterpret_cast<void*>(place), size);
        errno = EEXIST;
        return nullptr;
    }
    if (prot != (PROT_READ | PROT_WRITE) && mprotect(at, size, prot) != 0) {
        const int error = errno;
        munmap(at, size);
        errno = error;
        return nullptr;
    }
    return at;
}
#else
// A fixed mapping at exactly `at`, or null. MAP_FIXED_NOREPLACE refuses a range
// in use; a kernel that predates it takes `at` as a hint, so the result is
// checked and given back if it is elsewhere.
void* MapAt(void* at, std::size_t size, int prot, int extra) {
    int flags = MAP_PRIVATE | MAP_ANONYMOUS | extra;
    if (at) flags |= MAP_FIXED_NOREPLACE;
    void* p = mmap(at, size, prot, flags, -1, 0);
    if (p == MAP_FAILED) return nullptr;
    if (at && p != at) {
        munmap(p, size);
        errno = EEXIST;
        return nullptr;
    }
    return p;
}
#endif

// The whole pages [at, at + size) touches, as VirtualProtect takes a range:
// mprotect wants a page-aligned start (EINVAL otherwise), and a caller that
// changes one word's page - bind.cpp's import thunks, 16 bytes apart; a
// slot's 4 bytes - names the word, not the page (wave B, B1: measured, the
// first thunk past the page's start failed with EINVAL).
void PageSpan(void* at, std::size_t size, void** lo, std::size_t* bytes) {
    const std::uintptr_t page = PageSize();
    const auto a = reinterpret_cast<std::uintptr_t>(at);
    const std::uintptr_t first = a & ~(page - 1), end = (a + size + page - 1) & ~(page - 1);
    *lo = reinterpret_cast<void*>(first);
    *bytes = end - first;
}

}  // namespace

void* MemReserve(void* at, std::size_t size) { return MapAt(at, size, PROT_NONE, MAP_NORESERVE); }

void* MemAlloc(void* at, std::size_t size, Prot prot) { return MapAt(at, size, NativeProt(prot), 0); }

void* MemCommit(void* at, std::size_t size, Prot prot) {
    if (mprotect(at, size, NativeProt(prot)) == 0) return at;
    if (errno == ENOMEM) return MemAlloc(at, size, prot);   // not mapped: made from nothing, as Windows does
    return nullptr;
}

bool MemDecommit(void* at, std::size_t size) {
    return mmap(at, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0) != MAP_FAILED;
}

bool MemRelease(void* base, std::size_t size) { return munmap(base, size) == 0; }

bool MemProtect(void* at, std::size_t size, Prot prot, ProtSave* saved) {
    if (saved) {
        MemInfo m;
        if (!MemQuery(at, &m)) return false;
        saved->native = (m.readable ? PROT_READ : 0) | (m.writable ? PROT_WRITE : 0) | (m.executable ? PROT_EXEC : 0);
    }
    void* lo;
    std::size_t bytes;
    PageSpan(at, size, &lo, &bytes);
    return mprotect(lo, bytes, NativeProt(prot)) == 0;
}

bool MemRestore(void* at, std::size_t size, const ProtSave& saved) {
    void* lo;
    std::size_t bytes;
    PageSpan(at, size, &lo, &bytes);
    return mprotect(lo, bytes, static_cast<int>(saved.native)) == 0;
}

void FlushCode(void* at, std::size_t size) {
    __builtin___clear_cache(static_cast<char*>(at), static_cast<char*>(at) + size);
}

#if defined(__APPLE__)
// macOS (seam 4): no /proc. Mach's region list, mach_vm_region, as the window
// and low-memory probes walk it on the runner: the region at `at` or, when
// `at` lies in no region, the first one above it. A run is one region as the
// map keeps it (whole pages: 16 KB on Apple silicon), not the merged run
// VirtualQuery reports. A free run starts at the page of `at`, as
// VirtualQuery's does - the walk goes up only, so the end of the region below
// is not looked for - and ends where the next region begins.
bool MemQuery(const void* at, MemInfo* out) {
    const auto addr = reinterpret_cast<std::uintptr_t>(at);
    const std::uintptr_t page = PageSize();
    mach_vm_address_t lo = addr;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    const kern_return_t kr = mach_vm_region(mach_task_self(), &lo, &size, VM_REGION_BASIC_INFO_64,
                                            reinterpret_cast<vm_region_info_t>(&info), &count, &object);
    if (kr != KERN_SUCCESS && kr != KERN_INVALID_ADDRESS) {
        errno = KernErrno(kr);
        return false;
    }
    if (kr == KERN_SUCCESS && lo <= addr) {
        const bool r = (info.protection & VM_PROT_READ) != 0, w = (info.protection & VM_PROT_WRITE) != 0,
                   x = (info.protection & VM_PROT_EXECUTE) != 0;
        out->base = static_cast<std::uintptr_t>(lo);
        out->alloc_base = static_cast<std::uintptr_t>(lo);
        out->size = static_cast<std::size_t>(size);
        out->state = (r || w || x) ? MemState::Committed : MemState::Reserved;
        out->readable = r;
        out->writable = w;
        out->executable = x;
        out->guard = false;
        // Not a mapped image or file: no pager outside the kernel's own (a
        // file's vnode pager) and not shared. The extended flavour says the
        // first; where it is refused, the basic flavour's `shared` alone.
        bool is_private = !info.shared;
        vm_region_extended_info_data_t ext;
        mach_msg_type_number_t ext_count = VM_REGION_EXTENDED_INFO_COUNT;
        mach_vm_address_t ext_lo = lo;
        mach_vm_size_t ext_size = 0;
        if (mach_vm_region(mach_task_self(), &ext_lo, &ext_size, VM_REGION_EXTENDED_INFO,
                           reinterpret_cast<vm_region_info_t>(&ext), &ext_count, &object) == KERN_SUCCESS &&
            ext_lo == lo)
            is_private = is_private && ext.external_pager == 0;
        out->is_private = is_private;
        return true;
    }
    // Free: from the page of `at` to the next region, or to the end of the
    // address space when no region lies above (KERN_INVALID_ADDRESS).
    out->base = addr & ~(page - 1);
    out->alloc_base = 0;
    out->size = kr == KERN_SUCCESS ? static_cast<std::size_t>(lo - out->base)
                : out->base == 0   ? ~static_cast<std::size_t>(0)
                                   : ~static_cast<std::size_t>(0) - out->base + 1;
    out->state = MemState::Free;
    out->readable = out->writable = out->executable = out->guard = out->is_private = false;
    return true;
}
#else
bool MemQuery(const void* at, MemInfo* out) {
    std::FILE* maps = std::fopen("/proc/self/maps", "r");
    if (!maps) return false;
    const auto addr = reinterpret_cast<std::uintptr_t>(at);
    const std::uintptr_t page = PageSize();
    std::uintptr_t prev_end = 0;
    bool found = false, free_run = false;
    char line[1024];
    while (std::fgets(line, sizeof line, maps)) {
        unsigned long long lo = 0, hi = 0, off = 0, inode = 0;
        char perms[8] = {}, dev[16] = {};
        int used = 0;
        if (std::sscanf(line, "%llx-%llx %7s %llx %15s %llu %n", &lo, &hi, perms, &off, dev, &inode, &used) < 6) continue;
        if (addr >= hi) {
            prev_end = hi;
            continue;
        }
        if (addr >= lo) {
            const bool r = perms[0] == 'r', w = perms[1] == 'w', x = perms[2] == 'x';
            out->base = lo;
            out->alloc_base = lo;
            out->size = hi - lo;
            out->state = (r || w || x) ? MemState::Committed : MemState::Reserved;
            out->readable = r;
            out->writable = w;
            out->executable = x;
            out->guard = false;
            const char* name = line + used;
            out->is_private = perms[3] == 'p' && inode == 0 && (*name == '\n' || *name == 0 || *name == '[');
            found = true;
        } else {
            out->base = std::max<std::uintptr_t>(prev_end, addr & ~(page - 1));
            out->alloc_base = 0;
            out->size = lo - out->base;
            out->state = MemState::Free;
            out->readable = out->writable = out->executable = out->guard = out->is_private = false;
            free_run = true;
        }
        break;
    }
    if (!found && !free_run) {   // past the last mapping
        out->base = std::max<std::uintptr_t>(prev_end, addr & ~(page - 1));
        out->alloc_base = 0;
        out->size = out->base == 0 ? ~static_cast<std::size_t>(0)
                                   : ~static_cast<std::size_t>(0) - out->base + 1;   // to the end of the address space
        out->state = MemState::Free;
        out->readable = out->writable = out->executable = out->guard = out->is_private = false;
    }
    std::fclose(maps);
    return true;
}
#endif



}  // namespace bof3::os
