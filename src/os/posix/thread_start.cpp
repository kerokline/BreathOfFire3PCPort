// bof3::os threads on Linux: pthread_create, a flag set on return, _exit. See os/thread.h.

#include "os/thread.h"
#include "os/os.h"
#if defined(__ANDROID__)
#include "os/android.h"
#endif

#include <atomic>
#include <errno.h>
#include <new>
#include <pthread.h>
#include <unistd.h>

namespace bof3::os {

namespace {

struct Start {
    void (*fn)(void*);
    void* arg;
    std::atomic<bool> ended{false};
};

void* Run(void* p) {
    Start* s = static_cast<Start*>(p);
    s->fn(s->arg);
    s->ended.store(true, std::memory_order_release);
    return nullptr;
}

}  // namespace

Thread StartThread(void (*fn)(void*), void* arg) {
    Start* s = new (std::nothrow) Start;
    if (!s) {
        errno = ENOMEM;
        return nullptr;
    }
    s->fn = fn;
    s->arg = arg;
    pthread_attr_t attr;
    if (const int r = pthread_attr_init(&attr); r != 0) {
        delete s;
        errno = r;
        return nullptr;
    }
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_t t;
    const int r = pthread_create(&t, &attr, Run, s);
    pthread_attr_destroy(&attr);
    if (r != 0) {
        delete s;
        errno = r;
        return nullptr;
    }
    return s;   // kept for the process's life: ThreadEnded reads it after the thread is gone
}

bool ThreadEnded(Thread t) { return t && static_cast<Start*>(t)->ended.load(std::memory_order_acquire); }

#if defined(__ANDROID__)
// Fatal's end (code 3) and every other: the harness's exit file first, when
// the run names one (os/android.h).
void EndProcess(std::uint32_t code) {
    ExitFileWrite(static_cast<int>(code));
    _exit(static_cast<int>(code));
}
#else
void EndProcess(std::uint32_t code) { _exit(static_cast<int>(code)); }
#endif

}  // namespace bof3::os
