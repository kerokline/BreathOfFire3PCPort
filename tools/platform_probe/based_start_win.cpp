// The based exe's Windows start-up, tried outside the game (stage B, WB5c;
// docs/based-image-design.md 2.1, 2.3; docs/wide-image-stage-b.md 3, wave 5).
//
// window_probe_win.cpp (docs/platform-probes.md 6.1) asked the system whether
// the design can work, with its own copies of the methods. This program links
// the code the based build ships, unchanged, and runs it the way bof3x.exe runs
// bof3x.dll: a thin executable imports one function of a DLL, and the DLL holds
//
//   src/hook/exe_window_win32.cpp   the .CRT$XCB entry: the window, the image's
//                                   word base, .game and .pool, the stack
//   src/os/win32/addr_window.cpp    os::ReserveAddrWindow (os/addr_window.h)
//   src/os/win32/placed.cpp         os::RunOnPlacedStack
//   src/os/win32/memory.cpp         os::MemCommit and the rest
//   src/os/win32/own_stack.cpp      os::OwnStack (the renderer's and the
//                                   quicksave's fibers), run from the placed stack
//
// compiled with BOF3X_BASED, as the based bof3x.dll compiles them. What it asks:
//
//   order    does the .CRT$XCB entry run before the DLL's namespace-scope
//            constructors and before DllMain (design 2.3 step 1)?
//   window   where the window landed, at which hint; ReserveAddrWindow asked a
//            second time with no hint; the system's map of every row of the
//            layout table (hook/window_layout.h) after the entry
//   placed   a function run on the window stack by os::RunOnPlacedStack: its
//            frames' words, the 32-bit `movl %esp`, the thread block's limits
//            there and after; a C++ throw caught on it; an access violation
//            reaching a frame-based handler on it; an access violation seen by
//            a vectored handler that writes a minidump (the crash reporter's
//            shape, crash_win32.cpp) and the dump's thread stack read back; an
//            os::OwnStack (a fiber) run from it, with a throw caught there
//   unhandled in children: an access violation and a C++ throw that nothing on
//            the window stack handles, with a filter set by
//            SetUnhandledExceptionFilter (Engine_Main's Unhandled) - does the
//            filter run? With os::RunOnPlacedStack, and, as the control, a bare
//            switch that sets the same three fields but has no handler on the
//            window stack; and with no filter set
//
// Build and run: bash tools/platform_probe/based_start_win.sh [OUT_DIR] [RUNS].
// x86-64 Windows only. Layout constants only; no game data. Not a player file.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <dbghelp.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#if !defined(__x86_64__)
#error "based_start_win: x86-64 only"
#endif

#if defined(PROBE_EXE)
// ---- the executable: bof3x.exe's shape, one import ------------------------------------------
extern "C" __declspec(dllimport) int Probe_Main(int argc, char** argv);
int main(int argc, char** argv) { return Probe_Main(argc, argv); }

#else
// ---- the DLL: bof3x.dll's shape --------------------------------------------------------------
#if !defined(BOF3X_BASED)
#error "based_start_win: the DLL is compiled with BOF3X_BASED, as the based bof3x.dll"
#endif

#include "common/image_base.h"
#include "hook/exe_window.h"
#include "os/own_stack.h"
#include "os/placed.h"

// What the DLL's start-up gives the engine, stood in here: the probe links no
// log and no host.cpp. SetImageBase and ImageBaseUnset as host.cpp's (the
// based branch); Fatal prints and ends the process with 3, as log.cpp's does.
namespace bof3 {
namespace image {
std::uint32_t g_runBase = 0;
void ImageBaseUnset() {
    std::fprintf(stderr, "ImageBase() read before SetImageBase\n");
    std::_Exit(3);
}
}  // namespace image
void SetImageBase(std::uint32_t base) {
    if (base == 0 || (image::g_runBase != 0 && image::g_runBase != base)) {
        std::fprintf(stderr, "SetImageBase(0x%X) refused\n", (unsigned)base);
        std::_Exit(3);
    }
    image::g_runBase = base;
}
void Fatal(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
    std::fputc('\n', stderr);
    std::_Exit(3);
}
}  // namespace bof3

