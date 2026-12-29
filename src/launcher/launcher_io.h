// Shared I/O, environment, path, string, TSV, and log-shortening helpers for
// src/launcher/ (settings, save editor, UI pages). Header-only over the OS seam
// (src/os/) and common/log_paths.h so launcher_host compiles it with no extra
// translation unit.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "common/log_paths.h"
#include "os/env.h"
#include "os/wide_file.h"
#include "os/wide_text.h"

namespace bof3x {

inline constexpr wchar_t kPathSep = static_cast<wchar_t>(std::filesystem::path::preferred_separator);
inline constexpr bool kWindowsNames = kPathSep == L'\\';

// A path fragment written with backslashes ("\\opt\\"), converted to the host's
// preferred separator (unchanged on Windows, '/' on POSIX).
inline std::wstring JoinSep(const wchar_t* part) {
  std::wstring s(part);
  if constexpr (!kWindowsNames) {
    for (wchar_t& c : s) {
      if (c == L'\\') c = kPathSep;
    }
  }
  return s;
}

// Outcome of ReadWholeBytes / ReadWhole when callers distinguish open, size,
// and read failures (for example JukeReadWhole's fatal messages).
enum class ReadStatus { kOk, kOpenFailed, kBadSize, kReadFailed };

// Reads an entire file into a contiguous byte container (std::string or
// std::vector<std::uint8_t>). When `max_bytes > 0`, rejects files larger than
// `max_bytes` (or unreadable size) with ReadStatus::kBadSize.
template <typename ByteSeq>
inline ReadStatus ReadWholeStatus(const std::wstring& path, ByteSeq& out, std::uint64_t max_bytes = 0,
                                  bool others_may_write = true) {
  bof3::os::ScopedInFile f(bof3::os::InOpenW(path, others_may_write));
  if (!f) return ReadStatus::kOpenFailed;
  std::uint64_t size = 0;
  const bool have_size = bof3::os::InSize(f.get(), &size);
  if (max_bytes > 0 && (!have_size || size > max_bytes)) return ReadStatus::kBadSize;
  out.clear();
  if (have_size && size > 0) {
    out.resize(static_cast<std::size_t>(size));
    std::size_t have = 0;
    while (have < out.size()) {
      const std::uint64_t rem = out.size() - have;
      const std::uint32_t want = rem > 0x40000000ull ? 0x40000000u : static_cast<std::uint32_t>(rem);
      std::uint32_t got = 0;
      if (!bof3::os::InRead(f.get(), out.data() + have, want, &got)) return ReadStatus::kReadFailed;
      if (got == 0) break;
      have += got;
    }
    if (max_bytes > 0 && have != out.size()) return ReadStatus::kReadFailed;
    out.resize(have);
    return ReadStatus::kOk;
  }
  char buf[4096];
  for (;;) {
    std::uint32_t got = 0;
    if (!bof3::os::InRead(f.get(), buf, sizeof buf, &got)) return ReadStatus::kReadFailed;
    if (got == 0) break;
    out.insert(out.end(), buf, buf + got);
  }
  return ReadStatus::kOk;
}

inline bool ReadWhole(const std::wstring& path, std::string& out) {
  return ReadWholeStatus(path, out) == ReadStatus::kOk;
}

inline std::string ReadWhole(const std::wstring& path) {
  std::string out;
  if (!ReadWhole(path, out)) return std::string();
  return out;
}

// Reads a wide environment variable into `out`, returning false if unset or if
// the read failed.
inline bool ReadEnvW(const wchar_t* name, std::wstring& out) {
  const std::uint32_t need = bof3::os::GetEnvW(name, nullptr, 0);
  if (need == 0) return false;
  out.assign(need, L'\0');
  const std::uint32_t got = bof3::os::GetEnvW(name, out.data(), need);
  if (got == 0 || got >= need) {
    out.clear();
    return false;
  }
  out.resize(got);
  return true;
}

inline std::wstring EnvW(const wchar_t* name) {
  std::wstring out;
  ReadEnvW(name, out);
  return out;
}

// Narrow environment variable lookup; returns empty string when unset.
inline std::string EnvString(const char* name) {
  const std::uint32_t need = bof3::os::GetEnv(name, nullptr, 0);
  if (need == 0) return std::string();
  std::string out(need, '\0');
  const std::uint32_t got = bof3::os::GetEnv(name, out.data(), need);
  if (got == 0 || got >= need) return std::string();
  out.resize(got);
  return out;
}

inline std::string_view TrimView(std::string_view s) noexcept {
  const std::size_t b = s.find_first_not_of(" \t");
  if (b == std::string_view::npos) return std::string_view();
  const std::size_t e = s.find_last_not_of(" \t");
  return s.substr(b, e - b + 1);
}

inline std::string Trim(std::string_view s) {
  return std::string(TrimView(s));
}

// Splits on '\n' and strips one trailing '\r'. A trailing newline does not add
// a final empty line (important for BOF3.CFG's line count).
inline std::vector<std::string> SplitLines(std::string_view text) {
  std::vector<std::string> lines;
  std::size_t at = 0;
  while (at < text.size()) {
    std::size_t end = text.find('\n', at);
    const bool has_nl = end != std::string_view::npos;
    if (!has_nl) end = text.size();
    std::string_view line = text.substr(at, end - at);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    lines.emplace_back(line);
    if (!has_nl) break;
    at = end + 1;
  }
  return lines;
}

// Zero-alloc token visitor for delimited lists. Visits empty segments too so
// validators (ConfigOptValid, ConfigPspValid) can reject "a,,b" or trailing ",".
template <typename Fn>
inline void ForEachToken(std::string_view s, std::string_view seps, Fn&& fn) {
  std::size_t at = 0;
  for (;;) {
    const std::size_t end = s.find_first_of(seps, at);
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
  ForEachToken(s, ",", std::forward<Fn>(fn));
}

inline std::vector<std::string> SplitComma(std::string_view s, bool skip_empty = true) {
  std::vector<std::string> out;
  ForEachComma(s, [&out, skip_empty](std::string_view tok) {
    if (!skip_empty || !tok.empty()) out.emplace_back(tok);
  });
  return out;
}

// Reads a UTF-8 TSV file and invokes `fn(cols)` per row. Skips blank lines and
// '#' comment lines when `skip_comments` is true; removes a leading UTF-8 BOM
// when `strip_bom` is true.
template <typename Fn>
inline bool ForEachTsvRow(const std::wstring& path, Fn&& fn, bool skip_comments = true, bool strip_bom = false) {
  std::string text;
  if (!ReadWhole(path, text)) return false;
  if (strip_bom && text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
    text.erase(0, 3);
  }
  std::vector<std::string_view> cols;
  std::size_t at = 0;
  while (at < text.size()) {
    std::size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    std::string_view line(text.data() + at, end - at);
    at = end + 1;
    while (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (skip_comments && (line.empty() || line.front() == '#')) continue;
    cols.clear();
    ForEachToken(line, "\t", [&cols](std::string_view col) { cols.push_back(col); });
    fn(cols);
  }
  return true;
}

// Path-shortening rules and timestamp helper shared by launcher logs
// (ui/main.cpp WriteRefusalLog and ui/prepare.cpp WriteLog).
struct ShortLogWriter {
  std::vector<std::pair<std::string, std::string>> rules;

  bool Shortened() const noexcept { return !rules.empty(); }

  void AddRule(std::string from, const char* to) {
    if (from.empty()) return;
    while (from.size() > 3 && (from.back() == '\\' || from.back() == '/')) from.pop_back();
    rules.emplace_back(std::move(from), to);
  }

  void Build(const std::string& root, const char* root_label, const std::vector<std::string>& extra_sources = {}) {
    rules.clear();
    if (EnvString("BOF3X_LOG_PATHS") == "full") return;
    AddRule(root, root_label);
    for (const std::string& dir : extra_sources) AddRule(dir, "{sources}");
    const std::wstring user = EnvW(kWindowsNames ? L"USERPROFILE" : L"HOME");
    if (!user.empty()) AddRule(bof3::os::Utf8OfWide(user), "~");
    std::stable_sort(rules.begin(), rules.end(),
                     [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
  }

  std::string Shorten(std::string line) const {
    if (rules.empty()) return line;
    std::vector<bof3::PathRule> r;
    r.reserve(rules.size());
    for (const auto& [from, to] : rules) r.push_back({from.c_str(), from.size(), to.c_str(), to.size()});
    line.resize(bof3::ShortenPaths(line.data(), line.size(), r.data(), r.size()));
    return line;
  }

  static std::string Timestamp() {
    char when[32] = "";
    const std::time_t now = std::time(nullptr);
    if (const std::tm* t = std::localtime(&now)) std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", t);
    return when;
  }
};

}  // namespace bof3x
