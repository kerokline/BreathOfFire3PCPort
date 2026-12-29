// SDL3 GPU execution of the recorded frame (render_sdlgpu.h,
// docs/sdl-gpu-round.md; IDEAS I63). The same frame render_d3d11.cpp runs,
// through the same rules (render_common.h), on the API SDL carries to Vulkan,
// Direct3D 12 and Metal. Built where BOF3X_SDLGPU is 1 (render_backend.h:
// Linux, on Vulkan; Windows from stage S3); elsewhere this file compiles to
// nothing.
//
// The window is SDL's own (Options::sdl_window, game_window::SdlWindow): the
// backend asks SDL for its size and claims it for the device, and does not
// read Options::hwnd. The driver is SDL's choice of those this build has
// shaders for, or the one BOF3X_SDLGPU_DRIVER names (MakeDevice); a shader's
// bytes are a row of a table for each format (kShaders).
//
// What differs from render_d3d11.cpp, each for a reason of the API:
//
// - A draw is a pipeline object, made once for each (topology, blend) pair a
//   frame asks for and kept.
// - A texture's pixels and a copy of the target go to the GPU in a copy pass,
//   which cannot run inside a render pass: a write after the frame's first
//   draw ends the pass and a new one loads the target. Commands run in the
//   order they were recorded, so a texture rewritten between two draws still
//   holds the first pixels for the first draw.
// - SDL's blend factors have no second-source factor (SDL_gpu.h,
//   SDL_GPUBlendFactor), which DIV-0160's draw by texel uses under Direct3D
//   11. Where the draw's blend is SRCALPHA / INVSRCALPHA it is still one
//   draw in that blend state: a texel the draw does not blend writes the
//   cover as alpha. For any other pair it is two draws of the same triangles:
//   the bit-15 texels under the draw's own blend, then, in a new pass (Draw
//   says why), the other texels under SRC_ALPHA / ONE_MINUS_SRC_ALPHA with
//   the cover as alpha. A pixel is written by one of the two, by the same
//   arithmetic the one dual-source draw does. Triangles that lie over each
//   other must keep their order, so the pair is drawn for each run of
//   triangles of which no two overlap (Overlap below).
//   One difference, in a channel nothing reads: the target's alpha where a
//   draw by texel wrote an unblended texel is the cover, not the colour's
//   alpha.
// - A slot the shader declares always holds a texture: a 1 x 1 stand-in where
//   Direct3D 11 binds none, and flag 256 says whether the bit-15 plane is
//   bound (render_d3d11.cpp asks the texture's size).
// - The SatPixie look (DIV-0043) is satpixie.cpp's four passes with the same
//   parameter block (satpixie_params.h), its shaders in GLSL here.
// - Not built, and said so at start-up: BOF3X_PIXEL_OFFSET.
#include "render/render_sdlgpu.h"

#if BOF3X_SDLGPU

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "hook/log.h"
#include "os/env.h"
#include "render/sdlgpu_ask.h"
#include "os/own_stack.h"
#include "render/fb_grab.h"
#include "render/live_look.h"
#include "render/render_common.h"
#include "render/render_window.h"
#include "render/satpixie_params.h"
#include "render/sdlgpu_surface.h"
#include "render/shaders_spirv.h"
#ifdef _WIN32
#include "render/render_d3d11.h"
#include "render/shaders_d3d12.h"
#endif
#if defined(__APPLE__)
#include "render/shaders_msl.h"
#endif

namespace render::sdlgpu {
namespace {

// --- shaders (GLSL 4.50; SPIR-V in shaders_spirv.h, tools/compile_shaders_spirv.py) -------
//
// The texts follow render_d3d11.cpp's kSceneShader and kPresentShader line for
// line; a change to one is a change to the other. SDL's binding rule for
// SPIR-V (SDL_gpu.h, SDL_CreateGPUShader): a vertex shader's uniforms are set
// 1, a fragment shader's textures set 2 and its uniforms set 3.

const char kSceneVertex[] = R"(#version 450
layout(set = 1, binding = 0) uniform FrameConstants { vec2 target_size; vec2 view_pad; };
layout(location = 0) in vec4 in_pos;        // sx, sy, sz, rhw
layout(location = 1) in vec4 in_diffuse;    // the D3DCOLOR's bytes in memory order: B, G, R, A
layout(location = 2) in vec4 in_specular;
layout(location = 3) in vec2 in_uv;
layout(location = 0) out vec4 v_diffuse;
layout(location = 1) out vec4 v_specular;
layout(location = 2) out vec2 v_uv;
// The position is computed by the operations DXVK makes of Direct3D 11's
// vertex shader, in their order (its SPIR-V dumped and read, 2026-11-28): the
// two sums, the division, an fma for each of FXC's two mads, the position
// invariant and nothing marked precise. A corner one unit in the last place
// away is, on a few edges, a different pixel: written as plain `* 2.0 - 1.0`
// with `precise`, three pixels of one shot of textureglitch_ab moved on the
// Radeon, and with `precise` and fma a block of 23.
invariant gl_Position;
void main() {
    float w = in_pos.w > 0.0 ? 1.0 / in_pos.w : 1.0;
    float tx = (in_pos.x + view_pad.x + 0.5) / target_size.x;
    float ty = (in_pos.y + 0.5) / target_size.y;
    vec2 ndc = vec2(fma(tx, 2.0, -1.0), fma(-ty, 2.0, 1.0));
    gl_Position = vec4(ndc * w, clamp(in_pos.z, 0.0, 1.0) * w, w);
    v_diffuse = in_diffuse.bgra;
    v_specular = in_specular.bgra;
    v_uv = in_uv;
}
)";

// flags: 1 textured, 2 colour-key discard, 4 alpha modulate, 8 specular, 16
// alpha test, 32 and 128 the page's grabs (DIV-0125), 64 BOF3X_STPVIEW, as
// render_d3d11.cpp's; 256 the bit-15 plane is bound; 512 and 1024 the two
// draws of the draw by texel (DIV-0160): 512 keeps the texels the draw
// blends, 1024 keeps the others and writes the cover as alpha; 2048 the draw
// by texel in one draw where the draw's blend is SRCALPHA / INVSRCALPHA: a
// texel the draw does not blend writes the cover as alpha, and the one blend
// state serves both; 4096 the draw by texel in one draw under ONE /
// SRC_ALPHA (BOF3X_SDLGPU_TEXEL=single): the colour times the pixel's source
// factor, and its destination factor as alpha - render_d3d11.cpp's PSStp with
// the source factor applied here and not by the blend. `factors` is the
// draw's D3DBLEND pair, source in the low byte, destination above it.
const char kSceneFragment[] = R"(#version 450
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 2, binding = 1) uniform sampler2D grab;
layout(set = 2, binding = 2) uniform sampler2D stp_plane;
layout(set = 2, binding = 3) uniform sampler2D grab_b;
layout(set = 3, binding = 0) uniform DrawConstants {
    uint flags; uint alpha_ref; uint alpha_func; uint factors;
    vec4 grab0; vec4 grab1; vec4 grab2; vec4 grab3;
};
layout(location = 0) in vec4 v_diffuse;
layout(location = 1) in vec4 v_specular;
layout(location = 2) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
// HLSL's fmod as FXC compiles it (DXVK's SPIR-V of the compiled shader, read
// 2026-11-28): the quotient's fraction, with the quotient's sign, times y -
// not x - y * trunc(x / y), which is exact where this one rounds.
vec2 Fmod(vec2 x, vec2 y) {
    vec2 q = x / y;
    vec2 f = fract(abs(q));
    return mix(-f, f, greaterThanEqual(q, -q)) * y;
}
// render_d3d11.cpp's SourceFactor, and its DestFactor for the factors that
// are one number (flag 4096 is set for no other).
float SourceFactor(uint e, vec4 s) {
    if (e == 1u) return 0.0;
    if (e == 5u) return s.a;
    if (e == 6u) return 1.0 - s.a;
    return 1.0;
}
float DestFactor(uint e, vec4 s) {
    if (e == 1u) return 0.0;
    if (e == 5u) return s.a;
    if (e == 6u) return 1.0 - s.a;
    return 1.0;
}
void main() {
    vec4 c = v_diffuse;
    bool blended = true;
    float cover = 1.0;
    if ((flags & 1u) != 0u) {
        vec4 t = texture(tex, v_uv);
        bool grabbed = false;
        if ((flags & 32u) != 0u) {
            vec2 cell = Fmod(v_uv * 256.0, grab0.zw) + grab0.xy;
            if (all(greaterThanEqual(cell, vec2(-0.5))) && all(lessThan(cell, grab1.xy + 0.5))) {
                vec4 g = textureLod(grab, cell / grab1.xy, 0.0);
                t = vec4(g.rgb, any(greaterThan(g.rgb, vec3(0.0))) ? 1.0 : 0.0);
                grabbed = true;
            }
        }
        if ((flags & 128u) != 0u && !grabbed) {
            vec2 cell = Fmod(v_uv * 256.0, grab0.zw) + grab2.xy;
            if (all(greaterThanEqual(cell, vec2(-0.5))) && all(lessThan(cell, grab3.xy + 0.5))) {
                vec4 g = textureLod(grab_b, cell / grab3.xy, 0.0);
                t = vec4(g.rgb, any(greaterThan(g.rgb, vec3(0.0))) ? 1.0 : 0.0);
            }
        }
        if ((flags & 2u) != 0u && t.a < 0.5) discard;
        c.rgb *= t.rgb;
        if ((flags & 4u) != 0u) {
            c.a *= t.a;
            cover = t.a;
        }
        if ((flags & 256u) != 0u) {
            ivec2 size = textureSize(stp_plane, 0);
            ivec2 p = min(ivec2(clamp(v_uv, 0.0, 1.0) * vec2(size)), size - 1);
            bool stp = texelFetch(stp_plane, p, 0).r > 0.5;
            blended = stp || texelFetch(tex, p, 0).a < 0.5;
            if ((flags & 64u) != 0u && stp) c.rgb = vec3(1.0, 0.0, 1.0);
        }
    }
    if ((flags & 8u) != 0u) c.rgb += v_specular.rgb;
    if ((flags & 16u) != 0u) {
        uint a = uint(roundEven(clamp(c.a, 0.0, 1.0) * 255.0));
        bool keep = true;
        if (alpha_func == 1u) keep = false;
        else if (alpha_func == 2u) keep = a < alpha_ref;
        else if (alpha_func == 3u) keep = a == alpha_ref;
        else if (alpha_func == 4u) keep = a <= alpha_ref;
        else if (alpha_func == 5u) keep = a > alpha_ref;
        else if (alpha_func == 6u) keep = a != alpha_ref;
        else if (alpha_func == 7u) keep = a >= alpha_ref;
        if (!keep) discard;
    }
    if ((flags & 512u) != 0u && !blended) discard;
    if ((flags & 1024u) != 0u) {
        if (blended) discard;
        c.a = clamp(cover, 0.0, 1.0);
    }
    if ((flags & 2048u) != 0u && !blended) c.a = clamp(cover, 0.0, 1.0);
    if ((flags & 4096u) != 0u) {
        vec4 s = clamp(c, 0.0, 1.0);
        float k = clamp(cover, 0.0, 1.0);
        c = blended ? vec4(s.rgb * SourceFactor(factors & 255u, s), DestFactor(factors >> 8, s))
                    : vec4(s.rgb * k, 1.0 - k);
    }
    o_color = c;
}
)";

const char kPresentVertex[] = R"(#version 450
layout(location = 0) out vec2 v_uv;
void main() {
    vec2 uv = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1));
    gl_Position = vec4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    v_uv = uv;
}
)";

const char kPresentFragment[] = R"(#version 450
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
void main() { o_color = vec4(texture(tex, v_uv).rgb, 1.0); }
)";

// The SatPixie look (DIV-0043): satpixie.cpp's four pixel shaders in GLSL,
// line for line; its vertex shader is kPresentVertex. The block is
// satpixie_params.h's.
const char kSatpixieAccumulate[] = R"(#version 450
layout(set = 2, binding = 0) uniform sampler2D tex0;   // the previous picture's horizontal blur
layout(set = 2, binding = 1) uniform sampler2D tex1;   // the source
layout(set = 3, binding = 0) uniform Params {
    vec2 source_size; vec2 output_size;
    float frame_count; float acc_modulate; float blur_x; float blur_y;
    float natural_vision; float gamma; float ghosting_on; float chroma_on;
    float chroma_strength; float vignette_on; float vignette_aspect; float wiggle_toggle;
    float scanroll; float overscan_crop; float shadow_mask; float pad0;
};
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
void main() {
    vec4 a = texture(tex0, v_uv) * acc_modulate;
    vec4 b = texture(tex1, v_uv);
    o_color = max(a, b * 0.96);
}
)";

const char kSatpixieBlurHoriz[] = R"(#version 450
layout(set = 2, binding = 0) uniform sampler2D tex0;
layout(set = 3, binding = 0) uniform Params {
    vec2 source_size; vec2 output_size;
    float frame_count; float acc_modulate; float blur_x; float blur_y;
    float natural_vision; float gamma; float ghosting_on; float chroma_on;
    float chroma_strength; float vignette_on; float vignette_aspect; float wiggle_toggle;
    float scanroll; float overscan_crop; float shadow_mask; float pad0;
};
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
vec4 Blur9(vec2 uv, vec2 blur) {
    vec4 sum = texture(tex0, uv) * 0.2270270270;
    sum += texture(tex0, uv - 4.0 * blur) * 0.0162162162;
    sum += texture(tex0, uv - 3.0 * blur) * 0.0540540541;
    sum += texture(tex0, uv - 2.0 * blur) * 0.1216216216;
    sum += texture(tex0, uv - 1.0 * blur) * 0.1945945946;
    sum += texture(tex0, uv + 1.0 * blur) * 0.1945945946;
    sum += texture(tex0, uv + 2.0 * blur) * 0.1216216216;
    sum += texture(tex0, uv + 3.0 * blur) * 0.0540540541;
    sum += texture(tex0, uv + 4.0 * blur) * 0.0162162162;
    return sum;
}
void main() { o_color = Blur9(v_uv, vec2(blur_x, 0.0) / source_size); }
)";

const char kSatpixieBlurVert[] = R"(#version 450
layout(set = 2, binding = 0) uniform sampler2D tex0;
layout(set = 3, binding = 0) uniform Params {
    vec2 source_size; vec2 output_size;
    float frame_count; float acc_modulate; float blur_x; float blur_y;
    float natural_vision; float gamma; float ghosting_on; float chroma_on;
    float chroma_strength; float vignette_on; float vignette_aspect; float wiggle_toggle;
    float scanroll; float overscan_crop; float shadow_mask; float pad0;
};
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
vec4 Blur9(vec2 uv, vec2 blur) {
    vec4 sum = texture(tex0, uv) * 0.2270270270;
    sum += texture(tex0, uv - 4.0 * blur) * 0.0162162162;
    sum += texture(tex0, uv - 3.0 * blur) * 0.0540540541;
    sum += texture(tex0, uv - 2.0 * blur) * 0.1216216216;
    sum += texture(tex0, uv - 1.0 * blur) * 0.1945945946;
    sum += texture(tex0, uv + 1.0 * blur) * 0.1945945946;
    sum += texture(tex0, uv + 2.0 * blur) * 0.1216216216;
    sum += texture(tex0, uv + 3.0 * blur) * 0.0540540541;
    sum += texture(tex0, uv + 4.0 * blur) * 0.0162162162;
    return sum;
}
void main() { o_color = Blur9(v_uv, vec2(0.0, blur_y) / source_size); }
)";

