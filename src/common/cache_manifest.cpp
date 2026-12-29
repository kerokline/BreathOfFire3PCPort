#include "common/cache_manifest.h"

#include <filesystem>
#include <fstream>
#include <cstdint>

#include <algorithm>
#include <string>
#include <vector>

#include "os/env.h"
#include "os/wide_file.h"
#include "os/wide_text.h"

namespace bof3x {
namespace {

std::string Trim(const std::string& s) {
    const size_t b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos) return std::string();
    return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

// Every basic string ("...", JSON escapes as toml_str writes them) on `line`,
// in order. \" and \\ are unescaped; any other escape is kept as written, which
// is enough for build ids, layer names and paths.
std::vector<std::string> Strings(const std::string& line) {
    std::vector<std::string> out;
    size_t i = 0;
    while ((i = line.find('"', i)) != std::string::npos) {
        std::string s;
        size_t j = i + 1;
        for (; j < line.size() && line[j] != '"'; ++j) {
            if (line[j] == '\\' && j + 1 < line.size()) {
                const char e = line[++j];
                if (e != '"' && e != '\\') s += '\\';
                s += e;
            } else {
                s += line[j];
            }
        }
        if (j >= line.size()) break;   // unterminated: not a string
        out.push_back(s);
        i = j + 1;
    }
    return out;
}

// `value` as exactly one string, or false.
bool OneString(const std::string& value, std::string& out) {
    if (value.size() < 2 || value.front() != '"') return false;
    const std::vector<std::string> s = Strings(value);
    if (s.size() != 1) return false;
    out = s[0];
    return true;
}

// `value` as a one-line array of strings, or false.
bool StringList(const std::string& value, std::vector<std::string>& out) {
    if (value.size() < 2 || value.front() != '[' || value.back() != ']') return false;
    out = Strings(value);
    // Nothing but strings, commas and blanks between the brackets.
    bool in = false;
    for (size_t i = 1; i + 1 < value.size(); ++i) {
        const char c = value[i];
        if (c == '"' && value[i - 1] != '\\') in = !in;
        else if (!in && c != ',' && c != ' ' && c != '\t') return false;
    }
    return !in;
}

bool Contains(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

}  // namespace

CacheManifest ManifestParse(const std::string& text) {
    CacheManifest m;
    m.present = true;
    std::string table, array_key, exe_build, ra_build, ra_hash;
    bool in_array = false, tables_given = false;
    auto list_layer = [&m](const std::string& name) {
        if (!name.empty() && !Contains(m.opt_layers, name)) m.opt_layers.push_back(name);
    };
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = Trim(text.substr(at, end - at));
        at = end + 1;
        if (in_array) {
            if (line == "]") {
                in_array = false;
            } else if (table == "cache" && array_key == "assets") {
                // ["AREA000.DAT", 1, "loc/zh-CN", "pc-zh:chunk", "<sha256>"]: the slot is no string.
                // Only a row that names a source counts: a disc-built cache lists the
                // layer's slots too, each with an empty source (275 such rows in a
                // manifest of 2026-10-29, none with a source; a PC's has 475, every
                // one with a source).
                if (!m.zh_rows) {
                    const std::vector<std::string> s = Strings(line);
                    m.zh_rows = s.size() >= 3 && s[1] == "loc/zh-CN" && !s[2].empty();
                }
            } else if (table == "cache" && array_key == "bgm") {
                // ["base/bgm/000.DAT", "psx-us:seq:BGM000.EMI#1", "<sha256>"]
                if (m.bgm_build.empty()) {
                    const std::vector<std::string> s = Strings(line);
                    if (s.size() >= 2) m.bgm_build = s[1].substr(0, s[1].find(':'));
                }
            } else if (table == "cache" && array_key == "opt") {
                // ["AREA004.DAT", "opt/area4-walls", 0, "psx-us:copy:...", "<sha256>"]
                const std::vector<std::string> s = Strings(line);
                if (s.size() >= 2 && s[1].compare(0, 4, "opt/") == 0) list_layer(s[1].substr(4));
            } else if (table == "psp_layers" && array_key == "rows") {
                // ["psp-music", "opt/psp-music/bgm/000.DAT", "psp-eu:ppms:...", "<sha256>"]
                const std::vector<std::string> s = Strings(line);
                if (s.size() >= 2 && s[1].compare(0, 4 + s[0].size() + 1, "opt/" + s[0] + "/") == 0) list_layer(s[0]);
            }
            continue;
        }
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            table = line;
            while (!table.empty() && table.front() == '[') table.erase(table.begin());
            while (!table.empty() && table.back() == ']') table.pop_back();
            table = Trim(table);
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq)), value = Trim(line.substr(eq + 1));
        if (!value.empty() && value.front() == '[' && value.back() != ']') {
            in_array = true;
            array_key = key;
            continue;
        }
        std::string s;
        if (table == "source" && key == "build") {
            if (OneString(value, s) && !Contains(m.sources, s)) m.sources.push_back(s);
        } else if (table == "build" && key == "base_policy") {
            if (!OneString(value, s) || (s != "psp" && s != "psx")) {
                if (m.error.empty())
                    m.error = "manifest.toml's [build] base_policy is " + value + ", neither \"psp\" nor \"psx\"";
            } else {
                m.base_policy = s;
            }
        } else if (table == "build" && key == "exe_tables_from") {
            std::vector<std::string> list;
            if (OneString(value, s)) {
                list.push_back(std::move(s));
                m.exe_tables_from = std::move(list);
            } else if (StringList(value, list)) {
                m.exe_tables_from = std::move(list);
            } else if (m.error.empty()) {
                m.error = "manifest.toml's [build] exe_tables_from is " + value + ", neither a build id nor a list of them";
            }
            tables_given = true;
        } else if (table == "build" && key == "install_kind") {
            if (!OneString(value, s) || (s != "pc" && s != "disc")) {
                if (m.error.empty())
                    m.error = "manifest.toml's [build] install_kind is " + value + ", neither \"pc\" nor \"disc\"";
            } else {
                m.install_kind = s;
            }
        } else if (table == "exe" && key == "build") {
            if (OneString(value, s)) exe_build = s;
        } else if (table == "snd" && key == "build") {
            if (OneString(value, s)) m.snd_build = s;
        } else if (table == "snd_jingles" && key == "build") {
            if (OneString(value, s)) m.snd_jingles_build = s;
        } else if (table == "snd_jingles" && key == "dir") {
            if (OneString(value, s)) m.snd_jingles_dir = s;
        } else if (table == "retroachievements" && key == "build") {
            if (OneString(value, s)) ra_build = s;
        } else if (table == "retroachievements" && key == "hash") {
            if (OneString(value, s)) ra_hash = s;
        }
    }
    // The hash counts only as the US PlayStation disc's, and only as 32 hex digits.
    bool hex = ra_hash.size() == 32;
    for (const char c : ra_hash) hex = hex && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    if (hex && ra_build == "psx-us") m.ra_hash = ra_hash;
    if (!tables_given && !exe_build.empty()) m.exe_tables_from.push_back(exe_build);
    return m;
}

