#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

// The ELF is the based image alone since stage D's WD1-l (docs/wide-image-stage-d.md
// 3c): the narrow ELF's forms of Where and Crash_Start went with WD2-o.
#if !defined(BOF3X_BASED)
#error "crash_posix.cpp: the ELF is built based (BOF3X_BASED) since stage D"
#endif

// The crash catcher on Linux (docs/linux-round.md LB7): sigaction with
// SA_SIGINFO for SIGSEGV, SIGBUS, SIGILL, SIGFPE and SIGABRT, on an alternate
// stack for the thread that armed it. The report's lines are crash.cpp's, the
// same as Windows' but for the first (a signal, not an exception code); the
// registers come from the handler's ucontext_t, a module and its offset from
// dladdr. There is no minidump on this system: the report says so in its line.
//
// Shaped as the Windows catcher (crash_win32.cpp) is: the handler copies the
// facts and hands them to a reporter thread made at start-up, which has a
// stack of its own and may take the log's lock; the faulting thread waits for
// it 20 s at most, so a lock the fault left held costs the report, never the
// crash. Then the fault is passed on: a handler that was there before ours is
// called, else the disposition we found goes back and the fault happens again
// under it - the process ends as it would have without us. At most
// kMaxReports reports; a second fault while one is reported is passed on
// unreported.
//
// The exe host's step 23 (Crash_EndUnhandledAsFatal, crash.h) changes the
// end of a fault nobody before us handles - its old disposition SIG_DFL or
// SIG_IGN - to Windows' end of an exception nobody handled (exe_host.cpp
// Unhandled): the reporter, its CRASH lines written, calls Fatal ("a signal
// nobody handled"), which logs, shows its message unless the run is a
// self-test, and ends the process with code 3. The faulting thread waits for
// it without a bound once the report is written (Fatal's message waits for
// the player); a report not written in 20 s ends the process with code 3 from
// the handler (_exit), the lines lost as before. Why code 3 and not the
// signal's own end, which the catcher gave before step 23 existed here: the
// work order says so (exe_host_steps.h 23), a player sees Fatal's message in
// place of a window that vanishes, and one rule serves the tools on both
// systems - the log's FATAL line and the exit code 3 (log.cpp Fatal). What it
// costs: the core file the signal's default would write; a developer who
// wants one runs the ELF under a debugger, which stops at the signal first.
//
// The main thread's stack is placed (os/placed.h; exe_host_posix.cpp row 3)
// with a no-access guard page under it, and the catcher is armed on that
// stack (step 16): an overflow faults on the guard page with the stack
// pointer at its edge, and the handler runs on the alternate stack below, so
// it is reported - with a line that names the guard page - and ended as any
// other fault.
//
// What the handler itself does is async-signal-safe: copies, atomics,
// sem_post, nanosleep, sigaction, raise, _exit. The reporter is an ordinary
// thread.
//
// macOS on Apple silicon (docs/macos-round.md seams 3 and 8, wave M1-c) takes
// this catcher with these differences, each an `__APPLE__` arm:
//  - The context is Darwin's: uc_mcontext points to a record whose thread
//    state and exception state crash_aarch64.h reads (FillRegistersDarwin).
//  - An access raises SIGSEGV for an unmapped word and SIGBUS for a mapped
//    page without the access (measured, wave M0-c); both are in kSignals.
//  - si_code does not tell a fault from a signal sent by kill or raise; the
//    exception state does (crash_aarch64.h IsAccessFault).
//  - The images are crash_darwin.h's own list, gathered from dyld before any
//    fault, in place of dl_iterate_phdr and dladdr; Peek is
//    mach_vm_read_overwrite; the handler wakes the reporter with a byte down
//    a pipe (write is async-signal-safe): macOS has no unnamed semaphore and
//    no pipe2.
//  - Step 23's end runs on the faulting thread, not the reporter's: once the
//    report is written the handler returns into EndAsFatal, on a stack of
//    its own. Fatal shows SDL's message box, and SDL 3.4.16's
//    Cocoa_ShowMessageBox runs on the main thread alone: from any other
//    thread it waits on the main queue (dispatch_sync; read in SDL's
//    source). The game's faults are mostly the main thread's, and that
//    thread held in the handler would never serve the queue: the reporter's
//    Fatal would wait for ever, with no exit code. From EndAsFatal the box
//    shows on the main thread, or from another thread while the main one
//    still runs. That the kernel resumes at a pc and sp the handler wrote is
//    from memory; tools/probes/crash_context_probe.cpp measures it.
//  - macOS's own crash reporter (ReportCrash) writes its report, and shows
//    its "quit unexpectedly" window, when a process ends by a signal (from
//    memory). A step-23 end is Fatal's exit code 3, so it writes none: the
//    CRASH and FATAL lines in bof3x.log are the record, and the launcher
//    reads code 3, as on Linux. A fault passed on (a handler before ours, or
//    a fault before step 23) ends by its signal after our lines, and
//    ReportCrash then writes its own report too.
#include "hook/crash.h"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

