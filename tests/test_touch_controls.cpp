// The phone's touch controls (app/touch_controls.h): steering by dragging from
// where the thumb lands, the pedals a thumb slides between, the view button
// cycling V1..V4, Start only outside the race, short taps kept for one game
// frame, the menu, a layout inside the screen with nothing overlapping, and
// the top row placed by the game's HUD.
#include "app/touch_controls.h"
#include <cassert>
#include <cstdlib>
#include <iostream>

int main() {
    app::TouchControls t;
    t.layout(30, 10, 800, 360);
    auto box = [&](int action) {
        for (const auto &b : t.boxes) if (b.action == action) return b;
        std::abort();
    };
    auto steer = box(t.Steering), gas = box(app::Accelerate), brake = box(app::Brake);
    // steering: the landing point is the centre; full lock a ring's radius away, either side
    const float sx = steer.x + steer.w / 2, sy = steer.y + steer.h / 2;
    t.down(1, 1, sx, sy);
    assert(t.steering && t.values[app::SteerLeft] == 0 && t.values[app::SteerRight] == 0);
    t.move(1, 1, sx + t.ring_r * .5f, sy);
    assert(t.values[app::SteerRight] > .4f && t.values[app::SteerRight] < .6f);
    t.move(1, 1, sx + t.ring_r * 3, sy);
    assert(t.values[app::SteerRight] == 1);
    t.move(1, 1, sx - t.ring_r * 3, sy - 40);
    assert(t.values[app::SteerLeft] == 1 && t.values[app::SteerRight] == 0);
    // a flick up on the steering shifts up once, then down: one gear each way, the steering kept
    t.consumed();
    t.move(1, 1, sx - t.ring_r * 3, sy - 40 - t.shift_step * 1.05f);
    assert(t.values[app::GearUp] == 1 && t.values[app::GearDown] == 0 && t.values[app::SteerLeft] == 1);
    t.consumed();
    t.move(1, 1, sx - t.ring_r * 3, sy - 40 - t.shift_step * 1.5f); // half a step more: nothing
    assert(t.values[app::GearUp] == 0 && t.values[app::GearDown] == 0);
    t.move(1, 1, sx - t.ring_r * 3, sy - 40 - t.shift_step * 1.05f + t.shift_step * 1.05f);
    assert(t.values[app::GearDown] == 1 && t.values[app::GearUp] == 0);
    t.consumed();
    // both pedals with steering held
    t.down(1, 2, gas.x + 5, gas.y + 5);
    t.down(2, 2, brake.x + 5, brake.y + 5);
    assert(t.values[app::Accelerate] == 1 && t.values[app::Brake] == 1);
    t.consumed();
    t.up(1, 2);
    assert(t.values[app::Accelerate] == 0 && t.values[app::Brake] == 1);
    t.up(1, 1);
    assert(!t.steering && t.values[app::SteerLeft] == 0);
    t.clear();
    // one thumb slides from the accelerator to the brake: the pedal under it counts
    t.down(1, 4, gas.x + 5, gas.y + 5);
    t.consumed();
    assert(t.values[app::Accelerate] == 1);
    t.move(1, 4, brake.x + 5, brake.y + 5);
    assert(t.values[app::Accelerate] == 0 && t.values[app::Brake] == 1);
    t.move(1, 4, brake.x + 5, brake.y - 200); // off both: neither
    assert(t.values[app::Accelerate] == 0 && t.values[app::Brake] == 0);
    t.clear();
    // the view button: each touch the next view, held for the game's frame
    auto view = box(t.View);
    for (int k = 1; k <= 5; ++k) {
        t.down(1, 3, view.cx(), view.cy());
        t.up(1, 3);
        assert(t.values[app::View1 + k % 4] == 1); // short tap survives until a game frame
        t.consumed();
        assert(t.values[app::View1 + k % 4] == 0);
    }
    t.down(1, 3, view.cx(), view.cy());
    t.cancel(1, 3);
    for (int v = app::View1; v <= app::View4; ++v) assert(t.values[v] == 0);
    // Start: only while the game asks
    auto start = box(app::Start);
    t.show_start = false;
    t.down(1, 7, start.cx(), start.cy());
    assert(t.values[app::Start] == 0);
    t.up(1, 7);
    t.show_start = true;
    t.down(1, 7, start.cx(), start.cy());
    assert(t.values[app::Start] == 1);
    t.clear();
    auto menu = box(t.Menu);
    assert(t.down(1, 5, menu.cx(), menu.cy()));
    for (float v : t.values) assert(v == 0);
    for (const auto dims : {std::pair{480.f, 272.f}, {844.f, 390.f}, {2340.f, 1080.f}, {2400.f, 1080.f}, {1024.f, 768.f}}) {
        t.layout(20, 10, dims.first, dims.second);
        for (size_t i = 0; i < t.boxes.size(); ++i) {
            const auto &a = t.boxes[i];
            assert(a.x >= 20 && a.y >= 10 && a.x + a.w <= 20 + dims.first && a.y + a.h <= 10 + dims.second);
            for (size_t j = i + 1; j < t.boxes.size(); ++j) {
                const auto &b = t.boxes[j];
                assert(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
            }
        }
        assert(t.ring_x - t.ring_r >= 20 && t.ring_y + t.ring_r <= 10 + dims.second);
    }
    // the top row follows the game's HUD: a 19.5:9 phone (2340 x 1080, the HUD at its edges,
    // the camera's cut-out on the left): the view just left of the race position's digits
    // (from 1938), the menu and Start between the lap times (to 292) and the rev counter (from 912)
    {
        t.layout(92, 0, 2113, 1080, {0, 2340, 1170, 0, 1080 / 384.f});
        const auto v = box(t.View), m = box(t.Menu), s = box(app::Start), z = box(t.Steering);
        assert(v.x + v.w < 1938 && v.x + v.w > 1890 && v.y > 0 && v.y + v.h < 200);
        assert(m.x > 292 && s.x + s.w < 912 && m.y < 40 && s.y == m.y && m.x + m.w < s.x);
        assert(z.y >= m.y + m.h);
        // a 4:3 screen: no room between the lap and the revs; the menu under the lap times
        t.layout(0, 0, 1024, 768, {0, 1024, 512, 0, 2});
        assert(box(t.Menu).y > 60); // 74 units down, as before
    }
    // what was used (the controls' help hides each name): the pedals, a turn, a gear, the view
    {
        t.layout(30, 10, 800, 360);
        t.used = 0;
        const auto g = box(app::Accelerate), v = box(t.View), z = box(t.Steering);
        t.down(1, 8, g.x + 5, g.y + 5);
        assert(t.used == t.UsedGas);
        t.up(1, 8);
        const float zx = z.x + z.w / 2, zy = z.y + z.h / 2;
        t.down(1, 9, zx, zy);
        t.move(1, 9, zx + t.ring_r * .1f, zy); // a touch of the wheel: not yet a turn
        assert(!(t.used & t.UsedSteering));
        t.move(1, 9, zx + t.ring_r * .6f, zy);
        t.move(1, 9, zx + t.ring_r * .6f, zy - t.shift_step * 1.1f);
        t.up(1, 9);
        t.down(1, 10, v.cx(), v.cy());
        t.up(1, 10);
        assert(t.used == (t.UsedGas | t.UsedSteering | t.UsedGear | t.UsedView));
        t.clear();
    }
    t.down(1, 6, gas.x + 5, gas.y + 5);
    t.layout(0, 0, 480, 272);
    for (float v : t.values) assert(v == 0);
    std::cout << "Touch tests passed: steering drag, gear flicks, pedal slide, view cycle, Start, taps, menu, layout\n";
}
