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
// Stage C, WC0-p (docs/wide-image-stage-c.md section 4, R4 to R7), on the
// window stack too:
//
//   messages a window created there (hidden, 64 x 64, off the screen) and its
//            messages: WM_NCCREATE, WM_CREATE and WM_WINDOWPOSCHANGING come by
//            the system's user-mode callbacks, a posted message and a timer by
//            DispatchMessage, a sent one directly; a C++ throw caught inside
//            the window procedure; and, in children, an access violation in the
//            window procedure that nothing there handles - in a callback
//            (WM_CREATE) and in a dispatched message - with the filter set
//   d3d11    D3D11CreateDeviceAndSwapChain as render_d3d11.cpp calls it (the
//            hardware driver, B8G8R8A8, one DISCARD buffer, windowed) on a
//            hidden window, a clear and one Present
//   dinput   DirectInput8Create with the executable's handle (the real
//            hinstance, the owner's call 6), the system keyboard opened as
//            d_input.cpp opens it; and the game's own form, DirectInputCreateA
//            0x0700 from dinput.dll; what the image's word 0x400000 as the
//            handle gets, said, not counted
//   low 4 GB what lies below 4 GB once the driver and DirectInput are loaded
//   overflow in children: recursion down the window stack into its closed
//            guard (no guard page), with the reporter's shape (a vectored
//            handler) or the filter, with and without SetThreadStackGuarantee;
//            the window stack reshaped as a growable one (a guard page); and,
//            as the control, the thread's own stack
//   fallback os::ReserveAddrWindow with VirtualAlloc2 not found: the DLL's own
//            import of GetProcAddress pointed at a shim that answers "not
//            found" for VirtualAlloc2 alone - in this process after the start,
//            and in a child from a .CRT$XCAB entry, so the .CRT$XCB entry
//            itself takes the window by method (b)
//   task     a task switch as the game's (rsp saved and loaded, ret on the
//            other stack: two slices of the window stack), in a child
//   CET      IMAGE_DLLCHARACTERISTICS_EX (the debug directory's type 20) read
//            from the executable's and the DLL's files; the process's user
//            shadow stack policy. The .sh also links an exe, and an exe and
//            DLL, with /CETCOMPAT and runs them once
//
// Build and run: bash tools/platform_probe/based_start_win.sh [OUT_DIR] [RUNS].
// x86-64 Windows only. Layout constants only; no game data. Not a player file.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <dbghelp.h>
#if !defined(PROBE_EXE)
#define DIRECTINPUT_VERSION 0x0800
#include <d3d11.h>
#include <dinput.h>
#include <dxgi.h>
#endif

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

extern "C" IMAGE_DOS_HEADER __ImageBase;   // this DLL's own base (the PE linker's)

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

// ---- the fallback forced: VirtualAlloc2 not found --------------------------------------------------
// os::ReserveAddrWindow looks VirtualAlloc2 up with GetProcAddress (addr_window.cpp
// FindVirtualAlloc2), through this DLL's import of GetProcAddress. Pointing that
// one import at ShimGetProcAddress, which answers "not found" for VirtualAlloc2
// and passes every other name on, makes the shipped code take method (b), as on
// a system without VirtualAlloc2, with nothing of it recompiled.
using GetProcAddressFn = FARPROC(WINAPI*)(HMODULE, LPCSTR);
GetProcAddressFn g_real_gpa = nullptr;
volatile LONG g_va2_refused = 0;
bool Eq(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
FARPROC WINAPI ShimGetProcAddress(HMODULE m, LPCSTR name) {
    if (reinterpret_cast<std::uintptr_t>(name) > 0xFFFF && Eq(name, "VirtualAlloc2")) {
        InterlockedIncrement(&g_va2_refused);
        SetLastError(ERROR_PROC_NOT_FOUND);
        return nullptr;
    }
    return g_real_gpa(m, name);
}
// This DLL's import address table entry for GetProcAddress, or null.
ULONGLONG* GpaSlot() {
    auto* const base = reinterpret_cast<std::uint8_t*>(&__ImageBase);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + __ImageBase.e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) continue;
            const auto* ibn = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (Eq(reinterpret_cast<const char*>(ibn->Name), "GetProcAddress")) return &iat->u1.Function;
        }
    }
    return nullptr;
}
bool SetGpa(bool shim) {
    ULONGLONG* const slot = GpaSlot();
    if (!slot) return false;
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) return false;
    if (shim) {
        if (!g_real_gpa) g_real_gpa = reinterpret_cast<GetProcAddressFn>(*slot);
        *slot = reinterpret_cast<ULONGLONG>(&ShimGetProcAddress);
    } else if (g_real_gpa) {
        *slot = reinterpret_cast<ULONGLONG>(g_real_gpa);
    }
    VirtualProtect(slot, sizeof *slot, old, &old);
    return true;
}
// In a child started with `--child fallback`: the shim set from .CRT$XCAB,
// which sorts after the runtime's .CRT$XCA marker and before .CRT$XCB, so the
// window entry runs with it.
int g_xcab_step = -1, g_xcab_saw_window = -1, g_xcab_patched = -1;
void ForceFallback() {
    g_xcab_step = ++g_step;
    g_xcab_saw_window = g_reserved.ran ? 1 : 0;
    const char* cmd = GetCommandLineA();
    for (const char* p = cmd; *p; ++p) {
        static const char kWant[] = "--child fallback";
        std::size_t i = 0;
        while (kWant[i] && p[i] == kWant[i]) ++i;
        if (!kWant[i]) {
            g_xcab_patched = SetGpa(true) ? 1 : 0;
            return;
        }
    }
}
__attribute__((section(".CRT$XCAB"), used)) void (*const g_force_fallback)() = &ForceFallback;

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

