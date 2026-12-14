// The game's start on Android (docs/android-round.md section 8.4, "the
// one-process start", and seams 2 to 5 of section 1.3).
//
// On a computer the game is two processes: bof3x-launcher reads bof3x.ini,
// sets the environment and starts bof3x with fork and execve. An app is one
// process that the system starts: SDL's activity (android/app,
// org.bof3x.app.Bof3xActivity, a subclass of SDL's) loads libSDL3.so and
// libmain.so - the game - in its onCreate, and calls SDL_main below on a
// thread of its own. So SDL_main runs the launcher's own windowless start
// steps here, in this process, and then the game's start (hook/exe_host_posix.cpp,
// bof3::ExeHostMain), in this order:
//
//   1. (Before SDL_main, at the library's load: the window and the image are
//      mapped by the library's first constructor, exe_host_posix.cpp
//      PreInitFirst; seam 3.)
//   2. The command line: none, or "--run <name>", which the activity's
//      getArguments() makes of the intent's extra bof3x.run (the harness's
//      road, `am start -S -W -n <app>/org.bof3x.app.Bof3xActivity --es
//      bof3x.run <name>`). Anything else is refused.
//   3. The home (bof3x::AndroidHome, the app's external files folder), set as
//      BOF3X_HOME; with a run, the exit file <home>/runs/<name>.exit set, so
//      that every end from here writes its code there (os/android.h).
//   3b. RecompLauncher's session: the intent's extra RL_SESSION, which
//      RecompLauncher for Android gives where a computer's gives the
//      environment variable (the Recomp Achievements SDK's docs/SPEC.md,
//      "On Android"), set as RL_SESSION, so the launcher's steps see the
//      session as they do on a computer (config.cpp: achievements=recomp is
//      given to the game only under one). Its value is a key for one start
//      and is never logged. A run file's RL_SESSION wins.
//   4. With a run, the run file <home>/runs/<name>.env: NAME=VALUE lines, set
//      in the environment before the launcher's steps, so they win over
//      bof3x.ini as the environment wins on a computer. Then the environment
//      is said to be set (os::EnvironmentSetDone): before this, os::GetEnv
//      stops the process by name (the guard, os/android.h).
//   5. The log opened (LogOpen: <home>/bof3x.log, unit N1-f's), then the low
//      fence's three word ranges laid and logged; a home with no install
//      stops here with common/home.h AndroidNoInstall's sentence.
//   6. The launcher's steps with no window, as `bof3x-launcher --no-config`
//      runs them (src/launcher/ui/main.cpp): StartFindGame, StartReadSettings
//      with no dialog, StartApply - which end in setenv, so every reader of
//      the environment in the game works as it does on a computer. Their lines
//      to standard error go to the log (os::StdioRelayStart). Direct3D is
//      refused by the API check, so api= goes to the game as Vulkan.
//   6b. The system bars: BOF3X_ANDROID_BARS (0 or 1; the launcher's steps
//      set it from bof3x.ini's android_bars=, and a run file's wins), given
//      to the activity (Bof3xActivity.nativeSetBars), which shows or hides
//      them. The activity read the ini itself before SDL's surface was made;
//      this is the last word, with the environment's.
//   7. BOF3X_LAUNCHER=1, and the game folder as the working folder.
//   8. The game's start, bof3::ExeHostMain, which does not return: it ends
//      the process with std::_Exit, or Fatal ends it with os::EndProcess(3),
//      and both write the exit file first.
//
// No fork, no execve, no launcher window and no second program. A refusal of
// the launcher's steps (StartDie) is a Fatal here: in the log, in the system
// log, and the exit file's code 3.
#if !defined(__ANDROID__)
#error "hook/android_start.cpp is the Android build's alone (docs/android-round.md 8.4)"
#endif

#include "hook/android_start.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <jni.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include "common/home.h"
#include "hook/log.h"
#include "hook/window_layout.h"
#include "launcher/config.h"
#include "launcher/start.h"
#include "os/addr_window.h"
#include "os/android.h"
#include "os/env.h"
#include "os/process.h"
#include "os/text.h"