CacheManifest ManifestRead(const std::wstring& cache) {
    if (cache.empty()) return CacheManifest();
    std::ifstream f(std::filesystem::path(cache) / L"manifest.toml", std::ios::binary);
    if (!f) return CacheManifest();
    std::string text;
    std::vector<char> buf(65536);   // not on the stack: the DLL reads it on a game thread's
    while (f.read(buf.data(), static_cast<std::streamsize>(buf.size())) || f.gcount() > 0) text.append(buf.data(), static_cast<std::size_t>(f.gcount()));
    return ManifestParse(text);
}

bool ManifestOffersLayer(const CacheManifest& m, const std::string& layer) {
    return !m.present || Contains(m.opt_layers, layer);
}

std::string ManifestRefusal(const CacheManifest& m, const std::string& where) {
    if (m.error.empty()) return std::string();
    return m.error + " (" + where + "): not guessed - rebuild the cache with tools/importer.py build, or correct "
           "the line";
}

InstallKind ManifestInstallKind(const CacheManifest& m) {
    if (!m.present) return InstallKind::kNone;
    if (m.install_kind == "pc") return InstallKind::kPc;
    if (m.install_kind == "disc") return InstallKind::kDisc;
    return m.zh_rows ? InstallKind::kPc : InstallKind::kDisc;   // a manifest from before the key
}

std::string ManifestKindNoteOnce(const CacheManifest& m) {
    static bool s_said = false;
    if (s_said || !ManifestKindFromRows(m)) return std::string();
    s_said = true;
    return std::string("the cache's manifest.toml has no [build] install_kind (a cache built before it): read as ") +
           (ManifestInstallKind(m) == InstallKind::kPc ? "a PC install, from its loc/zh-CN rows"
                                                        : "a disc-built install, as it has no loc/zh-CN row");
}

bool InstallExeFileSwitch() {
    char v[4];
    return bof3::os::GetEnv("BOF3X_EXEFILE", v, sizeof v) == 1 && v[0] == '1';
}

bool InstallPcDat(const CacheManifest& m, const InstallAsk& ask) {
    if (ask.developer) return ask.exe_present;
    switch (ManifestInstallKind(m)) {
        case InstallKind::kPc: return true;
        case InstallKind::kDisc: return false;
        case InstallKind::kNone: break;
    }
    return ask.no_cache;
}

bool InstallChineseText(const CacheManifest& m, bool zh_layer, const InstallAsk& ask) {
    return zh_layer || InstallPcDat(m, ask);
}

bool InstallImageWhole(const CacheManifest& m, const InstallAsk& ask) {
    if (ask.developer || !m.present || m.exe_tables_from.empty()) return InstallPcDat(m, ask);
    return m.exe_tables_from.size() == 1 && m.exe_tables_from[0] == "pc-zh";
}

bool InstallGameFolder(const std::wstring& dir) {
    return !dir.empty() && bof3::os::IsFileW(dir + L"\\DAT\\FIRST.DAT");   // PathW: a backslash is a separator on POSIX too
}

CacheManifest ManifestReadEnvironment(std::string* where) {
    for (const wchar_t* name : {L"BOF3X_CACHE", L"BOF3X_EXEIMAGE"}) {
        const std::uint32_t need = bof3::os::GetEnvW(name, nullptr, 0);
        if (need == 0) continue;
        std::wstring path(need, L'\0');
        const std::uint32_t n = bof3::os::GetEnvW(name, path.data(), need);
        if (n == 0 || n >= need) continue;
        path.resize(n);
        while (!path.empty() && (path.back() == L'\\' || path.back() == L'/')) path.pop_back();
        if (where) *where = bof3::os::Utf8OfWide(path + L"\\manifest.toml");
        return ManifestRead(path);
    }
    return CacheManifest();
}

}  // namespace bof3x
