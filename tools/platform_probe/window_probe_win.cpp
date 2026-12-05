// The window probe's Windows form (docs/platform-probes.md 6; docs/based-image-design.md
// 2.1, 2.3): window_probe.cpp's question asked of 64-bit Windows, and the two things only
// Windows adds to it. Can the process reserve one 4 GB window on a 4 GB boundary, and hold
// inside it, at `base + word`, the ranges the narrow build held below 4 GB (retired in stage D)? And can
// the main thread run on a stack inside that window - with the thread block's StackBase,
// StackLimit and DeallocationStack set as a fiber switch sets them - so that the system's
// unwinder accepts the frames there?
// Layout constants only; no game data. Not a player file.
//
// A separate file, not an #ifdef in window_probe.cpp: the POSIX form is signals, mmap and
// mprotect throughout, and this form's window methods, placed stack and child processes
// have no POSIX meaning. The layout constants, the code-word lookup and the counted lines
// are window_probe.cpp's, copied: keep the two in step.
//
// x86-64 only. The based image is a 64-bit question: on the 32-bit build a word is an
// address, so there is no window to place (docs/based-image-design.md 3).
//
// What it does, beyond window_probe.cpp's cases:
//   facts    Windows' build, the processor, the page size and allocation granularity, the
//            exe's linked and loaded base and its ASLR flags, every module's base, the
//            thread block's stack fields (DeallocationStack at TEB + 0x1478 checked
//            against VirtualQuery), and the ranges that lie below 4 GB in this process
//   window   three methods, each reported: (a) VirtualAlloc2 with MEM_ADDRESS_REQUIREMENTS
//            (alignment 4 GB) at the lowest-address hints 32 TB, 256 GB, 4 GB, none;
//            (b) 8 GB reserved, released, the aligned 4 GB inside reserved, retried;
//            (c) an 8 GB placeholder split at the boundaries (MEM_PRESERVE_PLACEHOLDER),
//            the ends released and the middle replaced by a reservation; the commit charge
//            the reservation costs, measured
//   faults   by a vectored exception handler: the access is made by a small routine whose
//            faulting instruction the handler knows, and the handler moves rip past it
//   placed   the stack switch with the thread block's three fields set and restored: a C++
//            exception thrown 4 frames deep and caught on the window stack; a structured
//            access violation 4 frames deep reaching a frame-based handler (.seh_handler)
//            that unwinds to its frame by RtlUnwindEx; each tried first in a child process,
//            then here; the same two with the fields NOT set, in a child, as the control;
//            a touch near the stack's bottom on the committed stack; and, in a child, a
//            stack with a guard page grown by the system, with the fields set and not
//
// The answers are the text. A failed case is an answer: the program ends 0 when it ran to
// its end, and the last line says which counted lines failed.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <psapi.h>
#include <cpuid.h>

#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#if !defined(__x86_64__)
#error "window_probe_win: x86-64 only (the based image has no 32-bit meaning)"
#endif

// ---- the routines the handlers know (file scope: asm refers to them by name) -------------------

// A read or write of one byte at rcx (edx non-zero: write). Returns 0; when the access
// faults, the vectored handler sets rip to ProbeFaulted, which returns 1. Leaf routines
// with no stack use: no unwind data is needed, and none is used.
extern "C" int ProbeTouch(volatile void* p, int write);
extern "C" void ProbeReadAt();
extern "C" void ProbeWriteAt();
extern "C" void ProbeFaulted();
__asm__(".text\n"
        ".p2align 4\n"
        ".globl ProbeTouch\n"
        "ProbeTouch:\n"
        "  testl %edx, %edx\n"
        "  jnz ProbeWriteAt\n"
        ".globl ProbeReadAt\n"
        "ProbeReadAt:\n"
        "  movb (%rcx), %al\n"
        "  xorl %eax, %eax\n"
        "  ret\n"
        ".globl ProbeWriteAt\n"
        "ProbeWriteAt:\n"
        "  movb $0x5A, (%rcx)\n"
        "  xorl %eax, %eax\n"
        "  ret\n"
        ".globl ProbeFaulted\n"
        "ProbeFaulted:\n"
        "  movl $1, %eax\n"
        "  ret\n");

