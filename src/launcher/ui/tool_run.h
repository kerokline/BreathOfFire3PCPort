// The drawn launcher's tools (docs/launcher-portable.md, stage P4):
// tools/importer.py and tools/mods.py, run as children on the Python the
// release carries or the system's, through the seam's process call
// (os/process.h). The Sources page and the Mods page each run one child at a
// time. A child's stdout and stderr come back merged on one pipe, read on a
// thread of its own (os/thread.h), and handed to the frame loop a line at a
// time; the window is woken for each line (ui::WakeFrame), so a page whose
// tool is running costs no frames while the tool says nothing.
//
// What sources_dialog.cpp did for the Win32 pages, less the windows: its
// FindRuntime, its JSON readers (IsJsonObject, JsonString, JsonStrings,
// JsonTrue) as they are, its StartChild and ReadChild (here ToolRun), and its
// RunCapture (ToolCapture), with the same variables for the child.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace bof3x::ui {

// ---- Where the importer is ----------------------------------------------------

struct Runtime {
    std::wstring python, script;
    std::wstring error;   // empty: found
};

// The release's runtime beside the launcher first: its own Python and the
// importer with the fixtures it reads (tools/make_release.py). Else a source
// checkout's tools/importer.py - the launcher sits in build/, so up to three
// folders up - on BOF3X_PYTHON or the Python on PATH. BOF3X_PYTHON wins over
// the bundled interpreter too, for testing a release against another.
// Windows: runtime\python\python.exe and python.exe; elsewhere
// runtime/python/bin/python3 and python3. The Linux tarball holds no Python:
// there runtime/python is a venv the player makes, and when it is not there
// the release's importer runs on python3 from PATH.
// macOS: in bof3x.app the runtime is in Contents/Resources (LauncherDataDir),
// with its own Python (docs/macos-round.md, call 7), and no other Python is
// tried; in a plain folder, as on Linux.
Runtime FindRuntime();

// The folder of this program, no separator at its end; empty when the system
// does not say.
std::wstring LauncherDir();

#if defined(__APPLE__)
// The folder of the launcher's own files that are not programs: runtime/ and
// the names files of the Jukebox and the save editor. In an app bundle - the
// launcher at <name>.app/Contents/MacOS/ - the bundle's Contents/Resources;
// else LauncherDir(). The programs (the launcher, bof3x) stay in
// Contents/MacOS, so the game is found beside the launcher in both forms.
// (SDL_GetBasePath gives the same two answers, NSBundle's resourcePath; this
// reads the path alone and needs no SDL.)
std::wstring LauncherDataDir();

// Whether the launcher runs from an app bundle (LauncherDataDir is not its folder).
bool LauncherInBundle();
#endif

// A program by its name, as SearchPathW found one for the Win32 launcher:
// the launcher's folder, the working folder, then each folder of PATH. Empty:
// none. (SearchPathW also looks in Windows' own folders before PATH; this
// does not.) macOS: then /opt/homebrew/bin, /usr/local/bin and /opt/local/bin,
// which a program started from the Finder does not have on its PATH.
std::wstring FindProgram(const std::wstring& name);

// A part of a path written with backslashes, with this system's separator.
std::wstring ToolSep(const wchar_t* part);

// Whether two paths name the same file or folder: made absolute, the trailing
// separator dropped, case not counted where the system does not count it
// (Windows).
bool ToolSamePath(const std::wstring& a, const std::wstring& b);

// ---- A flat JSON object, as the importer prints one ---------------------------

bool IsJsonObject(const std::string& line);
// A string value, unescaped to UTF-8; empty when absent or null.
std::string JsonString(const std::string& line, const char* key);
// A list of strings (["a", "b"]), each unescaped as JsonString does; empty
// when absent, null or not a list.
std::vector<std::string> JsonStrings(const std::string& line, const char* key);
bool JsonTrue(const std::string& line, const char* key);

// ---- A child ---------------------------------------------------------------

using ToolEnv = std::vector<std::pair<std::wstring, std::wstring>>;

// One tool at a time: `script args` on the runtime's Python, with no window,
// in `directory`, with `env` over this process's environment (the child's
// alone). From Start until its end is taken (Ended) it is busy (ToolsBusy).
class ToolRun {
public:
    ToolRun();
    ~ToolRun();
    ToolRun(const ToolRun&) = delete;
    ToolRun& operator=(const ToolRun&) = delete;

    // False with `error` (a sentence for the log) when it could not start.
    bool Start(const Runtime& rt, const std::wstring& script, const std::vector<std::wstring>& args,
               const std::wstring& directory, const ToolEnv& env, std::wstring* error);
    // The same for a program that is not a Python script: `program args`, with
    // `input` as its standard input (os/process.h ChildSpec::input; empty:
    // none). For the game's account mode (page_achievements.cpp).
    bool StartProgram(const std::wstring& program, const std::vector<std::wstring>& args,
                      const std::wstring& directory, const ToolEnv& env, const std::string& input, std::wstring* error);
    // Started and its end not yet taken.
    bool Busy() const;
    // The next line the child wrote, UTF-8, its line end taken off. False: none waiting.
    bool NextLine(std::string* line);
    // True once, after the child has ended and every line of it was taken:
    // its exit code. The child is then closed and the runner is free.
    bool Ended(std::uint32_t* code);
    // Ends the child at once (exit code 1); its end comes through Ended.
    void Stop();

