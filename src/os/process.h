// bof3::os, the process: this process's own environment, which a child
// inherits, and a child started with a working folder, more variables, its
// output on a pipe, and a wait for its exit code. For the launcher's start of
// the game (launcher/start.cpp), and later the importer and tools/mods.py
// (docs/launcher-portable.md, stage P0 and P4).
//
// Windows: SetEnvironmentVariableA / W, and CreateProcessW as the launcher
// called it before the seam - the program's full name, a command line of the
// program and each argument in double quotes with one space between them (an
// argument by the C runtime's rules: backslashes before its closing quote, a
// folder "D:\", are doubled, so the child reads the argument back as given -
// the importer's paths, stage P4), no security attributes, the
// handles inherited only when the output goes to a pipe, no flags but those a
// ChildSpec asks for, no environment block of its own unless `env` adds to
// it, the working folder given. POSIX: setenv / unsetenv, and fork and
// execve, the exec's failure carried back on a pipe that the exec closes, so
// that ChildStart is false when the program does not start, as on Windows.
// macOS: posix_spawn, whose own answer is the exec's failure, with file
// actions for the pipe and the working folder: a fork of a process with
// Cocoa loaded is not safe to call into before the exec (docs/macos-round.md
// seam 7).
//
// Part of the operating-system seam (docs/linux-round.md, LB1): what the C++20
// standard library cannot do, behind one header per service, with a backend per
// system in win32/ and posix/. No Windows or POSIX type appears in a header, and
// nothing here logs or stops: the caller owns the message (bof3::Fatal).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace bof3::os {

// A variable of this process's environment set, or removed with a null value.
// SetEnv's name and value are in the narrow encoding (os/file.h: the ANSI code
// page on Windows, the bytes on POSIX); SetEnvW's are wide (UTF-8 on POSIX).
// False when the system refuses (LastError).
bool SetEnv(const char* name, const char* value) noexcept;
bool SetEnvW(const wchar_t* name, const wchar_t* value) noexcept;

struct ChildSpec {
    std::wstring program;                 // the file to run, its full name
    std::vector<std::wstring> args;       // after the program's own name, each as the child reads it back
    std::wstring directory;               // the working folder; empty: this process's
    // Set for the child only, over a copy of this process's environment; an
    // empty value removes the variable. Empty: the child gets the environment
    // as it is (Windows: no environment block of its own).
    std::vector<std::pair<std::wstring, std::wstring>> env;
    bool capture = false;     // stdout and stderr on one pipe (ChildRead), stdin the null device
    // With `capture`, and not empty: these bytes are the child's stdin, and
    // then its end, in place of the null device. For a secret that must not
    // be an argument or a variable (the RetroAchievements sign-in,
    // docs/achievements-round.md C1a item 8). At most 4096 bytes, so the
    // write cannot wait on a child that does not read: more is refused
    // (Windows: ERROR_INVALID_PARAMETER; POSIX: EINVAL).
    std::string input;
    bool no_window = false;   // Windows: CREATE_NO_WINDOW (no console for a console program). POSIX: no meaning
    bool suspended = false;   // Windows: CREATE_SUSPENDED, until ChildResume. POSIX: ChildStart refuses it (EINVAL)
    // The child writes where this process writes: when this process's stdout
    // and stderr both go to a file or a pipe (OutputRedirected - a script's),
    // the child gets this process's stdin, stdout and stderr (Windows:
    // STARTF_USESTDHANDLES with them, the handles inherited; a console is the
    // child's to find for itself). For the player's launcher, which hands a
    // hosted run to the developer's launcher (docs/launcher-portable.md, stage
    // P6). POSIX: the child has them already (fork keeps them): no change.
    // `capture` wins over it.
    bool own_output = false;
    // macOS: the child started with ASLR off (_POSIX_SPAWN_DISABLE_ASLR), so
    // that its image is at the linker's address, slide 0. The launcher's
    // start of the game (docs/macos-round.md call 6): a quicksave then loads
    // EXACT in a later process, as on Linux (FixLoadAddress below). Other
    // backends ignore this field.
    bool fixed_address = false;
};

// A started child. `process` and `thread` are the system's own (Windows: the
// two handles; POSIX: the process id, and no thread), for a caller that is a
// Windows file by design; everything else goes through the calls below.
struct Child {
    std::intptr_t process = -1;
    std::intptr_t thread = -1;
    std::intptr_t out = -1;   // the read end of the pipe, when captured
    std::uint32_t pid = 0;
};

