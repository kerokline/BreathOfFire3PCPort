// The task switch for aarch64 (the based ELF on ARM64 Linux): the i686 half's
// contract (game/task_switch.h) for sp and the AAPCS64 callee-saved set, in
// the shape of the x86-64 half (task_switch_x86_64.h), which it follows entry
// for entry. tools/probes/taskstack_probe.cpp runs these six entries with no
// game (the Pi runs it before the game links them). Included through
// game/task_switch.h. Written for the ARM64 Linux round, wave A1
// (docs/arm64-linux-round.md 1.3 row 1).
//
// The calling rule is AAPCS64's alone (__cdecl is empty on ARM64,
// cmake/linux_target.cmake): the first argument in x0 (w0), the return
// address in x30 (lr), no return address on the stack, sp 16-aligned at every
// public interface and at every access through it (Linux sets SCTLR_EL1.SA0,
// so a misaligned sp faults on its first load or store), and no red zone
// below sp. The set a C++ task body expects kept across a call (AAPCS64's
// general-purpose and SIMD and floating-point register rules, cited from
// memory, section numbers unchecked): x19..x28, x29 (fp), sp, the low 64 bits of
// v8..v15 (d8..d15); x18 is the platform register, a temporary on Linux, not
// saved. With x30 that is 12 x 8 + 8 x 8 = 160 bytes, a multiple of 16, so
// sp stays aligned with the set on it. The frame a yield leaves, from the
// saved sp up: d8..d15 at +0..+64, x19..x28 at +64..+144, x29 at +144, x30
// (the return address into the task) at +152 (kEntrySlot). Entering is the
// set loaded, sp raised by 160 and `ret` through x30 - the `ret` that pops on
// x86. A first frame is kFirstFrame = 0xA0 below the slice's top: the set
// with the entry in x30's slot, so the `ret` into the entry leaves sp = top,
// 16-aligned; AAPCS64 gives a callee no home space and a body with no stack
// arguments reads nothing above its sp. Task_SetStackBase rounds the top down
// to 16 so that holds.
//
// The based build as the x86-64 half has it (docs/based-image-design.md 6):
// the records' saved stack pointers (the record's +4 and Task_SchedulerEsp)
// are 32-bit words; the image's place is the native g_imageAt (Bof3_ImageAt,
// read through adrp and its page offset); a saved sp is loaded as window +
// word through x12 and only then moved into sp, so sp never holds the bare
// word, not even between two instructions (a signal there finds a valid
// stack); a stored sp is its low 32 bits (`str w`), since the window lies on
// a 4 GB boundary; Task_Restart's entry is stored at window + the fresh sp;
// and Task_SetStackBase's check is that the arrival sp lies in the window.
// AArch64 has no 32-bit displacement: x9 holds the records' place,
// Bof3_ImageAt + 0x66C7D0 (two moves and an add), and each word is an offset
// from it written as its VA minus 0x66C7D0, so every VA stays a literal here.
//
// The registers: x9 the records' place, w10 the walk's record offset (edx on
// x86: a yield enters the landing Task_BackToScheduler with it), x11..x14
// scratch - all temporaries the caller of a C++ call gives up, none of them
// x16 or x17, which a linker veneer may write on a `b`. x0 is never written
// by the walk or the landing (contract point 2: the previous yield's x0 is
// left); Task_Sleep's frames arrive in w0 and Task_Restart's entry in x0, as
// AAPCS64's first argument.
//
// The slice: kStackSize is 0x8000, the x86-64 half's (stage D's WD0-s: slice
// 0's deepest use 0x5AD8 of 0x8000 on the ten routes, x86-64). An aarch64
// frame keeps its callee-saved registers in pairs and its locals 16-aligned,
// so a chain of frames may be deeper than x86-64's: not measured on aarch64.
// BOF3X_TASKGUARD (hook/task_guard.cpp) can measure it on the Pi. snapshot.cpp
// asserts the quicksave's slice is this one.
//
// Point 5 of the contract (the control state is not saved across a switch)
// on ARM64: FPCR (rounding, flush to zero, default NaN, the trap enables) is
// not one of the registers above. AAPCS64 (from memory, not read today)
// treats FPCR's mode bits as the thread's global state, changed only
// by functions whose specification says so (fesetround and its kind), so an
// ordinary call leaves them as it found them; FPSR's cumulative flags are not
// preserved by any call. So, as on x86, the switch saves neither: a task that
// yields with FPCR changed changes it for every task. Nothing of ours does:
// the blocks that write FPCR (os/fp_control.h SetFpcr through render's
// FpuGuard, the own stack's carried rounding mode, os/posix/own_stack.cpp)
// restore it before they return and none holds a Task_Sleep.
//
// macOS (docs/macos-round.md 1.3, seams 10 and 11): the same instructions in
// Mach-O's spelling (common/asm_name.h): the page pairs, the labels local to
// a block, and `next`, which Task_BackToScheduler branches to inside
// Task_RunAll, an alt entry, so the linker keeps the two blocks whole and
// the branch has a relocation. Apple's rule keeps AAPCS64's callee-saved set
// (from memory: Apple's "Writing ARM64 code for Apple platforms", not read
// today), so the frame is the same. x18 is Apple's own (below).
//
// Branch protection (cmake asks for none; none has run): under bti each entry
// starts with `bti c` (the macro below; clang 21 adds one to a naked function
// itself, and two are harmless hints); a `ret` needs no landing pad. A pac-ret
// body signs its return address against its own sp in its own frame, which no
// switch moves. A guarded control stack (GCS; clang 21 marks an object for it
// under -mbranch-protection=standard) refuses a `ret` into another task's
// stack, as an x86 shadow stack would, on a system that enforces it.
#pragma once