// The placed-stack switch: rsp = sp (16-aligned), 32 bytes of home space, fn(arg), and
// back. rbp holds the caller's rsp and is the frame register in the unwind data, so the
// routine unwinds as any framed function does.
extern "C" void SwitchAndCall(void* sp, void (*fn)(void*), void* arg);
__asm__(".text\n"
        ".p2align 4\n"
        ".globl SwitchAndCall\n"
        ".def SwitchAndCall; .scl 2; .type 32; .endef\n"
        "SwitchAndCall:\n"
        ".seh_proc SwitchAndCall\n"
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

// A frame with a frame-based exception handler (the language-specific handler of its
// unwind data, as __try would register). Calls fn(arg); returns 0 when fn returns, 1 when
// SehHandler caught a fault below it and unwound to this frame (RtlUnwindEx's return value
// lands in rax at SehResume, with rsp the establisher frame).
extern "C" int SehGuarded(void (*fn)(void*), void* arg);
extern "C" void SehResume();
extern "C" EXCEPTION_DISPOSITION SehHandler(EXCEPTION_RECORD* rec, void* frame, CONTEXT* ctx, DISPATCHER_CONTEXT* dc);
__asm__(".text\n"
        ".p2align 4\n"
        ".globl SehGuarded\n"
        ".def SehGuarded; .scl 2; .type 32; .endef\n"
        "SehGuarded:\n"
        ".seh_proc SehGuarded\n"
        ".seh_handler SehHandler, @except\n"
        "  subq $40, %rsp\n"
        ".seh_stackalloc 40\n"
        ".seh_endprologue\n"
        "  movq %rcx, %rax\n"
        "  movq %rdx, %rcx\n"
        "  callq *%rax\n"
        "  xorl %eax, %eax\n"
        ".globl SehResume\n"
        "SehResume:\n"
        "  addq $40, %rsp\n"
        "  retq\n"
        ".seh_endproc\n");

volatile DWORD g_seh_code = 0;
volatile ULONG_PTR g_seh_addr = 0;
volatile ULONG_PTR g_seh_frame = 0;

extern "C" EXCEPTION_DISPOSITION SehHandler(EXCEPTION_RECORD* rec, void* frame, CONTEXT* ctx, DISPATCHER_CONTEXT* dc) {
    if (rec->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    g_seh_code = rec->ExceptionCode;
    g_seh_addr = rec->NumberParameters >= 2 ? rec->ExceptionInformation[1] : 0;
    g_seh_frame = reinterpret_cast<ULONG_PTR>(frame);
    RtlUnwindEx(frame, reinterpret_cast<void*>(&SehResume), rec, reinterpret_cast<void*>(1), ctx, dc->HistoryTable);
    return ExceptionContinueSearch;   // not reached: RtlUnwindEx does not return
}

namespace {

constexpr std::uint64_t k4G = 0x100000000ull;

// The narrow build's layout (src/hook/exe_layout.h; src/hook/exe_host_posix.cpp), as in
// window_probe.cpp.
constexpr std::uint32_t kImageBase = 0x400000;
constexpr std::uint32_t kStubVa = 0x401000;     // .stub: Capcom's code range, the trap
constexpr std::uint32_t kGameVa = 0x5C4000;     // .rdata, .data, .bss
constexpr std::uint32_t kDataVa = 0x5DA000;
constexpr std::uint32_t kPoolVa = 0x93F000;     // .pool: the draw items, below 16 MB
constexpr std::uint32_t kPoolSize = 0x48000;
constexpr std::uint32_t kOwnVa = 0x987000;      // the image's end on POSIX
constexpr std::uint32_t kStackLo = 0x60000, kStackHi = 0x160000;   // a guard lies under kStackLo
constexpr std::uint32_t kGuardLo = 0x5C000;     // the design's 16 KB guard (based-image-design.md 2.2)
constexpr std::uint32_t kArenaWord = 0x80000000u;   // os/heap.h: [0x80000000, 4 GB) first
constexpr std::uint64_t kArenaBytes = 1ull << 30;
constexpr std::uint32_t kArenaCommit = 16u << 20;
constexpr std::uint32_t kElfWord = 0x10000000;  // where the narrow ELF lay: nothing under (B)

// The code words (docs/based-image-code-words.md), as in window_probe.cpp.
constexpr std::uint32_t kCodeTop = 0x7C000000u;
constexpr std::uint32_t kCodeLo = 0x401000, kCodeHi = 0x5C4000;
constexpr std::uint32_t kOwnPage = 0x1000, kOwnStride = 16;
constexpr std::uint32_t kBuckets = (kCodeHi - kCodeLo) / 16;

// The x64 thread block's DeallocationStack: the lowest address of the thread's stack
// reservation, read by the kernel's stack growth and by GetCurrentThreadStackLimits.
// Checked at start against VirtualQuery (the facts).
constexpr std::size_t kTebDeallocationStack = 0x1478;

std::string g_out;
int g_fail = 0;
std::uint64_t g_page = 0x1000;
std::uint64_t g_gran = 0x10000;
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

std::string ErrorText(DWORD e) {
    char msg[256] = "";
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, e, 0, msg, sizeof msg, nullptr);
    for (char* c = msg; *c; ++c)
        if (*c == '\r' || *c == '\n') *c = '\0';
    char buf[320];
    std::snprintf(buf, sizeof buf, "error %lu, %s", static_cast<unsigned long>(e), msg);
    return buf;
}

std::uint64_t PrivateUsage() {
    PROCESS_MEMORY_COUNTERS_EX c{};
    c.cb = sizeof c;
    if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&c), sizeof c)) return 0;
    return c.PrivateUsage;
}

const char* BaseName(const char* path) {
    const char* b = path;
    for (const char* c = path; *c; ++c)
        if (*c == '\\' || *c == '/') b = c + 1;
    return b;
}

// ---- the window ---------------------------------------------------------------------------------

using VirtualAlloc2Fn = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
VirtualAlloc2Fn g_va2 = nullptr;

void FindVirtualAlloc2() {
    if (HMODULE kb = GetModuleHandleA("kernelbase.dll")) g_va2 = reinterpret_cast<VirtualAlloc2Fn>(reinterpret_cast<void*>(GetProcAddress(kb, "VirtualAlloc2")));
}

void Release(void* p) {
    if (p) VirtualFree(p, 0, MEM_RELEASE);
}

// (a) VirtualAlloc2: 4 GB, no access, aligned to 4 GB, at or above `lowest` (0: anywhere).
std::uint8_t* ReserveAligned(std::uint64_t lowest, DWORD* err) {
    *err = 0;
    if (!g_va2) {
        *err = ERROR_PROC_NOT_FOUND;
        return nullptr;
    }
    MEM_ADDRESS_REQUIREMENTS req{};
    req.LowestStartingAddress = reinterpret_cast<PVOID>(lowest);
    req.HighestEndingAddress = nullptr;
    req.Alignment = k4G;
    MEM_EXTENDED_PARAMETER param{};
    param.Type = MemExtendedParameterAddressRequirements;
    param.Pointer = &req;
    void* p = g_va2(GetCurrentProcess(), nullptr, k4G, MEM_RESERVE, PAGE_NOACCESS, &param, 1);
    if (!p) *err = GetLastError();
    return static_cast<std::uint8_t*>(p);
}

// (b) 8 GB reserved anywhere, released, and the 4 GB on a boundary inside it reserved at
// its address; another thread may take the room between, so it is retried.
std::uint8_t* ReserveByRelease(int* tries, DWORD* err) {
    *err = 0;
    for (int t = 1; t <= 8; ++t) {
        *tries = t;
        void* p = VirtualAlloc(nullptr, 2 * k4G, MEM_RESERVE, PAGE_NOACCESS);
        if (!p) {
            *err = GetLastError();
            return nullptr;
        }
        const std::uint64_t base = (reinterpret_cast<std::uintptr_t>(p) + k4G - 1) & ~(k4G - 1);
        VirtualFree(p, 0, MEM_RELEASE);
        void* w = VirtualAlloc(reinterpret_cast<void*>(base), k4G, MEM_RESERVE, PAGE_NOACCESS);
        if (w == reinterpret_cast<void*>(base)) return static_cast<std::uint8_t*>(w);
        if (!w) *err = GetLastError();
        Release(w);
    }
    return nullptr;
}

