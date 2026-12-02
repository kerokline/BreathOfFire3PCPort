// The room of ours (docs/based-image-design.md 2.2, 5.1): the window's words
// 0x01000000..0x02000000, where the based build places each static of ours a
// word of the game names (BOF3_IN_WINDOW, common/image_base.h). The based
// build alone compiles this file (cmake/linux_target.cmake, BOF3X_BASED).
//
// A bump allocator: blocks are taken at start-up by the dynamic initialisers
// of the statics, and later by a function-local one (the moved system pool,
// msg_pool.cpp), and never freed. The cursor is a constant-initialised atomic,
// so it is ready before any initialiser runs, in whatever order the objects'
// initialisers run; the window itself is the start-up's, reserved with no
// access before any initialiser (design 2.3 step 1). A block's pages are
// committed when it is taken: committing a page twice is harmless on every
// system (mprotect, MEM_COMMIT), so two takers that share a page need no lock.
#include "common/image_base.h"

#if !defined(BOF3X_BASED)
#error "common/window_room.cpp is the based build's alone (docs/based-image-design.md 5.1)"
#endif

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "hook/log.h"
#include "os/env.h"
#include "os/memory.h"

namespace bof3::window {
namespace {

// The grain a block's pages are committed in: 64 KB, a whole number of pages
// on 4 KB and 16 KB systems alike (design 2.5).
constexpr std::uint32_t kGrain = 0x10000;
constexpr std::uint32_t kRoomBytes = kRoomHi - kRoomLo;
static_assert(kRoomLo % kGrain == 0 && kRoomHi % kGrain == 0, "the room of ours lies on whole grains");

// The bytes taken from kRoomLo. Zero-initialised, so valid before every
// dynamic initialiser.
constinit std::atomic<std::uint32_t> g_used{0};

}  // namespace

void* RoomTake(std::size_t bytes, std::size_t align) {
    if (align == 0 || (align & (align - 1)) != 0 || align > kGrain)
        Fatal("the room of ours: a block of %zu bytes asks an alignment of %zu, not a power of two up to 0x%X "
              "(docs/based-image-design.md 5.1)",
              bytes, align, static_cast<unsigned>(kGrain));
    if (image::g_window == 0)
        Fatal("the room of ours: a block of %zu bytes is taken before the start-up reserved the window "
              "(docs/based-image-design.md 2.3 step 1)",
              bytes);
    std::uint32_t used = g_used.load(std::memory_order_relaxed);
    std::uint32_t start, end;
    do {
        // kRoomLo is grain-aligned, so aligning the offset aligns the word.
        const std::uint64_t at = (static_cast<std::uint64_t>(used) + align - 1) & ~static_cast<std::uint64_t>(align - 1);
        if (bytes > kRoomBytes || at > kRoomBytes - bytes)
            Fatal("the room of ours: no room for a block of %zu bytes at alignment %zu (%u of its %u bytes taken; "
                  "docs/based-image-design.md 2.2)",
                  bytes, align, static_cast<unsigned>(used), static_cast<unsigned>(kRoomBytes));
        start = static_cast<std::uint32_t>(at);
        end = start + static_cast<std::uint32_t>(bytes);
    } while (!g_used.compare_exchange_weak(used, end, std::memory_order_relaxed));

    const std::uint32_t lo = start & ~(kGrain - 1), hi = (end + kGrain - 1) & ~(kGrain - 1);
    if (hi > lo) {
        void* const page = reinterpret_cast<void*>(image::g_window + kRoomLo + lo);
        if (os::MemCommit(page, hi - lo, os::Prot::ReadWrite) != page)
            Fatal("the room of ours: committing words 0x%08X..0x%08X for a block of %zu bytes failed (system error "
                  "%u)",
                  static_cast<unsigned>(kRoomLo + lo), static_cast<unsigned>(kRoomLo + hi), bytes,
                  static_cast<unsigned>(os::LastError()));
    }
    return reinterpret_cast<void*>(image::g_window + kRoomLo + start);
}

std::size_t RoomUsed() { return g_used.load(std::memory_order_relaxed); }

}  // namespace bof3::window
