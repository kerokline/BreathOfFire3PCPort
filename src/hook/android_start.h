// The game's start on Android (docs/android-round.md section 8.4 and seams 2
// to 5 of 1.3): what the Android build adds to hook/exe_host_posix.cpp. The
// game is libmain.so, which SDL's activity loads and whose SDL_main it calls
// on its own thread (hook/android_start.cpp). Android's build alone includes
// this header.
#pragma once

#include <string>

// The priority of the library's first constructor, which maps the window
// (hook/exe_host_posix.cpp, PreInitFirst): 101, the first a program may take
// (0 to 100 are the C++ library's: libc++'s streams take 100). The linker puts
// .init_array.<priority> sections before the plain .init_array that every
// other initialiser of ours goes to, and in order of the number, so the window
// is mapped before any initialiser of ours runs, whatever the link order.
// tools/android_init_order.py checks a linked library for it.
#define BOF3X_ANDROID_FIRST_PRIORITY 101

namespace bof3 {

// main's body on Android (hook/exe_host_posix.cpp): steps 2 to 25 of
// hook/exe_host_steps.h, less os::FixLoadAddress (seam 5) and the log's
// opening, which the start did. It does not return.
int ExeHostMain(int argc, char** argv);

}  // namespace bof3

namespace bof3x {

// The home on Android, in UTF-8 with no trailing separator: the app's
// external files folder, where the player copies the install (the owner's
// call 3). Defined by unit N1-f (src/common/home.cpp, docs/android-round.md
// section 3); a build with no definition does not link. It stops the start
// with a Fatal when the system gives no folder; it never answers an empty
// string. The start sets BOF3X_HOME to it before anything reads the
// environment, so HomeDir() and the log find the same folder.
std::string AndroidHome();

}  // namespace bof3x
