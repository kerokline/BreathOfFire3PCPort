// Game Options, Cheats (DIV-0045, DIV-0046, DIV-0187, DIV-0188, DIV-0226,
// DIV-0243, DIV-0267 to DIV-0275; docs/cheats.md): one row for each group of cheats, with what is on
// in it and a Configure... button. The button shows that group's cheats in
// place of the tabs, as SatPixie's options and the RetroAchievements account
// are shown (frame.cpp), until Close (the owner, 2026-12-22: three pages of
// boxes, Page 1 to Page 3, before; issue 404 asks for more cheats than those
// had room for). A new cheat goes in its group's body and that group's `on`.
// The controls' texts are the Win32 launcher's pages', word for word.
//
// A group's controls change the boxes only, so Close keeps what was changed
// and the settings change on Back or Play, as for every page. Defaults in a
// group is that group's cheats; Defaults under the rows is every cheat.
//
// The Faerie village group also has the desert map's entrance (DIV-0204), which
// was on Mods, Extras until 2026-12-22 (the owner). Its line is desert_faerie=,
// as before; Ranked and the achievements already took it for a cheat.
//
// Triggered cheats (the owner, 2026-12-22): a row for each cheat that does one
// thing when you press its button, with a key cell and a pad cell. They are
// rows of the function keys' table, so page_controls.cpp draws them and writes
// them (CheatKeyRow), and the bind capture comes over this page and goes back
// to it.
//
// The boxes are read back only once touched: an ini that holds a multiplier
// over the cap is shown as the cap, and written back as it was read while no
// control of a group was used.
//
// While the Achievements page's Protect ranked play box is ticked and can be used
// (Pages::ranked_on, as that page shows it now, before Back or Play; the
// owner's call 3 of 2026-12-09), every cheat is grey and the rows say why: the
// launcher gives the game no cheat then (ConfigApplyEnvironment), and the
// boxes keep the cheat. lines as they are. Configure... stays usable, to read
// what is there.
#include "launcher/ui/pages.h"

#include "common/minigames.h"
#include "input/function_keys.h"
#include "launcher/ui/ui.h"

#include <string>