namespace {

using bof3::exe_window::g_reserved;
namespace layout = bof3::window_layout;
constexpr std::uint32_t kStackLo = layout::kStack.lo;
constexpr std::uint32_t kStackHi = static_cast<std::uint32_t>(layout::kStack.hi);

// The layout table's rows by name, and which the entry opens read-write.
struct Row {
    layout::Range r;
    const char* what;
    bool opened;
};
constexpr Row kRows[] = {
    {layout::kNull, "null, small integers, handles", false},   {layout::kStackGuard, "the stack's guard", false},
    {layout::kStack, "the main thread's stack", true},         {layout::kBelowImage, "nothing", false},
    {layout::kHeader, "the image's header page", false},       {layout::kStub, ".stub, the trap", false},
    {layout::kGame, ".game: .rdata, .data, .bss", true},       {layout::kPool, ".pool, the draw items", true},
    {layout::kReach, "the rest of the 24-bit reach", false},   {layout::kRoom, "the room of ours (taken as it fills)", false},
    {layout::kBelowTokens, "nothing", false},                  {layout::kTokens, "the code tokens", false},
    {layout::kBelowArena, "nothing", false},                   {layout::kArena, "the arena (committed as it fills)", false},
    {layout::kTop, "nothing", false},
};
static_assert(sizeof kRows / sizeof kRows[0] == sizeof layout::kRanges / sizeof layout::kRanges[0], "every row named");

// ---- the order of the start-up ------------------------------------------------------------------

// A counter each step takes a number from; the .CRT$XCB entry's step is read from
// what it recorded (g_reserved.ran) at the first constructor.
int g_step = 0;
int g_ctor_step = -1, g_ctor_saw_window = -1, g_ctor_saw_base = -1, g_dllmain_step = -1;
std::uint32_t g_ctor_base = 0;

struct Constructed {
    Constructed() {
        g_ctor_step = ++g_step;
        g_ctor_saw_window = g_reserved.ran ? 1 : 0;
        g_ctor_saw_base = bof3::image::g_runBase != 0 ? 1 : 0;
        g_ctor_base = bof3::image::g_runBase;
    }
};
Constructed g_constructed;   // a namespace-scope dynamic initialiser, as the tables built from places

// The .CRT$XCB entry's place: its own entry, a second one in .CRT$XCC that runs
// after it and records the step.
int g_xcc_step = -1, g_xcc_saw_window = -1;
void AfterReserve() {
    g_xcc_step = ++g_step;
    g_xcc_saw_window = g_reserved.ran ? 1 : 0;
}
__attribute__((section(".CRT$XCC"), used)) void (*const g_after_reserve)() = &AfterReserve;

// ---- output -------------------------------------------------------------------------------------

int g_failed = 0, g_counted = 0;

void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Say(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::vprintf(fmt, ap);
    va_end(ap);
    std::putchar('\n');
    std::fflush(stdout);
}

// A counted line: name, ok or no, and what was measured.
void Line(const char* name, bool ok, const char* fmt = "", ...) __attribute__((format(printf, 3, 4)));
void Line(const char* name, bool ok, const char* fmt, ...) {
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    ++g_counted;
    if (!ok) ++g_failed;
    std::printf("%-46s %s   %s\n", name, ok ? "ok" : "NO", text);
    std::fflush(stdout);
}

unsigned long long U(std::uint64_t v) { return static_cast<unsigned long long>(v); }


std::uint8_t* At(std::uint32_t word) { return reinterpret_cast<std::uint8_t*>(bof3::image::g_window + word); }
bool WordOf(const volatile void* p, std::uint32_t* word) {
    const auto a = reinterpret_cast<std::uintptr_t>(p);
    if (a < bof3::image::g_window || a - bof3::image::g_window >= 0x100000000ull) return false;
    *word = static_cast<std::uint32_t>(a - bof3::image::g_window);
    return true;
}

// ---- the thread block's limits ------------------------------------------------------------------

struct Limits {
    void* base;
    void* limit;
    void* dealloc;
};
Limits ReadLimits() {
    const NT_TIB* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    return {tib->StackBase, tib->StackLimit, *reinterpret_cast<void**>(reinterpret_cast<char*>(NtCurrentTeb()) + 0x1478)};
}
bool Same(const Limits& a, const Limits& b) { return a.base == b.base && a.limit == b.limit && a.dealloc == b.dealloc; }

// ---- the control's switch: the three fields set, no handler on the window stack ------------------
// window_probe_win.cpp's SwitchAndCall, as it was: fn called from the frame whose
// establisher lies on the caller's stack.
}  // namespace
extern "C" void ProbeBareSwitch(void* sp, void (*fn)(void*), void* arg);
__asm__(".text\n"
        ".p2align 4\n"
        ".globl ProbeBareSwitch\n"
        ".def ProbeBareSwitch; .scl 2; .type 32; .endef\n"
        "ProbeBareSwitch:\n"
        ".seh_proc ProbeBareSwitch\n"
        "  pushq %rbp\n"
        ".seh_pushreg %rbp\n"
        "  movq %rsp, %rbp\n"
        ".seh_setframe %rbp, 0\n"
        ".seh_endprologue\n"
        "  movq %rcx, %rsp\n"
        "  subq $32, %rsp\n"
        "  movq %r8, %rcx\n"
        "  callq *%rdx\n"
        "  movq %rbp, %rsp\n"
        "  popq %rbp\n"
        "  retq\n"
        ".seh_endproc\n");

