// game/achievements/achievements.h: Recomp Achievements' calls, in one file.
// docs/achievements-recomp.md holds the event names and where each fires.
#include "game/achievements/achievements.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <rl_achievements.h>

#include "game/cheats.h"
#include "hook/log.h"
#include "os/env.h"
#include "version.gen.h"

namespace bof3 {

namespace {

// The port's id in RecompLauncher's catalog (recomplauncher.com/game/breathoffire3pcport).
constexpr const char* kCatalogId = "breathoffire3pcport";

bool g_on = false;       // BOF3X_ACHIEVEMENTS=recomp, and Achievements_Start ran
bool g_started = false;  // Achievements_Start ran (it runs once)

// The cheats (game/cheats.h) that change what play gives: any of them on
// makes the session's unlocks Casual (docs/achievements-draft.md 9c). Each by
// its getter, so a mod's behaviour that turns one on (DIV-0244, DIV-0245)
// counts as well.
const char* CheatOn() {
    if (Cheats_ExpMultiplier() != 1) return "BOF3X_EXP";
    if (Cheats_ZennyMultiplier() != 1) return "BOF3X_ZENNY";
    if (Cheats_PilferRollMask() == 0 || Cheats_StealRollMask() == 0) return "BOF3X_STEAL";
    if (Cheats_EnemyInfoShown()) return "BOF3X_ENEMY_INFO";
    if (Cheats_MinigameNoFail()) return "BOF3X_NO_FAIL";
    if (Cheats_LearnAlways()) return "BOF3X_LEARN";
    if (Cheats_FaerieSpeed() != 1) return "BOF3X_FAERIE";
    return nullptr;
}

void Event(const char* name) {
    rl_ach_event(name);
    Log("achieve     event %s", name);
}

}  // namespace

void Achievements_Start() {
    if (g_started) Fatal("Achievements_Start ran twice");
    g_started = true;
    char text[32];
    const std::uint32_t n = os::GetEnv("BOF3X_ACHIEVEMENTS", text, sizeof text);
    if (n == 0 || (n < sizeof text && std::strcmp(text, "none") == 0)) return;
    if (n >= sizeof text || std::strcmp(text, "recomp") != 0)
        Fatal("BOF3X_ACHIEVEMENTS must be none or recomp: this release has no RetroAchievements client");
    rl_ach_set_info(kCatalogId, BOF3X_VERSION_STR);
    const int connected = rl_ach_init("", nullptr, nullptr);
    g_on = true;
    Log("achieve     Recomp Achievements: %s (BOF3X_ACHIEVEMENTS=recomp, %s %s)",
        connected ? "connected to RecompLauncher" : "not connected (no RecompLauncher session; RL_ACH_TEST is its test mode)",
        kCatalogId, BOF3X_VERSION_STR);
    if (const char* cheat = CheatOn()) {
        rl_ach_casual("cheats");
        Log("achieve     %s is on: this session's unlocks are Casual", cheat);
    }
}

void Achievements_Frame() {
    if (g_on) rl_ach_frame();
}

void Achievements_SaveLoaded() {
    if (!g_on) return;
    rl_ach_save_loaded();
    Log("achieve     save loaded");
}

void Achievements_Quickloaded() {
    if (!g_on) return;
    rl_ach_casual("save_state");
    rl_ach_save_loaded();
    Log("achieve     quickload: this session's unlocks are Casual");
}

void Achievements_BattleOver(unsigned event_id, unsigned end_flags) {
    if (!g_on || event_id == 0 || !(end_flags & 2)) return;
    char name[24];
    std::snprintf(name, sizeof name, "fight_won_%u", event_id);
    Event(name);
}

}  // namespace bof3