const char kSatpixiePicture[] = R"(#version 450
layout(set = 2, binding = 0) uniform sampler2D tex0;   // the second blur: the preset's main colour source
layout(set = 3, binding = 0) uniform Params {
    vec2 source_size; vec2 output_size;
    float frame_count; float acc_modulate; float blur_x; float blur_y;
    float natural_vision; float gamma; float ghosting_on; float chroma_on;
    float chroma_strength; float vignette_on; float vignette_aspect; float wiggle_toggle;
    float scanroll; float overscan_crop; float shadow_mask; float pad0;
};
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
// HLSL's fmod as FXC compiles it for a constant y (DXVK's SPIR-V of the
// compiled shader, read 2026-11-28): x times the reciprocal, that product's
// fraction with its sign, times y. It is not exact: for 934 of the first
// 2,000 picture times, fmod(frame_count, 640.0) is not the whole number
// (361.00003 for 361; 5.99998 for 646). The roll is made so that this does
// not show; the grain's hash takes another value, and with an exact
// remainder here the grain was another pattern than Direct3D 11's in those
// pictures (docs/sdl-gpu-round.md 5.4).
float Fmod(float x, float y) {
    float q = x * (1.0 / y);
    float f = fract(abs(q));
    return (q >= -q ? f : -f) * y;
}
vec3 tsample(vec2 tc) {
    if (overscan_crop > 0.5) tc = tc * vec2(1.025, 0.92) + vec2(-0.0125, 0.04);
    vec3 s = pow(abs(texture(tex0, vec2(tc.x, 1.0 - tc.y)).rgb), vec3(2.2));
    return s * 1.25;
}
vec3 filmic(vec3 c) {
    vec3 x = max(vec3(0.0), c - 0.004);
    return (x * (6.2 * x + 0.5)) / (x * (6.2 * x + 1.7) + 0.06);
}
float rand(vec2 co) { return fract(sin(dot(co, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
    vec2 resolution = output_size;
    float time = Fmod(frame_count, 849.0) * 36.0;
    vec2 uv = v_uv;
    uv.y = 1.0 - uv.y;
    vec2 scuv = uv;
    vec3 col;
    float x = wiggle_toggle * sin(0.1 * time + uv.y * 13.0) * sin(0.23 * time + uv.y * 19.0) *
              sin(0.3 + 0.11 * time + uv.y * 23.0) * 0.0012;
    float o = sin(uv.y * 1.5) / resolution.x;
    x += o * 0.25;
    time = Fmod(frame_count, 640.0);
    if (chroma_on > 0.5) {
        float strength = chroma_strength * 0.0015;
        col.r = tsample(vec2(x + scuv.x + strength, scuv.y + strength * 0.7)).x + 0.02;
        col.g = tsample(vec2(x + scuv.x, scuv.y)).y + 0.02;
        col.b = tsample(vec2(x + scuv.x - strength, scuv.y - strength * 0.7)).z + 0.02;
    } else {
        col = tsample(vec2(x + scuv.x, scuv.y)) + 0.02;
    }
    float lum = clamp(col.r * 0.299 + col.g * 0.587 + col.b * 0.114, 0.0, 1.0);
    lum = pow(1.0 - pow(lum, 2.0), 1.0);
    lum = (1.0 - lum) * 0.85 + 0.15;
    float ghs = 0.15;
    if (ghosting_on > 0.5) {
        float ghost_chroma = chroma_on > 0.5 ? chroma_strength * 0.001 : 0.0;
        vec3 r = tsample(vec2(x - 0.014 + ghost_chroma, -0.027 + ghost_chroma * 0.7) * 0.85 +
                         0.007 * vec2(0.35 * sin(1.0 / 7.0 + 15.0 * uv.y + 0.9 * time),
                                      0.35 * sin(2.0 / 7.0 + 10.0 * uv.y + 1.37 * time)) +
                         vec2(scuv.x + 0.001, scuv.y + 0.001)) * vec3(0.5, 0.25, 0.25);
        vec3 g = tsample(vec2(x - 0.019, -0.020) * 0.85 +
                         0.007 * vec2(0.35 * cos(1.0 / 9.0 + 15.0 * uv.y + 0.5 * time),
                                      0.35 * sin(2.0 / 9.0 + 10.0 * uv.y + 1.50 * time)) +
                         vec2(scuv.x + 0.000, scuv.y - 0.002)) * vec3(0.25, 0.5, 0.25);
        vec3 b = tsample(vec2(x - 0.017 - ghost_chroma, -0.003 - ghost_chroma * 0.7) * 0.85 +
                         0.007 * vec2(0.35 * sin(2.0 / 3.0 + 15.0 * uv.y + 0.7 * time),
                                      0.35 * cos(2.0 / 3.0 + 10.0 * uv.y + 1.63 * time)) +
                         vec2(scuv.x - 0.002, scuv.y + 0.000)) * vec3(0.25, 0.25, 0.5);
        col += (ghs * (1.0 - 0.299)) * pow(clamp(3.0 * r, 0.0, 1.0), vec3(2.0)) * lum;
        col += (ghs * (1.0 - 0.587)) * pow(clamp(3.0 * g, 0.0, 1.0), vec3(2.0)) * lum;
        col += (ghs * (1.0 - 0.114)) * pow(clamp(3.0 * b, 0.0, 1.0), vec3(2.0)) * lum;
    }
    if (natural_vision > 0.5) col = pow(col, vec3(gamma / 2.2));
    else col *= vec3(0.95, 1.05, 0.95);
    col = clamp(col * 1.3 + 0.75 * col * col + 1.25 * col * col * col * col * col, 0.0, 10.0);
    if (vignette_on > 0.5) {
        float vignette = 1.0;
        vec2 vuv = scuv;
        if (vignette_aspect > 0.5) {
            float aspect = resolution.x / resolution.y;
            float targetAspect = 4.0 / 2.99;
            float scale = aspect / targetAspect;
            float border = (1.0 - (1.0 / scale)) * 0.5;
            if (vuv.x > border && vuv.x < (1.0 - border)) {
                float vx = (vuv.x - border) / (1.0 - 2.0 * border);
                float vy = vuv.y;
                float vig = 16.0 * vx * vy * (1.0 - vx) * (1.0 - vy);
                vignette = 1.3 * pow(0.1 + vig, 0.5);
            }
        } else {
            float vig = 16.0 * vuv.x * vuv.y * (1.0 - vuv.x) * (1.0 - vuv.y);
            vignette = 1.3 * pow(0.1 + vig, 0.5);
        }
        col *= vignette;
    }
    // The roll: satpixie.cpp says why a picture half a frame on takes half of
    // the preset's shortfall of a turn and not half of 6 radians.
    float whole = floor(time);
    float roll = 6.0 * (whole * scanroll) + (6.0 - 6.28318530718) * ((time - whole) * scanroll);
    time *= scanroll;
    float scans = clamp(0.35 + 0.18 * sin(roll - scuv.y * resolution.y * 1.5), 0.0, 1.0);
    float s = pow(scans, 0.9);
    col = col * s;
    if (shadow_mask > 0.5) {
        float maskU = v_uv.x;
        float warpedPx = maskU * resolution.x;
        float stripeWidth = 3.0;
        float idx = warpedPx / stripeWidth;
        float center = fract(idx) - 0.5;
        float aa = fwidth(idx);
        float maskLine = clamp(1.0 - abs(center) / aa, 0.0, 1.0);
        if (shadow_mask < 1.5) {
            col *= mix(1.1, 0.8, maskLine);
        } else {
            float stripePhase = fract(idx);
            vec3 phaseOffsets = vec3(0.0, 1.0 / 3.0, 2.0 / 3.0);
            vec3 rawDistance = abs(stripePhase - phaseOffsets);
            vec3 circDistance = min(rawDistance, 1.0 - rawDistance);
            vec3 maskLineRGB = clamp(1.0 - circDistance / aa, 0.0, 1.0);
            col *= mix(vec3(0.75), vec3(1.5), maskLineRGB);
        }
    }
    col = filmic(col);
    vec2 seed = scuv * resolution;
    col -= 0.015 * pow(vec3(rand(seed + time), rand(seed + time * 2.0), rand(seed + time * 3.0)), vec3(1.5));
    col *= (1.0 - 0.004 * (sin(50.0 * time + uv.y * 2.0) * 0.5 + 0.5));
    o_color = vec4(col, 1.0);
}
)";

// kSceneFragment's DrawConstants (std140: four words, then four vec4).
struct DrawConstants {
    U flags, ref, func, factors;
    float grab0[4], grab1[4], grab2[4], grab3[4];
};
static_assert(sizeof(DrawConstants) == 80, "kSceneFragment's DrawConstants is 80 bytes under std140");

constexpr SDL_GPUTextureFormat kFormat = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;   // the target's and every texture's

// --- state ---------------------------------------------------------------------------

Options g_opt;
SDL_GPUDevice* g_device;
SDL_Window* g_window;                // the window the device has claimed
SDL_GPUShaderFormat g_shader_format; // the one format of kShaders' rows that the device takes
SDL_GPUTextureFormat g_swap_format;  // the swap chain's, for the present's pipeline
#if defined(__ANDROID__)
::render::android_surface::State g_surface;   // the claim renewed after a pause (sdlgpu_surface.h)
#endif

SDL_GPUTexture* g_target;
U g_target_w, g_target_h;
U g_pad_x;   // target pixels each side of the game's view (DIV-0041): every vertex x moves by it
U g_scale;   // the target's k
U g_pending_scale;   // DIV-0042: a k asked for by RequestScale, applied after the next present; 0 none
void (*g_rescale_hook)(U);
U g_pending_pad = ~0u;   // DIV-0041: a pad_x asked for by RequestPad, applied with the scale; ~0 none

SDL_GPUShader* g_scene_vs;
SDL_GPUShader* g_scene_fs;
SDL_GPUShader* g_present_vs;
SDL_GPUShader* g_present_fs;
SDL_GPUGraphicsPipeline* g_present_pipe;
SDL_GPUGraphicsPipeline* g_overlay_pipe;   // the present's shaders, mixed by the blend constants (the overlay)
SDL_GPUBuffer* g_vertices;
U g_vertex_capacity;
SDL_GPUSampler* g_sampler_point;            // wrap, as the game's textures are addressed
SDL_GPUSampler* g_sampler_linear;
SDL_GPUSampler* g_sampler_present_point;    // clamp: the present, the grabs, the movies
SDL_GPUSampler* g_sampler_present_linear;
SDL_GPUTexture* g_none;        // 1 x 1, for a slot Direct3D 11 leaves unbound
SDL_GPUTexture* g_none_r8;
bool g_stp_view;               // BOF3X_STPVIEW, diagnostic: draw bit-15 texels magenta
Look g_look = Look::kClean;
double g_picture_time;         // as render_d3d11.cpp's: the looks' clock, in game frames
bool g_last_in_between;

// The SatPixie look (DIV-0043), as satpixie.cpp holds it: the picture
// accumulated, this picture's and the last picture's horizontal blur (the
// accumulate pass feeds on the last), the second blur; a pipeline a pass.
enum { kSatAccum, kSatBlur1A, kSatBlur1B, kSatBlur2, kSatTextures };
SDL_GPUTexture* g_sat_tex[kSatTextures];
SDL_GPUGraphicsPipeline* g_sat_accumulate;
SDL_GPUGraphicsPipeline* g_sat_blur_h;
SDL_GPUGraphicsPipeline* g_sat_blur_v;
SDL_GPUGraphicsPipeline* g_sat_picture;
unsigned g_sat_flip;   // which of the two horizontal blurs is this picture's
U g_sat_w, g_sat_h;

// A scene pipeline: one for each topology and blend a frame has asked for.
// `mode` 0 no blend; 1 the D3DBLEND pair src / dst; 2 the draw by texel's
// second draw (SRC_ALPHA / ONE_MINUS_SRC_ALPHA); 3 the draw by texel in one
// draw (ONE / SRC_ALPHA).
struct PipeEntry {
    U topology, mode, src, dst;
    SDL_GPUGraphicsPipeline* pipe;
};
PipeEntry g_pipes[64];
U g_n_pipes;

struct GpuTexture {
    SDL_GPUTexture* texture;
    U width, height;
    SDL_GPUTexture* stp;   // DIV-0160: the bit-15 plane, R8; made on the first upload that carries one
};

GpuTexture g_gpu_pool[kMaxSurfaces];
U g_gpu_free[kMaxSurfaces];
U g_gpu_free_top;
U g_gpu_next;

GpuTexture* AllocGpu() {
  GpuTexture* g = nullptr;
  if (g_gpu_free_top > 0) g = &g_gpu_pool[g_gpu_free[--g_gpu_free_top]];
  else if (g_gpu_next < kMaxSurfaces) g = &g_gpu_pool[g_gpu_next++];
  else bof3::Fatal("render (SDL GPU): more than %u GPU textures", kMaxSurfaces);
  *g = {};
  return g;
}

void ReturnGpu(GpuTexture* g) {
  *g = {};
  g_gpu_free[g_gpu_free_top++] = static_cast<U>(g - g_gpu_pool);
}

// DIV-0125 (fb_grab.h): a frame-buffer grab's texture, at the scale it was
// grabbed. Kept across frames, as render_d3d11.cpp's.
struct GrabSlot {
    SDL_GPUTexture* texture;
    U width, height;
};
GrabSlot g_grab_slots[fb_grab::kSlots];

std::uint32_t g_main_thread;

// The frame being run: one command buffer from its first upload to the
// present, at most one pass open in it.
SDL_GPUCommandBuffer* g_cmd;
SDL_GPURenderPass* g_pass;          // the scene's, on the target; null between passes
SDL_GPUGraphicsPipeline* g_bound;   // the pipeline bound in g_pass
bool g_clear_pending;               // the next scene pass clears the target to g_clear
SDL_FColor g_clear;

// Upload memory for the frame: one transfer buffer starting at kUploadBytes
// that grows monotonically up to kUploadCapBytes on overflow; transient buffers
// are only used past the cap.
constexpr U kUploadBytes = 8 * 1024 * 1024;
constexpr U kUploadCapBytes = 64 * 1024 * 1024;
SDL_GPUTransferBuffer* g_upload;      // kept, grows monotonically up to kUploadCapBytes
U g_upload_cap;                       // allocated byte size of g_upload
SDL_GPUTransferBuffer* g_upload_now;  // the one being filled: g_upload or a transient overflow buffer
U g_upload_size, g_upload_used;
bool g_upload_fresh;                    // g_upload has not been mapped in this frame yet

// Counts for one line every 600 presents under BOF3X_SDLGPU_STATS.
// BOF3X_SHOT_PICTURE, diagnostic: SaveFrame writes the picture as the window
// shows it - the present's scaling and the look included - and not the
// target. Each present draws its last pass once more into g_shown, a texture
// of the client's size (a swap chain's texture is not read back).
bool g_shot_picture;
SDL_GPUTexture* g_shown;
U g_shown_w, g_shown_h;

bool g_texel_single;   // BOF3X_SDLGPU_TEXEL=single (Draw)
bool g_stats;
U g_stat_frames, g_stat_passes, g_stat_draws, g_stat_uploads, g_stat_texel_single, g_stat_texel_runs, g_stat_texel_triangles;
U g_stat_texel_thin;        // of the runs, those that are one line or one point (Draw: each is a run of its own)
bool g_texel_thin_said;     // the first of them is logged, with or without the counts
bool g_shown_stale;         // BOF3X_SHOT_PICTURE: a present since g_shown was drawn showed nothing
bool g_shown_stale_said;

// --- helpers -------------------------------------------------------------------------

[[noreturn]] void Fail(const char* what) { bof3::Fatal("render (SDL GPU): %s failed: %s", what, SDL_GetError()); }

template <class T> T* Made(T* object, const char* what) {
    if (!object) Fail(what);
    return object;
}

// --- the shaders' bytes, by format --------------------------------------------------------
//
// One row for each format this build has a shader's bytes in. A driver of
// SDL's takes some formats (SDL_GetGPUShaderFormats): Vulkan SPIR-V, Direct3D
// 12 DXBC of shader model 5.1 (what FXC writes) or DXIL, Metal MSL text or a
// metallib. The device is asked
// for with the formats that every shader has a row in, and each shader is
// then made from its row in the first of them that the device takes. So a
// driver's shaders are bytes added here - a generated header and a row - and
// no code. `source` and `sha256`, where a row has them, are the text this
// program holds and the hash the bytes were made from: a row whose text was
// edited without its tool being run again stops the start.

struct ShaderCode {
    SDL_GPUShaderFormat format;   // 0: no row
    const unsigned char* code;
    std::size_t size;
    const char* entry;
    const char* (*source)();   // the text this program holds, or null
    const char* sha256;
    const char* tool;          // what writes the bytes from the text
};

// Two rows in every build: SPIR-V, and DXBC on Windows or MSL on a Mac (the
// other builds leave the second row empty).
constexpr int kShaderRows = 2;

struct ShaderEntry {
    const char* name;
    SDL_GPUShaderStage stage;
    U samplers, uniforms;
    ShaderCode rows[kShaderRows];
};

enum ShaderId { kShSceneVertex, kShSceneFragment, kShPresentVertex, kShPresentFragment, kShSatAccumulate, kShSatBlurHoriz,
                kShSatBlurVert, kShSatPicture, kShaderCount };

// SPIR-V: shaders_spirv.h, made from the GLSL above by tools/compile_shaders_spirv.py.
#define BOF3X_SPIRV(Name) \
    { SDL_GPU_SHADERFORMAT_SPIRV, bof3::shaders_spirv::k##Name, sizeof bof3::shaders_spirv::k##Name, "main", \
      [] { return static_cast<const char*>(k##Name); }, bof3::shaders_spirv::k##Name##SourceSha256, \
      "tools/compile_shaders_spirv.py" }
// DXBC of shader model 5.1, for Direct3D 12 (Windows): shaders_d3d12.h, made
// by tools/compile_shaders.py from the HLSL of render_d3d11.cpp and
// satpixie.cpp with the macro SDLGPU (docs/sdl-gpu-round.md 6b.2). `Set` is
// the text (Scene, Present, SatPixie), `Entry` the function in it; the look's
// passes are drawn with the present's vertex shader, as under SPIR-V.
#ifdef _WIN32
const char* SceneHlslText() { return d3d11::SceneHlsl(); }
const char* PresentHlslText() { return d3d11::PresentHlsl(); }
const char* SatPixieHlslText() { return SatpixieHlsl(); }
#define BOF3X_DXBC(Set, Entry) \
    , { SDL_GPU_SHADERFORMAT_DXBC, bof3::shaders_d3d12::k##Set##Entry, sizeof bof3::shaders_d3d12::k##Set##Entry, #Entry, \
        Set##HlslText, bof3::shaders_d3d12::k##Set##SourceSha256, "tools/compile_shaders.py" }
#else
#define BOF3X_DXBC(Set, Entry)
#endif
// MSL, for SDL's Metal driver (a Mac): shaders_msl.h, made from the SPIR-V
// above (not from the GLSL) by tools/compile_shaders_msl.py with spirv-cross
// (docs/macos-round.md, wave M0, M0-g). The row is the plain form; the
// precise form and the pragma's are BOF3X_SDLGPU_MSL's (MslText). The entry
// is spirv-cross's main0, and the resources are SDL's MSL order by
// --msl-decoration-binding, as tools/platform_probe/gpu_probe.cpp made every
// shader and pipeline from them on the macos-15 runner's Metal device with no
// failure. The size leaves the raw string's closing zero out, as the probe
// did: SDL's driver makes the text from code_size bytes (SDL_gpu_metal.m,
// METAL_INTERNAL_CompileShader). The source's hash is the GLSL's, which
// shaders_msl.h copies from shaders_spirv.h; tools/compile_shaders_msl.py
// --check holds the text to the SPIR-V.
#if defined(__APPLE__)
#define BOF3X_MSL(Name) \
    , { SDL_GPU_SHADERFORMAT_MSL, reinterpret_cast<const unsigned char*>(bof3::shaders_msl::k##Name), \
        sizeof bof3::shaders_msl::k##Name - 1, "main0", [] { return static_cast<const char*>(k##Name); }, \
        bof3::shaders_msl::k##Name##SourceSha256, "tools/compile_shaders_msl.py" }
#else
#define BOF3X_MSL(Name)
#endif

const ShaderEntry kShaders[kShaderCount] = {
    {"scene vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, {BOF3X_SPIRV(SceneVertex) BOF3X_DXBC(Scene, VS) BOF3X_MSL(SceneVertex)}},
    {"scene fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 4, 1,
     {BOF3X_SPIRV(SceneFragment) BOF3X_DXBC(Scene, PSGpu) BOF3X_MSL(SceneFragment)}},
    {"present vertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0,
     {BOF3X_SPIRV(PresentVertex) BOF3X_DXBC(Present, VS) BOF3X_MSL(PresentVertex)}},
    {"present fragment", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0,
     {BOF3X_SPIRV(PresentFragment) BOF3X_DXBC(Present, PS) BOF3X_MSL(PresentFragment)}},
    {"SatPixie accumulate", SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1,
     {BOF3X_SPIRV(SatpixieAccumulate) BOF3X_DXBC(SatPixie, Accumulate) BOF3X_MSL(SatpixieAccumulate)}},
    {"SatPixie horizontal blur", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1,
     {BOF3X_SPIRV(SatpixieBlurHoriz) BOF3X_DXBC(SatPixie, BlurHoriz) BOF3X_MSL(SatpixieBlurHoriz)}},
    {"SatPixie vertical blur", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1,
     {BOF3X_SPIRV(SatpixieBlurVert) BOF3X_DXBC(SatPixie, BlurVert) BOF3X_MSL(SatpixieBlurVert)}},
    {"SatPixie picture", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1,
     {BOF3X_SPIRV(SatpixiePicture) BOF3X_DXBC(SatPixie, Picture) BOF3X_MSL(SatpixiePicture)}},
};

#if defined(__APPLE__)
// BOF3X_SDLGPU_MSL, a developer's switch (docs/macos-round.md, M1-r): the
// form of the Metal text each shader is made from, for wave M2 to set the
// three side by side on an Apple GPU against the Linux shots. SDL makes the
// Metal library with options:nil (SDL_gpu_metal.m, METAL_INTERNAL_CompileShader),
// so Metal's default math mode applies to the plain form.
//   plain    (unset or `plain`) the row above, k<Name>
//   precise  k<Name>Precise: spirv-cross's --msl-invariant-float-math, every
//            add, subtract and multiply an fma the compiler may not fuse
//   pragma   the plain text after the line `#pragma METAL fp math_mode(safe)`
// The runner's paravirtual device took all three (M0-g: 0 failures); only the
// look's blurs and picture differed between them there.
enum class MslForm { kPlain, kPrecise, kPragma };
MslForm g_msl_form = MslForm::kPlain;
bool g_msl_form_named = false;   // BOF3X_SDLGPU_MSL was set

#define BOF3X_MSL_PRECISE(Name) bof3::shaders_msl::k##Name##Precise
const char* const kMslPrecise[kShaderCount] = {
    BOF3X_MSL_PRECISE(SceneVertex),        BOF3X_MSL_PRECISE(SceneFragment),     BOF3X_MSL_PRECISE(PresentVertex),
    BOF3X_MSL_PRECISE(PresentFragment),    BOF3X_MSL_PRECISE(SatpixieAccumulate), BOF3X_MSL_PRECISE(SatpixieBlurHoriz),
    BOF3X_MSL_PRECISE(SatpixieBlurVert),   BOF3X_MSL_PRECISE(SatpixiePicture),
};
#undef BOF3X_MSL_PRECISE
constexpr char kMslPragma[] = "#pragma METAL fp math_mode(safe)\n";

const char* MslFormName(MslForm form) {
    return form == MslForm::kPrecise ? "precise" : form == MslForm::kPragma ? "pragma" : "plain";
}

// BOF3X_SDLGPU_MSL read: a word that is none of the three stops the start.
void ReadMslForm() {
    char text[16] = {};
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_SDLGPU_MSL", text, sizeof text);
    g_msl_form_named = n > 0;
    if (n == 0) return;
    if (n < sizeof text && std::strcmp(text, "plain") == 0) g_msl_form = MslForm::kPlain;
    else if (n < sizeof text && std::strcmp(text, "precise") == 0) g_msl_form = MslForm::kPrecise;
    else if (n < sizeof text && std::strcmp(text, "pragma") == 0) g_msl_form = MslForm::kPragma;
    else bof3::Fatal("render (SDL GPU): BOF3X_SDLGPU_MSL=%s is none of plain, precise and pragma", n < sizeof text ? text : "...");
}

// The Metal text of shader `id` in the form asked for, into `text`; the row's
// own bytes for the plain form.
void MslText(ShaderId id, const ShaderCode& row, std::string* text) {
    switch (g_msl_form) {
    case MslForm::kPlain: text->assign(reinterpret_cast<const char*>(row.code), row.size); break;
    case MslForm::kPrecise: text->assign(kMslPrecise[id]); break;
    case MslForm::kPragma:
        text->assign(kMslPragma);
        text->append(reinterpret_cast<const char*>(row.code), row.size);
        break;
    }
}
#endif

#undef BOF3X_SPIRV
#undef BOF3X_DXBC
#undef BOF3X_MSL

const char* ShaderFormatName(SDL_GPUShaderFormat format) {
    switch (format) {
        case SDL_GPU_SHADERFORMAT_SPIRV: return "SPIR-V";
        case SDL_GPU_SHADERFORMAT_DXBC: return "DXBC";
        case SDL_GPU_SHADERFORMAT_DXIL: return "DXIL";
        case SDL_GPU_SHADERFORMAT_MSL: return "MSL";
        case SDL_GPU_SHADERFORMAT_METALLIB: return "metallib";
        default: return "?";
    }
}

// The formats every shader has a row in: what the device is asked for with.
SDL_GPUShaderFormat ShaderFormatsBuilt() {
    SDL_GPUShaderFormat all = ~static_cast<SDL_GPUShaderFormat>(0);
    for (const ShaderEntry& e : kShaders) {
        SDL_GPUShaderFormat has = 0;
        for (const ShaderCode& c : e.rows) has |= c.format;
        all &= has;
    }
    return all;
}

// "SPIR-V, DXBC" for a set of formats, into `text`.
const char* ShaderFormatNames(SDL_GPUShaderFormat formats, char* text, std::size_t size) {
    std::string names;
    for (SDL_GPUShaderFormat bit = 1; bit != 0 && bit <= SDL_GPU_SHADERFORMAT_METALLIB; bit <<= 1)
        if (formats & bit) names += (names.empty() ? "" : ", ") + std::string(ShaderFormatName(bit));
    if (names.empty()) names = "none";
    std::snprintf(text, size, "%s", names.c_str());
    return text;
}

const ShaderCode& ShaderRow(ShaderId id) {
    for (const ShaderCode& c : kShaders[id].rows)
        if (c.format == g_shader_format) return c;
    bof3::Fatal("render (SDL GPU): the %s shader has no %s bytes in this build", kShaders[id].name, ShaderFormatName(g_shader_format));
}

SDL_GPUShader* MakeShader(ShaderId id) {
    const ShaderEntry& e = kShaders[id];
    const ShaderCode& c = ShaderRow(id);
    if (c.source) VerifyShaderSource(e.name, c.source(), c.sha256, c.tool);
    SDL_GPUShaderCreateInfo info = {};
    info.code_size = c.size;
    info.code = c.code;
    info.entrypoint = c.entry;
    info.format = c.format;
    info.stage = e.stage;
    info.num_samplers = e.samplers;
    info.num_uniform_buffers = e.uniforms;
#if defined(__APPLE__)
    std::string msl;   // the form's text, kept until SDL_CreateGPUShader returns (SDL's driver copies it)
    if (c.format == SDL_GPU_SHADERFORMAT_MSL) {
        MslText(id, c, &msl);
        info.code = reinterpret_cast<const Uint8*>(msl.data());
        info.code_size = msl.size();
    }
#endif
    SDL_GPUShader* shader = SDL_CreateGPUShader(g_device, &info);
#if defined(__APPLE__)
    if (!shader && c.format == SDL_GPU_SHADERFORMAT_MSL)
        bof3::Fatal("render (SDL GPU): SDL_CreateGPUShader (%s, MSL, the %s form) failed: %s. BOF3X_SDLGPU_MSL names "
                    "another form (plain, precise, pragma)",
                    e.name, MslFormName(g_msl_form), SDL_GetError());
#endif
    if (!shader) bof3::Fatal("render (SDL GPU): SDL_CreateGPUShader (%s, %s) failed: %s", e.name, ShaderFormatName(c.format), SDL_GetError());
    return shader;
}

// The SDL window a caller handed in. A null is the Win32 window path's
// (game_window::SdlWindow): it has an HWND and no SDL window until stage S3
// makes one for it (docs/sdl-gpu-round.md 6a).
SDL_Window* WindowHanded(SDL_Window* window, const char* who) {
    if (!window)
        bof3::Fatal("render (SDL GPU): %s handed no SDL window. The game's window is not SDL's here (BOF3X_OFF=WindowSdl, or a "
                    "window procedure that is Capcom's): this backend draws on an SDL window alone. Unset BOF3X_RENDER_API for "
                    "Direct3D 11", who);
    return window;
}

SDL_GPUSampler* MakeSampler(bool point, bool clamp) {
    SDL_GPUSamplerCreateInfo s = {};
    s.min_filter = s.mag_filter = point ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    s.mipmap_mode = point ? SDL_GPU_SAMPLERMIPMAPMODE_NEAREST : SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    s.address_mode_u = s.address_mode_v = s.address_mode_w =
        clamp ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    s.max_lod = 1000.0f;
    return Made(SDL_CreateGPUSampler(g_device, &s), "SDL_CreateGPUSampler");
}

SDL_GPUTexture* MakeTexture(U w, U h, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, U levels, const char* what) {
    SDL_GPUTextureCreateInfo d = {};
    d.type = SDL_GPU_TEXTURETYPE_2D;
    d.format = format;
    d.usage = usage;
    d.width = w;
    d.height = h;
    d.layer_count_or_depth = 1;
    d.num_levels = levels;
    d.sample_count = SDL_GPU_SAMPLECOUNT_1;
    CostTimer timer(Cost().create);
    ++Cost().made;
    return Made(SDL_CreateGPUTexture(g_device, &d), what);
}

void Release(SDL_GPUTexture*& t) {
    if (t) SDL_ReleaseGPUTexture(g_device, t);   // SDL keeps it until the commands that use it have run
    t = nullptr;
}

// D3DBLEND 1..11 as SDL's factor.
SDL_GPUBlendFactor Factor(U d3dblend) {
    switch (d3dblend) {
    case 1: return SDL_GPU_BLENDFACTOR_ZERO;
    case 2: return SDL_GPU_BLENDFACTOR_ONE;
    case 3: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case 4: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case 5: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case 6: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case 7: return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case 8: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    case 9: return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case 10: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case 11: return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
    }
    bof3::Fatal("render: blend factor %u", d3dblend);
}

SDL_GPUGraphicsPipeline* MakePipeline(SDL_GPUShader* vs, SDL_GPUShader* fs, bool scene, SDL_GPUPrimitiveType primitive,
                                      SDL_GPUTextureFormat format, const SDL_GPUColorTargetBlendState& blend) {
    const SDL_GPUVertexBufferDescription buffer = {0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    const SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, x)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, diffuse)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, specular)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, u)},
    };
    SDL_GPUColorTargetDescription target = {};
    target.format = format;
    target.blend_state = blend;
    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = vs;
    info.fragment_shader = fs;
    if (scene) {
        info.vertex_input_state.vertex_buffer_descriptions = &buffer;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = attributes;
        info.vertex_input_state.num_vertex_attributes = 4;
    }
    info.primitive_type = primitive;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    // Depth clip on, where Direct3D 11 has DepthClipEnable FALSE: the same
    // pixels, and no depth clamp to ask of the device (TryDevice). No pipeline
    // has a depth target, and every vertex shader here writes 0 <= z <= w with
    // w > 0 (kSceneVertex clamps z to 0..1 and scales it by w; kPresentVertex
    // writes z 0, w 1), so the clip against z cuts nothing a clamp would keep.
    // SDL's Vulkan driver makes clip off a depth clamp, which needs the device
    // feature depthClamp; the Raspberry Pi 4's V3D has none, and SDL passed
    // over it for llvmpipe (docs/arm64-linux-round.md).
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    return Made(SDL_CreateGPUGraphicsPipeline(g_device, &info), "SDL_CreateGPUGraphicsPipeline");
}

// The alpha channel as render_d3d11.cpp's BlendFor writes it: the source's.
SDL_GPUColorTargetBlendState Blend(SDL_GPUBlendFactor src, SDL_GPUBlendFactor dst) {
    SDL_GPUColorTargetBlendState b = {};
    b.enable_blend = true;
    b.src_color_blendfactor = src;
    b.dst_color_blendfactor = dst;
    b.color_blend_op = SDL_GPU_BLENDOP_ADD;
    b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    return b;
}

SDL_GPUGraphicsPipeline* ScenePipe(U topology, U mode, U src, U dst) {
    if (mode != 1) src = dst = 0;
    for (U i = 0; i < g_n_pipes; ++i) {
        const PipeEntry& e = g_pipes[i];
        if (e.topology == topology && e.mode == mode && e.src == src && e.dst == dst) return e.pipe;
    }
    if (g_n_pipes >= 64) bof3::Fatal("render: more than 64 scene pipelines");
    SDL_GPUColorTargetBlendState blend = {};
    if (mode == 1) blend = Blend(Factor(src), Factor(dst));
    if (mode == 2) blend = Blend(SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA);
    if (mode == 3) blend = Blend(SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_SRC_ALPHA);
    const SDL_GPUPrimitiveType primitive = topology == 0   ? SDL_GPU_PRIMITIVETYPE_TRIANGLELIST
                                           : topology == 1 ? SDL_GPU_PRIMITIVETYPE_LINELIST
                                                           : SDL_GPU_PRIMITIVETYPE_POINTLIST;
    SDL_GPUGraphicsPipeline* pipe = MakePipeline(g_scene_vs, g_scene_fs, true, primitive, kFormat, blend);
    g_pipes[g_n_pipes++] = {topology, mode, src, dst, pipe};
    bof3::Log("render: pipeline %u: topology %u, %s %u / %u", g_n_pipes, topology,
              mode == 0 ? "no blend" : mode == 1 ? "blend" : mode == 2 ? "the draw by texel's second draw" : "the draw by texel in one draw",
              src, dst);
    return pipe;
}

// --- the frame's passes -----------------------------------------------------------------

void BeginFrame() {
    if (g_cmd) bof3::Fatal("render: a frame begun inside a frame");
    g_cmd = Made(SDL_AcquireGPUCommandBuffer(g_device), "SDL_AcquireGPUCommandBuffer");
    g_upload_now = g_upload;
    g_upload_size = g_upload_cap;
    g_upload_used = 0;
    g_upload_fresh = true;
}

void EndPass() {
    if (!g_pass) return;
    SDL_EndGPURenderPass(g_pass);
    g_pass = nullptr;
    g_bound = nullptr;
}

// The scene's pass on the target, opened if none is: the target's picture
// kept, or cleared when a clear is pending.
SDL_GPURenderPass* Pass() {
    if (g_pass) return g_pass;
    SDL_GPUColorTargetInfo target = {};
    target.texture = g_target;
    target.load_op = g_clear_pending ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    target.clear_color = g_clear;
    target.store_op = SDL_GPU_STOREOP_STORE;
    g_clear_pending = false;
    g_pass = Made(SDL_BeginGPURenderPass(g_cmd, &target, 1, nullptr), "SDL_BeginGPURenderPass");
    const SDL_GPUBufferBinding vertices = {g_vertices, 0};
    SDL_BindGPUVertexBuffers(g_pass, 0, &vertices, 1);
    ++g_stat_passes;
    return g_pass;
}

// Ensures upload space for `aligned` bytes, growing g_upload monotonically up
// to kUploadCapBytes before falling back to transient overflow buffers.
void RefillUpload(U aligned) {
  if (g_upload_now != g_upload) SDL_ReleaseGPUTransferBuffer(g_device, g_upload_now);
  U grown = 0;
  if (g_upload_cap < kUploadCapBytes && aligned <= kUploadCapBytes) {
    const std::uint64_t want = static_cast<std::uint64_t>(g_upload_used) + aligned;
    U next = std::max(g_upload_cap, kUploadBytes);
    while (static_cast<std::uint64_t>(next) < want && next < kUploadCapBytes)
      next = (next > kUploadCapBytes / 2) ? kUploadCapBytes : next * 2;
    if (next > g_upload_cap) grown = next;
  }
  SDL_GPUTransferBufferCreateInfo info = {};
  info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
  info.size = grown > 0 ? grown : std::max(aligned, kUploadBytes);
  ++Cost().buffers;
  if (grown > 0 && g_upload) SDL_ReleaseGPUTransferBuffer(g_device, g_upload);
  SDL_GPUTransferBuffer* fresh = Made(SDL_CreateGPUTransferBuffer(g_device, &info), "SDL_CreateGPUTransferBuffer");
  if (grown > 0) {
    g_upload = fresh;
    g_upload_cap = grown;
    g_upload_fresh = false;
  }
  g_upload_now = fresh;
  g_upload_size = info.size;
  g_upload_used = 0;
}

// `bytes` of upload memory for this frame, mapped: the block's start in *out,
// its transfer buffer and offset in *buffer and *offset. Unmap with Unmap().
void Upload(U bytes, SDL_GPUTransferBuffer** buffer, U* offset, unsigned char** out) {
  const U aligned = (bytes + 15) & ~15u;
  if (aligned > g_upload_size - g_upload_used) RefillUpload(aligned);
  // The kept buffer's first map of a frame takes fresh memory (cycle): the
  // last frame's commands may still read the old.
  const bool cycle = g_upload_now == g_upload && g_upload_fresh;
  if (g_upload_now == g_upload) g_upload_fresh = false;
  auto* base = static_cast<unsigned char*>(SDL_MapGPUTransferBuffer(g_device, g_upload_now, cycle));
  if (!base) Fail("SDL_MapGPUTransferBuffer");
  *buffer = g_upload_now;
  *offset = g_upload_used;
  *out = base + g_upload_used;
  g_upload_used += aligned;
}

void EndFrameUploads() {
    if (g_upload_now != g_upload) SDL_ReleaseGPUTransferBuffer(g_device, g_upload_now);
    g_upload_now = g_upload;
}

// Writes w x h texels of `bytes_per_texel` from `pixels` (rows `w *
// bytes_per_texel` apart) into `texture`. Ends the scene's pass: a copy pass
// cannot run inside it.
void PutTexture(SDL_GPUTexture* texture, const unsigned char* pixels, U w, U h, U bytes_per_texel) {
    CostTimer timer(Cost().put);
    ++Cost().uploads;
    Cost().bytes += w * h * bytes_per_texel;
    EndPass();
    SDL_GPUTransferBuffer* buffer;
    U offset;
    unsigned char* out;
    Upload(w * h * bytes_per_texel, &buffer, &offset, &out);
    std::memcpy(out, pixels, w * h * bytes_per_texel);
    SDL_UnmapGPUTransferBuffer(g_device, buffer);
    SDL_GPUCopyPass* copy = Made(SDL_BeginGPUCopyPass(g_cmd), "SDL_BeginGPUCopyPass");
    SDL_GPUTextureTransferInfo src = {};
    src.transfer_buffer = buffer;
    src.offset = offset;
    src.pixels_per_row = w;
    src.rows_per_layer = h;
    SDL_GPUTextureRegion dst = {};
    dst.texture = texture;
    dst.w = w;
    dst.h = h;
    dst.d = 1;
    // No cycle: the texture keeps its place, and the draws recorded before
    // this copy run before it.
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);
    ++g_stat_uploads;
}

// --- textures ------------------------------------------------------------------------------

void FreeGpu(Surface* s) {
    auto* g = static_cast<GpuTexture*>(s->gpu);
    Release(g->stp);
    Release(g->texture);
    ReturnGpu(g);
    s->gpu = nullptr;
}

GpuTexture* GpuOf(Surface* s) {
    auto* g = static_cast<GpuTexture*>(s->gpu);
    if (g && (g->width != s->width || g->height != s->height)) {
        FreeGpu(s);
        g = nullptr;
    }
    if (!g) {
      g = AllocGpu();
      g->texture = MakeTexture(s->width, s->height, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, "SDL_CreateGPUTexture");
      g->width = s->width;
      g->height = s->height;
      s->gpu = g;
      s->gpu_serial = 0;
      s->dirty = true;
    }
    return g;
}

void Put(GpuTexture* g, const Surface* s, const Converted& c) {
    if (!c.stp) {
        PutTexture(g->texture, c.bgra, s->width, s->height, 4);
        return;
    }
    // DIV-0160: the bit-15 plane, made on the first upload that carries one,
    // and batched into one transfer mapping and copy pass with c.bgra.
    if (!g->stp)
        g->stp = MakeTexture(s->width, s->height, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1,
                             "SDL_CreateGPUTexture (bit 15)");
    CostTimer timer(Cost().put);
    const U w = s->width, h = s->height;
    const U bgra_bytes = w * h * 4;
    const U stp_bytes = w * h;
    const U stp_rel = (bgra_bytes + 15) & ~15u;
    Cost().uploads += 2;
    Cost().bytes += bgra_bytes + stp_bytes;
    EndPass();
    SDL_GPUTransferBuffer* buffer;
    U offset;
    unsigned char* out;
    Upload(stp_rel + stp_bytes, &buffer, &offset, &out);
    std::memcpy(out, c.bgra, bgra_bytes);
    std::memcpy(out + stp_rel, c.stp, stp_bytes);
    SDL_UnmapGPUTransferBuffer(g_device, buffer);
    SDL_GPUCopyPass* copy = Made(SDL_BeginGPUCopyPass(g_cmd), "SDL_BeginGPUCopyPass");
    SDL_GPUTextureTransferInfo src = {};
    src.transfer_buffer = buffer;
    src.offset = offset;
    src.pixels_per_row = w;
    src.rows_per_layer = h;
    SDL_GPUTextureRegion dst = {};
    dst.texture = g->texture;
    dst.w = w;
    dst.h = h;
    dst.d = 1;
    // No cycle: the texture keeps its place, and the draws recorded before
    // this copy run before it.
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    src.offset = offset + stp_rel;
    dst.texture = g->stp;
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);
    g_stat_uploads += 2;
}

// Makes the GPU texture hold what `version` sees, as render_d3d11.cpp's Bind.
GpuTexture* Bind(TexVersion* version) {
    Surface* s = version->surface;
    // A released surface is drawn only through a snapshot taken at its release.
    if (!s->pixels && !version->pixels) bof3::Fatal("render: a draw uses a released surface with no snapshot");
    GpuTexture* g = GpuOf(s);
    if (version->pixels) {
        // A snapshot: what the surface held when the draw was recorded. Not
        // sent again while the texture still holds it (gpu_serial): each
        // send here ends the pass.
        if (s->gpu_serial != version->serial) {
            Put(g, s, Convert(s, version->pixels, version->has_color_key, version->color_key));
            s->gpu_serial = version->serial;
        }
        s->dirty = s->pixels != nullptr;   // the live pixels come next, if there are any
    } else if (s->dirty) {
        Put(g, s, Convert(s, s->pixels, s->has_color_key, s->color_key));
        s->gpu_serial = 0;
        s->dirty = false;
    }
    return g;
}

// --- the frame -------------------------------------------------------------------------------

// DIV-0125: copies the picture's (x, y, w, h), in game pixels, from the
// target into grab slot `slot` at the target's scale, as render_d3d11.cpp's
// Grab. What lies outside the target is left transparent black.
void Grab(const Command& c) {
    if (c.grab_slot >= static_cast<U>(fb_grab::kSlots)) bof3::Fatal("render: grab slot %u", c.grab_slot);
    GrabSlot& g = g_grab_slots[c.grab_slot];
    const int k = static_cast<int>(g_scale);
    const U w = static_cast<U>(c.grab_w * k), h = static_cast<U>(c.grab_h * k);
    EndPass();
    if (g_clear_pending) {   // a clear with no draw before the grab: the grab takes the cleared picture
        Pass();
        EndPass();
    }
    if (!g.texture || g.width != w || g.height != h) {
        Release(g.texture);
        g.texture = MakeTexture(w, h, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1,
                                "SDL_CreateGPUTexture (grab)");
        g.width = w;
        g.height = h;
    }
    const int x0 = c.grab_x * k + static_cast<int>(g_pad_x), y0 = c.grab_y * k;
    const int x1 = x0 + static_cast<int>(w), y1 = y0 + static_cast<int>(h);
    const int cx0 = x0 < 0 ? 0 : x0, cy0 = y0 < 0 ? 0 : y0;
    const int cx1 = x1 > static_cast<int>(g_target_w) ? static_cast<int>(g_target_w) : x1;
    const int cy1 = y1 > static_cast<int>(g_target_h) ? static_cast<int>(g_target_h) : y1;
    if (cx0 != x0 || cy0 != y0 || cx1 != x1 || cy1 != y1) {
        SDL_GPUColorTargetInfo clear = {};
        clear.texture = g.texture;
        clear.load_op = SDL_GPU_LOADOP_CLEAR;
        clear.store_op = SDL_GPU_STOREOP_STORE;
        SDL_EndGPURenderPass(Made(SDL_BeginGPURenderPass(g_cmd, &clear, 1, nullptr), "SDL_BeginGPURenderPass (grab)"));
    }
    if (cx0 >= cx1 || cy0 >= cy1) return;
    SDL_GPUCopyPass* copy = Made(SDL_BeginGPUCopyPass(g_cmd), "SDL_BeginGPUCopyPass (grab)");
    SDL_GPUTextureLocation src = {};
    src.texture = g_target;
    src.x = static_cast<U>(cx0);
    src.y = static_cast<U>(cy0);
    SDL_GPUTextureLocation dst = {};
    dst.texture = g.texture;
    dst.x = static_cast<U>(cx0 - x0);
    dst.y = static_cast<U>(cy0 - y0);
    SDL_CopyGPUTextureToTexture(copy, &src, &dst, static_cast<U>(cx1 - cx0), static_cast<U>(cy1 - cy0), 1, false);
    SDL_EndGPUCopyPass(copy);
}

// False only when triangles a and b (three vertices each) cannot cover a
// common pixel, so that the order of their draws does not show:
//   - one has no area;
//   - they share an edge - two corners at the same position - and lie on
//     opposite sides of it: the rasteriser gives each pixel of a shared edge
//     to one of the two (the two halves of a quad, two quads of a grid);
//   - a line through the plane keeps them kMargin of a pixel apart.
// Two that only touch, or whose edges lie along each other with corners at
// different places, count as overlapping: the rasteriser snaps corners to a
// grid of its own, and such a pair can share a row of pixels (measured
// 2026-11-28, five pixels on a tree's edge in textureglitch_ab, on the Radeon
// alone).
bool Overlap(const Vertex* a, const Vertex* b) {
    constexpr float kMargin = 0.125f;
    // Fast AABB separation pre-check: triangles separated by at least kMargin
    // along X or Y already have a separating axis, avoiding shared-edge scans
    // and the six SDL_sqrtf edge tests below.
    const float ax0 = std::min(a[0].x, std::min(a[1].x, a[2].x));
    const float ax1 = std::max(a[0].x, std::max(a[1].x, a[2].x));
    const float bx0 = std::min(b[0].x, std::min(b[1].x, b[2].x));
    const float bx1 = std::max(b[0].x, std::max(b[1].x, b[2].x));
    if (bx0 - ax1 >= kMargin || ax0 - bx1 >= kMargin) return false;
    const float ay0 = std::min(a[0].y, std::min(a[1].y, a[2].y));
    const float ay1 = std::max(a[0].y, std::max(a[1].y, a[2].y));
    const float by0 = std::min(b[0].y, std::min(b[1].y, b[2].y));
    const float by1 = std::max(b[0].y, std::max(b[1].y, b[2].y));
    if (by0 - ay1 >= kMargin || ay0 - by1 >= kMargin) return false;
    const float area_a = (a[1].x - a[0].x) * (a[2].y - a[0].y) - (a[1].y - a[0].y) * (a[2].x - a[0].x);
    const float area_b = (b[1].x - b[0].x) * (b[2].y - b[0].y) - (b[1].y - b[0].y) * (b[2].x - b[0].x);
    if (area_a == 0.0f || area_b == 0.0f) return false;
    // A shared edge: a's corners i and j are b's corners, and the third corner of each is on its own side.
    int shared = 0, a_other = 3, b_other = 3, a_first = -1;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (a[i].x == b[j].x && a[i].y == b[j].y) {
                ++shared;
                a_other -= i;
                b_other -= j;
                if (a_first < 0) a_first = i;
            }
    if (shared == 2) {
        const Vertex& u = a[a_first];
        const Vertex& v = a[3 - a_first - a_other];
        const float side_a = (v.x - u.x) * (a[a_other].y - u.y) - (v.y - u.y) * (a[a_other].x - u.x);
        const float side_b = (v.x - u.x) * (b[b_other].y - u.y) - (v.y - u.y) * (b[b_other].x - u.x);
        return !((side_a > 0.0f && side_b < 0.0f) || (side_a < 0.0f && side_b > 0.0f));
    }
    const Vertex* t[2] = {a, b};
    const float area[2] = {area_a, area_b};
    for (int which = 0; which < 2; ++which) {
        const Vertex* p = t[which];
        const Vertex* q = t[1 - which];
        for (int e = 0; e < 3; ++e) {
            const Vertex& u = p[e];
            const Vertex& v = p[(e + 1) % 3];
            const float ex = v.x - u.x, ey = v.y - u.y;
            const float length = SDL_sqrtf(ex * ex + ey * ey);
            // q wholly beyond edge u-v, on the side away from p's third corner, by the margin.
            bool apart = true;
            for (int i = 0; i < 3 && apart; ++i) {
                const float side = ex * (q[i].y - u.y) - ey * (q[i].x - u.x);
                const float out = area[which] > 0.0f ? -side : side;   // positive: outside p
                if (out < kMargin * length) apart = false;
            }
            if (apart) return false;
        }
    }
    return true;
}

void BindPipe(SDL_GPUGraphicsPipeline* pipe) {
    if (g_bound == pipe) return;
    SDL_BindGPUGraphicsPipeline(g_pass, pipe);
    g_bound = pipe;
}

// One draw, or - by texel - a pair for each run of triangles, in state `s`.
void Draw(const Frame& frame, const PipeState& s, U first, U count) {
    DrawConstants c = {};
    if (s.texture) c.flags |= 1;
    if (s.texture && s.color_key) c.flags |= 2;
    if (s.alpha_modulate) c.flags |= 4;
    if (s.specular) c.flags |= 8;
    if (s.alpha_test) c.flags |= 16;
    if (g_stp_view && s.texture) c.flags |= 64;
    c.ref = s.alpha_ref;
    c.func = s.alpha_func;
    // DIV-0125: a draw of a page that holds a grab samples the grab's
    // texture there, as render_d3d11.cpp's Draw.
    SDL_GPUTexture* grab = nullptr;
    SDL_GPUTexture* grab2 = nullptr;
    if (s.texture && s.grab_slot && g_grab_slots[s.grab_slot - 1].texture) {
        c.flags |= 32;
        grab = g_grab_slots[s.grab_slot - 1].texture;
        c.grab0[0] = s.grab_off[0];
        c.grab0[1] = s.grab_off[1];
        c.grab0[2] = s.grab_tile[0];
        c.grab0[3] = s.grab_tile[1];
        c.grab1[0] = s.grab_size[0];
        c.grab1[1] = s.grab_size[1];
    }
    if (s.texture && s.grab_slot2 && g_grab_slots[s.grab_slot2 - 1].texture) {   // the page's second grab
        c.flags |= 128;
        grab2 = g_grab_slots[s.grab_slot2 - 1].texture;
        c.grab0[2] = s.grab_tile[0];
        c.grab0[3] = s.grab_tile[1];
        c.grab2[0] = s.grab_off2[0];
        c.grab2[1] = s.grab_off2[1];
        c.grab3[0] = s.grab_size2[0];
        c.grab3[1] = s.grab_size2[1];
    }
    GpuTexture* bound = s.texture ? Bind(s.texture) : nullptr;   // may end the pass, so before Pass()
    if (bound && bound->stp) c.flags |= 256;
    // DIV-0160 step 3: a blended draw of a texture that carries bit 15 blends
    // only its bit-15 texels. Not a draw inside a DIV-0125 grab: the grab's
    // texels are the picture's, whose bit 15 the plane does not hold.
    const bool by_texel = StpBlend() && bound && bound->stp && s.blend_enable && !(c.flags & (32 | 128)) &&
                          StpFactors(s.src_blend, s.dst_blend);
    SDL_GPURenderPass* pass = Pass();
    SDL_GPUSampler* sampler = s.point_filter ? g_sampler_point : g_sampler_linear;
    SDL_GPUSampler* grab_sampler = s.point_filter ? g_sampler_present_point : g_sampler_present_linear;
    const SDL_GPUTextureSamplerBinding textures[4] = {
        {bound ? bound->texture : g_none, sampler},
        {grab ? grab : g_none, grab_sampler},
        {bound && bound->stp ? bound->stp : g_none_r8, sampler},
        {grab2 ? grab2 : g_none, grab_sampler},
    };
    SDL_BindGPUFragmentSamplers(pass, 0, textures, 4);
    if (!by_texel) {
        BindPipe(ScenePipe(s.topology, s.blend_enable ? 1 : 0, s.src_blend, s.dst_blend));
        SDL_PushGPUFragmentUniformData(g_cmd, 0, &c, sizeof c);
        SDL_DrawGPUPrimitives(pass, count, 1, first, 0);
        ++g_stat_draws;
        return;
    }
    // By texel under SRCALPHA / INVSRCALPHA: one draw in the draw's own blend
    // state (flag 2048). The texels it does not blend take the cover as
    // alpha, which is the pair (cover, 1 - cover) under the same state - the
    // sum the dual-source draw makes, factor for factor.
    if (s.src_blend == 5 && s.dst_blend == 6) {
        c.flags |= 2048;
        BindPipe(ScenePipe(s.topology, 1, 5, 6));
        SDL_PushGPUFragmentUniformData(g_cmd, 0, &c, sizeof c);
        SDL_DrawGPUPrimitives(pass, count, 1, first, 0);
        ++g_stat_draws;
        ++g_stat_texel_single;
        return;
    }
    // BOF3X_SDLGPU_TEXEL=single: any other pair whose destination factor is
    // one number, in one draw (flag 4096). The product of colour and source
    // factor is then made by the shader and rounded to the target's 8 bits
    // before the blend adds it, where the blend state multiplies first: up
    // to one step apart on llvmpipe (docs/sdl-gpu-round.md 4.1), so it is
    // not the default.
    if (g_texel_single && (s.dst_blend == 1 || s.dst_blend == 2 || s.dst_blend == 5 || s.dst_blend == 6)) {
        c.flags |= 4096;
        c.factors = s.src_blend | (s.dst_blend << 8);
        BindPipe(ScenePipe(s.topology, 3, 0, 0));
        SDL_PushGPUFragmentUniformData(g_cmd, 0, &c, sizeof c);
        SDL_DrawGPUPrimitives(pass, count, 1, first, 0);
        ++g_stat_draws;
        ++g_stat_texel_single;
        return;
    }
    // Any other pair: two draws for each run of primitives of which no two
    // overlap, so that a primitive drawn over another still lies over it.
    SDL_GPUGraphicsPipeline* blend = ScenePipe(s.topology, 1, s.src_blend, s.dst_blend);
    SDL_GPUGraphicsPipeline* opaque = ScenePipe(s.topology, 2, 0, 0);
    const U per = s.topology == 0 ? 3 : s.topology == 1 ? 2 : 1;
    constexpr U kRun = 64;   // triangles a run holds at most: each new one is tested against all of it
    U run_first = first, run_count = 0;
    auto flush = [&] {
        if (run_count == 0) return;
        DrawConstants pair = c;
        pair.flags = c.flags | 512;
        BindPipe(blend);
        SDL_PushGPUFragmentUniformData(g_cmd, 0, &pair, sizeof pair);
        SDL_DrawGPUPrimitives(pass, run_count * per, 1, run_first, 0);
        // A new pass between the two: on a Radeon (RADV, Vega 8) with the
        // target's colour compression on, the second draw of the same
        // triangles straight after the first left 8 x 4 blocks of pixels that
        // differ from run to run (docs/sdl-gpu-round.md 5.3; stable in every
        // run with the pass ended here, and not with it ended after the pair).
        EndPass();
        pass = Pass();
        SDL_BindGPUFragmentSamplers(pass, 0, textures, 4);
        pair.flags = c.flags | 1024;
        BindPipe(opaque);
        SDL_PushGPUFragmentUniformData(g_cmd, 0, &pair, sizeof pair);
        SDL_DrawGPUPrimitives(pass, run_count * per, 1, run_first, 0);
        g_stat_draws += 2;
        ++g_stat_texel_runs;
        g_stat_texel_triangles += run_count;
        if (s.topology != 0) {
            // A line or a point by texel is a run of its own below: two draws
            // and a pass each. The game sends none: its six line handlers and
            // its point handler unbind the texture before they draw (d3d.cpp,
            // DrawLines and D3d_DrawLineG2 to G4, SetTexture(0, 0)), and a
            // draw by texel needs one bound. So this path is kept right and
            // not made fast; the first that comes is named in the log, so
            // that a change which starts to send them is seen.
            ++g_stat_texel_thin;
            if (!g_texel_thin_said) {
                g_texel_thin_said = true;
                bof3::Log("render: a %s drawn by texel (blend %u / %u): each is two draws and a render pass of its own",
                          s.topology == 1 ? "line" : "point", s.src_blend, s.dst_blend);
            }
        }
        run_first += run_count * per;
        run_count = 0;
    };
    for (U v = first; v + per <= first + count; v += per) {
        bool joins = run_count < kRun;
        if (joins && run_count > 0) {
            if (s.topology != 0) {
                joins = false;   // a line or a point: one a run
            } else {
                for (U i = 0; i < run_count && joins; ++i)
                    if (Overlap(frame.vertices + run_first + i * 3, frame.vertices + v)) joins = false;
            }
        }
        if (!joins) flush();
        ++run_count;
    }
    flush();
}

void RunFrame(Frame& frame) {
    CostTimer timer(Cost().run);
    BeginFrame();
    // Vertices, once, before the first pass.
    if (frame.n_vertices > 0) {
        if (frame.n_vertices > g_vertex_capacity) bof3::Fatal("render: %u vertices exceed the buffer", frame.n_vertices);
        const U bytes = frame.n_vertices * sizeof(Vertex);
        SDL_GPUTransferBuffer* buffer;
        U offset;
        unsigned char* out;
        Upload(bytes, &buffer, &offset, &out);
        std::memcpy(out, frame.vertices, bytes);
        SDL_UnmapGPUTransferBuffer(g_device, buffer);
        SDL_GPUCopyPass* copy = Made(SDL_BeginGPUCopyPass(g_cmd), "SDL_BeginGPUCopyPass (vertices)");
        const SDL_GPUTransferBufferLocation src = {buffer, offset};
        const SDL_GPUBufferRegion dst = {g_vertices, 0, bytes};
        SDL_UploadToGPUBuffer(copy, &src, &dst, true);   // cycle: the last frame's draws may still read the old
        SDL_EndGPUCopyPass(copy);
    }
    const struct {
        float w, h, pad_x, pad_y;
    } fc = {static_cast<float>(g_target_w), static_cast<float>(g_target_h), static_cast<float>(g_pad_x), 0};
    SDL_PushGPUVertexUniformData(g_cmd, 0, &fc, sizeof fc);

    // Consecutive draws in one state merge into one call.
    bool pending = false;
    PipeState state = {};
    U first = 0, count = 0;
    for (U i = 0; i < frame.n_commands; ++i) {
        const Command& c = frame.commands[i];
        if (c.kind == Cmd::kClear) {
            if (pending) Draw(frame, state, first, count);
            pending = false;
            EndPass();
            g_clear = {((c.color >> 16) & 0xFF) / 255.0f, ((c.color >> 8) & 0xFF) / 255.0f, (c.color & 0xFF) / 255.0f, 1.0f};
            g_clear_pending = true;
            continue;
        }
        if (c.kind == Cmd::kGrab) {   // DIV-0125: the picture so far, before the draws after it
            if (pending) Draw(frame, state, first, count);
            pending = false;
            Grab(c);
            continue;
        }
        if (pending && SameState(state, c.state) && first + count == c.first) {
            count += c.count;
            continue;
        }
        if (pending) Draw(frame, state, first, count);
        state = c.state;
        first = c.first;
        count = c.count;
        pending = true;
    }
    if (pending) Draw(frame, state, first, count);
    if (g_clear_pending) Pass();   // a clear nothing was drawn after
    EndPass();
}

// The frame's commands sent. The frame is over.
void Submit() {
    CostTimer timer(Cost().submit);
    EndFrameUploads();
    SDL_GPUCommandBuffer* cmd = g_cmd;
    g_cmd = nullptr;
    if (!SDL_SubmitGPUCommandBuffer(cmd)) Fail("SDL_SubmitGPUCommandBuffer");
}

// The swap chain's texture for this frame, and its size. Null when there is
// nothing to show: the window is gone (as render_d3d11.cpp's WindowBuffers)
// or minimised.
#if defined(__ANDROID__)
void SetPresentMode(bool vsync);

// Android: the window's surface before an acquire (sdlgpu_surface.h). False
// when there is none to show on; claimed again after a pause, with the swap
// chain's parameters set again and its format the one the present's
// pipelines were made for.
bool AndroidSurfaceReady() {
    switch (::render::android_surface::BeforeAcquire(g_surface, g_device, g_window)) {
    case ::render::android_surface::Ready::kYes: return true;
    case ::render::android_surface::Ready::kNoSurface:
        bof3::Log("render: the window has no surface (the app is going to the background): this frame is not shown");
        return false;
    case ::render::android_surface::Ready::kFailed: Fail("SDL_ClaimWindowForGPUDevice (the surface given back)");
    case ::render::android_surface::Ready::kClaimed: break;
    }
    SetPresentMode(g_opt.vsync);
    const SDL_GPUTextureFormat f = SDL_GetGPUSwapchainTextureFormat(g_device, g_window);
    if (f != g_swap_format)
        bof3::Fatal("render (SDL GPU): the swap chain made again after a pause has the format %d, not %d, which the present's "
                    "pipelines were made for", static_cast<int>(f), static_cast<int>(g_swap_format));
    bof3::Log("render: the window claimed again after a pause (%u since the start), swap chain format %d", g_surface.claims,
              static_cast<int>(f));
    return true;
}

// Android: an acquire that failed because the surface went meanwhile is a
// frame not shown, not a fault.
bool AndroidAcquireLostSurface() {
    if (!::render::android_surface::SurfaceGone(g_window)) return false;
    bof3::Log("render: the acquire failed as the surface went (%s): this frame is not shown", SDL_GetError());
    return true;
}
#endif

SDL_GPUTexture* WindowTexture(U* w, U* h) {
    U cw = 0, ch = 0;
    if (!SdlWindowClientSize(g_window, &cw, &ch)) return nullptr;
    if (cw == 0 || ch == 0) return nullptr;
    SDL_GPUTexture* texture = nullptr;
    CostTimer timer(Cost().acquire);
#if defined(__ANDROID__)
    if (!AndroidSurfaceReady()) return nullptr;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(g_cmd, g_window, &texture, w, h) && !AndroidAcquireLostSurface())
        Fail("SDL_WaitAndAcquireGPUSwapchainTexture");
#else
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(g_cmd, g_window, &texture, w, h)) Fail("SDL_WaitAndAcquireGPUSwapchainTexture");
#endif
    return texture;
}