// ---- stage C (WC0-p): a window and its messages on the window stack ------------------------------

bool OnWindowStack(std::uint32_t word) { return word >= kStackLo && word < kStackHi; }
bool RangeIs(std::uint64_t lo, std::uint64_t hi, bool opened, char* why, std::size_t n);   // below
const char* StateName(DWORD s);                                                            // below

// The word of a local in the calling frame; 0 when it lies outside the window.
__attribute__((noinline)) std::uint32_t HereWord() {
    volatile char here = 0;
    std::uint32_t w = 0;
    return WordOf(&here, &w) ? w : 0;
}

struct WinCase {
    HWND hwnd = nullptr;
    DWORD create_err = 0;
    std::uint32_t w_nccreate = 0, w_create = 0, w_poschanging = 0, w_posted = 0, w_sent = 0, w_timer = 0, w_destroy = 0;
    int thrown = 0, timers = 0, destroyed = 0;
    Limits during{};
};
WinCase* g_win = nullptr;
int g_fault_in = 0;   // the children: 1 fault in WM_CREATE (a callback), 2 in the posted message (dispatched)
constexpr UINT kPosted = WM_USER + 1, kSent = WM_USER + 2, kThrow = WM_USER + 3;
const wchar_t kClass[] = L"based_start_win_probe";

LRESULT CALLBACK ProbeWndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    WinCase* const c = g_win;
    const std::uint32_t w = HereWord();
    switch (m) {
    case WM_NCCREATE: if (c) c->w_nccreate = w; break;
    case WM_CREATE:
        if (c) c->w_create = w;
        if (g_fault_in == 1) (void)DeepFault(2);
        break;
    case WM_WINDOWPOSCHANGING: if (c && !c->w_poschanging) c->w_poschanging = w; break;
    case kPosted:
        if (c) c->w_posted = w;
        if (g_fault_in == 2) (void)DeepFault(2);
        return 0;
    case kSent: if (c) c->w_sent = w; return 0;
    case kThrow: if (c) ThrowCatch(&c->thrown); return 0;
    case WM_TIMER:
        if (c) c->w_timer = w, ++c->timers;
        KillTimer(h, wp);
        return 0;
    case WM_DESTROY: if (c) c->w_destroy = w, c->destroyed = 1; break;
    default: break;
    }
    return DefWindowProcW(h, m, wp, lp);
}

bool RegisterProbeClass() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = &ProbeWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);   // the executable's: the real hinstance
    wc.lpszClassName = kClass;
    return RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

// A hidden window, small and off the screen: never shown.
HWND HiddenWindow() {
    return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClass, L"based_start_win", WS_POPUP, -32000, -32000, 64, 64,
                           nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
}

// Pump this thread's messages until `done` or `ms` pass.
void Pump(DWORD ms, const volatile int* done) {
    const ULONGLONG until = GetTickCount64() + ms;
    for (;;) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if ((done && *done) || GetTickCount64() >= until) return;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
    }
}

void WindowOnPlaced(void* p) {
    auto* c = static_cast<WinCase*>(p);
    g_win = c;
    if (!RegisterProbeClass()) {
        c->create_err = GetLastError();
        return;
    }
    c->hwnd = HiddenWindow();
    if (!c->hwnd) {
        c->create_err = GetLastError();
        g_win = nullptr;
        return;
    }
    c->during = ReadLimits();
    SetWindowPos(c->hwnd, nullptr, -32000, -32000, 48, 48, SWP_NOZORDER | SWP_NOACTIVATE);   // a callback: WM_WINDOWPOSCHANGING
    PostMessageW(c->hwnd, kPosted, 0, 0);
    SendMessageW(c->hwnd, kSent, 0, 0);
    SendMessageW(c->hwnd, kThrow, 0, 0);
    SetTimer(c->hwnd, 1, 10, nullptr);
    Pump(3000, &c->timers);
    DestroyWindow(c->hwnd);
    Pump(50, nullptr);
    g_win = nullptr;
}

// ---- stage C: a Direct3D 11 device and a present on the window stack -----------------------------

