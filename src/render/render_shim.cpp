// The DirectDraw- and Direct3D-shaped objects (render_shim.h). Slot numbers
// are DirectX 6's, from ddraw.h and d3d.h, and agree with the ones the
// start-up fuzzes measured against the real objects (d3d_fuzz.h,
// ddraw_fuzz.h). Every method is stdcall with `this` first, as COM is on x86.
//
// Nothing here calls the GPU, allocates from the game's CRT, or keeps a
// large local: these methods run on whatever stack the game calls them from.
#include "common/strto32.h"
#include "render/render_shim.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "common/fnv1a.h"
#include "common/image_base.h"
#include "hook/log.h"
#include "hook/memory_refused.h"
#include "render/fb_grab.h"
#include "render/interp.h"
#include "render/interp_ident.h"
#include "render/live_look.h"
#include "render/render_common.h"
#include "os/clock.h"
#include "os/env.h"

#if !defined(_WIN32) || defined(BOF3X_BASED)
extern "C" {
void* __cdecl Crt_calloc(unsigned count, unsigned size);
void __cdecl Crt_free(void* ptr);
}
#endif

namespace render {
namespace {

// --- helpers -------------------------------------------------------------------

// A RECT's LONG: 32 bits on every system the game runs on (the game's RECTs are
// Win32's), where a C++ long is 64 bits on Linux - read as `long`, every
// rectangle a Blt or BltFast was handed came apart there and was refused.
using Coord = std::int32_t;
using Rect = Coord[4];   // left, top, right, bottom

constexpr U kDdOk = 0;
constexpr U kInvalidParams = 0x80070057u;  // DDERR_INVALIDPARAMS
constexpr U kNoInterface = 0x80004002u;    // E_NOINTERFACE
constexpr U kSurfaceBusy = 0x887601AEu;    // DDERR_SURFACEBUSY
constexpr U kNotLocked = 0x887601E8u;      // DDERR_NOTLOCKED
constexpr U kUnsupported = 0x88760180u;    // DDERR_UNSUPPORTED

constexpr U kDescBytes = 0x7C;
// DDSURFACEDESC2 offsets
constexpr U kDescFlags = 0x04, kDescHeight = 0x08, kDescWidth = 0x0C, kDescPitch = 0x10, kDescSurface = 0x24,
            kDescPixelFormat = 0x48, kDescCaps = 0x68, kDescCaps2 = 0x6C;
// DDPIXELFORMAT offsets within it
constexpr U kPfSize = 0, kPfFlags = 4, kPfBits = 0xC, kPfR = 0x10, kPfG = 0x14, kPfB = 0x18, kPfA = 0x1C;
// DDSD_* flags
constexpr U kSdCaps = 1, kSdHeight = 2, kSdWidth = 4, kSdPitch = 8, kSdPixelFormat = 0x1000, kSdSurface = 0x800;
// DDBLT_* flags
constexpr U kBltColorFill = 0x400, kBltKeySrc = 0x8000;
// DDBLTFX
constexpr U kFxFillColor = 0x50;
// DDPF_*
constexpr U kPfRgb = 0x40;

void* Alloc(U bytes) { return std::calloc(1, bytes); }

// A surface and its pixels: the game holds both in 32-bit words (PutObject,
// FillDesc's lpSurface), so they must lie below 4 GB. Windows: the C
// runtime's heap, which lies there (the 32-bit process; the 64-bit build's
// bottom-up heap, x64-build-design.md 2 and 5) - as before. Elsewhere the C
// runtime maps large and late blocks above 4 GB (measured on Linux: a battle's
// surface, PutObject's Low32 Fatal), so they come from the game's chokepoint,
// whose blocks are R10's arena below 4 GB (docs/linux-round.md, "R10 as run");
// Crt_free hands a block that is not the arena's to free(). The based build:
// the arena on every system, inside the window (docs/based-image-design.md
// 5.3), where the C runtime's heap does not lie.
void* LowAlloc(U bytes) {
#if defined(_WIN32) && !defined(BOF3X_BASED)
    return std::calloc(1, bytes);
#else
    return Crt_calloc(1, bytes);
#endif
}
void LowFree(void* p) {
#if defined(_WIN32) && !defined(BOF3X_BASED)
    std::free(p);
#else
    Crt_free(p);
#endif
}

U Long(const void* p) {
    U v;
    std::memcpy(&v, p, sizeof v);
    return v;
}
void PutLong(void* p, U v) { std::memcpy(p, &v, sizeof v); }
unsigned char* Bytes(void* p) { return static_cast<unsigned char*>(p); }
const unsigned char* Bytes(const void* p) { return static_cast<const unsigned char*>(p); }

// Every surface made, for the frame reset and for validating pointers the
// game hands back.
Surface* g_surfaces[kMaxSurfaces];
U g_n_surfaces;

void FreeSurfaceBuffers() {
  for (U i = 0; i < g_n_surfaces; ++i) {
    if (!g_surfaces[i]) continue;
    LowFree(g_surfaces[i]->pixels_buf);
    g_surfaces[i]->pixels_buf = nullptr;
    g_surfaces[i]->pixels_cap = 0;
    g_surfaces[i]->pixels = nullptr;
  }
}

void RegisterSurfaceCleanup() {
  static bool registered = false;
  if (!registered) {
    registered = true;
    std::atexit(FreeSurfaceBuffers);
  }
}

Frame g_frame;
PipeState g_state;
U g_clear_color;
PresentFn g_present;

// The material's handle (what GetHandle answers, what SetBackground takes).
constexpr U kMaterialHandle = 1;

// A method nobody implemented: ends the process naming the object and slot.
template <int kObject, int kSlot> long __stdcall Unsupported(void*) {
    static const char* const kNames[] = {"IDirectDraw4", "IDirectDrawSurface4", "IDirect3DTexture2",
                                         "IDirect3DDevice3", "IDirect3DViewport3", "IDirect3DMaterial3"};
    bof3::Fatal("render: %s slot %d (+0x%X) is not implemented by the backend", kNames[kObject], kSlot, kSlot * 4);
}

template <int kObject, int... kSlots> void FillUnsupported(void** table) {
    ((table[kSlots] = reinterpret_cast<void*>(&Unsupported<kObject, kSlots>)), ...);
}
template <int kObject> void FillAll(void** table) {
    FillUnsupported<kObject, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
                    25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47>(table);
}

// Slots per table; FillAll's list above must run 0..kSlots-1 to match.
constexpr U kSlots = 48;
void* g_dd_vtable[kSlots];
void* g_surface_vtable[kSlots];
void* g_texture_vtable[kSlots];
void* g_device_vtable[kSlots];
void* g_viewport_vtable[kSlots];
void* g_material_vtable[kSlots];

// The DirectDraw, device, viewport and material objects are static
// singletons: their AddRef and Release answer 1 and free nothing.
struct Object {
    void* const* vtable;
};
// The game holds each in a word (D3d_Device, ...), so in the based build each
// lies in the room of ours (docs/based-image-design.md 5.2); its vtable stays
// in our image, a native pointer the game never reads as a word.
BOF3_IN_WINDOW(Object, g_dd, {g_dd_vtable});
BOF3_IN_WINDOW(Object, g_device, {g_device_vtable});
BOF3_IN_WINDOW(Object, g_viewport, {g_viewport_vtable});
BOF3_IN_WINDOW(Object, g_material, {g_material_vtable});

// The IDirect3DTexture2 pointer of a surface is the surface's second word.
Surface* SurfaceOfTexture(void* texture) {
    return reinterpret_cast<Surface*>(Bytes(texture) - offsetof(Surface, texture_vtable));
}
void* TextureOf(Surface* s) { return &s->texture_vtable; }

bool IsSurface(const void* p) {
    for (U i = 0; i < g_n_surfaces; ++i)
        if (g_surfaces[i] == p) return true;
    return false;
}
// A Blt / BltFast / Load source that is one of ours but released: its pixels
// are gone. DirectDraw's behaviour there is undefined, so it stops the game.
void RequireLive(const Surface* s, const char* what) {
    if (s->refs == 0) bof3::Fatal("render: %s from a released surface", what);
}
bool IsTexture(const void* p) {
    for (U i = 0; i < g_n_surfaces; ++i)
        if (TextureOf(g_surfaces[i]) == p) return true;
    return false;
}

// --- pixels ----------------------------------------------------------------------

struct ChannelLayout {
    U rs, rb, gs, gb, bs, bb;
};

ChannelLayout LayoutOf(const Surface* s) {
    ChannelLayout l;
    MaskBits(s->pf_rmask, &l.rs, &l.rb);
    MaskBits(s->pf_gmask, &l.gs, &l.gb);
    MaskBits(s->pf_bmask, &l.bs, &l.bb);
    return l;
}

// The top bits of an 8-bit channel placed under `mask` of `bits` at `shift`.
U PackChannel(U c8, U mask, U shift, U bits) {
    if (bits == 0) return 0;
    const U v = bits >= 8 ? (c8 << (bits - 8)) : (c8 >> (8 - bits));
    return (v << shift) & mask;
}

// A raw pixel value in the surface's own format (a colour key, a fill colour).
U RawPixel(const Surface* s, U x, U y) {
    const unsigned char* row = s->pixels + y * s->pitch;
    if (s->bpp == 32) return Long(row + x * 4);
    std::uint16_t v;
    std::memcpy(&v, row + x * 2, 2);
    return v;
}
void WriteRaw(Surface* s, U x, U y, U raw) {
    unsigned char* row = s->pixels + y * s->pitch;
    if (s->bpp == 32) {
        PutLong(row + x * 4, raw);
        return;
    }
    const std::uint16_t v = static_cast<std::uint16_t>(raw);
    std::memcpy(row + x * 2, &v, 2);
}

void RectOf(const Coord* r, const Surface* s, Coord* out) {
    if (r) {
        out[0] = r[0];
        out[1] = r[1];
        out[2] = r[2];
        out[3] = r[3];
    } else {
        out[0] = 0;
        out[1] = 0;
        out[2] = static_cast<Coord>(s->width);
        out[3] = static_cast<Coord>(s->height);
    }
}
bool RectInside(const Coord* r, const Surface* s) {
    return r[0] >= 0 && r[1] >= 0 && r[2] <= static_cast<Coord>(s->width) && r[3] <= static_cast<Coord>(s->height) &&
           r[0] <= r[2] && r[1] <= r[3];
}

void FillRect(Surface* s, const Coord* r, U raw) {
    const Coord w = r[2] - r[0];
    if (w <= 0 || r[1] >= r[3]) return;
    const std::size_t count = static_cast<std::size_t>(w);
    if (s->bpp == 32) {
        const bool same_byte = (raw & 0xFFu) * 0x01010101u == raw;
        for (Coord y = r[1]; y < r[3]; ++y) {
            unsigned char* row =
                s->pixels + static_cast<std::size_t>(y) * s->pitch + static_cast<std::size_t>(r[0]) * 4;
            if (same_byte) std::memset(row, static_cast<int>(raw & 0xFFu), count * 4);
            else
                std::fill_n(reinterpret_cast<U*>(row), count, raw);
        }
        return;
    }
    const std::uint16_t v = static_cast<std::uint16_t>(raw);
    const bool same_byte = (v & 0xFFu) == ((v >> 8) & 0xFFu);
    for (Coord y = r[1]; y < r[3]; ++y) {
        unsigned char* row = s->pixels + static_cast<std::size_t>(y) * s->pitch + static_cast<std::size_t>(r[0]) * 2;
        if (same_byte) std::memset(row, static_cast<int>(v & 0xFFu), count * 2);
        else
            std::fill_n(reinterpret_cast<std::uint16_t*>(row), count, v);
    }
}

void CopyRectSameBpp(Surface* dst, const Coord* dr, const Surface* src, const Coord* sr, bool do_key) {
    const Coord dw = dr[2] - dr[0], dh = dr[3] - dr[1];
    const Coord sw = sr[2] - sr[0], sh = sr[3] - sr[1];
    if (dst != src && dw == sw && dh == sh && !do_key) {
        const std::size_t bpp_bytes = dst->bpp / 8;
        const std::size_t row_bytes = static_cast<std::size_t>(dw) * bpp_bytes;
        const std::size_t dst_x = static_cast<std::size_t>(dr[0]) * bpp_bytes;
        const std::size_t src_x = static_cast<std::size_t>(sr[0]) * bpp_bytes;
        for (Coord y = 0; y < dh; ++y)
            std::memcpy(dst->pixels + static_cast<std::size_t>(dr[1] + y) * dst->pitch + dst_x,
                        src->pixels + static_cast<std::size_t>(sr[1] + y) * src->pitch + src_x, row_bytes);
        return;
    }
    for (Coord y = 0; y < dh; ++y) {
        const Coord sy = sr[1] + (dh == sh ? y : y * sh / dh);
        for (Coord x = 0; x < dw; ++x) {
            const Coord sx = sr[0] + (dw == sw ? x : x * sw / dw);
            const U raw = RawPixel(src, static_cast<U>(sx), static_cast<U>(sy));
            if (do_key && raw == src->color_key) continue;
            WriteRaw(dst, static_cast<U>(dr[0] + x), static_cast<U>(dr[1] + y), raw);
        }
    }
}

void CopyRectCrossBpp(Surface* dst, const Coord* dr, const Surface* src, const Coord* sr, bool do_key) {
    const Coord dw = dr[2] - dr[0], dh = dr[3] - dr[1];
    const Coord sw = sr[2] - sr[0], sh = sr[3] - sr[1];
    const ChannelLayout sl = LayoutOf(src);
    const ChannelLayout dl = LayoutOf(dst);
    const bool stp = StpTexels();
    const U src_colour_mask = src->pf_rmask | src->pf_gmask | src->pf_bmask;
    for (Coord y = 0; y < dh; ++y) {
        const Coord sy = sr[1] + (dh == sh ? y : y * sh / dh);
        for (Coord x = 0; x < dw; ++x) {
            const Coord sx = sr[0] + (dw == sw ? x : x * sw / dw);
            const U raw = RawPixel(src, static_cast<U>(sx), static_cast<U>(sy));
            if (do_key && raw == src->color_key) continue;
            const bool blended = stp && (raw & src_colour_mask) != 0; // DIV-0160
            const bool opaque = !(src->pf_amask && !(raw & src->pf_amask) && !blended);
            U out = PackChannel(Channel(raw, src->pf_rmask, sl.rs, sl.rb), dst->pf_rmask, dl.rs, dl.rb) |
                    PackChannel(Channel(raw, src->pf_gmask, sl.gs, sl.gb), dst->pf_gmask, dl.gs, dl.gb) |
                    PackChannel(Channel(raw, src->pf_bmask, sl.bs, sl.bb), dst->pf_bmask, dl.bs, dl.bb);
            if (dst->pf_amask && opaque) out |= dst->pf_amask;
            WriteRaw(dst, static_cast<U>(dr[0] + x), static_cast<U>(dr[1] + y), out);
        }
    }
}

// Copies src's rectangle onto dst's, stretching by nearest neighbour when the
// sizes differ, converting the depth when the surfaces differ, and skipping
// src's keyed texels when `key_src`.
void CopyRect(Surface* dst, const Coord* dr, const Surface* src, const Coord* sr, bool key_src) {
    const Coord dw = dr[2] - dr[0], dh = dr[3] - dr[1];
    const Coord sw = sr[2] - sr[0], sh = sr[3] - sr[1];
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    const bool do_key = key_src && src->has_color_key;
    if (dst->bpp == src->bpp) CopyRectSameBpp(dst, dr, src, sr, do_key);
    else
        CopyRectCrossBpp(dst, dr, src, sr, do_key);
}

// --- the frame -------------------------------------------------------------------

TexVersion* NewVersion(Surface* s) {
    if (g_frame.arena_used + sizeof(TexVersion) > g_frame.arena_size)
        bof3::Fatal("render: the frame arena (%u bytes) is full of texture versions", g_frame.arena_size);
    auto* v = reinterpret_cast<TexVersion*>(g_frame.arena + g_frame.arena_used);
    g_frame.arena_used += sizeof(TexVersion);
    v->surface = s;
    v->pixels = nullptr;
    v->serial = g_frame.next_serial++;
    v->color_key = 0;
    v->has_color_key = false;
    return v;
}

// --- the quicksave's deferred releases (SP-G, docs/quicksave.md, the graphics participant) ---
// A quick-load gives up every texture the live caches held. The frame recorded
// before the load is still to be presented (the next Gpu_PutDispEnv), and its
// draws name those surfaces' versions: released now, each would copy its
// pixels into the frame arena (BeforeWrite) - a page texture is 128 KB, the
// arena 8 MB. So they are released right after that present, when no draw
// needs them; until then they are only unreachable from the game.
constexpr U kMaxDeferred = 2 * kMaxSurfaces + 512;
void* g_deferred[kMaxDeferred];
U g_n_deferred;

bool Ours(void* object) {
    void* const* const vtable = *static_cast<void* const* const*>(object);
    return vtable == g_surface_vtable || vtable == g_texture_vtable;
}

void ComRelease(void* object) {
    using ReleaseFn = unsigned long(__stdcall*)(void*);
    (*static_cast<ReleaseFn* const*>(object))[2](object);
}

void ReleaseDeferred() {
    for (U i = 0; i < g_n_deferred; ++i) ComRelease(g_deferred[i]);
    g_n_deferred = 0;
}

// --- BOF3X_FRAMEHASH: what each draw of the lists draws, as one number --------------
// The quicksave's graphics check (docs/quicksave.md, the graphics participant): a restore
// followed by a frame must draw what the live game drew from the same state.
// At each present one line per walk of the lists in the frame: a 64-bit FNV-1a
// over the walk's commands in order but the clears - the kind, the pipe state but its
// pointers, the vertices each draw names, and for a textured draw the CONTENT
// of the texture version it samples (size, format, colour key, the pixels row
// by row within the width) - never an address, so two walks drawn with rebuilt
// textures hash alike when their pixels are alike. A walk is the commands
// appended under one Frame_Counter (WinMain draws once a pass of its loop, and
// the count moves between passes), tagged with it: the lists that logic frame
// left. A present can carry two walks - Gpu_PutDispEnv presents only when the
// display buffer changed, and two logic frames between draws flip it back -
// so the lines are per walk, not per present.
constexpr U kMaxWalks = 16;
U g_walk_start[kMaxWalks], g_walk_tag[kMaxWalks];
U g_n_walks;

bool FrameHashOn() {
    static int on = -1;
    if (on < 0) on = bof3::os::GetEnv("BOF3X_FRAMEHASH", nullptr, 0) > 0 ? 1 : 0;
    return on != 0;
}

std::uint64_t TextureHash(const TexVersion* v) {
    bof3::Fnv1a64 f;
    const Surface* s = v->surface;
    f.Put(s->width);
    f.Put(s->height);
    f.Put(s->bpp);
    const bool keyed = v->pixels ? v->has_color_key : s->has_color_key;
    f.Put(keyed);
    if (keyed) f.Put(v->pixels ? v->color_key : s->color_key);
    const unsigned char* pixels = v->pixels ? v->pixels : s->pixels;
    if (pixels) {
        const U row = s->width * (s->bpp / 8);
        for (U y = 0; y < s->height; ++y) f.FeedBytes(pixels + y * s->pitch, row);
    }
    return f.value;
}

void LogWalkHash(U first, U end, U tag) {
    // Each texture version hashed once a walk: (version, hash) pairs, a
    // linear search (a walk binds tens of versions).
    constexpr U kSeen = 512;
    static const TexVersion* seen[kSeen];
    static std::uint64_t seen_hash[kSeen];
    U n_seen = 0, n_textures = 0, n_vertices = 0, n_clears = 0;
    bof3::Fnv1a64 f;
    for (U i = first; i < end; ++i) {
        const Command& c = g_frame.commands[i];
        if (c.kind == Cmd::kClear) {
            // Not hashed: the back buffer's clear follows a present
            // (Gfx_ClearPresent), and a walk drawn after two logic frames
            // follows none - the present's timing, not the lists'.
            ++n_clears;
            continue;
        }
        f.Put(c.kind);
        if (c.kind == Cmd::kGrab) {
            f.Put(c.grab_x);
            f.Put(c.grab_y);
            f.Put(c.grab_w);
            f.Put(c.grab_h);
            f.Put(c.grab_slot);
            continue;
        }
        const PipeState& st = c.state;
        f.Put(st.src_blend);
        f.Put(st.dst_blend);
        f.Put(st.blend_enable);
        f.Put(st.alpha_test);
        f.Put(st.alpha_ref);
        f.Put(st.alpha_func);
        f.Put(st.color_key);
        f.Put(st.specular);
        f.Put(st.alpha_modulate);
        f.Put(st.point_filter);
        f.Put(st.flat);
        f.Put(st.topology);
        f.Put(st.grab_slot);
        if (st.grab_slot) {
            f.Put(st.grab_off);
            f.Put(st.grab_tile);
            f.Put(st.grab_size);
        }
        if (st.grab_slot2) {   // only when set: a one-grab frame hashes as before
            f.Put(st.grab_slot2);
            f.Put(st.grab_off2);
            f.Put(st.grab_size2);
        }
        f.Put(st.texture != nullptr);
        if (st.texture) {
            U k = 0;
            while (k < n_seen && seen[k] != st.texture) ++k;
            std::uint64_t th;
            if (k < n_seen) {
                th = seen_hash[k];
            } else {
                th = TextureHash(st.texture);
                ++n_textures;
                if (n_seen < kSeen) {
                    seen[n_seen] = st.texture;
                    seen_hash[n_seen++] = th;
                }
            }
            f.Put(th);
        }
        f.Put(c.count);
        n_vertices += c.count;
        if (c.first + c.count <= g_frame.n_vertices) f.FeedBytes(g_frame.vertices + c.first, c.count * sizeof(Vertex));
    }
    bof3::Log("framehash   drawn at Frame_Counter %u: %u commands, %u vertices, %u textures, %08X%08X (%u clears)", tag,
              end - first - n_clears, n_vertices, n_textures, static_cast<U>(f.value >> 32), static_cast<U>(f.value),
              n_clears);
}

void LogFrameHash() {
    for (U w = 0; w < g_n_walks; ++w)
        LogWalkHash(g_walk_start[w], w + 1 < g_n_walks ? g_walk_start[w + 1] : g_frame.n_commands, g_walk_tag[w]);
}

// When Present last ran with the in-between on, for its statistics line.
std::uint64_t g_interp_present_at;
U g_presents;

// BOF3X_INTERP_STATS=1 (tooling): a line for each in-between, what the
// matcher did with the frame's draws by rule and how long after the present
// it was shown; tools/interp_stats.py reads them. Nothing is logged when
// unset.
bool InterpStatsOn() {
    static int on = -1;
    if (on < 0) {
        char v[8] = "";
        on = (bof3::os::GetEnv("BOF3X_INTERP_STATS", v, sizeof v) > 0 && v[0] == '1') ? 1 : 0;
    }
    return on != 0;
}

CoverFn g_cover;
FrameBoundaryFn g_frame_boundary;
FrameCounterFn g_frame_counter;

void Present() {
    if (FrameHashOn()) LogFrameHash();
    if (g_cover)
        g_cover();      // DIV-0041 (PB, docs/narrow-pillarbox.md): a narrow area's bars, over the frame, after its hash
    if (interp::On()) { // PROTOTYPE (interp.h)
        interp::Keep(g_frame);
        g_interp_present_at = bof3::os::Counter();
    }
    if (g_present) g_present(g_frame);
    ++g_presents;
    // A filter, look or smooth motion chosen during play (live_look.h) takes
    // effect here: the frame just shown was drawn wholly in the old, the one
    // recorded next is wholly in the new.
    live::FrameBoundary();
    // DIV-0041: a picture shape chosen during play, likewise. The backend remade
    // its target at the end of the present above; the game's columns follow
    // before the next frame is recorded. The frame smooth motion kept is of the
    // other shape, so it is dropped.
    if (g_frame_boundary && g_frame_boundary() && interp::On()) interp::SetOn(true);
    ResetFrame();
    ReleaseDeferred();
}

void AppendCommand(const Command& c) {
    if (g_frame.n_commands >= g_frame.max_commands)
        bof3::Fatal("render: a frame holds more than %u commands", g_frame.max_commands);
    if (FrameHashOn()) {
        const U fc = FrameCounter();
        if (g_n_walks == 0 || g_walk_tag[g_n_walks - 1] != fc) {
            if (g_n_walks == kMaxWalks) bof3::Fatal("render: BOF3X_FRAMEHASH - more than %u walks in one present", kMaxWalks);
            g_walk_start[g_n_walks] = g_frame.n_commands;
            g_walk_tag[g_n_walks++] = fc;
        }
    }
    g_frame.commands[g_frame.n_commands++] = c;
}

// --- the frame-buffer grab (DIV-0125, fb_grab.h) ---------------------------

fb_grab::Registry g_grabs;

bool GrabActive() { return g_frame.commands != nullptr && fb_grab::Enabled(); }

// A textured draw: when its texture is a direct-colour page and live grabs
// lie inside the page's texels, the draw samples their slots there - the two
// most recent (fb_grab::kDrawGrabs; kind 0x51's column is two moves into one
// page, DIV-0125 amended 2026-10-25). A page meeting more than two is logged
// once and draws the two most recent.
void GrabFor(PipeState& s) {
    const Surface* t = s.texture->surface;
    if (!t->direct_page || g_grabs.Live() == 0) return;
    static_assert(fb_grab::kDrawGrabs == 2, "PipeState carries two grabs");
    int slots[fb_grab::kDrawGrabs] = {-1, -1};
    fb_grab::Rect dst[fb_grab::kDrawGrabs] = {};
    const int found = g_grabs.FindAll({t->page_x, t->page_y, t->tile_w, t->tile_h}, slots, dst, fb_grab::kDrawGrabs);
    if (found <= 0) return;
    s.grab_slot = static_cast<U>(slots[0]) + 1;
    s.grab_off[0] = static_cast<float>(t->page_x - dst[0].x);
    s.grab_off[1] = static_cast<float>(t->page_y - dst[0].y);
    s.grab_tile[0] = static_cast<float>(t->tile_w);
    s.grab_tile[1] = static_cast<float>(t->tile_h);
    s.grab_size[0] = static_cast<float>(dst[0].w);
    s.grab_size[1] = static_cast<float>(dst[0].h);
    if (found >= 2) {
        s.grab_slot2 = static_cast<U>(slots[1]) + 1;
        s.grab_off2[0] = static_cast<float>(t->page_x - dst[1].x);
        s.grab_off2[1] = static_cast<float>(t->page_y - dst[1].y);
        s.grab_size2[0] = static_cast<float>(dst[1].w);
        s.grab_size2[1] = static_cast<float>(dst[1].h);
    }
    if (found > fb_grab::kDrawGrabs) {
        static bool logged;
        if (!logged) {
            logged = true;
            bof3::Log("fb_grab     a page at (%d, %d) meets %d live grabs; a draw samples the %d most recent", t->page_x,
                      t->page_y, found, fb_grab::kDrawGrabs);
        }
    }
}

Vertex* AppendVertices(U n) {
    if (g_frame.n_vertices + n > g_frame.max_vertices)
        bof3::Fatal("render: a frame holds more than %u vertices", g_frame.max_vertices);
    Vertex* v = g_frame.vertices + g_frame.n_vertices;
    g_frame.n_vertices += n;
    return v;
}

// An object's address into an out-pointer the game handed us: a 4-byte word,
// as COM's out-pointers are on x86 and as every slot the game passes is (an
// image slot or a cache entry's field, docs/x64-build-design.md 6.1; stage
// C's first 64-bit run found an 8-byte store here clobbering the word beside
// the slot). Low32 is the trap for an object above 4 GB.
template <class P> void PutObject(P** out, const void* object) {
    const std::uint32_t word = Low32(object);
    std::memcpy(out, &word, sizeof word);
}

// --- IDirectDrawSurface4 -----------------------------------------------------------

long __stdcall Surface_QueryInterface(void* self, const void* iid, void** out) {
    // IID_IDirect3DTexture2 {93281502-8CF8-11D0-89AB-00A0C9054129}
    static const unsigned char kTexture2[16] = {0x02, 0x15, 0x28, 0x93, 0xF8, 0x8C, 0xD0, 0x11,
                                                0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29};
    // IID_IUnknown {00000000-0000-0000-C000-000000000046}
    static const unsigned char kUnknown[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46};
    // IID_IDirectDrawSurface4 {0B2B8630-AD35-11D0-8EA6-00609797EA5B}
    static const unsigned char kSurface4[16] = {0x30, 0x86, 0x2B, 0x0B, 0x35, 0xAD, 0xD0, 0x11,
                                                0x8E, 0xA6, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B};
    auto* s = static_cast<Surface*>(self);
    if (!out) return static_cast<long>(kInvalidParams);
    if (std::memcmp(iid, kTexture2, 16) == 0) {
        s->refs++;
        PutObject(out, TextureOf(s));
        return kDdOk;
    }
    if (std::memcmp(iid, kUnknown, 16) == 0 || std::memcmp(iid, kSurface4, 16) == 0) {
        s->refs++;
        PutObject(out, s);
        return kDdOk;
    }
    PutObject(out, nullptr);
    return static_cast<long>(kNoInterface);
}

unsigned long __stdcall Surface_AddRef(void* self) { return ++static_cast<Surface*>(self)->refs; }

unsigned long __stdcall Surface_Release(void* self) {
    auto* s = static_cast<Surface*>(self);
    if (s->refs == 0) bof3::Fatal("render: Release of a surface with no references");
    if (--s->refs > 0) return s->refs;
    // Pending draws keep their own snapshot; the GPU object goes at the next
    // present, after those draws have run (SweepReleased). The dimensions
    // and format stay: the snapshot is drawn through them
    // (docs/render-backend.md, "Released surfaces with pending draws").
    if (s->version && s->pending_draws) {
        BeforeWrite(s);
        // The snapshot is converted through this slot's dimensions, format
        // and GPU object at the present, so MakeSurface must not hand the
        // slot out again before then.
        s->snapshot_held = true;
    }
    // Retain pixels_buf/pixels_cap across release so pooled slots skip LowAlloc/LowFree.
    s->pixels = nullptr;
    s->refs = 0;
    // Left in the registry with `gpu` for render_d3d11 to release; the slot is
    // reused once that is done (SweepReleased).
    return 0;
}

long __stdcall Surface_Blt(void* self, const Coord* dst_rect, void* src_surface, const Coord* src_rect, U flags, void* fx) {
    auto* dst = static_cast<Surface*>(self);
    if (dst->is_primary) {
        // The present: the back buffer onto the primary.
        Present();
        return kDdOk;
    }
    if (flags & kBltColorFill) {
        if (!fx) return static_cast<long>(kInvalidParams);
        if (dst->is_back) {
            // A fill of the back buffer is a whole-target clear: the rectangle
            // is not read, and the fill colour is taken as ARGB - the back
            // buffer's own X-8-8-8 raw value (Display_Setup makes it 32-bit).
            Command c = {};
            c.kind = Cmd::kClear;
            c.color = Long(Bytes(fx) + kFxFillColor);
            AppendCommand(c);
            return kDdOk;
        }
        Coord r[4];
        RectOf(dst_rect, dst, r);
        if (!RectInside(r, dst)) return static_cast<long>(kInvalidParams);
        BeforeWrite(dst);
        FillRect(dst, r, Long(Bytes(fx) + kFxFillColor));
        return kDdOk;
    }
    auto* src = static_cast<Surface*>(src_surface);
    if (!src || !IsSurface(src)) return static_cast<long>(kInvalidParams);
    RequireLive(src, "a Blt");
    if (src->is_primary || src->is_back)
        bof3::Fatal("render: a Blt reads the %s surface back - not built (docs/render-backend.md)",
                    src->is_primary ? "primary" : "back");
    if (dst->is_back) bof3::Fatal("render: a Blt onto the back buffer from a surface - not built");
    Coord dr[4], sr[4];
    RectOf(dst_rect, dst, dr);
    RectOf(src_rect, src, sr);
    if (!RectInside(dr, dst) || !RectInside(sr, src)) return static_cast<long>(kInvalidParams);
    BeforeWrite(dst);
    CopyRect(dst, dr, src, sr, (flags & kBltKeySrc) != 0);
    return kDdOk;
}

long __stdcall Surface_BltFast(void* self, U x, U y, void* src_surface, const Coord* src_rect, U trans) {
    auto* dst = static_cast<Surface*>(self);
    auto* src = static_cast<Surface*>(src_surface);
    if (!src || !IsSurface(src)) return static_cast<long>(kInvalidParams);
    RequireLive(src, "a BltFast");
    if (dst->is_primary || dst->is_back || src->is_primary || src->is_back)
        bof3::Fatal("render: BltFast touching the primary or back buffer - not built");
    Coord sr[4];
    RectOf(src_rect, src, sr);
    Coord dr[4] = {static_cast<Coord>(x), static_cast<Coord>(y), static_cast<Coord>(x) + (sr[2] - sr[0]),
                  static_cast<Coord>(y) + (sr[3] - sr[1])};
    if (!RectInside(dr, dst) || !RectInside(sr, src)) return static_cast<long>(kInvalidParams);
    BeforeWrite(dst);
    CopyRect(dst, dr, src, sr, (trans & 1) != 0);   // DDBLTFAST_SRCCOLORKEY
    return kDdOk;
}

long __stdcall Surface_Flip(void* self, void*, U) {
    auto* s = static_cast<Surface*>(self);
    if (!s->is_primary) return static_cast<long>(kUnsupported);
    Present();
    return kDdOk;
}

void FillDesc(const Surface* s, unsigned char* d, bool with_surface) {
    std::memset(d + 4, 0, kDescBytes - 4);
    PutLong(d + kDescFlags, kSdCaps | kSdHeight | kSdWidth | kSdPitch | kSdPixelFormat | (with_surface ? kSdSurface : 0));
    PutLong(d + kDescHeight, s->height);
    PutLong(d + kDescWidth, s->width);
    PutLong(d + kDescPitch, s->pitch);
    if (with_surface) PutLong(d + kDescSurface, Low32(s->pixels));
    unsigned char* pf = d + kDescPixelFormat;
    PutLong(pf + kPfSize, 0x20);
    PutLong(pf + kPfFlags, s->pf_flags);
    PutLong(pf + kPfBits, s->pf_bits);
    PutLong(pf + kPfR, s->pf_rmask);
    PutLong(pf + kPfG, s->pf_gmask);
    PutLong(pf + kPfB, s->pf_bmask);
    PutLong(pf + kPfA, s->pf_amask);
    PutLong(d + kDescCaps, s->caps);
    PutLong(d + kDescCaps2, s->caps2);
}

long __stdcall Surface_GetSurfaceDesc(void* self, void* desc) {
    if (!desc || Long(desc) != kDescBytes) return static_cast<long>(kInvalidParams);
    FillDesc(static_cast<Surface*>(self), Bytes(desc), false);
    return kDdOk;
}

long __stdcall Surface_IsLost(void*) { return kDdOk; }
long __stdcall Surface_Restore(void*) { return kDdOk; }

long __stdcall Surface_Lock(void* self, const Coord* rect, void* desc, U, void*) {
    auto* s = static_cast<Surface*>(self);
    if (!desc || Long(desc) != kDescBytes) return static_cast<long>(kInvalidParams);
    if (s->is_primary || s->is_back) bof3::Fatal("render: Lock of the %s surface - not built", s->is_primary ? "primary" : "back");
    if (s->locked) return static_cast<long>(kSurfaceBusy);
    if (rect) bof3::Fatal("render: Lock of a sub-rectangle - not built");
    BeforeWrite(s);
    s->locked = true;
    FillDesc(s, Bytes(desc), true);
    return kDdOk;
}

long __stdcall Surface_Unlock(void* self, const void*) {
    auto* s = static_cast<Surface*>(self);
    if (!s->locked) return static_cast<long>(kNotLocked);
    s->locked = false;
    return kDdOk;
}

long __stdcall Surface_SetColorKey(void* self, U flags, const U* key) {
    auto* s = static_cast<Surface*>(self);
    if (flags != 8) return static_cast<long>(kUnsupported);   // DDCKEY_SRCBLT only
    // The key is part of how the pixels upload, so setting or clearing one is a
    // write: pending draws keep the key they were recorded with (a snapshot),
    // and the GPU copy is remade.
    BeforeWrite(s);
    if (!key) {
        s->has_color_key = false;
        return kDdOk;
    }
    s->color_key = key[0];
    s->has_color_key = true;
    return kDdOk;
}

// --- IDirect3DTexture2 --------------------------------------------------------------

long __stdcall Texture_QueryInterface(void* self, const void* iid, void** out) {
    return Surface_QueryInterface(SurfaceOfTexture(self), iid, out);
}
unsigned long __stdcall Texture_AddRef(void* self) { return Surface_AddRef(SurfaceOfTexture(self)); }
unsigned long __stdcall Texture_Release(void* self) { return Surface_Release(SurfaceOfTexture(self)); }
long __stdcall Texture_GetHandle(void* self, void*, U* handle) {
    if (!handle) return static_cast<long>(kInvalidParams);
    // The interface pointer itself; nothing here takes a handle back
    // (SetTexture takes the interface).
    *handle = Low32(self);
    return kDdOk;
}
long __stdcall Texture_PaletteChanged(void*, U, U) { return kDdOk; }
long __stdcall Texture_Load(void* self, void* from) {
    auto* dst = SurfaceOfTexture(self);
    if (!from || !IsTexture(from)) return static_cast<long>(kInvalidParams);
    auto* src = SurfaceOfTexture(from);
    RequireLive(src, "a texture Load");
    Coord dr[4], sr[4];
    RectOf(nullptr, dst, dr);
    RectOf(nullptr, src, sr);
    BeforeWrite(dst);
    CopyRect(dst, dr, src, sr, false);
    return kDdOk;
}

// --- IDirectDraw4 ---------------------------------------------------------------------

long __stdcall Dd_QueryInterface(void*, const void*, void** out) {
    if (out) PutObject(out, nullptr);
    return static_cast<long>(kNoInterface);
}
unsigned long __stdcall Dd_AddRef(void*) { return 1; }
unsigned long __stdcall Dd_Release(void*) { return 1; }

long __stdcall Dd_CreateSurface(void*, const void* desc, Surface** out, void*) {
    if (!desc || !out || Long(desc) != kDescBytes) return static_cast<long>(kInvalidParams);
    const unsigned char* d = Bytes(desc);
    const U flags = Long(d + kDescFlags);
    if (!(flags & kSdWidth) || !(flags & kSdHeight)) return static_cast<long>(kInvalidParams);
    U bpp = 32, rmask = 0xFF0000, gmask = 0xFF00, bmask = 0xFF, amask = 0;
    if (flags & kSdPixelFormat) {
        const unsigned char* pf = d + kDescPixelFormat;
        if (Long(pf + kPfSize) != 0x20) return static_cast<long>(kInvalidParams);
        bpp = Long(pf + kPfBits);
        if (bpp != 16 && bpp != 32) bof3::Fatal("render: CreateSurface with %u bits a pixel - not built", bpp);
        rmask = Long(pf + kPfR);
        gmask = Long(pf + kPfG);
        bmask = Long(pf + kPfB);
        amask = (Long(pf + kPfFlags) & 1) ? Long(pf + kPfA) : 0;   // DDPF_ALPHAPIXELS
        if (!(Long(pf + kPfFlags) & kPfRgb) || rmask == 0 || gmask == 0 || bmask == 0)
            bof3::Fatal("render: CreateSurface with a non-RGB format (flags 0x%X) - not built", Long(pf + kPfFlags));
    }
    Surface* s = MakeSurface(Long(d + kDescWidth), Long(d + kDescHeight), bpp, (flags & kSdCaps) ? Long(d + kDescCaps) : 0,
                             (flags & kSdCaps) ? Long(d + kDescCaps2) : 0, false, false);
    if (!s) return static_cast<long>(0x8007000Eu);   // DDERR_OUTOFMEMORY
    s->pf_rmask = rmask;
    s->pf_gmask = gmask;
    s->pf_bmask = bmask;
    s->pf_amask = amask;
    s->pf_flags = kPfRgb | (amask ? 1 : 0);
    PutObject(out, s);
    return kDdOk;
}

// --- IDirect3DDevice3 -------------------------------------------------------------

long __stdcall Device_QueryInterface(void*, const void*, void** out) {
    if (out) PutObject(out, nullptr);
    return static_cast<long>(kNoInterface);
}
unsigned long __stdcall Device_AddRef(void*) { return 1; }
unsigned long __stdcall Device_Release(void*) { return 1; }
long __stdcall Device_BeginScene(void*) { return kDdOk; }
long __stdcall Device_EndScene(void*) { return kDdOk; }

// D3DRENDERSTATETYPE
constexpr U kRsTexturePerspective = 4, kRsZEnable = 7, kRsFillMode = 8, kRsShadeMode = 9, kRsZWrite = 14,
            kRsAlphaTest = 15, kRsSrcBlend = 19, kRsDestBlend = 20, kRsTextureMapBlend = 21, kRsCullMode = 22,
            kRsZFunc = 23, kRsAlphaRef = 24, kRsAlphaFunc = 25, kRsDither = 26, kRsAlphaBlend = 27, kRsFog = 28,
            kRsSpecular = 29, kRsColorKey = 41, kRsLighting = 137;
// D3DTEXTURESTAGESTATETYPE
constexpr U kTsColorOp = 1, kTsColorArg1 = 2, kTsColorArg2 = 3, kTsAlphaOp = 4, kTsAlphaArg1 = 5, kTsAlphaArg2 = 6,
            kTsMagFilter = 16, kTsMinFilter = 17, kTsMipFilter = 18;

long __stdcall Device_SetRenderState(void*, U state, U value) {
    switch (state) {
    case kRsShadeMode: g_state.flat = (value == 1); break;
    case kRsAlphaTest: g_state.alpha_test = value != 0; break;
    case kRsSrcBlend: g_state.src_blend = value; break;
    case kRsDestBlend: g_state.dst_blend = value; break;
    case kRsAlphaRef: g_state.alpha_ref = value & 0xFF; break;
    case kRsAlphaFunc: g_state.alpha_func = value; break;
    case kRsAlphaBlend: g_state.blend_enable = value != 0; break;
    case kRsSpecular: g_state.specular = value != 0; break;
    case kRsColorKey: g_state.color_key = value != 0; break;
    case kRsZEnable:
    case kRsZWrite:
        if (value != 0) bof3::Fatal("render: SetRenderState(%u, %u): a depth test - not built", state, value);
        break;
    case kRsCullMode:
        if (value != 1) bof3::Fatal("render: SetRenderState(CULLMODE, %u): culling - not built", value);
        break;
    case kRsFog:
    case kRsLighting:
        if (value != 0) bof3::Fatal("render: SetRenderState(%u, %u): fog or lighting - not built", state, value);
        break;
    case kRsFillMode:
        if (value != 3) bof3::Fatal("render: SetRenderState(FILLMODE, %u) - not built", value);
        break;
    case kRsTexturePerspective:
    case kRsTextureMapBlend:
    case kRsZFunc:
    case kRsDither:
        break;   // no effect on pre-transformed, unlit, undithered output
    default: {
        // One bit a state below 256 (Direct3D 6's are); any above share one,
        // so no state is logged more than once.
        static U seen[8];
        static bool seen_high;
        if (state >= 256) {
            if (!seen_high) bof3::Log("render: SetRenderState(%u, %u) ignored (first above 255)", state, value);
            seen_high = true;
        } else if (!(seen[state / 32] & (1u << (state % 32)))) {
            seen[state / 32] |= 1u << (state % 32);
            bof3::Log("render: SetRenderState(%u, %u) ignored (first time)", state, value);
        }
    }
    }
    return kDdOk;
}

constexpr float kZNearest = 1.0f / 4096.0f;      // the smallest depth Gte_PrimDepths4_10B hands the handlers
constexpr float kRhwNearest = 0.1f / kZNearest;  // 409.6, the port's rhw at that depth

long __stdcall Device_DrawPrimitive(void*, U type, U fvf, const void* vertices, U count, U) {
    if (fvf != 0x1C4) bof3::Fatal("render: DrawPrimitive with vertex format 0x%X (not TLVERTEX)", fvf);
    if (!vertices || count == 0) return static_cast<long>(kInvalidParams);
    const auto* in = static_cast<const Vertex*>(vertices);
    // BOF3X_DRAWLOG_RGB=RRGGBB logs every draw with a vertex of that diffuse colour
    // (the first 64): the way to see what the game handed us for one primitive.
    {
        static U want = 0xFFFFFFFF, logged = 0;
        if (want == 0xFFFFFFFF) {
            char text[16];
            want = bof3::os::GetEnv("BOF3X_DRAWLOG_RGB", text, sizeof text) > 0 ? bof3::StrToUL32(text, nullptr, 16) & 0xFFFFFF : 0x1000000;
        }
        if (want < 0x1000000 && logged < 64) {
            for (U i = 0; i < count; ++i) {
                if ((in[i].diffuse & 0xFFFFFF) != want) continue;
                ++logged;
                bof3::Log("drawlog: type %u count %u flat %u blend_enable %u", type, count, (unsigned)g_state.flat, (unsigned)g_state.blend_enable);
                for (U k = 0; k < count; ++k)
                    bof3::Log("drawlog:   v%u x %g y %g z %g rhw %g diffuse %08X specular %08X uv %g %g", k, in[k].x, in[k].y, in[k].z, in[k].rhw, in[k].diffuse, in[k].specular, in[k].u, in[k].v);
                break;
            }
        }
    }
    Command c = {};
    c.kind = Cmd::kDraw;
    c.state = g_state;
    c.first = g_frame.n_vertices;
    // D3DPT_: 1 points, 2 line list, 3 line strip, 4 triangle list, 5 triangle strip, 6 triangle fan
    switch (type) {
    case 1: {
        c.state.topology = 2;
        Vertex* out = AppendVertices(count);
        std::memcpy(out, in, count * sizeof(Vertex));
        c.count = count;
        break;
    }
    case 2:
    case 3: {
        c.state.topology = 1;
        const U lines = type == 2 ? count / 2 : (count >= 2 ? count - 1 : 0);
        if (lines == 0) return kDdOk;
        Vertex* out = AppendVertices(lines * 2);
        for (U i = 0; i < lines; ++i) {
            const U a = type == 2 ? i * 2 : i;
            out[i * 2] = in[a];
            out[i * 2 + 1] = in[a + 1];
            if (c.state.flat) out[i * 2 + 1].diffuse = out[i * 2].diffuse, out[i * 2 + 1].specular = out[i * 2].specular;
        }
        c.count = lines * 2;
        break;
    }
    case 4:
    case 5:
    case 6: {
        c.state.topology = 0;
        const U tris = type == 4 ? count / 3 : (count >= 3 ? count - 2 : 0);
        if (tris == 0) return kDdOk;
        Vertex* out = AppendVertices(tris * 3);
        for (U i = 0; i < tris; ++i) {
            U a, b, d;
            if (type == 4) a = i * 3, b = a + 1, d = a + 2;
            else if (type == 5) a = i, b = i + 1, d = i + 2;
            else a = 0, b = i + 1, d = i + 2;
            out[i * 3] = in[a];
            out[i * 3 + 1] = in[b];
            out[i * 3 + 2] = in[d];
            if (c.state.flat) {
                // A flat fan is not built: the game draws none - BOF3.exe's 21
                // DrawPrimitive calls pass types 1, 3, 4 and 5, never 6
                // (docs/new-code-audit.md C3, 2026-09-25) - and which vertex a
                // D3D fan takes its flat colour from was never checked.
                if (type == 6) bof3::Fatal("render: a flat-shaded triangle fan - not built (the game draws none)");
                // Flat shading: the face takes the colour of its first vertex
                // (for a strip, vertex i of triangle i).
                for (U k = 1; k < 3; ++k) {
                    out[i * 3 + k].diffuse = out[i * 3].diffuse;
                    out[i * 3 + k].specular = out[i * 3].specular;
                }
            }
        }
        c.count = tris * 3;
        break;
    }
    default:
        bof3::Fatal("render: DrawPrimitive of type %u - not built", type);
    }
    // DIV-0044: a corner nearer than the nearest depth the game otherwise uses,
    // 1/4096 (rhw 409.6) - in practice depth 0, where the port's rhw = 0.1 / z
    // is infinite - is drawn at that depth instead of vanishing. Capcom's
    // Direct3D 6 device dropped such a primitive; the world map's compass
    // needle (0x408530, D41 in docs/known-defects.md) is the one seen.
    // Dividing by the infinity ourselves collapsed those corners to the screen
    // centre - the purple sliver of the world-map A/B.
    {
        static U logged = 0;
        Vertex* v = g_frame.vertices + c.first;
        for (U i = 0; i < c.count; ++i) {
            if (v[i].rhw <= kRhwNearest) continue;   // false for inf and NaN too
            if (logged++ < 4)
                bof3::Log("render: DrawPrimitive corner %u at z %g rhw %g - drawn at the nearest depth (DIV-0044)", i, v[i].z, v[i].rhw);
            v[i].rhw = kRhwNearest;
            v[i].z = kZNearest;
        }
    }
    if (c.state.texture) {
        c.state.texture->surface->pending_draws++;
        GrabFor(c.state);
    }
    AppendCommand(c);
    return kDdOk;
}

long __stdcall Device_SetTexture(void*, U stage, void* texture) {
    if (stage != 0) bof3::Fatal("render: SetTexture on stage %u", stage);
    if (!texture) {
        g_state.texture = nullptr;
        return kDdOk;
    }
    if (!IsTexture(texture)) {
        // known-defects D18: with all glyph slots in use the game hands vertex
        // bits here. DirectX refused it; so do we, and the draw goes untextured.
        static U logged;
        if (logged++ < 8) bof3::Log("render: SetTexture(0, 0x%08X) is not a texture - refused", Low32(texture));
        g_state.texture = nullptr;
        return static_cast<long>(kInvalidParams);
    }
    g_state.texture = Use(SurfaceOfTexture(texture));
    return kDdOk;
}

long __stdcall Device_SetTextureStageState(void*, U stage, U type, U value) {
    if (stage != 0) bof3::Fatal("render: SetTextureStageState on stage %u", stage);
    switch (type) {
    case kTsAlphaOp: g_state.alpha_modulate = (value == 4); break;   // D3DTOP_MODULATE 4, SELECTARG2 3
    case kTsMagFilter:
    case kTsMinFilter: g_state.point_filter = (value == 1); break;    // D3DTFG_POINT 1, LINEAR 2
    case kTsColorOp:
    case kTsColorArg1:
    case kTsColorArg2:
    case kTsAlphaArg1:
    case kTsAlphaArg2:
    case kTsMipFilter:
        break;
    default:
        bof3::Log("render: SetTextureStageState(0, %u, %u) ignored", type, value);
    }
    return kDdOk;
}

// --- IDirect3DViewport3 --------------------------------------------------------------

long __stdcall Viewport_QueryInterface(void*, const void*, void** out) {
    if (out) PutObject(out, nullptr);
    return static_cast<long>(kNoInterface);
}
unsigned long __stdcall Viewport_AddRef(void*) { return 1; }
unsigned long __stdcall Viewport_Release(void*) { return 1; }
long __stdcall Viewport_SetBackground(void*, U handle) {
    if (handle != kMaterialHandle) bof3::Fatal("render: SetBackground with handle %u", handle);
    return kDdOk;
}
long __stdcall Viewport_Clear(void*, U count, const Coord* rects, U flags) {
    if (!(flags & 1)) return kDdOk;   // D3DCLEAR_TARGET
    if (count != 1 || !rects) bof3::Fatal("render: Clear of %u rectangles - not built", count);
    // The one rectangle is not read: the clear covers the whole target (RunFrame).
    Command c = {};
    c.kind = Cmd::kClear;
    c.color = g_clear_color;
    AppendCommand(c);
    return kDdOk;
}

// --- IDirect3DMaterial3 --------------------------------------------------------------

long __stdcall Material_QueryInterface(void*, const void*, void** out) {
    if (out) PutObject(out, nullptr);
    return static_cast<long>(kNoInterface);
}
unsigned long __stdcall Material_AddRef(void*) { return 1; }
unsigned long __stdcall Material_Release(void*) { return 1; }
long __stdcall Material_SetMaterial(void*, const void* material) {
    if (!material || Long(material) != 0x50) return static_cast<long>(kInvalidParams);   // D3DMATERIAL's dwSize
    float rgba[4];
    std::memcpy(rgba, Bytes(material) + 4, sizeof rgba);   // dcvDiffuse
    auto channel = [](float f) -> U {
        if (!(f > 0.0f)) return 0;
        if (f >= 1.0f) return 255;
        return static_cast<U>(f * 255.0f + 0.5f);
    };
    g_clear_color = (channel(rgba[3]) << 24) | (channel(rgba[0]) << 16) | (channel(rgba[1]) << 8) | channel(rgba[2]);
    return kDdOk;
}
long __stdcall Material_GetHandle(void*, void*, U* handle) {
    if (!handle) return static_cast<long>(kInvalidParams);
    *handle = kMaterialHandle;
    return kDdOk;
}

void BuildTables() {
    static bool built;
    if (built) return;
    built = true;
    FillAll<0>(g_dd_vtable);
    FillAll<1>(g_surface_vtable);
    FillAll<2>(g_texture_vtable);
    FillAll<3>(g_device_vtable);
    FillAll<4>(g_viewport_vtable);
    FillAll<5>(g_material_vtable);
    auto put = [](void** t, U slot, auto fn) { t[slot] = reinterpret_cast<void*>(fn); };
    put(g_dd_vtable, 0, &Dd_QueryInterface);
    put(g_dd_vtable, 1, &Dd_AddRef);
    put(g_dd_vtable, 2, &Dd_Release);
    put(g_dd_vtable, 6, &Dd_CreateSurface);
    put(g_surface_vtable, 0, &Surface_QueryInterface);
    put(g_surface_vtable, 1, &Surface_AddRef);
    put(g_surface_vtable, 2, &Surface_Release);
    put(g_surface_vtable, 5, &Surface_Blt);
    put(g_surface_vtable, 7, &Surface_BltFast);
    put(g_surface_vtable, 11, &Surface_Flip);
    put(g_surface_vtable, 22, &Surface_GetSurfaceDesc);
    put(g_surface_vtable, 24, &Surface_IsLost);
    put(g_surface_vtable, 25, &Surface_Lock);
    put(g_surface_vtable, 27, &Surface_Restore);
    put(g_surface_vtable, 29, &Surface_SetColorKey);
    put(g_surface_vtable, 32, &Surface_Unlock);
    put(g_texture_vtable, 0, &Texture_QueryInterface);
    put(g_texture_vtable, 1, &Texture_AddRef);
    put(g_texture_vtable, 2, &Texture_Release);
    put(g_texture_vtable, 3, &Texture_GetHandle);
    put(g_texture_vtable, 4, &Texture_PaletteChanged);
    put(g_texture_vtable, 5, &Texture_Load);
    put(g_device_vtable, 0, &Device_QueryInterface);
    put(g_device_vtable, 1, &Device_AddRef);
    put(g_device_vtable, 2, &Device_Release);
    put(g_device_vtable, 9, &Device_BeginScene);
    put(g_device_vtable, 10, &Device_EndScene);
    put(g_device_vtable, 22, &Device_SetRenderState);
    put(g_device_vtable, 28, &Device_DrawPrimitive);
    put(g_device_vtable, 38, &Device_SetTexture);
    put(g_device_vtable, 40, &Device_SetTextureStageState);
    put(g_viewport_vtable, 0, &Viewport_QueryInterface);
    put(g_viewport_vtable, 1, &Viewport_AddRef);
    put(g_viewport_vtable, 2, &Viewport_Release);
    put(g_viewport_vtable, 8, &Viewport_SetBackground);
    put(g_viewport_vtable, 12, &Viewport_Clear);
    put(g_material_vtable, 0, &Material_QueryInterface);
    put(g_material_vtable, 1, &Material_AddRef);
    put(g_material_vtable, 2, &Material_Release);
    put(g_material_vtable, 3, &Material_SetMaterial);
    put(g_material_vtable, 5, &Material_GetHandle);
}

}  // namespace

// --- the public face --------------------------------------------------------------------

std::uint32_t g_stp_texels = 0;   // DIV-0160; 1 through PatchBytes("StpTexels") in TexPage_Inject
bool StpTexels() { return g_stp_texels != 0 && g_frame.commands != nullptr; }
std::uint32_t g_stp_blend = 0;    // DIV-0160 step 3; 1 through PatchBytes("StpBlend") in TexPage_Inject
bool StpBlend() { return g_stp_blend != 0 && StpTexels(); }

void* DirectDrawObject() {
    BuildTables();
    return &g_dd;
}
void* DeviceObject() {
    BuildTables();
    return &g_device;
}
void* ViewportObject() {
    BuildTables();
    return &g_viewport;
}
void* MaterialObject() {
    BuildTables();
    return &g_material;
}

bool EnsurePixels(Surface* s, U need) {
  if (s->pixels_buf && need <= s->pixels_cap) {
    std::memset(s->pixels_buf, 0, need);
    s->pixels = s->pixels_buf;
    return true;
  }
  RegisterSurfaceCleanup();
  unsigned char* pixels = static_cast<unsigned char*>(LowAlloc(need));
  if (!pixels) return false;
  LowFree(s->pixels_buf);
  s->pixels_buf = pixels;
  s->pixels_cap = need;
  s->pixels = pixels;
  return true;
}

Surface* MakeSurface(U width, U height, U bpp, U caps, U caps2, bool primary, bool back) {
    BuildTables();
    if (bpp != 16 && bpp != 32) bof3::Fatal("render: MakeSurface with %u bits a pixel", bpp);
    if (width == 0 || height == 0 || width > 4096 || height > 4096) return nullptr;
    // Reuse a released slot whose GPU object is gone and that no draw of this
    // frame still needs (a released surface that was never bound has no GPU
    // object yet, but its snapshot is drawn through it at the present); else append.
    Surface* s = nullptr;
    for (U i = 0; i < g_n_surfaces; ++i) {
        if (g_surfaces[i]->refs == 0 && g_surfaces[i]->gpu == nullptr && g_surfaces[i]->pixels == nullptr &&
            !g_surfaces[i]->snapshot_held) {
            s = g_surfaces[i];
            break;
        }
    }
    if (!s) {
        if (g_n_surfaces >= kMaxSurfaces) bof3::Fatal("render: more than %u surfaces", kMaxSurfaces);
        s = static_cast<Surface*>(LowAlloc(sizeof(Surface)));
        if (!s) return nullptr;
        g_surfaces[g_n_surfaces++] = s;
    }
    unsigned char* const kept_buf = s->pixels_buf;
    const U kept_cap = s->pixels_cap;
    std::memset(s, 0, sizeof *s);
    s->pixels_buf = kept_buf;
    s->pixels_cap = kept_cap;
    s->vtable = g_surface_vtable;
    s->texture_vtable = g_texture_vtable;
    s->refs = 1;
    s->width = width;
    s->height = height;
    s->bpp = bpp;
    s->pitch = ((width * (bpp / 8)) + 15) & ~15u;
    s->caps = caps;
    s->caps2 = caps2;
    s->is_primary = primary;
    s->is_back = back;
    s->dirty = true;
    s->pf_flags = kPfRgb;
    s->pf_bits = bpp;
    if (bpp == 16) {
        s->pf_rmask = 0xF800;
        s->pf_gmask = 0x07E0;
        s->pf_bmask = 0x001F;
    } else {
        s->pf_rmask = 0xFF0000;
        s->pf_gmask = 0x00FF00;
        s->pf_bmask = 0x0000FF;
    }
    if (!primary && !EnsurePixels(s, s->pitch * height)) {
      s->refs = 0;
      return nullptr;
    }
    return s;
}

bool ResizeSurface(Surface* s, U width, U height) {
  if (!s->is_primary && !s->is_back) bof3::Fatal("render: ResizeSurface of a texture surface");
  const U pitch = ((width * (s->bpp / 8)) + 15) & ~15u;
  if (s->pixels && !EnsurePixels(s, pitch * height)) return false;
  s->width = width;
  s->height = height;
  s->pitch = pitch;
  s->dirty = true;
  return true;
}

PipeState& CurrentState() { return g_state; }
void SetClearColor(U argb) { g_clear_color = argb; }
Frame& CurrentFrame() { return g_frame; }

namespace interp {
std::uint32_t CommandsRecorded() { return g_frame.n_commands; }
}  // namespace interp

void ResetFrame() {
    interp::ForgetDraws();
    g_n_walks = 0;
    g_frame.n_vertices = 0;
    g_frame.n_commands = 0;
    g_frame.arena_used = 0;
    for (U i = 0; i < g_n_surfaces; ++i) {
        g_surfaces[i]->version = nullptr;
        g_surfaces[i]->pending_draws = 0;
        g_surfaces[i]->snapshot_held = false;   // the frame that drew its snapshot is done
    }
    // The state's texture pointed into the arena.
    if (g_state.texture) g_state.texture = Use(g_state.texture->surface);
}

void SetPresentHook(PresentFn fn) { g_present = fn; }

void SetFrameHooks(CoverFn cover, FrameBoundaryFn boundary) {
    g_cover = cover;
    g_frame_boundary = boundary;
}

void SetFrameCounter(FrameCounterFn fn) { g_frame_counter = fn; }

U FrameCounter() { return g_frame_counter ? g_frame_counter() : 0; }

// PROTOTYPE (interp.h). The pillarbox bars go on for the in-between picture
// and come off again: the present adds them itself, after the frame hash.
namespace {
PresentFn g_in_between;
Vertex* g_mid_vertices;
U g_mid_presents;
}  // namespace
void SetInBetweenHook(PresentFn fn) { g_in_between = fn; }

U PresentCount() { return g_presents; }
U InBetweenCount() { return g_mid_presents; }

void NoInBetween(const char* why) {
    if (interp::On() && InterpStatsOn()) bof3::Log("interp-stat fc %u none %s", FrameCounter(), why);
}

void PresentInBetween() {
    if (!interp::On() || !g_in_between || g_frame.n_commands == 0) return;
    static float max_move = -1;
    if (max_move < 0) {
        // BOF3X_INTERP_MAX: the furthest a vertex may move between two frames
        // and still be shown halfway, in target pixels. Default 96.
        char v[16] = "";
        max_move = 96;
        if (bof3::os::GetEnv("BOF3X_INTERP_MAX", v, sizeof v) > 0 && std::atof(v) > 0) max_move = static_cast<float>(std::atof(v));
    }
    if (!g_mid_vertices) {
        g_mid_vertices = static_cast<Vertex*>(Alloc(g_frame.max_vertices * sizeof(Vertex)));
        if (!g_mid_vertices) {   // asked again at the next in-between
            bof3::memory_refused::Say("smooth motion's vertices; a picture between two frames is left out");
            return;
        }
    }
    const U n_commands = g_frame.n_commands, n_vertices = g_frame.n_vertices, n_walks = g_n_walks;
    if (g_cover) g_cover();
    interp::Stats s = {};
    // BOF3X_INTERP_DEBUG=<Frame_Counter> or <first>-<last>: those in-betweens'
    // every pair and failure (interp-dbg), each headed by a FRAME line.
    static int debug_at = -2, debug_to = -1;
    if (debug_at == -2) {
        char v[32] = "";
        debug_at = bof3::os::GetEnv("BOF3X_INTERP_DEBUG", v, sizeof v) > 0 ? std::atoi(v) : -1;
        const char* dash = std::strchr(v, '-');
        debug_to = dash ? std::atoi(dash + 1) : debug_at;
    }
    const U fc = FrameCounter();
    interp::Options opts;
    opts.debug = debug_at >= 0 && static_cast<int>(fc) >= debug_at && static_cast<int>(fc) <= debug_to;
    if (opts.debug) bof3::Log("interp-dbg  FRAME %u", fc);
    opts.figures = InterpStatsOn();
    opts.figures_fc = fc;
    const std::uint64_t t0 = bof3::os::Counter();
    const bool built = interp::Build(g_frame, g_mid_vertices, max_move, &s, opts);
    const double build_ms = static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
    if (built) {
        Frame mid = g_frame;
        mid.vertices = g_mid_vertices;
        Cost().build = build_ms;
        g_in_between(mid);
        ++g_mid_presents;
        if (InterpStatsOn())
            bof3::Log("interp-stat fc %u draws %u order %u exact %u loose %u carried %u gap %u lone %u far %u "
                      "unmatched %u followed %u "
                      "moved %u snapped %u runs %u cut %u dropped %u ident %u item %u relabel %u ms %.2f after %.1f",
                      fc, s.draws, s.by_order, s.exact, s.loose, s.carried, s.by_gap, s.lone, s.far_, s.unmatched,
                      s.followed, s.moved, s.snapped, s.broken_runs, s.cut, s.order_dropped, s.by_ident, s.by_item,
                      s.relabelled, build_ms,
                      static_cast<double>(t0 - g_interp_present_at) * 1000.0 /
                          static_cast<double>(bof3::os::CounterFrequency()));
        static interp::Stats sum;
        static U frames;
        static double sum_ms, max_ms;
        sum_ms += build_ms;
        max_ms = std::max(max_ms, build_ms);
        sum.order_dropped += s.order_dropped;
        sum.draws += s.draws;
        sum.exact += s.exact;
        sum.loose += s.loose;
        sum.moved += s.moved;
        sum.far_ += s.far_;
        sum.unmatched += s.unmatched;
        sum.followed += s.followed;
        sum.snapped += s.snapped;
        if (++frames == 150) {
            bof3::Log("interp      150 in-between frames to Frame_Counter %u: %u draws a frame; exact %u, loose %u, "
                      "too far %u, "
                      "unmatched %u (followed %u); moved %u; snapped %u; match %.2f ms each, %.2f ms at most, order "
                      "dropped %u",
                      fc, sum.draws / frames, sum.exact / frames, sum.loose / frames, sum.far_ / frames,
                      sum.unmatched / frames, sum.followed / frames, sum.moved / frames, sum.snapped / frames,
                      sum_ms / frames, max_ms, sum.order_dropped);
            sum = {};
            frames = 0;
            sum_ms = max_ms = 0;
        }
    }
    g_frame.n_commands = n_commands;
    g_frame.n_vertices = n_vertices;
    g_n_walks = n_walks;
}

void AppendFill(float x0, float y0, float x1, float y1, U argb) {
    Vertex* v = AppendVertices(6);
    const float xs[6] = {x0, x1, x0, x1, x1, x0}, ys[6] = {y0, y0, y1, y0, y1, y1};
    for (U i = 0; i < 6; ++i) v[i] = Vertex{xs[i], ys[i], 0.0f, 1.0f, argb, 0, 0.0f, 0.0f};
    Command c = {};
    c.kind = Cmd::kDraw;
    c.state.topology = 0;   // a triangle list; no texture, no blend, no test
    c.first = static_cast<U>(v - g_frame.vertices);
    c.count = 6;
    AppendCommand(c);
}

void InitShim(U max_vertices, U max_commands, U arena_bytes) {
    BuildTables();
    g_frame.vertices = static_cast<Vertex*>(Alloc(max_vertices * sizeof(Vertex)));
    g_frame.commands = static_cast<Command*>(Alloc(max_commands * sizeof(Command)));
    g_frame.arena = static_cast<unsigned char*>(Alloc(arena_bytes));
    if (!g_frame.vertices || !g_frame.commands || !g_frame.arena) bof3::Fatal("render: out of memory for the frame");
    g_frame.max_vertices = max_vertices;
    g_frame.max_commands = max_commands;
    g_frame.arena_size = arena_bytes;
    g_frame.next_serial = 1;
    std::memset(&g_state, 0, sizeof g_state);
    g_state.src_blend = 2;   // D3DBLEND_ONE
    g_state.dst_blend = 1;   // D3DBLEND_ZERO
    g_state.alpha_func = 8;  // D3DCMP_ALWAYS
    g_state.point_filter = false;
    g_state.flat = false;
}

TexVersion* Use(Surface* s) {
    if (!s->version) s->version = NewVersion(s);
    return s->version;
}

void BeforeWrite(Surface* s) {
    s->dirty = true;
    if (!s->version || s->pending_draws == 0 || !s->pixels) {
        // Nothing drawn against it this frame: the GPU copy is simply stale.
        return;
    }
    const U bytes = s->pitch * s->height;
    if (g_frame.arena_used + bytes > g_frame.arena_size)
        bof3::Fatal("render: the frame arena (%u bytes) cannot hold a %u-byte texture snapshot", g_frame.arena_size, bytes);
    unsigned char* copy = g_frame.arena + g_frame.arena_used;
    g_frame.arena_used += bytes;
    std::memcpy(copy, s->pixels, bytes);
    s->version->pixels = copy;
    s->version->color_key = s->color_key;
    s->version->has_color_key = s->has_color_key;
    s->version = nullptr;
    s->pending_draws = 0;
    // The device's bound texture moves to a fresh version, so later draws see the new pixels.
    if (g_state.texture && g_state.texture->surface == s) g_state.texture = Use(s);
}

void MoveFromFrame(int x, int y, int w, int h, int to_x, int to_y) {
    if (!GrabActive()) return;
    fb_grab::Rect local = {};
    if (!fb_grab::SourceInDisplay(x, y, w, h, &local)) return;
    const int slot = g_grabs.Record({to_x, to_y, w, h});
    if (slot < 0) bof3::Fatal("render: more than %d frame-buffer grabs live at once (fb_grab::kSlots)", fb_grab::kSlots);
    Command c = {};
    c.kind = Cmd::kGrab;
    c.grab_x = local.x;
    c.grab_y = local.y;
    c.grab_w = local.w;
    c.grab_h = local.h;
    c.grab_slot = static_cast<U>(slot);
    AppendCommand(c);
    static U logged;
    if (logged < 8) {
        ++logged;
        bof3::Log("fb_grab     move (%d, %d) %d x %d to VRAM (%d, %d): grabbed from the picture at (%d, %d) into slot %d",
                  x, y, w, h, to_x, to_y, local.x, local.y, slot);
    }
}

void ShadowWritten(int x, int y, int w, int h) {
    if (!GrabActive()) return;
    g_grabs.Written({x, y, w, h});
}

void NoteDirectPage(void* texture, int x, int y, int w, int h) {
    if (!GrabActive() || !texture) return;
    // Ours only: the interface's first word is our texture table (an entry of
    // the page cache holds a texture interface or 0, never anything else).
    if (*static_cast<void* const* const*>(texture) != g_texture_vtable) return;
    Surface* s = SurfaceOfTexture(texture);
    s->direct_page = true;
    s->page_x = x;
    s->page_y = y;
    s->tile_w = w;
    s->tile_h = h;
}

// For render_d3d11.cpp: every surface, live or released.
Surface* const* AllSurfaces(U* n) {
    *n = g_n_surfaces;
    return g_surfaces;
}

// --- the quicksave (SP-G, docs/quicksave.md, the graphics participant) -----------------------------

void ReleaseAfterPresent(void* object) {
    if (!object) return;
    if (!Ours(object)) {
        // Capcom's DirectX 6 objects (BOF3X_ORIGINAL): nothing of ours draws
        // from them later, and DirectDraw keeps what a pending blit needs.
        ComRelease(object);
        return;
    }
    if (g_n_deferred >= kMaxDeferred) bof3::Fatal("render: more than %u releases deferred to the next present", kMaxDeferred);
    g_deferred[g_n_deferred++] = object;
}

U DeferredReleases() { return g_n_deferred; }

void ReleaseDeferredNow() { ReleaseDeferred(); }

PipeState PipeForSnapshot() {
    PipeState s = g_state;
    s.texture = nullptr;
    s.grab_slot = 0;
    std::memset(s.grab_off, 0, sizeof s.grab_off);
    std::memset(s.grab_tile, 0, sizeof s.grab_tile);
    std::memset(s.grab_size, 0, sizeof s.grab_size);
    s.grab_slot2 = 0;
    std::memset(s.grab_off2, 0, sizeof s.grab_off2);
    std::memset(s.grab_size2, 0, sizeof s.grab_size2);
    return s;
}

void RestorePipe(const PipeState& state, U clear_color) {
    g_state = state;
    g_state.texture = nullptr;
    g_state.grab_slot = 0;
    g_state.grab_slot2 = 0;
    g_clear_color = clear_color;
}

U ClearColor() { return g_clear_color; }

void ForgetGrabs() { g_grabs.Clear(); }

}  // namespace render
