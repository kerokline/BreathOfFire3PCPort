// The GPU probe with no game in it (stage S5a's 5E, docs/sdl-gpu-s4-s5-round.md 3;
// docs/macos-round.md, wave M0, unit M0-g).
//
// SDL's GPU API and the SDL GPU backend's own shader bytes, from the committed
// headers: src/render/shaders_spirv.h (Vulkan) and src/render/shaders_msl.h
// (Metal, tools/compile_shaders_msl.py). The device is asked for as
// render_sdlgpu.cpp's CreateDeviceWith asks (depth clamping declined), the
// pipelines are made as its MakePipeline makes them (depth clip on, no cull,
// the scene's four vertex attributes), and the draws go through each shader:
// the scene's flags (texture, colour key, alpha modulate, specular, alpha
// test, the page grab, the draw by texel in its three forms), lines and
// points, the present (point and linear), the overlay's constant blend, the
// SatPixie look's four passes, a 4,480 x 1,920 target and a mip chain of an odd
// size. Each result is read back and printed as a 64-bit FNV-1a digest, and
// written raw to OUT_DIR so that two machines' pictures can be compared pixel
// by pixel.
//
// The inputs are made up here (a hashed pattern); no game data and no game
// code. The draws are not the game's draws: they exercise the same shaders,
// pipeline states and formats. Two runs that print the same digests computed
// the same bytes.
//
//   gpu_probe [OUT_DIR]          SDL picks the driver (BOF3X_PROBE_DRIVER=vulkan|metal names one)
//
// Under Metal each shader is tried in three forms: `plain` (shaders_msl.h's
// k<Name>), `precise` (k<Name>Precise, every add and multiply an fma that the
// compiler may not fuse) and `pragma` (plain with a math-mode pragma line put
// first; a form Metal's compiler refuses is reported, not fatal). SDL makes
// its Metal library with no compile options (SDL_gpu_metal.m:865,
// `options:nil`), so Metal's default math mode applies to all three.
//
// Build: tools/platform_probe/gpu_probe/CMakeLists.txt (fetches SDL at the
// game's tag). The probe's lines are its answer: a failed step prints why and
// the probe goes on to the next where it can; it ends 0 when it ran to its end.
#include <SDL3/SDL.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "render/shaders_msl.h"
#include "render/shaders_spirv.h"