// (c) An 8 GB placeholder, split at the 4 GB boundaries inside it, its ends released and
// the middle replaced by an ordinary reservation: no moment where the room is free.
std::uint8_t* ReserveByPlaceholder(std::string* why) {
    if (!g_va2) {
        *why = "no VirtualAlloc2";
        return nullptr;
    }
    const HANDLE self = GetCurrentProcess();
    void* p = g_va2(self, nullptr, 2 * k4G, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0);
    if (!p) {
        *why = "the placeholder: " + ErrorText(GetLastError());
        return nullptr;
    }
    const std::uint64_t lo = reinterpret_cast<std::uintptr_t>(p);
    const std::uint64_t base = (lo + k4G - 1) & ~(k4G - 1);
    if (base > lo) {
        if (!VirtualFree(p, base - lo, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER)) {
            *why = "the split below: " + ErrorText(GetLastError());
            Release(p);
            return nullptr;
        }
        VirtualFree(p, 0, MEM_RELEASE);
    }
    if (!VirtualFree(reinterpret_cast<void*>(base), k4G, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER)) {
        *why = "the split above: " + ErrorText(GetLastError());
        Release(reinterpret_cast<void*>(base));
        return nullptr;
    }
    VirtualFree(reinterpret_cast<void*>(base + k4G), 0, MEM_RELEASE);
    void* w = g_va2(self, reinterpret_cast<void*>(base), k4G, MEM_RESERVE | MEM_REPLACE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0);
    if (w != reinterpret_cast<void*>(base)) {
        *why = "the replacement: " + ErrorText(GetLastError());
        VirtualFree(reinterpret_cast<void*>(base), 0, MEM_RELEASE);
        Release(w);
        return nullptr;
    }
    return static_cast<std::uint8_t*>(w);
}

bool Above(const void* w) { return reinterpret_cast<std::uintptr_t>(w) >= k4G; }
bool Aligned(const void* w) { return (reinterpret_cast<std::uintptr_t>(w) & (k4G - 1)) == 0; }

bool ReserveWindow() {
    Say("-- the window: 4 GB, no access, on a 4 GB boundary");
    Say("  VirtualAlloc2 %s", g_va2 ? "found in kernelbase.dll" : "not found: methods (a) and (c) cannot run");
    const std::uint64_t charge0 = PrivateUsage();

    // (a)
    const std::uint64_t hints[] = {0x200000000000ull, 0x4000000000ull, k4G, 0};
    std::uint8_t* a = nullptr;
    for (const std::uint64_t hint : hints) {
        DWORD err = 0;
        std::uint8_t* w = ReserveAligned(hint, &err);
        if (!w) {
            Say("  (a) VirtualAlloc2, alignment 4 GB, lowest 0x%llx: refused (%s)", U(hint), ErrorText(err).c_str());
            continue;
        }
        Say("  (a) VirtualAlloc2, alignment 4 GB, lowest 0x%llx: landed at 0x%llx%s%s", U(hint), U(w), Above(w) ? "" : ", below 4 GB",
            Aligned(w) ? "" : ", NOT on a 4 GB boundary");
        if (!a && Above(w) && Aligned(w)) a = w;
        else Release(w);
    }
    Report(Kind::Info, "  (a) MEM_ADDRESS_REQUIREMENTS, 4 GB aligned", a != nullptr, "%s", a ? "a window above 4 GB on a boundary" : "no window");

    // (b)
    {
        int tries = 0;
        DWORD err = 0;
        std::uint8_t* w = ReserveByRelease(&tries, &err);
        if (w) Say("  (b) 8 GB reserved, released, 4 GB reserved inside: landed at 0x%llx (try %d)", U(w), tries);
        else Say("  (b) 8 GB reserved, released, 4 GB reserved inside: failed after %d tries (%s)", tries, ErrorText(err).c_str());
        Report(Kind::Info, "  (b) reserve, release, reserve inside", w && Above(w) && Aligned(w), "%s", w ? "a window above 4 GB on a boundary" : "no window");
        Release(w);
    }

    // (c)
    {
        std::string why;
        std::uint8_t* w = ReserveByPlaceholder(&why);
        if (w) Say("  (c) 8 GB placeholder split, the middle replaced: landed at 0x%llx", U(w));
        else Say("  (c) 8 GB placeholder split, the middle replaced: failed (%s)", why.c_str());
        Report(Kind::Info, "  (c) placeholder, split, replaced", w && Above(w) && Aligned(w), "%s", w ? "a window above 4 GB on a boundary, no race" : "no window");
        // Keep it if (a) gave nothing; else let it go.
        if (!a && w && Above(w) && Aligned(w)) {
            g_base = w;
            Say("  the cases run in (c)'s window");
        } else {
            Release(w);
        }
    }

    if (a) {
        g_base = a;
        Say("  the cases run in (a)'s window (the first hint that gave one)");
    }
    if (!g_base) {
        int tries = 0;
        DWORD err = 0;
        g_base = ReserveByRelease(&tries, &err);
        if (g_base) Say("  the cases run in (b)'s window");
    }
    const std::uint64_t b = reinterpret_cast<std::uintptr_t>(g_base);
    Report(Kind::Counted, "window reserved", g_base != nullptr, "base 0x%llx .. 0x%llx", U(b), U(b + k4G));
    if (!g_base) return false;
    Report(Kind::Info, "  above 4 GB", b >= k4G, "%s", b >= k4G ? "nothing of the window lies below 4 GB" : "the window overlaps the low 4 GB");
    Report(Kind::Info, "  on a 4 GB boundary", (b & (k4G - 1)) == 0, "so address - base is the address's low 32 bits");
    const std::uint64_t charge1 = PrivateUsage();
    Say("  commit charge (PrivateUsage): 0x%llx before the reservations, 0x%llx with the window held: %+lld bytes", U(charge0), U(charge1),
        static_cast<long long>(charge1) - static_cast<long long>(charge0));
    return true;
}

