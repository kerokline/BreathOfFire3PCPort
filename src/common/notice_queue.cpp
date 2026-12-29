// common/notice_queue.h: the notice queue's two lanes.
#include "common/notice_queue.h"

#include <utility>

namespace bof3 {

std::uint32_t NoticeQueue::ShownMs(NoticeKind kind) {
    switch (kind) {
        case NoticeKind::Card: return kCardMs;
        case NoticeKind::BigCard: return kBigCardMs;
        case NoticeKind::Line: return kLineMs;
        case NoticeKind::Joined: return kJoinedMs;
        case NoticeKind::Progress:
        case NoticeKind::Challenge: return 0;
    }
    return 0;
}

void NoticeQueue::Listen(Listener fn, void* ud) {
    listener_ = fn;
    listener_ud_ = ud;
}

void NoticeQueue::Tell(NoticeEvent event, const Notice& notice, std::uint64_t now_ms) const {
    if (listener_) listener_(event, notice, now_ms, listener_ud_);
}

bool NoticeQueue::Post(Notice notice, std::uint64_t now_ms) {
    if (notice.kind != NoticeKind::Card && notice.kind != NoticeKind::BigCard && notice.kind != NoticeKind::Line) return false;
    if (notice.kind == NoticeKind::Card) {
        // A Joined message of this source already waits: the card goes into it.
        for (auto it = waiting_.rbegin(); it != waiting_.rend(); ++it) {
            if (it->kind != NoticeKind::Joined || it->source != notice.source) continue;
            it->count += 1;
            it->points += notice.points;
            Tell(NoticeEvent::Join, *it, now_ms);
            return true;
        }
        // Too many cards of this source wait: they and this one become one
        // Joined message, in the place of the first of them.
        std::size_t cards = 0;
        for (const Notice& w : waiting_) cards += w.kind == NoticeKind::Card && w.source == notice.source;
        if (cards >= kJoinOver) {
            Notice joined;
            joined.kind = NoticeKind::Joined;
            joined.what = notice.what;
            joined.source = notice.source;
            joined.count = 1;
            joined.points = notice.points;
            std::size_t first_idx = std::string::npos;
            for (auto it = waiting_.begin(); it != waiting_.end();) {
                if (it->kind != NoticeKind::Card || it->source != notice.source) {
                    ++it;
                    continue;
                }
                joined.count += 1;
                joined.points += it->points;
                if (first_idx != std::string::npos) {
                    it = waiting_.erase(it);
                } else {
                    first_idx = static_cast<std::size_t>(it - waiting_.begin());
                    ++it;
                }
            }
            if (first_idx != std::string::npos) {
                waiting_[first_idx] = std::move(joined);
                Tell(NoticeEvent::Join, waiting_[first_idx], now_ms);
            }
            return true;
        }
    }
    waiting_.push_back(std::move(notice));
    if (waiting_.size() > kWaitingMax) {
        // Full: the oldest waiting Line goes (a card is the player's own; a
        // line is news that newer lines replace). With no Line, the oldest message.
        auto drop = waiting_.begin();
        for (auto it = waiting_.begin(); it != waiting_.end(); ++it) {
            if (it->kind == NoticeKind::Line) {
                drop = it;
                break;
            }
        }
        const Notice gone = std::move(*drop);
        waiting_.erase(drop);
        Tell(NoticeEvent::Drop, gone, now_ms);
    }
    return true;
}

bool NoticeQueue::MarkShow(Notice notice, std::uint64_t now_ms) {
    if (notice.kind == NoticeKind::Progress) {
        ProgressSeen* seen = nullptr;
        for (ProgressSeen& row : progress_seen_) {
            if (row.id == notice.id && row.source == notice.source) {
                seen = &row;
                break;
            }
        }
        if (seen && seen->text == notice.text) {
            Tell(NoticeEvent::MarkSame, notice, now_ms);
            return true;
        }
        if (seen) seen->text = notice.text;
        else progress_seen_.push_back({notice.source, notice.id, notice.text});
        const bool change = progress_.has_value();
        progress_ = std::move(notice);
        Tell(change ? NoticeEvent::MarkChange : NoticeEvent::MarkShow, *progress_, now_ms);
        return true;
    }
    if (notice.kind != NoticeKind::Challenge) return false;
    for (Notice& c : challenges_) {
        if (c.id != notice.id) continue;
        c = std::move(notice);
        Tell(NoticeEvent::MarkChange, c, now_ms);
        return true;
    }
    challenges_.push_back(std::move(notice));
    Tell(NoticeEvent::MarkShow, challenges_.back(), now_ms);
    return true;
}

void NoticeQueue::MarkHide(NoticeKind kind, std::uint32_t id, std::uint64_t now_ms) {
    if (kind == NoticeKind::Progress) {
        if (!progress_) return;
        const Notice gone = std::move(*progress_);
        progress_.reset();
        Tell(NoticeEvent::MarkHide, gone, now_ms);
        return;
    }
    if (kind != NoticeKind::Challenge) return;
    for (auto it = challenges_.begin(); it != challenges_.end(); ++it) {
        if (it->id != id) continue;
        const Notice gone = std::move(*it);
        challenges_.erase(it);
        Tell(NoticeEvent::MarkHide, gone, now_ms);
        return;
    }
}

void NoticeQueue::Advance(std::uint64_t now_ms) {
    if (shown_ && now_ms >= shown_at_ && now_ms - shown_at_ >= ShownMs(shown_->kind)) {
        const Notice gone = std::move(*shown_);
        shown_.reset();
        free_at_ = now_ms + kGapMs;
        Tell(NoticeEvent::Hide, gone, now_ms);
    }
    if (!shown_ && !waiting_.empty() && now_ms >= free_at_) {
        shown_ = std::move(waiting_.front());
        waiting_.pop_front();
        shown_at_ = now_ms;
        Tell(NoticeEvent::Show, *shown_, now_ms);
    }
}

}  // namespace bof3