namespace {

using U = std::uint32_t;

struct Vertex {   // render_shim.h's
    float x, y, z, rhw;
    U diffuse, specular;
    float u, v;
};
struct FrameConstants {
    float target_size[2], view_pad[2];
};
struct DrawConstants {   // render_sdlgpu.cpp's
    U flags, ref, func, factors;
    float grab0[4], grab1[4], grab2[4], grab3[4];
};
struct SatParams {   // satpixie_params.h's
    float source_w, source_h, output_w, output_h;
    float frame_count, acc_modulate, blur_x, blur_y;
    float natural_vision, gamma, ghosting_on, chroma_on;
    float chroma_strength, vignette_on, vignette_aspect, wiggle_toggle;
    float scanroll, overscan_crop, shadow_mask, pad0;
};
static_assert(sizeof(DrawConstants) == 80 && sizeof(SatParams) == 80 && sizeof(Vertex) == 32, "layouts");

constexpr SDL_GPUTextureFormat kFormat = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;

SDL_GPUDevice* g_dev;
std::string g_out;
std::string g_form;
int g_failures;

void Say(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::vprintf(fmt, ap);
    va_end(ap);
    std::fflush(stdout);
}

bool Check(bool ok, const char* what) {
    if (!ok) {
        Say("FAIL %s [%s]: %s\n", what, g_form.c_str(), SDL_GetError());
        ++g_failures;
    }
    return ok;
}

std::uint64_t Fnv(const unsigned char* p, std::size_t n) {
    std::uint64_t h = 1469598103934665603ull;
    for (std::size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

std::uint32_t Hash(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    x ^= x >> 16;
    return x;
}

// --- shaders ---------------------------------------------------------------------------

struct ShaderBytes {
    const char* name;
    SDL_GPUShaderStage stage;
    U samplers, uniforms;
    const unsigned char* spirv;
    std::size_t spirv_size;
    const char* msl;
    const char* msl_precise;
};

#define ROW(Name, stage, samplers, uniforms)                                                                      \
    {#Name, stage, samplers, uniforms, bof3::shaders_spirv::k##Name, sizeof bof3::shaders_spirv::k##Name,          \
     bof3::shaders_msl::k##Name, bof3::shaders_msl::k##Name##Precise}
const ShaderBytes kShaders[] = {   // render_sdlgpu.cpp's kShaders: samplers and uniform blocks
    ROW(SceneVertex, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1),
    ROW(SceneFragment, SDL_GPU_SHADERSTAGE_FRAGMENT, 4, 1),
    ROW(PresentVertex, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0),
    ROW(PresentFragment, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0),
    ROW(SatpixieAccumulate, SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1),
    ROW(SatpixieBlurHoriz, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1),
    ROW(SatpixieBlurVert, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1),
    ROW(SatpixiePicture, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1),
};
#undef ROW
enum { kSceneVs, kSceneFs, kPresentVs, kPresentFs, kSatAcc, kSatBlurH, kSatBlurV, kSatPicture, kShaderCount };

const char kPragma[] = "#pragma METAL fp math_mode(safe)\n";

SDL_GPUShader* MakeShader(int id, SDL_GPUShaderFormat format) {
    const ShaderBytes& s = kShaders[id];
    SDL_GPUShaderCreateInfo info = {};
    std::string text;
    info.format = format;
    info.stage = s.stage;
    info.num_samplers = s.samplers;
    info.num_uniform_buffers = s.uniforms;
    if (format == SDL_GPU_SHADERFORMAT_SPIRV) {
        info.code = s.spirv;
        info.code_size = s.spirv_size;
        info.entrypoint = "main";
    } else {
        text = g_form == "precise" ? s.msl_precise : s.msl;
        if (g_form == "pragma") text = kPragma + text;
        info.code = reinterpret_cast<const Uint8*>(text.c_str());
        info.code_size = text.size();
        info.entrypoint = "main0";
    }
    SDL_GPUShader* shader = SDL_CreateGPUShader(g_dev, &info);
    if (!shader) {
        Say("FAIL shader %s [%s]: %s\n", s.name, g_form.c_str(), SDL_GetError());
        ++g_failures;
    }
    return shader;
}

// --- objects ---------------------------------------------------------------------------

SDL_GPUTexture* MakeTexture(U w, U h, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, U levels) {
    SDL_GPUTextureCreateInfo d = {};
    d.type = SDL_GPU_TEXTURETYPE_2D;
    d.format = format;
    d.usage = usage;
    d.width = w;
    d.height = h;
    d.layer_count_or_depth = 1;
    d.num_levels = levels;
    d.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture* t = SDL_CreateGPUTexture(g_dev, &d);
    char what[96];
    std::snprintf(what, sizeof what, "texture %ux%u levels %u", w, h, levels);
    Check(t != nullptr, what);
    return t;
}

SDL_GPUSampler* MakeSampler(bool point, bool clamp) {   // render_sdlgpu.cpp's
    SDL_GPUSamplerCreateInfo s = {};
    s.min_filter = s.mag_filter = point ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    s.mipmap_mode = point ? SDL_GPU_SAMPLERMIPMAPMODE_NEAREST : SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    s.address_mode_u = s.address_mode_v = s.address_mode_w =
        clamp ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    s.max_lod = 1000.0f;
    SDL_GPUSampler* r = SDL_CreateGPUSampler(g_dev, &s);
    Check(r != nullptr, "sampler");
    return r;
}

SDL_GPUColorTargetBlendState Blend(SDL_GPUBlendFactor src, SDL_GPUBlendFactor dst) {   // render_sdlgpu.cpp's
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

SDL_GPUGraphicsPipeline* MakePipeline(SDL_GPUShader* vs, SDL_GPUShader* fs, bool scene, SDL_GPUPrimitiveType primitive,
                                      const SDL_GPUColorTargetBlendState& blend, const char* what) {
    if (!vs || !fs) return nullptr;
    const SDL_GPUVertexBufferDescription buffer = {0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    const SDL_GPUVertexAttribute attributes[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, x)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, diffuse)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, specular)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, u)},
    };
    SDL_GPUColorTargetDescription target = {};
    target.format = kFormat;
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
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(g_dev, &info);
    char line[96];
    std::snprintf(line, sizeof line, "pipeline %s", what);
    Check(p != nullptr, line);
    return p;
}

// Runs the command buffer to its end.
bool Finish(SDL_GPUCommandBuffer* cmd, const char* what) {
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (!Check(fence != nullptr, what)) return false;
    const bool ok = SDL_WaitForGPUFences(g_dev, true, &fence, 1);
    SDL_ReleaseGPUFence(g_dev, fence);
    return Check(ok, what);
}

void Upload(SDL_GPUTexture* t, U w, U h, U level, const void* bytes, U bpp) {
    SDL_GPUTransferBufferCreateInfo ti = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, w * h * bpp, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g_dev, &ti);
    if (!Check(tb != nullptr, "upload buffer")) return;
    std::memcpy(SDL_MapGPUTransferBuffer(g_dev, tb, false), bytes, w * h * bpp);
    SDL_UnmapGPUTransferBuffer(g_dev, tb);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src = {tb, 0, w, h};
    SDL_GPUTextureRegion dst = {};
    dst.texture = t;
    dst.mip_level = level;
    dst.w = w;
    dst.h = h;
    dst.d = 1;
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);
    Finish(cmd, "upload");
    SDL_ReleaseGPUTransferBuffer(g_dev, tb);
}

