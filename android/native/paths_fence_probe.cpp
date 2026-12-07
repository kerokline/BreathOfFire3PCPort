// The paths and fence probe (docs/android-round.md, wave N1, unit N1-f; seams
// 7 and 8 and the API seam): libmain.so of the app flavour pathsFenceProbe,
// which runs the tree's own code for those seams inside an app's process, not
// copies of it:
//
//   the home         common/home.cpp AndroidHome, HomeDir, AndroidNoInstall
//   the log          hook/log.cpp LogOpen in the home, Log, and a last Fatal
//                    (BOF3X_SELFTEST_ONLY: no message box), which must reach
//                    logcat as well as the log
//   a file           written, read, and moved by os/posix/file_move.cpp
//                    MoveFileKeep (its way logged) and MoveFileReplace; a raw
//                    link() in the home, for the filesystem's answer
//   the module       os/posix/env.cpp ModulePath (dladdr), os/posix/module.cpp
//                    ModuleImage and ModuleBuildId, the build id hashed as
//                    snapshot.cpp's EnsureBuild does on Android; whether the
//                    module's path opens as a file; ExecutablePath
//   /proc            os/posix/memory.cpp MemQuery (/proc/self/maps), how many
//                    processes /proc shows, os/posix/running.cpp ProgramsRunning
//   the fence        os/posix/addr_window.cpp FenceRange and FenceReport over
//                    the ranges <home>/probe_mode names (all: [64 KB, 4 GB),
//                    the default; words: the window's open ranges; none),
//                    and then the Java runtime made to allocate large objects
//                    and collect, to see whether it still can
//
// Every line goes to logcat (tag bof3x) and, once the home is known, to
// <home>/bof3x.log. No game code and no game data: the image is not mapped.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_system.h>

#include <android/log.h>
#include <dirent.h>
#include <fcntl.h>
#include <jni.h>
#include <sys/stat.h>
#include <sys/system_properties.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "common/home.h"
#include "common/sha256.h"
#include "hook/log.h"
#include "os/addr_window.h"
#include "os/os.h"
#include "os/android.h"
#include "os/running.h"

// What the probe links of hook/ without the rest of the engine: log.cpp's
// Fatal flushes the state hash, which this program does not have.
namespace bof3 {
void StateHash_Flush() {}
}  // namespace bof3

namespace {

bool g_log_open = false;
const auto g_t0 = std::chrono::steady_clock::now();

void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Say(const char* fmt, ...) {
    char buf[1000];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    // logcat always; the log once it is open (before that, Log writes to
    // logcat itself, so the line is not sent twice).
    if (g_log_open) __android_log_write(ANDROID_LOG_INFO, "bof3x", buf);
    bof3::Log("probe: %8.1f ms %s", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - g_t0).count(), buf);
}

std::string Text(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}

const char* Way(int w) { return w == 0 ? "renameat2" : w == 1 ? "link and unlink" : w == 2 ? "claim and rename" : "none"; }

const char* Moved(bof3::os::MoveResult r) {
    switch (r) {
    case bof3::os::MoveResult::Moved: return "Moved";
    case bof3::os::MoveResult::TargetExists: return "TargetExists";
    case bof3::os::MoveResult::NoSource: return "NoSource";
    default: return "Failed";
    }
}

