#include "hook/log.h"

#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include "common/log_paths.h"
#include "hook/statehash.h"
#include "os/os.h"
#if defined(__ANDROID__)
#include "os/android.h"
#endif
#if defined(__APPLE__)
#include "common/home.h"
#endif

#if defined(__ANDROID__)
#include <android/log.h>
#endif

namespace bof3 {
namespace {

os::OutFile g_log = os::kNoFile;

// The log is written by a thread of its own (known-defects D304): a WriteFile
// on the game's thread waited for the disk, and with the disk saturated by
// other work Windows' write throttling held it - and so the frame - for up to
// 34 s while a scripted run logged its line a frame. Lines go to a queue
// here; the writer takes the whole queue and writes it outside the lock.
// Before the writer runs (start-up, under the loader lock), with the queue
// full, and in Drain, the calling thread writes itself, in order. No heap:
// the crash reporter logs through this too.
//
// The crash path (crash.cpp's Report) flushes through Drain, which takes
// g_lock: a thread that faulted while holding it - in Write, or the writer in
// its copy - leaves it held. The report therefore runs on a thread of its own
// and the faulting thread waits for it with a bound (20 s), never forever; a
// held lock costs the report's lines, not the crash's progress.
constexpr std::uint32_t kQueue = 4u << 20;
char g_queue[kQueue];
std::uint32_t g_queued = 0;
char g_flight[kQueue];            // the chunk the writer has taken
std::uint32_t g_in_flight = 0;    // its length while the writer writes it
std::mutex g_lock;
os::Event g_wake = nullptr;       // auto-reset: one Write's set wakes the writer once
os::Thread g_writer = nullptr;
bool g_async = false;             // set by the writer once it runs; read and written under g_lock

// Paths as the log shows them (common/log_paths.h, docs/log-paths.md): the
// install's home folder as {install} and the user's own folder as ~, so a log
// a player sends names no account and no full address. Set once by LogOpen,
// before the first line; BOF3X_LOG_PATHS=full leaves every path as it is (a
// developer's run whose log another tool reads paths from).
char g_install_dir[1024];
char g_user_dir[1024];
PathRule g_path_rules[2];
std::size_t g_path_rule_count = 0;

std::uint32_t CopyDir(char* to, std::size_t cap, const char* from, std::size_t len) {
    while (len > 1 && (from[len - 1] == '/' || from[len - 1] == '\\')) --len;
    if (len == 0 || len >= cap) return 0;
    std::memcpy(to, from, len);
    to[len] = '\0';
    return static_cast<std::uint32_t>(len);
}

// `install` is the log's own folder, UTF-8. Returns a line of facts that the
// short form hides, for the log's first line (static storage).
const char* SetPathRules(const std::string& install) {
    static char facts[224];
    char mode[16];
    const std::uint32_t got = os::GetEnv("BOF3X_LOG_PATHS", mode, sizeof mode);
    if (got == 4 && std::memcmp(mode, "full", 4) == 0) {
        std::snprintf(facts, sizeof facts, "paths       shown in full (BOF3X_LOG_PATHS=full)");
        return facts;
    }
    const std::uint32_t ilen = CopyDir(g_install_dir, sizeof g_install_dir, install.data(), install.size());
    static char user[1024];   // static: LogOpen runs once, and its frame stays small (tools/frame_census.py)
    user[0] = '\0';
#if defined(_WIN32)
    std::uint32_t ulen = os::GetEnv("USERPROFILE", user, sizeof user);
#elif defined(__ANDROID__)
    std::uint32_t ulen = 0;   // an app has no user folder; its home is the app's own
#else
    std::uint32_t ulen = os::GetEnv("HOME", user, sizeof user);
#endif
    if (ulen >= sizeof user) ulen = 0;
    ulen = CopyDir(g_user_dir, sizeof g_user_dir, user, ulen);
    const PathRule home{g_install_dir, ilen, "{install}", 9};
    const PathRule own{g_user_dir, ulen, "~", 1};
    // The longer folder first: the home is often inside the user's folder.
    g_path_rule_count = 0;
    for (const PathRule& r : {ilen >= ulen ? home : own, ilen >= ulen ? own : home})
        if (PathRuleFits(r)) g_path_rules[g_path_rule_count++] = r;
    bool ascii = true;
    for (char c : install) ascii = ascii && static_cast<unsigned char>(c) < 0x80;
    static char probe[1024];
    const std::size_t plen = install.size() < sizeof probe ? install.size() : 0;
    std::memcpy(probe, install.data(), plen);
    const bool in_user = PathRuleFits(own) && plen && ShortenPaths(probe, plen, &own, 1) != plen;
    const auto has = [&](const char* word) {
        const std::size_t n = std::strlen(word);
        for (std::size_t i = 0; i + n <= install.size(); ++i) {
            std::size_t k = 0;
            while (k < n && (install[i + k] | 0x20) == (word[k] | 0x20)) ++k;
            if (k == n) return true;
        }
        return false;
    };
    std::snprintf(facts, sizeof facts,
                  "paths       shown short: {install} is this log's folder (%u bytes, %s%s%s%s), ~ is the user's folder",
                  static_cast<unsigned>(install.size()), ascii ? "ASCII" : "not all ASCII",
                  in_user ? ", in the user's folder" : "", has("onedrive") ? ", in OneDrive" : "",
                  has("program files") ? ", in Program Files" : "");
    return facts;
}

void WriteNow(const char* text, std::uint32_t len) {
    if (g_log != os::kNoFile && len) os::OutWrite(g_log, text, len);
}

void Writer(void*) {
    g_lock.lock();
    g_async = g_log != os::kNoFile;
    g_lock.unlock();
    for (;;) {
        os::EventWait(g_wake, os::kWaitForever);
        g_lock.lock();
        if (g_queued == 0 || g_in_flight != 0) {
            g_lock.unlock();
            continue;
        }
        std::memcpy(g_flight, g_queue, g_queued);
        g_in_flight = g_queued;
        g_queued = 0;
        g_lock.unlock();
        WriteNow(g_flight, g_in_flight);
        g_lock.lock();
        g_in_flight = 0;
        g_lock.unlock();
    }
}

// Everything queued handed to the system, by the calling thread. Waits for a
// chunk the writer has in hand; one whose writer has gone (ExitProcess ends
// every other thread before DLL_PROCESS_DETACH) is written again here, whole:
// a repeated part beats a lost one.
void Drain() {
    for (;;) {
        g_lock.lock();
        if (g_in_flight != 0 && g_writer && os::ThreadEnded(g_writer)) {
            WriteNow(g_flight, g_in_flight);
            g_in_flight = 0;
        }
        if (g_in_flight == 0) {
            WriteNow(g_queue, g_queued);
            g_queued = 0;
            g_lock.unlock();
            return;
        }
        g_lock.unlock();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void Write(const char* text, int len) {
    if (g_log == os::kNoFile || len <= 0) return;
    const std::uint32_t n = static_cast<std::uint32_t>(len);
    g_lock.lock();
    if (!g_async) {
        WriteNow(text, n);
        g_lock.unlock();
        return;
    }
    if (g_queued + n > kQueue) {   // the disk is 4 MB behind: wait for it, as before
        g_lock.unlock();
        Drain();
        g_lock.lock();
    }
    if (g_queued + n > kQueue) {
        WriteNow(g_queue, g_queued);
        g_queued = 0;
        WriteNow(text, n);
    } else {
        std::memcpy(g_queue + g_queued, text, n);
        g_queued += n;
    }
    g_lock.unlock();
    os::EventSet(g_wake);
}

int Format(char* buf, int cap, const char* fmt, va_list ap) {
    int n = std::vsnprintf(buf, static_cast<size_t>(cap), fmt, ap);
    if (n < 0) return 0;
    return n < cap ? n : cap - 1;
}

}  // namespace

// `dll_module` is any address inside the engine's module (the DLL's handle,
// its base, on Windows); the log is that module's path with the extension
// .log: bof3x.dll -> bof3x.log.
void LogOpen(void* dll_module) {
    // The account mode (Achievements_Account: the launcher's RetroAchievements
    // sign-in runs the program for a moment, with no game) opens no log: the
    // file is the last game's, which a player sends with a report.
    if (os::GetEnv("BOF3X_RA_ACCOUNT", nullptr, 0) > 0) return;
#if defined(__ANDROID__)
    // Android (docs/android-round.md 8.3, seam 8): the module is libmain.so in
    // the app's library folder, which the app cannot write. The log is
    // bof3x.log in the home, which the start puts in BOF3X_HOME
    // (common/home.h AndroidHome) before it opens the log; until then lines go
    // to logcat alone (Log, Fatal). os::GetEnv and not HomeDir: HomeDir can
    // stop, and Fatal opens the log through here.
    (void)dll_module;
    char home[4096];
    const std::uint32_t got = os::GetEnv("BOF3X_HOME", home, sizeof home);
    if (got == 0 || got >= sizeof home) return;
    std::filesystem::path path = os::PathOfUtf8(home);
    if (path.empty()) return;
    path /= "bof3x.log";
#elif defined(__APPLE__)
    // macOS (docs/macos-round.md seam 15; docs/recomplauncher-round.md W.3,
    // item 5): the program is in bof3x.app, which is not written to. The log
    // is bof3x.log in the home (common/home.h HomeDir: no Fatal and no Log on
    // its way, so a Fatal can open the log through here).
    (void)dll_module;
    const std::wstring home = bof3x::HomeDir();
    if (home.empty()) return;
    const std::filesystem::path path = std::filesystem::path(home) / L"bof3x.log";
#else
    std::string utf8;
    if (!os::ModulePath(dll_module, &utf8) || utf8.size() < 4) return;
    std::filesystem::path path(os::ToWide(utf8.c_str()));
    if (path.empty()) return;
    path.replace_extension(L".log");
#endif
    g_log = os::OutCreate(path);
    if (g_log == os::kNoFile) return;
    {
        const std::u8string dir = path.parent_path().u8string();
        Log("%s", SetPathRules(std::string(dir.begin(), dir.end())));
    }
    // BOF3X_CASECHECK's lines (os/case_check.h), those made before now first.
    // The first line says the switch is on, so a log with no other CASECHECK
    // line reads as "every name matched", not as "the switch was not seen".
    if (os::CaseCheckOn()) {
        Log("CASECHECK on (BOF3X_CASECHECK=1): a name that opens only by its case folded is logged here");
        os::CaseCheckSink([](const char* line) { Log("%s", line); });
    }
    // From DllMain the thread starts once the loader lock is let go; until
    // then Write writes itself.
    g_wake = os::EventCreate(false, false);
    if (g_wake) g_writer = os::StartThread(Writer, nullptr);
}

void LogClose() {
    if (g_log == os::kNoFile) return;
    Drain();
    g_lock.lock();
    g_async = false;   // nothing is queued after this
    os::OutClose(g_log);
    g_log = os::kNoFile;
    g_lock.unlock();
}

void LogFlush() {
    if (g_log == os::kNoFile) return;
    Drain();
    os::OutFlush(g_log);
}

// By hand, with no heap: the crash report names its dump through this, and a
// thread that faulted inside the allocator may hold the heap's lock. UTF-16
// on Windows (a lone surrogate becomes U+FFFD, as WideCharToMultiByte makes
// it), UTF-32 on POSIX.
Utf8Path::Utf8Path(const wchar_t* path) {
    std::size_t n = 0;
    bool fits = true;
    for (const wchar_t* p = path ? path : L""; *p && fits; ++p) {
        std::uint32_t c = static_cast<std::uint32_t>(*p);
        if constexpr (sizeof(wchar_t) == 2) {
            if (c >= 0xD800 && c < 0xDC00 && p[1] >= 0xDC00 && p[1] < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (static_cast<std::uint32_t>(p[1]) - 0xDC00);
                ++p;
            } else if (c >= 0xD800 && c < 0xE000) {
                c = 0xFFFD;
            }
        } else if ((c >= 0xD800 && c < 0xE000) || c > 0x10FFFF) {
            c = 0xFFFD;
        }
        unsigned char b[4];
        std::size_t k;
        if (c < 0x80) {
            b[0] = static_cast<unsigned char>(c), k = 1;
        } else if (c < 0x800) {
            b[0] = static_cast<unsigned char>(0xC0 | (c >> 6)), b[1] = static_cast<unsigned char>(0x80 | (c & 0x3F)), k = 2;
        } else if (c < 0x10000) {
            b[0] = static_cast<unsigned char>(0xE0 | (c >> 12)), b[1] = static_cast<unsigned char>(0x80 | ((c >> 6) & 0x3F));
            b[2] = static_cast<unsigned char>(0x80 | (c & 0x3F)), k = 3;
        } else {
            b[0] = static_cast<unsigned char>(0xF0 | (c >> 18)), b[1] = static_cast<unsigned char>(0x80 | ((c >> 12) & 0x3F));
            b[2] = static_cast<unsigned char>(0x80 | ((c >> 6) & 0x3F)), b[3] = static_cast<unsigned char>(0x80 | (c & 0x3F)), k = 4;
        }
        if (n + k >= sizeof text) {
            fits = false;
            break;
        }
        std::memcpy(text + n, b, k);
        n += k;
    }
    text[n] = '\0';
    if (!fits) std::snprintf(text, sizeof text, "(a path over %u UTF-8 bytes)", static_cast<unsigned>(sizeof text - 1));
}

void Log(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = Format(buf, sizeof buf - 2, fmt, ap);
    va_end(ap);
    n = static_cast<int>(ShortenPaths(buf, static_cast<std::size_t>(n), g_path_rules, g_path_rule_count));
#if defined(__ANDROID__)
    if (g_log == os::kNoFile) {   // before the home is known (LogOpen): logcat, the one place a line can go
        buf[n] = '\0';
        __android_log_write(ANDROID_LOG_INFO, "bof3x", buf);
        return;
    }
#endif
    buf[n++] = '\r';
    buf[n++] = '\n';
    Write(buf, n);
}

void Fatal(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = Format(buf, sizeof buf, fmt, ap);
    va_end(ap);
#if defined(__ANDROID__)
    // Android (docs/android-round.md 8.3, 8.4): always to logcat as well,
    // which `adb logcat` reads when the log is not open, not in the home, or
    // never reached. Before the start has set the environment (a static
    // initialiser, run in the activity's onCreate) nothing more: no home yet,
    // and the environment's guard (os/android.h) would stop LogOpen's read of
    // BOF3X_HOME and the read of BOF3X_SELFTEST_ONLY below.
    os::SystemLog(true, buf);
    if (!os::EnvironmentIsSet()) os::EndProcess(3);
#endif
    if (g_log == os::kNoFile) {
        // Before DllMain's LogOpen: a namespace-scope table of the DLL's CRT
        // start-up that placed a code VA (bind.cpp). The log is opened here, as
        // DllMain would open it, so the message is not lost.
        LogOpen(reinterpret_cast<void*>(&LogOpen));
    }
    Write("FATAL: ", 7);
    // The box below shows the player their own paths in full; the log's copy is short.
    static char line[sizeof buf];   // static, not a second 1 KB on the stack; a Fatal ends the process
    std::memcpy(line, buf, static_cast<std::size_t>(n));
    Write(line, static_cast<int>(ShortenPaths(line, static_cast<std::size_t>(n), g_path_rules, g_path_rule_count)));
    Write("\r\n", 2);
    LogFlush();
    StateHash_Flush();   // EndProcess below flushes no stdio buffer
#if defined(__ANDROID__)
    // No box in a run the harness started (an exit file is set): nobody is
    // there to press it, and the run's end is the exit file's code 3.
    if (os::GetEnv("BOF3X_SELFTEST_ONLY", nullptr, 0) == 0 && !os::ExitFileIsSet())
        os::ShowMessage("bof3x", buf, true, true);
#else
    if (os::GetEnv("BOF3X_SELFTEST_ONLY", nullptr, 0) == 0) os::ShowMessage("bof3x", buf, true, true);
#endif
    os::EndProcess(3);
}

}  // namespace bof3
