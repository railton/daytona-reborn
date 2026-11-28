// Fullscreen copy of an 8-bit sRGB texture into PQ. Same chain as
// app::hdr10_pq_expanded in src/app/hdr10_encode.h: the game's light kept
// up to a knee, its brightest parts raised smoothly to the display's peak,
// the bloom's glow (16-bit float light, GpuRenderer::glow) added above the
// 8-bit picture, then PQ. The texture is UNORM: Sample returns the stored
// code divided by 255, and this shader decodes sRGB.
// Register layout matches the lens pass in home.hlsl.

struct Quad {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

Quad vs_hdr10(uint vertex : SV_VertexID) {
    Quad o;
    o.uv = float2((vertex << 1) & 2, vertex & 2);
    o.position = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

#ifdef __spirv__
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]]
#endif
Texture2D<float4> scene : register(t0, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]]
#endif
SamplerState source : register(s0, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]]
#endif
Texture2D<float4> glow : register(t1, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]]
#endif
SamplerState glow_smp : register(s1, space2);

cbuffer Hdr10Settings : register(b0, space3) {
    float paper_white_nits;
    // Display curve for the game's levels. 0: the sRGB curve of a PC
    // display (the reference). Otherwise a power law, as on an arcade CRT
    // (about 2.4): levels = light^(1/gamma).
    float display_gamma;
    // Colour saturation in light (1 = unchanged): each colour moves away
    // from the grey of the same luminance (BT.709 weights), not clipped here.
    float display_saturation;
    // The HDR range: the display's peak (cd/m2; at most the paper white: no
    // expansion) and the knee in light below which nothing changes.
    float peak_nits;
    float knee;
    // The glow (ps_hdr10 only): its strength (0 none) and the rectangle of
    // the output it covers, uv x0, y0, x1, y1.
    float glow_strength;
    float2 pad;
    float4 glow_rect;
};

float3 saturate_light(float3 light) {
    const float y = dot(light, float3(0.2126, 0.7152, 0.0722));
    return max(y + (light - y) * display_saturation, 0.0);
}

// app::srgb_to_linear. Below 0.04045 the slope is 1/12.92.
float srgb_to_linear(float encoded) {
    if (encoded <= 0.04045) return encoded / 12.92;
    return pow((encoded + 0.055) / 1.055, 2.4);
}

// app::linear_to_srgb.
float linear_to_srgb(float light) {
    if (light <= 0.0031308) return light * 12.92;
    return 1.055 * pow(light, 1.0 / 2.4) - 0.055;
}

// The light a level stands for, through the chosen display curve.
float level_to_linear(float level) {
    return display_gamma > 0.0 ? pow(max(level, 0.0), display_gamma) : srgb_to_linear(level);
}

// app::bt709_to_bt2020, rows of kBt709ToBt2020.
float3 bt709_to_bt2020(float3 color) {
    const float3x3 kBt709ToBt2020 = float3x3(
        0.6274, 0.3293, 0.0433,
        0.0691, 0.9195, 0.0114,
        0.0164, 0.0880, 0.8956);
    return mul(kBt709ToBt2020, color);
}

// app::hdr10_pq_nits.
float hdr10_pq_nits(float nits) {
    const float m1 = 2610.0 / 16384.0;
    const float m2 = 2523.0 / 32.0;
    const float c1 = 3424.0 / 4096.0;
    const float c2 = 2413.0 / 128.0;
    const float c3 = 2392.0 / 128.0;
    const float shaped = pow(clamp(nits, 0.0, 10000.0) / 10000.0, m1);
    return pow((c1 + c2 * shaped) / (1.0 + c3 * shaped), m2);
}

// app::hdr_expand_rgb: the shoulder on the luminance, hue kept.
float3 hdr_expand_rgb(float3 light, float ratio) {
    const float y = dot(light, float3(0.2126, 0.7152, 0.0722));
    if (y <= knee || ratio <= 1.0) return light;
    const float yc = min(y, 1.0);
    const float t = (yc - knee) / (1.0 - knee);
    const float scale = (yc + (ratio - 1.0) * t * t) / y;
    return min(light * scale, max(ratio, 1.0));
}

float4 ps_hdr10(Quad i) : SV_Target {
    const float4 texel = scene.Sample(source, i.uv);
    const float ratio = peak_nits / paper_white_nits;
    float3 light = hdr_expand_rgb(saturate_light(
        float3(level_to_linear(texel.r), level_to_linear(texel.g), level_to_linear(texel.b))), ratio);
    if (glow_strength > 0.0) {
        const float2 at = (i.uv - glow_rect.xy) / (glow_rect.zw - glow_rect.xy);
        if (all(at >= 0.0) && all(at <= 1.0))
            light += glow.SampleLevel(glow_smp, at, 0.0).rgb * glow_strength;
    }
    const float3 container = bt709_to_bt2020(min(light, ratio));
    return float4(hdr10_pq_nits(container.r * paper_white_nits), hdr10_pq_nits(container.g * paper_white_nits),
                  hdr10_pq_nits(container.b * paper_white_nits), 1);
}

// SDR output with the display curve: the levels are re-encoded for the
// sRGB display, so that it shows the light the chosen curve gives them.
float4 ps_sdr_curve(Quad i) : SV_Target {
    const float4 texel = scene.Sample(source, i.uv);
    const float3 light = min(saturate_light(
        float3(level_to_linear(texel.r), level_to_linear(texel.g), level_to_linear(texel.b))), 1.0);
    return float4(linear_to_srgb(light.r), linear_to_srgb(light.g), linear_to_srgb(light.b), 1);
}
