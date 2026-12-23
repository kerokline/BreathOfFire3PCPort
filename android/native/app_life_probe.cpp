// The app's life probe for Android (docs/android-round.md, wave N1, unit N1-a;
// seam 9). No game data and no game code but the two headers the game's own
// window and renderer use for the app's life on Android:
//   src/game/platform/app_life.h      what each of SDL's application events
//                                     does (game_window.cpp's event watch)
//   src/render/sdlgpu_surface.h       the swap chain's claim renewed after a
//                                     pause, nothing shown with no surface
//                                     (render_sdlgpu.cpp's WindowTexture)
// around a loop paced as the game's is (magic_080.cpp: the message step's
// SDL_PumpEvents, a deadline of 33.334 ms a tick on a clock that stops while
// the app is in the background, as game_clock.cpp's does), which clears the
// swap chain to a colour that follows the tick, and an SDL audio stream fed
// silence by a callback, as sound_sdl.cpp's is, whose requests are counted.
//
// Every line goes to logcat under the tag bof3x-life: each application event
// (with the tick, the clock and the thread it arrived on), each acquire and
// what came of it, the tick and the audio count every 30 ticks, a pump that
// waited, and the end.
//
// It runs until the system ends it: SDL_EVENT_QUIT or SDL_EVENT_TERMINATING
// end the loop as the game's window ends the game, and the end line says so.

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <android/log.h>
#include <unistd.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>

#include "game/platform/app_life.h"
#include "input/pad_android.h"
#include "render/sdlgpu_surface.h"

