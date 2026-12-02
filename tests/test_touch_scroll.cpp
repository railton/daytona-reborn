// A list scrolled by a finger (app/touch_scroll.h): a tap stays a tap, a drag
// past the threshold scrolls and lets the item under the finger go, a flick
// carries on and slows down, a new press stops it, a finger held still before
// lifting leaves no flick, and nothing happens outside the list or while
// typing.
#include "app/touch_scroll.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    const float dt = 1.f / 60.f;
    using app::TouchScroll;

    { // a tap, even one that wobbles under the threshold: no scroll, no drag
        TouchScroll s(24);
        float total = 0;
        total += s.update(true, 500, dt, true, false);
        for (int i = 0; i < 5; ++i) total += s.update(true, 500 - 2.f * i, dt, true, false);
        assert(!s.dragging());
        for (int i = 0; i < 30; ++i) total += s.update(false, 490, dt, true, false);
        assert(total == 0 && !s.flinging());
    }
    { // a drag: starts past the threshold (reported once), then follows the finger exactly
        TouchScroll s(24);
        s.update(true, 600, dt, true, false);
        int began = 0;
        float total = 0;
        for (int i = 1; i <= 20; ++i) {
            total += s.update(true, 600 - 10.f * i, dt, true, false);
            began += s.began_drag();
        }
        assert(began == 1 && s.dragging());
        // the first 30 px reach the threshold (24) and are not scrolled; the remaining 170 are
        assert(std::fabs(total - 170.f) < 0.01f);
        // held still a moment, then lifted: no flick
        for (int i = 0; i < 10; ++i) s.update(true, 400, dt, true, false);
        float after = 0;
        for (int i = 0; i < 60; ++i) after += s.update(false, 400, dt, true, false);
        assert(after == 0 && !s.flinging());
    }
    { // a flick: lifted while moving, it carries on, slows down and stops; a new press stops it at once
        TouchScroll s(24);
        s.update(true, 800, dt, true, false);
        for (int i = 1; i <= 10; ++i) s.update(true, 800 - 20.f * i, dt, true, false); // 1200 px/s up
        float first = s.update(false, 600, dt, true, false);
        assert(first > 10.f && s.flinging());
        float prev = first, total = first;
        int frames = 1;
        while (s.flinging() && frames < 600) {
            const float d = s.update(false, 600, dt, true, false);
            assert(d <= prev + 1e-4f); // slowing down
            prev = d, total += d, ++frames;
        }
        assert(!s.flinging() && frames < 300); // stopped within 5 s
        assert(total > 150.f && total < 600.f); // about speed / friction: 1200 / 3.5 = 340 px
        std::cout << "flick: " << total << " px over " << frames << " frames\n";

        s.update(true, 600, dt, true, false);
        for (int i = 1; i <= 10; ++i) s.update(true, 600 + 20.f * i, dt, true, false); // down: negative
        assert(s.update(false, 800, dt, true, false) < 0);
        assert(s.update(true, 800, dt, true, false) == 0 && !s.flinging()); // a touch stops it
        s.update(false, 800, dt, true, false);
        // the list's end stops a flick too
        s.update(true, 800, dt, true, false);
        for (int i = 1; i <= 10; ++i) s.update(true, 800 - 20.f * i, dt, true, false);
        s.update(false, 600, dt, true, false);
        s.stop();
        assert(s.update(false, 600, dt, true, false) == 0);
    }
    { // a press outside the list, or in a text field being typed in: never a scroll
        TouchScroll s(24);
        s.update(true, 600, dt, false, false);
        float total = 0;
        for (int i = 1; i <= 20; ++i) total += s.update(true, 600 - 10.f * i, dt, true, false);
        assert(total == 0 && !s.dragging());
        s.update(false, 400, dt, true, false);
        s.update(true, 600, dt, true, true);
        for (int i = 1; i <= 20; ++i) total += s.update(true, 600 - 10.f * i, dt, true, true);
        assert(total == 0 && !s.dragging());
    }
    std::cout << "touch_scroll: ok\n";
    return 0;
}