// A frame with a frame-based handler, as window_probe_win.cpp's SehGuarded: fn(arg);
// 0 when fn returns, 1 when ProbeSehHandler caught a fault below and unwound here.
extern "C" int ProbeSehGuarded(void (*fn)(void*), void* arg);
extern "C" void ProbeSehResume();
extern "C" EXCEPTION_DISPOSITION ProbeSehHandler(EXCEPTION_RECORD* rec, void* frame, CONTEXT* ctx, DISPATCHER_CONTEXT* dc);
__asm__(".text\n"
        ".p2align 4\n"
        ".globl ProbeSehGuarded\n"
        ".def ProbeSehGuarded; .scl 2; .type 32; .endef\n"
        "ProbeSehGuarded:\n"
        ".seh_proc ProbeSehGuarded\n"
        ".seh_handler ProbeSehHandler, @except\n"
        "  subq $40, %rsp\n"
        ".seh_stackalloc 40\n"
        ".seh_endprologue\n"
        "  movq %rcx, %rax\n"
        "  movq %rdx, %rcx\n"
        "  callq *%rax\n"
        "  xorl %eax, %eax\n"
        ".globl ProbeSehResume\n"
        "ProbeSehResume:\n"
        "  addq $40, %rsp\n"
        "  retq\n"
        ".seh_endproc\n");

