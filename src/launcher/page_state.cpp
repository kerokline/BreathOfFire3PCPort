#include "launcher/page_state.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

#include "common/cache_manifest.h"
#include "common/dat_reader.h"
#include "launcher/launcher_io.h"
#include "os/env.h"
#include "os/wide_file.h"

namespace bof3x {
namespace {

// Whether the container at `path` has a chunk of `kind` and `tag`, walking the
// 16-byte headers as the engine's start-up check does (dat_cache.cpp
// CountByWin32; docs/DAT_CONTAINER.md): kind at +0, tag at +4, the payload's
// size at +8, the next header after the payload. False when the file cannot
// be opened or its headers do not end exactly at its end.
bool DatHasChunk(const std::wstring& path, int kind, std::uint32_t tag) {
  bof3::os::ScopedInFile f(bof3::os::InOpenW(path, true));
  if (!f) return false;
  std::uint64_t size_bytes = 0;
  if (!bof3::os::InSize(f.get(), &size_bytes)) return false;
  constexpr std::size_t kMaxChunks = 4096;
  bool found = false;
  const bool whole = bof3::dat::WalkChunksAt(
      size_bytes,
      [&f](std::uint64_t off, void* dst, std::size_t n) {
        std::uint32_t got = 0;
        return bof3::os::InSeek(f.get(), off) && bof3::os::InRead(f.get(), dst, static_cast<std::uint32_t>(n), &got) &&
               got == n;
      },
      [&found, kind, tag](const bof3::dat::ChunkHeader& h, std::uint64_t) {
        if (h.size > 0x7FFFFFFFu) return false;
        if (static_cast<std::int8_t>(h.kind & 0xFFu) == kind && h.tag == tag && h.size > 0) found = true;
        return true;
      },
      kMaxChunks);
  return whole && found;
}

}  // namespace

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
    if (!mode_ticked) s.why = L"Gray: turn on the solo character rule to change these settings.";
    else if (!s.if_present_enabled)
      s.why = L"off= in bof3x.ini turns off SoloChampionIfPresent. That setting stays off.";
  }
  return s;
}

bool ConfigSourcesHaveUsPlayStation(const std::vector<std::string>& sources) {
  for (const std::string& b : sources)
    if (b == "psx-us") return true;
  return false;
}

AchievementsState ConfigAchievementsState(const std::vector<std::string>& sources, bool recomp_session,
                                          AchievementsClients clients) {
  AchievementsState s;
  if (!clients.retro) s.retro_why = L"This version of the launcher cannot connect to RetroAchievements yet.";
  else if (!ConfigSourcesHaveUsPlayStation(sources))
    s.retro_why =
        L"RetroAchievements needs the USA PlayStation disc. Add the USA PlayStation disc on the "
        L"Sources page (Data, Sources), then build the install again.";
  else s.retro_enabled = true;
  if (!clients.recomp) s.recomp_why = L"This version of the launcher cannot connect to Recomp Achievements yet.";
  else if (!recomp_session)
    s.recomp_why = L"Recomp Achievements needs RecompLauncher. Start the game from RecompLauncher.";
  else s.recomp_enabled = true;
  return s;
}

std::string ConfigRetroHash(const Config& cfg, std::wstring* why) {
  const CacheManifest m = ConfigKindManifest(ConfigCacheRoot(cfg));  // a copy, as ConfigOriginalAvailable's
  if (!m.ra_hash.empty()) return m.ra_hash;
  if (why)
    *why =
        L"RetroAchievements needs the fingerprint of the USA PlayStation disc. This install was built before "
        L"the launcher kept it. Build the install again (Data, Sources).";
  return std::string();
}

AchievementsState ConfigAchievementsState(const Config& cfg) {
  const CacheManifest m = ConfigKindManifest(ConfigCacheRoot(cfg));  // a copy, as ConfigOriginalAvailable's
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

bool ConfigLayerHasNameGrid(const std::wstring& game_dir, const std::string& language, const std::wstring& cache) {
  if (language.empty() || language == kLanguageOriginal) return false;
  std::wstring tag;
  for (char c : language) tag += static_cast<wchar_t>(c);
  // DIV-0089's precedence (dat_cache::PickOverlay): a cache that has the
  // layer is the one read, whole - its FIRST.DAT or none.
  if (ConfigCacheHasLayer(cache, L"loc", language.c_str()))
    return DatHasChunk(cache + JoinSep(L"\\loc\\") + tag + JoinSep(L"\\dat\\FIRST.DAT"), 22, 0);
  return DatHasChunk(game_dir + JoinSep(L"\\DAT\\") + tag + L".FIRST.DAT", 22, 0);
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
      s.name_entry_why =
          L"The Chinese (PC script) text has no name entry screen. No copy of the game has its "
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
  else s.options_enabled = true;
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

}  // namespace bof3x
