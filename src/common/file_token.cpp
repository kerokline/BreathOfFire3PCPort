// file_token.h's table, x86-64 only (the 32-bit build's are inline).
#include "common/file_token.h"

#if UINTPTR_MAX > 0xFFFFFFFFu

#include <atomic>

#include "hook/log.h"

#if defined(BOF3X_BASED)
#include "common/image_base.h"   // Wide: the token is the word's widening
#endif

namespace bof3 {
namespace {

// The game opens at most its 16 File_Slots and one configuration file at a
// time; 64 leaves room for a caller this count missed, and a full table is
// Fatal. Atomic: the music thread reads files beside the game's.
constexpr unsigned kSlots = 64;
std::atomic<std::FILE*> g_streams[kSlots];

#if !defined(BOF3X_BASED)
bool g_said;

bool IsSlot(void* token) {
    const auto p = reinterpret_cast<std::uintptr_t>(token);
    const auto lo = reinterpret_cast<std::uintptr_t>(&g_streams[0]);
    return p >= lo && p < lo + sizeof g_streams;
}
#else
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
#endif

}  // namespace

#if !defined(BOF3X_BASED)

void* FileToken(std::FILE* stream) {
    if (!stream) return nullptr;
    if (reinterpret_cast<std::uintptr_t>(stream) <= 0xFFFFFFFFu) return stream;
    for (auto& slot : g_streams) {
        std::FILE* empty = nullptr;
        if (slot.compare_exchange_strong(empty, stream)) {
            if (!g_said) {
                g_said = true;
                Log("file: the C runtime's FILE %p lies above 4 GB (Wine's ucrtbase); the game's words hold slots of a "
                    "table of ours at %p (known-defects D412)", static_cast<void*>(stream), static_cast<void*>(&g_streams[0]));
            }
            return &slot;
        }
    }
    Fatal("file: %u streams above 4 GB are open at once; file_token.cpp's table is full", kSlots);
}

std::FILE* FileOfToken(void* token) {
    if (!IsSlot(token)) return static_cast<std::FILE*>(token);
    std::FILE* stream = static_cast<std::atomic<std::FILE*>*>(token)->load();
    if (!stream) Fatal("file: the stream token %p names an empty slot (used after its close?)", token);
    return stream;
}

void FileTokenFree(void* token) {
    if (IsSlot(token)) static_cast<std::atomic<std::FILE*>*>(token)->store(nullptr);
}

#else  // BOF3X_BASED: every stream in the table, the word its index + 1

void* FileToken(std::FILE* stream) {
    if (!stream) return nullptr;
    for (unsigned i = 0; i < kSlots; ++i) {
        std::FILE* empty = nullptr;
        if (g_streams[i].compare_exchange_strong(empty, stream)) return Wide(char*, i + 1);
    }
    Fatal("file: %u streams are open at once; file_token.cpp's table is full", kSlots);
}

std::FILE* FileOfToken(void* token) {
    if (!token) return nullptr;   // as the narrow build's: a null token is a null FILE*
    const unsigned slot = SlotOf(token, "a read");
    std::FILE* stream = g_streams[slot].load();
    if (!stream) Fatal("file: the stream token of slot %u names an empty slot (used after its close?)", slot);
    return stream;
}

void FileTokenFree(void* token) {
    if (token) g_streams[SlotOf(token, "the close")].store(nullptr);
}

#endif

}  // namespace bof3

#endif
