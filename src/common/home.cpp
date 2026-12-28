#include "common/home.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <cstdint>

#include "os/env.h"
#include "os/file.h"
#include "os/text.h"

#if defined(__ANDROID__)
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_system.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

#include "common/fatal.h"
#endif

namespace bof3x {
namespace {

// The system's own separator: a backslash on Windows, as these names were
// always built, so every name below is the same there; a slash on POSIX, where
// a backslash is a character of a name (docs/linux-round.md, C4).
constexpr wchar_t kSep = static_cast<wchar_t>(std::filesystem::path::preferred_separator);

bool IsDirectory(const std::wstring& path) { return bof3::os::IsDirectory(path.c_str()); }

bool IsFile(const std::wstring& path) { return bof3::os::IsFile(path.c_str()); }

// A variable of the environment, whole however long; empty when unset.
std::wstring EnvWhole(const wchar_t* name) {
    const std::uint32_t need = bof3::os::GetEnvW(name, nullptr, 0);
    if (need == 0) return std::wstring();
    std::wstring v(need + 1, L'\0');
    const std::uint32_t n = bof3::os::GetEnvW(name, v.data(), static_cast<std::uint32_t>(v.size()));
    if (n == 0 || n >= v.size()) return std::wstring();
    v.resize(n);
    return v;
}

#if defined(__APPLE__)
// The home on macOS after BOF3X_HOME (docs/macos-round.md seam 15, call 3):
// the program is in bof3x.app, which is not a place to write, and a
// downloaded app may run from a folder that cannot be written. So
// RECOMPLAUNCHER_DATA, the data folder RecompLauncher gives the program it
// starts, else ~/Library/Application Support/bof3x. The folder is made when
// it is not there; when it cannot be made, the path all the same, and each
// write into it says that it failed. Empty only with no HOME.
std::wstring MacHome() {
    std::wstring home;
    if (const std::wstring data = EnvWhole(L"RECOMPLAUNCHER_DATA"); !data.empty()) {
        std::error_code ec;
        const std::filesystem::path full = std::filesystem::absolute(std::filesystem::path(data), ec).lexically_normal();
        home = ec ? data : full.wstring();
    } else {
        const std::wstring user = EnvWhole(L"HOME");
        if (user.empty()) return std::wstring();
        home = (std::filesystem::path(user) / L"Library" / L"Application Support" / L"bof3x").lexically_normal().wstring();
    }
    while (home.size() > 1 && home.back() == L'/') home.pop_back();
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(home), ec);
    return home;
}
#endif

}  // namespace

std::wstring HomeDir() {
    std::wstring home;
    if (const std::wstring env = EnvWhole(L"BOF3X_HOME"); !env.empty()) {
        std::error_code ec;
        const std::filesystem::path full = std::filesystem::absolute(std::filesystem::path(env), ec).lexically_normal();
        home = ec ? env : full.wstring();
    } else {
#if defined(__ANDROID__)
        // Not the folder of /proc/self/exe: that is the system's app_process64.
        home = AndroidHome();
#elif defined(__APPLE__)
        home = MacHome();
        if (home.empty()) return std::wstring();
#else
        std::string self;
        if (!bof3::os::ExecutablePath(&self)) return std::wstring();
        home = bof3::os::ToWide(self.c_str());
        home = home.substr(0, home.find_last_of(L"\\/"));
#endif
    }
#if defined(_WIN32)
    while (home.size() > 3 && (home.back() == L'\\' || home.back() == L'/')) home.pop_back();
#else
    while (home.size() > 1 && home.back() == L'/') home.pop_back();
#endif
    return home;
}

std::wstring WritableDir(const void* module_inside) {
#if defined(__ANDROID__) || defined(__APPLE__)
    (void)module_inside;
    return HomeDir();
#else
    std::string self;
    const bool ok = module_inside ? bof3::os::ModulePath(module_inside, &self) : bof3::os::ExecutablePath(&self);
    if (!ok) return std::wstring();
    const std::filesystem::path p = bof3::os::PathOfUtf8(self.c_str());
    return p.empty() ? std::wstring() : p.parent_path().wstring();
#endif
}

