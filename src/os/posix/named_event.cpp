#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1   // sem_clockwait
#endif
// bof3::os named events on POSIX: a named semaphore "/<name>". See
// os/named_event.h.
//
// The wait's bound is on the monotonic clock. sem_timedwait's deadline is an
// absolute CLOCK_REALTIME time, so a step of the wall clock during the wait
// (NTP, the user, a suspended virtual machine's catch-up) would stretch or cut
// it; sem_clockwait (glibc 2.30) takes the clock. Where the C library has no
// sem_clockwait, the semaphore is polled each millisecond against a monotonic
// deadline: late by up to a millisecond, never moved by the wall clock.
// macOS has named semaphores (sem_open; not sem_init's unnamed ones), no
// sem_timedwait or sem_clockwait, and no clock_nanosleep: the poll, each nap
// by nanosleep (seam 13).
#include "os/named_event.h"

#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <time.h>

#include <new>
#include <string>

namespace bof3::os {

#if defined(__ANDROID__)
// Android (docs/android-round.md 9.3, seam 4): bionic declares sem_open and
// does not implement it, and the game runs in one process with its driver
// outside the device (adb), so a named event has nobody to set or read it.
// Its two users are a driver on the same machine: the unattended marker (step
// 17 of hook/exe_host_steps.h, which tools/recipe_saves.py reads on Windows)
// and BOF3X_SHOT_WAIT's release (hook/input_script.cpp). On Android the start
// skips step 17 with a log line and refuses BOF3X_SHOT_WAIT by name
// (hook/exe_host_posix.cpp, hook/android_start.cpp). So no event is ever made
// here: CreateNamedEvent gives the header's failure, null with ENOSYS
// (LastError 38), which a caller turns into its own Fatal; and the three
// calls that take an event have no event to be given.
struct NamedEvent {};

NamedEvent* CreateNamedEvent(const char*) noexcept {
    errno = ENOSYS;
    return nullptr;
}

void CloseNamedEvent(NamedEvent*) noexcept {}   // no event was made (CreateNamedEvent)

void ResetNamedEvent(NamedEvent*) noexcept {}   // no event was made (CreateNamedEvent)

bool WaitNamedEvent(NamedEvent*, std::uint32_t) noexcept {
    errno = ENOSYS;   // no event was made (CreateNamedEvent): nothing can set one
    return false;
}

const char* NamedEventWaitWay() noexcept {
    return "none: Android's C library declares sem_open and does not implement it";
}
#else
struct NamedEvent {
    sem_t* sem;
    std::string name;   // "/<name>", for sem_unlink
};

NamedEvent* CreateNamedEvent(const char* name) noexcept {
    if (!name) {
        errno = EINVAL;
        return nullptr;
    }
    try {
        const std::string full = std::string("/") + name;
        sem_unlink(full.c_str());   // a stale one of a process that had this number
        sem_t* s = sem_open(full.c_str(), O_CREAT | O_EXCL, 0600, 0u);
        if (s == SEM_FAILED) return nullptr;
        auto* e = new (std::nothrow) NamedEvent{s, full};
        if (!e) {
            sem_close(s);
            sem_unlink(full.c_str());
            errno = ENOMEM;
        }
        return e;
    } catch (...) {
        errno = ENOMEM;
        return nullptr;
    }
}

void CloseNamedEvent(NamedEvent* e) noexcept {
    if (!e) return;
    sem_close(e->sem);
    sem_unlink(e->name.c_str());
    delete e;
}

void ResetNamedEvent(NamedEvent* e) noexcept {
    if (!e) return;
    while (sem_trywait(e->sem) == 0) {
    }
}

namespace {

timespec MonotonicIn(std::uint32_t ms) noexcept {
    timespec until{};
    clock_gettime(CLOCK_MONOTONIC, &until);
    until.tv_sec += static_cast<time_t>(ms / 1000);
    until.tv_nsec += static_cast<long>(ms % 1000) * 1000000L;
    if (until.tv_nsec >= 1000000000L) {
        until.tv_sec += 1;
        until.tv_nsec -= 1000000000L;
    }
    return until;
}

// BOF3X_NO_SEM_CLOCKWAIT builds the polling form where sem_clockwait is there
// too: for the tests (tools/os_host), which run both.
#if !defined(BOF3X_NO_SEM_CLOCKWAIT) && defined(__GLIBC__) && defined(__GLIBC_PREREQ)
#if __GLIBC_PREREQ(2, 30)
#define BOF3X_SEM_CLOCKWAIT 1
#endif
#endif

}  // namespace

bool WaitNamedEvent(NamedEvent* e, std::uint32_t ms) noexcept {
    if (!e) {
        errno = EINVAL;
        return false;
    }
    const timespec until = MonotonicIn(ms);
#ifdef BOF3X_SEM_CLOCKWAIT
    for (;;) {
        if (sem_clockwait(e->sem, CLOCK_MONOTONIC, &until) == 0) return true;
        if (errno != EINTR) return false;   // ETIMEDOUT, or a refusal
    }
#else
    for (;;) {
        if (sem_trywait(e->sem) == 0) return true;
        if (errno != EAGAIN && errno != EINTR) return false;
        timespec now{};
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (now.tv_sec > until.tv_sec || (now.tv_sec == until.tv_sec && now.tv_nsec >= until.tv_nsec)) {
            errno = ETIMEDOUT;
            return false;
        }
        // A millisecond, or what is left of the wait; a signal only ends the nap early.
        timespec nap = now;
        nap.tv_nsec += 1000000L;
        if (nap.tv_nsec >= 1000000000L) {
            nap.tv_sec += 1;
            nap.tv_nsec -= 1000000000L;
        }
        if (nap.tv_sec > until.tv_sec || (nap.tv_sec == until.tv_sec && nap.tv_nsec > until.tv_nsec)) nap = until;
#if defined(__APPLE__)
        // macOS (docs/macos-round.md 1.3, seam 13): no clock_nanosleep. The
        // nap as a length from now: a signal or a late wake costs only the
        // nap, and the deadline is the monotonic clock's all the same.
        timespec len{nap.tv_sec - now.tv_sec, nap.tv_nsec - now.tv_nsec};
        if (len.tv_nsec < 0) {
            len.tv_sec -= 1;
            len.tv_nsec += 1000000000L;
        }
        nanosleep(&len, nullptr);
#else
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &nap, nullptr);
#endif
    }
#endif
}

const char* NamedEventWaitWay() noexcept {
#ifdef BOF3X_SEM_CLOCKWAIT
    return "sem_clockwait on the monotonic clock";
#else
    return "a poll each millisecond against the monotonic clock";
#endif
}
#endif  // !__ANDROID__

}  // namespace bof3::os
