#include "builder/ui.h"

#include "app/i18n.h"
#include "app/i18n_mark.h"
#include "app/neon_ui.h"
#include "builder/fsutil.h"
#include "builder/proc.h"
#include "builder/tools.h"

#include "imgui.h"
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace builder {

namespace {

using namespace app::neon;

// The canvas everything is laid out on, scaled to fit the window.
constexpr float kW = 1280, kH = 900;
constexpr float kLeft = 56, kColumn = 600;         // the form
constexpr float kPanelX = 700, kPanelR = 1228;     // the progress panel
constexpr float kTop = 34, kPanelBottom = 842;

// A path as the system writes it (backslashes on Windows).
std::string shown(std::string path) {
#ifdef _WIN32
    for (char &c : path)
        if (c == '/') c = '\\';
#endif
    return path;
}

#ifdef _WIN32
constexpr const char *kSystem = "Windows";
constexpr const char *kExe = ".exe";
#elif defined(__APPLE__)
constexpr const char *kSystem = "macOS";
constexpr const char *kExe = "";
#else
constexpr const char *kSystem = "Linux";
constexpr const char *kExe = "";
#endif

constexpr const char *kAndroidPackage = "com.boucydesigns.daytona";
const char *const kNoPhone = TXN("No phone connected: the APK is in its folder. Connect one and press Install on the phone.");
constexpr int kPcGb = 3, kAndroidGb = 9; // what a first build takes on disk (measured: tools, source, build, the game)

// The home screen's colours.
const ImVec4 kNeonBlue(0.25f, 0.70f, 1, 1), kNeonRed(1, 0.22f, 0.25f, 1);
ImU32 white() { return rgba(0.97f, 0.98f, 1); }
ImU32 muted() { return rgba(0.70f, 0.78f, 0.90f); }
ImU32 green() { return rgba(0.25f, 0.88f, 0.48f); }
ImU32 amber() { return rgba(1, 0.80f, 0.28f); }
ImU32 alarm() { return rgba(1, 0.42f, 0.38f); }
ImU32 cyan() { return rgba(0.38f, 0.80f, 1); }

std::string printf_string(const char *format, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, format);
    std::vsnprintf(buf, sizeof buf, format, ap);
    va_end(ap);
    return buf;
}

// A key's translation with its %s filled (the step failures: job.h).
std::string translated(const std::string &key, const std::string &arg) { return format_message(TX(key.c_str()), arg); }

std::string gigabytes(int64_t bytes) { return printf_string("%.1f GB", double(bytes) / double(1ll << 30)); }

std::string duration(double s) {
    if (s < 1) return "";
    const int t = (int)std::lround(s);
    return t >= 60 ? printf_string("%d min %02d s", t / 60, t % 60) : printf_string("%d s", t);
}

std::string adb_path(const Layout &l) { return join(l.sdk, std::string("platform-tools/adb") + kExe); }

std::vector<std::pair<std::string, std::string>> adb_env(const Layout &l) {
    return {{"ANDROID_USER_HOME", join(l.android, "user-home")}, {"HOME", join(l.android, "user-home")}};
}

// Tags lean forward like the type (the home screen's slabs).
void slab(ImDrawList *d, ImVec2 a, ImVec2 b, ImU32 top, ImU32 bottom) {
    const float k = (b.y - a.y) * 0.24f;
    const ImVec2 p[] = {{a.x + k, a.y}, {b.x, a.y}, {b.x - k, b.y}, {a.x, b.y}};
    const int first = d->VtxBuffer.Size;
    d->AddConvexPolyFilled(p, 4, top);
    if (top != bottom) ImGui::ShadeVertsLinearColorGradientKeepAlpha(d, first, d->VtxBuffer.Size, a, {a.x, b.y}, top, bottom);
}

void streak(ImDrawList *d, ImVec2 a, ImVec2 b, ImVec4 c, float strength, float u) {
    for (int i = 4; i >= 1; --i)
        d->AddLine(a, b, ImGui::GetColorU32({c.x, c.y, c.z, strength * 0.12f * (1.f - (i - 1) / 4.f)}), (2 + i * 4.f) * u);
    d->AddLine(a, b, ImGui::GetColorU32({std::min(1.f, c.x + 0.4f), std::min(1.f, c.y + 0.3f), 1, strength}), 1.6f * u);
}

// Icons, drawn in an s x s box around c.
void monitor(ImDrawList *d, ImVec2 c, float s, ImU32 col) {
    d->AddRect({c.x - s * 0.42f, c.y - s * 0.34f}, {c.x + s * 0.42f, c.y + s * 0.18f}, col, s * 0.06f, 0, s * 0.08f);
    d->AddLine({c.x, c.y + s * 0.18f}, {c.x, c.y + s * 0.34f}, col, s * 0.08f);
    d->AddLine({c.x - s * 0.22f, c.y + s * 0.36f}, {c.x + s * 0.22f, c.y + s * 0.36f}, col, s * 0.08f);
}

void phone(ImDrawList *d, ImVec2 c, float s, ImU32 col) {
    d->AddRect({c.x - s * 0.23f, c.y - s * 0.42f}, {c.x + s * 0.23f, c.y + s * 0.42f}, col, s * 0.1f, 0, s * 0.08f);
    d->AddCircleFilled({c.x, c.y + s * 0.3f}, s * 0.05f, col, 10);
}

void check(ImDrawList *d, ImVec2 c, float r, ImU32 col, float t) {
    const ImVec2 p[] = {{c.x - r * 0.5f, c.y + r * 0.02f}, {c.x - r * 0.12f, c.y + r * 0.4f}, {c.x + r * 0.52f, c.y - r * 0.38f}};
    d->AddPolyline(p, 3, col, 0, t);
}

// A step's mark: done, running (a turning arc), failed, not run yet.
void mark(ImDrawList *d, ImVec2 c, float r, StepState st, float u) {
    switch (st) {
    case StepState::Done:
        d->AddCircleFilled(c, r, rgba(0.25f, 0.88f, 0.48f), 24);
        check(d, c, r, rgba(0.02f, 0.08f, 0.05f), 2.4f * u);
        break;
    case StepState::Failed:
        d->AddCircleFilled(c, r, rgba(1, 0.42f, 0.38f), 24);
        d->AddLine({c.x - r * 0.4f, c.y - r * 0.4f}, {c.x + r * 0.4f, c.y + r * 0.4f}, rgba(0.1f, 0.02f, 0.02f), 2.4f * u);
        d->AddLine({c.x + r * 0.4f, c.y - r * 0.4f}, {c.x - r * 0.4f, c.y + r * 0.4f}, rgba(0.1f, 0.02f, 0.02f), 2.4f * u);
        break;
    case StepState::Running: {
        const float a = float(ImGui::GetTime() * 5.0);
        d->AddCircle(c, r * 0.85f, rgba(0.25f, 0.70f, 1, 0.25f), 24, 2.5f * u);
        d->PathArcTo(c, r * 0.85f, a, a + 4.2f, 20);
        d->PathStroke(rgba(0.38f, 0.80f, 1), 0, 2.8f * u);
        break;
    }
    default:
        d->AddCircle(c, r * 0.7f, rgba(0.55f, 0.65f, 0.80f, 0.6f), 24, 1.5f * u);
        break;
    }
}

} // namespace