void ProbeFiles(const std::wstring& home) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(home) / "probe";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    Say("files: folder %s made (%s)", dir.c_str(), ec ? ec.message().c_str() : "ok");
    const fs::path a = dir / "a.txt", b = dir / "b.txt", c = dir / "c.txt";
    {
        std::ofstream f(a, std::ios::binary);
        f << "written by the paths and fence probe\n";
    }
    Say("files: a.txt read back: '%s'", Text(a).c_str());
    // A raw hard link: what the filesystem says of links.
    errno = 0;
    const int linked = link(a.c_str(), (dir / "a.link").c_str());
    const int link_errno = errno;
    Say("files: link(a.txt, a.link): %s (errno %d, %s)", linked == 0 ? "made" : "refused", link_errno,
        std::strerror(link_errno));
    if (linked == 0) unlink((dir / "a.link").c_str());
    // MoveFileKeep onto a free name, then onto a taken one, then the replacing form.
    bof3::os::MoveResult r = bof3::os::MoveFileKeep(a, b);
    Say("files: MoveFileKeep(a.txt, b.txt): %s by way %d (%s); b.txt reads '%s'; a.txt %s", Moved(r),
        bof3::os::MoveFileKeepWay(), Way(bof3::os::MoveFileKeepWay()), Text(b).c_str(),
        fs::exists(a) ? "still there" : "gone");
    {
        std::ofstream f(c, std::ios::binary);
        f << "c\n";
    }
    r = bof3::os::MoveFileKeep(b, c);
    Say("files: MoveFileKeep(b.txt, c.txt) with c.txt there: %s by way %d (%s); c.txt reads '%s'; b.txt %s", Moved(r),
        bof3::os::MoveFileKeepWay(), Way(bof3::os::MoveFileKeepWay()), Text(c).c_str(),
        fs::exists(b) ? "still there" : "gone");
    for (int start = 1; start <= 2; ++start) {   // the later ways on their own
        const fs::path from = dir / ("w" + std::to_string(start) + ".txt"), to = dir / ("w" + std::to_string(start) + "-moved.txt");
        {
            std::ofstream f(from, std::ios::binary);
            f << "way " << start << "\n";
        }
        bof3::os::MoveFileKeepStartAt(start);
        r = bof3::os::MoveFileKeep(from, to);
        Say("files: MoveFileKeep from way %d: %s by way %d (%s); the target reads '%s'", start, Moved(r),
            bof3::os::MoveFileKeepWay(), Way(bof3::os::MoveFileKeepWay()), Text(to).c_str());
    }
    bof3::os::MoveFileKeepStartAt(0);
    r = bof3::os::MoveFileReplace(b, c);
    Say("files: MoveFileReplace(b.txt, c.txt): %s; c.txt reads '%s'", Moved(r), Text(c).c_str());
}

void ProbeModule() {
    std::string path, exe;
    std::uintptr_t base = 0;
    const bool named = bof3::os::ModulePath(reinterpret_cast<const void*>(&ProbeModule), &path, &base);
    Say("module: ModulePath (dladdr): %s '%s', base 0x%llX", named ? "found" : "NOT found", path.c_str(),
        static_cast<unsigned long long>(base));
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    const int open_errno = errno;
    struct stat st {};
    if (fd >= 0) fstat(fd, &st);
    Say("module: its path opens as a file: %s (errno %d, %s; %lld bytes)", fd >= 0 ? "yes" : "no", fd >= 0 ? 0 : open_errno,
        fd >= 0 ? "-" : std::strerror(open_errno), static_cast<long long>(st.st_size));
    if (fd >= 0) close(fd);
    bof3::os::ModuleImageInfo image;
    if (bof3::os::ModuleImage(reinterpret_cast<const void*>(&ProbeModule), &image))
        Say("module: ModuleImage (dl_iterate_phdr): base 0x%llX, extent 0x%llX, %u LOAD parts",
            static_cast<unsigned long long>(image.base), static_cast<unsigned long long>(image.extent),
            static_cast<unsigned>(image.parts.size()));
    else
        Say("module: ModuleImage: NOT found");
    std::string id, sha;
    const bool has = bof3::os::ModuleBuildId(reinterpret_cast<const void*>(&ProbeModule), &id);
    if (has) bof3x::Sha256HexBytes(id.data(), id.size(), sha);
    Say("module: ModuleBuildId: %s (%u hex digits); hashed as snapshot.cpp's EnsureBuild hashes it: %s",
        has ? id.c_str() : "NONE", static_cast<unsigned>(id.size()), has ? sha.c_str() : "-");
    Say("module: ExecutablePath (/proc/self/exe): %s '%s'", bof3::os::ExecutablePath(&exe) ? "read" : "NOT read",
        exe.c_str());
}

