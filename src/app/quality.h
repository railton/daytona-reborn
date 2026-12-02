// Automatic quality (Settings > Enhancements > Image quality, and once at the
// first start): the level a graphics card's measured times recommend, and
// the settings of each level. The measurement is app/gpu/quality_probe.h.
#pragma once

#include "app/config.h"

#include <string>
#include <utility>

namespace app {

enum class QualityLevel { Original, Medium, High, Maximum };

// The arcade's raster (496 x 384) enlarged `requested` times (1..4), but
// never past the screen: the largest factor whose height is at most the
// screen's (10 % over allowed: 3x, 1152 lines, on a 1080-line screen).
// Drawing more lines than the screen shows only costs the graphics card.
constexpr int kArcadeHeight = 384, kArcadeWidth = 496;
constexpr int arcade_scale_for(int requested, int screen_height) {
    int fit = 1;
    while (fit < 4 && kArcadeHeight * (fit + 1) * 10 <= screen_height * 11) ++fit;
    const int want = requested < 1 ? 1 : requested > 4 ? 4 : requested;
    return screen_height > 0 && want > fit ? fit : want;
}

// GPU milliseconds a frame of each level's stand-in (GpuRenderer::draw_benchmark), < 0 not measured.
struct QualityTimes {
    double maximum = -1, high = -1, medium = -1;
};

// A level fits when its stand-in takes at most half a 60 Hz frame: the rest
// is for the parts the stand-in leaves out (the tilemaps, the cars' passes,
// the display passes, the interface) and a margin.
constexpr double kQualityBudgetMs = 8.0;

// The highest level measured within the budget; Original if none.
constexpr QualityLevel pick_quality(const QualityTimes &t) {
    auto fits = [](double ms) { return ms >= 0 && ms <= kQualityBudgetMs; };
    if (fits(t.maximum)) return QualityLevel::Maximum;
    if (fits(t.high)) return QualityLevel::High;
    if (fits(t.medium)) return QualityLevel::Medium;
    return QualityLevel::Original;
}

// The settings of a level. native_modes: the screen's own resolution exists
// (Direct3D 12, Vulkan); else Maximum draws at 4 times the arcade's. The
// arcade multiples are drawn at most at the screen's size (arcade_scale_for).
// Original turns the image enhancements off; the renderer stays as it is.
// High and Maximum add the smooth menus and HUD (0.03 ms measured), Maximum
// the 3D scenery and the always-detailed opponents (a recent processor:
// +0.15 and +0.38 ms at the 99th percentile measured, 27/11; they apply at
// the next start). The display's smooth pacing is set (it acts only on a
// 57.52 or 115.05 Hz display). The screen effects (bloom, CRT) are a matter
// of taste: never touched. FSR 1 (the window's scaling, about 0.1 ms) is on
// at every level but Original.
inline void apply_quality(Config &cfg, QualityLevel level, bool native_modes) {
    const bool on = level != QualityLevel::Original;
    if (on) cfg.renderer = "hardware";
    switch (level) {
    case QualityLevel::Maximum:
        cfg.supersampling = native_modes ? Config::kNativeResolution : 4;
        cfg.msaa = 4, cfg.aniso = 16;
        break;
    case QualityLevel::High:
        cfg.supersampling = 4, cfg.msaa = 4, cfg.aniso = 16;
        break;
    case QualityLevel::Medium:
        cfg.supersampling = 2, cfg.msaa = 2, cfg.aniso = 4;
        break;
    case QualityLevel::Original:
        cfg.supersampling = 1, cfg.msaa = 1, cfg.aniso = 1;
        break;
    }
    const bool high = level == QualityLevel::High || level == QualityLevel::Maximum;
    cfg.smooth_cars = cfg.car_reflections = on;
    cfg.sharp_car_textures = cfg.car_shadows = cfg.smooth_2d = high;
    cfg.scenery_3d = cfg.cars_near_model = level == QualityLevel::Maximum;
    cfg.pace_smooth = true;
    cfg.fsr = on; // the window's scaling: FSR 1 (app/upscale.h), the plain blit for Original
}

// A phone (Android): its own levels, from a Galaxy S23+ (Adreno 740) measured in a race, every option on
// its own and together (30/11): the game's 57.5 ticks a second held at every level; at 60 Hz the frames held
// with every option below at 1x, and fell to 50-54 with 2x on top. No FSR, native modes nor HDR there.
//   Medium:  MSAA 2x, anisotropic 4x, smooth car shading, paint reflections;
//   High:    MSAA 4x, anisotropic 16x, the cars' options, car shadows, the bloom, the stretched race sky,
//            smooth menus and HUD (what the S23+ holds);
//   Maximum: High at 2x the arcade's resolution.
// The probe's stand-ins (app/gpu/quality_probe.h) are measured at the screen's size (maximum), at the arcade's
// largest multiple the screen takes (high: 3x on a 1080-line phone, 10 % over allowed) with MSAA 4x, and at 2x
// with MSAA 2x (medium). A phone's levels draw at 1x or 2x: judged on the 2x stand-in alone. The S23+ took
// 5.7 ms on it (the 3x ones 38 ms) and holds High in a race, not Maximum (50-54 frames/s): High within
// kPhoneHighMs, Maximum within kPhoneMaximumMs (a graphics card twice as fast or more), Medium within kPhoneMediumMs.
// A Galaxy A34 (Mali-G68 MC4, 02/12) took 14.6 ms: in a race, warm, Original ran at 54-58 frames/s and Medium at
// 43-49 (3 races each, interleaved), so Medium wants a graphics card about a third faster than that: 11 ms.
constexpr double kPhoneMaximumMs = 2.5, kPhoneHighMs = 8.0, kPhoneMediumMs = 11.0;
constexpr QualityLevel pick_quality_phone(const QualityTimes &t) {
    const double ms = t.medium;
    if (ms < 0) return QualityLevel::Original;
    return ms <= kPhoneMaximumMs ? QualityLevel::Maximum : ms <= kPhoneHighMs ? QualityLevel::High
         : ms <= kPhoneMediumMs ? QualityLevel::Medium : QualityLevel::Original;
}
inline void apply_quality_phone(Config &cfg, QualityLevel level) {
    const bool on = level != QualityLevel::Original;
    const bool high = level == QualityLevel::High || level == QualityLevel::Maximum;
    cfg.renderer = "hardware"; // a phone: the GPU always (the widescreen picture; lighter than the CPU's)
    cfg.supersampling = level == QualityLevel::Maximum ? 2 : 1;
    cfg.msaa = high ? 4 : on ? 2 : 1;
    cfg.aniso = high ? 16 : on ? 4 : 1;
    cfg.smooth_cars = cfg.car_reflections = on;
    cfg.car_shadows = cfg.bloom = cfg.stretch_backdrop = cfg.smooth_2d = high;
    cfg.sharp_car_textures = cfg.scenery_3d = cfg.cars_near_model = false;
    cfg.fsr = false;
    cfg.quality_level = int(level);
}

// What a level set, for the log.
inline std::string quality_summary(const Config &cfg) {
    std::string s = "renderer " + cfg.renderer + ", resolution " +
                    (cfg.uses_native_resolution() ? std::string("native") : std::to_string(cfg.supersampling) + "x") + ", MSAA " +
                    std::to_string(cfg.msaa) + "x, anisotropic " + std::to_string(cfg.aniso) + "x";
    const std::pair<bool, const char *> options[] = {
        {cfg.smooth_cars, "smooth car shading"}, {cfg.car_reflections, "paint reflections"},
        {cfg.sharp_car_textures, "sharp car textures"}, {cfg.car_shadows, "car shadows"}, {cfg.smooth_2d, "smooth menus and HUD"},
        {cfg.scenery_3d, "3D scenery"}, {cfg.cars_near_model, "detailed opponents"}, {cfg.pace_smooth, "smooth pacing"},
        {cfg.fsr, "FSR 1 scaling"}, {cfg.bloom, "bloom"}, {cfg.stretch_backdrop, "stretched sky"}};
    for (const auto &[on, name] : options)
        if (on) s += std::string(", ") + name;
    return s;
}

} // namespace app