#if !defined(BOF3X_BASED)
#error "task_switch_aarch64.h: the aarch64 build is the based one (docs/based-image-design.md; cmake/linux_target.cmake)"
#endif

#include <cstdint>

namespace task_sched {

constexpr std::uint32_t kStackSize = 0x8000;
constexpr std::uint32_t kFirstFrame = 0xA0;
constexpr std::uint32_t kEntrySlot = 0x98;

static_assert(kFirstFrame % 16 == 0, "the first sp is 16-aligned, so the entry runs at the slice's top, 16-aligned");
static_assert(kEntrySlot + 8 == kFirstFrame, "the entry is x30's slot, the set's last eight bytes");

}  // namespace task_sched

#ifdef BOF3_TASK_SWITCH_FUNCTIONS

#include "common/asm_name.h"
#include "hook/log.h"
#include "common/image_base.h"   // image::g_window, for the check's message

// `bti c` where the compiler marks the objects for BTI; else nothing.
#if defined(__ARM_FEATURE_BTI_DEFAULT)
#define BOF3_TASK_BTI "hint #34\n\t"
#else
#define BOF3_TASK_BTI ""
#endif

// x18 in Task_SetStackBase's save of the temporaries: Linux's x18 is one of
// them (AAPCS64's platform register, a temporary there), so it is saved and
// loaded with x30. Apple's is the platform's own: no code of a program may
// write it, and clang never gives it a value on the Apple target (measured
// in wave M0, M0-c: 0 lines with x18 at -O2), so it is not touched there and
// its slot at +144 is left as it was (docs/macos-round.md 1.3, seam 11).
#if defined(__APPLE__)
#define BOF3_TASK_SAVE_X18_X30 "str x30, [sp, #152]\n\t"
#define BOF3_TASK_LOAD_X18_X30 "ldr x30, [sp, #152]\n\t"
#else
#define BOF3_TASK_SAVE_X18_X30 "stp x18, x30, [sp, #144]\n\t"
#define BOF3_TASK_LOAD_X18_X30 "ldp x18, x30, [sp, #144]\n\t"
#endif

// The set: sp lowered by 160 first, then the pairs stored, so a signal between
// two instructions finds sp below everything written.
#define BOF3_TASK_PUSH_SET                                                                                     \
    "sub sp, sp, #160\n\t"                                                                                     \
    "stp d8, d9, [sp, #0]\n\t"                                                                                 \
    "stp d10, d11, [sp, #16]\n\t"                                                                              \
    "stp d12, d13, [sp, #32]\n\t"                                                                              \
    "stp d14, d15, [sp, #48]\n\t"                                                                              \
    "stp x19, x20, [sp, #64]\n\t"                                                                              \
    "stp x21, x22, [sp, #80]\n\t"                                                                              \
    "stp x23, x24, [sp, #96]\n\t"                                                                              \
    "stp x25, x26, [sp, #112]\n\t"                                                                             \
    "stp x27, x28, [sp, #128]\n\t"                                                                             \
    "stp x29, x30, [sp, #144]\n\t"
