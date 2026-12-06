// BOF3X_TASKGUARD=1: a developer's guard on the task arena
// (docs/task_sched.md; docs/known-defects.md D444).
//
// The four tasks run on slices of the main thread's own stack, below
// Task_StackTop, and WinMain's loop runs on the same stack above it with one
// slice's worth of room (Task_SetStackBase: its arrival sp less kStackSize).
// A call from the loop that goes deeper than that room writes into task 0's
// stack while the task is suspended, and nothing says so: the task resumes on
// changed words (D444: the music loop's crossfade samples as a return
// address, 9 minutes into a fight). A call from a task that goes deeper than
// its slice writes into the next task's.
//
// Set, each pass of WinMain's loop:
//
//   - AfterFrame (the quicksave point, after a load it ran): keeps a copy of
//     each live task's stack (its saved sp to its slice's top), and paints the
//     room from Task_StackTop up to the loop's own frame with a pattern.
//   - BeforeTasks (right before Task_RunAll or the pause's frame): the copies
//     are compared - a changed byte in a task whose record is as it was is a
//     Fatal that names the address and both words - and the paint is read
//     from Task_StackTop up: the lowest changed word is how deep the loop's
//     calls went since AfterFrame. A change in the lowest kMargin bytes is a
//     Fatal ("the main loop reached the arena"); a new least room is logged.
//     Then the free part of each slice is painted (below a live task's saved
//     sp; a free record's slice but its top kFreshFrame bytes, which are the
//     registers a task made there would first see).
//   - AfterFrame again reads those: each task's deepest write of the frame,
//     logged at a new greatest (and said when the slice's record was free
//     before the tasks ran and after: a task made and ended within the frame,
//     or the task above past its own slice); a write in the lowest kMargin
//     bytes of a slice is a Fatal.
//
// What it cannot see: a frame that is allocated past the room and never
// written at its low end; a task's write into the live part of the next
// task's stack. The paint is visible to code that reads stack words it never
// wrote (known-defects.md D21, D59 and their class): a guard run is a
// diagnosis, not a state-hash run, and a quicksave taken under it holds the
// paint.
//
// Unset, each hook is one test of a bool that is never set. No DIVERGENCE.md
// entry: a developer's switch, off by default.
#pragma once

namespace task_guard {

// WinMain's loop, before Task_RunAll (or the paused frame). Reads
// BOF3X_TASKGUARD at its first call.
void BeforeTasks();

// WinMain's loop, at the end of a pass, after the quicksave point.
void AfterFrame();

// The tasks are about to be made again from outside them (WinMain's
// Task_Create of the boot task), or a quickload has written the slices: what
// was kept and painted is dropped.
void Forget();

}  // namespace task_guard
