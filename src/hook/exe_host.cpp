// Windows-only by design (docs/linux-round.md, LB1): it loads BOF3.exe as a PE image into this process.
// The exe host's start-up: Engine_Main, called by bof3x.exe's entry on the
// process's main thread once the loader is done (docs/state3-design.md
// section 4, in its order). DllMain has only opened the log and told the
// hosts apart (dllmain.cpp).
//
//  1. host detection (DllMain) - and the switches that need Capcom's code
//     refused: BOF3X_ORIGINAL, BOF3X_SHADOW, BOF3X_MP3=original, BOF3X_MP3_COMPARE,
//     BOF3X_CALLTRACE
//  2. the fence: when the image lies elsewhere than 0x400000 (a developer's
//     bof3x.exe written by make_exe.py --image-base,
//     docs/relocatable-image-design.md 1.5), the free parts of the linked
//     span reserved no-access; then the layout: our sections where
//     exe_layout.h puts them, relative to the image's base; then .stub made
//     the trap - no access, nothing written into it (design 4.5)
//  3. the data: the player's BOF3.exe by SHA-256 when it is there (optional
//     with BOF3X_EXEIMAGE set: a disc-built install has none); .rdata the
//     engine's own (rdata::Map: the 44 constants and the keyboard format;
//     the slots in 4), nothing of it from the file; .data from
//     BOF3X_EXEIMAGE's cache when set, else the file's; the default key
//     table written from the engine's rule; the .bss asserted zero; then
//     every pointer word checked, the data words moved with the image and the
//     code words bound to our functions (design 3, 4.1)
//  4. the fourteen import slots our code calls through, bound and read back
//  5. the x87 control word 0x027F, read back; MXCSR logged
//  6. the state hash's census; InjectAll, which writes nothing into the image's
//     code - every Inject is checked against the bind table (bind.cpp), and
//     DrawPool_Reserve takes .pool; the census after
//
// Every address below is a VA, Capcom's frame; its place is Img(va)
// (common/image_base.h), the identity at the player's base.
//  7. the unhandled-exception filter; Game_WinMain on this thread (whose
//     loop generates the icon, DIV-0095, exe_icon.h)
#include "hook/exe_host.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "bof3/rebase.gen.h"
#include "bof3/symbols.gen.h"
#include "common/cache_manifest.h"
#include "common/sha256.h"
#include "game/crt_rest.h"
#include "game/rdata_consts.h"
#include "game/shell.h"
#include "hook/bind.h"
#include "hook/calltrace.h"
#include "hook/crash.h"
#include "hook/detour.h"
#include "hook/draw_order.h"
#include "hook/write_watch.h"
#include "hook/stp_census.h"
#include "hook/exe_file.h"
#include "hook/exe_icon.h"
#include "hook/exe_image.h"
#include "hook/exe_layout.h"
#include "hook/gapwatch.h"
#include "hook/host.h"
#include "hook/inject_all.h"
#include "hook/input_script.h"
#include "hook/log.h"
#include "hook/stackwatch.h"
#include "hook/statehash.h"
#include "hook/wav_dump.h"
#include "audio/sound_sdl.h"
#if defined(BOF3X_BASED)
#include "hook/exe_window.h"
#include "os/placed.h"
#endif

