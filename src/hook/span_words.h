// The words of the span that name something by where it lies, and the tests
// that find them: shared by the state hash, which hashes such a word by what
// it names (docs/state-hash.md sections 7 and 8), and the quicksave, which
// writes it by what it names at a take and puts it back at a load
// (docs/state-by-name-format.md section 3). One text of each test, so that
// the hash and the quicksave cannot disagree about which words they are.
//
// Moved here from statehash.cpp unchanged (the state-by-name round's group
// A1, 2026-11-25): the fold (Fold, Fold24 and the extent), our module's
// sections a pointer can name (OurImage, statehash.cpp's ReadDllImage and
// Named), and the run-time slots the battle's messages fill. What the hash
// computes did not change: the same functions over the same values.
//
// New here, for the quicksave: Capcom's pointer slots as the image held them
// before the injects (BeforeInjects), the census the quicksave keeps a text
// pointer of ours by.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include "common/image_base.h"
#include "hook/exe_layout.h"
#include "hook/log.h"
#include "os/module.h"

namespace bof3::span_words {

// BOF3.exe's image from its PE header: ImageBase 0x400000, SizeOfImage
// 0x53F000 (VerifyImage has checked the timestamp before any of this runs).
// A word of .data holding a value in it when the loader has mapped the image
// is a pointer slot of Capcom's: a table entry, a record's string pointer.
constexpr std::uint32_t kExeLo = 0x400000;
constexpr std::uint32_t kExeHi = 0x93F000;
// A folded range's extent (statehash.cpp's comment): the image to the end of
// .pool, which bof3x.exe carries after Capcom's range (exe_layout.h: .pool
// begins at kExeHi) and which moves with the image - 0x587000, as host.cpp's
// fence and input_script.cpp's AsVa reckon the image. Recorded in the state
// hash's header (BOF3SH5); tools/statehash.py reads the same constants and
// asserts the value. No static_assert here: tools/reloc_census.py counts each
// comparison of an image address as a site, and the layout is checked where
// it lives.
constexpr std::uint32_t kImageExtent = exe_layout::kPoolVa + exe_layout::kPoolSize - exe_layout::kImageBase;

// .data as the state hash reads it: BOF3.exe's .data section, 0x5DA000 to the
// end of its last page (statehash.cpp kBase, kEnd). The words the tests below
// were measured on (the 227 raw dumps of docs/state-hash.md 8) lie here.
constexpr std::uint32_t kDataLo = 0x5DA000;
constexpr std::uint32_t kDataHi = 0x93E000;

// A value in a folded range, as it would read with the image at 0x400000.
inline bool Fold(const std::uint32_t* folds, unsigned n, std::uint32_t v, std::uint32_t* out) {
    for (unsigned i = 0; i < n; ++i)
        if (v - folds[i] < kImageExtent) {
            *out = kExeLo + (v - folds[i]);
            return true;
        }
    return false;
}

// A word whose low 24 bits lie in a folded range (an ordering-table link into
// the moved image, its length byte on top), as it would read with the image
// at 0x400000: those 24 bits folded, the top byte kept. Tried only when the
// whole word is not folded.
inline bool Fold24(const std::uint32_t* folds, unsigned n, std::uint32_t v, std::uint32_t* out) {
    std::uint32_t c;
    if ((v & 0xFF000000u) == 0 || !Fold(folds, n, v & 0xFFFFFFu, &c) || c > 0xFFFFFFu) return false;
    *out = (v & 0xFF000000u) | c;
    return true;
}

// Words Capcom's code fills at run time with Msg_SystemPtr's result, zero
// when the census runs and so not slots of his: the battle message ring
// 0x93C2C4 (16 entries of 8 bytes, +0 the text pointer; battle_actor_copies.cpp
// queues the item under the cursor's description there) and the battle
// result's current message 0x93B8E4 (battle_result.cpp). Under a language
// overlay the pointer names MsgPool_Relocate's static pool in our DLL
// (DIV-0007), at the same offset in every build and a different address:
// two builds of ours on the combat route differed on those two pages from
// the first battle message on (docs/state-hash.md section 7, measured 3,
// 2026-10-11), so they join the slots. Without an overlay they hold a
// pointer into MessagePools in BOF3.exe, hashed raw as before.
constexpr std::uint32_t kMsgRing = 0x93C2C4;
constexpr std::uint32_t kMsgRingEntries = 16;
constexpr std::uint32_t kMsgRingStride = 8;
constexpr std::uint32_t kMsgCurrent = 0x93B8E4;
constexpr std::uint32_t kRuntimeSlots = kMsgRingEntries + 1;
// The run-time slot i (0 .. kRuntimeSlots - 1) as a VA.
constexpr std::uint32_t RuntimeSlot(std::uint32_t i) { return i < kMsgRingEntries ? kMsgRing + i * kMsgRingStride : kMsgCurrent; }

// The quicksave's text words beyond those (docs/state-by-name-participants.md
// 10, the build differential of 2026-11-25): words that are not Capcom's
// slots and hold a text pointer at run time, which under a language overlay
// names our module - the message box's three (MsgBoxState +0xC, +0x10, +0x14:
// Msgbox_Base, MenuWindows_ListText, Msgbox_Resume; Msg_OpenSystem and
// DIV-0225's town warp aim them, measured on the shop route) and the battle
// block's word 0x93B8FC (the battle result message's block, unnamed in
// symbols.toml; cutsceneAndNue). Quicksave only: the state hash reads them
// raw, as before, so no hash changes; they are its next candidates.
constexpr std::uint32_t kTextWords[] = {0x7DEE4C, 0x7DEE50, 0x7DEE54, 0x93B8FC};
constexpr std::uint32_t kTextWordCount = sizeof kTextWords / sizeof kTextWords[0];
constexpr bool IsTextWord(std::uint32_t va) {
    for (std::uint32_t i = 0; i < kTextWordCount; ++i)
        if (kTextWords[i] == va) return true;
    return false;
}

// The words of .data that hold a code place and are not load-time code words
// (rebase.gen.h's kText runs, which the loader binds): the game stores a
// function there in play. Measured 2026-11-25 on the desktop's 88 takes of
// the state-by-name proof (docs/state-by-name-proof.md 10): of 8,675 to 8,680
// code words a take, all but these are load-time ones - the battle's three
// hooks (BattleHook_End, BattleHook_Exit, BattleHook_Event) and +0xF4 of a
// Battle_Enemies record (records 0 and 1 seen). A code word is named by
// where it is: a load-time word or one of these. A word elsewhere whose value
// is a code place is named by its value under its own kind, which only a
// process with the take's top byte places (snapshot.cpp NameWord).
constexpr std::uint32_t kCodeWords[] = {0x904B64, 0x904B68, 0x904B6C};
constexpr std::uint32_t kEnemyRecords = 0x93B960, kEnemyStride = 0x128, kEnemyCount = 8, kEnemyCode = 0xF4;
constexpr bool IsRuntimeCodeWord(std::uint32_t va) {
    for (const std::uint32_t w : kCodeWords)
        if (w == va) return true;
    const std::uint32_t r = va - kEnemyRecords;
    return r < kEnemyStride * kEnemyCount && r % kEnemyStride == kEnemyCode;
}

// The other place a cursor into text of ours is kept (B1c; the proof's
// finding 2, docs/state-by-name-participants.md 10.7): a kind-0xF effect
// object's +0x50 (the typing cursor) and +0x54 (the scrolling one), into one
// of the thirteen fishing lines of 0x653B98 (effect_kind_0f.cpp; the lines are
// DIV-0064's g_lines under an overlay). Effect_Objects: 20 records of 0x80,
// the kind at +5 (its last owner's, live or not). A word is named by where it
// is: only these two fields of a kind-0xF record are tried, and only against
// those thirteen texts.
constexpr std::uint32_t kEffectObjects = 0x7E11E0;
constexpr std::uint32_t kEffectRecords = 20;
constexpr std::uint32_t kEffectStride = 0x80;
constexpr std::uint32_t kLineEffectKind = 0xF;
constexpr std::uint32_t kLineTexts = 0x653B98;   // thirteen records of 8: the text pointer at +0
constexpr std::uint32_t kLineTextCount = 13;
// The record a cursor field at `va` belongs to, or 0 when `va` is no +0x50 /
// +0x54 of Effect_Objects (the record's kind is the caller's to read).
constexpr std::uint32_t LineCursorRecord(std::uint32_t va) {
    if (va < kEffectObjects || va >= kEffectObjects + kEffectRecords * kEffectStride) return 0;
    const std::uint32_t field = (va - kEffectObjects) % kEffectStride;
    return field == 0x50 || field == 0x54 ? va - field : 0;
}
constexpr bool IsLineText(std::uint32_t slot_va) {
    return slot_va >= kLineTexts && slot_va < kLineTexts + kLineTextCount * 8 && (slot_va - kLineTexts) % 8 == 0;
}

// A section of ours a pointer can name: every one the loader keeps. The
// discardable ones (.reloc and the DWARF sections, 41 of the image's 94 MB in
// the build of 2026-10-10) are mapped but nothing points into them, and a
// language overlay's text written in place over one of Capcom's slots can
// look like an address there (docs/state-hash.md section 7: "Para" at
// 0x65D1D0), so a value inside one is hashed raw.
struct Section {
    std::uint32_t lo, hi;
    bool content;   // readable and not executable: hashed by its bytes
};

// Our module's image as the loader mapped it: its whole extent and the
// sections a pointer can name (statehash.cpp's ReadDllImage and Named until
// 2026-11-25). Read once, by whichever asks first; the state hash and the
// quicksave read the same module, so the second read would read the same.
struct OurImage {
    bool read = false;
    std::uint32_t lo = 0, hi = 0;               // the whole image, for the census
    std::uint32_t named_lo = 0, named_hi = 0;   // the span of sections, a quick reject
    std::vector<Section> sections;