// Starts the child. False, with nothing to close, when it does not start: the
// system's error number in `error` (GetLastError, errno).
bool ChildStart(const ChildSpec& spec, Child* child, std::uint32_t* error) noexcept;
// A suspended child's first thread let run. False when the system refuses.
bool ChildResume(Child& child) noexcept;
// Up to `n` bytes of the captured output. The count read, 0 when the child has
// closed its end (it ended, or closed its output), -1 on an error or when the
// output is not captured.
std::int64_t ChildRead(Child& child, void* to, std::size_t n) noexcept;
// Waits for the child's end. Its exit code: the code it gave on Windows (a
// process ended by an exception has the exception's code), the code it gave
// on POSIX, and there 128 and the signal's number for a child a signal ended.
// False when the wait fails.
bool ChildWait(Child& child, std::uint32_t* code) noexcept;
// Ends the child at once with exit code `code` (Windows: TerminateProcess;
// POSIX: SIGKILL, so its code is 128 + 9 whatever `code` says).
bool ChildEnd(Child& child, std::uint32_t code) noexcept;
// What the child holds of ours closed (the handles, the pipe). The child goes on.
void ChildClose(Child& child) noexcept;

// Zero-cost move-only RAII guard for Child.
struct ScopedChild {
    ScopedChild() noexcept = default;
    explicit ScopedChild(Child c) noexcept : c_(c) {}
    ScopedChild(const ScopedChild&) = delete;
    ScopedChild& operator=(const ScopedChild&) = delete;
    ScopedChild(ScopedChild&& o) noexcept : c_(o.release()) {}
    ScopedChild& operator=(ScopedChild&& o) noexcept {
        if (this != &o) reset(o.release());
        return *this;
    }
    ~ScopedChild() noexcept { reset(); }

    Child& get() noexcept { return c_; }
    const Child& get() const noexcept { return c_; }
    explicit operator bool() const noexcept { return c_.process != -1 || c_.thread != -1 || c_.out != -1; }
    Child release() noexcept {
        const Child c = c_;
        c_ = Child{};
        return c;
    }
    void reset(Child c = Child{}) noexcept {
        if (static_cast<bool>(*this)) ChildClose(c_);
        c_ = c;
    }

private:
    Child c_{};
};
static_assert(sizeof(ScopedChild) == sizeof(Child), "ScopedChild adds no overhead");

// This process's own output (stage P6: the launchers are windowed programs).
// True when stdout and stderr both go to a file or a pipe - a script's or a
// harness's - and not to a terminal or nowhere. Windows: GetFileType of the two
// handles is FILE_TYPE_DISK or FILE_TYPE_PIPE. POSIX: neither is a terminal,
// and each is a regular file or a pipe.
bool OutputRedirected() noexcept;
// A windowed program started from a terminal writes its lines there.
// Windows: a -mwindows program has no console; when stdout or stderr is not
// redirected (a file, a pipe or a character device the C runtime holds), it
// attaches to the console of the process that started it, if there is one,
// and opens the one not redirected on it (CONOUT$). Double-clicked, there is
// no console to attach to: nothing changes. POSIX: a program has its
// terminal already: nothing to do.
void AttachParentTerminal() noexcept;

#if !defined(_WIN32)
// This program at one load address from run to run (stage D's unit WD2-e,
// docs/wide-image-stage-d.md 9): Linux places a PIE at a random base unless
// the process's personality has ADDR_NO_RANDOMIZE, and a quicksave loads
// EXACT only in a process whose code is where the take's was. Fixed: the
// personality has it already (this call's own exec, `setarch -R`, a
// debugger). Otherwise it is set and the program executes itself again,
// `/proc/self/exe` with the same arguments and environment, and the call does
// not return; the new image answers Fixed. Refused: the system would not -
// `personality` or the exec failed (`error` is errno), or the program was
// executed so once and its personality still lacks the flag (`error` 0) - and
// the process goes on at its random base, as before. Windows has no such
// call: its build is linked at a fixed base.
// macOS (docs/macos-round.md seam 7, call 6): no personality; Fixed when
// dyld says the program's slide is 0 (the launcher started it with
// ChildSpec::fixed_address). Otherwise the program starts itself again in
// this process - posix_spawn with POSIX_SPAWN_SETEXEC and ASLR off, the same
// arguments, environment and process id - and the call does not return; the
// new image answers by its own slide. Refused: the second start failed
// (`error` is its error number), or it happened and the slide is still not 0
// (`error` 0).
enum class LoadAddress { Fixed, Refused };
LoadAddress FixLoadAddress(char** argv, std::uint32_t* error) noexcept;
#endif

}  // namespace bof3::os
