// The window probe for the based image (docs/wide-image-round.md, stage A group WA3;
// docs/based-image-code-words.md): can a 64-bit process on this system reserve one
// 4 GB window anywhere - above 4 GB where it can - and hold inside it, at the words
// the game's records name, the ranges the narrow build held below 4 GB (retired in stage D)? A word
// becomes an address by `base + word` and an address becomes a word by
// `address - base`; nothing else changes. This is the based image's memory question,
// asked where the low-memory probe (lowmem_probe.cpp) cannot hold: ARM64 macOS, whose
// kernel refuses any __PAGEZERO below 4 GB (docs/platform-probes.md 3).
// Layout constants only; no game data. Not a player file.
//
// One source, the low-memory probe's forms:
//   a program            Linux, macOS (mac_run.sh), Android's shell (android_build.sh)
//   a shared library     -DBOF3X_PROBE_JNI: loaded by ProbeActivity inside an Android
//                        app's process, beside liblowmem_probe.so
// Windows has its own file, window_probe_win.cpp (win_run.sh): the same layout and counted
// lines, and the placed stack with the thread block's limits. Keep the two in step.
//
// What it does:
//   facts    the processor, the page size, where this code, its stack and malloc lie
//   window   4 GB of address space, no access: 8 GB reserved at a hint and trimmed to
//            a 4 GB boundary, the hints high first (32 TB, 256 GB, 4 GB, none); where
//            it landed, whether above 4 GB and 4 GB aligned
//   image    inside it at word 0x400000, as the narrow ELF lays it out
//            (src/hook/exe_layout.h, exe_host_posix.cpp kSpan): the header page
//            read-write, .stub 0x401000..0x5C4000 left no access (the trap),
//            .game and .pool 0x5C4000..0x987000 read-write; every 4 KB step written
//            and read through base + word
//   pool     packets in .pool (below word 16 MB) linked by 24-bit links, as the
//            game's ordering tables link them, walked through base + (link & 0xFFFFFF)
//   stack    1 MB at word 0x60000 with a guard below (exe_host_posix.cpp kStackLo),
//            and the stack pointer switched onto it as `base + word` - the task
//            switch's load under (B)
//   arena    1 GB reserved at word 0x80000000 (os/heap.h LowArena's floor), 16 MB of
//            it made read-write, as the allocator commits
//   code     a code word as the design has it: no memory behind it. A token
//            (0x7C << 24) | VA stored in .data, read back, its low byte the VA's,
//            looked up in a table of 16-byte buckets and called as a native
//            pointer; a token of the page after the code range (a function of ours
//            with no VA) the same; a data word looked up gives nothing
//   faults   a read or write at words outside the mapped ranges - the null word, the
//            stack's guard, .stub, the narrow ELF's 0x10000000, a code token, the
//            arena past its commit, the window's last word - each must fault; the
//            signal is caught, the address it names reported, and the probe goes on
//   narrow   `address - base` for an address in the window (a word) and for ours
//            outside it (not a word: the reason code words are tokens)
//   map      the ranges the system lists inside the window after the cases
//
// The answers are the text. A failed case is an answer: the program ends 0 when it ran
// to its end, and the last line says which counted lines failed.
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/sysctl.h>
#endif
#if defined(BOF3X_PROBE_JNI)
#include <jni.h>
#endif

