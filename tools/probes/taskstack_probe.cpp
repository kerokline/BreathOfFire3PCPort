// A 64-bit probe of the task switch's x86-64 shape, for docs/x64-build-design.md
// (the 64-bit build round, group XA2; stage B1 writes the real one in
// src/game/task_sched.cpp). The 32-bit switch is Capcom's instruction for
// instruction: a task's saved esp in a 32-bit word of its record, the
// scheduler's esp in Task_SchedulerEsp, six pops and a `ret` into the task.
// This probe runs the same contract with rsp and the x86-64 callee-saved set
// (rbx rbp rsi rdi r12..r15, xmm6..xmm15) on a task arena below 4 GB, the
// saved stack pointers 32-bit words still, and measures:
//
//   1. that a task's locals in callee-saved registers survive a yield (a
//      double and an integer loop spanning yields against a straight run);
//   2. the entry frame's shape: the entry address above the 224-byte register
//      set, the 32 bytes of home space Win64 gives a callee above its return
//      address, and rsp == 8 (mod 16) at the entry (kFirstFrame, kEntrySlot);
//   3. whether a vectored exception handler is reached for a fault taken
//      while rsp lies on the arena, outside the TIB's StackBase..StackLimit
//      (the crash reporter is a vectored handler, src/hook/crash.cpp), and
//      what the TIB says there;
//   4. where VirtualAlloc(nullptr) puts the arena in an executable with and
//      without DYNAMIC_BASE (the two builds below).
//
//   x86_64-w64-mingw32-clang++ -O2 -o taskstack_fixed.exe tools/probes/taskstack_probe.cpp \
//       -Wl,--image-base,0x400000 -Wl,--disable-dynamicbase -Wl,--disable-reloc-section
//   x86_64-w64-mingw32-clang++ -O2 -o taskstack_aslr.exe tools/probes/taskstack_probe.cpp
//   ./taskstack_fixed.exe ; ./taskstack_aslr.exe
//
// Measured 2026-11-01: the results are in docs/x64-build-design.md 7.
//
// The file has two arms by target: x86-64 Windows (above, unchanged) and
// aarch64 Linux (below its own comment; the ARM64 round's A1-t gate).
#if defined(_WIN32) && defined(__x86_64__)

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// The record shape of Task_Records (0x66C7D0): +0 state (u16), +2 sleep
// (u16), +4 saved stack pointer (u32), 0x20 bytes a record, four records.
constexpr unsigned kTasks = 4, kRecordSize = 0x20, kSlice = 0x4000;
// x86-64: 8 GPRs + 10 xmm = 64 + 160 = 224 bytes of saved set under the
// return address; the entry at sp + 224; 32 bytes of home space and the
// 8 (mod 16) rule above it: the first frame is 0x110 below the slice's top.
constexpr std::uint32_t kSetBytes = 224, kEntrySlot = kSetBytes, kFirstFrame = kSetBytes + 48;
static_assert(kFirstFrame % 16 == 0, "the first sp is 16-aligned, so rsp == 8 (mod 16) after the ret");

struct alignas(16) Records {
    std::uint8_t r[kTasks * kRecordSize];
};
Records g_records;
std::uint32_t g_scheduler_sp;   // Task_SchedulerEsp's shape: a 32-bit word
std::uint32_t g_current;        // Task_CurrentOffset
std::uint32_t g_stack_top;      // Task_StackTop

std::uint16_t& State(unsigned k) { return *reinterpret_cast<std::uint16_t*>(g_records.r + k * kRecordSize); }
std::uint32_t& SavedSp(unsigned k) { return *reinterpret_cast<std::uint32_t*>(g_records.r + k * kRecordSize + 4); }

}  // namespace

// --- the switch, x86-64 -----------------------------------------------------
//
// The walk as the original's: records by offset edx = 0, 0x20, 0x40, 0x60;
// state 0 skipped, state 1 sleeping (not modelled here: no sleep word),
// else entered. rbx holds the records' base (in the real switch, the image's
// base: Bof3_ImageMove's 64-bit successor, loaded RIP-relative).

extern "C" __attribute__((naked)) void Task_RunAll64(void) {
    asm("pushq %%rbx\n\t"
        "pushq %%rbp\n\t"
        "pushq %%rsi\n\t"
        "pushq %%rdi\n\t"
        "pushq %%r12\n\t"
        "pushq %%r13\n\t"
        "pushq %%r14\n\t"
        "pushq %%r15\n\t"
        "subq $160, %%rsp\n\t"
        "movups %%xmm6, 0(%%rsp)\n\t"
        "movups %%xmm7, 16(%%rsp)\n\t"
        "movups %%xmm8, 32(%%rsp)\n\t"
        "movups %%xmm9, 48(%%rsp)\n\t"
        "movups %%xmm10, 64(%%rsp)\n\t"
        "movups %%xmm11, 80(%%rsp)\n\t"
        "movups %%xmm12, 96(%%rsp)\n\t"
        "movups %%xmm13, 112(%%rsp)\n\t"
        "movups %%xmm14, 128(%%rsp)\n\t"
        "movups %%xmm15, 144(%%rsp)\n\t"
        "movl %%esp, %c[sched](%%rip)\n\t"      // the scheduler's sp, a 32-bit word (the stack is below 4 GB)
        "leaq %c[recs](%%rip), %%rbx\n\t"
        "xorl %%edx, %%edx\n"
        ".Lwalk:\n\t"
        "movl %%edx, %c[cur](%%rip)\n\t"
        "cmpw $0, (%%rbx,%%rdx)\n\t"
        "je .Lnext\n\t"
        "movl 4(%%rbx,%%rdx), %%esp\n\t"        // the task's saved sp: zero-extended into rsp
        "movups 0(%%rsp), %%xmm6\n\t"
        "movups 16(%%rsp), %%xmm7\n\t"
        "movups 32(%%rsp), %%xmm8\n\t"
        "movups 48(%%rsp), %%xmm9\n\t"
        "movups 64(%%rsp), %%xmm10\n\t"
        "movups 80(%%rsp), %%xmm11\n\t"
        "movups 96(%%rsp), %%xmm12\n\t"
        "movups 112(%%rsp), %%xmm13\n\t"
        "movups 128(%%rsp), %%xmm14\n\t"
        "movups 144(%%rsp), %%xmm15\n\t"
        "addq $160, %%rsp\n\t"
        "popq %%r15\n\t"
        "popq %%r14\n\t"
        "popq %%r13\n\t"
        "popq %%r12\n\t"
        "popq %%rdi\n\t"
        "popq %%rsi\n\t"
        "popq %%rbp\n\t"
        "popq %%rbx\n\t"
        "ret\n"
        ".Lnext:\n\t"
        "addl $0x20, %%edx\n\t"
        "cmpl $0x80, %%edx\n\t"
        "jb .Lwalk\n\t"
        "movups 0(%%rsp), %%xmm6\n\t"
        "movups 16(%%rsp), %%xmm7\n\t"
        "movups 32(%%rsp), %%xmm8\n\t"
        "movups 48(%%rsp), %%xmm9\n\t"
        "movups 64(%%rsp), %%xmm10\n\t"
        "movups 80(%%rsp), %%xmm11\n\t"
        "movups 96(%%rsp), %%xmm12\n\t"
        "movups 112(%%rsp), %%xmm13\n\t"
        "movups 128(%%rsp), %%xmm14\n\t"
        "movups 144(%%rsp), %%xmm15\n\t"
        "addq $160, %%rsp\n\t"
        "popq %%r15\n\t"
        "popq %%r14\n\t"
        "popq %%r13\n\t"
        "popq %%r12\n\t"
        "popq %%rdi\n\t"
        "popq %%rsi\n\t"
        "popq %%rbp\n\t"
        "popq %%rbx\n\t"
        "ret"
        :
        : [sched] "i"(&g_scheduler_sp), [recs] "i"(&g_records), [cur] "i"(&g_current));
}