// Reads a level back, prints its digest and writes it raw to OUT_DIR/<form>_<name>.raw.
void Digest(SDL_GPUTexture* t, U w, U h, U level, const char* name) {
    if (!t) return;
    const U size = w * h * 4;
    SDL_GPUTransferBufferCreateInfo ti = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g_dev, &ti);
    if (!Check(tb != nullptr, "download buffer")) return;
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src = {};
    src.texture = t;
    src.mip_level = level;
    src.w = w;
    src.h = h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst = {tb, 0, w, h};
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    if (Finish(cmd, "download")) {
        const unsigned char* p = static_cast<const unsigned char*>(SDL_MapGPUTransferBuffer(g_dev, tb, false));
        U nonzero = 0;
        for (U i = 0; i < size; ++i) nonzero += p[i] != 0;
        Say("digest %-8s %-22s %5ux%-5u %016llx  (%u of %u bytes not 0)\n", g_form.c_str(), name, w, h,
            static_cast<unsigned long long>(Fnv(p, size)), nonzero, size);
        if (!g_out.empty()) {
            std::string path = g_out + "/" + g_form + "_" + name + ".raw";
            if (FILE* f = std::fopen(path.c_str(), "wb")) {
                std::fwrite(p, 1, size, f);
                std::fclose(f);
            }
        }
        SDL_UnmapGPUTransferBuffer(g_dev, tb);
    }
    SDL_ReleaseGPUTransferBuffer(g_dev, tb);
}

SDL_GPURenderPass* BeginPass(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* target, bool clear) {
    SDL_GPUColorTargetInfo ct = {};
    ct.texture = target;
    ct.clear_color = {0.0f, 0.0f, 0.0f, 0.0f};
    ct.load_op = clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    return SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
}

// --- the made-up inputs ------------------------------------------------------------------

std::vector<unsigned char> Pattern(U w, U h, U seed) {
    std::vector<unsigned char> px(w * h * 4);
    for (U y = 0; y < h; ++y)
        for (U x = 0; x < w; ++x) {
            const U v = Hash(seed * 0x9E3779B9u + y * 4099u + x);
            unsigned char* p = &px[(y * w + x) * 4];
            p[0] = static_cast<unsigned char>(v);
            p[1] = static_cast<unsigned char>(v >> 8);
            p[2] = static_cast<unsigned char>((x * 255) / (w - 1));
            const U a = (v >> 24) & 3;   // alpha: 0, 255, and two values between
            p[3] = a == 0 ? 0 : a == 1 ? 255 : a == 2 ? 128 : static_cast<unsigned char>(v >> 16);
        }
    return px;
}

