// The crash catcher's aarch64 reading of a fault, run with no game
// (docs/arm64-linux-round.md 1.3 rows 2 and 3; wave A1, unit A1-c; for macOS
// docs/macos-round.md seams 3 and 8, wave M1, unit M1-c).
// src/hook/crash_aarch64.h holds what hook/crash_posix.cpp, hook/crash.cpp and
// hook/task_census.cpp read of an aarch64 fault: the call test (IsCall), the
// kernel's esr record (EsrOf), the access kind of a syndrome (AccessOf), the
// registers of Linux's mcontext_t (FillRegisters) and of Darwin's record
// (FillRegistersDarwin), and Darwin's test of a fault against a sent signal
// (IsAccessFault). src/hook/crash_darwin.h holds the catcher's own list of
// macOS's images and its Peek. This probe checks:
//
//   1. on every processor: IsCall against instruction words clang's
//      assembler gave for aarch64, and over all 2^32 words (exactly 2^26 BL
//      and 32 BLR words pass); EsrOf over records laid out as
//      asm/sigcontext.h lays them out; AccessOf over data and instruction
//      aborts, a write, the kernel's sanitised form, and syndromes of no
//      access; FillRegisters over a copy of mcontext_t's layout,
//      FillRegistersDarwin over a copy of Darwin's; IsAccessFault over
//      syndromes and addresses;
//   2. on aarch64 Linux and on macOS on Apple silicon, against real signals,
//      through the same handler shape as crash_posix.cpp (SA_SIGINFO,
//      SA_ONSTACK, an alternate stack): a read of 0x10, a write to a
//      read-only page, a call into a no-access page, `udf`, `brk`, and a
//      fault in a leaf two calls deep. For each: the signal, pc (CtxIp) at
//      the labelled instruction, sp (CtxSp), the registers the asm set, the
//      access kind and address, the link register, and for the chain the
//      first stack word the report's scan (crash.cpp AfterCall: aligned, in
//      our code, after a BL or BLR) would print. Then: raise(SIGSEGV) and
//      kill(SIGBUS) are told from faults (IsAccessFault, the exception state
//      they carry printed); a handler that writes pc and sp resumes there
//      (CtxSetIp: crash_posix.cpp's step-23 end on macOS); Peek reads what is
//      there and refuses what is not, without a fault; and a fault inside the
//      system's C library, with its frame chain's return addresses, as
//      information on pointer signatures. On macOS also crash_darwin.h's
//      image list: this program, the C library and a library opened later
//      are named, and the lookup is made inside the handler.
//
// Build and run here (x86-64; part 1 only), on the Pi and on a Mac (both
// parts), at -O0 and -O2, from the repository's root:
//
//   clang++ -std=c++20 -O2 -ffp-contract=off -fsigned-char -I src \
//       tools/probes/crash_context_probe.cpp -o crash_context_probe && ./crash_context_probe
//
// (On macOS `clang++` is Xcode's, which finds the SDK itself: the command is
// the same.) One line a check, then "crash_context_probe: all N checks
// passed" (exit 0), or the failures (exit 1). Lines that start "info" are
// measurements, not checks. What it does not show: the report's lines
// themselves (crash.cpp WriteReport), which need the engine; wave A2's
// BOF3X_CRASH_TEST run on the Pi shows those, and M2's on the owner's Mac.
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

#if defined(__aarch64__) && (defined(__linux__) || defined(__APPLE__))
#define PROBE_SIGNALS 1
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <dlfcn.h>
#include <mach-o/loader.h>

#include "hook/crash_darwin.h"
#else
#include <link.h>
#include <sys/uio.h>
#include <ucontext.h>
#if !defined(ESR_MAGIC)
#error "crash_context_probe: asm/sigcontext.h's ESR_MAGIC is not in view through <signal.h>"
#endif
#endif

#include "common/asm_name.h"
#include "hook/cpu_context.h"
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

