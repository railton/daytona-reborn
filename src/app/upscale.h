// The window's scaling (Settings > Advanced > Display): the plain bilinear
// blit or AMD FidelityFX FSR 1 (GpuRenderer::upscale, fsr1.hlsl), and the
// native mode's render scale. No SDL: the choices only, unit-tested.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace app {

// What GpuRenderer::upscale does for one frame.
struct UpscalePlan {
    bool easu = false;   // EASU: the frame is smaller than the window's rectangle
    bool reduce = false; // a larger frame (or a mip level) blitted to the rectangle first, for RCAS
    bool rcas = false;   // RCAS sharpening at the rectangle's size
    float rcas_stops = 0; // FsrRcasCon's sharpness: stops below the most (0 = the most)
    bool any() const { return easu || rcas; }
};

// The sharpening amount (0 none .. 1 the most) as RCAS stops: 1 is 0
// stops, 0.5 one stop, a little above 0 nearly two (AMD's range is 0..2).
constexpr float rcas_stops(float sharpen) {
    return 2.0f * (1.0f - std::clamp(sharpen, 0.0f, 1.0f));
}

// src_w x src_h: the frame's pixels at its mip level `lod`; dst_w x dst_h
// the window's rectangle. EASU only enlarges (level 0, no axis smaller);
// anything else is the blit's job, then RCAS if asked.
constexpr UpscalePlan plan_upscale(uint32_t src_w, uint32_t src_h, uint32_t lod, uint32_t dst_w, uint32_t dst_h,
                                   float sharpen) {
    UpscalePlan p;
    if (!src_w || !src_h || !dst_w || !dst_h) return p;
    p.easu = lod == 0 && src_w <= dst_w && src_h <= dst_h && (src_w < dst_w || src_h < dst_h);
    p.rcas = sharpen > 0.0f;
    p.reduce = p.rcas && !p.easu && (lod != 0 || src_w != dst_w || src_h != dst_h);
    p.rcas_stops = p.rcas ? rcas_stops(sharpen) : 0.0f;
    return p;
}

// The native mode's render scale, percent of the screen's pixels each way:
// 100 the screen's own; FSR 1's quality modes below it.
inline constexpr int kRenderScales[] = {100, 77, 67, 59, 50};

constexpr int clamp_render_scale(int percent) {
    auto distance = [](int a, int b) { return a > b ? a - b : b - a; };
    int best = 100;
    for (int s : kRenderScales)
        if (distance(s, percent) < distance(best, percent)) best = s;
    return best;
}

// One side drawn at `percent` of `pixels`, at least 1.
inline uint32_t scaled_side(uint32_t pixels, int percent) {
    const long v = std::lround(double(pixels) * clamp_render_scale(percent) / 100.0);
    return uint32_t(std::max(1L, v));
}

} // namespace app
