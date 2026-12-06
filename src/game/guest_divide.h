// Capcom's signed division (`cdq` / `idiv`) on a processor whose divide does
// not fault: the check the aarch64 arm of each file's `Idiv` helper makes
// before it divides in C++. docs/arm64-linux-round.md 1.2 (wave A1, A1-m).
//
// On x86 each helper is `cltd; idivl` in inline assembly, kept only for the
// fault: a zero divisor, or INT_MIN by -1, raises #DE at the same point of the
// same computation as the original's (the helpers' comments; a C++ `/` is
// undefined in both cases and promises no fault). A64's SDIV raises nothing:
// its Operation reads "if divisor == 0 then result = 0", and INT_MIN by -1
// gives 2^31, of which the low 32 bits are written - INT_MIN again (Arm A64
// instruction set, SDIV, 2026-03 release). So aarch64 would run on with a
// different answer where x86 stops. The check stops first, with a Fatal that
// names the helper and the call that reached it, as Camera_EaseAngleFB
// (event_cond.cpp) stops above its `num / total`; past it, `/` and `%` are
// defined in C++ and equal to idiv's quotient (truncated toward zero) and
// remainder (the dividend's sign).
//
// Each helper takes the call's place by default arguments on aarch64 alone
// (BOF3_IDIV_SITE in its parameter list, BOF3_IDIV_SITE_ARGS to pass them on),
// so an x86 build's helpers keep their signatures and their code.
#pragma once

#include <cstdint>

#include "hook/log.h"

#if defined(__aarch64__)
#define BOF3_IDIV_SITE \
    , const char* idiv_file = __builtin_FILE(), unsigned idiv_line = __builtin_LINE(), const char* idiv_fn = __builtin_FUNCTION()
#define BOF3_IDIV_SITE_ARGS idiv_file, idiv_line, idiv_fn
#else
#define BOF3_IDIV_SITE
#endif

namespace guest_divide {

// Stops where the original's idiv faults; returns where it divides.
inline void Check(std::int32_t dividend, std::int32_t divisor, const char* helper, const char* file, unsigned line,
                  const char* fn) {
    if (divisor == 0)
        bof3::Fatal("%s: %d / 0 from %s (%s:%u) - the original's idiv faults here (a divide error)", helper,
                    static_cast<int>(dividend), fn, file, line);
    if (dividend == INT32_MIN && divisor == -1)
        bof3::Fatal("%s: -2147483648 / -1 from %s (%s:%u) - the original's idiv faults here (the quotient overflows)",
                    helper, fn, file, line);
}

}  // namespace guest_divide
