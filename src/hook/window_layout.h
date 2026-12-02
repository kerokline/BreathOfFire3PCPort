// The based image's window, as words (docs/based-image-design.md 2.2): one
// line per range, in the order of the words, each with what is there and its
// access. The based build reserves 4 GB on a 4 GB boundary, no access, before
// any initialiser (2.1, 2.3 step 1: exe_host_posix.cpp's .preinit_array entry
// on POSIX), and opens inside it only the ranges marked RW below; a word that
// lands anywhere else faults, and the crash reporter names it.
//
// Every value is layout, as exe_layout.h's are: our own placement of the
// image's sections, the stack, the room of ours and the arena, not game data
// (CLAUDE.md rules 1 and 3). The image's three ranges are exe_layout.h's
// (asserted below), at the linked base 0x400000; a developer's moved image
// (BOF3X_IMAGEBASE) keeps today's rule, a 64 KB-aligned base whose span ends
// below 16 MB (exe_host_posix.cpp BaseAsked), so it cannot reach the room of
// ours, and a base whose span would cover the stack is refused (row 3).
//
// Constants only, compiled into every build and read by none but the based
// start-up (exe_host_posix.cpp) and the arena's opening (crt_rest.cpp): the
// 32-bit and narrow builds' code does not move.
#pragma once

#include <cstdint>

#include "hook/exe_layout.h"

namespace bof3::window_layout {

// A range of words [lo, hi): hi may be 4 GB itself, so 64 bits.
struct Range {
    std::uint32_t lo;
    std::uint64_t hi;
};

inline constexpr std::uint64_t kWindowBytes = 0x100000000ull;   // 4 GB, on a 4 GB boundary (2.1)

// Words                                                 what                                  access
inline constexpr Range kNull{0x00000000, 0x0005C000};       // null, small integers, handles (5.4)  none
inline constexpr Range kStackGuard{0x0005C000, 0x00060000}; // the stack's guard, 16 KB (2.5)        none
inline constexpr Range kStack{0x00060000, 0x00160000};      // the main thread's stack, 4 task slices RW
// The image's five, by exe_layout.h's names (0x400000, 0x401000, 0x5C4000,
// 0x93F000, 0x987000): one spelling of each VA.
inline constexpr Range kBelowImage{0x00160000, exe_layout::kImageBase};             // nothing                     none
inline constexpr Range kHeader{exe_layout::kImageBase, exe_layout::kStubVa};        // the header page, closed (2.5) none
inline constexpr Range kStub{exe_layout::kStubVa, exe_layout::kGameVa};             // .stub: the trap             none
inline constexpr Range kGame{exe_layout::kGameVa, exe_layout::kPoolVa};             // .game: .rdata, .data, .bss  RW
inline constexpr Range kPool{exe_layout::kPoolVa, exe_layout::kOwnVa};              // .pool: the draw items       RW
inline constexpr Range kReach{exe_layout::kOwnVa, 0x01000000};                      // the rest of the 24-bit reach none
inline constexpr Range kRoom{0x01000000, 0x02000000};       // the room of ours (5.1)               RW where taken
inline constexpr Range kBelowTokens{0x02000000, 0x7C400000};// nothing                              none
inline constexpr Range kTokens{0x7C400000, 0x7C5D0000};     // the code tokens (code words 2.1)     none
inline constexpr Range kBelowArena{0x7C5D0000, 0x80000000}; // nothing                              none
inline constexpr Range kArena{0x80000000, 0x90000000};      // the arena, 256 MB (5.3)              RW where committed
inline constexpr Range kTop{0x90000000, 0x100000000ull};    // nothing                              none

// The ranges in order: each ends where the next begins, from word 0 to 4 GB,
// so no two overlap and nothing is left unnamed.
inline constexpr Range kRanges[] = {kNull,  kStackGuard,  kStack,  kBelowImage, kHeader,     kStub,  kGame, kPool,
                                    kReach, kRoom,        kBelowTokens, kTokens, kBelowArena, kArena, kTop};

constexpr bool Tiles() {
    std::uint64_t at = 0;
    for (const Range& r : kRanges) {
        if (r.lo != at || r.hi <= r.lo) return false;
        at = r.hi;
    }
    return at == kWindowBytes;
}
static_assert(Tiles(), "the window's ranges tile words 0..4 GB in order, none empty and none overlapping");

constexpr bool Apart(const Range& a, const Range& b) { return a.hi <= b.lo || b.hi <= a.lo; }
static_assert(Apart(kStack, kTokens) && Apart(kGame, kTokens) && Apart(kPool, kTokens) && Apart(kRoom, kTokens) &&
                  Apart(kArena, kTokens),
              "no open range touches the code tokens 0x7C400000..0x7C5D0000 (code words 2.1)");
static_assert(kTokens.lo % 0x10000 == 0 && kTokens.hi % 0x10000 == 0, "the token range is 64 KB-aligned");

// The image's ranges are exe_layout.h's sizes, at the linked base.
static_assert(kHeader.hi - kHeader.lo == 0x1000, "the header page");
static_assert(kStub.hi - kStub.lo == exe_layout::kStubSize, ".stub");
static_assert(kGame.hi - kGame.lo == exe_layout::kGameSize, ".game");
static_assert(kPool.hi - kPool.lo == exe_layout::kPoolSize, ".pool");
static_assert(kPool.hi <= 0x1000000, ".pool lies below word 16 MB, for the packets' 24-bit links");
static_assert(kRoom.lo >= 0x1000000, "the room of ours lies above the 24-bit reach a moved image may take");

// The stack and its guard on 16 KB pages: whole pages, so the guard faults on
// every page size the window is reserved at (2.5).
static_assert(kStackGuard.lo % 0x4000 == 0 && kStackGuard.hi - kStackGuard.lo == 0x4000, "a 16 KB guard");
static_assert(kStack.lo % 0x4000 == 0 && kStack.hi % 0x4000 == 0, "the stack on whole 16 KB pages");
// The header page closed with .stub's first 0x3000 bytes: on 16 KB pages they
// share one page, and both are closed, so the trap is whole there too.
static_assert(kHeader.hi == kStub.lo, "the header page and .stub are adjacent, both closed");
// The arena: 64 KB-aligned (os/heap.h LowArena's grain).
static_assert(kArena.lo % 0x10000 == 0 && kArena.hi % 0x10000 == 0, "the arena on 64 KB grains");

// The low fence on Linux (2.4): the native range [kFenceLo, 4 GB), outside the
// window, reserved with no access so that a widening the rewrite missed - a
// bare word read as an address - faults instead of reading what lies there.
// kFenceLo is the kernel's usual mmap_min_addr (65536).
inline constexpr std::uint64_t kFenceLo = 0x10000;
inline constexpr std::uint64_t kFenceHi = 0x100000000ull;

}  // namespace bof3::window_layout
