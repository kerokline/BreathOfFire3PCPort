// The task switch's contract, run with no game: the tree's own switch header
// (src/game/task_switch.h and the header it selects for this processor, the
// six entries Task_RunAll, Task_BackToScheduler, Task_SetStackBase,
// Task_Sleep, Task_Restart, Task_Exit) on a based window of the probe's own,
// so that a new processor's switch runs here before the game links it (the
// ARM64 Linux round, A1-t: docs/arm64-linux-round.md 1.3 row 1). Layout
// constants only; no game data. Not a player file.
//
// The window is the based image's (docs/based-image-design.md 2, 6): 4 GB of
// address space on a 4 GB boundary, no access, with the records' page and the
// placed stack made read-write inside it at the words the game uses - the
// stack at 0x60000..0x160000 (exe_host_posix.cpp kStackLo, kStackHi), the
// image moved to 0xA00000 (the moved-base build's ImageBase), so that
// Bof3_ImageAt (window + ImageBase - 0x400000) and Bof3_Window differ and a
// header that took one for the other fails. Everything after the first case
// runs on the placed stack, as the engine does.
//
// The cases, each a counted line:
//   window   Task_SetStackBase on the native stack, outside the window: the
//            header's check stops it with its Fatal (caught here)
//   top      Task_SetStackBase on the placed stack, unarmed and armed: Task_StackTop =
//            (the arrival sp - kStackSize) rounded down to 16, and the armed path
//            calls the stack watch with the arrival sp
//   set      two tasks load every register of the ABI's callee-saved set with a
//            pattern of their own, sleep through Task_Sleep three times, and read
//            the set back: equal to the bit, while the other task scribbles it
//   locals   compiled code with live doubles and integers in callee-saved registers
//            across 50 sleeps, against the same code run straight
//   entry    a fresh task's sp at its entry: where the first frame puts it, the
//            ABI's alignment (x86-64: 8 mod 16 with the 32-byte home space inside the
//            slice; aarch64: 16-aligned, the slice's top)
//   sleep    a Task_Sleep(3) is entered again on the third walk after it, and the
//            record is runnable (state 2) again
//   restart  Task_Restart: state 2, the fresh first frame's word and entry, the
//            frame-mark byte zeroed, the new entry run on the next walk
//   exit     Task_Exit: the record's +0..+0x17 zeroed, +0x18..+0x1F kept
//   words    after a walk: Task_CurrentOffset 0x60 (the last record), and
//            Task_SchedulerEsp a word of the placed stack below the caller's sp
//   fenv     contract point 5: the rounding mode is the thread's, not the task's
//            (task 1 sees task 0's, the scheduler's caller sees task 1's, task 0
//            resumes under it) - the switch saves none
//   fault    a fault taken on a task's slice reaches the handler (POSIX: SIGSEGV,
//            handled on the slice; Windows: the vectored handler), and the task
//            goes on to exit
// The last line says how many failed; the program ends 0 when none did.
//
// Built from the repo's root (the header comes from src/), each at -O0 and -O2:
//   Windows, x86-64 (llvm-mingw):
//     x86_64-w64-mingw32-clang++ -std=c++20 -O2 -DBOF3X_BASED=1 -ffp-contract=off -fsigned-char -I src \
//         -o taskstack_probe.exe tools/probes/taskstack_probe.cpp
//   Linux, x86-64 (the game's __cdecl there, cmake/linux_target.cmake):
//     clang++ -std=c++20 -O2 -DBOF3X_BASED=1 '-D__cdecl=__attribute__((ms_abi))' -ffp-contract=off -fsigned-char \
//         -I src -o taskstack_probe tools/probes/taskstack_probe.cpp
//   Linux, aarch64 (clang: GCC has no naked functions on aarch64):
//     clang++ -std=c++20 -O2 -DBOF3X_BASED=1 -D__cdecl= -ffp-contract=off -fsigned-char \
//         -I src -o taskstack_probe tools/probes/taskstack_probe.cpp
//
// Before the based image this file was the 64-bit round's narrow probe (XA2,
// 2026-11-01: a model of the x86-64 switch below 4 GB, the TIB and the
// fixed-base and ASLR arenas, docs/x64-build-design.md 7.2 and 14). That
// probe is `git show 0cd5c5d4:tools/probes/taskstack_probe.cpp`; its results
// stand in that doc.
#if defined(_WIN32)
#include <windows.h>
#else
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

#include <cfenv>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/image_base.h"
#define BOF3_TASK_SWITCH_FUNCTIONS   // this file runs the six switch entries (game/task_switch.h)
#include "game/task_sched_callees.h"   // the records' layout; includes game/task_switch.h

// ---- what the header takes from the game ------------------------------------------------------

