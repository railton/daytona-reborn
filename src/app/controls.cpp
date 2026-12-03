#include "app/controls.h"
#include "app/i18n_mark.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace app {

namespace {
const struct {
    const char *name, *key;
} kActions[kNumActions] = {
    {TXR("Steer left"), "steer_left"}, {TXR("Steer right"), "steer_right"}, {TXR("Accelerate"), "accelerate"}, {TXR("Brake"), "brake"},
    {TXR("Gear 1"), "gear1"},          {TXR("Gear 2"), "gear2"},            {TXR("Gear 3"), "gear3"},           {TXR("Gear 4"), "gear4"},
    {TXR("Shift up"), "gear_up"},      {TXR("Shift down"), "gear_down"},    {TXR("View 1 (red)"), "view1"},    {TXR("View 2 (blue)"), "view2"},
    {TXR("View 3 (yellow)"), "view3"}, {TXR("View 4 (green)"), "view4"},    {TXR("Coin"), "coin"},              {TXR("Start"), "start"},
    {TXR("Test"), "test"},             {TXR("Service"), "service"},
};
} // namespace

const char *action_name(Action a) { return TXR(kActions[a].name); }
const char *action_key(Action a) { return kActions[a].key; }

std::string PadInput::describe() const {
    switch (kind) {
    case Button: {
        const char *n = SDL_GetGamepadStringForButton(SDL_GamepadButton(index));
        return std::string(TXR("Button ")) + (n ? n : "?");
    }
    case Axis: {
        const char *n = SDL_GetGamepadStringForAxis(SDL_GamepadAxis(index));
        const bool trigger = index == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || index == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        return std::string(trigger ? TXR("Trigger ") : TXR("Axis ")) + (n ? n : "?") + (trigger ? "" : (dir > 0 ? " +" : " -"));
    }
    default: return "-";
    }
}

std::string PadInput::save() const {
    switch (kind) {
    case Button: return std::string("button:") + SDL_GetGamepadStringForButton(SDL_GamepadButton(index));
    case Axis: return std::string("axis:") + SDL_GetGamepadStringForAxis(SDL_GamepadAxis(index)) + (dir > 0 ? ":+" : ":-");
    default: return "none";
    }
}

PadInput PadInput::parse(const std::string &s) {
    PadInput p;
    if (s.compare(0, 7, "button:") == 0) {
        const SDL_GamepadButton b = SDL_GetGamepadButtonFromString(s.substr(7).c_str());
        if (b != SDL_GAMEPAD_BUTTON_INVALID) p.kind = Button, p.index = b;
    } else if (s.compare(0, 5, "axis:") == 0) {
        const auto c = s.find(':', 5);
        const SDL_GamepadAxis a = SDL_GetGamepadAxisFromString(s.substr(5, c - 5).c_str());
        if (a != SDL_GAMEPAD_AXIS_INVALID) p.kind = Axis, p.index = a, p.dir = (c != std::string::npos && s[c + 1] == '-') ? -1 : 1;
    }
    return p;
}

