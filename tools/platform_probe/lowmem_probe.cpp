// A record of the narrow 64-bit design: the low-memory question of I73 and I75.
// Stage D retired the narrow builds (docs/wide-image-stage-d.md, WD2-t); the based
// design answers those systems by the window (window_probe.cpp, based_start_win.cpp).
// Kept, and still run by mac_run.sh, android_build.sh and probes.yml (the owner has
// not said remove).
//
// The low-memory probe for the systems after Linux (docs/IDEAS.md I73 macOS, I75
// Android): can a 64-bit process on this system hold the game's narrow image - the
// range 0x400000..0x98F000 that bof3x.exe occupies on Windows (src/hook/exe_layout.h)
// or its moved base 0xA00000 - the task stacks, and a 1 GB arena, all below 4 GB?
// It is tools/linux_probe/lowmem_probe.cpp's question (docs/linux-round.md, LA2)
// asked with calls that macOS, Android and Linux share, on x86-64 and on ARM64.
// Layout constants only; no game data. Not a player file.
//
// One source, three forms:
//   a program            macOS (mac_run.sh), Linux, Android's shell (android_build.sh)
//   a shared library     -DBOF3X_PROBE_JNI: loaded by ProbeActivity inside an Android
//                        app's process, after its window exists - the form I75 asks
//                        for, since an app's process already holds the Java runtime
//
// What it does, in the order the game reserves (docs/linux-round.md, C3):
//   facts    the processor, the page size, where this code, its stack and malloc
//            lie; on macOS the __PAGEZERO this file was linked with and whether the
//            process is translated (Rosetta); on Linux and Android mmap_min_addr
//   image    at 0x400000 and then at 0xA00000: memory at the asked place and nowhere
//            else (a miss says what lies in the way where the system can say),
//            every page written and read
//   code     in the image's stub range, made read-and-execute after the write:
//            x86-64's rel32 jump into this file's code, as bind.cpp writes it (it
//            reaches only when this code lies within 2 GB); and a thunk that holds a
//            full 64-bit pointer, the form a code word takes when our code lies
//            above 4 GB (linux-round.md LA2, "the 64-bit-thunk mode")
//   stacks   1 MB at 0x60000 (Windows' place) and by hint at 0x20000000, and a
//            switch of the stack pointer onto each through a 32-bit word
//   arena    1 GB reserved, no access, at 0x40000000, or 0x80000000, or 0xC0000000
//   free     the free ranges of 16 MB and more below 4 GB, read after the cases
//            have given their memory back
//
// Exit 0 when the image (at either base), a stack, the arena and one form of low
// code worked. A line marked "info" does not count.
#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#if defined(__APPLE__)
#include <libkern/OSCacheControl.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach/mach.h>
#include <mach/mach_error.h>
#include <mach/mach_vm.h>
#include <sys/sysctl.h>
#endif
#if defined(BOF3X_PROBE_JNI)
#include <jni.h>
#endif

