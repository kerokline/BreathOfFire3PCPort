// The based image's window: its layout in words, and what the Windows
// start-up reserved (docs/based-image-design.md 2.1 to 2.3; stage B, WB5c).
//
// The layout is the design's table 2.2, one line per range, as words of the
// window (a word w lies at image::g_window + w). It holds no Windows type and
// no based-only name, so the POSIX start-up (exe_host_posix.cpp, WB5a) can
// read the same table: if both systems take it, this header is the one
// definition. The image's ranges are exe_layout.h's VAs at the player's base
// 0x400000; at a developer's BOF3X_IMAGEBASE they move with ImageBase() as
// every Img(va) does, and the rest stays.
//
// Each value is layout, like exe_layout.h's (CLAUDE.md rules 1 and 3): never
// renumber one without the design's table.
#pragma once

#include <cstdint>

#include "hook/exe_layout.h"

namespace bof3::window_layout {

// The window: 4 GB on a 4 GB boundary, reserved with no access; where the
// start-up asks the system for it first (design 2.1: 32 TB, where every
// system measured put it, docs/platform-probes.md 6).
inline constexpr std::uint64_t kWindowBytes = 0x100000000ull;
inline constexpr std::uint64_t kWindowHint = 0x200000000000ull;

struct Range {
    std::uint64_t lo, hi;   // words, [lo, hi)
    const char* what;
    bool opened;            // committed read-write by the start-up (else left with no access)
};

// Design 2.2's rows. "opened" is what the start-up commits before any
// initialiser of ours; the room of ours and the arena are committed as they
// fill (window_room.cpp, crt_rest.cpp), so they are not.
inline constexpr std::uint32_t kNullHi = 0x0005C000;     // null, small integers, the handles of 5.4
inline constexpr std::uint32_t kGuardLo = 0x0005C000;    // the stack's guard: 16 KB, a whole page on 16 KB systems
inline constexpr std::uint32_t kStackLo = 0x00060000;    // the main thread's stack (x64-build-design.md 7.1)
inline constexpr std::uint32_t kStackHi = 0x00160000;
inline constexpr std::uint32_t kHeaderLo = exe_layout::kImageBase;   // the image's header page: no access (2.5)
inline constexpr std::uint32_t kRoomLo = 0x01000000;     // the room of ours (5.1); image_base.h window::kRoomLo
inline constexpr std::uint32_t kRoomHi = 0x02000000;
inline constexpr std::uint32_t kTokenLo = 0x7C400000;    // the code tokens (code-words design 2.1): no memory
inline constexpr std::uint32_t kTokenHi = 0x7C5D0000;
inline constexpr std::uint32_t kArenaLo = 0x80000000;    // the arena (5.3): crt_rest.cpp kArenaBytes from here
inline constexpr std::uint32_t kArenaHi = 0x90000000;
// The image's span in the window: its header page, Capcom's sections and
// .pool, 0x400000..0x987000 at the player's base (the POSIX start-up's kSpan;
// exe_layout.h asserts that the three sections follow one another).
inline constexpr std::uint32_t kImageSpan = 0x1000 + exe_layout::kStubSize + exe_layout::kGameSize + exe_layout::kPoolSize;

inline constexpr Range kRanges[] = {
    {0x00000000, kNullHi, "nothing: null, small integers, the handles", false},
    {kGuardLo, kStackLo, "the stack's guard", false},
    {kStackLo, kStackHi, "the main thread's stack", true},
    {kHeaderLo, exe_layout::kStubVa, "the image's header page", false},
    {exe_layout::kStubVa, exe_layout::kGameVa, ".stub, the trap for an unbound code VA", false},
    {exe_layout::kGameVa, exe_layout::kPoolVa, ".game: .rdata, .data, .bss", true},
    {exe_layout::kPoolVa, exe_layout::kOwnVa, ".pool, the draw items (24-bit links)", true},
    {kRoomLo, kRoomHi, "the room of ours", false},
    {kTokenLo, kTokenHi, "the code tokens", false},
    {kArenaLo, kArenaHi, "the arena", false},
};

// Each range in order, none overlapping the next; none touching the tokens
// but the tokens' own row; the image's last range below 16 MB (the 24-bit
// links) and below the room of ours.
constexpr bool Ordered() {
    for (unsigned i = 1; i < sizeof kRanges / sizeof kRanges[0]; ++i)
        if (kRanges[i - 1].hi > kRanges[i].lo || kRanges[i].lo >= kRanges[i].hi) return false;
    return true;
}
static_assert(Ordered(), "window_layout: the ranges overlap or are out of order (docs/based-image-design.md 2.2)");
static_assert(kStackLo - kGuardLo == 0x4000, "the stack's guard is 16 KB (design 2.2)");
static_assert(exe_layout::kOwnVa <= 0x01000000 && exe_layout::kOwnVa <= kRoomLo, "the image lies below 16 MB, under the room of ours");
static_assert(kArenaLo > kTokenHi, "the arena lies above the code tokens");
static_assert(kArenaHi <= kWindowBytes, "the arena lies inside the window");

}  // namespace bof3::window_layout

namespace bof3::exe_window {

// What the Windows start-up did in bof3x.dll's .CRT$XCB entry
// (exe_window_win32.cpp), before any initialiser of ours, for Engine_Main to
// report: the log is not open that early, and nothing there may Fatal with a
// message the player never sees. An error of 0 is a range made.
struct Reserved {
    bool ran = false;                 // the entry ran
    std::uint64_t window = 0;         // the window's base, 0: none
    const char* method = "";          // os::WindowReserved::method
    unsigned tries = 0;
    std::uint32_t window_error = 0;
    std::uint32_t base = 0;           // the image's word base: 0x400000 or BOF3X_IMAGEBASE
    bool base_asked = false;          // BOF3X_IMAGEBASE set (SetHost checks it against `base`)
    std::uint32_t image_error = ~0u;  // .game and .pool committed, the pool's stamp written
    std::uint32_t stack_error = ~0u;  // the main thread's stack committed whole
};

// The record; constant-initialised, so valid before every dynamic initialiser.
extern Reserved g_reserved;

}  // namespace bof3::exe_window
