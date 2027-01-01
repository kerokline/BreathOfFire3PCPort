// Host tests for the launcher's settings (src/launcher/config.cpp, suites.cpp):
// the ini's round trip through ConfigLoad / ConfigSave, ConfigOptEdit, and the
// three suites - what the settings dialog makes of a cache's manifest.toml and
// of an `opt=` line (docs/launcher-suites.md). No game data. Windows or POSIX:
// config.cpp reaches the system through the OS seam (src/os) since the Linux
// round's C7, so the suite runs on both. docs/launcher-settings.md section 3.
//
//   cmake -S tools/launcher_host -B <scratch>/lh -G Ninja -DCMAKE_CXX_COMPILER=clang++
//   cmake --build <scratch>/lh && <scratch>/lh/config_tests.exe
//
// In the WSL (g++, no cmake), from the checkout, with suites.gen.h made first
// (python tools/suites.py gen --out <scratch>/gen/launcher/suites.gen.h):
//   g++ -std=c++20 -Wall -Wextra -Isrc -I<scratch>/gen -DBOF3X_LAUNCHER_HOST_DIR='"tools/launcher_host"'
//       tools/launcher_host/config_tests.cpp src/launcher/config.cpp src/launcher/suites.cpp
//       src/launcher/ui/importer_progress.cpp
//       src/common/cache_manifest.cpp src/common/home.cpp src/input/bindings.cpp src/input/function_keys.cpp
//       src/os/posix/*.cpp src/os/file.cpp src/os/heap_arena.cpp -o /tmp/config_tests -lpthread -ldl
#include "common/home.h"
#include "audio/cue_bank.h"
#include "common/minigames.h"
#include "launcher/config.h"
#include "launcher/start.h"   // StartSetUpFor alone: inline, nothing of start.cpp linked
#include "launcher/suites.h"
#include "launcher/ui/tool_run.h"   // the importer's setup lines alone: importer_progress.cpp

#include "os/env.h"
#include "os/path_file.h"
#include "os/process.h"
#include "os/wide_file.h"

#ifdef _WIN32
#include <windows.h>   // TestCacheCodePage: the ANSI code page is Windows'; ClearInherited's environment block
#else
#include <unistd.h>    // ClearInherited: environ
extern char** environ;
#endif

#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <system_error>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int g_failures = 0, g_checks = 0;

// The suite's own home: an empty folder, so the default cache (common/home.h
// HomeCacheDefault) is never a real install's. On a Mac the default home is
// ~/Library/Application Support/bof3x, the player's own, where Windows' and
// Linux's is the folder of this program, which holds no cache.
std::wstring SuiteHome();
void UseSuiteHome();

void Check(bool ok, const char* what, const std::string& got = std::string()) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("  FAIL %s%s%s\n", what, got.empty() ? "" : ": got ", got.c_str());
    }
}

// A path written with backslashes, with the system's separator (config.cpp's Sep).
std::wstring P(const wchar_t* part) {
    std::wstring s(part);
    for (wchar_t& c : s)
        if (c == L'\\') c = static_cast<wchar_t>(std::filesystem::path::preferred_separator);
    return s;
}

std::wstring Temp(const wchar_t* name) {
    std::error_code ec;
    std::wstring dir = std::filesystem::temp_directory_path(ec).wstring();
    if (!dir.empty() && dir.back() != static_cast<wchar_t>(std::filesystem::path::preferred_separator))
        dir += static_cast<wchar_t>(std::filesystem::path::preferred_separator);
    return dir + name;
}

std::wstring SuiteHome() { return Temp(L"bof3x_config_tests_home"); }

void UseSuiteHome() { bof3::os::SetEnvW(L"BOF3X_HOME", SuiteHome().c_str()); }

// The suite starts from none of the variables the launcher reads: no BOF3X_
// variable, none of RecompLauncher's (RL_, RECOMPLAUNCHER_): a shell that has
// run the game may keep any of them, and the checks would then read that
// install (its languages, its RetroAchievements hash) where they mean their
// own folders.
void ClearInherited() {
    std::vector<std::string> names;
#ifdef _WIN32
    if (wchar_t* const block = GetEnvironmentStringsW()) {
        for (const wchar_t* e = block; *e; e += std::wcslen(e) + 1) {
            const std::wstring entry(e);
            const std::size_t eq = entry.find(L'=', 1);   // a "=C:=C:\" entry starts with its '='
            std::string name;
            for (wchar_t c : entry.substr(0, eq)) name += c < 0x80 ? static_cast<char>(c) : '?';
            names.push_back(name);
        }
        FreeEnvironmentStringsW(block);
    }
#else
    for (char** e = environ; *e; ++e) {
        const std::string entry(*e);
        names.push_back(entry.substr(0, entry.find('=')));
    }
#endif
    for (const std::string& name : names)
        if (name.rfind("BOF3X_", 0) == 0 || name.rfind("RL_", 0) == 0 || name.rfind("RECOMPLAUNCHER_", 0) == 0) {
            std::printf("  (the environment's %s cleared for the suite)\n", name.c_str());
            bof3::os::SetEnv(name.c_str(), nullptr);
        }
}

void MakeDir(const std::wstring& path) {
    std::error_code ec;
    std::filesystem::create_directory(bof3::os::PathW(path), ec);
}

void Remove(const std::wstring& path) {
    std::error_code ec;
    std::filesystem::remove(bof3::os::PathW(path), ec);
}

std::string ReadAll(const std::wstring& path) {
    std::string out;
    if (FILE* f = bof3::os::OpenPath(bof3::os::PathW(path), "rb")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
        std::fclose(f);
    }
    return out;
}

void WriteAll(const std::wstring& path, const std::string& text) {
    FILE* f = bof3::os::OpenPath(bof3::os::PathW(path), "wb");
    if (!f) {
        std::printf("  FAIL cannot write a test file\n");
        ++g_failures;
        return;
    }
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

// The installed-layer lookup the dialog's boxes and an empty `opt=` rest on
// (ConfigOptInstalled, ConfigOptDefaultInstalled, ConfigOptWanted): a game
// folder with DAT\<layer>.*.DAT, and a cache with opt\<layer>\dat\*.DAT (DIV-0089).
// A merge on 2026-10-10 lost one of the pattern's backslashes; dialog_test.py
// caught it and this keeps it caught on the host.
void TestInstalled() {
    const std::wstring game = Temp(L"bof3x_cfg_game"), cache = Temp(L"bof3x_cfg_cache");
    MakeDir(game);
    MakeDir((game + P(L"\\DAT")));
    for (const wchar_t* part : {L"", L"\\opt", L"\\opt\\psp-tiles", L"\\opt\\psp-tiles\\dat"})
        MakeDir(cache + P(part));
    const std::wstring art = game + P(L"\\DAT\\psp-art.AREA067.DAT"), walls = game + P(L"\\DAT\\area4-walls.AREA004.DAT"),
                       tiles = cache + P(L"\\opt\\psp-tiles\\dat\\AREA000.DAT");
    Remove(art); Remove(walls); Remove(tiles);
    Check(!bof3x::ConfigOptInstalled(game, "psp-art"), "nothing installed: psp-art absent");
    Check(bof3x::ConfigOptDefaultInstalled(game).empty(), "nothing installed: no default layer");
    Check(bof3x::ConfigOptWanted(game, "").empty(), "nothing installed: empty opt= plays nothing");
    WriteAll(art, "");
    Check(bof3x::ConfigOptInstalled(game, "psp-art"), "DAT\\psp-art.*.DAT: installed");
    Check(!bof3x::ConfigOptInstalled(game, "psp-tiles"), "psp-tiles not installed, no cache");
    WriteAll(tiles, "");
    Check(!bof3x::ConfigOptInstalled(game, "psp-tiles"), "psp-tiles in a cache not named: not installed");
    Check(bof3x::ConfigOptInstalled(game, "psp-tiles", cache), "psp-tiles in the cache's opt: installed (DIV-0089)");
    WriteAll(walls, "");
    const std::vector<std::string> def = bof3x::ConfigOptDefaultInstalled(game);
    Check(def.size() == 1 && def[0] == "area4-walls", "area4-walls installed: the default list");
    Check(bof3x::ConfigOptWanted(game, "") == "area4-walls", "empty opt= plays area4-walls", bof3x::ConfigOptWanted(game, ""));
    Check(bof3x::ConfigOptWanted(game, "none").empty(), "opt=none plays nothing");
    Remove(art); Remove(walls); Remove(tiles);
    // TG: a layer of songs, sound files or .data ranges counts as the DLL counts it (dat_cache::HasLayerPart)
    struct Part { const char* layer; const wchar_t* sub; const wchar_t* file; } parts[] = {
        {"psp-music", L"bgm", L"000.DAT"}, {"psp-snd", L"snd", L"ABC.DAT"}, {"psp-tables", L"exe", L"place.toml"}};
    for (const Part& pt : parts) {
        std::wstring dir = cache + P(L"\\opt\\");
        for (const char* c = pt.layer; *c; ++c) dir += static_cast<wchar_t>(*c);
        MakeDir(dir);
        dir += std::wstring(L"\\") + pt.sub;
        MakeDir(dir);
        Check(!bof3x::ConfigOptInstalled(game, pt.layer, cache), (std::string(pt.layer) + ": an empty part is no layer").c_str());
        WriteAll(dir + P(L"\\") + pt.file, "");
        Check(bof3x::ConfigOptInstalled(game, pt.layer, cache), (std::string(pt.layer) + ": the cache's part counts").c_str());
        Remove((dir + P(L"\\") + pt.file));
    }
}

void TestOptEdit() {
    using Boxes = std::vector<std::pair<std::string, bool>>;
    const std::vector<std::string> walls{"area4-walls"}, none;
    struct Case {
        const char* what;
        std::string opt;
        std::vector<std::string> defaults;
        Boxes boxes;
        std::string want;
    } cases[] = {
        {"untouched, empty", "", walls, {{"psp-art", false}, {"psp-maps", false}}, ""},
        {"untouched, a list kept byte for byte", "psp-tiles,psp-art", walls, {{"psp-art", true}, {"psp-tiles", true}},
         "psp-tiles,psp-art"},
        {"untouched, none", "none", walls, {{"psp-art", false}}, "none"},
        {"no box at all", "psp-art", walls, {}, "psp-art"},
        {"a box on over empty keeps the default walls", "", walls, {{"psp-art", true}}, "psp-art,area4-walls"},
        {"a box on over empty, no walls installed", "", none, {{"psp-art", true}}, "psp-art"},
        {"a box on over none: the walls stay off", "none", walls, {{"psp-art", true}}, "psp-art"},
        {"the last box off: none", "psp-art", walls, {{"psp-art", false}}, "none"},
        {"a box off, the walls listed stay", "area4-walls,psp-art", walls, {{"psp-art", false}}, "area4-walls"},
        {"the suites' order, a name the boxes lack kept after", "foo,psp-maps", none,
         {{"psp-art", true}, {"psp-maps", true}}, "psp-art,psp-maps,foo"},
        {"a layer not offered (not installed) kept", "psp-names-ja-JP,psp-maps", none, {{"psp-maps", false}},
         "psp-names-ja-JP"},
        {"names layer on with the art", "psp-art", none, {{"psp-art", true}, {"psp-names-en-150", true}},
         "psp-art,psp-names-en-150"},
    };
    for (const Case& c : cases) {
        const std::string got = bof3x::ConfigOptEdit(c.opt, c.defaults, c.boxes);
        Check(got == c.want, c.what, got);
        std::string why;
        Check(bof3x::ConfigOptValid(got, why), "the result is a valid opt=", got + " " + why);
    }
}

// An ini as a player might hand-edit it: what ConfigLoad reads, ConfigSave
// writes back the same, and a second load and save is byte-identical.
void TestRoundTrip() {
    const std::wstring a = Temp(L"bof3x_config_tests_a.ini"), b = Temp(L"bof3x_config_tests_b.ini");
    WriteAll(a,
             "[bof3x]\r\n"
             "language=original\r\n"
             "opt=psp-art,area4-walls\r\n"
             "psp=myria-item\r\n"
             "cache=  D:\\Games\\bof3 cache\\  \r\n"
             "music=seq\r\n"
             "filter=point\r\n");
    bof3x::Config c1;
    std::string err;
    Check(bof3x::ConfigLoad(a, c1, err) && err.empty(), "load the hand-edited ini");
    Check(c1.cache == "D:\\Games\\bof3 cache\\", "cache= trimmed as a line is, the path kept", c1.cache);
    Check(c1.music == "seq", "music=seq kept as seq", c1.music);
    Check(c1.opt == "psp-art,area4-walls", "opt= kept", c1.opt);
    Check(c1.psp == "myria-item", "psp= kept (DIV-0108)", c1.psp);
    Check(bof3x::ConfigSave(b, c1), "save");
    const std::string first = ReadAll(b);
    Check(first.find("\r\ncache=D:\\Games\\bof3 cache\\\r\n") != std::string::npos, "the cache= line written");
    Check(first.find("\r\nmusic=seq\r\n") != std::string::npos, "the music= line written");
    Check(first.find("\r\nopt=psp-art,area4-walls\r\n") != std::string::npos, "the opt= line written");
    Check(first.find("\r\npsp=myria-item\r\n") != std::string::npos, "the psp= line written");
    bof3x::Config c2;
    Check(bof3x::ConfigLoad(b, c2, err) && err.empty(), "load the saved ini");
    Check(c2.cache == c1.cache && c2.music == c1.music && c2.opt == c1.opt && c2.psp == c1.psp,
          "the four survive a second load");
    Check(bof3x::ConfigSave(b, c2), "save again");
    Check(ReadAll(b) == first, "a second save is byte-identical");
    // An empty music= and cache= stay empty, and music= that is neither seq nor
    // mp3 is dropped to the default as before.
    WriteAll(a, "[bof3x]\r\nmusic=\r\ncache=\r\nopt=\r\npsp=\r\n");
    bof3x::Config c3;
    Check(bof3x::ConfigLoad(a, c3, err) && c3.music.empty() && c3.cache.empty() && c3.opt.empty() && c3.psp.empty(),
          "empty lines stay empty");
    WriteAll(a, "[bof3x]\r\nmusic=MP3\r\n");
    bof3x::Config c4;
    Check(bof3x::ConfigLoad(a, c4, err) && c4.music.empty(), "music=MP3 (not a value) is the default", c4.music);
    // DIV-0150: the three sources kept as written; the source the game is handed.
    for (const char* v : {"psx", "psp", "pc"}) {
        WriteAll(a, std::string("[bof3x]\r\nmusic=") + v + "\r\n");
        bof3x::Config c5;
        Check(bof3x::ConfigLoad(a, c5, err) && c5.music == v, "music= a DIV-0150 source kept", c5.music);
    }
    Check(bof3x::ConfigMusicSource("", "") == "psx", "no music=: the PlayStation's");
    Check(bof3x::ConfigMusicSource("seq", "psp-art,area4-walls") == "psx", "music=seq: the PlayStation's");
    Check(bof3x::ConfigMusicSource("", "psp-art,psp-music,psp-snd") == "psp",
          "no music=, opt= naming psp-music (the old audio suite's PSP side): the PSP's");
    Check(bof3x::ConfigMusicSource("", "psp-musical") == "psx", "  a name that only begins so is not it");
    Check(bof3x::ConfigMusicSource("mp3", "psp-music") == "pc", "music=mp3: the PC's");
    Check(bof3x::ConfigMusicSource("psx", "psp-music") == "psx", "a source named wins over opt=");
    Remove(a);
    Remove(b);
}

// The ini's cache= is bytes in the ANSI code page (the dialog's ToAnsi; the
// DLL reads BOF3X_CACHE with GetEnvironmentVariableA). The launcher's own
// lookups must widen it through the same code page - they widened it a byte a
// character, so a folder named outside Latin-1 was looked for elsewhere and
// its layers went unseen (docs/code-page-audit.md).
void TestCacheCodePage() {
#ifdef _WIN32
    bof3::os::SetEnvW(L"BOF3X_CACHE", nullptr);
    bof3::os::SetEnvW(L"BOF3X_CACHE_DATA", nullptr);
    // A character this code page holds whose bytes are not its Latin-1 widening.
    std::wstring name;
    std::string bytes;
    for (const wchar_t* c : {L"€", L"中", L"Ж", L"あ"}) {
        const std::wstring w = std::wstring(L"bof3x_cfg_cp_") + c;
        BOOL lossy = FALSE;
        char a[64];
        const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, a, sizeof a, nullptr, &lossy);
        if (n <= 0 || lossy) continue;
        std::wstring latin1;
        for (const char* p = a; *p; ++p) latin1 += static_cast<wchar_t>(static_cast<unsigned char>(*p));
        if (latin1 == w) continue;
        name = w;
        bytes = a;
        break;
    }
    if (name.empty()) {
        std::printf("  (code page %u holds none of the candidates outside Latin-1: not checked)\n", GetACP());
        return;
    }
    wchar_t tmp[MAX_PATH];
    const DWORD tn = GetTempPathW(MAX_PATH, tmp);
    char atmp[MAX_PATH * 2];
    BOOL lossy = FALSE;
    if (tn == 0 || WideCharToMultiByte(CP_ACP, 0, tmp, -1, atmp, sizeof atmp, nullptr, &lossy) <= 0 || lossy) {
        std::printf("  (the temporary folder is outside code page %u: not checked)\n", GetACP());
        return;
    }
    const std::wstring game = Temp(L"bof3x_cfg_game"), cache = Temp(name.c_str());
    MakeDir(game);
    MakeDir((game + P(L"\\DAT")));
    for (const wchar_t* part : {L"", L"\\opt", L"\\opt\\psp-tiles", L"\\opt\\psp-tiles\\dat"})
        MakeDir(cache + P(part));
    const std::wstring tiles = cache + P(L"\\opt\\psp-tiles\\dat\\AREA000.DAT");
    WriteAll(tiles, "");
    bof3x::Config cfg;
    // Through ConfigLoad's reading of the line (ConfigCacheFromIni): since state 3
    // Config::cache holds UTF-8, and an older ini's ANSI bytes are read once as
    // the code page. (Until 2026-10-12 this set the ANSI bytes straight into
    // Config::cache, which state 3 made UTF-8 - two stale failures since.)
    cfg.cache = bof3x::ConfigCacheFromIni(std::string(atmp) + bytes + "\\");
    Check(bof3x::ConfigCacheDataRoot(cfg) == cache, "cache= widened through the ANSI code page");
    Check(bof3x::ConfigOptInstalled(game, "psp-tiles", bof3x::ConfigCacheDataRoot(cfg)),
          "a layer in a cache named outside Latin-1: installed (DIV-0089)");
    Remove(tiles);
#else
    std::printf("  (no ANSI code page on this system: ConfigCacheFromIni reads Latin-1 here; not checked)\n");
#endif
}

// ---- The three suites (src/launcher/suites.cpp, docs/launcher-suites.md) -----------
//
// Three fake manifests as tools/importer.py writes them - PSP-only, PSX-only,
// and PC + PSX + PSP - with the [build] keys the round's contract fixes
// (docs/psp-only-round.md section 4: base_policy from SI, exe_tables_from from
// IM). The [build] table sits right after [meta], as SI's
// psp_standins.manifest_lines writes it (psp/si 1d72d999, standins_sha256 under
// psp); exe_tables_from in it is IM's, not written yet. Builds, names and
// made-up hashes only.

const char kManifestPspOnly[] =
    "# The cache's provenance\n[meta]\ntarget = \"pc-zh\"\nbuilt = \"2026-10-12T00:00:00\"\n\n"
    "[build]\nbase_policy = \"psp\"\nstandins_sha256 = \"66\"\nexe_tables_from = \"psp-jp\"\n\n"
    "[[source]]\nbuild = \"psp-jp\"\npath = \"Breath of Fire III (PSP) (Japan).iso\"\n\n"
    "[cache]\nassets = [\n  [\"AREA000.DAT\", 0, \"base\", \"psp-jp:own:WORLD00/AREA000.EMI#7\", \"00\"],\n]\n"
    "bgm = [\n  [\"base/bgm/000.DAT\", \"psp-jp:ppms:SOUND/BGM.BIN#0\", \"11\"],\n]\n\n"
    "[snd]\nbuild = \"psp-jp\"\nhow = \"psp-at3\"\nffmpeg = \"ffmpeg version 9.0.1\"\nfiles = [\n  [\"MAGIC/000_00.WAV\", \"22\"],\n]\n\n"
    "[exe]\nbuild = \"psp-jp\"\nfile = \"base/exe/data.bin\"\nsha256 = \"33\"\n";
const char kManifestPsxOnly[] =
    "[meta]\ntarget = \"pc-zh\"\n\n[build]\nbase_policy = \"psx\"\nexe_tables_from = \"psx-us\"\n\n"
    "[[source]]\nbuild = \"psx-us\"\npath = \"Breath of Fire III (USA).cue\"\n\n"
    "[cache]\nassets = [\n  [\"AREA000.DAT\", 0, \"base\", \"psx-us:copy\", \"00\"],\n]\n"
    "bgm = [\n  [\"base/bgm/000.DAT\", \"psx-us:seq:BGM000.EMI#1\", \"11\"],\n]\n\n"
    "[exe]\nbuild = \"psx-us\"\nfile = \"base/exe/data.bin\"\nsha256 = \"33\"\n";
const char kManifestAll[] =
    "[meta]\ntarget = \"pc-zh\"\n\n[build]\nbase_policy = \"psx\"\nexe_tables_from = [\"pc-zh\"]\n\n"
    "[[source]]\nbuild = \"pc-zh\"\npath = \"DAT\"\n\n[[source]]\nbuild = \"pc-zh\"\npath = \"BOF3.exe\"\n\n"
    "[[source]]\nbuild = \"psx-us\"\npath = \"Breath of Fire III (USA).cue\"\n\n"
    "[[source]]\nbuild = \"psp-eu\"\npath = \"Breath of Fire III (PSP) (Europe).iso\"\n\n"
    "[[source]]\nbuild = \"psp-jp\"\npath = \"Breath of Fire III (PSP) (Japan).iso\"\n\n"
    "[cache]\nassets = [\n  [\"AREA000.DAT\", 0, \"base\", \"pc-zh:chunk\", \"00\"],\n]\n"
    "opt_recipe_sha256 = \"44\"\nopt = [\n  [\"AREA067.DAT\", \"opt/psp-art\", 0, \"psp-eu:copy:WORLD01/AREA067.EMI#6@192\", \"55\"],\n]\n"
    "bgm = [\n  [\"base/bgm/000.DAT\", \"psx-us:seq:BGM000.EMI#1\", \"11\"],\n]\n\n"
    "[exe]\nbuild = \"pc-zh\"\nfile = \"base/exe/data.bin\"\nsha256 = \"33\"\n";

std::string Narrow(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s += c < 128 ? static_cast<char>(c) : '?';
    return s;
}

const bof3x::SuiteState& Suite(const std::vector<bof3x::SuiteState>& v, const char* id) {
    for (const bof3x::SuiteState& s : v)
        if (std::string(s.info->id) == id) return s;
    std::printf("  no suite %s\n", id);
    std::exit(2);
}

const bof3x::SuiteMemberState& Member(const bof3x::SuiteState& s, const char* id) {
    for (const bof3x::SuiteMemberState& m : s.members)
        if (std::string(m.info->id) == id) return m;
    std::printf("  no member %s\n", id);
    std::exit(2);
}

bof3x::SuiteInputs Inputs(const char* manifest, std::vector<std::string> installed, std::string language,
                          std::string opt, std::vector<std::string> defaults) {
    bof3x::SuiteInputs in;
    if (manifest) in.manifest = bof3x::ManifestParse(manifest);
    in.installed = [installed](const char* layer) {
        return std::find(installed.begin(), installed.end(), layer) != installed.end();
    };
    in.language = language;
    in.opt = opt;
    in.defaults = defaults;
    return in;
}

void TestManifest() {
    const bof3x::CacheManifest a = bof3x::ManifestParse(kManifestAll);
    Check(a.present && a.error.empty(), "the PC + PSX + PSP manifest reads");
    Check(a.sources == std::vector<std::string>{"pc-zh", "psx-us", "psp-eu", "psp-jp"}, "its sources, distinct, in order");
    Check(a.base_policy == "psx", "base_policy psx", a.base_policy);
    Check(a.exe_tables_from == std::vector<std::string>{"pc-zh"}, "exe_tables_from as a list");
    Check(a.bgm_build == "psx-us", "base/bgm's build from bgm's first row", a.bgm_build);
    Check(a.snd_build.empty(), "no [snd]");
    Check(a.snd_jingles_build.empty(), "no [snd_jingles]");
    // DIV-0129's jingles, read by the Jukebox's PlayStation streams
    const bof3x::CacheManifest j = bof3x::ManifestParse(
        "[[source]]\nbuild = \"psx-us\"\n[snd_jingles]\nbuild = \"psx-us\"\nhow = \"psx-xa-clip\"\n");
    Check(j.snd_jingles_build == "psx-us" && j.snd_build.empty() && j.sources == std::vector<std::string>{"psx-us"},
          "[snd_jingles] build: the jingles' build, not [snd]'s, not a source", j.snd_jingles_build);
    Check(j.snd_jingles_dir.empty(), "[snd_jingles] with no dir (before DIV-0150): empty, base/snd");
    const bof3x::CacheManifest jd = bof3x::ManifestParse(
        "[[source]]\nbuild = \"pc-zh\"\n[[source]]\nbuild = \"psx-us\"\n[snd_jingles]\nbuild = \"psx-us\"\n"
        "dir = \"base/psx-jingles\"\n");
    Check(jd.snd_jingles_dir == "base/psx-jingles", "[snd_jingles] dir (DIV-0150): beside a PC install",
          jd.snd_jingles_dir);
    const bof3x::CacheManifest p = bof3x::ManifestParse(kManifestPspOnly);
    Check(p.base_policy == "psp" && p.exe_tables_from == std::vector<std::string>{"psp-jp"} && p.snd_build == "psp-jp" &&
              p.bgm_build == "psp-jp",
          "the PSP-only manifest: policy, tables, snd, bgm");
    // Before this round: no [build] table. The policy is absent (read as psx),
    // the tables are [exe]'s build.
    const bof3x::CacheManifest old =
        bof3x::ManifestParse("[[source]]\nbuild = \"psx-us\"\n[exe]\nbuild = \"psx-us\"\nfile = \"base/exe/data.bin\"\n");
    Check(old.error.empty() && old.base_policy.empty() && old.exe_tables_from == std::vector<std::string>{"psx-us"},
          "a manifest without [build]: no policy, the tables [exe]'s build");
    Check(!bof3x::ManifestParse("[build]\nbase_policy = \"pc\"\n").error.empty(), "base_policy \"pc\": an error");
    Check(!bof3x::ManifestParse("[build]\nbase_policy = psp\n").error.empty(), "base_policy unquoted: an error");
    Check(!bof3x::ManifestParse("[build]\nexe_tables_from = 3\n").error.empty(), "exe_tables_from = 3: an error");
    Check(!bof3x::ManifestParse("[build]\nexe_tables_from = [\"psp-jp\", 3]\n").error.empty(),
          "exe_tables_from with a number in its list: an error");
    // A [[source]] build key elsewhere is not a source.
    Check(bof3x::ManifestParse("[exe]\nbuild = \"pc-zh\"\n[snd]\nbuild = \"psp-eu\"\n").sources.empty(),
          "[exe] and [snd] builds are not sources");
    Check(!bof3x::ManifestRead(L"").present, "no cache: no manifest");
}

