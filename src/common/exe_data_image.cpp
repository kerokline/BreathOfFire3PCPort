// Pure in-memory data.toml / tables.toml parsing, validation, and base-table
// composition shared by src/hook/exe_image.cpp and src/launcher/exe_image.cpp.
#include "common/exe_data_image.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>

#include "common/sha256.h"

namespace bof3x::exe_data {

const ClassInfo* FindClass(const std::string& how) {
    for (const ClassInfo& c : kClasses)
        if (how == c.how) return &c;
    return nullptr;
}

bool ValidTableKey(const std::string& key) {
    return !key.empty() && key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos;
}

bool ParseDataToml(const std::string& text, DataToml& out, std::string& why, bool require_sha, bool require_bss_end) {
    out = DataToml{};
    bool in_image = true;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() >= 1024) {
            char msg[128];
            std::snprintf(msg, sizeof msg, "has a line of %u characters", static_cast<unsigned>(line.size()));
            why = msg;
            return false;
        }
        const char* p = line.c_str();
        while (*p == ' ') ++p;
        if (*p == '[' && p[1] != '0' && p[1] != '"' && p[1] != ']') {
            in_image = std::strcmp(p, "[image]") == 0;
            continue;
        }
        unsigned a = 0, b = 0;
        char s[80] = {}, from[256] = {};
        const int got = std::sscanf(p, "[0x%x, 0x%x, \"%63[^\"]\", \"%255[^\"]\"", &a, &b, s, from);
        if (std::strncmp(p, "accepted = [", 12) == 0) {
            out.has_accepted = true;
        } else if (std::sscanf(p, "[\"%63[^\"]\", 0x%x, 0x%x]", s, &a, &b) == 3) {
            if (!out.has_accepted) {
                why = "has an answer line outside its accepted list";
                return false;
            }
            out.accepted.push_back({a, b, s});
        } else if (got >= 3) {
            if (out.has_accepted) {
                why = "has a range after its accepted list";
                return false;
            }
            out.ranges.push_back({a, b, s, got == 4 ? from : ""});
        } else if (!in_image) {
            continue;
        } else if (std::sscanf(p, "va = 0x%x", &a) == 1) {
            out.va = a;
        } else if (std::sscanf(p, "size = %u", &a) == 1) {
            out.size = a;
        } else if (std::sscanf(p, "bss_end = 0x%x", &a) == 1) {
            out.bss_end = a;
        } else if (std::sscanf(p, "build = \"%63[^\"]\"", s) == 1) {
            out.build = s;
        } else if (std::sscanf(p, "file = \"%63[^\"]\"", s) == 1) {
            out.file = s;
        } else if (std::sscanf(p, "gaps = \"%63[^\"]\"", s) == 1) {
            out.gaps = s;
        } else if (std::sscanf(p, "sha256 = \"%79[^\"]\"", s) == 1) {
            out.sha256 = s;
        } else if (std::sscanf(p, "image_sha256 = \"%79[^\"]\"", s) == 1) {
            out.image_sha256 = s;
        }
    }
    if (!out.va || !out.size || (require_bss_end && !out.bss_end) || out.build.empty() || out.file.empty() ||
        out.ranges.empty() || out.file.find_first_of("\\/:") != std::string::npos ||
        (require_sha && out.sha256.size() != 64)) {
        why = "is not a data.toml tools/exe_tables.py wrote";
        return false;
    }
    return true;
}

bool ValidateRanges(const DataToml& im, std::string& why) {
    char msg[192];
    std::uint32_t covered = im.va;
    for (const Range& r : im.ranges) {
        if (r.lo != covered || r.hi <= r.lo || r.hi - im.va > im.size) {
            std::snprintf(msg, sizeof msg, "data.toml's ranges do not cover the image in order at 0x%X",
                          static_cast<unsigned>(r.lo));
            why = msg;
            return false;
        }
        if (!FindClass(r.how)) {
            std::snprintf(msg, sizeof msg, "data.toml range 0x%X has an unknown how \"%s\"",
                          static_cast<unsigned>(r.lo), r.how.c_str());
            why = msg;
            return false;
        }
        covered = r.hi;
    }
    if (covered != im.va + im.size) {
        std::snprintf(msg, sizeof msg, "data.toml's ranges end at 0x%X, not 0x%X", static_cast<unsigned>(covered),
                      static_cast<unsigned>(im.va + im.size));
        why = msg;
        return false;
    }
    return true;
}

