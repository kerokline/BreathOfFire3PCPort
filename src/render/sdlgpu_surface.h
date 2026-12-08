// The SDL GPU backend's swap chain on Android (docs/android-round.md, seam 9;
// unit N1-a): a window whose surface goes away while the app is paused and
// comes back as another. Shared by render_sdlgpu.cpp's WindowTexture and the
// life probe (android/native/app_life_probe.cpp). Empty off Android.
//
// What SDL 3.4.16 does (read in its source, release-3.4.16):
//   - SDL_ClaimWindowForGPUDevice makes a VkSurfaceKHR on the window's
//     native window (Android_Vulkan_CreateSurface, which refuses a window
//     with none: "usually because of backgrounding") and a swap chain on it.
//   - The activity's surfaceDestroyed (Java's UI thread) clears
//     SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER and releases the native window;
//     surfaceChanged after a resume sets a new one. The VkSurfaceKHR keeps
//     the old one, which no longer shows anything.
//   - The Vulkan driver (src/gpu/vulkan/SDL_gpu_vulkan.c,
//     VULKAN_INTERNAL_AcquireSwapchainTexture): VK_ERROR_SURFACE_LOST_KHR at
//     an acquire or a present marks the surface to be made again at the
//     next acquire, and the acquire gives no texture and no error. Made again
//     from a window with no native window, or a swap chain made again on a
//     dead surface (VK_ERROR_OUT_OF_DATE_KHR), the acquire fails.
//
// So the claim is renewed here, not left to the driver's errors: the first
// acquire after a pause releases the window and claims it again (a new
// surface and a new swap chain on whatever native window the window has
// now), and an acquire while the window has no native window shows nothing.
// A pause is seen by the watch below at SDL_EVENT_WILL_ENTER_BACKGROUND, on
// the game's thread, in the pump that then waits (game/platform/app_life.h).
// The surface can also go between the pause's being queued on Java's side
// and the game's thread meeting it in its pump: an acquire in that window
// finds no native window and shows nothing, or fails, and a failure with no
// native window is the same "nothing to show", not a Fatal.
#pragma once

#if defined(__ANDROID__)

#include <SDL3/SDL.h>

#include <atomic>

namespace render::android_surface {

// The native window SDL's activity has given the window, or null.
inline void* NativeWindow(SDL_Window* window) {
    return SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr);
}

struct State {
    std::atomic<bool> paused{false};   // a pause since the last claim (Watch)
    void* claimed = nullptr;           // the native window the last claim was made on
    unsigned claims = 0;               // claims made again (BeforeAcquire)
};

// An event watch (SDL_AddEventWatch(&Watch, &state.paused)): marks a pause.
inline bool SDLCALL Watch(void* paused, SDL_Event* e) {
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) static_cast<std::atomic<bool>*>(paused)->store(true);
    return true;
}

// After SDL_ClaimWindowForGPUDevice: the claim is on the window as it is now.
inline void Claimed(State& s, SDL_Window* window) {
    s.claimed = NativeWindow(window);
    s.paused = false;
}

enum class Ready {
    kYes,         // acquire as before
    kNoSurface,   // the window has no native window: show nothing this frame
    kClaimed,     // claimed again: the caller sets its swap chain parameters, then acquires
    kFailed,      // the claim again failed: SDL_GetError says why
};

// Before each acquire, on the thread that draws.
inline Ready BeforeAcquire(State& s, SDL_GPUDevice* device, SDL_Window* window) {
    void* now = NativeWindow(window);
    if (now == nullptr) return Ready::kNoSurface;
    if (now == s.claimed && !s.paused) return Ready::kYes;
    SDL_ReleaseWindowFromGPUDevice(device, window);
    if (!SDL_ClaimWindowForGPUDevice(device, window)) return Ready::kFailed;
    Claimed(s, window);
    ++s.claims;
    return Ready::kClaimed;
}

// After an acquire that failed: true when the window has lost its native
// window meanwhile, so the failure is the surface going away (nothing to
// show), not a fault.
inline bool SurfaceGone(SDL_Window* window) { return NativeWindow(window) == nullptr; }

}  // namespace render::android_surface

#endif  // __ANDROID__