namespace {

constexpr std::uint64_t k4G = 0x100000000ull;

// The narrow build's layout as the probe was written (src/hook/exe_layout.h; src/hook/exe_host_posix.cpp).
constexpr std::uint32_t kImageBase = 0x400000;
constexpr std::uint32_t kStubVa = 0x401000;     // .stub: Capcom's code range, the trap
constexpr std::uint32_t kGameVa = 0x5C4000;     // .rdata, .data, .bss
constexpr std::uint32_t kDataVa = 0x5DA000;
constexpr std::uint32_t kPoolVa = 0x93F000;     // .pool: the draw items, below 16 MB
constexpr std::uint32_t kPoolSize = 0x48000;
constexpr std::uint32_t kOwnVa = 0x987000;      // the image's end on POSIX
constexpr std::uint32_t kStackLo = 0x60000, kStackHi = 0x160000;   // a guard page lies under kStackLo
constexpr std::uint32_t kArenaWord = 0x80000000u;   // os/heap.h: [0x80000000, 4 GB) first
constexpr std::uint64_t kArenaBytes = 1ull << 30;
constexpr std::uint32_t kArenaCommit = 16u << 20;
constexpr std::uint32_t kElfWord = 0x10000000;  // where the narrow ELF lay: nothing under (B)

// The code words (docs/based-image-code-words.md): the bind table's top byte and span
// (src/hook/bind.cpp kTops[0], image::kCodeLo..kCodeHi), and the own page after it.
constexpr std::uint32_t kCodeTop = 0x7C000000u;
constexpr std::uint32_t kCodeLo = 0x401000, kCodeHi = 0x5C4000;
constexpr std::uint32_t kOwnPage = 0x1000, kOwnStride = 16;
constexpr std::uint32_t kBuckets = (kCodeHi - kCodeLo) / 16;   // one bound VA per 16 bytes at most (measured)

std::string g_out;
int g_fail = 0;
std::uint64_t g_page = 0x1000;
std::uint8_t* g_base = nullptr;   // the window: word w lies at g_base + w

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
    Say("%-44s %s%s  %s", name, word, kind == Kind::Info ? " (info)" : "", buf);
    if (!ok && kind == Kind::Counted) ++g_fail;
    return ok;
}

unsigned long long U(std::uint64_t v) { return static_cast<unsigned long long>(v); }
unsigned long long U(const void* p) { return static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(p)); }

std::uint64_t Down(std::uint64_t v) { return v & ~(g_page - 1); }
std::uint64_t Up(std::uint64_t v) { return (v + g_page - 1) & ~(g_page - 1); }

// The based image's two conversions.
volatile std::uint8_t* At(std::uint32_t word) { return g_base + word; }
bool WordOf(const volatile void* p, std::uint32_t* word) {
    const std::uint64_t d = reinterpret_cast<std::uintptr_t>(p) - reinterpret_cast<std::uintptr_t>(g_base);
    if (d >= k4G) return false;   // also catches p below the base: the difference wraps
    *word = static_cast<std::uint32_t>(d);
    return true;
}

// ---- the window ---------------------------------------------------------------------------------

#if defined(MAP_NORESERVE)
constexpr int kNoReserve = MAP_NORESERVE;
#else
constexpr int kNoReserve = 0;
#endif

// 8 GB at `hint` with no access, trimmed to the 4 GB inside it that starts on a 4 GB
// boundary. Null when the system refuses the 8 GB.
std::uint8_t* ReserveAt(std::uint64_t hint) {
    const std::uint64_t bytes = 2 * k4G;
    void* p = mmap(reinterpret_cast<void*>(hint), bytes, PROT_NONE, MAP_PRIVATE | MAP_ANON | kNoReserve, -1, 0);
    if (p == MAP_FAILED) return nullptr;
    const std::uint64_t lo = reinterpret_cast<std::uintptr_t>(p);
    const std::uint64_t base = (lo + k4G - 1) & ~(k4G - 1);
    if (base > lo) munmap(p, base - lo);
    if (lo + bytes > base + k4G) munmap(reinterpret_cast<void*>(base + k4G), lo + bytes - (base + k4G));
    return reinterpret_cast<std::uint8_t*>(base);
}