struct D3DCase {
    HRESULT create = E_FAIL, present = E_FAIL, clear_rtv = E_FAIL;
    D3D_FEATURE_LEVEL level{};
    std::uint32_t word = 0;
    char adapter[128] = "";
    unsigned vendor = 0, device = 0;
    DWORD window_err = 0;
};
template <class T> void Release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}
void D3DOnPlaced(void* p) {
    auto* c = static_cast<D3DCase*>(p);
    c->word = HereWord();
    if (!RegisterProbeClass()) {
        c->window_err = GetLastError();
        return;
    }
    HWND hwnd = HiddenWindow();
    if (!hwnd) {
        c->window_err = GetLastError();
        return;
    }
    // render_d3d11.cpp's description (BOF3X_SWAP unset): one DISCARD buffer.
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1;
    sd.BufferDesc.Width = 64;
    sd.BufferDesc.Height = 64;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    IDXGISwapChain* swap = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    c->create = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 3,
                                              D3D11_SDK_VERSION, &sd, &swap, &dev, &c->level, &ctx);
    if (SUCCEEDED(c->create)) {
        IDXGIDevice* dxgi = nullptr;
        if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi)))) {
            IDXGIAdapter* adapter = nullptr;
            DXGI_ADAPTER_DESC desc{};
            if (SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc))) {
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, c->adapter, sizeof c->adapter, nullptr, nullptr);
                c->vendor = desc.VendorId;
                c->device = desc.DeviceId;
            }
            Release(adapter);
            Release(dxgi);
        }
        ID3D11Texture2D* back = nullptr;
        ID3D11RenderTargetView* rtv = nullptr;
        c->clear_rtv = swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back));
        if (SUCCEEDED(c->clear_rtv)) c->clear_rtv = dev->CreateRenderTargetView(back, nullptr, &rtv);
        if (SUCCEEDED(c->clear_rtv)) {
            const float colour[4] = {0.f, 0.f, 0.f, 1.f};
            ctx->OMSetRenderTargets(1, &rtv, nullptr);
            ctx->ClearRenderTargetView(rtv, colour);
        }
        c->present = swap->Present(0, 0);
        if (ctx) ctx->ClearState();
        Release(rtv);
        Release(back);
    }
    Release(swap);
    Release(ctx);
    Release(dev);
    DestroyWindow(hwnd);
    Pump(50, nullptr);
}

// ---- stage C: DirectInput on the window stack ----------------------------------------------------

struct DInputCase {
    HRESULT create8 = E_FAIL, device8 = E_FAIL, format8 = E_FAIL, coop8 = E_FAIL, acquire8 = E_FAIL, state8 = E_FAIL;
    HRESULT create7 = E_FAIL, device7 = E_FAIL, create7_word = E_FAIL;
    void* hinstance = nullptr;
    std::uint32_t word = 0;
    DWORD window_err = 0;
    bool have7 = false;
};
void DInputOnPlaced(void* p) {
    auto* c = static_cast<DInputCase*>(p);
    c->word = HereWord();
    if (!RegisterProbeClass()) {
        c->window_err = GetLastError();
        return;
    }
    HWND hwnd = HiddenWindow();
    if (!hwnd) {
        c->window_err = GetLastError();
        return;
    }
    HINSTANCE const hinst = GetModuleHandleW(nullptr);
    c->hinstance = hinst;
    IDirectInput8W* di = nullptr;
    c->create8 = DirectInput8Create(hinst, DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&di), nullptr);
    if (SUCCEEDED(c->create8) && di) {
        IDirectInputDevice8W* kb = nullptr;
        c->device8 = di->CreateDevice(GUID_SysKeyboard, &kb, nullptr);
        if (SUCCEEDED(c->device8) && kb) {
            c->format8 = kb->SetDataFormat(&c_dfDIKeyboard);
            c->coop8 = kb->SetCooperativeLevel(hwnd, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND);
            c->acquire8 = kb->Acquire();
            BYTE keys[256];
            c->state8 = kb->GetDeviceState(sizeof keys, keys);
            kb->Unacquire();
            kb->Release();
        }
        di->Release();
    }
    // The game's form (d_input.cpp OpenDirectInput): dinput.dll's DirectInputCreateA, version 0x0700.
    using CreateA = HRESULT(WINAPI*)(HINSTANCE, DWORD, void**, IUnknown*);
    if (HMODULE dll = LoadLibraryA("dinput.dll")) {
        if (auto create = reinterpret_cast<CreateA>(reinterpret_cast<void*>(GetProcAddress(dll, "DirectInputCreateA")))) {
            c->have7 = true;
            IUnknown* d7 = nullptr;
            c->create7 = create(hinst, 0x0700, reinterpret_cast<void**>(&d7), nullptr);
            if (SUCCEEDED(c->create7) && d7) {
                // IDirectInputA::CreateDevice is the vtable's fourth entry (+0x18 on x86-64).
                using CreateDev = HRESULT(STDMETHODCALLTYPE*)(IUnknown*, REFGUID, IUnknown**, IUnknown*);
                IUnknown* kb = nullptr;
                c->device7 = reinterpret_cast<CreateDev const*>(*reinterpret_cast<void* const* const*>(d7))[3](d7, GUID_SysKeyboard, &kb, nullptr);
                if (kb) kb->Release();
                d7->Release();
            }
            IUnknown* bad = nullptr;
            c->create7_word = create(reinterpret_cast<HINSTANCE>(static_cast<std::uintptr_t>(0x400000)), 0x0700,
                                     reinterpret_cast<void**>(&bad), nullptr);
            if (bad) bad->Release();
        }
    }
    DestroyWindow(hwnd);
    Pump(50, nullptr);
}

// ---- stage C: what lies below 4 GB -------------------------------------------------------------