BuilderUi::BuilderUi(SDL_Window *window, const UiOptions &options) : window_(window), opt_(options) {
    settings_.load();
    const std::string root = !opt_.root.empty() ? opt_.root : settings_.get("root", default_root());
    const std::string rom = !opt_.rom.empty() ? opt_.rom : settings_.get("rom");
    std::snprintf(root_, sizeof root_, "%s", root.c_str());
    std::snprintf(rom_, sizeof rom_, "%s", rom.c_str());
    pc_ = settings_.flag("pc", true);
    android_ = android_supported() && settings_.flag("android", false);
    bundle_ = settings_.flag("bundle", true);
    license_ = settings_.flag("android_license", false);
    check_rom();
    last_plan_ = plan();
    have_result_ = exists(layout(last_plan_).game_exe) || exists(layout(last_plan_).apk);
    source_id_ = source_id(last_plan_);
    if (opt_.start && !rom_set_.empty()) start_build();
    if (opt_.tutorial) {
        tutorial_ = true;
        poll_phone();
    }
}

BuilderUi::~BuilderUi() {
    stop_polling();
    if (job_) job_->cancel();
    if (phone_job_) phone_job_->cancel();
}

Plan BuilderUi::plan() const {
    Plan p;
    p.root = root_;
    p.rom = rom_;
    p.source_dir = opt_.source.dir;
    p.source_pack = opt_.source.file;
    p.pack_offset = opt_.source.offset;
    p.pack_size = opt_.source.size;
    p.version = opt_.version;
    p.commit = opt_.commit;
    p.pc = pc_;
    p.android = android_;
    p.bundle = bundle_;
    p.android_license = license_;
    p.jobs = default_jobs();
    return p;
}

void BuilderUi::save() {
    settings_.set("root", root_);
    settings_.set("rom", rom_);
    settings_.set_flag("pc", pc_);
    settings_.set_flag("android", android_);
    settings_.set_flag("bundle", bundle_);
    settings_.set_flag("android_license", license_);
    settings_.set("language", app::i18n::current());
    settings_.save();
}

bool BuilderUi::busy() const { return (job_ && job_->running()) || (phone_job_ && phone_job_->running()) || tutorial_; }

void BuilderUi::check_rom() {
    if (checked_rom_ == rom_) return;
    checked_rom_ = rom_;
    rom_set_.clear();
    rom_problem_.clear();
    if (!*rom_) return;
    if (!exists(rom_)) {
        rom_problem_ = TX("The file is not there.");
        return;
    }
    rom_set_ = identify_rom(rom_, rom_problem_);
}

void BuilderUi::refresh_installed() {
    if (!installed_stale_ && installed_root_ == root_) return;
    installed_stale_ = false;
    installed_root_ = root_;
    have_installed_ = read_installed(root_, installed_);
    const Layout l = layout(plan());
    earlier_game_ = !have_installed_ && (exists(l.game_exe) || exists(l.apk));
}

bool BuilderUi::updating() const {
    if (job_ && job_->running()) return false;
    return have_installed_ ? installed_.id != source_id_ : earlier_game_;
}

void BuilderUi::start_build() {
    save();
    last_plan_ = plan();
    const Layout l = layout(last_plan_);
    make_dirs(l.logs);
    job_ = std::make_unique<Job>();
    add_steps(*job_, last_plan_);
    log_.clear();
    log_seen_ = 0;
    message_.clear();
    have_result_ = false;
    auto_tried_ = false;
    phone_job_.reset();
    job_->start(join(l.logs, "builder.log"));
}

// --- drawing helpers ---------------------------------------------------------

float BuilderUi::text(ImFont *font, float size, float x, float y, ImU32 colour, const std::string &s, float wrap) const {
    dl_->AddText(font, size * u_, at(x, y), colour, s.c_str(), nullptr, wrap > 0 ? wrap * u_ : 0.f);
    return font->CalcTextSizeA(size * u_, FLT_MAX, wrap > 0 ? wrap * u_ : 0.f, s.c_str()).y / u_;
}

bool BuilderUi::tick(const char *id, const char *label, float x, float y, float width, bool &value) {
    const float box = 22;
    const float label_h = bold_->CalcTextSizeA(15 * u_, FLT_MAX, (width - box - 12) * u_, label).y / u_;
    const float h = std::max(box, label_h);
    const Hit hit_ = hit(id, at(x, y), at(x + width, y + h));
    if (hit_.clicked) value = !value;
    const ImVec2 a = at(x, y), b = at(x + box, y + box);
    const auto shape = rounded(a, b, 0, 5 * u_);
    if (value) {
        fill(dl_, shape, rgba(0.35f, 0.72f, 1), rgba(0.15f, 0.37f, 0.75f), a.y, b.y);
        glow(dl_, shape, kNeonBlue, 0.7f, u_);
        check(dl_, {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f}, box * 0.42f * u_, white(), 2.6f * u_);
    } else {
        fill(dl_, shape, rgba(0.02f, 0.05f, 0.12f, 0.95f), rgba(0.02f, 0.05f, 0.12f, 0.95f), a.y, b.y);
        dl_->AddPolyline(shape.data(), int(shape.size()), rgba(0.6f, 0.75f, 1, hit_.hovered ? 0.8f : 0.45f), ImDrawFlags_Closed, 1.4f * u_);
    }
    focus_ring(dl_, hit_, shape, u_);
    text(bold_, 15, x + box + 12, y + (box - 15 * 1.3f) * 0.5f + 1, white(), label, width - box - 12);
    return hit_.clicked;
}

bool BuilderUi::small_button(const char *label, float x, float y, float &width, ImVec4 colour) {
    width = measure(bold_, 14 * u_, label).x / u_ + 34;
    return outline_button(dl_, bold_, u_, label, at(x, y), at(x + width, y + 32), colour, 14);
}

bool BuilderUi::link(const char *id, const char *label, float x, float y, float size) {
    const ImVec2 wide = measure(bold_, size * u_, label);
    ImGui::SetCursorScreenPos(at(x, y));
    const bool clicked = ImGui::InvisibleButton(id, {std::max(1.f, wide.x), std::max(1.f, wide.y)});
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    dl_->AddText(bold_, size * u_, at(x, y), hovered ? rgba(0.6f, 0.88f, 1) : cyan(), label);
    dl_->AddLine({at(x, y).x, at(x, y).y + wide.y}, {at(x, y).x + wide.x, at(x, y).y + wide.y}, rgba(0.38f, 0.80f, 1, hovered ? 0.9f : 0.4f),
                 1 * u_);
    return clicked;
}

// --- the screen ----------------------------------------------------------------

void BuilderUi::draw() {
    { // the dialogs' answers
        std::lock_guard<std::mutex> lock(dialog_mutex_);
        if (picked_rom_) std::snprintf(rom_, sizeof rom_, "%s", picked_rom_->c_str()), picked_rom_.reset();
        if (picked_root_) std::snprintf(root_, sizeof root_, "%s", picked_root_->c_str()), picked_root_.reset();
    }
    check_rom();
    if (job_) {
        std::vector<std::string> fresh;
        log_seen_ = job_->log_lines(log_seen_, fresh);
        log_.insert(log_.end(), fresh.begin(), fresh.end());
        if (job_->finished() && !have_result_ && job_->succeeded()) have_result_ = true, installed_stale_ = true, save();
        // An APK made, a phone connected: it goes on the phone at once.
        if (job_->succeeded() && !auto_tried_) {
            auto_tried_ = true;
            const Layout l = layout(last_plan_);
            if (last_plan_.android && exists(l.apk) && exists(adb_path(l))) start_phone_install(true);
        }
    }

    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float w = vp->WorkSize.x, h = vp->WorkSize.y;
    u_ = std::min(w / kW, h / kH);
    origin_ = {vp->WorkPos.x + (w - kW * u_) * 0.5f, vp->WorkPos.y + (h - kH * u_) * 0.5f};
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##builder", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    dl_ = ImGui::GetWindowDrawList();
    draw_background(w, h);
    draw_header();

    const bool running = job_ && job_->running();
    ImGui::BeginDisabled(running);
    float y = 178;
    y = draw_rom(y);
    y = draw_targets(y);
    if (android_) y = draw_android_options(y);
    y = draw_folder(y);
    ImGui::EndDisabled();
    draw_build(y);

    draw_panel();
    draw_bottom_bar();
    ImGui::End();
    if (tutorial_) draw_tutorial();
}

