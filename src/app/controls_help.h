// The controls' help on a PC: over a race's intro, a panel at the foot of the
// screen with what drives the car, as Settings > Controls binds it. With a
// gamepad connected, a gamepad drawn with each function's button pointed
// at; else the keyboard's keys. One colour per function (accelerate green,
// brake red, steer gold, the gearbox blue, the views white, the pause grey),
// on the home screen's navy with its gold rim. The phone has its own help
// beside its touch controls (app/touch_hints.h).
//
// When: HelpStart (also the phone's), shown in the first races
// (Config::controls_help, Config::controls_help_shown).
#pragma once

#include "app/controls.h"

struct ImFont;

namespace app {

// When a race's help starts: at the end of the selection screens (after
// "Gentlemen start your engines": the race's intro, its rolling start and
// countdown follow, about 10 s), else at a race's start (a race begun
// without those screens); stopped back on the selection or the demo.
class HelpStart {
public:
    // Once a frame, the game's state. True: this frame starts the help.
    bool update(bool selecting, bool racing, bool attract) {
        const bool chosen = was_selecting_ && !selecting && !attract;
        bool start = false;
        if (!started_ && (chosen || (racing && !was_racing_))) start = started_ = true;
        if (selecting || attract) started_ = false, stop_ = true;
        else stop_ = false;
        was_selecting_ = selecting;
        was_racing_ = racing;
        return start;
    }
    // Back on the selection screens or the demo: no help there.
    bool stopped() const { return stop_; }

private:
    bool was_selecting_ = false, was_racing_ = false, started_ = false, stop_ = false;
};

class ControlsHelp {
public:
    static constexpr double kSeconds = 15; // the race's intro and countdown (about 10 s), then 5 s of the race
    // A race's help: its time counted from its first frame drawn (on a PC the selection screens
    // and "Gentlemen start your engines" run behind the home's "Preparing the race...")
    void start() { armed_ = true, start_ = -1; }
    void stop() { armed_ = false, start_ = -1; }
    bool showing(double now) const { return armed_ || (start_ >= 0 && now - start_ < kSeconds); }
    // The panel, over everything (the foreground draw list), faded in and out.
    void draw(const Controls &controls, const Devices &devices, double now, ImFont *display, ImFont *body);

private:
    bool armed_ = false;
    double start_ = -1;
};

} // namespace app
