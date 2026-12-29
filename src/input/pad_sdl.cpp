#include "input/pad_sdl.h"

#include <SDL3/SDL.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "input/pad_android.h"

namespace bof3x::input {
namespace {

// Half travel, the original's 500 of 1000 on its DirectInput axes (Pad_Read
// 0x5A9700, docs/controls.md section 1). SDL's sticks run -32768..32767 and
// its triggers 0..32767, so 16384 is half of either.
constexpr Sint16 kStickThreshold = 16384;
constexpr Sint16 kTriggerThreshold = 16384;

bool g_started = false;
// Every connected pad, in the order opened. They are read as one: an input is
// down when it is down on any of them (DIV-0050 as amended 2026-12-24).
struct Pad {
    SDL_Gamepad* handle;
    SDL_JoystickID id;
    bool nintendo;   // this pad's face buttons are swapped in pairs
};
std::vector<Pad> g_pads;
Layout g_layout = Layout::kPositional;
PadLog g_log = nullptr;

// One line to the caller's log. `fmt` may use at most %s, %d, %s, in that
// order, fed from a, b, c; a caller with only a number passes "" for a and
// puts a bare %s before its %d.
void Log(const char* fmt, const char* a = "", int b = 0, const char* c = "") {
    if (!g_log) return;
    char line[256];
    std::snprintf(line, sizeof line, fmt, a, b, c);
    g_log(line);
}

// Opens the pad unless it is open: SDL queues an added event for each pad that
// was there when it started, and those are opened by then.
void OpenPad(SDL_JoystickID id) {
    for (const Pad& pad : g_pads)
        if (pad.id == id) return;
    SDL_Gamepad* handle = SDL_OpenGamepad(id);
    if (!handle) {
        Log("pad: SDL_OpenGamepad(%s%d) failed: %s", "", static_cast<int>(id), SDL_GetError());
        return;
    }
    bool nintendo = g_layout == Layout::kNintendo;
    // Auto: a pad whose lower face button is lettered B is Nintendo-lettered.
    if (g_layout == Layout::kAuto)
        nintendo = SDL_GetGamepadButtonLabel(handle, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_B;
    g_pads.push_back({handle, id, nintendo});
    const char* name = SDL_GetGamepadName(handle);
    Log("pad: opened %s (type %d, layout %s)", name ? name : "?", static_cast<int>(SDL_GetGamepadType(handle)),
        nintendo ? "nintendo" : "positional");
}

void ClosePad(std::size_t i) {
    SDL_CloseGamepad(g_pads[i].handle);
    g_pads.erase(g_pads.begin() + static_cast<std::ptrdiff_t>(i));
    Log("pad: closed (%s%d still open)", "", static_cast<int>(g_pads.size()));
}

void OpenEveryPad() {
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    for (int i = 0; ids && i < n; ++i) OpenPad(ids[i]);
    SDL_free(ids);
}

// The physical face button for a map position; `input` is one of the four
// face positions (the default case is north).
SDL_GamepadButton FaceButton(PadInput input, bool nintendo) {
    switch (input) {
    case PadInput::kSouth: return nintendo ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH;
    case PadInput::kEast: return nintendo ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST;
    case PadInput::kWest: return nintendo ? SDL_GAMEPAD_BUTTON_NORTH : SDL_GAMEPAD_BUTTON_WEST;
    default: return nintendo ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_NORTH;
    }
}

static_assert(static_cast<unsigned>(PadInput::kCount) <= 64, "PadInput fits in a 64-bit mask");

constexpr std::uint64_t BitOf(PadInput input) { return std::uint64_t{1} << static_cast<unsigned>(input); }

struct ButtonMap {
    PadInput input;
    SDL_GamepadButton button;
};

constexpr ButtonMap kButtonMap[] = {
    {PadInput::kLb, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {PadInput::kRb, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {PadInput::kStart, SDL_GAMEPAD_BUTTON_START},
    {PadInput::kBack, SDL_GAMEPAD_BUTTON_BACK},
    {PadInput::kGuide, SDL_GAMEPAD_BUTTON_GUIDE},
    {PadInput::kLs, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {PadInput::kRs, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {PadInput::kDpadUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {PadInput::kDpadDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {PadInput::kDpadLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {PadInput::kDpadRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {PadInput::kMisc1, SDL_GAMEPAD_BUTTON_MISC1},
    {PadInput::kRightPaddle1, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1},
    {PadInput::kLeftPaddle1, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1},
    {PadInput::kRightPaddle2, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2},
    {PadInput::kLeftPaddle2, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2},
    {PadInput::kTouchpad, SDL_GAMEPAD_BUTTON_TOUCHPAD},
    {PadInput::kMisc2, SDL_GAMEPAD_BUTTON_MISC2},
    {PadInput::kMisc3, SDL_GAMEPAD_BUTTON_MISC3},
    {PadInput::kMisc4, SDL_GAMEPAD_BUTTON_MISC4},
    {PadInput::kMisc5, SDL_GAMEPAD_BUTTON_MISC5},
    {PadInput::kMisc6, SDL_GAMEPAD_BUTTON_MISC6},
};

// Snapshots all pressed map-space inputs on one pad into a 64-bit bitmask
// (one SDL poll per button/axis per pad instead of per binding entry).
std::uint64_t PadPressedMask(const Pad& pad) {
    std::uint64_t mask = 0;
    for (const PadInput face : {PadInput::kSouth, PadInput::kEast, PadInput::kWest, PadInput::kNorth})
        if (SDL_GetGamepadButton(pad.handle, FaceButton(face, pad.nintendo))) mask |= BitOf(face);
    for (const ButtonMap& m : kButtonMap)
        if (SDL_GetGamepadButton(pad.handle, m.button)) mask |= BitOf(m.input);
    if (SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTriggerThreshold) mask |= BitOf(PadInput::kLt);
    if (SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTriggerThreshold)
        mask |= BitOf(PadInput::kRt);
    const Sint16 lx = SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFTX);
    if (lx < -kStickThreshold) mask |= BitOf(PadInput::kLsLeft);
    else if (lx > kStickThreshold)
        mask |= BitOf(PadInput::kLsRight);
    const Sint16 ly = SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFTY);
    if (ly < -kStickThreshold) mask |= BitOf(PadInput::kLsUp);
    else if (ly > kStickThreshold)
        mask |= BitOf(PadInput::kLsDown);
    const Sint16 rx = SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHTX);
    if (rx < -kStickThreshold) mask |= BitOf(PadInput::kRsLeft);
    else if (rx > kStickThreshold)
        mask |= BitOf(PadInput::kRsRight);
    const Sint16 ry = SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHTY);
    if (ry < -kStickThreshold) mask |= BitOf(PadInput::kRsUp);
    else if (ry > kStickThreshold)
        mask |= BitOf(PadInput::kRsDown);
    return mask;
}

// Whether a map-space input is down on one pad.
bool InputDownOn(const Pad& pad, PadInput input) {
    auto axis = [&pad](SDL_GamepadAxis a, bool positive) {
        const Sint16 v = SDL_GetGamepadAxis(pad.handle, a);
        return positive ? v > kStickThreshold : v < -kStickThreshold;
    };
    switch (input) {
    case PadInput::kSouth: case PadInput::kEast: case PadInput::kWest: case PadInput::kNorth:
        return SDL_GetGamepadButton(pad.handle, FaceButton(input, pad.nintendo));
    case PadInput::kLt: return SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTriggerThreshold;
    case PadInput::kRt: return SDL_GetGamepadAxis(pad.handle, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTriggerThreshold;
    case PadInput::kLsUp: return axis(SDL_GAMEPAD_AXIS_LEFTY, false);
    case PadInput::kLsDown: return axis(SDL_GAMEPAD_AXIS_LEFTY, true);
    case PadInput::kLsLeft: return axis(SDL_GAMEPAD_AXIS_LEFTX, false);
    case PadInput::kLsRight: return axis(SDL_GAMEPAD_AXIS_LEFTX, true);
    case PadInput::kRsUp: return axis(SDL_GAMEPAD_AXIS_RIGHTY, false);
    case PadInput::kRsDown: return axis(SDL_GAMEPAD_AXIS_RIGHTY, true);
    case PadInput::kRsLeft: return axis(SDL_GAMEPAD_AXIS_RIGHTX, false);
    case PadInput::kRsRight: return axis(SDL_GAMEPAD_AXIS_RIGHTX, true);
    default:
        for (const ButtonMap& m : kButtonMap)
            if (m.input == input) return SDL_GetGamepadButton(pad.handle, m.button);
        return false;
    }
}

}  // namespace

bool PadSdl_Start(Layout layout, PadLog log) {
    if (g_started) return true;
    g_log = log;
    g_layout = layout;
    // The DLL's keyboard is read whether or not the window is in front
    // (DISCL_BACKGROUND) and DIV-0033 decides what to do with the words; the
    // pad follows the same rule. The launcher's dialogs are in front anyway.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#if defined(__ANDROID__)
    // The pads SDL has no mapping for on Android (pad_android.h), added
    // before the gamepad subsystem lists the devices.
    if (AddAndroidPadMappings() < 0) Log("pad: an Android pad mapping was refused: %s", SDL_GetError());
#endif
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        Log("pad: SDL_Init(GAMEPAD) failed: %s - no pad", SDL_GetError());
        return false;
    }
    g_started = true;
    const int v = SDL_GetVersion();
    char ver[32];
    std::snprintf(ver, sizeof ver, "%d.%d.%d", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v),
                  SDL_VERSIONNUM_MICRO(v));
    Log("pad: SDL %s, gamepad subsystem up", ver);
    OpenEveryPad();
    return true;
}

// SDL_Quit, not SDL_QuitSubSystem: in the launcher this file is SDL's only
// user, and in the DLL its stop is the last of SDL's (Game_WinMain's exit:
// the window's video, then the sound, then DInput_Shutdown, which calls this).
void PadSdl_Stop() {
    if (!g_started) return;
    while (!g_pads.empty()) ClosePad(g_pads.size() - 1);
    SDL_Quit();
    g_started = false;
}

bool PadSdl_Started() { return g_started; }

// SDL_UpdateGamepads notices devices coming and going (SDL_UpdateJoysticks:
// each driver's Detect; on Windows the device-change window is SDL's own
// thread's) and queues the events; this takes the joystick and gamepad events
// out of SDL's queue (SDL_EVENT_JOYSTICK_AXIS_MOTION up to the touch events)
// and acts on the two that matter.
//
// It pumps only where nothing else does. With SDL's video up (the game's
// window, game_window.h) the window's owner pumps - game_window::Pump at the
// loop's message step, and the SDL keyboard's read at the latch (d_input.cpp) -
// and drops what no one takes, and runs this poll at each message step so
// that the pad's events leave the queue while Pad_Read does not run (a pause,
// the window not in front); a pump here would dispatch the thread's window
// messages from inside Pad_Read and the FMV player's skip test, and a title-bar
// drag's modal loop with them. Without SDL's video (the launcher, and the game
// under BOF3X_OFF=WindowSdl, whose Win32 pump is PeekMessage alone) this poll
// is SDL's one pump, as it always was, and it drops every other event so that
// SDL's queue never fills.
void PadSdl_Poll() {
    if (!g_started) return;
    const bool alone = SDL_WasInit(SDL_INIT_VIDEO) == 0;
    if (alone) SDL_PumpEvents();
    SDL_UpdateGamepads();
    SDL_Event events[16];
    int n = 0;
    while ((n = SDL_PeepEvents(events, 16, SDL_GETEVENT, SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_FINGER_DOWN - 1)) > 0) {
        for (int i = 0; i < n; ++i) {
            const SDL_Event& e = events[i];
            if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
                OpenPad(e.gdevice.which);
            } else if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
                for (std::size_t p = 0; p < g_pads.size(); ++p) {
                    if (g_pads[p].id != e.gdevice.which) continue;
                    ClosePad(p);
                    break;
                }
            }
        }
    }
    if (alone) SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

bool PadSdl_Open() { return !g_pads.empty(); }

void PadSdl_Find() {
    if (!g_started) return;
    for (std::size_t i = g_pads.size(); i-- > 0;)
        if (!SDL_GamepadConnected(g_pads[i].handle)) ClosePad(i);
    OpenEveryPad();
}

bool PadSdl_InputDown(PadInput input) {
    for (const Pad& pad : g_pads)
        if (InputDownOn(pad, input)) return true;
    return false;
}

unsigned PadSdl_Word(const std::vector<PadBinding>& map) {
    if (g_pads.empty()) return 0;
    std::uint64_t pressed = 0;
    for (const Pad& pad : g_pads) pressed |= PadPressedMask(pad);
    if (pressed == 0) return 0;
    unsigned word = 0;
    for (const PadBinding& b : map) {
        const unsigned bit = static_cast<unsigned>(b.input);
        if (bit < static_cast<unsigned>(PadInput::kCount) && ((pressed >> bit) & 1u)) word |= b.bits;
    }
    return word;
}

int PadSdl_FirstInputDown() {
    if (g_pads.empty()) return -1;
    std::uint64_t pressed = 0;
    for (const Pad& pad : g_pads) pressed |= PadPressedMask(pad);
    if (pressed == 0) return -1;
    return static_cast<int>(std::countr_zero(pressed));
}

}  // namespace bof3x::input