void BuilderUi::draw_background(float w, float h) {
    const ImVec2 p0 = ImGui::GetMainViewport()->WorkPos, p1 = {p0.x + w, p0.y + h};
    dl_->AddRectFilledMultiColor(p0, p1, rgba(0.03f, 0.07f, 0.17f), rgba(0.09f, 0.08f, 0.20f), rgba(0.02f, 0.04f, 0.10f),
                                 rgba(0.01f, 0.03f, 0.08f));
    // a sunset low on the right, behind the panel
    const ImVec2 sun = at(1080, 250);
    for (int i = 10; i >= 1; --i)
        dl_->AddCircleFilled(sun, (40 + i * 36) * u_, rgba(1, 0.55f, 0.18f, 0.018f + 0.004f * (10 - i)), 64);
    dl_->AddCircleFilled(sun, 44 * u_, rgba(1, 0.86f, 0.55f, 0.18f), 48);
    // a track running to the horizon, in lines
    const float horizon = 560;
    for (int i = -9; i <= 9; ++i) {
        const ImVec2 far = at(960 + i * 14, horizon), near = at(960 + i * 150, kH);
        dl_->AddLine(far, near, rgba(0.35f, 0.65f, 1, 0.05f), 1.2f * u_);
    }
    for (int j = 0; j < 7; ++j) {
        const float t = std::pow(j / 7.f, 2.f), yy = horizon + (kH - horizon) * t;
        dl_->AddLine({p0.x, at(0, yy).y}, {p1.x, at(0, yy).y}, rgba(0.35f, 0.65f, 1, 0.035f), 1 * u_);
    }
    // the form's shade, and neon on the screen's edges
    dl_->AddRectFilledMultiColor(p0, {at(kLeft + kColumn + 140, 0).x, p1.y}, rgba(0.02f, 0.05f, 0.13f, 0.75f),
                                 rgba(0.02f, 0.05f, 0.13f, 0), rgba(0.02f, 0.05f, 0.13f, 0), rgba(0.02f, 0.05f, 0.13f, 0.75f));
    for (int i = 0; i < 3; ++i) {
        const float x = i * 10.f;
        streak(dl_, at(x - 30, kH * (0.98f - i * 0.04f)), at(x + 70 + i * 26, kH * (0.30f - i * 0.12f)), kNeonBlue, 0.55f - i * 0.15f, u_);
    }
    streak(dl_, {p1.x - 150 * u_, p0.y}, {p1.x, p0.y + 120 * u_}, kNeonRed, 0.35f, u_);
    streak(dl_, {p1.x - 70 * u_, p1.y}, {p1.x + 10 * u_, p1.y - 170 * u_}, kNeonRed, 0.5f, u_);
}

void BuilderUi::draw_header() {
    const float time = float(ImGui::GetTime());
    { // the tag line, a red-white-blue chevron run
        const ImU32 chevrons[] = {rgba(0.93f, 0.22f, 0.20f), white(), rgba(0.22f, 0.58f, 1)};
        for (int i = 0; i < 3; ++i) slab(dl_, at(kLeft + i * 11, kTop - 1), at(kLeft + i * 11 + 8, kTop + 12), chevrons[i], chevrons[i]);
        dl_->AddText(bold_, 14 * u_, at(kLeft + 42, kTop - 3), muted(), "D A Y T O N A    R E B O R N");
    }
    { // the title, white into gold over a hard shadow, a checkered flag off its end
        const float size = 84 * u_;
        const char *title = "DAYTONA";
        const ImVec2 p = at(kLeft - 3, kTop + 12);
        const ImVec2 wide = measure(display_, size, title);
        const float cell = 10 * u_;
        for (int i = 0; i < 6; ++i)
            for (int j = 0; j < 6; ++j) {
                if ((i + j) % 2) continue;
                const float wave = std::sin(time * 2.2f + i * 0.7f) * 3 * u_;
                const float x = p.x + wide.x + 4 * u_ + i * cell + j * cell * 0.25f, y = p.y + 11 * u_ + j * cell + wave - i * 2 * u_;
                const float fade = 0.85f * (1 - i / 6.f);
                dl_->AddQuadFilled({x, y}, {x + cell, y - cell * 0.12f}, {x + cell * 1.25f, y + cell * 0.9f}, {x + cell * 0.25f, y + cell},
                                   rgba(0.92f, 0.94f, 1, fade));
            }
        italic(dl_, display_, size, {p.x + 5 * u_, p.y + 5 * u_}, rgba(0.02f, 0.04f, 0.10f, 0.75f), title);
        italic(dl_, display_, size, p, white(), title, 0.2f, rgba(1, 0.80f, 0.32f));
    }
    { // "BUILDER" on a red tag
        const char *tag = "B U I L D E R";
        const float size = 15 * u_;
        const ImVec2 wide = measure(bold_, size, tag);
        const ImVec2 a = at(kLeft, kTop + 108);
        const ImVec2 b = {a.x + wide.x + 46 * u_, a.y + 27 * u_};
        slab(dl_, a, b, rgba(0.95f, 0.25f, 0.22f), rgba(0.78f, 0.12f, 0.14f));
        for (int i = 0; i < 3; ++i) slab(dl_, {b.x + (4 + i * 11) * u_, a.y}, {b.x + (11 + i * 11) * u_, b.y}, rgba(1, 0.83f, 0.20f),
                                         rgba(1, 0.52f, 0.13f));
        italic(dl_, bold_, size, {a.x + 22 * u_, a.y + (27 * u_ - size) * 0.5f}, white(), tag, 0.12f);
    }
}

// A section's title: its number in a ring, the title in italics, a neon rule.
float BuilderUi::draw_section(float y, int number, const char *title, const std::string &note, ImU32 note_colour) {
    const ImVec2 c = at(kLeft + 13, y + 13);
    dl_->AddCircleFilled(c, 13 * u_, rgba(0.02f, 0.06f, 0.15f, 0.95f), 28);
    dl_->AddCircle(c, 13 * u_, cyan(), 28, 1.8f * u_);
    const std::string n = std::to_string(number);
    const ImVec2 nw = measure(bold_, 15 * u_, n.c_str());
    dl_->AddText(bold_, 15 * u_, {c.x - nw.x * 0.5f, c.y - nw.y * 0.5f}, white(), n.c_str());
    const float size = 21 * u_;
    italic(dl_, display_, size, at(kLeft + 36, y + 13 - 21 * 0.62f), white(), title, 0.16f);
    const float x = kLeft + 36 + measure(display_, size, title).x / u_ + 16;
    float end = kLeft + kColumn;
    if (!note.empty()) { // a note at the rule's end (the folder's free space)
        const float ns = fit(regular_, 14 * u_, note.c_str(), (end - x - 30) * u_) / u_;
        const float nw = measure(regular_, ns * u_, note.c_str()).x / u_;
        text(regular_, ns, end - nw, y + 13 - ns * 0.65f, note_colour, note);
        end -= nw + 14;
    }
    if (end > x) dl_->AddRectFilledMultiColor(at(x, y + 13), at(end, y + 15), rgba(0.25f, 0.70f, 1, 0.75f), rgba(0.25f, 0.70f, 1, 0.05f),
                                 rgba(0.25f, 0.70f, 1, 0.05f), rgba(0.25f, 0.70f, 1, 0.75f));
    return y + 36;
}

