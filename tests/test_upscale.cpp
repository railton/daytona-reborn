// The window's scaling choices (app/upscale.h): when FSR 1's passes run, the
// sharpening amount as RCAS stops, the native render scale. No GPU.

#include "app/upscale.h"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "upscale: %s\n", message);
        ++failures;
    }
}
}

int main() {
    // enlarged: EASU, RCAS when asked, no reduction first
    auto p = app::plan_upscale(2251, 965, 0, 3360, 1440, 0.5f);
    check(p.easu && p.rcas && !p.reduce && p.any(), "67 % of 3440 x 1440: EASU then RCAS");
    check(std::fabs(p.rcas_stops - 1.0f) < 1e-6f, "50 % sharpening is one stop");
    p = app::plan_upscale(2251, 965, 0, 3360, 1440, 0.0f);
    check(p.easu && !p.rcas && !p.reduce, "no sharpening: EASU alone");
    // one to one: RCAS alone, straight from the frame
    p = app::plan_upscale(3360, 1440, 0, 3360, 1440, 0.5f);
    check(!p.easu && p.rcas && !p.reduce, "native 1:1: RCAS alone, no blit");
    p = app::plan_upscale(3360, 1440, 0, 3360, 1440, 0.0f);
    check(!p.any(), "native 1:1 without sharpening: nothing (the plain blit)");
    // larger than the window, or a mip level: the blit reduces, then RCAS
    p = app::plan_upscale(1984, 1536, 0, 1440, 1080, 0.5f);
    check(!p.easu && p.rcas && p.reduce, "4x arcade on 1080p: reduce then RCAS");
    p = app::plan_upscale(992, 768, 1, 1920, 1080, 0.5f);
    check(!p.easu && p.reduce, "a mip level is never EASU's input (it gathers level 0)");
    p = app::plan_upscale(1984, 1536, 0, 1440, 1080, 0.0f);
    check(!p.any(), "reduction without sharpening: the plain blit");
    // one axis larger, the other smaller: not EASU (it only enlarges)
    p = app::plan_upscale(2000, 900, 0, 1920, 1080, 0.0f);
    check(!p.easu, "mixed axes: not EASU");
    // the arcade's own 496 x 384 to 1440 lines: EASU, far past 2x
    p = app::plan_upscale(496, 384, 0, 1860, 1440, 0.2f);
    check(p.easu, "the arcade's resolution enlarged by EASU");
    check(!app::plan_upscale(0, 384, 0, 1860, 1440, 1.0f).any(), "an empty frame: nothing");

    // sharpening amount to stops: 1 the most (0), 0 two stops, monotonic
    check(app::rcas_stops(1.0f) == 0.0f && app::rcas_stops(0.0f) == 2.0f, "stops range 0..2");
    check(app::rcas_stops(2.0f) == 0.0f && app::rcas_stops(-1.0f) == 2.0f, "out of range clamped");
    for (int i = 0; i < 100; ++i)
        if (!(app::rcas_stops(float(i + 1) / 100.0f) < app::rcas_stops(float(i) / 100.0f))) {
            check(false, "more sharpening is fewer stops");
            break;
        }

    // render scale: the listed percents, anything else to the nearest
    check(app::clamp_render_scale(100) == 100 && app::clamp_render_scale(67) == 67 &&
          app::clamp_render_scale(50) == 50, "listed scales kept");
    check(app::clamp_render_scale(0) == 50 && app::clamp_render_scale(1000) == 100 &&
          app::clamp_render_scale(70) == 67 && app::clamp_render_scale(75) == 77, "others to the nearest");
    check(app::scaled_side(3440, 67) == 2305 && app::scaled_side(1440, 67) == 965, "67 % of 3440 x 1440");
    check(app::scaled_side(1920, 50) == 960 && app::scaled_side(1, 50) == 1, "50 %, never 0");
    check(app::scaled_side(1080, 100) == 1080, "100 % is the screen's");

    if (failures) return 1;
    std::printf("upscale: all checks passed\n");
    return 0;
}
