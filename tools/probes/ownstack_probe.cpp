// The own stack and the placed stack on Android, run with no game: the tree's
// own src/os/posix/own_stack.cpp and placed.cpp (their Android arm, the
// stack switch of os/posix/stack_switch.h) compiled beside this file and
// driven from it, so that the switch runs on the device before the game links
// it (docs/android-round.md 1.3 seam 6; wave N1, unit N1-u). The kind of
// tools/probes/taskstack_probe.cpp. Layout constants only; no game data. Not
// a player file.
//
// The cases, each a counted line:
//   switch   Bof3Os_StackSwitch alone: two sides ping-pong 100000 times, each
//            loading its own pattern into the whole callee-saved set (aarch64
//            x19..x29 and d8..d15; x86-64 rbx, rbp, r12..r15) and its own
//            floating-point control state (FPCR; MXCSR and the x87 control
//            word) before each switch, and reading both back after it
//   entry    a first frame's entry: sp exactly at the top (aarch64) or the
//            return slot at top - 8 (x86-64), the ABI's alignment
//   runs     OwnStack::Run 100000 times: Done, the function's sp 16-aligned at
//            its entry (x86-64: 8 mod 16), its locals inside the own stack,
//            SwitchedStack answering the stack's range on it and nothing after
//   locals   compiled code with live doubles and integers in callee-saved
//            registers across 200 runs, against the same code run straight
//   clobber  a run whose function clobbers every callee-saved register (the
//            compiler saves them, as the ABI has it) while the caller holds
//            patterns in all of them
//   deep     a call chain of about 900 KB on a 1 MB own stack, five times
//   fpmode   callers_fp_mode true: the caller's rounding mode on the stack
//            each run, the caller's own back after; false: the stack keeps
//            the mode it left with, the caller its own
//   nested   an own stack run from another own stack, and from itself (Nested)
//   unwind   _Unwind_Backtrace from a function on the own stack and on the
//            placed stack ends (end of stack) at Bof3Os_StackStart
//   thread   the stack run from a second thread after the first
//   placed   RunOnPlacedStack on [0x60000, 0x160000) of a 4 GB window on a
//            4 GB boundary (the based image's, exe_host_posix.cpp kStackLo,
//            kStackHi): the function there, PlacedStack's range, sp - window a
//            32-bit word, an own stack run from it, a deep chain, a second
//            placed run refused (EINVAL), and the window's no-access page
//            under the range
//   guard    in a child process: an overflow of an own stack faults in its
//            guard page; an overflow of the placed range faults in the page
//            under it (SIGSEGV on the alternate stack, the address checked)
// The last line says how many failed; the program ends 0 when none did.
//
// Built with the NDK's clang++ (the same flags as the game's objects: the
// NDK's own, flags.cmake, and the tree's), each at -O0 and -O2, from the repo's root:
//   $NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++ --target=aarch64-linux-android26 \
//       -std=c++20 -O2 -fPIE -pie -static-libstdc++ -funwind-tables -fstack-protector-strong \
//       -D_FORTIFY_SOURCE=2 -ffunction-sections -fdata-sections -falign-functions=16 \
//       -fno-strict-aliasing -ffp-contract=off -fsigned-char -I src -o ownstack_probe \
//       tools/probes/ownstack_probe.cpp src/os/posix/own_stack.cpp src/os/posix/placed.cpp
//   (x86_64-linux-android26 for the emulator). Run from `adb shell` in /data/local/tmp.
#if !defined(__ANDROID__) || (!defined(__aarch64__) && !defined(__x86_64__))
#error "ownstack_probe: the Android switch's probe (aarch64 and x86-64); Linux keeps glibc's swapcontext"
#endif

#include <cerrno>
#include <cfenv>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unwind.h>

#include "os/fp_control.h"
#include "os/own_stack.h"
#include "os/placed.h"
#include "os/posix/own_stack_range.h"
#include "os/posix/stack_switch.h"

namespace fp = bof3::os::fp;
using bof3::os::OwnStack;
using bof3::os::OwnStackResult;
using bof3::os::StackRange;

extern "C" __attribute__((visibility("hidden"))) void Bof3Os_StackStart() noexcept;

