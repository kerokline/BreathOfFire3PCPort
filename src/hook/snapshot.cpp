// The snapshot core (snapshot.h; docs/quicksave.md). The quicksave round's
// group SN: the point, the span, the task arena, the process-owned words,
// the participant registry, the file BISLPS1X.DAT, F6's rotation and F7's
// load.
//
// DIVERGENCE (ledger draft A, docs/quicksave.md section 6): F6 and F7 are
// quicksave keys. The original's F7 was the next renderer device (nothing
// since DIV-0040), its F6 nothing.
#include "hook/snapshot.h"
#include "hook/snapshot_internal.h"

#include <algorithm>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <new>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "bof3/rebase.gen.h"
#include "bof3/symbols.gen.h"
#include "common/sha256.h"
#include "game/achievements/achievements.h"
#include "game/draw_pool.h"
#include "game/crt_rest.h"
#if defined(BOF3X_BASED)
#include "game/arena_alloc.h"
#endif
#include "game/draw_pool_room.h"
#include "game/msg_pool.h"
#include "game/psp_code.h"
#include "game/save_tail.h"
#include "game/task_sched_callees.h"
#include "hook/bind.h"
#include "hook/detour.h"
#include "hook/exe_layout.h"
#include "hook/host.h"
#include "hook/log.h"
#include "hook/memory_refused.h"
#include "hook/span_words.h"
#include "hook/task_guard.h"
#include "hook/task_yield.h"
#include "input/sigma.h"
#include "version.gen.h"
#include "os/os.h"