// The landing: the scheduler's sp back, the walk goes on at the next record.
extern "C" __attribute__((naked)) void Task_BackToScheduler64(void) {
    asm("movl %c[sched](%%rip), %%esp\n\t"
        "leaq %c[recs](%%rip), %%rbx\n\t"
        "movl %c[cur](%%rip), %%edx\n\t"
        "jmp .Lnext"
        :
        : [sched] "i"(&g_scheduler_sp), [recs] "i"(&g_records), [cur] "i"(&g_current));
}

// A yield: the set under the return address, sp stored, the landing.
extern "C" __attribute__((naked)) void Task_Yield64(void) {
    asm("pushq %%rbx\n\t"
        "pushq %%rbp\n\t"
        "pushq %%rsi\n\t"
        "pushq %%rdi\n\t"
        "pushq %%r12\n\t"
        "pushq %%r13\n\t"
        "pushq %%r14\n\t"
        "pushq %%r15\n\t"
        "subq $160, %%rsp\n\t"
        "movups %%xmm6, 0(%%rsp)\n\t"
        "movups %%xmm7, 16(%%rsp)\n\t"
        "movups %%xmm8, 32(%%rsp)\n\t"
        "movups %%xmm9, 48(%%rsp)\n\t"
        "movups %%xmm10, 64(%%rsp)\n\t"
        "movups %%xmm11, 80(%%rsp)\n\t"
        "movups %%xmm12, 96(%%rsp)\n\t"
        "movups %%xmm13, 112(%%rsp)\n\t"
        "movups %%xmm14, 128(%%rsp)\n\t"
        "movups %%xmm15, 144(%%rsp)\n\t"
        "leaq %c[recs](%%rip), %%rcx\n\t"
        "movl %c[cur](%%rip), %%edx\n\t"
        "movl %%esp, 4(%%rcx,%%rdx)\n\t"
        "jmp Task_BackToScheduler64"
        :
        : [recs] "i"(&g_records), [cur] "i"(&g_current));
}

// The task ends: state 0, the landing.
extern "C" __attribute__((naked)) void Task_Exit64(void) {
    asm("leaq %c[recs](%%rip), %%rcx\n\t"
        "movl %c[cur](%%rip), %%edx\n\t"
        "movw $0, (%%rcx,%%rdx)\n\t"
        "jmp Task_BackToScheduler64"
        :
        : [recs] "i"(&g_records), [cur] "i"(&g_current));
}

namespace {

// Task_Create's shape: state 2, the first sp kFirstFrame below the slot's
// top, the entry above the set.
void Create(unsigned slot, void (*entry)()) {
    State(slot) = 2;
    const std::uint32_t sp = g_stack_top - slot * kSlice - kFirstFrame;
    SavedSp(slot) = sp;
    std::memset(reinterpret_cast<void*>(static_cast<std::uintptr_t>(sp)), 0, kFirstFrame);
    const std::uint64_t e = reinterpret_cast<std::uintptr_t>(entry);
    std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(sp + kEntrySlot)), &e, 8);
}

// --- 1. registers across a yield --------------------------------------------

volatile double g_sink_d;
volatile long long g_sink_i;
double g_task_d;
long long g_task_i;
unsigned g_yields;
std::uintptr_t g_entry_rsp;

__attribute__((noinline)) double Work(unsigned n, bool yield) {
    // Several live values across the calls: the compiler keeps them in
    // callee-saved registers (xmm6..xmm15 for the doubles).
    double a = 1.0, b = 0.5, c = 0.25, d = 0.125, e = 1.5, f = 2.5;
    long long i1 = 7, i2 = 11, i3 = 13, i4 = 17;
    for (unsigned k = 1; k <= n; ++k) {
        a = a * 1.0001 + b;
        b = b * 0.999 + c;
        c = c + d * 0.5;
        d = d * 1.01 + e * 0.001;
        e = e - f * 0.0001;
        f = f + a * 0.00001;
        i1 = i1 * 3 + i2;
        i2 = i2 * 5 + i3;
        i3 = i3 * 7 + i4;
        i4 = i4 * 11 + static_cast<long long>(k);
        if (yield) {
            ++g_yields;
            Task_Yield64();
        }
        g_sink_d = a;   // keep the compiler honest: the values must exist after the call
        g_sink_i = i1;
    }
    g_task_i = i1 + i2 + i3 + i4;
    return a + b + c + d + e + f;
}

void TaskA() {
    std::uintptr_t rsp;
    asm("leaq 8(%%rsp), %0" : "=r"(rsp));   // the entry's rsp, before this function's own prologue
    g_entry_rsp = rsp;
    g_task_d = Work(50, true);
    Task_Exit64();
}

