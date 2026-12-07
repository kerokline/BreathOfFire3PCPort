// The crash catcher's aarch64 reading of a fault, run with no game
// (docs/arm64-linux-round.md 1.3 rows 2 and 3; wave A1, unit A1-c).
// src/hook/crash_aarch64.h holds what hook/crash_posix.cpp, hook/crash.cpp and
// hook/task_census.cpp read of an aarch64 fault: the call test (IsCall), the
// kernel's esr record (EsrOf), the access kind of a syndrome (AccessOf) and
// the registers of Linux's mcontext_t (FillRegisters). This probe checks:
//
//   1. on every processor: IsCall against instruction words clang's
//      assembler gave for aarch64, and over all 2^32 words (exactly 2^26 BL
//      and 32 BLR words pass); EsrOf over records laid out as
//      asm/sigcontext.h lays them out; AccessOf over data and instruction
//      aborts, a write, the kernel's sanitised form, and syndromes of no
//      access; FillRegisters over a copy of mcontext_t's layout;
//   2. on aarch64 Linux only, against real signals, through the same
//      handler shape as crash_posix.cpp (SA_SIGINFO, SA_ONSTACK, an
//      alternate stack): a read of 0x10, a write to a read-only page, a call
//      into a no-access page, `udf`, `brk`, and a fault in a leaf two calls
//      deep. For each: the signal, pc (CtxIp) at the labelled instruction,
//      sp (CtxSp), the registers the asm set, the access kind and address,
//      the link register, and for the chain the first stack word the
//      report's scan (crash.cpp AfterCall: aligned, in our code, after a BL
//      or BLR) would print.
//
// Build and run here (x86-64; part 1 only) and on the Pi (both parts), at -O0
// and -O2, from the repository's root:
//
//   clang++ -std=c++20 -O2 -ffp-contract=off -fsigned-char -I src \
//       tools/probes/crash_context_probe.cpp -o crash_context_probe && ./crash_context_probe
//
// One line a check, then "crash_context_probe: all N checks passed" (exit 0),
// or the failures (exit 1). What it does not show: the report's lines
// themselves (crash.cpp WriteReport), which need the engine; wave A2's
// BOF3X_CRASH_TEST run on the Pi shows those.
#if defined(__aarch64__) && defined(__linux__)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "hook/crash_aarch64.h"

#if defined(__aarch64__) && defined(__linux__)
#include <link.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <unistd.h>

#include "hook/cpu_context.h"
#if !defined(ESR_MAGIC)
#error "crash_context_probe: asm/sigcontext.h's ESR_MAGIC is not in view through <signal.h>"
#endif
#endif

namespace {

using bof3::crash::Access;

int g_checks = 0, g_failed = 0;
void Check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) ++g_failed;
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// --- 1. every processor ------------------------------------------------------

// clang 21, --target=aarch64-linux-gnu -march=armv8.3-a, llvm-objdump -d.
constexpr std::uint32_t kCalls[] = {
    0x94000000,   // bl .
    0x95FFFFFF,   // bl .+0x7fffffc
    0x96000000,   // bl .-0x8000000
    0x94000001,   // bl .+4
    0xD63F0000,   // blr x0
    0xD63F0220,   // blr x17
    0xD63F03C0,   // blr x30
};
constexpr std::uint32_t kNotCalls[] = {
    0xD61F0200,   // br x16
    0x14000000,   // b .
    0xD65F03C0,   // ret
    0xD65F00A0,   // ret x5
    0xD73F0822,   // blraa x1, x2
    0xD63F087F,   // blraaz x3
    0xD4200000,   // brk #0
    0x00000000,   // udf #0
    0xD503201F,   // nop
};