void TestSuites() {
    using bof3x::SuiteSide;
    const std::vector<std::string> walls{"area4-walls"};

    // 1. PSP-only: every suite's base is the PSP's; the PlayStation's is greyed, naming a PSX disc.
    std::vector<bof3x::SuiteState> v = bof3x::SuitesEvaluate(Inputs(kManifestPspOnly, {}, "ja-JP", "", {}));
    Check(v.size() == 3, "three suites");
    for (const bof3x::SuiteState& s : v) {
        Check(s.psp_base && s.psp_enabled && !s.psx_enabled && s.side == SuiteSide::kPsp,
              (std::string("PSP-only: ") + s.info->id + " is the PSP's, the PlayStation's greyed").c_str());
        Check(Narrow(s.psx_why).find("needs a PlayStation disc (psx-jp, psx-us, psx-fr, psx-de or psx-eu-en)") !=
                  std::string::npos,
              "  the reason names the PlayStation discs", Narrow(s.psx_why));
    }
    Check(Member(Suite(v, "audio"), "psp-effects").available, "PSP-only: the cache's effects are the PSP's");
    // DIV-0150: the music is the Music box's, not the audio suite's.
    bool music_member = false;
    for (const bof3x::SuiteMemberState& m : Suite(v, "audio").members)
        music_member = music_member || m.info->kind == bof3x::suites_gen::Kind::kBgm;
    Check(!music_member, "DIV-0150: the audio suite has no music member");
    Check(Member(Suite(v, "data"), "psp-tables").available, "PSP-only: exe_tables_from psp-jp, the tables the PSP's");
    Check(Member(Suite(v, "data"), "psp-names-ja-JP").available && !Member(Suite(v, "data"), "psp-names-en-150").available &&
              Narrow(Member(Suite(v, "data"), "psp-names-en-150").note) == "needs psp-eu",
          "PSP-JP base: the Japanese renames the base's, the English ones need psp-eu");
    // An untouched page, or a choice, never edits opt= on a PSP base.
    Check(bof3x::SuitesOptEdit("", {}, v, {0, 1, 0}) == "", "PSP-only: a choice writes nothing");

    // 2. PSX-only: the PlayStation's is the base; every PSP side greyed, naming a PSP disc.
    v = bof3x::SuitesEvaluate(Inputs(kManifestPsxOnly, {}, "en-US", "", walls));
    for (const bof3x::SuiteState& s : v) {
        Check(!s.psp_base && s.psx_enabled && !s.psp_enabled && s.side == SuiteSide::kPsx,
              (std::string("PSX-only: ") + s.info->id + " the PlayStation's, the PSP's greyed").c_str());
        Check(Narrow(s.psp_why).find("needs a PSP disc (psp-jp or psp-eu)") != std::string::npos,
              "  the reason names the PSP discs", Narrow(s.psp_why));
    }
    Check(Narrow(Member(Suite(v, "data"), "psp-names-en-150").note) == "needs psp-eu", "  the English renames need psp-eu",
          Narrow(Member(Suite(v, "data"), "psp-names-en-150").note));
    Check(bof3x::SuitesOptEdit("", walls, v, {1, 1, 1}) == "", "PSX-only: a greyed PSP side writes nothing");

    // 3. PC + PSX + PSP, the cache holding psp-art, psp-tiles and the English renames; Chinese played.
    const std::vector<std::string> have{"psp-art", "psp-tiles", "psp-names-en-150"};
    v = bof3x::SuitesEvaluate(Inputs(kManifestAll, have, "original", "", walls));
    const bof3x::SuiteState& g = Suite(v, "graphics");
    Check(g.psx_enabled && g.psp_enabled && g.side == SuiteSide::kPsx, "all three: graphics offered, the PlayStation's on");
    Check(g.layers_on == std::vector<std::string>{"psp-art", "psp-tiles"}, "  the PSP's adds the two layers built");
    Check(!Member(g, "psp-maps").available &&
              Narrow(Member(g, "psp-maps").note) == "not in the cache (build with --opt psp-maps)",
          "  psp-maps greyed: not built", Narrow(Member(g, "psp-maps").note));
    const bof3x::SuiteState& au = Suite(v, "audio");
    Check(au.psx_enabled && !au.psp_enabled, "all three: audio's PSP side greyed (its layers not built)");
    Check(Narrow(Member(au, "psp-effects").note) == "not in the cache (build with --opt psp-snd)", "  with the reason",
          Narrow(Member(au, "psp-effects").note));
    Check(Narrow(au.psp_why) == "This install cannot use the PSP version yet.", "  and the side's", Narrow(au.psp_why));
    const bof3x::SuiteState& d = Suite(v, "data");
    Check(d.psp_enabled && d.layers_on == std::vector<std::string>{"psp-names-en-150"},
          "all three: data offered for the English renames alone");
    Check(!Member(d, "psp-tables").available && !Member(d, "psp-ryu-forms").available &&
              Narrow(Member(d, "psp-ryu-forms").note) == "not in the cache (build with --opt psp-ryu-forms)",
          "  the tables and Ryu's forms greyed: not built", Narrow(Member(d, "psp-ryu-forms").note));
    Check(Narrow(Member(d, "psp-names-en-150").note) == "only with English text",
          "  the renames say they play only with English text", Narrow(Member(d, "psp-names-en-150").note));
    Check(Narrow(Member(d, "psp-names-ja-JP").note) == "not in the cache (build with --opt psp-names-ja-JP)",
          "  the Japanese renames: not built");
    // The ini: untouched, the PSP's graphics, the PSP's data, back to the PlayStation's.
    Check(bof3x::SuitesOptEdit("", walls, v, {-1, -1, -1}) == "", "untouched: opt= empty stays empty");
    Check(bof3x::SuitesOptEdit("", walls, v, {1, -1, -1}) == "psp-art,psp-tiles,area4-walls",
          "the PSP's graphics over an empty opt=: its layers, the walls kept", bof3x::SuitesOptEdit("", walls, v, {1, -1, -1}));
    Check(bof3x::SuitesOptEdit("", walls, v, {1, 1, 1}) == "psp-art,psp-tiles,psp-names-en-150,area4-walls",
          "the PSP's graphics and data (audio greyed)", bof3x::SuitesOptEdit("", walls, v, {1, 1, 1}));
    Check(bof3x::SuitesOptEdit("", walls, v, {0, 0, 0}) == "", "the PlayStation's chosen where it already is: unchanged");
    v = bof3x::SuitesEvaluate(Inputs(kManifestAll, have, "en-US", "psp-art,psp-tiles,area4-walls", walls));
    Check(Suite(v, "graphics").side == SuiteSide::kPsp, "opt= with both graphics layers: the PSP's");
    Check(Member(Suite(v, "data"), "psp-names-en-150").note.empty(), "under en-US the renames play, no note");
    Check(bof3x::SuitesOptEdit("psp-art,psp-tiles,area4-walls", walls, v, {0, -1, -1}) == "area4-walls",
          "back to the PlayStation's graphics: the walls stay");

    // 3a. The owner's case of 2026-12-12: US and Japanese PlayStation discs and
    // the European PSP disc, Japanese played, the PSP's data chosen. The PSP's
    // Japanese renames need a disc the install has not: the suite is offered
    // without them, and the PlayStation's Japanese text stays (the English
    // renames are written, and the engine plays a text layer only under its
    // own language: dat_load.cpp, SamePrimaryLanguage).
    {
        const char manifest[] =
            "[meta]\ntarget = \"pc-zh\"\n\n[build]\nbase_policy = \"psx\"\nexe_tables_from = [\"psx-us\"]\n\n"
            "[[source]]\nbuild = \"psx-us\"\npath = \"us.cue\"\n\n[[source]]\nbuild = \"psx-jp\"\npath = \"jp.cue\"\n\n"
            "[[source]]\nbuild = \"psp-eu\"\npath = \"eu.iso\"\n";
        const std::vector<std::string> built{"psp-tables", "psp-names-en-150", "psp-ryu-forms"};
        const auto w = bof3x::SuitesEvaluate(Inputs(manifest, built, "ja-JP", "", walls));
        const bof3x::SuiteState& dj = Suite(w, "data");
        Check(dj.psx_enabled && dj.psp_enabled, "US + JP PlayStation + PSP-EU, Japanese: the PSP's data is offered");
        Check(!Member(dj, "psp-names-ja-JP").available && Narrow(Member(dj, "psp-names-ja-JP").note) == "needs psp-jp",
              "  the Japanese renames need psp-jp", Narrow(Member(dj, "psp-names-ja-JP").note));
        Check(Narrow(Member(dj, "psp-names-en-150").note) == "only with English text",
              "  the English renames play only with English text", Narrow(Member(dj, "psp-names-en-150").note));
        Check(Member(dj, "psp-tables").available && Member(dj, "psp-ryu-forms").available &&
                  Member(dj, "psp-duel-loss").available && Member(dj, "psp-myria-item").available,
              "  the tables, Ryu's forms and the two battle rules play");
        Check(bof3x::SuitesOptEdit("", walls, w, {-1, -1, 1}) == "psp-tables,psp-names-en-150,psp-ryu-forms,area4-walls",
              "  the PSP's data writes the layers the install has", bof3x::SuitesOptEdit("", walls, w, {-1, -1, 1}));
        Check(bof3x::SuitesPspEdit("", w, {-1, -1, 1}) == "duel-loss,myria-item", "  and both battle rules",
              bof3x::SuitesPspEdit("", w, {-1, -1, 1}));
    }
    Check(bof3x::SuitesOptEdit("psp-art,psp-tiles", walls, v, {0, -1, -1}) == "none",
          "the PlayStation's graphics over a list without the walls: none");
    // A list from the PSP extras boxes: one layer of the suite is a partial suite, kept as written.
    v = bof3x::SuitesEvaluate(Inputs(kManifestAll, have, "original", "psp-art,area4-walls", walls));
    Check(Suite(v, "graphics").side == SuiteSide::kMixed, "opt=psp-art alone: graphics partial");
    Check(bof3x::SuitesOptEdit("psp-art,area4-walls", walls, v, {-1, -1, -1}) == "psp-art,area4-walls",
          "  untouched, kept byte for byte");
    Check(bof3x::SuitesOptEdit("psp-art,area4-walls", walls, v, {1, -1, -1}) == "psp-art,psp-tiles,area4-walls",
          "  the PSP's chosen: the suite whole");
    // A layer named in opt= but not installed (psp-maps) is removed by the PlayStation's choice, kept otherwise.
    v = bof3x::SuitesEvaluate(Inputs(kManifestAll, have, "original", "psp-maps,mod-x", walls));
    Check(Suite(v, "graphics").side == SuiteSide::kMixed, "opt= naming an uninstalled member: partial");
    Check(bof3x::SuitesOptEdit("psp-maps,mod-x", walls, v, {-1, 1, -1}) == "psp-maps,mod-x",
          "  another suite's greyed choice leaves the line alone");
    Check(bof3x::SuitesOptEdit("psp-maps,mod-x", walls, v, {0, -1, -1}) == "mod-x",
          "  the PlayStation's graphics removes it, a mod's layer kept");

    // 4. No cache: the layers installed in DAT\ are their own evidence (the PSP extras' install path).
    v = bof3x::SuitesEvaluate(Inputs(nullptr, {"psp-art"}, "", "", walls));
    Check(Suite(v, "graphics").psp_enabled && Suite(v, "graphics").layers_on == std::vector<std::string>{"psp-art"},
          "no cache, psp-art in DAT\\: graphics offered for it");
    Check(!Suite(v, "audio").psp_enabled &&
              Narrow(Suite(v, "audio").psp_why).find("in the cache folder") != std::string::npos,
          "no cache: audio's PSP side names the PSP discs and the cache", Narrow(Suite(v, "audio").psp_why));

    // 5. A manifest the page cannot read: every side greyed with the reason.
    v = bof3x::SuitesEvaluate(Inputs("[build]\nbase_policy = \"pc\"\n", have, "", "", walls));
    for (const bof3x::SuiteState& s : v)
        Check(!s.psx_enabled && !s.psp_enabled && Narrow(s.psx_why).find("base_policy") != std::string::npos,
              (std::string("bad base_policy: ") + s.info->id + " greyed with the reason").c_str());

    // 6. TG: every engine-half layer in the cache (recipes/psp-layers.toml) beside the PlayStation's base.
    const std::vector<std::string> tg{"psp-art", "psp-tiles", "psp-maps", "psp-music", "psp-snd", "psp-tables",
                                      "psp-names-en-150", "psp-ryu-forms"};
    v = bof3x::SuitesEvaluate(Inputs(kManifestAll, tg, "en-US", "", walls));
    Check(Suite(v, "audio").psp_enabled && Suite(v, "audio").layers_on == std::vector<std::string>{"psp-snd"},
          "TG: audio offered, its effects layer (the music the Music box's, DIV-0150)");
    Check(Suite(v, "data").layers_on == std::vector<std::string>{"psp-tables", "psp-names-en-150", "psp-ryu-forms"},
          "TG: data offered for the tables, the renames and Ryu's forms");
    const std::string all = bof3x::SuitesOptEdit("", walls, v, {1, 1, 1});
    Check(all == "psp-art,psp-tiles,psp-maps,psp-snd,psp-tables,psp-names-en-150,psp-ryu-forms,area4-walls",
          "TG: every suite's PSP side, in the catalogue's order, the walls last", all);
    std::string why;
    Check(bof3x::ConfigOptValid(all, why), "  a valid opt= of nine layers (kOptMax 16 since TG)", why);
    Check(bof3x::ConfigOptValid(all + ",psp-names-ja-JP,psp-chord-one-tone", why), "  eleven layers valid", why);
    Check(!bof3x::ConfigOptValid("a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q", why) && why == "more than 16 layers",
          "  seventeen refused", why);
    Check(bof3x::SuitesOptEdit(all, walls, v, {-1, 0, -1}) ==
              "psp-art,psp-tiles,psp-maps,psp-tables,psp-names-en-150,psp-ryu-forms,area4-walls",
          "TG: back to the PlayStation's audio removes its layer");
    v = bof3x::SuitesEvaluate(Inputs(kManifestPspOnly, {}, "ja-JP", "", {}));
    Check(Member(Suite(v, "data"), "psp-ryu-forms").available, "TG, PSP-only: Ryu's forms the base's");

    // The order a written list takes: the suites' layers as recipes/suites.toml has them.
    Check(bof3x::SuiteLayers() == std::vector<std::string>{"psp-art", "psp-tiles", "psp-maps", "psp-badge-jp",
                                                         "psp-badge-eu", "psp-snd",
                                                         "psp-tables", "psp-names-en-150", "psp-names-ja-JP",
                                                         "psp-ryu-forms"},
          "SuiteLayers: the catalogue's order");
}

// DIV-0113: the Jukebox's battle-chord box (ChordEvaluate).
void TestChord() {
    const std::vector<std::string> walls{"area4-walls"};
    bof3x::ChordState c = bof3x::ChordEvaluate(bof3x::ManifestParse(kManifestAll), true, "", walls);
    Check(c.enabled && !c.checked, "chord: in the cache, opt= empty: offered, off (the restored chord)");
    c = bof3x::ChordEvaluate(bof3x::ManifestParse(kManifestAll), true, "psp-chord-one-tone,area4-walls", walls);
    Check(c.enabled && c.checked, "chord: opt= names it: checked");
    c = bof3x::ChordEvaluate(bof3x::ManifestParse(kManifestAll), false, "", walls);
    Check(!c.enabled && Narrow(c.why).find("Build the install again") != std::string::npos, "chord: a PSP source, not built",
          Narrow(c.why));
    c = bof3x::ChordEvaluate(bof3x::ManifestParse(kManifestPsxOnly), false, "", walls);
    Check(!c.enabled && Narrow(c.why).find("Needs a PSP disc (psp-jp or psp-eu)") != std::string::npos,
          "chord: PSX-only greyed, naming the PSP discs", Narrow(c.why));
    c = bof3x::ChordEvaluate(bof3x::CacheManifest{}, false, "", walls);
    Check(!c.enabled && Narrow(c.why).find("cache folder") != std::string::npos, "chord: no cache", Narrow(c.why));
    c = bof3x::ChordEvaluate(bof3x::ManifestParse(kManifestPspOnly), true, "none", {});
    Check(c.enabled && !c.checked, "chord: PSP-only, opt=none: offered, off");
    using Boxes = std::vector<std::pair<std::string, bool>>;
    Check(bof3x::ConfigOptEdit("", walls, Boxes{{bof3x::kChordLayer, true}}) == "area4-walls,psp-chord-one-tone",
          "chord on over an empty opt=: the walls kept, the chord after them");
    Check(bof3x::ConfigOptEdit("area4-walls,psp-chord-one-tone", walls, Boxes{{bof3x::kChordLayer, false}}) ==
              "area4-walls",
          "chord off again");
}

}  // namespace

// DIV-0108: the data suite's two code members, the PSP's battle rules,
// played through psp= rather than opt=.
void TestCodeMembers() {
    using bof3x::SuiteSide;
    const std::vector<std::string> walls{"area4-walls"};
    const std::vector<std::string> codes{"duel-loss", "myria-item"};
    // PSP-only (PSP-JP): both the base's, on by default; psp=none notes them off; a choice writes nothing.
    std::vector<bof3x::SuiteState> v = bof3x::SuitesEvaluate(Inputs(kManifestPspOnly, {}, "ja-JP", "", {}));
    const bof3x::SuiteState& d0 = Suite(v, "data");
    Check(Member(d0, "psp-duel-loss").available && Member(d0, "psp-duel-loss").note.empty() &&
              Member(d0, "psp-myria-item").available && Member(d0, "psp-myria-item").note.empty(),
          "PSP-only: the two battle rules the base's, on (psp= empty)");
    Check(d0.codes_all == codes && d0.codes_on.empty(), "  every code member listed; none to add on a PSP base");
    Check(bof3x::SuitesPspEdit("", v, {0, 1, 0}) == "" && bof3x::SuitesPspEdit("none", v, {0, 0, 0}) == "none",
          "PSP-only: a choice writes nothing to psp=");
    bof3x::SuiteInputs off = Inputs(kManifestPspOnly, {}, "ja-JP", "", {});
    off.psp = "none";
    v = bof3x::SuitesEvaluate(off);
    Check(Narrow(Member(Suite(v, "data"), "psp-duel-loss").note) == "off in bof3x.ini (psp=)",
          "PSP-only with psp=none: the members say they are off", Narrow(Member(Suite(v, "data"), "psp-duel-loss").note));

    // PSX-only: greyed, naming the PSP discs; the PSP side stays greyed.
    v = bof3x::SuitesEvaluate(Inputs(kManifestPsxOnly, {}, "en-US", "", walls));
    Check(!Member(Suite(v, "data"), "psp-duel-loss").available &&
              Narrow(Member(Suite(v, "data"), "psp-duel-loss").note) == "needs psp-jp or psp-eu" &&
              !Suite(v, "data").psp_enabled,
          "PSX-only: the battle rules greyed, needing a PSP disc", Narrow(Member(Suite(v, "data"), "psp-duel-loss").note));
    Check(bof3x::SuitesPspEdit("", v, {1, 1, 1}) == "", "  a greyed side writes nothing");

    // PC + PSX + PSP: offered beside the PlayStation base, off by default.
    const std::vector<std::string> have{"psp-art", "psp-tiles", "psp-names-en-150"};
    v = bof3x::SuitesEvaluate(Inputs(kManifestAll, have, "original", "", walls));
    const bof3x::SuiteState& d = Suite(v, "data");
    Check(d.psp_enabled && d.codes_on == codes && d.side == SuiteSide::kPsx &&
              Member(d, "psp-duel-loss").available && Member(d, "psp-myria-item").available,
          "all three: the battle rules playable beside a PlayStation base, the PlayStation's on");
    Check(Member(d, "psp-duel-loss").note.empty(), "  off by default beside a PlayStation base, no note",
          Narrow(Member(d, "psp-duel-loss").note));
    Check(bof3x::SuitesPspEdit("", v, {-1, -1, -1}) == "", "untouched: psp= empty stays empty");
    Check(bof3x::SuitesPspEdit("", v, {1, -1, 1}) == "duel-loss,myria-item", "the PSP's data: both rules",
          bof3x::SuitesPspEdit("", v, {1, -1, 1}));
    Check(bof3x::SuitesPspEdit("", v, {1, -1, -1}) == "", "the PSP's graphics alone: psp= untouched");
    Check(bof3x::SuitesPspEdit("", v, {-1, -1, 0}) == "", "the PlayStation's data over an empty psp=: still empty");
    Check(bof3x::SuitesOptEdit("", walls, v, {-1, -1, 1}) == "psp-names-en-150,area4-walls",
          "  and opt= gets the data suite's layer as before", bof3x::SuitesOptEdit("", walls, v, {-1, -1, 1}));
    // Both lines read: the layer and both rules on is the PSP's; a rule off is partial.
    bof3x::SuiteInputs in = Inputs(kManifestAll, have, "en-US", "psp-names-en-150,area4-walls", walls);
    in.psp = "myria-item,duel-loss";
    v = bof3x::SuitesEvaluate(in);
    Check(Suite(v, "data").side == SuiteSide::kPsp && Member(Suite(v, "data"), "psp-duel-loss").note.empty(),
          "opt= with the renames and psp= with both rules: the PSP's data");
    Check(bof3x::SuitesPspEdit("myria-item,duel-loss", v, {-1, -1, 1}) == "myria-item,duel-loss",
          "  the PSP's chosen where it is: psp= byte for byte");
    Check(bof3x::SuitesPspEdit("myria-item,duel-loss", v, {-1, -1, 0}) == "none", "  the PlayStation's: none");
    in.psp = "duel-loss";
    v = bof3x::SuitesEvaluate(in);
    Check(Suite(v, "data").side == SuiteSide::kMixed, "psp= with one rule: data partial");
    Check(bof3x::SuitesPspEdit("duel-loss", v, {-1, -1, 1}) == "duel-loss,myria-item", "  the PSP's: both, in order");
    Check(bof3x::SuitesPspEdit("duel-loss,mod-y", v, {-1, -1, 0}) == "mod-y", "  a name of no member is kept");

    // No cache: no evidence of a PSP disc for code; greyed.
    v = bof3x::SuitesEvaluate(Inputs(nullptr, {"psp-art"}, "", "", walls));
    Check(!Member(Suite(v, "data"), "psp-myria-item").available && Suite(v, "data").codes_on.empty(),
          "no cache: the battle rules greyed");

    Check(bof3x::SuitesPspPlayed("", true) == codes && bof3x::SuitesPspPlayed("", false).empty() &&
              bof3x::SuitesPspPlayed("none", true).empty() &&
              bof3x::SuitesPspPlayed("myria-item", false) == std::vector<std::string>{"myria-item"},
          "SuitesPspPlayed: the default by the base, none, a list");
}

// ---- the code review of 2026-10-12 (psp/review-fixes) ----------------------

// A directory and its parents.
void MakeDirs(const std::wstring& path) {
    std::error_code ec;
    std::filesystem::create_directories(bof3::os::PathW(path), ec);
}

std::wstring WideOf(const char* s) {
    std::wstring w;
    for (const char* c = s; *c; ++c) w += static_cast<wchar_t>(*c);
    return w;
}

// A cache on disk: `trees` as opt\<layer>\<part>\<file> (one file each), and a
// manifest.toml when `manifest` is not null.
std::wstring FakeCache(const wchar_t* name, const std::vector<std::pair<const char*, const wchar_t*>>& trees,
                       const char* manifest) {
    const std::wstring cache = Temp(name);
    MakeDirs(cache);
    Remove((cache + P(L"\\manifest.toml")));
    for (const auto& [layer, part] : trees) {
        const std::wstring dir = cache + P(L"\\opt\\") + WideOf(layer) + P(L"\\") + part;
        MakeDirs(dir);
        WriteAll(dir + (std::wcscmp(part, L"exe") == 0 ? P(L"\\place.toml") : P(L"\\001.DAT")), "");
    }
    if (manifest) WriteAll(cache + P(L"\\manifest.toml"), manifest);
    return cache;
}

// The whole value, however long: a preset's BOF3X_OFF passed 1,024 bytes
// with the ledger's 92nd code name off (2026-11-14), and a fixed buffer then
// read it as unset.
std::string Env(const char* name) {
    const std::uint32_t need = bof3::os::GetEnv(name, nullptr, 0);
    if (need == 0) return std::string();
    std::string v(need, '\0');
    const std::uint32_t n = bof3::os::GetEnv(name, v.data(), need);
    if (n == 0 || n >= need) return std::string();
    v.resize(n);
    return v;
}

void ClearEnv() {
    for (const char* v : {"BOF3X_OPT", "BOF3X_CACHE", "BOF3X_CACHE_DATA", "BOF3X_LANG", "BOF3X_PSP", "BOF3X_MUSIC",
                          "BOF3X_RUBY_KEY", "BOF3X_OFF", "BOF3X_ON", "BOF3X_SCALE", "BOF3X_SOLO", "BOF3X_EXEIMAGE",
                          "BOF3X_EXEFILE"})
        bof3::os::SetEnv(v, nullptr);
}

// The PC + US + PSP-EU cache as importer.py build --opt writes it: base_policy
// psx, an opt.toml layer in [cache] opt, and the suites' engine half in
// [psp_layers]. Rows abridged to what the reader takes.
const char kManifestLayers[] =
    "[meta]\ntarget = \"pc-zh\"\n\n[build]\nbase_policy = \"psx\"\nexe_tables_from = \"pc-zh\"\n\n"
    "[[source]]\nbuild = \"pc-zh\"\npath = \"DAT\"\n\n[[source]]\nbuild = \"psx-us\"\npath = \"us.cue\"\n\n"
    "[[source]]\nbuild = \"psp-eu\"\npath = \"eu.iso\"\n\n"
    "[cache]\nassets = [\n  [\"A.DAT\", 0, \"base\", \"pc-zh:chunk\", \"h\"],\n]\n"
    "opt = [\n  [\"AREA004.DAT\", \"opt/area4-walls\", 0, \"psx-us:copy:WORLD00/AREA004.EMI#8@0\", \"h\"],\n"
    "  [\"ITEM.DAT\", \"opt/psp-names-en-150\", 0, \"psp-eu:name:items#1\", \"h\"],\n]\n"
    "bgm = [\n  [\"base/bgm/000.DAT\", \"psx-us:seq:BGM000.EMI#1\", \"h\"],\n]\n\n"
    "[exe]\nbuild = \"pc-zh\"\n\n[psp_layers]\nrecipe_sha256 = \"h\"\nrows = [\n"
    "  [\"psp-music\", \"opt/psp-music/bgm/001.DAT\", \"psp-eu:ppms:BGM000.EMI#1\", \"h\"],\n"
    "  [\"psp-snd\", \"opt/psp-snd/snd/001.DAT\", \"psp-eu:psp-at3\", \"h\"],\n"
    "  [\"psp-tables\", \"opt/psp-tables/exe/place.toml\", \"psp-eu:exe:h\", \"h\"],\n"
    "  [\"psp-ryu-forms\", \"opt/psp-ryu-forms/dat/001.DAT\", \"psp-eu:type1:RYUD#1\", \"h\"],\n]\n";

// Finding 1: a hosted start with the data suite on the PSP's side. The suite
// writes psp-tables into opt=, and the hosted build refuses that layer at
// start (dat_load.cpp ReadOptLayers): the launcher leaves it out, by part.
void TestHostedOpt() {
    const std::wstring game = Temp(L"bof3x_rf_game");
    MakeDirs(game + P(L"\\DAT"));
    const std::wstring cache = FakeCache(L"bof3x_rf_cache_all",
                                         {{"psp-music", L"bgm"}, {"psp-snd", L"snd"}, {"psp-tables", L"exe"},
                                          {"psp-ryu-forms", L"dat"}, {"psp-names-en-150", L"dat"}},
                                         kManifestLayers);
    // the data suite's PSP side, as the dialog writes it over an empty opt=
    bof3x::SuiteInputs in;
    in.manifest = bof3x::ManifestRead(cache);
    in.installed = [&](const char* layer) { return bof3x::ConfigOptInstalled(game, layer, cache); };
    in.language = "en-150";
    const std::vector<bof3x::SuiteState> v = bof3x::SuitesEvaluate(in);
    bof3x::Config cfg;
    cfg.cache = bof3x::ConfigToUtf8(cache);
    cfg.opt = bof3x::SuitesOptEdit("", {}, v, {-1, -1, 1});
    Check(cfg.opt == "psp-tables,psp-names-en-150,psp-ryu-forms", "hosted: the data suite's PSP side in opt=", cfg.opt);

    ClearEnv();
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_OPT") == "psp-tables,psp-ryu-forms", "hosted: bof3x.exe gets the tables (the text layer left off "
                                                          "under the original text)", Env("BOF3X_OPT"));
    ClearEnv();
    bof3x::ConfigApplyEnvironment(game, cfg, true);
    Check(Env("BOF3X_OPT") == "psp-ryu-forms", "hosted: the hosted build does not get psp-tables (an exe part)",
          Env("BOF3X_OPT"));
    ClearEnv();
    bof3::os::SetEnv("BOF3X_OPT", "psp-tables");
    bof3x::ConfigApplyEnvironment(game, cfg, true);
    Check(Env("BOF3X_OPT") == "psp-tables", "hosted: a hand-set BOF3X_OPT is the DLL's to refuse, untouched");
    ClearEnv();

    std::vector<std::string> dropped;
    Check(bof3x::ConfigOptHosted("psp-art,psp-tables,area4-walls", std::wstring(), dropped) == "psp-art,area4-walls" &&
              dropped == std::vector<std::string>{"psp-tables"},
          "ConfigOptHosted: psp-tables dropped by its recipe part, no cache needed");
    {
        // DIV-0213: the table-edit mods of mods.toml, in its order, after the other layers
        const std::wstring th = Temp(L"bof3x_te_home");
        MakeDirs(th);
        WriteAll(th + P(L"\\mods.toml"),
                 "[[mod]]\nid = \"b-mod\"\nname = \"B\"\nversion = \"1.0\"\nkind = \"table-edit\"\nrequires = []\n\n"
                 "[[mod]]\nid = \"furigana\"\nname = \"F\"\nversion = \"1.0\"\nkind = \"reading-row\"\nrequires = [\"ja-JP\"]\n\n"
                 "[[mod]]\nid = \"a-mod\"\nname = \"A\"\nversion = \"1.0\"\nkind = \"table-edit\"\nrequires = []\n\n"
                 "[[mod]]\nid = \"unbuilt\"\nname = \"U\"\nversion = \"1.0\"\nkind = \"table-edit\"\nrequires = []\n");
        const std::wstring tc = FakeCache(L"bof3x_te_cache", {{"mod-b-mod", L"exe"}, {"mod-a-mod", L"exe"}}, nullptr);
        Check(bof3x::ConfigModLayers(th, tc, "area4-walls") == "area4-walls,mod-b-mod,mod-a-mod",
              "ConfigModLayers: the built table-edit mods after the other layers, in mods.toml's order");
        Check(bof3x::ConfigModLayers(th, tc, "") == "mod-b-mod,mod-a-mod", "ConfigModLayers: with no other layer");
        Check(bof3x::ConfigModLayers(th, tc, "mod-a-mod") == "mod-a-mod,mod-b-mod",
              "ConfigModLayers: a layer opt= names already is not added twice");
        Check(bof3x::ConfigModLayers(std::wstring(), tc, "x") == "x", "ConfigModLayers: no home, nothing added");
        Check(bof3x::ConfigModLayers(th, tc, "l1,l2,l3,l4,l5,l6,l7,l8,l9,l10,l11,l12,l13,l14,l15") ==
                  "l1,l2,l3,l4,l5,l6,l7,l8,l9,l10,l11,l12,l13,l14,l15,mod-b-mod",
              "ConfigModLayers: the sixteenth layer is the last one added");
        // DIV-0157 as amended 2026-11-11: the Mods tab's boxes (mods_off=)
        Check(bof3x::ConfigModLayers(th, tc, "area4-walls", "", "b-mod") == "area4-walls,mod-a-mod",
              "ConfigModLayers: a mod mods_off= names is left off");
        Check(bof3x::ConfigModLayers(th, tc, "", "", " a-mod , b-mod,nobody").empty(),
              "ConfigModLayers: both off, spaces and an id no mod has allowed");
        Check(bof3x::ConfigListHas("a, b ,c", "b") && !bof3x::ConfigListHas("a,bb", "b") && !bof3x::ConfigListHas("", "b"),
              "ConfigListHas: a whole name, spaces around it allowed");
        Check(bof3x::ConfigListSet("a, b", "c", true) == "a,b,c" && bof3x::ConfigListSet("a,b,c", "b", false) == "a,c" &&
                  bof3x::ConfigListSet("b", "b", false).empty() && bof3x::ConfigListSet("a,b", "a", true) == "b,a",
              "ConfigListSet: a name added at the end once, or taken out");
    }
    {
        // DIV-0157 as amended 2026-11-11 (docs/disc-patch-round.md 4): a disc-patch mod's two layers,
        // both or neither, under its text's language alone
        const std::wstring ph = Temp(L"bof3x_dp_home");
        MakeDirs(ph);
        WriteAll(ph + P(L"\\mods.toml"),
                 "[[mod]]\nid = \"hack\"\nname = \"H\"\nversion = \"1.0\"\nkind = \"disc-patch\"\nrequires = [\"en-US\"]\n\n"
                 "[[mod]]\nid = \"t-mod\"\nname = \"T\"\nversion = \"1.0\"\nkind = \"table-edit\"\nrequires = []\n\n"
                 "[[mod]]\nid = \"textonly\"\nname = \"X\"\nversion = \"1.0\"\nkind = \"disc-patch\"\nrequires = [\"en-US\"]\n\n"
                 "[[mod]]\nid = \"notbuilt\"\nname = \"N\"\nversion = \"1.0\"\nkind = \"disc-patch\"\nrequires = [\"en-US\"]\n\n"
                 "[[mod]]\nid = \"nolang\"\nname = \"L\"\nversion = \"1.0\"\nkind = \"disc-patch\"\nrequires = []\n");
        const std::wstring pc = FakeCache(L"bof3x_dp_cache",
                                          {{"mod-hack", L"dat"}, {"mod-hack", L"exe"}, {"mod-hack-en-US", L"dat"},
                                           {"mod-t-mod", L"exe"}, {"mod-textonly-en-US", L"dat"}, {"mod-nolang", L"dat"}},
                                          nullptr);
        Check(bof3x::ConfigModLayers(ph, pc, "area4-walls", "en-US") ==
                  "area4-walls,mod-hack,mod-hack-en-US,mod-t-mod,mod-textonly-en-US",
              "ConfigModLayers: a disc-patch mod's two layers, its text after its tables, in mods.toml's order",
              bof3x::ConfigModLayers(ph, pc, "area4-walls", "en-US"));
        Check(bof3x::ConfigModLayers(ph, pc, "", "ja-JP") == "mod-t-mod" && bof3x::ConfigModLayers(ph, pc, "", "") == "mod-t-mod",
              "ConfigModLayers: under another language (or the Chinese) a disc-patch mod is left off whole");
        {
            // docs/disc-patch-round.md 11: the text carried over to another language is its own layer,
            // mod-<id>-<that tag>; a mod that has it is played under that language, one that has not is left off
            const std::wstring pc2 = FakeCache(L"bof3x_dp_cache2",
                                               {{"mod-hack", L"dat"}, {"mod-hack", L"exe"}, {"mod-hack-en-US", L"dat"},
                                                {"mod-hack-en-150", L"dat"}, {"mod-t-mod", L"exe"},
                                                {"mod-textonly-en-US", L"dat"}},
                                               nullptr);
            Check(bof3x::ConfigModLayers(ph, pc2, "", "en-150") == "mod-hack,mod-hack-en-150,mod-t-mod",
                  "ConfigModLayers: a disc-patch mod with a text layer for the language played goes with that layer",
                  bof3x::ConfigModLayers(ph, pc2, "", "en-150"));
            Check(bof3x::ConfigModLayers(ph, pc2, "", "en-US") == "mod-hack,mod-hack-en-US,mod-t-mod,mod-textonly-en-US",
                  "  and under its own language with its own text layer, as before",
                  bof3x::ConfigModLayers(ph, pc2, "", "en-US"));
            Check(bof3x::ConfigModLayers(ph, pc, "", "en-150") == "mod-t-mod",
                  "  without that layer it is left off whole", bof3x::ConfigModLayers(ph, pc, "", "en-150"));
        }
        Check(bof3x::ConfigModLayers(ph, pc, "", "en-US", "hack,textonly") == "mod-t-mod",
              "ConfigModLayers: a disc-patch mod mods_off= names is left off whole");
        // Ranked (DIV-0255, the owner's call of 2026-12-09): only a mod that is text and nothing else
        Check(bof3x::ConfigModLayers(ph, pc, "area4-walls", "en-US", "", nullptr, nullptr, true) ==
                  "area4-walls,mod-textonly-en-US",
              "ConfigModLayers under Ranked: a table-edit mod and a disc-patch mod with tables are left off, a text "
              "mod stays",
              bof3x::ConfigModLayers(ph, pc, "area4-walls", "en-US", "", nullptr, nullptr, true));
        Check(bof3x::ConfigModLayers(ph, pc, "", "en-US", "textonly", nullptr, nullptr, true).empty(),
              "  and mods_off= still turns the text mod off");
        Check(bof3x::ConfigModTextOnly("reading-row", "furigana", false, pc) &&
                  bof3x::ConfigModTextOnly("disc-patch", "textonly", false, pc) &&
                  !bof3x::ConfigModTextOnly("disc-patch", "textonly", true, pc) &&
                  !bof3x::ConfigModTextOnly("disc-patch", "hack", false, pc) &&
                  !bof3x::ConfigModTextOnly("disc-patch", "nolang", false, pc) &&
                  !bof3x::ConfigModTextOnly("table-edit", "t-mod", false, pc),
              "ConfigModTextOnly: a reading row, and a disc-patch mod with no mod-<id> layer and no behaviour");
        Check(bof3x::ConfigModLayers(ph, pc, "l1,l2,l3,l4,l5,l6,l7,l8,l9,l10,l11,l12,l13,l14,l15", "en-US") ==
                  "l1,l2,l3,l4,l5,l6,l7,l8,l9,l10,l11,l12,l13,l14,l15,mod-t-mod",
              "ConfigModLayers: two layers that would pass 16 are both left off; the next mod's one still fits");
        std::vector<std::string> gone = {"mod-hack", "psp-tables"};
        Check(bof3x::ConfigModHosted("area4-walls,mod-hack-en-US,mod-textonly-en-US,psp-tables-x", gone) ==
                  "area4-walls,mod-textonly-en-US,psp-tables-x" &&
                  gone == std::vector<std::string>{"mod-hack", "psp-tables", "mod-hack-en-US"},
              "ConfigModHosted: the text layer of a mod whose tables the hosted build cannot take goes with them");

        // the ini's mods_off= and the whole hand-over
        const std::wstring game = Temp(L"bof3x_rf_game");
        MakeDirs(game + P(L"\\DAT"));
        const std::wstring ini = Temp(L"bof3x_config_tests_modsoff.ini");
        WriteAll(ini, "[bof3x]\r\nmods_off=hack, t-mod\r\n");
        bof3x::Config c1, c2, none;
        std::string err;
        Check(bof3x::ConfigLoad(ini, c1, err) && c1.mods_off == "hack, t-mod", "mods_off= kept as written", c1.mods_off);
        Check(bof3x::ConfigSave(ini, c1) && ReadAll(ini).find("\r\nmods_off=hack, t-mod\r\n") != std::string::npos &&
                  bof3x::ConfigLoad(ini, c2, err) && c2.mods_off == c1.mods_off,
              "mods_off= written as read, and read again");
        Check(bof3x::ConfigSave(ini, none) && ReadAll(ini).find("\r\nmods_off=\r\n") != std::string::npos,
              "the default writes an empty mods_off=");
    }
    {
        // DIV-0157 as amended 2026-11-12 (docs/mods.md 11): a mod's needs go into BOF3X_ON with its layers,
        // both or neither; a behaviour the release lacks keeps the mod off. The names are this test's own.
        const std::vector<std::string> known = {"SelfTestAlpha", "SelfTestBeta"};
        const std::wstring nh = Temp(L"bof3x_needs_home");
        MakeDirs(nh);
        WriteAll(nh + P(L"\\mods.toml"),
                 "[[mod]]\nid = \"hack\"\nname = \"H\"\nversion = \"1.0\"\nkind = \"disc-patch\"\nrequires = [\"en-US\"]\n"
                 "needs = [\"SelfTestBeta\", \"SelfTestAlpha\"]\nskip = [[\"shop_records\", 40, 49]]\n\n"
                 "[[mod]]\nid = \"t-mod\"\nname = \"T\"\nversion = \"1.0\"\nkind = \"table-edit\"\nrequires = []\n"
                 "needs = [\"SelfTestAlpha\"]\n\n"
                 "[[mod]]\nid = \"miss\"\nname = \"M\"\nversion = \"1.0\"\nkind = \"disc-patch\"\nrequires = [\"en-US\"]\n"
                 "needs = [\"SelfTestAlpha\", \"SelfTestGamma\"]\n\n"
                 "[[mod]]\nid = \"plain\"\nname = \"P\"\nversion = \"1.0\"\nkind = \"table-edit\"\nrequires = []\n");
        const std::wstring nc = FakeCache(L"bof3x_needs_cache",
                                          {{"mod-hack", L"dat"}, {"mod-hack-en-US", L"dat"}, {"mod-t-mod", L"exe"},
                                           {"mod-miss", L"dat"}, {"mod-miss-en-US", L"dat"}, {"mod-plain", L"exe"}},
                                          nullptr);
        const std::vector<bof3x::ModInfo> installed = bof3x::ConfigModsInstalled(nh);
        Check(installed.size() == 4 && installed[0].needs == std::vector<std::string>{"SelfTestBeta", "SelfTestAlpha"} &&
                  installed[3].needs.empty() && installed[0].required == std::vector<std::string>{"en-US"},
              "ConfigModsInstalled: needs read in mods.toml's order, beside requires; a skip line passed over");
        std::vector<bof3x::ModAsk> asks;
        const std::string layers = bof3x::ConfigModLayers(nh, nc, "area4-walls", "en-US", "", &asks, &known);
        Check(layers == "area4-walls,mod-hack,mod-hack-en-US,mod-t-mod,mod-plain",
              "ConfigModLayers: a mod that needs a behaviour the release lacks is left off, layers and all", layers);
        Check(asks.size() == 3 && asks[0].id == "hack" && asks[0].layers == std::vector<std::string>{"mod-hack", "mod-hack-en-US"} &&
                  asks[1].id == "t-mod" && asks[2].id == "plain" && asks[2].needs.empty(),
              "ConfigModLayers: each mod handed over, its layers and its needs");
        std::vector<std::string> said;
        std::string on = bof3x::ConfigModOn(asks, layers, "", "", said);
        Check(on == "SelfTestBeta,SelfTestAlpha", "ConfigModOn: two mods' needs in order, each name once", on);
        Check(said.size() == 3 && said[0] == "the mod hack (H) turns on the behavior SelfTestBeta" &&
                  said[2] == "the mod t-mod (T) turns on the behavior SelfTestAlpha",
              "ConfigModOn: a line for each behaviour, naming the mod that asked", said.empty() ? "" : said[0]);
        said.clear();
        on = bof3x::ConfigModOn(asks, layers, "SelfTestGamma, SelfTestAlpha", "", said);
        Check(on == "SelfTestGamma, SelfTestAlpha,SelfTestBeta", "ConfigModOn: on= first, as written; a need it names already not twice", on);
        asks.clear();
        bof3x::ConfigModLayers(nh, nc, "", "en-US", "hack", &asks, &known);
        said.clear();
        on = bof3x::ConfigModOn(asks, "mod-t-mod,mod-plain", "", "", said);
        Check(on == "SelfTestAlpha", "ConfigModOn: a mod mods_off= names gives no behaviour", on);
        asks.clear();
        bof3x::ConfigModLayers(nh, nc, "", "ja-JP", "", &asks, &known);
        said.clear();
        on = bof3x::ConfigModOn(asks, bof3x::ConfigModLayers(nh, nc, "", "ja-JP", "", nullptr, &known), "", "", said);
        Check(on == "SelfTestAlpha", "ConfigModOn: a disc-patch mod left off under another language gives none", on);
        asks.clear();
        const std::string all = bof3x::ConfigModLayers(nh, nc, "", "en-US", "", &asks, &known);
        said.clear();
        on = bof3x::ConfigModOn(asks, "mod-hack,mod-t-mod,mod-plain", "", "", said);
        Check(on == "SelfTestAlpha", "ConfigModOn: a mod whose layers did not all reach BOF3X_OPT gives none (the hosted pair)", on);
        said.clear();
        on = bof3x::ConfigModOn(asks, all, "", "SunderLoop,SelfTestBeta", said);
        Check(on == "SelfTestAlpha" &&
                  std::find(said.begin(), said.end(), "the mod hack (H) is not complete: off= turns off SelfTestBeta, which "
                                                      "it needs. Its data is on") != said.end(),
              "ConfigModOn: off= wins over a need, and the mod is said not to be complete", on);
        said.clear();
        Check(bof3x::ConfigModOn(asks, all, "", "*", said).empty() && bof3x::ConfigModOn(asks, all, "", "*,-SelfTestAlpha", said) ==
                  "SelfTestAlpha",
              "ConfigModOn: off=* turns every need off; -name keeps one");
        Check(bof3x::ConfigListTurnsOff("a, b", "b") && bof3x::ConfigListTurnsOff("*", "b") && !bof3x::ConfigListTurnsOff("*,-b", "b") &&
                  !bof3x::ConfigListTurnsOff("-b,*", "b") && !bof3x::ConfigListTurnsOff("bb", "b") && !bof3x::ConfigListTurnsOff("", "b"),
              "ConfigListTurnsOff: BOF3X_OFF's syntax - a name, *, and -name winning wherever it stands");
        Check(bof3x::ConfigBehavioursMissing({"SelfTestBeta", "SelfTestGamma", "Zed"}, known) ==
                  std::vector<std::string>{"SelfTestGamma", "Zed"},
              "ConfigBehavioursMissing: what the release lacks, in the mod's order");
        // this release's own list: the generated header's behaviours (none built yet, so every mod that needs one is off)
        const std::vector<std::string> release = bof3x::ConfigBehavioursKnown();
        Check(std::find(release.begin(), release.end(), "SelfTestAlpha") == release.end(),
              "ConfigBehavioursKnown: no test name in the release's list");
        if (release.empty())
            Check(bof3x::ConfigModLayers(nh, nc, "", "en-US") == "mod-plain",
                  "ConfigModLayers: with this release's list (no behaviour yet), only the mod that needs none goes");
        // on= kept as written and written back
        const std::wstring ini = Temp(L"bof3x_config_tests_on.ini");
        WriteAll(ini, "[bof3x]\r\non=SelfTestBeta, SelfTestAlpha\r\n");
        bof3x::Config c1, c2, none;
        std::string err;
        Check(bof3x::ConfigLoad(ini, c1, err) && c1.on == "SelfTestBeta, SelfTestAlpha", "on= kept as written", c1.on);
        Check(bof3x::ConfigSave(ini, c1) && ReadAll(ini).find("\r\non=SelfTestBeta, SelfTestAlpha\r\n") != std::string::npos &&
                  bof3x::ConfigLoad(ini, c2, err) && c2.on == c1.on,
              "on= written as read, and read again");
        Check(bof3x::ConfigSave(ini, none) && ReadAll(ini).find("\r\non=\r\n") != std::string::npos,
              "the default writes an empty on=");
    }
    // a layer no recipe names, whose cache tree has an exe part: the DLL's test
    const std::wstring mod = FakeCache(L"bof3x_rf_cache_mod", {{"mod-x", L"exe"}, {"mod-y", L"dat"}}, nullptr);
    dropped.clear();
    Check(bof3x::ConfigOptHosted("mod-y,mod-x", mod, dropped) == "mod-y" && dropped == std::vector<std::string>{"mod-x"},
          "ConfigOptHosted: a mod's layer with exe\\place.toml dropped by the cache's tree");
    dropped.clear();
    Check(bof3x::ConfigOptHosted("psp-music,psp-snd,psp-ryu-forms,psp-chord-one-tone", cache, dropped) ==
                  "psp-music,psp-snd,psp-ryu-forms,psp-chord-one-tone" && dropped.empty(),
          "ConfigOptHosted: the bgm, snd and dat layers kept (the hosted build takes them)");
}

