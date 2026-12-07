// The Android build's first native library (docs/android-round.md, wave N0,
// unit N0-b): an empty SDL_main with no game code in it. SDL's activity
// (org.libsdl.app.SDLActivity) loads libSDL3.so and this library as
// libmain.so and calls SDL_main on its own thread. It opens a window, writes
// one line to the log under the tag below, waits until it is asked to quit,
// and returns. The game becomes this library when seam 2 of the round doc is
// done (wave N1, unit N1-s).

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <android/log.h>

namespace {

constexpr const char* kTag = "bof3x";

}  // namespace

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        __android_log_print(ANDROID_LOG_FATAL, kTag, "Fatal: SDL_Init(SDL_INIT_VIDEO) failed: %s", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("bof3x", 0, 0, SDL_WINDOW_FULLSCREEN);
    if (!window) {
        __android_log_print(ANDROID_LOG_FATAL, kTag, "Fatal: SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    int major = SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), minor = SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
        micro = SDL_VERSIONNUM_MICRO(SDL_GetVersion());
    __android_log_print(ANDROID_LOG_INFO, kTag, "empty SDL_main: SDL %d.%d.%d, video driver %s, window %d x %d", major, minor,
                        micro, SDL_GetCurrentVideoDriver(), w, h);

    int status = 0;
    for (bool running = true; running;) {
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) {
            __android_log_print(ANDROID_LOG_FATAL, kTag, "Fatal: SDL_WaitEvent failed: %s", SDL_GetError());
            status = 1;
            break;
        }
        if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_TERMINATING) running = false;
    }
    if (status == 0) __android_log_print(ANDROID_LOG_INFO, kTag, "empty SDL_main: asked to quit, returning");
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
