// game/achievements/achievements.h: Recomp Achievements' calls, in one file.
// docs/achievements-recomp.md holds the event names and where each fires.
#include "game/achievements/achievements.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <rl_achievements.h>

#include "bof3/symbols.gen.h"
#include "common/image_base.h"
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

// ---- The scan of the save block (docs/achievements-round.md A3) ----------
//
// Each line of events.inc but the fights' is a test of the live save block
// that is true or false now. The scan keeps each test's last answer and fires
// the name when an answer turns true in play. After a load every true answer
// is reported as held earlier (rl_ach_event_earlier: kept by RecompLauncher,
// never Ranked), and in the attract demo the answers are taken with no
// report, so the demo's own block unlocks nothing.

constexpr std::uint32_t kBlockVa = 0x9039E0;   // the live save block, 0x10B0 bytes (save-interchange.md)
constexpr unsigned kBlockBytes = 0x10B0;
constexpr int kDemoChapter = 16;               // Cond_ByteFA in the attract demo (solo.h; Area_Enter skips it in play)
constexpr unsigned kScanEvery = 60;            // passes of the loop between two scans: about a second

enum class Test { BitSet, BitsAll, BitCount, ByteCount, ByteMin };

struct Watch {
    std::string name;
    Test test;
    unsigned offset, a, b, value;   // BitSet: a the bit. BitsAll: a..b. BitCount: a bits. ByteCount: a bytes, stride b.
    bool last = false;
};

std::vector<Watch> g_watch;
unsigned g_pass = 0;

std::string Numbered(const char* prefix, unsigned n) { return std::string(prefix) + "_" + std::to_string(n); }

void AddWatch(std::string name, Test test, unsigned offset, unsigned a, unsigned b, unsigned value) {
    unsigned end = offset + 1;   // one past the last byte the test reads
    switch (test) {
        case Test::BitSet: end = offset + a / 8 + 1; break;
        case Test::BitsAll: end = offset + b / 8 + 1; break;
        case Test::BitCount: end = offset + (a + 7) / 8; break;
        case Test::ByteCount: end = offset + (a - 1) * b + 1; break;
        case Test::ByteMin: break;
    }
    if (end > kBlockBytes) Fatal("achievements: the event %s reads past the save block (+0x%X)", name.c_str(), end);
    g_watch.push_back({std::move(name), test, offset, a, b, value});
}

void BuildWatches() {
#define ACH_FIGHT_EACH(prefix, first, last)
#define ACH_BIT_EACH(prefix, offset, first, last)     for (unsigned n = (first); n <= (last); ++n) AddWatch(Numbered(#prefix, n), Test::BitSet, (offset), n, 0, 0);
#define ACH_BIT_ALL(name, offset, first, last) AddWatch(#name, Test::BitsAll, (offset), (first), (last), 0);
#define ACH_BIT_COUNT(prefix, offset, bits, value)     AddWatch(Numbered(#prefix, (value)), Test::BitCount, (offset), (bits), 0, (value));
#define ACH_BYTE_COUNT(prefix, offset, count, stride, value)     AddWatch(Numbered(#prefix, (value)), Test::ByteCount, (offset), (count), (stride), (value));
#define ACH_BYTE_MIN(prefix, offset, value) AddWatch(Numbered(#prefix, (value)), Test::ByteMin, (offset), 0, 0, (value));
#include "game/achievements/events.inc"
#undef ACH_FIGHT_EACH
#undef ACH_BIT_EACH
#undef ACH_BIT_ALL
#undef ACH_BIT_COUNT
#undef ACH_BYTE_COUNT
#undef ACH_BYTE_MIN
}

bool Holds(const Watch& w, const unsigned char* block) {
    const unsigned char* p = block + w.offset;
    const auto bit = [p](unsigned n) { return (p[n / 8] >> (n % 8)) & 1u; };
    switch (w.test) {
        case Test::BitSet: return bit(w.a) != 0;
        case Test::BitsAll:
            for (unsigned n = w.a; n <= w.b; ++n)
                if (!bit(n)) return false;
            return true;
        case Test::BitCount: {
            unsigned count = 0;
            for (unsigned n = 0; n < w.a; ++n) count += bit(n);
            return count >= w.value;
        }
        case Test::ByteCount: {
            unsigned count = 0;
            for (unsigned i = 0; i < w.a; ++i) count += p[i * w.b] != 0;
            return count >= w.value;
        }
        case Test::ByteMin: return *p >= w.value;
    }
    Fatal("achievements: a watch with no test");
}

enum class Report { Live, Earlier, None };

void Scan(Report report) {
    const unsigned char* block = Wide(const unsigned char*, Img(kBlockVa));
    unsigned earlier = 0;
    for (Watch& w : g_watch) {
        const bool now = Holds(w, block);
        if (report == Report::Earlier && now) {
            rl_ach_event_earlier(w.name.c_str());
            ++earlier;
        } else if (report == Report::Live && now && !w.last) {
            Event(w.name.c_str());
        }
        w.last = now;
    }
    if (report == Report::Earlier) Log("achieve     the loaded save holds %u of %u events: reported as earlier", earlier, static_cast<unsigned>(g_watch.size()));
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
    BuildWatches();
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
    if (!g_on) return;
    rl_ach_frame();
    if (++g_pass < kScanEvery) return;
    g_pass = 0;
    Scan(Cond_ByteFA == kDemoChapter ? Report::None : Report::Live);
}

void Achievements_SaveLoaded() {
    if (!g_on) return;
    rl_ach_save_loaded();
    Log("achieve     save loaded");
    Scan(Report::Earlier);
}

void Achievements_Quickloaded() {
    if (!g_on) return;
    rl_ach_casual("save_state");
    rl_ach_save_loaded();
    Log("achieve     quickload: this session's unlocks are Casual");
    Scan(Report::Earlier);
}

void Achievements_BattleOver(unsigned event_id, unsigned end_flags) {
    if (!g_on || event_id == 0 || !(end_flags & 2)) return;
    char name[24];
    std::snprintf(name, sizeof name, "fight_won_%u", event_id);
    Event(name);
}

}  // namespace bof3
