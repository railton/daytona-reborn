#include "app/launcher.h"
#include "app_version.h" // generated: cmake/app_version.cmake
#include "app/i18n.h"
#include "app/custom_cars.h"
#include "app/system_info.h"
#include "app/gpu/quality_probe.h"
#include "app/neon_ui.h"
#include "app/report.h"
#include "app/upscale.h"
#include "app/rom_file.h"
#ifdef SDL_PLATFORM_IOS
#include "rom_picker.h"
#endif
#include "runtime/game_loop.h"

#include "imgui.h"
#include "imgui_internal.h" // ClearActiveID: a finger's drag lets the item under it go

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <type_traits>
#include <unordered_set>
#include <fstream>

namespace app {

#ifdef M2_TOUCH
constexpr bool kTouch = true; // a phone: options of a PC (a window, a mouse, a wheel's drivers, keys) are not shown
#else
constexpr bool kTouch = false;
#endif

namespace {

std::string mode_key(const SDL_DisplayMode &m) {
    char s[64];
    if (m.pixel_density == 1.0f) std::snprintf(s, sizeof s, "%dx%d@%.3f", m.w, m.h, double(m.refresh_rate));
    else std::snprintf(s, sizeof s, "%dx%d@%.3f*%.2f", m.w, m.h, double(m.refresh_rate), double(m.pixel_density));
    return s;
}

std::string mode_label(const SDL_DisplayMode &m) {
    char s[64];
    std::snprintf(s, sizeof s, "%d x %d, %.2f Hz%s", m.w, m.h, double(m.refresh_rate), m.pixel_density == 1.0f ? "" : " (HiDPI)");
    return s;
}

} // namespace

void apply_fullscreen_mode(SDL_Window *window, const std::string &key) {
    int w = 0, h = 0;
    float hz = 0, density = 1;
    SDL_DisplayMode mode;
    if (!key.empty() && std::sscanf(key.c_str(), "%dx%d@%f*%f", &w, &h, &hz, &density) >= 3 &&
        SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(window), w, h, hz, density > 1, &mode))
        SDL_SetWindowFullscreenMode(window, &mode);
    else
        SDL_SetWindowFullscreenMode(window, nullptr); // borderless, at the desktop's mode
}

Launcher::Launcher(Config &cfg, SDL_Window *window) : cfg_(cfg), window_(window) {
#ifdef SDL_PLATFORM_ANDROID
    // Older mobile builds saved the picker result (content://...) directly.
    // Do not reopen such a URI during startup: Android's temporary document
    // grant may be stale, and the picker/JNI path is not part of launcher
    // construction. Ask the user to browse again and import it then.
    if (RomFile::is_content_uri(cfg_.rom_path)) {
        cfg_.rom_path.clear();
        path_buf_[0] = '\0';
        cfg_.save();
        rom_message_ = TX("Choose the ROM set again with Browse.");
        return;
    }
#endif
    std::snprintf(path_buf_, sizeof path_buf_, "%s", cfg_.rom_path.c_str());
    check_rom();
}

void Launcher::check_rom() {
    checks_.clear();
    rom_ok_ = false;
#ifndef M2_MOBILE
    if (cfg_.rom_path.empty()) {
        // none chosen yet: roms/ beside the .AppImage, the project's roms/ folder,
        // where the build took it from (build-daytona/ is beside roms/), or roms/ in the working folder
        const char *base = SDL_GetBasePath();
        const std::string image = beside_appimage(); // roms/ beside the .AppImage when run as one
        for (const std::string &dir : {image.empty() ? std::string("roms/") : image + "roms/",
                                       std::string(base ? base : "") + "../roms/", std::string("roms/")})
            for (const char *ext : {".zip", ".7z"}) {
                std::error_code ec;
                const std::string candidate = dir + M2_ROMSET + ext;
                if (cfg_.rom_path.empty() && std::filesystem::exists(candidate, ec)) cfg_.rom_path = candidate;
            }
        if (!cfg_.rom_path.empty()) std::snprintf(path_buf_, sizeof path_buf_, "%s", cfg_.rom_path.c_str());
    }
#endif
    if (cfg_.rom_path.empty()) {
        char text[256];
        std::snprintf(text, sizeof text, TX("Choose the %s ROM set (.zip or .7z)."), M2_ROMSET);
        rom_message_ = text;
        return;
    }
    try {
        // Android's picker grants access to a content URI, not a raw /sdcard
        // path. Stage it through SDL's Android reader before the plain-file
        // archive code verifies it. Invalid imports never replace a good copy.
        RomFile selected(cfg_.rom_path);
        checks_ = rt::check_rom_set(selected.path());
        int good = 0;
        for (const auto &c : checks_) good += c.ok;
        const bool verified = !checks_.empty() && good == int(checks_.size());
        if (verified) {
            std::string path = selected.commit();
            // Keep ordinary paths absolute, including the saved Android copy.
            std::error_code ec;
            const auto abs = std::filesystem::absolute(path, ec);
            if (!ec && std::filesystem::exists(abs, ec)) path = abs.lexically_normal().string();
            if (cfg_.rom_path != path) {
                cfg_.rom_path = path;
                std::snprintf(path_buf_, sizeof path_buf_, "%s", path.c_str());
                cfg_.save();
            }
        }
        // Do not enable Start if committing the imported archive failed.
        rom_ok_ = verified;
        char text[256];
        if (rom_ok_) std::snprintf(text, sizeof text, TX("All %d files are verified."), good);
        else std::snprintf(text, sizeof text, TX("%d of %d files missing or wrong: this is not the %s set."),
                           int(checks_.size()) - good, int(checks_.size()), M2_ROMSET);
        rom_message_ = text;
    } catch (const std::exception &e) {
        rom_message_ = e.what();
    }
}

void SDLCALL Launcher::dialog_done(void *self, const char *const *files, int) {
    auto *l = static_cast<Launcher *>(self);
    std::lock_guard<std::mutex> g(l->dialog_mutex_);
    l->dialog_pending_ = false;
    if (files && files[0]) {
        l->dialog_result_ = files[0];
        l->error_.clear();
    } else if (!files) l->error_ = std::string(TX("ROM choice: ")) + SDL_GetError();
}

void Launcher::browse() {
    static SDL_DialogFileFilter filters[2]; // kept until the dialog answers; in the current language
    filters[0] = {TX("ROM set (zip, 7z)"), "zip;7z"};
    filters[1] = {TX("All files"), "*"};
    dialog_pending_ = true;
#ifdef SDL_PLATFORM_IOS
    ios_browse_rom(window_, dialog_done, this);
#else
    SDL_ShowOpenFileDialog(dialog_done, this, window_, filters, 2, cfg_.rom_path.empty() ? nullptr : cfg_.rom_path.c_str(), false);
#endif
}

void Launcher::start_capture(int action, CaptureKind kind, const Devices &devices) {
    capture_action_ = action;
    capture_kind_ = kind;
    joy_tracking_ = false;
    joy_rest_.clear();
    if (kind == CaptureJoy)
        for (SDL_Joystick *j : devices.joys)
            for (int i = 0; i < SDL_GetNumJoystickAxes(j); i++) joy_rest_[{SDL_GetJoystickID(j), i}] = SDL_GetJoystickAxis(j, i);
}

bool Launcher::handle_event(const SDL_Event &e) {
    if (capture_action_ < 0) return false;
    Binding &b = cfg_.controls.bind[capture_action_];
    auto done = [&] {
        capture_action_ = -1;
        joy_tracking_ = false;
        cfg_.save();
    };
    auto guid_of = [](SDL_JoystickID id) {
        char g[64] = "";
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), g, sizeof g);
        return std::string(g);
    };
    if (e.type == SDL_EVENT_KEY_DOWN) {
        if (e.key.scancode == SDL_SCANCODE_ESCAPE) {
            capture_action_ = -1; // cancel
            joy_tracking_ = false;
        } else if (capture_kind_ == CaptureKey) {
            b.key = (e.key.scancode == SDL_SCANCODE_BACKSPACE || e.key.scancode == SDL_SCANCODE_DELETE) ? SDL_SCANCODE_UNKNOWN
                                                                                                         : e.key.scancode;
            done();
        }
        return true;
    }
    if (capture_kind_ == CapturePad && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        b.pad.kind = PadInput::Button;
        b.pad.index = e.gbutton.button;
        done();
        return true;
    }
    if (capture_kind_ == CapturePad && e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs(int(e.gaxis.value)) > 20000) {
        b.pad.kind = PadInput::Axis;
        b.pad.index = e.gaxis.axis;
        b.pad.dir = e.gaxis.value > 0 ? 1 : -1;
        done();
        return true;
    }
    if (capture_kind_ == CaptureJoy && e.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN && !joy_tracking_) {
        b.joy = JoyInput{};
        b.joy.kind = JoyInput::Button;
        b.joy.guid = guid_of(e.jbutton.which);
        b.joy.index = e.jbutton.button;
        done();
        return true;
    }
    if (capture_kind_ == CaptureJoy && e.type == SDL_EVENT_JOYSTICK_HAT_MOTION && !joy_tracking_) {
        const int v = e.jhat.value;
        if (v == SDL_HAT_UP || v == SDL_HAT_DOWN || v == SDL_HAT_LEFT || v == SDL_HAT_RIGHT) {
            b.joy = JoyInput{};
            b.joy.kind = JoyInput::Hat;
            b.joy.guid = guid_of(e.jhat.which);
            b.joy.index = e.jhat.hat;
            b.joy.mask = v;
            done();
        }
        return true;
    }
    if (capture_kind_ == CaptureJoy && e.type == SDL_EVENT_JOYSTICK_AXIS_MOTION) {
        // An axis binds once it has moved well away from where it rested and
        // come back: its rest value and the furthest it went are its range.
        const auto key = std::make_pair(e.jaxis.which, int(e.jaxis.axis));
        const auto it = joy_rest_.find(key);
        const int rest = it != joy_rest_.end() ? it->second : 0, v = e.jaxis.value;
        if (!joy_tracking_) {
            if (std::abs(v - rest) > 12000) {
                joy_tracking_ = true;
                joy_id_ = e.jaxis.which, joy_axis_ = e.jaxis.axis, joy_from_ = rest, joy_extreme_ = v;
            }
        } else if (e.jaxis.which == joy_id_ && e.jaxis.axis == joy_axis_) {
            if (std::abs(v - joy_from_) > std::abs(joy_extreme_ - joy_from_)) joy_extreme_ = v;
            if (std::abs(v - joy_from_) * 10 < std::abs(joy_extreme_ - joy_from_) * 3) { // let go: back within 30%
                b.joy = JoyInput{};
                b.joy.kind = JoyInput::Axis;
                b.joy.guid = guid_of(joy_id_);
                b.joy.index = joy_axis_;
                b.joy.rest = joy_from_;
                b.joy.full = joy_extreme_;
                done();
            }
        }
        return true;
    }
    return e.type == SDL_EVENT_KEY_UP || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP || e.type == SDL_EVENT_JOYSTICK_BUTTON_UP;
}

namespace {
// The settings screen's pieces, in the Online screen's style: a label above
// a full-width field, help text wrapped under it. On a phone (kTouch) each
// piece is drawn for a finger: a switch on a row the whole of which takes the
// tap, "-  value  +" instead of a slider (a slider jumps where a finger lands,
// and a drag meant to scroll moved it), a row of buttons instead of a short
// drop-down list, the help text one line long until tapped.
#ifdef M2_TOUCH
std::unordered_set<ImGuiID> &hints_open() { static std::unordered_set<ImGuiID> open; return open; }

// A phone's help text: its first line, ending in "...", tapped to show it whole (and tapped again to fold it).
void touch_hint(const char *text) {
    const ImGuiID id = ImGui::GetID(text);
    const bool open = hints_open().count(id) != 0;
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float line = ImGui::GetTextLineHeight();
    const ImVec2 size = open ? ImGui::CalcTextSize(text, nullptr, false, w) : ImVec2(w, line);
    ImGui::PushID(int(id));
    if (ImGui::InvisibleButton("##hint", {w, std::max(size.y, line) + 4.f})) {
        if (open) hints_open().erase(id);
        else hints_open().insert(id);
    }
    ImGui::PopID();
    auto *dl = ImGui::GetWindowDrawList();
    const ImU32 col = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    if (open) {
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), at, col, text, nullptr, w);
    } else {
        // the first line (to a line break, or as much as fits), then "..."
        const char *end = std::strchr(text, '\n');
        if (!end) end = text + std::strlen(text);
        const float more_w = ImGui::CalcTextSize(" ...").x;
        const bool whole = !*end && ImGui::CalcTextSize(text, end).x <= w;
        if (whole) {
            dl->AddText(at, col, text, end);
        } else {
            const char *cut = ImGui::GetFont()->CalcWordWrapPosition(ImGui::GetFontSize(), text, end, w - more_w);
            if (cut <= text) cut = end;
            while (cut > text && cut[-1] == ' ') --cut;
            dl->AddText(at, col, text, cut);
            const float tw = ImGui::CalcTextSize(text, cut).x;
            dl->AddText({at.x + tw, at.y}, ImGui::GetColorU32(ImGuiCol_CheckMark), " ...");
        }
    }
}
#endif

void hint(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
#ifdef M2_TOUCH
    char text[2048];
    std::vsnprintf(text, sizeof text, fmt, args);
    touch_hint(text);
#else
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrappedV(fmt, args);
    ImGui::PopStyleColor();
#endif
    va_end(args);
}

// The last item's longer explanation: a tooltip under the mouse; on a phone (no mouse over an item) its help line.
void tip(const char *text) {
#ifdef M2_TOUCH
    touch_hint(text);
#else
    ImGui::SetItemTooltip("%s", text);
#endif
}

// A checkbox; on a phone a switch at the right of a row the whole of which takes the tap.
bool check(const char *label, bool *value) {
#ifdef M2_TOUCH
    const float h = ImGui::GetFrameHeight(), w = ImGui::GetContentRegionAvail().x;
    const float knob_r = h * 0.36f, track_w = h * 1.75f, gap = ImGui::GetStyle().ItemSpacing.x;
    const char *shown_end = ImGui::FindRenderedTextEnd(label);
    const ImVec2 text = ImGui::CalcTextSize(label, shown_end, false, w - track_w - gap);
    const float row_h = std::max(h, text.y + ImGui::GetStyle().FramePadding.y);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(label, {w, row_h});
    if (pressed) *value = !*value;
    auto *dl = ImGui::GetWindowDrawList();
    const bool down = ImGui::IsItemActive() && ImGui::IsItemHovered();
    if (down) dl->AddRectFilled(at, {at.x + w, at.y + row_h}, ImGui::GetColorU32(ImGuiCol_FrameBgHovered), 6.f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), {at.x, at.y + (row_h - text.y) * 0.5f}, ImGui::GetColorU32(ImGuiCol_Text),
                label, shown_end, w - track_w - gap);
    const ImVec2 t0 = {at.x + w - track_w, at.y + (row_h - knob_r * 2.6f) * 0.5f}, t1 = {at.x + w, t0.y + knob_r * 2.6f};
    dl->AddRectFilled(t0, t1, ImGui::GetColorU32(*value ? ImGuiCol_Button : ImGuiCol_FrameBg), knob_r * 1.3f);
    dl->AddRect(t0, t1, ImGui::GetColorU32(ImGuiCol_Border), knob_r * 1.3f);
    const float kx = *value ? t1.x - knob_r * 1.3f : t0.x + knob_r * 1.3f;
    dl->AddCircleFilled({kx, (t0.y + t1.y) * 0.5f}, knob_r, ImGui::GetColorU32(*value ? ImGuiCol_Text : ImGuiCol_TextDisabled));
    return pressed;
