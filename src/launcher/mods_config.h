// Mods and the row above the text (docs/mods.md): discovery from mods.toml,
// layer resolution for table-edit and disc-patch mods, reading-row choices,
// and second-language row defaults. Extracted from launcher/config.h.
#pragma once

#include <string>
#include <vector>

#include "launcher/config.h"

namespace bof3x {

// A mod as <home>\mods.toml lists it (tools/mods.py writes the file; this only
// reads it). `base` is a reading-row mod's; empty for another kind.
struct ModInfo {
  std::string id, name, version, kind, base;
  std::vector<std::string> required;  // mod.toml's requires
  std::vector<std::string> needs;     // mod.toml's needs: the behaviours it turns on (docs/mods.md 11)
};

// A mod whose layers ConfigModLayers added, and the behaviours it needs.
struct ModAsk {
  std::string id, name;
  std::vector<std::string> layers, needs;
};

// DIV-0157 as amended 2026-11-12 (docs/mods.md 11): BOF3X_ON for the game.
// `on` (the ini's on=, kept as written) first, then the needs of every mod of
// `asks` whose layers are all in `playable` (the BOF3X_OPT the game is handed:
// a mod's behaviours go with its layers, both or neither), in `asks`' order,
// each name once. A need `off` turns off (BOF3X_OFF's syntax: a name, `*`,
// `-name`) is left out - off= wins - and `said` gets the sentence that the mod
// is not complete. Every behaviour a mod turns on gets a line in `said` that
// names the mod (the Mods tab's status line says the same).
std::string ConfigModOn(const std::vector<ModAsk>& asks, const std::string& playable, const std::string& on,
                        const std::string& off, std::vector<std::string>& said);

// The mods <home>\mods.toml lists, in its order; none when there is no file.
std::vector<ModInfo> ConfigModsInstalled(const std::wstring& home);

// DIVERGENCE DIV-0213 (docs/image-layer-round.md 4) and DIV-0157 as amended
// 2026-11-11 (docs/disc-patch-round.md 4): `wanted`, the layers the game is
// about to be given, with the layers of every table-edit and disc-patch mod
// <home>\mods.toml lists added at its end, in that file's order - the Mods
// tab's - so that the later mod wins a cell or a chunk two mods set.
//  - table-edit: the layer mod-<id>.
//  - disc-patch: mod-<id> (for any text) then mod-<id>-<tag> (its text), <tag>
//    the mod's one required language. Both or neither: the first alone would
//    leave enemy names blank (disc-patch-round.md 3a). Left off, with a line,
//    when `language` (what the game is given as BOF3X_LANG; empty for the
//    port's Chinese) is not <tag> - unless the cache holds the mod's text
//    for that language, mod-<id>-<language>, which is then the text layer
//    handed over (a US patch's lines in the European English text,
//    disc-patch-round.md 11).
// A mod `mods_off` names (ids, comma-separated) is left off without a line. A
// mod whose layers the cache does not hold (not built) is left off with a
// line; so is one whose layers would pass the game's 16. A layer `wanted`
// names already is not added twice.
// A mod that needs a behaviour `known` (null: ConfigBehavioursKnown) lacks is
// left off with a line that names it (docs/mods.md 11): never handed over.
// `asks`, when given, gets each mod whose layers were added, with its needs.
// `ranked` (the hand-over under Ranked, DIV-0255): a mod that is not text only
// (ConfigModTextOnly) is left off with a line; mods_off is not changed.
std::string ConfigModLayers(const std::wstring& home, const std::wstring& cache, const std::string& wanted,
                            const std::string& language = std::string(), const std::string& mods_off = std::string(),
                            std::vector<ModAsk>* asks = nullptr, const std::vector<std::string>* known = nullptr,
                            bool ranked = false);

// Whether a mod changes text and nothing else (the owner's call of 2026-12-09:
// such a mod stays on in a ranked run, every other is off). A reading-row mod
// is. A table-edit mod is not. A disc-patch mod is when it needs no behaviour
// (`needs_any` false) and its build made no layer mod-<id> in `cache` - the
// layer of what no language owns, its table cells too (docs/mods.md 10) - so
// that only its text layers mod-<id>-<tag> exist. The game's own test is the
// same by the layers' names (achievements.cpp RankedHold).
bool ConfigModTextOnly(const std::string& kind, const std::string& id, bool needs_any, const std::wstring& cache);

// For the hosted build: `list` less the text layer mod-<id>-<tag> of every
// disc-patch mod whose first layer mod-<id> is in `dropped` (ConfigOptHosted
// took it out for its exe part) - both or neither, as ConfigModLayers. The
// text layers taken out are added to `dropped`.
std::string ConfigModHosted(const std::string& list, std::vector<std::string>& dropped);

// The start's rule for an ini without a ruby_ui= line (written before the
// toggle existed): the toggle comes up on when <home>\mods.toml lists a
// reading-row mod, so a player who installed the furigana mod before the box
// was hidden still sees it. A named ruby_ui= is left as it is.
void ConfigRubyUiDefault(Config& cfg, const std::wstring& home);

// Whether `cache` holds a second-language layer: a folder opt\ruby-<a>-<b>
// for two different tags of kLanguages (what setup --second-rows builds,
// tools/player_sources.py build_second_layers). False for an empty `cache`.
bool ConfigCacheHasSecondRows(const std::wstring& cache);

// The start's rule for an ini without a second_rows= line: on when `cache`
// (the home's, HomeCacheDefault - the one the Sources page builds) holds a
// second-language layer, so that a build keeps the rows an older build made.
// A named second_rows= is left as it is; second_rows_named stays as it was.
void ConfigSecondRowsDefault(Config& cfg, const std::wstring& cache);

// The text languages (kLanguages' tags) of `builds`, fixtures.toml build ids
// as the source list names them: each PlayStation and PSP disc's tag, once,
// in the builds' order (tools/player_sources.py languages_for). The PC
// game's Chinese is not one: the second-language rows pair these alone.
std::vector<std::string> ConfigSourcesTextLanguages(const std::vector<std::string>& builds);

// ruby_key='s value as the DLL reads BOF3X_RUBY_KEY: "none" or "f1".."f12"
// (any case in, lower case out), or empty when `value` is neither.
std::string ConfigRubyKey(const std::string& value);

// The optional text layer a ruby= value names under `language` (a tag; empty or
// "original" for the port's Chinese): ruby-<ruby>-<language>, or empty when
// either is empty or the Chinese text is played.
std::string ConfigRubyLayer(const std::string& ruby, const std::string& language);

// One entry of the Settings page's "Row above the text" box: the ruby= value
// it writes ("" for none), its label, and why it cannot be played here (empty:
// it can). Every source-dependent entry is listed, greyed with its reason
// (the owner's rule, 2026-10-10).
struct RubyChoice {
  std::string id;
  std::wstring label, why;
};

// None; every installed reading-row mod (greyed unless its base is `language`
// and its layer is built); every other held language (greyed unless its
// second-language layer ruby-<tag>-<language> is built); then any other
// ruby-*-<language> layer the cache or DAT\ holds. Driven by what exists:
// <home>\mods.toml, ConfigLanguagesAvailable and the layers themselves.
std::vector<RubyChoice> ConfigRubyChoices(const std::wstring& game_dir, const std::string& language,
                                          const std::wstring& cache, const std::wstring& music,
                                          const std::wstring& home);

// The layer to add to BOF3X_OPT for cfg.ruby under `language` (what the game
// is given as BOF3X_LANG), or empty: ruby= empty, or (said on stderr, no row
// drawn) a value that is not a layer name's part, the Chinese text played, or
// the layer not built here.
std::string ConfigRubyPlayable(const std::wstring& game_dir, const std::string& ruby, const std::string& language,
                               const std::wstring& cache = std::wstring(), const std::wstring& music = std::wstring());

}  // namespace bof3x
