#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os on POSIX: a function run on a stack of its own (os/own_stack.h).
// The stack is mapped with a guard page under it; the switch is
// swapcontext, whose saved context holds each side's x87 environment and
// MXCSR (glibc's x86 swapcontext: fnstenv / fldenv, stmxcsr / ldmxcsr), or
// FPCR and FPSR on ARM64 (glibc's sysdeps/unix/sysv/linux/aarch64:
// swapcontext.S stores both with mrs; setcontext.S, where it branches, loads
// both with msr when the context holds its FPSIMD_MAGIC record, which
// getcontext and swapcontext write), as Windows' FIBER_FLAG_FLOAT_SWITCH
// keeps each fiber's. makecontext's frame
// ends the unwind information at the stack's start, so a debugger or a
// backtrace walking up from the function stops there.
//
// While a run is on the stack, this thread's os::CurrentStack() answers the
// stack's range (own_stack_range.h, read by posix/thread.cpp).
//
// Android and macOS: bionic has no getcontext, makecontext or swapcontext at
// any API level (docs/android-round.md 9.3, seam 6), and macOS marks the
// three deprecated and stops a file that uses them without _XOPEN_SOURCE
// (docs/macos-round.md 1.3, seam 9, measured in wave M0), so the switch is
// our own there (os/posix/stack_switch.h says what it keeps and why; the
// owner's call 5 of the macOS round), defined at the end of this file for
// this file and posix/placed.cpp; BOF3_OS_OWN_SWITCH says where. The model
// is the game's task switch (game/task_switch_aarch64.h, task_switch_x86_64.h):
// the callee-saved set pushed on the leaving stack, the sp swapped, the set
// popped and a return. The own stack's first frame is StackFirstFrame's; its end is a
// trampoline whose unwind data marks the return address undefined and whose
// frame pointer is 0, so a backtrace from the function stops there, as at
// makecontext's frame.
#include "os/own_stack.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <new>

#include <sys/mman.h>
// Given on the command line, it also builds the own switch on Linux, so that
// tools/os_host's tests run the Mac's bodies there (with BOF3_OS_PLACED_SWITCH,
// posix/placed.cpp); the game's Linux builds never set it.
#if (defined(__ANDROID__) || defined(__APPLE__)) && !defined(BOF3_OS_OWN_SWITCH)
#define BOF3_OS_OWN_SWITCH 1   // os/posix/stack_switch.h: no ucontext
#endif
#if !defined(BOF3_OS_OWN_SWITCH)
#include <ucontext.h>
#endif
#include <unistd.h>

#include "os/fp_control.h"
#include "os/posix/own_stack_range.h"
#if defined(BOF3_OS_OWN_SWITCH)
#include "common/asm_name.h"
#include "os/posix/stack_switch.h"
#endif

// callers_fp_mode carries the x87 control word on x86 and the rounding mode
// (<cfenv>) on ARM64: os/fp_control.h's CarriedMode, docs/x87-control-word.md
// 4.3 and call 4. fp_control.h stops the build on any other architecture.

