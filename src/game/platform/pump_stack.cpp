// The loop's deep platform calls on a stack of their own (pump_stack.h).
#include "game/platform/pump_stack.h"

// Windows, macOS and Linux (D444; on macOS docs/macos-round.md "Wave M2 as
// run"; on Linux D444's amendment of 2026-12-17, F8 under Wayland): the
// switch. Android calls where it stands (pump_stack.h).
#if defined(_WIN32) || defined(__APPLE__) || (defined(__linux__) && !defined(__ANDROID__))

#include <cstdint>

#include "bof3/symbols.gen.h"
#include "game/task_sched_callees.h"   // game/task_switch.h's slice
#include "hook/log.h"
#include "os/env.h"
#include "os/own_stack.h"

namespace pump_stack {

namespace {

// 64 KB committed of 1 MB (Windows' commit; POSIX maps the 1 MB and a guard
// page); the caller's floating-point mode at every run (the x87 control word,
// on ARM64 the rounding mode); on Windows the thread stays a fiber (the
// renderer's choice: the game thread is made one at its first present anyway).
bof3::os::OwnStack g_stack{{64 * 1024, 1024 * 1024, true, false}};

// Whether this call stands on the main thread's stack near the arena: the
// only place the switch is for, and the only thread that then runs it (the
// stack is one thread's at a time).
bool NearArena() {
    const std::uint32_t top = static_cast<std::uint32_t>(Task_StackTop);
    if (!top) return false;   // before Task_SetStackBase: start-up, on the whole thread stack
    const auto here = reinterpret_cast<std::uintptr_t>(__builtin_frame_address(0));
    const auto arena_top = reinterpret_cast<std::uintptr_t>(Wide(unsigned char*, top));
    const std::uintptr_t slice = task_sched::kStackSize;
    return here < arena_top + 2 * slice && here + task_sched::kTasks * slice >= arena_top;
}

}  // namespace

void Run(void (*fn)(void*), void* arg) {
    if (!NearArena()) {
        fn(arg);
        return;
    }
    const bof3::os::OwnStackResult r = g_stack.Run(fn, arg);
    if (r != bof3::os::OwnStackResult::Done)
        bof3::Fatal("pump_stack: the pump's stack: %s (error %u)", bof3::os::OwnStackFailure(r), bof3::os::LastError());
}

}  // namespace pump_stack

#else

namespace pump_stack {

void Run(void (*fn)(void*), void* arg) { fn(arg); }

}  // namespace pump_stack

#endif