#else
    return ImGui::Checkbox(label, value);
#endif
}

#ifdef M2_TOUCH
// A row of buttons, the chosen one lit: as many side by side as their longest label lets fit, else on more rows.
bool touch_choice(const char *id, int *value, const char *const items[], int count) {
    const ImGuiStyle &st = ImGui::GetStyle();
    const float w = ImGui::GetContentRegionAvail().x;
    float widest = 0;
    for (int i = 0; i < count; ++i) widest = std::max(widest, ImGui::CalcTextSize(items[i], nullptr, true).x);
    const int per_row = std::clamp(int((w + st.ItemSpacing.x) / (widest + 2 * st.FramePadding.x + st.ItemSpacing.x)), 1, count);
    const int rows = (count + per_row - 1) / per_row, cols = (count + rows - 1) / rows; // rows evened out
    const float bw = (w - (cols - 1) * st.ItemSpacing.x) / cols;
    bool changed = false;
    ImGui::PushID(id);
    for (int i = 0; i < count; ++i) {
        if (i % cols) ImGui::SameLine();
        const bool lit = i == *value;
        if (!lit) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        ImGui::PushID(i);
        if (ImGui::Button(items[i], {bw, 0}) && !lit) *value = i, changed = true;
        ImGui::PopID();
        if (!lit) ImGui::PopStyleColor();
    }
    ImGui::PopID();
    return changed;
}

// "-  value  +": large buttons, held to repeat, each step to the next multiple of the step.
template <class T> bool touch_stepper(const char *id, T *value, T lo, T hi, T step, const char *text) {
    const ImGuiStyle &st = ImGui::GetStyle();
    const float w = ImGui::GetContentRegionAvail().x, bw = ImGui::GetFrameHeight() * 1.6f;
    bool changed = false;
    ImGui::PushID(id);
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    const auto snap = [&](double units) { return T(units * double(step)); };
    if (ImGui::Button("-", {bw, 0}) && *value > lo) {
        const double units = std::ceil(double(*value) / double(step) - 1e-6) - 1;
        *value = std::max(lo, snap(units));
        changed = true;
    }
    ImGui::SameLine();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float mid_w = w - 2 * (bw + st.ItemSpacing.x);
    ImGui::Dummy({mid_w, ImGui::GetFrameHeight()});
    auto *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(at, {at.x + mid_w, at.y + ImGui::GetFrameHeight()}, ImGui::GetColorU32(ImGuiCol_FrameBg), st.FrameRounding);
    const float frac = hi > lo ? float(double(*value - lo) / double(hi - lo)) : 0.f; // the value's place, a bar under it
    dl->AddRectFilled({at.x, at.y + ImGui::GetFrameHeight() - 4.f}, {at.x + mid_w * frac, at.y + ImGui::GetFrameHeight()},
                      ImGui::GetColorU32(ImGuiCol_SliderGrab), 2.f);
    const ImVec2 ts = ImGui::CalcTextSize(text);
    dl->AddText({at.x + (mid_w - ts.x) * 0.5f, at.y + (ImGui::GetFrameHeight() - ts.y) * 0.5f}, ImGui::GetColorU32(ImGuiCol_Text), text);
    ImGui::SameLine();
    if (ImGui::Button("+", {bw, 0}) && *value < hi) {
        const double units = std::floor(double(*value) / double(step) + 1e-6) + 1;
        *value = std::min(hi, snap(units));
        changed = true;
    }
    ImGui::PopItemFlag();
    ImGui::PopID();
    return changed;
}

// A step that reads well: about a twentieth of the range, rounded to 1, 2 or 5 times a power of ten.
template <class T> T nice_step(T lo, T hi) {
    const double raw = double(hi - lo) / 20.0, p = std::pow(10.0, std::floor(std::log10(raw > 0 ? raw : 1)));
    const double m = raw / p, step = (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * p;
    return std::is_integral_v<T> ? T(std::max(1.0, std::round(step))) : T(step);
}
#endif

bool combo(const char *label, const char *id, int *value, const char *const items[], int count) {
    ImGui::TextUnformatted(label);
#ifdef M2_TOUCH
    return touch_choice(id, value, items, count);
#else
    ImGui::SetNextItemWidth(-FLT_MIN);
    return ImGui::Combo(id, value, items, count);
#endif
}

bool slider(const char *label, const char *id, int *value, int lo, int hi, const char *format) {
    ImGui::TextUnformatted(label);
#ifdef M2_TOUCH
    char text[96];
    std::snprintf(text, sizeof text, format, *value);
    return touch_stepper(id, value, lo, hi, nice_step(lo, hi), text);
#else
    ImGui::SetNextItemWidth(-FLT_MIN);
    return ImGui::SliderInt(id, value, lo, hi, format, ImGuiSliderFlags_AlwaysClamp);
#endif
}

// A 0..max fraction (the dead zones): a slider, on a phone steps of 0.02.
bool slider_float(const char *id, float *value, float lo, float hi, const char *format) {
#ifdef M2_TOUCH
    char text[32];
    std::snprintf(text, sizeof text, format, *value);
    return touch_stepper(id, value, lo, hi, 0.02f, text);
#else
    ImGui::SetNextItemWidth(-FLT_MIN);
    return ImGui::SliderFloat(id, value, lo, hi, format);
#endif
}

// The current window scrolled by a finger (app/touch_scroll.h; a phone's settings, its quality window). Dear ImGui
// makes a press on a window, even on its empty space, the window's active item, so a drag cannot wait for no item to
// be active: the drag is judged here, and the item under the finger (a switch, a button) is let go when it turns
// into one.
void touch_scroll_window(TouchScroll &s) {
    const ImGuiIO &io = ImGui::GetIO();
    const bool over = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    const float d = s.update(io.MouseDown[0], io.MousePos.y, io.DeltaTime, over, io.WantTextInput);
    if (s.began_drag()) ImGui::ClearActiveID();
    if (d != 0) {
        const float want = ImGui::GetScrollY() + d, y = std::clamp(want, 0.f, ImGui::GetScrollMaxY());
        if (y != want) s.stop(); // an end reached: the flick stops there
        ImGui::SetScrollY(y);
    }
}

// Two blocks side by side on a wide window, one under the other otherwise.
template <class Left, class Right> void columns(const char *id, bool wide, Left left, Right right) {
    if (wide && ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableNextColumn();
        left();
        ImGui::TableNextColumn();
        right();
        ImGui::EndTable();
    } else {
        left();
        ImGui::Spacing();
        right();
    }
}
} // namespace

void Launcher::take_dialog_result() {
    std::lock_guard<std::mutex> g(dialog_mutex_);
    if (!dialog_result_.empty()) {
        cfg_.rom_path = dialog_result_;
        dialog_result_.clear();
        std::snprintf(path_buf_, sizeof path_buf_, "%s", cfg_.rom_path.c_str());
        cfg_.save();
        check_rom();
    }
}

// The interface language, each in its own script (app/i18n.h); only those with a translation.
bool Launcher::language_combo(float width) {
    const auto &langs = i18n::languages();
    size_t sel = 0;
    for (size_t i = 0; i < langs.size(); ++i)
        if (i18n::current() == langs[i].code) sel = i;
    bool changed = false;
#ifdef M2_TOUCH
    // a phone: the languages as buttons side by side (a drop-down's rows are small for a finger)
    (void)width;
    std::vector<const char *> names;
    std::vector<size_t> index;
    int pick = 0;
    for (size_t i = 0; i < langs.size(); ++i)
        if (i18n::available(langs[i].code)) {
            if (i == sel) pick = int(names.size());
            names.push_back(langs[i].name), index.push_back(i);
        }
    ImGui::TextUnformatted(TX("Language"));
    if (touch_choice("##language", &pick, names.data(), int(names.size()))) {
        cfg_.language = langs[index[size_t(pick)]].code;
        cfg_.save();
        i18n::set(cfg_.language);
        check_rom(); // its message, in the new language
        changed = true;
    }
    return changed;
#endif
    ImGui::TextDisabled("%s", TX("Language"));
    ImGui::SetNextItemWidth(width);
    if (ImGui::BeginCombo("##language", langs[sel].name)) {
        for (size_t i = 0; i < langs.size(); ++i)
            if (i18n::available(langs[i].code) && ImGui::Selectable(langs[i].name, i == sel) && i != sel) {
                cfg_.language = langs[i].code;
                cfg_.save();
                i18n::set(cfg_.language);
                check_rom(); // its message, in the new language
                changed = true;
            }
        ImGui::EndCombo();
    }
    return changed;
}

// diagnostic: M2_CAPTURE_ROM_GATE=1 shows the ROM set screen (with a sample refusal) in a --capture-home image
bool Launcher::capture_gate() {
    static const bool on = [] {
        const char *v = std::getenv("M2_CAPTURE_ROM_GATE");
        return v && *v == '1';
    }();
    return on;
}

