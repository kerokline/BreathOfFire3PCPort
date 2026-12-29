// Portable exe-host startup steps shared by exe_host.cpp and exe_host_posix.cpp.
#include "hook/exe_host_common.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

#include "bof3/rebase.gen.h"
#include "bof3/symbols.gen.h"
#include "common/cache_manifest.h"
#include "common/hosted_switches.h"
#include "common/image_base.h"
#include "common/sha256.h"
#include "game/achievements/achievements.h"
#include "game/crt_rest.h"
#include "game/rdata_consts.h"
#include "game/shell.h"
#include "hook/bind.h"
#include "hook/calltrace.h"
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
#include "hook/write_watch.h"
#include "os/env.h"
#include "os/fp_control.h"
#include "os/text.h"
#include "render/render_common.h"

namespace bof3 {
namespace {

using namespace exe_layout;

void* Place(std::uint32_t va) { return Wide(void*, Img(va)); }

std::string PathUtf8(const std::filesystem::path& path) { return os::ToUtf8(path.wstring().c_str()); }

// The player's BOF3.exe is the developer's source alone (docs/exe-retire-round.md,
// X2): opened only under BOF3X_EXEFILE=1 - then hashed, opened and its
// sections checked when the game directory holds it, as before. At a
// player's start nothing opens or tests for the file, even one beside the
// game: BOF3X_EXEIMAGE names the .data source, the cache's image, which
// ExeImage_Source hashes against the manifest; ExeFile_Present() is then
// false and every verification against the file says it did not compare.
void OpenExe() {
    if (!bof3x::InstallExeFileSwitch()) {
        if (!ExeHost_EnvSet("BOF3X_EXEIMAGE"))
            Fatal(
                "data: BOF3X_EXEIMAGE unset. .data comes from the cache's image that BOF3X_EXEIMAGE names "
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
    const std::string shown = PathUtf8(path);
    if (!std::filesystem::is_regular_file(path, ec)) {
        const std::string dir_utf8 = PathUtf8(dir);
        if (!ExeHost_EnvSet("BOF3X_EXEIMAGE"))
            Fatal(
                "data: BOF3X_EXEFILE=1, no BOF3.exe in %s and BOF3X_EXEIMAGE unset. The exe host runs with the game's "
                "directory as its current directory (bof3x-launcher starts it so); .data comes from the player's own "
                "BOF3.exe there, or from the cache BOF3X_EXEIMAGE names.",
                dir_utf8.c_str());
        Log("data: BOF3X_EXEFILE=1 but no BOF3.exe in %s: .data from BOF3X_EXEIMAGE's cache, nothing read from "
            "the file, and the checks against it skipped",
            dir_utf8.c_str());
        return;
    }

    // The hash before any byte of the file is used.
    std::string sha, why;
    if (!bof3x::Sha256Hex(path.wstring().c_str(), sha, why))
        Fatal("data: cannot hash %s: %s", shown.c_str(), why.c_str());
    if (sha != image::kSha256)
        Fatal(
            "data: %s is not the build this project targets (sha256 %s, expected %s). Every address is specific to "
            "that one file; refusing to start.",
            shown.c_str(), sha.c_str(), image::kSha256);
    if (!exe_file::Open(path)) Fatal("data: cannot open %s, error %u", shown.c_str(), os::LastError());
    Log("data: %s, sha256 %s (the build symbols.toml describes)", shown.c_str(), sha.c_str());

    exe_file::ReadSections();
    const exe_file::Section& g_text = exe_file::Text();
    const exe_file::Section& g_rdata = exe_file::Rdata();
    const exe_file::Section& g_data = exe_file::Data();
    if (g_text.va != kStubVa || g_text.raw_size > kStubSize || g_rdata.va != kRdataVa ||
        g_rdata.raw_size != kRdataBytes || g_data.va != kDataVa || g_data.raw_size != kDataBytes ||
        g_data.va + g_data.vsize != kBssEnd)
        Fatal(
            "data: BOF3.exe's sections (.text 0x%X +0x%X, .rdata 0x%X +0x%X, .data 0x%X +0x%X to 0x%X) are not the "
            "ones exe_layout.h was written for",
            static_cast<unsigned>(g_text.va), static_cast<unsigned>(g_text.raw_size), static_cast<unsigned>(g_rdata.va),
            static_cast<unsigned>(g_rdata.raw_size), static_cast<unsigned>(g_data.va),
            static_cast<unsigned>(g_data.raw_size), static_cast<unsigned>(g_data.va + g_data.vsize));
}

}  // namespace

bool ExeHost_EnvSet(const char* name) {
    char v[2];   // a buffer: asked with none, a variable that is set but empty answers 1
    return os::GetEnv(name, v, sizeof v) > 0;
}

void ExeHost_CheckAchievementsAccount(void (*on_exit)(int)) {
    if (const int account = Achievements_Account(); account >= 0) on_exit(account);
}

void ExeHost_RefuseHostedSwitches() {
#ifdef _WIN32
    constexpr const char* kHint = "Start the hosted build (bof3x-launcher --host bof3) for it.";
#else
    constexpr const char* kHint = "The hosted build is Windows' alone (bof3x-launcher --host bof3 there).";
#endif
    if (const hosted_switches::Switch* s = hosted_switches::FindActive(os::GetEnv)) {
        if (s->value) Fatal("%s=%s: %s. %s", s->name, s->value, s->why, kHint);
        Fatal("%s is set: %s. %s", s->name, s->why, kHint);
    }
}

void ExeHost_CopyData() {
    OpenExe();

    // .game is a zero-filled section: asserted, not trusted, before the copy.
    const auto* game = static_cast<const std::uint8_t*>(Place(kGameVa));
    for (std::uint32_t i = 0; i < kGameSize; ++i)
        if (game[i]) Fatal("data: .game is not zero at VA 0x%08X before the copy", static_cast<unsigned>(kGameVa + i));

    // .rdata: the engine's own, none of it from the file (rdata_consts.h);
    // the import slots are bound in step 4 / 13.
    rdata::Map();
    const bool from_cache = ExeImage_Source(Place(kDataVa), kDataVa, kDataBytes, kBssEnd);
    if (!from_cache) {  // only under BOF3X_EXEFILE=1 with the file opened (OpenExe)
        if (!exe_file::IsOpen()) Fatal("data: no .data source: neither BOF3X_EXEIMAGE's image nor an opened BOF3.exe");
        exe_file::ReadAt(exe_file::Data().raw, Place(kDataVa), kDataBytes, ".data");
    }
    Shell_MapDefaultKeys();  // Key_TableDefault from the engine's rule, against the file's when it is there
    ExeImage_LayOptTables(Place(kDataVa), kDataVa, kDataBytes);  // DIV-0111: a BOF3X_OPT layer's part
    ExeImage_LogMapped(Place(kDataVa), kDataBytes);
    ExeImage_CompareWithFile();  // a disc-built image, filled, against the file's .data when it is there

    // .bss: the original loader zeroed it, and so did ours - asserted, to
    // Capcom's .rsrc's end.
    for (std::uint32_t a = kDataVa + kDataBytes; a < kGameVa + kGameSize; ++a)
        if (*static_cast<const std::uint8_t*>(Place(a)))
            Fatal("data: .bss is not zero at VA 0x%08X after the copy", static_cast<unsigned>(a));
    Log("data: .rdata 0x%08X + 0x%X bytes the engine's (none from the file), .data 0x%08X + 0x%X bytes from %s; .bss "
        "zero 0x%08X..0x%08X (virtual end 0x%08X)",
        static_cast<unsigned>(kRdataVa), static_cast<unsigned>(kRdataBytes), static_cast<unsigned>(kDataVa),
        static_cast<unsigned>(kDataBytes), from_cache ? "BOF3X_EXEIMAGE's data.bin" : "the file",
        static_cast<unsigned>(kDataVa + kDataBytes), static_cast<unsigned>(kGameVa + kGameSize),
        static_cast<unsigned>(kBssEnd));
}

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
void ExeHost_Rebase() {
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
            Fatal("rebase: the run 0x%08X x%u lies outside .data's file bytes", static_cast<unsigned>(r.pc),
                  static_cast<unsigned>(r.words));
        for (unsigned k = 0; k < r.words; ++k) {
            const std::uint32_t va = r.pc + 4 * k;
            std::uint32_t v;
            std::memcpy(&v, Place(va), 4);
            if (v < want.lo || v >= want.hi)
                Fatal(
                    "rebase: the %s pointer word at VA 0x%08X holds 0x%08X, outside 0x%08X..0x%08X: not the pointer "
                    "recipes/exe-pointers.tsv lists (a layer or a cache wrote a number there)",
                    want.name, static_cast<unsigned>(va), static_cast<unsigned>(v), static_cast<unsigned>(want.lo),
                    static_cast<unsigned>(want.hi));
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
    Log("rebase: %u runs, words data %u, bss %u, rdata %u, text %u (%u the recipe holds as pointers left alone: "
        "strings "
        "and numbers) checked in their linked ranges; the data words moved by 0x%X (the image at 0x%08X); the code "
        "words "
        "bound, %u to their places "
#if defined(BOF3X_BASED)
        "(a token each, which the lookup turns into our function: bind.cpp) and %u to the trap (no function of ours: "
        "design 4.2)",
#else
        "(a jmp to our function each) and %u to the trap (no function of ours: design 4.2)",
#endif
        rebase::kRunCount, words[rebase::kData], words[rebase::kBss], words[rebase::kRdata], words[rebase::kText],
        rebase::kNotMoved, static_cast<unsigned>(move), static_cast<unsigned>(ImageBase()), bound, trapped);
}

// The x87 word set and asserted, MXCSR's control bits asserted and not set
// (docs/x87-control-word.md 4.1, the owner's calls 6 and 7, 2026-12-06): the
// game's arithmetic is SSE2 on both x86 builds, so it depends on MXCSR's
// rounding, FZ and DAZ as Capcom's x87 code depended on the word. Nothing of
// ours sets MXCSR; a start-up that left another value stops here, as a word
// that does not read back does. x86 alone: an ARM64 host reads FPCR at this
// step and stops unless it is the default (RequireDefaultFpcr,
// hook/stackwatch.h; call 5).
void ExeHost_SetX87() {
#if defined(__i386__) || defined(__x86_64__)
    std::uint16_t before = 0, after = 0;
    std::uint32_t mxcsr = 0;
    os::fp::StoreX87(&before);
    os::fp::LoadX87(&os::fp::kGameX87);
    os::fp::StoreX87(&after);
    os::fp::StoreMxcsr(&mxcsr);
    if (after != os::fp::kGameX87) Fatal("x87: the control word reads back 0x%04X after fldcw 0x027F", after);
    if ((mxcsr & os::fp::kMxcsrControl) != os::fp::kMxcsrDefault)
        Fatal(
            "x87: MXCSR is 0x%08X at start-up: its control bits (mask 0xFFC0: DAZ, the six exception masks, the "
            "rounding control, FZ) are 0x%04X, not the default 0x1F80 (every exception masked, round to nearest, FZ "
            "and DAZ off). The game's arithmetic is SSE on this build and gives other results under another MXCSR. Nothing "
            "of ours sets it: something that ran before the game's start-up did (docs/x87-control-word.md 4.1)",
            mxcsr, mxcsr & os::fp::kMxcsrControl);
    Log("x87: control word 0x%04X -> 0x%04X (53-bit precision, every exception masked, round to nearest, as "
        "Capcom's start-up left it); MXCSR 0x%08X, its control bits the default 0x1F80 (checked, not set)",
        before, after, mxcsr);
#elif defined(__aarch64__)
    RequireDefaultFpcr("the exe host's start-up, step 15");
#else
#error "ExeHost_SetX87: the exe host's floating-point check is written for x86 and ARM64 (os/fp_control.h)"
#endif
}

void ExeHost_RunAfterInjects(void* module, void (*on_selftest_exit)()) {
    StateHash_SetImageBase(ImageBase());   // .data read at its place; a moved image's range folded
    StateHash_BeforeInjects(module);   // .data as the engine copied, moved and bound it
    InjectAll();
    StateHash_AfterInjects();
    StackWatch_Start();   // stackwatch_posix.cpp refuses BOF3X_STACKWATCH=1 (the owner's call 2, wave B)
    if (ExeHost_EnvSet("BOF3X_SELFTEST_ONLY")) {
        render::FpuGuard_SelfTest();  // the guard's log line, made to fire (render_common.h; call 3)
        ExeIcon_SelfTest();  // DIV-0095: only with BOF3X_ICON_VRAM; .data (the icon table) is copied by now
        crt_rest::LogArenaHighMark("the self-test's end");
        Log("self-test only: done, ending the process");
        on_selftest_exit();
    }
    if (ExeHost_EnvSet("BOF3X_ICON_VRAM"))
        Log("DIV-0095    icon: BOF3X_ICON_VRAM is a self-test switch (BOF3X_SELFTEST_ONLY); ignored");
#if defined(__i386__) || !defined(_WIN32)
    CallTrace_Start(
        module);  // refused above when asked for; no-op otherwise (calltrace.cpp on i386, windows_only.cpp off Windows)
#endif
    WavDump_Start();  // BOF3X_WAV_DIR: after BindSlots filled 0x5C4014, before the latch (wav_dump.h)
    InputScript_Start();
    GapWatch_Start(module);  // BOF3X_GAPWATCH: after the recipe has read its addresses (gapwatch.h)
    draw_order::Start();
    write_watch::Start();  // BOF3X_WRITEWATCH (write_watch.h)
    stp_census::Start();
}

// The command line past the program name, as Capcom's _wincmdln produced it:
// a quoted name to its closing quote, else to the first space or control
// character; then the white space after it.
char* ExeHost_PastProgramName(const char* line) {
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

}  // namespace bof3