void ProbeProc() {
    bof3::os::MemInfo m;
    const bool q = bof3::os::MemQuery(reinterpret_cast<const void*>(&ProbeProc), &m);
    Say("proc: MemQuery (/proc/self/maps) of our own code: %s, base 0x%llX, size 0x%llX, %s%s%s", q ? "read" : "NOT read",
        static_cast<unsigned long long>(m.base), static_cast<unsigned long long>(m.size), m.readable ? "r" : "-",
        m.writable ? "w" : "-", m.executable ? "x" : "-");
    unsigned seen = 0, comm_read = 0;
    const unsigned self = static_cast<unsigned>(getpid());
    bool self_seen = false;
    if (DIR* proc = opendir("/proc")) {
        for (const dirent* d; (d = readdir(proc)) != nullptr;) {
            if (!*d->d_name || std::strspn(d->d_name, "0123456789") != std::strlen(d->d_name)) continue;
            ++seen;
            if (static_cast<unsigned>(std::atoi(d->d_name)) == self) self_seen = true;
            const std::string comm = std::string("/proc/") + d->d_name + "/comm";
            const int fd = open(comm.c_str(), O_RDONLY | O_CLOEXEC);
            if (fd >= 0) {
                ++comm_read;
                close(fd);
            }
        }
        closedir(proc);
    }
    Say("proc: /proc lists %u processes (ours %s); the comm of %u of them opens", seen, self_seen ? "among them" : "NOT among them",
        comm_read);
    const std::string own = Text("/proc/self/comm");
    Say("proc: our comm '%s'; ProgramsRunning('%s') = %d; ProgramsRunning('system_server') = %d; "
        "ProgramsRunning('app_process64') = %d",
        own.c_str(), own.c_str(), bof3::os::ProgramsRunning(own.c_str()), bof3::os::ProgramsRunning("system_server"),
        bof3::os::ProgramsRunning("app_process64"));
}

// The Java runtime asked for large objects (each a large-object-space
// allocation: above its 12 KB threshold, from memory) and a collection.
void ProbeJava(const char* when) {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) {
        Say("java %s: no JNIEnv: %s", when, SDL_GetError());
        return;
    }
    constexpr int kCount = 96;
    jobject keep[kCount] = {};
    int made = 0, failed = 0;
    for (int i = 0; i < kCount; ++i) {
        jbyteArray a = env->NewByteArray(i % 2 ? (1 << 20) : (64 << 10));
        if (!a || env->ExceptionCheck()) {
            ++failed;
            env->ExceptionClear();
            continue;
        }
        keep[i] = env->NewGlobalRef(a);
        env->DeleteLocalRef(a);
        ++made;
    }
    for (int i = 0; i < kCount; ++i)
        if (keep[i]) env->DeleteGlobalRef(keep[i]);
    jclass sys = env->FindClass("java/lang/System");
    jmethodID gc = sys ? env->GetStaticMethodID(sys, "gc", "()V") : nullptr;
    if (gc) env->CallStaticVoidMethod(sys, gc);
    const bool threw = env->ExceptionCheck();
    if (threw) env->ExceptionClear();
    if (sys) env->DeleteLocalRef(sys);
    // And a Java string and a class load, which the runtime may place low.
    jclass cls = env->FindClass("java/util/concurrent/ConcurrentSkipListMap");
    const bool loaded = cls != nullptr && !env->ExceptionCheck();
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (cls) env->DeleteLocalRef(cls);
    Say("java %s: %d of %d large arrays (64 KB and 1 MB by turns) made and let go, %d refused (an exception); "
        "System.gc() %s; a class loaded: %s",
        when, made, kCount, failed, threw ? "threw" : "returned", loaded ? "yes" : "NO");
}