// The player's switch (docs/launcher-settings.md, "off="): off= kept as
// written and written back as read, sent as BOF3X_OFF to either host when the
// environment has none; an environment's BOF3X_OFF wins; empty sends nothing.
// The names are the game's to check (detour.cpp InjectReport), not the ini's.
void TestOff() {
    const std::wstring game = Temp(L"bof3x_rf_game");
    MakeDirs(game + P(L"\\DAT"));
    const std::wstring a = Temp(L"bof3x_config_tests_off_a.ini"), b = Temp(L"bof3x_config_tests_off_b.ini");
    WriteAll(a, "[bof3x]\r\noff=*, -SunderLoop,NoSuchName\r\n");
    bof3x::Config c1;
    std::string err;
    Check(bof3x::ConfigLoad(a, c1, err) && err.empty() && c1.off == "*, -SunderLoop,NoSuchName",
          "off= kept as written, an unknown name too", c1.off);
    Check(bof3x::ConfigSave(b, c1), "off: save");
    const std::string first = ReadAll(b);
    Check(first.find("\r\noff=*, -SunderLoop,NoSuchName\r\n") != std::string::npos, "the off= line written as read");
    bof3x::Config c2;
    Check(bof3x::ConfigLoad(b, c2, err) && c2.off == c1.off, "off= survives a second load", c2.off);
    Check(bof3x::ConfigSave(b, c2) && ReadAll(b) == first, "off: a second save is byte-identical");
    bof3x::Config none;
    Check(bof3x::ConfigSave(b, none) && ReadAll(b).find("\r\noff=\r\n") != std::string::npos,
          "the default writes an empty off=");

    bof3x::Config cfg;
    cfg.off = "SunderLoop,Paralyzer_Start";
    for (bool hosted : {false, true}) {
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, cfg, hosted);
        Check(Env("BOF3X_OFF") == "SunderLoop,Paralyzer_Start",
              hosted ? "off= sent as BOF3X_OFF to the hosted build" : "off= sent as BOF3X_OFF to bof3x.exe",
              Env("BOF3X_OFF"));
    }
    ClearEnv();
    bof3::os::SetEnv("BOF3X_OFF", "Game_Clock");
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_OFF") == "Game_Clock", "an environment's BOF3X_OFF wins over off=", Env("BOF3X_OFF"));
    ClearEnv();
    bof3x::ConfigApplyEnvironment(game, none, false);
    Check(bof3::os::GetEnv("BOF3X_OFF", nullptr, 0) == 0, "an empty off= sends no BOF3X_OFF");
    Check(bof3::os::GetEnv("BOF3X_ON", nullptr, 0) == 0, "an empty on= (and no mod) sends no BOF3X_ON");
    // its other half (docs/mods.md 11): on= as BOF3X_ON, as written; the game checks the names
    bof3x::Config on;
    on.on = "SelfTestAlpha,-SelfTestBeta";
    for (bool hosted : {false, true}) {
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, on, hosted);
        Check(Env("BOF3X_ON") == "SelfTestAlpha,-SelfTestBeta", hosted ? "on= sent as BOF3X_ON to the hosted build"
                                                                       : "on= sent as BOF3X_ON to bof3x.exe",
              Env("BOF3X_ON"));
    }
    ClearEnv();
    bof3::os::SetEnv("BOF3X_ON", "SelfTestGamma");
    bof3x::ConfigApplyEnvironment(game, on, false);
    Check(Env("BOF3X_ON") == "SelfTestGamma", "an environment's BOF3X_ON wins over on=", Env("BOF3X_ON"));
    ClearEnv();
}

// The solo-character round (docs/solo-character-round.md 4): solo.champion=
// kept as written and written back, BOF3X_SOLO only while SoloCharacter is on
// as the game reads BOF3X_ON and BOF3X_OFF, the two boxes' edits of on=, and
// what the page greys. The release's behaviours are passed in as a list of
// this test's own, so the checks do not wait on the generated header.
void TestSolo() {
    const std::wstring game = Temp(L"bof3x_rf_game");
    MakeDirs(game + P(L"\\DAT"));
    const std::wstring a = Temp(L"bof3x_config_tests_solo_a.ini"), b = Temp(L"bof3x_config_tests_solo_b.ini");
    WriteAll(a, "[bof3x]\r\non=SoloCharacter, SoloChampionIfPresent\r\nsolo.champion= nina \r\n");
    bof3x::Config c1;
    std::string err;
    Check(bof3x::ConfigLoad(a, c1, err) && err.empty() && c1.solo_champion == "nina",
          "solo.champion= read, trimmed as a line is", c1.solo_champion);
    Check(bof3x::ConfigSave(b, c1), "solo: save");
    const std::string first = ReadAll(b);
    Check(first.find("\r\nsolo.champion=nina\r\n") != std::string::npos, "the solo.champion= line written");
    bof3x::Config c2;
    Check(bof3x::ConfigLoad(b, c2, err) && c2.solo_champion == "nina" && c2.on == c1.on, "solo.champion= read again");
    Check(bof3x::ConfigSave(b, c2) && ReadAll(b) == first, "solo: a second save is byte-identical");
    bof3x::Config none;
    Check(bof3x::ConfigSave(b, none) && ReadAll(b).find("\r\nsolo.champion=\r\n") != std::string::npos,
          "the default writes an empty solo.champion=");
    WriteAll(a, "[bof3x]\r\nsolo.champion=Teepo\r\n");
    bof3x::Config bad;
    Check(bof3x::ConfigLoad(a, bad, err) && err.empty() && bad.solo_champion == "Teepo",
          "a solo.champion= that is no champion kept as written (the game refuses it), no launcher error",
          bad.solo_champion);
    Check(bof3x::ConfigSave(b, bad) && ReadAll(b).find("\r\nsolo.champion=Teepo\r\n") != std::string::npos,
          "  and written back as read");

    Check(bof3x::ConfigSoloChampionIndex("ryu") == 0 && bof3x::ConfigSoloChampionIndex("peco") == 5 &&
              bof3x::ConfigSoloChampionIndex("Ryu") == -1 &&
              bof3x::ConfigSoloChampionIndex("") == -1 && std::size(bof3x::kSoloChampions) == 6,
          "the six champions, lower case ids; another case, an empty id: none");

    // the game's rule for a behaviour (behaviour.cpp Behaviour_Read)
    Check(bof3x::ConfigBehaviourOn("SoloCharacter", "", "SoloCharacter") &&
              bof3x::ConfigBehaviourOn("a SoloCharacter", "", "SoloCharacter") &&
              bof3x::ConfigBehaviourOn("*", "Game_Clock", "SoloCharacter") &&
              !bof3x::ConfigBehaviourOn("*,-SoloCharacter", "", "SoloCharacter") &&
              !bof3x::ConfigBehaviourOn("SoloCharacter", "SoloCharacter", "SoloCharacter") &&
              !bof3x::ConfigBehaviourOn("SoloCharacter", "*", "SoloCharacter") &&
              !bof3x::ConfigBehaviourOn("SoloCharacterX", "", "SoloCharacter") &&
              !bof3x::ConfigBehaviourOn("", "", "SoloCharacter"),
          "ConfigBehaviourOn: on= names it or *, no -name; off= wins (a name or *)");

    // the boxes' edits of on=
    struct Edit {
        const char* on;
        bool want;
        const char* out;
        const char* what;
    };
    const Edit edits[] = {
        {"", false, "", "an empty on=, the box off: nothing written"},
        {"", true, "SoloCharacter", "an empty on=, the box ticked: the name"},
        {"A, B", true, "A,B,SoloCharacter", "ticked over a list: added at the end, the list joined by commas"},
        {"A, SoloCharacter ,B", true, "A, SoloCharacter ,B", "already on: byte for byte"},
        {"A, SoloCharacter ,B", false, "A,B", "unticked: the name taken out"},
        {"SoloCharacter", false, "", "unticked, the only name: empty"},
        {"*", true, "*", "on= * turns it on already: byte for byte"},
        {"*", false, "*,-SoloCharacter", "unticked under *: -name added"},
        {"*,-SoloCharacter", true, "*", "ticked under * and -name: the -name taken out"},
        {"-SoloCharacter,SoloCharacter", true, "SoloCharacter", "ticked over a name and its -name: the name alone"},
        {"SoloCharacterX", true, "SoloCharacterX,SoloCharacter", "a longer name is another name"},
    };
    for (const Edit& e : edits) {
        const std::string got = bof3x::ConfigBehaviourEdit(e.on, "SoloCharacter", e.want);
        Check(got == e.out, (std::string("ConfigBehaviourEdit: ") + e.what).c_str(), got);
        Check(bof3x::ConfigListTurnsOff(got, "SoloCharacter") == e.want, "  the result says what the box says", got);
    }

    // the Release Differences page's Angel Tower Skip (DIV-0278): a code name
    // in off=, on by default; why it is grey, and the page's edit of off=
    {
        const std::string skip = bof3x::kAngelTowerSkipCode;
        const std::vector<std::string> has = {skip}, lacks = {"SelfTestAlpha"};
        Check(bof3x::ConfigCodeWhyGrey(skip.c_str(), "", &has).empty(), "Angel Tower Skip: it can be chosen");
        Check(!bof3x::ConfigCodeWhyGrey(skip.c_str(), "", &lacks).empty(), "  a release without it: grey, the reason said");
        Check(!bof3x::ConfigCodeWhyGrey(skip.c_str(), "PadReset," + skip, &has).empty(),
              "  the preset turns it off: grey, the reason said");
        Check(bof3x::ConfigCodeWhyGrey(skip.c_str(), "").empty(), "  this release has it (src/hook/code_names.h)");
        Check(!bof3x::ConfigListTurnsOff(bof3x::Config().off, skip), "  on by default");
        const std::string off = bof3x::ConfigBehaviourEdit("PadReset", skip, true);
        Check(off == "PadReset," + skip, "  Disabled: its name added to off=", off);
        Check(bof3x::ConfigBehaviourEdit(off, skip, false) == "PadReset", "  Enabled again: its name taken out");
    }

    // what the page greys
    const std::vector<std::string> both = {"SelfTestAlpha", "SoloCharacter", "SoloChampionIfPresent"};
    const std::vector<std::string> neither = {"SelfTestAlpha"};
    bof3x::Config page;
    page.on = "SoloChampionIfPresent";
    bof3x::SoloState s = bof3x::ConfigSoloState(page, false, &both);
    Check(!s.mode && s.if_present && s.mode_enabled && !s.choices_enabled && !s.if_present_enabled && !s.why.empty(),
          "the mode off: its box can change; the champion and the option grey, with the reason");
    s = bof3x::ConfigSoloState(page, true, &both);
    Check(s.mode_enabled && s.choices_enabled && s.if_present_enabled && s.why.empty(),
          "the mode's box ticked: every control can change, no reason shown");
    s = bof3x::ConfigSoloState(page, true, &neither);
    Check(!s.mode_enabled && !s.choices_enabled && !s.if_present_enabled && !s.why.empty(),
          "a release without the behaviours: every control grey, the reason said");
    page.off = "*";
    s = bof3x::ConfigSoloState(page, true, &both);
    Check(!s.mode_enabled && !s.choices_enabled && !s.why.empty(), "off= turns SoloCharacter off (*): every control grey");
    page.off = "SoloChampionIfPresent";
    s = bof3x::ConfigSoloState(page, true, &both);
    Check(s.mode_enabled && s.choices_enabled && !s.if_present_enabled && !s.why.empty(),
          "off= turns the option off: that box alone grey, the reason said");

    // the hand-over: BOF3X_SOLO only while the mode is on as the game reads it
    struct Hand {
        const char *on, *off, *env_on, *champion, *want;
        const char* what;
    };
    const Hand hands[] = {
        {"SoloCharacter", "", nullptr, "garr", "garr", "the mode on, a champion: BOF3X_SOLO"},
        {"SoloCharacter,SoloChampionIfPresent", "", nullptr, "rei", "rei", "  the option beside it changes nothing here"},
        {"", "", nullptr, "garr", nullptr, "the mode off: no BOF3X_SOLO"},
        {"SoloCharacter", "", nullptr, "", nullptr, "no champion: no BOF3X_SOLO"},
        {"SoloCharacter", "SoloCharacter", nullptr, "garr", nullptr, "off= turns the mode off: no BOF3X_SOLO"},
        {"SoloCharacter", "*", nullptr, "garr", nullptr, "off=*: no BOF3X_SOLO"},
        {"", "", "SoloCharacter", "momo", "momo", "an environment's BOF3X_ON turns it on: BOF3X_SOLO"},
        {"SoloCharacter", "", "SelfTestAlpha", "momo", nullptr, "an environment's BOF3X_ON without it: no BOF3X_SOLO"},
        {"SoloCharacter", "", nullptr, "Teepo", "Teepo", "a value that is no champion goes as written (the game refuses it)"},
    };
    for (const Hand& h : hands) {
        for (bool hosted : {false, true}) {
            ClearEnv();
            if (h.env_on) bof3::os::SetEnv("BOF3X_ON", h.env_on);
            bof3x::Config cfg;
            cfg.on = h.on;
            cfg.off = h.off;
            cfg.solo_champion = h.champion;
            bof3x::ConfigApplyEnvironment(game, cfg, hosted);
            const bool set = bof3::os::GetEnv("BOF3X_SOLO", nullptr, 0) > 0;
            Check(h.want ? set && Env("BOF3X_SOLO") == h.want : !set, h.what, Env("BOF3X_SOLO"));
        }
    }
    ClearEnv();
    bof3::os::SetEnv("BOF3X_SOLO", "peco");
    bof3x::Config cfg;
    cfg.on = "SoloCharacter";
    cfg.solo_champion = "ryu";
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_SOLO") == "peco", "an environment's BOF3X_SOLO wins over solo.champion=", Env("BOF3X_SOLO"));
    ClearEnv();
}

// A container of chunk headers as docs/DAT_CONTAINER.md has them: kind at +0,
// tag at +4, size at +8, then `size` payload bytes (zeros). Made-up chunks, no game data.
std::string FakeContainer(const std::vector<std::pair<int, std::uint32_t>>& chunks, int size = 4) {
    std::string out;
    for (const auto& [kind, tag] : chunks) {
        unsigned char h[16] = {};
        h[0] = static_cast<unsigned char>(kind);
        for (int i = 0; i < 4; ++i) h[4 + i] = static_cast<unsigned char>(tag >> (8 * i));
        for (int i = 0; i < 4; ++i) h[8 + i] = static_cast<unsigned char>(static_cast<std::uint32_t>(size) >> (8 * i));
        out.append(reinterpret_cast<const char*>(h), 16);
        out.append(static_cast<size_t>(size), '\0');
    }
    return out;
}

// The New Game round (docs/new-game-round.md 5 and 4c-LT): the Extras Page 2
// boxes over off= - whether a language layer has the grid chunk, what the page
// shows and greys, the edits of off=, and the line reaching the game as
// BOF3X_OFF. The release's code names are passed in as a list of this test's
// own, so the checks do not wait on the generated header.
void TestNewGame() {
    const std::wstring game = Temp(L"bof3x_ng_game"), cache = Temp(L"bof3x_ng_cache");
    MakeDirs(game + P(L"\\DAT"));
    MakeDirs(cache + P(L"\\loc\\en-US\\dat"));
    const std::wstring first = game + P(L"\\DAT\\en-US.FIRST.DAT"), cached = cache + P(L"\\loc\\en-US\\dat\\FIRST.DAT");
    Remove(cached);
    WriteAll(first, FakeContainer({{0, 0}, {22, 0}, {7, 3}}));
    Check(bof3x::ConfigLayerHasNameGrid(game, "en-US"), "DAT\\en-US.FIRST.DAT with kind 22 tag 0: the grid");
    Check(!bof3x::ConfigLayerHasNameGrid(game, "original"), "the original Chinese: no grid");
    Check(!bof3x::ConfigLayerHasNameGrid(game, ""), "no language: no grid");
    Check(!bof3x::ConfigLayerHasNameGrid(game, "fr-FR"), "a language with no FIRST.DAT: no grid");
    WriteAll(first, FakeContainer({{0, 0}, {21, 0}, {7, 3}}));
    Check(!bof3x::ConfigLayerHasNameGrid(game, "en-US"), "a FIRST.DAT without kind 22: no grid");
    WriteAll(first, FakeContainer({{22, 1}}));
    Check(!bof3x::ConfigLayerHasNameGrid(game, "en-US"), "kind 22 with another tag: no grid");
    WriteAll(first, FakeContainer({{22, 0}}) + "xyz");
    Check(!bof3x::ConfigLayerHasNameGrid(game, "en-US"), "headers that do not end at the file's end: no grid");
    WriteAll(first, FakeContainer({{22, 0}}));
    WriteAll(cached, FakeContainer({{0, 0}}));
    Check(!bof3x::ConfigLayerHasNameGrid(game, "en-US", cache),
          "a cache with the layer is read whole (DIV-0089): its FIRST.DAT without the chunk, no grid");
    WriteAll(cached, FakeContainer({{0, 0}, {22, 0}}));
    Check(bof3x::ConfigLayerHasNameGrid(game, "en-US", cache), "the cache's FIRST.DAT with the chunk: the grid");
    Remove(cached);
    WriteAll(cache + P(L"\\loc\\en-US\\dat\\AREA000.DAT"), "");
    Check(!bof3x::ConfigLayerHasNameGrid(game, "en-US", cache),
          "a cache with the layer and no FIRST.DAT: none, the install's not read");
    Remove((cache + P(L"\\loc\\en-US\\dat\\AREA000.DAT")));
    Check(bof3x::ConfigLayerHasNameGrid(game, "en-US", cache), "a cache without the layer: the install's file");

    const std::vector<std::string> all = {"NewGameNameEntry", "CommuNameGrid", "NewGameOptions", "SunderLoop"};
    const std::vector<std::string> older = {"SunderLoop"};
    bof3x::Config cfg;
    bof3x::NewGameState s = bof3x::ConfigNewGameState(cfg, "en-US", true, "", &all);
    Check(s.name_entry && s.options && s.name_entry_enabled && s.options_enabled && s.name_entry_why.empty() &&
              s.options_why.empty(),
          "an empty off=, the grid there: both boxes ticked and enabled, no reason");
    s = bof3x::ConfigNewGameState(cfg, "en-US", false, "", &all);
    Check(s.name_entry && !s.name_entry_enabled && s.options_enabled &&
              s.name_entry_why.find(L"English (US PlayStation script)") != std::wstring::npos,
          "no grid in the layer: the name box grey with the language named; the options box enabled");
    s = bof3x::ConfigNewGameState(cfg, "original", false, "", &all);
    Check(!s.name_entry_enabled && s.options_enabled && s.name_entry_why.find(L"Chinese") != std::wstring::npos,
          "the original Chinese: the name box grey, the reason says Chinese; the options box enabled");
    s = bof3x::ConfigNewGameState(cfg, "en-US", true, "", &older);
    Check(!s.name_entry_enabled && !s.options_enabled && !s.name_entry_why.empty() && !s.options_why.empty(),
          "a release without the code names: both boxes grey, each with its reason");
    s = bof3x::ConfigNewGameState(cfg, "en-US", true, "SunderLoop,CommuNameGrid,NewGameOptions", &all);
    Check(!s.name_entry_enabled && !s.options_enabled && s.name_entry && s.options &&
              s.name_entry_why.find(L"preset") != std::wstring::npos,
          "the preset turns them off: both grey, the boxes as off= says, the preset named");
    cfg.off = "*";
    s = bof3x::ConfigNewGameState(cfg, "en-US", true, "", &all);
    Check(!s.name_entry && !s.options && s.name_entry_enabled, "off=*: both boxes cleared, still enabled");
    cfg.off = "*,-NewGameOptions";
    s = bof3x::ConfigNewGameState(cfg, "en-US", true, "", &all);
    Check(!s.name_entry && s.options, "off=*,-NewGameOptions: the options box ticked");
    cfg.off = "CommuNameGrid";
    s = bof3x::ConfigNewGameState(cfg, "en-US", true, "", &all);
    Check(!s.name_entry && s.options, "off= turns one of the two names off: the name box cleared");
    const std::vector<std::string> release = bof3x::ConfigCodeNamesKnown();
    const bool has = std::find(release.begin(), release.end(), "NewGameNameEntry") != release.end() &&
                     std::find(release.begin(), release.end(), "CommuNameGrid") != release.end();
    s = bof3x::ConfigNewGameState(bof3x::Config(), "en-US", true, "");
    Check(s.name_entry_enabled == has, "the release's own code names decide the name box (src/hook/code_names.h)");

    struct Edit {
        const char* off;
        int names, options;
        const char* want;
    };
    const Edit edits[] = {
        {"", -1, -1, ""},
        {"", 1, 1, ""},
        {"", 0, -1, "NewGameNameEntry,CommuNameGrid"},
        {"", -1, 0, "NewGameOptions"},
        {"SunderLoop", 0, 0, "SunderLoop,NewGameNameEntry,CommuNameGrid,NewGameOptions"},
        {"SunderLoop, NewGameOptions", -1, 0, "SunderLoop, NewGameOptions"},
        {"NewGameNameEntry,CommuNameGrid,SunderLoop", 1, -1, "SunderLoop"},
        {"CommuNameGrid", 1, -1, ""},
        {"*", 1, 1, "*,-NewGameNameEntry,-CommuNameGrid,-NewGameOptions"},
        {"*,-NewGameOptions", -1, 0, "*"},
        {"*", 0, 0, "*"},
    };
    for (const Edit& e : edits) {
        const std::string got = bof3x::ConfigNewGameOffEdit(e.off, e.names, e.options);
        Check(got == e.want, (std::string("off=") + e.off + " edited to " + e.want).c_str(), got);
    }

    // what reaches the game: the ini's off= line, and BOF3X_OFF from it, for both hosts
    const std::wstring ini = Temp(L"bof3x_config_tests_newgame.ini");
    bof3x::Config page;
    page.off = bof3x::ConfigNewGameOffEdit(page.off, 0, -1);
    Check(bof3x::ConfigSave(ini, page) &&
              ReadAll(ini).find("\r\noff=NewGameNameEntry,CommuNameGrid\r\n") != std::string::npos,
          "the name box cleared: bof3x.ini says off=NewGameNameEntry,CommuNameGrid");
    bof3x::Config back;
    std::string err;
    Check(bof3x::ConfigLoad(ini, back, err) && back.off == page.off, "off= read back as written", back.off);
    for (bool hosted : {false, true}) {
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, back, hosted);
        Check(Env("BOF3X_OFF") == "NewGameNameEntry,CommuNameGrid",
              hosted ? "the hosted build is given BOF3X_OFF=NewGameNameEntry,CommuNameGrid"
                     : "bof3x.exe is given BOF3X_OFF=NewGameNameEntry,CommuNameGrid",
              Env("BOF3X_OFF"));
    }
    ClearEnv();
    Remove(ini);
    Remove(first);
}

