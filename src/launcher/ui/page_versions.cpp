// Game Options, Release Differences: the three suites (docs/launcher-suites.md;
// the Win32 launcher's two pages IDD_PAGE_VERSIONS and IDD_PAGE_VERSIONS2,
// "Graphics and audio" and "Data", as one page since 2026-12-12, the owner's
// call). config_dialog.cpp's SuitesRefresh, SuiteRadioClicked and the suites'
// part of ReadBack, less the windows. The texts are the Win32 pages', word for
// word.
//
// Graphics, audio and data, each the PlayStation's version or the PSP's
// (recipes/suites.toml). Every suite is shown whatever the install; a side the
// install cannot play is grey with the discs that would enable it, and on a
// PSP base it is the PlayStation's side that is grey. A member is grey when
// choosing its suite cannot play it, and the reason line says why. The pages
// read the cache named in the Data tab's box as it stands, so another cache
// makes them again (Pages::stamp); a choice is written as opt= only in
// PagesApply (SuitesOptEdit), and an untouched page writes opt= back as read.
#include "launcher/ui/pages.h"

#include "launcher/ui/ui.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace bof3x::ui {

namespace {

// The suites' texts as last made, at this stamp.
struct Boxes {
    std::string note;                 // the line under the box's title (IDC_SUITENOTE)
    std::vector<std::string> labels;  // "Graphics:"
    std::vector<std::string> lists;   // what the PSP's version changes, one line (suites.toml `list`)
    std::vector<std::string> why;     // each suite's reason line (kSuiteWhy)
    std::string shared;               // the reason that two or more suites have, said once under the note
    unsigned stamp = 0;
};
Boxes g_boxes;
int g_skip = 0;   // Angel Tower Skip (DIV-0278): 0 Enabled, 1 Disabled

std::wstring WideAscii(const std::string& s) {
    std::wstring w;
    for (unsigned char c : s) w += static_cast<wchar_t>(c);
    return w;
}

// The suites for the install as the pages stand: the cache box, the Language
// box and opt= as read. A choice whose side is now grey is taken back.
void SuitesRefresh(Pages& p) {
    Boxes& b = g_boxes;
    if (b.stamp == p.stamp) return;
    b.stamp = p.stamp;
    const std::wstring cache = PagesCacheRoot(p), data = PagesDataRoot(p), game = p.game_dir;
    SuiteInputs in;
    in.manifest = ManifestRead(cache);
    // a layer's songs from the cache the music reads, under BOF3X_CACHE_DATA=0 too
    in.installed = [game, data, cache](const char* layer) { return ConfigOptInstalled(game, layer, data, cache); };
    in.language = PagesLanguageChosen(p);
    in.opt = p.cfg->opt;
    in.psp = p.cfg->psp;
    in.defaults = ConfigOptDefaultInstalled(game, data);
    p.suites = SuitesEvaluate(in);
    p.choice.resize(p.suites.size(), -1);

    std::wstring note;
    if (!in.manifest.error.empty()) {
        note = WideAscii(in.manifest.error) + L": these options are not available.";
    } else if (!in.manifest.present) {
        note = cache.empty() ? L"No cache folder is set. The PSP versions need one (Data tab)."
                             : L"The cache folder has no manifest.toml. Build the install again (Data, Sources).";
    } else {
        // the sources themselves are listed on Data, Sources
        note = std::wstring(in.manifest.base_policy == "psp" ? L"This install uses PSP data."
                                                             : L"This install uses PlayStation data.") +
               L" Select a version for each group. The items under a group are what the PSP version changes.";
    }
    b.note = PagesText(note);

    b.labels.assign(p.suites.size(), std::string());
    b.why.assign(p.suites.size(), std::string());
    b.lists.assign(p.suites.size(), std::string());
    // Why a side is grey, for each suite. The same words for each suite that
    // has any are said once, under the note (the owner, 2026-12-12: one page,
    // and no scroll where that can be).
    std::vector<std::wstring> side(p.suites.size());
    std::wstring shared;
    int with_side = 0;
    bool alike = true;
    for (std::size_t i = 0; i < p.suites.size(); ++i) {
        const SuiteState& s = p.suites[i];
        if (!s.psx_enabled && !s.psx_why.empty()) side[i] += s.psx_why + L" ";
        if (!s.psp_enabled && !s.psp_why.empty() && s.psp_why != s.psx_why) side[i] += s.psp_why + L" ";
        if (side[i].empty()) continue;
        if (with_side++ == 0) shared = side[i];
        else if (side[i] != shared) alike = false;
    }
    if (with_side < 2 || !alike) shared.clear();
    b.shared = PagesText(shared.empty() ? shared : shared.substr(0, shared.size() - 1));
    for (std::size_t i = 0; i < p.suites.size(); ++i) {
        const SuiteState& s = p.suites[i];
        b.labels[i] = PagesText(std::wstring(s.info->label) + L":");
        b.lists[i] = PagesText(s.info->list);
        int& choice = p.choice[i];
        if ((choice == 0 && !s.psx_enabled) || (choice == 1 && !s.psp_enabled)) choice = -1;
        const int shown = choice >= 0 ? choice : s.side == SuiteSide::kPsx ? 0 : s.side == SuiteSide::kPsp ? 1 : -1;

        // The reasons, the same reason said once for the members that share it.
        std::vector<std::pair<std::wstring, std::wstring>> notes;   // note, the members it is about
        for (const SuiteMemberState& m : s.members) {
            if (m.note.empty()) continue;
            auto it = std::find_if(notes.begin(), notes.end(), [&](const auto& n) { return n.first == m.note; });
            if (it == notes.end()) notes.emplace_back(m.note, m.info->label);
            else it->second += std::wstring(L", ") + m.info->label;
        }
        // A suite with a grey side shows that reason alone. With both sides
        // open, a member the PSP's version cannot play here is named with its
        // reason: the PlayStation's version of that member stays.
        std::wstring why;
        if (shared.empty()) why += side[i];
        if (shown < 0) why += L"bof3x.ini (opt=, psp=) sets part of this group. Select a version to change it. ";
        if (side[i].empty())
            for (const auto& [n, who] : notes) why += who + L": " + n + L". ";
        if (!why.empty()) why.pop_back();
        b.why[i] = PagesText(why);
    }
}

// The page's box and its texts, in dialog units. The box is as wide as the
// page less its scroll bar. Under a suite's label line is its list line, what
// the PSP's version changes (the owner's words, 2026-12-12, in place of a
// line for each member), and its reason line; each is as high as its text.
constexpr float kBoxW = 338, kTextX = 16, kTextW = kBoxW - kTextX - 8, kSuiteGap = 7;

// The dialog units a suite's rows take under its label line.
float SuiteTextHeight(std::size_t i) {
    const Boxes& b = g_boxes;
    float h = 11 + LabelHeight(b.lists[i].c_str(), Dx(kTextW)) / Dy(1);
    if (!b.why[i].empty()) h += 1 + LabelHeight(b.why[i].c_str(), Dx(kTextW)) / Dy(1);
    return h;
}

// Suite `i` with its label line at `y` dialog units in the group. Returns the
// line for the suite after it.
float SuiteRows(Pages& p, std::size_t i, float y) {
    if (i >= p.suites.size()) return y;
    const SuiteState& s = p.suites[i];
    const Boxes& b = g_boxes;
    Place(Dx(8), Dy(y));
    Label(b.labels[i].c_str());

    int& choice = p.choice[i];
    int shown = choice >= 0 ? choice : s.side == SuiteSide::kPsx ? 0 : s.side == SuiteSide::kPsp ? 1 : -1;
    const std::string id = s.info->id;
    const std::string psx_why = PagesText(s.psx_why), psp_why = PagesText(s.psp_why);
    // The preset (Preset page) sets this suite at the PSP's side when the game starts.
    const bool preset = PresetSets(PagesPresetPlan(p), id);
    Place(Dx(50), Dy(y - 1));
    if (preset) Grey(kPresetGreyReason);
    else if (!s.psx_enabled) Grey(psx_why.c_str());
    if (Radio(((s.psp_base ? "PlayStation" : "PlayStation (base)") + std::string("##") + id + "-psx").c_str(), &shown, 0))
        choice = 0;
    Place(Dx(156), Dy(y - 1));
    if (preset) Grey(kPresetGreyReason);
    else if (!s.psp_enabled) Grey(psp_why.c_str());
    if (Radio(((s.psp_base ? "PSP (base)" : "PSP") + std::string("##") + id + "-psp").c_str(), &shown, 1))
        choice = 1;

    // The list, grey with the side's reason when the PSP's version cannot be used.
    const float list_h = LabelHeight(b.lists[i].c_str(), Dx(kTextW)) / Dy(1);
    Place(Dx(kTextX), Dy(y + 11));
    Size(Dx(kTextW));
    if (!s.psp_enabled) Grey(psp_why.c_str());
    Label(b.lists[i].c_str());
    if (!b.why[i].empty()) {
        Place(Dx(kTextX), Dy(y + 11 + list_h + 1));
        Size(Dx(kTextW));
        Label(b.why[i].c_str());
    }
    y += SuiteTextHeight(i);
    return y + kSuiteGap;
}

// Angel Tower Skip (DIV-0278; the owner, 2026-12-31): a code name in off=,
// on by default, not a suite - no disc's data is needed, so it does not follow the install.
void SkipRows(Pages& p, float y) {
    const std::string why = PagesText(ConfigCodeWhyGrey(kAngelTowerSkipCode, PagesPresetPlan(p).off));
    int off = 1;   // grey is off in the game: shown as Disabled, the player's own choice kept
    int* const shown = why.empty() ? &g_skip : &off;
    const char* const text =
        "Enabled: After a battle in the room before, a battle can start behind the ledge and put the party on it. "
        "The US and European PlayStation versions do this. Disabled: No battle starts there.";
    const float text_h = LabelHeight(text, Dx(kTextW)) / Dy(1);
    const float why_h = why.empty() ? 0 : 1 + LabelHeight(why.c_str(), Dx(kTextW)) / Dy(1);
    GroupBegin("PlayStation tricks", 0, Dy(y), Dx(kBoxW), Dy(12 + 11 + text_h + why_h + 6));
    Place(Dx(8), Dy(12));
    Label("Angel Tower Skip:");
    Place(Dx(84), Dy(11));
    if (!why.empty()) Grey(why.c_str());
    Radio("Enabled##angel-tower-skip", shown, 0);
    Place(Dx(156), Dy(11));
    if (!why.empty()) Grey(why.c_str());
    Radio("Disabled##angel-tower-skip", shown, 1);
    Place(Dx(kTextX), Dy(23));
    Size(Dx(kTextW));
    Label(text);
    if (!why.empty()) {
        Place(Dx(kTextX), Dy(23 + text_h + 1));
        Size(Dx(kTextW));
        Label(why.c_str());
    }
    GroupEnd();
}

}  // namespace