volatile DWORD g_seh_code = 0;
volatile ULONG_PTR g_seh_addr = 0, g_seh_frame = 0;
extern "C" EXCEPTION_DISPOSITION ProbeSehHandler(EXCEPTION_RECORD* rec, void* frame, CONTEXT* ctx, DISPATCHER_CONTEXT* dc) {
    if (rec->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    g_seh_code = rec->ExceptionCode;
    g_seh_addr = rec->NumberParameters >= 2 ? rec->ExceptionInformation[1] : 0;
    g_seh_frame = reinterpret_cast<ULONG_PTR>(frame);
    RtlUnwindEx(frame, reinterpret_cast<void*>(&ProbeSehResume), rec, reinterpret_cast<void*>(1), ctx, dc->HistoryTable);
    return ExceptionContinueSearch;
}

namespace {

constexpr std::uint32_t kStrayWord = 0x10000000;   // a word nothing opened: the narrow ELF's place

// ---- the cases on the window stack --------------------------------------------------------------

struct OnStack {
    std::uint32_t local_word = 0;
    std::uint32_t esp = 0;
    ULONG_PTR lim_lo = 0, lim_hi = 0;
    Limits tib{};
};
__attribute__((noinline)) void Look(void* p) {
    auto* o = static_cast<OnStack*>(p);
    volatile char here = 0;
    WordOf(&here, &o->local_word);
    std::uint32_t esp;
    __asm__ volatile("movl %%esp, %0" : "=r"(esp));
    o->esp = esp;
    GetCurrentThreadStackLimits(&o->lim_lo, &o->lim_hi);
    o->tib = ReadLimits();
}

volatile std::uint32_t g_deep_word = 0;
__attribute__((noinline)) int Deep(int n) {
    if (n == 0) {
        volatile char here = 0;
        std::uint32_t w = 0;
        g_deep_word = WordOf(&here, &w) ? w : 0;
        throw std::runtime_error("deep");
    }
    volatile int x = Deep(n - 1);
    return x + 1;
}
void ThrowCatch(void* out) {
    int* r = static_cast<int*>(out);
    try {
        volatile int v = Deep(4);
        (void)v;
        *r = 2;
    } catch (const std::runtime_error&) {
        *r = 1;
    }
}

__attribute__((noinline)) int DeepFault(int n) {
    if (n == 0) {
        volatile char here = 0;
        std::uint32_t w = 0;
        g_deep_word = WordOf(&here, &w) ? w : 0;
        return *reinterpret_cast<volatile int*>(At(kStrayWord));
    }
    volatile int x = DeepFault(n - 1);
    return x + 1;
}
void FaultDeep(void*) { (void)DeepFault(4); }
void SehOnPlaced(void* out) { *static_cast<int*>(out) = ProbeSehGuarded(&FaultDeep, nullptr); }

// The crash reporter's shape (crash_win32.cpp): a vectored handler, first, that
// writes a minidump of this process from the faulting thread with the fault's
// context, then lets the run go on past the faulting instruction (a 2-byte
// `movl (%rax), %eax` the asm below makes).
extern "C" int ProbeFaultAt(volatile void* p);
extern "C" void ProbeFaultInsn();
__asm__(".text\n"
        ".p2align 4\n"
        ".globl ProbeFaultAt\n"
        "ProbeFaultAt:\n"
        "  movq %rcx, %rax\n"
        ".globl ProbeFaultInsn\n"
        "ProbeFaultInsn:\n"
        "  movl (%rax), %eax\n"
        "  ret\n");

char g_dump_path[MAX_PATH];
volatile LONG g_vh_armed = 0;
volatile DWORD g_vh_code = 0, g_dump_ok = 0, g_dump_err = 0;
volatile std::uint64_t g_vh_rsp = 0;
LONG CALLBACK DumpingHandler(EXCEPTION_POINTERS* ep) {
    if (!g_vh_armed || ep->ContextRecord->Rip != reinterpret_cast<DWORD64>(&ProbeFaultInsn)) return EXCEPTION_CONTINUE_SEARCH;
    g_vh_armed = 0;
    g_vh_code = ep->ExceptionRecord->ExceptionCode;
    g_vh_rsp = ep->ContextRecord->Rsp;
    HANDLE f = CreateFileA(g_dump_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei{GetCurrentThreadId(), ep, FALSE};
        g_dump_ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f,
                                      static_cast<MINIDUMP_TYPE>(MiniDumpWithDataSegs | MiniDumpWithIndirectlyReferencedMemory),
                                      &mei, nullptr, nullptr);
        if (!g_dump_ok) g_dump_err = GetLastError();
        CloseHandle(f);
    } else {
        g_dump_err = GetLastError();
    }
    ep->ContextRecord->Rip += 2;   // past `movl (%rax), %eax`
    ep->ContextRecord->Rax = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}
__attribute__((noinline)) void FaultForDump(void* p) {
    *static_cast<int*>(p) = 1;
    g_vh_armed = 1;
    (void)ProbeFaultAt(At(kStrayWord));
    *static_cast<int*>(p) = 2;   // reached: the handler went on past the access
}

// The dump read back: the faulting thread's stack range (from the thread list:
// dbghelp saves from the thread's rsp at the call, inside the handler, to its
// StackBase) and the exception stream's context rsp (the fault's).
bool ReadDump(std::uint64_t* lo, std::uint64_t* size, std::uint64_t* rsp, DWORD* threads) {
    HANDLE f = CreateFileA(g_dump_path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    HANDLE m = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
    void* view = m ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : nullptr;
    bool ok = false;
    if (view) {
        MINIDUMP_DIRECTORY* dir = nullptr;
        void* stream = nullptr;
        ULONG bytes = 0;
        if (MiniDumpReadDumpStream(view, ThreadListStream, &dir, &stream, &bytes)) {
            auto* list = static_cast<MINIDUMP_THREAD_LIST*>(stream);
            *threads = list->NumberOfThreads;
            for (ULONG i = 0; i < list->NumberOfThreads; ++i) {
                const MINIDUMP_THREAD& t = list->Threads[i];
                if (t.ThreadId != GetCurrentThreadId()) continue;
                *lo = t.Stack.StartOfMemoryRange;
                *size = t.Stack.Memory.DataSize;
                ok = true;
            }
        }
        if (ok && MiniDumpReadDumpStream(view, ExceptionStream, &dir, &stream, &bytes)) {
            const auto* ex = static_cast<const MINIDUMP_EXCEPTION_STREAM*>(stream);
            const auto* ctx = reinterpret_cast<const CONTEXT*>(static_cast<const char*>(view) + ex->ThreadContext.Rva);
            *rsp = ctx->Rsp;
        } else {
            ok = false;
        }
        UnmapViewOfFile(view);
    }
    if (m) CloseHandle(m);
    CloseHandle(f);
    return ok;
}

// An os::OwnStack (a fiber, as the renderer's present and the quicksave use)
// run from the window stack: a throw caught on it, the limits it sees, and the
// window stack's limits back after.
bof3::os::OwnStack g_own({0x10000, 0x100000, false, false});
struct OwnCase {
    int caught = 0;
    Limits on_own{}, before{}, after{};
    bof3::os::OwnStackResult result = bof3::os::OwnStackResult::Done;
    std::uint32_t own_local_word = 0xFFFFFFFF;
};
void OnOwn(void* p) {
    auto* c = static_cast<OwnCase*>(p);
    c->on_own = ReadLimits();
    volatile char here = 0;
    std::uint32_t w = 0;
    c->own_local_word = WordOf(&here, &w) ? w : 0xFFFFFFFF;
    ThrowCatch(&c->caught);
}
void OwnFromPlaced(void* p) {
    auto* c = static_cast<OwnCase*>(p);
    c->before = ReadLimits();
    c->result = g_own.Run(&OnOwn, c);
    c->after = ReadLimits();
}

// ---- children: the cases that end a process -----------------------------------------------------

LONG WINAPI ProbeFilter(EXCEPTION_POINTERS* ep) {
    // Engine_Main's Unhandled stands here: it ends the process with its own code.
    const DWORD code = ep->ExceptionRecord->ExceptionCode;
    TerminateProcess(GetCurrentProcess(), code == 0xC0000005u ? 0x5EF1u : 0x5EF2u);
    return EXCEPTION_EXECUTE_HANDLER;
}

void UnhandledFault(void*) { (void)DeepFault(4); }
void UnhandledThrow(void*) {
    volatile int v = Deep(4);
    (void)v;
}

int Child(const char* mode) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (!g_reserved.window.base || g_reserved.stack_error) return 0x10;
    const bool fault = std::strstr(mode, "fault") != nullptr;
    const bool bare = std::strstr(mode, "bare") != nullptr;
    const bool filter = std::strstr(mode, "nofilter") == nullptr;
    if (filter) SetUnhandledExceptionFilter(&ProbeFilter);
    void (*fn)(void*) = fault ? &UnhandledFault : &UnhandledThrow;
    if (bare) {
        // The three fields set as RunOnPlacedStack sets them, the switch with no
        // handler on the window stack.
        NT_TIB* tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
        tib->StackBase = At(kStackHi);
        tib->StackLimit = At(kStackLo);
        *reinterpret_cast<void**>(reinterpret_cast<char*>(NtCurrentTeb()) + 0x1478) = At(kStackLo);
        ProbeBareSwitch(At(kStackHi), fn, nullptr);
    } else {
        if (!bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), fn, nullptr)) return 0x11;
    }
    return 0x12;   // not reached: the case ends the process
}