// macOS takes none of Linux's five below: <link.h> and pipe2's way of Peek are
// Linux's, dladdr and the unnamed semaphore are not used there (the header
// comment), and its <ucontext.h> stops a file without _XOPEN_SOURCE (wave
// M0-l); ucontext_t and the record uc_mcontext points to come with <signal.h>
// (from memory).
#if !defined(__APPLE__)
#include <dlfcn.h>
#endif
#include <fcntl.h>
#if !defined(__APPLE__)
#include <link.h>
#include <semaphore.h>
#endif
#include <signal.h>
#if !defined(__APPLE__)
#include <sys/uio.h>
#endif
#include <time.h>
#if !defined(__APPLE__)
#include <ucontext.h>
#endif
#include <unistd.h>

#include "common/image_base.h"
#include "hook/cpu_context.h"
#include "hook/crash_aarch64.h"
#include "hook/crash_report.h"
#include "hook/exe_layout.h"
#include "hook/log.h"
#include "os/os.h"
#if defined(__ANDROID__)
#include "os/android.h"   // ExitFileWrite: the harness's exit file
#endif
#if defined(__APPLE__)
#include "hook/crash_darwin.h"   // the images and Peek
#endif

#if defined(__APPLE__) && !defined(__aarch64__)
#error "crash_posix.cpp: macOS is Apple silicon alone (docs/macos-round.md calls 8 and 11): no x86-64 Darwin context here"
#endif

