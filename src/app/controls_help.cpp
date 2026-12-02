// The controls' help on a PC (app/controls_help.h): its two panels, the
// keyboard's and the gamepad's, drawn with ImGui's draw list. Sizes are in
// the units of a 1600 x 900 screen, scaled to the window.
#include "app/controls_help.h"

#include "app/i18n.h"
#include "imgui.h"
#include "imgui_internal.h" // ShadeVertsLinearColorGradientKeepAlpha

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace app {
namespace {

struct Rgb {
    int r, g, b;
};
constexpr Rgb kGas{110, 225, 90}, kBrake{255, 95, 90}, kSteer{255, 212, 0}, kGear{80, 180, 255}, kView{235, 240, 255},
    kPause{190, 200, 225}, kWhite{255, 255, 255}, kMuted{165, 182, 220}, kGold{255, 212, 0}, kGoldLight{255, 236, 140},
    kNeon{64, 170, 255};

struct Painter {
    ImDrawList *d;
    ImFont *display, *body;
    float s;     // pixels per unit
    float alpha; // the fade
    ImU32 col(Rgb c, int a = 255) const { return IM_COL32(c.r, c.g, c.b, int(std::lround(a * alpha))); }
    ImVec2 p(float x, float y) const { return {x * s, y * s}; }
    float u(float v) const { return v * s; }

    ImVec2 text_size(ImFont *f, float size, const char *t) const { return f->CalcTextSizeA(u(size), FLT_MAX, 0, t); }
    // align: 0 left, 0.5 centred, 1 right, from x; y the text's top
    void text(ImFont *f, float size, float x, float y, Rgb c, const char *t, float align = 0, int a = 255) const {
        const float w = text_size(f, size, t).x;
        const ImVec2 at{u(x) - w * align, u(y)};
        d->AddText(f, u(size), {at.x + u(1.2f), at.y + u(1.5f)}, IM_COL32(0, 0, 0, int(150 * alpha)), t);
        d->AddText(f, u(size), at, col(c, a), t);
    }
    // a gradient from top to bottom in a rounded box
    void gradient_box(float x0, float y0, float x1, float y1, float r, Rgb top, Rgb bottom, int a) const {
        const int first = d->VtxBuffer.Size;
        d->AddRectFilled(p(x0, y0), p(x1, y1), IM_COL32_WHITE, u(r));
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(d, first, d->VtxBuffer.Size, p(x0, y0), p(x0, y1),
                                                      IM_COL32(top.r, top.g, top.b, 255), IM_COL32(bottom.r, bottom.g, bottom.b, 255));
        for (int i = first; i < d->VtxBuffer.Size; ++i)
            d->VtxBuffer[i].col = (d->VtxBuffer[i].col & 0x00ffffff) | (ImU32(std::lround(a * alpha)) << 24);
    }
    // a pill: a dot of the function's colour, then its text; right: x is its right end
    void chip(float x, float y, const std::string &t, Rgb accent, bool right = false, float size = 17) const {
        const float w = text_size(body, size, t.c_str()).x / s + 36, h = size + 14;
        if (right) x -= w;
        d->AddRectFilled(p(x, y), p(x + w, y + h), IM_COL32(10, 16, 36, int(235 * alpha)), u(h / 2));
        d->AddRect(p(x, y), p(x + w, y + h), col(accent, 220), u(h / 2), 0, u(1.6f));
        d->AddCircleFilled(p(x + 13, y + h / 2), u(4), col(accent), 12);
        text(body, size, x + 22, y + (h - size * 1.36f) / 2 + 0.5f, kWhite, t.c_str());
    }
    // a key: a dark cap rimmed in the function's colour, a soft glow under it; a label or an arrow
    void key(float x, float y, Rgb accent, const char *label, int arrow = -1, float w = 56, float h = 56) const {
        for (int k = 1; k <= 3; ++k)
            d->AddRectFilled(p(x - k * 1.5f, y + 2 - k + 4), p(x + w + k * 1.5f, y + h + 6 + k), col(accent, 22), u(12 + k));
        d->AddRectFilled(p(x, y + 6), p(x + w, y + h + 6), IM_COL32(3, 5, 12, int(255 * alpha)), u(11));
        gradient_box(x, y, x + w, y + h, 11, {52, 66, 104}, {22, 30, 56}, 255);
        d->AddRect(p(x, y), p(x + w, y + h), col(accent, 235), u(11), 0, u(2));
        d->AddLine(p(x + 12, y + 3), p(x + w - 12, y + 3), IM_COL32(255, 255, 255, int(70 * alpha)), u(1.5f));
        const float cx = x + w / 2, cy = y + h / 2 - 1, r = 11;
        if (arrow >= 0) { // 0 up, 1 down, 2 left, 3 right
            const float pts[4][6] = {{0, -r, r, r * .65f, -r, r * .65f}, {0, r, r, -r * .65f, -r, -r * .65f},
                                     {-r, 0, r * .65f, -r, r * .65f, r}, {r, 0, -r * .65f, -r, -r * .65f, r}};
            const float *q = pts[arrow];
            d->AddTriangleFilled(p(cx + q[0], cy + q[1]), p(cx + q[2], cy + q[3]), p(cx + q[4], cy + q[5]), col(accent));
        } else {
            float size = 24;
            while (size > 11 && text_size(body, size, label).x / s > w - 12) size -= 1;
            text(body, size, cx, cy - size * 0.68f, kWhite, label, 0.5f);
        }
    }
    // the panel: shadow, navy gradient, gold rim, the title (a checkered flag, CONTROLS, neon
    // stripes), the device in a chip at the right, the footer
    void panel(float x0, float y0, float x1, float y1, const std::string &device) const {
        for (int k = 1; k <= 6; ++k)
            d->AddRectFilled(p(x0 - k * 2, y0 + 10 - k * 2 + 6), p(x1 + k * 2, y1 + 10 + k * 2), IM_COL32(0, 0, 0, int(26 * alpha)), u(24 + k * 2));
        gradient_box(x0, y0, x1, y1, 24, {30, 46, 88}, {6, 11, 28}, 238);
        d->AddRect(p(x0, y0), p(x1, y1), col(kGold, 230), u(24), 0, u(2.5f));
        d->AddLine(p(x0 + 28, y0 + 2.5f), p(x1 - 28, y0 + 2.5f), IM_COL32(255, 255, 255, int(60 * alpha)), u(1.5f));
        const float fx = x0 + 30, fy = y0 + 25, cell = 7;
        for (int r = 0; r < 3; ++r)
            for (int q = 0; q < 4; ++q)
                if ((r + q) % 2 == 0) d->AddRectFilled(p(fx + q * cell, fy + r * cell), p(fx + (q + 1) * cell, fy + (r + 1) * cell), col(kWhite, 235));
        // CONTROLS, leaning as the home screen's type
        const int first = d->VtxBuffer.Size;
        text(display, 26, fx + 40, y0 + 18, kGoldLight, TX("CONTROLS"));
        const float base = u(y0 + 18 + 26);
        for (int i = first; i < d->VtxBuffer.Size; ++i) d->VtxBuffer[i].pos.x += (base - d->VtxBuffer[i].pos.y) * 0.18f;
        const float sx0 = fx + 48 + text_size(display, 26, TX("CONTROLS")).x / s + 16;
        for (int i = 0; i < 3; ++i) {
            const float sx = sx0 + i * 12;
            d->AddQuadFilled(p(sx + 8, y0 + 24), p(sx + 14, y0 + 24), p(sx + 6, y0 + 46), p(sx, y0 + 46), col(kNeon, 200 - i * 50));
        }
        chip(x1 - 30, y0 + 22, device, kNeon, true, 16);
        d->AddLine(p(x0 + 30, y0 + 64), p(x1 - 30, y0 + 64), IM_COL32(255, 255, 255, int(40 * alpha)), u(1));
        text(body, 14, (x0 + x1) / 2, y1 - 30, kMuted, TX("The keys and buttons are those of Settings > Controls"), 0.5f);
    }
};

int arrow_of(SDL_Scancode k) {
    switch (k) {
    case SDL_SCANCODE_UP: return 0;
    case SDL_SCANCODE_DOWN: return 1;
    case SDL_SCANCODE_LEFT: return 2;
    case SDL_SCANCODE_RIGHT: return 3;
    default: return -1;
    }
}
std::string key_name(SDL_Scancode k) {
    if (k == SDL_SCANCODE_UNKNOWN) return "-";
    const char *n = SDL_GetScancodeName(k);
    return n && *n ? n : "?";
}

void keyboard(const Painter &g, const Controls &c, float left, float top) {
    const float x0 = left, y0 = top, x1 = left + 1120, y1 = top + 272;
    g.panel(x0, y0, x1, y1, TX("Keyboard"));
    const float head = y0 + 84, ky = head + 28;
    auto heading = [&](float x, const char *t, Rgb colour) { g.text(g.body, 14, x, head, colour, t); };
    auto bound = [&](Action a, float x, float y, Rgb accent) {
        const SDL_Scancode k = c.bind[a].key;
        const std::string n = key_name(k);
        g.key(x, y, accent, n.c_str(), arrow_of(k));
    };
    auto divider = [&](float x) { g.d->AddLine(g.p(x, head + 4), g.p(x, y1 - 56), IM_COL32(255, 255, 255, int(38 * g.alpha)), g.u(1.5f)); };
    // steering and pedals: the accelerator above, steer left, the brake and steer right below
    float x = x0 + 50;
    heading(x, TX("STEERING AND PEDALS"), kSteer);
    bound(Accelerate, x + 62, ky, kGas);
    bound(SteerLeft, x, ky + 64, kSteer);
    bound(Brake, x + 62, ky + 64, kBrake);
    bound(SteerRight, x + 124, ky + 64, kSteer);
    g.chip(x + 200, ky + 2, TX("Accelerate"), kGas);
    g.chip(x + 200, ky + 44, TX("Brake"), kBrake);
    g.chip(x + 200, ky + 86, TX("Steer"), kSteer);
    divider(x0 + 380);
    x = x0 + 415;
    heading(x, TX("GEARBOX"), kGear);
    bound(GearDown, x, ky + 30, kGear);
    bound(GearUp, x + 66, ky + 30, kGear);
    g.text(g.body, 15, x + 28, ky + 100, kMuted, TX("down a gear"), 0.5f);
    g.text(g.body, 15, x + 94, ky + 100, kMuted, TX("up a gear"), 0.5f);
    divider(x0 + 590);
    x = x0 + 625;
    heading(x, TX("VIEW"), kView);
    for (int i = 0; i < 4; ++i) {
        bound(Action(View1 + i), x + i * 62, ky + 30, kView);
        const char n[2] = {char('1' + i), 0};
        g.text(g.body, 15, x + 28 + i * 62, ky + 100, kMuted, n, 0.5f);
    }
    divider(x0 + 910);
    x = x0 + 945;
    heading(x, TX("PAUSE"), kPause);
    g.key(x, ky + 30, kPause, "Esc", -1, 78); // the launcher's key (main.cpp), not a binding
}

// The gamepad drawn: where each control sits, from the pad's centre, in units.
struct PadSpot {
    float x, y;
};
constexpr PadSpot kLT{-140, -140}, kRT{140, -140}, kLB{-132, -80}, kRB{132, -80}, kLS{-100, -18}, kDpad{-48, 34},
    kRS{48, 34}, kFace{100, -18}, kBack{-18, -28}, kStart{18, -28};
PadSpot face(int b) {
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return {kFace.x, kFace.y + 25};
    case SDL_GAMEPAD_BUTTON_EAST: return {kFace.x + 25, kFace.y};
    case SDL_GAMEPAD_BUTTON_WEST: return {kFace.x - 25, kFace.y};
    default: return {kFace.x, kFace.y - 25};
    }
}
PadSpot spot(const PadInput &in) {
    if (in.kind == PadInput::Axis) switch (in.index) {
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return {kLT.x - 38, kLT.y}; // the tab's outer end, clear of its name
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return {kRT.x + 38, kRT.y};
        case SDL_GAMEPAD_AXIS_RIGHTX: case SDL_GAMEPAD_AXIS_RIGHTY: return kRS;
        default: return kLS;
        }
    switch (in.index) {
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_WEST: case SDL_GAMEPAD_BUTTON_NORTH:
        return face(in.index);
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return kLB;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return kRB;
    case SDL_GAMEPAD_BUTTON_START: return kStart;
    case SDL_GAMEPAD_BUTTON_BACK: return kBack;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return kLS;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return kRS;
    default: return kDpad;
    }
}
// A control's short name, as printed on the pad (its face buttons' own letters or symbols).
std::string pad_name(SDL_Gamepad *pad, const PadInput &in) {
    if (in.kind == PadInput::Axis) switch (in.index) {
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return "LT";
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return "RT";
        case SDL_GAMEPAD_AXIS_RIGHTX: case SDL_GAMEPAD_AXIS_RIGHTY: return TX("Right stick");
        default: return TX("Left stick");
        }
    switch (in.index) {
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
    case SDL_GAMEPAD_BUTTON_START: return "Start";
    case SDL_GAMEPAD_BUTTON_BACK: return "Back";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return TX("D-pad up");
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return TX("D-pad down");
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return TX("D-pad left");
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return TX("D-pad right");
    default: break;
    }
    switch (pad ? SDL_GetGamepadButtonLabel(pad, SDL_GamepadButton(in.index)) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return TX("Cross");
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return TX("Circle");
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return TX("Square");
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return TX("Triangle");
    default: break;
    }
    switch (in.index) { // no label known: the Xbox layout's
    case SDL_GAMEPAD_BUTTON_SOUTH: return "A";
    case SDL_GAMEPAD_BUTTON_EAST: return "B";
    case SDL_GAMEPAD_BUTTON_WEST: return "X";
    default: return "Y";
    }
}

// The pad's outline: its right half, top middle to bottom middle, mirrored (420 x 260 units).
std::vector<ImVec2> pad_outline(float scale) {
    auto bez = [](std::vector<ImVec2> &out, ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d) {
        for (int i = out.empty() ? 0 : 1; i <= 16; ++i) {
            const float t = i / 16.f, v = 1 - t;
            out.push_back({v * v * v * a.x + 3 * v * v * t * b.x + 3 * v * t * t * c.x + t * t * t * d.x,
                           v * v * v * a.y + 3 * v * v * t * b.y + 3 * v * t * t * c.y + t * t * t * d.y});
        }
    };
    std::vector<ImVec2> half;
    bez(half, {0, -92}, {45, -92}, {85, -112}, {130, -112});
    bez(half, {130, -112}, {175, -112}, {200, -88}, {208, -50});
    bez(half, {208, -50}, {222, 10}, {240, 100}, {222, 140});
    bez(half, {222, 140}, {205, 178}, {150, 182}, {128, 145});
    bez(half, {128, 145}, {110, 112}, {92, 82}, {55, 80});
    bez(half, {55, 80}, {30, 79}, {15, 79}, {0, 79});
    std::vector<ImVec2> all;
    for (const ImVec2 &q : half) all.push_back({q.x * scale, q.y * scale});
    for (auto it = half.rbegin() + 1; it != half.rend() - 1; ++it) all.push_back({-it->x * scale, it->y * scale});
    return all;
}

void gamepad(const Painter &g, const Controls &c, SDL_Gamepad *pad, float left, float top) {
    const float x0 = left, y0 = top, x1 = left + 1080, y1 = top + 430;
    const char *name = SDL_GetGamepadName(pad);
    g.panel(x0, y0, x1, y1, name && *name ? name : TX("Controller"));
    const float cx = (x0 + x1) / 2, cy = y0 + 236;
    auto at = [&](PadSpot q) { return g.p(cx + q.x, cy + q.y); };
    // the triggers' tabs above the shoulders
    for (int side = -1; side <= 1; side += 2) {
        const float tx = cx + side * 140;
        g.gradient_box(tx - 38, cy - 156, tx + 38, cy - 124, 14, {60, 74, 112}, {26, 34, 60}, 255);
        g.d->AddRect(g.p(tx - 38, cy - 156), g.p(tx + 38, cy - 124), g.col(side < 0 ? kBrake : kGas), g.u(14), 0, g.u(2));
        g.text(g.body, 14, tx, cy - 150, kWhite, side < 0 ? "LT" : "RT", 0.5f);
    }
    // the body: a glow, its gradient, a neon rim
    std::vector<ImVec2> outline = pad_outline(0.88f);
    for (ImVec2 &q : outline) q = g.p(cx + q.x, cy + q.y);
    for (int k = 4; k >= 1; --k)
        g.d->AddPolyline(outline.data(), int(outline.size()), g.col(kNeon, 18), ImDrawFlags_Closed, g.u(4.f * k));
    const int first = g.d->VtxBuffer.Size;
    g.d->AddConcavePolyFilled(outline.data(), int(outline.size()), IM_COL32_WHITE);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(g.d, first, g.d->VtxBuffer.Size, g.p(cx, cy - 110), g.p(cx, cy + 150),
                                                  IM_COL32(84, 102, 150, 255), IM_COL32(30, 40, 72, 255));
    for (int i = first; i < g.d->VtxBuffer.Size; ++i)
        g.d->VtxBuffer[i].col = (g.d->VtxBuffer[i].col & 0x00ffffff) | (ImU32(std::lround(255 * g.alpha)) << 24);
    g.d->AddPolyline(outline.data(), int(outline.size()), g.col({150, 200, 255}, 220), ImDrawFlags_Closed, g.u(2));
    // the shoulders' line (the bumpers), dipping in the middle
    {
        std::vector<ImVec2> line;
        for (int i = 0; i <= 16; ++i) {
            const float t = i / 16.f, v = 1 - t;
            const ImVec2 a{-132, -80}, b{-106, -90}, cc{-70, -64}, d{0, -64};
            line.push_back({v * v * v * a.x + 3 * v * v * t * b.x + 3 * v * t * t * cc.x + t * t * t * d.x,
                            v * v * v * a.y + 3 * v * v * t * b.y + 3 * v * t * t * cc.y + t * t * t * d.y});
        }
        for (int i = int(line.size()) - 2; i >= 0; --i) line.push_back({-line[i].x, line[i].y});
        for (ImVec2 &q : line) q = g.p(cx + q.x, cy + q.y);
        g.d->AddPolyline(line.data(), int(line.size()), g.col(kGear), 0, g.u(3.5f));
        g.text(g.body, 13, cx - 110, cy - 72, kGear, "LB", 0.5f);
        g.text(g.body, 13, cx + 110, cy - 72, kGear, "RB", 0.5f);
    }
    const ImU32 hole = IM_COL32(10, 14, 30, int(255 * g.alpha)), inner = IM_COL32(40, 48, 76, int(255 * g.alpha));
    g.d->AddCircleFilled(at(kLS), g.u(32), hole, 32);
    g.d->AddCircle(at(kLS), g.u(32), g.col(kSteer), 32, g.u(3.5f));
    g.d->AddCircleFilled(at(kLS), g.u(19), inner, 32);
    g.d->AddRectFilled(g.p(cx + kDpad.x - 6.5f, cy + kDpad.y - 18), g.p(cx + kDpad.x + 6.5f, cy + kDpad.y + 18), g.col(kView, 230), g.u(3));
    g.d->AddRectFilled(g.p(cx + kDpad.x - 18, cy + kDpad.y - 6.5f), g.p(cx + kDpad.x + 18, cy + kDpad.y + 6.5f), g.col(kView, 230), g.u(3));
    g.d->AddCircleFilled(at(kRS), g.u(27), hole, 32);
    g.d->AddCircle(at(kRS), g.u(27), g.col({150, 160, 190}), 32, g.u(3));
    g.d->AddCircleFilled(at(kRS), g.u(16), inner, 32);
    struct Face { int button; Rgb colour; };
    for (const Face f : {Face{SDL_GAMEPAD_BUTTON_NORTH, {240, 200, 50}}, Face{SDL_GAMEPAD_BUTTON_SOUTH, {90, 200, 100}},
                         Face{SDL_GAMEPAD_BUTTON_WEST, {70, 140, 240}}, Face{SDL_GAMEPAD_BUTTON_EAST, {230, 80, 80}}}) {
        const PadSpot q = face(f.button);
        g.d->AddCircleFilled(at(q), g.u(13), g.col(f.colour), 24);
        g.d->AddCircle(at(q), g.u(13), IM_COL32(255, 255, 255, int(120 * g.alpha)), 24, g.u(1.2f));
        const std::string n = pad_name(pad, {PadInput::Button, f.button});
        const float size = n.size() > 1 ? 9.f : 13.f;
        g.text(g.body, size, cx + q.x, cy + q.y - size * 0.68f, kWhite, n.size() > 1 ? n.substr(0, 1).c_str() : n.c_str(), 0.5f);
    }
    for (const PadSpot q : {kBack, kStart}) {
        g.d->AddCircleFilled(at(q), g.u(8), hole, 16);
        g.d->AddCircle(at(q), g.u(8), g.col(q.x > 0 ? kPause : Rgb{90, 100, 130}), 16, g.u(1.8f));
    }
    // the callouts: each function to its control, the labels in two columns, each kept apart
    struct Callout { PadSpot from; std::string label; Rgb colour; bool low = false; }; // low: under the others
    std::vector<Callout> callouts;
    auto bound = [&](Action a, const char *what, Rgb colour) {
        const PadInput &in = c.bind[a].pad;
        if (in.kind == PadInput::None) return;
        callouts.push_back({spot(in), pad_name(pad, in) + "  " + what, colour});
    };
    bound(Brake, TX("Brake"), kBrake);
    bound(GearDown, TX("Shift down"), kGear);
    bound(SteerLeft, TX("Steer"), kSteer);
    bound(Accelerate, TX("Accelerate"), kGas);
    bound(GearUp, TX("Shift up"), kGear);
    { // the views: one callout for the four face buttons, else one each
        bool faces = true;
        for (int v = View1; v <= View4; ++v) {
            const PadInput &in = c.bind[v].pad;
            faces &= in.kind == PadInput::Button && in.index <= SDL_GAMEPAD_BUTTON_NORTH;
        }
        if (faces) {
            std::string names;
            for (int v = View1; v <= View4; ++v) names += (names.empty() ? "" : " ") + pad_name(pad, c.bind[v].pad);
            callouts.push_back({{kFace.x + 38, kFace.y}, names + "  " + TX("Views 1 to 4"), kView});
        } else
            for (int v = View1; v <= View4; ++v) {
                char what[32];
                std::snprintf(what, sizeof what, TX("View %d"), v - View1 + 1);
                bound(Action(v), what, kView);
            }
    }
    // the launcher's button (main.cpp): its label under the others, its line down between the buttons
    callouts.push_back({kStart, std::string("Start  ") + TX("Pause"), kPause, true});
    for (int side = -1; side <= 1; side += 2) {
        std::vector<const Callout *> column;
        for (const Callout &k : callouts)
            if ((k.from.x < 0) == (side < 0)) column.push_back(&k);
        std::stable_sort(column.begin(), column.end(), [](const Callout *a, const Callout *b) {
            return a->low != b->low ? b->low : a->from.y < b->from.y;
        });
        float next = cy - 165;
        const float lx = cx + side * 310;
        for (const Callout *k : column) {
            const float ly = std::max(next, k->low ? cy + 60 : cy + k->from.y - 20); // the label's top
            next = ly + 50;
            const ImVec2 from = at(k->from), mid = g.p(lx - side * 26, ly + 15), end = g.p(lx, ly + 15);
            if (std::abs(ly + 15 - (cy + k->from.y)) > 60) { // far below: down, then across
                const ImVec2 corner{from.x, end.y};
                g.d->AddLine(from, corner, g.col(k->colour, 230), g.u(2));
                g.d->AddLine(corner, end, g.col(k->colour, 230), g.u(2));
            } else {
                g.d->AddLine(from, mid, g.col(k->colour, 230), g.u(2));
                g.d->AddLine(mid, end, g.col(k->colour, 230), g.u(2));
            }
            g.d->AddCircleFilled(from, g.u(4.5f), g.col(k->colour), 12);
            g.chip(lx + side * 6, ly, k->label, k->colour, side < 0);
        }
    }
}

} // namespace

void ControlsHelp::draw(const Controls &controls, const Devices &devices, double now, ImFont *display, ImFont *body) {
    if (armed_) armed_ = false, start_ = now; // its first frame on screen
    if (!showing(now)) return;
    const double t = now - start_;
    const auto *view = ImGui::GetMainViewport();
    const float w = view->Size.x, h = view->Size.y;
    ImFont *fallback = ImGui::GetFont();
    Painter g{ImGui::GetForegroundDrawList(), display ? display : fallback, body ? body : fallback,
              std::min(h / 900.f, w / 1250.f), float(std::clamp(std::min(t / 0.3, (kSeconds - t) / 0.8), 0.0, 1.0))};
    const float units_w = w / g.s, units_h = h / g.s;
    if (devices.pad) gamepad(g, controls, devices.pad, (units_w - 1080) / 2, units_h - 448);
    else keyboard(g, controls, (units_w - 1120) / 2, units_h - 300);
}

} // namespace app