float BuilderUi::draw_rom(float y) {
    y = draw_section(y, 1, TX("Your ROM set"));
    const float bw = 150;
    field(dl_, regular_, u_, "##rom", rom_, sizeof rom_, at(kLeft, y), at(kLeft + kColumn - bw - 12, y + 46));
    if (!*rom_ && !ImGui::IsItemActive())
        text(regular_, 17, kLeft + 16, y + 12, rgba(0.70f, 0.78f, 0.90f, 0.55f), TX("daytona.zip: MAME's \"daytona\" set (Revision A, 1994)"));
    if (blue_button(dl_, bold_, u_, "##choose_rom", TX("Choose..."), at(kLeft + kColumn - bw, y), at(kLeft + kColumn, y + 46), 0, 18)) {
        static const SDL_DialogFileFilter filters[] = {{"ROM set (zip, 7z)", "zip;7z"}};
        SDL_ShowOpenFileDialog(
            [](void *self, const char *const *files, int) {
                if (!files || !files[0]) return;
                auto *ui = static_cast<BuilderUi *>(self);
                std::lock_guard<std::mutex> lock(ui->dialog_mutex_);
                ui->picked_rom_ = files[0];
            },
            this, window_, filters, 1, nullptr, false);
    }
    y += 58;
    std::string line;
    ImU32 colour;
    if (rom_set_ == "daytona") line = TX("Daytona USA, Revision A (MAME's \"daytona\"): every file checked."), colour = green();
    else if (rom_set_ == "daytona93")
        line = TX("This is Daytona USA Deluxe '93 (MAME's \"daytona93\"). The builder makes the game from Revision A: "
                  "choose MAME's \"daytona\" set."),
        colour = amber();
    else if (!rom_problem_.empty()) line = printf_string("%s %s", TX("Not the right ROM set:"), rom_problem_.c_str()), colour = alarm();
    else line = TX("Choose your Daytona USA ROM set. It is checked file by file before anything starts."), colour = muted();
    dl_->AddCircleFilled(at(kLeft + 6, y + 10), 4.5f * u_, colour, 12);
    return y + text(bold_, 15, kLeft + 20, y, colour, line, kColumn - 20) + 12;
}

float BuilderUi::draw_targets(float y) {
    y = draw_section(y, 2, TX("What to build"));
    const float gap = 14, tile_w = (kColumn - gap) * 0.5f, tile_h = 104, k = 10;
    const float time = float(ImGui::GetTime());
    auto tile = [&](const char *id, float x, bool &on, bool icon_phone, const char *title, const char *line, const char *chip,
                    bool enabled = true) {
        const ImVec2 a = at(x, y), b = at(x + tile_w, y + tile_h);
        const Hit hh = hit(id, a, b);
        if (hh.clicked && enabled) on = !on;
        const auto shape = rounded(a, b, k * u_, 12 * u_);
        fill(dl_, shape, on ? rgba(0.11f, 0.30f, 0.62f, 0.96f) : rgba(0.06f, 0.13f, 0.28f, 0.93f),
             on ? rgba(0.04f, 0.12f, 0.32f, 0.96f) : rgba(0.02f, 0.05f, 0.13f, 0.93f), a.y, b.y);
        ImGui::PushClipRect(a, b, true);
        for (int i = 0; i < 2; ++i) { // speed streaks across the tile
            const float x0 = a.x + tile_w * u_ * (0.52f + i * 0.2f), wd = (i ? 18.f : 46.f) * u_;
            dl_->AddQuadFilled({x0 + 60 * u_, a.y}, {x0 + 60 * u_ + wd, a.y}, {x0 - 40 * u_ + wd, b.y}, {x0 - 40 * u_, b.y},
                               rgba(0.7f, 0.85f, 1, on ? 0.07f : 0.04f));
        }
        ImGui::PopClipRect();
        if (on) glow(dl_, shape, kNeonBlue, 0.85f + 0.15f * std::sin(time * 2.f), u_);
        else dl_->AddPolyline(shape.data(), int(shape.size()), rgba(0.55f, 0.72f, 1, hh.hovered ? 0.6f : 0.35f), ImDrawFlags_Closed, 1.3f * u_);
        focus_ring(dl_, hh, shape, u_);
        // the icon's badge
        const ImVec2 badge = at(x + k + 28, y + 31);
        dl_->AddCircleFilled(badge, 23 * u_, rgba(0.02f, 0.06f, 0.15f, 0.92f), 32);
        dl_->AddCircle(badge, 23 * u_, on ? cyan() : rgba(0.45f, 0.70f, 1, 0.6f), 32, 2 * u_);
        if (icon_phone) phone(dl_, badge, 26 * u_, on ? white() : muted());
        else monitor(dl_, badge, 26 * u_, on ? white() : muted());
        // chosen: a lit tick at the top right
        const ImVec2 tc = at(x + tile_w - 24, y + 22);
        if (on) {
            dl_->AddCircleFilled(tc, 11 * u_, rgba(0.25f, 0.88f, 0.48f), 24);
            check(dl_, tc, 11 * u_, rgba(0.02f, 0.08f, 0.05f), 2.2f * u_);
        } else dl_->AddCircle(tc, 11 * u_, rgba(0.6f, 0.75f, 1, 0.5f), 24, 1.5f * u_);
        const float tx = x + k + 62;
        italic(dl_, display_, fit(display_, 30 * u_, title, (tile_w - k - 62 - 44) * u_), at(tx, y + 13), white(), title, 0.18f);
        text(bold_, 15, x + k + 8, y + 58, rgba(0.88f, 0.93f, 1), line, tile_w - k - 16);
        // the chip at its foot
        const float cs = 13;
        const ImVec2 cw = measure(bold_, cs * u_, chip);
        const ImVec2 ca = at(x + 14, y + tile_h - 29);
        const ImVec2 cb = {ca.x + cw.x + 22 * u_, ca.y + 22 * u_};
        const auto pill = rounded(ca, cb, 0, 11 * u_);
        fill(dl_, pill, rgba(0.01f, 0.04f, 0.10f, 0.8f), rgba(0.01f, 0.04f, 0.10f, 0.8f), ca.y, cb.y);
        dl_->AddText(bold_, cs * u_, {ca.x + 11 * u_, ca.y + 11 * u_ - cs * u_ * 0.62f}, on ? cyan() : muted(), chip);
    };
    tile("##pc", kLeft, pc_, false, kSystem, TX("The game for this computer"), TX("PLAY at the end"));
    if (android_supported())
        tile("##android", kLeft + tile_w + gap, android_, true, "Android", TX("Generate the APK"), TX("Installs on a connected phone"));
    else // macOS: not yet
        tile("##android", kLeft + tile_w + gap, android_, true, "Android", TX("Generate the APK"),
             TX("On Windows or Linux for now"), false);
    return y + tile_h + 12;
}

