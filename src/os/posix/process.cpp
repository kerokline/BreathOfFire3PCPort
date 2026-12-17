// bof3::os, the process, on POSIX: setenv, and fork and execve. See os/process.h.
// On macOS: posix_spawn in place of fork and execve, pipe and FD_CLOEXEC in
// place of pipe2, and the slide read from dyld in place of personality
// (docs/macos-round.md seam 7, call 6; wave M1, unit M1-h).

#include "os/process.h"
#include "os/text.h"
#if defined(__ANDROID__)
#include "os/android.h"

#include <cstdio>
#include <thread>
#endif

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string>
#if defined(__APPLE__)
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#elif !defined(__ANDROID__)
#include <sys/personality.h>
#endif
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace bof3::os {

bool SetEnv(const char* name, const char* value) noexcept {
    return (value ? setenv(name, value, 1) : unsetenv(name)) == 0;
}

bool SetEnvW(const wchar_t* name, const wchar_t* value) noexcept {
    try {
        const std::string n = ToUtf8(name);
        if (n.empty()) {
            errno = EINVAL;
            return false;
        }
        return value ? setenv(n.c_str(), ToUtf8(value).c_str(), 1) == 0 : unsetenv(n.c_str()) == 0;
    } catch (...) {
        errno = ENOMEM;
        return false;
    }
}

namespace {

// A backslash is a separator here too, as in Path (os/file.h).
std::string Native(const std::wstring& w) {
    std::string s = ToUtf8(w.c_str());
    for (char& c : s)
        if (c == '\\') c = '/';
    return s;
}

// Writes all of `n` bytes, or fails: for the exec's error number.
void WriteAll(int fd, const void* p, std::size_t n) {
    const char* b = static_cast<const char*>(p);
    while (n > 0) {
        const ssize_t w = write(fd, b, n);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return;
        b += w;
        n -= static_cast<std::size_t>(w);
    }
}

}  // namespace

#if defined(__APPLE__)
namespace {

// _POSIX_SPAWN_DISABLE_ASLR: the child's image and its libraries at no slide.
// Apple's private flag, not in the public <spawn.h> (XNU's
// bsd/sys/spawn_internal.h, from memory of the source); its value was
// measured on the macos-15 runner (wave M0, M0-s: two children started with
// it loaded at 0x100000000, slide 0; two without it slid).
constexpr short kSpawnDisableAslr = 0x0100;

// Darwin has no pipe2 (from memory): pipe, then FD_CLOEXEC on both ends. A
// process started between the two calls by another thread would inherit the
// ends; no thread of ours starts a process while another does.
int PipeCloexec(int fds[2]) {
    if (pipe(fds) != 0) return -1;
    if (fcntl(fds[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(fds[1], F_SETFD, FD_CLOEXEC) != 0) {
        const int e = errno;
        close(fds[0]), close(fds[1]);
        fds[0] = fds[1] = -1;
        errno = e;
        return -1;
    }
    return 0;
}

}  // namespace

// macOS: posix_spawn, not fork. A fork of a process that has Cocoa loaded -
// the launcher's window, the game's SDL - gives a child in which only
// async-signal-safe calls are allowed until the exec, and the Objective-C
// runtime stops a child that calls into it (from memory); posix_spawn makes
// the child in the kernel, with the file actions below in place of the
// child's dup2 and chdir, and returns the exec's own error (ENOENT, EACCES:
// from memory, Darwin's posix_spawn is one system call), so no report pipe
// is needed for "the program did not start".
bool ChildStart(const ChildSpec& spec, Child* child, std::uint32_t* error) noexcept {
    const auto fail = [error](int e) {
        if (error) *error = static_cast<std::uint32_t>(e);
        return false;
    };
    *child = Child{};
    if (spec.suspended) return fail(EINVAL);   // no suspended start on POSIX (os/process.h)
    std::string program, directory;
    std::vector<std::string> argv_s, envp_s;
    char** const environment = *_NSGetEnviron();
    try {
        program = Native(spec.program);
        directory = spec.directory.empty() ? std::string() : Native(spec.directory);
        if (program.empty()) return fail(ENOENT);
        argv_s.push_back(program);
        for (const std::wstring& a : spec.args) argv_s.push_back(ToUtf8(a.c_str()));
        if (!spec.env.empty()) {
            for (char** e = environment; e && *e; ++e) envp_s.emplace_back(*e);
            for (const auto& [wname, wvalue] : spec.env) {
                const std::string name = ToUtf8(wname.c_str()), value = ToUtf8(wvalue.c_str());
                for (std::size_t i = 0; i < envp_s.size();)
                    if (envp_s[i].compare(0, name.size() + 1, name + "=") == 0)
                        envp_s.erase(envp_s.begin() + static_cast<std::ptrdiff_t>(i));
                    else ++i;
                if (!value.empty()) envp_s.push_back(name + "=" + value);
            }
        }
    } catch (...) {
        return fail(ENOMEM);
    }
    std::vector<char*> argv, envp;
    try {
        for (std::string& s : argv_s) argv.push_back(s.data());
        argv.push_back(nullptr);
        for (std::string& s : envp_s) envp.push_back(s.data());
        envp.push_back(nullptr);
    } catch (...) {
        return fail(ENOMEM);
    }
    char* const* const env = spec.env.empty() ? environment : envp.data();

    int out[2] = {-1, -1}, in[2] = {-1, -1};
    const bool input = spec.capture && !spec.input.empty();
    // A pipe holds 16 KB on Darwin (from memory; PIPE_BUF, the atomic write,
    // is 512 there, measured in M0-c): 4096 bytes go in at once.
    if (spec.input.size() > 4096) return fail(EINVAL);
    if (spec.capture && PipeCloexec(out) != 0) return fail(errno);
    if (input && PipeCloexec(in) != 0) {
        const int e = errno;
        close(out[0]), close(out[1]);
        return fail(e);
    }
    const auto close_all = [&]() {
        for (int fd : {out[0], out[1], in[0], in[1]})
            if (fd != -1) close(fd);
    };
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    int e = posix_spawn_file_actions_init(&actions);
    if (e != 0) {
        close_all();
        return fail(e);
    }
    e = posix_spawnattr_init(&attr);
    if (e != 0) {
        posix_spawn_file_actions_destroy(&actions);
        close_all();
        return fail(e);
    }
    // The file actions run in the child in this order, before the exec: its
    // stdin, its stdout and stderr on the pipe, its working folder. The
    // pipes' own ends close at the exec (FD_CLOEXEC); a dup2'd copy does not.
    if (spec.capture) {
        if (input) e = posix_spawn_file_actions_adddup2(&actions, in[0], 0);
        else e = posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
        if (e == 0) e = posix_spawn_file_actions_adddup2(&actions, out[1], 1);
        if (e == 0) e = posix_spawn_file_actions_adddup2(&actions, out[1], 2);
    }
    // macOS 10.15 and later (from memory); the least version is 15.
    if (e == 0 && !directory.empty()) e = posix_spawn_file_actions_addchdir_np(&actions, directory.c_str());
    if (e == 0 && spec.fixed_address) e = posix_spawnattr_setflags(&attr, kSpawnDisableAslr);
    pid_t pid = -1;
    if (e == 0) e = posix_spawn(&pid, program.c_str(), &actions, &attr, argv.data(), env);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if (e != 0) {
        close_all();
        return fail(e);
    }
    if (out[1] != -1) close(out[1]);
    if (input) {
        close(in[0]);
        WriteAll(in[1], spec.input.data(), spec.input.size());   // at most 4096 bytes: the pipe takes them at once
        close(in[1]);
    }
    child->process = pid;
    child->out = out[0];
    child->pid = static_cast<std::uint32_t>(pid);
    return true;
}
#else
bool ChildStart(const ChildSpec& spec, Child* child, std::uint32_t* error) noexcept {
    const auto fail = [error](int e) {
        if (error) *error = static_cast<std::uint32_t>(e);
        return false;
    };
    *child = Child{};
    if (spec.suspended) return fail(EINVAL);   // no suspended start on POSIX (os/process.h)
    // Everything the child needs is made before the fork: after it, only
    // calls that are safe in a child of a threaded process.
    std::string program, directory;
    std::vector<std::string> argv_s, envp_s;
    try {
        program = Native(spec.program);
        directory = spec.directory.empty() ? std::string() : Native(spec.directory);
        if (program.empty()) return fail(ENOENT);
        argv_s.push_back(program);
        for (const std::wstring& a : spec.args) argv_s.push_back(ToUtf8(a.c_str()));
        if (!spec.env.empty()) {
            for (char** e = environ; e && *e; ++e) envp_s.emplace_back(*e);
            for (const auto& [wname, wvalue] : spec.env) {
                const std::string name = ToUtf8(wname.c_str()), value = ToUtf8(wvalue.c_str());
                for (std::size_t i = 0; i < envp_s.size();)
                    if (envp_s[i].compare(0, name.size() + 1, name + "=") == 0)
                        envp_s.erase(envp_s.begin() + static_cast<std::ptrdiff_t>(i));
                    else ++i;
                if (!value.empty()) envp_s.push_back(name + "=" + value);
            }
        }
    } catch (...) {
        return fail(ENOMEM);
    }
    std::vector<char*> argv, envp;
    try {
        for (std::string& s : argv_s) argv.push_back(s.data());
        argv.push_back(nullptr);
        for (std::string& s : envp_s) envp.push_back(s.data());
        envp.push_back(nullptr);
    } catch (...) {
        return fail(ENOMEM);
    }
    char* const* const env = spec.env.empty() ? environ : envp.data();

    int out[2] = {-1, -1}, report[2] = {-1, -1}, in[2] = {-1, -1};
    const bool input = spec.capture && !spec.input.empty();
    if (spec.input.size() > 4096) return fail(EINVAL);   // a pipe holds at least 4096 bytes (PIPE_BUF): the write cannot wait
    if (spec.capture && pipe2(out, O_CLOEXEC) != 0) return fail(errno);
    if (input && pipe2(in, O_CLOEXEC) != 0) {
        const int e = errno;
        close(out[0]), close(out[1]);
        return fail(e);
    }
    if (pipe2(report, O_CLOEXEC) != 0) {
        const int e = errno;
        if (out[0] != -1) close(out[0]), close(out[1]);
        if (in[0] != -1) close(in[0]), close(in[1]);
        return fail(e);
    }
    int nul = -1;
    if (spec.capture && !input) nul = open("/dev/null", O_RDONLY | O_CLOEXEC);
    const pid_t pid = fork();
    if (pid < 0) {
        const int e = errno;
        for (int fd : {out[0], out[1], report[0], report[1], nul, in[0], in[1]})
            if (fd != -1) close(fd);
        return fail(e);
    }
    if (pid == 0) {
        // The child: only async-signal-safe calls from here to the exec.
        int e = 0;
        if (spec.capture) {
            if ((nul != -1 && dup2(nul, 0) < 0) || (input && dup2(in[0], 0) < 0) || dup2(out[1], 1) < 0 || dup2(out[1], 2) < 0)
                e = errno;
        }
        if (!e && !directory.empty() && chdir(directory.c_str()) != 0) e = errno;
        if (!e) {
            execve(program.c_str(), argv.data(), env);
            e = errno;
        }
        WriteAll(report[1], &e, sizeof e);
        _exit(127);
    }
    close(report[1]);
    if (out[1] != -1) close(out[1]);
    if (nul != -1) close(nul);
    if (input) {
        close(in[0]);
        WriteAll(in[1], spec.input.data(), spec.input.size());   // at most 4096 bytes: the pipe takes them at once
        close(in[1]);
    }
    // The exec closes the report pipe (O_CLOEXEC): nothing read is a start.
    int e = 0;
    ssize_t got;
    do got = read(report[0], &e, sizeof e);
    while (got < 0 && errno == EINTR);
    close(report[0]);
    if (got == static_cast<ssize_t>(sizeof e)) {
        int status = 0;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }
        if (out[0] != -1) close(out[0]);
        return fail(e);
    }
    child->process = pid;
    child->out = out[0];
    child->pid = static_cast<std::uint32_t>(pid);
    return true;
}
#endif  // __APPLE__

bool ChildResume(Child&) noexcept {
    errno = EINVAL;   // never suspended here (ChildStart refuses it)
    return false;
}

std::int64_t ChildRead(Child& child, void* to, std::size_t n) noexcept {
    if (child.out == -1) return -1;
    for (;;) {
        const ssize_t got = read(static_cast<int>(child.out), to, n);
        if (got < 0 && errno == EINTR) continue;
        return got;
    }
}

bool ChildWait(Child& child, std::uint32_t* code) noexcept {
    if (child.process == -1) return false;
    int status = 0;
    pid_t r;
    do r = waitpid(static_cast<pid_t>(child.process), &status, 0);
    while (r < 0 && errno == EINTR);
    if (r < 0) return false;
    child.process = -1;   // reaped: the id is the system's again
    if (code) *code = WIFEXITED(status) ? static_cast<std::uint32_t>(WEXITSTATUS(status))
                    : WIFSIGNALED(status) ? 128u + static_cast<std::uint32_t>(WTERMSIG(status))
                                          : 1u;
    return true;
}

bool ChildEnd(Child& child, std::uint32_t) noexcept {
    return child.process != -1 && kill(static_cast<pid_t>(child.process), SIGKILL) == 0;
}

void ChildClose(Child& child) noexcept {
    if (child.out != -1) close(static_cast<int>(child.out));
    child.out = -1;
    // A child not waited for is left to run; its id is not ours to close.
    child.process = -1;
}

// ChildSpec::own_output needs nothing here: fork keeps this process's 0, 1 and 2 for the child (and so does
// posix_spawn on macOS, with no file action for them).

bool OutputRedirected() noexcept {
    const auto redirected = [](int fd) {
        struct stat st {};
        if (isatty(fd) || fstat(fd, &st) != 0) return false;
        return S_ISREG(st.st_mode) || S_ISFIFO(st.st_mode) || S_ISSOCK(st.st_mode);
    };
    return redirected(1) && redirected(2);
}

void AttachParentTerminal() noexcept {}   // a POSIX program has its terminal already

#if defined(__ANDROID__)
// No FixLoadAddress on Android (docs/android-round.md 1.3, seam 5; the owner's
// call 7): /proc/self/exe is the system's app_process, not ours, and an app
// cannot start itself again, so a quicksave there loads by name. The start
// does not call it (hook/exe_host_posix.cpp), and it is not defined here, so a
// call is a link error that names it, never a second start that loads the
// wrong program.

namespace {
// The exit file (os/android.h): its path, fixed before the end needs it, and
// the same with ".tmp", which is written first and renamed over it.
constexpr std::size_t kExitPathMax = 1024;
char g_exitPath[kExitPathMax];
char g_exitTemp[kExitPathMax + 4];
}  // namespace

bool ExitFileSet(const char* path) noexcept {
    g_exitPath[0] = g_exitTemp[0] = '\0';
    if (!path || !*path) return true;
    const std::size_t n = std::strlen(path);
    if (n + 1 > kExitPathMax) {
        errno = ENAMETOOLONG;
        return false;
    }
    std::memcpy(g_exitTemp, path, n);
    std::memcpy(g_exitTemp + n, ".tmp", 5);
    if ((unlink(path) != 0 && errno != ENOENT) || (unlink(g_exitTemp) != 0 && errno != ENOENT)) {
        g_exitTemp[0] = '\0';
        return false;
    }
    std::memcpy(g_exitPath, path, n + 1);
    return true;
}

void ExitFileWrite(int code) noexcept {
    if (!g_exitPath[0]) return;
    // The code as decimal text by hand: no stdio and no allocation on this road.
    char text[16];
    std::size_t n = 0;
    unsigned v = code < 0 ? 0u - static_cast<unsigned>(code) : static_cast<unsigned>(code);
    char digits[12];
    std::size_t d = 0;
    do digits[d++] = static_cast<char>('0' + v % 10);
    while ((v /= 10) != 0);
    if (code < 0) text[n++] = '-';
    while (d) text[n++] = digits[--d];
    text[n++] = '\n';
    const int fd = open(g_exitTemp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return;
    WriteAll(fd, text, n);
    fsync(fd);
    close(fd);
    rename(g_exitTemp, g_exitPath);
    g_exitPath[0] = '\0';   // once: a Fatal inside an end does not write a second code over the first
}

bool ExitFileIsSet() noexcept { return g_exitPath[0] != '\0'; }

namespace {
// The relay (os/android.h): the pipe's read end, standard output and error as
// they were, and the reader.
struct Relay {
    int read = -1;
    int out = -1, err = -1;
    void (*line)(const char*) = nullptr;
    std::thread reader;
};
Relay g_relay;

void RelayRead() {
    std::string text;
    char buf[1024];
    for (;;) {
        const ssize_t got = read(g_relay.read, buf, sizeof buf);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        text.append(buf, static_cast<std::size_t>(got));
        for (std::size_t nl; (nl = text.find('\n')) != std::string::npos; text.erase(0, nl + 1)) {
            std::string one = text.substr(0, nl);
            if (!one.empty() && one.back() == '\r') one.pop_back();
            g_relay.line(one.c_str());
        }
    }
    if (!text.empty()) g_relay.line(text.c_str());
}
}  // namespace

bool StdioRelayStart(void (*line)(const char* text)) noexcept {
    if (!line || g_relay.read != -1) {
        errno = EINVAL;
        return false;
    }
    int p[2];
    if (pipe2(p, O_CLOEXEC) != 0) return false;
    std::fflush(stdout);
    std::fflush(stderr);
    const int out = fcntl(1, F_DUPFD_CLOEXEC, 3), err = fcntl(2, F_DUPFD_CLOEXEC, 3);
    if (out < 0 || err < 0 || dup2(p[1], 1) < 0 || dup2(p[1], 2) < 0) {
        const int e = errno;
        if (out >= 0) dup2(out, 1), close(out);
        if (err >= 0) dup2(err, 2), close(err);
        close(p[0]);
        close(p[1]);
        errno = e;
        return false;
    }
    close(p[1]);   // the write end lives on as 1 and 2 alone, so their restore ends the reader
    g_relay.read = p[0];
    g_relay.out = out;
    g_relay.err = err;
    g_relay.line = line;
    try {
        g_relay.reader = std::thread(RelayRead);
    } catch (...) {
        dup2(out, 1), dup2(err, 2), close(out), close(err), close(p[0]);
        g_relay = {};
        errno = EAGAIN;
        return false;
    }
    return true;
}

void StdioRelayStop() noexcept {
    if (g_relay.read == -1) return;
    std::fflush(stdout);
    std::fflush(stderr);
    dup2(g_relay.out, 1);
    dup2(g_relay.err, 2);
    close(g_relay.out);
    close(g_relay.err);
    if (g_relay.reader.joinable()) g_relay.reader.join();   // the last write end is gone: the reader reads to the end
    close(g_relay.read);
    g_relay.read = g_relay.out = g_relay.err = -1;
    g_relay.line = nullptr;
}
#elif defined(__APPLE__)
namespace {
// Set in the environment before FixLoadAddress's second start, so that the
// new image knows it was started so once and does not loop; taken out again
// once it reads it. Linux's name, for one meaning.
constexpr const char* kFixedBaseExec = "BOF3X_FIXED_BASE_EXEC";

// POSIX_SPAWN_SETEXEC: posix_spawn as execve - this process's image replaced,
// its id kept (Apple's, in the public <spawn.h>; from memory). With the flag
// above it is Linux's personality and execv in one call.
constexpr short kSpawnSetExec = POSIX_SPAWN_SETEXEC;
}  // namespace

// macOS (docs/macos-round.md seam 7, call 6): no personality. The program's
// slide is dyld's answer for image 0, the program; 0 is the one load address
// (the linker's, 0x100000000 on the runner, measured in M0-s). The launcher
// starts the game with ASLR off (launcher/start.cpp StartGame, ChildSpec::
// fixed_address), so a start from it answers Fixed here at once. A start any
// other way - a shell, a harness, a debugger - starts this program again in
// this process with ASLR off, posix_spawn with POSIX_SPAWN_SETEXEC and
// _POSIX_SPAWN_DISABLE_ASLR: the same arguments and environment, the same
// process id, as Linux's execv of /proc/self/exe. The answer is the slide the
// new image measures, never the flag's promise: still slid after that one
// second start, Refused with `error` 0, and quicksaves load by name.
LoadAddress FixLoadAddress(char** argv, std::uint32_t* error) noexcept {
    *error = 0;
    const bool again = std::getenv(kFixedBaseExec) != nullptr;
    if (again) unsetenv(kFixedBaseExec);
    if (_dyld_get_image_vmaddr_slide(0) == 0) return LoadAddress::Fixed;
    if (again) return LoadAddress::Refused;   // started so once and still slid: no second try
    // The program's own path (dyld's; there is no /proc/self/exe).
    char path[4096];
    std::uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size) != 0) {
        *error = ENAMETOOLONG;
        return LoadAddress::Refused;
    }
    posix_spawnattr_t attr;
    int e = posix_spawnattr_init(&attr);
    if (e != 0) {
        *error = static_cast<std::uint32_t>(e);
        return LoadAddress::Refused;
    }
    e = posix_spawnattr_setflags(&attr, static_cast<short>(kSpawnSetExec | kSpawnDisableAslr));
    if (e == 0 && setenv(kFixedBaseExec, "1", 1) != 0) e = errno;
    if (e == 0) {
        pid_t pid = -1;
        e = posix_spawn(&pid, path, nullptr, &attr, argv, *_NSGetEnviron());   // returns only when it did not happen
    }
    posix_spawnattr_destroy(&attr);
    *error = static_cast<std::uint32_t>(e);   // the second start did not happen: as we were
    unsetenv(kFixedBaseExec);
    return LoadAddress::Refused;
}
#else
namespace {
// Set in the environment before FixLoadAddress's exec, so that the new image
// knows it was executed once and does not loop; taken out again once it reads it.
constexpr const char* kFixedBaseExec = "BOF3X_FIXED_BASE_EXEC";
}  // namespace

LoadAddress FixLoadAddress(char** argv, std::uint32_t* error) noexcept {
    *error = 0;
    const int now = personality(0xFFFFFFFF);   // a query: the persona is not changed
    const bool again = std::getenv(kFixedBaseExec) != nullptr;
    if (again) unsetenv(kFixedBaseExec);
    if (now == -1) {
        *error = static_cast<std::uint32_t>(errno);
        return LoadAddress::Refused;
    }
    if (now & ADDR_NO_RANDOMIZE) return LoadAddress::Fixed;
    if (again) return LoadAddress::Refused;   // executed once already and still random: no second try
    if (personality(now | ADDR_NO_RANDOMIZE) == -1 ||
        !(personality(0xFFFFFFFF) & ADDR_NO_RANDOMIZE)) {
        *error = static_cast<std::uint32_t>(errno);
        personality(now);
        return LoadAddress::Refused;
    }
    if (setenv(kFixedBaseExec, "1", 1) == 0) execv("/proc/self/exe", argv);
    *error = static_cast<std::uint32_t>(errno);   // the exec did not happen: as we were
    unsetenv(kFixedBaseExec);
    personality(now);
    return LoadAddress::Refused;
}
#endif  // !__ANDROID__, !__APPLE__

}  // namespace bof3::os
