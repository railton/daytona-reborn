#pragma once

#include <SDL3/SDL_gpu.h>
#include "app/gpu/hdr10_shaders_gen.h"
#include "app/hdr10_encode.h"

namespace app {

class Hdr10Present {
public:
    static constexpr auto scene_format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    static constexpr auto output_format = SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM;

    // display_gamma: 0 keeps the sRGB curve (the reference); otherwise the
    // game's levels are shown through a power law (an arcade CRT: ~2.4).
    // sdr: an 8-bit SDR output re-encoded for the sRGB display, instead of
    // PQ, for the display curve without HDR10.
    // display_saturation: 1 leaves the colours as they are; above 1 more vivid.
    // HDR10: the game's white at paper_white cd/m2; set_range raises its
    // brightest parts to the display's peak (app::hdr_expand_rgb).
    explicit Hdr10Present(SDL_GPUDevice *device, float paper_white = kHdr10PaperWhiteNits,
                          float display_gamma = 0.0f, bool sdr = false, float display_saturation = 1.0f)
        : device_(device), uniforms_{paper_white, display_gamma, display_saturation, paper_white, kHdrKnee},
          sdr_(sdr) {}
    float display_gamma() const { return uniforms_.display_gamma; }
    // peak <= paper_white: no expansion (the 8-bit picture as it is, in PQ).
    void set_range(float paper_white, float peak) {
        uniforms_.paper_white = paper_white;
        uniforms_.peak = peak;
    }
    // The bloom's glow for the next compose (GpuRenderer::glow, light,
    // BT.709) over the output's rectangle (pixels), times strength; nullptr
    // or 0: none.
    void set_glow(SDL_GPUTexture *glow, float strength, float x, float y, float w, float h, float out_w, float out_h) {
        glow_ = strength > 0.0f && out_w > 0 && out_h > 0 ? glow : nullptr;
        uniforms_.glow_strength = glow_ ? strength : 0.0f;
        uniforms_.glow_rect[0] = x / out_w, uniforms_.glow_rect[1] = y / out_h;
        uniforms_.glow_rect[2] = (x + w) / out_w, uniforms_.glow_rect[3] = (y + h) / out_h;
    }
    Hdr10Present(const Hdr10Present &) = delete;
    Hdr10Present &operator=(const Hdr10Present &) = delete;
    ~Hdr10Present() { reset(); }

    bool init() {
        // the device's shader format: SPIR-V (Vulkan), DXIL (Direct3D 12), MSL (Metal)
        const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device_);
        auto make = [&](SDL_GPUShaderStage stage, const char *entry, const unsigned char *spv, size_t spv_size,
                        const unsigned char *dxil, size_t dxil_size, const char *msl, Uint32 samplers) {
            SDL_GPUShaderCreateInfo shader{};
            shader.stage = stage;
            shader.num_samplers = samplers;
            shader.num_uniform_buffers = stage == SDL_GPU_SHADERSTAGE_FRAGMENT ? 1 : 0;
            if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
                shader.format = SDL_GPU_SHADERFORMAT_SPIRV, shader.code = spv, shader.code_size = spv_size;
                shader.entrypoint = "main";
            } else if (formats & SDL_GPU_SHADERFORMAT_DXIL) {
                shader.format = SDL_GPU_SHADERFORMAT_DXIL, shader.code = dxil, shader.code_size = dxil_size;
                shader.entrypoint = entry;
            } else if (formats & SDL_GPU_SHADERFORMAT_MSL) {
                shader.format = SDL_GPU_SHADERFORMAT_MSL, shader.code = reinterpret_cast<const Uint8 *>(msl);
                shader.code_size = SDL_strlen(msl), shader.entrypoint = "main0";
            } else {
                return static_cast<SDL_GPUShader *>(nullptr);
            }
            return SDL_CreateGPUShader(device_, &shader);
        };
        auto *vs = make(SDL_GPU_SHADERSTAGE_VERTEX, "vs_hdr10", k_vs_hdr10_spv, sizeof k_vs_hdr10_spv, k_vs_hdr10_dxil,
                        sizeof k_vs_hdr10_dxil, k_vs_hdr10_msl, 0);
        if (!vs) return false;
        auto *ps = sdr_ ? make(SDL_GPU_SHADERSTAGE_FRAGMENT, "ps_sdr_curve", k_ps_sdr_curve_spv,
                               sizeof k_ps_sdr_curve_spv, k_ps_sdr_curve_dxil, sizeof k_ps_sdr_curve_dxil,
                               k_ps_sdr_curve_msl, 1)
                        : make(SDL_GPU_SHADERSTAGE_FRAGMENT, "ps_hdr10", k_ps_hdr10_spv, sizeof k_ps_hdr10_spv,
                               k_ps_hdr10_dxil, sizeof k_ps_hdr10_dxil, k_ps_hdr10_msl, 2);
        if (ps) {
            SDL_GPUColorTargetDescription color{};
            color.format = sdr_ ? scene_format : output_format;
            SDL_GPUGraphicsPipelineCreateInfo pipeline{};
            pipeline.vertex_shader = vs;
            pipeline.fragment_shader = ps;
            pipeline.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
            pipeline.target_info.color_target_descriptions = &color;
            pipeline.target_info.num_color_targets = 1;
            pipeline_ = SDL_CreateGPUGraphicsPipeline(device_, &pipeline);
            SDL_ReleaseGPUShader(device_, ps);
        }
        SDL_ReleaseGPUShader(device_, vs);
        if (!pipeline_) return false;

