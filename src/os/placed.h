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
// read-write by the caller, on the calling thread; it returns when `fn`
// returns. While `fn` runs, os::CurrentStack() on this thread answers
// [limit, base), as it does for an os::OwnStack (stack.h): the harnesses'
// guarded reads and the stall watch then see the stack the code runs on.
// POSIX: getcontext, makecontext over the range, swapcontext there and back
// (each side's x87 and SSE control state kept, as own_stack.h says). False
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
// caller's frames, which lie outside the limits it is given. False with
// ERROR_INVALID_PARAMETER and nothing run for a range that is empty or not
// 16-byte aligned at `base`. A fiber made while `fn` runs (an OwnStack) takes
// the placed limits as its thread's, and gives them back on its return.
// Windows i686: refused, false with ERROR_NOT_SUPPORTED and nothing run - the
// 32-bit build's words are its addresses, and its loader places the main
// thread's stack from the executable's header.
//
// ReserveWindow4G: the based image's window (docs/based-image-design.md 2.1):
// 4 GB of address space reserved with no access, on a 4 GB boundary, at or
// above `lowest` where the system can say so. Windows x86-64: VirtualAlloc2
// with MEM_ADDRESS_REQUIREMENTS (alignment 4 GB) at `lowest`, then anywhere;
// where VirtualAlloc2 is missing or refuses, 8 GB reserved anywhere, released,
// and the aligned 4 GB inside it reserved at its address - twice, since
// another thread may take the room between. Only system calls: it runs
// before any initialiser of ours (a .CRT$XCB entry), with nothing allocated.
// `base` 0 when no method gave a window; `error` the last system error.
// Windows i686: not defined (no caller: the based build is 64-bit, and the
// 32-bit objects stay as they were, tools/codegen_same.py). POSIX: not defined here
// (the POSIX start-up, WB5a, maps its window in the .preinit_array entry; a
// posix/placed.cpp body of this declaration may join the two).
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

struct WindowReserved {
    std::uintptr_t base;   // the window's first byte, on a 4 GB boundary; 0: none
    const char* method;    // static text: how it was taken, or what failed last
    unsigned tries;        // reservations asked of the system
    std::uint32_t error;   // the last system error (0 when base is not 0)
};
WindowReserved ReserveWindow4G(std::uintptr_t lowest) noexcept;

std::string MemHolders(std::uintptr_t lo, std::uintptr_t hi);

}  // namespace bof3::os
