// The OS layer's macOS arms run on the system (docs/macos-round.md, wave M1,
// unit M1-o; seams 3, 4, 5, 6, 13, 14). Written for macOS on Apple silicon; it
// builds and runs on Linux too, where it runs the Linux arms of the same files.
//
// It links the backend files themselves - no copy of their code - and asks
// each what the game asks of it, then prints the Darwin facts the unit wrote
// from memory: what mach_vm_allocate answers for a used range and for a start
// off a page's edge, what mprotect answers for a range nothing maps, whether
// dladdr's base is the image's Mach header, and the case of the volume.
//
//   c++ -std=c++20 -O1 -Wall -I src tools/platform_probe/os_darwin_probe.cpp
//       src/os/posix/memory.cpp src/os/posix/module.cpp src/os/posix/env.cpp
//       src/os/posix/running.cpp src/os/posix/named_event.cpp
//       src/os/posix/file_move.cpp src/os/posix/addr_window.cpp -o os_darwin_probe -lpthread
//   (one line)
//   ./os_darwin_probe
//
// No game data, no game code. Each answer is a line: "ok", "FAIL" or "info";
// the last line counts the failures, and the exit code is their number.
#include "os/addr_window.h"
#include "os/env.h"
#include "os/file_move.h"
#include "os/memory.h"
#include "os/module.h"
#include "os/named_event.h"
#include "os/running.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <mach/mach_error.h>
#include <mach/mach_vm.h>
#endif

extern char** environ;

namespace os = bof3::os;
namespace fs = std::filesystem;

namespace {

int g_fail = 0;

void Line(const char* name, int kind, const char* fmt, ...) {   // kind: 1 ok, 0 FAIL, -1 info
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::printf("%-44s %s  %s\n", name, kind > 0 ? "ok  " : kind == 0 ? "FAIL" : "info", buf);
    if (kind == 0) ++g_fail;
}

void Check(const char* name, bool ok, const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    Line(name, ok ? 1 : 0, "%s", buf);
}

unsigned long long U(std::uintptr_t v) { return static_cast<unsigned long long>(v); }
unsigned long long U(const void* p) { return static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(p)); }

const char* StateName(os::MemState s) {
    return s == os::MemState::Free ? "free" : s == os::MemState::Reserved ? "reserved" : "committed";
}

// A free place of `bytes` on a 64 KB edge, above 4 GB: mapped anywhere and given back.
std::uintptr_t FreePlace(std::size_t bytes) {
    void* p = mmap(nullptr, bytes + 0x10000, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) return 0;
    munmap(p, bytes + 0x10000);
    return (reinterpret_cast<std::uintptr_t>(p) + 0xFFFF) & ~std::uintptr_t{0xFFFF};
}