// `source` drawn into (x, y, w, h) of `window`, black around it.
void DrawPicture(SDL_GPUTexture* window, SDL_GPUTexture* source, SDL_GPUSampler* sampler, float x, float y, float w, float h) {
    SDL_GPUColorTargetInfo target = {};
    target.texture = window;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.clear_color = {0, 0, 0, 1};
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = Made(SDL_BeginGPURenderPass(g_cmd, &target, 1, nullptr), "SDL_BeginGPURenderPass (present)");
    if (w > 0 && h > 0) {
        const SDL_GPUViewport vp = {x, y, w, h, 0, 1};
        SDL_SetGPUViewport(pass, &vp);
        SDL_BindGPUGraphicsPipeline(pass, g_present_pipe);
        const SDL_GPUTextureSamplerBinding binding = {source, sampler};
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
}

// --- the SatPixie look (DIV-0043; satpixie.cpp is its Direct3D 11 form) ----------------

// The look's four textures at the target's size, cleared: the first picture
// accumulates over black.
void SatpixieMakeSized(U w, U h) {
    SDL_GPUCommandBuffer* cmd = Made(SDL_AcquireGPUCommandBuffer(g_device), "SDL_AcquireGPUCommandBuffer (SatPixie)");
    for (int i = 0; i < kSatTextures; ++i) {
        Release(g_sat_tex[i]);
        g_sat_tex[i] = MakeTexture(w, h, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1,
                                   "SDL_CreateGPUTexture (SatPixie)");
        SDL_GPUColorTargetInfo clear = {};
        clear.texture = g_sat_tex[i];
        clear.load_op = SDL_GPU_LOADOP_CLEAR;
        clear.store_op = SDL_GPU_STOREOP_STORE;
        SDL_EndGPURenderPass(Made(SDL_BeginGPURenderPass(cmd, &clear, 1, nullptr), "SDL_BeginGPURenderPass (SatPixie)"));
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd)) Fail("SDL_SubmitGPUCommandBuffer (SatPixie)");
    g_sat_w = w;
    g_sat_h = h;
    SatpixieKnobs().source_w = static_cast<float>(w);
    SatpixieKnobs().source_h = static_cast<float>(h);
}