namespace bof3 {
namespace {

using namespace exe_layout;

// A place as a pointer, and a VA's place (image_base.h): every constant of
// exe_layout.h is a VA, in the frame the image was linked in; the image lies
// at ImageBase(), 0x400000 for the player's executable, and the log prints
// both where they differ.
void* At(std::uint32_t place) { return Wide(void*, place); }
void* Place(std::uint32_t va) { return At(Img(va)); }
#if !defined(BOF3X_BASED)
std::uint32_t AsU32(const void* p) { return Low32(p); }   // a region's base inside the image: below 4 GB, or a Fatal
#endif

bool EnvSet(const char* name) { return GetEnvironmentVariableA(name, nullptr, 0) > 0; }

// --- 1. The switches that need Capcom's code ---------------------------------

void RefuseHostedSwitches() {
    if (EnvSet("BOF3X_ORIGINAL"))
        Fatal("BOF3X_ORIGINAL is set: the A/B switch runs Capcom's code, which bof3x.exe does not map. "
              "Start the hosted build (bof3x-launcher --host bof3) for it.");
    if (EnvSet("BOF3X_SHADOW"))
        Fatal("BOF3X_SHADOW is set: the shadow fuzz clones Capcom's code, which bof3x.exe does not map. "
              "Start the hosted build (bof3x-launcher --host bof3) for it.");
    char mp3[16] = {};
    if (GetEnvironmentVariableA("BOF3X_MP3", mp3, sizeof mp3) && std::strcmp(mp3, "original") == 0)
        Fatal("BOF3X_MP3=original: Capcom's MP3 decoder is not mapped in bof3x.exe (DIV-0091). "
              "Start the hosted build (bof3x-launcher --host bof3) for it.");
    // The comparison decodes every track through Capcom's decoder as well as
    // ours (audio/mp3.cpp CompareCorpus, sound::kOriginals' Mp3_* cells): in
    // bof3x.exe those cells hold the trap (bind.cpp), and the first call would
    // fault on .stub.
    if (EnvSet("BOF3X_MP3_COMPARE"))
        Fatal("BOF3X_MP3_COMPARE is set: the comparison runs Capcom's MP3 decoder, which bof3x.exe does not map "
              "(DIV-0091). Start the hosted build (bof3x-launcher --host bof3) for it.");
    if (EnvSet("BOF3X_CALLTRACE"))
        Fatal("BOF3X_CALLTRACE is set: the call trace counts calls into Capcom's code, and bof3x.exe maps none "
              "(.stub is the no-access trap). Start the hosted build (bof3x-launcher --host bof3).");
}

// --- 2. The layout ---------------------------------------------------------

#if defined(BOF3X_BASED)
// The based build (docs/based-image-design.md 2.3, 3.3): no section of the
// executable is the image. bof3x.dll's .CRT$XCB entry reserved the window and
// opened its rows before any initialiser (exe_window_win32.cpp); here what it
// did is reported and read back from the system, and what it could not do is
// refused by name.
using namespace window_layout;

[[noreturn]] void RefuseRange(const char* what, std::uintptr_t lo, std::uintptr_t hi, std::uint32_t error) {
    const std::string held = os::MemHolders(lo, hi);
    Fatal("start-up: %s, 0x%llX..0x%llX, could not be made (error %lu); what holds it now (VirtualQuery):\n%s", what,
          static_cast<unsigned long long>(lo), static_cast<unsigned long long>(hi), static_cast<unsigned long>(error),
          held.empty() ? "(nothing: it was taken and given back, or the system refused it)" : held.c_str());
}

// Each part of the words [lo, hi) as the entry left it: `opened` committed
// read-write, private, not executable (`guard`: guard pages among them too);
// else reserved with no access. Both in the window's one reservation.
void CheckRange(const char* name, std::uint32_t lo, std::uint32_t hi, bool opened, bool guard = false) {
    for (std::uint64_t a = lo; a < hi;) {
        MEMORY_BASIC_INFORMATION m{};
        const auto word = static_cast<std::uint32_t>(a);
        if (!VirtualQuery(At(word), &m, sizeof m)) Fatal("layout: VirtualQuery(word 0x%08X) failed, error %lu", (unsigned)word, GetLastError());
        const bool rw = m.Protect == PAGE_READWRITE || (guard && m.Protect == (PAGE_READWRITE | PAGE_GUARD));
        const bool ok = m.AllocationBase == reinterpret_cast<void*>(image::g_window) &&
                        (opened ? m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && rw : m.State == MEM_RESERVE);
        if (!ok)
            Fatal("layout: %s at word 0x%08X is not as the start-up left it (%s; state 0x%lX type 0x%lX protect 0x%lX "
                  "allocation %p, the window at 0x%llX)",
                  name, (unsigned)word, opened ? "committed read-write" : "reserved, no access", m.State, m.Type,
                  m.Protect, m.AllocationBase, static_cast<unsigned long long>(image::g_window));
        a = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize - image::g_window;
    }
}

void CheckLayout() {
    CheckRange("the image's header page", Img(kImageBase), Img(kStubVa), false);
    CheckRange(".stub", Img(kStubVa), Img(kGameVa), false);
    CheckRange(".game", Img(kGameVa), Img(kPoolVa), true);
    CheckRange(".pool", Img(kPoolVa), Img(kOwnVa), true);
    CheckRange("the stack's guard", kStackGuard.lo, kStack.lo, false);
    // The stack guarantee (os/placed.h, R6) leaves the stack in one of two
    // shapes, each checked exactly; this runs on the stack, so the thread
    // block's limits are the window stack's.
    //  - Windows': StackLimit raised a few pages over the stack's lowest word,
    //    those pages the guarantee's (guard pages among them); measured
    //    StackLimit word 0x72000 (tools/platform_probe/based_start_win.cpp).
    //  - Wine's (Wine 10, Proton 10.0-4; docs/wide-image-stage-d.md 3b,
    //    WD0-p and WD1-s): StackLimit left at the lowest word, the guarantee
    //    only recorded in the thread block, no guard pages: the whole range
    //    committed read-write. There an overflow of the range ends the
    //    process unreported, whatever the guarantee does (the probe's
    //    overflow cases: exit 1, no handler ran).
    // In both the thread block records the guarantee's size: GuaranteedStackBytes,
    // TEB + 0x1748 on x86-64, read by the probe as 0x10000 under Windows and
    // under both Wines. Any other shape is refused.
    constexpr std::size_t kTebGuaranteedStackBytes = 0x1748;
    const auto limit_at = reinterpret_cast<std::uintptr_t>(reinterpret_cast<const NT_TIB*>(NtCurrentTeb())->StackLimit);
    const ULONG guaranteed = *reinterpret_cast<const ULONG*>(reinterpret_cast<const char*>(NtCurrentTeb()) + kTebGuaranteedStackBytes);
    if (guaranteed != os::kPlacedStackGuarantee)
        Fatal("layout: the main thread's GuaranteedStackBytes is 0x%lX, not the stack guarantee's 0x%X (os/placed.h)",
              guaranteed, (unsigned)os::kPlacedStackGuarantee);
    const bool raised = limit_at > image::g_window + kStack.lo && limit_at <= image::g_window + kStack.lo + 0x20000;
    if (!raised && limit_at != image::g_window + kStack.lo)
        Fatal("layout: the main thread's StackLimit 0x%llX is neither the stack's lowest word (Wine's shape) nor the "
              "stack guarantee's (Windows' shape), a few pages over the stack's "
              "lowest word 0x%08X in the window at 0x%llX (os/placed.h)",
              static_cast<unsigned long long>(limit_at), (unsigned)kStack.lo,
              static_cast<unsigned long long>(image::g_window));
    const auto limit = static_cast<std::uint32_t>(limit_at - image::g_window);
    if (raised) CheckRange("the stack guarantee's pages", kStack.lo, limit, true, true);
    CheckRange("the main thread's stack", limit, static_cast<std::uint32_t>(kStack.hi), true);
    Log("layout: in the window, the header page and .stub no access; .game 0x%08X +0x%X and .pool 0x%08X +0x%X "
        "read-write (VAs; the image at word 0x%08X); the stack words 0x%08X..0x%08X read-write over its 16 KB guard, "
        "those below 0x%08X the stack guarantee's (os/placed.h)",
        (unsigned)kGameVa, (unsigned)kGameSize, (unsigned)kPoolVa, (unsigned)kPoolSize, (unsigned)ImageBase(),
        (unsigned)kStack.lo, (unsigned)kStack.hi, (unsigned)limit);
    Log("layout: the stack guarantee in %s shape: GuaranteedStackBytes 0x%lX, StackLimit word 0x%X%s (os/placed.h)",
        raised ? "Windows'" : "Wine's", guaranteed, (unsigned)limit,
        raised ? ", the pages under it the guarantee's"
               : ", not raised, no guard pages: an overflow of the stack ends the process unreported");
}

// What the entry did, refused by name where it failed; and at a moved base
// nothing to fence: the linked span lies in the window, closed since the
// window was born (design 2.3 step 3).
void Fence() {
    const exe_window::Reserved& r = exe_window::g_reserved;
    if (!r.ran)
        Fatal("start-up: bof3x.dll's .CRT$XCB entry did not run (exe_window_win32.cpp): no window was reserved, and "
              "every place would be wrong");
    if (!r.window.base)
        Fatal("start-up: no 4 GB window on a 4 GB boundary could be reserved (VirtualAlloc2 at every hint, then 8 GB "
              "reserved and the aligned 4 GB inside, twice; the last error %d): the based image has no place "
              "(docs/based-image-design.md 2.1)",
              r.window.error);
    Log("window: 0x%llX..0x%llX, 4 GB with no access on a 4 GB boundary, %s 0x%llX, before every initialiser of "
        "ours (.CRT$XCB, os::ReserveAddrWindow)",
        static_cast<unsigned long long>(r.window.base), static_cast<unsigned long long>(r.window.base + kWindowBytes),
        r.window.hint ? "VirtualAlloc2 at the hint" : "VirtualAlloc2 with no hint, or 8 GB reserved and the aligned 4 GB inside; hint",
        static_cast<unsigned long long>(r.window.hint));
    if (r.image_error != 0)
        RefuseRange("the image's .game and .pool in the window", image::g_window + Img(kGameVa), image::g_window + Img(kOwnVa),
                    r.image_error);
    if (r.stack_error != 0)
        RefuseRange("the main thread's stack and its guard in the window (a moved image's span may cover them)",
                    image::g_window + kStackGuard.lo, image::g_window + kStack.hi, r.stack_error);
    Log("fence: the image at word 0x%08X (host: says whether it moved); the rest of the window, the linked span "
        "included, no access since the window was born (docs/based-image-design.md 2.3)",
        (unsigned)ImageBase());
}

#else
void CheckSection(const char* name, std::uint32_t va, std::uint32_t size, bool exec) {
    for (std::uint32_t a = Img(va); a < Img(va) + size;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(a), &m, sizeof m)) Fatal("layout: VirtualQuery(0x%08X) failed, error %lu", (unsigned)a, GetLastError());
        const DWORD p = m.Protect & 0xFF;
        const bool writable = p == PAGE_READWRITE || p == PAGE_WRITECOPY || p == PAGE_EXECUTE_READWRITE ||
                              p == PAGE_EXECUTE_WRITECOPY;
        const bool executable = p == PAGE_EXECUTE_READWRITE || p == PAGE_EXECUTE_WRITECOPY;
        if (m.State != MEM_COMMIT || m.Type != MEM_IMAGE || m.AllocationBase != At(ImageBase()) || !writable ||
            executable != exec)
            Fatal("layout: %s at 0x%08X (VA 0x%08X) is not our image's %s section (state 0x%lX type 0x%lX protect "
                  "0x%lX base %p): a rewritten bof3x.exe",
                  name, (unsigned)a, (unsigned)(a - Img(va) + va), exec ? "read-write-execute" : "read-write", m.State,
                  m.Type, m.Protect, m.AllocationBase);
        a = AsU32(m.BaseAddress) + static_cast<std::uint32_t>(m.RegionSize);
    }
}