namespace {

constexpr const char* kTag = "bof3x-life";

void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Say(const char* fmt, ...) {
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    __android_log_write(ANDROID_LOG_INFO, kTag, text);
}

void SdlLog(void*, int category, SDL_LogPriority priority, const char* message) {
    __android_log_print(priority >= SDL_LOG_PRIORITY_WARN ? ANDROID_LOG_WARN : ANDROID_LOG_INFO, kTag, "SDL(%d): %s", category,
                        message);
}

// game_clock.cpp's clock in small: milliseconds since the start, stopped
// between Pause and Resume by moving the start forward.
struct Clock {
    Uint64 start = SDL_GetTicksNS();
    Uint64 paused_at = 0;   // 0: running
    double NowMs() const {
        const Uint64 now = paused_at ? paused_at : SDL_GetTicksNS();
        return static_cast<double>(now - start) / 1e6;
    }
    bool Pause() {
        if (paused_at) return false;
        paused_at = SDL_GetTicksNS();
        return true;
    }
    void Resume() {
        if (!paused_at) return;
        start += SDL_GetTicksNS() - paused_at;
        paused_at = 0;
    }
};

Clock g_clock;
bool g_clock_held = false;
Uint64 g_tick = 0;
std::atomic<bool> g_end{false};
std::atomic<Uint64> g_audio_frames{0};
SDL_ThreadID g_main_thread = 0;
render::android_surface::State g_surface;

// game_window.cpp's watch, for the events the life acts on.
bool SDLCALL Watch(void*, SDL_Event* e) {
    const app_life::Life life = app_life::Of(e->type);
    const unsigned long long thread = static_cast<unsigned long long>(SDL_GetCurrentThreadID());
    const char* on = SDL_GetCurrentThreadID() == g_main_thread ? "the loop's thread" : "another thread";
    if (life.act == app_life::Act::kNone) {
        if (e->type == SDL_EVENT_QUIT) {
            Say("life: SDL_EVENT_QUIT at tick %llu (thread %llu, %s): the loop ends", static_cast<unsigned long long>(g_tick),
                thread, on);
            g_end = true;
        } else if (e->type == SDL_EVENT_WINDOW_FOCUS_GAINED || e->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            Say("life: %s at tick %llu (thread %llu, %s)",
                e->type == SDL_EVENT_WINDOW_FOCUS_GAINED ? "SDL_EVENT_WINDOW_FOCUS_GAINED" : "SDL_EVENT_WINDOW_FOCUS_LOST",
                static_cast<unsigned long long>(g_tick), thread, on);
        }
        return true;
    }
    Say("life: %s at tick %llu, clock %.0f ms (thread %llu, %s)", life.name, static_cast<unsigned long long>(g_tick),
        g_clock.NowMs(), thread, on);
    switch (life.act) {
    case app_life::Act::kHold:
        g_clock_held = g_clock.Pause();
        Say("life: the clock stopped at %.0f ms", g_clock.NowMs());
        break;
    case app_life::Act::kGoOn:
        if (g_clock_held) g_clock.Resume();
        g_clock_held = false;
        Say("life: the clock goes on from %.0f ms", g_clock.NowMs());
        break;
    case app_life::Act::kEnd:
        if (g_clock_held) g_clock.Resume();
        g_clock_held = false;
        g_end = true;
        break;
    default:
        break;
    }
    return true;
}

// sound_sdl.cpp's shape: a callback stream. Silence; each request counted.
void SDLCALL Feed(void*, SDL_AudioStream* stream, int additional, int) {
    static const Uint8 zeros[4096] = {};
    int left = additional;
    while (left > 0) {
        const int n = left < static_cast<int>(sizeof zeros) ? left : static_cast<int>(sizeof zeros);
        SDL_PutAudioStreamData(stream, zeros, n);
        left -= n;
    }
    g_audio_frames += static_cast<Uint64>(additional / 4);   // S16 stereo: 4 bytes a frame
}

struct Gpu {
    SDL_GPUDevice* device = nullptr;
    SDL_Window* window = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    unsigned acquires = 0;
};

// render_sdlgpu.cpp's SetPresentMode, VSYNC.
bool SwapchainParameters(Gpu& g) {
    if (!SDL_SetGPUSwapchainParameters(g.device, g.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC)) {
        Say("Fatal: SDL_SetGPUSwapchainParameters: %s", SDL_GetError());
        return false;
    }
    return true;
}

// One frame: render_sdlgpu.cpp's WindowTexture on Android, then a clear.
// False on a fault the game would stop on.
bool Frame(Gpu& g) {
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.device);
    if (!cmd) {
        Say("Fatal: SDL_AcquireGPUCommandBuffer: %s", SDL_GetError());
        return false;
    }
    ++g.acquires;
    const unsigned long long tick = static_cast<unsigned long long>(g_tick);
    SDL_GPUTexture* texture = nullptr;
    Uint32 w = 0, h = 0;
    switch (render::android_surface::BeforeAcquire(g_surface, g.device, g.window)) {
    case render::android_surface::Ready::kNoSurface:
        Say("acquire %u at tick %llu: the window has no native window: nothing shown", g.acquires, tick);
        SDL_SubmitGPUCommandBuffer(cmd);
        return true;
    case render::android_surface::Ready::kFailed:
        Say("Fatal: SDL_ClaimWindowForGPUDevice (the surface given back): %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(cmd);
        return false;
    case render::android_surface::Ready::kClaimed: {
        if (!SwapchainParameters(g)) return false;
        const SDL_GPUTextureFormat f = SDL_GetGPUSwapchainTextureFormat(g.device, g.window);
        Say("acquire %u at tick %llu: the window claimed again (claim %u, native window %p), swap chain format %d%s", g.acquires,
            tick, g_surface.claims, render::android_surface::NativeWindow(g.window), static_cast<int>(f),
            f == g.format ? "" : " - NOT the first claim's");
        if (f != g.format) {
            Say("Fatal: the swap chain's format changed from %d to %d", static_cast<int>(g.format), static_cast<int>(f));
            SDL_CancelGPUCommandBuffer(cmd);
            return false;
        }
        break;
    }
    case render::android_surface::Ready::kYes:
        break;
    }
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, g.window, &texture, &w, &h)) {
        if (render::android_surface::SurfaceGone(g.window)) {
            Say("acquire %u at tick %llu: failed as the surface went (%s): nothing shown", g.acquires, tick, SDL_GetError());
            SDL_SubmitGPUCommandBuffer(cmd);
            return true;
        }
        Say("Fatal: SDL_WaitAndAcquireGPUSwapchainTexture: %s", SDL_GetError());
        SDL_CancelGPUCommandBuffer(cmd);
        return false;
    }
    if (!texture) {
        Say("acquire %u at tick %llu: no texture (SDL: the surface lost, or the window hidden): nothing shown", g.acquires, tick);
    } else {
        Say("acquire %u at tick %llu: %u x %u", g.acquires, tick, w, h);
        SDL_GPUColorTargetInfo target = {};
        target.texture = texture;
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        const float t = static_cast<float>(g_tick % 90) / 90.0f;
        target.clear_color = {t, 0.25f, 1.0f - t, 1.0f};
        target.store_op = SDL_GPU_STOREOP_STORE;
        if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr)) SDL_EndGPURenderPass(pass);
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        Say("Fatal: SDL_SubmitGPUCommandBuffer: %s", SDL_GetError());
        return false;
    }
    return true;
}

}  // namespace

