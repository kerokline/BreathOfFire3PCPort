#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os on POSIX: a run on a stack the caller placed, and what holds a
// range (os/placed.h). The switch is own_stack.cpp's: getcontext, makecontext
// over the caller's range, swapcontext there and back; while the run is on
// it, CurrentStack (posix/thread.cpp) answers its range (own_stack_range.h).
// Android: a thread of its own whose stack is the range (pthread_attr_setstack),
// and the caller waits for it. Not a switch of the calling thread's stack, as
// on Linux: the Java runtime (ART) refuses every call into Java from a thread
// whose stack pointer lies below the stack it recorded for that thread - SDL's
// audio, video and pad calls go through Java - with a StackOverflowError that
// ends the process (measured, wave N2 of docs/android-round.md: SoundSdl_Start's
// SDL_InitSubSystem on the window's stack, x86-64 emulator, API 35). A thread
// made on the range has the range as its stack when SDL attaches it to Java.
// macOS: the calling thread's stack switched by Bof3Os_StackSwitch
// (os/posix/stack_switch.h, defined in posix/own_stack.cpp), with no ucontext
// call (docs/macos-round.md 1.3 seam 9; the owner's call 5). Not Android's
// thread: Cocoa's window and event calls, which SDL's video makes, belong to
// the process's main thread (from memory, not measured here), and the engine
// runs here from the main thread.
#include "os/placed.h"

// The switch body (macOS's) where it is used: on a Mac, and on Linux when a
// test build sets it with BOF3_OS_OWN_SWITCH (posix/own_stack.cpp says why).
#if defined(__APPLE__) && !defined(BOF3_OS_PLACED_SWITCH)
#define BOF3_OS_PLACED_SWITCH 1
#endif
#if defined(BOF3_OS_PLACED_SWITCH) && defined(__ANDROID__)
#error "os/placed: Android's placed stack is a thread of its own (above), not the switch"
#endif

#include <cerrno>
#include <cstdio>
#include <cstring>

#if defined(__ANDROID__)
#include <pthread.h>
#elif defined(BOF3_OS_PLACED_SWITCH)
#include <cstdint>
#else
#include <ucontext.h>
#endif
#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_error.h>
#include <mach/mach_vm.h>
#endif

#include "os/posix/own_stack_range.h"
#if defined(BOF3_OS_PLACED_SWITCH)
#include "os/posix/stack_switch.h"
#endif

#if !defined(__i386__) && !defined(__x86_64__) && !defined(__aarch64__)
#error "os/placed: written for x86 and ARM64 (glibc's getcontext, makecontext and swapcontext on each; our own switch on Android and macOS), as os/own_stack is"
#endif

