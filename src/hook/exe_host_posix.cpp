// The exe host's start-up on Linux: `main`, which does what Windows' loader,
// DllMain and Engine_Main do for bof3x.exe (docs/linux-round.md, "R3: what a
// Linux start-up needs from the PE host", and "B1 as run"). The order is
// src/hook/exe_host_steps.h's 25 steps; each is marked below by its number,
// with what it does on this system where that is not what Windows does.
// Where a step's code is exe_host.cpp's own (the switches refused, the data
// copied, the rebase, the x87 word, the command line), it is that code with
// the seam's calls in place of Windows': exe_host.cpp is a Windows file by
// design, and the two must be read side by side when either changes.
//
// There is no PE loader here. The ELF is the based image (the only Linux ELF
// since docs/wide-image-stage-d.md WD1-l; this file's narrow branches went
// with WD2-o): PIE, where the kernel puts it, above 4 GB
// (cmake/linux_target.cmake; docs/wide-image-stage-c.md, WC1-x), and nothing
// below reads its place but through image::g_ownBase, main's own measure.
// The image's span - Capcom's sections at their VAs, exe_layout.h - is mapped
// by this file's .preinit_array entry, before any initialiser of a library
// or of ours runs, at 0x400000 or at a developer's BOF3X_IMAGEBASE, with the
// main thread's stack at its Windows place (the reservations' table in
// "B1 as run"). `main` then moves the main thread onto that stack and runs
// the engine there, as Windows runs Engine_Main on the stack its header
// placed.
//
// The based build (BOF3X_BASED; docs/based-image-design.md 2.2 to 2.5): the
// same entry reserves first the window - 4 GB on a 4 GB boundary, no access,
// where every word of the game is a place as window + word - and opens the
// image, the stack and nothing else inside it at their words
// (hook/window_layout.h, the table of ranges); then the low fence, the native
// [64 KB, 4 GB) reserved no access, so that a word read as an address
// faults. The ELF is PIE, so the fence holds nothing of ours: what it finds
// held already (os::Fenced's `held`, step 8's line) is the loader's. The
// image's header page stays closed (bind.cpp's Mode() reads no memory there),
// and the main thread runs on the window's stack.
//
// The Windows builds do not compile this file's body; the Linux build adds
// it (tools/linux_probe/linux_tree.py, LINUX_ONLY).
//
// macOS (docs/macos-round.md 1.3, seams 2, 3, 7 and 12; wave M1, unit M1-h):
// the game is one Mach-O program, as on Linux one ELF. Mach-O has no
// .preinit_array, and dyld runs every shared library's initialisers before
// any of the program's, a file's own by priority and the files in link
// order (wave M0, M0-s, measured on the runner). So the entry is this file's
// constructor(101), PreInitFirst, and this file is the first linked into
// bof3x: its first initialiser is then the program's first. With SDL static
// (call 4) only the system's libraries run before it, and they place nothing
// of ours. The order is a fact of the link, so it is read back at run time:
// PreInitFirst finds the program's first initialiser in its Mach header, and
// main stops by name when it is not PreInitFirst, or when a shared library
// from the program's own folder was loaded (its initialisers ran first). The
// module's base is the Mach header (_mh_execute_header, as __ehdr_start on
// Linux), the build's identity its LC_UUID (os::ModuleBuildId). The load
// address (call 6): the launcher starts the game with ASLR off, and a game
// started any other way starts itself again so (os::FixLoadAddress); the
// slide that results is what the log says. On 16 KB pages .pool's last page
// reaches 0x1000 bytes past its end, which is opened and said (PreInit, row
// 1d; CheckLayout).
#ifndef _WIN32
#if !defined(BOF3X_BASED)
#error "the Linux ELF is the based image since docs/wide-image-stage-d.md WD1-l: this file has no narrow branch (WD2-o)"
#endif

#include <SDL3/SDL.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "audio/sound_sdl.h"
#include "bof3/rebase.gen.h"
#include "bof3/symbols.gen.h"
#include "common/cache_manifest.h"
#include "common/sha256.h"
#include "game/achievements/achievements.h"
#include "game/draw_pool_room.h"
#include "game/platform/game_window_native.h"
#include "game/rdata_consts.h"
#include "game/shell.h"
#include "hook/bind.h"
#include "hook/calltrace.h"
#include "hook/crash.h"
#include "hook/detour.h"
#include "hook/draw_order.h"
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
#include "hook/stp_census.h"
#include "hook/wav_dump.h"
#include "hook/window_layout.h"
#include "hook/write_watch.h"
#include "os/addr_window.h"
#include "os/fp_control.h"
#include "os/os.h"
#include "render/render_common.h"
#include "version.gen.h"
#if defined(__ANDROID__)
#include "hook/android_start.h"
#include "os/android.h"
#endif
#if defined(__APPLE__)
// dyld's image list and the Mach header (docs/macos-round.md seam 3): the
// program's own header, its slide, its initialiser sections, the images
// loaded with it; and the environment before main (seam 2).
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <mach-o/ldsyms.h>
#include <mach-o/loader.h>
#endif

// The names a start-up message gives the program's image and the system's
// list of images: the ELF and dl_iterate_phdr on Linux, the Mach-O program
// and dyld on macOS.
#if defined(__APPLE__)
#define BOF3X_SELF "program"
#define BOF3X_SELF_HEADER "the Mach header"
#define BOF3X_IMAGE_LIST "dyld"
#define BOF3X_MAP_LIST "the process's map"
#define BOF3X_BEFORE_ANY "before any initialiser of ours"
// The priority of the program's first initialiser, PreInitFirst: 101, the
// first a program may take. It orders this file's initialisers alone (M0-s);
// the file's place first in the link orders the program's.
#define BOF3X_MAC_FIRST_PRIORITY 101
#else
#define BOF3X_SELF "ELF"
#define BOF3X_SELF_HEADER "the ELF header"
#define BOF3X_IMAGE_LIST "dl_iterate_phdr"
#define BOF3X_MAP_LIST "/proc/self/maps"
#define BOF3X_BEFORE_ANY "before any initialiser"
#endif

#if !defined(__x86_64__) && !defined(__aarch64__)
#error "exe_host_posix.cpp: the Linux exe host is the 64-bit based build alone, written for x86-64 and ARM64 (step 15's floating-point check, os/fp_control.h)"
#endif

