// Pure in-memory parser, validator, and base-table composer for a cache's
// base/exe/ data image (data.toml, data.bin, tables/tables.toml, tables/*.bin).
// Shared by the engine's exe host (src/hook/exe_image.cpp) and the launcher's
// save-editor/table readers (src/launcher/exe_image.cpp).
//
// Layer 0 (common/): depends only on standard headers and common/sha256.h;
// callers perform all file I/O and pass memory buffers / read callbacks in.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace bof3x::exe_data {

// data.toml's classes (tools/exe_tables.py write_exe):
//   must_equal     bytes that must match BOF3.exe's .data after engine fills
//   held_in_image  bytes whose game values live in the composed base/exe image
//                  (as opposed to zeroed classes filled by the engine/layers)
struct ClassInfo {
  const char* how;
  bool must_equal;
  bool held_in_image;
};

inline constexpr std::size_t kClassCount = 15;
inline constexpr ClassInfo kClasses[kClassCount] = {
    {"exe", true, true},    {"map", false, true},     {"place", false, true},     {"table", false, true},
    {"widen", false, true}, {"rebuilt", true, true},  {"layout", true, true},     {"own", true, false},
    {"keys", true, false},  {"none", true, true},     {"language", false, false}, {"unread", false, false},
    {"gap", false, false},  {"pointer", true, false}, {"file", false, true},
};

// Returns the kClasses entry for `how`, or nullptr if unknown.
const ClassInfo* FindClass(const std::string& how);

struct Range {
  std::uint32_t lo = 0, hi = 0;
  std::string how, from;
};

// One row of data.toml's `accepted` list (recipes/exe-gaps-accepted.tsv).
struct Accepted {
  std::uint32_t lo = 0, hi = 0;
  std::string answer;
};

struct DataToml {
  std::uint32_t va = 0, size = 0, bss_end = 0;
  std::string build, file, gaps, sha256, image_sha256;
  std::vector<Range> ranges;
  bool has_accepted = false;  // true when `accepted = [` was present
  std::vector<Accepted> accepted;
};

// One row of base/exe/tables/tables.toml.
struct TableRow {
  std::string key, sha256;
  std::uint32_t lo = 0, hi = 0, count = 0, stride = 0;
};

// True when `key` is a non-empty tables.toml identifier ([a-z0-9_]+).
bool ValidTableKey(const std::string& key);

// Parses base/exe/data.toml text as tools/exe_tables.py writes it.
// Returns false with a reason in `why` on malformed input or missing required fields.
bool ParseDataToml(const std::string& text, DataToml& out, std::string& why, bool require_sha = false,
                   bool require_bss_end = true);

// Verifies that `im.ranges` cover [im.va, im.va + im.size) contiguously in
// ascending order and every range's `how` is in kClasses.
bool ValidateRanges(const DataToml& im, std::string& why);

// Parses base/exe/tables/tables.toml rows.
bool ParseTableRows(const std::string& text, std::vector<TableRow>& out, std::string& why);

// Validates `body` (size and SHA-256 against `row`), verifies `r` lies inside
// `row` and `img` is zero over `r`, and copies `r`'s slice of `body` into `img`
// (where `img[0]` corresponds to `va`).
bool LayBaseTable(const TableRow& row, const std::vector<unsigned char>& body, const Range& r, unsigned char* img,
                  std::uint32_t va, std::string& why);

// Reads a relative file under base/exe/tables/ (e.g. "tables.toml", "<key>.bin")
// into `out`, returning false with a reason in `why` on I/O failure.
using ReadTableFileFn =
    std::function<bool(const std::string& rel_name, std::vector<unsigned char>& out, std::string& why)>;

struct ComposeStats {
  std::vector<TableRow> rows;
  std::uint32_t files = 0;
  std::uint32_t bytes = 0;
};

// Lays every `file` range of `im` into `bin` from base/exe/tables/ using
// `read_file`. Images written before table files have zero `file` ranges and
// succeed immediately with `stats.files == 0`.
bool ComposeBaseTables(const DataToml& im, std::vector<unsigned char>& bin, const ReadTableFileFn& read_file,
                       ComposeStats& stats, std::string& why);

}  // namespace bof3x::exe_data
