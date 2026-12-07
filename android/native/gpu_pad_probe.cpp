// The SDL GPU and gamepad probe for Android (docs/android-round.md, wave N0:
// the second half of N0-p; docs/sdl-gpu-s4-s5-round.md 5E asks the questions).
// No game data and no game code: SDL, the Vulkan loader, and the SDL GPU
// backend's own committed SPIR-V (src/render/shaders_spirv.h).
//
// It asks what src/render/render_sdlgpu.cpp asks, in the same words:
//   - the device: SDL_CreateGPUDeviceWithProperties with SPIR-V, no debug
//     mode, SDL's choice of driver, depth clamping declined (CreateDeviceWith);
//     the three optional features SDL still asks by default (clip distance,
//     indirect draw first instance, anisotropy) are kept, as the backend keeps
//     them, and each is also asked alone to show which the driver has;
//   - the shader format SPIR-V among the device's;
//   - the texture formats B8G8R8A8_UNORM (sampler; sampler and colour target)
//     and R8_UNORM (sampler), one sample (MakeTexture, kFormat);
//   - the window claimed, the swap chain SDR with VSYNC, MAILBOX and
//     IMMEDIATE asked (SetPresentMode), and its format;
//   - the objects: the eight shaders, the present pipeline, the six scene
//     pipelines InitOnStack makes and the look's four (MakePipeline: depth clip
//     on, one sample), the four samplers (MakeSampler), a 4,480 x 1,920
//     target, a texture with a full mip chain of an odd size and its mipmaps
//     generated (MovieTexture), the 8 MB upload buffer, a vertex buffer.
// Beside SDL's answer it reads the Vulkan driver itself (the features and the
// two device extensions SDL's Vulkan driver refuses a device without,
// SDL_gpu_vulkan.c VULKAN_INTERNAL_IsDeviceSuitable and CheckDeviceExtensions,
// and the format features), so that a refusal says what is missing.
// Then it reads SDL's gamepad API for a few seconds and lists what is attached.
//
// Every answer goes to logcat under the tag bof3x-probe and to the screen.
// A missing answer is an answer: the probe does not stop at the first one.

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <android/log.h>
#include <sys/system_properties.h>

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "input/pad_android.h"
#include "render/shaders_spirv.h"

