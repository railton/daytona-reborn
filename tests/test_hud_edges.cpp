// Widescreen, gauges at the screen edges: the lap times stay at the left edge
// however many laps they list. No game data: solid characters, and a polygon
// where the race's condition panel is.
#include "runtime/video.h"

#include <algorithm>
#include <cstdio>
#include <vector>

int main() {
    int errors = 0;
    std::vector<uint8_t> chars(0x80000), palette(0x4000, 0xff), xlat(0xc000, 0xff);
    std::fill_n(chars.begin(), 32, uint8_t(0x11));
    const rt::VideoMem mem{palette.data(), xlat.data(), nullptr, nullptr, nullptr};
    rt::GeoPoly panel; // Raster::find_race_hud
    panel.texheader[0] = 0x8000;
    panel.center[1] = 384;
    panel.num_vertices = 4;
    const float corners[4][2] = {{380, 60}, {460, 60}, {460, 160}, {380, 160}};
    for (int i = 0; i < 4; ++i) panel.v[i].x = corners[i][0], panel.v[i].y = -corners[i][1], panel.v[i].p[0] = 1;

    constexpr int kFirst = 2, kX = 5; // the list's first row and column, in 8-pixel characters
    for (const int margin : {93, 200}) {
        for (int last = 12; last <= 26; ++last) {
            std::vector<uint8_t> tiles(0x10000);
            for (int row = kFirst; row < last; ++row) tiles[size_t(2 * (64 * row + kX) + 1)] = 0x80;
            rt::Video video(tiles.data(), chars.data());
            video.set_external_3d(true, true);
            video.set_wide_margin(margin);
            video.set_hud_edges(true);
            video.tile_memory_w();
            video.character_memory_w();
            video.frame_start();
            video.screen_update({panel}, 1, mem);
            if (!video.hud_at_edges_active()) {
                std::printf("margin %d: the race HUD was not found\n", margin);
                return 1;
            }
            const auto drawn = [&](int x) {
                return video.foreground_layer().at(size_t(kFirst * 8 + 2) * size_t(video.width()) + size_t(x)) != 0;
            };
            if (!drawn(kX * 8 + 2) || drawn(margin + kX * 8 + 2)) {
                std::printf("margin %d: a list down to line %d left the edge\n", margin, last * 8);
                ++errors;
            }
        }
    }
    return errors ? 1 : 0;
}
