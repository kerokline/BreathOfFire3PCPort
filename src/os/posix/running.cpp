// bof3::os, what runs on POSIX: the processes under /proc (macOS: libproc's
// list); no window classes. See os/running.h.
#include "os/running.h"

#if defined(__APPLE__)
#include <errno.h>
#include <libproc.h>
#include <sys/param.h>

#include <cstring>
#include <vector>
#else
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include <cstring>
#include <memory>
#include <string>
#endif

namespace bof3::os {

#if defined(__APPLE__)
// macOS (docs/macos-round.md 1.3, seam 4): no /proc. libproc's list of the
// system's processes (proc_listpids), and each one's program file
// (proc_pidpath), its last part compared with `file` byte for byte, as Linux
// compares /proc/<id>/comm. Where the path is not given (a process that ended
// since the list, or one this process may not ask about), its short name
// (proc_name) settles it, as /proc/<id>/comm does where /proc/<id>/exe cannot
// be read: the whole name, or its first MAXCOMLEN bytes for a longer `file`.
int ProgramsRunning(const char* file) noexcept {
    if (!file || !*file || std::strchr(file, '/')) {
        errno = EINVAL;
        return -1;
    }
    try {
        const std::size_t want = std::strlen(file);
        // The list, with room for those started between the two calls.
        const int need = proc_listpids(PROC_ALL_PIDS, 0, nullptr, 0);
        if (need <= 0) return -1;
        std::vector<pid_t> ids(static_cast<std::size_t>(need) / sizeof(pid_t) + 64);
        const int got = proc_listpids(PROC_ALL_PIDS, 0, ids.data(), static_cast<int>(ids.size() * sizeof(pid_t)));
        if (got <= 0) return -1;
        ids.resize(static_cast<std::size_t>(got) / sizeof(pid_t));
        int count = 0;
        char path[PROC_PIDPATHINFO_MAXSIZE];
        char name[2 * MAXCOMLEN + 1];
        for (const pid_t id : ids) {
            if (id <= 0) continue;   // 0: the kernel's own task, never a program
            if (proc_pidpath(id, path, sizeof path) > 0) {
                const char* leaf = std::strrchr(path, '/');
                if (std::strcmp(leaf ? leaf + 1 : path, file) == 0) ++count;
                continue;
            }
            const int n = proc_name(id, name, sizeof name);
            if (n <= 0) continue;   // ended since the list
            name[static_cast<std::size_t>(n) < sizeof name ? static_cast<std::size_t>(n) : sizeof name - 1] = '\0';
            const std::size_t len = std::strlen(name);
            if (len == want ? std::strcmp(name, file) == 0
                            : len >= MAXCOMLEN && len < want && std::strncmp(name, file, len) == 0)
                ++count;
        }
        return count;
    } catch (...) {
        errno = ENOMEM;
        return -1;
    }
}
#else
namespace {

constexpr std::size_t kCommBytes = 15;   // TASK_COMM_LEN less its NUL: /proc/<id>/comm holds no more

// The text of a small file of /proc, its new line taken off; empty when it cannot be read.
std::string Small(const std::string& path) {
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return std::string();
    char buf[64];
    const ssize_t n = read(fd, buf, sizeof buf);
    close(fd);
    if (n <= 0) return std::string();
    std::string s(buf, static_cast<std::size_t>(n));
    while (!s.empty() && (s.back() == '\n' || s.back() == '\0')) s.pop_back();
    return s;
}

}  // namespace

int ProgramsRunning(const char* file) noexcept {
    if (!file || !*file || std::strchr(file, '/')) {
        errno = EINVAL;
        return -1;
    }
    try {
        const std::string want(file);
        const std::string comm = want.substr(0, kCommBytes);
        struct DirCloser {
            void operator()(DIR* d) const noexcept {
                if (d) closedir(d);
            }
        };
        std::unique_ptr<DIR, DirCloser> proc(opendir("/proc"));
        if (!proc) return -1;
        int count = 0;
        for (const dirent* d; (d = readdir(proc.get())) != nullptr;) {
            const char* id = d->d_name;
            if (!*id || std::strspn(id, "0123456789") != std::strlen(id)) continue;
            const std::string dir = std::string("/proc/") + id;
            if (Small(dir + "/comm") != comm) continue;
            if (want.size() > kCommBytes) {
                // The name was cut: the program's own file settles it, when this process may read the link.
                char link[4096];
                const ssize_t n = readlink((dir + "/exe").c_str(), link, sizeof link - 1);
                if (n > 0) {
                    link[n] = '\0';
                    const char* leaf = std::strrchr(link, '/');
                    if (std::strcmp(leaf ? leaf + 1 : link, file) != 0) continue;
                }
            }
            ++count;
        }
        return count;
    } catch (...) {
        errno = ENOMEM;
        return -1;
    }
}
#endif

bool WindowClassOpen(const char*) noexcept {
    errno = ENOSYS;
    return false;
}

}  // namespace bof3::os
