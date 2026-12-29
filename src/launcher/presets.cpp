#include "launcher/presets.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "common/cache_manifest.h"
#include "launcher/launcher_io.h"
#include "launcher/suites.h"
#include "os/env.h"
#include "os/process.h"
#include "os/wide_file.h"

namespace bof3x {

const PresetInfo* PresetNamed(std::string_view name) {
  for (const PresetInfo& p : kPresets)
    if (name == p.name) return &p;
  return nullptr;
}

const PresetInfo& PresetOf(Preset preset) {
  for (const PresetInfo& p : kPresets)
    if (p.id == preset) return p;
  return kPresets[0];  // unreachable: kPresets holds every Preset
}

const char* PresetActionName(PresetAction action) {
  switch (action) {
    case PresetAction::kNone:
      return "none";
    case PresetAction::kOff:
      return "off";
    case PresetAction::kSkippedLanguage:
      return "skipped-language";
    case PresetAction::kLangGoverned:
      return "lang-governed";
    case PresetAction::kCannot:
      return "cannot";
    case PresetAction::kAlsoAvailable:
      return "also-available";
    case PresetAction::kNever:
      return "never";
    case PresetAction::kAlreadyOff:
      return "already-off";
    case PresetAction::kInactive:
      return "inactive";
  }
  return "none";
}

std::uint8_t PresetLanguageBit(std::string_view language) {
  if (language.empty() || language == kLanguageOriginal) return ledger::kLangOriginal;
  constexpr std::pair<std::string_view, std::uint8_t> kBits[] = {{"en-US", ledger::kLangEnUs},
                                                                 {"en-150", ledger::kLangEn150},
                                                                 {"fr-FR", ledger::kLangFrFr},
                                                                 {"de-DE", ledger::kLangDeDe},
                                                                 {"ja-JP", ledger::kLangJaJp}};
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
    case Preset::kRecommended:
      return false;
    case Preset::kShipped:
      return true;
    case Preset::kRepaired:
      return e.tier == ledger::Tier::Sensible || e.tier == ledger::Tier::Extension;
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

// Why this install cannot take an ini: value, or empty when it can. The Music
// box's own test (src/launcher/ui/page_music.cpp) for music=; any other key
// can be set on any install.
std::string IniNotHere(const std::wstring& game_dir, const Config& cfg, const std::string& key,
                       const std::string& value) {
  if (key != "music") return std::string();
  const std::wstring cache = ConfigCacheRoot(cfg), data = ConfigCacheDataRoot(cfg);
  const bool psp_base = ManifestPspBase(ConfigCachedManifest(cache));
  const bool songs = !cache.empty() && bof3::os::IsDirectoryW(cache + JoinSep(L"\\base\\bgm"));
  if ((value == "pc" || value == "mp3") && !bof3::os::AnyMatchW(game_dir + JoinSep(L"\\BGM\\*.DAT")))
    return "no BGM\\ folder with the PC's MP3 music in the game folder";
  if (value == "psx" && !(songs && !psp_base)) return "the cache has no PlayStation music";
  if (value == "psp" && !(psp_base ? songs : ConfigOptInstalled(game_dir, "psp-music", data, cache)))
    return "the cache has no PSP music";
  return std::string();
}

// Why this install cannot take an env: value, or empty when it can.
std::string EnvNotHere(const std::wstring& game_dir, const Config& cfg, const std::string& name,
                       const std::string& value) {
  const CacheManifest m = ConfigKindManifest(ConfigCacheRoot(cfg));  // a copy, as ConfigOriginalAvailable's
  const InstallAsk ask = ConfigLauncherAsk(game_dir);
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
  constexpr std::pair<std::string_view, const char*> kFeeds[] = {{"language", "BOF3X_LANG"},
                                                                 {"opt", "BOF3X_OPT"},
                                                                 {"ruby", "BOF3X_OPT"},
                                                                 {"ruby_key", "BOF3X_RUBY_KEY"},
                                                                 {"psp", "BOF3X_PSP"},
                                                                 {"off", "BOF3X_OFF"},
                                                                 {"on", "BOF3X_ON"},
                                                                 {"cache", "BOF3X_CACHE"},
                                                                 {"music", "BOF3X_MUSIC"},
                                                                 {"filter", "BOF3X_FILTER"},
                                                                 {"background", "BOF3X_BACKGROUND"},
                                                                 {"screen", "BOF3X_PRESENT"},
                                                                 {"text_speed", "BOF3X_TEXT_SPEED"},
                                                                 {"auto_text", "BOF3X_AUTO_TEXT"},
                                                                 {"auto_text_speed", "BOF3X_AUTO_TEXT_SPEED"},
                                                                 {"unlearned_blue", "BOF3X_UNLEARNED_BLUE"},
                                                                 {"snap", "BOF3X_SNAP"},
                                                                 {"wide", "BOF3X_WIDE"},
                                                                 {"present", "BOF3X_PRESENT_MODE"},
                                                                 {"interp", "BOF3X_INTERP"},
                                                                 {"api", "BOF3X_RENDER_API"},
                                                                 {"scale", "BOF3X_SCALE"},
                                                                 {"cheat.exp", "BOF3X_EXP"},
                                                                 {"cheat.zenny", "BOF3X_ZENNY"},
                                                                 {"cheat.steal", "BOF3X_STEAL"},
                                                                 {"cheat.enemy_info", "BOF3X_ENEMY_INFO"},
                                                                 {"cheat.no_fail", "BOF3X_NO_FAIL"},
                                                                 {"cheat.zig", "BOF3X_ZIG"},
                                                                 {"cheat.tide", "BOF3X_TIDE"},
                                                                 {"cheat.engine", "BOF3X_ENGINE"},
                                                                 {"cheat.learn", "BOF3X_LEARN"},
                                                                 {"cheat.no_battles", "BOF3X_NO_BATTLES"},
                                                                 {"cheat.keep_items", "BOF3X_KEEP_ITEMS"},
                                                                 {"cheat.masters", "BOF3X_MASTERS"},
                                                                 {"cheat.keep_hp", "BOF3X_KEEP_HP"},
                                                                 {"cheat.keep_ap", "BOF3X_KEEP_AP"},
                                                                 {"cheat.faerie", "BOF3X_FAERIE"},
                                                                 {"desert_faerie", "BOF3X_DESERT_FAERIE"},
                                                                 {"solo.champion", "BOF3X_SOLO"},
                                                                 {"achievements", "BOF3X_ACHIEVEMENTS"},
                                                                 {"ranked", "BOF3X_RANKED"},
                                                                 {"notices", "BOF3X_NOTICES"}};
  for (const auto& [k, v] : kFeeds)
    if (key == k) return v;
  return nullptr;
}

bool EnvironmentHas(const std::string& name) {
  return bof3::os::GetEnv(name.c_str(), nullptr, 0) > 0;
}

void AddOnce(std::vector<std::pair<std::string, std::string>>& list, const std::string& k, const std::string& v) {
  for (const auto& kv : list)
    if (kv.first == k) return;
  list.emplace_back(k, v);
}

const std::string* ValueOf(const std::vector<std::pair<std::string, std::string>>& list, const std::string& k) {
  for (const auto& kv : list)
    if (kv.first == k) return &kv.second;
  return nullptr;
}

void PresetSetIni(PresetPlan& plan, const std::string& key, const std::string& value, bool built_on_entry = false) {
  for (auto& kv : plan.ini) {
    if (kv.first != key) continue;
    if (kv.second != value && !built_on_entry)
      for (PresetPlan::Item& item : plan.items) {
        if (item.action != PresetAction::kOff) continue;
        for (const ledger::Switch* s = ledger::SwitchesBegin(*item.entry); s != ledger::SwitchesEnd(*item.entry); ++s)
          if (s->form == ledger::SwitchForm::Ini && ledger::Key(*s) == key && ledger::Value(*s) == kv.second)
            item.kept.emplace_back(std::string(s->text), "the preset sets " + key + "=" + value + ", the PSP's side");
      }
    kv.second = value;
    return;
  }
  plan.ini.emplace_back(key, value);
}

std::vector<SuiteState> PresetSuites(const std::wstring& game_dir, const Config& cfg, const std::string& language,
                                     const std::string& opt) {
  const std::wstring cache = ConfigCacheRoot(cfg), data = ConfigCacheDataRoot(cfg);
  SuiteInputs in;
  in.manifest = ConfigCachedManifest(cache);
  in.installed = [game_dir, data, cache](const char* layer) {
    return ConfigOptInstalled(game_dir, layer, data, cache);
  };
  in.language = language;
  in.opt = opt;
  in.psp = cfg.psp;
  in.defaults = ConfigOptDefaultInstalled(game_dir, data);
  return SuitesEvaluate(in);
}

void PresetPspSets(PresetPlan& plan, const std::wstring& game_dir, const Config& cfg) {
  using State = PresetPlan::Setting::State;
  PresetPlan::Setting wide{"wide", "Widescreen: 16:9 - 426 x 240", State::kSet, {}, {}};
  if (EnvironmentHas("BOF3X_WIDE")) {
    wide.state = State::kKept;
    wide.why = "the environment sets BOF3X_WIDE";
  } else {
    PresetSetIni(plan, "wide", "1");
  }
  plan.sets.push_back(wide);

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
  return PresetAction::kOff;  // Player yes (and the retired cheap, read as yes, as the tool does)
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
          else AddOnce(plan.ini, key, value);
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
      if (EnvironmentHas(name)) item.kept.emplace_back(text, "the environment sets " + name);
      else if (const std::string why = EnvNotHere(game_dir, cfg, name, value); !why.empty())
        item.not_here.emplace_back(text, why);
      else if (!by_ini.empty()) item.kept.emplace_back(text, "the preset's " + by_ini + " decides " + name);
      else if (!value.empty())  // an empty value is unset, which the environment already is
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
    ConfigLoadText(key + "=" + value + "\n", out, error);  // read as the ini's own line would be
  }
  if (!plan.off.empty()) out.off = plan.off + (cfg.off.empty() ? "" : "," + cfg.off);
  return out;
}

void ConfigPresetEnvironment(const PresetPlan& plan) {
  if (!EnvironmentHas("BOF3X_PRESET")) bof3::os::SetEnv("BOF3X_PRESET", PresetOf(plan.preset).name);
  for (const auto& [name, value] : plan.env)
    if (!EnvironmentHas(name)) bof3::os::SetEnv(name.c_str(), value.c_str());
}

void ConfigPresetReport(const PresetPlan& plan) {
  int count[9] = {};
  for (const PresetPlan::Item& item : plan.items) ++count[static_cast<int>(item.action)];
  int not_here = 0, kept = 0;
  for (const PresetPlan::Item& item : plan.items) {
    not_here += item.not_here.empty() ? 0 : 1;
    kept += item.kept.empty() ? 0 : 1;
  }
  std::fprintf(stderr,
               "bof3x-launcher: preset %s, language %s: %d off, %d this build cannot turn off, %d not "
               "under this language, %d follow the language, %d also available; %d with a switch not on this "
               "install, %d with a switch kept\n",
               PresetOf(plan.preset).name, plan.language.c_str(), count[static_cast<int>(PresetAction::kOff)],
               count[static_cast<int>(PresetAction::kCannot)], count[static_cast<int>(PresetAction::kSkippedLanguage)],
               count[static_cast<int>(PresetAction::kLangGoverned)],
               count[static_cast<int>(PresetAction::kAlsoAvailable)], not_here, kept);
  if (!plan.off.empty())
    std::fprintf(stderr, "bof3x-launcher: preset: code names to BOF3X_OFF: %s\n", plan.off.c_str());
  std::string line;
  for (const auto& [k, v] : plan.ini) line += (line.empty() ? "" : ", ") + k + "=" + v;
  if (!line.empty())
    std::fprintf(stderr, "bof3x-launcher: preset: the game gets %s in place of bof3x.ini's\n", line.c_str());
  line.clear();
  for (const auto& [k, v] : plan.env) line += (line.empty() ? "" : ", ") + k + "=" + v;
  if (!line.empty())
    std::fprintf(stderr, "bof3x-launcher: preset: set where the environment has none: %s\n", line.c_str());
  for (const PresetPlan::Setting& s : plan.sets) {
    using State = PresetPlan::Setting::State;
    const char* how = s.state == State::kSet       ? "set"
                      : s.state == State::kBase    ? "already"
                      : s.state == State::kNotHere ? "not on this install"
                                                   : "kept";
    std::fprintf(stderr, "bof3x-launcher: preset: %s %s%s%s\n", s.label.c_str(), how, s.why.empty() ? "" : ": ",
                 s.why.c_str());
    for (const auto& [member, why] : s.members_not_here)
      std::fprintf(stderr, "bof3x-launcher: preset: %s, %s not on this install: %s\n", s.label.c_str(), member.c_str(),
                   why.c_str());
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
