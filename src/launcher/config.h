// bof3x-launcher settings: bof3x.ini, the environment the game inherits, and
// the game's own BOF3.CFG.
//
// Three destinations, because there are three mechanisms:
//
//  - bof3x.ini holds every setting below, for the launcher itself.
//  - Everything ours - language, filter, the looks, the window, the cheats,
//    the bindings - reaches the DLL as BOF3X_* environment variables
//    (ConfigApplyEnvironment), and the game process inherits the launcher's,
//    so setting them here needs no new channel and no DLL change.
//  - Display and renderer are the ORIGINAL program's, read by Cfg_Load
//    0x4FD030 out of a two-line BOF3.CFG in the game directory
//    (docs/windowed-mode.md). We write that file rather than patch anything:
//    it is the port's own documented input, so this is not a divergence.
#pragma once

#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "common/notice_place.h"
#include "common/language_tags.h"
#include "input/bindings.h"
#include "input/function_keys.h"

namespace bof3x {

struct CacheManifest;
struct InstallAsk;

// A language overlay the game can load (DIV-0005; French and German
// DIV-0054, Japanese DIV-0056): BOF3X_LANG's tag, and the dialog's label.
// The tag is the BCP 47 tag of the PlayStation release the text came from
// (fixtures.toml's `tag` per build; docs/importer.md section 5): the two
// English discs differ (Sony Europe's terms and two renamed items), so each
// is its own entry. Built locally by tools/loc_build.py or the importer,
// never shipped, so the dialog offers only those whose DAT\<tag>.* files
// exist (ConfigLanguagesAvailable).
struct LanguageInfo {
    const char* code;
    const wchar_t* label;
};
inline constexpr LanguageInfo kLanguages[] = {
    {"en-US", L"English (US PlayStation script)"},
    {"en-150", L"English (European PlayStation script)"},
    {"fr-FR", L"French (PlayStation script)"},
    {"de-DE", L"German (PlayStation script)"},
    {"ja-JP", L"Japanese (PlayStation script)"},
};
// The DLL knows the same tags (common/language_tags.h, which also says which
// optional layer is text of which language); the two lists must agree.
constexpr bool LanguagesAgree() {
    if (std::size(kLanguages) != std::size(kLanguageTags)) return false;
    for (std::size_t i = 0; i < std::size(kLanguages); ++i)
        if (std::string_view(kLanguages[i].code) != kLanguageTags[i]) return false;
    return true;
}
static_assert(LanguagesAgree(), "kLanguages and common/language_tags.h kLanguageTags differ");
// "original" (no overlay, the port's Chinese) or one of kLanguages' tags. A
// bof3x.ini that still says a bare code from before 2026-10-08 (`language=en`,
// fr, de, ja) is refused, not mapped: ConfigLoad reports it and the launcher
// stops, naming the tag to write (RetiredLanguageReplacement,
// common/language_tags.h; DIV-0005).
constexpr const char* kLanguageOriginal = "original";

enum class Filter { kLinear, kPoint };   // the original's, and DIV-0012's
enum class Display { kFullscreen, kWindowed };
// The graphics API the game draws with (docs/sdl-gpu-s4-s5-round.md 2.1):
// Direct3D 11, the default (Microsoft's on Windows, DXVK-native's on Linux),
// or the SDL GPU backend under one of SDL's drivers. kMetal is SDL's Metal
// driver, a Mac's one API (docs/macos-round.md 1.3, seam 16); only a Mac's
// build reads, writes or offers it.
enum class Api { kD3d11, kD3d12, kVulkan, kMetal };
// 0 in a build with no Direct3D 11 (CMake's BOF3X_D3D11 OFF, off Windows only;
// docs/sdl-gpu-s4-s5-round.md 5A): the entry is greyed ("This build has no
// Direct3D 11.", gpu_probe.cpp) and DXVK is not asked. As render_backend.h.
#ifndef BOF3X_D3D11
#define BOF3X_D3D11 1
#endif

// The presets (the owner's call 2 of 2026-10-27, docs/ledger-fields-round.md
// section 5; docs/launcher-settings.md "preset="): one choice that turns off a
// set of the ledger's entries at launch, on top of bof3x.ini. Recommended (the
// default) turns off nothing. The rules are PresetClassify's, below; the
// reference they must agree with is `python tools/ledger_registry.py presets`.
// PSP (the owner's calls of 2026-11-23) also sets settings: PresetPlan::sets.
enum class Preset { kRecommended, kShipped, kRepaired, kPlayStation, kPsp };
// IDEAS I76: no achievements, RetroAchievements' PlayStation set (RA game
// 11269, casual mode only - RA's policy of 2026-12-07), or Recomp
// Achievements (RecompLauncher, this project's own list,
// docs/achievements-draft.md). docs/retroachievements-feasibility.md 7. Or
// both (the owner, 2026-12-22): two sets, each with its own unlocks.
enum class Achievements { kNone, kRetro, kRecomp, kBoth };
constexpr bool AchievementsHaveRetro(Achievements a) { return a == Achievements::kRetro || a == Achievements::kBoth; }
constexpr bool AchievementsHaveRecomp(Achievements a) { return a == Achievements::kRecomp || a == Achievements::kBoth; }
constexpr Achievements AchievementsOf(bool retro, bool recomp) {
    return retro ? (recomp ? Achievements::kBoth : Achievements::kRetro)
                 : (recomp ? Achievements::kRecomp : Achievements::kNone);
}

struct Config {
    std::string language = kLanguageOriginal;
    // Whether bof3x.ini named the language (a language= line) or the dialog
    // chose it, as against the default above: on a disc-only install the
    // default becomes the first language held, a named "original" is refused
    // (ConfigResolveLanguage, DIV-0102).
    bool language_named = false;
    // The row above the text (the reading-row round, docs/mods.md 5): empty
    // (the default) none; else the middle of the optional text layer
    // ruby-<this>-<language played> - an installed reading-row mod's id
    // (furigana) or another held language's tag (en-US over ja-JP). Kept as
    // written; at start the layer is added to BOF3X_OPT when it is there
    // (ConfigRubyPlayable), else said on stderr and no row is drawn, as for a
    // language= whose overlay is missing.
    std::string ruby;
    // The reading row's study key (DIV-0155, docs/reading-row.md 3.5): the key
    // that hides and shows the reading rows' glyphs in play, BOF3X_RUBY_KEY's
    // value - f1..f12 as src/hook/input_script.cpp spells them, or none (the
    // key left free). F4 by default, a key Capcom's Game_WndProc leaves
    // unbound. Read in any case and kept lower case; any other value is
    // dropped to the default, as filter= and music= are, since the DLL stops
    // at start on a value it does not know (src/game/msgbox.cpp).
    std::string ruby_key = "f4";
    // Whether Settings shows the "Row above the text" box (the owner's call,
    // 2026-10-22: hidden by default, shown by a toggle on the Mods tab's Extra
    // sub-page; installing a reading-row mod there turns it on). Display only:
    // ruby= is kept and given to the game whether the box shows or not.
    // ruby_ui=0|1; any other value is dropped to the default, as snap= is.
    // ruby_ui_named: the ini had a valid ruby_ui= line - without one (an
    // older ini) ConfigRubyUiDefault turns it on when a reading-row mod is
    // installed.
    bool ruby_ui = false;
    bool ruby_ui_named = false;
    // Whether a build of the install makes the second-language reading-row
    // layers ruby-<second>-<main> (DIV-0156 as amended 2026-12-14, the owner's
    // call: off by default, a check box on Data, Sources). The Sources page
    // hands it to tools/importer.py setup as --second-rows. second_rows=0|1;
    // any other value is dropped, and the line is then as absent.
    // second_rows_named: the ini had a valid line or the box was used. Without
    // one, ConfigSecondRowsDefault turns it on when the home's cache already
    // holds such a layer (so an install keeps its rows at its next build), and
    // ConfigText writes a comment in place of the line, as for achievements=.
    bool second_rows = false;
    bool second_rows_named = false;
    // DIV-0158, the faster text (Mods, Extras): Msg Speed's Med. at Fast's
    // delays and Fast a page at once. text_speed=0|1 -> BOF3X_TEXT_SPEED; any
    // other value is dropped to the default (0, the original's), as snap= is.
    bool text_faster = false;
    // DIV-0265, Auto Text (Mods, Extras): a text box goes on by itself.
    // Two controls: whether it is on when the game starts, and its speed, which
    // the function key turns it on at when it starts off.
    // auto_text=off|slow|medium|fast -> BOF3X_AUTO_TEXT (a speed is on, at that
    // speed); auto_text_speed=slow|medium|fast -> BOF3X_AUTO_TEXT_SPEED, read
    // only while auto_text= is off. auto_text_speed here is the place in
    // kAutoTextWords, never 0; any other value is dropped to the default.
    bool auto_text = false;
    int auto_text_speed = 2;
    static constexpr const char* kAutoTextWords[4] = {"off", "slow", "medium", "fast"};
    // DIV-0179 (Mods, Extras): an enemy's skill the party can still learn has
    // its battle banner in blue. unlearned_blue=0|1 -> BOF3X_UNLEARNED_BLUE;
    // any other value is dropped to the default (0, the original's white).
    bool unlearned_blue = false;
    // DIV-0204 (Game Options, Cheats, Faerie village): a second faerie village entrance on the desert
    // map. desert_faerie=0|1 -> BOF3X_DESERT_FAERIE; any other value is
    // dropped to the default (0, the original's map).
    bool desert_faerie = false;
#if defined(__ANDROID__)
    // The Android app's system bars: android_bars=1 shows the status bar and
    // the navigation bar, and the game fits between them; 0 hides them (the
    // default). -> BOF3X_ANDROID_BARS=1, which the start in SDL_main gives to
    // the activity (src/hook/android_start.cpp; the app's settings screen,
    // android/app Bof3xSettings, writes the line). The Android build's alone:
    // a computer's launcher neither reads nor writes it.
    bool android_bars = false;
#endif
    // DIV-0086: the optional layers (docs/opt-layers.md), BOF3X_OPT's
    // comma-separated list, in the order they land: psp-art, psp-tiles,
    // psp-maps, psp-names-en-150, psp-names-ja-JP, area4-walls. Built and
    // installed by tools/importer.py from the player's PSP disc (area4-walls:
    // a Western PSX disc). Empty (the default): the default layers that are
    // installed (kOptDefault); "none": no layer; a list: exactly that list.
    // Kept as written (ConfigOptValid). The dialog's three suites
    // (launcher/suites.h, recipes/suites.toml; they replaced the "PSP extras"
    // boxes) change it only when a suite's choice is changed
    // (SuitesOptEdit -> ConfigOptEdit), so a save after an untouched dialog
    // writes back what was read and never pins the default.
    std::string opt;
    // DIV-0108 (src/game/psp_code.h): the PSP's two battle rules,
    // BOF3X_PSP's list - duel-loss, myria-item - or "none". Empty (the
    // default): on when the cache's base is the PSP's, off otherwise; the DLL
    // decides. Kept as written; the DLL refuses a name it does not know. The
    // data suite's two code members change it only when the suite's choice is
    // changed (SuitesPspEdit).
    std::string psp;
    // The player's switch (docs/launcher-settings.md, "off="): BOF3X_OFF's
    // list of code names - the ledger's `Switch:` names that a PatchBytes or a
    // RetargetCall reads (python tools/ledger_switches.py) - in
    // BOF3X_ORIGINAL's list syntax: `*` every code name, `-name` takes one
    // back out. Empty (the default): none off. Kept as written; the game
    // refuses a name it does not read (detour.cpp InjectReport). Not a
    // hosted-only switch: both hosts read it.
    std::string off;
    // DIV-0157 as amended 2026-11-12 (docs/mods.md 11): BOF3X_ON's list, the
    // behaviours to turn on - changes of ours that are off unless asked (the
    // `behaviours` block of src/common/code_names.h) - in off='s list syntax.
    // The launcher adds the needs of every mod it hands over after these
    // (ConfigModOn). Empty (the default): only the mods' needs. Kept as
    // written; the game refuses a name that is not a behaviour of this release.
    std::string on;
    // The solo-character round (docs/solo-character-round.md, issue #223): the
    // champion who fights alone, solo.champion= - one of kSoloChampions' ids,
    // BOF3X_SOLO's value - handed over only while the behaviour SoloCharacter
    // is on as the game reads it (ConfigBehaviourOn over the BOF3X_ON and
    // BOF3X_OFF it is given). Empty (the default): no champion. Kept as
    // written, as on= is: a value that is no champion reaches the game, which
    // stops and names it. The mode and its option are behaviours in on= (the
    // Game Modes page's two boxes edit that line, ConfigBehaviourEdit).
    std::string solo_champion;
    // DIV-0157 as amended 2026-11-11 (docs/disc-patch-round.md 4): the ids of
    // the installed mods the player turned off on the Mods tab (the check box
    // at the left of a row), comma-separated. A mod of a kind that is on or
    // off as a whole (disc-patch, table-edit) is on unless it is named here;
    // an id no installed mod has is kept and does nothing. Empty: none off.
    std::string mods_off;
    // The preset (preset=recommended|shipped|repaired|playstation|psp; the
    // Configure page's Preset box): applied at launch on top of every other
    // key, which it does not rewrite (ConfigPresetPlan / ConfigPresetApply).
    // Any other value is dropped to the default, as filter= is, and said on
    // stderr; BOF3X_PRESET in the environment wins (ConfigPresetFromEnvironment).
    Preset preset = Preset::kRecommended;
    // DIV-0087: the importer's cache root (BOF3X_CACHE), whose base\bgm songs
    // play through the sequencer, and the music source (BOF3X_MUSIC; DIV-0150:
    // "psx", "psp" or "pc", the source played first - ConfigMusicSource; the
    // older "seq" and "mp3" kept as written). Empty: unset, the default
    // (no cache; the PlayStation's). The dialog's Music box and Cache folder box (since
    // 2026-10-10) write the same `music=` / `cache=` lines a hand edit does:
    // an untouched box writes back what was read.
    std::string cache;
    std::string music;
    // ffmpeg.exe as the Sources page's Locate... found it (UTF-8), handed to
    // the importer as BOF3X_FFMPEG for the PSP's music (tools/at3.py); empty:
    // BOF3X_FFMPEG or PATH. The game never reads it (docs/install-sources.md).
    std::string ffmpeg;
    Filter filter = Filter::kLinear;
    Display display = Display::kFullscreen;
    // BOF3.CFG line 2, Cfg_RenderMode: Capcom's set-up's device index. 0 is
    // the synthetic "Software Render" record - its set-up takes 0x5A60E0's
    // software branch through 0x5AA671 and the MMX probe 0x5A9A30 - and 1 the
    // Direct3D HAL (traced 2026-09-23, docs/window-modes.md 4a). Only Capcom's
    // set-up reads it (BOF3X_ORIGINAL=Display_Setup): ours draws with
    // Direct3D 11 whatever it says (DIV-0031).
    int renderer = 1;
    // DIV-0033: the game keeps running while its window is not in front.
    // Off, the original's freeze and replay. BOF3X_BACKGROUND=0 in the
    // environment is the same switch for scripts.
    bool background = true;
    // DIV-0036 / DIV-0042: the first window's size, 320 x 240 times this,
    // 2..8 (BOF3X_SCALE), used only until the game has saved a placement of
    // its own (bof3x.window beside the dll). Not in the dialog since
    // 2026-09-23: the window is resized instead. scale_named: the ini had a
    // scale= line with a value 2..8, which goes to the game as BOF3X_SCALE,
    // 2 included; an empty or missing scale= sends nothing, and the game then
    // takes k from the display's scale (DIV-0036's 2026-10-11 amendment). Until
    // 2026-10-28 scale=2 sent nothing and ConfigSave wrote scale=2 back for a
    // player who named none, so the ini could neither fix k = 2 nor say
    // "follow the display" (D395).
    int scale = 2;
    bool scale_named = false;
    // DIV-0043: the SatPixie look (BOF3X_PRESENT=satpixie), the Look box's
    // third entry, over the point filter, with its parameters
    // (BOF3X_SATPIXIE). (Our own CRT look, DIV-0037, sat between Sharp and
    // this until 2026-09-27, when the owner withdrew it in SatPixie's
    // favour; an ini's screen=crt now means satpixie.) The preset's
    // defaults, but overscan off (the game's UI runs to the edge) and the
    // vignette over the whole picture (a 4:3 one leaves a wide picture's
    // bands bright).
    bool satpixie = false;
    struct Satpixie {
        float modulate = 0.65f, gamma = 2.3f, chroma = 0.7f, blur_x = 0.0f, blur_y = 0.0f;
        bool natural = true, ghosting = false, chroma_on = true, vignette = true, vignette_43 = false;
        bool wiggle = false, scanroll = true, overscan = false;
        int mask = 0;   // 0 off, 1 brightness lines, 2 colour stripes
    } sp;
    // DIV-0041: the picture's width - 0 the original's 320 x 240, 1 the 16:9
    // picture 426 x 240 (BOF3X_WIDE=1), 2 the 21:9 picture 560 x 240
    // (BOF3X_WIDE=2; docs/ultrawide-frame.md), 3 the 16:10 picture 384 x 240
    // (BOF3X_WIDE=3, the Steam Deck's panel).
    int wide = 0;
    // DIV-0266: how a frame is put on the window, present= mailbox (the
    // default: the newest frame at each refresh, or vsync where the window
    // has no mailbox, as Metal has none), vsync or immediate
    // (BOF3X_PRESENT_MODE; render_backend.h PresentAsked).
    int present = 0;   // 0 mailbox, 1 vsync, 2 immediate: the box's entries
    // DIV-0042: the picture on the window at whole multiples of its size
    // (the default) or stretched to the client's height (BOF3X_SNAP=0). On
    // Android the default is stretched (issue 412): the app has no control
    // for it, and most screens are no whole multiple of 240 rows.
#if defined(__ANDROID__)
    bool snap = false;
#else
    bool snap = true;
#endif
    // DIV-0230: a frame between each two of the game's frames, from the draws
    // of both (docs/frame-interpolation.md). interp=0|1 -> BOF3X_INTERP=1
    // when on; any other value is dropped to the default (0, the original's
    // pace of pictures), as snap= is.
    bool interp = false;
    // The graphics API: api=d3d11|d3d12|vulkan. d3d11 sends nothing (the
    // game's default); d3d12 and vulkan send BOF3X_RENDER_API=sdlgpu with
    // BOF3X_SDLGPU_DRIVER=direct3d12 or vulkan, when the environment has
    // neither. An API the machine cannot start (ConfigSetApiCheck) is
    // replaced by the default API (ConfigApiDefault), so a d3d11 where DXVK
    // cannot start sends the first SDL driver that can. Any other word is
    // dropped to d3d11. The ini does not tell "none chosen" from d3d11: an
    // ini with no api= line reads as d3d11, and both mean the default.
    // A Mac: api=metal, its one API, and the default; d3d11, d3d12 and
    // vulkan (an install moved from another system) are read as they are
    // and refused by the check, so the game gets Metal and stderr says why;
    // any other word, or no line, reads as metal. The next save writes
    // api=metal.
#if defined(__APPLE__)
    Api api = Api::kMetal;
#else
    Api api = Api::kD3d11;
#endif
    // DIV-0045 / DIV-0046 / DIV-0187: the cheats on the Cheats sub-page
    // (docs/cheats.md). The multipliers, 0..10, go out as BOF3X_EXP /
    // BOF3X_ZENNY when not 1; the steal switch as BOF3X_STEAL=1 when on; the
    // enemy-information switch as BOF3X_ENEMY_INFO=1 when on; the no-fail
    // switch (DIV-0188, a bit for each minigame: common/minigames.h) as
    // BOF3X_NO_FAIL=<minigames> when any is on; the Zig switch (DIV-0267) as BOF3X_ZIG=1; the learn
    // switch (DIV-0226, an enemy's skill always learned) as BOF3X_LEARN=1; the
    // faerie village's speed (DIV-0243), 0..10, as BOF3X_FAERIE when not 1.
    struct Cheats {
        int exp = 1, zenny = 1;
        int faerie = 1;
        bool steal = false;
        bool enemy_info = false;
        unsigned no_fail = 0;
        bool zig = false;
        bool tide = false;     // DIV-0268, BOF3X_TIDE=1
        bool engine = false;   // DIV-0269, BOF3X_ENGINE=1
        bool no_battles = false;   // DIV-0270, BOF3X_NO_BATTLES=1
        bool keep_items = false;   // DIV-0271, BOF3X_KEEP_ITEMS=1
        bool masters = false;      // DIV-0272, BOF3X_MASTERS=1
        bool keep_hp = false;      // DIV-0273, BOF3X_KEEP_HP=1
        bool keep_ap = false;      // DIV-0274, BOF3X_KEEP_AP=1
        bool learn = false;
    } cheats;
    // IDEAS I76 (docs/retroachievements-feasibility.md 7, the owner's call 1
    // of 2026-12-07): the one achievements setting, achievements=none |
    // retroachievements | recomp | both (kAchievementsWords; Game Options,
    // Achievements). Any other value is dropped to none and said on stderr,
    // as preset= is. recomp goes to the game as BOF3X_ACHIEVEMENTS=recomp when
    // the choice can be used (ConfigApplyEnvironment); retroachievements goes
    // as BOF3X_ACHIEVEMENTS=retroachievements with BOF3X_RA_HASH and
    // BOF3X_RA_DIR when the choice can be used and the cache holds the
    // disc's hash (ConfigRetroHash). both goes as BOF3X_ACHIEVEMENTS=both, or
    // as the one of the two that can be used.
    Achievements achievements = Achievements::kNone;
    // The owner's call 1 of 2026-12-09: whether the player chose, that is,
    // the ini holds an achievements= key or the Achievements page was
    // changed. Not chosen, the setting in use is ConfigAchievementsEffective's
    // default (Recomp Achievements when RecompLauncher started the launcher),
    // and the ini writes no achievements= line, so a start outside
    // RecompLauncher does not fix the default to none.
    bool achievements_chosen = false;
    // The owner's call 2 of 2026-12-09: ranked=0|1, the Achievements page's
    // Protect ranked play box (Ranked run until 2026-12-25; DIV-0276). It goes to the game as BOF3X_RANKED=1, and holds back
    // every cheat (the cheat.* lines are kept as written), only while Recomp
    // Achievements is the setting in use and can be used (ConfigRankedUsable).
    bool ranked = false;
    // docs/achievements-round.md step D-4 (DIV-0256, DIV-0257): notices=, a
    // word of kNoticePlaceWords - the corner of the notices that the game
    // shows during play (an achievement's card, a line), or off, which also
    // turns their sound off. Any other word is said on stderr and the line is
    // read as the default. It goes to the game as BOF3X_NOTICES when it is
    // not the default (ConfigApplyEnvironment).
    NoticePlace notices = kNoticePlaceDefault;
    // The physical bindings (docs/controls.md section 4.2, DIV-0050): the
    // keyboard's (scancode -> PlayStation bits) table, which replaces the
    // game's own when it differs from the default (BOF3X_KEYS; unset, the
    // game reads BOF3.CFG lines 3+ or its default as it always did), the pad
    // map and the face-button layout (BOF3X_PAD). Edited in the Controls...
    // dialog; `key.NAME=action` and `pad.NAME=action` lines in the ini.
    input::Bindings bindings = input::Bindings::Defaults();
    // The function keys (input/function_keys.h; docs/controls.md section 7):
    // each action's key and pad input, as `fkey.ACTION=KEY` and
    // `fpad.ACTION=INPUT` lines say over the defaults, edited on the Controls
    // tab's Function keys page. fkeys_named: the ini had such a line or the
    // page was changed - only then are the lines written, and only then does
    // `fkeys` decide the row above the text's key (ConfigFnKeys); without,
    // ruby_key= does, as before.
    input::FnBindings fkeys = input::FnBindings::Defaults();
    bool fkeys_named = false;
    // Cleared by the dialog's "Show this window every time" box. --config
    // brings the dialog back whatever this says.
    bool show_launcher = true;
};

// The SatPixie parameters as `prefix name=value sep` for each, in the
// preset's names: the ini's lines, or BOF3X_SATPIXIE's list.
std::string SatpixieLine(const Config::Satpixie& sp, const char* prefix, const char* sep);

// Reads `path` if it is there, and returns whether there was one. Missing key
// and unparsable value both leave the default in place: a settings file is not
// a thing to fail on - with one exception: a retired bare language code
// (`language=en`, fr, de, ja; DIV-0005) sets `error`, the tag to write
// instead, and the launcher stops on it. `error` is empty otherwise.
bool ConfigLoad(const std::wstring& path, Config& cfg, std::string& error);

// Rewrites `path` whole, comments included. Returns false on a write error,
// which the caller reports without refusing to start the game.
bool ConfigSave(const std::wstring& path, const Config& cfg);
// The text ConfigSave writes.
std::string ConfigText(const Config& cfg);

// One setting changed as a line of bof3x.ini would change it - the launcher's
// --set (launcher/ui/main.cpp; headless.cpp's until stage P6): `cfg` written out as ConfigText,
// the line `key=value` put in place of the line of that key (or added), and
// the text read again. False, with `why` set to a sentence for the player and
// `cfg` unchanged, when the key is no setting of bof3x.ini, when the file
// refuses the line (a retired language: DIV-0005), or when the value is not
// one the key takes (the text written out again does not hold the line).
// `value` is trimmed as a line's value is.
bool ConfigSetLine(Config& cfg, const std::string& key, const std::string& value, std::string& why);

// Sets the BOF3X_* variables for every non-default setting in THIS process,
// which the game inherits; a default leaves its variable unset.
// A variable already present in the environment wins: the documented developer
// invocations (`BOF3X_LANG=en-US build/bof3x-launcher.exe`, docs/HANDOFF.md) must
// keep overriding whatever the file says.
// The language is exported only when its overlay is in <game_dir>\DAT
// (ConfigLanguagesAvailable), as the dialog offers it.
// `hosted`: the launcher is starting the hosted build (--host bof3, or a
// hosted-only switch), which refuses a layer with an exe part (the exe tables:
// bof3x.exe lays .data ranges); every such layer is left out of the BOF3X_OPT
// it sets (ConfigOptHosted), with one line naming them. A BOF3X_OPT already in
// the environment is the DLL's to refuse, as before.
void ConfigApplyEnvironment(const std::wstring& game_dir, const Config& cfg, bool hosted = false);

// api= as the ini has it ("d3d11", "d3d12", "vulkan"; "metal" on a Mac), and
// the name a player reads ("Direct3D 11", "Direct3D 12", "Vulkan", "Metal").
const char* ConfigApiWord(Api api);
const char* ConfigApiLabel(Api api);
// The question ConfigApplyEnvironment asks before it sends an API to the
// game: why this machine cannot start that API, or empty when it can. The
// drawn launcher gives SDL's answer, and DXVK's for Direct3D 11 off Windows
// (launcher/gpu_probe.h); with none set (the tests, the developer's launcher)
// every API is sent as the ini has it. When the answer for api= is a reason,
// the game gets the default API below in its place, and the reason is said
// on stderr.
void ConfigSetApiCheck(std::string (*why_not)(Api));
// The default API: the first of Direct3D 11, Direct3D 12 and Vulkan that the
// check lets start - Direct3D 11 wherever it can start, so every Windows
// computer - or Direct3D 11 when none can (the game then stops with its own
// message, which names the cause) or no check is set. Each API after
// Direct3D 11 is asked only when those before it cannot start. A Mac: Metal,
// asked nothing (the game's own stop names the cause when it cannot start).
Api ConfigApiDefault();
// The API the game gets for these settings by that rule: cfg.api, or the
// default API when the check refuses cfg.api. `why` gets the check's reason
// whenever it refuses cfg.api, also when the default is cfg.api again (no
// API can start). It does not read the environment.
Api ConfigApiPlayed(const Config& cfg, std::string* why = nullptr);

// The parts of an optional layer the hosted build cannot take: "exe" (the exe tables,
// dat_load.cpp ReadOptLayers' refusal). The engine's rule, by part kind.
inline constexpr const char* kHostedRefusesParts[] = {"exe"};

// `list` (comma-separated, BOF3X_OPT's form) less every layer the hosted build
// refuses: one whose part in recipes/psp-layers.toml (suites.gen.h
// kLayerParts) is in kHostedRefusesParts, or whose cache tree has such a part
// (the DLL's own test, dat_cache::HasLayerPart; a layer no recipe names).
// `dropped` gets their names, in order.
std::string ConfigOptHosted(const std::string& list, const std::wstring& cache, std::vector<std::string>& dropped);

// Reads display and renderer OUT of <game_dir>\BOF3.CFG into `cfg`. Called
// when there is no settings file yet, so that a first run adopts whatever the
// player already had rather than imposing the defaults over it - without this
// the first launch silently turned a hand-written windowed BOF3.CFG back to
// fullscreen. Absent or unparsable file leaves `cfg` alone.
void ConfigSeedFromGameCfg(const std::wstring& game_dir, Config& cfg);

// Writes lines 1-2 of <game_dir>\BOF3.CFG, preserving every later line: lines
// 3+ are integer pairs consumed by 0x5A9860 and are not ours to discard
// (docs/windowed-mode.md, Open). Writes nothing at all when the file is absent
// and the settings are the ones a missing file already means. `error` is set
// on failure.
bool ConfigApplyGameCfg(const std::wstring& game_dir, const Config& cfg, std::wstring& error);

// DIV-0089: the cache the DLL reads DAT\ files from - BOF3X_CACHE when the
// environment has it, else the ini's cache= - or empty when there is none or
// BOF3X_CACHE_DATA=0 (the cache for the music only). Where a layer can come
// from, for the three functions below.
std::wstring ConfigCacheDataRoot(const Config& cfg);

// The cache the game is given at all - BOF3X_CACHE when the environment has
// it, else the ini's cache=, else the home's own cache\ when the Sources page
// built one (common/home.h) - whatever BOF3X_CACHE_DATA says: the music's
// (DIV-0087; a layer's bgm part) and the manifest's, whose base_policy
// the DLL reads under either setting.
std::wstring ConfigCacheRoot(const Config& cfg);

// The cache path's encoding (docs/state3-design.md section 9, the owner's
// "both halves", 2026-10-11): Config::cache holds UTF-8, in the ini and in
// memory; the launcher hands it to the game wide (SetEnvironmentVariableW),
// and bof3x.exe, whose manifest makes its code page UTF-8, reads it back as
// the same bytes. The hosted build (BOF3.exe, the ANSI code page) still
// receives it through the code page, as before.
std::wstring ConfigFromUtf8(const std::string& s);
std::string ConfigToUtf8(const std::wstring& w);
// An ini's cache= value as read: UTF-8 kept; bytes that are not valid UTF-8
// are an ini an earlier launcher wrote in the ANSI code page, read once as
// that code page and held (and saved) as UTF-8 from then on.
std::string ConfigCacheFromIni(const std::string& raw);

// The tags of kLanguages whose DAT\<tag>.* overlays exist in `game_dir`, or
// (DIV-0089) whose <cache>\loc\<tag>\dat\ holds a .DAT, in kLanguages' order -
// i.e. which languages tools/loc_build.py has built. The dialog offers only
// these.
std::vector<std::string> ConfigLanguagesAvailable(const std::wstring& game_dir,
                                                  const std::wstring& cache = std::wstring());

// The layers of `opt` (comma-separated) that can be played: those whose
// DAT\<layer>.* files exist in `game_dir` or (DIV-0089) whose
// <cache>\opt\<layer>\dat\ holds a .DAT, and of the text layers
// (LayerLanguage, common/language_tags.h) only those of `language`'s primary
// language - `language` being what the game is actually given as BOF3X_LANG,
// empty or "original" for none, under which no text layer plays. Each layer
// dropped is said on stderr; the DLL refuses either case at start-up.
// `music` (ConfigCacheRoot; empty: `cache`) is where a layer's bgm part is
// looked for: under BOF3X_CACHE_DATA=0 `cache` is empty and the cache is
// still the music's. A cache's layer counts only when its manifest
// lists it (or it has none).
std::string ConfigOptPlayable(const std::wstring& game_dir, const std::string& opt, const std::string& language,
                              const std::wstring& cache = std::wstring(), const std::wstring& music = std::wstring());

// The layers played when the ini's `opt=` is empty and BOF3X_OPT is unset,
// each only when its DAT\<layer>.*.DAT is installed or (DIV-0089) the cache
// has the layer: DIV-0080's walls, on by
// default since 2026-10-10 (the owner's word). `opt=none` turns them off, as
// does an `opt=` list that does not name them.
inline constexpr const char* kOptDefault[] = {"area4-walls"};

// The list the game is offered for an ini's `opt=` value (before
// ConfigOptPlayable): "none" -> empty; empty -> the kOptDefault layers
// installed in `game_dir`; anything else -> itself.
std::string ConfigOptWanted(const std::wstring& game_dir, const std::string& opt,
                            const std::wstring& cache = std::wstring());

// Whether DAT\<layer>.*.DAT is in `game_dir` (the DLL's own test,
// dat_load.cpp ReadOptLayers).
bool ConfigOptInstalled(const std::wstring& game_dir, const char* layer,
                        const std::wstring& cache = std::wstring(),    // DIV-0089: or the cache holds it
                        const std::wstring& music = std::wstring());   // its bgm part, as ConfigOptPlayable

// The kOptDefault layers installed in `game_dir`, in kOptDefault's order -
// what an empty `opt=` names.
std::vector<std::string> ConfigOptDefaultInstalled(const std::wstring& game_dir,
                                                   const std::wstring& cache = std::wstring());

// `opt` after the dialog's suites (SuitesOptEdit, launcher/suites.h; until
// 2026-10-12 the "PSP extras" boxes): `boxes` holds each layer a changed
// suite moves and whether it is now on; `defaults` is
// ConfigOptDefaultInstalled. When no box differs from what `opt` already
// plays, `opt` itself, byte for byte (an untouched dialog never rewrites the
// line). Otherwise the layers `opt` played (ConfigOptWanted's list, so an
// empty `opt=` contributes the default layers installed and keeps them on)
// with each box's change made: "none" when nothing is left, else a list - the
// suites' layers in recipes/suites.toml's order (SuiteLayers), then the
// kOptDefault layers, then any other name `opt` had, in its order. A name no
// box moves (not installed, a mod's) is kept as it was. area4-walls
// (DIV-0080) is in no suite - a repair, on by default - and keeps its state.
std::string ConfigOptEdit(const std::string& opt, const std::vector<std::string>& defaults,
                          const std::vector<std::pair<std::string, bool>>& boxes);

// Whether an ini's `opt=` value can be honoured: empty, "none", or a
// comma-separated list of distinct names of letters, digits and '-' (at most
// 16, each 1..23 characters, as the DLL's ReadOptLayers takes them), none of
// them "none" or "original". On false `why` says what is wrong; the launcher
// refuses to start rather than fall back to the default layers.
bool ConfigOptValid(const std::string& opt, std::string& why);

// DIVERGENCE DIV-0150: the music source the game is handed (BOF3X_MUSIC):
// "psx", "psp" or "pc" as music= names it; music=mp3 is "pc"; an empty music=
// or music=seq is "psp" when `opt` (the list the game is handed) names psp-music (the audio suite's PSP side
// before DIV-0150 moved the music to the Music box), else "psx".
std::string ConfigMusicSource(const std::string& music, const std::string& opt);

// Whether an ini's `psp=` value (the PSP's battle rules) can be honoured, by the DLL's
// own rule (psp_code.cpp FromEnvironment): empty (the default by the cache's
// base), "none", or a comma-separated list of distinct items of the engine's
// (recipes/suites.toml's code members: duel-loss, myria-item). On false `why`
// says what is wrong; the launcher refuses to start, as for opt=, rather than
// start a game that stops on it inside.
bool ConfigPspValid(const std::string& psp, std::string& why);

// True for "original" or a tag in kLanguages.
bool ConfigLanguageKnown(const std::string& code);

// DIV-0102 (docs/disc-only-install.md): whether "original", the port's
// Chinese text, can be played: `game_dir` is a PC install (BOF3.exe there -
// its DAT\ is the port's; `importer.py install --base` refuses such a
// directory) or `cache` (ConfigCacheDataRoot) holds loc\zh-CN, built from the
// PC's DAT\. The DLL's rule too (dat_load.cpp RefuseOriginalWithoutChinese).
// `hosted`: the hosted build's start, which runs inside BOF3.exe and asks the
// file as BOF3X_EXEFILE=1 does (common/cache_manifest.h InstallAsk).
bool ConfigOriginalAvailable(const std::wstring& game_dir, const std::wstring& cache, bool hosted = false);

// DIV-0102: the language on an install without the Chinese text, before
// and after the dialog. A PC install (ConfigOriginalAvailable): true, nothing
// changed. Otherwise false with `error` naming the languages held when
// BOF3X_LANG says "original" or a tag not held, when bof3x.ini's language=
// (or the dialog) names "original" or a tag not held, or when none is held;
// with neither the environment nor the ini naming one, the language becomes
// the first held in kLanguages' order (said on stderr). `not_held`, when
// given, is set true for the one refusal a player's choice in a settings page
// makes - bof3x.ini's language= (or the dialog) names a language this install
// does not hold, and it holds at least one - and false for every other end
// (DIV-0263: RecompLauncher's exit code 31).
bool ConfigResolveLanguage(const std::wstring& game_dir, Config& cfg, std::string& error, bool hosted = false,
                           bool* not_held = nullptr);
// Whether `cfg`'s language is ConfigResolveLanguage's own choice: nothing
// named one (no language= line, no choice in the window), and the language is
// not the default "original" - the first language an install without the
// Chinese text holds. ConfigText writes such a language as a language= line,
// and a start with no window saves the ini for it (launcher/ui/main.cpp
// Find; DIV-0102 as amended 2026-12-12), so that the file says what is played.
bool ConfigLanguageDefaulted(const Config& cfg);

// False, with `error` naming the tag to use, when the environment's
// BOF3X_LANG is a retired bare code (en, fr, de, ja; DIV-0005): the launcher
// stops on it before the game starts, as the DLL would at injection.
bool ConfigCheckEnvironmentLanguage(std::string& error);

// ---- Mods, reading rows, page state, and presets ---------------------------
//
// Extracted into dedicated headers so callers only pay for what they use (and
// ledger_registry.h's 921 lines stay out of config.h):
//   - launcher/mods_config.h  (mods.toml, layer resolution, ruby rows)
//   - launcher/page_state.h   (Solo, Achievements/Ranked, New Game state)
//   - launcher/presets.h      (PresetPlan, PresetClassify, ConfigPreset*)

// The behaviours this release has: src/common/code_names.h's `behaviours` block,
// the list the game is built with (docs/mods.md 11).
std::vector<std::string> ConfigBehavioursKnown();
// The names of `needs` that `known` does not hold, in `needs`' order.
std::vector<std::string> ConfigBehavioursMissing(const std::vector<std::string>& needs,
                                                 const std::vector<std::string>& known);

// Whether `list` (BOF3X_OFF's syntax) turns `name` off: named, or `*` with no
// `-name` (an exclusion wins wherever it stands; detour.cpp NameListed).
bool ConfigListTurnsOff(const std::string& list, const std::string& name);
// Whether the game turns the behaviour `name` on from these lists - its own
// rule (src/hook/behaviour.cpp Behaviour_Read): `on` (BOF3X_ON) names it or
// says `*`, no `-name` in it, and `off` (BOF3X_OFF) does not turn it off.
bool ConfigBehaviourOn(const std::string& on, const std::string& off, const std::string& name);
// `on` (on='s list) edited so that it turns `name` on (`want`) or not, for a
// check box that stands for one behaviour. When `on` already says what is
// wanted it is returned byte for byte, so an untouched box writes on= back as
// read. Else every `name` and `-name` token is taken out; then, if the rest
// does not yet say what is wanted, `name` is added at the end (want) or
// `-name` (not want: a `*` still turns it on). The other tokens are kept in
// their order, joined by commas.
std::string ConfigBehaviourEdit(const std::string& on, const std::string& name, bool want);

// IDEAS I76, the achievements setting (docs/retroachievements-feasibility.md 7):
// achievements='s words in Achievements' order.
inline constexpr const char* kAchievementsWords[] = {"none", "retroachievements", "recomp", "both"};

// The release's code names (src/common/code_names.h, the names BOF3X_OFF takes;
// a name the game lacks stops it at start-up).
std::vector<std::string> ConfigCodeNamesKnown();

// `list` (names, comma-separated, spaces around a name allowed) names `name`.
bool ConfigListHas(const std::string& list, const std::string& name);
// `list` with `name` added at its end (on = false: taken out wherever it is).
std::string ConfigListSet(const std::string& list, const std::string& name, bool on);

// The function keys the game builds without BOF3X_FKEYS: the defaults, the
// row above the text on ruby_key='s key (BOF3X_RUBY_KEY; f4 when it names
// none the game takes).
input::FnBindings ConfigFnKeysBaseline(const Config& cfg);
// The function keys the game is to use, and the page shows: `fkeys` when
// fkeys_named, else ConfigFnKeysBaseline. ConfigApplyEnvironment hands them
// over as BOF3X_FKEYS (input::FnFormat, comma-separated) when they differ from
// the baseline and the environment has no BOF3X_FKEYS.
input::FnBindings ConfigFnKeys(const Config& cfg);
// The page's table into `cfg`: fkeys, fkeys_named, and ruby_key= when the row
// above the text's key is an F key (f1..f12) or none, so that the two lines
// agree; another key leaves ruby_key= as it was (BOF3X_FKEYS carries it).
void ConfigFnKeysSet(Config& cfg, const input::FnBindings& fkeys);

// The language the game is given (ConfigApplyEnvironment's rule): BOF3X_LANG
// when set, else the ini's when its overlay is built, else "original".
std::string ConfigLanguagePlayed(const std::wstring& game_dir, const Config& cfg);

// Internal helpers shared by config.cpp, mods_config.cpp, page_state.cpp and presets.cpp.
const CacheManifest& ConfigCachedManifest(const std::wstring& cache);
bool ConfigCacheHasLayerPart(const std::wstring& cache, const char* name, const wchar_t* part);
bool ConfigCacheHasLayer(const std::wstring& cache, const wchar_t* kind, const char* name,
                         const std::wstring& music = std::wstring());
const CacheManifest& ConfigKindManifest(const std::wstring& cache);
InstallAsk ConfigLauncherAsk(const std::wstring& game_dir, bool hosted = false);
bool ConfigIsLanguageTag(std::string_view s);
void ConfigLoadText(const std::string& text, Config& cfg, std::string& error);

}  // namespace bof3x
