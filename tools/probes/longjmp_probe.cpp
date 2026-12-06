// The long jump of src/game/core/mode_tasks.cpp's fuzz (RunTask, StubSleep):
// its aarch64 form, sigsetjmp(b, 0) / siglongjmp, against its x86 form,
// __builtin_setjmp / __builtin_longjmp (docs/arm64-linux-round.md, wave A1,
// A1-m). The fuzz's shape: a body that calls the sleep stand-in one to six
// times, deep in frames that hold values in callee-saved registers, and never
// returns; the caller's own live values across the jump checked each round,
// the log of what the body did hashed. Then: the signal mask and the rounding
// mode the body set are what it left (no form restores them).
//
// On x86 both pairs run and must give one hash. clang refuses the builtin
// pair on aarch64, so there the POSIX pair's hash is held to x86-64's,
// 8961DF35 (x86-64 Linux, clang 21, -O0 and -O2). POSIX only. Build and run:
//
//   clang++ -std=c++20 -O2 tools/probes/longjmp_probe.cpp -o longjmp_probe && ./longjmp_probe
//
// Expected, on every machine:
//
//   builtin pair 8961DF35, sigsetjmp(b, 0) pair 8961DF35: same
//   after the jump: SIGUSR1 still blocked, rounding upward still (neither restored, as the builtin)
#include <cfenv>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <setjmp.h>

using VoidFn = void (*)();

void* g_jump[5];
sigjmp_buf g_jump_a64;
bool g_posix;
unsigned g_sleeps, g_limit, g_log_n;
std::uint32_t g_log[64];

__attribute__((noinline)) void Sleep(int frames) {
    g_log[g_log_n++ & 63] = static_cast<std::uint32_t>(frames);
    if (++g_sleeps >= g_limit) {
        if (g_posix) siglongjmp(g_jump_a64, 1);
#if defined(__i386__) || defined(__x86_64__)
        else __builtin_longjmp(g_jump, 1);
#endif
    }
}

// A body that keeps values in registers across calls and recurses.
volatile std::uint32_t g_sink;
__attribute__((noinline)) std::uint32_t Deep(std::uint32_t a, int depth) {
    std::uint32_t b = a * 2654435761u, c = a ^ 0x5bd1e995u, d = a + 12345u;
    if (depth) b += Deep(b, depth - 1);
    Sleep(static_cast<int>(a & 7));
    g_sink = b + c + d;
    return b ^ c ^ d;
}
__attribute__((noinline)) void Body() {
    for (std::uint32_t i = 1;; ++i) Deep(i, static_cast<int>(i % 5));
}

__attribute__((noinline)) void RunBuiltin(VoidFn fn) {
#if defined(__i386__) || defined(__x86_64__)
    if (__builtin_setjmp(g_jump) == 0) {
        fn();
        asm volatile("" ::: "memory");
    }
#else
    (void)fn;   // refused by clang on aarch64: main compares against x86-64's hash instead
#endif
}
__attribute__((noinline)) void RunPosix(VoidFn fn) {
    if (sigsetjmp(g_jump_a64, 0) == 0) {
        fn();
        asm volatile("" ::: "memory");
    }
}

std::uint32_t Hash(unsigned rounds, bool posix) {
    g_posix = posix;
    std::uint32_t h = 2166136261u, x = 0x3C6EF372u;
    for (unsigned r = 0; r < rounds; ++r) {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        g_sleeps = 0, g_log_n = 0, g_limit = 1 + x % 6;
        const std::uint32_t keep1 = x * 3u, keep2 = x ^ r;   // live across the jump in this frame
        if (posix) RunPosix(Body);
        else RunBuiltin(Body);
        if (keep1 != x * 3u || keep2 != (x ^ r)) { std::printf("caller's values lost at round %u\n", r); return 0; }
        for (unsigned i = 0; i < g_log_n; ++i) h = (h ^ g_log[i]) * 16777619u;
        h = (h ^ g_sleeps) * 16777619u;
    }
    return h;
}

int main() {
#if defined(__i386__) || defined(__x86_64__)
    const std::uint32_t a = Hash(200000, false);
#else
    const std::uint32_t a = 0x8961DF35u;   // the builtin pair's hash on x86-64 Linux, clang -O0 and -O2 (A1-m)
#endif
    const std::uint32_t b = Hash(200000, true);
    std::printf("builtin pair %08X, sigsetjmp(b, 0) pair %08X: %s\n", a, b, a == b && a ? "same" : "DIFFER");
    // What the body leaves is kept: a mask blocked and a rounding mode set inside.
    sigset_t none, now;
    sigemptyset(&none);
    sigprocmask(SIG_SETMASK, &none, nullptr);
    g_posix = true, g_sleeps = 0, g_limit = 1;
    RunPosix([] { sigset_t s; sigemptyset(&s); sigaddset(&s, SIGUSR1); sigprocmask(SIG_BLOCK, &s, nullptr);
                  std::fesetround(FE_UPWARD); Sleep(0); });
    sigprocmask(SIG_SETMASK, nullptr, &now);
    std::printf("after the jump: SIGUSR1 %s, rounding %s (neither restored, as the builtin)\n",
                sigismember(&now, SIGUSR1) ? "still blocked" : "unblocked", std::fegetround() == FE_UPWARD ? "upward still" : "reset");
    return a == b && a ? 0 : 1;
}
