// Settings > Cars > Import (app/car_import.h): zips written here, imported
// into a scratch cars folder. The layouts, the refusals, and an installed
// car never replaced without the player's word.
#include "app/car_import.h"
#include "app/custom_cars.h"
#include "app/gpu/opponent_bodies.h"
#include "runtime/zip.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

// three bodies of one triangle each: the smallest bodies.m2car that loads (as test_custom_cars)
const char *k_bodies = "M2CAR1\n"
                       "1\n3 0 0  0 0 0 0 0  1 0 0 1 0  0 0 1 0 1\n"
                       "1\n3 0 0  0 0 0 0 0  1 0 0 1 0  0 0 1 0 1\n"
                       "1\n3 0 0  0 0 0 0 0  1 0 0 1 0  0 0 1 0 1\n";
const std::string k_liveries(app::OpponentBodies::atlas_bytes, '\0');

struct Member {
    std::string name, data;
    bool deflate = false;
};

void put16(std::string &s, uint32_t v) { s += char(v & 0xff), s += char(v >> 8 & 0xff); }
void put32(std::string &s, uint32_t v) { put16(s, v & 0xffff), put16(s, v >> 16); }

// raw deflate, one fixed-Huffman block of literals only
std::string deflate_fixed(const std::string &in) {
    std::string out;
    uint32_t buf = 0;
    int n = 0;
    auto bits = [&](uint32_t v, int k) { // LSB first
        buf |= v << n, n += k;
        while (n >= 8) out += char(buf & 0xff), buf >>= 8, n -= 8;
    };
    auto code = [&](uint32_t c, int len) { // Huffman codes go MSB first
        uint32_t r = 0;
        for (int i = 0; i < len; i++) r |= ((c >> i) & 1) << (len - 1 - i);
        bits(r, len);
    };
    bits(1, 1), bits(1, 2); // last block, fixed
    for (unsigned char c : in) c < 144 ? code(0x30 + c, 8) : code(0x190 + c - 144, 9);
    code(0, 7); // end of block
    if (n) out += char(buf & 0xff);
    return out;
}

void make_zip(const fs::path &path, const std::vector<Member> &members) {
    std::string file, dir;
    for (const Member &m : members) {
        const std::string body = m.deflate ? deflate_fixed(m.data) : m.data;
        const uint32_t crc = rt::crc32(reinterpret_cast<const uint8_t *>(m.data.data()), m.data.size());
        const uint32_t at = uint32_t(file.size());
        put32(file, 0x04034b50), put16(file, 20), put16(file, 0), put16(file, m.deflate ? 8 : 0), put32(file, 0);
        put32(file, crc), put32(file, uint32_t(body.size())), put32(file, uint32_t(m.data.size()));
        put16(file, uint16_t(m.name.size())), put16(file, 0);
        file += m.name + body;
        put32(dir, 0x02014b50), put16(dir, 20), put16(dir, 20), put16(dir, 0), put16(dir, m.deflate ? 8 : 0), put32(dir, 0);
        put32(dir, crc), put32(dir, uint32_t(body.size())), put32(dir, uint32_t(m.data.size()));
        put16(dir, uint16_t(m.name.size())), put16(dir, 0), put16(dir, 0), put16(dir, 0), put16(dir, 0), put32(dir, 0);
        put32(dir, at);
        dir += m.name;
    }
    const uint32_t dir_at = uint32_t(file.size());
    file += dir;
    put32(file, 0x06054b50), put16(file, 0), put16(file, 0), put16(file, uint16_t(members.size()));
    put16(file, uint16_t(members.size())), put32(file, uint32_t(dir.size())), put32(file, dir_at), put16(file, 0);
    std::ofstream(path, std::ios::binary) << file;
}

// a car's members under `dir` ("" at the root)
std::vector<Member> car(const std::string &dir, const std::string &ini = "") {
    std::vector<Member> m = {{dir + "bodies.m2car", k_bodies}, {dir + "liveries.rgba", k_liveries}};
    if (!ini.empty()) m.push_back({dir + "car.ini", ini, true});
    return m;
}