namespace {

constexpr std::uint64_t kImageEnd = 0x98F000;      // exe_layout.h: kOwnVa 0x987000 + our sections
constexpr std::uint64_t kImageBase = 0x400000;     // the PE's base
constexpr std::uint64_t kMovedBase = 0xA00000;     // the relocatable image's other base
constexpr std::uint64_t kStubOff = 0x1000;         // where .stub starts in the image
constexpr std::uint64_t kStubSize = 0x1C3000;      // exe_layout.h kStubSize
constexpr std::uint64_t kStackBytes = 0x100000;    // exe_layout.h kStackReserve
constexpr std::uint64_t kStackPlace = 0x60000;     // the task stacks' place on Windows
constexpr std::uint64_t kArenaPlace = 0x40000000;
constexpr std::uint64_t kArenaBytes = 1ull << 30;
constexpr std::uint64_t k4G = 0x100000000ull;

std::string g_out;
int g_fail = 0;
std::uint64_t g_page = 0x1000;

void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Say(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    g_out += buf;
    g_out += '\n';
}

enum class Kind { Counted, Info };

bool Report(Kind kind, const char* name, bool ok, const char* fmt = "", ...) __attribute__((format(printf, 4, 5)));
bool Report(Kind kind, const char* name, bool ok, const char* fmt, ...) {
    char buf[384];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    const char* word = ok ? "ok  " : kind == Kind::Info ? "no  " : "FAIL";
    Say("%-40s %s%s  %s", name, word, kind == Kind::Info ? " (info)" : "", buf);
    return ok;
}

std::uint64_t RoundUp(std::uint64_t v) { return (v + g_page - 1) & ~(g_page - 1); }

// ---- what lies below 4 GB -----------------------------------------------------------------------

struct Range {
    std::uint64_t lo, hi;
    char what[160];
};

// Calls `each` for every mapped range of this process, in address order, until it has
// passed `limit`. False when the system gives no list.
template <class F>
bool WalkMapped(std::uint64_t limit, F each) {
#if defined(__APPLE__)
    mach_vm_address_t addr = 0;
    for (;;) {
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        if (mach_vm_region(mach_task_self(), &addr, &size, VM_REGION_BASIC_INFO_64, reinterpret_cast<vm_region_info_t>(&info),
                           &count, &object) != KERN_SUCCESS)
            return true;
        if (addr >= limit) return true;
        Range r{addr, addr + size, {}};
        std::snprintf(r.what, sizeof r.what, "prot %c%c%c max %c%c%c", info.protection & VM_PROT_READ ? 'r' : '-',
                      info.protection & VM_PROT_WRITE ? 'w' : '-', info.protection & VM_PROT_EXECUTE ? 'x' : '-',
                      info.max_protection & VM_PROT_READ ? 'r' : '-', info.max_protection & VM_PROT_WRITE ? 'w' : '-',
                      info.max_protection & VM_PROT_EXECUTE ? 'x' : '-');
        each(r);
        addr += size;
    }
#else
    FILE* f = std::fopen("/proc/self/maps", "r");
    if (!f) return false;
    char line[512];
    while (std::fgets(line, sizeof line, f)) {
        unsigned long long lo = 0, hi = 0;
        int used = 0;
        if (std::sscanf(line, "%llx-%llx %n", &lo, &hi, &used) < 2) continue;
        if (lo >= limit) break;
        Range r{lo, hi, {}};
        line[std::strcspn(line, "\n")] = 0;
        std::snprintf(r.what, sizeof r.what, "%s", line + used);
        each(r);
    }
    std::fclose(f);
    return true;
#endif
}

// What is mapped inside lo..hi, for a miss's line. At most `most` ranges are named.
void SayInTheWay(std::uint64_t lo, std::uint64_t hi, int most = 12) {
    int seen = 0;
    bool listed = WalkMapped(hi, [&](const Range& r) {
        if (r.hi <= lo) return;
        if (seen++ < most)
            Say("    in the way: 0x%llx..0x%llx  %s", static_cast<unsigned long long>(r.lo), static_cast<unsigned long long>(r.hi),
                r.what);
    });
    if (!listed) Say("    in the way: the system gives no list of this process's memory");
    else if (seen > most) Say("    in the way: and %d more", seen - most);
    else if (seen == 0) Say("    in the way: nothing mapped there (the system refuses the range itself)");
}

void SayFreeBelow4G() {
    std::uint64_t at = 0, mapped = 0, largest = 0;
    int ranges = 0, gaps = 0;
    auto gap = [&](std::uint64_t lo, std::uint64_t hi) {
        if (hi <= lo) return;
        if (hi - lo > largest) largest = hi - lo;
        if (hi - lo >= (16ull << 20) && gaps++ < 40)
            Say("  free 0x%09llx..0x%09llx  %6llu MB", static_cast<unsigned long long>(lo), static_cast<unsigned long long>(hi),
                static_cast<unsigned long long>((hi - lo) >> 20));
    };
    bool listed = WalkMapped(k4G, [&](const Range& r) {
        gap(at, r.lo < k4G ? r.lo : k4G);
        ++ranges;
        mapped += (r.hi < k4G ? r.hi : k4G) - r.lo;
        if (r.hi > at) at = r.hi;
    });
    if (!listed) {
        Say("free below 4 GB: the system gives no list of this process's memory");
        return;
    }
    if (at < k4G) gap(at, k4G);
    Say("below 4 GB: %d mapped ranges, %llu MB mapped, %d free ranges of 16 MB or more, the largest %llu MB", ranges,
        static_cast<unsigned long long>(mapped >> 20), gaps, static_cast<unsigned long long>(largest >> 20));
}

// ---- the cases ----------------------------------------------------------------------------------

// Memory at the asked place and nowhere else, never over a range that is in use. On Linux and
// Android: mmap by hint, held to the place (MAP_FIXED would take a used range, and
// MAP_FIXED_NOREPLACE is Linux's alone). On macOS a hint below the program's own end is moved up
// by the kernel whatever is free there (measured, the first run of 2026-11-30), so the place is
// asked of Mach, which refuses a range that is in use or outside the map.
void* MapAt(std::uint64_t place, std::uint64_t bytes, int prot, const char** why) {
    static char buf[160];
#if defined(__APPLE__)
    mach_vm_address_t at = place;
    kern_return_t kr = mach_vm_allocate(mach_task_self(), &at, bytes, VM_FLAGS_FIXED);
    if (kr != KERN_SUCCESS) {
        std::snprintf(buf, sizeof buf, "mach_vm_allocate refused: %s", mach_error_string(kr));
        *why = buf;
        return nullptr;
    }
    void* p = reinterpret_cast<void*>(at);
    if (prot != (PROT_READ | PROT_WRITE) && mprotect(p, bytes, prot) != 0) {
        std::snprintf(buf, sizeof buf, "mprotect failed: %s", std::strerror(errno));
        *why = buf;
        munmap(p, bytes);
        return nullptr;
    }
    *why = "at the asked place";
    return p;
#else
    errno = 0;
    void* p = mmap(reinterpret_cast<void*>(place), bytes, prot, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) {
        std::snprintf(buf, sizeof buf, "mmap failed: %s", std::strerror(errno));
        *why = buf;
        return nullptr;
    }
    if (reinterpret_cast<std::uint64_t>(p) != place) {
        std::snprintf(buf, sizeof buf, "the kernel put it at %p", p);
        *why = buf;
        munmap(p, bytes);
        return nullptr;
    }
    *why = "at the asked place";
    return p;
#endif
}

// The jump target: an address in this file's code, so distances are measured on the real layout.
extern "C" __attribute__((noinline)) int OurFunction(int x) { return x + 42; }

volatile int g_on_stack_ok;
extern "C" __attribute__((noinline)) void OnLowStack() {
    char probe;
    g_on_stack_ok = reinterpret_cast<std::uint64_t>(&probe) < k4G ? 1 : 0;
}

// Switch the stack pointer to the word's value (below 4 GB), call OnLowStack, switch back. The
// 32-bit word is the task record's saved stack pointer, as the game's records hold it.
bool RunOnStack(std::uint64_t top) {
    g_on_stack_ok = 0;
    std::uint32_t saved32 = static_cast<std::uint32_t>(top & ~15ull);
    std::uint64_t sp = saved32;   // the load of the 32-bit word, zero-extended
    void (*fn)() = &OnLowStack;
#if defined(__x86_64__)
    __asm__ volatile("movq %%rsp, %%rbx\n\t"
                     "movq %[sp], %%rsp\n\t"
                     "call *%[fn]\n\t"
                     "movq %%rbx, %%rsp\n\t"
                     :
                     : [sp] "r"(sp), [fn] "r"(fn)
                     : "rbx", "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "memory", "cc");
#elif defined(__aarch64__)
    __asm__ volatile("mov x19, sp\n\t"
                     "mov sp, %[sp]\n\t"
                     "blr %[fn]\n\t"
                     "mov sp, x19\n\t"
                     :
                     : [sp] "r"(sp), [fn] "r"(fn)
                     : "x19", "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15",
                       "x16", "x17", "x30", "memory", "cc");
#else
#error "lowmem_probe: no stack switch for this processor"
#endif
    return g_on_stack_ok == 1;
}

void FlushCode(void* p, std::size_t n) {
#if defined(__APPLE__)
    sys_icache_invalidate(p, n);
#else
    __builtin___clear_cache(static_cast<char*>(p), static_cast<char*>(p) + n);
#endif
}

// Writes a thunk that holds OurFunction's full address at `at`. Returns its size.
std::size_t WriteThunk(std::uint8_t* at) {
    std::uint64_t target = reinterpret_cast<std::uint64_t>(&OurFunction);
#if defined(__x86_64__)
    const std::uint8_t head[2] = {0x48, 0xB8};   // mov rax, imm64
    const std::uint8_t tail[2] = {0xFF, 0xE0};   // jmp rax
    std::memcpy(at, head, 2);
    std::memcpy(at + 2, &target, 8);
    std::memcpy(at + 10, tail, 2);
    return 12;
#else
    const std::uint32_t code[2] = {0x58000050, 0xD61F0200};   // ldr x16, #8 ; br x16
    std::memcpy(at, code, 8);
    std::memcpy(at + 8, &target, 8);
    return 16;
#endif
}

// The image at `base`. Returns true when it mapped, read and wrote; *code is set when one form of
// low code ran.
bool ImageAt(std::uint64_t base, bool* code) {
    char name[64];
    const std::uint64_t span = RoundUp(kImageEnd - kImageBase);
    Say("-- the image at 0x%llX .. 0x%llX", static_cast<unsigned long long>(base), static_cast<unsigned long long>(base + span));
    if (base % g_page) Say("    note: the base is not a multiple of the page size 0x%llX", static_cast<unsigned long long>(g_page));
    const char* why = "";
    void* img = MapAt(base, span, PROT_READ | PROT_WRITE, &why);
    std::snprintf(name, sizeof name, "image 0x%llX: map", static_cast<unsigned long long>(base));
    // Counted by the caller: either base serves.
    Report(Kind::Info, name, img != nullptr, "%s", why);
    if (!img) {
        SayInTheWay(base, base + span);
        return false;
    }
    auto* p = static_cast<volatile std::uint8_t*>(img);
    bool same = true;
    for (std::uint64_t o = 0; o < span; o += 0x1000) p[o] = static_cast<std::uint8_t>(o >> 12);
    for (std::uint64_t o = 0; o < span; o += 0x1000) same &= p[o] == static_cast<std::uint8_t>(o >> 12);
    std::snprintf(name, sizeof name, "image 0x%llX: write and read", static_cast<unsigned long long>(base));
    Report(Kind::Info, name, same, "%llu steps of 4 KB", static_cast<unsigned long long>(span / 0x1000));

    // Low code. The stub range starts 4 KB into the image; with pages larger than that its first
    // page is shared with the header, so the whole first pages are switched.
    auto* stub = reinterpret_cast<std::uint8_t*>(base + kStubOff);
    auto* stub_page = reinterpret_cast<std::uint8_t*>(base);
    const std::uint64_t stub_bytes = RoundUp(kStubOff + kStubSize);
    bool ran = false;
#if defined(__x86_64__)
    {
        std::int64_t rel = static_cast<std::int64_t>(reinterpret_cast<std::uint64_t>(&OurFunction)) -
                           static_cast<std::int64_t>(reinterpret_cast<std::uint64_t>(stub) + 5);
        bool fits = rel >= INT32_MIN && rel <= INT32_MAX;
        Report(Kind::Info, "  rel32 jump reaches this code", fits, "distance %+lld bytes", static_cast<long long>(rel));
        if (fits) {
            stub[0] = 0xE9;
            auto r32 = static_cast<std::int32_t>(rel);
            std::memcpy(stub + 1, &r32, 4);
            int prot = mprotect(stub_page, stub_bytes, PROT_READ | PROT_EXEC);
            int e = errno;
            int v = -1;
            if (prot == 0) {
                FlushCode(stub, 5);
                v = reinterpret_cast<int (*)(int)>(stub)(1);
            }
            ran |= Report(Kind::Info, "  rel32 stub runs (write, then RX)", v == 43, "%s",
                          prot == 0 ? "returned through this code" : std::strerror(e));
            mprotect(stub_page, stub_bytes, PROT_READ | PROT_WRITE);
        }
    }
#endif
    {
        std::size_t n = WriteThunk(stub + 16);
        int prot = mprotect(stub_page, stub_bytes, PROT_READ | PROT_EXEC);
        int e = errno;
        int v = -1;
        if (prot == 0) {
            FlushCode(stub + 16, n);
            v = reinterpret_cast<int (*)(int)>(stub + 16)(1);
        }
        ran |= Report(Kind::Info, "  64-bit thunk runs (write, then RX)", v == 43, "%s",
                      prot == 0 ? "returned through this code" : std::strerror(e));
        if (prot == 0) {
            int back = mprotect(stub_page, stub_bytes, PROT_READ | PROT_WRITE);
            Report(Kind::Info, "  RX back to RW", back == 0, "%s", back == 0 ? "" : std::strerror(errno));
        }
    }
    *code |= ran;
    munmap(img, span);
    return same;
}

std::string Run() {
    g_out.clear();
    g_fail = 0;
    g_page = static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE));