void CheckLayout() {
    CheckSection(".stub", kStubVa, kStubSize, true);
    CheckSection(".game", kGameVa, kGameSize, false);
    CheckSection(".pool", kPoolVa, kPoolSize, false);
    Log("layout: .stub 0x%08X +0x%X RWX, .game 0x%08X +0x%X RW, .pool 0x%08X +0x%X RW, as exe_layout.h (VAs; the "
        "image at 0x%08X)",
        (unsigned)kStubVa, (unsigned)kStubSize, (unsigned)kGameVa, (unsigned)kGameSize, (unsigned)kPoolVa,
        (unsigned)kPoolSize, (unsigned)ImageBase());
}

// --- 2a. The fence (docs/relocatable-image-design.md 1.5) --------------------

// The linked span, 0x400000 to the executable's SizeOfImage: every VA of
// ours names a place in it.
std::uint32_t LinkedEnd() {
    // The width's header (host.cpp DetectHost): the PE32 bof3x.exe's in the
    // 32-bit build, the PE32+'s in the 64-bit one; SizeOfImage lies at the
    // same offset in both.
    const auto* base = static_cast<const std::uint8_t*>(At(ImageBase()));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    return kImageBase + nt->OptionalHeader.SizeOfImage;
}

// When the image lies elsewhere than 0x400000, the free parts of the linked
// span are reserved no-access for the life of the process: an address our
// source left absolute - a data VA read or written as a place, a code VA
// called - then faults at its own VA, and the crash reporter names it. By
// Engine_Main the process's own early allocations (its heaps, mapped NLS and
// locale files, thread stacks) hold most of the span - measured 2026-10-28,
// all but 64 KB - so the developer launcher reserves it first, while the
// process is suspended (launcher.cpp FenceLinkedSpan); those reservations are
// counted here, and what is still free is taken. What neither could take is
// logged region by region (design 13). A module in the linked code range is a Fatal: CodePlace
// (image_base.h) reads a word there as a VA, and a word into a module there
// would be one of its functions.
// The largest free run below 16 MB at this point (design 13, option A: an
// image in a VirtualAlloc block would need 0x587000 bytes there). A
// measurement for the log; it changes nothing.
void LogLowFreeRun() {
    std::uint32_t best = 0, best_at = 0;
    for (std::uint32_t a = 0x10000; a < 0x1000000;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(a), &m, sizeof m)) break;
        const std::uint32_t r_lo = AsU32(m.BaseAddress);
        std::uint32_t r_hi = r_lo + static_cast<std::uint32_t>(m.RegionSize);
        if (r_hi > 0x1000000) r_hi = 0x1000000;
        if (m.State == MEM_FREE && r_hi - a > best) best = r_hi - a, best_at = a;
        a = r_hi;
    }
    Log("fence: the largest free run below 16 MB at Engine_Main is 0x%X bytes at 0x%08X (the image takes 0x%X)",
        (unsigned)best, (unsigned)best_at, (unsigned)(kPoolVa + kPoolSize - kImageBase));
}

