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

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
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
    U w = 0, h = 0;
    U version = 0;
    // Slot 0 (message) fields:
    std::uint64_t shown_at = 0;
    NoticeKind kind = NoticeKind::Card;
    std::string title;
    // Slot 1 (progress) fields:
    std::string text;
    std::string image;
    bool has_pic = false;
    // Slot 2 (challenges) fields:
    std::vector<std::string> images;
    std::vector<unsigned char> has_pics;
};
Slot g_slot[render::kOverlaySlots];   // 0: the message, 1: the progress mark, 2: the challenge marks
std::string g_pic_key;
std::string g_ellip_title, g_ellip_text;
std::string g_words_buf, g_foot_buf;

int Px(float pt, float s) {
    const int v = static_cast<int>(std::lround(pt * s));
    return v < 1 ? 1 : v;
}

std::string_view Points(std::uint32_t n, char* buf, std::size_t size) {
  if (n == 1) return "1 point";
  const int len = std::snprintf(buf, size, "%u points", static_cast<unsigned>(n));
  return std::string_view(buf, len > 0 ? std::min<std::size_t>(static_cast<std::size_t>(len), size - 1) : 0);
}

// `text` in at most `out.size()` lines of `width` pixels, cut at spaces; what does
// not fit the last line ends in three points (stored in `ellip` if truncated).
unsigned Wrap(std::string_view text, float px, float width, std::span<std::string_view> out, std::string& ellip) {
  unsigned count = 0;
  std::string_view rest = text;
  while (!rest.empty() && count < out.size()) {
    if (render::TextWidth(rest, px) <= width) {
      out[count++] = rest;
      break;
    }
    if (count + 1 == out.size()) {
      const float dots = render::TextWidth("...", px);
      std::string_view cut = rest.substr(0, render::TextFit(rest, px, width - dots));
      while (!cut.empty() && cut.back() == ' ') cut.remove_suffix(1);
      ellip.assign(cut);
      ellip.append("...");
      out[count++] = ellip;
      break;
    }
    std::size_t fit = render::TextFit(rest, px, width);
    if (fit == 0) break;  // not one letter fits: nothing more to draw
    std::size_t at = rest.rfind(' ', fit);
    if (at == std::string_view::npos || at == 0) at = fit;  // one long word: cut it
    out[count++] = rest.substr(0, at);
    rest.remove_prefix(at);
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
  }
  return count;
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
std::map<std::string, Kept, std::less<>> g_pictures;
constexpr std::size_t kPicturesKept = 256;

const render::PictureFile* PictureOf(const Notice& n) {
    if (n.image.empty() || n.image_dir.empty()) return nullptr;
    g_pic_key.assign(n.image_dir);
    g_pic_key.push_back('/');
    g_pic_key.append(n.image);
    const unsigned count = Notice_PictureCount();
    auto it = g_pictures.find(std::string_view(g_pic_key));
    if (it != g_pictures.end() && (it->second.there || it->second.tried == count)) return it->second.there ? &it->second.file : nullptr;
    if (it == g_pictures.end()) {
        if (g_pictures.size() >= kPicturesKept) g_pictures.clear();
        it = g_pictures.emplace(g_pic_key, Kept{}).first;
    }
    it->second.tried = count;
    it->second.there = render::PictureRead(g_pic_key, kTile, &it->second.file);
    return it->second.there ? &it->second.file : nullptr;
}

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
    std::string_view title[1];
    std::string_view text[2];
    const unsigned n_title = Wrap(n.title, title_px, col_max, title, g_ellip_title);
    const unsigned n_text = Wrap(n.text, text_px, col_max, text, g_ellip_text);
    char pts_buf[32];
    const std::string_view sep = "  \xC2\xB7  ";
    std::string_view pts;
    std::string_view foot = n.source;
    if (n.points) {
      pts = Points(n.points, pts_buf, sizeof pts_buf);
      g_foot_buf.assign(n.source);
      g_foot_buf.append(sep);
      g_foot_buf.append(pts);
      foot = g_foot_buf;
    }
    float col = kTextMin * s;
    for (unsigned i = 0; i < n_title; ++i) col = std::fmax(col, render::TextWidth(title[i], title_px));
    for (unsigned i = 0; i < n_text; ++i) col = std::fmax(col, render::TextWidth(text[i], text_px));
    col = std::fmax(col, render::TextWidth(foot, foot_px));
    if (col > col_max) col = col_max;
    const render::TextMetrics tm = render::TextMetricsAt(title_px), xm = render::TextMetricsAt(text_px), fm = render::TextMetricsAt(foot_px);
    const float lines_h = tm.line + xm.line * static_cast<float>(n_text) + 4 * s + fm.line;
    const int inner = static_cast<int>(std::ceil(std::fmax(lines_h, static_cast<float>(badge))));
    const int w = pad + badge + gap + static_cast<int>(std::ceil(col)) + pad, h = inner + 2 * pad;
    Panel(c, w, h, s, big ? kEdgeBig : kEdge);
    Badge(c, pad, pad + (inner - badge) / 2, badge, kGold, &n);
    const float x = static_cast<float>(pad + badge + gap);
    float y = static_cast<float>(pad) + (static_cast<float>(inner) - lines_h) / 2;
    if (n_title > 0) render::TextDraw(c, x, y + tm.ascent, title[0], title_px, kTitle);
    y += tm.line;
    for (unsigned i = 0; i < n_text; ++i) {
      render::TextDraw(c, x, y + xm.ascent, text[i], text_px, kText);
      y += xm.line;
    }
    y += 4 * s;
    const float after = render::TextDraw(c, x, y + fm.ascent, n.source, foot_px, kDim);
    if (n.points) {
      const float after_sep = render::TextDraw(c, after, y + fm.ascent, sep, foot_px, kGold);
      render::TextDraw(c, after_sep, y + fm.ascent, pts, foot_px, kGold);
    }
}

