// render_backend.h: BOF3X_RENDER_API read once, and each call handed to the
// backend it names. A switch and no table of function pointers: the two
// backends are known at build time.
#include "render/render_backend.h"

#include <cstring>

#include "hook/log.h"
#include "os/os.h"
#include "render/render_d3d11.h"
#include "render/render_sdlgpu.h"

namespace render {
namespace {

bool g_api_read;
Api g_api = Api::kD3d11;

}  // namespace

const char* ApiName(Api api) { return api == Api::kSdlGpu ? "sdlgpu" : "d3d11"; }

Api ApiWanted() {
    if (g_api_read) return g_api;
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_RENDER_API", text, sizeof text);
    if (n == 0 || (n < sizeof text && std::strcmp(text, "d3d11") == 0)) {
        g_api = Api::kD3d11;
    } else if (n < sizeof text && std::strcmp(text, "sdlgpu") == 0) {
#ifdef _WIN32
        bof3::Fatal("BOF3X_RENDER_API=sdlgpu: this build has no SDL GPU backend yet (docs/sdl-gpu-round.md: Linux first); "
                    "unset it for Direct3D 11");
#else
        g_api = Api::kSdlGpu;
#endif
    } else {
        bof3::Fatal("BOF3X_RENDER_API=%s: d3d11 or sdlgpu", n < sizeof text ? text : "...");
    }
    g_api_read = true;
    bof3::Log("render: API %s (BOF3X_RENDER_API%s)", ApiName(g_api), n == 0 ? " unset" : "");
    return g_api;
}

#ifdef _WIN32
#define BOF3X_BACKEND(call) return d3d11::call
#else
#define BOF3X_BACKEND(call)                                \
    do {                                                   \
        if (ApiWanted() == Api::kSdlGpu) return sdlgpu::call; \
        return d3d11::call;                                \
    } while (0)
#endif

void InitBackend(const Options& options) {
    ApiWanted();
    BOF3X_BACKEND(Init(options));
}
void SweepReleased() { BOF3X_BACKEND(SweepReleased()); }
U TargetWidth() { BOF3X_BACKEND(TargetWidth()); }
U TargetHeight() { BOF3X_BACKEND(TargetHeight()); }
U TargetScale() { BOF3X_BACKEND(TargetScale()); }
void RequestScale(U k) { BOF3X_BACKEND(RequestScale(k)); }
void SetRescaleHook(void (*hook)(U k)) { BOF3X_BACKEND(SetRescaleHook(hook)); }
bool SaveFrame(const wchar_t* path) { BOF3X_BACKEND(SaveFrame(path)); }
#ifndef _WIN32
bool PresentMovie(const MoviePicture& picture) { BOF3X_BACKEND(PresentMovie(picture)); }
#endif

}  // namespace render