namespace bof3 {
namespace image {
std::uintptr_t g_window = 0;    // Bof3_Window (common/image_base.h)
std::uintptr_t g_imageAt = 0;   // Bof3_ImageAt
}  // namespace image
}  // namespace bof3

extern "C" {
unsigned char Task_FrameDepth[task_sched::kTasks * 0x20] = {};   // hook/task_yield.h's, by a record's offset
volatile unsigned char StackWatch_Armed = 0;                     // hook/stackwatch.h's
}

namespace {

// The words, as symbols.toml has them (the headers' constants).
constexpr std::uint32_t kRecordsVa = 0x66C7D0, kCurrentVa = 0x66C850, kSchedVa = 0x66C854, kStackTopVa = 0x66C858;
constexpr std::uint32_t kImageBase = 0xA00000;   // a moved image: Bof3_ImageAt = window + 0x600000
constexpr std::uint32_t kStackLo = 0x60000, kStackHi = 0x160000;
constexpr std::uint64_t kFourGb = 0x100000000ull;
constexpr std::uint32_t kPage = 0x1000;

std::uintptr_t g_base = 0;
unsigned g_failed = 0, g_counted = 0;

unsigned char* Place(std::uint32_t word) { return reinterpret_cast<unsigned char*>(g_base + word); }
unsigned char* Image(std::uint32_t va) { return reinterpret_cast<unsigned char*>(bof3::image::g_imageAt + va); }
std::uint32_t Word(const void* p) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p) - g_base); }

std::uint16_t U16(const unsigned char* p) {
    std::uint16_t v;
    std::memcpy(&v, p, sizeof v);
    return v;
}
std::uint32_t U32(const unsigned char* p) {
    std::uint32_t v;
    std::memcpy(&v, p, sizeof v);
    return v;
}
unsigned char* Rec(unsigned k) { return Image(kRecordsVa + k * task_sched::kRecordSize); }
std::uint16_t State(unsigned k) { return U16(Rec(k) + task_sched::kState); }
std::uint32_t SavedSp(unsigned k) { return U32(Rec(k) + task_sched::kSavedEsp); }
std::uint32_t StackTop() { return U32(Image(kStackTopVa)); }

void Line(bool ok, const char* fmt, ...) {
    ++g_counted;
    if (!ok) ++g_failed;
    std::printf("%s  ", ok ? "ok  " : "FAIL");
    va_list ap;
    va_start(ap, fmt);
    std::vprintf(fmt, ap);
    va_end(ap);
    std::printf("\n");
    std::fflush(stdout);
}

// ---- the window ---------------------------------------------------------------------------------

bool Reserve() {
#if defined(_WIN32)
    for (int tries = 0; tries < 8 && !g_base; ++tries) {
        void* p = VirtualAlloc(nullptr, 2 * kFourGb, MEM_RESERVE, PAGE_NOACCESS);
        if (!p) return false;
        const std::uintptr_t aligned = (reinterpret_cast<std::uintptr_t>(p) + kFourGb - 1) & ~(kFourGb - 1);
        VirtualFree(p, 0, MEM_RELEASE);
        if (VirtualAlloc(reinterpret_cast<void*>(aligned), kFourGb, MEM_RESERVE, PAGE_NOACCESS)) g_base = aligned;
    }
    return g_base != 0;
#else
    void* p = mmap(nullptr, 2 * kFourGb, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) return false;
    const std::uintptr_t lo = reinterpret_cast<std::uintptr_t>(p);
    const std::uintptr_t aligned = (lo + kFourGb - 1) & ~(kFourGb - 1);
    if (aligned > lo) munmap(p, aligned - lo);
    if (aligned + kFourGb < lo + 2 * kFourGb) munmap(reinterpret_cast<void*>(aligned + kFourGb), lo + 2 * kFourGb - aligned - kFourGb);
    g_base = aligned;
    return true;
#endif
}

bool Commit(std::uint32_t word, std::uint32_t bytes) {
#if defined(_WIN32)
    return VirtualAlloc(Place(word), bytes, MEM_COMMIT, PAGE_READWRITE) != nullptr;
#else
    return mprotect(Place(word), bytes, PROT_READ | PROT_WRITE) == 0;
#endif
}

// ---- the Fatal the header calls, caught where a case expects it ---------------------------------

#if defined(_WIN32)
void* g_fatal_jump[5];
#define PROBE_SETJMP() __builtin_setjmp(g_fatal_jump)
#define PROBE_LONGJMP() __builtin_longjmp(g_fatal_jump, 1)
#else
sigjmp_buf g_fatal_jump;
#define PROBE_SETJMP() sigsetjmp(g_fatal_jump, 0)
#define PROBE_LONGJMP() siglongjmp(g_fatal_jump, 1)
#endif
volatile bool g_expect_fatal = false;
char g_fatal_text[1024];

}  // namespace

