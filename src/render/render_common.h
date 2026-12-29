// What every GPU half of the render backend does the same way, whatever API
// runs the recorded frame (render_d3d11.cpp, render_sdlgpu.cpp;
// docs/sdl-gpu-round.md section 3): the surface's pixels made B8G8R8A8, the
// rule that merges draws, the factor pairs the draw by texel can take
// (DIV-0160), the present's rectangle (DIV-0042), the frame as a BMP, the
// look asked for, and the floating-point control state kept across a driver
// call.
//
// Moved out of render_d3d11.cpp unchanged (2026-11-28), so that a second
// backend has one text of each to agree with and not a copy to keep equal.
#pragma once

#include <cstdint>
#include <filesystem>

#include "os/fp_control.h"
#include "render/render_shim.h"

namespace render {

// The game's x87 arithmetic ran under control word 0x027F
// (docs/psx-library-layer.md section 2, 11 million calls measured), and a
// driver's present is free to change it - the fixed-point conversions in the
// frame after went wrong the first time the Direct3D 11 backend showed a
// frame. Our arithmetic is SSE2 on both x86 builds and NEON on ARM64 now, so
// what a driver could change under it is MXCSR or FPCR as much as the x87
// word (docs/x87-control-word.md 4.4, the owner's call 3, 2026-12-06).
//
// Every entry into a GPU API keeps the floating-point control state it found
// and puts it back at every exit: on x86 the x87 control word and MXCSR's
// control bits (DAZ, the masks, the rounding, FZ; the sticky flags stay as the
// call left them), on ARM64 FPCR (os/fp_control.h; the register itself, not
// <cfenv>: fesetenv would put FPSR's flags back too, fesetround only the
// rounding). The first exit that finds a register changed logs it, once for
// each register in the process: the site (the function the guard is in), the
// register, the value found and the value put back. That line is the
// measurement of whether any driver does it (x87-control-word.md 8).
class FpuGuard {
public:
    explicit FpuGuard(const char* site = __builtin_FUNCTION()) : site_(site) {
#if defined(__i386__) || defined(__x86_64__)
        bof3::os::fp::StoreX87(&cw_);
        bof3::os::fp::StoreMxcsr(&mxcsr_);
#else
        fpcr_ = bof3::os::fp::Fpcr();
#endif
    }
    ~FpuGuard() {
#if defined(__i386__) || defined(__x86_64__)
        std::uint16_t cw;
        bof3::os::fp::StoreX87(&cw);
        if (cw != cw_) Changed(kX87, cw, cw_);
        bof3::os::fp::LoadX87(&cw_);
        std::uint32_t mxcsr;
        bof3::os::fp::StoreMxcsr(&mxcsr);
        const std::uint32_t back = (mxcsr & ~bof3::os::fp::kMxcsrControl) | (mxcsr_ & bof3::os::fp::kMxcsrControl);
        if (back != mxcsr) Changed(kMxcsr, mxcsr, back);
        bof3::os::fp::LoadMxcsr(&back);
#else
        const std::uint64_t fpcr = bof3::os::fp::Fpcr();
        if (fpcr != fpcr_) Changed(kFpcr, fpcr, fpcr_);
        bof3::os::fp::SetFpcr(fpcr_);
#endif
    }
    FpuGuard(const FpuGuard&) = delete;
    FpuGuard& operator=(const FpuGuard&) = delete;

    enum Register { kX87, kMxcsr, kFpcr };

private:
    // The line, once for each register (render_common.cpp).
    void Changed(Register reg, std::uint64_t found, std::uint64_t restored) const;

