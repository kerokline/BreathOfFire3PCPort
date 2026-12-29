// Direct3D 11 execution of the recorded frame (render_d3d11.h,
// docs/render-backend.md section 3).
//
// Pre-transformed vertices, as DirectX 6 took them: a TLVERTEX's sx, sy are
// pixel positions with the pixel's centre at the integer (Direct3D before 10),
// so the vertex shader adds half a pixel to land on Direct3D 11's centres;
// rhw is 1 / w, and the attributes interpolate perspective-correctly against
// it as they did then. No depth test (the game never enables one), no
// culling, no lighting: the ordering table already ordered everything.
//
// One source for both systems (docs/linux-round.md section 6, call 1): on
// Windows the toolchain's Direct3D 11 and DXGI headers and Microsoft's
// runtime; on Linux DXVK-native's headers and libraries, which take the same
// calls. Two things differ, each under _WIN32 here: the shader compiler
// (D3DCompile, which DXVK-native does not have - BOF3X_PIXEL_OFFSET is
// refused there) and the window's two answers (render_window.h), which the
// SDL window code gives on Linux.
#include "render/render_d3d11.h"

#include <filesystem>
#include <cstdlib>
#include <d3d11.h>
#ifdef _WIN32
#include <d3dcompiler.h>
#endif
#include <dxgi.h>

#include <cstddef>
#include <cstring>
#include <string>

#include "common/sha256.h"
#include "hook/log.h"
#include "render/fb_grab.h"
#include "render/live_look.h"
#include "render/render_common.h"
#include "render/render_window.h"
#include "render/satpixie.h"
#include "render/shaders_compiled.h"
#include "os/env.h"
#include "os/own_stack.h"
#include "os/process.h"