namespace bof3 {
[[noreturn]] void Fatal(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(g_fatal_text, sizeof g_fatal_text, fmt, ap);
    va_end(ap);
    if (g_expect_fatal) {
        g_expect_fatal = false;
        PROBE_LONGJMP();
    }
    std::printf("FATAL (not expected): %s\nresult: stopped\n", g_fatal_text);
    std::fflush(stdout);
    std::_Exit(2);
}
}  // namespace bof3

namespace {
std::uintptr_t g_watch_arrival = 0;
unsigned g_watch_calls = 0;
}  // namespace

extern "C" void __cdecl StackWatch_AtSetStackBase(std::uintptr_t arrival) {
    g_watch_arrival = arrival;
    ++g_watch_calls;
}

// ---- the processor's own pieces: the stack switch, the set's witness, the entry's sp -------------
//
// The set the ABI keeps across a call, as the switch header saves it:
//   x86-64 (Win64): rbx rbp rsi rdi r12..r15, xmm6..xmm15 - 8 words and 10 x 16 bytes
//   aarch64 (AAPCS64): x19..x28, x29, and d8..d15 (the low 64 bits of v8..v15)
// A witness loads its pattern into the whole set, calls Task_Sleep(1) and stores the set
// back; the in and out pointers are read from these globals before the pattern goes in.
#if defined(__x86_64__)
constexpr unsigned kSetWords = 8 + 20;
#elif defined(__aarch64__)
constexpr unsigned kSetWords = 11 + 8;
#else
#error "taskstack_probe: written for x86-64 and aarch64"
#endif

// Named by the asm below: C names at file scope, hidden where the object format has it.
#if defined(_WIN32)
#define PROBE_HIDDEN
#else
#define PROBE_HIDDEN __attribute__((visibility("hidden")))
#endif
extern "C" {
PROBE_HIDDEN std::uint64_t* g_wit_in = nullptr;
PROBE_HIDDEN std::uint64_t* g_wit_out = nullptr;
PROBE_HIDDEN std::uintptr_t g_wit_sp = 0;   // x86-64: the sp the witness puts back
PROBE_HIDDEN std::uintptr_t g_entry_sp = 0;
PROBE_HIDDEN std::uintptr_t g_restart_sp = 0;
#if defined(_WIN32)
PROBE_HIDDEN std::uintptr_t g_recover = 0;   // the fault case's way on
#endif
}

