// game/achievements/badges.h: the badge cache's fetch.
#include "game/achievements/badges.h"

#include <atomic>
#include <cstddef>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <system_error>

#include <rl_retroachievements.h>

#include "common/badge_names.h"
#include "game/notice/notice.h"
#include "hook/log.h"

// The library's own request call (rl_ra_http.c at the pinned commit: WinHTTP
// on Windows, the system's libcurl on Linux and macOS, each request on a
// thread of its own). It is not in the library's public header: the library
// offers its requests to rcheevos alone. Declared here as the library defines
// it, so a rename at a later pin fails the link and is seen. On Android the
// library has no requests of its own (usable is 0) and no badge is fetched.
// The Android build has no RetroAchievements part at all
// (cmake/rl_achievements.cmake), so the names are not there to link.
#if !defined(__ANDROID__)
extern "C" {
void rl__ra_http_builtin(const char* url, const char* post_data, const char* content_type, const char* user_agent,
                         rl_ra_http_done_fn done, void* token, void* ud);
int rl__ra_http_builtin_usable(void);
}
#endif

namespace bof3 {

namespace {

constexpr std::size_t kLargest = 1024 * 1024;   // a badge is about 4 KB; more than this is not one
constexpr unsigned kFailuresInARow = 3;         // then no more requests this session (no connection)

std::filesystem::path PathOf(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

// One request in flight. Reused across requests; written by the request's
// thread (the answer), read by the loop's thread after `state` is released.
struct Flight {
    std::string name;
    std::filesystem::path part, whole;
    std::atomic<int> state{0};   // 0 in flight, 1 the file is there, 2 failed
    int status = 0;              // the HTTP status, for the log
};

bool g_on = false;
std::filesystem::path g_folder;
std::string g_agent;
std::deque<std::string> g_wait;     // addresses to fetch
std::set<std::string> g_known;      // file names asked for this session: waiting, in flight, got or failed
Flight g_flight;
bool g_in_flight = false;
unsigned g_got = 0, g_failed = 0, g_row = 0;
bool g_stopped = false, g_said_start = false;

// The request's thread. The body is valid during the call only.
void Answer(void* token, int status, const char* body, std::size_t length) {
    auto* f = static_cast<Flight*>(token);
    f->status = status;
    static const unsigned char kPng[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    bool ok = status == 200 && body && length > sizeof kPng && length <= kLargest && std::memcmp(body, kPng, sizeof kPng) == 0;
    if (ok) {
        std::ofstream out(f->part, std::ios::binary | std::ios::trunc);
        out.write(body, static_cast<std::streamsize>(length));
        out.close();
        ok = !out.fail();
        std::error_code ec;
        if (ok) {
            std::filesystem::rename(f->part, f->whole, ec);   // whole or not there: a stopped run leaves no half picture
            ok = !ec;
        }
        if (!ok) std::filesystem::remove(f->part, ec);
    }
    f->state.store(ok ? 1 : 2, std::memory_order_release);
}

#if defined(__ANDROID__)
bool RequestsUsable() { return false; }
void Request(const std::string&, Flight* f) {
  f->state.store(2, std::memory_order_release);
}
#else
bool RequestsUsable() { return rl__ra_http_builtin_usable() != 0; }
void Request(const std::string& url, Flight* f) { rl__ra_http_builtin(url.c_str(), nullptr, nullptr, g_agent.c_str(), Answer, f, nullptr); }
#endif

}  // namespace

std::string Badges_Folder(const std::string& dir) { return dir + "/retroachievements/badges"; }

void Badges_MakeFolder(const std::string& dir) {
    std::error_code ec;
    std::filesystem::create_directories(PathOf(Badges_Folder(dir)), ec);
    if (ec) Log("retro       badges: the folder cannot be made (%s); notices show a star", ec.message().c_str());
}

void Badges_Delete(const std::string& dir) {
    std::error_code ec;
    const std::filesystem::path folder = PathOf(Badges_Folder(dir));
    const auto n = std::filesystem::remove_all(folder, ec);
    if (ec) Log("retro       badges: the folder cannot be deleted (%s)", ec.message().c_str());
    else Log("retro       badges: the folder is deleted (%u entries)", static_cast<unsigned>(n));
    std::filesystem::remove(folder.parent_path(), ec);   // retroachievements/, when it is empty; else it stays
}

void Badges_Start(const std::string& dir, const char* user_agent) {
    if (g_on) Fatal("Badges_Start ran twice");
    Badges_MakeFolder(dir);
    g_folder = PathOf(Badges_Folder(dir));
    g_agent = user_agent;
    std::error_code ec;
    g_on = std::filesystem::is_directory(g_folder, ec) && RequestsUsable();
    if (!g_on) Log("retro       badges: none is fetched this session (no folder, or the library has no requests of its own here)");
}

void Badges_Want(const char* url, bool soon) {
    if (!g_on || g_stopped || !url) return;
    const std::string name = BadgeFileOf(url);
    if (name.empty()) return;
    if (!g_known.insert(name).second) {
        // Asked for already. A notice wants it now: to the front, if it still waits.
        if (!soon) return;
        for (auto it = g_wait.begin(); it != g_wait.end(); ++it) {
            if (BadgeFileOf(*it) != name) continue;
            std::string moved = std::move(*it);
            g_wait.erase(it);
            g_wait.push_front(std::move(moved));
            return;
        }
        return;
    }
    std::error_code ec;
    if (std::filesystem::exists(g_folder / name, ec)) return;   // in the cache: a name's picture does not change (D4 item 3)
    if (soon) g_wait.emplace_front(url);
    else g_wait.emplace_back(url);
}

void Badges_Frame() {
    if (!g_on) return;
    if (g_in_flight) {
      const int state = g_flight.state.load(std::memory_order_acquire);
      if (state == 0) return;
      if (state == 1) {
        ++g_got;
        g_row = 0;
        Notice_PicturesChanged();  // a notice on show takes the picture at the next present
      } else {
        ++g_failed;
        ++g_row;
        Log("retro       badges: %s not fetched (status %d)", g_flight.name.c_str(), g_flight.status);
        if (g_row >= kFailuresInARow && !g_stopped) {
          g_stopped = true;
          Log("retro       badges: %u requests in a row failed; no more this session (%u wait, fetched at a later "
              "start)",
              kFailuresInARow, static_cast<unsigned>(g_wait.size()));
          g_wait.clear();
        }
      }
      g_in_flight = false;
      if (g_wait.empty()) Log("retro       badges: none waits: %u fetched, %u failed this session", g_got, g_failed);
    }
    if (g_wait.empty()) return;
    if (!g_said_start) {
        g_said_start = true;
        Log("retro       badges: %u pictures are not in the cache; fetching them one at a time", static_cast<unsigned>(g_wait.size()));
    }
    const std::string url = std::move(g_wait.front());
    g_wait.pop_front();
    g_flight.name = BadgeFileOf(url);
    g_flight.whole = g_folder / g_flight.name;
    g_flight.part = g_folder / (g_flight.name + ".part");
    g_flight.status = 0;
    g_flight.state.store(0, std::memory_order_relaxed);
    g_in_flight = true;
    Request(url, &g_flight);
}

}  // namespace bof3