namespace bof3 {

namespace image {
std::uintptr_t g_ownBase = 0;   // image_base.h: the ELF's own base, step 5
std::uintptr_t g_window = 0;    // image_base.h: the window, step 1 (the .preinit_array entry)
std::uintptr_t g_imageAt = 0;   // image_base.h: g_window + ImageBase() - 0x400000, for the asm
}  // namespace image

static_assert(window::kRoomLo == window_layout::kRoom.lo && window::kRoomHi == window_layout::kRoom.hi,
              "the room of ours is the layout table's (image_base.h, hook/window_layout.h)");

namespace {

using namespace exe_layout;

void* At(std::uint32_t place) { return Wide(void*, place); }
void* Place(std::uint32_t va) { return At(Img(va)); }

bool EnvSet(const char* name) {
    char v[2];
    return os::GetEnv(name, v, sizeof v) > 0;
}

// --- 1. The reservations, before any initialiser ----------------------------

// The image's span on this system: Capcom's sections' extents, 0x400000 to
// the end of .pool. Windows' SizeOfImage reaches 0x98F000 with our own
// .text, .idata and .rsrc after .pool; here those are the ELF's, above 4 GB,
// and nothing of ours lies after .pool.
constexpr std::uint32_t kSpan = kOwnVa - kImageBase;
// The main thread's stack at its Windows place (docs/x64-build-design.md 7.1,
// the 1 MB reservation 0x60000..0x160000), with a guard under it: 16 KB, a
// whole page on 16 KB systems, closed with the window
// (docs/based-image-design.md 2.2, 2.5).
constexpr std::uint32_t kStackLo = 0x60000, kStackHi = 0x160000;
constexpr std::uint32_t kGuardLo = window_layout::kStackGuard.lo;
static_assert(kStackLo == window_layout::kStack.lo && kStackHi == window_layout::kStack.hi &&
                  window_layout::kStackGuard.hi == kStackLo,
              "the stack and its guard are the layout table's (hook/window_layout.h)");

// What the .preinit_array entry did, for steps 8 to 10 to report: the log is
// not open that early, and nothing there may Fatal with a message the player
// never sees. An errno of 0 is a range made.
struct Reserved {
    std::uint32_t base = 0;        // the image's base, from BOF3X_IMAGEBASE or 0x400000
    bool base_asked = false;       // BOF3X_IMAGEBASE set (SetHost checks it against `base`)
    int image_errno = -1;          // row 1 of the table
    int header_errno = -1;         // row 1a
    int commit_errno = -1;         // rows 1c and 1d
    int stack_errno = -1;          // row 3
    os::AddrWindow window;         // row 0: the window (os/addr_window.h)
    os::Fenced low;                // row 4: the low fence [64 KB, 4 GB)
#if defined(__APPLE__)
    std::uint32_t commit_end = 0;  // rows 1c, 1d: the word the commit opened to, .pool's end on a whole page
    std::uintptr_t first_init = 0; // the program's first initialiser as its Mach header lists it (seam 2)
    bool first_is_ours = false;    // it is PreInitFirst
#endif
};
Reserved g_reserved;

// A word as the native address a message names (RefuseRange): window + word.
std::uintptr_t Native(std::uint64_t word) {
    return image::g_window + word;
}

// The end of a run the memory walks reached (MemQuery's base + size, a native
// address) as a word, the last word for a run at or past the window's end:
// its distance from the window (below the window wraps high, so it ends the
// walk too).
std::uint32_t WordEnd(std::uintptr_t native) {
    const std::uintptr_t d = native - image::g_window;
    return d > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<std::uint32_t>(d);
}

// The image's base: BOF3X_IMAGEBASE when it names a base the 16 MB window
// holds at a 64 KB boundary, else 0x400000 - and a BOF3X_IMAGEBASE that is
// not a base SetHost refuses with its own sentence at step 2. Read from the
// environment block the loader hands the .preinit_array entry, not through
// getenv: the C library's environment pointer is not set yet that early
// (measured: os::GetEnv answered "unset" there with the variable set).
std::uint32_t BaseAsked(char** envp, bool* asked) {
    static const char kName[] = "BOF3X_IMAGEBASE=";
    const char* text = nullptr;
    for (char** e = envp; e && *e && !text; ++e)
        if (std::strncmp(*e, kName, sizeof kName - 1) == 0) text = *e + sizeof kName - 1;
    *asked = text != nullptr;
    if (!text || !*text) return kImageBase;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(text, &end, 0);
    if (!end || *end || v < 0x10000 || v % 0x10000 || v + kSpan > 0x1000000) return kImageBase;
    return static_cast<std::uint32_t>(v);
}

// Run by the dynamic loader before every initialiser of the program's and its
// libraries' (the ELF's DT_PREINIT_ARRAY; glibc's _dl_init calls it ahead of
// the libraries' constructors and the program's own): ImageBase() is set
// before any namespace-scope table that places an address is built, and the
// fixed ranges are made before anything else can map there. Only system
// calls and the variable's store: no allocation, no C++ library object.
// The ELF's own header, which the linker defines at the first loaded byte: in
// the PIE, the module's base, where the kernel put it. On macOS the Mach
// header the linker defines for a program (<mach-o/ldsyms.h>), the first byte
// of its __TEXT segment, where dyld put it.
#if !defined(__APPLE__)
extern "C" const char __ehdr_start[];
#endif

#if defined(__APPLE__)
// Apple silicon's page, 16 KB (wave M0, M0-c: sysconf on the macos-15 runner
// gave 16,384), the page window_layout.h lays the stack and its guard on.
// PreInit opens .game and .pool on whole pages of it; CheckLayout reads back
// that the system's page is not larger.
constexpr std::uint32_t kMacPage = 0x4000;
#endif

// The based entry: the ELF's own base, then the window first, then the image
// and the stack opened in it at their words (hook/window_layout.h), then the
// low fence. Inside the window nothing can collide - it was born no access
// and is ours whole - so each range is opened by a protection change
// (os::MemCommit), and what is not opened stays closed.
void PreInit(int, char**, char** envp) {
    Reserved& r = g_reserved;
    // image::g_ownBase before any initialiser: the four fuzz harnesses' tables
    // (area_, boss_, magic_, scenario_harness.cpp) key our functions by their
    // distance from it (HarnessKeyOf, code_word.h) at namespace scope. Set
    // in main alone, it read 0 there and the first start was a Fatal
    // (docs/wide-image-stage-c.md, WC2-s). main checks it against
    // dl_iterate_phdr's measure.
#if defined(__APPLE__)
    image::g_ownBase = reinterpret_cast<std::uintptr_t>(&_mh_execute_header);
#else
    image::g_ownBase = reinterpret_cast<std::uintptr_t>(__ehdr_start);
#endif
    r.base = BaseAsked(envp, &r.base_asked);
    SetImageBase(r.base);
    // Row 0: the window, and the two words the asm reads.
    r.window = os::ReserveAddrWindow();
    image::g_window = r.window.base;
    if (image::g_window == 0) return;   // step 8 names it; until then the room of ours refuses with its own sentence
    // Img(0) is the image's move, ImageBase() - 0x400000, a 32-bit difference
    // read signed as the narrow asm's movslq reads Bof3_ImageMove (a base below
    // 0x400000 moves down).
    image::g_imageAt = image::g_window + static_cast<std::int32_t>(Img(0));
    // Row 1: the image's span is the window's, closed already. Row 1a: the
    // header page stays closed (design 2.5). Rows 1c, 1d: .game and .pool
    // read-write, and the pool's stamp as make_exe.py writes it.
    r.image_errno = 0;
    r.header_errno = 0;
#if defined(__APPLE__)
    // On 16 KB pages (seam 12): .game begins on a page (0x5C4000) and .pool
    // ends inside one (0x987000), and the system opens a whole page or none -
    // mprotect rounds the length up to the page and refuses a start inside
    // one (EINVAL; both measured, M0-c). So the commit asks for the whole
    // pages it is given: to the next page edge, 0x988000 at the linked base,
    // with the reach's first 0x1000 bytes above .pool opened with .pool's last
    // page. A moved base is 64 KB-aligned (BaseAsked), so its edges are the
    // same. A start not on a page is refused here, by name at step 8.
    r.commit_end = (Img(kOwnVa) + kMacPage - 1) & ~(kMacPage - 1);
    if (Img(kGameVa) % kMacPage != 0)
        r.commit_errno = EINVAL;
    else
        r.commit_errno =
            os::MemCommit(Place(kGameVa), r.commit_end - Img(kGameVa), os::Prot::ReadWrite) ? 0 : (errno ? errno : EINVAL);
#else
    r.commit_errno = os::MemCommit(Place(kGameVa), kGameSize + kPoolSize, os::Prot::ReadWrite) ? 0 : (errno ? errno : EINVAL);
#endif
    if (r.commit_errno == 0) std::memcpy(Place(kPoolVa), draw_pool_room::kStamp, sizeof draw_pool_room::kStamp);
    // Row 2 goes: at a moved base the linked span is closed with the window.
    // Row 3: the stack read-write, its 16 KB guard left closed. A moved image
    // whose span would cover either is refused here, as the narrow build's
    // stack reservation refused it (EEXIST): inside the window the two would
    // not collide on their own.
    if (r.base < kStackHi && Img(kOwnVa) > kGuardLo)   // [base, the span's end) against [guard, stack end)
        r.stack_errno = EEXIST;
    else
        r.stack_errno = os::MemCommit(At(kStackLo), kStackHi - kStackLo, os::Prot::ReadWrite) ? 0 : (errno ? errno : EINVAL);
    // Row 4: the low fence, outside the window (design 2.4). Not on Android:
    // there the whole [64 KB, 4 GB) starves the runtime's own 32-bit maps
    // (N1-f, measured), and the start lays three word ranges after the log is
    // open (hook/android_start.cpp).
#if !defined(__ANDROID__)
    os::FenceRange(window_layout::kFenceLo, window_layout::kFenceHi, &r.low);
#endif
}

#if defined(__ANDROID__)
// Android (docs/android-round.md 1.3, seam 3; 9.3): the game is libmain.so,
// which SDL's activity loads in its onCreate, and bionic ignores a library's
// DT_PREINIT_ARRAY with no more than a logcat line. So the entry is the
// library's first constructor: the priority hook/android_start.h names, which
// the linker sorts ahead of every initialiser of ours that has none, whatever
// the link order (an .init_array.<priority> section; lld sorts them). What
// may run before it in the library is the runtime's own (libc++'s streams,
// priority 100; compiler-rt's CPU feature tests on AArch64, measured in the
// start probe's library), which place nothing; the libraries libmain.so
// needs (libSDL3.so, bionic's) are initialised before it and are not ours.
// tools/android_init_order.py reads the linked library and fails unless this
// is the first initialiser of ours in .init_array. No environment block
// reaches it here, and none is wanted: the start refuses BOF3X_IMAGEBASE by
// name, so the image's base is 0x400000 (BaseAsked with no block).
__attribute__((constructor(BOF3X_ANDROID_FIRST_PRIORITY), used)) void PreInitFirst() {
    PreInit(0, nullptr, nullptr);
}
#elif defined(__APPLE__)
// macOS (docs/macos-round.md seam 2; wave M0, M0-s, measured on the runner):
// dyld runs the program's initialisers after every shared library's, in the
// order the linker listed them - each file's by priority, the files in link
// order. A priority does not reach across files, and the compiler says
// nothing of it. So this file is the first linked into bof3x (the target's
// first source, cmake/macos_target.cmake), and its constructor(101) is then
// the program's first initialiser: it runs before the file's own C++
// initialisers too (M0-s: a file's constructors by priority, then its
// statics). Before it run the system's libraries alone - SDL is static and
// has no initialiser (call 4) - and none places anything of ours.
//
// The order is a fact of the link that a reordered source list breaks
// without a word, so it is read back here and not assumed: the first entry of
// the first initialiser section of the program's Mach header, in load-command
// order as dyld walks them - __init_offsets (S_INIT_FUNC_OFFSETS: 32-bit
// offsets from the header, which ld64 writes in place of __mod_init_func:
// M0-s saw 28 bytes for seven initialisers) or __mod_init_func
// (S_MOD_INIT_FUNC_POINTERS: pointers, fixed up before any initialiser
// runs). main stops by name when it is not PreInitFirst. Load commands and
// one dyld call: no allocation.
std::uintptr_t FirstInitialiser() {
    const mach_header_64* const mh = &_mh_execute_header;
    const std::uintptr_t header = reinterpret_cast<std::uintptr_t>(mh);
    const std::intptr_t slide = _dyld_get_image_vmaddr_slide(0);   // image 0 is the program
    const auto* lc = reinterpret_cast<const load_command*>(mh + 1);
    for (std::uint32_t i = 0; i < mh->ncmds; ++i) {
        if (lc->cmd == LC_SEGMENT_64) {
            const auto* seg = reinterpret_cast<const segment_command_64*>(lc);
            const auto* sec = reinterpret_cast<const section_64*>(seg + 1);
            for (std::uint32_t s = 0; s < seg->nsects; ++s) {
                const std::uint32_t type = sec[s].flags & SECTION_TYPE;
                if (sec[s].size == 0 || (type != S_INIT_FUNC_OFFSETS && type != S_MOD_INIT_FUNC_POINTERS)) continue;
                const std::uintptr_t at = static_cast<std::uintptr_t>(sec[s].addr + slide);
                if (type == S_INIT_FUNC_OFFSETS) return header + *reinterpret_cast<const std::uint32_t*>(at);
                return *reinterpret_cast<const std::uintptr_t*>(at);
            }
        }
        lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize);
    }
    return 0;
}

// The window first, as on Linux; the environment is the C library's, which
// libSystem's initialiser set before any of the program's ran
// (_NSGetEnviron, the program's environ).
__attribute__((constructor(BOF3X_MAC_FIRST_PRIORITY), used)) void PreInitFirst() {
    Reserved& r = g_reserved;
    r.first_init = FirstInitialiser();
    r.first_is_ours = r.first_init == reinterpret_cast<std::uintptr_t>(&PreInitFirst);
    if (!r.first_is_ours)   // main says it in the log and stops; this line is for a start that dies first
        std::fputs("bof3x: the program's first initialiser is not exe_host_posix.cpp's PreInitFirst: the window was "
                   "mapped after another initialiser of ours ran (docs/macos-round.md seam 2)\n",
                   stderr);
    PreInit(0, nullptr, *_NSGetEnviron());
}
#else
__attribute__((section(".preinit_array"), used)) void (*g_preinit)(int, char**, char**) = &PreInit;
#endif

[[noreturn]] void RefuseRange(const char* what, std::uintptr_t lo, std::uintptr_t hi, int error) {
    const std::string held = os::MemHolders(lo, hi);
    Fatal("start-up: %s, 0x%llX..0x%llX, could not be mapped (errno %d, %s); what holds it now (" BOF3X_MAP_LIST "):\n%s", what,
          static_cast<unsigned long long>(lo), static_cast<unsigned long long>(hi), error, std::strerror(error),
          held.empty() ? "(nothing: it was taken and given back, or the system refused it)" : held.c_str());
}

// --- 7. The switches that need Capcom's code (exe_host.cpp's) ---------------

void RefuseHostedSwitches() {
    if (EnvSet("BOF3X_ORIGINAL"))
        Fatal("BOF3X_ORIGINAL is set: the A/B switch runs Capcom's code, which bof3x does not map. "
              "The hosted build is Windows' alone (bof3x-launcher --host bof3 there).");
    if (EnvSet("BOF3X_SHADOW"))
        Fatal("BOF3X_SHADOW is set: the shadow fuzz clones Capcom's code, which bof3x does not map. "
              "The hosted build is Windows' alone (bof3x-launcher --host bof3 there).");
    char mp3[16] = {};
    if (os::GetEnv("BOF3X_MP3", mp3, sizeof mp3) && std::strcmp(mp3, "original") == 0)
        Fatal("BOF3X_MP3=original: Capcom's MP3 decoder is not mapped in bof3x (DIV-0091). "
              "The hosted build is Windows' alone (bof3x-launcher --host bof3 there).");
    if (EnvSet("BOF3X_MP3_COMPARE"))
        Fatal("BOF3X_MP3_COMPARE is set: the comparison runs Capcom's MP3 decoder, which bof3x does not map "
              "(DIV-0091). The hosted build is Windows' alone (bof3x-launcher --host bof3 there).");
    if (EnvSet("BOF3X_CALLTRACE"))
        Fatal("BOF3X_CALLTRACE is set: the call trace counts calls into Capcom's code, and bof3x maps none "
              "(.stub is the no-access trap). The hosted build is Windows' alone.");
}

// --- 8. The fence: the reservations reported --------------------------------

// The largest free run below 16 MB (exe_host.cpp LogLowFreeRun's measure),
// in words. The based build's window holds no free run - every word is ours,
// closed or opened - so there the measure is the largest closed run below word
// 16 MB outside the image's span: the room a moved image could take.
void LogLowFreeRun() {
    std::uint32_t best = 0, best_at = 0;
    const auto consider = [&](std::uint32_t lo, std::uint32_t hi) {
        if (hi > lo && hi - lo > best) best = hi - lo, best_at = lo;
    };
    for (std::uint32_t a = 0x10000; a < 0x1000000;) {
        os::MemInfo m;
        if (!os::MemQuery(At(a), &m)) break;
        std::uint32_t r_hi = WordEnd(m.base + m.size);
        if (r_hi > 0x1000000 || r_hi <= a) r_hi = 0x1000000;
        if (m.state == os::MemState::Reserved) {
            const std::uint32_t img_lo = ImageBase(), img_hi = ImageBase() + kSpan;
            consider(a, r_hi < img_lo ? r_hi : img_lo);
            consider(a > img_hi ? a : img_hi, r_hi);
        }
        a = r_hi;
    }
    Log("window: the largest closed run below word 16 MB outside the image's span is 0x%X bytes at word 0x%08X (the "
        "image takes 0x%X)",
        (unsigned)best, (unsigned)best_at, (unsigned)kSpan);
}

// Row 0 refused: nothing of the game can be placed (main and step 8 call it).
void RefuseWindow() {
    const Reserved& r = g_reserved;
    if (image::g_window != 0) return;
    Fatal("start-up: the window, 4 GB on a 4 GB boundary, could not be reserved: 8 GB with no access was refused at "
          "each hint 32 TB, 256 GB, 4 GB and none (errno %d, %s; docs/based-image-design.md 2.1)",
          r.window.error, std::strerror(r.window.error));
}

void Fence() {
    const Reserved& r = g_reserved;
    RefuseWindow();
    if (r.image_errno != 0) RefuseRange("the image's span (row 1)", Native(ImageBase()), Native(ImageBase() + kSpan), r.image_errno);
    if (r.header_errno != 0)   // 0x1000: the PE header's own size (kStubVa - kImageBase), not the system's page
        RefuseRange("the image's header page (row 1a)", Native(ImageBase()), Native(ImageBase() + 0x1000), r.header_errno);
#if defined(__APPLE__)
    if (r.commit_errno != 0 && Img(kGameVa) % kMacPage != 0)
        Fatal("start-up: the image's .game, word 0x%08X, does not begin on a 16 KB page, and the system opens whole "
              "pages alone (docs/macos-round.md seam 12)",
              (unsigned)Img(kGameVa));
    if (r.commit_errno != 0)
        RefuseRange("the image's .game and .pool on whole 16 KB pages (rows 1c, 1d)", Native(Img(kGameVa)),
                    Native(r.commit_end), r.commit_errno);
#else
    if (r.commit_errno != 0)
        RefuseRange("the image's .game and .pool (rows 1c, 1d)", Native(Img(kGameVa)), Native(Img(kPoolVa + kPoolSize)),
                    r.commit_errno);
#endif
    if (r.stack_errno != 0)
        RefuseRange("the main thread's stack at its Windows place (row 3)", Native(kGuardLo), Native(kStackHi), r.stack_errno);
    LogLowFreeRun();
    Log("window: 4 GB at 0x%llX..0x%llX (the hint 0x%llX), on a 4 GB boundary, reserved no access by the start-up "
        BOF3X_BEFORE_ANY "; opened in it: .game and .pool at words 0x%08X..0x%08X, the main thread's stack "
        "0x%08X..0x%08X; closed: the header page and .stub 0x%08X..0x%08X, the stack's 16 KB guard, every other word "
        "(the room of ours, the code tokens and the arena open as they are taken: docs/based-image-design.md 2.2, "
        "hook/window_layout.h)",
        static_cast<unsigned long long>(image::g_window), static_cast<unsigned long long>(Native(window_layout::kWindowBytes)),
        static_cast<unsigned long long>(r.window.hint), (unsigned)Img(kGameVa), (unsigned)Img(kPoolVa + kPoolSize),
        (unsigned)kStackLo, (unsigned)kStackHi, (unsigned)ImageBase(), (unsigned)Img(kStubVa + kStubSize));
#if defined(__ANDROID__)
    Log("fence: no low fence [0x%llX, 4 GB) on Android: the start laid three word ranges and logged them "
        "(hook/android_start.cpp)",
        static_cast<unsigned long long>(window_layout::kFenceLo));
#elif defined(__APPLE__)
    // Seam 6: no fence to reserve; the program's __PAGEZERO holds the native
    // [64 KB, 4 GB) with no access, and FenceRange tested that it does
    // (os/addr_window.h). A word read as an address there faults (SIGSEGV,
    // M0-c). Not held: a stop by name, as the window's own refusal.
    if (r.low.error == ERANGE)
        Fatal("fence: the program's __PAGEZERO, 0x%llX..0x%llX, does not hold the native [0x%llX, 4 GB), so a word read "
              "as an address there may not fault (docs/macos-round.md seam 6; the linker's default __PAGEZERO is 4 GB)",
              static_cast<unsigned long long>(r.low.pagezero_lo), static_cast<unsigned long long>(r.low.pagezero_hi),
              static_cast<unsigned long long>(window_layout::kFenceLo));
    if (r.low.error == EADDRINUSE)
        Fatal("fence: a region at 0x%llX is mapped inside the native [0x%llX, 4 GB), which the program's __PAGEZERO "
              "0x%llX..0x%llX should hold whole (docs/macos-round.md seam 6)",
              static_cast<unsigned long long>(r.low.in_use), static_cast<unsigned long long>(window_layout::kFenceLo),
              static_cast<unsigned long long>(r.low.pagezero_lo), static_cast<unsigned long long>(r.low.pagezero_hi));
    if (r.low.error != 0)
        Fatal("fence: the test of the native [0x%llX, 4 GB) failed (errno %d, %s; docs/macos-round.md seam 6)",
              static_cast<unsigned long long>(window_layout::kFenceLo), r.low.error, std::strerror(r.low.error));
    Log("fence: no low fence to reserve on macOS: the program's __PAGEZERO 0x%llX..0x%llX holds the native [0x%llX, "
        "4 GB) with no access, and nothing else is mapped there (docs/macos-round.md seam 6)",
        static_cast<unsigned long long>(r.low.pagezero_lo), static_cast<unsigned long long>(r.low.pagezero_hi),
        static_cast<unsigned long long>(window_layout::kFenceLo));
#else
    if (r.low.error != 0)
        Log("fence: the low fence [0x%llX, 4 GB) was NOT completed: %llu bytes reserved no access before the system "
            "refused (errno %d, %s); a word read as a native address there may not fault (docs/based-image-design.md "
            "2.4)",
            static_cast<unsigned long long>(window_layout::kFenceLo), static_cast<unsigned long long>(r.low.bytes),
            r.low.error, std::strerror(r.low.error));
    else
        Log("fence: the low fence [0x%llX, 4 GB) reserved no access before any initialiser: 0x%llX bytes; 0x%llX bytes "
            "held already by what the loader mapped there, left as they were (docs/based-image-design.md 2.4)",
            static_cast<unsigned long long>(window_layout::kFenceLo), static_cast<unsigned long long>(r.low.bytes),
            static_cast<unsigned long long>(r.low.held));
#endif
    if (Img(0) != 0)   // the image's move: a developer's BOF3X_IMAGEBASE
        Log("window: the image at word 0x%08X, moved from 0x%08X: the linked span 0x%08X..0x%08X is closed with the "
            "window",
            (unsigned)ImageBase(), (unsigned)kImageBase, (unsigned)kImageBase, (unsigned)(kImageBase + kSpan));
}

// --- 9. The layout: the start-up's own mapping read back ---------------------

// Each part of [va, va + size) as row 1 of the table made it: `writable`
// committed read-write and not executable, else reserved with no access. No
// MEM_IMAGE here: the mapping is anonymous and private.
void CheckSection(const char* name, std::uint32_t va, std::uint32_t size, bool writable) {
    for (std::uint32_t a = Img(va); a < Img(va) + size;) {
        os::MemInfo m;
        if (!os::MemQuery(At(a), &m)) Fatal("layout: MemQuery(0x%08X) failed, errno %u", (unsigned)a, os::LastError());
        const bool ok = writable ? m.state == os::MemState::Committed && m.readable && m.writable && !m.executable
                                 : m.state == os::MemState::Reserved;
        if (!ok || !m.is_private)
            Fatal("layout: %s at 0x%08X (VA 0x%08X) is not the start-up's %s mapping (state %u, r%u w%u x%u, private %u)",
                  name, (unsigned)a, (unsigned)(a - Img(va) + va), writable ? "read-write" : "no-access",
                  (unsigned)m.state, m.readable, m.writable, m.executable, m.is_private);
        const std::uint32_t next = WordEnd(m.base + m.size);
        if (next <= a) Fatal("layout: MemQuery(0x%08X) answered an empty run", (unsigned)a);
        a = next;
    }
}

void CheckLayout() {
    CheckSection("the header page", kImageBase, 0x1000, false);   // closed (design 2.5); the PE header's own 0x1000, not the system's page
    CheckSection(".stub", kStubVa, kStubSize, false);
    CheckSection(".game", kGameVa, kGameSize, true);
    CheckSection(".pool", kPoolVa, kPoolSize, true);
#if defined(__APPLE__)
    // Seam 12: the words PreInit opened past .pool to its page's end, read
    // back - read-write to commit_end, the run's end there, and closed from
    // it. A page larger than 16 KB ends the run elsewhere and stops here.
    {
        const std::uint32_t own = Img(kOwnVa);
        os::MemInfo m;
        if (g_reserved.commit_end > own) {
            if (!os::MemQuery(At(own), &m)) Fatal("layout: MemQuery(0x%08X) failed, errno %u", (unsigned)own, os::LastError());
            if (m.state != os::MemState::Committed || !m.readable || !m.writable || m.executable ||
                WordEnd(m.base + m.size) != g_reserved.commit_end)
                Fatal("layout: the words 0x%08X..0x%08X past .pool are not the start-up's read-write run to the 16 KB "
                      "page's end (state %u, r%u w%u x%u, the run ends at word 0x%08X): the system's page is not 16 KB "
                      "(docs/macos-round.md seam 12)",
                      (unsigned)own, (unsigned)g_reserved.commit_end, (unsigned)m.state, m.readable, m.writable,
                      m.executable, (unsigned)WordEnd(m.base + m.size));
        }
        if (!os::MemQuery(At(g_reserved.commit_end), &m))
            Fatal("layout: MemQuery(0x%08X) failed, errno %u", (unsigned)g_reserved.commit_end, os::LastError());
        if (m.state != os::MemState::Reserved)
            Fatal("layout: the reach at word 0x%08X, past .pool's last 16 KB page, is not closed (state %u, r%u w%u x%u)",
                  (unsigned)g_reserved.commit_end, (unsigned)m.state, m.readable, m.writable, m.executable);
        Log("layout: on 16 KB pages .pool's last page runs to word 0x%08X: the 0x%X bytes of the reach at words "
            "0x%08X..0x%08X are read-write with it, and a stray word there does not fault (the header page's case, "
            "docs/based-image-design.md 2.5); closed from 0x%08X",
            (unsigned)g_reserved.commit_end, (unsigned)(g_reserved.commit_end - own), (unsigned)own,
            (unsigned)g_reserved.commit_end, (unsigned)g_reserved.commit_end);
    }
#endif
    Log("layout: .stub 0x%08X +0x%X no access, .game 0x%08X +0x%X RW, .pool 0x%08X +0x%X RW, as exe_layout.h (VAs; the "
        "image at 0x%08X, an anonymous mapping of the start-up's)",
        (unsigned)kStubVa, (unsigned)kStubSize, (unsigned)kGameVa, (unsigned)kGameSize, (unsigned)kPoolVa,
        (unsigned)kPoolSize, (unsigned)ImageBase());
}

// --- 10. The trap -----------------------------------------------------------

// .stub was never made accessible on this system (row 1b); this is
// exe_host.cpp's TrapStub all the same - the protection set and read back -
// so the trap does not rest on the mapping's first state alone.
void TrapStub() {
    if (!os::MemProtect(Place(kStubVa), kStubSize, os::Prot::None))
        Fatal("stub: MemProtect(.stub, no access) failed, errno %u", os::LastError());
    for (std::uint32_t a = Img(kStubVa); a < Img(kStubVa) + kStubSize;) {
        os::MemInfo m;
        if (!os::MemQuery(At(a), &m)) Fatal("stub: MemQuery(0x%08X) failed, errno %u", (unsigned)a, os::LastError());
        if (m.readable || m.writable || m.executable) Fatal("stub: 0x%08X is still accessible after the change", (unsigned)a);
        a = WordEnd(m.base + m.size);
    }
    Log("stub: .stub 0x%08X..0x%08X (VA 0x%08X..0x%08X) is no-access: the trap for a code value that is not bound",
        (unsigned)Img(kStubVa), (unsigned)Img(kStubVa + kStubSize), (unsigned)kStubVa, (unsigned)(kStubVa + kStubSize));
}

// --- 11. The data (exe_host.cpp's OpenExe and CopyData) ----------------------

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
    std::error_code ec;
    const std::filesystem::path dir = std::filesystem::current_path(ec);
    if (ec) Fatal("data: the current directory is unusable (%s)", ec.message().c_str());
    const std::filesystem::path path = dir / "BOF3.exe";
    const std::string shown = path.string();
    if (!std::filesystem::is_regular_file(path, ec)) {
        if (!EnvSet("BOF3X_EXEIMAGE"))
            Fatal("data: BOF3X_EXEFILE=1, no BOF3.exe in %s and BOF3X_EXEIMAGE unset. bof3x runs with the game's "
                  "directory as its current directory (bof3x-launcher starts it so); .data comes from the player's own "
                  "BOF3.exe there, or from the cache BOF3X_EXEIMAGE names.", dir.string().c_str());
        Log("data: BOF3X_EXEFILE=1 but no BOF3.exe in %s: .data from BOF3X_EXEIMAGE's cache, nothing read from "
            "the file, and the checks against it skipped", dir.string().c_str());
        return;
    }

