#include "launcher/mods_config.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "launcher/launcher_io.h"
#include "launcher/suites.h"
#include "os/wide_file.h"

namespace bof3x {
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
      out += e;  // \" \\ \/
    }
  }
  if (at < v.size()) ++at;  // the closing quote
  return out;
}

std::wstring Wide(const std::string& s) {
  return ConfigFromUtf8(s);
}

}  // namespace

std::vector<ModInfo> ConfigModsInstalled(const std::wstring& home) {
  std::vector<ModInfo> out;
  std::string text;
  if (home.empty() || !ReadWhole(home + JoinSep(L"\\mods.toml"), text)) return out;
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

std::string ConfigModOn(const std::vector<ModAsk>& asks, const std::string& playable, const std::string& on,
                        const std::string& off, std::vector<std::string>& said) {
  std::string out = on;
  for (const ModAsk& a : asks) {
    bool handed = !a.layers.empty();
    for (const std::string& layer : a.layers) handed = handed && ConfigListHas(playable, layer);
    if (!handed) continue;  // its layers did not reach the game: nor do its behaviours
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
  return !ConfigCacheHasLayerPart(cache, first.c_str(), L"dat") &&
         !ConfigCacheHasLayerPart(cache, first.c_str(), L"exe");
}

std::string ConfigModLayers(const std::wstring& home, const std::wstring& cache, const std::string& wanted,
                            const std::string& language, const std::string& mods_off, std::vector<ModAsk>* asks,
                            const std::vector<std::string>* known, bool ranked) {
  const std::vector<std::string> release = known ? std::vector<std::string>() : ConfigBehavioursKnown();
  const std::vector<std::string>& have = known ? *known : release;
  std::string out = wanted;
  size_t count = 0;
  if (!out.empty()) ForEachComma(out, [&count](std::string_view) { ++count; });
  for (const ModInfo& m : ConfigModsInstalled(home)) {
    const bool patch = m.kind == "disc-patch";
    if (m.kind != "table-edit" && !patch) continue;
    if (ConfigListHas(mods_off, m.id)) continue;  // the player's box is not ticked
    if (ranked && !ConfigModTextOnly(m.kind, m.id, !m.needs.empty(), cache)) {
      std::fprintf(stderr, "bof3x-launcher: the mod %s changes more than text; ranked=1 leaves it off\n", m.id.c_str());
      continue;
    }
    // a behaviour this release does not have: the mod is never handed over, not even its data
    if (const std::vector<std::string> lack = ConfigBehavioursMissing(m.needs, have); !lack.empty()) {
      std::string names;
      for (const std::string& n : lack) names += (names.empty() ? "" : ", ") + n;
      std::fprintf(stderr,
                   "bof3x-launcher: the mod %s needs behaviors that this release does not have (%s); "
                   "left off\n",
                   m.id.c_str(), names.c_str());
      continue;
    }
    const std::string first = "mod-" + m.id;
    std::vector<std::string> layers;
    if (patch) {
      // its text is one language's, the disc's the patch was made for
      const std::string tag =
          m.required.size() == 1 && ConfigIsLanguageTag(m.required[0]) ? m.required[0] : std::string();
      if (tag.empty()) {
        std::fprintf(stderr,
                     "bof3x-launcher: the mod %s does not name the one language of its text; left "
                     "off\n",
                     m.id.c_str());
        continue;
      }
      // its text layer for the language played: its own, or one its lines were carried over to
      // (docs/disc-patch-round.md 11: mod-<id>-en-150, built where the install holds that text)
      const std::string second = first + "-" + (language.empty() ? tag : language);
      if (language != tag &&
          (!ConfigIsLanguageTag(language) || !ConfigCacheHasLayerPart(cache, second.c_str(), L"dat"))) {
        std::fprintf(stderr,
                     "bof3x-launcher: the mod %s is for %s text, not the language played (%s); left "
                     "off\n",
                     m.id.c_str(), tag.c_str(), language.empty() ? kLanguageOriginal : language.c_str());
        continue;
      }
      if (ConfigCacheHasLayerPart(cache, first.c_str(), L"dat") ||
          ConfigCacheHasLayerPart(cache, first.c_str(), L"exe"))
        layers.push_back(first);
      if (ConfigCacheHasLayerPart(cache, second.c_str(), L"dat")) layers.push_back(second);
    } else if (ConfigCacheHasLayerPart(cache, first.c_str(), L"exe")) {
      layers.push_back(first);
    }
    if (layers.empty()) {
      std::fprintf(stderr,
                   "bof3x-launcher: the mod %s is in the list but it is not built (layer %s); "
                   "left off. Build it on the Mods tab.\n",
                   m.id.c_str(), first.c_str());
      continue;
    }
    std::vector<std::string> add;
    for (const std::string& layer : layers)
      if (!ConfigListHas(out, layer)) add.push_back(layer);  // opt= names it already: once is enough
    if (count + add.size() > 16) {                           // dat_load.cpp kOptMax; a mod's layers go together
      std::fprintf(stderr,
                   "bof3x-launcher: the game takes 16 layers at most and %d are named already; the "
                   "mod %s is left off\n",
                   static_cast<int>(count), m.id.c_str());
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
  ForEachComma(list, [&](std::string_view layer) {
    if (layer.empty()) return;
    bool orphan = false;
    for (const std::string& d : first)
      orphan =
          orphan || (d.compare(0, 4, "mod-") == 0 && layer.size() > d.size() + 1 &&
                     layer.compare(0, d.size() + 1, d + "-") == 0 && ConfigIsLanguageTag(layer.substr(d.size() + 1)));
    if (orphan) {
      dropped.emplace_back(layer);
      return;
    }
    if (!out.empty()) out += ',';
    out.append(layer);
  });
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
      if (bof3::os::IsDirectoryW(cache + JoinSep(L"\\opt\\") + ConfigFromUtf8(layer))) return true;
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
    const std::wstring patterns[] = {cache.empty() ? std::wstring() : cache + JoinSep(L"\\opt\\ruby-*"),
                                     game_dir + JoinSep(L"\\DAT\\ruby-*.DAT")};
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
      if (std::any_of(out.begin(), out.end(), [&](const RubyChoice& c) { return c.id == id; }) || !built(id)) continue;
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
    std::fprintf(stderr,
                 "bof3x-launcher: bof3x.ini's ruby=%s is not a mod's id or a language tag; no row above "
                 "the text\n",
                 ruby.c_str());
    return std::string();
  }
  const std::string layer = ConfigRubyLayer(ruby, language);
  if (layer.empty()) {
    std::fprintf(stderr,
                 "bof3x-launcher: bof3x.ini asks for a row above the text (ruby=%s), but the Chinese "
                 "text is played; no row above it\n",
                 ruby.c_str());
    return std::string();
  }
  if (layer.size() > 23 || !ConfigOptInstalled(game_dir, layer.c_str(), cache, music)) {  // dat_load.cpp kOptName - 1
    std::fprintf(stderr,
                 "bof3x-launcher: bof3x.ini asks for the row above the text ruby=%s, but layer %s is not "
                 "there%s; playing without one\n",
                 ruby.c_str(), layer.c_str(),
                 ConfigIsLanguageTag(ruby) ? " (the second-language layer is not built)"
                                           : " (no such mod built for this language)");
    return std::string();
  }
  return layer;
}

}  // namespace bof3x