namespace bof3x::ui {

namespace {

constexpr int kCheatMultiplierMax = 10;   // the DLL clamps more to this (src/game/cheats.cpp)

struct Boxes {
    int exp = 1, zenny = 1, faerie = 1;
    bool steal = false, enemy_info = false, learn = false, zig = false, tide = false, engine = false;
    bool no_battles = false, keep_items = false, masters = false, keep_hp = false, keep_ap = false;
    bool desert_faerie = false;   // desert_faerie=, not a cheat. line
    bool no_fail[kMinigameCount] = {};   // each minigame, in Minigame's order
    bool touched = false;
};
Boxes g_boxes;

// Ranked (the header): set at the top of each page; Off() greys the next widget.
constexpr char kRankedWhy[] = "Ranked play is protected.";
bool g_ranked = false;
void Off() {
    if (g_ranked) Grey(kRankedWhy);
}

int Capped(int v) { return v > kCheatMultiplierMax ? kCheatMultiplierMax : v; }

// CheatsPopulate: the boxes from `ch`, each multiplier shown as the cap at most.
void FillBoxes(const Config::Cheats& ch) {
    Boxes& b = g_boxes;
    b.exp = Capped(ch.exp);
    b.zenny = Capped(ch.zenny);
    b.faerie = Capped(ch.faerie);
    b.steal = ch.steal;
    b.enemy_info = ch.enemy_info;
    for (unsigned i = 0; i < kMinigameCount; ++i) b.no_fail[i] = (ch.no_fail & (1u << i)) != 0;
    b.zig = ch.zig;
    b.tide = ch.tide;
    b.engine = ch.engine;
    b.no_battles = ch.no_battles;
    b.keep_items = ch.keep_items;
    b.masters = ch.masters;
    b.keep_hp = ch.keep_hp;
    b.keep_ap = ch.keep_ap;
    b.learn = ch.learn;
}

// One multiplier's row: its name and the slider, which shows its value.
void MultiplierRow(const char* text, const char* name, int* value, float y) {
    Place(Dx(7), Dy(y + 3));
    Off();
    Label(text);
    Place(Dx(99), Dy(y));
    Size(Dx(150));
    Off();
    if (Slider(name, value, 0, kCheatMultiplierMax)) g_boxes.touched = true;
    // No number beside the slider (the Win32 page's value text at 253): the slider shows it (the owner, 2026-11-20).
}

// A check box and the sentence under it, `y` dialog units down its group.
void CheckRow(const char* label, bool* on, float y, const char* note) {
    Place(Dx(7), Dy(y));
    Off();
    if (Check(label, on)) g_boxes.touched = true;
    Place(Dx(19), Dy(y + 12));
    Size(Dx(324));
    Off();
    Label(note);
}

// ---- The groups ----------------------------------------------------------------

void BattleBody(Pages&) {
    Boxes& b = g_boxes;
    CheckRow("Steal always succeeds##steal", &b.steal, 12,
             "Pilfer and Steal always take the enemy's item on the first try, if the enemy has an item.");
    CheckRow("Show every enemy's HP bar and stats##info", &b.enemy_info, 38,
             "The HP bar and the Identify stats show for every enemy, bosses too, before you defeat that kind.");
    CheckRow("The party loses no HP##keep_hp", &b.keep_hp, 64,
             "In battle only. It has no effect in the two fights that you must lose for the story to continue.");
    CheckRow("Abilities cost no AP##keep_ap", &b.keep_ap, 90,
             "All abilities and all dragon genes cost 0 AP, in battle and in the menu.");
    CheckRow("Items do not run out##keep_items", &b.keep_items, 116,
             "An item that you use, in battle or from the menu, stays. You can sell and discard items as usual.");
    CheckRow("No random battles##no_battles", &b.no_battles, 142,
             "Battles that are part of the story still start. The faerie village counts battles, so it grows more slowly.");
}

void RewardsBody(Pages&) {
    Boxes& b = g_boxes;
    MultiplierRow("EXP multiplier", "exp", &b.exp, 11);
    MultiplierRow("Zenny multiplier", "zenny", &b.zenny, 27);
    Place(Dx(7), Dy(47));
    Size(Dx(336));
    Off();
    Label("1 is normal. 0 gives no EXP or Zenny (no level-ups). Applies when each enemy is defeated.");
    Place(Dx(7), Dy(66));
    Off();
    if (Check("Examine always learns the skill that the enemy uses##learn", &b.learn)) b.touched = true;
    CheckRow("Masters teach at once##masters", &b.masters, 82,
             "A master teaches the next skill each time you talk to them. You do not have to gain levels.");
}

void FaerieBody(Pages&) {
    MultiplierRow("Faerie development speed", "faerie", &g_boxes.faerie, 11);
    Place(Dx(7), Dy(31));
    Size(Dx(336));
    Off();
    Label("1 is normal. 0 stops the village. At 10, the village counts each battle as 10 battles: food, new faeries, "
          "culture, jobs and shops come 10 times sooner.");
    Place(Dx(7), Dy(55));
    Size(Dx(336));
    Off();
    Label("When the slider is at 1, a mod can set the speed. The Definitive Edition sets 5.");
    CheckRow("Add a faerie village entrance on the desert map, near Caer Xhan##desert", &g_boxes.desert_faerie, 74,
             "A ring of flowers on the sand shows the entrance, as on the other maps. When you leave the village, you go "
             "back to the desert map.");
}

// One line each, the description in parentheses (the owner, 2026-12-22): room
// for more of issue 404's.
void MinigamesBody(Pages&) {
    constexpr float kLine = 16;
    // Minigame's order (common/minigames.h), then the duel.
    constexpr const char* kRows[kMinigameCount] = {
        "Rope pull: you cannot fail (wrong or late presses do not end the pull)##rope",
        "Lighthouse valve: you cannot fail (the confirm button opens the valve at any time)##valve",
        "Wood chopping: you cannot fail (you win with any number of hits)##chop",
        "Well: you cannot fail (each try ends in a win)##well",
        "Shisu: always the best prize (the item shop in Parch also sells the ingredients)##shisu",
    };
    float y = 12;
    const auto line = [&y](const char* label, bool* on) {
        Place(Dx(7), Dy(y));
        Off();
        if (Check(label, on)) g_boxes.touched = true;
        y += kLine;
    };
    for (unsigned i = 0; i < kMinigameCount; ++i) line(kRows[i], &g_boxes.no_fail[i]);
    line("Beyd against Zig: one hit defeats Zig (Zig has 1 HP and is slow and weak)##zig", &g_boxes.zig);
    line("Race against the tides: no time limit (the clock does not count down)##tide", &g_boxes.tide);
    line("Ship: the engine never overheats (you can hold the engine button)##engine", &g_boxes.engine);
}

void TriggeredBody(Pages& p) {
    const char* const why = g_ranked ? kRankedWhy : nullptr;
    Place(Dx(150), Dy(11));
    Off();
    Label("Keyboard");
    Place(Dx(207), Dy(11));
    Off();
    Label("Pad");
    float y = 21;
    for (int a = input::kFnKeysPageCount; a < input::kFnActionCount; ++a, y += 16) CheatKeyRow(p, a, y, why);
    Place(Dx(7), Dy(y + 6));
    Size(Dx(336));
    Off();
    Label("Each cheat occurs one time when you press its button. Restore works in battle, in the field and in the menu, "
          "but not for a member who has fallen. Catch works when a fish is on the line.");
    Place(Dx(7), Dy(y + 38));
    Size(Dx(336));
    Off();
    Label("Click a cell, then press a key or a pad button. Escape cancels. Red text: one key or pad button does two or "
          "more things.");
}

// What is on in a group, for its row: "EXP x5, Examine"; empty: nothing.
void Add(std::string* list, const std::string& what) {
    if (!list->empty()) *list += ", ";
    *list += what;
}
void AddTimes(std::string* list, const char* what, int times) {
    if (times != 1) Add(list, std::string(what) + " x" + std::to_string(times));
}
std::string BattleOn() {
    const Boxes& b = g_boxes;
    if (b.steal && b.enemy_info && b.keep_hp && b.keep_ap && b.keep_items && b.no_battles) return "All on";
    std::string on;
    if (g_boxes.steal) Add(&on, "Steal");
    if (g_boxes.enemy_info) Add(&on, "Enemy HP");
    if (g_boxes.keep_hp) Add(&on, "HP");
    if (g_boxes.keep_ap) Add(&on, "AP");
    if (g_boxes.keep_items) Add(&on, "Items");
    if (g_boxes.no_battles) Add(&on, "No battles");
    return on;
}
std::string RewardsOn() {
    std::string on;
    AddTimes(&on, "EXP", g_boxes.exp);
    AddTimes(&on, "Zenny", g_boxes.zenny);
    if (g_boxes.learn) Add(&on, "Examine");
    if (g_boxes.masters) Add(&on, "Masters");
    return on;
}
std::string FaerieOn() {
    std::string on;
    AddTimes(&on, "Speed", g_boxes.faerie);
    if (g_boxes.desert_faerie) Add(&on, "Desert entrance");
    return on;
}
std::string MinigamesOn() {
    constexpr const char* kNames[kMinigameCount] = {"Rope", "Valve", "Wood", "Well", "Shisu"};
    std::string on;
    bool all = g_boxes.zig && g_boxes.tide && g_boxes.engine;
    for (bool box : g_boxes.no_fail) all = all && box;
    if (all) return "All on";   // the names do not fit the row
    for (unsigned i = 0; i < kMinigameCount; ++i)
        if (g_boxes.no_fail[i]) Add(&on, kNames[i]);
    if (g_boxes.zig) Add(&on, "Zig");
    if (g_boxes.tide) Add(&on, "Tides");
    if (g_boxes.engine) Add(&on, "Engine");
    return on;
}

std::string TriggeredOn() {
    constexpr const char* kNames[] = {"Restore", "Fish"};
    static_assert(sizeof kNames / sizeof kNames[0] == input::kFnActionCount - input::kFnKeysPageCount);
    std::string on;
    for (int a = input::kFnKeysPageCount; a < input::kFnActionCount; ++a)
        if (CheatKeySet(a)) Add(&on, kNames[a - input::kFnKeysPageCount]);
    return on;
}

void BattleSet(Boxes& b, bool to) {
    b.steal = b.enemy_info = b.keep_hp = b.keep_ap = b.keep_items = b.no_battles = to;
}
void BattleDefaults(Boxes& b) { BattleSet(b, false); }
void BattleAll(Boxes& b) { BattleSet(b, true); }
void TriggeredDefaults(Boxes&) { CheatKeysClear(); }
void RewardsDefaults(Boxes& b) {
    b.exp = b.zenny = 1;
    b.learn = b.masters = false;
}
void FaerieDefaults(Boxes& b) {
    b.faerie = 1;
    b.desert_faerie = false;
}
void MinigamesSet(Boxes& b, bool to) {
    for (bool& on : b.no_fail) on = to;
    b.zig = b.tide = b.engine = to;
}
void MinigamesDefaults(Boxes& b) { MinigamesSet(b, false); }
void MinigamesAll(Boxes& b) { MinigamesSet(b, true); }

struct Group {
    const char* name;
    const char* button;   // Configure..., with a name of its own
    float height;         // the group's box, in dialog units
    void (*body)(Pages&);
    std::string (*on)();
    void (*defaults)(Boxes&);
    void (*all)(Boxes&);   // Enable all, for a group of boxes alone; null where there is a multiplier
};
constexpr Group kGroups[] = {
    {"Battle", "Configure...##battle", 170, BattleBody, BattleOn, BattleDefaults, BattleAll},
    {"Rewards and skills", "Configure...##rewards", 110, RewardsBody, RewardsOn, RewardsDefaults, nullptr},
    {"Faerie village", "Configure...##faerie", 112, FaerieBody, FaerieOn, FaerieDefaults, nullptr},
    {"Minigames", "Configure...##minigames", 142, MinigamesBody, MinigamesOn, MinigamesDefaults, MinigamesAll},
    {"Triggered cheats", "Configure...##triggered", 112, TriggeredBody, TriggeredOn, TriggeredDefaults, nullptr},
};
constexpr int kGroupCount = static_cast<int>(sizeof kGroups / sizeof kGroups[0]);

bool g_focus = false;   // the group's page opens: its Close takes the focus

}  // namespace

void CheatsOpen(Pages& p) {
    g_boxes = Boxes{};
    FillBoxes(p.cfg->cheats);
    g_boxes.desert_faerie = p.cfg->desert_faerie;
    p.cheats_open = -1;
}

// Only once a control was used (the header).
void CheatsApply(Pages& p) {
    const Boxes& b = g_boxes;
    if (!b.touched) return;
    Config::Cheats& ch = p.cfg->cheats;
    ch.exp = b.exp < 0 ? 0 : Capped(b.exp);
    ch.zenny = b.zenny < 0 ? 0 : Capped(b.zenny);
    ch.faerie = b.faerie < 0 ? 0 : Capped(b.faerie);
    ch.steal = b.steal;
    ch.enemy_info = b.enemy_info;
    ch.no_fail = 0;
    for (unsigned i = 0; i < kMinigameCount; ++i)
        if (b.no_fail[i]) ch.no_fail |= 1u << i;
    ch.zig = b.zig;
    ch.tide = b.tide;
    ch.engine = b.engine;
    ch.no_battles = b.no_battles;
    ch.keep_items = b.keep_items;
    ch.masters = b.masters;
    ch.keep_hp = b.keep_hp;
    ch.keep_ap = b.keep_ap;
    ch.learn = b.learn;
    p.cfg->desert_faerie = b.desert_faerie;
}

// The sub-tab: the groups' rows.
void CheatsPage(Pages& p) {
    g_ranked = p.ranked_on;
    constexpr float kRow = 22;
    GroupBegin("Cheats", 0, 0, Dx(286), Dy(14 + kRow * kGroupCount));
    for (int i = 0; i < kGroupCount; ++i) {
        const Group& g = kGroups[i];
        const float y = 12 + kRow * static_cast<float>(i);
        Place(Dx(7), Dy(y + 2));
        Label(g.name);
        const std::string on = g.on();
        Place(Dx(87), Dy(y + 2));
        Size(Dx(132));
        Off();
        LabelCut(g_ranked ? kRankedWhy : on.empty() ? "Off" : on.c_str(), false);
        Place(Dx(226), Dy(y));
        Size(Dx(54), Dy(12));
        if (Button(g.button)) {
            p.cheats_open = i;
            g_focus = true;
        }
    }
    GroupEnd();

    Place(0, Dy(14 + kRow * kGroupCount + 6));
    Size(0, 23);
    Off();
    if (Button("Set all cheats to defaults##cheats")) {
        FillBoxes(Config::Cheats{});
        g_boxes.desert_faerie = false;
        CheatKeysClear();
        g_boxes.touched = true;
    }
}

// One group's cheats, in place of the tabs (frame.cpp).
void CheatsGroupPage(Pages& p) {
    if (p.cheats_open < 0 || p.cheats_open >= kGroupCount) {
        p.cheats_open = -1;
        return;
    }
    const Group& g = kGroups[p.cheats_open];
    g_ranked = p.ranked_on;

    Place(0, 0);
    Label("Cheats");
    GroupBegin(g.name, 0, Dy(12), Dx(350), Dy(g.height));
    g.body(p);
    GroupEnd();

    Place(0, Dy(200));
    Size(Dx(52), 23);
    Off();
    if (Button("Defaults")) {
        g.defaults(g_boxes);
        g_boxes.touched = true;
    }
    if (g.all != nullptr) {
        Place(Dx(58), Dy(200));
        Size(Dx(52), 23);
        Off();
        if (Button("Enable all")) {
            g.all(g_boxes);
            g_boxes.touched = true;
        }
    }
    Place(Dx(350 - 52), Dy(200));
    Size(Dx(52), 23);
    const bool close = Button("Close");
    if (g_focus) DefaultFocus();
    g_focus = false;
    if (close || Pressed(Press::kBack)) p.cheats_open = -1;
}

}  // namespace bof3x::ui
