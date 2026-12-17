// bof3::os, memory at a place the original fixes: the calling thread moved
// onto a stack the caller has mapped at a fixed address, and what holds a
// range of the address space when a reservation there is refused. For the
// Linux start-up (hook/exe_host_posix.cpp; docs/linux-round.md, "B1 as
// run"): on Windows the main thread's stack lies at 0x60000..0x160000 by the
// executable's header (hook/exe_layout.h kStackReserve; x64-build-design.md
// 7.1), where the task slices' 32-bit stack words can hold it; a Linux
// process's main stack lies near the top of the address space, so the
// start-up maps the same range and runs the engine on it.
//
// RunOnPlacedStack: `fn(arg)` on [limit, base), memory already mapped
// read-write by the caller, on the calling thread (Android: on a thread of its own whose stack the range is, which the caller waits for; posix/placed.cpp says why); it returns when `fn`
// returns. While `fn` runs, os::CurrentStack() on this thread answers
// [limit, base), as it does for an os::OwnStack (stack.h): the harnesses'
// guarded reads and the stall watch then see the stack the code runs on.
// POSIX: getcontext, makecontext over the range, swapcontext there and back
// (each side's x87 and SSE control state kept, as own_stack.h says); macOS:
// our own switch over the range, the same state kept (os/posix/placed.cpp),
// and a `base` not 16-byte aligned or a range under 256 bytes refused
// (EINVAL). False
// with nothing run when the switch fails (LastError). Windows x86-64 (the
// based exe's start-up, docs/based-image-design.md 2.3; stage B, WB5c): the
// thread block's StackBase, StackLimit and DeallocationStack set to `base`,
// `limit`, `limit` for the run, as a fiber switch sets them, and put back
// after - without them the system's exception dispatcher and the C++
// unwinder refuse every frame on the range (docs/platform-probes.md 6.1);
// rsp moved to `base` by a routine with unwind data; and the first frame on
// the range carries a frame-based handler that does what the thread's own
// first frame does for an exception nobody handled: UnhandledExceptionFilter
// (the filter SetUnhandledExceptionFilter set), then the process ended with
// the exception's code - the dispatcher cannot walk from the range to the
// caller's frames, which lie outside the limits it is given. On the range,
// before `fn`, SetThreadStackGuarantee(64 KB) (stage C, R6): an overflow of the
// range then raises STATUS_STACK_OVERFLOW with 64 KB left for the handlers,
// where without it the process ended unreported. On Windows, on a range
// committed whole, the system makes the lowest 72 KB the guarantee's guard
// pages and raises StackLimit over them, so while `fn` runs os::CurrentStack()
// answers [limit + 72 KB, base). Wine 10 (Proton 10.0-4) returns success and
// records the guarantee in the thread block (GuaranteedStackBytes) but raises
// nothing and makes no guard pages: StackLimit stays `limit`, and an overflow
// of the range still ends the process unreported (docs/wide-image-stage-d.md
// 3b, WD0-p). hook/exe_host.cpp's CheckLayout accepts either shape and says
// which. The guarantee stays the thread's after the run.
// False with ERROR_INVALID_PARAMETER and nothing run for a range that is empty
// or not 16-byte aligned at `base`, and for a second run from inside one
// (POSIX refuses that too: EINVAL); false with SetThreadStackGuarantee's error
// and `fn` not run when the guarantee is refused. A fiber made while `fn` runs
// (an OwnStack) takes the placed limits as its thread's, and gives them back
// on its return.
// Windows i686: refused, false with ERROR_NOT_SUPPORTED and nothing run - the
// 32-bit build's words are its addresses, and its loader places the main
// thread's stack from the executable's header.
//
// MemHolders: the mappings that overlap [lo, hi), one per line ("lo-hi
// protection name"), for a refusal's message. POSIX: /proc/self/maps.
// Windows: VirtualQuery's regions, a module's file name for an image.
// Empty when nothing holds any of it.
//
// Part of the operating-system seam (docs/linux-round.md, LB1): what the C++20
// standard library cannot do, behind one header per service, with a backend per
// system in win32/ and posix/. No Windows or POSIX type appears in a header, and
// nothing here logs or stops: the caller owns the message (bof3::Fatal).
#pragma once

#include <cstdint>
#include <string>

namespace bof3::os {

bool RunOnPlacedStack(void* limit, void* base, void (*fn)(void*), void* arg) noexcept;

// The stack guarantee RunOnPlacedStack asks for on Windows x86-64, in bytes.
inline constexpr std::uint32_t kPlacedStackGuarantee = 0x10000;

std::string MemHolders(std::uintptr_t lo, std::uintptr_t hi);

}  // namespace bof3::os
