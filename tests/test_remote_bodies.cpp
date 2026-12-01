// Online: the other players' custom cars drawn in their cars
// (OpponentBodies::replace_remote). Synthetic polygons and bodies only.
#include "app/gpu/opponent_bodies.h"
#include "runtime/car_tags.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(x) \
    do { \
        if (!(x)) ++failures, std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); \
    } while (0)

namespace {
// a body of `n` triangles side by side, facing the camera from z +1 (the car's front, model space)
std::string body(int n, int surface) {
    std::string s = std::to_string(n) + "\n";
    for (int i = 0; i < n; ++i) {
        const float x = -1.0f + 2.0f * float(i) / float(n);
        char line[256];
        std::snprintf(line, sizeof line, "3 %d 1  %.3f 0 0.5 0 0  %.3f 1 0.5 0 1  %.3f 0 0.5 1 0\n", surface, x, x,
                      x + 0.05f);
        s += line;
    }
    return s;
}
void folder(const fs::path &dir, int whole, int near, int mid, int surface) {
    fs::create_directories(dir);
    std::ofstream(dir / "bodies.m2car") << "M2CAR1\n" << body(whole, surface) << body(whole, surface) << body(whole, surface);
    if (near) std::ofstream(dir / "lod.m2car") << "M2CAR1\n" << body(near, surface) << body(mid, surface) << body(mid, surface);
    std::ofstream atlas(dir / "liveries.rgba", std::ios::binary);
    const std::string zeros(app::OpponentBodies::atlas_bytes, '\0');
    atlas.write(zeros.data(), std::streamsize(zeros.size()));
}
uint32_t record(unsigned slot) { return rt::online::kCarRecords + slot * rt::online::kCarRecordSize; }
// one face of an opponent's model: a part, its record, its emission (command), at camera depth z
rt::GeoPoly model_face(uint32_t part, unsigned slot, uint32_t command, float z) {
    rt::GeoPoly p;
    p.mobile_key = {part, record(slot), 0};
    p.object_command = command;
    p.window = 1;
    p.num_vertices = p.source_num_vertices = 3;
    // the matrix: identity rotation, the car at depth z (camera space)
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, z};
    std::copy(m, m + 12, p.object_matrix);
    const float corners[3][3] = {{0, 0, 1}, {1, 0, 1}, {0, 1, 1}};
    for (int k = 0; k < 3; ++k) {
        p.v[k].x = corners[k][0], p.v[k].y = corners[k][1], p.v[k].p[0] = z + corners[k][2];
        for (int a = 0; a < 3; ++a) p.source_v[k][a] = corners[k][a];
    }
    p.luma = 100;
    return p;
}
size_t count_texture(const std::vector<rt::GeoPoly> &scene, uint32_t command, int first, int last) {
    size_t n = 0;
    for (const auto &p : scene)
        if (p.object_command == command && p.local_texture >= first && p.local_texture <= last) ++n;
    return n;
}
size_t count_command(const std::vector<rt::GeoPoly> &scene, uint32_t command) {
    size_t n = 0;
    for (const auto &p : scene) n += p.object_command == command;
    return n;
}
} // namespace

int main() {
    const fs::path dir = fs::temp_directory_path() / "test_remote_bodies";
    fs::remove_all(dir);
    // car 2: whole 40 faces, near 20, mid 10; car 3: whole 30 faces, no lod.m2car
    folder(dir / "two", 40, 20, 10, 1);
    folder(dir / "three", 30, 0, 0, 2);
    app::OpponentBodies whole2, near2, mid2, whole3;
    CHECK(whole2.load((dir / "two").string(), 32768));
    CHECK(near2.load((dir / "two").string(), 32768, "lod.m2car"));
    CHECK(mid2.load((dir / "two").string(), 32768, "lod.m2car"));
    CHECK(whole3.load((dir / "three").string(), 32768));
    near2.use_body(0), mid2.use_body(1);
    const uint32_t base2 = app::OpponentBodies::remote_texture_base(2), base3 = app::OpponentBodies::remote_texture_base(3);
    CHECK(base2 == 70 && base3 == 80); // after the player's 30 (60) and car 1's 10
    whole2.set_remote(base2), near2.set_remote(base2), mid2.set_remote(base2), whole3.set_remote(base3);

    std::array<app::OpponentBodies::RemoteCar, 9> cars{};
    cars[2] = {&whole2, &near2, &mid2};
    cars[3] = {&whole3, nullptr, nullptr};
    std::array<uint8_t, rt::MobileIdentity::slot_count> slot_car{};
    slot_car[0] = 2; // record 0: player 2
    slot_car[1] = 3; // record 1: player 3
    slot_car[2] = 3; // record 2: player 3 too (a second emission, farther)
    // record 3: a computer car (0)

    std::vector<rt::GeoPoly> scene;
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x8808, 0, 10, 5));  // player 2 near: its near body
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x8808, 1, 11, 6));  // player 3 near, the nearest: whole
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x8808, 2, 12, 9));  // player 3 again, farther: the game's
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x8c00, 0, 13, 20)); // player 2 mid distance: its mid body
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x8c00, 1, 14, 21)); // player 3 mid, no lod: the game's
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x9000, 0, 15, 50)); // player 2 far: the game's
    for (int k = 0; k < 4; ++k) scene.push_back(model_face(0x8808, 3, 16, 4));  // a computer car: the game's
    rt::GeoPoly roof = model_face(0, 0, 17, 5);                                 // the roof's number of player 2's car
    roof.object_oba = 0xb3ccba;
    scene.push_back(roof);
    std::vector<app::OpponentBodies::CornerLight> corners(scene.size());
    corners[24].valid = true; // the computer car's first face: its corner carried

    app::OpponentBodies host;
    const auto *out = host.replace_remote(scene, &corners, cars, slot_car, 1);
    CHECK(out != nullptr);
    if (out) {
        // replaced by their bodies, keyed as the car they replace, textured from the car's range
        CHECK(count_command(*out, 10) == 20 && count_texture(*out, 10, base2 + 1, base2 + 10) == 20);
        CHECK(count_command(*out, 11) == 30 && count_texture(*out, 11, base3 + 1, base3 + 10) == 30);
        CHECK(count_command(*out, 13) == 10);
        for (const auto &p : *out)
            if (p.object_command == 10) CHECK(p.mobile_key.slot == record(0) && p.mobile_key.part == 0x8808);
        // kept as the game's: beyond the whole-body limit, no mid body, far, a computer car
        CHECK(count_command(*out, 12) == 4 && count_texture(*out, 12, 1, 255) == 0);
        CHECK(count_command(*out, 14) == 4 && count_command(*out, 15) == 4 && count_command(*out, 16) == 4);
        // the corners carried with the polygons kept, one per polygon
        CHECK(host.corners().size() == out->size());
        bool carried = false;
        for (size_t i = 0; i < out->size(); ++i)
            if ((*out)[i].object_command == 16 && host.corners()[i].valid) carried = true;
        CHECK(carried);
        // the roof's number of a replaced car is moved (onto a roof) or left out, never left at the game's roof
        for (const auto &p : *out)
            if (p.object_oba == 0xb3ccba) CHECK(p.v[0].y != roof.v[0].y || p.v[0].x != roof.v[0].x);
    }
    // a scene without the other players' cars: nothing to do
    std::array<uint8_t, rt::MobileIdentity::slot_count> none{};
    CHECK(host.replace_remote(scene, &corners, cars, none, 1) == nullptr);

    fs::remove_all(dir);
    if (!failures) std::printf("remote bodies: all checks passed\n");
    return failures ? 1 : 0;
}
