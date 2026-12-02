// What the based exe's Windows start-up did before any initialiser of ours
// (docs/based-image-design.md 2.1 to 2.3; stage B, WB5c): bof3x.dll's
// .CRT$XCB entry (exe_window_win32.cpp) fills it, Engine_Main reports it
// (exe_host.cpp). The window's layout is hook/window_layout.h's table, the
// one the POSIX start-up reads.
#pragma once

#include <cstdint>

#include "hook/exe_layout.h"
#include "hook/window_layout.h"
#include "os/addr_window.h"

namespace bof3::window_layout {
// The image's span in the window: the header page, Capcom's sections and
// .pool, 0x400000..0x987000 at the player's base (the POSIX start-up's kSpan;
// exe_layout.h asserts that the three sections follow one another).
inline constexpr std::uint32_t kImageSpan = 0x1000 + exe_layout::kStubSize + exe_layout::kGameSize + exe_layout::kPoolSize;
}  // namespace bof3::window_layout

namespace bof3::exe_window {

// An error of 0 is a range made; ~0u a step not reached. The log is not open
// that early, and nothing there may Fatal with a message the player never sees.
struct Reserved {
    bool ran = false;                 // the entry ran
    os::AddrWindow window;            // os::ReserveAddrWindow's answer
    std::uint32_t base = 0;           // the image's word base: 0x400000 or BOF3X_IMAGEBASE
    bool base_asked = false;          // BOF3X_IMAGEBASE set (SetHost checks it against `base`)
    std::uint32_t image_error = ~0u;  // .game and .pool committed, the pool's stamp written
    std::uint32_t stack_error = ~0u;  // the main thread's stack committed whole (ERROR_ALREADY_EXISTS: a
                                      // moved image's span would cover it)
};

// The record; constant-initialised, so valid before every dynamic initialiser.
extern Reserved g_reserved;

}  // namespace bof3::exe_window