void SayLow4G() {
    unsigned n = 0;
    std::uint64_t bytes = 0;
    for (std::uint64_t a = 0x10000; a < 0x100000000ull;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m)) break;
        const auto lo = reinterpret_cast<std::uintptr_t>(m.BaseAddress);
        if (m.State != MEM_FREE) {
            char name[MAX_PATH] = "";
            if (m.Type == MEM_IMAGE) GetModuleFileNameA(static_cast<HMODULE>(m.AllocationBase), name, sizeof name);
            Say("  0x%08llX  0x%09llX bytes  %s %s%s%s", U(lo), U(m.RegionSize), StateName(m.State),
                m.Type == MEM_IMAGE ? "image" : m.Type == MEM_MAPPED ? "mapped" : "private", *name ? " " : "", name);
            ++n;
            bytes += m.RegionSize;
        }
        a = lo + m.RegionSize;
    }
    Say("  %u ranges below 4 GB, 0x%llX bytes reserved or committed", n, U(bytes));
}

// ---- stage C: CET, the extended DLL characteristics ----------------------------------------------

// IMAGE_DLLCHARACTERISTICS_EX from a PE file's debug directory (type 20,
// IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS): found, and its value.
bool ReadExCharacteristics(const char* path, bool* found, DWORD* value) {
    *found = false;
    *value = 0;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    HANDLE m = CreateFileMappingA(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
    const auto* view = m ? static_cast<const std::uint8_t*>(MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0)) : nullptr;
    bool ok = false;
    if (view) {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(view);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(view + dos->e_lfanew);
        if (dos->e_magic == IMAGE_DOS_SIGNATURE && nt->Signature == IMAGE_NT_SIGNATURE &&
            nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
            ok = true;
            const IMAGE_DATA_DIRECTORY& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
            const auto* sec = IMAGE_FIRST_SECTION(nt);
            for (unsigned s = 0; dd.VirtualAddress && s < nt->FileHeader.NumberOfSections; ++s) {
                if (dd.VirtualAddress < sec[s].VirtualAddress || dd.VirtualAddress >= sec[s].VirtualAddress + sec[s].SizeOfRawData)
                    continue;
                const auto* e = reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(view + sec[s].PointerToRawData +
                                                                              (dd.VirtualAddress - sec[s].VirtualAddress));
                for (unsigned i = 0; i < dd.Size / sizeof *e; ++i)
                    if (e[i].Type == 20 && e[i].SizeOfData >= 4) {
                        *found = true;
                        *value = *reinterpret_cast<const DWORD*>(view + e[i].PointerToRawData);
                    }
            }
        }
        UnmapViewOfFile(view);
    }
    if (m) CloseHandle(m);
    CloseHandle(f);
    return ok;
}

}  // namespace

// ---- stage C: a task switch as the game's: rsp saved, rsp loaded, ret on the other stack -------
// ProbeSwap(save, load): the callee-saved registers pushed on this stack, rsp
// stored to *save, rsp = load, the other stack's registers popped, ret there.
// No unwind data, as a switch the system never unwinds through.
extern "C" void ProbeSwap(void** save, void* load);
__asm__(".text\n"
        ".p2align 4\n"
        ".globl ProbeSwap\n"
        "ProbeSwap:\n"
        "  pushq %rbp\n  pushq %rbx\n  pushq %rdi\n  pushq %rsi\n"
        "  pushq %r12\n  pushq %r13\n  pushq %r14\n  pushq %r15\n"
        "  subq $168, %rsp\n"
        "  movdqu %xmm6, 0(%rsp)\n  movdqu %xmm7, 16(%rsp)\n  movdqu %xmm8, 32(%rsp)\n  movdqu %xmm9, 48(%rsp)\n"
        "  movdqu %xmm10, 64(%rsp)\n  movdqu %xmm11, 80(%rsp)\n  movdqu %xmm12, 96(%rsp)\n  movdqu %xmm13, 112(%rsp)\n"
        "  movdqu %xmm14, 128(%rsp)\n  movdqu %xmm15, 144(%rsp)\n"
        "  movq %rsp, (%rcx)\n"
        "  movq %rdx, %rsp\n"
        "  movdqu 0(%rsp), %xmm6\n  movdqu 16(%rsp), %xmm7\n  movdqu 32(%rsp), %xmm8\n  movdqu 48(%rsp), %xmm9\n"
        "  movdqu 64(%rsp), %xmm10\n  movdqu 80(%rsp), %xmm11\n  movdqu 96(%rsp), %xmm12\n  movdqu 112(%rsp), %xmm13\n"
        "  movdqu 128(%rsp), %xmm14\n  movdqu 144(%rsp), %xmm15\n"
        "  addq $168, %rsp\n"
        "  popq %r15\n  popq %r14\n  popq %r13\n  popq %r12\n"
        "  popq %rsi\n  popq %rdi\n  popq %rbx\n  popq %rbp\n"
        "  retq\n");