namespace {

unsigned g_failed = 0, g_counted = 0;

void Line(bool ok, const char* fmt, ...) {
    ++g_counted;
    if (!ok) ++g_failed;
    std::printf("%s  ", ok ? "ok  " : "FAIL");
    va_list ap;
    va_start(ap, fmt);
    std::vprintf(fmt, ap);
    va_end(ap);
    std::printf("\n");
    std::fflush(stdout);
}

std::uintptr_t Sp() {
    std::uintptr_t v;
#if defined(__aarch64__)
    asm volatile("mov %0, sp" : "=r"(v));
#else
    asm volatile("movq %%rsp, %0" : "=r"(v));
#endif
    return v;
}

bool Inside(const void* p, const StackRange& r) {
    return static_cast<const char*>(p) >= static_cast<const char*>(r.limit) &&
           static_cast<const char*>(p) < static_cast<const char*>(r.base);
}

// The floating-point control state, raw: FPCR, or the MXCSR and the x87 control word.
struct Fpc {
    std::uint64_t a = 0, b = 0;
    bool operator==(const Fpc& o) const { return a == o.a && b == o.b; }
};
Fpc GetFpc() {
    Fpc f;
#if defined(__aarch64__)
    f.a = fp::Fpcr();
#else
    std::uint32_t m;
    std::uint16_t c;
    fp::StoreMxcsr(&m);
    fp::StoreX87(&c);
    f.a = m;
    f.b = c;
#endif
    return f;
}
void SetFpc(const Fpc& f) {
#if defined(__aarch64__)
    fp::SetFpcr(f.a);
#else
    const std::uint32_t m = static_cast<std::uint32_t>(f.a);
    const std::uint16_t c = static_cast<std::uint16_t>(f.b);
    fp::LoadMxcsr(&m);
    fp::LoadX87(&c);
#endif
}
// Two modes unlike each other and the default: toward zero; upward with flush to zero.
#if defined(__aarch64__)
const Fpc kModeA{3ull << 22, 0}, kModeB{(1ull << 22) | (1ull << 24), 0};
#else
const Fpc kModeA{0x7F80, 0x0F7F}, kModeB{0x5F80 | 0x8000, 0x087F};
#endif

}  // namespace

