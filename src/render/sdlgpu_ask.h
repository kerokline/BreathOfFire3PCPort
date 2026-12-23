#pragma once
// What the SDL GPU backend declines when it asks for a device: one list, for
// the game (render_sdlgpu.cpp, CreateDeviceWith) and for the launcher's
// question (launcher/gpu_probe.cpp), so that the launcher does not refuse a
// device the game takes. The probes under android/native and
// tools/platform_probe carry their own copy.
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_properties.h>

namespace render::sdlgpu {

// SDL's Vulkan driver asks every device for these four features unless the
// caller declines each, and passes over a device without one of them
// (SDL_gpu_vulkan.c, VULKAN_INTERNAL_IsDeviceSuitable), saying only that
// vulkan is "unsupported". The game uses none:
//   depth clamping       MakePipeline draws with depth clip on. The Raspberry
//                        Pi 4's V3D has no depthClamp.
//   clip distance        no shader writes gl_ClipDistance (the SPIR-V declares
//                        no ClipDistance capability). Arm's Mali-G57 has no
//                        shaderClipDistance (issue 407; docs/android-round.md
//                        section 16).
//   indirect draw's      no indirect draw is made.
//     first instance
//   anisotropy           no sampler enables it.
// A use of one of them takes its row out of here first.
inline void DeclineUnusedGpuFeatures(SDL_PropertiesID props) {
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);
}

}  // namespace render::sdlgpu