namespace {

constexpr const char* kTag = "bof3x-probe";
std::vector<std::string> g_lines;

void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Say(const char* fmt, ...) {
    char text[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    __android_log_write(ANDROID_LOG_INFO, kTag, text);
    g_lines.emplace_back(text);
}

const char* YesNo(bool b) { return b ? "yes" : "NO"; }

// SDL's own log lines, under the same tag, so that SDL's reasons sit beside
// the answers.
void SdlLog(void*, int category, SDL_LogPriority priority, const char* message) {
    __android_log_print(priority >= SDL_LOG_PRIORITY_WARN ? ANDROID_LOG_WARN : ANDROID_LOG_INFO, kTag, "SDL(%d): %s", category,
                        message);
    if (category == SDL_LOG_CATEGORY_GPU || priority >= SDL_LOG_PRIORITY_WARN) g_lines.emplace_back(std::string("SDL: ") + message);
}

std::string Prop(const char* name) {
    char value[PROP_VALUE_MAX] = {};
    __system_property_get(name, value);
    return value;
}

// --- the Vulkan driver, read through SDL's loader ------------------------------------------

void ReadVulkan() {
    Say("== Vulkan, read directly");
    if (!SDL_Vulkan_LoadLibrary(nullptr)) {
        Say("vulkan: SDL_Vulkan_LoadLibrary failed: %s", SDL_GetError());
        return;
    }
    auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (!gipa) {
        Say("vulkan: no vkGetInstanceProcAddr: %s", SDL_GetError());
        SDL_Vulkan_UnloadLibrary();
        return;
    }
    auto enumVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(gipa(nullptr, "vkEnumerateInstanceVersion"));
    uint32_t instVersion = VK_API_VERSION_1_0;
    if (enumVersion) enumVersion(&instVersion);
    Say("vulkan: instance version %u.%u.%u", VK_API_VERSION_MAJOR(instVersion), VK_API_VERSION_MINOR(instVersion),
        VK_API_VERSION_PATCH(instVersion));

    Uint32 nSurfaceExt = 0;
    const char* const* surfaceExt = SDL_Vulkan_GetInstanceExtensions(&nSurfaceExt);
    auto enumInstExt =
        reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(gipa(nullptr, "vkEnumerateInstanceExtensionProperties"));
    uint32_t nInstExt = 0;
    enumInstExt(nullptr, &nInstExt, nullptr);
    std::vector<VkExtensionProperties> instExt(nInstExt);
    enumInstExt(nullptr, &nInstExt, instExt.data());
    for (Uint32 i = 0; i < nSurfaceExt; ++i) {
        bool has = false;
        for (const auto& e : instExt) has = has || std::strcmp(e.extensionName, surfaceExt[i]) == 0;
        Say("vulkan: instance extension %s (SDL's surface asks it): %s", surfaceExt[i], YesNo(has));
    }

    VkApplicationInfo app = {};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "bof3x-probe";
    app.apiVersion = instVersion >= VK_API_VERSION_1_1 ? VK_API_VERSION_1_1 : VK_API_VERSION_1_0;
    VkInstanceCreateInfo ici = {};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &app;
    auto createInstance = reinterpret_cast<PFN_vkCreateInstance>(gipa(nullptr, "vkCreateInstance"));
    VkInstance inst = VK_NULL_HANDLE;
    VkResult r = createInstance(&ici, nullptr, &inst);
    if (r != VK_SUCCESS) {
        Say("vulkan: vkCreateInstance failed: %d", static_cast<int>(r));
        SDL_Vulkan_UnloadLibrary();
        return;
    }
#define VKFN(name) auto name = reinterpret_cast<PFN_##name>(gipa(inst, #name))
    VKFN(vkDestroyInstance);
    VKFN(vkEnumeratePhysicalDevices);
    VKFN(vkGetPhysicalDeviceProperties);
    VKFN(vkGetPhysicalDeviceProperties2);
    VKFN(vkGetPhysicalDeviceFeatures);
    VKFN(vkEnumerateDeviceExtensionProperties);
    VKFN(vkGetPhysicalDeviceFormatProperties);
    VKFN(vkGetPhysicalDeviceQueueFamilyProperties);
#undef VKFN
    uint32_t nDev = 0;
    vkEnumeratePhysicalDevices(inst, &nDev, nullptr);
    std::vector<VkPhysicalDevice> devs(nDev);
    vkEnumeratePhysicalDevices(inst, &nDev, devs.data());
    Say("vulkan: %u physical device(s)", nDev);
    for (uint32_t d = 0; d < nDev; ++d) {
        VkPhysicalDeviceProperties p = {};
        vkGetPhysicalDeviceProperties(devs[d], &p);
        Say("vulkan[%u]: \"%s\", type %d, vendor 0x%04x, device 0x%04x, API %u.%u.%u, driver version 0x%08x", d, p.deviceName,
            static_cast<int>(p.deviceType), p.vendorID, p.deviceID, VK_API_VERSION_MAJOR(p.apiVersion),
            VK_API_VERSION_MINOR(p.apiVersion), VK_API_VERSION_PATCH(p.apiVersion), p.driverVersion);
        Say("vulkan[%u]: maxImageDimension2D %u, maxSamplerAnisotropy %.1f, maxColorAttachments %u, maxBoundDescriptorSets %u", d,
            p.limits.maxImageDimension2D, static_cast<double>(p.limits.maxSamplerAnisotropy), p.limits.maxColorAttachments,
            p.limits.maxBoundDescriptorSets);

        uint32_t nExt = 0;
        vkEnumerateDeviceExtensionProperties(devs[d], nullptr, &nExt, nullptr);
        std::vector<VkExtensionProperties> ext(nExt);
        vkEnumerateDeviceExtensionProperties(devs[d], nullptr, &nExt, ext.data());
        auto hasExt = [&](const char* name) {
            for (const auto& e : ext)
                if (std::strcmp(e.extensionName, name) == 0) return true;
            return false;
        };
        Say("vulkan[%u]: %u device extensions; SDL needs VK_KHR_swapchain %s, VK_KHR_maintenance1 %s; reads "
            "VK_KHR_driver_properties %s",
            d, nExt, YesNo(hasExt("VK_KHR_swapchain")), YesNo(hasExt("VK_KHR_maintenance1")),
            YesNo(hasExt("VK_KHR_driver_properties")));
        if (vkGetPhysicalDeviceProperties2 && app.apiVersion >= VK_API_VERSION_1_1 && p.apiVersion >= VK_API_VERSION_1_1 &&
            hasExt("VK_KHR_driver_properties")) {
            VkPhysicalDeviceDriverProperties dp = {};
            dp.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
            VkPhysicalDeviceProperties2 p2 = {};
            p2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            p2.pNext = &dp;
            vkGetPhysicalDeviceProperties2(devs[d], &p2);
            Say("vulkan[%u]: driver \"%s\" \"%s\", id %d, conformance %u.%u.%u.%u", d, dp.driverName, dp.driverInfo,
                static_cast<int>(dp.driverID), dp.conformanceVersion.major, dp.conformanceVersion.minor,
                dp.conformanceVersion.subminor, dp.conformanceVersion.patch);
        }

        VkPhysicalDeviceFeatures f = {};
        vkGetPhysicalDeviceFeatures(devs[d], &f);
        Say("vulkan[%u]: SDL always asks: independentBlend %s, imageCubeArray %s, sampleRateShading %s", d,
            YesNo(f.independentBlend), YesNo(f.imageCubeArray), YesNo(f.sampleRateShading));
        Say("vulkan[%u]: SDL asks unless declined: shaderClipDistance %s, drawIndirectFirstInstance %s, samplerAnisotropy %s, "
            "depthClamp %s (the game declines depthClamp)",
            d, YesNo(f.shaderClipDistance), YesNo(f.drawIndirectFirstInstance), YesNo(f.samplerAnisotropy), YesNo(f.depthClamp));
        Say("vulkan[%u]: SDL takes when there: fillModeNonSolid %s, multiDrawIndirect %s", d, YesNo(f.fillModeNonSolid),
            YesNo(f.multiDrawIndirect));

        uint32_t nQ = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devs[d], &nQ, nullptr);
        std::vector<VkQueueFamilyProperties> q(nQ);
        vkGetPhysicalDeviceQueueFamilyProperties(devs[d], &nQ, q.data());
        for (uint32_t i = 0; i < nQ; ++i)
            Say("vulkan[%u]: queue family %u: flags 0x%x, %u queue(s); presents (SDL asks): %s", d, i, q[i].queueFlags,
                q[i].queueCount, YesNo(SDL_Vulkan_GetPresentationSupport(inst, devs[d], i)));

        const struct {
            VkFormat format;
            const char* name;
        } kFormats[] = {{VK_FORMAT_B8G8R8A8_UNORM, "B8G8R8A8_UNORM"},
                        {VK_FORMAT_R8G8B8A8_UNORM, "R8G8B8A8_UNORM"},
                        {VK_FORMAT_R8_UNORM, "R8_UNORM"}};
        for (const auto& k : kFormats) {
            VkFormatProperties fp = {};
            vkGetPhysicalDeviceFormatProperties(devs[d], k.format, &fp);
            const VkFormatFeatureFlags o = fp.optimalTilingFeatures;
            Say("vulkan[%u]: %s optimal tiling: sampled %s, linear filter %s, colour attachment %s, blend %s, blit src %s, blit dst %s",
                d, k.name, YesNo(o & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT),
                YesNo(o & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT), YesNo(o & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT),
                YesNo(o & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT), YesNo(o & VK_FORMAT_FEATURE_BLIT_SRC_BIT),
                YesNo(o & VK_FORMAT_FEATURE_BLIT_DST_BIT));
        }
    }
    vkDestroyInstance(inst, nullptr);
    SDL_Vulkan_UnloadLibrary();
}

// --- SDL's GPU API, asked as render_sdlgpu.cpp asks --------------------------------------

const char* kOptional[] = {SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN,
                           SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN,
                           SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN,
                           SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN};

// The backend's properties (CreateDeviceWith(SPIR-V, debug false, driver none)).
SDL_PropertiesID GameProps() {
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
    return props;
}

void AskSupport() {
    Say("== SDL GPU: the questions before a device");
    std::string drivers;
    for (int i = 0, n = SDL_GetNumGPUDrivers(); i < n; ++i) drivers += std::string(i ? ", " : "") + SDL_GetGPUDriver(i);
    Say("sdlgpu: drivers in this SDL: %s", drivers.empty() ? "none" : drivers.c_str());
    Say("sdlgpu: SPIR-V shaders, SDL's choice of driver: %s", YesNo(SDL_GPUSupportsShaderFormats(SDL_GPU_SHADERFORMAT_SPIRV, nullptr)));
    {
        const SDL_PropertiesID props = GameProps();
        const bool can = SDL_GPUSupportsProperties(props);
        Say("sdlgpu: the game's properties (SPIR-V, depth clamping declined): %s%s%s", YesNo(can), can ? "" : ": ",
            can ? "" : SDL_GetError());
        SDL_DestroyProperties(props);
    }
    {
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
        const bool can = SDL_GPUSupportsProperties(props);
        Say("sdlgpu: SDL's defaults (all four optional features asked): %s", YesNo(can));
        SDL_DestroyProperties(props);
    }
    {
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
        for (const char* o : kOptional) SDL_SetBooleanProperty(props, o, false);
        Say("sdlgpu: all four optional features declined: %s", YesNo(SDL_GPUSupportsProperties(props)));
        for (const char* o : kOptional) {
            SDL_SetBooleanProperty(props, o, true);
            Say("sdlgpu:   with %s alone: %s", o, YesNo(SDL_GPUSupportsProperties(props)));
            SDL_SetBooleanProperty(props, o, false);
        }
        SDL_DestroyProperties(props);
    }
}

struct Gpu {
    SDL_GPUDevice* device = nullptr;
    SDL_Window* window = nullptr;
    bool claimed = false;
    int missing = 0;   // what the backend asks and the driver does not give
};

void Need(Gpu& g, bool ok, const char* what) {
    if (!ok) ++g.missing;
    Say("sdlgpu: %s: %s%s%s", what, ok ? "yes" : "NO", ok ? "" : " - ", ok ? "" : SDL_GetError());
}

SDL_GPUShader* Shader(Gpu& g, const unsigned char* code, std::size_t size, SDL_GPUShaderStage stage, Uint32 samplers,
                      Uint32 uniforms, const char* name) {
    SDL_GPUShaderCreateInfo info = {};
    info.code_size = size;
    info.code = code;
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = stage;
    info.num_samplers = samplers;
    info.num_uniform_buffers = uniforms;
    SDL_GPUShader* s = SDL_CreateGPUShader(g.device, &info);
    char what[96];
    std::snprintf(what, sizeof what, "shader %s", name);
    Need(g, s != nullptr, what);
    return s;
}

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

// render_sdlgpu.cpp's MakePipeline, with its Vertex (render_shim.h, a D3DTLVERTEX).
struct Vertex {
    float x, y, z, rhw;
    Uint32 diffuse, specular;
    float u, v;
};

void Pipeline(Gpu& g, SDL_GPUShader* vs, SDL_GPUShader* fs, bool scene, SDL_GPUPrimitiveType primitive,
              SDL_GPUTextureFormat format, const SDL_GPUColorTargetBlendState& blend, const char* name) {
    if (!vs || !fs) {
        ++g.missing;
        Say("sdlgpu: pipeline %s: NO - a shader of it was not made", name);
        return;
    }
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
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(g.device, &info);
    char what[96];
    std::snprintf(what, sizeof what, "pipeline %s", name);
    Need(g, p != nullptr, what);
    if (p) SDL_ReleaseGPUGraphicsPipeline(g.device, p);
}

SDL_GPUTexture* Texture(Gpu& g, Uint32 w, Uint32 h, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, Uint32 levels,
                        const char* name) {
    SDL_GPUTextureCreateInfo d = {};
    d.type = SDL_GPU_TEXTURETYPE_2D;
    d.format = format;
    d.usage = usage;
    d.width = w;
    d.height = h;
    d.layer_count_or_depth = 1;
    d.num_levels = levels;
    d.sample_count = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture* t = SDL_CreateGPUTexture(g.device, &d);
    char what[128];
    std::snprintf(what, sizeof what, "texture %s %u x %u, %u level(s)", name, w, h, levels);
    Need(g, t != nullptr, what);
    return t;
}

const char* FormatName(SDL_GPUTextureFormat f) {
    switch (f) {
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM: return "B8G8R8A8_UNORM";
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM: return "R8G8B8A8_UNORM";
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB: return "B8G8R8A8_UNORM_SRGB";
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB: return "R8G8B8A8_UNORM_SRGB";
    case SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM: return "R10G10B10A2_UNORM";
    case SDL_GPU_TEXTUREFORMAT_INVALID: return "INVALID";
    default: return "another";
    }
}

void AskDevice(Gpu& g) {
    Say("== SDL GPU: the device as the game makes it");
    {
        const SDL_PropertiesID props = GameProps();
        g.device = SDL_CreateGPUDeviceWithProperties(props);
        SDL_DestroyProperties(props);
    }
    if (!g.device) {
        ++g.missing;
        Say("sdlgpu: SDL_CreateGPUDeviceWithProperties: NO - %s", SDL_GetError());
        return;
    }
    const SDL_PropertiesID dp = SDL_GetGPUDeviceProperties(g.device);
    Say("sdlgpu: device made: driver %s, device \"%s\", its driver \"%s\" \"%s\" \"%s\"", SDL_GetGPUDeviceDriver(g.device),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "?"),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "?"),
        SDL_GetStringProperty(dp, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, ""));
    Need(g, (SDL_GetGPUShaderFormats(g.device) & SDL_GPU_SHADERFORMAT_SPIRV) != 0, "the device takes SPIR-V");

    const SDL_GPUTextureFormat bgra = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    const SDL_GPUTextureUsageFlags both = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    Need(g, SDL_GPUTextureSupportsFormat(g.device, bgra, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER),
         "format B8G8R8A8_UNORM, sampler");
    Need(g, SDL_GPUTextureSupportsFormat(g.device, bgra, SDL_GPU_TEXTURETYPE_2D, both), "format B8G8R8A8_UNORM, sampler and colour target");
    Need(g, SDL_GPUTextureSupportsFormat(g.device, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER),
         "format R8_UNORM, sampler");
    Need(g, SDL_GPUTextureSupportsSampleCount(g.device, bgra, SDL_GPU_SAMPLECOUNT_1), "format B8G8R8A8_UNORM, one sample");
    Say("sdlgpu: (not asked by the game) R8G8B8A8_UNORM sampler and colour target: %s",
        YesNo(SDL_GPUTextureSupportsFormat(g.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTURETYPE_2D, both)));

    g.claimed = SDL_ClaimWindowForGPUDevice(g.device, g.window);
    Need(g, g.claimed, "SDL_ClaimWindowForGPUDevice");
    SDL_GPUTextureFormat swap = SDL_GPU_TEXTUREFORMAT_INVALID;
    if (g.claimed) {
        Say("sdlgpu: present mode VSYNC: %s", YesNo(SDL_WindowSupportsGPUPresentMode(g.device, g.window, SDL_GPU_PRESENTMODE_VSYNC)));
        Say("sdlgpu: present mode MAILBOX (the game's first without vsync): %s",
            YesNo(SDL_WindowSupportsGPUPresentMode(g.device, g.window, SDL_GPU_PRESENTMODE_MAILBOX)));
        Say("sdlgpu: present mode IMMEDIATE (its second): %s",
            YesNo(SDL_WindowSupportsGPUPresentMode(g.device, g.window, SDL_GPU_PRESENTMODE_IMMEDIATE)));
        Need(g, SDL_WindowSupportsGPUSwapchainComposition(g.device, g.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR),
             "swap chain composition SDR");
        Need(g, SDL_SetGPUSwapchainParameters(g.device, g.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC),
             "SDL_SetGPUSwapchainParameters (SDR, VSYNC)");
        swap = SDL_GetGPUSwapchainTextureFormat(g.device, g.window);
        Say("sdlgpu: swap chain format %d (%s)", static_cast<int>(swap), FormatName(swap));
        // ReadBack takes a swap chain of B8G8R8A8 or R8G8B8A8 alone.
        Need(g, swap == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM || swap == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
             "swap chain format B8G8R8A8 or R8G8B8A8 (SaveFrame reads only these)");
    }

    namespace sp = bof3::shaders_spirv;
    const auto V = SDL_GPU_SHADERSTAGE_VERTEX, F = SDL_GPU_SHADERSTAGE_FRAGMENT;
    // kShaders' rows: samplers and uniform buffers.
    SDL_GPUShader* sceneVs = Shader(g, sp::kSceneVertex, sizeof sp::kSceneVertex, V, 0, 1, "scene vertex");
    SDL_GPUShader* sceneFs = Shader(g, sp::kSceneFragment, sizeof sp::kSceneFragment, F, 4, 1, "scene fragment");
    SDL_GPUShader* presVs = Shader(g, sp::kPresentVertex, sizeof sp::kPresentVertex, V, 0, 0, "present vertex");
    SDL_GPUShader* presFs = Shader(g, sp::kPresentFragment, sizeof sp::kPresentFragment, F, 1, 0, "present fragment");
    SDL_GPUShader* satAcc = Shader(g, sp::kSatpixieAccumulate, sizeof sp::kSatpixieAccumulate, F, 2, 1, "SatPixie accumulate");
    SDL_GPUShader* satH = Shader(g, sp::kSatpixieBlurHoriz, sizeof sp::kSatpixieBlurHoriz, F, 1, 1, "SatPixie horizontal blur");
    SDL_GPUShader* satV = Shader(g, sp::kSatpixieBlurVert, sizeof sp::kSatpixieBlurVert, F, 1, 1, "SatPixie vertical blur");
    SDL_GPUShader* satP = Shader(g, sp::kSatpixiePicture, sizeof sp::kSatpixiePicture, F, 1, 1, "SatPixie picture");

    const SDL_GPUPrimitiveType strip = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    const SDL_GPUTextureFormat swapOr = swap != SDL_GPU_TEXTUREFORMAT_INVALID ? swap : bgra;
    Pipeline(g, presVs, presFs, false, strip, swapOr, {}, "present (to the swap chain)");
    // InitOnStack's ScenePipe calls: (topology, mode, src, dst), D3DBLEND numbers.
    const SDL_GPUBlendFactor ONE = SDL_GPU_BLENDFACTOR_ONE, ZERO = SDL_GPU_BLENDFACTOR_ZERO,
                             SA = SDL_GPU_BLENDFACTOR_SRC_ALPHA, ISA = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                             ISC = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    const SDL_GPUPrimitiveType list = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    Pipeline(g, sceneVs, sceneFs, true, list, bgra, {}, "scene 0,0,0,0 (no blend)");
    Pipeline(g, sceneVs, sceneFs, true, list, bgra, Blend(SA, ISA), "scene 0,1,5,6");
    Pipeline(g, sceneVs, sceneFs, true, list, bgra, Blend(ONE, ONE), "scene 0,1,2,2");
    Pipeline(g, sceneVs, sceneFs, true, list, bgra, Blend(ZERO, ISC), "scene 0,1,1,4");
    Pipeline(g, sceneVs, sceneFs, true, list, bgra, Blend(SA, ONE), "scene 0,1,5,2");
    Pipeline(g, sceneVs, sceneFs, true, list, bgra, Blend(SA, ISA), "scene 0,2,0,0 (the draw by texel's second)");
    Pipeline(g, sceneVs, sceneFs, true, SDL_GPU_PRIMITIVETYPE_LINELIST, bgra, {}, "scene, lines");
    Pipeline(g, sceneVs, sceneFs, true, SDL_GPU_PRIMITIVETYPE_POINTLIST, bgra, {}, "scene, points");
    Pipeline(g, presVs, satAcc, false, strip, bgra, {}, "SatPixie accumulate");
    Pipeline(g, presVs, satH, false, strip, bgra, {}, "SatPixie horizontal blur");
    Pipeline(g, presVs, satV, false, strip, bgra, {}, "SatPixie vertical blur");
    Pipeline(g, presVs, satP, false, strip, swapOr, {}, "SatPixie picture (to the swap chain)");
    for (SDL_GPUShader* s : {sceneVs, sceneFs, presVs, presFs, satAcc, satH, satV, satP})
        if (s) SDL_ReleaseGPUShader(g.device, s);

    for (int point = 0; point < 2; ++point)
        for (int clamp = 0; clamp < 2; ++clamp) {
            SDL_GPUSamplerCreateInfo s = {};
            s.min_filter = s.mag_filter = point ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
            s.mipmap_mode = point ? SDL_GPU_SAMPLERMIPMAPMODE_NEAREST : SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
            s.address_mode_u = s.address_mode_v = s.address_mode_w =
                clamp ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
            s.max_lod = 1000.0f;
            SDL_GPUSampler* sm = SDL_CreateGPUSampler(g.device, &s);
            char what[64];
            std::snprintf(what, sizeof what, "sampler %s, %s", point ? "point" : "linear", clamp ? "clamp" : "repeat");
            Need(g, sm != nullptr, what);
            if (sm) SDL_ReleaseGPUSampler(g.device, sm);
        }

    SDL_GPUTexture* t1 = Texture(g, 1, 1, bgra, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, "B8G8R8A8 stand-in");
    SDL_GPUTexture* t2 = Texture(g, 1, 1, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, "R8 stand-in");
    SDL_GPUTexture* t3 = Texture(g, 4480, 1920, bgra, both, 1, "target");
    Uint32 levels = 1;
    for (Uint32 side = 641; side > 1; side >>= 1) ++levels;
    SDL_GPUTexture* t4 = Texture(g, 641, 481, bgra, both, levels, "movie (full mip chain, odd size)");
    SDL_GPUTransferBufferCreateInfo up = {};
    up.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    up.size = 8 * 1024 * 1024;
    SDL_GPUTransferBuffer* upload = SDL_CreateGPUTransferBuffer(g.device, &up);
    Need(g, upload != nullptr, "upload transfer buffer 8 MB");
    SDL_GPUBufferCreateInfo vb = {};
    vb.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vb.size = 65536 * sizeof(Vertex);
    SDL_GPUBuffer* vertices = SDL_CreateGPUBuffer(g.device, &vb);
    Need(g, vertices != nullptr, "vertex buffer");

    // One frame's worth of work: the target cleared, the mip chain made, and
    // the swap chain acquired and presented.
    if (SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.device)) {
        if (t3) {
            SDL_GPUColorTargetInfo target = {};
            target.texture = t3;
            target.load_op = SDL_GPU_LOADOP_CLEAR;
            target.clear_color = {0, 0, 0, 1};
            target.store_op = SDL_GPU_STOREOP_STORE;
            SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
            Need(g, pass != nullptr, "a render pass on the target");
            if (pass) SDL_EndGPURenderPass(pass);
        }
        if (t4) SDL_GenerateMipmapsForGPUTexture(cmd, t4);
        SDL_GPUTexture* sw = nullptr;
        Uint32 sw_w = 0, sw_h = 0;
        if (g.claimed) {
            const bool got = SDL_WaitAndAcquireGPUSwapchainTexture(cmd, g.window, &sw, &sw_w, &sw_h);
            Need(g, got, "a swap chain texture acquired");
            if (sw) {
                Say("sdlgpu: swap chain texture %u x %u", sw_w, sw_h);
                SDL_GPUColorTargetInfo target = {};
                target.texture = sw;
                target.load_op = SDL_GPU_LOADOP_CLEAR;
                target.clear_color = {0, 0, 0.25f, 1};
                target.store_op = SDL_GPU_STOREOP_STORE;
                SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
                if (pass) SDL_EndGPURenderPass(pass);
            }
        }
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        Need(g, fence != nullptr, "the frame submitted (clear, mipmaps, present)");
        if (fence) {
            Need(g, SDL_WaitForGPUFences(g.device, true, &fence, 1), "the frame's fence waited on");
            SDL_ReleaseGPUFence(g.device, fence);
        }
    } else {
        Need(g, false, "SDL_AcquireGPUCommandBuffer");
    }
    for (SDL_GPUTexture* t : {t1, t2, t3, t4})
        if (t) SDL_ReleaseGPUTexture(g.device, t);
    if (upload) SDL_ReleaseGPUTransferBuffer(g.device, upload);
    if (vertices) SDL_ReleaseGPUBuffer(g.device, vertices);
}