    void Read(void* module) {
        if (read) return;
#if defined(BOF3X_BASED)
        // The based build (docs/based-image-design.md 5.6): our module lies
        // outside the window, where no word of the game can name it, and every
        // object of ours a word names lies in the room of ours
        // (BOF3_IN_WINDOW). So the room is the one section a pointer can name,
        // hashed by its bytes, and the module is not read.
        //
        // The image (lo..hi, the census's test) is the whole room; the section
        // is its committed part alone, kRoomLo up to the 64 KB grain past the
        // last block taken (window::RoomCommitted), since the room commits a
        // block's grains as it is taken and a word past them names an
        // uncommitted page - which Identity, and the quicksave's TextExtent,
        // would read. A block taken later (the moved system pool at an
        // overlay's load, ResumeSkip's scratch) raises it: Named reads the
        // committed part again for a word of the room past it.
        (void)module;
        lo = named_lo = window::kRoomLo;
        hi = window::kRoomHi;
        named_hi = window::kRoomLo + static_cast<std::uint32_t>(window::RoomCommitted());
        sections.push_back({window::kRoomLo, named_hi, true});
        read = true;
#else
        // The loader's image of the module (os/module.h): the PE headers on
        // Windows - every section but the discardable ones - the PT_LOAD
        // segments on POSIX. `module` is the module's handle, its base, on
        // Windows; any address inside it will do.
        os::ModuleImageInfo image;
        if (!os::ModuleImage(module, &image))
            Fatal("statehash: our module at %p has no image headers the loader mapped", module);
        const auto base = Low32(reinterpret_cast<const void*>(image.base));
        lo = base;
        hi = base + static_cast<std::uint32_t>(image.extent);
        named_lo = hi;
        named_hi = lo;
        for (const os::ModulePart& s : image.parts) {
            const bool content = s.readable && !s.executable;
            const std::uint32_t slo = base + static_cast<std::uint32_t>(s.lo - image.base),
                                shi = slo + static_cast<std::uint32_t>(s.hi - s.lo);
            sections.push_back({slo, shi, content});
            if (slo < named_lo) named_lo = slo;
            if (shi > named_hi) named_hi = shi;
        }
        if (sections.empty()) Fatal("statehash: our module at 0x%08lX has no section a pointer can name", (unsigned long)base);
        read = true;
#endif
    }

