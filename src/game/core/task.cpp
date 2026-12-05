// Moved here by tools/move_funcs.py from task_sched.cpp (docs/source-layout-round.md).
#define BOF3_TASK_SWITCH_FUNCTIONS   // this file defines the six switch entries (game/task_switch.h)
#include "game/core/task.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "bof3/symbols.gen.h"
#include "game/task_sched_callees.h"   // includes game/task_switch.h
#include "hook/detour.h"
#include "hook/log.h"
#include "hook/stackwatch.h"
#include "hook/task_yield.h"

namespace task_sched {

namespace {

unsigned char* At(std::uint32_t address) { return Wide(unsigned char*, address); }

void SetWord(unsigned char* at, unsigned v) {
    const auto w = static_cast<std::uint16_t>(v);
    std::memcpy(at, &w, sizeof w);
}

void SetLong(unsigned char* at, std::uint32_t v) { std::memcpy(at, &v, sizeof v); }

}  // namespace

}  // namespace task_sched

// original 0x5A9914: task `slot` runs `entry` from the next walk that reaches
// it: state 2 (the sleep word untouched), its saved esp kFirstFrame (0x1C)
// below the top of its stack (Task_StackTop - slot * kStackSize (0x4000),
// 32-bit arithmetic), and the entry written above the registers the
// scheduler pops - which are whatever the stack holds. Whatever task ran in
// the slot is dropped where it stood. The constants are the architecture's
// (task_switch.h), and the entry is stored at a return address's width.
// The original does not test the slot: one past 3 writes over
// Task_CurrentOffset and the scheduler's esp. Ours aborts there.
extern "C" void __cdecl Task_Create(int slot, void* entry) {
    using namespace task_sched;
    const auto k = static_cast<std::uint32_t>(slot);
    if (k >= kTasks) bof3::Fatal("Task_Create: slot %d, past the four task records", slot);
    unsigned char* record = At(::bof3::Img(bof3::addr::Task_Records) + k * kRecordSize);
    SetWord(record + kState, kRunnable);
    const std::uint32_t sp = static_cast<std::uint32_t>(Task_StackTop) - k * kStackSize - kFirstFrame;
    SetLong(record + kSavedEsp, sp);
    const auto e = reinterpret_cast<std::uintptr_t>(entry);   // what the ret pops: a pointer's width
    std::memcpy(At(sp + kEntrySlot), &e, sizeof e);
    // Ours, not the game's (docs/state-by-name-sites.md 2): the task dropped
    // where it stood leaves no yield word behind. A static of ours outside the
    // span; nothing of the game reads it.
    bof3::task_yield::g_entries[k] = bof3::task_yield::Entry{};
    // Likewise its frame marks (task_yield.h FRAMES): the task that stood
    // under them is gone.
    Task_FrameDepth[k * kRecordSize] = 0;
    bof3::task_yield::g_frames[k].unknown = false;
}

// --- the yield word (docs/state-by-name-round.md 3.2; hook/task_yield.h) ------
//
// Not a function of Capcom's: a sleep a resume entry can stand for, written by
// the task bodies of ours in place of their callee's Task_Sleep(frames). The
// game sees the same sleep through the same callee; the entry is a static of
// ours. Task_Restart and Task_Exit (game/task_switch_*.h, untouched) need no
// clear of their own: they act on the running task, and a running task's
// entry is always clear - Task_YieldAt clears it as its sleep returns, a
// resume entry clears it before anything else, and Task_Create clears the
// slot it makes (docs/state-by-name-sites.md 2 has the argument).

namespace {

bof3::task_yield::Entry* RunningEntry() {
    const auto off = static_cast<std::uint32_t>(Task_CurrentOffset);
    if (off % task_sched::kRecordSize != 0 || off / task_sched::kRecordSize >= task_sched::kTasks) return nullptr;
    return &bof3::task_yield::g_entries[off / task_sched::kRecordSize];
}

}  // namespace

void Task_YieldAt(std::uint32_t site, int frames, const void* locals, std::uint32_t bytes, bof3::task_yield::SleepFn sleep) {
    using namespace bof3::task_yield;
    const Site* s = FindSite(site);
    if (!s || s->bytes != bytes)
        bof3::Fatal("Task_YieldAt: site %u with %u bytes of locals is not a row of task_yield.h's kSites", site, bytes);
    Entry* e = RunningEntry();
    if (e) {
        *e = Entry{};
        e->site = site;
        e->bytes = bytes;
        if (bytes) std::memcpy(e->locals, locals, bytes);
    }
    sleep(frames);
    if (e) *e = Entry{};
}

