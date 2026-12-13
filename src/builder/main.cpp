// The Daytona Builder: the game built from the player's own ROM set, with a
// window that shows every step. Nothing to install first: the compilers
// and tools are downloaded into its folder (builder/tools.cpp), the game's
// source travels inside it (builder/desktop.h, find_source).
//
//   daytona-builder [--rom FILE] [--root DIR] [--build]
//                   [--source DIR | --source-pack FILE.tar.xz]
//                   [--capture FILE.bmp]       (the screen once, then quit)
//                   [--show-tutorial]          (the phone help open: screenshots)
//                   [--capture-delay SECONDS]  (with --build: the screen while it builds)
//   daytona-builder --headless --rom FILE [--root DIR] [--no-pc] [--android
//                   --accept-android-license [--no-bundle]]
//                   (no window: the steps and their log on standard output;
//                   exit 0 when the build is done)
#include "app/i18n.h"
#include "app_version.h"
#include "builder/desktop.h"
#include "builder/fsutil.h"
#include "builder/job.h"
#include "builder/steps.h"
#include "builder/ui.h"

#include "imgui.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>

namespace builder {
void embed_languages(); // generated: cmake/embed_lang.cmake
}

namespace {

const char *arg_value(int argc, char **argv, const char *name) {
    for (int i = 1; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], name)) return argv[i + 1];
    return nullptr;
}

bool has_arg(int argc, char **argv, const char *name) {
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], name)) return true;
    return false;
}

// Ctrl+C or a kill in headless mode: the build is cancelled (its programs
// run in their own process group, so they would outlive the builder).
std::atomic<bool> g_stop{false};
extern "C" void on_stop_signal(int) { g_stop = true; }

int headless(int argc, char **argv, const builder::SourceRef &source) {
    using namespace builder;
    Plan p;
    const char *rom = arg_value(argc, argv, "--rom");
    const char *root = arg_value(argc, argv, "--root");
    p.rom = rom ? rom : "";
    p.root = root ? root : default_root();
    p.source_dir = source.dir;
    p.source_pack = source.file;
    p.pack_offset = source.offset;
    p.pack_size = source.size;
    p.version = DAYTONA_APP_VERSION;
    p.commit = DAYTONA_APP_COMMIT;
    p.pc = !has_arg(argc, argv, "--no-pc");
    p.android = has_arg(argc, argv, "--android");
    p.bundle = !has_arg(argc, argv, "--no-bundle");
    p.android_license = has_arg(argc, argv, "--accept-android-license");
    p.jobs = default_jobs();
    if (p.android && !android_supported()) {
        std::fprintf(stderr, "daytona-builder: the APK is made on Windows or Linux, not on this system yet\n");
        return 2;
    }
    std::string problem;
    const std::string set = identify_rom(p.rom, problem);
    if (set != "daytona") {
        std::fprintf(stderr, "daytona-builder: %s is not MAME's \"daytona\" set%s%s\n", p.rom.c_str(), problem.empty() ? "" : ": ",
                     problem.c_str());
        return 2;
    }
    if (!source.found()) {
        std::fprintf(stderr, "daytona-builder: no source (--source DIR or --source-pack FILE)\n");
        return 2;
    }
    const Layout l = layout(p);
    make_dirs(l.logs);
    Job job;
    add_steps(job, p);
    std::signal(SIGINT, on_stop_signal);
    std::signal(SIGTERM, on_stop_signal);
    job.start(join(l.logs, "builder.log"));
    size_t seen = 0;
    bool stopping = false;
    std::vector<std::string> lines;
    while (true) {
        const bool done = job.finished();
        seen = job.log_lines(seen, lines);
        for (const auto &line : lines) std::printf("%s\n", line.c_str());
        std::fflush(stdout);
        if (done) break;
        if (g_stop && !stopping) {
            stopping = true;
            job.cancel();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (job.was_cancelled()) {
        std::fprintf(stderr, "daytona-builder: cancelled\n");
        return 130;
    }
    if (!job.succeeded()) {
        std::fprintf(stderr, "daytona-builder: %s\n", job.error().c_str());
        return 1;
    }
    return 0;
}

ImFont *load_font(const std::initializer_list<std::string> &paths) {
    for (const auto &p : paths)
        if (std::ifstream(builder::P(p), std::ios::binary))
            if (ImFont *f = ImGui::GetIO().Fonts->AddFontFromFileTTF(p.c_str())) return f;
    return nullptr;
}

void style(float scale) {
    ImGuiStyle &st = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    st.WindowPadding = ImVec2(28, 22);
    st.FramePadding = ImVec2(10, 7);
    st.ItemSpacing = ImVec2(10, 9);
    st.FrameRounding = 6;
    st.GrabRounding = 6;
    st.PopupRounding = 8;
    st.WindowRounding = 0;
    st.ChildRounding = 6;
    st.SeparatorTextBorderSize = 2;
    st.SeparatorTextPadding = ImVec2(0, 6);
    ImVec4 *c = st.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.04f, 0.07f, 0.13f, 1);
    c[ImGuiCol_PopupBg] = ImVec4(0.06f, 0.10f, 0.18f, 1);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.6f);
    c[ImGuiCol_FrameBg] = ImVec4(0.09f, 0.14f, 0.24f, 1);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.12f, 0.19f, 0.32f, 1);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.14f, 0.23f, 0.38f, 1);
    c[ImGuiCol_Button] = ImVec4(0.12f, 0.22f, 0.38f, 1);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.17f, 0.32f, 0.54f, 1);
    c[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.40f, 0.66f, 1);
    c[ImGuiCol_CheckMark] = ImVec4(0.30f, 0.75f, 1.00f, 1);
    c[ImGuiCol_Header] = ImVec4(0.12f, 0.22f, 0.38f, 1);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.17f, 0.32f, 0.54f, 1);
    c[ImGuiCol_Separator] = ImVec4(0.20f, 0.45f, 0.75f, 0.8f);
    c[ImGuiCol_PlotHistogram] = ImVec4(0.25f, 0.70f, 1.00f, 1);
    c[ImGuiCol_Text] = ImVec4(0.93f, 0.95f, 0.98f, 1);
    st.ScaleAllSizes(scale);
    st.FontSizeBase = 17.0f * scale;
}

} // namespace