bool ReserveWindow() {
    Say("-- the window: 4 GB, no access, on a 4 GB boundary");
    const std::uint64_t hints[] = {0x200000000000ull, 0x4000000000ull, k4G, 0};
    std::uint8_t* low = nullptr;   // a window that landed below 4 GB, kept if nothing lands above
    for (const std::uint64_t hint : hints) {
        std::uint8_t* w = ReserveAt(hint);
        if (!w) {
            Say("  hint 0x%llx: refused (%s)", U(hint), std::strerror(errno));
            continue;
        }
        Say("  hint 0x%llx: landed at 0x%llx", U(hint), U(w));
        if (reinterpret_cast<std::uintptr_t>(w) >= k4G) {
            g_base = w;
            break;
        }
        if (!low) low = w;
        else munmap(w, k4G);
    }
    if (g_base && low) munmap(low, k4G);
    if (!g_base) g_base = low;
    const std::uint64_t b = reinterpret_cast<std::uintptr_t>(g_base);
    Report(Kind::Counted, "window reserved", g_base != nullptr, "base 0x%llx .. 0x%llx", U(b), U(b + k4G));
    if (!g_base) return false;
    Report(Kind::Info, "  above 4 GB", b >= k4G, "%s", b >= k4G ? "nothing of the window lies below 4 GB" : "the window overlaps the low 4 GB");
    Report(Kind::Info, "  on a 4 GB boundary", (b & (k4G - 1)) == 0, "so address - base is the address's low 32 bits");
    return true;
}

// Make words lo..hi of the window `prot`, rounded out to whole pages; says the rounding.
bool Open(std::uint32_t lo, std::uint32_t hi, int prot, const char* what) {
    const std::uint64_t a = Down(lo), z = Up(hi);
    if (a != lo || z != hi)
        Say("    %s: 0x%X..0x%X rounded to the page size 0x%llX: 0x%llX..0x%llX", what, lo, hi, U(g_page), U(a), U(z));
    if (mprotect(const_cast<std::uint8_t*>(At(0)) + a, z - a, prot) != 0) {
        Say("    %s: mprotect failed: %s", what, std::strerror(errno));
        return false;
    }
    return true;
}

// Every 4 KB step of words lo..hi written through base + word and read back.
bool WriteRead(std::uint32_t lo, std::uint32_t hi, std::uint8_t salt) {
    for (std::uint64_t w = lo; w < hi; w += 0x1000) *At(static_cast<std::uint32_t>(w)) = static_cast<std::uint8_t>((w >> 12) ^ salt);
    bool same = true;
    for (std::uint64_t w = lo; w < hi; w += 0x1000) same &= *At(static_cast<std::uint32_t>(w)) == static_cast<std::uint8_t>((w >> 12) ^ salt);
    return same;
}

// ---- faults -------------------------------------------------------------------------------------

sigjmp_buf g_jump;
volatile sig_atomic_t g_armed = 0;
void* volatile g_fault_at = nullptr;
volatile int g_fault_sig = 0;

void OnFault(int sig, siginfo_t* info, void*) {
    if (!g_armed) {
        // Not ours to catch: let the fault happen again with the system's handler.
        signal(sig, SIG_DFL);
        return;
    }
    g_armed = 0;
    g_fault_sig = sig;
    g_fault_at = info->si_addr;
    siglongjmp(g_jump, 1);
}

// Whether a read (or a write) at the word faults. On a fault, *where is the address the
// signal named and *sig the signal.
bool Faults(std::uint32_t word, bool write, void** where, int* sig) {
    struct sigaction sa {}, old_segv {}, old_bus {};
    sa.sa_sigaction = OnFault;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, &old_segv);
    sigaction(SIGBUS, &sa, &old_bus);
    bool faulted = false;
    g_fault_at = nullptr;
    g_fault_sig = 0;
    if (sigsetjmp(g_jump, 1) == 0) {
        g_armed = 1;
        volatile std::uint8_t* p = At(word);
        if (write) *p = 0x5A;
        else (void)*p;
        g_armed = 0;
    } else {
        faulted = true;
    }
    sigaction(SIGSEGV, &old_segv, nullptr);
    sigaction(SIGBUS, &old_bus, nullptr);
    *where = g_fault_at;
    *sig = g_fault_sig;
    return faulted;
}