void Fence() {
    const std::uint32_t lo = kImageBase, hi = LinkedEnd();
    LogLowFreeRun();
    if (ImageBase() == kImageBase) {
        Log("fence: the image at its linked base 0x%08X; nothing to fence", (unsigned)lo);
        return;
    }
    std::uint32_t fenced = 0, regions = 0, other = 0;
    for (std::uint32_t a = lo; a < hi;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(a), &m, sizeof m)) Fatal("fence: VirtualQuery(0x%08X) failed, error %lu", (unsigned)a, GetLastError());
        const std::uint32_t r_lo = AsU32(m.BaseAddress);
        std::uint32_t r_hi = r_lo + static_cast<std::uint32_t>(m.RegionSize);
        if (r_hi > hi) r_hi = hi;
        if (m.State == MEM_FREE) {
            // A reservation starts at a 64 KB boundary.
            const std::uint32_t from = (a + 0xFFFF) & ~0xFFFFu;
            if (from > a) Log("fence: 0x%08X..0x%08X free, not taken (below a 64 KB boundary)", (unsigned)a, (unsigned)(from < r_hi ? from : r_hi));
            if (from < r_hi) {
                if (!VirtualAlloc(At(from), r_hi - from, MEM_RESERVE, PAGE_NOACCESS))
                    Fatal("fence: cannot reserve 0x%08X..0x%08X, error %lu", (unsigned)from, (unsigned)r_hi, GetLastError());
                fenced += r_hi - from;
                ++regions;
            }
        } else if (m.State == MEM_RESERVE && m.Type == MEM_PRIVATE && m.AllocationProtect == PAGE_NOACCESS) {
            // The developer launcher's reservation, made while this process
            // was suspended (launcher.cpp FenceLinkedSpan): already a fence.
            fenced += r_hi - a;
            ++regions;
        } else {
            char path[MAX_PATH] = "";
            if (m.Type == MEM_IMAGE) GetModuleFileNameA(static_cast<HMODULE>(m.AllocationBase), path, sizeof path);
            Log("fence: 0x%08X..0x%08X not free, left: state 0x%lX type 0x%lX protect 0x%lX allocation %p%s%s",
                (unsigned)a, (unsigned)r_hi, m.State, m.Type, m.Protect, m.AllocationBase, *path ? ", " : "", path);
            other += r_hi - a;
            // Any module in the span, not the code range alone: PatchBytes
            // reads a value in 0x400000..kOwnVa as a VA of the image and
            // CodePlace a value in the code range as a code VA (detour.cpp,
            // image_base.h), so a byte of a module there would be placed
            // elsewhere. The developer launcher's reservation keeps the span
            // free (measured: 0x0 bytes held by something else); this is the
            // check that it did.
            if (m.Type == MEM_IMAGE)
                Fatal("fence: the module %s lies at 0x%08X..0x%08X, in the linked span 0x%X..0x%X, where a word is "
                      "read as a VA of the image (PatchBytes, CodePlace); start bof3x.exe at another base",
                      *path ? path : "(unnamed)", (unsigned)a, (unsigned)r_hi, (unsigned)lo, (unsigned)hi);
        }
        a = r_hi;
    }
    Log("fence: the image at 0x%08X, moved from 0x%08X: 0x%X bytes of the linked span 0x%08X..0x%08X reserved "
        "no-access in %u regions, 0x%X bytes held by something else (above)",
        (unsigned)ImageBase(), (unsigned)lo, (unsigned)fenced, (unsigned)lo, (unsigned)hi, (unsigned)regions,
        (unsigned)other);
}
#endif

// --- 3. The data -----------------------------------------------------------

// The file itself - its handle, its section table, a read at an offset - is
// exe_file.cpp's, portable (exe_file.h); ExeFile_Present and ExeFile_Read are
// defined there.

// The player's BOF3.exe is the developer's source alone (docs/exe-retire-round.md,
// X2): opened only under BOF3X_EXEFILE=1 - then hashed, opened and its
// sections checked when the game directory holds it, as before. At a
// player's start nothing opens or tests for the file, even one beside the
// game: BOF3X_EXEIMAGE names the .data source, the cache's image, which
// ExeImage_Source hashes against the manifest; ExeFile_Present() is then
// false and every verification against the file says it did not compare.
void OpenExe() {
    if (!bof3x::InstallExeFileSwitch()) {
        if (!EnvSet("BOF3X_EXEIMAGE"))
            Fatal("data: BOF3X_EXEIMAGE unset. .data comes from the cache's image that BOF3X_EXEIMAGE names "
                  "(bof3x-launcher sets it); BOF3X_EXEFILE=1 reads the player's own BOF3.exe in the game's directory "
                  "instead, a developer's run.");
        Log("data: .data from BOF3X_EXEIMAGE's cache; BOF3.exe is not opened (BOF3X_EXEFILE=1 opens it), and the "
            "checks against it are not made");
        return;
    }
    wchar_t dir[MAX_PATH];
    const DWORD n = GetCurrentDirectoryW(MAX_PATH - 10, dir);
    if (n == 0 || n >= MAX_PATH - 10) Fatal("data: the current directory is unusable");
    const std::wstring path = std::wstring(dir) + L"\\BOF3.exe";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        if (!EnvSet("BOF3X_EXEIMAGE"))
            Fatal("data: BOF3X_EXEFILE=1, no BOF3.exe in %s and BOF3X_EXEIMAGE unset. bof3x.exe runs with the game's "
                  "directory as its current directory (bof3x-launcher starts it so); .data comes from the player's own "
                  "BOF3.exe there, or from the cache BOF3X_EXEIMAGE names.", Utf8Path(dir).text);
        Log("data: BOF3X_EXEFILE=1 but no BOF3.exe in %s: .data from BOF3X_EXEIMAGE's cache, nothing read from "
            "the file, and the checks against it skipped", Utf8Path(dir).text);
        return;
    }

    // The hash before any byte of the file is used.
    std::string sha, why;
    if (!bof3x::Sha256Hex(path.c_str(), sha, why)) Fatal("data: cannot hash %s: %s", Utf8Path(path.c_str()).text, why.c_str());
    if (sha != image::kSha256)
        Fatal("data: %s is not the build this project targets (sha256 %s, expected %s). Every address is specific to "
              "that one file; refusing to start.", Utf8Path(path.c_str()).text, sha.c_str(), image::kSha256);
    if (!exe_file::Open(path)) Fatal("data: cannot open %s, error %lu", Utf8Path(path.c_str()).text, GetLastError());
    Log("data: %s, sha256 %s (the build symbols.toml describes)", Utf8Path(path.c_str()).text, sha.c_str());

    exe_file::ReadSections();
    const exe_file::Section& g_text = exe_file::Text();
    const exe_file::Section& g_rdata = exe_file::Rdata();
    const exe_file::Section& g_data = exe_file::Data();
    if (g_text.va != kStubVa || g_text.raw_size > kStubSize || g_rdata.va != kRdataVa || g_rdata.raw_size != kRdataBytes ||
        g_data.va != kDataVa || g_data.raw_size != kDataBytes || g_data.va + g_data.vsize != kBssEnd)
        Fatal("data: BOF3.exe's sections (.text 0x%X +0x%X, .rdata 0x%X +0x%X, .data 0x%X +0x%X to 0x%X) are not the "
              "ones exe_layout.h was written for", (unsigned)g_text.va, (unsigned)g_text.raw_size, (unsigned)g_rdata.va,
              (unsigned)g_rdata.raw_size, (unsigned)g_data.va, (unsigned)g_data.raw_size, (unsigned)(g_data.va + g_data.vsize));
}