namespace bof3::os {

struct OwnStack::State {
    const OwnStackSpec* spec = nullptr;
    void* map = nullptr;           // the guard page and the stack
    std::size_t map_bytes = 0;
    StackRange range;              // [limit, base): the stack above the guard
#if defined(BOF3_OS_OWN_SWITCH)
    void* own = nullptr;           // the own stack's sp, where it last left off (stack_switch.h)
    void* caller = nullptr;        // the running run's caller's sp, where it returns to
#else
    ucontext_t own{};              // the own stack, where it last left off
    ucontext_t* caller = nullptr;  // where the running run returns to
#endif
    void (*fn)(void*) = nullptr;
    void* arg = nullptr;
    fp::CarriedMode mode{};        // the caller's floating-point mode (callers_fp_mode)
    bool busy = false;
};

namespace {

thread_local const StackRange* t_switched = nullptr;   // the own stack this thread runs on, if any
#if defined(BOF3_OS_OWN_SWITCH)

// The own stack's first and only frame: the state comes as the argument
// (StackFirstFrame). Each turn runs the function and switches back to the
// run's caller; the next run resumes here.
void Entry(void* state) noexcept {
    OwnStack::State* const s = static_cast<OwnStack::State*>(state);
    for (;;) {
        if (s->spec->callers_fp_mode && !fp::LoadCarried(&s->mode)) std::abort();
        s->fn(s->arg);
        s->fn = nullptr;
        Bof3Os_StackSwitch(&s->own, s->caller);
    }
}

#else
thread_local OwnStack::State* t_starting = nullptr;    // the state a first switch hands to Entry

void Entry() noexcept {
    OwnStack::State* const s = t_starting;
    for (;;) {
        // fesetround refusing a mode fegetround gave (ARM64): no caller to tell.
        if (s->spec->callers_fp_mode && !fp::LoadCarried(&s->mode)) std::abort();
        s->fn(s->arg);
        s->fn = nullptr;
        // Fails only if sigprocmask does; there is no caller to tell, and
        // running on would call a null function: the process ends here.
        if (swapcontext(&s->own, s->caller) != 0) std::abort();
    }
}
#endif

// The own stack's mapping: MAP_STACK where the system has it (Linux, Android:
// a hint, the kernel's own placement of a stack); Darwin has no MAP_STACK
// (measured in wave M0, M0-l) and spells the anonymous flag MAP_ANON (the
// spelling tools/platform_probe/signal_probe.cpp ran on the macos-15 runner).
#if defined(MAP_STACK)
constexpr int kStackMapFlags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK;
#else
constexpr int kStackMapFlags = MAP_PRIVATE | MAP_ANON;
#endif

// The system's page size, or 0 if it gives none: no guess (4 KB is wrong on a
// 16 or 64 KB aarch64 kernel, and the guard page must be a whole page).
std::size_t PageBytes() {
    const long page = sysconf(_SC_PAGESIZE);
    return page > 0 ? static_cast<std::size_t>(page) : 0;
}

// The mapping, the guard and the first context. False with errno set.
bool Make(OwnStack::State* s, std::size_t reserve) {
    const std::size_t page = PageBytes();
    if (page == 0) {
        errno = EINVAL;
        return false;
    }
    const std::size_t stack = (reserve + page - 1) / page * page;
    s->map_bytes = stack + page;
    void* const map = mmap(nullptr, s->map_bytes, PROT_READ | PROT_WRITE, kStackMapFlags, -1, 0);
    if (map == MAP_FAILED) return false;
    if (mprotect(map, page, PROT_NONE) != 0) {
        const int error = errno;
        munmap(map, s->map_bytes);
        errno = error;
        return false;
    }
    s->map = map;
    s->range.limit = static_cast<char*>(map) + page;
    s->range.base = static_cast<char*>(map) + s->map_bytes;
#if defined(BOF3_OS_OWN_SWITCH)
    s->own = StackFirstFrame(s->range.base, &Entry, s);   // the map's end: page-aligned, so 16-aligned
    return true;
#else
    if (getcontext(&s->own) != 0) return false;
    s->own.uc_stack.ss_sp = s->range.limit;
    s->own.uc_stack.ss_size = stack;
    s->own.uc_link = nullptr;   // Entry never returns
    makecontext(&s->own, reinterpret_cast<void (*)()>(&Entry), 0);
    return true;
#endif
}

}  // namespace

bool SwitchedStack(StackRange* out) noexcept {
    if (!t_switched) return false;
    *out = *t_switched;
    return true;
}

const char* OwnStackFailure(OwnStackResult result) noexcept {
    switch (result) {
    case OwnStackResult::Done: return "no failure";
#if defined(BOF3_OS_OWN_SWITCH)
    case OwnStackResult::NoStack: return "the own stack's mmap or mprotect failed";
#else
    case OwnStackResult::NoStack: return "the own stack's mmap, mprotect or getcontext failed";
#endif
    case OwnStackResult::NoFiber: return "the switch failed";
    case OwnStackResult::NotGivenBack: return "the switch back failed";
    case OwnStackResult::Nested: return "a run of the own stack from itself";
    }
    return "an unknown result";
}

OwnStackResult OwnStack::Run(void (*fn)(void*), void* arg) noexcept {
    bool first = false;
    if (!state_) {
        auto* s = new (std::nothrow) State;
        if (!s) {
            errno = ENOMEM;
            return OwnStackResult::NoStack;
        }
        s->spec = &spec_;
        if (!Make(s, spec_.reserve)) {
            const int error = errno;
            if (s->map) munmap(s->map, s->map_bytes);
            delete s;
            errno = error;
            return OwnStackResult::NoStack;
        }
        state_ = s;
        first = true;
    }
    State* const s = state_;
    if (s->busy) return OwnStackResult::Nested;
#if defined(BOF3_OS_OWN_SWITCH)
    (void)first;
    if (spec_.callers_fp_mode) fp::SaveCarried(&s->mode);
    s->fn = fn;
    s->arg = arg;
    s->busy = true;
    const StackRange* const outer = t_switched;
    t_switched = &s->range;
    Bof3Os_StackSwitch(&s->caller, s->own);   // never fails: nothing for NoFiber to say here
    t_switched = outer;
    s->busy = false;
    return OwnStackResult::Done;
#else
    ucontext_t back;
    if (spec_.callers_fp_mode) fp::SaveCarried(&s->mode);
    s->caller = &back;
    s->fn = fn;
    s->arg = arg;
    s->busy = true;
    const StackRange* const outer = t_switched;
    t_switched = &s->range;
    if (first) t_starting = s;
    const int switched = swapcontext(&back, &s->own);
    t_switched = outer;
    s->busy = false;
    if (switched != 0) return OwnStackResult::NoFiber;   // nothing ran: the switch itself failed (errno)
    return OwnStackResult::Done;
#endif
}

}  // namespace bof3::os

