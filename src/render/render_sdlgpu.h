// The render backend's GPU half on SDL3's GPU API (docs/sdl-gpu-round.md,
// IDEAS I63): render_backend.h's calls, as BOF3X_RENDER_API=sdlgpu takes
// them. render_backend.cpp is the one caller. Where BOF3X_SDLGPU is 0
// (render_backend.h) render_sdlgpu.cpp compiles to nothing and
// render_backend.cpp refuses the name.
#pragma once

#include "render/render_backend.h"

#if BOF3X_SDLGPU
namespace render::sdlgpu {

void Init(const Options& options);
void SweepReleased();
U TargetWidth();
U TargetHeight();
U TargetScale();
void RequestScale(U k);
void RequestPad(U pad_x);
void SetRescaleHook(void (*hook)(U k));
bool SaveFrame(const wchar_t* path);
bool PresentMovie(const MoviePicture& picture);

}  // namespace render::sdlgpu
#endif