int ApiLevel() {
    char v[PROP_VALUE_MAX] = {};
    __system_property_get("ro.build.version.sdk", v);
    return std::atoi(v);
}

struct Span {
    std::uint64_t lo, hi;
};

void ProbeFence(const std::wstring& home) {
    std::string mode = Text(std::filesystem::path(home) / "probe_mode");
    if (mode.empty()) mode = "all";
    ProbeJava("before the fence");
    // The window's open ranges as native addresses read as words
    // (hook/window_layout.h: null to the room of ours, the code tokens, the
    // arena): where a word the rewrite missed would point.
    static const Span kWords[] = {{0x10000, 0x2000000}, {0x7C400000, 0x7C5D0000}, {0x80000000, 0x90000000}};
    static const Span kAll[] = {{0x10000, 0x100000000ull}};
    const Span* spans = mode == "words" ? kWords : kAll;
    const unsigned n = mode == "none" ? 0 : mode == "words" ? 3 : 1;
    Say("fence: mode '%s' (<home>/probe_mode: all, words or none); page %ld bytes", mode.c_str(), sysconf(_SC_PAGESIZE));
    for (unsigned i = 0; i < n; ++i) {
        bof3::os::Fenced f;
        const auto t0 = std::chrono::steady_clock::now();
        bof3::os::FenceRange(spans[i].lo, spans[i].hi, &f);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        Say("fence: FenceRange took %.1f ms", ms);
        const std::string report = bof3::os::FenceReport(spans[i].lo, spans[i].hi, f);
        std::size_t at = 0;
        while (at <= report.size()) {
            const std::size_t nl = report.find('\n', at);
            Say("%s", report.substr(at, nl == std::string::npos ? std::string::npos : nl - at).c_str());
            if (nl == std::string::npos) break;
            at = nl + 1;
        }
        // A word of the fenced range read: it must fault, by the signal. Not
        // done here (the probe has no handler); the window probe proved it.
    }
    ProbeJava("after the fence");
    SDL_Delay(1500);   // the runtime's own threads run a while beside the fence
    ProbeJava("after the fence and a pause");
}

}  // namespace

int main(int, char**) {
    setenv("BOF3X_SELFTEST_ONLY", "1", 1);   // log.cpp's Fatal: no message box
    Say("start: the paths and fence probe (N1-f), process %d, API %d", static_cast<int>(getpid()),
        ApiLevel());
    const std::wstring home = bof3x::AndroidHome();
    const std::string home8 = bof3::os::ToUtf8(home.c_str());
    Say("home: AndroidHome() = %s", home8.c_str());
    setenv("BOF3X_HOME", home8.c_str(), 1);
    bof3::os::EnvironmentSetDone();   // the environment's guard (os/android.h, N1-so): LogOpen reads BOF3X_HOME
    bof3::LogOpen(reinterpret_cast<void*>(&ProbeModule));
    g_log_open = std::filesystem::exists(std::filesystem::path(home) / "bof3x.log");
    Say("log: LogOpen in the home: %s", g_log_open ? "bof3x.log made" : "NOT made");
    Say("home: HomeDir() = %s", bof3::os::ToUtf8(bof3x::HomeDir().c_str()).c_str());
    Say("home: AndroidNoInstall: '%s'", bof3::os::ToUtf8(bof3x::AndroidNoInstall(home).c_str()).c_str());
    Say("home: SDL_GetAndroidInternalStoragePath = %s; external storage state 0x%X",
        SDL_GetAndroidInternalStoragePath() ? SDL_GetAndroidInternalStoragePath() : "(null)",
        static_cast<unsigned>(SDL_GetAndroidExternalStorageState()));
    ProbeFiles(home);
    ProbeModule();
    ProbeProc();
    ProbeFence(home);
    Say("end: every step ran; the last line is a Fatal, to show it reaches logcat and the log");
    bof3::LogFlush();
    bof3::Fatal("paths and fence probe: the end (a Fatal on purpose: it must be in logcat as well as in bof3x.log)");
}
