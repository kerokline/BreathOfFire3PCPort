// The room of ours (docs/based-image-design.md 2.2, 5.1): the window's words
// 0x01000000..0x02000000, where the based build places each static of ours a
// word of the game names (BOF3_IN_WINDOW, common/image_base.h). The based
// build alone compiles this file (cmake/linux_target.cmake, BOF3X_BASED).
//
// A bump allocator: blocks are taken at start-up by the dynamic initialisers
// of the statics, and later by a function-local one (the moved system pool,
// msg_pool.cpp; ResumeSkip's scratch, sound_ours.cpp; the self-tests'), and
// never freed. Each block is logged (RoomLog), and the committed part is kept
// for the readers that must not touch a page past it (RoomCommitted). The cursor is a constant-initialised atomic,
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
// The bytes committed from kRoomLo, raised after each commit (never past a
// grain the system committed): what a reader of the room may touch.
constinit std::atomic<std::uint32_t> g_committed{0};

// The blocks taken, for RoomLog: most are taken by the statics' dynamic
// initialisers, before the log is open, so each is kept here and logged when
// the start-up asks. Fixed and constant-initialised, as the cursor: no heap
// before the C runtime's own initialisers. 46 BOF3_IN_WINDOW declarations
// today (grep, 2026-12-03), each a block at most once; a room with more than
// the table holds is a Fatal naming the table, never a block left out of the
// log. The takers and RoomLog run on the start-up's thread (the initialisers,
// then the game's frame on the same thread), so an entry is written before
// RoomLog reads it; a take on a second thread would still get its own block
// and its own entry (the atomics), though its line could race RoomLog's.
struct Block {
    const char* name;
    const char* file;
    unsigned line;
    std::uint32_t word;
    std::uint32_t bytes;
};
constexpr unsigned kBlocks = 256;
constinit Block g_blocks[kBlocks] = {};
constinit std::atomic<unsigned> g_block_count{0};
constinit std::atomic<bool> g_logging{false};   // RoomLog has run: a block is logged as it is taken

const char* BaseName(const char* path) {
    const char* base = path;
    for (const char* p = path; *p; ++p)
        if (*p == '/' || *p == '\\') base = p + 1;
    return base;
}

void LogBlock(const Block& b) {
    Log("room        %s 0x%08X %u (%s:%u)", b.name, static_cast<unsigned>(b.word), static_cast<unsigned>(b.bytes),
        BaseName(b.file), b.line);
}

}  // namespace

void* RoomTake(std::size_t bytes, std::size_t align, const char* name, const char* file, unsigned line) {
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

    const std::uint32_t hi = (end + kGrain - 1) & ~(kGrain - 1);
    const std::uint32_t committed_now = g_committed.load(std::memory_order_acquire);
    if (hi > committed_now) {
        void* const page = reinterpret_cast<void*>(image::g_window + kRoomLo + committed_now);
        if (os::MemCommit(page, hi - committed_now, os::Prot::ReadWrite) != page)
            Fatal("the room of ours: committing words 0x%08X..0x%08X for a block of %zu bytes failed (system error "
                  "%u)",
                  static_cast<unsigned>(kRoomLo + committed_now), static_cast<unsigned>(kRoomLo + hi), bytes,
                  static_cast<unsigned>(os::LastError()));
        std::uint32_t committed = committed_now;
        while (committed < hi && !g_committed.compare_exchange_weak(committed, hi, std::memory_order_release,
                                                                    std::memory_order_relaxed)) {
        }
    }
    const unsigned slot = g_block_count.fetch_add(1, std::memory_order_relaxed);
    if (slot >= kBlocks)
        Fatal("the room of ours: %s (%s:%u) is block %u, past the log's table of %u "
              "(common/window_room.cpp kBlocks)",
              name, BaseName(file), line, slot + 1, kBlocks);
    g_blocks[slot] = {name, file, line, kRoomLo + start, static_cast<std::uint32_t>(bytes)};
    if (g_logging.load(std::memory_order_acquire)) LogBlock(g_blocks[slot]);
    return reinterpret_cast<void*>(image::g_window + kRoomLo + start);
}

std::size_t RoomUsed() { return g_used.load(std::memory_order_relaxed); }

std::size_t RoomCommitted() { return g_committed.load(std::memory_order_acquire); }

void RoomLog() {
    if (g_logging.exchange(true, std::memory_order_acq_rel)) return;
    const unsigned n = g_block_count.load(std::memory_order_relaxed);
    for (unsigned i = 0; i < n && i < kBlocks; ++i) LogBlock(g_blocks[i]);
    Log("room        %u blocks of the room of ours taken at start-up, %u bytes, committed to 0x%08X; a block taken "
        "later is logged as it is taken (docs/state-hash.md 9.5)",
        n, static_cast<unsigned>(RoomUsed()), static_cast<unsigned>(kRoomLo + RoomCommitted()));
}

}  // namespace bof3::window