        SDL_GPUSamplerCreateInfo sampler{};
        sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_NEAREST;
        sampler.address_mode_u = sampler.address_mode_v = sampler.address_mode_w =
            SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler_ = SDL_CreateGPUSampler(device_, &sampler);
        sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_LINEAR; // the glow, a quarter of the size
        glow_sampler_ = SDL_CreateGPUSampler(device_, &sampler);
        return sampler_ != nullptr && glow_sampler_ != nullptr;
    }

    SDL_GPUTexture *scene(Uint32 width, Uint32 height) {
        if (scene_ && width == width_ && height == height_) return scene_;
        const SDL_GPUTextureCreateInfo info{SDL_GPU_TEXTURETYPE_2D, scene_format,
            SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
            width, height, 1, 1, SDL_GPU_SAMPLECOUNT_1, 0};
        auto *next = SDL_CreateGPUTexture(device_, &info);
        if (!next) return nullptr;
        if (scene_) SDL_ReleaseGPUTexture(device_, scene_);
        scene_ = next;
        width_ = width;
        height_ = height;
        return scene_;
    }

    bool compose(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *output) const {
        SDL_GPUColorTargetInfo color{};
        color.texture = output;
        color.load_op = SDL_GPU_LOADOP_DONT_CARE;
        color.store_op = SDL_GPU_STOREOP_STORE;
        auto *pass = SDL_BeginGPURenderPass(cmd, &color, 1, nullptr);
        if (!pass) return false;
        SDL_BindGPUGraphicsPipeline(pass, pipeline_);
        const SDL_GPUTextureSamplerBinding sources[2] = {{scene_, sampler_},
                                                         {glow_ ? glow_ : scene_, glow_sampler_}};
        SDL_BindGPUFragmentSamplers(pass, 0, sources, sdr_ ? 1 : 2);
        SDL_PushGPUFragmentUniformData(cmd, 0, &uniforms_, sizeof(uniforms_));
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
        return true;
    }

    void reset() {
        if (scene_) SDL_ReleaseGPUTexture(device_, scene_);
        if (sampler_) SDL_ReleaseGPUSampler(device_, sampler_);
        if (glow_sampler_) SDL_ReleaseGPUSampler(device_, glow_sampler_);
        if (pipeline_) SDL_ReleaseGPUGraphicsPipeline(device_, pipeline_);
        scene_ = nullptr;
        sampler_ = nullptr;
        glow_sampler_ = nullptr;
        glow_ = nullptr;
        pipeline_ = nullptr;
    }

private:
    struct Uniforms { // hdr10_compose.hlsl Hdr10Settings
        float paper_white;
        float display_gamma;
        float display_saturation;
        float peak;
        float knee;
        float glow_strength = 0.0f;
        float padding[2] = {};
        float glow_rect[4] = {};
    };
    SDL_GPUDevice *device_;
    Uniforms uniforms_;
    bool sdr_ = false;
    SDL_GPUTexture *scene_ = nullptr;
    SDL_GPUSampler *sampler_ = nullptr, *glow_sampler_ = nullptr;
    SDL_GPUTexture *glow_ = nullptr;
    SDL_GPUGraphicsPipeline *pipeline_ = nullptr;
    Uint32 width_ = 0;
    Uint32 height_ = 0;
};

} // namespace app
