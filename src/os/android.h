// bof3::os, what the Android build alone needs of the process (docs/android-round.md
// sections 8.4 and 1.3, seams 3 and 4): the game is a library that SDL's
// activity loads, it runs in one process with the launcher's start steps, and
// the harness reads its end from a file, not from an exit status.
//
//   The environment's guard. The start (hook/android_start.cpp) sets the
//     environment - BOF3X_HOME, the harness's run file, then the launcher's
//     steps from bof3x.ini - before anything of the game reads it. Every
//     static initialiser of the library has run before that, in the
//     activity's onCreate. So on Android os::GetEnv and os::GetEnvW stop the
//     process (a line to the system log naming the variable, then exit code
//     3) when they are asked before EnvironmentSetDone: a static initialiser
//     that reads a setting is a stop by name, not a setting quietly missed.
//   The system log. Android's log (logcat), where a message goes when the
//     game's own log is not open or not writable yet.
//   The exit file. An app has no exit status that a tool can read: SDL drops
//     SDL_main's, and the system starts and ends the process. So a run the
//     harness started names a file, and every end of the process that goes
//     through the game's code writes the code there: std::_Exit's roads in
//     hook/exe_host_posix.cpp, and os::EndProcess (Fatal's, code 3).
//
// Declared on every system so that the header reads the same everywhere;
// defined only in the Android build (posix/env.cpp, posix/process.cpp, under
// __ANDROID__). A use in another build is a link error that names it.
// Part of the operating-system seam (docs/linux-round.md, LB1): no Android
// type appears here, and nothing here uses bof3::Fatal: the guard and the
// system log are the seam's own last words, for the time before the log is
// open.
#pragma once

namespace bof3::os {

// The start has set the environment: from now on GetEnv and GetEnvW answer.
// Called once, by the start, after the run file's variables are set.
void EnvironmentSetDone() noexcept;
// Whether EnvironmentSetDone has been called. For Fatal, which must not ask
// the environment before it is set.
bool EnvironmentIsSet() noexcept;

// `text` to the system log under the tag "bof3x", as an error when `fatal`
// (ANDROID_LOG_FATAL), else as information. Safe before anything is open.
void SystemLog(bool fatal, const char* text) noexcept;

// The file every later end of the process writes its exit code to (a decimal
// number and a new line, written to `<path>.tmp` and renamed, so that a tool
// that sees the file sees all of it). A stale file of that name is removed
// here. Empty or null: no file (a start with no run). False when the path is
// too long for the fixed buffer the end writes from, or the stale file
// cannot be removed (LastError).
bool ExitFileSet(const char* path) noexcept;
// The code written to the exit file, if one is set; nothing otherwise. Only
// system calls, no allocation: safe in os::EndProcess and after a fault.
void ExitFileWrite(int code) noexcept;
// Whether an exit file is set (and not yet written): a run the harness
// started, where a message box would wait for a press nobody makes.
bool ExitFileIsSet() noexcept;

// What this process writes to its standard output and standard error (an
// app's go nowhere) handed to `line`, one call a line without its new line,
// on a thread of the relay's, until StdioRelayStop: the launcher's start
// steps write their lines there (launcher/start.cpp StartSay, config.cpp).
// False when the system refuses (LastError); then nothing changed.
bool StdioRelayStart(void (*line)(const char* text)) noexcept;
// Standard output and error put back as they were, and every line written
// before this handed to `line` before it returns.
void StdioRelayStop() noexcept;

}  // namespace bof3::os