    // The hash before any byte of the file is used.
    std::string sha, why;
    if (!bof3x::Sha256Hex(path.wstring().c_str(), sha, why)) Fatal("data: cannot hash %s: %s", shown.c_str(), why.c_str());
    if (sha != image::kSha256)
        Fatal("data: %s is not the build this project targets (sha256 %s, expected %s). Every address is specific to "
              "that one file; refusing to start.", shown.c_str(), sha.c_str(), image::kSha256);
    if (!exe_file::Open(path)) Fatal("data: cannot open %s, errno %u", shown.c_str(), os::LastError());
    Log("data: %s, sha256 %s (the build symbols.toml describes)", shown.c_str(), sha.c_str());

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
    const auto* game = static_cast<const std::uint8_t*>(Place(kGameVa));
    for (std::uint32_t i = 0; i < kGameSize; ++i)
        if (game[i]) Fatal("data: .game is not zero at VA 0x%08X before the copy", (unsigned)(kGameVa + i));
    rdata::Map();
    const bool from_cache = ExeImage_Source(Place(kDataVa), kDataVa, kDataBytes, kBssEnd);
    if (!from_cache) {   // only under BOF3X_EXEFILE=1 with the file opened (OpenExe)
        if (!exe_file::IsOpen()) Fatal("data: no .data source: neither BOF3X_EXEIMAGE's image nor an opened BOF3.exe");
        exe_file::ReadAt(exe_file::Data().raw, Place(kDataVa), kDataBytes, ".data");
    }
    Shell_MapDefaultKeys();
    ExeImage_LayOptTables(Place(kDataVa), kDataVa, kDataBytes);   // DIV-0111: a BOF3X_OPT layer's part
    ExeImage_LogMapped(Place(kDataVa), kDataBytes);
    ExeImage_CompareWithFile();
    for (std::uint32_t a = kDataVa + kDataBytes; a < kGameVa + kGameSize; ++a)
        if (*static_cast<const std::uint8_t*>(Place(a))) Fatal("data: .bss is not zero at VA 0x%08X after the copy", (unsigned)a);
    Log("data: .rdata 0x%08X + 0x%X bytes the engine's (none from the file), .data 0x%08X + 0x%X bytes from %s; .bss "
        "zero 0x%08X..0x%08X (virtual end 0x%08X)",
        (unsigned)kRdataVa, (unsigned)kRdataBytes, (unsigned)kDataVa, (unsigned)kDataBytes,
        from_cache ? "BOF3X_EXEIMAGE's data.bin" : "the file", (unsigned)(kDataVa + kDataBytes),
        (unsigned)(kGameVa + kGameSize), (unsigned)kBssEnd);
}

