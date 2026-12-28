// BOF3X_TASKGUARD (hook/task_guard.h; docs/known-defects.md D444).
#include "hook/task_guard.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/task_sched_callees.h"   // the records' layout; game/task_switch.h's slice and first frame
#include "hook/log.h"
#include "os/env.h"

namespace task_guard {

namespace {

using U = std::uint32_t;
using task_sched::kStackSize;
using task_sched::kTasks;

constexpr U kPaint = 0x7A5C7A5C;
constexpr std::size_t kWord = sizeof(U);
// A write this near the arena (from the loop) or a slice's low end (from a
// task) is a Fatal: the next call a little deeper is in the neighbour's stack.
constexpr U kMargin = 0x100;
// Left unpainted under the hook's own frame: its callees' frames.
constexpr U kOwnFrames = 0x400;

bool g_read = false, g_on = false;

struct Kept {
    bool held = false;
    std::uint16_t state = 0;
    U sp = 0;
    U bytes = 0;
    unsigned char copy[kStackSize];
};
Kept g_kept[kTasks];

// The room above the arena: painted from Task_StackTop to g_room_hi (native).
unsigned char* g_room_hi = nullptr;
U g_least_room = ~U{0};

// The slices' free parts, painted before the tasks run: [lo, hi) of slice k,
// and whether its record was free then.
struct Free {
    bool painted = false, was_free = false;
    unsigned char* lo = nullptr;
    unsigned char* hi = nullptr;
};
Free g_free[kTasks];
U g_deepest[kTasks];

unsigned char* WordPlace(U w) { return Wide(unsigned char*, w); }

U At(const unsigned char* p) {
    U v;
    std::memcpy(&v, p, sizeof v);
    return v;
}

// The paint by hand, a word at a time through a volatile place: the room
// painted lies under the caller's own frame, where a memset's frame would be.
// From the top down: the arena's low pages may not be committed yet, and a
// thread's stack grows only through its guard page, a page at a time
// (snapshot.cpp's ArenaReady has the same order).
void Paint(unsigned char* lo, unsigned char* hi) {
    volatile U* p = reinterpret_cast<volatile U*>(hi);
    while (reinterpret_cast<unsigned char*>(const_cast<U*>(p)) >= lo + kWord) *--p = kPaint;
}

// The lowest word of [lo, hi) that is not the paint; hi when all of it is.
unsigned char* LowestChanged(unsigned char* lo, unsigned char* hi) {
    for (unsigned char* p = lo; p + kWord <= hi; p += kWord)
        if (At(p) != kPaint) return p;
    return hi;
}

struct Record {
    std::uint16_t state;
    U sp;
};

Record ReadRecord(U k) {
    const unsigned char* r = WordPlace(::bof3::Img(bof3::addr::Task_Records)) + k * task_sched::kRecordSize;
    Record rec;
    std::memcpy(&rec.state, r + task_sched::kState, sizeof rec.state);
    std::memcpy(&rec.sp, r + task_sched::kSavedEsp, sizeof rec.sp);
    return rec;
}

// Task_StackTop as the game holds it; 0 before Task_SetStackBase.
U Top0() { return static_cast<U>(Task_StackTop); }

void Words(const unsigned char* p, char* out, std::size_t size) {
    std::size_t n = 0;
    out[0] = 0;
    for (int i = 0; i < 8 && n + 10 < size; ++i) n += static_cast<std::size_t>(std::snprintf(out + n, size - n, " %08X", At(p + i * kWord)));
}

bool On() {
    if (!g_read) {
        g_read = true;
        char buf[8];
        const U n = bof3::os::GetEnv("BOF3X_TASKGUARD", buf, sizeof buf);
        if (n == 0) return false;
        if (n != 1 || buf[0] != '1') bof3::Fatal("BOF3X_TASKGUARD wants 1");
        g_on = true;
        bof3::Log("taskguard   BOF3X_TASKGUARD=1: the room above Task_StackTop and the free part of each 0x%X-byte slice are "
                  "painted every frame; a suspended task's stack is compared across the loop's own calls",
                  kStackSize);
    }
    return g_on;
}

}  // namespace

void Forget() {
    if (!g_on) return;
    for (Kept& k : g_kept) k.held = false;
    for (Free& f : g_free) f.painted = false;
    g_room_hi = nullptr;
}

__attribute__((noinline)) void BeforeTasks() {
    if (!On()) return;
    const U top0 = Top0();
    if (!top0) return;
    const U frame = Frame_Counter;

    // 1. The suspended tasks' stacks, as AfterFrame kept them.
    for (U k = 0; k < kTasks; ++k) {
        Kept& kept = g_kept[k];
        if (!kept.held) continue;
        kept.held = false;
        const Record rec = ReadRecord(k);
        if (rec.state != kept.state || rec.sp != kept.sp) continue;   // made, ended or loaded between: not the same stack
        const unsigned char* now = WordPlace(kept.sp);
        if (std::memcmp(now, kept.copy, kept.bytes) == 0) continue;
        U at = 0;
        while (now[at] == kept.copy[at]) ++at;
        at &= ~U{3};
        char words[96];
        Words(now + at, words, sizeof words);
        bof3::Fatal("taskguard: frame %u: task %u's stack changed while the task was suspended, between the last frame's "
                    "tasks and this frame's: at 0x%08X (0x%X under its slice's top 0x%08X, saved sp 0x%08X) the word 0x%08X "
                    "is now 0x%08X; from there:%s. A call of WinMain's loop went deeper than the room above Task_StackTop "
                    "0x%08X (docs/known-defects.md D444)",
                    frame, k, kept.sp + at, top0 - k * kStackSize - (kept.sp + at), top0 - k * kStackSize, kept.sp,
                    At(kept.copy + at), At(now + at), words, top0);
    }

    // 2. How deep the loop's calls went into the painted room.
    if (g_room_hi) {
        unsigned char* const lo = WordPlace(top0);
        unsigned char* const reach = LowestChanged(lo, g_room_hi);
        const U room = static_cast<U>(reach - lo);
        if (room < kMargin) {
            char words[96];
            Words(reach, words, sizeof words);
            bof3::Fatal("taskguard: frame %u: the main loop reached the arena: a call of WinMain's loop wrote 0x%X bytes "
                        "above Task_StackTop 0x%08X (0x%X of painted room above it); from there:%s",
                        frame, room, top0, static_cast<U>(g_room_hi - lo), words);
        }
        if (room < g_least_room) {
            g_least_room = room;
            char words[96];
            Words(reach, words, sizeof words);
            bof3::Log("taskguard   frame %u: the loop's calls came to 0x%X bytes above Task_StackTop (of 0x%X painted): the "
                      "least room so far; from there:%s",
                      frame, room, static_cast<U>(g_room_hi - lo), words);
        }
        g_room_hi = nullptr;
    }

    // 3. The free part of each slice, for the tasks' own depth.
    for (U k = 0; k < kTasks; ++k) {
        Free& f = g_free[k];
        const Record rec = ReadRecord(k);
        const U top = top0 - k * kStackSize;
        f.painted = false;
        f.was_free = rec.state == 0;
        U hi = top - task_sched::kFirstFrame;
        if (!f.was_free) {
            if (rec.sp >= top || top - rec.sp > kStackSize)
                bof3::Fatal("taskguard: frame %u: task %u's saved sp 0x%08X is outside its slice under 0x%08X", frame, k, rec.sp, top);
            hi = rec.sp;
        }
        f.lo = WordPlace(top - kStackSize);
        f.hi = WordPlace(hi & ~U{3});
        Paint(f.lo, f.hi);
        f.painted = true;
    }
}

__attribute__((noinline)) void AfterFrame() {
    if (!g_on) return;
    const U top0 = Top0();
    if (!top0) return;
    const U frame = Frame_Counter;

    // 1. Each slice's deepest write of the frame.
    for (U k = 0; k < kTasks; ++k) {
        Free& f = g_free[k];
        if (!f.painted) continue;
        f.painted = false;
        const U top = top0 - k * kStackSize;
        unsigned char* const reach = LowestChanged(f.lo, f.hi);
        if (reach == f.hi) continue;   // nothing under where the task stood
        const U depth = static_cast<U>(WordPlace(top) - reach);
        const Record rec = ReadRecord(k);
        char words[96];
        Words(reach, words, sizeof words);
        if (static_cast<U>(reach - f.lo) < kMargin)
            bof3::Fatal("taskguard: frame %u: task %u came to 0x%X bytes of its 0x%X-byte slice (top 0x%08X): the next call "
                        "is in the next task's stack; from there:%s",
                        frame, k, depth, kStackSize, top, words);
        if (depth > g_deepest[k]) {
            g_deepest[k] = depth;
            // A record free before and after: a task made and ended within the
            // frame, or the task above running past its own slice.
            bof3::Log("taskguard   frame %u: task %u's stack came to 0x%X bytes of its 0x%X: the deepest so far%s; from there:%s",
                      frame, k, depth, kStackSize,
                      f.was_free && rec.state == 0 ? " (its record free before the frame and after it)" : "", words);
        }
    }

    // 2. The live stacks, kept for BeforeTasks.
    for (U k = 0; k < kTasks; ++k) {
        Kept& kept = g_kept[k];
        kept.held = false;
        const Record rec = ReadRecord(k);
        if (rec.state == 0) continue;
        const U top = top0 - k * kStackSize;
        if (rec.sp >= top || top - rec.sp > kStackSize)
            bof3::Fatal("taskguard: frame %u: task %u's saved sp 0x%08X is outside its slice under 0x%08X", frame, k, rec.sp, top);
        kept.state = rec.state;
        kept.sp = rec.sp;
        kept.bytes = top - rec.sp;
        std::memcpy(kept.copy, WordPlace(rec.sp), kept.bytes);
        kept.held = true;
    }

    // 3. The room above the arena, painted up to this frame's callees. Only
    // when this runs where WinMain's loop is expected: on the main thread's
    // stack, within two slices above Task_StackTop.
    unsigned char* const lo = WordPlace(top0);
    unsigned char* const here = static_cast<unsigned char*>(__builtin_frame_address(0));
    g_room_hi = nullptr;
    if (here > lo + kOwnFrames + kMargin && here < lo + 2 * static_cast<std::size_t>(kStackSize)) {
        unsigned char* const hi = reinterpret_cast<unsigned char*>((reinterpret_cast<std::uintptr_t>(here) - kOwnFrames) & ~std::uintptr_t{3});
        Paint(lo, hi);
        g_room_hi = hi;
    } else {
        static bool said = false;
        if (!said) {
            said = true;
            bof3::Log("taskguard   the loop's frame %p is not within two slices above Task_StackTop 0x%08X: the room above the "
                      "arena is not painted",
                      static_cast<void*>(here), top0);
        }
    }
}

}  // namespace task_guard
