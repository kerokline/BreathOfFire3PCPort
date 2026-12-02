// bof3::os on Windows: a run on a placed stack, the based image's window, and
// what holds a range is VirtualQuery's answer (os/placed.h).
#include "os/placed.h"

#include <windows.h>

#include <cstdio>

#if defined(__x86_64__)
// The switch onto a placed stack (docs/based-image-design.md 2.3), in two
// routines with unwind data, so that every frame of them unwinds as a framed
// function does:
//
//   Bof3_PlacedSwitch(sp, fn, arg)   on the caller's stack: rbp keeps the
//                                    caller's rsp and is the frame register;
//                                    rsp = sp (16-aligned), 32 bytes of home
//                                    space, then Bof3_PlacedBottom(fn, arg);
//                                    back, rsp = rbp.
//   Bof3_PlacedBottom(fn, arg)       the first frame on the placed stack, with
//                                    Bof3_PlacedHandler as its frame-based
//                                    exception handler (as __try registers
//                                    one; llvm-mingw has no __try): fn(arg).
//
// The handler must sit on the placed stack: the system's dispatcher checks
// each frame against the thread block's StackLimit..StackBase, which are the
// placed stack's for the run, and stops at the first frame outside them -
// Bof3_PlacedSwitch's, whose frame is the caller's stack. Measured in
// tools/platform_probe/based_start_win.cpp (WB5c).
extern "C" void Bof3_PlacedSwitch(void* sp, void (*fn)(void*), void* arg);
extern "C" void Bof3_PlacedBottom(void (*fn)(void*), void* arg);
extern "C" EXCEPTION_DISPOSITION Bof3_PlacedHandler(EXCEPTION_RECORD* rec, void* frame, CONTEXT* ctx, void* dc);
__asm__(".text\n"
        ".p2align 4\n"
        ".globl Bof3_PlacedSwitch\n"
        ".def Bof3_PlacedSwitch; .scl 2; .type 32; .endef\n"
        "Bof3_PlacedSwitch:\n"
        ".seh_proc Bof3_PlacedSwitch\n"
        "  pushq %rbp\n"
        ".seh_pushreg %rbp\n"
        "  movq %rsp, %rbp\n"
        ".seh_setframe %rbp, 0\n"
        ".seh_endprologue\n"
        "  movq %rcx, %rsp\n"
        "  subq $32, %rsp\n"
        "  movq %rdx, %rcx\n"
        "  movq %r8, %rdx\n"
        "  callq Bof3_PlacedBottom\n"
        "  movq %rbp, %rsp\n"
        "  popq %rbp\n"
        "  retq\n"
        ".seh_endproc\n"
        ".p2align 4\n"
        ".globl Bof3_PlacedBottom\n"
        ".def Bof3_PlacedBottom; .scl 2; .type 32; .endef\n"
        "Bof3_PlacedBottom:\n"
        ".seh_proc Bof3_PlacedBottom\n"
        ".seh_handler Bof3_PlacedHandler, @except\n"
        "  subq $40, %rsp\n"
        ".seh_stackalloc 40\n"
        ".seh_endprologue\n"
        "  movq %rcx, %rax\n"
        "  movq %rdx, %rcx\n"
        "  callq *%rax\n"
        "  nop\n"
        "  addq $40, %rsp\n"
        "  retq\n"
        ".seh_endproc\n");