namespace bof3::os {

namespace {

thread_local const StackRange* t_placed = nullptr;   // the placed stack this thread runs on, if any

#if defined(__ANDROID__)

struct Run {
    void (*fn)(void*);
    void* arg;
    StackRange range;
};

// The placed thread: the range is its stack, and CurrentStack answers it.
void* Entry(void* run) noexcept {
    Run* const r = static_cast<Run*>(run);
    t_placed = &r->range;
    r->fn(r->arg);
    t_placed = nullptr;
    return nullptr;
}

#elif defined(BOF3_OS_PLACED_SWITCH)

struct Run {
    void (*fn)(void*);
    void* arg;
    void* back = nullptr;    // the caller's sp, where the run returns to
    void* there = nullptr;   // the range's sp: StackFirstFrame's, then where the run left it
};

// The range's first and only frame (StackFirstFrame): fn, then the caller's
// stack again. Never resumed after that switch: the frame has nothing above
// it to return to.
void Entry(void* run) noexcept {
    Run* const r = static_cast<Run*>(run);
    r->fn(r->arg);
    Bof3Os_StackSwitch(&r->there, r->back);
    __builtin_trap();
}

#else
struct Run {
    void (*fn)(void*);
    void* arg;
    ucontext_t back;
    ucontext_t there;
};
thread_local Run* t_run = nullptr;

void Entry() noexcept {
    Run* const r = t_run;
    r->fn(r->arg);
    // uc_link is null: back by hand, so the caller's context resumes after
    // its swapcontext. Fails only if sigprocmask does; there is no caller to
    // tell, and running on would fall off the context's end.
    swapcontext(&r->there, &r->back);
    __builtin_trap();
}
#endif

}  // namespace

bool PlacedStack(StackRange* out) noexcept {
    if (!t_placed) return false;
    *out = *t_placed;
    return true;
}

bool RunOnPlacedStack(void* limit, void* base, void (*fn)(void*), void* arg) noexcept {
    if (!limit || !base || static_cast<char*>(base) <= static_cast<char*>(limit) || !fn || t_placed) {
        errno = EINVAL;
        return false;
    }
#if defined(__ANDROID__)
    // The whole range is the thread's stack; bionic keeps the thread's own
    // block and TLS in a mapping of its own when the caller gives the stack.
    // The calling thread waits: one thread runs at a time, as on Linux.
    Run r{fn, arg, StackRange{limit, base}};
    pthread_attr_t attr;
    int e = pthread_attr_init(&attr);
    if (e == 0) {
        e = pthread_attr_setstack(&attr, limit, static_cast<std::size_t>(static_cast<char*>(base) - static_cast<char*>(limit)));
        pthread_t th;
        if (e == 0) e = pthread_create(&th, &attr, &Entry, &r);
        pthread_attr_destroy(&attr);
        if (e == 0) e = pthread_join(th, nullptr);
    }
    if (e != 0) {
        errno = e;
        return false;
    }
    return true;
#elif defined(BOF3_OS_PLACED_SWITCH)
    // StackFirstFrame stops the process on a top that is not 16-aligned and
    // writes its first frame (176 bytes on ARM64, 64 on x86-64) under it: a
    // misaligned top or a range too small for the frame is refused here
    // instead, with nothing run, as Windows refuses the first.
    if (reinterpret_cast<std::uintptr_t>(base) % 16 != 0 || static_cast<std::size_t>(static_cast<char*>(base) - static_cast<char*>(limit)) < 256) {
        errno = EINVAL;
        return false;
    }
    Run r{fn, arg};
    r.there = StackFirstFrame(base, &Entry, &r);
    const StackRange range{limit, base};
    t_placed = &range;
    Bof3Os_StackSwitch(&r.back, r.there);   // never fails
    t_placed = nullptr;
    return true;
#else
    Run r{fn, arg, {}, {}};
    if (getcontext(&r.there) != 0) return false;
    r.there.uc_stack.ss_sp = limit;
    r.there.uc_stack.ss_size = static_cast<std::size_t>(static_cast<char*>(base) - static_cast<char*>(limit));
    r.there.uc_link = nullptr;
    makecontext(&r.there, reinterpret_cast<void (*)()>(&Entry), 0);
    const StackRange range{limit, base};
    Run* const outer_run = t_run;
    t_run = &r;
    t_placed = &range;
    const int switched = swapcontext(&r.back, &r.there);
    t_placed = nullptr;
    t_run = outer_run;
    return switched == 0;
#endif
}

std::string MemHolders(std::uintptr_t lo, std::uintptr_t hi) {
    std::string out;
#if defined(__APPLE__)
    // No /proc on a Mac: the task's regions by mach_vm_region, as
    // tools/platform_probe/lowmem_probe.cpp walks them on the macos-15
    // runner. One line per region: "lo-hi prot rwx max rwx".
    mach_vm_address_t at = lo;
    while (at < hi) {
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        const kern_return_t kr = mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64,
                                                reinterpret_cast<vm_region_info_t>(&info), &count, &object);
        if (kr == KERN_INVALID_ADDRESS) break;   // no region at or above `at` (from memory)
        if (kr != KERN_SUCCESS) return out + (out.empty() ? "" : "\n") + "(mach_vm_region failed: " + mach_error_string(kr) + ")";
        if (at >= hi) break;
        char line[96];
        std::snprintf(line, sizeof line, "%llx-%llx prot %c%c%c max %c%c%c", static_cast<unsigned long long>(at),
                      static_cast<unsigned long long>(at + size), info.protection & VM_PROT_READ ? 'r' : '-',
                      info.protection & VM_PROT_WRITE ? 'w' : '-', info.protection & VM_PROT_EXECUTE ? 'x' : '-',
                      info.max_protection & VM_PROT_READ ? 'r' : '-', info.max_protection & VM_PROT_WRITE ? 'w' : '-',
                      info.max_protection & VM_PROT_EXECUTE ? 'x' : '-');
        if (!out.empty()) out += '\n';
        out += line;
        at += size;
    }
    return out;
#else
    std::FILE* maps = std::fopen("/proc/self/maps", "r");
    if (!maps) return "(/proc/self/maps cannot be read: " + std::string(std::strerror(errno)) + ")";
    char line[1024];
    while (std::fgets(line, sizeof line, maps)) {
        unsigned long long a = 0, b = 0;
        if (std::sscanf(line, "%llx-%llx", &a, &b) != 2) continue;
        if (b <= lo || a >= hi) continue;
        std::size_t n = std::strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == ' ')) line[--n] = 0;
        if (!out.empty()) out += '\n';
        out += line;
    }
    std::fclose(maps);
    return out;
#endif
}

}  // namespace bof3::os
