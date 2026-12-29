// PROTOTYPE: the in-between frame's matcher (interp.h).
#include "render/interp.h"
#include "render/interp_ident.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <utility>
#include <vector>

#include "common/fnv1a.h"
#include "common/simd.h"
#include "hook/log.h"
#include "hook/memory_refused.h"
#include "os/clock.h"
#include "os/env.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#elif BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace render::interp {
namespace {

using Key = std::uint64_t;
using Fnv = bof3::Fnv1a64;

static_assert(offsetof(Vertex, x) == 0 && offsetof(Vertex, y) == 4 &&
                  offsetof(Vertex, z) == 8 && offsetof(Vertex, rhw) == 12,
              "Vertex x, y, z, rhw must be four contiguous floats");

void LerpMidpointScalar(Vertex* o, const Vertex* was, const Vertex* now, U count) noexcept {
    for (U i = 0; i < count; ++i) {
        o[i].x = (was[i].x + now[i].x) * 0.5f;
        o[i].y = (was[i].y + now[i].y) * 0.5f;
        o[i].z = (was[i].z + now[i].z) * 0.5f;
        o[i].rhw = (was[i].rhw + now[i].rhw) * 0.5f;
    }
}

#if BOF3_SIMD_X86
BOF3_SIMD_TARGET("sse2")
void LerpMidpointSse(Vertex* o, const Vertex* was, const Vertex* now, U count) noexcept {
    const __m128 half = _mm_set1_ps(0.5f);
    for (U i = 0; i < count; ++i) {
        const __m128 w = _mm_loadu_ps(&was[i].x);
        const __m128 n = _mm_loadu_ps(&now[i].x);
        _mm_storeu_ps(&o[i].x, _mm_mul_ps(_mm_add_ps(w, n), half));
    }
}
#endif

#if BOF3_SIMD_ARM64
void LerpMidpointNeon(Vertex* o, const Vertex* was, const Vertex* now, U count) noexcept {
    for (U i = 0; i < count; ++i) {
        const float32x4_t w = vld1q_f32(&was[i].x);
        const float32x4_t n = vld1q_f32(&now[i].x);
        vst1q_f32(&o[i].x, vmulq_n_f32(vaddq_f32(w, n), 0.5f));
    }
}
#endif

void LerpMidpoint(Vertex* o, const Vertex* was, const Vertex* now, U count, bof3::simd::Isa isa) noexcept {
#if BOF3_SIMD_X86
    if (isa == bof3::simd::Isa::Sse2 || isa == bof3::simd::Isa::Ssse3 ||
        isa == bof3::simd::Isa::Sse41 || isa == bof3::simd::Isa::Avx2) {
        LerpMidpointSse(o, was, now, count);
        return;
    }
#elif BOF3_SIMD_ARM64
    if (isa == bof3::simd::Isa::Neon) {
        LerpMidpointNeon(o, was, now, count);
        return;
    }
#else
    (void)isa;
#endif
    LerpMidpointScalar(o, was, now, count);
}

struct Entry {
    Key exact, loose;
    U first, count;
    bool used;
    // A textured draw whose surface no other draw of its frame samples: a
    // figure with a texture of its own (GapByOrder).
    bool alone;
    // What Build moved this draw back by (its first vertex, the whole step),
    // when it had a pair: a cel that changes takes it on (Carry).
    bool has_motion;
    float mx, my;
    // The game's object this draw is, 0 when not told, and where the object
    // stood (interp_ident.h).
    U object;
    float ax, ay;
    // The map draw item this draw is, from 1; 0 when it is none
    // (interp_ident.h, NoteItem).
    U item;
};

// The kept frame.
std::vector<Vertex> g_vertices;
std::vector<Entry> g_entries;
std::vector<U> g_by_exact, g_by_loose;   // indices into g_entries, sorted by key
bool g_kept;
// The motions of the frame Build last saw, a draw each in list order, for
// Keep to put on that frame's entries.
struct Motion {
    bool has;
    float dx, dy;
};
std::vector<Motion> g_built;
bool g_built_valid;

// interp_ident.h. The primitives named this logic frame and the last (two
// packet pools), and the recorded frame's draws that have a name, in the
// order recorded.
struct PrimTag {
    U prim, object;
};
std::vector<PrimTag> g_prim_tags;
struct DrawNote {
    U index, object;   // object 0: a map draw item, `item`
    float x, y;
    U item;
};
std::vector<DrawNote> g_notes;

struct Vote {
  const void* surface;
  std::int64_t cell;
  float dx, dy;
  bool lone;  // the look is drawn once in each frame
};
struct Last {
  const void* surface;
  float dx, dy;
};
struct Follow {
  U i;
  float dx, dy;
};
struct Run {
  U n, breaks, soft;
  bool parted, letters;
};

// Reusable per-frame matcher scratch buffers: retains heap capacity across
// frames so KeepFrame/BuildFrame/MarkAlone do zero steady-state allocations.
struct Scratch {
  std::vector<const void*> surfaces;
  std::vector<std::pair<const void*, std::size_t>> alone_sorted;
  std::vector<Entry> cur;
  bool cur_valid = false;
  U cur_n_commands = 0, cur_n_vertices = 0, cur_draws = 0;
  const Command* cur_commands = nullptr;
  const Vertex* cur_vertices = nullptr;
  std::vector<const void*> surface_ids;
  std::vector<float> half_dx, half_dy;
  std::vector<unsigned char> done;
  std::vector<unsigned char> by_gap;
  std::vector<unsigned char> by_item;
  std::vector<Vote> votes, winners;
  std::vector<Key> now_looks;
  std::vector<int> align;
  std::vector<U> align_cmd;
  std::vector<Key> align_a;
  std::vector<unsigned short> align_t;
  std::vector<int> kept_of;
  std::vector<U> relabelled;
  std::vector<Last> last;
  std::vector<Follow> follow;
  std::vector<float> gx, gy;
  std::vector<Run> runs;
  std::vector<U> run_of;