int main(int argc, char **argv) {
    using namespace builder;
    const SourceRef source = find_source(argc, argv);
    if (has_arg(argc, argv, "--headless")) {
        SDL_Init(0);
        const int code = headless(argc, argv, source);
        SDL_Quit();
        return code;
    }
    SDL_SetAppMetadata("Daytona Reborn Builder", DAYTONA_APP_VERSION, "daytona-builder");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Daytona Builder", SDL_GetError(), nullptr);
        return 1;
    }
    embed_languages();
    Settings saved;
    saved.load();
    app::i18n::set(saved.get("language", app::i18n::system_default()));

    // 1280 x 900 (the screen's canvas, builder/ui.cpp), smaller on a small screen
    const SDL_DisplayID screen = SDL_GetPrimaryDisplay();
    const float scale = std::max(1.0f, SDL_GetDisplayContentScale(screen));
    float win_w = 1280 * scale, win_h = 900 * scale;
    SDL_Rect usable;
    if (!has_arg(argc, argv, "--capture") && SDL_GetDisplayUsableBounds(screen, &usable) && usable.w > 0 && usable.h > 0) {
        const float fit = std::min({1.0f, usable.w * 0.94f / win_w, usable.h * 0.90f / win_h});
        win_w *= fit, win_h *= fit;
    }
    SDL_Window *window = SDL_CreateWindow("Daytona Reborn Builder", int(win_w), int(win_h),
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (window) SDL_SetWindowMinimumSize(window, 800, 560);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Daytona Builder", SDL_GetError(), nullptr);
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(window);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    style(scale);
    // The game's own: a display face for the titles, bold for labels, regular for long text.
    ImFont *body = nullptr, *bold = nullptr, *display = nullptr;
#ifdef _WIN32
    const std::string fonts = std::string(getenv("WINDIR") ? getenv("WINDIR") : "C:\\Windows") + "/Fonts/";
    body = load_font({fonts + "segoeui.ttf", fonts + "arial.ttf"});
    bold = load_font({fonts + "segoeuib.ttf", fonts + "arialbd.ttf"});
    display = load_font({fonts + "bahnschrift.ttf", fonts + "segoeuib.ttf", fonts + "arialbd.ttf"});
#elif defined(__APPLE__)
    const std::string fonts = "/System/Library/Fonts/Supplemental/";
    body = load_font({fonts + "Arial.ttf", "/Library/Fonts/Arial Unicode.ttf"});
    bold = load_font({fonts + "Arial Bold.ttf", fonts + "Arial.ttf"});
    display = load_font({fonts + "DIN Alternate Bold.ttf", fonts + "Arial Bold.ttf"});
#else
    body = load_font({"/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/noto/NotoSans-Regular.ttf",
                      "/usr/share/fonts/google-noto/NotoSans-Regular.ttf", "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf",
                      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
                      "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"});
    bold = load_font({"/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf", "/usr/share/fonts/noto/NotoSans-Bold.ttf",
                      "/usr/share/fonts/google-noto/NotoSans-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                      "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
                      "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"});
#endif
    if (!body) body = io.Fonts->AddFontDefaultVector();
    if (!bold) bold = body;
    if (!display) display = bold;
    io.FontDefault = body;
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    UiOptions opt;
    opt.source = source;
    opt.version = DAYTONA_APP_VERSION;
    opt.commit = DAYTONA_APP_COMMIT;
    if (const char *v = arg_value(argc, argv, "--root")) opt.root = v;
    if (const char *v = arg_value(argc, argv, "--rom")) opt.rom = v;
    opt.start = has_arg(argc, argv, "--build");
    opt.tutorial = has_arg(argc, argv, "--show-tutorial");
    const char *capture = arg_value(argc, argv, "--capture");
    const char *delay = arg_value(argc, argv, "--capture-delay"); // seconds: a build under way
    const Uint64 capture_at = SDL_GetTicks() + (delay ? Uint64(std::atof(delay) * 1000) : 0);
    {
        BuilderUi ui(window, opt);
        ui.set_fonts(body, bold, display);
        bool quit = false;
        int frames = 0;
        while (!quit) {
            SDL_Event e;
            // idle: input, or 20 frames a second (the screen's glow moves); a build ~30
            if (ui.busy() || frames < 3 ? SDL_PollEvent(&e) : SDL_WaitEventTimeout(&e, 50)) {
                do {
                    ImGui_ImplSDL3_ProcessEvent(&e);
                    if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) quit = true;
                } while (SDL_PollEvent(&e));
            }
            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();
            ui.draw();
            ImGui::Render();
            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 10, 18, 33, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
            if (capture && ++frames >= 6 && SDL_GetTicks() >= capture_at) {
                if (SDL_Surface *shot = SDL_RenderReadPixels(renderer, nullptr)) {
                    SDL_SaveBMP(shot, capture);
                    SDL_DestroySurface(shot);
                }
                quit = true;
            }
            SDL_RenderPresent(renderer);
            if (!capture) ++frames;
            if (ui.busy()) SDL_Delay(30);
        }
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
