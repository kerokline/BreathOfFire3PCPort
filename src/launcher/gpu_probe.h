// Which graphics API this computer can start (docs/sdl-gpu-s4-s5-round.md
// 2.1): the launcher asks the SDL it is linked with - the SDL the game is
// linked with - before it offers Direct3D 12 or Vulkan and before it sends
// one to the game.
#pragma once

#include <string>

#include "launcher/config.h"

namespace bof3x {

// Why the game cannot draw with `api` here, as a sentence a player reads, or
// empty when it can. Direct3D 11 is always empty: it is the game's default
// and the launcher does not ask about it. For the two others, in this order:
// the system (Direct3D 12 is Windows'), the build (SDL has no such driver),
// then SDL's own answer, SDL_GPUSupportsShaderFormats for the shader form the
// game has for that driver - the same first step the game's device takes
// (SDL_gpu.c, SDL_GPUSelectBackend: the driver's PrepareDriver). SDL's video
// is brought up for the question when it is not up, and put down again. Each
// answer is asked once in a process and kept.
std::string GpuApiWhyNot(Api api);

// How long the answer for `api` took, in milliseconds; -1 when SDL was not
// asked (Direct3D 11, the system's or the build's answer, or not asked yet).
double GpuApiAskedMs(Api api);

}  // namespace bof3x