// Cards joined by the queue: a small star, how many, and their points.
void MakeJoined(Canvas& c, const Notice& n, float s) {
    const float title_px = kTitlePt * s, foot_px = kFootPt * s;
    const int pad = Px(kPad, s), badge = Px(40, s), gap = Px(12, s);
    char title_buf[64];
    const int title_len =
        std::snprintf(title_buf, sizeof title_buf, "%u achievements unlocked", static_cast<unsigned>(n.count));
    const std::string_view title(
        title_buf,
        title_len > 0 ? std::min<std::size_t>(static_cast<std::size_t>(title_len), sizeof title_buf - 1) : 0);
    char pts_buf[32];
    const std::string_view sep = "  \xC2\xB7  ";
    const std::string_view pts = Points(n.points, pts_buf, sizeof pts_buf);
    g_foot_buf.assign(n.source);
    g_foot_buf.append(sep);
    g_foot_buf.append(pts);
    const render::TextMetrics tm = render::TextMetricsAt(title_px), fm = render::TextMetricsAt(foot_px);
    const float col = std::fmax(render::TextWidth(title, title_px), render::TextWidth(g_foot_buf, foot_px));
    const float lines_h = tm.line + fm.line;
    const int inner = static_cast<int>(std::ceil(std::fmax(lines_h, static_cast<float>(badge))));
    Panel(c, pad + badge + gap + static_cast<int>(std::ceil(col)) + pad, inner + 2 * pad, s, kEdge);
    Badge(c, pad, pad + (inner - badge) / 2, badge, kGold);
    const float x = static_cast<float>(pad + badge + gap);
    const float y = static_cast<float>(pad) + (static_cast<float>(inner) - lines_h) / 2;
    render::TextDraw(c, x, y + tm.ascent, title, title_px, kTitle);
    const float after = render::TextDraw(c, x, y + tm.line + fm.ascent, n.source, foot_px, kDim);
    const float after_sep = render::TextDraw(c, after, y + tm.line + fm.ascent, sep, foot_px, kGold);
    render::TextDraw(c, after_sep, y + tm.line + fm.ascent, pts, foot_px, kGold);
}

