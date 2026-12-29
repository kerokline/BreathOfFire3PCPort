// A badge picture's file name and its two forms, from the address
// RetroAchievements gives (docs/achievements-round.md stage D, step D-3).
// RetroAchievements names a badge's two forms "<BadgeName>.png" (unlocked)
// and "<BadgeName>_lock.png" (locked) at one address (D0). The address is a
// server's text: nothing of it reaches a file's path but a last part made of
// letters, digits, '_', '-' and '.', so it cannot name a folder.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace bof3 {

// The picture's file name: the address's last part, when the address is
// https, and the part is 5 to 64 of the characters above, does not start with
// a point and ends in ".png". Else empty: the picture is not fetched or read.
inline std::string BadgeFileOf(std::string_view url) {
    constexpr std::string_view kHttps = "https://", kPng = ".png";
    if (url.substr(0, kHttps.size()) != kHttps) return {};
    const std::size_t slash = url.rfind('/');
    if (slash == std::string_view::npos || slash < kHttps.size()) return {};
    const std::string_view name = url.substr(slash + 1);
    if (name.size() < 5 || name.size() > 64 || name.front() == '.') return {};
    if (name.substr(name.size() - kPng.size()) != kPng) return {};
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (!ok) return {};
    }
    return std::string(name);
}

// The address of the badge's other form: "..._lock.png" for "....png" and
// back. Empty when BadgeFileOf refuses the address.
inline std::string BadgeOtherForm(std::string_view url) {
    constexpr std::string_view kLock = "_lock.png", kPng = ".png";
    const std::string file = BadgeFileOf(url);
    if (file.empty()) return {};
    std::string other(url);
    if (file.size() >= kLock.size() && file.compare(file.size() - kLock.size(), kLock.size(), kLock) == 0) {
        if (file.size() == kLock.size()) return {};
        other.replace(other.size() - kLock.size(), kLock.size(), kPng);
    } else {
        if (file.size() + (kLock.size() - kPng.size()) > 64) return {};
        other.replace(other.size() - kPng.size(), kPng.size(), kLock);
    }
    return other;
}

}  // namespace bof3