  void Clear() {
    surfaces.clear();
    alone_sorted.clear();
    cur.clear();
    cur_valid = false;
    cur_n_commands = cur_n_vertices = cur_draws = 0;
    cur_commands = nullptr;
    cur_vertices = nullptr;
    surface_ids.clear();
    half_dx.clear();
    half_dy.clear();
    done.clear();
    by_gap.clear();
    by_item.clear();
    votes.clear();
    winners.clear();
    now_looks.clear();
    align.clear();
    align_cmd.clear();
    align_a.clear();
    align_t.clear();
    kept_of.clear();
    relabelled.clear();
    last.clear();
    follow.clear();
    gx.clear();
    gy.clear();
    runs.clear();
    run_of.clear();
  }
};
Scratch g_scratch;

// The note of command `index`, null for none. The notes are in command order.
const DrawNote* NoteOf(U index) {
    const auto at = std::lower_bound(g_notes.begin(), g_notes.end(), index, [](const DrawNote& n, U i) { return n.index < i; });
    return at != g_notes.end() && at->index == index ? &*at : nullptr;
}

void StateInto(Fnv& f, const Command& c) {
    f.Put(c.state.topology);
    f.Put(c.count);
    f.Put(c.state.blend_enable);
    f.Put(c.state.src_blend);
    f.Put(c.state.dst_blend);
    f.Put(c.state.alpha_test);
    f.Put(c.state.color_key);
}

// A draw the matcher looks at: kDraw with vertices.
bool IsDraw(const Command& c) { return c.kind == Cmd::kDraw && c.count != 0; }

// The surface a draw samples; null for an untextured one.
const void* SurfaceOf(const Command& c) {
    return c.state.texture ? static_cast<const void*>(c.state.texture->surface) : nullptr;
}

Entry EntryOf(const Command& c, const Vertex* v) {
    Entry e = {};
    e.first = c.first;
    e.count = c.count;
    const void* surface = SurfaceOf(c);
    Fnv x;
    StateInto(x, c);
    x.Put(surface);
    // Texture coordinates to the whole texel. A sprite scaled with its
    // distance has coordinates a fraction of a texel inside its cel, and the
    // fraction follows the scale: a barrel's v read 0.1533 on one frame and
    // 0.1534 on the next, so by the float's bits a jug or a barrel standing
    // still never had its own look, paired by shape alone, and lost its pair
    // each time its box crossed a step of the shape (the owner, 2026-11-15:
    // jugs and barrels a step ahead of the ground, one picture in a few).
    const float tw = surface ? static_cast<float>(c.state.texture->surface->width) : 0.0f;
    const float th = surface ? static_cast<float>(c.state.texture->surface->height) : 0.0f;
    float x0 = v[0].x, x1 = v[0].x, y0 = v[0].y, y1 = v[0].y;
    for (U i = 0; i < c.count; ++i) {
        if (surface) {
            x.Put(static_cast<std::int32_t>(std::lround(v[i].u * tw)));
            x.Put(static_cast<std::int32_t>(std::lround(v[i].v * th)));
        } else {
            x.Put(v[i].diffuse);
        }
        x0 = std::min(x0, v[i].x);
        x1 = std::max(x1, v[i].x);
        y0 = std::min(y0, v[i].y);
        y1 = std::max(y1, v[i].y);
    }
    e.exact = x.value;
    // Shape: the state and the box's size in steps of 4 units, so a cel a
    // pixel or two larger still pairs.
    Fnv l;
    StateInto(l, c);
    l.Put(surface != nullptr);
    l.Put(static_cast<int>((x1 - x0) / 4.0f));
    l.Put(static_cast<int>((y1 - y0) / 4.0f));
    e.loose = l.value;
    return e;
}

// Upright on the screen: every vertex on the edge of the draw's box both
// ways, as a figure's sprite or a letter is and a tile of the ground seen
// from the camera is not.
bool Upright(const Vertex* p, U count) {
    float x0 = p[0].x, x1 = p[0].x, y0 = p[0].y, y1 = p[0].y;
    for (U k = 1; k < count; ++k) {
        x0 = std::min(x0, p[k].x), x1 = std::max(x1, p[k].x);
        y0 = std::min(y0, p[k].y), y1 = std::max(y1, p[k].y);
    }
    for (U k = 0; k < count; ++k) {
        const bool on_x = std::fabs(p[k].x - x0) < 0.01f || std::fabs(p[k].x - x1) < 0.01f;
        const bool on_y = std::fabs(p[k].y - y0) < 0.01f || std::fabs(p[k].y - y1) < 0.01f;
        if (!on_x || !on_y) return false;
    }
    return true;
}

// Sets `alone` on the entries of one frame; `surfaces` is theirs, in order.
void MarkAlone(Entry* entries, const std::vector<const void*>& surfaces) {
  auto& sorted = g_scratch.alone_sorted;
  sorted.clear();
  sorted.reserve(surfaces.size());
  for (std::size_t i = 0; i < surfaces.size(); ++i) {
    entries[i].alone = false;
    if (surfaces[i] != nullptr) sorted.push_back({surfaces[i], i});
  }
  std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  for (std::size_t i = 0; i < sorted.size();) {
    std::size_t j = i + 1;
    while (j < sorted.size() && sorted[j].first == sorted[i].first) ++j;
    if (j - i == 1) entries[sorted[i].second].alone = true;
    i = j;
  }
}

// Each unused kept entry with `key` in `order` (sorted by `member`) to
// fn(index); returns how many entries have the key, used or not.
template <class Fn> U EachUnused(const std::vector<U>& order, Key Entry::*member, Key key, const Fn& fn) {
    auto lo = std::lower_bound(order.begin(), order.end(), key, [&](U i, Key k) { return g_entries[i].*member < k; });
    U count = 0;
    for (; lo != order.end() && g_entries[*lo].*member == key; ++lo, ++count)
        if (!g_entries[*lo].used) fn(static_cast<int>(*lo));
    return count;
}

}  // namespace

namespace {
int g_on = -1;   // -1 until BOF3X_INTERP is read; then 0 or 1, which SetOn changes during play (live_look.h)
}  // namespace

bool On() {
    if (g_on < 0) {
        char v[8] = "";
        g_on = (bof3::os::GetEnv("BOF3X_INTERP", v, sizeof v) > 0 && v[0] != '0') ? 1 : 0;
    }
    return g_on != 0;
}

namespace {
// The kept frame and what was noted for the next, dropped.
void Drop() {
    g_kept = false;
    g_vertices.clear();
    g_entries.clear();
    g_by_exact.clear();
    g_by_loose.clear();
    g_built.clear();
    g_built_valid = false;
    g_prim_tags.clear();
    g_notes.clear();
    g_scratch.Clear();
}

// Memory refused (known-defects D451): the in-between is left out and the
// next frame starts the matching again.
void Refused() {
    Drop();
    bof3::memory_refused::Say("smooth motion; a picture between two frames is left out");
}

template <class T> void Note(std::vector<T>& list, const T& entry) {
    try {
        list.push_back(entry);
    } catch (const std::bad_alloc&) {
        Refused();
    }
}
}  // namespace

void SetOn(bool on) {
    g_on = on ? 1 : 0;
    Drop();
}

bool IdentOn() { return On(); }

namespace {
// BOF3X_INTERP_IDENT=0: the names are kept and logged, rule 0 is not applied
// (for an A/B of the rule). The variable is read once; On() is asked each
// time, since smooth motion can be turned on during play.
bool IdentRuleOn() {
    static int off = -1;
    if (off < 0) {
        char v[8] = "";
        off = (bof3::os::GetEnv("BOF3X_INTERP_IDENT", v, sizeof v) > 0 && v[0] == '0') ? 1 : 0;
    }
    return On() && off == 0;
}
// BOF3X_INTERP_ITEMS=0: the map draw items' numbers are kept and logged, the
// matcher does not pair by them (for an A/B of the rule). Read as
// IdentRuleOn's.
bool ItemRuleOn() {
    static int off = -1;
    if (off < 0) {
        char v[8] = "";
        off = (bof3::os::GetEnv("BOF3X_INTERP_ITEMS", v, sizeof v) > 0 && v[0] == '0') ? 1 : 0;
    }
    return On() && off == 0;
}
}  // namespace

void TagPrim(std::uint32_t prim, std::uint32_t object) {
    if (!IdentOn()) return;
    // A frame's figures are tens; a pool never forgotten (a mode whose loop
    // does not begin frames) would grow this, so it is bounded.
    if (g_prim_tags.size() >= 1024) g_prim_tags.clear();
    Note(g_prim_tags, {prim, object});
}

void ForgetPrims(std::uint32_t lo, std::uint32_t hi) {
    if (g_prim_tags.empty()) return;
    g_prim_tags.erase(std::remove_if(g_prim_tags.begin(), g_prim_tags.end(), [=](const PrimTag& t) { return t.prim >= lo && t.prim < hi; }),
                      g_prim_tags.end());
}

std::uint32_t ObjectOf(std::uint32_t prim) {
    for (const PrimTag& t : g_prim_tags)
        if (t.prim == prim) return t.object;
    return 0;
}

void NoteDraw(std::uint32_t index, std::uint32_t object, float x, float y) {
    if (!IdentOn() || object == 0) return;
    if (!g_notes.empty() && g_notes.back().index >= index) return;   // not in order: not this frame's
    Note(g_notes, {index, object, x, y, 0});
}

void NoteItem(std::uint32_t index, std::uint32_t item) {
    if (!IdentOn() || item == 0) return;
    if (!g_notes.empty() && g_notes.back().index >= index) return;   // not in order: not this frame's
    Note(g_notes, {index, 0, 0, 0, item});
}

void ForgetDraws() { g_notes.clear(); }

namespace {
bool CanReuseCur(const Frame& frame) {
  return g_scratch.cur_valid && g_built_valid && g_scratch.cur_n_commands == frame.n_commands &&
         g_scratch.cur_n_vertices == frame.n_vertices && g_scratch.cur_commands == frame.commands &&
         g_scratch.cur_vertices == frame.vertices && g_scratch.cur.size() == frame.n_commands &&
         g_scratch.cur_draws == g_built.size();
}

void CollectEntries(const Frame& frame, bool reuse_cur) {
  auto& surfaces = g_scratch.surfaces;
  if (reuse_cur) g_entries.reserve(g_scratch.cur_draws);
  else surfaces.clear();
  for (U i = 0; i < frame.n_commands; ++i) {
    const Command& c = frame.commands[i];
    if (!IsDraw(c)) continue;
    Entry e = reuse_cur ? g_scratch.cur[i] : EntryOf(c, frame.vertices + c.first);
    if (const DrawNote* note = NoteOf(i))
      e.object = note->object, e.ax = note->x, e.ay = note->y, e.item = note->item;
    g_entries.push_back(e);
    if (!reuse_cur) surfaces.push_back(SurfaceOf(c));
  }
  if (!reuse_cur) MarkAlone(g_entries.data(), surfaces);
}

void KeepFrame(const Frame& frame) {
  const bool reuse_cur = CanReuseCur(frame);
  g_vertices.assign(frame.vertices, frame.vertices + frame.n_vertices);
  g_entries.clear();
  CollectEntries(frame, reuse_cur);
  g_scratch.cur_valid = false;
  if (g_built_valid && g_built.size() == g_entries.size())
    for (std::size_t i = 0; i < g_entries.size(); ++i)
      g_entries[i].has_motion = g_built[i].has, g_entries[i].mx = g_built[i].dx, g_entries[i].my = g_built[i].dy;
  g_built_valid = false;
  const U n = static_cast<U>(g_entries.size());
  g_by_exact.resize(n);
  g_by_loose.resize(n);
  for (U i = 0; i < n; ++i) g_by_exact[i] = g_by_loose[i] = i;
  std::sort(g_by_exact.begin(), g_by_exact.end(), [](U a, U b) { return g_entries[a].exact < g_entries[b].exact; });
  std::sort(g_by_loose.begin(), g_by_loose.end(), [](U a, U b) { return g_entries[a].loose < g_entries[b].loose; });
  g_kept = true;
}

bool BuildFrame(const Frame& frame, Vertex* out, float max_move, Stats* stats, const Options& opt);
}  // namespace

