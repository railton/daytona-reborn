#pragma once
// The touch controls' help: after "Gentlemen start your engines", over
// the race's intro and its first seconds, each control's
// name beside it in a bubble pointing at it (steer, above the wheel; the
// gears, beside it, with the manual gearbox only; the pedals; the view; the
// pause), so a new player finds them. Each bubble goes once its control is
// used (TouchControls::used), all of them after kSeconds. Shown in the first
// races (Config::controls_help, Settings > Controls).
#include "app/i18n.h"
#include "app/touch_controls.h"
#include "imgui.h"
#include "imgui_internal.h" // ShadeVertsLinearColorGradientKeepAlpha

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace app {

class TouchHints {
public:
    // from the selection screens' end: the race's intro and countdown (about 10 s), then 5 s of the race
    static constexpr double kSeconds = 15;

    // A race starts: the help from now; the controls' use counted from now.
    void start(TouchControls &touch, double now) {
        start_ = now;
        touch.used = 0;
    }
    void stop() { start_ = -1; }
    bool showing(double now) const { return start_ >= 0 && now - start_ < kSeconds; }

    void draw(const TouchControls &touch, double now) const {
        if (!showing(now)) return;
        const double t = now - start_;
        const float alpha = float(std::clamp(std::min(t / 0.3, (kSeconds - t) / 0.8), 0.0, 1.0));
        auto *d = ImGui::GetForegroundDrawList();
        const float u = touch.unit;
        using U = TouchControls;
        for (const auto &b : touch.boxes) {
            switch (b.action) {
            case U::Steering:
                if (!(touch.used & U::UsedSteering))
                    bubble(d, u, alpha, Point::Down, {touch.ring_x, touch.ring_y - touch.ring_r - 4 * u},
                           {{TX("Drag sideways to steer"), 0}});
                if (touch.manual && !(touch.used & U::UsedGear)) // beside the wheel, at its arrows
                    bubble(d, u, alpha, Point::Left, {touch.ring_x + touch.ring_r + 4 * u, touch.ring_y},
                           {{TX("Shift up"), 1}, {TX("Shift down"), -1}});
                break;
            case Accelerate:
                if (!(touch.used & U::UsedGas)) bubble(d, u, alpha, Point::Down, {b.cx(), b.y - 4 * u}, {{TX("Accelerator"), 0}});
                break;
            case Brake:
                if (!(touch.used & U::UsedBrake)) bubble(d, u, alpha, Point::Down, {b.cx(), b.y - 4 * u}, {{TX("Brake pedal"), 0}});
                break;
            case U::View:
                if (!(touch.used & U::UsedView))
                    bubble(d, u, alpha, Point::Up, {b.cx(), b.y + b.h + 4 * u}, {{TX("Change the view"), 0}});
                break;
            case U::Menu:
                if (!(touch.used & U::UsedMenu)) bubble(d, u, alpha, Point::Up, {b.cx(), b.y + b.h + 4 * u}, {{TX("Pause"), 0}});
                break;
            default: break;
            }
        }
    }

private:
    double start_ = -1;

    // where the bubble's tip points: down (the bubble above `at`), up (below it), left (to its right)
    enum class Point { Down, Up, Left };
    struct Line {
        const char *text;
        int arrow; // 1 an up arrow before the text, -1 a down one, 0 none
    };

    static ImU32 col(int r, int g, int b, int a, float alpha) { return IM_COL32(r, g, b, int(std::lround(a * alpha))); }

    static void arrow(ImDrawList *d, ImVec2 c, float s, int dir, ImU32 colour) {
        const ImVec2 p[3] = {{c.x - s, c.y + dir * s * .55f}, {c.x, c.y - dir * s * .55f}, {c.x + s, c.y + dir * s * .55f}};
        d->AddPolyline(p, 3, colour, 0, s * .42f);
    }

    static void bubble(ImDrawList *d, float u, float alpha, Point point, ImVec2 at, std::initializer_list<Line> lines) {
        ImFont *font = ImGui::GetFont();
        const float size = 17 * u, pad_x = 10 * u, pad_y = 7 * u, tip = 7 * u, round = 9 * u, gap = 4 * u;
        const float icon = size * .9f; // an arrow's room before its line
        float tw = 0;
        for (const Line &l : lines) tw = std::max(tw, font->CalcTextSizeA(size, FLT_MAX, 0, l.text).x + (l.arrow ? icon : 0));
        const float w = tw + 2 * pad_x + 4 * u, h = lines.size() * size + (lines.size() - 1) * gap + 2 * pad_y;
        const auto *view = ImGui::GetMainViewport();
        float x, y;
        if (point == Point::Left) x = at.x + tip, y = at.y - h / 2;
        else x = at.x - w / 2, y = point == Point::Down ? at.y - tip - h : at.y + tip;
        x = std::clamp(x, view->Pos.x + 4 * u, view->Pos.x + view->Size.x - 4 * u - w);
        y = std::clamp(y, view->Pos.y + 4 * u, view->Pos.y + view->Size.y - 4 * u - h);
        const ImVec2 a{x, y}, b{x + w, y + h};
        const ImU32 edge = col(255, 212, 0, 235, alpha);
        // a soft shadow, the body's gradient (navy, lighter at the top), a gold rim, a glint along the top
        for (int k = 3; k >= 1; --k)
            d->AddRectFilled({a.x - k * u, a.y - k * u + 2 * u}, {b.x + k * u, b.y + k * u + 2 * u}, col(0, 0, 0, 40, alpha), round + k * u);
        const int first = d->VtxBuffer.Size;
        d->AddRectFilled(a, b, col(255, 255, 255, 255, alpha), round);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(d, first, d->VtxBuffer.Size, a, {a.x, b.y}, col(34, 52, 96, 255, 1),
                                                      col(8, 14, 34, 255, 1));
        for (int i = first; i < d->VtxBuffer.Size; ++i) // the body a little see-through
            d->VtxBuffer[i].col = (d->VtxBuffer[i].col & 0x00ffffff) | (ImU32(std::lround(225 * alpha)) << 24);
        d->AddRect(a, b, edge, round, 0, 1.6f * u);
        d->AddLine({a.x + round, a.y + 1.6f * u}, {b.x - round, a.y + 1.6f * u}, col(255, 255, 255, 60, alpha), 1 * u);
        // the tip, in the rim's gold
        if (point == Point::Left) {
            const float ty = std::clamp(at.y, a.y + round + tip, b.y - round - tip);
            d->AddTriangleFilled({a.x, ty - tip}, {a.x, ty + tip}, {a.x - tip, ty}, edge);
        } else {
            const float tx = std::clamp(at.x, a.x + round + tip, b.x - round - tip);
            const float ty = point == Point::Down ? b.y : a.y, dy = point == Point::Down ? tip : -tip;
            d->AddTriangleFilled({tx - tip, ty}, {tx + tip, ty}, {tx, ty + dy}, edge);
        }
        // the lines: centred; with arrows, in a column at the left, each arrow before its text, in
        // gold; the text with a faint shadow
        bool arrows = false;
        for (const Line &l : lines) arrows |= l.arrow != 0;
        float ly = a.y + pad_y;
        for (const Line &l : lines) {
            const float lw = font->CalcTextSizeA(size, FLT_MAX, 0, l.text).x + (l.arrow ? icon : 0);
            float lx = arrows ? a.x + pad_x + 2 * u : a.x + (w - lw) / 2;
            if (l.arrow) {
                arrow(d, {lx + icon * .38f, ly + size * .52f}, size * .3f, l.arrow, edge);
                lx += icon;
            }
            d->AddText(font, size, {lx + 1 * u, ly + 1 * u}, col(0, 0, 0, 150, alpha), l.text);
            d->AddText(font, size, {lx, ly}, col(255, 255, 255, 255, alpha), l.text);
            ly += size + gap;
        }
    }
};

} // namespace app
