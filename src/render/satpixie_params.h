// The SatPixie look's parameters (DIV-0043, satpixie.h): the block its
// shaders read, the same 80 bytes for either GPU half (satpixie.cpp's HLSL
// cbuffer, render_sdlgpu.cpp's GLSL uniform block), and the knobs read from
// BOF3X_SATPIXIE. No GPU API is named here.
#pragma once

#include "render/render_shim.h"

namespace render {

// The preset's names and defaults (satpixie.cpp says where two differ). The
// first four and frame_count are set by the GPU half for each picture, not by
// a knob.
struct SatpixieParams {
    float source_w, source_h, output_w, output_h;
    float frame_count, acc_modulate, blur_x, blur_y;
    float natural_vision, gamma, ghosting_on, chroma_on;
    float chroma_strength, vignette_on, vignette_aspect, wiggle_toggle;
    float scanroll, overscan_crop, shadow_mask, pad0;
};
static_assert(sizeof(SatpixieParams) == 80, "the look's constant block is 80 bytes in both shader languages");

// The one block, with BOF3X_SATPIXIE's knobs read into it at the first call
// ("acc_modulate=0.5,chroma_on=0" - unknown names, bad numbers and values
// outside the preset's range are Fatal).
SatpixieParams& SatpixieKnobs();

// The look's HLSL as this program holds it (satpixie.cpp): the SDL GPU
// backend's Direct3D 12 shaders are made from the same text.
const char* SatpixieHlsl();

// The look's line in the log, with the textures' size.
void SatpixieLogLook(U target_w, U target_h);

}  // namespace render
