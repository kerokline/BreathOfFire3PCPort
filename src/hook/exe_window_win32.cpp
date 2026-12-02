// The based exe's start-up on Windows, its first part: the window and what
// lies in it, before any initialiser of ours (docs/based-image-design.md 2.1,
// 2.3; stage B, WB5c). The based build alone compiles this file
// (CMakeLists.txt, BOF3X_BASED on Windows).
//
// Where: bof3x.dll's C runtime start-up runs the .CRT$XC* table (_initterm
// over __xc_a..__xc_z) before the namespace-scope constructors (.ctors, run
// by __main) and before DllMain - measured in a DLL by
// tools/platform_probe/based_start_win.cpp. So an entry in .CRT$XCB, the
// first after the runtime's own .CRT$XCA marker, runs before every table that
// places an address (ImageBase()) and every BOF3_IN_WINDOW object (the room
// of ours, window_room.cpp, which Fatals on a window of 0).
//
// The order (design 2.3): 1 the window; 2 SetImageBase with the image's word
// base, image::g_window, image::g_ownBase; 3 the image - .game and .pool
// committed read-write, the pool's stamp written; .stub and the header page
// left as they were born, with no access, and at a moved base nothing to
// fence (the linked span is closed already); 4 the stack committed whole, its
// guard left closed; 5 the room of ours, 6 the code tokens and 7 the arena
// have nothing to do here (taken as they fill: window_room.cpp, the bind's own
// table, crt_rest.cpp). Engine_Main reads the record (exe_window.h) and says
// what failed (exe_host.cpp).
//
// Only system calls and stores here: no allocation, no C++ library object,
// no log (it is not open), no Fatal (no one would read it) - SetImageBase
// alone may Fatal, and only for a base of 0, which BaseAsked never gives.
#include "hook/exe_window.h"

#if !defined(BOF3X_BASED) || !defined(_WIN32) || !defined(__x86_64__)
#error "hook/exe_window_win32.cpp is the based Windows build's alone (docs/based-image-design.md 2.3)"
#endif

#include <windows.h>

#include <cstdlib>
#include <cstring>

#include "common/image_base.h"
#include "game/draw_pool_room.h"
#include "os/memory.h"
#include "os/placed.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;   // this DLL's own base (the PE linker's)

namespace bof3 {

namespace image {
// image_base.h: the window's native base, set once below; and this DLL's own
// base, for a message that names an address of ours as module + offset
// (code_word.h CallerTag; crt_rest.cpp). On POSIX both are the POSIX
// start-up's (exe_host_posix.cpp, WB5a); if one file comes to define them for
// both systems, these two lines go there.
std::uintptr_t g_window = 0;
std::uintptr_t g_ownBase = 0;
}  // namespace image

namespace exe_window {
Reserved g_reserved;
}  // namespace exe_window

namespace {

using namespace exe_layout;
using namespace window_layout;

static_assert(window_layout::kRoomLo == window::kRoomLo && window_layout::kRoomHi == window::kRoomHi,
              "the room of ours: exe_window.h and image_base.h agree");

constexpr std::uint32_t kSpan = kImageSpan;   // the image's span here: Capcom's sections and .pool

void* WordAt(std::uint64_t window, std::uint32_t word) { return reinterpret_cast<void*>(window + word); }

// The image's word base: BOF3X_IMAGEBASE when it names a base the 16 MB reach
// (below the room of ours, kRoomLo) holds at a 64 KB boundary, else 0x400000 - a value that is not such a base
// is SetHost's to refuse with its own sentence (as exe_host_posix.cpp
// BaseAsked). GetEnvironmentVariableA: kernel32, ready before any initialiser.
std::uint32_t BaseAsked(bool* asked) {
    char text[32];
    const DWORD n = GetEnvironmentVariableA("BOF3X_IMAGEBASE", text, sizeof text);
    *asked = n > 0;
    if (n == 0 || n >= sizeof text) return kImageBase;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(text, &end, 0);
    if (!end || *end || v < 0x10000 || v % 0x10000 || v + kSpan > kRoomLo) return kImageBase;
    return static_cast<std::uint32_t>(v);
}

void Reserve() {
    exe_window::Reserved& r = exe_window::g_reserved;
    r.ran = true;
    // 1. The window.
    const os::WindowReserved w = os::ReserveWindow4G(kWindowHint);
    r.window = w.base;
    r.method = w.method;
    r.tries = w.tries;
    r.window_error = w.error;
    // 2. The bases. ImageBase() is set even without a window, so the tables
    // built from places still build; Engine_Main refuses the start then.
    r.base = BaseAsked(&r.base_asked);
    SetImageBase(r.base);
    image::g_ownBase = reinterpret_cast<std::uintptr_t>(&__ImageBase);
    if (!w.base) return;
    image::g_window = w.base;
    // 3. The image: .game and .pool, and the stamp DrawPool_Reserve looks
    // for, as make_exe.py writes it into the narrow file's .pool.
    void* const game = WordAt(w.base, Img(kGameVa));
    if (os::MemCommit(game, kGameSize + kPoolSize, os::Prot::ReadWrite) == game) {
        std::memcpy(WordAt(w.base, Img(kPoolVa)), draw_pool_room::kStamp, sizeof draw_pool_room::kStamp);
        r.image_error = 0;
    } else {
        r.image_error = GetLastError();
    }
    // 4. The stack, committed whole (design 2.3: 1 MB of commit charge, and
    // nothing depends on the system's stack growth); the guard under it is
    // the window's own no access.
    void* const stack = WordAt(w.base, kStackLo);
    r.stack_error = os::MemCommit(stack, kStackHi - kStackLo, os::Prot::ReadWrite) == stack ? 0 : GetLastError();
}

// The C runtime's initialiser table (_initterm, __xc_a..__xc_z): .CRT$XCB sorts
// after the runtime's .CRT$XCA marker and before every .CRT$XCU entry; the
// .ctors constructors run after the table (measured: based_start_win.cpp).
using Initialiser = void (*)();
__attribute__((section(".CRT$XCB"), used)) const Initialiser g_reserve_first = &Reserve;

}  // namespace
}  // namespace bof3