// The other task scribbles every callee-saved register between A's yields.
void TaskB() {
    for (unsigned k = 0; k < 60; ++k) {
        asm volatile(
            "movq $-1, %%rbx\n\t"
            "movq $-2, %%rsi\n\t"
            "movq $-3, %%rdi\n\t"
            "movq $-4, %%r12\n\t"
            "movq $-5, %%r13\n\t"
            "movq $-6, %%r14\n\t"
            "movq $-7, %%r15\n\t"
            "pcmpeqd %%xmm6, %%xmm6\n\t"
            "movdqa %%xmm6, %%xmm7\n\t"
            "movdqa %%xmm6, %%xmm8\n\t"
            "movdqa %%xmm6, %%xmm9\n\t"
            "movdqa %%xmm6, %%xmm10\n\t"
            "movdqa %%xmm6, %%xmm11\n\t"
            "movdqa %%xmm6, %%xmm12\n\t"
            "movdqa %%xmm6, %%xmm13\n\t"
            "movdqa %%xmm6, %%xmm14\n\t"
            "movdqa %%xmm6, %%xmm15\n\t"
            :
            :
            : "rbx", "rsi", "rdi", "r12", "r13", "r14", "r15", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12",
              "xmm13", "xmm14", "xmm15", "memory");
        Task_Yield64();
    }
    Task_Exit64();
}

// --- 3. a fault on the arena --------------------------------------------------

std::uintptr_t g_recover;
LONG g_veh_hits;
std::uintptr_t g_veh_rsp, g_veh_base, g_veh_limit;

LONG WINAPI OnException(EXCEPTION_POINTERS* p) {
    if (p->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    ++g_veh_hits;
    g_veh_rsp = p->ContextRecord->Rsp;
    g_veh_base = __readgsqword(0x08);
    g_veh_limit = __readgsqword(0x10);
    p->ContextRecord->Rip = g_recover;
    return EXCEPTION_CONTINUE_EXECUTION;
}

void TaskFault() {
    asm volatile(
        "leaq 1f(%%rip), %%rax\n\t"
        "movq %%rax, %0\n\t"
        "movl 0, %%eax\n"   // reads address 0: the fault
        "1:\n\t"
        : "=m"(g_recover)
        :
        : "rax", "memory");
    Task_Exit64();
}

std::uintptr_t g_fiber_local;
void WINAPI FiberBody(void* caller) {
    int local = 0;
    g_fiber_local = reinterpret_cast<std::uintptr_t>(&local);
    SwitchToFiber(caller);
}

}  // namespace

int main() {
    const void* module = GetModuleHandleW(nullptr);
    std::printf("module %p, TIB StackBase 0x%llX StackLimit 0x%llX\n", module, (unsigned long long)__readgsqword(0x08),
                (unsigned long long)__readgsqword(0x10));

    // 4. the arena where VirtualAlloc(nullptr) puts it, and other blocks of ours
    void* arena = VirtualAlloc(nullptr, kTasks * kSlice, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    void* block = VirtualAlloc(nullptr, 256 * 1024, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);   // mp3.cpp's decoder stack
    void* fiber = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
    void* own = CreateFiberEx(256 * 1024, 1024 * 1024, FIBER_FLAG_FLOAT_SWITCH, &FiberBody, fiber);
    if (own) SwitchToFiber(own);
    std::printf("VirtualAlloc(nullptr): the arena at %p, a 256 KB block at %p; a 1 MB fiber's stack at 0x%llX; "
                "malloc(1 MB) %p, malloc(17 MB) %p\n",
                arena, block, (unsigned long long)g_fiber_local, std::malloc(1 << 20), std::malloc(17 << 20));
    if (!arena || reinterpret_cast<std::uintptr_t>(arena) > 0xFFFFFFFFull - kTasks * kSlice) {
        std::printf("the arena is not below 4 GB: the switch's 32-bit words cannot hold it; stopping\n");
        return 1;
    }
    g_stack_top = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(arena) + kTasks * kSlice);

    // 1 and 2: two tasks, A working across yields, B scribbling the set
    std::memset(&g_records, 0, sizeof g_records);
    Create(0, &TaskA);
    Create(1, &TaskB);
    unsigned walks = 0;
    while (State(0) || State(1)) {
        Task_RunAll64();
        ++walks;
    }
    g_yields = 0;
    const double straight_d = Work(50, false);
    const long long straight_i = g_task_i;
    std::printf("the switch: %u walks, task A yielded 50 times; doubles %s (%.17g vs %.17g), integers %s\n", walks,
                g_task_d == straight_d ? "preserved" : "LOST", g_task_d, straight_d, g_task_i == straight_i ? "preserved" : "LOST");
    std::printf("the entry frame: rsp at the entry 0x%llX = slice top - 0x%llX, rsp mod 16 = %llu (8 wanted), the "
                "home space above it inside the slice: %s\n",
                (unsigned long long)g_entry_rsp, (unsigned long long)(g_stack_top - g_entry_rsp), (unsigned long long)(g_entry_rsp % 16),
                g_entry_rsp + 8 + 32 <= g_stack_top ? "yes" : "NO");

    // 3: a fault on the arena, the vectored handler
    AddVectoredExceptionHandler(1, &OnException);
    std::memset(&g_records, 0, sizeof g_records);
    Create(2, &TaskFault);
    while (State(2)) Task_RunAll64();
    std::printf("a fault on the arena: vectored handler reached %ld time(s); rsp there 0x%llX (%s the TIB's "
                "StackLimit..StackBase 0x%llX..0x%llX), continued and the task exited\n",
                g_veh_hits, (unsigned long long)g_veh_rsp,
                g_veh_rsp >= g_veh_limit && g_veh_rsp < g_veh_base ? "inside" : "outside", (unsigned long long)g_veh_limit,
                (unsigned long long)g_veh_base);
    return 0;
}

#elif defined(__linux__) && defined(__aarch64__)

