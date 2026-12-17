// The loop's deep platform calls on a stack of their own
// (docs/known-defects.md D444; os/own_stack.h).
//
// WinMain's loop runs on the main thread's stack with one task slice's worth
// of room above the tasks' arena (16 KB on i686, docs/task_sched.md), and a
// task runs on a slice of that size. SDL's event pump dispatches the
// thread's window messages - SDL's window procedure, then whatever user32,
// the input method, the theme and a graphics driver's hooks do under it - and
// the pad's poll walks SDL's joystick drivers. Neither's depth is ours to
// bound, and a call from there that goes past the room writes into a
// suspended task's stack.
//
// So, on Windows, macOS and Linux, a call made through On() from the main thread's stack near
// the arena (from two slices above Task_StackTop down to the arena's low end:
// the loop's room and the four slices) runs on a 1 MB stack of its own,
// switched to and back around the call, as the renderer's present and the MP3
// decoder's frame already do. From anywhere else - another thread, a stack of
// ours already (the pump's own, the renderer's), start-up before
// Task_SetStackBase - the call is made where it stands. The x87 control word
// on the own stack is the caller's at every call.
//
// macOS since wave M2 of the macOS round (docs/macos-round.md "Wave M2 as
// run"): on the owner's Mac the window icon's AppKit call (DIV-0095) took the
// loop to 0xED0 bytes above Task_StackTop and the next frame's calls zeroed
// task 0's saved frame (BOF3X_TASKGUARD=1), the title's eighth second. The
// switch there is our own (os/posix/stack_switch.h), the renderer's already.
//
// Linux since D444's amendment of 2026-12-17: under SDL's Wayland driver, F8
// to fullscreen took the loop's calls past Task_StackTop (BOF3X_TASKGUARD=1).
// The switch there is swapcontext (os/posix/own_stack.cpp), the MP3
// decoder's already.
//
// Android calls where it stands: no overrun has been measured there, and its
// switch (our own) is not proven under SDL's pump.
//
// No DIVERGENCE.md entry: what the calls compute and when is unchanged.
#pragma once

namespace pump_stack {

void Run(void (*fn)(void*), void* arg);

// f() through Run. f must not throw (os/own_stack.h).
template <class F>
void On(F&& f) {
    Run([](void* p) { (*static_cast<F*>(p))(); }, &f);
}

}  // namespace pump_stack
