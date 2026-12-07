// Which graphics API this computer can start (docs/sdl-gpu-s4-s5-round.md
// 2.1): the launcher asks the SDL it is linked with - the SDL the game is
// linked with - before it offers Direct3D 12 or Vulkan and before it sends
// one to the game.
#pragma once

#include <string>

#include "launcher/config.h"

namespace bof3x {

// Why the game cannot draw with `api` here, as a sentence a player reads, or
// empty when it can. Direct3D 11 on Windows is always empty: it is
// Microsoft's, and the launcher does not ask about it. Direct3D 11 off
// Windows is DXVK-native's, and DXVK itself is asked (gpu_probe.cpp, AskDxvk):
// its two libraries beside this launcher, loaded for the question and
// unloaded after it, and D3D11CreateDevice as the game calls it - DXVK refuses
// a device that SDL takes (Vulkan's depthClamp: the Raspberry Pi 4) and a
// software one beside a hardware one, so SDL's answer is not DXVK's. For the
// two others, in this order:
// the system (Direct3D 12 is Windows'), the build (SDL has no such driver),
// then SDL's own answer, SDL_GPUSupportsShaderFormats for the shader form the
// game has for that driver - the same first step the game's device takes
// (SDL_gpu.c, SDL_GPUSelectBackend: the driver's PrepareDriver). SDL's video
// is brought up for the question when it is not up, and put down again. Each
// answer is asked once in a process and kept.
std::string GpuApiWhyNot(Api api);

// How long the answer for `api` took, in milliseconds; -1 when neither SDL
// nor DXVK was asked (Direct3D 11 on Windows, the system's or the build's
// answer, or not asked yet).
double GpuApiAskedMs(Api api);

}  // namespace bof3x