    struct Shared;

private:
    bool Adopt(std::shared_ptr<Shared> next);   // a started child becomes this runner's: its reader thread starts
    std::shared_ptr<Shared> s_;
};

// Whether any runner is busy: a check's `wait` step runs frames until none is.
bool ToolsBusy();
// Ends every child still running, for the window's end (the Win32 Mods page's
// WM_DESTROY): no child is left behind the launcher. The count ended.
int ToolsEnd();
// A check prints each child's start (its process id and arguments) on stdout.
void ToolsSayStarts(bool on);

// ---- The importer's commands (docs/install-sources.md 4) ----------------------
//
// The command lines and the child's environment that the Sources page
// (page_sources.cpp) and the setup step with no window (prepare.cpp, the
// launcher's --prepare) both give tools/importer.py, so that the two run the
// importer the same way on the same <home>/sources.toml.

// The child's variables over this process's: Python's text in UTF-8 and not
// held back (a line reaches the reader when it is printed), and BOF3X_FFMPEG
// when bof3x.ini names an ffmpeg (ffmpeg=, UTF-8; empty: none named).
ToolEnv ImporterEnv(const std::string& ffmpeg);

// `sources --home H list --json`, `... add PATH --json`, `... remove PATH`.
std::vector<std::wstring> ImporterListArgs(const std::wstring& home);
std::vector<std::wstring> ImporterAddArgs(const std::wstring& home, const std::wstring& path);
std::vector<std::wstring> ImporterRemoveArgs(const std::wstring& home, const std::wstring& path);
// `setup --home H --json-progress --permille`, `--game-in-place DIR` when
// `in_place` names the PC folder that stays the game folder, and
// `--second-rows` when `second_rows` (bof3x.ini second_rows=, the Sources
// page's box): the build then also makes the second-language reading-row
// layers. `--permille`: each progress line carries the whole setup's part
// done (ImporterProgress::permille). The importer is the release's own, beside
// the launcher (FindRuntime), so it takes the flag; an importer older than
// 2026-12-14 refuses it (argparse) and the build stops.
std::vector<std::wstring> ImporterSetupArgs(const std::wstring& home, const std::wstring& in_place,
                                            bool second_rows);
// `identify --json --home H PATH`: one JSON object (path, ok, build, kind,
// label, problem); a .zip is unpacked under H's cache\tmp.
std::vector<std::wstring> ImporterIdentifyArgs(const std::wstring& home, const std::wstring& path);
// `stale --home H` (docs/install-staleness.md).
std::vector<std::wstring> ImporterStaleArgs(const std::wstring& home);

// A `progress <done> <total> [<permille>] <text>` line of `setup
// --json-progress [--permille]` (docs/install-sources.md 4): true with its
// parts, false for any other line. `permille` says whether the run was given
// --permille: then a third number, 0 to 1000, is read into `permille`, and a
// line with no third number (an older importer's) is read as two numbers and
// a text, `permille` -1; a third number over 1000 is no progress line.
// Without it the text is all after the second number, a number at its start
// too. The step's numbers start at 1; `total` 0 is no progress line.
struct ImporterProgress {
    unsigned done = 0, total = 0;
    int permille = -1;   // the whole setup's part done, 0..1000; -1: the line has none
    std::string what;
};
bool ImporterProgressLine(const std::string& line, bool permille, ImporterProgress* out);

// A progress text without the percent a part's line ends with (", 45 %" after
// the part's words, ": 80 %" after the step's short text alone): "Building the
// data cache: the sound, 45 %" is "Building the data cache: the sound". Any
// other text is itself.
std::string ImporterProgressStem(const std::string& what);

// Which progress lines a log keeps: setup says a part's percent about once a
// second, and a log takes the first line of each part, as its stem, and every
// line whose stem differs from the last one taken. So the log reads as it did
// before the parts said how far they are, with one line for each part.
struct ImporterLogPick {
    std::string last;   // the stem last taken
    // The stem to log, or empty when the line is the last one's part again.
    std::string Take(const std::string& what);
};

// Runs `script args` to its end with no window and returns its merged output
// and exit code; false when it could not start or ran past `timeout_ms`
// (then ended). For the one short command the launcher waits on before the
// window (`stale`), as the Win32 RunCapture.
bool ToolCapture(const Runtime& rt, const std::vector<std::wstring>& args, const std::wstring& directory,
                 std::uint32_t timeout_ms, std::string* out, std::uint32_t* code);

}  // namespace bof3x::ui