void SatpixieInit(U w, U h) {
    SatpixieKnobs();
    const SDL_GPUPrimitiveType strip = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    g_sat_accumulate = MakePipeline(g_present_vs, MakeShader(kShSatAccumulate), false, strip, kFormat, {});
    g_sat_blur_h = MakePipeline(g_present_vs, MakeShader(kShSatBlurHoriz), false, strip, kFormat, {});
    g_sat_blur_v = MakePipeline(g_present_vs, MakeShader(kShSatBlurVert), false, strip, kFormat, {});
    g_sat_picture = MakePipeline(g_present_vs, MakeShader(kShSatPicture), false, strip, g_swap_format, {});
    SatpixieMakeSized(w, h);
    SatpixieLogLook(w, h);
}

// One pass of the look: `pipe` drawn over (x, y, w, h) of `out`, reading t0
// and t1 through the linear sampler. `clear`: the rest of `out` is black (the
// window); else every pixel of `out` is written and nothing is loaded.
void SatpixiePass(SDL_GPUGraphicsPipeline* pipe, SDL_GPUTexture* out, bool clear, float x, float y, float w, float h,
                  SDL_GPUTexture* t0, SDL_GPUTexture* t1) {
    SDL_GPUColorTargetInfo target = {};
    target.texture = out;
    target.load_op = clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;
    target.clear_color = {0, 0, 0, 1};
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = Made(SDL_BeginGPURenderPass(g_cmd, &target, 1, nullptr), "SDL_BeginGPURenderPass (SatPixie)");
    if (w > 0 && h > 0) {
        const SDL_GPUViewport vp = {x, y, w, h, 0, 1};
        SDL_SetGPUViewport(pass, &vp);
        SDL_BindGPUGraphicsPipeline(pass, pipe);
        const SDL_GPUTextureSamplerBinding in[2] = {{t0, g_sampler_present_linear}, {t1, g_sampler_present_linear}};
        SDL_BindGPUFragmentSamplers(pass, 0, in, t1 ? 2 : 1);
        SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
}

// The target drawn onto `window` inside `r` through the look's four passes,
// as satpixie.cpp's SatpixieDraw. `time` is the picture's time in game frames.
// The overlay (render_common.h), as render_d3d11.cpp's DrawOverlay: each
// item's picture in a texture of its slot, drawn as one quad by the present's
// shaders through a pipeline that mixes by the blend constants.
struct OverlayTexture {
    SDL_GPUTexture* texture;
    U w, h, version;
};
OverlayTexture g_overlay_tex[kOverlaySlots];
OverlayItem g_overlay_items[kOverlaySlots];
U g_overlay_n;

// Before the window's passes: a copy pass cannot run inside a render pass.
void OverlayLoad(U cw, U ch, const PictureRect& r) {
    g_overlay_n = OverlayItems(cw, ch, r, g_overlay_items);
    for (U i = 0; i < g_overlay_n; ++i) {
        const OverlayItem& item = g_overlay_items[i];
        if (item.w == 0 || item.h == 0 || !item.bgrx || item.alpha <= 0) continue;
        OverlayTexture& t = g_overlay_tex[i];
        if (!t.texture || t.w != item.w || t.h != item.h) {
            Release(t.texture);
            t.texture = MakeTexture(item.w, item.h, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, "SDL_CreateGPUTexture (overlay)");
            t.w = item.w;
            t.h = item.h;
            t.version = item.version - 1;   // not this one: loaded below
        }
        if (t.version != item.version) {
            PutTexture(t.texture, item.bgrx, item.w, item.h, 4);
            t.version = item.version;
        }
    }
}

void OverlayDraw(SDL_GPUTexture* out) {
    SDL_GPURenderPass* pass = nullptr;
    for (U i = 0; i < g_overlay_n; ++i) {
        const OverlayItem& item = g_overlay_items[i];
        if (item.w == 0 || item.h == 0 || !item.bgrx || item.alpha <= 0) continue;
        if (!pass) {
            SDL_GPUColorTargetInfo target = {};
            target.texture = out;
            target.load_op = SDL_GPU_LOADOP_LOAD;
            target.store_op = SDL_GPU_STOREOP_STORE;
            pass = Made(SDL_BeginGPURenderPass(g_cmd, &target, 1, nullptr), "SDL_BeginGPURenderPass (overlay)");
            SDL_BindGPUGraphicsPipeline(pass, g_overlay_pipe);
        }
        const float a = item.alpha > 1 ? 1 : item.alpha;
        SDL_SetGPUBlendConstants(pass, SDL_FColor{a, a, a, a});
        const SDL_GPUViewport vp = {static_cast<float>(item.x), static_cast<float>(item.y), static_cast<float>(item.w),
                                    static_cast<float>(item.h), 0, 1};
        SDL_SetGPUViewport(pass, &vp);
        const SDL_GPUTextureSamplerBinding binding = {g_overlay_tex[i].texture, g_sampler_present_point};   // one texel a pixel
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    }
    if (pass) SDL_EndGPURenderPass(pass);
}

void SatpixieDraw(SDL_GPUTexture* window, SDL_GPUTexture* copy, const PictureRect& r, double time) {
    SatpixieParams& p = SatpixieKnobs();
    p.frame_count = static_cast<float>(time);
    p.output_w = static_cast<float>(r.w);
    p.output_h = static_cast<float>(r.h);
    SDL_PushGPUFragmentUniformData(g_cmd, 0, &p, sizeof p);
    const float w = static_cast<float>(g_sat_w), h = static_cast<float>(g_sat_h);
    const unsigned now = kSatBlur1A + (g_sat_flip & 1), prev = kSatBlur1A + ((g_sat_flip + 1) & 1);
    SatpixiePass(g_sat_accumulate, g_sat_tex[kSatAccum], false, 0, 0, w, h, g_sat_tex[prev], g_target);
    SatpixiePass(g_sat_blur_h, g_sat_tex[now], false, 0, 0, w, h, g_sat_tex[kSatAccum], nullptr);
    SatpixiePass(g_sat_blur_v, g_sat_tex[kSatBlur2], false, 0, 0, w, h, g_sat_tex[now], nullptr);
    for (SDL_GPUTexture* out : {window, copy})
        if (out)
            SatpixiePass(g_sat_picture, out, true, static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w),
                         static_cast<float>(r.h), g_sat_tex[kSatBlur2], nullptr);
    g_sat_flip ^= 1;
}