void CallTest() {
    bool ok = true;
    for (std::uint32_t w : kCalls) ok = ok && bof3::a64::IsCall(w);
    Check(ok, "IsCall: the assembler's bl and blr words are calls");
    ok = true;
    for (std::uint32_t w : kNotCalls) ok = ok && !bof3::a64::IsCall(w);
    Check(ok, "IsCall: br, b, ret, blraa, blraaz, brk, udf and nop are not");
    ok = true;
    for (unsigned n = 0; n < 31; ++n) ok = ok && bof3::a64::IsCall(0xD63F0000u | (n << 5));
    Check(ok, "IsCall: blr x0..x30");
    std::uint64_t bl = 0, blr = 0, other = 0;
    std::uint32_t w = 0;
    do {
        if (bof3::a64::IsCall(w)) {
            if ((w >> 26) == 0x25) ++bl;
            else if ((w & 0xFFFFFC1Fu) == 0xD63F0000u) ++blr;
            else ++other;
        }
    } while (++w != 0);
    char line[160];
    std::snprintf(line, sizeof line, "IsCall over all 2^32 words: %llu bl, %llu blr, %llu other (2^26, 32, 0 wanted)",
                  static_cast<unsigned long long>(bl), static_cast<unsigned long long>(blr),
                  static_cast<unsigned long long>(other));
    Check(bl == (1ull << 26) && blr == 32 && other == 0, line);
}

// A record of __reserved: {u32 magic, u32 size} and the body (asm/sigcontext.h).
std::size_t PutRecord(unsigned char* at, std::uint32_t magic, std::uint32_t size, std::uint64_t first = 0) {
    std::memcpy(at, &magic, 4);
    std::memcpy(at + 4, &size, 4);
    if (size >= 16) std::memcpy(at + 8, &first, 8);
    return size;
}
constexpr std::uint32_t kFpsimdMagic = 0x46508001, kExtraMagic = 0x45585401;

void EsrTest() {
    alignas(16) unsigned char r[4096];
    std::memset(r, 0, sizeof r);
    std::size_t at = PutRecord(r, kFpsimdMagic, 0x210);
    at += PutRecord(r + at, bof3::a64::kEsrMagic, 16, 0x92000046ull);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0x92000046ull, "EsrOf: fpsimd, then esr, then the end: the syndrome");
    std::memset(r, 0, sizeof r);
    PutRecord(r, bof3::a64::kEsrMagic, 16, 0x82000007ull);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0x82000007ull, "EsrOf: esr first");
    std::memset(r, 0, sizeof r);
    at = PutRecord(r, kFpsimdMagic, 0x210);
    at += PutRecord(r + at, kExtraMagic, 0x20);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0, "EsrOf: fpsimd, extra_context, the end: none (0)");
    std::memset(r, 0, sizeof r);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0, "EsrOf: the end at once: none");
    std::memset(r, 0, sizeof r);
    PutRecord(r, kFpsimdMagic, 0x2000);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0, "EsrOf: a record longer than __reserved: none, nothing read past it");
    std::memset(r, 0, sizeof r);
    PutRecord(r, kFpsimdMagic, 4);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0, "EsrOf: a record shorter than its head: none");
    std::memset(r, 0, sizeof r);
    at = PutRecord(r, kFpsimdMagic, sizeof r - 8);
    PutRecord(r + at, bof3::a64::kEsrMagic, 8);
    Check(bof3::a64::EsrOf(r, sizeof r) == 0, "EsrOf: an esr head with no room for the syndrome: none");
}

void AccessTest() {
    struct Case {
        std::uint64_t esr;
        Access access;
        std::uintptr_t raw;
        const char* what;
    };
    const Case cases[] = {
        {0x92000006, Access::Read, 0, "a data abort from EL0, a read (translation fault, level 2)"},
        {0x92000046, Access::Write, 1, "a data abort from EL0, WnR set: a write"},
        {0x9200004F, Access::Write, 1, "a data abort from EL0, a write (permission fault, level 3)"},
        {0x96000006, Access::Read, 0, "a data abort from the same level, a read"},
        {0x92000050, Access::Write, 1, "the kernel's sanitised data abort (FSC_FAULT, WnR kept)"},
        {0x8200000F, Access::Execute, 8, "an instruction abort from EL0 (permission fault, level 3)"},
        {0x86000006, Access::Execute, 8, "an instruction abort from the same level"},
        {0x82000010, Access::Execute, 8, "the kernel's sanitised instruction abort"},
        {0x02000000, Access::Other, 0x02000000, "EC 0 (an unknown reason, udf's): no access, the syndrome as raw"},
        {0xF2000000, Access::Other, 0xF2000000, "EC 0x3C (brk): no access"},
        {0, Access::Other, 0, "no syndrome (0): Other, raw 0"},
    };
    for (const Case& c : cases) {
        std::uintptr_t raw = 0xDEAD;
        const Access a = bof3::a64::AccessOf(c.esr, &raw);
        char line[200];
        std::snprintf(line, sizeof line, "AccessOf 0x%08llX: %s", static_cast<unsigned long long>(c.esr), c.what);
        Check(a == c.access && raw == c.raw, line);
    }
}

