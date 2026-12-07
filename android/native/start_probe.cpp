// The start probe (docs/android-round.md 1.3, seams 2 to 5; unit N1-so):
// libmain.so with the game's real start - src/hook/android_start.cpp's
// SDL_main, the launcher's five files, the log, the os layer - and, in place
// of the game, the three things the start needs from the rest of the game:
//
//   bof3::ExeHostMain   the game's start (src/hook/exe_host_posix.cpp). Here it
//                       says what the start gave it - the window, the
//                       environment, the working folder - and ends the
//                       process through os::EndProcess, as the game ends, so
//                       the exit file is written.
//   bof3::StateHash_Flush  (src/hook/statehash.cpp, which Fatal calls). The
//                       probe has no state hash, so there is nothing to flush.
//   bof3x::AndroidHome  the home. Unit N1-f defines the game's own in
//                       src/common/home.cpp; the probe's is the app's external
//                       files folder, SDL_GetAndroidExternalStoragePath(), the
//                       folder N1-f's is to answer.
//
// And two initialisers that test the order of the start (seam 3):
//
//   - a plain one (no priority), which must find the window reserved already
//     by the first constructor (start_probe_window.cpp, linked last);
//   - the guard test: when the file runs/probe_guard_at_load is in the app's
//     external files folder, the same plain initialiser reads the environment,
//     and the guard (os/android.h) must stop the process by name, in logcat.
//     No setting of the device is changed to ask for it: a file is pushed.
//
// No game data: the probe reads none and needs none. A run that should reach
// ExeHostMain names a game folder that holds an empty DAT/FIRST.DAT, and
// BOF3X_EXEIMAGE (tools: the hand-back of N1-so).
#include <SDL3/SDL.h>
#include <SDL3/SDL_system.h>
#include <android/log.h>
#include <fcntl.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "hook/android_start.h"
#include "hook/log.h"
#include "hook/statehash.h"
#include "os/android.h"
#include "os/env.h"
#include "os/thread.h"

namespace start_probe {
std::atomic<int> g_order{0};
std::uintptr_t g_window = 0;
int g_window_error = 0;
int g_window_order = 0;
}  // namespace start_probe

namespace {

using start_probe::g_order;
using start_probe::g_window;

// The app's package, from /proc/self/cmdline (an app's process is named by
// it): the external files folder without asking Java, which no initialiser
// can.
std::string Package() {
    char buf[256] = {};
    const int fd = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return std::string();
    const ssize_t n = read(fd, buf, sizeof buf - 1);
    close(fd);
    return n > 0 ? std::string(buf) : std::string();
}

struct PlainInitialiser {
    PlainInitialiser() {
        const int order = ++g_order;
        __android_log_print(g_window ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR, "bof3x",
                            "probe: initialiser %d: a plain initialiser (no priority, linked first) %s 0x%llX "
                            "(reserved by initialiser %d, errno %d)",
                            order, g_window ? "finds the window at" : "finds NO window:",
                            static_cast<unsigned long long>(g_window), start_probe::g_window_order,
                            start_probe::g_window_error);
        const std::string file = "/storage/emulated/0/Android/data/" + Package() + "/files/runs/probe_guard_at_load";
        if (access(file.c_str(), F_OK) == 0) {
            __android_log_print(ANDROID_LOG_INFO, "bof3x", "probe: %s is there: reading BOF3X_HOME at load",
                                file.c_str());
            char v[16];
            bof3::os::GetEnv("BOF3X_HOME", v, sizeof v);   // the guard ends the process here
            __android_log_print(ANDROID_LOG_ERROR, "bof3x", "probe: the guard did NOT stop a read at load");
        }
    }
};
PlainInitialiser g_plain;

std::string Env(const char* name) {
    char v[1024];
    const std::uint32_t n = bof3::os::GetEnv(name, v, sizeof v);
    return n > 0 && n < sizeof v ? std::string(v, n) : std::string("(unset)");
}

}  // namespace

void bof3::StateHash_Flush() {}   // the probe has no state hash (statehash.cpp is not linked)

std::string bof3x::AndroidHome() {
    const char* p = SDL_GetAndroidExternalStoragePath();
    if (!p || !*p) bof3::Fatal("probe: SDL_GetAndroidExternalStoragePath gave no folder (%s)", SDL_GetError());
    std::string home(p);
    while (home.size() > 1 && home.back() == '/') home.pop_back();
    return home;
}

int bof3::ExeHostMain(int argc, char** argv) {
    std::error_code ec;
    const std::string cwd = std::filesystem::current_path(ec).string();
    const char* names[] = {"BOF3X_HOME", "BOF3X_LAUNCHER", "BOF3X_EXEIMAGE", "BOF3X_PROBE_EXIT", "BOF3X_API",
                           "BOF3_GAME_DIR"};
    std::string env;
    for (const char* n : names) env += std::string(" ") + n + "=" + Env(n);
    char line[2048];
    std::snprintf(line, sizeof line,
                  "probe: ExeHostMain reached (argc %d, argv[0] %s): the window 0x%llX, the environment set %d, "
                  "the working folder %s;%s",
                  argc, argc > 0 ? argv[0] : "?", static_cast<unsigned long long>(g_window),
                  bof3::os::EnvironmentIsSet() ? 1 : 0, cwd.c_str(), env.c_str());
    Log("%s", line);
    bof3::os::SystemLog(false, line);
    if (Env("BOF3X_PROBE_FATAL") == "1") Fatal("probe: a Fatal after the start, as BOF3X_PROBE_FATAL=1 asks");
    const int code = std::atoi(Env("BOF3X_PROBE_EXIT").c_str());
    LogFlush();
    bof3::os::EndProcess(code);
}
