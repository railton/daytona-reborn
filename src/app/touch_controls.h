#pragma once
#include "app/controls.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace app {
// The phone's touch controls (app/touch_overlay.h draws them): raw finger
// capture, independent of ImGui's single mouse pointer, several fingers at once.
//  - steering: the left part of the screen; where the thumb lands is the
//    wheel's centre, dragging sideways turns it (full lock at steer_travel);
//    a flick up or down on it shifts up or down (the manual gearbox; the
//    ring shows the arrows then: manual);
//  - the pedals, bottom right, side by side: a thumb slides from one to the
//    other without lifting, the pedal under it counts;
//  - the view beside the race position, at the top right (each touch the
//    next view, V1 > V2 > V3 > V4): the right index finger reaches it, the
//    thumb staying on the accelerator;
//  - the menu and Start at the top, between the lap times and the rev
//    counter (show_start: the game can hide it), away from both thumbs;
//    under the lap times when the HUD leaves no room there (a 4:3 screen).
// The top row follows the game's HUD (Hud: where its groups are drawn).
// Sizes are in dp-like units of the screen's height, the same on any phone.
class TouchControls {
public:
    enum class Shape { Zone, Pedal, Round };
    struct Box {
        float x, y, w, h;
        int action;
        const char *label;
        Shape shape = Shape::Round;
        bool contains(float px, float py) const {
            return px >= x && px <= x + w && py >= y && py <= y + h;
        }
        float cx() const { return x + w / 2; }
        float cy() const { return y + h / 2; }
    };
    static constexpr int Steering = kNumActions, Menu = kNumActions + 1, View = kNumActions + 2;
    std::vector<Box> boxes;
    std::array<float, kNumActions> values{};
    bool steering = false;
    bool show_start = true;  // set by the game each frame: Start only while the game asks for it
    bool manual = false;     // set by the game: the manual gearbox chosen (the ring shows its arrows)
    int view = 0;            // the view the View button chose last (0..3: V1..V4)
    float unit = 1;          // one dp-like unit in pixels
    float ring_x = 0, ring_y = 0, ring_r = 0; // the steering ring: where it rests, its size
    float steer_x = 0, steer_y = 0;           // where the steering thumb landed (while steering)
    float steer_value = 0;                    // -1..1, for the ring's knob
    float steer_travel = 1;                   // the drag for full lock, in units of ring_r
    float shift_step = 30;                    // the vertical flick on the steering that shifts a gear
    // what the player has used since it was last cleared (the controls' help hides each name then)
    enum Used : unsigned { UsedSteering = 1, UsedGas = 2, UsedBrake = 4, UsedGear = 8, UsedView = 16, UsedMenu = 32 };
    unsigned used = 0;

