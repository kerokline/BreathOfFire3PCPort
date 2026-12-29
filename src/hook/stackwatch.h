// The main thread's stack and the start-up floating-point words, measured for
// state 3 (docs/crt-startup.md sections 4, 8 and 10): what BOF3.exe's game
// thread is given, and - with BOF3X_STACKWATCH=1 - how deep a run goes in it.
//
// The task arena lies inside the main thread's stack: Task_SetStackBase puts
// Task_StackTop 0x66C858 at its arrival esp - 0x4000 and the four tasks take
// 0x4000 bytes each below that (docs/task_sched.md). State 3 links its own
// executable and must give the game thread at least this much.
//
// Instrumentation, not a replacement: it reads memory and logs. It needs no
// DIVERGENCE.md entry.
#pragma once

extern "C" {
// Non-zero once StackWatch_Start has armed BOF3X_STACKWATCH. Read by
// Task_SetStackBase's asm (game/task_switch_<arch>.h) by its symbol.
extern volatile unsigned char StackWatch_Armed;

// Called from Task_SetStackBase's asm, after it stored Task_StackTop, with
// every register and the flags saved: `arrival_esp` is esp as the call
// arrived (the return address on top; the low 32 bits of rsp on x86-64,
// where the stack lies below 4 GB or the asm has aborted first). cdecl.
void __cdecl StackWatch_AtSetStackBase(unsigned long arrival_esp);
}

namespace bof3 {

// At start-up, after InjectAll, on the injected thread (the game's main
// thread is still suspended): one line with the image's SizeOfStackReserve /
// SizeOfStackCommit and the main thread's StackBase, StackLimit and
// DeallocationStack from its TEB; one with the x87 control word and MXCSR as
// this (injected) thread holds them. Always logged. With BOF3X_STACKWATCH=1
// also arms the Task_SetStackBase line and the exit line.
void StackWatch_Start();

#if defined(__aarch64__)
// ARM64's start-up check (docs/x87-control-word.md 4.1, the owner's call 5,
// 2026-12-06): logs this thread's FPCR with `who`, and stops unless its
// control bits are the default (os/fp_control.h kFpcrControl); it sets
// nothing. StackWatch_Start calls it (stackwatch_posix.cpp). An ARM64 exe
// host, when one exists (I73), calls it as well at the step where the x86
// hosts call ExeHost_SetX87 (exe_host_posix.cpp step 15: after BindSlots, before
// InjectAll and before any of the game's code runs).
void RequireDefaultFpcr(const char* who);
#endif

// At DLL_PROCESS_DETACH: with BOF3X_STACKWATCH=1, the main thread's
// committed stack (VirtualQuery) and TEB StackLimit again, the deepest
// non-zero dword in it, and whether each task slice lies in the committed
// range. Nothing when unarmed.
void StackWatch_Exit();

}  // namespace bof3
