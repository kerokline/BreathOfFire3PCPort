// The stack watch on Linux (docs/linux-round.md LB7): the start-up
// floating-point words, as stackwatch_win32.cpp logs them - on ARM64 FPCR,
// checked against its default (RequireDefaultFpcr, the owner's call 5 of
// docs/x87-control-word.md section 7, 2026-12-06); the stack measurement
// itself is Windows' and refuses here.
//
// What the Windows file measures has no Linux counterpart without a new
// design: the main thread's TEB words (StackBase, StackLimit,
// DeallocationStack), the image header's SizeOfStackReserve and
// SizeOfStackCommit, the guard page that moves down as the stack grows and
// VirtualQuery's committed run below it, and - hosted - the game's main
// thread found suspended among the process's threads. On Linux the exe host
// runs the main thread on a stack it maps whole at the Windows place, with a
// fixed guard page under it (exe_host_posix.cpp row 3; os/placed.h): there is
// no growth to follow, and an overflow is crash_posix.cpp's to report. The
// owner's call 2 of wave B (2026-11-20, docs/linux-round.md "Wave B, staged"):
// a developer's switch, kept a refusal here and said so in the switch's
// ledger line. So BOF3X_STACKWATCH=1 is a Fatal here, said once at
// start-up, never a run that silently measures nothing; StackWatch_Armed
// stays 0, so Task_SetStackBase's asm never calls StackWatch_AtSetStackBase,
// and a call that came all the same is a Fatal too.
#include "hook/stackwatch.h"

#include <cinttypes>

#include "hook/log.h"
#include "os/fp_control.h"
#include "os/env.h"

extern "C" volatile unsigned char StackWatch_Armed = 0;

namespace bof3 {

#if defined(__aarch64__)
void RequireDefaultFpcr(const char* who) {
    const std::uint64_t fpcr = os::fp::Fpcr();
    Log("fpu: %s, thread %lu: FPCR 0x%" PRIX64, who, (unsigned long)os::ThreadId(), fpcr);
    if ((fpcr & os::fp::kFpcrControl) != os::fp::kFpcrDefault)
        Fatal("fpu: FPCR is 0x%" PRIX64 " at %s: its control bits (FIZ, AH, NEP, the trap enables, FZ16, RMode, FZ, DN: mask "
              "0x%" PRIX64 ") are 0x%" PRIX64 ", not the default 0 (round to nearest, no flush, NaNs propagated, no trap). The game's "
              "arithmetic gives other results under another FPCR, and nothing of ours sets it (docs/x87-control-word.md "
              "4.1, call 5)",
              fpcr, who, os::fp::kFpcrControl, fpcr & os::fp::kFpcrControl);
}
#endif

void StackWatch_Start() {
#if defined(__i386__) || defined(__x86_64__)
    std::uint16_t cw;
    std::uint32_t mxcsr;
    os::fp::StoreX87(&cw);
    os::fp::StoreMxcsr(&mxcsr);
    Log("fpu: thread %lu at start-up: x87 control word 0x%04X, MXCSR 0x%08X", (unsigned long)os::ThreadId(), cw, mxcsr);
#elif defined(__aarch64__)
    RequireDefaultFpcr("the stack watch at start-up");
#else
#error "stackwatch_posix.cpp: the fpu: line is written for x86 and ARM64"
#endif
    if (os::GetEnv("BOF3X_STACKWATCH", nullptr, 0) > 0)
        Fatal("BOF3X_STACKWATCH=1 is refused on Linux (the owner's call 2 of wave B, 2026-11-20): it is a developer's "
              "switch that measures how far Windows grows the main thread's stack - the TEB's words, the guard page "
              "Windows moves down, VirtualQuery's committed run. Here the start-up maps that stack whole at "
              "0x60000..0x160000 with a fixed guard page under it, so nothing grows to watch, and an overflow is a fault "
              "on the guard page that the crash report names. Unset BOF3X_STACKWATCH, or measure on Windows "
              "(docs/linux-round.md, B2b as run)");
    Log("stack: not measured on this system (the stack watch is Windows'; BOF3X_STACKWATCH refuses here)");
}

void StackWatch_Exit() {
    if (!StackWatch_Armed) return;   // never armed on this system (StackWatch_Start)
    Fatal("stackwatch: armed on Linux, where StackWatch_Start never arms it");
}

}  // namespace bof3

extern "C" void __cdecl StackWatch_AtSetStackBase(unsigned long) {
    bof3::Fatal("stackwatch: Task_SetStackBase called the stack watch on Linux, where it is never armed");
}
