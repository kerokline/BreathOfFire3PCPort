// Where the notices are shown, or that they are off: the one setting of
// docs/achievements-round.md stage D, step D-4 (DIV-0256, DIV-0257). The
// launcher's ini key notices= and the game's BOF3X_NOTICES take the same
// words. No system calls.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace bof3x {

// The corner is the messages' (a card, a line). The marks are on the other
// side of the same edge, and the set's larger card is top-middle always.
enum class NoticePlace : std::uint8_t { kBottomLeft, kBottomRight, kTopLeft, kTopRight, kOff };

inline constexpr NoticePlace kNoticePlaceDefault = NoticePlace::kBottomLeft;
inline constexpr const char* kNoticePlaceWords[] = {"bottom-left", "bottom-right", "top-left", "top-right", "off"};
inline constexpr std::size_t kNoticePlaces = sizeof kNoticePlaceWords / sizeof kNoticePlaceWords[0];

// The place a word names. False, and `place` as it was, for any other word.
inline bool NoticePlaceOf(std::string_view word, NoticePlace* place) {
    for (std::size_t i = 0; i < kNoticePlaces; ++i) {
        if (word != kNoticePlaceWords[i]) continue;
        *place = static_cast<NoticePlace>(i);
        return true;
    }
    return false;
}

inline constexpr bool NoticePlaceTop(NoticePlace p) { return p == NoticePlace::kTopLeft || p == NoticePlace::kTopRight; }
inline constexpr bool NoticePlaceRight(NoticePlace p) { return p == NoticePlace::kBottomRight || p == NoticePlace::kTopRight; }

}  // namespace bof3x
