// The start order on macOS (docs/macos-round.md, wave M0, unit M0-s; seam 2).
//
// On Linux the based image maps its 4 GB window from a .preinit_array entry,
// which runs before any initialiser of the program or of a shared library
// (src/hook/exe_host_posix.cpp). Mach-O has no such section. This probe asks
// which of three roads runs first on macOS, and before what:
//
//   a constructor by priority   __attribute__((constructor(101)))
//   a __mod_init_func entry     a function pointer put in that section by hand
//   a loader program            a small main that maps the window, then
//                               dlopen()s the game as a library
//
// Each initialiser prints one line as it runs, so the order of the lines is
// the order. The pieces (built by start_order.sh):
//
//   libdep.dylib    a shared library the program links, standing for a
//                   shared SDL: its constructor and a C++ static
//   start_static    this file and start_order_other.cpp, linked with libdep
//                   and with SDL's static library (SDL_GetVersion is called,
//                   so SDL's objects are in it)
//   libgame.dylib   this file built as a library (-DSO_LIBRARY), linked with
//                   libdep, for the loader
//   start_loader    start_order_loader.cpp: main maps, then dlopen(libgame)
//
// In each image's first initialiser the probe also asks whether the window's
// place (0x200000000000, 4 GB; the window probe's, docs/platform-probes.md 6)
// is still free, and prints the image's slide.
//
// Then the load address (call 6): `start_static spawn` starts itself four
// times by posix_spawn, twice plainly and twice with the flag
// _POSIX_SPAWN_DISABLE_ASLR (0x0100, a private flag of Apple's spawn.h, read
// from XNU's sources: not in the public header). Each child prints its
// image's address. The same address in both flagged children, and a slide
// of 0, is the answer that the flag holds.
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef SO_LIBRARY
#include <SDL3/SDL.h>
#endif

#ifdef SO_LIBRARY
#define SO_WHO "libgame"
#else
#define SO_WHO "start_static"
#endif

extern "C" void so_mark(const char* who, const char* what);   // libdep's
extern char** environ;

namespace {

void WindowFree(const char* who) {
    mach_vm_address_t addr = 0x200000000000ull;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    const kern_return_t kr = mach_vm_region(mach_task_self(), &addr, &size, VM_REGION_BASIC_INFO_64,
                                            reinterpret_cast<vm_region_info_t>(&info), &count, &object);
    const bool free = kr != KERN_SUCCESS || addr >= 0x200000000000ull + 0x100000000ull;
    std::printf("  %s: the window's place [0x200000000000, +4 GB) is %s (first region at or above it: 0x%llx)\n", who,
                free ? "free" : "TAKEN", static_cast<unsigned long long>(kr == KERN_SUCCESS ? addr : 0));
    std::fflush(stdout);
}

struct Static {
    Static() { so_mark(SO_WHO, "C++ static of start_order.cpp"); }
} g_static;

}  // namespace

__attribute__((constructor(101))) static void Ctor101() {
    so_mark(SO_WHO, "constructor(101)");
    WindowFree(SO_WHO);
}
__attribute__((constructor(65535))) static void Ctor65535() { so_mark(SO_WHO, "constructor(65535)"); }
__attribute__((constructor)) static void CtorPlain() { so_mark(SO_WHO, "constructor (no priority)"); }

extern "C" void SoModInit() { so_mark(SO_WHO, "__mod_init_func entry (by hand)"); }
__attribute__((used, section("__DATA,__mod_init_func,mod_init_funcs"))) static void (*const kModInit)() = SoModInit;

#ifndef SO_LIBRARY
static int Spawn(char** argv) {
    const char* self = argv[0];
    for (int flagged = 0; flagged < 2; ++flagged)
        for (int i = 0; i < 2; ++i) {
            posix_spawnattr_t attr;
            posix_spawnattr_init(&attr);
            short flags = 0;
            if (flagged) flags |= 0x0100;   // _POSIX_SPAWN_DISABLE_ASLR (XNU's bsd/sys/spawn_internal.h)
            const int sf = posix_spawnattr_setflags(&attr, flags);
            char arg1[] = "child";
            char* args[] = {const_cast<char*>(self), arg1, nullptr};
            pid_t pid = 0;
            const int r = posix_spawn(&pid, self, nullptr, &attr, args, environ);
            posix_spawnattr_destroy(&attr);
            std::printf("spawn %s #%d: setflags %d, posix_spawn %d (%s)\n", flagged ? "with 0x0100" : "plain", i, sf, r,
                        r ? std::strerror(r) : "ok");
            std::fflush(stdout);
            int status = 0;
            if (r == 0) waitpid(pid, &status, 0);
        }
    return 0;
}
#endif

#ifdef SO_LIBRARY
extern "C" void so_game_entry() { so_mark(SO_WHO, "the library's entry, called by the loader"); }
#else
int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "child") == 0) {
        std::printf("  child: image at %p, slide 0x%lx, main at %p\n", static_cast<const void*>(_dyld_get_image_header(0)),
                    static_cast<unsigned long>(_dyld_get_image_vmaddr_slide(0)), reinterpret_cast<void*>(&main));
        return 0;
    }
    so_mark(SO_WHO, "main");
    const int v = SDL_GetVersion();   // SDL's static objects are in this program
    std::printf("  SDL %d.%d.%d linked static\n", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v));
    std::fflush(stdout);
    if (argc > 1 && std::strcmp(argv[1], "spawn") == 0) return Spawn(argv);
    return 0;
}
#endif
