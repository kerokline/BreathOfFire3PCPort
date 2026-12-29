// render/text_face.h: Droid Sans through stb_truetype, and the canvas's shapes.
#include "render/text_face.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

// stb_truetype, from Dear ImGui's tree (imstb_truetype.h; MIT or public
// domain, docs/THIRD_PARTY.md section 6). Its functions are this file's alone.
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wcast-qual"
#pragma clang diagnostic ignored "-Wimplicit-fallthrough"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "imstb_truetype.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// tools/embed_file.py's output (cmake/overlay_text.cmake): DroidSans.ttf's bytes.
namespace bof3x::ui {
extern const unsigned char kOverlayTextFont[];
extern const unsigned kOverlayTextFontSize;
}  // namespace bof3x::ui

namespace render {

namespace {

struct Face {
    stbtt_fontinfo info;
    bool tried = false;
    bool ok = false;
};

Face& TheFace() {
    static Face face;
    if (!face.tried) {
        face.tried = true;
        const int at = stbtt_GetFontOffsetForIndex(bof3x::ui::kOverlayTextFont, 0);
        face.ok = at >= 0 && stbtt_InitFont(&face.info, bof3x::ui::kOverlayTextFont, at) != 0;
    }
    return face;
}

// The next character of `s` from `*at`, which moves past it. A byte that
// starts no character gives U+FFFD and moves one byte.
std::uint32_t NextChar(std::string_view s, std::size_t* at) {
    const std::size_t i = *at;
    const unsigned c = static_cast<unsigned char>(s[i]);
    const unsigned need = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 4;
    *at = i + 1;
    if (need == 0) return c;
    if (need == 4 || i + need >= s.size()) return 0xFFFD;
    std::uint32_t cp = c & (0x3Fu >> need);
    for (unsigned k = 1; k <= need; ++k) {
        const unsigned b = static_cast<unsigned char>(s[i + k]);
        if ((b & 0xC0) != 0x80) return 0xFFFD;
        cp = (cp << 6) | (b & 0x3F);
    }
    *at = i + 1 + need;
    return cp;
}

inline void Blend(unsigned char* p, std::uint32_t rgb, unsigned cover) {
    const unsigned r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    p[0] = static_cast<unsigned char>((b * cover + p[0] * (255 - cover) + 127) / 255);
    p[1] = static_cast<unsigned char>((g * cover + p[1] * (255 - cover) + 127) / 255);
    p[2] = static_cast<unsigned char>((r * cover + p[2] * (255 - cover) + 127) / 255);
    p[3] = 255;
}

}  // namespace

void Canvas::Reset(unsigned width, unsigned height, std::uint32_t rgb) {
    w = width;
    h = height;
    bgrx.assign(static_cast<std::size_t>(w) * h * 4, 0);
    Fill(0, 0, static_cast<int>(w), static_cast<int>(h), rgb);
}

void Canvas::Fill(int x, int y, int rw, int rh, std::uint32_t rgb, unsigned cover) {
    const int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    const int x1 = x + rw > static_cast<int>(w) ? static_cast<int>(w) : x + rw;
    const int y1 = y + rh > static_cast<int>(h) ? static_cast<int>(h) : y + rh;
    if (x0 >= x1 || y0 >= y1) return;
    if (cover >= 255) {
        const unsigned char b = static_cast<unsigned char>(rgb & 0xFF);
        const unsigned char g = static_cast<unsigned char>((rgb >> 8) & 0xFF);
        const unsigned char r = static_cast<unsigned char>((rgb >> 16) & 0xFF);
        for (int yy = y0; yy < y1; ++yy) {
            unsigned char* p = bgrx.data() + (static_cast<std::size_t>(yy) * w + x0) * 4;
            for (int xx = x0; xx < x1; ++xx, p += 4) {
                p[0] = b;
                p[1] = g;
                p[2] = r;
                p[3] = 255;
            }
        }
        return;
    }
    for (int yy = y0; yy < y1; ++yy) {
        unsigned char* p = bgrx.data() + (static_cast<std::size_t>(yy) * w + x0) * 4;
        for (int xx = x0; xx < x1; ++xx, p += 4) Blend(p, rgb, cover);
    }
}

void Canvas::Frame(int x, int y, int rw, int rh, int thick, std::uint32_t rgb) {
    if (thick < 1) thick = 1;
    Fill(x, y, rw, thick, rgb);
    Fill(x, y + rh - thick, rw, thick, rgb);
    Fill(x, y + thick, thick, rh - 2 * thick, rgb);
    Fill(x + rw - thick, y + thick, thick, rh - 2 * thick, rgb);
}

void Canvas::Star(int x, int y, int side, std::uint32_t rgb) {
    if (side < 2) return;
    // Ten corners, outer and inner in turn, the first at the top.
    float px[10], py[10];
    const float c = side * 0.5f, outer = side * 0.48f, inner = outer * 0.4f;
    for (int i = 0; i < 10; ++i) {
        const float a = -1.5707963f + i * 0.62831853f;
        const float r = (i & 1) ? inner : outer;
        px[i] = c + r * std::cos(a);
        py[i] = c + r * std::sin(a) + side * 0.03f;
    }
    float slope[10];
    for (int i = 0, j = 9; i < 10; j = i++) {
        const float dy = py[j] - py[i];
        slope[i] = dy != 0.0f ? (px[j] - px[i]) / dy : 0.0f;
    }
    // Four by four samples a pixel, each inside or outside by the crossing count.
    for (int yy = 0; yy < side; ++yy) {
        if (y + yy < 0 || y + yy >= static_cast<int>(h)) continue;
        for (int xx = 0; xx < side; ++xx) {
            if (x + xx < 0 || x + xx >= static_cast<int>(w)) continue;
            unsigned in = 0;
            for (int s = 0; s < 16; ++s) {
                const float sx = xx + ((s & 3) + 0.5f) * 0.25f, sy = yy + ((s >> 2) + 0.5f) * 0.25f;
                bool inside = false;
                for (int i = 0, j = 9; i < 10; j = i++) {
                    if ((py[i] > sy) != (py[j] > sy) && sx < (sy - py[i]) * slope[i] + px[i]) inside = !inside;
                }
                in += inside;
            }
            if (in) Blend(bgrx.data() + (static_cast<std::size_t>(y + yy) * w + (x + xx)) * 4, rgb, in * 255 / 16);
        }
    }
}

void Canvas::Picture(int x, int y, int dw, int dh, const unsigned char* src, unsigned sw, unsigned sh) {
    if (dw <= 0 || dh <= 0 || sw == 0 || sh == 0 || !src) return;
    for (int yy = 0; yy < dh; ++yy) {
        if (y + yy < 0 || y + yy >= static_cast<int>(h)) continue;
        // The source rows this row covers: at least one.
        unsigned sy0 = static_cast<unsigned>(static_cast<std::uint64_t>(yy) * sh / dh);
        unsigned sy1 = static_cast<unsigned>(static_cast<std::uint64_t>(yy + 1) * sh / dh);
        if (sy1 <= sy0) sy1 = sy0 + 1;
        for (int xx = 0; xx < dw; ++xx) {
            if (x + xx < 0 || x + xx >= static_cast<int>(w)) continue;
            unsigned sx0 = static_cast<unsigned>(static_cast<std::uint64_t>(xx) * sw / dw);
            unsigned sx1 = static_cast<unsigned>(static_cast<std::uint64_t>(xx + 1) * sw / dw);
            if (sx1 <= sx0) sx1 = sx0 + 1;
            unsigned sum[3] = {0, 0, 0}, n = 0;
            for (unsigned sy = sy0; sy < sy1 && sy < sh; ++sy) {
                const unsigned char* p = src + (static_cast<std::size_t>(sy) * sw + sx0) * 4;
                for (unsigned sx = sx0; sx < sx1 && sx < sw; ++sx, p += 4) {
                    sum[0] += p[0];
                    sum[1] += p[1];
                    sum[2] += p[2];
                    ++n;
                }
            }
            if (!n) continue;
            unsigned char* d = bgrx.data() + (static_cast<std::size_t>(y + yy) * w + (x + xx)) * 4;
            d[0] = static_cast<unsigned char>(sum[0] / n);
            d[1] = static_cast<unsigned char>(sum[1] / n);
            d[2] = static_cast<unsigned char>(sum[2] / n);
            d[3] = 255;
        }
    }
}

bool TextReady() { return TheFace().ok; }

TextMetrics TextMetricsAt(float px) {
    Face& f = TheFace();
    if (!f.ok) return {0, 0, 0};
    int ascent = 0, descent = 0, gap = 0;
    stbtt_GetFontVMetrics(&f.info, &ascent, &descent, &gap);
    const float s = stbtt_ScaleForMappingEmToPixels(&f.info, px);
    return {ascent * s, -descent * s, (ascent - descent + gap) * s};
}

float TextWidth(std::string_view utf8, float px) {
    Face& f = TheFace();
    if (!f.ok) return 0;
    const float s = stbtt_ScaleForMappingEmToPixels(&f.info, px);
    float x = 0;
    int last = 0;
    for (std::size_t at = 0; at < utf8.size();) {
        const int glyph = stbtt_FindGlyphIndex(&f.info, static_cast<int>(NextChar(utf8, &at)));
        if (last) x += stbtt_GetGlyphKernAdvance(&f.info, last, glyph) * s;
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(&f.info, glyph, &advance, &bearing);
        x += advance * s;
        last = glyph;
    }
    return x;
}

std::size_t TextFit(std::string_view utf8, float px, float width) {
    Face& f = TheFace();
    if (!f.ok) return 0;
    const float s = stbtt_ScaleForMappingEmToPixels(&f.info, px);
    float x = 0;
    int last = 0;
    std::size_t at = 0;
    while (at < utf8.size()) {
        std::size_t next = at;
        const int glyph = stbtt_FindGlyphIndex(&f.info, static_cast<int>(NextChar(utf8, &next)));
        if (last) x += stbtt_GetGlyphKernAdvance(&f.info, last, glyph) * s;
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(&f.info, glyph, &advance, &bearing);
        x += advance * s;
        if (x > width) break;
        last = glyph;
        at = next;
    }
    return at;
}

float TextDraw(Canvas& canvas, float x, float baseline, std::string_view utf8, float px, std::uint32_t rgb) {
    Face& f = TheFace();
    if (!f.ok || canvas.w == 0 || canvas.h == 0) return x;
    const float s = stbtt_ScaleForMappingEmToPixels(&f.info, px);
    static thread_local std::vector<unsigned char> cover;
    int last = 0;
    for (std::size_t at = 0; at < utf8.size();) {
        const int glyph = stbtt_FindGlyphIndex(&f.info, static_cast<int>(NextChar(utf8, &at)));
        if (last) x += stbtt_GetGlyphKernAdvance(&f.info, last, glyph) * s;
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(&f.info, glyph, &advance, &bearing);
        // The letter at its place to a part of a pixel, so the spacing is the font's at every size.
        const float fx = std::floor(x), shift = x - fx;
        int x0, y0, x1, y1;
        stbtt_GetGlyphBitmapBoxSubpixel(&f.info, glyph, s, s, shift, 0, &x0, &y0, &x1, &y1);
        const int gw = x1 - x0, gh = y1 - y0;
        if (gw > 0 && gh > 0) {
            cover.assign(static_cast<std::size_t>(gw) * gh, 0);
            stbtt_MakeGlyphBitmapSubpixel(&f.info, cover.data(), gw, gh, gw, s, s, shift, 0, glyph);
            const int left = static_cast<int>(fx) + x0, top = static_cast<int>(std::lround(baseline)) + y0;
            for (int yy = 0; yy < gh; ++yy) {
                const int cy = top + yy;
                if (cy < 0 || cy >= static_cast<int>(canvas.h)) continue;
                for (int xx = 0; xx < gw; ++xx) {
                    const int cx = left + xx;
                    const unsigned c = cover[static_cast<std::size_t>(yy) * gw + xx];
                    if (!c || cx < 0 || cx >= static_cast<int>(canvas.w)) continue;
                    Blend(canvas.bgrx.data() + (static_cast<std::size_t>(cy) * canvas.w + cx) * 4, rgb, c);
                }
            }
        }
        x += advance * s;
        last = glyph;
    }
    return x;
}

}  // namespace render
