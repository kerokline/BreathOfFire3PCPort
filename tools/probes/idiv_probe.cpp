// The `Idiv` helpers' aarch64 form against their x86 form (docs/arm64-linux-round.md,
// wave A1, A1-m): the two statements of each helper's `#elif defined(__aarch64__)`
// arm, copied here word for word around src/game/guest_divide.h's Check, against
// the x86 arm's `cltd; idivl`. Every pair of words but the two fault cases: the
// quotient and remainder equal, and the C++ form's hashed. The fault cases, each
// in a child: idivl is killed by SIGFPE (#DE); the C++ form stops in bof3::Fatal
// (a stand-in here that prints the line and exits 42).
//
// On aarch64 the "machine" side is a bare sdiv (and msub for the remainder), so
// the run also measures what A64's SDIV gives in the two fault cases (the Arm
// text: 0 for a zero divisor, the low 32 bits of 2^31 for INT_MIN / -1). The C++
// hash must equal x86-64's: 573AB329 (x86-64 Linux, clang 21, -O0 and -O2).
// POSIX only (fork). Build and run, from the repo root:
//
//   clang++ -std=c++20 -O2 -ffp-contract=off -fsigned-char -I src tools/probes/idiv_probe.cpp -o idiv_probe && ./idiv_probe
//
// Expected: "0 differ; C++ hash 573AB329"; on x86 four lines "killed by signal 8
// (SIGFPE)"; on aarch64 "gave 0 r 5", "gave 0", "gave -2147483648 r 0",
// "gave -2147483648", each "exit 0"; then four "exit 42 (the Fatal)", each after
// its FATAL line.
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>

#include "game/guest_divide.h"

namespace bof3 {
[[noreturn]] void Fatal(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::printf("    FATAL: ");
    std::vprintf(fmt, ap);
    std::printf("\n");
    va_end(ap);
    std::fflush(stdout);
    _exit(42);
}
}  // namespace bof3

struct QuotRem { std::int32_t quot, rem; };

#if defined(__i386__) || defined(__x86_64__)
// The x86 arms, as in the files (QuotRem form and quotient form).
__attribute__((noinline)) QuotRem AsmQR(std::int32_t dividend, std::int32_t divisor) {
    std::int32_t quot, rem;
    __asm__ volatile("cltd\n\tidivl %%ecx" : "=a"(quot), "=&d"(rem) : "a"(dividend), "c"(divisor) : "cc");
    return {quot, rem};
}
__attribute__((noinline)) std::int32_t AsmQ(std::int32_t dividend, std::int32_t divisor) {
    std::int32_t quotient;
    __asm__ volatile("cltd\n\tidivl %2" : "=a"(quotient) : "a"(dividend), "r"(divisor) : "edx", "cc");
    return quotient;
}
#define MACHINE "x86 idivl"
#elif defined(__aarch64__)
// On the Pi: the bare machine divide (sdiv, msub for the remainder), to
// measure what the Arm text says it does in the two fault cases.
__attribute__((noinline)) QuotRem AsmQR(std::int32_t dividend, std::int32_t divisor) {
    std::int32_t quot, rem;
    __asm__ volatile("sdiv %w0, %w2, %w3\n\tmsub %w1, %w0, %w3, %w2" : "=&r"(quot), "=&r"(rem) : "r"(dividend), "r"(divisor));
    return {quot, rem};
}
__attribute__((noinline)) std::int32_t AsmQ(std::int32_t dividend, std::int32_t divisor) {
    std::int32_t quotient;
    __asm__ volatile("sdiv %w0, %w1, %w2" : "=r"(quotient) : "r"(dividend), "r"(divisor));
    return quotient;
}
#define MACHINE "aarch64 sdiv"
#else
#error "idiv_probe: x86 or aarch64"
#endif