// ---- the witness: the whole callee-saved set loaded, a switch, the set read back ----------------
//
// Probe_Witness(in, out, from, to): saves the caller's set (it is a function
// like any other), loads in[] into the set, Bof3Os_StackSwitch(from, to), and
// when the switch comes back stores the set to out[] and puts the caller's
// back. in/out: aarch64 x19..x29 then d8..d15 (19 words); x86-64 rbx, rbp,
// r12..r15 (6 words).
#if defined(__aarch64__)
constexpr unsigned kSetWords = 19;
asm(R"(
    .text
    .p2align 4
    .globl Probe_Witness
    .hidden Probe_Witness
    .type Probe_Witness, %function
Probe_Witness:
    sub sp, sp, #192
    stp d8, d9, [sp, #0]
    stp d10, d11, [sp, #16]
    stp d12, d13, [sp, #32]
    stp d14, d15, [sp, #48]
    stp x19, x20, [sp, #64]
    stp x21, x22, [sp, #80]
    stp x23, x24, [sp, #96]
    stp x25, x26, [sp, #112]
    stp x27, x28, [sp, #128]
    stp x29, x30, [sp, #144]
    stp x1, x2, [sp, #160]
    str x3, [sp, #176]
    ldp x19, x20, [x0, #0]
    ldp x21, x22, [x0, #16]
    ldp x23, x24, [x0, #32]
    ldp x25, x26, [x0, #48]
    ldp x27, x28, [x0, #64]
    ldr x29, [x0, #80]
    ldp d8, d9, [x0, #88]
    ldp d10, d11, [x0, #104]
    ldp d12, d13, [x0, #120]
    ldp d14, d15, [x0, #136]
    ldr x0, [sp, #168]
    ldr x1, [sp, #176]
    bl Bof3Os_StackSwitch
    ldr x0, [sp, #160]
    stp x19, x20, [x0, #0]
    stp x21, x22, [x0, #16]
    stp x23, x24, [x0, #32]
    stp x25, x26, [x0, #48]
    stp x27, x28, [x0, #64]
    str x29, [x0, #80]
    stp d8, d9, [x0, #88]
    stp d10, d11, [x0, #104]
    stp d12, d13, [x0, #120]
    stp d14, d15, [x0, #136]
    ldp d8, d9, [sp, #0]
    ldp d10, d11, [sp, #16]
    ldp d12, d13, [sp, #32]
    ldp d14, d15, [sp, #48]
    ldp x19, x20, [sp, #64]
    ldp x21, x22, [sp, #80]
    ldp x23, x24, [sp, #96]
    ldp x25, x26, [sp, #112]
    ldp x27, x28, [sp, #128]
    ldp x29, x30, [sp, #144]
    add sp, sp, #192
    ret
    .size Probe_Witness, . - Probe_Witness

    .p2align 4
    .globl Probe_EntrySp
    .hidden Probe_EntrySp
    .type Probe_EntrySp, %function
Probe_EntrySp:
    mov x9, sp
    adrp x10, g_entry_sp
    str x9, [x10, :lo12:g_entry_sp]
    b Probe_EntryBody
    .size Probe_EntrySp, . - Probe_EntrySp

    .p2align 4
    .globl Probe_RunEntrySp
    .hidden Probe_RunEntrySp
    .type Probe_RunEntrySp, %function
Probe_RunEntrySp:
    mov x9, sp
    adrp x10, g_entry_sp
    str x9, [x10, :lo12:g_entry_sp]
    ret
    .size Probe_RunEntrySp, . - Probe_RunEntrySp
)");
#else
constexpr unsigned kSetWords = 6;
asm(R"(
    .text
    .p2align 4
    .globl Probe_Witness
    .hidden Probe_Witness
    .type Probe_Witness, @function
Probe_Witness:
    pushq %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    subq $24, %rsp
    movq %rsi, 0(%rsp)
    movq %rdx, 8(%rsp)
    movq %rcx, 16(%rsp)
    movq 0(%rdi), %rbx
    movq 8(%rdi), %rbp
    movq 16(%rdi), %r12
    movq 24(%rdi), %r13
    movq 32(%rdi), %r14
    movq 40(%rdi), %r15
    movq 8(%rsp), %rdi
    movq 16(%rsp), %rsi
    call Bof3Os_StackSwitch
    movq 0(%rsp), %rax
    movq %rbx, 0(%rax)
    movq %rbp, 8(%rax)
    movq %r12, 16(%rax)
    movq %r13, 24(%rax)
    movq %r14, 32(%rax)
    movq %r15, 40(%rax)
    addq $24, %rsp
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbx
    popq %rbp
    ret
    .size Probe_Witness, . - Probe_Witness

    .p2align 4
    .globl Probe_EntrySp
    .hidden Probe_EntrySp
    .type Probe_EntrySp, @function
Probe_EntrySp:
    movq %rsp, g_entry_sp(%rip)
    jmp Probe_EntryBody
    .size Probe_EntrySp, . - Probe_EntrySp

    .p2align 4
    .globl Probe_RunEntrySp
    .hidden Probe_RunEntrySp
    .type Probe_RunEntrySp, @function
Probe_RunEntrySp:
    movq %rsp, g_entry_sp(%rip)
    ret
    .size Probe_RunEntrySp, . - Probe_RunEntrySp
)");
#endif

extern "C" {
__attribute__((visibility("hidden"))) void Probe_Witness(const std::uint64_t* in, std::uint64_t* out, void** from, void* to);
__attribute__((visibility("hidden"))) void Probe_EntrySp(void* arg);   // records sp at entry, then Probe_EntryBody
__attribute__((visibility("hidden"))) void Probe_RunEntrySp(void* arg);   // records sp at entry and returns
__attribute__((visibility("hidden"))) std::uintptr_t g_entry_sp = 0;
__attribute__((visibility("hidden"))) void Probe_EntryBody(void* arg);
}

namespace {

// ---- switch: the primitive, two sides ----------------------------------------------------------

struct PingPong {
    void* a = nullptr;   // side A's sp while B runs
    void* b = nullptr;   // side B's sp while A runs
    unsigned n = 0;
    unsigned bad_set_a = 0, bad_set_b = 0, bad_fp_a = 0, bad_fp_b = 0;
    bool b_done = false;
};

void Pattern(std::uint64_t* p, std::uint64_t seed) {
    for (unsigned i = 0; i < kSetWords; ++i) p[i] = (seed * 0x9E3779B97F4A7C15ull) ^ (0x0101010101010101ull * (i + 1)) ^ (seed << 7);
}

void SideB(void* arg) {
    PingPong* const pp = static_cast<PingPong*>(arg);
    std::uint64_t in[kSetWords], out[kSetWords];
    for (unsigned i = 0; i < pp->n; ++i) {
        Pattern(in, 0xB000000 + i);
        SetFpc(kModeB);
        Probe_Witness(in, out, &pp->b, pp->a);
        if (std::memcmp(in, out, sizeof in) != 0) ++pp->bad_set_b;
        if (!(GetFpc() == kModeB)) ++pp->bad_fp_b;
    }
    pp->b_done = true;
    std::uint64_t in2[kSetWords], out2[kSetWords];
    Pattern(in2, 1);
    Probe_Witness(in2, out2, &pp->b, pp->a);   // the last switch back; never resumed
    std::abort();
}

void CaseSwitch() {
    constexpr std::size_t kBytes = 256 * 1024;
    void* const m = mmap(nullptr, kBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
    if (m == MAP_FAILED) {
        Line(false, "switch: mmap failed (%d)", errno);
        return;
    }
    const Fpc saved = GetFpc();
    PingPong pp;
    pp.n = 100000;
    void* const first = bof3::os::StackFirstFrame(static_cast<char*>(m) + kBytes, &SideB, &pp);
    std::uint64_t in[kSetWords], out[kSetWords];
    unsigned i = 0;
    void* to = first;
    for (; i <= pp.n; ++i) {
        Pattern(in, 0xA000000 + i);
        SetFpc(kModeA);
        Probe_Witness(in, out, &pp.a, to);
        to = pp.b;
        if (std::memcmp(in, out, sizeof in) != 0) ++pp.bad_set_a;
        if (!(GetFpc() == kModeA)) ++pp.bad_fp_a;
        if (pp.b_done) break;
    }
    SetFpc(saved);
    Line(pp.b_done && i == pp.n && pp.bad_set_a == 0 && pp.bad_set_b == 0,
         "switch: %u round trips; the set (%u words) kept on side A %u bad, side B %u bad", i, kSetWords, pp.bad_set_a,
         pp.bad_set_b);
    Line(pp.bad_fp_a == 0 && pp.bad_fp_b == 0,
         "switch: each side's floating-point control (%s) its own: side A %u bad, side B %u bad",
#if defined(__aarch64__)
         "FPCR",
#else
         "MXCSR and x87 control word",
#endif
         pp.bad_fp_a, pp.bad_fp_b);
    munmap(m, kBytes);
}

// ---- entry: a first frame's sp -----------------------------------------------------------------

void* g_entry_back = nullptr;
void* g_entry_self = nullptr;

}  // namespace

extern "C" void Probe_EntryBody(void*) {
    Bof3Os_StackSwitch(&g_entry_self, g_entry_back);
    std::abort();
}

namespace {

void CaseEntry() {
    alignas(16) static unsigned char stack[64 * 1024];
    char* const top = reinterpret_cast<char*>(stack) + sizeof stack;
    g_entry_sp = 0;
    Bof3Os_StackSwitch(&g_entry_back, bof3::os::StackFirstFrame(top, &Probe_EntrySp, nullptr));
#if defined(__aarch64__)
    // The trampoline's `blr` leaves sp as the `ret` left it: the top.
    const std::uintptr_t want = reinterpret_cast<std::uintptr_t>(top);
    Line(g_entry_sp == want && g_entry_sp % 16 == 0, "entry: sp at the function's entry 0x%llx, the top 0x%llx (16-aligned)",
         (unsigned long long)g_entry_sp, (unsigned long long)want);
#else
    // The trampoline's `call` pushes its return address at top - 8: rsp + 8 is 16-aligned.
    const std::uintptr_t want = reinterpret_cast<std::uintptr_t>(top) - 8;
    Line(g_entry_sp == want && (g_entry_sp + 8) % 16 == 0,
         "entry: rsp at the function's entry 0x%llx, top - 8 = 0x%llx ((rsp + 8) 16-aligned)", (unsigned long long)g_entry_sp,
         (unsigned long long)want);
#endif
}

// ---- runs, locals, clobber, deep, fpmode, nested, unwind, thread -------------------------------

OwnStack g_stack{{64 * 1024, 1024 * 1024, false, false}};
OwnStack g_inner{{64 * 1024, 256 * 1024, false, false}};

struct RunCheck {
    unsigned calls = 0, misaligned = 0, outside = 0, no_range = 0;
};
RunCheck g_rc;

}  // namespace

namespace {

void RunFn(void*) {
    ++g_rc.calls;
    volatile int local = 0;
    StackRange r;
    if (!bof3::os::SwitchedStack(&r)) {
        ++g_rc.no_range;
        return;
    }
    if (!Inside(const_cast<int*>(&local), r)) ++g_rc.outside;
}

void CaseRuns() {
    unsigned not_done = 0;
    for (unsigned i = 0; i < 100000; ++i)
        if (g_stack.Run(&RunFn, nullptr) != OwnStackResult::Done) ++not_done;
    StackRange r;
    const bool after = bof3::os::SwitchedStack(&r);
    Line(not_done == 0 && g_rc.calls == 100000 && g_rc.outside == 0 && g_rc.no_range == 0 && !after,
         "runs: 100000 runs, %u not Done, %u calls, locals outside the range %u, no range %u, a range after the runs: %s",
         not_done, g_rc.calls, g_rc.outside, g_rc.no_range, after ? "yes" : "no");
    // The function's own entry sp, through the naked stub.
    unsigned misaligned = 0;
    for (unsigned i = 0; i < 1000; ++i) {
        g_entry_sp = 0;
        g_stack.Run(&Probe_RunEntrySp, nullptr);   // a naked stub: sp as Entry's call left it
#if defined(__aarch64__)
        if (g_entry_sp == 0 || g_entry_sp % 16 != 0) ++misaligned;
#else
        if (g_entry_sp == 0 || (g_entry_sp + 8) % 16 != 0) ++misaligned;
#endif
    }
    Line(misaligned == 0, "runs: the function's sp at its entry the ABI's alignment on 1000 runs (%u not; last 0x%llx)", misaligned,
         (unsigned long long)g_entry_sp);
}

// locals: the same arithmetic straight and with a run between every step.
__attribute__((noinline)) double Mix(bool with_runs, long long* ints) {
    double a = 1.25, b = -3.5, c = 0.1, d = 7.0, e = 1e-3, f = 2.0, g = 0.5, h = 9.75;
    long long i0 = 1, i1 = 3, i2 = 5, i3 = 7, i4 = 11, i5 = 13, i6 = 17, i7 = 19, i8 = 23, i9 = 29;
    for (int k = 0; k < 200; ++k) {
        if (with_runs) g_stack.Run(&RunFn, nullptr);
        a = a * 1.0001 + b * 0.5;
        b = b - c * d;
        c = c + e * f;
        d = d * 0.999 + g;
        e = e + h * 1e-6;
        f = f * 1.0002 - e;
        g = g + a * 1e-4;
        h = h - b * 1e-5;
        i0 = i0 * 3 + i9;
        i1 += i0 ^ i8;
        i2 = i2 * 5 - i7;
        i3 += i2 >> 3;
        i4 ^= i3 * 7;
        i5 = i5 + i4 % 1009;
        i6 = i6 * 11 + i5;
        i7 += i6 >> 5;
        i8 = i8 ^ (i7 << 2);
        i9 += i8 % 977;
    }
    ints[0] = i0 + i1 + i2 + i3 + i4;
    ints[1] = i5 + i6 + i7 + i8 + i9;
    return a + b + c + d + e + f + g + h;
}

void CaseLocals() {
    long long straight[2], ran[2];
    const double s = Mix(false, straight);
    const double r = Mix(true, ran);
    Line(std::memcmp(&s, &r, sizeof s) == 0 && straight[0] == ran[0] && straight[1] == ran[1],
         "locals: 8 doubles and 10 integers live across 200 runs equal the straight run (%.17g / %.17g)", s, r);
}

// clobber: the function clobbers the whole set (declared, so its prologue saves it).
void ClobberFn(void*) {
#if defined(__aarch64__)
    asm volatile(
        "mov x19, #0x1919\n\tmov x20, #0x2020\n\tmov x21, #0x2121\n\tmov x22, #0x2222\n\tmov x23, #0x2323\n\t"
        "mov x24, #0x2424\n\tmov x25, #0x2525\n\tmov x26, #0x2626\n\tmov x27, #0x2727\n\tmov x28, #0x2828\n\t"
        "fmov d8, x19\n\tfmov d9, x20\n\tfmov d10, x21\n\tfmov d11, x22\n\tfmov d12, x23\n\tfmov d13, x24\n\t"
        "fmov d14, x25\n\tfmov d15, x26\n\t" ::
            : "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27", "x28", "d8", "d9", "d10", "d11", "d12", "d13",
              "d14", "d15");
#else
    asm volatile("movq $0x1111, %%rbx\n\tmovq $0x1212, %%r12\n\tmovq $0x1313, %%r13\n\tmovq $0x1414, %%r14\n\tmovq $0x1515, %%r15\n\t" ::
                     : "rbx", "r12", "r13", "r14", "r15");
#endif
    SetFpc(kModeB);   // the stack's own mode (callers_fp_mode false): the caller's must come back
}

void CaseClobber() {
    // The caller's set loaded by the witness's own way: a witness here would switch; so the
    // compiled caller holds values the compiler keeps in callee-saved registers, asked by asm.
    unsigned bad = 0, bad_fp = 0;
    for (int k = 0; k < 1000; ++k) {
        const Fpc saved = GetFpc();
        SetFpc(kModeA);
#if defined(__aarch64__)
        register std::uint64_t r19 asm("x19") = 0x1900000000ull + k, r20 asm("x20") = 0x2000000000ull + k,
                                                r21 asm("x21") = 0x2100000000ull + k, r22 asm("x22") = 0x2200000000ull + k,
                                                r23 asm("x23") = 0x2300000000ull + k, r24 asm("x24") = 0x2400000000ull + k,
                                                r25 asm("x25") = 0x2500000000ull + k, r26 asm("x26") = 0x2600000000ull + k,
                                                r27 asm("x27") = 0x2700000000ull + k, r28 asm("x28") = 0x2800000000ull + k;
        asm volatile("" : "+r"(r19), "+r"(r20), "+r"(r21), "+r"(r22), "+r"(r23), "+r"(r24), "+r"(r25), "+r"(r26), "+r"(r27),
                     "+r"(r28));
        g_stack.Run(&ClobberFn, nullptr);
        asm volatile("" : "+r"(r19), "+r"(r20), "+r"(r21), "+r"(r22), "+r"(r23), "+r"(r24), "+r"(r25), "+r"(r26), "+r"(r27),
                     "+r"(r28));
        const std::uint64_t got[10] = {r19, r20, r21, r22, r23, r24, r25, r26, r27, r28};
        const std::uint64_t want[10] = {0x19, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28};
        for (int j = 0; j < 10; ++j)
            if (got[j] != (want[j] << 32) + k) ++bad;
#else
        register std::uint64_t rbx asm("rbx") = 0xB0000000ull + k, r12 asm("r12") = 0xC0000000ull + k,
                                                r13 asm("r13") = 0xD0000000ull + k, r14 asm("r14") = 0xE0000000ull + k,
                                                r15 asm("r15") = 0xF0000000ull + k;
        asm volatile("" : "+r"(rbx), "+r"(r12), "+r"(r13), "+r"(r14), "+r"(r15));
        g_stack.Run(&ClobberFn, nullptr);
        asm volatile("" : "+r"(rbx), "+r"(r12), "+r"(r13), "+r"(r14), "+r"(r15));
        if (rbx != 0xB0000000ull + k || r12 != 0xC0000000ull + k || r13 != 0xD0000000ull + k || r14 != 0xE0000000ull + k ||
            r15 != 0xF0000000ull + k)
            ++bad;
#endif
        if (!(GetFpc() == kModeA)) ++bad_fp;
        SetFpc(saved);
    }
    Line(bad == 0 && bad_fp == 0,
         "clobber: 1000 runs of a function that clobbers the set and sets its own floating-point mode: the caller's "
         "registers %u bad, its mode %u bad",
         bad, bad_fp);
}

// deep: about `bytes` of frames, each touched whole.
__attribute__((noinline)) unsigned long long Deep(unsigned n) {
    volatile unsigned char pad[1000];
    for (unsigned i = 0; i < sizeof pad; ++i) pad[i] = static_cast<unsigned char>(n + i);
    if (n == 0) return pad[7];
    return Deep(n - 1) + pad[n % sizeof pad];
}
unsigned long long g_deep_got = 0;
unsigned long long DeepWant(unsigned n) {
    unsigned long long s = static_cast<unsigned char>(7);   // pad[7] at n = 0: (0 + 7)
    for (unsigned k = 1; k <= n; ++k) s += static_cast<unsigned char>(k + k % 1000);
    return s;
}

std::uintptr_t g_deepest = 0;
__attribute__((noinline)) unsigned long long DeepMark(unsigned n) {
    volatile unsigned char pad[1000];
    for (unsigned i = 0; i < sizeof pad; ++i) pad[i] = static_cast<unsigned char>(n + i);
    if (n == 0) {
        g_deepest = Sp();
        return pad[7];
    }
    return DeepMark(n - 1) + pad[n % sizeof pad];
}
void DeepMarkFn(void* arg) { g_deep_got = DeepMark(*static_cast<unsigned*>(arg)); }

void CaseDeep() {
    // Calibrate: how deep 100 levels go, then a count that uses about 900 KB of the 1 MB.
    unsigned n = 100;
    g_stack.Run(&DeepMarkFn, &n);
    struct Top {
        static void Fn(void* p) { *static_cast<std::uintptr_t*>(p) = Sp(); }
    };
    std::uintptr_t top_sp = 0;
    g_stack.Run(&Top::Fn, &top_sp);
    const std::uintptr_t per = (top_sp - g_deepest) / 100;
    unsigned levels = per ? static_cast<unsigned>(900 * 1024 / per) : 0;
    unsigned bad = 0;
    std::uintptr_t used = 0;
    for (int k = 0; k < 5; ++k) {
        g_deepest = 0;
        g_stack.Run(&DeepMarkFn, &levels);
        if (g_deep_got != DeepWant(levels)) ++bad;
        used = top_sp - g_deepest;
    }
    Line(per > 0 && bad == 0 && used > 850 * 1024 && used < 1000 * 1024,
         "deep: %u levels of %llu bytes, %llu KB of the 1024 KB stack used, five times; the sums %s", levels,
         (unsigned long long)per, (unsigned long long)(used / 1024), bad ? "differ" : "equal the straight count");
}

// fpmode
int g_seen_round = -1;
void SeeRound(void*) { g_seen_round = std::fegetround(); }
void SetRound(void* m) {
    g_seen_round = std::fegetround();
    std::fesetround(*static_cast<int*>(m));
}

void CaseFpMode() {
    OwnStack carried{{64 * 1024, 256 * 1024, true, false}};
    OwnStack own{{64 * 1024, 256 * 1024, false, false}};
    const int saved = std::fegetround();
    bool ok = true;
    // Carried: each run sees the caller's mode, the caller keeps its own.
    int zero = FE_TOWARDZERO;
    std::fesetround(FE_UPWARD);
    carried.Run(&SetRound, &zero);
    ok &= g_seen_round == FE_UPWARD && std::fegetround() == FE_UPWARD;
    std::fesetround(FE_DOWNWARD);
    carried.Run(&SeeRound, nullptr);
    ok &= g_seen_round == FE_DOWNWARD && std::fegetround() == FE_DOWNWARD;
    const bool carried_ok = ok;
    // Not carried: the first run sees the mode at the stack's making, later runs the stack's own.
    ok = true;
    std::fesetround(FE_UPWARD);
    own.Run(&SetRound, &zero);   // made here: starts with the caller's (upward), leaves toward zero
    ok &= g_seen_round == FE_UPWARD && std::fegetround() == FE_UPWARD;
    std::fesetround(FE_DOWNWARD);
    own.Run(&SeeRound, nullptr);
    ok &= g_seen_round == FE_TOWARDZERO && std::fegetround() == FE_DOWNWARD;
    std::fesetround(saved);
    Line(carried_ok, "fpmode: callers_fp_mode true: each run sees the caller's rounding mode, the caller keeps its own");
    Line(ok, "fpmode: callers_fp_mode false: the first run sees the mode at the making, the next the stack's own; the caller "
             "keeps its own");
}

// nested
struct NestCheck {
    bool inner_ran = false, inner_range = false, outer_range_after = false, self_refused = false;
};
NestCheck g_nest;
StackRange g_outer_range{};
void InnerFn(void*) {
    StackRange r;
    g_nest.inner_ran = true;
    volatile int local = 0;
    g_nest.inner_range = bof3::os::SwitchedStack(&r) && Inside(const_cast<int*>(&local), r);
}
void OuterFn(void*) {
    StackRange r;
    bof3::os::SwitchedStack(&g_outer_range);
    for (int k = 0; k < 1000; ++k) g_inner.Run(&InnerFn, nullptr);
    g_nest.outer_range_after =
        bof3::os::SwitchedStack(&r) && r.limit == g_outer_range.limit && r.base == g_outer_range.base;
    g_nest.self_refused = g_stack.Run(&InnerFn, nullptr) == OwnStackResult::Nested;
}

void CaseNested() {
    const OwnStackResult res = g_stack.Run(&OuterFn, nullptr);
    Line(res == OwnStackResult::Done && g_nest.inner_ran && g_nest.inner_range && g_nest.outer_range_after,
         "nested: 1000 runs of an inner own stack from an outer one; the inner range on it, the outer's after");
    Line(g_nest.self_refused, "nested: a run of the outer stack from itself refused (Nested)");
}

// unwind
struct Walk {
    unsigned frames = 0;
    bool at_start = false;
    _Unwind_Reason_Code end = _URC_NO_REASON;
};
_Unwind_Reason_Code WalkOne(_Unwind_Context* c, void* p) {
    Walk* const w = static_cast<Walk*>(p);
    const std::uintptr_t pc = _Unwind_GetIP(c);
    const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(&Bof3Os_StackStart);
    if (pc > start && pc <= start + 16) w->at_start = true;
    return ++w->frames < 100 ? _URC_NO_REASON : _URC_NORMAL_STOP;
}
Walk g_walk;
__attribute__((noinline)) void WalkFn(void*) {
    g_walk = Walk{};
    g_walk.end = _Unwind_Backtrace(&WalkOne, &g_walk);
}

void CaseUnwind(const char* where) {
    Line(g_walk.at_start && g_walk.frames < 100 && g_walk.end == _URC_END_OF_STACK,
         "unwind: on the %s: %u frames, ends with end of stack (%d), the last at Bof3Os_StackStart: %s", where, g_walk.frames,
         (int)g_walk.end, g_walk.at_start ? "yes" : "no");
}

// thread
void CaseThread() {
    bool done = false, ranged = false;
    std::thread t([&] {
        struct L {
            static void Fn(void* p) {
                StackRange r;
                *static_cast<bool*>(p) = bof3::os::SwitchedStack(&r);
            }
        };
        done = g_stack.Run(&L::Fn, &ranged) == OwnStackResult::Done;
        StackRange r;
        ranged = ranged && !bof3::os::SwitchedStack(&r);
    });
    t.join();
    Line(done && ranged, "thread: the stack run from a second thread: Done, its range on it there and none after");
}

// ---- placed ------------------------------------------------------------------------------------

constexpr std::uint64_t kFourGb = 0x100000000ull;
constexpr std::uint32_t kStackLo = 0x60000, kStackHi = 0x160000;
std::uintptr_t g_window = 0;

bool Reserve() {
    void* p = mmap(nullptr, 2 * kFourGb, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) return false;
    const std::uintptr_t lo = reinterpret_cast<std::uintptr_t>(p);
    const std::uintptr_t aligned = (lo + kFourGb - 1) & ~(kFourGb - 1);
    if (aligned > lo) munmap(p, aligned - lo);
    if (aligned + kFourGb < lo + 2 * kFourGb)
        munmap(reinterpret_cast<void*>(aligned + kFourGb), lo + 2 * kFourGb - aligned - kFourGb);
    g_window = aligned;
    return mprotect(reinterpret_cast<void*>(g_window + kStackLo), kStackHi - kStackLo, PROT_READ | PROT_WRITE) == 0;
}

struct PlacedCheck {
    bool ran = false, inside = false, ranged = false, word = false, own_ok = false, own_range_ok = false, deep_ok = false,
         again_refused = false, ranged_after_own = false;
    std::uintptr_t sp = 0;
};
PlacedCheck g_pc;

void PlacedFn(void*) {
    g_pc.ran = true;
    volatile int local = 0;
    const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(&local);
    g_pc.inside = at >= g_window + kStackLo && at < g_window + kStackHi;
    g_pc.sp = Sp();
    g_pc.word = g_pc.sp - g_window < kFourGb;
    StackRange r;
    g_pc.ranged = bof3::os::PlacedStack(&r) && r.limit == reinterpret_cast<void*>(g_window + kStackLo) &&
                  r.base == reinterpret_cast<void*>(g_window + kStackHi);
    // An own stack from the placed one, as the game's render and sound do.
    g_rc = RunCheck{};
    unsigned bad = 0;
    for (int k = 0; k < 1000; ++k)
        if (g_stack.Run(&RunFn, nullptr) != OwnStackResult::Done) ++bad;
    g_pc.own_ok = bad == 0 && g_rc.calls == 1000;
    g_pc.own_range_ok = g_rc.outside == 0 && g_rc.no_range == 0;
    g_pc.ranged_after_own = bof3::os::PlacedStack(&r) && !bof3::os::SwitchedStack(&r);
    // About 900 KB of the 1 MB range.
    const unsigned levels = 800;
    g_pc.deep_ok = Deep(levels) == DeepWant(levels);
    errno = 0;
    g_pc.again_refused = !bof3::os::RunOnPlacedStack(reinterpret_cast<void*>(g_window + kStackLo),
                                                     reinterpret_cast<void*>(g_window + kStackHi), &RunFn, nullptr) &&
                         errno == EINVAL;
    WalkFn(nullptr);
}

void CasePlaced() {
    if (!Reserve()) {
        Line(false, "placed: the 4 GB window could not be reserved (%d)", errno);
        return;
    }
    unsigned failed_runs = 0;
    for (int k = 0; k < 100; ++k) {
        g_pc = PlacedCheck{};
        if (!bof3::os::RunOnPlacedStack(reinterpret_cast<void*>(g_window + kStackLo), reinterpret_cast<void*>(g_window + kStackHi),
                                        &PlacedFn, nullptr) ||
            !g_pc.ran)
            ++failed_runs;
    }
    StackRange r;
    Line(failed_runs == 0 && !bof3::os::PlacedStack(&r), "placed: 100 runs on [window + 0x%X, window + 0x%X), window 0x%llx: "
         "all returned true, no placed range after", kStackLo, kStackHi, (unsigned long long)g_window);
    Line(g_pc.inside && g_pc.ranged && g_pc.word,
         "placed: the function's locals in the range, PlacedStack's range the given one, sp - window = 0x%llx (a 32-bit word)",
         (unsigned long long)(g_pc.sp - g_window));
    Line(g_pc.own_ok && g_pc.own_range_ok && g_pc.ranged_after_own,
         "placed: 1000 own-stack runs from the placed stack: Done, the own range on it, the placed range after");
    Line(g_pc.deep_ok, "placed: an 800-level chain (about 800 KB) on the range");
    Line(g_pc.again_refused, "placed: a placed run from inside one refused (EINVAL)");
    CaseUnwind("placed stack");
}

// ---- guard (child processes) -------------------------------------------------------------------

std::uintptr_t g_guard_lo = 0, g_guard_hi = 0;
alignas(16) unsigned char g_alt[64 * 1024];

void OnSegv(int, siginfo_t* si, void*) {
    const std::uintptr_t a = reinterpret_cast<std::uintptr_t>(si->si_addr);
    _exit(a >= g_guard_lo && a < g_guard_hi ? 42 : 43);
}

__attribute__((noinline)) unsigned long long Forever(unsigned long long n) {
    volatile unsigned char pad[256];
    for (unsigned i = 0; i < sizeof pad; ++i) pad[i] = static_cast<unsigned char>(n);
    if (n == ~0ull) return 0;   // never: the guard ends the chain long before
    return Forever(n + 1) + pad[n % sizeof pad];
}
void OverflowOwn(void*) {
    StackRange r;
    bof3::os::SwitchedStack(&r);
    const std::uintptr_t page = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE));
    g_guard_hi = reinterpret_cast<std::uintptr_t>(r.limit);
    g_guard_lo = g_guard_hi - page;
    Forever(0);
}
void OverflowPlaced(void*) {
    const std::uintptr_t page = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE));
    g_guard_hi = g_window + kStackLo;
    g_guard_lo = g_guard_hi - page;
    Forever(0);
}

int Child(bool placed) {
    const pid_t pid = fork();
    if (pid == 0) {
        stack_t alt{};
        alt.ss_sp = g_alt;
        alt.ss_size = sizeof g_alt;
        sigaltstack(&alt, nullptr);
        struct sigaction sa{};
        sa.sa_sigaction = &OnSegv;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigaction(SIGSEGV, &sa, nullptr);
        if (placed) {
            bof3::os::RunOnPlacedStack(reinterpret_cast<void*>(g_window + kStackLo), reinterpret_cast<void*>(g_window + kStackHi),
                                       &OverflowPlaced, nullptr);
        } else {
            OwnStack s{{64 * 1024, 256 * 1024, false, false}};
            s.Run(&OverflowOwn, nullptr);
        }
        _exit(44);   // the overflow did not fault
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
}

void CaseGuard() {
    const int own = Child(false);
    Line(own == 42, "guard: an own stack's overflow faults in its guard page (child's code %d: 42 in the page, 43 elsewhere)", own);
    if (g_window) {
        const int placed = Child(true);
        Line(placed == 42, "guard: the placed range's overflow faults in the page under it (child's code %d)", placed);
    }
}

}  // namespace

int main() {
    std::printf("ownstack_probe: %s, page %ld bytes\n",
#if defined(__aarch64__)
                "aarch64",
#else
                "x86-64",
#endif
                sysconf(_SC_PAGESIZE));
    CaseSwitch();
    CaseEntry();
    CaseRuns();
    CaseLocals();
    CaseClobber();
    CaseDeep();
    CaseFpMode();
    CaseNested();
    g_stack.Run(&WalkFn, nullptr);
    CaseUnwind("own stack");
    CaseThread();
    CasePlaced();
    CaseGuard();
    std::printf("result: %u of %u failed\n", g_failed, g_counted);
    return g_failed ? 1 : 0;
}