// --- 12. The rebase (exe_host.cpp's, unchanged) ------------------------------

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
        "(a token each, which the lookup turns into our function: bind.cpp) and %u to the trap (no function of ours: design 4.2)",
        rebase::kRunCount, words[rebase::kData], words[rebase::kBss], words[rebase::kRdata], words[rebase::kText],
        rebase::kNotMoved, (unsigned)move, (unsigned)ImageBase(), bound, trapped);
}

// --- 13. The import slots: a function of ours for each -----------------------

// What src/ calls through BOF3.exe's import slots (exe_host.cpp kSlots): no
// system library of this one holds any of them, so each slot gets a function
// of ours with the Windows function's meaning on this system. Declared
// as their callers' pointer types are (on x86-64 and ARM64 the system's one
// convention either way). Each slot holds the own page's token for its
// function (Bind_ImportThunk; no thunk is written), as on 64-bit Windows.

constexpr std::uint32_t kWaitObject0 = 0, kWaitTimeout = 0x102, kWaitFailed = 0xFFFFFFFFu, kInfinite = 0xFFFFFFFFu;
constexpr int kDriveNoRootDir = 1;   // DRIVE_NO_ROOT_DIR
constexpr int kIdOk = 1;             // IDOK
constexpr unsigned kMbTypeMask = 0xF, kMbIconMask = 0xF0, kMbIconHand = 0x10;
const std::uintptr_t kCurrentProcess = ~static_cast<std::uintptr_t>(0);   // GetCurrentProcess()'s pseudo handle