void Memory(std::size_t page) {
    std::printf("-- memory (seam 5): a fixed place, its pages, and the query (seam 4)\n");
    const std::size_t big = 64 * page;
    const std::uintptr_t place = FreePlace(big);
    char* const at = reinterpret_cast<char*>(place);
    void* r = os::MemReserve(at, big);
    {
        const bool ok_ = r == at;
        Check("MemReserve at a free place", ok_, "asked 0x%llx, got 0x%llx (errno %d)", U(place), U(r), errno);
    }
    if (r != at) return;
    os::MemInfo m;
    {
        const bool ok_ = os::MemQuery(at + page, &m) && m.state == os::MemState::Reserved && m.is_private &&
                                             !m.readable && m.base <= place + page && m.base + m.size > place + page;
        Check("MemQuery: reserved, private", ok_,
          "state %s, base 0x%llx, size 0x%llx, private %d", StateName(m.state), U(m.base), U(m.size), m.is_private);
    }
    errno = 0;
    void* again = os::MemReserve(at, big);
    const int again_errno = errno;
    {
        const bool ok_ = again == nullptr && again_errno == EEXIST;
        Check("MemReserve over a used range: refused", ok_, "got 0x%llx, errno %d (%s)",
          U(again), again_errno, std::strerror(again_errno));
    }
    errno = 0;
    void* off = os::MemReserve(at + big + 0x1000, page);
    const int off_errno = errno;
    {
        const bool ok_ = page == 0x1000 ? off != nullptr : off == nullptr && off_errno == EINVAL;
        Check("MemReserve off a page's edge: refused", ok_,
          "page 0x%zx, got 0x%llx, errno %d", page, U(off), off_errno);
    }
    if (off) os::MemRelease(off, page);
    errno = 0;
    void* low = os::MemReserve(reinterpret_cast<void*>(0x10000000), page);
    const int low_errno = errno;
    Line("MemReserve at 0x10000000", -1, "got 0x%llx, errno %d (%s)", U(low), low_errno, std::strerror(low_errno));
    if (low) os::MemRelease(low, page);

    void* c = os::MemCommit(at + 2 * page, 2 * page, os::Prot::ReadWrite);
    bool wrote = false;
    if (c == at + 2 * page) {
        std::memset(c, 0x5A, 2 * page);
        wrote = true;
    }
    {
        const bool ok_ = c == at + 2 * page && wrote && os::MemQuery(at + 2 * page, &m) &&
                                                  m.state == os::MemState::Committed && m.writable && m.is_private;
        Check("MemCommit inside the reservation", ok_,
          "got 0x%llx; state %s, base 0x%llx, size 0x%llx, w %d", U(c), StateName(m.state), U(m.base), U(m.size), m.writable);
    }
    errno = 0;
    void* half = os::MemCommit(at + 4 * page + 0x1000, 0x1000, os::Prot::ReadWrite);
    const int half_errno = errno;
    {
        const bool ok_ = page == 0x1000 ? half != nullptr : half == nullptr && half_errno == EINVAL;
        Check("MemCommit off a page's edge", ok_,
          "got 0x%llx, errno %d", U(half), half_errno);
    }
    os::ProtSave saved;
    {
        const bool ok_ = os::MemProtect(at + 2 * page + 8, 4, os::Prot::Read, &saved) &&
                                               os::MemQuery(at + 2 * page, &m) && m.readable && !m.writable &&
                                               os::MemRestore(at + 2 * page + 8, 4, saved) && os::MemQuery(at + 2 * page, &m) &&
                                               m.writable;
        Check("MemProtect read-only and back", ok_,
          "saved 0x%x", saved.native);
    }
    {
        const bool ok_ = os::MemDecommit(at + 2 * page, 2 * page) && os::MemQuery(at + 2 * page, &m) &&
                             m.state == os::MemState::Reserved;
        Check("MemDecommit", ok_,
          "state %s", StateName(m.state));
    }
    {
        const bool ok_ = os::MemRelease(at, big) && os::MemQuery(at + page, &m) && m.state == os::MemState::Free &&
                                       m.base == place + page;
        Check("MemRelease, then free", ok_,
          "state %s, base 0x%llx (asked 0x%llx), size 0x%llx", StateName(m.state), U(m.base), U(place + page), U(m.size));
    }

    // A commit where nothing is mapped: made from nothing, as Windows does.
    errno = 0;
    const int mp = mprotect(at, page, PROT_READ | PROT_WRITE);
    Line("mprotect where nothing is mapped", -1, "%d, errno %d (%s)", mp, mp ? errno : 0, mp ? std::strerror(errno) : "");
    void* made = os::MemCommit(at, page, os::Prot::ReadWrite);
    {
        const bool ok_ = made == at;
        Check("MemCommit where nothing is mapped", ok_, "got 0x%llx", U(made));
    }
    if (made) os::MemRelease(made, page);

    // The query of a file's mapping and of the heap.
    char self[PATH_MAX] = "";
    std::string exe;
    if (os::ExecutablePath(&exe)) std::snprintf(self, sizeof self, "%s", exe.c_str());
    const int fd = open(self, O_RDONLY);
    void* file = fd >= 0 ? mmap(nullptr, page, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
    if (file != MAP_FAILED) {
        {
            const bool ok_ = os::MemQuery(file, &m) && !m.is_private && m.readable;
            Check("MemQuery: a file's mapping is not private", ok_,
              "private %d, r %d", m.is_private, m.readable);
        }
        munmap(file, page);
    }
    if (fd >= 0) close(fd);
    void* heap = std::malloc(1 << 20);
    {
        const bool ok_ = os::MemQuery(heap, &m) && m.is_private && m.writable;
        Check("MemQuery: the heap is private", ok_, "private %d, state %s",
          m.is_private, StateName(m.state));
    }
    std::free(heap);

#if defined(__APPLE__)
    // What Mach answers, as the arms read it (from memory before this probe).
    const std::uintptr_t p2 = FreePlace(big);
    mach_vm_address_t a = p2;
    kern_return_t kr = mach_vm_allocate(mach_task_self(), &a, big, VM_FLAGS_FIXED);
    Line("mach_vm_allocate FIXED at a free place", -1, "%d (%s), at 0x%llx", kr, mach_error_string(kr), U(a));
    mach_vm_address_t b = p2;
    kr = mach_vm_allocate(mach_task_self(), &b, big, VM_FLAGS_FIXED);
    {
        const bool ok_ = kr == KERN_NO_SPACE;
        Check("mach_vm_allocate FIXED over it: KERN_NO_SPACE", ok_, "%d (%s)", kr, mach_error_string(kr));
    }
    munmap(reinterpret_cast<void*>(p2), big);
    mach_vm_address_t c2 = p2 + 0x1000;
    kr = mach_vm_allocate(mach_task_self(), &c2, page, VM_FLAGS_FIXED);
    Line("mach_vm_allocate FIXED off a page's edge", -1, "%d (%s), asked 0x%llx, got 0x%llx", kr, mach_error_string(kr),
         U(p2 + 0x1000), U(c2));
    if (kr == KERN_SUCCESS) munmap(reinterpret_cast<void*>(c2), page);
    mach_vm_address_t d = 0x10000000;
    kr = mach_vm_allocate(mach_task_self(), &d, page, VM_FLAGS_FIXED);
    Line("mach_vm_allocate FIXED below 4 GB", -1, "%d (%s)", kr, mach_error_string(kr));
#endif
}

void Fence() {
    std::printf("-- the low fence (seam 6)\n");
    os::Fenced f;
    os::FenceRange(0x10000, 0x100000000ull, &f);
#if defined(__APPLE__)
    {
        const bool ok_ = f.error == 0 && f.bytes == 0 && f.held == 0x100000000ull - 0x10000;
        Check("FenceRange: __PAGEZERO holds [64 KB, 4 GB)", ok_,
          "error %d, bytes 0x%llx, held 0x%llx, __PAGEZERO 0x%llx..0x%llx", f.error, U(f.bytes), U(f.held), U(f.pagezero_lo),
          U(f.pagezero_hi));
    }
#else
    Line("FenceRange [64 KB, 4 GB)", -1, "error %d, bytes 0x%llx, held 0x%llx", f.error, U(f.bytes), U(f.held));
#endif
    const os::AddrWindow w = os::ReserveAddrWindow();
    {
        const bool ok_ = w.base != 0 && w.base % 0x100000000ull == 0;
        Check("ReserveAddrWindow", ok_, "base 0x%llx, hint 0x%llx, error %d", U(w.base),
          U(w.hint), w.error);
    }
}

int Anchor() { return 1; }

void Module() {
    std::printf("-- the loaded image (seam 3)\n");
    os::ModuleImageInfo im;
    const bool found = os::ModuleImage(reinterpret_cast<const void*>(&Anchor), &im);
    Dl_info info{};
    const bool dl = dladdr(reinterpret_cast<const void*>(&Anchor), &info) != 0;
    {
        const bool ok_ = found && im.base != 0 && im.extent != 0 && !im.parts.empty();
        Check("ModuleImage of our code", ok_,
          "base 0x%llx, extent 0x%llx, %zu parts", U(im.base), U(im.extent), im.parts.size());
    }
    {
        const bool ok_ = dl && im.base == reinterpret_cast<std::uintptr_t>(info.dli_fbase);
        Check("its base is dladdr's", ok_, "dladdr's 0x%llx",
          U(info.dli_fbase));
    }
#if defined(__APPLE__)
    {
        const bool ok_ = im.base == reinterpret_cast<std::uintptr_t>(_dyld_get_image_header(0));
        Check("its base is dyld's image 0", ok_,
          "image 0 at 0x%llx, %u images", U(_dyld_get_image_header(0)), _dyld_image_count());
    }
#endif
    for (const os::ModulePart& p : im.parts)
        Line("  part", -1, "0x%llx..0x%llx r%d x%d", U(p.lo), U(p.hi), p.readable, p.executable);
    static int data_word = 7;
    os::ModuleImageInfo again;
    {
        const bool ok_ = os::ModuleImage(&data_word, &again) && again.base == im.base;
        Check("ModuleImage of our data", ok_, "base 0x%llx", U(again.base));
    }
    void* heap = std::malloc(64);
    {
        const bool ok_ = !os::ModuleImage(heap, &again);
        Check("ModuleImage of the heap: none", ok_, "");
    }
    std::free(heap);
    os::ModuleImageInfo libc;
    const bool lc = os::ModuleImage(reinterpret_cast<const void*>(&std::strlen), &libc);
    {
        const bool ok_ = lc && libc.base != im.base;
        Check("ModuleImage of the C library", ok_, "base 0x%llx", U(libc.base));
    }
    std::string id;
    const bool has = os::ModuleBuildId(reinterpret_cast<const void*>(&Anchor), &id);
    {
        const bool ok_ = has && !id.empty();
        Check("ModuleBuildId", ok_, "%s", has ? id.c_str() : "(none)");
    }
}

void Env(const char* argv0) {
    std::printf("-- the program's path, the thread (seams 4, 13)\n");
    std::string exe;
    char real[PATH_MAX] = "";
    const bool ok = os::ExecutablePath(&exe);
    const bool r = realpath(argv0, real) != nullptr;
    {
        const bool ok_ = ok && r && exe == real;
        Check("ExecutablePath", ok_, "\"%s\" (realpath of argv[0] \"%s\")", exe.c_str(), real);
    }
    std::string mod;
    std::uintptr_t base = 0;
    {
        const bool ok_ = os::ModulePath(reinterpret_cast<const void*>(&Anchor), &mod, &base) && mod == exe;
        Check("ModulePath of our code", ok_,
          "\"%s\", base 0x%llx", mod.c_str(), U(base));
    }
    const std::uint32_t mine = os::ThreadId();
    std::uint32_t other = 0;
    std::thread t([&] { other = os::ThreadId(); });
    t.join();
    {
        const bool ok_ = mine != 0 && other != 0 && mine != other;
        Check("ThreadId: two threads, two numbers", ok_, "%u and %u", mine, other);
    }
#if defined(__APPLE__)
    void* const top = pthread_get_stackaddr_np(pthread_self());
    const std::size_t size = pthread_get_stacksize_np(pthread_self());
    char here;
    {
        const bool ok_ = &here < static_cast<char*>(top) && &here >= static_cast<char*>(top) - size;
        Check("the main thread's stack holds a local", ok_,
          "top 0x%llx, size 0x%zx, a local at 0x%llx", U(top), size, U(&here));
    }
    std::thread s([] {
        void* const t2 = pthread_get_stackaddr_np(pthread_self());
        const std::size_t z = pthread_get_stacksize_np(pthread_self());
        char h;
        {
            const bool ok_ = &h < static_cast<char*>(t2) && &h >= static_cast<char*>(t2) - z;
            Check("a thread's stack holds a local", ok_,
              "top 0x%llx, size 0x%zx", U(t2), z);
        }
    });
    s.join();
#endif
}

void Running(const char* argv0) {
    std::printf("-- the processes (seam 4)\n");
    const std::string self = fs::path(argv0).filename().string();
    {
        const bool ok_ = os::ProgramsRunning(self.c_str()) >= 1;
        Check("ProgramsRunning(this program) >= 1", ok_, "%d for \"%s\"",
          os::ProgramsRunning(self.c_str()), self.c_str());
    }
    {
        const bool ok_ = os::ProgramsRunning("bof3x_no_such_program_at_all") == 0;
        Check("ProgramsRunning(no such program) == 0", ok_, "");
    }
    errno = 0;
    {
        const bool ok_ = os::ProgramsRunning("a/b") == -1 && errno == EINVAL;
        Check("ProgramsRunning(a path) refused", ok_, "");
    }
    // A copy under a name longer than the system's short name, started and counted.
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path(ec) / ("bof3x_os_probe_" + std::to_string(getpid()));
    fs::create_directories(dir, ec);
    const fs::path copy = dir / "bof3x_a_program_name_longer_than_sixteen";
    fs::copy_file(fs::path(argv0), copy, fs::copy_options::overwrite_existing, ec);
    pid_t child = -1;
    std::string path = copy.string();
    char* args[] = {path.data(), const_cast<char*>("--sleep"), nullptr};
    if (!ec && posix_spawn(&child, path.c_str(), nullptr, nullptr, args, environ) == 0) {
        const std::string leaf = copy.filename().string();
        int n = 0;
        for (int i = 0; i < 50 && (n = os::ProgramsRunning(leaf.c_str())) != 1; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        {
            const bool ok_ = n == 1;
            Check("ProgramsRunning(a long name) == 1", ok_, "%d for \"%s\"", n, leaf.c_str());
        }
        {
            const bool ok_ = os::ProgramsRunning(leaf.substr(0, 16).c_str()) == 0;
            Check("ProgramsRunning(its first 16 bytes) == 0", ok_, "");
        }
        kill(child, SIGKILL);
        int st = 0;
        waitpid(child, &st, 0);
    } else {
        Line("ProgramsRunning(a long name)", 0, "the copy was not started");
    }
    fs::remove_all(dir, ec);
}

void Named() {
    std::printf("-- the named event (seam 13)\n");
    const std::string name = "bof3x_os_probe_" + std::to_string(getpid());
    os::NamedEvent* e = os::CreateNamedEvent(name.c_str());
    {
        const bool ok_ = e != nullptr;
        Check("CreateNamedEvent", ok_, "\"/%s\", errno %d; %s", name.c_str(), e ? 0 : errno, os::NamedEventWaitWay());
    }
    if (!e) return;
    auto t0 = std::chrono::steady_clock::now();
    const bool timed_out = !os::WaitNamedEvent(e, 50);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    {
        const bool ok_ = timed_out && errno == ETIMEDOUT && ms >= 49 && ms < 500;
        Check("WaitNamedEvent(50 ms), nothing set", ok_, "%.1f ms", ms);
    }
    sem_t* other = sem_open(("/" + name).c_str(), 0);
    {
        const bool ok_ = other != SEM_FAILED;
        Check("sem_open by name, as a driver", ok_, "errno %d", other == SEM_FAILED ? errno : 0);
    }
    if (other != SEM_FAILED) {
        std::thread setter([other] {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            sem_post(other);
        });
        t0 = std::chrono::steady_clock::now();
        const bool got = os::WaitNamedEvent(e, 2000);
        const double gms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        setter.join();
        {
            const bool ok_ = got && gms < 1000;
            Check("WaitNamedEvent, set by name", ok_, "%.1f ms", gms);
        }
        sem_close(other);
    }
    os::CloseNamedEvent(e);
    {
        const bool ok_ = sem_open(("/" + name).c_str(), 0) == SEM_FAILED;
        Check("closed: the name is gone", ok_, "");
    }
}

void Files() {
    std::printf("-- the file system (seams 13, 14)\n");
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path(ec) / ("bof3x_os_probe_files_" + std::to_string(getpid()));
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const fs::path a = dir / "BISLPS1A.DAT", b = dir / "BISLPS1B.DAT", c = dir / "BISLPS1C.DAT";
    std::FILE* f = std::fopen(a.c_str(), "wb");
    if (f) std::fputs("a", f), std::fclose(f);
    f = std::fopen(b.c_str(), "wb");
    if (f) std::fputs("b", f), std::fclose(f);
    {
        const bool ok_ = os::MoveFileKeep(a, b) == os::MoveResult::TargetExists;
        Check("MoveFileKeep onto a file: refused", ok_, "way %d",
          os::MoveFileKeepWay());
    }
    {
        const bool ok_ = os::MoveFileKeep(a, c) == os::MoveResult::Moved && !fs::exists(a, ec);
        Check("MoveFileKeep to a free name", ok_, "way %d",
          os::MoveFileKeepWay());
    }
    struct stat lower {};
    const bool folds = stat((dir / "bislps1c.dat").c_str(), &lower) == 0;
    Line("the volume of the temporary folder", -1, "%s (bislps1c.dat %s BISLPS1C.DAT)", folds ? "ignores case" : "looks at case",
         folds ? "opens" : "does not open");
    fs::remove_all(dir, ec);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--sleep") == 0) {
        std::this_thread::sleep_for(std::chrono::seconds(20));
        return 0;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    const std::size_t page = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
#if defined(__APPLE__)
    std::printf("os_darwin_probe: macOS, page 0x%zx\n", page);
#else
    std::printf("os_darwin_probe: not macOS (the Linux arms), page 0x%zx\n", page);
#endif
    Memory(page);
    Fence();
    Module();
    Env(argv[0]);
    Running(argv[0]);
    Named();
    Files();
    std::printf("result: %d failed\n", g_fail);
    return g_fail;
}