namespace render::d3d11 {
namespace {

// --- state ---------------------------------------------------------------------------

Options g_opt;
ID3D11Device* g_device;
ID3D11DeviceContext* g_ctx;
IDXGISwapChain* g_swap;
ID3D11RenderTargetView* g_window_rtv;
U g_window_w, g_window_h;

ID3D11Texture2D* g_target;
ID3D11RenderTargetView* g_target_rtv;
ID3D11ShaderResourceView* g_target_srv;
U g_target_w, g_target_h;
U g_pad_x;   // target pixels each side of the game's view (DIV-0041): every vertex x moves by it
U g_scale;   // the target's k
U g_pending_scale;   // DIV-0042: a k asked for by RequestScale, applied after the next present; 0 none
void (*g_rescale_hook)(U);
U g_pending_pad = ~0u;   // DIV-0041: a pad_x asked for by RequestPad, applied with the scale; ~0 none

ID3D11VertexShader* g_vs;
ID3D11PixelShader* g_ps;
ID3D11PixelShader* g_ps_stp;     // DIV-0160 step 3: PS plus the per-pixel blend factors (dual-source)
ID3D11BlendState* g_blend_stp;   // SRC1_ALPHA / SRC1_COLOR: the factors PSStp writes
ID3D11InputLayout* g_layout;
ID3D11VertexShader* g_present_vs;
ID3D11PixelShader* g_present_ps;
ID3D11Buffer* g_vertices;
U g_vertex_capacity;
ID3D11Buffer* g_cb_frame;
ID3D11Buffer* g_cb_draw;
ID3D11SamplerState* g_sampler_point;
ID3D11SamplerState* g_sampler_linear;
ID3D11SamplerState* g_sampler_present_point;
ID3D11SamplerState* g_sampler_present_linear;
ID3D11RasterizerState* g_raster;
ID3D11BlendState* g_blend_off;
Look g_look = Look::kClean;   // DIV-0043 satpixie.cpp (our own CRT, DIV-0037, withdrawn 2026-09-27)
// The looks' clock, in game frames: +1 a present. With the in-between
// (interp.h) an in-between and the present after it are half a frame each,
// so the look moves at the game's pace, not the presents'; without it this
// counts presents, as it always has.
double g_picture_time;
bool g_last_in_between;   // the last picture shown was an in-between

struct BlendEntry {
    U src, dst;
    ID3D11BlendState* state;
};
BlendEntry g_blends[16];
U g_n_blends;

struct GpuTexture {
    ID3D11Texture2D* texture;
    ID3D11ShaderResourceView* srv;
    U width, height;
    // DIV-0160: one byte a texel, 255 where the texel's colour has the
    // PlayStation's bit 15 (render_shim.h StpTexels); made on the first
    // upload that carries one.
    ID3D11Texture2D* stp;
    ID3D11ShaderResourceView* stp_srv;
};

GpuTexture g_gpu_pool[kMaxSurfaces];
U g_gpu_free[kMaxSurfaces];
U g_gpu_free_top;
U g_gpu_next;

GpuTexture* AllocGpu() {
  GpuTexture* g = nullptr;
  if (g_gpu_free_top > 0) g = &g_gpu_pool[g_gpu_free[--g_gpu_free_top]];
  else if (g_gpu_next < kMaxSurfaces) g = &g_gpu_pool[g_gpu_next++];
  else bof3::Fatal("render: more than %u GPU textures", kMaxSurfaces);
  *g = {};
  return g;
}

void ReturnGpu(GpuTexture* g) {
  *g = {};
  g_gpu_free[g_gpu_free_top++] = static_cast<U>(g - g_gpu_pool);
}

ID3D11Texture2D* g_staging;
U g_staging_w, g_staging_h, g_staging_format;

// DIV-0125 (fb_grab.h): a frame-buffer grab's texture, at the scale it
// was grabbed. Kept across frames: VRAM keeps a moved picture until it is
// written over, and the shim's registry says when that is.
struct GrabSlot {
    ID3D11Texture2D* texture;
    ID3D11ShaderResourceView* srv;
    ID3D11RenderTargetView* rtv;
    U width, height;
};
GrabSlot g_grab_slots[fb_grab::kSlots];

bool g_stp_view;                // BOF3X_STPVIEW, diagnostic: draw bit-15 texels magenta

// BOF3X_SHOT_PICTURE, diagnostic (render_sdlgpu.cpp has the same): SaveFrame
// writes the picture as the window shows it - the present's scaling and the
// look included - and not the target. The present then draws into g_shown, a
// texture of the client's size and the swap chain's format, and copies it to
// the back buffer: one drawing, so the look's trail advances once, and the
// back buffer of a DISCARD swap chain is not read after its present.
bool g_shot_picture;
ID3D11Texture2D* g_shown;
ID3D11RenderTargetView* g_shown_rtv;
U g_shown_w, g_shown_h;
bool g_shown_stale;        // a present since g_shown was drawn showed nothing
bool g_shown_stale_said;

std::uint32_t g_main_thread;

// --- helpers -------------------------------------------------------------------------

void Check(HRESULT hr, const char* what) {
    // Through the 32-bit word: a long is 64 bits on Linux, and a negative
    // HRESULT widened to it printed as 0xFFFFFFFF80004005.
    if (FAILED(hr)) bof3::Fatal("render: %s failed, HRESULT 0x%08lX", what, static_cast<unsigned long>(static_cast<std::uint32_t>(hr)));
}

template <class T> void Release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}


// --- shaders ---------------------------------------------------------------------------
//
// The macro SDLGPU makes each text the shader of SDL's GPU API under Direct3D
// 12 (tools/compile_shaders.py, shaders_d3d12.h; docs/sdl-gpu-round.md 6a).
// Direct3D 11 never defines it: its bytecode is what it was before the macro.
// With it: SDL's register spaces (SDL_gpu.h, SDL_CreateGPUShader: a vertex
// shader's uniforms space1, a pixel shader's textures and samplers space2 and
// its uniforms space3); the vertex inputs named TEXCOORDn, as SDL names
// them, with the colours' bytes in memory order; render_sdlgpu.cpp's
// DrawConstants and flags, and PSGpu in place of PS and PSStp.

const char kSceneShader[] = R"(
#ifdef SDLGPU
cbuffer FrameConstants : register(b0, space1) { float2 target_size; float2 view_pad; };
cbuffer DrawConstants : register(b0, space3) { uint flags; uint alpha_ref; uint alpha_func; uint factors;
                                                float4 grab0; float4 grab1; float4 grab2; float4 grab3; };
Texture2D tex : register(t0, space2);
Texture2D grab : register(t1, space2);
Texture2D stp_plane : register(t2, space2);
Texture2D grab_b : register(t3, space2);
SamplerState smp : register(s0, space2);
SamplerState grab_smp : register(s1, space2);
struct VSIn { float4 pos : TEXCOORD0; float4 diffuse : TEXCOORD1; float4 specular : TEXCOORD2; float2 uv : TEXCOORD3; };
#define VERTEX_COLOUR(c) (c).bgra
#else
cbuffer FrameConstants : register(b0) { float2 target_size; float2 view_pad; };
cbuffer DrawConstants : register(b1) { uint flags; uint alpha_ref; uint alpha_func; uint draw_pad; float4 grab0; float4 grab1;
                                        uint src_blend; uint dst_blend; uint2 draw_pad2; float4 grab2; float4 grab3; };
Texture2D tex : register(t0);
Texture2D grab : register(t1);
Texture2D stp_plane : register(t2);
Texture2D grab_b : register(t3);
SamplerState smp : register(s0);
SamplerState grab_smp : register(s1);
struct VSIn { float4 pos : POSITION; float4 diffuse : COLOR0; float4 specular : COLOR1; float2 uv : TEXCOORD0; };
#define VERTEX_COLOUR(c) (c)
#endif
struct PSIn { float4 pos : SV_Position; float4 diffuse : COLOR0; float4 specular : COLOR1; float2 uv : TEXCOORD0; };
PSIn VS(VSIn i) {
    PSIn o;
    float w = i.pos.w > 0.0 ? 1.0 / i.pos.w : 1.0;
    float2 ndc = float2((i.pos.x + view_pad.x + PIXEL_OFFSET) / target_size.x * 2.0 - 1.0, 1.0 - (i.pos.y + PIXEL_OFFSET) / target_size.y * 2.0);
    o.pos = float4(ndc * w, saturate(i.pos.z) * w, w);
    o.diffuse = VERTEX_COLOUR(i.diffuse);
    o.specular = VERTEX_COLOUR(i.specular);
    o.uv = i.uv;
    return o;
}
// `blended`: DIV-0160 - false where the nearest texel is drawn (the colour
// texture's alpha there) and its colour has the PlayStation's bit 15 clear
// (the plane bound at t2 says 0); true otherwise - a bit-15 texel, a
// transparent one (an edge under bilinear filtering keeps the draw's own
// blend, as before), and always when no plane is bound. `cover`: the share
// of the pixel the texture covers - its filtered alpha under alpha modulate,
// else 1 - which is what an opaque draw's SRCALPHA would read at an edge.
float4 Shade(PSIn i, out bool blended, out float cover) {
    float4 c = i.diffuse;
    blended = true;
    cover = 1.0;
    if (flags & 1u) {
        float4 t = tex.Sample(smp, i.uv);
        // DIV-0125: where the texel lies in a frame-buffer grab, the
        // grab's picture (window resolution); black is transparent, as a
        // 15-bit 0 is on the PlayStation. grab0: the page's origin less the
        // grab's, and the window the 256 texels tile; grab1: the grab's cells.
        // The test keeps half a cell of slack at the grab's edges: a quad whose
        // texels end exactly at the grab's last column samples that column at
        // its edge pixel (the PlayStation never reads a quad's far edge), and
        // without the slack that pixel fell through to the page - a pale seam
        // down the middle of kind 0x51's column (2026-10-25).
        bool grabbed = false;
        if (flags & 32u) {
            float2 cell = fmod(i.uv * 256.0, grab0.zw) + grab0.xy;
            if (all(cell >= -0.5) && all(cell < grab1.xy + 0.5)) {
                float4 g = grab.SampleLevel(grab_smp, cell / grab1.xy, 0);
                t = float4(g.rgb, any(g.rgb > 0.0) ? 1.0 : 0.0);
                grabbed = true;
            }
        }
        // A second grab of the same page (kind 0x51's column, DIV-0125 amended):
        // grab2 its origin offset (the window is grab0.zw), grab3 its cells.
        if ((flags & 128u) && !grabbed) {
            float2 cell = fmod(i.uv * 256.0, grab0.zw) + grab2.xy;
            if (all(cell >= -0.5) && all(cell < grab3.xy + 0.5)) {
                float4 g = grab_b.SampleLevel(grab_smp, cell / grab3.xy, 0);
                t = float4(g.rgb, any(g.rgb > 0.0) ? 1.0 : 0.0);
            }
        }
        if ((flags & 2u) && t.a < 0.5) discard;
        c.rgb *= t.rgb;
        if (flags & 4u) {
            c.a *= t.a;
            cover = t.a;
        }
        uint w, h;
        stp_plane.GetDimensions(w, h);
        // Under SDL's GPU API a slot is never empty (a 1 x 1 stand-in is
        // bound): flag 256 says the plane is there.
#ifdef SDLGPU
        if (flags & 256u) {
#else
        if (w > 0u) {
#endif
            int2 p = min(int2(saturate(i.uv) * float2(w, h)), int2(w - 1u, h - 1u));
            const bool stp = stp_plane.Load(int3(p, 0)).r > 0.5;
            blended = stp || tex.Load(int3(p, 0)).a < 0.5;
            // BOF3X_STPVIEW, diagnostic: a bit-15 texel is magenta.
            if ((flags & 64u) && stp) c.rgb = float3(1.0, 0.0, 1.0);
        }
    }
    if (flags & 8u) c.rgb += i.specular.rgb;
    if (flags & 16u) {
        uint a = (uint)round(saturate(c.a) * 255.0);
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
    return c;
}
float4 PS(PSIn i) : SV_Target {
    bool blended;
    float cover;
    return Shade(i, blended, cover);
}
// DIV-0160 step 3, under the blend state SRC1_ALPHA / SRC1_COLOR: f.a is the
// source factor and f.rgb the destination's. A bit-15 texel takes the draw's
// own D3DBLEND factors (the same values the fixed blend would use, from the
// clamped source colour); any other drawn texel `cover` and 1 - `cover` -
// opaque, as the PlayStation draws it, with the edge an opaque draw gets. Only the factors the draw can use reach here
// (render_d3d11.cpp StpFactors): source ZERO, ONE, SRCALPHA, INVSRCALPHA;
// destination those and SRCCOLOR, INVSRCCOLOR.
float SourceFactor(uint e, float4 s) {
    if (e == 1u) return 0.0;
    if (e == 5u) return s.a;
    if (e == 6u) return 1.0 - s.a;
    return 1.0;
}
#ifdef SDLGPU
// render_sdlgpu.cpp's kSceneFragment from its flag 512 on, line for line: the
// draw by texel without a second-source factor (docs/sdl-gpu-round.md 4.1).
// 512 keeps the texels the draw blends; 1024 keeps the others and writes the
// cover as alpha; 2048 one draw under SRCALPHA / INVSRCALPHA; 4096 one draw
// under ONE / SRC_ALPHA, the source factor applied here (the factors that are
// one number alone reach it). `factors`: the D3DBLEND pair, source low byte.
float4 PSGpu(PSIn i) : SV_Target {
    bool blended;
    float cover;
    float4 c = Shade(i, blended, cover);
    if ((flags & 512u) && !blended) discard;
    if (flags & 1024u) {
        if (blended) discard;
        c.a = saturate(cover);
    }
    if ((flags & 2048u) && !blended) c.a = saturate(cover);
    if (flags & 4096u) {
        const float4 s = saturate(c);
        const float k = saturate(cover);
        c = blended ? float4(s.rgb * SourceFactor(factors & 255u, s), SourceFactor(factors >> 8, s))
                    : float4(s.rgb * k, 1.0 - k);
    }
    return c;
}
#else
float3 DestFactor(uint e, float4 s) {
    if (e == 1u) return float3(0.0, 0.0, 0.0);
    if (e == 3u) return s.rgb;
    if (e == 4u) return 1.0 - s.rgb;
    if (e == 5u) return float3(s.a, s.a, s.a);
    if (e == 6u) return float3(1.0 - s.a, 1.0 - s.a, 1.0 - s.a);
    return float3(1.0, 1.0, 1.0);
}
struct PSOutStp { float4 c : SV_Target0; float4 f : SV_Target1; };
PSOutStp PSStp(PSIn i) {
    bool blended;
    float cover;
    PSOutStp o;
    o.c = Shade(i, blended, cover);
    const float4 s = saturate(o.c);
    const float k = saturate(cover);
    o.f = blended ? float4(DestFactor(dst_blend, s), SourceFactor(src_blend, s)) : float4(1.0 - k, 1.0 - k, 1.0 - k, k);
    return o;
}
#endif
)";

const char kPresentShader[] = R"(
#ifdef SDLGPU
Texture2D tex : register(t0, space2);
SamplerState smp : register(s0, space2);
#else
Texture2D tex : register(t0);
SamplerState smp : register(s0);
#endif
struct PSIn { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
PSIn VS(uint id : SV_VertexID) {
    PSIn o;
    float2 uv = float2(id & 1u, id >> 1u);
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    o.uv = uv;
    return o;
}
float4 PS(PSIn i) : SV_Target { return float4(tex.Sample(smp, i.uv).rgb, 1.0); }
)";

// The scene shader's pixel-centre offset: 0.5, Direct3D 6's integer centres on
// Direct3D 11's half-integer ones. BOF3X_PIXEL_OFFSET replaces it for an
// experiment - HANDOFF's edge-pixel A/B tries 0.498046875 (0.5 - 1/512, the
// D3D8-to-9 wrappers' value) against rb1's 27 captures that differ at edges.
// Digits, one point and a sign only; anything else is refused.
char g_pixel_offset[24] = "0.5";
// Set by BOF3X_PIXEL_OFFSET alone: the scene and present shaders are compiled
// at start-up with that offset. Unset, nothing is compiled: the build's
// bytecode is used (shaders_compiled.h, tools/compile_shaders.py), which is
// Windows' compiler's output for these sources at 0.5. Compiling at start-up
// drew the scene under a colour gradient under Wine and Proton, whose own HLSL
// compiler answers D3DCompile there (known-defects D411).
bool g_compile_at_start;

void ReadPixelOffset() {
    char text[24];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_PIXEL_OFFSET", text, sizeof text);
    if (n == 0) return;
    if (n >= sizeof text) bof3::Fatal("BOF3X_PIXEL_OFFSET: too long");
    for (const char* p = text; *p; ++p)
        if (!((*p >= '0' && *p <= '9') || *p == '.' || (*p == '-' && p == text)))
            bof3::Fatal("BOF3X_PIXEL_OFFSET=%s: a decimal number", text);
    std::memcpy(g_pixel_offset, text, sizeof text);
    g_compile_at_start = true;
    bof3::Log("render: scene pixel-centre offset %s (BOF3X_PIXEL_OFFSET); the shaders are compiled at start-up", g_pixel_offset);
}

// Windows: d3dcompiler_47.dll. Linux: DXVK-native has no HLSL compiler (its
// d3dcompiler.h declares D3DCompile, and nothing defines it), so asking for a
// compile at start-up is refused by name rather than drawn some other way.
ID3DBlob* Compile(const char* source, const char* entry, const char* profile) {
#ifndef _WIN32
    (void)source;
    bof3::Fatal("render: BOF3X_PIXEL_OFFSET=%s asks for the shaders to be compiled at start-up (%s, %s), and this "
                "system has no HLSL compiler (D3DCompile is Windows' alone; DXVK-native has none): unset "
                "BOF3X_PIXEL_OFFSET to use the build's bytecode",
                g_pixel_offset, entry, profile);
#else
    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    const D3D_SHADER_MACRO macros[] = {{"PIXEL_OFFSET", g_pixel_offset}, {nullptr, nullptr}};
    const HRESULT hr = D3DCompile(source, std::strlen(source), nullptr, macros, nullptr, entry, profile,
                                  D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(hr)) {
        const char* text = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "(no message)";
        bof3::Fatal("render: shader %s (%s) failed to compile: %s", entry, profile, text);
    }
    Release(errors);
    return code;
#endif
}

// A shader's bytecode: the build's, or - under BOF3X_PIXEL_OFFSET - this
// start's compile, whose blob is held until Done().
struct Code {
    const void* data;
    std::size_t size;
    ID3DBlob* blob;
    void Done() { Release(blob); }
};

template <std::size_t N>
Code Shader(const char* source, const char* entry, const char* profile, const unsigned char (&built)[N]) {
    if (!g_compile_at_start) return {built, N, nullptr};
    ID3DBlob* blob = Compile(source, entry, profile);
    return {blob->GetBufferPointer(), blob->GetBufferSize(), blob};
}

// The build's bytecode was made from the source this build holds: an edited
// shader with a stale shaders_compiled.h stops here by name.
void CheckShaderSource(const char* name, const char* source, const char* sha256) {
    std::string hex;
    if (!bof3x::Sha256HexBytes(source, std::strlen(source), hex)) bof3::Fatal("render: sha256 of the %s shader failed", name);
    if (hex != sha256)
        bof3::Fatal("render: the %s shader's source (sha256 %s) is not the one shaders_compiled.h was made from (%s): "
                    "run tools/compile_shaders.py and build again", name, hex.c_str(), sha256);
}

// --- set-up ----------------------------------------------------------------------------

void MakeWindowTarget() {
    Release(g_window_rtv);
    ID3D11Texture2D* back = nullptr;
    Check(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)), "GetBuffer");
    Check(g_device->CreateRenderTargetView(back, nullptr, &g_window_rtv), "CreateRenderTargetView (window)");
    Release(back);
}

