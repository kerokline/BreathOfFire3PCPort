// Text and simple shapes drawn into a picture in memory, for what the game
// shows that is not game content (docs/achievements-round.md stage D, step
// D-2): the notices' panels. Not the game's glyph set and not the game's
// window code: the launcher's text font, Droid Sans, built into the program
// as bytes (cmake/overlay_text.cmake; docs/THIRD_PARTY.md section 6), drawn
// by stb_truetype.
//
// A Canvas is opaque: B, G, R, X bytes a pixel, rows top-down. Letters and
// edges are blended onto what the canvas already holds, so the picture needs
// no alpha of its own; the renderer draws it as one quad.
// No system calls and no log: a caller with bad sizes gets nothing drawn.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace render {

struct Canvas {
    unsigned w = 0, h = 0;
    std::vector<unsigned char> bgrx;   // w * h * 4

    void Reset(unsigned width, unsigned height, std::uint32_t rgb);
    // Rectangles in pixels, cut to the canvas. `cover` 0..255 blends rgb over what is there.
    void Fill(int x, int y, int rw, int rh, std::uint32_t rgb, unsigned cover = 255);
    void Frame(int x, int y, int rw, int rh, int thick, std::uint32_t rgb);
    // A five-point star in the square (x, y, side), its edges smooth.
    void Star(int x, int y, int side, std::uint32_t rgb);
    // A picture of sw x sh pixels (B, G, R, X, rows sw * 4 apart) into (x, y, dw, dh), each pixel the
    // average of what it covers (smaller) or the nearest (larger).
    void Picture(int x, int y, int dw, int dh, const unsigned char* src, unsigned sw, unsigned sh);
};

// False when the built-in font cannot be read (never, for the file the build names).
bool TextReady();
// The font's ascent, descent (a positive number) and line step at `px` (the em's height in pixels).
struct TextMetrics {
    float ascent, descent, line;
};
TextMetrics TextMetricsAt(float px);
// The width of `utf8` at `px`, in pixels.
float TextWidth(std::string_view utf8, float px);
// Draws `utf8` with its baseline at `baseline` and its left edge at `x`. Returns the x after the last letter.
float TextDraw(Canvas& canvas, float x, float baseline, std::string_view utf8, float px, std::uint32_t rgb);
// How many bytes of `utf8` fit in `width` at `px`, never cutting a character.
std::size_t TextFit(std::string_view utf8, float px, float width);

}  // namespace render
