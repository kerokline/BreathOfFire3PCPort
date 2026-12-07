// The app's life on Android (docs/android-round.md, seam 9; unit N1-a): what
// the game's window does when SDL's activity is paused, resumed or ended.
// Shared by the window's event watch (game_window.cpp) and the life probe
// (android/native/app_life_probe.cpp), which runs the same code around a
// small SDL GPU loop on a device. Empty off Android.
//
// What SDL 3.4.16 does (read in its source, release-3.4.16):
//   - The activity's onPause (and a lost window focus, and a destroyed
//     surface) queues a "pause" for SDL's thread (nativePause,
//     src/core/android/SDL_android.c). The thread meets it at its next
//     SDL_PumpEvents (Android_PumpEvents, src/video/android/
//     SDL_androidevents.c): SDL_EVENT_WILL_ENTER_BACKGROUND and
//     SDL_EVENT_DID_ENTER_BACKGROUND are sent there, on the game's thread,
//     and each event watch sees them as they are queued. With
//     SDL_HINT_ANDROID_BLOCK_ON_PAUSE on (SDL's default) SDL then pauses its
//     audio devices (AAudio, OpenSL ES) and the same SDL_PumpEvents call
//     waits until the activity resumes: SDL_EVENT_WILL_ENTER_FOREGROUND and
//     SDL_EVENT_DID_ENTER_FOREGROUND are sent, the audio goes on, and the
//     call returns.
//   - The surface goes away on Java's UI thread (onNativeSurfaceDestroyed:
//     SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER cleared, the native window
//     released) after the pause was queued, and can be gone before the game's
//     thread reaches its pump: the swap chain's side is
//     render/sdlgpu_surface.h's.
//   - onDestroy (the system ends the activity) wakes the waiting pump: SDL
//     flushes its queue and sends SDL_EVENT_QUIT and SDL_EVENT_TERMINATING,
//     and Java waits one second for SDL's thread (SDLActivity.onDestroy).
//     A process killed outright (a signal, `am force-stop`) gets no event.
//
// So the game holds still while the app is paused by being the thread that
// waits: the message step's SDL_PumpEvents (game_window.cpp, TakeQueue) is
// where the loop meets the pause, after the input latch and before the
// tasks, so no tick runs, nothing is drawn, no input is read and no sound is
// made until the app is back. The watch adds two things: the game's clock
// (game_clock.h) is stopped across the pause, so the frame deadline comes
// back with no debt and the next tick is the one that was due; and a
// termination closes the window as SDL_EVENT_QUIT does, so the game ends
// through its own end path.
#pragma once

#if defined(__ANDROID__)

#include <SDL3/SDL.h>

namespace app_life {

enum class Act {
    kNone,   // not an application event
    kHold,   // the app goes to the background: the clock stops
    kGoOn,   // the app is in front again: the clock goes on
    kEnd,    // the system ends the app: the clock goes on (a paused app is
             // ended with no resume, and the pass the pump returns to must
             // reach its deadline) and the window closes
    kNote,   // logged, nothing done
};

struct Life {
    Act act;
    const char* name;   // for the log; null with kNone
};

// What one of SDL's events is to the app's life.
inline Life Of(Uint32 type) {
    switch (type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND: return {Act::kHold, "SDL_EVENT_WILL_ENTER_BACKGROUND"};
    case SDL_EVENT_DID_ENTER_BACKGROUND: return {Act::kNote, "SDL_EVENT_DID_ENTER_BACKGROUND"};
    case SDL_EVENT_WILL_ENTER_FOREGROUND: return {Act::kNote, "SDL_EVENT_WILL_ENTER_FOREGROUND"};
    case SDL_EVENT_DID_ENTER_FOREGROUND: return {Act::kGoOn, "SDL_EVENT_DID_ENTER_FOREGROUND"};
    // onTrimMemory. Nothing the game holds can be given back while it runs:
    // the image, the tasks and the renderer's objects are all in use.
    case SDL_EVENT_LOW_MEMORY: return {Act::kNote, "SDL_EVENT_LOW_MEMORY"};
    case SDL_EVENT_TERMINATING: return {Act::kEnd, "SDL_EVENT_TERMINATING"};
    default: return {Act::kNone, nullptr};
    }
}

// Before SDL's window: the hints the app's life rests on. Null when they
// stand, else what is wrong, for a Fatal.
//   - SDL_HINT_ANDROID_BLOCK_ON_PAUSE must be on (SDL's default): the hold
//     above is SDL's wait. Off, the pump returns while paused, the loop runs
//     and plays on with no window to draw to. Read here, not set: SDL reads
//     it once, when its events start (Android_InitEvents), which may be the
//     pad's or the movie's SDL_Init before the window's; an environment
//     variable SDL_ANDROID_BLOCK_ON_PAUSE=0 would turn it off.
//   - SDL_HINT_ORIENTATIONS: landscape, either way up. The game's window is
//     resizable, and SDL's activity lets a resizable window turn to portrait
//     (SDLActivity.setOrientationBis: SCREEN_ORIENTATION_FULL_USER when no
//     orientation is named). Read when the window is made.
inline const char* Prepare() {
    if (!SDL_GetHintBoolean(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, true))
        return "SDL_ANDROID_BLOCK_ON_PAUSE is off. The game holds still while the app is paused only when SDL blocks "
               "the paused app's thread: remove the setting";
    if (!SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight"))
        return "SDL_SetHint(SDL_HINT_ORIENTATIONS) failed";
    return nullptr;
}

}  // namespace app_life

#endif  // __ANDROID__