// Commit words lo..hi of the window read-write, rounded out to whole pages; says the rounding.
bool Open(std::uint32_t lo, std::uint32_t hi, const char* what) {
    const std::uint64_t a = Down(lo), z = Up(hi);
    if (a != lo || z != hi)
        Say("    %s: 0x%X..0x%X rounded to the page size 0x%llX: 0x%llX..0x%llX", what, lo, hi, U(g_page), U(a), U(z));
    if (!VirtualAlloc(const_cast<std::uint8_t*>(At(0)) + a, z - a, MEM_COMMIT, PAGE_READWRITE)) {
        Say("    %s: VirtualAlloc(MEM_COMMIT) failed: %s", what, ErrorText(GetLastError()).c_str());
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

volatile LONG g_armed = 0;
volatile ULONG_PTR g_fault_at = 0;
volatile DWORD g_fault_code = 0;
volatile ULONG_PTR g_fault_kind = 0;

LONG CALLBACK OnFault(EXCEPTION_POINTERS* ep) {
    const auto rip = static_cast<std::uintptr_t>(ep->ContextRecord->Rip);
    const bool ours = rip == reinterpret_cast<std::uintptr_t>(&ProbeReadAt) || rip == reinterpret_cast<std::uintptr_t>(&ProbeWriteAt);
    if (!g_armed || !ours) return EXCEPTION_CONTINUE_SEARCH;
    const EXCEPTION_RECORD* r = ep->ExceptionRecord;
    g_armed = 0;
    g_fault_code = r->ExceptionCode;
    g_fault_kind = r->NumberParameters >= 1 ? r->ExceptionInformation[0] : ~0ull;
    g_fault_at = r->NumberParameters >= 2 ? r->ExceptionInformation[1] : 0;
    ep->ContextRecord->Rip = reinterpret_cast<std::uintptr_t>(&ProbeFaulted);
    return EXCEPTION_CONTINUE_EXECUTION;
}

// Whether a read (or a write) at the word faults. On a fault, *where is the address the
// exception record names and *code the exception's code.
bool Faults(std::uint32_t word, bool write, void** where, DWORD* code) {
    g_fault_at = 0;
    g_fault_code = 0;
    g_armed = 1;
    const bool faulted = ProbeTouch(At(word), write ? 1 : 0) != 0;
    g_armed = 0;
    *where = reinterpret_cast<void*>(g_fault_at);
    *code = g_fault_code;
    return faulted;
}

// ---- the placed stack ---------------------------------------------------------------------------

struct Limits {
    void* base;
    void* limit;
    void* dealloc;
    bool operator==(const Limits& o) const { return base == o.base && limit == o.limit && dealloc == o.dealloc; }
};

NT_TIB* Tib() { return reinterpret_cast<NT_TIB*>(NtCurrentTeb()); }
void** DeallocSlot() { return reinterpret_cast<void**>(reinterpret_cast<char*>(NtCurrentTeb()) + kTebDeallocationStack); }
Limits ReadLimits() { return {Tib()->StackBase, Tib()->StackLimit, *DeallocSlot()}; }
void WriteLimits(const Limits& l) {
    Tib()->StackBase = l.base;
    Tib()->StackLimit = l.limit;
    *DeallocSlot() = l.dealloc;
}

// The window stack's limits as a fiber switch sets them: the top, the lowest committed
// byte, the lowest byte of the stack's reservation (the guard's bottom).
Limits WindowLimits(std::uint32_t limit_word) {
    return {const_cast<std::uint8_t*>(At(kStackHi)), const_cast<std::uint8_t*>(At(limit_word)), const_cast<std::uint8_t*>(At(kGuardLo))};
}

// Runs fn(arg) with rsp = base + top_word; with `set`, the thread block's three fields are
// the window stack's for the time on it. Returns whether the fields were restored.
bool RunPlaced(void (*fn)(void*), void* arg, std::uint32_t top_word, bool set, std::uint32_t limit_word = kStackLo) {
    const Limits old = ReadLimits();
    if (set) WriteLimits(WindowLimits(limit_word));
    SwitchAndCall(const_cast<std::uint8_t*>(At(top_word & ~15u)), fn, arg);
    WriteLimits(old);
    return ReadLimits() == old;
}

std::uint32_t RspWord() {
    std::uint32_t esp;
    __asm__ volatile("movl %%esp, %0" : "=r"(esp));
    return esp;
}

volatile int g_on_stack_ok;
volatile std::uint32_t g_on_stack_word;
volatile std::uint32_t g_esp_low;
volatile ULONG_PTR g_lim_lo, g_lim_hi;
extern "C" __attribute__((noinline)) void OnWindowStack(void*) {
    volatile char probe = 1;
    std::uint32_t w = 0;
    g_on_stack_ok = WordOf(&probe, &w) && w >= kStackLo && w < kStackHi ? 1 : 0;
    g_on_stack_word = w;
    g_esp_low = RspWord();   // what the task switch's 32-bit `movl %esp` store sees
    ULONG_PTR lo = 0, hi = 0;
    GetCurrentThreadStackLimits(&lo, &hi);
    g_lim_lo = lo;
    g_lim_hi = hi;
}

// (i) a C++ exception thrown 4 frames deep, caught on the window stack.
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
        *r = 2;   // not thrown
    } catch (const std::runtime_error&) {
        *r = 1;
    }
}

// (iii) an access violation 4 frames deep, reaching SehGuarded's frame handler.
__attribute__((noinline)) int DeepFault(int n) {
    if (n == 0) {
        volatile char here = 0;
        std::uint32_t w = 0;
        g_deep_word = WordOf(&here, &w) ? w : 0;
        return *reinterpret_cast<volatile int*>(const_cast<std::uint8_t*>(At(kElfWord)));
    }
    volatile int x = DeepFault(n - 1);
    return x + 1;
}
void FaultDeep(void*) { (void)DeepFault(4); }
void SehOnPlaced(void* out) { *static_cast<int*>(out) = SehGuarded(&FaultDeep, nullptr); }

