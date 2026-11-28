// AMD FidelityFX FSR 1 for the window (GpuRenderer::upscale): EASU enlarges
// the game's frame to the window's pixels, RCAS sharpens it. The algorithms
// are AMD's, unmodified, in ffx/ (MIT, THIRD_PARTY.md); this file only binds
// them to SDL_GPU's resources and draws them as full-screen triangles (the
// vertex shader is m2.hlsl's vs_post). The 32-bit paths are used: no 16-bit
// types, so the same code compiles to SPIR-V, DXIL and MSL.
//
// The input is the frame as stored (8-bit levels, sRGB-like): the
// perceptual space FSR 1 expects.

#define A_GPU 1
#define A_HLSL 1
#include "ffx/ffx_a.h"

struct Fsr {
    float2 src_size;  // the image's pixels in the source (the part shown)
    float2 tex_size;  // the source texture's pixels (level 0)
    float2 dst_size;  // the output's pixels
    float2 dst_origin; // the output's top-left pixel in the render target
    float sharpness;  // RCAS: stops below the maximum (0 = the most)
    float3 pad;
};
[[vk::binding(0, 3)]] cbuffer FsrUBO : register(b0, space3) { Fsr fsr; };
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> fsr_src : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState fsr_smp : register(s0, space2);

#define FSR_EASU_F 1
AF4 FsrEasuRF(AF2 p) { return fsr_src.GatherRed(fsr_smp, p); }
AF4 FsrEasuGF(AF2 p) { return fsr_src.GatherGreen(fsr_smp, p); }
AF4 FsrEasuBF(AF2 p) { return fsr_src.GatherBlue(fsr_smp, p); }

#define FSR_RCAS_F 1
// The 3 x 3 neighbourhood, clamped to the image (Vulkan does not promise
// zeros outside a texture as Direct3D does).
AF4 FsrRcasLoadF(ASU2 p) {
    const int2 last = int2(fsr.src_size) - 1;
    return fsr_src.Load(int3(clamp(int2(p), int2(0, 0), last), 0));
}
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}

#include "ffx/ffx_fsr1.h"

struct FsrIn {
    float4 pos : SV_Position;
};

// EASU: the source's part src_size (of a texture tex_size) to dst_size.
float4 ps_fsr_easu(FsrIn i) : SV_Target {
    AU4 con0, con1, con2, con3;
    FsrEasuCon(con0, con1, con2, con3, fsr.src_size.x, fsr.src_size.y, fsr.tex_size.x, fsr.tex_size.y,
               fsr.dst_size.x, fsr.dst_size.y);
    AF3 c;
    FsrEasuF(c, AU2(i.pos.xy - fsr.dst_origin), con0, con1, con2, con3);
    return float4(c, 1.0);
}

// RCAS: the source's pixels one to one (src_size = dst_size), sharpened.
float4 ps_fsr_rcas(FsrIn i) : SV_Target {
    AU4 con;
    FsrRcasCon(con, fsr.sharpness);
    AF3 c;
    FsrRcasF(c.r, c.g, c.b, AU2(i.pos.xy - fsr.dst_origin), con);
    return float4(c, 1.0);
}