namespace {

void* g_main_sp = nullptr;
void* g_task_sp = nullptr;
volatile std::uint32_t g_task_word = 0;
volatile int g_task_rounds = 0;
[[noreturn]] void TaskEntry() {
    for (;;) {
        g_task_word = HereWord();
        g_task_rounds = g_task_rounds + 1;
        ProbeSwap(&g_task_sp, g_main_sp);
    }
}
// A fresh task's stack below `top` (16-aligned): the frame ProbeSwap pops,
// then TaskEntry as the address its ret takes, then a null return address for
// TaskEntry at an rsp of 8 mod 16, as after a call, with 32 bytes of home space.
void* NewTask(std::uint8_t* top) {
    auto* entry_rsp = reinterpret_cast<std::uint64_t*>(top - 40);
    entry_rsp[0] = 0;
    entry_rsp[-1] = reinterpret_cast<std::uint64_t>(&TaskEntry);
    std::uint8_t* load = reinterpret_cast<std::uint8_t*>(entry_rsp - 1) - 8 * 8 - 168;
    std::memset(load, 0, 8 * 8 + 168);
    return load;
}
void TaskSwitchOnPlaced(void* p) {
    auto* r = static_cast<int*>(p);
    // The first of the window stack's four task slices (0x40000 each) holds the task.
    g_task_sp = NewTask(At(kStackLo + 0x40000));
    for (int i = 0; i < 3; ++i) ProbeSwap(&g_main_sp, g_task_sp);
    *r = g_task_rounds == 3 && g_task_word >= kStackLo && g_task_word < kStackLo + 0x40000 ? 1 : 2;
}

// ---- children: the cases that end a process -----------------------------------------------------

LONG WINAPI ProbeFilter(EXCEPTION_POINTERS* ep) {
    // Engine_Main's Unhandled stands here: it ends the process with its own code.
    const DWORD code = ep->ExceptionRecord->ExceptionCode;
    TerminateProcess(GetCurrentProcess(), code == 0xC0000005u ? 0x5EF1u : code == 0xC00000FDu ? 0x5EF6u : 0x5EF2u);
    return EXCEPTION_EXECUTE_HANDLER;
}

// The crash reporter's shape (crash_win32.cpp): a vectored handler, first; here
// it ends the process with a code that says it ran and what it saw.
LONG CALLBACK EndingHandler(EXCEPTION_POINTERS* ep) {
    const DWORD code = ep->ExceptionRecord->ExceptionCode;
    TerminateProcess(GetCurrentProcess(), code == 0xC0000005u ? 0x5EF3u : code == 0xC00000FDu ? 0x5EF4u : 0x5EF5u);
    return EXCEPTION_CONTINUE_SEARCH;
}

// Recursion with 1 KB frames until the stack ends.
volatile int g_never = 0;
__attribute__((noinline)) int Eat(int n) {
    volatile char pad[1024];
    pad[0] = static_cast<char>(n);
    if (g_never) return 0;
    return Eat(n + 1) + pad[0];
}
struct Overflow {
    bool guarantee = false, grown = false;
    const char* path = nullptr;   // the stack's lowest pages and the thread block, written for the parent
};
// The regions of words [kStackGuard.lo, kStackLo + 0x30000) and the thread block's
// StackLimit and GuaranteedStackBytes (TEB + 0x1748 on x86-64), to `path`.
void WriteStackBottom(const char* path, const char* when) {
    FILE* f = path ? std::fopen(path, "a") : nullptr;
    if (!f) return;
    const NT_TIB* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    std::uint32_t lim = 0;
    WordOf(tib->StackLimit, &lim);
    std::fprintf(f, "%s: StackLimit word 0x%X, GuaranteedStackBytes 0x%lX\n", when, (unsigned)lim,
                 (unsigned long)*reinterpret_cast<const ULONG*>(reinterpret_cast<const char*>(NtCurrentTeb()) + 0x1748));
    for (std::uint64_t a = layout::kStackGuard.lo; a < kStackLo + 0x30000ull;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(static_cast<std::uint32_t>(a)), &m, sizeof m)) break;
        const std::uint64_t end = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize - bof3::image::g_window;
        std::fprintf(f, "  words 0x%06llX..0x%06llX %s, protect 0x%lX%s\n", U(a), U(end), StateName(m.State), m.Protect,
                     (m.Protect & PAGE_GUARD) ? " (PAGE_GUARD)" : "");
        a = end;
    }
    std::fclose(f);
}
void OverflowOnStack(void* p) {
    const auto* o = static_cast<const Overflow*>(p);
    WriteStackBottom(o->path, "before");
    if (o->grown) {
        // The window stack reshaped as a thread's growable stack: the top 128 KB
        // committed, a guard page under it, the rest decommitted, StackLimit at
        // the committed bottom; DeallocationStack stays the window stack's bottom.
        const std::uint32_t keep = kStackHi - 0x20000;
        VirtualFree(At(kStackLo), keep - 0x1000 - kStackLo, MEM_DECOMMIT);
        DWORD old = 0;
        VirtualProtect(At(keep - 0x1000), 0x1000, PAGE_READWRITE | PAGE_GUARD, &old);
        reinterpret_cast<NT_TIB*>(NtCurrentTeb())->StackLimit = At(keep);
    }
    if (o->guarantee) {
        ULONG bytes = 0x10000;
        if (!SetThreadStackGuarantee(&bytes)) TerminateProcess(GetCurrentProcess(), 0x5EF7u);
    }
    if (o->grown || o->guarantee) WriteStackBottom(o->path, o->guarantee ? "after SetThreadStackGuarantee" : "after the reshape");
    (void)Eat(0);
}

void UnhandledFault(void*) { (void)DeepFault(4); }
void UnhandledThrow(void*) {
    volatile int v = Deep(4);
    (void)v;
}

