// The POSIX backend's own, Android and macOS only: the stack switch that
// stands in for getcontext, makecontext and swapcontext, which bionic has at
// no API level (docs/android-round.md 1.3 seam 6, 9.3) and which macOS marks
// deprecated (docs/macos-round.md 1.3 seam 9; the owner's call 5). Defined in
// posix/own_stack.cpp, used by it and, on macOS, by posix/placed.cpp
// (Android's placed stack is a thread of its own). Not part of the seam. The
// Linux builds keep glibc's ucontext and never include this header.
//
// What a switch keeps, each side its own (the callee-saved state of the
// processor's procedure call standard, and the floating-point control state
// glibc's swapcontext keeps, so that os/own_stack.h's promise holds as it did):
//   aarch64 (AAPCS64 6.1.1: x19..x29 and sp; 6.1.2: the low 64 bits of
//     v8..v15, and FPCR, a global register whose mode bits only the support
//     functions change; FPSR, not preserved by a call, kept as glibc keeps it):
//     x19..x30, sp, d8..d15, FPCR, FPSR - 176 bytes on the leaving stack. x18
//     is Android's platform register (reserved by the compiler for the shadow
//     call stack) and Apple's (the system's own), and is never written here:
//     one thread has one. Apple's rule keeps the same callee-saved set (from
//     memory, not read today).
//   x86-64 (System V psABI 3.2.1, Registers: rbx, rbp, r12..r15 and rsp
//     belong to the caller; the MXCSR's control bits and the x87 control word
//     are callee-saved): rbx, rbp, r12..r15, rsp, the MXCSR whole and the x87
//     control word - 64 bytes with the return address. The x87 status and tag
//     words are not kept (glibc's fnstenv/fldenv kept them); the psABI makes
//     them the caller's, and the x87 stack is empty at every call.
// The signal mask is not switched (swapcontext's sigprocmask): nothing of
// ours changes it on a stack of its own, and it is the thread's on both sides.
#pragma once

#if !defined(__aarch64__) && !defined(__x86_64__)
#error "os/posix/stack_switch.h: written for aarch64 and x86-64 (the device and the emulator)"
#endif

// Saves the leaving side's state on its stack and its stack pointer in
// *from, loads `to` (a stack pointer one of these wrote, or StackFirstFrame's)
// and returns there. Never fails.
extern "C" __attribute__((visibility("hidden"))) void Bof3Os_StackSwitch(void** from, void* to) noexcept;

namespace bof3::os {

// A first frame under `top` (16-aligned, the stack's highest address + 1)
// such that a Bof3Os_StackSwitch to the returned stack pointer runs fn(arg)
// with sp = top (aarch64) or the call's return address at top - 8 (x86-64),
// each the ABI's alignment at a function's entry, and the caller's present
// floating-point control state. fn must never return: its stack has no frame
// above it (the frame-pointer chain ends in 0, the unwind data ends there),
// and a return there stops the process with a trap.
void* StackFirstFrame(void* top, void (*fn)(void*), void* arg) noexcept;

}  // namespace bof3::os