// Darwin's record on arm64 (mach/arm/_structs.h, from memory: the exception
// state, then the thread state; the NEON state after them is not read).
struct FakeDarwinMcontext {
    struct {
        unsigned long long __far;
        unsigned int __esr;
        unsigned int __exception;
    } __es;
    struct {
        unsigned long long __x[29];
        unsigned long long __fp, __lr, __sp, __pc;
        unsigned int __cpsr, __pad;
    } __ss;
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

    FakeDarwinMcontext d{};
    for (int i = 0; i < 29; ++i) d.__ss.__x[i] = 0x2000000000000000ull * (i % 7 + 1) + static_cast<unsigned>(i);
    d.__ss.__fp = 0x16FDFF000ull, d.__ss.__lr = 0x100003F00ull, d.__ss.__sp = 0x16FDFEFF0ull, d.__ss.__pc = 0x100003E00ull;
    d.__ss.__cpsr = 0x60001000u, d.__ss.__pad = 0xFFFFFFFFu;
    d.__es.__far = 0x10, d.__es.__esr = 0x92000006u, d.__es.__exception = 1;
    bof3::crash::A64Regs dr;
    bof3::a64::FillRegistersDarwin(d, dr);
    same = true;
    for (int i = 0; i < 29; ++i) same = same && dr.x[i] == d.__ss.__x[i];
    Check(same && dr.x[29] == d.__ss.__fp && dr.x[30] == d.__ss.__lr,
          "FillRegistersDarwin: x0..x28 from __x, x29 from __fp, x30 from __lr");
    Check(dr.pstate == 0x60001000u && dr.fault_address == 0x10 && dr.esr == 0x92000006u,
          "FillRegistersDarwin: __cpsr (32 bits, the pad not read), __es.__far and __es.__esr");
}

void FaultTestPure() {
    using bof3::a64::IsAccessFault;
    Check(IsAccessFault(0x92000006, 0x10, 0x10), "IsAccessFault: a data abort at si_addr's address");
    Check(IsAccessFault(0x9200004F, 0x5000, 0x5000), "IsAccessFault: a data abort, a write");
    Check(IsAccessFault(0x8200000F, 0x6000, 0x6000), "IsAccessFault: an instruction abort");
    Check(IsAccessFault(0x8A000000, 0x6002, 0x6002), "IsAccessFault: a PC alignment fault (EC 0x22)");
    Check(!IsAccessFault(0x92000006, 0x10, 0), "IsAccessFault: a data abort whose address is not si_addr's: sent");
    Check(!IsAccessFault(0x56000080, 0, 0), "IsAccessFault: a system call's syndrome (EC 0x15, raise's): sent");
    Check(!IsAccessFault(0, 0, 0), "IsAccessFault: no syndrome: sent");
    Check(!IsAccessFault(0xF2000000, 0, 0), "IsAccessFault: brk's syndrome (EC 0x3C): not an access");
}

// --- 2. aarch64 Linux and macOS, real signals ----------------------------------

#if defined(PROBE_SIGNALS)

