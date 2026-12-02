// Persisted scenery settings round-trip through the same format as launcher.ini.
// Streams keep tests isolated from the user's live profile.
#include "app/config.h"
#include "app/controls_help.h"
#include "app/quality.h"
#include <cstdio>
#include <sstream>

int main() {
    int failures = 0;
    auto check = [&](bool value, const char *message) {
        if (!value) { ++failures; std::fprintf(stderr, "FAIL: %s\n", message); }
    };
    app::Config original;
    check(original.draw_budget == 0 && original.aspect_ratio() == 0, "new installs preserve original defaults");
    original.aspect = "21:9";
    original.draw_distance = 2;
    original.draw_budget = 5000;
    std::ostringstream output;
    original.write(output);
    app::Config loaded;
    std::istringstream input(output.str());
    loaded.read(input);
    check(loaded.aspect_ratio() == 21.0 / 9.0 && loaded.draw_budget == 5000 && loaded.draw_distance == 2,
          "custom budget independent of aspect and distance survives save/load");
    std::istringstream automatic("draw_budget=0\naspect=21:9\n");
    loaded.read(automatic);
    check(loaded.draw_budget == 0 && loaded.aspect_ratio() == 21.0 / 9.0, "return to Automatic survives load");
    loaded.aspect = "32:9";
    check(loaded.aspect_ratio() == 21.0 / 9.0, "saved future aspect is capped at the supported view");
    for (auto value : {"-1", "1000001", "4294967296", "123oops", ""}) {
        std::istringstream bad(std::string("draw_budget=") + value + "\n");
        loaded.draw_budget = 9000;
        loaded.read(bad);
        check(loaded.draw_budget == 0, "invalid budget falls back to Automatic");
    }
    std::istringstream legacy("aspect=16:9\ndraw_distance=1\n");
    app::Config old;
    old.read(legacy);
    check(old.draw_budget == 0 && old.draw_distance == 1, "old settings use Automatic");
    check(!old.scenery_3d && !old.interpolate && !old.cars_near_model, "beta enhancements default off");
    {
        app::Config beta;
        beta.scenery_3d = beta.interpolate = beta.cars_near_model = true;
        std::ostringstream saved;
        beta.write(saved);
        app::Config back;
        std::istringstream in(saved.str());
        back.read(in);
        check(back.scenery_3d && back.interpolate && back.cars_near_model, "beta enhancements survive save/load");
    }
    for (auto mode : {"native", "native-direct", "1", "4"}) {
        app::Config saved;
        const std::string setting = std::string("supersampling=") + mode + "\n";
        std::istringstream resolution(setting);
        saved.read(resolution);
        const bool native = std::string_view(mode).starts_with("native");
        check(saved.uses_native_resolution() == native, "only native modes follow the window");
        std::ostringstream serialized;
        saved.write(serialized);
        // 0.21's native-direct is the native mode now (the screen's own resolution): saved as native
        const std::string expect = std::string_view(mode) == "native-direct" ? "supersampling=native\n" : setting;
        check(serialized.str().find(expect) != std::string::npos, "resolution mode survives save/load");
    }
    // the arcade multiples never past the screen (app/quality.h)
    check(app::arcade_scale_for(4, 1080) == 3 && app::arcade_scale_for(4, 1440) == 4 && app::arcade_scale_for(4, 720) == 2,
          "arcade multiple capped by the screen's height");
    check(app::arcade_scale_for(2, 2160) == 2 && app::arcade_scale_for(4, 0) == 4 && app::arcade_scale_for(9, 4320) == 4 &&
              app::arcade_scale_for(3, 400) == 1,
          "arcade multiple: as asked when it fits, 1 to 4");
    for (auto value : {"nan:9", "21:inf", "21:0", "-21:9"}) {
        loaded.aspect = value;
        check(loaded.aspect_ratio() == 0, "non-finite and invalid aspect rejected");
    }
    {
        app::Config fresh;
        check(fresh.update_check && fresh.update_checked_at == 0 && fresh.update_latest.empty(),
              "the update check is on, never run, by default");
        fresh.update_check = false;
        fresh.update_checked_at = 1764000000;
        fresh.update_latest = "v0.19.0";
        fresh.update_latest_url = "https://github.com/a/b/releases/tag/v0.19.0";
        fresh.update_dismissed = "v0.18.1";
        std::ostringstream saved;
        fresh.write(saved);
        app::Config back;
        std::istringstream in(saved.str());
        back.read(in);
        check(!back.update_check && back.update_checked_at == 1764000000 && back.update_latest == "v0.19.0" &&
                  back.update_latest_url == fresh.update_latest_url && back.update_dismissed == "v0.18.1",
              "the update check's state survives save/load");
        std::istringstream bad("update_latest_url=https://example.com/x\nupdate_checked_at=-5\n");
        back.read(bad);
        check(back.update_latest_url.empty() && back.update_checked_at == 0, "only GitHub's pages, no negative time");
    }
    {   // the touch controls' help: the first 3 races, then off; ticked again, it stays on
        app::Config c;
        int shown = 0;
        for (int race = 0; race < 8; ++race) shown += c.controls_help_shown();
        check(shown == app::Config::kControlsHelpRaces && !c.controls_help, "the help in the first 3 races, then off");
        c.controls_help = true;
        for (int race = 0; race < 8; ++race) shown += c.controls_help_shown();
        check(shown == app::Config::kControlsHelpRaces + 8 && c.controls_help, "ticked again: at every race");
    }
    {   // when a race's help starts: the selection screens' end, else the race's start; once a race
        app::HelpStart h;
        check(!h.update(false, false, true) && h.stopped(), "the demo: no help");
        check(!h.update(true, false, false) && h.stopped(), "the selection screens: none yet");
        check(h.update(false, false, false) && !h.stopped(), "the selection ends: the help (Gentlemen, the intro)");
        check(!h.update(false, true, false), "the race then starts: not again");
        check(!h.update(false, true, false), "nor later in the race");
        check(!h.update(true, false, false) && h.stopped() && h.update(false, true, false), "a new selection, a new race's help");
        app::HelpStart direct;
        check(!direct.update(false, false, false) && direct.update(false, true, false), "a race without the selection screens");
    }
    return failures ? 1 : 0;
}