// DSOUND #1, DirectSoundCreate: SoundSdl_Start (step 14) puts our Create in
// this slot straight after, on this build whatever BOF3X_OFF says
// (sound_sdl.cpp: the 64-bit build has no DirectSound path). Reached, this
// would be a call no system can answer.
long SlotDirectSoundCreate(const void*, void**, void*) {
    Fatal("DirectSoundCreate was called through its import slot 0x5C4014, which SoundSdl_Start binds to SDL3's output: "
          "this system has no DirectSound");
}

// GDI32's three: Display_TextOut's (d3d.cpp), on a device context the back
// buffer's GetDC hands out - which the renderer's surfaces refuse
// (render_shim.cpp, slot 17 of a surface: a Fatal), so no device context
// reaches these. This system has no GDI to draw with.
[[noreturn]] void NoGdi(const char* name, std::uint32_t slot) {
    Fatal("GDI32's %s was called through its import slot 0x%08X, but this system has no GDI and the renderer hands out "
          "no device context (render_shim.cpp's GetDC refuses)", name, (unsigned)slot);
}
std::uint32_t SlotSetTextColor(void*, std::uint32_t) { NoGdi("SetTextColor", 0x5C4020); }
int SlotSetBkMode(void*, int) { NoGdi("SetBkMode", 0x5C4024); }
int SlotTextOutA(void*, int, int, const char*, int) { NoGdi("TextOutA", 0x5C4028); }

// GetTickCount: milliseconds since the system started, its low 32 bits
// (os::TickMs32, the monotonic clock; DIV-0022's GameClock_Inject puts the
// game's own clock over the slot after this, as on Windows).
std::uint32_t SlotGetTickCount() { return os::TickMs32(); }

// CreateEventA, CloseHandle, MsgWaitForMultipleObjects: the music's two
// position notifications (music.cpp, sound_callees.h). The handle is an
// os::Event, the object sound_sdl.cpp's mixer sets (os/event.h).
void* SlotCreateEventA(void* attributes, int manual, int initial, const char* name) {
    if (attributes || name)
        Fatal("CreateEventA through its import slot with %s: only an unnamed event with no attributes is served here",
              name ? "a name" : "security attributes");
    return os::EventCreate(manual != 0, initial != 0);
}

int SlotCloseHandle(void* handle) {
    if (!handle) return 0;
    os::EventClose(handle);
    return 1;
}

// Any of `count` events, in index order as Windows answers: the first set
// one is taken and its index returned; none within `ms`, WAIT_TIMEOUT. No
// thread message queue exists here, so the "input in the queue" answer
// (WAIT_OBJECT_0 + count) never comes: the window's events are SDL's,
// pumped by the frame loop. Waiting for all at once is not served.
unsigned SlotMsgWaitForMultipleObjects(unsigned count, void* const* handles, int all, unsigned ms, unsigned) {
    if (all) Fatal("MsgWaitForMultipleObjects through its import slot with bWaitAll: not served here");
    if (count == 0 || count > 64 || !handles) return kWaitFailed;
    const std::uint64_t deadline = os::TickMs64() + ms;
    for (;;) {
        for (unsigned i = 0; i < count; ++i) {
            const os::WaitResult w = os::EventWait(handles[i], 0);
            if (w == os::WaitResult::Signalled) return kWaitObject0 + i;
            if (w == os::WaitResult::Failed) return kWaitFailed;
        }
        if (ms == 0 || (ms != kInfinite && os::TickMs64() >= deadline)) return kWaitTimeout;
        // A millisecond's sleep on the first: set meanwhile, it is the lowest
        // index set, which is what Windows answers too.
        const os::WaitResult w = os::EventWait(handles[0], 1);
        if (w == os::WaitResult::Signalled) return kWaitObject0;
        if (w == os::WaitResult::Failed) return kWaitFailed;
    }
}

// GetDriveTypeA: Disc_Probe (file.cpp) asks it of "C:\" .. "L:\" when the
// local movie does not open. This system has no drive letters: every such
// root is DRIVE_NO_ROOT_DIR, so no drive is a CD-ROM drive.
unsigned SlotGetDriveTypeA(const char*) { return kDriveNoRootDir; }

// Step 17's marker, kept so that an orderly end gives its name back: on this
// system the name is a semaphore under /dev/shm that outlives the process
// until it is unlinked (os::CloseNamedEvent). A Fatal or a signal still leaves
// it; the next process with that number unlinks it before it makes its own.
os::NamedEvent* g_unattendedMarker = nullptr;
void CloseUnattendedMarker() {
    if (g_unattendedMarker) os::CloseNamedEvent(g_unattendedMarker);
    g_unattendedMarker = nullptr;
}

// ExitProcess: the log closed and the process ended with the code, the other
// threads not waited for (Windows ends them before the detach).
void SlotExitProcess(std::uint32_t code) {
    Log("exit: ExitProcess(%u) through its import slot", (unsigned)code);
    CloseUnattendedMarker();
    LogClose();
    std::fflush(nullptr);
#if defined(__ANDROID__)
    os::ExitFileWrite(static_cast<int>(code));   // the harness's exit file (os/android.h)
#endif
    std::_Exit(static_cast<int>(code));
}

// TerminateProcess: of this process (GetCurrentProcess()'s pseudo handle),
// at once with the code; no other process's handle exists here.
int SlotTerminateProcess(void* process, std::uint32_t code) {
    if (reinterpret_cast<std::uintptr_t>(process) != kCurrentProcess)
        Fatal("TerminateProcess through its import slot of a process that is not this one (%p)", process);
    CloseUnattendedMarker();
    LogClose();
#if defined(__ANDROID__)
    os::ExitFileWrite(static_cast<int>(code));   // the harness's exit file (os/android.h)
#endif
    std::_Exit(static_cast<int>(code));
}

