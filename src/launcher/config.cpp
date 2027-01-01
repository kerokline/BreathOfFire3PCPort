#include "launcher/config.h"

#include "launcher/suites.h"
#include "common/home.h"
#include "common/minigames.h"
#include "hook/code_names.h"   // the behaviours block: the release's behaviours (docs/mods.md 11)
#include "os/env.h"
#include "os/file.h"
#include "os/process.h"
#include "os/wide_file.h"
#include "os/wide_text.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <string>
#include <vector>

namespace bof3x {
namespace {

// A part of a path as written with backslashes ("\\opt\\"), with the system's
// own separator: on Windows the text unchanged, on POSIX a slash.
std::wstring Sep(const wchar_t* part) {
    std::wstring s(part);
    for (wchar_t& c : s)
        if (c == L'\\') c = static_cast<wchar_t>(std::filesystem::path::preferred_separator);
    return s;
}

// Whether `pattern` (FindFirstFileW's: os/wide_file.h) matches a file.
bool AnyMatch(const std::wstring& pattern) { return bof3::os::AnyMatchW(pattern); }

// The cache's manifest through the one reader the DLL shares
// (common/cache_manifest.h), read again only when the file changes: the
// dialog asks for a layer many times over a manifest of some megabytes.
const CacheManifest& CachedManifest(const std::wstring& cache) {
    static std::wstring s_root;
    static std::uint64_t s_time = 0;
    static std::uint64_t s_size = ~0ull;
    static bool s_read = false;
    static CacheManifest s_man;
    std::uint64_t size = ~0ull, time = 0;
    const bool there = !cache.empty() && bof3::os::StampW(cache + Sep(L"\\manifest.toml"), &size, &time);
    if (!there) size = ~0ull, time = 0;
    if (!s_read || cache != s_root || size != s_size || time != s_time) {
        s_read = true;
        s_root = cache;
        s_size = size;
        s_time = time;
        s_man = there ? ManifestRead(cache) : CacheManifest();
    }
    return s_man;
}

// <cache>\opt\<name>\<part> holds a .DAT (exe: exe\tables.toml or exe\place.toml) - the DLL's
// own test (dat_cache::HasLayerPart), the manifest's listing included.
bool CacheHasLayerPart(const std::wstring& cache, const char* name, const wchar_t* part) {
    if (cache.empty() || !ManifestOffersLayer(CachedManifest(cache), name)) return false;
    std::wstring pattern = cache + Sep(L"\\opt\\");
    for (const char* c = name; *c; ++c) pattern += static_cast<wchar_t>(*c);
    pattern += Sep(L"\\");
    pattern += part;
    if (std::wcscmp(part, L"exe") != 0) return AnyMatch(pattern + Sep(L"\\*.DAT"));
    return AnyMatch(pattern + Sep(L"\\tables.toml")) || AnyMatch(pattern + Sep(L"\\place.toml"));
}

// DIV-0089: <cache>\<kind>\<name>\dat\ holds a .DAT - the DLL's own test
// (dat_cache::HasLayer). An opt\ layer counts only when the cache's manifest
// lists it, or the cache has no manifest (the code review of 2026-10-12: a
// build that stopped part-way left layers with no rows, which were offered and
// played unverified). `music` is the cache the music reads - BOF3X_CACHE
// whatever BOF3X_CACHE_DATA says (docs/cache-read.md 6) - where a layer's bgm
// part is asked; the other parts are asked in `cache`, empty under
// BOF3X_CACHE_DATA=0. An empty `music` is `cache`.
bool CacheHasLayer(const std::wstring& cache, const wchar_t* kind, const char* name,
                   const std::wstring& music = std::wstring()) {
    const bool opt = std::wcscmp(kind, L"opt") == 0;
    // TG (docs/launcher-suites.md 9): an optional layer of songs, sound files or
    // .data ranges - the DLL's own test (dat_cache::HasLayerPart)
    if (opt && CacheHasLayerPart(music.empty() ? cache : music, name, L"bgm")) return true;
    if (cache.empty()) return false;
    if (opt && !ManifestOffersLayer(CachedManifest(cache), name)) return false;
    std::wstring pattern = cache + Sep(L"\\") + kind + Sep(L"\\");
    for (const char* c = name; *c; ++c) pattern += static_cast<wchar_t>(*c);
    if (AnyMatch(pattern + Sep(L"\\dat\\*.DAT"))) return true;
    return opt && (CacheHasLayerPart(cache, name, L"snd") || CacheHasLayerPart(cache, name, L"exe"));
}

// Whole file as bytes, or false if it cannot be opened. Absent is not an error
// to this function's callers; they all have a defined behaviour for it.
bool ReadWhole(const std::wstring& path, std::string& out) {
    const bof3::os::InFile f = bof3::os::InOpenW(path, true);
    if (f == bof3::os::kNoInFile) return false;
    out.clear();
    char buf[4096];
    for (;;) {
        std::uint32_t got = 0;
        if (!bof3::os::InRead(f, buf, sizeof buf, &got)) {
            bof3::os::InClose(f);
            return false;
        }
        if (got == 0) break;
        out.append(buf, got);
    }
    bof3::os::InClose(f);
    return true;
}

bool WriteWhole(const std::wstring& path, const std::string& data) { return bof3::os::WriteWholeW(path, data); }

// Splits on \n and drops one trailing \r, so a CRLF file and an LF file parse
// the same. A trailing newline does not produce a final empty line - which
// matters for BOF3.CFG, where the line COUNT decides which of 0x5A9860 /
// 0x5A9880 the game runs.
std::vector<std::string> SplitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string cur;
    for (char c : text) {
        if (c == '\n') {
            if (!cur.empty() && cur.back() == '\r') cur.pop_back();
            lines.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) {
        if (cur.back() == '\r') cur.pop_back();
        lines.push_back(cur);
    }
    return lines;
}

std::string Trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t");
    return s.substr(b, e - b + 1);
}

// An environment variable's value, empty when it is not set.
std::string EnvValue(const char* name) {
    const std::uint32_t n = bof3::os::GetEnv(name, nullptr, 0);
    if (n == 0) return std::string();
    std::string v(n, '\0');
    v.resize(bof3::os::GetEnv(name, v.data(), n));
    return v;
}

// The environment's narrow and wide setters (os/process.h): the game inherits
// what is set here.
void SetEnv(const char* name, const char* value) { bof3::os::SetEnv(name, value); }
void SetEnvW(const wchar_t* name, const wchar_t* value) { bof3::os::SetEnvW(name, value); }

}  // namespace

namespace {
// bof3x.ini's lines into `cfg`: the file's reader (ConfigLoad below), and the
// presets' (an ini: switch is one line of it, so a preset's value is read as
// the ini's own line would be). An overload of ConfigLoad on the text, not a
// name of its own: tools/ledger_switches.py reads the ini keys the launcher
// takes from ConfigLoad's first definition.
void ConfigLoad(const std::string& text, Config& cfg, std::string& error) {
    // A file that names any key or pad binding replaces the whole default
    // list, so what the file says is what the game gets - not the defaults
    // with the file's lines appended.
    bool keys_seen = false, pad_seen = false;
    // The function keys: the first fkey. or fpad. line starts from the
    // defaults, as key. lines do; each line is applied over them in order.
    bool fkeys_seen = false;
    for (const std::string& raw : SplitLines(text)) {
        const std::string line = Trim(raw);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));

        if (key == "language") {
            if (ConfigLanguageKnown(value)) {
                cfg.language = value;
                cfg.language_named = true;
            } else if (const char* use = RetiredLanguageReplacement(value.c_str())) {
                // DIV-0005: retired, not mapped; the launcher stops on it.
                error = "bof3x.ini's language=" + value + " is retired; use " + use + " (DIV-0005)";
            }
        } else if (key == "ruby") {
            // the row above the text: kept as written; checked at start (ConfigRubyPlayable)
            cfg.ruby = value;
        } else if (key == "ruby_key") {
            // the study key (DIV-0155): f1..f12 or none; anything else is the default
            const std::string k = ConfigRubyKey(value);
            if (!k.empty()) cfg.ruby_key = k;
        } else if (key == "ruby_ui") {
            // whether Settings shows the Row above the text box; display only
            if (value == "0" || value == "1") {
                cfg.ruby_ui = value == "1";
                cfg.ruby_ui_named = true;
            }
        } else if (key == "second_rows") {
            // whether a build makes the second-language rows (Data, Sources); a build's, not the game's
            if (value == "0" || value == "1") {
                cfg.second_rows = value == "1";
                cfg.second_rows_named = true;
            }
        } else if (key == "opt") {
            // Kept as written, valid or not: dropping a bad value would play
            // the default layers instead, so the launcher refuses it
            // (ConfigOptValid) rather than this file guessing.
            cfg.opt = value;
        } else if (key == "psp") {  // DIV-0108: kept as written, the DLL refuses an unknown name
            cfg.psp = value;
        } else if (key == "off") {  // BOF3X_OFF: kept as written, the game refuses a name it does not read
            cfg.off = value;
        } else if (key == "on") {  // BOF3X_ON: kept as written, the game refuses a name that is no behaviour
            cfg.on = value;
        } else if (key == "solo.champion") {  // BOF3X_SOLO: kept as written, the game refuses a value that is no champion
            cfg.solo_champion = value;
        } else if (key == "mods_off") {  // the Mods tab's unticked boxes: ids, kept as written
            cfg.mods_off = value;
        } else if (key == "preset") {  // the presets: a name of kPresets, else the default
            if (const PresetInfo* p = PresetNamed(value)) {
                cfg.preset = p->id;
            } else {
                cfg.preset = Preset::kRecommended;
                std::fprintf(stderr, "bof3x-launcher: bof3x.ini's preset=%s is not recommended, shipped, repaired, "
                             "playstation or psp; the preset is recommended\n", value.c_str());
            }
        } else if (key == "cache") {  // DIV-0087: a path; the dll refuses one that is not a directory
            cfg.cache = ConfigCacheFromIni(value);   // UTF-8 (state 3); an older ini's ANSI bytes once
        } else if (key == "ffmpeg") {  // the importer's, for the PSP's music (docs/install-sources.md)
            cfg.ffmpeg = ConfigCacheFromIni(value);
        } else if (key == "music") {  // DIV-0087, DIV-0150
            if (value == "psx" || value == "psp" || value == "pc" || value == "seq" || value == "mp3" || value.empty())
                cfg.music = value;
        } else if (key == "filter") {
            if (value == "point") cfg.filter = Filter::kPoint;
            else if (value == "linear") cfg.filter = Filter::kLinear;
        } else if (key == "display") {
            if (value == "windowed") cfg.display = Display::kWindowed;
            else if (value == "fullscreen") cfg.display = Display::kFullscreen;
        } else if (key == "renderer") {
            if (value == "0") cfg.renderer = 0;
            else if (value == "1") cfg.renderer = 1;
        } else if (key == "show_launcher") {
            if (value == "0") cfg.show_launcher = false;
            else if (value == "1") cfg.show_launcher = true;
        } else if (key == "recomplauncher_window") {  // DIV-0277
            if (value == "0") cfg.recomplauncher_window = false;
            else if (value == "1") cfg.recomplauncher_window = true;
        } else if (key == "background") {
            if (value == "0") cfg.background = false;
            else if (value == "1") cfg.background = true;
        } else if (key == "screen") {
            // "crt" was our own CRT look (DIV-0037), withdrawn 2026-09-27 for
            // SatPixie; an ini that still asks for it gets the surviving CRT.
            if (value == "satpixie" || value == "crt") cfg.satpixie = true;
            else if (value == "clean") cfg.satpixie = false;
        } else if (key.compare(0, 9, "satpixie.") == 0) {
            const std::string name = key.substr(9);
            char* end = nullptr;
            const float v = std::strtof(value.c_str(), &end);
            if (end == value.c_str() || *end) continue;
            // The DLL stops the game on a value outside the preset's range
            // (src/render/satpixie.cpp, kKnobs), so a hand edit outside it is
            // dropped here like any other value this file does not know. The
            // ranges are kKnobs' own; NaN fails every comparison and is dropped too.
            auto in = [v](float lo, float hi) { return v >= lo && v <= hi; };
            auto& sp = cfg.sp;
            if (name == "acc_modulate") { if (in(0.0f, 1.0f)) sp.modulate = v; }
            else if (name == "gamma") { if (in(1.8f, 2.6f)) sp.gamma = v; }
            else if (name == "chroma_strength") { if (in(0.0f, 5.0f)) sp.chroma = v; }
            else if (name == "blur_x") { if (in(0.0f, 5.0f)) sp.blur_x = v; }
            else if (name == "blur_y") { if (in(0.0f, 5.0f)) sp.blur_y = v; }
            else if (name == "natural_vision") sp.natural = v > 0.5f;
            else if (name == "ghosting_on") sp.ghosting = v > 0.5f;
            else if (name == "chroma_on") sp.chroma_on = v > 0.5f;
            else if (name == "vignette_on") sp.vignette = v > 0.5f;
            else if (name == "vignette_aspect") sp.vignette_43 = v > 0.5f;
            else if (name == "wiggle_toggle") sp.wiggle = v > 0.5f;
            else if (name == "scanroll") sp.scanroll = v > 0.5f;
            else if (name == "overscan_crop") sp.overscan = v > 0.5f;
            else if (name == "shadow_mask") { if (in(0.0f, 2.0f)) sp.mask = static_cast<int>(v + 0.5f); }
        } else if (key == "text_speed") {
            if (value == "0") cfg.text_faster = false;
            else if (value == "1") cfg.text_faster = true;
        } else if (key == "auto_text") {
            for (int i = 0; i < 4; ++i)
                if (value == Config::kAutoTextWords[i]) {
                    cfg.auto_text = i != 0;
                    if (i != 0) cfg.auto_text_speed = i;
                }
        } else if (key == "auto_text_speed") {
            // A speed in auto_text= is the one in use, whichever line is first.
            for (int i = 1; i < 4; ++i)
                if (value == Config::kAutoTextWords[i] && !cfg.auto_text) cfg.auto_text_speed = i;
        } else if (key == "unlearned_blue") {
            if (value == "0") cfg.unlearned_blue = false;
            else if (value == "1") cfg.unlearned_blue = true;
        } else if (key == "desert_faerie") {
            if (value == "0") cfg.desert_faerie = false;
            else if (value == "1") cfg.desert_faerie = true;
#if defined(__ANDROID__)
        } else if (key == "android_bars") {  // the Android app's system bars (config.h)
            if (value == "0") cfg.android_bars = false;
            else if (value == "1") cfg.android_bars = true;
#endif
        } else if (key == "snap") {
            if (value == "0") cfg.snap = false;
            else if (value == "1") cfg.snap = true;
        } else if (key == "interp") {
            if (value == "0") cfg.interp = false;
            else if (value == "1") cfg.interp = true;
        } else if (key == "fast_transparency") {   // DIV-0279
            if (value == "0") cfg.fast_transparency = false;
            else if (value == "1") cfg.fast_transparency = true;
        } else if (key == "api") {
#if defined(__APPLE__)
            for (Api a : {Api::kD3d11, Api::kD3d12, Api::kVulkan, Api::kMetal})
#else
            for (Api a : {Api::kD3d11, Api::kD3d12, Api::kVulkan})
#endif
                if (value == ConfigApiWord(a)) cfg.api = a;
        } else if (key == "present") {   // DIV-0266
            if (value == "mailbox") cfg.present = 0;
            else if (value == "vsync") cfg.present = 1;
            else if (value == "immediate") cfg.present = 2;
        } else if (key == "wide") {
            if (value == "0") cfg.wide = 0;
            else if (value == "1") cfg.wide = 1;
            else if (value == "2") cfg.wide = 2;
            else if (value == "3") cfg.wide = 3;
        } else if (key == "cheat.exp" || key == "cheat.zenny" || key == "cheat.faerie") {
            char* end = nullptr;
            const long v = std::strtol(value.c_str(), &end, 10);
            // DIV-0045: 0..10 since 2026-10-03 (it was 0..50). A larger number,
            // as an ini saved before then may hold, is kept as written and
            // goes out as it is; the DLL clamps it to 10 and logs that
            // (src/game/cheats.cpp), and the Cheats dialog shows and saves 10.
            if (end == value.c_str() || *end || v < 0 || v > 1000000) continue;
            (key == "cheat.exp" ? cfg.cheats.exp : key == "cheat.zenny" ? cfg.cheats.zenny : cfg.cheats.faerie) = static_cast<int>(v);
        } else if (key == "cheat.steal") {
            if (value == "0") cfg.cheats.steal = false;
            else if (value == "1") cfg.cheats.steal = true;
        } else if (key == "cheat.enemy_info") {
            if (value == "0") cfg.cheats.enemy_info = false;
            else if (value == "1") cfg.cheats.enemy_info = true;
        } else if (key == "cheat.no_fail") {
            MinigamesParse(value, &cfg.cheats.no_fail);
        } else if (key == "cheat.zig") {
            if (value == "0") cfg.cheats.zig = false;
            else if (value == "1") cfg.cheats.zig = true;
        } else if (key == "cheat.tide") {
            if (value == "0") cfg.cheats.tide = false;
            else if (value == "1") cfg.cheats.tide = true;
        } else if (key == "cheat.engine") {
            if (value == "0") cfg.cheats.engine = false;
            else if (value == "1") cfg.cheats.engine = true;
        } else if (key == "cheat.no_battles") {
            if (value == "0") cfg.cheats.no_battles = false;
            else if (value == "1") cfg.cheats.no_battles = true;
        } else if (key == "cheat.keep_items") {
            if (value == "0") cfg.cheats.keep_items = false;
            else if (value == "1") cfg.cheats.keep_items = true;
        } else if (key == "cheat.masters") {
            if (value == "0") cfg.cheats.masters = false;
            else if (value == "1") cfg.cheats.masters = true;
        } else if (key == "cheat.keep_hp") {
            if (value == "0") cfg.cheats.keep_hp = false;
            else if (value == "1") cfg.cheats.keep_hp = true;
        } else if (key == "cheat.keep_ap") {
            if (value == "0") cfg.cheats.keep_ap = false;
            else if (value == "1") cfg.cheats.keep_ap = true;
        } else if (key == "cheat.learn") {
            if (value == "0") cfg.cheats.learn = false;
            else if (value == "1") cfg.cheats.learn = true;
        } else if (key == "achievements") {  // IDEAS I76: a word of kAchievementsWords, else none
            cfg.achievements_chosen = true;   // the owner's call 1 of 2026-12-09: a key is a choice, a bad word too
            bool known = false;
            for (std::size_t i = 0; i < std::size(kAchievementsWords); ++i)
                if (value == kAchievementsWords[i]) {
                    cfg.achievements = static_cast<Achievements>(i);
                    known = true;
                }
            if (!known) {
                cfg.achievements = Achievements::kNone;
                std::fprintf(stderr, "bof3x-launcher: bof3x.ini's achievements=%s is not none, retroachievements, "
                             "recomp or both; achievements are off\n", value.c_str());
            }
        } else if (key == "ranked") {  // the owner's call 2 of 2026-12-09
            if (value == "0") cfg.ranked = false;
            else if (value == "1") cfg.ranked = true;
        } else if (key == "notices") {  // achievements-round.md D-4: a word of kNoticePlaceWords
            if (!NoticePlaceOf(value, &cfg.notices))
                std::fprintf(stderr, "bof3x-launcher: bof3x.ini's notices=%s is not bottom-left, bottom-right, top-left, "
                             "top-right or off; the notices are bottom-left\n", value.c_str());
        } else if (key.compare(0, 4, "key.") == 0) {
            if (!keys_seen) cfg.bindings.keys.clear();
            keys_seen = true;
            input::ParseKeys(key.substr(4) + "=" + value, ',', cfg.bindings.keys);
            input::DropFixedKeys(cfg.bindings.keys);   // an ini from before Escape was always the pause
        } else if (key.compare(0, 5, "fkey.") == 0 || key.compare(0, 5, "fpad.") == 0) {
            if (!fkeys_seen) cfg.fkeys = input::FnBindings::Defaults();
            fkeys_seen = true;
            cfg.fkeys_named = true;
            std::vector<std::string> problems;
            input::FnParse(key + "=" + value, '\n', cfg.fkeys, &problems);
            for (const std::string& p : problems)
                std::fprintf(stderr, "bof3x-launcher: bof3x.ini's function key line %s; the line is left out\n", p.c_str());
        } else if (key.compare(0, 4, "pad.") == 0) {
            if (!pad_seen) cfg.bindings.pad.clear();
            pad_seen = true;
            input::ParsePad(key.substr(4) + "=" + value, ',', cfg.bindings.pad, cfg.bindings.layout);
        } else if (key == "scale") {
            // D395: 2..8 is named (BOF3X_SCALE sent, 2 too); empty follows the display
            if (value.size() == 1 && value[0] >= '2' && value[0] <= '8') {
                cfg.scale = value[0] - '0';
                cfg.scale_named = true;
            } else if (value.empty()) {
                cfg.scale = 2;
                cfg.scale_named = false;
            }
        }
        // An unknown key is left alone rather than rejected: a newer build's
        // file must not stop an older launcher.
    }
}
}  // namespace

