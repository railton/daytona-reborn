// Control bindings: each arcade control is bound to a key, a gamepad input (a
// button, or one half of an axis) and a joystick input: any connected
// joystick, so a wheel, its pedals and a shifter, even as separate devices
// (by device GUID: an axis, a button or a hat direction). Axis bindings are
// analogue: triggers give the accelerator and brake their full travel, a stick
// or a wheel gives steering. A joystick axis is calibrated when it is bound:
// where it rests and how far it was moved (pedals that rest at either end, or
// short of full range; how far a wheel turns to full lock).
#pragma once

#include "runtime/m2_board.h"

#include <SDL3/SDL.h>

#include <string>
#include <array>
#include <vector>

namespace app {

enum Action {
    SteerLeft, SteerRight, Accelerate, Brake,
    Gear1, Gear2, Gear3, Gear4, GearUp, GearDown,
    View1, View2, View3, View4,
    Coin, Start, Test, Service,
    kNumActions
};
// A gamepad stick's steering, -1..1, through the sensitivity s (0.25..1): a
// blend of linear and cubic, s of it linear, full lock kept. A small push
// still reaches the cabinet's 8-bit ADC (96 steps a side): at s = 0.55 the
// first step came at 13 % of the stick's travel with the power curve used
// until 0.25 (|x| ^ (1 / s)), at 9 % with this one.
inline float pad_steer_curve(float x, float s) { return s * x + (1.0f - s) * x * x * x; }

// A gamepad axis' dead zone: a trigger stops against its rest, so it keeps
// only a 2 % margin (a light press counts) instead of the stick's.
inline float pad_axis_deadzone(SDL_GamepadAxis axis, float deadzone) {
    const bool trigger = axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    return trigger ? (deadzone < 0.02f ? deadzone : 0.02f) : deadzone;
}

const char *action_name(Action a);   // for the UI
const char *action_key(Action a);    // for the config file

struct PadInput {
    enum Kind { None, Button, Axis } kind = None;
    int index = 0; // SDL_GamepadButton or SDL_GamepadAxis
    int dir = 1;   // axis: +1 the positive half, -1 the negative half
    std::string describe() const;
    std::string save() const;
    static PadInput parse(const std::string &s);
};

// The connected input devices: every gamepad and every joystick.
//
// Gamepad bindings are read from every connected gamepad: a wheel that SDL
// also sees as a gamepad, a driver's virtual pad or a second controller no
// longer hides the one the player holds, whatever order they came in.
//
// A joystick binding names its device by SDL GUID, and a firmware update or
// another SDL backend changes a GUID's version and driver bytes: a binding
// reads every device with its exact GUID or, when none is connected, every
// device of the same model (vendor, product and the CRC of its name).
struct Devices {
    SDL_Gamepad *pad = nullptr; // the first gamepad: the one shown, vibrated and named
    std::vector<SDL_Gamepad *> pads;
    std::vector<SDL_Joystick *> joys;
    // SDL device events: opens and closes devices as they come and go.
    void handle_event(const SDL_Event &e);
    void open_connected_pads(); // the gamepads already connected (no ADDED event on some systems)
    void close_all();
    SDL_Joystick *find(const std::string &guid) const; // the first joystick a binding with this GUID reads
    // Every joystick a binding with this GUID reads, at most `max`.
    int matching(const std::string &guid, SDL_Joystick **out, int max) const;
};

// The GUID string of a joystick, as bindings save it.
std::string joystick_guid(SDL_Joystick *j);
// Two GUIDs of the same model: equal, or the same vendor (set), product and
// name CRC, the version and the SDL driver free to differ.
bool same_model(const std::string &saved, const std::string &connected);

// The input log (Settings > Advanced > Game > Logs, or M2_INPUT_TRACE=1): one
// line to the game's log for each device event (connected, removed, a button,
// a hat), with the device's name and GUID.
void trace_input_event(const SDL_Event &e, uint64_t frame);

struct JoyInput {
    enum Kind { None, Button, Axis, Hat } kind = None;
    std::string guid; // the device (SDL_GUIDToString)
    int index = 0;    // button, axis or hat number
    int rest = 0, full = 32767; // axis: raw value at rest and at full travel
    int mask = 0;     // hat: the SDL_HAT_ direction
    float value(const Devices &d, float deadzone) const; // 0..1
    std::string describe(const Devices &d) const;
    std::string save() const;
    static JoyInput parse(const std::string &s);
};

struct Binding {
    SDL_Scancode key = SDL_SCANCODE_UNKNOWN;
    PadInput pad;
    JoyInput joy;
};

struct Controls {
    std::array<float, kNumActions> touch{};
    bool touch_steering = false;
    Binding bind[kNumActions];
    float deadzone = 0.08f;       // stick and trigger dead zone (fraction of travel)
    float joy_deadzone = 0.02f;   // joystick (wheel, pedal) axis dead zone
    float wheel_sensitivity = 1.0f; // response curve, 0.25..3; 1 is linear
    // Gamepad steering (a stick, not a wheel): a stick's short throw drove
    // the game's wheel straight to the same position, far too sharp. The
    // stick now follows a response curve (pad_steer_curve,
    // pad_steer_sensitivity 0.25..1: gentler near centre, full lock kept) and
    // the wheel turns toward it at most pad_steer_speed of the full range per
    // frame (0.02..1; 1 is instant).
    float pad_steer_sensitivity = 0.55f;
    float pad_steer_speed = 0.07f;
    bool steer_invert = false;

    void set_defaults();
    // Current value of an action, 0..1 (keys and buttons are 0 or 1).
    float value(Action a, const bool *keys, const Devices &d) const;
    bool analog_source(Action a, const Devices &d) const; // an axis binding is in use

    // Build this frame's I/O board inputs. Keyboard steering ramps; analogue
    // steering and pedals are direct.
    rt::Inputs sample(const bool *keys, const Devices &d);
    // The steering holds its position by itself: an analogue wheel (a joystick
    // axis), no steering key pressed, no touch steering (app/selection_steer.h).
    bool steering_holds(const bool *keys, const Devices &d) const;

    // What gives an action now: "key", "pad", "joy", "touch" or nullptr.
    const char *source(Action a, const bool *keys, const Devices &d) const;
    // The input log: every binding, then (trace set) each action as it turns
    // on and off in sample, with what gave it.
    void log_bindings(const Devices &d) const;
    bool trace = false;
    uint64_t trace_frame = 0;

    // Live values for the UI
    float steer = 0, accel = 0, brake = 0;
    int gear = 1;
private:
    float pad_value(const PadInput &p, const Devices &d) const; // over every gamepad
    bool held_[kNumActions] = {};
    bool traced_[kNumActions] = {};
};

} // namespace app
