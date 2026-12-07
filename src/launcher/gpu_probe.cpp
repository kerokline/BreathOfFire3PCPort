#include "launcher/gpu_probe.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

namespace bof3x {

namespace {

struct Answer {
    bool asked = false;
    std::string why;
    double ms = -1;
};
Answer g_answers[3];

// SDL's name for the driver, and the shader form the game has for it
// (src/render/render_sdlgpu.cpp, kShaders: DXBC rows for Direct3D 12, SPIR-V
// rows for Vulkan).
struct Driver {
    const char* name;
    SDL_GPUShaderFormat format;
};
Driver DriverOf(Api api) {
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
        a.why = "This computer has no " + label + " device that the game can use.";
        return a;
    }
    // The game's question (render_sdlgpu.cpp, CreateDeviceWith): the shader
    // form, the driver, and depth clamping declined - the game draws with
    // depth clip on - so that a device without Vulkan's depthClamp (the
    // Raspberry Pi 4's V3D) is not refused here and taken by the game.
    const Uint64 t0 = SDL_GetPerformanceCounter();
    bool can = false;
    if (const SDL_PropertiesID props = SDL_CreateProperties()) {
        SDL_SetBooleanProperty(props, driver.format == SDL_GPU_SHADERFORMAT_DXBC ? SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN
                                                                                : SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN,
                               true);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
        SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver.name);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
        can = SDL_GPUSupportsProperties(props);
        SDL_DestroyProperties(props);
    }
    a.ms = static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
           static_cast<double>(SDL_GetPerformanceFrequency());
    if (!video_was_up) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    if (!can) a.why = "This computer has no " + label + " device that the game can use.";
    // One line for the log of a start: SDL's answer and what the question cost.
    std::fprintf(stderr, "bof3x-launcher: %s %s on this computer (SDL's driver %s, asked in %.0f ms%s%s)\n", label.c_str(),
                 can ? "can start" : "cannot start", driver.name, a.ms, can ? "" : ": ", can ? "" : SDL_GetError());
    return a;
}

Answer& AnswerOf(Api api) {
    Answer& a = g_answers[static_cast<int>(api)];
    if (!a.asked) {
        if (api == Api::kD3d11) a.asked = true;
        else a = Ask(api);
    }
    return a;
}

}  // namespace

std::string GpuApiWhyNot(Api api) { return AnswerOf(api).why; }

double GpuApiAskedMs(Api api) { return AnswerOf(api).ms; }

}  // namespace bof3x