bool ParseTableRows(const std::string& text, std::vector<TableRow>& out, std::string& why) {
    out.clear();
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const char* p = line.c_str();
        while (*p == ' ') ++p;
        unsigned a = 0, b = 0, c = 0, s = 0;
        char key[128] = {}, h[128] = {};
        if (std::sscanf(p, "[\"%127[^\"]\", 0x%x, 0x%x, %u, %u, \"%127[^\"]\"", key, &a, &b, &c, &s, h) != 6) continue;
        if (b <= a || !c || !s || static_cast<std::uint64_t>(c) * s != b - a || std::strlen(h) != 64) {
            why = std::string("the row of table ") + key + " is not one tools/exe_tables.py wrote";
            return false;
        }
        out.push_back({key, h, a, b, c, s});
    }
    if (out.empty()) {
        why = "no table rows";
        return false;
    }
    return true;
}

bool LayBaseTable(const TableRow& row, const std::vector<unsigned char>& body, const Range& r, unsigned char* img,
                  std::uint32_t va, std::string& why) {
    char msg[256];
    if (r.lo < row.lo || r.hi > row.hi || r.hi <= r.lo) {
        std::snprintf(msg, sizeof msg, "tables.toml has %s at 0x%X..0x%X, data.toml's file range is 0x%X..0x%X",
                      row.key.c_str(), static_cast<unsigned>(row.lo), static_cast<unsigned>(row.hi),
                      static_cast<unsigned>(r.lo), static_cast<unsigned>(r.hi));
        why = msg;
        return false;
    }
    if (body.size() != row.hi - row.lo) {
        std::snprintf(msg, sizeof msg, "%s.bin holds %u bytes, the table %u", row.key.c_str(),
                      static_cast<unsigned>(body.size()), static_cast<unsigned>(row.hi - row.lo));
        why = msg;
        return false;
    }
    std::string hex;
    if (!Sha256HexBytes(body.data(), body.size(), hex) || hex != row.sha256) {
        why = row.key + ".bin is not the file tables.toml's sha256 names";
        return false;
    }
    for (std::uint32_t a = r.lo; a < r.hi; ++a) {
        if (img[a - va]) {
            std::snprintf(msg, sizeof msg, "data.bin is not zero at 0x%X, inside the file range of %s",
                          static_cast<unsigned>(a), row.key.c_str());
            why = msg;
            return false;
        }
    }
    std::memcpy(img + (r.lo - va), body.data() + (r.lo - row.lo), r.hi - r.lo);
    return true;
}

bool ComposeBaseTables(const DataToml& im, std::vector<unsigned char>& bin, const ReadTableFileFn& read_file,
                       ComposeStats& stats, std::string& why) {
    stats = ComposeStats{};
    for (const Range& r : im.ranges) stats.files += r.how == "file";
    if (!stats.files) return true;

    std::vector<unsigned char> toml_bytes;
    if (!read_file("tables.toml", toml_bytes, why)) return false;
    const std::string toml_text(toml_bytes.begin(), toml_bytes.end());
    if (!ParseTableRows(toml_text, stats.rows, why)) {
        why = "tables.toml: " + why;
        return false;
    }

    std::unordered_map<std::string, const TableRow*> row_by_key;
    row_by_key.reserve(stats.rows.size());
    for (const TableRow& t : stats.rows) row_by_key[t.key] = &t;

    for (const Range& r : im.ranges) {
        if (r.how != "file") continue;
        const auto it = row_by_key.find(r.from);
        const TableRow* row = it == row_by_key.end() ? nullptr : it->second;
        if (!row || !ValidTableKey(r.from)) {
            char msg[256];
            std::snprintf(msg, sizeof msg,
                          "tables.toml has no row for the table \"%s\" that data.toml's range 0x%X..0x%X names",
                          r.from.c_str(), static_cast<unsigned>(r.lo), static_cast<unsigned>(r.hi));
            why = msg;
            return false;
        }
        std::vector<unsigned char> body;
        if (!read_file(r.from + ".bin", body, why)) return false;
        if (!LayBaseTable(*row, body, r, bin.data(), im.va, why)) return false;
        stats.bytes += r.hi - r.lo;
    }
    return true;
}

}  // namespace bof3x::exe_data