// D395 (docs/known-defects.md): scale= 2..8 is named and goes to the game as
// BOF3X_SCALE, 2 included; an empty or missing scale= sends nothing (the game
// follows the display's scale) and is written back empty, so the ini can say
// both "k = 2" and "follow the display".
void TestScale() {
    const std::wstring game = Temp(L"bof3x_rf_game");
    MakeDirs(game + P(L"\\DAT"));
    const std::wstring a = Temp(L"bof3x_config_tests_scale_a.ini"), b = Temp(L"bof3x_config_tests_scale_b.ini");
    struct Case {
        const char* line;   // the ini's scale= line, or null for none
        bool named;
        int scale;
        const char* sent;   // BOF3X_SCALE, or null for unset
        const char* saved;  // the line ConfigSave writes
    } cases[] = {
        {"scale=2", true, 2, "2", "\r\nscale=2\r\n"},
        {"scale=5", true, 5, "5", "\r\nscale=5\r\n"},
        {"scale=8", true, 8, "8", "\r\nscale=8\r\n"},
        {"scale=", false, 2, nullptr, "\r\nscale=\r\n"},
        {nullptr, false, 2, nullptr, "\r\nscale=\r\n"},
        {"scale=9", false, 2, nullptr, "\r\nscale=\r\n"},     // outside 2..8: dropped, as before
        {"scale=1", false, 2, nullptr, "\r\nscale=\r\n"},
        {"scale=two", false, 2, nullptr, "\r\nscale=\r\n"},
    };
    for (const Case& c : cases) {
        const std::string what = c.line ? c.line : "no scale= line";
        WriteAll(a, std::string("[bof3x]\r\n") + (c.line ? c.line : "") + "\r\n");
        bof3x::Config cfg;
        std::string err;
        Check(bof3x::ConfigLoad(a, cfg, err) && err.empty(), (what + ": loads").c_str());
        Check(cfg.scale_named == c.named && cfg.scale == c.scale, (what + ": named and k as read").c_str(),
              std::to_string(cfg.scale_named) + " " + std::to_string(cfg.scale));
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, cfg, false);
        Check(c.sent ? Env("BOF3X_SCALE") == c.sent : bof3::os::GetEnv("BOF3X_SCALE", nullptr, 0) == 0,
              (what + ": BOF3X_SCALE sent as named").c_str(), Env("BOF3X_SCALE"));
        Check(bof3x::ConfigSave(b, cfg) && ReadAll(b).find(c.saved) != std::string::npos,
              (what + ": written back").c_str());
        bof3x::Config again;
        Check(bof3x::ConfigLoad(b, again, err) && again.scale_named == cfg.scale_named && again.scale == cfg.scale,
              (what + ": survives a save and a load").c_str());
    }
    bof3x::Config cfg;
    cfg.scale = 4;
    cfg.scale_named = true;
    ClearEnv();
    bof3::os::SetEnv("BOF3X_SCALE", "3");
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_SCALE") == "3", "an environment's BOF3X_SCALE wins over scale=", Env("BOF3X_SCALE"));
    ClearEnv();
}

// The presets against their reference: tools/ledger_registry.py presets'
// rows for `original` and `en-US` (presets_<language>.tsv beside this file,
// regenerated by `python tools/ledger_registry.py presets --language <l>
// --tsv tools/launcher_host/presets_<l>.tsv` when the ledger changes). Every
// entry under every preset: the same action, and for each row the same title
// and the same Switch: names - so the C++ and the tool produce the same lists.
void TestPresetsFixture() {
    const struct {
        const char* tool;
        bof3x::Preset preset;
    } names[] = {{"recommended", bof3x::Preset::kRecommended},
                 {"as-shipped", bof3x::Preset::kShipped},
                 {"repaired", bof3x::Preset::kRepaired},
                 {"playstation", bof3x::Preset::kPlayStation},
                 {"psp", bof3x::Preset::kPsp}};
    static_assert(std::size(names) == std::size(bof3x::kPresets), "a preset the fixture test does not compare");
    for (const char* language : {"original", "en-US"}) {
        const std::string path = std::string(BOF3X_LAUNCHER_HOST_DIR) + "/presets_" + language + ".tsv";
        std::string text;
        if (FILE* f = std::fopen(path.c_str(), "rb")) {
            char buf[4096];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
            std::fclose(f);
        }
        Check(!text.empty(), ("the fixture " + path + " is there").c_str());
        // (preset, id) -> action, title, switch, from the fixture
        struct Row {
            std::string preset, action, title, sw;
            unsigned id;
        };
        std::vector<Row> rows;
        size_t at = 0;
        bool header = true;
        while (at < text.size()) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(at, end - at);
            at = end + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            if (header) {   // language preset action id switch title reason
                header = false;
                continue;
            }
            std::vector<std::string> col;
            for (size_t p = 0;;) {
                const size_t t = line.find('\t', p);
                col.push_back(line.substr(p, t == std::string::npos ? std::string::npos : t - p));
                if (t == std::string::npos) break;
                p = t + 1;
            }
            if (col.size() != 7 || col[0] != language || col[3].compare(0, 4, "DIV-") != 0) {
                Check(false, "a fixture row has the tool's seven columns", line);
                continue;
            }
            rows.push_back({col[1], col[2], col[5], col[4], static_cast<unsigned>(std::atoi(col[3].c_str() + 4))});
        }
        Check(rows.size() > 100, (std::string(language) + ": the fixture holds the rows").c_str(),
              std::to_string(rows.size()));
        const std::uint8_t bit = bof3x::PresetLanguageBit(language);
        for (const auto& p : names) {
            int matched = 0, ours = 0;
            for (const bof3x::ledger::Entry* e = bof3x::ledger::kEntries; e != bof3x::ledger::kEntries + bof3x::ledger::kEntryCount; ++e) {
                const bof3x::PresetAction a = bof3x::PresetClassify(p.preset, *e, bit);
                const Row* row = nullptr;
                for (const Row& r : rows)
                    if (r.preset == p.tool && r.id == e->id) row = &r;
                const std::string what = std::string(language) + " " + p.tool + " DIV-" + std::to_string(e->id);
                if (a != bof3x::PresetAction::kNone) ++ours;
                if (!row) {
                    Check(a == bof3x::PresetAction::kNone, (what + ": the tool has no row, nor do we").c_str(),
                          bof3x::PresetActionName(a));
                    continue;
                }
                ++matched;
                Check(row->action == bof3x::PresetActionName(a), (what + ": the tool's action").c_str(),
                      std::string(bof3x::PresetActionName(a)) + ", the tool " + row->action);
                Check(row->title == e->title, (what + ": the title").c_str(), std::string(e->title));
                std::string sw;
                for (const bof3x::ledger::Switch* s = bof3x::ledger::SwitchesBegin(*e); s != bof3x::ledger::SwitchesEnd(*e); ++s)
                    sw += (sw.empty() ? "" : ", ") + std::string(s->text);
                if (sw.empty()) sw = "none";
                Check(row->sw == sw, (what + ": the Switch: names").c_str(), sw + ", the tool " + row->sw);
            }
            int theirs = 0;
            for (const Row& r : rows) theirs += r.preset == p.tool ? 1 : 0;
            Check(matched == theirs && ours == theirs,
                  (std::string(language) + " " + p.tool + ": as many entries as the tool's rows").c_str(),
                  std::to_string(ours) + " ours, " + std::to_string(theirs) + " the tool's");
        }
    }
}

// ---- The install's kind (docs/exe-retire-round.md, X1) ----------------------
//
// [build] install_kind as tools/importer.py write_manifest writes it, and the
// manifests of before it, which answer from their [cache] assets rows. Each
// install kind the project has, with an old and a new manifest, through the
// launcher's four questions: the Chinese text (ConfigOriginalAvailable,
// DIV-0102), BOF3X_CACHE_DATA=0 and BOF3X_EXEIMAGE_STRICT=1 (a preset's env
// values, EnvNotHere), BOF3X_EXEFILE=1, and the game folder. Builds, layer
// names and made-up hashes only; BOF3.exe an empty file.

std::string KindManifest(const char* policy, const char* tables, const char* kind, const char* source, bool zh,
                         bool exe = true) {
    std::string t = "[meta]\ntarget = \"pc-zh\"\n\n[build]\nbase_policy = \"" + std::string(policy) + "\"\n";
    if (exe) t += "exe_tables_from = \"" + std::string(tables) + "\"\n";
    if (kind) t += "install_kind = \"" + std::string(kind) + "\"\n";
    t += "\n[[source]]\nbuild = \"" + std::string(source) + "\"\npath = \"x\"\n\n[cache]\nassets = [\n"
         "  [\"A.DAT\", 0, \"base\", \"" + std::string(source) + ":chunk\", \"h\"],\n";
    if (zh) t += "  [\"A.DAT\", 1, \"loc/zh-CN\", \"pc-zh:chunk\", \"h\"],\n";
    t += "]\n";
    if (exe) t += "\n[exe]\nbuild = \"" + std::string(tables) + "\"\nfile = \"base/exe/data.bin\"\nsha256 = \"h\"\n";
    return t;
}

void TestInstallKind() {
    using bof3x::InstallKind;
    ClearEnv();
    // The reader: the key, its two values, an error for any other, and a
    // manifest from before it answered from its rows.
    const bof3x::CacheManifest pc = bof3x::ManifestParse(KindManifest("psx", "pc-zh", "pc", "pc-zh", true));
    const bof3x::CacheManifest disc = bof3x::ManifestParse(KindManifest("psx", "psx-us", "disc", "psx-us", false));
    const bof3x::CacheManifest pc_old = bof3x::ManifestParse(KindManifest("psx", "pc-zh", nullptr, "pc-zh", true));
    const bof3x::CacheManifest disc_old = bof3x::ManifestParse(KindManifest("psx", "psx-us", nullptr, "psx-us", false));
    Check(pc.error.empty() && pc.install_kind == "pc" && bof3x::ManifestInstallKind(pc) == InstallKind::kPc &&
              !bof3x::ManifestKindFromRows(pc),
          "install_kind = \"pc\" read, recorded");
    Check(disc.error.empty() && bof3x::ManifestInstallKind(disc) == InstallKind::kDisc && !bof3x::ManifestKindFromRows(disc),
          "install_kind = \"disc\" read, recorded");
    Check(pc_old.zh_rows && bof3x::ManifestInstallKind(pc_old) == InstallKind::kPc && bof3x::ManifestKindFromRows(pc_old),
          "no install_kind, a loc/zh-CN row: a PC install, from the rows");
    Check(!disc_old.zh_rows && bof3x::ManifestInstallKind(disc_old) == InstallKind::kDisc &&
              bof3x::ManifestKindFromRows(disc_old),
          "no install_kind, no loc/zh-CN row: a disc-built install, from the rows");
    Check(!bof3x::ManifestParse(KindManifest("psx", "psx-us", "disc", "psx-us", true)).error.size() &&
              bof3x::ManifestInstallKind(bof3x::ManifestParse(KindManifest("psx", "psx-us", "disc", "psx-us", true))) ==
                  InstallKind::kDisc,
          "the recorded kind wins over the rows");
    Check(bof3x::ManifestInstallKind(bof3x::CacheManifest()) == InstallKind::kNone, "no manifest: no kind");
    for (const char* bad : {"\"PC\"", "pc", "\"psx\"", "\"\"", "[\"pc\"]"}) {
        const bof3x::CacheManifest m = bof3x::ManifestParse(std::string("[build]\ninstall_kind = ") + bad + "\n");
        Check(m.error.find(std::string("manifest.toml's [build] install_kind is ") + bad) == 0 &&
                  !bof3x::ManifestRefusal(m, "x").empty(),
              (std::string("install_kind = ") + bad + " refused, named").c_str(), m.error);
    }
    // A disc-built cache lists the layer's slots too, each with an empty source.
    const bof3x::CacheManifest slots =
        bof3x::ManifestParse("[cache]\nassets = [\n  [\"A.DAT\", 1, \"loc/zh-CN\", \"\", \"h\"],\n]\n");
    Check(!slots.zh_rows, "a loc/zh-CN slot with no source does not count");
    Check(bof3x::ManifestInstallKind(slots) == bof3x::InstallKind::kDisc,
          "no install_kind, only source-less loc/zh-CN slots: a disc-built install");
    Check(!bof3x::ManifestParse("[cache]\noverlays = [\n  [\"A.DAT\", \"loc/zh-CN\", \"x\", \"h\"],\n]\n").zh_rows,
          "a loc/zh-CN text only in [cache] assets counts");
    // Said once: the first ask of an older manifest, never again, never for a recorded one.
    const std::string first = bof3x::ManifestKindNoteOnce(pc_old);
    Check(first.find("no [build] install_kind") != std::string::npos && first.find("a PC install") != std::string::npos,
          "an older manifest is said once, naming what it is read as", first);
    Check(bof3x::ManifestKindNoteOnce(pc_old).empty() && bof3x::ManifestKindNoteOnce(disc_old).empty() &&
              bof3x::ManifestKindNoteOnce(pc).empty(),
          "and not again");

    // The calls: a player's start does not ask the file.
    bof3x::InstallAsk player;            // the launcher's: no switch, true with no cache
    player.no_cache = true;
    player.exe_present = true;           // set, and not read: BOF3.exe beside a disc-built cache
    bof3x::InstallAsk developer = player;
    developer.developer = true;
    Check(bof3x::InstallPcDat(pc, player) && !bof3x::InstallPcDat(disc, player) && bof3x::InstallPcDat(pc_old, player) &&
              !bof3x::InstallPcDat(disc_old, player),
          "InstallPcDat: the cache's kind, the file's presence not read");
    Check(bof3x::InstallPcDat(bof3x::CacheManifest(), player), "InstallPcDat with no cache: the caller's answer");
    Check(bof3x::InstallPcDat(disc, developer), "InstallPcDat under BOF3X_EXEFILE=1: today's test, the file's presence");
    developer.exe_present = false;
    Check(!bof3x::InstallPcDat(pc, developer), "InstallPcDat under the switch with no file: false, as today");
    Check(bof3x::InstallChineseText(disc, true, player) && !bof3x::InstallChineseText(disc, false, player) &&
              bof3x::InstallChineseText(pc, false, player),
          "InstallChineseText: the loc\\zh-CN layer, or the PC's DAT\\");
    Check(bof3x::InstallImageWhole(pc, player) && !bof3x::InstallImageWhole(disc, player) &&
              !bof3x::InstallImageWhole(bof3x::ManifestParse(KindManifest("psp", "psp-jp", "disc", "psp-jp", false)), player),
          "InstallImageWhole: the image's build");
    Check(bof3x::InstallImageWhole(bof3x::ManifestParse(KindManifest("psx", "", nullptr, "pc-zh", true, false)), player) &&
              !bof3x::InstallImageWhole(bof3x::ManifestParse(KindManifest("psx", "", nullptr, "psx-us", false, false)), player),
          "InstallImageWhole with no image recorded: as InstallPcDat");
    {
        const bof3x::InstallAsk e = bof3x::InstallAskEngine(false, true);
        Check(!e.developer && e.no_cache && !bof3x::InstallPcDat(disc, e), "the engine's ask, exe host: the cache's kind");
        Check(bof3x::InstallAskEngine(true, true).developer, "the engine's ask, hosted: the developer's");
        bof3::os::SetEnv("BOF3X_EXEFILE", "1");
        Check(bof3x::InstallExeFileSwitch() && bof3x::InstallAskEngine(false, true).developer,
              "the engine's ask under BOF3X_EXEFILE=1: the developer's");
        bof3::os::SetEnv("BOF3X_EXEFILE", "0");
        Check(!bof3x::InstallExeFileSwitch(), "BOF3X_EXEFILE=0: not the switch");
        bof3::os::SetEnv("BOF3X_EXEFILE", nullptr);
    }

    // Every install kind through the launcher's own sites. The game folder
    // holds DAT\FIRST.DAT; `exe` an empty BOF3.exe beside it; the cache a
    // manifest and, with `zh_dir`, a loc\zh-CN layer on disk.
    struct Kind {
        const char* what;
        bool exe;
        const char* manifest_new;   // null: no cache
        const char* manifest_old;
        bool zh_dir;
        bool original, cache_data0, strict;
    };
    const std::string m_pc = KindManifest("psx", "pc-zh", "pc", "pc-zh", true),
                      m_pc_old = KindManifest("psx", "pc-zh", nullptr, "pc-zh", true),
                      m_disc = KindManifest("psx", "psx-us", "disc", "psx-us", false),
                      m_disc_old = KindManifest("psx", "psx-us", nullptr, "psx-us", false),
                      m_psp = KindManifest("psp", "psp-jp", "disc", "psp-jp", false),
                      m_psp_old = KindManifest("psp", "psp-jp", nullptr, "psp-jp", false);
    const Kind kinds[] = {
        {"a PC folder used in place, no cache", true, nullptr, nullptr, false, true, true, true},
        {"an install the importer made from a PC source (no BOF3.exe)", false, m_pc.c_str(), m_pc_old.c_str(), true,
         true, true, true},
        {"the same, its loc\\zh-CN layer gone", false, m_pc.c_str(), m_pc_old.c_str(), false, true, true, true},
        {"an older PC install (BOF3.exe in its game folder)", true, m_pc.c_str(), m_pc_old.c_str(), true, true, true, true},
        {"a disc-built install", false, m_disc.c_str(), m_disc_old.c_str(), false, false, false, false},
        // section 6's change: the cache's record decides where today the file did
        {"a PC folder beside a disc-built cache", true, m_disc.c_str(), m_disc_old.c_str(), false, false, false, false},
        {"a PSP-only install", false, m_psp.c_str(), m_psp_old.c_str(), false, false, false, false},
    };
    auto env_has = [](const bof3x::PresetPlan& plan, const char* k, const char* v) {
        for (const auto& kv : plan.env)
            if (kv.first == k && kv.second == v) return true;
        return false;
    };
    const std::wstring game = Temp(L"bof3x_kind_game"), cache = Temp(L"bof3x_kind_cache");
    for (const Kind& k : kinds) {
        for (int old = 0; old < 2; ++old) {
            if (!k.manifest_new && old) continue;
            ClearEnv();
            std::error_code ec;
            std::filesystem::remove_all(bof3::os::PathW(game), ec);
            std::filesystem::remove_all(bof3::os::PathW(cache), ec);
            MakeDirs(game + P(L"\\DAT"));
            WriteAll(game + P(L"\\DAT\\FIRST.DAT"), "");
            if (k.exe) WriteAll(game + P(L"\\BOF3.exe"), "");
            std::wstring root;
            if (k.manifest_new) {
                MakeDirs(cache);
                WriteAll(cache + P(L"\\manifest.toml"), old ? k.manifest_old : k.manifest_new);
                if (k.zh_dir) {
                    MakeDirs(cache + P(L"\\loc\\zh-CN\\dat"));
                    WriteAll(cache + P(L"\\loc\\zh-CN\\dat\\A.DAT"), "");
                }
                root = cache;
                bof3::os::SetEnv("BOF3X_CACHE", Narrow(cache).c_str());
            }
            const std::string what = std::string(k.what) + (k.manifest_new ? (old ? ", old manifest" : ", new manifest") : "");
            Check(bof3x::ConfigOriginalAvailable(game, root) == k.original, (what + ": the Chinese text").c_str());
            bof3x::Config cfg;
            const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(game, cfg, bof3x::Preset::kShipped, "original");
            Check(env_has(plan, "BOF3X_CACHE_DATA", "0") == k.cache_data0, (what + ": BOF3X_CACHE_DATA=0").c_str());
            Check(env_has(plan, "BOF3X_EXEIMAGE_STRICT", "1") == k.strict, (what + ": BOF3X_EXEIMAGE_STRICT=1").c_str());
            Check(bof3x::InstallGameFolder(game), (what + ": a game folder").c_str());
            // The developer's switch: today's test, the file's presence
            bof3::os::SetEnv("BOF3X_EXEFILE", "1");
            Check(bof3x::ConfigOriginalAvailable(game, root) == (k.exe || k.zh_dir),
                  (what + ": the Chinese text under BOF3X_EXEFILE=1, as today").c_str());
            const bof3x::PresetPlan dev = bof3x::ConfigPresetPlan(game, cfg, bof3x::Preset::kShipped, "original");
            bof3::os::SetEnv("BOF3X_EXEFILE", nullptr);
            Check(env_has(dev, "BOF3X_CACHE_DATA", "0") == k.exe && env_has(dev, "BOF3X_EXEIMAGE_STRICT", "1") == k.exe,
                  (what + ": BOF3X_CACHE_DATA=0 and STRICT=1 under BOF3X_EXEFILE=1, as today").c_str());
        }
    }
    // BOF3X_EXEIMAGE alone names the cache when BOF3X_CACHE does not
    {
        ClearEnv();
        bof3::os::SetEnv("BOF3X_EXEIMAGE", Narrow(cache).c_str());   // the PSP-only cache, old manifest, from the loop
        Check(!bof3x::ConfigOriginalAvailable(game, L""), "BOF3X_EXEIMAGE's cache read for the kind when BOF3X_CACHE is unset");
        ClearEnv();
    }
    Check(!bof3x::InstallGameFolder(cache) && !bof3x::InstallGameFolder(L""), "a cache is not a game folder; nor is no folder");
    std::error_code ec;
    std::filesystem::remove_all(bof3::os::PathW(game), ec);
    std::filesystem::remove_all(bof3::os::PathW(cache), ec);
}

// docs/exe-retire-round.md X3: what the Sources page sets up before a player's
// start (start.h StartSetUpFor). Facts only: the rule asks no file, so no
// folder is made. Each install kind with no image of .data, and each case the
// refusal (StartRefuseNoImage) keeps.
void TestStartSetUp() {
    using bof3x::StartSetUp;
    using bof3x::StartSetUpFor;
    // DIV-0261, DIV-0277: which line of bof3x.ini opens the settings window.
    for (const bool show : {false, true})
        for (const bool recomp : {false, true}) {
            const std::string at = std::string(" (show_launcher=") + (show ? "1" : "0") + ", recomplauncher_window=" + (recomp ? "1)" : "0)");
            Check(bof3x::StartWindowWanted(bof3x::RecompMode::kNone, show, recomp) == show,
                  ("no RecompLauncher: show_launcher decides" + at).c_str());
            Check(bof3x::StartWindowWanted(bof3x::RecompMode::kDesktop, show, recomp) == recomp,
                  ("RecompLauncher's desktop: recomplauncher_window decides" + at).c_str());
            Check(!bof3x::StartWindowWanted(bof3x::RecompMode::kBigPicture, show, recomp),
                  ("RecompLauncher's Big Picture: no window" + at).c_str());
        }
    bof3x::StartSetUpAsk none;            // a player's start with the dialog, nothing there
    Check(StartSetUpFor(none) == StartSetUp::kFirstRun, "no game folder, no cache, not named: the first run, as before");
    bof3x::StartSetUpAsk pc = none;       // a PC folder used in place, no cache (the working folder)
    pc.game_folder = true;
    Check(StartSetUpFor(pc) == StartSetUp::kThisFolder, "a game folder elsewhere, no cache: set up in place");
    bof3x::StartSetUpAsk a = pc;
    a.named = true;
    Check(StartSetUpFor(a) == StartSetUp::kThisFolder, "  the same named by --game or BOF3_GAME_DIR: set up in place");
    a = pc;
    a.cache = true;                       // the home's cache, built before the image existed (no base\exe)
    Check(StartSetUpFor(a) == StartSetUp::kThisFolder, "  the same beside the home's cache with no image: set up in place");
    a.cache_image = true;
    Check(StartSetUpFor(a) == StartSetUp::kNone, "  the same beside a cache with an image: nothing, the game starts");
    a = pc;
    a.home_game = true;                   // a disc-built game\ whose cache was deleted
    Check(StartSetUpFor(a) == StartSetUp::kFirstRun, "the home's own game folder, no cache: the first run again");
    a.cache = true;
    Check(StartSetUpFor(a) == StartSetUp::kFirstRun, "  its cache with no image: the first run");
    a = pc;
    a.home_game = true;
    a.named = true;
    Check(StartSetUpFor(a) == StartSetUp::kThisFolder, "  the home's game folder named: set up in place");
    a = pc;
    a.cache = true;
    a.cache_chosen = true;                // cache= or BOF3X_CACHE names a cache with no image
    Check(StartSetUpFor(a) == StartSetUp::kNone, "a cache the player chose has no image: nothing, the refusal");
    a = none;
    a.named = true;
    Check(StartSetUpFor(a) == StartSetUp::kNone, "no game folder, named: nothing, as before");
    a = none;
    a.cache = true;
    Check(StartSetUpFor(a) == StartSetUp::kNone, "no game folder, a cache: nothing, as before");
    // Never: the refusal stays under each of these, for every case above.
    for (const bof3x::StartSetUpAsk& base : {none, pc}) {
        a = base;
        a.want_dialog = 0;
        Check(StartSetUpFor(a) == StartSetUp::kNone, "--no-config (and the windowless launcher): nothing, the refusal");
        a = base;
        a.self_test = true;
        Check(StartSetUpFor(a) == StartSetUp::kNone, "BOF3X_SELFTEST_ONLY: nothing, the refusal");
        a = base;
        a.hosted = true;
        Check(StartSetUpFor(a) == StartSetUp::kNone, "the hosted build: nothing");
        a = base;
        a.exe_read = true;
        Check(StartSetUpFor(a) == StartSetUp::kNone, "BOF3X_EXEFILE=1 with the file: nothing, the file is read");
        a = base;
        a.exe_image_set = true;
        Check(StartSetUpFor(a) == StartSetUp::kNone, "BOF3X_EXEIMAGE set: nothing, it names the image");
        a = base;
        a.want_dialog = 1;
        Check(StartSetUpFor(a) == StartSetUpFor(base), "--config: as the settings' default");
    }
}

// docs/exe-retire-round.md X2: BOF3X_EXEFILE=1 is the developer's switch. A
// preset never sets it, also on a PC folder with BOF3.exe there (it did: As
// shipped and Repaired turned DIV-0212 off through it); the environment's is
// kept. The hosted build asks the file as the switch does (ConfigOriginalAvailable's
// `hosted`). An empty BOF3.exe; no game data.
void TestExeFileDeveloper() {
    ClearEnv();
    const std::wstring game = Temp(L"bof3x_x2_game"), cache = Temp(L"bof3x_x2_cache");
    std::error_code ec;
    std::filesystem::remove_all(bof3::os::PathW(game), ec);
    std::filesystem::remove_all(bof3::os::PathW(cache), ec);
    MakeDirs(game + P(L"\\DAT"));
    WriteAll(game + P(L"\\DAT\\FIRST.DAT"), "");
    WriteAll(game + P(L"\\BOF3.exe"), "");
    auto sets = [](const bof3x::PresetPlan& plan, const char* k) {
        for (const auto& kv : plan.env)
            if (kv.first == k) return true;
        return false;
    };
    // DIV-0212's Player: never since X6 (the owner's decision 2, 2026-11-19):
    // no preset turns it off, so it is left alone (kNever), never sent.
    auto action_212 = [](const bof3x::PresetPlan& plan) {
        for (const auto& item : plan.items)
            if (item.entry->id == 212) return static_cast<int>(item.action);
        return -1;
    };
    bof3x::Config cfg;
    for (bof3x::Preset p : {bof3x::Preset::kShipped, bof3x::Preset::kRepaired}) {
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(game, cfg, p, "original");
        Check(!sets(plan, "BOF3X_EXEFILE"), "a preset on a PC folder with BOF3.exe does not set BOF3X_EXEFILE");
        Check(action_212(plan) == static_cast<int>(bof3x::PresetAction::kNever),
              "  DIV-0212 is left alone: Player never, the developer's switch", std::to_string(action_212(plan)));
    }
    bof3::os::SetEnv("BOF3X_EXEFILE", "1");
    {
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(game, cfg, bof3x::Preset::kShipped, "original");
        Check(!sets(plan, "BOF3X_EXEFILE") && action_212(plan) == static_cast<int>(bof3x::PresetAction::kNever),
              "the environment's BOF3X_EXEFILE=1: the preset neither sets nor changes it");
    }
    bof3::os::SetEnv("BOF3X_EXEFILE", nullptr);

    // A PC folder beside a disc-built cache: the cache's record decides a
    // player's start (X1); the hosted build, inside the file, asks it.
    MakeDirs(cache);
    WriteAll(cache + P(L"\\manifest.toml"), KindManifest("psx", "psx-us", "disc", "psx-us", false));
    Check(!bof3x::ConfigOriginalAvailable(game, cache), "a player's start beside a disc-built cache: no Chinese text");
    Check(bof3x::ConfigOriginalAvailable(game, cache, true), "the hosted build there: the file's DAT, the Chinese text");
    std::filesystem::remove_all(bof3::os::PathW(game), ec);
    std::filesystem::remove_all(bof3::os::PathW(cache), ec);
    ClearEnv();
}

// DIV-0102 as amended 2026-12-12: the language that the start chooses on an
// install without the Chinese text is one the ini then names.
void TestLanguageDefaulted() {
    ClearEnv();
    std::error_code ec;
    const std::wstring disc = Temp(L"bof3x_lang_disc"), pc = Temp(L"bof3x_lang_pc"), cache = Temp(L"bof3x_lang_cache");
    std::filesystem::remove_all(bof3::os::PathW(disc), ec);
    std::filesystem::remove_all(bof3::os::PathW(cache), ec);
    // The cache's record says what the install is (DIV-0102 as amended 2026-11-19): built from the US disc alone.
    MakeDirs(cache);
    WriteAll(cache + P(L"\\manifest.toml"), KindManifest("psx", "psx-us", "disc", "psx-us", false));
    std::filesystem::remove_all(bof3::os::PathW(pc), ec);
    MakeDirs(disc + P(L"\\DAT"));
    WriteAll(disc + P(L"\\DAT\\fr-FR.FIRST.DAT"), "");
    WriteAll(disc + P(L"\\DAT\\en-US.FIRST.DAT"), "");
    MakeDirs(pc + P(L"\\DAT"));
    WriteAll(pc + P(L"\\DAT\\FIRST.DAT"), "");
    WriteAll(pc + P(L"\\BOF3.exe"), "");
    WriteAll(pc + P(L"\\DAT\\en-US.FIRST.DAT"), "");
    const std::wstring ini = disc + P(L"\\bof3x.ini");
    std::string why;

    bof3x::Config c;
    c.cache = bof3x::ConfigToUtf8(cache);
    Check(!bof3x::ConfigLanguageDefaulted(c), "no start yet: no language chosen for the player");
    Check(bof3x::ConfigResolveLanguage(disc, c, why) && c.language == "en-US", "discs only, no language=: the first held",
          c.language + " " + why);
    Check(bof3x::ConfigLanguageDefaulted(c), "  and that is the start's choice");
    Check(bof3x::ConfigSave(ini, c) && ReadAll(ini).find("\r\nlanguage=en-US\r\n") != std::string::npos,
          "  the ini names it when saved");
    bof3x::Config back;
    bof3x::ConfigLoad(ini, back, why);
    Check(back.language == "en-US" && back.language_named && !bof3x::ConfigLanguageDefaulted(back),
          "  read again, the language is named: no second save");

    bof3x::Config named;
    named.cache = bof3x::ConfigToUtf8(cache);
    named.language = "fr-FR";
    named.language_named = true;
    Check(bof3x::ConfigResolveLanguage(disc, named, why) && named.language == "fr-FR" &&
              !bof3x::ConfigLanguageDefaulted(named),
          "a named language held: kept, not the start's choice");

    // DIV-0263: which refusal is the player's choice of a language not held
    // (RecompLauncher's exit code 31), and which is not.
    bool not_held = true;
    Check(bof3x::ConfigResolveLanguage(disc, named, why, false, &not_held) && !not_held,
          "a named language held: not_held false");
    bof3x::Config orig;
    orig.cache = bof3x::ConfigToUtf8(cache);
    orig.language = "original";
    orig.language_named = true;
    not_held = false;
    Check(!bof3x::ConfigResolveLanguage(disc, orig, why, false, &not_held) && not_held &&
              why.find("language=original") != std::string::npos,
          "language=original on discs only: refused, not_held true", why);
    bof3x::Config ja;
    ja.cache = bof3x::ConfigToUtf8(cache);
    ja.language = "ja-JP";
    ja.language_named = true;
    not_held = false;
    Check(!bof3x::ConfigResolveLanguage(disc, ja, why, false, &not_held) && not_held,
          "language=ja-JP not built: refused, not_held true", why);
    Check(!bof3x::ConfigResolveLanguage(disc, ja, why), "  and the same without not_held", why);
    bof3::os::SetEnv("BOF3X_LANG", "original");
    not_held = true;
    Check(!bof3x::ConfigResolveLanguage(disc, orig, why, false, &not_held) && !not_held,
          "BOF3X_LANG=original: refused, not_held false (the environment, not a choice in the settings)", why);
    bof3::os::SetEnv("BOF3X_LANG", nullptr);

    bof3x::Config p;
    Check(bof3x::ConfigResolveLanguage(pc, p, why) && p.language == "original" && !bof3x::ConfigLanguageDefaulted(p),
          "a PC install: the Chinese text, and no line to write", p.language + " " + why);
    std::filesystem::remove_all(bof3::os::PathW(disc), ec);
    std::filesystem::remove_all(bof3::os::PathW(pc), ec);
    std::filesystem::remove_all(bof3::os::PathW(cache), ec);
    ClearEnv();
}