bool ConfigLoad(const std::wstring& path, Config& cfg, std::string& error) {
    error.clear();
    std::string text;
    if (!ReadWhole(path, text)) return false;
    ConfigLoad(text, cfg, error);
    return true;
}

bool ConfigSave(const std::wstring& path, const Config& cfg) { return WriteWhole(path, ConfigText(cfg)); }

bool ConfigSetLine(Config& cfg, const std::string& key_in, const std::string& value_in, std::string& why) {
    const std::string key = Trim(key_in), value = Trim(value_in);
    const std::string line = key + "=" + value;
    const std::vector<std::string> lines = SplitLines(ConfigText(cfg));
    // A key of the file: one it writes, or one it writes only once it is
    // chosen (language=, achievements=, second_rows=, the function keys) or
    // only when it differs from the defaults (the keys, the pad).
    bool known = key == "language" || key == "achievements" || key == "second_rows";
    for (const char* family : {"key.", "pad.", "fkey.", "fpad."})
        known = known || (key.size() > std::strlen(family) && key.compare(0, std::strlen(family), family) == 0);
    for (const std::string& l : lines) known = known || (!l.empty() && l[0] != '#' && l.compare(0, key.size() + 1, key + "=") == 0);
    if (key.empty() || key.find_first_of("=#;[ \t") != std::string::npos || !known) {
        why = "bof3x.ini has no setting " + key + ". Use --list to see the settings.";
        return false;
    }
    std::string text;
    bool put = false;
    for (const std::string& l : lines) {
        if (!put && l.compare(0, key.size() + 1, key + "=") == 0) {
            text += line + "\r\n";
            put = true;
        } else {
            text += l + "\r\n";
        }
    }
    if (!put) text += line + "\r\n";
    Config next;
    std::string error;
    ConfigLoad(text, next, error);
    if (!error.empty()) {
        why = error;
        return false;
    }
    for (const std::string& l : SplitLines(ConfigText(next)))
        if (l == line) {
            cfg = next;
            return true;
        }
    why = "The setting " + key + " does not take the value \"" + value + "\". Use --list to see the settings.";
    return false;
}

std::string ConfigText(const Config& cfg) {
    std::string out;
    out += "# bof3x-launcher settings.\r\n";
    out += "# Rewritten whenever the launcher's dialog is used; hand-editing works too.\r\n";
    out += "# Run bof3x-launcher --config to reopen the dialog after hiding it.\r\n";
    out += "\r\n[bof3x]\r\n";
    out += "# original | en-US | en-150 | fr-FR | de-DE | ja-JP   (a tag needs tools/loc_build.py to have built it)\r\n";
    // Only a language someone chose (the ini or the dialog, DIV-0102): the
    // Sources page saves before any is chosen, and a written default
    // "original" would then be refused on the disc-only install it builds.
    if (cfg.language_named || cfg.language != kLanguageOriginal)
        out += std::string("language=") + cfg.language + "\r\n";
    else
        out += "# language= not chosen yet: the default (the port's text, else the first language the install holds)\r\n";
    out += "# the row above the text (docs/mods.md): empty none | a reading-row mod's id (furigana) | another\r\n";
    out += "# held language's tag (en-US): the layer ruby-<this>-<language>, added to the layers when built\r\n";
    out += "ruby=" + cfg.ruby + "\r\n";
    out += "# the key that hides and shows the row above the text in play (DIV-0155): f1..f12, or none to\r\n";
    out += "# leave every key free; f4 by default\r\n";
    out += "ruby_key=" + cfg.ruby_key + "\r\n";
    out += "# 1: Settings shows the Row above the text box (Mods, Extra; turned on when a reading-row mod is\r\n";
    out += "# added). Display only: ruby= above is given to the game either way\r\n";
    out += std::string("ruby_ui=") + (cfg.ruby_ui ? "1" : "0") + "\r\n";
    out += "# 1: a build of the install (Data, Sources) also makes the second-language rows, every pair of the text\r\n";
    out += "# languages held - the build takes longer (DIV-0156) | 0: it does not, and the Row above the text offers\r\n";
    out += "# only furigana and the mods\r\n";
    // Only a choice is written: with none, the start turns it on when the
    // install already holds the rows (ConfigSecondRowsDefault), so a save that
    // did not ask (--set) does not fix it to 0.
    if (cfg.second_rows_named)
        out += std::string("second_rows=") + (cfg.second_rows ? "1" : "0") + "\r\n";
    else
        out += "# second_rows= not chosen yet: the default (1 when the install holds the rows, else 0)\r\n";
    out += "# 1: Msg Speed's Med. plays at Fast and Fast prints each page at once (DIV-0158, Mods, Extras)\r\n";
    out += "# | 0 the original's three speeds\r\n";
    out += std::string("text_speed=") + (cfg.text_faster ? "1" : "0") + "\r\n";
    out += "# a text box goes on without a button (DIV-0265, Mods, Extras): off | slow | medium | fast, which wait\r\n";
    out += "# slow waits 32 frames (30 a second) at each prompt, medium 16, fast does not wait; a choice always waits for the player\r\n";
    out += std::string("auto_text=") + Config::kAutoTextWords[cfg.auto_text ? cfg.auto_text_speed : 0] + "\r\n";
    out += "# the speed that the function key turns it on at when auto_text=off: slow | medium | fast\r\n";
    out += std::string("auto_text_speed=") + Config::kAutoTextWords[cfg.auto_text_speed] + "\r\n";
    out += "# 1: in battle, an enemy's skill the party can learn and does not know has its name in blue\r\n";
    out += "# (DIV-0179, Mods, Extras) | 0 white, the original's\r\n";
    out += std::string("unlearned_blue=") + (cfg.unlearned_blue ? "1" : "0") + "\r\n";
    out += "# 1: a second faerie village entrance on the desert map, near Caer Xhan (DIV-0204, Game Options, Cheats)\r\n";
    out += "# | 0 the original's map: the one entrance on the Rhapala map\r\n";
    out += std::string("desert_faerie=") + (cfg.desert_faerie ? "1" : "0") + "\r\n";
#if defined(__ANDROID__)
    // The comment is the app's settings screen's too (android/app Bof3xSettings.COMMENT).
    out += "# Android: 1 shows the status bar and the navigation bar, and the game fits between them; 0 hides them (the default)\r\n";
    out += std::string("android_bars=") + (cfg.android_bars ? "1" : "0") + "\r\n";
#endif
    out += "# optional layers, comma-separated, in the order they land (DIV-0086, docs/opt-layers.md): psp-art,\r\n";
    out += "# psp-tiles, psp-maps, psp-names-en-150, psp-names-ja-JP, area4-walls (DIV-0080, from a Western PSX disc);\r\n";
    out += "# tools/importer.py install puts them in the game's DAT folder. Empty: area4-walls when installed;\r\n";
    out += "# none: no layer. The dialog's three suites (graphics, audio, data: recipes/suites.toml) write their\r\n";
    out += "# layers here; a suite is its layers, so this line is the whole record of them\r\n";
    out += "opt=" + cfg.opt + "\r\n";
    out += "# the PSP's battle rules (DIV-0108, docs/psp-battle-changes.md): duel-loss, myria-item, or none;\r\n";
    out += "# empty: on when the cache's base is the PSP's, else off. The data suite writes them here\r\n";
    out += "psp=" + cfg.psp + "\r\n";
    out += "# the changes to turn off: code names from the ledger's Switch: lines, comma-separated (BOF3X_OFF,\r\n";
    out += "# docs/launcher-settings.md). * turns off all code names. -name keeps that change on. Empty: none.\r\n";
    out += "# If a name is not a code name, the game stops and shows a message\r\n";
    out += "off=" + cfg.off + "\r\n";
    out += "# the behaviors to turn on: names, comma-separated (BOF3X_ON, docs/mods.md 11). A mod that is on\r\n";
    out += "# adds the behaviors it needs. A name that off= also gives stays off. Empty: only the mods' behaviors.\r\n";
    out += "# If a name is not a behavior of this release, the game stops and shows a message\r\n";
    out += "on=" + cfg.on + "\r\n";
    out += "# the solo character's champion (Game Options, Game Modes; docs/solo-character-round.md):\r\n";
    out += "# ryu | nina | garr | rei | momo | peco, or empty for none. The game gets it (BOF3X_SOLO) only\r\n";
    out += "# while on= turns on SoloCharacter. A save keeps the champion that the game wrote into it first\r\n";
    out += "solo.champion=" + cfg.solo_champion + "\r\n";
    out += "# the installed mods to keep off: their ids, comma-separated (the check boxes on the Mods tab,\r\n";
    out += "# docs/mods.md). A table-edit or disc-patch mod is on unless it is named here. Empty: none off\r\n";
    out += "mods_off=" + cfg.mods_off + "\r\n";
    out += "# the preset (docs/launcher-settings.md): recommended (the default, this project's changes) | shipped\r\n";
    out += "# (the PC version as it was released) | repaired (only the repairs of defects) | playstation (as the\r\n";
    out += "# PlayStation version) | psp (as the PSP version). It turns off changes when the game starts; psp\r\n";
    out += "# also sets the wide picture, the three suites and the music then. It does not change this file\r\n";
    out += std::string("preset=") + PresetOf(cfg.preset).name + "\r\n";
    out += "# the importer's cache folder; its base\\bgm songs play through the sequencer (DIV-0087, docs/music-seq-engine.md)\r\n";
    out += "cache=" + cfg.cache + "\r\n";
    out += "# ffmpeg.exe for the importer (the PSP's music); empty: BOF3X_FFMPEG or PATH (docs/install-sources.md)\r\n";
    out += "ffmpeg=" + cfg.ffmpeg + "\r\n";
    out += "# seq (the cache's song where it has one, the default) | mp3 (the PC's files always)\r\n";
    out += "music=" + cfg.music + "\r\n";
    out += "# linear (the port's own) | point (DIV-0012)\r\n";
    out += std::string("filter=") + (cfg.filter == Filter::kPoint ? "point" : "linear") + "\r\n";
    out += "# clean | satpixie (the SatPixie CRT, DIV-0043)\r\n";
    out += std::string("screen=") + (cfg.satpixie ? "satpixie" : "clean") + "\r\n";
    out += "# the SatPixie look's parameters, the preset's names (BOF3X_SATPIXIE)\r\n";
    out += SatpixieLine(cfg.sp, "satpixie.", "\r\n");
    out += "# fullscreen (a borderless window, DIV-0032) | windowed   -> line 1 of the game's BOF3.CFG\r\n";
    out += std::string("display=") + (cfg.display == Display::kWindowed ? "windowed" : "fullscreen") +
           "\r\n";
    out += "# 1 the picture at whole multiples of its size (DIV-0042) | 0 stretched to the window's height\r\n";
    out += std::string("snap=") + (cfg.snap ? "1" : "0") + "\r\n";
    out += "# 1: smooth motion, a frame between each two of the game's frames (DIV-0230, experimental)\r\n";
    out += "# | 0 the game's frames only, the original's\r\n";
    out += std::string("interp=") + (cfg.interp ? "1" : "0") + "\r\n";
    out += "# 1: transparent effects with less work for the graphics chip; some colors can change by a very small\r\n";
    out += "# amount (DIV-0279; not with d3d11, which does not need it) | 0 the exact colors\r\n";
    out += std::string("fast_transparency=") + (cfg.fast_transparency ? "1" : "0") + "\r\n";
#if defined(__APPLE__)
    out += "# the graphics API: metal, the one API on a Mac. A d3d11, d3d12 or vulkan from another system\r\n";
    out += "# is not used: the game starts with metal\r\n";
#else
    out += "# the graphics API: d3d11 (the default) | d3d12 (Windows) | vulkan. When the computer cannot start\r\n";
    out += "# the API, the game starts with the first of d3d11, d3d12 and vulkan that it can start\r\n";
#endif
    out += std::string("api=") + ConfigApiWord(cfg.api) + "\r\n";
    out += "# 2..8: the first window's size, 320 x 240 times this, until the game saves its own (bof3x.window).\r\n";
    out += "# Empty: the size follows the display's scale (2 at 100 %, 3 at 150 %, 4 at 200 %)\r\n";
    out += "scale=" + (cfg.scale_named ? std::to_string(cfg.scale) : std::string()) + "\r\n";
    out += "# 1 the 16:9 picture, 426 x 240 | 2 the 21:9 picture, 560 x 240 | 3 the 16:10 picture, 384 x 240\r\n";
    out += "# (DIV-0041) | 0 the original's 320 x 240\r\n";
    out += "wide=" + std::to_string(cfg.wide) + "\r\n";
    out += "# mailbox (the newest frame at each refresh; vsync where the window has no mailbox) | vsync |\r\n";
    out += "# immediate (no wait for the refresh: the picture can tear) (DIV-0266)\r\n";
    out += std::string("present=") + (cfg.present == 2 ? "immediate" : cfg.present == 1 ? "vsync" : "mailbox") + "\r\n";
    out += "# 1 keeps the game running while its window is not in front (DIV-0033) | 0 the original's freeze\r\n";
    out += std::string("background=") + (cfg.background ? "1" : "0") + "\r\n";
    out += "# 1 (shipped default) | 0 -> line 2 of the game's BOF3.CFG\r\n";
    out += std::string("renderer=") + (cfg.renderer ? "1" : "0") + "\r\n";
    out += "# cheats (docs/cheats.md): EXP and zenny won in battle times 0..10, 1 the original's (DIV-0045);\r\n";
    out += "# steal 1 makes Pilfer and Steal take an item whenever the enemy carries one (DIV-0046);\r\n";
    out += "# enemy_info 1 shows every enemy's HP gauge and Identify stats, bosses too (DIV-0187);\r\n";
    out += "# no_fail: the minigames that always end in a win, with the best prize, from rope,valve,chop,well,shisu;\r\n";
    out += "# 1 is all of them, 0 is none (DIV-0188);\r\n";
    out += "# zig 1: Zig has 1 HP, attack, defense and agility when Beyd fights him (DIV-0267);\r\n";
    out += "# tide 1: the race against the tides has no time limit (DIV-0268);\r\n";
    out += "# engine 1: the ship's engine never overheats (DIV-0269);\r\n";
    out += "# no_battles 1: no random battle starts (DIV-0270);\r\n";
    out += "# keep_items 1: an item that you use is not taken (DIV-0271);\r\n";
    out += "# masters 1: a master asks for no levels: one skill at each talk (DIV-0272);\r\n";
    out += "# keep_hp 1: the party loses no HP in battle, but in the two fights the story loses (DIV-0273);\r\n";
    out += "# keep_ap 1: the party's abilities cost no AP (DIV-0274);\r\n";
    out += "# learn 1: a member that watches an enemy always learns the skill the enemy uses (DIV-0226);\r\n";
    out += "# faerie 0..10: the faerie village counts each battle that many times, 1 the original's, 0 stops it (DIV-0243)\r\n";
    out += "cheat.exp=" + std::to_string(cfg.cheats.exp) + "\r\n";
    out += "cheat.zenny=" + std::to_string(cfg.cheats.zenny) + "\r\n";
    out += std::string("cheat.steal=") + (cfg.cheats.steal ? "1" : "0") + "\r\n";
    out += std::string("cheat.enemy_info=") + (cfg.cheats.enemy_info ? "1" : "0") + "\r\n";
    out += "cheat.no_fail=" + MinigamesText(cfg.cheats.no_fail) + "\r\n";
    out += std::string("cheat.zig=") + (cfg.cheats.zig ? "1" : "0") + "\r\n";
    out += std::string("cheat.tide=") + (cfg.cheats.tide ? "1" : "0") + "\r\n";
    out += std::string("cheat.engine=") + (cfg.cheats.engine ? "1" : "0") + "\r\n";
    out += std::string("cheat.no_battles=") + (cfg.cheats.no_battles ? "1" : "0") + "\r\n";
    out += std::string("cheat.keep_items=") + (cfg.cheats.keep_items ? "1" : "0") + "\r\n";
    out += std::string("cheat.masters=") + (cfg.cheats.masters ? "1" : "0") + "\r\n";
    out += std::string("cheat.keep_hp=") + (cfg.cheats.keep_hp ? "1" : "0") + "\r\n";
    out += std::string("cheat.keep_ap=") + (cfg.cheats.keep_ap ? "1" : "0") + "\r\n";
    out += std::string("cheat.learn=") + (cfg.cheats.learn ? "1" : "0") + "\r\n";
    out += "cheat.faerie=" + std::to_string(cfg.cheats.faerie) + "\r\n";
    out += "# achievements (Game Options, Achievements; IDEAS I76): none | retroachievements (the PlayStation set,\r\n";
    out += "# casual mode, with your RetroAchievements account; needs the USA PlayStation disc among the sources) |\r\n";
    out += "# recomp (Recomp Achievements; start the game from RecompLauncher) | both (the two at the same time;\r\n";
    out += "# if one cannot be used, the other alone). Sign in to RetroAchievements on the Achievements page:\r\n";
    out += "# the password is not kept\r\n";
    // The owner's call 1 of 2026-12-09: only a choice is written, so that a
    // start outside RecompLauncher does not fix the default to none.
    if (cfg.achievements_chosen)
        out += std::string("achievements=") + kAchievementsWords[static_cast<int>(cfg.achievements)] + "\r\n";
    else
        out += "# achievements= not chosen yet: the default (recomp when RecompLauncher starts the launcher, else none)\r\n";
    out += "# ranked (Game Options, Achievements, Protect ranked play): 1 turns off all cheats, unlearned_blue,\r\n";
    out += "# desert_faerie, each mod that changes more than text (their lines stay as they are) and quickloads, only\r\n";
    out += "# while achievements is recomp or both and Recomp Achievements can be used | 0: a new game is ranked until\r\n";
    out += "# one of them is used\r\n";
    out += std::string("ranked=") + (cfg.ranked ? "1" : "0") + "\r\n";
    out += "# notices (Game Options, Achievements, Configure..., Show notices): where the game shows a notice during play (an\r\n";
    out += "# unlock, a message from RetroAchievements): bottom-left | bottom-right | top-left | top-right | off\r\n";
    out += "# (no notice and no sound)\r\n";
    out += std::string("notices=") + kNoticePlaceWords[static_cast<int>(cfg.notices)] + "\r\n";
    out += "# the keyboard: key.KEY=action (docs/controls.md; actions up down left right cross circle square\r\n";
    out += "# triangle l1 l2 r1 r2 start select, joined with +); at most 32 lines. Replaces the game's own table\r\n";
    out += "# (BOF3.CFG lines 3+) when it differs from the default, which is that table. The Esc key is not a\r\n";
    out += "# button: it always pauses the game, as the pause key below does.\r\n";
    out += input::FormatKeys(cfg.bindings.keys, "key.", "\r\n");
    out += "# the pad: pad.INPUT=action, inputs south east west north lb rb lt rt start back guide ls rs\r\n";
    out += "# dpad_up/down/left/right ls_up/down/left/right rs_up/down/left/right; pad.layout positional |\r\n";
    out += "# nintendo (the face pairs swapped) | auto (the pad's own labels)\r\n";
    out += input::FormatPad(cfg.bindings.pad, cfg.bindings.layout, "pad.", "\r\n");
    out += "# the function keys (docs/controls.md 7; the Controls tab's Function keys page): fkey.ACTION=KEY\r\n";
    out += "# (a key name as for key. lines, or none) and fpad.ACTION=INPUT (a pad input as for pad. lines, or\r\n";
    out += "# none); actions speed auto_text reading_rows quick_menu quicksave quickload window pause picture\r\n";
    out += "# save_write, and the triggered cheats cheat_refill (the party's HP and AP) cheat_fish (the fish on the\r\n";
    out += "# line is caught), none unless you set them (Game Options, Cheats, Triggered cheats; DIV-0275)\r\n";
    if (cfg.fkeys_named)
        out += input::FnFormat(cfg.fkeys, "\r\n");
    else
        out += "# none yet: the defaults F1 F2 F4 F5 F6 F7 F8 F9 F11 F12, no pad input, and ruby_key= above\r\n";
    out += "# 0 hides this launcher's dialog and starts the game straight away\r\n";
    out += std::string("show_launcher=") + (cfg.show_launcher ? "1" : "0") + "\r\n";
    out += "# the same when RecompLauncher starts the launcher: 1 shows the dialog first (its Settings window row)\r\n";
    out += std::string("recomplauncher_window=") + (cfg.recomplauncher_window ? "1" : "0") + "\r\n";
    return out;
}