void VersionsOpen(Pages& p) {
    g_boxes = Boxes{};
    p.suites.clear();
    p.choice.assign(std::size(suites_gen::kSuites), -1);
    // Each suite's side as opt= plays it now (an empty opt= the default
    // layers, none of which is a suite's).
    SuitesRefresh(p);
    g_skip = ConfigListTurnsOff(p.cfg->off, kAngelTowerSkipCode) ? 1 : 0;
}

// The suites: a choice moves its layers in opt=; none chosen, opt= as read.
// The Jukebox's chord box with them, in one edit of the line as read: a
// choice that returns to where it started writes opt= back byte for byte.
void VersionsApply(Pages& p) {
    SuitesRefresh(p);   // the suites for the cache and the language as they stand, as the Win32 page kept them
    Config& cfg = *p.cfg;
    std::vector<std::pair<std::string, bool>> extra;
    if (p.chord >= 0) extra.emplace_back(kChordLayer, p.chord == 1);
    cfg.opt = SuitesOptEdit(cfg.opt, ConfigOptDefaultInstalled(p.game_dir, PagesDataRoot(p)), p.suites, p.choice, extra);
    cfg.psp = SuitesPspEdit(cfg.psp, p.suites, p.choice);   // DIV-0108: the code members
    cfg.off = ConfigBehaviourEdit(cfg.off, kAngelTowerSkipCode, g_skip == 1);   // off= has on='s form
}

