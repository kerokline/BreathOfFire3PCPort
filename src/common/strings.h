// Pure leaf ASCII string, trimming, splitting, and token-search helpers.
// Zero OS, hook, game, render, audio, input, launcher, or SDL dependencies.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace bof3::strings {

inline std::string_view TrimView(std::string_view s, std::string_view ws = " \t\r\n") noexcept {
    const std::size_t b = s.find_first_not_of(ws);
    if (b == std::string_view::npos) return std::string_view();
    const std::size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

inline std::string Trim(std::string_view s, std::string_view ws = " \t\r\n") {
    return std::string(TrimView(s, ws));
}

constexpr inline unsigned char AsciiLower(unsigned char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
}

inline std::string AsciiLower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(AsciiLower(static_cast<unsigned char>(c)));
    return out;
}

inline bool EqualsNoCase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (AsciiLower(static_cast<unsigned char>(a[i])) != AsciiLower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

inline bool StartsWith(std::string_view s, std::string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

inline bool EndsWith(std::string_view s, std::string_view suffix) noexcept {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// Zero-alloc token visitor for delimited lists. Visits empty segments too so
// validators can reject "a,,b" or trailing ",".
template <typename Fn>
inline void ForEachToken(std::string_view s, std::string_view delims, Fn&& fn) {
    std::size_t at = 0;
    for (;;) {
        const std::size_t end = s.find_first_of(delims, at);
        if (end == std::string_view::npos) {
            fn(s.substr(at));
            return;
        }
        fn(s.substr(at, end - at));
        at = end + 1;
    }
}

template <typename Fn>
inline void ForEachComma(std::string_view s, Fn&& fn) {
    ForEachToken(s, ",", fn);
}

inline std::vector<std::string> SplitComma(std::string_view s, bool skip_empty = true) {
    std::vector<std::string> out;
    ForEachComma(s, [&](std::string_view tok) {
        if (!skip_empty || !tok.empty()) out.emplace_back(tok);
    });
    return out;
}

// Splits on '\n' and strips one trailing '\r'. A trailing newline does not add
// a final empty line.
inline std::vector<std::string> SplitLines(std::string_view s) {
    std::vector<std::string> lines;
    std::size_t at = 0;
    while (at < s.size()) {
        std::size_t end = s.find('\n', at);
        const bool has_nl = end != std::string_view::npos;
        if (!has_nl) end = s.size();
        std::string_view line = s.substr(at, end - at);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        lines.emplace_back(line);
        if (!has_nl) break;
        at = end + 1;
    }
    return lines;
}

inline bool ListContains(std::string_view list, std::string_view target,
                         std::string_view delims = ",; \t\r\n", bool ignore_case = true) noexcept {
    bool found = false;
    ForEachToken(list, delims, [&](std::string_view tok) {
        if (found || tok.empty()) return;
        if (ignore_case ? EqualsNoCase(tok, target) : tok == target) found = true;
    });
    return found;
}

}  // namespace bof3::strings
