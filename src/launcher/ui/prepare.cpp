// launcher/ui/prepare.h: the setup step with no window (--prepare). Every
// check of a copy and every build is tools/importer.py's, run as the Sources
// page runs it (tool_run.h, "The importer's commands"); this file orders the
// commands, turns their lines into the step's lines, and picks the end.
#include "launcher/ui/prepare.h"

#include "common/home.h"
#include "common/log_paths.h"
#include "launcher/config.h"
#include "launcher/ui/pages.h"
#include "launcher/ui/tool_run.h"

#include "os/env.h"
#include "os/text.h"
#include "os/wide_file.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <cwctype>
#include <filesystem>
#include <functional>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace bof3x::ui {

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr wchar_t kSep = static_cast<wchar_t>(fs::path::preferred_separator);
constexpr bool kWindowsNames = kSep == L'\\';

// A long part of the build prints nothing for minutes (the data cache). After
// this long with no line, the last progress line is said again with the time
// it has run: the player sees that the step works, and RecompLauncher, which
// stops a step that prints nothing for an hour, always gets a line.
constexpr auto kQuietLimit = std::chrono::seconds(60);
constexpr auto kPoll = std::chrono::milliseconds(100);

// The bar: the checks of the copy to kChecked, the importer's setup steps to
// kBuilt, then the end.
constexpr double kChecked = 0.05, kBuilt = 0.97;

// What the importer needs of a system Python (tools/requirements.txt, and
// tomllib, which is in Python from 3.11): the version, then each package by
// the name it is imported as. Exit 3: the Python is too old.
const wchar_t kPythonCheck[] =
    L"import sys; v = sys.version_info[:2]; print('python %d.%d' % v, flush=True); "
    L"sys.exit(3) if v < (3, 11) else (__import__('PIL'), __import__('capstone'))";

std::string U8(const std::wstring& w) { return ConfigToUtf8(w); }
std::wstring W(const std::string& s) { return ConfigFromUtf8(s); }

std::wstring EnvString(const wchar_t* name) {
    const std::uint32_t need = bof3::os::GetEnvW(name, nullptr, 0);
    if (need == 0) return std::wstring();
    std::wstring value(need, L'\0');
    const std::uint32_t n = bof3::os::GetEnvW(name, value.data(), need);
    if (n == 0 || n >= need) return std::wstring();
    value.resize(n);
    return value;
}

std::string OneLine(std::string text) {
    for (char& c : text)
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    while (!text.empty() && text.back() == ' ') text.pop_back();
    return text;
}

// A listed source, as `sources list --json` prints it.
struct Row {
    std::string path, build, kind;
};

// One importer run, to its end.
struct Ran {
    bool started = false;
    std::uint32_t code = 1;
    std::wstring error;               // why it did not start
    std::vector<std::string> lines;   // all it printed, stdout and stderr
};

struct Step {
    std::wstring home;
    Runtime rt;
    Config cfg;
    ToolEnv env;
    std::wstring own_tmp;                   // the temp folder this step made, and removes
    std::vector<std::wstring> source_dirs;  // folders a copy is in: {sources} in setup.log
    std::vector<std::string> said;          // every line printed, for setup.log
    double place = 0;                       // the bar, never moved back
    std::string text;                       // the last progress line's text
    std::string latest;                     // the importer's last progress text, said or not (KeepAlive)
    Clock::time_point text_at = Clock::now(), last_out = Clock::now();
};

void Say(Step& s, const std::string& line) {
    std::printf("%s\n", line.c_str());
    std::fflush(stdout);
    s.said.push_back(line);
    s.last_out = Clock::now();
}

std::string Place(double place) {
    if (place >= 1.0) return "1";   // `progress 1 Already built`, as the guide writes it
    char text[16];
    std::snprintf(text, sizeof text, "%.3f", place);
    return text;
}

void Progress(Step& s, double place, const std::string& text) {
    s.place = std::clamp(place, s.place, 1.0);
    s.text = OneLine(text);
    s.latest = s.text;
    s.text_at = Clock::now();
    Say(s, "progress " + Place(s.place) + " " + s.text);
}

// A progress line of the importer's that the step does not say (the same part
// as the last line said, at another percent): the bar's place and the text
// move for the next line said, a keep-alive's too.
void Advance(Step& s, double place, const std::string& text) {
    s.place = std::clamp(place, s.place, 1.0);
    s.latest = OneLine(text);
}

