#include "launcher/gpu_probe.h"

#include <SDL3/SDL.h>
#ifndef _WIN32
#include "os/env.h"
#include "os/process.h"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace bof3x {

namespace {

struct Answer {
    bool asked = false;
    std::string why;
    double ms = -1;
};
#if defined(__APPLE__)
Answer g_answers[4];   // by Api, kMetal the fourth (config.h)
#else
Answer g_answers[3];
#endif

// SDL's name for the driver, and the shader form the game has for it
// (src/render/render_sdlgpu.cpp, kShaders: DXBC rows for Direct3D 12, SPIR-V
// rows for Vulkan, MSL rows for Metal on a Mac).
struct Driver {
    const char* name;
    SDL_GPUShaderFormat format;
};
Driver DriverOf(Api api) {
#if defined(__APPLE__)
    if (api == Api::kMetal) return Driver{"metal", SDL_GPU_SHADERFORMAT_MSL};
#endif
    return api == Api::kD3d12 ? Driver{"direct3d12", SDL_GPU_SHADERFORMAT_DXBC}
                              : Driver{"vulkan", SDL_GPU_SHADERFORMAT_SPIRV};
}

bool DriverBuilt(const char* name) {
    for (int i = 0; i < SDL_GetNumGPUDrivers(); ++i)
        if (const char* have = SDL_GetGPUDriver(i); have && !std::strcmp(have, name)) return true;
    return false;
}

Answer Ask(Api api) {
    Answer a;
    a.asked = true;
    const std::string label = ConfigApiLabel(api);
#ifndef _WIN32
    if (api == Api::kD3d12) {
        a.why = "Direct3D 12 is on Windows only.";
        return a;
    }
#endif
    const Driver driver = DriverOf(api);
    if (!DriverBuilt(driver.name)) {
        a.why = "This build does not have " + label + ".";
        return a;
    }
    // SDL answers only with its video up (SDL_GPUSelectBackend). A start with
    // no window has none: bring it up for the question alone.
    const bool video_was_up = SDL_WasInit(SDL_INIT_VIDEO) != 0;
    if (!video_was_up && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        a.why = "No compatible " + label + " device found.";
        return a;
    }
    // The game's question (render_sdlgpu.cpp, CreateDeviceWith): the shader
    // form, the driver, and depth clamping declined - the game draws with
    // depth clip on - so that a device without Vulkan's depthClamp (the
    // Raspberry Pi 4's V3D) is not refused here and taken by the game.
    const Uint64 t0 = SDL_GetPerformanceCounter();
    bool can = false;
    if (const SDL_PropertiesID props = SDL_CreateProperties()) {
#if defined(__APPLE__)
        // Metal's PrepareDriver takes a device asked for with MSL or metallib
        // (SDL_gpu_metal.m, METAL_PrepareDriver).
        SDL_SetBooleanProperty(props, driver.format == SDL_GPU_SHADERFORMAT_MSL    ? SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN
                                      : driver.format == SDL_GPU_SHADERFORMAT_DXBC ? SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN
                                                                                   : SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN,
                               true);
#else
        SDL_SetBooleanProperty(props, driver.format == SDL_GPU_SHADERFORMAT_DXBC ? SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN
                                                                                : SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN,
                               true);
#endif
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
        SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver.name);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
        can = SDL_GPUSupportsProperties(props);
        SDL_DestroyProperties(props);
    }
    a.ms = static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
           static_cast<double>(SDL_GetPerformanceFrequency());
    if (!video_was_up) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    if (!can) a.why = "No compatible " + label + " device found.";
    // One line for the log of a start: SDL's answer and what the question cost.
    std::fprintf(stderr, "bof3x-launcher: %s %s on this computer (SDL's driver %s, asked in %.0f ms%s%s)\n", label.c_str(),
                 can ? "can start" : "cannot start", driver.name, a.ms, can ? "" : ": ", can ? "" : SDL_GetError());
    return a;
}

#if !defined(_WIN32) && BOF3X_D3D11   // a build with no Direct3D 11 (config.h) asks DXVK nothing
// Direct3D 11 off Windows is DXVK-native's, and DXVK asks Vulkan for more than
// SDL does: the feature depthClamp, which the Raspberry Pi 4's V3DV does not
// have, and no software device (llvmpipe) while a hardware one is present
// (DXVK b1a1c99a, dxvk_device_info.cpp's depthClamp row and
// dxvk_instance.cpp's SkipCpuDevices). An SDL question cannot give DXVK's
// answer, so DXVK is asked itself: the libraries the game links, from this
// launcher's folder (the game's RUNPATH is $ORIGIN, and the game is the
// program beside this one), and D3D11CreateDevice as the game calls it for
// its device (render_d3d11.cpp: a hardware device, BGRA support, levels
// 11_0, 10_1, 10_0), with no device and no context asked back. DXVK then
// makes the device, lets it go, and returns S_FALSE (d3d11_main.cpp,
// D3D11InternalCreateDeviceAndSwapChain's end), so nothing of DXVK's is held
// here. The names below are DXVK-native's own (include/native/windows/
// windows_base.h: HRESULT int32_t, UINT uint32_t; d3dcommon.h and d3d11.h for
// the numbers); no Windows header is included for one call.
using CreateDeviceFn = std::int32_t (*)(void* adapter, int driver_type, void* software, std::uint32_t flags,
                                        const int* levels, std::uint32_t level_count, std::uint32_t sdk_version,
                                        void** device, int* level, void** context);
