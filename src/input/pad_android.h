// Pads SDL gives no gamepad mapping on Android (docs/android-round.md 9.2;
// unit N1-a), added by pad_sdl.cpp before SDL's gamepad subsystem lists the
// devices, and by the probes in android/native the same way. Empty off
// Android.
//
// The Switch's attached Joy-Cons (the owner's first-model Switch on
// LineageOS, Android 15): one device, "Nintendo Switch Combined Joy-Cons",
// vendor 0x057e, product 0x2008, which SDL 3.4.16 reports with the GUID
// 050060e87e05000008200000dfff3f00 (bus 0x0005, the name's CRC 0xe860, the
// button mask 0xffdf and the axis mask 0x003f in the last four bytes). SDL
// makes a mapping from those masks for every vendor but Nintendo, and for
// Nintendo only for a single left or right Joy-Con
// (SDL_CreateMappingForAndroidGamepad, src/joystick/SDL_gamepad.c), and its
// mapping list has none for this id on Android, so SDL_IsGamepad is false
// and the game would open no pad.
//
// The mapping is by position, from the owner's presses (9.2): the
// controller's key layout reports each face button by its printed letter, so
// the right-hand button (A) is SDL's joystick button 0, which a mapping made
// as SDL makes one for other vendors (a:b0) would call the bottom button; by
// position the bottom button (B) is b1, the right (A) b0, the left (Y) b3, the
// top (X) b2. The CRC is zero, as in SDL's own mapping list, so the mapping
// holds whatever the device is named (SDL matches without the CRC second).
// The triggers are digital and arrive as full-range axes, each mirrored on a
// second (ZL on 4 and 6; ZR on 5 and 7 by the kernel's list, not yet seen
// pressed): -32767 at rest, 32767 pressed, and 0 until the first press, which
// a full-range binding reads as half pressed (16383). A positive half
// ("+a4") reads 0 at rest and before the first press, and full when pressed.
// SDL gives the device the type Nintendo Switch Joy-Con pair from its
// vendor and product, and with it Nintendo's face labels: the bottom button
// is labelled B.
#pragma once

#if defined(__ANDROID__)

#include <SDL3/SDL.h>

namespace bof3x::input {

inline constexpr const char kAndroidPadSwitchJoyCons[] =
    "050000007e05000008200000dfff3f00,Nintendo Switch Combined Joy-Cons,"
    "a:b1,b:b0,x:b3,y:b2,back:b4,start:b6,leftstick:b7,rightstick:b8,leftshoulder:b9,rightshoulder:b10,"
    "dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,leftx:a0,lefty:a1,rightx:a2,righty:a3,"
    "lefttrigger:+a4,righttrigger:+a5,platform:Android,";

// SDL_AddGamepadMapping for each: the count added or updated, or -1 at the
// first SDL refused (SDL_GetError says why).
inline int AddAndroidPadMappings() {
    const int r = SDL_AddGamepadMapping(kAndroidPadSwitchJoyCons);
    return r < 0 ? -1 : 1;
}

}  // namespace bof3x::input

#endif  // __ANDROID__