// mcontext_t's layout on aarch64 (sys/ucontext.h, _GNU_SOURCE names).
struct FakeMcontext {
    unsigned long long fault_address;
    unsigned long long regs[31];
    unsigned long long sp;
    unsigned long long pc;
    unsigned long long pstate;
    alignas(16) unsigned char __reserved[4096];
};

void FillTest() {
    FakeMcontext m{};
    for (int i = 0; i < 31; ++i) m.regs[i] = 0x1000000000000000ull * (i % 15 + 1) + static_cast<unsigned>(i);
    m.sp = 0x7FFFF000, m.pc = 0x400000, m.pstate = 0x8000000060001000ull, m.fault_address = 0x10;
    std::size_t at = PutRecord(m.__reserved, kFpsimdMagic, 0x210);
    PutRecord(m.__reserved + at, bof3::a64::kEsrMagic, 16, 0x92000006);
    bof3::crash::A64Regs r;
    bof3::a64::FillRegisters(m, r);
    bool same = true;
    for (int i = 0; i < 31; ++i) same = same && r.x[i] == m.regs[i];
    Check(same, "FillRegisters: x0..x30 as the context holds them");
    Check(r.pstate == m.pstate && r.fault_address == 0x10 && r.esr == 0x92000006,
          "FillRegisters: pstate (all 64 bits), the fault address and the esr record's syndrome");
}

// --- 2. aarch64 Linux, real signals -------------------------------------------

#if defined(__aarch64__) && defined(__linux__)

// The faulting sites, in asm so that pc, the registers and the link register
// are known exactly at -O0 and -O2 alike. AAPCS64: x0 the argument; x9..x12
// scratch; x29, x30 saved by the two non-leaf frames of the chain.
asm(R"(
    .text
    .p2align 2
    .globl probe_read, probe_read_at, probe_write, probe_write_at, probe_exec, probe_exec_ret
    .globl probe_udf, probe_udf_at, probe_brk, probe_brk_at
    .globl probe_chain_a, probe_chain_a_ret, probe_chain_b, probe_chain_b_ret, probe_chain_c, probe_chain_c_at
    .type probe_read, %function
probe_read:
    mov x9, x0
    movz x10, #0xBEEF
    movz x11, #0xCAFE, lsl #16
probe_read_at:
    ldr x12, [x9]
    ret
    .type probe_write, %function
probe_write:
    mov x9, x0
    movz x10, #0x5A5A
probe_write_at:
    str x10, [x9]
    ret
    .type probe_exec, %function
probe_exec:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    blr x0
probe_exec_ret:
    ldp x29, x30, [sp], #16
    ret
    .type probe_udf, %function
probe_udf:
probe_udf_at:
    udf #0
    ret
    .type probe_brk, %function
probe_brk:
probe_brk_at:
    brk #0
    ret
    .type probe_chain_a, %function
probe_chain_a:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl probe_chain_b
probe_chain_a_ret:
    ldp x29, x30, [sp], #16
    ret
    .type probe_chain_b, %function
probe_chain_b:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    bl probe_chain_c
probe_chain_b_ret:
    ldp x29, x30, [sp], #16
    ret
    .type probe_chain_c, %function
probe_chain_c:
probe_chain_c_at:
    ldr x1, [x0]
    ret
)");

extern "C" {
void probe_read(std::uintptr_t);
void probe_write(std::uintptr_t);
void probe_exec(std::uintptr_t);
void probe_udf();
void probe_brk();
void probe_chain_a(std::uintptr_t);
extern const char probe_read_at[], probe_write_at[], probe_exec_ret[], probe_udf_at[], probe_brk_at[];
extern const char probe_chain_a_ret[], probe_chain_b_ret[], probe_chain_c_at[];
}

std::uintptr_t A(const char* p) { return reinterpret_cast<std::uintptr_t>(p); }

// What the handler saw: crash_posix.cpp Fill's reading.
struct Got {
    int sig = 0, code = 0;
    std::uintptr_t at = 0, ip = 0,   // at: si_addr (a macro of glibc's, so not the member's name)
                   sp = 0, access_raw = 0, first_after_call = 0, words = 0;
    Access access = Access::None;
    bof3::crash::A64Regs r;
} g_got;
sigjmp_buf g_back;
alignas(16) unsigned char g_alt[64 * 1024];
std::uintptr_t g_text_lo = 0, g_text_hi = 0;   // this program's executable segment (crash.cpp's InCode, the engine's)

