// Game Options, Achievements (IDEAS I76; docs/retroachievements-feasibility.md
// 7, the owner's call 1 of 2026-12-07): one setting, achievements=, on three
// boxes since 2026-12-22 (the owner; radio buttons before): RetroAchievements'
// PlayStation set (casual mode, the player's RetroAchievements account) and
// Recomp Achievements (RecompLauncher, this project's own list), either or
// both, and "No achievements" above them, which greys the two and shows them
// clear. Their ticks come back when it is cleared before Back. With no box
// ticked the setting is none too. No Win32 page came before it.
//
// A box is grey, with the reason under it, when ConfigAchievementsState
// says it cannot be used: the release has no client for it yet
// (kAchievementsClients), the install has no US PlayStation disc among its
// sources (RetroAchievements), or RecompLauncher did not start the launcher
// (Recomp Achievements). The state is made again when Pages::stamp moves,
// from the cache the Data page's box names now (PagesCacheRoot). A grey
// box that achievements= names stays ticked and is written back as read; the
// player can still tick "No achievements".
//
// The owner's calls of 2026-12-09: the page opens on the setting in use
// (ConfigAchievementsEffective: with no achievements= line, Recomp
// Achievements under RecompLauncher), and Apply makes a choice of it only when
// the player moved the choice - an untouched page leaves "not chosen" as it
// is. Under Recomp Achievements, the Protect ranked play box (ranked=; the
// Ranked run box until 2026-12-25): grey unless Recomp Achievements is ticked
// on the page and can be used. Ticked and usable, it sets Pages::ranked_on,
// and the Cheats pages, two of the Extras and the mods that change more than
// text are grey. A new game is ranked with it off too, until one is used.
//
// The RetroAchievements sign-in (docs/achievements-round.md C1a item 8): a
// user name box, a password box and Sign in, or "Signed in as" and Sign out.
// The launcher makes no call of the achievements library. It starts the game
// program in its account mode (BOF3X_RA_ACCOUNT, Achievements_Account: no
// game, no window), gives the name and the password on the program's
// standard input alone, and reads one line back. The password is never
// written to a file, an argument or a variable, and the box is cleared when
// the sign-in starts. The sign-in is kept as a token in the home
// (retroachievements.json), which the game reads at its start.
#include "launcher/ui/pages.h"

#include <string>
#include <vector>

#include "common/cache_manifest.h"
#include "common/home.h"
#include "common/notice_place.h"
#include "launcher/page_state.h"
#include "launcher/start.h"
#include "launcher/ui/tool_run.h"
#include "launcher/ui/ui.h"
#include "os/env.h"

