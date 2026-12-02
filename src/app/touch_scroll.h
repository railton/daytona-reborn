// A list scrolled by a finger, as a phone's own lists: a drag anywhere on it
// moves it, even one that starts on a checkbox, a button or a list (that item
// is then let go, so nothing toggles or opens), and a flick carries on and
// slows down. A tap that does not move stays a tap.
//
// Pure logic, fed once a frame with the pointer (a touch reaches Dear ImGui as
// the mouse) and tested on its own (tests/test_touch_scroll.cpp); the screens
// apply the distance it returns to their scroll and clamp it.
#pragma once

#include <cmath>

namespace app {

class TouchScroll {
public:
    // Movement before a press becomes a drag (pixels: about 10 dp on a phone, so a tap that wobbles is a tap).
    explicit TouchScroll(float threshold = 24.f) : threshold_(threshold) {}

    // Once a frame. down: the finger (the left button) held; y: the pointer; dt: the frame's time, s;
    // over: the pointer is over the list; typing: a text field takes the keys (its own drags select text).
    // Returns how far to scroll this frame (positive: the content moves up, the scroll grows).
    float update(bool down, float y, float dt, bool over, bool typing) {
        began_ = false;
        float delta = 0;
        if (down && !was_down_) {               // a new press: it stops a flick, and may become a drag
            tracking_ = over && !typing;
            dragging_ = false;
            velocity_ = 0;
            start_y_ = last_y_ = y;
        } else if (down && tracking_) {
            if (!dragging_ && std::fabs(y - start_y_) >= threshold_) {
                dragging_ = began_ = true;
                last_y_ = y;                    // from here on, the list follows the finger
            }
            if (dragging_) {
                delta = last_y_ - y;
                if (dt > 0) velocity_ = velocity_ * 0.6f + (delta / dt) * 0.4f; // smoothed: a touch screen's samples are uneven
                last_y_ = y;
            }
        } else if (!down) {
            if (was_down_ && dragging_ && held_still_ > kStillSeconds) velocity_ = 0; // stopped, then lifted: no flick
            dragging_ = tracking_ = false;
            if (std::fabs(velocity_) < kMinSpeed) velocity_ = 0;
            else if (dt > 0) {                  // the flick: on at its speed, slowing as a phone's lists do
                delta = velocity_ * dt;
                velocity_ *= std::exp(-kFriction * dt);
            }
        }
        // a finger held still on a drag: its flick is gone when it lifts
        if (down && dragging_) held_still_ = (delta == 0) ? held_still_ + dt : 0;
        else if (!down) held_still_ = 0;
        was_down_ = down;
        return delta;
    }

    // This frame a press turned into a drag: the item under the finger is to be let go.
    bool began_drag() const { return began_; }
    // A finger is moving the list (the items should not react to it).
    bool dragging() const { return dragging_; }
    // Moving on its own after a flick.
    bool flinging() const { return velocity_ != 0 && !dragging_; }
    // The list reached an end: no more flick.
    void stop() { velocity_ = 0; }

    static constexpr float kFriction = 3.5f;     // 1/s: a flick loses about 97 % of its speed in a second
    static constexpr float kMinSpeed = 30.f;     // px/s: slower than this, a flick stops
    static constexpr float kStillSeconds = 0.08f; // held still this long before lifting: no flick

private:
    float threshold_;
    bool was_down_ = false, tracking_ = false, dragging_ = false, began_ = false;
    float start_y_ = 0, last_y_ = 0, velocity_ = 0, held_still_ = 0;
};

} // namespace app