float BuilderUi::draw_android_options(float y) {
    const float x = kLeft + 18, width = kColumn - 36;
    dl_->ChannelsSplit(2);
    dl_->ChannelsSetCurrent(1);
    float cy = y + 12;
    tick("##bundle", TX("Put the ROM set, cars and textures in the APK"), x, cy, width, bundle_);
    cy += 26;
    cy += text(regular_, 14, x + 34, cy, muted(),
               bundle_ ? TX("The phone then needs nothing else. That APK holds your ROM set: it is for your own phone, never share it.")
                       : TX("The game asks for the ROM set on the phone the first time (Settings > Game > Browse)."),
               width - 34) +
          7;
    if (!license_ || !exists(join(layout(plan()).sdk, "platforms/android-36"))) {
        const char *label = TX("I have read and accept the Android SDK License Agreement");
        tick("##license", label, x, cy, width, license_);
        const float lw = std::min(width - 34, measure(bold_, 15 * u_, label).x / u_);
        if (link("##license_text", TX("(read it)"), x + 34 + lw + 8, cy + 2, 14)) SDL_OpenURL("https://developer.android.com/studio/terms");
        cy += 26;
        cy += text(regular_, 14, x + 34, cy, muted(),
                   TX("The builder installs Google's Android SDK (and Java), which have their own licences. About 2 GB to download the "
                      "first time."),
                   width - 34) +
              7;
    }
    // the phone: installed by itself when one is connected
    const ImVec2 pc = at(x + 11, cy + 12);
    phone(dl_, pc, 22 * u_, cyan());
    cy += text(bold_, 14, x + 34, cy, rgba(0.60f, 0.86f, 1),
               TX("If a phone is connected by USB, with the developer mode and USB debugging on, the APK is installed on it "
                  "by itself at the end."),
               width - 34) +
          3;
    if (link("##howto", TX("How do I connect the phone?"), x + 34, cy, 14)) {
        tutorial_ = true;
        poll_phone();
    }
    cy += 20 + 9;
    dl_->ChannelsSetCurrent(0);
    const ImVec2 a = at(kLeft, y), b = at(kLeft + kColumn, cy);
    const auto shape = rounded(a, b, 0, 10 * u_);
    fill(dl_, shape, rgba(0.02f, 0.06f, 0.15f, 0.85f), rgba(0.01f, 0.04f, 0.10f, 0.85f), a.y, b.y);
    dl_->AddPolyline(shape.data(), int(shape.size()), rgba(0.45f, 0.70f, 1, 0.35f), ImDrawFlags_Closed, 1.2f * u_);
    dl_->ChannelsMerge();
    return cy + 12;
}

float BuilderUi::draw_folder(float y) {
    if (space_root_ != root_) space_root_ = root_, space_free_ = free_space(root_);
    const int need = (pc_ ? kPcGb : 1) + (android_ ? kAndroidGb : 0);
    const bool tight = space_free_ >= 0 && space_free_ < (int64_t)need << 30;
    std::string space = space_free_ < 0 ? std::string() : printf_string(TX("Free there: %s."), gigabytes(space_free_).c_str()) + " ";
    space += printf_string(TX("Needs about %d GB."), need);
    y = draw_section(y, 3, TX("The builder's folder"), space, tight ? alarm() : muted());
    const float bw = 150;
    field(dl_, regular_, u_, "##root", root_, sizeof root_, at(kLeft, y), at(kLeft + kColumn - bw - 12, y + 46));
    if (blue_button(dl_, bold_, u_, "##choose_root", TX("Change..."), at(kLeft + kColumn - bw, y), at(kLeft + kColumn, y + 46), 0, 18)) {
        SDL_ShowOpenFolderDialog(
            [](void *self, const char *const *files, int) {
                if (!files || !files[0]) return;
                auto *ui = static_cast<BuilderUi *>(self);
                std::lock_guard<std::mutex> lock(ui->dialog_mutex_);
                ui->picked_root_ = files[0];
            },
            this, window_, nullptr, false);
    }
    y += 52;
#ifdef _WIN32
    if (std::any_of(root_, root_ + std::strlen(root_), [](char c) { return (unsigned char)c > 127 || c == ' '; }))
        y += text(regular_, 14, kLeft, y, amber(),
                  TX("A folder without spaces or accents is safer (the compilers mind them): C:\\DaytonaReborn, for one."), kColumn) +
             4;
#endif
    return y + 14;
}

void BuilderUi::draw_build(float y) {
    const bool running = job_ && job_->running();
    const float bh = 62;
    if (running) {
        if (outline_button(dl_, display_, u_, TX("Cancel"), at(kLeft, y), at(kLeft + kColumn, y + bh), kNeonRed, 28)) job_->cancel();
        text(regular_, 14, kLeft, y + bh + 8, muted(), TX("Building... you can leave this window open and do something else."), kColumn);
        return;
    }
    if (space_root_ != root_) space_root_ = root_, space_free_ = free_space(root_);
    const int need = (pc_ ? kPcGb : 1) + (android_ ? kAndroidGb : 0);
    const bool tight = space_free_ >= 0 && space_free_ < (int64_t)need << 30;
    const bool ready = rom_set_ == "daytona" && (pc_ || android_) && *root_ && (!android_ || license_) && !tight;
    refresh_installed();
    const bool update = updating();
    // a newer builder over an earlier build: the same steps, said as an update
    const std::string label = !update ? std::string(TX("BUILD"))
                              : have_installed_ && installed_.version != opt_.version
                                  ? printf_string(TX("UPDATE TO %s"), opt_.version.c_str())
                                  : std::string(TX("UPDATE"));
    ImGui::BeginDisabled(!ready);
    const bool go = main_button(dl_, display_, u_, label.c_str(), at(kLeft, y), at(kLeft + kColumn, y + bh), ready, 34);
    ImGui::EndDisabled();
    if (go && ready) start_build();
    if (ready && update) {
        const std::string was = have_installed_
            ? printf_string(TX("Installed now: %s (%s)."), installed_.version.c_str(), installed_.commit.c_str())
            : std::string(TX("An earlier build is in this folder."));
        text(regular_, 14, kLeft, y + bh + 8, muted(),
             was + " " + TX("Your saves and settings are kept, and the tools already downloaded are used again."), kColumn);
    }
    if (!ready) {
        const char *why = rom_set_ != "daytona"            ? TX("Choose your ROM set first.")
                          : !(pc_ || android_)             ? TX("Choose what to build.")
                          : (android_ && !license_)        ? TX("Accept the Android SDK licence first.")
                          : tight                          ? TX("Not enough free space in that folder.")
                                                           : TX("Choose a folder.");
        text(bold_, 15, kLeft, y + bh + 8, amber(), why, kColumn);
    }
}

// --- the progress panel ------------------------------------------------------------