void CopyData() {
    OpenExe();

    // .game is a zero-filled section: asserted, not trusted, before the copy.
    const auto* game = static_cast<const std::uint8_t*>(Place(kGameVa));
    for (std::uint32_t i = 0; i < kGameSize; ++i)
        if (game[i]) Fatal("data: .game is not zero at VA 0x%08X before the copy", (unsigned)(kGameVa + i));

    // .rdata: the engine's own, none of it from the file (rdata_consts.h);
    // the import slots are bound in step 4.
    rdata::Map();
    const bool from_cache = ExeImage_Source(Place(kDataVa), kDataVa, kDataBytes, kBssEnd);
    if (!from_cache) {   // only under BOF3X_EXEFILE=1 with the file opened (OpenExe)
        if (!exe_file::IsOpen()) Fatal("data: no .data source: neither BOF3X_EXEIMAGE's image nor an opened BOF3.exe");
        exe_file::ReadAt(exe_file::Data().raw, Place(kDataVa), kDataBytes, ".data");
    }
    Shell_MapDefaultKeys();   // Key_TableDefault from the engine's rule, against the file's when it is there
    ExeImage_LayOptTables(Place(kDataVa), kDataVa, kDataBytes);   // DIV-0111: a BOF3X_OPT layer's part
    ExeImage_LogMapped(Place(kDataVa), kDataBytes);
    ExeImage_CompareWithFile();   // a disc-built image, filled, against the file's .data when it is there

    // .bss: the original loader zeroed it, and so did ours - asserted, to
    // Capcom's .rsrc's end.
    for (std::uint32_t a = kDataVa + kDataBytes; a < kGameVa + kGameSize; ++a)
        if (*static_cast<const std::uint8_t*>(Place(a))) Fatal("data: .bss is not zero at VA 0x%08X after the copy", (unsigned)a);
    Log("data: .rdata 0x%08X + 0x%X bytes the engine's (none from the file), .data 0x%08X + 0x%X bytes from %s; .bss "
        "zero 0x%08X..0x%08X (virtual end 0x%08X)",
        (unsigned)kRdataVa, (unsigned)kRdataBytes, (unsigned)kDataVa, (unsigned)kDataBytes,
        from_cache ? "BOF3X_EXEIMAGE's data.bin" : "the file", (unsigned)(kDataVa + kDataBytes),
        (unsigned)(kGameVa + kGameSize), (unsigned)kBssEnd);
}

// --- 3a. The rebase (docs/relocatable-image-design.md 3) ----------------------

// After the copy and every fill, before anything of ours writes .data
// (BindSlots, the state hash's census, InjectAll, the language overlays): each
// pointer word of rebase.gen.h (recipes/exe-pointers.tsv's runs, less four
// numbers the recipe holds as pointers, tools/gen_rebase.py) is checked to
// hold an address in its section's linked range - else a Fatal naming the
// word: a layer or a cache that wrote a number over a pointer is refused, not
// moved - and then the data words moved by ImageBase() - 0x400000. Code words
// are bound (mode B, design 4.1): each becomes its VA's place in the bind
// table (a jmp to our function), or the trap Img(va) when the table names none
// (design 4.2: the C runtime's tables, the blitters' jump table, three words at
// the head of .data). At the player's base the data move is zero and the check
// still runs: it is the loader's own test of the table against the data it
// copied.
void Rebase() {
    struct Linked {
        const char* name;
        std::uint32_t lo, hi;
    };
    const Linked linked[4] = {
        {"data", kDataVa, kBssEnd},
        {"bss", kDataVa, kBssEnd},
        {"rdata", kRdataVa, kDataVa},
        {"text", kStubVa, kStubVa + kStubSize},
    };
    const std::uint32_t move = ImageBase() - kImageBase;
    unsigned words[4] = {};
    unsigned bound = 0, trapped = 0;
    for (const rebase::Run& r : rebase::kRuns) {
        const Linked& want = linked[r.to];
        if (r.pc < kDataVa || r.pc + 4u * r.words > kDataVa + kDataBytes)
            Fatal("rebase: the run 0x%08X x%u lies outside .data's file bytes", (unsigned)r.pc, (unsigned)r.words);
        for (unsigned k = 0; k < r.words; ++k) {
            const std::uint32_t va = r.pc + 4 * k;
            std::uint32_t v;
            std::memcpy(&v, Place(va), 4);
            if (v < want.lo || v >= want.hi)
                Fatal("rebase: the %s pointer word at VA 0x%08X holds 0x%08X, outside 0x%08X..0x%08X: not the pointer "
                      "recipes/exe-pointers.tsv lists (a layer or a cache wrote a number there)",
                      want.name, (unsigned)va, (unsigned)v, (unsigned)want.lo, (unsigned)want.hi);
            if (r.to == rebase::kText) {
                bool b = false;
                v = Bind_Word(v, &b);
                ++(b ? bound : trapped);
            } else {
                v += move;
            }
            std::memcpy(Place(va), &v, 4);
        }
        words[r.to] += r.words;
    }
    for (unsigned c = 0; c < 4; ++c)
        if (words[c] != rebase::kWords[c])
            Fatal("rebase: %u %s words moved, the table counts %u", words[c], linked[c].name, rebase::kWords[c]);
    Log("rebase: %u runs, words data %u, bss %u, rdata %u, text %u (%u the recipe holds as pointers left alone: strings and numbers) checked in "
        "their linked ranges; the data words moved by 0x%X (the image at 0x%08X); the code words bound, %u to their places "
#if defined(BOF3X_BASED)
        "(a token each, which the lookup turns into our function: bind.cpp) and %u to the trap (no function of ours: design 4.2)",
#else
        "(a jmp to our function each) and %u to the trap (no function of ours: design 4.2)",
#endif
        rebase::kRunCount, words[rebase::kData], words[rebase::kBss], words[rebase::kRdata], words[rebase::kText],
        rebase::kNotMoved, (unsigned)move, (unsigned)ImageBase(), bound, trapped);
}

// --- 4. The import slots ---------------------------------------------------

// What src/ calls through BOF3.exe's IAT (docs/exe-import-engine.md section 2;
// each name read from the player's import directory, docs/state3-build.md
// section 2.2). The loader bound them hosted; here the engine does.
struct Slot {
    std::uint32_t at;
    const char* dll;
    const char* name;   // null: by ordinal
    unsigned ordinal;
};
constexpr Slot kSlots[] = {
    {0x5C4014, "DSOUND.dll", nullptr, 1},                 // DirectSoundCreate: the thunk 0x5ACBBC's
    {0x5C4020, "GDI32.dll", "SetTextColor", 0},           // psx_rest_callees.h
    {0x5C4024, "GDI32.dll", "SetBkMode", 0},
    {0x5C4028, "GDI32.dll", "TextOutA", 0},
    {0x5C407C, "KERNEL32.dll", "GetTickCount", 0},        // Imp_GetTickCount: game_clock.cpp, win_main.cpp
    {0x5C4080, "KERNEL32.dll", "CreateEventA", 0},        // sound_callees.h
    {0x5C4084, "KERNEL32.dll", "CloseHandle", 0},
    {0x5C4088, "KERNEL32.dll", "GetDriveTypeA", 0},       // shell_callees.h
    {0x5C40B8, "KERNEL32.dll", "ExitProcess", 0},         // win_main.cpp's exit trace
    {0x5C4114, "KERNEL32.dll", "TerminateProcess", 0},
    {0x5C4158, "USER32.dll", "PostQuitMessage", 0},
    {0x5C4164, "USER32.dll", "MsgWaitForMultipleObjects", 0},   // sound_callees.h
    {0x5C4168, "USER32.dll", "IntersectRect", 0},         // gfx_texcache.cpp's "bound yet" test
    {0x5C4174, "USER32.dll", "MessageBoxA", 0},           // psx_rest_callees.h, the exit trace
};