// The plan at launch on a fake install: what goes to BOF3X_OFF, which ini
// values the game gets, which env values are set, and the install rules.
void TestPresetPlan() {
    using bof3x::Preset;
    const std::wstring pc = Temp(L"bof3x_pr_pc"), disc = Temp(L"bof3x_pr_disc");
    MakeDirs(pc + P(L"\\DAT"));
    MakeDirs(pc + P(L"\\BGM"));
    MakeDirs(disc + P(L"\\DAT"));
    WriteAll(pc + P(L"\\BOF3.exe"), "");          // an empty file: the install rules ask only that it is there
    WriteAll(pc + P(L"\\BGM\\001.DAT"), "");
    ClearEnv();

    // preset= round trip, the default, an unknown value
    const std::wstring a = Temp(L"bof3x_config_tests_preset_a.ini"), b = Temp(L"bof3x_config_tests_preset_b.ini");
    for (const bof3x::PresetInfo& p : bof3x::kPresets) {
        WriteAll(a, std::string("[bof3x]\r\npreset=") + p.name + "\r\n");
        bof3x::Config c;
        std::string err;
        Check(bof3x::ConfigLoad(a, c, err) && c.preset == p.id, (std::string("preset=") + p.name + " read").c_str());
        Check(bof3x::ConfigSave(b, c) && ReadAll(b).find(std::string("\r\npreset=") + p.name + "\r\n") != std::string::npos,
              (std::string("preset=") + p.name + " written back").c_str());
    }
    {
        bof3x::Config c;
        Check(c.preset == Preset::kRecommended, "the default preset is recommended");
        Check(bof3x::ConfigSave(b, c) && ReadAll(b).find("\r\npreset=recommended\r\n") != std::string::npos,
              "the default writes preset=recommended");
        WriteAll(a, "[bof3x]\r\npreset=shiped\r\n");
        c.preset = Preset::kRepaired;
        std::string err;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.preset == Preset::kRecommended,
              "an unknown preset= is the default");
    }
    // BOF3X_PRESET wins; an unknown one is refused
    {
        bof3x::Config c;
        std::string err;
        bof3::os::SetEnv("BOF3X_PRESET", "playstation");
        Check(bof3x::ConfigPresetFromEnvironment(c, err) && c.preset == Preset::kPlayStation,
              "BOF3X_PRESET wins over preset=");
        bof3::os::SetEnv("BOF3X_PRESET", "asshipped");
        Check(!bof3x::ConfigPresetFromEnvironment(c, err) && err.find("asshipped") != std::string::npos,
              "an unknown BOF3X_PRESET is refused, named", err);
        bof3::os::SetEnv("BOF3X_PRESET", nullptr);
    }

    // Recommended: nothing
    bof3x::Config cfg;
    {
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(pc, cfg, Preset::kRecommended, "original");
        Check(plan.items.empty() && plan.off.empty() && plan.ini.empty() && plan.env.empty(),
              "recommended turns off nothing");
        const bof3x::Config played = bof3x::ConfigPresetApply(cfg, plan);
        Check(played.off.empty() && played.display == cfg.display && !played.scale_named,
              "recommended gives the game the ini as read");
    }

    auto has = [](const std::vector<std::pair<std::string, std::string>>& l, const char* k, const char* v) {
        for (const auto& kv : l)
            if (kv.first == k && kv.second == v) return true;
        return false;
    };
    auto names = [](const std::string& list) {
        std::vector<std::string> out;
        for (size_t p = 0; p <= list.size();) {
            const size_t c = std::min(list.find(',', p), list.size());
            if (c > p) out.push_back(list.substr(p, c - p));
            p = c + 1;
        }
        return out;
    };
    auto item = [](const bof3x::PresetPlan& plan, unsigned id) -> const bof3x::PresetPlan::Item* {
        for (const auto& it : plan.items)
            if (it.entry->id == id) return &it;
        return nullptr;
    };

    // As shipped on a PC install, the original text
    {
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(pc, cfg, Preset::kShipped, "original");
        int off = 0;
        for (const auto& it : plan.items) off += it.action == bof3x::PresetAction::kOff ? 1 : 0;
        // 93 since DIV-0212 became Player never (the exe-retire round's X6, the owner's decision 2): it was 94;
        // 95 with DIV-0246 and DIV-0247 (2026-11-25, both off with DIV-0071's switch);
        // 96 with DIV-0248 (the state-by-name round's SaveCameFrom, merged 2026-11-26);
        // 96 again with DIV-0246 withdrawn (2026-11-30, Player never), from 97;
        // 97 with DIV-0264 (PsxSoundLevels, 2026-12-15);
        // 98 with DIV-0266 (present=vsync, the original's flip at the refresh, 2026-12-17);
        // 99 with DIV-0278 (the Angel Tower skip, 2026-12-31).
        Check(off == 99, "as shipped, original: 99 entries off, as the tool's table", std::to_string(off));
        const std::vector<std::string> n = names(plan.off);
        Check(std::find(n.begin(), n.end(), "SunderLoop") != n.end() &&
                  std::find(n.begin(), n.end(), "Game_Clock") != n.end(),
              "as shipped: SunderLoop and Game_Clock in BOF3X_OFF", plan.off);
        Check(std::find(n.begin(), n.end(), "Paralyzer_Start") == n.end(), "as shipped: no detour name (costly)");
        Check(std::find(n.begin(), n.end(), "YesNoLayout") == n.end(),
              "as shipped, original: no Latin layout (Languages: omits original)");
        std::vector<std::string> sorted = n;
        std::sort(sorted.begin(), sorted.end());
        Check(std::adjacent_find(sorted.begin(), sorted.end()) == sorted.end(), "as shipped: each code name once");
        Check(has(plan.ini, "display", "windowed") && has(plan.ini, "scale", "2") && has(plan.ini, "background", "0") &&
                  has(plan.ini, "music", "pc") && has(plan.ini, "opt", "none"),
              "as shipped: display=windowed, scale=2, background=0, music=pc, opt=none");
        Check(has(plan.env, "BOF3X_FRAME_MS", "33.334") && has(plan.env, "BOF3X_LAYERING", "0") &&
                  has(plan.env, "BOF3X_CACHE_DATA", "0") && has(plan.env, "BOF3X_EXEIMAGE_STRICT", "1"),
              "as shipped on a PC install: the env values, the PC-only ones included");
        int staging = 0;
        for (const auto& kv : plan.env) staging += kv.first == "BOF3X_WIDE_STAGING" ? 1 : 0;
        Check(staging == 1, "as shipped: BOF3X_WIDE_STAGING once for its two entries");
        Check(!has(plan.env, "BOF3X_MUSIC", "seq"), "as shipped: music=pc decides BOF3X_MUSIC, not seq");
        const auto* d150 = item(plan, 150);
        Check(d150 && d150->kept.size() == 1 && d150->kept[0].second.find("music=pc") != std::string::npos,
              "DIV-0150's BOF3X_MUSIC=seq is kept: the preset's music=pc decides");
        Check(bof3x::PresetOverrides(plan, "display") && bof3x::PresetOverrides(plan, "music") &&
                  !bof3x::PresetOverrides(plan, "wide"),
              "PresetOverrides names the keys the preset sets");

        bof3x::Config mine = cfg;
        mine.off = "-SunderLoop";
        mine.wide = 1;
        mine.display = bof3x::Display::kFullscreen;
        const bof3x::Config played = bof3x::ConfigPresetApply(mine, plan);
        Check(played.off == plan.off + ",-SunderLoop", "off=: the preset's names, then the player's list", played.off);
        Check(played.display == bof3x::Display::kWindowed && played.scale_named && played.scale == 2 &&
                  !played.background && played.music == "pc" && played.opt == "none",
              "the game gets the preset's ini values");
        Check(played.wide == 1 && mine.display == bof3x::Display::kFullscreen && mine.off == "-SunderLoop",
              "the player's other keys, and the settings read, are not changed");

        ClearEnv();
        for (const char* v : {"BOF3X_PRESET", "BOF3X_FRAME_MS", "BOF3X_LAYERING", "BOF3X_BACKGROUND"})
            bof3::os::SetEnv(v, nullptr);
        bof3::os::SetEnv("BOF3X_LAYERING", "1");   // the environment's wins
        bof3x::ConfigPresetEnvironment(plan);
        Check(Env("BOF3X_PRESET") == "shipped", "BOF3X_PRESET goes to the game", Env("BOF3X_PRESET"));
        Check(Env("BOF3X_FRAME_MS") == "33.334", "an env value is set", Env("BOF3X_FRAME_MS"));
        Check(Env("BOF3X_LAYERING") == "1", "an env value the environment has is kept", Env("BOF3X_LAYERING"));
        bof3x::ConfigApplyEnvironment(pc, played, false);
        Check(Env("BOF3X_SCALE") == "2" && Env("BOF3X_BACKGROUND") == "0" && Env("BOF3X_MUSIC") == "pc",
              "the launcher sends the preset's ini values", Env("BOF3X_SCALE") + Env("BOF3X_BACKGROUND") + Env("BOF3X_MUSIC"));
        Check(Env("BOF3X_OFF") == played.off, "BOF3X_OFF is the union", Env("BOF3X_OFF"));
        bof3::os::SetEnv("BOF3X_OFF", "Game_Clock");
        bof3x::ConfigApplyEnvironment(pc, played, false);
        Check(Env("BOF3X_OFF") == "Game_Clock", "an environment's BOF3X_OFF wins over the preset", Env("BOF3X_OFF"));
        for (const char* v : {"BOF3X_PRESET", "BOF3X_FRAME_MS", "BOF3X_LAYERING", "BOF3X_BACKGROUND", "BOF3X_TILE1",
                              "BOF3X_LINES", "BOF3X_MUSIC_LOOPS", "BOF3X_SIDE_DUP", "BOF3X_EXEIMAGE_STRICT",
                              "BOF3X_WIDE_STAGING", "BOF3X_WIDE_HIDE", "BOF3X_FBGRAB"})
            bof3::os::SetEnv(v, nullptr);
        ClearEnv();
    }

    // The same on a disc-built install: the install rules. Its cache says what
    // it is (docs/exe-retire-round.md X1); with none, a folder could only be a PC's.
    {
        const std::wstring disc_cache =
            FakeCache(L"bof3x_pr_disc_cache", {}, KindManifest("psx", "psx-us", "disc", "psx-us", false).c_str());
        bof3::os::SetEnv("BOF3X_CACHE", Narrow(disc_cache).c_str());
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(disc, cfg, Preset::kShipped, "en-US");
        bof3::os::SetEnv("BOF3X_CACHE", nullptr);
        Check(!bof3x::PresetOverrides(plan, "music"), "disc-built: no music=pc (no BGM folder)");
        Check(!has(plan.env, "BOF3X_CACHE_DATA", "0") && !has(plan.env, "BOF3X_EXEIMAGE_STRICT", "1"),
              "disc-built: no BOF3X_CACHE_DATA=0, no BOF3X_EXEIMAGE_STRICT=1");
        Check(has(plan.env, "BOF3X_MUSIC", "seq"), "disc-built: BOF3X_MUSIC=seq, as music=pc is not taken");
        const auto* d87 = item(plan, 87);
        const auto* d89 = item(plan, 89);
        const auto* d101 = item(plan, 101);
        Check(d87 && d87->not_here.size() == 1 && d89 && d89->not_here.size() == 1 && d101 && d101->not_here.size() == 1,
              "disc-built: DIV-0087, 0089 and 0101 listed as not on this install");
        Check(names(plan.off).size() > names(bof3x::ConfigPresetPlan(pc, cfg, Preset::kShipped, "original").off).size(),
              "en-US: more code names than original (the Latin layouts)");
    }

    // opt=: the preset sets it only over the default list
    {
        bof3x::Config mine = cfg;
        mine.opt = "psp-art,area4-walls";
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(pc, mine, Preset::kShipped, "original");
        const auto* d80 = item(plan, 80);
        Check(!bof3x::PresetOverrides(plan, "opt") && d80 && d80->kept.size() == 1,
              "a player's own opt= list is kept: DIV-0080 listed as kept");
    }

    // Repaired keeps Intent; PlayStation turns off DIV-0123 and offers DIV-0012
    {
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(pc, cfg, Preset::kRepaired, "en-US");
        for (const auto& it : plan.items)
            if (it.action == bof3x::PresetAction::kOff)
                Check(it.entry->tier == bof3x::ledger::Tier::Sensible || it.entry->tier == bof3x::ledger::Tier::Extension,
                      "repaired turns off only Sensible and Extension entries", std::to_string(it.entry->id));
        // New Game's two screens are Intent (the owner, 2026-11-15): every preset but As shipped keeps them
        for (Preset p : {Preset::kRepaired, Preset::kPlayStation})
            for (const char* lang : {"en-US", "original"}) {
                const bof3x::PresetPlan keep = bof3x::ConfigPresetPlan(pc, cfg, p, lang);
                const std::vector<std::string> n = names(keep.off);
                Check(!item(keep, 231) && !item(keep, 232) &&
                          std::find(n.begin(), n.end(), "NewGameNameEntry") == n.end() &&
                          std::find(n.begin(), n.end(), "NewGameOptions") == n.end(),
                      (std::string("repaired and playstation keep DIV-0231 and DIV-0232, ") + lang).c_str(), keep.off);
            }
        const bof3x::PresetPlan ps = bof3x::ConfigPresetPlan(pc, cfg, Preset::kPlayStation, "en-US");
        const auto* d123 = item(ps, 123);
        const auto* d12 = item(ps, 12);
        Check(d123 && d123->action == bof3x::PresetAction::kOff && has(ps.env, "BOF3X_WIDE_STAGING", "0"),
              "playstation turns off DIV-0123 (Toward psp alone)");
        Check(d12 && d12->action == bof3x::PresetAction::kAlsoAvailable, "playstation offers DIV-0012");
        Check(ps.off.empty() && ps.ini.empty(), "playstation: no code name and no ini value today");
        Check(ps.sets.empty() && !bof3x::PresetSets(ps, "wide"), "playstation sets no setting of its own");
    }

    // PSP (the owner's calls of 2026-11-23): the PlayStation's rule for the
    // PSP, and the settings it sets - the 16:9 picture, the three suites at
    // the PSP's side as the pages write them, the PSP's music.
    {
        auto setting = [](const bof3x::PresetPlan& plan, const char* what) -> const bof3x::PresetPlan::Setting* {
            for (const auto& s : plan.sets)
                if (s.what == what) return &s;
            return nullptr;
        };
        using State = bof3x::PresetPlan::Setting::State;
        // A PC install with a PC + US + PSP-EU cache: audio, data and the music
        // built; the graphics layers not built.
        const std::wstring psp_cache = FakeCache(L"bof3x_pr_psp_cache",
                                                 {{"psp-music", L"bgm"}, {"psp-snd", L"snd"}, {"psp-tables", L"exe"},
                                                  {"psp-ryu-forms", L"dat"}, {"psp-names-en-150", L"dat"}},
                                                 kManifestLayers);
        bof3x::Config mine = cfg;
        mine.cache = bof3x::ConfigToUtf8(psp_cache);
        ClearEnv();
        bof3::os::SetEnv("BOF3X_WIDE", nullptr);
        const bof3x::PresetPlan plan = bof3x::ConfigPresetPlan(pc, mine, Preset::kPsp, "original");
        const auto* d80 = item(plan, 80);
        const auto* d87 = item(plan, 87);
        const auto* d123 = item(plan, 123);
        Check(d80 && d80->action == bof3x::PresetAction::kOff && d87 && d87->action == bof3x::PresetAction::kOff,
              "psp turns off DIV-0080 and DIV-0087 (Toward psx alone)");
        Check(!d123, "psp keeps DIV-0123 (Toward psp alone)");
        Check(has(plan.ini, "wide", "1") && bof3x::PresetSets(plan, "wide") && bof3x::PresetOverrides(plan, "wide"),
              "psp sets wide=1, the 16:9 picture");
        // opt=: the suites' PSP layers over DIV-0080's opt=none, as the pages write them
        Check(has(plan.ini, "opt", "psp-snd,psp-tables,psp-names-en-150,psp-ryu-forms"),
              "psp: opt= the audio and data suites' PSP layers, area4-walls off (DIV-0080)");
        Check(has(plan.ini, "psp", "duel-loss,myria-item"), "psp: psp= the data suite's two battle rules");
        Check(has(plan.ini, "music", "pc") == false && has(plan.ini, "music", "psp"), "psp: music=psp, not music=pc");
        Check(d87 && d87->kept.size() == 1 && d87->kept[0].second.find("music=psp") != std::string::npos,
              "DIV-0087's music=pc is listed as kept: the preset sets music=psp");
        Check(d80 && d80->kept.empty(), "DIV-0080 is still carried out: opt= is built on its opt=none");
        const auto* d150 = item(plan, 150);
        Check(!has(plan.env, "BOF3X_MUSIC", "seq") && d150 && d150->kept.size() == 1 &&
                  d150->kept[0].second.find("music=psp") != std::string::npos,
              "DIV-0150's BOF3X_MUSIC=seq is kept: the preset's music=psp decides");
        const auto* gfx = setting(plan, "graphics");
        const auto* aud = setting(plan, "audio");
        const auto* dat = setting(plan, "data");
        const auto* mus = setting(plan, "music");
        Check(gfx && gfx->state == State::kNotHere && !gfx->why.empty() && !bof3x::PresetSets(plan, "graphics"),
              "psp: the graphics suite is not on this install (its layers are not built)", gfx ? gfx->why : "");
        Check(aud && aud->state == State::kSet && dat && dat->state == State::kSet && bof3x::PresetSets(plan, "audio") &&
                  bof3x::PresetSets(plan, "data"),
              "psp: the audio and data suites are set");
        Check(dat && !dat->members_not_here.empty(), "psp: the data suite lists the members it cannot play here");
        Check(mus && mus->state == State::kSet && bof3x::PresetSets(plan, "music"), "psp: the music is set");
        Check(bof3x::ConfigPresetWhyNot(pc, mine, Preset::kPsp).empty(), "psp: the Preset box offers it on this install");
        // exactly what the pages write for the PSP's side
        {
            bof3x::SuiteInputs in;
            in.manifest = bof3x::ManifestRead(psp_cache);
            in.installed = [&](const char* layer) { return bof3x::ConfigOptInstalled(pc, layer, psp_cache, psp_cache); };
            in.language = "original";
            in.opt = "none";
            in.defaults = bof3x::ConfigOptDefaultInstalled(pc, psp_cache);
            const std::vector<bof3x::SuiteState> v = bof3x::SuitesEvaluate(in);
            Check(has(plan.ini, "opt", bof3x::SuitesOptEdit("none", in.defaults, v, {1, 1, 1}).c_str()) &&
                      has(plan.ini, "psp", bof3x::SuitesPspEdit("", v, {1, 1, 1}).c_str()),
                  "psp: opt= and psp= are SuitesOptEdit's and SuitesPspEdit's for the PSP's side");
        }
        bof3x::ConfigPresetReport(plan);   // the stderr block, to read in the run's output
        const bof3x::Config played = bof3x::ConfigPresetApply(mine, plan);
        Check(played.wide == 1 && played.music == "psp" && played.psp == "duel-loss,myria-item" &&
                  played.opt == "psp-snd,psp-tables,psp-names-en-150,psp-ryu-forms" && mine.wide == 0 && mine.opt.empty(),
              "the game gets the preset's settings; the settings read are not changed");

        // The environment's value is kept
        bof3::os::SetEnv("BOF3X_WIDE", "2");
        bof3::os::SetEnv("BOF3X_MUSIC", "pc");
        bof3::os::SetEnv("BOF3X_PSP", "none");
        const bof3x::PresetPlan env = bof3x::ConfigPresetPlan(pc, mine, Preset::kPsp, "original");
        const auto* ew = setting(env, "wide");
        const auto* em = setting(env, "music");
        const auto* ed = setting(env, "data");
        const auto* ea = setting(env, "audio");
        Check(ew && ew->state == State::kKept && !bof3x::PresetOverrides(env, "wide"), "BOF3X_WIDE in the environment: kept");
        // (DIV-0087's own music=pc stays in the plan, as under every preset: the environment's BOF3X_MUSIC wins at start)
        Check(em && em->state == State::kKept && !has(env.ini, "music", "psp"), "BOF3X_MUSIC in the environment: kept");
        Check(ed && ed->state == State::kKept && ed->why.find("BOF3X_PSP") != std::string::npos &&
                  !bof3x::PresetOverrides(env, "psp"),
              "BOF3X_PSP in the environment: the data suite (it has battle rules) is kept");
        Check(ea && ea->state == State::kSet && has(env.ini, "opt", "psp-snd"),
              "the audio suite is still set (BOF3X_OPT is not in the environment)");
        for (const char* v : {"BOF3X_WIDE", "BOF3X_MUSIC", "BOF3X_PSP"}) bof3::os::SetEnv(v, nullptr);

        // An install with no PSP source: the suites and the music are left as
        // they are, listed "not on this install"; the wide picture and the
        // entries still apply, and the Preset box greys the entry.
        const std::wstring psx_cache =
            FakeCache(L"bof3x_pr_psx_cache", {}, KindManifest("psx", "pc-zh", "pc", "pc-zh", true).c_str());
        bof3x::Config bare = cfg;
        bare.cache = bof3x::ConfigToUtf8(psx_cache);
        bare.opt = "area4-walls";
        bare.psp = "none";
        const bof3x::PresetPlan none = bof3x::ConfigPresetPlan(pc, bare, Preset::kPsp, "original");
        int not_here = 0;
        for (const auto& s : none.sets) not_here += s.state == State::kNotHere ? 1 : 0;
        Check(not_here == 4, "no PSP source: the three suites and the music not on this install", std::to_string(not_here));
        Check(has(none.ini, "wide", "1") && !bof3x::PresetOverrides(none, "opt") && !bof3x::PresetOverrides(none, "psp") &&
                  has(none.ini, "music", "pc"),
              "no PSP source: wide=1 set; opt= and psp= left as they are; DIV-0087's music=pc stays");
        const bof3x::Config left = bof3x::ConfigPresetApply(bare, none);
        Check(left.opt == "area4-walls" && left.psp == "none", "no PSP source: the game gets opt= and psp= as read");
        Check(!bof3x::ConfigPresetWhyNot(pc, bare, Preset::kPsp).empty() &&
                  bof3x::ConfigPresetWhyNot(pc, bare, Preset::kPlayStation).empty(),
              "no PSP source: the Preset box greys PSP, and only PSP");
        ClearEnv();
    }

    // The language played
    {
        bof3x::Config mine = cfg;
        mine.language = "en-US";
        Check(bof3x::ConfigLanguagePlayed(disc, mine) == "original", "a language not built here plays the original");
        WriteAll(disc + P(L"\\DAT\\en-US.AREA000.DAT"), "");
        Check(bof3x::ConfigLanguagePlayed(disc, mine) == "en-US", "a built language is played");
        bof3::os::SetEnv("BOF3X_LANG", "fr-FR");
        Check(bof3x::ConfigLanguagePlayed(disc, mine) == "fr-FR", "BOF3X_LANG wins");
        bof3::os::SetEnv("BOF3X_LANG", nullptr);
        Remove((disc + P(L"\\DAT\\en-US.AREA000.DAT")));
        Check(bof3x::PresetLanguageBit("original") == bof3x::ledger::kLangOriginal &&
                  bof3x::PresetLanguageBit("de-DE") == bof3x::ledger::kLangDeDe && bof3x::PresetLanguageBit("xx") == 0,
              "the language bits");
    }
    ClearEnv();
}

// Finding 2: a layer tree the manifest does not list (a build that stopped
// part-way) is not offered; with no manifest, the tree is its own evidence.
void TestListedLayers() {
    const std::wstring game = Temp(L"bof3x_rf_game");
    const char partial[] =  // only psp-music's rows were written
        "[build]\nbase_policy = \"psx\"\n[[source]]\nbuild = \"psp-eu\"\n[psp_layers]\nrows = [\n"
        "  [\"psp-music\", \"opt/psp-music/bgm/001.DAT\", \"psp-eu:ppms:B#1\", \"h\"],\n]\n";
    const std::wstring cache = FakeCache(L"bof3x_rf_cache_partial", {{"psp-music", L"bgm"}, {"psp-snd", L"snd"},
                                                                     {"psp-tables", L"exe"}, {"psp-art", L"dat"}},
                                         partial);
    const bof3x::CacheManifest m = bof3x::ManifestParse(partial);
    Check(m.opt_layers == std::vector<std::string>{"psp-music"}, "listing: [psp_layers] rows read");
    Check(bof3x::ManifestParse(kManifestLayers).opt_layers ==
              std::vector<std::string>{"area4-walls", "psp-names-en-150", "psp-music", "psp-snd", "psp-tables",
                                       "psp-ryu-forms"},
          "listing: [cache] opt and [psp_layers] rows, distinct, in order");
    Check(bof3x::ConfigOptInstalled(game, "psp-music", cache), "listing: a listed layer is offered");
    for (const char* l : {"psp-snd", "psp-tables", "psp-art"})
        Check(!bof3x::ConfigOptInstalled(game, l, cache), (std::string("listing: unlisted ") + l + " not offered").c_str());
    const std::string played = bof3x::ConfigOptPlayable(game, "psp-music,psp-snd,psp-tables", "", cache);
    Check(played == "psp-music", "listing: ConfigOptPlayable drops the unlisted layers", played);
    Remove((cache + P(L"\\manifest.toml")));
    Check(bof3x::ConfigOptInstalled(game, "psp-snd", cache), "no manifest: the tree is its own evidence, as before");
}

// Finding 3: BOF3X_CACHE_DATA=0, the cache for the music only. A layer's bgm
// part is still the music's; its snd part and the chord's banks are the data's.
void TestMusicOnly() {
    const std::wstring game = Temp(L"bof3x_rf_game");
    const std::wstring cache = FakeCache(L"bof3x_rf_cache_all2",
                                         {{"psp-music", L"bgm"}, {"psp-snd", L"snd"}, {"psp-chord-one-tone", L"dat"}},
                                         nullptr);
    Check(bof3x::ConfigOptInstalled(game, "psp-music", std::wstring(), cache),
          "music only: psp-music's bgm from the music's cache");
    Check(!bof3x::ConfigOptInstalled(game, "psp-snd", std::wstring(), cache) &&
              !bof3x::ConfigOptInstalled(game, "psp-chord-one-tone", std::wstring(), cache),
          "music only: psp-snd and the chord's banks are the data's, not offered");
    bof3x::Config cfg;
    cfg.cache = bof3x::ConfigToUtf8(cache);
    cfg.opt = "psp-music,psp-snd,psp-chord-one-tone";
    ClearEnv();
    bof3::os::SetEnv("BOF3X_CACHE_DATA", "0");
    Check(bof3x::ConfigCacheDataRoot(cfg).empty() && bof3x::ConfigCacheRoot(cfg) == cache,
          "music only: no data root, the cache root kept");
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_OPT") == "psp-music", "music only: BOF3X_OPT names the music layer alone", Env("BOF3X_OPT"));
    ClearEnv();
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_OPT") == "psp-music,psp-snd,psp-chord-one-tone", "the data too: all three", Env("BOF3X_OPT"));
    ClearEnv();
}

// Finding 4: one manifest reader. Good, absent and misspelled values; the
// refusal text the launcher stops on and the DLL Fatals with
// (common/cache_manifest.h ManifestRefusal, both sides).
void TestOneReader() {
    for (const char* good : {"psp", "psx"}) {
        const bof3x::CacheManifest m =
            bof3x::ManifestParse(std::string("[build]\nbase_policy = \"") + good + "\"\n");
        Check(m.error.empty() && m.base_policy == good, (std::string("base_policy \"") + good + "\" read").c_str());
    }
    Check(bof3x::ManifestPspBase(bof3x::ManifestParse("[build]\nbase_policy = \"psp\"\n")) &&
              !bof3x::ManifestPspBase(bof3x::ManifestParse("[meta]\ntarget = \"pc-zh\"\n")) &&
              !bof3x::ManifestPspBase(bof3x::CacheManifest{}),
          "absent base_policy (and no manifest) is psx");
    for (const char* bad : {"\"PSP\"", "\"ps\"", "psp", "\"psp \"", "\"\"", "[\"psp\"]", "\"psp\", \"psx\""}) {
        const bof3x::CacheManifest m = bof3x::ManifestParse(std::string("[build]\nbase_policy = ") + bad + "\n");
        const std::string r = bof3x::ManifestRefusal(m, "C:\\c\\manifest.toml");
        Check(!m.error.empty() && !bof3x::ManifestPspBase(m) &&
                  r.find(std::string("manifest.toml's [build] base_policy is ") + bad +
                         ", neither \"psp\" nor \"psx\" (C:\\c\\manifest.toml)") == 0,
              (std::string("base_policy = ") + bad + " refused, the same sentence for both").c_str(), r);
    }
    Check(bof3x::ManifestRefusal(bof3x::ManifestParse("[build]\nbase_policy = \"psp\"\n"), "x").empty(),
          "no refusal for a good manifest");
    // The bgm row's build and [snd] as the Jukebox and the page read them.
    const bof3x::CacheManifest l = bof3x::ManifestParse(kManifestLayers);
    Check(l.bgm_build == "psx-us" && l.snd_build.empty() && l.exe_tables_from == std::vector<std::string>{"pc-zh"},
          "the bgm row's build, [snd], exe_tables_from from one reader");
    // The launcher stops up front on a bad manifest: ManifestRead of the file.
    const std::wstring cache = FakeCache(L"bof3x_rf_cache_bad", {}, "[build]\nbase_policy = \"PSP\"\n");
    Check(!bof3x::ManifestRead(cache).error.empty(), "ManifestRead: the file's misspelling is the error");
}

// Finding 6: the Jukebox's chord box ticked and unticked writes opt= back byte
// for byte (LT's rule: an untouched page writes the line as read).
void TestChordRoundTrip() {
    const std::vector<std::string> walls{"area4-walls"};
    const std::vector<bof3x::SuiteState> v = bof3x::SuitesEvaluate(Inputs(kManifestAll, {}, "original", "", walls));
    using Boxes = std::vector<std::pair<std::string, bool>>;
    // what the box did before: two edits in turn, the second over the first's line
    const std::string twice = bof3x::ConfigOptEdit(bof3x::ConfigOptEdit("", walls, Boxes{{bof3x::kChordLayer, true}}),
                                                   walls, Boxes{{bof3x::kChordLayer, false}});
    Check(twice == "area4-walls", "the old way: on then off over an empty line wrote the default (the bug)", twice);
    // now a choice, made once on Play from the line as read
    for (const char* line : {"", "none", "area4-walls", "psp-art,area4-walls"}) {
        const std::string back = bof3x::SuitesOptEdit(line, walls, v, {-1, -1, -1}, Boxes{{bof3x::kChordLayer, false}});
        Check(back == line, (std::string("chord on then off: opt=") + line + " byte for byte").c_str(), back);
    }
    Check(bof3x::SuitesOptEdit("", walls, v, {-1, -1, -1}, Boxes{{bof3x::kChordLayer, true}}) ==
              "area4-walls,psp-chord-one-tone",
          "chord on over an empty line: the walls kept, the chord after them");
    Check(bof3x::SuitesOptEdit("area4-walls,psp-chord-one-tone", walls, v, {-1, -1, -1},
                               Boxes{{bof3x::kChordLayer, true}}) == "area4-walls,psp-chord-one-tone",
          "chord left on where the line had it: byte for byte");
}

