// The presets (docs/launcher-settings.md "preset="): extracted from
// launcher/config.h so ledger_registry.h (921 lines) is only pulled in by
// callers that actually plan, inspect, or apply presets.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "launcher/config.h"
#include "launcher/ledger_registry.h"

namespace bof3x {

// The preset's ini value, the box's label and the sentence under the box.
struct PresetInfo {
  Preset id;
  const char* name;      // preset=, BOF3X_PRESET
  const wchar_t* label;  // the Preset box's entry
  const wchar_t* note;   // what the preset does, under the box
};

inline constexpr PresetInfo kPresets[] = {
    {Preset::kRecommended, "recommended", L"Recommended - the changes of this project (the default)",
     L"The game uses the settings of the other pages. This preset turns off no change."},
    {Preset::kShipped, "shipped", L"As shipped - the PC version as it was released",
     L"This preset turns off all the changes that this build can turn off. Some changes stay on: the list "
     L"below shows them."},
    {Preset::kRepaired, "repaired", L"Repaired - only the repairs of defects",
     L"This preset keeps the repairs of defects. It turns off the other changes that this build can turn off: "
     L"the looks, the conveniences and the extensions."},
    {Preset::kPlayStation, "playstation", L"PlayStation - as the PlayStation version",
     L"This preset turns off the changes that make the game different from the PlayStation version. The repairs "
     L"and the other changes stay on."},
    {Preset::kPsp, "psp", L"PSP - as the PSP version",
     L"This preset turns off the changes that the PSP version does not have. It sets the 16:9 picture and the "
     L"PSP's graphics, sound and data that this install has. It shows the PSP version as this project measured it."},
};

// The preset an ini or BOF3X_PRESET value names, or nullptr.
const PresetInfo* PresetNamed(std::string_view name);
const PresetInfo& PresetOf(Preset preset);

// What a preset does with one entry, under one language. The names are
// tools/ledger_registry.py's actions (PresetActionName), so the launcher host
// tests compare the two (tools/launcher_host/presets.tsv).
enum class PresetAction {
  kNone,             // the preset has nothing to do with the entry
  kOff,              // turned off by its Switch: names
  kSkippedLanguage,  // its Languages: omits the language played: inert there
  kLangGoverned,     // Switch: lang - the language pick's, which no preset changes
  kCannot,           // Player costly: the original is only Capcom's function
  kAlsoAvailable,    // Default off, and the preset would keep it on: the player turns it on
  kNever,            // Player never: Forced or one-way (left alone)
  kAlreadyOff,       // Default off: already off (left alone)
  kInactive,         // State withdrawn or superseded (left alone)
};

const char* PresetActionName(PresetAction action);

// The Languages: bit of a language played: "original" (or empty) or a tag of
// kLanguages; 0 for any other value, under which no listed entry acts.
std::uint8_t PresetLanguageBit(std::string_view language);
PresetAction PresetClassify(Preset preset, const ledger::Entry& entry, std::uint8_t language);

// What a preset does at launch on this install, for the language played.
struct PresetPlan {
  Preset preset = Preset::kRecommended;
  std::string language;  // "original" or a tag
  struct Item {
    const ledger::Entry* entry;
    PresetAction action;
    // kOff only: each Switch: name the launch does not apply, with why -
    // the install cannot take it ("not on this install"), or a setting of
    // the player's or the environment's decides it ("kept").
    std::vector<std::pair<std::string, std::string>> not_here, kept;
  };
  std::vector<Item> items;  // every entry the preset concerns, the ledger's order
  std::string off;          // the code names, comma-separated, distinct, the ledger's order
  std::vector<std::pair<std::string, std::string>> ini;  // key, value: what the launcher sends instead
  std::vector<std::pair<std::string, std::string>> env;  // variable, value: set where the environment has none
  // A setting the preset sets of its own, not by an entry's Switch: (PSP
  // alone): the wide picture, a suite, the music.
  struct Setting {
    enum class State {
      kSet,      // the preset sets it: its values are in `ini`
      kBase,     // a suite on a PSP base: the PSP's side is the base already, nothing to write
      kNotHere,  // this install cannot play it: left as it is
      kKept,     // the environment sets its variable: kept
    };
    std::string what;   // "wide", a suite's id (graphics, audio, data), "music"
    std::string label;  // as the list names it: "Widescreen: 16:9", "Graphics: PSP"
    State state = State::kSet;
    std::string why;  // kBase, kNotHere, kKept: the reason
    // kSet suites: each member the PSP's side cannot play here, with why.
    std::vector<std::pair<std::string, std::string>> members_not_here;
  };
  std::vector<Setting> sets;
};

// The plan of `preset` for `language` (ConfigLanguagePlayed) on the install
// in `game_dir` with the settings `cfg`.
PresetPlan ConfigPresetPlan(const std::wstring& game_dir, const Config& cfg, Preset preset,
                            const std::string& language);

// Whether the plan overrides the ini key `key` (the dialog greys its control).
bool PresetOverrides(const PresetPlan& plan, std::string_view key);

// Whether the plan sets `what` (PresetPlan::Setting::what: "wide", a suite's id,
// "music") at launch: its control is grey.
bool PresetSets(const PresetPlan& plan, std::string_view what);

// Why `preset` has nothing to take on this install, or empty when it has.
std::wstring ConfigPresetWhyNot(const std::wstring& game_dir, const Config& cfg, Preset preset);

// The settings the game is given: `cfg` with the plan's ini values, its other
// keys as read, and off= the plan's code names then the player's own list.
Config ConfigPresetApply(const Config& cfg, const PresetPlan& plan);

// BOF3X_PRESET (the engine logs it) and the plan's env values, each where the
// environment has none: before ConfigApplyEnvironment, which then keeps them.
void ConfigPresetEnvironment(const PresetPlan& plan);

// One block on stderr: the preset, the language, the counts, every switch
// applied and every one not.
void ConfigPresetReport(const PresetPlan& plan);

// BOF3X_PRESET in the environment wins over preset=, as every variable does;
// false with `error` set when it names no preset.
bool ConfigPresetFromEnvironment(Config& cfg, std::string& error);

}  // namespace bof3x