// PostQuitMessage: the thread's quit message, put in the window's queue
// (game_window.cpp Pump hands Got::Quit to the loop as WM_QUIT).
void SlotPostQuitMessage(int code) { game_window::Post({game_window::Got::Quit, code, 0}); }

// IntersectRect: USER32's, exactly - right and bottom exclusive, an empty
// rectangle intersects nothing, and no intersection empties the result.
struct Rect32 {
    std::int32_t left, top, right, bottom;
};
int SlotIntersectRect(Rect32* out, const Rect32* a, const Rect32* b) {
    const Rect32 r{a->left > b->left ? a->left : b->left, a->top > b->top ? a->top : b->top,
                   a->right < b->right ? a->right : b->right, a->bottom < b->bottom ? a->bottom : b->bottom};
    if (r.left >= r.right || r.top >= r.bottom) {
        *out = {0, 0, 0, 0};
        return 0;
    }
    *out = r;
    return 1;
}

// MessageBoxA: SDL3's message box, over the game's window when it is one,
// its one button OK; IDOK when read, 0 (MessageBoxA's failure) when no box
// could be shown. The game asks for MB_OK boxes alone; another button set
// has no answer here to give.
int SlotMessageBoxA(void* hwnd, const char* text, const char* caption, unsigned type) {
    if (type & kMbTypeMask) Fatal("MessageBoxA through its import slot with buttons 0x%X: only MB_OK is served here", type & kMbTypeMask);
    Log("MessageBoxA: \"%s\": %s", caption ? caption : "", text ? text : "");
    SDL_Window* parent = hwnd ? SDL_GetWindowFromID(static_cast<SDL_WindowID>(reinterpret_cast<std::uintptr_t>(hwnd))) : nullptr;
    const SDL_MessageBoxFlags flags = (type & kMbIconMask) == kMbIconHand ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION;
    if (!SDL_ShowSimpleMessageBox(flags, caption ? caption : "", text ? text : "", parent)) {
        Log("MessageBoxA: SDL_ShowSimpleMessageBox failed: %s", SDL_GetError());
        return 0;
    }
    return kIdOk;
}

struct Slot {
    std::uint32_t at;
    const char* dll;
    const char* name;
    const void* ours;
};
const Slot kSlots[] = {
    {0x5C4014, "DSOUND.dll", "#1 DirectSoundCreate", reinterpret_cast<const void*>(&SlotDirectSoundCreate)},
    {0x5C4020, "GDI32.dll", "SetTextColor", reinterpret_cast<const void*>(&SlotSetTextColor)},
    {0x5C4024, "GDI32.dll", "SetBkMode", reinterpret_cast<const void*>(&SlotSetBkMode)},
    {0x5C4028, "GDI32.dll", "TextOutA", reinterpret_cast<const void*>(&SlotTextOutA)},
    {0x5C407C, "KERNEL32.dll", "GetTickCount", reinterpret_cast<const void*>(&SlotGetTickCount)},
    {0x5C4080, "KERNEL32.dll", "CreateEventA", reinterpret_cast<const void*>(&SlotCreateEventA)},
    {0x5C4084, "KERNEL32.dll", "CloseHandle", reinterpret_cast<const void*>(&SlotCloseHandle)},
    {0x5C4088, "KERNEL32.dll", "GetDriveTypeA", reinterpret_cast<const void*>(&SlotGetDriveTypeA)},
    {0x5C40B8, "KERNEL32.dll", "ExitProcess", reinterpret_cast<const void*>(&SlotExitProcess)},
    {0x5C4114, "KERNEL32.dll", "TerminateProcess", reinterpret_cast<const void*>(&SlotTerminateProcess)},
    {0x5C4158, "USER32.dll", "PostQuitMessage", reinterpret_cast<const void*>(&SlotPostQuitMessage)},
    {0x5C4164, "USER32.dll", "MsgWaitForMultipleObjects", reinterpret_cast<const void*>(&SlotMsgWaitForMultipleObjects)},
    {0x5C4168, "USER32.dll", "IntersectRect", reinterpret_cast<const void*>(&SlotIntersectRect)},
    {0x5C4174, "USER32.dll", "MessageBoxA", reinterpret_cast<const void*>(&SlotMessageBoxA)},
};
constexpr unsigned kSlotCount = sizeof kSlots / sizeof kSlots[0];

// exe_host.cpp's 64-bit BindSlots with ours for Windows': every slot word the
// own page's token, every token's target the function, and GetTickCount
// called through the slot's word.
void BindSlots() {
    std::uint32_t thunk[kSlotCount];
    for (unsigned i = 0; i < kSlotCount; ++i) {
        thunk[i] = Bind_ImportThunk(i, kSlots[i].ours);
        std::memcpy(Place(kSlots[i].at), &thunk[i], 4);
    }
    for (unsigned i = 0; i < kSlotCount; ++i) {
        const Slot& s = kSlots[i];
        std::uint32_t now = 0;
        std::memcpy(&now, Place(s.at), 4);
        // The slot's word is the own page's token, with no memory behind it:
        // the native function is what the lookup answers for it (docs/based-
        // image-code-words.md 2.2, 2.3; row 7 of section 3: the same words as
        // the narrow build's thunks).
        const std::uintptr_t target = reinterpret_cast<std::uintptr_t>(CodeTarget(now));
        if (now != thunk[i] || target != reinterpret_cast<std::uintptr_t>(s.ours))
            Fatal("slots: 0x%08X does not read back as the token 0x%08X of our %s!%s", (unsigned)s.at, (unsigned)thunk[i], s.dll,
                  s.name);
    }
    std::uint32_t tick_word = 0;
    std::memcpy(&tick_word, Place(Imp_GetTickCount_addr), 4);
    const std::uint32_t before = os::TickMs32();
    const std::uint32_t through = CodeFn(std::uint32_t(*)(), tick_word)();
    const std::uint32_t after = os::TickMs32();
    if (through < before || through > after)
        Fatal("slots: GetTickCount through 0x5C407C's token answered %u, outside %u..%u", through, before, after);
    Log("slots: %u import slots bound to own-page tokens from 0x%08X for functions of ours (no system library holds "
        "DSOUND #1, GDI32 3, KERNEL32 6, USER32 4 here; exe_host_posix.cpp says what each does) and read back; "
        "GetTickCount through 0x5C407C answers %u",
        kSlotCount, (unsigned)thunk[0], through);
}

// --- 15. The x87 control word (exe_host.cpp's) -------------------------------

// x86-64: the x87 word set and asserted, MXCSR's control bits asserted and not
// set (docs/x87-control-word.md 4.1, the owner's calls 6 and 7, 2026-12-06):
// the game's arithmetic is SSE2, so it depends on MXCSR's rounding, FZ and DAZ
// as Capcom's x87 code depended on the word; a start-up that left another
// value stops here. ARM64 (call 5): FPCR read, logged, and a stop unless its
// control bits are the default (RequireDefaultFpcr, hook/stackwatch.h); set never.
void SetX87() {
#if defined(__i386__) || defined(__x86_64__)
    std::uint16_t before = 0, after = 0;
    std::uint32_t mxcsr = 0;
    os::fp::StoreX87(&before);
    os::fp::LoadX87(&os::fp::kGameX87);
    os::fp::StoreX87(&after);
    os::fp::StoreMxcsr(&mxcsr);
    if (after != os::fp::kGameX87) Fatal("x87: the control word reads back 0x%04X after fldcw 0x027F", after);
    if ((mxcsr & os::fp::kMxcsrControl) != os::fp::kMxcsrDefault)
        Fatal("x87: MXCSR is 0x%08X at start-up: its control bits (mask 0xFFC0: DAZ, the six exception masks, the "
              "rounding control, FZ) are 0x%04X, not the default 0x1F80 (every exception masked, round to nearest, FZ and "
              "DAZ off). The game's arithmetic is SSE on this build and gives other results under another MXCSR. Nothing "
              "of ours sets it: something that ran before the game's start-up did (docs/x87-control-word.md 4.1)",
              mxcsr, mxcsr & os::fp::kMxcsrControl);
    Log("x87: control word 0x%04X -> 0x%04X (53-bit precision, every exception masked, round to nearest, as "
        "Capcom's start-up left it); MXCSR 0x%08X, its control bits the default 0x1F80 (checked, not set)", before, after,
        mxcsr);
#elif defined(__aarch64__)
    RequireDefaultFpcr("the exe host's start-up, step 15");
#else
#error "SetX87: the exe host's floating-point check is written for x86 and ARM64 (os/fp_control.h)"
#endif
}

// --- 4. The hand-off to the launcher (exe_host.cpp's HandOffToLauncher) ------