void Keep(const Frame& frame) {
    try {
        KeepFrame(frame);
    } catch (const std::bad_alloc&) {
        Refused();
    }
}

bool Build(const Frame& frame, Vertex* out, float max_move, Stats* stats, const Options& options) {
    try {
        bof3::memory_refused::Test("interp");
        return BuildFrame(frame, out, max_move, stats, options);
    } catch (const std::bad_alloc&) {
        Refused();
        return false;
    }
}

namespace {
bool BuildFrame(const Frame& frame, Vertex* out, float max_move, Stats* stats, const Options& opt) {
    Stats s = {};
    g_scratch.cur_valid = false;
    if (!g_kept) return false;
    const bof3::simd::Isa simd_isa = bof3::simd::ActiveIsa();
    std::memcpy(out, frame.vertices, frame.n_vertices * sizeof(Vertex));
    for (Entry& e : g_entries) e.used = false;
    const float cap = max_move * max_move;
    // The frame's own entries, once: the vote, the order and the pairing read them.
    auto& cur = g_scratch.cur;
    cur.assign(frame.n_commands, Entry{});
    auto& surfaces = g_scratch.surfaces;
    surfaces.assign(frame.n_commands, nullptr);
    U cur_draws = 0;
    for (U i = 0; i < frame.n_commands; ++i) {
      if (!IsDraw(frame.commands[i])) continue;
      cur[i] = EntryOf(frame.commands[i], frame.vertices + frame.commands[i].first);
      surfaces[i] = SurfaceOf(frame.commands[i]);
      ++cur_draws;
    }
    MarkAlone(cur.data(), surfaces);
    g_scratch.cur_n_commands = frame.n_commands;
    g_scratch.cur_n_vertices = frame.n_vertices;
    g_scratch.cur_commands = frame.commands;
    g_scratch.cur_vertices = frame.vertices;
    g_scratch.cur_draws = cur_draws;
    g_scratch.cur_valid = true;
    // For the debug lines: a surface by its ordinal among the frame's, in
    // the order met (an address is not the same from run to run).
    auto& surface_ids = g_scratch.surface_ids;
    surface_ids.clear();
    const auto SurfaceId = [&](const void* surface) {
        for (std::size_t k = 0; k < surface_ids.size(); ++k)
            if (surface_ids[k] == surface) return static_cast<U>(k);
        surface_ids.push_back(surface);
        return static_cast<U>(surface_ids.size() - 1);
    };
    // Halfway, when every vertex is within the cap; says whether it was.
    // What a matched draw's first vertex moves back by in the in-between
    // picture, for its unmatched neighbours to follow.
    auto& half_dx = g_scratch.half_dx;
    auto& half_dy = g_scratch.half_dy;
    half_dx.assign(frame.n_commands, 0.0f);
    half_dy.assign(frame.n_commands, 0.0f);
    const auto Pair = [&](U index, Entry& e, bool named = false) {
        const Command& c = frame.commands[index];
        const Vertex* now = frame.vertices + c.first;
        const Vertex* was = g_vertices.data() + e.first;
        bool differs = false;
        // Every vertex within the cap, and all of them moving nearly alike:
        // a draw clipped at the picture's edge, or paired with another of
        // the same look, has vertices going different ways, and halfway
        // between is then a shape neither frame drew.
        const float dx0 = was[0].x - now[0].x, dy0 = was[0].y - now[0].y;
        // "Nearly alike" is to the draw's own size: a large polygon close to
        // the view turns and grows as it moves.
        float extent = 0;
        for (U i = 1; i < c.count; ++i)
            extent = std::max(extent, (now[i].x - now[0].x) * (now[i].x - now[0].x) + (now[i].y - now[0].y) * (now[i].y - now[0].y));
        const float alike = std::max(cap / 64, extent / 16);
        for (U i = 0; i < c.count; ++i) {
            const float dx = was[i].x - now[i].x, dy = was[i].y - now[i].y;
            if (dx * dx + dy * dy > cap) return false;
            if (!named && (dx - dx0) * (dx - dx0) + (dy - dy0) * (dy - dy0) > alike) return false;
            if (dx != 0 || dy != 0) differs = true;
        }
        if (opt.debug)
            bof3::Log("interp-dbg  cmd %u n %u tex %u blend %d at (%.1f, %.1f) size (%.1f, %.1f) uv (%.4f, %.4f) from (%.1f, %.1f) kept uv (%.4f, %.4f) d (%.1f, %.1f)",
                      index, c.count, SurfaceId(SurfaceOf(c)), c.state.blend_enable,
                      now[0].x, now[0].y, now[c.count - 1].x - now[0].x, now[c.count - 1].y - now[0].y, now[0].u, now[0].v,
                      was[0].x, was[0].y, was[0].u, was[0].v, dx0, dy0);
        if (opt.debug)
            for (U i = 0; i < c.count && i < 6; ++i)
                bof3::Log("interp-dbg  VERT cmd %u v%u now (%.1f, %.1f) uv (%.4f, %.4f) was (%.1f, %.1f) uv (%.4f, %.4f)", index, i,
                          now[i].x, now[i].y, now[i].u, now[i].v, was[i].x, was[i].y, was[i].u, was[i].v);
        e.used = true;
        half_dx[index] = dx0 * 0.5f;
        half_dy[index] = dy0 * 0.5f;
        if (differs) {
            ++s.moved;
            LerpMidpoint(out + c.first, was, now, c.count, simd_isa);
        }
        return true;
    };
    // A cel that changed: the draw takes the motion its kept draw was shown
    // with, whole, and not the step between the two boxes. A walk's cels sit
    // differently in their boxes: the world map's leader, standing in the
    // middle of the picture, has boxes 10 pixels apart on the frame the cel
    // changes, and halfway between them is 5 pixels to one side of where
    // either frame has the figure (the owner, 2026-11-15: the leader jumping
    // left and right, then back). A kept draw with no motion - it had no
    // pair itself, the frame the leader turns - gives none: the draw is shown
    // where the frame has it.
    const auto Carry = [&](U index, Entry& e) {
        if (!e.has_motion) e.mx = e.my = 0;
        if (e.mx * e.mx + e.my * e.my > cap) return false;
        const Command& c = frame.commands[index];
        if (opt.debug)
            bof3::Log("interp-dbg  CARRY cmd %u tex %u at (%.1f, %.1f) d (%.1f, %.1f)", index, SurfaceId(SurfaceOf(c)),
                      frame.vertices[c.first].x, frame.vertices[c.first].y, e.mx, e.my);
        e.used = true;
        half_dx[index] = e.mx * 0.5f;
        half_dy[index] = e.my * 0.5f;
        if (e.mx != 0 || e.my != 0) {
            ++s.moved;
            Vertex* o = out + c.first;
            for (U i = 0; i < c.count; ++i) o[i].x += e.mx * 0.5f, o[i].y += e.my * 0.5f;
        }
        return true;
    };
    // 0 unmatched, 1 a candidate too far, 2 matched
    auto& done = g_scratch.done;
    done.assign(frame.n_commands, 0);
    // Paired by its place in the list alone (GapByOrder): the draws after it
    // do not take its motion for something to agree with.
    auto& by_gap = g_scratch.by_gap;
    by_gap.assign(frame.n_commands, 0);
    // Paired by the map draw item it is (rule 0): the pair is the game's own
    // word, and no later rule shows the draw unmoved.
    auto& by_item = g_scratch.by_item;
    by_item.assign(frame.n_commands, 0);
    // Pairing is led by motion, not by the nearest draw of the same look: a
    // field is a grid of tiles that look alike, and its animated ones trade
    // looks with their neighbours from frame to frame (the sea), so the
    // nearest look-alike is often the tile next door, and one wrong pair
    // takes a neighbour's and the fault runs down the row (the owner,
    // 2026-11-13: holes in a chequer pattern over the sea).
    //
    // First each surface's commonest motion, voted by its draws' nearest
    // look-alikes (the sky moves apart from the ground). Then, in list order,
    // each draw takes the kept draw of its look or of its shape whose motion
    // is closest to that vote or to what the last paired draw of its surface
    // did - within kAgree. A
    // draw that agrees with nothing but has a look nearly its own (a sprite
    // walking against the scroll) takes the nearest of that look.
    constexpr float kAgree = 5.0f;       // target pixels
    constexpr float kShapeOnly = 1.0f;   // what a pair by shape alone gives away to one by look
    auto& votes = g_scratch.votes;       // sorted by surface; after the count, one a surface
    votes.clear();
    {
        // The frame's looks, sorted, to tell a look drawn once.
        auto& now_looks = g_scratch.now_looks;
        now_looks.clear();
        for (U i = 0; i < frame.n_commands; ++i)
            if (IsDraw(frame.commands[i])) now_looks.push_back(cur[i].exact);
        std::sort(now_looks.begin(), now_looks.end());
        for (U i = 0; i < frame.n_commands; ++i) {
            const Command& c = frame.commands[i];
            if (!IsDraw(c)) continue;
            const Vertex& at = frame.vertices[c.first];
            int k = -1;
            float k_d = 0;
            const U kept_looks = EachUnused(g_by_exact, &Entry::exact, cur[i].exact, [&](int j) {
                const Vertex& q = g_vertices[g_entries[j].first];
                const float d = (q.x - at.x) * (q.x - at.x) + (q.y - at.y) * (q.y - at.y);
                if (k < 0 || d < k_d) k = j, k_d = d;
            });
            if (k < 0) continue;
            const Vertex& p = g_vertices[g_entries[k].first];
            const std::int64_t cx = std::llround((p.x - at.x) / 2), cy = std::llround((p.y - at.y) / 2);
            const auto range = std::equal_range(now_looks.begin(), now_looks.end(), cur[i].exact);
            const bool lone = kept_looks == 1 && range.second - range.first == 1 && k_d <= cap;
            votes.push_back({SurfaceOf(c), cx * 100000 + cy,
                             static_cast<float>(cx) * 2, static_cast<float>(cy) * 2, lone});
        }
        // A surface with looks drawn once votes by those alone. A row of
        // pieces that look alike (a hedge, 41 pixels a piece) has its nearest
        // look-alike a piece over once the picture moves more than half a
        // piece a frame: the nearest gave +19 where the ground under it went
        // -22, the vote took it, and the pieces with a look of their own went
        // by shape with the piece beside their own, or the right way alone,
        // and the row opened (the owner, 2026-11-15: gaps as the camera pans;
        // Frame_Counter 888 of worldMapAndAreaTransition at 21:9). A look
        // drawn once in each frame has one place it can have come from.
        std::sort(votes.begin(), votes.end(), [](const Vote& a, const Vote& b) {
            if (a.surface != b.surface) return a.surface < b.surface;
            if (a.lone != b.lone) return a.lone;
            return a.cell < b.cell;
        });
        auto& winners = g_scratch.winners;
        winners.clear();
        std::size_t run = 0, best = 0;
        bool lone_only = false;
        for (std::size_t i = 0; i < votes.size(); ++i) {
            const bool same_surface = i > 0 && votes[i].surface == votes[i - 1].surface;
            if (!same_surface) lone_only = votes[i].lone;
            if (lone_only && !votes[i].lone) continue;
            run = (same_surface && votes[i].cell == votes[i - 1].cell) ? run + 1 : 1;
            if (!same_surface) {
                winners.push_back(votes[i]);
                best = 0;
            }
            if (run > best) {
                best = run;
                winners.back() = votes[i];
            }
        }
        votes.swap(winners);
    }
    // The draw list's own order: the longest run of looks the two lists
    // share, in order. A window's text is drawn in the same order every
    // frame, where the nearest letter of the same look is often another
    // word's (the sweep of 2026-11-13: a sliding window's digits traded
    // places). align[command] is the kept entry, -1 for none.
    auto& align = g_scratch.align;
    align.assign(frame.n_commands, -1);
    {
      auto& cmd = g_scratch.align_cmd;
      auto& a = g_scratch.align_a;
      cmd.clear();
      a.clear();
      for (U i = 0; i < frame.n_commands; ++i) {
        const Command& c = frame.commands[i];
        if (!IsDraw(c)) continue;
        cmd.push_back(i);
        a.push_back(cur[i].exact);
      }
        const std::size_t n = a.size(), m = g_entries.size();
        std::size_t pre = 0, suf = 0;
        while (pre < n && pre < m && a[pre] == g_entries[pre].exact) align[cmd[pre]] = static_cast<int>(pre), ++pre;
        while (suf < n - pre && suf < m - pre && a[n - 1 - suf] == g_entries[m - 1 - suf].exact)
            align[cmd[n - 1 - suf]] = static_cast<int>(m - 1 - suf), ++suf;
        const std::size_t N = n - pre - suf, M = m - pre - suf;
        if (N > 0 && M > 0 && N * M <= 8000000) {
          auto& t = g_scratch.align_t;
          t.assign((N + 1) * (M + 1), 0);
          const auto T = [&](std::size_t i, std::size_t j) -> unsigned short& { return t[i * (M + 1) + j]; };
          // The table runs on the game's thread inside the frame's wait: past
          // kOrderBudgetMs it is dropped, and the middle of the list pairs
          // without an order, so the next frame is not made late.
          constexpr double kOrderBudgetMs = 8.0;
          const std::uint64_t start = bof3::os::Counter();
          const std::uint64_t budget =
              static_cast<std::uint64_t>(kOrderBudgetMs * static_cast<double>(bof3::os::CounterFrequency()) / 1000.0);
          bool timed_out = false;
          for (std::size_t i = N; i-- > 0 && !timed_out;) {
            for (std::size_t j = M; j-- > 0;)
              T(i, j) = a[pre + i] == g_entries[pre + j].exact ? static_cast<unsigned short>(T(i + 1, j + 1) + 1)
                                                               : std::max(T(i + 1, j), T(i, j + 1));
            if ((i & 15) == 0 && bof3::os::Counter() - start > budget) timed_out = true;
          }
            if (timed_out) {
                ++s.order_dropped;
                static bool said;
                if (!said) {
                    said = true;
                    bof3::Log("interp      an order table of %u x %u draws ran past %.0f ms and was dropped (logged once)",
                              static_cast<U>(N), static_cast<U>(M), kOrderBudgetMs);
                }
            }
            for (std::size_t i = 0, j = 0; !timed_out && i < N && j < M;) {
                if (a[pre + i] == g_entries[pre + j].exact) align[cmd[pre + i]] = static_cast<int>(pre + j), ++i, ++j;
                else if (T(i + 1, j) >= T(i, j + 1)) ++i;
                else ++j;
            }
        }
    }
    // The motion draw i's partner by order gives it; false when it has none.
    const auto AlignMotion = [&](U i, float* dx, float* dy) {
        const Command& c = frame.commands[i];
        if (!IsDraw(c) || align[i] < 0) return false;
        const Vertex& p = g_vertices[g_entries[align[i]].first];
        *dx = p.x - frame.vertices[c.first].x;
        *dy = p.y - frame.vertices[c.first].y;
        return true;
    };
    // A partner by order counts when a neighbour in the list, with its own
    // partner by order, moves the same way - of any surface: a window's
    // letters are a texture each (the fourth sweep, a battle window's text).
    const auto AlignAgrees = [&](U i) {
        float dx, dy, ox, oy;
        if (!AlignMotion(i, &dx, &dy) || g_entries[align[i]].used) return false;
        for (int dir = -1; dir <= 1; dir += 2) {
            int seen = 0;
            for (std::int64_t j = static_cast<std::int64_t>(i) + dir; j >= 0 && j < static_cast<std::int64_t>(frame.n_commands) && seen < 6; j += dir) {
                const Command& o = frame.commands[j];
                if (!IsDraw(o)) continue;
                ++seen;
                if (!AlignMotion(static_cast<U>(j), &ox, &oy)) continue;
                if ((ox - dx) * (ox - dx) + (oy - dy) * (oy - dy) <= 2.0f * 2.0f) return true;
                break;
            }
        }
        return false;
    };
    // The kept draw a draw stands in for by the list's order alone: the
    // nearest draws before and after it with partners by order, and the kept
    // draws lying between those two partners. A figure's cel that changed is
    // another texture, so nothing of its look is left to find it by; its
    // place in the list is. The rule is kept to figures: both draws are
    // alone on their surfaces, which a tile of the ground is not, and both
    // are upright on the screen, which a tile of the sea (a surface each) is
    // not. Tiles have the rules above; without the first test a ground tile
    // coming in at the edge took the place of one that left. The draws next to it may have no partner either
    // - a tile that came in at the picture's edge is sorted in beside it -
    // so of the kept draws in the gap it is the nearest, within half the cap:
    // the tile is the picture's width away, and the man's wider cel had its
    // corner 26 pixels from the old one's, the scene's step and the arm's.
    // -1 for none.
    const auto GapByOrder = [&](U index) {
        constexpr int kGap = 4;   // draws without a partner looked past, each way
        const Command& c = frame.commands[index];
        if (!cur[index].alone || !Upright(frame.vertices + c.first, c.count)) return -1;
        int before = -1, after = -1, seen = 0;
        for (std::int64_t j = static_cast<std::int64_t>(index) - 1; j >= 0 && seen < kGap; --j) {
            if (!IsDraw(frame.commands[j])) continue;
            ++seen;
            if (align[j] >= 0) {
                before = align[j];
                break;
            }
        }
        seen = 0;
        for (U j = index + 1; j < frame.n_commands && seen < kGap; ++j) {
            if (!IsDraw(frame.commands[j])) continue;
            ++seen;
            if (align[j] >= 0) {
                after = align[j];
                break;
            }
        }
        if (before < 0 || after <= before + 1 || after > before + 1 + kGap) return -1;
        const Vertex& at = frame.vertices[c.first];
        int best = -1;
        float best_d = cap / 4;
        for (int k = before + 1; k < after; ++k) {
            const Entry& e = g_entries[k];
            if (e.used || !e.alone || e.count != c.count || !Upright(g_vertices.data() + e.first, e.count)) continue;
            const Vertex& p = g_vertices[e.first];
            const float d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y);
            if (d <= best_d) best = k, best_d = d;
        }
        return best;
    };
    // A leap among the still: a pair that is not the draw's partner by order,
    // that moves it further than a sixth of the cap, while of the kLeapReach
    // draws before it in the list and of those after it, some have a partner
    // by order that leaves them still (a quarter of the leap at most) and none
    // has one that takes it the leap's way (within a quarter of it). The dark
    // copy's own letters can have partners by order that go anywhere: they
    // are neither. A thing that moves keeps its
    // place in the list, or moves with what is drawn around it; a draw that
    // changes its place in the list and its place in the picture at once,
    // between draws that did neither, is another thing with the same look.
    //
    // A shop's list draws the row under the hand a second time: a dark copy
    // of its letters and price, then the bullet, the letters and the price
    // again, raised. When the hand goes to another row those draws come at
    // that row's place in the list. Their looks are drawn once (the dark
    // copy's letters and price are surfaces of their own), so each voted the
    // row's step for its surface, agreed with it, took the old row's draw and
    // was shown half a row from its row for one in-between, the raised bullet
    // after it with it; and where the rows below held look-alikes (a price, a
    // letter), they took the step from the draw before them, six rows of the
    // list shown half a row down (the owner, 2026-11-21: the bullets jump as
    // the hand goes up the shop's list; Frame_Counter 687 and 571 of
    // ultrawideMerchantCull). The hand itself is its partner by order and
    // still slides. Upright, textured draws only: a figure's sprite the game
    // names goes by rule 0 before this is asked.
    constexpr int kLeapReach = 24;
    const auto Leaps = [&](U i, const Entry& e) {
        if (align[i] >= 0 && &e == &g_entries[align[i]]) return false;
        const Command& c = frame.commands[i];
        if (!c.state.texture || !Upright(frame.vertices + c.first, c.count)) return false;
        const Vertex& p = g_vertices[e.first];
        const Vertex& at = frame.vertices[c.first];
        const float m2 = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y);
        if (m2 <= cap / 36) return false;
        const float mx = p.x - at.x, my = p.y - at.y;
        for (int dir = -1; dir <= 1; dir += 2) {
            bool still = false;
            int seen = 0;
            for (std::int64_t j = static_cast<std::int64_t>(i) + dir; j >= 0 && j < static_cast<std::int64_t>(frame.n_commands) && seen < kLeapReach; j += dir) {
                if (!IsDraw(frame.commands[j])) continue;
                ++seen;
                float ox, oy;
                if (!AlignMotion(static_cast<U>(j), &ox, &oy)) continue;
                if (((ox - mx) * (ox - mx) + (oy - my) * (oy - my)) * 16 <= m2) return false;   // it goes with a neighbour
                if ((ox * ox + oy * oy) * 16 <= m2) still = true;
            }
            if (!still) return false;
        }
        if (opt.debug) bof3::Log("interp-dbg  LEAP cmd %u at (%.1f, %.1f) from (%.1f, %.1f)", i, at.x, at.y, p.x, p.y);
        return true;
    };
    // Rule 0, before every other: a draw the game named (interp_ident.h)
    // goes with the kept draw of the same object, by the step of the place
    // the object stands at, whole - whatever its cel, its texture and its box
    // did. A figure's cel that changed needed three rules to guess at (a cel
    // by shape, a cel by its place in the list, the motion its kept draw was
    // shown with), and the last gives none on the first frame of a walk: the
    // party stood for one in-between while the town went halfway (section 6,
    // item 19). The game knows which object it drew and where it stands.
    // Nothing is told of it, as of a draw found by its place: the tile after
    // a figure in the list must not take the figure's motion to agree with.
    // A kept draw with a name is no other draw's candidate, paired or not: a
    // figure that left the picture is not what a new piece of it came from.
    if (opt.debug)
        for (const DrawNote& n : g_notes)
            if (n.object != 0) bof3::Log("interp-dbg  NOTE cmd %u object %08X stands (%.1f, %.1f)", n.index, n.object, n.x, n.y);
    // Rule 0 for the ground: a draw that is a map draw item goes with the
    // kept draw of the same item, vertex by vertex, halfway. A field's ground
    // is hundreds of quads of one look (521 of 970 draws on Mt. Gauss), and
    // what told them apart was a motion the whole surface was taken to share.
    // While the camera turns it shares none: every quad goes its own way, the
    // surface's vote and "what the last draw did" are a tile off for most of
    // the picture, some quads took the quad beside their own and some stood,
    // and the ground opened along their edges for one in-between (the owner,
    // 2026-11-28: a terrain seam as the camera pans; Frame_Counter 1495 and
    // 1605 of mtGaussTearing). The item is the view cell's for as long as the
    // cell is in the view's ring, and the pool hands a freed number out again
    // only after every other free one, so the kept draw of the same number
    // is the same quad a frame ago. Its corners may move differently - that
    // is a turn - so the pair is not asked to be rigid, only within the cap.
    // A kept item is no other draw's candidate: a quad that came into the
    // view has no pair, and goes by the corners it shares (rule 6).
    if (ItemRuleOn()) {
      auto& kept_of = g_scratch.kept_of;  // item -> kept entry, -1 none
      kept_of.assign(kept_of.size(), -1);
      for (std::size_t k = 0; k < g_entries.size(); ++k) {
        const U item = g_entries[k].item;
        if (item == 0) continue;
        if (item >= kept_of.size()) kept_of.resize(item + 1, -1);
        kept_of[item] = static_cast<int>(k);
      }
        for (U i = 0; i < frame.n_commands; ++i) {
            const Command& c = frame.commands[i];
            const DrawNote* note = IsDraw(c) ? NoteOf(i) : nullptr;
            if (!note || note->item == 0 || note->item >= kept_of.size() || kept_of[note->item] < 0) continue;
            Entry& e = g_entries[kept_of[note->item]];
            if (e.used || e.count != c.count) continue;
            if (opt.debug) bof3::Log("interp-dbg  ITEM cmd %u item %u", i, note->item);
            if (!Pair(i, e, true)) continue;
            done[i] = 2;
            by_item[i] = 1;
            ++s.exact;
            ++s.by_item;
        }
        for (Entry& e : g_entries)
            if (e.item != 0) e.used = true;
    }
    if (IdentRuleOn()) {
        // An object that is a slot, not a figure: the three party records
        // (0x802D40, 0x802E8C, 0x802FD8) hold the battle's order in a battle
        // and the field's on the field, and the game writes the figures into
        // them again as a battle ends. At Frame_Counter 1958 of the owner's
        // quicksave (2026-12-16) the three stood where they had stood, each
        // under the next record's address, and rule 0 slid two of them
        // 61 and 64 px toward their records' old places for one in-between
        // (docs/frame-interpolation.md section 6, item 24). An object is taken
        // as relabelled when it left its place, another named object stood
        // last frame where it stands now, and another named object stands now
        // where it stood: the names moved, not the figures. A walk's
        // followers trail the leader by many frames, never by one, so a walk
        // does not meet both. A relabelled object's draws go to the look
        // rules, and its kept draw is a candidate for them.
        auto& relabelled = g_scratch.relabelled;
        relabelled.clear();
        {
            constexpr float kSame = 0.5f;   // target px: a place the game gives again is the same float
            auto same = [](float ax, float ay, float bx, float by) { return std::fabs(ax - bx) <= kSame && std::fabs(ay - by) <= kSame; };
            for (const DrawNote& n : g_notes) {
                if (n.object == 0) continue;
                const Entry* own = nullptr;
                for (const Entry& e : g_entries)
                    if (e.object == n.object) { own = &e; break; }
                if (!own || same(own->ax, own->ay, n.x, n.y)) continue;
                bool other_stood_here = false, other_stands_there = false;
                for (const Entry& e : g_entries)
                    if (e.object != 0 && e.object != n.object && same(e.ax, e.ay, n.x, n.y)) other_stood_here = true;
                for (const DrawNote& m : g_notes)
                    if (m.object != 0 && m.object != n.object && same(own->ax, own->ay, m.x, m.y)) other_stands_there = true;
                if (!other_stood_here || !other_stands_there) continue;
                relabelled.push_back(n.object);
                if (opt.debug)
                    bof3::Log("interp-dbg  RELABEL cmd %u object %08X stands (%.1f, %.1f) stood (%.1f, %.1f): another object's place each way", n.index,
                              n.object, n.x, n.y, own->ax, own->ay);
            }
        }
        auto is_relabelled = [](U object) {
          return std::find(g_scratch.relabelled.begin(), g_scratch.relabelled.end(), object) !=
                 g_scratch.relabelled.end();
        };
        s.relabelled = static_cast<U>(relabelled.size());
        for (U i = 0; i < frame.n_commands; ++i) {
            const Command& c = frame.commands[i];
            const DrawNote* note = IsDraw(c) ? NoteOf(i) : nullptr;
            if (!note || note->object == 0 || is_relabelled(note->object)) continue;
            for (Entry& e : g_entries) {
                if (e.object != note->object || e.used) continue;
                const float dx = e.ax - note->x, dy = e.ay - note->y;
                if (dx * dx + dy * dy > cap) break;
                if (opt.debug)
                    bof3::Log("interp-dbg  IDENT cmd %u object %08X tex %u at (%.1f, %.1f) stands (%.1f, %.1f) d (%.1f, %.1f)", i, note->object,
                              SurfaceId(SurfaceOf(c)), frame.vertices[c.first].x, frame.vertices[c.first].y, note->x, note->y, dx, dy);
                e.used = true;
                half_dx[i] = dx * 0.5f;
                half_dy[i] = dy * 0.5f;
                if (dx != 0 || dy != 0) {
                    ++s.moved;
                    Vertex* o = out + c.first;
                    for (U k = 0; k < c.count; ++k) o[k].x += dx * 0.5f, o[k].y += dy * 0.5f;
                }
                done[i] = 2;
                by_gap[i] = 1;
                ++s.exact;
                ++s.by_ident;
                break;
            }
        }
        for (Entry& e : g_entries)
            if (e.object != 0 && !is_relabelled(e.object)) e.used = true;
    }
    auto& last = g_scratch.last;  // a frame binds tens of surfaces: a linear search
    last.clear();
    for (U i = 0; i < frame.n_commands; ++i) {
        const Command& c = frame.commands[i];
        if (!IsDraw(c)) continue;
        ++s.draws;
        if (done[i] == 2) continue;   // rule 0 has it
        const Vertex& at = frame.vertices[c.first];
        const Entry& e = cur[i];
        const void* surface = SurfaceOf(c);
        // What to agree with: the surface's vote, and what its last paired draw did.
        float want[3][2] = {};
        int wants = 0;
        for (const Vote& v : votes)
            if (v.surface == surface) want[wants][0] = v.dx, want[wants][1] = v.dy, wants = 1;
        Last* mine = nullptr;
        for (Last& l : last)
            if (l.surface == surface) mine = &l;
        if (mine) want[wants][0] = mine->dx, want[wants][1] = mine->dy, ++wants;
        // The draw before this one in the list, when it was paired.
        int prev_paired = -1;
        for (std::int64_t j = static_cast<std::int64_t>(i) - 1; j >= 0; --j) {
            const Command& o = frame.commands[j];
            if (!IsDraw(o)) continue;
            if (done[j] == 2 && !by_gap[j]) prev_paired = static_cast<int>(j);
            break;
        }
        // ... and what it did: a thing's pieces are drawn together, whatever
        // their textures (a window's letters), and a far plank of the bridge
        // within kAgree of the vote was still a row off (the owner,
        // 2026-11-13: thin seams along the bridge).
        if (prev_paired >= 0) want[wants][0] = half_dx[prev_paired] * 2, want[wants][1] = half_dy[prev_paired] * 2, ++wants;

        int best = -1, nearest_look = -1;
        float best_cost = 0, second_cost = 1e9f, nearest_d = 0;
        bool best_is_look = false;
        const auto Try = [&](int k, bool look) {
            const Vertex& p = g_vertices[g_entries[k].first];
            const float dx = p.x - at.x, dy = p.y - at.y;
            float cost = 1e9f;
            for (int w = 0; w < wants; ++w)
                cost = std::min(cost, std::sqrt((dx - want[w][0]) * (dx - want[w][0]) + (dy - want[w][1]) * (dy - want[w][1])));
            cost += look ? 0 : kShapeOnly;
            if (best < 0 || cost < best_cost) {
                if (best >= 0) second_cost = best_cost;
                best = k, best_cost = cost, best_is_look = look;
            } else if (cost < second_cost) {
                second_cost = cost;
            }
            const float d = dx * dx + dy * dy;
            if (look && (nearest_look < 0 || d < nearest_d)) nearest_look = k, nearest_d = d;
        };
        const U looks = EachUnused(g_by_exact, &Entry::exact, e.exact, [&](int k) { Try(k, true); });
        EachUnused(g_by_loose, &Entry::loose, e.loose, [&](int k) {
            if (g_entries[k].exact != e.exact) Try(k, false);
        });
        const bool any = best >= 0;
        // Agreeing, or standing well clear of the next best: a part of the
        // scene with a motion of its own on a surface it shares (the bridge
        // over the sea) agrees with neither the vote nor its neighbour, and
        // has one candidate near and the rest a piece away.
        const bool clear = best_cost <= kAgree * 4 && best_cost * 2.5f < second_cost;
        const bool agrees = best >= 0 && best_cost <= kAgree;
        if (opt.debug) {
            float ax = 0, ay = 0;
            const bool am = AlignMotion(i, &ax, &ay);
            bof3::Log("interp-dbg  DECIDE cmd %u tex %u at (%.1f, %.1f) looks %u best %d cost %.1f second %.1f look %d wants %d (%.1f, %.1f) (%.1f, %.1f) align %d d (%.1f, %.1f) used %d agrees %d",
                      i, SurfaceId(surface), at.x, at.y, looks, best, best_cost, second_cost, best_is_look, wants, want[0][0], want[0][1],
                      want[1][0], want[1][1], align[i], ax, ay, am && g_entries[align[i]].used, am && AlignAgrees(i));
        }
        // The partner by order first, where its neighbours bear it out, over
        // a candidate that merely agrees with the vote: a list's letter took
        // the same letter of the line above (the fifth sweep, the shop's
        // list). A field of look-alike tiles that gained a row pairs by
        // order a whole row off, and every neighbour bears that out too -
        // the test below on a common look is what stops that. Two windows of one page
        // sliding opposite ways (a menu changing screens) have two motions
        // and one vote, and the vote paired half of one window's letters
        // with the other's (the sweep of 2026-11-13).
        bool by_order = AlignAgrees(i);
        if (by_order && looks > 2) {
            // A common look (a field's tiles) by order only as far as its
            // surface is known to move: by order a carpet's tiles paired a
            // tile off and left holes (the third sweep, bossAndFlash).
            float ax = 0, ay = 0, known = 0;
            AlignMotion(i, &ax, &ay);
            for (int w = 0; w < wants; ++w) known = std::max(known, std::sqrt(want[w][0] * want[w][0] + want[w][1] * want[w][1]));
            if (prev_paired >= 0)
                known = std::max(known, 2 * std::sqrt(half_dx[prev_paired] * half_dx[prev_paired] + half_dy[prev_paired] * half_dy[prev_paired]));
            if (std::sqrt(ax * ax + ay * ay) > known + kAgree) by_order = false;
        }
        if (by_order && agrees && align[i] != best) {
            // ... and gives way to a candidate that agrees better with what
            // is known than it does itself.
            float ax = 0, ay = 0, cost = 1e9f;
            AlignMotion(i, &ax, &ay);
            for (int w = 0; w < wants; ++w)
                cost = std::min(cost, std::sqrt((ax - want[w][0]) * (ax - want[w][0]) + (ay - want[w][1]) * (ay - want[w][1])));
            if (cost > best_cost + 1.0f) by_order = false;
        }
        // A paired draw's motion is what the next draw of its surface agrees with.
        const auto Remember = [&] {
            done[i] = 2;
            if (mine) mine->dx = half_dx[i] * 2, mine->dy = half_dy[i] * 2;
            else last.push_back({surface, half_dx[i] * 2, half_dy[i] * 2});
        };
        if (by_order && Pair(i, g_entries[align[i]])) {
            Remember();
            ++s.exact;
            ++s.by_order;
        } else if (best >= 0 && !best_is_look && !agrees && clear && Carry(i, g_entries[best])) {
            // By shape alone and agreeing with nothing: a cel that changed.
            Remember();
            ++s.loose;
            ++s.carried;
        } else if (best >= 0 && (agrees || clear) && !Leaps(i, g_entries[best]) && Pair(i, g_entries[best])) {
            Remember();
            ++(best_is_look ? s.exact : s.loose);
        } else if (nearest_look >= 0 && looks <= 2 && nearest_d <= cap / 16 && !Leaps(i, g_entries[nearest_look]) &&
                   Pair(i, g_entries[nearest_look])) {
            // Within a quarter of the cap: a line of text that changed has
            // letters whose only look-alike is a letter of the old line, and
            // they slid in from where those stood (the sixth sweep, the
            // shop's message bar).
            Remember();
            ++s.exact;
            ++s.lone;
        } else if (const int gap = looks == 0 ? GapByOrder(i) : -1; gap >= 0 && Carry(i, g_entries[gap])) {
            // A cel that changed its box and its texture: no candidate by
            // look, and none by shape, or only some other thing's. A man
            // waving beside a path has a new cel one frame in five, another
            // texture in a box of another size; with no pair he was shown
            // where the frame has him while the ground under him went halfway
            // (the owner, 2026-11-15: a figure that wiggles as the party walks
            // past). The kept draw in his place in the list is him, and he
            // takes the motion it was shown with, as any changed cel. Nothing
            // is told of it: a figure is followed in the list by a tile of the
            // ground or the sea, which must not take a carried motion for one
            // to agree with.
            done[i] = 2;
            by_gap[i] = 1;
            ++s.loose;
            ++s.by_gap;
        } else if (any) {
            done[i] = 1;
            ++s.far_;
            if (opt.debug) {
                const Vertex& p = g_vertices[g_entries[best].first];
                bof3::Log("interp-dbg  FAIL cmd %u n %u tex %u at (%.1f, %.1f) ext (%.1f, %.1f) looks %u best cost %.1f look %d d (%.1f, %.1f) wants %d (%.1f, %.1f) (%.1f, %.1f)",
                          i, c.count, SurfaceId(surface), at.x, at.y, frame.vertices[c.first + c.count - 1].x - at.x,
                          frame.vertices[c.first + c.count - 1].y - at.y, looks, best_cost, best_is_look, p.x - at.x, p.y - at.y,
                          wants, want[0][0], want[0][1], want[1][0], want[1][1]);
            }
        } else {
            ++s.unmatched;
        }
    }
    // A draw with no pair - one that came into the picture this frame, or
    // one cut by the picture's edge - goes with its neighbours: the nearest
    // matched draw of the same surface and state within kReach commands of it
    // in the list and within the cap of it in the picture. Standing still
    // beside draws that moved half a step, it opened a gap one picture in two
    // (the owner, 2026-11-13: a chequered look at the edges).
    constexpr int kReach = 48;
    auto& follow = g_scratch.follow;
    follow.clear();
    const int n = static_cast<int>(frame.n_commands);
    for (int i = 0; i < n; ++i) {
        const Command& c = frame.commands[i];
        if (!IsDraw(c) || done[i] == 2) continue;
        // Textured draws alone: a flat one with no pair is a fade or a tint
        // whose colour changed, and following a window's ground it uncovered
        // a strip of the picture (the sweep of 2026-11-13, the world map).
        if (!c.state.texture) continue;
        // Vertex by vertex: each takes the motion of the vertex it shares with
        // a paired draw of its surface near it in the list - a mesh's pieces
        // are drawn together, and share their corners. Moved as one block by
        // a neighbour's first vertex, a plank entering at the far end of the
        // swaying bridge (its rows of planks bob in turn) no longer met the
        // plank beside it (the owner, 2026-11-13: a seam at the upper right).
        bool any = false;
        float first_dx = 0, first_dy = 0;
        Vertex* o = out + c.first;
        for (U k = 0; k < c.count; ++k) {
            const Vertex& v = frame.vertices[c.first + k];
            // Only a corner it shares (within half a pixel): the rest of a
            // piece that came in at the picture's edge stays at the edge. A
            // new sliver of sky at the right edge, moved whole with the sky
            // beside it, left the last column bare one in-between in sixteen
            // (the owner, 2026-11-13: a black line at the upper right).
            float best_d = 0.26f, mx = 0, my = 0;
            bool found = false;
            for (int j = std::max(0, i - kReach); j < std::min(n, i + kReach + 1); ++j) {
                const Command& q = frame.commands[j];
                if (done[j] != 2 || q.kind != Cmd::kDraw) continue;
                const bool same_surface = SurfaceOf(c) == SurfaceOf(q);
                if (!same_surface || q.state.blend_enable != c.state.blend_enable || q.state.topology != c.state.topology) continue;
                for (U m = 0; m < q.count; ++m) {
                    const Vertex& p = frame.vertices[q.first + m];
                    const float dx = p.x - v.x, dy = p.y - v.y, d = dx * dx + dy * dy;
                    if (d < best_d) {
                        best_d = d;
                        mx = out[q.first + m].x - p.x;
                        my = out[q.first + m].y - p.y;
                        found = true;
                    }
                }
            }
            if (!found) continue;
            o[k].x += mx;
            o[k].y += my;
            if (!any) first_dx = mx, first_dy = my;
            any = true;
        }
        if (!any) continue;
        ++s.followed;
        follow.push_back({static_cast<U>(i), first_dx, first_dy});
    }
    for (const Follow& f : follow) half_dx[f.i] = f.dx, half_dy[f.i] = f.dy;
    // BOF3X_INTERP_STATS: a line for each named draw - the half step it is
    // shown with, the half step of the place its object stands at, and the
    // picture's (the median over the paired draws with no name): a figure's
    // motion against what the game says it was, with rule 0 on or off.
    if (opt.figures && !g_notes.empty()) {
        auto& gx = g_scratch.gx;
        auto& gy = g_scratch.gy;
        gx.clear();
        gy.clear();
        for (U i = 0; i < frame.n_commands; ++i)
            if (done[i] == 2 && (!NoteOf(i) || NoteOf(i)->object == 0))
                gx.push_back(half_dx[i]), gy.push_back(half_dy[i]);
        float mx = 0, my = 0;
        if (!gx.empty()) {
            std::nth_element(gx.begin(), gx.begin() + gx.size() / 2, gx.end());
            std::nth_element(gy.begin(), gy.begin() + gy.size() / 2, gy.end());
            mx = gx[gx.size() / 2], my = gy[gy.size() / 2];
        }
        for (const DrawNote& n : g_notes) {
            if (n.index >= frame.n_commands || n.object == 0) continue;
            int kept = 0;
            float tx = 0, ty = 0;
            for (const Entry& e : g_entries)
                if (e.object == n.object) kept = 1, tx = (e.ax - n.x) * 0.5f, ty = (e.ay - n.y) * 0.5f;
            bof3::Log("interp-fig  fc %u object %08X paired %d shown (%.2f, %.2f) kept %d stands (%.2f, %.2f) picture "
                      "(%.2f, %.2f)",
                      opt.figures_fc, n.object, done[n.index] == 2, half_dx[n.index], half_dy[n.index], kept, tx, ty,
                      mx, my);
        }
    }
    // The last word: a surface whose draws touch in the picture and follow
    // each other in the list is a mesh or a line of text, and its pieces
    // move alike. Where several neighbours go different ways the pairing is
    // wrong somewhere, and halfway shows holes or scrambled letters (the
    // sweep of 2026-11-13: a spell's sphere, the desert floor, a dragon's
    // breath). Such a run of the list is shown where the frame has it, whole.
    auto& runs = g_scratch.runs;
    auto& run_of = g_scratch.run_of;
    runs.clear();
    run_of.assign(frame.n_commands, 0);
    {
        const void* surface = nullptr;
        bool blend = false, open = false;
        float px0 = 0, py0 = 0, px1 = 0, py1 = 0, pmx = 0, pmy = 0;
        U prev = 0;
        // Where two touching draws share corners (half a pixel), the corners
        // say whether they go different ways: 1 when a shared corner parts in
        // the in-between, 0 when all stay together, -1 when they share none.
        // A mesh that changes shape between two frames has neighbours whose
        // first vertices move differently and whose shared corners do not
        // part: the rope bridge's deck lifts every other row of planks 5
        // pixels one frame in four, and by first vertices its runs of two and
        // three tiles were shown unmoved beside moved ones (the owner,
        // 2026-11-13: a step in the far planks, hairlines between them).
        const auto SharedCornersPart = [&](const Command& a, const Command& b) {
            int shared = -1;
            for (U k = 0; k < a.count; ++k) {
                const Vertex& p = frame.vertices[a.first + k];
                for (U m = 0; m < b.count; ++m) {
                    const Vertex& q = frame.vertices[b.first + m];
                    if ((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) > 0.25f) continue;
                    shared = 0;
                    const float ex = (out[a.first + k].x - p.x) - (out[b.first + m].x - q.x);
                    const float ey = (out[a.first + k].y - p.y) - (out[b.first + m].y - q.y);
                    if (ex * ex + ey * ey > 0.75f * 0.75f) return 1;
                }
            }
            return shared;
        };
        // Two letters of a line: the font gives each letter a surface of its
        // own, drawn with the same texture coordinates and the same box, so
        // a line of text is a run of surfaces, one a letter. Where a line
        // changes outright, its new letters pair with whatever stood at the
        // surface's vote - another letter of the old line by shape, the same
        // letter of another word, a partner by order in another place - and
        // halfway they slid in from there (the shop, Frame_Counter 1860:
        // "Def1 Wgt0" to "Buy an item"; 1788, the list's letters).
        const auto LettersAlike = [&](const Command& a, const Command& b) {
            if (!a.state.texture || !b.state.texture || SurfaceOf(a) == SurfaceOf(b) || a.count != b.count) return false;
            const Vertex* p = frame.vertices + a.first;
            const Vertex* q = frame.vertices + b.first;
            // ... upright on the screen, as a letter is. The sea's tiles are
            // a surface each with the same coordinates and box too, and in a
            // run of their own one break left holes in the sea (bridgeWalk,
            // Frame_Counter 1452); seen from the camera they are not upright.
            if (!Upright(p, a.count)) return false;
            for (U k = 0; k < a.count; ++k) {
                if (p[k].u != q[k].u || p[k].v != q[k].v) return false;
                const float ex = (p[k].x - p[0].x) - (q[k].x - q[0].x), ey = (p[k].y - p[0].y) - (q[k].y - q[0].y);
                if (ex * ex + ey * ey > 0.25f) return false;
            }
            return true;
        };
        for (U i = 0; i < frame.n_commands; ++i) {
            const Command& c = frame.commands[i];
            if (!IsDraw(c)) continue;
            const Vertex* v = frame.vertices + c.first;
            float x0 = v[0].x, x1 = v[0].x, y0 = v[0].y, y1 = v[0].y;
            for (U k = 1; k < c.count; ++k) {
                x0 = std::min(x0, v[k].x), x1 = std::max(x1, v[k].x);
                y0 = std::min(y0, v[k].y), y1 = std::max(y1, v[k].y);
            }
            const float mx = half_dx[i] * 2, my = half_dy[i] * 2;
            const bool same_blend = open && (c.state.blend_enable != 0) == blend;
            const bool letter = same_blend && SurfaceOf(c) != surface && LettersAlike(frame.commands[prev], c);
            const bool same = same_blend && (SurfaceOf(c) == surface || letter);
            if (letter) runs.back().letters = true;
            if (!same) {
                runs.push_back({0, 0, 0, false, false});
                surface = SurfaceOf(c), blend = c.state.blend_enable != 0, open = true;
            } else if (x0 <= px1 + 2 && px0 <= x1 + 2 && y0 <= py1 + 2 && py0 <= y1 + 2) {
                const int part = SharedCornersPart(frame.commands[prev], c);
                const float d = std::sqrt((mx - pmx) * (mx - pmx) + (my - pmy) * (my - pmy));
                const float big = std::sqrt(std::max(mx * mx + my * my, pmx * pmx + pmy * pmy));
                const bool differ = d > std::max(4.0f, big * 0.5f);
                // Neighbours whose corners stay together and whose first
                // vertices differ count only in a run where some corner does
                // part: a spell's sphere, whose facets trade looks, keeps most
                // of its corners and shows streaks (bossAndFlash,
                // Frame_Counter 3470); the deck parts none.
                if (part > 0) ++runs.back().breaks, runs.back().parted = true;
                else if (part < 0 && differ) ++runs.back().breaks;
                else if (differ) ++runs.back().soft;
            }
            ++runs.back().n;
            run_of[i] = static_cast<U>(runs.size() - 1);
            prev = i;
            surface = SurfaceOf(c);   // a line of letters goes on from its last letter
            px0 = x0, px1 = x1, py0 = y0, py1 = y1, pmx = mx, pmy = my;
        }
    }
    // A cut - another view, another place: the two frames are not the same
    // scene a step apart, and whatever pairs between them pairs by chance
    // (the owner, 2026-11-13: the ground shifting on the way into town).
    // When a quarter of the draws found no pair, or the runs' breaks are a
    // tenth of them, the frame is shown as it is.
    {
        U lost = 0, breaks = 0;
        for (U i = 0; i < frame.n_commands; ++i) {
            const Command& c = frame.commands[i];
            if (c.kind == Cmd::kDraw && c.count != 0 && done[i] != 2) ++lost;
        }
        for (Run& r : runs) {
            if (r.parted) r.breaks += r.soft;
            breaks += r.breaks;
        }
        if (opt.debug) bof3::Log("interp-dbg  CUT? draws %u lost %u breaks %u", s.draws, lost, breaks);
        if (s.draws >= 16 && (lost * 4 > s.draws || breaks * 10 > s.draws)) {
            std::memcpy(out, frame.vertices, frame.n_vertices * sizeof(Vertex));
            g_built.assign(s.draws, Motion{});
            g_built_valid = true;
            s.snapped = s.draws;
            s.cut = 1;
            if (stats) *stats = s;
            return true;
        }
    }
    // A long run takes a few breaks (a field's layer has the scene's
    // parts in it); a short one - a window's text - takes one.
    // A line of letters takes none: its letters are one thing, and one
    // letter going its own way is one that changed (the shop's message
    // bar: only its last letter slid, from a letter of the old line).
    const auto Broken = [](const Run& r) {
        return (r.breaks >= 3 && r.breaks * 10 > r.n) || (r.n <= 48 && r.breaks >= 2) || (r.letters && r.breaks >= 1);
    };
    for (const Run& r : runs)
        if (Broken(r)) ++s.broken_runs;
    g_built.clear();
    for (U i = 0; i < frame.n_commands; ++i) {
        const Command& c = frame.commands[i];
        if (!IsDraw(c)) continue;
        g_built.push_back({false, 0, 0});
        const Run& r = runs[run_of[i]];
        if (opt.debug)
            bof3::Log("interp-dbg  RUN cmd %u run %u n %u breaks %u letters %d half (%.1f, %.1f)", i, run_of[i], r.n,
                      r.breaks, r.letters, half_dx[i], half_dy[i]);
        if (!Broken(r) || by_item[i]) {
            // A paired draw's motion, for the frame after (Carry).
            if (done[i] == 2) g_built.back() = {true, half_dx[i] * 2, half_dy[i] * 2};
            continue;
        }
        std::memcpy(out + c.first, frame.vertices + c.first, c.count * sizeof(Vertex));
        ++s.snapped;
    }
    g_built_valid = true;
    if (stats) *stats = s;
    return true;
}
}  // namespace

}  // namespace render::interp