#if defined(BOF3_OS_OWN_SWITCH)

// ---- Android and macOS: the switch (os/posix/stack_switch.h) ------------------------------------
//
// Bof3Os_StackSwitch(from, to): the set pushed with sp lowered first (a signal
// between two instructions finds sp below everything written), the sp stored
// in *from, sp = to, the set popped, a return through the popped return
// address. The unwind data says where the return address and the frame
// pointer lie at every instruction; it holds on both sides of the swap, since
// both stacks hold the same layout. Bof3Os_StackStart is a first frame's
// return address: it calls fn(arg) from callee-saved registers the first
// frame filled and traps if fn returns. Neither is reached by an indirect
// branch (a `bl` / `call`, and a `ret`), so no BTI landing pad is needed;
// the NDK's toolchain asks for no branch protection (build/cmake/flags.cmake),
// and Apple's arm64 (not arm64e) has none.
//
// The text is in both object formats' spelling (common/asm_name.h): the
// symbols by BOF3_SYM (Mach-O's `_` prefix), `.hidden` as Mach-O's
// `.private_extern`, and no `.type` or `.size` there. The two functions are
// whole blocks, each ending in a `ret` or a trap, so Mach-O's atoms (one per
// symbol) split nothing that falls through; Bof3Os_StackSwitch is called and
// Bof3Os_StackStart's address is taken (StackFirstFrame), so the linker's
// dead stripping keeps both. x18 is not written by either (Android's shadow
// call stack, Apple's platform register).
#if defined(__aarch64__)
// 176 bytes from the saved sp up: d8..d15 +0..+63, x19..x28 +64..+143, x29
// +144, x30 +152, FPCR +160, FPSR +168. x9, x10: temporaries (AAPCS64 6.1.1).
asm(".text\n\t"
    ".p2align 4\n\t"
    ".globl " BOF3_SYM(Bof3Os_StackSwitch) "\n\t"
    BOF3_ASM_HIDDEN(Bof3Os_StackSwitch)
    BOF3_ASM_FUNCTION(Bof3Os_StackSwitch)
    BOF3_SYM(Bof3Os_StackSwitch) ":\n\t"
    ".cfi_startproc\n\t"
    "sub sp, sp, #176\n\t"
    ".cfi_def_cfa_offset 176\n\t"
    "stp d8, d9, [sp, #0]\n\t"
    "stp d10, d11, [sp, #16]\n\t"
    "stp d12, d13, [sp, #32]\n\t"
    "stp d14, d15, [sp, #48]\n\t"
    "stp x19, x20, [sp, #64]\n\t"
    "stp x21, x22, [sp, #80]\n\t"
    "stp x23, x24, [sp, #96]\n\t"
    "stp x25, x26, [sp, #112]\n\t"
    "stp x27, x28, [sp, #128]\n\t"
    "stp x29, x30, [sp, #144]\n\t"
    ".cfi_offset x19, -112\n\t"
    ".cfi_offset x20, -104\n\t"
    ".cfi_offset x21, -96\n\t"
    ".cfi_offset x22, -88\n\t"
    ".cfi_offset x23, -80\n\t"
    ".cfi_offset x24, -72\n\t"
    ".cfi_offset x25, -64\n\t"
    ".cfi_offset x26, -56\n\t"
    ".cfi_offset x27, -48\n\t"
    ".cfi_offset x28, -40\n\t"
    ".cfi_offset x29, -32\n\t"
    ".cfi_offset x30, -24\n\t"
    "mrs x9, fpcr\n\t"
    "mrs x10, fpsr\n\t"
    "stp x9, x10, [sp, #160]\n\t"
    "mov x9, sp\n\t"
    "str x9, [x0]\n\t"
    "mov sp, x1\n\t"
    "ldp x9, x10, [sp, #160]\n\t"
    "msr fpcr, x9\n\t"
    "msr fpsr, x10\n\t"
    "ldp d8, d9, [sp, #0]\n\t"
    "ldp d10, d11, [sp, #16]\n\t"
    "ldp d12, d13, [sp, #32]\n\t"
    "ldp d14, d15, [sp, #48]\n\t"
    "ldp x19, x20, [sp, #64]\n\t"
    "ldp x21, x22, [sp, #80]\n\t"
    "ldp x23, x24, [sp, #96]\n\t"
    "ldp x25, x26, [sp, #112]\n\t"
    "ldp x27, x28, [sp, #128]\n\t"
    "ldp x29, x30, [sp, #144]\n\t"
    "add sp, sp, #176\n\t"
    ".cfi_def_cfa_offset 0\n\t"
    "ret\n\t"
    ".cfi_endproc\n\t"
    BOF3_ASM_SIZE(Bof3Os_StackSwitch)
    ".p2align 4\n\t"
    ".globl " BOF3_SYM(Bof3Os_StackStart) "\n\t"
    BOF3_ASM_HIDDEN(Bof3Os_StackStart)
    BOF3_ASM_FUNCTION(Bof3Os_StackStart)
    BOF3_SYM(Bof3Os_StackStart) ":\n\t"
    ".cfi_startproc\n\t"
    ".cfi_undefined x30\n\t"
    "mov x0, x20\n\t"
    "blr x19\n\t"
    "brk #0x3e8\n\t"
    ".cfi_endproc\n\t"
    BOF3_ASM_SIZE(Bof3Os_StackStart));