// --- the aarch64 Linux arm ---------------------------------------------------
//
// The ARM64 round's A1-t gate (docs/arm64-linux-round.md 3: "the probe passes
// on the Pi before task_switch_aarch64.h is used"). The contract of
// src/game/task_switch.h in the based shape of task_switch_x86_64.h, for sp
// and the AAPCS64 callee-saved set: x19..x28, x29 (fp), x30 (lr), d8..d15.
// No game code: the window, the records and the slices are the probe's own,
// at the game's offsets so that the addressing the header needs is the one
// measured here (0x66C7D0 is no load's immediate offset on ARM64: the base
// is window + 0x66C000 and the offsets 0x7D0.. ride on it).
//
//   1. a task's locals in callee-saved registers survive a yield, against a
//      straight run, with another task scribbling x19..x28 and d8..d15;
//   2. the entry frame: kFirstFrame = the set, 160 bytes; the entry in the
//      x30 slot (kEntrySlot 88), reached by `ret`; sp at the entry is the
//      slice's top, 0 mod 16 (AAPCS64 has no home space and no return
//      address on the stack); x29 at the entry is 0, the frame chain's end;
//   3. Task_Sleep's walk count, Task_Restart's fresh frame, Task_Exit;
//   4. a SIGSEGV taken while sp lies on a slice: the handler is reached on
//      the slice (no sigaltstack) and on an alternate stack (SA_ONSTACK),
//      the signal frame's size on the slice, and the fault's pc and sp as
//      mcontext_t gives them (row 3 of the round's 1.3 reads the same
//      fields); the task continues and exits;
//   5. FPCR across a switch: a task that changes FPCR.RMode and yields
//      leaves it changed for the scheduler (the switch saves no control
//      state: contract point 5 is the ABI's and the blocks', not the
//      switch's);
//   6. the cost of one round trip (enter, yield, landing).
//
// A saved sp is a 32-bit word; sp is set from window + word through x9, so
// sp never holds the bare word (a signal between two instructions finds a
// valid stack); a stored sp is its low 32 bits (the window lies on a 4 GB
// boundary). The scheduler runs on a placed stack inside the window, as the
// engine does (exe_host_posix.cpp RunOnPlacedStack).
//
//   clang++ -O2 -o taskstack_a64 tools/probes/taskstack_probe.cpp && ./taskstack_a64
//   g++ -O2 -o taskstack_a64g tools/probes/taskstack_probe.cpp && ./taskstack_a64g
#include <signal.h>
#include <sys/mman.h>
#include <time.h>
#include <ucontext.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define TP_STR2(x) #x
#define TP_STR(x) TP_STR2(x)

// The game's words, as offsets in the window (image at 0x400000: the VA is
// the offset). Records 0x66C7D0 (+0 state, +2 sleep, +4 saved sp), the
// current offset 0x66C850, the scheduler's sp 0x66C854, the stacks' top
// 0x66C858 - each as window + 0x66C000 + the low 12 bits.
#define TP_PAGE 0x66C
#define TP_RECS 0x7D0
#define TP_CUR 0x850
#define TP_SCHED 0x854
#define TP_TOP 0x858
#define TP_STACKSIZE 0x8000
#define TP_FIRSTFRAME 160
#define TP_ENTRYSLOT 88

namespace {
constexpr unsigned kTasks = 4, kRecordSize = 0x20;
constexpr std::uint32_t kStackSize = TP_STACKSIZE, kFirstFrame = TP_FIRSTFRAME, kEntrySlot = TP_ENTRYSLOT;
static_assert(kFirstFrame % 16 == 0, "sp is 16-aligned at every access (AAPCS64): the set is a multiple of 16");
static_assert(kEntrySlot == 80 + 8, "x30 is the second word of the x29/x30 pair at +80");
}  // namespace

extern "C" {
__attribute__((visibility("hidden"))) std::uint64_t TaskProbe_Window;
__attribute__((visibility("hidden"))) void TaskProbe_StackOutsideWindow(std::uint64_t sp) {
    std::printf("FATAL: Task_SetStackBase: sp 0x%llX lies outside the window 0x%llX\n", (unsigned long long)sp,
                (unsigned long long)TaskProbe_Window);
    std::exit(3);
}
}

// GCC 14 has no `naked` on aarch64 (it ignores the attribute and builds a
// frame), so the switch's entries are file-scope asm, which both compilers
// take: TP_FUNC opens one, TP_END closes it.
#define TP_FUNC(name) ".text\n\t.globl " name "\n\t.type " name ", %function\n\t.p2align 2\n" name ":\n\t"
#define TP_END(name) ".size " name ", .-" name "\n"

// The set: 12 x-registers and 8 d-registers, 96 + 64 = 160 bytes, from the
// saved sp up: x19,x20 +0; x21,x22 +16; x23,x24 +32; x25,x26 +48; x27,x28 +64;
// x29,x30 +80 (x30 at kEntrySlot); d8..d15 +96..+160.
#define TP_PUSH_SET                  \
    "sub sp, sp, #160\n\t"           \
    "stp x19, x20, [sp, #0]\n\t"     \
    "stp x21, x22, [sp, #16]\n\t"    \
    "stp x23, x24, [sp, #32]\n\t"    \
    "stp x25, x26, [sp, #48]\n\t"    \
    "stp x27, x28, [sp, #64]\n\t"    \
    "stp x29, x30, [sp, #80]\n\t"    \
    "stp d8, d9, [sp, #96]\n\t"      \
    "stp d10, d11, [sp, #112]\n\t"   \
    "stp d12, d13, [sp, #128]\n\t"   \
    "stp d14, d15, [sp, #144]\n\t"
#define TP_POP_SET                   \
    "ldp x19, x20, [sp, #0]\n\t"     \
    "ldp x21, x22, [sp, #16]\n\t"    \
    "ldp x23, x24, [sp, #32]\n\t"    \
    "ldp x25, x26, [sp, #48]\n\t"    \
    "ldp x27, x28, [sp, #64]\n\t"    \
    "ldp x29, x30, [sp, #80]\n\t"    \
    "ldp d8, d9, [sp, #96]\n\t"      \
    "ldp d10, d11, [sp, #112]\n\t"   \
    "ldp d12, d13, [sp, #128]\n\t"   \
    "ldp d14, d15, [sp, #144]\n\t"   \
    "add sp, sp, #160\n\t"
// x10 = the window, x11 = window + 0x66C000 (the words' page).
#define TP_BASE                                         \
    "adrp x10, TaskProbe_Window\n\t"                    \
    "ldr x10, [x10, :lo12:TaskProbe_Window]\n\t"        \
    "add x11, x10, #" TP_STR(TP_PAGE) ", lsl #12\n\t"
