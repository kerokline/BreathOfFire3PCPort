// What every GPU half of the render backend does the same way, whatever API
// runs the recorded frame (render_d3d11.cpp, render_sdlgpu.cpp;
// docs/sdl-gpu-round.md section 3): the surface's pixels made B8G8R8A8, the
// rule that merges draws, the factor pairs the draw by texel can take
// (DIV-0160), the present's rectangle (DIV-0042), the frame as a BMP, the
// look asked for, and the x87 control word kept across a driver call.
//
// Moved out of render_d3d11.cpp unchanged (2026-11-28), so that a second
// backend has one text of each to agree with and not a copy to keep equal.
#pragma once

#include <cstdint>
#include <filesystem>

#include "render/render_shim.h"

namespace render {

// The game's x87 arithmetic runs under control word 0x027F
// (docs/psx-library-layer.md section 2, 11 million calls measured), and a
// driver's present is free to change it - the fixed-point conversions in the
// frame after went wrong the first time the Direct3D 11 backend showed a
// frame. Every entry into a GPU API keeps the word it found.
class FpuGuard {
public:
    FpuGuard() { __asm__ volatile("fnstcw %0" : "=m"(cw_)); }
    ~FpuGuard() { __asm__ volatile("fldcw %0" : : "m"(cw_)); }
    FpuGuard(const FpuGuard&) = delete;
    FpuGuard& operator=(const FpuGuard&) = delete;

private:
    std::uint16_t cw_;
};

// BOF3X_PRESENT: clean (unset) or satpixie (DIV-0043). "crt" was our own
// look (DIV-0037), withdrawn 2026-09-27; asking for it stops loudly rather
// than silently drawing something else (the launcher maps an old ini's
// screen=crt to satpixie itself).
enum class Look { kClean, kSatpixie };
Look LookWanted();

// A surface's pixels as the GPU takes them. Both blocks are scratch memory
// that the next Convert overwrites.
struct Converted {
    const unsigned char* bgra;   // width * height texels, B, G, R, A bytes, rows of width * 4 bytes
    const unsigned char* stp;    // DIV-0160: one byte a texel, 255 where the colour has bit 15; null when the surface carries none
};

// Converts `pixels` (the surface's format) to B8G8R8A8: alpha 0 for a texel
// whose alpha bit is clear (a format with alpha) or that equals the colour
// key `keyed` / `key`; 255 otherwise. DIV-0160: while the textures carry bit
// 15 (render_shim.h StpTexels), a texel with its alpha bit clear and a
// non-zero colour is a colour with bit 15 set - alpha 255 here, as any drawn
// texel, and 255 in the bit-15 plane; alpha clear and colour 0 is
// transparent.
Converted Convert(const Surface* s, const unsigned char* pixels, bool keyed, U key);

// Two draws that one call can run: every field the GPU side reads is equal.
// `flat` is not compared: DrawPrimitive already baked it into the vertices.
bool SameState(const PipeState& a, const PipeState& b);

// DIV-0160 step 3: the D3DBLEND pairs the draw by texel can express - a
// source factor that is one number for all three channels and a destination
// factor that reads only the source. Capcom's D3d_SetBlend uses four: 5 / 6,
// 2 / 2, 1 / 4, 5 / 2.
bool StpFactors(U src, U dst);

// DIV-0042: where the target goes on a client of cw x ch. With snap, a whole
// multiple of the target, centred, black around it. Without snap, or when the
// client is smaller than the target (a window dragged small, or F8 back to a
// window from a borderless start, DIV-0036), the largest fit of the target's
// shape: the picture fills the client's height or width, never cropped.
struct PictureRect {
    U x, y, w, h;
};
PictureRect PresentRect(U cw, U ch, U target_w, U target_h, bool snap);

// Writes `bgra` (rows top-down, `pitch` bytes apart, B, G, R, X bytes a
// pixel) bottom-up as a 24-bit BMP: no compressor to carry, and PIL reads it.
// False, with the reason logged, when the file cannot be written.
bool WriteBmp(const std::filesystem::path& path, const unsigned char* bgra, U w, U h, U pitch);

}  // namespace render
