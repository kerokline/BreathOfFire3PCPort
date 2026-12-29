// Per-page UI state calculators extracted from launcher/config.h: Solo
// Character mode, Achievements / Ranked eligibility, and New Game screens.
#pragma once

#include <string>
#include <vector>

#include "launcher/config.h"

namespace bof3x {

// ---- Solo character (docs/solo-character-round.md 4 and 6a) -------------------

// The mode, its option and the six champions - the launcher's own labels for the
// characters, not text read from the game. The ids are BOF3X_SOLO's values.
inline constexpr const char* kSoloBehaviour = "SoloCharacter";
inline constexpr const char* kSoloIfPresentBehaviour = "SoloChampionIfPresent";

struct SoloChampion {
  const char* id;
  const wchar_t* label;
};

inline constexpr SoloChampion kSoloChampions[] = {
    {"ryu", L"Ryu"}, {"nina", L"Nina"}, {"garr", L"Garr"}, {"rei", L"Rei"}, {"momo", L"Momo"}, {"peco", L"Peco"},
};

// The place of `id` in kSoloChampions, or -1 (an empty id, or one that is no champion).
int ConfigSoloChampionIndex(const std::string& id);

// What the Game Modes page shows for `cfg` (on=, off=, solo.champion=):
// each box as on= asks for it; whether the mode's box can be changed (greyed
// when `known`, the release's behaviours - null: ConfigBehavioursKnown - lacks
// either name, or off= turns SoloCharacter off); whether the champion can be
// changed (also `mode_ticked`, the mode's box as the page shows it now); the
// option likewise, unless off= turns SoloChampionIfPresent off; and the reason
// for the grey, empty when nothing is grey. Every control is shown, greyed or not.
struct SoloState {
  bool mode = false, if_present = false;
  bool mode_enabled = false, choices_enabled = false, if_present_enabled = false;
  std::wstring why;
};

SoloState ConfigSoloState(const Config& cfg, bool mode_ticked, const std::vector<std::string>* known = nullptr);

// ---- Achievements and Ranked play (docs/retroachievements-feasibility.md 7) ---

// Whether this release holds each service's client.
struct AchievementsClients {
  bool retro = false, recomp = false;
};

// Both clients are in (src/game/achievements/).
inline constexpr AchievementsClients kAchievementsClients{true, true};

// What the Achievements page shows: whether each service can be chosen, and
// why not (empty when it can). "No achievements" can always be chosen.
struct AchievementsState {
  bool retro_enabled = false, recomp_enabled = false;
  std::wstring retro_why, recomp_why;
};

AchievementsState ConfigAchievementsState(const std::vector<std::string>& sources, bool recomp_session,
                                          AchievementsClients clients = kAchievementsClients);

// The same for `cfg`'s cache (ConfigCacheRoot's manifest) and this process's environment.
AchievementsState ConfigAchievementsState(const Config& cfg);

// The achievements setting in use (the owner's call 1 of 2026-12-09): the
// player's choice when there is one (Config::achievements_chosen); else Recomp
// Achievements when RecompLauncher started the launcher (`recomp_session`)
// and the release has its client, else none.
Achievements ConfigAchievementsEffective(const Config& cfg, bool recomp_session,
                                         AchievementsClients clients = kAchievementsClients);

// Whether ranked=1 can be used (the owner's calls 2 and 3 of 2026-12-09): the
// box is on, and Recomp Achievements is in the setting in use (alone or with
// RetroAchievements) and can be used.
bool ConfigRankedUsable(const Config& cfg, bool recomp_session, AchievementsClients clients = kAchievementsClients);

// Whether `sources` (a manifest's [[source]] builds) holds the US PlayStation
// disc's build (psx-us).
bool ConfigSourcesHaveUsPlayStation(const std::vector<std::string>& sources);

// RetroAchievements' hash of the player's own US PlayStation disc (BOF3X_RA_HASH):
// the cache manifest's [retroachievements] hash. Empty for a cache built before
// the hash was kept, with `why` a sentence for the page and for stderr.
std::string ConfigRetroHash(const Config& cfg, std::wstring* why);

// ---- New Game screens (docs/new-game-round.md 5 and 4c-LT) --------------------

inline constexpr const char* kNameEntryCodes[] = {"NewGameNameEntry", "CommuNameGrid"};
inline constexpr const char* kNewGameOptionsCode = "NewGameOptions";

// Whether the language layer the game reads for `language` holds the name
// entry's grid: a kind-22 chunk of tag 0 in its FIRST.DAT
// (docs/new-game-round.md 5a), read by the chunk headers alone.
bool ConfigLayerHasNameGrid(const std::wstring& game_dir, const std::string& language,
                            const std::wstring& cache = std::wstring());

// What the page shows for `cfg` (off=): each box ticked unless off= turns off
// one of its names (ConfigListTurnsOff), and whether it can be changed.
struct NewGameState {
  bool name_entry = false, options = false;
  bool name_entry_enabled = false, options_enabled = false;
  std::wstring name_entry_why, options_why;
};

NewGameState ConfigNewGameState(const Config& cfg, const std::string& language, bool has_grid,
                                const std::string& preset_off, const std::vector<std::string>* known = nullptr);

// off= after the page: each box's names turned off (cleared) or back on
// (ticked) by ConfigBehaviourEdit's rule - a `*` gets `-name` - and the line
// as read when the box already says what off= says. `name_entry` / `options`:
// -1 untouched, 0 cleared, 1 ticked.
std::string ConfigNewGameOffEdit(const std::string& off, int name_entry, int options);

}  // namespace bof3x