// The faulting sites, in asm so that pc, the registers and the link register
// are known exactly at -O0 and -O2 alike. AAPCS64 (and Apple's, which keeps
// x18 from us: not used here): x0 the argument; x9..x12 scratch; x29, x30
// saved by the two non-leaf frames of the chain. The names through BOF3_SYM
// (Mach-O's `_` prefix); `.type` is ELF's alone. On Mach-O a global label
// starts an atom the linker may move, so a label inside a function is an
// `.alt_entry` (from memory of ld64's rules).
#if defined(__APPLE__)
#define PROBE_FN(name) BOF3_SYM(name) ":\n"
#define PROBE_AT(name) ".alt_entry " BOF3_SYM(name) "\n" BOF3_SYM(name) ":\n"
#else
#define PROBE_FN(name) ".type " BOF3_SYM(name) ", %function\n" BOF3_SYM(name) ":\n"
#define PROBE_AT(name) BOF3_SYM(name) ":\n"
#endif
#define PROBE_GLOBL(name) ".globl " BOF3_SYM(name) "\n"
asm(".text\n"
    ".p2align 2\n"
    PROBE_GLOBL(probe_read) PROBE_GLOBL(probe_read_at) PROBE_GLOBL(probe_write) PROBE_GLOBL(probe_write_at)
    PROBE_GLOBL(probe_exec) PROBE_GLOBL(probe_exec_ret) PROBE_GLOBL(probe_udf) PROBE_GLOBL(probe_udf_at)
    PROBE_GLOBL(probe_brk) PROBE_GLOBL(probe_brk_at) PROBE_GLOBL(probe_chain_a) PROBE_GLOBL(probe_chain_a_ret)
    PROBE_GLOBL(probe_chain_b) PROBE_GLOBL(probe_chain_b_ret) PROBE_GLOBL(probe_chain_c) PROBE_GLOBL(probe_chain_c_at)
    PROBE_FN(probe_read)
    "    mov x9, x0\n"
    "    movz x10, #0xBEEF\n"
    "    movz x11, #0xCAFE, lsl #16\n"
    PROBE_AT(probe_read_at)
    "    ldr x12, [x9]\n"
    "    ret\n"
    PROBE_FN(probe_write)
    "    mov x9, x0\n"
    "    movz x10, #0x5A5A\n"
    PROBE_AT(probe_write_at)
    "    str x10, [x9]\n"
    "    ret\n"
    PROBE_FN(probe_exec)
    "    stp x29, x30, [sp, #-16]!\n"
    "    mov x29, sp\n"
    "    blr x0\n"
    PROBE_AT(probe_exec_ret)
    "    ldp x29, x30, [sp], #16\n"
    "    ret\n"
    PROBE_FN(probe_udf)
    PROBE_AT(probe_udf_at)
    "    udf #0\n"
    "    ret\n"
    PROBE_FN(probe_brk)
    PROBE_AT(probe_brk_at)
    "    brk #0\n"
    "    ret\n"
    PROBE_FN(probe_chain_a)
    "    stp x29, x30, [sp, #-16]!\n"
    "    mov x29, sp\n"
    "    bl " BOF3_SYM(probe_chain_b) "\n"
    PROBE_AT(probe_chain_a_ret)
    "    ldp x29, x30, [sp], #16\n"
    "    ret\n"
    PROBE_FN(probe_chain_b)
    "    stp x29, x30, [sp, #-16]!\n"
    "    mov x29, sp\n"
    "    bl " BOF3_SYM(probe_chain_c) "\n"
    PROBE_AT(probe_chain_b_ret)
    "    ldp x29, x30, [sp], #16\n"
    "    ret\n"
    PROBE_FN(probe_chain_c)
    PROBE_AT(probe_chain_c_at)
    "    ldr x1, [x0]\n"
    "    ret\n");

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
template <class F>
std::uintptr_t Fn(F* f) {
    return reinterpret_cast<std::uintptr_t>(f);
}

// The context record, as crash_posix.cpp reads it: Linux's mcontext_t held in
// the ucontext_t, Darwin's record behind the pointer uc_mcontext.
#if defined(__APPLE__)
auto& Mc(void* p) { return *static_cast<ucontext_t*>(p)->uc_mcontext; }
void FillOf(void* p, bof3::crash::A64Regs& r) { bof3::a64::FillRegistersDarwin(Mc(p), r); }
// An access to a mapped page without the access: Darwin raises SIGBUS for it
// (measured, wave M0-c), Linux SIGSEGV.
constexpr int kMappedSig = SIGBUS;
#else
auto& Mc(void* p) { return static_cast<ucontext_t*>(p)->uc_mcontext; }
void FillOf(void* p, bof3::crash::A64Regs& r) { bof3::a64::FillRegisters(Mc(p), r); }
constexpr int kMappedSig = SIGSEGV;
#endif

// crash_posix.cpp's Peek: the kernel copies it, never a fault.
bool Peek(std::uintptr_t addr, void* out, std::size_t n) {
#if defined(__APPLE__)
    return bof3::darwin::Peek(addr, out, n);
#else
    iovec local{out, n}, remote{reinterpret_cast<void*>(addr), n};
    return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(n);
#endif
}