void MakeTarget(U w, U h) {
    Release(g_target_srv);
    Release(g_target_rtv);
    Release(g_target);
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w;
    d.Height = h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    Check(g_device->CreateTexture2D(&d, nullptr, &g_target), "CreateTexture2D (target)");
    Check(g_device->CreateRenderTargetView(g_target, nullptr, &g_target_rtv), "CreateRenderTargetView (target)");
    Check(g_device->CreateShaderResourceView(g_target, nullptr, &g_target_srv), "CreateShaderResourceView (target)");
    g_target_w = w;
    g_target_h = h;
    const float clear[4] = {0, 0, 0, 1};
    g_ctx->ClearRenderTargetView(g_target_rtv, clear);
}

ID3D11SamplerState* MakeSampler(bool point, bool clamp) {
    D3D11_SAMPLER_DESC s = {};
    s.Filter = point ? D3D11_FILTER_MIN_MAG_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = clamp ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP;
    s.MaxAnisotropy = 1;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11SamplerState* out = nullptr;
    Check(g_device->CreateSamplerState(&s, &out), "CreateSamplerState");
    return out;
}

ID3D11BlendState* BlendFor(bool enable, U src, U dst) {
    if (!enable) return g_blend_off;
    for (U i = 0; i < g_n_blends; ++i)
        if (g_blends[i].src == src && g_blends[i].dst == dst) return g_blends[i].state;
    if (g_n_blends >= 16) bof3::Fatal("render: more than 16 blend modes");
    if (src < 1 || src > 11 || dst < 1 || dst > 11) bof3::Fatal("render: blend factors %u / %u", src, dst);
    D3D11_BLEND_DESC b = {};
    b.RenderTarget[0].BlendEnable = TRUE;
    // D3DBLEND and D3D11_BLEND share their numbering for 1..11.
    b.RenderTarget[0].SrcBlend = static_cast<D3D11_BLEND>(src);
    b.RenderTarget[0].DestBlend = static_cast<D3D11_BLEND>(dst);
    b.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    b.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    b.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ID3D11BlendState* out = nullptr;
    Check(g_device->CreateBlendState(&b, &out), "CreateBlendState");
    g_blends[g_n_blends++] = {src, dst, out};
    return out;
}

ID3D11Buffer* MakeConstants(U bytes) {
    D3D11_BUFFER_DESC d = {};
    d.ByteWidth = bytes;
    d.Usage = D3D11_USAGE_DYNAMIC;
    d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Buffer* out = nullptr;
    Check(g_device->CreateBuffer(&d, nullptr, &out), "CreateBuffer (constants)");
    return out;
}

void PutConstants(ID3D11Buffer* buffer, const void* data, U bytes) {
    D3D11_MAPPED_SUBRESOURCE m;
    Check(g_ctx->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "Map (constants)");
    std::memcpy(m.pData, data, bytes);
    g_ctx->Unmap(buffer, 0);
}

// --- textures ------------------------------------------------------------------------------

void FreeGpu(Surface* s) {
  auto* g = static_cast<GpuTexture*>(s->gpu);
  Release(g->stp_srv);
  Release(g->stp);
  Release(g->srv);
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
      D3D11_TEXTURE2D_DESC d = {};
      d.Width = s->width;
      d.Height = s->height;
      d.MipLevels = 1;
      d.ArraySize = 1;
      d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
      d.SampleDesc.Count = 1;
      d.Usage = D3D11_USAGE_DEFAULT;
      d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      Check(g_device->CreateTexture2D(&d, nullptr, &g->texture), "CreateTexture2D");
      Check(g_device->CreateShaderResourceView(g->texture, nullptr, &g->srv), "CreateShaderResourceView");
      g->width = s->width;
      g->height = s->height;
      s->gpu = g;
      s->dirty = true;
    }
    return g;
}

// DIV-0160: uploads Convert's bit-15 plane, making the plane's texture on the
// first upload that carries one.
void PutStp(GpuTexture* g, const Surface* s, const unsigned char* plane) {
    if (!plane) return;
    if (!g->stp) {
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = s->width;
        d.Height = s->height;
        d.MipLevels = 1;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        Check(g_device->CreateTexture2D(&d, nullptr, &g->stp), "CreateTexture2D (bit 15)");
        Check(g_device->CreateShaderResourceView(g->stp, nullptr, &g->stp_srv), "CreateShaderResourceView (bit 15)");
    }
    g_ctx->UpdateSubresource(g->stp, 0, nullptr, plane, s->width, 0);
}

// Makes the GPU texture hold what `version` sees.
GpuTexture* Bind(TexVersion* version) {
    Surface* s = version->surface;
    // A released surface is drawn only through a snapshot taken at its release.
    if (!s->pixels && !version->pixels) bof3::Fatal("render: a draw uses a released surface with no snapshot");
    GpuTexture* g = GpuOf(s);
    if (version->pixels) {
        // A snapshot: what the surface held when the draw was recorded.
        const Converted c = Convert(s, version->pixels, version->has_color_key, version->color_key);
        g_ctx->UpdateSubresource(g->texture, 0, nullptr, c.bgra, s->width * 4, 0);
        PutStp(g, s, c.stp);
        s->dirty = s->pixels != nullptr;   // the live pixels come next, if there are any
    } else if (s->dirty) {
        const Converted c = Convert(s, s->pixels, s->has_color_key, s->color_key);
        g_ctx->UpdateSubresource(g->texture, 0, nullptr, c.bgra, s->width * 4, 0);
        PutStp(g, s, c.stp);
        s->dirty = false;
    }
    return g;
}

