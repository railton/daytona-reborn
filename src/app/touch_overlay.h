#pragma once
// The phone's touch controls, drawn over the game (app/touch_controls.h): the
// pedals as translucent circles (the brake red with a disc and its
// caliper, the accelerator green with three chevrons), round buttons for the
// view, the menu and Start, and the steering ring with its knob (and, with the
// manual gearbox, the arrows of its up and down flicks).
// Lit while held; icons only, no text.
#include "app/touch_controls.h"
#include "imgui.h"

#include <cmath>
#include <numbers>

namespace app {
namespace touch_draw {

inline ImU32 rgba(int r, int g, int b, int a) { return IM_COL32(r, g, b, a); }

// a soft glow around a rounded box: a few widening outlines, fading out
inline void glow(ImDrawList *d, ImVec2 a, ImVec2 b, float round, ImU32 rgb_only, float u, float strength) {
    for (int k = 1; k <= 5; ++k) {
        const float o = k * 2.2f * u;
        const int alpha = int(strength * 70 / k);
        d->AddRect({a.x - o, a.y - o}, {b.x + o, b.y + o}, (rgb_only & 0x00ffffff) | (ImU32(alpha) << 24), round + o, 0, 2.4f * u);
    }
}

inline void pedal(ImDrawList *d, const TouchControls::Box &bx, bool brake, bool lit, float u) {
    const ImVec2 c{bx.cx(), bx.cy()};
    const float r = std::min(bx.w, bx.h) / 2;
    const ImU32 base = brake ? rgba(160, 42, 42, lit ? 200 : 120) : rgba(62, 175, 42, lit ? 205 : 120);
    const ImU32 top = brake ? rgba(205, 80, 80, lit ? 200 : 110) : rgba(110, 215, 80, lit ? 205 : 110);
    const ImU32 rim = brake ? rgba(255, 130, 120, 235) : rgba(130, 255, 90, 235);
    for (int k = 1; k <= 5; ++k) // a soft glow, widening rings fading out
        d->AddCircle(c, r + k * 2.2f * u, (rim & 0x00ffffff) | (ImU32((lit ? 70 : 32) / k) << 24), 64, 2.4f * u);
    d->AddCircleFilled(c, r, base, 64);
    d->PathArcTo(c, r, std::numbers::pi_v<float>, 2 * std::numbers::pi_v<float>, 32); // lighter over the top half
    d->PathFillConvex(top);
    d->AddCircle(c, r, rim, 64, 1.6f * u);
    d->AddCircle(c, r - 2.4f * u, rgba(255, 255, 255, 50), 64, .8f * u);
    const ImU32 icon = rgba(238, 236, 226, lit ? 250 : 225);
    const float cx = bx.cx(), cy = bx.cy();
    if (!brake) { // three chevrons up, each as its two arms
        const float s = bx.w / 96.f;
        for (int k = 0; k < 3; ++k) {
            const float oy = cy - 33 * s + k * 19.5f * s, hw = 26.5f * s, th = 9.5f * s, rise = 14.5f * s;
            const ImVec2 l[4] = {{cx - hw, oy + rise}, {cx, oy}, {cx, oy + th}, {cx - hw, oy + rise + th}};
            const ImVec2 r[4] = {{cx, oy}, {cx + hw, oy + rise}, {cx + hw, oy + rise + th}, {cx, oy + th}};
            d->AddConvexPolyFilled(l, 4, icon);
            d->AddConvexPolyFilled(r, 4, icon);
        }
        return;
    }
    // a brake disc: its cooling holes, the hub and studs, the caliper over its upper right
    const float s = bx.w / 96.f, R = 26.5f * s, x = cx - 3 * s, y = cy + 1.5f * s;
    const ImU32 cut = rgba(150, 45, 45, 255);
    d->AddCircleFilled({x, y}, R, icon, 48);
    for (int k = 0; k < 10; ++k) {
        const float t = (k * 36 + 18) * std::numbers::pi_v<float> / 180;
        d->AddCircleFilled({x + std::cos(t) * 18.6f * s, y + std::sin(t) * 18.6f * s}, 2.5f * s, cut, 12);
    }
    d->AddCircleFilled({x, y}, 10.7f * s, cut, 32);
    d->AddCircleFilled({x, y}, 7.9f * s, icon, 32);
    for (int k = 0; k < 5; ++k) {
        const float t = (k * 72 - 90) * std::numbers::pi_v<float> / 180;
        d->AddCircleFilled({x + std::cos(t) * 4.3f * s, y + std::sin(t) * 4.3f * s}, 1.4f * s, cut, 8);
    }
    d->AddCircleFilled({x, y}, 2.1f * s, cut, 12);
    const float deg = std::numbers::pi_v<float> / 180;
    d->PathArcTo({x, y}, R + 4.3f * s, -75 * deg, 15 * deg, 24); // the caliper: a thick band off the disc's edge
    d->PathStroke(cut, 0, 13.2f * s);
    d->PathArcTo({x, y}, R + 4.3f * s, -73 * deg, 13 * deg, 24);
    d->PathStroke(icon, 0, 10.8f * s);
}

inline void round_button(ImDrawList *d, const TouchControls::Box &bx, bool lit, float u) {
    const ImVec2 c{bx.cx(), bx.cy()};
    const float r = bx.w / 2;
    const ImU32 white = rgba(255, 255, 255, 235);
    if (lit) d->AddCircle(c, r + 3 * u, rgba(255, 212, 0, 140), 48, 4 * u);
    d->AddCircleFilled(c, r, lit ? rgba(255, 212, 0, 80) : rgba(8, 12, 24, 105), 48);
    d->AddCircle(c, r, lit ? rgba(255, 212, 0, 255) : rgba(255, 255, 255, 150), 48, 1.1f * u);
    const float s = r / 19.f;
    switch (bx.action) {
    case TouchControls::View: // a camera
        d->AddRect({c.x - 10 * s, c.y - 6 * s}, {c.x + 5 * s, c.y + 6 * s}, white, 2.5f * s, 0, 1.8f * s);
        {
            const ImVec2 t[4] = {{c.x + 5 * s, c.y - 2.5f * s}, {c.x + 10.5f * s, c.y - 5.8f * s},
                                 {c.x + 10.5f * s, c.y + 5.8f * s}, {c.x + 5 * s, c.y + 2.5f * s}};
            d->AddConvexPolyFilled(t, 4, white);
        }
        break;
    case TouchControls::Menu: // three bars
        for (int k = -1; k <= 1; ++k)
            d->AddRectFilled({c.x - 7.5f * s, c.y + k * 5.5f * s - 1.2f * s}, {c.x + 7.5f * s, c.y + k * 5.5f * s + 1.2f * s}, white, 1.2f * s);
        break;
    default: { // Start: the power symbol, a ring open at the top and its bar
        const float pi = std::numbers::pi_v<float>;
        d->PathArcTo({c.x, c.y + 1 * s}, 9.5f * s, -pi / 2 + .62f, 3 * pi / 2 - .62f, 32);
        d->PathStroke(white, 0, 2.8f * s);
        d->AddLine({c.x, c.y - 11 * s}, {c.x, c.y - 1.5f * s}, white, 2.8f * s);
        d->AddCircleFilled({c.x, c.y - 11 * s}, 1.4f * s, white, 12); // round ends
        d->AddCircleFilled({c.x, c.y - 1.5f * s}, 1.4f * s, white, 12);
    }
    }
}

// A steering wheel, turned by `angle` (radians): a thick rim, three spokes (left, right
// and down) meeting a hub, the hub's horn ring cut in `cut` (the knob's colour).
inline void steering_wheel(ImDrawList *d, ImVec2 c, float r, float angle, ImU32 ink, ImU32 cut) {
    const float cs = std::cos(angle), sn = std::sin(angle);
    auto at = [&](float x, float y) { return ImVec2{c.x + (x * cs - y * sn) * r, c.y + (x * sn + y * cs) * r}; };
    d->AddCircle(c, r * .86f, ink, 48, r * .26f); // the rim
    // the spokes: a bar across, a little below the centre, and a tapered one down to the rim
    const ImVec2 across[4] = {at(-.80f, -.02f), at(.80f, -.02f), at(.80f, .26f), at(-.80f, .26f)};
    d->AddConvexPolyFilled(across, 4, ink);
    const ImVec2 down[4] = {at(-.26f, .18f), at(.26f, .18f), at(.16f, .80f), at(-.16f, .80f)};
    d->AddConvexPolyFilled(down, 4, ink);
    // the hub: a rounded block over the spokes, its horn ring
    const ImVec2 hub[6] = {at(-.42f, -.20f), at(-.20f, -.34f), at(.20f, -.34f), at(.42f, -.20f), at(.30f, .34f), at(-.30f, .34f)};
    d->AddConvexPolyFilled(hub, 6, ink);
    d->AddCircle(at(0, .02f), r * .21f, cut, 32, r * .07f);
}

inline void steering_ring(ImDrawList *d, const TouchControls &t) {
    const float R = t.ring_r, u = t.unit * R / (70 * t.unit); // sizes drawn for a 70-unit ring, scaled to its own
    const ImVec2 c = t.steering ? ImVec2{t.steer_x, t.steer_y} : ImVec2{t.ring_x, t.ring_y};
    const float deg = std::numbers::pi_v<float> / 180;
    d->AddCircleFilled(c, R, rgba(8, 12, 24, 60), 64);
    d->AddCircle(c, R, rgba(255, 255, 255, 110), 64, 1.1f * u);
    for (int a = -60; a <= 60; a += 30) { // the wheel's travel, ticks on the top arc
        const float th = (a - 90) * deg;
        d->AddLine({c.x + std::cos(th) * (R - 6.5f * u), c.y + std::sin(th) * (R - 6.5f * u)},
                   {c.x + std::cos(th) * (R - 1.5f * u), c.y + std::sin(th) * (R - 1.5f * u)}, rgba(255, 255, 255, 140), 1.1f * u);
    }
    const float v = t.steer_value;
    if (std::abs(v) > .01f) { // how far it turns: a yellow arc from the top
        d->PathArcTo(c, R - 3.6f * u, -90 * deg, (-90 + 60 * v) * deg, 24);
        d->PathStroke(rgba(255, 212, 0, 255), 0, 2.9f * u);
    }
    if (t.manual) // the manual gearbox: a flick up or down shifts; its arrows above and below the knob
        for (int up = 0; up < 2; ++up) {
            const float dir = up ? -1.f : 1.f, ay = c.y + dir * .66f * R;
            const bool on = t.values[up ? GearUp : GearDown] > 0;
            const ImU32 col = on ? rgba(255, 212, 0, 255) : rgba(255, 255, 255, 200);
            const ImVec2 p[3] = {{c.x - 9 * u, ay - dir * 3.5f * u}, {c.x, ay + dir * 3.5f * u}, {c.x + 9 * u, ay - dir * 3.5f * u}};
            d->AddPolyline(p, 3, col, 0, 2.6f * u);
        }
    const ImVec2 k{c.x + .42f * R * v, c.y};
    const float kr = 30 * u;
    if (t.steering) d->AddCircle(k, kr + 3 * u, rgba(255, 212, 0, 120), 48, 4 * u);
    d->AddCircleFilled(k, kr, t.steering ? rgba(255, 212, 0, 200) : rgba(255, 212, 0, 120), 48);
    d->AddCircle(k, kr, rgba(255, 212, 0, 255), 48, 1.1f * u);
    steering_wheel(d, k, 21 * u, v * 1.2f, rgba(255, 255, 255, 235), t.steering ? rgba(196, 160, 0, 255) : rgba(150, 125, 20, 255));
}

} // namespace touch_draw

inline void draw_touch_controls(const TouchControls &touch) {
    auto *draw = ImGui::GetForegroundDrawList();
    for (const auto &b : touch.boxes) {
        if (!touch.visible(b)) continue;
        const bool lit = touch.lit(b);
        if (b.shape == TouchControls::Shape::Zone) touch_draw::steering_ring(draw, touch);
        else if (b.shape == TouchControls::Shape::Pedal) touch_draw::pedal(draw, b, b.action == Brake, lit, touch.unit);
        else touch_draw::round_button(draw, b, lit, touch.unit);
    }
}
} // namespace app