// The three suites, one under the other. The box is as high as its rows: the
// page scrolls where an install's reason lines are long (ui.h AreaBegin).
void VersionsPage(Pages& p) {
    SuitesRefresh(p);
    const Boxes& b = g_boxes;
    const float note_h = LabelHeight(b.note.c_str(), Dx(kBoxW - 16)) / Dy(1);
    const float shared_h = b.shared.empty() ? 0 : 2 + LabelHeight(b.shared.c_str(), Dx(kBoxW - 16)) / Dy(1);
    const float first = 12 + note_h + shared_h + 4;
    float h = first;
    for (std::size_t i = 0; i < p.suites.size(); ++i) h += SuiteTextHeight(i) + kSuiteGap;
    GroupBegin("PlayStation or PSP version", 0, 0, Dx(kBoxW), Dy(h));
    Place(Dx(8), Dy(12));
    Size(Dx(kBoxW - 16));
    Label(b.note.c_str());
    if (!b.shared.empty()) {
        Place(Dx(8), Dy(12 + note_h + 2));
        Size(Dx(kBoxW - 16));
        Label(b.shared.c_str());
    }
    float y = first;
    for (std::size_t i = 0; i < p.suites.size(); ++i) y = SuiteRows(p, i, y);
    GroupEnd();
    SkipRows(p, h + 6);
}

}  // namespace bof3x::ui