// sp = window + the word at [x11 + off] (+ index): through x9, never the bare word.
#define TP_LOAD_SP(addr) "ldr w9, " addr "\n\t" "add x9, x10, w9, uxtw\n\t" "mov sp, x9\n\t"

// The walk: the set pushed, the scheduler's sp stored (its low 32 bits), the
// records by w12 = 0, 0x20, 0x40, 0x60; state 0 skipped, state 1 counts its
// sleep word down (to 0: state 2, entered), else entered: sp from the word,
// the set popped, `ret` through x30.
extern "C" void TaskProbe_RunAll(void);
asm(TP_FUNC("TaskProbe_RunAll")
    TP_PUSH_SET
        TP_BASE
        "mov x9, sp\n\t"
        "str w9, [x11, #" TP_STR(TP_SCHED) "]\n\t"
        "mov w12, #0\n"
        "TaskProbe_Walk:\n\t"
        "str w12, [x11, #" TP_STR(TP_CUR) "]\n\t"
        "add x13, x11, #" TP_STR(TP_RECS) "\n\t"
        "ldrh w14, [x13, x12]\n\t"
        "cbz w14, TaskProbe_Next\n\t"
        "cmp w14, #1\n\t"
        "b.ne 1f\n\t"
        "add x15, x13, #2\n\t"
        "ldrh w14, [x15, x12]\n\t"
        "subs w14, w14, #1\n\t"
        "strh w14, [x15, x12]\n\t"
        "b.ne TaskProbe_Next\n\t"
        "mov w14, #2\n\t"
        "strh w14, [x13, x12]\n"
        "1:\n\t"
        "add x15, x13, #4\n\t"
        TP_LOAD_SP("[x15, x12]")
        TP_POP_SET
        "ret\n"
        ".globl TaskProbe_Next\n"
        "TaskProbe_Next:\n\t"
        "add w12, w12, #0x20\n\t"
        "cmp w12, #0x80\n\t"
        "b.lo TaskProbe_Walk\n\t"
        TP_POP_SET
        "ret"
    "\n" TP_END("TaskProbe_RunAll"));

// The landing: the scheduler's sp back, the walk's offset from its word, the
// next record.
extern "C" void TaskProbe_BackToScheduler(void);
asm(TP_FUNC("TaskProbe_BackToScheduler")
    TP_BASE
        TP_LOAD_SP("[x11, #" TP_STR(TP_SCHED) "]")
        "ldr w12, [x11, #" TP_STR(TP_CUR) "]\n\t"
        "b TaskProbe_Next"
    "\n" TP_END("TaskProbe_BackToScheduler"));

// A yield, as Task_Sleep(1) without the sleep: the set under nothing (x30 in
// the set is the way back), the sp stored, the landing.
extern "C" void TaskProbe_Yield(void);
asm(TP_FUNC("TaskProbe_Yield")
    TP_PUSH_SET
        TP_BASE
        "ldr w12, [x11, #" TP_STR(TP_CUR) "]\n\t"
        "add x13, x11, #" TP_STR(TP_RECS) " + 4\n\t"
        "mov x9, sp\n\t"
        "str w9, [x13, x12]\n\t"
        "b TaskProbe_BackToScheduler"
    "\n" TP_END("TaskProbe_Yield"));

// Task_Sleep(frames in w0): state 1, the sleep word, the set, the sp, the landing.
extern "C" void TaskProbe_Sleep(int);
asm(TP_FUNC("TaskProbe_Sleep")
    TP_PUSH_SET
        TP_BASE
        "ldr w12, [x11, #" TP_STR(TP_CUR) "]\n\t"
        "add x13, x11, #" TP_STR(TP_RECS) "\n\t"
        "mov w14, #1\n\t"
        "strh w14, [x13, x12]\n\t"
        "add x15, x13, #2\n\t"
        "strh w0, [x15, x12]\n\t"
        "add x15, x13, #4\n\t"
        "mov x9, sp\n\t"
        "str w9, [x15, x12]\n\t"
        "b TaskProbe_BackToScheduler"
    "\n" TP_END("TaskProbe_Sleep"));

// Task_Restart(entry in x0): state 2, a fresh sp word kFirstFrame below the
// slot's top (32-bit arithmetic), the entry at kEntrySlot and 0 in the x29
// slot, the landing. The registers of the task that called are dropped.
extern "C" void TaskProbe_Restart(void*);
asm(TP_FUNC("TaskProbe_Restart")
    TP_BASE
        "ldr w12, [x11, #" TP_STR(TP_CUR) "]\n\t"
        "add x13, x11, #" TP_STR(TP_RECS) "\n\t"
        "mov w14, #2\n\t"
        "strh w14, [x13, x12]\n\t"
        "lsr w14, w12, #5\n\t"                       // the slot
        "mov w15, #" TP_STR(TP_STACKSIZE) "\n\t"
        "mul w14, w14, w15\n\t"
        "ldr w15, [x11, #" TP_STR(TP_TOP) "]\n\t"
        "sub w14, w15, w14\n\t"
        "sub w14, w14, #" TP_STR(TP_FIRSTFRAME) "\n\t"   // the fresh sp word
        "add x15, x13, #4\n\t"
        "str w14, [x15, x12]\n\t"
        "add x14, x10, w14, uxtw\n\t"
        "stp xzr, x0, [x14, #80]\n\t"                // x29 = 0, x30 = the entry
        "b TaskProbe_BackToScheduler"
    "\n" TP_END("TaskProbe_Restart"));

// Task_Exit: the six words +0..+0x17 of the record zeroed, the landing.
extern "C" void TaskProbe_Exit(void);
asm(TP_FUNC("TaskProbe_Exit")
    TP_BASE
        "ldr w12, [x11, #" TP_STR(TP_CUR) "]\n\t"
        "add x13, x11, #" TP_STR(TP_RECS) "\n\t"
        "add x13, x13, x12\n\t"
        "stp xzr, xzr, [x13]\n\t"
        "str xzr, [x13, #16]\n\t"
        "b TaskProbe_BackToScheduler"
    "\n" TP_END("TaskProbe_Exit"));