// DIV-0041, the 21:9 and 16:10 pictures (docs/ultrawide-frame.md): wide= 0, 1, 2 or 3 reads,
// writes back the same, and goes out as BOF3X_WIDE (nothing for 0); a value
// the DLL would refuse is dropped to the default, as every unknown value is;
// a BOF3X_WIDE already set (the run tools' --wide) wins over the ini.
void TestWide() {
    const std::wstring a = Temp(L"bof3x_config_tests_wide.ini"), game = Temp(L"bof3x_wide_game");
    MakeDirs(game + P(L"\\DAT"));
    std::string err;
    for (int v = 0; v <= 3; ++v) {
        WriteAll(a, "[bof3x]\r\nwide=" + std::to_string(v) + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.wide == v, "wide= read", std::to_string(c.wide));
        Check(bof3x::ConfigSave(a, c), "save");
        Check(ReadAll(a).find("\r\nwide=" + std::to_string(v) + "\r\n") != std::string::npos, "the wide= line written");
        bof3::os::SetEnv("BOF3X_WIDE", nullptr);
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_WIDE") == (v == 0 ? "" : std::to_string(v)), "BOF3X_WIDE from wide=", Env("BOF3X_WIDE"));
        bof3::os::SetEnv("BOF3X_WIDE", "0");
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_WIDE") == "0", "a BOF3X_WIDE already set is kept", Env("BOF3X_WIDE"));
    }
    for (const char* bad : {"4", "-1", "21:9", "16:10", "true"}) {
        WriteAll(a, std::string("[bof3x]\r\nwide=") + bad + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && c.wide == 0, (std::string("wide=") + bad + " is the default").c_str(),
              std::to_string(c.wide));
    }
    bof3::os::SetEnv("BOF3X_WIDE", nullptr);
    ClearEnv();
    Remove(a);
}

// The graphics API (docs/sdl-gpu-s4-s5-round.md 2.1): api= reads its three
// words and writes back the same; d3d11 sends nothing, d3d12 and vulkan send
// BOF3X_RENDER_API=sdlgpu with the driver's name; a word that is not one of
// the three is the default; either variable already set (a run tool's --env)
// keeps both as they are; an API the check refuses is not sent, and the
// default API (the first of d3d11, d3d12, vulkan the check lets start) goes
// in its place.
std::vector<std::string> g_api_refused;
int g_api_asked[4] = {};   // by Api: kMetal is the fourth on a Mac (config.h)

// The API a setting with no api= line, or a word that is none of the API's,
// reads as: Direct3D 11, and on a Mac Metal, its one API (config.h Config::api).
#if defined(__APPLE__)
constexpr bof3x::Api kApiRead = bof3x::Api::kMetal;
#else
constexpr bof3x::Api kApiRead = bof3x::Api::kD3d11;
#endif
std::string ApiRefuse(bof3x::Api api) {
    ++g_api_asked[static_cast<int>(api)];
    return std::find(g_api_refused.begin(), g_api_refused.end(), bof3x::ConfigApiWord(api)) != g_api_refused.end()
               ? "This computer has no such device."
               : std::string();
}

void TestApi() {
    const std::wstring a = Temp(L"bof3x_config_tests_api.ini"), game = Temp(L"bof3x_api_game");
    MakeDirs(game + P(L"\\DAT"));
    std::string err;
    struct Row {
        const char* word;
        bof3x::Api api;
        const char* render;
        const char* driver;
    };
    const Row rows[] = {{"d3d11", bof3x::Api::kD3d11, "", ""},
                        {"d3d12", bof3x::Api::kD3d12, "sdlgpu", "direct3d12"},
                        {"vulkan", bof3x::Api::kVulkan, "sdlgpu", "vulkan"},
#if defined(__APPLE__)
                        {"metal", bof3x::Api::kMetal, "sdlgpu", "metal"},
#endif
    };
    auto clear = [] {
        bof3::os::SetEnv("BOF3X_RENDER_API", nullptr);
        bof3::os::SetEnv("BOF3X_SDLGPU_DRIVER", nullptr);
    };
    for (const Row& row : rows) {
        WriteAll(a, std::string("[bof3x]\r\napi=") + row.word + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.api == row.api, "api= read", row.word);
        Check(bof3x::ConfigSave(a, c), "save");
        Check(ReadAll(a).find(std::string("\r\napi=") + row.word + "\r\n") != std::string::npos, "the api= line written",
              row.word);
        clear();
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_RENDER_API") == row.render && Env("BOF3X_SDLGPU_DRIVER") == row.driver,
              "BOF3X_RENDER_API and BOF3X_SDLGPU_DRIVER from api=", Env("BOF3X_RENDER_API") + " " + Env("BOF3X_SDLGPU_DRIVER"));
        // the environment's own value of either keeps both
        clear();
        bof3::os::SetEnv("BOF3X_RENDER_API", "d3d11");
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_RENDER_API") == "d3d11" && Env("BOF3X_SDLGPU_DRIVER").empty(), "a BOF3X_RENDER_API already set is kept",
              Env("BOF3X_RENDER_API") + " " + Env("BOF3X_SDLGPU_DRIVER"));
        clear();
        bof3::os::SetEnv("BOF3X_SDLGPU_DRIVER", "vulkan");
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_RENDER_API").empty() && Env("BOF3X_SDLGPU_DRIVER") == "vulkan",
              "a BOF3X_SDLGPU_DRIVER already set is kept, and no API is sent", Env("BOF3X_RENDER_API"));
        // the check refuses this API: the default API goes in its place -
        // Direct3D 11 (nothing sent) for d3d12 and vulkan, Direct3D 12 for
        // d3d11; on a Mac Metal, the default whatever is refused
        clear();
        g_api_refused = {row.word};
        bof3x::ConfigSetApiCheck(ApiRefuse);
        bof3x::ConfigApplyEnvironment(game, c, false);
#if defined(__APPLE__)
        const char* const def_render = "sdlgpu";
        const char* const def_driver = "metal";
        const bof3x::Api def_api = bof3x::Api::kMetal;
#else
        const bool was_d3d11 = row.api == bof3x::Api::kD3d11;
        const char* const def_render = was_d3d11 ? "sdlgpu" : "";
        const char* const def_driver = was_d3d11 ? "direct3d12" : "";
        const bof3x::Api def_api = was_d3d11 ? bof3x::Api::kD3d12 : bof3x::Api::kD3d11;
#endif
        Check(Env("BOF3X_RENDER_API") == def_render && Env("BOF3X_SDLGPU_DRIVER") == def_driver,
              "a refused API is not sent; the default API is", row.word);
        std::string why;
        Check(bof3x::ConfigApiPlayed(c, &why) == def_api && !why.empty(),
              "a refused API plays as the default API, with the reason", why);
        // the check refuses another API: this one is sent as before
        clear();
        g_api_refused = {row.api == bof3x::Api::kVulkan ? "d3d12" : "vulkan"};
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_RENDER_API") == row.render && Env("BOF3X_SDLGPU_DRIVER") == row.driver,
              "an API the check does not refuse is sent", row.word);
        bof3x::ConfigSetApiCheck(nullptr);
    }
    WriteAll(a, "[bof3x]\r\n");
    bof3x::Config none;
    Check(bof3x::ConfigLoad(a, none, err) && none.api == kApiRead, "no api= line is the default (Direct3D 11; Metal on a Mac)");
    for (const char* bad : {"sdlgpu", "direct3d12", "D3D12", "opengl", "1", ""}) {
        WriteAll(a, std::string("[bof3x]\r\napi=") + bad + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && c.api == kApiRead, (std::string("api=") + bad + " is the default").c_str());
    }
    clear();
}

// The default API (config.h ConfigApiDefault; the Raspberry Pi 4, where DXVK
// cannot start and SDL's Vulkan driver can): Direct3D 11 where it can start,
// else the first of Direct3D 12 and Vulkan that can, else Direct3D 11 (the
// game's own message names the cause). An ini with no api= line, or api=d3d11,
// sends that default; the APIs after Direct3D 11 are asked only when it cannot
// start, so a computer where it can (every Windows one) asks nothing more.
#if defined(__APPLE__)
// A Mac (config.h ConfigApiDefault): Metal is its one API and the default,
// asked of no check. An api= of another system (an install moved here) is read
// as it is; the check refuses it (gpu_probe.cpp: no driver for it here), and
// Metal goes in its place with the reason. Metal itself is sent with no
// reason.
void TestApiDefault() {
    const std::wstring game = Temp(L"bof3x_api_default_game");
    MakeDirs(game + P(L"\\DAT"));
    auto clear = [] {
        bof3::os::SetEnv("BOF3X_RENDER_API", nullptr);
        bof3::os::SetEnv("BOF3X_SDLGPU_DRIVER", nullptr);
    };
    for (int& n : g_api_asked) n = 0;
    Check(bof3x::ConfigApiDefault() == bof3x::Api::kMetal, "no check: the default is Metal");
    Check(bof3x::Config().api == bof3x::Api::kMetal, "a new setting is Metal");
    bof3x::ConfigSetApiCheck(ApiRefuse);
    g_api_refused = {"d3d11", "d3d12", "vulkan"};   // what the Mac's gpu_probe answers
    Check(bof3x::ConfigApiDefault() == bof3x::Api::kMetal &&
              g_api_asked[0] + g_api_asked[1] + g_api_asked[2] + g_api_asked[3] == 0,
          "the default is Metal, and no API is asked for it");
    for (const bof3x::Api api : {bof3x::Api::kD3d11, bof3x::Api::kD3d12, bof3x::Api::kVulkan, bof3x::Api::kMetal}) {
        const std::string word = bof3x::ConfigApiWord(api);
        bof3x::Config c;
        c.api = api;
        clear();
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_RENDER_API") == "sdlgpu" && Env("BOF3X_SDLGPU_DRIVER") == "metal", "every api= sends Metal",
              word + ": " + Env("BOF3X_RENDER_API") + " " + Env("BOF3X_SDLGPU_DRIVER"));
        std::string why;
        Check(bof3x::ConfigApiPlayed(c, &why) == bof3x::Api::kMetal && why.empty() == (api == bof3x::Api::kMetal),
              "Metal played, with the reason when another API was asked for", word + ": " + why);
    }
    bof3x::ConfigSetApiCheck(nullptr);
    g_api_refused = {};
    clear();
}
#else
void TestApiDefault() {
    const std::wstring game = Temp(L"bof3x_api_default_game");
    MakeDirs(game + P(L"\\DAT"));
    auto clear = [] {
        bof3::os::SetEnv("BOF3X_RENDER_API", nullptr);
        bof3::os::SetEnv("BOF3X_SDLGPU_DRIVER", nullptr);
    };
    auto reset_asked = [] {
        for (int& n : g_api_asked) n = 0;
    };
    Check(bof3x::ConfigApiDefault() == bof3x::Api::kD3d11, "no check: the default is Direct3D 11");
    bof3x::ConfigSetApiCheck(ApiRefuse);
    struct Row {
        std::vector<std::string> refused;
        bof3x::Api def;
        const char* render;
        const char* driver;
        const char* what;
    };
    const Row rows[] = {
        {{}, bof3x::Api::kD3d11, "", "", "every API starts: Direct3D 11"},
        {{"d3d12", "vulkan"}, bof3x::Api::kD3d11, "", "", "Direct3D 11 alone starts: Direct3D 11"},
        {{"d3d11"}, bof3x::Api::kD3d12, "sdlgpu", "direct3d12", "Direct3D 11 cannot start: Direct3D 12"},
        {{"d3d11", "d3d12"}, bof3x::Api::kVulkan, "sdlgpu", "vulkan", "Direct3D 11 and 12 cannot start (the Pi): Vulkan"},
        {{"d3d11", "d3d12", "vulkan"}, bof3x::Api::kD3d11, "", "", "no API starts: Direct3D 11, the game's own message"},
    };
    for (const Row& row : rows) {
        g_api_refused = row.refused;
        reset_asked();
        Check(bof3x::ConfigApiDefault() == row.def, "the default API", row.what);
        // asked in order, and no further than the first that can start
        const int stop = static_cast<int>(row.def);
        const bool none = row.refused.size() == 3;
        for (int i = 0; i < 3; ++i)
            Check(g_api_asked[i] == (none || i <= stop ? 1 : 0), "each API asked once, in order, up to the default",
                  std::string(row.what) + ": " + std::to_string(i) + " asked " + std::to_string(g_api_asked[i]));
        // an ini with no api= line, and one with api=d3d11: the default goes to the game
        for (const bool named : {false, true}) {
            bof3x::Config c;
            if (named) c.api = bof3x::Api::kD3d11;
            clear();
            bof3x::ConfigApplyEnvironment(game, c, false);
            Check(Env("BOF3X_RENDER_API") == row.render && Env("BOF3X_SDLGPU_DRIVER") == row.driver,
                  "api=d3d11 or none sends the default API", std::string(row.what) + ": " + Env("BOF3X_RENDER_API") + " " +
                                                                  Env("BOF3X_SDLGPU_DRIVER"));
            std::string why;
            const bool d3d11_refused = !row.refused.empty() && row.refused[0] == "d3d11";
            Check(bof3x::ConfigApiPlayed(c, &why) == row.def && why.empty() == !d3d11_refused,
                  "Direct3D 11 played as the default, the reason when it cannot start", row.what);
        }
        // a stored Direct3D 12 that cannot start gets the same default
        bof3x::Config c12;
        c12.api = bof3x::Api::kD3d12;
        if (std::find(row.refused.begin(), row.refused.end(), "d3d12") != row.refused.end()) {
            std::string why;
            Check(bof3x::ConfigApiPlayed(c12, &why) == row.def && !why.empty(), "a refused Direct3D 12 plays as the default",
                  row.what);
        }
    }
    // Direct3D 11 can start: api=d3d11 asks nothing after it (Windows' cost is unchanged)
    g_api_refused = {};
    reset_asked();
    bof3x::Config c;
    clear();
    bof3x::ConfigApplyEnvironment(game, c, false);
    Check(g_api_asked[0] == 1 && g_api_asked[1] == 0 && g_api_asked[2] == 0, "api=d3d11 that can start asks nothing more");
    // either variable already set: nothing is asked and nothing sent
    reset_asked();
    clear();
    bof3::os::SetEnv("BOF3X_RENDER_API", "d3d11");
    bof3x::ConfigApplyEnvironment(game, c, false);
    Check(g_api_asked[0] == 0 && g_api_asked[1] == 0 && g_api_asked[2] == 0 && Env("BOF3X_SDLGPU_DRIVER").empty(),
          "a BOF3X_RENDER_API already set: no API asked");
    bof3x::ConfigSetApiCheck(nullptr);
    g_api_refused = {};
    clear();
}
#endif

// DIV-0230, the in-between frame (docs/frame-interpolation.md): interp= 0 or 1
// reads, writes back the same, and goes out as BOF3X_INTERP=1 (nothing for
// 0); an ini without the line is off; another value is dropped to the
// default; a BOF3X_INTERP already set (a run tool's --env) wins over the ini.
void TestInterp() {
    const std::wstring a = Temp(L"bof3x_config_tests_interp.ini"), game = Temp(L"bof3x_interp_game");
    MakeDirs(game + P(L"\\DAT"));
    std::string err;
    for (int v = 0; v <= 1; ++v) {
        WriteAll(a, "[bof3x]\r\ninterp=" + std::to_string(v) + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.interp == (v == 1), "interp= read",
              std::to_string(c.interp));
        Check(bof3x::ConfigSave(a, c), "save");
        Check(ReadAll(a).find("\r\ninterp=" + std::to_string(v) + "\r\n") != std::string::npos,
              "the interp= line written");
        bof3::os::SetEnv("BOF3X_INTERP", nullptr);
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_INTERP") == (v == 0 ? "" : "1"), "BOF3X_INTERP from interp=", Env("BOF3X_INTERP"));
        bof3::os::SetEnv("BOF3X_INTERP", "0");
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_INTERP") == "0", "a BOF3X_INTERP already set is kept", Env("BOF3X_INTERP"));
    }
    WriteAll(a, "[bof3x]\r\n");
    bof3x::Config none;
    Check(bof3x::ConfigLoad(a, none, err) && !none.interp, "no interp= line is off");
    for (const char* bad : {"2", "-1", "on", "true"}) {
        WriteAll(a, std::string("[bof3x]\r\ninterp=") + bad + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && !c.interp, (std::string("interp=") + bad + " is the default").c_str(),
              std::to_string(c.interp));
    }
    bof3::os::SetEnv("BOF3X_INTERP", nullptr);
    ClearEnv();
    Remove(a);
}

// DIV-0279: fast_transparency= 0 or 1 reads, writes back the same, and goes
// out as BOF3X_SDLGPU_TEXEL=single (nothing for 0); an ini without the line,
// or with another value, is the platform's default (off but on Android); a
// variable already set wins over the ini.
void TestFastTransparency() {
    const std::wstring a = Temp(L"bof3x_config_tests_fast.ini"), game = Temp(L"bof3x_fast_game");
    MakeDirs(game + P(L"\\DAT"));
    std::string err;
    const bool def = bof3x::Config{}.fast_transparency;
#if !defined(__ANDROID__)
    Check(!def, "fast_transparency is off by default off Android");
#endif
    for (int v = 0; v <= 1; ++v) {
        WriteAll(a, "[bof3x]\r\nfast_transparency=" + std::to_string(v) + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.fast_transparency == (v == 1), "fast_transparency= read",
              std::to_string(c.fast_transparency));
        Check(bof3x::ConfigSave(a, c), "save");
        Check(ReadAll(a).find("\r\nfast_transparency=" + std::to_string(v) + "\r\n") != std::string::npos,
              "the fast_transparency= line written");
        bof3::os::SetEnv("BOF3X_SDLGPU_TEXEL", nullptr);
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_SDLGPU_TEXEL") == (v == 0 ? "" : "single"), "BOF3X_SDLGPU_TEXEL from fast_transparency=",
              Env("BOF3X_SDLGPU_TEXEL"));
        bof3::os::SetEnv("BOF3X_SDLGPU_TEXEL", "exact");
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_SDLGPU_TEXEL") == "exact", "a BOF3X_SDLGPU_TEXEL already set is kept", Env("BOF3X_SDLGPU_TEXEL"));
    }
    for (const char* line : {"", "fast_transparency=2\r\n", "fast_transparency=on\r\n"}) {
        WriteAll(a, std::string("[bof3x]\r\n") + line);
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && c.fast_transparency == def, "no usable fast_transparency= is the default", line);
    }
    bof3::os::SetEnv("BOF3X_SDLGPU_TEXEL", nullptr);
    ClearEnv();
    Remove(a);
}

// Finding 7: psp= checked up front by the DLL's rule, as opt= is.
void TestPspValid() {
    std::string why;
    for (const char* good : {"", "none", "duel-loss", "myria-item", "myria-item,duel-loss"})
        Check(bof3x::ConfigPspValid(good, why), (std::string("psp=") + good + " valid").c_str(), why);
    for (const char* bad : {"duel-los", "Duel-loss", "duel-loss,", ",duel-loss", "duel-loss,,myria-item",
                            "duel-loss,duel-loss", "none,duel-loss", "duel-loss myria-item", "original", " "}) {
        why.clear();
        Check(!bof3x::ConfigPspValid(bad, why) && !why.empty(), (std::string("psp=") + bad + " refused").c_str());
    }
    why.clear();
    bof3x::ConfigPspValid("duel-los", why);
    Check(why == "\"duel-los\" is not one of the PSP's changes (duel-loss, myria-item)", "the reason names the items", why);
}

// docs/install-sources.md: the home's own game\ and cache\ are defaults only -
// BOF3X_CACHE and the ini's cache= still win, an empty home offers neither, and
// the default is never written to the ini. ffmpeg= round-trips.
void TestHomeDefaults() {
    const std::wstring home = Temp(L"bof3x_home_test");
    bof3::os::SetEnvW(L"BOF3X_HOME", home.c_str());
    // a previous run's folders, removed so the home starts empty
    Remove((home + P(L"\\cache\\manifest.toml")));
    Remove((home + P(L"\\bof3x.ini")));
    for (const wchar_t* dir : {L"\\cache", L"\\game\\DAT", L"\\game"}) Remove(home + P(dir));   // an empty folder
    MakeDir(home);
    ClearEnv();
    bof3x::Config cfg;
    Check(bof3x::HomeDir() == home, "BOF3X_HOME names the home", bof3x::ConfigToUtf8(bof3x::HomeDir()));
    Check(bof3x::HomeCacheDefault().empty() && bof3x::HomeGameDefault().empty(), "an empty home: no default");
    Check(bof3x::ConfigCacheRoot(cfg).empty(), "an empty home: no cache");
    MakeDir((home + P(L"\\cache")));
    Check(bof3x::HomeCacheDefault().empty(), "cache\\ without manifest.toml: no default");
    WriteAll(home + P(L"\\cache\\manifest.toml"), "[meta]\n");
    MakeDir((home + P(L"\\game")));
    MakeDir((home + P(L"\\game\\DAT")));
    Check(bof3x::HomeGameDefault() == home + P(L"\\game"), "game\\DAT: the home's game folder");
    Check(bof3x::ConfigCacheRoot(cfg) == home + P(L"\\cache"), "no env, no ini: the home's cache");
    const std::wstring game = Temp(L"bof3x_home_game");
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_CACHE") == bof3x::ConfigToUtf8(home + P(L"\\cache")), "the game is given the home's cache",
          Env("BOF3X_CACHE"));
    ClearEnv();
    cfg.cache = "C:\\elsewhere";
    Check(bof3x::ConfigCacheRoot(cfg) == L"C:\\elsewhere", "the ini's cache= wins");
    bof3::os::SetEnvW(L"BOF3X_CACHE", L"D:\\env");
    Check(bof3x::ConfigCacheRoot(cfg) == L"D:\\env", "BOF3X_CACHE wins");
    ClearEnv();
    cfg.cache.clear();
    cfg.ffmpeg = "C:\\tools\\ffmpeg.exe";
    const std::wstring ini = home + P(L"\\bof3x.ini");
    Check(bof3x::ConfigSave(ini, cfg), "save");
    const std::string text = ReadAll(ini);
    Check(text.find("\r\ncache=\r\n") != std::string::npos, "the home's cache is not written to the ini");
    bof3x::Config back;
    std::string why;
    bof3x::ConfigLoad(ini, back, why);
    Check(back.ffmpeg == cfg.ffmpeg, "ffmpeg= round-trips", back.ffmpeg);
    // The first run's save (the Sources page, before any language is chosen)
    // must not name "original": the disc-only install it builds would refuse it.
    Check(text.find("\r\nlanguage=") == std::string::npos && !back.language_named,
          "an unchosen language is not written");
    UseSuiteHome();
}

// docs/exe-retire-round.md X6 (X3's limit 4): after a set-up in place the home
// holds a cache and no game\, and sources.toml's PC row says play_in_place =
// true. HomeInPlaceFolder reads that row; StartFindGame takes the folder after
// the working folder and the home's game\, when InstallGameFolder says it is a
// game folder. Rows as player_sources.py save_sources writes them; no game data.
void TestHomeInPlace() {
    ClearEnv();
    const std::wstring home = Temp(L"bof3x_x6_home"), pc = Temp(L"bof3x_x6_pc");
    std::error_code ec;
    std::filesystem::remove_all(bof3::os::PathW(home), ec);
    std::filesystem::remove_all(bof3::os::PathW(pc), ec);
    MakeDirs(home + P(L"\\cache"));
    WriteAll(home + P(L"\\cache\\manifest.toml"), "[meta]\n");
    MakeDirs(pc + P(L"\\DAT"));
    bof3::os::SetEnvW(L"BOF3X_HOME", home.c_str());
    // The folder as a TOML basic string, json.dumps's escapes: \ and " doubled.
    std::string quoted = "\"";
    for (const char c : bof3x::ConfigToUtf8(pc)) quoted += (c == '\\' || c == '"') ? std::string("\\") + c : std::string(1, c);
    quoted += "\"";
    const std::string head = "# The player's sources\n\n";
    const std::string row = "[[source]]\npath = " + quoted +
                            "\nbuild = \"pc-zh\"\nkind = \"pc-folder\"\nlabel = \"PC\"\nadded = \"2026-11-19T00:00:00\"\n";
    const std::string disc = "[[source]]\npath = \"us.cue\"\nbuild = \"psx-us\"\nkind = \"psx-cue\"\nlabel = \"US\"\n"
                             "added = \"2026-11-19T00:00:01\"\n";

    Check(bof3x::HomeInPlaceFolder().empty(), "no sources.toml: no folder played in place");
    WriteAll(home + P(L"\\sources.toml"), head + row + "\n" + disc);
    Check(bof3x::HomeInPlaceFolder().empty(), "a PC row without play_in_place: none (a home with its own game\\)");
    WriteAll(home + P(L"\\sources.toml"), head + row + "play_in_place = true\n\n" + disc);
    Check(bof3x::HomeInPlaceFolder() == pc, "the PC row with play_in_place = true: its folder",
          bof3x::ConfigToUtf8(bof3x::HomeInPlaceFolder()));
    Check(bof3x::HomeGameDefault().empty(), "  and the home has no game\\ (HomeGameDefault empty)");
    Check(!bof3x::InstallGameFolder(bof3x::HomeInPlaceFolder()),
          "  a folder with no DAT\\FIRST.DAT: not a game folder, so StartFindGame does not take it");
    WriteAll(pc + P(L"\\DAT\\FIRST.DAT"), "");
    Check(bof3x::InstallGameFolder(bof3x::HomeInPlaceFolder()), "  with DAT\\FIRST.DAT: a game folder, taken");
    WriteAll(home + P(L"\\sources.toml"), head + disc + "\n" + row + "play_in_place = true\n");
    Check(bof3x::HomeInPlaceFolder() == pc, "the row after a disc's: found", bof3x::ConfigToUtf8(bof3x::HomeInPlaceFolder()));
    WriteAll(home + P(L"\\sources.toml"), head + row + "play_in_place = false\n");
    Check(bof3x::HomeInPlaceFolder().empty(), "play_in_place = false: none");
    WriteAll(home + P(L"\\sources.toml"),
             head + "[[source]]\npath = \"C:\\\\pc\\u0001\"\nkind = \"pc-folder\"\nplay_in_place = true\n");
    Check(bof3x::HomeInPlaceFolder().empty(), "a path with an escape other than \\\\ and \\\": not taken");
    WriteAll(home + P(L"\\sources.toml"), head + "[[source]]\npath = \"a\\\\b \\\"c\\\"\"\nplay_in_place = true\n");
    Check(bof3x::HomeInPlaceFolder() == home + P(L"\\") + L"a\\b \"c\"",
          "\\\\ and \\\" read; a relative path is the home's", bof3x::ConfigToUtf8(bof3x::HomeInPlaceFolder()));
    WriteAll(home + P(L"\\sources.toml"), head + "[other]\npath = " + quoted + "\nplay_in_place = true\n");
    Check(bof3x::HomeInPlaceFolder().empty(), "a row of another table: not a source");
    // The home's own game\ is taken first (StartFindGame asks HomeGameDefault
    // before this): it is the install the stale check may rebuild.
    MakeDirs(home + P(L"\\game\\DAT"));
    Check(!bof3x::HomeGameDefault().empty(), "a home with game\\DAT: HomeGameDefault answers, before the folder in place");
    UseSuiteHome();
    std::filesystem::remove_all(bof3::os::PathW(home), ec);
    std::filesystem::remove_all(bof3::os::PathW(pc), ec);
}

// The row above the text (docs/mods.md 5): ruby= read, saved, and composed into
// BOF3X_OPT after the ini's layers - for each choice the Settings box offers, and
// each refusal (said on stderr, no row). The mods.toml reader the box rests on.
// The function keys (input/function_keys.h; docs/controls.md 7): fkey. and
// fpad. lines read over the defaults and written only once named; BOF3X_FKEYS
// only when the table differs from what the game builds without it (the
// defaults and ruby_key='s key); ruby_key= kept in step by the page.
void TestFnKeys() {
    namespace in = bof3x::input;
    const std::wstring a = Temp(L"bof3x_config_tests_fkeys.ini"), game = Temp(L"bof3x_fkeys_game");
    MakeDirs(game + P(L"\\DAT"));
    std::string err;
    const auto Sent = [&](const bof3x::Config& c) {
        ClearEnv();
        bof3::os::SetEnv("BOF3X_FKEYS", nullptr);
        bof3x::ConfigApplyEnvironment(game, c, false);
        return Env("BOF3X_FKEYS");
    };
    // An old ini: no fkey lines. Nothing named, nothing written, nothing sent.
    WriteAll(a, "[bof3x]\r\nruby_key=f4\r\nkey.Z=triangle\r\n");
    bof3x::Config old;
    Check(bof3x::ConfigLoad(a, old, err) && err.empty() && !old.fkeys_named && old.fkeys == in::FnBindings::Defaults(),
          "an old ini: the defaults, not named");
    Check(Sent(old).empty(), "an old ini: no BOF3X_FKEYS", Env("BOF3X_FKEYS"));
    Check(bof3x::ConfigSave(a, old) && ReadAll(a).find("\r\nfkey.") == std::string::npos &&
              ReadAll(a).find("\r\nfpad.") == std::string::npos,
          "an old ini: no fkey or fpad line written");
    // ruby_key= alone moves the row above the text, as before: still no BOF3X_FKEYS.
    old.ruby_key = "f6";
    Check(bof3x::ConfigFnKeys(old).key[static_cast<int>(in::FnAction::kRows)] == in::FnKeyOfF(6) && Sent(old).empty() &&
              Env("BOF3X_RUBY_KEY") == "f6",
          "ruby_key=f6 alone: the page shows F6, BOF3X_RUBY_KEY carries it");
    // Named lines: read over the defaults, in order, bad ones left out.
    WriteAll(a, "[bof3x]\r\nfkey.quicksave=Z\r\nfpad.pause=rpaddle1\r\nfkey.speed=none\r\nfkey.nope=F2\r\n"
                "fpad.window=nothing\r\n");
    bof3x::Config c;
    Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.fkeys_named, "fkey lines read, named");
    Check(c.fkeys.key[static_cast<int>(in::FnAction::kQuicksave)] == in::KeyFromName("Z") &&
              c.fkeys.pad[static_cast<int>(in::FnAction::kPause)] == static_cast<int>(in::PadInput::kRightPaddle1) &&
              c.fkeys.key[static_cast<int>(in::FnAction::kSpeed)] == -1 &&
              c.fkeys.key[static_cast<int>(in::FnAction::kQuickload)] == in::FnKeyOfF(7) &&
              c.fkeys.pad[static_cast<int>(in::FnAction::kWindow)] == -1,
          "the good lines over the defaults; the bad ones change nothing");
    const std::string sent = Sent(c);
    Check(sent == in::FnFormat(c.fkeys, ",").substr(0, in::FnFormat(c.fkeys, ",").size() - 1),
          "BOF3X_FKEYS: the whole table, comma-separated", sent);
    Check(sent.find("fkey.quicksave=Z,") != std::string::npos && sent.find("fpad.pause=rpaddle1,") != std::string::npos,
          "  naming Z and rpaddle1");
    // Written back whole, and read back the same.
    Check(bof3x::ConfigSave(a, c) && ReadAll(a).find("\r\nfkey.quicksave=Z\r\nfpad.quicksave=none\r\n") != std::string::npos,
          "the fkey lines written");
    bof3x::Config back;
    Check(bof3x::ConfigLoad(a, back, err) && back.fkeys_named && back.fkeys == c.fkeys, "and read back the same");
    // A triggered cheat's key (DIV-0275): none unless named, then written and sent as the others.
    WriteAll(a, "[bof3x]\r\nfkey.cheat_refill=H\r\nfpad.cheat_fish=rpaddle2\r\n");
    bof3x::Config trig;
    Check(bof3x::ConfigLoad(a, trig, err) && trig.fkeys.key[static_cast<int>(in::FnAction::kCheatRefill)] == in::KeyFromName("H") &&
              trig.fkeys.key[static_cast<int>(in::FnAction::kCheatFish)] == -1 &&
              trig.fkeys.pad[static_cast<int>(in::FnAction::kCheatFish)] == static_cast<int>(in::PadInput::kRightPaddle2),
          "the triggered cheats' lines read");
    Check(Sent(trig).find("fkey.cheat_refill=H,") != std::string::npos, "and sent", Sent(trig));
    // Named but equal to the defaults: written, not sent.
    bof3x::Config same;
    bof3x::ConfigFnKeysSet(same, in::FnBindings::Defaults());
    Check(same.fkeys_named && same.ruby_key == "f4" && Sent(same).empty(), "the page's defaults: nothing sent");
    // The page and ruby_key=: an F key or none goes into ruby_key=; another key leaves it.
    in::FnBindings t = in::FnBindings::Defaults();
    t.key[static_cast<int>(in::FnAction::kRows)] = in::FnKeyOfF(2);
    bof3x::Config p;
    bof3x::ConfigFnKeysSet(p, t);
    Check(p.ruby_key == "f2" && Sent(p).empty() && Env("BOF3X_RUBY_KEY") == "f2",
          "the row above the text on F2: ruby_key=f2, BOF3X_RUBY_KEY says it, no BOF3X_FKEYS", Env("BOF3X_FKEYS"));
    t.key[static_cast<int>(in::FnAction::kRows)] = -1;
    bof3x::ConfigFnKeysSet(p, t);
    Check(p.ruby_key == "none" && Sent(p).empty(), "on none: ruby_key=none");
    t.key[static_cast<int>(in::FnAction::kRows)] = in::KeyFromName("R");
    bof3x::ConfigFnKeysSet(p, t);
    Check(p.ruby_key == "none" && Sent(p).find("fkey.reading_rows=R,") != std::string::npos,
          "on R: ruby_key= kept, BOF3X_FKEYS carries R", Env("BOF3X_FKEYS"));
    // An environment's BOF3X_FKEYS wins, as for the others.
    ClearEnv();
    bof3::os::SetEnv("BOF3X_FKEYS", "fkey.speed=F2");
    bof3x::ConfigApplyEnvironment(game, c, false);
    Check(Env("BOF3X_FKEYS") == "fkey.speed=F2", "an environment's BOF3X_FKEYS wins");
    bof3::os::SetEnv("BOF3X_FKEYS", nullptr);
    ClearEnv();
}