namespace {

using bof3::Fatal;
using bof3::Log;

// A line of the start: to the log, and to the system log, which a tool reads
// while the log's own place is not yet known.
void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Say(const char* fmt, ...) {
    char text[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    Log("start       %s", text);
    bof3::os::SystemLog(false, text);
}

// A line the launcher's steps wrote to standard output or error (step 6).
void RelayLine(const char* line) {
    Log("start       %s", line);
    bof3::os::SystemLog(false, line);
}

// --- 2. The command line ----------------------------------------------------

// A run's name names two files in <home>/runs: letters, digits, '_', '-' and
// '.', not first, at most 64. No separator and no "..", so the name cannot
// reach outside the folder.
bool RunNameOk(const char* name) {
    const std::size_t n = std::strlen(name);
    if (n == 0 || n > 64 || name[0] == '.') return false;
    for (std::size_t i = 0; i < n; ++i) {
        const char c = name[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                        c == '-' || c == '.';
        if (!ok) return false;
    }
    return true;
}

// argv[0] is SDL's "app_process"; after it, what Bof3xActivity.getArguments()
// gives (android/app): nothing, or "--run" and the extra's value.
std::string RunName(int argc, char** argv) {
    if (argc <= 1) return std::string();
    if (argc == 3 && std::strcmp(argv[1], "--run") == 0) {
        if (!RunNameOk(argv[2]))
            Fatal("start: the run name \"%s\" is not correct. Use 1 to 64 letters, digits, '_', '-' or '.', and do not "
                  "start it with '.'.",
                  argv[2]);
        return argv[2];
    }
    std::string got;
    for (int i = 1; i < argc; ++i) got += std::string(i > 1 ? " " : "") + (argv[i] ? argv[i] : "");
    Fatal("start: the activity gave the arguments \"%s\". The start takes no arguments, or \"--run <name>\" "
          "(Bof3xActivity.getArguments, from the extra bof3x.run).",
          got.c_str());
}

// --- 4. The run file --------------------------------------------------------

// What a run file may not set, and why: each is the start's own, or has no
// meaning on a device.
struct Refused {
    const char* name;
    const char* why;
};
constexpr Refused kRefused[] = {
    {"BOF3X_HOME", "the home is the app's own folder, and the start sets BOF3X_HOME to it"},
    {"BOF3X_IMAGEBASE",
     "the library's first constructor places the image at 0x400000 before any setting exists (seam 3)"},
    {"BOF3X_ASLR", "the library's base is always the system's choice on Android (seam 5)"},
    {"BOF3X_SHOT_WAIT", "no tool on the device can release a frozen shot; use BOF3X_SHOT_DIR alone"},
    {"BOF3X_LAUNCHER", "the start sets it"},
    {"BOF3X_HANDOFF", "there is no launcher to hand over to on Android"},
};

bool NameChar(char c, bool first) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || (!first && c >= '0' && c <= '9');
}

// The file's NAME=VALUE lines set in the environment, in the file's order.
// A line that is empty or starts with '#' is skipped; a CR before the new line
// is dropped. The value is the rest of the line as it is, as the environment
// holds it. Returns the names set, for the log.
std::vector<std::string> ReadRunFile(const std::string& path) {
    std::ifstream f(std::filesystem::path(path), std::ios::binary);
    if (!f)
        Fatal("start: the run file %s cannot be opened. A run named by the extra bof3x.run needs its file of "
              "NAME=VALUE lines in the runs folder of the home.",
              path.c_str());
    std::vector<std::string> names;
    std::set<std::string> seen;
    std::string line;
    unsigned number = 0;
    while (std::getline(f, line)) {
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find('=');
        std::string name = eq == std::string::npos ? std::string() : line.substr(0, eq);
        bool ok = !name.empty();
        for (std::size_t i = 0; ok && i < name.size(); ++i) ok = NameChar(name[i], i == 0);
        if (!ok)
            Fatal("start: %s line %u is not NAME=VALUE (a name of letters, digits and '_', not first a digit): \"%s\"",
                  path.c_str(), number, line.c_str());
        for (const Refused& r : kRefused)
            if (name == r.name) Fatal("start: %s line %u sets %s. A run cannot set it: %s.", path.c_str(), number, r.name, r.why);
        if (!seen.insert(name).second)
            Fatal("start: %s line %u sets %s a second time. Set each name once.", path.c_str(), number, name.c_str());
        if (!bof3::os::SetEnv(name.c_str(), line.c_str() + eq + 1))
            Fatal("start: %s line %u: the system did not set %s (errno %u)", path.c_str(), number, name.c_str(),
                  bof3::os::LastError());
        names.push_back(name);
    }
    if (f.bad()) Fatal("start: the run file %s could not be read to its end", path.c_str());
    return names;
}

// --- 6. The launcher's steps ------------------------------------------------

// The API check (config.h ConfigSetApiCheck): the launcher on a computer asks
// SDL and DXVK (launcher/gpu_probe.cpp); here the answer is the build's. The
// Android build has no Direct3D, so api=d3d11 and api=d3d12 go to the game as
// the default, Vulkan (ConfigApiDefault), with the reason said in the log.
// Vulkan is not asked here: the game's SDL GPU start says why a device
// refuses it (render_sdlgpu.cpp).
std::string ApiWhyNot(bof3x::Api api) {
    if (api == bof3x::Api::kD3d11) return "This build has no Direct3D 11 (Android).";
    if (api == bof3x::Api::kD3d12) return "Android has no Direct3D 12.";
    return std::string();
}

std::string EnvText(const char* name) {
    char v[1024];
    const std::uint32_t n = bof3::os::GetEnv(name, v, sizeof v);
    return n > 0 && n < sizeof v ? std::string(v, n) : std::string();
}

// --- 6b. The system bars ------------------------------------------------------

// BOF3X_ANDROID_BARS to the activity: Bof3xActivity.nativeSetBars(boolean),
// on SDL_main's thread (SDL attaches it to the VM). A probe's activity is the
// same class, but only the game's start calls this.
void GiveBars() {
    const std::string bars = EnvText("BOF3X_ANDROID_BARS");
    if (!bars.empty() && bars != "0" && bars != "1")
        Fatal("start: BOF3X_ANDROID_BARS is \"%s\". Use 0 (the system bars hidden) or 1 (shown).", bars.c_str());
    const bool shown = bars == "1";
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (env == nullptr || activity == nullptr)
        Fatal("start: SDL gives no %s for the system bars (%s)", env == nullptr ? "JNI environment" : "activity",
              SDL_GetError());
    jclass cls = env->GetObjectClass(activity);
    jmethodID set = cls != nullptr ? env->GetMethodID(cls, "nativeSetBars", "(Z)V") : nullptr;
    if (set != nullptr) env->CallVoidMethod(activity, set, shown ? JNI_TRUE : JNI_FALSE);
    const bool failed = set == nullptr || env->ExceptionCheck();
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();   // to the system log
        env->ExceptionClear();
    }
    if (cls != nullptr) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    if (failed)
        Fatal("start: the activity's nativeSetBars(boolean) cannot be called (android/app Bof3xActivity); the "
              "system log has the Java exception");
    Say("the system bars are %s (BOF3X_ANDROID_BARS=%s; bof3x.ini android_bars=)", shown ? "shown" : "hidden",
        bars.empty() ? "(not set)" : bars.c_str());
}

// Step 3b: the intent's string extra RL_SESSION, or empty. Through JNI on
// SDL_main's thread, before the environment is said to be set (os::GetEnv is
// not used). The value is not logged: it is the key of one start.
std::string IntentSession() {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (env == nullptr || activity == nullptr)
        Fatal("start: SDL gives no %s for the intent's RL_SESSION (%s)",
              env == nullptr ? "JNI environment" : "activity", SDL_GetError());
    std::string value;
    bool failed = false;
    jclass cls = env->GetObjectClass(activity);
    jmethodID get_intent = cls != nullptr ? env->GetMethodID(cls, "getIntent", "()Landroid/content/Intent;") : nullptr;
    jobject intent = get_intent != nullptr ? env->CallObjectMethod(activity, get_intent) : nullptr;
    failed = cls == nullptr || get_intent == nullptr || env->ExceptionCheck();
    if (!failed && intent != nullptr) {
        jclass icls = env->GetObjectClass(intent);
        jmethodID get_extra =
            icls != nullptr ? env->GetMethodID(icls, "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;") : nullptr;
        jstring key = env->NewStringUTF("RL_SESSION");
        jstring got = get_extra != nullptr && key != nullptr
                          ? static_cast<jstring>(env->CallObjectMethod(intent, get_extra, key))
                          : nullptr;
        failed = icls == nullptr || get_extra == nullptr || key == nullptr || env->ExceptionCheck();
        if (!failed && got != nullptr) {
            const char* text = env->GetStringUTFChars(got, nullptr);
            if (text != nullptr) {
                value = text;
                env->ReleaseStringUTFChars(got, text);
            } else
                failed = true;
        }
        if (got != nullptr) env->DeleteLocalRef(got);
        if (key != nullptr) env->DeleteLocalRef(key);
        if (icls != nullptr) env->DeleteLocalRef(icls);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();   // to the system log
        env->ExceptionClear();
    }
    if (intent != nullptr) env->DeleteLocalRef(intent);
    if (cls != nullptr) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    if (failed)
        Fatal("start: the intent's extra RL_SESSION cannot be read (Activity.getIntent, Intent.getStringExtra); the "
              "system log has the Java exception");
    return value;
}

}  // namespace

