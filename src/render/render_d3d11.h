// The render backend's GPU half on Direct3D 11 (docs/render-backend.md):
// render_backend.h's calls, as BOF3X_RENDER_API=d3d11 (the default) takes
// them. render_backend.cpp is the one caller.
#pragma once

#include "render/render_backend.h"

namespace render::d3d11 {

void Init(const Options& options);
void SweepReleased();
U TargetWidth();
U TargetHeight();
U TargetScale();
void RequestScale(U k);
void SetRescaleHook(void (*hook)(U k));
bool SaveFrame(const wchar_t* path);
#ifndef _WIN32
bool PresentMovie(const MoviePicture& picture);
#endif

}  // namespace render::d3d11