namespace {

void Witness(std::uint64_t* in, std::uint64_t* out) {
    g_wit_in = in;
    g_wit_out = out;
#if defined(__x86_64__)
    // Past the System V red zone, rbp kept, the sp kept in a global and the out pointer on the
    // stack (every register of the set holds the pattern across the call); the call with
    // rsp 16-aligned and 32 bytes of home space, frames in ecx (Task_Sleep is naked and reads
    // cx under either ABI).
    asm volatile(
        "subq $128, %%rsp\n\t"
        "pushq %%rbp\n\t"
        "pushq " BOF3_SYM(g_wit_out) "(%%rip)\n\t"
        "movq %%rsp, " BOF3_SYM(g_wit_sp) "(%%rip)\n\t"
        "andq $-16, %%rsp\n\t"
        "pushq " BOF3_SYM(g_wit_sp) "(%%rip)\n\t"
        "pushq " BOF3_SYM(g_wit_sp) "(%%rip)\n\t"   // rsp 16-aligned; 0(%%rsp) the sp to put back
        "movq " BOF3_SYM(g_wit_in) "(%%rip), %%rax\n\t"
        "movq 0(%%rax), %%rbx\n\t"
        "movq 8(%%rax), %%rbp\n\t"
        "movq 16(%%rax), %%rsi\n\t"
        "movq 24(%%rax), %%rdi\n\t"
        "movq 32(%%rax), %%r12\n\t"
        "movq 40(%%rax), %%r13\n\t"
        "movq 48(%%rax), %%r14\n\t"
        "movq 56(%%rax), %%r15\n\t"
        "movups 64(%%rax), %%xmm6\n\t"
        "movups 80(%%rax), %%xmm7\n\t"
        "movups 96(%%rax), %%xmm8\n\t"
        "movups 112(%%rax), %%xmm9\n\t"
        "movups 128(%%rax), %%xmm10\n\t"
        "movups 144(%%rax), %%xmm11\n\t"
        "movups 160(%%rax), %%xmm12\n\t"
        "movups 176(%%rax), %%xmm13\n\t"
        "movups 192(%%rax), %%xmm14\n\t"
        "movups 208(%%rax), %%xmm15\n\t"
        "subq $32, %%rsp\n\t"
        "movl $1, %%ecx\n\t"
        "call " BOF3_SYM(Task_Sleep) "\n\t"
        "addq $32, %%rsp\n\t"
        "movq 0(%%rsp), %%rax\n\t"                  // the kept sp
        "movq 0(%%rax), %%rax\n\t"                  // the out pointer on it
        "movq %%rbx, 0(%%rax)\n\t"
        "movq %%rbp, 8(%%rax)\n\t"
        "movq %%rsi, 16(%%rax)\n\t"
        "movq %%rdi, 24(%%rax)\n\t"
        "movq %%r12, 32(%%rax)\n\t"
        "movq %%r13, 40(%%rax)\n\t"
        "movq %%r14, 48(%%rax)\n\t"
        "movq %%r15, 56(%%rax)\n\t"
        "movups %%xmm6, 64(%%rax)\n\t"
        "movups %%xmm7, 80(%%rax)\n\t"
        "movups %%xmm8, 96(%%rax)\n\t"
        "movups %%xmm9, 112(%%rax)\n\t"
        "movups %%xmm10, 128(%%rax)\n\t"
        "movups %%xmm11, 144(%%rax)\n\t"
        "movups %%xmm12, 160(%%rax)\n\t"
        "movups %%xmm13, 176(%%rax)\n\t"
        "movups %%xmm14, 192(%%rax)\n\t"
        "movups %%xmm15, 208(%%rax)\n\t"
        "movq 0(%%rsp), %%rsp\n\t"
        "addq $8, %%rsp\n\t"                        // the out pointer
        "popq %%rbp\n\t"
        "addq $128, %%rsp\n\t"
        :
        :
        : "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15", "xmm0", "xmm1",
          "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14",
          "xmm15", "memory", "cc");
#elif defined(__aarch64__)
    // x29 and the out pointer kept on the stack (16 bytes, sp stays aligned); x30 is a clobber.
    asm volatile(
        "adrp x9, " BOF3_SYM(g_wit_out) "\n\t"
        "ldr x9, [x9, :lo12:" BOF3_SYM(g_wit_out) "]\n\t"
        "stp x29, x9, [sp, #-16]!\n\t"
        "adrp x9, " BOF3_SYM(g_wit_in) "\n\t"
        "ldr x9, [x9, :lo12:" BOF3_SYM(g_wit_in) "]\n\t"
        "ldp x19, x20, [x9, #0]\n\t"
        "ldp x21, x22, [x9, #16]\n\t"
        "ldp x23, x24, [x9, #32]\n\t"
        "ldp x25, x26, [x9, #48]\n\t"
        "ldp x27, x28, [x9, #64]\n\t"
        "ldr x29, [x9, #80]\n\t"
        "ldp d8, d9, [x9, #88]\n\t"
        "ldp d10, d11, [x9, #104]\n\t"
        "ldp d12, d13, [x9, #120]\n\t"
        "ldp d14, d15, [x9, #136]\n\t"
        "mov w0, #1\n\t"
        "bl " BOF3_SYM(Task_Sleep) "\n\t"
        "ldr x9, [sp, #8]\n\t"                      // the out pointer
        "stp x19, x20, [x9, #0]\n\t"
        "stp x21, x22, [x9, #16]\n\t"
        "stp x23, x24, [x9, #32]\n\t"
        "stp x25, x26, [x9, #48]\n\t"
        "stp x27, x28, [x9, #64]\n\t"
        "str x29, [x9, #80]\n\t"
        "stp d8, d9, [x9, #88]\n\t"
        "stp d10, d11, [x9, #104]\n\t"
        "stp d12, d13, [x9, #120]\n\t"
        "stp d14, d15, [x9, #136]\n\t"
        "ldr x29, [sp], #16\n\t"
        :
        :
        : "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16",
          "x17", "x18", "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27", "x28", "x30", "v0", "v1", "v2",
          "v3", "v4", "v5", "v6", "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18",
          "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31", "memory", "cc");
#endif
}

// Calls fn() with the stack pointer at `sp` (16-aligned), and comes back.
void RunOnStack(std::uintptr_t sp, void (*fn)()) {
#if defined(__x86_64__)
    asm volatile("movq %%rsp, %%rbx\n\t"
                 "movq %[sp], %%rsp\n\t"
                 "subq $32, %%rsp\n\t"   // Win64's home space; harmless under System V
                 "call *%[fn]\n\t"
                 "movq %%rbx, %%rsp\n\t"
                 :
                 : [sp] "r"(sp), [fn] "r"(fn)
                 : "rbx", "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3",
                   "xmm4", "xmm5", "memory", "cc");
#elif defined(__aarch64__)
    asm volatile("mov x19, sp\n\t"
                 "mov sp, %[sp]\n\t"
                 "blr %[fn]\n\t"
                 "mov sp, x19\n\t"
                 :
                 : [sp] "r"(sp), [fn] "r"(fn)
                 : "x19", "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14",
                   "x15", "x16", "x17", "x18", "x30", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16", "v17", "v18",
                   "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31", "memory",
                   "cc");
#endif
}

}  // namespace