// (iv) a touch near the bottom: alloca to the depth, so the toolchain's stack probe
// (___chkstk_ms) touches every page on the way down.
volatile std::uint32_t g_touch_target = 0;
volatile std::uint32_t g_touched_word = 0;
volatile ULONG_PTR g_limit_after = 0;
__attribute__((noinline)) void TouchDown(void*) {
    volatile char here = 0;
    std::uint32_t w = 0;
    if (!WordOf(&here, &w)) return;
    const std::uint32_t depth = w - g_touch_target;
    volatile char* p = static_cast<volatile char*>(__builtin_alloca(depth));
    p[0] = 1;
    std::uint32_t pw = 0;
    g_touched_word = WordOf(p, &pw) ? pw : 0;
    g_limit_after = reinterpret_cast<ULONG_PTR>(Tib()->StackLimit);
}

// ---- children: the cases that may end the process -----------------------------------------------

// Runs this program with `--child mode` and waits on that process; its exit code.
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
    case 0: return "the case passed";
    case 1: return "the case ran and did not pass";
    case 3: return "abort";
    case 0xC0000005u: return "STATUS_ACCESS_VIOLATION";
    case 0xC00000FDu: return "STATUS_STACK_OVERFLOW";
    case 0xC0000409u: return "STATUS_STACK_BUFFER_OVERRUN (fail fast)";
    case 0xC0000028u: return "STATUS_BAD_STACK";
    case 0xC0000025u: return "STATUS_NONCONTINUABLE_EXCEPTION";
    case 0x20474343u: return "the C++ throw's code, unhandled";
    case 0x80000001u: return "STATUS_GUARD_PAGE_VIOLATION";
    case 0xFFFFFFFDu: return "timed out, ended by the probe";
    case 0xFFFFFFFEu: return "could not start";
    default: return "another code";
    }
}

// A quiet window for a child: (a) at the first hint, else (b).
bool ChildWindow() {
    DWORD err = 0;
    g_base = ReserveAligned(0x200000000000ull, &err);
    if (!g_base) {
        int tries = 0;
        g_base = ReserveByRelease(&tries, &err);
    }
    return g_base != nullptr;
}

int ChildMain(const char* mode) {
    // No error box and no report dialog for the crash that a control case expects.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    g_page = si.dwPageSize;
    FindVirtualAlloc2();
    if (!ChildWindow()) return 0x10;
    const bool teb = std::strstr(mode, "-teb") != nullptr;
    if (std::strncmp(mode, "throw", 5) == 0 || std::strncmp(mode, "seh", 3) == 0) {
        if (!VirtualAlloc(const_cast<std::uint8_t*>(At(kStackLo)), kStackHi - kStackLo, MEM_COMMIT, PAGE_READWRITE)) return 0x11;
        int r = 0;
        if (mode[0] == 't') RunPlaced(&ThrowCatch, &r, kStackHi - 0x100, teb);
        else RunPlaced(&SehOnPlaced, &r, kStackHi - 0x100, teb);
        return r == 1 ? 0 : 1;
    }
    if (std::strncmp(mode, "guard", 5) == 0) {
        // The top 64 KB committed, one guard page under it, the rest of the stack reserved
        // only; StackLimit at the committed bottom, as a new thread's stack starts.
        const std::uint32_t top = kStackHi - 0x10000;
        if (!VirtualAlloc(const_cast<std::uint8_t*>(At(top)), 0x10000, MEM_COMMIT, PAGE_READWRITE)) return 0x11;
        if (!VirtualAlloc(const_cast<std::uint8_t*>(At(top - 0x1000)), 0x1000, MEM_COMMIT, PAGE_READWRITE | PAGE_GUARD)) return 0x12;
        g_touch_target = kStackLo + 0x10000;
        RunPlaced(&TouchDown, nullptr, kStackHi - 0x100, std::strcmp(mode, "guard-bare") != 0, top);
        MEMORY_BASIC_INFORMATION m{};
        VirtualQuery(const_cast<std::uint8_t*>(At(g_touch_target)), &m, sizeof m);
        const bool committed = m.State == MEM_COMMIT;
        const bool moved = g_limit_after <= reinterpret_cast<ULONG_PTR>(At(g_touch_target));
        return committed && moved ? 0 : committed ? 2 : 1;
    }
    return 0x13;
}

// ---- code words ---------------------------------------------------------------------------------

extern "C" __attribute__((noinline)) int OurFunction(int x) { return x + 42; }
extern "C" __attribute__((noinline)) int OurStandIn(int x) { return x * 2; }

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
    std::memcpy(const_cast<std::uint8_t*>(At(kDataVa)), &token, 4);
    std::uint32_t read = 0;
    std::memcpy(&read, const_cast<const std::uint8_t*>(At(kDataVa)), 4);
    Report(Kind::Info, "  the word's low byte is the VA's", (read & 0xFF) == (kBoundVa & 0xFF), "0x%02X (Capcom's logic reads bytes of code words)",
           read & 0xFF);
    int (*fn)(int) = CodeTarget(read);
    const int v = fn ? fn(1) : -1;
    Report(Kind::Counted, "a code token called through the lookup", v == 43, "word 0x%08X -> %p, returned %d", read, reinterpret_cast<void*>(fn), v);
    const std::uint32_t own_token = kCodeTop | kCodeHi;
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

// ---- the maps -----------------------------------------------------------------------------------

const char* TypeName(DWORD t) { return t == MEM_IMAGE ? "image" : t == MEM_MAPPED ? "mapped" : t == MEM_PRIVATE ? "private" : "?"; }