    // ---- facts
#if defined(__x86_64__)
    const char* cpu = "x86-64";
#else
    const char* cpu = "ARM64";
#endif
#if defined(__APPLE__)
    const char* sys = "macOS";
#elif defined(__ANDROID__)
    const char* sys = "Android";
#else
    const char* sys = "Linux";
#endif
#if defined(BOF3X_PROBE_JNI)
    const char* form = "a library in an app's process";
#else
    const char* form = "a program";
#endif
    Say("lowmem_probe: %s, %s, %s", sys, cpu, form);
    Say("page size                0x%llX", static_cast<unsigned long long>(g_page));
#if defined(__APPLE__)
    {
        int translated = 0;
        std::size_t n = sizeof translated;
        if (sysctlbyname("sysctl.proc_translated", &translated, &n, nullptr, 0) != 0) translated = 0;
        Say("translated (Rosetta)     %s", translated ? "yes" : "no");
        char ver[64] = "?";
        n = sizeof ver;
        sysctlbyname("kern.osproductversion", ver, &n, nullptr, 0);
        Say("macOS version            %s", ver);
        const auto* mh = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(0));
        const auto* lc = reinterpret_cast<const load_command*>(mh + 1);
        for (std::uint32_t i = 0; i < mh->ncmds; ++i) {
            if (lc->cmd == LC_SEGMENT_64) {
                const auto* seg = reinterpret_cast<const segment_command_64*>(lc);
                if (i < 3 || std::strcmp(seg->segname, "__PAGEZERO") == 0)
                    Say("segment %-16s vmaddr 0x%llx vmsize 0x%llx", seg->segname, static_cast<unsigned long long>(seg->vmaddr),
                        static_cast<unsigned long long>(seg->vmsize));
            }
            lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize);
        }
        Say("flags: %s, slide 0x%llx", mh->flags & MH_PIE ? "PIE" : "not PIE",
            static_cast<unsigned long long>(_dyld_get_image_vmaddr_slide(0)));
    }
