// The crash catcher's reading of an aarch64 fault (docs/arm64-linux-round.md
// 1.3 rows 2 and 3, wave A1-c): the registers of Linux's mcontext_t, the
// access the kernel's exception syndrome names, and the call test that makes
// a stack word a return address (crash.cpp's scan, task_census.cpp's chain).
// For macOS on Apple silicon (docs/macos-round.md seam 8, wave M1-c) also the
// registers of Darwin's context record and the test that tells a fault the
// processor raised from a signal sent by kill or raise.
//
// Plain C++ over words and bytes, with no type of aarch64's own, so that it
// compiles and is checked on every processor:
// tools/probes/crash_context_probe.cpp runs it on x86-64 against instruction
// words clang's assembler gave for aarch64 and a context laid out by hand,
// and on an aarch64 Linux system against real signals.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "hook/crash_report.h"

namespace bof3::a64 {

// Whether a 32-bit A64 instruction is a call, so that the word after it is a
// return address: BL <imm26> or BLR <Xn>.
//   BL   100101 imm26                         (i & 0xFC000000) == 0x94000000
//   BLR  1101011 0 0 01 11111 000000 Rn 00000 (i & 0xFFFFFC1F) == 0xD63F0000
// Checked against clang 21's assembler for aarch64-linux-gnu (llvm-objdump of
// bl at three offsets and blr x0, x17, x30: 94000000, 95FFFFFF, 96000000,
// 94000001, D63F0000, D63F0220, D63F03C0; and br, b, ret, blraa, blraaz, brk
// and udf, which fail it). The pointer-authenticating calls (BLRAA, BLRAAZ,
// BLRAB, BLRABZ) are not calls here: no build of ours asks for them
// (no -mbranch-protection, no arm64e).
constexpr bool IsCall(std::uint32_t i) {
    return (i & 0xFC000000u) == 0x94000000u || (i & 0xFFFFFC1Fu) == 0xD63F0000u;
}

// The kernel's records in mcontext_t's __reserved (asm/sigcontext.h): each
// begins {u32 magic, u32 size}, the size its whole length; a zero magic ends
// them. The esr record is {head, u64 esr}, and it lies in __reserved itself
// when it is there at all (the header's note 1 on extra_context), so the
// extra space is not followed. 0: no esr record (the kernel writes one for a
// fault that has a syndrome).
constexpr std::uint32_t kEsrMagic = 0x45535201;
// (crash_posix.cpp holds it to asm/sigcontext.h's ESR_MAGIC: this header
// includes no system header, src/os's rule, tools/os_census.py --headers.)

inline std::uint64_t EsrOf(const unsigned char* reserved, std::size_t n) {
    std::size_t at = 0;
    while (n - at >= 8) {
        std::uint32_t magic, size;
        std::memcpy(&magic, reserved + at, sizeof magic);
        std::memcpy(&size, reserved + at + 4, sizeof size);
        if (magic == 0 || size < 8 || size > n - at) return 0;
        if (magic == kEsrMagic) {
            if (size < 16) return 0;
            std::uint64_t esr;
            std::memcpy(&esr, reserved + at + 8, sizeof esr);
            return esr;
        }
        at += size;
    }
    return 0;
}

// The access an exception syndrome names (Arm's ESR_ELx, from memory of the
// Architecture Reference Manual, not read here: EC is bits 31..26; 0x20 and
// 0x21 an instruction abort, from a lower or the same level; 0x24 and 0x25 a
// data abort, whose ISS bit 6, WnR, is set for a write). raw is what the x86
// catcher gives for its three kinds (Windows' 8, 1 and 0); for any other
// syndrome, and 0 (none), the access is Other and raw the syndrome itself.
inline crash::Access AccessOf(std::uint64_t esr, std::uintptr_t* raw) {
    const unsigned ec = static_cast<unsigned>((esr >> 26) & 0x3F);
    if (ec == 0x20 || ec == 0x21) {
        *raw = 8;
        return crash::Access::Execute;
    }
    if (ec == 0x24 || ec == 0x25) {
        const bool write = (esr >> 6) & 1;
        *raw = write ? 1 : 0;
        return write ? crash::Access::Write : crash::Access::Read;
    }
    *raw = static_cast<std::uintptr_t>(esr);
    return crash::Access::Other;
}

// A context's registers into the report's: M is Linux's mcontext_t on aarch64
// (sys/ucontext.h, _GNU_SOURCE's names: fault_address, regs[31], pstate,
// __reserved), or the probe's copy of its layout. Its pc and sp are the
// caller's to read, through cpu_context.h (CtxIp, CtxSp) as every other
// reader of a context takes them.
template <class M>
inline void FillRegisters(const M& m, crash::A64Regs& r) {
    for (int i = 0; i < 31; ++i) r.x[i] = m.regs[i];
    r.pstate = m.pstate;
    r.fault_address = m.fault_address;
    r.esr = EsrOf(m.__reserved, sizeof m.__reserved);
}

// The same from Darwin's context record: M is what uc_mcontext points to on
// macOS (a pointer there, measured: wave M0-c, tools/platform_probe/
// signal_probe.cpp read uc->uc_mcontext->__ss.__pc), or the probe's copy of
// its layout. The thread state __ss holds x0..x28 in __x[29], then __fp,
// __lr, __sp, __pc and the 32-bit __cpsr; the exception state __es holds the
// fault address register __far and the 32-bit syndrome __esr (the names but
// __ss.__pc are from memory of the SDK's mach/arm/_structs.h; the probe reads
// each against a real fault). An arm64 process gets the plain record, not
// arm64e's signed one (__DARWIN_OPAQUE_ARM_THREAD_STATE64), so no field
// carries a pointer signature. pc and sp through cpu_context.h, as above.
template <class M>
inline void FillRegistersDarwin(const M& m, crash::A64Regs& r) {
    for (int i = 0; i < 29; ++i) r.x[i] = m.__ss.__x[i];
    r.x[29] = m.__ss.__fp;
    r.x[30] = m.__ss.__lr;
    r.pstate = m.__ss.__cpsr;
    r.fault_address = m.__es.__far;
    r.esr = m.__es.__esr;
}

// Whether a SIGSEGV or SIGBUS on macOS is an access the processor faulted on,
// not a signal sent by kill or raise. si_code cannot tell there (wave M0-c,
// measured: raise(SIGSEGV) arrives with si_code 2, a fault's own value, and
// si_addr 0; kill with si_code 0; SI_USER is 0x10001; there is no
// SI_KERNEL). The exception state can: a fault's syndrome is an instruction
// abort (EC 0x20, 0x21), a PC alignment fault (0x22) or a data abort (0x24,
// 0x25), and its fault address register is the address si_addr gives. A sent
// signal carries the state of the thread's last exception, a system call's
// (EC 0x15) for raise, so the class fails; and should a stale abort be
// there, its address is not si_addr's. Both from memory of XNU (sendsig
// copies the exception state; si_addr is the abort's address); the probe
// measures both.
constexpr bool IsAccessFault(std::uint64_t esr, std::uint64_t fault_address, std::uintptr_t signal_address) {
    const unsigned ec = static_cast<unsigned>((esr >> 26) & 0x3F);
    return (ec == 0x20 || ec == 0x21 || ec == 0x22 || ec == 0x24 || ec == 0x25) && fault_address == signal_address;
}

}  // namespace bof3::a64
