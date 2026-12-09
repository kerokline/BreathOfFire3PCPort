// Game Options, Achievements (IDEAS I76; docs/retroachievements-feasibility.md
// 7, the owner's call 1 of 2026-12-07): one setting, achievements=, with three
// choices - no achievements, RetroAchievements' PlayStation set (casual mode,
// the player's RetroAchievements account), or Recomp Achievements
// (RecompLauncher, this project's own list). No Win32 page came before it.
//
// A choice is grey, with the reason under it, when ConfigAchievementsState
// says it cannot be used: the release has no client for it yet
// (kAchievementsClients), the install has no US PlayStation disc among its
// sources (RetroAchievements), or RecompLauncher did not start the launcher
// (Recomp Achievements). The state is made again when Pages::stamp moves,
// from the cache the Data page's box names now (PagesCacheRoot). A grey
// choice that achievements= names stays chosen and is written back as read;
// the player can still move to another choice that is not grey.
//
// The owner's calls of 2026-12-09: the page opens on the setting in use
// (ConfigAchievementsEffective: with no achievements= line, Recomp
// Achievements under RecompLauncher), and Apply makes a choice of it only when
// the player moved the choice - an untouched page leaves "not chosen" as it
// is. Under Recomp Achievements, the Ranked run box (ranked=): grey unless
// Recomp Achievements is the choice on the page and can be used. Ticked and
// usable, it sets Pages::ranked_on, and the Cheats pages, two of the Extras
// and the mods that change more than text are grey.
#include "launcher/ui/pages.h"

#include "common/cache_manifest.h"
#include "launcher/ui/ui.h"
#include "os/env.h"

namespace bof3x::ui {

namespace {

const char kRankedWhy[] = "Ranked needs Recomp Achievements.";

struct Boxes {
    int choice = 0;   // Achievements' order: kNone, kRetro, kRecomp
    int opened = 0;   // the choice the page opened with (the setting in use)
    bool ranked = false;
    AchievementsState state;
    std::string retro_why, recomp_why;
    unsigned stamp = 0;
};
Boxes g_boxes;

bool RecompSession() { return bof3::os::GetEnvW(L"RL_SESSION", nullptr, 0) > 0; }

void AchievementsRefresh(Pages& p) {
    Boxes& b = g_boxes;
    if (b.stamp == p.stamp) return;
    b.stamp = p.stamp;
    const CacheManifest m = ManifestRead(PagesCacheRoot(p));
    b.state = ConfigAchievementsState(m.sources, RecompSession());
    b.retro_why = PagesText(b.state.retro_why);
    b.recomp_why = PagesText(b.state.recomp_why);
}

// Whether the Ranked box can be used: Recomp Achievements is the choice on the
// page and can be used.
bool RankedEnabled(const Boxes& b, bool recomp_enabled) {
    return recomp_enabled && b.choice == static_cast<int>(Achievements::kRecomp);
}

}  // namespace

void AchievementsOpen(Pages& p) {
    g_boxes = Boxes{};
    const bool session = RecompSession();
    g_boxes.choice = g_boxes.opened = static_cast<int>(ConfigAchievementsEffective(*p.cfg, session));
    g_boxes.ranked = p.cfg->ranked;
    // Recomp Achievements' state does not follow the sources: no manifest is read here.
    p.ranked_on = g_boxes.ranked && RankedEnabled(g_boxes, ConfigAchievementsState({}, session).recomp_enabled);
}

void AchievementsApply(Pages& p) {
    if (g_boxes.choice != g_boxes.opened) {
        p.cfg->achievements = static_cast<Achievements>(g_boxes.choice);
        p.cfg->achievements_chosen = true;
    }
    p.cfg->ranked = g_boxes.ranked;
}

void AchievementsPage(Pages& p) {
    Boxes& b = g_boxes;
    AchievementsRefresh(p);
    const AchievementsState& s = b.state;

    GroupBegin("Achievements", 0, 0, Dx(286), Dy(176));
    Place(Dx(7), Dy(12));
    Radio("No achievements##none", &b.choice, static_cast<int>(Achievements::kNone));

    Place(Dx(7), Dy(30));
    if (!s.retro_enabled) Grey(b.retro_why.c_str());
    Radio("RetroAchievements##retro", &b.choice, static_cast<int>(Achievements::kRetro));
    Place(Dx(19), Dy(42));
    Size(Dx(262));
    if (!s.retro_enabled) Grey(b.retro_why.c_str());
    Label("Uses the achievements of the PlayStation version. Sign in with your RetroAchievements account. "
          "Unlocks are in casual mode only.");

    Place(Dx(7), Dy(70));
    if (!s.recomp_enabled) Grey(b.recomp_why.c_str());
    Radio("Recomp Achievements##recomp", &b.choice, static_cast<int>(Achievements::kRecomp));
    Place(Dx(19), Dy(82));
    Size(Dx(262));
    if (!s.recomp_enabled) Grey(b.recomp_why.c_str());
    Label("Uses the achievements of this version of the game. RecompLauncher records the unlocks.");

    // Ranked, under Recomp Achievements (the owner's call 2 of 2026-12-09).
    const bool ranked_enabled = RankedEnabled(b, s.recomp_enabled);
    Place(Dx(19), Dy(98));
    if (!ranked_enabled) Grey(kRankedWhy);
    Check("Ranked run##ranked", &b.ranked);
    Place(Dx(31), Dy(110));
    Size(Dx(250));
    if (!ranked_enabled) Grey(kRankedWhy);
    Label("Turns off all cheats, the extras that change play, and each mod that changes more than text. A new game "
          "that you start with this on is a ranked run. Only a ranked run can go on the leaderboards.");
    p.ranked_on = b.ranked && ranked_enabled;

    Place(Dx(7), Dy(142));
    Size(Dx(274));
    std::string why = b.retro_why;
    if (!b.recomp_why.empty()) why += (why.empty() ? "" : "\n") + b.recomp_why;
    Label(why.c_str());
    GroupEnd();
}

}  // namespace bof3x::ui