void Show(bool in_between) {
    U cw = 0, ch = 0;
    SDL_GPUTexture* window = WindowTexture(&cw, &ch);
    if (window) {
        // The looks' clock goes on with a picture shown and not without one,
        // as render_d3d11.cpp's Show returns before it when there is nothing
        // to show.
        const double step = (in_between || g_last_in_between) ? 0.5 : 1.0;
        g_last_in_between = in_between;
        g_picture_time += step;
        const PictureRect r = PresentRect(cw, ch, g_target_w, g_target_h, g_opt.snap);   // DIV-0042
        SDL_GPUTexture* copy = nullptr;
        if (g_shot_picture) {
            if (!g_shown || g_shown_w != cw || g_shown_h != ch) {
                Release(g_shown);
                g_shown = MakeTexture(cw, ch, g_swap_format, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1,
                                      "SDL_CreateGPUTexture (the picture shown)");
                g_shown_w = cw;
                g_shown_h = ch;
            }
            copy = g_shown;
        }
        OverlayLoad(cw, ch, r);
        if (g_look == Look::kSatpixie) {
            SatpixieDraw(window, copy, r, g_picture_time);
        } else {
            for (SDL_GPUTexture* out : {window, copy})
                if (out)
                    DrawPicture(out, g_target, g_opt.point_filter ? g_sampler_present_point : g_sampler_present_linear,
                                static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h));
        }
        for (SDL_GPUTexture* out : {window, copy})
            if (out) OverlayDraw(out);
    }
    if (g_shot_picture) g_shown_stale = window == nullptr;
    Submit();
    if (g_stats && ++g_stat_frames == 600) {
        bof3::Log("render: 600 presents: %u passes, %u draws, %u uploads; by texel %u single draws, %u runs of %u primitives in two, "
                  "%u of the runs a line or a point",
                  g_stat_passes, g_stat_draws, g_stat_uploads, g_stat_texel_single, g_stat_texel_runs, g_stat_texel_triangles,
                  g_stat_texel_thin);
        g_stat_frames = g_stat_passes = g_stat_draws = g_stat_uploads = g_stat_texel_single = g_stat_texel_runs = g_stat_texel_triangles = 0;
        g_stat_texel_thin = 0;
    }
}