#define BOF3_TASK_POP_SET                                                                                      \
    "ldp d8, d9, [sp, #0]\n\t"                                                                                 \
    "ldp d10, d11, [sp, #16]\n\t"                                                                              \
    "ldp d12, d13, [sp, #32]\n\t"                                                                              \
    "ldp d14, d15, [sp, #48]\n\t"                                                                              \
    "ldp x19, x20, [sp, #64]\n\t"                                                                              \
    "ldp x21, x22, [sp, #80]\n\t"                                                                              \
    "ldp x23, x24, [sp, #96]\n\t"                                                                              \
    "ldp x25, x26, [sp, #112]\n\t"                                                                             \
    "ldp x27, x28, [sp, #128]\n\t"                                                                             \
    "ldp x29, x30, [sp, #144]\n\t"                                                                             \
    "add sp, sp, #160\n\t"

// A native variable of ours into `reg` (a 64-bit register's name).
#define BOF3_TASK_LOAD(reg, sym) "adrp " reg ", " BOF3_PAGE(sym) "\n\t" "ldr " reg ", [" reg ", " BOF3_PAGEOFF(sym) "]\n\t"
// x9 = the records' place: Bof3_ImageAt + Task_Records' VA (x12 scratch).
#define BOF3_TASK_RECORDS                                                                                      \
    BOF3_TASK_LOAD("x9", Bof3_ImageAt)                                                                         \
    "movz x12, #%c[rec_lo]\n\t"                                                                                \
    "movk x12, #%c[rec_hi], lsl #16\n\t"                                                                       \
    "add x9, x9, x12\n\t"
// sp = window + the saved word at `rec` (a memory operand's text); x11 and
// x12 are free at each use (the walk's enter, the landing: the set is loaded
// after, x0 kept for contract point 2).
#define BOF3_TASK_LOAD_SP(rec)                                                                                 \
    "ldr w12, " rec "\n\t"                                                                                     \
    BOF3_TASK_LOAD("x11", Bof3_Window)                                                                         \
    "add x12, x12, x11\n\t"                                                                                    \
    "mov sp, x12\n\t"
#define BOF3_TASK_STACK_FATAL BOF3_SYM(TaskSched_StackOutsideWindow)

// The records' words as offsets from x9: Task_Records 0x66C7D0 (+0 state,
// +2 sleep, +4 saved sp), Task_CurrentOffset 0x66C850, Task_SchedulerEsp
// 0x66C854, Task_StackTop 0x66C858.
#define BOF3_TASK_RECORDS_OPERANDS [rec_lo] "i"(0x66C7D0 & 0xFFFF), [rec_hi] "i"(0x66C7D0 >> 16)

// Task_SetStackBase's check failed: the arrival sp lies outside the window,
// so no word of the game could name a task's stack pointer.
extern "C" [[noreturn]] void __cdecl TaskSched_StackOutsideWindow(std::uintptr_t sp) {
    bof3::Fatal("Task_SetStackBase: the main thread's stack pointer 0x%llX lies outside the window 0x%llX..0x%llX, "
                "where the task records' 32-bit words cannot name it (docs/based-image-design.md 6: the engine runs "
                "on the window's stack, exe_host_posix.cpp RunOnPlacedStack)",
                static_cast<unsigned long long>(sp), static_cast<unsigned long long>(bof3::image::g_window),
                static_cast<unsigned long long>(bof3::image::g_window) + 0x100000000ull);
}

