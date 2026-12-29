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

#include "audio/sound_sdl.h"
#include "bof3/symbols.gen.h"
#include "hook/bind.h"
#include "hook/crash.h"
#include "hook/exe_host_common.h"
#include "hook/exe_layout.h"
#include "hook/gapwatch.h"
#include "hook/host.h"
#include "hook/log.h"
#if defined(BOF3X_BASED)
#include "hook/exe_window.h"
#include "os/placed.h"
#elif defined(__x86_64__)
#error "exe_host.cpp: the x86-64 build is the based one since stage D (docs/wide-image-stage-d.md); the narrow 64-bit exe host is retired"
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
    // The PE32 bof3x.exe's header (host_win32.cpp DetectHost): this is the
    // 32-bit build's fence.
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

// --- 3 & 3a. Data and rebase: exe_host_common.cpp (ExeHost_CopyData, ExeHost_Rebase). ---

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
    if (!fn) Fatal("slots: %s has no %s (#%u) for the slot 0x%08X", s.dll, s.name ? s.name : "ordinal",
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
// docs/based-image-code-words.md 10.1 rules 1 and 2, 10.2), so its word is a
// 32-bit word of ours, as POSIX's BindSlots binds it (exe_host_posix.cpp), and
// the game calls through the slot as before -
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

// --- 5. Floating-point control word: exe_host_common.cpp (ExeHost_SetX87). ---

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
    if (ExeHost_EnvSet("BOF3X_LAUNCHER") || ExeHost_EnvSet("BOF3X_HANDOFF")) return;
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
// there, ImageBase() (0x400000), the 32-bit build's value and the
// based ELF's (magic_080.cpp, Game_WinMain), and the one reader that hands the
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
    ExeHost_CheckAchievementsAccount([](int code) {
        LogClose();
        TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
    });
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&Engine_Main), &module);
    Log("Engine_Main: hinstance %p, show %d, on thread %lu", hinstance, show, GetCurrentThreadId());
    // docs/code-page-audit.md section 4: the manifest asks for UTF-8; an older
    // Windows that ignores it shows here and behaves as the hosted build.
    Log("code page: GetACP() = %u%s", GetACP(), GetACP() == CP_UTF8 ? " (UTF-8, as the manifest asks)" : " (not UTF-8: the manifest's activeCodePage was not honoured)");

    ExeHost_RefuseHostedSwitches();
    Fence();
    CheckLayout();
    TrapStub();
    ExeHost_CopyData();
    ExeHost_Rebase();
    BindSlots();
    SoundSdl_Start();   // DIV-0201: the DirectSoundCreate slot 0x5C4014 to our Create, after BindSlots filled it (sound_sdl.h; design 4, 6.3)
    ExeHost_SetX87();

    Crash_Start(module);
    if (ExeHost_EnvSet("BOF3X_INPUT") || ExeHost_EnvSet("BOF3X_SELFTEST_ONLY")) {
        // An unattended run marks itself for tools/recipe_saves.py (dllmain.cpp).
        wchar_t name[64];
        std::swprintf(name, 64, L"Local\\bof3x_unattended_%lu", GetCurrentProcessId());
        CreateEventW(nullptr, TRUE, FALSE, name);
    }
    ExeHost_RunAfterInjects(module, [] {
        LogClose();
        TerminateProcess(GetCurrentProcess(), 0);
    });
    SetUnhandledExceptionFilter(Unhandled);
    char* const line = ExeHost_PastProgramName(command_line);
    Log("Engine_Main: Game_WinMain(%p, null, \"%s\", %d) on the main thread", hinstance, line, show);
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
