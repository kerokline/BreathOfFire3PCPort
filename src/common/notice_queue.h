// The notice queue (docs/achievements-round.md stage D, step D-1): what the
// game shows the player that is not game content - an achievement's card, a
// short line, a small mark in a corner - held in order with its times.
//
// Not a RetroAchievements feature (D2 item 9): anything may post a notice,
// and `source` says whose it is. The queue decides what is shown and for how
// long; it draws nothing (step D-2 reads Shown, Progress and Challenges) and
// names no system: the caller gives the time, in real milliseconds from any
// monotonic clock, so the tests run it with times of their own.
//
// Two lanes:
//  - Messages (Card, BigCard, Line): one at a time, in the order posted, each
//    for its own time, with a short gap between two. More than kJoinOver cards
//    of one source waiting at once (a load that unlocks many) become one
//    Joined message that holds their count and their points.
//  - Marks (Progress, Challenge): shown at once and kept until hidden. One
//    Progress mark (a new one takes its place); one Challenge mark per id.
//    A Progress mark with the words its achievement showed last is not shown
//    again (a count that goes away and comes back, as when memory is loaded
//    again, makes the poster send it again).
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace bof3 {

enum class NoticeKind : std::uint8_t {
    Card,       // an unlock: picture, title, text, points
    BigCard,    // the set completed
    Line,       // a short line: signed in, offline, the set is ready
    Joined,     // made by the queue from waiting cards: count and points
    Progress,   // a mark: "12/30" on one achievement
    Challenge,  // a mark: a challenge is under way
};

struct Notice {
    NoticeKind kind = NoticeKind::Line;
    const char* what = "";     // a fixed word for the log ("unlock", "signed-in"); never from a server
    std::uint32_t id = 0;      // the poster's own number (an achievement's id); marks are matched by it
    std::string source;        // whose notice it is, as shown: "RetroAchievements"
    std::string title;
    std::string text;
    std::string image;         // a picture's file name in the poster's cache, or ""
    std::string image_dir;     // that cache's folder (UTF-8), or "": the draw step reads image_dir/image; not for a log
    std::uint32_t points = 0;  // a Joined notice: the sum
    std::uint32_t count = 1;   // a Joined notice: how many cards it holds
    bool named = false;        // the words name the player's account: a log gets `what` alone
};

enum class NoticeEvent : std::uint8_t {
    Show,        // a message is now the one shown
    Hide,        // its time ran out
    Join,        // waiting cards became one Joined message, or a card went into it (the notice is the Joined one)
    Drop,        // the lane was full: this waiting message is gone, never shown
    MarkShow,    // a mark is now shown
    MarkChange,  // a shown mark has new words
    MarkHide,
    MarkSame,    // a Progress mark with the words its id showed last: not shown
};

class NoticeQueue {
public:
    static constexpr std::uint32_t kCardMs = 5000;
    static constexpr std::uint32_t kBigCardMs = 8000;
    static constexpr std::uint32_t kLineMs = 4000;
    static constexpr std::uint32_t kJoinedMs = 5000;
    static constexpr std::uint32_t kGapMs = 250;       // nothing shown between two messages
    static constexpr std::size_t kJoinOver = 3;        // more waiting cards of one source than this are joined
    static constexpr std::size_t kWaitingMax = 32;     // messages waiting; past it the oldest waiting Line is dropped

    // How long a message of this kind is shown. 0 for a mark (until hidden).
    static std::uint32_t ShownMs(NoticeKind kind);

    // Every change, as it happens, for a log or a test. The notice is valid during the call only.
    using Listener = void (*)(NoticeEvent event, const Notice& notice, std::uint64_t now_ms, void* ud);
    void Listen(Listener fn, void* ud);

    // A Card, BigCard or Line joins the lane. False, and nothing done, for any other kind.
    bool Post(Notice notice, std::uint64_t now_ms);

    // A Progress or Challenge mark is shown, or a shown one (Challenge: the same id) gets new words.
    // A Progress mark whose words are the last ones shown for its source and id is not shown again
    // (true, and a MarkSame event). False, and nothing done, for any other kind.
    bool MarkShow(Notice notice, std::uint64_t now_ms);
    // The Progress mark (the id is not read), or the Challenge mark of this id, goes. Nothing if it is not shown.
    void MarkHide(NoticeKind kind, std::uint32_t id, std::uint64_t now_ms);

    // Once a frame or so: ends the shown message when its time is over and starts the next.
    void Advance(std::uint64_t now_ms);

    const Notice* Shown() const { return shown_ ? &*shown_ : nullptr; }
    std::uint64_t ShownAt() const { return shown_at_; }   // the time Advance started it; read with Shown()
    const Notice* Progress() const { return progress_ ? &*progress_ : nullptr; }
    const std::vector<Notice>& Challenges() const { return challenges_; }
    std::size_t Waiting() const { return waiting_.size(); }
    // Nothing shown, nothing waiting, no mark.
    bool Empty() const { return !shown_ && waiting_.empty() && !progress_ && challenges_.empty(); }

private:
    void Tell(NoticeEvent event, const Notice& notice, std::uint64_t now_ms) const;

    std::deque<Notice> waiting_;
    std::optional<Notice> shown_;
    std::uint64_t shown_at_ = 0;
    std::uint64_t free_at_ = 0;   // no message starts before this (the gap after the last one)
    std::optional<Notice> progress_;
    struct ProgressSeen {
        std::string source;
        std::uint32_t id;
        std::string text;
    };
    std::vector<ProgressSeen> progress_seen_;   // the last words shown for each achievement; one row an id, never removed
    std::vector<Notice> challenges_;
    Listener listener_ = nullptr;
    void* listener_ud_ = nullptr;
};

}  // namespace bof3
