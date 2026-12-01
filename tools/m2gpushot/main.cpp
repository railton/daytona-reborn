// m2gpushot: the game headless with the hardware renderer, saving frames as
// raw dumps (scripts/rgb2png.py converts them). Same inputs, same frames as
// m2run, whose dumps come from the software renderer: compare the two.
//
//   m2gpushot IMAGES_DIR FRAMES --dump DIR --every N [--inputs scripts/inputs/X.txt]
//             [--aspect W:H [--hud-edges] [--stretch-backdrop]] [--scale N] [--nvram DIR] [--dump-from FRAME]
//             [--draw-distance N] [--draw-budget N] [--scenery-log FILE] [--original-selection]
//             [--msaa N] [--aniso N] [--smooth-cars] [--car-reflections] [--sharp-car-textures] [--smooth-2d] [--car-shadows]
//             [--car-shadows-and-game-shadow] [--bloom] [--crt] [--window WxH] [--pixels WxH]
//             [--hires-textures PACK] [--fsr [--sharpen N]] [--hdr10 [--hdr10-paper-white N] [--hdr10-peak N]]
//   m2gpushot - 0 --hdr-check: the HDR10 output's shader (hdr10_compose.hlsl)
//             against app::hdr10_pq_expanded on every 8-bit grey and colour ramp
//   m2gpushot IMAGES_DIR FRAMES --bench-display N [--window WxH] [--pixels WxH | --scale N] [--sharpen N] ...
//   m2gpushot - 0 --quality-probe WxH: the automatic quality's measurement
//             (app/gpu/quality_probe.h) for a WxH screen; no game is run
//   m2gpushot IMAGES_DIR FRAMES --bench [--inputs ...] [--aspect ...] [--scale N]
//
// --scale N: the internal resolution enhancement (1-4); dumps are N times
// wider and taller. --nvram DIR: start from the game's saved settings EEPROM
// and backup RAM (ioboard_eeprom.bin, backup_ram.bin, as the app saves them
// in its data folder), e.g. a cabinet type set in test mode.
//
// --bloom, --crt: the display passes (GpuRenderer::present); the dumps are
// then the window, --window WxH (1920x1080), the frame letterboxed in it.
//
// --fsr: the window's scaling through AMD FSR 1 (GpuRenderer::upscale), as
// Settings > Display > Upscaling; --sharpen N its sharpening, percent (50).
// The dumps are then the window as with --bloom.
//
// --hdr10: the window through the game's HDR10 output (Hdr10Present, as main.cpp with HDR on): the
// bloom's glow added in light, the shoulder to --hdr10-peak (500 cd/m2), the game's white at
// --hdr10-paper-white (200); a peak at or below the paper white: no expansion and the glow in the
// 8-bit picture, as the HDR10 output before 0.25. The dumps are then R10G10B10A2 words (red in the
// low bits; PQ, BT.2020: ffmpeg's x2bgr10le) of the window.
//
// --bench-display N: after FRAMES frames, the last one shown in the window N
// times in each way (bilinear blit, FSR 1 with and without RCAS, RCAS alone
// at 1:1, and each again with the bloom), interleaved in blocks; the GPU
// milliseconds a frame, median of the blocks.
//
// --bench draws every frame through the GPU, with no readback, and reports
// the time in the game (logic, geometrizer, CPU tilemap layers), in the
// renderer on the CPU (vertices, uploads) and waiting for the GPU.
//
// SDL_GPU without a window: an offscreen texture is drawn and read back.