#else
    {
        char b[64] = "(unreadable)";
        if (FILE* f = std::fopen("/proc/sys/vm/mmap_min_addr", "r")) {
            if (!std::fgets(b, sizeof b, f)) b[0] = 0;
            std::fclose(f);
            b[std::strcspn(b, "\n")] = 0;
        }
        Say("mmap_min_addr            %s", b);
    }
#endif
    {
        char on_stack;
        void* m = std::malloc(1u << 20);
        Say("this code %p, its stack %p, malloc(1 MB) %p", reinterpret_cast<void*>(&OurFunction), static_cast<void*>(&on_stack), m);
        std::free(m);
    }
    Say("-- before the cases");
    SayFreeBelow4G();

    // ---- the image
    bool code = false;
    bool at_pe = ImageAt(kImageBase, &code);
    bool at_moved = ImageAt(kMovedBase, &code);
    Say("-- counted");
    if (!Report(Kind::Counted, "the image, at either base", at_pe || at_moved, "0x400000 %s, 0xA00000 %s", at_pe ? "yes" : "no",
                at_moved ? "yes" : "no"))
        ++g_fail;
    if (!Report(Kind::Counted, "low code, either form", code, "%s", code ? "" : "no stub or thunk ran in the image's range")) ++g_fail;

    // ---- the stacks
    bool any_stack = false;
    const struct {
        const char* name;
        std::uint64_t place;
    } stacks[2] = {{"stack at 0x60000 (Windows' place)", kStackPlace}, {"stack at 0x20000000", 0x20000000}};
    for (const auto& s : stacks) {
        const char* why = "";
        void* st = MapAt(s.place, kStackBytes, PROT_READ | PROT_WRITE, &why);
        Report(Kind::Info, s.name, st != nullptr, "%s", why);
        if (!st) {
            SayInTheWay(s.place, s.place + kStackBytes, 4);
            continue;
        }
        bool sw = RunOnStack(s.place + kStackBytes - 0x100);
        Report(Kind::Info, "  stack pointer switched onto it", sw, "through a 32-bit word");
        any_stack |= sw;
        munmap(st, kStackBytes);
    }
    if (!Report(Kind::Counted, "a task stack below 4 GB", any_stack, "")) ++g_fail;

    // ---- the arena: 1 GB anywhere below 4 GB serves; three places are asked in turn
    {
        void* arena = nullptr;
        std::uint64_t got = 0;
        for (std::uint64_t place : {kArenaPlace, std::uint64_t{0x80000000}, std::uint64_t{0xC0000000}}) {
            char name[64];
            const char* why = "";
            arena = MapAt(place, kArenaBytes, PROT_NONE, &why);
            std::snprintf(name, sizeof name, "arena, 1 GB reserved at 0x%llX", static_cast<unsigned long long>(place));
            Report(Kind::Info, name, arena != nullptr, "%s", why);
            if (arena) {
                got = place;
                break;
            }
            SayInTheWay(place, place + kArenaBytes, 6);
        }
        if (arena) {
            // Commit a piece of it, as the allocator does.
            int rw = mprotect(arena, 16u << 20, PROT_READ | PROT_WRITE);
            if (rw == 0) static_cast<volatile char*>(arena)[0] = 1;
            Report(Kind::Info, "  16 MB of it made read-write", rw == 0, "%s", rw == 0 ? "" : std::strerror(errno));
            munmap(arena, kArenaBytes);
        }
        if (!Report(Kind::Counted, "a 1 GB arena below 4 GB", arena != nullptr, "0x%llX", static_cast<unsigned long long>(got)))
            ++g_fail;
    }

    Say("-- after the cases");
    SayFreeBelow4G();
    Say("result: %s (%d counted lines failed)", g_fail ? "FAIL" : "ok", g_fail);
    return g_out;
}

}  // namespace

#if defined(BOF3X_PROBE_JNI)
extern "C" JNIEXPORT jstring JNICALL Java_org_bof3x_probe_ProbeActivity_run(JNIEnv* env, jobject) {
    return env->NewStringUTF(Run().c_str());
}
#else
int main() {
    std::fputs(Run().c_str(), stdout);
    return g_fail ? 1 : 0;
}
#endif
