// The Daytona Builder's screen, in the look of the game's home screen
// (app/neon_ui.h): on the left the ROM set, what to build (the game for
// this computer, the Android APK) and the folder, and the yellow Build; on
// the right each step as it runs, the log, and at the end Play, the
// folders, a desktop shortcut, and for Android the APK and its installation
// on a phone over USB (by itself when a phone is connected).
#pragma once

#include "builder/desktop.h"
#include "builder/job.h"
#include "builder/parse.h"
#include "builder/steps.h"

#include "imgui.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

struct SDL_Window;

namespace builder {

struct UiOptions {
    SourceRef source;
    std::string version, commit;
    std::string root, rom; // from the command line, over the saved ones
    bool start = false;    // Build at once (--build)
    bool tutorial = false; // the phone's help open (--show-tutorial, for screenshots)
};

class BuilderUi {
  public:
    BuilderUi(SDL_Window *window, const UiOptions &options);
    ~BuilderUi();
    // regular: long text and the log; bold: labels; display: titles (the game's)
    void set_fonts(ImFont *regular, ImFont *bold, ImFont *display) { regular_ = regular, bold_ = bold, display_ = display; }
    void draw();
    // Whether anything is moving (a build, a phone check): the screen redraws at once.
    bool busy() const;

  private:
    // the screen, laid out on a 1280 x 820 canvas scaled to the window
    ImVec2 at(float x, float y) const { return {origin_.x + x * u_, origin_.y + y * u_}; }
    void draw_background(float w, float h);
    void draw_header();
    float draw_section(float y, int number, const char *title, const std::string &note = {}, ImU32 note_colour = 0);
    float draw_rom(float y);
    float draw_targets(float y);
    float draw_android_options(float y);
    float draw_folder(float y);
    void draw_build(float y);
    void draw_panel();
    float draw_steps(const std::vector<StepView> &steps, float y, float row);
    float draw_result(float y); // its height
    void draw_log(float y0, float y1);
    void draw_bottom_bar();
    void draw_tutorial();
    float text(ImFont *font, float size, float x, float y, ImU32 colour, const std::string &s, float wrap = 0) const;
    bool tick(const char *id, const char *label, float x, float y, float width, bool &value);
    bool small_button(const char *label, float x, float y, float &width, ImVec4 colour);
    bool link(const char *id, const char *label, float x, float y, float size);

    void check_rom();
    void start_build();
    void start_phone_install(bool automatic);
    void poll_phone();
    void stop_polling();
    bool phone_absent() const;
    void refresh_installed();
    bool updating() const; // an earlier build in the folder: Build reads Update
    Plan plan() const;
    void save();

    SDL_Window *window_;
    UiOptions opt_;
    Settings settings_;
    ImFont *regular_ = nullptr, *bold_ = nullptr, *display_ = nullptr;
    ImDrawList *dl_ = nullptr;
    float u_ = 1;
    ImVec2 origin_;
    char rom_[2048] = {}, root_[2048] = {};
    bool pc_ = true, android_ = false, bundle_ = true, license_ = false;
    std::string checked_rom_, rom_set_, rom_problem_;
    std::string space_root_;
    int64_t space_free_ = -1;
    std::unique_ptr<Job> job_, phone_job_;
    bool phone_auto_ = false;  // the installation started by itself after a build
    bool auto_tried_ = true;   // that one tried for the last build
    float result_h_ = 0;       // the result's height, last frame (it is drawn from the panel's foot)
    std::vector<std::string> log_;
    size_t log_seen_ = 0;
    bool show_log_ = false;
    std::string message_; // the last button's result (a shortcut made, an error)
    Plan last_plan_;
    bool have_result_ = false;
    std::string source_id_;      // this builder's source (steps.h source_id)
    Installed installed_;        // what the folder holds, from an earlier build
    bool have_installed_ = false, earlier_game_ = false; // that record; a game there without one
    std::string installed_root_; // the folder those were read for
    bool installed_stale_ = true;
    std::vector<std::string> preview_; // the steps a build would run (before one runs)
    int preview_key_ = -1;

    // dialogs answer on another thread
    std::mutex dialog_mutex_;
    std::optional<std::string> picked_rom_, picked_root_;

    // the phone (adb), checked every 2 s while the help is open
    bool tutorial_ = false;
    std::thread phone_thread_;
    std::atomic<bool> phone_stop_{false};
    mutable std::mutex phone_mutex_;
    std::vector<Phone> phones_;
    bool phone_checked_ = false;
};

} // namespace builder