    bool InImage(std::uint32_t v) const { return v >= lo && v < hi; }

    // The section of ours a value names, or null.
#if defined(BOF3X_BASED)
    // The based build: the room's committed part (Read), raised to the room's
    // committed part now when the value lies in the room past it.
    const Section* Named(std::uint32_t v) {
        if (!read || v < named_lo || v >= hi) return nullptr;
        if (v >= named_hi) named_hi = sections.front().hi = window::kRoomLo + static_cast<std::uint32_t>(window::RoomCommitted());
        return v < named_hi ? &sections.front() : nullptr;
    }
#else
    const Section* Named(std::uint32_t v) const {
        if (v < named_lo || v >= named_hi) return nullptr;
        for (const Section& s : sections)
            if (v >= s.lo && v < s.hi) return &s;
        return nullptr;
    }
#endif
};

inline OurImage g_ours;

// Capcom's pointer slots for the quicksave: the byte offsets from kDataLo of
// the aligned words of .data whose value, before the injects, lay in BOF3.exe's
// image at its place (Img(0x400000) .. Img(0x93F000)), ascending - the state
// hash's census test (statehash.cpp InImage) without its folds of another
// base, which the quicksave does not fold across (docs/state-by-name-format.md
// 3.2). Filled by BeforeInjects; empty before it.
inline std::vector<std::uint32_t> g_slots;
inline bool g_slots_taken = false;

// Called by StateHash_BeforeInjects in every host, after the hash's own
// self-test and before InjectAll, whatever BOF3X_STATEHASH says: our image
// read, and the slots listed while they still hold Capcom's values (a
// language overlay's inject re-aims some at text of ours).
inline void BeforeInjects(void* module) {
#if defined(BOF3X_BASED)
    // The room's blocks, one line each (docs/state-hash.md 9.5): here, the
    // first call of ours in every based host's start-up after the log is open
    // (exe_host.cpp's Engine_Main, after DllMain's LogOpen; exe_host_posix.cpp's
    // main, after its own). A block taken before is in RoomLog's table.
    window::RoomLog();
#endif
    g_ours.Read(module);
    g_slots.clear();
    const std::uint32_t data = Img(kDataLo), lo = Img(kExeLo), size = kExeHi - kExeLo;
    for (std::uint32_t off = 0; off < kDataHi - kDataLo; off += 4) {
        std::uint32_t w;
        std::memcpy(&w, Wide(const void*, data + off), 4);
        if (w - lo < size) g_slots.push_back(off);
    }
    g_slots_taken = true;
    Log("quicksave   %lu aligned words of .data hold a pointer into BOF3.exe's image before the injects: Capcom's "
        "pointer slots, where a text pointer of ours is kept as the process has it (span_words.h)",
        (unsigned long)g_slots.size());
}

// Whether the byte offset `off` from kDataLo is one of g_slots.
inline bool IsSlot(std::uint32_t off) { return std::binary_search(g_slots.begin(), g_slots.end(), off); }

}  // namespace bof3::span_words