// ---- the stack ----------------------------------------------------------------------------------

volatile int g_on_stack_ok;
volatile std::uint32_t g_on_stack_word;
extern "C" __attribute__((noinline)) void OnWindowStack() {
    volatile char probe = 1;
    std::uint32_t w = 0;
    g_on_stack_ok = WordOf(&probe, &w) && w >= kStackLo && w < kStackHi ? 1 : 0;
    g_on_stack_word = w;
}

// The task switch under (B): the saved stack pointer is a 32-bit word in a task record;
// the switch loads base + word into the stack pointer, calls, and comes back.
bool RunOnStack(std::uint32_t saved_word) {
    g_on_stack_ok = 0;
    const std::uint64_t sp = reinterpret_cast<std::uintptr_t>(g_base) + (saved_word & ~15u);
    void (*fn)() = &OnWindowStack;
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
#error "window_probe: no stack switch for this processor"
#endif
    return g_on_stack_ok == 1;
}

// ---- code words ---------------------------------------------------------------------------------

extern "C" __attribute__((noinline)) int OurFunction(int x) { return x + 42; }
extern "C" __attribute__((noinline)) int OurStandIn(int x) { return x * 2; }

// The design's lookup in miniature (docs/based-image-code-words.md 3): the rows, a
// bucket table over the code range by 16 bytes (row + 1, 0 for none), and the own page.
struct Row {
    std::uint32_t va;
    int (*fn)(int);
};
constexpr std::uint32_t kBoundVa = 0x4976D0;   // a VA symbols.toml binds (Msg_OpenScript); a constant only
const Row kRows[] = {{kBoundVa, &OurFunction}};
std::uint16_t g_bucket[kBuckets];
int (*g_own[kOwnPage / kOwnStride])(int) = {&OurStandIn};

int (*CodeTarget(std::uint32_t word))(int) {
    const std::uint32_t off = word - (kCodeTop | kCodeLo);
    if (off < kCodeHi - kCodeLo) {
        const unsigned row = g_bucket[off >> 4];
        if (row && kRows[row - 1].va == (word & 0xFFFFFFu)) return kRows[row - 1].fn;
        return nullptr;
    }
    const std::uint32_t own = off - (kCodeHi - kCodeLo);
    if (own < kOwnPage && own % kOwnStride == 0) return g_own[own / kOwnStride];
    return nullptr;
}

