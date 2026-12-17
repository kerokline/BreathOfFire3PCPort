// Wave M1, unit M1-l (docs/macos-round.md): where the player's launcher finds
// its own files when it runs from bof3x.app. No game data.
//
// bundle_probe.sh builds this program twice, as a plain program and as
// Probe.app/Contents/MacOS/bundle_probe, and runs both. Each prints its path
// as the system gives it (_NSGetExecutablePath, then realpath), SDL's base
// path (SDL_GetBasePath: NSBundle's resourcePath, src/filesystem/cocoa in
// SDL 3.4.16, read), and the folder launcher/ui/tool_run.cpp's
// LauncherDataDir derives from the path alone (the same lines as there). The
// answer wanted: in the bundle both name Contents/Resources; plain, both name
// the program's folder.
#include <SDL3/SDL.h>
#include <mach-o/dyld.h>

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

std::string DirOf(const std::string& path) {
    const std::size_t cut = path.find_last_of('/');
    return cut == std::string::npos ? std::string() : path.substr(0, cut);
}

// tool_run.cpp's LauncherDataDir, on a narrow string.
std::string DataDir(const std::string& dir) {
    const std::string contents = DirOf(dir), app = DirOf(contents);
    const auto ends = [](const std::string& s, const std::string& tail) {
        return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
    };
    if (ends(dir, "/Contents/MacOS") && ends(app, ".app")) return contents + "/Resources";
    return dir;
}

}  // namespace

int main() {
    char raw[4096];
    std::uint32_t size = sizeof raw;
    if (_NSGetExecutablePath(raw, &size) != 0) {
        std::printf("_NSGetExecutablePath: the buffer is short (%u wanted)\n", size);
        return 1;
    }
    char real[PATH_MAX];
    const bool resolved = realpath(raw, real) != nullptr;
    std::printf("executable (_NSGetExecutablePath): %s\n", raw);
    std::printf("executable (realpath):             %s\n", resolved ? real : "(realpath failed)");
    const char* base = SDL_GetBasePath();
    std::printf("SDL_GetBasePath:                   %s\n", base ? base : SDL_GetError());
    const std::string ours = DataDir(DirOf(resolved ? real : raw));
    std::printf("LauncherDataDir's rule:            %s/\n", ours.c_str());
    const bool same = base && ours + "/" == base;
    std::printf("the two agree: %s\n", same ? "yes" : "NO");
    return same ? 0 : 2;
}