namespace bof3 {

void SnapshotWriter::Put(const void* data, std::size_t n) {
    const auto* p = static_cast<const unsigned char*>(data);
    out_.insert(out_.end(), p, p + n);
}

void SnapshotReader::Skip(std::size_t n) {
    if (n > left_)
        Fatal("snapshot: participant '%s' skipped %u bytes where its record has %u left", tag_, static_cast<unsigned>(n),
              static_cast<unsigned>(left_));
    p_ += n;
    left_ -= n;
}

void SnapshotReader::Get(void* to, std::size_t n) {
    if (n > left_)
        Fatal("snapshot: participant '%s' read %u bytes where its record has %u left", tag_, static_cast<unsigned>(n),
              static_cast<unsigned>(left_));
    std::memcpy(to, p_, n);
    p_ += n;
    left_ -= n;
}

namespace {

using snapshot_detail::Answer;
using snapshot_detail::BuildId;
using snapshot_detail::Header;
using snapshot_detail::HeaderExt;
using snapshot_detail::kBlockBytes;
using snapshot_detail::kChecksumAt;
using snapshot_detail::kFirstSlot;
using snapshot_detail::kFormat;
using snapshot_detail::kFormat1;
using snapshot_detail::kHostBof3;
using snapshot_detail::kHostExe;
using snapshot_detail::kIsPortable;
using snapshot_detail::kLastSlot;
using snapshot_detail::kNpHosted;
using snapshot_detail::kNpRuntimeSlot;
using snapshot_detail::kNpSlotCode;
using snapshot_detail::kNpTableUnmeasured;
using snapshot_detail::kNpTaskEntry;
using snapshot_detail::kNpTaskNowhere;
using snapshot_detail::kNpTextOurs;
using snapshot_detail::kRevisions;
using snapshot_detail::kSaveHalf;
using snapshot_detail::kStateRevision;
using snapshot_detail::kStVersion;
using snapshot_detail::kSummaryAt;
using snapshot_detail::kSummaryBytes;
using snapshot_detail::kTagBytes;
using snapshot_detail::kTaskCreated;
using snapshot_detail::kTaskFree;
using snapshot_detail::kTaskNowhere;
using snapshot_detail::kTaskSite;
using snapshot_detail::kWordCode;
using snapshot_detail::kWordCodeValue;
using snapshot_detail::kWordFold;
using snapshot_detail::kWordFold24;
using snapshot_detail::kWordPool;
using snapshot_detail::kWordText;
using snapshot_detail::kWordTextCopy;
using snapshot_detail::MoveFn;
using snapshot_detail::Parsed;
using snapshot_detail::Participant;
using snapshot_detail::Range;
using snapshot_detail::RecordHead;
using snapshot_detail::Registry;
using snapshot_detail::SaveHalfFn;
using snapshot_detail::Span;
using snapshot_detail::TaskRec;
using snapshot_detail::U;
using snapshot_detail::WordPlace;

// The task arena: four slices below Task_StackTop (task_sched.cpp,
// Task_Create: slot k's stack top is Task_StackTop - k * kSlice). The slice
// is the width's: 0x4000 on i686 (task_sched_callees.h kStackSize); on x86-64
// the frames are about twice as deep and docs/x64-build-design.md 7.4
// estimates 0x8000 (kSlice64), the number stage C's stackwatch run on the
// routes settles - the task switch's constant and this one must then agree.
constexpr U kSlice = sizeof(void*) == 8 ? 0x8000 : 0x4000;
static_assert(kSlice == task_sched::kStackSize, "the arena's slice is the task switch's");
static_assert(task_yield::kTasks == task_sched::kTasks, "one yield entry a task record");
constexpr U kArenaBytes = 4 * kSlice;
constexpr U kPage = 0x1000;

constexpr int kOverlayFrames = 0x78;   // F12's (win_main.cpp)

constexpr char kMagic[8] = {'B', 'O', 'F', '3', 'X', 'Q', 'S', '\0'};
constexpr std::size_t kMaxFile = 64u << 20;

const char* NotPortableText(U code) {
    switch (code & 0xFF) {
    case kIsPortable: return "portable";
    case kNpHosted: return "taken by the hosted build";
    case kNpTableUnmeasured: return "the code places lie under an unmeasured top byte";
    case kNpTaskNowhere: return "a task stands at no named place";
    case kNpTaskEntry: return "a new task's entry names no VA";
    case kNpSlotCode: return "a slot holds a function of ours";
    case kNpRuntimeSlot: return "a message slot names our module";
    case kNpTextOurs: return "a text pointer names our module outside the message pool and the slots' texts";
    default: return "a reason this build does not know";
    }
}

Registry g_registry;
bool g_registry_closed = false;   // set by the first take or restore

// The keep list: bytes of the span that belong to the process, not the game,
// read live before the span is written and put back after it
// (docs/quicksave-round.md 2, SN; docs/quicksave-census.md 5).
// Task_SchedulerEsp is Task_RunAll's own esp, rewritten at its every entry;
// the window and instance handles are this process's; Frame_Deadline is the
// original loop's float, unwritten by ours since DIV-0047 (the loop's
// deadline is its own local), kept as the loop has it. The settings the
// player changes in play (F8's mode, the FPS line, the key table the
// launcher writes), the input objects, the font's heap block and the
// display's objects, window rectangle and CLUT row pointers are the live
// process's; what the display caches hold is SP-G's to clear and reconvert.
// SnapshotKept (snapshot.h): the rows are exported for the region table's
// run-time check (tools/region_table.py, group A3), which also parses them
// from this source as {0xVA, bytes, "Name"} - keep that form.
using Kept = SnapshotKept;
// symbols.toml's addresses, as VAs (names; a range's place is Img(at)); the
// names are macros of symbols.gen.h, so the literals are written here and
// checked against them by Snapshot_Inject.
constexpr Kept kKept[] = {
    {0x66C854, 4, "Task_SchedulerEsp"},
    {0x6BC620, 4, "Game_Hwnd"},
    {0x6BC624, 4, "Game_HInstance"},
    {0x6BC628, 4, "Frame_Deadline"},
    {0x6BC634, 4, "Fps_Shown"},
    {0x6BC63B, 1, "App_Active"},
    {0x65DA44, 4, "Cfg_Fullscreen"},
    {0x65DA48, 4, "Cfg_RenderMode"},
    {0x7DE7A8, 128, "Key_Table"},
    {0x7DE928, 952, "DInput_Object"},      // and the device records, to Gpu_DispEnv
    {0x7CC35C, 4, "Font_GlyphData"},
    {0x6BE1D0, 2096, "Gfx_WindowRect"},    // and the mode list, to Dd_CellBackdrop
    {0x6C2A40, 0x1000, "Gfx_ClutRows"},
    {0x7CC238, 0xFC, "D3d_DeviceDesc"},
    {0x7CC334, 4, "Dd_DirectDraw"},
    {0x7CC344, 4, "Dd_StageSurface"},
    {0x7CC350, 4, "D3d_Device"},
    {0x939A2C, 12, "Desktop_Bpp"},         // and Desktop_Height, Desktop_Width: the machine's (state-by-name-format.md 1)
};
constexpr std::size_t kKeptCount = sizeof kKept / sizeof kKept[0];

unsigned char* At(U va) { return Wide(unsigned char*, va); }
// A pointer as the 32-bit word the file holds (BuildId.dll_base, the arena's
// top): a Fatal above 4 GB (image_base.h Low32; docs/x64-build-design.md 10
// keeps dll_base a 32-bit word, since the 64-bit loader honours the DLL's
// base 0x10000000 as the 32-bit one does).
U Va(const void* p) { return Low32(p); }

// A refusal's words for two dll_base fields: a base, or in the based build
// the module's page number (EnsureBuild).
#if defined(BOF3X_BASED)
#define BOF3X_DLL_WAS "our code was at page 0x%08X, here at page 0x%08X"
#else
#define BOF3X_DLL_WAS "bof3x.dll was at 0x%08X, here at 0x%08X"
#endif

std::string Printf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
std::string Printf(const char* fmt, ...) {
  char text[512];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(text, sizeof text, fmt, args);
  va_end(args);
  return text;
}

// --- the span, per host ------------------------------------------------------

// .rdata (0x5C4000..0x5DA000) is not copied: the exe host's start-up writes
// it whole (constants, the bound import slots, one pointer into our DLL) and
// no game code is known to write it after (docs/quicksave-census.md 5); a
// take records its hash and a load logs whether it still matches.
Range Rdata() { return {Img(exe_layout::kRdataVa), exe_layout::kDataVa - exe_layout::kRdataVa}; }

U Fnv(const Range& r) {
    U h = 0x811C9DC5u;
    for (U i = 0; i < r.bytes; ++i) h = (h ^ At(r.base)[i]) * 0x01000193u;
    return h;
}

Span CurrentSpan() {
    // The exe host: .data and .bss to .game's end, then .pool, one run - at
    // the image's place, so a quicksave taken with the image at one base is
    // refused at another ("another span": its run-time pointers are the
    // take's, docs/relocatable-image-design.md 7).
    if (IsExeHost()) return {{Img(exe_layout::kDataVa), exe_layout::kOwnVa - exe_layout::kDataVa}, {}};
    // Hosted: BOF3.exe's .data to its last page (.rsrc follows at 0x93E000,
    // constant), and the draw pool where DrawPool_Reserve put it.
    const U end = (exe_layout::kBssEnd + kPage - 1) & ~(kPage - 1);
    const Range image{Img(exe_layout::kDataVa), end - exe_layout::kDataVa};
    const U items = Va(draw_pool::Items());
    if (items >= image.base && items < image.base + image.bytes) return {image, {}};   // DIV-0062 off: Capcom's array
    return {image, {items, draw_pool_room::kBytes}};
}

// Every page of [base, base + bytes) committed and readable.
bool Committed(U base, U bytes) {
    for (U at = base; at < base + bytes;) {
        os::MemInfo mbi;
        if (!os::MemQuery(At(at), &mbi)) return false;
        if (mbi.state != os::MemState::Committed || !mbi.readable) return false;
        at = Va(reinterpret_cast<const void*>(mbi.base)) + static_cast<U>(mbi.size);
    }
    return true;
}

// The bytes of a committed range, written whatever its protection: hosted,
// .rdata is the loader's read-only (the IAT and the operand patches made it
// writable a page at a time and back).
void WriteRange(U base, const unsigned char* from, U bytes) {
    for (U at = base; at < base + bytes;) {
        os::MemInfo mbi;
        if (!os::MemQuery(At(at), &mbi) || mbi.state != os::MemState::Committed)
            Fatal("snapshot: 0x%08X is not committed memory, inside a range checked before the restore began", at);
        U end = Va(reinterpret_cast<const void*>(mbi.base)) + static_cast<U>(mbi.size);
        if (end > base + bytes) end = base + bytes;
        os::ProtSave old;
        const bool open = mbi.writable;
        if (!open && !os::MemProtect(At(at), end - at, os::Prot::ReadWrite, &old))
            Fatal("snapshot: MemProtect(0x%08X, 0x%X) failed (%lu)", at, end - at, (unsigned long)os::LastError());
        std::memcpy(At(at), from + (at - base), end - at);
        if (!open) os::MemRestore(At(at), end - at, old);
        at = end;
    }
}

// How much of the task arena below `top` is committed now, from the top
// down: the slices the game has touched (docs/crt-startup.md 11.4: the
// initial commit holds slices 0..2; slice 3 lies in guard pages until used).
U ArenaCommitted(U top) {
    if (top < kArenaBytes) return 0;
    U lo = top;
    while (lo > top - kArenaBytes) {
        os::MemInfo mbi;
        if (!os::MemQuery(At(lo - 1), &mbi)) break;
        if (mbi.state != os::MemState::Committed || !mbi.readable) break;
        const U region = Va(reinterpret_cast<const void*>(mbi.base));
        lo = region > top - kArenaBytes ? region : top - kArenaBytes;
    }
    return top - lo;
}

// The arena's pages touched from the top down, one byte a page, so that the
// main thread's stack grows through its guard page as a deep call would grow
// it; then checked. On the main thread (the only one whose guard page this
// grows) - Snapshot_Pending's.
bool ArenaReady(U top, U bytes) {
    for (U at = (top - 1) & ~(kPage - 1); at + kPage > top - bytes; at -= kPage) {
        volatile unsigned char probe = *At(at);
        (void)probe;
        if (at < kPage) break;
    }
    return Committed(top - bytes, bytes);
}

// --- the build ---------------------------------------------------------------

// The build the task stacks' return addresses name: the launcher's tag, bof3x.dll's file hash (docs/releases/README.md),
// the host and the DLL's base. Hashed at the first F6 or F7 on the game's thread (the self-test runs under the loader lock).
const BuildId& EnsureBuild() {
    static BuildId build;
    static bool done = false;
    if (done) return build;
    build.host = IsExeHost() ? kHostExe : kHostBof3;
    std::snprintf(build.tag, sizeof build.tag, "%s", BOF3X_VERSION_TAG);
    std::string path;          // UTF-8 (os/env.h)
    std::uintptr_t module = 0;  // the module's base: a Windows module handle is its base
    if (!os::ModulePath(reinterpret_cast<const void*>(&EnsureBuild), &path, &module) || path.empty())
        Fatal("snapshot: bof3x.dll's own path is not known (%lu)", static_cast<unsigned long>(bof3::os::LastError()));
    std::string hex, why;
#if defined(__ANDROID__)   // an APK may keep libmain.so unextracted, no file to open: its GNU build id, read in memory, hashed
    if (!os::ModuleBuildId(reinterpret_cast<const void*>(&EnsureBuild), &why) || !bof3x::Sha256HexBytes(why.data(), why.size(), hex))
        Fatal("snapshot: %s has no GNU build id note (link it with -Wl,--build-id), so its quicksaves have no build to name", path.c_str());
#else
    if (!bof3x::Sha256Hex(os::ToWide(path.c_str()).c_str(), hex, why) || hex.size() != sizeof build.sha)
        Fatal("snapshot: cannot hash bof3x.dll (%s): %s", path.c_str(), why.c_str());
#endif
    std::memcpy(build.sha, hex.data(), sizeof build.sha);
#if defined(BOF3X_BASED)
    // Our code lies outside the window, where Va is the Fatal: the field is
    // the module's page number (docs/based-image-design.md 7). Two bases give
    // the same number only 16 TB apart; the field keeps its 32 bits and its
    // rule, and the log names the native base.
    build.dll_base = static_cast<U>(module >> 12);
    Log("quicksave   this build: %s, bof3x.dll sha256 %.64s at 0x%llX (page 0x%08X), %s host", build.tag, build.sha,
        static_cast<unsigned long long>(module), build.dll_base, build.host == kHostExe ? "exe" : "BOF3.exe");
#else
    build.dll_base = Va(reinterpret_cast<const void*>(module));
    Log("quicksave   this build: %s, bof3x.dll sha256 %.64s at 0x%08X, %s host", build.tag, build.sha, build.dll_base,
        build.host == kHostExe ? "exe" : "BOF3.exe");
#endif
    done = true;
    return build;
}

}  // namespace

namespace snapshot_detail {
void Stamp(std::vector<unsigned char>& file, const BuildId& build) {
    auto* h = reinterpret_cast<Header*>(file.data() + kSaveHalf);
    h->host = build.host;
    std::memcpy(h->tag, build.tag, sizeof h->tag);
    std::memcpy(h->dll_sha256, build.sha, sizeof h->dll_sha256);
    h->dll_base = build.dll_base;
}
}  // namespace snapshot_detail

namespace {
using snapshot_detail::Stamp;

// --- format 2: the settings, the bound functions, the save half ----------------

U FnvBytes(const void* data, std::size_t n, U h = 0x811C9DC5u) {
    const auto* p = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x01000193u;
    return h;
}

// The VAs this build binds (bind.h): a portable file's code words are VAs,
// placed here through this build's table; and a code word the writing build
// left unbound is the trap's Img(va), which reads as a number and is not in
// the WORDS list. So a portable load wants the same set of bound VAs: then
// every code word of the file is placed, and none is left a trap here that
// this build would have bound (docs/state-by-name-format.md 3.1).
void BindPrint(U* rows, U* fnv) {
    *rows = Bind_Rows();
    U h = 0x811C9DC5u;
    for (unsigned i = 0; i < *rows; ++i) {
        const U va = Bind_RowVa(i);
        h = FnvBytes(&va, sizeof va, h);
    }
    *fnv = h;
}

// An environment variable's value as the game reads it, "" when unset.
std::string EnvValue(const char* name) {
    static char text[16384];
    const std::uint32_t n = bof3::os::GetEnv(name, text, sizeof text);
    if (n == 0) return std::string();
    if (n >= sizeof text) Fatal("snapshot: %s is longer than %u bytes", name, static_cast<unsigned>(sizeof text) - 1);
    return std::string(text, n);
}

// A list of names (BOF3X_OFF's, BOF3X_ON's syntax: commas or spaces between)
// in one spelling: sorted, each once.
std::string NameList(const std::string& list) {
    std::vector<std::string> names;
    std::size_t at = 0;
    while (at < list.size()) {
        while (at < list.size() && (list[at] == ',' || list[at] == ' ')) ++at;
        std::size_t end = at;
        while (end < list.size() && list[end] != ',' && list[end] != ' ') ++end;
        if (end > at) names.push_back(list.substr(at, end - at));
        at = end;
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    std::string out;
    for (const std::string& n : names) out += (out.empty() ? "" : ",") + n;
    return out;
}

// The settings that are not safe to cross (the owner's call 8; the table and
// its evidence: docs/state-by-name-format.md 1), one "name=value" line each,
// in this order. A quicksave whose lines differ from this process's is
// refused with the names that differ, and its save offered: a load under
// another code switch, behaviour, mod list, champion, PSP rule, layering or
// would restore state the other value's code reads otherwise. The display
// scale crosses: every span word Rescale writes for it is kept live by the
// graphics participant (gfx_snapshot.cpp kKept). The language is its class only - the original text or a
// translation (quicksave.md 4b: one translation into another is let
// through, the owner's call of 2026-10-20). The music source is SOUND's
// check (quicksave.md 4c); the wide mode crosses (wide-ring.md 4.5).
std::string Settings() {
    std::uint32_t pool = 0;
    MsgPool_Moved(&pool);
    std::string s;
    const auto line = [&s](const char* name, const std::string& value) {
        s += name;
        s += '=';
        s += value;
        s += '\n';
    };
    line("lang", pool ? "translation" : "original");
    line("off", NameList(EnvValue("BOF3X_OFF")));
    line("original", NameList(EnvValue("BOF3X_ORIGINAL")));
    line("on", NameList(EnvValue("BOF3X_ON")));
    line("solo", EnvValue("BOF3X_SOLO"));
    line("opt", EnvValue("BOF3X_OPT"));
    line("psp", Printf("%u", ::psp_code::On()));
    line("desert-faerie", EnvValue("BOF3X_DESERT_FAERIE") == "1" ? "1" : "0");
    line("layering", EnvValue("BOF3X_LAYERING"));
    return s;
}

// The names whose lines differ between two settings texts ("psp", "on,
// opt"), and the log's detail: each as the file has it and as here.
std::string SettingsDiff(const std::string& file, const std::string& here, std::string& detail) {
    const auto parse = [](const std::string& text) {
        std::vector<std::pair<std::string, std::string>> lines;
        std::size_t at = 0;
        while (at < text.size()) {
            std::size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            const std::string l = text.substr(at, end - at);
            const std::size_t eq = l.find('=');
            lines.push_back({l.substr(0, eq), eq == std::string::npos ? std::string() : l.substr(eq + 1)});
            at = end + 1;
        }
        return lines;
    };
    const auto a = parse(file), b = parse(here);
    std::string names;
    const auto value = [](const std::vector<std::pair<std::string, std::string>>& lines, const std::string& name,
                          bool* found) -> std::string {
        for (const auto& l : lines)
            if (l.first == name) {
                *found = true;
                return l.second;
            }
        *found = false;
        return std::string();
    };
    std::vector<std::string> seen;
    for (const auto* side : {&a, &b})
        for (const auto& l : *side) {
            if (std::find(seen.begin(), seen.end(), l.first) != seen.end()) continue;
            seen.push_back(l.first);
            bool in_a = false, in_b = false;
            const std::string va = value(a, l.first, &in_a), vb = value(b, l.first, &in_b);
            if (in_a && in_b && va == vb) continue;
            names += (names.empty() ? "" : ", ") + l.first;
            detail += Printf("%s%s: '%s' in the file, '%s' here", detail.empty() ? "" : "; ", l.first.c_str(),
                             in_a ? va.c_str() : "(none)", in_b ? vb.c_str() : "(none)");
        }
    return names;
}

// The save half as LoadMenu_Read takes a save (sound.cpp; save_menu_callees.h
// kChecksum, kBlockBytes): the u16 at +0x70 is the stored sum, zeroed, and
// the low word of the sum of the block's 0x10B0 bytes must equal it. A
// refusal offers the save only when this holds (docs/state-by-name-format.md 5).
bool SaveHalfWhole(const unsigned char* f, std::size_t n) {
    if (n < kSaveHalf) return false;
    const U stored = static_cast<U>(f[kChecksumAt]) | (static_cast<U>(f[kChecksumAt + 1]) << 8);
    U sum = 0;
    for (U i = 0; i < kBlockBytes; ++i) sum += (i == kChecksumAt || i == kChecksumAt + 1) ? 0 : f[i];
    return (sum & 0xFFFF) == stored;
}

// --- format 2: the words written by what they name ------------------------------
//
// docs/state-by-name-format.md 3. A word of .data is written by its name when
// one of the state hash's own tests (span_words.h, bind.h) says what it
// names; every other byte of the span is written as the process had it. The
// tests are by value for code places (measured: no data word is one under the
// five top bytes, state-hash.md 8) and for the moved image (the fold), and by
// the list of Capcom's slots and of the run-time slots for text of ours.

WordPlace LiveWordPlace() {
    WordPlace wp;
    std::uint32_t bytes = 0;
    const std::uint8_t* pool = MsgPool_Moved(&bytes);
    wp.pool = pool ? Va(pool) : 0;
    wp.pool_bytes = pool ? bytes : 0;
    wp.image_base = ImageBase();
    wp.code = Bind_Active() && Bind_TableMeasured();
    return wp;
}

// The words of the span that are the stack's or the process's, never named:
// the keep list (written back live after the span) and the scheduler's stack
// words, which a portable load writes fresh (Task_StackTop kept, each
// record's saved stack pointer from its new first frame).
bool Unnamed(U va) {
    for (std::size_t i = 0; i < kKeptCount; ++i)
        if (va >= kKept[i].at && va < kKept[i].at + kKept[i].bytes) return true;
    if (va == Task_StackTop_addr) return true;
    for (U k = 0; k < task_sched::kTasks; ++k)
        if (va == bof3::addr::Task_Records + k * task_sched::kRecordSize + task_sched::kSavedEsp) return true;
    return false;
}

static_assert(span_words::kTextWords[0] == Msgbox_Base_addr && span_words::kTextWords[1] == MenuWindows_ListText_addr &&
                  span_words::kTextWords[2] == Msgbox_Resume_addr && span_words::kTextWords[3] == BattleFlow_TaskCurrent_addr + 0x38,
              "span_words::kTextWords against symbols.toml (the box state's three, the battle block's +0x38)");
static_assert(span_words::kEffectObjects == Effect_Objects_addr && span_words::kEffectRecords == Effect_Objects_count,
              "span_words::kEffectObjects against symbols.toml");
static_assert(span_words::kCodeWords[0] == BattleHook_End_addr && span_words::kCodeWords[1] == BattleHook_Exit_addr &&
                  span_words::kCodeWords[2] == BattleHook_Event_addr,
              "span_words::kCodeWords against symbols.toml (the battle's three hooks)");
static_assert(span_words::kEnemyRecords == Battle_Enemies_addr && span_words::kEnemyCount == Battle_Enemies_count &&
                  span_words::kEnemyStride == sizeof(::bof3::GameData::Battle_Enemies_type),
              "span_words::kEnemyRecords against symbols.toml (Battle_Enemies, 8 records of 0x128)");

// Whether `va` is a place a code word is kept (the owner's call of
// 2026-11-25: a code word is named by where it is, not by what its value
// looks like): a load-time code word - rebase.gen.h's kText runs, ascending,
// the words the loader binds - or one of the words the game stores a function
// in during play (span_words::IsRuntimeCodeWord). A table lookup: the take's
// scan asks it only of a word whose value is a code place.
bool CodeWordPlace(U va) {
    if (span_words::IsRuntimeCodeWord(va)) return true;
    const rebase::Run* lo = rebase::kRuns;
    const rebase::Run* hi = rebase::kRuns + rebase::kRunCount;
    while (lo < hi) {   // the last run starting at or below va
        const rebase::Run* mid = lo + (hi - lo) / 2;
        if (mid->pc <= va) lo = mid + 1;
        else hi = mid;
    }
    if (lo == rebase::kRuns) return false;
    const rebase::Run& r = lo[-1];
    return r.to == rebase::kText && va - r.pc < 4u * r.words && (va - r.pc) % 4 == 0;
}

// A kind-0xF effect object's cursor field, by `record_bytes` (the record's
// 0x80 bytes, the live span's at a take, the file's at a load). Live or not:
// the kind byte stays its last owner's until Effect_Spawn reuses the record
// and writes +5, so a kind-0xF record's +0x50 / +0x54 hold that owner's
// cursors (or 0) after its effect ends too (masterAndManillo: records 8 and 9
// from tick 1,700, +0 clear). A record reused by another kind is that
// kind's, and its fields are written raw.
bool LineCursorField(U va, const unsigned char* record_bytes) {
    return span_words::LineCursorRecord(va) != 0 && record_bytes[5] == span_words::kLineEffectKind;
}

// The text slots as they stand, into wp.texts (a take's, and the probe's).
void ReadTextSlots(WordPlace& wp) {
    wp.texts.clear();
    const U data = Img(span_words::kDataLo);
    for (const U off : span_words::g_slots) {
        if (Unnamed(span_words::kDataLo + off)) continue;
        U w;
        std::memcpy(&w, At(data + off), sizeof w);
        const span_words::Section* s = span_words::g_ours.Named(w);
        if (s && s->content) wp.texts.push_back({w, off});
    }
    std::sort(wp.texts.begin(), wp.texts.end());
}

// The bytes of text at `v`, a pointer into a section of ours, up to its NUL
// (which a cursor at the end names) and at most 255: the extent a copy of the
// pointer may lie in. 0 when `v` names no content section of ours.
U TextExtent(U v) {
    const span_words::Section* s = span_words::g_ours.Named(v);
    if (!s || !s->content) return 0;
    const U room = s->hi - v < 255 ? s->hi - v : 255;
    const auto* p = reinterpret_cast<const char*>(At(v));
    U n = 0;
    while (n < room && p[n] != 0) ++n;
    return n;
}

// The slot whose text `w` points into - at its start, or inside it up to its
// NUL, as the effect objects' cursors into DIV-0064's lines do
// (masterAndManillo) - as an offset from kDataLo, and how far in; false if
// none. Only `lines` (the thirteen line records) when set. Called only for a
// word whose place says it holds a text pointer (NameWord): a value inside a
// text is no evidence on its own (the proof's finding 2).
bool TextSlotOf(const WordPlace& wp, U w, bool lines, U* slot, U* delta) {
    for (auto it = std::upper_bound(wp.texts.begin(), wp.texts.end(), std::pair<U, U>{w, ~U{0}}); it != wp.texts.begin();) {
        --it;
        if (w - it->first > 255) return false;   // past any text that could hold it
        if (lines && !span_words::IsLineText(span_words::kDataLo + it->second)) continue;
        const U d = w - it->first;
        if (d > TextExtent(it->first)) continue;
        *slot = it->second;
        *delta = d;
        return true;
    }
    return false;
}

}  // namespace

namespace snapshot_detail {
// The word at `off` (bytes from .data's start) holding `w`, at a take: true
// with its kind and the value the file holds for it when it is written by
// its name; false to write it raw. `np` is set (when 0) to the reason the
// word makes the take this build's only.
bool NameWord(const WordPlace& wp, U off, U w, U* kind, U* stored, U* np) {
    const U va = span_words::kDataLo + off;
    // Named by where the word is, never by what its value looks like
    // (docs/state-by-name-participants.md 10.7): a run-time slot or a text word
    // into the message pool, by its offset in the pool; a text word or a
    // kind-0xF effect object's cursor field pointing into a slot's text, by
    // that slot and how far in. A value test alone only ever makes a take less
    // trusted (the not-portable codes below), never renames a word.
    const bool text_word = span_words::IsTextWord(va);
    bool runtime = text_word;
    for (U i = 0; i < span_words::kRuntimeSlots && !runtime; ++i) runtime = va == span_words::RuntimeSlot(i);
    if (runtime && wp.pool_bytes && w - wp.pool < wp.pool_bytes) {
        *kind = kWordPool;
        *stored = w - wp.pool;
        return true;
    }
    const U record = span_words::LineCursorRecord(va);
    const bool cursor = record && LineCursorField(va, At(Img(record)));
    U slot = 0, delta = 0;
    if ((text_word || cursor) && TextSlotOf(wp, w, cursor, &slot, &delta)) {
        *kind = kWordTextCopy;
        *stored = delta << 24 | slot;
        return true;
    }
    if ((runtime || cursor) && span_words::g_ours.Named(w) && !*np) *np = text_word || cursor ? kNpTextOurs : kNpRuntimeSlot;
    if (wp.code) {
        if (const U named = Bind_VaOf(w)) {
            // By where it is; a place's value at any other word (a function
            // the game stored at a word no take has shown, or a number that
            // happens to equal a place) keeps its own kind, which a process
            // under another top byte refuses rather than renames.
            *kind = CodeWordPlace(va) ? kWordCode : kWordCodeValue;
            *stored = named;
            return true;
        }
    }
    // A slot of Capcom's holding text of ours, by where it is, before the
    // folds - the hash's order (statehash.cpp HashNormalised: the slots named,
    // then the folds; docs/state-by-name-format.md 3). Our module lies above
    // 16 MB, so a pointer of ours is never folded whole, but its low 24 bits
    // may lie in a moved image's extent (the self-test's kTextA at 0x10C14A85
    // in the build of 2026-11-27, under the image at 0xA00000), where Fold24
    // would take it for an ordering-table link: the slot written as a link,
    // kept as the take's at a portable load, and a cursor into its text placed
    // from the folded number at an exact one (the moved-base self-test,
    // 2026-12-01). At 0x400000 nothing is folded, so the order changes
    // nothing there.
    if (span_words::IsSlot(off)) {
        if (const span_words::Section* s = span_words::g_ours.Named(w)) {
            if (s->content) {
                *kind = kWordText;
                *stored = w;
                return true;
            }
            if (!*np) *np = kNpSlotCode;
        }
    }
    if (wp.image_base != span_words::kExeLo) {
        const U folds[1] = {wp.image_base};
        U c;
        if (span_words::Fold(folds, 1, w, &c)) {
            *kind = kWordFold;
            *stored = c;
            return true;
        }
        if (span_words::Fold24(folds, 1, w, &c)) {
            *kind = kWordFold24;
            *stored = c;
            return true;
        }
    }
    return false;
}

// A WORDS entry back as this process places it: `stored` is the file's
// value, `live` the word this process holds there now. A text slot is the
// file's raw value at an exact load and the process's own at a portable one
// (`keep_live`), which must then be text of ours. False with `why` when this
// process has no place for the name.
bool PlaceWord(const WordPlace& wp, U kind, U stored, U live, bool keep_live, U* w, std::string& why) {
    switch (kind) {
    case kWordCode:
    case kWordCodeValue:
        if (!Bind_Ours(stored)) {
            why = Printf("a code word names 0x%06X, which this build does not bind", stored);
            return false;
        }
        *w = ::bof3::Code(stored);
        return true;
    case kWordFold:
        if (stored - span_words::kExeLo >= span_words::kImageExtent) break;
        *w = wp.image_base + (stored - span_words::kExeLo);
        return true;
    case kWordFold24: {
        const U low = (stored & 0xFFFFFFu) - span_words::kExeLo;
        if (low >= span_words::kImageExtent || wp.image_base + low > 0xFFFFFFu) break;
        *w = (stored & 0xFF000000u) | (wp.image_base + low);
        return true;
    }
    case kWordPool:
        if (stored >= wp.pool_bytes) {
            why = Printf("a message slot names byte 0x%X of a message pool of 0x%X bytes here", stored, wp.pool_bytes);
            return false;
        }
        *w = wp.pool + stored;
        return true;
    case kWordText:
        if (!keep_live) {
            *w = stored;
            return true;
        }
        if (const span_words::Section* s = span_words::g_ours.Named(live); !s || !s->content) {
            why = Printf("a slot of Capcom's held text of ours at the take and holds 0x%08X here", live);
            return false;
        }
        *w = live;
        return true;
    default:
        break;
    }
    why = Printf("a WORDS entry of kind %u holding 0x%08X has no place here", kind, stored);
    return false;
}
}  // namespace snapshot_detail

namespace {
using snapshot_detail::NameWord;
using snapshot_detail::PlaceWord;

// --- format 2: where each task stands (task_yield.h) ---------------------------

unsigned char* TaskRecord(U k) { return At(Img(bof3::addr::Task_Records) + k * task_sched::kRecordSize); }

std::uint16_t U16(const unsigned char* p) {
    std::uint16_t v;
    std::memcpy(&v, p, sizeof v);
    return v;
}

U U32(const unsigned char* p) {
    U v;
    std::memcpy(&v, p, sizeof v);
    return v;
}

// A fresh first frame's saved stack pointer for task k under `top`
// (Task_Create, task.cpp: the architecture's slice and first frame).
U FirstFrame(U top, U k) { return top - k * task_sched::kStackSize - task_sched::kFirstFrame; }

// Task k's place at a take, from its record and, for a task created and not
// yet run, the entry word on its slice (`top` the arena's top). `np` is set
// (when 0) to why the task makes the take this build's only.
TaskRec TaskPlace(U k, U top, U* np) {
    TaskRec t{};
    const unsigned char* rec = TaskRecord(k);
    const std::uint16_t state = U16(rec + task_sched::kState);
    if (state == 0) return t;   // kTaskFree
    const U sp = U32(rec + task_sched::kSavedEsp);
    if (state != task_sched::kSleeping && sp == FirstFrame(top, k)) {
        // Created (Task_Create, Task_Restart) and not yet run: the entry is
        // what the scheduler's ret pops, a pointer's width.
        std::uintptr_t entry = 0;
        std::memcpy(&entry, At(sp + task_sched::kEntrySlot), sizeof entry);
#if defined(BOF3X_BASED)
        // CodeTarget's native function (docs/based-image-design.md 9.1), above
        // 4 GB: named back by our function's own address
        // (docs/quicksave-portable-audit.md 3.3).
        const U va = Bind_VaOfFunction(reinterpret_cast<const void*>(entry));
#else
        const U va = static_cast<std::uint64_t>(entry) >> 32 ? 0 : Bind_VaOf(static_cast<U>(entry));
#endif
        if (va) {
            t.kind = kTaskCreated;
            t.name = va;
            return t;
        }
        t.kind = kTaskNowhere;
        if (!*np) *np = kNpTaskEntry | (k << 8);
        return t;
    }
    const task_yield::Entry& e = task_yield::g_entries[k];
    if (e.site != 0 && e.bytes <= task_yield::kLocalsMax) {
        t.kind = kTaskSite;
        t.name = e.site;
        t.bytes = e.bytes;
        std::memcpy(t.locals, e.locals, e.bytes);
        return t;
    }
    t.kind = kTaskNowhere;
    if (!*np) *np = kNpTaskNowhere | (k << 8);
    return t;
}

// --- the take ----------------------------------------------------------------

// The game's save half: F12's block, built as Save_QuickWrite builds it (slot
// 0), copied out of the staging buffer. Through Capcom's address, so its
// BOF3X_ORIGINAL switch holds. The take puts the span back afterwards.
// Rest2c_Slot is the save menu's slot word: Save_BuildBlock copies its
// summary into this slot's list entry and ours aborts past 16 (rest_2c.cpp
// SummaryOf); F12's Save_QuickWrite sets it to 0 first, and so does the take
// (the span is put back afterwards, so the game never sees either write).
// The state-by-name round's A4 (ledger draft C, game/save_tail.h): the tail
// after the block holds the came-from place, as F12's save and a save point's
// hold it, written in the copy (the take's live words are the game's).
void GameSaveHalf(unsigned char* to) {
    Rest2c_Slot = 0;
    orig::Save_BuildBlock();
    std::memcpy(to, Save_Staging, kSaveHalf);
    Achievements_SaveHalfBuilt(to);   // DIV-0255: a save half is never ranked
    SaveTail_Write(to + save_tail::kBlockBytes);
}

// --- BOF3X_QSWORDS: the census of words that name our module ---------------
//
// A measurement (docs/state-by-name-participants.md 10): with BOF3X_QSWORDS
// naming a file, at every pass of Snapshot_Pending - the take's point between
// two logic frames, whether or not a take is asked - the aligned words of the
// span that a take would write raw and whose value lies in one of our
// module's sections (span_words::g_ours.Named). Written as changes, so a word
// that holds one number all run is one line: a pass is "F <Frame_Counter>
// <words now>", then "+ <va> <value> <k>" for a word that came or changed and
// "- <va>" for one that went; k = 0 for .data / .bss (NameWord left it raw),
// 1 for the span's tail past .data (our end of .game and the pool, which no
// rule names). Nothing in the game is changed; off when the variable is unset.
std::FILE* g_words_probe = nullptr;
bool g_words_probe_read = false;
std::vector<U> g_words_last;   // the last pass's (va, value, k), ascending by va

void WordsProbe() {
    if (!g_words_probe_read) {
        g_words_probe_read = true;
        char path[512];
        const U n = bof3::os::GetEnv("BOF3X_QSWORDS", path, sizeof path);
        if (n == 0 || n >= sizeof path) return;
        g_words_probe = std::fopen(path, "w");
        if (!g_words_probe) Fatal("quicksave: BOF3X_QSWORDS=%s cannot be written", path);
        Log("quicksave   BOF3X_QSWORDS: the words that name our module, each pass, to %s", path);
    }
    if (!g_words_probe || !span_words::g_slots_taken) return;
    WordPlace wp = LiveWordPlace();
    ReadTextSlots(wp);
    const U data = Img(span_words::kDataLo);
    std::vector<U> now;
    for (U off = 0; off < span_words::kDataHi - span_words::kDataLo; off += 4) {
        if (Unnamed(span_words::kDataLo + off)) continue;
        const U w = U32(At(data + off));
        if (!span_words::g_ours.Named(w)) continue;
        U kind = 0, value = 0, np = 0;
        if (NameWord(wp, off, w, &kind, &value, &np)) continue;
        now.insert(now.end(), {span_words::kDataLo + off, w, 0});
    }
    for (U va = span_words::kDataHi; va < exe_layout::kPoolVa + exe_layout::kPoolSize; va += 4) {
        const U w = U32(At(Img(va)));
        if (span_words::g_ours.Named(w)) now.insert(now.end(), {va, w, 1});
    }
    std::fprintf(g_words_probe, "F %u %u\n", static_cast<unsigned>(Frame_Counter), static_cast<unsigned>(now.size() / 3));
    std::size_t i = 0, j = 0;
    const std::vector<U>& was = g_words_last;
    while (i < now.size() || j < was.size()) {
        if (j >= was.size() || (i < now.size() && now[i] < was[j])) {
            std::fprintf(g_words_probe, "+ %08X %08X %u\n", now[i], now[i + 1], now[i + 2]);
            i += 3;
        } else if (i >= now.size() || was[j] < now[i]) {
            std::fprintf(g_words_probe, "- %08X\n", was[j]);
            j += 3;
        } else {
            if (now[i + 1] != was[j + 1]) std::fprintf(g_words_probe, "+ %08X %08X %u\n", now[i], now[i + 1], now[i + 2]);
            i += 3;
            j += 3;
        }
    }
    std::fflush(g_words_probe);
    g_words_last.swap(now);
}

// The file's bytes, the build fields left for Stamp. Between frames, on the
// main thread: participants first, then the span and the arena copied, then
// the save half built and the span written back over what building it wrote
// (the staging buffer, the live block's checksum word, a summary entry), so
// a take leaves the game's memory as it found it.
//
// Format 2 (the game's; `format` kFormat1 only for the self-test's file of the
// format before it): before the copy, each task's place (TaskPlace) and each
// word of .data written by its name (NameWord), read from the live span; the
// file's copy takes those values after the span is written back, so the live
// game never holds them.
}  // namespace

namespace snapshot_detail {
std::vector<unsigned char> Take(const Registry& registry, const Span& span, U arena_top, SaveHalfFn save_half,
                                U format) {
  std::vector<std::vector<unsigned char>> records(registry.size());
  for (std::size_t i = 0; i < registry.size(); ++i) {
    SnapshotWriter w(records[i]);
    registry[i].save(w);
  }
  const bool two = format == kFormat;
  HeaderExt ext{};
  TaskRec tasks[task_yield::kTasks] = {};
  std::string settings;
  std::vector<U> words, stored;
  if (two) {
    if (!span_words::g_slots_taken) Fatal("snapshot: a take before the slot census (span_words::BeforeInjects)");
    U np = kIsPortable;
    if (!IsExeHost() || !Bind_Active()) np = kNpHosted;
    else if (!Bind_TableMeasured()) np = kNpTableUnmeasured;
    for (U k = 0; k < task_yield::kTasks; ++k) tasks[k] = TaskPlace(k, arena_top, &np);
    WordPlace wp = LiveWordPlace();
    ReadTextSlots(wp);
    const U data = Img(span_words::kDataLo);
    // A word no rule names that holds an address in the message pool is
    // written raw, and logged: as a refusal it would cost a take whose
    // number happens to fall there (docs/state-by-name-participants.md
    // 10: one word, on 2,432 of cutsceneAndNue's 7,420 passes).
    U pool_raw = 0, pool_first = 0;
    for (U off = 0; off < span_words::kDataHi - span_words::kDataLo; off += 4) {
      if (Unnamed(span_words::kDataLo + off)) continue;
      U kind = 0, value = 0;
      const U w = U32(At(data + off));
      if (!NameWord(wp, off, w, &kind, &value, &np)) {
        if (wp.pool_bytes && w - wp.pool < wp.pool_bytes && !pool_raw++) pool_first = span_words::kDataLo + off;
        continue;
      }
      words.push_back((off >> 2) << 3 | kind);
      stored.push_back(value);
    }
    if (pool_raw)
      Log("quicksave   take: %u word(s) no rule names hold an address in the message pool, written raw (the first "
          "0x%08X); a portable load writes them as the take had them",
          pool_raw, pool_first);
    settings = Settings();
    ext.state_revision = kStateRevision;
    ext.portable = np == kIsPortable ? 1 : 0;
    ext.not_portable = np;
    ext.settings_fnv = FnvBytes(settings.data(), settings.size());
    ext.settings_bytes = static_cast<U>(settings.size());
    ext.tasks_bytes = sizeof tasks;
    ext.words = static_cast<U>(words.size());
    ext.table_lo = Bind_TableLo();
    BindPrint(&ext.bind_rows, &ext.bind_fnv);
    ext.image_base = ImageBase();
    ext.pointer_bytes = sizeof(void*);
  }
  const std::size_t head = sizeof(Header) + (two ? sizeof(HeaderExt) : 0);
  const U arena = ArenaCommitted(arena_top);
  std::size_t size = kSaveHalf + head + span.image.bytes + span.pool.bytes + arena;
  if (two) size += ext.tasks_bytes + ext.settings_bytes + std::size_t{ext.words} * sizeof(U);
  for (const auto& r : records) size += sizeof(RecordHead) + r.size();
  std::vector<unsigned char> file(size);

  unsigned char* p = file.data() + kSaveHalf + head;
  unsigned char* const image = p;
  std::memcpy(p, At(span.image.base), span.image.bytes);
  p += span.image.bytes;
  if (span.pool.bytes) std::memcpy(p, At(span.pool.base), span.pool.bytes);
  p += span.pool.bytes;
  if (arena) std::memcpy(p, At(arena_top - arena), arena);
  p += arena;
  if (two) {
    std::memcpy(p, tasks, sizeof tasks);
    p += sizeof tasks;
    if (!settings.empty()) std::memcpy(p, settings.data(), settings.size());
    p += settings.size();
    if (!words.empty()) std::memcpy(p, words.data(), words.size() * sizeof(U));
    p += words.size() * sizeof(U);
  }
  for (std::size_t i = 0; i < registry.size(); ++i) {
    RecordHead rh{};
    std::snprintf(rh.tag, sizeof rh.tag, "%s", registry[i].tag.c_str());
    rh.bytes = static_cast<U>(records[i].size());
    std::memcpy(p, &rh, sizeof rh);
    p += sizeof rh;
    if (!records[i].empty()) std::memcpy(p, records[i].data(), records[i].size());
    p += records[i].size();
  }

  save_half(file.data());
  WriteRange(span.image.base, image, span.image.bytes);
  // The words by their names, into the file's copy only (the span's offset
  // of .data's start is 0: the span begins at .data in both hosts).
  static_assert(span_words::kDataLo == exe_layout::kDataVa, "the span starts at .data");
  for (std::size_t i = 0; i < words.size(); ++i) std::memcpy(image + (words[i] >> 3) * 4, &stored[i], sizeof(U));

  auto* h = reinterpret_cast<Header*>(file.data() + kSaveHalf);
  std::memcpy(h->magic, kMagic, sizeof kMagic);
  h->format = format;
  h->header_bytes = static_cast<U>(head);
  if (two) std::memcpy(file.data() + kSaveHalf + sizeof(Header), &ext, sizeof ext);
  h->file_bytes = static_cast<U>(size);
  U frame;
  std::memcpy(&frame, image + (Va(&Frame_Counter) - span.image.base), 4);
  h->frame_counter = frame;
  h->span_base = span.image.base;
  h->span_bytes = span.image.bytes;
  h->pool_base = span.pool.base;
  h->pool_bytes = span.pool.bytes;
  h->arena_top = arena_top;
  h->arena_bytes = arena;
  h->rdata_fnv = Fnv(Rdata());
  h->participants = static_cast<U>(registry.size());
  return file;
}
}  // namespace snapshot_detail

namespace {
using snapshot_detail::Take;

// --- the read ----------------------------------------------------------------

Parsed Refuse(Parsed p, const std::string& why, const std::string& detail) {
    p.ok = false;
    p.answer = Answer::Refused;
    p.offer_save = p.save_whole;
    p.why = why;
    p.detail = detail;
    return p;
}

std::string Field(const char* s, std::size_t n) { return std::string(s, strnlen(s, n)); }

// The participants' records from `at` to the file's end, each matched to its
// participant and checked by it (a refusal here writes nothing); and every
// participant has one. True, or `p` refused.
bool ParseRecords(Parsed& p, const std::vector<unsigned char>& file, std::size_t at, const Registry& registry) {
    const auto refuse = [&p](const std::string& why, const std::string& detail) {
        p = Refuse(p, why, detail);
        return false;
    };
    std::vector<bool> seen(registry.size(), false);
    for (U i = 0; i < p.header.participants; ++i) {
        RecordHead rh;
        if (file.size() - at < sizeof rh) return refuse("truncated", Printf("record %u's head runs past the file", i));
        std::memcpy(&rh, file.data() + at, sizeof rh);
        at += sizeof rh;
        if (file.size() - at < rh.bytes) return refuse("truncated", Printf("record %u's bytes run past the file", i));
        const std::string tag = Field(rh.tag, sizeof rh.tag);
        std::size_t k = 0;
        while (k < registry.size() && registry[k].tag != tag) ++k;
        if (k == registry.size())
            return refuse("a record with no participant",
                              Printf("record '%s' (%u bytes) has no participant in this build: refused rather than restored in part",
                                     tag.c_str(), rh.bytes));
        if (seen[k]) return refuse("a record twice", Printf("record '%s' appears twice", tag.c_str()));
        seen[k] = true;
        if (registry[k].check) {
            SnapshotReader reader(registry[k].tag.c_str(), file.data() + at, rh.bytes);
            std::string why, detail;
            if (!registry[k].check(reader, why, detail))
                return refuse(why, Printf("record '%s': %s", tag.c_str(), detail.c_str()));
        }
        p.records.push_back({k, file.data() + at, rh.bytes});
        at += rh.bytes;
    }
    if (at != file.size())
        return refuse("trailing bytes", Printf("%u bytes after the last record", (unsigned)(file.size() - at)));
    for (std::size_t k = 0; k < registry.size(); ++k)
        if (!seen[k])
            return refuse("a participant with no record",
                              Printf("participant '%s' has no record in the file: refused rather than restored in part",
                                     registry[k].tag.c_str()));
    return true;
}

bool SameSpan(const Header& h, const Span& span) {
    return h.span_base == span.image.base && h.span_bytes == span.image.bytes && h.pool_bytes == span.pool.bytes &&
           (!span.pool.bytes || h.pool_base == span.pool.base);
}

std::string SpanText(const Header& h, const Span& span) {
    return Printf("span 0x%08X+0x%X, pool 0x%08X+0x%X; here 0x%08X+0x%X, 0x%08X+0x%X", h.span_base, h.span_bytes, h.pool_base,
                  h.pool_bytes, span.image.base, span.image.bytes, span.pool.base, span.pool.bytes);
}

// Format 1, as every build before format 2 read it: this build and process
// only, the arena written back. Another build's is refused, its save offered
// (docs/state-by-name-round.md 7: a format-1 file loads exactly in its own
// build and as its save elsewhere).
Parsed ParseFormat1(Parsed p, const std::vector<unsigned char>& file, const BuildId& build, const Span& span, U arena_top,
                    const Registry& registry) {
    const Header& h = p.header;
    if (h.header_bytes != sizeof(Header))
        return Refuse(p, "another format", Printf("snapshot format 1 with a header of %u bytes, not %u", h.header_bytes,
                                                  (unsigned)sizeof(Header)));
    if (h.file_bytes != file.size())
        return Refuse(p, "truncated", Printf("the header says %u bytes, the file has %u", h.file_bytes, (unsigned)file.size()));
    if (h.host != build.host)
        return Refuse(p, "another host", Printf("made under %s, this is %s", h.host == kHostExe ? "bof3x.exe" : "BOF3.exe",
                                                build.host == kHostExe ? "bof3x.exe" : "BOF3.exe"));
    if (std::memcmp(h.tag, build.tag, sizeof h.tag) != 0 || std::memcmp(h.dll_sha256, build.sha, sizeof h.dll_sha256) != 0)
        return Refuse(p, "another build",
                      Printf("format 1, made by %s (bof3x.dll %.12s...), this is %s (%.12s...); the save half is still a save",
                             Field(h.tag, sizeof h.tag).c_str(), h.dll_sha256, Field(build.tag, sizeof build.tag).c_str(), build.sha));
    if (h.dll_base != build.dll_base)
        return Refuse(p, "another process",
                      Printf(BOF3X_DLL_WAS ": the task stacks name its code where it was", h.dll_base,
                             build.dll_base));
    if (!SameSpan(h, span)) return Refuse(p, "another span", SpanText(h, span));
    if (h.arena_top != arena_top || h.arena_bytes > kArenaBytes)
        return Refuse(p, "another process",
                      Printf("the task stacks hung from 0x%08X (0x%X bytes), here from 0x%08X: a quicksave is this process's",
                             h.arena_top, h.arena_bytes, arena_top));
    std::size_t at = kSaveHalf + sizeof(Header);
    const std::size_t fixed = std::size_t{h.span_bytes} + h.pool_bytes + h.arena_bytes;
    if (file.size() - at < fixed) return Refuse(p, "truncated", "the span and the arena run past the file");
    p.image = file.data() + at;
    p.pool = p.image + h.span_bytes;
    p.arena = p.pool + h.pool_bytes;
    at += fixed;
    if (!ParseRecords(p, file, at, registry)) return p;
    if (!Committed(span.image.base, span.image.bytes) || (span.pool.bytes && !Committed(span.pool.base, span.pool.bytes)))
        return Refuse(p, "the span is not mapped", "a page of the span is not committed");
    p.ok = true;
    p.answer = Answer::Exact;
    return p;
}

// BOF3X_QSPORTABLE=1, the developer's switch (docs/state-by-name-sites.md 4):
// F7 takes a file it could restore exactly down the portable road instead, so
// that one build shows its resume entries equal to its stacks (the proof's
// first row, docs/state-by-name-round.md 5). Set by DoLoad alone, so the
// self-test's Parse calls never see it.
bool g_force_portable = false;

}  // namespace

namespace snapshot_detail {
// Everything a restore needs, checked before a byte is written: a refusal
// here leaves the game exactly as it was. Format 2's order: the revision, the
// host, the settings, the span, the records; then exact when the build and
// the process layout are the take's, else portable when the file is and this
// build can place every task and every named word, else refused.
Parsed Parse(const std::vector<unsigned char>& file, const BuildId& build, const Span& span, U arena_top,
             const Registry& registry) {
    Parsed p;
    if (file.size() < kSaveHalf) return Refuse(p, "not a save file", Printf("%u bytes, under a save file's 0x%X", (unsigned)file.size(), kSaveHalf));
    p.save_half = true;
    p.save_whole = SaveHalfWhole(file.data(), file.size());
    if (file.size() < kSaveHalf + sizeof(Header)) return Refuse(p, "no snapshot", "a save file with no snapshot after it");
    std::memcpy(&p.header, file.data() + kSaveHalf, sizeof(Header));
    const Header& h = p.header;
    if (std::memcmp(h.magic, kMagic, sizeof kMagic) != 0) return Refuse(p, "no snapshot", "no BOF3XQS header after the save half");
    if (h.format == kFormat1) return ParseFormat1(std::move(p), file, build, span, arena_top, registry);
    if (h.format != kFormat || h.header_bytes != sizeof(Header) + sizeof(HeaderExt))
        return Refuse(p, "another format", Printf("snapshot format %u (header %u bytes); this build reads %u (%u) and 1",
                                                  h.format, h.header_bytes, kFormat, (unsigned)(sizeof(Header) + sizeof(HeaderExt))));
    if (h.file_bytes != file.size())
        return Refuse(p, "truncated", Printf("the header says %u bytes, the file has %u", h.file_bytes, (unsigned)file.size()));
    std::memcpy(&p.ext, file.data() + kSaveHalf + sizeof(Header), sizeof(HeaderExt));
    const HeaderExt& x = p.ext;
    if (x.state_revision != kStateRevision)
        return Refuse(p, "another state revision",
                      Printf("state revision %u; this build reads %u (raised by %s) and converts none", x.state_revision,
                             kStateRevision, kRevisions[sizeof kRevisions / sizeof kRevisions[0] - 1].raised_by));
    if (h.host != build.host)
        return Refuse(p, "another host", Printf("made under %s, this is %s", h.host == kHostExe ? "bof3x.exe" : "BOF3.exe",
                                                build.host == kHostExe ? "bof3x.exe" : "BOF3.exe"));
    std::size_t at = kSaveHalf + h.header_bytes;
    const std::size_t fixed = std::size_t{h.span_bytes} + h.pool_bytes + h.arena_bytes;
    if (x.tasks_bytes != sizeof p.tasks) return Refuse(p, "another format", Printf("a TASKS record of %u bytes, not %u", x.tasks_bytes, (unsigned)sizeof p.tasks));
    const std::size_t sections = fixed + x.tasks_bytes + x.settings_bytes + std::size_t{x.words} * sizeof(U);
    if (file.size() - at < sections) return Refuse(p, "truncated", "the span, the arena, the tasks, the settings and the words run past the file");
    const unsigned char* const image = file.data() + at;
    p.pool = image + h.span_bytes;
    p.arena = p.pool + h.pool_bytes;
    at += fixed;
    std::memcpy(p.tasks, file.data() + at, sizeof p.tasks);
    at += x.tasks_bytes;
    const std::string settings(reinterpret_cast<const char*>(file.data() + at), x.settings_bytes);
    at += x.settings_bytes;
    const unsigned char* const words = file.data() + at;
    at += std::size_t{x.words} * sizeof(U);
    if (FnvBytes(settings.data(), settings.size()) != x.settings_fnv)
        return Refuse(p, "damaged", "the settings' lines do not hash to the header's fingerprint");
    {
        const std::string here = Settings();
        if (FnvBytes(here.data(), here.size()) != x.settings_fnv) {
            std::string detail;
            const std::string names = SettingsDiff(settings, here, detail);
            return Refuse(p, "other settings (" + names + ")", "taken under other settings: " + detail);
        }
    }
    if (!SameSpan(h, span)) return Refuse(p, "another span", SpanText(h, span));
    if (!ParseRecords(p, file, at, registry)) return p;
    if (!Committed(span.image.base, span.image.bytes) || (span.pool.bytes && !Committed(span.pool.base, span.pool.bytes)))
        return Refuse(p, "the span is not mapped", "a page of the span is not committed");

    // Exact, or portable, or neither.
    const bool same_build =
        std::memcmp(h.tag, build.tag, sizeof h.tag) == 0 && std::memcmp(h.dll_sha256, build.sha, sizeof h.dll_sha256) == 0;
    std::string reason, detail;
    if (!same_build) {
        reason = "another build";
        detail = Printf("made by %s (bof3x.dll %.12s...), this is %s (%.12s...)", Field(h.tag, sizeof h.tag).c_str(), h.dll_sha256,
                        Field(build.tag, sizeof build.tag).c_str(), build.sha);
    } else if (h.dll_base != build.dll_base) {
        reason = "another process";
        detail = Printf(BOF3X_DLL_WAS ": the task stacks name its code where it was", h.dll_base, build.dll_base);
    } else if (h.arena_top != arena_top || h.arena_bytes > kArenaBytes) {
        reason = "another process";
        detail = Printf("the task stacks hung from 0x%08X (0x%X bytes), here from 0x%08X", h.arena_top, h.arena_bytes, arena_top);
    } else if (x.table_lo != Bind_TableLo()) {
        reason = "another process";
        detail = Printf("the code places lay at 0x%08X, here at 0x%08X: the task stacks hold them", x.table_lo, Bind_TableLo());
    } else if (x.image_base != ImageBase()) {
        reason = "another process";
        detail = Printf("the image lay at 0x%08X, here at 0x%08X", x.image_base, ImageBase());
    }
    if (reason.empty() && g_force_portable) {   // BOF3X_QSPORTABLE (DoLoad): the developer's proof of the resume entries
        reason = "forced portable";
        detail = "BOF3X_QSPORTABLE=1: a file this build and process could restore exactly, taken the portable road";
    }
    if (reason.empty()) {
        p.answer = Answer::Exact;
    } else {
        if (!x.portable)
            return Refuse(p, reason + " (not portable)",
                          detail + Printf("; not portable: %s", NotPortableText(x.not_portable)) +
                              ((x.not_portable & 0xFF) == kNpTaskNowhere || (x.not_portable & 0xFF) == kNpTaskEntry
                                   ? Printf(" (task %u)", x.not_portable >> 8)
                                   : std::string()));
        if (!IsExeHost() || !Bind_Active() || !Bind_TableMeasured())
            return Refuse(p, reason, detail + "; this process cannot place a portable quicksave's code words (the hosted build, "
                                              "or the code places under an unmeasured top byte)");
        U rows = 0, fnv = 0;
        BindPrint(&rows, &fnv);
        if (rows != x.bind_rows || fnv != x.bind_fnv)
            return Refuse(p, reason + " (other functions bound)",
                          detail + Printf("; the file's build binds %u VAs (FNV %08X), this one %u (%08X)", x.bind_rows, x.bind_fnv, rows, fnv));
        for (U k = 0; k < task_yield::kTasks; ++k) {
            const TaskRec& t = p.tasks[k];
            if (t.kind == kTaskFree) continue;
            if (t.kind == kTaskCreated) {
                if (!Bind_Ours(t.name))
                    return Refuse(p, reason + " (a task this build cannot start)",
                                  detail + Printf("; task %u's entry 0x%06X has no function of ours here", k, t.name));
                continue;
            }
            const task_yield::Site* site = t.kind == kTaskSite ? task_yield::FindSite(t.name) : nullptr;
            if (!site)
                return Refuse(p, reason + " (a task at an unknown place)",
                              detail + Printf("; task %u stands at site %u, which this build does not list (kind %u)", k, t.name, t.kind));
            if (t.bytes != site->bytes)
                return Refuse(p, reason + " (a task at an unknown place)",
                              detail + Printf("; task %u's site %u (%s) holds %u bytes of locals, this build's %u", k, t.name,
                                              site->name, t.bytes, site->bytes));
            // A site whose locals name more places (task_yield.h FRAMES, site
            // 27's frame list): a list this build cannot resume from is the
            // same refusal, here and not a Fatal in the resume entry.
            const char* why = "";
            if (site->check && !site->check(t.locals, t.bytes, &why))
                return Refuse(p, reason + " (a task at an unknown place)",
                              detail + Printf("; task %u's site %u (%s): %s", k, t.name, site->name, why));
        }
        p.answer = Answer::Portable;
    }

    // The named words placed for this process, into a copy of the span.
    p.placed.assign(image, image + h.span_bytes);
    const WordPlace wp = LiveWordPlace();
    const bool portable = p.answer == Answer::Portable;
    const U data = Img(span_words::kDataLo);
    for (U i = 0; i < x.words; ++i) {
        const U e = U32(words + std::size_t{i} * sizeof(U));
        const U off = (e >> 3) * 4, kind = e & 7;
        if (off + 4 > span_words::kDataHi - span_words::kDataLo || off + 4 > h.span_bytes || Unnamed(span_words::kDataLo + off))
            return Refuse(p, "damaged", Printf("WORDS entry %u names offset 0x%X, outside the words a take names", i, off));
        U w = 0;
        std::string why;
        U place_kind = kind, file_value = U32(p.placed.data() + off), live_value = U32(At(data + off)), delta = 0;
        if (kind == kWordTextCopy) {   // placed from the slot it points into: the file's slot at an exact load, the process's at a portable one
            const U slot = file_value & 0xFFFFFFu;
            delta = file_value >> 24;
            if (!span_words::IsSlot(slot) || slot + 4 > h.span_bytes)
                return Refuse(p, "damaged", Printf("WORDS entry %u copies offset 0x%X, which is no slot of Capcom's", i, slot));
            // Only where a copy may be: a text word, or a kind-0xF effect
            // object's cursor field as the file holds the record. A file of a
            // build that named copies by value anywhere (B1b, d8c9917f and
            // e15d1f3a) is refused here rather than its word renamed.
            const U va = span_words::kDataLo + off, record = span_words::LineCursorRecord(va);
            const bool place = span_words::IsTextWord(va) ||
                               (record && record + span_words::kEffectStride <= span_words::kDataLo + h.span_bytes &&
                                LineCursorField(va, image + (record - span_words::kDataLo)) &&
                                span_words::IsLineText(span_words::kDataLo + slot));
            if (!place)
                return Refuse(p, reason.empty() ? std::string("a word this process cannot place") : reason + " (a word this build cannot place)",
                              (detail.empty() ? std::string() : detail + "; ") +
                                  Printf("the file names the word at 0x%08X as a copy of a slot's text, and that word holds none", va));
            place_kind = kWordText;
            file_value = U32(image + slot);
            live_value = U32(At(data + slot));
        }
        const auto cannot = [&](const std::string& what) {
            return Refuse(p, reason.empty() ? std::string("a word this process cannot place") : reason + " (a word this build cannot place)",
                          (detail.empty() ? std::string() : detail + "; ") + Printf("the word at 0x%08X: ", span_words::kDataLo + off) + what);
        };
        // A code word is named by where it is. A file naming one at another
        // word is a build's that named them by value anywhere (before
        // 2026-11-26), or damaged: refused, not renamed. A place named by its
        // value is placed only where that is the identity: under the take's
        // own top byte.
        if (kind == kWordCode && !CodeWordPlace(span_words::kDataLo + off))
            return cannot("the file names it as a code word, and no code word is kept there");
        if (kind == kWordCodeValue && x.table_lo >> 24 != Bind_TableLo() >> 24)
            return cannot(Printf("it held the value of a code place (0x%06X) at a word that is no code word's, under the top byte "
                                 "0x%02X; this process's is 0x%02X, where the same value may be a number",
                                 file_value, x.table_lo >> 24, Bind_TableLo() >> 24));
        if (!PlaceWord(wp, place_kind, file_value, live_value, portable, &w, why)) return cannot(why);
        if (kind == kWordTextCopy) {
            if (portable && delta > TextExtent(w))
                return cannot(Printf("it lay 0x%X bytes into a slot's text, and the text here is 0x%X bytes", delta, TextExtent(w)));
            w += delta;
        }
        std::memcpy(p.placed.data() + off, &w, sizeof w);
    }
    p.image = p.placed.data();
    p.ok = true;
    return p;
}
}  // namespace snapshot_detail

namespace {
using snapshot_detail::Parse;

// --- the restore -------------------------------------------------------------

// A portable load's tasks (docs/state-by-name-round.md 3.3; task_yield.h):
// for each task not free, a fresh first frame on its slice under this
// process's Task_StackTop, made by Task_Create itself, entered at the code
// place of the VA its entry named (a task created and not yet run) or at its
// site's resume entry; then the record's state put back as the file has it
// (Task_Create makes it runnable; the sleep word it leaves alone), so a task
// that slept n frames wakes in n. The yield entries become the file's, which
// a resume entry reads. Nothing of the file's arena is read.
void PlaceTasks(const Parsed& p) {
    for (U k = 0; k < task_yield::kTasks; ++k) {
        task_yield::g_entries[k] = task_yield::Entry{};
        const TaskRec& t = p.tasks[k];
        if (t.kind == kTaskFree) continue;
        void* entry = nullptr;
        if (t.kind == kTaskCreated) {
            entry = CodeTarget(::bof3::Code(t.name));
        } else {
            const task_yield::Site* site = task_yield::FindSite(t.name);
            if (t.kind != kTaskSite || !site) Fatal("snapshot: task %u stands at site %u (kind %u), checked before the restore began", k, t.name, t.kind);
            entry = reinterpret_cast<void*>(site->resume);
        }
        unsigned char* rec = TaskRecord(k);
        const std::uint16_t state = U16(rec + task_sched::kState);
        ::Task_Create(static_cast<int>(k), entry);   // which clears the slot's entry (task_yield.h item 2)
        std::memcpy(rec + task_sched::kState, &state, sizeof state);
        if (t.kind == kTaskSite) {   // so the site's entry is written after it, for the resume entry to read
            task_yield::g_entries[k].site = t.name;
            task_yield::g_entries[k].bytes = t.bytes;
            std::memcpy(task_yield::g_entries[k].locals, t.locals, t.bytes);
        }
    }
}

bool g_restoring = false;   // DoLoad's: the running game is changed from here on, so a load can no longer be refused

// A parsed file into the process: the span (the keep list's live bytes put
// back over it), every participant in the file's order, and the tasks LAST -
// on a stack of its own (OnOwnStack), so nothing after it writes into the
// slices it has just written. Exact: the task arena as the file has it (it
// must be ready, ArenaReady - the caller's check, so a refusal there still
// leaves everything untouched) and the yield entries the file's. Portable:
}  // namespace

namespace snapshot_detail {
// Task_StackTop kept as the process has it (the text slots of ours are
// already the process's in `placed`: PlaceWord), then PlaceTasks.
void Restore(const Parsed& p, const Registry& registry) {
    const Header& h = p.header;
    const bool portable = p.answer == Answer::Portable;
    if (p.answer == Answer::Refused) Fatal("snapshot: a refused file handed to the restore");
    std::vector<std::vector<unsigned char>> live(kKeptCount);   // the room first: a refusal here has changed nothing (D451)
    for (std::size_t i = 0; i < kKeptCount; ++i) live[i].reserve(kKept[i].bytes);
    g_restoring = true;
    for (const Parsed::Rec& r : p.records)   // the live process's resources let go while its words still name them
        if (registry[r.participant].discard) registry[r.participant].discard();
    for (std::size_t i = 0; i < kKeptCount; ++i)
        live[i].assign(At(Img(kKept[i].at)), At(Img(kKept[i].at) + kKept[i].bytes));
    const U stack_top = Task_StackTop;
    WriteRange(h.span_base, p.image, h.span_bytes);
    if (h.pool_bytes) WriteRange(h.pool_base, p.pool, h.pool_bytes);
    for (std::size_t i = 0; i < kKeptCount; ++i) WriteRange(Img(kKept[i].at), live[i].data(), kKept[i].bytes);
    if (portable) WriteRange(Img(Task_StackTop_addr), reinterpret_cast<const unsigned char*>(&stack_top), sizeof stack_top);
    for (const Parsed::Rec& r : p.records) {
        const Participant& who = registry[r.participant];
        SnapshotReader reader(who.tag.c_str(), r.data, r.bytes);
        who.restore(reader);
        if (reader.Left() != 0)
            Fatal("snapshot: participant '%s' restored from %u of its record's %u bytes: a partial restore", who.tag.c_str(),
                  r.bytes - static_cast<U>(reader.Left()), r.bytes);
    }
    if (portable) {
        PlaceTasks(p);
        return;
    }
    if (h.arena_bytes) std::memcpy(At(h.arena_top - h.arena_bytes), p.arena, h.arena_bytes);
    for (U k = 0; k < task_yield::kTasks; ++k) {
        task_yield::Entry e{};
        const TaskRec& t = p.tasks[k];   // all free in a format-1 file: no entries
        if (t.kind == kTaskSite) {
            e.site = t.name;
            e.bytes = t.bytes;
            std::memcpy(e.locals, t.locals, t.bytes <= task_yield::kLocalsMax ? t.bytes : task_yield::kLocalsMax);
        }
        task_yield::g_entries[k] = e;
    }
    // The stacks are the file's now and the frame marks are not (they are in
    // no file): no frame list is recorded until Field_Task's loop marks its
    // next pass (task_yield.h FRAMES).
    task_yield::FramesUnknown();
}
}  // namespace snapshot_detail

namespace {
using snapshot_detail::Restore;

// --- the files ---------------------------------------------------------------
//
// Through the standard library and os/file_move.h. A folder is a
// std::filesystem::path: the game's is the empty one (the current folder,
// where the quicksaves always were), the self-test's a temporary folder.

namespace fs = std::filesystem;

fs::path SlotPath(const fs::path& dir, unsigned slot) {
    char name[32];
    std::snprintf(name, sizeof name, "BISLPS%02X.DAT", slot);
    return dir / name;
}
std::string SlotName(unsigned slot) { return Printf("BISLPS%02X.DAT", slot); }

// A path for a log line, as UTF-8.
std::string PathText(const fs::path& path) {
    try {
        const std::u8string u = path.u8string();
        return std::string(u.begin(), u.end());
    } catch (...) {
        return "(a name that does not convert)";
    }
}

bool Exists(const fs::path& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

// The rename of one slot, the rotation's step: the target must not be there
// (os::MoveFileKeep). The self-test hands one of its own, to make a step fail.
os::MoveResult SystemMove(const fs::path& from, const fs::path& to) { return os::MoveFileKeep(from, to); }

// F6's history (the owner, 2026-10-17): 1F deleted, then 1E -> 1F down to
// 10 -> 11, renames only, top down; a gap is passed over, so every file
// moves up one. A failure stops the rotation where it is: every file still
// present under some name, nothing half-moved. A rename never replaces: a
// file at the target (one made there since the step above moved it) stops
// the rotation, never lost.
//
// A slot file of zero bytes is no quicksave - none is ever written so:
// WriteNewest writes the temporary file whole and renames it - and it is what
// a crash inside os::MoveFileKeep's third way leaves at a step's target (its
// exclusive create done, the rename over it not; os/file_move.h). The seam
// refuses such a file as it refuses any file at a target (its own rule:
// "an empty file at the target is a file"); the rotation, which knows what a
// slot holds, removes it as a gap when its step comes, so it is neither moved
// up the history as an empty slot nor in the way of a later step (D431's
// open item, docs/linux-round.md "B2c as run").
bool EmptySlotFile(const fs::path& path) {
    std::error_code ec;
    return fs::is_regular_file(path, ec) && fs::file_size(path, ec) == 0 && !ec;
}

bool Rotate(const fs::path& dir, std::string& why, MoveFn move = &SystemMove) {
    const fs::path top = SlotPath(dir, kLastSlot);
    std::error_code ec;
    if (Exists(top) && !fs::remove(top, ec)) {
        why = Printf("%s could not be deleted (error %d)", SlotName(kLastSlot).c_str(), ec.value());
        return false;
    }
    for (unsigned slot = kLastSlot - 1; slot + 1 > kFirstSlot; --slot) {
        const fs::path from = SlotPath(dir, slot);
        if (!Exists(from)) continue;
        if (EmptySlotFile(from)) {
            if (!fs::remove(from, ec)) {
                why = Printf("%s is empty and could not be deleted (error %d)", SlotName(slot).c_str(), ec.value());
                return false;
            }
            Log("quicksave   %s was empty (no quicksave is; a crash in a rotation's rename leaves one): removed, a gap",
                SlotName(slot).c_str());
            continue;
        }
        const os::MoveResult moved = move(from, SlotPath(dir, slot + 1));
        if (moved != os::MoveResult::Moved) {
            why = Printf("%s could not be renamed to %s (%s, error %lu)", SlotName(slot).c_str(), SlotName(slot + 1).c_str(),
                         moved == os::MoveResult::TargetExists ? "the target is there" : "refused",
                         static_cast<unsigned long>(bof3::os::LastError()));
            return false;
        }
    }
    return true;
}

bool WriteAll(const fs::path& path, const std::vector<unsigned char>& bytes, std::string& why) {
    os::ScopedOutFile f(os::OutCreate(path));
    if (!f) {
        why = Printf("cannot create %s (error %lu)", PathText(path).c_str(), static_cast<unsigned long>(bof3::os::LastError()));
        return false;
    }
    bool ok = os::OutWrite(f.get(), bytes.data(), bytes.size());
    // On the disk before the rename makes it the newest: a power cut after the
    // rename must not leave a slot of zeros (the review of PR #95).
    if (ok) ok = os::OutFlush(f.get());
    const unsigned long error = bof3::os::LastError();
    f.reset();
    if (!ok) {
        std::error_code ec;
        fs::remove(path, ec);
        // 0: the system took a part of the bytes and reported no error
        // (os/out_file.h), so there is no number to quote.
        why = error ? Printf("writing %s failed, %u bytes (error %lu)", PathText(path).c_str(), (unsigned)bytes.size(), error)
                    : Printf("writing %s failed, %u bytes (a short write, no error number)", PathText(path).c_str(),
                             (unsigned)bytes.size());
        return false;
    }
    return true;
}

// The newest quicksave: written whole under a temporary name first, so a
// failed write rotates nothing; then the rotation; then the rename to 10.
bool WriteNewest(const fs::path& dir, const std::vector<unsigned char>& bytes, std::string& why, MoveFn move = &SystemMove) {
    const fs::path tmp = dir / "BISLPS10.TMP";
    if (!WriteAll(tmp, bytes, why)) return false;
    if (!Rotate(dir, why, move)) {
        std::error_code ec;
        fs::remove(tmp, ec);
        return false;
    }
    if (os::MoveFileReplace(tmp, SlotPath(dir, kFirstSlot)) != os::MoveResult::Moved) {
        why = Printf("BISLPS10.TMP could not be renamed to %s (error %lu); the history moved up a slot", SlotName(kFirstSlot).c_str(),
                     static_cast<unsigned long>(bof3::os::LastError()));
        return false;
    }
    return true;
}

bool ReadSlot(const fs::path& dir, unsigned slot, std::vector<unsigned char>& bytes, std::string& why) {
    const fs::path path = SlotPath(dir, slot);
    std::error_code ec;
    const std::uintmax_t size = fs::file_size(path, ec);
    if (ec) {
        why = ec == std::errc::no_such_file_or_directory ? Printf("no quicksave in slot %X (%s)", slot, SlotName(slot).c_str())
                                                         : Printf("cannot open %s (error %d)", SlotName(slot).c_str(), ec.value());
        return false;
    }
    if (size > kMaxFile) {
        why = Printf("%s is larger than any quicksave", SlotName(slot).c_str());
        return false;
    }
    bytes.resize(static_cast<std::size_t>(size));
    // The stream opens through the C library, whose failure is in errno; the
    // system's last error is not the stream's to set. 0 if it left none.
    errno = 0;
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        const int error = errno;
        why = error ? Printf("cannot open %s (errno %d)", SlotName(slot).c_str(), error)
                    : Printf("cannot open %s (no error number)", SlotName(slot).c_str());
        return false;
    }
    std::size_t got = 0;
    if (!bytes.empty()) {
        f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        got = static_cast<std::size_t>(f.gcount());
    }
    if (got != bytes.size()) {
        why = Printf("reading %s failed (%u of %u bytes)", SlotName(slot).c_str(), (unsigned)got, (unsigned)bytes.size());
        return false;
    }
    return true;
}

// A stack of its own (os/own_stack.h; on Windows a fiber of the calling
// thread, as the renderer's RunOnFiber and the MP3 decoder's DecodeFrame
// have, for the same reason): Snapshot_Pending runs in WinMain's
// loop, about 0x3E00 bytes above slice 0 of the task arena
// (docs/quicksave-census.md 2.1), and the take, the restore, the file layer,
// the DLL's hash and every participant's Save and Restore (DirectSound,
// Direct3D) are kept off that stack - a take must copy slice 0 as the tasks
// left it, and a restore must not overwrite it after. The x87 control word is
// carried over: the game's (SetX87), not the new stack's default. A thread
// made a fiber for the run is given back as it came (the renderer converts
// the main thread itself later). Measured for R7 (2026-11-18): no
// participant calls the renderer's present, set-up or frame save, so no run
// of the render stack nests inside this one; the seam would let it.
os::OwnStack g_own_stack{{256 * 1024, 1024 * 1024, true, true}};

void RunJob(void* job) { (*static_cast<const std::function<void()>*>(job))(); }

void OnOwnStack(const std::function<void()>& job) {
    const os::OwnStackResult r = g_own_stack.Run(&RunJob, const_cast<std::function<void()>*>(&job));
    if (r != os::OwnStackResult::Done) Fatal("snapshot: %s (%lu)", os::OwnStackFailure(r), static_cast<unsigned long>(bof3::os::LastError()));
}

// --- the keys ------------------------------------------------------------------

enum class Request { None, Take, Load };
volatile Request g_request = Request::None;
unsigned g_request_slot = kFirstSlot;
// The line a take or load shows. Overlay_Text, a word of the game, names it:
// the room of ours when based (docs/based-image-design.md 5.1;
// docs/based-image-census.md 11.5).
BOF3_IN_WINDOW(char[128], g_overlay);
SnapshotLoadResult g_last_load;   // the last load's answer (Snapshot_LastLoad)

void Show(const std::string& text) {
    std::snprintf(g_overlay, sizeof g_overlay, "%s", text.c_str());
    Overlay_Text = g_overlay;
    Overlay_Frames = kOverlayFrames;
}

// The toolchain's FILE* slots (File_Slots): all empty between frames, as
// every reader closes in its call, or the take is refused (a file open across
// a restore would be another process's handle).
bool FilesClosed() {
    for (U i = 0; i < File_Slots_count; ++i)
        if (File_Slots[i] != nullptr) return false;
    return true;
}

// The overlay's line for a refusal of memory: no allocation of its own.
void ShowRefused(const char* text) {
    std::snprintf(g_overlay, sizeof g_overlay, "%s", text);
    Overlay_Text = g_overlay;
    Overlay_Frames = kOverlayFrames;
}

// On the own stack (Snapshot_Pending).
void TakeMade() {
    if (!FilesClosed()) {
        Log("quicksave   F6 at Frame_Counter %u refused: a file is open in File_Slots (0x%08X) between frames",
            static_cast<U>(Frame_Counter), File_Slots_addr);
        Show("Quicksave refused: a file is open");
        return;
    }
    const Span span = CurrentSpan();
    const U top = static_cast<U>(Task_StackTop);
    // Every task not free stands inside the arena the take copies: an exact
    // load puts back only those bytes, and a frame outside them would be run
    // on whatever the loading process has there.
    const U arena = ArenaCommitted(top);
    for (U k = 0; k < task_yield::kTasks; ++k) {
        const unsigned char* rec = TaskRecord(k);
        if (U16(rec + task_sched::kState) == 0) continue;
        const U sp = U32(rec + task_sched::kSavedEsp);
        if (sp >= top - arena && sp < top) continue;
        Log("quicksave   F6 at Frame_Counter %u refused: task %u's saved sp 0x%08X lies outside the committed task arena "
            "0x%08X-0x%X",
            static_cast<U>(Frame_Counter), k, sp, top, arena);
        Show("Quicksave refused: the task stacks");
        return;
    }
    memory_refused::Test("take");
    std::vector<unsigned char> file = Take(g_registry, span, top, &GameSaveHalf);
    const auto* h = reinterpret_cast<const Header*>(file.data() + kSaveHalf);
    std::string why;
    Stamp(file, EnsureBuild());
    if (!WriteNewest(fs::path(), file, why)) {
        Log("quicksave   F6 at Frame_Counter %u refused: %s", h->frame_counter, why.c_str());
        Show("Quicksave refused: " + why);
        return;
    }
    HeaderExt x;
    std::memcpy(&x, file.data() + kSaveHalf + sizeof(Header), sizeof x);
    Log("quicksave   F6 at Frame_Counter %u: BISLPS10.DAT, %u bytes (save half 0x%X, span 0x%08X+0x%X, pool 0x%08X+0x%X, "
        "task arena 0x%08X-0x%X, %u participants; .rdata fnv %08X); format %u, state revision %u, %u words by their names, "
        "settings %08X, %s%s",
        h->frame_counter, h->file_bytes, kSaveHalf, h->span_base, h->span_bytes, h->pool_base, h->pool_bytes, h->arena_top,
        h->arena_bytes, h->participants, h->rdata_fnv, h->format, x.state_revision, x.words, x.settings_fnv,
        x.portable ? "portable" : "not portable: ", x.portable ? "" : Printf("%s (task %u)", NotPortableText(x.not_portable), x.not_portable >> 8).c_str());
    Show("Quicksave OK");
}

// A take that is refused memory (known-defects D451) writes no file, or a
// temporary one that WriteNewest had not yet given a slot's name.
void DoTake() {
    try {
        TakeMade();
    } catch (const std::bad_alloc&) {
        Log("quicksave   F6 at Frame_Counter %u refused: the system has no free memory", static_cast<U>(Frame_Counter));
        ShowRefused("Quicksave refused: no free memory");
    }
}

// On the own stack; the arena already probed on the main thread's.
void LoadMade(unsigned slot) {
    std::vector<unsigned char> file;
    std::string why;
    const BuildId& build = EnsureBuild();
    g_last_load = SnapshotLoadResult{};
    g_last_load.slot = slot;
    if (Achievements_RankedLocked()) {   // DIV-0255: a quickload ends ranked play, and the player asked for the lock
        Log("quicksave   F7 refused: ranked play is protected (BOF3X_RANKED=1)");
        Show("Quickload refused: ranked play");
        g_last_load.answer = SnapshotAnswer::Refused;
        g_last_load.why = "ranked play";
        return;
    }
    if (!ReadSlot(fs::path(), slot, file, why)) {
        Log("quicksave   F7 refused: %s", why.c_str());
        Show("Quickload refused: " + why);
        g_last_load.answer = SnapshotAnswer::Refused;
        g_last_load.why = why;
        return;
    }
    const U top = static_cast<U>(Task_StackTop);
    {
        char v[4] = {};
        g_force_portable = bof3::os::GetEnv("BOF3X_QSPORTABLE", v, sizeof v) == 1 && v[0] == '1';
    }
    const Parsed p = Parse(file, build, CurrentSpan(), top, g_registry);
    g_force_portable = false;
    if (!p.ok) {
        Log("quicksave   F7 %s refused: %s - %s%s", SlotName(slot).c_str(), p.why.c_str(), p.detail.c_str(),
            p.offer_save ? " (the save half is whole: it can be loaded as a save)" : " (no whole save half)");
        Show("Quickload refused: " + p.why);
        g_last_load.answer = p.offer_save ? SnapshotAnswer::RefusedSaveOffered : SnapshotAnswer::Refused;
        g_last_load.why = p.why;
        g_last_load.detail = p.detail;
        return;
    }
    memory_refused::Test("load");
    const bool portable = p.answer == Answer::Portable;
    if (!portable && !Committed(top - p.header.arena_bytes, p.header.arena_bytes)) {
        Log("quicksave   F7 %s refused: the task arena 0x%08X-0x%X is not committed", SlotName(slot).c_str(), top,
            p.header.arena_bytes);
        Show("Quickload refused: the task stacks");
        g_last_load.answer = p.save_whole ? SnapshotAnswer::RefusedSaveOffered : SnapshotAnswer::Refused;
        g_last_load.why = "the task stacks";
        return;
    }
    // .rdata is another build's at a portable load (one pointer into our
    // module, the import slots' places): compared only at an exact one.
    const U rdata = Fnv(Rdata());
    if (!portable && rdata != p.header.rdata_fnv)
        Log("quicksave   F7 %s: .rdata fnv %08X now, %08X at the take - written in play, and not copied (the census's "
            "premise for leaving it out does not hold)",
            SlotName(slot).c_str(), rdata, p.header.rdata_fnv);
    const U from = Frame_Counter;
    Restore(p, g_registry);
    if (portable) {
        std::string places;
        for (U k = 0; k < task_yield::kTasks; ++k) {
            const TaskRec& t = p.tasks[k];
            places += Printf("%s%u %s", k ? ", " : "", k,
                             t.kind == kTaskFree      ? "free"
                             : t.kind == kTaskCreated ? Printf("new at 0x%06X", t.name).c_str()
                                                      : Printf("site %u", t.name).c_str());
        }
        Log("quicksave   F7 %s restored PORTABLE at Frame_Counter %u: back to Frame_Counter %u (%u bytes; %u participants; "
            "%u words by their names; taken by %s, %u-bit; tasks %s)",
            SlotName(slot).c_str(), from, p.header.frame_counter, p.header.file_bytes, p.header.participants, p.ext.words,
            Field(p.header.tag, sizeof p.header.tag).c_str(), p.ext.pointer_bytes * 8, places.c_str());
    } else {
        Log("quicksave   F7 %s restored at Frame_Counter %u: back to Frame_Counter %u (%u bytes; format %u; %u participants; "
            ".rdata %s)",
            SlotName(slot).c_str(), from, p.header.frame_counter, p.header.file_bytes, p.header.format, p.header.participants,
            rdata == p.header.rdata_fnv ? "unchanged" : "CHANGED");
    }
    g_last_load.answer = portable ? SnapshotAnswer::Portable : SnapshotAnswer::Exact;
    Achievements_Quickloaded();   // IDEAS I76: a save state - the session's unlocks are Casual from here
    Show("Quickload");   // after the span: Overlay_Text is in it
}

// A load that is refused memory (D451) before the restore begins changes
// nothing; after that the game is half the file's, and it stops.
void DoLoad(unsigned slot) {
    g_restoring = false;
    try {
        LoadMade(slot);
    } catch (const std::bad_alloc&) {
        if (g_restoring)
            Fatal("The computer has no free memory, and the quickload could not be completed. Close other programs, start the "
                  "game again and load your quicksave.");
        g_force_portable = false;
        g_last_load = SnapshotLoadResult{};
        g_last_load.slot = slot;
        g_last_load.answer = SnapshotAnswer::Refused;
        g_last_load.why = "no memory";   // short enough to need none
        Log("quicksave   F7 refused: the system has no free memory");
        ShowRefused("Quickload refused: no free memory");
    }
}

// --- ST: our statics that are game state -------------------------------------
//
// docs/quicksave-census.md 3 ("ST"): the statics of ours that hold game state
// outside the span and belong to neither audio nor graphics. Rand's seed
// (crt_rest, MSVC's holdrand: ours since crt-rest 2.1), DIV-0062's free ring
// (DrawPool_Grow's free_list; the items and DrawItemPool_Top are in the
// span), DIV-0007's relocated system message pool (MsgPool_Relocate's
// buffer, under a language overlay), and DIV-0133/0134's "the release's
// words stand" flag, with sigma's table rebuilt from the restored Config
// words. A byte copy each, in fixed-width words; every way the record can
// differ from this process's is refused by StCheck before the span is
// written (another version, the ring's size, the language's pool), so
// StRestore's Fatals are not reached by a record that passed.
void StSave(SnapshotWriter& w) {
    w.Put(kStVersion);
    w.Put(*crt_rest::RandSeedCell());
    const U ring = draw_pool::Count();
    w.Put(ring);
    w.Put(draw_pool::Free(), ring * sizeof(unsigned short));
    std::uint32_t pool_bytes = 0;
    const std::uint8_t* pool = MsgPool_Moved(&pool_bytes);
    w.Put(pool_bytes);
    if (pool_bytes) w.Put(pool, pool_bytes);
    const unsigned char release_words = bof3x::input::sigma::RecipeTranslating() ? 1 : 0;
    w.Put(release_words);
}

// Checked before a byte of the span is written: every condition StRestore
// fails on is a refusal here, so a record that passes reaches none of its
// Fatals (docs/state-by-name-participants.md 3). Another version; a record it
// cannot walk to its end ("damaged"); the draw-item ring of another size,
// which is a setting (BOF3X_ORIGINAL=DrawPool keeps the original's 1,024:
// draw_pool.cpp) that format 2's fingerprint catches first but a format-1
// file of this build does not. And the language: the message pool is moved
// (DIV-0007) under any language overlay and not under the original Chinese,
// and the language is the start's (BOF3X_LANG), not the build's, so a
// quicksave taken in one and loaded in the other passes the build check. One
// translation into another is let through: both pools are 0x8000 bytes, and
// the take's text stands until the game reloads its own (IDEAS I47 reviews
// that). The record is fixed-width words and u16s: the same at both widths
// and on both systems.
bool StCheck(SnapshotReader& r, std::string& why, std::string& detail) {
    const auto damaged = [&](const char* what) {
        why = "damaged";
        detail = std::string("ST's record: ") + what;
        return false;
    };
    if (r.Left() < sizeof(U)) return damaged("no version word");
    const U version = r.Get<U>();
    if (version != kStVersion) {
        why = "another state record";
        detail = Printf("ST's record is version %u; this build reads %u only", version, kStVersion);
        return false;
    }
    if (r.Left() < 2 * sizeof(U)) return damaged("the seed and the ring's count run past the record");
    r.Get<std::uint32_t>();
    const U ring = r.Get<U>();
    if (ring != draw_pool::Count()) {
        why = "other settings (DrawPool)";
        detail = Printf("ST's draw-item ring has %u entries, this process %u (BOF3X_ORIGINAL=DrawPool keeps the original's)", ring,
                        draw_pool::Count());
        return false;
    }
    if (r.Left() < std::size_t{ring} * sizeof(unsigned short) + sizeof(std::uint32_t)) return damaged("the ring runs past the record");
    r.Skip(std::size_t{ring} * sizeof(unsigned short));
    const std::uint32_t pool_bytes = r.Get<std::uint32_t>();
    std::uint32_t now_bytes = 0;
    MsgPool_Moved(&now_bytes);
    if ((pool_bytes != 0) != (now_bytes != 0)) {
        why = "another language";
        detail = pool_bytes ? "taken under a translation (BOF3X_LANG), this game runs the original Chinese text"
                            : "taken under the original Chinese text, this game runs a translation (BOF3X_LANG)";
        return false;
    }
    if (pool_bytes != now_bytes) {
        why = "another language";
        detail = Printf("the take's message pool is %u bytes, this process's %u", pool_bytes, now_bytes);
        return false;
    }
    if (r.Left() != std::size_t{pool_bytes} + 1) return damaged("the message pool and the flag are not the rest of the record");
    return true;
}

void StRestore(SnapshotReader& r) {
    if (r.Get<U>() != kStVersion) Fatal("snapshot: ST's record is another version, past StCheck");
    *crt_rest::RandSeedCell() = r.Get<std::uint32_t>();
    const U ring = r.Get<U>();
    if (ring != draw_pool::Count()) Fatal("snapshot: ST's draw-pool ring has %u entries, this process %u", ring, draw_pool::Count());
    r.Get(draw_pool::Free(), ring * sizeof(unsigned short));
    std::uint32_t now_bytes = 0;
    std::uint8_t* pool = MsgPool_Moved(&now_bytes);
    const std::uint32_t pool_bytes = r.Get<std::uint32_t>();
    if (pool_bytes != now_bytes) Fatal("snapshot: ST's message pool is %u bytes, this process's %u", pool_bytes, now_bytes);
    if (pool_bytes) r.Get(pool, pool_bytes);
    bof3x::input::sigma::SnapshotRestored(r.Get<unsigned char>() != 0);
}

}  // namespace

namespace snapshot_detail {

U SliceBytes() {
  return kSlice;
}
U ArenaBytes() {
  return kArenaBytes;
}
U PageBytes() {
  return kPage;
}
U DrawPoolCount() {
  return draw_pool::Count();
}
unsigned char* At(U va) {
  return ::bof3::At(va);
}
Span CurrentSpan() {
  return ::bof3::CurrentSpan();
}
void WriteRange(U base, const unsigned char* from, U bytes) {
  ::bof3::WriteRange(base, from, bytes);
}
bool ArenaReady(U top, U bytes) {
  return ::bof3::ArenaReady(top, bytes);
}
U FnvBytes(const void* data, std::size_t n, U h) {
  return ::bof3::FnvBytes(data, n, h);
}
bool Unnamed(U va) {
  return ::bof3::Unnamed(va);
}
bool CodeWordPlace(U va) {
  return ::bof3::CodeWordPlace(va);
}
std::uint16_t U16(const unsigned char* p) {
  return ::bof3::U16(p);
}
U U32(const unsigned char* p) {
  return ::bof3::U32(p);
}
std::string SlotName(unsigned slot) {
  return ::bof3::SlotName(slot);
}
std::filesystem::path SlotPath(const std::filesystem::path& dir, unsigned slot) {
  return ::bof3::SlotPath(dir, slot);
}
std::string PathText(const std::filesystem::path& path) {
  return ::bof3::PathText(path);
}
bool Exists(const std::filesystem::path& path) {
  return ::bof3::Exists(path);
}
bool EmptySlotFile(const std::filesystem::path& path) {
  return ::bof3::EmptySlotFile(path);
}
bool WriteAll(const std::filesystem::path& path, const std::vector<unsigned char>& bytes, std::string& why) {
  return ::bof3::WriteAll(path, bytes, why);
}
bool WriteNewest(const std::filesystem::path& dir, const std::vector<unsigned char>& bytes, std::string& why,
                 MoveFn move) {
  return ::bof3::WriteNewest(dir, bytes, why, move ? move : &SystemMove);
}
bool ReadSlot(const std::filesystem::path& dir, unsigned slot, std::vector<unsigned char>& bytes, std::string& why) {
  return ::bof3::ReadSlot(dir, slot, bytes, why);
}
void OnOwnStack(const std::function<void()>& job) {
  ::bof3::OnOwnStack(job);
}
void StSave(SnapshotWriter& w) {
  ::bof3::StSave(w);
}
bool StCheck(SnapshotReader& r, std::string& why, std::string& detail) {
  return ::bof3::StCheck(r, why, detail);
}

#if defined(BOF3X_BASED)
using StandInBytes = std::vector<unsigned char, ArenaAllocator<unsigned char>>;
#else
using StandInBytes = std::vector<unsigned char>;
#endif

StandInArena MakeStandInArena() {
  auto arena_block = std::make_shared<StandInBytes>(kArenaBytes + kPage);
  const U base = ::bof3::Va(arena_block->data());
  const U top = (base + kArenaBytes + kPage - 1) & ~(kPage - 1);
  if (top - kArenaBytes < base) Fatal("snapshot self-test: the stand-in arena does not fit");
  return StandInArena{top, ::bof3::At(top - kArenaBytes), std::move(arena_block)};
}

void ZeroTaskRecords() {
  unsigned char zero[task_sched::kTasks * task_sched::kRecordSize] = {};
  ::bof3::WriteRange(Img(bof3::addr::Task_Records), zero, sizeof zero);
}

void CreateTaskAt(unsigned slot, U entry_va) {
  if (slot >= task_sched::kTasks) Fatal("snapshot self-test: task slot %u out of range", slot);
  ::Task_Create(slot, CodeTarget(::bof3::Code(entry_va)));
}

void SetTaskSleeping(unsigned slot, std::uint16_t frames, U top, U stack_delta) {
  unsigned char* rec = TaskRecord(slot);
  const std::uint16_t sleeping = task_sched::kSleeping;
  const U sp = FirstFrame(top, slot) - stack_delta;
  std::memcpy(rec + task_sched::kState, &sleeping, 2);
  std::memcpy(rec + task_sched::kSleep, &frames, 2);
  std::memcpy(rec + task_sched::kSavedEsp, &sp, 4);
}

bool CheckTaskFreshFrame(unsigned slot, U top, U expected_entry_va) {
  std::uintptr_t entry = 0;
  std::memcpy(&entry, ::bof3::At(FirstFrame(top, slot) + task_sched::kEntrySlot), sizeof entry);
#if defined(BOF3X_BASED)
  const auto want = reinterpret_cast<std::uintptr_t>(CodeTarget(::bof3::Code(expected_entry_va)));
#else
  const auto want = static_cast<std::uintptr_t>(::bof3::Code(expected_entry_va));
#endif
  return ::bof3::U32(TaskRecord(slot) + task_sched::kSavedEsp) == FirstFrame(top, slot) && entry == want &&
         ::bof3::U16(TaskRecord(slot) + task_sched::kState) == task_sched::kRunnable;
}

}  // namespace snapshot_detail

void Snapshot_Register(const char* tag, SnapshotSaveFn save, SnapshotRestoreFn restore, SnapshotDiscardFn discard,
                       SnapshotCheckFn check) {
    if (g_registry_closed) Fatal("snapshot: participant '%s' registered after the first quicksave or quickload", tag);
    const std::size_t n = tag ? std::strlen(tag) : 0;
    if (n == 0 || n >= kTagBytes) Fatal("snapshot: a participant's tag must be 1..%u characters", (unsigned)kTagBytes - 1);
    for (std::size_t i = 0; i < n; ++i)
        if (tag[i] < 0x21 || tag[i] > 0x7E) Fatal("snapshot: participant tag '%s' is not printable", tag);
    if (!save || !restore) Fatal("snapshot: participant '%s' registered without both Save and Restore", tag);
    for (const Participant& p : g_registry)
        if (p.tag == tag) Fatal("snapshot: participant '%s' registered twice", tag);
    g_registry.push_back({tag, save, restore, discard, check});
    Log("quicksave   participant '%s' registered", tag);
}

// One request waits for the next loop point; a second before it replaces the
// first, and the log says so (two keys inside one message drain, ~16 ms).
static void Replacing(const char* now) {
    if (g_request == Request::None) return;
    Log("quicksave   %s replaces a %s not yet run", now, g_request == Request::Take ? "quicksave (F6)" : "quick-load");
}

void Snapshot_RequestTake() {
    Replacing("a quicksave (F6)");
    g_request_slot = kFirstSlot;
    g_request = Request::Take;
}

void Snapshot_RequestLoad(unsigned slot) {
    if (slot < kFirstSlot || slot > kLastSlot) Fatal("snapshot: a load asked of slot 0x%X, outside 0x10..0x1F", slot);
    Replacing("a quick-load");
    g_request_slot = slot;
    g_request = Request::Load;
}

const char* Snapshot_LastLine() { return g_overlay; }

const SnapshotLoadResult& Snapshot_LastLoad() { return g_last_load; }

const SnapshotKept* Snapshot_Kept(std::size_t& count) {
    count = kKeptCount;
    return kKept;
}

bool Snapshot_ReadSaveHalf(unsigned slot, std::vector<unsigned char>& out, std::string& why) {
    if (slot < kFirstSlot || slot > kLastSlot) Fatal("snapshot: the save half of slot 0x%X asked, outside 0x10..0x1F", slot);
    std::vector<unsigned char> file;
    if (!ReadSlot(fs::path(), slot, file, why)) return false;
    if (!SaveHalfWhole(file.data(), file.size())) {
        why = file.size() < kSaveHalf ? Printf("%s is shorter than a save file", SlotName(slot).c_str())
                                      : Printf("%s's save half does not sum as a save's block", SlotName(slot).c_str());
        return false;
    }
    out.assign(file.begin(), file.begin() + kSaveHalf);
    return true;
}

void Snapshot_Pending() {
    WordsProbe();
    const Request request = g_request;
    if (request == Request::None) return;
    g_request = Request::None;
    // BOF3X_GAPWATCH guards .data pages and parks them by the latch's count
    // (gapwatch.h): a copy of the span would fault through every guard, and a
    // restore would undo its bookkeeping. Refused while it is armed.
    if (bof3::os::GetEnv("BOF3X_GAPWATCH", nullptr, 0) > 0) {
        Log("quicksave   %s refused: BOF3X_GAPWATCH is armed", request == Request::Take ? "F6" : "F7");
        Show(request == Request::Take ? "Quicksave refused: the read watch" : "Quickload refused: the read watch");
        return;
    }
    g_registry_closed = true;
    // The arena's pages committed from the top down while still on the main
    // thread's stack (only its own thread grows a stack through the guard
    // page), all four slices: for a load, whatever the file holds; for a
    // take, so that ArenaCommitted's run from the top reaches every slice a
    // task stands on. Windows x64 guards a main thread's stack with three
    // pages (docs/crt-startup.md 11.5; i686 has two, and its slices 0..2
    // lie in the initial commit): a task whose first frame lands on the lowest
    // (Task_Create writing its entry 0x8000 below the last task's top) has
    // that page committed and the two above it left guarded, so the run
    // stopped there and a take without this missed the task's frames
    // (2026-12-03: s290's task 2 at 0x1475A8 under an arena copied down to
    // 0x14A000; the exact load ran it on zeros, a jump to 0).
    const U top = static_cast<U>(Task_StackTop);
    ArenaReady(top, top >= kArenaBytes ? kArenaBytes : 0);
    if (request == Request::Take) {
        OnOwnStack([] { DoTake(); });
        return;
    }
    const unsigned slot = g_request_slot;
    OnOwnStack([slot] { DoLoad(slot); });
    task_guard::Forget();   // BOF3X_TASKGUARD: the slices are the file's now
}

void Snapshot_Inject() {
    const U names[] = {Va(&Task_SchedulerEsp), Va(&Game_Hwnd),      Va(&Game_HInstance), Va(&Frame_Deadline),
                       Va(&Fps_Shown),         Va(&App_Active),     Va(&Cfg_Fullscreen), Va(&Cfg_RenderMode),
                       Va(Key_Table),          Va(&DInput_Object),  Va(&Font_GlyphData), Va(Gfx_WindowRect),
                       Va(Gfx_ClutRows),       Va(D3d_DeviceDesc),  Va(&Dd_DirectDraw),  Va(&Dd_StageSurface),
                       Va(&D3d_Device),        Va(&Desktop_Bpp)};
    static_assert(sizeof names / sizeof names[0] == kKeptCount, "a symbol for every kept range");
    for (std::size_t i = 0; i < kKeptCount; ++i)
        if (names[i] != Img(kKept[i].at))
            Fatal("snapshot: kKept's %s is 0x%08X, symbols.toml's at 0x%08X (VA 0x%08X)", kKept[i].name, kKept[i].at,
                  names[i], names[i] - Img(kKept[i].at) + kKept[i].at);
    // Hosted, with the other self-tests (BOF3X_SHADOW=snapshot or '*'). The
    // exe host refuses BOF3X_SHADOW (it compares Capcom's code, which that
    // host does not map); this test compares nothing of Capcom's and the exe
    // host's span is the one players have, so there it runs on every
    // BOF3X_SELFTEST_ONLY start, as ExeIcon_SelfTest does.
    if (IsExeHost() ? bof3::os::GetEnv("BOF3X_SELFTEST_ONLY", nullptr, 0) > 0 : WantsShadow("snapshot"))
      snapshot_detail::RunSelfTest();
    Snapshot_Register("ST", &StSave, &StRestore, nullptr, &StCheck);   // after DrawPool_Grow, sigma::Arm and MsgPool_Relocate's inject
}

}  // namespace bof3