// The aarch64 arms, as in the files (BOF3_IDIV_SITE's three arguments given by hand:
// on x86-64 the macro is empty).
__attribute__((noinline)) QuotRem CppQR(std::int32_t dividend, std::int32_t divisor, const char* idiv_file = __builtin_FILE(),
                                        unsigned idiv_line = __builtin_LINE(), const char* idiv_fn = __builtin_FUNCTION()) {
    std::int32_t quot, rem;
    guest_divide::Check(dividend, divisor, "idiv_probe QR", idiv_file, idiv_line, idiv_fn);
    quot = dividend / divisor, rem = dividend % divisor;
    return {quot, rem};
}
__attribute__((noinline)) std::int32_t CppQ(std::int32_t dividend, std::int32_t divisor, const char* idiv_file = __builtin_FILE(),
                                            unsigned idiv_line = __builtin_LINE(), const char* idiv_fn = __builtin_FUNCTION()) {
    std::int32_t quotient;
    guest_divide::Check(dividend, divisor, "idiv_probe Q", idiv_file, idiv_line, idiv_fn);
    quotient = dividend / divisor;
    return quotient;
}

std::uint64_t g_rng = 0x9E3779B97F4A7C15ull;
std::uint32_t Next() {
    g_rng ^= g_rng << 13, g_rng ^= g_rng >> 7, g_rng ^= g_rng << 17;
    return static_cast<std::uint32_t>(g_rng >> 16);
}

// A child runs one call; the parent reports how it ended.
template <class F> void Fault(const char* what, F f) {
    std::fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
        f();
        std::printf("    returned (no fault)\n");
        std::fflush(stdout);
        _exit(0);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    if (WIFSIGNALED(st)) std::printf("%s: killed by signal %d (%s)\n", what, WTERMSIG(st), WTERMSIG(st) == SIGFPE ? "SIGFPE" : "other");
    else std::printf("%s: exit %d%s\n", what, WEXITSTATUS(st), WEXITSTATUS(st) == 42 ? " (the Fatal)" : "");
}

int main() {
    // Edges, then random words, then small divisors.
    const std::int32_t edge[] = {0, 1, -1, 2, -2, 3, -3, 7, -7, 0x7FFFFFFF, -0x7FFFFFFF, INT32_MIN, INT32_MIN + 1, 0x10000, -0x10000, 0x38, 0x80};
    unsigned n = 0, bad = 0;
    std::uint32_t hash = 2166136261u;   // over the C++ form's quotients and remainders
    auto one = [&](std::int32_t a, std::int32_t b) {
        if (b == 0 || (a == INT32_MIN && b == -1)) return;
        const QuotRem x = AsmQR(a, b), y = CppQR(a, b);
        const std::int32_t q1 = AsmQ(a, b), q2 = CppQ(a, b);
        hash = (hash ^ static_cast<std::uint32_t>(y.quot)) * 16777619u;
        hash = (hash ^ static_cast<std::uint32_t>(y.rem)) * 16777619u;
        ++n;
        if (x.quot != y.quot || x.rem != y.rem || q1 != q2 || q1 != x.quot) {
            if (++bad <= 10) std::printf("DIFF %d / %d: asm %d r %d, C++ %d r %d\n", a, b, x.quot, x.rem, y.quot, y.rem);
        }
    };
    for (std::int32_t a : edge)
        for (std::int32_t b : edge) one(a, b);
    for (unsigned i = 0; i < 20000000; ++i) {
        const std::int32_t a = static_cast<std::int32_t>(Next());
        std::int32_t b = static_cast<std::int32_t>(Next());
        if (i & 1) b = static_cast<std::int32_t>(b % 300);
        one(a, b);
    }
    std::printf("values: %u pairs compared (quotient and remainder, " MACHINE " against the C++ form), %u differ; "
                "C++ hash %08X\n", n, bad, hash);
    Fault(MACHINE " QR  5 / 0", [] { const QuotRem r = AsmQR(5, 0); std::printf("    gave %d r %d\n", r.quot, r.rem); });
    Fault(MACHINE " Q   5 / 0", [] { std::printf("    gave %d\n", AsmQ(5, 0)); });
    Fault(MACHINE " QR  INT_MIN / -1", [] { const QuotRem r = AsmQR(INT32_MIN, -1); std::printf("    gave %d r %d\n", r.quot, r.rem); });
    Fault(MACHINE " Q   INT_MIN / -1", [] { std::printf("    gave %d\n", AsmQ(INT32_MIN, -1)); });
    Fault("C++ QR  5 / 0", [] { CppQR(5, 0); });
    Fault("C++ Q   5 / 0", [] { CppQ(5, 0); });
    Fault("C++ QR  INT_MIN / -1", [] { CppQR(INT32_MIN, -1); });
    Fault("C++ Q   INT_MIN / -1", [] { CppQ(INT32_MIN, -1); });
    return bad ? 1 : 0;
}
