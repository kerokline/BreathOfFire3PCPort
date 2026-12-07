// The start probe's first constructor (docs/android-round.md 1.3, seam 3;
// unit N1-so). The game's own is src/hook/exe_host_posix.cpp PreInitFirst,
// which maps the window and opens the image in it; that file needs the whole
// game, so the probe has this one in its place: the same name, the same
// priority (hook/android_start.h), and the same first act, the window
// reserved by os::ReserveAddrWindow. This file is the last of the probe's
// sources on purpose (cmake/android_target.cmake): the linker puts a
// constructor with a priority ahead of every plain one whatever the link
// order, and the probe's log and tools/android_init_order.py both show it.
#include <android/log.h>

#include <atomic>
#include <cstdint>

#include "hook/android_start.h"
#include "os/addr_window.h"

namespace start_probe {
extern std::atomic<int> g_order;
extern std::uintptr_t g_window;
extern int g_window_error;
extern int g_window_order;
}  // namespace start_probe

__attribute__((constructor(BOF3X_ANDROID_FIRST_PRIORITY), used)) void PreInitFirst() {
    const bof3::os::AddrWindow w = bof3::os::ReserveAddrWindow();
    start_probe::g_window = w.base;
    start_probe::g_window_error = w.error;
    start_probe::g_window_order = ++start_probe::g_order;
    __android_log_print(ANDROID_LOG_INFO, "bof3x",
                        "probe: initialiser %d: the first constructor (priority %d) reserved the window at 0x%llX "
                        "(hint 0x%llX, errno %d)",
                        start_probe::g_window_order, BOF3X_ANDROID_FIRST_PRIORITY,
                        static_cast<unsigned long long>(w.base), static_cast<unsigned long long>(w.hint), w.error);
}