void SayMapInWindow() {
    const std::uint64_t lo = reinterpret_cast<std::uintptr_t>(g_base), hi = lo + k4G;
    int n = 0;
    std::uint64_t a = lo;
    while (a < hi) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m)) break;
        const std::uint64_t z = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (m.State == MEM_COMMIT) {
            if (n++ < 16)
                Say("  word 0x%09llx..0x%09llx  committed, protect 0x%lx", U(a - lo), U((z > hi ? hi : z) - lo), static_cast<unsigned long>(m.Protect));
        }
        a = z;
    }
    if (n > 16) Say("  and %d more", n - 16);
    Say("  %d committed ranges inside the window; the rest of it reserved, no access", n);
}

// What lies below 4 GB in this process: one line per reservation (allocation base).
void SayLow4G(const char* when) {
    Say("-- below 4 GB in this process, %s (VirtualQuery)", when);
    std::uint64_t a = 0, total = 0, committed = 0;
    int pieces = 0, allocs = 0;
    void* cur = nullptr;
    std::uint64_t cur_lo = 0, cur_bytes = 0;
    DWORD cur_type = 0;
    std::string cur_name;
    auto flush = [&] {
        if (!cur) return;
        ++allocs;
        if (allocs <= 40)
            Say("  0x%08llx  0x%09llx bytes  %-7s %s", U(cur_lo), U(cur_bytes), TypeName(cur_type), cur_name.c_str());
    };
    while (a < k4G) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m)) break;
        std::uint64_t z = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (z > k4G) z = k4G;
        if (m.State != MEM_FREE) {
            ++pieces;
            total += z - a;
            if (m.State == MEM_COMMIT) committed += z - a;
            if (m.AllocationBase != cur) {
                flush();
                cur = m.AllocationBase;
                cur_lo = a;
                cur_bytes = 0;
                cur_type = m.Type;
                cur_name.clear();
                if (m.Type == MEM_IMAGE || m.Type == MEM_MAPPED) {
                    char path[MAX_PATH] = "";
                    if (GetMappedFileNameA(GetCurrentProcess(), m.BaseAddress, path, sizeof path)) cur_name = BaseName(path);
                }
            }
            cur_bytes += z - a;
        }
        a = z;
    }
    flush();
    if (allocs > 40) Say("  and %d more", allocs - 40);
    Say("  %d reservations (%d VirtualQuery ranges), 0x%llx bytes reserved or committed, 0x%llx committed", allocs, pieces, U(total), U(committed));
}

void SayModules() {
    HMODULE mods[256];
    DWORD need = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &need)) {
        Say("  modules: EnumProcessModules failed: %s", ErrorText(GetLastError()).c_str());
        return;
    }
    const unsigned n = need / sizeof(HMODULE);
    unsigned low = 0;
    for (unsigned i = 0; i < n && i < 256; ++i) {
        MODULEINFO mi{};
        GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof mi);
        char path[MAX_PATH] = "";
        GetModuleFileNameA(mods[i], path, sizeof path);
        const bool below = reinterpret_cast<std::uintptr_t>(mi.lpBaseOfDll) < k4G;
        low += below;
        Say("  module 0x%012llx  0x%08lx bytes  %s%s", U(mi.lpBaseOfDll), static_cast<unsigned long>(mi.SizeOfImage), i == 0 ? "(this program)" : BaseName(path),
            below ? "  BELOW 4 GB" : "");
    }
    Report(Kind::Info, "  no module below 4 GB", low == 0, "%u modules, %u below 4 GB", n, low);
}

void SayFacts() {
    {
        using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
        OSVERSIONINFOW v{};
        v.dwOSVersionInfoSize = sizeof v;
        if (auto f = reinterpret_cast<RtlGetVersionFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion")))) f(&v);
        DWORD ubr = 0, n = sizeof ubr;
        RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "UBR", RRF_RT_REG_DWORD, nullptr, &ubr, &n);
        char disp[64] = "?";
        DWORD dn = sizeof disp;
        RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "DisplayVersion", RRF_RT_REG_SZ, nullptr, disp, &dn);
        Say("Windows %lu.%lu.%lu.%lu (%s)", static_cast<unsigned long>(v.dwMajorVersion), static_cast<unsigned long>(v.dwMinorVersion),
            static_cast<unsigned long>(v.dwBuildNumber), static_cast<unsigned long>(ubr), disp);
    }
    {
        unsigned r[12] = {};
        char brand[49] = "?";
        if (__get_cpuid(0x80000002u, &r[0], &r[1], &r[2], &r[3]) && __get_cpuid(0x80000003u, &r[4], &r[5], &r[6], &r[7]) &&
            __get_cpuid(0x80000004u, &r[8], &r[9], &r[10], &r[11])) {
            std::memcpy(brand, r, 48);
            brand[48] = '\0';
        }
        const char* b = brand;
        while (*b == ' ') ++b;
        Say("processor                %s", b);
    }
    Say("page size                0x%llX, allocation granularity 0x%llX", U(g_page), U(g_gran));
    {
        char on_stack;
        void* m = std::malloc(1u << 20);
        Say("this code %p, its stack %p, malloc(1 MB) %p", reinterpret_cast<void*>(&OurFunction), static_cast<void*>(&on_stack), m);
        std::free(m);
    }
    {
        auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(GetModuleHandleA(nullptr));
        auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(reinterpret_cast<const char*>(dos) + dos->e_lfanew);
        const WORD dc = nt->OptionalHeader.DllCharacteristics;
        // The loader rewrites ImageBase in the loaded header to where it put the image: the
        // linked base is read from the file.
        std::uint64_t linked = 0;
        {
            char exe[MAX_PATH] = "";
            GetModuleFileNameA(nullptr, exe, sizeof exe);
            if (FILE* f = std::fopen(exe, "rb")) {
                char head[4096] = {};
                const std::size_t got = std::fread(head, 1, sizeof head, f);
                std::fclose(f);
                const auto* fd = reinterpret_cast<const IMAGE_DOS_HEADER*>(head);
                if (got == sizeof head && fd->e_lfanew > 0 && fd->e_lfanew + sizeof(IMAGE_NT_HEADERS64) <= sizeof head)
                    linked = reinterpret_cast<const IMAGE_NT_HEADERS64*>(head + fd->e_lfanew)->OptionalHeader.ImageBase;
            }
        }
        Say("the exe: linked at 0x%llx, loaded at %p; DYNAMIC_BASE %s, HIGH_ENTROPY_VA %s, NX_COMPAT %s, GUARD_CF %s", U(linked),
            static_cast<const void*>(dos), dc & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE ? "yes" : "no", dc & IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA ? "yes" : "no",
            dc & IMAGE_DLLCHARACTERISTICS_NX_COMPAT ? "yes" : "no", dc & IMAGE_DLLCHARACTERISTICS_GUARD_CF ? "yes" : "no");
        Say("  the PE header's stack: reserve 0x%llx, commit 0x%llx", U(nt->OptionalHeader.SizeOfStackReserve), U(nt->OptionalHeader.SizeOfStackCommit));
    }
    {
        PROCESS_MITIGATION_ASLR_POLICY aslr{};
        const bool got = GetProcessMitigationPolicy(GetCurrentProcess(), ProcessASLRPolicy, &aslr, sizeof aslr);
        PROCESS_MITIGATION_USER_SHADOW_STACK_POLICY ss{};
        const bool got_ss = GetProcessMitigationPolicy(GetCurrentProcess(), ProcessUserShadowStackPolicy, &ss, sizeof ss);
        Say("ASLR policy: %s bottom-up %d, force-relocate %d, high-entropy %d; user shadow stack (CET): %s%d", got ? "" : "(unread)",
            aslr.EnableBottomUpRandomization, aslr.EnableForceRelocateImages, aslr.EnableHighEntropy, got_ss ? "" : "(unread) ",
            ss.EnableUserShadowStack);
    }
    SayModules();
    {
        const Limits l = ReadLimits();
        MEMORY_BASIC_INFORMATION m{};
        VirtualQuery(l.limit, &m, sizeof m);
        Say("the main thread's stack: StackBase %p, StackLimit %p, DeallocationStack (TEB + 0x%llx) %p", l.base, l.limit, U(kTebDeallocationStack), l.dealloc);
        Report(Kind::Info, "  TEB + 0x1478 is DeallocationStack", m.AllocationBase == l.dealloc, "VirtualQuery(StackLimit).AllocationBase %p",
               m.AllocationBase);
    }
}