void LookAndCount(void* p) { Look(p); }

// `--child fallback FILE`: the window the .CRT$XCB entry took with VirtualAlloc2
// not found, written to FILE for the parent; exit 0 when it is right.
int FallbackChild(const char* path) {
    FILE* out = path ? std::fopen(path, "w") : nullptr;
    if (!out) return 0x13;
    const std::uint64_t w = g_reserved.window.base;
    OnStack o;
    const bool ran = w && !g_reserved.stack_error && bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &LookAndCount, &o);
    char why[160] = "";
    const bool rows = w && RangeIs(kStackLo, kStackHi, true, why, sizeof why) && RangeIs(layout::kGame.lo, layout::kGame.hi, true, why, sizeof why) &&
                      RangeIs(layout::kStub.lo, layout::kStub.hi, false, why, sizeof why);
    std::fprintf(out, "steps: .CRT$XCAB %d (saw the window entry's record: %d; the shim set: %d), .CRT$XCC %d\n", g_xcab_step,
                 g_xcab_saw_window, g_xcab_patched, g_xcc_step);
    std::fprintf(out, "VirtualAlloc2 lookups refused by the shim: %ld\n", static_cast<long>(g_va2_refused));
    std::fprintf(out, "the window: base 0x%llX, hint 0x%llX, error %d; image error %lu, stack error %lu\n", U(w),
                 U(g_reserved.window.hint), g_reserved.window.error, (unsigned long)g_reserved.image_error,
                 (unsigned long)g_reserved.stack_error);
    std::fprintf(out, "on the window stack: %s, a local at word 0x%X; the stack, .game and .stub as the table says: %s%s\n",
                 ran ? "ran" : "did not run", (unsigned)o.local_word, rows ? "yes" : "no: ", why);
    std::fclose(out);
    const bool ok = g_xcab_patched == 1 && g_xcab_saw_window == 0 && g_va2_refused >= 1 && w && w % layout::kWindowBytes == 0 &&
                    w >= layout::kWindowBytes && g_reserved.window.hint == 0 && g_reserved.image_error == 0 && ran &&
                    OnWindowStack(o.local_word) && rows;
    return ok ? 0 : 0x20;
}

int Child(const char* mode, const char* path) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (std::strcmp(mode, "fallback") == 0) return FallbackChild(path);
    if (!g_reserved.window.base || g_reserved.stack_error) return 0x10;
    if (std::strcmp(mode, "task") == 0) {
        int r = 0;
        if (!bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &TaskSwitchOnPlaced, &r)) return 0x11;
        return r == 1 ? 0 : 0x21;
    }
    if (std::strncmp(mode, "wndproc", 7) == 0) {
        SetUnhandledExceptionFilter(&ProbeFilter);
        g_fault_in = std::strstr(mode, "create") ? 1 : 2;
        WinCase c;
        if (!bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &WindowOnPlaced, &c)) return 0x11;
        return c.hwnd ? 0x12 : 0x14;   // 0x14: CreateWindowEx failed and returned, the fault swallowed
    }
    if (std::strncmp(mode, "overflow", 8) == 0) {
        if (std::strstr(mode, "-vh")) AddVectoredExceptionHandler(1, &EndingHandler);
        if (std::strstr(mode, "-filter")) SetUnhandledExceptionFilter(&ProbeFilter);
        Overflow o;
        o.path = std::strstr(mode, "-own") ? nullptr : path;
        o.guarantee = std::strstr(mode, "-guarantee") != nullptr;
        o.grown = std::strstr(mode, "-grown") != nullptr;
        if (std::strstr(mode, "-own")) {
            o.grown = false;
            OverflowOnStack(&o);
            return 0x12;
        }
        if (!bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &OverflowOnStack, &o)) return 0x11;
        return 0x12;
    }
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