constexpr int kDriverHardware = 1;              // D3D_DRIVER_TYPE_HARDWARE
constexpr std::uint32_t kBgraSupport = 0x20;    // D3D11_CREATE_DEVICE_BGRA_SUPPORT
constexpr std::uint32_t kSdkVersion = 7;        // D3D11_SDK_VERSION
constexpr int kLevels[] = {0xb000, 0xa100, 0xa000};   // D3D_FEATURE_LEVEL_11_0, 10_1, 10_0

// A variable set for DXVK's question when the environment does not have it,
// and taken out again after it. DXVK reads each when its libraries load
// (the log's level and file) or when it makes its DXGI factory (the window
// layer): set before the load, removed after the unload.
struct EnvForQuestion {
    const char* name;
    bool set = false;
    EnvForQuestion(const char* n, const char* value) : name(n) {
        if (bof3::os::GetEnv(name, nullptr, 0) == 0) set = bof3::os::SetEnv(name, value);
    }
    ~EnvForQuestion() {
        if (set) bof3::os::SetEnv(name, nullptr);
    }
    EnvForQuestion(const EnvForQuestion&) = delete;
    EnvForQuestion& operator=(const EnvForQuestion&) = delete;
};

Answer AskDxvk() {
    Answer a;
    a.asked = true;
    const std::string label = ConfigApiLabel(Api::kD3d11);
    std::string dir;
    if (bof3::os::ExecutablePath(&dir)) dir.erase(dir.find_last_of('/') + 1);
    else dir.clear();
    const Uint64 t0 = SDL_GetPerformanceCounter();
    std::string detail;
    bool can = false;
    {
        // The game's window layer (render_d3d11.cpp sets the same when it is
        // unset: DXVK makes no DXGI factory without one); DXVK's error lines
        // only, on stderr with the launcher's own; no log file in the working
        // folder (DXVK_LOG_PATH=none, DXVK's util/log/log.cpp).
        const EnvForQuestion wsi("DXVK_WSI_DRIVER", "SDL3");
        const EnvForQuestion level("DXVK_LOG_LEVEL", "error");
        const EnvForQuestion path("DXVK_LOG_PATH", "none");
        // DXGI first: libdxvk_d3d11.so.0 needs libdxvk_dxgi.so.0, and a library
        // loaded by its path finds that need only among the libraries already
        // loaded (this program's RUNPATH serves its own needs, not those of a
        // library it loads).
        SDL_SharedObject* dxgi = SDL_LoadObject((dir + "libdxvk_dxgi.so.0").c_str());
        SDL_SharedObject* d3d11 = dxgi ? SDL_LoadObject((dir + "libdxvk_d3d11.so.0").c_str()) : nullptr;
        if (!d3d11) {
            detail = SDL_GetError();
            a.why = "The DXVK files did not load.";
        } else if (const auto create = reinterpret_cast<CreateDeviceFn>(SDL_LoadFunction(d3d11, "D3D11CreateDevice")); !create) {
            detail = SDL_GetError();
            a.why = "The DXVK files did not load.";
        } else {
            const std::int32_t hr = create(nullptr, kDriverHardware, nullptr, kBgraSupport, kLevels,
                                           static_cast<std::uint32_t>(sizeof kLevels / sizeof kLevels[0]), kSdkVersion,
                                           nullptr, nullptr, nullptr);
            can = hr >= 0;   // S_FALSE: the device was made and let go
            if (!can) {
                static constexpr char kHex[] = "0123456789ABCDEF";
                const std::uint32_t code = static_cast<std::uint32_t>(hr);   // the HRESULT's bits, as Windows prints one
                detail = "D3D11CreateDevice returned 0x";
                for (int shift = 28; shift >= 0; shift -= 4) detail += kHex[(code >> shift) & 0xF];
                a.why = "No compatible " + label + " device found.";
            }
        }
        if (d3d11) SDL_UnloadObject(d3d11);
        if (dxgi) SDL_UnloadObject(dxgi);
    }
    a.ms = static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
           static_cast<double>(SDL_GetPerformanceFrequency());
    std::fprintf(stderr, "bof3x-launcher: %s %s on this computer (DXVK's libdxvk_d3d11.so.0, asked in %.0f ms%s%s)\n",
                 label.c_str(), can ? "can start" : "cannot start", a.ms, can ? "" : ": ", detail.c_str());
    return a;
}
#endif

Answer& AnswerOf(Api api) {
    Answer& a = g_answers[static_cast<int>(api)];
    if (!a.asked) {
#ifdef _WIN32
        // Windows: Microsoft's Direct3D 11, which the launcher does not ask about.
        if (api == Api::kD3d11) a.asked = true;
        else a = Ask(api);
#elif BOF3X_D3D11
        a = api == Api::kD3d11 ? AskDxvk() : Ask(api);
#else
        // A build with no Direct3D 11 (BOF3X_D3D11 0, config.h): no DXVK to ask.
        if (api == Api::kD3d11) {
            a.asked = true;
            a.why = "This build has no Direct3D 11.";
            std::fprintf(stderr, "bof3x-launcher: Direct3D 11 cannot start (this build has none: BOF3X_D3D11 off)\n");
        } else {
            a = Ask(api);
        }
#endif
    }
    return a;
}

}  // namespace

std::string GpuApiWhyNot(Api api) { return AnswerOf(api).why; }

double GpuApiAskedMs(Api api) { return AnswerOf(api).ms; }

}  // namespace bof3x