// --- the frame -------------------------------------------------------------------------------

// DIV-0125: copies the picture's (x, y, w, h), in game pixels, from the
// target into grab slot `slot` at the target's scale - the view's columns
// moved by the wide pad, so a rectangle reaching into a side band takes the
// band's picture. What lies outside the target is left transparent black.
void Grab(const Command& c) {
    if (c.grab_slot >= static_cast<U>(fb_grab::kSlots)) bof3::Fatal("render: grab slot %u", c.grab_slot);
    GrabSlot& g = g_grab_slots[c.grab_slot];
    const int k = static_cast<int>(g_scale);
    const U w = static_cast<U>(c.grab_w * k), h = static_cast<U>(c.grab_h * k);
    if (!g.texture || g.width != w || g.height != h) {
        Release(g.rtv);
        Release(g.srv);
        Release(g.texture);
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = w;
        d.Height = h;
        d.MipLevels = 1;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        Check(g_device->CreateTexture2D(&d, nullptr, &g.texture), "CreateTexture2D (grab)");
        Check(g_device->CreateShaderResourceView(g.texture, nullptr, &g.srv), "CreateShaderResourceView (grab)");
        Check(g_device->CreateRenderTargetView(g.texture, nullptr, &g.rtv), "CreateRenderTargetView (grab)");
        g.width = w;
        g.height = h;
    }
    // The slot may be bound from the draw before; a copy into a bound resource
    // is what the runtime would unbind anyway.
    ID3D11ShaderResourceView* none = nullptr;
    g_ctx->PSSetShaderResources(1, 1, &none);
    const int x0 = c.grab_x * k + static_cast<int>(g_pad_x), y0 = c.grab_y * k;
    const int x1 = x0 + static_cast<int>(w), y1 = y0 + static_cast<int>(h);
    const int cx0 = x0 < 0 ? 0 : x0, cy0 = y0 < 0 ? 0 : y0;
    const int cx1 = x1 > static_cast<int>(g_target_w) ? static_cast<int>(g_target_w) : x1;
    const int cy1 = y1 > static_cast<int>(g_target_h) ? static_cast<int>(g_target_h) : y1;
    if (cx0 != x0 || cy0 != y0 || cx1 != x1 || cy1 != y1) {
        const float clear[4] = {0, 0, 0, 0};
        g_ctx->ClearRenderTargetView(g.rtv, clear);
    }
    if (cx0 >= cx1 || cy0 >= cy1) return;
    D3D11_BOX box = {static_cast<UINT>(cx0), static_cast<UINT>(cy0), 0, static_cast<UINT>(cx1), static_cast<UINT>(cy1), 1};
    g_ctx->CopySubresourceRegion(g.texture, 0, static_cast<UINT>(cx0 - x0), static_cast<UINT>(cy0 - y0), 0, g_target, 0, &box);
}

// One Draw call in state `s`. The flag word is kSceneShader's `flags`: 1
// textured, 2 colour-key discard, 4 alpha modulate, 8 specular, 16 alpha
// test (`func` a D3DCMP value; 8, ALWAYS, keeps every pixel).
// kSceneShader's DrawConstants; g_cb_draw is made at its size.
struct DrawConstants {
    U flags, ref, func, pad;
    float grab0[4], grab1[4];
    U src_blend, dst_blend, pad2[2];   // DIV-0160 step 3: the draw's D3DBLEND pair, for PSStp
    float grab2[4], grab3[4];          // DIV-0125 amended: the page's second grab (flag 128)
};
static_assert(sizeof(DrawConstants) % 16 == 0, "a constant buffer is a whole number of 16-byte registers");

