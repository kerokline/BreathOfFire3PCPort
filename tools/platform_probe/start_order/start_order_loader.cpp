// The loader road (start_order.cpp says what the probe asks): a small program
// that does its own work first - here it maps the window's place, as the game
// would - and then loads the game as a library with dlopen and calls into it.
// The lines show whether anything of the library, or of a library it links,
// ran before the loader's main.
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>

#include <cstdio>

extern "C" void so_mark(const char* who, const char* what);

int main(int argc, char** argv) {
    so_mark("start_loader", "main");
    mach_vm_address_t addr = 0x200000000000ull;
    const kern_return_t kr = mach_vm_allocate(mach_task_self(), &addr, 0x100000000ull, VM_FLAGS_FIXED);
    std::printf("  start_loader: mach_vm_allocate of the window's place with VM_FLAGS_FIXED: %d (%s)\n", kr,
                kr == KERN_SUCCESS ? "mapped" : mach_error_string(kr));
    std::fflush(stdout);
    const char* path = argc > 1 ? argv[1] : "./libgame.dylib";
    void* game = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!game) {
        std::printf("  start_loader: dlopen(%s) failed: %s\n", path, dlerror());
        return 0;
    }
    so_mark("start_loader", "dlopen returned");
    if (auto entry = reinterpret_cast<void (*)()>(dlsym(game, "so_game_entry"))) entry();
    return 0;
}
