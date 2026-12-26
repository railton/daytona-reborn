#include "app/logo.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

extern const unsigned char kLogoPng[];
extern const size_t kLogoPngSize;

namespace app {
namespace {

struct Level {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

// The picture and its halves: ImGui's textures have no mipmaps, and a logo
// drawn at a third of its size from the full picture would shimmer.
const std::vector<Level> &levels() {
    static const std::vector<Level> all = [] {
        std::vector<Level> out;
        SDL_Surface *png = SDL_LoadPNG_IO(SDL_IOFromConstMem(kLogoPng, kLogoPngSize), true);
        SDL_Surface *rgba = png ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : nullptr;
        if (png) SDL_DestroySurface(png);
        if (!rgba) return out;
        Level full{rgba->w, rgba->h, std::vector<uint8_t>(size_t(rgba->w) * rgba->h * 4)};
        for (int y = 0; y < full.h; ++y)
            std::memcpy(&full.rgba[size_t(y) * full.w * 4], static_cast<const uint8_t *>(rgba->pixels) + size_t(y) * rgba->pitch,
                        size_t(full.w) * 4);
        SDL_DestroySurface(rgba);
        out.push_back(std::move(full));
        while (out.size() < 4) {
            const Level &a = out.back();
            Level b{a.w / 2, a.h / 2, {}};
            b.rgba.resize(size_t(b.w) * b.h * 4);
            for (int y = 0; y < b.h; ++y)
                for (int x = 0; x < b.w; ++x) {
                    const uint8_t *p = &a.rgba[(size_t(y) * 2 * a.w + x * 2) * 4], *q = p + size_t(a.w) * 4;
                    uint8_t *d = &b.rgba[(size_t(y) * b.w + x) * 4];
                    const int alpha = p[3] + p[7] + q[3] + q[7];
                    for (int c = 0; c < 3; ++c) // weighted by alpha: no dark or light fringe
                        d[c] = alpha ? uint8_t((p[c] * p[3] + p[4 + c] * p[7] + q[c] * q[3] + q[4 + c] * q[7] + alpha / 2) / alpha)
                                     : p[c];
                    d[3] = uint8_t((alpha + 2) / 4);
                }
            out.push_back(std::move(b));
        }
        return out;
    }();
    return all;
}

// Level i as a texture of the current ImGui context; the backend makes it
// and frees it with its own.
ImTextureData *texture(size_t i) {
    static std::unique_ptr<ImTextureData> made[4];
    auto &tex = made[i];
    if (tex && GImGui->UserTextures.contains(tex.get())) return tex.get();
    const Level &level = levels()[i];
    tex = std::make_unique<ImTextureData>(); // the first use, or a new context
    tex->Create(ImTextureFormat_RGBA32, level.w, level.h);
    std::memcpy(tex->GetPixels(), level.rgba.data(), level.rgba.size());
    tex->UseColors = true;
    tex->SetStatus(ImTextureStatus_WantCreate);
    ImGui::RegisterUserTexture(tex.get());
    return tex.get();
}

} // namespace

float logo_aspect() {
    const auto &all = levels();
    return all.empty() ? 1.6f : float(all[0].w) / float(all[0].h);
}

bool draw_logo(ImDrawList *draw, const ImVec2 &at, float height, float opacity) {
    const auto &all = levels();
    if (all.empty() || height < 1) return false;
    const float pixels = height * std::max(1.f, ImGui::GetIO().DisplayFramebufferScale.y);
    size_t i = 0;
    while (i + 1 < all.size() && float(all[i + 1].h) >= pixels) ++i;
    const float alpha = std::clamp(opacity * ImGui::GetStyle().Alpha, 0.f, 1.f);
    draw->AddImage(texture(i)->GetTexRef(), at, ImVec2(at.x + height * logo_aspect(), at.y + height), ImVec2(0, 0), ImVec2(1, 1),
                   IM_COL32(255, 255, 255, int(alpha * 255 + 0.5f)));
    return true;
}

} // namespace app