// The last progress line again, at the bar's place now and with the
// importer's last text (its part's percent), and the minutes since the line
// was first said.
void KeepAlive(Step& s) {
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(Clock::now() - s.text_at).count();
    Say(s, "progress " + Place(s.place) + " " + s.latest + " (" + std::to_string(minutes < 1 ? 1 : minutes) + " min)");
}

// ---- setup.log ----------------------------------------------------------------

std::string ReadAll(const std::wstring& path) {
    const bof3::os::InFile f = bof3::os::InOpenW(path, true);
    if (f == bof3::os::kNoInFile) return std::string();
    std::string out;
    char buf[65536];
    for (std::uint32_t got = 0; bof3::os::InRead(f, buf, sizeof buf, &got) && got > 0;) out.append(buf, got);
    bof3::os::InClose(f);
    return out;
}

// The folders a line shows short (docs/log-paths.md): the home as {install},
// a copy's folder as {sources}, the user's own folder as ~; the longest first.
// BOF3X_LOG_PATHS=full shows them whole, as in the game's log and the importer's.
std::vector<std::pair<std::string, std::string>> LogRules(const Step& s) {
    std::vector<std::pair<std::string, std::string>> rules;
    if (EnvString(L"BOF3X_LOG_PATHS") == L"full") return rules;
    rules.emplace_back(U8(s.home), "{install}");
    for (const std::wstring& dir : s.source_dirs) rules.emplace_back(U8(dir), "{sources}");
    const std::wstring user = EnvString(kWindowsNames ? L"USERPROFILE" : L"HOME");
    if (!user.empty()) rules.emplace_back(U8(user), "~");
    for (auto& r : rules)
        while (r.first.size() > 3 && (r.first.back() == '\\' || r.first.back() == '/')) r.first.pop_back();
    std::stable_sort(rules.begin(), rules.end(),
                     [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    return rules;
}

std::string ShortLine(std::string line, const std::vector<std::pair<std::string, std::string>>& rules) {
    std::vector<bof3::PathRule> r;
    for (const auto& [from, to] : rules) r.push_back({from.c_str(), from.size(), to.c_str(), to.size()});
    line.resize(bof3::ShortenPaths(line.data(), line.size(), r.data(), r.size()));
    return line;
}

// This run's lines after what setup.log holds: the importer's setup makes the
// file anew when it runs, and a run that builds nothing (already built, a wrong
// copy) keeps the last build's lines above its own.
void WriteLog(const Step& s) {
    if (s.home.empty()) return;
    const std::wstring path = s.home + kSep + L"setup.log";
    std::string text = ReadAll(path);
    if (!text.empty() && text.back() != '\n') text += '\n';
    char when[32] = "";
    const std::time_t now = std::time(nullptr);
    if (const std::tm* t = std::localtime(&now)) std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", t);
    text += std::string("bof3x-launcher --prepare, ") + when + ":\n";
    const auto rules = LogRules(s);
    for (const std::string& line : s.said) text += "  " + ShortLine(line, rules) + "\n";
    if (!bof3::os::WriteWholeW(path, text))
        std::fprintf(stderr, "bof3x-launcher: cannot write %s\n", U8(path).c_str());
}

// ---- The end ------------------------------------------------------------------

int Finish(Step& s, int code) {
    if (!s.own_tmp.empty()) {
        std::error_code ec;
        fs::remove_all(bof3::os::PathW(s.own_tmp), ec);
    }
    WriteLog(s);
    return code;
}

// The reason as the last line, where RecompLauncher's short log shows it.
int Stop(Step& s, int code, const std::string& sentence) {
    Say(s, OneLine(sentence));
    return Finish(s, code);
}

int WrongInput(Step& s, const std::string& reason) {
    Say(s, "wrong-input game " + OneLine(reason));
    return Finish(s, kPrepareWrongInput);
}

// ---- The importer -------------------------------------------------------------

// `args` on the runtime's Python: the importer's script before them, or, with
// `python_alone`, only the arguments (a -c check). Each line to `each` as it
// comes; with `keep_alive`, KeepAlive after each kQuietLimit with no line.
Ran Run(Step& s, bool python_alone, const std::vector<std::wstring>& args,
        const std::function<void(const std::string&)>& each, bool keep_alive) {
    Ran r;
    ToolRun run;
    r.started = python_alone ? run.StartProgram(s.rt.python, args, s.home, s.env, std::string(), &r.error)
                             : run.Start(s.rt, s.rt.script, args, s.home, s.env, &r.error);
    if (!r.started) return r;
    for (;;) {
        for (std::string line; run.NextLine(&line);) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            r.lines.push_back(line);
            if (each) each(line);
        }
        if (run.Ended(&r.code)) break;
        if (keep_alive && Clock::now() - s.last_out >= kQuietLimit) KeepAlive(s);
        std::this_thread::sleep_for(kPoll);
    }
    return r;
}

// The first JSON object a run printed; empty when none.
std::string FirstJson(const Ran& r) {
    for (const std::string& line : r.lines)
        if (IsJsonObject(line)) return line;
    return std::string();
}

std::string LastLine(const Ran& r) {
    for (auto it = r.lines.rbegin(); it != r.lines.rend(); ++it)
        if (!OneLine(*it).empty()) return OneLine(*it);
    return std::string();
}

// The package a Python said it lacks ("No module named 'PIL'"), by the name it
// is installed as (requirements.txt); empty when it said no such thing.
std::string MissingPackage(const Ran& r) {
    const std::string mark = "No module named '";
    for (const std::string& line : r.lines) {
        const std::size_t at = line.find(mark);
        if (at == std::string::npos) continue;
        std::string name = line.substr(at + mark.size());
        name = name.substr(0, name.find_first_of("'."));
        return name == "PIL" ? "Pillow" : name;
    }
    return std::string();
}

std::string RequirementsName() { return U8(ToolSep(L"runtime\\tools\\requirements.txt")); }

// The end for a run of Python that failed for a reason of Python's own: no
// Python that starts, or one without a package. 0: not such a failure.
int PythonFailed(Step& s, const Ran& r) {
    if (!r.started) {
        // ERROR_BAD_EXE_FORMAT: the release's 64-bit Python on a 32-bit Windows.
        if (kWindowsNames && r.error.find(L"(error 193)") != std::wstring::npos)
            return Stop(s, kPrepareNeeds64Bit,
                        "The setup of the game needs a 64-bit Windows. This Windows cannot start the setup's Python.");
        return Stop(s, kPrepareNoImporter, "The setup cannot start Python. " + U8(r.error));
    }
    if (const std::string package = MissingPackage(r); !package.empty())
        return Stop(s, kPrepareNoImporter,
                    "Python does not have the package " + package + ". The setup of the game needs it. Install the "
                    "packages in " + RequirementsName() + ", then set up the game again. README.txt tells how.");
    return 0;
}

// Whether this Windows is 32-bit: a 32-bit process on a 64-bit Windows sees
// PROCESSOR_ARCHITEW6432 (WOW64 sets it), and a 64-bit process sees its own
// processor in PROCESSOR_ARCHITECTURE.
bool Windows32Bit() {
    return kWindowsNames && EnvString(L"PROCESSOR_ARCHITECTURE") == L"x86" &&
           EnvString(L"PROCESSOR_ARCHITEW6432").empty();
}

// The player's ffmpeg, as the Sources page finds it (its FfmpegNote):
// bof3x.ini's ffmpeg=, BOF3X_FFMPEG, then the launcher's folder, the working
// folder and PATH. Empty: none.
std::wstring FindFfmpeg(const Config& cfg) {
    if (const std::wstring located = W(cfg.ffmpeg); !located.empty() && bof3::os::IsFileW(located)) return located;
    if (const std::wstring env = EnvString(L"BOF3X_FFMPEG"); !env.empty() && bof3::os::IsFileW(env)) return env;
    return FindProgram(kWindowsNames ? L"ffmpeg.exe" : L"ffmpeg");
}

std::wstring Lower(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

// The copy as RecompLauncher gives it, made absolute, with no quotes, spaces
// or separator at its end.
std::wstring CleanCopy(std::wstring copy) {
    while (!copy.empty() && (copy.back() == L' ' || copy.back() == L'"')) copy.pop_back();
    std::size_t from = 0;
    while (from < copy.size() && (copy[from] == L' ' || copy[from] == L'"')) ++from;
    copy = copy.substr(from);
    while (copy.size() > 3 && (copy.back() == L'\\' || copy.back() == L'/')) copy.pop_back();
    std::wstring full;
    return !copy.empty() && bof3::os::FullPathW(copy, &full) ? full : copy;
}

std::wstring FolderOf(const std::wstring& path) {
    const std::size_t cut = path.find_last_of(L"\\/");
    return cut == std::wstring::npos ? std::wstring() : path.substr(0, cut);
}

// The name of a folder directly inside `folder` that holds BOF3.exe (any
// case): the PC game folder one level down. Empty: none.
std::string GameFolderInside(const std::wstring& folder) {
    std::error_code ec;
    for (fs::directory_iterator it(bof3::os::PathW(folder), ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory(ec)) continue;
        std::error_code inner;
        for (fs::directory_iterator f(it->path(), inner), fend; !inner && f != fend; f.increment(inner))
            if (Lower(f->path().filename().wstring()) == L"bof3.exe") return U8(it->path().filename().wstring());
    }
    return std::string();
}

// The listed sources; false when the list cannot be read.
bool ListSources(Step& s, std::vector<Row>* rows) {
    const Ran r = Run(s, false, ImporterListArgs(s.home), nullptr, false);
    if (!r.started || r.code != 0) return false;
    rows->clear();
    for (const std::string& line : r.lines)
        if (IsJsonObject(line))
            rows->push_back({JsonString(line, "path"), JsonString(line, "build"), JsonString(line, "kind")});
    for (const Row& row : *rows) s.source_dirs.push_back(FolderOf(W(row.path)));
    return true;
}

// The install as a game can start from it: the cache, and the game folder
// (laid out in the home, or the PC folder played in place).
bool InstallThere() {
    return !HomeCacheDefault().empty() && (!HomeGameDefault().empty() || !HomeInPlaceFolder().empty());
}

}  // namespace

int PrepareRun(const std::wstring& given, const std::wstring& ini) {
    Step s;
    Progress(s, 0, "Checking your copy of the game");
    s.home = HomeDir();
    if (s.home.empty()) return Stop(s, kPrepareCannot, "The setup cannot find the folder of the game.");

    // bof3x.ini: ffmpeg= and cache=. No file: the defaults. A refusal of the
    // file (a retired language) is the start's to say, not the setup's.
    std::string why;
    ConfigLoad(ini, s.cfg, why);
    // second_rows=: a build of an install that holds the second-language rows
    // keeps them when the ini names no choice (ConfigSecondRowsDefault); a
    // first install gets none unless the ini asks (DIV-0156 as amended 2026-12-14).
    ConfigSecondRowsDefault(s.cfg, HomeCacheDefault());
    if (!s.cfg.cache.empty())
        Say(s, "Note: bof3x.ini names another cache folder (cache=). The setup builds the cache of this install.");

    s.rt = FindRuntime();
    if (!s.rt.error.empty()) return Stop(s, kPrepareNoImporter, U8(s.rt.error));
    // The release's Python is 64-bit in both Windows zips (L0-m M.1).
    if (Windows32Bit() && ToolSamePath(s.rt.python, LauncherDir() + ToolSep(L"\\runtime\\python\\python.exe")))
        return Stop(s, kPrepareNeeds64Bit,
                    "The setup of the game needs a 64-bit Windows. This Windows is 32-bit, and the setup's Python "
                    "cannot run on it.");

    // The importer's temp files (a language layer's game folder, up to 334 MB;
    // the build's records; L0-w W.3): RecompLauncher's temp folder for the
    // step, which it makes and removes; else a folder of this step's own in
    // the home, removed at the end.
    std::wstring tmp;
    if (!EnvString(L"RECOMPLAUNCHER").empty())
        for (const wchar_t* name : {L"TMPDIR", L"TEMP", L"TMP"})
            if (const std::wstring t = EnvString(name); !t.empty() && bof3::os::IsDirectoryW(t)) {
                tmp = t;
                break;
            }
    if (tmp.empty()) {
        s.own_tmp = s.home + kSep + L"setup-tmp";
        std::error_code ec;
        fs::remove_all(bof3::os::PathW(s.own_tmp), ec);
        fs::create_directories(bof3::os::PathW(s.own_tmp), ec);
        if (ec) {
            const std::wstring made = s.own_tmp;
            s.own_tmp.clear();
            return Stop(s, kPrepareCannot, "The setup cannot make the folder " + U8(made) + ". " + ec.message());
        }
        tmp = s.own_tmp;
    }
    s.said.push_back("temp folder: " + U8(tmp));   // setup.log only
    const std::wstring ffmpeg = FindFfmpeg(s.cfg);
    s.env = ImporterEnv(U8(ffmpeg));   // the ffmpeg found here is the one the importer uses
    for (const wchar_t* name : {L"TMPDIR", L"TEMP", L"TMP"}) s.env.push_back({name, tmp});

    // Python: started, new enough, with the packages (the Linux tarball holds
    // no Python; README.txt says how to make one).
    const Ran py = Run(s, true, {L"-c", kPythonCheck}, nullptr, false);
    if (const int end = PythonFailed(s, py)) return end;
    if (py.code == 3) {
        std::string version = "older";
        for (const std::string& line : py.lines)
            if (line.compare(0, 7, "python ") == 0) version = line.substr(7);
        return Stop(s, kPrepareNoImporter,
                    "The setup of the game needs Python 3.11 or newer. This Python is " + version + " (" +
                        U8(s.rt.python) + "). README.txt tells how to install Python.");
    }
    if (py.code != 0)
        return Stop(s, kPrepareNoImporter, "Python cannot run the setup (" + U8(s.rt.python) + "): " + LastLine(py));

    std::vector<Row> rows;
    bool changed = false;   // the list now has a release it did not have: the install is built again
    const std::wstring copy = CleanCopy(given);
    if (!copy.empty()) {
        s.source_dirs.push_back(FolderOf(copy));
        const bool file = bof3::os::IsFileW(copy), folder = !file && bof3::os::IsDirectoryW(copy);
        if (!file && !folder) return WrongInput(s, "The file or folder is not there. Choose your copy of the game again.");
        // RecompLauncher gives a disc's .bin when the input's label does not
        // name .cue (L0-i 1); the file names .cue, and the .cue is what the
        // importer reads with all its tracks.
        if (file && Lower(fs::path(bof3::os::PathW(copy)).extension().wstring()) == L".bin")
            return WrongInput(s, "This is a .bin file. Choose the .cue file of the disc. It is in the same folder.");

        const Ran id = Run(s, false, ImporterIdentifyArgs(s.home, copy), nullptr, true);
        if (const int end = PythonFailed(s, id)) return end;
        const std::string json = FirstJson(id);
        if (json.empty())
            return Stop(s, kPrepareBuildFailed, "The importer cannot check your copy of the game: " + LastLine(id));
        if (!JsonTrue(json, "ok")) {
            std::string reason = JsonString(json, "problem");
            // RecompLauncher can give the folder above the one picked (L0-i 1).
            if (folder)
                if (const std::string inside = GameFolderInside(copy); !inside.empty())
                    reason = "This folder holds the game folder \"" + inside + "\". Choose that folder.";
            return WrongInput(s, reason.empty() ? "This is not a copy of the game that the setup can use." : reason);
        }
        const std::string build = JsonString(json, "build"), kind = JsonString(json, "kind");
        Progress(s, 0.02, "Found: " + JsonString(json, "label"));

        if (!ListSources(s, &rows))
            return Stop(s, kPrepareBuildFailed, "The setup cannot read the list of copies of the game (sources.toml).");
        bool listed = false;
        std::wstring replaced;   // the same release at another path: the copy given takes its place
        for (const Row& row : rows) {
            if (ToolSamePath(W(row.path), copy)) listed = true;
            else if (row.build == build) replaced = W(row.path);
        }
        // A PSP disc alone needs ffmpeg for its sound effects, voices and logo
        // movie (player_sources.py run_setup); the step stops before it changes the list.
        bool psp_alone = kind == "psp";
        for (const Row& row : rows)
            if (!ToolSamePath(W(row.path), replaced) && row.kind != "psp") psp_alone = false;
        if (psp_alone && ffmpeg.empty())
            return Stop(s, kPrepareNeedsFfmpeg,
                        "A PSP disc needs the program ffmpeg for its sound and its movie, and the setup cannot find "
                        "ffmpeg. Install ffmpeg (https://ffmpeg.org/download.html), then set up the game again.");
        if (!listed) {
            if (!replaced.empty()) {
                const Ran rm = Run(s, false, ImporterRemoveArgs(s.home, replaced), nullptr, false);
                if (const int end = PythonFailed(s, rm)) return end;
                if (rm.code != 0)
                    return Stop(s, kPrepareBuildFailed, "The setup cannot change the list of copies of the game: " +
                                                             LastLine(rm));
                Progress(s, 0.03, "Your copy replaces the copy at " + U8(replaced));
            }
            std::string problem;
            bool added = false;
            const Ran add = Run(s, false, ImporterAddArgs(s.home, copy), nullptr, true);
            if (const int end = PythonFailed(s, add)) return end;
            for (const std::string& line : add.lines)
                if (IsJsonObject(line)) {
                    if (JsonTrue(line, "ok")) added = true;
                    else if (problem.empty()) problem = JsonString(line, "problem");
                }
            if (!added || add.code != 0)
                return WrongInput(s, problem.empty() ? "The setup cannot add your copy of the game: " + LastLine(add)
                                                     : problem);
            changed = replaced.empty();
            Progress(s, 0.04, "Added your copy to the list of copies of the game");
        }
    } else {
        if (!ListSources(s, &rows))
            return Stop(s, kPrepareBuildFailed, "The setup cannot read the list of copies of the game (sources.toml).");
        if (rows.empty())
            return Stop(s, kPrepareCannot, "No copy of the game was given, and the list of copies is empty. Choose "
                                           "your copy of the game.");
        bool psp_alone = true;
        for (const Row& row : rows)
            if (row.kind != "psp") psp_alone = false;
        if (psp_alone && ffmpeg.empty())
            return Stop(s, kPrepareNeedsFfmpeg,
                        "A PSP disc needs the program ffmpeg for its sound and its movie, and the setup cannot find "
                        "ffmpeg. Install ffmpeg (https://ffmpeg.org/download.html), then set up the game again.");
    }

    // The same copies and an install that this release would make the same
    // way: nothing to build (`stale`, docs/install-staleness.md, through the
    // check the window makes before it opens, with its stamp).
    if (!changed && InstallThere()) {
        Progress(s, 0.045, "Checking the game data");
        const StaleCheck check = SourcesCheckStale();
        if (!check.stale && check.error.empty()) {
            Progress(s, 1, "Already built");
            return Finish(s, kPrepareReady);
        }
        if (!check.error.empty()) Say(s, OneLine(check.error));
        if (check.stale) Progress(s, kChecked, "An older release built the game data. The setup builds the changed parts.");
    }

    Progress(s, kChecked, "Building the game data. This can take some minutes.");
    std::string error;
    bool done = false;
    // The importer says a part's percent about once a second: a line is said
    // when the part changes (ImporterLogPick), so this step's lines and
    // setup.log read as before with one line for each part, and the place of
    // the lines between moves the bar of the next line said.
    ImporterLogPick picked;
    const Ran built = Run(
        s, false, ImporterSetupArgs(s.home, std::wstring(), s.cfg.second_rows),
        [&](const std::string& line) {
            if (ImporterProgress p; ImporterProgressLine(line, true, &p)) {
                // The whole setup's part done (--permille), else the step's place.
                const double part =
                    p.permille >= 0 ? p.permille / 1000.0
                                    : static_cast<double>(std::min(p.done, p.total)) / static_cast<double>(p.total);
                const double place = kChecked + (kBuilt - kChecked) * part;
                if (const std::string said = picked.Take(p.what); !said.empty()) Progress(s, place, said);
                else Advance(s, place, p.what);
            } else if (line.compare(0, 6, "error ") == 0) {
                error = line.substr(6);
                Say(s, line);
            } else if (line.compare(0, 5, "done ") == 0) {
                done = true;
                s.said.push_back(line);   // setup.log only: the step's own end follows
            } else if (!line.empty()) {
                Say(s, line);
            }
        },
        true);
    if (const int end = PythonFailed(s, built)) return end;
    if (built.code != 0 || !done)
        return Stop(s, kPrepareBuildFailed,
                    error.empty() ? "The setup of the game data stopped with code " + std::to_string(built.code) +
                                        ". setup.log in the game's folder tells more."
                                  : "The setup of the game data stopped: " + error);
    if (!InstallThere())
        return Stop(s, kPrepareBuildFailed, "The setup ended, but the game data is not complete. Set up the game again.");
    // The window's check before Play, made now: its stamp lets Play start at once.
    Progress(s, kBuilt, "Checking the new game data");
    const StaleCheck check = SourcesCheckStale();
    if (check.stale)
        return Stop(s, kPrepareBuildFailed, "The setup ended, but the new game data is not current. Set up the game "
                                            "again.");
    if (!check.error.empty()) Say(s, OneLine(check.error));   // the window checks again before Play
    Progress(s, 1, "Ready to play");
    return Finish(s, kPrepareReady);
}

}  // namespace bof3x::ui