// The launcher's refusals (launcher/start.h: each main defines StartDie): a
// Fatal, with the launcher's own sentence. The kind is not read: on Android
// RecompLauncher reads no exit code of ours (DIV-0263 is the desktop's).
[[noreturn]] void bof3x::StartDie(const std::wstring& message, StartRefusal) {
    Fatal("start: %s", bof3::os::ToUtf8(message.c_str()).c_str());
}

int main(int argc, char* argv[]) {
    // 2. The command line.
    const std::string run = RunName(argc, argv);

    // 3. The home, and the run's exit file.
    // AndroidHome (common/home.h, unit N1-f) stops with its own sentence when
    // the system gives no folder or the folder takes no write.
    const std::wstring home_w = bof3x::AndroidHome();
    const std::string home = bof3::os::ToUtf8(home_w.c_str());
    if (!bof3::os::SetEnv("BOF3X_HOME", home.c_str()))
        Fatal("start: the system did not set BOF3X_HOME (errno %u)", bof3::os::LastError());
    const std::string runs = home + "/runs/";
    // The runs folder is made by the app, on every start: a folder that adb's
    // shell makes in the app's external files folder is the shell's, and the
    // app cannot write its exit file there (measured on the emulator, API 35:
    // errno 13). A harness starts the app once with no run before its first
    // run, then pushes run files into this folder (docs/android-round.md 8.4).
    {
        std::error_code made;
        std::filesystem::create_directories(std::filesystem::path(runs), made);
        if (made && !run.empty())
            Fatal("start: the runs folder %s cannot be made (%s)", runs.c_str(), made.message().c_str());
    }
    if (!run.empty() && !bof3::os::ExitFileSet((runs + run + ".exit").c_str()))
        Fatal("start: the exit file %s%s.exit cannot be made ready (errno %u)", runs.c_str(), run.c_str(),
              bof3::os::LastError());

    // 3b. RecompLauncher's session, from the intent (a run file's wins: step 4).
    const std::string session = IntentSession();
    if (!session.empty() && !bof3::os::SetEnv("RL_SESSION", session.c_str()))
        Fatal("start: the system did not set RL_SESSION (errno %u)", bof3::os::LastError());

    // 4. The run file, then the environment is set.
    std::vector<std::string> run_names;
    if (!run.empty()) run_names = ReadRunFile(runs + run + ".env");
    bof3::os::EnvironmentSetDone();

    // 5. The log (<home>/bof3x.log: LogOpen reads BOF3X_HOME), then the low
    // fence's three word ranges, logged (N1-f: the whole [64 KB, 4 GB) of the
    // computer's builds starves the runtime's own 32-bit maps on Android, so
    // the first constructor lays none; hook/exe_host_posix.cpp PreInit).
    bof3::LogOpen(reinterpret_cast<void*>(&bof3::LogOpen));
    {
        namespace wl = bof3::window_layout;
        static constexpr wl::Range kFenced[] = {{wl::kFenceLo, wl::kRoom.hi}, wl::kTokens, wl::kArena};
        for (const wl::Range& r : kFenced) {
            bof3::os::Fenced f;
            bof3::os::FenceRange(r.lo, r.hi, &f);
            Log("%s", bof3::os::FenceReport(r.lo, r.hi, f).c_str());
        }
    }
    Say("Android: the home is %s; %s", home.c_str(),
        run.empty() ? "no run (a player's start)" : ("the run " + run + ", its exit file " + runs + run + ".exit").c_str());
    Say("RecompLauncher's session: %s", session.empty() ? "none (the intent has no RL_SESSION)"
                                                         : "the intent's RL_SESSION (its key not logged)");
    if (!run.empty()) {
        std::string set;
        for (const std::string& n : run_names) set += " " + n + "=" + EnvText(n.c_str());
        Say("the run file %s%s.env set %zu variables:%s", runs.c_str(), run.c_str(), run_names.size(), set.c_str());
    }

    // 6. The launcher's steps, with no window (bof3x-launcher --no-config).
    if (!bof3::os::StdioRelayStart(&RelayLine))
        Fatal("start: the launcher's lines cannot be sent to the log (errno %u)", bof3::os::LastError());
    bof3x::ConfigSetApiCheck(&ApiWhyNot);
    std::wstring named;
    {
        wchar_t env[1024];
        const std::uint32_t n = bof3::os::GetEnvW(L"BOF3_GAME_DIR", env, 1024);
        if (n > 0 && n < 1024) named = env;
    }
    // Call 4 of docs/android-round.md: a home with no install stops with one
    // sentence that says what to copy where (common/home.h AndroidNoInstall;
    // the launcher's own sentence names the Sources page, which is not on
    // Android). A run that names its game folder (BOF3_GAME_DIR) is not asked.
    if (named.empty())
        if (const std::wstring why = bof3x::AndroidNoInstall(home_w); !why.empty()) bof3x::StartDie(why);
    std::wstring game_dir, exe;
    const bool exe_read = bof3x::StartFindGame(named, false, &game_dir, &exe);
    bof3x::Config cfg;
    const std::wstring ini = home_w +bof3x::StartSep(L"\\bof3x.ini");
    bof3x::StartReadSettings(ini, game_dir, named, false, exe_read, 0, cfg);   // want_dialog 0: no page, no set-up
    bof3x::StartApply(game_dir, cfg, false, exe_read);
    bof3::os::StdioRelayStop();

    // 6b. The system bars.
    GiveBars();

    // 7. Started by the launcher's steps, in the game folder.
    if (!bof3::os::SetEnv("BOF3X_LAUNCHER", "1"))
        Fatal("start: the system did not set BOF3X_LAUNCHER (errno %u)", bof3::os::LastError());
    std::error_code ec;
    std::filesystem::current_path(std::filesystem::path(game_dir), ec);
    if (ec)
        Fatal("start: the game folder %s cannot be the working folder (%s)", bof3::os::ToUtf8(game_dir.c_str()).c_str(),
              ec.message().c_str());
    Say("the launcher's steps are done: the game folder %s, bof3x.ini %s; the game starts in this process",
        bof3::os::ToUtf8(game_dir.c_str()).c_str(), bof3::os::ToUtf8(ini.c_str()).c_str());

    // 8. The game's start. The command line is the program's name alone, as
    // the launcher passes no argument after it.
    char name[] = "bof3x";
    char* game_argv[] = {name, nullptr};
    bof3::ExeHostMain(1, game_argv);
    Fatal("start: bof3::ExeHostMain returned; it ends the process itself");
}
