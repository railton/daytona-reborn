#include "app/info_screen.h"
#include "app/i18n.h"
#include "app/i18n_mark.h"
#include "app/neon_ui.h"
#include "app/report.h"
#include "app_version.h" // generated: cmake/app_version.cmake

#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace app {
using namespace neon;

namespace {

// A line of the screen: a heading, a paragraph or an item of a list.
struct Line {
    enum Kind { Heading, Text, Item, Small } kind;
    std::string text;
};

// What is new, version by version: this repository's own improvements, newest first (CHANGELOG.md has
// every detail, in English).
std::vector<Line> news() {
    return {
        {Line::Heading, "0.33.0"},
        {Line::Item, TX("Online: pick a server from a list, each with its latency, or type the address of your own.")},
        {Line::Item, TX("Online: the computer's cars in their own colours, the same for every player.")},
        {Line::Item, TX("The Help tab, here: where the game's log is, and how to report a problem.")},
        {Line::Item, TX("A new logo and a new icon: the game is Daytona Reborn.")},
        {Line::Heading, "0.32.0"},
        {Line::Item, TX("Online: the race data goes in much smaller messages: about 0.2 Mbit/s up for each player instead of 1.5, and less down too.")},
        {Line::Item, TX("A weak upload, Wi-Fi or a mobile line keeps up better, and the race is as smooth as before.")},
        {Line::Heading, "0.31.0"},
        {Line::Item, TX("Online: a network port that lands on a bad link of the route is measured and replaced by another, during the race too.")},
        {Line::Item, TX("A player dropped in the room before a race comes back on their own, as in a race.")},
        {Line::Item, TX("The start waits less when a player's line stalls.")},
        {Line::Heading, "0.30.0"},
        {Line::Item, TX("Online: a player far from the server, on a line that loses packets, races almost as smoothly as the others.")},
        {Line::Item, TX("The game sends its race data through two ports and asks again at once for what was lost.")},
        {Line::Item, TX("A dropped player has 25 seconds to take their place back in the race.")},
        {Line::Heading, "0.29.0"},
        {Line::Item, TX("The Daytona Builder: the game built from your ROM set in one window, on Windows, Linux and macOS, nothing to install.")},
        {Line::Item, TX("The builder also makes the Android APK and puts it on a phone connected by USB.")},
        {Line::Item, TX("A new builder updates the game in the same folder, and your saves and settings stay.")},
        {Line::Item, TX("The log says why the game went back to the menu or closed.")},
        {Line::Heading, "0.28.0"},
        {Line::Item, TX("On a phone, the settings made for a finger: a drag scrolls them, taller rows, switches and + and - buttons.")},
        {Line::Item, TX("Android's back gesture closes a screen or pauses the race.")},
        {Line::Item, TX("A weaker phone gets an image quality it holds.")},
        {Line::Item, TX("Every gamepad connected is read, and a wheel's buttons keep working after a firmware update.")},
        {Line::Heading, "0.27.0"},
        {Line::Item, TX("Online: the other players' custom cars drawn as theirs, when you have the same car installed.")},
        {Line::Item, TX("The controls' help at a race's start in the first 3 races: the keys, a drawn gamepad or the touch controls.")},
        {Line::Item, TX("The home screen shows the controller connected, or that the keyboard will drive.")},
        {Line::Item, TX("On a phone, the view button at the top right, within the index finger's reach, and a new app icon.")},
        {Line::Heading, "0.26.0"},
        {Line::Item, TX("The game on Android phones (beta): touch controls, the same home screen and online play.")},
        {Line::Item, TX("This About screen: the game, what is new and the credits.")},
        {Line::Item, TX("The image quality measured on the phone; it is lowered by itself if a race slows down.")},
        {Line::Item, TX("The players list in an online race shows each player's latency, and shows itself when places change.")},
        {Line::Item, TX("The game starts in the system's language: Portuguese, French or English.")},
        {Line::Heading, "0.25.0"},
        {Line::Item, TX("Online: the other players' cars about 35 ms closer to where they really are.")},
        {Line::Item, TX("AMD FSR 1 upscaling and sharpening, and a lower render scale for weaker graphics cards.")},
        {Line::Item, TX("HDR that brightens the sky, the sun, reflections and the bloom, on an HDR display.")},
        {Line::Item, TX("Custom cars imported from .zip files in Settings > Cars.")},
        {Line::Heading, "0.24.0"},
        {Line::Item, TX("Online: the other cars keep going when one player's line fails, and are drawn smoothly.")},
        {Line::Item, TX("Settings in four tabs, set by the graphics card at the first start.")},
        {Line::Item, TX("Play on a local network with the relay server on a PC at home.")},
        {Line::Heading, "0.22.0 - 0.23.0"},
        {Line::Item, TX("Custom cars in Settings > Cars, with the cockpit view of the car's own bonnet.")},
        {Line::Item, TX("Online: every car's data in order through the server, no more stops and jumps.")},
        {Line::Heading, "0.11.0 - 0.21.0"},
        {Line::Item, TX("Online rooms of up to 8 players across continents, through a relay server.")},
        {Line::Item, TX("The PC home screen in a neon look over an animated speedway.")},
        {Line::Item, TX("Image enhancements: bloom, an arcade monitor (CRT) look, paint reflections, car shadows.")},
        {Line::Item, TX("The race's textures upscaled by AI models on your computer, from your ROM set.")},
        {Line::Small, TX("Every change, with measurements and known limits: CHANGELOG.md on the project's page.")},
    };
}

std::vector<Line> about() {
    return {
        {Line::Heading, TX("The game")},
        {Line::Text, TX("Daytona USA is Sega's stock-car racing game for the arcades, made by Sega AM2 and released in 1994 "
                        "on the Sega Model 2 board: three courses, up to eight linked cabinets racing each other. The game, "
                        "its name, music and art belong to Sega.")},
        {Line::Heading, TX("This project")},
        {Line::Text, TX("This is not a new game or a remake: it is the original arcade game, recompiled. Its processors' "
                        "machine code was translated ahead of time into C++ and built into this program; nothing is "
                        "emulated while you play, and the game plays as the arcade's, frame for frame.")},
        {Line::Text, TX("This project is not made by Sega or affiliated with it, and does not distribute the game: it "
                        "is built from your own copy of the arcade's ROM set.")},
    };
}

std::vector<Line> credits(const std::vector<std::string> &cars) {
    std::vector<Line> l = {
        {Line::Heading, TX("Based on")},
        {Line::Item, TX("daytona-arcade-recomp, by alphanu1: the recompilation of the arcade's code.")},
        {Line::Item, TX("Daytona Reborn, by yodo113: the fork this project continues.")},
        {Line::Heading, TX("Libraries")},
        {Line::Item, "SDL 3 (Zlib)"},
        {Line::Item, "Dear ImGui (MIT)"},
        {Line::Item, "AMD FidelityFX FSR 1 (MIT)"},
        {Line::Item, TX("MAME: the board's hardware, as reference and transplanted code (BSD-3-Clause)")},
        {Line::Item, "ymfm, Aaron Giles (BSD-3-Clause)"},
        {Line::Item, "Berkeley SoftFloat 3e (BSD-3-Clause)"},
        {Line::Item, TX("7-Zip LZMA SDK (public domain)")},
        {Line::Heading, TX("AI texture models")},
        {Line::Item, "4xTextureDAT2_otf, Philip Hofmann (CC BY 4.0)"},
        {Line::Item, "4x-PBRify_UpscalerV4, Kim2091 (CC0 1.0)"},
        {Line::Item, "RealESRGAN_x4plus, Xintao Wang et al. (BSD-3-Clause)"},
    };
    if (!cars.empty()) {
        l.push_back({Line::Heading, TX("Custom cars installed")});
        for (const auto &c : cars) l.push_back({Line::Item, c});
    }
    l.push_back({Line::Small, TX("Daytona USA is a trademark of Sega. Every component's licence: THIRD_PARTY.md on the project's page.")});
    return l;
}

std::vector<Line> help() {
#ifndef M2_TOUCH
    char before[256];
    std::snprintf(before, sizeof before, TX("If the game closed by itself, send the session before too: %s"), report::previous_log_name().c_str());
#endif
    return {
        {Line::Heading, TX("Something went wrong?")},
#ifdef M2_TOUCH
        {Line::Text, TX("Open an issue on the project's page, say what happened and paste the log (Copy the log).")},
#else
        {Line::Text, TX("Open an issue on the project's page, say what happened and attach the game's log.")},
#endif
        {Line::Heading, TX("The game's log")},
        {Line::Text, report::log_file()},
#ifdef M2_TOUCH
        {Line::Item, TX("Copy the log takes this session and the one before. The file itself is seen from a computer connected by USB.")},
#else
        {Line::Item, before},
#endif
        {Line::Small, TX("Issues are public. The log can hold the names of the players in your online rooms, the rooms' codes and a "
                         "server's address: remove what you do not want to show.")},
    };
}

} // namespace