// The walk as the i686 half's (its comment says what each step is): the set
// pushed (x30 the caller's return address), the scheduler's sp stored as a
// 32-bit word, the records by w10 = 0, 0x20, 0x40, 0x60 from x9; entering a
// task is sp = window + its word, the set loaded, ret through the x30 it held.
// The state and the sleep word are 16 bits (ldrh), the sleep word decremented
// before the test as the original's (a sleep of 0 lasts 65536 walks).
extern "C" __attribute__((naked)) void __cdecl Task_RunAll(void) {
    asm(BOF3_TASK_BTI
        BOF3_TASK_PUSH_SET
        BOF3_TASK_RECORDS
        "mov x11, sp\n\t"
        "str w11, [x9, #%c[sched]]\n\t"    // Task_SchedulerEsp, 32 bits
        "mov w10, #0\n"
        BOF3_LOCAL(task_sched_walk) ":\n\t"
        "str w10, [x9, #%c[cur]]\n\t"      // Task_CurrentOffset
        "add x13, x9, w10, uxtw\n\t"       // the record
        "ldrh w14, [x13, #%c[state]]\n\t"
        "cbz w14, " BOF3_LOCAL(task_sched_next) "\n\t"   // state 0: a free record
        "cmp w14, #1\n\t"                  // state 1: sleeping
        "b.ne " BOF3_LOCAL(task_sched_enter) "\n\t"
        "ldrh w14, [x13, #%c[sleep]]\n\t"
        "sub w14, w14, #1\n\t"
        "strh w14, [x13, #%c[sleep]]\n\t"  // the sleep word, 16 bits
        "tst w14, #0xFFFF\n\t"
        "b.ne " BOF3_LOCAL(task_sched_next) "\n\t"
        "mov w14, #2\n\t"
        "strh w14, [x13, #%c[state]]\n"
        BOF3_LOCAL(task_sched_enter) ":\n\t"
        BOF3_TASK_LOAD_SP("[x13, #%c[esp]]") // the task's saved sp: window + it
        BOF3_TASK_POP_SET
        "ret\n"                            // into the task, through its x30
        BOF3_ALT_ENTRY_DEF(task_sched_next)
        "add w10, w10, #0x20\n\t"
        "cmp w10, #0x80\n\t"
        "b.lo " BOF3_LOCAL(task_sched_walk) "\n\t"
        BOF3_TASK_POP_SET
        "ret"
        :
        : [sched] "i"(0x66C854 - 0x66C7D0),
          [cur] "i"(0x66C850 - 0x66C7D0),
          [state] "i"(0x66C7D0 - 0x66C7D0),
          [sleep] "i"(0x66C7D2 - 0x66C7D0),
          [esp] "i"(0x66C7D4 - 0x66C7D0),
          BOF3_TASK_RECORDS_OPERANDS);
}

// The landing, with w10 = the leaving task's record offset: the scheduler's
// sp back (window + its word), x9 the records again, the walk's next record.
// Reached by a `b` alone (Task_Sleep, Task_Restart, Task_Exit), never called.
extern "C" __attribute__((naked)) void __cdecl Task_BackToScheduler(void) {
    asm(BOF3_TASK_BTI
        BOF3_TASK_RECORDS
        BOF3_TASK_LOAD_SP("[x9, #%c[sched]]") // Task_SchedulerEsp
        "b " BOF3_ALT_ENTRY(task_sched_next)
        :
        : [sched] "i"(0x66C854 - 0x66C7D0),
          BOF3_TASK_RECORDS_OPERANDS);
}