// --- set-up ----------------------------------------------------------------------------

// The target, cleared to opaque black as render_d3d11.cpp's MakeTarget clears it.
void MakeTarget(U w, U h) {
    Release(g_target);
    g_target = MakeTexture(w, h, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1,
                           "SDL_CreateGPUTexture (target)");
    g_target_w = w;
    g_target_h = h;
    SDL_GPUCommandBuffer* cmd = Made(SDL_AcquireGPUCommandBuffer(g_device), "SDL_AcquireGPUCommandBuffer (target)");
    SDL_GPUColorTargetInfo target = {};
    target.texture = g_target;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.clear_color = {0, 0, 0, 1};
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_EndGPURenderPass(Made(SDL_BeginGPURenderPass(cmd, &target, 1, nullptr), "SDL_BeginGPURenderPass (target)"));
    if (!SDL_SubmitGPUCommandBuffer(cmd)) Fail("SDL_SubmitGPUCommandBuffer (target)");
}

// The swap chain's present mode (DIV-0266), set and logged: `vsync` true is
// VSYNC; else PresentAsked()'s. Auto and mailbox are SDL's MAILBOX where the
// window takes it, else VSYNC (always there). MAILBOX first, because neither
// waits for the display and IMMEDIATE tears: a present in the middle of a
// refresh (SDL's Direct3D 12 driver presents it with DXGI_PRESENT_ALLOW_TEARING,
// SDL_gpu_d3d12.c:8094; the owner saw the tear under both drivers,
// 2026-11-30, and under Metal, which has no MAILBOX, 2026-12-17). Direct3D 11
// with no vsync does not tear in a window - its one-buffer swap chain goes
// through the desktop's compositor - and MAILBOX is the mode that does the
// same: the newest frame, shown at a refresh. Immediate is the player's to
// ask; where the window has none, MAILBOX, else VSYNC.
void SetPresentMode(bool vsync) {
    const Present asked = vsync ? Present::kVsync : PresentAsked();
    const auto has = [](SDL_GPUPresentMode m) { return SDL_WindowSupportsGPUPresentMode(g_device, g_window, m); };
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (asked == Present::kImmediate && has(SDL_GPU_PRESENTMODE_IMMEDIATE)) mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    else if (asked != Present::kVsync && has(SDL_GPU_PRESENTMODE_MAILBOX)) mode = SDL_GPU_PRESENTMODE_MAILBOX;
    if (!SDL_SetGPUSwapchainParameters(g_device, g_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) Fail("SDL_SetGPUSwapchainParameters");
    const char* got = mode == SDL_GPU_PRESENTMODE_VSYNC ? "vsync" : mode == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate" : "mailbox";
    const bool other = asked != Present::kAuto && std::strcmp(got, PresentName(asked)) != 0;
    bof3::Log("render: present mode %s (asked %s%s)", got, PresentName(asked),
              other ? "; the window does not have it" : "");
}

// SDL's drivers in this build of it, as "vulkan, direct3d12".
std::string DriversBuilt() {
    std::string names;
    for (int i = 0, n = SDL_GetNumGPUDrivers(); i < n; ++i) names += (names.empty() ? "" : ", ") + std::string(SDL_GetGPUDriver(i));
    return names.empty() ? "none" : names;
}

bool DriverBuilt(const char* name) {
    for (int i = 0, n = SDL_GetNumGPUDrivers(); i < n; ++i)
        if (std::strcmp(SDL_GetGPUDriver(i), name) == 0) return true;
    return false;
}

// SDL_CreateGPUDevice's properties (SDL_gpu.c, SDL_GPU_FillProperties: a
// shader format's property for each format given, the checks, the driver's
// name), and the four optional features declined, which SDL otherwise asks of
// every device, refusing one without (sdlgpu_ask.h).
SDL_GPUDevice* CreateDeviceWith(SDL_GPUShaderFormat formats, bool debug, const char* driver) {
    static const struct {
        SDL_GPUShaderFormat format;
        const char* property;
    } kFormatProperties[] = {
        {SDL_GPU_SHADERFORMAT_PRIVATE, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_PRIVATE_BOOLEAN},
        {SDL_GPU_SHADERFORMAT_SPIRV, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN},
        {SDL_GPU_SHADERFORMAT_DXBC, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN},
        {SDL_GPU_SHADERFORMAT_DXIL, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN},
        {SDL_GPU_SHADERFORMAT_MSL, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN},
        {SDL_GPU_SHADERFORMAT_METALLIB, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_METALLIB_BOOLEAN},
    };
    const SDL_PropertiesID props = SDL_CreateProperties();
    if (!props) return nullptr;   // SDL's error stands, and CreateDevice names it
    for (const auto& f : kFormatProperties)
        if (formats & f.format) SDL_SetBooleanProperty(props, f.property, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, debug);
    if (driver) SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver);
    DeclineUnusedGpuFeatures(props);
    SDL_GPUDevice* device = SDL_CreateGPUDeviceWithProperties(props);
    SDL_DestroyProperties(props);
    return device;
}