namespace bof3 {
namespace {

constexpr int kSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
constexpr int kMaxReports = 4;
constexpr int kWaitMs = 20000;

struct sigaction g_old[NSIG];   // what each of kSignals had before ours
crash::Fault g_fault;
std::atomic<int> g_busy{0};
std::atomic<int> g_reports{0};
std::atomic<bool> g_done{false};
#if defined(__APPLE__)
int g_wake[2] = {-1, -1};       // the handler's byte to the reporter (the header comment)
#else
sem_t g_wake;
int g_pipe[2] = {-1, -1};       // Peek's second way, where process_vm_readv is refused
#endif
char g_engine[256] = "the engine";
std::uintptr_t g_engine_lo = 0, g_engine_hi = 0;   // the engine's loaded extent (Crash_Start)
std::uintptr_t g_image_lo = 0, g_image_hi = 0;     // the game's image (Crash_Start)

// Step 23 (the header comment): set once by Crash_EndUnhandledAsFatal.
std::atomic<bool> g_end_as_fatal{false};
bool g_fault_ends = false;              // the reported fault's end is Fatal's: set by its handler before the wake
std::atomic<bool> g_ending{false};      // the reporter is in Fatal: the process is ending with code 3
std::atomic<std::uint32_t> g_reporter_tid{0};

// The alternate stack: for the thread that armed the catcher (sigaltstack is
// a thread's own). A fault on another thread runs the handler on that
// thread's stack, which serves unless that stack is what broke.
alignas(16) unsigned char g_alt_stack[64 * 1024];
// That thread and the stack it ran on when it armed it: an access in the page
// under that stack is its overflow (Report's line). In the exe host the main
// thread on its placed stack (exe_host_posix.cpp row 3, the guard below it).
std::uint32_t g_armed_tid = 0;
std::uintptr_t g_armed_stack_lo = 0, g_armed_stack_hi = 0;
std::uintptr_t g_page = 0;   // the system's page (Crash_Start: sysconf): 4 KB on x86-64; 4, 16 or 64 KB on aarch64

const char* Name(int sig) {
    switch (sig) {
        case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT";
        case SIGBUS: return "SIGBUS";
        case SIGFPE: return "SIGFPE";
        case SIGSEGV: return "SIGSEGV";
        case SIGTRAP: return "SIGTRAP";
        default: return "a signal";
    }
}

// Whether a handler was there before ours: a function to pass the fault to.
bool Handled(const struct sigaction& old) {
    if (old.sa_flags & SA_SIGINFO) return old.sa_sigaction != nullptr;
    return old.sa_handler != SIG_DFL && old.sa_handler != SIG_IGN;
}

// The faulting thread, once the process's end is the reporter's Fatal: it
// waits for that end (Fatal's message waits for the player).
[[noreturn]] void HoldForTheEnd() {
    for (;;) {
        const timespec t{1, 0};
        nanosleep(&t, nullptr);
    }
}

// The siginfo and the context as the portable report's facts.
void Fill(int sig, const siginfo_t* si, const ucontext_t* uc) {
    crash::Fault& f = g_fault;
    f = crash::Fault{};
    f.number = g_reports.load();
    f.is_signal = true;
    f.code = static_cast<std::uint32_t>(sig);
    f.sub_code = si->si_code;
    f.thread = os::ThreadId();
#if defined(__i386__) || defined(__x86_64__)
    const greg_t* g = uc->uc_mcontext.gregs;
#endif
#if defined(__x86_64__)
    f.ax = g[REG_RAX], f.bx = g[REG_RBX], f.cx = g[REG_RCX], f.dx = g[REG_RDX], f.si = g[REG_RSI], f.di = g[REG_RDI];
    f.r8 = g[REG_R8], f.r9 = g[REG_R9], f.r10 = g[REG_R10], f.r11 = g[REG_R11];
    f.r12 = g[REG_R12], f.r13 = g[REG_R13], f.r14 = g[REG_R14], f.r15 = g[REG_R15];
    f.bp = g[REG_RBP], f.sp = g[REG_RSP], f.ip = g[REG_RIP];
    f.flags = static_cast<std::uint32_t>(g[REG_EFL]);
    const std::uintptr_t err = g[REG_ERR], trap = g[REG_TRAPNO];
#elif defined(__i386__)
    f.ax = g[REG_EAX], f.bx = g[REG_EBX], f.cx = g[REG_ECX], f.dx = g[REG_EDX], f.si = g[REG_ESI], f.di = g[REG_EDI];
    f.bp = g[REG_EBP], f.sp = g[REG_ESP], f.ip = g[REG_EIP];
    f.flags = static_cast<std::uint32_t>(g[REG_EFL]);
    const std::uintptr_t err = g[REG_ERR], trap = g[REG_TRAPNO];
#elif defined(__aarch64__) && defined(__APPLE__)
    // Darwin's record, through the pointer: its thread state's x0..x30,
    // __cpsr, and its exception state's __far and __esr
    // (hook/crash_aarch64.h); pc and sp through cpu_context.h.
    const auto& m = *uc->uc_mcontext;
    a64::FillRegistersDarwin(m, f.a64);
    f.ip = CtxIp(m), f.sp = CtxSp(m);
    f.bp = f.a64.x[29];
    f.flags = static_cast<std::uint32_t>(f.a64.pstate);
#elif defined(__aarch64__)
    // mcontext_t's x0..x30, pstate, fault_address and the esr record's
    // syndrome (hook/crash_aarch64.h); pc and sp through cpu_context.h.
    static_assert(a64::kEsrMagic == ESR_MAGIC, "crash_aarch64.h's kEsrMagic is asm/sigcontext.h's ESR_MAGIC");
    a64::FillRegisters(uc->uc_mcontext, f.a64);
    f.ip = CtxIp(uc->uc_mcontext), f.sp = CtxSp(uc->uc_mcontext);
    f.bp = f.a64.x[29];
    f.flags = static_cast<std::uint32_t>(f.a64.pstate);
#else
#error "crash_posix: no registers for this architecture"
#endif
    f.addr = f.ip;
    // An access fault names its address in si_addr; the page fault's error
    // code (trap 14) says which kind: bit 4 an instruction fetch, bit 1 a
    // write, else a read - Windows' 8, 1 and 0.
#if defined(__APPLE__)
    // si_code does not tell here (hook/crash_aarch64.h IsAccessFault): the exception state does
    const bool sent = !a64::IsAccessFault(f.a64.esr, f.a64.fault_address, reinterpret_cast<std::uintptr_t>(si->si_addr));
#else
    const bool sent = si->si_code <= 0 || si->si_code == SI_KERNEL;   // by kill or raise, or a fault with no address
#endif
    if ((sig == SIGSEGV || sig == SIGBUS) && !sent) {
        f.access_at = reinterpret_cast<std::uintptr_t>(si->si_addr);
#if defined(__aarch64__)
        // the kind from the exception syndrome (an instruction or a data
        // abort, and for a data abort WnR), as x86's error code gives it
        f.access = a64::AccessOf(f.a64.esr, &f.access_raw);
#else
        if (trap == 14) {
            f.access = (err & 0x10) ? crash::Access::Execute : (err & 0x2) ? crash::Access::Write : crash::Access::Read;
            f.access_raw = (err & 0x10) ? 8 : (err & 0x2) ? 1 : 0;
        } else {
            f.access = crash::Access::Other;
            f.access_raw = trap;
        }
#endif
    }
}

// The fault passed on (the header comment).
void PassOn(int sig, siginfo_t* si, void* uc) {
    const struct sigaction& old = g_old[sig];
    if (old.sa_flags & SA_SIGINFO) {
        if (old.sa_sigaction) {
            old.sa_sigaction(sig, si, uc);
            return;
        }
    } else if (old.sa_handler != SIG_DFL && old.sa_handler != SIG_IGN) {
        old.sa_handler(sig);
        return;
    }
    sigaction(sig, &old, nullptr);
    // A fault the CPU raised happens again when the handler returns; a signal
    // sent (kill, raise, abort) does not, so it is sent again, pending until then.
#if defined(__APPLE__)
    // SIGSEGV and SIGBUS told by the exception state, as Fill tells them (an
    // access raised again keeps ReportCrash's own account of it, from
    // memory); any other of kSignals is sent again always: one the CPU raised
    // (SIGILL) then ends the process by the pending signal before its
    // instruction runs again, the same end.
    const auto& m = *static_cast<const ucontext_t*>(uc)->uc_mcontext;
    const bool fault = (sig == SIGSEGV || sig == SIGBUS) &&
                       a64::IsAccessFault(m.__es.__esr, m.__es.__far, reinterpret_cast<std::uintptr_t>(si->si_addr));
    if (!fault) raise(sig);
#else
    if (si->si_code <= 0) raise(sig);
#endif
}

#if defined(__APPLE__)
// Step 23's end on a Mac (the header comment): the faulting thread, out of
// the handler, on this stack. The faulting stack may be what broke (an
// overflow on the guard page), and Fatal's message box may run Cocoa's modal
// loop on it: half a megabyte, a tenth of what a thread of the system gets.
alignas(16) unsigned char g_end_stack[512 * 1024];

[[noreturn]] void EndAsFatal() {
    Fatal("a signal nobody handled: %u (%s, code %d) at 0x%0*llX (see the CRASH lines above)", (unsigned)g_fault.code,
          Name(static_cast<int>(g_fault.code)), g_fault.sub_code, static_cast<int>(2 * sizeof(std::uintptr_t)),
          static_cast<unsigned long long>(g_fault.addr));
}

// The context the handler returns to, made EndAsFatal's: its pc, the top of
// g_end_stack, and no frame or return address for an unwinder to follow.
void ResumeInEndAsFatal(void* uc) {
    auto& m = *static_cast<ucontext_t*>(uc)->uc_mcontext;
    m.__ss.__sp = reinterpret_cast<std::uintptr_t>(g_end_stack + sizeof g_end_stack);
    m.__ss.__fp = 0;
    m.__ss.__lr = 0;
    CtxSetIp(m, reinterpret_cast<std::uintptr_t>(&EndAsFatal));
}
#endif

void OnSignal(int sig, siginfo_t* si, void* uc) {
    const int saved_errno = errno;
    // Step 23's end for this fault (the header comment); never for a fault of
    // the reporter's own thread, which would wait for itself.
    const bool ends = g_end_as_fatal.load() && !Handled(g_old[sig]) && os::ThreadId() != g_reporter_tid.load();
    if (ends && g_ending.load()) HoldForTheEnd();   // another fault's Fatal is ending the process
    if (g_reports.load() < kMaxReports && g_busy.exchange(1) == 0) {
        Fill(sig, si, static_cast<const ucontext_t*>(uc));
        g_fault_ends = ends;
        g_done.store(false);
#if defined(__APPLE__)
        const char one = 1;
        const ssize_t woke = write(g_wake[1], &one, 1);   // not woken: the bound below ends the wait
        (void)woke;
#else
        sem_post(&g_wake);
#endif
        // Bounded: if the reporter cannot finish, the crash must still proceed.
        for (int ms = 0; ms < kWaitMs && !g_done.load(); ++ms) {
            const timespec t{0, 1000000};
            nanosleep(&t, nullptr);
        }
        if (ends) {
#if defined(__APPLE__)
            if (g_done.load()) {
                // the report is written: this thread ends the process (the header comment)
                ResumeInEndAsFatal(uc);
                errno = saved_errno;
                return;
            }
#else
            if (g_done.load()) HoldForTheEnd();   // the reporter is in Fatal
#endif
#if defined(__ANDROID__)
            os::ExitFileWrite(3);                 // the harness's exit file (os/android.h): system calls alone
#endif
            _exit(3);                             // no report in 20 s: Fatal's code all the same
        }
        g_reports.fetch_add(1);
        g_busy.store(0);
    } else if (ends) {
        // Not reported: another fault's report is under way (or the four are
        // spent). Its Fatal ends the process if it is a step-23 end; else
        // this one ends it, with Fatal's code.
        for (int ms = 0; ms < kWaitMs && !g_ending.load(); ++ms) {
            const timespec t{0, 1000000};
            nanosleep(&t, nullptr);
        }
        if (g_ending.load()) HoldForTheEnd();
#if defined(__ANDROID__)
        os::ExitFileWrite(3);   // the harness's exit file (os/android.h)
#endif
        _exit(3);
    }
    errno = saved_errno;
    PassOn(sig, si, uc);
}

void Report() {
    const crash::Fault& f = g_fault;
    const long n = f.number;
    crash::WriteReport(f);
    // An overflow of the armed thread's stack (the header comment): Windows
    // names it by its exception code (0xC00000FD); here the access says it.
    if (f.access != crash::Access::None && f.thread == g_armed_tid && g_armed_stack_lo &&
        f.access_at >= g_armed_stack_lo - g_page && f.access_at < g_armed_stack_lo)
        Log("CRASH %ld: a stack overflow - the access is to the guard page 0x%llX..0x%llX under thread %lu's stack "
            "0x%llX..0x%llX",
            n, static_cast<unsigned long long>(g_armed_stack_lo - g_page), static_cast<unsigned long long>(g_armed_stack_lo),
            (unsigned long)f.thread, static_cast<unsigned long long>(g_armed_stack_lo),
            static_cast<unsigned long long>(g_armed_stack_hi));
    Log("CRASH %ld: no dump - this system has no minidump; the lines above are the whole report", n);
    crash::EndReport();
}

// The one reporter thread: waits on g_wake, reports g_fault, sets g_done;
// for a step-23 end it then ends the process as Windows' Unhandled does.
void Reporter() {
    g_reporter_tid.store(os::ThreadId());
    for (;;) {
#if defined(__APPLE__)
        for (char one = 0;;) {
            const ssize_t got = read(g_wake[0], &one, 1);
            if (got == 1) break;
            if (got < 0 && errno == EINTR) continue;
            Fatal("crash reporter: its wake pipe failed (read: %ld, error %d)", static_cast<long>(got), errno);
        }
#else
        while (sem_wait(&g_wake) != 0 && errno == EINTR) {
        }
#endif
        Report();
        const bool ends = g_fault_ends;
        if (ends) g_ending.store(true);
        g_done.store(true);
#if !defined(__APPLE__)   // on a Mac the faulting thread calls Fatal (EndAsFatal)
        if (ends)
            Fatal("a signal nobody handled: %u (%s, code %d) at 0x%0*llX (see the CRASH lines above)", (unsigned)g_fault.code,
                  Name(static_cast<int>(g_fault.code)), g_fault.sub_code, static_cast<int>(2 * sizeof(std::uintptr_t)),
                  static_cast<unsigned long long>(g_fault.addr));
#endif
    }
}

// The extent of the loaded object holding `inside`: its PT_LOAD segments
// (on macOS its segments by crash_darwin.h).
struct Extent {
    std::uintptr_t inside, lo, hi;
};
#if !defined(__APPLE__)
int FindExtent(dl_phdr_info* info, size_t, void* data) {
    Extent* e = static_cast<Extent*>(data);
    std::uintptr_t lo = UINTPTR_MAX, hi = 0;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& p = info->dlpi_phdr[i];
        if (p.p_type != PT_LOAD) continue;
        const std::uintptr_t a = info->dlpi_addr + p.p_vaddr;
        if (a < lo) lo = a;
        if (a + p.p_memsz > hi) hi = a + p.p_memsz;
    }
    if (e->inside >= lo && e->inside < hi) {
        e->lo = lo, e->hi = hi;
        return 1;
    }
    return 0;
}
#endif

// BOF3X_CRASH_TEST=seconds[:own]: fault on purpose that long after start-up,
// to see the reporter work (crash_report.h ForcedFault: a read of address
// 0x10, or with ":own" a call of an own-page word on the based build).
void SelfTest(unsigned long seconds, bool own) {
    std::this_thread::sleep_for(std::chrono::seconds(seconds));
    crash::ForcedFault(own);
}

// The exit trace's handler (crash.h Crash_WatchBreaks): SIGTRAP, a breakpoint
// (int3) or a single step. A trap resumes after its instruction, so passing
// it on means its old disposition back and the signal sent again: by
// default the process ends, as an unhandled breakpoint ends it on Windows.
// The callback logs on the trapping thread, as Windows' vectored handler
// does.
BreakFn g_on_break = nullptr;
struct sigaction g_old_trap;
std::atomic<int> g_breaks{0};
void OnTrap(int sig, siginfo_t* si, void* uc) {
    if (g_breaks.fetch_add(1) < 4) {
#if defined(__i386__) || defined(__x86_64__)
        const greg_t* g = static_cast<const ucontext_t*>(uc)->uc_mcontext.gregs;
#endif
#if defined(__x86_64__)
        const std::uintptr_t ip = g[REG_RIP], sp = g[REG_RSP];
#elif defined(__i386__)
        const std::uintptr_t ip = g[REG_EIP], sp = g[REG_ESP];
#elif defined(__aarch64__) && defined(__APPLE__)
        // Darwin's record (as Fill): a brk's pc, and __cpsr as the flags word
        const auto& m = *static_cast<const ucontext_t*>(uc)->uc_mcontext;
        const std::uintptr_t ip = CtxIp(m), sp = CtxSp(m);
#elif defined(__aarch64__)
        // a brk's pc is the brk itself (x86's int3 leaves it after); pstate
        // as the flags word, its low half (NZCV in bits 31..28)
        const mcontext_t& m = static_cast<const ucontext_t*>(uc)->uc_mcontext;
        const std::uintptr_t ip = CtxIp(m), sp = CtxSp(m);
#else
#error "crash_posix: no trap registers for this architecture"
#endif
        char what[48];
        std::snprintf(what, sizeof what, "signal %d (SIGTRAP, code %d)", sig, si->si_code);
#if defined(__aarch64__) && defined(__APPLE__)
        g_on_break(what, ip, sp, static_cast<std::uint32_t>(m.__ss.__cpsr));
#elif defined(__aarch64__)
        g_on_break(what, ip, sp, static_cast<std::uint32_t>(m.pstate));
#else
        g_on_break(what, ip, sp, static_cast<std::uint32_t>(g[REG_EFL]));
#endif
    }
    if (g_old_trap.sa_flags & SA_SIGINFO) {
        if (g_old_trap.sa_sigaction) {
            g_old_trap.sa_sigaction(sig, si, uc);
            return;
        }
    } else if (g_old_trap.sa_handler != SIG_DFL && g_old_trap.sa_handler != SIG_IGN) {
        g_old_trap.sa_handler(sig);
        return;
    }
    // Step 23 (the header comment): a trap nobody handled ends the process as
    // Windows' Unhandled ends an unhandled breakpoint. On the trapping thread,
    // as the callback above logged there.
    if (g_end_as_fatal.load()) {
#if defined(__i386__) || defined(__x86_64__)
        const greg_t* g = static_cast<const ucontext_t*>(uc)->uc_mcontext.gregs;
#endif
#if defined(__x86_64__)
        const std::uintptr_t ip = g[REG_RIP];
#elif defined(__i386__)
        const std::uintptr_t ip = g[REG_EIP];
#elif defined(__aarch64__) && defined(__APPLE__)
        const std::uintptr_t ip = CtxIp(*static_cast<const ucontext_t*>(uc)->uc_mcontext);
#elif defined(__aarch64__)
        const std::uintptr_t ip = CtxIp(static_cast<const ucontext_t*>(uc)->uc_mcontext);
#else
#error "crash_posix: no trap registers for this architecture"
#endif
        Fatal("a signal nobody handled: %d (SIGTRAP, code %d) at 0x%0*llX (see the exittrace lines above)", sig, si->si_code,
              static_cast<int>(2 * sizeof(std::uintptr_t)), static_cast<unsigned long long>(ip));
    }
    sigaction(sig, &g_old_trap, nullptr);
    raise(sig);
}

}  // namespace

