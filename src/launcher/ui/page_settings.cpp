// Settings and its Preset sub-page (launcher.rc IDD_PAGE_SETTINGS,
// IDD_PAGE_PRESET; docs/launcher-settings.md 2a and 3.3). config_dialog.cpp's
// Populate, ReadBack, RubyRefresh, RubyPicked and PresetRefresh, less the
// windows. The texts are the Win32 pages', word for word.
#include "launcher/ui/pages.h"

#include "common/home.h"
#include "input/bindings.h"
#include "launcher/gpu_probe.h"
#include "launcher/ledger_registry.h"
#include "launcher/start.h"
#include "launcher/ui/ui.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <iterator>

namespace bof3x::ui {

namespace {

struct Boxes {
    int look = 0, display = 0, wide = 0, present = 0;
    bool snap = false, interp = false, fast_transparency = false, background = false, show = true;
    // The row above the text (docs/mods.md 5): the box's entries as last
    // made, the entry shown, and the player's pick - written as ruby= only
    // once the box was used, so an untouched page writes ruby= as it was read.
    std::vector<RubyChoice> ruby;
    std::vector<std::string> ruby_items;
    std::vector<bool> ruby_usable;
    int ruby_index = 0;
    std::string ruby_pick;
    bool ruby_touched = false;
    unsigned ruby_stamp = 0;
    unsigned ruby_mods = 0;   // Pages::mods_stamp it was made at: the Mods page changed the mods (kMsgModsChanged)
    // The Preset page's list, made at this stamp, and the Preset box's
    // entries: one this install cannot take (ConfigPresetWhyNot) is grey and
    // says why.
    std::string preset_list;
    std::vector<std::string> preset_items;
    std::vector<bool> preset_usable;
    std::vector<std::wstring> preset_why;
    unsigned preset_stamp = 0;
    // The Graphics API box (docs/sdl-gpu-s4-s5-round.md 2.1): the entry is
    // the ini's api=. Its entries are made when the page is first shown,
    // since a grey one is SDL's answer and the question takes time.
    int api = 0;
    bool api_made = false;
    std::vector<std::string> api_items;
    std::vector<bool> api_usable;
    std::vector<std::string> api_why;
    Api api_default = Api::kD3d11;   // ConfigApiDefault: what the game starts with when api= cannot start
    bool api_none = false;           // no API can start on this computer
};
Boxes g_boxes;

#if defined(__APPLE__)
// A Mac: one entry, Metal (config.h). An api= of another system is not in the
// box: the entry shown is Metal, and the game is given Metal (ConfigApiPlayed).
constexpr Api kApis[] = {Api::kMetal};
#else
constexpr Api kApis[] = {Api::kD3d11, Api::kD3d12, Api::kVulkan};
#endif
// The system is Windows: its file names are (page_sources.cpp's test).
constexpr bool kWindowsNames = std::filesystem::path::preferred_separator == L'\\';

// Every API is listed; one this computer cannot start is grey and says why
// (launcher/gpu_probe.h). "(default)" marks the API the game starts with
// when api= names none it can start (ConfigApiDefault): Direct3D 11 where it
// can start.
void ApiRefresh() {
    Boxes& b = g_boxes;
    if (b.api_made) return;
    b.api_made = true;
    b.api_items.clear();
    b.api_usable.clear();
    b.api_why.clear();
    b.api_default = ConfigApiDefault();
    b.api_none = true;
    for (Api api : kApis) {
        const std::string why = GpuApiWhyNot(api);
        if (why.empty()) b.api_none = false;
        std::string label = ConfigApiLabel(api);
        if (api == b.api_default) label += " (default)";
        b.api_items.push_back(why.empty() ? label : label + " - " + why);
        b.api_usable.push_back(why.empty());
        b.api_why.push_back(why);
    }
}

const wchar_t* LanguageLabel(const std::string& code) {
    for (const LanguageInfo& lang : kLanguages)
        if (code == lang.code) return lang.label;
    return L"?";
}

// None; each installed reading-row mod; each other held language. Every
// entry is listed, and one this install cannot play is grey with its reason
// (the owner's rule, 2026-10-10). Made again when the language or the cache
// folder changes, and when the Mods page added, built or removed a mod.
void RubyRefresh(Pages& p) {
    Boxes& b = g_boxes;
    if (b.ruby_stamp == p.stamp && b.ruby_mods == p.mods_stamp) return;
    b.ruby_stamp = p.stamp;
    b.ruby_mods = p.mods_stamp;
    b.ruby = ConfigRubyChoices(p.game_dir, PagesLanguageChosen(p), PagesDataRoot(p), PagesCacheRoot(p), HomeDir());
    const std::string want = b.ruby_touched ? b.ruby_pick : p.cfg->ruby;
    int sel = -1;
    for (std::size_t i = 0; i < b.ruby.size(); ++i)
        if (b.ruby[i].id == want) sel = static_cast<int>(i);
    if (sel < 0 && !want.empty()) {   // bof3x.ini's value, kept and shown as what it is
        b.ruby.push_back({want, ConfigFromUtf8(want) + L" (bof3x.ini's ruby=)", L"not in this install for this language"});
        sel = static_cast<int>(b.ruby.size()) - 1;
    }
    b.ruby_items.clear();
    b.ruby_usable.clear();
    for (const RubyChoice& c : b.ruby) {
        b.ruby_items.push_back(PagesText(c.why.empty() ? c.label : c.label + L" - " + c.why));
        b.ruby_usable.push_back(c.why.empty());
    }
    b.ruby_index = sel < 0 ? 0 : sel;
}

std::string PresetTitle(const ledger::Entry& e) {
    std::string t(e.title);
    t.erase(std::remove(t.begin(), t.end(), '`'), t.end());   // the ledger's code marks
    return t;
}

std::string PresetLine(const ledger::Entry& e) {
    char id[16];
    std::snprintf(id, sizeof id, "DIV-%04u  ", static_cast<unsigned>(e.id));
    return std::string("  ") + id + PresetTitle(e);
}

// The controls of the ini keys a preset can set today, as the list names them.
struct PresetControl {
    const char* key;
    const char* label;
};
constexpr PresetControl kPresetControls[] = {
    {"display", "Display"},
    {"background", "Keep the game running when its window is not active"},
    {"music", "Music (Music page)"},
    {"wide", "Widescreen"},
};

// The Preset page's read-only list of what the preset changes when the game
// starts (config_dialog.cpp PresetRefresh, the same sections and sentences).
void PresetRefresh(Pages& p) {
    Boxes& b = g_boxes;
    if (b.preset_stamp == p.stamp) return;
    b.preset_stamp = p.stamp;
    b.preset_items.clear();
    b.preset_usable.clear();
    b.preset_why.clear();
    for (const PresetInfo& info : kPresets) {
        const std::wstring why = ConfigPresetWhyNot(p.game_dir, *p.cfg, info.id);
        b.preset_items.push_back(PagesText(why.empty() ? std::wstring(info.label) : info.label + std::wstring(L" - ") + why));
        b.preset_usable.push_back(why.empty());
        b.preset_why.push_back(why);
    }
    const PresetPlan& plan = PagesPresetPlan(p);
    const std::string& language = plan.language;
    std::string out = "For the language that you selected: ";
    out += language == kLanguageOriginal ? "Chinese (PC script)" : PagesText(LanguageLabel(language));
    out += ".\n";
    std::vector<const char*> greyed;
    for (const PresetControl& c : kPresetControls)
        if (PresetOverrides(plan, c.key)) greyed.push_back(c.label);
    std::vector<std::string> suites;   // the suites' radio buttons the preset sets (PSP)
    for (const PresetPlan::Setting& s : plan.sets)
        if (s.state == PresetPlan::Setting::State::kSet && s.what != "wide" && s.what != "music")
            suites.push_back(s.label.substr(0, s.label.find(':')) + " version");
    if (plan.items.empty()) {
        out += "\nThis preset turns off no change.\n";
        b.preset_list = out;
        return;
    }
    if (!greyed.empty() || !suites.empty()) {
        out += "\nThe preset sets these settings in place of yours (they are gray):";
        std::size_t i = 0;
        for (const char* g : greyed) out += (i++ ? ", " : " ") + std::string(g);
        for (const std::string& g : suites) out += (i++ ? ", " : " ") + g;
        out += ".\n";
    }
    // The settings the preset sets of its own (PSP): what it sets, and what
    // this install or the environment does not let it set.
    std::string set, set_here, set_kept;
    int n_set = 0, n_set_here = 0, n_set_kept = 0;
    for (const PresetPlan::Setting& s : plan.sets) {
        using State = PresetPlan::Setting::State;
        if (s.state == State::kSet || s.state == State::kBase) {
            set += "  " + s.label + (s.why.empty() ? "" : " - " + s.why) + "\n";
            for (const auto& [member, why] : s.members_not_here)
                set += "    " + member + ": not on this install - " + why + "\n";
            ++n_set;
        } else if (s.state == State::kNotHere) {
            set_here += "  " + s.label + " - " + s.why + "\n";
            ++n_set_here;
        } else {
            set_kept += "  " + s.label + " - " + s.why + "\n";
            ++n_set_kept;
        }
    }

    std::string off, here, kept, cannot, also;
    int n_off = 0, n_here = 0, n_kept = 0, n_cannot = 0, n_also = 0, n_lang = 0, n_skip = 0, n_never = 0;
    for (const PresetPlan::Item& item : plan.items) {
        const ledger::Entry& e = *item.entry;
        switch (item.action) {
        case PresetAction::kOff: {
            const int count = static_cast<int>(ledger::SwitchesEnd(e) - ledger::SwitchesBegin(e));
            const int left = count - static_cast<int>(item.not_here.size() + item.kept.size());
            std::string why;
            for (const auto& [sw, reason] : item.not_here) why += (why.empty() ? " - " : "; ") + sw.substr(4) + ": " + reason;
            for (const auto& [sw, reason] : item.kept) why += (why.empty() ? " - " : "; ") + sw.substr(4) + ": " + reason;
            if (left == 0 && !item.not_here.empty()) {
                here += PresetLine(e) + why + "\n";
                ++n_here;
            } else if (left == 0) {
                kept += PresetLine(e) + why + "\n";
                ++n_kept;
            } else {
                std::string sw;
                for (const ledger::Switch* s = ledger::SwitchesBegin(e); s != ledger::SwitchesEnd(e); ++s)
                    if (s->form == ledger::SwitchForm::Ini || s->form == ledger::SwitchForm::Env)
                        sw += (sw.empty() ? " (" : ", ") + std::string(s->text.substr(4));
                if (!sw.empty()) sw += ")";
                off += PresetLine(e) + sw + why + "\n";
                ++n_off;
            }
            break;
        }
        case PresetAction::kCannot: cannot += PresetLine(e) + "\n"; ++n_cannot; break;
        case PresetAction::kAlsoAvailable: also += PresetLine(e) + "\n"; ++n_also; break;
        case PresetAction::kLangGoverned: ++n_lang; break;
        case PresetAction::kSkippedLanguage: ++n_skip; break;
        case PresetAction::kNever: ++n_never; break;
        default: break;
        }
    }
    auto section = [&out](const char* head, int n, const std::string& lines) {
        if (n == 0) return;
        out += "\n";
        out += head;
        out += " (" + std::to_string(n) + "):\n";
        out += lines;
    };
    section("Set when the game starts", n_set, set);
    section("Not on this install: the preset cannot set these here", n_set_here, set_here);
    section("Kept: the environment sets these", n_set_kept, set_kept);
    section("Turned off when the game starts", n_off, off);
    section("Not on this install: the preset cannot turn these off here", n_here, here);
    section("Kept: a setting of yours or of the environment controls these", n_kept, kept);
    section("This build cannot turn these off", n_cannot, cannot);
    section("Also available: the preset keeps these on, but they are off. Turn them on yourself", n_also, also);
    out += "\nNot changed: " + std::to_string(n_lang) +
           " follow the language that you select (no preset changes the language), " + std::to_string(n_skip) +
           " are not used with this language, " + std::to_string(n_never) +
           " must stay on (Forced, or they cannot go back).\n";
    b.preset_list = out;
}

}  // namespace

void SettingsOpen(Pages& p) {
    const Config& cfg = *p.cfg;
    Boxes& b = g_boxes;
    b = Boxes{};
    p.language = 0;
    for (std::size_t i = 0; i < p.languages.size(); ++i)
        if (p.languages[i] == cfg.language) p.language = static_cast<int>(i) + (p.original ? 1 : 0);
    b.look = cfg.satpixie ? 2 : cfg.filter == Filter::kPoint ? 1 : 0;
    b.display = cfg.display == Display::kWindowed ? 1 : 0;
    b.background = cfg.background;
    b.wide = cfg.wide >= 1 && cfg.wide <= 3 ? cfg.wide : 0;   // DIV-0041: the box's entry is the ini's wide=
    b.present = cfg.present >= 0 && cfg.present <= 2 ? cfg.present : 0;   // DIV-0266
    b.snap = cfg.snap;
    b.interp = cfg.interp;   // DIV-0230
    b.fast_transparency = cfg.fast_transparency;   // DIV-0279
#if defined(__APPLE__)
    b.api = 0;   // the box's index of cfg.api; an API not in the box shows the first entry
    for (std::size_t i = 0; i < std::size(kApis); ++i)
        if (kApis[i] == cfg.api) b.api = static_cast<int>(i);
#else
    b.api = static_cast<int>(cfg.api);
#endif
    // The line that decides this kind of start (DIV-0277): under RecompLauncher its own.
    b.show = StartRecompMode() == RecompMode::kNone ? cfg.show_launcher : cfg.recomplauncher_window;
    p.preset = 0;
    for (std::size_t i = 0; i < std::size(kPresets); ++i)
        if (kPresets[i].id == cfg.preset) p.preset = static_cast<int>(i);
}

// The inverse of SettingsOpen. Every look but the first takes the point
// filter (the CRT look is "over the point filter", config.h).
void SettingsApply(Pages& p) {
    Config& cfg = *p.cfg;
    const Boxes& b = g_boxes;
    const std::string language = PagesLanguageChosen(p);
    cfg.language = language.empty() ? kLanguageOriginal : language;
    cfg.language_named = true;   // the box's choice (DIV-0102)
    cfg.filter = b.look >= 1 ? Filter::kPoint : Filter::kLinear;
    cfg.satpixie = b.look == 2;
    cfg.display = b.display == 1 ? Display::kWindowed : Display::kFullscreen;
    cfg.snap = b.snap;
    cfg.interp = b.interp;
    cfg.fast_transparency = b.fast_transparency;
    cfg.api = kApis[b.api >= 0 && static_cast<std::size_t>(b.api) < std::size(kApis) ? b.api : 0];
    cfg.background = b.background;
    cfg.wide = b.wide >= 1 && b.wide <= 3 ? b.wide : 0;
    cfg.present = b.present >= 0 && b.present <= 2 ? b.present : 0;
    (StartRecompMode() == RecompMode::kNone ? cfg.show_launcher : cfg.recomplauncher_window) = b.show;
    if (b.ruby_touched) cfg.ruby = b.ruby_pick;   // untouched: ruby= as read
    if (p.preset >= 0 && static_cast<std::size_t>(p.preset) < std::size(kPresets)) cfg.preset = kPresets[p.preset].id;
}

void SettingsPage(Pages& p) {
    Boxes& b = g_boxes;
    RubyRefresh(p);
    // The row above the text is shown only with Mods, Extras' toggle on
    // (ruby_ui=, the owner's call 2026-10-22). Hidden, every control below it
    // moves up by its row, 16 dialog units, and the box shortens by as much.
    const float up = p.ruby_ui ? 0.0f : 16.0f;
    GroupBegin("Settings", 0, 0, Dx(296), Dy(180 - up));

    Place(Dx(9), Dy(17));
    Label("Language:");
    std::vector<std::string> languages;
    if (p.original) languages.push_back("Chinese (PC script)");
    for (const std::string& code : p.languages) languages.push_back(PagesText(LanguageLabel(code)));
    Place(Dx(77), Dy(15));
    Size(Dx(186));
    if (Combo("language", &p.language, languages)) ++p.stamp;   // the row, the preset's list and the suites follow it
    // DIV-0102: a disc-only install has no Chinese text to offer. Offering an
    // option that cannot work is worse than explaining why it is missing.
    const char* note = !p.original ? (p.languages.empty() ? "Chinese is only in the PC version. No other language is built "
                                                            "(importer.py --lang)."
                                                          : "Chinese (PC script) is only in the PC version.")
                       : p.languages.empty() ? "No language files in DAT\\. Build them with tools/loc_build.py."
                                             : "";
    Place(Dx(77), Dy(30));
    Label(note);

    if (p.ruby_ui) {
        Place(Dx(9), Dy(42));
        Label("Row above the text:");
        Place(Dx(77), Dy(40));
        Size(Dx(186));
        if (ComboGreyed("ruby", &b.ruby_index, b.ruby_items, b.ruby_usable)) {
            b.ruby_touched = true;
            b.ruby_pick = b.ruby[static_cast<std::size_t>(b.ruby_index)].id;
        }
    }

    Place(Dx(9), Dy(58 - up));
    Label("Look:");
    Place(Dx(77), Dy(56 - up));
    Size(Dx(132));
    Combo("look", &b.look,
          {"Smooth - bilinear (original)", "Sharp - point (no blur)", "CRT effect (SatPixie)"});
    Place(Dx(213), Dy(55 - up));
    Size(Dx(50), 23);
    if (b.look != 2) Grey("Only the CRT effect has options.");
    if (Button("Options...")) p.satpixie_open = true;

    // The Display box names the key that changes the window (the Function
    // keys page's window action, as that page shows it now), or no key when
    // it has none (config_dialog.cpp DisplayItems).
    Place(Dx(9), Dy(74 - up));
    Label("Display:");
    const int key = PagesWindowKey(p);
    std::vector<std::string> displays = {"Full screen", "Window"};
    if (key >= 0) {
        const std::string name = input::KeyName(key);
        displays = {"Full screen (" + name + " changes to a window)", "Window (" + name + " changes to full screen)"};
    }
    Place(Dx(77), Dy(72 - up));
    Size(Dx(186));
    if (PagesPresetSets(p, "display")) Grey(kPresetGreyReason);
    Combo("display", &b.display, displays);

    // DIV-0041: off, 16:9, 21:9 or 16:10 (wide= 0, 1, 2, 3; docs/ultrawide-frame.md). The entry's index is the
    // ini's value, so 16:10, added last, is listed last.
    Place(Dx(9), Dy(90 - up));
    Label("Widescreen:");
    Place(Dx(77), Dy(88 - up));
    Size(Dx(186));
    if (PagesPresetSets(p, "wide")) Grey(kPresetGreyReason);
    Combo("wide", &b.wide, {"Off - 4:3, 320 x 240 (original)", "16:9 - 426 x 240", "21:9 - 560 x 240",
                             "16:10 - 384 x 240 (Steam Deck)"});

    // DIV-0266: how a frame goes on the window (ini present=; the entry's index is the config's value).
    Place(Dx(9), Dy(106 - up));
    Label("Frame present:");
    Place(Dx(77), Dy(104 - up));
    Size(Dx(186));
    if (PagesPresetSets(p, "present")) Grey(kPresetGreyReason);
    Combo("present", &b.present, {"Mailbox - no tearing (else Vsync)", "Vsync - waits for the display",
                                   "Immediate - no wait, can tear"});

    Place(Dx(7), Dy(120 - up));
    Check("Integer scaling (2x, 3x, 4x ...)", &b.snap);
    Place(Dx(7), Dy(131 - up));
    Check("Smooth motion: 60 frames each second (experimental)", &b.interp);
    Place(Dx(7), Dy(142 - up));
    if (PagesPresetSets(p, "background")) Grey(kPresetGreyReason);
    Check("Keep the game running when its window is not active", &b.background);
    Place(Dx(7), Dy(153 - up));
    Check("Show this window at start", &b.show);
    Place(Dx(19), Dy(163 - up));
    Size(Dx(272));
    Label("Off: the game starts immediately.\nTo show this window again, start bof3x-launcher --config.");
    GroupEnd();

    // Why a setting of this page is grey.
    if (PagesPresetSets(p, "display") || PagesPresetSets(p, "background") || PagesPresetSets(p, "wide") ||
        PagesPresetSets(p, "present")) {
        Place(0, Dy(182 - up));
        Label("A gray setting: the preset (Preset page) sets it when the game starts.");
    }
}

// Settings, Graphics API: which API the game draws with. Direct3D 11 is the
// default where it can start, else the first of the others that can; the two
// others are the SDL GPU backend's drivers.
void GraphicsPage(Pages& p) {
    Boxes& b = g_boxes;
    ApiRefresh();
    GroupBegin("Graphics API", 0, 0, Dx(336), Dy(132));
    Place(Dx(9), Dy(17));
    Label("Graphics API:");
    Place(Dx(77), Dy(15));
    Size(Dx(250));
    if (PagesPresetSets(p, "api")) Grey(kPresetGreyReason);
    ComboGreyed("api", &b.api, b.api_items, b.api_usable);
    Place(Dx(9), Dy(34));
    Size(Dx(320));
    const std::string def = ConfigApiLabel(b.api_default);
#if defined(__APPLE__)
    Label("The game draws the picture with this API.\nOn a Mac, Metal is the only API.");
#else
    Label(("The game draws the picture with this API. " + def + " is the default.\n" +
           "Select a different API only if the picture is incorrect or slow.\n" +
           "If the game does not start after you change this setting, select " + def + ".")
              .c_str());
#endif
    float y = 66;
    if (!kWindowsNames && BOF3X_D3D11) {   // a build with no Direct3D 11 has no DXVK (config.h)
        Place(Dx(9), Dy(y));
        Size(Dx(320));
        Label("On this system, Direct3D 11 uses Vulkan through DXVK.");
        y += 12;
    }
    // bof3x.ini can name an API whose entry is grey: the game then starts on
    // the default API. When no API can start, the game tries Direct3D 11 and
    // stops with its own message.
    const std::size_t sel = b.api >= 0 && static_cast<std::size_t>(b.api) < std::size(kApis) ? b.api : 0;
    if (b.api_none) {
        Place(Dx(9), Dy(y));
        Size(Dx(320));
#if defined(__APPLE__)
        Label("Metal cannot start on this computer. The game tries Metal and stops.");
#else
        Label(("No graphics API can start on this computer. The game tries " + def + " and stops.").c_str());
#endif
        y += 12;
    } else if (!b.api_why[sel].empty()) {
        Place(Dx(9), Dy(y));
        Size(Dx(320));
        Label(("The game uses " + def + ". " + b.api_why[sel]).c_str());
        y += 12;
    }
    // DIV-0279: for the SDL GPU backend's APIs; grey when the game draws with Direct3D 11.
    const Api played = b.api_why[sel].empty() ? kApis[sel] : b.api_default;
    Place(Dx(7), Dy(95));
    if (played == Api::kD3d11) Grey("Direct3D 11 does not need this setting.");
    Check("Fast transparency", &b.fast_transparency);
    Place(Dx(19), Dy(106));
    Size(Dx(310));
    Label("Draws transparent effects with less work for the graphics chip.\n"
          "Some colors can change by a very small amount. Direct3D 11 does not need this setting.");
    GroupEnd();
    if (PagesPresetSets(p, "api")) {
        Place(0, Dy(134));
        Label("A gray setting: the preset (Preset page) sets it when the game starts.");
    }
}

void PresetPage(Pages& p) {
    PresetRefresh(p);
    GroupBegin("Preset", 0, 0, Dx(346), Dy(166));
    Place(Dx(9), Dy(17));
    Label("Preset:");
    Place(Dx(59), Dy(15));
    Size(Dx(236));
    if (ComboGreyed("preset", &p.preset, g_boxes.preset_items, g_boxes.preset_usable)) ++p.stamp;
    const int sel = p.preset >= 0 && static_cast<std::size_t>(p.preset) < std::size(kPresets) ? p.preset : 0;
    Place(Dx(9), Dy(32));
    Size(Dx(330));
    // bof3x.ini can name a preset whose entry is grey: the sentence then says what is missing
    const std::wstring& why = g_boxes.preset_why[static_cast<std::size_t>(sel)];
    Label(PagesText(why.empty() ? std::wstring(kPresets[sel].note) : kPresets[sel].note + std::wstring(L" ") + why).c_str());
    // three lines for the sentence (PSP's, with what an install lacks), then the list
    Place(Dx(9), Dy(60));
    Size(Dx(330));
    Label("What the preset changes when the game starts. Your settings in bof3x.ini do not change.");
    Place(Dx(7), Dy(71));
    Size(Dx(332), Dy(90));
    ReadText("list", g_boxes.preset_list);
    GroupEnd();
}

}  // namespace bof3x::ui