// What the handler saw: crash_posix.cpp Fill's reading.
struct Got {
    int sig = 0, code = 0;
    std::uintptr_t at = 0, ip = 0,   // at: si_addr (a macro of glibc's, so not the member's name)
                   sp = 0, access_raw = 0, first_after_call = 0, words = 0;
    Access access = Access::None;
    bool fault = false;              // IsAccessFault, as crash_posix.cpp's Darwin arm tells it
    const char* image = nullptr;     // macOS: crash_darwin.h's name for pc, looked up in the handler
    bof3::crash::A64Regs r;
} g_got;
sigjmp_buf g_back;
alignas(16) unsigned char g_alt[64 * 1024];
std::uintptr_t g_text_lo = 0, g_text_hi = 0;   // this program's code (crash.cpp's InCode, the engine's)

// The handler's way out: back to the test by siglongjmp, or (Redirect) by
// returning into Landing on a stack of its own, as crash_posix.cpp's
// step-23 end does on macOS.
enum class Out { Jump, Redirect };
volatile Out g_out = Out::Jump;
alignas(16) unsigned char g_landing_stack[64 * 1024];
volatile std::uintptr_t g_landed_sp = 0;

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

[[noreturn]] void Landing() {
    volatile unsigned char here = 0;
    g_landed_sp = reinterpret_cast<std::uintptr_t>(&here);
    siglongjmp(g_back, 2);
}

void OnSignal(int sig, siginfo_t* si, void* p) {
    g_got.sig = sig;
    g_got.code = si->si_code;
    g_got.at = reinterpret_cast<std::uintptr_t>(si->si_addr);
    FillOf(p, g_got.r);
    g_got.ip = bof3::CtxIp(Mc(p));
    g_got.sp = bof3::CtxSp(Mc(p));
    if (sig == SIGSEGV || sig == SIGBUS) g_got.access = bof3::a64::AccessOf(g_got.r.esr, &g_got.access_raw);
    g_got.fault = bof3::a64::IsAccessFault(g_got.r.esr, g_got.r.fault_address, g_got.at);
#if defined(__APPLE__)
    if (const bof3::darwin::Image* image = bof3::darwin::ImageOf(g_got.ip))
        g_got.image = image->path ? bof3::darwin::BaseName(image->path) : "(no name)";
#endif
    Scan(g_got.sp);
    if (g_out == Out::Redirect) {
#if defined(__APPLE__)
        Mc(p).__ss.__sp = reinterpret_cast<std::uintptr_t>(g_landing_stack + sizeof g_landing_stack);
        Mc(p).__ss.__fp = 0;
        Mc(p).__ss.__lr = 0;
#else
        Mc(p).sp = reinterpret_cast<std::uintptr_t>(g_landing_stack + sizeof g_landing_stack);
        Mc(p).regs[29] = 0;
        Mc(p).regs[30] = 0;
#endif
        bof3::CtxSetIp(Mc(p), Fn(&Landing));
        return;
    }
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
    std::printf("      %s: signal %d code %d, pc 0x%llX, sp 0x%llX, si_addr 0x%llX, far 0x%llX, esr 0x%llX, lr 0x%llX%s%s\n",
                what, g_got.sig, g_got.code, static_cast<unsigned long long>(g_got.ip),
                static_cast<unsigned long long>(g_got.sp), static_cast<unsigned long long>(g_got.at),
                static_cast<unsigned long long>(g_got.r.fault_address), static_cast<unsigned long long>(g_got.r.esr),
                static_cast<unsigned long long>(g_got.r.x[30]), g_got.image ? ", pc in " : "",
                g_got.image ? g_got.image : "");
}