std::string SatpixieLine(const Config::Satpixie& sp, const char* prefix, const char* sep) {
    char buf[64];
    std::string out;
    auto num = [&](const char* name, float v) {
        snprintf(buf, sizeof buf, "%s%s=%g%s", prefix, name, static_cast<double>(v), sep);
        out += buf;
    };
    num("acc_modulate", sp.modulate);
    num("gamma", sp.gamma);
    num("chroma_strength", sp.chroma);
    num("blur_x", sp.blur_x);
    num("blur_y", sp.blur_y);
    num("natural_vision", sp.natural ? 1.0f : 0.0f);
    num("ghosting_on", sp.ghosting ? 1.0f : 0.0f);
    num("chroma_on", sp.chroma_on ? 1.0f : 0.0f);
    num("vignette_on", sp.vignette ? 1.0f : 0.0f);
    num("vignette_aspect", sp.vignette_43 ? 1.0f : 0.0f);
    num("wiggle_toggle", sp.wiggle ? 1.0f : 0.0f);
    num("scanroll", sp.scanroll ? 1.0f : 0.0f);
    num("overscan_crop", sp.overscan ? 1.0f : 0.0f);
    num("shadow_mask", static_cast<float>(sp.mask));
    return out;
}

const char* ConfigApiWord(Api api) {
#if defined(__APPLE__)
    if (api == Api::kMetal) return "metal";
#endif
    return api == Api::kD3d12 ? "d3d12" : api == Api::kVulkan ? "vulkan" : "d3d11";
}

const char* ConfigApiLabel(Api api) {
#if defined(__APPLE__)
    if (api == Api::kMetal) return "Metal";
#endif
    return api == Api::kD3d12 ? "Direct3D 12" : api == Api::kVulkan ? "Vulkan" : "Direct3D 11";
}

namespace {
std::string (*g_api_why_not)(Api) = nullptr;
}

void ConfigSetApiCheck(std::string (*why_not)(Api)) { g_api_why_not = why_not; }

Api ConfigApiDefault() {
#if defined(__APPLE__)
    return Api::kMetal;   // a Mac's one API (config.h)
#else
    if (!g_api_why_not) return Api::kD3d11;
    for (Api a : {Api::kD3d11, Api::kD3d12, Api::kVulkan})
        if (g_api_why_not(a).empty()) return a;
#if BOF3X_D3D11
    return Api::kD3d11;   // none can start: the game's own message names the cause
#else
    return Api::kVulkan;  // none can start, and this build has no Direct3D 11: the game's SDL GPU stop names the cause
#endif
#endif
}

Api ConfigApiPlayed(const Config& cfg, std::string* why) {
    if (!g_api_why_not) return cfg.api;
    const std::string reason = g_api_why_not(cfg.api);
    if (reason.empty()) return cfg.api;
    if (why) *why = reason;
    return ConfigApiDefault();
}