// Task_SetStackBase: sp must lie in the window (its distance below 4 GB);
// Task_StackTop = (sp - kStackSize) rounded down to 16. Nothing is pushed on
// ARM64, so the arrival sp is the caller's.
extern "C" void TaskProbe_SetStackBase(void);
asm(TP_FUNC("TaskProbe_SetStackBase")
    TP_BASE
        "mov x9, sp\n\t"
        "sub x12, x9, x10\n\t"
        "lsr x12, x12, #32\n\t"
        "cbnz x12, 1f\n\t"
        "sub x9, x9, #" TP_STR(TP_STACKSIZE) "\n\t"
        "and x9, x9, #~15\n\t"
        "str w9, [x11, #" TP_STR(TP_TOP) "]\n\t"
        "ret\n"
        "1:\n\t"
        "mov x0, sp\n\t"
        "b TaskProbe_StackOutsideWindow"
    "\n" TP_END("TaskProbe_SetStackBase"));

// fn() on the stack whose top is `top`; the caller's sp kept in the frame.
extern "C" void TaskProbe_RunOnStack(void (*)(), void*);
asm(TP_FUNC("TaskProbe_RunOnStack")
    "mov x9, sp\n\t"
        "mov sp, x1\n\t"
        "stp x9, x30, [sp, #-16]!\n\t"
        "blr x0\n\t"
        "ldp x9, x30, [sp], #16\n\t"
        "mov sp, x9\n\t"
        "ret"
    "\n" TP_END("TaskProbe_RunOnStack"));