#elif defined(__x86_64__)
// 64 bytes from the saved sp up: the MXCSR +0, the x87 control word +4, r15
// +8, r14 +16, r13 +24, r12 +32, rbx +40, rbp +48, the return address +56.
asm(".text\n\t"
    ".p2align 4\n\t"
    ".globl " BOF3_SYM(Bof3Os_StackSwitch) "\n\t"
    BOF3_ASM_HIDDEN(Bof3Os_StackSwitch)
    BOF3_ASM_FUNCTION(Bof3Os_StackSwitch)
    BOF3_SYM(Bof3Os_StackSwitch) ":\n\t"
    ".cfi_startproc\n\t"
    "pushq %rbp\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    ".cfi_rel_offset %rbp, 0\n\t"
    "pushq %rbx\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    ".cfi_rel_offset %rbx, 0\n\t"
    "pushq %r12\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    ".cfi_rel_offset %r12, 0\n\t"
    "pushq %r13\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    ".cfi_rel_offset %r13, 0\n\t"
    "pushq %r14\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    ".cfi_rel_offset %r14, 0\n\t"
    "pushq %r15\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    ".cfi_rel_offset %r15, 0\n\t"
    "subq $8, %rsp\n\t"
    ".cfi_adjust_cfa_offset 8\n\t"
    "stmxcsr (%rsp)\n\t"
    "fnstcw 4(%rsp)\n\t"
    "movq %rsp, (%rdi)\n\t"
    "movq %rsi, %rsp\n\t"
    "ldmxcsr (%rsp)\n\t"
    "fldcw 4(%rsp)\n\t"
    "addq $8, %rsp\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "popq %r15\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "popq %r14\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "popq %r13\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "popq %r12\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "popq %rbx\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "popq %rbp\n\t"
    ".cfi_adjust_cfa_offset -8\n\t"
    "ret\n\t"
    ".cfi_endproc\n\t"
    BOF3_ASM_SIZE(Bof3Os_StackSwitch)
    ".p2align 4\n\t"
    ".globl " BOF3_SYM(Bof3Os_StackStart) "\n\t"
    BOF3_ASM_HIDDEN(Bof3Os_StackStart)
    BOF3_ASM_FUNCTION(Bof3Os_StackStart)
    BOF3_SYM(Bof3Os_StackStart) ":\n\t"
    ".cfi_startproc\n\t"
    ".cfi_undefined %rip\n\t"
    "movq %r13, %rdi\n\t"
    "callq *%r12\n\t"
    "ud2\n\t"
    ".cfi_endproc\n\t"
    BOF3_ASM_SIZE(Bof3Os_StackStart));