int main(int, char**) {
    SDL_SetLogOutputFunction(SdlLog, nullptr);
    g_main_thread = SDL_GetCurrentThreadID();
    Say("== bof3x app life probe (docs/android-round.md N1-a; android/native/app_life_probe.cpp), pid %d, loop thread %llu",
        static_cast<int>(getpid()), static_cast<unsigned long long>(g_main_thread));
    if (const char* why = app_life::Prepare()) {
        Say("Fatal: %s", why);
        return 1;
    }
    Say("hints: SDL_ANDROID_BLOCK_ON_PAUSE %s, orientations \"%s\"",
        SDL_GetHintBoolean(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, true) ? "on" : "off", SDL_GetHint(SDL_HINT_ORIENTATIONS));
    // The pad's mapping, added before SDL lists the pads, as pad_sdl.cpp adds it.
    const int mapped = bof3x::input::AddAndroidPadMappings();
    Say("pad: the Android pad mappings: %d%s%s", mapped, mapped < 0 ? " - " : "", mapped < 0 ? SDL_GetError() : "");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        Say("Fatal: SDL_Init: %s", SDL_GetError());
        return 1;
    }
    if (!SDL_AddEventWatch(&Watch, nullptr) || !SDL_AddEventWatch(&render::android_surface::Watch, &g_surface.paused)) {
        Say("Fatal: SDL_AddEventWatch: %s", SDL_GetError());
        return 1;
    }
    Gpu g;
    // As game_window.cpp's Create: 640 x 480, resizable, the display's pixels.
    g.window = SDL_CreateWindow("bof3x life probe", 640, 480, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!g.window) {
        Say("Fatal: SDL_CreateWindow: %s", SDL_GetError());
        return 1;
    }
    {
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);
        g.device = SDL_CreateGPUDeviceWithProperties(props);
        SDL_DestroyProperties(props);
    }
    if (!g.device) {
        Say("Fatal: SDL_CreateGPUDeviceWithProperties: %s", SDL_GetError());
        return 1;
    }
    if (!SDL_ClaimWindowForGPUDevice(g.device, g.window)) {
        Say("Fatal: SDL_ClaimWindowForGPUDevice: %s", SDL_GetError());
        return 1;
    }
    render::android_surface::Claimed(g_surface, g.window);
    if (!SwapchainParameters(g)) return 1;
    g.format = SDL_GetGPUSwapchainTextureFormat(g.device, g.window);
    Say("gpu: driver %s, swap chain format %d, native window %p", SDL_GetGPUDeviceDriver(g.device), static_cast<int>(g.format),
        render::android_surface::NativeWindow(g.window));

    const SDL_AudioSpec spec = {SDL_AUDIO_S16LE, 2, 48000};
    SDL_AudioStream* audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &Feed, nullptr);
    if (audio && SDL_ResumeAudioStreamDevice(audio))
        Say("audio: driver %s, a stream of silence playing", SDL_GetCurrentAudioDriver());
    else
        Say("audio: none (%s): the count below stays 0", SDL_GetError());

    // magic_080.cpp's loop in small: the message step, the deadline on the
    // clock, a frame drawn when the pass is early, the tick.
    constexpr double kPeriodMs = 1000.0 / 30.0;
    constexpr double kMaxDebtMs = 500.0;   // DIV-0034
    double base = g_clock.NowMs() + kPeriodMs;
    Uint64 frames = 0;
    bool ok = true;
    while (ok && !g_end) {
        const Uint64 before = SDL_GetTicksNS();
        SDL_PumpEvents();   // the message step: where a pause waits
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        const Uint64 waited_ms = (SDL_GetTicksNS() - before) / 1000000;
        if (waited_ms >= 100)
            Say("pump: waited %llu ms at tick %llu; clock %.0f ms", static_cast<unsigned long long>(waited_ms),
                static_cast<unsigned long long>(g_tick), g_clock.NowMs());
        if (g_end) break;
        double now = g_clock.NowMs();
        double deadline = base + static_cast<double>(frames) * kPeriodMs;
        if (now - deadline > kMaxDebtMs) {
            Say("debt: the deadline %.0f ms behind the clock at tick %llu: restarted", now - deadline,
                static_cast<unsigned long long>(g_tick));
            base = now + kPeriodMs;
            frames = 0;
            deadline = base;
        }
        if (now < deadline) ok = Frame(g);
        while (g_clock.NowMs() < deadline) SDL_Delay(1);
        ++frames;
        ++g_tick;
        if (g_tick % 30 == 0)
            Say("tick %llu, clock %.0f ms, audio frames asked %llu", static_cast<unsigned long long>(g_tick), g_clock.NowMs(),
                static_cast<unsigned long long>(g_audio_frames.load()));
    }
    Say("end: the loop left at tick %llu (%s); claims made again %u", static_cast<unsigned long long>(g_tick),
        ok ? "a quit or a termination" : "a fault above", g_surface.claims);
    if (audio) SDL_DestroyAudioStream(audio);
    SDL_ReleaseWindowFromGPUDevice(g.device, g.window);
    SDL_DestroyGPUDevice(g.device);
    SDL_DestroyWindow(g.window);
    SDL_Quit();
    Say("end: SDL is down; main returns %d", ok ? 0 : 1);
    return ok ? 0 : 1;
}