FARPROC Resolve(const Slot& s) {
    HMODULE dll = GetModuleHandleA(s.dll);
    if (!dll) dll = LoadLibraryA(s.dll);
    if (!dll) Fatal("slots: cannot load %s for the slot 0x%08X, error %lu", s.dll, (unsigned)s.at, GetLastError());
    FARPROC fn = s.name ? GetProcAddress(dll, s.name)
                        : GetProcAddress(dll, BOF3_VALUE_IN_POINTER(reinterpret_cast<LPCSTR>(static_cast<std::uintptr_t>(s.ordinal))));
    if (!fn) Fatal("slots: %s has no %s%s (#%u) for the slot 0x%08X", s.dll, s.name ? s.name : "ordinal", s.name ? "" : "",
                   s.ordinal, (unsigned)s.at);
    return fn;
}

constexpr unsigned kSlotCount = sizeof kSlots / sizeof kSlots[0];

#if defined(BOF3X_BASED)
// The based build (docs/based-image-design.md 2.3 step 6; code words design,
// docs/based-image-code-words.md): a word of the game names no native place
// outside the window, and the import thunks below 4 GB are gone. Slot i holds
// an own-page token instead: bound by Bind_ImportThunk to the own page's entry
// i (bind.cpp; entries 0..15 are the import slots', OwnToken's from 16:
// docs/based-image-code-words.md 10.1 rules 1 and 2, 10.2), so its word is the
// narrow 64-bit build's thunk word, as POSIX's BindSlots binds it
// (exe_host_posix.cpp), and the game calls through the slot as before -
// CodeFn looks the token up. The self-test reads every slot word back as its
// token, looks each up as the function it was bound to, and calls
// GetTickCount through the slot's word the way the callee headers do.
void BindSlots() {
    std::uint32_t token[kSlotCount];
    for (unsigned i = 0; i < kSlotCount; ++i) {
        token[i] = Bind_ImportThunk(i, reinterpret_cast<const void*>(Resolve(kSlots[i])));
        std::memcpy(Place(kSlots[i].at), &token[i], 4);
    }
    for (unsigned i = 0; i < kSlotCount; ++i) {
        const Slot& s = kSlots[i];
        std::uint32_t now = 0;
        std::memcpy(&now, Place(s.at), 4);
        if (now != token[i] || CodeLookup(now) != reinterpret_cast<const void*>(Resolve(s)))
            Fatal("slots: 0x%08X does not read back as the token 0x%08X of %s!%s", (unsigned)s.at, (unsigned)token[i], s.dll,
                  s.name ? s.name : "#1");
    }
    std::uint32_t tick_word = 0;
    std::memcpy(&tick_word, Place(Imp_GetTickCount_addr), 4);   // the slot's VA (the bare name is the accessor macro)
    const DWORD before = GetTickCount();
    const DWORD through = CodeFn(DWORD(WINAPI*)(), tick_word)();
    const DWORD after = GetTickCount();
    if (through < before || through > after)
        Fatal("slots: GetTickCount through 0x5C407C's token answered %lu, outside %lu..%lu", through, before, after);
    Log("slots: %u import slots bound to own-page tokens from 0x%08X (code words design; docs/based-image-design.md 2.3) "
        "and read back (DSOUND #1, GDI32 3, KERNEL32 6, USER32 4); GetTickCount through 0x5C407C answers %lu",
        kSlotCount, (unsigned)token[0], through);
}
#elif defined(__x86_64__)
// The 64-bit host (docs/x64-build-design.md 4): a system DLL's function lies
// at 0x7FFA... in a 64-bit process, above what a 4-byte slot can hold, so
// each slot gets the place of a 14-byte `jmp [rip+0]` thunk of ours below
// 4 GB (bind.cpp Bind_ImportThunk, the page after the bind table's rows) and
// the game calls through the slot as before - a thunk is a code place that
// calls like the function it stands for, which is all a slot's reader asks.
// The self-test reads every slot word back as the thunk's place, reads the
// thunk's 8-byte target back as the function, and calls GetTickCount through
// the slot's word the way the callee headers do (the 32-bit word, widened).
void BindSlots() {
    std::uint32_t thunk[kSlotCount];
    for (unsigned i = 0; i < kSlotCount; ++i) {
        thunk[i] = Bind_ImportThunk(i, reinterpret_cast<const void*>(Resolve(kSlots[i])));
        std::memcpy(Place(kSlots[i].at), &thunk[i], 4);
    }
    for (unsigned i = 0; i < kSlotCount; ++i) {
        const Slot& s = kSlots[i];
        std::uint32_t now = 0;
        std::memcpy(&now, Place(s.at), 4);
        std::uint64_t target = 0;
        std::memcpy(&target, static_cast<const std::uint8_t*>(At(now)) + 6, sizeof target);
        if (now != thunk[i] || target != reinterpret_cast<std::uintptr_t>(Resolve(s)))
            Fatal("slots: 0x%08X does not read back as the thunk 0x%08X of %s!%s", (unsigned)s.at, (unsigned)thunk[i], s.dll,
                  s.name ? s.name : "#1");
    }
    std::uint32_t tick_word = 0;
    std::memcpy(&tick_word, Place(Imp_GetTickCount_addr), 4);   // the slot's VA (the bare name is the accessor macro)
    const DWORD before = GetTickCount();
    const DWORD through = CodeFn(DWORD(WINAPI*)(), tick_word)();
    const DWORD after = GetTickCount();
    if (through < before || through > after)
        Fatal("slots: GetTickCount through 0x5C407C's thunk answered %lu, outside %lu..%lu", through, before, after);
    Log("slots: %u import slots bound to 14-byte thunks at 0x%08X.. (16 apart, below 4 GB; docs/x64-build-design.md 4) "
        "and read back (DSOUND #1, GDI32 3, KERNEL32 6, USER32 4); GetTickCount through 0x5C407C answers %lu",
        kSlotCount, (unsigned)thunk[0], through);
}
#else
void BindSlots() {
    for (const Slot& s : kSlots) {
        const FARPROC fn = Resolve(s);
        std::memcpy(Place(s.at), &fn, 4);
    }
    // The self-test: every row read back, and GetTickCount called through its slot.
    for (const Slot& s : kSlots) {
        FARPROC now;
        std::memcpy(&now, Place(s.at), 4);
        if (now != Resolve(s)) Fatal("slots: 0x%08X does not read back as %s!%s", (unsigned)s.at, s.dll, s.name ? s.name : "#1");
    }
    const DWORD before = GetTickCount();
    const DWORD through = reinterpret_cast<DWORD(WINAPI*)()>(Imp_GetTickCount.Native())();
    const DWORD after = GetTickCount();
    if (through < before || through > after)
        Fatal("slots: GetTickCount through 0x5C407C answered %lu, outside %lu..%lu", through, before, after);
    Log("slots: %u import slots bound and read back (DSOUND #1, GDI32 3, KERNEL32 6, USER32 4); GetTickCount through "
        "0x5C407C answers %lu", kSlotCount, through);
}
#endif