#if defined(__ANDROID__)
std::wstring AndroidHome() {
    const char* const path = SDL_GetAndroidExternalStoragePath();
    if (!path || !*path)
        bof3::Fatal("The app cannot find its files folder, so the game cannot start. Make sure that the device storage "
                    "is available, then start the app again. (Android: Context.getExternalFilesDir(null) gave no "
                    "folder; SDL: %s; external storage state 0x%X.)",
                    SDL_GetError(), static_cast<unsigned>(SDL_GetAndroidExternalStorageState()));
    // A file made and removed: the folder takes a write (a mounted but
    // read-only storage answers here, not at the log's first line).
    const std::string probe = std::string(path) + "/.bof3x-write-test";
    std::FILE* const f = std::fopen(probe.c_str(), "wb");
    if (!f)
        bof3::Fatal("The app cannot write to its files folder %s, so the game cannot start. Make sure that the device "
                    "storage is available, then start the app again. (Android: fopen of a test file errno %d, %s; "
                    "external storage state 0x%X.)",
                    path, errno, std::strerror(errno), static_cast<unsigned>(SDL_GetAndroidExternalStorageState()));
    std::fclose(f);
    std::remove(probe.c_str());
    return bof3::os::ToWide(path);
}

std::wstring AndroidNoInstall(const std::wstring& home) {
    // HomeGameDefault's and HomeCacheDefault's tests, on the home given.
    if (IsDirectory(home + kSep + L"game" + kSep + L"DAT") && IsFile(home + kSep + L"cache" + kSep + L"manifest.toml"))
        return std::wstring();
    return L"There is no game install in " + home +
           L": copy the game folder, the cache folder and bof3x.ini from the install on your computer to this folder.";
}
#endif

std::wstring HomeGameDefault() {
    const std::wstring home = HomeDir();
    if (home.empty()) return std::wstring();
    const std::wstring game = home + kSep + L"game";
    return IsDirectory(game + kSep + L"DAT") ? game : std::wstring();
}

std::wstring HomeCacheDefault() {
    const std::wstring home = HomeDir();
    if (home.empty()) return std::wstring();
    const std::wstring cache = home + kSep + L"cache";
    return IsFile(cache + kSep + L"manifest.toml") ? cache : std::wstring();
}

std::wstring HomeInPlaceFolder() {
    const std::wstring home = HomeDir();
    if (home.empty()) return std::wstring();
    std::ifstream f(std::filesystem::path(home + kSep + L"sources.toml"), std::ios::binary);
    if (!f) return std::wstring();
    std::string path, line;
    bool in_row = false, path_ok = false, in_place = false;
    auto row_done = [&]() -> std::wstring {
        if (!(in_row && path_ok && in_place && !path.empty())) return std::wstring();
        std::wstring p = bof3::os::ToWide(path.c_str());
        if (!std::filesystem::path(p).is_absolute()) p = home + kSep + p;
        return p;
    };
    while (std::getline(f, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        const std::size_t b = line.find_first_not_of(" \t");
        if (b == std::string::npos || line[b] == '#') continue;
        line.erase(0, b);
        if (line[0] == '[') {
            if (const std::wstring got = row_done(); !got.empty()) return got;
            in_row = line == "[[source]]";
            path.clear();
            path_ok = in_place = false;
            continue;
        }
        if (!in_row) continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        const std::size_t v = value.find_first_not_of(" \t");
        value = v == std::string::npos ? std::string() : value.substr(v);
        if (key == "play_in_place") {
            in_place = value == "true";
        } else if (key == "path") {
            path.clear();
            path_ok = value.size() >= 2 && value.front() == '"' && value.back() == '"';
            for (std::size_t i = 1; path_ok && i + 1 < value.size(); ++i) {
                char c = value[i];
                if (c == '"') {
                    path_ok = false;   // a second string, or a quote not escaped: not one path
                } else if (c == '\\') {
                    ++i;               // the escaped character, never the closing quote
                    c = i + 1 < value.size() ? value[i] : '\0';
                    if (c == '"' || c == '\\') path += c;
                    else path_ok = false;
                } else {
                    path += c;
                }
            }
        }
    }
    return row_done();
}

}  // namespace bof3x