// A short line: whose it is, small, then the words.
void MakeLine(Canvas& c, const Notice& n, float s, float room) {
    const float label_px = kLabelPt * s, line_px = kLinePt * s;
    const int pad = Px(kPad, s);
    float col_max = kLineMax * s;
    if (col_max > room - 2 * pad) col_max = room - 2 * pad;
    std::string_view words = n.title;
    if (!n.text.empty()) {
      g_words_buf.assign(n.title);
      g_words_buf.append("  ");
      g_words_buf.append(n.text);
      words = g_words_buf;
    }
    std::string_view line[1];
    const unsigned n_line = Wrap(words, line_px, col_max, line, g_ellip_text);
    const render::TextMetrics lm = render::TextMetricsAt(label_px), wm = render::TextMetricsAt(line_px);
    float col = render::TextWidth(n.source, label_px);
    if (n_line > 0) col = std::fmax(col, render::TextWidth(line[0], line_px));
    const int w = static_cast<int>(std::ceil(col)) + 2 * pad, h = static_cast<int>(std::ceil(lm.line + wm.line)) + 2 * pad;
    Panel(c, w, h, s, kEdge);
    render::TextDraw(c, static_cast<float>(pad), static_cast<float>(pad) + lm.ascent, n.source, label_px, kDim);
    if (n_line == 0) return;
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

void UpdateMessageSlot(Slot& slot, const Notice& n, std::uint64_t shown_at, const render::PictureRect& r, float s,
                       float room) {
  const bool has_pic = PictureOf(n) != nullptr;
  if (slot.canvas.w != 0 && slot.w == r.w && slot.h == r.h && slot.shown_at == shown_at && slot.kind == n.kind &&
      slot.title == n.title && slot.has_pic == has_pic)
    return;
  slot.w = r.w;
  slot.h = r.h;
  slot.shown_at = shown_at;
  slot.kind = n.kind;
  slot.title = n.title;
  slot.has_pic = has_pic;
  ++slot.version;
  switch (n.kind) {
    case NoticeKind::Card: MakeCard(slot.canvas, n, s, room, false); break;
    case NoticeKind::BigCard: MakeCard(slot.canvas, n, s, room, true); break;
    case NoticeKind::Line: MakeLine(slot.canvas, n, s, room); break;
    case NoticeKind::Joined: MakeJoined(slot.canvas, n, s); break;
    case NoticeKind::Progress:
    case NoticeKind::Challenge: Fatal("notice: a mark in the message lane");
  }
}

void UpdateProgressSlot(Slot& slot, const Notice& p, const render::PictureRect& r, float s) {
  const bool has_pic = PictureOf(p) != nullptr;
  if (slot.canvas.w != 0 && slot.w == r.w && slot.h == r.h && slot.text == p.text && slot.image == p.image &&
      slot.has_pic == has_pic)
    return;
  slot.w = r.w;
  slot.h = r.h;
  slot.text = p.text;
  slot.image = p.image;
  slot.has_pic = has_pic;
  ++slot.version;
  MakeProgress(slot.canvas, p, s);
}

void UpdateChallengesSlot(Slot& slot, const std::vector<Notice>& marks, const render::PictureRect& r, float s) {
  bool stale = slot.canvas.w == 0 || slot.w != r.w || slot.h != r.h || slot.images.size() != marks.size();
  for (std::size_t i = 0; !stale && i < marks.size(); ++i)
    stale = slot.images[i] != marks[i].image || slot.has_pics[i] != (PictureOf(marks[i]) != nullptr ? 1 : 0);
  if (!stale) return;
  slot.w = r.w;
  slot.h = r.h;
  slot.images.resize(marks.size());
  slot.has_pics.resize(marks.size());
  for (std::size_t i = 0; i < marks.size(); ++i) {
    slot.images[i] = marks[i].image;
    slot.has_pics[i] = PictureOf(marks[i]) != nullptr ? 1 : 0;
  }
  ++slot.version;
  MakeChallenges(slot.canvas, marks, s);
}

U Overlay(U, U, const render::PictureRect& r, render::OverlayItem* items) {
  const NoticeQueue& q = Notice_Queue();
  if (q.Empty() || r.w == 0 || r.h == 0) return 0;
  if (!render::TextReady()) Fatal("notice: the built-in text font (Droid Sans) cannot be read");
  float s = static_cast<float>(r.h) / 720.0f;
  if (s < kLeastScale) s = kLeastScale;
  const int margin = Px(kMargin, s);
  const float room = static_cast<float>(r.w) - 2.0f * static_cast<float>(margin);
  for (U i = 0; i < render::kOverlaySlots; ++i) items[i] = {};
  const int left = static_cast<int>(r.x), top = static_cast<int>(r.y);
  const int right = left + static_cast<int>(r.w), bottom = top + static_cast<int>(r.h);
  const bool on_top = bof3x::NoticePlaceTop(Notice_Place()), msg_right = bof3x::NoticePlaceRight(Notice_Place());

  if (const Notice* n = q.Shown()) {
    Slot& slot = g_slot[0];
    UpdateMessageSlot(slot, *n, q.ShownAt(), r, s, room);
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
      items[0] = Item(slot, msg_right ? right - margin - w : left + margin,
                      on_top ? top + margin : bottom - margin - h, alpha);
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
    UpdateProgressSlot(g_slot[1], *p, r, s);
    items[1] = mark_item(g_slot[1]);
  }
  if (!q.Challenges().empty()) {
    UpdateChallengesSlot(g_slot[2], q.Challenges(), r, s);
    items[2] = mark_item(g_slot[2]);
  }
  return render::kOverlaySlots;
}

}  // namespace

void NoticeDraw_Start() { render::SetOverlay(Overlay); }

}  // namespace bof3
