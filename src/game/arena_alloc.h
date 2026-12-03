// A standard allocator over the game's heap, Crt_malloc and Crt_free
// (crt_rest.cpp), for a container of ours whose bytes a word of the game
// names: in the based build the arena lies inside the window, where a word
// can name a block (docs/based-image-design.md 5.2, 5.3), while the C
// runtime's heap does not. Used by the based branches alone (the staff roll's
// text, the self-tests' stand-ins); the 32-bit and narrow builds keep their
// std::allocator, so their code does not move.
#pragma once

#include <cstddef>
#include <new>

#include "bof3/symbols.gen.h"
#include "hook/log.h"

namespace bof3 {

template <class T>
struct ArenaAllocator {
    using value_type = T;
    // The arena's blocks are 16-byte aligned (os/heap.h LowArena::kAlign).
    static_assert(alignof(T) <= 16, "ArenaAllocator: the arena's blocks are 16-byte aligned");

    ArenaAllocator() noexcept = default;
    template <class U>
    ArenaAllocator(const ArenaAllocator<U>&) noexcept {}

    T* allocate(std::size_t n) {
        // Crt_malloc takes a 32-bit size (MSVC 6's _HEAP_MAXREQ is below it).
        if (n > 0xFFFFFFE0u / sizeof(T))
            Fatal("ArenaAllocator: %zu elements of %zu bytes is more than the game's heap gives at once", n, sizeof(T));
        void* const p = ::Crt_malloc(static_cast<unsigned>(n * sizeof(T)));
        if (!p) Fatal("ArenaAllocator: the game's heap has no %zu bytes", n * sizeof(T));
        return static_cast<T*>(p);
    }
    void deallocate(T* p, std::size_t) noexcept { ::Crt_free(p); }

    template <class U>
    bool operator==(const ArenaAllocator<U>&) const noexcept {
        return true;
    }
};

}  // namespace bof3
