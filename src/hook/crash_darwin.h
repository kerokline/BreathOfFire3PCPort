// The crash catcher's own list of the loaded images on macOS, and its read of
// memory that may not be there (docs/macos-round.md seams 3 and 8, wave M1-c).
// crash_posix.cpp's Darwin arm and tools/probes/crash_context_probe.cpp
// include it; nothing else does.
//
// Linux names a module with dl_iterate_phdr at start-up and dladdr at the
// report. macOS has neither <link.h> nor a reason to trust dladdr there: the
// report is written while the faulting thread is stopped, and that thread may
// hold dyld's lock. So the list is gathered before any fault, by dyld's
// add-image callback (registration replays every image already loaded, then
// each later dlopen), and kept in a fixed table of this file's own: per
// image its Mach header (the offset's origin, as dladdr's dli_fbase), its
// __TEXT range (where an address is looked up), its extent (every segment
// with an access, so not __PAGEZERO: the engine's range) and a pointer to its
// path.
//
// What runs at a fault, in a signal handler or on the reporter thread while
// the faulting one waits: ImageOf and BaseName (atomic loads, compares,
// strrchr) and Peek (one Mach call that copies memory or fails, never
// faults). Nothing of dyld, no allocation, no lock. The callbacks themselves
// run under dyld's lock when an image loads or goes, never at a fault.
//
// The Darwin names here are from memory of the SDK (mach-o/dyld.h,
// mach-o/loader.h, mach/mach_vm.h) unless marked measured: wave M0's probes
// compiled and ran _dyld_get_image_header, _dyld_get_image_vmaddr_slide,
// mach_header_64, load_command, LC_SEGMENT_64, segment_command_64 (segname,
// vmaddr, vmsize), mach_task_self and mach_vm_allocate
// (tools/platform_probe/lowmem_probe.cpp, start_order/). The probe checks the
// rest on the runner.
#pragma once

#if !defined(__APPLE__)
#error "crash_darwin.h: macOS alone (crash_posix.cpp's Darwin arm)"
#endif

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>

