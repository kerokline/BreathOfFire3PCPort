// Signals, pages and contexts on the system it runs on (docs/macos-round.md,
// wave M0, unit M0-c; seams 8, 9, 12 and 14). Written for macOS on Apple
// silicon; it builds on Linux too, for the contrast.
//
// It prints the numbers the census (tools/mac_census.py) marked "from
// memory": the signal numbers and SI_USER, PIPE_BUF, MINSIGSTKSZ, the page
// size; whether uc_mcontext is a pointer; then each kind of bad access, the
// signal it raises, its si_code and si_addr, and whether the handler's pc is
// the faulting instruction. Then mprotect's rounding on a page bigger than
// 4 KB, whether getcontext / makecontext / swapcontext still work, and
// whether the file system tells `DAT` from `dat`.
//
//   c++ -std=c++20 -O1 tools/platform_probe/signal_probe.cpp -o signal_probe && ./signal_probe
//
// No game data, no game code. Each answer is a line; it ends 0.
#define _XOPEN_SOURCE 700   // ucontext's calls on macOS
#define _DARWIN_C_SOURCE
#include <fcntl.h>
#include <limits.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <type_traits>

namespace {

sigjmp_buf g_back;
volatile int g_sig;
volatile int g_code;
void* volatile g_addr;
volatile std::uintptr_t g_pc;

std::uintptr_t ContextPc(void* uc_) {
    ucontext_t* uc = static_cast<ucontext_t*>(uc_);
#if defined(__APPLE__) && defined(__aarch64__)
    return uc->uc_mcontext->__ss.__pc;
#elif defined(__APPLE__) && defined(__x86_64__)
    return uc->uc_mcontext->__ss.__rip;
#elif defined(__linux__) && defined(__aarch64__)
    return uc->uc_mcontext.pc;
#elif defined(__linux__) && defined(__x86_64__)
    return uc->uc_mcontext.gregs[REG_RIP];
#else
    (void)uc;
    return 0;
#endif
}

void Handler(int sig, siginfo_t* si, void* uc) {
    g_sig = sig;
    g_code = si->si_code;
    g_addr = si->si_addr;
    g_pc = ContextPc(uc);
    siglongjmp(g_back, 1);
}

const char* Name(int sig) {
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
    case SIGBUS: return "SIGBUS";
    case SIGILL: return "SIGILL";
    case SIGTRAP: return "SIGTRAP";
    case SIGFPE: return "SIGFPE";
    case SIGABRT: return "SIGABRT";
    }
    return "?";
}

__attribute__((noinline)) int ReadAt(volatile const int* p) { return *p; }
__attribute__((noinline)) void WriteAt(volatile int* p) { *p = 1; }

template <class F> void Case(const char* what, const void* expect_addr, F f) {
    g_sig = 0;
    g_pc = 0;
    if (sigsetjmp(g_back, 1) == 0) {
        f();
        std::printf("%-44s no signal\n", what);
    } else {
        std::printf("%-44s %-7s (%2d) si_code %-6d si_addr %p%s pc 0x%llx\n", what, Name(g_sig), g_sig, g_code, g_addr,
                    expect_addr ? (g_addr == expect_addr ? " (the address)" : " (NOT the address)") : "",
                    static_cast<unsigned long long>(g_pc));
    }
    std::fflush(stdout);
}

ucontext_t g_main_ctx, g_co_ctx;
volatile int g_co_ran;
void Coroutine() {
    g_co_ran = 1;
    swapcontext(&g_co_ctx, &g_main_ctx);
}

}  // namespace