// A fresh task's first instruction: its sp into a global, then the body (a tail jump, so the
// body runs as if called from the entry's frame).
extern "C" void EntryBody();
extern "C" void RestartBody();
#if defined(__x86_64__)
#define PROBE_ENTRY(name, sink, body)                                                                            \
    extern "C" __attribute__((naked)) void name() {                                                              \
        asm("movq %%rsp, " BOF3_SYM(sink) "(%%rip)\n\t"                                                          \
            "jmp " BOF3_SYM(body) : :);                                                                          \
    }
#elif defined(__aarch64__)
#define PROBE_ENTRY(name, sink, body)                                                                            \
    extern "C" __attribute__((naked)) void name() {                                                              \
        asm("mov x9, sp\n\t"                                                                                     \
            "adrp x10, " BOF3_SYM(sink) "\n\t"                                                                   \
            "str x9, [x10, :lo12:" BOF3_SYM(sink) "]\n\t"                                                        \
            "b " BOF3_SYM(body) : :);                                                                            \
    }
#endif
PROBE_ENTRY(EntryProbe, g_entry_sp, EntryBody)
PROBE_ENTRY(RestartProbe, g_restart_sp, RestartBody)

namespace {

// Task_Create's shape (src/game/core/task.cpp): state 2, the saved sp kFirstFrame below the
// slot's top (32-bit arithmetic), the entry at kEntrySlot above it at a pointer's width.
void Create(unsigned k, void (*entry)()) {
    using namespace task_sched;
    unsigned char* r = Rec(k);
    const std::uint16_t two = kRunnable;
    std::memcpy(r + kState, &two, sizeof two);
    const std::uint32_t sp = StackTop() - k * kStackSize - kFirstFrame;
    std::memcpy(r + kSavedEsp, &sp, sizeof sp);
    std::memset(Place(sp), 0, kFirstFrame);
    const auto e = reinterpret_cast<std::uintptr_t>(entry);
    std::memcpy(Place(sp + kEntrySlot), &e, sizeof e);
}

void ClearRecords() {
    std::memset(Image(kRecordsVa), 0, task_sched::kTasks * task_sched::kRecordSize);
}

unsigned g_walk = 0;

// Walks until every record is free; false when `limit` walks were not enough.
bool RunUntilFree(unsigned limit) {
    for (unsigned n = 0; n < limit; ++n) {
        bool any = false;
        for (unsigned k = 0; k < task_sched::kTasks; ++k) any = any || State(k) != 0;
        if (!any) return true;
        Task_RunAll();
        ++g_walk;
    }
    return false;
}

// -- set ----------------------------------------------------------------------------------------

std::uint64_t g_in[2][kSetWords], g_out[2][3][kSetWords];

template <unsigned K>
void WitnessTask() {
    for (unsigned i = 0; i < 3; ++i) Witness(g_in[K], g_out[K][i]);
    Task_Exit();
}

// -- locals -------------------------------------------------------------------------------------

volatile double g_sink_d;
volatile long long g_sink_i;
double g_task_d;
long long g_task_i;

__attribute__((noinline)) double Work(unsigned n, bool yield) {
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
        if (yield) Task_Sleep(1);
        g_sink_d = a;
        g_sink_i = i1;
    }
    g_task_i = i1 + i2 + i3 + i4;
    return a + b + c + d + e + f;
}

void WorkTask() {
    g_task_d = Work(50, true);
    Task_Exit();
}

// -- sleep, restart, exit, fenv -----------------------------------------------------------------

unsigned g_sleep_runs[5];
unsigned g_sleep_n = 0;
std::uint16_t g_sleep_state_after = 0;

void SleepTask() {
    for (unsigned i = 0; i < 5; ++i) {
        g_sleep_runs[g_sleep_n++] = g_walk;
        Task_Sleep(3);
    }
    Task_Exit();
}

std::uint32_t g_restart_depth_before = 0;
bool g_restarted = false;

void RestartTask() {
    Task_FrameDepth[3 * task_sched::kRecordSize] = 7;
    g_restart_depth_before = Task_FrameDepth[3 * task_sched::kRecordSize];
    Task_Restart(reinterpret_cast<void*>(&RestartProbe));
}

