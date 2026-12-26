// Mods, Extras, Page 1: the launcher's extras (launcher.rc IDD_PAGE_EXTRA;
// docs/launcher-settings.md 2a). Four toggles, Auto text's with its speed list (DIV-0265), each with its
// sentence. (The desert map's faerie village entrance was here, then on Page 2;
// it is in the Cheats' Faerie village group since 2026-12-22, page_cheats.cpp.)
// While the Achievements page's Protect ranked play box is ticked and can be used
// (Pages::ranked_on), the toggle that changes play is grey: the blue skill name
// (the owner's call of 2026-12-09, DIV-0255). Its value stays, as the cheats'
// do; the launcher does not give it to the game (ConfigApplyEnvironment).
#include "launcher/ui/pages.h"

#include "launcher/ui/ui.h"

namespace bof3x::ui {

namespace {

struct Boxes {
    bool text_faster = false, unlearned_blue = false;
    bool auto_text = false;
    int auto_speed = 0;   // the list's place: Config::auto_text_speed less 1 (Off is the box)
};
Boxes g_boxes;

const char kRankedWhy[] = "Ranked play is protected. This option is off.";

}  // namespace

void ExtrasOpen(Pages& p) {
    const Config& cfg = *p.cfg;
    p.ruby_ui = cfg.ruby_ui;
    g_boxes.text_faster = cfg.text_faster;
    g_boxes.auto_text = cfg.auto_text;
    g_boxes.auto_speed = cfg.auto_text_speed - 1;
    g_boxes.unlearned_blue = cfg.unlearned_blue;
}

void ExtrasApply(Pages& p) {
    Config& cfg = *p.cfg;
    cfg.ruby_ui = p.ruby_ui;
    cfg.ruby_ui_named = true;
    cfg.text_faster = g_boxes.text_faster;
    cfg.auto_text = g_boxes.auto_text;
    cfg.auto_text_speed = g_boxes.auto_speed + 1;
    cfg.unlearned_blue = g_boxes.unlearned_blue;
}

void ExtrasPage(Pages& p) {
    GroupBegin("Extras", 0, 0, Dx(336), Dy(144));
    Place(Dx(7), Dy(10));
    Check("Show the Row above the text box on Settings (furigana or a second language)", &p.ruby_ui);
    Place(Dx(19), Dy(21));
    Size(Dx(312));
    Label("The row is a second line of text above the game text: furigana from a mod, or a different language of this install. When you add a furigana mod, this box turns on. Off: only the box is hidden. The game still shows the row that you selected.");
    Place(Dx(7), Dy(48));
    Check("Faster text: Msg Speed Med. runs at Fast speed, and Fast shows each page at once", &g_boxes.text_faster);
    Place(Dx(19), Dy(59));
    Size(Dx(312));
    Label("For text boxes outside battle. Battle messages already show at once. The pauses in the text stay. Slow does not change.");
    Place(Dx(7), Dy(79));
    Check("Auto text is on when the game starts", &g_boxes.auto_text);
    Place(Dx(178), Dy(79));
    Label("Speed");
    Place(Dx(204), Dy(77));
    Size(Dx(62));
    Combo("auto-text-speed", &g_boxes.auto_speed, {"Slow", "Medium", "Fast"});
    Place(Dx(19), Dy(92));
    Size(Dx(312));
    Label("Text boxes go to the next page without a button. You always make the choices. F2 turns this on or off in the game, at the speed that you select here.");
    Place(Dx(7), Dy(113));
    if (p.ranked_on) Grey(kRankedWhy);
    Check("Show the name of a skill that you can learn in blue", &g_boxes.unlearned_blue);
    Place(Dx(19), Dy(124));
    Size(Dx(312));
    if (p.ranked_on) Grey(kRankedWhy);
    Label("In battle only. When an enemy uses a skill that the party can learn and does not know, the name of the skill shows in blue. Menus do not change.");
    GroupEnd();
}

}  // namespace bof3x::ui