void ConfigApplyEnvironment(const std::wstring& game_dir, const Config& cfg, bool hosted) {
    wchar_t existing[64];
    // DIV-0089: where the DLL will find layers besides DAT\ (before BOF3X_CACHE
    // is set below; the environment's wins over the ini's, as there), and
    // where the music finds a layer's songs (under BOF3X_CACHE_DATA=0 too).
    const std::wstring cache = ConfigCacheDataRoot(cfg), music = ConfigCacheRoot(cfg);

    // Only a language whose overlay is in DAT\ - the dialog offers no other,
    // but a hand-edited or carried-over bof3x.ini can name one never built,
    // and the dll would then lay the shipped text out for an overlay that is
    // not there (the Latin layouts of DIV-0058..0061 over the Chinese).
    if (bof3::os::GetEnvW(L"BOF3X_LANG", existing, 64) == 0 &&
        cfg.language != kLanguageOriginal) {
        const std::vector<std::string> built = ConfigLanguagesAvailable(game_dir, cache);
        if (std::find(built.begin(), built.end(), cfg.language) != built.end())
            SetEnv("BOF3X_LANG", cfg.language.c_str());
        else
            std::fprintf(stderr, "bof3x-launcher: bof3x.ini asks for language %s, but DAT\\%s.* is not there; "
                         "playing the original text\n", cfg.language.c_str(), cfg.language.c_str());
    }

    // IDEAS I76: achievements=recomp goes to the game as BOF3X_ACHIEVEMENTS=recomp
    // only when the choice can be used (ConfigAchievementsState: RecompLauncher
    // started the launcher, so RL_SESSION reaches the game with the rest of this
    // environment); otherwise a stderr line and nothing. The library makes every
    // call in the game, none here (docs/retroachievements-feasibility.md 5a).
    // An environment's BOF3X_ACHIEVEMENTS wins, as for every key. The setting
    // is the one in use (ConfigAchievementsEffective, the owner's call 1 of
    // 2026-12-09): with no achievements= line, recomp under RecompLauncher.
    // both (the owner, 2026-12-22): each service stands on its own, so the one
    // that cannot be used is said and left out, and the other goes alone.
    const bool recomp_session = bof3::os::GetEnvW(L"RL_SESSION", nullptr, 0) > 0;
    const Achievements achievements = ConfigAchievementsEffective(cfg, recomp_session);
    const bool achievements_env = bof3::os::GetEnvW(L"BOF3X_ACHIEVEMENTS", nullptr, 0) > 0;
    if (!achievements_env && achievements != Achievements::kNone) {
        const AchievementsState s = ConfigAchievementsState(cfg);
        const char* const word = kAchievementsWords[static_cast<int>(achievements)];
        const auto not_given = [&](const char* service, const std::wstring& why) {
            std::fprintf(stderr, "bof3x-launcher: bof3x.ini's achievements=%s: %s is not given to the game: %s\n", word,
                         service, ConfigToUtf8(why).c_str());
        };
        std::string disc;   // RetroAchievements' hash of the player's own US disc
        if (AchievementsHaveRetro(achievements)) {
            std::wstring why = s.retro_why;
            if (s.retro_enabled) disc = ConfigRetroHash(cfg, &why);
            if (disc.empty()) not_given("RetroAchievements", why);
        }
        const bool recomp = AchievementsHaveRecomp(achievements) && s.recomp_enabled;
        if (AchievementsHaveRecomp(achievements) && !recomp) not_given("Recomp Achievements", s.recomp_why);
        const Achievements given = AchievementsOf(!disc.empty(), recomp);
        if (given != Achievements::kNone) SetEnv("BOF3X_ACHIEVEMENTS", kAchievementsWords[static_cast<int>(given)]);
        if (!disc.empty()) {
            // RetroAchievements: the game's library names the game by the
            // hash of the player's own disc, worked out at setup, and keeps
            // the sign-in in the home (never in the game folder, which
            // RecompLauncher's cloud copies). An environment's own
            // BOF3X_RA_HASH, BOF3X_RA_DISC or BOF3X_RA_DIR wins.
            if (bof3::os::GetEnvW(L"BOF3X_RA_HASH", nullptr, 0) == 0 && bof3::os::GetEnvW(L"BOF3X_RA_DISC", nullptr, 0) == 0)
                SetEnv("BOF3X_RA_HASH", disc.c_str());
            if (bof3::os::GetEnvW(L"BOF3X_RA_DIR", nullptr, 0) == 0) SetEnvW(L"BOF3X_RA_DIR", HomeDir().c_str());
        }
    }
    // The owner's calls 2 and 3 of 2026-12-09: ranked=1 goes to the game as
    // BOF3X_RANKED=1, and holds back every cheat below, only while the
    // launcher's own setting hands the game Recomp Achievements
    // (ConfigRankedUsable) and the environment does not name other
    // achievements. An environment's BOF3X_RANKED wins, as for every key.
    bool ranked = false;
    if (cfg.ranked) {
        char env_ach[32];
        const std::uint32_t n = bof3::os::GetEnv("BOF3X_ACHIEVEMENTS", env_ach, sizeof env_ach);
        const bool env_recomp = !achievements_env || (n > 0 && n < sizeof env_ach && (std::string(env_ach) == "recomp" || std::string(env_ach) == "both"));
        ranked = ConfigRankedUsable(cfg, recomp_session) && env_recomp;
        if (!ranked)
            std::fprintf(stderr, "bof3x-launcher: bof3x.ini's ranked=1 is not given to the game: Protect ranked play needs Recomp "
                         "Achievements; the cheats, the mods and the extras are given as bof3x.ini has them\n");
        else if (bof3::os::GetEnvW(L"BOF3X_RANKED", nullptr, 0) == 0)
            SetEnv("BOF3X_RANKED", "1");
    }

    // DIV-0086: the layers installed and, for a text layer, of the language
    // played - the one the game is given now, not the ini's: the step above
    // can leave BOF3X_LANG unset, and the environment may already say
    // `original` or another tag, and the DLL refuses a text layer of any
    // other language at start-up. An empty opt= means the default layers
    // installed (kOptDefault, DIV-0080's walls), opt=none none.
    // The row above the text (docs/mods.md 5): ruby= is one more layer, after
    // the ini's, when it is built for the language played.
    std::vector<ModAsk> asks;   // the mods whose layers are offered, with the behaviours they need
    std::string handed;         // the BOF3X_OPT the game is given (empty when the environment had one)
    if (bof3::os::GetEnvW(L"BOF3X_OPT", existing, 64) == 0) {
        char played[8];  // as the DLL reads it (dat_load.cpp g_lang): longer is none
        const std::uint32_t n = bof3::os::GetEnv("BOF3X_LANG", played, sizeof played);
        const std::string language = (n == 0 || n >= sizeof played) ? std::string() : std::string(played, n);
        std::string wanted = ConfigOptWanted(game_dir, cfg.opt, cache);
        const std::string ruby = ConfigRubyPlayable(game_dir, cfg.ruby, language, cache, music);
        if (!ruby.empty()) {
            size_t count = wanted.empty() ? 0 : 1, at = 0;
            bool listed = false;
            while (at <= wanted.size() && !wanted.empty()) {
                const size_t end = std::min(wanted.find(',', at), wanted.size());
                listed = listed || wanted.compare(at, end - at, ruby) == 0;
                if (end == wanted.size()) break;
                ++count;
                at = end + 1;
            }
            if (listed) {
                // opt= names it already: once is enough
            } else if (count >= 16) {   // dat_load.cpp kOptMax
                std::fprintf(stderr, "bof3x-launcher: opt= already names 16 layers, the most the game takes; the row "
                             "above the text (%s) is left off\n", ruby.c_str());
            } else {
                wanted += (wanted.empty() ? "" : ",") + ruby;
            }
        }
        // DIVERGENCE DIV-0213: the table-edit mods (docs/image-layer-round.md 4),
        // after every other layer and in the Mods tab's order, so that the
        // later mod wins a cell two of them set. opt=none is no layer at all,
        // a mod's tables too.
        // Ranked (above; the owner's call of 2026-12-09, DIV-0255): only a mod
        // that is text and nothing else. mods_off= stays as it is.
        if (cfg.opt != "none")
            wanted = ConfigModLayers(HomeDir(), cache, wanted, language, cfg.mods_off, &asks, nullptr, ranked);
        if (!wanted.empty()) {
            std::string playable = ConfigOptPlayable(game_dir, wanted, language, cache, music);
            if (hosted) {
                // The hosted build refuses a layer with an exe part at
                // start (dat_load.cpp ReadOptLayers); the launcher knows it is
                // starting it, so such a layer - the data suite's PSP side
                // names one - is left out here rather than stopping every
                // shadow test and A/B run on an ini that chose that suite.
                std::vector<std::string> dropped;
                playable = ConfigOptHosted(playable, cache, dropped);
                playable = ConfigModHosted(playable, dropped);   // a disc-patch mod's text goes with its tables
                std::string names;
                for (const std::string& d : dropped) names += (names.empty() ? "" : ", ") + d;
                if (!dropped.empty())
                    std::fprintf(stderr, "bof3x-launcher: the hosted build runs Capcom's .data as loaded, so it cannot "
                                 "take %s (an exe part: .data ranges only bof3x.exe lays); left out of BOF3X_OPT "
                                 "for this run\n", names.c_str());
            }
            handed = playable;
            if (!playable.empty()) SetEnv("BOF3X_OPT", playable.c_str());
        }
    }

    else if (!cfg.ruby.empty()) {
        std::fprintf(stderr, "bof3x-launcher: BOF3X_OPT is set in the environment, so bof3x.ini's ruby=%s is not "
                     "added to it\n", cfg.ruby.c_str());
    }

    // DIV-0155: the reading row's study key, as the ini has it (f4 unless it
    // says otherwise); the DLL reads it whether or not a reading-row layer is
    // played, and an environment's value wins, as for the others.
    if (bof3::os::GetEnvW(L"BOF3X_RUBY_KEY", existing, 64) == 0)
        SetEnv("BOF3X_RUBY_KEY", cfg.ruby_key.c_str());

    // DIV-0108: the PSP's battle rules as the ini lists them; empty leaves
    // the DLL its default (the cache's base_policy). The DLL checks the names.
    if (bof3::os::GetEnvW(L"BOF3X_PSP", existing, 64) == 0 && !cfg.psp.empty())
        SetEnv("BOF3X_PSP", cfg.psp.c_str());

    // The player's switch: the ini's off= as BOF3X_OFF, for both hosts (the
    // game checks the names: detour.cpp InjectReport). An environment's
    // BOF3X_OFF wins, as for the others; empty sends nothing.
    if (bof3::os::GetEnvW(L"BOF3X_OFF", nullptr, 0) == 0 && !cfg.off.empty())
        SetEnv("BOF3X_OFF", cfg.off.c_str());

    // DIV-0157 as amended 2026-11-12 (docs/mods.md 11): the behaviours on -
    // the ini's on=, then the needs of each mod whose layers the game is
    // handed (both or neither), less what BOF3X_OFF turns off (off= wins: the
    // mod is said not to be complete). Each one a mod turns on is a line that
    // names the mod. An environment's BOF3X_ON wins, as for the others.
    if (bof3::os::GetEnvW(L"BOF3X_ON", nullptr, 0) == 0) {
        std::string off_now = cfg.off;   // what the game reads: the environment's, when it has one
        if (const std::uint32_t n = bof3::os::GetEnv("BOF3X_OFF", nullptr, 0); n > 0) {
            off_now.assign(n, '\0');
            off_now.resize(bof3::os::GetEnv("BOF3X_OFF", off_now.data(), n));
        }
        std::vector<std::string> said;
        const std::string on = ConfigModOn(asks, handed, cfg.on, off_now, said);
        for (const std::string& line : said) std::fprintf(stderr, "bof3x-launcher: %s\n", line.c_str());
        if (!on.empty()) SetEnv("BOF3X_ON", on.c_str());
    } else if (!asks.empty()) {
        std::fprintf(stderr, "bof3x-launcher: BOF3X_ON is set in the environment, so the behaviors the mods need are "
                     "not added to it\n");
    }

    // The solo-character round (docs/solo-character-round.md 4): the champion,
    // only while SoloCharacter is on as the game will read it - the BOF3X_ON
    // and BOF3X_OFF it is given, set above or by the environment - so that
    // BOF3X_SOLO is unset when the mode is off or no champion is chosen. The
    // value as the ini has it: the game checks it. An environment's wins.
    if (bof3::os::GetEnvW(L"BOF3X_SOLO", nullptr, 0) == 0 && !cfg.solo_champion.empty()) {
        if (ConfigBehaviourOn(EnvValue("BOF3X_ON"), EnvValue("BOF3X_OFF"), kSoloBehaviour))
            SetEnv("BOF3X_SOLO", cfg.solo_champion.c_str());
        else
            std::fprintf(stderr, "bof3x-launcher: bof3x.ini's solo.champion=%s is not given to the game: the behavior "
                         "%s is off\n", cfg.solo_champion.c_str(), kSoloBehaviour);
    }

    // DIV-0087: the cache root and the music source, as the ini has them; the
    // dll checks both.
    // Neither names one: the home's own cache, when the Sources page built it
    // (ConfigCacheRoot).
    if (bof3::os::GetEnvW(L"BOF3X_CACHE", existing, 64) == 0) {
        if (!cfg.cache.empty())
            SetEnvW(L"BOF3X_CACHE", ConfigFromUtf8(cfg.cache).c_str());   // the character, not the bytes
        else if (const std::wstring home = HomeCacheDefault(); !home.empty())
            SetEnvW(L"BOF3X_CACHE", home.c_str());
    }
    // DIV-0150: always a source, the ini's or the default's by the layers the
    // game is handed (ConfigMusicSource; BOF3X_OPT is set above)
    if (bof3::os::GetEnvW(L"BOF3X_MUSIC", existing, 64) == 0) {
        char opt[512];
        const std::uint32_t n = bof3::os::GetEnv("BOF3X_OPT", opt, sizeof opt);
        SetEnv("BOF3X_MUSIC",
                                ConfigMusicSource(cfg.music, n > 0 && n < sizeof opt ? opt : cfg.opt.c_str()).c_str());
    }

    if (bof3::os::GetEnvW(L"BOF3X_FILTER", existing, 64) == 0 &&
        cfg.filter == Filter::kPoint)
        SetEnvW(L"BOF3X_FILTER", L"point");

    // achievements-round.md D-4: the notices' corner, or off (DIV-0256, DIV-0257).
    if (bof3::os::GetEnvW(L"BOF3X_NOTICES", existing, 64) == 0 && cfg.notices != kNoticePlaceDefault)
        SetEnv("BOF3X_NOTICES", kNoticePlaceWords[static_cast<int>(cfg.notices)]);

    if (bof3::os::GetEnvW(L"BOF3X_BACKGROUND", existing, 64) == 0 && !cfg.background)
        SetEnvW(L"BOF3X_BACKGROUND", L"0");

    if (bof3::os::GetEnvW(L"BOF3X_PRESENT", existing, 64) == 0 && cfg.satpixie)
        SetEnvW(L"BOF3X_PRESENT", L"satpixie");

    if (cfg.satpixie && bof3::os::GetEnvW(L"BOF3X_SATPIXIE", existing, 64) == 0) {
        std::string line = SatpixieLine(cfg.sp, "", ",");
        if (!line.empty()) line.pop_back();   // the trailing comma
        SetEnv("BOF3X_SATPIXIE", line.c_str());
    }

    if (bof3::os::GetEnvW(L"BOF3X_TEXT_SPEED", existing, 64) == 0 && cfg.text_faster)
        SetEnvW(L"BOF3X_TEXT_SPEED", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_AUTO_TEXT", existing, 64) == 0 && cfg.auto_text)
        SetEnv("BOF3X_AUTO_TEXT", Config::kAutoTextWords[cfg.auto_text_speed]);
    if (bof3::os::GetEnvW(L"BOF3X_AUTO_TEXT_SPEED", existing, 64) == 0 && cfg.auto_text_speed != Config().auto_text_speed)
        SetEnv("BOF3X_AUTO_TEXT_SPEED", Config::kAutoTextWords[cfg.auto_text_speed]);

    // Ranked (above; the owner's call of 2026-12-09, DIV-0255): the two
    // extras that change play are not given, as the cheats are not; their ini
    // lines are kept, so that ranked=0 brings them back. An environment's own
    // are its own, and the game then makes the run Casual.
    if (ranked && (cfg.unlearned_blue || cfg.desert_faerie)) {
        const bool both = cfg.unlearned_blue && cfg.desert_faerie;
        const char* which = both ? "unlearned_blue=1 and desert_faerie=1 are"
                            : cfg.unlearned_blue ? "unlearned_blue=1 is"
                                                 : "desert_faerie=1 is";
        std::fprintf(stderr, "bof3x-launcher: bof3x.ini's %s not given to the game: ranked=1 turns %s off\n", which,
                     both ? "them" : "it");
    }
    if (bof3::os::GetEnvW(L"BOF3X_UNLEARNED_BLUE", existing, 64) == 0 && cfg.unlearned_blue && !ranked)
        SetEnvW(L"BOF3X_UNLEARNED_BLUE", L"1");

    if (bof3::os::GetEnvW(L"BOF3X_DESERT_FAERIE", existing, 64) == 0 && cfg.desert_faerie && !ranked)
        SetEnvW(L"BOF3X_DESERT_FAERIE", L"1");

#if defined(__ANDROID__)
    if (bof3::os::GetEnvW(L"BOF3X_ANDROID_BARS", existing, 64) == 0 && cfg.android_bars)
        SetEnvW(L"BOF3X_ANDROID_BARS", L"1");
#endif

    if (bof3::os::GetEnvW(L"BOF3X_SNAP", existing, 64) == 0 && !cfg.snap)
        SetEnvW(L"BOF3X_SNAP", L"0");

    if (bof3::os::GetEnvW(L"BOF3X_INTERP", existing, 64) == 0 && cfg.interp)
        SetEnvW(L"BOF3X_INTERP", L"1");

    // DIV-0279: exact is the game's own default; Direct3D 11 does not read the variable.
    if (bof3::os::GetEnvW(L"BOF3X_SDLGPU_TEXEL", existing, 64) == 0 && cfg.fast_transparency)
        SetEnvW(L"BOF3X_SDLGPU_TEXEL", L"single");

    // The graphics API: the two variables together, and only when the
    // environment has neither - one of them alone there is a developer's run.
    // Direct3D 11 goes as nothing: it is the game's own default. An API this
    // computer cannot start goes as the default API (ConfigApiDefault), so a
    // d3d11 where DXVK cannot start goes as the first SDL driver that can.
    if (bof3::os::GetEnvW(L"BOF3X_RENDER_API", existing, 64) == 0 &&
        bof3::os::GetEnvW(L"BOF3X_SDLGPU_DRIVER", existing, 64) == 0) {
        std::string why;
        const Api played = ConfigApiPlayed(cfg, &why);
        if (played != Api::kD3d11) {
            SetEnvW(L"BOF3X_RENDER_API", L"sdlgpu");
#if defined(__APPLE__)
            SetEnvW(L"BOF3X_SDLGPU_DRIVER", played == Api::kMetal ? L"metal" : played == Api::kD3d12 ? L"direct3d12" : L"vulkan");
#else
            SetEnvW(L"BOF3X_SDLGPU_DRIVER", played == Api::kD3d12 ? L"direct3d12" : L"vulkan");
#endif
        }
        if (!why.empty() && played != cfg.api)
            std::fprintf(stderr, "bof3x-launcher: api=%s is not used. %s The game uses %s.\n", ConfigApiWord(cfg.api),
                         why.c_str(), ConfigApiLabel(played));
        else if (!why.empty())
            std::fprintf(stderr,
                         "bof3x-launcher: api=%s cannot start. %s No graphics API can start on this computer. "
                         "The game tries %s.\n",
                         ConfigApiWord(cfg.api), why.c_str(), ConfigApiLabel(played));
    }

    // DIV-0266: mailbox is the game's own default; BOF3X_VSYNC set is a developer's run.
    if (bof3::os::GetEnvW(L"BOF3X_PRESENT_MODE", existing, 64) == 0 && bof3::os::GetEnvW(L"BOF3X_VSYNC", existing, 64) == 0 &&
        (cfg.present == 1 || cfg.present == 2))
        SetEnvW(L"BOF3X_PRESENT_MODE", cfg.present == 2 ? L"immediate" : L"vsync");

    if (bof3::os::GetEnvW(L"BOF3X_WIDE", existing, 64) == 0 && cfg.wide >= 1 && cfg.wide <= 3)
        SetEnvW(L"BOF3X_WIDE", cfg.wide == 3 ? L"3" : cfg.wide == 2 ? L"2" : L"1");

    // D395: whenever the ini named scale=, 2 included; unnamed, the game follows the display
    if (bof3::os::GetEnvW(L"BOF3X_SCALE", existing, 64) == 0 && cfg.scale_named) {
        const wchar_t k[2] = {static_cast<wchar_t>(L'0' + cfg.scale), 0};
        SetEnvW(L"BOF3X_SCALE", k);
    }

    // Ranked (above): no cheat from the ini; its cheat. lines are kept as they
    // are, so that ranked=0 brings them back. An environment's own are its own.
    const Config::Cheats no_cheats{};
    const Config::Cheats& cheats = ranked ? no_cheats : cfg.cheats;
    if (ranked && (cfg.cheats.exp != 1 || cfg.cheats.zenny != 1 || cfg.cheats.steal || cfg.cheats.enemy_info ||
                   cfg.cheats.no_fail != 0 || cfg.cheats.zig || cfg.cheats.tide || cfg.cheats.engine ||
                   cfg.cheats.no_battles || cfg.cheats.keep_items || cfg.cheats.masters || cfg.cheats.keep_hp ||
                   cfg.cheats.keep_ap || cfg.cheats.learn || cfg.cheats.faerie != 1))
        std::fprintf(stderr, "bof3x-launcher: bof3x.ini's cheats are not given to the game: ranked=1 turns off all "
                     "cheats\n");
    if (bof3::os::GetEnvW(L"BOF3X_EXP", existing, 64) == 0 && cheats.exp != 1)
        SetEnv("BOF3X_EXP", std::to_string(cheats.exp).c_str());
    if (bof3::os::GetEnvW(L"BOF3X_ZENNY", existing, 64) == 0 && cheats.zenny != 1)
        SetEnv("BOF3X_ZENNY", std::to_string(cheats.zenny).c_str());
    if (bof3::os::GetEnvW(L"BOF3X_STEAL", existing, 64) == 0 && cheats.steal)
        SetEnvW(L"BOF3X_STEAL", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_ENEMY_INFO", existing, 64) == 0 && cheats.enemy_info)
        SetEnvW(L"BOF3X_ENEMY_INFO", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_NO_FAIL", existing, 64) == 0 && cheats.no_fail != 0)
        SetEnv("BOF3X_NO_FAIL", MinigamesText(cheats.no_fail).c_str());
    if (bof3::os::GetEnvW(L"BOF3X_ZIG", existing, 64) == 0 && cheats.zig)
        SetEnvW(L"BOF3X_ZIG", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_TIDE", existing, 64) == 0 && cheats.tide)
        SetEnvW(L"BOF3X_TIDE", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_ENGINE", existing, 64) == 0 && cheats.engine)
        SetEnvW(L"BOF3X_ENGINE", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_NO_BATTLES", existing, 64) == 0 && cheats.no_battles)
        SetEnvW(L"BOF3X_NO_BATTLES", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_KEEP_ITEMS", existing, 64) == 0 && cheats.keep_items)
        SetEnvW(L"BOF3X_KEEP_ITEMS", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_MASTERS", existing, 64) == 0 && cheats.masters)
        SetEnvW(L"BOF3X_MASTERS", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_KEEP_HP", existing, 64) == 0 && cheats.keep_hp)
        SetEnvW(L"BOF3X_KEEP_HP", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_KEEP_AP", existing, 64) == 0 && cheats.keep_ap)
        SetEnvW(L"BOF3X_KEEP_AP", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_LEARN", existing, 64) == 0 && cheats.learn)
        SetEnvW(L"BOF3X_LEARN", L"1");
    if (bof3::os::GetEnvW(L"BOF3X_FAERIE", existing, 64) == 0 && cheats.faerie != 1)
        SetEnv("BOF3X_FAERIE", std::to_string(cheats.faerie).c_str());

    // The function keys: BOF3X_FKEYS only when they differ from what the game
    // builds without it (the defaults and BOF3X_RUBY_KEY's key), so an ini
    // that never named one sends nothing new.
    if (bof3::os::GetEnvW(L"BOF3X_FKEYS", existing, 64) == 0) {
        const input::FnBindings fkeys = ConfigFnKeys(cfg);
        if (fkeys != ConfigFnKeysBaseline(cfg)) {
            std::string line = input::FnFormat(fkeys, ",");
            if (!line.empty()) line.pop_back();
            SetEnv("BOF3X_FKEYS", line.c_str());
        }
    }

    const input::Bindings defaults = input::Bindings::Defaults();
    const bool keys_default = cfg.bindings.keys.size() == defaults.keys.size() &&
        [&] { for (size_t i = 0; i < defaults.keys.size(); ++i)
                  if (cfg.bindings.keys[i].dik != defaults.keys[i].dik || cfg.bindings.keys[i].bits != defaults.keys[i].bits) return false;
              return true; }();
    if (bof3::os::GetEnvW(L"BOF3X_KEYS", existing, 64) == 0 && !keys_default) {
        std::string line = input::FormatKeys(cfg.bindings.keys, "", ",");
        if (!line.empty()) line.pop_back();
        SetEnv("BOF3X_KEYS", line.c_str());
    }
    const bool pad_default = cfg.bindings.layout == defaults.layout && cfg.bindings.pad.size() == defaults.pad.size() &&
        [&] { for (size_t i = 0; i < defaults.pad.size(); ++i)
                  if (cfg.bindings.pad[i].input != defaults.pad[i].input || cfg.bindings.pad[i].bits != defaults.pad[i].bits) return false;
              return true; }();
    if (bof3::os::GetEnvW(L"BOF3X_PAD", existing, 64) == 0 && !pad_default) {
        std::string line = input::FormatPad(cfg.bindings.pad, cfg.bindings.layout, "", ",");
        if (!line.empty()) line.pop_back();
        SetEnv("BOF3X_PAD", line.c_str());
    }

    // None is set for its default value: an unset variable is exactly what
    // the DLL treats as "the original's behaviour", and leaving it unset keeps
    // a default run byte-identical to one launched without a settings file.
}

input::FnBindings ConfigFnKeysBaseline(const Config& cfg) {
    input::FnBindings b = input::FnBindings::Defaults();
    const int k = input::FnRubyKey(cfg.ruby_key);
    if (k != -2) b.key[static_cast<int>(input::FnAction::kRows)] = k;
    return b;
}

input::FnBindings ConfigFnKeys(const Config& cfg) { return cfg.fkeys_named ? cfg.fkeys : ConfigFnKeysBaseline(cfg); }

void ConfigFnKeysSet(Config& cfg, const input::FnBindings& fkeys) {
    cfg.fkeys = fkeys;
    cfg.fkeys_named = true;
    const int rows = fkeys.key[static_cast<int>(input::FnAction::kRows)];
    if (rows < 0) {
        cfg.ruby_key = "none";
        return;
    }
    for (int n = 1; n <= 12; ++n)
        if (rows == input::FnKeyOfF(n)) cfg.ruby_key = "f" + std::to_string(n);
}

void ConfigSeedFromGameCfg(const std::wstring& game_dir, Config& cfg) {
    std::string text;
    if (!ReadWhole(game_dir + Sep(L"\\BOF3.CFG"), text)) return;
    const std::vector<std::string> lines = SplitLines(text);

    // Cfg_Load 0x4FD030 runs each line through atoi, so anything that is not a
    // number reads as 0 there. We only adopt values we recognise; a line we do
    // not understand keeps the default rather than guessing at the game's.
    if (lines.size() >= 1) {
        const std::string l = Trim(lines[0]);
        if (l == "0") cfg.display = Display::kWindowed;
        else if (l == "1") cfg.display = Display::kFullscreen;
    }
    if (lines.size() >= 2) {
        const std::string l = Trim(lines[1]);
        if (l == "0") cfg.renderer = 0;
        else if (l == "1") cfg.renderer = 1;
    }
}

bool ConfigApplyGameCfg(const std::wstring& game_dir, const Config& cfg, std::wstring& error) {
    const std::wstring path = game_dir + Sep(L"\\BOF3.CFG");
    const std::string want_line1 = cfg.display == Display::kWindowed ? "0" : "1";
    const std::string want_line2 = cfg.renderer ? "1" : "0";

    std::string text;
    const bool exists = ReadWhole(path, text);
    if (!exists && want_line1 == "1" && want_line2 == "1") return true;   // absent == 1,1

    std::vector<std::string> lines = exists ? SplitLines(text) : std::vector<std::string>{};
    while (lines.size() < 2) lines.push_back("");
    lines[0] = want_line1;
    lines[1] = want_line2;
    // Lines 3+ are the unread integer pairs 0x5A9860 consumes; they pass
    // through untouched, and none is added.

    std::string out;
    for (const std::string& l : lines) out += l + "\r\n";
    if (exists && out == text) return true;   // nothing to say, so nothing written

    if (!WriteWhole(path, out)) {
        error = L"cannot write " + path;
        return false;
    }
    return true;
}

std::wstring ConfigCacheDataRoot(const Config& cfg) {
    wchar_t text[4];
    const std::uint32_t m = bof3::os::GetEnvW(L"BOF3X_CACHE_DATA", text, 4);
    if (m == 1 && text[0] == L'0') return std::wstring();  // the cache for the music only
    return ConfigCacheRoot(cfg);
}

static bool ReadEnvW(const wchar_t* name, std::wstring& out) {
    const std::uint32_t need = bof3::os::GetEnvW(name, nullptr, 0);
    if (need == 0) return false;
    out.assign(need, L'\0');
    const std::uint32_t got = bof3::os::GetEnvW(name, out.data(), need);
    if (got == 0 || got >= need) {
        out.clear();
        return false;
    }
    out.resize(got);
    return true;
}

std::wstring ConfigCacheRoot(const Config& cfg) {
    std::wstring out;
    if (!ReadEnvW(L"BOF3X_CACHE", out)) {
        if (!cfg.cache.empty()) {
            // Config::cache is UTF-8 (ConfigCacheFromIni), as the launcher hands
            // it to the game wide - not the ANSI code page, which could not hold
            // every folder name (docs/code-page-audit.md section 4).
            out = ConfigFromUtf8(cfg.cache);
        } else {
            // Neither names one: the home's own cache, when the Sources page has
            // built it (common/home.h, docs/install-sources.md). Never written to
            // the ini, so a moved install folder still finds its own.
            out = HomeCacheDefault();
        }
    }
    while (out.size() > 1 && (out.back() == L'\\' || out.back() == L'/')) out.pop_back();
    return out;
}

// The two conversions convert every text, as Windows' converters do: what is
// not UTF-8, and a UTF-16 half without its pair, is U+FFFD (os/wide_text.h).
std::wstring ConfigFromUtf8(const std::string& s) { return bof3::os::WideOfUtf8(s); }

std::string ConfigToUtf8(const std::wstring& w) { return bof3::os::Utf8OfWide(w); }

std::string ConfigCacheFromIni(const std::string& raw) {
    if (raw.empty()) return raw;
    if (bof3::os::IsUtf8(raw)) return raw;   // valid UTF-8 (ASCII included): as written
    // an older ini's ANSI bytes (POSIX has no ANSI page: Latin-1, os/wide_text.h)
    return ConfigToUtf8(bof3::os::WideOfAnsi(raw));
}

std::vector<std::string> ConfigLanguagesAvailable(const std::wstring& game_dir, const std::wstring& cache) {
    std::vector<std::string> out;
    for (const LanguageInfo& lang : kLanguages) {
        std::wstring pattern = game_dir + Sep(L"\\DAT\\");
        for (const char* c = lang.code; *c; ++c) pattern += static_cast<wchar_t>(*c);
        pattern += L".*";
        if (!AnyMatch(pattern) && !CacheHasLayer(cache, L"loc", lang.code)) continue;  // DIV-0089
        out.push_back(lang.code);
    }
    return out;
}

std::string ConfigOptPlayable(const std::wstring& game_dir, const std::string& opt, const std::string& language,
                              const std::wstring& cache, const std::wstring& music) {
    std::string out;
    size_t at = 0;
    while (at <= opt.size()) {
        size_t end = opt.find(',', at);
        if (end == std::string::npos) end = opt.size();
        const std::string layer = opt.substr(at, end - at);
        at = end + 1;
        if (layer.empty()) continue;
        std::wstring pattern = game_dir + Sep(L"\\DAT\\");
        for (char c : layer) pattern += static_cast<wchar_t>(c);
        pattern += L".*";
        if (!AnyMatch(pattern) && !CacheHasLayer(cache, L"opt", layer.c_str(), music)) {  // DIV-0089: or the cache's
            std::fprintf(stderr, "bof3x-launcher: bof3x.ini asks for layer %s, but DAT\\%s.* is not there%s\n",
                         layer.c_str(), layer.c_str(),
                         !cache.empty()   ? ", nor in the cache's opt\\ as its manifest lists it"
                         : !music.empty() ? " (BOF3X_CACHE_DATA=0: of the cache's layers only a music part is read)"
                                          : "");
            continue;
        }
        // The DLL's own test (dat_load.cpp ReadOptLayers), so what passes
        // here never stops the game at start-up.
        const char* tag = LayerLanguage(layer.c_str());
        if (tag && !SamePrimaryLanguage(language.c_str(), tag)) {
            std::fprintf(stderr, "bof3x-launcher: layer %s is %s text, not the language played (%s); left off\n",
                         layer.c_str(), tag, language.empty() ? kLanguageOriginal : language.c_str());
            continue;
        }
        if (!out.empty()) out += ',';
        out += layer;
    }
    return out;
}

bool ConfigOptInstalled(const std::wstring& game_dir, const char* layer, const std::wstring& cache,
                        const std::wstring& music) {
    std::wstring pattern = game_dir + Sep(L"\\DAT\\");
    for (const char* c = layer; *c; ++c) pattern += static_cast<wchar_t>(*c);
    pattern += L".*.DAT";   // the DLL's own pattern (dat_load.cpp ReadOptLayers)
    return AnyMatch(pattern) || CacheHasLayer(cache, L"opt", layer, music);  // DIV-0089: or the cache's
}

std::vector<std::string> ConfigOptDefaultInstalled(const std::wstring& game_dir, const std::wstring& cache) {
    std::vector<std::string> out;
    for (const char* layer : kOptDefault)
        if (ConfigOptInstalled(game_dir, layer, cache)) out.push_back(layer);
    return out;
}

std::string ConfigOptWanted(const std::wstring& game_dir, const std::string& opt, const std::wstring& cache) {
    if (opt == "none") return std::string();
    if (!opt.empty()) return opt;
    std::string out;
    for (const std::string& layer : ConfigOptDefaultInstalled(game_dir, cache)) {
        std::fprintf(stderr, "bof3x-launcher: layer %s is installed and on by default; opt=none in bof3x.ini "
                     "turns it off\n", layer.c_str());
        if (!out.empty()) out += ',';
        out += layer;
    }
    return out;
}

std::string ConfigOptEdit(const std::string& opt, const std::vector<std::string>& defaults,
                          const std::vector<std::pair<std::string, bool>>& boxes) {
    // What `opt` plays, as ConfigOptWanted reads it.
    std::vector<std::string> played;
    if (opt.empty()) {
        played = defaults;
    } else if (opt != "none") {
        size_t at = 0;
        while (at <= opt.size()) {
            size_t end = opt.find(',', at);
            if (end == std::string::npos) end = opt.size();
            played.push_back(opt.substr(at, end - at));
            at = end + 1;
        }
    }
    auto has = [&](const std::string& n) { return std::find(played.begin(), played.end(), n) != played.end(); };
    bool changed = false;
    for (const auto& [name, on] : boxes) {
        if (on == has(name)) continue;
        changed = true;
        if (on) played.push_back(name);
        else played.erase(std::find(played.begin(), played.end(), name));
    }
    if (!changed) return opt;
    if (played.empty()) return "none";
    // The suites' order, then kOptDefault's, then the rest as `opt` had them.
    std::vector<std::string> order = SuiteLayers();
    for (const char* l : kOptDefault) order.push_back(l);
    std::string out;
    auto put = [&](const std::string& n) {
        if (!out.empty()) out += ',';
        out += n;
    };
    for (const std::string& n : order)
        if (has(n)) put(n);
    for (const std::string& n : played)
        if (std::find(order.begin(), order.end(), n) == order.end()) put(n);
    return out;
}

std::string ConfigMusicSource(const std::string& music, const std::string& opt) {
    if (music == "psx" || music == "psp" || music == "pc") return music;
    if (music == "mp3") return "pc";
    std::size_t at = 0;
    while (at <= opt.size()) {
        const std::size_t comma = opt.find(',', at);
        const std::size_t end = comma == std::string::npos ? opt.size() : comma;
        if (opt.compare(at, end - at, "psp-music") == 0) return "psp";
        at = end + 1;
    }
    return "psx";
}

bool ConfigOptValid(const std::string& opt, std::string& why) {
    if (opt.empty() || opt == "none") return true;
    std::vector<std::string> names;
    size_t at = 0;
    for (;;) {
        const size_t end = std::min(opt.find(',', at), opt.size());
        const std::string name = opt.substr(at, end - at);
        if (name.empty()) {
            why = "an empty layer name (two commas, or one at an end)";
            return false;
        }
        if (name.size() > 23) {   // dat_load.cpp kOptName - 1
            why = "layer \"" + name + "\" is longer than 23 characters";
            return false;
        }
        if (name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") !=
            std::string::npos) {
            why = "layer \"" + name + "\" has a character other than a letter, digit or -";
            return false;
        }
        if (name == "none" || name == "original") {
            why = "\"" + name + "\" in a list; opt=none alone turns every layer off";
            return false;
        }
        if (std::find(names.begin(), names.end(), name) != names.end()) {
            why = "layer " + name + " named twice";
            return false;
        }
        names.push_back(name);
        if (end == opt.size()) break;
        at = end + 1;
    }
    if (names.size() > 16) {   // dat_load.cpp kOptMax (8 until the suites' engine half, 2026-10-12)
        why = "more than 16 layers";
        return false;
    }
    return true;
}

std::string ConfigOptHosted(const std::string& list, const std::wstring& cache, std::vector<std::string>& dropped) {
    std::string out;
    size_t at = 0;
    while (at <= list.size()) {
        size_t end = list.find(',', at);
        if (end == std::string::npos) end = list.size();
        const std::string layer = list.substr(at, end - at);
        at = end + 1;
        if (layer.empty()) continue;
        bool refused = false;
        for (const char* part : kHostedRefusesParts) {
            // the recipe's part kind (recipes/psp-layers.toml), then the cache's
            // tree as the DLL tests it (a layer no recipe of ours names)
            for (const suites_gen::LayerPart& lp : suites_gen::kLayerParts)
                refused = refused || (layer == lp.layer && std::strcmp(lp.part, part) == 0);
            std::wstring wpart;
            for (const char* c = part; *c; ++c) wpart += static_cast<wchar_t>(*c);
            refused = refused || CacheHasLayerPart(cache, layer.c_str(), wpart.c_str());
        }
        if (refused) {
            dropped.push_back(layer);
            continue;
        }
        if (!out.empty()) out += ',';
        out += layer;
    }
    return out;
}

bool ConfigPspValid(const std::string& psp, std::string& why) {
    if (psp.empty() || psp == "none") return true;
    if (psp.size() > 127) {   // psp_code.cpp FromEnvironment's buffer
        why = "longer than 127 characters";
        return false;
    }
    std::vector<std::string> known, seen;
    for (const suites_gen::MemberInfo& m : suites_gen::kMembers)
        if (m.code) known.push_back(m.code);
    std::string items;
    for (const std::string& k : known) items += (items.empty() ? "" : ", ") + k;
    size_t at = 0;
    for (;;) {
        const size_t end = std::min(psp.find(',', at), psp.size());
        const std::string name = psp.substr(at, end - at);
        if (std::find(known.begin(), known.end(), name) == known.end()) {
            why = name.empty() ? std::string("an empty item (two commas, or one at an end)")
                               : "\"" + name + "\" is not one of the PSP's changes (" + items + ")";
            return false;
        }
        if (std::find(seen.begin(), seen.end(), name) != seen.end()) {
            why = name + " named twice";
            return false;
        }
        seen.push_back(name);
        if (end == psp.size()) break;
        at = end + 1;
    }
    return true;
}

bool ConfigLanguageKnown(const std::string& code) {
    if (code == kLanguageOriginal) return true;
    for (const LanguageInfo& lang : kLanguages)
        if (code == lang.code) return true;
    return false;
}

// The install's kind (docs/exe-retire-round.md, X1): what the launcher asks
// in place of BOF3.exe beside the game. Only the developer's start - the
// switch, BOF3X_EXEFILE=1, or the hosted build, which runs inside the file -
// asks the file: then today's test, its presence. With no cache, only a PC
// folder can start (common/cache_manifest.h InstallAsk).
static InstallAsk LauncherAsk(const std::wstring& game_dir, bool hosted = false) {
    InstallAsk ask;
    ask.developer = hosted || InstallExeFileSwitch();
    ask.exe_present = ask.developer && AnyMatch(game_dir + Sep(L"\\BOF3.exe"));
    ask.no_cache = true;
    return ask;
}

// The manifest the kind is read from: `cache`, or with none the cache the
// environment names (BOF3X_CACHE, else BOF3X_EXEIMAGE), as the engine reads it.
// A manifest from before install_kind is said once.
static const CacheManifest& KindManifest(const std::wstring& cache) {
    std::wstring root = cache;
    for (const wchar_t* name : {L"BOF3X_CACHE", L"BOF3X_EXEIMAGE"}) {
        if (!root.empty()) break;
        ReadEnvW(name, root);
    }
    const CacheManifest& m = CachedManifest(root);
    if (const std::string note = ManifestKindNoteOnce(m); !note.empty())
        std::fprintf(stderr, "bof3x-launcher: %s\n", note.c_str());
    return m;
}

bool ConfigOriginalAvailable(const std::wstring& game_dir, const std::wstring& cache, bool hosted) {
    const bool zh_layer = CacheHasLayer(cache, L"loc", "zh-CN");
    const CacheManifest m = KindManifest(cache);   // a copy: CachedManifest's slot may be read again for another root
    return InstallChineseText(m, zh_layer, LauncherAsk(game_dir, hosted));
}

bool ConfigResolveLanguage(const std::wstring& game_dir, Config& cfg, std::string& error, bool hosted, bool* not_held) {
    if (not_held) *not_held = false;
    const std::wstring cache = ConfigCacheDataRoot(cfg);
    if (ConfigOriginalAvailable(game_dir, cache, hosted)) return true;
    const std::vector<std::string> held = ConfigLanguagesAvailable(game_dir, cache);
    std::string list;
    for (const std::string& tag : held) list += (list.empty() ? "" : ", ") + tag;
    const std::string why =
        "This is a disc-only install: its cache is not built from the PC game and has no loc\\zh-CN layer" +
        std::string(cache.empty() ? " (no cache= or BOF3X_CACHE)" : "") +
        ", so the port's Chinese text is not there and the game would play without text (DIV-0102).\n\n" +
        (held.empty() ? std::string("It holds no language layer: build one (tools/importer.py build --lang <tag>, "
                                    "install --lang <tag>).")
                      : "The languages it holds: " + list + ".");
    char lang[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_LANG", lang, sizeof lang);
    if (n > 0) {
        if (n >= sizeof lang || std::string(lang) == kLanguageOriginal) {
            error = std::string("BOF3X_LANG=") + (n >= sizeof lang ? "(too long, read as original)" : lang) +
                    " asks for the port's Chinese text.\n\n" + why;
            return false;
        }
        if (std::find(held.begin(), held.end(), lang) != held.end()) return true;
        error = std::string("BOF3X_LANG=") + lang + " is not built here.\n\n" + why;
        return false;
    }
    if (cfg.language_named) {
        if (std::find(held.begin(), held.end(), cfg.language) != held.end()) return true;
        if (not_held) *not_held = !held.empty();
        error = "bof3x.ini's language=" + cfg.language +
                (cfg.language == kLanguageOriginal ? " asks for the port's Chinese text.\n\n" : " is not built here.\n\n") +
                why;
        return false;
    }
    if (held.empty()) {
        error = why;
        return false;
    }
    cfg.language = held.front();
    std::fprintf(stderr, "bof3x-launcher: a disc-only install, no Chinese text: language %s, the first it holds "
                 "(DIV-0102)\n", cfg.language.c_str());
    return true;
}

// ---- Mods and the row above the text (docs/mods.md) ---------------------------

namespace {

// A value of mods.toml's, as tools/mods.py writes it (json.dumps): a quoted
// string with JSON's escapes (including UTF-16 surrogate pairs). Empty when it is not one.
std::string TomlString(const std::string& v, size_t& at) {
    std::string out;
    if (at >= v.size() || v[at] != '"') return out;
    auto append_cp = [&out](std::uint32_t cp) {
        if (cp <= 0x7Fu) {
            out += static_cast<char>(cp);
        } else if (cp <= 0x7FFu) {
            out += static_cast<char>(0xC0u | (cp >> 6));
            out += static_cast<char>(0x80u | (cp & 0x3Fu));
        } else if (cp <= 0xFFFFu) {
            out += static_cast<char>(0xE0u | (cp >> 12));
            out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out += static_cast<char>(0x80u | (cp & 0x3Fu));
        } else if (cp <= 0x10FFFFu) {
            out += static_cast<char>(0xF0u | (cp >> 18));
            out += static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
            out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out += static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    };
    auto hex4 = [&v](size_t pos, std::uint32_t* val) {
        if (pos + 4 > v.size()) return false;
        std::uint32_t x = 0;
        for (size_t i = 0; i < 4; ++i) {
            const char c = v[pos + i];
            x <<= 4;
            if (c >= '0' && c <= '9') x |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') x |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') x |= static_cast<std::uint32_t>(c - 'A' + 10);
            else return false;
        }
        *val = x;
        return true;
    };
    for (++at; at < v.size() && v[at] != '"'; ++at) {
        if (v[at] != '\\' || at + 1 >= v.size()) {
            out += v[at];
            continue;
        }
        const char e = v[++at];
        if (e == 'n') out += '\n';
        else if (e == 't') out += '\t';
        else if (e == 'r') out += '\r';
        else if (e == 'u') {
            std::uint32_t u1 = 0;
            if (hex4(at + 1, &u1)) {
                at += 4;
                if (u1 >= 0xD800u && u1 <= 0xDBFFu && at + 6 < v.size() && v[at + 1] == '\\' && v[at + 2] == 'u') {
                    std::uint32_t u2 = 0;
                    if (hex4(at + 3, &u2) && u2 >= 0xDC00u && u2 <= 0xDFFFu) {
                        at += 6;
                        append_cp(0x10000u + (((u1 - 0xD800u) << 10) | (u2 - 0xDC00u)));
                        continue;
                    }
                }
                append_cp((u1 >= 0xD800u && u1 <= 0xDFFFu) ? 0xFFFDu : u1);
            } else {
                out += e;
            }
        } else {
            out += e;   // \" \\ \/
        }
    }
    if (at < v.size()) ++at;   // the closing quote
    return out;
}

bool IsTag(const std::string& s) {
    for (const LanguageInfo& lang : kLanguages)
        if (s == lang.code) return true;
    return false;
}

std::wstring Wide(const std::string& s) { return ConfigFromUtf8(s); }

}  // namespace

std::vector<ModInfo> ConfigModsInstalled(const std::wstring& home) {
    std::vector<ModInfo> out;
    std::string text;
    if (home.empty() || !ReadWhole(home + Sep(L"\\mods.toml"), text)) return out;
    for (const std::string& raw : SplitLines(text)) {
        const std::string line = Trim(raw);
        if (line == "[[mod]]") {
            out.emplace_back();
            continue;
        }
        const size_t eq = line.find('=');
        if (out.empty() || line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq)), value = Trim(line.substr(eq + 1));
        ModInfo& m = out.back();
        size_t at = 0;
        if ((key == "requires" || key == "needs") && !value.empty() && value[0] == '[') {
            std::vector<std::string>& list = key == "requires" ? m.required : m.needs;
            at = 1;
            while (at < value.size()) {
                while (at < value.size() && (value[at] == ' ' || value[at] == ',')) ++at;
                if (at >= value.size() || value[at] != '"') break;
                list.push_back(TomlString(value, at));
            }
            continue;
        }
        const std::string v = TomlString(value, at);
        if (key == "id") m.id = v;
        else if (key == "name") m.name = v;
        else if (key == "version") m.version = v;
        else if (key == "kind") m.kind = v;
        else if (key == "base") m.base = v;
    }
    out.erase(std::remove_if(out.begin(), out.end(), [](const ModInfo& m) { return m.id.empty(); }), out.end());
    return out;
}

bool ConfigListHas(const std::string& list, const std::string& name) {
    for (size_t at = 0; at <= list.size();) {
        const size_t end = std::min(list.find(',', at), list.size());
        if (Trim(list.substr(at, end - at)) == name) return true;
        at = end + 1;
    }
    return false;
}

std::string ConfigListSet(const std::string& list, const std::string& name, bool on) {
    std::string out;
    for (size_t at = 0; at <= list.size();) {
        const size_t end = std::min(list.find(',', at), list.size());
        const std::string item = Trim(list.substr(at, end - at));
        if (!item.empty() && item != name) out += (out.empty() ? "" : ",") + item;
        at = end + 1;
    }
    if (on && !name.empty()) out += (out.empty() ? "" : ",") + name;
    return out;
}

std::vector<std::string> ConfigBehavioursKnown() {
    std::vector<std::string> out;
    for (int i = 0; i < bof3::behaviours::kCount; ++i) out.emplace_back(bof3::behaviours::kNames[i]);
    return out;
}

std::vector<std::string> ConfigBehavioursMissing(const std::vector<std::string>& needs,
                                                 const std::vector<std::string>& known) {
    std::vector<std::string> out;
    for (const std::string& n : needs)
        if (std::find(known.begin(), known.end(), n) == known.end()) out.push_back(n);
    return out;
}

bool ConfigListTurnsOff(const std::string& list, const std::string& name) {
    bool listed = false;
    for (size_t at = 0; at <= list.size();) {
        const size_t end = std::min(list.find_first_of(", ", at), list.size());
        const std::string item = list.substr(at, end - at);
        at = end + 1;
        if (item == "-" + name) return false;   // an exclusion wins wherever it stands
        if (item == "*" || item == name) listed = true;
    }
    return listed;
}

bool ConfigBehaviourOn(const std::string& on, const std::string& off, const std::string& name) {
    return ConfigListTurnsOff(on, name) && !ConfigListTurnsOff(off, name);
}

std::string ConfigBehaviourEdit(const std::string& on, const std::string& name, bool want) {
    if (name.empty() || ConfigListTurnsOff(on, name) == want) return on;
    std::string out;
    for (size_t at = 0; at <= on.size();) {   // the game's separators: ',' and ' ' (behaviour.cpp NextToken)
        const size_t end = std::min(on.find_first_of(", ", at), on.size());
        const std::string item = on.substr(at, end - at);
        at = end + 1;
        if (item.empty() || item == name || item == "-" + name) continue;
        out += (out.empty() ? "" : ",") + item;
    }
    const bool now = ConfigListTurnsOff(out, name);   // a `*` turns it on
    if (want && !now) out += (out.empty() ? "" : ",") + name;
    else if (!want && now) out += ",-" + name;
    return out;
}

int ConfigSoloChampionIndex(const std::string& id) {
    for (size_t i = 0; i < std::size(kSoloChampions); ++i)
        if (id == kSoloChampions[i].id) return static_cast<int>(i);
    return -1;
}

SoloState ConfigSoloState(const Config& cfg, bool mode_ticked, const std::vector<std::string>* known) {
    SoloState s;
    s.mode = ConfigListTurnsOff(cfg.on, kSoloBehaviour);
    s.if_present = ConfigListTurnsOff(cfg.on, kSoloIfPresentBehaviour);
    const std::vector<std::string> release = known ? std::vector<std::string>() : ConfigBehavioursKnown();
    const std::vector<std::string>& have = known ? *known : release;
    if (!ConfigBehavioursMissing({kSoloBehaviour, kSoloIfPresentBehaviour}, have).empty()) {
        s.why = L"This version of the game does not have the solo character rule.";
    } else if (ConfigListTurnsOff(cfg.off, kSoloBehaviour)) {
        s.why = L"off= in bof3x.ini turns off SoloCharacter. The rule stays off.";
    } else {
        s.mode_enabled = true;
        s.choices_enabled = mode_ticked;
        s.if_present_enabled = mode_ticked && !ConfigListTurnsOff(cfg.off, kSoloIfPresentBehaviour);
        if (!mode_ticked)
            s.why = L"Gray: turn on the solo character rule to change these settings.";
        else if (!s.if_present_enabled)
            s.why = L"off= in bof3x.ini turns off SoloChampionIfPresent. That setting stays off.";
    }
    return s;
}

std::wstring ConfigCodeWhyGrey(const char* name, const std::string& preset_off, const std::vector<std::string>* known) {
    const std::vector<std::string> release = known ? std::vector<std::string>() : ConfigCodeNamesKnown();
    const std::vector<std::string>& have = known ? *known : release;
    if (std::find(have.begin(), have.end(), name) == have.end())
        return L"This version of the game does not have this option.";
    if (ConfigListTurnsOff(preset_off, name))
        return L"The preset (Settings, Preset) turns off this option when the game starts.";
    return std::wstring();
}

bool ConfigSourcesHaveUsPlayStation(const std::vector<std::string>& sources) {
    for (const std::string& b : sources)
        if (b == "psx-us") return true;
    return false;
}

AchievementsState ConfigAchievementsState(const std::vector<std::string>& sources, bool recomp_session,
                                          AchievementsClients clients) {
    AchievementsState s;
    if (!clients.retro)
        s.retro_why = L"This version of the launcher cannot connect to RetroAchievements yet.";
    else if (!ConfigSourcesHaveUsPlayStation(sources))
        s.retro_why = L"RetroAchievements needs the USA PlayStation disc. Add the USA PlayStation disc on the "
                      L"Sources page (Data, Sources), then build the install again.";
    else
        s.retro_enabled = true;
    if (!clients.recomp)
        s.recomp_why = L"This version of the launcher cannot connect to Recomp Achievements yet.";
    else if (!recomp_session)
        s.recomp_why = L"Recomp Achievements needs RecompLauncher. Start the game from RecompLauncher.";
    else
        s.recomp_enabled = true;
    return s;
}

std::string ConfigRetroHash(const Config& cfg, std::wstring* why) {
    const CacheManifest m = KindManifest(ConfigCacheRoot(cfg));   // a copy, as ConfigOriginalAvailable's
    if (!m.ra_hash.empty()) return m.ra_hash;
    if (why)
        *why = L"RetroAchievements needs the fingerprint of the USA PlayStation disc. This install was built before "
               L"the launcher kept it. Build the install again (Data, Sources).";
    return std::string();
}

AchievementsState ConfigAchievementsState(const Config& cfg) {
    const CacheManifest m = KindManifest(ConfigCacheRoot(cfg));   // a copy, as ConfigOriginalAvailable's
    return ConfigAchievementsState(m.sources, bof3::os::GetEnvW(L"RL_SESSION", nullptr, 0) > 0);
}

Achievements ConfigAchievementsEffective(const Config& cfg, bool recomp_session, AchievementsClients clients) {
    if (cfg.achievements_chosen) return cfg.achievements;
    return recomp_session && clients.recomp ? Achievements::kRecomp : Achievements::kNone;
}

bool ConfigRankedUsable(const Config& cfg, bool recomp_session, AchievementsClients clients) {
    // Recomp Achievements can be used exactly when ConfigAchievementsState says
    // so: its client is in the release and RecompLauncher started the launcher.
    return cfg.ranked && clients.recomp && recomp_session &&
           AchievementsHaveRecomp(ConfigAchievementsEffective(cfg, recomp_session, clients));
}

std::vector<std::string> ConfigCodeNamesKnown() {
    return std::vector<std::string>(bof3::code_names::kNames, bof3::code_names::kNames + bof3::code_names::kCount);
}

namespace {
// Whether the container at `path` has a chunk of `kind` and `tag`, walking the
// 16-byte headers as the engine's start-up check does (dat_cache.cpp
// CountByWin32; docs/DAT_CONTAINER.md): kind at +0, tag at +4, the payload's
// size at +8, the next header after the payload. False when the file cannot
// be opened or its headers do not end exactly at its end.
bool DatHasChunk(const std::wstring& path, int kind, std::uint32_t tag) {
    const bof3::os::InFile f = bof3::os::InOpenW(path, true);
    if (f == bof3::os::kNoInFile) return false;
    std::uint64_t size_bytes = 0;
    bool found = false;
    if (bof3::os::InSize(f, &size_bytes)) {
        const std::int64_t size = static_cast<std::int64_t>(size_bytes);
        long long off = 0;
        for (int n = 0; n < 4096 && off < size; ++n) {
            unsigned char h[16];
            std::uint32_t got = 0;
            if (off + 16 > size || !bof3::os::InSeek(f, static_cast<std::uint64_t>(off)) ||
                !bof3::os::InRead(f, h, 16, &got) || got != 16)
                break;
            const std::int8_t k = static_cast<std::int8_t>(h[0]);
            const std::uint32_t t = h[4] | h[5] << 8 | h[6] << 16 | static_cast<std::uint32_t>(h[7]) << 24;
            const std::int32_t len =
                static_cast<std::int32_t>(h[8] | h[9] << 8 | h[10] << 16 | static_cast<std::uint32_t>(h[11]) << 24);
            if (len < 0) break;
            if (k == kind && t == tag && len > 0) found = true;
            off += 16 + static_cast<long long>(len);
            if (off == size) {
                bof3::os::InClose(f);
                return found;
            }
        }
    }
    bof3::os::InClose(f);
    return false;
}
}  // namespace

bool ConfigLayerHasNameGrid(const std::wstring& game_dir, const std::string& language, const std::wstring& cache) {
    if (language.empty() || language == kLanguageOriginal) return false;
    std::wstring tag;
    for (char c : language) tag += static_cast<wchar_t>(c);
    // DIV-0089's precedence (dat_cache::PickOverlay): a cache that has the
    // layer is the one read, whole - its FIRST.DAT or none.
    if (CacheHasLayer(cache, L"loc", language.c_str()))
        return DatHasChunk(cache + Sep(L"\\loc\\") + tag + Sep(L"\\dat\\FIRST.DAT"), 22, 0);
    return DatHasChunk(game_dir + Sep(L"\\DAT\\") + tag + L".FIRST.DAT", 22, 0);
}

NewGameState ConfigNewGameState(const Config& cfg, const std::string& language, bool has_grid,
                                const std::string& preset_off, const std::vector<std::string>* known) {
    NewGameState s;
    const std::vector<std::string> release = known ? std::vector<std::string>() : ConfigCodeNamesKnown();
    const std::vector<std::string>& have = known ? *known : release;
    const auto knows = [&have](const char* name) { return std::find(have.begin(), have.end(), name) != have.end(); };

    s.name_entry = true;
    bool name_known = true, name_preset = false;
    for (const char* name : kNameEntryCodes) {
        s.name_entry = s.name_entry && !ConfigListTurnsOff(cfg.off, name);
        name_known = name_known && knows(name);
        name_preset = name_preset || ConfigListTurnsOff(preset_off, name);
    }
    if (!name_known) {
        s.name_entry_why = L"This version of the game does not have the name entry screen.";
    } else if (name_preset) {
        s.name_entry_why = L"The preset (Settings, Preset) turns off the name entry screen when the game starts.";
    } else if (!has_grid) {
        if (language.empty() || language == kLanguageOriginal) {
            s.name_entry_why = L"The Chinese (PC script) text has no name entry screen. No copy of the game has its "
                               L"letters.";
        } else {
            const wchar_t* label = nullptr;
            for (const LanguageInfo& l : kLanguages)
                if (language == l.code) label = l.label;
            const std::wstring name = label ? std::wstring(label) : ConfigFromUtf8(language);
            s.name_entry_why = L"The files of this install for " + name +
                               L" do not have the name entry screen. The importer adds it only from a copy of the "
                               L"game that has it (Data, Sources).";
        }
    } else {
        s.name_entry_enabled = true;
    }

    s.options = !ConfigListTurnsOff(cfg.off, kNewGameOptionsCode);
    if (!knows(kNewGameOptionsCode))
        s.options_why = L"This version of the game does not have the options screen at New Game.";
    else if (ConfigListTurnsOff(preset_off, kNewGameOptionsCode))
        s.options_why = L"The preset (Settings, Preset) turns off the options screen at New Game when the game starts.";
    else
        s.options_enabled = true;
    return s;
}

std::string ConfigNewGameOffEdit(const std::string& off, int name_entry, int options) {
    std::string out = off;
    // ConfigBehaviourEdit's `want` is "the list turns it on": here, off= turns
    // the change off, so a cleared box (0) wants the name listed.
    if (name_entry >= 0)
        for (const char* name : kNameEntryCodes) out = ConfigBehaviourEdit(out, name, name_entry == 0);
    if (options >= 0) out = ConfigBehaviourEdit(out, kNewGameOptionsCode, options == 0);
    return out;
}

std::string ConfigModOn(const std::vector<ModAsk>& asks, const std::string& playable, const std::string& on,
                        const std::string& off, std::vector<std::string>& said) {
    std::string out = on;
    for (const ModAsk& a : asks) {
        bool handed = !a.layers.empty();
        for (const std::string& layer : a.layers) handed = handed && ConfigListHas(playable, layer);
        if (!handed) continue;   // its layers did not reach the game: nor do its behaviours
        std::string cut;
        for (const std::string& n : a.needs) {
            if (ConfigListTurnsOff(off, n)) {
                cut += (cut.empty() ? "" : ", ") + n;
                continue;
            }
            said.push_back("the mod " + a.id + " (" + a.name + ") turns on the behavior " + n);
            if (!ConfigListHas(out, n)) out += (out.empty() ? "" : ",") + n;
        }
        if (!cut.empty())
            said.push_back("the mod " + a.id + " (" + a.name + ") is not complete: off= turns off " + cut +
                           ", which it needs. Its data is on");
    }
    return out;
}

bool ConfigModTextOnly(const std::string& kind, const std::string& id, bool needs_any, const std::wstring& cache) {
    if (kind == "reading-row") return true;
    if (kind != "disc-patch" || needs_any) return false;
    const std::string first = "mod-" + id;
    return !CacheHasLayerPart(cache, first.c_str(), L"dat") && !CacheHasLayerPart(cache, first.c_str(), L"exe");
}

std::string ConfigModLayers(const std::wstring& home, const std::wstring& cache, const std::string& wanted,
                            const std::string& language, const std::string& mods_off, std::vector<ModAsk>* asks,
                            const std::vector<std::string>* known, bool ranked) {
    const std::vector<std::string> release = known ? std::vector<std::string>() : ConfigBehavioursKnown();
    const std::vector<std::string>& have = known ? *known : release;
    std::string out = wanted;
    size_t count = 0;
    for (size_t at = 0; !out.empty() && at <= out.size(); ++count) {
        const size_t end = std::min(out.find(',', at), out.size());
        at = end + 1;
    }
    for (const ModInfo& m : ConfigModsInstalled(home)) {
        const bool patch = m.kind == "disc-patch";
        if (m.kind != "table-edit" && !patch) continue;
        if (ConfigListHas(mods_off, m.id)) continue;   // the player's box is not ticked
        if (ranked && !ConfigModTextOnly(m.kind, m.id, !m.needs.empty(), cache)) {
            std::fprintf(stderr, "bof3x-launcher: the mod %s changes more than text; ranked=1 leaves it off\n",
                         m.id.c_str());
            continue;
        }
        // a behaviour this release does not have: the mod is never handed over, not even its data
        if (const std::vector<std::string> lack = ConfigBehavioursMissing(m.needs, have); !lack.empty()) {
            std::string names;
            for (const std::string& n : lack) names += (names.empty() ? "" : ", ") + n;
            std::fprintf(stderr, "bof3x-launcher: the mod %s needs behaviors that this release does not have (%s); "
                         "left off\n", m.id.c_str(), names.c_str());
            continue;
        }
        const std::string first = "mod-" + m.id;
        std::vector<std::string> layers;
        if (patch) {
            // its text is one language's, the disc's the patch was made for
            const std::string tag = m.required.size() == 1 && IsTag(m.required[0]) ? m.required[0] : std::string();
            if (tag.empty()) {
                std::fprintf(stderr, "bof3x-launcher: the mod %s does not name the one language of its text; left "
                             "off\n", m.id.c_str());
                continue;
            }
            // its text layer for the language played: its own, or one its lines were carried over to
            // (docs/disc-patch-round.md 11: mod-<id>-en-150, built where the install holds that text)
            const std::string second = first + "-" + (language.empty() ? tag : language);
            if (language != tag && (!IsTag(language) || !CacheHasLayerPart(cache, second.c_str(), L"dat"))) {
                std::fprintf(stderr, "bof3x-launcher: the mod %s is for %s text, not the language played (%s); left "
                             "off\n", m.id.c_str(), tag.c_str(), language.empty() ? kLanguageOriginal : language.c_str());
                continue;
            }
            if (CacheHasLayerPart(cache, first.c_str(), L"dat") || CacheHasLayerPart(cache, first.c_str(), L"exe"))
                layers.push_back(first);
            if (CacheHasLayerPart(cache, second.c_str(), L"dat")) layers.push_back(second);
        } else if (CacheHasLayerPart(cache, first.c_str(), L"exe")) {
            layers.push_back(first);
        }
        if (layers.empty()) {
            std::fprintf(stderr, "bof3x-launcher: the mod %s is in the list but it is not built (layer %s); "
                         "left off. Build it on the Mods tab.\n", m.id.c_str(), first.c_str());
            continue;
        }
        std::vector<std::string> add;
        for (const std::string& layer : layers)
            if (!ConfigListHas(out, layer)) add.push_back(layer);   // opt= names it already: once is enough
        if (count + add.size() > 16) {   // dat_load.cpp kOptMax; a mod's layers go together
            std::fprintf(stderr, "bof3x-launcher: the game takes 16 layers at most and %d are named already; the "
                         "mod %s is left off\n", static_cast<int>(count), m.id.c_str());
            continue;
        }
        for (const std::string& layer : add) {
            out += (out.empty() ? "" : ",") + layer;
            ++count;
        }
        if (asks) asks->push_back({m.id, m.name, layers, m.needs});
    }
    return out;
}

std::string ConfigModHosted(const std::string& list, std::vector<std::string>& dropped) {
    std::string out;
    const std::vector<std::string> first = dropped;
    for (size_t at = 0; at <= list.size();) {
        const size_t end = std::min(list.find(',', at), list.size());
        const std::string layer = list.substr(at, end - at);
        at = end + 1;
        if (layer.empty()) continue;
        bool orphan = false;
        for (const std::string& d : first)
            orphan = orphan || (d.compare(0, 4, "mod-") == 0 && layer.size() > d.size() + 1 &&
                                layer.compare(0, d.size() + 1, d + "-") == 0 && IsTag(layer.substr(d.size() + 1)));
        if (orphan) {
            dropped.push_back(layer);
            continue;
        }
        out += (out.empty() ? "" : ",") + layer;
    }
    return out;
}

std::string ConfigRubyKey(const std::string& value) {
    std::string k;
    for (char c : value) k += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    if (k == "none") return k;
    // f1..f12 exactly as input_script.cpp's key names spell them: no leading zero, no sign
    static const char* const kNames[] = {"f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "f10", "f11", "f12"};
    for (const char* n : kNames)
        if (k == n) return k;
    return std::string();
}

void ConfigRubyUiDefault(Config& cfg, const std::wstring& home) {
    if (cfg.ruby_ui_named) return;
    for (const ModInfo& m : ConfigModsInstalled(home))
        if (m.kind == "reading-row") {
            cfg.ruby_ui = true;
            return;
        }
}

bool ConfigCacheHasSecondRows(const std::wstring& cache) {
    if (cache.empty()) return false;
    for (const LanguageInfo& over : kLanguages)
        for (const LanguageInfo& main : kLanguages) {
            if (&over == &main) continue;
            const std::string layer = std::string("ruby-") + over.code + "-" + main.code;
            if (bof3::os::IsDirectoryW(cache + Sep(L"\\opt\\") + ConfigFromUtf8(layer))) return true;
        }
    return false;
}

void ConfigSecondRowsDefault(Config& cfg, const std::wstring& cache) {
    if (cfg.second_rows_named) return;
    cfg.second_rows = ConfigCacheHasSecondRows(cache);
}

std::vector<std::string> ConfigSourcesTextLanguages(const std::vector<std::string>& builds) {
    std::vector<std::string> out;
    for (const std::string& b : builds)
        for (const suites_gen::BuildInfo& info : suites_gen::kBuilds) {
            if (b != info.id || info.role == suites_gen::Role::kPc || !ConfigLanguageKnown(info.tag) ||
                std::string_view(info.tag) == kLanguageOriginal)
                continue;
            if (std::find(out.begin(), out.end(), info.tag) == out.end()) out.push_back(info.tag);
        }
    return out;
}

std::string ConfigRubyLayer(const std::string& ruby, const std::string& language) {
    if (ruby.empty() || language.empty() || language == kLanguageOriginal) return std::string();
    return "ruby-" + ruby + "-" + language;
}

std::vector<RubyChoice> ConfigRubyChoices(const std::wstring& game_dir, const std::string& language,
                                          const std::wstring& cache, const std::wstring& music,
                                          const std::wstring& home) {
    std::vector<RubyChoice> out;
    out.push_back({std::string(), L"None", std::wstring()});
    const bool chinese = language.empty() || language == kLanguageOriginal;
    const std::vector<std::string> held = ConfigLanguagesAvailable(game_dir, cache);
    auto built = [&](const std::string& id) {
        const std::string layer = ConfigRubyLayer(id, language);
        return !layer.empty() && ConfigOptInstalled(game_dir, layer.c_str(), cache, music);
    };
    for (const ModInfo& m : ConfigModsInstalled(home)) {
        if (m.kind != "reading-row") continue;
        RubyChoice c{m.id, Wide(m.name) + L" (mod " + Wide(m.version) + L")", std::wstring()};
        std::string lack;
        for (const std::string& t : m.required)
            if (std::find(held.begin(), held.end(), t) == held.end()) lack += (lack.empty() ? "" : ", ") + t;
        if (!lack.empty()) c.why = L"needs " + Wide(lack) + L" text: add that disc on Data, Sources";
        else if (chinese || m.base != language) c.why = L"only with " + Wide(m.base) + L" text: select that language";
        else if (!built(m.id)) c.why = L"not built: build the install on Data, Sources";
        out.push_back(c);
    }
    for (const std::string& tag : held) {
        if (tag == language) continue;
        RubyChoice c{tag, std::wstring(), std::wstring()};
        for (const LanguageInfo& lang : kLanguages)
            if (tag == lang.code) c.label = lang.label;
        if (chinese) c.why = L"not with Chinese text: select a different language";
        // DIV-0156 as amended 2026-12-14: built only when the player asks, by the
        // Sources page's box "Build second-language rows" (second_rows=)
        else if (!built(tag)) c.why = L"not built: select the second-language rows on Data, Sources, then build";
        out.push_back(c);
    }
    // Any other ruby-<x>-<language> layer there is (a layer of a release newer
    // than this launcher, or one built by hand): offered under its own name.
    if (!chinese) {
        const std::string suffix = "-" + language;
        std::vector<std::string> found;
        const std::wstring patterns[] = {cache.empty() ? std::wstring() : cache + Sep(L"\\opt\\ruby-*"),
                                         game_dir + Sep(L"\\DAT\\ruby-*.DAT")};
        for (const std::wstring& pattern : patterns) {
            if (pattern.empty()) continue;
            for (const bof3::os::MatchW& m : bof3::os::MatchesW(pattern)) {
                std::string name = ConfigToUtf8(m.name);
                if (!m.directory) name = name.substr(0, name.find('.'));
                if (name.size() > 5 + suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
                    found.push_back(name.substr(5, name.size() - 5 - suffix.size()));
            }
        }
        std::sort(found.begin(), found.end());
        found.erase(std::unique(found.begin(), found.end()), found.end());
        for (const std::string& id : found) {
            if (std::any_of(out.begin(), out.end(), [&](const RubyChoice& c) { return c.id == id; }) || !built(id))
                continue;
            out.push_back({id, Wide(id) + L" (layer " + Wide(ConfigRubyLayer(id, language)) + L")", std::wstring()});
        }
    }
    return out;
}

std::string ConfigRubyPlayable(const std::wstring& game_dir, const std::string& ruby, const std::string& language,
                               const std::wstring& cache, const std::wstring& music) {
    if (ruby.empty()) return std::string();
    if (ruby.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") != std::string::npos ||
        ruby.front() == '-' || ruby.back() == '-') {
        std::fprintf(stderr, "bof3x-launcher: bof3x.ini's ruby=%s is not a mod's id or a language tag; no row above "
                     "the text\n", ruby.c_str());
        return std::string();
    }
    const std::string layer = ConfigRubyLayer(ruby, language);
    if (layer.empty()) {
        std::fprintf(stderr, "bof3x-launcher: bof3x.ini asks for a row above the text (ruby=%s), but the Chinese "
                     "text is played; no row above it\n", ruby.c_str());
        return std::string();
    }
    if (layer.size() > 23 || !ConfigOptInstalled(game_dir, layer.c_str(), cache, music)) {   // dat_load.cpp kOptName - 1
        std::fprintf(stderr, "bof3x-launcher: bof3x.ini asks for the row above the text ruby=%s, but layer %s is not "
                     "there%s; playing without one\n", ruby.c_str(), layer.c_str(),
                     IsTag(ruby) ? " (the second-language layer is not built)" : " (no such mod built for this language)");
        return std::string();
    }
    return layer;
}

bool ConfigLanguageDefaulted(const Config& cfg) {
    return !cfg.language_named && cfg.language != kLanguageOriginal;
}

bool ConfigCheckEnvironmentLanguage(std::string& error) {
    char lang[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_LANG", lang, sizeof lang);
    if (n == 0 || n >= sizeof lang) return true;
    if (const char* use = RetiredLanguageReplacement(lang)) {
        error = std::string("BOF3X_LANG=") + lang + " is retired; use " + use + " (DIV-0005)";
        return false;
    }
    return true;
}

// ---- The presets (config.h; docs/launcher-settings.md "preset=") ---------------

const PresetInfo* PresetNamed(std::string_view name) {
    for (const PresetInfo& p : kPresets)
        if (name == p.name) return &p;
    return nullptr;
}

const PresetInfo& PresetOf(Preset preset) {
    for (const PresetInfo& p : kPresets)
        if (p.id == preset) return p;
    return kPresets[0];   // unreachable: kPresets holds every Preset
}

const char* PresetActionName(PresetAction action) {
    switch (action) {
    case PresetAction::kNone: return "none";
    case PresetAction::kOff: return "off";
    case PresetAction::kSkippedLanguage: return "skipped-language";
    case PresetAction::kLangGoverned: return "lang-governed";
    case PresetAction::kCannot: return "cannot";
    case PresetAction::kAlsoAvailable: return "also-available";
    case PresetAction::kNever: return "never";
    case PresetAction::kAlreadyOff: return "already-off";
    case PresetAction::kInactive: return "inactive";
    }
    return "none";
}

std::uint8_t PresetLanguageBit(std::string_view language) {
    if (language.empty() || language == kLanguageOriginal) return ledger::kLangOriginal;
    constexpr std::pair<std::string_view, std::uint8_t> kBits[] = {
        {"en-US", ledger::kLangEnUs}, {"en-150", ledger::kLangEn150}, {"fr-FR", ledger::kLangFrFr},
        {"de-DE", ledger::kLangDeDe}, {"ja-JP", ledger::kLangJaJp}};
    static_assert(std::size(kBits) == std::size(kLanguages), "a language without its Languages: bit");
    for (const auto& [tag, bit] : kBits)
        if (language == tag) return bit;
    return 0;
}

namespace {

// The preset's own wish, before the entry's fields say whether it can have it
// (tools/ledger_registry.py wants_off, wants_on).
bool PresetWantsOff(Preset preset, const ledger::Entry& e) {
    switch (preset) {
    case Preset::kRecommended: return false;
    case Preset::kShipped: return true;
    case Preset::kRepaired: return e.tier == ledger::Tier::Sensible || e.tier == ledger::Tier::Extension;
    case Preset::kPlayStation:
        // the owner's call of 2026-10-28: Toward none is a generic repair, tied
        // to no release, and stays; an entry naming a release and not psx goes
        return e.toward != 0 && (e.toward & ledger::kTowardPsx) == 0;
    case Preset::kPsp:
        // the owner's call of 2026-11-23: PlayStation's rule with the PSP's
        // name - Toward none stays; an entry naming a release and not psp goes
        return e.toward != 0 && (e.toward & ledger::kTowardPsp) == 0;
    }
    return false;
}

bool PresetWantsOn(Preset preset, const ledger::Entry& e) {
    if (preset == Preset::kRepaired) return e.tier == ledger::Tier::Intent || e.tier == ledger::Tier::Forced;
    if (preset == Preset::kPlayStation) return (e.toward & ledger::kTowardPsx) != 0;
    if (preset == Preset::kPsp) return (e.toward & ledger::kTowardPsp) != 0;
    return false;
}

bool IsDir(const std::wstring& d) { return bof3::os::IsDirectoryW(d); }

// Why this install cannot take an ini: value, or empty when it can. The Music
// box's own test (src/launcher/ui/page_music.cpp; config_dialog.cpp MusicRefresh's until stage P6) for music=; any other key
// can be set on any install.
std::string IniNotHere(const std::wstring& game_dir, const Config& cfg, const std::string& key,
                       const std::string& value) {
    if (key != "music") return std::string();
    const std::wstring cache = ConfigCacheRoot(cfg), data = ConfigCacheDataRoot(cfg);
    const bool psp_base = ManifestPspBase(CachedManifest(cache));
    const bool songs = !cache.empty() && IsDir(cache + Sep(L"\\base\\bgm"));
    if ((value == "pc" || value == "mp3") && !AnyMatch(game_dir + Sep(L"\\BGM\\*.DAT")))
        return "no BGM\\ folder with the PC's MP3 music in the game folder";
    if (value == "psx" && !(songs && !psp_base)) return "the cache has no PlayStation music";
    if (value == "psp" && !(psp_base ? songs : ConfigOptInstalled(game_dir, "psp-music", data, cache)))
        return "the cache has no PSP music";
    return std::string();
}

// Why this install cannot take an env: value, or empty when it can: the two
// that stop a disc-built install, whose DAT\ is not the PC's and whose .data
// has gaps (DIV-0089, DIV-0101), and the developer's switch to read BOF3.exe.
// BOF3X_EXEIMAGE_STRICT=1 refuses every gap, the accepted ones too; the
// engine's default (unset) refuses only a gap that
// recipes/exe-gaps-accepted.tsv does not answer, and =0 refuses none, so only
// =1 is kept from a disc-built image. Each asks its own question of the
// install's kind (common/cache_manifest.h, docs/exe-retire-round.md X1):
// the cache's record, not BOF3.exe. BOF3X_EXEFILE=1 is the developer's
// switch (docs/exe-retire-round.md, X2): a player's start reads no BOF3.exe,
// so a preset never sets it; the environment's is kept (ConfigPresetPlan).
std::string EnvNotHere(const std::wstring& game_dir, const Config& cfg, const std::string& name,
                       const std::string& value) {
    const CacheManifest m = KindManifest(ConfigCacheRoot(cfg));   // a copy, as ConfigOriginalAvailable's
    const InstallAsk ask = LauncherAsk(game_dir);
    if (name == "BOF3X_CACHE_DATA" && value == "0" && !InstallPcDat(m, ask))
        return "a disc-built install has no PC DAT folder to read in place of the cache";
    if (name == "BOF3X_EXEIMAGE_STRICT" && value != "0" && !InstallImageWhole(m, ask))
        return "a disc-built install has gaps in its .data, and this value stops the game at all "
               "gaps, also at the gaps that this release accepts";
    if (name == "BOF3X_EXEFILE" && value == "1")
        return "a player's start reads the game's tables from the install's own image, not from BOF3.exe; "
               "BOF3X_EXEFILE=1 is a developer's switch (DIV-0212)";
    return std::string();
}

// The variable the launcher sends for an ini key (ConfigApplyEnvironment).
const char* IniVariable(std::string_view key) {
    constexpr std::pair<std::string_view, const char*> kFeeds[] = {
        {"language", "BOF3X_LANG"},       {"opt", "BOF3X_OPT"},       {"ruby", "BOF3X_OPT"},
        {"ruby_key", "BOF3X_RUBY_KEY"},   {"psp", "BOF3X_PSP"},       {"off", "BOF3X_OFF"}, {"on", "BOF3X_ON"},
        {"cache", "BOF3X_CACHE"},         {"music", "BOF3X_MUSIC"},   {"filter", "BOF3X_FILTER"},
        {"background", "BOF3X_BACKGROUND"}, {"screen", "BOF3X_PRESENT"}, {"text_speed", "BOF3X_TEXT_SPEED"},
        {"auto_text", "BOF3X_AUTO_TEXT"}, {"auto_text_speed", "BOF3X_AUTO_TEXT_SPEED"},
        {"unlearned_blue", "BOF3X_UNLEARNED_BLUE"}, {"snap", "BOF3X_SNAP"}, {"wide", "BOF3X_WIDE"},
        {"present", "BOF3X_PRESENT_MODE"},
        {"interp", "BOF3X_INTERP"},       {"fast_transparency", "BOF3X_SDLGPU_TEXEL"}, {"api", "BOF3X_RENDER_API"},
        {"scale", "BOF3X_SCALE"},         {"cheat.exp", "BOF3X_EXP"}, {"cheat.zenny", "BOF3X_ZENNY"},
        {"cheat.steal", "BOF3X_STEAL"},   {"cheat.enemy_info", "BOF3X_ENEMY_INFO"},
        {"cheat.no_fail", "BOF3X_NO_FAIL"}, {"cheat.zig", "BOF3X_ZIG"}, {"cheat.tide", "BOF3X_TIDE"},
        {"cheat.engine", "BOF3X_ENGINE"}, {"cheat.learn", "BOF3X_LEARN"},
        {"cheat.no_battles", "BOF3X_NO_BATTLES"}, {"cheat.keep_items", "BOF3X_KEEP_ITEMS"},
        {"cheat.masters", "BOF3X_MASTERS"}, {"cheat.keep_hp", "BOF3X_KEEP_HP"}, {"cheat.keep_ap", "BOF3X_KEEP_AP"},
        {"cheat.faerie", "BOF3X_FAERIE"},
        {"desert_faerie", "BOF3X_DESERT_FAERIE"}, {"solo.champion", "BOF3X_SOLO"},
        {"achievements", "BOF3X_ACHIEVEMENTS"}, {"ranked", "BOF3X_RANKED"},
        {"notices", "BOF3X_NOTICES"}};
    for (const auto& [k, v] : kFeeds)
        if (key == k) return v;
    return nullptr;
}

bool EnvironmentHas(const std::string& name) { return bof3::os::GetEnv(name.c_str(), nullptr, 0) > 0; }

void AddOnce(std::vector<std::pair<std::string, std::string>>& list, const std::string& k, const std::string& v) {
    for (const auto& kv : list)
        if (kv.first == k) return;
    list.emplace_back(k, v);
}

// `list`'s value for `k`, or nullptr.
const std::string* ValueOf(const std::vector<std::pair<std::string, std::string>>& list, const std::string& k) {
    for (const auto& kv : list)
        if (kv.first == k) return &kv.second;
    return nullptr;
}

// The PSP preset's own setting `key`=`value` into the plan's ini values, in
// place of a value an entry's Switch: put there; that entry's switch is then
// kept, and says so - unless `built_on_entry`: the value was made from the
// entry's (opt=, which the suites edit from an entry's opt=none), which it
// still carries out.
void PresetSetIni(PresetPlan& plan, const std::string& key, const std::string& value, bool built_on_entry = false) {
    for (auto& kv : plan.ini) {
        if (kv.first != key) continue;
        if (kv.second != value && !built_on_entry)
            for (PresetPlan::Item& item : plan.items) {
                if (item.action != PresetAction::kOff) continue;
                for (const ledger::Switch* s = ledger::SwitchesBegin(*item.entry); s != ledger::SwitchesEnd(*item.entry); ++s)
                    if (s->form == ledger::SwitchForm::Ini && ledger::Key(*s) == key && ledger::Value(*s) == kv.second)
                        item.kept.emplace_back(std::string(s->text), "the preset sets " + key + "=" + value +
                                                                         ", the PSP's side");
            }
        kv.second = value;
        return;
    }
    plan.ini.emplace_back(key, value);
}

// The three suites for this install, as the Release Differences
// pages evaluate them (page_versions.cpp SuitesRefresh), over the cache the
// settings name; `opt` the opt= they start from.
std::vector<SuiteState> PresetSuites(const std::wstring& game_dir, const Config& cfg, const std::string& language,
                                     const std::string& opt) {
    const std::wstring cache = ConfigCacheRoot(cfg), data = ConfigCacheDataRoot(cfg);
    SuiteInputs in;
    in.manifest = CachedManifest(cache);
    in.installed = [game_dir, data, cache](const char* layer) { return ConfigOptInstalled(game_dir, layer, data, cache); };
    in.language = language;
    in.opt = opt;
    in.psp = cfg.psp;
    in.defaults = ConfigOptDefaultInstalled(game_dir, data);
    return SuitesEvaluate(in);
}

// The PSP preset's settings (config.h, "PSP alone also sets settings"), after
// the entries' ini: values and before their env: values, so that music=psp
// decides BOF3X_MUSIC as an entry's music=pc does.
void PresetPspSets(PresetPlan& plan, const std::wstring& game_dir, const Config& cfg) {
    using State = PresetPlan::Setting::State;
    // The wide picture: wide=1, the 16:9 picture 426 x 240 (DIV-0041).
    PresetPlan::Setting wide{"wide", "Widescreen: 16:9 - 426 x 240", State::kSet, {}, {}};
    if (EnvironmentHas("BOF3X_WIDE")) {
        wide.state = State::kKept;
        wide.why = "the environment sets BOF3X_WIDE";
    } else {
        PresetSetIni(plan, "wide", "1");
    }
    plan.sets.push_back(wide);

    // The suites, each at the PSP's side, as the pages write that choice: from
    // the opt= the entries left (an entry's opt=none, DIV-0080) or bof3x.ini's.
    const std::string* by_entry = ValueOf(plan.ini, "opt");
    const std::string opt = by_entry ? *by_entry : cfg.opt;
    const std::vector<SuiteState> suites = PresetSuites(game_dir, cfg, plan.language, opt);
    const bool env_opt = EnvironmentHas("BOF3X_OPT"), env_psp = EnvironmentHas("BOF3X_PSP");
    std::vector<int> choice(suites.size(), -1);
    bool set_opt = false, set_psp = false;
    for (std::size_t i = 0; i < suites.size(); ++i) {
        const SuiteState& su = suites[i];
        PresetPlan::Setting st{su.info->id, ConfigToUtf8(su.info->label) + ": PSP", State::kSet, {}, {}};
        if (su.psp_base) {
            st.state = State::kBase;
            st.why = "this install's base is the PSP's";
        } else if (!su.psp_enabled) {
            st.state = State::kNotHere;
            st.why = ConfigToUtf8(su.psp_why);
        } else {
            std::string env;
            if (!su.layers_on.empty() && env_opt) env = "BOF3X_OPT";
            if (!su.codes_on.empty() && env_psp) env += (env.empty() ? "" : " and ") + std::string("BOF3X_PSP");
            if (!env.empty()) {
                st.state = State::kKept;
                st.why = "the environment sets " + env;
            } else {
                choice[i] = 1;
                set_opt = set_opt || !su.layers_on.empty();
                set_psp = set_psp || !su.codes_on.empty();
                for (const SuiteMemberState& m : su.members)
                    if (!m.available && !m.note.empty())
                        st.members_not_here.emplace_back(ConfigToUtf8(m.info->label), ConfigToUtf8(m.note));
            }
        }
        plan.sets.push_back(st);
    }
    if (set_opt)
        PresetSetIni(plan, "opt",
                     SuitesOptEdit(opt, ConfigOptDefaultInstalled(game_dir, ConfigCacheDataRoot(cfg)), suites, choice),
                     true);
    if (set_psp) PresetSetIni(plan, "psp", SuitesPspEdit(cfg.psp, suites, choice));

    // The music: music=psp, the Music page's PSP source (DIV-0150).
    PresetPlan::Setting music{"music", "Music: PSP", State::kSet, {}, {}};
    if (EnvironmentHas("BOF3X_MUSIC")) {
        music.state = State::kKept;
        music.why = "the environment sets BOF3X_MUSIC";
    } else if (const std::string why = IniNotHere(game_dir, cfg, "music", "psp"); !why.empty()) {
        music.state = State::kNotHere;
        music.why = why;
    } else {
        PresetSetIni(plan, "music", "psp");
    }
    plan.sets.push_back(music);
}

}  // namespace

PresetAction PresetClassify(Preset preset, const ledger::Entry& e, std::uint8_t language) {
    const bool off = PresetWantsOff(preset, e), on = PresetWantsOn(preset, e);
    if (!off && !(on && !e.default_on)) return PresetAction::kNone;
    if (e.state != ledger::State::Active) return PresetAction::kInactive;
    if (!ledger::ActsUnder(e, language)) return PresetAction::kSkippedLanguage;
    if (!off) return PresetAction::kAlsoAvailable;
    if (!e.default_on) return PresetAction::kAlreadyOff;
    for (const ledger::Switch* s = ledger::SwitchesBegin(e); s != ledger::SwitchesEnd(e); ++s)
        if (s->form == ledger::SwitchForm::Lang) return PresetAction::kLangGoverned;
    if (e.player == ledger::Player::Never) return PresetAction::kNever;
    if (e.player == ledger::Player::Costly) return PresetAction::kCannot;
    return PresetAction::kOff;   // Player yes (and the retired cheap, read as yes, as the tool does)
}

PresetPlan ConfigPresetPlan(const std::wstring& game_dir, const Config& cfg, Preset preset,
                            const std::string& language) {
    PresetPlan plan;
    plan.preset = preset;
    plan.language = language.empty() ? std::string(kLanguageOriginal) : language;
    const std::uint8_t bit = PresetLanguageBit(plan.language);
    std::vector<std::string> names;
    for (const ledger::Entry& e : ledger::kEntries) {
        const PresetAction action = PresetClassify(preset, e, bit);
        if (action == PresetAction::kNone) continue;
        PresetPlan::Item item{&e, action, {}, {}};
        if (action == PresetAction::kOff) {
            for (const ledger::Switch* s = ledger::SwitchesBegin(e); s != ledger::SwitchesEnd(e); ++s) {
                const std::string key(ledger::Key(*s)), value(ledger::Value(*s)), text(s->text);
                if (s->form == ledger::SwitchForm::Name) {
                    if (std::find(names.begin(), names.end(), key) == names.end()) names.push_back(key);
                } else if (s->form == ledger::SwitchForm::Ini) {
                    if (const std::string why = IniNotHere(game_dir, cfg, key, value); !why.empty())
                        item.not_here.emplace_back(text, why);
                    else if (key == "opt" && !cfg.opt.empty() && cfg.opt != value)
                        item.kept.emplace_back(text, "bof3x.ini's opt= names its own list of layers");
                    else
                        AddOnce(plan.ini, key, value);
                }
            }
        }
        plan.items.push_back(std::move(item));
    }
    if (preset == Preset::kPsp) PresetPspSets(plan, game_dir, cfg);
    // The env: values after every ini: value, so that an ini value of this plan
    // decides its own variable (music=pc and BOF3X_MUSIC=seq: the PC's MP3s).
    for (PresetPlan::Item& item : plan.items) {
        if (item.action != PresetAction::kOff) continue;
        for (const ledger::Switch* s = ledger::SwitchesBegin(*item.entry); s != ledger::SwitchesEnd(*item.entry); ++s) {
            if (s->form != ledger::SwitchForm::Env) continue;
            const std::string name(ledger::Key(*s)), value(ledger::Value(*s)), text(s->text);
            std::string by_ini;
            for (const auto& [k, v] : plan.ini)
                if (const char* var = IniVariable(k); var && name == var) by_ini = k + "=" + v;
            if (EnvironmentHas(name))
                item.kept.emplace_back(text, "the environment sets " + name);
            else if (const std::string why = EnvNotHere(game_dir, cfg, name, value); !why.empty())
                item.not_here.emplace_back(text, why);
            else if (!by_ini.empty())
                item.kept.emplace_back(text, "the preset's " + by_ini + " decides " + name);
            else if (!value.empty())   // an empty value is unset, which the environment already is
                AddOnce(plan.env, name, value);
        }
    }
    for (const std::string& n : names) plan.off += (plan.off.empty() ? "" : ",") + n;
    return plan;
}

bool PresetOverrides(const PresetPlan& plan, std::string_view key) {
    for (const auto& kv : plan.ini)
        if (kv.first == key) return true;
    return false;
}

bool PresetSets(const PresetPlan& plan, std::string_view what) {
    for (const PresetPlan::Setting& s : plan.sets)
        if (s.what == what && s.state == PresetPlan::Setting::State::kSet) return true;
    return false;
}

std::wstring ConfigPresetWhyNot(const std::wstring& game_dir, const Config& cfg, Preset preset) {
    if (preset != Preset::kPsp) return std::wstring();
    for (const SuiteState& s : PresetSuites(game_dir, cfg, kLanguageOriginal, cfg.opt))
        if (s.psp_base || s.psp_enabled) return std::wstring();
    if (IniNotHere(game_dir, cfg, "music", "psp").empty()) return std::wstring();
    return L"This install has no PSP data. Add a PSP disc on the Sources page.";
}

Config ConfigPresetApply(const Config& cfg, const PresetPlan& plan) {
    Config out = cfg;
    for (const auto& [key, value] : plan.ini) {
        std::string error;
        ConfigLoad(key + "=" + value + "\n", out, error);   // read as the ini's own line would be
    }
    if (!plan.off.empty()) out.off = plan.off + (cfg.off.empty() ? "" : "," + cfg.off);
    return out;
}

void ConfigPresetEnvironment(const PresetPlan& plan) {
    if (!EnvironmentHas("BOF3X_PRESET")) SetEnv("BOF3X_PRESET", PresetOf(plan.preset).name);
    for (const auto& [name, value] : plan.env)
        if (!EnvironmentHas(name)) SetEnv(name.c_str(), value.c_str());
}

void ConfigPresetReport(const PresetPlan& plan) {
    int count[9] = {};
    for (const PresetPlan::Item& item : plan.items) ++count[static_cast<int>(item.action)];
    int not_here = 0, kept = 0;
    for (const PresetPlan::Item& item : plan.items) {
        not_here += item.not_here.empty() ? 0 : 1;
        kept += item.kept.empty() ? 0 : 1;
    }
    std::fprintf(stderr, "bof3x-launcher: preset %s, language %s: %d off, %d this build cannot turn off, %d not "
                 "under this language, %d follow the language, %d also available; %d with a switch not on this "
                 "install, %d with a switch kept\n",
                 PresetOf(plan.preset).name, plan.language.c_str(), count[static_cast<int>(PresetAction::kOff)],
                 count[static_cast<int>(PresetAction::kCannot)],
                 count[static_cast<int>(PresetAction::kSkippedLanguage)],
                 count[static_cast<int>(PresetAction::kLangGoverned)],
                 count[static_cast<int>(PresetAction::kAlsoAvailable)], not_here, kept);
    if (!plan.off.empty()) std::fprintf(stderr, "bof3x-launcher: preset: code names to BOF3X_OFF: %s\n", plan.off.c_str());
    std::string line;
    for (const auto& [k, v] : plan.ini) line += (line.empty() ? "" : ", ") + k + "=" + v;
    if (!line.empty()) std::fprintf(stderr, "bof3x-launcher: preset: the game gets %s in place of bof3x.ini's\n", line.c_str());
    line.clear();
    for (const auto& [k, v] : plan.env) line += (line.empty() ? "" : ", ") + k + "=" + v;
    if (!line.empty()) std::fprintf(stderr, "bof3x-launcher: preset: set where the environment has none: %s\n", line.c_str());
    for (const PresetPlan::Setting& s : plan.sets) {
        using State = PresetPlan::Setting::State;
        const char* how = s.state == State::kSet ? "set" : s.state == State::kBase ? "already" :
                          s.state == State::kNotHere ? "not on this install" : "kept";
        std::fprintf(stderr, "bof3x-launcher: preset: %s %s%s%s\n", s.label.c_str(), how, s.why.empty() ? "" : ": ",
                     s.why.c_str());
        for (const auto& [member, why] : s.members_not_here)
            std::fprintf(stderr, "bof3x-launcher: preset: %s, %s not on this install: %s\n", s.label.c_str(),
                         member.c_str(), why.c_str());
    }
    for (const PresetPlan::Item& item : plan.items) {
        for (const auto& [sw, why] : item.not_here)
            std::fprintf(stderr, "bof3x-launcher: preset: DIV-%04u %s not on this install: %s\n",
                         static_cast<unsigned>(item.entry->id), sw.c_str(), why.c_str());
        for (const auto& [sw, why] : item.kept)
            std::fprintf(stderr, "bof3x-launcher: preset: DIV-%04u %s kept: %s\n", static_cast<unsigned>(item.entry->id),
                         sw.c_str(), why.c_str());
    }
}

std::string ConfigLanguagePlayed(const std::wstring& game_dir, const Config& cfg) {
    char lang[8];   // as the DLL reads it (dat_load.cpp g_lang): longer is none
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_LANG", lang, sizeof lang);
    if (n > 0) return n >= sizeof lang || std::strcmp(lang, kLanguageOriginal) == 0 ? kLanguageOriginal : lang;
    if (cfg.language != kLanguageOriginal) {
        const std::vector<std::string> built = ConfigLanguagesAvailable(game_dir, ConfigCacheDataRoot(cfg));
        if (std::find(built.begin(), built.end(), cfg.language) != built.end()) return cfg.language;
    }
    return kLanguageOriginal;
}

bool ConfigPresetFromEnvironment(Config& cfg, std::string& error) {
    char name[32];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_PRESET", name, sizeof name);
    if (n == 0) return true;
    const PresetInfo* p = n < sizeof name ? PresetNamed(name) : nullptr;
    if (!p) {
        error = std::string("BOF3X_PRESET=") + (n < sizeof name ? name : "(too long)") +
                " is not a preset. Use recommended, shipped, repaired, playstation or psp (docs/launcher-settings.md).";
        return false;
    }
    if (p->id != cfg.preset)
        std::fprintf(stderr, "bof3x-launcher: BOF3X_PRESET=%s in the environment, in place of bof3x.ini's preset=%s\n",
                     p->name, PresetOf(cfg.preset).name);
    cfg.preset = p->id;
    return true;
}

}  // namespace bof3x
