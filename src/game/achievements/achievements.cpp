// game/achievements/achievements.h: Recomp Achievements' calls, in one file.
// docs/achievements-recomp.md holds the event names and where each fires.
#include "game/achievements/achievements.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <rl_achievements.h>
#include <rl_retroachievements.h>

#include "bof3/symbols.gen.h"
#include "common/image_base.h"
#include "common/sha256.h"
#include "common/badge_names.h"
#include "game/achievements/badges.h"
#include "game/achievements/ra_view.h"
#include "game/battle_actions.h"
#include "game/battle_phases_callees.h"
#include "game/cheats.h"
#include "common/language_tags.h"
#include "game/notice/notice.h"
#include "game/save_menu_callees.h"
#include "hook/log.h"
#include "os/env.h"
#include "os/wide_text.h"
#include "version.gen.h"

namespace bof3 {

namespace {

// The port's id in RecompLauncher's catalog (recomplauncher.com/game/breathoffire3pcport).
constexpr const char* kCatalogId = "breathoffire3pcport";

bool g_on = false;       // BOF3X_ACHIEVEMENTS=recomp or both, and Achievements_Start ran
bool g_ra = false;       // BOF3X_ACHIEVEMENTS=retroachievements or both, and the library's RetroAchievements part is on
bool g_started = false;  // Achievements_Start ran (it runs once)
bool g_ranked = false;   // this session can make and keep ranked runs: the release's key, and nothing on that ends one
bool g_locked = false;   // BOF3X_RANKED=1 (the launcher's Protect ranked play box) holds: what would end a ranked run is refused
bool g_fight27_helped = false;   // Achievements_Fight27: a member acted in the fight under way
bool g_casual_said = false;   // rl_ach_casual went out: the library keeps the session Casual from there

// ---- Ranked runs (docs/achievements-draft.md 9c, 9d; DIV-0255) ------------
//
// Three fields of ours in the save block's free tail, after Solo_ChampionMark
// (+0x1041): the ranked mark, the run's count of logic frames, and a keyed tag
// over the block. Capcom's code addresses none of them (Solo_ChampionMark's
// evidence in symbols.toml covers +0x1041..+0x10AB).
constexpr unsigned kBlockBytes = 0x10B0;
constexpr unsigned kChecksumAt = 0x70;         // u16: the sum of the block's bytes with this field 0
constexpr unsigned kRankedMarkAt = 0x1042;     // u8: 1 in a ranked run, else 0
constexpr unsigned kRankedFramesAt = 0x1043;   // u32, little-endian, not aligned: logic frames since New Game
constexpr unsigned kRankedTagAt = 0x1047;      // 8 bytes: HMAC-SHA256 of the block under the release's key, cut to 8
constexpr unsigned kRankedTagBytes = 8;

// The release's key. It is not in the repository: the release workflow writes
// ranked_key.inc (untracked) from a secret, as a list of byte values. A build
// without the file has no key and makes no ranked run, which is the point
// (draft 9d): a development build or a fork cannot write a ranked save.
constexpr unsigned char kRankedKey[] = {
#if __has_include("game/achievements/ranked_key.inc")
#include "game/achievements/ranked_key.inc"
#else
    0
#endif
};
#if __has_include("game/achievements/ranked_key.inc")
constexpr bool kRankedKeyPresent = sizeof kRankedKey >= 16;
#else
constexpr bool kRankedKeyPresent = false;
#endif

unsigned char* Block() { return Wide(unsigned char*, Img(save_menu::at::kGameBlock.v)); }

// The tag of a block: its bytes with the checksum and the tag's own bytes 0.
void RankedTag(const unsigned char* block, unsigned char tag[kRankedTagBytes]) {
    static unsigned char copy[kBlockBytes];
    std::memcpy(copy, block, kBlockBytes);
    copy[kChecksumAt] = copy[kChecksumAt + 1] = 0;
    std::memset(copy + kRankedTagAt, 0, kRankedTagBytes);
    unsigned char digest[32];
    bof3x::HmacSha256(kRankedKey, sizeof kRankedKey, copy, kBlockBytes, digest);
    std::memcpy(tag, digest, kRankedTagBytes);
}

// Whether there was a mark to clear.
bool RankedClear(const char* why) {
    unsigned char* block = Block();
    if (block[kRankedMarkAt] == 0) return false;
    block[kRankedMarkAt] = 0;
    Log("ranked      the run is not ranked from here: %s", why);
    return true;
}

// Whether the run in play is a ranked one: the session can keep one, and the
// save in play carries the mark. The leaderboards ask it. An unlock does not:
// it is Ranked unless the session was made Casual (SayCasual).
bool RankedNow() { return g_ranked && Block()[kRankedMarkAt] != 0; }

// Whether this call made the session Casual (false: it was, or Recomp
// Achievements is off).
bool SayCasual(const char* reason) {
    if (!g_on || g_casual_said) return false;
    g_casual_said = true;
    rl_ach_casual(reason);
    Log("achieve     this session's unlocks are Casual (%s)", reason);
    return true;
}

// The player is told when play stops being ranked (the owner, 2026-12-25), in
// one or two notices: a line is cut at one row (notice_draw.cpp MakeLine).
constexpr const char* kRunAtRisk = "If you save now, this run cannot go on the leaderboards.";
constexpr const char* kSessionCasual = "New unlocks are Casual until you start the game again.";
void RankedNotice(const char* words) {
    if (!g_on || Notice_Off() || !words) return;
    Notice n;
    n.kind = NoticeKind::Line;
    n.what = "ranked";
    n.source = "Recomp Achievements";
    n.title = words;
    Notice_Post(std::move(n));
}
// `run`: the run in play lost its mark. The file keeps its own until it is
// written again, so that is what the second notice says.
void RankedEndedNotice(const char* why, bool run) {
    RankedNotice(why);
    RankedNotice(run ? kRunAtRisk : kSessionCasual);
}

// The cheats (game/cheats.h) that change what play gives: any of them on
// makes the session's unlocks Casual (docs/achievements-draft.md 9c). Each by
// its getter, so a mod's behaviour that turns one on (DIV-0244, DIV-0245)
// counts as well.
const char* CheatOn() {
    if (Cheats_ExpMultiplier() != 1) return "BOF3X_EXP";
    if (Cheats_ZennyMultiplier() != 1) return "BOF3X_ZENNY";
    if (Cheats_PilferRollMask() == 0 || Cheats_StealRollMask() == 0) return "BOF3X_STEAL";
    if (Cheats_EnemyInfoShown()) return "BOF3X_ENEMY_INFO";
    if (Cheats_AnyMinigameNoFail()) return "BOF3X_NO_FAIL";
    if (Cheats_ZigOneHit()) return "BOF3X_ZIG";
    if (Cheats_TideNoLimit()) return "BOF3X_TIDE";
    if (Cheats_EngineNoStall()) return "BOF3X_ENGINE";
    if (Cheats_NoRandomBattles()) return "BOF3X_NO_BATTLES";
    if (Cheats_ItemsKept()) return "BOF3X_KEEP_ITEMS";
    if (Cheats_MastersTeachNow()) return "BOF3X_MASTERS";
    if (Cheats_HpKeptAsked()) return "BOF3X_KEEP_HP";
    if (Cheats_ApKept()) return "BOF3X_KEEP_AP";
    if (Cheats_AnyTriggerUsed()) return "a triggered cheat";
    if (Cheats_LearnAlways()) return "BOF3X_LEARN";
    if (Cheats_FaerieSpeed() != 1) return "BOF3X_FAERIE";
    return nullptr;
}

// What else keeps a run from being ranked (the owner's call of 2026-12-09,
// DIV-0255): the two extras that change play, and a mod that changes more
// than text. The launcher gives the game none of them under Ranked
// (ConfigApplyEnvironment). The blue skill name is asked where it is kept, as
// the options pages change it during play (DIV-0258). A mod's
// layer is mod-<id>, what no language owns and its table cells, or
// mod-<id>-<tag>, its text (docs/mods.md 10): a mod- layer that is no text
// layer (LayerLanguage) is more than text. Null, or what is on; `layer` holds
// the layer's name for the line.
const char* RankedHold(char layer[32]) {
    if (battle_actions::g_unlearned_blue) return "BOF3X_UNLEARNED_BLUE";
    char v[8];
    const std::uint32_t d = os::GetEnv("BOF3X_DESERT_FAERIE", v, sizeof v);
    if (d == 1 && v[0] == '1') return "BOF3X_DESERT_FAERIE";   // its own reader refuses what is not 0 or 1
    char list[16 * 24];   // dat_load.cpp kOptMax * kOptName, which refuses a longer list
    const std::uint32_t n = os::GetEnv("BOF3X_OPT", list, sizeof list);
    if (n == 0 || n >= sizeof list) return nullptr;
    for (const char* p = list; *p;) {
        const std::size_t len = std::strcspn(p, ",");
        if (len >= 4 && len < 32 && std::memcmp(p, "mod-", 4) == 0) {
            std::memcpy(layer, p, len);
            layer[len] = 0;
            if (!bof3x::LayerLanguage(layer)) return layer;
        }
        p += len;
        if (*p == ',') ++p;
    }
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

constexpr int kDemoChapter = 16;               // Cond_ByteFA in the attract demo (solo.h; Area_Enter skips it in play)
constexpr unsigned kScanEvery = 60;            // passes of the loop between two scans: about a second

enum class Test { BitSet, BitsAll, BitCount, ByteCount, ByteMin, Item, KeyItem, Building, Chapter, MastersDone };

struct Watch {
    std::string name;
    Test test;
    // BitSet: a the bit. BitsAll: a..b. BitCount: a bits. ByteCount: a bytes, stride b. Item: a the id (offset
    // the category's id list). KeyItem: a the id. Building: a the kind, b the row (255 any), value the level,
    // extra the count. MastersDone: masters a..b, by the game's own test. Chapter: value the chapter; never true in the scan, held by a load at that chapter or past it.
    unsigned offset, a, b, value, extra = 0;
    bool last = false;
};

std::vector<Watch> g_watch;
std::vector<std::string> g_events;   // the ACH_EVENT names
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
        case Test::Item: end = offset + 0x200 + 0x80; break;
        case Test::KeyItem: end = offset + 0x20; break;
        case Test::Building: end = offset + 8 * 8; break;
        case Test::Chapter: break;
        case Test::MastersDone: break;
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
#define ACH_ITEM(prefix, category, id) \
    AddWatch(Numbered(Numbered(#prefix, (category)).c_str(), (id)), Test::Item, 0x774 + 0x80 * (category), (id), 0, 0);
#define ACH_KEY_ITEM(prefix, id) AddWatch(Numbered(#prefix, (id)), Test::KeyItem, 0xB74, (id), 0, 0);
#define ACH_BUILDING(name, kind, row, level, count) \
    AddWatch(#name, Test::Building, 0xED0, (kind), (row), (level)); \
    g_watch.back().extra = (count);
#define ACH_CHAPTER_EACH(prefix, first, last) \
    for (unsigned n = (first); n <= (last); ++n) AddWatch(Numbered(#prefix, n), Test::Chapter, 0, 0, 0, n);
#define ACH_MASTER_DONE_EACH(prefix, first, last)     for (unsigned n = (first); n <= (last); ++n) AddWatch(Numbered(#prefix, n), Test::MastersDone, 0, n, n, 0);
#define ACH_MASTER_DONE_ALL(name, first, last) AddWatch(#name, Test::MastersDone, 0, (first), (last), 0);
#define ACH_EVENT(name) g_events.push_back(#name);
#include "game/achievements/events.inc"
#undef ACH_ITEM
#undef ACH_KEY_ITEM
#undef ACH_BUILDING
#undef ACH_CHAPTER_EACH
#undef ACH_EVENT
#undef ACH_MASTER_DONE_EACH
#undef ACH_MASTER_DONE_ALL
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
        case Test::Item:
            for (unsigned i = 0; i < 0x80; ++i)
                if (p[i] == w.a && p[0x200 + i] != 0) return true;
            return false;
        case Test::KeyItem:
            for (unsigned i = 0; i < 0x20; ++i)
                if (p[i] == w.a) return true;
            return false;
        case Test::Building: {
            unsigned count = 0;
            for (unsigned i = 0; i < 8; ++i) {
                const unsigned char* r = p + 8 * i;
                count += r[0] == w.a && (w.b == 255 || r[1] == w.b) && r[3] >= w.value;
            }
            return count >= w.extra;
        }
        case Test::Chapter: return false;
        case Test::MastersDone:
            // The masters window's mark (MasterWin_DrawList): the game's own
            // function over its own lists, so no list of skills is held here.
            for (unsigned n = w.a; n <= w.b; ++n)
                if (::MasterWin_Available(n) == 0) return false;
            return true;
    }
    Fatal("achievements: a watch with no test");
}

enum class Report { Live, Earlier, None };

void Scan(Report report) {
    const unsigned char* block = Block();
    unsigned earlier = 0;
    // The chapter the block holds: Save_BuildBlock copies Cond_ByteFA's dword to
    // +0, so a loaded block names its chapter there. 16 is the demo's.
    const unsigned chapter = block[0];
    for (Watch& w : g_watch) {
        if (w.test == Test::Chapter) {
            if (report == Report::Earlier && chapter != static_cast<unsigned>(kDemoChapter) && w.value <= chapter) {
                rl_ach_event_earlier(w.name.c_str());
                ++earlier;
            }
            continue;
        }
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

// ---- The "now playing" line (docs/achievements-recomp.md 3e; DIV-0262) --
//
// The line a player's profile shows while they play: the chapter
// (Cond_ByteFA, the number the chapter_<n> events carry; 0, a New Game's
// opening before chapter_1, is "Opening"), Ryu's level
// (CharacterRecords[0], leaderboard 2's value) and, in a ranked run, the mark
// (RankedNow). Our own words and numbers: no text of the game's. Looked at
// every kPresenceEvery scans, about every 5 seconds (the SDK's docs/SPEC.md:
// "at most about every 5 seconds"); the library sends a line only when it is
// not the last one sent, and sends it again to a new connection. Only for a
// game in play: from a New Game or a load on, never in the attract demo
// (chapter 16) or with Ryu's level 0.

constexpr unsigned kPresenceEvery = 5;   // scans (kScanEvery passes each) between two looks
unsigned g_presence_scans = 0;
bool g_in_play = false;        // a New Game or a load made the block in play the player's
std::string g_presence;        // the last line made, for the log

void Presence() {
    if (!g_in_play) return;
    const unsigned chapter = static_cast<unsigned char>(Cond_ByteFA);
    if (chapter == static_cast<unsigned>(kDemoChapter)) return;
    // Level 0 is no game in play: after the ending the records are cleared
    // (badEnding's run, 2026-12-14, made "Ryu level 0"). The last line stays.
    const unsigned level = CharacterRecords[0].level;
    if (level == 0) return;
    char part[16];
    if (chapter == 0) std::snprintf(part, sizeof part, "Opening");
    else std::snprintf(part, sizeof part, "Chapter %u", chapter);
    char line[64];
    std::snprintf(line, sizeof line, "%s - Ryu level %u%s", part, level, RankedNow() ? " - Ranked run" : "");
    rl_ach_presence(line);
    if (g_presence == line) return;
    g_presence = line;
    Log("achieve     now playing: %s", line);
}

// ---- RetroAchievements (docs/achievements-round.md stage C) ---------------
//
// The PlayStation set (RA game 11269) in casual mode, by the library's
// RetroAchievements part: it reads memory through RaView_Read, talks to
// retroachievements.org itself and keeps the player's sign-in as a token in
// the folder BOF3X_RA_DIR names. None of the port's own events or its Ranked option belong to it.

// A notice, as the notice queue takes it (docs/achievements-round.md stage D,
// step D-1; the draw step is D-2). The library's words are shown as they
// are; the lines with no words of the library's are ours, in Simplified
// Technical English. The picture is the last part of the library's address:
// the file's name in the badge cache (D4 item 6).
constexpr const char* kRetroSource = "RetroAchievements";
std::string g_retro_badges;   // the badge cache's folder (game/achievements/badges.h), set by StartRetro

Notice RetroMade(NoticeKind kind, const char* what, const rl_ra_notice_t* n, const char* title, const char* text) {
    Notice made;
    made.kind = kind;
    made.what = what;
    made.id = n->id;
    made.source = kRetroSource;
    made.title = title;
    made.text = text;
    made.points = n->points;
    // The picture: its file's name in the badge cache. A notice on show
    // wants its picture before the ones the set's list asked for.
    made.image = BadgeFileOf(n->image_url);
    if (!made.image.empty()) {
        made.image_dir = g_retro_badges;
        Badges_Want(n->image_url, true);
    }
    return made;
}

// Every badge of the set, in both forms, for the cache (badges.h). The list
// gives the form the player has now; the other one's address is made from it.
void RetroWantBadge(const rl_ra_achievement_t* a, void*) {
    Badges_Want(a->image_url);
    const std::string other = BadgeOtherForm(a->image_url);
    if (!other.empty()) Badges_Want(other.c_str());
}

void RetroQueue(const rl_ra_notice_t* n) {
    switch (n->kind) {
        case RL_RA_NOTICE_SIGNED_IN: {   // the text names the account
            Notice made = RetroMade(NoticeKind::Line, "signed-in", n, n->text, "");
            made.named = true;
            Notice_Post(std::move(made));
            return;
        }
        case RL_RA_NOTICE_SIGN_IN_FAILED: {   // the reason can name the account
            Notice made = RetroMade(NoticeKind::Line, "sign-in-failed", n, "The sign-in failed.", n->text);
            made.named = true;
            Notice_Post(std::move(made));
            return;
        }
        case RL_RA_NOTICE_SIGN_IN_AGAIN:
            Notice_Post(RetroMade(NoticeKind::Line, "sign-in-again", n, "Sign in again in the launcher.", ""));
            return;
        case RL_RA_NOTICE_GAME_READY:
            Notice_Post(RetroMade(NoticeKind::Line, "game-ready", n, n->title, n->text));
            rl_ra_list(RetroWantBadge, nullptr);   // the set is loaded: what the cache lacks is fetched during play
            return;
        case RL_RA_NOTICE_GAME_NOT_FOUND:
            Notice_Post(RetroMade(NoticeKind::Line, "no-set", n, "No achievements for this disc.", ""));
            return;
        case RL_RA_NOTICE_UNLOCK: Notice_Post(RetroMade(NoticeKind::Card, "unlock", n, n->title, n->text)); return;
        case RL_RA_NOTICE_COMPLETED: Notice_Post(RetroMade(NoticeKind::BigCard, "completed", n, n->title, n->text)); return;
        case RL_RA_NOTICE_PROGRESS: Notice_MarkShow(RetroMade(NoticeKind::Progress, "progress", n, n->title, n->text)); return;
        case RL_RA_NOTICE_PROGRESS_HIDE: Notice_MarkHide(NoticeKind::Progress, n->id); return;
        case RL_RA_NOTICE_CHALLENGE_SHOW:
            Notice_MarkShow(RetroMade(NoticeKind::Challenge, "challenge", n, n->title, n->text));
            return;
        case RL_RA_NOTICE_CHALLENGE_HIDE: Notice_MarkHide(NoticeKind::Challenge, n->id); return;
        case RL_RA_NOTICE_SERVER_ERROR:
            Notice_Post(RetroMade(NoticeKind::Line, "server-error", n, "The server refused a request.", n->text));
            return;
        case RL_RA_NOTICE_DISCONNECTED:
            Notice_Post(RetroMade(NoticeKind::Line, "offline", n, "Offline. Unlocks are kept and sent later.", ""));
            return;
        case RL_RA_NOTICE_RECONNECTED:
            Notice_Post(RetroMade(NoticeKind::Line, "online", n, "Online again. The kept unlocks were sent.", ""));
            return;
    }
    Fatal("retro: the library sent a notice of a kind this build does not know (%d)", n->kind);
}

// A notice: to the queue, and to the log in the library's own terms. The
// sign-in notices' text names the account, so only their kind is logged.
void RetroNotice(const rl_ra_notice_t* n, void*) {
    if (!Notice_Off()) RetroQueue(n);   // BOF3X_NOTICES=off: the log alone, and no badge is fetched
    switch (n->kind) {
        case RL_RA_NOTICE_SIGNED_IN: Log("retro       signed in"); return;
        case RL_RA_NOTICE_SIGN_IN_FAILED: Log("retro       the sign-in failed"); return;
        case RL_RA_NOTICE_SIGN_IN_AGAIN: Log("retro       the kept sign-in no longer works: sign in again"); return;
        case RL_RA_NOTICE_GAME_READY: Log("retro       the set is on: %s - %s", n->title, n->text); return;
        case RL_RA_NOTICE_GAME_NOT_FOUND: Log("retro       RetroAchievements does not know this disc: no set this session"); return;
        case RL_RA_NOTICE_UNLOCK: Log("retro       unlock %u: %s (%u points)", n->id, n->title, n->points); return;
        case RL_RA_NOTICE_COMPLETED: Log("retro       the set is complete: %s", n->title); return;
        case RL_RA_NOTICE_PROGRESS: Log("retro       progress %u: %s %s", n->id, n->title, n->text); return;
        case RL_RA_NOTICE_PROGRESS_HIDE: return;
        case RL_RA_NOTICE_CHALLENGE_SHOW: Log("retro       challenge %u under way: %s", n->id, n->title); return;
        case RL_RA_NOTICE_CHALLENGE_HIDE: Log("retro       challenge %u over", n->id); return;
        case RL_RA_NOTICE_SERVER_ERROR: Log("retro       the server refused a request: %s", n->text); return;
        case RL_RA_NOTICE_DISCONNECTED: Log("retro       offline: unlocks are kept and sent later"); return;
        case RL_RA_NOTICE_RECONNECTED: Log("retro       online again: what waited was sent"); return;
    }
    Fatal("retro: the library sent a notice of a kind this build does not know (%d)", n->kind);
}

// rcheevos' own lines. The one this build needs is the warning that an
// achievement was turned off for an address the view does not answer; the
// rest can name the account, so they stay out of the log.
void RetroLibraryLine(const char* line, void*) {
    if (std::strstr(line, "Invalid address") != nullptr) Log("retro       %s", line);
}

// The folder for retroachievements.json: the account's name and a token,
// never the password. The launcher names it (the home, not the game folder, which
// RecompLauncher's cloud copies); the game does not know the home.
std::string RetroDir(const char* asked_by) {
    static wchar_t dir[1024];   // static: not a large frame (tools/frame_census.py); one start, one thread
    const std::uint32_t n = os::GetEnvW(L"BOF3X_RA_DIR", dir, 1024);
    if (n == 0 || n >= 1024) Fatal("%s needs BOF3X_RA_DIR: the folder that keeps the sign-in", asked_by);
    return os::Utf8OfWide(std::wstring(dir, n));
}

// `asked_by`: the setting as it was given, for the messages. Starts the library
// itself (rl_ach_init, which takes the console and the memory reader once for
// both services) and returns its answer: whether RecompLauncher is connected.
int StartRetro(const char* asked_by) {
    if (!rl_ra_available()) Fatal("%s: this build has no RetroAchievements client", asked_by);
    // The player's own US PlayStation disc: RetroAchievements names the game
    // by a hash of its boot file. BOF3X_RA_HASH is that hash, which setup
    // worked out from the player's disc (tools/ra_hash.py, the cache
    // manifest's [retroachievements]); BOF3X_RA_DISC is the disc itself (a
    // .cue, or a single .bin), from which the library works it out. No hash
    // from anywhere else (feasibility doc 7, the owner's call 3).
    char hash[40];
    const std::uint32_t hn = os::GetEnv("BOF3X_RA_HASH", hash, sizeof hash);
    static wchar_t disc[1024];   // static: not a large frame (tools/frame_census.py); one start, one thread
    const std::uint32_t dn = hn ? 0 : os::GetEnvW(L"BOF3X_RA_DISC", disc, 1024);
    if (hn) {
        bool hex = hn == 32;
        for (std::uint32_t i = 0; hex && i < hn; ++i) hex = (hash[i] >= '0' && hash[i] <= '9') || (hash[i] >= 'a' && hash[i] <= 'f');
        if (!hex) Fatal("BOF3X_RA_HASH is not 32 lower-case hex digits");
    } else if (dn == 0 || dn >= 1024) {
        Fatal("%s needs BOF3X_RA_HASH (the hash of the USA PlayStation disc, from "
              "setup) or BOF3X_RA_DISC (the path of that disc's image)", asked_by);
    }
    const std::string dir = RetroDir(asked_by);
    RaView_Check();
    const int connected = rl_ach_init("psx", RaView_Read, nullptr);
    rl_ra_set_data_dir(dir.c_str());
    rl_ra_on_notice(RetroNotice, nullptr);
    rl_ra_on_log(RetroLibraryLine, nullptr);
    if (!rl_ra_enable("bof3x", BOF3X_VERSION_STR))
        Fatal("retro: the library refused to start as bof3x %s", BOF3X_VERSION_STR);
    if (hn)
        rl_ra_load_game_hash(hash);
    else
        rl_ra_load_game_file(os::Utf8OfWide(std::wstring(disc, dn)).c_str());
    g_retro_badges = Badges_Folder(dir);
    Badges_Start(dir, rl_ra_user_agent());
    g_ra = true;
    Log("achieve     RetroAchievements: on, casual mode (%s, %s)", asked_by, rl_ra_user_agent());
    // Cheats do not stop the checks (the owner, 2026-12-09): this client is
    // casual mode only, where RetroAchievements has no rule against them, so
    // rl_ra_hold is not called. A hardcore mode, if RetroAchievements allows
    // one here, brings its own rules for what must be off.
    if (const char* cheat = CheatOn()) Log("retro       %s is on: achievements are checked as usual (casual mode)", cheat);
    return connected;
}

// ---- The account mode (docs/achievements-round.md C1a item 8) -------------
//
// The launcher's sign-in boxes run bof3x in this mode: no game, no window.
// The library's calls stay in the game's program, and the launcher only
// starts it and reads one line back.

int g_account_notice = 0;        // the last sign-in notice's kind
std::string g_account_text;      // its text (a failure's reason, in the library's words)

void AccountNotice(const rl_ra_notice_t* n, void*) {
    if (n->kind != RL_RA_NOTICE_SIGNED_IN && n->kind != RL_RA_NOTICE_SIGN_IN_FAILED && n->kind != RL_RA_NOTICE_SIGN_IN_AGAIN) return;
    g_account_notice = n->kind;
    g_account_text = n->text;
}

std::uint32_t NoMemory(std::uint32_t, std::uint8_t*, std::uint32_t, void*) { return 0; }

// The longest wait on RetroAchievements in the account run, for the kept
// token's check and for a sign-in's answer (the owner's call, 2026-12-11:
// 15 seconds). The run ends by itself, so the launcher's page has no stop.
constexpr int kAccountWaitS = 15;

// Runs the library's idle call until `done` or `seconds` pass. Whether done.
template <class Done>
bool AccountWait(int seconds, Done done) {
    for (int i = 0; i < seconds * 20; ++i) {
        rl_ra_idle();
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

// One line of standard input, its line end taken off. False at the input's end.
bool AccountLine(std::string* line) {
    char text[512];
    if (std::fgets(text, sizeof text, stdin) == nullptr) return false;
    std::size_t n = std::strlen(text);
    while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r')) --n;
    line->assign(text, n);
    for (std::size_t i = 0; i < sizeof text; ++i) static_cast<volatile char*>(text)[i] = 0;   // a password does not stay on the stack
    return true;
}

void AccountSay(const char* word, const std::string& text) {
    std::printf("%s%s%s\n", word, text.empty() ? "" : " ", text.c_str());
    std::fflush(stdout);
}

}  // namespace

int Achievements_Account() {
    char mode[16];
    const std::uint32_t n = os::GetEnv("BOF3X_RA_ACCOUNT", mode, sizeof mode);
    if (n == 0) return -1;
    const std::string what(mode, n < sizeof mode ? n : 0);
    if (what != "status" && what != "signin" && what != "signout")
        Fatal("BOF3X_RA_ACCOUNT must be status, signin or signout");
    if (!rl_ra_available()) Fatal("BOF3X_RA_ACCOUNT: this build has no RetroAchievements client");
    const std::string dir = RetroDir("BOF3X_RA_ACCOUNT");
    rl_ach_init("psx", NoMemory, nullptr);
    rl_ra_set_data_dir(dir.c_str());
    rl_ra_on_notice(AccountNotice, nullptr);
    if (!rl_ra_enable("bof3x", BOF3X_VERSION_STR)) Fatal("retro: the library refused to start as bof3x %s", BOF3X_VERSION_STR);
    Log("retro       account mode: %s", what.c_str());
    // A kept sign-in is tried first (the library does it at rl_ra_enable).
    const bool settled = AccountWait(kAccountWaitS, [] { return rl_ra_status() != RL_RA_SIGNING_IN; });
    int code = 0;
    if (what == "signout") {
        rl_ra_logout();
        Badges_Delete(dir);   // the pictures go with the token (D4 item 7)
        AccountSay("signed-out", "");
    } else if (what == "signin") {
        std::string user, password;
        if (!AccountLine(&user) || !AccountLine(&password) || user.empty() || password.empty())
            Fatal("BOF3X_RA_ACCOUNT=signin reads the user name and the password as two lines of standard input");
        g_account_notice = 0;
        rl_ra_login(user.c_str(), password.c_str());
        for (char& c : password) static_cast<volatile char&>(c) = 0;
        const bool answered = AccountWait(kAccountWaitS, [] { return g_account_notice != 0; });
        if (answered && g_account_notice == RL_RA_NOTICE_SIGNED_IN) {
            Badges_MakeFolder(dir);   // empty: the game fills it during play (badges.h)
            AccountSay("signed-in", rl_ra_user());
        } else {
            AccountSay("failed", answered ? g_account_text : std::string("RetroAchievements did not answer."));
            code = 2;
        }
    } else if (!settled) {
        AccountSay("failed", "RetroAchievements did not answer.");
        code = 2;
    } else if (g_account_notice == RL_RA_NOTICE_SIGN_IN_AGAIN) {
        AccountSay("signed-out", "expired");   // the kept sign-in no longer works
    } else if (rl_ra_status() == RL_RA_SIGNED_IN || rl_ra_status() == RL_RA_ACTIVE || rl_ra_status() == RL_RA_LOADING) {
        AccountSay("signed-in", rl_ra_user());
    } else if (g_account_notice == RL_RA_NOTICE_SIGN_IN_FAILED) {
        // A kept sign-in that could not be checked (no connection): the token stays.
        AccountSay("failed", g_account_text);
        code = 2;
    } else {
        AccountSay("signed-out", "");
    }
    Log("retro       account mode: done, code %d", code);
    rl_ach_shutdown();
    return code;
}

namespace {

// Whether this session can make and keep ranked runs. It does not ask for
// Recomp Achievements or for the launcher's box (the owner, 2026-12-25): a
// run is ranked until something ends it, and play with the achievements off
// or outside RecompLauncher does not.
void RankedStart() {
    char layer[32];
    const char* const cheat = CheatOn();
    const char* const on = cheat ? cheat : RankedHold(layer);
    g_ranked = kRankedKeyPresent && !on;
    if (g_ranked) Log("ranked      a New Game starts a ranked run");
    else if (!kRankedKeyPresent) Log("ranked      no ranked run: this build has no ranked key");
    else Log("ranked      no ranked run: %s is on%s", on, on == layer ? " (a mod that changes more than text)" : "");
}

}  // namespace

void Achievements_Start() {
    if (g_started) Fatal("Achievements_Start ran twice");
    g_started = true;
    RankedStart();
    char text[32];
    const std::uint32_t n = os::GetEnv("BOF3X_ACHIEVEMENTS", text, sizeof text);
    if (n == 0 || (n < sizeof text && std::strcmp(text, "none") == 0)) return;
    // both: two sets, each with its own rules and its own pop-up, in one
    // library, which starts once and takes one frame call for the two (the
    // owner, 2026-12-22; docs/achievements-round.md section 7).
    const bool both = n < sizeof text && std::strcmp(text, "both") == 0;
    const bool retro = both || (n < sizeof text && std::strcmp(text, "retroachievements") == 0);
    const bool recomp = both || (n < sizeof text && std::strcmp(text, "recomp") == 0);
    if (!retro && !recomp) Fatal("BOF3X_ACHIEVEMENTS must be none, retroachievements, recomp or both");
    const std::string asked_by = std::string("BOF3X_ACHIEVEMENTS=") + text;
    if (recomp) rl_ach_set_info(kCatalogId, BOF3X_VERSION_STR);   // before the library's start: its first line carries them
    const int connected = retro ? StartRetro(asked_by.c_str()) : rl_ach_init("", nullptr, nullptr);
    if (!recomp) return;
    BuildWatches();
    g_on = true;
    Log("achieve     Recomp Achievements: %s (%s, %s %s)",
        connected ? "connected to RecompLauncher" : "not connected (no RecompLauncher session; RL_ACH_TEST is its test mode)",
        asked_by.c_str(), kCatalogId, BOF3X_VERSION_STR);
    const char* cheat = CheatOn();
    char layer[32];
    const char* hold = RankedHold(layer);
    if (cheat || hold) {
        Log("achieve     %s is on", cheat ? cheat : hold);
        SayCasual(cheat ? "cheats" : hold == layer ? "mods" : "extras");
    }
    // The launcher's box (ranked=1, BOF3X_RANKED=1): a lock on what would end
    // ranked play. The launcher sends no cheat with it; with one on all the
    // same (an environment set by hand) there is nothing left to protect.
    char ranked[8];
    const std::uint32_t rn = os::GetEnv("BOF3X_RANKED", ranked, sizeof ranked);
    if (rn != 0 && !(rn == 1 && (ranked[0] == '0' || ranked[0] == '1'))) Fatal("BOF3X_RANKED must be 0 or 1");
    if (rn == 1 && ranked[0] == '1') {
        g_locked = !cheat && !hold;
        Log("ranked      BOF3X_RANKED=1: %s", g_locked ? "cheats, extras that change play and quickloads are locked"
                                                       : "nothing is locked - something that ends ranked play is on");
    }
}

// DIV-0258 (src/game/config_pages.h): true while the launcher's box locks
// what would end ranked play. The options pages then change no cheat and no
// extra that RankedHold names, a triggered cheat does nothing, and a
// quickload is refused.
bool Achievements_RankedLocked() { return g_locked; }

// DIV-0258: a cheat, or the blue skill name, changed during play. With one
// on, the run in play is not ranked from now, no ranked run starts in this
// session, and its unlocks are Casual to its end (SayCasual says it once), as
// when the session starts with one on.
void Achievements_CheatChanged() {
    if (!g_started) return;   // not our WinMain: no session to end
    if (g_locked) Fatal("achievements: a cheat changed while ranked play is protected");
    char layer[32];
    const char* const cheat = CheatOn();
    const char* const on = cheat ? cheat : RankedHold(layer);
    if (!on) return;
    g_ranked = false;
    const bool run = RankedClear(on);
    const bool session = SayCasual(cheat ? "cheats" : "extras");
    if (run || session) {
        Log("ranked      %s is on (changed during play)", on);
        RankedEndedNotice(cheat ? "Ranked play ended: a cheat is on." : "Ranked play ended: Blue Skill is on.", run);
    }
}

void Achievements_NewGame() {
    if (!g_started) return;
    unsigned char* block = Block();
    block[kRankedMarkAt] = g_ranked ? 1 : 0;
    std::memset(block + kRankedFramesAt, 0, 4);
    std::memset(block + kRankedTagAt, 0, kRankedTagBytes);
    g_in_play = true;   // the "now playing" line from here
    if (g_ranked) Log("ranked      New Game: a ranked run starts");
}

void Achievements_SaveBuilt(unsigned char* staging) {
    if (!g_started || staging[kRankedMarkAt] == 0) return;
    if (!g_ranked) Fatal("ranked: a save holds the ranked mark in a session that keeps none (a load or a cheat should have cleared it)");
    RankedTag(staging, staging + kRankedTagAt);
    unsigned sum = 0;
    staging[kChecksumAt] = staging[kChecksumAt + 1] = 0;
    for (unsigned i = 0; i < kBlockBytes; ++i) sum += staging[i];
    staging[kChecksumAt] = static_cast<unsigned char>(sum);
    staging[kChecksumAt + 1] = static_cast<unsigned char>(sum >> 8);
    Log("ranked      a ranked save: tagged");
}

void Achievements_SaveHalfBuilt(unsigned char* half) {
    if (!g_started || half[kRankedMarkAt] == 0) return;
    // A quicksave's save half loads like a quicksave: never ranked. The mark
    // leaves the copy; the checksum is the sum of the bytes, so it falls by it.
    const unsigned sum = (half[kChecksumAt] | half[kChecksumAt + 1] << 8) - half[kRankedMarkAt];
    half[kRankedMarkAt] = 0;
    half[kChecksumAt] = static_cast<unsigned char>(sum);
    half[kChecksumAt + 1] = static_cast<unsigned char>(sum >> 8);
}

void Achievements_Frame() {
    if (g_started) {
        // The ranked run's clock: one a logic frame, in menus, movies and
        // loads alike, while the block in play carries the mark (draft 9a).
        unsigned char* block = Block();
        if (block[kRankedMarkAt] != 0) {
            std::uint32_t frames;
            std::memcpy(&frames, block + kRankedFramesAt, 4);
            if (frames != 0xFFFFFFFFu) ++frames;
            std::memcpy(block + kRankedFramesAt, &frames, 4);
        }
    }
    if (g_on || g_ra) rl_ach_frame();   // once a pass: the one call runs both services
    if (g_ra) Badges_Frame();           // an answer taken, the next badge asked for; never a wait
    if (!g_on) return;
    if (++g_pass < kScanEvery) return;
    g_pass = 0;
    Scan(Cond_ByteFA == kDemoChapter ? Report::None : Report::Live);
    if (++g_presence_scans < kPresenceEvery) return;
    g_presence_scans = 0;
    Presence();
}

void Achievements_SaveLoaded() {
    if (g_started && Block()[kRankedMarkAt] != 0) {
        // A save with the mark stays ranked only when this session can keep a
        // ranked run and its tag is right (draft 9c answer 1, 9d). Otherwise
        // it is played with no mark, and so is every save written from it.
        unsigned char tag[kRankedTagBytes];
        if (!g_ranked) {
            RankedClear("a ranked save was loaded in a session that keeps none");
            RankedEndedNotice("The ranked run of this saved game is off.", true);
        } else if (RankedTag(Block(), tag), std::memcmp(tag, Block() + kRankedTagAt, kRankedTagBytes) != 0) {
            RankedClear("the loaded save's ranked tag does not match its contents");
            RankedNotice("This saved game was changed. Its run is not ranked.");
        } else {
            Log("ranked      a ranked save loaded: the tag matches");
        }
    }
    if (!g_on) return;
    g_in_play = true;   // the "now playing" line from here
    rl_ach_save_loaded();
    Log("achieve     save loaded");
    Scan(Report::Earlier);
}

void Achievements_Quickloaded() {
    const bool run = g_started && RankedClear("a quickload");   // draft 9c answer 2
    g_fight27_helped = true;   // the mark is not in a snapshot: a fight 27 loaded into is not vouched for
    // A quicksave holds none of the rules' progress yet (achievements-round.md
    // C1 item 10): the library's call for a state saved without it starts
    // every half-done rule again.
    if (g_ra) rl_ra_state_load(nullptr, 0);
    if (!g_on) return;
    g_in_play = true;   // the "now playing" line from here
    const bool session = SayCasual("save_state");
    if (run || session) RankedEndedNotice("Ranked play ended: a quickload.", run);
    rl_ach_save_loaded();
    Scan(Report::Earlier);
}

void Achievements_ChapterStarts(unsigned chapter) {
    if (!g_on || chapter == static_cast<unsigned>(kDemoChapter)) return;
    const std::string name = Numbered("chapter", chapter);
    for (const Watch& w : g_watch)
        if (w.test == Test::Chapter && w.name == name) {
            Event(name.c_str());
            return;
        }
    Fatal("achievements: chapter %u starts, and events.inc has no name for it", chapter);
}

void Achievements_Event(const char* name) {
    if (!g_started) return;   // not our WinMain: a self-test or Capcom's loop runs the caller
    bool known = false;
    for (const std::string& e : g_events) known = known || e == name;
    if (g_on && !known) Fatal("achievements: the event %s is not an ACH_EVENT line of events.inc", name);
    if (g_on) Event(name);
}

namespace {

// The leaderboards (docs/achievements-draft.md 9a): the ids are list.json's
// `leaderboards` rows. Reported once, when fight 55 (Myria) is won in a
// ranked run; outside a ranked run nothing is sent, not a Casual value.
constexpr unsigned kMyriaFight = 55;
constexpr std::uint32_t kBoardClearTime = 1;      // the run's logic frames, as 60ths of a second (a logic frame is 1/30 s)
constexpr std::uint32_t kBoardRyuLevel = 2;       // CharacterRecords[0].level
constexpr std::uint32_t kBoardBattles = 3;        // the save's battle count, +0x754
constexpr std::uint32_t kBoardMyriaRounds = 4;    // battle_phases::at::kTurnCounter, 1 in the first round
constexpr unsigned kBattleCountAt = 0x754;

// Draft 2's "Surprisingly Tough": event fight 22 reaches its tenth round.
constexpr unsigned kGarrArenaFight = 22;
constexpr unsigned kGarrRounds = 10;

std::int32_t BoardValue(std::uint64_t v) { return v > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<std::int32_t>(v); }

void Board(std::uint32_t id, std::int32_t value, const char* what) {
    rl_ach_lboard(id, value);
    Log("achieve     leaderboard %u (%s): %d", id, what, value);
}

void ReportBoards() {
    const unsigned char* block = Block();
    std::uint32_t frames, battles, rounds;
    std::memcpy(&frames, block + kRankedFramesAt, 4);
    std::memcpy(&battles, block + kBattleCountAt, 4);
    std::memcpy(&rounds, Wide(const unsigned char*, Img(battle_phases::at::kTurnCounter.v)), 4);
    Board(kBoardClearTime, BoardValue(std::uint64_t{frames} * 2), "the clear's time, 60ths of a second");
    Board(kBoardRyuLevel, CharacterRecords[0].level, "Ryu's level");
    Board(kBoardBattles, BoardValue(battles), "battles");
    Board(kBoardMyriaRounds, BoardValue(rounds), "rounds against Myria");
}

}  // namespace

void Achievements_Fight27(Fight27 what) {
    switch (what) {
        case Fight27::Starts: g_fight27_helped = false; return;
        case Fight27::MemberActed:
            if (!g_fight27_helped && g_on) Log("achieve     fight 27: a party member acted, so fight_27_no_help is lost");
            g_fight27_helped = true;
            return;
        case Fight27::Enemy1Fell:
            if (!g_fight27_helped) Achievements_Event("fight_27_no_help");
            return;
    }
    Fatal("Achievements_Fight27: no such step");
}

void Achievements_RoundCounted(unsigned round) {
    if (!g_on || EventBattle_Id != kGarrArenaFight || round != kGarrRounds) return;
    Event("fight_22_round_10");
}

void Achievements_BattleOver(unsigned event_id, unsigned end_flags) {
    if (!g_on || event_id == 0 || !(end_flags & 2)) return;
    if (event_id == kMyriaFight && RankedNow()) ReportBoards();
    char name[24];
    std::snprintf(name, sizeof name, "fight_won_%u", event_id);
    Event(name);
}

}  // namespace bof3
