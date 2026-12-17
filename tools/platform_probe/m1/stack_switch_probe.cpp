// The own switch on the system it runs on (docs/macos-round.md, wave M1, unit
// M1-a; seam 9): does anything of the system check the stack pointer against
// the thread's own stack when code runs on a stack of ours? It runs the
// game's own bodies - src/os/posix/own_stack.cpp and placed.cpp, linked in -
// and on each stack asks the system's services that might: the C library
// (printf, malloc), a C++ throw caught on the stack (the unwinder), a frame
// bigger than a page (the compiler's stack probe, ___chkstk_darwin on a Mac),
// backtrace(), the thread's own idea of its stack and of being the main
// thread, a signal handler on the stack and one on the alternate stack, and
// an overrun into the guard page (in a child), with the signal it raises.
// Written for macOS on Apple silicon; it builds on Linux too, for the
// contrast (there with -DBOF3_OS_OWN_SWITCH=1 -DBOF3_OS_PLACED_SWITCH=1, so
// the same bodies run).
//
//   c++ -std=c++20 -O1 -I src tools/platform_probe/m1/stack_switch_probe.cpp \
//       src/os/posix/own_stack.cpp src/os/posix/placed.cpp -o stack_switch_probe && ./stack_switch_probe
//
// No game data, no game code but those two files. Each answer is a line; it
// ends 0 when every counted line passes.
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <string>

#include "os/own_stack.h"
#include "os/placed.h"
#include "os/posix/own_stack_range.h"

namespace {

int g_failed = 0;

void Line(bool counted, bool ok, const char* what, const std::string& detail) {
    std::printf("%-58s %s  %s\n", what, counted ? (ok ? "ok" : "FAILED") : "(info)", detail.c_str());
    std::fflush(stdout);
    if (counted && !ok) ++g_failed;
}

std::string Fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));
std::string Fmt(const char* f, ...) {
    char b[512];
    va_list a;
    va_start(a, f);
    std::vsnprintf(b, sizeof b, f, a);
    va_end(a);
    return b;
}

char* Sp() { return static_cast<char*>(__builtin_frame_address(0)); }

// The thread's own stack as the system keeps it.
void ThreadStack(char** lo, char** hi) {
#if defined(__APPLE__)
    pthread_t self = pthread_self();
    *hi = static_cast<char*>(pthread_get_stackaddr_np(self));
    *lo = *hi - pthread_get_stacksize_np(self);
#else
    pthread_attr_t a;
    void* at = nullptr;
    std::size_t size = 0;
    pthread_getattr_np(pthread_self(), &a);
    pthread_attr_getstack(&a, &at, &size);
    pthread_attr_destroy(&a);
    *lo = static_cast<char*>(at);
    *hi = *lo + size;
#endif
}

bool MainThread() {
#if defined(__APPLE__)
    return pthread_main_np() == 1;
#else
    return getpid() == gettid();
#endif
}

__attribute__((noinline)) void Thrower(int depth) {
    if (depth == 0) throw std::runtime_error("thrown on the stack");
    Thrower(depth - 1);
    __asm__ volatile("");
}

__attribute__((noinline)) unsigned BigFrame() {
    volatile unsigned char buf[96 * 1024];   // past a 16 KB page several times: the compiler's stack probe
    for (std::size_t i = 0; i < sizeof buf; i += 4096) buf[i] = static_cast<unsigned char>(i / 4096);
    unsigned sum = 0;
    for (std::size_t i = 0; i < sizeof buf; i += 4096) sum += buf[i];
    return sum;
}

volatile sig_atomic_t g_sig_on;   // 1: the handler's frame lay in the range asked, 2: outside
char* volatile g_sig_lo;
char* volatile g_sig_hi;
void OnUsr(int) {
    char* const sp = Sp();
    g_sig_on = (sp >= g_sig_lo && sp < g_sig_hi) ? 1 : 2;
}