void TestRuby() {
    const std::wstring game = Temp(L"bof3x_ruby_game");
    MakeDirs(game + P(L"\\DAT"));
    const std::string manifest =
        std::string("[meta]\ntarget = \"pc-zh\"\n\n[cache]\nassets = [\n  [\"A.DAT\", 0, \"base\", \"pc-zh:chunk\", \"h\"],\n]\n") +
        "opt = [\n  [\"AREA004.DAT\", \"opt/area4-walls\", 0, \"psx-us:copy\", \"h\"],\n"
        "  [\"AREA014.DAT\", \"opt/ruby-furigana-ja-JP\", 0, \"mod:furigana@0.1.0:ja-JP\", \"h\"],\n"
        "  [\"AREA014.DAT\", \"opt/ruby-en-US-ja-JP\", 0, \"second:en-US:ja-JP\", \"h\"],\n]\n";
    const std::wstring cache = FakeCache(L"bof3x_ruby_cache",
                                         {{"area4-walls", L"dat"}, {"ruby-furigana-ja-JP", L"dat"},
                                          {"ruby-en-US-ja-JP", L"dat"}, {"ruby-de-DE-ja-JP", L"dat"}},
                                         manifest.c_str());
    for (const wchar_t* tag : {L"ja-JP", L"en-US", L"de-DE"}) {
        MakeDirs(cache + P(L"\\loc\\") + tag + P(L"\\dat"));
        WriteAll(cache + P(L"\\loc\\") + tag + P(L"\\dat\\AREA000.DAT"), "");
    }
    const std::wstring home = Temp(L"bof3x_ruby_home");
    MakeDirs(home);
    WriteAll(home + P(L"\\mods.toml"),
             "# test\n\n[[mod]]\nid = \"furigana\"\nname = \"Japanese (Furigana)\"\nversion = \"0.1.0\"\n"
             "kind = \"reading-row\"\nrequires = [\"ja-JP\"]\nbase = \"ja-JP\"\nreadings = \"readings.toml\"\n\n"
             "[[mod]]\nid = \"pinyin\"\nname = \"Caf\\u00e9 \\\"test\\\"\"\nversion = \"2.0\"\nkind = \"reading-row\"\n"
             "requires = [\"ja-JP\", \"fr-FR\"]\nbase = \"ja-JP\"\n");
    const std::vector<bof3x::ModInfo> mods = bof3x::ConfigModsInstalled(home);
    Check(mods.size() == 2 && mods[0].id == "furigana" && mods[0].required == std::vector<std::string>{"ja-JP"} &&
              mods[0].base == "ja-JP" && mods[1].name == "Caf\xc3\xa9 \"test\"" && mods[1].required.size() == 2,
          "mods.toml: two mods, their requires, a \\u escape and a quote", mods.empty() ? "" : mods[1].name);
    Check(bof3x::ConfigModsInstalled(Temp(L"bof3x_ruby_nohome")).empty(), "mods.toml: none without the file");

    // the box under ja-JP: None, the mod (built), the second mod (needs fr-FR), English (built), German
    // (its tree is there but the manifest does not list it: not built)
    const std::vector<bof3x::RubyChoice> c = bof3x::ConfigRubyChoices(game, "ja-JP", cache, cache, home);
    std::string ids;
    for (const auto& x : c) ids += x.id + (x.why.empty() ? "+" : "-") + ",";
    Check(ids == "+,furigana+,pinyin-,en-US+,de-DE-,", "choices under ja-JP: none, the mod, a mod lacking fr-FR, "
          "English built, German unlisted", ids);
    const std::vector<bof3x::RubyChoice> o = bof3x::ConfigRubyChoices(game, "", cache, cache, home);
    bool all_greyed = o.size() == 6;
    for (size_t i = 1; i < o.size(); ++i) all_greyed = all_greyed && !o[i].why.empty();
    Check(all_greyed, "choices under the Chinese text: every entry but None greyed");

    struct Case {
        const char* language;
        const char* opt;
        const char* ruby;
        const char* want;
        const char* what;
    } cases[] = {
        {"ja-JP", "", "", "area4-walls", "ruby= empty: the ini's layers alone"},
        {"ja-JP", "", "furigana", "area4-walls,ruby-furigana-ja-JP", "ruby=furigana under ja-JP: after the default layers"},
        {"ja-JP", "none", "furigana", "ruby-furigana-ja-JP", "opt=none, ruby=furigana: the row alone"},
        {"ja-JP", "", "en-US", "area4-walls,ruby-en-US-ja-JP", "ruby=en-US under ja-JP: the second language's layer"},
        {"ja-JP", "area4-walls,ruby-furigana-ja-JP", "furigana", "area4-walls,ruby-furigana-ja-JP",
         "opt= naming the layer already: once"},
        {"ja-JP", "", "de-DE", "area4-walls", "ruby=de-DE, not listed in the manifest: no row"},
        {"en-US", "", "furigana", "area4-walls", "ruby=furigana under en-US: no ruby-furigana-en-US, no row"},
        {"original", "", "furigana", "area4-walls", "ruby=furigana under the Chinese text: no row"},
        {"ja-JP", "", "../x", "area4-walls", "ruby= not a name: no row"},
    };
    bof3x::Config cfg;
    cfg.cache = bof3x::ConfigToUtf8(cache);
    for (const Case& k : cases) {
        cfg.language = k.language;
        cfg.opt = k.opt;
        cfg.ruby = k.ruby;
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, cfg, false);
        Check(Env("BOF3X_OPT") == k.want, k.what, Env("BOF3X_OPT"));
    }
    ClearEnv();
    bof3::os::SetEnv("BOF3X_OPT", "psp-art");
    cfg.language = "ja-JP";
    cfg.ruby = "furigana";
    bof3x::ConfigApplyEnvironment(game, cfg, false);
    Check(Env("BOF3X_OPT") == "psp-art", "a BOF3X_OPT in the environment wins: ruby= not added");
    ClearEnv();

    // the ini: ruby= written after language=, read back as written
    const std::wstring a = Temp(L"bof3x_ruby.ini");
    bof3x::Config w;
    w.ruby = "en-US";
    Check(bof3x::ConfigSave(a, w), "save ruby=");
    bof3x::Config r;
    std::string err;
    Check(bof3x::ConfigLoad(a, r, err) && r.ruby == "en-US", "ruby= read back", r.ruby);
    Check(ReadAll(a).find("\r\nruby=en-US\r\n") != std::string::npos, "the ruby= line written");
    bof3x::Config d;
    Check(bof3x::ConfigSave(a, d) && ReadAll(a).find("\r\nruby=\r\n") != std::string::npos, "ruby= empty by default");

    // Auto Text (DIV-0265): auto_text= as the DLL reads BOF3X_AUTO_TEXT; off
    // by default and then not sent; any other value is the default; the
    // environment's own wins.
    for (const auto& [line, want] : {std::pair<const char*, const char*>{"auto_text=slow", "slow"}, {"auto_text=medium", "medium"},
                                     {"auto_text=fast", "fast"}, {"auto_text=off", "off"}, {"auto_text=1", "off"}, {"", "off"}}) {
        WriteAll(a, std::string("[bof3x]\r\n") + line + "\r\n");
        bof3x::Config ac;
        Check(bof3x::ConfigLoad(a, ac, err) && err.empty() && bof3x::ConfigSave(a, ac) &&
                  ReadAll(a).find(std::string("\r\nauto_text=") + want + "\r\n") != std::string::npos,
              "auto_text read and written", line);
        ClearEnv();
        bof3::os::SetEnv("BOF3X_AUTO_TEXT", nullptr);
        bof3x::ConfigApplyEnvironment(game, ac, false);
        Check(Env("BOF3X_AUTO_TEXT") == (std::string(want) == "off" ? "" : want), "  and handed to the game", Env("BOF3X_AUTO_TEXT"));
        if (std::string(want) == "fast") {
            bof3::os::SetEnv("BOF3X_AUTO_TEXT", "slow");
            bof3x::ConfigApplyEnvironment(game, ac, false);
            Check(Env("BOF3X_AUTO_TEXT") == "slow", "a BOF3X_AUTO_TEXT in the environment wins");
        }
    }
    bof3::os::SetEnv("BOF3X_AUTO_TEXT", nullptr);
    // auto_text_speed=: kept while it is off and sent for the key; a speed in
    // auto_text= is the one in use, whichever line is first; medium, the
    // default, is not sent.
    struct AutoCase { const char* lines; const char* on; const char* speed; };
    for (const AutoCase& c : {AutoCase{"auto_text=off\r\nauto_text_speed=fast", "off", "fast"}, {"auto_text_speed=slow", "off", "slow"},
                              {"auto_text=fast", "fast", "fast"}, {"auto_text=fast\r\nauto_text_speed=slow", "fast", "fast"},
                              {"auto_text_speed=slow\r\nauto_text=fast", "fast", "fast"}, {"auto_text_speed=off", "off", "medium"},
                              {"auto_text=off", "off", "medium"}}) {
        WriteAll(a, std::string("[bof3x]\r\n") + c.lines + "\r\n");
        bof3x::Config ac;
        Check(bof3x::ConfigLoad(a, ac, err) && err.empty() && bof3x::ConfigSave(a, ac) &&
                  ReadAll(a).find(std::string("\r\nauto_text=") + c.on + "\r\n") != std::string::npos &&
                  ReadAll(a).find(std::string("\r\nauto_text_speed=") + c.speed + "\r\n") != std::string::npos,
              "auto_text_speed read and written", c.lines);
        ClearEnv();
        bof3::os::SetEnv("BOF3X_AUTO_TEXT", nullptr);
        bof3::os::SetEnv("BOF3X_AUTO_TEXT_SPEED", nullptr);
        bof3x::ConfigApplyEnvironment(game, ac, false);
        Check(Env("BOF3X_AUTO_TEXT_SPEED") == (std::string(c.speed) == "medium" ? "" : c.speed), "  and handed to the game",
              Env("BOF3X_AUTO_TEXT_SPEED"));
    }
    bof3::os::SetEnv("BOF3X_AUTO_TEXT", nullptr);
    bof3::os::SetEnv("BOF3X_AUTO_TEXT_SPEED", nullptr);
    // The study key (DIV-0155, docs/reading-row.md 3.5): ruby_key= as the DLL
    // reads BOF3X_RUBY_KEY - f1..f12 or none, any case in; f4 by default, and
    // a value the DLL would refuse dropped to it.
    Check(d.ruby_key == "f4" && ReadAll(a).find("\r\nruby_key=f4\r\n") != std::string::npos,
          "ruby_key=f4 by default, written");
    Check(bof3x::ConfigRubyKey("F12") == "f12" && bof3x::ConfigRubyKey("none") == "none" &&
              bof3x::ConfigRubyKey("NONE") == "none" && bof3x::ConfigRubyKey("f1") == "f1",
          "ruby_key: f1..f12 and none, any case");
    Check(bof3x::ConfigRubyKey("f0").empty() && bof3x::ConfigRubyKey("f13").empty() &&
              bof3x::ConfigRubyKey("f01").empty() && bof3x::ConfigRubyKey("f4 ").empty() &&
              bof3x::ConfigRubyKey("").empty() && bof3x::ConfigRubyKey("escape").empty(),
          "ruby_key: f0, f13, f01, a trailing space, empty and another key's name are not values");
    struct KeyCase {
        const char* line;
        const char* want;
    } keys[] = {{"ruby_key=F7", "f7"}, {"ruby_key=none", "none"}, {"ruby_key=f13", "f4"}, {"ruby_key=", "f4"}};
    for (const KeyCase& k : keys) {
        WriteAll(a, std::string("[bof3x]\r\n") + k.line + "\r\n");
        bof3x::Config kc;
        Check(bof3x::ConfigLoad(a, kc, err) && err.empty() && kc.ruby_key == k.want, k.line, kc.ruby_key);
        Check(bof3x::ConfigSave(a, kc) &&
                  ReadAll(a).find(std::string("\r\nruby_key=") + k.want + "\r\n") != std::string::npos,
              "  written back as read");
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, kc, false);
        Check(Env("BOF3X_RUBY_KEY") == k.want, "  handed to the game as BOF3X_RUBY_KEY", Env("BOF3X_RUBY_KEY"));
    }
    ClearEnv();
    bof3::os::SetEnv("BOF3X_RUBY_KEY", "f2");
    bof3x::Config ke;
    ke.ruby_key = "none";
    bof3x::ConfigApplyEnvironment(game, ke, false);
    Check(Env("BOF3X_RUBY_KEY") == "f2", "a BOF3X_RUBY_KEY in the environment wins over ruby_key=");
    ClearEnv();

    // The Row above the text toggle (Mods, Extras; the owner's call, 2026-10-22):
    // ruby_ui=0|1, off by default, written always; any other value dropped to the
    // default as snap= is. An ini without the line comes up on when a reading-row
    // mod is installed (ConfigRubyUiDefault); a named value is left alone.
    bof3x::Config u0;
    Check(!u0.ruby_ui && bof3x::ConfigSave(a, u0) && ReadAll(a).find("\r\nruby_ui=0\r\n") != std::string::npos,
          "ruby_ui=0 by default, written");
    struct UiCase {
        const char* line;
        bool want, named;
    } uis[] = {{"ruby_ui=1", true, true}, {"ruby_ui=0", false, true}, {"ruby_ui=2", false, false},
               {"ruby_ui=yes", false, false}, {"ruby_ui=", false, false}, {"# no line", false, false}};
    for (const UiCase& k : uis) {
        WriteAll(a, std::string("[bof3x]\r\nruby=furigana\r\n") + k.line + "\r\n");
        bof3x::Config uc;
        Check(bof3x::ConfigLoad(a, uc, err) && err.empty() && uc.ruby_ui == k.want && uc.ruby_ui_named == k.named,
              k.line, uc.ruby_ui ? "1" : "0");
        Check(bof3x::ConfigSave(a, uc) &&
                  ReadAll(a).find(std::string("\r\nruby_ui=") + (k.want ? "1" : "0") + "\r\n") != std::string::npos &&
                  ReadAll(a).find("\r\nruby=furigana\r\n") != std::string::npos,
              "  written back as read, ruby= with it");
        // the start's rule: with the furigana mod installed, only an unnamed value turns on
        bof3x::Config ud = uc;
        bof3x::ConfigRubyUiDefault(ud, home);
        Check(ud.ruby_ui == (k.named ? k.want : true), "  a reading-row mod installed: on unless named");
        bof3x::Config un = uc;
        bof3x::ConfigRubyUiDefault(un, Temp(L"bof3x_ruby_nohome"));
        Check(un.ruby_ui == k.want, "  no mod installed: as read");
    }
    const std::wstring other = Temp(L"bof3x_ruby_home_other");
    MakeDirs(other);
    WriteAll(other + P(L"\\mods.toml"), "[[mod]]\nid = \"x\"\nname = \"X\"\nversion = \"1\"\nkind = \"art\"\n");
    bof3x::Config uo;
    bof3x::ConfigRubyUiDefault(uo, other);
    Check(bof3x::ConfigModsInstalled(other).size() == 1 && !uo.ruby_ui, "a mod of another kind installed: the toggle stays off");
    // Display only: hidden (ruby_ui=0), ruby= is given to the game as when shown.
    for (bool ui : {false, true}) {
        bof3x::Config hc;
        hc.cache = bof3x::ConfigToUtf8(cache);
        hc.language = "ja-JP";
        hc.ruby = "furigana";
        hc.ruby_ui = ui;
        ClearEnv();
        bof3x::ConfigApplyEnvironment(game, hc, false);
        Check(Env("BOF3X_OPT") == "area4-walls,ruby-furigana-ja-JP",
              ui ? "ruby_ui=1: ruby=furigana played" : "ruby_ui=0 (the box hidden): ruby=furigana played all the same",
              Env("BOF3X_OPT"));
    }
    ClearEnv();
    Remove(a);
}

// The second-language rows' build box (DIV-0156 as amended 2026-12-14; the
// Sources page): second_rows=0|1, written only when chosen; an ini without
// the line is on when the home's cache holds a second-language layer
// (ConfigSecondRowsDefault), so a build keeps the rows an older one made; a
// mod's reading-row layer does not count. The box is grey below two text
// languages among the sources (ConfigSourcesTextLanguages). A row not built
// says on Settings where to build it.
void TestSecondRows() {
    const std::wstring a = Temp(L"bof3x_second_rows.ini");
    std::string err;
    bof3x::Config d;
    Check(!d.second_rows && !d.second_rows_named && bof3x::ConfigSave(a, d) &&
              ReadAll(a).find("\r\nsecond_rows=") == std::string::npos &&
              ReadAll(a).find("# second_rows= not chosen yet") != std::string::npos,
          "second_rows: off by default; not chosen, a comment in place of the line");
    struct Case {
        const char* line;
        bool want, named;
    } cases[] = {{"second_rows=1", true, true}, {"second_rows=0", false, true}, {"second_rows=2", false, false},
                 {"second_rows=yes", false, false}, {"second_rows=", false, false}, {"# no line", false, false}};
    const std::wstring held = Temp(L"bof3x_second_rows_held");
    MakeDirs(held + P(L"\\opt\\ruby-en-US-ja-JP\\dat"));
    const std::wstring modonly = Temp(L"bof3x_second_rows_mod");
    MakeDirs(modonly + P(L"\\opt\\ruby-furigana-ja-JP\\dat"));
    MakeDirs(modonly + P(L"\\opt\\ruby-ja-JP-ja-JP\\dat"));   // not a pair: the same tag twice
    Check(bof3x::ConfigCacheHasSecondRows(held), "a cache with opt\\ruby-en-US-ja-JP holds the rows");
    Check(!bof3x::ConfigCacheHasSecondRows(modonly) && !bof3x::ConfigCacheHasSecondRows(std::wstring()) &&
              !bof3x::ConfigCacheHasSecondRows(Temp(L"bof3x_second_rows_none")),
          "a mod's layer, a same-tag name, no cache and an empty one: no rows");
    for (const Case& k : cases) {
        WriteAll(a, std::string("[bof3x]\r\n") + k.line + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.second_rows == k.want && c.second_rows_named == k.named,
              k.line, c.second_rows ? "1" : "0");
        const std::string want_line = k.named ? std::string("\r\nsecond_rows=") + (k.want ? "1" : "0") + "\r\n"
                                              : std::string("# second_rows= not chosen yet");
        Check(bof3x::ConfigSave(a, c) && ReadAll(a).find(want_line) != std::string::npos, "  written back as read");
        bof3x::Config h = c;
        bof3x::ConfigSecondRowsDefault(h, held);
        Check(h.second_rows == (k.named ? k.want : true) && h.second_rows_named == k.named,
              "  the home's cache holds the rows: on unless named");
        bof3x::Config m = c;
        bof3x::ConfigSecondRowsDefault(m, modonly);
        Check(m.second_rows == k.want, "  a cache with a mod's layer only: as read");
        // the default is not written: a save after it still says not chosen
        Check(bof3x::ConfigSave(a, h) && (k.named || ReadAll(a).find("# second_rows= not chosen yet") != std::string::npos),
              "  the start's default is not written as a choice");
    }
    std::string why;
    bof3x::Config sl;
    Check(bof3x::ConfigSetLine(sl, "second_rows", "1", why) && sl.second_rows && sl.second_rows_named,
          "--set second_rows=1", why);
    Check(!bof3x::ConfigSetLine(sl, "second_rows", "maybe", why) && sl.second_rows, "--set second_rows=maybe refused");

    using V = std::vector<std::string>;
    Check(bof3x::ConfigSourcesTextLanguages({"psx-us", "psx-jp"}) == V{"en-US", "ja-JP"}, "US and Japan discs: two");
    Check(bof3x::ConfigSourcesTextLanguages({"pc-zh", "psx-us"}) == V{"en-US"}, "the PC game and the US disc: one");
    Check(bof3x::ConfigSourcesTextLanguages({"psx-jp", "psp-jp"}) == V{"ja-JP"}, "the two Japanese discs: one");
    Check(bof3x::ConfigSourcesTextLanguages({"psx-eu-en", "psp-eu", "psx-fr", ""}) == V{"en-150", "fr-FR"},
          "European English twice, French, an unknown row: two");

    // Settings' Row above the text: another held language not built says where to build it
    const std::wstring game = Temp(L"bof3x_second_rows_game");
    MakeDirs(game + P(L"\\DAT"));
    const std::wstring cache = Temp(L"bof3x_second_rows_cache");
    for (const wchar_t* tag : {L"ja-JP", L"en-US"}) {
        MakeDirs(cache + P(L"\\loc\\") + tag + P(L"\\dat"));
        WriteAll(cache + P(L"\\loc\\") + tag + P(L"\\dat\\FIRST.DAT"), "");
    }
    const std::vector<bof3x::RubyChoice> c = bof3x::ConfigRubyChoices(game, "ja-JP", cache, cache,
                                                                       Temp(L"bof3x_second_rows_nohome"));
    Check(c.size() == 2 && c[1].id == "en-US" &&
              c[1].why == L"not built: select the second-language rows on Data, Sources, then build",
          "Row above the text: English not built, the reason names the Sources page's box");
    Remove(a);
}

// The launcher's --set (ConfigSetLine; launcher/ui/main.cpp, headless.cpp's until stage P6): a
// setting changed as its line of bof3x.ini would be, refused when the key is
// none of the file's or the value is not one it takes; and the text ConfigSave
// writes is ConfigText's.
void TestSetLine() {
    bof3x::Config cfg;
    std::string why;
    Check(bof3x::ConfigSetLine(cfg, "filter", "point", why) && cfg.filter == bof3x::Filter::kPoint, "--set filter=point",
          why);
    Check(bof3x::ConfigSetLine(cfg, " wide ", " 2 ", why) && cfg.wide == 2, "--set wide=2, key and value trimmed", why);
    Check(bof3x::ConfigSetLine(cfg, "opt", "psp-art,area4-walls", why) && cfg.opt == "psp-art,area4-walls",
          "--set opt= a list", why);
    Check(bof3x::ConfigSetLine(cfg, "opt", "", why) && cfg.opt.empty(), "--set opt= empty", why);
    Check(bof3x::ConfigSetLine(cfg, "cheat.exp", "4", why) && cfg.cheats.exp == 4, "--set cheat.exp=4", why);
    // DIV-0188's minigames: 1 is every one (an ini from before 2026-12-22), a list those it names.
    Check(bof3x::ConfigSetLine(cfg, "cheat.no_fail", "1", why) && cfg.cheats.no_fail == bof3x::kMinigamesAll,
          "--set cheat.no_fail=1 is every minigame", why);
    Check(bof3x::ConfigSetLine(cfg, "cheat.no_fail", "chop,well", why) &&
              bof3x::MinigamesText(cfg.cheats.no_fail) == "chop,well",
          "--set cheat.no_fail=chop,well", why);
    {
        unsigned mask = 3;
        Check(!bof3x::MinigamesParse("rope,crane", &mask) && !bof3x::MinigamesParse("", &mask) &&
                  !bof3x::MinigamesParse("rope,", &mask) && mask == 3,
              "a word that names no minigame is refused");
    }
    Check(bof3x::ConfigSetLine(cfg, "cheat.faerie", "10", why) && cfg.cheats.faerie == 10, "--set cheat.faerie=10", why);
    Check(bof3x::ConfigSetLine(cfg, "language", "en-US", why) && cfg.language == "en-US" && cfg.language_named,
          "--set language=en-US", why);
    const bof3x::Config before = cfg;
    Check(!bof3x::ConfigSetLine(cfg, "filter", "blurry", why) && !why.empty() && cfg.filter == bof3x::Filter::kPoint,
          "--set filter=blurry refused, the setting kept", why);
    Check(!bof3x::ConfigSetLine(cfg, "no_such_key", "1", why) && why.find("no setting") != std::string::npos,
          "--set of a key bof3x.ini has not refused", why);
    Check(!bof3x::ConfigSetLine(cfg, "language", "en", why) && why.find("DIV-0005") != std::string::npos &&
              cfg.language == "en-US",
          "--set language=en (retired) refused with its tag", why);
    Check(!bof3x::ConfigSetLine(cfg, "wide", "9", why) && cfg.wide == 2, "--set wide=9 refused", why);
    Check(bof3x::ConfigText(cfg) == bof3x::ConfigText(before), "a refused --set changes nothing");
    const std::wstring ini = Temp(L"bof3x_config_tests_set.ini");
    Check(bof3x::ConfigSave(ini, cfg) && ReadAll(ini) == bof3x::ConfigText(cfg), "ConfigSave writes ConfigText");
    bof3x::Config back;
    Check(bof3x::ConfigLoad(ini, back, why) && back.filter == bof3x::Filter::kPoint && back.wide == 2 &&
              back.cheats.exp == 4 && back.cheats.faerie == 10,
          "the --set values read back from the file");
    Remove(ini);
}

// docs/achievements-round.md step D-4: notices=, the notices' corner or off
// (DIV-0256, DIV-0257), and its hand-over as BOF3X_NOTICES.
void TestNotices() {
    using bof3x::NoticePlace;
    const std::wstring a = Temp(L"bof3x_config_tests_notices.ini");
    std::string err;
    Check(bof3x::kNoticePlaces == 5 && bof3x::kNoticePlaceDefault == NoticePlace::kBottomLeft, "five places, bottom-left the default");
    bof3x::Config none;
    WriteAll(a, "[bof3x]\r\n");
    Check(bof3x::ConfigLoad(a, none, err) && none.notices == NoticePlace::kBottomLeft, "no notices= line is bottom-left");
    for (std::size_t i = 0; i < bof3x::kNoticePlaces; ++i) {
        const std::string word = bof3x::kNoticePlaceWords[i];
        WriteAll(a, "[bof3x]\r\nnotices=" + word + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.notices == static_cast<NoticePlace>(i), ("notices=" + word + " read").c_str());
        Check(bof3x::ConfigSave(a, c), "save");
        Check(ReadAll(a).find("\r\nnotices=" + word + "\r\n") != std::string::npos, ("the notices=" + word + " line written").c_str());
    }
    for (const char* bad : {"", "left", "Off", "bottom_left", "0"}) {
        WriteAll(a, std::string("[bof3x]\r\nnotices=") + bad + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && c.notices == NoticePlace::kBottomLeft,
              (std::string("notices=") + bad + " is read as bottom-left").c_str());
    }

    // The hand-over: BOF3X_NOTICES only when the place is not the default; an environment's own is kept.
    const std::wstring game = Temp(L"bof3x_config_tests_notices_game");
    MakeDirs(game + P(L"\\DAT"));
    for (std::size_t i = 0; i < bof3x::kNoticePlaces; ++i) {
        bof3x::Config c;
        c.notices = static_cast<NoticePlace>(i);
        bof3::os::SetEnv("BOF3X_NOTICES", nullptr);
        bof3x::ConfigApplyEnvironment(game, c, false);
        const std::string want = i == 0 ? "" : bof3x::kNoticePlaceWords[i];
        Check(Env("BOF3X_NOTICES") == want, (std::string("BOF3X_NOTICES for notices=") + bof3x::kNoticePlaceWords[i]).c_str(),
              Env("BOF3X_NOTICES"));
    }
    bof3::os::SetEnv("BOF3X_NOTICES", "top-right");
    bof3x::Config off;
    off.notices = NoticePlace::kOff;
    bof3x::ConfigApplyEnvironment(game, off, false);
    Check(Env("BOF3X_NOTICES") == "top-right", "a BOF3X_NOTICES already set is kept", Env("BOF3X_NOTICES"));
    bof3::os::SetEnv("BOF3X_NOTICES", nullptr);
}