Vertex V(float x, float y, float z, float rhw, U diffuse, U specular, float u, float v) {
    return {x, y, z, rhw, diffuse, specular, u, v};
}

// --- the run, in one form ------------------------------------------------------------------

void Run(SDL_GPUShaderFormat format) {
    Say("== form %s\n", g_form.c_str());
    SDL_GPUShader* sh[kShaderCount];
    for (int i = 0; i < kShaderCount; ++i) sh[i] = MakeShader(i, format);

    const SDL_GPUTextureUsageFlags kTarget = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    SDL_GPUTexture* tex = MakeTexture(256, 256, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    SDL_GPUTexture* grab = MakeTexture(64, 32, kFormat, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    SDL_GPUTexture* stp = MakeTexture(256, 256, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    SDL_GPUTexture* scene = MakeTexture(640, 480, kFormat, kTarget, 1);
    if (!tex || !grab || !stp || !scene) return;
    Upload(tex, 256, 256, 0, Pattern(256, 256, 1).data(), 4);
    Upload(grab, 64, 32, 0, Pattern(64, 32, 2).data(), 4);
    {
        std::vector<unsigned char> plane(256 * 256);
        for (U i = 0; i < plane.size(); ++i) plane[i] = (Hash(i * 7 + 3) & 1) ? 255 : 0;
        Upload(stp, 256, 256, 0, plane.data(), 1);
    }
    SDL_GPUSampler* point = MakeSampler(true, true);
    SDL_GPUSampler* linear = MakeSampler(false, true);
    SDL_GPUSampler* wrap = MakeSampler(true, false);

    // The scene's pipelines: render_sdlgpu.cpp's ScenePipe for the modes the draws below take.
    const SDL_GPUColorTargetBlendState none = {};
    SDL_GPUGraphicsPipeline* tri = MakePipeline(sh[kSceneVs], sh[kSceneFs], true, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, none, "scene");
    SDL_GPUGraphicsPipeline* tri_blend = MakePipeline(sh[kSceneVs], sh[kSceneFs], true, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        Blend(SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA), "scene blend 5/6");
    SDL_GPUGraphicsPipeline* tri_add = MakePipeline(sh[kSceneVs], sh[kSceneFs], true, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        Blend(SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE), "scene blend 2/2");
    SDL_GPUGraphicsPipeline* tri_mode3 = MakePipeline(sh[kSceneVs], sh[kSceneFs], true, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        Blend(SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_SRC_ALPHA), "scene by texel, one draw");
    SDL_GPUGraphicsPipeline* lines = MakePipeline(sh[kSceneVs], sh[kSceneFs], true, SDL_GPU_PRIMITIVETYPE_LINELIST, none, "scene lines");
    SDL_GPUGraphicsPipeline* points = MakePipeline(sh[kSceneVs], sh[kSceneFs], true, SDL_GPU_PRIMITIVETYPE_POINTLIST, none, "scene points");
    SDL_GPUGraphicsPipeline* present = MakePipeline(sh[kPresentVs], sh[kPresentFs], false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, none, "present");
    SDL_GPUGraphicsPipeline* overlay = MakePipeline(sh[kPresentVs], sh[kPresentFs], false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        Blend(SDL_GPU_BLENDFACTOR_CONSTANT_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR), "overlay");
    SDL_GPUGraphicsPipeline* sat_acc = MakePipeline(sh[kPresentVs], sh[kSatAcc], false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, none, "SatPixie accumulate");
    SDL_GPUGraphicsPipeline* sat_h = MakePipeline(sh[kPresentVs], sh[kSatBlurH], false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, none, "SatPixie blur h");
    SDL_GPUGraphicsPipeline* sat_v = MakePipeline(sh[kPresentVs], sh[kSatBlurV], false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, none, "SatPixie blur v");
    SDL_GPUGraphicsPipeline* sat_pic = MakePipeline(sh[kPresentVs], sh[kSatPicture], false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, none, "SatPixie picture");

    // The scene's vertices: quads as two triangles, in screen pixels with rhw, D3DCOLOR diffuse and specular.
    std::vector<Vertex> vs;
    auto quad = [&](float x0, float y0, float x1, float y1, float z, float rhw, U c0, U c1, U spec, float u0, float v0,
                    float u1, float v1) {
        vs.push_back(V(x0, y0, z, rhw, c0, spec, u0, v0));
        vs.push_back(V(x1, y0, z, rhw, c1, spec, u1, v0));
        vs.push_back(V(x0, y1, z, rhw, c1, spec, u0, v1));
        vs.push_back(V(x1, y0, z, rhw, c1, spec, u1, v0));
        vs.push_back(V(x1, y1, z, rhw, c0, spec, u1, v1));
        vs.push_back(V(x0, y1, z, rhw, c1, spec, u0, v1));
    };
    struct Draw {
        SDL_GPUGraphicsPipeline* pipe;
        U first, count;
        DrawConstants k;
    };
    std::vector<Draw> draws;
    auto add = [&](SDL_GPUGraphicsPipeline* pipe, U first, U flags, U ref, U func, U factors) {
        DrawConstants k = {};
        k.flags = flags;
        k.ref = ref;
        k.func = func;
        k.factors = factors;
        // the page grab (flag 32): a 64 x 32 cell window at 0, 0 of a 256 period
        k.grab0[2] = k.grab0[3] = 256.0f;
        k.grab1[0] = 64.0f;
        k.grab1[1] = 32.0f;
        draws.push_back({pipe, first, static_cast<U>(vs.size()) - first, k});
    };
    U f = 0;
    quad(0.0f, 0.0f, 640.0f, 480.0f, 0.5f, 1.0f, 0xFF404040u, 0xFF404040u, 0, 0.0f, 0.0f, 2.5f, 1.875f);
    add(tri, f, 1, 0, 0, 0);   // textured, the whole target, wrapping uvs past 1 (clamped by the sampler)
    f = static_cast<U>(vs.size());
    quad(13.3f, 17.7f, 301.1f, 233.9f, 0.25f, 0.5f, 0x80FF8000u, 0xC00080FFu, 0x00203040u, 0.0f, 0.0f, 1.0f, 1.0f);
    add(tri_blend, f, 1 | 2 | 4 | 8, 0, 0, 0x0605);   // colour key, alpha modulate, specular; SRCALPHA / INVSRCALPHA
    f = static_cast<U>(vs.size());
    quad(320.5f, 10.25f, 630.75f, 200.5f, 0.75f, 2.0f, 0xFFFFFFFFu, 0xFF808080u, 0, 0.1f, 0.2f, 0.9f, 0.7f);
    add(tri, f, 1 | 4 | 16, 128, 5, 0);   // alpha test: greater than 128
    f = static_cast<U>(vs.size());
    quad(40.0f, 250.0f, 300.0f, 470.0f, 0.5f, 1.0f, 0xFF00FFFFu, 0xFFFF00FFu, 0, 0.0f, 0.0f, 1.0f, 1.0f);
    add(tri_blend, f, 1 | 4 | 256 | 512, 0, 0, 0x0605);    // the draw by texel, first draw
    add(tri_blend, f, 1 | 4 | 256 | 1024, 0, 0, 0x0605);   // and its second (render_sdlgpu.cpp's mode 2 blend)
    f = static_cast<U>(vs.size());
    quad(330.0f, 250.0f, 630.0f, 470.0f, 0.5f, 1.0f, 0xFFC0C0C0u, 0xFF404040u, 0, 0.0f, 0.0f, 1.0f, 1.0f);
    add(tri_mode3, f, 1 | 4 | 256 | 4096, 0, 0, 0x0502);   // the draw by texel in one draw, ONE / SRCALPHA
    f = static_cast<U>(vs.size());
    quad(100.0f, 100.0f, 400.0f, 300.0f, 0.5f, 1.0f, 0xFF808080u, 0xFF808080u, 0, 0.0f, 0.0f, 1.0f, 1.0f);
    add(tri_add, f, 1 | 32, 0, 0, 0x0202);   // the page grab (flag 32), additive
    f = static_cast<U>(vs.size());
    for (U i = 0; i < 16; ++i) {
        const float a = static_cast<float>(i) * 0.3926991f;
        vs.push_back(V(320.0f, 240.0f, 0.5f, 1.0f, 0xFFFFFF00u, 0, 0.0f, 0.0f));
        vs.push_back(V(320.0f + 230.0f * std::cos(a), 240.0f + 230.0f * std::sin(a), 0.5f, 1.0f, 0xFF00FF00u, 0, 0.0f, 0.0f));
    }
    add(lines, f, 0, 0, 0, 0);
    f = static_cast<U>(vs.size());
    for (U i = 0; i < 64; ++i)
        vs.push_back(V(5.0f + 9.75f * static_cast<float>(i), 475.5f, 0.5f, 1.0f, 0xFFFF0000u | (i * 4), 0, 0.0f, 0.0f));
    add(points, f, 0, 0, 0, 0);

    SDL_GPUBufferCreateInfo bi = {SDL_GPU_BUFFERUSAGE_VERTEX, static_cast<U>(vs.size() * sizeof(Vertex)), 0};
    SDL_GPUBuffer* vb = SDL_CreateGPUBuffer(g_dev, &bi);
    if (!Check(vb != nullptr, "vertex buffer")) return;
    {
        SDL_GPUTransferBufferCreateInfo ti = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bi.size, 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g_dev, &ti);
        std::memcpy(SDL_MapGPUTransferBuffer(g_dev, tb, false), vs.data(), bi.size);
        SDL_UnmapGPUTransferBuffer(g_dev, tb);
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTransferBufferLocation src = {tb, 0};
        SDL_GPUBufferRegion dst = {vb, 0, bi.size};
        SDL_UploadToGPUBuffer(copy, &src, &dst, false);
        SDL_EndGPUCopyPass(copy);
        Finish(cmd, "vertex upload");
        SDL_ReleaseGPUTransferBuffer(g_dev, tb);
    }

    // The scene.
    {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
        const FrameConstants fc = {{640.0f, 480.0f}, {0.0f, 0.0f}};
        SDL_PushGPUVertexUniformData(cmd, 0, &fc, sizeof fc);
        SDL_GPURenderPass* pass = BeginPass(cmd, scene, true);
        const SDL_GPUBufferBinding vbind = {vb, 0};
        const SDL_GPUTextureSamplerBinding tbind[4] = {{tex, point}, {grab, point}, {stp, point}, {grab, point}};
        for (const Draw& d : draws) {
            if (!d.pipe) continue;
            SDL_BindGPUGraphicsPipeline(pass, d.pipe);
            SDL_BindGPUVertexBuffers(pass, 0, &vbind, 1);
            SDL_BindGPUFragmentSamplers(pass, 0, tbind, 4);
            SDL_PushGPUFragmentUniformData(cmd, 0, &d.k, sizeof d.k);
            SDL_DrawGPUPrimitives(pass, d.count, 1, d.first, 0);
        }
        SDL_EndGPURenderPass(pass);
        Finish(cmd, "scene");
        Digest(scene, 640, 480, 0, "scene");
    }

    // The present, point and linear, to 1,280 x 960; then the overlay over it.
    SDL_GPUTexture* big = MakeTexture(1280, 960, kFormat, kTarget, 1);
    auto fullscreen = [&](SDL_GPUGraphicsPipeline* pipe, SDL_GPUTexture* target, bool clear, const SDL_GPUTextureSamplerBinding* b,
                          U nb, const void* uniforms, U usize, const char* what) {
        if (!pipe || !target) return;
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
        if (uniforms) SDL_PushGPUFragmentUniformData(cmd, 0, uniforms, usize);
        SDL_GPURenderPass* pass = BeginPass(cmd, target, clear);
        SDL_BindGPUGraphicsPipeline(pass, pipe);
        if (pipe == overlay) SDL_SetGPUBlendConstants(pass, {0.25f, 0.5f, 0.75f, 1.0f});
        SDL_BindGPUFragmentSamplers(pass, 0, b, nb);
        SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
        Finish(cmd, what);
    };
    {
        const SDL_GPUTextureSamplerBinding b = {scene, point};
        fullscreen(present, big, true, &b, 1, nullptr, 0, "present point");
        Digest(big, 1280, 960, 0, "present_point");
        const SDL_GPUTextureSamplerBinding l = {scene, linear};
        fullscreen(present, big, true, &l, 1, nullptr, 0, "present linear");
        Digest(big, 1280, 960, 0, "present_linear");
        const SDL_GPUTextureSamplerBinding o = {tex, wrap};
        fullscreen(overlay, big, false, &o, 1, nullptr, 0, "overlay");
        Digest(big, 1280, 960, 0, "overlay");
    }

    // The SatPixie look's four passes, its knobs all on (the picture at frame 361, where FXC's fmod is not whole).
    {
        SDL_GPUTexture* acc = MakeTexture(640, 480, kFormat, kTarget, 1);
        SDL_GPUTexture* prev = MakeTexture(640, 480, kFormat, kTarget, 1);
        SDL_GPUTexture* bh = MakeTexture(640, 480, kFormat, kTarget, 1);
        SDL_GPUTexture* bv = MakeTexture(640, 480, kFormat, kTarget, 1);
        SatParams p = {640, 480, 1280, 960, 361.0f, 0.75f, 1.0f, 1.0f, 0.0f, 2.2f, 1.0f, 1.0f,
                       1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.0f};
        if (prev) {   // the previous picture's blur: a cleared target
            SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
            SDL_EndGPURenderPass(BeginPass(cmd, prev, true));
            Finish(cmd, "SatPixie clear");
        }
        const SDL_GPUTextureSamplerBinding ab[2] = {{prev, linear}, {scene, linear}};
        fullscreen(sat_acc, acc, true, ab, 2, &p, sizeof p, "SatPixie accumulate");
        Digest(acc, 640, 480, 0, "sat_accumulate");
        const SDL_GPUTextureSamplerBinding hb = {acc, linear};
        fullscreen(sat_h, bh, true, &hb, 1, &p, sizeof p, "SatPixie blur h");
        Digest(bh, 640, 480, 0, "sat_blur_h");
        const SDL_GPUTextureSamplerBinding vb2 = {bh, linear};
        fullscreen(sat_v, bv, true, &vb2, 1, &p, sizeof p, "SatPixie blur v");
        Digest(bv, 640, 480, 0, "sat_blur_v");
        const SDL_GPUTextureSamplerBinding pb = {bv, linear};
        fullscreen(sat_pic, big, true, &pb, 1, &p, sizeof p, "SatPixie picture");
        Digest(big, 1280, 960, 0, "sat_picture");
        p.shadow_mask = 1.0f;
        p.vignette_aspect = 0.0f;
        p.frame_count = 646.0f;
        fullscreen(sat_pic, big, true, &pb, 1, &p, sizeof p, "SatPixie picture 2");
        Digest(big, 1280, 960, 0, "sat_picture_646");
        for (SDL_GPUTexture* t : {acc, prev, bh, bv})
            if (t) SDL_ReleaseGPUTexture(g_dev, t);
    }

    // The largest target the game makes (scale 8, the 21:9 picture), the scene shown in it.
    {
        SDL_GPUTexture* huge = MakeTexture(4480, 1920, kFormat, kTarget, 1);
        const SDL_GPUTextureSamplerBinding b = {scene, linear};
        fullscreen(present, huge, true, &b, 1, nullptr, 0, "present 4480x1920");
        Digest(huge, 4480, 1920, 0, "present_4480x1920");
        if (huge) SDL_ReleaseGPUTexture(g_dev, huge);
    }

    // A mip chain of an odd size (a fitted movie's, render_sdlgpu.cpp:1820), each level read back.
    {
        const U w = 333, h = 217;
        U levels = 1;
        while ((w >> levels) || (h >> levels)) ++levels;
        SDL_GPUTexture* mip = MakeTexture(w, h, kFormat, kTarget, levels);
        if (mip) {
            Upload(mip, w, h, 0, Pattern(w, h, 3).data(), 4);
            SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g_dev);
            SDL_GenerateMipmapsForGPUTexture(cmd, mip);
            Finish(cmd, "mipmaps");
            for (U l = 1; l < levels; ++l) {
                char name[32];
                std::snprintf(name, sizeof name, "mip_%u", l);
                const U lw = (w >> l) ? (w >> l) : 1, lh = (h >> l) ? (h >> l) : 1;
                Digest(mip, lw, lh, l, name);
            }
            SDL_ReleaseGPUTexture(g_dev, mip);
        }
    }

    for (SDL_GPUGraphicsPipeline* p : {tri, tri_blend, tri_add, tri_mode3, lines, points, present, overlay, sat_acc, sat_h, sat_v, sat_pic})
        if (p) SDL_ReleaseGPUGraphicsPipeline(g_dev, p);
    for (SDL_GPUShader* s : sh)
        if (s) SDL_ReleaseGPUShader(g_dev, s);
    for (SDL_GPUTexture* t : {tex, grab, stp, scene, big})
        if (t) SDL_ReleaseGPUTexture(g_dev, t);
    for (SDL_GPUSampler* s : {point, linear, wrap})
        if (s) SDL_ReleaseGPUSampler(g_dev, s);
    SDL_ReleaseGPUBuffer(g_dev, vb);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) g_out = argv[1];
    const int v = SDL_GetVersion();
    Say("gpu_probe: SDL %d.%d.%d (%s)\n", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v),
        SDL_GetRevision());
    Say("platform: %s\n", SDL_GetPlatform());
    for (int i = 0, n = SDL_GetNumGPUDrivers(); i < n; ++i) Say("gpu driver built: %s\n", SDL_GetGPUDriver(i));
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        Say("FAIL SDL_Init(VIDEO): %s\n", SDL_GetError());
        return 0;
    }
    Say("video driver: %s\n", SDL_GetCurrentVideoDriver());

    // The device as render_sdlgpu.cpp's CreateDeviceWith asks it: the formats this build has rows in, the optional features declined (sdlgpu_ask.h).
    const char* driver = std::getenv("BOF3X_PROBE_DRIVER");
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);
    if (driver) SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver);
    g_dev = SDL_CreateGPUDeviceWithProperties(props);
    SDL_DestroyProperties(props);
    if (!g_dev) {
        Say("FAIL no GPU device%s%s: %s\n", driver ? " of driver " : "", driver ? driver : "", SDL_GetError());
        SDL_Quit();
        return 0;
    }
    const SDL_PropertiesID dp = SDL_GetGPUDeviceProperties(g_dev);
    Say("device: driver %s, name '%s', driver name '%s', driver info '%s'\n", SDL_GetGPUDeviceDriver(g_dev),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "?"),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, ""));
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(g_dev);
    Say("shader formats: 0x%x (spirv %d, msl %d, metallib %d)\n", formats, (formats & SDL_GPU_SHADERFORMAT_SPIRV) != 0,
        (formats & SDL_GPU_SHADERFORMAT_MSL) != 0, (formats & SDL_GPU_SHADERFORMAT_METALLIB) != 0);
    const SDL_GPUTextureUsageFlags kTarget = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    Say("format B8G8R8A8 sampler+target %d, R8 sampler %d\n",
        SDL_GPUTextureSupportsFormat(g_dev, kFormat, SDL_GPU_TEXTURETYPE_2D, kTarget),
        SDL_GPUTextureSupportsFormat(g_dev, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER));

    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        g_form = "spirv";
        Run(SDL_GPU_SHADERFORMAT_SPIRV);
    } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
        for (const char* form : {"plain", "precise", "pragma"}) {
            g_form = form;
            Run(SDL_GPU_SHADERFORMAT_MSL);
        }
    } else {
        Say("FAIL the device takes neither SPIR-V nor MSL\n");
    }
    Say("gpu_probe: done, %d failure(s)\n", g_failures);
    SDL_DestroyGPUDevice(g_dev);
    SDL_Quit();
    return 0;
}