void BuilderUi::draw_panel() {
    const ImVec2 a = at(kPanelX, kTop), b = at(kPanelR, kPanelBottom);
    const auto shape = rounded(a, b, 0, 14 * u_);
    fill(dl_, shape, rgba(0.04f, 0.09f, 0.20f, 0.90f), rgba(0.01f, 0.04f, 0.10f, 0.92f), a.y, b.y);
    glow(dl_, shape, kNeonBlue, 0.45f, u_);
    const float x = kPanelX + 26, right = kPanelR - 26;
    const char *title = !job_ ? TX("How it goes") : job_->running() ? TX("Building") : TX("Progress");
    italic(dl_, display_, 30 * u_, at(x, kTop + 18), white(), title, 0.18f);

    // the header's buttons: the log
    if (job_) {
        float bw = 0, bx = right;
        const char *toggle = show_log_ ? TX("Steps") : TX("Details");
        bw = measure(bold_, 14 * u_, toggle).x / u_ + 34;
        bx -= bw;
        if (small_button(toggle, bx, kTop + 22, bw, kNeonBlue)) show_log_ = !show_log_;
        if (show_log_) {
            const char *copy = TX("Copy the log"), *folder = TX("Open the logs folder");
            float w2 = measure(bold_, 14 * u_, folder).x / u_ + 34;
            bx -= w2 + 8;
            if (small_button(folder, bx, kTop + 22, w2, kNeonBlue)) open_folder(layout(last_plan_).logs);
            float w1 = measure(bold_, 14 * u_, copy).x / u_ + 34;
            bx -= w1 + 8;
            if (small_button(copy, bx, kTop + 22, w1, kNeonBlue)) SDL_SetClipboardText(job_->log_text().c_str());
        }
    }
    float y = kTop + 76;
    dl_->AddRectFilledMultiColor(at(x, y - 10), at(right, y - 9), rgba(0.25f, 0.70f, 1, 0.6f), rgba(0.25f, 0.70f, 1, 0.05f),
                                 rgba(0.25f, 0.70f, 1, 0.05f), rgba(0.25f, 0.70f, 1, 0.6f));

    // the result sits at the panel's foot (its height from the last frame)
    const float result_y = kPanelBottom - 22 - result_h_;
    const float steps_bottom = result_h_ > 0 ? result_y - 16 : kPanelBottom - 20;

    if (!job_) {
        y += text(regular_, 16, x, y, rgba(0.88f, 0.93f, 1),
                  TX("Builds the game from your own ROM set, on this computer. Nothing to install: the builder downloads the tools it "
                     "needs into its folder, and the game is made there."),
                  right - x) +
             16;
        // what a build would run, as it stands
        const int key = (pc_ ? 1 : 0) | (android_ ? 2 : 0);
        if (key != preview_key_) {
            preview_key_ = key;
            preview_.clear();
            Job preview;
            add_steps(preview, plan());
            for (const auto &v : preview.steps()) preview_.push_back(v.title);
        }
        std::vector<StepView> views;
        for (const auto &t : preview_) {
            StepView v;
            v.title = t;
            views.push_back(v);
        }
        if (android_) {
            StepView v;
            v.title = TXN("Install on the phone (when one is connected)");
            views.push_back(v);
        }
        const float row = std::min(36.f, (steps_bottom - y) / std::max<size_t>(1, views.size()));
        draw_steps(views, y, row);
    } else if (show_log_) {
        draw_log(y, steps_bottom);
    } else {
        std::vector<StepView> views = job_->steps();
        if (phone_job_ && !phone_absent())
            for (const auto &v : phone_job_->steps()) views.push_back(v);
        const float row = std::min(36.f, (steps_bottom - y - 20) / std::max<size_t>(1, views.size()));
        y = draw_steps(views, y, row);
        if (!job_->finished() && !log_.empty()) { // the last line of the log, under the steps
            std::string last = log_.back();
            if (last.size() > 110) last = last.substr(0, 110) + "...";
            ImGui::PushClipRect(at(x, y), at(right, y + 24), true);
            text(regular_, 13, x, y + 4, rgba(0.70f, 0.78f, 0.90f, 0.7f), last);
            ImGui::PopClipRect();
        }
    }
    result_h_ = draw_result(result_y);
}

float BuilderUi::draw_steps(const std::vector<StepView> &steps, float y, float row) {
    const float x = kPanelX + 26, right = kPanelR - 26;
    const float size = std::min(17.f, row * 0.5f);
    for (size_t i = 0; i < steps.size(); ++i) {
        const StepView &v = steps[i];
        const bool running = v.state == StepState::Running;
        const float h = running && v.progress >= 0 ? row + 16 : row;
        if (running) { // the row being worked on, lit
            const auto shape = rounded(at(x - 10, y), at(right + 10, y + h - 4), 0, 8 * u_);
            fill(dl_, shape, rgba(0.10f, 0.28f, 0.58f, 0.55f), rgba(0.05f, 0.16f, 0.38f, 0.55f), at(0, y).y, at(0, y + h).y);
            dl_->AddPolyline(shape.data(), int(shape.size()), rgba(0.38f, 0.80f, 1, 0.6f), ImDrawFlags_Closed, 1.3f * u_);
        }
        const float mid = y + (row - 4) * 0.5f;
        mark(dl_, at(x + 11, mid), std::min(11.f, row * 0.32f) * u_, v.state, u_);
        const bool dim = v.state == StepState::Pending || v.state == StepState::Skipped;
        const std::string label = TX(v.title.c_str());
        std::string side;
        ImU32 side_col = muted();
        if (running) side = v.detail, side_col = cyan();
        else if (v.state == StepState::Done && v.detail == "ready") side = TX("already done");
        else if (v.state == StepState::Done || v.state == StepState::Failed) side = duration(v.seconds);
        const float ss = std::min(14.f, size);
        const float sw = side.empty() ? 0.f : measure(regular_, ss * u_, side.c_str()).x / u_;
        ImGui::PushClipRect(at(x + 32, y), at(right - (side.empty() ? 0.f : sw + 14), y + row), true);
        text(bold_, size, x + 32, mid - size * 0.65f, dim ? rgba(0.70f, 0.78f, 0.90f, 0.75f) : white(), label);
        ImGui::PopClipRect();
        if (!side.empty()) text(regular_, ss, right - sw, mid - ss * 0.65f, side_col, side);
        if (running && v.progress >= 0) { // a neon bar
            const ImVec2 ba = at(x + 32, y + row - 6), bb = at(right, y + row + 4);
            dl_->AddRectFilled(ba, bb, rgba(0.01f, 0.03f, 0.08f, 0.9f), 5 * u_);
            const float fx = ba.x + (bb.x - ba.x) * std::clamp(v.progress, 0.f, 1.f);
            if (fx > ba.x + 2) {
                dl_->AddRectFilledMultiColor(ba, {fx, bb.y}, rgba(0.30f, 0.66f, 1), rgba(0.45f, 0.85f, 1), rgba(0.20f, 0.50f, 0.95f),
                                             rgba(0.12f, 0.36f, 0.85f));
                dl_->AddRectFilled({fx - 2 * u_, ba.y}, {fx, bb.y}, rgba(0.85f, 0.95f, 1, 0.9f));
            }
            dl_->AddRect(ba, bb, rgba(0.38f, 0.80f, 1, 0.5f), 5 * u_, 0, 1 * u_);
        }
        y += h;
    }
    return y;
}

