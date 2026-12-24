// The render backend's GPU half, whichever API runs it (docs/render-backend.md,
// docs/sdl-gpu-round.md).
//
// Runs the frame that render_shim.cpp recorded - clears and TLVERTEX draws
// against the game's own surfaces - into a render target of the logical
// picture's size times an integer scale, then puts that target on the
// window, centred, and presents. Two implementations take these calls, and
// BOF3X_RENDER_API picks one at the first of them:
//
//   d3d11    render_d3d11.cpp: Direct3D 11 (Microsoft's on Windows,
//            DXVK-native's on Linux). The default, and the one every route
//            was proven on.
//   sdlgpu   render_sdlgpu.cpp: SDL3's GPU API (IDEAS I63). In the build
//            where BOF3X_SDLGPU is 1 (below); asking for it on a build
//            without it stops by name.
//
// Every entry into a GPU API runs on the main thread, on a render stack of
// its own, 1 MB, since the game calls the present from a 16 KB task stack
// (docs/SCAFFOLDING.md section 3, docs/render-backend.md section 4); a call
// from another thread ends the process.
#pragma once

#include <cstdint>

#include "render/render_shim.h"

// The build switch of the SDL GPU backend: 1 when render_sdlgpu.cpp is
// built and BOF3X_RENDER_API=sdlgpu is a name this build takes. CMake's
// option BOF3X_SDLGPU sets it (on everywhere since stage S4,
// docs/sdl-gpu-s4-s5-round.md 2.1). A compile outside CMake
// (tools/linux_probe/linux_tree.py) takes the same default from here.
#ifndef BOF3X_SDLGPU
#define BOF3X_SDLGPU 1
#endif
// The build switch of the Direct3D 11 backend: 1 (the default) when
// render_d3d11.cpp is built; 0 in a build with no Direct3D 11 - no DXVK, the
// SDL GPU backend the one renderer and the default, BOF3X_RENDER_API=d3d11 a
// stop by name. CMake's option BOF3X_D3D11 OFF sets 0 (off Windows only;
// docs/sdl-gpu-s4-s5-round.md 5A, docs/android-round.md 1.3 seam 1).
#ifndef BOF3X_D3D11
#define BOF3X_D3D11 1
#endif
// (CMake refuses BOF3X_D3D11 OFF without BOF3X_SDLGPU: a build with neither
// has no renderer, and render_sdlgpu.h then declares nothing to call.)
#if !BOF3X_D3D11 && defined(_WIN32)
#error "BOF3X_D3D11=0 is off Windows only: Windows' Direct3D 11 is Microsoft's"
#endif

struct SDL_Window;

namespace render {

struct Options {
    void* hwnd;            // the game's window, as Direct3D 11 takes it (game_window::RendererWindow)
    SDL_Window* sdl_window;   // the same window as SDL's, for the SDL GPU backend (game_window::SdlWindow); null when it is not SDL's
    U logical_w, logical_h;   // the view the game draws, in its own pixels: 320 x 240
    U scale;               // integer scale k: the target is (logical_w + 2 pad_x) k x logical_h k
    U pad_x;               // columns each side of the view, in the game's pixels: 32 at 16:10, 53 at 16:9 and 120 at 21:9 (DIV-0041), else 0
    bool point_filter;     // the present pass: nearest (true) or bilinear
    bool vsync;            // the display's refresh waited for: PresentAsked() is kVsync (DIV-0266)
    bool snap;             // DIV-0042: the present scales the target by a whole number (true) or fits it to the client
};

// The API BOF3X_RENDER_API names. Read once; anything but the two names
// above stops loudly.
enum class Api { kD3d11, kSdlGpu };
Api ApiWanted();

// How a frame is put on the window (DIV-0266): BOF3X_PRESENT_MODE, the
// launcher's present=, one of auto (the default), mailbox, vsync and
// immediate; BOF3X_VSYNC=1 (the developer's switch before it) is vsync. Read
// once; another word stops loudly. Auto is mailbox where the window has it,
// else vsync: Metal has no mailbox, and immediate tears (the owner, macOS
// round wave M2). Direct3D 11 waits for the refresh under vsync alone; its
// one-buffer swap chain goes through the compositor in the three others.
enum class Present { kAuto, kMailbox, kVsync, kImmediate };
Present PresentAsked();
const char* PresentName(Present present);
const char* ApiName(Api api);

// Creates the device and swap chain on the window. Fatal on failure with the
// reason in the log. Installs itself as the shim's present hook.
void InitBackend(const Options& options);

// Frees the GPU objects of released surfaces. Called by the present.
void SweepReleased();

// The target's size now in pixels - (logical_w + 2 pad_x) k by logical_h k -
// and its k (for the set-up to hand the game).
U TargetWidth();
U TargetHeight();
U TargetScale();

// DIV-0042: asks for the target to be remade at scale k (1..8) after the
// next present - between frames, so no recorded draw meets the wrong size.
// The hook is called on the render stack right after the target changes,
// with the new k, for the set-up to give the game its new numbers.
void RequestScale(U k);
void SetRescaleHook(void (*hook)(U k));

// DIV-0041: asks for the target to be remade with `pad_x` columns each side of
// the view (Options::pad_x), at the same point and with the same hook as
// RequestScale: the picture's shape changed during play (Widescreen_SetMode).
void RequestPad(U pad_x);

// Writes the target - the last frame presented, at its own size, before the
// present's scaling and any look - to `path` as a 24-bit BMP. For a
// recipe's shot (BOF3X_SHOT_DIR) and F11: the frame as the game drew it,
// whatever covers the window. False before the device exists or when the
// file cannot be written; the reason is logged.
bool SaveFrame(const wchar_t* path);

// The movies' picture on a system with no GDI (docs/replacing-mci.md
// section 9; the owner's call of 2026-11-19: the renderer comes up before
// the movies there). fmv_play.cpp's native::Draw calls it with each frame it
// draws. The first call makes the device and the swap chain on `window` (the
// renderer's window, game_window::RendererWindow); InitBackend later keeps
// them and makes the rest. Windows draws its movies with GDI and has no such
// call: the struct is declared there for render_sdlgpu.cpp, whose half of it
// is built wherever the backend is (whether Windows under sdlgpu takes this
// path is stage S3's question, docs/sdl-gpu-round.md 6a).
struct MoviePicture {
    void* window;              // the renderer's window, as Options::hwnd
    SDL_Window* sdl_window;    // and as Options::sdl_window
    const void* pixels;        // the decoder's frame: B, G, R, X bytes a pixel, rows top-down, width * 4 bytes each
    U width, height;
    int left, top, dest_w, dest_h;   // DIV-0035's rectangle in the client
    bool whole;                // DIV-0042: a whole multiple - each pixel repeated (point); else a fit, averaged (mips, linear)
    const char* shot;          // non-null: the picture presented is also written here as a 24-bit BMP, the whole client
};

// The client cleared to black, the frame drawn into the rectangle, the
// present. Fatal when the device cannot be made; false, with the reason
// logged, when a shot asked for cannot be written.
// Off Windows every movie is drawn so. On Windows the movies are GDI's under
// Direct3D 11 (fmv_play_win32.cpp) and the renderer's under the SDL GPU
// backend: GDI is not shown in a window that an SDL GPU swap chain has
// presented to (docs/sdl-gpu-round.md 6b.3). MoviesByRenderer says which.
bool MoviesByRenderer();
#if !defined(_WIN32) || BOF3X_SDLGPU
bool PresentMovie(const MoviePicture& picture);
#endif

}  // namespace render
