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
void RequestPad(U pad_x);
void SetRescaleHook(void (*hook)(U k));
bool SaveFrame(const wchar_t* path);
#ifndef _WIN32
bool PresentMovie(const MoviePicture& picture);
#endif
// The scene's and the present's HLSL, as this program holds them: the SDL GPU
// backend's Direct3D 12 shaders are made from the same texts
// (shaders_d3d12.h), and it checks them against the hash those were made from.
const char* SceneHlsl();
const char* PresentHlsl();

}  // namespace render::d3d11
