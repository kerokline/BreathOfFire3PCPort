// The process calls of the Mac's start (docs/macos-round.md seam 7, call 6;
// wave M1, unit M1-h): what src/os/posix/process.cpp's Darwin arm takes from
// memory, measured on the macos-15 runner. No game code and no game data.
// Build and run on the runner, from the repository's root:
//   clang++ -std=c++20 -O1 -Wall tools/platform_probe/m1/spawn_probe.cpp -o spawn_probe && ./spawn_probe
//
//   spawn_probe            all of the below, one line each
//   spawn_probe setexec    FixLoadAddress's road: posix_spawn with
//                          POSIX_SPAWN_SETEXEC | _POSIX_SPAWN_DISABLE_ASLR
//                          (0x0100) of this program, the same process id kept
//                          and the slide 0 after (the second image prints
//                          "setexec after")
//   spawn_probe child      what a spawned child prints: its slide and its
//                          working folder
//
// The lines to read:
//   "setexec before: pid P, slide S" then "setexec after: pid P, slide 0x0"
//     - the same P, and slide 0: the second start replaces the image in
//     place with ASLR off (process.cpp FixLoadAddress)
//   "flag child: slide 0x0, cwd /private/tmp" - ChildSpec::fixed_address and
//     posix_spawn_file_actions_addchdir_np (process.cpp ChildStart)
//   "missing program: posix_spawn N (...)" - N is ENOENT (2): the exec's
//     failure is posix_spawn's own answer, no report pipe needed
//   "pipe capacity: N bytes" - ChildSpec::input's cap of 4096 must be <= N
//   "POSIX_SPAWN_SETEXEC 0x..., PIPE_BUF N"
#include <crt_externs.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

constexpr short kDisableAslr = 0x0100;   // _POSIX_SPAWN_DISABLE_ASLR (XNU's spawn_internal.h; M0-s measured it)

unsigned long long Slide() { return static_cast<unsigned long long>(_dyld_get_image_vmaddr_slide(0)); }

int Self(char* path, std::uint32_t size) { return _NSGetExecutablePath(path, &size); }

int SetExec(char** argv) {
    if (std::getenv("SPAWN_PROBE_AGAIN")) {
        unsetenv("SPAWN_PROBE_AGAIN");
        std::printf("setexec after: pid %d, slide 0x%llx\n", getpid(), Slide());
        return 0;
    }
    std::printf("setexec before: pid %d, slide 0x%llx\n", getpid(), Slide());
    std::fflush(stdout);
    char path[4096];
    if (Self(path, sizeof path) != 0) {
        std::printf("setexec: _NSGetExecutablePath failed\n");
        return 1;
    }
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    const int sf = posix_spawnattr_setflags(&attr, static_cast<short>(POSIX_SPAWN_SETEXEC | kDisableAslr));
    setenv("SPAWN_PROBE_AGAIN", "1", 1);
    pid_t pid = -1;
    const int r = posix_spawn(&pid, path, nullptr, &attr, argv, *_NSGetEnviron());
    posix_spawnattr_destroy(&attr);
    std::printf("setexec: returned (it should not): setflags %d, posix_spawn %d (%s)\n", sf, r, std::strerror(r));
    return 1;
}

void FlagChild(const char* self) {
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    const int cd = posix_spawn_file_actions_addchdir_np(&fa, "/tmp");
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, kDisableAslr);
    char arg1[] = "child";
    char* args[] = {const_cast<char*>(self), arg1, nullptr};
    pid_t pid = -1;
    const int r = posix_spawn(&pid, self, &fa, &attr, args, *_NSGetEnviron());
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&fa);
    std::printf("flag child: addchdir_np %d, posix_spawn %d (%s)\n", cd, r, r ? std::strerror(r) : "ok");
    std::fflush(stdout);
    int status = 0;
    if (r == 0) waitpid(pid, &status, 0);
}

void Missing() {
    char prog[] = "/nonexistent/spawn_probe_none";
    char* args[] = {prog, nullptr};
    pid_t pid = -1;
    const int r = posix_spawn(&pid, prog, nullptr, nullptr, args, *_NSGetEnviron());
    std::printf("missing program: posix_spawn %d (%s), pid %d\n", r, r ? std::strerror(r) : "ok", static_cast<int>(pid));
    int status = 0;
    if (r == 0) {
        waitpid(pid, &status, 0);
        std::printf("missing program: the child ran and ended with status 0x%x\n", status);
    }
}

void PipeCapacity() {
    int p[2];
    if (pipe(p) != 0) {
        std::printf("pipe capacity: pipe failed (%s)\n", std::strerror(errno));
        return;
    }
    fcntl(p[1], F_SETFL, fcntl(p[1], F_GETFL) | O_NONBLOCK);
    long n = 0;
    const char b = 'x';
    while (write(p[1], &b, 1) == 1) ++n;
    std::printf("pipe capacity: %ld bytes (one-byte writes until %s)\n", n, std::strerror(errno));
    close(p[0]);
    close(p[1]);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "child") == 0) {
        char cwd[1024] = {};
        std::printf("flag child: slide 0x%llx, cwd %s\n", Slide(), getcwd(cwd, sizeof cwd) ? cwd : "?");
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "setexec") == 0) return SetExec(argv);
    std::printf("POSIX_SPAWN_SETEXEC 0x%x, PIPE_BUF %d\n", static_cast<unsigned>(POSIX_SPAWN_SETEXEC), PIPE_BUF);
    char self[4096];
    if (Self(self, sizeof self) != 0) return 1;
    FlagChild(self);
    Missing();
    PipeCapacity();
    std::fflush(stdout);
    // The second start, in a child of its own so that this process goes on.
    char arg1[] = "setexec";
    char* args[] = {self, arg1, nullptr};
    pid_t pid = -1;
    const int r = posix_spawn(&pid, self, nullptr, nullptr, args, *_NSGetEnviron());
    int status = 0;
    if (r == 0) waitpid(pid, &status, 0);
    std::printf("setexec run: posix_spawn %d, status 0x%x\n", r, status);
    return 0;
}