// An exception that no frame above Bof3_PlacedBottom handled: what the
// thread's first frame (RtlUserThreadStart's handler) does with it, which the
// dispatcher can no longer reach - the filter SetUnhandledExceptionFilter set,
// through UnhandledExceptionFilter (the system's default when none is set),
// then the process ended with the exception's code; or the execution resumed,
// or the search let go on, as the filter answers.
extern "C" EXCEPTION_DISPOSITION Bof3_PlacedHandler(EXCEPTION_RECORD* rec, void*, CONTEXT* ctx, void*) {
    if (rec->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    EXCEPTION_POINTERS pointers{rec, ctx};
    const LONG answer = UnhandledExceptionFilter(&pointers);
    if (answer == EXCEPTION_CONTINUE_EXECUTION) return ExceptionContinueExecution;
    if (answer == EXCEPTION_EXECUTE_HANDLER) TerminateProcess(GetCurrentProcess(), rec->ExceptionCode);
    return ExceptionContinueSearch;
}
#endif

namespace bof3::os {

#if defined(__x86_64__)
namespace {

// DeallocationStack, the lowest byte of the thread's stack reservation: not in
// NT_TIB; at TEB + 0x1478 on x86-64 (docs/platform-probes.md 6.1: equal to
// VirtualQuery(StackLimit).AllocationBase for a main thread on build 26300).
constexpr std::size_t kTebDeallocationStack = 0x1478;

struct Limits {
    void* base;
    void* limit;
    void* dealloc;
};

void** DeallocationSlot() { return reinterpret_cast<void**>(reinterpret_cast<char*>(NtCurrentTeb()) + kTebDeallocationStack); }

Limits ReadLimits() {
    const NT_TIB* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    return {tib->StackBase, tib->StackLimit, *DeallocationSlot()};
}

void WriteLimits(const Limits& l) {
    NT_TIB* tib = reinterpret_cast<NT_TIB*>(NtCurrentTeb());
    tib->StackBase = l.base;
    tib->StackLimit = l.limit;
    *DeallocationSlot() = l.dealloc;
}

}  // namespace

// fn(arg) on [limit, base): the thread block's limits the range's for the run
// (os/placed.h).
bool RunOnPlacedStack(void* limit, void* base, void (*fn)(void*), void* arg) noexcept {
    const auto lo = reinterpret_cast<std::uintptr_t>(limit), hi = reinterpret_cast<std::uintptr_t>(base);
    if (!fn || lo >= hi || hi % 16) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    const Limits old = ReadLimits();
    WriteLimits({base, limit, limit});
    Bof3_PlacedSwitch(base, fn, arg);
    WriteLimits(old);
    return true;
}

namespace {

constexpr std::uintptr_t k4G = 0x100000000ull;

using VirtualAlloc2Fn = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);

// VirtualAlloc2 (Windows 10 1803 and later), looked up: the executable must
// still load where it is missing, and then the fallback serves.
VirtualAlloc2Fn FindVirtualAlloc2() {
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    if (!kb) return nullptr;
    return reinterpret_cast<VirtualAlloc2Fn>(reinterpret_cast<void*>(GetProcAddress(kb, "VirtualAlloc2")));
}

}  // namespace

// The window (os/placed.h): (a) VirtualAlloc2 aligned, at `lowest` then
// anywhere; (b) reserve 8 GB, release, reserve the aligned 4 GB inside, twice.
WindowReserved ReserveWindow4G(std::uintptr_t lowest) noexcept {
    WindowReserved r{0, "no method tried", 0, 0};
    if (const VirtualAlloc2Fn va2 = FindVirtualAlloc2()) {
        const std::uintptr_t hints[2] = {lowest, 0};
        for (unsigned i = 0; i < (lowest ? 2u : 1u); ++i) {
            MEM_ADDRESS_REQUIREMENTS req{};
            req.LowestStartingAddress = reinterpret_cast<PVOID>(hints[i]);
            req.HighestEndingAddress = nullptr;
            req.Alignment = k4G;
            MEM_EXTENDED_PARAMETER param{};
            param.Type = MemExtendedParameterAddressRequirements;
            param.Pointer = &req;
            ++r.tries;
            void* p = va2(GetCurrentProcess(), nullptr, k4G, MEM_RESERVE, PAGE_NOACCESS, &param, 1);
            if (p && reinterpret_cast<std::uintptr_t>(p) % k4G == 0) {
                r.base = reinterpret_cast<std::uintptr_t>(p);
                r.method = i == 0 && lowest ? "VirtualAlloc2, MEM_ADDRESS_REQUIREMENTS (4 GB aligned), at the hint"
                                            : "VirtualAlloc2, MEM_ADDRESS_REQUIREMENTS (4 GB aligned), anywhere";
                r.error = 0;
                return r;
            }
            if (p) {   // not on a boundary: never seen; let it go, and say so
                VirtualFree(p, 0, MEM_RELEASE);
                r.error = ERROR_INVALID_ADDRESS;
            } else {
                r.error = GetLastError();
            }
            r.method = "VirtualAlloc2 refused";
        }
    } else {
        r.method = "VirtualAlloc2 missing";
    }
    for (unsigned t = 0; t < 2; ++t) {
        ++r.tries;
        void* p = VirtualAlloc(nullptr, 2 * k4G, MEM_RESERVE, PAGE_NOACCESS);
        if (!p) {
            r.error = GetLastError();
            r.method = "8 GB reserve refused";
            return r;
        }
        // The first 4 GB boundary inside the 8 GB, as a place in it: the
        // distance up to the boundary added to the block's own address.
        void* const at = static_cast<char*>(p) + (k4G - reinterpret_cast<std::uintptr_t>(p) % k4G) % k4G;
        VirtualFree(p, 0, MEM_RELEASE);
        ++r.tries;
        void* w = VirtualAlloc(at, k4G, MEM_RESERVE, PAGE_NOACCESS);
        if (w == at) {
            r.base = reinterpret_cast<std::uintptr_t>(w);
            r.method = t == 0 ? "8 GB reserved, released, the aligned 4 GB reserved inside"
                              : "8 GB reserved, released, the aligned 4 GB reserved inside (second try)";
            r.error = 0;
            return r;
        }
        r.error = w ? ERROR_INVALID_ADDRESS : GetLastError();
        if (w) VirtualFree(w, 0, MEM_RELEASE);
        r.method = "the aligned 4 GB taken between the release and the reserve";
    }
    return r;
}
#else
// Refused, nothing run (os/placed.h): the 32-bit build's loader places the
// main thread's stack from the executable's header, and no Windows start-up of
// that width asks for a placed one. The caller turns the false into its Fatal.
bool RunOnPlacedStack(void*, void*, void (*)(void*), void*) noexcept {
    SetLastError(ERROR_NOT_SUPPORTED);
    return false;
}
#endif

std::string MemHolders(std::uintptr_t lo, std::uintptr_t hi) {
    std::string out;
    for (std::uintptr_t a = lo; a < hi;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<const void*>(a), &m, sizeof m)) break;
        const auto r_lo = reinterpret_cast<std::uintptr_t>(m.BaseAddress);
        const std::uintptr_t r_hi = r_lo + m.RegionSize;
        if (m.State != MEM_FREE) {
            char name[MAX_PATH] = "";
            if (m.Type == MEM_IMAGE) GetModuleFileNameA(static_cast<HMODULE>(m.AllocationBase), name, sizeof name);
            char line[MAX_PATH + 96];
            std::snprintf(line, sizeof line, "%llx-%llx state 0x%lX type 0x%lX protect 0x%lX%s%s",
                          static_cast<unsigned long long>(r_lo), static_cast<unsigned long long>(r_hi), m.State, m.Type,
                          m.Protect, *name ? " " : "", name);
            if (!out.empty()) out += '\n';
            out += line;
        }
        if (r_hi <= a) break;
        a = r_hi;
    }
    return out;
}

}  // namespace bof3::os