namespace {

unsigned char* Words() { return reinterpret_cast<unsigned char*>(TaskProbe_Window + 0x66C000); }
std::uint16_t& State(unsigned k) { return *reinterpret_cast<std::uint16_t*>(Words() + TP_RECS + k * kRecordSize); }
std::uint32_t& SavedSp(unsigned k) { return *reinterpret_cast<std::uint32_t*>(Words() + TP_RECS + k * kRecordSize + 4); }
std::uint32_t& StackTop() { return *reinterpret_cast<std::uint32_t*>(Words() + TP_TOP); }
std::uint64_t Place(std::uint32_t w) { return TaskProbe_Window + w; }
std::uint32_t SliceTop(unsigned slot) { return StackTop() - slot * kStackSize; }

// Task_Create's shape: state 2, the first sp kFirstFrame below the slot's
// top, the set zeroed (x29 = 0), the entry in the x30 slot.
void Create(unsigned slot, void (*entry)()) {
    std::memset(Words() + TP_RECS + slot * kRecordSize, 0, kRecordSize);
    State(slot) = 2;
    const std::uint32_t sp = SliceTop(slot) - kFirstFrame;
    SavedSp(slot) = sp;
    std::memset(reinterpret_cast<void*>(Place(sp)), 0, kFirstFrame);
    const std::uint64_t e = reinterpret_cast<std::uintptr_t>(entry);
    std::memcpy(reinterpret_cast<void*>(Place(sp + kEntrySlot)), &e, 8);
}

unsigned g_fails;
void Check(bool ok, const char* what) {
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_fails;
}

// --- 1. registers across a yield --------------------------------------------

volatile double g_sink_d;
volatile long long g_sink_i;
double g_task_d;
long long g_task_i;
unsigned g_yields;

__attribute__((noinline)) double Work(unsigned n, bool yield) {
    double a = 1.0, b = 0.5, c = 0.25, d = 0.125, e = 1.5, f = 2.5, g = 3.5, h = 0.75;
    long long i1 = 7, i2 = 11, i3 = 13, i4 = 17, i5 = 19, i6 = 23;
    for (unsigned k = 1; k <= n; ++k) {
        a = a * 1.0001 + b;
        b = b * 0.999 + c;
        c = c + d * 0.5;
        d = d * 1.01 + e * 0.001;
        e = e - f * 0.0001;
        f = f + a * 0.00001;
        g = g * 0.9999 + h;
        h = h + g * 0.0001;
        i1 = i1 * 3 + i2;
        i2 = i2 * 5 + i3;
        i3 = i3 * 7 + i4;
        i4 = i4 * 11 + static_cast<long long>(k);
        i5 = i5 ^ (i1 >> 3);
        i6 = i6 + i5 * 13;
        if (yield) {
            ++g_yields;
            TaskProbe_Yield();
        }
        g_sink_d = a;
        g_sink_i = i1;
    }
    g_task_i = i1 + i2 + i3 + i4 + i5 + i6;
    return a + b + c + d + e + f + g + h;
}

}  // namespace
extern "C" {
__attribute__((visibility("hidden"))) std::uint64_t TaskProbe_EntrySp, TaskProbe_EntryFp, TaskProbe_EntryLr, TaskProbe_RestartSp;
}
namespace {
extern "C" void TaskProbe_ABody();
void TaskABody() {
    g_task_d = Work(50, true);
    TaskProbe_Exit();
}
extern "C" void TaskProbe_ABody() { TaskABody(); }
// The entry, in asm, so that sp, x29 and x30 are read before any prologue.
extern "C" void TaskProbe_AEntry();
asm(TP_FUNC("TaskProbe_AEntry")
    "mov x9, sp\n\t"
        "adrp x10, TaskProbe_EntrySp\n\t"
        "str x9, [x10, :lo12:TaskProbe_EntrySp]\n\t"
        "adrp x10, TaskProbe_EntryFp\n\t"
        "str x29, [x10, :lo12:TaskProbe_EntryFp]\n\t"
        "adrp x10, TaskProbe_EntryLr\n\t"
        "str x30, [x10, :lo12:TaskProbe_EntryLr]\n\t"
        "b TaskProbe_ABody"
    "\n" TP_END("TaskProbe_AEntry"));

void TaskB() {
    for (unsigned k = 0; k < 60; ++k) {
        asm volatile(
            "mov x19, #-1\n\t" "mov x20, #-2\n\t" "mov x21, #-3\n\t" "mov x22, #-4\n\t"
            "mov x23, #-5\n\t" "mov x24, #-6\n\t" "mov x25, #-7\n\t" "mov x26, #-8\n\t"
            "mov x27, #-9\n\t" "mov x28, #-10\n\t"
            "movi v8.2d, #0xffffffffffffffff\n\t"
            "mov v9.16b, v8.16b\n\t" "mov v10.16b, v8.16b\n\t" "mov v11.16b, v8.16b\n\t"
            "mov v12.16b, v8.16b\n\t" "mov v13.16b, v8.16b\n\t" "mov v14.16b, v8.16b\n\t"
            "mov v15.16b, v8.16b\n\t"
            :
            :
            : "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27", "x28", "v8", "v9", "v10", "v11",
              "v12", "v13", "v14", "v15", "memory");
        TaskProbe_Yield();
    }
    TaskProbe_Exit();
}

// --- 3. sleep, restart -----------------------------------------------------------

unsigned g_walk, g_woke_at, g_restarted_at;
void TaskSleeper() {
    TaskProbe_Sleep(3);
    g_woke_at = g_walk;
    TaskProbe_Exit();
}
extern "C" void TaskProbe_AfterRestart() {
    g_restarted_at = g_walk;
    TaskProbe_Exit();
}
extern "C" void TaskProbe_AfterRestartEntry();
asm(TP_FUNC("TaskProbe_AfterRestartEntry")
    "mov x9, sp\n\t"
        "adrp x10, TaskProbe_RestartSp\n\t"
        "str x9, [x10, :lo12:TaskProbe_RestartSp]\n\t"
        "b TaskProbe_AfterRestart"
    "\n" TP_END("TaskProbe_AfterRestartEntry"));
void TaskRestarter() {
    TaskProbe_Restart(reinterpret_cast<void*>(&TaskProbe_AfterRestartEntry));
}

// --- 4. a fault on a slice --------------------------------------------------------

std::uint64_t g_recover;
volatile unsigned g_sig_hits;
std::uint64_t g_sig_sp, g_sig_pc, g_sig_addr, g_sig_local;

void OnSegv(int, siginfo_t* si, void* ctx) {
    volatile int local = 0;
    auto* uc = static_cast<ucontext_t*>(ctx);
    ++g_sig_hits;
    g_sig_sp = uc->uc_mcontext.sp;
    g_sig_pc = uc->uc_mcontext.pc;
    g_sig_addr = reinterpret_cast<std::uintptr_t>(si->si_addr);
    g_sig_local = reinterpret_cast<std::uintptr_t>(&local);
    uc->uc_mcontext.pc = g_recover;
}

std::uint64_t g_fault_pc;
void TaskFault() {
    asm volatile(
        "adr x9, 1f\n\t"
        "str x9, %0\n\t"
        "adr x9, 2f\n\t"
        "str x9, %1\n\t"
        "mov x9, #0\n"
        "2:\n\t"
        "ldr w9, [x9]\n"   // reads address 0: the fault
        "1:\n\t"
        : "=m"(g_recover), "=m"(g_fault_pc)
        :
        : "x9", "memory");
    TaskProbe_Exit();
}

// --- 5. FPCR ------------------------------------------------------------------------

std::uint64_t Fpcr() {
    std::uint64_t v;
    asm volatile("mrs %0, fpcr" : "=r"(v));
    return v;
}
void SetFpcr(std::uint64_t v) { asm volatile("msr fpcr, %0" : : "r"(v)); }
std::uint64_t g_fpcr_seen_by_b;
void TaskRounder() {
    SetFpcr(Fpcr() | (3ull << 22));   // RMode = round toward zero
    TaskProbe_Yield();
    SetFpcr(Fpcr() & ~(3ull << 22));
    TaskProbe_Exit();
}
void TaskWatcher() {
    g_fpcr_seen_by_b = Fpcr();
    TaskProbe_Exit();
}

// --- 6. the cost ------------------------------------------------------------------------

constexpr unsigned kSpins = 2000000;
void TaskSpinner() {
    for (unsigned k = 0; k < kSpins; ++k) TaskProbe_Yield();
    TaskProbe_Exit();
}
double Now() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

void Clear() { std::memset(Words() + TP_RECS, 0, kTasks * kRecordSize); }

// The whole run, on the placed stack in the window.
void Run() {
    TaskProbe_SetStackBase();
    std::uint64_t here;
    asm volatile("mov %0, sp" : "=r"(here));
    std::printf("the placed stack: sp 0x%llX (window + 0x%llX); Task_StackTop 0x%X\n", (unsigned long long)here,
                (unsigned long long)(here - TaskProbe_Window), StackTop());

    // 1, 2
    Clear();
    Create(0, &TaskProbe_AEntry);
    Create(1, &TaskB);
    unsigned walks = 0;
    while (State(0) || State(1)) {
        TaskProbe_RunAll();
        ++walks;
    }
    const double straight_d = Work(50, false);
    const long long straight_i = g_task_i;
    std::printf("1. registers across 50 yields (%u walks), task B scribbling x19..x28 and v8..v15:\n", walks);
    char buf[200];
    std::snprintf(buf, sizeof buf, "doubles preserved (%.17g vs %.17g)", g_task_d, straight_d);
    Check(g_task_d == straight_d, buf);
    std::snprintf(buf, sizeof buf, "integers preserved (%lld vs %lld)", g_task_i, straight_i);
    Check(g_task_i == straight_i, buf);
    std::printf("2. the entry frame (kFirstFrame %u, kEntrySlot %u):\n", kFirstFrame, kEntrySlot);
    std::snprintf(buf, sizeof buf, "sp at the entry = slice 0's top 0x%llX (got 0x%llX)",
                  (unsigned long long)Place(SliceTop(0)), (unsigned long long)TaskProbe_EntrySp);
    Check(TaskProbe_EntrySp == Place(SliceTop(0)), buf);
    std::snprintf(buf, sizeof buf, "sp mod 16 = %llu at the entry", (unsigned long long)(TaskProbe_EntrySp % 16));
    Check(TaskProbe_EntrySp % 16 == 0, buf);
    Check(TaskProbe_EntryFp == 0, "x29 = 0 at the entry (the frame chain ends)");
    std::snprintf(buf, sizeof buf, "x30 at the entry = the entry itself (0x%llX): a body that returns runs again",
                  (unsigned long long)TaskProbe_EntryLr);
    Check(TaskProbe_EntryLr == reinterpret_cast<std::uintptr_t>(&TaskProbe_AEntry), buf);

    // 3
    Clear();
    Create(0, &TaskSleeper);
    Create(2, &TaskRestarter);
    for (g_walk = 1; g_walk <= 8 && (State(0) || State(2)); ++g_walk) TaskProbe_RunAll();
    std::printf("3. sleep, restart, exit:\n");
    std::snprintf(buf, sizeof buf, "Task_Sleep(3) at walk 1 runs again at walk 4 (got %u)", g_woke_at);
    Check(g_woke_at == 4, buf);
    std::snprintf(buf, sizeof buf, "Task_Restart at walk 1 enters the new entry at walk 2 (got %u)", g_restarted_at);
    Check(g_restarted_at == 2, buf);
    std::snprintf(buf, sizeof buf, "the restarted entry's sp = slice 2's top (0x%llX)", (unsigned long long)TaskProbe_RestartSp);
    Check(TaskProbe_RestartSp == Place(SliceTop(2)), buf);
    Check(State(0) == 0 && State(2) == 0, "both records free after Task_Exit");

    // 4
    struct sigaction sa {};
    sa.sa_sigaction = &OnSegv;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, nullptr);
    Clear();
    Create(3, &TaskFault);
    while (State(3)) TaskProbe_RunAll();
    const std::uint64_t lo3 = Place(SliceTop(3) - kStackSize), hi3 = Place(SliceTop(3));
    std::printf("4. a SIGSEGV with sp on slice 3 (0x%llX..0x%llX):\n", (unsigned long long)lo3, (unsigned long long)hi3);
    Check(g_sig_hits == 1, "the handler is reached once, the task continues and exits");
    std::snprintf(buf, sizeof buf, "mcontext pc = the faulting load (0x%llX), fault address 0x%llX",
                  (unsigned long long)g_sig_pc, (unsigned long long)g_sig_addr);
    Check(g_sig_pc == g_fault_pc && g_sig_addr == 0, buf);
    std::snprintf(buf, sizeof buf, "mcontext sp 0x%llX lies on the slice", (unsigned long long)g_sig_sp);
    Check(g_sig_sp > lo3 && g_sig_sp <= hi3, buf);   // sp may be the top itself: a leaf pushes nothing
    std::snprintf(buf, sizeof buf, "the handler ran on the slice too: its local 0x%llX, %llu bytes below the fault's sp",
                  (unsigned long long)g_sig_local, (unsigned long long)(g_sig_sp - g_sig_local));
    Check(g_sig_local >= lo3 && g_sig_local < g_sig_sp, buf);
    // the same with an alternate signal stack
    stack_t ss {};
    ss.ss_size = 64 * 1024;
    ss.ss_sp = std::malloc(ss.ss_size);
    sigaltstack(&ss, nullptr);
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGSEGV, &sa, nullptr);
    g_sig_hits = 0;
    Clear();
    Create(3, &TaskFault);
    while (State(3)) TaskProbe_RunAll();
    const std::uint64_t alo = reinterpret_cast<std::uintptr_t>(ss.ss_sp), ahi = alo + ss.ss_size;
    std::snprintf(buf, sizeof buf, "with SA_ONSTACK: reached once, mcontext sp on the slice, the handler on the alternate stack (%llu bytes used)",
                  (unsigned long long)(ahi - g_sig_local));
    Check(g_sig_hits == 1 && g_sig_sp > lo3 && g_sig_sp <= hi3 && g_sig_local >= alo && g_sig_local < ahi, buf);
    signal(SIGSEGV, SIG_DFL);

    // 5
    const std::uint64_t fpcr0 = Fpcr();
    Clear();
    Create(0, &TaskRounder);
    Create(1, &TaskWatcher);
    TaskProbe_RunAll();
    const std::uint64_t fpcr_sched = Fpcr();
    while (State(0) || State(1)) TaskProbe_RunAll();
    std::printf("5. FPCR across a switch (before 0x%llX):\n", (unsigned long long)fpcr0);
    std::snprintf(buf, sizeof buf, "a task's RMode change crosses its yield: task 1 saw 0x%llX, the scheduler 0x%llX",
                  (unsigned long long)g_fpcr_seen_by_b, (unsigned long long)fpcr_sched);
    Check(((g_fpcr_seen_by_b >> 22) & 3) == 3 && ((fpcr_sched >> 22) & 3) == 3, buf);
    std::snprintf(buf, sizeof buf, "restored by the task itself: 0x%llX after", (unsigned long long)Fpcr());
    Check(Fpcr() == fpcr0, buf);

    // 6
    Clear();
    Create(0, &TaskSpinner);
    const double t0 = Now();
    unsigned n = 0;
    while (State(0)) {
        TaskProbe_RunAll();
        ++n;
    }
    const double t1 = Now();
    std::printf("6. %u walks of one task that yields: %.1f ns a walk (RunAll, enter, yield, landing, the other three records)\n",
                n, (t1 - t0) * 1e9 / n);
}

}  // namespace

