// The crash report's portable half (crash.cpp) and what each system's catcher
// gives it (crash_win32.cpp, crash_posix.cpp): docs/linux-round.md unit LB7.
//
// A catcher copies the facts of a fault into a Fault, on the faulting thread,
// and hands it to a reporter thread of its own; the reporter calls
// WriteReport, adds what only its system has (Windows: the minidump), then
// EndReport. The `CRASH n:` lines WriteReport writes are one format on both
// systems but for the first line, which names a Windows exception code or a
// POSIX signal; tools/crash_report.py --log reads them.
#pragma once

#include <cstddef>
#include <cstdint>

namespace bof3::crash {

enum class Access : std::uint8_t { None, Read, Write, Execute, Other };

// An aarch64 fault's registers (hook/crash_aarch64.h fills them from Linux's
// mcontext_t): x0..x30 (x29 the frame pointer, x30 the link register), and
// beside sp and pc in Fault: pstate, the fault address register the kernel
// gave, and the exception syndrome of its esr record (0: the kernel gave
// none). A plain struct on every processor, so that the probe that checks
// the filling runs on x86-64 too (tools/probes/crash_context_probe.cpp).
struct A64Regs {
    std::uint64_t x[31] = {};
    std::uint64_t pstate = 0, fault_address = 0, esr = 0;   // not `far`: a macro of <windows.h>
};

struct Fault {
    long number = 0;             // the report's n: 0 for the first
    bool is_signal = false;      // POSIX: `code` is a signal number; Windows: an exception code
    std::uint32_t code = 0;
    int sub_code = 0;            // POSIX si_code
    std::uintptr_t addr = 0;     // the instruction that faulted
    std::uint32_t thread = 0;
    Access access = Access::None;
    std::uintptr_t access_raw = 0;   // Access::Other: Windows' ExceptionInformation[0]; POSIX: the CPU's trap number
    std::uintptr_t access_at = 0;    // the address the access was to
    // The integer registers, as wide as the build's.
    std::uintptr_t ax = 0, bx = 0, cx = 0, dx = 0, si = 0, di = 0, bp = 0, sp = 0, ip = 0;
    std::uintptr_t r8 = 0, r9 = 0, r10 = 0, r11 = 0, r12 = 0, r13 = 0, r14 = 0, r15 = 0;   // x86-64 only
    std::uint32_t flags = 0;
#if defined(__aarch64__)
    A64Regs a64;   // ip and sp above are pc and sp; ax..r15 and bp stay 0
#endif
};

// At start-up, before a fault can be reported: the engine module's extent
// (the DLL's, or the program's on POSIX) and the game image's. Capcom's code
// range is the report's own (host.h CodeLo / CodeHi).
void SetRanges(std::uintptr_t engine_lo, std::uintptr_t engine_hi, std::uintptr_t image_lo, std::uintptr_t image_hi);

// The lines from the first to the stack scan, through Log.
void WriteReport(const Fault& f);
// A C++ error thrown (known-defects D451), on Windows x86-64, where the
// catcher sees the throw: `THROW n:` lines, one that says what it is and the
// stack's return addresses. A throw is not a crash - most are caught - but one
// that leaves a game task ends the process with no handler of ours run
// (game/task_switch.h: a slice has no frame above the task's), so the throw is
// the one moment to say where.
void WriteThrow(const Fault& f);
// An address in the engine's own module (SetRanges).
bool InEngine(std::uintptr_t v);
// Both catchers, at start-up: std::terminate's handler, which logs the type
// and text of a C++ error nobody caught and then faults on purpose so that the
// catcher reports it; and operator new's, which logs a refusal of memory, with
// MemoryText, before the std::bad_alloc.
void WatchCppErrors();
// Each catcher's own: how much memory the system has left, for that line.
void MemoryText(char* out, std::size_t cap);
// The state hash's buffered frames and the log, flushed: the report's last step.
void EndReport();

// Each catcher's own, for the report's use.
//   Peek: memory that may not be there, read without faulting.
//   Where: "module+0xOFFSET" for an address, or "no module".
//   EngineTag: the engine module's name, as a stack line tags its addresses.
bool Peek(std::uintptr_t addr, void* out, std::size_t n);
void Where(std::uintptr_t addr, char* out, std::size_t cap);
const char* EngineTag();

// The portable half's, for each catcher's use.
//   OwnPageWord: the based build's own page (docs/based-image-code-words.md
//     10.6): for a word of the window on it, "the own page's word 0x...,
//     entry N, " and what the entry holds - an import slot's or a function of
//     ours, named by Where ("bof3x+0x...", which tools/crash_report.py names),
//     or an empty entry - and true; false for any other word, out untouched.
//     Every build declares it; it is false on all but the based one. One
//     atomic load per entry, so safe in the reporter's thread and handler.
//   ForcedFault: BOF3X_CRASH_TEST's fault, on the test's thread. `own` (the
//     value's ":own"): on the based build, a call of the first function of
//     ours that has an own-page word, made through the window word itself
//     rather than CodeFn, so the reporter must name the function from the
//     entry (WC2-r); on any other build a line saying so, then the plain
//     fault. Otherwise the plain fault: a read of address 0x10, never mapped.
bool OwnPageWord(std::uint32_t word, char* out, std::size_t cap);
void ForcedFault(bool own);

}  // namespace bof3::crash