float BuilderUi::draw_result(float y0) {
    const float x = kPanelX + 26, right = kPanelR - 26, width = right - x;
    float y = y0;
    auto rule = [&] {
        dl_->AddRectFilledMultiColor(at(x, y), at(right, y + 1), rgba(0.25f, 0.70f, 1, 0.5f), rgba(0.25f, 0.70f, 1, 0.05f),
                                     rgba(0.25f, 0.70f, 1, 0.05f), rgba(0.25f, 0.70f, 1, 0.5f));
        y += 14;
    };
    if (job_ && job_->finished() && !job_->succeeded()) {
        rule();
        if (job_->was_cancelled()) y += text(bold_, 16, x, y, amber(), TX("Cancelled. Press Build to go on from where it stopped."), width);
        else {
            std::string key, arg;
            job_->error_parts(key, arg);
            y += text(bold_, 16, x, y, alarm(), key.empty() ? TX("The build stopped (the details are in the log).") : translated(key, arg), width) + 6;
            y += text(regular_, 14, x, y, muted(), TX("Open Details above for the whole log, or copy it to ask for help."), width);
        }
        return y - y0;
    }
    if (!have_result_ || (job_ && job_->running())) return 0;
    const Layout l = layout(last_plan_);
    if (exists(l.game_exe) && (!job_ || last_plan_.pc)) {
        rule();
        y += text(bold_, 16, x, y, green(), printf_string(TX("Ready! The game is %s"), shown(l.game_exe).c_str()), width) + 10;
        if (main_button(dl_, display_, u_, TX("PLAY"), at(x, y), at(x + 250, y + 60), true, 32)) {
            std::string error;
            if (!launch({l.game_exe}, l.game_dir, &error)) message_ = error;
        }
        float bw = 0;
        if (small_button(TX("Open the folder"), x + 266, y - 1, bw, kNeonBlue)) open_folder(l.game_dir);
        if (small_button(TX("Shortcut on the desktop"), x + 266, y + 31, bw, kNeonBlue)) {
            std::string error;
            message_ = make_shortcut(l.game_exe, l.game_dir, &error) ? TX("The shortcut \"Daytona Reborn\" is on your desktop.")
                                                                     : std::string(TX("The shortcut could not be made:")) + " " + error;
        }
        y += 72;
        y += text(regular_, 13, x, y, muted(),
                  TX("Your cars go in its cars folder, an AI texture pack in its textures folder. To update, download the new builder "
                     "and press Build again: your settings and records stay."),
                  width) +
             14;
    }
    if (exists(l.apk) && (!job_ || last_plan_.android)) {
        rule();
        y += text(bold_, 16, x, y, green(), printf_string(TX("The Android app is %s"), shown(l.apk).c_str()), width) + 10;
        const bool can_adb = exists(adb_path(l));
        const bool installing = phone_job_ && phone_job_->running();
        float bx = x;
        if (can_adb) {
            ImGui::BeginDisabled(installing);
            const char *install = TX("Install on the phone");
            const float iw = measure(bold_, 16 * u_, install).x / u_ + 40;
            if (blue_button(dl_, bold_, u_, "##install", install, at(bx, y), at(bx + iw, y + 36), 0, 16)) start_phone_install(false);
            ImGui::EndDisabled();
            bx += iw + 10;
        }
        float bw = 0;
        if (small_button(TX("Open the APK's folder"), bx, y + 2, bw, kNeonBlue)) open_folder(l.apk_dir);
        y += 46;
        if (can_adb && link("##howto2", TX("How do I connect the phone?"), x, y, 14)) {
            tutorial_ = true;
            poll_phone();
        }
        if (can_adb) y += 24;
        if (phone_job_) { // the installation, as it goes
            std::string line;
            ImU32 col = muted();
            if (phone_job_->running()) {
                for (const auto &v : phone_job_->steps())
                    if (v.state == StepState::Running) line = std::string(TX(v.title.c_str())) + "...";
                col = cyan();
            } else if (phone_job_->succeeded()) {
                line = TX("Installed: the game is starting on the phone.");
                col = green();
            } else {
                std::string key, arg;
                phone_job_->error_parts(key, arg);
                line = key.empty() ? std::string() : translated(key, arg);
                col = phone_absent() ? muted() : alarm();
            }
            if (!line.empty()) y += text(bold_, 14, x, y, col, line, width) + 8;
        }
        y += text(regular_, 13, x, y, muted(),
                  TX("To install it yourself: copy the APK to the phone (cable, cloud, a message to yourself), open it there and allow "
                     "\"install unknown apps\" when the phone asks."),
                  width) +
             6;
    }
    if (!message_.empty()) y += text(bold_, 14, x, y, amber(), message_, width) + 4;
    return y - y0;
}

void BuilderUi::draw_log(float y0, float y1) {
    const float x = kPanelX + 18, right = kPanelR - 18;
    ImGui::SetCursorScreenPos(at(x, y0));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.01f, 0.03f, 0.07f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.25f, 0.70f, 1, 0.35f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8 * u_);
    ImGui::PushFont(regular_, 13 * u_);
    ImGui::BeginChild("##log", ImVec2((right - x) * u_, (y1 - y0) * u_), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    const bool at_end = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 5;
    ImGuiListClipper clip;
    clip.Begin((int)log_.size());
    while (clip.Step())
        for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
            const std::string &line = log_[i];
            const bool bad = line.find("error") != std::string::npos || (line.rfind("builder: ", 0) == 0 && line.find("failed") != std::string::npos);
            const bool step = line.rfind("== ", 0) == 0;
            ImGui::TextColored(bad ? ImVec4(1, 0.42f, 0.38f, 1) : step ? ImVec4(0.38f, 0.80f, 1, 1) : ImVec4(0.80f, 0.84f, 0.90f, 1), "%s",
                               line.c_str());
        }
    if (at_end) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
    ImGui::PopFont();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

void BuilderUi::draw_bottom_bar() {
    const float bottom = kPanelBottom + 18;
    const ImVec2 p0 = ImGui::GetMainViewport()->WorkPos;
    const float w = ImGui::GetMainViewport()->WorkSize.x;
    dl_->AddRectFilledMultiColor(at(kLeft, bottom), at(kPanelR, bottom + 1), rgba(0.4f, 0.75f, 1, 0.55f), rgba(0.4f, 0.75f, 1, 0.1f),
                                 rgba(0.4f, 0.75f, 1, 0.1f), rgba(0.4f, 0.75f, 1, 0.55f));
    (void)p0, (void)w;
    const float cell = 6, base = bottom + 13;
    for (int i = 0; i < 12; ++i)
        for (int j = 0; j < 2; ++j)
            if ((i + j) % 2 == 0) {
                const float x = kLeft + i * cell + (1 - j) * cell * 0.5f, y = base + j * cell;
                dl_->AddQuadFilled(at(x + cell * 0.5f, y), at(x + cell * 1.5f, y), at(x + cell, y + cell), at(x, y + cell),
                                   rgba(1, 1, 1, 0.75f * (1 - i / 14.f)));
            }
    const std::string version = printf_string("v%s (%s)", opt_.version.c_str(), opt_.commit.c_str());
    float x = kLeft + 12 * cell + 22;
    italic(dl_, bold_, 14 * u_, at(x, base - 1), white(), version.c_str(), 0.12f);
    x += measure(bold_, 14 * u_, version.c_str()).x / u_ + 18;
    dl_->AddLine(at(x, base - 2), at(x, base + 14), rgba(1, 1, 1, 0.3f), 1 * u_);
    x += 18;
    const std::string system = printf_string("BUILDER  /  %s", kSystem);
    italic(dl_, bold_, 14 * u_, at(x, base - 1), amber(), system.c_str(), 0.12f);

    // the language, at the right
    const char *codes[] = {"en", "pt", "fr"};
    float rx = kPanelR;
    for (int i = 2; i >= 0; --i) {
        const char *name = codes[i];
        for (const auto &l : app::i18n::languages())
            if (!std::strcmp(l.code, codes[i])) name = l.name;
        if (!app::i18n::available(codes[i])) continue;
        const float bw = std::max(84.f, measure(bold_, 13 * u_, name).x / u_ + 26);
        rx -= bw;
        const std::string id = std::string("##lang_") + codes[i];
        if (choice(dl_, bold_, u_, id.c_str(), name, at(rx, bottom + 8), at(rx + bw, bottom + 34), app::i18n::current() == codes[i], 13)) {
            app::i18n::set(codes[i]);
            preview_key_ = -1;
            save();
        }
        rx -= 8;
    }
}

// --- the phone -------------------------------------------------------------------

