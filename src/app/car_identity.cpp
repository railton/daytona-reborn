// app/custom_cars.h's car_identity and match_car: no SDL and no renderer, so
// the headless tools (m2run --car) build them too.
#include "app/custom_cars.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace app {

namespace fs = std::filesystem;

namespace {
// FNV-1a 64: car_identity's hash, the same on every platform
void fnv1a(uint64_t &h, const void *data, size_t n) {
    const auto *p = static_cast<const unsigned char *>(data);
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
}
} // namespace

std::string car_identity(const std::string &folder_path) {
    const fs::path root = fs::u8path(folder_path);
    uint64_t h = 14695981039346656037ull;
    std::vector<char> buffer(1 << 16);
    for (const char *file : {"bodies.m2car", "liveries.rgba", "wheel.m2car"}) {
        fnv1a(h, file, std::strlen(file) + 1); // the name and its end
        std::ifstream f(root / file, std::ios::binary);
        if (!f) {
            if (!std::strcmp(file, "bodies.m2car")) return {};
            fnv1a(h, "-", 1); // missing, not empty
            continue;
        }
        f.seekg(0, std::ios::end);
        const auto size = uint64_t(f.tellg());
        f.seekg(0);
        unsigned char le[8];
        for (int i = 0; i < 8; ++i) le[i] = uint8_t(size >> (8 * i));
        fnv1a(h, le, sizeof le);
        while (f) {
            f.read(buffer.data(), std::streamsize(buffer.size()));
            fnv1a(h, buffer.data(), size_t(f.gcount()));
        }
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", (unsigned long long)h);
    return text;
}

CarMatch match_car(const CustomCarList &list, const std::string &folder, const std::string &id, const CustomCar **found) {
    if (found) *found = nullptr;
    for (const auto &c : list.cars)
        if (c.folder == folder) {
            if (c.id != id) return CarMatch::Different;
            if (found) *found = &c;
            return CarMatch::Same;
        }
    return CarMatch::Missing;
}

} // namespace app