void CodeWords() {
    Say("-- code words: tokens with no memory behind them");
    for (unsigned i = 0; i < sizeof kRows / sizeof kRows[0]; ++i) g_bucket[(kRows[i].va - kCodeLo) >> 4] = static_cast<std::uint16_t>(i + 1);
    const std::uint32_t token = kCodeTop | kBoundVa;
    std::memcpy(const_cast<std::uint8_t*>(At(kDataVa)), &token, 4);   // a .data cell the game holds a handler in
    std::uint32_t read = 0;
    std::memcpy(&read, const_cast<const std::uint8_t*>(At(kDataVa)), 4);
    Report(Kind::Info, "  the word's low byte is the VA's", (read & 0xFF) == (kBoundVa & 0xFF), "0x%02X (Capcom's logic reads bytes of code words)",
           read & 0xFF);
    int (*fn)(int) = CodeTarget(read);
    const int v = fn ? fn(1) : -1;
    Report(Kind::Counted, "a code token called through the lookup", v == 43, "word 0x%08X -> %p, returned %d", read, reinterpret_cast<void*>(fn), v);
    const std::uint32_t own_token = kCodeTop | kCodeHi;   // the own page's first entry
    std::memcpy(const_cast<std::uint8_t*>(At(kDataVa + 4)), &own_token, 4);
    std::memcpy(&read, const_cast<const std::uint8_t*>(At(kDataVa + 4)), 4);
    fn = CodeTarget(read);
    const int w = fn ? fn(21) : -1;
    Report(Kind::Counted, "an own-page token called through the lookup", w == 42, "word 0x%08X -> %p, returned %d", read, reinterpret_cast<void*>(fn),
           w);
    Report(Kind::Counted, "a data word is no code word", CodeTarget(kDataVa) == nullptr && CodeTarget(token + 1) == nullptr &&
                                                            CodeTarget(own_token + 4) == nullptr,
           "0x%08X, a token + 1 and an own token + 4 look up as nothing", kDataVa);
    Say("  the bucket table: %u buckets, %u bytes (16-bit row indices)", kBuckets, static_cast<unsigned>(sizeof g_bucket));

    // What a lookup costs against a direct call, on this machine (info; not the game's).
    volatile std::uint32_t src = token;
    volatile int sink = 0;
    constexpr int kN = 10000000;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kN; ++i) sink = sink + CodeTarget(src)(i);
    auto t1 = std::chrono::steady_clock::now();
    int (*volatile direct)(int) = &OurFunction;
    for (int i = 0; i < kN; ++i) sink = sink + direct(i);
    auto t2 = std::chrono::steady_clock::now();
    const double looked = std::chrono::duration<double, std::nano>(t1 - t0).count() / kN;
    const double plain = std::chrono::duration<double, std::nano>(t2 - t1).count() / kN;
    Say("  a call through the lookup %.2f ns, a call through a pointer %.2f ns (%d calls each; -O as built)", looked, plain, kN);
}

// ---- the map ------------------------------------------------------------------------------------

void SayMapInWindow() {
    const std::uint64_t lo = reinterpret_cast<std::uintptr_t>(g_base), hi = lo + k4G;
    int n = 0;
#if defined(__APPLE__)
    mach_vm_address_t addr = lo;
    for (;;) {
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        if (mach_vm_region(mach_task_self(), &addr, &size, VM_REGION_BASIC_INFO_64, reinterpret_cast<vm_region_info_t>(&info), &count,
                           &object) != KERN_SUCCESS)
            break;
        if (addr >= hi) break;
        if (n++ < 16)
            Say("  word 0x%09llx..0x%09llx  prot %c%c%c", U(addr - lo), U(addr + size - lo), info.protection & VM_PROT_READ ? 'r' : '-',
                info.protection & VM_PROT_WRITE ? 'w' : '-', info.protection & VM_PROT_EXECUTE ? 'x' : '-');
        addr += size;
    }
#else
    FILE* f = std::fopen("/proc/self/maps", "r");
    if (!f) {
        Say("  the system gives no list of this process's memory");
        return;
    }
    char line[512];
    while (std::fgets(line, sizeof line, f)) {
        unsigned long long a = 0, z = 0;
        char perms[8] = "";
        if (std::sscanf(line, "%llx-%llx %7s", &a, &z, perms) < 3) continue;
        if (z <= lo || a >= hi) continue;
        if (n++ < 16) Say("  word 0x%09llx..0x%09llx  %s", U(a < lo ? 0 : a - lo), U((z > hi ? hi : z) - lo), perms);
    }
    std::fclose(f);
#endif
    if (n > 16) Say("  and %d more", n - 16);
    Say("  %d ranges inside the window", n);
}

// ---- the run ------------------------------------------------------------------------------------

std::string Run() {
    g_out.clear();
    g_fail = 0;
    g_base = nullptr;
    g_page = static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE));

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
    Say("window_probe: %s, %s, %s", sys, cpu, form);
    Say("page size                0x%llX", U(g_page));
#if defined(__APPLE__)
    {
        int translated = 0;
        std::size_t n = sizeof translated;
        if (sysctlbyname("sysctl.proc_translated", &translated, &n, nullptr, 0) != 0) translated = 0;
        char ver[64] = "?";
        std::size_t vn = sizeof ver;
        sysctlbyname("kern.osproductversion", ver, &vn, nullptr, 0);
        Say("macOS %s, translated (Rosetta) %s", ver, translated ? "yes" : "no");
    }