// --- SDL's gamepad API -----------------------------------------------------------------------

const char* GamepadTypeName(SDL_GamepadType t) {
    const char* s = SDL_GetGamepadStringForType(t);
    return s ? s : "unknown";
}

void ReadPads(Uint64 ms) {
    Say("== Gamepads (read for %u ms, nothing pressed)", static_cast<unsigned>(ms));
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   // as src/input/pad_sdl.cpp
    // The mappings SDL lacks on Android, added before the gamepad subsystem
    // lists the pads, as src/input/pad_sdl.cpp adds them (N1-a).
    {
        const int mapped = bof3x::input::AddAndroidPadMappings();
        Say("pad: the Android pad mappings (src/input/pad_android.h): %s%s", mapped < 0 ? "REFUSED - " : "added",
            mapped < 0 ? SDL_GetError() : "");
    }
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        Say("pad: SDL_InitSubSystem(SDL_INIT_GAMEPAD) failed: %s", SDL_GetError());
        return;
    }
    // The mapping as SDL holds it, for the GUID the Switch's Joy-Cons report
    // (docs/android-round.md 9.2: the name's CRC in it) and for the mapping's
    // own (the CRC zero): both must give it, on any device.
    for (const char* guid : {"050060e87e05000008200000dfff3f00", "050000007e05000008200000dfff3f00"}) {
        char* mapping = SDL_GetGamepadMappingForGUID(SDL_StringToGUID(guid));
        Say("pad: SDL_GetGamepadMappingForGUID(%s): %s", guid, mapping ? mapping : "none");
        SDL_free(mapping);
    }
    int added = 0, events = 0;
    const Uint64 end = SDL_GetTicks() + ms;
    while (SDL_GetTicks() < end) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ++events;
            if (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_JOYSTICK_ADDED) ++added;
        }
        SDL_Delay(20);
    }
    Say("pad: %d event(s) in the window, %d of them a joystick or gamepad added", events, added);
    int nJoy = 0;
    SDL_JoystickID* joys = SDL_GetJoysticks(&nJoy);
    Say("pad: %d joystick(s)", nJoy);
    for (int i = 0; i < nJoy; ++i) {
        const SDL_JoystickID id = joys[i];
        char guid[64] = {};
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, sizeof guid);
        Say("pad[%d]: \"%s\", path \"%s\", vendor 0x%04x, product 0x%04x, version 0x%04x, guid %s, a gamepad to SDL: %s", i,
            SDL_GetJoystickNameForID(id) ? SDL_GetJoystickNameForID(id) : "?",
            SDL_GetJoystickPathForID(id) ? SDL_GetJoystickPathForID(id) : "", SDL_GetJoystickVendorForID(id),
            SDL_GetJoystickProductForID(id), SDL_GetJoystickProductVersionForID(id), guid, YesNo(SDL_IsGamepad(id)));
        if (SDL_Joystick* j = SDL_OpenJoystick(id)) {
            Say("pad[%d]: joystick: %d axes, %d buttons, %d hats, %d balls, type %d", i, SDL_GetNumJoystickAxes(j),
                SDL_GetNumJoystickButtons(j), SDL_GetNumJoystickHats(j), SDL_GetNumJoystickBalls(j),
                static_cast<int>(SDL_GetJoystickType(j)));
            SDL_CloseJoystick(j);
        }
        if (!SDL_IsGamepad(id)) {
            char* mapping = SDL_GetGamepadMappingForID(id);
            Say("pad[%d]: SDL has no gamepad mapping for it (%s); SDL_GetGamepadMappingForID: %s", i, SDL_GetError(),
                mapping ? mapping : "none");
            SDL_free(mapping);
            continue;
        }
        SDL_Gamepad* pad = SDL_OpenGamepad(id);
        if (!pad) {
            Say("pad[%d]: SDL_OpenGamepad failed: %s", i, SDL_GetError());
            continue;
        }
        const bool nintendo = SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_B;
        Say("pad[%d]: gamepad \"%s\", type %s (%d), real type %s, layout %s (the game's test: SOUTH labelled B)", i,
            SDL_GetGamepadName(pad) ? SDL_GetGamepadName(pad) : "?", GamepadTypeName(SDL_GetGamepadType(pad)),
            static_cast<int>(SDL_GetGamepadType(pad)), GamepadTypeName(SDL_GetRealGamepadType(pad)),
            nintendo ? "Nintendo" : "Xbox");
        if (char* mapping = SDL_GetGamepadMapping(pad)) {
            Say("pad[%d]: mapping %s", i, mapping);
            SDL_free(mapping);
        } else {
            Say("pad[%d]: no mapping: %s", i, SDL_GetError());
        }
        std::string buttons, axes;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b)
            if (SDL_GamepadHasButton(pad, static_cast<SDL_GamepadButton>(b))) {
                const char* n = SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(b));
                buttons += std::string(buttons.empty() ? "" : " ") + (n ? n : "?");
                if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b))) buttons += "(down)";
            }
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a)
            if (SDL_GamepadHasAxis(pad, static_cast<SDL_GamepadAxis>(a))) {
                const char* n = SDL_GetGamepadStringForAxis(static_cast<SDL_GamepadAxis>(a));
                char v[16];
                std::snprintf(v, sizeof v, "=%d", SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(a)));
                axes += std::string(axes.empty() ? "" : " ") + (n ? n : "?") + v;
            }
        Say("pad[%d]: buttons: %s", i, buttons.empty() ? "none" : buttons.c_str());
        Say("pad[%d]: axes at rest: %s", i, axes.empty() ? "none" : axes.c_str());
        SDL_CloseGamepad(pad);
    }
    SDL_free(joys);
}

