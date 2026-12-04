// bof3::os on Windows: a run on a placed stack, and what holds a range is
// VirtualQuery's answer (os/placed.h).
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

// The stack guarantee (os/placed.h; the wide-image round's stage C, R6): the
// placed range is committed whole and its guard is a closed range, not a guard
// page, so an overflow there faults with no stack left below it and the
// process ends unreported (tools/platform_probe/based_start_win.cpp, the
// overflow cases: exit 0xC0000005, no handler of ours). SetThreadStackGuarantee
// called on the range makes the system raise STATUS_STACK_OVERFLOW with
// kGuarantee bytes still free for the handlers (the probe: the vectored handler
// and the filter both ran). On Windows it turns the range's lowest pages into
// guard pages and raises StackLimit, so the range gives up its lowest 72 KB
// (measured: words 0x61000..0x72000 PAGE_GUARD, StackLimit 0x72000, on the
// window stack 0x60000..0x160000). Wine 10 (Proton 10.0-4) returns success and
// records GuaranteedStackBytes 0x10000, but leaves StackLimit at the range's
// lowest word and makes no guard pages; there an overflow of the range ends
// the process unreported with or without it (the probe under both Wines,
// docs/wide-image-stage-d.md 3b, WD0-p). It is the thread's setting from then
// on, as the system keeps it: no call lowers it.
constexpr ULONG kGuarantee = kPlacedStackGuarantee;

struct PlacedRun {
    void (*fn)(void*);
    void* arg;
    DWORD error;   // SetThreadStackGuarantee's, and fn not run; 0 when fn ran
};

// The guarantee, in a frame of its own: 0, or the error that refused it.
[[gnu::noinline]] DWORD Guarantee() {
    ULONG bytes = kGuarantee;
    if (SetThreadStackGuarantee(&bytes)) return 0;
    const DWORD error = GetLastError();
    return error ? error : ERROR_INVALID_PARAMETER;
}

// The first function on the placed range: the guarantee, then fn(arg) as a
// tail call, so fn's frame lies where it lay without the guarantee (the
// engine's first rsp, and the task slices Task_SetStackBase places from it,
// are the same words with and without it).
void PlacedEntry(void* p) {
    auto* run = static_cast<PlacedRun*>(p);
    run->error = Guarantee();
    if (run->error) return;
    [[clang::musttail]] return run->fn(run->arg);
}

}  // namespace

// fn(arg) on [limit, base): the thread block's limits the range's for the run,
// the stack guarantee set there first (os/placed.h).
bool RunOnPlacedStack(void* limit, void* base, void (*fn)(void*), void* arg) noexcept {
    const auto lo = reinterpret_cast<std::uintptr_t>(limit), hi = reinterpret_cast<std::uintptr_t>(base);
    // A second run from inside one is refused, as posix/placed.cpp refuses it:
    // it would start again at `base`, over the frames of the run in flight.
    static thread_local bool t_placed = false;
    if (!fn || lo >= hi || hi % 16 || t_placed) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    const Limits old = ReadLimits();
    WriteLimits({base, limit, limit});
    t_placed = true;
    PlacedRun run{fn, arg, 0};
    Bof3_PlacedSwitch(base, &PlacedEntry, &run);
    t_placed = false;
    WriteLimits(old);
    if (run.error) {
        SetLastError(run.error);
        return false;
    }
    return true;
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
