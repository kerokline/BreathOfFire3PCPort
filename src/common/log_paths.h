// Paths as a log shows them (docs/log-paths.md): a folder of the player's
// machine written short, so a log a player sends holds no account name and no
// full address. The install's home folder becomes {install} and the user's
// own folder becomes ~ :
//
//   C:\Users\Ann\Games\bof3x\cache\base\dat\FIRST.DAT  ->  {install}\cache\base\dat\FIRST.DAT
//   C:\Users\Ann\Discs\game.cue                        ->  ~\Discs\game.cue
//
// A log leaves the machine: a player attaches it to an issue, and a launcher
// that started the game can send its end with a report. What the log needs of
// a path is which file under which of our folders, not where the player keeps
// them.
//
// Header only and no heap: the game's log (src/hook/log.cpp) calls it on every
// line, the crash report's lines among them, and tools/os_host tests it.
#pragma once

#include <cstddef>
#include <cstring>

namespace bof3 {

// One folder and what a log line shows in its place. `to` is never longer
// than `from` (PathRuleFits): a line is changed where it lies.
struct PathRule {
    const char* from = nullptr;   // UTF-8, no trailing separator
    std::size_t from_len = 0;
    const char* to = nullptr;
    std::size_t to_len = 0;
};

// Whether a rule can be used: a folder at least as long as what stands in for
// it, and longer than a drive's root ("C:" or "/"), which is nobody's secret.
inline bool PathRuleFits(const PathRule& r) {
    return r.from && r.to && r.from_len >= r.to_len && r.from_len > 3;
}

namespace log_paths_detail {

inline bool IsSeparator(char c) { return c == '/' || c == '\\'; }

// One byte of a path against one byte of a rule: the two separators are one,
// and ASCII letters match in either case (a Windows path's case is not
// fixed; bytes above 0x7F must be equal).
inline bool SameByte(char a, char b) {
    if (IsSeparator(a) && IsSeparator(b)) return true;
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
    return a == b;
}

// A folder's name ends where a separator, the line or a mark that cannot be
// part of the same name follows: C:\Games\bof3 is not the start of
// C:\Games\bof3-old.
inline bool EndsName(const char* text, std::size_t len, std::size_t at) {
    if (at >= len) return true;
    const char c = text[at];
    return IsSeparator(c) || c == ' ' || c == '\r' || c == '\n' || c == '\t' || c == '"' || c == '\'' || c == ')' ||
           c == ']' || c == ',' || c == ';' || c == ':';
}

// Whether the byte before a place says the place is inside a longer path: a
// letter, a digit or a name's mark; and for a folder that starts with a
// separator (POSIX), another separator. Before a drive letter a separator is
// allowed: Windows' long form is \\?\C:\...
inline bool MidName(char before, bool rule_starts_with_separator) {
    const unsigned char c = static_cast<unsigned char>(before);
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.' ||
        c >= 0x80)
        return true;
    return rule_starts_with_separator && IsSeparator(before);
}

}  // namespace log_paths_detail

// Every place in text[0..len) where a rule's folder stands, replaced by what
// the rule shows; the rules in their order at each place, so the longer
// folder goes first (the install's home is often inside the user's folder).
// Returns the new length, never more than `len`. No terminator is read or
// written.
inline std::size_t ShortenPaths(char* text, std::size_t len, const PathRule* rules, std::size_t count) {
    using namespace log_paths_detail;
    std::size_t out = 0;
    std::size_t in = 0;
    while (in < len) {
        const PathRule* hit = nullptr;
        for (std::size_t k = 0; k < count && !hit; ++k) {
            const PathRule& r = rules[k];
            if (!PathRuleFits(r) || r.from_len > len - in) continue;
            // A folder starts a path: /home/ann is not the end of /mnt/home/ann.
            if (in > 0 && MidName(text[in - 1], IsSeparator(r.from[0]))) continue;
            std::size_t i = 0;
            while (i < r.from_len && SameByte(text[in + i], r.from[i])) ++i;
            if (i == r.from_len && EndsName(text, len, in + i)) hit = &r;
        }
        if (hit) {
            std::memcpy(text + out, hit->to, hit->to_len);   // out <= in and to_len <= from_len
            out += hit->to_len;
            in += hit->from_len;
        } else {
            text[out++] = text[in++];
        }
    }
    return out;
}

}  // namespace bof3