// --- the answers on the screen ---------------------------------------------------------------

bool Show(SDL_Window* window) {
    SDL_Renderer* r = SDL_CreateRenderer(window, nullptr);
    if (!r) {
        Say("screen: SDL_CreateRenderer failed: %s (the answers are in logcat alone)", SDL_GetError());
        return false;
    }
    Say("screen: renderer %s", SDL_GetRendererName(r));
    // Every joystick stays open from here, so that each press is an event: the
    // lines below are what a mapping for a pad SDL does not know is read from
    // (the joystick's own button and axis numbers, not a gamepad's names).
    Say("== Presses (press each control once; each line is a joystick button, axis or hat)");
    int nOpen = 0;
    if (SDL_JoystickID* joys = SDL_GetJoysticks(&nOpen)) {
        for (int i = 0; i < nOpen; ++i)
            if (!SDL_OpenJoystick(joys[i])) Say("press: SDL_OpenJoystick failed: %s", SDL_GetError());
        SDL_free(joys);
    }
    int axisSide[32] = {};   // -1, 0 or 1: which side of rest each axis was last said to be on
    for (bool running = true; running;) {
        int w = 0, h = 0;
        SDL_GetRenderOutputSize(r, &w, &h);
        SDL_SetRenderScale(r, 1.0f, 1.0f);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
        SDL_SetRenderDrawColor(r, 220, 220, 220, 255);
        // Two columns of 8-pixel text when one does not hold them; a line is
        // cut at its column's width.
        const int lineH = 9, n = static_cast<int>(g_lines.size());
        const int perCol = h / lineH > 0 ? h / lineH : 1;
        const int cols = n > perCol ? 2 : 1;
        const int colW = w / cols, chars = colW / SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE - 1;
        // The last lines when there are more than the screen holds, so that a
        // press shows as it is made.
        const int first = n > perCol * cols ? n - perCol * cols : 0;
        for (int i = first; i < n; ++i) {
            std::string s = g_lines[i].substr(0, chars > 0 ? static_cast<std::size_t>(chars) : 0);
            SDL_RenderDebugText(r, static_cast<float>(((i - first) / perCol) * colW + 2),
                                static_cast<float>(((i - first) % perCol) * lineH + 2), s.c_str());
        }
        SDL_RenderPresent(r);
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 100)) continue;
        do {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_TERMINATING) running = false;
            else if (e.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN) Say("press: button %d down", e.jbutton.button);
            else if (e.type == SDL_EVENT_JOYSTICK_BUTTON_UP) Say("press: button %d up", e.jbutton.button);
            else if (e.type == SDL_EVENT_JOYSTICK_HAT_MOTION) Say("press: hat %d value %d", e.jhat.hat, e.jhat.value);
            else if (e.type == SDL_EVENT_JOYSTICK_AXIS_MOTION && e.jaxis.axis < 32) {
                const int side = e.jaxis.value > 16000 ? 1 : e.jaxis.value < -16000 ? -1 : 0;
                if (side != axisSide[e.jaxis.axis]) {
                    axisSide[e.jaxis.axis] = side;
                    Say("press: axis %d %s (value %d)", e.jaxis.axis, side > 0 ? "high" : side < 0 ? "low" : "middle",
                        e.jaxis.value);
                }
            }
        } while (SDL_PollEvent(&e));
    }
    SDL_DestroyRenderer(r);
    return true;
}

}  // namespace

