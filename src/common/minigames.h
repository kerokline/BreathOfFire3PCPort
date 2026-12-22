// The minigames that a cheat can make impossible to fail (DIV-0188;
// docs/cheats.md section 7), one bit each, and the one text form of a choice
// of them: bof3x.ini's cheat.no_fail= and BOF3X_NO_FAIL. The launcher writes
// it and the game reads it, so both take it from here.
//
//   0                 none
//   1                 every one below (the only "on" before 2026-12-22, and
//                     what is written when every one is on)
//   rope,chop,...     those, by kMinigameWords
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace bof3x {

enum class Minigame : unsigned { kRope, kValve, kChop, kWell, kShisu, kCount };

inline constexpr unsigned kMinigameCount = static_cast<unsigned>(Minigame::kCount);
inline constexpr const char* kMinigameWords[kMinigameCount] = {"rope", "valve", "chop", "well", "shisu"};
inline constexpr unsigned kMinigamesAll = (1u << kMinigameCount) - 1;

constexpr unsigned MinigameBit(Minigame m) { return 1u << static_cast<unsigned>(m); }

// The bits `text` names. False, with `mask` as it was, for a text that is not
// one of the three forms: an empty one, or a word that names no minigame.
inline bool MinigamesParse(std::string_view text, unsigned* mask) {
    if (text == "0") return *mask = 0, true;
    if (text == "1") return *mask = kMinigamesAll, true;
    unsigned bits = 0;
    while (true) {
        const std::size_t comma = text.find(',');
        const std::string_view word = text.substr(0, comma);
        unsigned i = 0;
        while (i < kMinigameCount && word != kMinigameWords[i]) ++i;
        if (i == kMinigameCount) return false;
        bits |= 1u << i;
        if (comma == std::string_view::npos) break;
        text.remove_prefix(comma + 1);
    }
    *mask = bits;
    return true;
}

inline std::string MinigamesText(unsigned mask) {
    mask &= kMinigamesAll;
    if (mask == 0) return "0";
    if (mask == kMinigamesAll) return "1";
    std::string out;
    for (unsigned i = 0; i < kMinigameCount; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        if (!out.empty()) out += ',';
        out += kMinigameWords[i];
    }
    return out;
}

}  // namespace bof3x