void BuilderUi::poll_phone() {
    if (phone_thread_.joinable()) return;
    phone_stop_ = false;
    const Layout l = layout(last_plan_.root.empty() ? plan() : last_plan_);
    phone_thread_ = std::thread([this, l] {
        while (!phone_stop_) {
            std::vector<Phone> found;
            if (exists(adb_path(l))) {
                Command c;
                c.args = {adb_path(l), "devices"};
                c.env = adb_env(l);
                std::string out;
                run(c, [&](const std::string &line) { out += line + "\n"; }, phone_stop_);
                found = adb_devices(out);
            }
            {
                std::lock_guard<std::mutex> lock(phone_mutex_);
                phones_ = found;
                phone_checked_ = exists(adb_path(l));
            }
            for (int i = 0; i < 20 && !phone_stop_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });
}

void BuilderUi::stop_polling() {
    phone_stop_ = true;
    if (phone_thread_.joinable()) phone_thread_.join();
}

// The installation after a build found no phone: nothing went wrong.
bool BuilderUi::phone_absent() const {
    if (!phone_job_ || !phone_auto_ || !phone_job_->finished() || phone_job_->succeeded()) return false;
    std::string key, arg;
    phone_job_->error_parts(key, arg);
    return key == kNoPhone;
}

void BuilderUi::start_phone_install(bool automatic) {
    const Layout l = layout(last_plan_);
    phone_auto_ = automatic;
    phone_job_ = std::make_unique<Job>();
    phone_job_->add(TXN("Find the phone"), [l, automatic](Ctx &ctx) {
        Command c;
        c.args = {adb_path(l), "devices"};
        c.env = adb_env(l);
        std::string out;
        if (run(c, [&](const std::string &line) { out += line + "\n", ctx.log(line); }, ctx.cancel_flag()) != 0)
            return ctx.fail(TXN("adb could not run (the details are in the log)."));
        const auto phones = adb_devices(out);
        for (const auto &p : phones)
            if (p.state == "device") {
                ctx.detail(p.serial);
                return true;
            }
        if (phones.empty())
            return automatic ? ctx.fail(kNoPhone)
                             : ctx.fail(TXN("No phone found: connect it with a USB cable, with USB debugging on (How do I connect the phone?)."));
        if (phones[0].state == "unauthorized")
            return ctx.fail(TXN("The phone has not allowed this computer yet: tap Allow on its screen, then Install again."));
        if (phones[0].state == "no permissions")
            return ctx.fail(TXN("The system does not let the builder open the phone (no permissions): see How do I connect the phone?"));
        return ctx.fail(TXN("The phone is %s: unplug it, plug it in again and press Install again."), phones[0].state);
    });
    phone_job_->add(TXN("Install the APK on the phone"), [l](Ctx &ctx) {
        Command c;
        c.args = {adb_path(l), "install", "-r", l.apk};
        c.env = adb_env(l);
        std::string out;
        const int code = run(c, [&](const std::string &line) { out += line + "\n", ctx.log(line); }, ctx.cancel_flag());
        if (code == 0 && out.find("Success") != std::string::npos) return true;
        if (out.find("INSTALL_FAILED_UPDATE_INCOMPATIBLE") != std::string::npos)
            return ctx.fail(TXN("The phone has Daytona from another build (signed by another computer): uninstall it there first. "
                                "Its saves go with it."));
        return ctx.fail(TXN("The phone refused the APK (the details are in the log)."));
    });
    phone_job_->add(TXN("Start the game on the phone"), [l](Ctx &ctx) {
        Command c;
        c.args = {adb_path(l), "shell", "am", "start", "-n", std::string(kAndroidPackage) + "/.MainActivity"};
        c.env = adb_env(l);
        run(c, [&](const std::string &line) { ctx.log(line); }, ctx.cancel_flag());
        return true;
    });
    phone_job_->start(join(l.logs, "builder.log"));
}

void BuilderUi::draw_tutorial() {
    ImGui::OpenPopup("##tutorial");
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(760 * u_, 0));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.03f, 0.07f, 0.16f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.25f, 0.70f, 1, 0.8f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(34 * u_, 28 * u_));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14 * u_);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f * u_);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10 * u_, 12 * u_));
    const bool open = ImGui::BeginPopupModal("##tutorial", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(2);
    if (!open) return;
    ImDrawList *d = ImGui::GetWindowDrawList();
    const ImVec2 top = ImGui::GetCursorScreenPos();
    phone(d, {top.x + 14 * u_, top.y + 17 * u_}, 30 * u_, rgba(0.38f, 0.80f, 1));
    italic(d, display_, 30 * u_, {top.x + 40 * u_, top.y}, white(), TX("Install on the phone over USB"), 0.18f);
    ImGui::Dummy(ImVec2(0, 40 * u_));
    ImGui::PushFont(regular_, 17 * u_);
    const char *steps[] = {
        TX("1. Turn on the developer options: Settings > About phone > Software information > tap \"Build number\" 7 times "
           "(Xiaomi: About phone > OS version; Motorola: About phone > Build number)."),
        TX("2. Turn on USB debugging: Settings > Developer options > USB debugging."),
        TX("3. Connect the phone with a USB cable and tap Allow on its \"Allow USB debugging?\" question (tick \"Always allow "
           "from this computer\")."),
        TX("4. Close this window: with an APK made, press Install on the phone; before a build, the APK is installed by itself at its end."),
    };
    for (const char *t : steps) ImGui::TextWrapped("%s", t);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.70f, 0.78f, 0.90f, 1));
#ifdef _WIN32
    ImGui::TextWrapped("%s", TX("Windows: some phones need their maker's USB driver before the computer sees them (Samsung, for one):"));
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.38f, 0.80f, 1, 1));
    ImGui::TextUnformatted("developer.samsung.com/android-usb-driver");
    if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (ImGui::IsItemClicked()) SDL_OpenURL("https://developer.samsung.com/android-usb-driver");
#else
    ImGui::TextWrapped("%s", TX("Linux: \"no permissions\" means the system does not let the builder open the phone. Install your "
                                "distribution's android-udev-rules package (or the phone maker's udev rule), then plug the phone in again."));
#endif
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::Spacing();

    std::vector<Phone> phones;
    bool checked;
    {
        std::lock_guard<std::mutex> lock(phone_mutex_);
        phones = phones_;
        checked = phone_checked_;
    }
    std::string status;
    ImU32 colour = muted();
    if (!checked) status = TX("The builder looks for the phone once the Android tools are installed (the first Android build installs them).");
    else if (phones.empty()) status = TX("No phone found yet.");
    else {
        const Phone &p = phones[0];
        if (p.state == "device") status = printf_string(TX("Phone ready (%s)."), p.serial.c_str()), colour = green();
        else if (p.state == "unauthorized") status = TX("Phone found: tap Allow on its screen."), colour = amber();
        else if (p.state == "no permissions") status = TX("Phone found, but the system does not let the builder open it (see above)."), colour = alarm();
        else status = printf_string(TX("Phone found (%s): unplug it and plug it in again."), p.state.c_str()), colour = amber();
    }
    { // the phone's state, in a lit box
        const float wrap = ImGui::GetContentRegionAvail().x - 46 * u_;
        const ImVec2 size = bold_->CalcTextSizeA(16 * u_, FLT_MAX, wrap, status.c_str());
        const ImVec2 a = ImGui::GetCursorScreenPos(), b = {a.x + ImGui::GetContentRegionAvail().x, a.y + size.y + 24 * u_};
        const auto shape = rounded(a, b, 0, 8 * u_);
        fill(d, shape, rgba(0.01f, 0.04f, 0.10f, 0.9f), rgba(0.01f, 0.04f, 0.10f, 0.9f), a.y, b.y);
        d->AddPolyline(shape.data(), int(shape.size()), colour, ImDrawFlags_Closed, 1.4f * u_);
        d->AddCircleFilled({a.x + 18 * u_, a.y + 12 * u_ + 16 * u_ * 0.62f}, 5 * u_, colour, 12);
        d->AddText(bold_, 16 * u_, {a.x + 34 * u_, a.y + 12 * u_}, colour, status.c_str(), nullptr, wrap);
        ImGui::Dummy({b.x - a.x, b.y - a.y});
    }
    ImGui::Spacing();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 b = {a.x + 200 * u_, a.y + 44 * u_};
    if (outline_button(d, bold_, u_, TX("Close"), a, b, kNeonBlue, 18)) {
        tutorial_ = false;
        stop_polling();
        ImGui::CloseCurrentPopup();
    }
    ImGui::SetCursorScreenPos(a);
    ImGui::Dummy({b.x - a.x, b.y - a.y});
    ImGui::EndPopup();
}

} // namespace builder