void HandOffToLauncher() {
#if defined(__ANDROID__)
    // No launcher on Android: the start ran its steps in this process and set
    // BOF3X_LAUNCHER (hook/android_start.cpp), so this is never reached.
    if (!EnvSet("BOF3X_LAUNCHER"))
        Fatal("start-up: the hand-off to the launcher was reached on Android without BOF3X_LAUNCHER: only "
              "hook/android_start.cpp starts the game there");
#endif
    if (EnvSet("BOF3X_LAUNCHER") || EnvSet("BOF3X_HANDOFF")) return;
    std::string self;
    if (!os::ExecutablePath(&self)) return;
    const std::size_t slash = self.rfind('/');
    if (slash == std::string::npos) return;
    const std::string dir = self.substr(0, slash + 1);
    const std::wstring launcher = os::ToWide((dir + "bof3x-launcher").c_str());
    if (!os::IsFileW(launcher)) return;
    os::SetEnv("BOF3X_HANDOFF", "1");
    os::ChildSpec spec;
    spec.program = launcher;
    spec.args = {L"--no-config"};
    spec.directory = os::ToWide(dir.c_str());
    os::Child child;
    std::uint32_t error = 0;
    if (!os::ChildStart(spec, &child, &error))
        Fatal("bof3x was not started by bof3x-launcher, and starting %sbof3x-launcher failed (errno %u)", dir.c_str(), error);
    const std::uint32_t pid = child.pid;
    os::ChildClose(child);
    Log("Engine_Main: not started by bof3x-launcher: handed over to %sbof3x-launcher --no-config (pid %u); ending",
        dir.c_str(), pid);
    LogClose();
    std::_Exit(0);
}

// --- 24. The command line (exe_host.cpp's PastProgramName) -------------------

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

// The line Windows' GetCommandLineA would give: the program's name quoted,
// then each argument, quoted when it holds a space or a tab (an argument's own
// quote is not escaped: none of ours carries one).
std::string CommandLine(int argc, char** argv) {
    std::string line = "\"" + std::string(argc > 0 && argv[0] ? argv[0] : "bof3x") + "\"";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i] ? argv[i] : "";
        line += ' ';
        line += a.find_first_of(" \t") == std::string::npos && !a.empty() ? a : "\"" + a + "\"";
    }
    return line;
}

// --- 3 to 25: Engine_Main's body, on the placed stack ------------------------

struct Run {
    void* module;           // step 5: the ELF's own module
    std::string line;       // step 24's input
    int code;               // step 25's answer
};

constexpr int kShowDefault = 10;   // SW_SHOWDEFAULT: what GetStartupInfoA leaves for a start with no wShowWindow

void EngineMain(void* p) {
    Run& run = *static_cast<Run*>(p);
    // 3. Entered once, in the exe host.
    static bool entered = false;
    if (entered) Fatal("Engine_Main entered twice");
    entered = true;
    if (!IsExeHost()) Fatal("Engine_Main in the hosted build: only bof3x's start-up calls it");
    // 4. The hand-off to the launcher beside us.
    HandOffToLauncher();
    if (const int account = Achievements_Account(); account >= 0) {   // BOF3X_RA_ACCOUNT: the sign-in mode, no game
        LogClose();
        std::fflush(nullptr);
        std::_Exit(account);
    }
    // 5. The module: the ELF's own (one image, no DLL), found in step 2.
    void* const module = run.module;
    // 1 (the hinstance): Capcom's WinMain received the image's base, which
    // the game keeps in a 32-bit word (Game_HInstance); the image is ours to
    // place here, so its base stands in for GetModuleHandle(nullptr).
    // In the window the image's base is window + word, which no 32-bit word
    // holds; the game keeps the hinstance as a value (Game_HInstance's
    // SetValue, docs/based-image-design.md 5.4), so it is handed the word
    // itself, the value the narrow build hands it.
    void* const hinstance = BOF3_VALUE_IN_POINTER(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ImageBase())));
    const int show = kShowDefault;
    // 6. The thread, and the narrow encoding in place of the code page line.
    const os::StackRange stack = os::CurrentStack();
    Log("Engine_Main: hinstance %p, show %d, on thread %u, its stack 0x%llX..0x%llX (the placed stack, row 3)", hinstance,
        show, os::ThreadId(), static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(stack.limit)),
        static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(stack.base)));
    Log("code page: none on this system; the narrow encoding is UTF-8 (os/file.h)");

    RefuseHostedSwitches();   // 7
    Fence();                  // 8
    CheckLayout();            // 9
    TrapStub();               // 10
    CopyData();               // 11
    Rebase();                 // 12
    BindSlots();              // 13
    SoundSdl_Start();         // 14: DIV-0201, the DirectSoundCreate slot 0x5C4014 to our Create
    SetX87();                 // 15

    Crash_Start(module);      // 16
    // 17. The unattended run's marker for tools/recipe_saves.py: a named
    // event bof3x_unattended_<pid> (os/named_event.h; on this system a named
    // semaphore under /dev/shm, which stays after the process until unlinked).
#if defined(__ANDROID__)
    // Android: no marker. Its reader is a tool on the same machine
    // (tools/recipe_saves.py), which a device does not have, and bionic has
    // no named semaphore (os/posix/named_event.cpp): the harness reads the
    // run's exit file instead (os/android.h).
    if (EnvSet("BOF3X_INPUT") || EnvSet("BOF3X_SELFTEST_ONLY"))
        Log("unattended: no marker on Android (no named semaphore, and no tool on the device reads one); the run's "
            "exit file says how it ended");
#else
    if (EnvSet("BOF3X_INPUT") || EnvSet("BOF3X_SELFTEST_ONLY")) {
        char name[64];
        std::snprintf(name, sizeof name, "bof3x_unattended_%u", os::ProcessId());
        g_unattendedMarker = os::CreateNamedEvent(name);
        if (!g_unattendedMarker) Log("unattended: the marker %s could not be made (errno %u)", name, os::LastError());
    }
#endif
    StateHash_SetImageBase(ImageBase());   // 18
    StateHash_BeforeInjects(module);
    InjectAll();
    StateHash_AfterInjects();
    StackWatch_Start();       // 19: stackwatch_posix.cpp refuses BOF3X_STACKWATCH=1 (the owner's call 2, wave B)
    if (EnvSet("BOF3X_SELFTEST_ONLY")) {   // 20
        render::FpuGuard_SelfTest();   // the guard's log line, made to fire (render_common.h; call 3)
        ExeIcon_SelfTest();   // DIV-0095: only with BOF3X_ICON_VRAM (exe_icon_sdl.cpp)
        Log("self-test only: done, ending the process");
        CloseUnattendedMarker();
        LogClose();
        std::fflush(nullptr);
#if defined(__ANDROID__)
        os::ExitFileWrite(0);   // the harness's exit file (os/android.h)
#endif
        std::_Exit(0);
    }
    if (EnvSet("BOF3X_ICON_VRAM")) Log("DIV-0095    icon: BOF3X_ICON_VRAM is a self-test switch (BOF3X_SELFTEST_ONLY); ignored");   // 21
    CallTrace_Start(module);   // 22: refused above when asked for; windows_only.cpp's otherwise
    WavDump_Start();
    InputScript_Start();
    GapWatch_Start(module);
    draw_order::Start();
    write_watch::Start();
    stp_census::Start();
    // 23. An exception nobody handled ends the process as Fatal does, code 3,
    // as Windows' filter ends it: crash_posix.cpp's handler, armed at step 16,
    // writes the CRASH lines, then its reporter calls Fatal. Before this step
    // a fault ends by its signal, as one before the filter ends by its
    // exception on Windows.
    Crash_EndUnhandledAsFatal();
    char* const line = PastProgramName(run.line.c_str());   // 24
    Log("Engine_Main: Game_WinMain(%p, null, \"%s\", %d) on the main thread", hinstance, line, show);
    run.code = ::Game_WinMain(hinstance, nullptr, line, show);   // 25
    GapWatch_Flush();
    Log("Engine_Main: Game_WinMain returned %d, the exit code", run.code);
    // 26. What DllMain's DLL_PROCESS_DETACH does on Windows, which an ELF has
    // no hook for (hook/dllmain.cpp): the recipe's end - `done` for a `quit`
    // step, FAILED for any other step still current - then the WAV dump's
    // close and the stack watch's exit line. Without it no recipe that quits
    // the game ever logged `done` here, and input_run.py called every such
    // route unfinished (2026-12-10, f9ExitMode and goodEnding).
    InputScript_Stop();
    WavDump_Stop();
    StackWatch_Exit();
}

// An address inside this ELF, for its module (os::ModuleImage).
void Anchor() {}

#if defined(__APPLE__)
// Seam 2, read back once the log is open: PreInitFirst was the program's
// first initialiser, and no shared library of ours was loaded with the
// program - dyld runs a library's initialisers before any of the program's,
// so one in the program's own folder or its bundle would have run before the
// window was mapped. The system's libraries (/usr/lib, /System) and a
// library the player's system injects are not ours and are not refused.
void CheckStartOrder() {
    const Reserved& r = g_reserved;
    const std::uintptr_t header = image::g_ownBase;
    const std::uintptr_t ours = reinterpret_cast<std::uintptr_t>(&PreInitFirst);
    if (!r.first_is_ours)
        Fatal("start-up: the program's first initialiser is at 0x%llX (header + 0x%llX), not exe_host_posix.cpp's "
              "PreInitFirst at 0x%llX (header + 0x%llX): an initialiser of ours ran before the window was mapped. "
              "exe_host_posix.cpp must be the first file linked into bof3x (cmake/macos_target.cmake; "
              "docs/macos-round.md seam 2)",
              static_cast<unsigned long long>(r.first_init), static_cast<unsigned long long>(r.first_init - header),
              static_cast<unsigned long long>(ours), static_cast<unsigned long long>(ours - header));
    const char* const self = _dyld_get_image_name(0);   // image 0 is the program
    std::string own = self ? self : "";
    own = own.substr(0, own.rfind('/') == std::string::npos ? 0 : own.rfind('/'));
    // The bundle's Contents folder when the program is in Contents/MacOS: its
    // Frameworks folder is where a library of ours would be.
    std::string contents;
    static const char kMacOs[] = "/Contents/MacOS";
    if (own.size() > sizeof kMacOs - 1 && own.compare(own.size() - (sizeof kMacOs - 1), sizeof kMacOs - 1, kMacOs) == 0)
        contents = own.substr(0, own.size() - (sizeof "/MacOS" - 1));
    const std::uint32_t count = _dyld_image_count();
    for (std::uint32_t i = 1; i < count; ++i) {
        const char* const name = _dyld_get_image_name(i);
        if (!name) continue;
        const std::string path = name;
        const auto under = [&path](const std::string& dir) {
            return !dir.empty() && path.size() > dir.size() && path.compare(0, dir.size(), dir) == 0 && path[dir.size()] == '/';
        };
        if (under(own) || under(contents))
            Fatal("start-up: %s was loaded with the program: a shared library of ours, whose initialisers ran before "
                  "the program's first, so before the window was mapped. bof3x links its libraries static "
                  "(docs/macos-round.md seam 2, call 4)",
                  name);
    }
    Log("start-up: the program's first initialiser is PreInitFirst (header + 0x%llX), and of the %u images dyld "
        "loaded with it none is from its own folder: the window was mapped before every initialiser of ours",
        static_cast<unsigned long long>(ours - header), (unsigned)count);
}
#endif

}  // namespace
}  // namespace bof3