// --- 5. The x87 control word -------------------------------------------------

void SetX87() {
    unsigned short before = 0, cw = 0x027F, after = 0;
    unsigned mxcsr = 0;
    asm volatile("fnstcw %0" : "=m"(before));
    asm volatile("fldcw %0" : : "m"(cw));
    asm volatile("fnstcw %0" : "=m"(after));
    asm volatile("stmxcsr %0" : "=m"(mxcsr));
    if (after != 0x027F) Fatal("x87: the control word reads back 0x%04X after fldcw 0x027F", after);
    Log("x87: control word 0x%04X -> 0x%04X (53-bit precision, every exception masked, round to nearest, as "
        "Capcom's start-up left it); MXCSR 0x%08X, not set", before, after, mxcsr);
}

// --- 2b. The trap (docs/relocatable-image-design.md 4.5) ----------------------

// .stub, the VAs of Capcom's code, holds nothing: every code word and every
// Code() of ours is a function of ours (bind.cpp), so the page is made
// no-access before anything runs. A code value that was not bound - one of
// the 111 words with no function of ours, a VA placed without Code(), a value
// computed from a code constant - lands on it and faults at
// base + (VA - 0x400000), and the crash reporter writes the VA and its
// [[func]] (crash.cpp). Nothing writes it: Inject records its pair, and
// PatchBytes and RetargetCall write no code in this host
// (docs/operand-store.md).
#if defined(BOF3X_BASED)
// The based build: .stub was born with no access, as the whole window was, and
// the start-up never opened it (design 2.3 step 3); CheckLayout read that
// back page by page. Nothing to change.
void TrapStub() {
    Log("stub: .stub words 0x%08X..0x%08X (VA 0x%08X..0x%08X) no access since the window was born: the trap for a code "
        "value that is not bound",
        (unsigned)Img(kStubVa), (unsigned)Img(kStubVa + kStubSize), (unsigned)kStubVa, (unsigned)(kStubVa + kStubSize));
}
#else
void TrapStub() {
    DWORD old = 0;
    if (!VirtualProtect(Place(kStubVa), kStubSize, PAGE_NOACCESS, &old))
        Fatal("stub: VirtualProtect(.stub, no access) failed, error %lu", GetLastError());
    for (std::uint32_t a = Img(kStubVa); a < Img(kStubVa) + kStubSize;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(At(a), &m, sizeof m)) Fatal("stub: VirtualQuery(0x%08X) failed, error %lu", (unsigned)a, GetLastError());
        if (m.Protect != PAGE_NOACCESS) Fatal("stub: 0x%08X is protect 0x%lX after the change", (unsigned)a, m.Protect);
        a = AsU32(m.BaseAddress) + static_cast<std::uint32_t>(m.RegionSize);
    }
    Log("stub: .stub 0x%08X..0x%08X (VA 0x%08X..0x%08X) is no-access: the trap for a code value that is not bound",
        (unsigned)Img(kStubVa), (unsigned)Img(kStubVa + kStubSize), (unsigned)kStubVa, (unsigned)(kStubVa + kStubSize));
}
#endif

// --- 7. The exception nobody handled ----------------------------------------

// Capcom's entry had an __except that _exit()ed silently; the runtime's
// R6xxx boxes went with the runtime. Ours: the crash reporter (vectored,
// already armed) has written its CRASH lines and dump; this ends the process
// as Fatal does, code 3.
LONG WINAPI Unhandled(EXCEPTION_POINTERS* info) {
#if defined(__x86_64__)
    // The faulting address whole: a fault in a system DLL lies at 0x7FFA...
    Fatal("an exception nobody handled: 0x%08lX at 0x%016llX (see the CRASH lines above)",
          info->ExceptionRecord->ExceptionCode,
          static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(info->ExceptionRecord->ExceptionAddress)));
#else
    Fatal("an exception nobody handled: 0x%08lX at 0x%08lX (see the CRASH lines above)",
          info->ExceptionRecord->ExceptionCode,
          static_cast<unsigned long>(reinterpret_cast<std::uintptr_t>(info->ExceptionRecord->ExceptionAddress)));
#endif
}

// The command line past the program name, as Capcom's _wincmdln produced it:
// a quoted name to its closing quote, else to the first space or control
// character; then the white space after it.
char* PastProgramName(const char* line) {
    const char* p = line ? line : "";
    if (*p == '"') {
        ++p;
        while (*p && *p != '"') ++p;
        if (*p == '"') ++p;
    } else {
        while (static_cast<unsigned char>(*p) > ' ') ++p;
    }
    while (*p && static_cast<unsigned char>(*p) <= ' ') ++p;
    return const_cast<char*>(p);
}

// bof3x.exe double-clicked, or started by anything but the launcher (which
// sets BOF3X_LAUNCHER): the game folder, the cache, the language and the
// layers are the launcher's to resolve from the install's folder and its
// bof3x.ini, so the bof3x-launcher.exe beside us is started with --no-config
// - the game straight away, as the launcher would start it - and this
// process ends (the owner, 2026-10-15). BOF3X_HANDOFF marks that launcher's
// environment, so a launcher that does not set BOF3X_LAUNCHER cannot loop us.
// With no launcher beside us, nothing changes: the checks below say what is
// missing.
void HandOffToLauncher() {
    if (EnvSet("BOF3X_LAUNCHER") || EnvSet("BOF3X_HANDOFF")) return;
    wchar_t self[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    std::wstring dir(self, n);
    dir.resize(dir.find_last_of(L"\\/") + 1);
    const std::wstring launcher = dir + L"bof3x-launcher.exe";
    if (GetFileAttributesW(launcher.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    SetEnvironmentVariableW(L"BOF3X_HANDOFF", L"1");
    std::wstring line = L"\"" + launcher + L"\" --no-config";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(launcher.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi))
        Fatal("bof3x.exe was not started by bof3x-launcher, and starting %ls failed (%lu)", launcher.c_str(), GetLastError());
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    Log("Engine_Main: not started by bof3x-launcher: handed over to %ls --no-config (pid %lu); ending",
        launcher.c_str(), pi.dwProcessId);
    LogClose();
    TerminateProcess(GetCurrentProcess(), 0);
}

}  // namespace
}  // namespace bof3