void Draw(const PipeState& s, U first, U count) {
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
    // texture there. A slot whose grab has not been copied yet (none in any
    // frame so far) has no texture and the draw keeps the page's own texels.
    ID3D11ShaderResourceView* grab_srv = nullptr;
    ID3D11ShaderResourceView* grab_srv2 = nullptr;
    if (s.texture && s.grab_slot && g_grab_slots[s.grab_slot - 1].srv) {
        c.flags |= 32;
        grab_srv = g_grab_slots[s.grab_slot - 1].srv;
        c.grab0[0] = s.grab_off[0];
        c.grab0[1] = s.grab_off[1];
        c.grab0[2] = s.grab_tile[0];
        c.grab0[3] = s.grab_tile[1];
        c.grab1[0] = s.grab_size[0];
        c.grab1[1] = s.grab_size[1];
    }
    if (s.texture && s.grab_slot2 && g_grab_slots[s.grab_slot2 - 1].srv) {   // the page's second grab
        c.flags |= 128;
        grab_srv2 = g_grab_slots[s.grab_slot2 - 1].srv;
        c.grab0[2] = s.grab_tile[0];
        c.grab0[3] = s.grab_tile[1];
        c.grab2[0] = s.grab_off2[0];
        c.grab2[1] = s.grab_off2[1];
        c.grab3[0] = s.grab_size2[0];
        c.grab3[1] = s.grab_size2[1];
    }
    GpuTexture* bound = s.texture ? Bind(s.texture) : nullptr;
    // DIV-0160 step 3: a blended draw of a texture that carries bit 15 blends
    // only its bit-15 texels. Not a draw inside a DIV-0125 grab: the grab's
    // texels are the picture's, whose bit 15 the plane does not hold.
    const bool by_texel = StpBlend() && bound && bound->stp_srv && s.blend_enable && !(c.flags & (32 | 128)) &&
                          StpFactors(s.src_blend, s.dst_blend);
    c.src_blend = s.src_blend;
    c.dst_blend = s.dst_blend;
    PutConstants(g_cb_draw, &c, sizeof c);
    g_ctx->PSSetShader(by_texel ? g_ps_stp : g_ps, nullptr, 0);
    ID3D11ShaderResourceView* srv = bound ? bound->srv : nullptr;
    ID3D11ShaderResourceView* stp_srv = bound ? bound->stp_srv : nullptr;   // DIV-0160's plane, null if none
    g_ctx->PSSetShaderResources(0, 1, &srv);
    g_ctx->PSSetShaderResources(2, 1, &stp_srv);
    g_ctx->PSSetShaderResources(1, 1, &grab_srv);
    g_ctx->PSSetShaderResources(3, 1, &grab_srv2);
    ID3D11SamplerState* grab_sampler = s.point_filter ? g_sampler_present_point : g_sampler_present_linear;
    g_ctx->PSSetSamplers(1, 1, &grab_sampler);
    ID3D11SamplerState* sampler = s.point_filter ? g_sampler_point : g_sampler_linear;
    g_ctx->PSSetSamplers(0, 1, &sampler);
    const float factor[4] = {0, 0, 0, 0};
    g_ctx->OMSetBlendState(by_texel ? g_blend_stp : BlendFor(s.blend_enable, s.src_blend, s.dst_blend), factor, 0xFFFFFFFF);
    g_ctx->IASetPrimitiveTopology(s.topology == 0 ? D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
                                  : s.topology == 1 ? D3D11_PRIMITIVE_TOPOLOGY_LINELIST
                                                    : D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
    g_ctx->Draw(count, first);
}

void RunFrame(Frame& frame) {
    // Vertices, once.
    if (frame.n_vertices > 0) {
        if (frame.n_vertices > g_vertex_capacity) bof3::Fatal("render: %u vertices exceed the buffer", frame.n_vertices);
        D3D11_MAPPED_SUBRESOURCE m;
        Check(g_ctx->Map(g_vertices, 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "Map (vertices)");
        std::memcpy(m.pData, frame.vertices, frame.n_vertices * sizeof(Vertex));
        g_ctx->Unmap(g_vertices, 0);
    }
    const UINT stride = sizeof(Vertex), offset = 0;
    g_ctx->IASetInputLayout(g_layout);
    g_ctx->IASetVertexBuffers(0, 1, &g_vertices, &stride, &offset);
    g_ctx->VSSetShader(g_vs, nullptr, 0);
    g_ctx->PSSetShader(g_ps, nullptr, 0);
    g_ctx->VSSetConstantBuffers(0, 1, &g_cb_frame);
    g_ctx->PSSetConstantBuffers(1, 1, &g_cb_draw);
    g_ctx->RSSetState(g_raster);
    D3D11_VIEWPORT vp = {0, 0, static_cast<float>(g_target_w), static_cast<float>(g_target_h), 0, 1};
    g_ctx->RSSetViewports(1, &vp);
    g_ctx->OMSetRenderTargets(1, &g_target_rtv, nullptr);
    struct {
        float w, h, pad_x, pad_y;
    } fc = {static_cast<float>(g_target_w), static_cast<float>(g_target_h), static_cast<float>(g_pad_x), 0};
    PutConstants(g_cb_frame, &fc, sizeof fc);

    // Consecutive draws in one state merge into one call.
    bool pending = false;
    PipeState state = {};
    U first = 0, count = 0;
    for (U i = 0; i < frame.n_commands; ++i) {
        const Command& c = frame.commands[i];
        if (c.kind == Cmd::kClear) {
            if (pending) Draw(state, first, count);
            pending = false;
            const float rgba[4] = {((c.color >> 16) & 0xFF) / 255.0f, ((c.color >> 8) & 0xFF) / 255.0f,
                                   (c.color & 0xFF) / 255.0f, 1.0f};
            g_ctx->ClearRenderTargetView(g_target_rtv, rgba);
            continue;
        }
        if (c.kind == Cmd::kGrab) {   // DIV-0125: the picture so far, before the draws after it
            if (pending) Draw(state, first, count);
            pending = false;
            Grab(c);
            continue;
        }
        if (pending && SameState(state, c.state) && first + count == c.first) {
            count += c.count;
            continue;
        }
        if (pending) Draw(state, first, count);
        state = c.state;
        first = c.first;
        count = c.count;
        pending = true;
    }
    if (pending) Draw(state, first, count);
    ID3D11ShaderResourceView* none = nullptr;
    g_ctx->PSSetShaderResources(0, 1, &none);
    g_ctx->PSSetShaderResources(1, 1, &none);
}

// The swap chain's buffers at the client's size now, into *cw and *ch. False
// when there is nothing to show.
bool WindowBuffers(U* cw, U* ch) {
    // The window may already be destroyed: WM_DESTROY arrives through the
    // loop's DispatchMessage, and the frame in flight still presents after
    // it. Its client size then fails (an unchecked RECT once reached
    // ResizeBuffers as E_INVALIDARG; render_window.h logs why). Nothing to show.
    if (!WindowClientSize(g_opt.hwnd, cw, ch)) return false;
    if (*cw == 0 || *ch == 0) return false;   // minimised: nothing to show
    if (*cw != g_window_w || *ch != g_window_h) {
        Release(g_window_rtv);
        g_ctx->OMSetRenderTargets(0, nullptr, nullptr);
        Check(g_swap->ResizeBuffers(0, *cw, *ch, DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers");
        MakeWindowTarget();
        g_window_w = *cw;
        g_window_h = *ch;
    }
    return true;
}

// The overlay (render_common.h): each item's picture in a texture of its
// slot, drawn on `out` as one quad by the present's shaders, mixed by the
// blend factor. After the picture and its look, before the present.
struct OverlayTexture {
    ID3D11Texture2D* texture;
    ID3D11ShaderResourceView* srv;
    U w, h, version;
};
OverlayTexture g_overlay_tex[kOverlaySlots];
ID3D11BlendState* g_blend_overlay;

void DrawOverlay(ID3D11RenderTargetView* out, U cw, U ch, const PictureRect& r) {
    OverlayItem items[kOverlaySlots];
    const U n = OverlayItems(cw, ch, r, items);
    bool set = false;
    for (U i = 0; i < n; ++i) {
        const OverlayItem& item = items[i];
        if (item.w == 0 || item.h == 0 || !item.bgrx || item.alpha <= 0) continue;
        OverlayTexture& t = g_overlay_tex[i];
        if (!t.texture || t.w != item.w || t.h != item.h) {
            Release(t.srv);
            Release(t.texture);
            D3D11_TEXTURE2D_DESC d = {};
            d.Width = item.w;
            d.Height = item.h;
            d.MipLevels = 1;
            d.ArraySize = 1;
            d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            Check(g_device->CreateTexture2D(&d, nullptr, &t.texture), "CreateTexture2D (overlay)");
            Check(g_device->CreateShaderResourceView(t.texture, nullptr, &t.srv), "CreateShaderResourceView (overlay)");
            t.w = item.w;
            t.h = item.h;
            t.version = item.version - 1;   // not this one: loaded below
        }
        if (t.version != item.version) {
            g_ctx->UpdateSubresource(t.texture, 0, nullptr, item.bgrx, item.w * 4, 0);
            t.version = item.version;
        }
        if (!set) {
            set = true;
            if (!g_blend_overlay) {
                D3D11_BLEND_DESC d = {};
                d.RenderTarget[0].BlendEnable = TRUE;
                d.RenderTarget[0].SrcBlend = D3D11_BLEND_BLEND_FACTOR;
                d.RenderTarget[0].DestBlend = D3D11_BLEND_INV_BLEND_FACTOR;
                d.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
                d.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
                d.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
                d.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
                d.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
                Check(g_device->CreateBlendState(&d, &g_blend_overlay), "CreateBlendState (overlay)");
            }
            g_ctx->OMSetRenderTargets(1, &out, nullptr);
            g_ctx->RSSetState(nullptr);
            g_ctx->IASetInputLayout(nullptr);
            g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            g_ctx->VSSetShader(g_present_vs, nullptr, 0);
            g_ctx->PSSetShader(g_present_ps, nullptr, 0);
            g_ctx->PSSetSamplers(0, 1, &g_sampler_present_point);   // one texel a pixel
        }
        const float a = item.alpha > 1 ? 1 : item.alpha;
        const float factor[4] = {a, a, a, a};
        g_ctx->OMSetBlendState(g_blend_overlay, factor, 0xFFFFFFFF);
        const D3D11_VIEWPORT vp = {static_cast<float>(item.x), static_cast<float>(item.y), static_cast<float>(item.w),
                                   static_cast<float>(item.h), 0, 1};
        g_ctx->RSSetViewports(1, &vp);
        g_ctx->PSSetShaderResources(0, 1, &t.srv);
        g_ctx->Draw(4, 0);
    }
    if (set) {
        ID3D11ShaderResourceView* none = nullptr;
        g_ctx->PSSetShaderResources(0, 1, &none);
        const float factor[4] = {0, 0, 0, 0};
        g_ctx->OMSetBlendState(g_blend_off, factor, 0xFFFFFFFF);
    }
}

// BOF3X_SHOT_PICTURE: the picture just drawn into g_shown, copied to the back
// buffer for the present.
void ShownToWindow() {
    if (!g_shot_picture) return;
    g_ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ID3D11Texture2D* back = nullptr;
    Check(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)), "GetBuffer (the picture shown)");
    g_ctx->CopyResource(back, g_shown);
    Release(back);
}

void Show(bool in_between) {
    U cw = 0, ch = 0;
    if (!WindowBuffers(&cw, &ch)) {
        g_shown_stale = g_shot_picture;
        return;
    }
    g_shown_stale = false;
    const PictureRect r = PresentRect(cw, ch, g_target_w, g_target_h, g_opt.snap);   // DIV-0042
    ID3D11RenderTargetView* out = g_window_rtv;
    if (g_shot_picture) {
        if (!g_shown || g_shown_w != cw || g_shown_h != ch) {
            Release(g_shown_rtv);
            Release(g_shown);
            D3D11_TEXTURE2D_DESC d = {};
            d.Width = cw;
            d.Height = ch;
            d.MipLevels = 1;
            d.ArraySize = 1;
            d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;   // the swap chain's (MakeDevice)
            d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_RENDER_TARGET;
            Check(g_device->CreateTexture2D(&d, nullptr, &g_shown), "CreateTexture2D (the picture shown)");
            Check(g_device->CreateRenderTargetView(g_shown, nullptr, &g_shown_rtv), "CreateRenderTargetView (the picture shown)");
            g_shown_w = cw;
            g_shown_h = ch;
        }
        out = g_shown_rtv;
    }
    const float black[4] = {0, 0, 0, 1};
    g_ctx->ClearRenderTargetView(out, black);
    g_ctx->OMSetRenderTargets(1, &out, nullptr);
    D3D11_VIEWPORT vp = {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h), 0, 1};
    g_ctx->RSSetViewports(1, &vp);
    const float factor[4] = {0, 0, 0, 0};
    g_ctx->OMSetBlendState(g_blend_off, factor, 0xFFFFFFFF);
    const double step = (in_between || g_last_in_between) ? 0.5 : 1.0;
    g_last_in_between = in_between;
    g_picture_time += step;
    if (g_look == Look::kSatpixie) {
        SatpixieDraw(g_ctx, g_target_srv, out, vp, g_picture_time);
        DrawOverlay(out, cw, ch, r);
        ShownToWindow();
        const HRESULT hr = g_swap->Present(g_opt.vsync ? 1 : 0, 0);
        if (FAILED(hr) && hr != DXGI_STATUS_OCCLUDED) Check(hr, "Present");
        return;
    }
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    g_ctx->VSSetShader(g_present_vs, nullptr, 0);
    g_ctx->PSSetShader(g_present_ps, nullptr, 0);
    g_ctx->PSSetShaderResources(0, 1, &g_target_srv);
    ID3D11SamplerState* sampler = g_opt.point_filter ? g_sampler_present_point : g_sampler_present_linear;
    g_ctx->PSSetSamplers(0, 1, &sampler);
    g_ctx->Draw(4, 0);
    ID3D11ShaderResourceView* none = nullptr;
    g_ctx->PSSetShaderResources(0, 1, &none);
    DrawOverlay(out, cw, ch, r);
    ShownToWindow();
    const HRESULT hr = g_swap->Present(g_opt.vsync ? 1 : 0, 0);
    if (FAILED(hr) && hr != DXGI_STATUS_OCCLUDED) Check(hr, "Present");
}

}  // namespace