// Task_StackTop = the arrival sp (AAPCS64 pushes no return address) -
// kStackSize, rounded down to 16 so that a first frame's `ret` leaves a task
// body 16-aligned; x0 is left that value (eax on i686). The window check
// first (design 6). BOF3X_STACKWATCH=1 adds the call with the temporaries
// x0..x18 (x0..x17 on Apple: BOF3_TASK_SAVE_X18_X30), x30 and the flags
// (NZCV) saved, the arrival sp in x0; the callee-saved ones the callee keeps. On Linux the watch is never armed
// (hook/stackwatch_posix.cpp), and its call there is a Fatal of its own.
extern "C" __attribute__((naked)) void __cdecl Task_SetStackBase(void) {
    asm(BOF3_TASK_BTI
        "mov x9, sp\n\t"
        BOF3_TASK_LOAD("x11", Bof3_Window)
        "sub x12, x9, x11\n\t"
        "lsr x12, x12, #32\n\t"            // sp - window: its top 32 bits must be 0
        "cbnz x12, " BOF3_LOCAL(task_sched_setbase_high) "\n\t"
        "mov x12, #%c[slice]\n\t"
        "sub x0, x9, x12\n\t"
        "and x0, x0, #0xFFFFFFFFFFFFFFF0\n\t"
        BOF3_TASK_RECORDS
        "str w0, [x9, #%c[top]]\n\t"       // Task_StackTop
        "adrp x12, " BOF3_PAGE(StackWatch_Armed) "\n\t"
        "ldrb w12, [x12, " BOF3_PAGEOFF(StackWatch_Armed) "]\n\t"
        "cbnz w12, " BOF3_LOCAL(task_sched_setbase_watch) "\n\t"
        "ret\n"
        BOF3_LOCAL(task_sched_setbase_watch) ":\n\t"
        "sub sp, sp, #176\n\t"
        "stp x0, x1, [sp, #0]\n\t"
        "stp x2, x3, [sp, #16]\n\t"
        "stp x4, x5, [sp, #32]\n\t"
        "stp x6, x7, [sp, #48]\n\t"
        "stp x8, x9, [sp, #64]\n\t"
        "stp x10, x11, [sp, #80]\n\t"
        "stp x12, x13, [sp, #96]\n\t"
        "stp x14, x15, [sp, #112]\n\t"
        "stp x16, x17, [sp, #128]\n\t"
        BOF3_TASK_SAVE_X18_X30
        "mrs x9, nzcv\n\t"
        "str x9, [sp, #160]\n\t"
        "add x0, sp, #176\n\t"             // the arrival sp (in the window: checked above)
        "bl " BOF3_SYM(StackWatch_AtSetStackBase) "\n\t"
        "ldr x9, [sp, #160]\n\t"
        "msr nzcv, x9\n\t"
        "ldp x0, x1, [sp, #0]\n\t"
        "ldp x2, x3, [sp, #16]\n\t"
        "ldp x4, x5, [sp, #32]\n\t"
        "ldp x6, x7, [sp, #48]\n\t"
        "ldp x8, x9, [sp, #64]\n\t"
        "ldp x10, x11, [sp, #80]\n\t"
        "ldp x12, x13, [sp, #96]\n\t"
        "ldp x14, x15, [sp, #112]\n\t"
        "ldp x16, x17, [sp, #128]\n\t"
        BOF3_TASK_LOAD_X18_X30
        "add sp, sp, #176\n\t"
        "ret\n"
        BOF3_LOCAL(task_sched_setbase_high) ":\n\t"
        "mov x0, x9\n\t"
        "bl " BOF3_TASK_STACK_FATAL        // never returns
        :
        : [top] "i"(0x66C858 - 0x66C7D0),
          [slice] "i"(task_sched::kStackSize),
          BOF3_TASK_RECORDS_OPERANDS);
}

// The current task sleeps for `frames` (w0; the low 16 bits): the set under
// sp with x30 its return address into the task, state 1 and the sleep word,
// the sp stored, the landing with w10 = the record offset.
extern "C" __attribute__((naked)) void __cdecl Task_Sleep(int) {
    asm(BOF3_TASK_BTI
        BOF3_TASK_PUSH_SET
        BOF3_TASK_RECORDS
        "ldr w10, [x9, #%c[cur]]\n\t"      // Task_CurrentOffset
        "add x13, x9, w10, uxtw\n\t"
        "mov w14, #1\n\t"
        "strh w14, [x13, #%c[state]]\n\t"  // state: sleeping
        "strh w0, [x13, #%c[sleep]]\n\t"   // the sleep word
        "mov x11, sp\n\t"
        "str w11, [x13, #%c[esp]]\n\t"     // the saved sp, 32 bits
        "b " BOF3_SYM(Task_BackToScheduler)
        :
        : [cur] "i"(0x66C850 - 0x66C7D0),
          [state] "i"(0x66C7D0 - 0x66C7D0),
          [sleep] "i"(0x66C7D2 - 0x66C7D0),
          [esp] "i"(0x66C7D4 - 0x66C7D0),
          BOF3_TASK_RECORDS_OPERANDS);
}