#if defined(BOF3X_BASED)
// The based build (docs/based-image-design.md 2.3): the engine runs on the
// main thread's stack in the window, words 0x60000..0x160000, where the task
// slices' 32-bit stack words can hold it - the executable's own stack lies
// wherever the loader put it. os::RunOnPlacedStack sets the thread block's
// limits for the run (without them the system's dispatcher and the C++
// unwinder refuse the frames) and puts an exception nobody handled through
// the filter Engine_Main sets, as the thread's own first frame would
// (os/placed.h; measured by tools/platform_probe/based_start_win.cpp).
//
// The hinstance is the executable's handle, as the loader gave it to the
// entry, and Game_WinMain receives it as in every build: game_window registers
// its class and loads the icon from it. Its 32-bit word Game_HInstance cannot
// keep a handle above 4 GB, so the based build stores the image's word base
// there, ImageBase() (0x400000), the value of every narrow build and of the
// based ELF (magic_080.cpp, Game_WinMain), and the one reader that hands the
// word to the system, shell.cpp's DInput_Init call, is given
// ExeHost_ProgramModule below, GetModuleHandleW(nullptr), in its place (the
// owner's call 6, docs/wide-image-stage-b.md section 7).
namespace bof3 {
// The executable's own module handle, as the entry gives Engine_Main its
// hinstance (exe_host_steps.h step 1): for shell.cpp, which includes no
// Windows header (tools/os_census.py --headers), and declares it itself.
void* ExeHost_ProgramModule() { return GetModuleHandleW(nullptr); }
namespace {
int EngineMainOnWindow(void* hinstance, const char* command_line, int show);
struct EngineRun {
    void* hinstance;
    const char* command_line;
    int show;
    int code;
};
void EngineOnWindow(void* p) {
    auto* run = static_cast<EngineRun*>(p);
    run->code = EngineMainOnWindow(run->hinstance, run->command_line, run->show);
}
}  // namespace
}  // namespace bof3

extern "C" __declspec(dllexport) int __cdecl Engine_Main(void* hinstance, const char* command_line, int show) {
    using namespace bof3;
    EngineRun run{hinstance, command_line, show, 0};
    if (!os::RunOnPlacedStack(At(window_layout::kStack.lo), At(static_cast<std::uint32_t>(window_layout::kStack.hi)), &EngineOnWindow, &run))
        Fatal("start-up: the switch onto the main thread's placed stack, words 0x%08X..0x%08X in the window, failed "
              "(error %lu)",
              (unsigned)window_layout::kStack.lo, (unsigned)window_layout::kStack.hi, GetLastError());
    return run.code;
}
#endif

#if defined(BOF3X_BASED)
namespace bof3 {
namespace {
int EngineMainOnWindow(void* hinstance, const char* command_line, int show) {
#else
extern "C" __declspec(dllexport) int __cdecl Engine_Main(void* hinstance, const char* command_line, int show) {
#endif
    using namespace bof3;
    static bool entered = false;
    if (entered) Fatal("Engine_Main entered twice");
    entered = true;
    if (!IsExeHost()) Fatal("Engine_Main in the hosted build: only bof3x.exe's entry calls it");
    HandOffToLauncher();
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&Engine_Main), &module);
    Log("Engine_Main: hinstance %p, show %d, on thread %lu", hinstance, show, GetCurrentThreadId());
    // docs/code-page-audit.md section 4: the manifest asks for UTF-8; an older
    // Windows that ignores it shows here and behaves as the hosted build.
    Log("code page: GetACP() = %u%s", GetACP(), GetACP() == CP_UTF8 ? " (UTF-8, as the manifest asks)" : " (not UTF-8: the manifest's activeCodePage was not honoured)");

    RefuseHostedSwitches();
    Fence();
    CheckLayout();
    TrapStub();
    CopyData();
    Rebase();
    BindSlots();
    SoundSdl_Start();   // DIV-0201: the DirectSoundCreate slot 0x5C4014 to our Create, after BindSlots filled it (sound_sdl.h; design 4, 6.3)
    SetX87();

    Crash_Start(module);
    if (EnvSet("BOF3X_INPUT") || EnvSet("BOF3X_SELFTEST_ONLY")) {
        // An unattended run marks itself for tools/recipe_saves.py (dllmain.cpp).
        wchar_t name[64];
        std::swprintf(name, 64, L"Local\\bof3x_unattended_%lu", GetCurrentProcessId());
        CreateEventW(nullptr, TRUE, FALSE, name);
    }
    StateHash_SetImageBase(ImageBase());   // .data read at its place; a moved image's range folded
    StateHash_BeforeInjects(module);   // .data as the engine copied, moved and bound it
    InjectAll();
    StateHash_AfterInjects();
    StackWatch_Start();
    if (EnvSet("BOF3X_SELFTEST_ONLY")) {
        ExeIcon_SelfTest();   // DIV-0095: only with BOF3X_ICON_VRAM; .data (the icon table) is copied by now
        crt_rest::LogArenaHighMark("the self-test's end");
        Log("self-test only: done, ending the process");
        LogClose();
        TerminateProcess(GetCurrentProcess(), 0);
    }
    if (EnvSet("BOF3X_ICON_VRAM")) Log("DIV-0095    icon: BOF3X_ICON_VRAM is a self-test switch (BOF3X_SELFTEST_ONLY); ignored");
    CallTrace_Start(module);   // refused above when asked for; a no-op here otherwise
    WavDump_Start();   // BOF3X_WAV_DIR: after BindSlots filled 0x5C4014, before the latch (wav_dump.h)
    InputScript_Start();
    GapWatch_Start(module);   // BOF3X_GAPWATCH: after the recipe has read its addresses (gapwatch.h)
    draw_order::Start();
    write_watch::Start();   // BOF3X_WRITEWATCH (write_watch.h)
    stp_census::Start();
    SetUnhandledExceptionFilter(Unhandled);
    char* const line = PastProgramName(command_line);
    Log("Engine_Main: Game_WinMain(0x%p, null, \"%s\", %d) on the main thread", hinstance, line, show);
    const int code = Game_WinMain(hinstance, nullptr, line, show);
    GapWatch_Flush();
    Log("Engine_Main: Game_WinMain returned %d, the exit code", code);
    return code;
}
#if defined(BOF3X_BASED)
}  // namespace
}  // namespace bof3
#endif

// ExeFile_Present and ExeFile_Read: exe_file.cpp, portable.
