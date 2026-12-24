// Test of input/pad_sdl.cpp with more than one pad connected (DIV-0050 as
// amended 2026-12-24): a docked Steam Deck has its built-in controls and the
// pad in the player's hands, and the game must hear either. The pads are
// SDL's virtual joysticks. How to build: CMakeLists.txt.
//
// A real pad on the machine is open too; the checks hold while it is at rest.
#include <SDL3/SDL.h>

#include <cstdio>
#include <vector>

#include "input/pad_sdl.h"

using namespace bof3x::input;

namespace {

int g_checks = 0, g_failed = 0;

void Check(bool ok, const char* what) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::printf("FAIL %s\n", what);
}

struct TestPad {
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = nullptr;

    void Attach(const char* name, Uint16 vendor = 0, Uint16 product = 0) {
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.name = name;
        d.vendor_id = vendor;
        d.product_id = product;
        id = SDL_AttachVirtualJoystick(&d);
        joystick = id ? SDL_OpenJoystick(id) : nullptr;
        if (!joystick) std::printf("no virtual pad: %s\n", SDL_GetError());
        Check(joystick != nullptr, "a virtual pad attaches");
    }
    void Detach() {
        SDL_CloseJoystick(joystick);
        SDL_DetachVirtualJoystick(id);
        joystick = nullptr;
    }
    void Button(SDL_GamepadButton b, bool down) {
        SDL_SetJoystickVirtualButton(joystick, b, down);
        PadSdl_Poll();
    }
    void Axis(SDL_GamepadAxis a, Sint16 v) {
        SDL_SetJoystickVirtualAxis(joystick, a, v);
        PadSdl_Poll();
    }
};

void Line(const char* line) { std::printf("  %s\n", line); }

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // The virtual pads are there before the reader starts, as on a dock.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    TestPad first, second, third;
    first.Attach("Built-in");
    second.Attach("In the hands");
    Check(PadSdl_Start(Layout::kPositional, &Line), "the reader starts");
    PadSdl_Poll();
    const std::vector<PadBinding> map = Bindings::Defaults().pad;

    // Either pad's button is the same input and the same PlayStation bit.
    for (TestPad* pad : {&first, &second}) {
        Check(PadSdl_Word(map) == 0, "at rest: no bits");
        pad->Button(SDL_GAMEPAD_BUTTON_SOUTH, true);
        Check(PadSdl_InputDown(PadInput::kSouth), "south is down from either pad");
        Check(PadSdl_Word(map) == kCross, "south is cross from either pad");
        Check(PadSdl_FirstInputDown() == static_cast<int>(PadInput::kSouth), "the capture names south from either pad");
        pad->Button(SDL_GAMEPAD_BUTTON_SOUTH, false);
        pad->Axis(SDL_GAMEPAD_AXIS_LEFTX, -32768);
        Check(PadSdl_Word(map) == kLeft, "the stick is left from either pad");
        pad->Axis(SDL_GAMEPAD_AXIS_LEFTX, 0);
    }

    // One button held on both is one press, until both let go.
    first.Button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    second.Button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    Check(PadSdl_Word(map) == kCross, "south on both is cross");
    first.Button(SDL_GAMEPAD_BUTTON_SOUTH, false);
    Check(PadSdl_Word(map) == kCross, "still cross while one holds it");
    second.Button(SDL_GAMEPAD_BUTTON_SOUTH, false);
    Check(PadSdl_Word(map) == 0, "both let go: no bits");

    // Different buttons on the two add up, as on one pad.
    first.Button(SDL_GAMEPAD_BUTTON_START, true);
    second.Button(SDL_GAMEPAD_BUTTON_EAST, true);
    Check(PadSdl_Word(map) == (kStart | kCircle), "start on one and east on the other");
    first.Button(SDL_GAMEPAD_BUTTON_START, false);
    second.Button(SDL_GAMEPAD_BUTTON_EAST, false);

    // Hot-plug: a third pad joins; one that leaves takes its held button along.
    third.Attach("Plugged in later");
    PadSdl_Poll();
    third.Button(SDL_GAMEPAD_BUTTON_NORTH, true);
    Check(PadSdl_Word(map) == kTriangle, "a pad plugged in later is read");
    third.Detach();
    PadSdl_Poll();
    Check(PadSdl_Word(map) == 0, "an unplugged pad holds nothing");
    first.Detach();
    PadSdl_Poll();
    second.Button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    Check(PadSdl_Open() && PadSdl_Word(map) == kCross, "the other pad goes on when the first leaves");
    second.Button(SDL_GAMEPAD_BUTTON_SOUTH, false);

    // The launcher's way, with no event taken: PadSdl_Find.
    third.Attach("Found");
    PadSdl_Find();
    SDL_SetJoystickVirtualButton(third.joystick, SDL_GAMEPAD_BUTTON_WEST, true);
    SDL_UpdateGamepads();
    Check(PadSdl_InputDown(PadInput::kWest), "PadSdl_Find opens a second pad");
    third.Detach();
    SDL_UpdateGamepads();
    PadSdl_Find();
    Check(!PadSdl_InputDown(PadInput::kWest) && PadSdl_Open(), "PadSdl_Find closes only the pad that left");
    PadSdl_Stop();
    Check(!PadSdl_Started() && !PadSdl_Open(), "the reader stops with every pad closed");

    // Auto: each pad by its own letters - an Xbox pad and a Switch Pro pad.
    SDL_Init(SDL_INIT_GAMEPAD);
    first.Attach("Xbox", 0x045E, 0x028E);
    second.Attach("Switch Pro", 0x057E, 0x2009);
    PadSdl_Start(Layout::kAuto, &Line);
    PadSdl_Poll();
    first.Button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    Check(PadSdl_Word(map) == kCross, "auto: the Xbox pad's lower button is cross");
    first.Button(SDL_GAMEPAD_BUTTON_SOUTH, false);
    second.Button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    Check(PadSdl_Word(map) == kCircle, "auto: the Switch pad's lower button, lettered B, is circle");
    second.Button(SDL_GAMEPAD_BUTTON_SOUTH, false);
    PadSdl_Stop();

    std::printf("pad_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