SDL_GPUDevice* TryDevice(SDL_GPUShaderFormat formats, bool debug, const char* driver) {
    SDL_GPUDevice* device = CreateDeviceWith(formats, debug, driver);
    if (!device && debug) {
        bof3::Log("render: no SDL GPU device%s%s with its checks on (%s), retrying without", driver ? " of driver " : "",
                  driver ? driver : "", SDL_GetError());
        device = CreateDeviceWith(formats, false, driver);
    }
    return device;
}

// The device. The driver is, in this order:
//   BOF3X_SDLGPU_DRIVER, a developer's switch: one of SDL's names for a
//     driver in this build of it (vulkan, direct3d12, metal). No other is
//     tried.
//   On Windows, direct3d12 and then vulkan (the owner, 2026-11-29: Direct3D
//     12 first, what a player expects there and no Vulkan loader asked of the
//     machine), each where SDL has it.
//   Elsewhere SDL's own choice. On a Mac that is metal: SDL tries its
//     drivers in the order of SDL_gpu.c's `backends` (Metal first), and the
//     Mac's SDL is built with no other (docs/macos-round.md 1.3, seam 1).
// SDL is handed the formats this build has every shader in, so a driver whose
// format is not among them is not chosen. No device: a stop that names what
// was asked, what SDL has, what the build has, and SDL's reason.
void CreateDevice(bool debug) {
#if defined(__APPLE__)
    ReadMslForm();
#endif
    const SDL_GPUShaderFormat formats = ShaderFormatsBuilt();
    char built[64];
    ShaderFormatNames(formats, built, sizeof built);
    char named[32] = {};
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_SDLGPU_DRIVER", named, sizeof named);
    if (n >= sizeof named) bof3::Fatal("render (SDL GPU): BOF3X_SDLGPU_DRIVER is longer than %u bytes", static_cast<unsigned>(sizeof named - 1));
    std::string tried;
    if (n > 0) {
        if (!DriverBuilt(named))
            bof3::Fatal("render (SDL GPU): BOF3X_SDLGPU_DRIVER=%s is not a driver of this build's SDL, which has: %s", named,
                        DriversBuilt().c_str());
        g_device = TryDevice(formats, debug, named);
        tried = std::string(named) + ": " + SDL_GetError();
    } else {
#ifdef _WIN32
        static const char* const kOrder[] = {"direct3d12", "vulkan"};
        for (const char* driver : kOrder) {
            if (!DriverBuilt(driver)) continue;
            g_device = TryDevice(formats, debug, driver);
            if (g_device) break;
            bof3::Log("render: no SDL GPU device of driver %s (%s)", driver, SDL_GetError());
            tried += (tried.empty() ? "" : "; ") + std::string(driver) + ": " + SDL_GetError();
        }
        if (tried.empty()) tried = "neither direct3d12 nor vulkan is in this build's SDL";
#else
        g_device = TryDevice(formats, debug, nullptr);
        tried = std::string("SDL's choice: ") + SDL_GetError();
#endif
    }
#if defined(__ANDROID__)
    // Android: SDL GPU is Vulkan alone, and a player reads this in SDL's
    // message box, so it says what the device needs and nothing of Direct3D
    // or the environment. SDL's reason stays in it, for the log. Android 10
    // is the supported floor (docs/android-round.md section 6, call 9); the
    // emulator's Android 8.0 image, with no Vulkan driver, was the case.
    if (!g_device)
        bof3::Fatal("The game cannot start on this device. The game needs Vulkan to show its picture. This device has no "
                    "Vulkan driver, or its driver does not have a function that the game needs. (render (SDL GPU): no device (%s); SDL "
                    "has the drivers: %s; the shaders are %s)",
                    tried.c_str(), DriversBuilt().c_str(), built);
#elif defined(__APPLE__)
    // A Mac: Metal alone, and no Direct3D 11 to name (BOF3X_D3D11 off). SDL's
    // Metal driver refuses a device below MTLGPUFamilyMac2 (SDL_gpu_metal.m,
    // METAL_CreateDevice); every Apple silicon Mac has one (from memory).
    if (!g_device)
        bof3::Fatal("render (SDL GPU): no Metal device (%s). This build's SDL has the drivers: %s. This build has its shaders "
                    "as: %s. BOF3X_SDLGPU_DRIVER names one driver",
                    tried.c_str(), DriversBuilt().c_str(), built);
#else
    if (!g_device)
        bof3::Fatal("render (SDL GPU): no device (%s). This build's SDL has the drivers: %s. This build has its shaders as: %s. "
                    "BOF3X_SDLGPU_DRIVER names one driver; unset BOF3X_RENDER_API for Direct3D 11",
                    tried.c_str(), DriversBuilt().c_str(), built);
#endif
    const SDL_GPUShaderFormat takes = SDL_GetGPUShaderFormats(g_device);
    g_shader_format = 0;
    for (const ShaderCode& c : kShaders[0].rows)
        if (c.format && (formats & c.format) && (takes & c.format)) {
            g_shader_format = c.format;
            break;
        }
    char taken[64];
    if (!g_shader_format)
        bof3::Fatal("render (SDL GPU): the device of driver %s takes shaders as %s, and this build has them as %s",
                    SDL_GetGPUDeviceDriver(g_device), ShaderFormatNames(takes, taken, sizeof taken), built);
    const SDL_PropertiesID props = SDL_GetGPUDeviceProperties(g_device);
    bof3::Log("render: SDL GPU driver %s (%s), device \"%s\", its driver \"%s\" %s, shaders %s",
              SDL_GetGPUDeviceDriver(g_device), n > 0 ? "BOF3X_SDLGPU_DRIVER" : "BOF3X_SDLGPU_DRIVER unset",
              SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"),
              SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "?"),
              SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, ""), ShaderFormatName(g_shader_format));
#if defined(__APPLE__)
    if (g_shader_format == SDL_GPU_SHADERFORMAT_MSL)
        bof3::Log("render: the Metal text in its %s form (BOF3X_SDLGPU_MSL%s)", MslFormName(g_msl_form),
                  g_msl_form_named ? "" : " unset");
    else if (g_msl_form_named)
        bof3::Log("render: BOF3X_SDLGPU_MSL=%s is not used: the shaders are %s", MslFormName(g_msl_form),
                  ShaderFormatName(g_shader_format));
#endif
}

// The device, the window claimed for it, and what the present and the movies
// both draw with.
void MakeDevice(const Options& options) {
    g_stp_view = bof3::os::GetEnv("BOF3X_STPVIEW", nullptr, 0) > 0;   // diagnostic (DIV-0160's plane)
    g_stats = bof3::os::GetEnv("BOF3X_SDLGPU_STATS", nullptr, 0) > 0;
    char texel[16] = {};
    if (bof3::os::GetEnv("BOF3X_SDLGPU_TEXEL", texel, sizeof texel) > 0) {
        if (std::strcmp(texel, "single") == 0) g_texel_single = true;
        else if (std::strcmp(texel, "exact") != 0) bof3::Fatal("render: BOF3X_SDLGPU_TEXEL=%s is neither exact nor single", texel);
    }
    if (g_texel_single) bof3::Log("render: BOF3X_SDLGPU_TEXEL=single: the draw by texel in one draw wherever its destination factor is one number");
    g_shot_picture = bof3::os::GetEnv("BOF3X_SHOT_PICTURE", nullptr, 0) > 0;
    if (g_shot_picture) bof3::Log("render: BOF3X_SHOT_PICTURE: a saved frame is the picture the window shows, not the target");
    const bool debug = bof3::os::GetEnv("BOF3X_D3D_DEBUG", nullptr, 0) > 0;   // the one switch for either API's checks
    g_window = WindowHanded(options.sdl_window, "the game");
    CreateDevice(debug);
    if (!SDL_ClaimWindowForGPUDevice(g_device, g_window)) Fail("SDL_ClaimWindowForGPUDevice");
    SetPresentMode(options.vsync);
    g_swap_format = SDL_GetGPUSwapchainTextureFormat(g_device, g_window);
    bof3::Log("render: SDL GPU swap chain format %d", static_cast<int>(g_swap_format));
#if defined(__ANDROID__)
    // The claim renewed at the first acquire after a pause (sdlgpu_surface.h).
    ::render::android_surface::Claimed(g_surface, g_window);
    if (!SDL_AddEventWatch(&::render::android_surface::Watch, &g_surface.paused)) Fail("SDL_AddEventWatch (the swap chain's pause)");
#endif

    g_present_vs = MakeShader(kShPresentVertex);
    g_present_fs = MakeShader(kShPresentFragment);
    g_present_pipe = MakePipeline(g_present_vs, g_present_fs, false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, g_swap_format, {});
    g_overlay_pipe = MakePipeline(g_present_vs, g_present_fs, false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, g_swap_format,
                                  Blend(SDL_GPU_BLENDFACTOR_CONSTANT_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR));
    g_sampler_present_point = MakeSampler(true, true);
    g_sampler_present_linear = MakeSampler(false, true);
    SDL_GPUTransferBufferCreateInfo upload = {};
    upload.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    upload.size = kUploadBytes;
    g_upload = Made(SDL_CreateGPUTransferBuffer(g_device, &upload), "SDL_CreateGPUTransferBuffer");
    g_upload_cap = kUploadBytes;
}

// The movies' picture (PresentMovie): a texture of the movie's size, made at
// the first frame, released when the set-up takes the device over.
SDL_GPUTexture* g_movie;
U g_movie_w, g_movie_h;
bool g_movie_whole;
// Cached movie-shot target and readback transfer buffer (recreated only when
// dimensions/format grow or change).
SDL_GPUTexture* g_movie_shot;
U g_movie_shot_w, g_movie_shot_h;
SDL_GPUTextureFormat g_movie_shot_format;
SDL_GPUTransferBuffer* g_readback;
U g_readback_bytes;
std::vector<unsigned char> g_readback_swizzle;

void InitOnStack(const Options& options) {
    FpuGuard fpu;
    if (bof3::os::GetEnv("BOF3X_PIXEL_OFFSET", nullptr, 0) > 0)
        bof3::Fatal("render: BOF3X_PIXEL_OFFSET is not built on the SDL GPU backend (its shaders are the build's SPIR-V, "
                    "at 0.5): unset it, or unset BOF3X_RENDER_API for Direct3D 11");
    g_look = LookWanted();
    if (g_device) {
        // The movies made the device on this window (PresentMovie): kept.
        if (options.sdl_window != g_window)
            bof3::Fatal("render: the set-up's window %p is not the one the movies' device was made on (%p)",
                        static_cast<void*>(options.sdl_window), static_cast<void*>(g_window));
        Release(g_movie);
        g_movie_w = g_movie_h = 0;
        Release(g_movie_shot);
        g_movie_shot_w = g_movie_shot_h = 0;
        g_movie_shot_format = SDL_GPU_TEXTUREFORMAT_INVALID;
        // The movies' device took its present mode from BOF3X_VSYNC
        // (MovieOnStack); the set-up's word is the one that stands.
        const bool vsync_was = g_opt.vsync;
        g_opt = options;
        bof3::Log("render: the SDL GPU device the movies made is kept; the set-up makes the rest");
        if (options.vsync != vsync_was) SetPresentMode(options.vsync);
    } else {
        g_opt = options;
        MakeDevice(options);
    }
    g_pad_x = options.pad_x * options.scale;
    g_scale = options.scale;
    MakeTarget((options.logical_w + 2 * options.pad_x) * options.scale, options.logical_h * options.scale);

    g_scene_vs = MakeShader(kShSceneVertex);
    g_scene_fs = MakeShader(kShSceneFragment);

    const Frame& frame = CurrentFrame();
    g_vertex_capacity = frame.max_vertices;
    SDL_GPUBufferCreateInfo vb = {};
    vb.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vb.size = g_vertex_capacity * sizeof(Vertex);
    g_vertices = Made(SDL_CreateGPUBuffer(g_device, &vb), "SDL_CreateGPUBuffer (vertices)");
    g_sampler_point = MakeSampler(true, false);
    g_sampler_linear = MakeSampler(false, false);
    // The stand-ins: one transparent black texel each, written once.
    g_none = MakeTexture(1, 1, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, "SDL_CreateGPUTexture (stand-in)");
    g_none_r8 = MakeTexture(1, 1, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, "SDL_CreateGPUTexture (stand-in)");
    BeginFrame();
    const unsigned char zero[4] = {0, 0, 0, 0};
    PutTexture(g_none, zero, 1, 1, 4);
    PutTexture(g_none_r8, zero, 1, 1, 1);
    Submit();
    // The pipelines every frame uses, made now and not at the first draw that
    // asks: triangles with no blend, Capcom's four pairs (D3d_SetBlend), and
    // the draw by texel's second draw.
    ScenePipe(0, 0, 0, 0);
    ScenePipe(0, 1, 5, 6);
    ScenePipe(0, 1, 2, 2);
    ScenePipe(0, 1, 1, 4);
    ScenePipe(0, 1, 5, 2);
    ScenePipe(0, 2, 0, 0);

    if (g_look == Look::kSatpixie) SatpixieInit(g_target_w, g_target_h);

    U cw = 0, ch = 0;
    SdlWindowClientSize(g_window, &cw, &ch);
    bof3::Log("render: SDL GPU (%s), window %u x %u, target %u x %u (view %u x %u at %u, %u columns a side), present %s",
              SDL_GetGPUDeviceDriver(g_device), cw, ch, g_target_w, g_target_h, options.logical_w, options.logical_h,
              options.scale, options.pad_x, options.point_filter ? "point" : "linear");
    bof3::Log("DIV-0042    present: %s", options.snap ? "whole multiples of the picture" : "the picture fitted to the client");
    render::live::Started(options.point_filter, g_look == Look::kSatpixie);
}

