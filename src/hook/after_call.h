// Single-source-of-truth return-address / call-site heuristics shared by the
// stack scanners in src/hook/: crash.cpp, gapwatch.cpp, write_watch.cpp,
// task_census.cpp, and stallwatch.cpp.
#pragma once

#include <cstdint>
#include <cstring>

#include "hook/crash_aarch64.h"
#include "os/memory.h"

namespace bof3::after_call {

// Native address (return address or sampled stack address) as raw bytes.
inline const std::uint8_t* NativeBytes(std::uintptr_t a) noexcept {
    return reinterpret_cast<const std::uint8_t*>(a);
}

// x86 / x86-64 6-byte lookback filter over [v - 6, v): E8 rel32, or FF in its
// 2-, 3- and 6-byte forms (a REX prefix before FF leaves FF where the 3-byte
// test looks). A scan filter, not a full decode.
inline bool IsCallBytes6(const std::uint8_t b[6]) noexcept {
    return b[1] == 0xE8 || b[4] == 0xFF || b[3] == 0xFF || b[0] == 0xFF;
}

// x86 / x86-64 8-byte lookback check over [v - 8, v): E8 rel32, or FF /2 in
// its 2-, 3-, 4-, 6-, 7- or 8-byte encodings (with optional REX prefix).
inline bool IsCallBytes8(const std::uint8_t b[8]) noexcept {
    if (b[3] == 0xE8) return true;
    constexpr int kLens[] = {2, 3, 4, 6, 7, 8};
    for (int n : kLens)
        if (b[8 - n] == 0xFF && ((b[9 - n] >> 3) & 7) == 2) return true;
    return false;
}

// Safe-read variant (for crash handlers): validates `in_code(v)` and reads the
// preceding instruction bytes through `peek(addr, out, size)`.
template <class InCode, class Peek>
inline bool AfterCallPeek(std::uintptr_t v, InCode&& in_code, Peek&& peek) {
#if defined(__i386__) || defined(__x86_64__)
    std::uint8_t b[6];
    if (!in_code(v) || !peek(v - 6, b, sizeof b)) return false;
    return IsCallBytes6(b);
#elif defined(__aarch64__)
    std::uint32_t insn = 0;
    if (v % 4 != 0 || !in_code(v) || !peek(v - 4, &insn, sizeof insn)) return false;
    return a64::IsCall(insn);
#else
#error "after_call.h: no call encoding for this architecture"
#endif
}

// Direct-read 6-byte filter (for callers whose `in_code(v)` guarantees
// [v - 6, v) is readable on x86/x86-64 or [v - 4, v) on A64).
template <class InCode>
inline bool AfterCallDirect(std::uintptr_t v, InCode&& in_code) {
#if defined(__i386__) || defined(__x86_64__)
    if (!in_code(v)) return false;
    return IsCallBytes6(NativeBytes(v - 6));
#elif defined(__aarch64__)
    if (v % 4 != 0 || !in_code(v)) return false;
    std::uint32_t insn = 0;
    std::memcpy(&insn, NativeBytes(v - 4), sizeof insn);
    return a64::IsCall(insn);
#else
#error "after_call.h: no call encoding for this architecture"
#endif
}

// Direct-read strict variant: checks `in_code(v - 8)` (x86/x86-64) or
// `in_code(v - 4)` (A64) and verifies FF /2 ModRM on x86 or BL/BLR on A64.
template <class InCode>
inline bool AfterCallStrict(std::uintptr_t v, InCode&& in_code) {
#if defined(__i386__) || defined(__x86_64__)
    if (!in_code(v - 8)) return false;
    return IsCallBytes8(NativeBytes(v - 8));
#elif defined(__aarch64__)
    if (v % 4 != 0 || !in_code(v - 4)) return false;
    std::uint32_t insn = 0;
    std::memcpy(&insn, NativeBytes(v - 4), sizeof insn);
    return a64::IsCall(insn);
#else
#error "after_call.h: no call encoding for this architecture"
#endif
}

// Cached executable-page check for stack scans that cannot assume fixed module
// bounds (e.g. stallwatch's suspended-thread sampler).
inline bool IsExecutable(std::uintptr_t a, os::MemInfo* last) noexcept {
    if (!(last->size && a >= last->base && a - last->base < last->size)) {
        if (!os::MemQuery(NativeBytes(a), last)) {
            last->size = 0;
            return false;
        }
    }
    return last->state == os::MemState::Committed && last->executable;
}

}  // namespace bof3::after_call