// What each stack is asked. `name` says which; [lo, hi) is the stack.
void Ask(const char* name, char* lo, char* hi, bool ours = true) {
    char* const sp = Sp();
    Line(true, sp >= lo && sp < hi, Fmt("%s: the frame lies on it", name).c_str(),
         Fmt("sp %p in %p..%p", static_cast<void*>(sp), static_cast<void*>(lo), static_cast<void*>(hi)));

    bof3::os::StackRange r{};
    const bool switched = bof3::os::SwitchedStack(&r) || bof3::os::PlacedStack(&r);
    if (ours)
        Line(true, switched && r.limit == lo && r.base == hi, Fmt("%s: SwitchedStack / PlacedStack answer it", name).c_str(),
         switched ? Fmt("%p..%p", r.limit, r.base) : std::string("no answer"));

    void* const m = std::malloc(1 << 20);
    char text[64];
    const int n = std::snprintf(text, sizeof text, "%d %.3f %s", 42, 1.5, "words");
    Line(true, m && n == 14, Fmt("%s: malloc and snprintf", name).c_str(), text);
    std::free(m);

    bool caught = false;
    try {
        Thrower(4);
    } catch (const std::exception& e) {
        caught = std::strcmp(e.what(), "thrown on the stack") == 0;
    }
    Line(true, caught, Fmt("%s: a C++ throw 4 frames deep, caught there", name).c_str(), caught ? "caught" : "NOT caught");

    const unsigned big = BigFrame();
    Line(true, true, Fmt("%s: a 96 KB frame touched page by page", name).c_str(), Fmt("sum %u", big));

    void* frames[64];
    const int depth = backtrace(frames, 64);
    Line(false, true, Fmt("%s: backtrace()", name).c_str(), Fmt("%d frames", depth));

    char *tlo, *thi;
    ThreadStack(&tlo, &thi);
    Line(false, true, Fmt("%s: the thread's own stack, as the system gives it", name).c_str(),
         Fmt("%p..%p (sp %s it)", static_cast<void*>(tlo), static_cast<void*>(thi), sp >= tlo && sp < thi ? "inside" : "outside"));
    Line(true, MainThread(), Fmt("%s: still the main thread", name).c_str(), MainThread() ? "yes" : "no");

    // A signal with no alternate stack: its frame on this stack.
    struct sigaction sa{};
    sa.sa_handler = &OnUsr;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR1, &sa, nullptr);
    g_sig_on = 0;
    g_sig_lo = lo;
    g_sig_hi = hi;
    raise(SIGUSR1);
    Line(true, g_sig_on == 1, Fmt("%s: a signal's handler, no alternate stack", name).c_str(),
         g_sig_on == 1 ? "ran on this stack" : g_sig_on == 2 ? "ran OFF this stack" : "did NOT run");
}

// The alternate stack, as the crash catcher sets one (64 KB).
char* g_alt;
constexpr std::size_t kAlt = 64 * 1024;
void AskAlternate(const char* name) {
    struct sigaction sa{};
    sa.sa_handler = &OnUsr;
    sa.sa_flags = SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR1, &sa, nullptr);
    g_sig_on = 0;
    g_sig_lo = g_alt;
    g_sig_hi = g_alt + kAlt;
    raise(SIGUSR1);
    Line(true, g_sig_on == 1, Fmt("%s: a signal's handler, SA_ONSTACK", name).c_str(),
         g_sig_on == 1 ? "ran on the alternate stack" : g_sig_on == 2 ? "ran OFF the alternate stack" : "did NOT run");
}

// ---- the own stack ----
bof3::os::OwnStack g_own({0, 512 * 1024, true, false});
char* g_own_lo;
char* g_own_hi;

void OnOwn(void*) {
    bof3::os::StackRange r{};
    bof3::os::SwitchedStack(&r);
    g_own_lo = static_cast<char*>(r.limit);
    g_own_hi = static_cast<char*>(r.base);
    Ask("own stack", g_own_lo, g_own_hi);
    AskAlternate("own stack");
}