const char* SceneHlsl() { return kSceneShader; }
const char* PresentHlsl() { return kPresentShader; }

namespace {
D3D_FEATURE_LEVEL g_level;   // the device's, for InitOnFiber's line

// The device, its swap chain on options.hwnd, and the window's target.
void MakeDevice(const Options& options) {
#ifndef _WIN32
    // DXVK-native picks its window layer by DXVK_WSI_DRIVER and makes no
    // DXGI factory while it is unset (measured, b1a1c99a: "DXVK_WSI_DRIVER
    // environment variable unset", then E_FAIL). The window is SDL3's
    // (render_window.h); a value the player set is left as it is.
    {
        char wsi[16];
        if (bof3::os::GetEnv("DXVK_WSI_DRIVER", wsi, sizeof wsi) == 0) {
            if (!bof3::os::SetEnv("DXVK_WSI_DRIVER", "SDL3")) bof3::Fatal("render: DXVK_WSI_DRIVER could not be set");
            bof3::Log("render: DXVK_WSI_DRIVER=SDL3 (unset: the window is SDL3's)");
        } else {
            bof3::Log("render: DXVK_WSI_DRIVER=%s, as set", wsi);
        }
        // DXVK writes bof3x_d3d11.log and bof3x_dxgi.log into the working
        // folder, which is the game's (measured: one in the install), where
        // nothing of ours may write. Beside the program and bof3x.log
        // instead, unless the player chose a folder.
        char where[16];
        std::string self;
        if (bof3::os::GetEnv("DXVK_LOG_PATH", where, sizeof where) == 0 && bof3::os::ExecutablePath(&self)) {
            const std::size_t slash = self.rfind('/');
            if (slash != std::string::npos) {
                const std::string dir = self.substr(0, slash);
                if (!bof3::os::SetEnv("DXVK_LOG_PATH", dir.c_str())) bof3::Fatal("render: DXVK_LOG_PATH could not be set");
                bof3::Log("render: DXVK_LOG_PATH=%s (unset: DXVK's logs beside the program, not in the game's folder)", dir.c_str());
            }
        }
    }
#endif
    DXGI_SWAP_CHAIN_DESC sd = {};
    // BOF3X_SWAP picks the swap effect by its first letter: f FLIP_DISCARD
    // (two buffers), s SEQUENTIAL, anything else or unset DISCARD (one buffer,
    // docs/render-backend.md section 3).
    char swap[16] = "discard";
    bof3::os::GetEnv("BOF3X_SWAP", swap, sizeof swap);
    const bool flip = swap[0] == 'f', sequential = swap[0] == 's';
    sd.BufferCount = flip ? 2 : 1;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = static_cast<HWND>(SwapChainWindow(options.hwnd));
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = flip ? DXGI_SWAP_EFFECT_FLIP_DISCARD : sequential ? DXGI_SWAP_EFFECT_SEQUENTIAL : DXGI_SWAP_EFFECT_DISCARD;
    bof3::Log("render: swap effect %s", swap);
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    if (bof3::os::GetEnv("BOF3X_D3D_DEBUG", nullptr, 0) > 0) flags |= D3D11_CREATE_DEVICE_DEBUG;
    g_stp_view = bof3::os::GetEnv("BOF3X_STPVIEW", nullptr, 0) > 0;   // diagnostic (DIV-0160's plane)
    g_shot_picture = bof3::os::GetEnv("BOF3X_SHOT_PICTURE", nullptr, 0) > 0;
    if (g_shot_picture) bof3::Log("render: BOF3X_SHOT_PICTURE: a saved frame is the picture the window shows, not the target");
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 3,
                                               D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &got, &g_ctx);
    if (FAILED(hr) && (flags & D3D11_CREATE_DEVICE_DEBUG)) {
        bof3::Log("render: no debug layer (0x%08lX), retrying without", static_cast<unsigned long>(static_cast<std::uint32_t>(hr)));
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 3,
                                           D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &got, &g_ctx);
    }
    Check(hr, "D3D11CreateDeviceAndSwapChain");
    g_level = got;
    IDXGIDevice* dxgi_device = nullptr;
    if (SUCCEEDED(g_device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi_device)))) {
        IDXGIAdapter* adapter = nullptr;
        if (SUCCEEDED(dxgi_device->GetAdapter(&adapter))) {
            IDXGIFactory* factory = nullptr;
            if (SUCCEEDED(adapter->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&factory)))) {
                // The game's WndProc owns Alt+Enter and the window's size.
                factory->MakeWindowAssociation(static_cast<HWND>(SwapChainWindow(options.hwnd)),
                                               DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
                factory->Release();
            }
            adapter->Release();
        }
        dxgi_device->Release();
    }
    // Unchecked, as it always was: a window gone before the first present
    // leaves 0 x 0 here, and the first Show answers it.
    WindowClientSize(options.hwnd, &g_window_w, &g_window_h);
    MakeWindowTarget();
}

#ifndef _WIN32
// The movies' picture (PresentMovie): a texture of the movie's size, made at
// the first frame, released when the set-up takes the device over.
ID3D11Texture2D* g_movie;
ID3D11ShaderResourceView* g_movie_srv;
U g_movie_w, g_movie_h;
#endif

void InitOnFiber(const Options& options) {
    FpuGuard fpu;
#ifndef _WIN32
    // The movies made the device and its swap chain on this system
    // (PresentMovie): kept, on the window they were made on, and the rest
    // made here as on Windows.
    if (g_device) {
        if (SwapChainWindow(options.hwnd) != SwapChainWindow(g_opt.hwnd))
            bof3::Fatal("render: the set-up's window %p is not the one the movies' device was made on (%p)", options.hwnd,
                        g_opt.hwnd);
        // The movies' own objects; the rest of this function makes the
        // set-up's, the present's among them, as on Windows.
        Release(g_movie_srv);
        Release(g_movie);
        g_movie_w = g_movie_h = 0;
        Release(g_present_vs);
        Release(g_present_ps);
        Release(g_sampler_present_point);
        Release(g_sampler_present_linear);
        Release(g_blend_off);
        g_opt = options;
        bof3::Log("render: the device and swap chain the movies made are kept (window %u x %u); the set-up makes the rest",
                  g_window_w, g_window_h);
    } else {
        g_opt = options;
        MakeDevice(options);
    }
#else
    g_opt = options;
    MakeDevice(options);
#endif
    g_pad_x = options.pad_x * options.scale;
    g_scale = options.scale;
    MakeTarget((options.logical_w + 2 * options.pad_x) * options.scale, options.logical_h * options.scale);
    ReadPixelOffset();

    if (!g_compile_at_start) {
        CheckShaderSource("scene", kSceneShader, bof3::shaders::kSceneSourceSha256);
        CheckShaderSource("present", kPresentShader, bof3::shaders::kPresentSourceSha256);
        bof3::Log("render: shaders from the build's bytecode (tools/compile_shaders.py); nothing compiled at start-up");
    }
    Code vs = Shader(kSceneShader, "VS", "vs_4_0", bof3::shaders::kSceneVS);
    Code ps = Shader(kSceneShader, "PS", "ps_4_0", bof3::shaders::kScenePS);
    Check(g_device->CreateVertexShader(vs.data, vs.size, nullptr, &g_vs), "CreateVertexShader");
    Check(g_device->CreatePixelShader(ps.data, ps.size, nullptr, &g_ps), "CreatePixelShader");
    {
        // DIV-0160 step 3: the draw by texel. Dual-source blending is core
        // from feature level 10_0, the lowest this device is made at.
        Code ps_stp = Shader(kSceneShader, "PSStp", "ps_4_0", bof3::shaders::kScenePSStp);
        Check(g_device->CreatePixelShader(ps_stp.data, ps_stp.size, nullptr, &g_ps_stp), "CreatePixelShader (PSStp)");
        ps_stp.Done();
        D3D11_BLEND_DESC b = {};
        b.RenderTarget[0].BlendEnable = TRUE;
        b.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC1_ALPHA;
        b.RenderTarget[0].DestBlend = D3D11_BLEND_SRC1_COLOR;
        b.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        b.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;   // the alpha channel as BlendFor writes it
        b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
        b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        b.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        Check(g_device->CreateBlendState(&b, &g_blend_stp), "CreateBlendState (bit 15)");
    }
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 1, DXGI_FORMAT_B8G8R8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    Check(g_device->CreateInputLayout(layout, 4, vs.data, vs.size, &g_layout), "CreateInputLayout");
    vs.Done();
    ps.Done();
    Code pvs = Shader(kPresentShader, "VS", "vs_4_0", bof3::shaders::kPresentVS);
    Code pps = Shader(kPresentShader, "PS", "ps_4_0", bof3::shaders::kPresentPS);
    Check(g_device->CreateVertexShader(pvs.data, pvs.size, nullptr, &g_present_vs), "CreateVertexShader (present)");
    Check(g_device->CreatePixelShader(pps.data, pps.size, nullptr, &g_present_ps), "CreatePixelShader (present)");
    pvs.Done();
    pps.Done();

    const Frame& frame = CurrentFrame();
    g_vertex_capacity = frame.max_vertices;
    D3D11_BUFFER_DESC vb = {};
    vb.ByteWidth = g_vertex_capacity * sizeof(Vertex);
    vb.Usage = D3D11_USAGE_DYNAMIC;
    vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    Check(g_device->CreateBuffer(&vb, nullptr, &g_vertices), "CreateBuffer (vertices)");
    g_cb_frame = MakeConstants(16);
    g_cb_draw = MakeConstants(sizeof(DrawConstants));
    g_sampler_point = MakeSampler(true, false);
    g_sampler_linear = MakeSampler(false, false);
    g_sampler_present_point = MakeSampler(true, true);
    g_sampler_present_linear = MakeSampler(false, true);
    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = FALSE;
    Check(g_device->CreateRasterizerState(&rs, &g_raster), "CreateRasterizerState");
    D3D11_BLEND_DESC off = {};
    off.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    Check(g_device->CreateBlendState(&off, &g_blend_off), "CreateBlendState (off)");
    g_look = LookWanted();
    if (g_look == Look::kSatpixie) SatpixieInit(g_device, g_target_w, g_target_h, options.scale);

    bof3::Log("render: Direct3D 11 feature level 0x%X, window %u x %u, target %u x %u (view %u x %u at %u, %u columns a side), present %s",
              g_level, g_window_w, g_window_h, g_target_w, g_target_h, options.logical_w, options.logical_h, options.scale,
              options.pad_x, options.point_filter ? "point" : "linear");
    bof3::Log("DIV-0042    present: %s", options.snap ? "whole multiples of the picture" : "the picture fitted to the client");
    render::live::Started(options.point_filter, g_look == Look::kSatpixie);
}