namespace bof3::darwin {

struct Image {
    std::atomic<bool> live{false};             // set last when added, cleared when dyld removes it
    std::uintptr_t base = 0;                   // the Mach header
    std::uintptr_t text_lo = 0, text_hi = 0;   // __TEXT, slid
    std::uintptr_t lo = 0, hi = 0;             // every segment with an access, slid
    const char* path = nullptr;                // LC_ID_DYLIB's name, else dyld's; null: not known
};

// A Cocoa program with Metal loads some hundreds of images; a slot is never
// reused (an image loaded again takes a new one), and past the last the
// image is counted in g_images_lost and named "no module".
constexpr int kMaxImages = 4096;
inline Image g_images[kMaxImages];
inline std::atomic<int> g_image_count{0};
inline std::atomic<int> g_images_lost{0};

// The path's last part: "libsystem_c.dylib" for "/usr/lib/system/libsystem_c.dylib".
inline const char* BaseName(const char* path) {
    const char* slash = std::strrchr(path, '/');
    return slash ? slash + 1 : path;
}

// The header's segments into e, and LC_ID_DYLIB's name (a dylib's install
// name, in the image's own memory) if it has one. A 64-bit header alone: an
// arm64 process loads no other.
inline const char* ReadHeader(const mach_header* mh, std::intptr_t slide, Image& e) {
    if (mh->magic != MH_MAGIC_64) return nullptr;
    const auto* h = reinterpret_cast<const mach_header_64*>(mh);
    const char* at = reinterpret_cast<const char*>(h + 1);
    const char* id = nullptr;
    std::uintptr_t lo = UINTPTR_MAX, hi = 0;
    for (std::uint32_t i = 0; i < h->ncmds; ++i) {
        const auto* lc = reinterpret_cast<const load_command*>(at);
        if (lc->cmd == LC_SEGMENT_64) {
            const auto* seg = reinterpret_cast<const segment_command_64*>(lc);
            const std::uintptr_t a = static_cast<std::uintptr_t>(seg->vmaddr + static_cast<std::uint64_t>(slide));
            const std::uintptr_t z = a + static_cast<std::uintptr_t>(seg->vmsize);
            if (seg->initprot != 0 && seg->vmsize != 0) {
                if (a < lo) lo = a;
                if (z > hi) hi = z;
            }
            if (std::strncmp(seg->segname, "__TEXT", sizeof seg->segname) == 0) e.text_lo = a, e.text_hi = z;
        } else if (lc->cmd == LC_ID_DYLIB) {
            const auto* d = reinterpret_cast<const dylib_command*>(lc);
            id = at + d->dylib.name.offset;
        }
        at += lc->cmdsize;
    }
    if (hi) e.lo = lo, e.hi = hi;
    return id;
}

// dyld's name for an image with no LC_ID_DYLIB (the program, a bundle): its
// index in dyld's list. In the callback, under dyld's lock, so the list does
// not move while it is read.
inline const char* DyldName(const mach_header* mh) {
    for (std::uint32_t i = 0, n = _dyld_image_count(); i < n; ++i)
        if (_dyld_get_image_header(i) == mh) return _dyld_get_image_name(i);
    return nullptr;
}

inline void OnAdd(const mach_header* mh, std::intptr_t slide) {
    const int k = g_image_count.fetch_add(1);
    if (k >= kMaxImages) {
        g_images_lost.fetch_add(1);
        return;
    }
    Image& e = g_images[k];
    e.base = reinterpret_cast<std::uintptr_t>(mh);
    const char* id = ReadHeader(mh, slide, e);
    e.path = id ? id : DyldName(mh);
    e.live.store(true, std::memory_order_release);
}

inline void OnRemove(const mach_header* mh, std::intptr_t) {
    const int n = g_image_count.load(std::memory_order_acquire);
    for (int i = 0; i < n && i < kMaxImages; ++i)
        if (g_images[i].base == reinterpret_cast<std::uintptr_t>(mh) && g_images[i].live.load(std::memory_order_acquire))
            g_images[i].live.store(false, std::memory_order_release);
}

// Once, at start-up (crash_posix.cpp Crash_Start): every image loaded so far
// is added before this returns.
inline void ImagesStart() {
    static std::atomic<bool> started{false};
    if (started.exchange(true)) return;
    _dyld_register_func_for_add_image(OnAdd);
    _dyld_register_func_for_remove_image(OnRemove);
}

// The live image whose __TEXT holds `a`, else null. Safe at a fault. Only
// __TEXT: the shared cache's images lie with their __TEXT in one region and
// their data in another, so an image's extent there spans other images'
// code. The engine's extent (Crash_Start) is its own, a program or a library
// outside the cache.
inline const Image* ImageOf(std::uintptr_t a) {
    const int n = g_image_count.load(std::memory_order_acquire);
    for (int i = 0; i < n && i < kMaxImages; ++i) {
        const Image& e = g_images[i];
        if (e.live.load(std::memory_order_acquire) && a >= e.text_lo && a < e.text_hi) return &e;
    }
    return nullptr;
}

// Memory that may not be there: the kernel copies it or says no, and a page
// that is not readable is refused, not faulted on (Linux's process_vm_readv
// in crash_posix.cpp). Safe at a fault.
inline bool Peek(std::uintptr_t addr, void* out, std::size_t n) {
    mach_vm_size_t got = 0;
    const kern_return_t kr = mach_vm_read_overwrite(mach_task_self(), static_cast<mach_vm_address_t>(addr),
                                                    static_cast<mach_vm_size_t>(n),
                                                    static_cast<mach_vm_address_t>(reinterpret_cast<std::uintptr_t>(out)), &got);
    return kr == KERN_SUCCESS && got == n;
}

}  // namespace bof3::darwin