// This program's code: the executable PT_LOAD segment that holds
// `probe_read`, or on macOS crash_darwin.h's image holding it (its __TEXT).
#if defined(__APPLE__)
bool FindText() {
    bof3::darwin::ImagesStart();
    const bof3::darwin::Image* own = bof3::darwin::ImageOf(Fn(&probe_read));
    if (!own) return false;
    g_text_lo = own->text_lo, g_text_hi = own->text_hi;
    return true;
}
#else
int FindTextIn(dl_phdr_info* info, size_t, void*) {
    const std::uintptr_t at = Fn(&probe_read);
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
bool FindText() { return dl_iterate_phdr(FindTextIn, nullptr) != 0; }
#endif

volatile std::uintptr_t g_cell = 0x1122334455667788ull;   // Peek's readable word

void SignalTest(const char* argv0) {
    if (!FindText()) {
        Check(false, "the program's code is found");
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
    char line[240];
    std::printf("info  page %llu, SIGSEGV %d, SIGBUS %d, SIGILL %d, SIGTRAP %d\n", static_cast<unsigned long long>(page),
                SIGSEGV, SIGBUS, SIGILL, SIGTRAP);

    // 1. a read of 0x10 (BOF3X_CRASH_TEST's plain fault)
    Check(Fault([] { probe_read(0x10); }), "read 0x10: a signal");
    Line("read");
    Check(g_got.sig == SIGSEGV && g_got.ip == A(probe_read_at), "read: SIGSEGV, pc at the ldr");
    Check(g_got.access == Access::Read && g_got.access_raw == 0 && g_got.at == 0x10 && g_got.r.fault_address == 0x10,
          "read: Access::Read (raw 0), si_addr and far 0x10");
    Check(((g_got.r.esr >> 26) & 0x3F) == 0x24, "read: the syndrome is there, EC 0x24 (a data abort from EL0)");
    Check(g_got.fault, "read: IsAccessFault (the syndrome a data abort, far si_addr's address)");
    Check(g_got.r.x[9] == 0x10 && g_got.r.x[10] == 0xBEEF && g_got.r.x[11] == 0xCAFE0000,
          "read: x9, x10, x11 as the asm set them");
    Check(g_got.sp % 16 == 0 && g_got.sp != 0 && (g_got.sp < A(reinterpret_cast<const char*>(g_alt)) ||
                                                   g_got.sp >= A(reinterpret_cast<const char*>(g_alt)) + sizeof g_alt),
          "read: sp is the faulting code's (16-aligned, not the alternate stack)");
#if defined(__APPLE__)
    {
        const char* slash = std::strrchr(argv0, '/');
        const char* me = slash ? slash + 1 : argv0;
        std::snprintf(line, sizeof line, "read: the handler names pc's image by crash_darwin.h's list: %s (%s wanted)",
                      g_got.image ? g_got.image : "none", me);
        Check(g_got.image && std::strcmp(g_got.image, me) == 0, line);
    }
#else
    (void)argv0;
#endif

    // 2. a write to a read-only page
    void* ro = mmap(nullptr, page, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    static std::uintptr_t s_ro;
    s_ro = reinterpret_cast<std::uintptr_t>(ro);
    Check(ro != MAP_FAILED && Fault([] { probe_write(s_ro + 0x18); }), "write to a read-only page: a signal");
    Line("write");
    std::snprintf(line, sizeof line, "write: %s, pc at the str, Access::Write (raw 1), the address written",
                  kMappedSig == SIGBUS ? "SIGBUS" : "SIGSEGV");
    Check(g_got.sig == kMappedSig && g_got.ip == A(probe_write_at) && g_got.access == Access::Write &&
              g_got.access_raw == 1 && g_got.at == s_ro + 0x18,
          line);
    Check(g_got.fault, "write: IsAccessFault");

    // 3. a call into a no-access page (BOF3X_CRASH_TEST=:own's shape)
    void* none = mmap(nullptr, page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    static std::uintptr_t s_none;
    s_none = reinterpret_cast<std::uintptr_t>(none);
    Check(none != MAP_FAILED && Fault([] { probe_exec(s_none); }), "call into a no-access page: a signal");
    Line("execute");
    std::snprintf(line, sizeof line, "execute: %s, pc and si_addr the page, Access::Execute (raw 8)",
                  kMappedSig == SIGBUS ? "SIGBUS" : "SIGSEGV");
    Check(g_got.sig == kMappedSig && g_got.ip == s_none && g_got.access == Access::Execute && g_got.access_raw == 8 &&
              g_got.at == s_none,
          line);
    Check(g_got.fault, "execute: IsAccessFault");
    std::uint32_t before = 0;
    std::memcpy(&before, probe_exec_ret - 4, sizeof before);
    Check(g_got.r.x[30] == A(probe_exec_ret) && bof3::a64::IsCall(before),
          "execute: lr is the return address after the blr (no signature in it), and IsCall reads that blr");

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

    // 7. signals sent, not faults: crash_posix.cpp's Darwin arm must not read
    //    them as an access (Linux tells them by si_code, and its kernel may
    //    keep a past fault's syndrome: there a line of information only)
    Check(Fault([] { raise(SIGSEGV); }), "raise(SIGSEGV): a signal");
    Line("raise SIGSEGV");
#if defined(__APPLE__)
    Check(g_got.sig == SIGSEGV && !g_got.fault, "raise(SIGSEGV): not IsAccessFault (a signal sent)");
#else
    std::printf("info  raise(SIGSEGV): IsAccessFault %s (Linux's catcher reads si_code, not this)\n", g_got.fault ? "yes" : "no");
#endif
    Check(Fault([] { kill(getpid(), SIGBUS); }), "kill(SIGBUS): a signal");
    Line("kill SIGBUS");
#if defined(__APPLE__)
    Check(g_got.sig == SIGBUS && !g_got.fault, "kill(SIGBUS): not IsAccessFault (a signal sent)");
#else
    std::printf("info  kill(SIGBUS): IsAccessFault %s (Linux's catcher reads si_code, not this)\n", g_got.fault ? "yes" : "no");
#endif

    // 8. the handler writes pc and sp and returns: the thread runs on there
    g_out = Out::Redirect;
    g_landed_sp = 0;
    {
        int how = 0;
        g_got = Got{};
        if ((how = sigsetjmp(g_back, 1)) == 0) probe_read(0x10);
        g_out = Out::Jump;
        std::snprintf(line, sizeof line, "resume: the handler wrote pc (CtxSetIp) and sp and returned; Landing ran on "
                      "its own stack (sp 0x%llX)", static_cast<unsigned long long>(g_landed_sp));
        Check(how == 2 && g_landed_sp >= A(reinterpret_cast<const char*>(g_landing_stack)) &&
                  g_landed_sp < A(reinterpret_cast<const char*>(g_landing_stack)) + sizeof g_landing_stack,
              line);
    }

    // 9. Peek: what is there, and what is not, without a fault
    {
        std::uintptr_t v = 0;
        const bool here = Peek(reinterpret_cast<std::uintptr_t>(&g_cell), &v, sizeof v);
        Check(here && v == 0x1122334455667788ull, "Peek: a readable word, read");
        Check(!Peek(0x10, &v, sizeof v), "Peek: 0x10 refused");
        Check(!Peek(s_none, &v, sizeof v), "Peek: a no-access page refused");
        Check(!Peek(0x300000000000ull, &v, sizeof v), "Peek: an unmapped word above 4 GB refused");
        std::uint32_t insn = 0;
        Check(Peek(A(probe_exec_ret) - 4, &insn, sizeof insn) && insn == before, "Peek: a code word, read");
    }

    // 10. a fault in the system's C library: pc, lr and the frame chain's
    //     return addresses, for pointer signatures (information: the report
    //     names the system's frames, it does not depend on them)
    {
        static volatile std::uintptr_t s_bad = 0x10;
        static char s_buf[64];
        Check(Fault([] { std::snprintf(s_buf, sizeof s_buf, "%s", reinterpret_cast<const char*>(s_bad)); }),
              "a fault inside the C library (snprintf of a string at 0x10): a signal");
        Line("in the C library");
        std::printf("info  in the C library: pc %s our code, lr 0x%llX%s\n",
                    g_got.ip >= g_text_lo && g_got.ip < g_text_hi ? "in" : "not in",
                    static_cast<unsigned long long>(g_got.r.x[30]),
                    (g_got.r.x[30] >> 47) ? " (bits above 47 set: a signature?)" : " (no bit above 47)");
        std::uintptr_t fp = g_got.r.x[29];
        int frames = 0, signed_lr = 0;
        for (; fp && frames < 16; ++frames) {
            std::uintptr_t pair[2];
            if (!Peek(fp, pair, sizeof pair)) break;
            const std::uintptr_t lr = pair[1];
            const char* name = "";
#if defined(__APPLE__)
            const std::uintptr_t plain = lr & ((1ull << 47) - 1);
            if (const bof3::darwin::Image* image = bof3::darwin::ImageOf(plain))
                name = image->path ? bof3::darwin::BaseName(image->path) : "(no name)";
#endif
            if (lr >> 47) ++signed_lr;
            std::printf("info    frame %d: saved lr 0x%016llX %s\n", frames, static_cast<unsigned long long>(lr), name);
            if (pair[0] <= fp) break;   // the chain goes up the stack
            fp = pair[0];
        }
        std::printf("info  in the C library: %d frames read, %d saved lr with bits above 47\n", frames, signed_lr);
    }

#if defined(__APPLE__)
    // 11. crash_darwin.h's image list
    {
        const int n = bof3::darwin::g_image_count.load();
        std::snprintf(line, sizeof line, "images: dyld's add-image callback gave %d images (%d lost past the table)", n,
                      bof3::darwin::g_images_lost.load());
        Check(n > 1 && bof3::darwin::g_images_lost.load() == 0, line);
        const bof3::darwin::Image* own = bof3::darwin::ImageOf(Fn(&probe_read));
        const auto* mh = own ? reinterpret_cast<const mach_header_64*>(own->base) : nullptr;
        std::snprintf(line, sizeof line, "images: this program's base is a 64-bit Mach header (MH_EXECUTE), its __TEXT "
                      "0x%llX..0x%llX, extent 0x%llX..0x%llX",
                      static_cast<unsigned long long>(own ? own->text_lo : 0), static_cast<unsigned long long>(own ? own->text_hi : 0),
                      static_cast<unsigned long long>(own ? own->lo : 0), static_cast<unsigned long long>(own ? own->hi : 0));
        Check(mh && mh->magic == MH_MAGIC_64 && mh->filetype == MH_EXECUTE && own->lo <= own->text_lo &&
                  own->text_hi <= own->hi && own->base == own->text_lo,
              line);
        std::size_t (*len)(const char*) = &std::strlen;
        const bof3::darwin::Image* libc = bof3::darwin::ImageOf(Fn(len));
        std::snprintf(line, sizeof line, "images: strlen is named by another image: %s+0x%llX",
                      libc && libc->path ? bof3::darwin::BaseName(libc->path) : "none",
                      static_cast<unsigned long long>(libc ? Fn(len) - libc->base : 0));
        Check(libc && libc != own && libc->path, line);
        void* z = dlopen("/usr/lib/libz.1.dylib", RTLD_NOW);
        void* zv = z ? dlsym(z, "zlibVersion") : nullptr;
        const bof3::darwin::Image* zi = zv ? bof3::darwin::ImageOf(reinterpret_cast<std::uintptr_t>(zv)) : nullptr;
        std::snprintf(line, sizeof line, "images: a library opened after the start is added and named: %s (libz.1.dylib "
                      "wanted; %d images now)", zi && zi->path ? bof3::darwin::BaseName(zi->path) : "none",
                      bof3::darwin::g_image_count.load());
        Check(zi && zi->path && std::strcmp(bof3::darwin::BaseName(zi->path), "libz.1.dylib") == 0, line);
    }
#endif
}

#endif

}  // namespace

int main(int argc, char** argv) {
    (void)argc;
    CallTest();
    EsrTest();
    AccessTest();
    FillTest();
    FaultTestPure();
#if defined(PROBE_SIGNALS)
    SignalTest(argv[0]);
#else
    (void)argv;
    std::printf("      the real-signal checks are aarch64 Linux's and macOS's alone: not run on this processor\n");
#endif
    if (g_failed) {
        std::printf("crash_context_probe: %d of %d checks failed\n", g_failed, g_checks);
        return 1;
    }
    std::printf("crash_context_probe: all %d checks passed\n", g_checks);
    return 0;
}