    // Where the game draws its race HUD on the screen, in pixels: the left
    // group's edge (lap, times), the right group's (position, maps), the
    // picture's centre (speed, revs) and top, and the game's pixel in screen
    // pixels (the picture is 384 game pixels high).
    struct Hud {
        float left, right, centre, top, scale; // scale 0 (Hud{}): the picture fills the area
        bool operator==(const Hud &) const = default;
    };
    void layout(float x, float y, float w, float h, Hud hud = {}) {
        clear();
        boxes.clear();
        unit = std::min(w / 800.f, h / 390.f);
        const float u = unit, edge = 6 * u;
        const float pw = 90 * u, ph = 90 * u, gap = 11 * u; // the pedals: round, 90 wide
        const float gas_x = x + w - edge - pw, pedal_y = y + h - edge - ph, brake_x = gas_x - gap - pw;
        boxes.push_back({brake_x, pedal_y, pw, ph, Brake, "BRAKE", Shape::Pedal});
        boxes.push_back({gas_x, pedal_y, pw, ph, Accelerate, "GAS", Shape::Pedal});
        if (hud.scale <= 0) hud = {x, x + w, x + w / 2, y, h / 384.f}; // the picture fills the screen
        const float g = hud.scale;
        // the view: the race position's height (its digits, game rows 25..69), just left of
        // its first digit (143 game pixels from the right group's edge, its widest: two digits)
        const float vr = 22.2f * g;
        boxes.push_back({hud.right - 151 * g - 2 * vr, hud.top + 47.3f * g - vr, 2 * vr, 2 * vr, View, "View", Shape::Round});
        // the menu and Start: at the top, centred between the lap times (to 104 game pixels from
        // the left group's edge) and the rev counter (from 92 left of the centre); a 4:3
        // screen leaves no room there: under the lap times, as before
        const float m = 22 * u, bgap = 10 * u, pair = 4 * m + bgap;
        const float from = hud.left + 104 * g, to = hud.centre - 92 * g;
        float top, mx;
        if (to - from >= pair + 16 * u) top = std::max(y, hud.top) + 7 * u, mx = (from + to - pair) / 2;
        else top = y + 74 * u, mx = x + 12 * u;
        boxes.push_back({mx, top, 2 * m, 2 * m, Menu, "Menu", Shape::Round});
        boxes.push_back({mx + 2 * m + bgap, top, 2 * m, 2 * m, Start, "Start", Shape::Round});
        // steering: the left of the screen, below the menu, short of the pedals' column
        const float zone_top = top + 2 * m + 10 * u;
        boxes.push_back({x, zone_top, std::min(w * .45f, brake_x - x - 20 * u), y + h - zone_top, Steering, "STEER", Shape::Zone});
        ring_r = 105 * u; // the steering ring: big enough for a thumb's sweep and its gear flicks
        ring_x = x + edge + ring_r;
        ring_y = y + h - edge - ring_r;
        shift_step = 30 * u;
    }
    bool down(SDL_TouchID device, SDL_FingerID id, float x, float y) {
        up(device, id);
        for (size_t i = 0; i < boxes.size(); ++i) {
            const Box &b = boxes[i];
            if (!b.contains(x, y) || !visible(b)) continue;
            if (b.action == Menu) { clear(); used |= UsedMenu; return true; }
            if (fingers.size() < 16) {
                fingers.push_back({device, id, i, x, y, x, y, y});
                if (b.action == View) {
                    view = (view + 1) % 4;
                    pressed[View1 + view] = 1;
                    used |= UsedView;
                } else if (b.action < kNumActions)
                    pressed[b.action] = 1;
            }
            update();
            break;
        }
        return false;
    }
    void move(SDL_TouchID device, SDL_FingerID id, float x, float y) {
        for (auto &f : fingers)
            if (f.device == device && f.id == id) {
                f.x = x; f.y = y;
                if (boxes[f.box].action == Steering) { // a flick up or down: one gear, then again from there
                    if (f.gear_y - y >= shift_step) pressed[GearUp] = 1, f.gear_y = y, used |= UsedGear;
                    else if (y - f.gear_y >= shift_step) pressed[GearDown] = 1, f.gear_y = y, used |= UsedGear;
                }
            }
        update();
    }
    void up(SDL_TouchID device, SDL_FingerID id) {
        std::erase_if(fingers, [&](const Finger &f) { return f.device == device && f.id == id; });
        update();
    }
    void cancel(SDL_TouchID device, SDL_FingerID id) {
        for (const auto &f : fingers)
            if (f.device == device && f.id == id) {
                const int a = boxes[f.box].action;
                if (a == View) pressed[View1 + view] = 0;
                else if (a < kNumActions) pressed[a] = 0;
            }
        up(device, id);
    }
    void consumed() { pressed.fill(0); update(); }
    void clear() { fingers.clear(); values.fill(0); pressed.fill(0); steering = false; steer_value = 0; }
    bool visible(const Box &b) const { return b.action != Start || show_start; }
    // a pedal or a button held now (the overlay lights it)
    bool lit(const Box &b) const {
        if (b.action == Steering) return steering;
        if (b.action == View) return held(b);
        return b.action < kNumActions && values[b.action] > 0;
    }
private:
    struct Finger { SDL_TouchID device; SDL_FingerID id; size_t box; float x0, y0, x, y, gear_y; };
    std::vector<Finger> fingers;
    std::array<float, kNumActions> pressed{};
    bool held(const Box &b) const {
        for (const auto &f : fingers) if (&boxes[f.box] == &b) return true;
        return false;
    }
    void update() {
        values = pressed; steering = false; steer_value = 0;
        for (const auto &f : fingers) {
            const auto &b = boxes[f.box];
            if (b.action == Steering) {
                if (steering) continue;
                steering = true;
                steer_x = f.x0, steer_y = f.y0;
                const float v = std::clamp((f.x - f.x0) / (ring_r * steer_travel), -1.f, 1.f);
                const float magnitude = std::max(0.f, (std::abs(v) - .04f) / .96f);
                steer_value = v;
                values[v < 0 ? SteerLeft : SteerRight] = magnitude;
                if (magnitude > .25f) used |= UsedSteering;
            } else if (b.shape == Shape::Pedal) { // the pedal under the thumb, either one
                for (const auto &p : boxes)
                    if (p.shape == Shape::Pedal && p.contains(f.x, f.y))
                        values[p.action] = 1, used |= p.action == Brake ? UsedBrake : UsedGas;
            } else if (b.action < kNumActions && b.contains(f.x, f.y)) values[b.action] = 1;
        }
    }
};
} // namespace app