void Task_YieldResume(std::uint32_t site, void* locals, std::uint32_t bytes) {
    using namespace bof3::task_yield;
    Entry* e = RunningEntry();
    if (!e) bof3::Fatal("Task_YieldResume: site %u's resume entry runs with Task_CurrentOffset 0x%X, no task record's",
                        site, static_cast<unsigned>(Task_CurrentOffset));
    if (e->site != site || e->bytes != bytes)
        bof3::Fatal("Task_YieldResume: task %u entered at site %u's resume entry holds site %u with %u bytes (%u wanted)",
                    static_cast<unsigned>(e - g_entries), site, e->site, e->bytes, bytes);
    if (bytes) std::memcpy(locals, e->locals, bytes);
    *e = Entry{};
}

// --- the frame list (unit Y2a; hook/task_yield.h FRAMES; docs/yield-site-record.md) ---
//
// Not Capcom's either: marks of ours around calls of ours, and a yield that
// records them. The game sees the same calls and the same sleep; the marks
// are statics of ours outside the span.

unsigned char Task_FrameDepth[bof3::task_yield::kTasks * 0x20] = {};
static_assert(task_sched::kRecordSize == 0x20, "Task_FrameDepth is indexed by a record's offset (task_switch_*.h Task_Restart)");

namespace {

// The running task's number, or kTasks: a Task_CurrentOffset that is no record's.
std::uint32_t RunningTask() {
    const auto off = static_cast<std::uint32_t>(Task_CurrentOffset);
    if (off % task_sched::kRecordSize != 0 || off / task_sched::kRecordSize >= task_sched::kTasks) return task_sched::kTasks;
    return off / task_sched::kRecordSize;
}

bool Allows(const bof3::task_yield::Frame& row, std::uint8_t outer) {
    for (unsigned i = 0; i < row.outers && i < bof3::task_yield::kFrameOuterMax; ++i)
        if (row.outer[i] == outer) return true;
    return false;
}

}  // namespace

