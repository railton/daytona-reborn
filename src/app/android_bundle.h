// Android test builds made with scripts/docker-build-android.sh --bundle: the
// APK carries your ROM set, cars and texture pack as assets (bundle/, listed
// in bundle/manifest.txt, one path a line). At the first start each one is
// copied into the game's data folder (Config::pref_dir()), a file at a time
// and only when it is not there yet, so a later Browse or import replaces it
// for good. The ROM set becomes the chosen one when none is; the launcher
// then checks it as any other (check_rom_set). A build without the bundle has
// no manifest: nothing happens. For your own device only: never share such a
// build (rules 6 and 22).
#pragma once

#ifdef SDL_PLATFORM_ANDROID
#include "app/config.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string>

namespace app {

inline bool copy_bundled(const std::string &asset, const std::string &dest) {
    namespace fs = std::filesystem;
    using Stream = std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)>;
    Stream in(SDL_IOFromFile(asset.c_str(), "rb"), SDL_CloseIO);
    if (!in) return false;
    std::error_code ec;
    fs::create_directories(fs::path(dest).parent_path(), ec);
    const std::string part = dest + ".part";
    {
        Stream out(SDL_IOFromFile(part.c_str(), "wb"), SDL_CloseIO);
        if (!out) return false;
        static char buf[1 << 16];
        for (;;) {
            const size_t n = SDL_ReadIO(in.get(), buf, sizeof buf);
            if (n == 0) break;
            if (SDL_WriteIO(out.get(), buf, n) != n) return fs::remove(part, ec), false;
        }
        if (SDL_GetIOStatus(in.get()) == SDL_IO_STATUS_ERROR) return fs::remove(part, ec), false;
    }
    fs::rename(part, dest, ec);
    return !ec;
}

inline void install_bundle(Config &cfg) {
    size_t size = 0;
    char *text = static_cast<char *>(SDL_LoadFile("bundle/manifest.txt", &size));
    if (!text) return; // a build without the bundle
    const std::string manifest(text, size);
    SDL_free(text);
    const std::string base = Config::pref_dir();
    const std::string rom = std::string("roms/") + M2_ROMSET + ".zip";
    std::istringstream lines(manifest);
    int copied = 0, failed = 0;
    for (std::string rel; std::getline(lines, rel);) {
        if (rel.empty() || rel.find("..") != std::string::npos) continue;
        const std::string dest = base + rel;
        std::error_code ec;
        if (!std::filesystem::exists(dest, ec)) {
            if (copy_bundled("bundle/" + rel, dest)) ++copied;
            else {
                ++failed;
                std::fprintf(stderr, "daytona: bundle: cannot copy %s: %s\n", rel.c_str(), SDL_GetError());
                continue;
            }
        }
        if (rel == rom && cfg.rom_path.empty()) {
            cfg.rom_path = dest;
            cfg.save();
        }
    }
    if (copied || failed) std::printf("daytona: bundle: %d files copied to %s, %d failed\n", copied, base.c_str(), failed);
}

} // namespace app
#endif