// The filter and the look chosen during play (live_look.h), at the start of
// each present: the present pass's sampler, and SatPixie made or remade on
// its first picture after it is chosen.
void FollowLiveLook() {
    g_opt.point_filter = render::live::PresentPointFilter();
    const Look want = render::live::PresentSatpixie() ? Look::kSatpixie : Look::kClean;
    if (want == g_look) return;
    if (want == Look::kSatpixie) SatpixieStart(g_device, g_ctx, g_target_w, g_target_h, g_scale);
    g_look = want;
}

// --- the fiber ----------------------------------------------------------------------------
//
// The game calls the present from inside a cooperative task, on one of its
// 16 KB stacks (docs/SCAFFOLDING.md section 3) - and those stacks are carved
// out of the main thread's own stack, so the TEB's bounds do not tell them
// apart. A DXGI present wants far more than 16 KB (the first attempt ran off
// the task's stack into the scheduler's records, docs/render-backend.md
// section 5). So every entry into Direct3D runs on a stack of its own, 1 MB
// (os/own_stack.h; on Windows a fiber, 256 KB committed): the game thread
// is made a fiber at the first call and stays one, switches to the render
// stack for the length of the call, and gets its own context back exactly as
// it left it - the game's esp swapping is untouched, because the switch saves
// and restores esp like any other register. The render stack keeps its own
// x87 control word across calls, as the fiber's float switch always kept it.

bof3::os::OwnStack g_render_stack{{256 * 1024, 1024 * 1024, false, false}};
const bof3::os::OwnStack* g_render_fiber;   // the render stack, once the first call made it (SaveFrame asks)
enum class Job {
    kNone, kInit, kPresent, kSave,
#ifndef _WIN32
    kMovie,   // PresentMovie: Windows draws its movies with GDI (fmv_play_win32.cpp)
#endif
};
Job g_job;
Frame* g_job_frame;
bool g_job_in_between;   // PROTOTYPE (interp.h)
const Options* g_job_options;
const wchar_t* g_job_path;
bool g_job_ok;
#ifndef _WIN32
const MoviePicture* g_job_movie;
bool MovieOnFiber(const MoviePicture& picture);
#endif

void InitOnFiber(const Options& options);
void PresentOnFiber(Frame& frame);
bool SaveOnFiber(const wchar_t* path);

void RenderJob(void*) {
    switch (g_job) {
    case Job::kInit: InitOnFiber(*g_job_options); break;
    case Job::kPresent: PresentOnFiber(*g_job_frame); break;
    case Job::kSave: g_job_ok = SaveOnFiber(g_job_path); break;
#ifndef _WIN32
    case Job::kMovie: g_job_ok = MovieOnFiber(*g_job_movie); break;
#endif
    case Job::kNone: break;
    }
    g_job = Job::kNone;
}

// Runs `job` on the render stack and returns when it is done. A call from
// the render stack itself (the rescale hook, say) is refused by the seam: it
// would switch to the running stack and overwrite g_job.
void RunOnFiber(Job job) {
    g_render_fiber = &g_render_stack;
    g_job = job;
    const bof3::os::OwnStackResult r = g_render_stack.Run(&RenderJob, nullptr);
    if (r != bof3::os::OwnStackResult::Done)
        bof3::Fatal("render: %s, error %u", bof3::os::OwnStackFailure(r), bof3::os::LastError());
}

}  // namespace

void PresentFrame(Frame& frame) {
    if (bof3::os::ThreadId() != g_main_thread) bof3::Fatal("render: the present on thread %u, not the game's", bof3::os::ThreadId());
    g_job_frame = &frame;
    RunOnFiber(Job::kPresent);
}

// PROTOTYPE (interp.h).
void PresentInBetweenFrame(Frame& frame) {
    if (bof3::os::ThreadId() != g_main_thread) bof3::Fatal("render: the in-between present on thread %u, not the game's", bof3::os::ThreadId());
    g_job_frame = &frame;
    g_job_in_between = true;
    RunOnFiber(Job::kPresent);
    g_job_in_between = false;
}

namespace {
// DIV-0042: the target remade at the scale RequestScale asked for. After the
// present, so the frame just drawn was recorded and run at one size; before
// the game builds the next, whose draw handlers read the scale the hook now
// writes (every reader of D3d_ScaleX/Y is in 0x59F680..0x5A5500, the OT walk
// inside the present - image scan 2026-09-23).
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
    if (g_look == Look::kSatpixie) SatpixieResize(g_device, g_target_w, g_target_h, k);
    bof3::Log("DIV-0042    target %u x %u at scale %u", g_target_w, g_target_h, k);
    if (g_rescale_hook) g_rescale_hook(k);
}

void PresentOnFiber(Frame& frame) {
    FpuGuard fpu;
    FollowLiveLook();
    RunFrame(frame);
    Show(g_job_in_between);
    // PROTOTYPE (interp.h): an in-between picture is the frame still to be
    // presented, so its surfaces and the target's size stay as they are.
    if (g_job_in_between) return;
    // After the frame: a surface released since the last present may have
    // draws in this one, through its snapshot, and needs its GPU object
    // until they have run.
    SweepReleased();
    ApplyPendingScale();
}
}  // namespace

// --- public ----------------------------------------------------------------------------------

void Init(const Options& options) {
    g_main_thread = bof3::os::ThreadId();
    g_job_options = &options;
    RunOnFiber(Job::kInit);
    SetPresentHook(&PresentFrame);
    SetInBetweenHook(&PresentInBetweenFrame);
}