namespace bof3::task_yield {

bool FramesPack(const FrameTable& table, const FrameMark* marks, unsigned depth, unsigned char* packed) {
    if (depth < 2 || depth > kMarksMax || marks[0].id != kFrameBody) return false;
    unsigned char out[kLocalsMax] = {};
    unsigned at = 1;
    for (unsigned i = depth - 1; i >= 1; --i) {   // innermost first
        const Frame* row = table.Find(marks[i].id);
        if (!row) return false;
        if (marks[i].bytes != row->bytes)
            bof3::Fatal("frame %u (%s) is marked with %u bytes of locals, its row has %u", row->id, row->name, marks[i].bytes,
                        row->bytes);
        if (row->leaf != (i == depth - 1)) return false;
        if (!Allows(*row, marks[i - 1].id)) return false;
        if (at + 1 + row->bytes > kLocalsMax) return false;
        out[at++] = row->id;
        std::memcpy(out + at, marks[i].locals, row->bytes);
        at += row->bytes;
    }
    out[0] = static_cast<unsigned char>(depth - 1);
    std::memcpy(packed, out, kLocalsMax);
    return true;
}

bool FramesCheck(const FrameTable& table, const unsigned char* packed, std::uint32_t bytes, const char** why) {
    const auto no = [why](const char* text) {
        if (why) *why = text;
        return false;
    };
    if (bytes != kLocalsMax) return no("a frame list of another size");
    const unsigned n = packed[0];
    if (n == 0) return no("a frame list with no frame");
    unsigned at = 1;
    const Frame* inner = nullptr;
    for (unsigned i = 0; i < n; ++i) {
        if (at >= kLocalsMax) return no("a frame list longer than its record");
        const Frame* row = table.Find(packed[at]);
        if (!row || row->id == kFrameBody || row->bytes > kFrameLocalsMax) return no("a frame this build does not list");
        if (at + 1 + row->bytes > kLocalsMax) return no("a frame list longer than its record");
        if (row->leaf != (i == 0)) return no(i == 0 ? "a frame list whose innermost frame is no yield" : "a yield's frame outside another");
        if (inner && !Allows(*inner, row->id)) return no("a frame under a caller its row does not list");
        at += 1 + row->bytes;
        inner = row;
    }
    if (!Allows(*inner, kFrameBody)) return no("a frame list whose outermost frame does not stand under the task body");
    for (; at < kLocalsMax; ++at)
        if (packed[at] != 0) return no("a frame list with bytes after its frames");
    return true;
}

bool FramesSiteCheck(const unsigned char* locals, std::uint32_t bytes, const char** why) {
    return FramesCheck(kFrames, locals, bytes, why);
}

void FramesWalk(const FrameTable& table, const unsigned char* packed, FrameStack* stack, unsigned char* depth) {
    const char* why = "";
    if (!FramesCheck(table, packed, kLocalsMax, &why)) bof3::Fatal("a frame list's resume entry: %s", why);
    const unsigned n = packed[0];
    stack->unknown = false;
    stack->marks[0] = FrameMark{};   // kFrameBody
    unsigned at = 1;
    for (unsigned i = 0; i < n; ++i) {   // the file's order is innermost first: frame i is mark n - i
        const Frame* row = table.Find(packed[at]);
        FrameMark& m = stack->marks[n - i];
        m = FrameMark{};
        m.id = row->id;
        m.bytes = row->bytes;
        std::memcpy(m.locals, packed + at + 1, row->bytes);
        at += 1 + row->bytes;
    }
    *depth = static_cast<unsigned char>(n + 1);
    for (unsigned left = n; left >= 1; --left) {
        const FrameMark m = stack->marks[left];   // a copy: the rest may mark over it
        *depth = static_cast<unsigned char>(left);   // popped: the frames outside it are still marked while its rest runs
        const Frame* row = table.Find(m.id);
        row->rest(m.locals);
        if (*depth != left)
            bof3::Fatal("frame %u's rest (%s) returned with %u marks standing, entered with %u", row->id, row->name, *depth, left);
    }
    *depth = 0;
}

void FramesUnknown() {
    for (FrameStack& s : g_frames) s.unknown = true;
}

FrameAt::FrameAt(std::uint8_t id, const void* locals, std::uint32_t bytes) {
    const std::uint32_t k = RunningTask();
    if (k >= kTasks) return;
    if (bytes > kFrameLocalsMax) bof3::Fatal("frame %u is marked with %u bytes of locals, past the %u a mark holds", id, bytes, kFrameLocalsMax);
    depth_ = &Task_FrameDepth[k * task_sched::kRecordSize];
    at_ = *depth_;
    if (at_ == 0xFF) bof3::Fatal("frame %u is marked under 255 others: a mark that is never taken off", id);
    if (at_ < kMarksMax) {
        FrameMark& m = g_frames[k].marks[at_];
        m = FrameMark{};
        m.id = id;
        m.bytes = static_cast<std::uint8_t>(bytes);
        if (bytes) std::memcpy(m.locals, locals, bytes);
    }
    *depth_ = static_cast<unsigned char>(at_ + 1);
}

FrameAt::~FrameAt() {
    if (depth_) *depth_ = at_;
}

FrameBody::FrameBody() {
    const std::uint32_t k = RunningTask();
    if (k >= kTasks) return;
    depth_ = &Task_FrameDepth[k * task_sched::kRecordSize];
    g_frames[k].unknown = false;
    g_frames[k].marks[0] = FrameMark{};   // kFrameBody
    *depth_ = 1;
}

FrameBody::~FrameBody() {
    if (depth_) *depth_ = 0;
}

// The self-test (task_yield.h): a table of its own, three frames and a leaf.
namespace {
namespace selftest {
unsigned char g_order[8];
unsigned g_ran = 0;
FrameStack* g_stack = nullptr;
unsigned char* g_depth = nullptr;
unsigned char g_seenDepth[8];
unsigned char g_seenOuter[8];
void Note(unsigned char tag, const unsigned char* locals) {
    if (g_ran < 8) {
        g_order[g_ran] = static_cast<unsigned char>(tag + (locals ? locals[0] : 0));
        g_seenDepth[g_ran] = *g_depth;
        g_seenOuter[g_ran] = g_stack->marks[*g_depth - 1].id;
    }
    ++g_ran;
}
void RestLeaf(const unsigned char*) { Note(0x10, nullptr); }
void RestLoop(const unsigned char* l) { Note(0x20, l); }
void RestWait(const unsigned char* l) { Note(static_cast<unsigned char>(0x40 + l[1]), l); }
// 1: the leaf, under 2 or 3. 2: a loop's frame with its counter, under 3 or the body. 3: a wait's frame with two
// bytes, under the body.
constexpr Frame kRows[] = {
    {1, "selftest leaf", &RestLeaf, 0, true, 2, {2, 3}},
    {2, "selftest loop", &RestLoop, 1, false, 2, {3, kFrameBody}},
    {3, "selftest wait", &RestWait, 2, false, 1, {kFrameBody}},
};
constexpr FrameTable kTable{kRows, 3};
FrameMark Mark(std::uint8_t id, std::initializer_list<unsigned char> locals = {}) {
    FrameMark m;
    m.id = id;
    for (unsigned char b : locals) m.locals[m.bytes++] = b;
    return m;
}
}  // namespace selftest

// The build's own table (unit Y2b): its rows well formed, and every chain a
// leaf can stand in - each way up its rows' outsides to the body - packs from
// marks and checks. The rests are the game's and are not run here.
const char* FramesChains(const FrameTable& table, FrameMark* marks, unsigned depth, unsigned* paths) {
    // marks[depth - 1] is the outermost frame placed so far; go one further out.
    const Frame* row = table.Find(marks[depth - 1].id);
    for (unsigned i = 0; i < row->outers; ++i) {
        const std::uint8_t out = row->outer[i];
        if (out == kFrameBody) {
            FrameMark list[kMarksMax];
            if (depth + 1 > kMarksMax) return "a leaf's chain is deeper than the marks a task keeps";
            list[0] = FrameMark{};
            for (unsigned k = 0; k < depth; ++k) list[k + 1] = marks[depth - 1 - k];
            unsigned char packed[kLocalsMax];
            if (!FramesPack(table, list, depth + 1, packed)) return "a leaf's chain by the table does not pack";
            const char* why = nullptr;
            if (!FramesCheck(table, packed, kLocalsMax, &why)) return "a leaf's chain by the table does not check";
            ++*paths;
            continue;
        }
        for (unsigned k = 0; k < depth; ++k)
            if (marks[k].id == out) return "the table's outsides make a cycle";
        if (depth >= kMarksMax) return "a leaf's chain is deeper than the marks a task keeps";
        const Frame* outer = table.Find(out);
        marks[depth] = FrameMark{};
        marks[depth].id = out;
        marks[depth].bytes = outer->bytes;
        if (const char* bad = FramesChains(table, marks, depth + 1, paths)) return bad;
    }
    return nullptr;
}

const char* FramesTableSelfTest(const FrameTable& table) {
    for (std::uint32_t i = 0; i < table.count; ++i) {
        const Frame& r = table.rows[i];
        if (r.id == kFrameBody || r.id == 0xFF) return "a frame row with the body's id or 0xFF";
        if (table.Find(r.id) != &r) return "two frame rows with one id";
        if (!r.rest || !r.name) return "a frame row with no rest or no name";
        if (r.bytes > kFrameLocalsMax) return "a frame row with more locals than a mark holds";
        if (r.outers == 0 || r.outers > kFrameOuterMax) return "a frame row with no outside, or more than it can list";
        for (unsigned k = 0; k < r.outers; ++k) {
            if (r.outer[k] == kFrameBody) continue;
            const Frame* o = table.Find(r.outer[k]);
            if (!o) return "a frame row lists an outside no row is";
            if (o->leaf) return "a frame row lists a leaf as its outside";
        }
    }
    unsigned paths = 0;
    for (std::uint32_t i = 0; i < table.count; ++i) {
        if (!table.rows[i].leaf) continue;
        FrameMark marks[kMarksMax];
        marks[0] = FrameMark{};
        marks[0].id = table.rows[i].id;
        marks[0].bytes = table.rows[i].bytes;
        const unsigned before = paths;
        if (const char* bad = FramesChains(table, marks, 1, &paths)) return bad;
        if (paths == before) return "a leaf with no chain to the body";
    }
    return nullptr;
}
}  // namespace

const char* FramesSelfTest() {
    using namespace selftest;
    unsigned char packed[kLocalsMax];
    const char* why = nullptr;
    // A path: body > wait(9, 1) > loop(5) > leaf.
    const FrameMark path[] = {Mark(kFrameBody), Mark(3, {9, 1}), Mark(2, {5}), Mark(1)};
    std::memset(packed, 0xEE, sizeof packed);
    if (!FramesPack(kTable, path, 4, packed)) return "a path of marks does not pack";
    const unsigned char want[kLocalsMax] = {3, 1, 2, 5, 3, 9, 1};
    if (std::memcmp(packed, want, sizeof want) != 0) return "a packed list is not the count, then each frame's id and locals, innermost first, then 0";
    if (!FramesCheck(kTable, packed, kLocalsMax, &why)) return "a packed path does not check";
    // What is no path packs nowhere.
    const FrameMark no_body[] = {Mark(3, {9, 1}), Mark(2, {5}), Mark(1)};
    const FrameMark no_leaf[] = {Mark(kFrameBody), Mark(3, {9, 1}), Mark(2, {5})};
    const FrameMark unlisted[] = {Mark(kFrameBody), Mark(7), Mark(1)};
    const FrameMark wrong_outer[] = {Mark(kFrameBody), Mark(2, {5}), Mark(3, {9, 1}), Mark(1)};
    const FrameMark leaf_outside[] = {Mark(kFrameBody), Mark(3, {9, 1}), Mark(1), Mark(1)};
    const FrameMark body_only[] = {Mark(kFrameBody)};
    std::memset(packed, 0xEE, sizeof packed);
    if (FramesPack(kTable, no_body, 3, packed) || FramesPack(kTable, no_leaf, 3, packed) || FramesPack(kTable, unlisted, 3, packed) ||
        FramesPack(kTable, wrong_outer, 4, packed) || FramesPack(kTable, leaf_outside, 4, packed) ||
        FramesPack(kTable, body_only, 1, packed) || FramesPack(kTable, path, kMarksMax + 1, packed))
        return "marks that are no path pack";
    if (packed[0] != 0xEE || packed[kLocalsMax - 1] != 0xEE) return "a refused pack writes";
    // A path too long for the record: the loop's frame five times (2 bytes each) under the wait (3) and the leaf (1).
    {
        constexpr Frame rows[] = {
            {1, "leaf", &RestLeaf, 0, true, 1, {2}},
            {2, "loop", &RestLoop, 1, false, 2, {2, kFrameBody}},
        };
        const FrameTable deep{rows, 2};
        FrameMark m[10] = {Mark(kFrameBody)};
        for (unsigned i = 1; i <= 7; ++i) m[i] = Mark(2, {static_cast<unsigned char>(i)});
        m[8] = Mark(1);
        if (!FramesPack(deep, m, 9, packed)) return "a list of exactly the record's size does not pack";   // 1 + 1 + 7 * 2 = 16
        if (!FramesCheck(deep, packed, kLocalsMax, &why)) return "a list of exactly the record's size does not check";
        m[8] = Mark(2, {8});
        m[9] = Mark(1);
        if (FramesPack(deep, m, 10, packed)) return "a list past the record's size packs";
    }
    // The check's refusals, each on the good list with one thing wrong.
    const auto refused = [&](void (*spoil)(unsigned char*), std::uint32_t bytes = kLocalsMax) {
        unsigned char b[kLocalsMax];
        std::memcpy(b, want, sizeof b);
        spoil(b);
        return !FramesCheck(kTable, b, bytes, &why);
    };
    if (!refused([](unsigned char*) {}, kLocalsMax - 1)) return "a list of another size checks";
    if (!refused([](unsigned char* b) { b[0] = 0; })) return "an empty list checks";
    if (!refused([](unsigned char* b) { b[1] = 7; })) return "a frame no row lists checks";
    if (!refused([](unsigned char* b) { b[1] = kFrameBody; })) return "the body as a frame checks";
    if (!refused([](unsigned char* b) { b[1] = 2; b[2] = 5; b[3] = 1; b[4] = 3; })) return "a list with no leaf innermost checks";
    if (!refused([](unsigned char* b) { b[2] = 1; b[3] = 3; b[4] = 9; b[5] = 1; b[6] = 0; })) return "a leaf outside a leaf checks";
    if (!refused([](unsigned char* b) { b[0] = 1; b[2] = b[3] = b[4] = b[5] = b[6] = 0; })) return "a list whose outermost frame is not under the body checks";
    if (!refused([](unsigned char* b) { b[2] = 3; b[3] = 9; b[4] = 1; b[5] = 2; b[6] = 5; })) return "a frame under a caller its row does not list checks";
    if (!refused([](unsigned char* b) { b[9] = 1; })) return "bytes after the frames check";
    if (!refused([](unsigned char* b) { b[0] = 9; })) return "a count past the record checks";
    if (FramesCheck(kFrames, want, kLocalsMax, &why) && kFrames.count == 0) return "a list checks against a table with no row";
    if (const char* bad = FramesTableSelfTest(kFrames)) return bad;
    // The walk: each rest once, innermost first, with its locals, the frames outside it still marked.
    FrameStack stack;
    unsigned char depth = 7;
    stack.unknown = true;
    g_stack = &stack;
    g_depth = &depth;
    g_ran = 0;
    FramesWalk(kTable, want, &stack, &depth);
    if (g_ran != 3 || g_order[0] != 0x10 || g_order[1] != 0x20 + 5 || g_order[2] != 0x41 + 9) return "the walk does not run each rest once, innermost first, with its locals";
    if (g_seenDepth[0] != 3 || g_seenOuter[0] != 2 || g_seenDepth[1] != 2 || g_seenOuter[1] != 3 || g_seenDepth[2] != 1 ||
        g_seenOuter[2] != kFrameBody)
        return "a rest does not run with the frames outside it marked";
    if (depth != 0 || stack.unknown) return "the walk does not end with no mark standing, the marks known";
    g_stack = nullptr;
    g_depth = nullptr;
    return nullptr;
}

}  // namespace bof3::task_yield