#endif
    {
        char on_stack;
        void* m = std::malloc(1u << 20);
        Say("this code %p, its stack %p, malloc(1 MB) %p", reinterpret_cast<void*>(&OurFunction), static_cast<void*>(&on_stack), m);
        std::free(m);
    }

    if (!ReserveWindow()) {
        Say("result: FAIL (%d counted lines failed; no window, so no other case ran)", g_fail);
        return g_out;
    }

    // ---- the image
    Say("-- the image at word 0x%X (base + 0x%X = %p)", kImageBase, kImageBase, const_cast<std::uint8_t*>(At(kImageBase)));
    {
        bool ok = Open(kImageBase, kStubVa, PROT_READ | PROT_WRITE, "the header page");
        ok = Open(kGameVa, kOwnVa, PROT_READ | PROT_WRITE, ".game and .pool") && ok;
        if (g_page > kStubVa - kImageBase)
            Say("    note: with pages of 0x%llX the header's page holds .stub's first 0x%llX bytes: those words of the trap read, not fault",
                U(g_page), U(Up(kStubVa) - kStubVa));
        const bool rw = ok && WriteRead(kImageBase, kStubVa, 0x11) && WriteRead(kGameVa, kOwnVa, 0x22);
        Report(Kind::Counted, "image: mapped, written and read", rw, "words 0x%X..0x%X and 0x%X..0x%X, every 4 KB", kImageBase, kStubVa, kGameVa,
               kOwnVa);
    }

    // ---- the pool: 24-bit links
    {
        // Packets 0x40 bytes apart in .pool, each word 0 = (length << 24) | next's word & 0xFFFFFF,
        // the last link 0xFFFFFF; walked from the first through base + link.
        constexpr unsigned kPackets = 64;
        for (unsigned i = 0; i < kPackets; ++i) {
            const std::uint32_t at = kPoolVa + i * 0x40;
            const std::uint32_t next = i + 1 < kPackets ? (kPoolVa + (i + 1) * 0x40) : 0xFFFFFFu;
            const std::uint32_t link = (3u << 24) | (next & 0xFFFFFFu);
            std::memcpy(const_cast<std::uint8_t*>(At(at)), &link, 4);
            std::memcpy(const_cast<std::uint8_t*>(At(at + 4)), &i, 4);
        }
        unsigned seen = 0;
        bool order = true;
        std::uint32_t at = kPoolVa;
        while (seen <= kPackets) {
            std::uint32_t link = 0, idx = 0;
            std::memcpy(&link, const_cast<const std::uint8_t*>(At(at)), 4);
            std::memcpy(&idx, const_cast<const std::uint8_t*>(At(at + 4)), 4);
            order &= idx == seen;
            ++seen;
            if ((link & 0xFFFFFFu) == 0xFFFFFFu) break;
            at = link & 0xFFFFFFu;
        }
        Report(Kind::Counted, "pool: 24-bit links walked through base", order && seen == kPackets, "%u packets from word 0x%X, .pool 0x%X..0x%X",
               seen, kPoolVa, kPoolVa, kPoolVa + kPoolSize);
    }

    // ---- the stack
    Say("-- the stack at words 0x%X..0x%X, a guard page under it", kStackLo, kStackHi);
    {
        const bool ok = Open(kStackLo, kStackHi, PROT_READ | PROT_WRITE, "the stack") && WriteRead(kStackLo, kStackHi, 0x33);
        Report(Kind::Info, "  mapped, written and read", ok, "");
        const bool sw = ok && RunOnStack(kStackHi - 0x100);
        Report(Kind::Counted, "stack: sp = base + word, a call on it", sw, "the callee's local at word 0x%X", static_cast<unsigned>(g_on_stack_word));
    }

    // ---- the arena
    Say("-- the arena: 1 GB at word 0x%X, 16 MB of it read-write", kArenaWord);
    {
        // Already reserved with no access as part of the window; the commit is a protection change.
        const bool ok = Open(kArenaWord, kArenaWord + kArenaCommit, PROT_READ | PROT_WRITE, "the arena's first 16 MB") &&
                        WriteRead(kArenaWord, kArenaWord + kArenaCommit, 0x44);
        Report(Kind::Counted, "arena: committed, written and read", ok, "words 0x%X..0x%X of 0x%X..0x%llX", kArenaWord, kArenaWord + kArenaCommit,
               kArenaWord, U(kArenaWord + kArenaBytes));
    }

    CodeWords();

    // ---- faults
    Say("-- words outside the mapped ranges: each must fault");
    {
        const struct {
            const char* what;
            std::uint32_t word;
            bool write;
        } cases[] = {
            {"the null word", 0, false},
            {"the stack's guard", kStackLo - 4, false},
            {".stub, the trap (its first whole page)", static_cast<std::uint32_t>(Up(kStubVa)), false},
            {".stub, a write", 0x497740, true},
            {"0x10000000, the narrow ELF's place", kElfWord, false},
            {"a code token read as data", kCodeTop | kBoundVa, false},
            {"an own-page token written as data", kCodeTop | kCodeHi, true},
            {"the arena past its commit", kArenaWord + kArenaCommit, false},
            {"the window's last word", 0xFFFFFFFCu, false},
        };
        bool all = true;
        for (const auto& c : cases) {
            void* where = nullptr;
            int sig = 0;
            const bool f = Faults(c.word, c.write, &where, &sig);
            std::uint32_t w = 0;
            const bool named = f && WordOf(where, &w);
            char name[96];
            std::snprintf(name, sizeof name, "  %s %s 0x%08X", c.write ? "write" : "read ", "word", c.word);
            Report(Kind::Info, name, f, "%s%s%s, the signal names %s", c.what, f ? ": " : ": no fault", f ? (sig == SIGBUS ? "SIGBUS" : "SIGSEGV") : "",
                   named ? (w == c.word ? "this word" : "another word of the window") : (f ? "an address outside the window" : "-"));
            all &= f;
        }
        Report(Kind::Counted, "every unmapped word faults, and is caught", all, "%u cases", static_cast<unsigned>(sizeof cases / sizeof cases[0]));
    }

    // ---- narrowing
    Say("-- an address becomes a word: address - base");
    {
        std::uint32_t w = 0;
        const bool in = WordOf(At(kDataVa + 0x123), &w) && w == kDataVa + 0x123;
        Report(Kind::Counted, "an address in the window narrows to its word", in, "0x%08X", w);
        void* m = std::malloc(64);
        const bool code_out = !WordOf(reinterpret_cast<void*>(&OurFunction), &w);
        const bool heap_out = !WordOf(m, &w);
        std::free(m);
        Report(Kind::Info, "  this code lies outside the window", code_out, "%s", code_out ? "a word cannot hold it: code words are tokens" : "it lies inside");
        Report(Kind::Info, "  malloc's block lies outside the window", heap_out, "%s", heap_out ? "the game's heap is the arena" : "it lies inside");
    }

    Say("-- the system's map inside the window after the cases");
    SayMapInWindow();

    munmap(g_base, k4G);
    Say("result: %s (%d counted lines failed)", g_fail ? "FAIL" : "ok", g_fail);
    return g_out;
}

}  // namespace

#if defined(BOF3X_PROBE_JNI)
extern "C" JNIEXPORT jstring JNICALL Java_org_bof3x_probe_ProbeActivity_runWindow(JNIEnv* env, jobject) {
    return env->NewStringUTF(Run().c_str());
}
#else
int main() {
    std::fputs(Run().c_str(), stdout);
    return 0;   // the answers are the text; "result:" says which counted lines failed
}
#endif