DWORD RunChild(const char* mode) {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, sizeof exe);
    char cmd[MAX_PATH + 64];
    std::snprintf(cmd, sizeof cmd, "\"%s\" --child %s", exe, mode);
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return 0xFFFFFFFEu;
    DWORD code = 0xFFFFFFFFu;
    if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 0xFFFFFFFDu);
        WaitForSingleObject(pi.hProcess, 10000);
    }
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code;
}

const char* CodeName(DWORD c) {
    switch (c) {
    case 0x5EF1u: return "the filter ran (it ends the process with 0x5EF1 for an access violation)";
    case 0x5EF2u: return "the filter ran (it ends the process with 0x5EF2 for another code)";
    case 0xC0000005u: return "STATUS_ACCESS_VIOLATION: ended with the code, no filter of ours";
    case 0x20474343u: return "the C++ throw's code: ended with the code, no filter of ours";
    case 0xC0000409u: return "STATUS_STACK_BUFFER_OVERRUN (fail fast)";
    case 0xC0000028u: return "STATUS_BAD_STACK";
    case 3: return "abort (std::terminate)";
    case 0x10: return "no window in the child";
    case 0x11: return "RunOnPlacedStack refused";
    case 0x12: return "the case returned (not expected)";
    case 0xFFFFFFFDu: return "timed out";
    case 0xFFFFFFFEu: return "could not start";
    default: return "another code";
    }
}