void Crash_EndUnhandledAsFatal() {
    g_end_as_fatal.store(true);
    Log("crash reporter: from here a fault no other handler takes ends the process as Fatal does, code 3, after its "
        "CRASH lines (step 23; Windows' SetUnhandledExceptionFilter)");
}

bool Crash_WatchBreaks(BreakFn on_break) {
    g_on_break = on_break;
    struct sigaction sa{};
    sa.sa_sigaction = OnTrap;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    return sigaction(SIGTRAP, &sa, &g_old_trap) == 0;
}

namespace crash {

// Memory that may not be there: never dereference, always ask. The kernel
// copies it (process_vm_readv of this process) or, where that call is
// refused (a seccomp profile), writes it into a pipe: either fails on a page
// that is not readable instead of faulting.
bool Peek(std::uintptr_t addr, void* out, size_t n) {
#if defined(__APPLE__)
    return darwin::Peek(addr, out, n);   // the kernel copies it or refuses (crash_darwin.h)
#else
    iovec local{out, n}, remote{reinterpret_cast<void*>(addr), n};
    const ssize_t got = process_vm_readv(getpid(), &local, 1, &remote, 1, 0);
    if (got >= 0 || (errno != ENOSYS && errno != EPERM)) return got == static_cast<ssize_t>(n);
    if (g_pipe[0] < 0) return false;
    if (write(g_pipe[1], reinterpret_cast<const void*>(addr), n) != static_cast<ssize_t>(n)) return false;
    return read(g_pipe[0], out, n) == static_cast<ssize_t>(n);
#endif
}

// The game's image is no loaded object here (the start-up maps it as
// anonymous memory, exe_host_posix.cpp row 1): named by its VA. The engine is
// the ELF (or the shared object holding this file): its name and the offset
// from image::g_ownBase, the ELF's base, as crt_rest.cpp's messages give it.
// Anything else (the C library, SDL, DXVK) by dladdr.
void Where(std::uintptr_t addr, char* out, size_t cap) {
    // The image lies in the window (docs/based-image-design.md 8): an address
    // there is window + word, named by the word.
    if (addr - image::g_window <= 0xFFFFFFFFu) {
        const std::uint32_t word = static_cast<std::uint32_t>(addr - image::g_window);
        if (addr >= g_image_lo && addr < g_image_hi)
            std::snprintf(out, cap, "the game's image, VA 0x%08X", (unsigned)(word - ImageBase() + image::kBase));
        else if (!crash::OwnPageWord(word, out, cap))
            std::snprintf(out, cap, "the window, word 0x%08X", (unsigned)word);
        return;
    }
    if (addr >= g_engine_lo && addr < g_engine_hi) {
        const std::uintptr_t base = image::g_ownBase ? image::g_ownBase : g_engine_lo;
        std::snprintf(out, cap, "%s+0x%lX", g_engine, (unsigned long)(addr - base));
        return;
    }
#if defined(__APPLE__)
    // crash_darwin.h's list, gathered before the fault: no dyld call here
    if (const darwin::Image* image = darwin::ImageOf(addr)) {
        std::snprintf(out, cap, "%s+0x%lX", image->path ? darwin::BaseName(image->path) : "an image with no name",
                      (unsigned long)(addr - image->base));
    } else {
        std::snprintf(out, cap, "no module");
    }
#else
    Dl_info info;
    if (dladdr(reinterpret_cast<void*>(addr), &info) && info.dli_fname && info.dli_fname[0]) {
        const char* name = std::strrchr(info.dli_fname, '/');
        std::snprintf(out, cap, "%s+0x%lX", name ? name + 1 : info.dli_fname,
                      (unsigned long)(addr - reinterpret_cast<std::uintptr_t>(info.dli_fbase)));
    } else {
        std::snprintf(out, cap, "no module");
    }
#endif
}

const char* EngineTag() { return g_engine; }

#if defined(__APPLE__)
// crash.cpp's first line names the signal by this system's own constants
// (Name): SIGBUS is 10 here and 7 is SIGEMT (measured, wave M0-c), so
// Linux's numbers, which crash.cpp keeps for Linux, would name it wrong.
const char* SignalName(std::uint32_t s) { return Name(static_cast<int>(s)); }
#endif

void MemoryText(char*, std::size_t) {}   // the system overcommits: a figure would not say why

}  // namespace crash