void ExitTask() {
    for (unsigned i = 8; i < task_sched::kRecordSize; ++i) Rec(2)[i] = static_cast<unsigned char>(0xA0 + i);
    Task_Exit();
}

int g_fe_t1_saw = -1, g_fe_t0_resumed = -1;

void FenvTask0() {
    std::fesetround(FE_UPWARD);
    Task_Sleep(1);
    g_fe_t0_resumed = std::fegetround();
    std::fesetround(FE_TONEAREST);
    Task_Exit();
}

void FenvTask1() {
    g_fe_t1_saw = std::fegetround();
    std::fesetround(FE_DOWNWARD);
    Task_Sleep(1);
    std::fesetround(FE_TONEAREST);
    Task_Exit();
}

// -- fault ---------------------------------------------------------------------------------------

volatile unsigned g_fault_hits = 0;
volatile std::uintptr_t g_fault_frame = 0;
volatile bool g_fault_after = false;

#if defined(_WIN32)
LONG WINAPI OnException(EXCEPTION_POINTERS* p) {
    if (p->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || !g_recover) return EXCEPTION_CONTINUE_SEARCH;
    g_fault_hits = g_fault_hits + 1;
    g_fault_frame = p->ContextRecord->Rsp;
    p->ContextRecord->Rip = g_recover;
    g_recover = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

void FaultTask() {
    volatile std::uint32_t* const at = reinterpret_cast<volatile std::uint32_t*>(Place(kPage));   // no access
    asm volatile("leaq 1f(%%rip), %%rax\n\t"
                 "movq %%rax, " BOF3_SYM(g_recover) "(%%rip)\n\t"
                 "movl (%0), %%eax\n"   // the fault
                 "1:\n\t"
                 :
                 : "r"(at)
                 : "rax", "memory");
    g_fault_after = true;
    Task_Exit();
}
#else
sigjmp_buf g_fault_jump;

void OnSegv(int, siginfo_t*, void*) {
    volatile char here = 0;
    g_fault_frame = reinterpret_cast<std::uintptr_t>(&here);
    g_fault_hits = g_fault_hits + 1;
    siglongjmp(g_fault_jump, 1);
}

void FaultTask() {
    volatile std::uint32_t* const at = reinterpret_cast<volatile std::uint32_t*>(Place(kPage));   // no access
    if (sigsetjmp(g_fault_jump, 1) == 0) (void)*at;
    g_fault_after = true;
    Task_Exit();
}
#endif

// ---- the cases on the placed stack ---------------------------------------------------------------

void OnPlacedStack() {
    using namespace task_sched;

    // top
    Task_SetStackBase();
    const std::uint32_t top_unarmed = StackTop();
    StackWatch_Armed = 1;
    Task_SetStackBase();
    StackWatch_Armed = 0;
    const std::uint32_t top = StackTop();
    const std::uintptr_t want = (g_watch_arrival - kStackSize) & ~std::uintptr_t{15};
    Line(g_watch_calls == 1 && top == static_cast<std::uint32_t>(want) && top == top_unarmed && (want >> 32) == (g_base >> 32) &&
             top - 4 * kStackSize >= kStackLo,
         "top: Task_StackTop 0x%08X = (the arrival sp, word 0x%08X, - 0x%X) rounded down to 16; unarmed the same (0x%08X); the "
         "armed path called the watch %u time(s); the four slices above word 0x%X",
         top, Word(reinterpret_cast<void*>(g_watch_arrival)), kStackSize, top_unarmed, g_watch_calls, kStackLo);

    // set
    for (unsigned k = 0; k < 2; ++k)
        for (unsigned i = 0; i < kSetWords; ++i)
            g_in[k][i] = 0x0101010101010101ull * (0x11 * (k + 1)) ^ (0x0000000100000001ull * (i + 1)) ^ (std::uint64_t{k} << 60);
    std::memset(g_out, 0, sizeof g_out);
    ClearRecords();
    Create(0, &WitnessTask<0>);
    Create(1, &WitnessTask<1>);
    const unsigned w0 = g_walk;
    const bool set_done = RunUntilFree(16);
    unsigned bad = 0;
    for (unsigned k = 0; k < 2; ++k)
        for (unsigned i = 0; i < 3; ++i)
            if (std::memcmp(g_in[k], g_out[k][i], sizeof g_in[k]) != 0) ++bad;
    Line(set_done && bad == 0,
         "set: two tasks, each of %u words of the callee-saved set loaded, three sleeps each, %u walks: %u of 6 read-backs "
         "differ",
         kSetWords, g_walk - w0, bad);

    // locals
    ClearRecords();
    Create(2, &WorkTask);
    const bool work_done = RunUntilFree(64);
    const double straight_d = Work(50, false);
    const long long straight_i = g_task_i;
    Line(work_done && g_task_d == straight_d && g_task_i == straight_i,
         "locals: 50 sleeps; doubles %.17g against the straight run's %.17g, integers %s", g_task_d, straight_d,
         g_task_i == straight_i ? "equal" : "DIFFER");

    // entry
    ClearRecords();
    g_entry_sp = 0;
    Create(2, &EntryProbe);
    const std::uint32_t first2 = StackTop() - 2 * kStackSize - kFirstFrame;
    const bool entry_done = RunUntilFree(4);
    const std::uint32_t slice_top = StackTop() - 2 * kStackSize;
    const std::uint32_t at_entry = Word(reinterpret_cast<void*>(g_entry_sp));
#if defined(__x86_64__)
    const bool entry_ok = at_entry == first2 + kEntrySlot + 8 && at_entry % 16 == 8 && at_entry + 8 + 32 <= slice_top;
    const char* const rule = "8 mod 16, the 32 bytes of home space above the return address inside the slice";
#else
    const bool entry_ok = at_entry == first2 + kFirstFrame && at_entry % 16 == 0 && at_entry <= slice_top;
    const char* const rule = "16-aligned, nothing above it to the slice's top";
#endif
    Line(entry_done && entry_ok, "entry: sp at a fresh entry word 0x%08X = the slice's top - 0x%X (first frame 0x%X, entry slot 0x%X): %s",
         at_entry, slice_top - at_entry, kFirstFrame, kEntrySlot, rule);

    // sleep
    ClearRecords();
    g_sleep_n = 0;
    Create(1, &SleepTask);
    const bool sleep_done = RunUntilFree(32);
    bool gaps = g_sleep_n == 5;
    for (unsigned i = 1; i < g_sleep_n; ++i) gaps = gaps && g_sleep_runs[i] - g_sleep_runs[i - 1] == 3;
    Line(sleep_done && gaps, "sleep: Task_Sleep(3) five times: entered at walks +0 +%u +%u +%u +%u (3 apart wanted)",
         g_sleep_runs[1] - g_sleep_runs[0], g_sleep_runs[2] - g_sleep_runs[0], g_sleep_runs[3] - g_sleep_runs[0],
         g_sleep_runs[4] - g_sleep_runs[0]);

    // restart
    ClearRecords();
    g_restart_sp = 0;
    Create(3, &RestartTask);
    Task_RunAll();
    ++g_walk;
    const std::uint32_t first3 = StackTop() - 3 * kStackSize - kFirstFrame;
    std::uintptr_t entry = 0;
    std::memcpy(&entry, Place(first3 + kEntrySlot), sizeof entry);
    const bool restart_rec = State(3) == kRunnable && SavedSp(3) == first3 && entry == reinterpret_cast<std::uintptr_t>(&RestartProbe) &&
                             g_restart_depth_before == 7 && Task_FrameDepth[3 * kRecordSize] == 0 && g_restart_sp == 0;
    const bool restart_done = RunUntilFree(4);
    const std::uint32_t at_restart = Word(reinterpret_cast<void*>(g_restart_sp));
    Line(restart_rec && restart_done && g_restarted && at_restart == first3 + (at_entry - first2),
         "restart: state 2, the saved sp the first frame's (0x%08X), its entry the new one, the frame-mark byte 7 -> 0; the new "
         "entry ran on the next walk at word 0x%08X",
         first3, at_restart);

    // exit
    ClearRecords();
    Create(2, &ExitTask);
    Task_RunAll();
    ++g_walk;
    bool zero = true, kept = true;
    for (unsigned i = 0; i < 0x18; ++i) zero = zero && Rec(2)[i] == 0;
    for (unsigned i = 0x18; i < kRecordSize; ++i) kept = kept && Rec(2)[i] == static_cast<unsigned char>(0xA0 + i);
    Line(zero && kept, "exit: the record's +0..+0x17 %s, +0x18..+0x1F %s", zero ? "zeroed" : "NOT zeroed", kept ? "kept" : "NOT kept");

    // words
    volatile char here = 0;
    const std::uint32_t sched = U32(Image(kSchedVa)), cur = U32(Image(kCurrentVa));
    const std::uint32_t mine = Word(const_cast<char*>(&here));
#if defined(__x86_64__)
    const std::uint32_t sched_mod = 8;   // a called function's rsp, eight pushes and 160 bytes under it
#else
    const std::uint32_t sched_mod = 0;
#endif
    Line(cur == 0x60 && sched < mine && sched >= kStackLo && sched < kStackHi && sched % 16 == sched_mod,
         "words: after a walk Task_CurrentOffset 0x%X (0x60 wanted), Task_SchedulerEsp word 0x%08X (%u mod 16) on the placed "
         "stack below this frame's 0x%08X",
         cur, sched, sched % 16, mine);

    // fenv
    ClearRecords();
    std::fesetround(FE_TONEAREST);
    Create(0, &FenvTask0);
    Create(1, &FenvTask1);
    Task_RunAll();
    ++g_walk;
    const int caller_saw = std::fegetround();
    const bool fenv_done = RunUntilFree(4);
    const int end = std::fegetround();
    std::fesetround(FE_TONEAREST);
    Line(fenv_done && g_fe_t1_saw == FE_UPWARD && caller_saw == FE_DOWNWARD && g_fe_t0_resumed == FE_DOWNWARD && end == FE_TONEAREST,
         "fenv: task 1 saw task 0's rounding mode (%s), the walk's caller saw task 1's (%s), task 0 resumed under it (%s): "
         "the switch saves no control state (contract point 5)",
         g_fe_t1_saw == FE_UPWARD ? "upward" : "OTHER", caller_saw == FE_DOWNWARD ? "downward" : "OTHER",
         g_fe_t0_resumed == FE_DOWNWARD ? "downward" : "OTHER");

    // fault
#if defined(_WIN32)
    void* const veh = AddVectoredExceptionHandler(1, &OnException);
#else
    struct sigaction sa {}, old {};
    sa.sa_sigaction = &OnSegv;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, &old);
#endif
    ClearRecords();
    Create(1, &FaultTask);
    const bool fault_done = RunUntilFree(4);
#if defined(_WIN32)
    RemoveVectoredExceptionHandler(veh);
#else
    sigaction(SIGSEGV, &old, nullptr);
#endif
    const std::uint32_t frame = Word(reinterpret_cast<void*>(g_fault_frame));
    const std::uint32_t top1 = StackTop() - kStackSize;
    Line(fault_done && g_fault_hits == 1 && g_fault_after && frame < top1 && frame >= top1 - kStackSize,
         "fault: a read of the window's no-access word 0x%X from task 1: the handler ran %u time(s) at word 0x%08X, inside "
         "the task's slice 0x%08X..0x%08X; the task went on to exit",
         kPage, static_cast<unsigned>(g_fault_hits), frame, top1 - kStackSize, top1);
}

}  // namespace

