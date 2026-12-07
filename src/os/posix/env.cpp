#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os environment on Linux: getenv, /proc/self/exe, dladdr. See os/env.h.

#include "os/env.h"
#include "os/os.h"

#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <errno.h>
#include <sys/syscall.h>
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

bool ExecutablePath(std::string* utf8) {
    char path[4096];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
    if (n <= 0) return false;
    utf8->assign(path, static_cast<std::size_t>(n));
    return true;
}

bool ModulePath(const void* inside, std::string* utf8, std::uintptr_t* base) {
    Dl_info info;
    if (dladdr(inside, &info) && info.dli_fname && info.dli_fname[0] == '/') {
        *utf8 = info.dli_fname;
        if (base) *base = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
        return true;
    }
    if (base) *base = 0;
#if defined(__ANDROID__)
    // The code is always in a library there (libmain.so, which dladdr names
    // as base.apk!/lib/<abi>/libmain.so); the program is the system's
    // app_process64, not ours (N1-f).
    return false;
#else
    return ExecutablePath(utf8);   // the code is in the program itself
#endif
}

std::uint32_t ThreadId() { return static_cast<std::uint32_t>(syscall(SYS_gettid)); }
std::uint32_t ProcessId() { return static_cast<std::uint32_t>(getpid()); }

std::uint32_t LastError() { return static_cast<std::uint32_t>(errno); }

}  // namespace bof3::os