// The current task starts again at `entry` (x0) on the next frame: state 2,
// the task's frame marks dropped (ours: the i686 half says why), a fresh sp
// kFirstFrame below the slot's top (32-bit arithmetic, as Task_Create's), the
// entry stored as eight bytes at kEntrySlot above it - x30's slot, which the
// walk's ret goes through - and the landing. The task that held the
// registers never resumes from here.
extern "C" __attribute__((naked)) void __cdecl Task_Restart(void*) {
    asm(BOF3_TASK_BTI
        BOF3_TASK_RECORDS
        "ldr w10, [x9, #%c[cur]]\n\t"      // Task_CurrentOffset
        "add x13, x9, w10, uxtw\n\t"
        "mov w14, #2\n\t"
        "strh w14, [x13, #%c[state]]\n\t"  // state: runnable
        "adrp x14, " BOF3_PAGE(Task_FrameDepth) "\n\t"
        "add x14, x14, " BOF3_PAGEOFF(Task_FrameDepth) "\n\t"
        "strb wzr, [x14, w10, uxtw]\n\t"   // ours: the task's frame marks dropped
        "lsr w11, w10, #5\n\t"             // the slot
        "mov w14, #%c[slice]\n\t"
        "mul w11, w11, w14\n\t"            // slot * kStackSize
        "ldr w12, [x9, #%c[top]]\n\t"      // Task_StackTop
        "sub w12, w12, w11\n\t"
        "sub w12, w12, #%c[first]\n\t"     // kFirstFrame; the 32-bit ops zero x12's upper half
        "str w12, [x13, #%c[esp]]\n\t"     // the saved sp
        BOF3_TASK_LOAD("x11", Bof3_Window)
        "add x12, x12, x11\n\t"            // window + the saved sp
        "str x0, [x12, #%c[entry]]\n\t"    // the entry at kEntrySlot, where the ret reaches it
        "b " BOF3_SYM(Task_BackToScheduler)
        :
        : [cur] "i"(0x66C850 - 0x66C7D0),
          [state] "i"(0x66C7D0 - 0x66C7D0),
          [top] "i"(0x66C858 - 0x66C7D0),
          [esp] "i"(0x66C7D4 - 0x66C7D0),
          [slice] "i"(task_sched::kStackSize),
          [first] "i"(task_sched::kFirstFrame),
          [entry] "i"(task_sched::kEntrySlot),
          BOF3_TASK_RECORDS_OPERANDS);
}

// The current task ends: the six dwords +0..+0x17 of its record zeroed
// (+0x18..+0x1F kept), the landing.
extern "C" __attribute__((naked)) void __cdecl Task_Exit(void) {
    asm(BOF3_TASK_BTI
        BOF3_TASK_RECORDS
        "ldr w10, [x9, #%c[cur]]\n\t"      // Task_CurrentOffset
        "add x13, x9, w10, uxtw\n\t"
        "str wzr, [x13, #%c[d0]]\n\t"
        "str wzr, [x13, #%c[d1]]\n\t"
        "str wzr, [x13, #%c[d2]]\n\t"
        "str wzr, [x13, #%c[d3]]\n\t"
        "str wzr, [x13, #%c[d4]]\n\t"
        "str wzr, [x13, #%c[d5]]\n\t"
        "b " BOF3_SYM(Task_BackToScheduler)
        :
        : [cur] "i"(0x66C850 - 0x66C7D0),
          [d0] "i"(0x66C7D0 - 0x66C7D0),
          [d1] "i"(0x66C7D4 - 0x66C7D0),
          [d2] "i"(0x66C7D8 - 0x66C7D0),
          [d3] "i"(0x66C7DC - 0x66C7D0),
          [d4] "i"(0x66C7E0 - 0x66C7D0),
          [d5] "i"(0x66C7E4 - 0x66C7D0),
          BOF3_TASK_RECORDS_OPERANDS);
}

#undef BOF3_TASK_BTI
#undef BOF3_TASK_SAVE_X18_X30
#undef BOF3_TASK_LOAD_X18_X30
#undef BOF3_TASK_PUSH_SET
#undef BOF3_TASK_POP_SET
#undef BOF3_TASK_LOAD
#undef BOF3_TASK_RECORDS
#undef BOF3_TASK_LOAD_SP
#undef BOF3_TASK_STACK_FATAL
#undef BOF3_TASK_RECORDS_OPERANDS

#endif  // BOF3_TASK_SWITCH_FUNCTIONS