// ---- the placed stack (exe_host_posix.cpp's shape: a guard page under it) ----
char* g_pl_lo;
char* g_pl_hi;
void OnOwnFromPlaced(void*) {
    char* const sp = Sp();
    Line(true, sp >= g_own_lo && sp < g_own_hi, "own stack from the placed stack: the frame lies on it", "");
}
void OnPlaced(void*) {
    Ask("placed stack", g_pl_lo, g_pl_hi);
    AskAlternate("placed stack");
    const bof3::os::OwnStackResult r = g_own.Run(&OnOwnFromPlaced, nullptr);
    Line(true, r == bof3::os::OwnStackResult::Done, "own stack run from the placed stack, and back",
         bof3::os::OwnStackFailure(r));
    char* const sp = Sp();
    Line(true, sp >= g_pl_lo && sp < g_pl_hi, "placed stack: back on it after the own stack", "");
}

// ---- the guard, in a child ----
// The child's handler writes one line into a pipe the parent reads: the
// signal, si_code, si_addr, the handler's sp and whether it lies on the
// alternate stack the child had. Then the child ends with 100 + the signal.
int g_guard_pipe = -1;
char* g_child_alt_lo;
char* g_child_alt_hi;
void OnGuard(int sig, siginfo_t* info, void*) {
    char* const sp = Sp();
    char m[200];
    const int n = std::snprintf(m, sizeof m, "handler: signal %d si_code %d si_addr %p, its sp %p (%s)", sig, info->si_code,
                                info->si_addr, static_cast<void*>(sp),
                                sp >= g_child_alt_lo && sp < g_child_alt_hi ? "on the alternate stack" : "NOT on the alternate stack");
    (void)!write(g_guard_pipe, m, static_cast<std::size_t>(n));
    _exit(100 + sig);
}
volatile unsigned g_deep_stop = 0xFFFFFFFFu;   // never reached: the guard ends it
__attribute__((noinline)) unsigned Deep(unsigned n) {
    volatile unsigned char pad[1024];
    pad[0] = static_cast<unsigned char>(n);
    if (n == g_deep_stop) return 0;
    return Deep(n + 1) + pad[0];
}
void OnGuardRun(void*) { std::printf("%u\n", Deep(0)); }

enum class Overrun { PlacedInherited, PlacedAltAgain, ReadGuard };

// One child: `how` says what it does. Returns the signal the handler took
// (0: none), with the wait status, the child's alternate stack as it found it
// after fork and the handler's line in `detail`.
int GuardChild(Overrun how, char* guard_lo, char* guard_hi, std::string* detail) {
    int fds[2];
    if (pipe(fds) != 0) {
        *detail = Fmt("pipe: %s", std::strerror(errno));
        return 0;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child == 0) {
        close(fds[0]);
        g_guard_pipe = fds[1];
        stack_t now{};
        sigaltstack(nullptr, &now);
        char m[160];
        int n = std::snprintf(m, sizeof m, "after fork the alternate stack is %p +0x%zx flags 0x%x; ", now.ss_sp,
                              static_cast<std::size_t>(now.ss_size), static_cast<unsigned>(now.ss_flags));
        (void)!write(g_guard_pipe, m, static_cast<std::size_t>(n));
        g_child_alt_lo = static_cast<char*>(now.ss_sp);
        g_child_alt_hi = g_child_alt_lo + now.ss_size;
        if (how == Overrun::PlacedAltAgain) {
            stack_t ss{};
            ss.ss_sp = std::malloc(kAlt);
            ss.ss_size = kAlt;
            const int e = sigaltstack(&ss, nullptr);
            g_child_alt_lo = static_cast<char*>(ss.ss_sp);
            g_child_alt_hi = g_child_alt_lo + kAlt;
            n = std::snprintf(m, sizeof m, "set again: %p +0x%zx (%s); ", ss.ss_sp, kAlt, e == 0 ? "ok" : std::strerror(errno));
            (void)!write(g_guard_pipe, m, static_cast<std::size_t>(n));
        }
        struct sigaction sa{};
        sa.sa_sigaction = &OnGuard;
        sa.sa_flags = SA_ONSTACK | SA_SIGINFO;
        sigemptyset(&sa.sa_mask);
        for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGABRT}) sigaction(sig, &sa, nullptr);
        if (how == Overrun::ReadGuard) {
            const unsigned char v = *reinterpret_cast<volatile unsigned char*>(guard_hi - 1);
            _exit(v == 0 ? 3 : 4);
        }
        bof3::os::RunOnPlacedStack(guard_hi, g_pl_hi, &OnGuardRun, nullptr);
        _exit(2);
    }
    close(fds[1]);
    int status = 0;
    waitpid(child, &status, 0);
    char text[512] = {};
    std::size_t got = 0;
    for (ssize_t r; got < sizeof text - 1 && (r = read(fds[0], text + got, sizeof text - 1 - got)) > 0;) got += static_cast<std::size_t>(r);
    close(fds[0]);
    *detail = Fmt("status 0x%x: %s; guard %p..%p; %s", static_cast<unsigned>(status),
                  WIFEXITED(status) ? Fmt("exited %d", WEXITSTATUS(status)).c_str()
                  : WIFSIGNALED(status) ? Fmt("killed by signal %d (%s)", WTERMSIG(status), strsignal(WTERMSIG(status))).c_str()
                                        : "neither exited nor killed",
                  static_cast<void*>(guard_lo), static_cast<void*>(guard_hi), got ? text : "(the child wrote nothing)");
    return WIFEXITED(status) && WEXITSTATUS(status) > 100 ? WEXITSTATUS(status) - 100 : 0;
}

}  // namespace

