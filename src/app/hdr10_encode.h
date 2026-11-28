// HDR10 placement of linear SDR. No SDL and no display dependency.
// A value of 1 is kHdr10PaperWhiteNits. BT.709 primaries are written into a
// BT.2020 container with the same colors; the matrix does not widen the gamut.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace app {

inline constexpr float kHdr10PaperWhiteNits = 200.f;
inline constexpr float kHdr10PeakNits = 10000.f;

struct Hdr10Rgb {
    float r = 0.f, g = 0.f, b = 0.f;
};

// Linear BT.709 to linear BT.2020. Each row sums to 1.
inline constexpr float kBt709ToBt2020[3][3] = {
    {0.6274f, 0.3293f, 0.0433f},
    {0.0691f, 0.9195f, 0.0114f},
    {0.0164f, 0.0880f, 0.8956f},
};

inline Hdr10Rgb bt709_to_bt2020(Hdr10Rgb color) {
    Hdr10Rgb out;
    out.r = kBt709ToBt2020[0][0] * color.r + kBt709ToBt2020[0][1] * color.g + kBt709ToBt2020[0][2] * color.b;
    out.g = kBt709ToBt2020[1][0] * color.r + kBt709ToBt2020[1][1] * color.g + kBt709ToBt2020[1][2] * color.b;
    out.b = kBt709ToBt2020[2][0] * color.r + kBt709ToBt2020[2][1] * color.g + kBt709ToBt2020[2][2] * color.b;
    return out;
}

// IEC 61966-2-1. encoded is an sRGB channel in 0..1, not a byte.
inline float srgb_to_linear(float encoded) {
    if (encoded <= 0.04045f) return encoded / 12.92f;
    return std::pow((encoded + 0.055f) / 1.055f, 2.4f);
}

inline float srgb8_to_linear(std::uint8_t channel) {
    return srgb_to_linear(float(channel) / 255.f);
}

// SMPTE ST 2084. linear_sdr is 0..1 and is scaled by the paper white.
// The result is the PQ signal, also 0..1.
inline float hdr10_pq(float linear_sdr) {
    constexpr float m1 = 2610.f / 16384.f;
    constexpr float m2 = 2523.f / 32.f;
    constexpr float c1 = 3424.f / 4096.f;
    constexpr float c2 = 2413.f / 128.f;
    constexpr float c3 = 2392.f / 128.f;
    const float nits = std::clamp(linear_sdr, 0.f, 1.f) * kHdr10PaperWhiteNits;
    const float shaped = std::pow(nits / kHdr10PeakNits, m1);
    return std::pow((c1 + c2 * shaped) / (1.f + c3 * shaped), m2);
}

// SMPTE ST 2084 of an absolute light, cd/m2 (0..10000), to the PQ signal 0..1.
inline float hdr10_pq_nits(float nits) {
    constexpr float m1 = 2610.f / 16384.f;
    constexpr float m2 = 2523.f / 32.f;
    constexpr float c1 = 3424.f / 4096.f;
    constexpr float c2 = 2413.f / 128.f;
    constexpr float c3 = 2392.f / 128.f;
    const float shaped = std::pow(std::clamp(nits, 0.f, kHdr10PeakNits) / kHdr10PeakNits, m1);
    return std::pow((c1 + c2 * shaped) / (1.f + c3 * shaped), m2);
}

// The HDR range (Settings > Display > HDR): the game's 8-bit picture keeps
// its light up to the knee; above it the brightest parts (white sky, the
// sun, white paint) rise smoothly to the display's peak. In paper-white
// units: 1 is the game's white shown at paper white.
inline constexpr float kHdrKnee = 0.6f;        // light (0..1) below which nothing changes (sRGB level ~0.8)
inline constexpr float kHdrPeakNits = 500.f;   // the default peak, cd/m2
inline constexpr float kHdrLuma[3] = {0.2126f, 0.7152f, 0.0722f}; // BT.709

// The shoulder on a light y (0..1, paper-white units): y below the knee,
// above it y + (peak_ratio - 1) t^2 with t 0 at the knee and 1 at y = 1.
// Monotonic, continuous with its slope at the knee, and peak_ratio at 1.
// peak_ratio = peak / paper white; at most 1: no expansion.
inline float hdr_expand(float y, float peak_ratio, float knee = kHdrKnee) {
    y = std::clamp(y, 0.f, 1.f);
    if (peak_ratio <= 1.f || y <= knee) return y;
    const float t = (y - knee) / (1.f - knee);
    return y + (peak_ratio - 1.f) * t * t;
}

// The shoulder on a colour by its luminance (BT.709 weights): its hue and
// saturation kept, a saturated colour (low luminance) left as it is, near
// whites raised. No channel above peak_ratio.
inline Hdr10Rgb hdr_expand_rgb(Hdr10Rgb light, float peak_ratio, float knee = kHdrKnee) {
    const float y = kHdrLuma[0] * light.r + kHdrLuma[1] * light.g + kHdrLuma[2] * light.b;
    if (y <= knee || peak_ratio <= 1.f) return light;
    const float scale = hdr_expand(y, peak_ratio, knee) / y;
    const float top = std::max(peak_ratio, 1.f);
    return {std::min(light.r * scale, top), std::min(light.g * scale, top), std::min(light.b * scale, top)};
}

// 8-bit sRGB pixel through the HDR range: decode, shoulder, BT.709 to
// BT.2020, PQ of (light x paper white). glow: light added (the bloom's) on
// top, in the same units, BT.709. Same chain as ps_hdr10.
inline Hdr10Rgb hdr10_pq_expanded(std::uint8_t r, std::uint8_t g, std::uint8_t b, float paper_white, float peak,
                                  Hdr10Rgb glow = {}) {
    const float ratio = peak / paper_white;
    Hdr10Rgb light = hdr_expand_rgb({srgb8_to_linear(r), srgb8_to_linear(g), srgb8_to_linear(b)}, ratio);
    light = {std::min(light.r + glow.r, ratio), std::min(light.g + glow.g, ratio), std::min(light.b + glow.b, ratio)};
    const Hdr10Rgb c = bt709_to_bt2020(light);
    return {hdr10_pq_nits(c.r * paper_white), hdr10_pq_nits(c.g * paper_white), hdr10_pq_nits(c.b * paper_white)};
}

// 8-bit sRGB pixel to three PQ signals: decode, BT.709 to BT.2020, then PQ.
inline Hdr10Rgb hdr10_pq_from_srgb8(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    const Hdr10Rgb container = bt709_to_bt2020(
        {srgb8_to_linear(r), srgb8_to_linear(g), srgb8_to_linear(b)});
    return {hdr10_pq(container.r), hdr10_pq(container.g), hdr10_pq(container.b)};
}

} // namespace app
