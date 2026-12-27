// The home screen's About screen (the "i" beside Settings): what the game and
// this project are, what is new version by version, and the credits (the
// projects it builds on, the libraries and models it uses, the installed
// custom cars' authors), and what to do when something goes wrong (Help). A
// neon panel as the home's other screens, in four tabs; its text scrolls with the mouse wheel or a finger's drag. Every text
// goes through TX (the game's language).
#pragma once

#include <string>
#include <vector>

struct ImFont;

namespace app {

class InfoScreen {
public:
    enum Action { Stay, Back };
    void set_fonts(ImFont *display, ImFont *body) { display_ = display, body_ = body; }
    // cars: the installed custom cars, "name: its credit" (Settings > Cars), for the credits
    Action draw(const std::vector<std::string> &cars);
    void open(int tab = 0) { tab_ = tab, scroll_ = 0; } // 0 the game, 1 what's new, 2 credits, 3 help

private:
    ImFont *display_ = nullptr, *body_ = nullptr;
    int tab_ = 0;
    float scroll_ = 0;
    double copied_ = -10; // when the log was copied (a phone)
};

} // namespace app
