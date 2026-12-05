// The stream a game word holds: a FILE* on the 32-bit build, and on x86-64 a
// value that fits the word whatever the C runtime's FILE* is.
//
// The game keeps each open stream in a 4-byte word (File_Slots, Cfg_Load's
// local). On the 32-bit build the FILE* itself goes into the word.
//
// The narrow 64-bit image, retired in the wide-image round's stage D
// (docs/wide-image-stage-d.md, WD2-o-w), put a FILE* below 4 GB into the word
// as it was and kept one above 4 GB in a table of ours: Wine's ucrtbase keeps
// its first streams in the DLL's own data, far above 4 GB, and Low32() had
// stopped the game on its first open (known-defects D412). Every 64-bit build
// is the based image now, and every stream there goes into the table, as
// follows.
//
// The based build (docs/based-image-design.md 5.4): the C runtime's FILE never
// lies in the 4 GB window, so every stream goes into the table and the word
// holds the slot's index + 1 - 0 stays "no stream", as File_Open's scan reads
// it. The token is that word's widening, Wide(void*, index + 1), so the
// game's slots (File_Slots, Cfg_Load's local) store and read it through
// Slot32 as they do any word, and a stray dereference of one lands in the
// window's closed first range and faults. The 32-bit build: as above,
// unchanged.
//
// The file layer of crt_rest.cpp is the only user: Crt_fopen makes the token,
// the other Crt_f* functions turn it back, Crt_fclose frees it.
#pragma once

#include <cstdint>
#include <cstdio>

namespace bof3 {

#if UINTPTR_MAX > 0xFFFFFFFFu
void* FileToken(std::FILE* stream);       // null for null; Fatal when the table is full
std::FILE* FileOfToken(void* token);      // null for null; Fatal for an empty slot (based: and for a token that is no slot)
void FileTokenFree(void* token);          // before or after the fclose; a plain FILE* is left alone
#else
inline void* FileToken(std::FILE* stream) { return stream; }
inline std::FILE* FileOfToken(void* token) { return static_cast<std::FILE*>(token); }
inline void FileTokenFree(void*) {}
#endif

}  // namespace bof3
