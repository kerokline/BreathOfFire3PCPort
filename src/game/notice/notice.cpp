// game/notice/notice.h: the queue on the loop's clock, its log lines, and the test list.
#include "game/notice/notice.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

#include "game/notice/notice_draw.h"
#include "game/notice/notice_sound.h"
#include "hook/log.h"
#include "os/clock.h"
#include "os/env.h"
#include "os/file.h"
#include "render/render_backend.h"

namespace bof3 {

namespace {

// Function-local, not a namespace-scope object: the link order decides the
// order of static initialisers (tools/game_sources.py), and a notice may be
// posted from any file's start code.
NoticeQueue& Queue() {
    static NoticeQueue queue;
    return queue;
}

bool g_listening = false;
bool g_test = false;             // BOF3X_NOTICE_TEST=1
bof3x::NoticePlace g_place = bof3x::kNoticePlaceDefault;   // BOF3X_NOTICES (DIV-0256)
std::size_t g_test_next = 0;     // the next row of kTest
bool g_test_done_said = false;
std::string g_test_pictures;     // BOF3X_NOTICE_TEST_PICTURES: a folder the made-up notices read their pictures from
std::uint64_t g_zero_ms = 0;     // the first Notice_Frame's time: log lines count from it
bool g_zero_set = false;

// BOF3X_NOTICE_SHOTS=<folder>, diagnostic: a frame saved a little after each
// notice comes on, for the owner to tune the look from. With
// BOF3X_SHOT_PICTURE the frame is the picture the window shows, the notice
// in it; without, the game's target, which holds no notice.
std::wstring g_shots;            // the folder, or empty
std::uint64_t g_shot_due_ms = 0; // 0: none waits
const char* g_shot_what = "";
unsigned g_shot_count = 0;
constexpr std::uint32_t kShotAfterMs = 700;   // past the fade in

std::uint64_t Now() { return os::TickMs64(); }

void ShotIfDue(std::uint64_t now) {
    if (g_shot_due_ms == 0 || now < g_shot_due_ms) return;
    g_shot_due_ms = 0;
    char name[64];
    std::snprintf(name, sizeof name, "/notice-%02u-%s.bmp", ++g_shot_count, g_shot_what);
    std::wstring path = g_shots;
    for (const char* c = name; *c; ++c) path += static_cast<wchar_t>(*c);
    const bool ok = render::SaveFrame(path.c_str());
    Log("notice      shot %s: %s", name + 1, ok ? "saved" : "NOT saved");
}

const char* KindWord(NoticeKind kind) {
    switch (kind) {
        case NoticeKind::Card: return "card";
        case NoticeKind::BigCard: return "big card";
        case NoticeKind::Line: return "line";
        case NoticeKind::Joined: return "joined";
        case NoticeKind::Progress: return "progress";
        case NoticeKind::Challenge: return "challenge";
    }
    Fatal("notice: a kind this build does not know (%d)", static_cast<int>(kind));
}

const char* EventWord(NoticeEvent event) {
    switch (event) {
        case NoticeEvent::Show: return "show";
        case NoticeEvent::Hide: return "hide";
        case NoticeEvent::Join: return "join";
        case NoticeEvent::Drop: return "drop";
        case NoticeEvent::MarkShow: return "mark";
        case NoticeEvent::MarkChange: return "mark new";
        case NoticeEvent::MarkHide: return "mark off";
        case NoticeEvent::MarkSame: return "mark same";
    }
    Fatal("notice: an event this build does not know (%d)", static_cast<int>(event));
}

// One log line for each change. A notice whose words name the player's
// account (`named`) gives its fixed word alone.
void ToLog(NoticeEvent event, const Notice& n, std::uint64_t now_ms, void*) {
    const std::uint64_t t = g_zero_set ? now_ms - g_zero_ms : 0;
    const unsigned s = static_cast<unsigned>(t / 1000);
    const unsigned ms = static_cast<unsigned>(t % 1000);
    const char* ev = EventWord(event);
    const char* kind = KindWord(n.kind);
    const char* src = n.source.c_str();
    if (!g_shots.empty() && (event == NoticeEvent::Show || event == NoticeEvent::MarkShow || event == NoticeEvent::MarkChange)) {
        g_shot_due_ms = now_ms + kShotAfterMs;
        g_shot_what = n.what;
    }
    if (n.kind == NoticeKind::Joined) {
        Log("notice      %5u.%03u %-8s %-9s %s: %u, %u points (%s)", s, ms, ev, kind, n.what, n.count, n.points, src);
    } else if (n.named) {
        Log("notice      %5u.%03u %-8s %-9s %s (%s)", s, ms, ev, kind, n.what, src);
    } else if (n.kind == NoticeKind::Line) {
        Log("notice      %5u.%03u %-8s %-9s %s: %s%s%s (%s)", s, ms, ev, kind, n.what, n.title.c_str(), n.text.empty() ? "" : " - ",
            n.text.c_str(), src);
    } else {
        Log("notice      %5u.%03u %-8s %-9s %s %u: %s%s%s, %u points, picture %s (%s)", s, ms, ev, kind, n.what, n.id,
            n.title.c_str(), n.text.empty() ? "" : " - ", n.text.c_str(), n.points, n.image.empty() ? "none" : n.image.c_str(), src);
    }
}

// Every change of the queue: the log's line, and the sound when an
// achievement's card comes on (D-5, DIV-0257): an unlock's card, the set's
// larger card, and the one message a run of cards was joined into, which so
// sounds once. A line and a mark are silent.
void Changed(NoticeEvent event, const Notice& n, std::uint64_t now_ms, void* ud) {
    ToLog(event, n, now_ms, ud);
    if (event == NoticeEvent::Show && (n.kind == NoticeKind::Card || n.kind == NoticeKind::BigCard || n.kind == NoticeKind::Joined))
        NoticeSound_Play();
}

void Listen() {
    if (g_listening) return;
    g_listening = true;
    Queue().Listen(Changed, nullptr);
}

// ---- BOF3X_NOTICE_TEST: made-up notices, no server (achievements-round.md D3) ----

enum class Do : std::uint8_t { Post, MarkShow, MarkHide };

struct TestRow {
    std::uint32_t at_ms;   // from the first frame
    Do act;
    NoticeKind kind;
    const char* what;
    std::uint32_t id;
    const char* title;
    const char* text;
    std::uint32_t points;
    const char* image;
};

constexpr const char* kTestSource = "Notice test";

// One of each kind of D1, in the library's order of a session, then a run of
// six cards at one moment (a load that unlocks many), then the set's end.
// Every word here is made up for the test.
constexpr TestRow kTest[] = {
    {0, Do::Post, NoticeKind::Line, "signed-in", 0, "Signed in as TestPlayer", "", 0, ""},
    {0, Do::Post, NoticeKind::Line, "game-ready", 0, "Test Game", "3 of 40 achievements unlocked (casual)", 0, "game.png"},
    {1000, Do::Post, NoticeKind::Card, "unlock", 101, "First Test Card", "The text of the first card.", 5, "00101.png"},
    {1200, Do::Post, NoticeKind::Card, "unlock", 102, "Second Test Card", "The text of the second card.", 10, ""},
    {2000, Do::MarkShow, NoticeKind::Progress, "progress", 103, "Test Count", "12/30", 0, "00103.png"},
    {2500, Do::MarkShow, NoticeKind::Challenge, "challenge", 104, "Test Challenge A", "", 0, "00104.png"},
    {2600, Do::MarkShow, NoticeKind::Challenge, "challenge", 105, "Test Challenge B", "", 0, "00105.png"},
    {3000, Do::MarkShow, NoticeKind::Progress, "progress", 103, "Test Count", "13/30", 0, "00103.png"},
    {5000, Do::MarkHide, NoticeKind::Progress, "progress", 0, "", "", 0, ""},
    {9000, Do::MarkHide, NoticeKind::Challenge, "challenge", 104, "", "", 0, ""},
    {9500, Do::MarkHide, NoticeKind::Challenge, "challenge", 105, "", "", 0, ""},
    {20000, Do::Post, NoticeKind::Card, "unlock", 111, "Run Card 1", "", 1, "00111.png"},
    {20000, Do::Post, NoticeKind::Card, "unlock", 112, "Run Card 2", "", 2, "00112.png"},
    {20000, Do::Post, NoticeKind::Card, "unlock", 113, "Run Card 3", "", 3, "00113.png"},
    {20000, Do::Post, NoticeKind::Card, "unlock", 114, "Run Card 4", "", 4, "00114.png"},
    {20000, Do::Post, NoticeKind::Card, "unlock", 115, "Run Card 5", "", 5, "00115.png"},
    {20000, Do::Post, NoticeKind::Card, "unlock", 116, "Run Card 6", "", 6, "00116.png"},
    {21000, Do::Post, NoticeKind::Line, "offline", 0, "Offline. Unlocks are kept and sent later.", "", 0, ""},
    {21000, Do::Post, NoticeKind::Line, "online", 0, "Online again. The kept unlocks were sent.", "", 0, ""},
    {21000, Do::Post, NoticeKind::Line, "server-error", 0, "The server refused a request.", "A made-up reason.", 0, ""},
    {21000, Do::Post, NoticeKind::Line, "sign-in-failed", 0, "The sign-in failed.", "A made-up reason.", 0, ""},
    {21000, Do::Post, NoticeKind::Line, "sign-in-again", 0, "Sign in again in the launcher.", "", 0, ""},
    {21000, Do::Post, NoticeKind::Line, "no-set", 0, "No achievements for this disc.", "", 0, ""},
    {21000, Do::Post, NoticeKind::BigCard, "completed", 0, "Completed Test Game", "40 achievements, 400 points", 0, "game.png"},
};

void TestFeed(std::uint64_t now_ms) {
    const std::uint64_t t = now_ms - g_zero_ms;
    while (g_test_next < sizeof kTest / sizeof kTest[0] && kTest[g_test_next].at_ms <= t) {
        const TestRow& row = kTest[g_test_next++];
        if (row.act == Do::MarkHide) {
            Queue().MarkHide(row.kind, row.id, now_ms);
            continue;
        }
        Notice n;
        n.kind = row.kind;
        n.what = row.what;
        n.id = row.id;
        n.source = kTestSource;
        n.title = row.title;
        n.text = row.text;
        n.points = row.points;
        n.image = row.image;
        n.image_dir = g_test_pictures;
        n.named = std::strcmp(row.what, "signed-in") == 0;   // as the real one is
        const bool ok = row.act == Do::Post ? Queue().Post(std::move(n), now_ms) : Queue().MarkShow(std::move(n), now_ms);
        if (!ok) Fatal("BOF3X_NOTICE_TEST: row %u of the list has a kind its call does not take", static_cast<unsigned>(g_test_next - 1));
    }
}

}  // namespace

void Notice_Start() {
    // The setting (step D-4; the launcher's notices=): a corner, or off.
    char place[16];
    const std::uint32_t pl = os::GetEnv("BOF3X_NOTICES", place, sizeof place);
    if (pl >= sizeof place || (pl > 0 && !bof3x::NoticePlaceOf(std::string_view(place, pl), &g_place)))
        Fatal("BOF3X_NOTICES must be bottom-left, bottom-right, top-left, top-right or off, or not set");
    if (g_place == bof3x::NoticePlace::kOff) {
        // Nothing is drawn, queued or sounded, and the test list is not read.
        Log("notice      BOF3X_NOTICES=off: no notice is shown and no sound is played (DIV-0256, DIV-0257)");
        return;
    }
    if (pl > 0) Log("notice      BOF3X_NOTICES=%s: the messages' corner", bof3x::kNoticePlaceWords[static_cast<int>(g_place)]);
    NoticeDraw_Start();
    static wchar_t dir[os::kMaxPath];   // static: not a large frame (tools/frame_census.py); one start, one thread
    const std::uint32_t dn = os::GetEnvW(L"BOF3X_NOTICE_SHOTS", dir, os::kMaxPath);
    if (dn >= os::kMaxPath) Fatal("BOF3X_NOTICE_SHOTS: the folder's name is too long");
    if (dn > 0) {
        g_shots.assign(dir, dn);
        Listen();
        Log("notice      BOF3X_NOTICE_SHOTS: a frame is saved %u ms after each notice comes on", kShotAfterMs);
    }
    char text[8];
    const std::uint32_t n = os::GetEnv("BOF3X_NOTICE_TEST", text, sizeof text);
    if (n == 0) return;
    if (n != 1 || text[0] != '1') Fatal("BOF3X_NOTICE_TEST must be 1 (the list of made-up notices) or not set");
    g_test = true;
    Listen();
    // A folder of pictures for the made-up notices (the names in kTest), to see a badge drawn with no server.
    static char pictures[os::kMaxPath];   // static: not a large frame; one start, one thread
    const std::uint32_t pn = os::GetEnv("BOF3X_NOTICE_TEST_PICTURES", pictures, sizeof pictures);
    if (pn >= sizeof pictures) Fatal("BOF3X_NOTICE_TEST_PICTURES: the folder's name is too long");
    g_test_pictures.assign(pictures, pn);
    Log("notice      BOF3X_NOTICE_TEST=1: %u made-up notices from the first frame (stage D)",
        static_cast<unsigned>(sizeof kTest / sizeof kTest[0]));
}

bool Notice_Off() { return g_place == bof3x::NoticePlace::kOff; }
bof3x::NoticePlace Notice_Place() { return g_place; }

void Notice_Frame() {
    if (Notice_Off()) return;
    const std::uint64_t now = Now();
    if (!g_zero_set) {
        g_zero_set = true;
        g_zero_ms = now;
    }
    if (g_test) TestFeed(now);
    Queue().Advance(now);
    ShotIfDue(now);
    if (g_test && !g_test_done_said && g_test_next == sizeof kTest / sizeof kTest[0] && Queue().Empty()) {
        g_test_done_said = true;
        Log("notice      the test list is done");
    }
}

void Notice_Post(Notice notice) {
    if (Notice_Off()) return;
    Listen();
    const NoticeKind kind = notice.kind;
    if (!Queue().Post(std::move(notice), Now())) Fatal("Notice_Post: not a message kind (%s)", KindWord(kind));
}

void Notice_MarkShow(Notice notice) {
    if (Notice_Off()) return;
    Listen();
    const NoticeKind kind = notice.kind;
    if (!Queue().MarkShow(std::move(notice), Now())) Fatal("Notice_MarkShow: not a mark kind (%s)", KindWord(kind));
}

void Notice_MarkHide(NoticeKind kind, std::uint32_t id) {
    if (kind != NoticeKind::Progress && kind != NoticeKind::Challenge) Fatal("Notice_MarkHide: not a mark kind (%s)", KindWord(kind));
    if (Notice_Off()) return;
    Queue().MarkHide(kind, id, Now());
}

namespace {
unsigned g_pictures = 0;
}
void Notice_PicturesChanged() { ++g_pictures; }
unsigned Notice_PictureCount() { return g_pictures; }

const NoticeQueue& Notice_Queue() { return Queue(); }

}  // namespace bof3