// `dll_module`: an address inside the engine's own module (the program, or
// the shared object that holds this file).
void Crash_Start(void* dll_module) {
    std::string path;
    if (os::ModulePath(dll_module, &path)) {
        const std::size_t slash = path.rfind('/');
        std::snprintf(g_engine, sizeof g_engine, "%s", path.c_str() + (slash == std::string::npos ? 0 : slash + 1));
    }
    Extent engine{reinterpret_cast<std::uintptr_t>(dll_module), 0, 0};
#if defined(__APPLE__)
    // dyld's images, from here on (crash_darwin.h): the engine's own extent now
    darwin::ImagesStart();
    const darwin::Image* own = darwin::ImageOf(engine.inside);
    if (!own || !own->hi) Fatal("crash reporter: no loaded image holds %p (dyld's list)", dll_module);
    engine.lo = own->lo, engine.hi = own->hi;
#else
    if (!dl_iterate_phdr(FindExtent, &engine)) Fatal("crash reporter: no loaded object holds %p", dll_module);
#endif
    // The game's image: the linked span the engine maps it in (exe_layout.h),
    // from its base to the end of the pool.
    g_engine_lo = engine.lo, g_engine_hi = engine.hi;
    // in the window: its native extent (docs/based-image-design.md 8)
    g_image_lo = reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(exe_layout::kImageBase)));
    g_image_hi = reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(exe_layout::kPoolVa + exe_layout::kPoolSize)));
    crash::SetRanges(engine.lo, engine.hi, g_image_lo, g_image_hi);
    g_armed_tid = os::ThreadId();
    const os::StackRange stack = os::CurrentStack();
    g_armed_stack_lo = reinterpret_cast<std::uintptr_t>(stack.limit);
    g_armed_stack_hi = reinterpret_cast<std::uintptr_t>(stack.base);
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) Fatal("crash reporter: the system gives no page size (sysconf(_SC_PAGESIZE): %ld, error %d)", page, errno);
    g_page = static_cast<std::uintptr_t>(page);