namespace {
// The target read back through a staging copy and written as a BMP
// (render_common.h WriteBmp).
bool SaveTexture(ID3D11Texture2D* texture, const std::filesystem::path& path) {
    D3D11_TEXTURE2D_DESC d = {};
    texture->GetDesc(&d);
    if (!g_staging || g_staging_w != d.Width || g_staging_h != d.Height ||
        g_staging_format != static_cast<U>(d.Format)) {
      Release(g_staging);
      g_staging_w = g_staging_h = g_staging_format = 0;
      d.Usage = D3D11_USAGE_STAGING;
      d.BindFlags = 0;
      d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
      d.MiscFlags = 0;
      if (FAILED(g_device->CreateTexture2D(&d, nullptr, &g_staging))) {
        bof3::Log("render: SaveFrame: no staging texture");
        return false;
      }
      g_staging_w = d.Width;
      g_staging_h = d.Height;
      g_staging_format = static_cast<U>(d.Format);
    }
    g_ctx->CopyResource(g_staging, texture);
    D3D11_MAPPED_SUBRESOURCE m = {};
    if (FAILED(g_ctx->Map(g_staging, 0, D3D11_MAP_READ, 0, &m))) {
      bof3::Log("render: SaveFrame: Map failed");
      return false;
    }
    const bool ok = WriteBmp(path, static_cast<const unsigned char*>(m.pData), d.Width, d.Height, m.RowPitch);
    g_ctx->Unmap(g_staging, 0);
    return ok;
}

bool SaveOnFiber(const wchar_t* path) {
    FpuGuard fpu;
    if (!g_target) return false;
    if (g_shot_picture && g_shown) {
        if (g_shown_stale && !g_shown_stale_said) {
            g_shown_stale_said = true;
            bof3::Log("render: BOF3X_SHOT_PICTURE: the last present showed nothing (the window minimised or gone): this saved "
                      "frame and any other until a picture is shown is the last one shown, not the frame's (said once)");
        }
        return SaveTexture(g_shown, std::filesystem::path(path));
    }
    return SaveTexture(g_target, std::filesystem::path(path));
}

#ifndef _WIN32
// The movie's frame into its texture: remade when the movie's size changes,
// with every mip level when the picture is a fit (GenerateMips: each level
// the average of the one above, so a smaller fit samples an average, as
// GDI's HALFTONE gave on Windows; a larger fit is bilinear), one level for a
// whole multiple, which the point sampler repeats pixel for pixel.
void MovieTexture(const MoviePicture& m) {
    D3D11_TEXTURE2D_DESC have = {};
    if (g_movie) g_movie->GetDesc(&have);
    const U levels = m.whole ? 1 : 0;   // 0: the whole chain
    if (!g_movie || g_movie_w != m.width || g_movie_h != m.height || (have.MipLevels == 1) != m.whole) {
        Release(g_movie_srv);
        Release(g_movie);
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = m.width;
        d.Height = m.height;
        d.MipLevels = levels;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (m.whole ? 0u : static_cast<U>(D3D11_BIND_RENDER_TARGET));
        d.MiscFlags = m.whole ? 0u : static_cast<U>(D3D11_RESOURCE_MISC_GENERATE_MIPS);
        Check(g_device->CreateTexture2D(&d, nullptr, &g_movie), "CreateTexture2D (movie)");
        Check(g_device->CreateShaderResourceView(g_movie, nullptr, &g_movie_srv), "CreateShaderResourceView (movie)");
        g_movie_w = m.width;
        g_movie_h = m.height;
        bof3::Log("render: the movie's texture %u x %u, %s", m.width, m.height,
                  m.whole ? "one level, drawn by the point sampler (a whole multiple)" : "every mip level, drawn linear (a fit)");
    }
    g_ctx->UpdateSubresource(g_movie, 0, nullptr, m.pixels, m.width * 4, 0);
    if (!m.whole) g_ctx->GenerateMips(g_movie_srv);
}

bool MovieOnFiber(const MoviePicture& m) {
    FpuGuard fpu;
    if (!g_device) {
        Options early = {};
        early.hwnd = m.window;
        early.vsync = PresentAsked() == Present::kVsync;   // as ReadOptions reads it (d3d.cpp)
        g_opt = early;
        MakeDevice(early);
        const float black[4] = {0, 0, 0, 1};
        g_ctx->ClearRenderTargetView(g_window_rtv, black);
        Code pvs = Shader(kPresentShader, "VS", "vs_4_0", bof3::shaders::kPresentVS);
        Code pps = Shader(kPresentShader, "PS", "ps_4_0", bof3::shaders::kPresentPS);
        CheckShaderSource("present", kPresentShader, bof3::shaders::kPresentSourceSha256);
        Check(g_device->CreateVertexShader(pvs.data, pvs.size, nullptr, &g_present_vs), "CreateVertexShader (present)");
        Check(g_device->CreatePixelShader(pps.data, pps.size, nullptr, &g_present_ps), "CreatePixelShader (present)");
        pvs.Done();
        pps.Done();
        g_sampler_present_point = MakeSampler(true, true);
        g_sampler_present_linear = MakeSampler(false, true);
        D3D11_BLEND_DESC off = {};
        off.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        Check(g_device->CreateBlendState(&off, &g_blend_off), "CreateBlendState (off)");
        bof3::Log("render: Direct3D 11 feature level 0x%X on the window %u x %u, brought up for the movies (the owner's "
                  "call of 2026-11-19: the renderer before the movies on this system); the set-up makes the rest",
                  g_level, g_window_w, g_window_h);
    }
    if (SwapChainWindow(m.window) != SwapChainWindow(g_opt.hwnd))
        bof3::Fatal("render: a movie on window %p, the device's is %p", m.window, g_opt.hwnd);
    U cw = 0, ch = 0;
    if (!WindowBuffers(&cw, &ch)) return true;   // gone or minimised: nothing to show, as Show
    MovieTexture(m);
    const float black[4] = {0, 0, 0, 1};
    g_ctx->ClearRenderTargetView(g_window_rtv, black);
    g_ctx->OMSetRenderTargets(1, &g_window_rtv, nullptr);
    const D3D11_VIEWPORT vp = {static_cast<float>(m.left), static_cast<float>(m.top), static_cast<float>(m.dest_w),
                               static_cast<float>(m.dest_h), 0, 1};
    g_ctx->RSSetViewports(1, &vp);
    const float factor[4] = {0, 0, 0, 0};
    g_ctx->OMSetBlendState(g_blend_off, factor, 0xFFFFFFFF);
    g_ctx->RSSetState(nullptr);
    g_ctx->IASetInputLayout(nullptr);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    g_ctx->VSSetShader(g_present_vs, nullptr, 0);
    g_ctx->PSSetShader(g_present_ps, nullptr, 0);
    g_ctx->PSSetShaderResources(0, 1, &g_movie_srv);
    ID3D11SamplerState* sampler = m.whole ? g_sampler_present_point : g_sampler_present_linear;
    g_ctx->PSSetSamplers(0, 1, &sampler);
    g_ctx->Draw(4, 0);
    ID3D11ShaderResourceView* none = nullptr;
    g_ctx->PSSetShaderResources(0, 1, &none);
    bool ok = true;
    if (m.shot) {
        ID3D11Texture2D* back = nullptr;
        Check(g_swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)), "GetBuffer (movie shot)");
        ok = SaveTexture(back, std::filesystem::path(m.shot));
        Release(back);
    }
    const HRESULT hr = g_swap->Present(g_opt.vsync ? 1 : 0, 0);
    if (FAILED(hr) && hr != DXGI_STATUS_OCCLUDED) Check(hr, "Present (movie)");
    return ok;
}
#endif
}  // namespace

#ifndef _WIN32
bool PresentMovie(const MoviePicture& picture) {
    if (g_device && bof3::os::ThreadId() != g_main_thread)
        bof3::Fatal("render: a movie's present on thread %u, not the game's", bof3::os::ThreadId());
    g_main_thread = bof3::os::ThreadId();
    g_job_movie = &picture;
    g_job_ok = false;
    RunOnFiber(Job::kMovie);
    return g_job_ok;
}
#endif

bool SaveFrame(const wchar_t* path) {
    if (!g_render_fiber || !g_device) return false;
    if (bof3::os::ThreadId() != g_main_thread) bof3::Fatal("render: SaveFrame on thread %u, not the game's", bof3::os::ThreadId());
    g_job_path = path;
    g_job_ok = false;
    RunOnFiber(Job::kSave);
    return g_job_ok;
}

void SweepReleased() {
    U n;
    Surface* const* all = AllSurfaces(&n);
    for (U i = 0; i < n; ++i)
      if (all[i]->refs == 0 && all[i]->gpu) FreeGpu(all[i]);
}

U TargetWidth() { return g_target_w; }
U TargetScale() { return g_scale; }

void RequestScale(U k) {
    if (k < 1 || k > 8) bof3::Fatal("render: RequestScale(%u)", k);
    g_pending_scale = k;
}

void RequestPad(U pad_x) { g_pending_pad = pad_x; }

void SetRescaleHook(void (*hook)(U)) { g_rescale_hook = hook; }
U TargetHeight() { return g_target_h; }

}  // namespace render::d3d11

namespace render {
#ifdef _WIN32
// render_window.h on Windows: the HWND the set-up handed, and its client
// rectangle. On Linux the SDL window code defines both (render_window.h).
void* SwapChainWindow(void* window) { return window; }

bool WindowClientSize(void* window, U* w, U* h) {
    *w = 0;
    *h = 0;
    RECT client = {};
    if (!GetClientRect(static_cast<HWND>(window), &client)) {
        bof3::Log("render: GetClientRect failed, error %u - window gone, nothing shown", bof3::os::LastError());
        return false;
    }
    *w = static_cast<U>(client.right - client.left);
    *h = static_cast<U>(client.bottom - client.top);
    return true;
}
#endif

}  // namespace render