int main(int, char**) {
    SDL_SetLogOutputFunction(SdlLog, nullptr);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_VERBOSE);
    Say("== bof3x GPU and pad probe (docs/android-round.md N0-p; android/native/gpu_pad_probe.cpp)");
    Say("device: %s %s (%s), Android %s, API %s, ABI %s, hardware %s", Prop("ro.product.manufacturer").c_str(),
        Prop("ro.product.model").c_str(), Prop("ro.product.device").c_str(), Prop("ro.build.version.release").c_str(),
        Prop("ro.build.version.sdk").c_str(), Prop("ro.product.cpu.abi").c_str(), Prop("ro.hardware").c_str());
    Say("device: ro.hardware.vulkan %s, ro.hardware.egl %s, ro.board.platform %s", Prop("ro.hardware.vulkan").c_str(),
        Prop("ro.hardware.egl").c_str(), Prop("ro.board.platform").c_str());
    const int v = SDL_GetVersion();
    Say("SDL %d.%d.%d (%s)", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v), SDL_GetRevision());
    // A device whose screen is off pauses the activity; SDL then blocks its
    // event calls until it resumes. The probe reads on and says what the
    // missing window cost it.
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        Say("Fatal: SDL_Init(SDL_INIT_VIDEO) failed: %s", SDL_GetError());
        return 1;
    }
    Gpu g;
    g.window = SDL_CreateWindow("bof3x probe", 0, 0, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!g.window) {
        Say("Fatal: SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    int ww = 0, wh = 0;
    SDL_GetWindowSizeInPixels(g.window, &ww, &wh);
    Say("window %d x %d pixels, video driver %s", ww, wh, SDL_GetCurrentVideoDriver());

    ReadVulkan();
    AskSupport();
    AskDevice(g);
    if (g.device) {
        if (g.claimed) SDL_ReleaseWindowFromGPUDevice(g.device, g.window);
        SDL_DestroyGPUDevice(g.device);
        g.device = nullptr;
    }
    ReadPads(3000);
    Say("== verdict: %s", g.missing == 0 ? "the driver gives everything the game's SDL GPU backend asks (above)"
                                         : "the driver lacks what the lines marked NO name");
    Say("missing: %d", g.missing);
    Say("== done (press Back or Home to leave)");
    Show(g.window);
    SDL_DestroyWindow(g.window);
    SDL_Quit();
    return 0;
}