bool Peek(std::uintptr_t addr, void* out, std::size_t n) {   // crash_posix.cpp's: the kernel copies it, never a fault
    iovec local{out, n}, remote{reinterpret_cast<void*>(addr), n};
    return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(n);
}

// crash.cpp's scan with its aarch64 AfterCall: the first word up the stack that
// is aligned, in our code and after a BL or BLR.
void Scan(std::uintptr_t sp) {
    for (std::uint32_t off = 0; off < 0x2000; off += 8) {
        std::uintptr_t v = 0;
        if (!Peek(sp + off, &v, sizeof v)) break;
        ++g_got.words;
        std::uint32_t insn;
        if (v % 4 != 0 || v < g_text_lo || v >= g_text_hi || !Peek(v - 4, &insn, sizeof insn)) continue;
        if (bof3::a64::IsCall(insn)) {
            g_got.first_after_call = v;
            return;
        }
    }
}

void OnSignal(int sig, siginfo_t* si, void* p) {
    const ucontext_t* uc = static_cast<const ucontext_t*>(p);
    g_got.sig = sig;
    g_got.code = si->si_code;
    g_got.at = reinterpret_cast<std::uintptr_t>(si->si_addr);
    bof3::a64::FillRegisters(uc->uc_mcontext, g_got.r);
    g_got.ip = bof3::CtxIp(uc->uc_mcontext);
    g_got.sp = bof3::CtxSp(uc->uc_mcontext);
    if (sig == SIGSEGV || sig == SIGBUS) g_got.access = bof3::a64::AccessOf(g_got.r.esr, &g_got.access_raw);
    Scan(g_got.sp);
    siglongjmp(g_back, 1);
}

template <class F>
bool Fault(F f) {
    g_got = Got{};
    if (sigsetjmp(g_back, 1) == 0) {
        f();
        return false;   // no signal
    }
    return true;
}

void Line(const char* what) {
    std::printf("      %s: signal %d code %d, pc 0x%llX, sp 0x%llX, si_addr 0x%llX, far 0x%llX, esr 0x%llX, lr 0x%llX\n", what,
                g_got.sig, g_got.code, static_cast<unsigned long long>(g_got.ip), static_cast<unsigned long long>(g_got.sp),
                static_cast<unsigned long long>(g_got.at), static_cast<unsigned long long>(g_got.r.fault_address),
                static_cast<unsigned long long>(g_got.r.esr), static_cast<unsigned long long>(g_got.r.x[30]));
}

// The executable PT_LOAD segment that holds `probe_read`.
int FindText(dl_phdr_info* info, size_t, void*) {
    const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(&probe_read);
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        const std::uintptr_t lo = info->dlpi_addr + ph.p_vaddr, hi = lo + ph.p_memsz;
        if (ph.p_type == PT_LOAD && (ph.p_flags & PF_X) && at >= lo && at < hi) {
            g_text_lo = lo, g_text_hi = hi;
            return 1;
        }
    }
    return 0;
}