int main() {
    // A 4 GB window on a 4 GB boundary: 8 GB reserved, the aligned middle kept.
    const std::uint64_t four = 1ull << 32;
    void* r = mmap(nullptr, 2 * four, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (r == MAP_FAILED) {
        std::printf("mmap of 8 GB failed\n");
        return 2;
    }
    const std::uint64_t raw = reinterpret_cast<std::uintptr_t>(r);
    const std::uint64_t win = (raw + four - 1) & ~(four - 1);
    if (win > raw) munmap(r, win - raw);
    munmap(reinterpret_cast<void*>(win + four), raw + 2 * four - (win + four));
    TaskProbe_Window = win;
    // the words' page, and a 1 MB placed stack at window + 0x1000000
    mprotect(reinterpret_cast<void*>(win + 0x66C000), 0x1000, PROT_READ | PROT_WRITE);
    mprotect(reinterpret_cast<void*>(win + 0x1000000), 0x100000, PROT_READ | PROT_WRITE);
    std::printf("taskstack_probe, aarch64 Linux: the window at 0x%llX\n", (unsigned long long)win);
    TaskProbe_RunOnStack(&Run, reinterpret_cast<void*>(win + 0x1100000));
    std::printf("result: %s (%u failed)\n", g_fails ? "FAIL" : "ok", g_fails);
    return g_fails ? 1 : 0;
}

#else
#error "taskstack_probe: an arm for x86-64 Windows and one for aarch64 Linux"
#endif
