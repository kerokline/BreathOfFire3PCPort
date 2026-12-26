// When the system refuses memory (docs/known-defects.md D451): what a place
// that can go on without the memory says in the log, and the tooling that
// makes a refusal happen there.
//
// A place that can go on catches std::bad_alloc round its own allocations,
// calls Say, and takes its other way. A place that cannot stops with a Fatal
// that names what it wanted. The catch lies in the function that allocates or
// its caller, never higher: a game task's stack is a slice with no frame of
// ours above the task's own (game/task_switch.h), so an error that leaves a
// task ends the process with no handler run.
#pragma once

namespace bof3::memory_refused {

// BOF3X_REFUSE=<site>[:<n>],... (tooling): std::bad_alloc thrown here at the
// site's <n>th pass, counted from 1, or at every pass without a number. The
// sites: resume, ahead, tail, kept, bank, bank-twice, take, load, interp;
// uncaught is a throw nothing catches, from the resume's place, to see the
// report. Nothing when unset.
void Test(const char* site);

// "memory      refused: <what>", for the first few of each `what` (a literal:
// told apart by its address), then no more.
void Say(const char* what);

}  // namespace bof3::memory_refused