void SignalTest() {
    if (!dl_iterate_phdr(FindText, nullptr)) {
        Check(false, "the program's executable segment is found");
        return;
    }
    stack_t alt{};
    alt.ss_sp = g_alt;
    alt.ss_size = sizeof g_alt;
    struct sigaction sa{};
    sa.sa_sigaction = OnSignal;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    bool armed = sigaltstack(&alt, nullptr) == 0;
    for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGTRAP}) armed = armed && sigaction(s, &sa, nullptr) == 0;
    Check(armed, "the handler armed as crash_posix.cpp arms it (SA_SIGINFO | SA_ONSTACK, an alternate stack)");
    const std::uintptr_t page = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE));
    char line[200];

    // 1. a read of 0x10 (BOF3X_CRASH_TEST's plain fault)
    Check(Fault([] { probe_read(0x10); }), "read 0x10: a signal");
    Line("read");
    Check(g_got.sig == SIGSEGV && g_got.ip == A(probe_read_at), "read: SIGSEGV, pc at the ldr");
    Check(g_got.access == Access::Read && g_got.access_raw == 0 && g_got.at == 0x10 && g_got.r.fault_address == 0x10,
          "read: Access::Read (raw 0), si_addr and far 0x10");
    Check(((g_got.r.esr >> 26) & 0x3F) == 0x24, "read: the esr record is there, EC 0x24 (a data abort from EL0)");
    Check(g_got.r.x[9] == 0x10 && g_got.r.x[10] == 0xBEEF && g_got.r.x[11] == 0xCAFE0000,
          "read: x9, x10, x11 as the asm set them");
    Check(g_got.sp % 16 == 0 && g_got.sp != 0 && (g_got.sp < A(reinterpret_cast<const char*>(g_alt)) ||
                                                   g_got.sp >= A(reinterpret_cast<const char*>(g_alt)) + sizeof g_alt),
          "read: sp is the faulting code's (16-aligned, not the alternate stack)");

    // 2. a write to a read-only page
    void* ro = mmap(nullptr, page, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    static std::uintptr_t s_ro;
    s_ro = reinterpret_cast<std::uintptr_t>(ro);
    Check(ro != MAP_FAILED && Fault([] { probe_write(s_ro + 0x18); }), "write to a read-only page: a signal");
    Line("write");
    Check(g_got.sig == SIGSEGV && g_got.ip == A(probe_write_at) && g_got.access == Access::Write &&
              g_got.access_raw == 1 && g_got.at == s_ro + 0x18,
          "write: SIGSEGV, pc at the str, Access::Write (raw 1), the address written");

    // 3. a call into a no-access page (BOF3X_CRASH_TEST=:own's shape)
    void* none = mmap(nullptr, page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    static std::uintptr_t s_none;
    s_none = reinterpret_cast<std::uintptr_t>(none);
    Check(none != MAP_FAILED && Fault([] { probe_exec(s_none); }), "call into a no-access page: a signal");
    Line("execute");
    Check(g_got.sig == SIGSEGV && g_got.ip == s_none && g_got.access == Access::Execute && g_got.access_raw == 8 &&
              g_got.at == s_none,
          "execute: SIGSEGV, pc and si_addr the page, Access::Execute (raw 8)");
    std::uint32_t before = 0;
    std::memcpy(&before, probe_exec_ret - 4, sizeof before);
    Check(g_got.r.x[30] == A(probe_exec_ret) && bof3::a64::IsCall(before),
          "execute: lr is the return address after the blr, and IsCall reads that blr");

    // 4. udf (what text.cpp's GlyphTrap would raise) and 5. brk
    Check(Fault([] { probe_udf(); }), "udf: a signal");
    Line("udf");
    Check(g_got.sig == SIGILL && g_got.ip == A(probe_udf_at) && g_got.access == Access::None, "udf: SIGILL, pc at the udf");
    Check(Fault([] { probe_brk(); }), "brk: a signal");
    Line("brk");
    Check(g_got.sig == SIGTRAP && g_got.ip == A(probe_brk_at), "brk: SIGTRAP, pc at the brk itself (x86's int3 leaves it after)");

    // 6. a fault in a leaf two calls deep: lr names the leaf's caller; the scan
    //    finds the outer caller's return address saved on the stack first
    Check(Fault([] { probe_chain_a(0x10); }), "chain: a signal");
    Line("chain");
    Check(g_got.sig == SIGSEGV && g_got.ip == A(probe_chain_c_at), "chain: pc at the leaf's ldr");
    Check(g_got.r.x[30] == A(probe_chain_b_ret), "chain: lr is the return into the leaf's caller (never on the stack)");
    std::snprintf(line, sizeof line, "chain: the scan's first word after a call is the return into the outer caller "
                  "(0x%llX of %llu words read)", static_cast<unsigned long long>(g_got.first_after_call),
                  static_cast<unsigned long long>(g_got.words));
    Check(g_got.first_after_call == A(probe_chain_a_ret), line);
}

#endif

}  // namespace

int main() {
    CallTest();
    EsrTest();
    AccessTest();
    FillTest();
#if defined(__aarch64__) && defined(__linux__)
    SignalTest();
#else
    std::printf("      the real-signal checks are aarch64 Linux's alone: not run on this processor\n");
#endif
    if (g_failed) {
        std::printf("crash_context_probe: %d of %d checks failed\n", g_failed, g_checks);
        return 1;
    }
    std::printf("crash_context_probe: all %d checks passed\n", g_checks);
    return 0;
}
