// file_token.h's table, x86-64 only (the 32-bit build's are inline): the
// based build's (docs/based-image-design.md 5.4), the one x86-64 build since
// stage D (docs/wide-image-stage-d.md). The narrow 64-bit build's table, which
// kept a FILE* below 4 GB as its own word and one above it in a slot, is
// retired with that build.
#include "common/file_token.h"

#if UINTPTR_MAX > 0xFFFFFFFFu

#if !defined(BOF3X_BASED)
#error "file_token.cpp: the x86-64 build is the based one since stage D (docs/wide-image-stage-d.md); the narrow 64-bit table is retired"
#endif

#include <atomic>

#include "common/fatal.h"

#include "common/image_base.h"   // Wide: the token is the word's widening

namespace bof3 {
namespace {

// The game opens at most its 16 File_Slots and one configuration file at a
// time; 64 leaves room for a caller this count missed, and a full table is
// Fatal. Atomic: the music thread reads files beside the game's.
constexpr unsigned kSlots = 64;
std::atomic<std::FILE*> g_streams[kSlots];

// The based build (docs/based-image-design.md 5.4): the token is
// Wide(char*, index + 1), so its word is the slot's index + 1 and its
// distance from Wide(char*, 1) the index. A token that names no slot -
// outside the window, or beyond the table - is a Fatal here.
unsigned SlotOf(void* token, const char* what) {
    const auto index = static_cast<char*>(token) - Wide(char*, 1);
    if (index < 0 || index >= static_cast<decltype(index)>(kSlots))
        Fatal("file: %s: a stream token names no slot of file_token.cpp's table (1..%u): it lies outside the "
              "window or beyond the table", what, kSlots);
    return static_cast<unsigned>(index);
}

}  // namespace

// Every stream in the table, the word its index + 1.
void* FileToken(std::FILE* stream) {
    if (!stream) return nullptr;
    for (unsigned i = 0; i < kSlots; ++i) {
        std::FILE* empty = nullptr;
        if (g_streams[i].compare_exchange_strong(empty, stream)) return Wide(char*, i + 1);
    }
    Fatal("file: %u streams are open at once; file_token.cpp's table is full", kSlots);
}

std::FILE* FileOfToken(void* token) {
    if (!token) return nullptr;   // as the 32-bit build's: a null token is a null FILE*
    const unsigned slot = SlotOf(token, "a read");
    std::FILE* stream = g_streams[slot].load();
    if (!stream) Fatal("file: the stream token of slot %u names an empty slot (used after its close?)", slot);
    return stream;
}

void FileTokenFree(void* token) {
    if (token) g_streams[SlotOf(token, "the close")].store(nullptr);
}

}  // namespace bof3

#endif