std::vector<Member> operator+(std::vector<Member> a, const std::vector<Member> &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

std::string read(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

bool has(const std::vector<std::string> &v, const std::string &s) {
    for (const auto &x : v)
        if (x == s) return true;
    return false;
}

std::string why(const std::vector<app::CarImportProblem> &v, const std::string &what) {
    for (const auto &p : v)
        if (p.what == what) return p.why;
    return "(none)";
}

} // namespace

int main() {
    int failures = 0;
    auto check = [&](bool value, const char *message) {
        if (!value) ++failures, std::fprintf(stderr, "FAIL: %s\n", message);
    };
    const fs::path work = fs::temp_directory_path() / "test_car_import";
    fs::remove_all(work);
    const fs::path cars = work / "cars", zips = work / "zips";
    fs::create_directories(cars);
    fs::create_directories(zips);
    const std::string root = cars.string() + "/";
    auto zip = [&](const char *name) { return (zips / name).string(); };
    auto hidden_left = [&] {
        for (const auto &e : fs::directory_iterator(cars))
            if (e.path().filename().string()[0] == '.') return true;
        return false;
    };

    // the ROM's reader keeps its base names
    make_zip(zips / "rom.zip", {{"daytona/epr-1.bin", "abc"}, {"x/", ""}});
    {
        rt::Zip base(zip("rom.zip")), full(zip("rom.zip"), rt::ZipNames::full);
        check(base.has("epr-1.bin") && !base.has("daytona/epr-1.bin"), "base names: folders dropped");
        check(full.has("daytona/epr-1.bin") && full.entries().size() == 1, "full names: folders kept, folder entries out");
        check(full.read("daytona/epr-1.bin") == std::vector<uint8_t>{'a', 'b', 'c'}, "full names read");
    }

    // nested layouts, several cars, a deflated car.ini, unknown files ignored
    make_zip(zips / "pack.zip", car("cars/Alpha Car/", "name=Alpha\n") + car("pack/deep/beta/") +
                                    std::vector<Member>{{"cars/Alpha Car/lod.m2car", "M2CAR1\n"},
                                                        {"cars/Alpha Car/notes.txt", "x"}, {"README.md", "y"},
                                                        {"__MACOSX/cars/._bodies.m2car", "z"}});
    app::CarImportResult r = app::import_car_zips({zip("pack.zip")}, root);
    check(r.imported.size() == 2 && has(r.imported, "alpha_car") && has(r.imported, "beta"), "two nested cars imported");
    check(r.ignored_files == 2, "the unknown files counted (macOS's forks not)");
    check(read(cars / "alpha_car" / "car.ini") == "name=Alpha\n", "the deflated car.ini unpacked");
    check(!fs::exists(cars / "alpha_car" / "notes.txt"), "an unknown file not written");
    check(read(cars / "alpha_car" / "lod.m2car") == "M2CAR1\n", "its reduced bodies (lod.m2car) kept");

    // a second zip later: the files at its root, one car named after the zip
    make_zip(zips / "Root Car!.zip", car(""));
    r = app::import_car_zips({zip("Root Car!.zip")}, root);
    check(r.imported.size() == 1 && r.imported[0] == "root_car", "the root layout named after the zip");
    check(app::list_cars(root).cars.size() == 3, "both imports listed together");

    // unsafe paths: the whole zip refused, nothing written
    for (const char *bad : {"../evil/bodies.m2car", "/abs/bodies.m2car", "a\\..\\bodies.m2car", "C:/x/bodies.m2car", "a/./b"}) {
        make_zip(zips / "evil.zip", car("good/") + std::vector<Member>{{bad, k_bodies}});
        r = app::import_car_zips({zip("evil.zip")}, root);
        check(r.imported.empty() && r.refused.size() == 1, bad);
        check(!fs::exists(cars / "good") && !fs::exists(work / "evil"), "nothing written from an unsafe zip");
    }

    // a bad car left out with the checker's reason, the good one beside it taken
    make_zip(zips / "mixed.zip", std::vector<Member>{{"broken/bodies.m2car", "M2CAR1\n1\n3 0 0\n"}, {"broken/liveries.rgba", k_liveries},
                                                      {"short/bodies.m2car", k_bodies}, {"short/liveries.rgba", "123"}} +
                                     car("gamma/"));
    r = app::import_car_zips({zip("mixed.zip")}, root);
    check(r.imported.size() == 1 && r.imported[0] == "gamma", "the good car of a mixed zip imported");
    check(why(r.left_out, "broken").find("body 1 of 3") != std::string::npos, "a broken body left out, the checker's reason");
    check(why(r.left_out, "short").rfind("liveries.rgba is 3 bytes", 0) == 0, "a short atlas left out");
    check(!fs::exists(cars / "broken") && !fs::exists(cars / "short"), "the bad cars not installed");

    // a zip without a car, and one that is not a zip
    make_zip(zips / "empty.zip", {{"readme.txt", "hello"}});
    std::ofstream(zips / "junk.zip") << "not a zip";
    r = app::import_car_zips({zip("empty.zip"), zip("junk.zip"), zip("missing.zip")}, root);
    check(r.refused.size() == 3 && r.imported.empty(), "no car, not a zip, missing: three refused");

    // the same folder twice in one import: the second left out
    make_zip(zips / "d1.zip", car("delta/"));
    make_zip(zips / "d2.zip", car("Delta/"));
    r = app::import_car_zips({zip("d1.zip"), zip("d2.zip")}, root);
    check(r.imported.size() == 1 && r.left_out.size() == 1 && r.existing.empty(), "one folder name once per import");

    // collisions: reported, nothing replaced without the player's word
    make_zip(zips / "again.zip", car("alpha car/", "name=Alpha 2\n") + car("beta/", "name=Beta 2\n"));
    r = app::import_car_zips({zip("again.zip")}, root);
    check(r.imported.empty() && r.existing.size() == 2, "two installed cars reported as existing");
    check(read(cars / "alpha_car" / "car.ini") == "name=Alpha\n" && !fs::exists(cars / "beta" / "car.ini"),
          "nothing replaced before the player says so");
    // replace one, skip the other
    std::vector<app::ExistingCar> chosen;
    for (const auto &e : r.existing)
        if (e.folder == "alpha_car") chosen.push_back(e);
    check(chosen.size() == 1 && chosen[0].zip == zip("again.zip"), "the existing car keeps its zip");
    r = app::replace_cars(chosen, root);
    check(r.replaced.size() == 1 && r.replaced[0] == "alpha_car", "the confirmed car replaced");
    check(read(cars / "alpha_car" / "car.ini") == "name=Alpha 2\n", "the replacement's files in place");
    check(!fs::exists(cars / "beta" / "car.ini"), "the skipped car left unchanged");

    // a replacement that fails its check keeps the installed car
    make_zip(zips / "bad-update.zip", std::vector<Member>{{"alpha_car/bodies.m2car", "M2CAR1\n1\n3 0 0\n"},
                                                           {"alpha_car/liveries.rgba", k_liveries}});
    r = app::import_car_zips({zip("bad-update.zip")}, root);
    check(r.existing.size() == 1, "the bad update reported as existing");
    r = app::replace_cars(r.existing, root);
    check(r.replaced.empty() && r.left_out.size() == 1, "the bad update left out");
    check(read(cars / "alpha_car" / "car.ini") == "name=Alpha 2\n" && read(cars / "alpha_car" / "bodies.m2car") == k_bodies,
          "the installed car kept after a failed update");

    check(!hidden_left(), "no hidden folder left behind");
    check(app::list_cars(root).cars.size() == 5, "five cars installed in the end");

    // no cars folder yet: the import makes it where cars_dir() then finds it
    const fs::path made = work / "made-cars";
#ifdef _WIN32
    _putenv_s("M2_CARS_DIR", made.string().c_str());
#else
    setenv("M2_CARS_DIR", made.string().c_str(), 1);
#endif
    check(app::cars_dir().empty(), "no cars folder before");
    std::string error;
    const std::string dir = app::ensure_cars_dir(error);
    check(!dir.empty() && fs::is_directory(made) && app::cars_dir() == dir, "the cars folder made and found");

    fs::remove_all(work);
    if (!failures) std::printf("car import: all checks passed\n");
    return failures ? 1 : 0;
}