#endif

extern "C" __attribute__((visibility("hidden"))) void Bof3Os_StackStart() noexcept;

namespace bof3::os {

void* StackFirstFrame(void* top, void (*fn)(void*), void* arg) noexcept {
    // A top that is not 16-aligned would start fn misaligned: a caller's
    // error, never a run's. Both callers pass a page's or a checked edge.
    if (reinterpret_cast<std::uintptr_t>(top) % 16 != 0) std::abort();
#if defined(__aarch64__)
    auto* const f = reinterpret_cast<std::uint64_t*>(static_cast<char*>(top) - 176);
    for (int i = 0; i < 22; ++i) f[i] = 0;   // d8..d15, x21..x28 and x29 (the frame chain's end) 0
    f[8] = reinterpret_cast<std::uint64_t>(fn);                    // x19
    f[9] = reinterpret_cast<std::uint64_t>(arg);                   // x20
    f[19] = reinterpret_cast<std::uint64_t>(&Bof3Os_StackStart);   // x30: the `ret` lands there with sp = top
    f[20] = fp::Fpcr();   // the caller's, as getcontext took it
    f[21] = 0;            // FPSR: no cumulative flag raised yet
    return f;
#else
    auto* const f = reinterpret_cast<std::uint64_t*>(static_cast<char*>(top) - 64);
    for (int i = 0; i < 8; ++i) f[i] = 0;   // r14, r15, rbx and rbp (the frame chain's end) 0
    std::uint32_t mxcsr;
    std::uint16_t x87;
    fp::StoreMxcsr(&mxcsr);   // the caller's, as getcontext took them
    fp::StoreX87(&x87);
    f[0] = mxcsr | static_cast<std::uint64_t>(x87) << 32;
    f[3] = reinterpret_cast<std::uint64_t>(arg);                   // r13
    f[4] = reinterpret_cast<std::uint64_t>(fn);                    // r12
    f[7] = reinterpret_cast<std::uint64_t>(&Bof3Os_StackStart);    // the `ret` lands there with rsp = top
    return f;
#endif
}

}  // namespace bof3::os

#endif  // BOF3_OS_OWN_SWITCH