void Task_YieldFrames(std::uint8_t leaf, const void* locals, std::uint32_t bytes, int frames, bof3::task_yield::SleepFn sleep) {
    using namespace bof3::task_yield;
    if (const Frame* row = kFrames.Find(leaf); row && (!row->leaf || row->bytes != bytes))
        bof3::Fatal("Task_YieldFrames: frame %u (%s) is no leaf with %u bytes of locals", leaf, row->name, bytes);
    unsigned char packed[kLocalsMax];
    bool path = false;
    {
        const FrameAt own(leaf, locals, bytes);
        const std::uint32_t k = RunningTask();
        if (k < kTasks && !g_frames[k].unknown)
            path = FramesPack(kFrames, g_frames[k].marks, Task_FrameDepth[k * task_sched::kRecordSize], packed);
        // The leaf's own mark stands across the sleep either way: nothing reads
        // the marks while the task sleeps but a take, which reads the entry.
        if (path)
            Task_YieldAt(kSiteFrames, frames, packed, kLocalsMax, sleep);
        else
            sleep(frames);
    }
}

void Task_ResumeFrames() {
    using namespace bof3::task_yield;
    unsigned char packed[kLocalsMax];
    Task_YieldResume(kSiteFrames, packed, kLocalsMax);   // a Fatal off a task record
    const std::uint32_t k = RunningTask();
    FramesWalk(kFrames, packed, &g_frames[k], &Task_FrameDepth[k * task_sched::kRecordSize]);
}

// original 0x5A99F4: the current task's private words +8..+0x17 zeroed (four
// dwords; +0x18..+0x1F, task 0's Game_Mode and Game_Step, are kept).
extern "C" void __cdecl Task_ClearPrivate(void) {
    using namespace task_sched;
    unsigned char* record = At(::bof3::Img(bof3::addr::Task_Records) + static_cast<std::uint32_t>(Task_CurrentOffset));
    for (std::uint32_t at = kPrivate; at < kPrivate + 0x10; at += 4) SetLong(record + at, 0);
}

void Task_Inject() {
    BOF3_INJECT(Task_RunAll);
    BOF3_INJECT(Task_BackToScheduler);
    BOF3_INJECT(Task_SetStackBase);
    BOF3_INJECT(Task_Create);
    BOF3_INJECT(Task_Sleep);
    BOF3_INJECT(Task_Restart);
    BOF3_INJECT(Task_Exit);
    BOF3_INJECT(Task_ClearPrivate);
}