DWORD RunChild(const char* mode, const char* path = nullptr) {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, sizeof exe);
    char cmd[3 * MAX_PATH];
    std::snprintf(cmd, sizeof cmd, "\"%s\" --child %s%s%s%s", exe, mode, path ? " \"" : "", path ? path : "", path ? "\"" : "");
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
    case 0x5EF6u: return "the filter ran, for STATUS_STACK_OVERFLOW";
    case 0x5EF3u: return "the vectored handler ran, for an access violation";
    case 0x5EF4u: return "the vectored handler ran, for STATUS_STACK_OVERFLOW";
    case 0x5EF5u: return "the vectored handler ran, for another code";
    case 0x5EF7u: return "SetThreadStackGuarantee refused";
    case 0xC00000FDu: return "STATUS_STACK_OVERFLOW: ended with the code, no handler of ours";
    case 0: return "exit 0: the case passed";
    case 0x13: return "the child could not write its answer";
    case 0x14: return "CreateWindowEx returned: the fault in the callback was swallowed";
    case 0x20: return "the fallback's window not as asked";
    case 0x21: return "the task switch returned wrong";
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

    Say("-- stage C (WC0-p): a window and its messages on the window stack");
    {
        WinCase c;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &WindowOnPlaced, &c);
        const Limits after = ReadLimits();
        Line("window: created there, hidden", c.hwnd != nullptr && OnWindowStack(c.w_nccreate) && OnWindowStack(c.w_create),
             "error %lu; WM_NCCREATE at word 0x%X, WM_CREATE at word 0x%X (the system's callbacks)", (unsigned long)c.create_err,
             (unsigned)c.w_nccreate, (unsigned)c.w_create);
        Line("  the thread block's limits in the run", c.during.base == At(kStackHi) && c.during.limit == At(kStackLo),
             "StackBase %p StackLimit %p after CreateWindowEx", c.during.base, c.during.limit);
        Line("  WM_WINDOWPOSCHANGING (a callback) there", OnWindowStack(c.w_poschanging), "word 0x%X", (unsigned)c.w_poschanging);
        Line("  a posted message dispatched there", OnWindowStack(c.w_posted), "word 0x%X", (unsigned)c.w_posted);
        Line("  a sent message there", OnWindowStack(c.w_sent), "word 0x%X", (unsigned)c.w_sent);
        Line("  a timer's message pumped there", c.timers >= 1 && OnWindowStack(c.w_timer), "%d WM_TIMER, word 0x%X", c.timers,
             (unsigned)c.w_timer);
        Line("  a C++ throw caught in the window procedure", c.thrown == 1, "result %d", c.thrown);
        Line("  destroyed there; the limits restored after", c.destroyed == 1 && OnWindowStack(c.w_destroy) && Same(before, after),
             "WM_DESTROY at word 0x%X", (unsigned)c.w_destroy);
    }

    Say("-- stage C: a Direct3D 11 device and one present on the window stack");
    {
        D3DCase c;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &D3DOnPlaced, &c);
        Say("  the adapter: %s (vendor 0x%04X, device 0x%04X)", c.adapter, c.vendor, c.device);
        Line("d3d11: device and swap chain made there", SUCCEEDED(c.create) && OnWindowStack(c.word),
             "hr 0x%08lX, feature level 0x%X, the caller's local at word 0x%X; window error %lu",
             static_cast<unsigned long>(c.create), static_cast<unsigned>(c.level), (unsigned)c.word, (unsigned long)c.window_err);
        Line("  a clear of the back buffer", SUCCEEDED(c.clear_rtv), "hr 0x%08lX", static_cast<unsigned long>(c.clear_rtv));
        Line("  one Present there", SUCCEEDED(c.present), "hr 0x%08lX%s", static_cast<unsigned long>(c.present),
             c.present == DXGI_STATUS_OCCLUDED ? " (DXGI_STATUS_OCCLUDED: the window is hidden)" : "");
    }

    Say("-- stage C: DirectInput on the window stack");
    {
        DInputCase c;
        bof3::os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &DInputOnPlaced, &c);
        Line("dinput8: DirectInput8Create, the real hinstance", c.create8 == DI_OK && OnWindowStack(c.word),
             "hr 0x%08lX with the executable's handle %p; the caller's local at word 0x%X", static_cast<unsigned long>(c.create8),
             c.hinstance, (unsigned)c.word);
        Line("  the keyboard: created, format, cooperative level", c.device8 == DI_OK && c.format8 == DI_OK && c.coop8 == DI_OK,
             "hr 0x%08lX, 0x%08lX, 0x%08lX", static_cast<unsigned long>(c.device8), static_cast<unsigned long>(c.format8),
             static_cast<unsigned long>(c.coop8));
        Line("  acquired and read", SUCCEEDED(c.acquire8) && SUCCEEDED(c.state8), "Acquire 0x%08lX, GetDeviceState 0x%08lX",
             static_cast<unsigned long>(c.acquire8), static_cast<unsigned long>(c.state8));
        Line("dinput: DirectInputCreateA 0x0700 (the game's form)", c.have7 && c.create7 == DI_OK && c.device7 == DI_OK,
             "dinput.dll %s; hr 0x%08lX; CreateDevice(GUID_SysKeyboard) 0x%08lX", c.have7 ? "found" : "NOT found",
             static_cast<unsigned long>(c.create7), static_cast<unsigned long>(c.device7));
        Say("  (said, not counted) DirectInputCreateA with the word 0x400000 as the hinstance: hr 0x%08lX",
            static_cast<unsigned long>(c.create7_word));
    }

    Say("-- stage C: below 4 GB in this process, the driver and DirectInput loaded (VirtualQuery)");
    SayLow4G();

    Say("-- stage C: the fallback window method (VirtualAlloc2 not found)");
    {
        const bool shimmed = SetGpa(true);
        const LONG refused_before = g_va2_refused;
        const bof3::os::AddrWindow fb = bof3::os::ReserveAddrWindow();
        SetGpa(false);
        Line("fallback: os::ReserveAddrWindow, in this process", shimmed && g_va2_refused == refused_before + 1 && fb.base &&
                                                                    fb.base % layout::kWindowBytes == 0 && fb.base >= layout::kWindowBytes &&
                                                                    fb.hint == 0 && fb.base != w,
             "the lookup refused %ld time(s); base 0x%llX, hint 0x%llX, error %d; released", static_cast<long>(g_va2_refused - refused_before),
             U(fb.base), U(fb.hint), fb.error);
        if (fb.base) VirtualFree(reinterpret_cast<void*>(fb.base), 0, MEM_RELEASE);
        char dir[MAX_PATH], path[MAX_PATH];
        GetTempPathA(sizeof dir, dir);
        std::snprintf(path, sizeof path, "%sbased_start_win_fallback_%lu.txt", dir, GetCurrentProcessId());
        const DWORD code = RunChild("fallback", path);
        if (FILE* f = std::fopen(path, "r")) {
            char line[512];
            while (std::fgets(line, sizeof line, f)) {
                line[std::strcspn(line, "\n")] = 0;
                Say("  child: %s", line);
            }
            std::fclose(f);
        }
        DeleteFileA(path);
        Line("fallback: the .CRT$XCB entry's window, in a child", code == 0, "exit 0x%08lX: %s", code, CodeName(code));
    }

    Say("-- stage C: CET (IMAGE_DLLCHARACTERISTICS_EX, the user shadow stack)");
    {
        char exe[MAX_PATH], dll[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, sizeof exe);
        GetModuleFileNameA(reinterpret_cast<HMODULE>(&__ImageBase), dll, sizeof dll);
        bool exe_found = false, dll_found = false;
        DWORD exe_ex = 0, dll_ex = 0;
        const bool exe_read = ReadExCharacteristics(exe, &exe_found, &exe_ex);
        const bool dll_read = ReadExCharacteristics(dll, &dll_found, &dll_ex);
        constexpr DWORD kCetCompat = 0x1;   // IMAGE_DLLCHARACTERISTICS_EX_CET_COMPAT
        Line("CET: the exe does not set CETCOMPAT", exe_read && !(exe_ex & kCetCompat),
             "the debug directory's type 20 entry %s; IMAGE_DLLCHARACTERISTICS_EX 0x%lX", exe_found ? "present" : "absent",
             (unsigned long)exe_ex);
        Line("  the DLL does not set CETCOMPAT", dll_read && !(dll_ex & kCetCompat), "type 20 %s; 0x%lX", dll_found ? "present" : "absent",
             (unsigned long)dll_ex);
        PROCESS_MITIGATION_USER_SHADOW_STACK_POLICY ss{};
        const bool got = GetProcessMitigationPolicy(GetCurrentProcess(), ProcessUserShadowStackPolicy, &ss, sizeof ss);
        using AvailFn = BOOL(WINAPI*)(DWORD);
        auto avail = reinterpret_cast<AvailFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                                                                                     "IsUserCetAvailableInEnvironment")));
        const int cet_here = avail ? (avail(0 /* USER_CET_ENVIRONMENT_WIN32_PROCESS */) ? 1 : 0) : -1;
        Line("  user shadow stacks off in this process", got && !ss.EnableUserShadowStack,
             "policy %s: EnableUserShadowStack %u, strict %u, audit %u; IsUserCetAvailableInEnvironment %d", got ? "read" : "unread",
             (unsigned)ss.EnableUserShadowStack, (unsigned)ss.EnableUserShadowStackStrictMode, (unsigned)ss.AuditUserShadowStack,
             cet_here);
    }

    Say("-- stage C: a task switch on the window stack (rsp moved, ret on the other stack), in a child");
    {
        const DWORD code = RunChild("task");
        Line("task: three round trips between two slices", code == 0, "exit 0x%08lX: %s", code, CodeName(code));
    }

    Say("-- stage C: a stack overflow (each in a child; ok = a handler of ours ran)");
    {
        struct OverflowCase {
            const char* mode;
            const char* name;
        };
        const OverflowCase cases[] = {
            {"overflow-vh", "overflow, window stack, closed guard: reporter"},
            {"overflow-vh-guarantee", "  the same, SetThreadStackGuarantee(64 KB)"},
            {"overflow-filter", "overflow, window stack, closed guard: filter"},
            {"overflow-filter-guarantee", "  the same, SetThreadStackGuarantee(64 KB)"},
            {"overflow-vh-grown", "overflow, window stack with a guard page: reporter"},
            {"overflow-filter-grown", "  the same: filter"},
            {"overflow-vh-own", "control: overflow on the thread's own stack: reporter"},
        };
        char dir[MAX_PATH];
        GetTempPathA(sizeof dir, dir);
        for (const OverflowCase& k : cases) {
            char path[MAX_PATH];
            std::snprintf(path, sizeof path, "%sbased_start_win_%s_%lu.txt", dir, k.mode, GetCurrentProcessId());
            DeleteFileA(path);
            const DWORD code = RunChild(k.mode, path);
            const bool ours = code >= 0x5EF1u && code <= 0x5EF6u;
            Line(k.name, ours, "exit 0x%08lX: %s", code, CodeName(code));
            if (FILE* f = std::fopen(path, "r")) {
                char line[256];
                while (std::fgets(line, sizeof line, f)) {
                    line[std::strcspn(line, "\n")] = 0;
                    Say("    child: %s", line);
                }
                std::fclose(f);
            }
            DeleteFileA(path);
        }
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
        {"wndproc-create", "a fault in WM_CREATE (a callback): the filter", 0x5EF1u},
        {"wndproc-posted", "a fault in a dispatched message: the filter", 0x5EF1u},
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
    if (argc >= 3 && std::strcmp(argv[1], "--child") == 0) return Child(argv[2], argc >= 4 ? argv[3] : nullptr);
    return Main();
}

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_dllmain_step = ++g_step;
    return TRUE;
}
#endif