    const char* site_;
#if defined(__i386__) || defined(__x86_64__)
    std::uint16_t cw_;
    std::uint32_t mxcsr_;
#else
    std::uint64_t fpcr_;
#endif
};

// The guard shown firing (BOF3X_SELFTEST_ONLY in the exe hosts): inside a
// guard at FpuGuard_SelfTest it sets MXCSR's rounding toward zero and the x87
// word's rounding toward zero (FPCR's rounding on ARM64), then checks that
// each is back after the guard and that the guard logged each; a Fatal
// otherwise. The once-per-register state is put back after it, so a driver's
// change later in the run still logs.
void FpuGuard_SelfTest();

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

// The shift and width of a channel mask.
void MaskBits(U mask, U* shift, U* bits);

// A channel of `raw` under a mask of `bits` at `shift`, widened to 8 bits with
// the high bits repeated below, as DirectDraw expanded them.
inline U Channel(U raw, U mask, U shift, U bits) {
    if (bits == 0) return 0;
    const U v = (raw & mask) >> shift;
    if (bits >= 8) return v >> (bits - 8);
    return (v << (8 - bits)) | (v >> (2 * bits > 8 ? 2 * bits - 8 : 0));
}

// Verifies that a built-in shader source's SHA-256 matches the digest recorded
// when its compiled bytecode was generated; Fatal on mismatch.
void VerifyShaderSource(const char* name, const char* src, const char* expected_sha256,
                        const char* tool = "tools/compile_shaders.py");

// Converts `pixels` (the surface's format) to B8G8R8A8: alpha 0 for a texel
// whose alpha bit is clear (a format with alpha) or that equals the colour
// key `keyed` / `key`; 255 otherwise. DIV-0160: while the textures carry bit
// 15 (render_shim.h StpTexels), a texel with its alpha bit clear and a
// non-zero colour is a colour with bit 15 set - alpha 255 here, as any drawn
// texel, and 255 in the bit-15 plane; alpha clear and colour 0 is
// transparent.
Converted Convert(const Surface* s, const unsigned char* pixels, bool keyed, U key);

// BOF3X_FPS_LOG=2 (tooling): where one present's time goes, summed over its
// textures, for the "present" line the SDL GPU half writes when a present
// takes kPresentCostMs or more (docs/slow-presents.md). `build` is the
// in-between's own (interp.h Build), put here by the shim.
struct PresentCost {
    double build, create, convert, put, run, acquire, submit;   // ms; run is the whole of RunFrame, the first four but build inside it
    U made, uploads, bytes, buffers;                            // textures made, textures written, their bytes, upload buffers made
};
constexpr double kPresentCostMs = 3.0;
PresentCost& Cost();
bool CostOn();

// Adds the time from its making to its end to `sum`, when CostOn().
class CostTimer {
public:
    explicit CostTimer(double& sum);
    ~CostTimer();
    CostTimer(const CostTimer&) = delete;
    CostTimer& operator=(const CostTimer&) = delete;

private:
    double& sum_;
    std::uint64_t t0_;
};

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

// The overlay (docs/achievements-round.md stage D, step D-2): pictures drawn
// on the window after the present's scale step and any look, in the window's
// own pixels - so they are sharp at every scale and filter, and are in no
// saved frame of the target and no state hash. What the game shows that is
// not game content (the notices) is drawn so.
//
// One opaque picture for each item, drawn as one quad by the present's own
// shaders, mixed with what is under it by one number for the whole picture
// (`alpha`): no shader of its own on either backend. The backend keeps a
// texture for each slot and loads the pixels again when `version` or the
// size changes.
struct OverlayItem {
    const unsigned char* bgrx;   // w * h pixels, B, G, R, X bytes, rows top-down, w * 4 bytes each; the owner's until the next call
    U w, h;
    U version;                   // changes when the pixels do
    int x, y;                    // the top-left corner in the client
    float alpha;                 // 0 (not seen) to 1 (covers what is under it)
};
constexpr U kOverlaySlots = 3;
// Called by each present with a picture to show, on the render stack: the
// client's size and where the game's picture is on it. Fills items[0..n) -
// an item's place in the array is its slot - and returns n <= kOverlaySlots;
// an item with w 0 is not drawn.
using OverlayFn = U (*)(U client_w, U client_h, const PictureRect& picture, OverlayItem* items);
void SetOverlay(OverlayFn fn);
// For the backends: 0 with no function set.
U OverlayItems(U client_w, U client_h, const PictureRect& picture, OverlayItem* items);

// Swaps the R and B channels of `count` 32-bit pixels (R8G8B8A8 <-> B8G8R8A8).
// `dst` and `src` may be identical (in-place) or non-overlapping.
void SwapRB32(unsigned char* dst, const unsigned char* src, U count);

// Packs `count` B8G8R8A8 pixels (4 * count bytes) into tightly packed B8G8R8
// (3 * count bytes). `dst` and `src` may alias when `dst <= src`.
void PackBgraToBgr(unsigned char* dst, const unsigned char* src, U count);

// Exhaustive 65,536-value 16-bit and 32-bit cross-ISA bit-exact self-test for
// Convert(), SwapRB32(), and PackBgraToBgr(). Returns true iff every supported
// SIMD ISA on this host matches Scalar with zero bit differences.
bool SelfTestPixelSimd();

// Writes `bgra` (rows top-down, `pitch` bytes apart, B, G, R, X bytes a
// pixel) bottom-up as a 24-bit BMP: no compressor to carry, and PIL reads it.
// False, with the reason logged, when the file cannot be written.
bool WriteBmp(const std::filesystem::path& path, const unsigned char* bgra, U w, U h, U pitch);

}  // namespace render
