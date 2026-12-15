// launcher/ui/tool_run.h, "The importer's commands": setup's command line and
// the reading of its progress lines (docs/install-sources.md 4). The standard
// library only, so tools/launcher_host's config_tests link this file alone.
#include "launcher/ui/tool_run.h"

#include <cstddef>

namespace bof3x::ui {

namespace {

bool Digit(char c) { return c >= '0' && c <= '9'; }

// A number of digits at `at`, then a space or the line's end; `at` moves past
// the spaces after it. False, `at` not moved: no such number (or more than
// nine digits, which no step and no permille has).
bool Number(const std::string& line, std::size_t* at, unsigned* value) {
    std::size_t i = *at;
    unsigned v = 0;
    while (i < line.size() && Digit(line[i]) && i - *at < 9) v = v * 10 + static_cast<unsigned>(line[i++] - '0');
    if (i == *at || (i < line.size() && line[i] != ' ')) return false;
    while (i < line.size() && line[i] == ' ') ++i;
    *at = i;
    *value = v;
    return true;
}

}  // namespace

std::vector<std::wstring> ImporterSetupArgs(const std::wstring& home, const std::wstring& in_place,
                                            bool second_rows) {
    std::vector<std::wstring> args = {L"setup", L"--home", home, L"--json-progress", L"--permille"};
    if (!in_place.empty()) {
        args.push_back(L"--game-in-place");
        args.push_back(in_place);
    }
    if (second_rows) args.push_back(L"--second-rows");
    return args;
}

bool ImporterProgressLine(const std::string& line, bool permille, ImporterProgress* out) {
    if (line.compare(0, 9, "progress ") != 0) return false;
    std::size_t at = 9;
    unsigned done = 0, total = 0, part = 0;
    if (!Number(line, &at, &done) || !Number(line, &at, &total) || total == 0) return false;
    int got = -1;
    if (permille && Number(line, &at, &part)) {
        if (part > 1000) return false;
        got = static_cast<int>(part);
    }
    out->done = done;
    out->total = total;
    out->permille = got;
    out->what = line.substr(at);
    return true;
}

std::string ImporterProgressStem(const std::string& what) {
    const std::size_t n = what.size();
    if (n < 2 || what.compare(n - 2, 2, " %") != 0) return what;
    std::size_t i = n - 2;
    while (i > 0 && Digit(what[i - 1])) --i;
    if (i == n - 2 || i < 2) return what;   // no digits, or nothing before them
    if ((what[i - 2] == ',' || what[i - 2] == ':') && what[i - 1] == ' ') return what.substr(0, i - 2);
    return what;
}

std::string ImporterLogPick::Take(const std::string& what) {
    std::string stem = ImporterProgressStem(what);
    if (stem.empty() || stem == last) return std::string();
    last = stem;
    return stem;
}

}  // namespace bof3x::ui