int main() {
    const long page = sysconf(_SC_PAGESIZE);
    std::printf("stack_switch_probe: page %ld bytes\n", page);

    g_alt = static_cast<char*>(std::malloc(kAlt));
    stack_t ss{};
    ss.ss_sp = g_alt;
    ss.ss_size = kAlt;
    sigaltstack(&ss, nullptr);

    char *tlo, *thi;
    ThreadStack(&tlo, &thi);
    Ask("the thread's stack", tlo, thi, false);

    const bof3::os::OwnStackResult r = g_own.Run(&OnOwn, nullptr);
    Line(true, r == bof3::os::OwnStackResult::Done, "own stack: a run and back", bof3::os::OwnStackFailure(r));

    // 1 MB with a guard page under it, as the start-up's window stack.
    const std::size_t bytes = 1 << 20;
    char* const map = static_cast<char*>(mmap(nullptr, bytes + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0));
    if (map == MAP_FAILED || mprotect(map, page, PROT_NONE) != 0) {
        Line(true, false, "placed stack: mapped", std::strerror(errno));
    } else {
        g_pl_lo = map + page;
        g_pl_hi = map + page + bytes;
        const bool ran = bof3::os::RunOnPlacedStack(g_pl_lo, g_pl_hi, &OnPlaced, nullptr);
        Line(true, ran, "placed stack: a run and back", ran ? "" : std::strerror(errno));
#if defined(__APPLE__) || defined(BOF3_OS_PLACED_SWITCH)   // glibc's makecontext body aligns it itself
        Line(true, !bof3::os::RunOnPlacedStack(g_pl_lo + 8, g_pl_hi - 8, &OnPlaced, nullptr) && errno == EINVAL,
             "placed stack: a top not 16-byte aligned refused", "EINVAL");
#endif

        // The overrun: a child recurses on the placed stack into its guard.
        // Three children: a read of the guard from the thread's own stack
        // (the handler and the signal with no switch), the overrun with the
        // alternate stack fork left, and the overrun with it set again in the
        // child. The last is the game's case (no fork after the crash
        // catcher sets its stack), and the one counted.
        std::string d;
        int sig = GuardChild(Overrun::ReadGuard, map, map + page, &d);
        Line(false, true, "guard: a read of it from the thread's stack, in a child", d);
        sig = GuardChild(Overrun::PlacedInherited, map, map + page, &d);
        Line(false, true, "placed stack: an overrun into its guard, alternate stack as fork left it", d);
        sig = GuardChild(Overrun::PlacedAltAgain, map, map + page, &d);
        Line(true, sig == SIGSEGV || sig == SIGBUS, "placed stack: an overrun into its guard page, in a child", d);
    }

    std::printf("result: %s (%d counted lines failed)\n", g_failed ? "FAILED" : "ok", g_failed);
    return g_failed ? 1 : 0;
}