// The filter and the look chosen during play (live_look.h), at the start of
// each present and before its command buffer: the present pass's sampler,
// and SatPixie made the first time it is chosen, else its textures made
// again at the target's size and cleared (SatpixieMakeSized submits its own
// command buffer, ahead of the frame's).
void FollowLiveLook() {
    g_opt.point_filter = render::live::PresentPointFilter();
    const Look want = render::live::PresentSatpixie() ? Look::kSatpixie : Look::kClean;
    if (want == g_look) return;
    if (want == Look::kSatpixie) {
        if (!g_sat_accumulate) SatpixieInit(g_target_w, g_target_h);
        else SatpixieMakeSized(g_target_w, g_target_h);
    }
    g_look = want;
}

// DIV-0042: the target remade at the scale RequestScale asked for, as
// render_d3d11.cpp's ApplyPendingScale.
void ApplyPendingScale() {
    const U k = g_pending_scale != 0 ? g_pending_scale : g_scale;
    const U pad = g_pending_pad != ~0u ? g_pending_pad : g_opt.pad_x;
    g_pending_scale = 0;
    g_pending_pad = ~0u;
    if (k == g_scale && pad == g_opt.pad_x) return;
    g_scale = k;
    g_opt.pad_x = pad;   // DIV-0041: the picture's shape changed during play
    g_pad_x = g_opt.pad_x * k;
    MakeTarget((g_opt.logical_w + 2 * g_opt.pad_x) * k, g_opt.logical_h * k);
    if (g_look == Look::kSatpixie) SatpixieMakeSized(g_target_w, g_target_h);
    bof3::Log("DIV-0042    target %u x %u at scale %u", g_target_w, g_target_h, k);
    if (g_rescale_hook) g_rescale_hook(k);
}

void PresentOnStack(Frame& frame, bool in_between) {
    FpuGuard fpu;
    FollowLiveLook();
    RunFrame(frame);
    Show(in_between);
    if (CostOn()) {
        const PresentCost& c = Cost();
        const double total = c.build + c.run + c.acquire + c.submit;
        if (total >= kPresentCostMs)
            bof3::Log("present     fc %u %s total %.2f build %.2f run %.2f create %.2f convert %.2f put %.2f acquire "
                      "%.2f submit %.2f "
                      "made %u uploads %u bytes %u buffers %u",
                      FrameCounter(), in_between ? "mid" : "frame", total, c.build, c.run, c.create, c.convert, c.put,
                      c.acquire, c.submit, c.made, c.uploads, c.bytes, c.buffers);
        Cost() = {};
    }
    // PROTOTYPE (interp.h): an in-between picture is the frame still to be
    // presented, so its surfaces and the target's size stay as they are.
    if (in_between) return;
    SweepReleased();
    ApplyPendingScale();
}

// `texture` (w x h, `format`) read back through the cached transfer buffer
// and written straight to `path`.
bool ReadBackAndSave(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* texture, U w, U h, SDL_GPUTextureFormat format,
                     const std::filesystem::path& path) {
  const U bytes = w * h * 4;
  if (!g_readback || bytes > g_readback_bytes) {
    if (g_readback) SDL_ReleaseGPUTransferBuffer(g_device, g_readback);
    g_readback = nullptr;
    g_readback_bytes = 0;
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = bytes;
    g_readback = SDL_CreateGPUTransferBuffer(g_device, &info);
    if (!g_readback) {
      bof3::Log("render: SaveFrame: no transfer buffer (%s)", SDL_GetError());
      SDL_SubmitGPUCommandBuffer(cmd);
      return false;
    }
    g_readback_bytes = bytes;
  }
  SDL_GPUCopyPass* copy = Made(SDL_BeginGPUCopyPass(cmd), "SDL_BeginGPUCopyPass (read back)");
  SDL_GPUTextureRegion src = {};
  src.texture = texture;
  src.w = w;
  src.h = h;
  src.d = 1;
  SDL_GPUTextureTransferInfo dst = {};
  dst.transfer_buffer = g_readback;
  dst.pixels_per_row = w;
  dst.rows_per_layer = h;
  SDL_DownloadFromGPUTexture(copy, &src, &dst);
  SDL_EndGPUCopyPass(copy);
  SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
  if (!fence) Fail("SDL_SubmitGPUCommandBufferAndAcquireFence");
  if (!SDL_WaitForGPUFences(g_device, true, &fence, 1)) Fail("SDL_WaitForGPUFences");
  SDL_ReleaseGPUFence(g_device, fence);
  const auto* mapped = static_cast<const unsigned char*>(SDL_MapGPUTransferBuffer(g_device, g_readback, false));
  if (!mapped) {
    bof3::Log("render: SaveFrame: the read back could not be mapped (%s)", SDL_GetError());
    return false;
  }
  bool ok = false;
  if (format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM) {
    ok = WriteBmp(path, mapped, w, h, w * 4);
  } else if (format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) {
    if (g_readback_swizzle.size() < bytes) g_readback_swizzle.resize(bytes);
    unsigned char* out = g_readback_swizzle.data();
    for (U i = 0; i < w * h; ++i) {
      out[i * 4] = mapped[i * 4 + 2];
      out[i * 4 + 1] = mapped[i * 4 + 1];
      out[i * 4 + 2] = mapped[i * 4];
      out[i * 4 + 3] = mapped[i * 4 + 3];
    }
    ok = WriteBmp(path, out, w, h, w * 4);
  } else {
    bof3::Log("render: SaveFrame: texture format %d is neither B8G8R8A8 nor R8G8B8A8", static_cast<int>(format));
  }
  SDL_UnmapGPUTransferBuffer(g_device, g_readback);
  return ok;
}

bool SaveOnStack(const wchar_t* path) {
    FpuGuard fpu;
    if (!g_target) return false;
    SDL_GPUCommandBuffer* cmd = Made(SDL_AcquireGPUCommandBuffer(g_device), "SDL_AcquireGPUCommandBuffer (save)");
    const bool shown = g_shot_picture && g_shown;   // BOF3X_SHOT_PICTURE: the picture as the window showed it
    if (shown && g_shown_stale && !g_shown_stale_said) {
        g_shown_stale_said = true;
        bof3::Log("render: BOF3X_SHOT_PICTURE: the last present showed nothing (the window minimised or gone): this saved "
                  "frame and any other until a picture is shown is the last one shown, not the frame's (said once)");
    }
    const U w = shown ? g_shown_w : g_target_w, h = shown ? g_shown_h : g_target_h;
    return ReadBackAndSave(cmd, shown ? g_shown : g_target, w, h, shown ? g_swap_format : kFormat,
                           std::filesystem::path(path));
}

// The movie's frame into its texture, as render_d3d11.cpp's MovieTexture:
// every mip level when the picture is a fit (each level the average of the
// one above, so a smaller fit samples an average), one level for a whole
// multiple, which the point sampler repeats pixel for pixel.
void MovieTexture(const MoviePicture& m) {
    if (!g_movie || g_movie_w != m.width || g_movie_h != m.height || g_movie_whole != m.whole) {
        Release(g_movie);
        U levels = 1;
        if (!m.whole)
            for (U side = m.width > m.height ? m.width : m.height; side > 1; side >>= 1) ++levels;
        g_movie = MakeTexture(m.width, m.height, kFormat,
                              SDL_GPU_TEXTUREUSAGE_SAMPLER | (m.whole ? 0u : SDL_GPU_TEXTUREUSAGE_COLOR_TARGET), levels,
                              "SDL_CreateGPUTexture (movie)");
        g_movie_w = m.width;
        g_movie_h = m.height;
        g_movie_whole = m.whole;
        bof3::Log("render: the movie's texture %u x %u, %s", m.width, m.height,
                  m.whole ? "one level, drawn by the point sampler (a whole multiple)" : "every mip level, drawn linear (a fit)");
    }
    PutTexture(g_movie, static_cast<const unsigned char*>(m.pixels), m.width, m.height, 4);
    if (!m.whole) SDL_GenerateMipmapsForGPUTexture(g_cmd, g_movie);
}

bool MovieOnStack(const MoviePicture& m) {
    FpuGuard fpu;
    if (!g_device) {
        Options early = {};
        early.hwnd = m.window;
        early.sdl_window = m.sdl_window;
        early.vsync = PresentAsked() == Present::kVsync;   // as ReadOptions reads it (d3d.cpp)
        g_opt = early;
        MakeDevice(early);
        bof3::Log("render: the SDL GPU device brought up for the movies (the owner's call of 2026-11-19: the renderer "
                  "before the movies on this system); the set-up makes the rest");
    }
    if (m.sdl_window != g_window)
        bof3::Fatal("render: a movie on window %p, the device's is %p", static_cast<void*>(m.sdl_window), static_cast<void*>(g_window));
    BeginFrame();
    U cw = 0, ch = 0;
    SDL_GPUTexture* window = WindowTexture(&cw, &ch);
    if (!window) {   // gone or minimised: nothing to show, as Show
        Submit();
        return true;
    }
    MovieTexture(m);
    SDL_GPUSampler* sampler = m.whole ? g_sampler_present_point : g_sampler_present_linear;
    DrawPicture(window, g_movie, sampler, static_cast<float>(m.left), static_cast<float>(m.top), static_cast<float>(m.dest_w),
                static_cast<float>(m.dest_h));
    bool ok = true;
    if (m.shot) {
      // The swap chain's texture cannot be read back: the same picture is
      // drawn once more into a cached texture of the client's size and format.
      if (!g_movie_shot || g_movie_shot_w != cw || g_movie_shot_h != ch || g_movie_shot_format != g_swap_format) {
        Release(g_movie_shot);
        g_movie_shot =
            MakeTexture(cw, ch, g_swap_format, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1,
                        "SDL_CreateGPUTexture (movie shot)");
        g_movie_shot_w = cw;
        g_movie_shot_h = ch;
        g_movie_shot_format = g_swap_format;
      }
      DrawPicture(g_movie_shot, g_movie, sampler, static_cast<float>(m.left), static_cast<float>(m.top),
                  static_cast<float>(m.dest_w), static_cast<float>(m.dest_h));
      EndFrameUploads();
      SDL_GPUCommandBuffer* cmd = g_cmd;
      g_cmd = nullptr;
      return ReadBackAndSave(cmd, g_movie_shot, cw, ch, g_swap_format, std::filesystem::path(m.shot));
    }
    Submit();
    return ok;
}

// --- the render stack (render_d3d11.cpp, "the fiber": the same reason and the same seam) -----

bof3::os::OwnStack g_render_stack{{256 * 1024, 1024 * 1024, false, false}};
bool g_stack_used;

enum class Job { kNone, kInit, kPresent, kSave, kMovie };
Job g_job;
Frame* g_job_frame;
bool g_job_in_between;
const Options* g_job_options;
const wchar_t* g_job_path;
const MoviePicture* g_job_movie;
bool g_job_ok;

void RenderJob(void*) {
    switch (g_job) {
    case Job::kInit: InitOnStack(*g_job_options); break;
    case Job::kPresent: PresentOnStack(*g_job_frame, g_job_in_between); break;
    case Job::kSave: g_job_ok = SaveOnStack(g_job_path); break;
    case Job::kMovie: g_job_ok = MovieOnStack(*g_job_movie); break;
    case Job::kNone: break;
    }
    g_job = Job::kNone;
}

void RunOnStack(Job job) {
    g_stack_used = true;
    g_job = job;
    const bof3::os::OwnStackResult r = g_render_stack.Run(&RenderJob, nullptr);
    if (r != bof3::os::OwnStackResult::Done)
        bof3::Fatal("render: %s, error %u", bof3::os::OwnStackFailure(r), bof3::os::LastError());
}

void PresentFrame(Frame& frame) {
    if (bof3::os::ThreadId() != g_main_thread) bof3::Fatal("render: the present on thread %u, not the game's", bof3::os::ThreadId());
    g_job_frame = &frame;
    g_job_in_between = false;
    RunOnStack(Job::kPresent);
}

// PROTOTYPE (interp.h).
void PresentInBetweenFrame(Frame& frame) {
    if (bof3::os::ThreadId() != g_main_thread) bof3::Fatal("render: the in-between present on thread %u, not the game's", bof3::os::ThreadId());
    g_job_frame = &frame;
    g_job_in_between = true;
    RunOnStack(Job::kPresent);
    g_job_in_between = false;
}

}  // namespace

// --- public ----------------------------------------------------------------------------------

void Init(const Options& options) {
    g_main_thread = bof3::os::ThreadId();
    g_job_options = &options;
    RunOnStack(Job::kInit);
    SetPresentHook(&PresentFrame);
    SetInBetweenHook(&PresentInBetweenFrame);
}

bool PresentMovie(const MoviePicture& picture) {
    if (g_device && bof3::os::ThreadId() != g_main_thread)
        bof3::Fatal("render: a movie's present on thread %u, not the game's", bof3::os::ThreadId());
    g_main_thread = bof3::os::ThreadId();
    g_job_movie = &picture;
    g_job_ok = false;
    RunOnStack(Job::kMovie);
    return g_job_ok;
}

bool SaveFrame(const wchar_t* path) {
    if (!g_stack_used || !g_device) return false;
    if (bof3::os::ThreadId() != g_main_thread) bof3::Fatal("render: SaveFrame on thread %u, not the game's", bof3::os::ThreadId());
    g_job_path = path;
    g_job_ok = false;
    RunOnStack(Job::kSave);
    return g_job_ok;
}

void SweepReleased() {
    U n;
    Surface* const* all = AllSurfaces(&n);
    for (U i = 0; i < n; ++i)
        if (all[i]->refs == 0 && all[i]->gpu) FreeGpu(all[i]);
}

U TargetWidth() { return g_target_w; }
U TargetHeight() { return g_target_h; }
U TargetScale() { return g_scale; }

void RequestScale(U k) {
    if (k < 1 || k > 8) bof3::Fatal("render: RequestScale(%u)", k);
    g_pending_scale = k;
}

void RequestPad(U pad_x) { g_pending_pad = pad_x; }

void SetRescaleHook(void (*hook)(U)) { g_rescale_hook = hook; }

}  // namespace render::sdlgpu

#endif  // BOF3X_SDLGPU