#if defined(__ANDROID__)
// Android: main's body, called by SDL_main (hook/android_start.cpp) once the
// start has set the environment, opened the log and moved to the game folder.
// It does not return: the end is std::_Exit, as main's.
int bof3::ExeHostMain(int argc, char** argv) {
    using namespace bof3;
    // Seam 5 (docs/android-round.md 1.3; the owner's call 7): no second start
    // for one load address. /proc/self/exe is the system's app_process, and an
    // app cannot start itself again; os::FixLoadAddress is not even defined
    // here (os/posix/process.cpp). A quicksave of this build loads by name.
    // 2. What DllMain does: the host (the start opened the log). The module is
    // the library; its base is image::g_ownBase (crt_rest.cpp's messages).
    os::ModuleImageInfo self;
    if (!os::ModuleImage(reinterpret_cast<const void*>(&Anchor), &self))
        Fatal("start-up: the library's own image is not found (dl_iterate_phdr)");
    // The first constructor set it from __ehdr_start; the two measures of one
    // base must agree, or every key the harness tables made is wrong.
    if (image::g_ownBase != self.base)
        Fatal("start-up: the library's own base 0x%llX (the ELF header) is not 0x%llX (dl_iterate_phdr)",
              static_cast<unsigned long long>(image::g_ownBase), static_cast<unsigned long long>(self.base));
    void* const module = reinterpret_cast<void*>(self.base);
    Log("start-up: the library at a random base: an app cannot start itself again at a fixed one (seam 5): a "
        "quicksave of this build loads by name in a later process");
#else
int main(int argc, char** argv) {
    using namespace bof3;
    // Stage D's WD2-e (docs/wide-image-stage-d.md 9): one load address from
    // run to run, so that a quicksave of this build loads EXACT in a later
    // process. First, before anything of the game: on Fixed's way the program
    // is executed again from here and the new image goes on. BOF3X_ASLR=1
    // keeps the random base; a refusal keeps it too, and quicksaves load by
    // name as before. The answer is logged once the log is open.
    os::LoadAddress base_answer = os::LoadAddress::Refused;
    std::uint32_t base_error = 0;
    char aslr[8] = {};
    const bool keep_random = os::GetEnv("BOF3X_ASLR", aslr, sizeof aslr) > 0 && aslr[0] == '1';
    if (!keep_random) base_answer = os::FixLoadAddress(argv, &base_error);
    // 2. What DllMain does: the log, then the host. The module is the ELF
    // itself; its base is image::g_ownBase (crt_rest.cpp's messages).
    os::ModuleImageInfo self;
    if (!os::ModuleImage(reinterpret_cast<const void*>(&Anchor), &self)) {
        std::fprintf(stderr, "bof3x: the program's own image is not found (" BOF3X_IMAGE_LIST ")\n");
        return 3;
    }
    // The .preinit_array entry set it from __ehdr_start; the two measures of
    // one base must agree, or every key the harness tables made is wrong.
    if (image::g_ownBase != self.base) {
        std::fprintf(stderr, "bof3x: the program's own base 0x%llX (" BOF3X_SELF_HEADER ") is not 0x%llX (" BOF3X_IMAGE_LIST ")\n",
                     static_cast<unsigned long long>(image::g_ownBase), static_cast<unsigned long long>(self.base));
        return 3;
    }
    image::g_ownBase = self.base;
    void* const module = reinterpret_cast<void*>(self.base);
    LogOpen(module);
#if defined(__APPLE__)
    CheckStartOrder();   // seam 2: the window was mapped before every initialiser of ours
    if (keep_random)
        Log("start-up: the program at a random base, slide 0x%llX (BOF3X_ASLR=1): a quicksave of this build loads by "
            "name in a later process",
            static_cast<unsigned long long>(_dyld_get_image_vmaddr_slide(0)));
    else if (base_answer == os::LoadAddress::Fixed)
        Log("start-up: the program at one base from run to run (slide 0: started with ASLR off, by the launcher or by "
            "its own second start; call 6): a quicksave of this build loads EXACT in a later process");
    else
        Log("start-up: the program at a random base, slide 0x%llX: the system refused a fixed one (errno %u): a "
            "quicksave of this build loads by name in a later process",
            static_cast<unsigned long long>(_dyld_get_image_vmaddr_slide(0)), (unsigned)base_error);
#else
    if (keep_random)
        Log("start-up: the ELF at a random base (BOF3X_ASLR=1): a quicksave of this build loads by name in a later process");
    else if (base_answer == os::LoadAddress::Fixed)
        Log("start-up: the ELF at one base from run to run (ASLR off for this process; WD2-e): a quicksave of this build "
            "loads EXACT in a later process");
    else
        Log("start-up: the ELF at a random base: the system refused a fixed one (errno %u): a quicksave of this build "
            "loads by name in a later process", (unsigned)base_error);
#endif
#endif
    Log("bof3x started as process %u (the " BOF3X_SELF " at 0x%llX..0x%llX)", os::ProcessId(), static_cast<unsigned long long>(self.base),
        static_cast<unsigned long long>(self.base + self.extent));
    {
        // The build a log came from (docs/releases/README.md "Symbols"): the
        // tag, and this ELF's GNU build id, which a strip keeps. Two builds
        // of one tag differ by it.
        std::string build_id;
        const bool has = os::ModuleBuildId(reinterpret_cast<const void*>(&Anchor), &build_id);
#if defined(__APPLE__)
        Log("build: %s, LC_UUID %s", BOF3X_VERSION_TAG, has ? build_id.c_str() : "none");
#else
        Log("build: %s, build id %s", BOF3X_VERSION_TAG, has ? build_id.c_str() : "none");
#endif
    }
    // Step 1's proof: ImageBase() is a Fatal when it is read unset
    // (image_base.h), and every namespace-scope table that places an address
    // ran before main; reaching this line means each read the base the
    // .preinit_array entry set.
#if defined(__ANDROID__)
    Log("start-up: ImageBase() 0x%X was set by the library's first constructor (priority %d), before every initialiser "
        "of ours (BOF3X_IMAGEBASE %s)",
        (unsigned)ImageBase(), BOF3X_ANDROID_FIRST_PRIORITY, g_reserved.base_asked ? "set" : "unset");
#elif defined(__APPLE__)
    Log("start-up: ImageBase() 0x%X was set by the program's first initialiser, exe_host_posix.cpp's constructor(%d) "
        "(checked: the first entry of the Mach header's initialiser sections), before every initialiser of ours "
        "(BOF3X_IMAGEBASE %s)",
        (unsigned)ImageBase(), BOF3X_MAC_FIRST_PRIORITY, g_reserved.base_asked ? "set" : "unset");
#else
    Log("start-up: ImageBase() 0x%X was set by the .preinit_array entry, before every initialiser (BOF3X_IMAGEBASE %s)",
        (unsigned)ImageBase(), g_reserved.base_asked ? "set" : "unset");
#endif
    RefuseWindow();   // row 0: nothing of the game has a place without it
    SetHost(HostFound{HostKind::Exe, g_reserved.base, kTimestamp, kSpan});
    // Rows 1 and 3 must be there before the switch onto the stack (row 3) and
    // before step 8 reads them: a refusal here names the range.
    if (g_reserved.stack_errno != 0)
        RefuseRange("the main thread's stack at its Windows place (row 3)", Native(kGuardLo), Native(kStackHi),
                    g_reserved.stack_errno);

    Run run{module, CommandLine(argc, argv), 0};
    if (!os::RunOnPlacedStack(At(kStackLo), At(kStackHi), &EngineMain, &run))
        Fatal("start-up: the switch onto the main thread's placed stack 0x%08X..0x%08X failed, errno %u", (unsigned)kStackLo,
              (unsigned)kStackHi, os::LastError());
    // 25's end: as ExitProcess - the log closed, the process ended with the
    // code, the other threads (SDL's, DXVK's, the log writer) not joined and
    // no static destructor run under them.
    CloseUnattendedMarker();
    LogClose();
    std::fflush(nullptr);
#if defined(__ANDROID__)
    os::ExitFileWrite(run.code);   // the harness's exit file (os/android.h)
#endif
    std::_Exit(run.code);
}

#endif  // !_WIN32
