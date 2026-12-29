// The save editor's lists of names, read from the player's install: nothing
// here is in the repository or in the launcher (docs/save-editor-spec.md
// section 10). A language layer's FIRST.DAT holds the item and ability names
// as name chunks (kind 5, DIV-0008: tools/loc_build.py writes them,
// src/game/text/name_tables.cpp reads them), each tagged with the address of
// the table it fills.
#pragma once

#include <cstdint>
#include <string>

#include "launcher/save/block.h"

namespace bof3x::save {

// The tags of the six tables' chunks (launcher/exe_image.h ExeNameTableTags).
struct NameTags {
    std::uint32_t items, key_items, weapons, armour, accessories, abilities;
};

// One BOF3 name field as display text (never written back). A two-byte glyph
// code (high bit set) becomes '?', and 0x2A becomes '"'. When `require_alnum`
// is true, leading/trailing ASCII spaces are trimmed and a field with no ASCII
// letter or digit returns empty.
inline std::string DecodeGlyphName(const unsigned char* p, std::size_t max_bytes, bool require_alnum = false) {
    std::string out;
    out.reserve(max_bytes);
    bool letter = false;
    for (std::size_t i = 0; i < max_bytes && p[i]; ++i) {
        const unsigned char c = p[i];
        if (c & 0x80u) {
            out += '?';
            ++i;
            continue;
        }
        out += c == 0x2Au ? '"' : static_cast<char>(c);
        letter = letter || ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'));
    }
    if (!require_alnum) return out;
    if (!letter) return std::string();
    const std::size_t b = out.find_first_not_of(' ');
    const std::size_t e = out.find_last_not_of(' ');
    return b == std::string::npos ? std::string() : out.substr(b, e - b + 1);
}

// True for a language whose text the editor can show and write as letters: the
// Latin layers, where a letter is its ASCII byte.
bool LanguageIsLatin(const std::string& language);

// The names in `first_dat` (a language layer's FIRST.DAT). A file that is not
// there, or holds no name chunk, gives no names: the editor then shows numbers.
Names LoadNames(const std::wstring& first_dat, const NameTags& tags, bool latin);

// The reference names (data/save-names.tsv, which the build copies beside the
// launcher): masters, genes, formations, kinds of fish, chapters, areas and the
// areas' entrances, added to `names`. UTF-8, tab-separated, `#` lines are
// comments; the columns are `kind id name x z flags`, and any after them are
// the repository's own notes. A line the reader does not know is skipped; a
// file that is not there adds nothing, and the editor shows numbers.
void LoadReferenceNames(const std::wstring& tsv, Names& names);

}  // namespace bof3x::save