// ---- the system's map of the window -------------------------------------------------------------

const char* StateName(DWORD s) { return s == MEM_COMMIT ? "committed" : s == MEM_RESERVE ? "reserved" : "free"; }

// Every page of [lo, hi) committed read-write (opened) or reserved with no access.
bool RangeIs(std::uint64_t lo, std::uint64_t hi, bool opened, char* why, std::size_t n) {
    for (std::uint64_t a = lo; a < hi;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(static_cast<std::uint32_t>(a)), &m, sizeof m)) {
            std::snprintf(why, n, "VirtualQuery failed at word 0x%llX", U(a));
            return false;
        }
        const bool ok = opened ? m.State == MEM_COMMIT && m.Protect == PAGE_READWRITE
                               : m.State == MEM_RESERVE && m.AllocationBase == At(0);
        if (!ok) {
            std::snprintf(why, n, "word 0x%llX: %s, protect 0x%lX", U(a), StateName(m.State), m.Protect);
            return false;
        }
        a = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize - bof3::image::g_window;
    }
    return true;
}

void SayMap() {
    unsigned n = 0;
    for (std::uint64_t a = 0; a < layout::kWindowBytes;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(0) + a, &m, sizeof m)) break;
        if (m.State == MEM_COMMIT)
            Say("  word 0x%09llX..0x%09llX  committed, protect 0x%lX", U(a), U(a + m.RegionSize), m.Protect), ++n;
        a = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize - bof3::image::g_window;
    }
    Say("  %u committed ranges in the window; the rest reserved, no access", n);
}

