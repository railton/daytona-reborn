#include "app/online_overlay.h"
#include "app/i18n.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <string>
#include <vector>

namespace app {

uint32_t online_car_colour(int car) {
    // CAR NUMBER 1..8, the lit paint of each linked car (measured on an
    // 8-cabinet race through the relay): red, blue, yellow, green, charcoal,
    // pink, cyan, orange. 0.12.0: the first measurement read m2run's BGRA
    // dumps as RGB, red and blue swapped (violet for the red car 1)
    static const uint32_t colours[] = {0xd84870, 0x1c8aff, 0xf0e82c, 0x2ad89a,
                                       0x44403c, 0xf0c4d8, 0x1ee2f2, 0xf09a5a};
    return car >= 1 && car <= 8 ? colours[car - 1] : 0x808080;
}

namespace {
// Lean everything drawn since vertex `from` to the right, like the game's
// italic HUD figures: x moves by (pivot - y) * lean.
void lean(ImDrawList *draw, int from, float pivot, float lean) {
    for (int i = from; i < draw->VtxBuffer.Size; ++i) draw->VtxBuffer[i].pos.x += (pivot - draw->VtxBuffer[i].pos.y) * lean;
}

// Text with a black outline, as the arcade HUD draws its figures.
void outlined(ImDrawList *draw, ImFont *font, float size, ImVec2 at, ImU32 colour, ImU32 outline, float width,
              const char *text) {
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            if (dx || dy) draw->AddText(font, size, {at.x + dx * width, at.y + dy * width}, outline, text);
    draw->AddText(font, size, at, colour, text);
    draw->AddText(font, size, {at.x + width * 0.5f, at.y}, colour, text); // a little bolder
}

// The colour a car's name is written in: its paint, the charcoal car's lightened
// to read on the dark bars.
uint32_t name_colour(int car) { return car == 5 ? 0xb6b0a8 : online_car_colour(car); }

// Dark car colours (5 charcoal, 1 red, 2 blue) take white figures, the others black.
bool light(uint32_t rgb) {
    const int r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
    return r * 299 + g * 587 + b * 114 > 140000;
}
} // namespace

void draw_online_players(const online::Status &room, float alpha, const std::array<int, 9> &ranks) {
    if (alpha <= 0.f || room.names.empty()) return;
    const auto *view = ImGui::GetMainViewport();
#ifdef M2_TOUCH
    const float s = std::max(0.5f, view->Size.y / 768.f) * 1.1f; // a phone: larger, in the top strip
#else
    const float s = std::max(0.5f, view->Size.y / 768.f);
#endif
    auto *draw = ImGui::GetForegroundDrawList();
    const auto rgba = [alpha](uint32_t rgb, float a = 1.f) {
        return IM_COL32((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff, int(255 * a * alpha));
    };
    ImFont *font = ImGui::GetFont();
    constexpr uint32_t kYellow = 0xffd400, kLime = 0x6cff2a, kWhite = 0xffffff, kBlack = 0x000000, kBlue = 0x60c4ff;
    constexpr uint32_t kRed = 0xff5a50, kAmber = 0xffc040, kMuted = 0xb4c4e0, kNavy = 0x0b1630;
    const int players = std::min(int(room.names.size()), 8);
    const float row_h = (players > 4 ? 30.f : 36.f) * s, gap = 4.f * s, title_size = 19.f * s;
    const float name_size = (players > 4 ? 19.f : 21.f) * s, place_size = (players > 4 ? 22.f : 26.f) * s, small = 15.f * s;
#ifdef M2_TOUCH
    // a phone: at the top, between the lap counter (the HUD's left corner) and the speedometer (its centre),
    // clear of the road and of the touch controls
    const ImVec2 at(view->Pos.x + view->Size.x * 0.165f, view->Pos.y + 8.f * s);
#else
    const ImVec2 at(view->Pos.x + 22.f * s, view->Pos.y + view->Size.y * 0.19f);
#endif

    // the order: by place in the race when every player's is known, else by car
    std::vector<int> cars;
    bool standings = players > 1;
    for (int car = 1; car <= players; ++car) {
        cars.push_back(car);
        standings &= ranks[car] >= 0;
    }
    if (standings) std::stable_sort(cars.begin(), cars.end(), [&](int a, int b) { return ranks[a] < ranks[b]; });

    // the names first, to size the panel to the longest
    std::vector<std::string> names(9);
    float name_w = 0.f;
    for (int car : cars) {
        char unnamed[64];
        std::snprintf(unnamed, sizeof unnamed, TX("Player %d"), car);
        std::string name = room.names[car - 1].empty() ? unnamed : room.names[car - 1];
        if (car == room.position) name += TX(" (you)");
        name_w = std::max(name_w, font->CalcTextSizeA(name_size, FLT_MAX, 0.f, name.c_str()).x);
        names[car] = std::move(name);
    }
    const float pad = 10.f * s, place_w = 44.f * s, stripe = 5.f * s, net_w = 92.f * s;
    const float pw = pad * 2 + place_w + stripe + 12.f * s + std::max(name_w, 120.f * s) + 16.f * s + net_w;
    const float head_h = title_size + 14.f * s;
    const float ph = pad + head_h + players * row_h + (players - 1) * gap + pad;

    // each car's row slides to its new place; a place won or lost flashes an arrow for 2 s
    static float shown_y[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    static int last_rank[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    static double moved_at[9] = {}, last_frame = 0;
    static int moved_dir[9] = {};
    const double t = ImGui::GetTime();
    const float step = float(std::min(0.1, std::max(0.0, t - last_frame)));
    last_frame = t;

    // the panel: dark navy, a blue neon rim, as the home's and the room's
    const ImVec2 a(at.x, at.y), b(at.x + pw, at.y + ph);
    const float round = 10.f * s;
    for (int k = 1; k <= 4; ++k)
        draw->AddRect({a.x - k * 2.f * s, a.y - k * 2.f * s}, {b.x + k * 2.f * s, b.y + k * 2.f * s}, rgba(kBlue, 0.12f / k), round + k * 2.f * s,
                      0, 2.f * s);
    draw->AddRectFilled(a, b, rgba(kNavy, 0.42f), round); // translucent: the race shows through
    draw->AddRect(a, b, rgba(kBlue, 0.85f), round, 0, 1.5f * s);
    {   // the title, and the latency column's head
        const char *title = standings ? TX("STANDINGS") : TX("PLAYERS");
        outlined(draw, font, title_size, {a.x + pad + 2.f * s, a.y + pad - 1.f * s}, rgba(kYellow), rgba(kBlack), 1.5f * s, title);
        const char *ping = TX("PING");
        const float pwid = font->CalcTextSizeA(small, FLT_MAX, 0.f, ping).x;
        draw->AddText(font, small, {b.x - pad - pwid, a.y + pad + 2.f * s}, rgba(kMuted), ping);
        draw->AddLine({a.x + pad, a.y + pad + head_h - 5.f * s}, {b.x - pad, a.y + pad + head_h - 5.f * s}, rgba(kBlue, 0.35f), 1.f * s);
    }

    const float top = a.y + pad + head_h;
    for (size_t i = 0; i < cars.size(); ++i) {
        const int car = cars[i];
        const float target = top + float(i) * (row_h + gap);
        if (shown_y[car] < 0 || std::fabs(shown_y[car] - target) > ph) shown_y[car] = target;
        shown_y[car] += (target - shown_y[car]) * std::min(1.f, step * 10.f);
        if (standings && last_rank[car] >= 0 && ranks[car] != last_rank[car])
            moved_at[car] = t, moved_dir[car] = ranks[car] < last_rank[car] ? 1 : -1;
        last_rank[car] = standings ? ranks[car] : -1;
        const float y = shown_y[car];
        const bool me = car == room.position;
        const uint32_t colour = online_car_colour(car);
        const ImVec2 ra(a.x + pad, y), rb(b.x - pad, y + row_h);
        draw->AddRectFilled(ra, rb, rgba(kBlack, me ? 0.32f : 0.18f), 6.f * s);
        if (me) draw->AddRect(ra, rb, rgba(kYellow, 0.95f), 6.f * s, 0, 2.f * s);
        // the place (or the car's number) in its car's colour, a stripe of it
        char figure[16];
        if (standings) std::snprintf(figure, sizeof figure, TX("%d."), ranks[car] + 1);
        else std::snprintf(figure, sizeof figure, "%d", car);
        draw->AddRectFilled(ra, {ra.x + place_w, rb.y}, rgba(colour, 0.85f), 6.f * s, ImDrawFlags_RoundCornersLeft);
        const ImVec2 fs = font->CalcTextSizeA(place_size, FLT_MAX, 0.f, figure);
        outlined(draw, font, place_size, {ra.x + (place_w - fs.x) * 0.5f, y + (row_h - fs.y) * 0.5f},
                 rgba(light(colour) ? kBlack : kWhite), rgba(light(colour) ? kWhite : kBlack, 0.5f), 1.f * s, figure);
        // a place won (green, up) or lost (red, down), its 2 s
        const float since = float(t - moved_at[car]);
        float nx = ra.x + place_w + stripe + 10.f * s;
        if (moved_dir[car] && since < 2.f) {
            const float k = 1.f - since / 2.f, cx = nx + 7.f * s, cy = y + row_h * 0.5f, d = 6.f * s * float(moved_dir[car]);
            const ImU32 c = rgba(moved_dir[car] > 0 ? kLime : kRed, k);
            draw->AddTriangleFilled({cx - 6.f * s, cy + d * 0.6f}, {cx + 6.f * s, cy + d * 0.6f}, {cx, cy - d}, c);
            nx += 18.f * s;
        }
        // the name in its car's colour
        const ImVec2 ns = font->CalcTextSizeA(name_size, FLT_MAX, 0.f, names[car].c_str());
        outlined(draw, font, name_size, {nx, y + (row_h - ns.y) * 0.5f}, rgba(name_colour(car)), rgba(kBlack), 1.5f * s,
                 names[car].c_str());
        // the latency to the server: three bars and its ms (green to 80, amber to 150, red above)
        const int ms = car - 1 < int(room.latency.size()) ? room.latency[size_t(car - 1)] : -1;
        const uint32_t net = ms < 0 ? kMuted : ms <= 80 ? kLime : ms <= 150 ? kAmber : kRed;
        const int lit = ms < 0 ? 0 : ms <= 80 ? 3 : ms <= 150 ? 2 : 1;
        const float bx = rb.x - net_w + 4.f * s, by = y + row_h * 0.5f + 7.f * s;
        for (int k = 0; k < 3; ++k) {
            const float hgt = (5.f + 4.f * k) * s;
            draw->AddRectFilled({bx + k * 6.f * s, by - hgt}, {bx + k * 6.f * s + 4.f * s, by}, rgba(k < lit ? net : kMuted, k < lit ? 1.f : 0.3f),
                                1.f * s);
        }
        char text[24];
        if (ms < 0) std::snprintf(text, sizeof text, "--");
        else std::snprintf(text, sizeof text, TX("%d ms"), ms);
        const ImVec2 ts = font->CalcTextSizeA(small * 1.15f, FLT_MAX, 0.f, text);
        draw->AddText(font, small * 1.15f, {rb.x - 6.f * s - ts.x, y + (row_h - ts.y) * 0.5f}, rgba(net), text);
    }
}

void CarTagOverlay::update(const std::vector<rt::online::CarTag> &tags, float seconds) {
    std::array<bool, 9> drawn{};
    for (const auto &tag : tags) {
        if (tag.car < 1 || tag.car > 8) continue;
        tags_[tag.car] = tag;
        drawn[tag.car] = true;
    }
    for (int car = 1; car <= 8; ++car) {
        float &a = shown_[car];
        if (!drawn[car]) a = 0.f; // off the screen, behind the camera, too far: nowhere to put it
        else if (tags_[car].visible > 0.f) a = std::min(1.f, a + seconds * 6.f);
        else a = std::max(0.f, a - seconds * 4.f); // hidden by the scenery: fades where it is
    }
}

void CarTagOverlay::draw(const online::Status &room, Picture picture, int screen_w, int screen_h, float alpha) const {
    if (alpha <= 0.f || screen_w <= 0 || screen_h <= 0 || picture.w <= 0.f) return;
    const auto *view = ImGui::GetMainViewport();
    auto *draw = ImGui::GetForegroundDrawList();
    ImFont *font = ImGui::GetFont();
    constexpr float kLean = 0.22f; // the HUD's italic, as the list
    constexpr uint32_t kWhite = 0xffffff, kBlack = 0x000000;
    const float left = view->Pos.x + picture.x, top = view->Pos.y + picture.y;
    const float sx = picture.w / float(screen_w), sy = picture.h / float(screen_h);

    std::vector<int> cars; // far first, so a nearer tag is drawn over a farther one
    for (int car = 1; car <= 8; ++car)
        if (shown_[car] > 0.f && car != room.position) cars.push_back(car);
    std::sort(cars.begin(), cars.end(), [&](int a, int b) { return tags_[a].depth > tags_[b].depth; });

    for (int car : cars) {
        const auto &tag = tags_[car];
        const float a = alpha * shown_[car] * distance_alpha(tag.depth);
        if (a < 0.01f) continue;
        const auto rgba = [a](uint32_t rgb, float k = 1.f) {
            return IM_COL32((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff, int(255 * a * k));
        };
        const float x = left + tag.x * sx, y = top + tag.top * sy;
        if (x < left || x > left + picture.w || tag.bottom * sy < 0.f || y > top + picture.h) continue;
        const float s = std::max(0.4f, picture.h / 768.f) * distance_scale(tag.depth);
        const uint32_t colour = online_car_colour(car);

        char unnamed[64];
        std::snprintf(unnamed, sizeof unnamed, TX("Player %d"), car);
        const char *name = size_t(car) <= room.names.size() && !room.names[car - 1].empty()
                               ? room.names[car - 1].c_str() : unnamed;
        char figure[4];
        std::snprintf(figure, sizeof figure, "%d", car);
        const float name_size = 19.f * s, figure_size = 19.f * s;
        const float h = 25.f * s, tab_w = 24.f * s, pad = 8.f * s, point = 8.f * s;
        const float name_w = font->CalcTextSizeA(name_size, FLT_MAX, 0.f, name).x;
        const float bar_w = tab_w + pad + name_w + pad;
        // the pointer's tip just over the roof; the bar over it, kept inside the picture
        const float tip = std::max(y - 3.f * s, top + h + point);
        const float bottom = tip - point;
        const float bar_x = std::clamp(x - bar_w * 0.5f, left, std::max(left, left + picture.w - bar_w));

        draw->AddTriangleFilled({x - point * 0.75f, bottom - 1.f}, {x + point * 0.75f, bottom - 1.f}, {x, tip},
                                rgba(colour));
        draw->AddTriangle({x - point * 0.75f, bottom - 1.f}, {x + point * 0.75f, bottom - 1.f}, {x, tip},
                          rgba(kBlack, 0.8f), 1.5f * s);
        const int from = draw->VtxBuffer.Size;
        draw->AddRectFilledMultiColor({bar_x, bottom - h}, {bar_x + bar_w, bottom}, rgba(kBlack, 0.85f),
                                      rgba(kBlack, 0.6f), rgba(kBlack, 0.6f), rgba(kBlack, 0.85f));
        draw->AddRectFilled({bar_x, bottom - h}, {bar_x + tab_w, bottom}, rgba(colour));
        draw->AddRectFilled({bar_x, bottom - 2.f * s}, {bar_x + bar_w, bottom}, rgba(colour));
        const ImVec2 fs = font->CalcTextSizeA(figure_size, FLT_MAX, 0.f, figure);
        outlined(draw, font, figure_size, {bar_x + (tab_w - fs.x) * 0.5f, bottom - h + (h - fs.y) * 0.5f - 1.f * s},
                 rgba(light(colour) ? kBlack : kWhite), rgba(light(colour) ? kWhite : kBlack, 0.6f), 1.f * s, figure);
        const float ny = bottom - h + (h - name_size) * 0.5f - 1.f * s;
        outlined(draw, font, name_size, {bar_x + tab_w + pad, ny}, rgba(name_colour(car)), rgba(kBlack), 1.5f * s,
                 name); // in its car's colour, as in the players list
        lean(draw, from, bottom, kLean);
    }
}

} // namespace app
