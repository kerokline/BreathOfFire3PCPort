// The setup step with no window: bof3x-launcher --prepare --copy=<path>
// (docs/recomplauncher-round.md "L2-p as run"; DIV-NEW-l2p).
//
// RecompLauncher runs it as recomplauncher.json's `prepare` step, after the
// player gives a copy of the game on its own setup screen (Easy Setup). It
// asks nothing and opens no window: it reads the copy, adds it to
// <home>/sources.toml, builds the install with tools/importer.py's `setup`, and
// ends with one of the codes below. What it prints on stdout is the step's
// protocol (RecompLauncher's docs/DEVELOPERS.md, "prepare: your own setup
// step"):
//
//   progress <0..1> <text>       a place and a line for the player's screen,
//                                at least one a minute while the build runs
//                                (a step silent for an hour is stopped)
//   progress 1 Already built     the install is current: nothing was built
//   wrong-input game <reason>    the copy is not one the importer can use:
//                                the setup screen asks for it again
//
// and, for every other end, the reason as its last line, which RecompLauncher
// shows under "Its setup step stopped with code N". The same lines, the
// player's folders written short (docs/log-paths.md), are added to
// <home>/setup.log.
//
// It shares the Sources page's commands and <home>/sources.toml
// (tool_run.h, "The importer's commands"): a copy given here is a source that
// the Sources page lists, and a source the Sources page added is built here
// too. The importer decides what a copy is; this file decides only which
// sentence and which code end the step.
#pragma once

#include <string>

namespace bof3x::ui {

// The step's exit codes, also in recomplauncher.json's exit_codes. Not 1 or 3,
// which the game's end passes through the launcher ("1": ok; "3": Fatal).
enum PrepareCode : int {
    kPrepareReady = 0,         // the install is ready (built now, or already built)
    kPrepareWrongInput = 20,   // `wrong-input game`: the copy is not a source of ours
    kPrepareNoImporter = 21,   // the importer cannot run: no Python, too old, without its packages,
                               // or the release's runtime folder incomplete
    kPrepareNeeds64Bit = 22,   // the release's Python is 64-bit; this Windows is 32-bit
    kPrepareNeedsFfmpeg = 23,  // a PSP disc alone, and no ffmpeg
    kPrepareBuildFailed = 24,  // the importer's setup stopped; its own sentence is said
    kPrepareCannot = 25,       // no copy given and none listed, or the install folder not found
};

// The step. `copy` is the player's copy (empty: build from the sources listed
// already); `ini` is bof3x.ini beside the launcher, read for ffmpeg= and
// cache=. Returns the exit code.
int PrepareRun(const std::wstring& copy, const std::wstring& ini);

}  // namespace bof3x::ui