InfoScreen::Action InfoScreen::draw(const std::vector<std::string> &cars) {
    const auto *view = ImGui::GetMainViewport();
    const float w = view->Size.x, h = view->Size.y;
#ifdef M2_TOUCH
    const float scale = std::max(0.13f, std::min(h / 640.f, w / 1250.f)); // a phone: larger, for a finger
#else
    const float scale = std::max(0.13f, std::min(h / 900.f, w / 980.f));
#endif
    ImFont *body = body_ ? body_ : ImGui::GetFont(), *display = display_ ? display_ : body;
    const ImU32 white = rgba(0.97f, 0.98f, 1), muted = rgba(0.70f, 0.78f, 0.90f), cyan = rgba(0.38f, 0.80f, 1),
                yellow = rgba(1, 0.83f, 0.2f);
    const float pw = std::min(w - 32.f, 900 * scale), ph = h - 32.f;
    const float x0 = view->Pos.x + (w - pw) * 0.5f, y0 = view->Pos.y + 16.f;
    Action action = Stay;

    ImGui::SetNextWindowPos(view->Pos);
    ImGui::SetNextWindowSize(view->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##info_screen", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    auto *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(view->Pos, {view->Pos.x + w, view->Pos.y + h}, rgba(0.01f, 0.03f, 0.08f, 0.55f)); // the scene, dimmed
    const auto panel = rounded({x0, y0}, {x0 + pw, y0 + ph}, 0, 16 * scale);
    fill(draw, panel, rgba(0.05f, 0.11f, 0.25f, 0.97f), rgba(0.02f, 0.05f, 0.12f, 0.97f), y0, y0 + ph);
    glow(draw, panel, kBlue, 0.9f, scale);
    const float pad = 28 * scale, lx = x0 + pad, inner = pw - 2 * pad;

    // the title and the version
    float y = y0 + 20 * scale;
    italic(draw, display, fit(display, 32 * scale, TX("About"), inner * 0.5f), {lx, y}, white, TX("About"), 0.18f);
    char version[96];
    std::snprintf(version, sizeof version, TX("v%s (%s)"), DAYTONA_APP_VERSION, DAYTONA_APP_COMMIT);
    const ImVec2 vs = measure(body, 17 * scale, version);
    draw->AddText(body, 17 * scale, {lx + inner - vs.x, y + 12 * scale}, muted, version);
    y += 54 * scale;

    // the tabs
    const char *tabs[] = {TX("The game"), TX("What's new"), TX("Credits"), TX("Help")};
    const float tab_h = 46 * scale, gap = 10 * scale, tab_w = (inner - 3 * gap) / 4;
    for (int k = 0; k < 4; ++k) {
        char id[16];
        std::snprintf(id, sizeof id, "##info_tab%d", k);
        if (choice(draw, body, scale, id, tabs[k], {lx + k * (tab_w + gap), y}, {lx + k * (tab_w + gap) + tab_w, y + tab_h},
                   tab_ == k, 21))
            tab_ = k, scroll_ = 0;
    }
    y += tab_h + 16 * scale;

    // the text, in a clipped area that scrolls; Back at the foot
    const float back_h = 60 * scale, area_top = y, area_bottom = y0 + ph - pad - back_h - 12 * scale;
    const std::vector<Line> lines = tab_ == 0 ? about() : tab_ == 1 ? news() : tab_ == 2 ? credits(cars) : help();
    const float text_size = 19 * scale, heading_size = 23 * scale, small_size = 16 * scale;
    // lay out once to know the height
    auto height_of = [&](const Line &l) {
        const float size = l.kind == Line::Heading ? heading_size : l.kind == Line::Small ? small_size : text_size;
        const float width = l.kind == Line::Item ? inner - 26 * scale : inner;
        const ImVec2 sz = body->CalcTextSizeA(size, FLT_MAX, width, l.text.c_str());
        return sz.y + (l.kind == Line::Heading ? 10 * scale : 8 * scale) + (l.kind == Line::Heading ? 8 * scale : 0);
    };
    float total = 0;
    for (const auto &l : lines) total += height_of(l);
    const float overflow = std::max(0.f, total - (area_bottom - area_top));
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool over = mouse.x >= x0 && mouse.x <= x0 + pw && mouse.y >= area_top && mouse.y <= area_bottom;
    if (over) scroll_ -= ImGui::GetIO().MouseWheel * 60 * scale;
    if (over && ImGui::IsMouseDragging(0, 8.f)) scroll_ -= ImGui::GetIO().MouseDelta.y;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown)) scroll_ += 60 * scale;
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp)) scroll_ -= 60 * scale;
    scroll_ = std::clamp(scroll_, 0.f, overflow);
    draw->PushClipRect({x0, area_top}, {x0 + pw, area_bottom}, true);
    float ty = area_top - scroll_;
    for (const auto &l : lines) {
        const float hgt = height_of(l);
        if (ty + hgt >= area_top && ty <= area_bottom) {
            if (l.kind == Line::Heading) {
                italic(draw, body, heading_size, {lx, ty + 8 * scale}, yellow, l.text.c_str(), 0.14f);
                const float tw = measure(body, heading_size, l.text.c_str()).x;
                draw->AddLine({lx + tw + 14 * scale, ty + 8 * scale + heading_size * 0.6f},
                              {lx + inner, ty + 8 * scale + heading_size * 0.6f}, rgba(0.5f, 0.75f, 1, 0.3f), 1 * scale);
            } else if (l.kind == Line::Item) {
                draw->AddCircleFilled({lx + 8 * scale, ty + text_size * 0.55f}, 3.5f * scale, cyan);
                draw->AddText(body, text_size, {lx + 26 * scale, ty}, white, l.text.c_str(), nullptr, inner - 26 * scale);
            } else {
                draw->AddText(body, l.kind == Line::Small ? small_size : text_size, {lx, ty + (l.kind == Line::Small ? 6 * scale : 0)},
                              l.kind == Line::Small ? muted : white, l.text.c_str(), nullptr, inner);
            }
        }
        ty += hgt;
    }
    draw->PopClipRect();
    if (overflow > 0) { // a thin bar: where the text is
        const float bar_h = (area_bottom - area_top) * (area_bottom - area_top) / total;
        const float by = area_top + (area_bottom - area_top - bar_h) * (scroll_ / overflow);
        draw->AddRectFilled({x0 + pw - 10 * scale, by}, {x0 + pw - 5 * scale, by + bar_h}, rgba(0.38f, 0.78f, 1, 0.6f), 3 * scale);
    }

    const float by = y0 + ph - pad - back_h;
    if (tab_ == 3) {
        const float back_x = lx + inner - 220 * scale, bw = (back_x - lx - 2 * gap) / 2;
        if (main_button(draw, body, scale, TX("Open an issue"), {lx, by}, {lx + bw, by + back_h}, false, 21)) report::open_issue();
#ifdef M2_TOUCH
        const char *second = ImGui::GetTime() - copied_ < 3 ? TX("Copied") : TX("Copy the log");
        if (main_button(draw, body, scale, second, {lx + bw + gap, by}, {lx + 2 * bw + gap, by + back_h}, false, 21) && report::copy_logs())
            copied_ = ImGui::GetTime();
#else
        if (main_button(draw, body, scale, TX("Open the logs folder"), {lx + bw + gap, by}, {lx + 2 * bw + gap, by + back_h}, false, 21))
            report::open_logs_folder();
#endif
    }
    if (main_button(draw, body, scale, TX("Back"), {lx + inner - 220 * scale, by}, {lx + inner, by + back_h}, false, 28) ||
        ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false))
        action = Back;
    ImGui::End();
    ImGui::PopStyleVar();
    return action;
}

} // namespace app