// ---- the run ------------------------------------------------------------------------------------

std::string Run() {
    g_out.clear();
    g_fail = 0;
    g_base = nullptr;
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    g_page = si.dwPageSize;
    g_gran = si.dwAllocationGranularity;
    FindVirtualAlloc2();
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);   // inherited by the children

    Say("window_probe: Windows, x86-64, a program");
    SayFacts();
    SayLow4G("at start");

    if (!ReserveWindow()) {
        Say("result: FAIL (%d counted lines failed; no window, so no other case ran)", g_fail);
        return g_out;
    }
    void* veh = AddVectoredExceptionHandler(1, &OnFault);

    // ---- the image
    Say("-- the image at word 0x%X (base + 0x%X = %p)", kImageBase, kImageBase, const_cast<std::uint8_t*>(At(kImageBase)));
    {
        bool ok = Open(kImageBase, kStubVa, "the header page");
        ok = Open(kGameVa, kOwnVa, ".game and .pool") && ok;
        const bool rw = ok && WriteRead(kImageBase, kStubVa, 0x11) && WriteRead(kGameVa, kOwnVa, 0x22);
        Report(Kind::Counted, "image: mapped, written and read", rw, "words 0x%X..0x%X and 0x%X..0x%X, every 4 KB", kImageBase, kStubVa, kGameVa,
               kOwnVa);
    }

    // ---- the pool: 24-bit links
    {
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
    Say("-- the stack at words 0x%X..0x%X, committed whole; words 0x%X..0x%X under it the guard (no access)", kStackLo, kStackHi, kGuardLo, kStackLo);
    {
        const bool ok = Open(kStackLo, kStackHi, "the stack") && WriteRead(kStackLo, kStackHi, 0x33);
        Report(Kind::Info, "  mapped, written and read", ok, "%s", "the whole 1 MB, every 4 KB");
        g_on_stack_ok = 0;
        const bool restored = ok && RunPlaced(&OnWindowStack, nullptr, kStackHi - 0x100, true);
        Report(Kind::Counted, "stack: sp = base + word, a call on it", ok && g_on_stack_ok == 1, "the callee's local at word 0x%X",
               static_cast<unsigned>(g_on_stack_word));
        Report(Kind::Info, "  movl %esp there is the word", g_esp_low >= kStackLo && g_esp_low < kStackHi, "esp 0x%08X: the task switch's 32-bit store holds the word",
               static_cast<unsigned>(g_esp_low));
        Report(Kind::Info, "  GetCurrentThreadStackLimits there", g_lim_lo == reinterpret_cast<ULONG_PTR>(At(kGuardLo)) && g_lim_hi == reinterpret_cast<ULONG_PTR>(At(kStackHi)),
               "words 0x%llX..0x%llX (it reads DeallocationStack and StackBase)", U(g_lim_lo - reinterpret_cast<ULONG_PTR>(g_base)),
               U(g_lim_hi - reinterpret_cast<ULONG_PTR>(g_base)));
        Report(Kind::Counted, "placed stack: the thread block restored", restored, "StackBase, StackLimit, DeallocationStack as before the switch");
    }

    // ---- the placed stack and the unwinder
    Say("-- the placed stack and the system's unwinder (the thread block's three fields set for the time on it)");
    {
        // (i) C++: first in a child (so a refusal cannot end the probe), then here.
        const DWORD child = RunChild("throw-teb");
        Report(Kind::Info, "  (i) in a child: a C++ throw, fields set", child == 0, "exit code 0x%08lX, %s", static_cast<unsigned long>(child), CodeName(child));
        int r = 0;
        if (child == 0) RunPlaced(&ThrowCatch, &r, kStackHi - 0x100, true);
        Report(Kind::Counted, "placed stack: a C++ throw 4 frames deep caught", r == 1, "%s; the throwing frame at word 0x%X",
               child == 0 ? (r == 1 ? "caught on the window stack" : "not caught") : "not tried here: the child did not pass", static_cast<unsigned>(g_deep_word));

        // (iii) a structured access violation reaching a frame-based handler.
        const DWORD child3 = RunChild("seh-teb");
        Report(Kind::Info, "  (iii) in a child: a fault to a frame handler, fields set", child3 == 0, "exit code 0x%08lX, %s", static_cast<unsigned long>(child3),
               CodeName(child3));
        int s = 0;
        g_seh_code = 0;
        g_seh_addr = 0;
        if (child3 == 0) RunPlaced(&SehOnPlaced, &s, kStackHi - 0x100, true);
        std::uint32_t fw = 0, ew = 0;
        const bool named = WordOf(reinterpret_cast<void*>(g_seh_addr), &fw) && fw == kElfWord;
        const bool frame_in = WordOf(reinterpret_cast<void*>(g_seh_frame), &ew) && ew >= kStackLo && ew < kStackHi;
        Report(Kind::Counted, "placed stack: a fault 4 frames deep reaches its handler", s == 1 && g_seh_code == EXCEPTION_ACCESS_VIOLATION && named && frame_in,
               "code 0x%08lX at word 0x%08X, the handler's frame at word 0x%X, unwound to it by RtlUnwindEx", static_cast<unsigned long>(g_seh_code),
               static_cast<unsigned>(fw), static_cast<unsigned>(ew));

        // (ii) the control: the same with the fields NOT set, in a child.
        const DWORD bare = RunChild("throw-bare");
        Report(Kind::Info, "  (ii) control, NOT set: the throw refused", bare != 0, "the child's exit code 0x%08lX, %s", static_cast<unsigned long>(bare),
               CodeName(bare));
        const DWORD bare3 = RunChild("seh-bare");
        Report(Kind::Info, "  (ii) control, NOT set: the fault refused", bare3 != 0, "the child's exit code 0x%08lX, %s", static_cast<unsigned long>(bare3),
               CodeName(bare3));

        // (iv) a touch near the bottom of the committed stack.
        g_touch_target = kStackLo + 0x1000;
        g_touched_word = 0;
        RunPlaced(&TouchDown, nullptr, kStackHi - 0x100, true);
        Report(Kind::Counted, "placed stack: a touch near its bottom", g_touched_word >= kStackLo && g_touched_word <= kStackLo + 0x1100,
               "alloca down to word 0x%X, every page probed on the way (committed stack)", static_cast<unsigned>(g_touched_word));
        // ... and a stack with a guard page, grown by the system, in a child.
        const DWORD grow = RunChild("guard");
        Report(Kind::Info, "  (iv) in a child: a guard page grows the stack", grow == 0, "exit code 0x%08lX, %s", static_cast<unsigned long>(grow),
               grow == 0 ? "the system committed down to word 0x70000 and moved StackLimit" : grow == 2 ? "committed, StackLimit not moved" : CodeName(grow));
        const DWORD grow_bare = RunChild("guard-bare");
        Report(Kind::Info, "  (iv) control, NOT set: the stack grows", grow_bare == 0, "exit code 0x%08lX, %s", static_cast<unsigned long>(grow_bare),
               grow_bare == 0 ? "the stack grew all the same" : grow_bare == 2 ? "committed, StackLimit not moved" : CodeName(grow_bare));
    }

    // ---- the arena, committed as it fills
    Say("-- the arena: 1 GB at word 0x%X, 16 MB of it committed 1 MB at a time as it fills", kArenaWord);
    {
        const std::uint64_t before = PrivateUsage();
        bool ok = true;
        for (std::uint32_t w = kArenaWord; ok && w < kArenaWord + kArenaCommit; w += 1u << 20)
            ok = Open(w, w + (1u << 20), "an arena step") && WriteRead(w, w + (1u << 20), 0x44);
        const std::uint64_t after = PrivateUsage();
        Report(Kind::Counted, "arena: committed, written and read", ok, "words 0x%X..0x%X of 0x%X..0x%llX", kArenaWord, kArenaWord + kArenaCommit,
               kArenaWord, U(kArenaWord + kArenaBytes));
        Say("  commit charge for the 16 MB: %+lld bytes", static_cast<long long>(after) - static_cast<long long>(before));
    }

    CodeWords();

    // ---- faults
    Say("-- words outside the mapped ranges: each must fault (a vectored exception handler catches it)");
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
            DWORD code = 0;
            const bool f = Faults(c.word, c.write, &where, &code);
            std::uint32_t w = 0;
            const bool named = f && WordOf(where, &w);
            char name[96];
            std::snprintf(name, sizeof name, "  %s %s 0x%08X", c.write ? "write" : "read ", "word", c.word);
            Report(Kind::Info, name, f, "%s%s%s, the record names %s%s", c.what, f ? ": " : ": no fault",
                   f ? (code == EXCEPTION_ACCESS_VIOLATION ? "access violation" : "another exception") : "",
                   named ? (w == c.word ? "this word" : "another word of the window") : (f ? "an address outside the window" : "-"),
                   f ? (g_fault_kind == 1 ? " (write)" : g_fault_kind == 0 ? " (read)" : "") : "");
            all &= f && code == EXCEPTION_ACCESS_VIOLATION && named && w == c.word;
        }
        Report(Kind::Counted, "every unmapped word faults, and is caught", all, "%u cases, each naming its word",
               static_cast<unsigned>(sizeof cases / sizeof cases[0]));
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
    SayLow4G("after the cases");

    if (veh) RemoveVectoredExceptionHandler(veh);
    VirtualFree(g_base, 0, MEM_RELEASE);
    Say("result: %s (%d counted lines failed)", g_fail ? "FAIL" : "ok", g_fail);
    return g_out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--child") == 0) return ChildMain(argv[2]);
    std::fputs(Run().c_str(), stdout);
    return 0;   // the answers are the text; "result:" says which counted lines failed
}
