#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os environment on Linux: getenv, /proc/self/exe, dladdr; on macOS
// _NSGetExecutablePath and pthread_threadid_np. See os/env.h.

#include "os/env.h"
#include "os/text.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <errno.h>
#if defined(__APPLE__)
#include <cstdint>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <string>
#else
#include <sys/syscall.h>
#endif
#include <unistd.h>

#if defined(__ANDROID__)
#include "os/android.h"
#include "os/thread.h"

#include <android/log.h>
#include <atomic>
#include <cstdio>
#endif

namespace bof3::os {

#if defined(__ANDROID__)
// The environment's guard (os/android.h): every static initialiser of the
// library runs in the activity's onCreate, before SDL_main, so a read there
// would find nothing of the settings the start sets later. A read before the
// start says the environment is set is a stop by name, to the system log (the
// game's log is not open that early), with Fatal's code 3.
namespace {
constinit std::atomic<bool> g_envSet{false};

void RefuseEarlyRead(const char* name) noexcept {
    if (g_envSet.load(std::memory_order_acquire)) return;
    char text[512];
    std::snprintf(text, sizeof text,
                  "FATAL: os::GetEnv(\"%s\") was asked before the start set the environment "
                  "(hook/android_start.cpp; os/android.h). On Android every static initialiser runs in the activity's "
                  "onCreate, before SDL_main: a setting read there is not the player's. Read it after the start.",
                  name ? name : "(null)");
    SystemLog(true, text);
    EndProcess(3);
}
}  // namespace

void EnvironmentSetDone() noexcept { g_envSet.store(true, std::memory_order_release); }

bool EnvironmentIsSet() noexcept { return g_envSet.load(std::memory_order_acquire); }

void SystemLog(bool fatal, const char* text) noexcept {
    __android_log_write(fatal ? ANDROID_LOG_FATAL : ANDROID_LOG_INFO, "bof3x", text ? text : "");
}
#endif

std::uint32_t GetEnv(const char* name, char* buf, std::uint32_t cap) {
#if defined(__ANDROID__)
    RefuseEarlyRead(name);
#endif
    const char* v = std::getenv(name);
    if (!v) return 0;
    const std::size_t n = std::strlen(v);
    if (n + 1 > cap) return static_cast<std::uint32_t>(n + 1);
    std::memcpy(buf, v, n + 1);
    return static_cast<std::uint32_t>(n);
}

std::uint32_t GetEnvW(const wchar_t* name, wchar_t* buf, std::uint32_t cap) {
#if defined(__ANDROID__)
    if (!g_envSet.load(std::memory_order_acquire)) RefuseEarlyRead(ToUtf8(name).c_str());
#endif
    const char* v = std::getenv(ToUtf8(name).c_str());
    if (!v) return 0;
    const std::wstring w = ToWide(v);
    if (w.size() + 1 > cap) return static_cast<std::uint32_t>(w.size() + 1);
    std::memcpy(buf, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
    return static_cast<std::uint32_t>(w.size());
}

#if defined(__APPLE__)
// macOS (docs/macos-round.md 1.3, seam 4): no /proc/self/exe. dyld's own word
// for the program's path, _NSGetExecutablePath, which may hold a link or a
// "." part as the program was started; realpath makes it the file's own, as
// the link /proc/self/exe holds is on Linux.
bool ExecutablePath(std::string* utf8) {
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);   // the size it needs, its NUL counted
    if (size == 0) return false;
    std::string asked(size, '\0');
    if (_NSGetExecutablePath(asked.data(), &size) != 0) return false;
    char real[PATH_MAX];
    if (!realpath(asked.c_str(), real)) return false;
    utf8->assign(real);
    return true;
}
#else
bool ExecutablePath(std::string* utf8) {
    char path[4096];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
    if (n <= 0) return false;
    utf8->assign(path, static_cast<std::size_t>(n));
    return true;
}
#endif

bool ModulePath(const void* inside, std::string* utf8, std::uintptr_t* base) {
    Dl_info info{};
    if (!dladdr(inside, &info)) {
        if (base) *base = 0;
        return false;
    }
    if (base) *base = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
    if (info.dli_fname && info.dli_fname[0] == '/') {
        *utf8 = info.dli_fname;
        return true;
    }
    if (info.dli_fname && info.dli_fname[0] != '\0') {
        char real[PATH_MAX];
        if (realpath(info.dli_fname, real)) {
            *utf8 = real;
            return true;
        }
    }
#if defined(__ANDROID__)
    // The code is always in a library there (libmain.so, which dladdr names
    // as base.apk!/lib/<abi>/libmain.so); the program is the system's
    // app_process64, not ours (N1-f).
    return false;
#else
    return ExecutablePath(utf8);   // the code is in the program itself
#endif
}

std::uint32_t UserHomeDir(char* buf, std::uint32_t cap) {
#if defined(__ANDROID__)
    (void)buf;
    (void)cap;
    return 0;
#else
    return GetEnv("HOME", buf, cap);
#endif
}

#if defined(__APPLE__)
// macOS: the thread's system-wide number (pthread_threadid_np, what the
// system's tools show), its low 32 bits. Not syscall(SYS_gettid): Darwin's
// SYS_gettid is another call (a thread's user and group), and syscall() is
// deprecated there.
std::uint32_t ThreadId() {
    std::uint64_t id = 0;
    pthread_threadid_np(pthread_self(), &id);
    return static_cast<std::uint32_t>(id);
}
#else
std::uint32_t ThreadId() { return static_cast<std::uint32_t>(syscall(SYS_gettid)); }
#endif
std::uint32_t ProcessId() { return static_cast<std::uint32_t>(getpid()); }

std::uint32_t LastError() { return static_cast<std::uint32_t>(errno); }

}  // namespace bof3::os