#if defined(__APPLE__)
    // the wake pipe (the header comment): the reporter reads and waits, the
    // handler's write never blocks
    if (pipe(g_wake) != 0) Fatal("crash reporter: pipe failed, error %d", errno);
    if (fcntl(g_wake[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(g_wake[1], F_SETFD, FD_CLOEXEC) != 0 ||
        fcntl(g_wake[1], F_SETFL, O_NONBLOCK) != 0)
        Fatal("crash reporter: fcntl on the wake pipe failed, error %d", errno);
#else
    if (pipe2(g_pipe, O_CLOEXEC | O_NONBLOCK) != 0) g_pipe[0] = g_pipe[1] = -1;
    if (sem_init(&g_wake, 0, 0) != 0) Fatal("crash reporter: sem_init failed, error %d", errno);
#endif
    std::thread(Reporter).detach();

    stack_t alt{};
    alt.ss_sp = g_alt_stack;
    alt.ss_size = sizeof g_alt_stack;
    if (sigaltstack(&alt, nullptr) != 0) Fatal("crash reporter: sigaltstack failed, error %d", errno);
    struct sigaction sa{};
    sa.sa_sigaction = OnSignal;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int sig : kSignals)
        if (sigaction(sig, &sa, &g_old[sig]) != 0) Fatal("crash reporter: sigaction(%d) failed, error %d", sig, errno);
    crash::WatchCppErrors();
#if defined(__APPLE__)
    // the numbers are this system's (SIGBUS 10), and the image list's size
    Log("crash reporter armed (signals %d, %d, %d, %d, %d; thread %lu on an alternate stack, its own stack "
        "0x%llX..0x%llX; %d images from dyld; no minidump on this system)",
        SIGILL, SIGABRT, SIGBUS, SIGFPE, SIGSEGV, (unsigned long)g_armed_tid,
        static_cast<unsigned long long>(g_armed_stack_lo), static_cast<unsigned long long>(g_armed_stack_hi),
        darwin::g_image_count.load());
#else
    Log("crash reporter armed (signals 4, 6, 7, 8, 11; thread %lu on an alternate stack, its own stack 0x%llX..0x%llX; "
        "no minidump on this system)",
        (unsigned long)g_armed_tid, static_cast<unsigned long long>(g_armed_stack_lo),
        static_cast<unsigned long long>(g_armed_stack_hi));
#endif

    char num[16];
    if (os::GetEnv("BOF3X_CRASH_TEST", num, sizeof num) && num[0]) {
        char* rest = nullptr;
        const unsigned long seconds = std::strtoul(num, &rest, 10);
        std::thread(SelfTest, seconds, std::strcmp(rest, ":own") == 0).detach();
    }
}

}  // namespace bof3