extern "C" void EntryBody() { Task_Exit(); }

extern "C" void RestartBody() {
    g_restarted = true;
    Task_Exit();
}

int main() {
#if defined(__x86_64__)
    const char* const arch = "x86-64";
#else
    const char* const arch = "aarch64";
#endif
    std::printf("taskstack_probe: %s, %s; kStackSize 0x%X, kFirstFrame 0x%X, kEntrySlot 0x%X\n", arch,
#if defined(_WIN32)
                "Windows",
#else
                "Linux",
#endif
                task_sched::kStackSize, task_sched::kFirstFrame, task_sched::kEntrySlot);
    if (!Reserve()) {
        std::printf("result: stopped (no 4 GB window could be reserved)\n");
        return 1;
    }
    const std::uint32_t image_page = kImageBase - 0x400000 + (kRecordsVa & ~(kPage - 1));
    if (!Commit(image_page, 2 * kPage) || !Commit(kStackLo, kStackHi - kStackLo)) {
        std::printf("result: stopped (the window's pages could not be made read-write)\n");
        return 1;
    }
    bof3::image::g_window = g_base;
    bof3::image::g_imageAt = g_base + kImageBase - 0x400000;
    std::printf("the window at 0x%llX; Bof3_ImageAt 0x%llX (ImageBase 0x%X); the records at word 0x%08X; the placed stack "
                "0x%X..0x%X\n",
                static_cast<unsigned long long>(g_base), static_cast<unsigned long long>(bof3::image::g_imageAt), kImageBase,
                Word(Image(kRecordsVa)), kStackLo, kStackHi);

    // window: the native stack lies outside the window
    g_fatal_text[0] = 0;
    bool stopped = false;
    if (PROBE_SETJMP() == 0) {
        g_expect_fatal = true;
        Task_SetStackBase();
        g_expect_fatal = false;
    } else {
        stopped = true;
    }
    Line(stopped && std::strstr(g_fatal_text, "outside the window") != nullptr,
         "window: Task_SetStackBase on the native stack stopped with the header's Fatal: \"%.60s...\"", g_fatal_text);

    RunOnStack(g_base + kStackHi - 0x100, &OnPlacedStack);

    std::printf("result: %s (%u of %u counted lines failed)\n", g_failed ? "FAIL" : "ok", g_failed, g_counted);
    return g_failed ? 1 : 0;
}