int Main() {
    Say("based_start_win: the based exe's Windows start-up (WB5c), x86-64");
    {
        OSVERSIONINFOW v{};
        v.dwOSVersionInfoSize = sizeof v;
        using Rtl = LONG(WINAPI*)(OSVERSIONINFOW*);
        if (auto f = reinterpret_cast<Rtl>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")))) f(&v);
        Say("Windows %lu.%lu.%lu; the exe at %p, this DLL at %p", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber,
            static_cast<void*>(GetModuleHandleW(nullptr)), reinterpret_cast<void*>(bof3::image::g_ownBase));
    }

    Say("-- the order: the .CRT$XCB entry, a .CRT$XCC entry, the constructors, DllMain");
    Say("  steps: .CRT$XCC %d (saw the entry's record: %d), the constructor %d (saw the record %d, ImageBase() set %d, 0x%X), "
        "DllMain %d", g_xcc_step, g_xcc_saw_window, g_ctor_step, g_ctor_saw_window, g_ctor_saw_base, (unsigned)g_ctor_base,
        g_dllmain_step);
    Line("order: .CRT$XCB before the .CRT$XCC entry", g_xcc_saw_window == 1, "the .CRT$XCC entry saw the record made");
    Line("order: .CRT$XCB before every constructor", g_ctor_saw_window == 1 && g_ctor_saw_base == 1 && g_xcc_step < g_ctor_step,
         "the constructor ran at step %d, after .CRT$XCC's %d, with ImageBase() 0x%X", g_ctor_step, g_xcc_step,
         (unsigned)g_ctor_base);
    Line("order: the constructors before DllMain", g_ctor_step > 0 && g_dllmain_step > g_ctor_step, "DllMain at step %d",
         g_dllmain_step);

    Say("-- the window (os::ReserveAddrWindow, from the entry)");
    const std::uint64_t w = g_reserved.window.base;
    Say("  hint 0x%llX; error %d; Bof3_ImageAt 0x%llX", U(g_reserved.window.hint), g_reserved.window.error, U(bof3::image::g_imageAt));
    Line("window reserved", w != 0 && bof3::image::g_window == w, "base 0x%llX .. 0x%llX", U(w), U(w + layout::kWindowBytes));
    if (!w) {
        Say("result: %d counted lines, %d failed", g_counted, g_failed);
        return 1;
    }
    Line("  on a 4 GB boundary, above 4 GB", w % layout::kWindowBytes == 0 && w >= layout::kWindowBytes,
         "the hint 0x%llX; landed %s", U(g_reserved.window.hint), w == g_reserved.window.hint ? "at the hint" : "elsewhere");
    Line("  g_imageAt is window + ImageBase() - 0x400000", bof3::image::g_imageAt == w, "0x%llX", U(bof3::image::g_imageAt));
    {
        const bof3::os::AddrWindow again = bof3::os::ReserveAddrWindow();
        Line("  a second window", again.base && again.base % layout::kWindowBytes == 0 && again.base != w,
             "0x%llX at the hint 0x%llX, released", U(again.base), U(again.hint));
        if (again.base) VirtualFree(reinterpret_cast<void*>(again.base), 0, MEM_RELEASE);
    }
    Line("image: the word base", bof3::ImageBase() == g_reserved.base && g_reserved.base == 0x400000,
         "ImageBase() 0x%X (BOF3X_IMAGEBASE %s)", (unsigned)bof3::ImageBase(), g_reserved.base_asked ? "set" : "unset");
    Line("image: .game and .pool committed, stamp written", g_reserved.image_error == 0 && std::memcmp(At(0x93F000), "BOF3X-DRAWPOOL", 14) == 0,
         "error %lu", (unsigned long)g_reserved.image_error);
    Line("stack: committed whole", g_reserved.stack_error == 0, "error %lu", (unsigned long)g_reserved.stack_error);
    {
        bool all = true;
        for (const Row& row : kRows) {
            char why[160] = "";
            const std::uint64_t lo = row.r.lo, hi = row.r.hi;
            const bool ok = RangeIs(lo, hi, row.opened, why, sizeof why);
            all &= ok;
            Say("  word 0x%08llX..0x%08llX  %-44s %s%s%s", U(lo), U(hi), row.what, row.opened ? "committed RW" : "no access",
                ok ? "" : "  -- NOT: ", why);
        }
        Line("the layout table's rows as the system maps them", all, "%u rows", (unsigned)(sizeof kRows / sizeof kRows[0]));
    }

    Say("-- the window stack (os::RunOnPlacedStack, words 0x%X..0x%X)", (unsigned)kStackLo, (unsigned)kStackHi);
    const Limits before = ReadLimits();
    {
        OnStack o;
        const bool ran = bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &Look, &o);
        const Limits after = ReadLimits();
        Line("placed: a function runs there", ran && o.local_word >= kStackLo && o.local_word < kStackHi,
             "a local at word 0x%X", (unsigned)o.local_word);
        Line("  movl %esp there is the word", o.esp > kStackLo && o.esp < kStackHi,
             "esp 0x%08X", (unsigned)o.esp);
        Line("  the thread block's limits there", o.tib.base == At(kStackHi) && o.tib.limit == At(kStackLo) &&
                                                       o.tib.dealloc == At(kStackLo),
             "StackBase %p StackLimit %p DeallocationStack %p", o.tib.base, o.tib.limit, o.tib.dealloc);
        Line("  GetCurrentThreadStackLimits there", o.lim_lo == reinterpret_cast<ULONG_PTR>(At(kStackLo)) &&
                                                        o.lim_hi == reinterpret_cast<ULONG_PTR>(At(kStackHi)),
             "words 0x%llX..0x%llX", U(o.lim_lo - w), U(o.lim_hi - w));
        Line("  the limits restored after", Same(before, after), "StackBase %p StackLimit %p DeallocationStack %p", after.base,
             after.limit, after.dealloc);
    }
    {
        int r = 0;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &ThrowCatch, &r);
        Line("placed: a C++ throw 4 frames deep caught there", r == 1, "result %d; the throwing frame at word 0x%X", r,
             (unsigned)g_deep_word);
    }
    {
        int r = 0;
        g_seh_code = 0;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &SehOnPlaced, &r);
        std::uint32_t fw = 0;
        WordOf(reinterpret_cast<void*>(g_seh_frame), &fw);
        Line("placed: a fault 4 frames deep reaches a frame handler", r == 1 && g_seh_code == 0xC0000005u &&
                                                                          g_seh_addr == reinterpret_cast<ULONG_PTR>(At(kStrayWord)),
             "code 0x%08lX at word 0x%llX; the handler's frame at word 0x%X, unwound to by RtlUnwindEx", g_seh_code,
             U(g_seh_addr - w), (unsigned)fw);
    }
    {
        char dir[MAX_PATH];
        GetTempPathA(sizeof dir, dir);
        std::snprintf(g_dump_path, sizeof g_dump_path, "%sbased_start_win_%lu.dmp", dir, GetCurrentProcessId());
        void* vh = AddVectoredExceptionHandler(1, &DumpingHandler);
        int r = 0;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &FaultForDump, &r);
        RemoveVectoredExceptionHandler(vh);
        std::uint64_t lo = 0, size = 0, rsp = 0;
        DWORD threads = 0;
        const bool read = g_dump_ok && ReadDump(&lo, &size, &rsp, &threads);
        std::uint32_t lo_w = 0, rsp_w = 0, vh_w = 0;
        WordOf(reinterpret_cast<void*>(lo), &lo_w);
        WordOf(reinterpret_cast<void*>(rsp), &rsp_w);
        WordOf(reinterpret_cast<void*>(g_vh_rsp), &vh_w);
        Line("placed: a vectored handler's minidump there", r == 2 && g_vh_code == 0xC0000005u && g_dump_ok,
             "the handler saw 0x%08lX with rsp at word 0x%X; MiniDumpWriteDump %s (error %lu)", g_vh_code, (unsigned)vh_w,
             g_dump_ok ? "wrote the dump" : "failed", (unsigned long)g_dump_err);
        Line("  the dump's thread stack is the window stack", read && lo_w >= kStackLo && lo <= g_vh_rsp &&
                                                                  lo + size == reinterpret_cast<std::uintptr_t>(At(kStackHi)) &&
                                                                  rsp == g_vh_rsp,
             "%lu threads; this thread's stack memory words 0x%X..0x%llX (0x%llX bytes, the fault's frames inside); the "
             "exception stream's rsp word 0x%X", threads, (unsigned)lo_w, U(lo + size - w), U(size), (unsigned)rsp_w);
        DeleteFileA(g_dump_path);
    }
    {
        OwnCase c;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &OwnFromPlaced, &c);
        const Limits after = ReadLimits();
        Line("placed: an OwnStack (a fiber) run from there", c.result == bof3::os::OwnStackResult::Done && c.caught == 1 &&
                                                                 c.own_local_word == 0xFFFFFFFF,
             "%s; a throw caught on the fiber's stack (%d), which lies outside the window", bof3::os::OwnStackFailure(c.result),
             c.caught);
        Line("  the fiber's limits are its own", c.on_own.base != c.before.base && c.on_own.limit != c.before.limit,
             "StackBase %p StackLimit %p", c.on_own.base, c.on_own.limit);
        Line("  back on the window stack, its limits again", Same(c.before, c.after), "StackBase %p StackLimit %p DeallocationStack %p",
             c.after.base, c.after.limit, c.after.dealloc);
        Line("  and the thread's own after the run", Same(before, after), "StackBase %p", after.base);
    }

    Say("-- an exception nothing on the window stack handles (each in a child)");
    struct ChildCase {
        const char* mode;
        const char* name;
        DWORD want;
    };
    const ChildCase cases[] = {
        {"fault", "unhandled fault, RunOnPlacedStack: the filter", 0x5EF1u},
        {"throw", "unhandled throw, RunOnPlacedStack: the filter", 0x5EF2u},
        {"fault-nofilter", "unhandled fault, no filter set", 0xC0000005u},
        {"fault-bare", "control: fault, fields set, no handler there", 0xC0000005u},
        {"throw-bare", "control: throw, fields set, no handler there", 0x20474343u},
    };
    for (const ChildCase& k : cases) {
        const DWORD code = RunChild(k.mode);
        Line(k.name, code == k.want, "exit 0x%08lX: %s", code, CodeName(code));
    }

    Say("-- the system's map inside the window after the cases");
    SayMap();
    Say("result: %d counted lines, %d failed", g_counted, g_failed);
    return g_failed ? 1 : 0;
}

}  // namespace

extern "C" __declspec(dllexport) int Probe_Main(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--child") == 0) return Child(argv[2]);
    return Main();
}

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_dllmain_step = ++g_step;
    return TRUE;
}
#endif