namespace bof3x::ui {

namespace {

const char kRankedWhy[] = "Ranked play needs Recomp Achievements.";
const char kNoticesWhy[] = "Only the achievements show notices.";
const char kNoneWhy[] = "No achievements is on. Clear that box first.";
// kNoticePlaceWords' order.
const std::vector<std::string> kNoticeItems = {"Bottom left", "Bottom right", "Top left", "Top right", "Off"};

struct Boxes {
    bool none = true, retro = false, recomp = false;
    Achievements opened = Achievements::kNone;   // the setting in use when the page opened
    // What the boxes say: "No achievements" turns off the two under it.
    bool RetroOn() const { return !none && retro; }
    bool RecompOn() const { return !none && recomp; }
    bool ranked = false;
    int notices = 0;   // NoticePlace's order
    AchievementsState state;
    std::string retro_why, recomp_why;
    unsigned stamp = 0;
};
Boxes g_boxes;

// The RetroAchievements account, as the game program's account mode says it.
struct Account {
    enum class State { kUnknown, kSignedOut, kSignedIn };
    State state = State::kUnknown;
    bool asked = false;             // the status was asked for since the page opened
    std::string mode;               // the run under way: status, signin or signout
    std::string name;               // the account's name, when signed in
    std::string user, password;     // the boxes
    std::string said;               // the line under the boxes
    std::string disc_why;           // why the game cannot read the disc, or empty
};
Account g_account;
ToolRun g_account_run;

std::wstring GameProgram() {
#if defined(_WIN32)
    return StartOwnDirectory() + StartSep(L"\\bof3x.exe");
#else
    return StartOwnDirectory() + StartSep(L"\\bof3x");
#endif
}

// Starts the game program in its account mode. `input`: its standard input.
void AccountStart(const char* mode, const std::string& input) {
    Account& a = g_account;
    const std::wstring program = GameProgram();
    if (!StartFileExists(program)) {
        a.said = "The launcher cannot find the game program.";
        return;
    }
    // RL_SESSION and BOF3X_ACHIEVEMENTS removed: the account mode is not a
    // game, and RecompLauncher's channel has no part in it.
    const ToolEnv env = {{L"BOF3X_LAUNCHER", L"1"},
                         {L"BOF3X_RA_ACCOUNT", std::wstring(mode, mode + std::char_traits<char>::length(mode))},
                         {L"BOF3X_RA_DIR", HomeDir()},
                         {L"RL_SESSION", L""},
                         {L"BOF3X_ACHIEVEMENTS", L""}};
    std::wstring error;
    if (!g_account_run.StartProgram(program, {}, StartOwnDirectory(), env, input, &error)) {
        a.said = "The launcher cannot start the game program.";
        return;
    }
    a.mode = mode;
    a.said = a.mode == "signin" ? "Asking RetroAchievements for a token..." : a.mode == "signout" ? "Deleting the token..." : "";
}

// The run's one line: "signed-in <name>", "signed-out", "signed-out expired"
// or "failed <why>" (achievements.h).
void AccountLine(const std::string& line) {
    Account& a = g_account;
    if (line.compare(0, 10, "signed-in ") == 0) {
        a.state = Account::State::kSignedIn;
        a.name = line.substr(10);
        a.said.clear();
    } else if (line.compare(0, 10, "signed-out") == 0) {
        a.state = Account::State::kSignedOut;
        a.name.clear();
        a.said = line == "signed-out expired" ? "Your sign-in is too old. Sign in again." : "";
    } else if (line.compare(0, 7, "failed ") == 0) {
        // A sign-in that failed leaves the account signed out. A status that
        // failed (no connection) leaves what is kept as it is: not known.
        if (a.mode == "signin") a.state = Account::State::kSignedOut;
        a.said = line.substr(7);
    }
}

void AccountPoll() {
    Account& a = g_account;
    std::string line;
    while (g_account_run.NextLine(&line)) AccountLine(line);
    std::uint32_t code = 0;
    if (!a.mode.empty() && g_account_run.Ended(&code)) {
        // A code that is not the mode's own (0, or 2 with its "failed" line): the program stopped.
        if (code != 0 && code != 2) a.said = "The game program stopped before it gave an answer.";
        a.mode.clear();
    }
}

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

// Whether the Ranked box can be used: Recomp Achievements is ticked on the
// page and can be used.
bool RankedEnabled(const Boxes& b, bool recomp_enabled) {
    return recomp_enabled && b.RecompOn();
}

// A service's box: grey with the service's own reason, or because "No
// achievements" is ticked, which shows the box clear and keeps its tick.
void ServiceBox(const char* label, bool* on, bool none, bool enabled, const std::string& why) {
    bool clear = false;
    if (!enabled) Grey(why.c_str());
    else if (none) Grey(kNoneWhy);
    Check(label, none ? &clear : on);
}

// Zero a string's characters through volatile so the compiler does not
// eliminate the scrub as a dead store before clear() or return.
void ScrubString(std::string& s) {
    volatile char* p = s.data();
    for (std::size_t i = 0; i < s.size(); ++i) p[i] = 0;
    s.clear();
}

}  // namespace

void AchievementsOpen(Pages& p) {
    g_boxes = Boxes{};
    g_account_run.Stop();
    g_account = Account{};
    p.retro_open = false;
    const bool session = RecompSession();
    g_boxes.opened = ConfigAchievementsEffective(*p.cfg, session);
    g_boxes.none = g_boxes.opened == Achievements::kNone;
    g_boxes.retro = AchievementsHaveRetro(g_boxes.opened);
    g_boxes.recomp = AchievementsHaveRecomp(g_boxes.opened);
    g_boxes.ranked = p.cfg->ranked;
    g_boxes.notices = static_cast<int>(p.cfg->notices);
    // Recomp Achievements' state does not follow the sources: no manifest is read here.
    p.ranked_on = g_boxes.ranked && RankedEnabled(g_boxes, ConfigAchievementsState({}, session).recomp_enabled);
}

void AchievementsApply(Pages& p) {
    const Achievements now = AchievementsOf(g_boxes.RetroOn(), g_boxes.RecompOn());
    if (now != g_boxes.opened) {
        p.cfg->achievements = now;
        p.cfg->achievements_chosen = true;
    }
    p.cfg->ranked = g_boxes.ranked;
    p.cfg->notices = static_cast<NoticePlace>(g_boxes.notices);
}

void AchievementsPage(Pages& p) {
    Boxes& b = g_boxes;
    AchievementsRefresh(p);
    const AchievementsState& s = b.state;

    GroupBegin("Achievements", 0, 0, Dx(286), Dy(176));
    Place(Dx(7), Dy(12));
    Check("No achievements##none", &b.none);

    Place(Dx(7), Dy(26));
    ServiceBox("RetroAchievements##retro", &b.retro, b.none, s.retro_enabled, b.retro_why);
    Place(Dx(19), Dy(38));
    Size(Dx(262));
    if (!s.retro_enabled || b.none) Grey(s.retro_enabled ? kNoneWhy : b.retro_why.c_str());
    Label("Uses the achievements of the PlayStation version. Unlocks are in casual mode only.");

    // The account (the file's head). The status is asked for once, when the
    // page first shows the choice as usable.
    Account& a = g_account;
    AccountPoll();
    if (s.retro_enabled && !a.asked) {
        a.asked = true;
        std::wstring disc_why;
        ConfigRetroHash(*p.cfg, &disc_why);
        a.disc_why = PagesText(disc_why);
        AccountStart("status", std::string());
    }
    // One line of the account and the button to its own window (the owner,
    // 2026-12-09: as SatPixie's Options...).
    Place(Dx(19), Dy(53));
    Size(Dx(200));
    if (!s.retro_enabled) Grey(b.retro_why.c_str());
    Label(a.state == Account::State::kSignedIn ? ("Signed in as " + a.name + ".").c_str()
          : a.state == Account::State::kSignedOut ? "Not signed in."
          : !a.mode.empty() ? "Checking the account..." : "");
    Place(Dx(226), Dy(51));
    Size(Dx(54), Dy(12));
    if (!s.retro_enabled) Grey(b.retro_why.c_str());
    if (Button("Configure...##ra") && s.retro_enabled) p.retro_open = true;
    Place(Dx(19), Dy(66));
    Size(Dx(262));
    Label(a.disc_why.c_str());

    Place(Dx(7), Dy(84));
    ServiceBox("Recomp Achievements##recomp", &b.recomp, b.none, s.recomp_enabled, b.recomp_why);
    Place(Dx(19), Dy(96));
    Size(Dx(262));
    if (!s.recomp_enabled || b.none) Grey(s.recomp_enabled ? kNoneWhy : b.recomp_why.c_str());
    Label("Uses the achievements of this version of the game. RecompLauncher records the unlocks.");

    // The lock on what ends ranked play, under Recomp Achievements (the owner's
    // calls of 2026-12-09 and 2026-12-25; DIV-0276).
    const bool ranked_enabled = RankedEnabled(b, s.recomp_enabled);
    Place(Dx(19), Dy(114));
    if (!ranked_enabled) Grey(kRankedWhy);
    Check("Protect ranked play##ranked", &b.ranked);
    Place(Dx(31), Dy(126));
    Size(Dx(250));
    if (!ranked_enabled) Grey(kRankedWhy);
    Label("Turns off all that ends ranked play: cheats, extras that change play, mods that change more than text, and "
          "quickloads. When this is off, a new game is ranked until you use one of them.");
    p.ranked_on = b.ranked && ranked_enabled;

    Place(Dx(7), Dy(152));
    Size(Dx(274));
    std::string why = b.retro_why;
    if (!b.recomp_why.empty()) why += (why.empty() ? "" : "\n") + b.recomp_why;
    Label(why.c_str());
    GroupEnd();
}

// The RetroAchievements account, in place of the tabs (frame.cpp). A sign-in
// makes an account token: the game program asks RetroAchievements for it with
// the name and the password, and keeps the token alone.
void RetroAccountPage(Pages& p) {
    Account& a = g_account;
    AccountPoll();
    const bool busy = !a.mode.empty();
    const char* const busy_why = "Wait until the launcher has the answer.";

    Place(0, 0);
    Label("RetroAchievements");

    GroupBegin("Account token", 0, Dy(12), Dx(350), Dy(112));
    Place(Dx(7), Dy(12));
    Size(Dx(336));
    Label(("The launcher does not keep your password. It sends your user name and your password to "
           "RetroAchievements one time, and RetroAchievements gives an account token. The launcher keeps the token "
           "and your user name in this file on this computer:\n" + PagesText(HomeDir() + StartSep(L"\\retroachievements.json"))).c_str());

    if (a.state == Account::State::kSignedIn) {
        Place(Dx(7), Dy(66));
        Size(Dx(220));
        Label(("Signed in as " + a.name + ".").c_str());
        Place(Dx(233), Dy(64));
        Size(Dx(110), Dy(12));
        if (busy) Grey(busy_why);
        if (Button("Delete the account token##ra") && !busy) AccountStart("signout", std::string());
    } else {
        Place(Dx(7), Dy(66));
        Size(Dx(40));
        Label("User name:");
        Place(Dx(49), Dy(64));
        Size(Dx(100));
        Edit("ra_user", &a.user);
        Place(Dx(7), Dy(82));
        Size(Dx(40));
        Label("Password:");
        Place(Dx(49), Dy(80));
        Size(Dx(100));
        EditSecret("ra_password", &a.password);
        Place(Dx(157), Dy(80));
        Size(Dx(110), Dy(12));
        const bool filled = !a.user.empty() && !a.password.empty();
        if (busy) Grey(busy_why);
        else if (!filled) Grey("Type your user name and your password.");
        if (Button("Make an account token##ra") && !busy && filled) {
            // The two lines of the program's standard input, and nothing else
            // holds the password: the box is cleared here.
            std::string input = a.user + "\n" + a.password + "\n";
            ScrubString(a.password);
            AccountStart("signin", input);
            ScrubString(input);
        }
    }
    Place(Dx(7), Dy(98));
    Size(Dx(336));
    Label(a.said.c_str());
    GroupEnd();

    // The notices' corner, or off (notices=; achievements-round.md D-4).
    // RetroAchievements has its unlocks and messages, Recomp Achievements the
    // word that ranked play ended: grey with neither ticked on the page.
    const bool notices_enabled = g_boxes.RetroOn() || g_boxes.RecompOn();
    GroupBegin("Notices", 0, Dy(130), Dx(350), Dy(30));
    Place(Dx(7), Dy(14));
    Size(Dx(56));
    if (!notices_enabled) Grey(kNoticesWhy);
    Label("Show notices:");
    Place(Dx(65), Dy(12));
    Size(Dx(70));
    if (!notices_enabled) Grey(kNoticesWhy);
    Combo("notices", &g_boxes.notices, kNoticeItems);
    GroupEnd();

    Place(0, Dy(166));
    Size(Dx(290));
    Label("Powered by RetroAchievements (retroachievements.org).");

    Place(Dx(350 - 52), Dy(200));
    Size(Dx(52), 23);
    if (Button("Close") || Pressed(Press::kBack)) {
        // The password box does not stay filled behind a closed window.
        ScrubString(a.password);
        p.retro_open = false;
    }
}

}  // namespace bof3x::ui