#include "app/gpu/gpu_renderer.h"
#include "app/gpu/hdr10_present.h"
#include "app/gpu/quality_probe.h"
#include "runtime/game_loop.h"
#include "../common/input_script.h"
#include "../common/nvram.h"
#include "../common/scenery_log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <vector>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: m2gpushot IMAGES_DIR FRAMES --dump DIR --every N [--inputs FILE]\n");
        return 2;
    }
    const std::string dir = argv[1];
    const uint64_t frames = std::strtoull(argv[2], nullptr, 10);
    std::string dump_dir, inputs_path, nvram_dir, scenery_log_path;
    uint32_t draw_budget = 0;
    uint64_t every = 0, dump_from = 0;
    int scale = 1;
    std::string hires_path; // --hires-textures: a high-resolution texture pack (app/gpu/hires_textures.h)
    int pixels_w = 0, pixels_h = 0; // --pixels WxH: the 3D drawn at that size, as the native mode does
    int window_w = 1920, window_h = 1080; // --bloom, --crt: the window the frame is shown in
    bool bloom = false, crt = false, fsr = false;
    int sharpen = 50;
    bool hdr10 = false;
    float hdr10_paper = 200.f, hdr10_peak = 500.f;
    uint64_t bench_display = 0;
    int msaa = 1, aniso = 1; // the MSAA and texture filtering enhancements (GpuRenderer::init, set_anisotropy)
    bool smooth_cars = false, car_reflections = false; // GpuRenderer::set_car_shading
    double aspect = 0;
    bool hud_edges = false, stretch = false, bench = false, original_selection = false;
    for (int i = 3; i < argc; i++) {
        if (!std::strcmp(argv[i], "--draw-budget") && i + 1 == argc) {
            std::fprintf(stderr, "m2gpushot: --draw-budget needs a value\n");
            return 2;
        }
        if (!std::strcmp(argv[i], "--bench")) bench = true;
        if (!std::strcmp(argv[i], "--hud-edges")) hud_edges = true;
        if (!std::strcmp(argv[i], "--stretch-backdrop")) stretch = true;
        if (!std::strcmp(argv[i], "--original-selection")) original_selection = true;
    }
    // options with a value take the next argument; switches none (read in
    // the loops before and after); anything else is skipped on its own, so an
    // option's place on the command line never changes what is read
    auto is_switch = [](const char *a) {
        for (const char *s : {"--hud-edges", "--stretch-backdrop", "--bench", "--original-selection", "--smooth-cars",
                              "--car-reflections", "--sharp-car-textures", "--smooth-2d", "--car-shadows",
                              "--car-shadows-and-game-shadow", "--bloom", "--crt", "--fsr", "--hdr10"})
            if (!std::strcmp(a, s)) return true;
        return false;
    };
    for (int i = 3; i + 1 < argc; ++i) {
        if (is_switch(argv[i]) || std::strncmp(argv[i], "--", 2) != 0) continue;
        if (!std::strcmp(argv[i], "--aspect")) {
            double a = 0, b = 0;
            if (std::sscanf(argv[i + 1], "%lf:%lf", &a, &b) == 2 && b > 0) aspect = a / b;
        }
        if (!std::strcmp(argv[i], "--dump")) dump_dir = argv[i + 1];
        else if (!std::strcmp(argv[i], "--every")) every = std::strtoull(argv[i + 1], nullptr, 10);
        else if (!std::strcmp(argv[i], "--dump-from")) dump_from = std::strtoull(argv[i + 1], nullptr, 10);
        else if (!std::strcmp(argv[i], "--inputs")) inputs_path = argv[i + 1];
        else if (!std::strcmp(argv[i], "--nvram")) nvram_dir = argv[i + 1];
        else if (!std::strcmp(argv[i], "--scale")) scale = std::clamp(std::atoi(argv[i + 1]), 1, 4);
        else if (!std::strcmp(argv[i], "--msaa")) msaa = std::clamp(std::atoi(argv[i + 1]), 1, 8);
        else if (!std::strcmp(argv[i], "--aniso")) aniso = std::clamp(std::atoi(argv[i + 1]), 1, 16);
        else if (!std::strcmp(argv[i], "--window")) std::sscanf(argv[i + 1], "%dx%d", &window_w, &window_h);
        else if (!std::strcmp(argv[i], "--pixels")) std::sscanf(argv[i + 1], "%dx%d", &pixels_w, &pixels_h);
        else if (!std::strcmp(argv[i], "--hires-textures")) hires_path = argv[i + 1];
        else if (!std::strcmp(argv[i], "--hdr10-paper-white")) hdr10_paper = std::clamp(float(std::atof(argv[i + 1])), 80.f, 400.f);
        else if (!std::strcmp(argv[i], "--hdr10-peak")) hdr10_peak = std::clamp(float(std::atof(argv[i + 1])), 80.f, 2000.f);
        else if (!std::strcmp(argv[i], "--sharpen")) sharpen = std::clamp(std::atoi(argv[i + 1]), 0, 100);
        else if (!std::strcmp(argv[i], "--bench-display")) bench_display = std::strtoull(argv[i + 1], nullptr, 10);
        else if (!std::strcmp(argv[i], "--draw-distance")) rt::GameLoop::set_draw_distance(std::atoi(argv[i + 1]));
        else if (!std::strcmp(argv[i], "--scenery-log")) scenery_log_path = argv[i + 1];
        else if (!std::strcmp(argv[i], "--draw-budget")) {
            if (!rt::parse_scenery_budget(argv[i + 1], draw_budget)) {
                std::fprintf(stderr, "m2gpushot: --draw-budget needs 0 (Automatic) or 1..1000000\n");
                return 2;
            }
        }
    }
    bool probe_only = false;
    for (int i = 3; i < argc; ++i) probe_only |= !std::strcmp(argv[i], "--quality-probe") || !std::strcmp(argv[i], "--hdr-check");
    if (!bench && !probe_only && !bench_display && (dump_dir.empty() || !every)) {
        std::fprintf(stderr, "m2gpushot: --dump DIR and --every N (or --bench) are needed\n");
        return 2;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "m2gpushot: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GPUDevice *dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL,
                                             false, nullptr);
    if (!dev) {
        std::fprintf(stderr, "m2gpushot: SDL_CreateGPUDevice: %s\n", SDL_GetError());
        return 1;
    }
    std::printf("m2gpushot: GPU driver %s\n", SDL_GetGPUDeviceDriver(dev));
    for (int i = 3; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--quality-probe")) {
            int pw = 1920, ph = 1080;
            std::sscanf(argv[i + 1], "%dx%d", &pw, &ph);
            app::QualityProbe probe;
            const char *driver = SDL_GetGPUDeviceDriver(dev);
            probe.start(dev, pw, ph, !std::strcmp(driver, "vulkan") || !std::strcmp(driver, "direct3d12"));
            const auto t0 = SDL_GetTicks();
            while (probe.running()) probe.step();
            const auto &t = probe.times();
            static const char *names[] = {"original", "medium", "high", "maximum"};
            const auto mx = probe.size_of(app::QualityProbe::Stage::Maximum);
            std::printf("m2gpushot: %s; maximum (%dx%d) %.2f ms, high %.2f ms, medium %.2f ms a frame; level %s; "
                        "%llu ms%s%s\n",
                        probe.gpu_name().c_str(), mx.w, mx.h, t.maximum, t.high, t.medium, names[int(probe.level())],
                        static_cast<unsigned long long>(SDL_GetTicks() - t0),
                        probe.stage() == app::QualityProbe::Stage::Failed ? "; failed: " : "", probe.error().c_str());
            SDL_DestroyGPUDevice(dev);
            return probe.stage() == app::QualityProbe::Stage::Failed;
        }
    for (int i = 3; i < argc; ++i)
        if (!std::strcmp(argv[i], "--hdr-check")) {
            // 256 x 4 texels: grey, red, green and blue ramps 0..255; a glow of 0.25 on the right half
            constexpr Uint32 w = 256, h = 4;
            constexpr float paper = 200.f, peak = 500.f, glow_light = 0.25f;
            app::Hdr10Present hdr(dev, paper);
            hdr.set_range(paper, peak);
            SDL_GPUTexture *scene = hdr.init() ? hdr.scene(w, h) : nullptr;
            SDL_GPUTextureCreateInfo ti{SDL_GPU_TEXTURETYPE_2D, app::Hdr10Present::output_format,
                                        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, w, h, 1, 1, SDL_GPU_SAMPLECOUNT_1, 0};
            SDL_GPUTexture *out = SDL_CreateGPUTexture(dev, &ti);
            ti.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
            ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
            SDL_GPUTexture *glow = SDL_CreateGPUTexture(dev, &ti);
            SDL_GPUTransferBufferCreateInfo up{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, w * h * 4, 0};
            SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(dev, &up);
            up.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
            SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(dev, &up);
            if (!scene || !out || !glow || !upload || !download) {
                std::fprintf(stderr, "m2gpushot: HDR check setup failed: %s\n", SDL_GetError());
                return 1;
            }
            auto *px = static_cast<uint8_t *>(SDL_MapGPUTransferBuffer(dev, upload, false));
            for (Uint32 y = 0; y < h; ++y)
                for (Uint32 x = 0; x < w; ++x) { // B8G8R8A8 in memory
                    uint8_t *p = px + (y * w + x) * 4;
                    const uint8_t v = uint8_t(x);
                    p[2] = y == 0 || y == 1 ? v : 0, p[1] = y == 0 || y == 2 ? v : 0, p[0] = y == 0 || y == 3 ? v : 0;
                    p[3] = 255;
                }
            SDL_UnmapGPUTransferBuffer(dev, upload);
            SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev);
            SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
            SDL_GPUTextureTransferInfo src{upload, 0, w, h};
            SDL_GPUTextureRegion region{};
            region.texture = scene, region.w = w, region.h = h, region.d = 1;
            SDL_UploadToGPUTexture(copy, &src, &region, false);
            SDL_EndGPUCopyPass(copy);
            SDL_GPUColorTargetInfo ct{};
            ct.texture = glow, ct.load_op = SDL_GPU_LOADOP_CLEAR, ct.store_op = SDL_GPU_STOREOP_STORE;
            ct.clear_color = SDL_FColor{glow_light, glow_light, glow_light, 1};
            SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr));
            hdr.set_glow(glow, 1.0f, float(w / 2), 0, float(w / 2), float(h), float(w), float(h));
            if (!hdr.compose(cmd, out)) {
                std::fprintf(stderr, "m2gpushot: HDR compose failed: %s\n", SDL_GetError());
                return 1;
            }
            copy = SDL_BeginGPUCopyPass(cmd);
            region.texture = out;
            SDL_GPUTextureTransferInfo dst{download, 0, w, h};
            SDL_DownloadFromGPUTexture(copy, &region, &dst);
            SDL_EndGPUCopyPass(copy);
            SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
            SDL_WaitForGPUFences(dev, true, &fence, 1);
            SDL_ReleaseGPUFence(dev, fence);
            const auto *words = static_cast<const uint32_t *>(SDL_MapGPUTransferBuffer(dev, download, false));
            int worst = 0, worst_x = 0, worst_y = 0;
            for (Uint32 y = 0; y < h; ++y)
                for (Uint32 x = 0; x < w; ++x) {
                    const uint32_t wd = words[y * w + x]; // R10G10B10A2: red in the low bits
                    const int got[3] = {int(wd & 1023u), int((wd >> 10) & 1023u), int((wd >> 20) & 1023u)};
                    const uint8_t v = uint8_t(x);
                    const float g = x >= w / 2 ? glow_light : 0.f;
                    const app::Hdr10Rgb ref = app::hdr10_pq_expanded(
                        y == 0 || y == 1 ? v : 0, y == 0 || y == 2 ? v : 0, y == 0 || y == 3 ? v : 0, paper, peak, {g, g, g});
                    const float want[3] = {ref.r, ref.g, ref.b};
                    for (int c = 0; c < 3; ++c) {
                        const int d = std::abs(got[c] - int(std::lround(want[c] * 1023.f)));
                        if (d > worst) worst = d, worst_x = int(x), worst_y = int(y);
                    }
                }
            SDL_UnmapGPUTransferBuffer(dev, download);
            std::printf("m2gpushot: HDR10 shader vs app::hdr10_pq_expanded (%s, paper white %.0f, peak %.0f cd/m2, "
                        "glow %.2f on half): %u pixels, worst difference %d of 1023 codes (at %d,%d)\n",
                        SDL_GetGPUDeviceDriver(dev), double(paper), double(peak), double(glow_light), w * h, worst,
                        worst_x, worst_y);
            hdr.reset();
            SDL_DestroyGPUDevice(dev);
            return worst > 1;
        }
    app::GpuRenderer gpu;
    if (!gpu.init(dev, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, msaa)) {
        std::fprintf(stderr, "m2gpushot: %s\n", gpu.error().c_str());
        return 1;
    }
    gpu.set_anisotropy(aniso);
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--smooth-cars")) smooth_cars = true;
        if (!std::strcmp(argv[i], "--car-reflections")) car_reflections = true;
        if (!std::strcmp(argv[i], "--sharp-car-textures")) gpu.set_car_textures(true);
        if (!std::strcmp(argv[i], "--smooth-2d")) gpu.set_smooth_2d(true);
        if (!std::strcmp(argv[i], "--car-shadows")) gpu.set_car_shadows(true, true);
        if (!std::strcmp(argv[i], "--car-shadows-and-game-shadow")) gpu.set_car_shadows(true, false);
        if (!std::strcmp(argv[i], "--bloom")) bloom = true;
        if (!std::strcmp(argv[i], "--crt")) crt = true;
        if (!std::strcmp(argv[i], "--fsr")) fsr = true;
        if (!std::strcmp(argv[i], "--hdr10")) hdr10 = true;
    }
    const bool post = bloom || crt || fsr || bench_display || hdr10;
    gpu.set_car_shading(smooth_cars, car_reflections);
    if (!hires_path.empty() && !gpu.load_hires_textures(hires_path)) {
        std::fprintf(stderr, "m2gpushot: %s\n", gpu.error().c_str());
        return 1;
    }
    if (msaa > 1 || aniso > 1) std::printf("m2gpushot: MSAA %dx, anisotropic %dx\n", gpu.msaa(), aniso);
    constexpr int H = rt::GameLoop::kHeight;
    const int W = rt::GameLoop::kWidth + 2 * rt::GameLoop::wide_margin(aspect);
    const int SW = pixels_w > 0 ? pixels_w : W * scale, SH = pixels_w > 0 ? pixels_h : H * scale; // the target
    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = Uint32(SW);
    ti.height = Uint32(SH);
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    SDL_GPUTexture *target = SDL_CreateGPUTexture(dev, &ti);
    const int OW = post ? window_w : SW, OH = post ? window_h : SH; // the dumps
    SDL_GPUTexture *window = nullptr, *hdr_out = nullptr;
    app::Hdr10Present hdr(dev, hdr10_paper);
    const bool hdr_glow = hdr10 && hdr10_peak > hdr10_paper; // the glow in light, as main.cpp (pf.glow_outside)
    if (hdr10) {
        hdr.set_range(hdr10_paper, hdr10_peak);
        window = hdr.init() ? hdr.scene(Uint32(OW), Uint32(OH)) : nullptr; // the window is the HDR output's scene
        SDL_GPUTextureCreateInfo oi{SDL_GPU_TEXTURETYPE_2D, app::Hdr10Present::output_format, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                                    Uint32(OW), Uint32(OH), 1, 1, SDL_GPU_SAMPLECOUNT_1, 0};
        hdr_out = SDL_CreateGPUTexture(dev, &oi);
        if (!window || !hdr_out) {
            std::fprintf(stderr, "m2gpushot: HDR10 output setup failed: %s\n", SDL_GetError());
            return 1;
        }
    } else if (post) {
        ti.width = Uint32(OW), ti.height = Uint32(OH);
        window = SDL_CreateGPUTexture(dev, &ti);
    }
    SDL_GPUTransferBufferCreateInfo tbi{};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    tbi.size = Uint32(OW) * Uint32(OH) * 4;
    SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(dev, &tbi);
    if (!target || !download) {
        std::fprintf(stderr, "m2gpushot: %s\n", SDL_GetError());
        return 1;
    }

    // the frame shown in the window as the game shows it (main.cpp): FSR 1
    // first if asked, then the display passes or the plain blit
    const double fit = std::min(double(OW) / W, double(OH) / H);
    const int dw = int(W * fit), dh = int(H * fit);
    const SDL_Rect dest{(OW - dw) / 2, (OH - dh) / 2, dw, dh};
    auto show = [&](SDL_GPUCommandBuffer *cmd, bool use_fsr, float sharp, bool use_bloom, bool use_crt) {
        SDL_GPUTexture *source = target;
        Uint32 sw_ = Uint32(SW), sh_ = Uint32(SH);
        if (use_fsr) {
            app::GpuRenderer::UpscaleFrame uf;
            uf.source = target;
            uf.src_w = uf.tex_w = Uint32(SW), uf.src_h = uf.tex_h = Uint32(SH);
            uf.dst_w = Uint32(dest.w), uf.dst_h = Uint32(dest.h);
            uf.sharpen = sharp;
            if (SDL_GPUTexture *scaled = gpu.upscale(cmd, uf)) source = scaled, sw_ = uf.dst_w, sh_ = uf.dst_h;
        }
        if (use_bloom || use_crt) {
            app::GpuRenderer::PostFrame pf;
            pf.source = source;
            pf.target = window;
            pf.dest = dest;
            pf.lines = H;
            pf.bloom = use_bloom ? 0.35f : 0.0f;
            pf.crt = use_crt ? 1.0f : 0.0f;
            pf.glow_outside = hdr_glow && pf.bloom > 0;
            hdr.set_glow(nullptr, 0, 0, 0, 0, 0, 0, 0);
            if (gpu.present(cmd, pf)) {
                if (pf.glow_outside)
                    hdr.set_glow(gpu.glow(), pf.bloom, float(dest.x), float(dest.y), float(dest.w), float(dest.h), float(OW), float(OH));
                return;
            }
            std::fprintf(stderr, "m2gpushot: present failed\n");
        }
        SDL_GPUBlitInfo blit{};
        blit.source.texture = source;
        blit.source.w = sw_, blit.source.h = sh_;
        blit.destination.texture = window;
        blit.destination.x = Uint32(dest.x), blit.destination.y = Uint32(dest.y);
        blit.destination.w = Uint32(dest.w), blit.destination.h = Uint32(dest.h);
        blit.load_op = SDL_GPU_LOADOP_CLEAR;
        blit.clear_color = SDL_FColor{0, 0, 0, 1};
        blit.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd, &blit);
    };

    try {
        rt::GameLoop game(dir);
        game.set_draw_budget(draw_budget);
        game.board().scenery()->original_selection = original_selection;
        tools::SceneryLog scenery_log(scenery_log_path);
        scenery_log.attach(game);
        if (!nvram_dir.empty()) tools::load_nvram(game, nvram_dir);
        game.board().video().set_external_3d(true, true);
        game.set_aspect(aspect);
        game.set_hud_edges(hud_edges);
        game.set_stretch_backdrop(stretch);
        tools::Script script;
        if (!inputs_path.empty()) script.load(inputs_path);
        if (bench) {
            using clk = std::chrono::steady_clock;
            double t_game = 0, t_cpu = 0, t_wait = 0;
            // the CPU tilemap work inside the game's frame (Video's own timers, nanoseconds)
            game.board().video().set_profile_clock([]() -> uint64_t {
                return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch()).count());
            });
            double t_tile_cache = 0, t_tile_draw = 0, t_composite = 0;
            std::vector<double> frame_ms; // the game's frame and the renderer's CPU work, each frame
            frame_ms.reserve(size_t(frames));
            SDL_GPUFence *last = nullptr;
            const auto t0 = clk::now();
            for (uint64_t f = 0; f < frames; f++) {
                const auto a = clk::now();
                game.run_frame(script.at(game.board().frame()));
                const auto b = clk::now();
                if (game.board().frame() >= dump_from)
                    scenery_log.write(game);
                const rt::VideoProfile &vp = game.board().video().last_profile();
                t_tile_cache += double(vp.tile_cache) * 1e-9;
                t_tile_draw += double(vp.tile_draw) * 1e-9;
                t_composite += double(vp.composite) * 1e-9;
                if (last) { // one frame in flight, as a window would have
                    SDL_WaitForGPUFences(dev, true, &last, 1);
                    SDL_ReleaseGPUFence(dev, last);
                }
                const auto c = clk::now();
                SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev);
                gpu.set_light(game.board().light());
                gpu.render(cmd, target, W, H, game.board().video(), scale, pixels_w > 0 ? SW : 0, pixels_w > 0 ? SH : 0);
                last = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
                const auto d = clk::now();
                t_game += std::chrono::duration<double>(b - a).count();
                t_wait += std::chrono::duration<double>(c - b).count();
                t_cpu += std::chrono::duration<double>(d - c).count();
                frame_ms.push_back(std::chrono::duration<double>((b - a) + (d - c)).count() * 1e3);
            }
            if (last) SDL_WaitForGPUFences(dev, true, &last, 1), SDL_ReleaseGPUFence(dev, last);
            const double total = std::chrono::duration<double>(clk::now() - t0).count();
            std::printf("m2gpushot: %" PRIu64 " frames in %.2f s (%.0f frames/s); per frame: game %.2f ms, "
                        "renderer CPU %.2f ms, waiting for the GPU %.2f ms\n",
                        frames, total, double(frames) / total, t_game * 1e3 / double(frames),
                        t_cpu * 1e3 / double(frames), t_wait * 1e3 / double(frames));
            if (!frame_ms.empty()) { // the slow frames: the game's and the renderer's CPU time
                std::vector<double> sorted = frame_ms;
                std::sort(sorted.begin(), sorted.end());
                auto at = [&](double q) { return sorted[std::min(sorted.size() - 1, size_t(q * double(sorted.size())))]; };
                size_t over = 0;
                for (double t : frame_ms) over += t > 1000.0 / 57.52 * 0.5;
                std::printf("m2gpushot: game + renderer CPU per frame: median %.2f ms, p95 %.2f ms, p99 %.2f ms, "
                            "max %.2f ms; %zu frames over half a frame (8.7 ms)\n",
                            at(0.5), at(0.95), at(0.99), sorted.back(), over);
            }
            std::printf("m2gpushot: of the game's time, CPU tilemaps per frame: decoding layers %.2f ms, "
                        "drawing them %.2f ms, composing %.2f ms\n",
                        t_tile_cache * 1e3 / double(frames), t_tile_draw * 1e3 / double(frames),
                        t_composite * 1e3 / double(frames));
            gpu.shutdown();
            SDL_DestroyGPUDevice(dev);
            return 0;
        }
        if (bench_display) {
            for (uint64_t f = 0; f < frames; f++) game.run_frame(script.at(game.board().frame()));
            SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev);
            gpu.set_light(game.board().light());
            gpu.render(cmd, target, W, H, game.board().video(), scale, pixels_w > 0 ? SW : 0, pixels_w > 0 ? SH : 0);
            SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
            SDL_WaitForGPUFences(dev, true, &fence, 1);
            SDL_ReleaseGPUFence(dev, fence);
            struct Way { const char *name; bool fsr; float sharpen; bool bloom; };
            const float sharp = float(sharpen) / 100.0f;
            const Way ways[] = {{"bilinear", false, 0, false}, {"FSR 1 EASU", true, 0, false},
                                {"FSR 1 EASU + RCAS", true, sharp, false}, {"bilinear + bloom", false, 0, true},
                                {"FSR 1 EASU + RCAS + bloom", true, sharp, true}};
            constexpr int kWays = int(sizeof ways / sizeof ways[0]);
            constexpr int kBlocks = 8; // interleaved: each way's blocks spread over the run
            const uint64_t per_block = std::max<uint64_t>(1, bench_display / kBlocks);
            std::vector<double> ms[kWays];
            for (int w = 0; w < kWays; w++) { // warm-up: pipelines and textures made
                SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(dev);
                show(c, ways[w].fsr, ways[w].sharpen, ways[w].bloom, false);
                SDL_GPUFence *fw = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
                SDL_WaitForGPUFences(dev, true, &fw, 1);
                SDL_ReleaseGPUFence(dev, fw);
            }
            for (int b = 0; b < kBlocks; b++)
                for (int w = 0; w < kWays; w++) {
                    const auto t0 = std::chrono::steady_clock::now();
                    for (uint64_t k = 0; k < per_block; k++) {
                        SDL_GPUCommandBuffer *c = SDL_AcquireGPUCommandBuffer(dev);
                        show(c, ways[w].fsr, ways[w].sharpen, ways[w].bloom, false);
                        if (k + 1 < per_block) SDL_SubmitGPUCommandBuffer(c);
                        else {
                            SDL_GPUFence *fw = SDL_SubmitGPUCommandBufferAndAcquireFence(c);
                            SDL_WaitForGPUFences(dev, true, &fw, 1);
                            SDL_ReleaseGPUFence(dev, fw);
                        }
                    }
                    ms[w].push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() *
                                    1e3 / double(per_block));
                }
            std::printf("m2gpushot: frame %dx%d shown at %dx%d in a %dx%d window, sharpening %d %%; "
                        "%d blocks of %" PRIu64 " each, median ms a frame:\n",
                        SW, SH, dest.w, dest.h, OW, OH, sharpen, kBlocks, per_block);
            for (int w = 0; w < kWays; w++) {
                std::sort(ms[w].begin(), ms[w].end());
                std::printf("m2gpushot:   %-28s %.4f ms (min %.4f, max %.4f)\n", ways[w].name,
                            (ms[w][kBlocks / 2 - 1] + ms[w][kBlocks / 2]) / 2, ms[w].front(), ms[w].back());
            }
            gpu.shutdown();
            SDL_DestroyGPUDevice(dev);
            return 0;
        }
        for (uint64_t f = 0; f < frames; f++) {
            game.run_frame(script.at(game.board().frame()));
            if (game.board().frame() >= dump_from) scenery_log.write(game);
            if (game.board().frame() < dump_from || game.board().frame() % every) continue;
            SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(dev);
            gpu.set_light(game.board().light());
            gpu.render(cmd, target, W, H, game.board().video(), scale, pixels_w > 0 ? SW : 0, pixels_w > 0 ? SH : 0);
            if (post) show(cmd, fsr, float(sharpen) / 100.0f, bloom, crt);
            if (hdr10 && !hdr.compose(cmd, hdr_out)) {
                std::fprintf(stderr, "m2gpushot: HDR compose failed: %s\n", SDL_GetError());
                return 1;
            }
            SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
            SDL_GPUTextureRegion src{};
            src.texture = hdr10 ? hdr_out : post ? window : target;
            src.w = Uint32(OW);
            src.h = Uint32(OH);
            src.d = 1;
            SDL_GPUTextureTransferInfo dst{};
            dst.transfer_buffer = download;
            dst.pixels_per_row = Uint32(OW);
            SDL_DownloadFromGPUTexture(copy, &src, &dst);
            SDL_EndGPUCopyPass(copy);
            SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
            SDL_WaitForGPUFences(dev, true, &fence, 1);
            SDL_ReleaseGPUFence(dev, fence);
            char path[512];
            std::snprintf(path, sizeof path, "%s/run_%05" PRIu64 ".rgb", dump_dir.c_str(), game.board().frame());
            if (FILE *d = std::fopen(path, "wb")) {
                const void *p = SDL_MapGPUTransferBuffer(dev, download, false);
                std::fwrite(p, 4, size_t(OW) * size_t(OH), d);
                SDL_UnmapGPUTransferBuffer(dev, download);
                std::fclose(d);
            }
        }
        std::printf("m2gpushot: %" PRIu64 " frames\n", frames);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "m2gpushot: %s\n", e.what());
        return 1;
    }
    gpu.shutdown();
    SDL_ReleaseGPUTransferBuffer(dev, download);
    SDL_ReleaseGPUTexture(dev, target);
    if (window && !hdr10) SDL_ReleaseGPUTexture(dev, window); // with --hdr10 the window is hdr's scene
    if (hdr_out) SDL_ReleaseGPUTexture(dev, hdr_out);
    hdr.reset();
    SDL_DestroyGPUDevice(dev);
    SDL_Quit();
    return 0;
}