// IDEAS I76: achievements= and the Achievements page's state
// (docs/retroachievements-feasibility.md 7).
void TestAchievements() {
    using bof3x::Achievements;
    const std::wstring a = Temp(L"bof3x_config_tests_achievements.ini");
    std::string err;
    const std::pair<const char*, Achievements> words[] = {
        {"none", Achievements::kNone}, {"retroachievements", Achievements::kRetro}, {"recomp", Achievements::kRecomp},
        {"both", Achievements::kBoth}};
    for (const auto& [word, id] : words) {
        WriteAll(a, std::string("[bof3x]\r\nachievements=") + word + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && err.empty() && c.achievements == id,
              (std::string("achievements=") + word + " read").c_str());
        Check(bof3x::ConfigSave(a, c), "save");
        Check(ReadAll(a).find(std::string("\r\nachievements=") + word + "\r\n") != std::string::npos,
              (std::string("the achievements=") + word + " line written").c_str());
    }
    WriteAll(a, "[bof3x]\r\n");
    bof3x::Config none;
    Check(bof3x::ConfigLoad(a, none, err) && none.achievements == Achievements::kNone, "no achievements= line is none");
    for (const char* bad : {"ra", "1", "RetroAchievements", "psp"}) {
        WriteAll(a, std::string("[bof3x]\r\nachievements=") + bad + "\r\n");
        bof3x::Config c;
        c.achievements = Achievements::kRecomp;
        Check(bof3x::ConfigLoad(a, c, err) && c.achievements == Achievements::kNone,
              (std::string("achievements=") + bad + " is none").c_str());
    }
    bof3x::Config set;
    std::string why;
    Check(bof3x::ConfigSetLine(set, "achievements", "recomp", why) && set.achievements == Achievements::kRecomp,
          "--set achievements=recomp", why);
    Check(!bof3x::ConfigSetLine(set, "achievements", "ps2", why) && set.achievements == Achievements::kRecomp,
          "--set achievements=ps2 refused, the setting kept", why);
    Remove(a);

    // The state: the clients first, then the source or the session.
    const std::vector<std::string> pc{"pc-zh"}, psp{"psp-eu"}, psx{"pc-zh", "psx-us"}, jp{"psx-jp"},
        eu{"psx-eu-en", "psp-eu"};
    const bof3x::AchievementsClients both{true, true}, neither{};
    auto s = bof3x::ConfigAchievementsState(psx, true, neither);
    Check(!s.retro_enabled && !s.recomp_enabled && s.retro_why.find(L"yet") != std::wstring::npos &&
              s.recomp_why.find(L"yet") != std::wstring::npos,
          "no client in the release: both grey, and said");
    Check(bof3x::kAchievementsClients.retro && bof3x::kAchievementsClients.recomp,
          "this release has both clients: Recomp Achievements' and RetroAchievements'");
    s = bof3x::ConfigAchievementsState(psx, true, both);
    Check(s.retro_enabled && s.recomp_enabled && s.retro_why.empty() && s.recomp_why.empty(),
          "the US PlayStation disc and RecompLauncher's session: both can be chosen");
    s = bof3x::ConfigAchievementsState(psx, false, both);
    Check(s.retro_enabled && !s.recomp_enabled && s.recomp_why.find(L"RecompLauncher") != std::wstring::npos,
          "no RL_SESSION greys Recomp Achievements");
    // The owner's call of 2026-12-08: only the US disc, the one RA's set names by its hash.
    for (const auto* src : {&pc, &psp, &jp, &eu}) {
        s = bof3x::ConfigAchievementsState(*src, true, both);
        Check(!s.retro_enabled && s.retro_why.find(L"USA PlayStation disc") != std::wstring::npos && s.recomp_enabled,
              ("no US PlayStation disc among " + (*src)[0] + ": RetroAchievements grey").c_str());
    }
    s = bof3x::ConfigAchievementsState({}, false, both);
    Check(!s.retro_enabled && !s.recomp_enabled, "no manifest: both grey");

    // The hand-over: BOF3X_ACHIEVEMENTS=recomp only with RecompLauncher's session.
    const std::wstring game = Temp(L"bof3x_achievements_game");
    MakeDirs(game + P(L"\\DAT"));
    for (const auto& [word, id] : words) {
        for (int session = 0; session <= 1; ++session) {
            bof3x::Config c;
            c.achievements = id;
            c.achievements_chosen = true;
            bof3::os::SetEnv("BOF3X_ACHIEVEMENTS", nullptr);
            bof3::os::SetEnv("RL_SESSION", session ? "/tmp/rl-test-session" : nullptr);
            bof3x::ConfigApplyEnvironment(game, c, false);
            // both with no US disc here: Recomp Achievements goes alone.
            const std::string want = bof3x::AchievementsHaveRecomp(id) && session ? "recomp" : "";
            Check(Env("BOF3X_ACHIEVEMENTS") == want,
                  (std::string("BOF3X_ACHIEVEMENTS for achievements=") + word + (session ? " with" : " without") +
                   " RL_SESSION").c_str(),
                  Env("BOF3X_ACHIEVEMENTS"));
        }
    }
    bof3::os::SetEnv("RL_SESSION", "/tmp/rl-test-session");
    bof3::os::SetEnv("BOF3X_ACHIEVEMENTS", "none");
    bof3x::Config r;
    r.achievements = Achievements::kRecomp;
    r.achievements_chosen = true;
    bof3x::ConfigApplyEnvironment(game, r, false);
    Check(Env("BOF3X_ACHIEVEMENTS") == "none", "a BOF3X_ACHIEVEMENTS already set is kept", Env("BOF3X_ACHIEVEMENTS"));
    bof3::os::SetEnv("BOF3X_ACHIEVEMENTS", nullptr);
    bof3::os::SetEnv("RL_SESSION", nullptr);

    // RetroAchievements' hand-over (docs/achievements-round.md C1 item 6, C1a
    // item 8): the cache manifest's [retroachievements] hash, which setup
    // worked out from the player's own US PlayStation disc, goes to the game.
    // Only a psx-us table's, and only 32 hex digits. One home (the process
    // keeps its home), and a manifest of another size for each case (a
    // manifest read is kept by its path, size and time).
    {
        const std::string hash = "0123456789abcdef0123456789abcdef";
        const struct {
            const char* what;
            std::string table;
            bool given;
        } cases[] = {
            {"a psx-us hash", "[retroachievements]\nbuild = \"psx-us\"\nhash = \"" + hash + "\"\n", true},
            {"no table", "", false},
            {"another build's hash",
             "[retroachievements]\nbuild = \"psx-eu-en\"\nhash = \"" + hash + "\"\n", false},
            {"a short hash", "[retroachievements]\nbuild = \"psx-us\"\nhash = \"0123abcd\"\n", false},
            {"a hash that is not hex",
             "[retroachievements]\nbuild = \"psx-us\"\nhash = \"0123456789abcdef0123456789abcdeg\"\n", false},
        };
        const std::wstring home = Temp(L"bof3x_ra_home");
        MakeDirs(home + P(L"\\cache"));
        bof3::os::SetEnvW(L"BOF3X_HOME", home.c_str());
        std::string pad;
        for (const auto& d : cases) {
            WriteAll(home + P(L"\\cache\\manifest.toml"), "[[source]]\nbuild = \"psx-us\"\n" + d.table + (pad += "#"));
            const std::string what = d.what;
            for (const char* v : {"BOF3X_ACHIEVEMENTS", "BOF3X_RA_HASH", "BOF3X_RA_DISC", "BOF3X_RA_DIR"}) bof3::os::SetEnv(v, nullptr);
            bof3x::Config c;
            c.achievements = Achievements::kRetro;
            c.achievements_chosen = true;
            std::wstring why;
            const std::string got = bof3x::ConfigRetroHash(c, &why);
            Check(got == (d.given ? hash : std::string()) && why.empty() == d.given, ("ConfigRetroHash for " + what).c_str(), got);
            bof3x::ConfigApplyEnvironment(game, c, false);
            Check(Env("BOF3X_ACHIEVEMENTS") == (d.given ? "retroachievements" : "") &&
                      Env("BOF3X_RA_HASH") == (d.given ? hash : std::string()) && Env("BOF3X_RA_DISC").empty() &&
                      Env("BOF3X_RA_DIR") == (d.given ? bof3x::ConfigToUtf8(home) : std::string()),
                  ("the RetroAchievements hand-over for " + what).c_str(), Env("BOF3X_ACHIEVEMENTS") + " " + Env("BOF3X_RA_HASH"));
        }
        // An environment's own folder, and its own hash or disc, are kept.
        WriteAll(home + P(L"\\cache\\manifest.toml"), "[[source]]\nbuild = \"psx-us\"\n" + cases[0].table);
        for (const char* own : {"BOF3X_RA_HASH", "BOF3X_RA_DISC"}) {
            for (const char* v : {"BOF3X_ACHIEVEMENTS", "BOF3X_RA_HASH", "BOF3X_RA_DISC"}) bof3::os::SetEnv(v, nullptr);
            bof3::os::SetEnv(own, "mine");
            bof3::os::SetEnv("BOF3X_RA_DIR", "E:\\keep");
            bof3x::Config c;
            c.achievements = Achievements::kRetro;
            c.achievements_chosen = true;
            bof3x::ConfigApplyEnvironment(game, c, false);
            const std::string other = Env(own == std::string("BOF3X_RA_HASH") ? "BOF3X_RA_DISC" : "BOF3X_RA_HASH");
            Check(Env("BOF3X_ACHIEVEMENTS") == "retroachievements" && Env(own) == "mine" && other.empty() &&
                      Env("BOF3X_RA_DIR") == "E:\\keep",
                  (std::string("an environment's own ") + own + " and BOF3X_RA_DIR are kept").c_str(), Env(own) + " " + other);
        }
        // both: the two when each can be used, else the one that can.
        const struct { bool disc, session; const char* want; } pairs[] = {
            {true, true, "both"}, {true, false, "retroachievements"}, {false, true, "recomp"}, {false, false, ""}};
        for (const auto& k : pairs) {
            WriteAll(home + P(L"\\cache\\manifest.toml"),
                     "[[source]]\nbuild = \"psx-us\"\n" + (k.disc ? cases[0].table : std::string()) + (pad += "#"));
            for (const char* v : {"BOF3X_ACHIEVEMENTS", "BOF3X_RA_HASH", "BOF3X_RA_DISC", "BOF3X_RA_DIR"}) bof3::os::SetEnv(v, nullptr);
            bof3::os::SetEnv("RL_SESSION", k.session ? "/tmp/rl-test-session" : nullptr);
            bof3x::Config c;
            c.achievements = Achievements::kBoth;
            c.achievements_chosen = true;
            bof3x::ConfigApplyEnvironment(game, c, false);
            Check(Env("BOF3X_ACHIEVEMENTS") == k.want && Env("BOF3X_RA_HASH") == (k.disc ? hash : std::string()) &&
                      Env("BOF3X_RA_DIR") == (k.disc ? bof3x::ConfigToUtf8(home) : std::string()),
                  (std::string("achievements=both") + (k.disc ? ", the disc's hash" : ", no hash") +
                   (k.session ? ", RL_SESSION" : ", no RL_SESSION")).c_str(),
                  Env("BOF3X_ACHIEVEMENTS") + " " + Env("BOF3X_RA_HASH"));
        }
        bof3::os::SetEnv("RL_SESSION", nullptr);
        // The home as the checks after this want it: a US disc and no hash.
        WriteAll(home + P(L"\\cache\\manifest.toml"), "[[source]]\nbuild = \"psx-us\"\n##########");
        for (const char* v : {"BOF3X_ACHIEVEMENTS", "BOF3X_RA_HASH", "BOF3X_RA_DISC", "BOF3X_RA_DIR"}) bof3::os::SetEnv(v, nullptr);
        UseSuiteHome();
    }

    // The owner's call 1 of 2026-12-09: not chosen, Recomp Achievements under
    // RecompLauncher's session (with its client in the release), else none.
    const bof3x::AchievementsClients recomp_only{false, true}, no_recomp{true, false};
    bof3x::Config fresh;
    Check(!fresh.achievements_chosen && !fresh.ranked, "a new Config has no achievements choice and ranked off");
    Check(bof3x::ConfigAchievementsEffective(fresh, true, recomp_only) == Achievements::kRecomp,
          "not chosen, with RL_SESSION: Recomp Achievements");
    Check(bof3x::ConfigAchievementsEffective(fresh, false, recomp_only) == Achievements::kNone,
          "not chosen, without RL_SESSION: none");
    Check(bof3x::ConfigAchievementsEffective(fresh, true, no_recomp) == Achievements::kNone,
          "not chosen, no Recomp Achievements client: none");
    Check(bof3x::ConfigAchievementsEffective(fresh, true) == Achievements::kRecomp,
          "not chosen, with RL_SESSION, this release's clients: Recomp Achievements");
    WriteAll(a, "[bof3x]\r\nachievements=none\r\n");
    bof3x::Config explicit_none;
    Check(bof3x::ConfigLoad(a, explicit_none, err) && explicit_none.achievements_chosen &&
              bof3x::ConfigAchievementsEffective(explicit_none, true, recomp_only) == Achievements::kNone,
          "an explicit achievements=none under RL_SESSION stays none");
    // The round trip: not chosen stays not chosen; a choice is written.
    WriteAll(a, "[bof3x]\r\n");
    bof3x::Config unchosen;
    Check(bof3x::ConfigLoad(a, unchosen, err) && !unchosen.achievements_chosen, "no achievements= line: not chosen");
    Check(bof3x::ConfigSave(a, unchosen), "save");
    {
        const std::string text = ReadAll(a);
        Check(text.find("\nachievements=") == std::string::npos &&
                  text.find("# achievements= not chosen yet") != std::string::npos,
              "not chosen: no achievements= line written, the comment says so");
        bof3x::Config again;
        Check(bof3x::ConfigLoad(a, again, err) && !again.achievements_chosen, "not chosen stays not chosen");
    }
    unchosen.achievements = Achievements::kNone;
    unchosen.achievements_chosen = true;
    Check(bof3x::ConfigSave(a, unchosen) && ReadAll(a).find("\r\nachievements=none\r\n") != std::string::npos,
          "chosen none is written");
    bof3x::Config set_unchosen;
    Check(bof3x::ConfigSetLine(set_unchosen, "achievements", "none", why) && set_unchosen.achievements_chosen &&
              set_unchosen.achievements == Achievements::kNone,
          "--set achievements=none on a Config with no choice", why);

    // recomplauncher_window= (DIV-0277): 0 without a line, whatever
    // show_launcher= says (every save of an older release wrote that); each
    // value read and written, and show_launcher= left as it was.
    WriteAll(a, "[bof3x]\r\nshow_launcher=1\r\n");
    bof3x::Config older;
    Check(bof3x::ConfigLoad(a, older, err) && older.show_launcher && !older.recomplauncher_window,
          "an older bof3x.ini with show_launcher=1: recomplauncher_window is 0");
    for (const char* v : {"0", "1"}) {
        bof3x::Config c;
        Check(bof3x::ConfigSetLine(c, "recomplauncher_window", v, why) && c.recomplauncher_window == (v[0] == '1') && c.show_launcher,
              (std::string("--set recomplauncher_window=") + v).c_str(), why);
        bof3x::Config again;
        Check(bof3x::ConfigSave(a, c) && bof3x::ConfigLoad(a, again, err) && again.recomplauncher_window == c.recomplauncher_window,
              (std::string("recomplauncher_window=") + v + " written and read").c_str());
    }

    // ranked=: parse and write.
    for (const char* v : {"0", "1"}) {
        WriteAll(a, std::string("[bof3x]\r\nranked=") + v + "\r\n");
        bof3x::Config c;
        Check(bof3x::ConfigLoad(a, c, err) && c.ranked == (v[0] == '1'), (std::string("ranked=") + v + " read").c_str());
        Check(bof3x::ConfigSave(a, c) && ReadAll(a).find(std::string("\r\nranked=") + v + "\r\n") != std::string::npos,
              (std::string("ranked=") + v + " written").c_str());
    }
    WriteAll(a, "[bof3x]\r\nranked=yes\r\n");
    bof3x::Config bad_ranked;
    Check(bof3x::ConfigLoad(a, bad_ranked, err) && !bad_ranked.ranked, "ranked=yes is off");
    bof3x::Config set_ranked;
    Check(bof3x::ConfigSetLine(set_ranked, "ranked", "1", why) && set_ranked.ranked, "--set ranked=1", why);
    Remove(a);

    // ConfigRankedUsable: on, and Recomp Achievements in use and usable.
    bof3x::Config rk;
    rk.ranked = true;
    Check(bof3x::ConfigRankedUsable(rk, true, recomp_only), "ranked, not chosen, RL_SESSION: usable");
    Check(!bof3x::ConfigRankedUsable(rk, false, recomp_only), "ranked without RL_SESSION: not usable");
    Check(!bof3x::ConfigRankedUsable(rk, true, no_recomp), "ranked with no Recomp client: not usable");
    rk.achievements_chosen = true;
    rk.achievements = Achievements::kNone;
    Check(!bof3x::ConfigRankedUsable(rk, true, recomp_only), "ranked with achievements=none: not usable");
    rk.achievements = Achievements::kRecomp;
    Check(bof3x::ConfigRankedUsable(rk, true, recomp_only), "ranked with achievements=recomp: usable");
    rk.achievements = Achievements::kBoth;
    Check(bof3x::ConfigRankedUsable(rk, true, recomp_only), "ranked with achievements=both: usable");
    Check(!bof3x::ConfigRankedUsable(rk, false, recomp_only), "ranked with achievements=both, no RL_SESSION: not usable");
    rk.ranked = false;
    Check(!bof3x::ConfigRankedUsable(rk, true, recomp_only), "ranked off: not usable");

    // The hand-over: BOF3X_ACHIEVEMENTS for the default, BOF3X_RANKED, and the
    // cheats held back under Ranked and handed over without it.
    const char* cheat_vars[] = {"BOF3X_EXP", "BOF3X_ZENNY", "BOF3X_STEAL", "BOF3X_ENEMY_INFO",
                                "BOF3X_NO_FAIL", "BOF3X_LEARN", "BOF3X_FAERIE", "BOF3X_ZIG",
                                "BOF3X_TIDE", "BOF3X_ENGINE", "BOF3X_NO_BATTLES", "BOF3X_KEEP_ITEMS", "BOF3X_MASTERS",
                                "BOF3X_KEEP_HP", "BOF3X_KEEP_AP"};
    auto clear = [&] {
        for (const char* v : cheat_vars) bof3::os::SetEnv(v, nullptr);
        for (const char* v : {"BOF3X_ACHIEVEMENTS", "BOF3X_RANKED", "RL_SESSION", "BOF3X_UNLEARNED_BLUE",
                              "BOF3X_DESERT_FAERIE"})
            bof3::os::SetEnv(v, nullptr);
    };
    auto cheating = [] {
        bof3x::Config c;
        c.cheats.exp = 4;
        c.cheats.zenny = 3;
        c.cheats.faerie = 10;
        c.cheats.steal = c.cheats.enemy_info = c.cheats.learn = c.cheats.zig = true;
        c.cheats.tide = c.cheats.engine = true;
        c.cheats.no_battles = c.cheats.keep_items = c.cheats.masters = c.cheats.keep_hp = c.cheats.keep_ap = true;
        c.cheats.no_fail = bof3x::MinigameBit(bof3x::Minigame::kRope) | bof3x::MinigameBit(bof3x::Minigame::kShisu);
        c.unlearned_blue = c.desert_faerie = true;   // the two extras Ranked holds back as well
        return c;
    };
    auto cheats_given = [&] {
        return Env("BOF3X_EXP") == "4" && Env("BOF3X_ZENNY") == "3" && Env("BOF3X_FAERIE") == "10" &&
               Env("BOF3X_STEAL") == "1" && Env("BOF3X_ENEMY_INFO") == "1" && Env("BOF3X_NO_FAIL") == "rope,shisu" &&
               Env("BOF3X_LEARN") == "1" && Env("BOF3X_ZIG") == "1" &&
               Env("BOF3X_TIDE") == "1" && Env("BOF3X_ENGINE") == "1" && Env("BOF3X_NO_BATTLES") == "1" &&
               Env("BOF3X_KEEP_ITEMS") == "1" && Env("BOF3X_MASTERS") == "1" && Env("BOF3X_KEEP_HP") == "1" &&
               Env("BOF3X_KEEP_AP") == "1";
    };
    auto no_cheats_given = [&] {
        for (const char* v : cheat_vars)
            if (!Env(v).empty()) return false;
        return true;
    };
    struct Case {
        const char* what;
        bool session, chosen;
        Achievements word;
        bool ranked;
        const char* env_ach;   // the environment's own BOF3X_ACHIEVEMENTS, or null
        const char* want_ach;
        bool want_ranked;
    };
    const Case cases[] = {
        {"not chosen, RL_SESSION, ranked off", true, false, Achievements::kNone, false, nullptr, "recomp", false},
        {"not chosen, RL_SESSION, ranked on", true, false, Achievements::kNone, true, nullptr, "recomp", true},
        {"not chosen, no RL_SESSION, ranked on", false, false, Achievements::kNone, true, nullptr, "", false},
        {"none chosen, RL_SESSION, ranked on", true, true, Achievements::kNone, true, nullptr, "", false},
        {"recomp chosen, RL_SESSION, ranked on", true, true, Achievements::kRecomp, true, nullptr, "recomp", true},
        {"recomp chosen, no RL_SESSION, ranked on", false, true, Achievements::kRecomp, true, nullptr, "", false},
        {"retroachievements chosen, RL_SESSION, ranked on", true, true, Achievements::kRetro, true, nullptr, "", false},
        {"both chosen, RL_SESSION, no hash, ranked on", true, true, Achievements::kBoth, true, nullptr, "recomp", true},
        {"both chosen, no RL_SESSION, ranked on", false, true, Achievements::kBoth, true, nullptr, "", false},
        {"both, RL_SESSION, ranked on, the environment's both", true, true, Achievements::kBoth, true, "both", "both", true},
        {"recomp, RL_SESSION, ranked on, the environment's none", true, true, Achievements::kRecomp, true, "none",
         "none", false},
        {"recomp, RL_SESSION, ranked on, the environment's recomp", true, true, Achievements::kRecomp, true, "recomp",
         "recomp", true},
    };
    for (const Case& k : cases) {
        clear();
        bof3x::Config c = cheating();
        c.achievements = k.word;
        c.achievements_chosen = k.chosen;
        c.ranked = k.ranked;
        if (k.session) bof3::os::SetEnv("RL_SESSION", "/tmp/rl-test-session");
        if (k.env_ach) bof3::os::SetEnv("BOF3X_ACHIEVEMENTS", k.env_ach);
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_ACHIEVEMENTS") == k.want_ach, (std::string("BOF3X_ACHIEVEMENTS: ") + k.what).c_str(),
              Env("BOF3X_ACHIEVEMENTS"));
        Check(Env("BOF3X_RANKED") == (k.want_ranked ? "1" : ""), (std::string("BOF3X_RANKED: ") + k.what).c_str(),
              Env("BOF3X_RANKED"));
        Check(k.want_ranked ? no_cheats_given() : cheats_given(),
              (std::string(k.want_ranked ? "no cheat given: " : "the cheats given: ") + k.what).c_str());
        Check(c.cheats.exp == 4 && c.cheats.steal, (std::string("the cheats kept in the settings: ") + k.what).c_str());
        const char* extras = k.want_ranked ? "" : "1";
        Check(Env("BOF3X_UNLEARNED_BLUE") == extras && Env("BOF3X_DESERT_FAERIE") == extras,
              (std::string(k.want_ranked ? "the two extras not given: " : "the two extras given: ") + k.what).c_str());
        Check(c.unlearned_blue && c.desert_faerie, (std::string("the extras kept in the settings: ") + k.what).c_str());
    }
    // An environment's own BOF3X_RANKED and cheats win.
    clear();
    {
        bof3x::Config c = cheating();
        c.ranked = true;
        bof3::os::SetEnv("RL_SESSION", "/tmp/rl-test-session");
        bof3::os::SetEnv("BOF3X_RANKED", "0");
        bof3::os::SetEnv("BOF3X_EXP", "2");
        bof3x::ConfigApplyEnvironment(game, c, false);
        Check(Env("BOF3X_RANKED") == "0", "an environment's BOF3X_RANKED is kept", Env("BOF3X_RANKED"));
        Check(Env("BOF3X_EXP") == "2" && Env("BOF3X_ZENNY").empty(),
              "under Ranked: an environment's cheat is kept, the ini's are not given");
    }
    clear();
    ClearEnv();
}

// setup's command line and its progress lines (src/launcher/ui/importer_progress.cpp;
// docs/install-sources.md 4): the two forms, a malformed line, a text that
// starts with a number, the percent's end and the log's pick.
void TestImporterProgress() {
    using bof3x::ui::ImporterLogPick;
    using bof3x::ui::ImporterProgress;
    using bof3x::ui::ImporterProgressLine;
    using bof3x::ui::ImporterProgressStem;
    const std::vector<std::wstring> args = bof3x::ui::ImporterSetupArgs(L"H", L"", true);
    Check(args.size() == 6 && args[0] == L"setup" && args[3] == L"--json-progress" && args[4] == L"--permille" &&
              args[5] == L"--second-rows",
          "setup --home H --json-progress --permille --second-rows");
    const std::vector<std::wstring> in_place = bof3x::ui::ImporterSetupArgs(L"H", L"G", false);
    Check(in_place.size() == 7 && in_place[4] == L"--permille" && in_place[5] == L"--game-in-place" && in_place[6] == L"G",
          "setup ... --permille --game-in-place G");

    ImporterProgress p;
    Check(ImporterProgressLine("progress 1 3 412 Building the data cache: language layer en-US, 12 %", true, &p) &&
              p.done == 1 && p.total == 3 && p.permille == 412 &&
              p.what == "Building the data cache: language layer en-US, 12 %",
          "the three-number form", p.what);
    Check(ImporterProgressLine("progress 3 3 1000 Replacing the previous install", true, &p) && p.permille == 1000 &&
              p.what == "Replacing the previous install",
          "permille 1000");
    p = ImporterProgress{};
    Check(ImporterProgressLine("progress 2 3 Laying out the game folder with en-US", true, &p) && p.done == 2 &&
              p.total == 3 && p.permille == -1 && p.what == "Laying out the game folder with en-US",
          "the two-number form, permille asked: an older importer's line", p.what);
    Check(ImporterProgressLine("progress 1 3 12 files copied", false, &p) && p.done == 1 && p.total == 3 &&
              p.permille == -1 && p.what == "12 files copied",
          "the two-number form, a text that starts with a number", p.what);
    Check(ImporterProgressLine("progress 1 3 0 12 files copied", true, &p) && p.permille == 0 &&
              p.what == "12 files copied",
          "the three-number form, a text that starts with a number", p.what);
    Check(ImporterProgressLine("progress 1 3", false, &p) && p.what.empty(), "no text");
    Check(ImporterProgressLine("progress 1 3 500", true, &p) && p.permille == 500 && p.what.empty(), "permille, no text");
    Check(!ImporterProgressLine("progress 1 3 1001 Too far", true, &p), "a permille over 1000 is malformed");
    Check(!ImporterProgressLine("progress 1 0 Nothing", true, &p), "total 0 is malformed");
    Check(!ImporterProgressLine("progress one 3 Text", true, &p), "a word for a number is malformed");
    Check(!ImporterProgressLine("progress 1", true, &p), "one number is malformed");
    Check(!ImporterProgressLine("progress -1 3 Text", true, &p), "a sign is malformed");
    Check(!ImporterProgressLine("progress 1 3x Text", false, &p), "a number run into a word is malformed");
    Check(!ImporterProgressLine("progress", true, &p) && !ImporterProgressLine("", true, &p), "no numbers");
    Check(!ImporterProgressLine("done game=G cache=C", true, &p), "a done line is no progress line");
    Check(!ImporterProgressLine("error The disc is not there.", true, &p), "an error line is no progress line");

    Check(ImporterProgressStem("Building the data cache: the sound, 45 %") == "Building the data cache: the sound",
          "the stem of a part's line");
    Check(ImporterProgressStem("Laying out the game folder: 80 %") == "Laying out the game folder",
          "the stem of a step's text alone");
    Check(ImporterProgressStem("Building the data cache: language layer en-US, 100 %") ==
              "Building the data cache: language layer en-US",
          "100 %");
    Check(ImporterProgressStem("Laying out the game folder with en-US") == "Laying out the game folder with en-US",
          "a step's line is its own stem");
    Check(ImporterProgressStem("Takes about 5 %") == "Takes about 5 %", "a percent with no ', ' or ': ' stays");
    Check(ImporterProgressStem(" %") == " %" && ImporterProgressStem(": %") == ": %" && ImporterProgressStem("%").size() == 1,
          "short texts stay");

    ImporterLogPick pick;
    std::vector<std::string> logged;
    for (const char* what : {"Building the data cache from PlayStation, USA (several minutes)",
                             "Building the data cache: checking the sources, 0 %",
                             "Building the data cache: checking the sources, 51 %",
                             "Building the data cache: checking the sources, 100 %",
                             "Building the data cache: the sound, 3 %", "Building the data cache: the sound, 45 %",
                             "Building the data cache: the sound, 45 %", "",
                             "Building the data cache: the executable's tables done",
                             "Laying out the game folder with en-US", "Laying out the game folder: 10 %",
                             "Laying out the game folder: 80 %"})
        if (const std::string l = pick.Take(what); !l.empty()) logged.push_back(l);
    const std::vector<std::string> want = {"Building the data cache from PlayStation, USA (several minutes)",
                                           "Building the data cache: checking the sources",
                                           "Building the data cache: the sound",
                                           "Building the data cache: the executable's tables done",
                                           "Laying out the game folder with en-US",
                                           "Laying out the game folder"};
    std::string got;
    for (const std::string& l : logged) got += l + " | ";
    Check(logged == want, "the log takes one line for each part", got);
}

namespace {

// The Jukebox's sound effects (docs/music-player.md section 7), on a bank made here.
void TestCueBank() {
    using Bytes = std::vector<std::uint8_t>;
    const auto put = [](Bytes& b, std::size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) b[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v >> (8 * i));
    };
    const std::size_t head = cue_bank::kChunkHead, bank = cue_bank::kBankHead;
    Bytes f(head + bank + 48, 0);
    f[0] = 2;
    put(f, 4, 2);                                          // bank 2
    put(f, 8, static_cast<std::uint32_t>(bank + 48));
    put(f, head + 16 * 5, 22050u << 16 | 0x1001);          // cue 5: entry 1 at 22,050 Hz,
    put(f, head + 16 * 5 + 4, 44100u << 16 | 0x9101);      //   and entry 1 at 44,100 Hz, looping
    put(f, head + 16 * 6, 0x10FF);                         // cue 6: a stop word alone
    put(f, head + cue_bank::kVoiceTable + 8, static_cast<std::uint32_t>(bank));
    put(f, head + cue_bank::kVoiceTable + 12, 48);
    std::uint8_t* const w = f.data() + head + bank;
    std::memcpy(w, "RIFF\0\0\0\0WAVEfmt ", 16);
    w[16] = 16; w[20] = 1; w[22] = 1; w[34] = 16;
    put(f, head + bank + 24, 22050);
    std::memcpy(w + 36, "data", 4);
    w[40] = 4;
    put(f, head + bank + 44, 200u << 16 | 100u);           // two samples: 100, 200

    std::vector<cue_bank::Cue> cues;
    std::string why;
    Check(cue_bank::ReadContainer(f.data(), f.size(), &cues, &why), "a good bank reads", why);
    Check(cues.size() == 1 && cues[0].id == 0x205 && cues[0].voices.size() == 2, "one cue, 0x205, of two voices; the stop left out");
    if (cues.size() == 1 && cues[0].voices.size() == 2) {
        Check(cues[0].Loops() && !cues[0].voices[0].loop && cues[0].voices[1].loop, "the loop bit is the word's");
        std::int16_t out[12];
        cue_bank::Mixer once({cues[0].voices[0]});
        once.Render(out, 6);
        Check(out[0] == 100 && out[2] == 150 && out[4] == 200 && out[6] == 200 && out[8] == 0, "half rate interpolates, then silence");
        Check(once.Ended(), "a once-only sound ends");
        cue_bank::Mixer loop({cues[0].voices[1]});
        loop.Render(out, 6);
        Check(out[0] == 100 && out[2] == 200 && out[4] == 100 && out[6] == 200 && !loop.Ended(), "a loop wraps and does not end");
    }
    const auto refused = [&](std::size_t at, std::uint32_t v, const char* what) {
        Bytes bad = f;
        put(bad, at, v);
        std::vector<cue_bank::Cue> none;
        std::string reason;
        Check(!cue_bank::ReadContainer(bad.data(), bad.size(), &none, &reason) && !reason.empty(), what);
    };
    refused(8, 0x7FFFFFFF, "a chunk past the file is refused");
    refused(head + cue_bank::kVoiceTable + 12, 0xFFFFFFF0u, "a sample past its bank is refused");
    refused(head + 16 * 5, 22050u << 16 | 0x1041, "an entry past the table is refused");
    refused(head + bank + 40, 4000, "a WAV longer than its entry is refused");
    refused(head + 16 * 5, 5u << 16 | 0x1001, "a rate below the mixer's is refused");
}

}  // namespace

int main() {
    ClearInherited();
    std::error_code home_ec;
    std::filesystem::remove_all(std::filesystem::path(SuiteHome()), home_ec);
    std::filesystem::create_directories(std::filesystem::path(SuiteHome()), home_ec);
    UseSuiteHome();
    std::printf("setup's progress lines (docs/install-sources.md 4)\n");
    TestImporterProgress();
    std::printf("home defaults (docs/install-sources.md)\n");
    TestHomeDefaults();
    std::printf("the folder a home plays in place (docs/exe-retire-round.md X6)\n");
    TestHomeInPlace();
    std::printf("cache manifest\n");
    TestManifest();
    std::printf("the install's kind (docs/exe-retire-round.md X1)\n");
    TestInstallKind();
    std::printf("BOF3X_EXEFILE=1, the developer's switch (docs/exe-retire-round.md X2)\n");
    TestExeFileDeveloper();
    std::printf("a game folder with no image: the set-up first (docs/exe-retire-round.md X3)\n");
    TestStartSetUp();
    std::printf("review fixes: hosted opt=, listed layers, music only, one reader, chord round trip, psp=\n");
    TestHostedOpt();
    TestListedLayers();
    TestMusicOnly();
    TestOneReader();
    TestChordRoundTrip();
    TestPspValid();
    std::printf("suites\n");
    TestSuites();
    std::printf("code members (DIV-0108)\n");
    TestCodeMembers();
    std::printf("jukebox chord\n");
    TestChord();
    std::printf("opt edit\n");
    TestOptEdit();
    std::printf("installed layers\n");
    TestInstalled();
    std::printf("ini round trip\n");
    TestRoundTrip();
    std::printf("off= (BOF3X_OFF, the player's switch)\n");
    TestOff();
    std::printf("solo.champion= and the solo character page (BOF3X_SOLO, on=)\n");
    TestSolo();
    std::printf("New Game's screens: the name entry and the options step (off=, docs/new-game-round.md 4c-LT)\n");
    TestNewGame();
    std::printf("scale= (D395)\n");
    TestScale();
    std::printf("the presets against tools/ledger_registry.py presets\n");
    TestPresetsFixture();
    std::printf("the presets' plan at launch\n");
    TestLanguageDefaulted();
    TestPresetPlan();
    std::printf("wide= (DIV-0041: off, 16:9, 21:9, 16:10)\n");
    TestWide();
    std::printf("interp= (DIV-0230: the in-between frame)\n");
    TestInterp();
    std::printf("fast_transparency= (DIV-0279: transparent effects in fewer passes)\n");
    TestFastTransparency();
    std::printf("api= (the graphics API)\n");
    TestApi();
    std::printf("the default API (Direct3D 11 where it can start)\n");
    TestApiDefault();
    std::printf("cache path code page\n");
    TestCacheCodePage();
    std::printf("the row above the text (docs/mods.md)\n");
    TestRuby();
    std::printf("the second-language rows' build box (second_rows=, DIV-0156)\n");
    TestSecondRows();
    std::printf("the function keys (fkey., fpad., BOF3X_FKEYS)\n");
    TestFnKeys();
    std::printf("achievements= (IDEAS I76)\n");
    TestAchievements();
    std::printf("notices= (achievements-round.md D-4)\n");
    TestNotices();
    std::printf("--set (the launcher with no window)\n");
    TestSetLine();
    std::printf("the Jukebox's sound effects (docs/music-player.md 7)\n");
    TestCueBank();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
