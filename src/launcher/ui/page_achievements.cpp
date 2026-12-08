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
#include "launcher/ui/pages.h"

#include "common/cache_manifest.h"
#include "launcher/ui/ui.h"
#include "os/env.h"

namespace bof3x::ui {

namespace {

struct Boxes {
    int choice = 0;   // Achievements' order: kNone, kRetro, kRecomp
    AchievementsState state;
    std::string retro_why, recomp_why;
    unsigned stamp = 0;
};
Boxes g_boxes;

void AchievementsRefresh(Pages& p) {
    Boxes& b = g_boxes;
    if (b.stamp == p.stamp) return;
    b.stamp = p.stamp;
    const CacheManifest m = ManifestRead(PagesCacheRoot(p));
    b.state = ConfigAchievementsState(m.sources, bof3::os::GetEnvW(L"RL_SESSION", nullptr, 0) > 0);
    b.retro_why = PagesText(b.state.retro_why);
    b.recomp_why = PagesText(b.state.recomp_why);
}

}  // namespace

void AchievementsOpen(Pages& p) {
    g_boxes = Boxes{};
    g_boxes.choice = static_cast<int>(p.cfg->achievements);
}

void AchievementsApply(Pages& p) { p.cfg->achievements = static_cast<Achievements>(g_boxes.choice); }

void AchievementsPage(Pages& p) {
    Boxes& b = g_boxes;
    AchievementsRefresh(p);
    const AchievementsState& s = b.state;

    GroupBegin("Achievements", 0, 0, Dx(286), Dy(130));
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

    Place(Dx(7), Dy(108));
    Size(Dx(274));
    std::string why = b.retro_why;
    if (!b.recomp_why.empty()) why += (why.empty() ? "" : "\n") + b.recomp_why;
    Label(why.c_str());
    GroupEnd();
}

}  // namespace bof3x::ui
