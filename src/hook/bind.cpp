#include "hook/bind.h"


#include <algorithm>
#include <iterator>
#include <cstring>
#if defined(BOF3X_BASED)
#include <atomic>
#endif

#include "bof3/bind.gen.h"
#include "common/code_word.h"
#include "common/image_base.h"
#include "hook/exe_layout.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/os.h"

namespace bof3 {
namespace {

using bind_gen::kBind;
using bind_gen::kFunc;
using bind_gen::kFuncs;
using bind_gen::kRows;

// Our function's address as the 32-bit word a code place names: every
// function of ours lies in bof3x.dll at 0x10000000 (CMakeLists.txt's
// --image-base, --disable-dynamicbase; the 64-bit loader honours it too,
// docs/x64-build-design.md 3), and Low32 is the Fatal if the DLL was ever
// relocated above 4 GB. Not in the based build: our code lies outside the
// window there, so no word holds our function's own address, and a function
// of ours becomes a word only as its own-page token (OwnToken, below;
// docs/based-image-code-words.md 10.7, 10.8).
#if !defined(BOF3X_BASED)
std::uint32_t Key(const void* p) { return Low32(p); }
#endif

// DirectSoundCreate's import thunk, `jmp [0x5C4014]`, which Snd_Init calls
// as a function (sound_rest_callees.h kDirectSoundCreate) and which is not a
// [[func]]. Bound to DirectSoundThunk below, ours, which does what the thunk
// does: it calls through the slot as the slot reads at the call. A constant,
// so the namespace-scope callee table that holds it (sound_rest.cpp
// kOriginals, built before DllMain) holds a working function, and a later
// write of the slot - BindSlots filling it, wav_dump.cpp hooking it - is seen
// at the next call, as through Capcom's thunk.
constexpr std::uint32_t kDirectSoundThunk = 0x5ACBBC;
constexpr std::uint32_t kDirectSoundSlot = 0x5C4014;

using CreateFn = long(__stdcall*)(const void*, void**, void*);

// The slot is a 4-byte code word on every build: read as 4 bytes and called
// through CodeFn. In the based build it holds an own-page token (BindSlots;
// SoundSdl_Start's OwnCode), which CodeLookup turns into the function; a
// pointer-wide read took the token itself for an address there (WC4-r's first
// route, 2026-12-03: a call to 0x7C5C4100 from Snd_Init). The narrow 64-bit
// build's 8-byte read worked only because the next 4 bytes are the import
// table's zero end.
long __stdcall DirectSoundThunk(const void* guid, void** out, void* outer) {
    std::uint32_t word = 0;
    std::memcpy(&word, Wide(const void*, Img(kDirectSoundSlot)), 4);
    if (!word)
        Fatal("bind: DirectSoundCreate's thunk 0x%08X called before its import slot 0x%08X is bound (exe_host.cpp "
              "BindSlots)",
              (unsigned)kDirectSoundThunk, (unsigned)kDirectSoundSlot);
    return CodeFn(CreateFn, word)(guid, out, outer);
}

// --- The places: one per VA ------------------------------------------------
//
// A code VA's place in bof3x.exe is not our function's address itself but a
// jump of ours to it, one per bound VA (and one for the thunk above), at
// (top << 24) | VA: the VA's own low three bytes under a top byte of ours. So
// every code word the game holds - loaded by the rebase, stored by our code,
// copied by the game's logic from one record to another - names exactly one
// VA, and reads as Capcom's word in all but its top byte: a byte or a low
// halfword the game's logic reads out of a code word (Capcom's code reads
// past its tables into the code-pointer table after them: EffectKind0B_Rise's
// s8 rise table 0x653AB0 at +9 >> 2 = 16 reads EffectKind0B_States[0]'s low
// byte, the stage C2 proof's whelpBoss, 2026-10-29), and a 24-bit link packed
// from one, are the VA's. The state hash reads a place back by its value
// (Bind_VaOf; statehash.cpp), exactly a bound VA under the top byte.
//
// The top byte is chosen by measurement: of the bytes 0x20..0x7F, the ones no
// aligned word of .data takes as (top << 24) | a bound VA, in the 227 raw dumps
// of analysis/statehash and the relocatable-image round's runs - 0x7C, 0x70,
// 0x7E, 0x7B and 0x7D. The first whose 0x1C3000 bytes the process can reserve
// is taken; if none, the first other top byte 0x20..0x7F that can be (logged:
// only the state hash's guarantee depends on the measurement); a Fatal only
// when no range at all can be reserved. The image itself, at 0x400000 or a
// developer's base (BOF3X_IMAGEBASE: 0x990000..0xA70000, below 16 MB), never
// reaches 0x20000000, so the table and the image cannot overlap. The stub page's jmps (mode S) were the same
// idea at top byte 0; these are in our memory, and .stub stays the trap.
constexpr std::uint8_t kTops[] = {0x7C, 0x70, 0x7E, 0x7B, 0x7D};
constexpr std::uint32_t kSpanLo = image::kCodeLo, kSpanHi = image::kCodeHi;
constexpr std::uint32_t kSpan = kSpanHi - kSpanLo;

// The 64-bit exe host's extra page (docs/x64-build-design.md 4): right after
// the table's last row page, (top << 24) | 0x5C4000, the import slots'
// 14-byte `jmp [rip+0]` thunks, 16 bytes apart (Bind_ImportThunk). One
// reservation then holds every place a 32-bit code word of ours can name,
// and Bind_TableLo..Hi still bounds the table proper (the rows). The 32-bit
// build reserves no such page: its slots hold Windows' functions themselves.
#if defined(__x86_64__)
constexpr std::uint32_t kThunkBytes = 0x1000;
constexpr unsigned kThunkStride = 16, kThunks = kThunkBytes / kThunkStride;
#else
constexpr std::uint32_t kThunkBytes = 0;
#endif

std::uint32_t g_table = 0;   // (top << 24) once built (bof3x.exe), 0 hosted

std::uint32_t PlaceAt(std::uint32_t va) { return g_table | va; }

// Whether the table lies under one of the measured top bytes. Only the state
// hash cares (a data word under another top byte may read as a place and be
// renamed); the game runs the same under any.
bool g_measured = false;
unsigned g_refused = 0;   // top bytes tried that the process could not reserve

#if !defined(BOF3X_BASED)   // the based build writes no table (Mode, below)
// The range (top << 24) | 0x401000 .. | 0x5C4000 (and the thunk page after
// it on x86-64), reserved and committed read-write at that address, or null
// when something else holds part of it.
void* Reserve(std::uint32_t top) {
    const std::uint32_t lo = (top | kSpanLo) & ~0xFFFFu;
    const std::size_t bytes = (top | kSpanHi) + kThunkBytes - lo;
    void* const at = os::MemAlloc(Wide(void*, lo), bytes, os::Prot::ReadWrite);
    if (at == Wide(void*, lo)) return at;
    if (at) os::MemRelease(at, bytes);
    ++g_refused;
    return nullptr;
}

void BuildTable() {
    // The measured top bytes first; then any top byte 0x20..0x7F whose range
    // the process can reserve - a complete table either way, the game the
    // same, only the state hash's guarantee lost (logged by Bind_Report and the
    // state hash); a Fatal only when no range at all can be had.
    void* at = nullptr;
    std::uint32_t top = 0;
    for (const std::uint8_t b : kTops) {
        if ((at = Reserve(static_cast<std::uint32_t>(b) << 24)) != nullptr) {
            top = static_cast<std::uint32_t>(b) << 24;
            g_measured = true;
            break;
        }
    }
    for (std::uint32_t b = 0x20; !at && b < 0x80; ++b) {
        if (std::find(std::begin(kTops), std::end(kTops), b) != std::end(kTops)) continue;
        if ((at = Reserve(b << 24)) != nullptr) top = b << 24;
    }
    if (!at)
        Fatal("bind: cannot reserve the table of code places (0x%X bytes at (top << 24) | 0x%X) under any top byte "
              "0x20..0x7F, error %lu: the address space is full",
              (unsigned)kSpan, (unsigned)kSpanLo, static_cast<unsigned long>(bof3::os::LastError()));
    auto* const t = Wide(std::uint8_t*, top | kSpanLo);
    std::memset(t, 0xCC, kSpan);
    for (unsigned i = 0; i <= kRows; ++i) {
        const std::uint32_t va = i < kRows ? kBind[i].va : kDirectSoundThunk;
        const std::uint32_t to = i < kRows ? Key(kBind[i].ours) : Key(reinterpret_cast<const void*>(&DirectSoundThunk));
        const std::uint32_t from = top | va;
        auto* e = Wide(std::uint8_t*, from);
        // All five bytes: rows are written in VA order, and a VA within four
        // bytes of the last row's would land in its rel32 - whose byte may
        // happen to read 0xCC. The table's nearest rows are 11 bytes apart
        // and the thunk's VA 0x3000 from any (review of PR #168).
        for (unsigned k = 0; k < 5; ++k)
            if (e[k] != 0xCC)
                Fatal("bind: the place of 0x%08X overlaps another's jump at byte %u (a row within five bytes of it)",
                      (unsigned)va, k);
#if defined(__x86_64__)
        // A 5-byte jmp rel32 reaches our function only within 2 GB of the
        // row: true for the DLL at 0x10000000 under every top byte the table
        // may take (docs/x64-build-design.md 3, measured), and checked here
        // for a DLL the loader moved - a 64-bit process has room above the
        // table's reach, which the 32-bit one has not.
        const std::int64_t reach = static_cast<std::int64_t>(to) - static_cast<std::int64_t>(from) - 5;
        if (reach != static_cast<std::int32_t>(reach))
            Fatal("bind: our function at 0x%08X is beyond a jmp rel32's reach from its row at 0x%08X: bof3x.dll must "
                  "lie within 2 GB of the table of code places (docs/x64-build-design.md 3)",
                  (unsigned)to, (unsigned)from);
#endif
        const std::int32_t rel = static_cast<std::int32_t>(to - (from + 5));
        e[0] = 0xE9;
        std::memcpy(e + 1, &rel, 4);
    }
    if (!os::MemProtect(at, kSpan + (kSpanLo & 0xFFFF) + kThunkBytes, os::Prot::ReadExec))
        Fatal("bind: MemProtect of the table of code places failed, error %lu", (unsigned long)os::LastError());
    os::FlushCode(t, kSpan);
    g_table = top;
}
#endif

// The entry of a VA the table binds, or 0.
std::uint32_t PlaceOf(std::uint32_t va);

// 0: not read yet; 1: hosted, nothing bound; 2: bof3x.exe, bound. A plain
// int, zero before any initialiser runs, set on the first Code() - which may
// come from a namespace-scope table of another translation unit, before
// DllMain and before this file's own dynamic initialisers (it has none).
int g_mode = 0;

#if defined(BOF3X_BASED)
// The based build is bof3x by construction, so Mode() is the constant 2 and
// reads no memory: the image's header page stays closed (docs/based-image-
// design.md 2.5, item 10), and with it .stub's first 0x3000 bytes on 16 KB
// pages, so the trap is whole there. The table of code places is the window's
// token range 0x7C401000..0x7C5C4000, born no access with the window and
// never written: a code word is the token (0x7C << 24) | VA, and a call looks
// the native function up (docs/based-image-code-words.md 2.1 to 2.3). The top
// byte is fixed there, so it is always the measured one.
//
// The bucket table (code words 10.5): one 16-bit entry per 16-byte bucket of
// Capcom's code range 0x401000..0x5C4000, the row index + 1 of the one bound
// VA in it, 0 for none - 115,456 entries, 230,912 bytes of .bss. Built here,
// at the first Mode(), from kBind (static data the loader filled before any
// initialiser ran): every maker of a token calls Mode() first, and so does
// CodeLookup, so the order of the namespace-scope initialisers that place and
// look up code words does not matter. They run on one thread before main, so
// the build takes no lock. The bucket rule - no two bound VAs share a bucket -
// is also checked by tools/gen_symbols.py (write_bind), so a symbols.toml that
// breaks it fails the build before it can fail here.
constexpr unsigned kBuckets = kSpan / 16;
static_assert(kSpan % 16 == 0 && kRows + 1 <= 0xFFFFu, "16-bit bucket entries over whole buckets");
std::uint16_t g_bucketRow[kBuckets];

void BuildBuckets() {
    for (unsigned i = 0; i < kRows; ++i) {
        const std::uint32_t va = kBind[i].va;
        if (va - kSpanLo >= kSpan)
            Fatal("bind: row %u, 0x%08X, lies outside the code range 0x%08X..0x%08X the bucket table covers "
                  "(docs/based-image-code-words.md 10.5)",
                  i, (unsigned)va, (unsigned)kSpanLo, (unsigned)kSpanHi);
        std::uint16_t& b = g_bucketRow[(va - kSpanLo) >> 4];
        if (b)
            Fatal("bind: rows %u (0x%08X) and %u (0x%08X) share the 16-byte bucket 0x%08X: the bucket rule is broken "
                  "(docs/based-image-code-words.md 10.5; tools/gen_symbols.py checks it)",
                  (unsigned)(b - 1), (unsigned)kBind[b - 1].va, i, (unsigned)va, (unsigned)(va & ~15u));
        b = static_cast<std::uint16_t>(i + 1);
    }
}

int Mode() {
    if (!g_mode) {
        BuildBuckets();
        g_table = static_cast<std::uint32_t>(kTops[0]) << 24;
        g_measured = true;
        g_mode = 2;
    }
    return 2;
}

// --- The own page (code words 10.1, 10.6) -----------------------------------
//
// The page right after the token range, (0x7C << 24) | 0x5C4000, 16 bytes an
// entry, no access, never written: entry k's word is 0x7C5C4000 + 16 * k.
// Entries 0..15 are the import slots' (Bind_ImportThunk, in kSlots' order, so
// a slot's word is the narrow 64-bit build's thunk word; 0..13 used), entries
// 16..255 the functions of ours OwnToken gives a word, in the order of their
// first calls. The entries are written on the start-up thread alone, each
// once, before its word is returned (code words 10.3, checked: OwnWriter);
// CodeLookup reads them from any thread, so a store is a release and a load
// an acquire - a plain mov on x86-64, and right on ARM64.
constexpr std::uint32_t kOwnBytes = 0x1000;   // the narrow build's kThunkBytes
constexpr unsigned kOwnStride = 16, kOwnEntries = kOwnBytes / kOwnStride;   // 256
constexpr unsigned kOwnFirst = 16;            // entries 0..15: the import slots
static_assert(std::atomic<const void*>::is_always_lock_free, "the own page is read in a signal handler");
std::atomic<const void*> g_own[kOwnEntries];  // constant-initialised to null (C++20)
unsigned g_ownNext = kOwnFirst;
std::uint32_t g_ownThread = 0;                // os::ThreadId() of the first writer

std::uint32_t OwnWord(unsigned k) { return (g_table | kSpanHi) + kOwnStride * k; }

// The writers' thread rule: the first writer's thread, and a Fatal naming both
// threads for a write from another.
void OwnWriter(const char* who) {
    const std::uint32_t t = os::ThreadId();
    if (!g_ownThread) g_ownThread = t;
    if (t != g_ownThread)
        Fatal("bind: %s on thread %u: the own page is written by the start-up thread %u alone "
              "(docs/based-image-code-words.md 10.3)",
              who, (unsigned)t, (unsigned)g_ownThread);
}

// The native function a code word names, or null (a miss); no Fatal, so the
// self-test can look a miss up. Mode() first: it builds the bucket table on
// the first use (code words 10.4).
const void* Lookup(std::uint32_t word) {
    Mode();
    const std::uint32_t off = word - (g_table | kSpanLo);
    if (off < kSpan) {   // the token range
        const unsigned r = g_bucketRow[off >> 4];   // row + 1, 0 for none
        if (r && kBind[r - 1].va == (word & 0xFFFFFFu)) return kBind[r - 1].ours;
        if ((word & 0xFFFFFFu) == kDirectSoundThunk) return reinterpret_cast<const void*>(&DirectSoundThunk);
        return nullptr;
    }
    if (off - kSpan < kOwnBytes)   // the own page
        return (off & (kOwnStride - 1)) ? nullptr
                                         : g_own[(off - kSpan) / kOwnStride].load(std::memory_order_acquire);
    // the trap Img(va) of an unbound VA: window + word, the window's .stub, no
    // access - a call faults there and the reporter names the VA, as the narrow
    // build's call faults on its .stub
    if (word - Img(image::kCodeLo) < kSpan) return Wide(const void*, word);
    return nullptr;
}

// A word CodeLookup cannot answer: a Fatal before the call, which says what
// kind of word it was.
[[noreturn, gnu::noinline, gnu::cold]] void CodeMiss(std::uint32_t word) {
    const std::uint32_t off = word - (g_table | kSpanLo);
    if (off < kSpan) {
        const std::uint32_t va = word & 0xFFFFFFu;
        std::uint32_t start = 0;
        const char* fn = Bind_FuncName(va, &start);
        Fatal("bind: a call through the token 0x%08X, VA 0x%06X (%s+0x%X): no function of ours is bound to that VA "
              "(the bind table, symbols.toml impl; docs/based-image-code-words.md 10.4)",
              (unsigned)word, (unsigned)va, fn ? fn : "no [[func]]", (unsigned)(va - start));
    }
    if (off - kSpan < kOwnBytes) {
        const unsigned k = (off - kSpan) / kOwnStride;
        Fatal("bind: a call through the own page's word 0x%08X, entry %u (%s): %s (docs/based-image-code-words.md "
              "10.4)",
              (unsigned)word, k, k < kOwnFirst ? "an import slot" : "a function of ours",
              (off & (kOwnStride - 1)) ? "not 16-aligned" : "no function bound to it");
    }
    Fatal("bind: a call through 0x%08X: no code word - not a token, not the own page, not the trap "
          "(docs/based-image-code-words.md 10.4)",
          (unsigned)word);
}
#else
int Mode() {
    if (g_mode) return g_mode;
    // The main module's header, where ImageBase() says it is (the PEB's
    // ImageBaseAddress: mapped before any DLL initialises). bof3x.exe by its
    // timestamp, as DetectHost tells it (host.cpp); anything else is BOF3.exe
    // here, and DetectHost refuses a third module before the game starts.
    const auto* base = Wide(const std::uint8_t*, ImageBase());
    std::uint32_t lfanew = 0, stamp = 0;
    std::memcpy(&lfanew, base + 0x3C, 4);
    std::memcpy(&stamp, base + lfanew + 8, 4);
    const int mode = stamp == exe_layout::kTimestamp ? 2 : 1;
    // The table is static data the loader filled (bind.gen.h): a row that
    // reads null here would mean a dynamic initialiser, run after the tables
    // that need it.
    if (mode == 2 && (kBind[0].ours == nullptr || kBind[kRows - 1].ours == nullptr))
        Fatal("bind: the bind table is empty at its first use: it was not initialised statically");
    if (mode == 2) BuildTable();
    g_mode = mode;
    return mode;
}
#endif

const bind_gen::Row* Find(std::uint32_t va) {
    const bind_gen::Row* const end = kBind + kRows;
    const bind_gen::Row* r = std::lower_bound(kBind, end, va, [](const bind_gen::Row& x, std::uint32_t v) { return x.va < v; });
    return r != end && r->va == va ? r : nullptr;
}

// The VAs a table cell placed that the table does not name: the trap's, in
// the order first seen. Zero-initialised, filled from before DllMain.
constexpr unsigned kMissMax = 64;
std::uint32_t g_miss[kMissMax];
unsigned g_misses = 0, g_miss_calls = 0;

void Miss(std::uint32_t va) {
    ++g_miss_calls;
    for (unsigned i = 0; i < g_misses && i < kMissMax; ++i)
        if (g_miss[i] == va) return;
    if (g_misses < kMissMax) g_miss[g_misses] = va;
    ++g_misses;
}

// Which rows an Inject named (bof3x.exe), for the report.
bool g_injected[kRows];
unsigned g_checked = 0;

std::uint32_t PlaceOf(std::uint32_t va) {
    if (Find(va) || va == kDirectSoundThunk) return PlaceAt(va);
    return 0;
}

}  // namespace

// --- common/image_base.h ----------------------------------------------------

std::uint32_t Code(std::uint32_t va) {
    if (Mode() == 1) return Img(va);
    if (const std::uint32_t place = PlaceOf(va)) return place;
    Miss(va);
    return Img(va);
}

std::uint32_t CodeToCall(std::uint32_t va) {
    if (Mode() == 1) return Img(va);
    if (const std::uint32_t place = PlaceOf(va)) return place;
    std::uint32_t start = 0;
    const char* name = Bind_FuncName(va, &start);
    Fatal("bind: a call to 0x%08X (%s%s+0x%X), which no function of ours stands for in bof3x.exe: Capcom's code is "
          "not mapped here (the bind table, symbols.toml impl)",
          (unsigned)va, name ? name : "no [[func]]", "", (unsigned)(va - start));
}

bool IsCodeWord(std::uint32_t word) {
    if (Mode() == 1) return word >= image::kTextVa && word < image::kTextVa + image::kTextSize;
    return Bind_VaOf(word) != 0;
}

#if defined(BOF3X_BASED)
// --- common/code_word.h, the based build (code words 10.4, 10.6) ------------

// Word 0: null, as the narrow builds' cast gives (a call through it faults at
// 0 on every build). A bound VA's token: its function; DirectSoundCreate's
// thunk's token: DirectSoundThunk; a filled own-page entry: its function; the
// trap Img(va): window + word, no access. Any other word: CodeMiss's Fatal.
void* CodeLookup(std::uint32_t word) {
    if (const void* f = Lookup(word)) return const_cast<void*>(f);
    if (word == 0) return nullptr;
    CodeMiss(word);
}

std::uint32_t OwnToken(const void* function) {
    if (!function) return 0;   // as Low32(nullptr)
    Mode();
    OwnWriter("OwnToken");
    // entries 16 on only: a slot's function is never an OwnCode argument
    for (unsigned k = kOwnFirst; k < g_ownNext; ++k)
        if (g_own[k].load(std::memory_order_relaxed) == function) return OwnWord(k);
    if (g_ownNext == kOwnEntries)
        Fatal("bind: the own page is full: %u functions of ours, and %p has no token (docs/based-image-code-words.md "
              "10.6)",
              kOwnEntries - kOwnFirst, function);
    const unsigned k = g_ownNext++;
    g_own[k].store(function, std::memory_order_release);
    return OwnWord(k);
}
#endif

// --- bind.h -----------------------------------------------------------------

bool Bind_Active() { return Mode() == 2; }

unsigned Bind_Rows() { return kRows; }

std::uint32_t Bind_RowVa(unsigned i) {
    if (i >= kRows) Fatal("bind: row %u of %u", i, kRows);
    return kBind[i].va;
}

const void* Bind_Ours(std::uint32_t va) {
    const bind_gen::Row* r = Find(va);
    return r ? r->ours : nullptr;
}

std::uint32_t Bind_VaOf(std::uint32_t place) {
    if (g_table == 0 || (place & 0xFF000000u) != g_table) return 0;
    const std::uint32_t va = place & 0xFFFFFFu;
    return Find(va) || va == kDirectSoundThunk ? va : 0;
}

#if defined(BOF3X_BASED)
// "Is this word our function's own address, stored without Code()?"
// (statehash.cpp's watch). In the based build no site can store one: a
// function of ours becomes a word only through OwnCode, its own-page token,
// and Low32 of a function pointer does not compile there
// (common/image_base.h). So the answer is no, for every word - and not
// because of where our code lies: a data word may equal one of our addresses
// and still be no code word of ours (docs/based-image-code-words.md 10.8).
std::uint32_t Bind_VaOfFunction(std::uint32_t) { return 0; }
#else
std::uint32_t Bind_VaOfFunction(std::uint32_t ours) {
    // the rows' indices by our address, sorted on first use (the game's thread)
    static std::uint16_t by_ours[kRows];
    static bool built = false;
    static_assert(kRows <= 0x10000, "16-bit row indices");
    if (!built) {
        for (unsigned i = 0; i < kRows; ++i) by_ours[i] = static_cast<std::uint16_t>(i);
        std::sort(by_ours, by_ours + kRows,
                  [](std::uint16_t a, std::uint16_t b) { return Key(kBind[a].ours) < Key(kBind[b].ours); });
        built = true;
    }
    const std::uint16_t* const begin = by_ours;
    const std::uint16_t* const end = by_ours + kRows;
    const std::uint16_t* p =
        std::lower_bound(begin, end, ours, [](std::uint16_t i, std::uint32_t v) { return Key(kBind[i].ours) < v; });
    return p != end && Key(kBind[*p].ours) == ours ? kBind[*p].va : 0;
}
#endif

#if defined(BOF3X_BASED)
std::uint32_t Bind_VaOfFunction(const void* ours) {
    // the rows' indices by our native address, sorted on first use (the game's thread)
    static std::uint16_t by_ours[kRows];
    static bool built = false;
    const auto at = [](std::uint16_t i) { return reinterpret_cast<std::uintptr_t>(kBind[i].ours); };
    if (!built) {
        for (unsigned i = 0; i < kRows; ++i) by_ours[i] = static_cast<std::uint16_t>(i);
        std::sort(by_ours, by_ours + kRows, [&](std::uint16_t a, std::uint16_t b) { return at(a) < at(b); });
        built = true;
    }
    const std::uintptr_t key = reinterpret_cast<std::uintptr_t>(ours);
    const std::uint16_t* const begin = by_ours;
    const std::uint16_t* const end = by_ours + kRows;
    const std::uint16_t* p =
        std::lower_bound(begin, end, key, [&](std::uint16_t i, std::uintptr_t v) { return at(i) < v; });
    return p != end && at(*p) == key ? kBind[*p].va : 0;
}
#endif

bool Bind_TableMeasured() { return g_measured; }

std::uint32_t Bind_TableLo() { return g_table ? g_table | kSpanLo : 0; }
std::uint32_t Bind_TableHi() { return g_table ? g_table | kSpanHi : 0; }

#if defined(BOF3X_BASED)
const void* Bind_OwnEntry(unsigned index) {
    return index < kOwnEntries ? g_own[index].load(std::memory_order_acquire) : nullptr;
}
#endif

#if defined(__x86_64__) && defined(BOF3X_BASED)
// The based build writes no thunk: the token range stays closed, and an import
// slot's word is the own page's entry `index`, 0x7C5C4000 + 16 * index - the
// narrow build's thunk place - which CodeLookup answers with `target` from the
// own table g_own (docs/based-image-code-words.md 10.1 rules 1 and 8, 10.6).
// Both systems' BindSlots call it with the slot's place in kSlots.
std::uint32_t Bind_ImportThunk(unsigned index, const void* target) {
    Mode();
    OwnWriter("Bind_ImportThunk");
    if (index >= kOwnFirst)
        Fatal("bind: import slot %u, past the own page's %u slot entries (docs/based-image-code-words.md 10.6)", index,
              kOwnFirst);
    if (!target) Fatal("bind: import slot %u bound to null", index);
    const void* const was = g_own[index].load(std::memory_order_relaxed);
    if (was && was != target)
        Fatal("bind: import slot %u bound twice, to %p and then %p (docs/based-image-code-words.md 10.6)", index, was,
              target);
    g_own[index].store(target, std::memory_order_release);
    return OwnWord(index);
}
#elif defined(__x86_64__)
std::uint32_t Bind_ImportThunk(unsigned index, const void* target) {
    if (!g_table) Fatal("bind: an import thunk asked for before the table of code places was built (Mode)");
    if (index >= kThunks) Fatal("bind: import thunk %u, past the thunk page's %u", index, kThunks);
    const std::uint32_t place = (g_table | kSpanHi) + index * kThunkStride;
    auto* const e = Wide(std::uint8_t*, place);
    if (!os::MemProtect(e, kThunkStride, os::Prot::ReadWrite))
        Fatal("bind: MemProtect(thunk %u, read-write) failed, error %lu", index, (unsigned long)os::LastError());
    // FF 25 00000000: jmp [rip + 0], the 8-byte target right after it -
    // measured to reach GetTickCount at 0x7FFA... through a 32-bit word
    // (docs/x64-build-design.md 4). int3 fills the stride's last two bytes.
    const std::uint8_t jmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
    std::memcpy(e, jmp, sizeof jmp);
    const std::uint64_t t = reinterpret_cast<std::uintptr_t>(target);
    std::memcpy(e + 6, &t, sizeof t);
    std::memset(e + 14, 0xCC, kThunkStride - 14);
    if (!os::MemProtect(e, kThunkStride, os::Prot::ReadExec))
        Fatal("bind: MemProtect(thunk %u, execute) failed, error %lu", index, (unsigned long)os::LastError());
    os::FlushCode(e, kThunkStride);
    return place;
}
#endif

const char* Bind_FuncName(std::uint32_t va, std::uint32_t* start) {
    if (va < image::kCodeLo || va >= image::kCodeHi) return nullptr;
    const bind_gen::Func* const end = kFunc + kFuncs;
    const bind_gen::Func* f = std::upper_bound(kFunc, end, va, [](std::uint32_t v, const bind_gen::Func& x) { return v < x.pc; });
    if (f == kFunc) return nullptr;
    --f;
    if (start) *start = f->pc;
    return f->name;
}

void Bind_Check(const char* name, std::uint32_t va, const void* ours) {
    const bind_gen::Row* r = Find(va);
    if (!r)
        Fatal("bind: %s is injected at 0x%08X, which the bind table does not name: a function of ours with no `impl` "
              "in symbols.toml (tools/gen_symbols.py)",
              name, (unsigned)va);
    if (r->ours != ours)
        Fatal("bind: %s at 0x%08X is injected as %p, but the bind table binds that VA to %p", name, (unsigned)va, ours,
              r->ours);
    if (!g_injected[r - kBind]) {
        g_injected[r - kBind] = true;
        ++g_checked;
    }
}

std::uint32_t Bind_Word(std::uint32_t va, bool* bound) {
    // PlaceOf, not Find alone: the DirectSoundCreate thunk's VA has a place
    // in the table and no row, and a .data word holding it must reach the
    // thunk, not the trap (review of PR #168).
    const std::uint32_t place = PlaceOf(va);
    *bound = place != 0;
    return place ? place : Img(va);
}

void Bind_Report() {
    if (Bind_Active() != IsExeHost())
        Fatal("bind: the bind table reads the host as %s, DetectHost as %s", Bind_Active() ? "bof3x.exe" : "BOF3.exe",
              IsExeHost() ? "bof3x.exe" : "BOF3.exe");
    if (!Bind_Active()) {
        Log("bind: hosted - nothing bound, a code VA is its own place in BOF3.exe (%u rows in the table, unused)", kRows);
    } else {
#if defined(BOF3X_BASED)
        Log("bind: bof3x based - %u functions bound by name (symbols.toml impl), %u of them named by an Inject; their "
            "tokens 0x%08X..0x%08X looked up (a token, no row: the bucket table and kBind), one per VA under its low "
            "three bytes; .stub the trap; %u distinct VAs a table placed with no function of ours (%u times), each "
            "given the trap:",
            kRows, g_checked, (unsigned)Bind_TableLo(), (unsigned)Bind_TableHi(), g_misses, g_miss_calls);
#else
        Log("bind: bof3x.exe - %u functions bound by name (symbols.toml impl), %u of them named by an Inject; their "
            "places jumps at 0x%08X..0x%08X, one per VA under its low three bytes; .stub the trap; %u distinct VAs a table placed with "
            "no function of ours (%u times), each given the trap:",
            kRows, g_checked, (unsigned)Bind_TableLo(), (unsigned)Bind_TableHi(), g_misses, g_miss_calls);
#endif
        if (!g_measured)
            Log("bind: place table at 0x%08X: not a measured top byte (the five measured were taken: %u ranges "
                "refused), the state hash may rename data words",
                (unsigned)Bind_TableLo(), g_refused);
        for (unsigned i = 0; i < g_misses && i < kMissMax; ++i) {
            std::uint32_t start = 0;
            const char* fn = Bind_FuncName(g_miss[i], &start);
            Log("bind:   0x%08X %s+0x%X", (unsigned)g_miss[i], fn ? fn : "(no [[func]])", (unsigned)(g_miss[i] - start));
        }
        if (g_misses > kMissMax) Log("bind:   and %u more", g_misses - kMissMax);
        unsigned listed = 0;
        for (unsigned i = 0; i < kRows; ++i) {
            if (g_injected[i]) continue;
            if (listed++ < 16) Log("bind:   bound, not injected in this start: 0x%08X", (unsigned)kBind[i].va);
        }
        if (listed > 16) Log("bind:   and %u more bound, not injected", listed - 16);
        // Where the bound words lie: every aligned word of .data and .bss
        // (the state hash's range, 0x5DA000..0x93E000) holding a code place,
        // by page - the pages whose hash the reverse map keeps equal to
        // Capcom's (statehash.cpp, flags bit 2).
        constexpr std::uint32_t kLo = 0x5DA000, kHi = 0x93E000, kPage = 0x1000;
        unsigned words = 0, pages = 0, last = 0;
        std::uint32_t first_pages[8] = {};
        for (std::uint32_t va = kLo; va < kHi; va += 4) {
            std::uint32_t w;
            std::memcpy(&w, Wide(const void*, Img(va)), 4);
            if (!Bind_VaOf(w)) continue;
            ++words;
            const unsigned page = (va - kLo) / kPage + 1;
            if (page != last) {
                if (pages < 8) first_pages[pages] = kLo + (page - 1) * kPage;
                ++pages;
                last = page;
            }
        }
        Log("bind: %u aligned words of .data hold a code place, on %u of its %u pages (from 0x%06X, "
            "0x%06X, 0x%06X, 0x%06X, ...)",
            words, pages, (kHi - kLo) / kPage, (unsigned)first_pages[0], (unsigned)first_pages[1],
            (unsigned)first_pages[2], (unsigned)first_pages[3]);
    }
    if (bof3::os::GetEnv("BOF3X_SELFTEST_ONLY", nullptr, 0) > 0) Bind_SelfTest();
}

void Bind_SelfTest() {
    for (unsigned i = 1; i < kRows; ++i)
        if (kBind[i - 1].va >= kBind[i].va)
            Fatal("bind self-test: rows %u and %u are not ascending (0x%08X, 0x%08X)", i - 1, i, (unsigned)kBind[i - 1].va,
                  (unsigned)kBind[i].va);
    for (unsigned i = 1; i < kFuncs; ++i)
        if (kFunc[i - 1].pc >= kFunc[i].pc) Fatal("bind self-test: the function names are not ascending at %u", i);
    unsigned gaps = 0;
    for (unsigned i = 0; i < kRows; ++i) {
        const bind_gen::Row& r = kBind[i];
        if (r.va < image::kCodeLo || r.va >= image::kCodeHi)
            Fatal("bind self-test: row %u, 0x%08X, is outside the code range", i, (unsigned)r.va);
        if (Bind_Ours(r.va) != r.ours) Fatal("bind self-test: 0x%08X does not look up as its row", (unsigned)r.va);
#if defined(BOF3X_BASED)
        // no word holds our function's own address (code words 10.8); its
        // token looks up as the row's function, through the row's own bucket
        if (Lookup(PlaceAt(r.va)) != r.ours || g_bucketRow[(r.va - kSpanLo) >> 4] != i + 1)
            Fatal("bind self-test: the token of 0x%08X does not look up as its row", (unsigned)r.va);
#else
        // our function's own address is not a code place: a value of the game's
        // data equal to it is data (the stage C2 proof, 2026-10-29)
        if (Bind_VaOf(Key(r.ours)) != 0) Fatal("bind self-test: our function %p reads as a code place", r.ours);
#endif
        std::uint32_t start = 0;
        const char* fn = Bind_FuncName(r.va, &start);
        if (!fn || start != r.va) Fatal("bind self-test: 0x%08X has no [[func]] of its own", (unsigned)r.va);
        const std::uint32_t expect = Bind_Active() ? PlaceAt(r.va) : Img(r.va);
        if (Code(r.va) != expect || CodeToCall(r.va) != expect || CodePlace(r.va) != expect)
            Fatal("bind self-test: 0x%08X places as 0x%08X, not 0x%08X", (unsigned)r.va, (unsigned)Code(r.va),
                  (unsigned)expect);
        if (CodePlace(expect) != expect) Fatal("bind self-test: the place of 0x%08X is placed again", (unsigned)r.va);
        if (IsCodeWord(expect) != true) Fatal("bind self-test: 0x%08X's place is not a code word", (unsigned)r.va);
        if (Bind_Active()) {
            // one place per VA, mapped back to that VA alone, its jmp reaching ours
            if (Bind_VaOf(expect) != r.va || Bind_VaOf(expect + 1) != 0 || Bind_VaOf(expect + 4) != 0 ||
                (expect & 0xFFFFFFu) != r.va)
                Fatal("bind self-test: the place 0x%08X does not map back to 0x%08X alone", (unsigned)expect, (unsigned)r.va);
#if defined(BOF3X_BASED)
            // no row to read (the token range is closed): a word one and four
            // bytes into the token looks nothing up - no two rows are closer
            // than 11 bytes (code words 10.10), so not + 15
            if (Lookup(expect + 1) != nullptr || Lookup(expect + 4) != nullptr)
                Fatal("bind self-test: a word inside the token 0x%08X looks up", (unsigned)expect);
#else
            const auto* e = Wide(const std::uint8_t*, expect);
            std::int32_t rel = 0;
            std::memcpy(&rel, e + 1, 4);
            if (e[0] != 0xE9 || expect + 5 + static_cast<std::uint32_t>(rel) != Key(r.ours))
                Fatal("bind self-test: the place 0x%08X does not jump to %p", (unsigned)expect, r.ours);
#endif
        }
        // a VA inside a function, between two rows: no function of ours
        if (i + 1 < kRows && kBind[i + 1].va - r.va > 1) {
            if (Bind_Ours(r.va + 1) != nullptr) Fatal("bind self-test: 0x%08X + 1 looks up", (unsigned)r.va);
            bool bound = true;
            if (Bind_Word(r.va + 1, &bound) != Img(r.va + 1) || bound)
                Fatal("bind self-test: the word 0x%08X + 1 is not the trap", (unsigned)r.va);
            ++gaps;
        }
    }
    if (Bind_Ours(kBind[kRows - 1].va + 1) != nullptr || Bind_Ours(image::kCodeLo - 1) != nullptr)
        Fatal("bind self-test: a VA outside the rows looks up");
    // a [[func]] without impl: named, not bound
    unsigned unbound = 0;
    for (unsigned i = 0; i < kFuncs; ++i)
        if (!Bind_Ours(kFunc[i].pc)) ++unbound;
    if (Bind_Active()) {
        // the data and the trap are not code words; the thunk is ours, mapped
        // back, and its slot is bound by now
        if (IsCodeWord(Img(0x5DA000)) || IsCodeWord(Img(kBind[0].va + 1)))
            Fatal("bind self-test: a data place or the trap reads as a code word");
        std::uint32_t slot = 0;
        std::memcpy(&slot, Wide(const void*, Img(kDirectSoundSlot)), 4);
        if (Code(kDirectSoundThunk) != PlaceAt(kDirectSoundThunk) || CodeToCall(kDirectSoundThunk) != PlaceAt(kDirectSoundThunk) ||
            Bind_VaOf(PlaceAt(kDirectSoundThunk)) != kDirectSoundThunk || !IsCodeWord(PlaceAt(kDirectSoundThunk)) || slot == 0 ||
#if defined(BOF3X_BASED)
            Lookup(PlaceAt(kDirectSoundThunk)) != reinterpret_cast<const void*>(&DirectSoundThunk))
#else
            Bind_VaOf(Key(reinterpret_cast<const void*>(&DirectSoundThunk))) != 0)
#endif
            Fatal("bind self-test: DirectSoundCreate's thunk is not ours, or its slot 0x%08X is empty",
                  (unsigned)kDirectSoundSlot);
    } else if (IsCodeWord(Img(0x5DA000)) || !IsCodeWord(Img(image::kTextVa))) {
        Fatal("bind self-test: hosted, .data reads as code or .text does not");
    }
#if defined(BOF3X_BASED)
    // The bucket table: one non-zero bucket per row (each row's own bucket is
    // tested in the loop above).
    unsigned buckets = 0;
    for (unsigned b = 0; b < kBuckets; ++b)
        if (g_bucketRow[b]) ++buckets;
    if (buckets != kRows) Fatal("bind self-test: the bucket table holds %u rows, not %u", buckets, kRows);
    // The trap: window + word, not null and not a Fatal (code words 10.4).
    const std::uint32_t trap = Img(kBind[0].va + 1);
    if (Lookup(trap) != Wide(const void*, trap))
        Fatal("bind self-test: the trap 0x%08X does not look up as the window's .stub", (unsigned)trap);
    // The own page: the slots from entry 0 with no gap (step 13 bound them),
    // nothing past g_ownNext, each filled entry looked up as itself and no
    // code word, each function of ours given its token again.
    unsigned slots = 0;
    while (slots < kOwnFirst && g_own[slots].load(std::memory_order_acquire)) ++slots;
    if (slots == 0) Fatal("bind self-test: no import slot is bound on the own page");
    for (unsigned k = slots; k < kOwnFirst; ++k)
        if (g_own[k].load(std::memory_order_acquire))
            Fatal("bind self-test: the own page's slot entries have a gap at %u", slots);
    for (unsigned k = g_ownNext; k < kOwnEntries; ++k)
        if (g_own[k].load(std::memory_order_acquire))
            Fatal("bind self-test: own-page entry %u is filled past the next free entry %u", k, g_ownNext);
    const unsigned next = g_ownNext;
    for (unsigned k = 0; k < next; ++k) {
        const void* const f = g_own[k].load(std::memory_order_acquire);
        if (!f) continue;   // the unused slot entries
        const std::uint32_t word = OwnWord(k);
        if (Lookup(word) != f || Lookup(word + 4) != nullptr || Bind_VaOf(word) != 0 || IsCodeWord(word))
            Fatal("bind self-test: own-page entry %u, word 0x%08X, does not look up as %p alone, or reads as a code "
                  "word",
                  k, (unsigned)word, f);
        if (k >= kOwnFirst && (OwnToken(f) != word || g_ownNext != next))
            Fatal("bind self-test: %p, own-page entry %u, is not given its token 0x%08X again", f, k, (unsigned)word);
    }
    if (OwnToken(nullptr) != 0 || (next < kOwnEntries && Lookup(OwnWord(next)) != nullptr) || Lookup(0) != nullptr)
        Fatal("bind self-test: null is given a token, or the next free own-page entry or the word 0 looks up");
    Log("bind self-test: %u rows ascending, each looked up (a token, no row), mapped back and named; %u VAs between "
        "rows not bound, their words the trap; DirectSoundCreate's thunk ours, through its bound slot; %u function "
        "names ascending, %u of them with no function of ours; the bucket table %u buckets, the own page %u slots and "
        "%u functions of ours",
        kRows, gaps, kFuncs, unbound, buckets, slots, next - kOwnFirst);
#else
    Log("bind self-test: %u rows ascending, each looked up, placed (%s), mapped back and named; %u VAs between rows "
        "not bound%s; %u function names ascending, %u of them with no function of ours",
        kRows, Bind_Active() ? "as its own jump, the VA under a top byte" : "as itself, hosted", gaps,
        Bind_Active() ? ", their words the trap; DirectSoundCreate's thunk ours, through its bound slot" : "", kFuncs,
        unbound);
#endif
}

}  // namespace bof3
