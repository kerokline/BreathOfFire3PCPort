#include "common/dat_reader.h"
#include "common/strto32.h"
#include "launcher/launcher_io.h"
#include "launcher/save/names.h"

#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bof3x::save {

namespace {

constexpr std::size_t kNameBytes = 16;

}  // namespace

bool LanguageIsLatin(const std::string& language) {
    return language.compare(0, 2, "en") == 0 || language.compare(0, 2, "fr") == 0 || language.compare(0, 2, "de") == 0;
}

Names LoadNames(const std::wstring& first_dat, const NameTags& tags, bool latin) {
    Names names;
    names.latin = latin;
    if (!latin) return names;   // the other installs' glyph codes are not letters the editor can show
    std::string b;
    if (!ReadWhole(first_dat, b)) return names;
    // A .DAT is a flat run of chunks (docs/DAT_CONTAINER.md section 1).
    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(b.data()), b.size());
    bof3::dat::WalkChunks(bytes, [&](const bof3::dat::ChunkHeader& hdr, std::span<const std::uint8_t> payload) {
        if (hdr.kind != 5 || payload.size() % kNameBytes != 0) return;
        std::vector<std::string>* to = nullptr;
        std::size_t first = 0;
        if (hdr.tag == tags.items) to = &names.item[0];
        else if (hdr.tag == tags.weapons) to = &names.item[1];
        else if (hdr.tag == tags.armour) to = &names.item[2];
        else if (hdr.tag == tags.accessories) to = &names.item[3];
        else if (hdr.tag == tags.key_items) to = &names.key;
        else if (hdr.tag == tags.abilities) to = &names.ability, first = 1;
        if (to) {
            to->assign(first, std::string());
            for (std::size_t i = 0; i < payload.size() / kNameBytes; ++i)
                to->push_back(DecodeGlyphName(payload.data() + i * kNameBytes, kNameBytes));
        }
    });
    return names;
}

void LoadReferenceNames(const std::wstring& tsv, Names& names) {
    ForEachTsvRow(tsv, [&](const std::vector<std::string_view>& col) {
        if (col.size() < 3 || col[1].empty() || col[2].empty()) return;
        const std::string id_s(col[1]);
        char* end = nullptr;
        const auto id = bof3::StrToUL32(id_s.c_str(), &end, 0);
        if (*end) return;
        const std::string_view kind = col[0];
        std::map<unsigned, std::string>* to = kind == "master" ? &names.master
                                              : kind == "gene" ? &names.gene
                                              : kind == "formation" ? &names.formation
                                              : kind == "fish" ? &names.fish
                                              : kind == "chapter" ? &names.chapter
                                              : kind == "area" ? &names.area
                                              : nullptr;
        if (to) {
            (*to)[static_cast<unsigned>(id)] = std::string(col[2]);
        } else if (kind == "entrance" && col.size() >= 5 && !col[3].empty() && !col[4].empty()) {
            Names::Entrance e{static_cast<unsigned>(id), std::string(col[2]), 0.0, 0.0, -1};
            const std::string sx(col[3]), sz(col[4]);
            char* ex = nullptr;
            char* ez = nullptr;
            e.x = std::strtod(sx.c_str(), &ex);
            e.z = std::strtod(sz.c_str(), &ez);
            if (*ex || *ez) return;
            if (col.size() >= 6 && !col[5].empty()) {
                const std::string sf(col[5]);
                e.flags = static_cast<int>(bof3::StrToL32(sf.c_str(), nullptr, 0)) & 0xFF;
            }
            names.entrances.push_back(std::move(e));
        }
    });
}

}  // namespace bof3x::save
