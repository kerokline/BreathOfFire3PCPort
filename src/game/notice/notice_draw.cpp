// The notices' pictures (docs/achievements-round.md stage D, step D-2): what
// the notice queue shows now, each as one opaque picture for the renderer's
// overlay (render/render_common.h) - a panel, text in Droid Sans, a badge.
//
// Sizes are in points, 1/720 of the height of the game's picture on the
// window, so a card takes the same part of the picture at every window size
// and its letters are drawn at the window's own pixels. A picture is made
// again only when its words or the size change. Called by the present, on
// the render stack and the loop's thread.
//
// The badge is a plain star until step D-3 reads the pictures from the cache.
#include "game/notice/notice_draw.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/notice/notice.h"
#include "game/notice/picture_file.h"
#include "hook/log.h"
#include "os/clock.h"
#include "render/render_common.h"
#include "render/text_face.h"

namespace bof3 {

namespace {

using render::Canvas;
using render::U;

// The look's first values, for the owner to tune from captures (D2 item 5).
// A colour from its three parts, not one six-digit hex number: a number of that
// shape reads as an address of the image (tools/reloc_census.py; CLAUDE.md rule 3).
constexpr std::uint32_t Rgb(unsigned r, unsigned g, unsigned b) { return (r << 16) | (g << 8) | b; }
constexpr std::uint32_t kPanel = Rgb(28, 32, 41), kEdge = Rgb(86, 96, 120), kEdgeBig = Rgb(233, 195, 73);
constexpr std::uint32_t kTitle = Rgb(255, 255, 255), kText = Rgb(201, 206, 216), kDim = Rgb(142, 150, 166), kGold = Rgb(233, 195, 73);
constexpr std::uint32_t kTile = Rgb(43, 49, 64), kStarDim = Rgb(154, 163, 181);
constexpr float kMargin = 12;        // from the picture's edge, points
constexpr float kPad = 10;           // inside a panel
constexpr float kBadge = 64;         // RetroAchievements' badge is 64 x 64
constexpr float kSmallBadge = 28;    // a mark's
constexpr float kTitlePt = 22, kBigTitlePt = 26, kTextPt = 15, kFootPt = 12, kLinePt = 16, kLabelPt = 11, kMarkPt = 18;
constexpr float kTextMin = 220, kTextMax = 380, kLineMax = 520;   // a text column's width
constexpr float kAlpha = 0.95f, kMarkAlpha = 0.9f;
constexpr std::uint32_t kFadeInMs = 200, kFadeOutMs = 300;
constexpr float kLeastScale = 0.5f;  // under a 360-line picture the letters stay this size

struct Slot {
    Canvas canvas;
    std::string key;   // what the canvas holds: made again when this changes
    U version = 0;
};
Slot g_slot[render::kOverlaySlots];   // 0: the message, 1: the progress mark, 2: the challenge marks

int Px(float pt, float s) {
    const int v = static_cast<int>(std::lround(pt * s));
    return v < 1 ? 1 : v;
}

std::string Points(std::uint32_t n) { return n == 1 ? "1 point" : std::to_string(n) + " points"; }

// `text` in at most `lines` lines of `width` pixels, cut at spaces; what does
// not fit the last line ends in three points.
std::vector<std::string> Wrap(const std::string& text, float px, float width, unsigned lines) {
    std::vector<std::string> out;
    std::string rest = text;
    while (!rest.empty() && out.size() < lines) {
        if (render::TextWidth(rest, px) <= width) {
            out.push_back(rest);
            break;
        }
        if (out.size() + 1 == lines) {
            const float dots = render::TextWidth("...", px);
            std::string cut = rest.substr(0, render::TextFit(rest, px, width - dots));
            while (!cut.empty() && cut.back() == ' ') cut.pop_back();
            out.push_back(cut + "...");
            break;
        }
        std::size_t fit = render::TextFit(rest, px, width);
        if (fit == 0) break;   // not one letter fits: nothing more to draw
        std::size_t at = rest.rfind(' ', fit);
        if (at == std::string::npos || at == 0) at = fit;   // one long word: cut it
        out.push_back(rest.substr(0, at));
        rest.erase(0, at);
        while (!rest.empty() && rest.front() == ' ') rest.erase(0, 1);
    }
    return out;
}

void Panel(Canvas& c, int w, int h, float s, std::uint32_t edge) {
    c.Reset(static_cast<unsigned>(w), static_cast<unsigned>(h), kPanel);
    c.Frame(0, 0, w, h, Px(1.5f, s), edge);
}

// The pictures read from a poster's cache (step D-3), by path. A file that
// was not there is tried again only after Notice_PicturesChanged: `tried` is
// the count it was last tried at. At most kPicturesKept are held (a set has
// 192; one is 16 KB): past that the table is emptied and read again as needed.
struct Kept {
    render::PictureFile file;
    bool there = false;
    unsigned tried = 0;
};
std::map<std::string, Kept> g_pictures;
constexpr std::size_t kPicturesKept = 256;

const render::PictureFile* PictureOf(const Notice& n) {
    if (n.image.empty() || n.image_dir.empty()) return nullptr;
    const std::string path = n.image_dir + "/" + n.image;
    const unsigned count = Notice_PictureCount();
    auto it = g_pictures.find(path);
    if (it != g_pictures.end() && (it->second.there || it->second.tried == count)) return it->second.there ? &it->second.file : nullptr;
    if (it == g_pictures.end()) {
        if (g_pictures.size() >= kPicturesKept) g_pictures.clear();
        it = g_pictures.emplace(path, Kept{}).first;
    }
    it->second.tried = count;
    it->second.there = render::PictureRead(path, kTile, &it->second.file);
    return it->second.there ? &it->second.file : nullptr;
}

// What a slot's key says of a notice's picture: made again when the file comes.
const char* PictureKey(const Notice& n) { return PictureOf(n) ? "|p" : "|s"; }

// The badge's place: the notice's picture from its poster's cache, or a tile
// and a star while the cache does not hold it.
void Badge(Canvas& c, int x, int y, int side, std::uint32_t star, const Notice* n = nullptr) {
    c.Fill(x, y, side, side, kTile);
    const render::PictureFile* p = n ? PictureOf(*n) : nullptr;
    if (p) c.Picture(x, y, side, side, p->bgrx.data(), p->w, p->h);
    else c.Star(x, y, side, star);
}

// A card: badge left; title, up to two lines of text, and a foot line right.
void MakeCard(Canvas& c, const Notice& n, float s, float room, bool big) {
    const float title_px = (big ? kBigTitlePt : kTitlePt) * s, text_px = kTextPt * s, foot_px = kFootPt * s;
    const int pad = Px(kPad, s), badge = Px(kBadge, s), gap = Px(12, s);
    float col_max = kTextMax * s;
    if (col_max > room - 2 * pad - badge - gap) col_max = room - 2 * pad - badge - gap;
    const std::vector<std::string> title = Wrap(n.title, title_px, col_max, 1);
    const std::vector<std::string> text = Wrap(n.text, text_px, col_max, 2);
    std::string foot = n.source;
    if (n.points) foot += "  \xC2\xB7  " + Points(n.points);
    float col = kTextMin * s;
    for (const std::string& line : title) col = std::fmax(col, render::TextWidth(line, title_px));
    for (const std::string& line : text) col = std::fmax(col, render::TextWidth(line, text_px));
    col = std::fmax(col, render::TextWidth(foot, foot_px));
    if (col > col_max) col = col_max;
    const render::TextMetrics tm = render::TextMetricsAt(title_px), xm = render::TextMetricsAt(text_px), fm = render::TextMetricsAt(foot_px);
    const float lines_h = tm.line + xm.line * static_cast<float>(text.size()) + 4 * s + fm.line;
    const int inner = static_cast<int>(std::ceil(std::fmax(lines_h, static_cast<float>(badge))));
    const int w = pad + badge + gap + static_cast<int>(std::ceil(col)) + pad, h = inner + 2 * pad;
    Panel(c, w, h, s, big ? kEdgeBig : kEdge);
    Badge(c, pad, pad + (inner - badge) / 2, badge, kGold, &n);
    const float x = static_cast<float>(pad + badge + gap);
    float y = static_cast<float>(pad) + (static_cast<float>(inner) - lines_h) / 2;
    if (!title.empty()) render::TextDraw(c, x, y + tm.ascent, title[0], title_px, kTitle);
    y += tm.line;
    for (const std::string& line : text) {
        render::TextDraw(c, x, y + xm.ascent, line, text_px, kText);
        y += xm.line;
    }
    y += 4 * s;
    const float after = render::TextDraw(c, x, y + fm.ascent, n.source, foot_px, kDim);
    if (n.points) render::TextDraw(c, after, y + fm.ascent, "  \xC2\xB7  " + Points(n.points), foot_px, kGold);
}

// Cards joined by the queue: a small star, how many, and their points.
void MakeJoined(Canvas& c, const Notice& n, float s) {
    const float title_px = kTitlePt * s, foot_px = kFootPt * s;
    const int pad = Px(kPad, s), badge = Px(40, s), gap = Px(12, s);
    const std::string title = std::to_string(n.count) + " achievements unlocked";
    std::string foot = n.source;
    const std::string points = "  \xC2\xB7  " + Points(n.points);
    const render::TextMetrics tm = render::TextMetricsAt(title_px), fm = render::TextMetricsAt(foot_px);
    const float col = std::fmax(render::TextWidth(title, title_px), render::TextWidth(foot + points, foot_px));
    const float lines_h = tm.line + fm.line;
    const int inner = static_cast<int>(std::ceil(std::fmax(lines_h, static_cast<float>(badge))));
    Panel(c, pad + badge + gap + static_cast<int>(std::ceil(col)) + pad, inner + 2 * pad, s, kEdge);
    Badge(c, pad, pad + (inner - badge) / 2, badge, kGold);
    const float x = static_cast<float>(pad + badge + gap);
    const float y = static_cast<float>(pad) + (static_cast<float>(inner) - lines_h) / 2;
    render::TextDraw(c, x, y + tm.ascent, title, title_px, kTitle);
    const float after = render::TextDraw(c, x, y + tm.line + fm.ascent, foot, foot_px, kDim);
    render::TextDraw(c, after, y + tm.line + fm.ascent, points, foot_px, kGold);
}

// A short line: whose it is, small, then the words.
void MakeLine(Canvas& c, const Notice& n, float s, float room) {
    const float label_px = kLabelPt * s, line_px = kLinePt * s;
    const int pad = Px(kPad, s);
    float col_max = kLineMax * s;
    if (col_max > room - 2 * pad) col_max = room - 2 * pad;
    const std::string words = n.text.empty() ? n.title : n.title + "  " + n.text;
    const std::vector<std::string> line = Wrap(words, line_px, col_max, 1);
    const render::TextMetrics lm = render::TextMetricsAt(label_px), wm = render::TextMetricsAt(line_px);
    float col = render::TextWidth(n.source, label_px);
    if (!line.empty()) col = std::fmax(col, render::TextWidth(line[0], line_px));
    const int w = static_cast<int>(std::ceil(col)) + 2 * pad, h = static_cast<int>(std::ceil(lm.line + wm.line)) + 2 * pad;
    Panel(c, w, h, s, kEdge);
    render::TextDraw(c, static_cast<float>(pad), static_cast<float>(pad) + lm.ascent, n.source, label_px, kDim);
    if (line.empty()) return;
    // The title white, the rest of the line grey: the title is the start of line[0] unless it was cut.
    const float base = static_cast<float>(pad) + lm.line + wm.ascent;
    if (line[0].size() > n.title.size() && line[0].compare(0, n.title.size(), n.title) == 0) {
        const float after = render::TextDraw(c, static_cast<float>(pad), base, n.title, line_px, kTitle);
        render::TextDraw(c, after, base, line[0].substr(n.title.size()), line_px, kText);
    } else {
        render::TextDraw(c, static_cast<float>(pad), base, line[0], line_px, kTitle);
    }
}

// The progress mark: a small badge and the count ("12/30").
void MakeProgress(Canvas& c, const Notice& n, float s) {
    const float px = kMarkPt * s;
    const int pad = Px(6, s), badge = Px(kSmallBadge, s), gap = Px(8, s);
    const render::TextMetrics m = render::TextMetricsAt(px);
    const int text_w = static_cast<int>(std::ceil(render::TextWidth(n.text, px)));
    Panel(c, pad + badge + gap + text_w + pad, badge + 2 * pad, s, kEdge);
    Badge(c, pad, pad, badge, kStarDim, &n);
    render::TextDraw(c, static_cast<float>(pad + badge + gap), static_cast<float>(pad) + (static_cast<float>(badge) - m.line) / 2 + m.ascent,
                     n.text, px, kTitle);
}

// The challenge marks: one small badge for each, in a row.
void MakeChallenges(Canvas& c, const std::vector<Notice>& marks, float s) {
    const int pad = Px(6, s), badge = Px(kSmallBadge, s), gap = Px(6, s);
    const int n = static_cast<int>(marks.size());
    Panel(c, 2 * pad + n * badge + (n - 1) * gap, badge + 2 * pad, s, kEdge);
    for (int i = 0; i < n; ++i) Badge(c, pad + i * (badge + gap), pad, badge, kStarDim, &marks[static_cast<std::size_t>(i)]);
}

// The slot's picture is made again when `key` is not what it holds.
bool Stale(Slot& slot, const std::string& key) {
    if (slot.key == key && slot.canvas.w != 0) return false;
    slot.key = key;
    ++slot.version;
    return true;
}

render::OverlayItem Item(const Slot& slot, int x, int y, float alpha) {
    render::OverlayItem item = {};
    item.bgrx = slot.canvas.bgrx.data();
    item.w = slot.canvas.w;
    item.h = slot.canvas.h;
    item.version = slot.version;
    item.x = x;
    item.y = y;
    item.alpha = alpha;
    return item;
}

U Overlay(U, U, const render::PictureRect& r, render::OverlayItem* items) {
    const NoticeQueue& q = Notice_Queue();
    if (q.Empty() || r.w == 0 || r.h == 0) return 0;
    if (!render::TextReady()) Fatal("notice: the built-in text font (Droid Sans) cannot be read");
    float s = static_cast<float>(r.h) / 720.0f;
    if (s < kLeastScale) s = kLeastScale;
    const int margin = Px(kMargin, s);
    const float room = static_cast<float>(r.w) - 2.0f * static_cast<float>(margin);
    const std::string size = std::to_string(r.w) + "x" + std::to_string(r.h) + "|";
    for (U i = 0; i < render::kOverlaySlots; ++i) items[i] = {};
    const int left = static_cast<int>(r.x), top = static_cast<int>(r.y), right = left + static_cast<int>(r.w), bottom = top + static_cast<int>(r.h);
    const bool on_top = bof3x::NoticePlaceTop(Notice_Place()), msg_right = bof3x::NoticePlaceRight(Notice_Place());

    if (const Notice* n = q.Shown()) {
        Slot& slot = g_slot[0];
        if (Stale(slot, size + std::to_string(q.ShownAt()) + "|" + std::to_string(static_cast<int>(n->kind)) + "|" + n->title + PictureKey(*n))) {
            switch (n->kind) {
                case NoticeKind::Card: MakeCard(slot.canvas, *n, s, room, false); break;
                case NoticeKind::BigCard: MakeCard(slot.canvas, *n, s, room, true); break;
                case NoticeKind::Line: MakeLine(slot.canvas, *n, s, room); break;
                case NoticeKind::Joined: MakeJoined(slot.canvas, *n, s); break;
                case NoticeKind::Progress:
                case NoticeKind::Challenge: Fatal("notice: a mark in the message lane");
            }
        }
        // In and out over a part of a second, by the clock the queue runs on.
        const std::uint64_t now = os::TickMs64();
        const std::uint64_t age = now > q.ShownAt() ? now - q.ShownAt() : 0;
        const std::uint64_t whole = NoticeQueue::ShownMs(n->kind);
        float alpha = kAlpha;
        if (age < kFadeInMs) alpha *= static_cast<float>(age) / kFadeInMs;
        else if (age + kFadeOutMs > whole) alpha *= age >= whole ? 0.0f : static_cast<float>(whole - age) / kFadeOutMs;
        const int w = static_cast<int>(slot.canvas.w), h = static_cast<int>(slot.canvas.h);
        // The big card top-middle; every other message in the setting's
        // corner (BOF3X_NOTICES; bottom-left unless set, D0's corners).
        if (n->kind == NoticeKind::BigCard)
            items[0] = Item(slot, left + (static_cast<int>(r.w) - w) / 2, top + margin, alpha);
        else
            items[0] = Item(slot, msg_right ? right - margin - w : left + margin, on_top ? top + margin : bottom - margin - h, alpha);
    }

    // The marks on the other side of the same edge: the progress mark
    // nearest the edge, the challenges next to it.
    int mark_edge = on_top ? top + margin : bottom - margin;
    const auto mark_item = [&](Slot& slot) {
        const int w = static_cast<int>(slot.canvas.w), h = static_cast<int>(slot.canvas.h);
        const int x = msg_right ? left + margin : right - margin - w;
        const int y = on_top ? mark_edge : mark_edge - h;
        mark_edge += on_top ? h + Px(6, s) : -(h + Px(6, s));
        return Item(slot, x, y, kMarkAlpha);
    };
    if (const Notice* p = q.Progress()) {
        Slot& slot = g_slot[1];
        if (Stale(slot, size + p->text + "|" + p->image + PictureKey(*p))) MakeProgress(slot.canvas, *p, s);
        items[1] = mark_item(slot);
    }
    if (!q.Challenges().empty()) {
        Slot& slot = g_slot[2];
        std::string key = size;
        for (const Notice& mark : q.Challenges()) key += mark.image + PictureKey(mark);
        if (Stale(slot, key)) MakeChallenges(slot.canvas, q.Challenges(), s);
        items[2] = mark_item(slot);
    }
    return render::kOverlaySlots;
}

}  // namespace

void NoticeDraw_Start() { render::SetOverlay(Overlay); }

}  // namespace bof3
