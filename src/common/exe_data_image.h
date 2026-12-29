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

// data.toml's classes (tools/exe_tables.py write_exe), what the engine does
// with each in a disc-built image, and whether the bytes must then equal the
// PC's .data (the comparison when BOF3.exe is there too):
//   map, place, table, widen       copied (a disc's numbers may differ: logged)
//   file                           a tables.toml table: zero in data.bin, laid from tables\<key>.bin
//                                  by ComposeBaseTables before the copy; then as `table`
//   exe                            copied; must equal the file's when it is there (only a pc-zh image has it)
//   rebuilt, layout                copied; the PC's pointer by construction (must equal)
//   own                            filled by ExeOwn_Fill after the copy (must equal)
//   keys                           Key_TableDefault, written by Shell_MapDefaultKeys (must equal)
//   none                           zero; recipes/exe-gaps.tsv says the PC's are zero too (must equal)
//   language                       zero; a language layer's handlers write it, or ours read around it
//   unread                         zero; nothing the exe host runs reads it
//   gap                            zero where the PC has a value no disc carries: logged, each range
//                                  once with its answer from data.toml's `accepted` list; a gap with
//                                  no answer is a Fatal (BOF3X_EXEIMAGE_STRICT, StrictMode in src/hook/exe_image.cpp)
//   pointer                        a pointer word left unfilled: a Fatal (no disc build has one)
// held_in_image: the bytes in the image are the game's own values (what the
// launcher may read); the other classes are zero in it.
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

// One row of data.toml's `accepted` list (tools/exe_tables.py write_exe since
// the exe-gap round's group ST): the answer recipes/exe-gaps-accepted.tsv
// gives the `gap` range [lo, hi) - layer, port-own, unread or pending.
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

// tools/exe_tables.py cuts every tables.toml table that can be a file out of
// data.bin: the range is class `file`, zero in data.bin, `from` the table's
// key, and the bytes are base\exe\tables\<key>.bin, one row each in
// tables\tables.toml: ["key", 0xPC, 0xEND, count, stride, "sha256", "what it was"].
// ComposeBaseTables lays them back before anything else reads the image, so the
// bytes the engine maps are the ones the image held whole.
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
// DIV-0212 as amended 2026-11-11: a table with holes (tables.toml `holes`)
// has one `file` range for each run of it the file owns; the bytes between
// are another range's (a name the language layer writes) and are not laid,
// so only the range's own part of the file goes down.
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