void Devices::handle_event(const SDL_Event &e) {
    switch (e.type) {
    case SDL_EVENT_JOYSTICK_ADDED:
        if (SDL_Joystick *j = SDL_OpenJoystick(e.jdevice.which)) { // our own reference (a gamepad holds another)
            if (std::find(joys.begin(), joys.end(), j) == joys.end()) joys.push_back(j);
            else SDL_CloseJoystick(j);
        }
        break;
    case SDL_EVENT_JOYSTICK_REMOVED:
        for (auto it = joys.begin(); it != joys.end(); ++it)
            if (SDL_GetJoystickID(*it) == e.jdevice.which) {
                SDL_CloseJoystick(*it);
                joys.erase(it);
                break;
            }
        break;
    case SDL_EVENT_GAMEPAD_ADDED: {
        for (SDL_Gamepad *p : pads)
            if (SDL_GetGamepadID(p) == e.gdevice.which) return;
        if (SDL_Gamepad *p = SDL_OpenGamepad(e.gdevice.which)) {
            pads.push_back(p);
            if (!pad) pad = p;
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (auto it = pads.begin(); it != pads.end(); ++it)
            if (SDL_GetGamepadID(*it) == e.gdevice.which) {
                SDL_CloseGamepad(*it);
                pads.erase(it);
                break;
            }
        pad = pads.empty() ? nullptr : pads.front(); // the next one still connected takes its place
        break;
    default: break;
    }
}

void Devices::open_connected_pads() {
    int count = 0;
    if (SDL_JoystickID *ids = SDL_GetGamepads(&count)) {
        for (int i = 0; i < count; ++i) {
            SDL_Event e{};
            e.type = SDL_EVENT_GAMEPAD_ADDED;
            e.gdevice.which = ids[i];
            handle_event(e);
        }
        SDL_free(ids);
    }
}

void Devices::close_all() {
    for (SDL_Gamepad *p : pads) SDL_CloseGamepad(p);
    pads.clear();
    pad = nullptr;
    for (SDL_Joystick *j : joys) SDL_CloseJoystick(j);
    joys.clear();
}

std::string joystick_guid(SDL_Joystick *j) {
    char b[64];
    SDL_GUIDToString(SDL_GetJoystickGUID(j), b, sizeof b);
    return b;
}

bool same_model(const std::string &saved, const std::string &connected) {
    if (saved == connected) return true;
    if (saved.size() != 32 || connected.size() != 32) return false;
    Uint16 v1 = 0, p1 = 0, c1 = 0, v2 = 0, p2 = 0, c2 = 0;
    SDL_GetJoystickGUIDInfo(SDL_StringToGUID(saved.c_str()), &v1, &p1, nullptr, &c1);
    SDL_GetJoystickGUIDInfo(SDL_StringToGUID(connected.c_str()), &v2, &p2, nullptr, &c2);
    return v1 != 0 && v1 == v2 && p1 == p2 && c1 == c2;
}

int Devices::matching(const std::string &guid, SDL_Joystick **out, int max) const {
    int n = 0;
    for (SDL_Joystick *j : joys)
        if (n < max && joystick_guid(j) == guid) out[n++] = j;
    if (n) return n;
    for (SDL_Joystick *j : joys) // none exactly: the same model (another firmware, another SDL driver)
        if (n < max && same_model(guid, joystick_guid(j))) out[n++] = j;
    return n;
}

SDL_Joystick *Devices::find(const std::string &guid) const {
    SDL_Joystick *j = nullptr;
    return matching(guid, &j, 1) ? j : nullptr;
}

float JoyInput::value(const Devices &d, float deadzone) const {
    if (kind == None) return 0.f;
    SDL_Joystick *found[8];
    const int n = d.matching(guid, found, 8);
    if (!n) return 0.f;
    switch (kind) {
    case Button: // the button on any device of the binding
        for (int i = 0; i < n; ++i)
            if (SDL_GetJoystickButton(found[i], index)) return 1.f;
        return 0.f;
    case Hat:
        for (int i = 0; i < n; ++i)
            if (SDL_GetJoystickHat(found[i], index) & mask) return 1.f;
        return 0.f;
    case Axis: { // calibrated on one device: the first
        if (full == rest) return 0.f;
        const float x = std::clamp(float(SDL_GetJoystickAxis(found[0], index) - rest) / float(full - rest), 0.f, 1.f);
        return x <= deadzone ? 0.f : (x - deadzone) / (1.f - deadzone);
    }
    default: return 0.f;
    }
}

std::string JoyInput::describe(const Devices &d) const {
    if (kind == None) return "-";
    SDL_Joystick *j = d.find(guid);
    std::string what;
    if (kind == Button) what = TXR("Button ") + std::to_string(index + 1);
    else if (kind == Hat) what = std::string(TXR("D-pad ")) + (mask == SDL_HAT_UP ? TXR("up") : mask == SDL_HAT_DOWN ? TXR("down") : mask == SDL_HAT_LEFT ? TXR("left") : TXR("right"));
    else what = TXR("Axis ") + std::to_string(index + 1) + (full > rest ? " +" : " -");
    const char *name = j ? SDL_GetJoystickName(j) : nullptr;
    return what + (j ? std::string(" (") + (name ? name : "joystick") + ")" : TXR(" (not connected)"));
}

std::string JoyInput::save() const {
    switch (kind) {
    case Button: return "button:" + guid + ":" + std::to_string(index);
    case Hat: return "hat:" + guid + ":" + std::to_string(index) + ":" + std::to_string(mask);
    case Axis: return "axis:" + guid + ":" + std::to_string(index) + ":" + std::to_string(rest) + ":" + std::to_string(full);
    default: return "none";
    }
}

JoyInput JoyInput::parse(const std::string &s) {
    JoyInput j;
    std::vector<std::string> f;
    for (size_t at = 0;;) {
        const size_t c = s.find(':', at);
        f.push_back(s.substr(at, c - at));
        if (c == std::string::npos) break;
        at = c + 1;
    }
    auto num = [&](size_t i) { return i < f.size() ? std::atoi(f[i].c_str()) : 0; };
    if (f.size() >= 3 && f[0] == "button") j.kind = Button, j.guid = f[1], j.index = num(2);
    else if (f.size() >= 4 && f[0] == "hat") j.kind = Hat, j.guid = f[1], j.index = num(2), j.mask = num(3);
    else if (f.size() >= 5 && f[0] == "axis") j.kind = Axis, j.guid = f[1], j.index = num(2), j.rest = num(3), j.full = num(4);
    return j;
}

void Controls::set_defaults() {
    auto b = [&](Action a, SDL_Scancode k, PadInput::Kind kind, int index, int dir = 1) {
        bind[a].key = k;
        bind[a].pad.kind = kind;
        bind[a].pad.index = index;
        bind[a].pad.dir = dir;
        bind[a].joy = JoyInput{};
    };
    b(SteerLeft, SDL_SCANCODE_LEFT, PadInput::Axis, SDL_GAMEPAD_AXIS_LEFTX, -1);
    b(SteerRight, SDL_SCANCODE_RIGHT, PadInput::Axis, SDL_GAMEPAD_AXIS_LEFTX, +1);
    b(Accelerate, SDL_SCANCODE_UP, PadInput::Axis, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    b(Brake, SDL_SCANCODE_DOWN, PadInput::Axis, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    b(Gear1, SDL_SCANCODE_1, PadInput::None, 0);
    b(Gear2, SDL_SCANCODE_2, PadInput::None, 0);
    b(Gear3, SDL_SCANCODE_3, PadInput::None, 0);
    b(Gear4, SDL_SCANCODE_4, PadInput::None, 0);
    b(GearUp, SDL_SCANCODE_W, PadInput::Button, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    b(GearDown, SDL_SCANCODE_Q, PadInput::Button, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    b(View1, SDL_SCANCODE_A, PadInput::Button, SDL_GAMEPAD_BUTTON_SOUTH);
    b(View2, SDL_SCANCODE_S, PadInput::Button, SDL_GAMEPAD_BUTTON_EAST);
    b(View3, SDL_SCANCODE_D, PadInput::Button, SDL_GAMEPAD_BUTTON_WEST);
    b(View4, SDL_SCANCODE_F, PadInput::Button, SDL_GAMEPAD_BUTTON_NORTH);
    b(Coin, SDL_SCANCODE_5, PadInput::Button, SDL_GAMEPAD_BUTTON_BACK);
    b(Start, SDL_SCANCODE_RETURN, PadInput::Button, SDL_GAMEPAD_BUTTON_START);
    b(Test, SDL_SCANCODE_F2, PadInput::None, 0);
    b(Service, SDL_SCANCODE_F3, PadInput::None, 0);
    deadzone = 0.08f;
    joy_deadzone = 0.02f;
    wheel_sensitivity = 1.0f;
    pad_steer_sensitivity = 0.55f;
    pad_steer_speed = 0.07f;
    steer_invert = false;
}

float Controls::pad_value(const PadInput &p, const Devices &d) const {
    float v = 0.f;
    for (SDL_Gamepad *pad : d.pads) { // any gamepad: the one pressed
        if (p.kind == PadInput::Button && SDL_GetGamepadButton(pad, SDL_GamepadButton(p.index))) v = 1.f;
        if (p.kind == PadInput::Axis) {
            const auto axis = SDL_GamepadAxis(p.index);
            float x = SDL_GetGamepadAxis(pad, axis) / 32767.f * float(p.dir);
            x = std::clamp(x, 0.f, 1.f);
            const float zone = pad_axis_deadzone(axis, deadzone);
            x = x <= zone ? 0.f : (x - zone) / (1.f - zone); // rescale past the dead zone: full travel still reaches 1
            v = std::max(v, x);
        }
    }
    return v;
}

float Controls::value(Action a, const bool *keys, const Devices &d) const {
    const Binding &b = bind[a];
    float v = (b.key != SDL_SCANCODE_UNKNOWN && keys && keys[b.key]) ? 1.f : 0.f;
    v = std::max(v, pad_value(b.pad, d));
    float joy = b.joy.value(d, joy_deadzone);
    if ((a == SteerLeft || a == SteerRight) && b.joy.kind == JoyInput::Axis) {
        const float sensitivity = std::isfinite(wheel_sensitivity)
            ? std::clamp(wheel_sensitivity, 0.25f, 3.0f) : 1.0f;
        // Apply after calibration/dead zone, preserving centre and full lock.
        if (sensitivity != 1.0f) joy = std::pow(joy, 1.0f / sensitivity);
    }
    return std::max({v, joy, touch[a]});
}

bool Controls::analog_source(Action a, const Devices &d) const {
    return (touch_steering && (a == SteerLeft || a == SteerRight)) ||
           (!d.pads.empty() && bind[a].pad.kind == PadInput::Axis) || (bind[a].joy.kind == JoyInput::Axis && d.find(bind[a].joy.guid));
}

bool Controls::steering_holds(const bool *keys, const Devices &d) const {
    const bool wheel = (bind[SteerLeft].joy.kind == JoyInput::Axis && d.find(bind[SteerLeft].joy.guid)) ||
                       (bind[SteerRight].joy.kind == JoyInput::Axis && d.find(bind[SteerRight].joy.guid));
    return wheel && !touch_steering && !(keys && (keys[bind[SteerLeft].key] || keys[bind[SteerRight].key]));
}

rt::Inputs Controls::sample(const bool *keys, const Devices &d) {
    rt::Inputs in;
    // Steering: an analogue stick sets the position directly; keys ramp toward full lock and back.
    const float l = value(SteerLeft, keys, d), r = value(SteerRight, keys, d);
    float target = r - l;
    if (steer_invert) target = -target;
    const bool analog = (analog_source(SteerLeft, d) || analog_source(SteerRight, d)) &&
                        !(keys && (keys[bind[SteerLeft].key] || keys[bind[SteerRight].key]));
    const bool wheel = (bind[SteerLeft].joy.kind == JoyInput::Axis && d.find(bind[SteerLeft].joy.guid)) ||
                       (bind[SteerRight].joy.kind == JoyInput::Axis && d.find(bind[SteerRight].joy.guid));
    const bool pad_stick = analog && !wheel && !touch_steering && !d.pads.empty() &&
                           (bind[SteerLeft].pad.kind == PadInput::Axis || bind[SteerRight].pad.kind == PadInput::Axis);
    if (pad_stick) {
        // Gamepad: a response curve (full lock kept), then the wheel turned
        // toward the stick at a limited rate, as a hand turns a wheel.
        const float s = std::clamp(std::isfinite(pad_steer_sensitivity) ? pad_steer_sensitivity : 1.0f, 0.25f, 1.0f);
        const float curved = pad_steer_curve(target, s);
        const float rate = std::clamp(std::isfinite(pad_steer_speed) ? pad_steer_speed : 1.0f, 0.02f, 1.0f);
        steer += std::clamp(curved - steer, -rate, rate);
    } else {
        steer = analog ? target : steer + std::clamp(target - steer, -0.12f, 0.12f);
    }
    accel = value(Accelerate, keys, d);
    brake = value(Brake, keys, d);
    // ADC ranges (MAME's daytona ports): steering 0x20-0xe0 centred on 0x80, pedals 0x20 (up) to 0xe0 (floored)
    in.steer = uint8_t(std::lround(0x80 + std::clamp(steer, -1.f, 1.f) * 0x60));
    in.accel = uint8_t(std::lround(0x20 + std::clamp(accel, 0.f, 1.f) * 0xc0));
    in.brake = uint8_t(std::lround(0x20 + std::clamp(brake, 0.f, 1.f) * 0xc0));

    // Gears: direct selection, or sequential shifts on the press
    for (int g = 0; g < 4; g++)
        if (value(Action(Gear1 + g), keys, d) > 0.5f) gear = g + 1;
    for (Action a : {GearUp, GearDown}) {
        const bool now = value(a, keys, d) > 0.5f;
        if (now && !held_[a]) gear = std::clamp(gear + (a == GearUp ? 1 : -1), 1, 4);
        held_[a] = now;
    }
    static const uint8_t gearvalue[5] = {0, 2, 1, 6, 5}; // MAME daytona_gearbox_r: neutral, 1-4
    in.in1 = uint8_t((in.in1 & ~0x70) | (gearvalue[gear] << 4));

    auto low = [&](uint8_t &port, uint8_t bit, Action a) { if (value(a, keys, d) > 0.5f) port &= uint8_t(~bit); };
    low(in.in0, 0x01, Coin);
    low(in.in0, 0x04, Test);
    low(in.in0, 0x08, Service);
    low(in.in0, 0x10, Start);
    low(in.in0, 0x20, View1);
    low(in.in0, 0x40, View2);
    low(in.in0, 0x80, View3);
    low(in.in1, 0x01, View4);
    if (trace)
        for (int a = 0; a < kNumActions; ++a) {
            const char *from = source(Action(a), keys, d);
            if (bool(from) == traced_[a]) continue;
            traced_[a] = from;
            std::fprintf(stderr, "daytona: input: frame %" PRIu64 ": %s %s%s%s\n", trace_frame, action_key(Action(a)),
                         from ? "on (" : "off", from ? from : "", from ? ")" : "");
        }
    return in;
}

const char *Controls::source(Action a, const bool *keys, const Devices &d) const {
    const Binding &b = bind[a];
    if (b.key != SDL_SCANCODE_UNKNOWN && keys && keys[b.key]) return "key";
    if (pad_value(b.pad, d) > 0.5f) return "pad";
    if (b.joy.value(d, joy_deadzone) > 0.5f) return "joy";
    if (touch[a] > 0.5f) return "touch";
    return nullptr;
}

void Controls::log_bindings(const Devices &d) const {
    std::fprintf(stderr, "daytona: input: %zu gamepad(s), %zu joystick(s)\n", d.pads.size(), d.joys.size());
    for (SDL_Gamepad *p : d.pads) {
        const char *name = SDL_GetGamepadName(p);
        std::fprintf(stderr, "daytona: input: gamepad %s%s\n", name ? name : "?", p == d.pad ? " (first)" : "");
    }
    for (SDL_Joystick *j : d.joys) {
        const char *name = SDL_GetJoystickName(j);
        std::fprintf(stderr, "daytona: input: joystick %s %s\n", name ? name : "?", joystick_guid(j).c_str());
    }
    for (int a = 0; a < kNumActions; ++a) {
        const Binding &b = bind[a];
        const char *key = b.key != SDL_SCANCODE_UNKNOWN ? SDL_GetScancodeName(b.key) : "";
        std::fprintf(stderr, "daytona: input: %s: key %s, pad %s, joy %s\n", action_key(Action(a)), *key ? key : "-",
                     b.pad.save().c_str(), b.joy.save().c_str());
    }
}

void trace_input_event(const SDL_Event &e, uint64_t frame) {
    auto joy = [](SDL_JoystickID id) {
        const char *name = SDL_GetJoystickNameForID(id);
        char g[64] = "";
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), g, sizeof g);
        return std::string(name ? name : "?") + " " + g;
    };
    switch (e.type) {
    case SDL_EVENT_JOYSTICK_ADDED:
        std::fprintf(stderr, "daytona: input: frame %" PRIu64 ": connected %s\n", frame, joy(e.jdevice.which).c_str());
        break;
    case SDL_EVENT_JOYSTICK_REMOVED:
        std::fprintf(stderr, "daytona: input: frame %" PRIu64 ": removed joystick %u\n", frame, unsigned(e.jdevice.which));
        break;
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_UP:
        std::fprintf(stderr, "daytona: input: frame %" PRIu64 ": %s button %d %s\n", frame, joy(e.jbutton.which).c_str(),
                     e.jbutton.button + 1, e.jbutton.down ? "down" : "up");
        break;
    case SDL_EVENT_JOYSTICK_HAT_MOTION:
        std::fprintf(stderr, "daytona: input: frame %" PRIu64 ": %s hat %d = %d\n", frame, joy(e.jhat.which).c_str(),
                     e.jhat.hat, e.jhat.value);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        const char *button = SDL_GetGamepadStringForButton(SDL_GamepadButton(e.gbutton.button));
        std::fprintf(stderr, "daytona: input: frame %" PRIu64 ": %s gamepad %s %s\n", frame, joy(e.gbutton.which).c_str(),
                     button ? button : "?", e.gbutton.down ? "down" : "up");
        break;
    }
    default: break;
    }
}

} // namespace app