int main() {
    std::printf("== numbers\n");
    std::printf("SIGSEGV %d, SIGBUS %d, SIGILL %d, SIGTRAP %d, SIGFPE %d, SIGABRT %d, SIGSYS %d\n", SIGSEGV, SIGBUS, SIGILL,
                SIGTRAP, SIGFPE, SIGABRT, SIGSYS);
#ifdef SIGEMT
    std::printf("SIGEMT %d\n", SIGEMT);
#endif
    std::printf("SI_USER 0x%x, SI_QUEUE 0x%x", SI_USER, SI_QUEUE);
#ifdef SI_KERNEL
    std::printf(", SI_KERNEL 0x%x", SI_KERNEL);
#else
    std::printf(", no SI_KERNEL");
#endif
    std::printf("; SEGV_MAPERR %d, SEGV_ACCERR %d, BUS_ADRALN %d, BUS_ADRERR %d, BUS_OBJERR %d\n", SEGV_MAPERR,
                SEGV_ACCERR, BUS_ADRALN, BUS_ADRERR, BUS_OBJERR);
    std::printf("PIPE_BUF %d, MINSIGSTKSZ %ld, SIGSTKSZ %ld, sysconf(_SC_PAGESIZE) %ld, getpagesize() %d\n", PIPE_BUF,
                static_cast<long>(MINSIGSTKSZ), static_cast<long>(SIGSTKSZ), sysconf(_SC_PAGESIZE), getpagesize());
    std::printf("ucontext_t %zu bytes; uc_mcontext is %s (%zu bytes)\n", sizeof(ucontext_t),
                std::is_pointer_v<decltype(ucontext_t::uc_mcontext)> ? "a pointer" : "held by value",
                sizeof(ucontext_t::uc_mcontext));

    static char alt[1 << 16];
    stack_t ss = {};
    ss.ss_sp = alt;
    ss.ss_size = sizeof alt;
    sigaltstack(&ss, nullptr);
    struct sigaction sa = {};
    sa.sa_sigaction = Handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGFPE, SIGUSR1}) sigaction(s, &sa, nullptr);

    std::printf("== bad accesses\n");
    const long page = sysconf(_SC_PAGESIZE);
    Case("read 0x1000 (low, under 4 GB)", reinterpret_cast<void*>(0x1000), [] { ReadAt(reinterpret_cast<int*>(0x1000)); });
    Case("read 0x7fff0000 (under 4 GB)", reinterpret_cast<void*>(0x7fff0000),
         [] { ReadAt(reinterpret_cast<int*>(0x7fff0000)); });
    Case("write 0xfffff000 (under 4 GB)", reinterpret_cast<void*>(0xfffff000),
         [] { WriteAt(reinterpret_cast<int*>(0xfffff000)); });
    Case("read 0x300000000000 (high, unmapped)", reinterpret_cast<void*>(0x300000000000ull),
         [] { ReadAt(reinterpret_cast<int*>(0x300000000000ull)); });
    void* none = mmap(nullptr, page * 4, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    Case("read a PROT_NONE page", none, [&] { ReadAt(static_cast<int*>(none)); });
    void* ro = mmap(nullptr, page * 4, PROT_READ, MAP_PRIVATE | MAP_ANON, -1, 0);
    Case("write a PROT_READ page", ro, [&] { WriteAt(static_cast<int*>(ro)); });
    void* rw = mmap(nullptr, page * 4, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    std::memset(rw, 0, 16);
    Case("call into a read-write page (no exec)", rw, [&] { reinterpret_cast<void (*)()>(rw)(); });
    Case("__builtin_trap", nullptr, [] { __builtin_trap(); });
    Case("raise(SIGSEGV) (sent, not a fault)", nullptr, [] { raise(SIGSEGV); });
    Case("kill(self, SIGUSR1)", nullptr, [] { kill(getpid(), SIGUSR1); });
    {   // a file mapped past its end: the classic SIGBUS
        char path[] = "/tmp/sigprobe_XXXXXX";
        const int fd = mkstemp(path);
        if (fd >= 0 && write(fd, "x", 1) == 1) {
            void* m = mmap(nullptr, page * 2, PROT_READ, MAP_PRIVATE, fd, 0);
            const char* past = static_cast<const char*>(m) + page;
            Case("read a mapped file past its end's page", past, [&] { ReadAt(reinterpret_cast<const int*>(past)); });
            munmap(m, page * 2);
        }
        if (fd >= 0) close(fd);
        unlink(path);
    }

    std::printf("== mprotect on page %ld\n", page);
    char* base = static_cast<char*>(mmap(nullptr, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0));
    base = reinterpret_cast<char*>((reinterpret_cast<std::uintptr_t>(base) + page - 1) & ~static_cast<std::uintptr_t>(page - 1));
    int r = mprotect(base, 0x1000, PROT_READ);
    std::printf("mprotect(page start, 0x1000, READ): %d %s\n", r, r ? std::strerror(errno) : "");
    Case("  then write at +0x1000 (inside the same page)", base + 0x1000, [&] { WriteAt(reinterpret_cast<int*>(base + 0x1000)); });
    mprotect(base, page, PROT_READ | PROT_WRITE);
    r = mprotect(base + 0x1000, 0x1000, PROT_READ);
    std::printf("mprotect(page start + 0x1000, 0x1000, READ), not page-aligned: %d %s\n", r, r ? std::strerror(errno) : "");
    r = mprotect(base + 2 * page, page + 1, PROT_READ);
    std::printf("mprotect(page aligned, one page + 1 byte, READ): %d %s\n", r, r ? std::strerror(errno) : "");
    Case("  then write at the next page's start + 0x1000", base + 3 * page + 0x1000,
         [&] { WriteAt(reinterpret_cast<int*>(base + 3 * page + 0x1000)); });
    void* hint = mmap(base + 0x1000, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
    std::printf("mmap(MAP_FIXED at page start + 0x1000, 0x1000): %p %s\n", hint,
                hint == MAP_FAILED ? std::strerror(errno) : "");

    std::printf("== ucontext\n");
    static char co_stack[1 << 16];
    if (getcontext(&g_co_ctx) != 0) {
        std::printf("getcontext: %s\n", std::strerror(errno));
    } else {
        g_co_ctx.uc_stack.ss_sp = co_stack;
        g_co_ctx.uc_stack.ss_size = sizeof co_stack;
        g_co_ctx.uc_link = nullptr;
        makecontext(&g_co_ctx, Coroutine, 0);
        const int sw = swapcontext(&g_main_ctx, &g_co_ctx);
        std::printf("getcontext ok, makecontext, swapcontext %d: the coroutine %s and came back\n", sw,
                    g_co_ran ? "ran" : "did NOT run");
    }

    std::printf("== the file system\n");
    char dir[] = "./caseprobe_XXXXXX";
    if (mkdtemp(dir)) {
        char upper[64], lower[64];
        std::snprintf(upper, sizeof upper, "%s/DAT", dir);
        std::snprintf(lower, sizeof lower, "%s/dat", dir);
        mkdir(upper, 0755);
        struct stat st;
        std::printf("made %s; stat(%s): %s\n", upper, lower,
                    stat(lower, &st) == 0 ? "found (case-insensitive)" : "not found (case-sensitive)");
        rmdir(upper);
        rmdir(dir);
    }
    return 0;
}
