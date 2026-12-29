#include "launcher/config.h"

#include "launcher/launcher_io.h"
#include "launcher/mods_config.h"
#include "launcher/page_state.h"
#include "launcher/presets.h"
#include "launcher/suites.h"
#include "common/cache_manifest.h"
#include "common/home.h"
#include "common/minigames.h"
#include "common/code_names.h"   // the behaviours block: the release's behaviours (docs/mods.md 11)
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
#include <string>
#include <string_view>
#include <vector>

namespace bof3x {

// The cache's manifest through the one reader the DLL shares
// (common/cache_manifest.h), read again only when the file changes: the
// dialog asks for a layer many times over a manifest of some megabytes.
const CacheManifest& ConfigCachedManifest(const std::wstring& cache) {
    static std::wstring s_root;
    static std::uint64_t s_time = 0;
    static std::uint64_t s_size = ~0ull;
    static bool s_read = false;
    static CacheManifest s_man;
    std::uint64_t size = ~0ull, time = 0;
    const bool there = !cache.empty() && bof3::os::StampW(cache + JoinSep(L"\\manifest.toml"), &size, &time);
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
bool ConfigCacheHasLayerPart(const std::wstring& cache, const char* name, const wchar_t* part) {
    if (cache.empty() || !ManifestOffersLayer(ConfigCachedManifest(cache), name)) return false;
    std::wstring pattern = cache + JoinSep(L"\\opt\\");
    for (const char* c = name; *c; ++c) pattern += static_cast<wchar_t>(*c);
    pattern += JoinSep(L"\\");
    pattern += part;
    if (std::wcscmp(part, L"exe") != 0) return bof3::os::AnyMatchW(pattern + JoinSep(L"\\*.DAT"));
    return bof3::os::AnyMatchW(pattern + JoinSep(L"\\tables.toml")) ||
           bof3::os::AnyMatchW(pattern + JoinSep(L"\\place.toml"));
}

// DIV-0089: <cache>\<kind>\<name>\dat\ holds a .DAT - the DLL's own test
// (dat_cache::HasLayer). An opt\ layer counts only when the cache's manifest
// lists it, or the cache has no manifest (the code review of 2026-10-12: a
// build that stopped part-way left layers with no rows, which were offered and
// played unverified). `music` is the cache the music reads - BOF3X_CACHE
// whatever BOF3X_CACHE_DATA says (docs/cache-read.md 6) - where a layer's bgm
// part is asked; the other parts are asked in `cache`, empty under
// BOF3X_CACHE_DATA=0. An empty `music` is `cache`.
bool ConfigCacheHasLayer(const std::wstring& cache, const wchar_t* kind, const char* name,
                         const std::wstring& music) {
    const bool opt = std::wcscmp(kind, L"opt") == 0;
    // TG (docs/launcher-suites.md 9): an optional layer of songs, sound files or
    // .data ranges - the DLL's own test (dat_cache::HasLayerPart)
    if (opt && ConfigCacheHasLayerPart(music.empty() ? cache : music, name, L"bgm")) return true;
    if (cache.empty()) return false;
    if (opt && !ManifestOffersLayer(ConfigCachedManifest(cache), name)) return false;
    std::wstring pattern = cache + JoinSep(L"\\") + kind + JoinSep(L"\\");
    for (const char* c = name; *c; ++c) pattern += static_cast<wchar_t>(*c);
    if (bof3::os::AnyMatchW(pattern + JoinSep(L"\\dat\\*.DAT"))) return true;
    return opt && (ConfigCacheHasLayerPart(cache, name, L"snd") || ConfigCacheHasLayerPart(cache, name, L"exe"));
}

bool ConfigIsLanguageTag(std::string_view s) {
    for (const LanguageInfo& lang : kLanguages)
        if (s == lang.code) return true;
    return false;
}

namespace {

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

void ConfigLoadText(const std::string& text, Config& cfg, std::string& error) { ConfigLoad(text, cfg, error); }

bool ConfigSave(const std::wstring& path, const Config& cfg) { return bof3::os::WriteWholeW(path, ConfigText(cfg)); }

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
            size_t count = 0;
            bool listed = false;
            if (!wanted.empty()) {
                ForEachComma(wanted, [&](std::string_view tok) {
                    listed = listed || tok == ruby;
                    ++count;
                });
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
        if (ConfigBehaviourOn(EnvString("BOF3X_ON"), EnvString("BOF3X_OFF"), kSoloBehaviour))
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
    if (!ReadWhole(game_dir + JoinSep(L"\\BOF3.CFG"), text)) return;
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
    const std::wstring path = game_dir + JoinSep(L"\\BOF3.CFG");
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

    if (!bof3::os::WriteWholeW(path, out)) {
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
        std::wstring pattern = game_dir + JoinSep(L"\\DAT\\");
        for (const char* c = lang.code; *c; ++c) pattern += static_cast<wchar_t>(*c);
        pattern += L".*";
        if (!bof3::os::AnyMatchW(pattern) && !ConfigCacheHasLayer(cache, L"loc", lang.code)) continue;  // DIV-0089
        out.push_back(lang.code);
    }
    return out;
}

std::string ConfigOptPlayable(const std::wstring& game_dir, const std::string& opt, const std::string& language,
                              const std::wstring& cache, const std::wstring& music) {
    std::string out;
    ForEachComma(opt, [&](std::string_view layer_view) {
        if (layer_view.empty()) return;
        const std::string layer(layer_view);
        std::wstring pattern = game_dir + JoinSep(L"\\DAT\\");
        for (char c : layer) pattern += static_cast<wchar_t>(c);
        pattern += L".*";
        if (!bof3::os::AnyMatchW(pattern) && !ConfigCacheHasLayer(cache, L"opt", layer.c_str(), music)) {  // DIV-0089: or the cache's
            std::fprintf(stderr, "bof3x-launcher: bof3x.ini asks for layer %s, but DAT\\%s.* is not there%s\n",
                         layer.c_str(), layer.c_str(),
                         !cache.empty()   ? ", nor in the cache's opt\\ as its manifest lists it"
                         : !music.empty() ? " (BOF3X_CACHE_DATA=0: of the cache's layers only a music part is read)"
                                          : "");
            return;
        }
        // The DLL's own test (dat_load.cpp ReadOptLayers), so what passes
        // here never stops the game at start-up.
        const char* tag = LayerLanguage(layer.c_str());
        if (tag && !SamePrimaryLanguage(language.c_str(), tag)) {
            std::fprintf(stderr, "bof3x-launcher: layer %s is %s text, not the language played (%s); left off\n",
                         layer.c_str(), tag, language.empty() ? kLanguageOriginal : language.c_str());
            return;
        }
        if (!out.empty()) out += ',';
        out += layer;
    });
    return out;
}

bool ConfigOptInstalled(const std::wstring& game_dir, const char* layer, const std::wstring& cache,
                        const std::wstring& music) {
    std::wstring pattern = game_dir + JoinSep(L"\\DAT\\");
    for (const char* c = layer; *c; ++c) pattern += static_cast<wchar_t>(*c);
    pattern += L".*.DAT";   // the DLL's own pattern (dat_load.cpp ReadOptLayers)
    return bof3::os::AnyMatchW(pattern) || ConfigCacheHasLayer(cache, L"opt", layer, music);  // DIV-0089: or the cache's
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
        played = SplitComma(opt, /*skip_empty=*/false);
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
    bool has_psp_music = false;
    ForEachComma(opt, [&has_psp_music](std::string_view tok) {
        if (tok == "psp-music") has_psp_music = true;
    });
    return has_psp_music ? "psp" : "psx";
}

bool ConfigOptValid(const std::string& opt, std::string& why) {
    if (opt.empty() || opt == "none") return true;
    std::vector<std::string> names;
    bool ok = true;
    ForEachComma(opt, [&](std::string_view tok) {
        if (!ok) return;
        const std::string name(tok);
        if (name.empty()) {
            why = "an empty layer name (two commas, or one at an end)";
            ok = false;
            return;
        }
        if (name.size() > 23) {   // dat_load.cpp kOptName - 1
            why = "layer \"" + name + "\" is longer than 23 characters";
            ok = false;
            return;
        }
        if (name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") !=
            std::string::npos) {
            why = "layer \"" + name + "\" has a character other than a letter, digit or -";
            ok = false;
            return;
        }
        if (name == "none" || name == "original") {
            why = "\"" + name + "\" in a list; opt=none alone turns every layer off";
            ok = false;
            return;
        }
        if (std::find(names.begin(), names.end(), name) != names.end()) {
            why = "layer " + name + " named twice";
            ok = false;
            return;
        }
        names.push_back(name);
    });
    if (!ok) return false;
    if (names.size() > 16) {   // dat_load.cpp kOptMax (8 until the suites' engine half, 2026-10-12)
        why = "more than 16 layers";
        return false;
    }
    return true;
}

std::string ConfigOptHosted(const std::string& list, const std::wstring& cache, std::vector<std::string>& dropped) {
    std::string out;
    ForEachComma(list, [&](std::string_view tok) {
        if (tok.empty()) return;
        const std::string layer(tok);
        bool refused = false;
        for (const char* part : kHostedRefusesParts) {
            // the recipe's part kind (recipes/psp-layers.toml), then the cache's
            // tree as the DLL tests it (a layer no recipe of ours names)
            for (const suites_gen::LayerPart& lp : suites_gen::kLayerParts)
                refused = refused || (layer == lp.layer && std::strcmp(lp.part, part) == 0);
            std::wstring wpart;
            for (const char* c = part; *c; ++c) wpart += static_cast<wchar_t>(*c);
            refused = refused || ConfigCacheHasLayerPart(cache, layer.c_str(), wpart.c_str());
        }
        if (refused) {
            dropped.push_back(layer);
            return;
        }
        if (!out.empty()) out += ',';
        out += layer;
    });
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
    bool ok = true;
    ForEachComma(psp, [&](std::string_view tok) {
        if (!ok) return;
        const std::string name(tok);
        if (std::find(known.begin(), known.end(), name) == known.end()) {
            why = name.empty() ? std::string("an empty item (two commas, or one at an end)")
                               : "\"" + name + "\" is not one of the PSP's changes (" + items + ")";
            ok = false;
            return;
        }
        if (std::find(seen.begin(), seen.end(), name) != seen.end()) {
            why = name + " named twice";
            ok = false;
            return;
        }
        seen.push_back(name);
    });
    return ok;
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
InstallAsk ConfigLauncherAsk(const std::wstring& game_dir, bool hosted) {
    InstallAsk ask;
    ask.developer = hosted || InstallExeFileSwitch();
    ask.exe_present = ask.developer && bof3::os::AnyMatchW(game_dir + JoinSep(L"\\BOF3.exe"));
    ask.no_cache = true;
    return ask;
}

// The manifest the kind is read from: `cache`, or with none the cache the
// environment names (BOF3X_CACHE, else BOF3X_EXEIMAGE), as the engine reads it.
// A manifest from before install_kind is said once.
const CacheManifest& ConfigKindManifest(const std::wstring& cache) {
    std::wstring root = cache;
    for (const wchar_t* name : {L"BOF3X_CACHE", L"BOF3X_EXEIMAGE"}) {
        if (!root.empty()) break;
        ReadEnvW(name, root);
    }
    const CacheManifest& m = ConfigCachedManifest(root);
    if (const std::string note = ManifestKindNoteOnce(m); !note.empty())
        std::fprintf(stderr, "bof3x-launcher: %s\n", note.c_str());
    return m;
}

bool ConfigOriginalAvailable(const std::wstring& game_dir, const std::wstring& cache, bool hosted) {
    const bool zh_layer = ConfigCacheHasLayer(cache, L"loc", "zh-CN");
    const CacheManifest m = ConfigKindManifest(cache);   // a copy: ConfigCachedManifest's slot may be read again for another root
    return InstallChineseText(m, zh_layer, ConfigLauncherAsk(game_dir, hosted));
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

// ---- Shared list, behaviour, and code-name helpers ----------------------------

bool ConfigListHas(const std::string& list, const std::string& name) {
    bool found = false;
    ForEachComma(list, [&](std::string_view tok) {
        if (TrimView(tok) == name) found = true;
    });
    return found;
}

std::string ConfigListSet(const std::string& list, const std::string& name, bool on) {
    std::string out;
    ForEachComma(list, [&](std::string_view tok) {
        const std::string_view item = TrimView(tok);
        if (!item.empty() && item != name) {
            if (!out.empty()) out += ',';
            out.append(item);
        }
    });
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
    bool excluded = false;
    ForEachToken(list, ", ", [&](std::string_view item) {
        if (excluded) return;
        if (item.size() == name.size() + 1 && item[0] == '-' && item.substr(1) == name) {
            excluded = true;  // an exclusion wins wherever it stands
            return;
        }
        if (item == "*" || item == name) listed = true;
    });
    return !excluded && listed;
}

bool ConfigBehaviourOn(const std::string& on, const std::string& off, const std::string& name) {
    return ConfigListTurnsOff(on, name) && !ConfigListTurnsOff(off, name);
}

std::string ConfigBehaviourEdit(const std::string& on, const std::string& name, bool want) {
    if (name.empty() || ConfigListTurnsOff(on, name) == want) return on;
    std::string out;
    ForEachToken(on, ", ", [&](std::string_view item) {  // the game's separators: ',' and ' ' (behaviour.cpp NextToken)
        if (item.empty() || item == name ||
            (item.size() == name.size() + 1 && item[0] == '-' && item.substr(1) == name))
            return;
        if (!out.empty()) out += ',';
        out.append(item);
    });
    const bool now = ConfigListTurnsOff(out, name);  // a `*` turns it on
    if (want && !now) out += (out.empty() ? "" : ",") + name;
    else if (!want && now) out += ",-" + name;
    return out;
}

std::vector<std::string> ConfigCodeNamesKnown() {
    return std::vector<std::string>(bof3::code_names::kNames, bof3::code_names::kNames + bof3::code_names::kCount);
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

}  // namespace bof3x