// The PC home's first screen until a ROM set is verified: choose it (the file
// window, or its path typed), its files checked as it is chosen.
Launcher::QualityChoice Launcher::draw_quality(const QualityProbe &probe, float shown, bool game_running, int recommended_level) {
    using Stage = QualityProbe::Stage;
    QualityChoice choice = QualityChoice::None;
    const auto *view = ImGui::GetMainViewport();
#ifdef M2_TOUCH
    const float scale = ImGui::GetStyle().FontSizeBase / 19.f; // the phone's interface size (main.cpp)
    const float width = std::min(view->Size.x - 32.f, 900.f * scale);
    constexpr bool phone = true;
#else
    const float scale = std::max(0.7f, std::min(view->Size.y / 900.f, view->Size.x / 980.f));
    const float width = std::min(view->Size.x - 32.f, 800.f * scale);
    constexpr bool phone = false;
#endif
    if (!ImGui::IsPopupOpen("##quality")) ImGui::OpenPopup("##quality");
    ImGui::SetNextWindowSizeConstraints({width, 0}, {width, view->Size.y - 32.f});
    ImGui::SetNextWindowPos({view->Pos.x + view->Size.x * 0.5f, view->Pos.y + view->Size.y * 0.5f}, ImGuiCond_Always,
                            {0.5f, 0.5f});
    ImGui::PushFont(nullptr, 19.f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {24.f * scale, 18.f * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {10.f * scale, 7.f * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {12.f * scale, 7.f * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f * scale);
    if (ImGui::BeginPopupModal("##quality", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        const float full = ImGui::GetContentRegionAvail().x, button_h = 44.f * scale;
        ImGui::PushFont(nullptr, 30.f * scale);
        ImGui::TextUnformatted(TX("Image quality"));
        ImGui::PopFont();
        // what the levels are measured for: the screen (never drawn past it), the graphics card, the processor
        {
            char about[400];
            int sw = 0, sh = 0, hz = 0;
            if (const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()))
                sw = int(std::lround(mode->w * mode->pixel_density)), sh = int(std::lround(mode->h * mode->pixel_density)),
                hz = int(std::lround(mode->refresh_rate));
            const std::string cpu = processor_name();
            std::snprintf(about, sizeof about, TX("Screen %d x %d at %d Hz  ·  %s  ·  %s, %d threads"), sw, sh, hz,
                          probe.gpu_name().empty() ? TX("Graphics card") : probe.gpu_name().c_str(),
                          cpu.empty() ? TX("Processor") : cpu.c_str(), SDL_GetNumLogicalCPUCores());
            ImGui::TextDisabled("%s", about);
            ImGui::PushTextWrapPos(0);
            ImGui::TextDisabled("%s", phone ? TX("The graphics card is measured here; in a race, if the frames slow down, the level "
                                                 "is lowered by itself.")
                                            : TX("The graphics card is measured here, at the screen's resolution; the processor in the first race, "
                                                 "which says what to lower if it was slow."));
            ImGui::PopTextWrapPos();
        }
        ImGui::Spacing();
        ImGui::PushTextWrapPos(0);
        const char *levels[] = {TX("Original"), TX("Medium"), TX("High"), TX("Maximum")};
        if (probe.stage() == Stage::Failed) {
            ImGui::TextUnformatted(TX("The graphics card could not be measured. Your settings stay as they are."));
            ImGui::TextDisabled("%s", probe.error().c_str());
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            if (ImGui::Button(TX("OK"), {full, button_h})) choice = QualityChoice::Keep;
        } else if (probe.running() || shown < 1.f) {
            quality_pick_ = -1;
            ImGui::TextUnformatted(TX("Measuring what your graphics card can draw, to recommend the best image for it."));
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            ImGui::ProgressBar(shown, {full, 0}, "");
            // the levels are measured in this order; the bar is paced to be read
            ImGui::TextDisabled("%s", shown < 0.1f ? TX("Preparing the test...")
                                    : shown < 0.4f ? TX("Testing the maximum quality...")
                                    : shown < 0.7f ? TX("Testing the high quality...")
                                                   : TX("Testing the medium quality..."));
        } else {
            const QualityLevel recommended = recommended_level >= 0 ? QualityLevel(recommended_level) : probe.level();
            if (quality_pick_ < 0) quality_pick_ = int(recommended);
            char line[256];
            std::snprintf(line, sizeof line, TX("Recommended: %s"), levels[int(recommended)]);
            ImGui::PushFont(nullptr, 25.f * scale);
            ImGui::TextColored({0.48f, 0.98f, 0.79f, 1}, "%s", line);
            ImGui::PopFont();
            ImGui::TextUnformatted(TX("Pick a level, or keep your settings. Settings > Advanced > Enhancements change each option later."));
            ImGui::PopTextWrapPos();
            const auto buttons = [&] {
                ImGui::Spacing();
                const float half = (full - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
                if (ImGui::Button(TX("Apply"), {half, button_h})) choice = QualityChoice::Apply;
                ImGui::SameLine();
                if (ImGui::Button(TX("Keep my settings"), {half, button_h})) choice = QualityChoice::Keep;
            };
            if (phone) buttons(); // a phone: in sight at once, above the levels (the window scrolls below)
            ImGui::Spacing();
            const QualityTimes &t = probe.times();
            const char *what[4] = {
                TX("The game's original image, without the enhancements."),
                TX("Twice the arcade's resolution, antialiasing 2x, anisotropic filtering 4x, smooth car shading and paint reflections."),
                TX("Up to 4 times the arcade's resolution (never past the screen's), antialiasing 4x, anisotropic filtering 16x, every car option and smooth menus."),
                TX("The screen's own resolution, antialiasing 4x, anisotropic filtering 16x, every car option, smooth menus, 3D scenery and always-detailed opponents.")};
            const char *what_phone[] = {
                TX("The game's original image, without the enhancements."),
                TX("Antialiasing 2x, anisotropic filtering 4x, smooth car shading and paint reflections."),
                TX("Antialiasing 4x, anisotropic filtering 16x, every car option, the bloom, the race sky across the screen and smooth menus."),
                TX("As High, at twice the arcade's resolution.")};
            if (phone) std::copy(std::begin(what_phone), std::end(what_phone), std::begin(what));
            // a phone's levels are judged on the 2x stand-in alone (app/quality.h: pick_quality_phone)
            const double ms[] = {-1, t.medium, phone ? t.medium : t.high, phone ? t.medium : t.maximum};
            const double budget[] = {0, phone ? kPhoneMediumMs : kQualityBudgetMs, phone ? kPhoneHighMs : kQualityBudgetMs,
                                     phone ? kPhoneMaximumMs : kQualityBudgetMs};
            const Stage stages[] = {Stage::Idle, Stage::Medium, phone ? Stage::Medium : Stage::High, phone ? Stage::Medium : Stage::Maximum};
            for (int k = 3; k >= 0; --k) {
                std::snprintf(line, sizeof line, "%s%s", levels[k], k == int(recommended) ? TX(" (recommended)") : "");
                if (ImGui::RadioButton(line, quality_pick_ == k)) quality_pick_ = k;
                if (ms[k] >= 0 && (!phone || k == 1)) { // a phone: its one measurement (the 2x test), once
                    const auto size = probe.size_of(stages[k]);
                    std::snprintf(line, sizeof line, TX("Measured: %.1f ms a frame at %d x %d"), ms[k], size.w, size.h);
                    ImGui::SameLine();
                    ImGui::TextColored(ms[k] <= budget[k] ? ImVec4(0.48f, 0.98f, 0.79f, 1) : ImVec4(1, 0.74f, 0.45f, 1),
                                       "%s", line);
                }
                ImGui::Indent(32.f * scale);
                ImGui::PushTextWrapPos(0);
                ImGui::TextDisabled("%s", what[k]);
                ImGui::PopTextWrapPos();
                ImGui::Unindent(32.f * scale);
            }
            ImGui::PushTextWrapPos(0);
            if (phone)
                std::snprintf(line, sizeof line, TX("A level is recommended when the test takes under %.1f ms (Maximum), %.0f ms (High) or %.0f ms (Medium)."),
                              kPhoneMaximumMs, kPhoneHighMs, kPhoneMediumMs);
            else
                std::snprintf(line, sizeof line, TX("A level is recommended when it takes under %.0f ms. Bloom and the CRT filter are not changed."),
                              kQualityBudgetMs);
            ImGui::TextDisabled("%s", line);
            if (game_running) ImGui::TextDisabled("%s", TX("Antialiasing applies the next time the game starts."));
            ImGui::PopTextWrapPos();
            if (!phone) buttons();
        }
        if (choice != QualityChoice::None) ImGui::CloseCurrentPopup();
#ifdef M2_TOUCH
        // a phone: the window taller than the screen scrolls with a finger's drag (Apply and Keep at its foot)
        touch_scroll_window(quality_scroll_);
#endif
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(4);
    ImGui::PopFont();
    return choice;
}

Launcher::Result Launcher::draw_rom_gate() {
    take_dialog_result();
    if (capture_gate() && !gate_open_) {
        gate_open_ = true;
        rom_ok_ = false;
        rom_message_ = "2 files of 30 are missing or wrong (a sample, for the capture)."; // diagnostic only
    }
    Result result = Stay;
    const auto *view = ImGui::GetMainViewport();
    const float scale = std::max(0.7f, std::min(view->Size.y / 900.f, view->Size.x / 980.f));
    const float width = std::min(view->Size.x - 32.f, 760.f * scale);
    ImGui::SetNextWindowSizeConstraints({width, 0}, {width, view->Size.y - 32.f});
    ImGui::SetNextWindowPos({view->Pos.x + view->Size.x * 0.5f, view->Pos.y + view->Size.y * 0.5f}, ImGuiCond_Always,
                            {0.5f, 0.5f});
    ImGui::PushFont(nullptr, 21.f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {24.f * scale, 20.f * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {12.f * scale, 10.f * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {12.f * scale, 10.f * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f * scale);
    ImGui::Begin("##rom_gate", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    const ImVec4 good(0.48f, 0.98f, 0.79f, 1), warn(1, 0.74f, 0.45f, 1);
    const float full = ImGui::GetContentRegionAvail().x, button_h = 52.f * scale;
    {
        const float lang_w = 200.f * scale;
        ImGui::BeginGroup();
        ImGui::PushFont(nullptr, 30.f * scale);
        ImGui::TextUnformatted(TX("Your ROM set"));
        ImGui::PopFont();
        ImGui::TextDisabled("v%s", DAYTONA_APP_VERSION);
        ImGui::EndGroup();
        ImGui::SameLine(full - lang_w + ImGui::GetStyle().WindowPadding.x);
        ImGui::BeginGroup();
        language_combo(lang_w);
        ImGui::EndGroup();
    }
    ImGui::Spacing();
    ImGui::PushTextWrapPos(0);
    char what[256];
    std::snprintf(what, sizeof what,
                  TX("The game is rebuilt from your own Daytona USA ROM set: MAME's %s set, a .zip or .7z. "
                     "Choose it to start; nothing is sent anywhere."),
                  M2_ROMSET);
    ImGui::TextUnformatted(what);
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    if (ImGui::Button(dialog_pending_ ? TX("Choosing...") : TX("Choose the ROM set..."), {full, button_h}) &&
        !dialog_pending_)
        browse();
    ImGui::TextDisabled("%s", TX("Or type its full path and press Enter:"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##rom_gate_path", path_buf_, sizeof path_buf_, ImGuiInputTextFlags_EnterReturnsTrue)) {
        cfg_.rom_path = path_buf_;
        cfg_.save();
        check_rom();
    }
    if (!rom_message_.empty()) {
        ImGui::PushTextWrapPos(0);
        ImGui::TextColored(rom_ok_ ? good : warn, "%s", rom_message_.c_str());
        ImGui::PopTextWrapPos();
    }
    // refused: only the files that are missing or wrong
    const bool any_bad = std::any_of(checks_.begin(), checks_.end(), [](const auto &c) { return !c.ok; });
    if (!rom_ok_ && any_bad && ImGui::BeginTable("##gate_files", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        for (const auto &c : checks_) {
            if (c.ok) continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(c.file.c_str());
            ImGui::TableNextColumn();
            ImGui::TextColored(warn, "%s", c.problem.c_str());
        }
        ImGui::EndTable();
    }
    if (gate_open_) { // opened from Settings: the verified set stays if nothing else is chosen
        ImGui::Spacing();
        ImGui::BeginDisabled(!rom_ok_);
        if (ImGui::Button(TX("Done"), {full, button_h * 0.85f})) {
            gate_open_ = false;
            result = Back;
        }
        ImGui::EndDisabled();
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
    ImGui::PopFont();
    return result;
}

// The Cars tab's pictures are textures on the interface's GPU device.
Launcher::~Launcher() {
#ifndef M2_MOBILE
    if (gpu_dev_)
        for (auto &[path, p] : previews_)
            if (p.tex) SDL_ReleaseGPUTexture(gpu_dev_, p.tex);
#endif
}

#ifndef M2_MOBILE
// Settings > AI textures (app/hires_maker.h, docs/HIRES-TEXTURES.md): what
// this computer has, making the pack with its progress, and using it.
// A car's picture (preview.png in its folder) as a texture, made again when
// the file changes; none (tex null) when the file is missing or unreadable.
const Launcher::Preview &Launcher::preview(const std::string &png) {
    Preview &p = previews_[png];
    std::error_code ec;
    const auto path = std::filesystem::u8path(png);
    const long long stamp = std::filesystem::exists(path, ec)
                                ? (long long)std::filesystem::last_write_time(path, ec).time_since_epoch().count()
                                : 0;
    if (stamp == p.stamp || !gpu_dev_) return p;
    p.stamp = stamp;
    if (p.tex) SDL_ReleaseGPUTexture(gpu_dev_, p.tex), p.tex = nullptr;
    if (!stamp) return p;
    SDL_Surface *loaded = SDL_LoadPNG(png.c_str());
    SDL_Surface *rgba = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ABGR8888) : nullptr;
    if (loaded) SDL_DestroySurface(loaded);
    if (!rgba) return p;
    // at most 1024 wide: a card is a few hundred pixels
    if (rgba->w > 1024) {
        SDL_Surface *small = SDL_ScaleSurface(rgba, 1024, std::max(1, rgba->h * 1024 / rgba->w), SDL_SCALEMODE_LINEAR);
        if (small) SDL_DestroySurface(rgba), rgba = small;
    }
    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = uint32_t(rgba->w), ti.height = uint32_t(rgba->h);
    ti.layer_count_or_depth = ti.num_levels = 1;
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(gpu_dev_, &ti);
    SDL_GPUTransferBufferCreateInfo bi{};
    bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    bi.size = uint32_t(rgba->w) * uint32_t(rgba->h) * 4;
    SDL_GPUTransferBuffer *tb = tex ? SDL_CreateGPUTransferBuffer(gpu_dev_, &bi) : nullptr;
    if (tb) {
        auto *dst = static_cast<uint8_t *>(SDL_MapGPUTransferBuffer(gpu_dev_, tb, false));
        if (dst) {
            for (int y = 0; y < rgba->h; ++y)
                std::memcpy(dst + size_t(y) * rgba->w * 4, static_cast<const uint8_t *>(rgba->pixels) + size_t(y) * rgba->pitch,
                            size_t(rgba->w) * 4);
            SDL_UnmapGPUTransferBuffer(gpu_dev_, tb);
            SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(gpu_dev_);
            SDL_GPUCopyPass *copy = cmd ? SDL_BeginGPUCopyPass(cmd) : nullptr;
            if (copy) {
                SDL_GPUTextureTransferInfo src{};
                src.transfer_buffer = tb;
                SDL_GPUTextureRegion region{};
                region.texture = tex, region.w = ti.width, region.h = ti.height, region.d = 1;
                SDL_UploadToGPUTexture(copy, &src, &region, false);
                SDL_EndGPUCopyPass(copy);
            }
            if (cmd) SDL_SubmitGPUCommandBuffer(cmd);
            if (copy) p.tex = tex, p.w = rgba->w, p.h = rgba->h, tex = nullptr;
        }
        SDL_ReleaseGPUTransferBuffer(gpu_dev_, tb);
    }
    if (tex) SDL_ReleaseGPUTexture(gpu_dev_, tex);
    SDL_DestroySurface(rgba);
    return p;
}

namespace {
// the project's cars/ folder, listed again now and then, and at once after an
// import (Settings > Cars)
const CustomCarList &custom_cars_now(bool refresh = false) {
    static CustomCarList list;
    static double listed = -1;
    if (refresh || listed < 0 || ImGui::GetTime() - listed > 2.0) listed = ImGui::GetTime(), list = list_cars(cars_dir());
    return list;
}

std::string shown_path(const std::string &dir) {
    std::error_code ec;
    const auto abs = std::filesystem::absolute(std::filesystem::u8path(dir), ec).lexically_normal().u8string();
    return ec ? dir : std::string(abs.begin(), abs.end());
}
} // namespace

void SDLCALL Launcher::car_dialog_done(void *self, const char *const *files, int) {
    auto *l = static_cast<Launcher *>(self);
    std::lock_guard<std::mutex> g(l->car_dialog_mutex_);
    l->car_dialog_pending_ = false;
    if (!files) l->car_dialog_error_ = SDL_GetError();
    else
        for (int i = 0; files[i]; i++) l->car_dialog_result_.push_back(files[i]);
}

void Launcher::browse_car_zips() {
    static SDL_DialogFileFilter filters[2]; // kept until the dialog answers; in the current language
    filters[0] = {TX("Cars (zip)"), "zip"};
    filters[1] = {TX("All files"), "*"};
    car_dialog_pending_ = true;
    SDL_ShowOpenFileDialog(car_dialog_done, this, window_, filters, 2, nullptr, true); // several zips at once
}

void Launcher::import_cars(const std::vector<std::string> &zips) {
    car_report_.clear();
    car_existing_.clear();
    std::string error;
    const std::string dir = ensure_cars_dir(error);
    if (dir.empty()) {
        char text[1400];
        std::snprintf(text, sizeof text, TX("The cars folder cannot be made in %s: %s"), shown_path(cars_dir_to_create()).c_str(),
                      error.c_str());
        car_report_.push_back({true, text});
        return;
    }
    const CarImportResult r = import_car_zips(zips, dir);
    show_car_import(r);
    if (r.imported.empty() && r.existing.empty() && r.left_out.empty() && r.refused.empty())
        car_report_.push_back({true, TX("No car was found in the zip.")});
}

void Launcher::show_car_import(const CarImportResult &r) {
    auto names = [](const std::vector<std::string> &v) {
        std::string s;
        for (const std::string &n : v) s += (s.empty() ? "" : ", ") + n;
        return s;
    };
    char text[1400];
    if (!r.imported.empty()) {
        std::snprintf(text, sizeof text, TX("Imported: %s"), names(r.imported).c_str());
        car_report_.push_back({false, text});
    }
    if (!r.replaced.empty()) {
        std::snprintf(text, sizeof text, TX("Replaced: %s"), names(r.replaced).c_str());
        car_report_.push_back({false, text});
    }
    for (const CarImportProblem &p : r.left_out) {
        std::snprintf(text, sizeof text, TX("Left out, %s: %s"), p.what.c_str(), TX(p.why.c_str()));
        car_report_.push_back({true, text});
    }
    for (const CarImportProblem &p : r.refused) {
        std::snprintf(text, sizeof text, TX("Not imported, %s: %s"), p.what.c_str(), TX(p.why.c_str()));
        car_report_.push_back({true, text});
    }
    if (r.ignored_files) {
        std::snprintf(text, sizeof text, TX("Other files in the zip, not a car's, were left out: %d."), r.ignored_files);
        car_report_.push_back({false, text});
    }
    car_existing_.insert(car_existing_.end(), r.existing.begin(), r.existing.end());
    custom_cars_now(true); // the cards at once
}

void Launcher::draw_cars_tab(float scale) {
    {   // the file window's choice, from its thread
        std::vector<std::string> picked;
        std::string error;
        {
            std::lock_guard<std::mutex> g(car_dialog_mutex_);
            picked.swap(car_dialog_result_);
            error.swap(car_dialog_error_);
        }
        // diagnostic: M2_CAPTURE_CAR_IMPORT=a.zip;b.zip imports once, for a --capture-home image
        static bool capture_import = [&] {
            const char *v = std::getenv("M2_CAPTURE_CAR_IMPORT");
            for (std::string rest = v ? v : ""; !rest.empty();) {
                const size_t at = rest.find(';');
                if (at) picked.push_back(rest.substr(0, at));
                rest = at == std::string::npos ? std::string() : rest.substr(at + 1);
            }
            return true;
        }();
        (void)capture_import;
        if (!error.empty()) car_report_ = {{true, std::string(TX("Car import: ")) + error}};
        if (!picked.empty()) import_cars(picked);
    }
    const CustomCarList &list = custom_cars_now();
    const std::string root = cars_dir();
    const bool hardware = cfg_.renderer == "hardware";
    const ImVec4 warn(1.0f, 0.75f, 0.3f, 1.0f);
    ImGui::TextWrapped("%s", TX("Pick the car you drive. It changes at once, also during a race; only its look changes "
                                "(the game's handling stays). Other players online who have the same car installed see "
                                "it; the others see the game's car."));
    if (check(TX("Online: the other players' custom cars"), &cfg_.others_cars)) cfg_.save();
    hint(TX("Each other player's car as they chose it, when the same car is installed here; else the game's car."));
    if (!hardware) ImGui::TextColored(warn, "%s", TX("These need the Hardware renderer (Advanced, Display)."));
    if (const char *env = std::getenv("M2_PLAYER_BODY"); env && *env)
        ImGui::TextColored(warn, "%s", TX("M2_PLAYER_BODY is set: it chooses the car instead."));
    // ---- Import: cars from one or more .zip files (app/car_import.h)
    ImGui::Spacing();
    if (ImGui::Button(car_dialog_pending_ ? TX("Choosing...") : TX("Import cars from a .zip...")) && !car_dialog_pending_)
        browse_car_zips();
    for (const auto &[problem, text] : car_report_) {
        if (problem) ImGui::PushStyleColor(ImGuiCol_Text, warn);
        ImGui::TextWrapped("%s", text.c_str());
        if (problem) ImGui::PopStyleColor();
    }
    if (!car_existing_.empty()) {
        // an installed car is replaced only on the player's word
        int replace = -1, skip = -1; // one car, or car_existing_.size() for all of them
        for (size_t i = 0; i < car_existing_.size(); i++) {
            ImGui::PushID(int(i));
            char text[400];
            std::snprintf(text, sizeof text, TX("Car %s already exists. Import it again?"), car_existing_[i].folder.c_str());
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(warn, "%s", text);
            ImGui::SameLine();
            if (ImGui::Button(TX("Replace"))) replace = int(i);
            ImGui::SameLine();
            if (ImGui::Button(TX("Skip"))) skip = int(i);
            ImGui::PopID();
        }
        if (car_existing_.size() > 1) {
            if (ImGui::Button(TX("Replace all"))) replace = int(car_existing_.size());
            ImGui::SameLine();
            if (ImGui::Button(TX("Skip all"))) skip = int(car_existing_.size());
        }
        if (replace >= 0) {
            const bool all = replace == int(car_existing_.size());
            const std::vector<ExistingCar> chosen =
                all ? car_existing_ : std::vector<ExistingCar>{car_existing_[size_t(replace)]};
            if (all) car_existing_.clear();
            else car_existing_.erase(car_existing_.begin() + replace);
            std::string error;
            if (const std::string dir = ensure_cars_dir(error); !dir.empty()) show_car_import(replace_cars(chosen, dir));
        } else if (skip >= 0) {
            if (skip == int(car_existing_.size())) car_existing_.clear();
            else car_existing_.erase(car_existing_.begin() + skip);
        }
    }
    ImGui::Spacing();
    const float card_w = 300.f * scale, pic_h = card_w * 9.f / 16.f, pad = 8.f * scale;
    const float avail = ImGui::GetContentRegionAvail().x;
    const int per_row = std::max(1, int((avail + pad) / (card_w + pad)));
    int n = 0;
    auto card = [&](const std::string &folder, const std::string &name, const std::string &credit) {
        if (n % per_row) ImGui::SameLine(0, pad);
        ++n;
        const bool chosen = cfg_.player_car == folder;
        ImGui::PushID(folder.empty() ? "##game" : folder.c_str());
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float card_h = pic_h + ImGui::GetTextLineHeightWithSpacing() * 2.6f + pad * 2;
        if (ImGui::InvisibleButton("card", ImVec2(card_w, card_h)) && !chosen) cfg_.player_car = folder, cfg_.save();
        const bool hovered = ImGui::IsItemHovered();
        ImDrawList *dl = ImGui::GetWindowDrawList();
        const ImU32 edge = chosen ? IM_COL32(255, 196, 40, 255) : hovered ? IM_COL32(200, 200, 210, 255) : IM_COL32(90, 90, 100, 255);
        dl->AddRectFilled(at, ImVec2(at.x + card_w, at.y + card_h), IM_COL32(24, 24, 30, 230), 6.f * scale);
        const ImVec2 p0(at.x + pad, at.y + pad), p1(at.x + card_w - pad, at.y + pad + pic_h - pad);
        // the game's car: cars/game-car.png when the player made one (it is the
        // game's own art, so it never ships: rule 6), else a plain card
        const Preview &pv = preview(root + (folder.empty() ? std::string("game-car.png") : folder + "/preview.png"));
        if (pv.tex) { // the picture fitted in the card, its proportions kept
            const float bw = p1.x - p0.x, bh = p1.y - p0.y, s_ = std::min(bw / float(pv.w), bh / float(pv.h));
            const float iw = pv.w * s_, ih = pv.h * s_;
            const ImVec2 q0(p0.x + (bw - iw) / 2, p0.y + (bh - ih) / 2);
            dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)pv.tex), q0, ImVec2(q0.x + iw, q0.y + ih));
        } else {
            dl->AddRectFilled(p0, p1, IM_COL32(40, 40, 48, 255), 4.f * scale);
            const char *label = folder.empty() ? TX("The game's own car") : TX("No picture (preview.png)");
            const ImVec2 ts = ImGui::CalcTextSize(label);
            dl->AddText(ImVec2((p0.x + p1.x - ts.x) / 2, (p0.y + p1.y - ts.y) / 2), IM_COL32(170, 170, 180, 255), label);
        }
        dl->AddText(ImVec2(at.x + pad, at.y + pic_h + pad), IM_COL32(255, 255, 255, 255), name.c_str());
        if (!credit.empty()) {
            const ImVec4 clip(at.x + pad, at.y, at.x + card_w - pad, at.y + card_h);
            dl->AddText(nullptr, 0.0f, ImVec2(at.x + pad, at.y + pic_h + pad + ImGui::GetTextLineHeightWithSpacing()),
                        IM_COL32(160, 160, 170, 255), credit.c_str(), nullptr, card_w - 2 * pad, &clip);
        }
        dl->AddRect(at, ImVec2(at.x + card_w, at.y + card_h), edge, 6.f * scale, 0, chosen ? 3.f * scale : 1.f * scale);
        ImGui::PopID();
    };
    ImGui::BeginDisabled(!hardware);
    card("", TX("The game's car"), TX("The Hornet, as at the arcade"));
    for (const auto &c : list.cars) card(c.folder, c.name, c.credit);
    ImGui::EndDisabled();
    ImGui::Spacing();
    ImGui::Spacing();
    char where[1600];
    if (root.empty())
        std::snprintf(where, sizeof where, TX("No cars folder yet: the first import makes it in %s. The format of a car is in docs/CUSTOM-CARS.md."),
                      shown_path(cars_dir_to_create()).c_str());
    else
        std::snprintf(where, sizeof where, TX("Each car is a folder in %s, in the format of docs/CUSTOM-CARS.md; its picture is preview.png in it."),
                      shown_path(root).c_str());
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", where);
    ImGui::TextWrapped("%s", TX("A .zip may hold one car or several. Each car is a folder with bodies.m2car and liveries.rgba "
                                "(wheel.m2car, car.ini, preview.png and CREDITS.txt optional), at any depth, or those files at "
                                "the zip's root (the car is then named after the zip). Other files are left out, and each car "
                                "is checked before it is installed. A car already installed is replaced only if you say so. "
                                "A file over 64 MB, a zip over 512 MB, or a zip64 archive is refused."));
    ImGui::PopStyleColor();
    if (!list.skipped.empty()) {
        std::string names;
        for (const std::string &s_ : list.skipped) names += (names.empty() ? "" : ", ") + s_.substr(0, s_.find(':'));
        char left[1200];
        std::snprintf(left, sizeof left, TX("Left out, not in that format (the log says why): %s"), names.c_str());
        ImGui::TextColored(warn, "%s", left);
    }
}

void Launcher::draw_hires_tab(float scale) {
    const ImVec4 good(0.48f, 0.98f, 0.79f, 1), warn(1, 0.74f, 0.45f, 1), bad(1, 0.45f, 0.4f, 1);
    using Stage = HiresMaker::Stage;
    using Problem = HiresMaker::Problem;
    HiresMaker::State st = hires_.state();
    if (!st.req.checked && !hires_.busy()) hires_.check(), st = hires_.state();
    const bool busy = hires_.busy();
    // a pack just made is used at once
    static uint64_t enabled_for = 0;
    if (st.stage == Stage::Done && st.pack_version != enabled_for) {
        enabled_for = st.pack_version;
        cfg_.hires_textures = true;
        cfg_.save();
    }
    ImGui::Spacing();
    ImGui::TextColored(warn, "%s", TX("Experimental: this feature is being tested. It may fail or change; "
                                      "if it does, the log below helps us fix it."));
    ImGui::SeparatorText(TX("High-resolution textures"));
    hint(TX("The race's textures upscaled four times by AI models, on this computer, from your own ROM set. "
            "The pack stays on this computer: it is made of the game's textures and is never shared."));

    ImGui::Spacing();
    ImGui::SeparatorText(TX("This computer"));
    const HiresMaker::Requirements &r = st.req;
    if (!r.checked) {
        ImGui::TextDisabled("%s", TX("Checking..."));
    } else {
        auto line = [&](bool ok, const char *text) { ImGui::TextColored(ok ? good : warn, "%s %s", ok ? "OK" : "--", text); };
        if (r.nvidia) {
            char gpu[256];
            std::snprintf(gpu, sizeof gpu, TX("Graphics card: %s"), r.gpu.c_str());
            line(true, gpu);
        } else {
            line(false, TX("No NVIDIA graphics card found: the processor can make the pack, slowly."));
        }
        if (!r.supported) {
            line(false, TX("Making the pack works on Linux for now."));
        } else {
            line(r.docker, r.docker ? TX("Docker: ready")
                           : r.docker_installed ? TX("Docker: installed, but this user cannot use it (add it to the docker group)")
                                                : TX("Docker: not installed"));
            if (r.docker && r.nvidia)
                line(r.docker_gpu, r.docker_gpu ? TX("NVIDIA Container Toolkit: ready")
                                                : TX("NVIDIA Container Toolkit: missing (Docker cannot use the graphics card)"));
        }
        if (!r.kit) line(false, TX("The maker's files are missing next to the game: build the game again."));
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(TX("Check again"))) hires_.check();
        ImGui::EndDisabled();
    }
    hint(TX("What is needed, and why: docs/HIRES-TEXTURES.md."));

    ImGui::Spacing();
    ImGui::SeparatorText(TX("Make the pack"));
    const bool card = r.nvidia && r.docker_gpu;
    const bool can = r.checked && r.supported && r.kit && r.docker && (card || cfg_.hires_processor) && rom_ok_;
    ImGui::BeginDisabled(busy);
    if (check(TX("On the processor (slow: about 30 minutes)"), &cfg_.hires_processor)) cfg_.save();
    ImGui::EndDisabled();
    hint(TX("Without a graphics card the tools run on the processor: about 30 minutes on 20 threads (estimated from a sample)."));
    const bool working = st.stage == Stage::Capturing || st.stage == Stage::Building || st.stage == Stage::Upscaling ||
                         st.stage == Stage::Installing || st.stage == Stage::Cleaning;
    if (working) {
        const char *what = st.stage == Stage::Capturing ? TX("Capturing the game's textures...")
                           : st.stage == Stage::Building ? TX("Preparing the tools (the first time: a download of several GB)...")
                           : st.stage == Stage::Upscaling ? TX("Upscaling the textures...")
                           : st.stage == Stage::Installing ? TX("Installing the pack...")
                                                           : TX("Removing the tools...");
        ImGui::TextUnformatted(what);
        ImGui::ProgressBar(st.progress, {-1, 0});
        if (ImGui::Button(TX("Cancel"))) hires_.cancel();
    } else {
        ImGui::BeginDisabled(!can || busy);
        if (ImGui::Button(TX("Make the pack"), {260 * scale, 0})) {
            hires_.start(cfg_.rom_path, cfg_.hires_processor || !card);
        }
        ImGui::EndDisabled();
        hint(TX("About 2 minutes with the graphics card, after the tools' download. The tools are removed once the pack is made."));
    }
    if (st.stage == Stage::Done) ImGui::TextColored(good, "%s", TX("The pack is ready."));
    if (st.stage == Stage::Cancelled) ImGui::TextColored(warn, "%s", TX("Cancelled."));
    if (st.stage == Stage::Failed) {
        const char *why = "";
        switch (st.problem) {
        case Problem::Unsupported: why = TX("This system cannot make the pack yet."); break;
        case Problem::Rom: why = TX("The ROM set was not found (Advanced, Game)."); break;
        case Problem::Kit: why = TX("The maker's files are missing next to the game: build the game again."); break;
        case Problem::DockerMissing: why = TX("Docker is not installed."); break;
        case Problem::DockerAccess: why = TX("This user cannot use Docker (add it to the docker group)."); break;
        case Problem::NoNvidia: why = TX("No NVIDIA graphics card answered."); break;
        case Problem::NoToolkit: why = TX("Docker cannot use the graphics card: install the NVIDIA Container Toolkit."); break;
        case Problem::Capture: why = TX("The capture of the game's textures failed."); break;
        case Problem::Build: why = TX("The upscaling tools could not be prepared."); break;
        case Problem::Upscale: why = TX("The upscaling failed."); break;
        case Problem::BadPack: why = TX("The pack made is not valid."); break;
        case Problem::Save: why = TX("The pack could not be saved."); break;
        case Problem::None: break;
        }
        ImGui::TextColored(bad, "%s", why);
        char log[1200];
        std::snprintf(log, sizeof log, TX("Details in %s"), HiresMaker::log_path().c_str());
        ImGui::TextWrapped("%s", log);
    }

    ImGui::Spacing();
    ImGui::SeparatorText(TX("The pack"));
    std::error_code ec;
    const auto size = std::filesystem::file_size(HiresMaker::pack_path(), ec);
    {
        std::error_code aec;
        const auto abs = std::filesystem::absolute(std::filesystem::u8path(HiresMaker::textures_dir()), aec).lexically_normal().u8string();
        char where[1200];
        std::snprintf(where, sizeof where,
                      TX("The pack lives in %s (hires.m2tex). A .zip put there with a pack in it is checked and used at the next start."),
                      std::string(abs.begin(), abs.end()).c_str());
        hint(where);
    }
    if (ec) {
        ImGui::TextDisabled("%s", TX("No pack yet."));
    } else {
        char info[200];
        std::snprintf(info, sizeof info, TX("%.0f MB, on this computer"), double(size) / 1e6);
        ImGui::TextUnformatted(info);
        if (check(TX("Use the high-resolution textures"), &cfg_.hires_textures)) cfg_.save();
        hint(TX("Needs the Hardware renderer (Advanced, Display). Textures the pack does not have are drawn as before."));
        ImGui::BeginDisabled(busy);
        if (ImGui::Button(TX("Delete the pack"))) {
            hires_.delete_pack();
            cfg_.hires_textures = false;
            cfg_.save();
        }
        ImGui::EndDisabled();
    }
}
#endif

Launcher::Result Launcher::draw(bool game_running, const Devices &devices, bool from_home) {
    SDL_Gamepad *pad = devices.pad;
    take_dialog_result();

    Result result = Stay;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
#ifdef SDL_PLATFORM_IOS
    SDL_Rect safe{};
    if (SDL_GetWindowSafeArea(window_, &safe) && safe.w > 0 && safe.h > 0) {
        ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + safe.x, vp->Pos.y + safe.y));
        ImGui::SetNextWindowSize(ImVec2(float(safe.w), float(safe.h)));
    }
#endif
    ImGui::SetNextWindowBgAlpha(game_running ? 0.85f : 1.0f);
#ifdef M2_TOUCH
    // a phone's style is sized for touch already (main.cpp): its text size against the PC's 19 px sets the widths
    const float scale = ImGui::GetStyle().FontSizeBase / 19.f;
#else
    const float scale = std::max(0.7f, std::min(vp->WorkSize.y / 900.f, vp->WorkSize.x / 980.f));
#endif
#ifndef M2_MOBILE
    // from the PC home: a neon panel over the dimmed scene, as the room's settings (app/online_menu.cpp)
    const bool neon_look = from_home && body_font_;
    int neon_colors = 0, neon_vars = 0;
    if (neon_look) {
        using namespace neon;
        const float margin = (kTouch ? 8.f : 24.f) * scale; // a phone: its height is short, the panel takes nearly all
        const float pw = std::min(vp->WorkSize.x - 32.f, 1060.f * scale), ph = vp->WorkSize.y - 2 * margin;
        const ImVec2 a = {vp->WorkPos.x + (vp->WorkSize.x - pw) * 0.5f, vp->WorkPos.y + margin}, b = {a.x + pw, a.y + ph};
        auto *bg = ImGui::GetBackgroundDrawList();
        bg->AddRectFilled(vp->Pos, {vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y}, rgba(0.01f, 0.03f, 0.08f, game_running ? 0.75f : 0.55f));
        const auto panel = rounded(a, b, 0, 16 * scale);
        fill(bg, panel, rgba(0.05f, 0.11f, 0.25f, 0.97f), rgba(0.02f, 0.05f, 0.12f, 0.97f), a.y, b.y);
        glow(bg, panel, kBlue, 0.9f, scale);
        ImGui::SetNextWindowPos(a);
        ImGui::SetNextWindowSize({pw, ph});
        ImGui::SetNextWindowBgAlpha(0);
        const std::pair<ImGuiCol, ImVec4> colors[] = {
            {ImGuiCol_ChildBg, {0, 0, 0, 0}},
            {ImGuiCol_FrameBg, {0.01f, 0.03f, 0.08f, 0.94f}},
            {ImGuiCol_FrameBgHovered, {0.05f, 0.12f, 0.26f, 0.95f}},
            {ImGuiCol_FrameBgActive, {0.07f, 0.18f, 0.38f, 1}},
            {ImGuiCol_Border, {0.38f, 0.78f, 1, 0.55f}},
            {ImGuiCol_Button, {0.16f, 0.44f, 0.92f, 1}},
            {ImGuiCol_ButtonHovered, {0.30f, 0.64f, 1, 1}},
            {ImGuiCol_ButtonActive, {0.10f, 0.32f, 0.80f, 1}},
            {ImGuiCol_CheckMark, {0.45f, 0.86f, 1, 1}},
            {ImGuiCol_SliderGrab, {0.38f, 0.78f, 1, 1}},
            {ImGuiCol_SliderGrabActive, {0.62f, 0.90f, 1, 1}},
            {ImGuiCol_Header, {0.16f, 0.44f, 0.92f, 0.85f}},
            {ImGuiCol_HeaderHovered, {0.30f, 0.64f, 1, 0.9f}},
            {ImGuiCol_HeaderActive, {0.10f, 0.32f, 0.80f, 1}},
            {ImGuiCol_Tab, {0.06f, 0.13f, 0.28f, 1}},
            {ImGuiCol_TabHovered, {0.30f, 0.64f, 1, 1}},
            {ImGuiCol_TabSelected, {0.18f, 0.48f, 0.96f, 1}},
            {ImGuiCol_TabSelectedOverline, {0.62f, 0.90f, 1, 1}},
            {ImGuiCol_Separator, {0.38f, 0.78f, 1, 0.35f}},
            {ImGuiCol_Text, {0.97f, 0.98f, 1, 1}},
            {ImGuiCol_TextDisabled, {0.70f, 0.78f, 0.90f, 1}},
            {ImGuiCol_PopupBg, {0.04f, 0.08f, 0.18f, 0.98f}},
            {ImGuiCol_ScrollbarBg, {0, 0, 0, 0}},
            {ImGuiCol_ScrollbarGrab, {0.38f, 0.78f, 1, 0.45f}},
            {ImGuiCol_ScrollbarGrabHovered, {0.38f, 0.78f, 1, 0.7f}},
            {ImGuiCol_ScrollbarGrabActive, {0.62f, 0.90f, 1, 0.9f}},
            {ImGuiCol_NavCursor, {1, 0.9f, 0.35f, 1}},
        };
        for (const auto &[col, value] : colors) ImGui::PushStyleColor(col, value);
        neon_colors = int(std::size(colors));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, kTouch ? ImVec2(26.f * scale, 12.f * scale) : ImVec2(30.f * scale, 22.f * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 6.f * scale);
        neon_vars = 4;
    }
    ImGui::PushFont(neon_look ? body_font_ : nullptr, (neon_look ? 20.f : 19.f) * scale);
    // a phone: rows a finger takes (a checkbox, a list, a tab about 17 mm on a 6.6" screen); the PC's are tighter
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, kTouch ? ImVec2(12.f * scale, 13.f * scale) : ImVec2(10.f * scale, 7.f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, kTouch ? ImVec2(14.f * scale, 11.f * scale) : ImVec2(12.f * scale, 8.f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, (neon_look ? 6.f : 5.f) * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 24.f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, (neon_look ? 6.f : 5.f) * scale);
#endif
    ImGui::Begin("Daytona USA", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

    // one centred column, as wide as reads well
    const float avail = ImGui::GetContentRegionAvail().x;
    const float column = std::min(avail, 1000.f * scale);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - column) * 0.5f);
    // the neon panel: Back stays at its foot, the rest scrolls above it. A phone: Back in the header, the title and
    // the tabs fixed, only a tab's contents scroll (tab_content)
    const float footer = neon_look && !kTouch ? 82.f * scale : 0.f;
    ImGui::BeginChild("##settings", {column, -footer}, ImGuiChildFlags_None,
                      kTouch ? ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse : ImGuiWindowFlags_None);
    ImGui::PushTextWrapPos(0.0f);
    const bool wide = column >= 620.f && !neon_look; // the neon panel: one column, it scrolls
    const float button_h = 44.f * scale;
    const ImVec4 good(0.48f, 0.98f, 0.79f, 1), warn(1, 0.74f, 0.45f, 1), bad(1, 0.45f, 0.4f, 1);

    // header: back, title, language
    const float header_right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
#ifndef M2_MOBILE
    if (neon_look && kTouch) { // a phone: one short row, the gear, the title and Back (the language: the Main tab)
        using namespace neon;
        auto *wd = ImGui::GetWindowDrawList();
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float right = at.x + ImGui::GetContentRegionAvail().x, row = 50 * scale;
        const ImVec2 badge = {at.x + 20 * scale, at.y + row * 0.5f};
        wd->AddCircleFilled(badge, 19 * scale, rgba(0.02f, 0.06f, 0.15f, 0.95f), 32);
        wd->AddCircle(badge, 19 * scale, rgba(0.38f, 0.80f, 1), 32, 2 * scale);
        gear(wd, badge, 22 * scale, rgba(0.97f, 0.98f, 1), rgba(0.02f, 0.06f, 0.15f));
        italic(wd, display_font_ ? display_font_ : body_font_, 28 * scale, {at.x + 50 * scale, at.y + row * 0.5f - 15 * scale},
               rgba(0.97f, 0.98f, 1), TX("Settings"), 0.18f);
        const float back_w = 170 * scale;
        if (from_home && main_button(wd, body_font_, scale, TX("Back"), {right - back_w, at.y}, {right, at.y + row}, false, 24))
            result = Back;
        ImGui::SetCursorScreenPos({at.x, at.y + row + 4 * scale});
        ImGui::Dummy({1, 1});
    } else if (neon_look) { // a gear in a badge, the title; the language and Back at the right
        using namespace neon;
        auto *wd = ImGui::GetWindowDrawList();
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float right = at.x + ImGui::GetContentRegionAvail().x;
        const ImVec2 badge = {at.x + 22 * scale, at.y + 26 * scale};
        wd->AddCircleFilled(badge, 22 * scale, rgba(0.02f, 0.06f, 0.15f, 0.95f), 32);
        wd->AddCircle(badge, 22 * scale, rgba(0.38f, 0.80f, 1), 32, 2 * scale);
        gear(wd, badge, 26 * scale, rgba(0.97f, 0.98f, 1), rgba(0.02f, 0.06f, 0.15f));
        italic(wd, display_font_ ? display_font_ : body_font_, 32 * scale, {at.x + 58 * scale, at.y + 4 * scale}, rgba(0.97f, 0.98f, 1),
               TX("Settings"), 0.18f);
        char sub[160];
        std::snprintf(sub, sizeof sub, "%s   v%s (%s)", TX("static recompilation, native engine"), DAYTONA_APP_VERSION, DAYTONA_APP_COMMIT);
        wd->AddText(body_font_, 15 * scale, {at.x + 60 * scale, at.y + 44 * scale}, rgba(0.70f, 0.78f, 0.90f), sub);
        const float lang_w = 220 * scale;
        ImGui::SetCursorScreenPos({right - lang_w, at.y - 2 * scale});
        ImGui::BeginGroup(); // its label and its list, one under the other, at the right
        language_combo(lang_w);
        ImGui::EndGroup();
        ImGui::SetCursorScreenPos({at.x, at.y + 72 * scale});
        ImGui::Dummy({1, 1});
    } else
#endif
    if (from_home) {
        if (ImGui::Button(TX("Back"), {120.f * scale, button_h})) result = Back;
        ImGui::SameLine();
    }
    if (!neon_look) {
        ImGui::BeginGroup();
        ImGui::PushFont(nullptr, 30.f * scale);
        ImGui::TextUnformatted(from_home ? TX("Settings") : "DAYTONA REBORN");
        ImGui::PopFont();
        ImGui::TextDisabled("%s   v%s (%s)", TX("static recompilation, native engine"), DAYTONA_APP_VERSION, DAYTONA_APP_COMMIT);
        ImGui::EndGroup();
    }
    if (!neon_look) {
        const float width = 200.f * scale;
        ImGui::SameLine(header_right - width);
        ImGui::BeginGroup();
        language_combo(width);
        ImGui::EndGroup();
    }
    ImGui::Spacing();

    // diagnostic: M2_CAPTURE_SETTINGS_TAB=N opens a tab once, for a --capture-home image: 0 Main, 7 Cars,
    // 4 Controls, 8 Advanced (M2_CAPTURE_SETTINGS_SECTION=N opens its section N: 0 Game .. 4 AI textures)
    static int open_tab = [] {
        const char *v = std::getenv("M2_CAPTURE_SETTINGS_TAB");
        return v && *v ? std::atoi(v) : -1;
    }();
    const auto tab_flags = [&](int tab) { return tab == open_tab ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None; };
    if (ImGui::BeginTabBar("tabs")) {
        // ---- Game: the ROM set; starting, resuming, quitting (the cabinet launcher)
        const auto section_game = [&] {
            ImGui::Spacing();
            ImGui::SeparatorText(TX("ROM set"));
            const float small = 140.f * scale, gap = ImGui::GetStyle().ItemSpacing.x;
#ifndef M2_MOBILE
            if (from_home) { // the PC home chose it on its first screen: its state, and Change...
                const float change_w = 160.f * scale;
                ImGui::BeginGroup();
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - change_w - ImGui::GetStyle().ItemSpacing.x);
                ImGui::TextUnformatted(cfg_.rom_path.c_str());
                ImGui::TextColored(rom_ok_ ? good : warn, "%s", rom_message_.c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndGroup();
                ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - change_w);
                if (ImGui::Button(TX("Change..."), {change_w, 0})) gate_open_ = true;
            } else {
#else
            {
#endif
#ifdef SDL_PLATFORM_ANDROID
            hint(TX("Browse gives access to your ZIP/7z. A verified copy is kept in the app."));
#endif
            ImGui::SetNextItemWidth(std::max(120.f * scale, ImGui::GetContentRegionAvail().x - 2 * (small + gap)));
            if (ImGui::InputText("##rom", path_buf_, sizeof path_buf_, ImGuiInputTextFlags_EnterReturnsTrue)) {
                cfg_.rom_path = path_buf_;
                cfg_.save();
                check_rom();
            }
            ImGui::SameLine();
            if (ImGui::Button(TX("Browse..."), {small, 0}) && !dialog_pending_) browse();
            ImGui::SameLine();
            if (ImGui::Button(TX("Check"), {small, 0})) {
                cfg_.rom_path = path_buf_;
                cfg_.save();
                check_rom();
            }
            ImGui::TextColored(rom_ok_ ? good : warn, "%s", rom_message_.c_str());
            if (!checks_.empty() && ImGui::TreeNode(TX("Files"))) {
                if (ImGui::BeginTable("files", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                    for (const auto &c : checks_) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(c.file.c_str());
                        ImGui::TableNextColumn();
                        if (c.ok) ImGui::TextColored(good, "ok");
                        else ImGui::TextColored(warn, "%s", c.problem.c_str());
                    }
                    ImGui::EndTable();
                }
                ImGui::TreePop();
            }
            } // the full ROM set controls (the cabinet launcher, mobile)
            if (!error_.empty()) ImGui::TextColored(bad, "%s", error_.c_str());
            if (!from_home) {
                ImGui::Spacing();
                ImGui::SeparatorText(TX("Play"));
                check(TX("Hold the Test button"), &cfg_.hold_test); // not saved: one press, then it clears
                tip(TX("Check, then Start or Resume: once the game runs, the Test button is held\n"
                                         "for 3 seconds, which opens the test menu, then the box unchecks itself.\n"
                                         "F2, or any button assigned to Test, still works."));
                hint(TX("Opens the test menu: coin settings, game type; without an F2 key."));
                ImGui::Spacing();
                const float third = (ImGui::GetContentRegionAvail().x - 2 * gap) / 3.f;
                ImGui::BeginDisabled(!rom_ok_);
                if (game_running) {
                    if (ImGui::Button(TX("Resume"), {third, button_h})) result = Resume;
                    ImGui::SameLine();
                    if (ImGui::Button(TX("Reset"), {third, button_h})) result = Reset;
                } else if (ImGui::Button(TX("Start game"), {2 * third + gap, button_h})) {
                    result = StartGame;
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                if (ImGui::Button(TX("Quit"), {third, button_h})) result = Quit;
            }
#ifndef M2_MOBILE
            // the log: on by default, so a player can send it when something goes wrong
            ImGui::Spacing();
            ImGui::SeparatorText(TX("Logs"));
            if (check(TX("Generate logs"), &cfg_.write_logs)) cfg_.save();
            hint(TX("What the game does, and each online race's measurements, kept in the logs folder beside roms and cars "
                    "(this profile's file, and the 5 sessions before it). When something goes wrong, send it. Takes effect "
                    "at the next start."));
            if (check(TX("Input log"), &cfg_.input_log)) cfg_.save();
            hint(TX("Writes each controller's buttons and the controls they give into the game's log: for a wheel, pedals "
                    "or a gamepad that does not respond as it should."));
            hint(TX("Something went wrong? Open an issue on the project's page, say what happened and send the log:"));
            ImGui::PushTextWrapPos(0);
            ImGui::TextDisabled("%s", report::log_file().c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::Button(TX("Open an issue"), {ImGui::CalcTextSize(TX("Open an issue")).x + 40.f * scale, button_h})) report::open_issue();
            ImGui::SameLine();
            if (kTouch) { // to paste into the issue: the phone's file managers do not show the app's folder
                static double copied = -10;
                const char *label = ImGui::GetTime() - copied < 3 ? TX("Copied") : TX("Copy the log");
                const float copy_w = std::max(ImGui::CalcTextSize(TX("Copied")).x, ImGui::CalcTextSize(TX("Copy the log")).x) + 40.f * scale;
                ImGui::PushID("copy_log");
                if (ImGui::Button(label, {copy_w, button_h}) && report::copy_logs()) copied = ImGui::GetTime();
                ImGui::PopID();
            } else if (ImGui::Button(TX("Open the logs folder"), {ImGui::CalcTextSize(TX("Open the logs folder")).x + 40.f * scale, button_h})) {
                report::open_logs_folder();
            }
            // a new version (app/update_check.h): the PC home's notice
            if (from_home) {
                ImGui::Spacing();
                ImGui::SeparatorText(TX("Updates"));
                if (check(TX("Check for new versions"), &cfg_.update_check)) cfg_.save();
                hint(TX("Asks GitHub once a day whether a newer version is out, and says so on the home screen. "
                        "Nothing about you or this computer is sent."));
                if (!cfg_.update_latest.empty()) hint(TX("Latest version: %s"), cfg_.update_latest.c_str());
            }
            // start over: this profile's settings erased, the game started again (the first start's checks again)
            ImGui::Spacing();
            ImGui::SeparatorText(TX("Start over"));
            if (ImGui::Button(TX("Erase the settings..."), {ImGui::CalcTextSize(TX("Erase the settings...")).x + 40.f * scale, button_h}))
                ImGui::OpenPopup("##reset_settings");
            hint(TX("Every setting of these screens back to how it was at the first start; the game starts again and checks "
                    "the ROM set and the graphics card again. The records and the cabinet's own settings are kept."));
            if (ImGui::BeginPopupModal("##reset_settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.f);
                ImGui::TextUnformatted(TX("Erase the settings and start the game again?"));
                ImGui::Spacing();
                ImGui::TextDisabled("%s", TX("Image, sound, controls, cars, the online name and server: all back to the first "
                                             "start's. The game closes and opens again on its own."));
                ImGui::PopTextWrapPos();
                ImGui::Spacing();
                if (ImGui::Button(TX("Erase and restart"), {ImGui::GetFontSize() * 13.f, button_h})) {
                    reset_request_ = true;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button(TX("Cancel"), {ImGui::GetFontSize() * 13.f, button_h})) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
#endif
        };

        // ---- Display: the picture and the window, the frame pacing
        const auto section_display = [&] {
            ImGui::Spacing();
            columns("##display", wide, [&] {
                ImGui::SeparatorText(TX("Picture"));
                {   // the picture's format first, easy to find (viewers' request, Daytona-Reborn issues 1 and 2)
                    const char *aspects[] = {TX("Arcade 4:3 (the original cabinet)"), TX("Automatic"), "16:10", "16:9",
                                             TX("21:9 (ultrawide)")};
                    static const char *aspect_ids[] = {"4:3", "", "16:10", "16:9", "21:9"};
                    int aspect = 1;
                    for (int i = 0; i < 5; i++)
                        if (cfg_.aspect == aspect_ids[i]) aspect = i;
                    if (combo(TX("Picture format"), "##aspect", &aspect, aspects, 5)) {
                        cfg_.aspect = aspect_ids[aspect];
                        cfg_.save();
                    }
                    tip(TX("Arcade 4:3: the cabinet's framing, centred, with bars at the sides of a wide screen.\n"
                                                   "Automatic: the window's shape with the native renderer, else the original 4:3.\n"
                                                   "16:10, 16:9, 21:9: the scene widens at the sides, the car keeps its proportions."));
                }
                const char *apis[] = {TX("Automatic"), "Vulkan", "Direct3D 12", "Metal"};
                static const char *api_ids[] = {"", "vulkan", "direct3d12", "metal"};
                int api = 0;
                for (int i = 0; i < 4; i++)
                    if (cfg_.gpu == api_ids[i]) api = i;
                if (!kTouch && combo(TX("Graphics API (restart the game)"), "##api", &api, apis, 4)) { // a phone: Vulkan alone
                    cfg_.gpu = api_ids[api];
                    cfg_.save();
                }
                const char *renderers[] = {TX("Software (exact)"), TX("Hardware (experimental)")};
                int rd = cfg_.renderer == "hardware" ? 1 : 0;
                if (combo(TX("Renderer"), "##renderer", &rd, renderers, 2)) {
                    cfg_.renderer = rd ? "hardware" : "software";
                    cfg_.save();
                }
                hint(TX("Software: the 3D is computed by the processor, as on the arcade board. Hardware: by the graphics card; in development, very close but not yet pixel exact."));
                // each choice with the pixels it draws: never more than the screen's (app/quality.h)
                int screen_w = 0, screen_h = 0;
                if (const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()))
                    screen_w = int(std::lround(mode->w * mode->pixel_density)), screen_h = int(std::lround(mode->h * mode->pixel_density));
                char labels[5][128];
                if (screen_w > 0) std::snprintf(labels[0], sizeof labels[0], TX("Native (the screen's %d x %d)"), screen_w, screen_h);
                else std::snprintf(labels[0], sizeof labels[0], "%s", TX("Native (the screen's resolution)"));
                std::snprintf(labels[1], sizeof labels[1], TX("Disabled (%d x %d, the arcade's)"), app::kArcadeWidth, app::kArcadeHeight);
                for (int k = 2; k <= 4; ++k) {
                    const int drawn = app::arcade_scale_for(k, screen_h);
                    if (drawn == k)
                        std::snprintf(labels[k], sizeof labels[k], "%dx (%d x %d)", k, app::kArcadeWidth * k, app::kArcadeHeight * k);
                    else
                        std::snprintf(labels[k], sizeof labels[k], TX("%dx: more than the screen, drawn at %dx"), k, drawn);
                }
                const char *supersampling[] = {labels[0], labels[1], labels[2], labels[3], labels[4]};
                ImGui::BeginDisabled(cfg_.renderer != "hardware");
                int ss = cfg_.uses_native_resolution() ? 0 : std::clamp(cfg_.supersampling, 1, 4);
                if (combo(TX("Render resolution"), "##supersampling", &ss, supersampling, IM_ARRAYSIZE(supersampling))) {
                    cfg_.supersampling = ss;
                    cfg_.save();
                }
                ImGui::EndDisabled();
                hint(TX("Native: the screen's own resolution, following the window (Direct3D 12 and Vulkan).\n"
                        "2x to 4x enlarge the arcade's resolution, never past the screen's: more pixels than the screen shows "
                        "only cost the graphics card."));
#if !defined(M2_MOBILE) && !defined(M2_TOUCH) // the native modes, FSR 1 and HDR use the desktop present path (not a phone's)
                {   // the native mode's share of the screen's pixels (app/upscale.h), enlarged to the window
                    char scale_labels[5][96];
                    const char *scale_names[] = {TX("the screen's pixels"), TX("FSR Ultra quality"), TX("FSR Quality"),
                                                 TX("FSR Balanced"), TX("FSR Performance")};
                    int scale_index = 0;
                    for (int k = 0; k < 5; ++k) {
                        const int pct = app::kRenderScales[k];
                        if (screen_w > 0)
                            std::snprintf(scale_labels[k], sizeof scale_labels[k], "%d %% (%s, %u x %u)", pct, scale_names[k],
                                          app::scaled_side(uint32_t(screen_w), pct), app::scaled_side(uint32_t(screen_h), pct));
                        else
                            std::snprintf(scale_labels[k], sizeof scale_labels[k], "%d %% (%s)", pct, scale_names[k]);
                        if (cfg_.render_scale == pct) scale_index = k;
                    }
                    const char *scales[] = {scale_labels[0], scale_labels[1], scale_labels[2], scale_labels[3], scale_labels[4]};
                    ImGui::BeginDisabled(cfg_.renderer != "hardware" || !cfg_.uses_native_resolution());
                    if (combo(TX("Native render scale"), "##render_scale", &scale_index, scales, 5)) {
                        cfg_.render_scale = app::kRenderScales[scale_index];
                        cfg_.save();
                    }
                    ImGui::EndDisabled();
                    hint(TX("With Native: draw fewer pixels than the screen's and enlarge them to the window. "
                            "Lighter for the graphics card; with FSR 1 below, still sharp."));
                }
                {
                    const char *upscalers[] = {TX("Bilinear (smooth)"), TX("AMD FSR 1 (sharp)")};
                    int up = cfg_.fsr ? 1 : 0;
                    if (combo(TX("Upscaling"), "##upscaling", &up, upscalers, 2)) {
                        cfg_.fsr = up == 1;
                        cfg_.save();
                    }
                    ImGui::BeginDisabled(!cfg_.fsr);
                    if (slider(TX("Sharpening"), "##fsr_sharpen", &cfg_.fsr_sharpen, 0, 100, "%d%%")) cfg_.save();
                    ImGui::EndDisabled();
                    hint(TX("How the game's picture is enlarged to the window. Bilinear: soft, as before. "
                            "AMD FSR 1: edges kept sharp, then a sharpening pass (also at the screen's own size). "
                            "About 0.1 ms a frame on a recent graphics card."));
                }
                {   // HDR: offered only when the display can show it now (app/hdr10_choice.h)
                    const bool can = hdr_offer_ == app::HdrOffer::Available;
                    ImGui::BeginDisabled(!can);
                    bool hdr = cfg_.hdr && can;
                    if (check(TX("HDR (when the display is in HDR)"), &hdr)) {
                        cfg_.hdr = hdr;
                        cfg_.save();
                    }
                    ImGui::EndDisabled();
                    if (!can) hint("%s", app::hdr_offer_reason(hdr_offer_));
                    else if (cfg_.hdr && !hdr_active_) hint("%s", TX("Switching to HDR..."));
                    ImGui::BeginDisabled(!can || !cfg_.hdr);
                    if (slider(TX("Paper white"), "##hdr_paper_white", &cfg_.hdr_paper_white, 80, 400, "%d cd/m2")) {
                        cfg_.hdr_peak = std::max(cfg_.hdr_peak, cfg_.hdr_paper_white);
                        cfg_.save();
                    }
                    if (slider(TX("Peak brightness"), "##hdr_peak", &cfg_.hdr_peak, 400, 2000, "%d cd/m2")) cfg_.save();
                    ImGui::EndDisabled();
                    hint(TX("The game's picture as it is, its white at paper white; only its brightest parts (white sky, "
                            "the sun, bright paint) and the bloom's glow rise up to the peak. Set the peak to the "
                            "display's (its HDR certification: HDR400, HDR600...) and paper white to taste."));
                }
#endif
                const char *draw_modes[] = {TX("Double buffer"), TX("Single buffer"), TX("One frame in three")};
                int dm = std::clamp(cfg_.draw_mode, 0, 2);
                if (combo(TX("Draw mode"), "##draw_mode", &dm, draw_modes, 3)) {
                    cfg_.draw_mode = dm;
                    cfg_.save();
                }
                hint(TX("Double buffer: every frame is drawn, as in the game. Single buffer: one in two; one frame in three: one in three. Faster; the game itself is not slowed down."));
            }, [&] {
                if (!kTouch) { // a phone's game fills its screen, with no mouse nor launcher
                ImGui::SeparatorText(TX("Window"));
                if (check(TX("Fullscreen"), &cfg_.fullscreen)) {
                    SDL_SetWindowFullscreen(window_, cfg_.fullscreen);
                    cfg_.save();
                }
                if (check(TX("Hide the mouse during play"), &cfg_.hide_cursor)) cfg_.save();
                tip(TX("No mouse pointer during the race. It comes back when this launcher\n"
                                         "opens (Esc) and hides again with Resume."));
                {   // exclusive fullscreen: the display's own modes, a custom 57.52 Hz one among them
                    int count = 0;
                    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(window_), &count);
                    std::string preview = TX("Desktop (borderless)");
                    for (int i = 0; i < count; ++i)
                        if (mode_key(*modes[i]) == cfg_.fullscreen_mode) preview = mode_label(*modes[i]);
                    auto choose = [&](const std::string &key) {
                        cfg_.fullscreen_mode = key;
                        apply_fullscreen_mode(window_, key);
                        cfg_.save();
                    };
                    ImGui::TextUnformatted(TX("Fullscreen mode"));
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::BeginCombo("##fullscreen_mode", preview.c_str())) {
                        if (ImGui::Selectable(TX("Desktop (borderless)"), cfg_.fullscreen_mode.empty())) choose("");
                        for (int i = 0; i < count; ++i) {
                            const std::string key = mode_key(*modes[i]);
                            ImGui::PushID(i);
                            if (ImGui::Selectable(mode_label(*modes[i]).c_str(), key == cfg_.fullscreen_mode)) choose(key);
                            ImGui::PopID();
                        }
                        ImGui::EndCombo();
                    }
                    tip(TX("Desktop: fullscreen at the desktop's resolution and refresh rate.\n"
                                             "A mode: exclusive fullscreen at that resolution and rate, for example\n"
                                             "a 57.52 Hz mode created in the graphics driver's settings."));
                    SDL_free(modes);
                }
                if (check(TX("Skip the launcher"), &cfg_.skip_launcher)) cfg_.save();
                hint(TX("(starts the game right away; Esc opens this launcher)"));
                ImGui::Spacing();
                }

                ImGui::SeparatorText(TX("Display pacing"));
                hint(TX("(all unchecked: the cabinet's speed on any display)"));
                if (!kTouch) { // a PC's display mode
                    if (check(TX("Smooth pacing on a 57.52 Hz display"), &cfg_.pace_smooth)) cfg_.save();
                    tip(TX("On a display set to 57.52 Hz (or 115.05 Hz), one game frame per refresh (or two):\n"
                                             "no doubled or skipped frame. The speed stays the cabinet's, within 1 %.\n"
                                             "No effect at other rates."));
                }
                if (check(TX("Lock to the display (changes the game's speed)"), &cfg_.pace_sync_display)) cfg_.save();
                tip(TX("Runs the game at a rate that divides the display's exactly: each frame\n"
                                         "stays on screen the same time and motion is perfectly smooth. On a\n"
                                         "60, 120, 180 or 240 Hz display, the game runs at 60 frames/s, about 4 % faster than the cabinet\n"
                                         "(57.52); with the reference sound, the sound is a little faster too. No effect\n"
                                         "on a 144 or 165 Hz display, which cannot lock a rate close to the cabinet's:\n"
                                         "use VRR pacing then if the display supports G-Sync or FreeSync.\n"
                                         "Unchecked: the game always runs at the cabinet's speed."));
                if (!kTouch) { // G-Sync and FreeSync: a PC's monitor
                    if (check(TX("VRR pacing (G-Sync / FreeSync)"), &cfg_.pace_vrr)) cfg_.save();
                    tip(TX("For a variable refresh display: each frame lasts exactly 1/57.52 s, the display\n"
                                             "refreshes at the game's pace and each frame stays on screen the same time.\n"
                                             "VRR must be on in the display and the graphics driver; on a fixed\n"
                                             "rate display, the result looks like the default setting."));
                }
                hint(TX("Currently: %s."), pacing_status_.c_str());
            });
        };

        // ---- Enhancements: off by default (rules.md); the scenery, widescreen, colours, smoothing
        const auto section_enhancements = [&] {
            ImGui::Spacing();
            columns("##enhancements", wide, [&] {
                ImGui::SeparatorText(TX("Scenery"));
                const char *distances[] = {TX("Shortest"), TX("Shorter"), TX("Default"), TX("Farther"), TX("Farthest")};
                int dd = std::clamp(cfg_.draw_distance, -2, 2);
                if (slider(TX("Draw distance"), "##draw_distance", &dd, -2, 2, distances[dd + 2])) {
                    cfg_.draw_distance = dd;
                    cfg_.save();
                }
                hint(TX("The scenery around the track. Widescreen also adds the scenery at the sides.\n"
                        "Shorter reduces the range; farther adds trees and buildings, not the road."));
                if (check(TX("3D scenery"), &cfg_.scenery_3d)) cfg_.save();
                hint(TX("Fir trees in 3D, full grandstands, pillars under the Dinosaur Canyon bridge.\n"
                        "Applies the next time the game starts."));
                if (check(TX("Opponent cars always detailed"), &cfg_.cars_near_model)) cfg_.save();
                hint(TX("One model, the most detailed, at every distance: no more cars changing look as they come closer. Applies the next time the game starts."));
                const int scenery_width = 496 + 2 * rt::GameLoop::wide_margin(cfg_.arcade_43() ? 0.0 : cfg_.aspect_ratio());
                const uint32_t automatic_budget = rt::automatic_scenery_budget(scenery_width, cfg_.draw_distance);
                int budget_mode = cfg_.draw_budget ? 1 : 0;
                const char *budget_modes[] = {TX("Automatic"), TX("Custom")};
                if (combo(TX("Polygon budget"), "##budget", &budget_mode, budget_modes, 2)) {
                    cfg_.draw_budget = budget_mode ? automatic_budget : 0;
                    cfg_.save();
                }
                if (cfg_.draw_budget) {
                    int value = int(cfg_.draw_budget);
                    ImGui::TextUnformatted(TX("Custom allowance"));
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::InputInt("##allowance", &value, 500, 5000)) {
                        cfg_.draw_budget = uint32_t(std::clamp(value, 1, int(rt::kMaxSceneryBudget)));
                        cfg_.save();
                    }
                    hint(TX("Replaces the automatic allowance. From 1 to 1,000,000.\n"
                            "Too low, scenery may be missing; too high, the game may slow down."));
                } else {
                    hint(TX("Current allowance: %u. It follows widescreen and the draw distance.\n"
                            "Resolution and supersampling do not change it."), automatic_budget);
                }
            }, [&] {
                ImGui::SeparatorText(TX("Widescreen"));
                ImGui::BeginDisabled(cfg_.arcade_43());
                if (check(TX("Gauges at the screen edges (experimental)"), &cfg_.hud_edges)) cfg_.save();
                if (check(TX("Stretch the sky backdrop (experimental)"), &cfg_.stretch_backdrop)) cfg_.save();
                ImGui::EndDisabled();
                hint(TX("Shows more of the scene at the sides. The gauges stay in 4:3 in the centre, or else lap times, position and maps move to the edges. In the race, the game's sky picture is stretched across the screen (Hardware renderer); ticked, it is stretched on every 3D screen, else they keep the plain blue."));

                ImGui::Spacing();
                ImGui::SeparatorText(TX("Image quality"));
                if (ImGui::Button(TX("Maximum quality (graphics card)"), ImVec2(-FLT_MIN, 0))) {
#ifdef M2_TOUCH
                    app::apply_quality_phone(cfg_, app::QualityLevel::Maximum); // a phone's Maximum (app/quality.h)
#else
                    cfg_.renderer = "hardware";
#ifdef __APPLE__
                    cfg_.supersampling = 4; // the native modes: Direct3D 12 and Vulkan
#else
                    cfg_.supersampling = app::Config::kNativeResolution;
#endif
                    cfg_.msaa = 4;
                    cfg_.aniso = 16;
                    cfg_.smooth_cars = cfg_.car_reflections = cfg_.sharp_car_textures = cfg_.car_shadows = true;
                    cfg_.smooth_2d = cfg_.scenery_3d = cfg_.cars_near_model = true; // as the Maximum level (app/quality.h)
#endif
                    cfg_.save();
                }
                hint(TX("The Hardware renderer at the screen's resolution and every option below, for a recent graphics card. "
                        "Some apply the next time the game starts."));
                if (ImGui::Button(TX("Detect automatically"), ImVec2(-FLT_MIN, 0))) quality_request_ = true;
                hint(TX("Measures what the graphics card can draw, in a few seconds, and recommends a level."));
                ImGui::BeginDisabled(cfg_.renderer != "hardware");
                const char *msaa_modes[] = {TX("Off"), "2x", "4x", "8x"};
                int msaa = cfg_.msaa >= 8 ? 3 : cfg_.msaa >= 4 ? 2 : cfg_.msaa >= 2 ? 1 : 0;
                if (combo(TX("Antialiasing (MSAA)"), "##msaa", &msaa, msaa_modes, 4)) {
                    cfg_.msaa = 1 << msaa;
                    cfg_.save();
                }
                hint(TX("Smooths the edges of the polygons and of the cut-out textures (trees, tyre marks).\n"
                        "Not with the ray-traced sun shadows. Applies the next time the game starts."));
                const char *filters[] = {TX("The game's own"), TX("Anisotropic 2x"), TX("Anisotropic 4x"),
                                         TX("Anisotropic 8x"), TX("Anisotropic 16x")};
                int filter = cfg_.aniso >= 16 ? 4 : cfg_.aniso >= 8 ? 3 : cfg_.aniso >= 4 ? 2 : cfg_.aniso >= 2 ? 1 : 0;
                if (combo(TX("Texture filtering"), "##aniso", &filter, filters, 5)) {
                    cfg_.aniso = filter ? 1 << filter : 1;
                    cfg_.save();
                }
                hint(TX("Anisotropic: the road and the walls stay sharp into the distance, without shimmering."));
                if (check(TX("Smooth car shading"), &cfg_.smooth_cars)) cfg_.save();
                hint(TX("The light on the cars blends across their faces instead of one shade a face: rounder bodies."));
                if (check(TX("Paint reflections"), &cfg_.car_reflections)) cfg_.save();
                hint(TX("The cars' bodies reflect the sky and the sun, more at grazing angles."));
                if (check(TX("Sharp car textures up close"), &cfg_.sharp_car_textures)) cfg_.save();
                hint(TX("The cars' numbers and logos keep crisp, rounded edges when seen up close, instead of a blur."));
                if (check(TX("Smooth menus and HUD"), &cfg_.smooth_2d)) cfg_.save();
                hint(TX("The game's 2D pictures (menus, speedometer, lap times, results) get smooth curves and diagonals "
                        "at high resolution instead of square pixels. Their colours and dithering stay the game's."));
                if (check(TX("Car shadows"), &cfg_.car_shadows)) cfg_.save();
                hint(TX("The cars near the camera cast shadows from the game's sun on the road and the walls. Any graphics card."));
                ImGui::Indent();
                ImGui::BeginDisabled(!cfg_.car_shadows);
                if (check(TX("In place of the game's own shadow"), &cfg_.replace_game_shadow)) cfg_.save();
                ImGui::EndDisabled();
                ImGui::Unindent();
                hint(TX("The game's simple shadow under the car (a checkered patch) is left out while the cars' shadows are drawn."));
                ImGui::EndDisabled();
                hint(TX("These need the Hardware renderer (Advanced, Display)."));

                ImGui::Spacing();
                ImGui::SeparatorText(TX("Screen effects"));
                if (check(TX("Bloom"), &cfg_.bloom)) cfg_.save();
                if (cfg_.bloom && slider(TX("Bloom strength"), "##bloom_strength", &cfg_.bloom_strength, 10, 100, "%d%%"))
                    cfg_.save();
                hint(TX("The bright parts of the picture (the sky, the lights, white lines) glow softly."));
                if (check(TX("Arcade monitor (CRT)"), &cfg_.crt_filter)) cfg_.save();
                if (cfg_.crt_filter && slider(TX("Monitor strength"), "##crt_strength", &cfg_.crt_strength, 20, 100, "%d%%"))
                    cfg_.save();
                hint(TX("The look of the cabinet's tube: the game's scanlines, the colour grille and darker corners. "
                        "Best on a large or high-resolution screen."));

                ImGui::Spacing();
                ImGui::SeparatorText(TX("Colours"));
                int crt = cfg_.display_gamma >= 2.0f ? int(cfg_.display_gamma * 10.0f + 0.5f) : 20;
                char crt_label[32];
                std::snprintf(crt_label, sizeof crt_label, crt <= 20 ? TX("PC (original)") : TX("Cabinet %d.%d"), crt / 10, crt % 10);
                if (slider(TX("Screen colours (restart the game)"), "##gamma", &crt, 20, 26, crt_label)) {
                    cfg_.display_gamma = crt <= 20 ? 0.0f : float(crt) / 10.0f;
                    cfg_.save();
                }
                hint(TX("PC: the game's colours as before (original picture).\n"
                        "Cabinet 2.2 to 2.6: the same colours as on an arcade cabinet's screen, deeper and less washed out. Recommended: 2.4."));
                int saturation = int(cfg_.display_saturation * 100.0f + 0.5f);
                if (slider(TX("Colour saturation (restart the game)"), "##saturation", &saturation, 50, 150,
                           saturation == 100 ? TX("100 %% (original)") : "%d %%")) {
                    cfg_.display_saturation = float(saturation) / 100.0f;
                    cfg_.save();
                }
                hint(TX("Above 100 %%: livelier colours. 100 %%: the game's colours as they are."));

                ImGui::Spacing();
                ImGui::SeparatorText(TX("Smoothing"));
                ImGui::BeginDisabled(cfg_.renderer != "hardware" || cfg_.draw_mode != 0);
#ifdef M2_RAY_TRACING
                if (check(TX("Sun shadows (ray tracing, experimental)"), &cfg_.sun_shadows)) cfg_.save();
                hint(TX("Shadows cast by the game's sun (Direct3D 12, ray tracing capable card, native resolution). Applies the next time the game starts."));
                if (cfg_.sun_shadows) {
                    if (check(TX("Sky light (experimental)"), &cfg_.sky_light)) cfg_.save();
                    hint(TX("The sky lights from everywhere: darker under the cars, under the gantry, at the foot of walls. Applies the next time the game starts."));
                    int tens = cfg_.sun_height / 10;
                    char sun_label[32];
                    std::snprintf(sun_label, sizeof sun_label, tens ? TX("%d degrees") : TX("the game's own"), tens * 10);
                    if (slider(TX("Sun height"), "##sun_height", &tens, 0, 8, sun_label)) {
                        cfg_.sun_height = tens * 10;
                        cfg_.save();
                    }
                    hint(TX("The direction stays the game's sun's. Lower, the shadows get longer (as in late afternoon). Applies the next time the game starts."));
                }
#endif
                if (check(TX("120 frames/s smoothing (experimental)"), &cfg_.interpolate)) cfg_.save();
                ImGui::EndDisabled();
                hint(TX("In-between frames between the game's. Needs the Hardware renderer and the double buffer.\n"
                        "Applies the next time the game starts."));
                ImGui::BeginDisabled(cfg_.renderer != "hardware" || cfg_.draw_mode != 0);
                if (check(TX("Online: the other players' cars smooth"), &cfg_.smooth_online_cars)) cfg_.save();
                ImGui::EndDisabled();
                hint(TX("When a player's data comes late, their car carries on along its way instead of stopping, then\n"
                        "joins the game's place for it. The picture only: the race itself is the same.\n"
                        "Needs the Hardware renderer and the double buffer."));
            });
        };


        // ---- Controls: devices, steering, force feedback, the assignments
        const auto section_controls = [&] {
            // a phone: the wheel's and the gamepad's options only with one connected (its own controls are the touch ones)
            const bool wheel_shown = !kTouch || !devices.joys.empty(), feedback_shown = wheel_shown || pad;
            Controls &c = cfg_.controls;
            ImGui::Spacing();
            columns("##controls", wide, [&] {
                ImGui::SeparatorText(TX("Devices"));
                ImGui::TextWrapped(TX("Gamepad: %s"), pad ? SDL_GetGamepadName(pad) : TX("none connected"));
                std::string joys;
                for (SDL_Joystick *j : devices.joys) {
                    const char *n = SDL_GetJoystickName(j);
                    joys += (joys.empty() ? "" : ", ") + std::string(n ? n : "joystick");
                }
                ImGui::TextWrapped(TX("Wheels and joysticks: %s"), joys.empty() ? TX("none found") : joys.c_str());
                ImGui::Spacing();
                if (check(TX("Show the controls' help"), &cfg_.controls_help)) cfg_.save();
#ifdef M2_TOUCH
                hint(TX("Each touch control's name beside it in a race's first seconds. On for the first 3 races, then off; "
                        "ticked again, it stays on."));
#else
                hint(TX("At a race's start, the keys (or the gamepad's buttons) and what each does. On for the first 3 races, "
                        "then off; ticked again, it stays on."));
#endif
                ImGui::Spacing();
                // live meters
                const bool *keys = SDL_GetKeyboardState(nullptr);
                const float steer = c.value(SteerRight, keys, devices) - c.value(SteerLeft, keys, devices);
                char label[32];
                std::snprintf(label, sizeof label, "%+.2f", c.steer_invert ? -steer : steer);
                ImGui::TextUnformatted(TX("Steering"));
                ImGui::ProgressBar(0.5f + 0.5f * (c.steer_invert ? -steer : steer), {-FLT_MIN, 0}, label);
                ImGui::TextUnformatted(TX("Accelerator"));
                ImGui::ProgressBar(c.value(Accelerate, keys, devices), {-FLT_MIN, 0});
                ImGui::TextUnformatted(TX("Brake pedal"));
                ImGui::ProgressBar(c.value(Brake, keys, devices), {-FLT_MIN, 0});
            }, [&] {
                ImGui::SeparatorText(TX("Steering"));
                ImGui::TextUnformatted(TX("Dead zone"));
                if (slider_float("##deadzone", &c.deadzone, 0.0f, 0.4f, "%.2f")) cfg_.save();
                if (check(TX("Invert steering"), &c.steer_invert)) cfg_.save();
                if (wheel_shown) {
                ImGui::TextUnformatted(TX("Wheel dead zone (experimental)"));
                if (slider_float("##joy_deadzone", &c.joy_deadzone, 0.0f, 0.4f, "%.2f")) cfg_.save();
                int wheel_sensitivity = int(c.wheel_sensitivity * 100.0f + 0.5f);
                if (slider(TX("Wheel sensitivity"), "##wheel_sensitivity", &wheel_sensitivity, 25, 300, "%d%%")) {
                    c.wheel_sensitivity = float(wheel_sensitivity) / 100.0f;
                    cfg_.save();
                }
                hint(TX("100 %%: linear. Lower: gentler near the centre. Higher: sharper.\n"
                        "Only for the steering axis of a wheel or joystick; full lock is kept."));
                }
                int pad_sensitivity = int(c.pad_steer_sensitivity * 100.0f + 0.5f);
                if (slider(TX("Stick sensitivity (gamepad)"), "##pad_sensitivity", &pad_sensitivity, 25, 100, "%d%%")) {
                    c.pad_steer_sensitivity = float(pad_sensitivity) / 100.0f;
                    cfg_.save();
                }
                int pad_speed = int(c.pad_steer_speed * 100.0f + 0.5f);
                if (slider(TX("Steering speed (gamepad)"), "##pad_speed", &pad_speed, 2, 100,
                           pad_speed >= 100 ? TX("Immediate") : "%d%%")) {
                    c.pad_steer_speed = float(pad_speed) / 100.0f;
                    cfg_.save();
                }
                hint(TX("Gamepad stick only. Sensitivity: lower, gentler near the centre (full lock kept).\n"
                        "Speed: how fast the game's wheel follows the stick, per frame (100 %%: at once)."));
            });

            ImGui::Spacing();
            if (feedback_shown) columns("##feedback", wide, [&] {
                ImGui::SeparatorText(TX("Force feedback"));
                int ffb = int(cfg_.ffb_strength * 100.0f + 0.5f);
                if (slider(TX("Force feedback (experimental)"), "##ffb", &ffb, 0, 100, ffb ? "%d%%" : TX("Off"))) {
                    cfg_.ffb_strength = float(ffb) / 100.0f;
                    cfg_.save();
                }
                if (check(TX("Invert the force"), &cfg_.ffb_invert)) cfg_.save();
                if (!kTouch) { // the log: a PC's logs folder
                    ImGui::SameLine();
                    if (check(TX("Force feedback log"), &cfg_.ffb_log)) cfg_.save();
                }
#if defined(__linux__) && !defined(__ANDROID__) // for Linux drivers without a spring effect (the kernel's Logitech driver)
                if (check(TX("Centring computed by the game"), &cfg_.ffb_centring_override)) cfg_.save();
                tip(TX("For a wheel that kicks on impacts but does not recentre in bends: its\n"
                                         "Linux driver has no spring effect (the log's first line says \"spring no\").\n"
                                         "The game's recentring is then computed here from the wheel's position and\n"
                                         "sent as a constant force. Leave unchecked if the wheel already recentres."));
#endif
            }, [&] {
                hint(TX("The cabinet wheel's motor (recentring, resistance, wheel pulling), on the device assigned to steering; a gamepad rumbles when the car is pushed. Currently: %s.\n"
                        "Tested on a gamepad (rumble); wheels not yet tested on real hardware: feedback welcome.\n"
                        "The log goes to the game's log, in the logs folder (Settings > Advanced > Game > Logs)."), ffb_device_);
#if !defined(_WIN32) && !defined(__ANDROID__) // SDL's own Logitech driver is off on Windows already (a phone: none)
                if (check(TX("Legacy Logitech wheel support (restart the game)"), &cfg_.legacy_logitech_wheels)) cfg_.save();
                hint(TX("Logitech wheels through the system driver: needed for a wheel that is listed but does nothing when assigned (the original Driving Force). Unchecked: SDL's driver, which gives force feedback to recent wheels under macOS. After a change, restart and assign the wheel's controls again."));
#endif
            });

            ImGui::Spacing();
            if (!feedback_shown) { // a phone with no gamepad nor wheel: only the reset
                if (ImGui::Button(TX("Reset the default settings"), {0, button_h})) {
                    c.set_defaults();
                    cfg_.save();
                }
                return;
            }
            ImGui::SeparatorText(TX("Assignments"));
            hint(TX("Triggers, sticks, wheels and pedals are analogue. To assign a wheel or pedal axis, click its button, then turn the wheel or press the pedal as far as you want full lock or full travel, and let go: that sets its range."));
            if (ImGui::BeginTable("binds", kTouch ? 3 : 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                              ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn(TX("Control"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
                if (!kTouch) ImGui::TableSetupColumn(TX("Keyboard"), ImGuiTableColumnFlags_WidthStretch, 1.0f); // a phone: no keyboard
                ImGui::TableSetupColumn(TX("Gamepad"), ImGuiTableColumnFlags_WidthStretch, 1.4f);
                ImGui::TableSetupColumn(TX("Wheel / joystick (experimental)"), ImGuiTableColumnFlags_WidthStretch, 1.8f);
                ImGui::TableHeadersRow();
                // a button filling its cell, but for a small "clear" beside it
                auto cell_button = [&](const char *text, const char *clear_id, bool &clear) {
                    const float clear_w = ImGui::CalcTextSize(TX("clear")).x + ImGui::GetStyle().FramePadding.x * 2;
                    const bool pressed = ImGui::Button(text, {std::max(40.f, ImGui::GetContentRegionAvail().x - clear_w -
                                                                                  ImGui::GetStyle().ItemSpacing.x), 0});
                    ImGui::SameLine();
                    clear = ImGui::SmallButton(clear_id);
                    return pressed;
                };
                for (int a = 0; a < kNumActions; a++) {
                    ImGui::PushID(a);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(action_name(Action(a)));
                    if (!kTouch) {
                        ImGui::TableNextColumn();
                        const bool cap_key = capture_action_ == a && capture_kind_ == CaptureKey;
                        const char *kn = c.bind[a].key == SDL_SCANCODE_UNKNOWN ? "-" : SDL_GetScancodeName(c.bind[a].key);
                        if (ImGui::Button(cap_key ? TX("Press a key...") : kn, {-FLT_MIN, 0})) start_capture(a, CaptureKey, devices);
                    }
                    ImGui::TableNextColumn();
                    const bool cap_pad = capture_action_ == a && capture_kind_ == CapturePad;
                    const std::string pn = cap_pad ? TX("Press or move...") : c.bind[a].pad.describe();
                    bool clear = false;
                    if (cell_button(pn.c_str(), TX("clear"), clear)) start_capture(a, CapturePad, devices);
                    if (clear) {
                        c.bind[a].pad = PadInput{};
                        cfg_.save();
                    }
                    ImGui::TableNextColumn();
                    const bool cap_joy = capture_action_ == a && capture_kind_ == CaptureJoy;
                    const std::string jn = !cap_joy ? c.bind[a].joy.describe(devices)
                                           : joy_tracking_ ? TX("As far as wanted, then let go...")
                                                           : TX("Press, or move all the way and let go...");
                    if (cell_button(jn.c_str(), TX("clear##joy"), clear)) start_capture(a, CaptureJoy, devices);
                    if (clear) {
                        c.bind[a].joy = JoyInput{};
                        cfg_.save();
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            if (!kTouch) hint(TX("Esc cancels an assignment; Backspace clears a key."));
            if (ImGui::Button(TX("Reset the default settings"), {0, button_h})) {
                c.set_defaults();
                cfg_.save();
            }
        };

        // ---- Sound
        const auto section_sound = [&] {
            ImGui::Spacing();
            auto percent = [&](const char *label, const char *id, float &value) { // a 0..1 setting as 0-100%
                int v = int(value * 100.0f + 0.5f);
                if (slider(label, id, &v, 0, 100, "%d%%")) {
                    value = float(v) / 100.0f;
                    cfg_.save();
                }
            };
            columns("##sound", wide, [&] {
                ImGui::SeparatorText(TX("Volume"));
                percent(TX("Volume"), "##volume", cfg_.volume);
                if (check(TX("Mute"), &cfg_.mute)) cfg_.save();
                ImGui::Spacing();
                percent(TX("Music"), "##music", cfg_.music_volume);
                percent(TX("Effects"), "##effects", cfg_.effects_volume);
                hint(TX("The balance between the music and everything else (engine, skids, impacts).\n"
                        "100 %% and 100 %%: the cabinet sound board's mix."));
            }, [&] {
                ImGui::SeparatorText(TX("Engine"));
                if (check(TX("Native sound (experimental, reset)"), &cfg_.native_audio)) cfg_.save();
                hint(TX("Native sequencer and mixer; the reference sound stays available for comparison."));
            });
        };

        // ---- Main: what is changed most (also from the race, Esc): the
        // picture's format and quality, the cars' look, the AI textures, the
        // volume. Everything, these included, is under Advanced.
        const auto section_main = [&] {
            ImGui::Spacing();
            if (kTouch && neon_look) { // a phone: the language here, its header has only the title and Back
                language_combo(0);
                ImGui::Spacing();
            }
            columns("##main", wide, [&] {
                ImGui::SeparatorText(TX("Picture"));
                const char *aspects[] = {TX("Arcade 4:3 (the original cabinet)"), TX("Automatic"), "16:10", "16:9",
                                         TX("21:9 (ultrawide)")};
                static const char *aspect_ids[] = {"4:3", "", "16:10", "16:9", "21:9"};
                int aspect = 1;
                for (int i = 0; i < 5; i++)
                    if (cfg_.aspect == aspect_ids[i]) aspect = i;
                if (combo(TX("Picture format"), "##main_aspect", &aspect, aspects, 5)) {
                    cfg_.aspect = aspect_ids[aspect];
                    cfg_.save();
                }
                if (!kTouch && check(TX("Fullscreen"), &cfg_.fullscreen)) { // a phone's game fills its screen
                    SDL_SetWindowFullscreen(window_, cfg_.fullscreen);
                    cfg_.save();
                }
                ImGui::Spacing();
                ImGui::SeparatorText(TX("Image quality"));
                if (ImGui::Button(TX("Detect automatically"), ImVec2(-FLT_MIN, 0))) quality_request_ = true;
                hint(TX("Measures what the graphics card can draw, in a few seconds, and recommends a level."));
                if (ImGui::Button(TX("Maximum quality (graphics card)"), ImVec2(-FLT_MIN, 0))) {
#ifdef M2_TOUCH
                    app::apply_quality_phone(cfg_, app::QualityLevel::Maximum); // a phone's Maximum (app/quality.h)
#else
                    cfg_.renderer = "hardware";
#ifdef __APPLE__
                    cfg_.supersampling = 4;
#else
                    cfg_.supersampling = app::Config::kNativeResolution;
#endif
                    cfg_.msaa = 4;
                    cfg_.aniso = 16;
                    cfg_.smooth_cars = cfg_.car_reflections = cfg_.sharp_car_textures = cfg_.car_shadows = true;
                    cfg_.smooth_2d = cfg_.scenery_3d = cfg_.cars_near_model = true; // as the Maximum level (app/quality.h)
#endif
                    cfg_.save();
                }
                hint(TX("Each option on its own: Advanced, Enhancements."));
            }, [&] {
                ImGui::SeparatorText(TX("Cars"));
                ImGui::BeginDisabled(cfg_.renderer != "hardware");
                if (check(TX("Car shadows"), &cfg_.car_shadows)) cfg_.save();
                if (check(TX("Paint reflections"), &cfg_.car_reflections)) cfg_.save();
                ImGui::BeginDisabled(cfg_.draw_mode != 0);
                if (check(TX("Online: the other players' cars smooth"), &cfg_.smooth_online_cars)) cfg_.save();
                ImGui::EndDisabled();
#ifndef M2_MOBILE
                {
                    std::error_code ec;
                    if (std::filesystem::exists(std::filesystem::u8path(HiresMaker::pack_path()), ec) &&
                        check(TX("Use the high-resolution textures"), &cfg_.hires_textures))
                        cfg_.save();
                }
#endif
                ImGui::EndDisabled();
                if (cfg_.renderer != "hardware") hint(TX("Needs the Hardware renderer (Advanced, Display)."));
                ImGui::Spacing();
                ImGui::SeparatorText(TX("Sound"));
                int v = int(cfg_.volume * 100.0f + 0.5f);
                if (slider(TX("Volume"), "##main_volume", &v, 0, 100, "%d%%")) {
                    cfg_.volume = float(v) / 100.0f;
                    cfg_.save();
                }
                if (check(TX("Mute"), &cfg_.mute)) cfg_.save();
            });
        };
        // an Advanced section, closed at first (M2_CAPTURE_SETTINGS_SECTION=N opens section N, for a capture)
        static int open_section = [] {
            const char *v = std::getenv("M2_CAPTURE_SETTINGS_SECTION");
            return v && *v ? std::atoi(v) : -1;
        }();
        int section_index = 0;
        const auto section = [&](const char *title, const auto &body) {
            const int index = section_index++;
            if (kTouch) { // a phone: a list of large buttons, each opening its section as a screen of its own
                if (index == open_section) advanced_open_ = index, open_section = -1;
                if (advanced_open_ < 0) { // a row with its title at the left and an arrow at the right
                    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {0.03f, 0.5f});
                    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
                    if (ImGui::Button(title, {-FLT_MIN, button_h * 1.25f})) advanced_open_ = index, ImGui::SetScrollY(0);
                    ImGui::PopStyleColor();
                    ImGui::PopStyleVar();
                    const ImVec2 r1 = ImGui::GetItemRectMax(), r0 = ImGui::GetItemRectMin();
                    const float cy = (r0.y + r1.y) * 0.5f, cx = r1.x - 30 * scale, k = 8 * scale;
                    ImGui::GetWindowDrawList()->AddPolyline(std::array<ImVec2, 3>{ImVec2(cx - k * 0.5f, cy - k), ImVec2(cx + k * 0.5f, cy),
                                                                                  ImVec2(cx - k * 0.5f, cy + k)}.data(), 3,
                                                            ImGui::GetColorU32(ImGuiCol_CheckMark), ImDrawFlags_None, 3 * scale);
                } else if (advanced_open_ == index) {
                    char label[160];
                    std::snprintf(label, sizeof label, "<   %s", TX("Advanced"));
                    if (ImGui::Button(label, {0, 0})) advanced_open_ = -1, ImGui::SetScrollY(0);
                    ImGui::SameLine();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(title);
                    body();
                }
                return;
            }
            if (index == open_section) ImGui::SetNextItemOpen(true), open_section = -1;
            if (ImGui::CollapsingHeader(title)) {
                ImGui::Indent(8.f * scale);
                body();
                ImGui::Unindent(8.f * scale);
                ImGui::Spacing();
            }
        };
        // a phone: a tab's contents in a child of their own under the fixed tabs, scrolled by a finger
        const auto tab_content = [&](const auto &body) {
            if (!kTouch) return body();
            ImGui::BeginChild("##tab_content", {0, 0});
            ImGui::PushTextWrapPos(0.0f);
            body();
            ImGui::PopTextWrapPos();
            touch_scroll_window(settings_scroll_);
            ImGui::EndChild();
        };
        if (ImGui::BeginTabItem(TX("Main"), nullptr, tab_flags(0))) {
            tab_content([&] {
#ifdef M2_TOUCH
                if (!from_home) section_game(); // the cabinet launcher (no home): the ROM set and Start game first
#endif
                section_main();
            });
            ImGui::EndTabItem();
        }
#ifndef M2_MOBILE
        // always: with no car yet, the game's own card and the import
        if (ImGui::BeginTabItem(TX("Cars"), nullptr, tab_flags(7))) {
            tab_content([&] { draw_cars_tab(scale); });
            ImGui::EndTabItem();
        }
#endif
        if (ImGui::BeginTabItem(TX("Controls"), nullptr, tab_flags(4))) {
            tab_content([&] { section_controls(); });
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(TX("Advanced"), nullptr, tab_flags(8))) {
            tab_content([&] {
                ImGui::Spacing();
#ifndef M2_MOBILE
                section(TX("Game"), section_game);
#endif
                section(TX("Display"), section_display);
                section(TX("Enhancements"), section_enhancements);
                section(TX("Sound"), section_sound);
#ifndef M2_MOBILE
                section(TX("AI textures"), [&] { draw_hires_tab(scale); });
#endif
            });
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
        open_tab = -1;
    }
    ImGui::PopTextWrapPos();
    ImGui::EndChild();
#ifndef M2_MOBILE
    if (neon_look && !kTouch) { // Back, as on the room's settings: at the panel's foot, on the right
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float right = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - ImGui::GetStyle().WindowPadding.x;
        const float back_w = 180 * scale;
        if (neon::main_button(ImGui::GetWindowDrawList(), body_font_, scale, TX("Back"), {right - back_w, at.y + 12 * scale},
                              {right, at.y + 76 * scale}, false, 28))
            result = Back;
    }
#endif
    ImGui::End();
#ifndef M2_MOBILE
    ImGui::PopStyleVar(5);
    ImGui::PopFont();
    ImGui::PopStyleVar(neon_vars);
    ImGui::PopStyleColor(neon_colors);
#endif
    if (result == Back) advanced_open_ = -1; // the next opening starts at the Advanced list
    return result;
}

} // namespace app
